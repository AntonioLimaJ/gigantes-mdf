MCU := atmega328p
F_CPU := 16000000UL
CC := avr-gcc
OBJCOPY := avr-objcopy
SIZE := avr-size
AVRDUDE ?= avrdude
# Sem PORT=..., usa a primeira porta serial USB encontrada (Linux/macOS).
PORT ?= $(firstword $(wildcard /dev/ttyACM* /dev/ttyUSB* /dev/cu.usbmodem* /dev/cu.usbserial*))
BUILD := build
TARGET := $(BUILD)/gigantes_mdf
CPPFLAGS := -DF_CPU=$(F_CPU)
CFLAGS := -mmcu=$(MCU) -std=c11 -Os -Wall -Wextra -Wpedantic -ffunction-sections -fdata-sections
LDFLAGS := -mmcu=$(MCU) -Wl,--gc-sections

.PHONY: all upload clean
all: $(TARGET).hex
	$(SIZE) $(TARGET).elf

$(BUILD):
	mkdir -p $@

$(TARGET).elf: src/main.c src/config.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(LDFLAGS) -o $@ $<

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

upload: $(TARGET).hex
	@test -n "$(PORT)" || { echo "Uno não encontrado. Conecte pela USB ou informe PORT=/dev/ttyXXX."; exit 2; }
	$(AVRDUDE) -p m328p -c arduino -P "$(PORT)" -b 115200 -D -U flash:w:$<:i

clean:
	rm -rf $(BUILD)
