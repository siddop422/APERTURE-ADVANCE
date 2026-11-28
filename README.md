# APERTURE ADVANCE

A first-person portal-puzzle adventure built as a native Game Boy Advance ROM. It is designed for real GBA hardware and emulators such as mGBA.

**This is an original homebrew game inspired by first-person portal puzzles.** It uses original chamber layouts, code, story, and procedural visuals; it does not include Valve game assets, audio, maps, or source code.

## Play

- D-pad Up / Down: move forward / backward
- D-pad Left / Right: turn
- L / R: strafe
- A: place the blue portal on a marked portal panel
- B: place the amber portal on a marked portal panel
- SELECT: pick up / drop the energy cube when close
- START: pause / resume

Aim at the green portal-compatible wall panels to place portals. Walk into an active portal to emerge from its pair while keeping your momentum. Move the cube onto the floor plate to unlock the exit, then reach the marked exit door.

## Build

The project uses devkitARM-compatible GCC and GNU binutils. On a Debian/Ubuntu machine with the ARM embedded toolchain installed:

```sh
make
```

The resulting ROM is `build/aperture-advance.gba`. No external game assets or runtime dependencies are needed.

## Releases

Every push to `main` builds the ROM with GitHub Actions and publishes/updates the **Aperture Advance v0.1.0** GitHub Release with `aperture-advance.gba` attached. The build log and map file are also retained as workflow artifacts.

## Project structure

- `src/main.c` — raycaster, portal placement/traversal, player and cube physics, puzzles, HUD
- `src/start.S` — GBA cartridge header and ARM7TDMI startup
- `gba.ld` — GBA ROM / EWRAM memory layout
- `Makefile` — native ROM build
- `tools/fix_header.py` — computes the GBA header complement checksum
- `.github/workflows/build.yml` — build and release automation

## Notes

This is an early playable homebrew release, not a one-to-one reproduction of the commercial Portal game. The GBA's 240×160 display and ARM7TDMI hardware require a purpose-built, compact rendering and gameplay implementation.
