#include "HX711.h"  // weight sensor


#define SENSOR_POWER_PIN 13
// HX711 circuit wiring
#define LOADCELL_DOUT_PIN 16
#define LOADCELL_SCK_PIN 4



struct HX711Result {
  float single = 0.0f;
};


// Globals
HX711 scale;
bool SensorsUP = false;



// 40mA max on this circuit
void StartSensors() {
    digitalWrite(SENSOR_POWER_PIN, HIGH);

    // initialize HX711 weight sensor
    scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN);
    delay(1000);
    scale.set_scale(2066.8);     // this value is obtained by calibrating the scale with known weights
    scale.tare();

    SensorsUP = true;
}

void StopSensors() {
    digitalWrite(SENSOR_POWER_PIN, LOW);
    SensorsUP = false;
}


float read_weight() {
    float weight = scale.get_units();
    return weight;
}


bool scale_is_down = false;

void loop() {
    if (!scale_is_down) {
        float weight = read_weight();
        Serial.print("weight: ");
        Serial.println(weight);
        Serial.println("powering down the scale sensor");
        scale.power_down();
        scale_is_down = true;
    } else {
        Serial.println("scale is down. Bringing it up...");
        scale.power_up();
        scale_is_down = false;
    }
    sleep(2);
}


void setup() {
    Serial.begin(115200);
    // prepare sensor powering pin
    pinMode(SENSOR_POWER_PIN, OUTPUT);
    StartSensors();
}
