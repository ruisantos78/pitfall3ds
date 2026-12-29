# 🕹️ Pitfall 3DS — Nintendo 3DS & WebAssembly Edition

**▶ Play online (WebAssembly): https://ruisantos78.github.io/pitfall3ds/**

A unified C++17 **first-person (FPS)** recreation of the Atari 2600 classic **Pitfall!** with a retro voxel aesthetic — built from a **single shared codebase** targeting both real **Nintendo 3DS** hardware (`devkitARM`, `citro3d`, `citro2d`, `NDSP`) and the **Web** (`Emscripten`, `WebGL2`, `Web Audio API`) with full Desktop, Mobile Touch, and Xbox Controller support.

---

## ⚖️ Legal Notice — Fan Work, Non-Commercial

> **Pitfall!** and all related trademarks, characters, and intellectual property are the exclusive property of **Activision Publishing, Inc.** This project is an **independent fan recreation** created for educational and hobbyist purposes only. It is **not affiliated with, endorsed by, or sponsored by Activision** in any way.
>
> - No original Activision assets (graphics, audio, code) were copied or reverse-engineered. All visuals are original voxel art; all sound effects are synthesized procedurally in memory.
> - This project is **strictly non-commercial**: it is free to play, generates no revenue, and is distributed with no charge.
> - If you are a rights holder and have concerns about this project, please open an issue or contact the repository owner directly.

---

## 📸 Nintendo 3DS Screenshots

Real-hardware captures running on Nintendo 3DS:

### Top Screen (3D Gameplay)

| Crocodiles & Cloud Canopy | Vine Swing over Tar Pit | Underground Tunnel & Running Fist |
|:-------------------------:|:-----------------------:|:---------------------------------:|
| ![Symmetric crocodiles and overhead cloud-fog canopy](docs/screenshots/3ds-crocodiles.png) | ![Swinging on the vine toward a rattlesnake](docs/screenshots/3ds-vine-swing.png) | ![Underground scorpion tunnel with Mirror's Edge-style running fist](docs/screenshots/3ds-underground.png) |

### Bottom Screen (HUD, Minimap & Menus)

| HUD & Side-View Sonar Minimap | Pause Menu |
|:-----------------------------:|:----------:|
| ![Bottom-screen HUD with 40:00 timer and sonar minimap](docs/screenshots/3ds-hud-minimap.png) | ![Interactive pause menu](docs/screenshots/3ds-pause-menu.png) |

---

## ✨ Features

### Nintendo 3DS
- **Top Screen (400×240):** Hardware-accelerated 3D rendering via `citro3d` (PICA200 GPU) targeting 60 FPS with native stereoscopic 3D slider support (`osGet3DSliderState()`). First-person arms render monoscopically for comfortable viewing in 3D mode.
- **Bottom Screen (320×240):** Crisp HUD, dual-mode surface / current-screen underground minimap, and interactive touch menus rendered with `citro2d` (bilingual EN/PT, defaulting to EN).
- **Procedural NDSP Audio:** 16 retro Atari TIA-style sound effects synthesized in memory at startup via shared `source/audio_synth.hpp`.
- **HOME Menu Packaging:** Official `Nintendo` boot logo, custom 48×48 icon, 256×128 voxel diorama banner, and 44.1 kHz stereo banner yell audio.
- **Persistent High Score:** Automatically loaded and saved at `sdmc:/3ds/pitfall3d/highscore.bin`.

### WebAssembly (Desktop, Mobile & Xbox Controller)
- **Single-Engine Parity:** Runs the exact same C++17 simulation, voxel models, 3D scene renderer, and procedural audio synthesizer compiled to WebAssembly (`~272 KB` total static bundle — no `SharedArrayBuffer` or COOP/COEP headers required).
- **WebGL2 Renderer:** `#version 300 es` shader matching `vshader.v.pica` 1:1 (Lambert + ambient lighting, tinting, distance fog, and procedural diagonal warning stripe texture).
- **Web Audio API:** Unlocked on first user gesture with all 16 pre-synthesized SFX buffers.
- **Responsive Retro UI:** Optional CRT scanlines overlay, fullscreen toggle, bilingual EN/PT interface, `localStorage` persistence, **Head Bob** comfort toggle (disables camera bobbing on large screens while keeping footsteps and running fist animation), and dual-mode 2D canvas minimap.
- **Portrait Mobile Framing:** Automatically tucks first-person arm spacing slightly inward on narrow portrait screens while preserving full spacing on widescreen and 3DS.

### Shared Gameplay Highlights
- **40:00 Game Timer:** Extended countdown timer (`GAME_TIMER_SECONDS = 2400.0f`).
- **Authentic 255-Screen Loop:** Bidirectional LFSR map table (`source/map_data.hpp`) recreating all 255 Atari 2600 screens seamlessly in both directions.
- **1D Corridor Movement & Automatic Vine Grab:** Strictly forward/backward movement along the jungle trail; jump toward a swinging vine to grab it automatically and launch across hazards.
- **Symmetric Crocodiles & Interlocking Teeth:** X-centered skull/jaw aligned cleanly with eyes, interlocking non-overlapping white teeth, and red upper mouth-roof plates visible only when the jaws open. Standing on the back/eyes zone stays safe even when the mouth opens.
- **Opening Quicksand:** A 20-meter segmented pit that opens from the center outward and closes from the edges inward (`openDur = 1.8s`, `closedDur = 1.6s`, `opening/closing = 0.9s`).
- **Underground Shortcuts & Current-Screen Radar:** Ladder shafts drop into a continuous tunnel with moving scorpions, brick dead-end walls, and high-speed transit through empty stretches. The underground minimap focuses solely on the current screen (ceiling/floor, open shafts, visible ladders, brick walls, moving scorpions, and Harry's vertical position).
- **Mid-Air Ladder Catch:** Underground visible ladders can be grabbed while jumping (either by pressing `A`/`B` mid-air or automatically when passing through the shaft).
- **First-Person Arms:** Mirror's Edge-style bottom-up alternating running fists (elbows/sleeves kept below the screen edge, hidden when idle, natural shoulder spacing), classic single-fist jump pose, and exact vine-bar grip alignment.
- **Overhead Cloud-Fog Canopy:** Layered translucent mist and drifting cloud billows above the trees so falling logs emerge from clouds and vine stalks disappear into the canopy.
- **Rolling Logs, Spiked Exit Pits & Treasures:** Logs roll down the trail and shatter in spiked exit pits; collect gold bars, silver bars, diamond rings, and money bags.

---

## 🎮 Controls

### Nintendo 3DS

| Input | Action |
|-------|--------|
| Circle Pad / D-Pad Up & Down | Move forward / backward along the corridor (navigate menus) |
| A / B | Jump, grab/release vines, climb ladders (including mid-air), confirm (`B` goes back in menus) |
| X / L / D-Pad Left & Right | Turn 180° (D-Pad Left/Right adjusts menu options) |
| Y | Toggle minimap |
| R (hold) | Peek / look down |
| START | Pause / resume / restart |
| SELECT | Mute / unmute audio |
| 3D Slider | Adjust stereoscopic 3D depth |
| Touch Screen | Interactive menus and settings |

### Web (Desktop, Mobile & Xbox Controller)

- **Keyboard:** `W`/`↑` and `S`/`↓` move, `Space`/`Enter` jump/vine/ladder, `A`/`D`/`←`/`→`/`X` turn 180°, `R`/`Shift` peek, `M`/`Y` toggle minimap, `P`/`Esc` pause, `L` mute.
- **Mouse:** Left-click jumps when touch controls are hidden.
- **Mobile Touch:** Auto-shown on touch/coarse-pointer devices (toggleable in Options): `▲`/`▼` move, `●` jump/action, `⇄` turn 180°, plus top-right pause button.
- **Xbox / Gamepad API:** Left Stick / D-Pad Up-Down move, `A`/`B`/`RT`/`RB` jump/action/confirm, `X`/`Y`/`LB`/D-Pad Left-Right turn, `LT` peek, `Start` pause/resume, `Back`/`Select` toggle minimap, plus D-Pad/Stick menu navigation.

---

## 📁 Repository Structure

```text
source/
  types.hpp, map_data.hpp     Shared constants, Settings, InputState, 255-screen LFSR table
  world.{hpp,cpp}             Fixed-capacity entity pools, screen streaming, TunnelCorridor
  player.{hpp,cpp}            1D FPS physics, vines, crocs, mid-air ladders, arms animation
  voxel_mesh.{hpp,cpp}        Face-culled voxel mesh builder (platform allocators)
  models.{hpp,cpp}            Pre-baked voxel models (ground, trees, crocs, quicksand, arms)
  gfx_math.hpp                Shared column-major matrix math (citro3d / WebGL2)
  gfx_backend.hpp             Thin GPU abstraction shared by 3DS and WebGL2
  scene_renderer.{hpp,cpp}    Shared 3D scene pass (world, entities, cloud canopy, arms)
  audio_synth.hpp             Shared procedural Atari TIA-style synthesizer (16 SFX)
  vshader.v.pica              PICA200 vertex shader (3DS)
  main.cpp, renderer3d.*,     Nintendo 3DS platform layer (citro3d, citro2d, NDSP, HID)
  hud2d.*, audio.*
web/
  gfx_webgl2.cpp              WebGL2 (#version 300 es) GfxBackend driver
  audio_web.cpp               Web Audio API driver using shared audio_synth.hpp
  main_web.cpp                WASM entry point and exported web_* API
  index.html, style.css,      Responsive retro UI (Keyboard + Mouse + Mobile + Xbox)
  app.js, favicon.svg
.github/workflows/pages.yml   Automatic GitHub Pages deployment for web/dist/
gfx/                          Source textures (warning_stripe.png, warning_stripe.t3s)
meta/                         3DS HOME Menu icon, banner image, and banner audio
scripts/                      Asset and 255-screen LFSR map data generation scripts
Makefile                      Unified devkitARM (3DS) and Emscripten (Web) build system
pitfall3d.rsf                 ROM specification file for makerom
AGENTS.md                     Technical architecture and hardware invariants guide
```

---

## 🚀 Building from Source

### Prerequisites

- **For Nintendo 3DS (`make` / `make 3ds`):**
  - **devkitPro** with `devkitARM`, `libctru`, `citro3d`, `citro2d`, `picasso`, `tex3ds`, `3dsxtool`, and `bin2s`
  - `makerom` and `bannertool`
  - Ensure `DEVKITPRO` and `DEVKITARM` are set (defaults to `/opt/devkitpro`).
- **For WebAssembly (`make web`):**
  - **Emscripten** (`em++` on `PATH` — `devkitARM` is **not** required for Web builds).
- **Optional:** Python 3 (only needed to regenerate `source/map_data.hpp` or `meta/`/`gfx/` assets).

### Build Commands

```bash
make        # Same as `make 3ds`: builds output/pitfall3d.3dsx, .3ds, and .cia
make web    # Builds web/dist/ (pitfall3d.js, pitfall3d.wasm, HTML/CSS/JS) via Emscripten
make run    # Builds web/dist/ and serves it locally at http://localhost:8080 (override with WEB_PORT=...)
make clean  # Removes build/, output/, and web/dist/
```

Optional regeneration scripts:

```bash
python3 scripts/generate_map_data.py
python3 scripts/generate_assets.py
```

### GitHub Pages Auto-Deploy

The repository includes [`.github/workflows/pages.yml`](.github/workflows/pages.yml), which installs Emscripten (`mymindstorm/setup-emsdk@v14`), runs `make web`, and deploys `web/dist/` to GitHub Pages on every push to `main` (and via manual `workflow_dispatch`).

In your GitHub mirror repository, set **Settings → Pages → Source** to **GitHub Actions**.

---

## 📦 Output Formats & Installation

| Target | Output | Usage |
|--------|--------|-------|
| 3DSX | `output/pitfall3d.3dsx` | Homebrew Launcher (`sdmc:/3ds/pitfall3d/pitfall3d.3dsx`) |
| CCI | `output/pitfall3d.3ds` | Flashcart ROM |
| CIA | `output/pitfall3d.cia` | Installable package via FBI (`TitleID: 00040000050F3D00`, `ProductCode: CTR-P-PF3D`) |
| Web | `web/dist/` | Static WebAssembly bundle deployable to GitHub Pages or any HTTP server |

> Compiled outputs (`build/`, `output/`, and `web/dist/`) are excluded from Git. Nintendo 3DS release binaries are distributed via **Releases**.
