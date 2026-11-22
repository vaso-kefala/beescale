
### Installation

Download `arduino-cli` binary first

    curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh

Install esp32 dependencies

     arduino-cli core install esp32:esp32

Install libraries needed by the application

    arduino-cli lib install "DHT sensor library"
    arduino-cli lib install "HX711 Arduino Library"
    arduino-cli lib install "Regexp"
    arduino-cli lib install "ArduinoJson"

Add permissions to access serial port /dev/ttyUSB0

    sudo usermod -aG dialout $USER


### Wiring

| ESP32 pin | Connected to | Notes |
|-----------|--------------|-------|
| GPIO33 | SIM7000G **R** (RX) | ESP32 TX → modem (`Serial2`, 115200 baud) |
| GPIO32 | SIM7000G **T** (TX) | modem → ESP32 RX |
| GND | SIM7000G GND | Common ground is required for the serial link |
| GPIO13 | Sensor power (VCC of DHT11 + HX711) | HIGH = sensors on. Max ~40 mA |
| GPIO18 | DHT11 data | Temperature and humidity |
| GPIO16 | HX711 DT (DOUT) | Load cell data |
| GPIO4 | HX711 SCK | Load cell clock |
| GPIO21 | Button 1 (to 3.3V) | External pull-down resistor; pressed = HIGH. See below |

The pin numbers are defined at the top of `beescale_arduino/beescale_arduino.ino`.

**Do not connect the ESP32 and SIM7000G power pins together** when both boards are powered separately (e.g. both on USB). The modem draws current spikes of up to ~2 A when transmitting; with the supplies tied together the ESP32 browns out and gets stuck in a reset loop (`rst:0x10 (RTCWDT_RTC_RESET)` with garbled serial output). Only GND, RX and TX go between the boards. A single supply for both boards must handle the modem's 2 A peaks.

**Button 1 (GPIO21):** the button connects GPIO21 to 3.3V, and a pull-down resistor keeps it LOW otherwise. The code acts on the HIGH→LOW change, i.e. when the button is **released**: the ESP32 then goes into deep sleep for 10 seconds (`button1pressed()` → `PutToSleep(10)`). It then wakes up through a full restart. The boot counter in RTC memory is incremented, so the scale is not tared again. This is a test of the sleep cycle, not a power-off.

### Talking to the SIM7000G from Linux

Connected by USB, the modem appears as five `ttyUSB` ports. AT commands go to the third one (usually `ttyUSB2`, or `ttyUSB3` if the ESP32 took `ttyUSB0`):

    picocom -b 115200 --omap crcrlf --echo /dev/ttyUSB2

Stop ModemManager from grabbing the modem. Its setup sequence crashes the SIM7000G and makes it reboot every ~12 s:

    echo 'ATTRS{idVendor}=="1e0e", ATTRS{idProduct}=="9001", ENV{ID_MM_DEVICE_IGNORE}="1"' \
      | sudo tee /etc/udev/rules.d/99-sim7000-mm-ignore.rules
    sudo udevadm control --reload

When the modem is plugged in, the ESP32 is no longer `/dev/ttyUSB0`. Flash with the right port, e.g. `PORT=/dev/ttyUSB5 make`.

### Running

Chdir to the root of the project

    make    

### 
  
### Documentation

##### Setting up and troubleshooting weight sensor

    https://chatgpt.com/share/69a920e7-fc7c-8003-8a3f-441aaac52641

##### Powering down SIM7000G board

    https://chat.deepseek.com/share/qnu76likqov48dhdmm

Load cell ΗΧ711 datasheet - https://grobotronics.com/images/companies/1/hx711_english.pdf?1591780009687

##### Powering SIM7000G with AA batteries

Use a battery pack that adds up to 4.6V. It didn't work with less voltage. You can experiment by mixing up rechargable (1.2V) and ordinary alkaline (1.5V) batteries and see when it starts working. I ended up using 3 alkaline batteries. I measured the voltage along an operation round. It started at 4.6V and dropped down to 4.1 when transmitting.




