CC := arm-none-eabi-gcc
OBJCOPY := arm-none-eabi-objcopy
PYTHON := python3

CFLAGS := -mcpu=arm7tdmi -marm -O2 -std=c99 -ffreestanding -fno-builtin \
          -ffunction-sections -fdata-sections -fno-unwind-tables \
          -fno-asynchronous-unwind-tables -Wall -Wextra
ASFLAGS := -mcpu=arm7tdmi -marm
LDFLAGS := -nostdlib -Wl,-T,gba.ld -Wl,--gc-sections -Wl,--build-id=none \
           -Wl,-Map,build/aperture-advance.map

.PHONY: all clean
all: build/aperture-advance.gba

build:
	mkdir -p build

build/start.o: src/start.S | build
	$(CC) $(ASFLAGS) -c $< -o $@

build/main.o: src/main.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/aperture-advance.elf: build/start.o build/main.o gba.ld
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ build/start.o build/main.o -lgcc

build/aperture-advance.gba: build/aperture-advance.elf tools/fix_header.py
	$(OBJCOPY) -O binary $< $@
	$(PYTHON) tools/fix_header.py $@

clean:
	rm -rf build
