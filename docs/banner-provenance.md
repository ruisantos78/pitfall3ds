# Banner Asset Provenance

## Overview

| Field | Value |
|---|---|
| Reference image | `docs/diorama-concept-v1.png` (`1024x1024`) |
| Raw generated output | `docs/banner-diorama-raw.png` (`1024x512`, RGB) |
| Final 3DS banner | `meta/banner.png` (`256x128`, RGBA) |
| Lemonade server | `http://cortana:13305` (remote ROCm host) |
| Endpoint | `POST /api/v1/images/edits` (multipart) |
| Model | `Flux-2-Klein-4B-TheNoise` |
| Seed | `42` |
| Requested size | `1024x512` |
| Response format | `b64_json` |
| Date generated | `2026-12-28` |

> Note: An initial attempt with `Qwen-Image-2.1-Turbo-INT8` timed out inside the `thenoise` backend after 60s (`HTTP 500`, `CURL error: Timeout was reached`). Switching to `Flux-2-Klein-4B-TheNoise` succeeded in 36s (`HTTP 200`).

## Exact Prompt

```text
Recompose this exact voxel Pitfall jungle diorama into a wide 2:1 horizontal banner composition suitable for a Nintendo 3DS HOME Menu banner. Keep the exact same voxel art style, colors, lighting, explorer swinging on a jungle vine in the center, voxel trees flanking left and right, glowing voxel campfire on the left bank, two green voxel crocodiles in the blue pond in the foreground, and golden bars, rings, and treasure bags on the right bank, arranged on a wider rectangular diorama slab so the entire scene fits naturally in 2:1 aspect ratio without stretching or cropping. The complete floating diorama must be fully inside the frame with clean margins on all four sides, isolated on a completely flat, solid pure white #FFFFFF background with NO cast floor shadow, NO vignette, NO border, and NO text.
```

## Post-Processing & Composition (`docs/banner-diorama-raw.png` -> `meta/banner.png`)

1. Extracted the floating diorama with transparent background: sampled corner RGB, ran 4-connected exterior BFS flood-fill (including subtle bright floor shadows in the lower 35%), removed enclosed upper-half sky gaps between vine and canopy (preserving white teeth, eyes, and rings), and applied soft anti-aliased alpha with white-fringe RGB decontamination.
2. Cropped to non-transparent bounds (`715x496`) and composited on a `1024x512` (4x supersampled) transparent RGBA canvas:
   - **Right side:** Diorama scaled proportionally to `623x432` and placed at `(395, 40)` so the campfire, explorer, crocodiles, and treasure remain fully visible.
   - **Left side (`PITFALL!`):** Rendered with `DejaVuSans-Bold.ttf` (`size=106`, horizontal condense `0.84x`), vertical golden-amber gradient (`#FFF699` -> `#F8D820` -> `#D47E10`), dark espresso outline (`#241105`, `11px`), and stepped 3D drop shadow (`#1C0C03`, `(10, 12)`), placed at `(16, 158)` (`441x111`).
   - **Overlapping bottom-right (`3DS`):** Rendered with `DejaVuSans-Bold.ttf` (`size=84`, horizontal condense `0.95x`), metallic white-silver gradient for `3D` (`#FFFFFF` -> `#E4EBF4` -> `#B4C2D4`), crimson-red gradient for `S` (`#FF5252` -> `#E51C23` -> `#A30B14`), dark outline (`#18181C`, `11px`), and stepped 3D drop shadow (`#0E0E12`, `(8, 9)`), placed at `(249, 235)` (`198x94`) overlapping the lower-right of `PITFALL!`.
3. Downsampled `1024x512` -> `256x128` RGBA using premultiplied-alpha `LANCZOS` resampling (`17006` transparent, `12108` opaque, `3654` semi-transparent edge pixels).
