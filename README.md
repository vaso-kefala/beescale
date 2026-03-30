
### Installation

Download `arduino-cli` binary first

    curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | sh

Install esp32 dependencies

     arduino-cli core install esp32:esp32

Install libraries needed by the application

    arduino-cli lib install "DHT sensor library"
    arduino-cli lib install "HX711 Arduino Library"
    arduino-cli lib install "Regexp"

Add permissions to access serial port /dev/ttyUSB0

    sudo usermod -aG dialout $USER


### Running

Chdir to the root of the project

    make    
  
### Documentation

##### Setting up and troubleshooting weight sensor

    https://chatgpt.com/share/69a920e7-fc7c-8003-8a3f-441aaac52641

##### Powering down SIM7000G board

    https://chat.deepseek.com/share/qnu76likqov48dhdmm

Load cell ΗΧ711 datasheet - https://grobotronics.com/images/companies/1/hx711_english.pdf?1591780009687

##### Powering SIM7000G with AA batteries

Use a battery pack that adds up to 4.6V. It didn't work with less voltage. You can experiment by mixing up rechargable (1.2V) and ordinary alkaline (1.5V) batteries and see when it starts working. I ended up using 3 alkaline batteries. I measured the voltage along an operation round. It started at 4.6V and dropped down to 4.1 when transmitting.




