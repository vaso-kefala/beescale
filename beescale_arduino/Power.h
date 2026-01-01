#ifndef POWER_H
#define POWER_H

#include <esp_sleep.h>
#include <driver/rtc_io.h>

#ifndef WAKEUP_PIN
    #define WAKEUP_PIN GPIO_NUM_35
#endif

struct WakeupInfo {
    esp_sleep_wakeup_cause_t reasonId;
    const char* reasonDescription;
};

void GetWakeupInfo(WakeupInfo& wakeupInfo){

  wakeupInfo.reasonId = esp_sleep_get_wakeup_cause();

  const char* desc;
  switch(wakeupInfo.reasonId)
  {
    case ESP_SLEEP_WAKEUP_EXT0 : desc = "external signal using RTC_IO"; break;
    case ESP_SLEEP_WAKEUP_EXT1 : desc = "external signal using RTC_CNTL"; break;
    case ESP_SLEEP_WAKEUP_TIMER : desc = "timer"; break;
    case ESP_SLEEP_WAKEUP_TOUCHPAD : desc = "touchpad"; break;
    case ESP_SLEEP_WAKEUP_ULP : desc = "ULP program"; break;
    default : desc = "not caused by deep sleep"; break;
  }
  wakeupInfo.reasonDescription = desc;
}

// setup next wakeup operation
void SetupWakeup() {

}

#define uS_TO_S_FACTOR 1000000ULL  // Conversion factor for micro seconds to seconds
void PutToSleep(uint64_t secs) {
    // pinMode(WAKEUP_PIN, INPUT_PULLUP);
    // esp_sleep_enable_ext0_wakeup(WAKEUP_PIN, 0); // Wake up when pin goes LOW

    esp_sleep_enable_timer_wakeup(secs * uS_TO_S_FACTOR);
    esp_deep_sleep_start();
}

void PutToSleepMinutes(uint64_t mins) {
    PutToSleep(mins*60);
}

void PutToSleepHours(uint64_t hours) {
    PutToSleepMinutes(hours*60);
}



#endif // POWER_H
