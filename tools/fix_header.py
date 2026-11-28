#!/usr/bin/env python3
import pathlib
import sys

path = pathlib.Path(sys.argv[1])
rom = bytearray(path.read_bytes())
if len(rom) < 0xC0:
    raise SystemExit("ROM is too small to contain a GBA header")
if rom[0xA0:0xAC] != b"APERTUREADV ":
    raise SystemExit("Unexpected cartridge title at 0xA0")
# GBA header complement checksum covers 0xA0 through 0xBC inclusive.
rom[0xBD] = (-sum(rom[0xA0:0xBD]) - 0x19) & 0xFF
path.write_bytes(rom)
if (sum(rom[0xA0:0xBE]) + 0x19) & 0xFF:
    raise SystemExit("GBA header checksum verification failed")
print(f"ROM OK: {len(rom):,} bytes; header checksum 0x{rom[0xBD]:02X}")
