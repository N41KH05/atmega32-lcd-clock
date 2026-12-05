MCU    ?= atmega32
F_CPU  ?= 1000000UL
CC      = avr-gcc
CFLAGS  = -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -Wall -Wextra -std=gnu99

clock.hex: clock.elf
	avr-objcopy -O ihex -R .eeprom $< $@

clock.elf: main.c lcd.c lcd.h
	$(CC) $(CFLAGS) -o $@ main.c lcd.c
	avr-size --format=avr --mcu=$(MCU) $@

# Change the programmer to match yours (usbasp, avrispmkII, ...)
flash: clock.hex
	avrdude -p m32 -c usbasp -U flash:w:$<

clean:
	rm -f clock.elf clock.hex

.PHONY: flash clean
