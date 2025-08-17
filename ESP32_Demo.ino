#include "DHT.h"    // temp and humidity sensor
#include "HX711.h"  // weight sensor
#include "MySerial.h"
//#include "esp_attr.h"
#include <assert.h>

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
    Serial.println("asdfasdf");
    ResumeAfterSleep();
    // prepare sensor powering pin
    pinMode(SENSOR_POWER_PIN, OUTPUT);
    StartSensors();
    // GSM modem
    Serial2.begin(115200, SERIAL_8N1, MODEM_RX_PIN, MODEM_TX_PIN);
    
    // button 1
    pinMode(BUTTON1_PIN, INPUT);
}

void button1pressed() {
    int secs = 10;
    mySerial << "sleeping tight for " << secs << " seconds..."  << endl;
    PutToSleep(secs);

    //++bootCount;
    // char* reason_str = get_wakeup_reason();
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
    //mySerial << "every1000!" << endl;
    mySerial << "heartbeat!" << endl;

    if (SensorsUP) {
      HX711Result result;
      if (HX711Read(result)) {
        mySerial << "HX711: " << result.single << endl;
      }
      DHTResult dht_result;
      if (DHTRead(dht_result)) {
        mySerial << "DHT: temp: " << dht_result.tempC << ", humi: " << dht_result.humi << endl;
      }
      
    }
}


void tick() {
    static long previous_m = millis(); // this gets called only once
    static long countdown100 = 100;
    static long countdown1000 = 1000;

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
    }
}


void loop() {
  tick();
  while (Serial2.available()) {
    Serial.print(char(Serial2.read()));
  }  
}
