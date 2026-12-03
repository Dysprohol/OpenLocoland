"""The example mod's own ground texture for the editor's Paint tool: textures\\shelled_earth.png.

Drawn here from numbers alone (no picture of the game or of anyone else): brown earth from a sum of
waves whose frequencies are whole numbers over the picture's side, so the picture tiles without a seam
when it is laid side by side, with a few shell craters - a dark scorched middle and a lighter rim -
measured round the picture's edges too. Python's standard library only:

    python examples\\mods\\mortar-test\\model\\make_texture.py [out.png]
"""
import math
import os
import struct
import sys
import zlib

SIZE = 128
# (x, y, radius) of the craters, in pixels; their distances wrap round the edges
CRATERS = [(30, 38, 13), (92, 20, 9), (78, 86, 16), (14, 104, 8), (118, 64, 7)]
# (fx, fy, amplitude, phase): whole frequencies over SIZE, so every wave tiles
WAVES = [(1, 2, 0.12, 0.4), (2, -1, 0.12, 1.9), (3, 5, 0.09, 2.7), (-5, 3, 0.09, 0.8), (7, -9, 0.07, 4.1),
         (11, 6, 0.06, 5.3), (-13, 17, 0.05, 3.3), (19, -23, 0.04, 1.2), (29, 31, 0.03, 2.2), (-37, 41, 0.03, 0.6)]


def grain(x, y):
    """A pixel's own small grain, the same at x and x + SIZE."""
    h = ((x % SIZE) * 374761393 + (y % SIZE) * 668265263) & 0xffffffff
    h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
    return ((h ^ (h >> 16)) & 255) / 255.0 - 0.5


def pixel(x, y):
    t = 0.0
    for fx, fy, a, ph in WAVES:
        t += a * math.sin(2 * math.pi * (fx * x + fy * y) / SIZE + ph)
    t += 0.22 * grain(x, y)
    r, g, b = 118 + 40 * t, 92 + 32 * t, 62 + 22 * t   # dry brown earth
    for cx, cy, cr in CRATERS:
        dx = min(abs(x - cx), SIZE - abs(x - cx))
        dy = min(abs(y - cy), SIZE - abs(y - cy))
        d = math.hypot(dx, dy * 1.25) / cr   # a little flattened, as the game's ground is seen
        if d < 1.0:   # the burnt hollow: darker toward the middle
            k = 0.45 + 0.55 * d * d
            r, g, b = r * k, g * k * 0.97, b * k * 0.92
        elif d < 1.35:   # the thrown-up rim: lighter
            k = 1.0 + 0.22 * (1 - abs(d - 1.15) / 0.2)
            r, g, b = r * k, g * k, b * k
    return tuple(max(0, min(255, int(round(c)))) for c in (r, g, b))


def png(path, w, h, rows):
    def chunk(kind, data):
        c = struct.pack(">I", len(data)) + kind + data
        return c + struct.pack(">I", zlib.crc32(kind + data) & 0xffffffff)
    raw = b"".join(b"\x00" + bytes(v for p in row for v in p) for row in rows)
    data = (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
            chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
    with open(path, "wb") as f:
        f.write(data)


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    out = sys.argv[1] if len(sys.argv) > 1 else os.path.join(here, "..", "textures", "shelled_earth.png")
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    png(out, SIZE, SIZE, [[pixel(x, y) for x in range(SIZE)] for y in range(SIZE)])
    print(out)


if __name__ == "__main__":
    main()
