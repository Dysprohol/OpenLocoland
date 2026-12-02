r"""Blender renders (color_NNN.png, height_NNN.png from render_mortar_gun.py) -> a sprite folder for map_tool.py pack.

    python to_vid.py <render folder> <vid folder> <frames>
    python tools\map_tool.py pack <vid folder> examples\mods\mortar-test\vid\mortar_gun.vid

What the game's own sprites hold (measured on them, docs/dev/mods.md "A picture of one's own"):
- the camera is pitched about 40.5 degrees and 1 px of height on screen is 1 height unit, so a pixel's height in px
  is Z * cos(theta) (Z = world height in Blender units = px);
- the depth picture holds 1024 + 8 * height px for every drawn pixel (VidConverter_GetShadow: value + 0x400);
- a shadow point is an outline pixel as (x, y + z, z), z = depth / 8 - 128, about every third pixel of the outline;
- imageFlags 0xd (a palette and the depth) like the game's vehicles, index 255 transparent, one palette of 255
  colours for all the frames.
"""
import json
import math
import os
import sys

import numpy as np
from PIL import Image

SRC, DST, FRAMES = sys.argv[1], sys.argv[2], int(sys.argv[3])
THETA = math.radians(40.5)
os.makedirs(DST, exist_ok=True)

colors, heights, masks = [], [], []
for k in range(FRAMES):
    c = np.array(Image.open(os.path.join(SRC, "color_%03d.png" % k)).convert("RGBA"))
    h = np.array(Image.open(os.path.join(SRC, "height_%03d.png" % k))).astype(float)   # 16-bit grey
    if h.max() <= 255:
        raise SystemExit("height_%03d.png is not 16-bit" % k)
    mask = (h > 0.5 * 65535 / 256) & (c[..., 3] > 0)   # (Z + 1) / 256: anything drawn is >= 1/256
    z_px = np.clip(h / 65535 * 256 - 1, 0, None) * math.cos(THETA)
    colors.append(c[..., :3])
    heights.append(np.where(mask, np.rint(1024 + 8 * z_px), 0).astype(np.uint16))
    masks.append(mask)
H, W = masks[0].shape

# one palette of 255 colours for all frames (index 255 = transparent)
drawn = np.concatenate([c[m] for c, m in zip(colors, masks)])
strip = Image.fromarray(drawn.reshape(1, -1, 3).astype(np.uint8))
q = strip.quantize(colors=255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
pal = q.getpalette()[:255 * 3]
pal += [0, 0, 0] * (256 - len(pal) // 3)


def outline(mask):
    """Moore-neighbour trace of the outer border, clockwise, starting top-left."""
    ys, xs = np.nonzero(mask)
    if not len(ys):
        return []
    i = np.lexsort((xs, ys))[0]
    start = (int(xs[i]), int(ys[i]))
    nb = [(-1, 0), (-1, -1), (0, -1), (1, -1), (1, 0), (1, 1), (0, 1), (-1, 1)]

    def inside(x, y):
        return 0 <= x < W and 0 <= y < H and mask[y, x]

    path, cur, back = [start], start, 0   # we entered start from its west
    while True:
        for s in range(8):
            d = (back + 1 + s) % 8
            nx, ny = cur[0] + nb[d][0], cur[1] + nb[d][1]
            if inside(nx, ny):
                back = (d + 4) % 8
                cur = (nx, ny)
                break
        else:
            return path   # a single pixel
        if cur == start or len(path) > 4 * W * H:
            return path
        path.append(cur)


cols = min(16, FRAMES)
rows_n = math.ceil(FRAMES / cols)
sheet = np.full((rows_n * H, cols * W), 255, np.uint8)
depth = np.zeros((rows_n * H, cols * W), np.uint16)
lines = ["frame\treference\tshadow\traw"]
for k in range(FRAMES):
    idx = np.array(Image.fromarray(colors[k].astype(np.uint8)).quantize(palette=q, dither=Image.Dither.NONE))
    idx = np.where(masks[k], idx, 255)
    y0, x0 = (k // cols) * H, (k % cols) * W
    sheet[y0:y0 + H, x0:x0 + W] = idx
    depth[y0:y0 + H, x0:x0 + W] = heights[k]
    pts = outline(masks[k])[::3]
    while len(pts) > 255:
        pts = pts[::2]
    shadow = []
    for x, y in pts:
        z = int(heights[k][y, x]) // 8 - 128
        shadow.append("%d,%d,%d" % (x, y + z, z))
    lines.append("%d\t\t%s\t" % (k, " ".join(shadow)))

img = Image.fromarray(sheet, "P")
img.putpalette(pal)
img.save(os.path.join(DST, "frames.png"))
Image.fromarray(depth).save(os.path.join(DST, "depth.png"))
open(os.path.join(DST, "frames.tsv"), "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
with open(os.path.join(DST, "palette.tsv"), "w", encoding="utf-8", newline="\n") as f:
    f.write("index\tred\tgreen\tblue\n")
    for i in range(256):
        f.write("%d\t%d\t%d\t%d\n" % (i, *pal[3 * i:3 * i + 3]))
json.dump({"chunks": ["HEAD", "PAL ", "DATA"], "imageFlags": "0xd", "frameSpeed": 71, "frameCount": FRAMES, "width": W,
           "height": H, "kind": "sprite", "sheet": {"columns": cols, "cellWidth": W, "cellHeight": H}, "transparentIndex": 255},
          open(os.path.join(DST, "vid.json"), "w"), indent=2)
print("frames", FRAMES, "cell", W, H, "depth", int(depth[depth > 0].min()), int(depth.max()))
