BOARD?=esp32:esp32:esp32
PORT?=/dev/ttyUSB0
MONITOR_BAUD?=115200

.PHONY: default lint all flash

default: all flash monitor

lint:
	cpplint --extensions=ino --filter=-legal/copyright  *.ino

all:
	arduino-cli compile --fqbn $(BOARD) ./

flash:
	arduino-cli upload --fqbn $(BOARD) -p $(PORT) ./

monitor:
	arduino-cli monitor -p $(PORT) --config baudrate=$(MONITOR_BAUD)
