# APERTURE ADVANCE — 3D STORY EDITION

A native Game Boy Advance homebrew portal-puzzle adventure. The game uses a **software polygon renderer**: actual 3D coordinates, perspective projection, triangle rasterization, per-pixel depth testing, modeled rooms, props, portal frames, the weighted cube, sentinels, and a first-person portal device. It is written for the ARM7TDMI and the GBA's 240×160 display.

> The GBA has no dedicated 3D GPU. The game renders low-poly 3D in software at 120×80 and scales it to the GBA screen. This is polygonal 3D, not a raycasted 2D map or a browser simulation.

This is an original Portal-inspired story using original code, geometry, chamber layouts, and dialogue. It does not include proprietary Portal assets, dialogue, maps, or source code.

## Story campaign

Twelve connected chapters follow Subject ECHO as AURA-9 turns a routine portal certification into a prison. ECHO discovers a forgotten service level, uncovers a falsified release record, reaches the reactor, breaks the AI's control network, and escapes to the surface.

1. First Contact
2. Cube Protocol
3. Two Sides
4. Momentum
5. The Gallery
6. Sentinel
7. Service Level
8. The Archive
9. Reactor Ring
10. False Exit
11. AURA's Domain
12. The Last Test

Each chapter has briefing and completion dialogue, a distinct chamber layout, 3D geometry, obstacles, portal panels, and puzzle progression. Later chambers add sentinel models and hazard fields. The ending closes the story and permits a replay.

## Controls

| GBA input | Action |
| --- | --- |
| D-pad Up / Down | Walk forward / backward |
| D-pad Left / Right | Turn |
| L / R | Strafe |
| A | Place the blue portal on its matching panel |
| B | Place the amber portal on its matching panel |
| SELECT | Pick up / drop the weighted cube |
| START | Begin / continue story / pause |

Open aperture-advance.gba in mGBA. Map keyboard keys to the GBA buttons in mGBA's input settings.

## Build

Requires arm-none-eabi-gcc, arm-none-eabi-binutils, and Python 3.

```sh
make clean all
```

Output: build/aperture-advance.gba.

GitHub Actions builds the ROM, checks its cartridge header, launches it in mGBA in a headless smoke test, and attaches the ROM to the v0.1.0 release on every successful push to main.

## Hardware notes

The GBA has a 240×160 screen, an ARM7TDMI CPU, and no dedicated 3D GPU. To fit the hardware, the game uses a low-poly scene, a 120×80 software framebuffer, compact geometry, and a palette. The current portal surfaces are modeled in 3D and transfer player position, direction, and momentum; they are stylized portal apertures rather than a recursively rendered view of the destination room.

## Project structure

- src/main.c — software 3D renderer, triangle depth buffer, procedural meshes, player/cube physics, portal traversal, chapter story and puzzles
- src/start.S — cartridge header and ARM7TDMI startup
- gba.ld — ROM/EWRAM layout
- Makefile — GBA ROM build
- tools/fix_header.py — GBA header checksum
- .github/workflows/build.yml — build, mGBA launch test, release upload
