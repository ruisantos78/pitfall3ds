#!/usr/bin/env python3
"""
Generates Nintendo 3DS packaging assets and power-of-two textures:
  - meta/icon.png           (48x48 RGB/RGBA from pitfall3d/public/icon-192.png)
  - meta/banner.png         (256x128 PNG retro jungle banner)
  - meta/banner.wav         (1.2s 16-bit PCM mono 22050Hz Atari-style jingle)
  - gfx/warning_stripe.png  (64x64 diagonal yellow/black hazard stripes)
  - gfx/warning_stripe.t3s  (tex3ds descriptor)
"""
import math
import struct
import wave
from pathlib import Path
from PIL import Image, ImageDraw

SRC_ICON = Path("/Volumes/Users/ruisantos/Sandboxes/pitfall3d/public/icon-192.png")
PROJECT = Path("/Volumes/Users/ruisantos/Sandboxes/pitfall3ds")

def make_icon():
    img = Image.open(SRC_ICON).convert("RGBA")
    # Flatten onto dark jungle green so 3DS HOME icon has no stray alpha fringe
    bg = Image.new("RGBA", img.size, (18, 38, 16, 255))
    comp = Image.alpha_composite(bg, img).convert("RGB")
    icon = comp.resize((48, 48), Image.Resampling.LANCZOS)
    out = PROJECT / "meta/icon.png"
    icon.save(out)
    print(f"Wrote {out} ({icon.size})")

# Tiny 5x7 crisp bitmap font for the retro banner title
FONT = {
    'P': ["11110","10001","10001","11110","10000","10000","10000"],
    'I': ["11111","00100","00100","00100","00100","00100","11111"],
    'T': ["11111","00100","00100","00100","00100","00100","00100"],
    'F': ["11111","10000","10000","11110","10000","10000","10000"],
    'A': ["01110","10001","10001","11111","10001","10001","10001"],
    'L': ["10000","10000","10000","10000","10000","10000","11111"],
    '!': ["00100","00100","00100","00100","00100","00000","00100"],
    '3': ["11110","00001","00001","01110","00001","00001","11110"],
    'D': ["11110","10001","10001","10001","10001","10001","11110"],
    ' ': ["00000","00000","00000","00000","00000","00000","00000"],
    'N': ["10001","11001","10101","10011","10001","10001","10001"],
    'E': ["11111","10000","10000","11110","10000","10000","11111"],
    'S': ["01111","10000","10000","01110","00001","00001","11110"],
    'O': ["01110","10001","10001","10001","10001","10001","01110"],
    'R': ["11110","10001","10001","11110","10100","10010","10001"],
    'V': ["10001","10001","10001","10001","10001","01010","00100"],
    'X': ["10001","10001","01010","00100","01010","10001","10001"],
}

def draw_pixel_text(draw, text, x, y, scale, color, shadow=None):
    cx = x
    for ch in text:
        glyph = FONT.get(ch.upper(), FONT[' '])
        for r, row in enumerate(glyph):
            for c, bit in enumerate(row):
                if bit == '1':
                    if shadow:
                        draw.rectangle([cx + c*scale + 2, y + r*scale + 2,
                                        cx + (c+1)*scale + 1, y + (r+1)*scale + 1], fill=shadow)
                    draw.rectangle([cx + c*scale, y + r*scale,
                                    cx + (c+1)*scale - 1, y + (r+1)*scale - 1], fill=color)
        cx += 6 * scale

def make_banner():
    w, h = 256, 128
    img = Image.new("RGBA", (w, h), (22, 60, 26, 255))
    draw = ImageDraw.Draw(img)

    # Sky gradient
    for y in range(74):
        t = y / 74.0
        r = int(42 + t * 50)
        g = int(124 + t * 58)
        b = int(186 + t * 20)
        draw.line([(0, y), (w, y)], fill=(r, g, b, 255))

    # Distant jungle canopy silhouettes
    for tx in range(0, w, 22):
        draw.rectangle([tx, 16, tx + 10, 82], fill=(24, 70, 24, 255))
        draw.rectangle([tx - 6, 8, tx + 16, 40], fill=(38, 108, 34, 255))
        draw.rectangle([tx - 3, 2, tx + 13, 20], fill=(64, 148, 48, 255))

    # Dirt trail perspective trapezoid
    draw.rectangle([0, 74, w, h], fill=(36, 98, 28, 255))
    draw.polygon([(112, 74), (144, 74), (220, 128), (36, 128)], fill=(154, 118, 56, 255))
    for i in range(6):
        sy = 78 + i * 9
        draw.line([(0, sy), (w, sy)], fill=(20, 56, 18, 90), width=1)

    # Retro yellow frame
    draw.rectangle([2, 2, w - 3, h - 3], outline=(248, 216, 32, 255), width=3)
    draw.rectangle([7, 7, w - 8, h - 8], outline=(68, 160, 48, 255), width=1)

    # Gold title "PITFALL! 3D"
    title = "PITFALL! 3D"
    scale = 3
    tw = len(title) * 6 * scale - scale
    tx = (w - tw) // 2
    draw_pixel_text(draw, title, tx, 38, scale, (248, 216, 32, 255), shadow=(40, 20, 4, 255))

    sub = "RETRO VOXEL"
    s2 = 2
    sw = len(sub) * 6 * s2 - s2
    draw_pixel_text(draw, sub, (w - sw) // 2, 76, s2, (255, 250, 224, 255), shadow=(18, 32, 14, 255))

    out = PROJECT / "meta/banner.png"
    img.save(out)
    print(f"Wrote {out} ({img.size})")

def make_banner_wav():
    sr = 44100  # HOME banner audio must be 44100 Hz stereo
    # Exact SFX_TARZAN vine yell sequence from source/audio.cpp (1.40s)
    notes = [
        (100.0, 0.35),
        (175.0, 0.10), (210.0, 0.10),
        (175.0, 0.10), (210.0, 0.10),
        (175.0, 0.10), (210.0, 0.10),
        (210.0, 0.05), (175.0, 0.05),
        (175.0, 0.35),
    ]
    samples = []
    phase = 0.0
    for freq, dur in notes:
        n = int(sr * dur)
        for k in range(n):
            env = 1.0
            if k < 40:
                env = k / 40.0
            elif n - k < 160:
                env = (n - k) / 160.0
            phase += freq / sr
            val = 1.0 if (phase - math.floor(phase)) < 0.5 else -1.0
            samples.append(int(val * env * 29000))
    out = PROJECT / "meta/banner.wav"
    with wave.open(str(out), "wb") as wf:
        wf.setnchannels(2)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        stereo = [v for x in samples for v in (x, x)]
        wf.writeframes(struct.pack("<" + "h" * len(stereo), *stereo))
    print(f"Wrote {out} ({len(samples)} samples, {len(samples)/sr:.2f}s)")

def make_warning_stripe():
    size = 64
    img = Image.new("RGBA", (size, size), (255, 204, 0, 255))
    px = img.load()
    for y in range(size):
        for x in range(size):
            # Seamless repeating diagonal stripe (period = 16 px)
            if ((x + y) % 16) < 8:
                px[x, y] = (248, 212, 24, 255)
            else:
                px[x, y] = (20, 20, 20, 255)
    out_png = PROJECT / "gfx/warning_stripe.png"
    img.save(out_png)
    out_t3s = PROJECT / "gfx/warning_stripe.t3s"
    out_t3s.write_text("--atlas -f rgba8888 -z auto\nwarning_stripe.png\n", encoding="utf-8")
    print(f"Wrote {out_png} and {out_t3s}")

if __name__ == "__main__":
    make_icon()
    make_banner()
    make_banner_wav()
    make_warning_stripe()
