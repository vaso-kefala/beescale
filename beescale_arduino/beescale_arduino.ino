#include "DHT.h"    // temp and humidity sensor
#include "HX711.h"  // weight sensor
#include <ArduinoJson.h>
#include <freertos/queue.h>
#include "MySerial.h"
//#include "esp_attr.h"
#include <assert.h>

#define DEVICE_TOKEN "534kh7m7e5q78k5kigkx"
#define THINGSBOARD_HOST "34.71.121.113"
#define THINGSBOARD_PORT "8080"
#include "transmitter.h"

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

struct DHTResult {
  float humi = 0.0f;
  float tempC = 0.0f;
};

struct HX711Result {
  float single = 0.0f;
};

struct SleepContext {
    int bootCount = 0;
};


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
    scale.set_scale(2066.8);     // this value is obtained by calibrating the scale with known weights
    scale.tare();

    SensorsUP = true;
}

void StopSensors() {
    digitalWrite(SENSOR_POWER_PIN, LOW);
    SensorsUP = false;
}

bool DHTRead(DHTResult& result) {
  DHTResult r;
  float humi = dht11.readHumidity();
  float tempC = dht11.readTemperature();

  if (isnan(humi) || isnan(tempC)) {
    return false;
  } 

  result.humi = humi;
  result.tempC = tempC;
  return true;
}

bool HX711Read(HX711Result& result) {
  float weight = scale.get_units();
  result.single = weight;
  return true; // TODO can we detect errors ?
}

// call this when first starting or waking up
void ResumeAfterSleep() {
    WakeupInfo wakeupInfo;
    GetWakeupInfo(wakeupInfo);
    sleepContext.bootCount ++;
    mySerial << "Waking up for the " << sleepContext.bootCount << "th time. Reason: " << wakeupInfo.reasonDescription << endl;

    StartSensors();
}

void setup() {
    Serial.begin(115200);
    ResumeAfterSleep();
    // prepare sensor powering pin
    pinMode(SENSOR_POWER_PIN, OUTPUT);
    StartSensors();
    // GSM modem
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
    mySerial << "sleeping for " << secs << " seconds..."  << endl;
    PutToSleep(secs);

    char received[MAX_STRING_LEN];
    if (xQueueReceive(stringQueue, &received, 0)) { // do not block if no items
      // Serial.println(received);  // Output: "Hello, ESP32!"
      mySerial << "got next item from queue: " << received << endl;
    }

    //Serial2.println("AT");
    //Serial2.println("AT+CPIN?");
    //Serial2.println("AT+CPIN=\"____\"");
}


// this gets called every 100ms
void every100() {
    static int previous_button1status = 0;
    // mySerial << "every100!" << endl;

    int button1_status = digitalRead(BUTTON1_PIN);
    if (previous_button1status == 1 && button1_status == 0) {
        button1pressed();
    }
    previous_button1status = button1_status;
}

void every1000() {
    mySerial << ".";
}

void everyMinute() {
  mySerial << "\na minute has passed" << endl;

     StaticJsonDocument<200> json_doc;
    
    if (SensorsUP) {
      HX711Result result;
      if (HX711Read(result)) {
        json_doc["weight"] = -result.single; // for some reason this is returned negative
      }
      DHTResult dht_result;
      if (DHTRead(dht_result)) {
        json_doc["temperature"] = dht_result.tempC;
        json_doc["humidity"] = dht_result.humi;
      }
      
      char json_buffer[256];
      serializeJson(json_doc, json_buffer);
      mySerial << "readings: " << json_buffer << endl;
      
      //void send_metrics(char* json_data, char* device_token, char* domain_or_ip)
      send_metrics(json_buffer);
    }  
}


void tick() {
    static long previous_m = millis(); // this gets called once
    static long countdown100 = 100;
    static long countdown1000 = 1000;
    static long countdownMinute = 20;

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
          countdownMinute = 20;
        }
    }
}


void loop() {
  tick();
  while (Serial2.available()) {
    Serial.print(char(Serial2.read()));
  }  
}
