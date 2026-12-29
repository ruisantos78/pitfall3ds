# 🤖 AGENTS.md — Developer & AI Agent Guide (Nintendo 3DS)

This document captures the architecture, gameplay invariants, real-hardware PICA200 / Nintendo 3DS rules, and build conventions for AI agents and developers working on **Pitfall 3D — Nintendo 3DS Edition**.

---

## 🧭 Project Overview

**Pitfall 3D (Nintendo 3DS)** is a native C++17 port of the first-person voxel game **Pitfall 3D** targeting real Nintendo 3DS hardware (`ARM11 MPCore` + `PICA200` GPU).

- **Repository:** `https://git.rscs.pt/ruisantos/pitfall3ds.git` (default branch: `main`)
- **Language / Standard:** C++17 (`-std=gnu++17 -fno-rtti -fno-exceptions`)
- **Toolchain:** `devkitARM`, `libctru`, `citro3d`, `citro2d`, `picasso`, `tex3ds`, `3dsxtool`, `bin2s`, `makerom`, `bannertool`
- **ROM Metadata:** `TitleID: 0x00040000050F3D00`, `ProductCode: CTR-P-PF3D`, `UniqueId: 0x50F3D`
- **High Score Path:** `sdmc:/3ds/pitfall3d/highscore.bin`
- **Build Command:** `make` (produces `.3dsx`, `.3ds`, and `.cia` in `output/`)

---

## 🌲 Inviolable Game Rules (Gameplay Constraints)

1. **Strictly One-Dimensional Movement (1D):**
   - Movement is locked along the `Z` axis (advancing toward `-Z`; more negative `Z` is ahead, more positive `Z` is behind).
   - No sideways strafing (`X`-axis player motion).
2. **Single Action Button & Automatic Vine Grab:**
   - `A` and `B` trigger jump, vine release/transfer, ladder climbing, and menu confirmation (`B` also goes back in menus).
   - Approaching or jumping into a swinging vine tip grabs it automatically.
   - **No center crosshair / aim reticle.**
3. **Crocodile Eye/Skull Immunity:**
   - Standing on the crocodile's eyes/head/back safe zone (`z <= croc.z + 0.8`) is immune to bites even while the jaw is open.
   - User-facing strings call this safe zone the **back** (`costas` in PT, `back` in EN), not "eyes".
4. **20m Opening Quicksand & Authentic 255-Screen Loop:**
   - The opening quicksand pit spans 20 meters (`radius = 10.0f`) split into `ModelLibrary::QS_SEGMENTS = 12` independent Z-segments.
   - Screen layouts come from the pre-generated authentic 255-screen bidirectional Atari 2600 LFSR table in `source/map_data.hpp`.
5. **Open Progressive Treasure Count:**
   - Do not cap or display a `/32` suffix on the treasure counter.
6. **Clean Top-Screen HUD (No Floating Status Banners):**
   - Do **not** add floating status text banners such as "grabbed vine", "underground", "tripped", or "warping". They were explicitly removed at user request.
7. **Zero Dynamic Allocations Inside `aptMainLoop()`:**
   - All world entity pools in `World` are fixed-capacity arrays (`MAX_ACTIVE_SCREENS`, `MAX_VINES`, `MAX_CROCS`, `MAX_ROLLING_LOGS`, `MAX_HAZARDS`, etc.).
   - All VBOs and audio PCM buffers are allocated once via `linearAlloc` during initialization and freed on shutdown.

---

## 🔧 Critical Nintendo 3DS / PICA200 Hardware Invariants (Real-Hardware Verified)

These rules come directly from real-3DS hardware testing and **must not** be regressed:

1. **Graphics Initialization Order (`source/main.cpp`):**
   Always initialize in this exact order:
   ```cpp
   gfxInitDefault();
   gfxSet3D(true);
   C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 4);
   C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
   ```
2. **Bottom Screen `citro2d` Rendering (`source/hud2d.cpp`):**
   `C2D_SceneBegin()` does **not** call `C2D_Prepare()`. Always perform:
   `C2D_TargetClear` → `C2D_Prepare()` → `C2D_SceneBegin()` → draw calls → `C2D_Flush()`.
   After switching back to 3D rendering on the top screen, restore the 3D shader/TexEnv state (`Renderer3D::restore3DState()`).
3. **TexEnv & Texture Unit Isolation (`source/renderer3d.cpp`):**
   After drawing any textured plane (`drawTexturedPlane()` for `warning_stripe`), immediately unbind texture unit 0 (`C3D_TexBind(0, nullptr)`), restore the vertex-color TexEnv, and call `C3D_DirtyTexEnv()`. Leaving texture state dirty causes untextured voxel meshes (notably the player arms) to flash yellow/black.
4. **Stereoscopic 3D Stability & Eye Comfort (`source/renderer3d.cpp`):**
   - Call `C3D_FrameSplit(0)` between render targets/eyes so toggling the 3D slider never freezes the PICA200 command queue.
   - Render world geometry with `Mtx_PerspStereoTilt`, but render first-person arms (`renderArms()`) with monoscopic `Mtx_PerspTilt` so close arms do not cause double vision.
   - Keep triangle budgets low (compact `TreeModel` ~120 triangles) and preserve surface vs. underground visibility culling.
5. **Watertight Ground, Pit Walls & Ladder Shafts (`source/models.cpp`, `source/world.cpp`):**
   - `buildGroundVariant()` tiles full 1.5m quads on 1.5m steps so no plank-like slits appear between rows.
   - Every pit — including rolling-log spike exit pits (`r == 1`, `centerZ = startZ - 2.25f`) — must include vertical inner dirt walls on both ends so neither normal nor inverted heading reveals see-through gaps.
   - `HOLE_SINGLE` and `HOLE_TRIPLE` shafts share consistent `half = 1.5f` dimensions and non-overlapping lower shaft walls (`y = -7.05..-1.35`) to eliminate edge gaps and z-fighting flicker.
6. **PICA200 Shader Assembly Rules (`source/vshader.v.pica`):**
   - `picasso` rejects constants/uniforms in `src2` and rejects two non-temp registers in a single instruction. Keep uniform/attribute operands ordered accordingly.
7. **ROM Specification (`pitfall3d.rsf`):**
   - Preserve `HandleTableSize: 0x200`, `MemoryType: Application`, `ResourceLimitCategory: Application`, `ReleaseKernelMajor: "02"`, `ReleaseKernelMinor: "33"`, and `DescVersion: 2`.
   - Do **not** add an invalid `DeviceType` field (rejected by `makerom`).

---

## 📁 File Structure & Module Responsibilities

```text
pitfall3ds/
├── Makefile                 # devkitARM build rules (.3dsx, .3ds, .cia)
├── pitfall3d.rsf            # makerom ROM specification (CCI & CIA)
├── README.md                # Player guide, controls, and build instructions
├── AGENTS.md                # This technical guide
├── gfx/
│   ├── warning_stripe.png   # Source texture (power-of-two friendly)
│   └── warning_stripe.t3s   # tex3ds conversion script
├── meta/
│   ├── icon.png             # SMDH icon (48×48)
│   ├── banner.png           # HOME Menu banner image
│   └── banner.wav           # HOME Menu banner audio
├── scripts/
│   ├── generate_map_data.py # Generates source/map_data.hpp from LFSR logic
│   └── generate_assets.py   # Generates meta/ and gfx/ source assets
└── source/
    ├── main.cpp             # Init order, readInputs(), aptMainLoop(), high score load
    ├── types.hpp            # Shared constants, enums, Settings, InputState
    ├── map_data.hpp         # Pre-baked 255-screen Atari 2600 LFSR table
    ├── voxel_mesh.hpp/.cpp  # Face-culled voxel builder & linearAlloc VBO wrapper
    ├── models.hpp/.cpp      # ModelLibrary pre-baked VBOs (ground variants, entities, arms)
    ├── vshader.v.pica       # PICA200 vertex shader (MVP, lighting, tint, distance fog)
    ├── renderer3d.hpp/.cpp  # Dual-eye citro3d renderer, culling, monoscopic arms pass
    ├── world.hpp/.cpp       # Fixed-capacity pools, screen streaming, TunnelCorridor
    ├── player.hpp/.cpp      # 1D FPS physics, vine/croc/ladder/warp/respawn logic
    ├── hud2d.hpp/.cpp       # Bottom-screen citro2d HUD, minimap, radar, touch menus
    └── audio.hpp/.cpp       # 8-channel NDSP procedural audio (16 SFX at 22050 Hz)
```

### Key Constants (`source/types.hpp`)

- World geometry: `SCREEN_LENGTH = 60.0f`, `PATH_WIDTH = 8.0f`, `TUNNEL_FLOOR_Y = -12.0f`, `CEIL_TOP_Y = -7.0f`, `PIT_FLOOR_Y = -1.0f`.
- Physics: `GRAVITY = 28.0f`, `JUMP_VELOCITY = 10.5f`, `RUN_SPEED = 9.0f`, `EYE_HEIGHT = 2.2f`, `CLIMB_SPEED = 7.0f`, `RESPAWN_DROP_HEIGHT = 12.0f`.
- Tunnel & warp: `TUNNEL_SPEED_MULT = 1.0f`, `EMPTY_TUNNEL_SPEED_MULT = 6.0f`, `TUNNEL_BRAKE_DECEL = 35.0f`, `WARP_SPEED = 60.0f`, `WARP_STOP_MARGIN = 6.0f`, `WARP_FOV = 95.0f`, `BASE_FOV = 65.0f`.
- Screen streaming: `KEEP_SCREENS_BEHIND = 1`, `KEEP_SCREENS_AHEAD = 2`, `MAX_ACTIVE_SCREENS = 6`.

---

## 🛠️ Build, Packaging & Release Policy

```bash
make        # Same as `make 3ds`: outputs .3dsx/.3ds/.cia in output/
make web    # Builds WebAssembly + WebGL2 + WebAudio bundle in web/dist/ via em++
make clean  # Removes build/, output/, and web/dist/
```

- Always run `make clean && make` after modifying headers/structs so object files never go stale.
- Both Nintendo 3DS and Web share `source/{types,map_data,world,player,voxel_mesh,models,gfx_math,gfx_backend,scene_renderer,audio_synth}.*`; platform glue lives in `source/{main,renderer3d,hud2d,audio}.*` (3DS) and `web/*` (Emscripten/WebGL2/WebAudio/HTML/JS).
- `build/`, `output/`, and `web/dist/` are gitignored. **Do not commit compiled binaries** (`.3dsx`, `.3ds`, `.cia`, `.elf`, `.shbin`, `.t3x`, `.smdh`, `.bnr`, `.wasm`).
- Compiled release artifacts are uploaded exclusively to **Gitea Releases** after maintainer approval on `main`.

---

## 📝 Code & Repository Conventions

- **English documentation:** All code comments, technical docs (`AGENTS.md`, `README.md`), and commit messages must be written in clear English.
- **Bilingual UI:** Keep user-facing HUD/menu strings bilingual (`LANG_PT` / `LANG_EN`).
- **No secrets:** Never commit `.env` files, tokens, passwords, or local credentials to the repository.
- **Git hygiene:** Use clean, descriptive commit messages and never rewrite shared branch history without maintainer approval.
