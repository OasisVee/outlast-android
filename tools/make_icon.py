#!/usr/bin/env python3
"""Generate clean-room night-vision camcorder launcher icons (no external deps)."""
import math, os, struct, zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RES = os.path.join(ROOT, "android", "app", "src", "main", "res")
DENSITIES = {
    "mipmap-mdpi": 48,
    "mipmap-hdpi": 72,
    "mipmap-xhdpi": 96,
    "mipmap-xxhdpi": 144,
    "mipmap-xxxhdpi": 192,
}

def write_png(path, w, h, rgba):
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw.extend(rgba[y * w * 4 : (y + 1) * w * 4])
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b"")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(png)

def render_icon(sz):
    buf = bytearray(sz * sz * 4)
    cx = cy = (sz - 1) * 0.5
    rad = sz * 0.46
    for y in range(sz):
        for x in range(sz):
            nx = (x - cx) / rad
            ny = (y - cy) / rad
            d = math.hypot(nx, ny)
            # Rounded square mask
            ax, ay = abs(nx), abs(ny)
            corner = max(0.0, ax - 0.68) ** 2 + max(0.0, ay - 0.68) ** 2
            inside = ax <= 0.96 and ay <= 0.96 and corner <= 0.28 ** 2
            if not inside:
                a = 0
                r = g = b = 0
            else:
                a = 255
                # Night-vision dark vignette + scanlines
                glow = max(0.0, 1.0 - d * 0.72)
                scan = 0.88 if (y % 4 == 0) else 1.0
                r = int((10 + 18 * glow) * scan)
                g = int((24 + 62 * glow) * scan)
                b = int((14 + 22 * glow) * scan)

                # Outer camcorder lens ring
                if abs(d - 0.54) < 0.055:
                    r, g, b = 120, 245, 118
                elif abs(d - 0.28) < 0.032:
                    r, g, b = 80, 200, 88
                elif d < 0.10:
                    r, g, b = 175, 255, 160

                # Viewfinder corner brackets
                in_b = (0.58 < ax < 0.80 and 0.73 < ay < 0.80) or (0.58 < ay < 0.80 and 0.73 < ax < 0.80)
                if in_b:
                    r, g, b = 148, 255, 138

                # Red REC dot in top-right
                rd = math.hypot(nx - 0.52, ny + 0.52)
                if rd < 0.11:
                    r, g, b = 235, 52, 46

            idx = (y * sz + x) * 4
            buf[idx] = max(0, min(255, r))
            buf[idx + 1] = max(0, min(255, g))
            buf[idx + 2] = max(0, min(255, b))
            buf[idx + 3] = a
    return buf

for folder, sz in DENSITIES.items():
    write_png(os.path.join(RES, folder, "ic_launcher.png"), sz, sz, render_icon(sz))
print("Generated Outlast launcher icons.")
