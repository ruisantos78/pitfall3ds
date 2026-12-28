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

## Post-Processing (`docs/banner-diorama-raw.png` -> `meta/banner.png`)

1. Sampled background RGB from the four 5x5 image corners (`253.4, 254.0, 254.1`).
2. Applied exterior 4-connected BFS flood-fill from all border pixels (RGB distance `<= 28`, saturation `<= 22`, plus bright neutral floor shadow pixels in the lower 35% with luminance `>= 205` and saturation `<= 12`).
3. Removed enclosed near-white sky gaps in the upper 52% of the image (distance `<= 20`, saturation `<= 16`, component area `>= 400` px; removed `14310` pixels between the vine/rope and canopy) while preserving white teeth, eyes, and rings inside the diorama.
4. Computed soft anti-aliased alpha along the 1-2 px transition rim around removed background pixels and decontaminated white fringe RGB values (`(rgb - (1 - a) * bg) / a`, clamped to `0..255`).
5. Cropped to non-transparent bounding box (`alpha > 8`: `(176, 0, 891, 496)`), scaled proportionally to `173x120` (preserving exact aspect ratio inside `248x120`) using premultiplied-alpha `LANCZOS` resampling, and centered onto a transparent `256x128` RGBA canvas at offset `(41, 4)`.
6. Final alpha distribution: `18058` fully transparent (`alpha == 0`), `11764` fully opaque (`alpha == 255`), `2946` semi-transparent anti-aliased edge pixels.
