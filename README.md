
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
  
