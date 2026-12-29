# 🕹️ ATARI PITFALL 3D — Nintendo 3DS Edition

A native C++17 **first-person (FPS)** port of **Pitfall 3D** for the Nintendo 3DS family of systems — recreating the timeless Atari 2600 classic **Pitfall!** with a retro voxel aesthetic rendered on real PICA200 hardware.

---

## ⚖️ Legal Notice — Fan Work, Non-Commercial

> **Pitfall!** and all related trademarks, characters, and intellectual property are the exclusive property of **Activision Publishing, Inc.** This project is an **independent fan recreation** created for educational and hobbyist purposes only. It is **not affiliated with, endorsed by, or sponsored by Activision** in any way.
>
> - No original Activision assets (graphics, audio, code) were copied or reverse-engineered. All visuals are original voxel art; all sound effects are synthesized procedurally via NDSP.
> - This project is **strictly non-commercial**: it is free to play, generates no revenue, and is distributed with no charge.
> - If you are a rights holder and have concerns about this project, please open an issue or contact the repository owner directly.

---

## ✨ Nintendo 3DS Features

- **Top Screen (400×240):** Hardware-accelerated 3D rendering via `citro3d` (PICA200 GPU) targeting 60 FPS, with native stereoscopic 3D slider support (`osGet3DSliderState()`). First-person arms render monoscopically for comfortable viewing in 3D mode.
- **Bottom Screen (320×240):** Crisp HUD, live minimap / underground tunnel radar, and interactive touch menus rendered with `citro2d` (bilingual PT/EN).
- **Procedural NDSP Audio:** 16 retro sound effects synthesized in memory at startup (no external sound-effect assets needed).
- **Authentic 255-Screen Loop:** Bidirectional LFSR map data (`source/map_data.hpp`) matching the original 255 Atari 2600 screens seamlessly in both directions.
- **Persistent High Score:** Automatically loaded/saved at `sdmc:/3ds/pitfall3d/highscore.bin`.

---

## 🎮 Controls & Mechanics

| Input | Action |
|-------|--------|
| Circle Pad / D-Pad Up & Down | Move forward / backward along the corridor (navigate menus) |
| A / B | Jump, grab/release vines, climb ladders, confirm (`B` also goes back in menus) |
| X / L / D-Pad Left & Right | Turn 180° (D-Pad Left/Right adjusts menu options) |
| Y | Toggle minimap |
| R (hold) | Peek / look around |
| START | Pause / resume / restart |
| SELECT | Mute / unmute audio |
| 3D Slider | Adjust stereoscopic 3D depth |
| Touch Screen | Interactive menus and settings |

### Core Mechanics

- **1D Corridor Movement:** Walk forward or backward down the jungle trail (no sideways strafing), just like the Atari 2600 original.
- **Automatic Vine Grab:** Jump toward a swinging vine to grab it automatically and launch across pits and lakes with momentum.
- **Crocodiles:** Cross ponds over their heads/backs while mouths are closed — standing on the back/eyes zone is safe even when a mouth opens.
- **Opening Quicksand:** A 20-meter segmented pit that opens from the center outward and closes from the edges inward; time your run along the closing front.
- **Underground Shortcuts & Dead-Ends:** Ladder shafts drop into a continuous tunnel beneath the jungle featuring scorpions, authentic brick dead-end walls, and high-speed transit/warp through empty tunnel stretches.
- **Rolling Logs & Spiked Exit Pits:** Logs roll down the trail toward spiked exit pits where they shatter; jumping over them keeps your score intact.
- **Treasures:** Collect gold bars, silver bars, diamond rings, and money bags with an open progressive counter.

---

## 📁 Repository Structure

```text
source/         Shared C++17 engine (world, player, voxel models, SceneRenderer, audio synth) + 3DS backend
web/            WebAssembly/WebGL2/WebAudio backend + responsive HTML/CSS/JS frontend (mobile + Xbox controller)
gfx/            Texture sources (warning_stripe.png, warning_stripe.t3s)
meta/           HOME Menu icon, banner image, and banner audio
scripts/        Asset and 255-screen LFSR map data generation scripts
Makefile        Unified devkitARM (3DS) and Emscripten (WebAssembly) build system
pitfall3d.rsf   ROM specification file for makerom
README.md       Project overview, controls, and build guide
AGENTS.md       Technical architecture and hardware guide for contributors & AI agents
```

---

## 🚀 Building from Source

### Prerequisites

- **devkitPro** with `devkitARM`, `libctru`, `citro3d`, `citro2d`, `picasso`, `tex3ds`, `3dsxtool`, and `bin2s`
- `makerom`
- `bannertool`
- Python 3 *(optional, only needed to regenerate assets or map tables)*

Ensure `DEVKITPRO` and `DEVKITARM` are set in your environment (defaults to `/opt/devkitpro`).

### Build Commands

```bash
make        # Same as `make 3ds`: builds output/pitfall3d.3dsx, .3ds, and .cia
make web    # Builds web/dist/ (pitfall3d.js, pitfall3d.wasm, HTML/CSS/JS) via Emscripten
make clean  # Removes build/, output/, and web/dist/
```

To run the WebAssembly build locally:

```bash
python3 -m http.server -d web/dist 8080
```

### Web Controls (Desktop, Mobile & Xbox Controller)

- **Keyboard:** `W`/`↑` and `S`/`↓` move, `Space`/`Enter` jump/vine/ladder, `A`/`D`/`←`/`→`/`X` turn 180°, `R`/`Shift` peek, `M`/`Y` toggle minimap, `P`/`Esc` pause, `L` mute.
- **Mouse:** Left-click jumps when touch controls are hidden.
- **Mobile Touch:** Auto-shown on touch devices (toggleable in Options): `▲`/`▼` move, `●` jump/action, `⇄` turn 180°.
- **Xbox / Gamepad API:** Left Stick / D-Pad Up-Down move, `A`/`B`/`RT`/`RB` jump/action/confirm, `X`/`Y`/`LB`/D-Pad Left-Right turn, `LT` peek, `Start` pause, `Back`/`Select` toggle minimap, plus menu navigation.

Optional regeneration scripts:

```bash
python3 scripts/generate_map_data.py
python3 scripts/generate_assets.py
```

---

## 📦 Output Formats & Installation

| File | Format | Usage |
|------|--------|-------|
| `output/pitfall3d.3dsx` | 3DSX | Homebrew Launcher (`sdmc:/3ds/pitfall3d/pitfall3d.3dsx`) |
| `output/pitfall3d.3ds` | CCI | Flashcart ROM |
| `output/pitfall3d.cia` | CIA | Installable package via FBI (`TitleID: 00040000050F3D00`, `ProductCode: CTR-P-PF3D`) |

> Compiled binaries (`build/` and `output/`) are excluded from Git and distributed via **Releases** rather than committed to the repository.
