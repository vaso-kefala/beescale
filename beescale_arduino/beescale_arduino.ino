// #include "FreeRTOS.h"
#include "Arduino.h"
#include "DHT.h"    // temp and humidity sensor
#include "HX711.h"  // weight sensor
#include <ArduinoJson.h>
#include "MySerial.h"
//#include "esp_attr.h"
#include <assert.h>

#define DEVICE_TOKEN "534kh7m7e5q78k5kigkx"
#define THINGSBOARD_HOST "34.28.15.96"
#define THINGSBOARD_PORT "8080"

// How often to read sensors and send telemetry. Kept short while testing;
// raise it (e.g. 900 = 15 min) for deployment to save SIM data volume.
#define SEND_INTERVAL_SECONDS 30


#define DEBUG

// ESP32 side of the modem UART (Serial2): GPIO32 <- SIM7000G T, GPIO33 -> SIM7000G R
#define MODEM_RX_PIN 32
#define MODEM_TX_PIN 33

#define SENSOR_POWER_PIN 13
// DHT11 temperature and humidity sensor wiring
#define DHT11_PIN 18
// HX711 circuit wiring
#define LOADCELL_DOUT_PIN 16
#define LOADCELL_SCK_PIN 4


MySerial mySerial(Serial);

#include "transmitter.h"

struct DHTResult {
  float humi = 0.0f;
  float tempC = 0.0f;
};

#define NO_LOAD_CELL_OFFSET -9999999
struct BootContext {
    int bootCount = 0;
    long loadCellOffset = NO_LOAD_CELL_OFFSET;
};


// functions
void tick();
void everyMinute();
void every1000();
float read_temperature();
float read_humidity();


// Globals

DHT dht11(DHT11_PIN, DHT11);
HX711 scale;
bool SensorsUP = false;


// Kept in RTC memory: survives software/crash/watchdog resets, cleared on
// power-up or EN/RST. Keeps the tare offset so a crash in the hive does not
// re-tare with the hive's weight on the scale.
RTC_DATA_ATTR BootContext bootContext;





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
    static long countdown1000 = 1000;
    static long countdownMinute = SEND_INTERVAL_SECONDS;

    long m = millis();
    long ellapsed = m - previous_m;
    previous_m = m;

    countdown1000 -= ellapsed;
    if (countdown1000 < 0) {
        countdown1000 += 1000;
        every1000();
        countdownMinute --;
        if (countdownMinute < 0) {
            everyMinute();
            countdownMinute = SEND_INTERVAL_SECONDS;
        }
    }
}


const char* reset_reason_text(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_POWERON:  return "power-on / EN button";
        case ESP_RST_SW:       return "software restart";
        case ESP_RST_PANIC:    return "crash (panic)";
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:      return "watchdog";
        case ESP_RST_BROWNOUT: return "brownout (supply voltage dropped)";
        default:               return "other";
    }
}

// call this on every boot: powers the sensors and tares the scale on a cold boot,
// otherwise restores the tare offset kept in RTC memory
void StartUp() {
    bootContext.bootCount ++;
    mySerial << "Boot #" << bootContext.bootCount << ". Reset reason: " << reset_reason_text(esp_reset_reason()) << endl;

    StartSensors();
    // on a cold boot there must be no weight on the scale, so the zero is correct
    if (bootContext.bootCount == 1) {
        Serial.println("running tare()");
        scale.tare();
        bootContext.loadCellOffset = scale.get_offset();
    } else {
        scale.set_offset(bootContext.loadCellOffset);
    }
}


void loop() {
    tick();
    while (Serial2.available()) {
        Serial.print(char(Serial2.read()));
    }
}


void setup() {
    Serial.begin(115200);
    // prepare sensor powering pin before StartUp() powers the sensors and tares
    pinMode(SENSOR_POWER_PIN, OUTPUT);
    StartUp();  // also calls StartSensors()
    // 'connect' with GSM modem
    Serial2.begin(115200, SERIAL_8N1, MODEM_RX_PIN, MODEM_TX_PIN);
}

void every1000() {
    mySerial << ".";
}

void everyMinute() {
    mySerial << "\na minute has passed" << endl;
    //delay(1);  // give some time to circuit and sensors to stabilize

    JsonDocument json_doc;
    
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
