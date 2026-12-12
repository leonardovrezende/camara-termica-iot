MCU      := atmega328p
F_CPU    := 16000000UL
PORT     ?= /dev/ttyACM0
BAUD     ?= 115200
SIM      ?= 0

CC       := avr-gcc
OBJCOPY  := avr-objcopy
SIZE     := avr-size
AVRDUDE  := avrdude

CFLAGS   := -mmcu=$(MCU) -DF_CPU=$(F_CPU) -DDEFAULT_SIM_MODE=$(SIM) \
            -Os -Wall -Wextra -Wstrict-prototypes -std=c11 \
            -ffunction-sections -fdata-sections -Iinclude
LDFLAGS  := -mmcu=$(MCU) -Wl,--gc-sections

BUILD    := build
TARGET   := $(BUILD)/camara_termica

SRCS     := src/main.c \
            src/scheduler.c \
            src/uart.c \
            src/pid.c \
            src/adc.c \
            src/actuators.c \
            src/lcd.c \
            src/encoder.c \
            src/menu.c \
            src/eeprom_cfg.c \
            src/protocol.c \
            src/plant_sim.c \
            src/safety.c \
            src/sensor_fusion.c \
            src/fan_monitor.c

OBJS     := $(patsubst src/%.c,$(BUILD)/%.o,$(SRCS))

.PHONY: all flash size test clean diag-volt flash-diag

all: $(TARGET).hex size

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: src/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $@

$(TARGET).hex: $(TARGET).elf
	$(OBJCOPY) -O ihex -R .eeprom $< $@

size: $(TARGET).elf
	$(SIZE) --mcu=$(MCU) -C $(TARGET).elf

flash: $(TARGET).hex
	$(AVRDUDE) -c arduino -p $(MCU) -P $(PORT) -b $(BAUD) -U flash:w:$(TARGET).hex:i

test: | $(BUILD)
	gcc -std=c11 -Wall -Wextra -Iinclude \
	    tests/test_core.c src/pid.c src/protocol.c src/plant_sim.c src/menu.c src/safety.c src/sensor_fusion.c src/fan_monitor.c \
	    -o $(BUILD)/test_core -lm
	./$(BUILD)/test_core

# Voltímetro de bancada no A3 (programa separado; regrave o firmware principal depois)
diag-volt: | $(BUILD)
	$(CC) $(CFLAGS) $(LDFLAGS) diag/voltimetro.c src/uart.c -o $(BUILD)/voltimetro.elf
	$(OBJCOPY) -O ihex -R .eeprom $(BUILD)/voltimetro.elf $(BUILD)/voltimetro.hex

flash-diag: diag-volt
	$(AVRDUDE) -c arduino -p $(MCU) -P $(PORT) -b $(BAUD) -U flash:w:$(BUILD)/voltimetro.hex:i

clean:
	rm -rf $(BUILD)
