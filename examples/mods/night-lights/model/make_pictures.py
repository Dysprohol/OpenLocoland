r"""The night lights' two pictures, made here (no outside art): two lights, each a colour box of one frame - the tree's
pink-red pool and the beacon's pure red one.

    python make_pictures.py <work folder>
    python tools\map_tool.py pack <work folder>\tree_light examples\mods\night-lights\vid\tree_light.vid
    python tools\map_tool.py pack <work folder>\beacon_light examples\mods\night-lights\vid\beacon_light.vid

A colour box (imageFlags 0xa0, as the game's light spots, VID 555) is one colour a frame; the game draws it as a soft
round pool that brightens what lies under it by that colour.
"""
import json
import os
import sys

OUT = sys.argv[1]
LIGHTS = {"tree_light": 0xff0074, "beacon_light": 0xff0000}

for name, colour in LIGHTS.items():
    d = os.path.join(OUT, name)
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, "colors.tsv"), "w", encoding="utf-8", newline="\n") as f:
        f.write("frame\tcolor\n0\t0x00%06x\n" % colour)
    with open(os.path.join(d, "vid.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump({"chunks": ["HEAD", "DATA"], "imageFlags": "0xa0", "frameSpeed": 100, "frameCount": 1, "width": 2,
                   "height": 2, "kind": "color"}, f, indent=2)
print(", ".join(LIGHTS), "written to", OUT)
