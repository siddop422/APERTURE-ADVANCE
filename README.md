# APERTURE ADVANCE — 3D STORY EDITION

A native Game Boy Advance homebrew portal-puzzle adventure. It uses a compact software polygon renderer with perspective projection, depth-tested triangles, low-poly 3D chambers, props, portals, a weighted cube, moving sentinels, and an original 12-chapter story.

## Performance design

The GBA has no dedicated 3D GPU. This game draws an 80×60 software 3D scene and scales it to the native 240×160 display. Solid box meshes use backface culling, the triangle rasterizer uses fixed-point edge/depth stepping, camera transforms are cached, and the game renders at a steady 30 Hz target while maintaining 60 Hz input and physics updates.

## Story campaign

Twelve connected chapters follow Subject ECHO as the AURA-9 testing AI turns a routine portal certification into a prison. ECHO discovers a forgotten service level, uncovers a falsified release record, reaches the reactor, breaks the AI's control network, and escapes to the surface.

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

Each chapter has briefing/completion dialogue, a distinct chamber layout, obstacles, portal panels, weighted-cube puzzles, and chapter progression.

## Controls

| GBA input | Action |
| --- | --- |
| D-pad Up / Down | Walk forward / backward |
| D-pad Left / Right | Turn |
| L / R | Strafe |
| A | Place blue portal on the blue panel |
| B | Place amber portal on the amber panel |
| SELECT | Pick up / drop weighted cube |
| START | Pause / resume |

While paused: **A** restarts the current chamber, **B** toggles Story Assist, and **START** resumes.

Portal aiming assistance changes the crosshair colour when the correct panel is in view. The HUD points toward the next panel, cube, pressure plate, or exit. Story Assist disables hazard and sentinel damage.

## Build

Requires `arm-none-eabi-gcc`, `arm-none-eabi-binutils`, and Python 3.

```sh
make clean all
```

Output: `build/aperture-advance.gba`.

GitHub Actions builds the ROM, checks the GBA cartridge header, launches it in mGBA in a headless smoke test, and attaches the ROM to the `v0.1.0` release on every successful push to `main`.

## Project structure

- `src/main.c` — software 3D renderer, fixed-point triangle rasterizer, backface culling, procedural meshes, gameplay, portal traversal, story, and HUD
- `src/start.S` — cartridge header and ARM7TDMI startup
- `gba.ld` — ROM/EWRAM memory layout
- `Makefile` — native GBA ROM build
- `tools/fix_header.py` — GBA header checksum
- `.github/workflows/build.yml` — build, mGBA launch test, and release upload

This is an original Portal-inspired GBA homebrew game, not a one-to-one copy of Valve's commercial game or its proprietary assets.
