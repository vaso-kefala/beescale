// #include "FreeRTOS.h"
#include "Arduino.h"
#include "DHT.h"    // temp and humidity sensor
#include "HX711.h"  // weight sensor
#include <ArduinoJson.h>
#include <freertos/queue.h>
#include "MySerial.h"
//#include "esp_attr.h"
#include <assert.h>

#define DEVICE_TOKEN "534kh7m7e5q78k5kigkx"
#define THINGSBOARD_HOST "34.28.15.96"
#define THINGSBOARD_PORT "8080"


#define DEBUG

#define MODEM_RX_PIN 32
#define MODEM_TX_PIN 33

#define SENSOR_POWER_PIN 13
// DHT11 temperature and humidity sensor wiring
#define DHT11_PIN 18
// HX711 circuit wiring
#define LOADCELL_DOUT_PIN 16
#define LOADCELL_SCK_PIN 4
// Control buttons
#define BUTTON1_PIN 21




//#define WAKEUP_PIN GPIO_NUM_35
#include "Power.h"


MySerial mySerial(Serial);

#include "transmitter.h"

struct DHTResult {
  float humi = 0.0f;
  float tempC = 0.0f;
};

#define NO_LOAD_CELL_OFFSET -9999999
struct SleepContext {
    int bootCount = 0;
    long loadCellOffset = NO_LOAD_CELL_OFFSET;
};


// functions
void tick();
void everyMinute();
void every100();
void every1000();
float read_temperature();
float read_humidity();


// Globals

DHT dht11(DHT11_PIN, DHT11);
HX711 scale;
bool SensorsUP = false;
WakeupInfo wakeupInfo;

// set up a queue to put AT commands in order
#define MAX_STRING_LEN 50  // Adjust based on your needs
QueueHandle_t stringQueue;


//variables remembered after sleep
RTC_DATA_ATTR int BootCount = 0;
RTC_DATA_ATTR SleepContext sleepContext;





// 40mA max on this circuit
void StartSensors() {
    // power up secondary board
    digitalWrite(SENSOR_POWER_PIN, HIGH);

    // initialize DHT
    dht11.begin(); // initialize the sensor

    // initialize HX711 weight sensor
    scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN);
    scale.power_up();
    delay(1000);    // give it some time
    scale.set_scale(2066.8);     // this value is obtained by calibrating the scale with known weights

    SensorsUP = true;
}

void StopSensors() {
    digitalWrite(SENSOR_POWER_PIN, LOW);
    scale.power_down();
    SensorsUP = false;
}


#define INVALID_TEMP -1000
// returns INVALID_TEMP if unable to read from sensor or float
float read_temperature() {
    float tempC = dht11.readTemperature();
    if (isnan(tempC))
        return INVALID_TEMP;

    return tempC;
}


#define INVALID_HUMIDITY -1
float read_humidity() {
    float humi = dht11.readHumidity();
    if (isnan(humi))
        return INVALID_HUMIDITY;

    return humi;
}


float read_weight() {
    float weight = scale.get_units();
    return weight;
}


void tick() {
    static long previous_m = millis(); // this gets called once
    static long countdown100 = 100;
    static long countdown1000 = 1000;
    static long countdownMinute = 30;

    long m = millis();
    long ellapsed = m - previous_m;
    previous_m = m;

    countdown100 -= ellapsed;
    if (countdown100 < 0) {
        countdown100 += 100;
        every100();
    }

    countdown1000 -= ellapsed;
    if (countdown1000 < 0) {
        countdown1000 += 1000;
        every1000();
        countdownMinute --;
        if (countdownMinute < 0) {
            everyMinute();
            countdownMinute = 30;
        }
    }
}


// call this when first starting or waking up
void ResumeAfterSleep() {
    WakeupInfo wakeupInfo;
    GetWakeupInfo(wakeupInfo);
    sleepContext.bootCount ++;
    mySerial << "Waking up for the " << sleepContext.bootCount << "th time. Reason: " << wakeupInfo.reasonDescription << endl;

    StartSensors();
    // if this is a "cold boot" make sure there is no weight on the sensor to properly offset
    if (sleepContext.bootCount == 1) {
        Serial.println("running tare()");
        scale.tare();
        sleepContext.loadCellOffset = scale.get_offset();
    } else {
        scale.set_offset(sleepContext.loadCellOffset);
    }

}


void check_buttons() {
    static int previous_button1status = 0;
    // mySerial << "every100!" << endl;

    int button1_status = digitalRead(BUTTON1_PIN);
    if (previous_button1status == 1 && button1_status == 0) {
        button1pressed();
    }
    previous_button1status = button1_status;
}


void loop() {
    tick();
    while (Serial2.available()) {
        Serial.print(char(Serial2.read()));
    }
}


void setup() {
    Serial.begin(115200);
    ResumeAfterSleep();
    // prepare sensor powering pin
    pinMode(SENSOR_POWER_PIN, OUTPUT);
    StartSensors();
    // 'connect' with GSM modem
    Serial2.begin(115200, SERIAL_8N1, MODEM_RX_PIN, MODEM_TX_PIN);
    
    // button 1
    pinMode(BUTTON1_PIN, INPUT);

    // sample AT commands
    //stringQueue = xQueueCreate(5, sizeof(char[MAX_STRING_LEN]));
    //xQueueSend(stringQueue, "AT", portMAX_DELAY);
    //xQueueSend(stringQueue, "AT+CPIN?", portMAX_DELAY);
    //xQueueSend(stringQueue, "AT+CPIN=\"____\"", portMAX_DELAY);

}

void button1pressed() {
    int secs = 10;
    // mySerial << "sleeping for " << secs << " seconds..."  << endl;


    int result = send_command("AT+CPOWD\r", Serial2, "OK", 5000);
    if (result != 0) {
        Serial.println("Error. AT+CPOWD failed");
        return;
    }


    // PutToSleep(secs);

    // char received[MAX_STRING_LEN];
    // if (xQueueReceive(stringQueue, &received, 0)) { // do not block if no items
    //   // Serial.println(received);  // Output: "Hello, ESP32!"
    //   mySerial << "got next item from queue: " << received << endl;
    // }
}


// this gets called every 100ms
void every100() {
    check_buttons();
}

void every1000() {
    mySerial << ".";
}

void everyMinute() {
    mySerial << "\na minute has passed" << endl;
    //delay(1);  // give some time to circuit and sensors to stabilize

    StaticJsonDocument<200> json_doc;
    
    if (SensorsUP) {
        json_doc["weight"] = -read_weight();

        float temp = read_temperature();
        if (temp != INVALID_TEMP)
            json_doc["temperature"] = temp;

        float humidity = read_humidity();
        if (humidity != INVALID_HUMIDITY)
            json_doc["humidity"] = humidity;
      
        char json_buffer[256];
        serializeJson(json_doc, json_buffer);
        mySerial << "readings: " << json_buffer << endl;

        //void send_metrics(char* json_data, char* device_token, char* domain_or_ip)
        send_metrics(json_buffer);
    }  
}
