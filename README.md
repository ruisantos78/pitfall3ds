# Pitfall 3D — Nintendo 3DS

Native C++17 port of **Pitfall 3D** for the Nintendo 3DS family of systems.

## Features

- **Top Screen (400×240):** Hardware-accelerated 3D rendering via `citro3d` (PICA200 GPU) with native stereoscopic 3D slider support (`osGet3DSliderState()`). First-person arms render monoscopically for comfortable viewing in 3D mode.
- **Bottom Screen (320×240):** HUD, minimap, and interactive touch menus rendered with `citro2d`.
- **Audio:** Procedural sound effects via NDSP (`libctru`).
- **Assets & Memory:** Pre-baked voxel meshes and textures compiled via `picasso` (PICA200 vertex shaders) and `tex3ds`, with zero heavy allocations inside the main loop.

## Controls

| Input | Action |
|-------|--------|
| Circle Pad / D-Pad Up & Down | Move forward / backward (navigate menus) |
| A / B | Jump, grab/release vines, climb ladders, confirm (`B` also goes back in menus) |
| X / L / D-Pad Left & Right | Turn 180° (D-Pad Left/Right adjusts menu options) |
| Y | Toggle minimap |
| R (hold) | Peek / look around |
| START | Pause / resume / restart |
| SELECT | Mute / unmute audio |
| 3D Slider | Adjust stereoscopic 3D depth |
| Touch Screen | Interactive menus and settings |

## Repository Structure

```text
source/     C++17 game source code and PICA200 vertex shader (vshader.v.pica)
gfx/        Texture sources (warning_stripe.png, warning_stripe.t3s)
meta/       HOME Menu icon, banner image, and banner audio
scripts/    Asset and map data generation scripts
Makefile    devkitARM build system (.3dsx, .3ds, and .cia targets)
pitfall3d.rsf  ROM specification file for makerom
```

## Building

### Prerequisites

- **devkitPro** with `devkitARM`, `libctru`, `citro3d`, `citro2d`, `picasso`, `tex3ds`, `3dsxtool`, and `bin2s`
- `makerom`
- `bannertool`

Ensure `DEVKITPRO` and `DEVKITARM` are set in your environment (defaults to `/opt/devkitpro`).

### Build Commands

```bash
make        # Builds output/pitfall3d.3dsx, output/pitfall3d.3ds, and output/pitfall3d.cia
make clean  # Removes build/ and output/
```

## Outputs

- `output/pitfall3d.3dsx` — Homebrew Launcher executable
- `output/pitfall3d.3ds` — CCI ROM for flashcarts
- `output/pitfall3d.cia` — Installable CIA package (e.g., via FBI)
