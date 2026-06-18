# Makefile for the IN-14 Nixie Clock ESP8266 sketch (NixieClock.ino)
# Requires: arduino-cli + the esp8266 board core.
#
# Override any variable on the command line, e.g.:
#   make flash PORT=/dev/ttyUSB1
#   make compile FQBN=esp8266:esp8266:nodemcuv2

# ---- configuration ----
CLI        ?= arduino-cli
FQBN       ?= esp8266:esp8266:d1_mini
SKETCH     ?= .
PORT       ?= /dev/ttyUSB0
BAUD       ?= 115200
BUILD_DIR  ?= /tmp/NixieClock-build
CORE_URL   := https://arduino.esp8266.com/stable/package_esp8266com_index.json

# ---- OTA (over-the-air) settings ----
# OTA_HOST/OTA_PASS must match OTA_HOSTNAME/OTA_PASSWORD in NixieClock.ino.
OTA_HOST   ?= nixie-clock.local
OTA_PASS   ?= nixie-ota

.DEFAULT_GOAL := compile
.PHONY: compile build upload flash ota netports monitor ports core clean help

## compile : build the sketch (default target)
compile build:
	$(CLI) compile --fqbn $(FQBN) --build-path $(BUILD_DIR) --warnings all $(SKETCH)

## upload  : flash the already-built binary (run `make compile` first)
upload:
	$(CLI) upload -p $(PORT) --fqbn $(FQBN) --input-dir $(BUILD_DIR) $(SKETCH)

## flash   : compile and upload over USB in one step
flash:
	$(CLI) compile -u -p $(PORT) --fqbn $(FQBN) --build-path $(BUILD_DIR) $(SKETCH)

## ota     : compile then upload over WiFi (override host: make ota OTA_HOST=192.168.1.50)
ota: compile
	$(CLI) upload -p $(OTA_HOST) --fqbn $(FQBN) --input-dir $(BUILD_DIR) \
		--upload-field password=$(OTA_PASS) $(SKETCH)

## netports: discover OTA-capable boards on the network (mDNS)
netports:
	$(CLI) board list --discovery-timeout 5s

## monitor : open the serial monitor at $(BAUD) (Ctrl-C to quit) -- use for walk-a-bit
monitor:
	$(CLI) monitor -p $(PORT) -c baudrate=$(BAUD)

## ports   : list connected boards / serial ports
ports:
	$(CLI) board list

## core    : one-time install of the esp8266 board package
core:
	-$(CLI) config init
	$(CLI) config add board_manager.additional_urls $(CORE_URL)
	$(CLI) core update-index
	$(CLI) core install esp8266:esp8266

## clean   : remove build artifacts
clean:
	rm -rf $(BUILD_DIR)

## help    : list available targets
help:
	@grep -E '^## ' $(MAKEFILE_LIST) | sed -e 's/## //'
