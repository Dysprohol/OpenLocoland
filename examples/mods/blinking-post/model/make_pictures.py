r"""The blinking post's two pictures, drawn here (no outside art): the post with a lamp that lights up and fades in 8
frames, and the pool of light under it, a colour box of the same 8 frames.

    python make_pictures.py <work folder>
    python tools\map_tool.py pack <work folder>\post examples\mods\blinking-post\vid\post.vid
    python tools\map_tool.py pack <work folder>\post_light examples\mods\blinking-post\vid\post_light.vid

The post is a sprite as map_tool.py unpacks one (frames.png, depth.png, frames.tsv, palette.tsv, vid.json): the game
stands an object on the middle of its frame, so the post's foot is on the frame's middle row, and each drawn pixel's
depth is 1024 + 8 x its height above that row. No shadow points: a thin post casts next to nothing. The light is a
colour box (imageFlags 0xa0, as the game's light spots, VID 555): one colour a frame, 0 none.
"""
import json
import os
import sys

from PIL import Image

OUT = sys.argv[1]
FRAMES, SPEED = 8, 100
BRIGHT = [1.0, 0.8, 0.6, 0.4, 0.2, 0.0, 0.0, 0.0]   # the lamp's light in each frame: lit at once, then fading
W, H = 24, 96
FOOT = H // 2                                      # the frame's middle row: where the game stands the object


def save_json(path, data):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        json.dump(data, f, indent=2)


# --- the post: a pole and a lamp head; palette 0 pole, 1 its lit side, 2 the lamp's rim, 10-17 the lamp's 8 lights
pal = [(0, 0, 0)] * 256
pal[0], pal[1], pal[2] = (70, 72, 78), (120, 124, 132), (40, 40, 44)
for k, b in enumerate(BRIGHT):
    pal[10 + k] = (int(60 + 195 * b), int(50 + 170 * b), int(30 + 60 * b))
sheet = Image.new("P", (W * FRAMES, H), 255)
depth = Image.new("I;16", (W * FRAMES, H), 0)
for k in range(FRAMES):
    x0 = k * W
    for y in range(14, FOOT + 1):             # the pole, 4 px wide
        for x in range(10, 14):
            sheet.putpixel((x0 + x, y), 1 if x == 10 else 0)
            depth.putpixel((x0 + x, y), 1024 + 8 * (FOOT - y))
    for y in range(5, 14):                    # the lamp head, 10 x 9 with a rim
        for x in range(7, 17):
            rim = y in (5, 13) or x in (7, 16)
            sheet.putpixel((x0 + x, y), 2 if rim else 10 + k)
            depth.putpixel((x0 + x, y), 1024 + 8 * (FOOT - y))
d = os.path.join(OUT, "post")
os.makedirs(d, exist_ok=True)
sheet.putpalette([c for rgb in pal for c in rgb])
sheet.save(os.path.join(d, "frames.png"))
depth.save(os.path.join(d, "depth.png"))
with open(os.path.join(d, "frames.tsv"), "w", encoding="utf-8", newline="\n") as f:
    f.write("frame\treference\tshadow\traw\n" + "".join(f"{k}\t\t\t\n" for k in range(FRAMES)))
with open(os.path.join(d, "palette.tsv"), "w", encoding="utf-8", newline="\n") as f:
    f.write("index\tred\tgreen\tblue\n" + "".join("%d\t%d\t%d\t%d\n" % (i, *pal[i]) for i in range(256)))
save_json(os.path.join(d, "vid.json"), {"chunks": ["HEAD", "PAL ", "DATA"], "imageFlags": "0xd", "frameSpeed": SPEED,
                                        "frameCount": FRAMES, "width": W, "height": H, "kind": "sprite",
                                        "sheet": {"columns": FRAMES, "cellWidth": W, "cellHeight": H},
                                        "transparentIndex": 255})

# --- the light under it: a warm colour, as bright as the lamp in each frame
d = os.path.join(OUT, "post_light")
os.makedirs(d, exist_ok=True)
with open(os.path.join(d, "colors.tsv"), "w", encoding="utf-8", newline="\n") as f:
    f.write("frame\tcolor\n")
    for k, b in enumerate(BRIGHT):
        f.write("%d\t0x00%02x%02x%02x\n" % (k, int(0xff * b), int(0xb8 * b), int(0x5d * b)))
save_json(os.path.join(d, "vid.json"), {"chunks": ["HEAD", "DATA"], "imageFlags": "0xa0", "frameSpeed": SPEED,
                                        "frameCount": FRAMES, "width": 2, "height": 2, "kind": "color"})
print("post and post_light written to", OUT)
