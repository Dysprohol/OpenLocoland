r"""Random runs of the editor's ground and liquid tools in the test rig, with checks after them.

A seed gives a repeatable series of steps on a new 1024 x 768 map: Ground height in every mode (raise and lower, FLATTEN,
SMOOTH, RAMP, ROUGH, REPAIR) with random size, strength and edge, the Water tool's kinds laid and taken away, the Region
tool's sheets, Paint with random textures, size, strength and edge (left and right button), undo and redo, save and load,
and now and then the Water tool's eraser over the whole working area. At checkpoints the map is saved and exported, and the
exports are checked offline:

  depth     the picture's depth agrees with the GRID's ground seen at each pixel: Check the track's own count (the Menu),
            0 px over or under it - a liquid's shore and a relief drawn into the picture are left out there
  marks     every liquid's effect mark (bubbles, smoke, circles) stands over a tile of its level, on water
  erased    after the eraser over the whole area: no liquid tile and no effect mark left in it
  columns   no stretched texture: no run of 16 or more equal pixels down a column of the picture beyond the fresh map's
  undo      undo after a step gives the map before it (the picture byte for byte, the GRID, the objects as a set); redo
            after undo the map after it
  paint     after a Paint stroke (a checkpoint right before it and right after it): the colours changed only within the
            brush's trail - the disks of its radius along the drag, in the picture's pixels (Paint lays a disk round the
            screen point under the cursor) -, no straight edge along x or y longer than 24 px in the change that the
            trail's own outline does not have (a rectangle of paint), the depth not changed (either button), and the
            edge as the brush's EDGE says: HARD as strong at its rim as inside, SOFT fading with no step in it
            and, at full strength, the trail's inside painted all over - no rim or patch of the old ground left in it
            (a liquid's shore included), the liquids' tiles and sheets not moved
  restored  a trail painted, a liquid laid over it and the whole area erased in the same session: where the ground is
            back at its height, its colours are the painted ones
  whole     at the seed's end Ctrl+Z as far as the history goes gives the map at the history's start (the new map, or the
            last load: a load starts the history again) and Ctrl+Y all the way the map at the end, the same as `undo`
  reverse   a change and the tool's own way back (the Water eraser over a lake of this session, Paint's right button over
            its trail, a Region sheet taken away with Shift+drag, FLATTEN back to the ground's level) against the map before the change:
            colour px, depth px, GRID cells and objects that differ, into the run's table (reverse.md); a way back that
            should give the map back exactly (the eraser, the sheet, FLATTEN's GRID) fails when it does not
  relief    (--relief) on a map without liquids every pixel's depth within 2 levels of the GRID's ground it shows,
            worked out here from the export with the editor's walk - no part of the picture left out (Check the track's
            count leaves out its 128 px squares agreeing with their ground under 90 %)
  band      (--relief) the same for the band under the last row (down to the frame), which Check the track does not count

    python tools/ground_fuzz.py run --game build\X [--seeds 1-5] [--steps 30] [--name fuzz] [--timeout 60] [--weights ..]
    python tools/ground_fuzz.py run --relief --game build\X [--seeds 1-5]   (also pits filled by a drag, and the checks
                                                                            relief and band; a seed's steps differ then)
    python tools/ground_fuzz.py run --dense --game build\X --seeds 21 --steps 45 [--name dense]   (see "the dense scenario")
    python tools/ground_fuzz.py check <folder of a run>
    python tools/ground_fuzz.py steps --seed 3 [--steps 30] [--weights ..]   (prints the seed's steps, for a run by hand)
    python tools/ground_fuzz.py minimise --game build\X --seed 3 [--steps 30] [--name fuzzmin] [--tries 20] [--weights ..]

`--weights height=0,paint=40` changes how often each kind of step comes (0 leaves it out). A new tool's step is one
function registered with @step and its own rules one function with @check (see "the steps" and "the checks" below);
the rest takes them as it is.

`run` starts one rig job (tools\rig\rig.ps1 -Job script -Shared) for all the seeds, one new map each, and checks it; the
quick run is 5 seeds of 30 steps (about 25 minutes in the rig); a long one takes more seeds as more jobs, by hand. A failed
check names the seed, the step and the steps up to it, and keeps the exports before and after it in the run's folder.
`minimise` cuts a failing seed's steps down to a shorter series that still fails (each try a rig run).
The game is never started on this computer: the rig runs it in Windows Sandbox.
"""
import argparse, glob, hashlib, json, math, os, random, re, subprocess, sys, tempfile, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
MAP_TOOL = os.path.join(HERE, "map_tool.py")
RIG = os.path.join(HERE, "rig", "rig.ps1")
GUEST = os.path.join(HERE, "rig", "guest", "editor_steps.ps1")

AREA = (160, 130, 860, 520)          # the working area on the screen at camera 0, 0 (1024 x 768, the map at level 70)
TILES = {199: "dark water", 204: "light water", 205: "swamp", 229: "swamp 2", 293: "lava"}
SHEETS = {750}                       # the Region tool's own (light water region)
MARKS = {504, 510, 206, 337, 441}    # the liquids' effect marks (generators), a level over their liquid
# the editor's rows at 1024 x 768 (the y of the row, the x of each button)
HEIGHT_MODES = {"raise": 90, "flatten": 185, "smooth": 260, "ramp": 330, "rough": 390, "repair": 455}
HEIGHT_ROW = {"size-": 600, "size+": 650, "strength-": 750, "strength+": 795, "soft": 905, "hard": 958}
WATER_KINDS = {"light": 235, "dark": 390, "swamp": 518, "swamp2": 630, "lava": 745}
SHEET_KINDS = {"light": 280, "dark": 435, "swamp": 583, "swamp2": 690, "lava": 815}   # MAKES: REGION, then the kinds
PAINT_ROW = {"size-": 471, "size+": 530, "strength-": 609, "strength+": 670, "soft": 812, "hard": 868}
TOOLS = {"height": 327, "paint": 368, "water": 409, "region": 450}


def point(r):
    return r.randint(AREA[0], AREA[2]), r.randint(AREA[1], AREA[3])


def line(r, longest=320):
    x0, y0 = point(r)
    a = r.uniform(0, 2 * math.pi)
    n = r.randint(30, longest)
    x1 = max(AREA[0] - 60, min(AREA[2] + 60, int(x0 + n * math.cos(a))))
    y1 = max(AREA[1] - 60, min(AREA[3] + 60, int(y0 + n * math.sin(a))))
    return f"{x0}:{y0}-{x1}:{y1}"


BAR_TOP = 580    # the lowest screen row a drag goes to: the tools' rows start under it
EDGE = None   # --edge: the share of drags made over the map's edge (None: 0.15)
EDGE_VIEW = 200   # the view an edge stroke is drawn in: the map's right and bottom edges at screen 824, 568


def edge_line(r):
    """A drag (the picture's pixels) from a point of the area over the map's right or bottom edge or its corner. The
    mouse at the screen's edge scrolls the view, so such a drag is made with the view at EDGE_VIEW, EDGE_VIEW, where
    those edges are inside the screen (drag())."""
    x0, y0 = r.randint(300, AREA[2]), r.randint(260, AREA[3])
    x1, y1 = r.choice([(1040, r.randint(260, 760)), (r.randint(300, 1010), 784), (1040, 784)])
    return f"{x0}:{y0}-{x1}:{y1}" if r.random() < 0.5 else f"{x1}:{y1}-{x0}:{y0}"


def drag(button, seg):
    """A drag's rig steps; one over the map's right or bottom edge in the view moved for it, and the view back."""
    x0, y0, x1, y1 = segment(seg)
    if max(x0, x1) <= 1000 and max(y0, y1) <= AREA[3] + 60:
        return f"{button}{seg}@2"
    v = EDGE_VIEW
    return f"V{v}:{v}@2,{button}{x0 - v:.0f}:{y0 - v:.0f}-{x1 - v:.0f}:{y1 - v:.0f}@2,V0:0@2"


def segment(text):
    (x0, y0), (x1, y1) = [tuple(map(float, e.split(":"))) for e in text.split("-")]
    return x0, y0, x1, y1


# ---- the steps ----
#
# A kind of step is a function registered with @step(name, weight): given the seed's random numbers `r` and the seed's
# context `c` (c.seed, c.map, c.save - the save step), it returns the actions it adds, each (label, the rig's steps, tag):
# a tag None for an action, or a checkpoint's - "point" (the checks every checkpoint has), "erased", "undo", "redo", or a
# new kind's own, which its checks look for. A checkpoint's action is the save step: steps_of adds Check the track and the
# export after it. The weights pick a step's kind; `--weights name=w,...` changes them for a run (0 leaves a kind out), and
# a new kind is one more function here and, if it brings its own rules, one more @check below - the generator, the run,
# the checks and `minimise` take it as they are.

STEPS = {}   # name -> [weight, function], in the order the random numbers pick them


def step(name, weight):
    def add(f):
        STEPS[name] = [weight, f]
        return f
    return add


class Context:
    def __init__(self, seed):
        self.seed = seed
        self.map = f"maps\\fz{seed}\\fz{seed}.map"
        self.save = f"S{self.map}@3"
        self.radius, self.strength = 40, 5   # Paint's and Water's brush (px) and Paint's strength, as the editor starts
        self.spots = []                     # screen points where liquids, sheets and hills were laid: paint goes there too

    def checkpoint(self, tag="point"):
        return ("checkpoint", self.save, tag)

    def press(self, button):
        if button in ("size-", "size+"):
            self.radius = max(8, min(200, self.radius + (8 if button == "size+" else -8)))
        elif button in ("strength-", "strength+"):
            self.strength = max(1, min(5, self.strength + (1 if button == "strength+" else -1)))

    def spot(self, r):
        return r.choice(self.spots[-6:]) if self.spots and r.random() < 0.7 else point(r)

    def near_line(self, r):
        """A drag through a place something was laid (a liquid's shore, a sheet, a hill) or anywhere; now and then from a
        map's edge or corner."""
        if r.random() < (0.15 if EDGE is None else EDGE):
            return edge_line(r)
        if not self.spots or r.random() < 0.4:
            return line(r)
        x, y = r.choice(self.spots[-6:])
        a, n = r.uniform(0, 2 * math.pi), r.randint(40, 220)
        x0, y0 = int(x - n / 2 * math.cos(a)), int(y - n / 2 * math.sin(a))
        x1, y1 = int(x + n / 2 * math.cos(a)), int(y + n / 2 * math.sin(a))
        cl = lambda v, lo, hi: max(lo, min(hi, v))
        return f"{cl(x0, 16, 1000)}:{cl(y0, 16, AREA[3] + 60)}-{cl(x1, 16, 1000)}:{cl(y1, 16, AREA[3] + 60)}"

    def laid(self, seg):
        (x0, y0), (x1, y1) = [map(int, e.split(":")) for e in seg.split("-")]
        self.spots.append(((x0 + x1) // 2, (y0 + y1) // 2))


def brush_row(r, row, y, choices=("size-", "size+", "strength-", "strength+")):
    out = [f"k{row[r.choice(choices)]}:{y}@1" for _ in range(r.randint(0, 3))]
    return out + [f"k{row[r.choice(['soft', 'hard'])]}:{y}@1"]


@step("height", 30)
def height_step(r, c):
    mode = r.choice(list(HEIGHT_MODES))
    s = [f"k{TOOLS['height']}:698@1", f"k{HEIGHT_MODES[mode]}:659@1"] + brush_row(r, HEIGHT_ROW, 659)
    how = r.random()
    if how < 0.4:
        x, y = point(r)
        s += [f"k{x}:{y}@1"] * r.randint(1, 4)
        c.spots.append((x, y))
    else:
        seg = line(r) if r.random() < (0.85 if EDGE is None else 1 - EDGE) else edge_line(r)
        s.append(drag('l' if how < 0.8 else 'b', seg))
        c.laid(seg)
    return [(f"height {mode}", ",".join(s), None)]


@step("water", 18)
def water_step(r, c):
    kind = r.choice(list(WATER_KINDS))
    seg = line(r) if r.random() < (0.85 if EDGE is None else 1 - EDGE) else edge_line(r)
    c.laid(seg)
    return [(f"water {kind}", f"k{TOOLS['water']}:698@1,k{WATER_KINDS[kind]}:659@1,{drag('l', seg)}", None)]


@step("rekind", 5)
def rekind_step(r, c):
    # a liquid laid, then another kind drawn over it along the same line (the rule C: a stroke changes the kind)
    a, b = r.sample(list(WATER_KINDS), 2)
    seg = line(r)
    c.laid(seg)
    w = f"k{TOOLS['water']}:698@1"
    return [(f"rekind {a} -> {b}", f"{w},k{WATER_KINDS[a]}:659@1,l{seg}@2,k{WATER_KINDS[b]}:659@1,l{seg}@2", None)]


@step("lakes", 4)
def lakes_step(r, c):
    # two kinds side by side, the second a little higher up the screen (another ground, another level)
    a, b = r.sample(list(WATER_KINDS), 2)
    x0, y0, x1, y1 = segment(line(r, 200))
    d = r.randint(50, 90)
    s1, s2 = f"{x0:.0f}:{y0:.0f}-{x1:.0f}:{y1:.0f}", f"{x0:.0f}:{max(4, y0 - d):.0f}-{x1:.0f}:{max(4, y1 - d):.0f}"
    c.laid(s1)
    c.laid(s2)
    w = f"k{TOOLS['water']}:698@1"
    return [(f"lakes {a} + {b}", f"{w},k{WATER_KINDS[a]}:659@1,l{s1}@2,k{WATER_KINDS[b]}:659@1,l{s2}@2", None)]


@step("object", 6)
def object_step(r, c):
    # a footbridge (the maintainer's paint by a lake had one), a gun turret or a run of track, at a place something
    # was laid - over water, on a shore or a slope
    x, y = c.spot(r)
    what = r.choice(["footbridge", "turret", "track"])
    if what == "track":
        s = f"51@1,l{max(4, x - 90)}:{y}-{min(1019, x + 90)}:{max(4, y + r.randint(-40, 40))}@2,27@1"
    else:
        s = f"P{184 if what == 'footbridge' else 110}:0@1,k{x}:{y}@2,27@1"
    return [(f"object {what}", s, None)]


@step("unwater", 8)
def unwater_step(r, c):
    return [("unwater", f"k{TOOLS['water']}:698@1,b{line(r)}@2", None)]


@step("sheet", 6)
def sheet_step(r, c):
    kind = r.choice(list(SHEET_KINDS))
    x0, y0 = point(r)
    x1, y1 = min(AREA[2], x0 + r.randint(60, 300)), min(AREA[3], y0 + r.randint(60, 200))
    c.spots.append(((x0 + x1) // 2, (y0 + y1) // 2))
    return [(f"sheet {kind}", f"k{TOOLS['region']}:698@1,k{SHEET_KINDS[kind]}:659@1,l{x0}:{y0}-{x1}:{y1}@2", None)]


def paint_stroke(r, c, button=None):
    """Paint's steps and what the checks need to know of the stroke (its drag, the brush's radius, strength and edge)."""
    texture = r.randint(0, 23)
    s = [f"k{TOOLS['paint']}:698@1", f"k{165 + 20 * texture}:659@1"]
    for _ in range(r.randint(0, 3)):
        b = r.choice(["size-", "size+", "strength-", "strength+"])
        s.append(f"k{PAINT_ROW[b]}:618@1")
        c.press(b)
    hard = r.random() < 0.5
    s.append(f"k{PAINT_ROW['hard' if hard else 'soft']}:618@1")
    button = button or r.choice("lb")
    seg = c.near_line(r)
    s.append(drag(button, seg))
    meta = {"path": seg, "radius": c.radius, "strength": c.strength, "hard": hard, "button": button, "texture": texture}
    return ",".join(s), meta


@step("paint", 18)
def paint_step(r, c):
    s, meta = paint_stroke(r, c)
    return [c.checkpoint(), ("paint", s, None), c.checkpoint("paint " + json.dumps(meta))]


@step("paintwater", 4)
def paintwater_step(r, c):
    # a trail painted, a liquid laid over it and everything erased: the painted ground comes back (the same session)
    s, meta = paint_stroke(r, c, "l")
    kind = r.choice(list(WATER_KINDS))
    w = f"k{TOOLS['water']}:698@1,k{WATER_KINDS[kind]}:659@1,{drag('l', meta['path'])}"
    erase = eraseall_step(r, c)[0]
    return [c.checkpoint(), ("paint", s, None), c.checkpoint("painted " + json.dumps(meta)), (f"water {kind}", w, None),
            erase, c.checkpoint("restored")]


@step("reverse", 8)
def reverse_step(r, c):
    # a change and the tool's own way back, against the map before the change (reverse_check, the run's reverse.md)
    kind = r.choice(["eraser", "right button", "sheet away", "flatten"])
    seg = line(r, 220)
    x0, y0, x1, y1 = segment(seg)
    if kind == "eraser":
        w = r.choice(list(WATER_KINDS))
        do = f"k{TOOLS['water']}:698@1,k{WATER_KINDS[w]}:659@1,l{seg}@2"
        back = f"k{TOOLS['water']}:698@1,b{seg}@2"
        what = f"water {w}"
    elif kind == "right button":
        s, meta = paint_stroke(r, c, "l")
        do, back, what = s, f"k{TOOLS['paint']}:698@1,b{meta['path']}@2", f"paint {meta['radius']} px"
    elif kind == "sheet away":
        w = r.choice(list(SHEET_KINDS))
        xa, ya = point(r)
        xb, yb = min(AREA[2], xa + r.randint(60, 260)), min(AREA[3], ya + r.randint(60, 180))
        do = f"k{TOOLS['region']}:698@1,k{SHEET_KINDS[w]}:659@1,l{xa}:{ya}-{xb}:{yb}@2"
        # Shift+drag over its rectangle takes the kind's tiles and, with the last of them, its region (the right
        # button opens the region's panel)
        back = f"k{TOOLS['region']}:698@1,k{SHEET_KINDS[w]}:659@1,K16,l{xa - 8}:{ya - 8}-{xb + 8}:{yb + 8}@2,U16@1"
        what = f"sheet {w}"
    else:
        x, y = point(r)
        do = f"k{TOOLS['height']}:698@1,k{HEIGHT_MODES['raise']}:659@1," + ",".join([f"k{x}:{y}@1"] * r.randint(1, 3))
        # FLATTEN at the new map's level (70): Alt+click on ground no stroke has touched (the area's corner), then over it
        back = (f"k{HEIGHT_MODES['flatten']}:659@1,K18,k{AREA[0] - 120}:{AREA[1] - 90}@1,U18@1," +
                ",".join(f"l{x - 90}:{min(BAR_TOP, y + dy)}-{x + 90}:{min(BAR_TOP, y + dy)}@2" for dy in (-60, -30, 0, 30, 60)))
        what = "hill"
    c.laid(seg)
    return [c.checkpoint("rev-base"), (f"{what} ({kind} back)", do, None), (f"{kind}", back, None),
            c.checkpoint("reverse " + json.dumps({"kind": kind, "what": what}))]


@step("undo", 6)
def undo_step(r, c):
    # a step that surely changes the map, then Ctrl+Z: the map of the checkpoint before it
    x, y = point(r)
    s = r.choice([[f"k{TOOLS['height']}:698@1", f"k{HEIGHT_MODES['raise']}:659@1", f"k{x}:{y}@1"],
                  [f"k{TOOLS['water']}:698@1", f"k{r.choice(list(WATER_KINDS.values()))}:659@1", f"l{line(r)}@2"],
                  [f"k{TOOLS['paint']}:698@1", f"k{165 + 20 * r.randint(0, 23)}:659@1", f"l{line(r)}@2"]])
    return [c.checkpoint(), ("undo", ",".join(s + ["^90@2"]), None), c.checkpoint("undo")]


@step("redo", 4)
def redo_step(r, c):
    # Ctrl+Z and Ctrl+Y after the last step: the map of the checkpoint before them
    return [c.checkpoint(), ("redo", "^90@2,^89@2", None), c.checkpoint("redo")]


@step("saveload", 3)
def saveload_step(r, c):
    return [("saveload", f"{c.save},L{c.map}@6", None), c.checkpoint("base")]   # a load starts the history again


@step("eraseall", 3)
def eraseall_step(r, c):
    s = [f"k{TOOLS['water']}:698@1"] + ["107"] * 22   # the brush at its largest (200)
    for y in range(AREA[1] - 60, AREA[3] + 100, 120):
        s.append(f"b{AREA[0] - 100}:{y}-{AREA[2] + 100}:{y}@2")
    s += ["109"] * 20   # back to 40
    c.radius = 40
    return [("eraseall", ",".join(s), None), c.checkpoint("erased")]


RELIEF = False   # --relief: the pit step below in the plan (weight RELIEF_PIT unless --weights says) and the checks of
RELIEF_PIT = 8   # the relief's depth and of the band (relief_check, band_check); without it a seed is as before


@step("pitfill", 0)
def pitfill_step(r, c):
    """A pit dug by clicks of the right button, then FLATTEN dragged across it toward the viewer or away from it, now
    and then at the map's bottom edge. Each frame of a drag draws what changed since the frame before against the
    stroke's start picture: ground an earlier frame had moved was paired with the wrong old row and left a wall's depth
    on level ground (until 2026-12-16), and a stroke at the last row redrew only its own columns of the band under it,
    which follows the last row 24 cells either way (vertical streaks there)."""
    size, clicks = r.randint(2, 8), r.randint(4, 14)
    bottom = r.random() < 0.3
    x = r.randint(AREA[0] + 80, AREA[2] - 80)
    y = r.randint(686, 700) if bottom else r.randint(AREA[1] + 110, AREA[3] - 110)   # the last row's ground: 694
    toward = r.random() < 0.5
    span = 8 * size + 40
    ya, yb = max(16, y - span), min(760, y + span)   # inside the frame (768): a stroke begun past it is refused
    if not toward:
        ya, yb = yb, ya
    dig = (f"k{TOOLS['height']}:698@1,k{HEIGHT_MODES['raise']}:659@1,{height_brush(size, r.random() < 0.5)}," +
           ",".join([at("p", x, y)] * clicks))
    # FLATTEN at the level Alt+click takes on ground no other step of this kind touches (the area's corner)
    fill = f"k{HEIGHT_MODES['flatten']}:659@1,K18,k{AREA[0] - 120}:{AREA[1] - 90}@1,U18@1," + drag("l", f"{x}:{ya}-{x}:{yb}")
    c.spots.append((x, y))
    where = " at the bottom edge" if bottom else ""
    return [(f"pit of {clicks} clicks, size {size}{where}", dig, None),
            (f"pit filled {'toward' if toward else 'away from'} the viewer", fill, None), c.checkpoint("pitfill")]


def plan(seed, steps, weights=None):
    """The seed's actions: a list of (label, the rig's steps, tag)."""
    r = random.Random(seed)
    c = Context(seed)
    w = {n: (weights or {}).get(n, v[0]) for n, v in STEPS.items()}
    if RELIEF and "pitfill" not in (weights or {}):
        w["pitfill"] = RELIEF_PIT
    names = [n for n in STEPS if w[n] > 0]
    out = [("new", f"Nfz{seed}:20:1024:768:70@6,V0:0@2,{c.save}", "point")]
    for _ in range(steps):
        added = STEPS[r.choices(names, [w[n] for n in names])[0]][1](r, c)
        out += added
        if added[-1][0] != "checkpoint" and r.random() < 0.25:
            out.append(c.checkpoint())
    out.append(c.checkpoint("end"))
    # the whole way back and forth (more presses than the history holds: 500)
    out += [("undo all", "K17,r90:600,U17@8", None), c.checkpoint("whole-undo"),
            ("redo all", "K17,r89:600,U17@8", None), c.checkpoint("whole-redo")]
    return out


def plan_clean(seed, scribbles):
    """The scenario of an author who scribbles on a clean map and then cleans it all with the tools, no Ctrl+Z: phase 1
    lays liquids, sheets, hills and hollows and textures, one over another; phase 2 takes each away again, the newest
    first, a way picked at random for it. The checkpoint "cleaned" is compared with the clean map (clean_check); the
    first export is the clean map, "scribbled" the map before the cleaning."""
    r = random.Random(seed * 7919 + 17)
    c = Context(seed)
    out = [("new", f"Nfz{seed}:20:1024:768:70@6,V0:0@2,{c.save}", "clean")]
    done = []
    for _ in range(scribbles):
        what = r.choices(["water", "sheet", "height", "paint"], [3, 1, 3, 3])[0]
        if what == "water":
            kind, seg = r.choice(list(WATER_KINDS)), line(r, 240)
            out.append((f"water {kind}", f"k{TOOLS['water']}:698@1,k{WATER_KINDS[kind]}:659@1,l{seg}@2", None))
            done.append(("water " + kind, seg))
        elif what == "sheet":
            kind = r.choice(list(SHEET_KINDS))
            xa, ya = point(r)
            xb, yb = min(AREA[2], xa + r.randint(60, 240)), min(AREA[3], ya + r.randint(60, 160))
            out.append((f"sheet {kind}", f"k{TOOLS['region']}:698@1,k{SHEET_KINDS[kind]}:659@1,l{xa}:{ya}-{xb}:{yb}@2", None))
            done.append(("sheet " + kind, f"{xa}:{ya}-{xb}:{yb}"))
        elif what == "height":
            x, y = point(r)
            up = r.random() < 0.5
            out.append((f"{'hill' if up else 'hollow'}", f"k{TOOLS['height']}:698@1,k{HEIGHT_MODES['raise']}:659@1," +
                        ",".join([f"{'k' if up else 'p'}{x}:{y}@1"] * r.randint(1, 3)), None))
            done.append(("hill" if up else "hollow", f"{x}:{y}-{x}:{y}"))
        else:
            sx, meta = paint_stroke(r, c, "l")
            out += [c.checkpoint(), ("paint", sx, None), c.checkpoint("paint " + json.dumps(meta))]
            done.append((f"texture {meta['texture']}", meta["path"]))
    out.append(c.checkpoint("scribbled"))
    ways = []
    w_tool = f"k{TOOLS['water']}:698@1"
    for what, seg in reversed(done):
        x0, y0, x1, y1 = segment(seg)
        if what.startswith("water"):
            way = r.choice(["eraser along it", "eraser in two pieces", "eraser over everything"])
            if way == "eraser along it":
                s = f"{w_tool},107,107,107,107,{drag('b', seg)},109,109,109,109"
            elif way == "eraser in two pieces":
                mx, my = (x0 + x1) / 2, (y0 + y1) / 2
                s = (f"{w_tool},107,107,107,107,{drag('b', f'{x0:.0f}:{y0:.0f}-{mx:.0f}:{my:.0f}')},"
                     f"{drag('b', f'{mx:.0f}:{my:.0f}-{x1:.0f}:{y1:.0f}')},109,109,109,109")
            else:
                s = eraseall_step(r, c)[0][1]
        elif what.startswith("sheet"):
            way = "Shift+drag over the sheet"
            kind = what.split()[1]
            s = f"k{TOOLS['region']}:698@1,k{SHEET_KINDS[kind]}:659@1,K16,l{x0 - 8:.0f}:{y0 - 8:.0f}-{x1 + 8:.0f}:{y1 + 8:.0f}@2,U16@1"
        elif what in ("hill", "hollow"):
            way = r.choice(["FLATTEN at the ground's level", "FLATTEN, then REPAIR"])
            rows = sorted({min(BAR_TOP, max(20, y0 + dy)) for dy in range(-90, 91, 30)})   # drags above the bar
            s = (f"k{TOOLS['height']}:698@1,k{HEIGHT_MODES['flatten']}:659@1,K18,k{AREA[0] - 120}:{AREA[1] - 90}@1,U18@1," +
                 ",".join(f"l{x0 - 110:.0f}:{y:.0f}-{x0 + 110:.0f}:{y:.0f}@2" for y in rows))
            if way.endswith("REPAIR"):
                s += f",k{HEIGHT_MODES['repair']}:659@1," + ",".join(f"l{x0 - 110:.0f}:{y:.0f}-{x0 + 110:.0f}:{y:.0f}@2" for y in rows)
        else:
            way = r.choice(["right button along it", "another texture, then the right button"])
            s = f"k{TOOLS['paint']}:698@1,k{PAINT_ROW['soft']}:618@1"   # a SOFT edge: the right button takes all the same
            if way.startswith("another"):
                s += f",k{165 + 20 * r.randint(0, 23)}:659@1,{drag('l', seg)}"
            s += f",{drag('b', seg)}"   # one pass
        out.append((f"clean {what}: {way}", s, None))
        ways.append((what, way))
    out.append(("cleaned", c.save, "cleaned " + json.dumps(ways)))
    return out


# ---- the dense scenario: every tool, one over another, on the same few places ----
#
# The real faults of the eraser came where the tools overlap - ground height, then Paint, then a liquid, then the
# eraser over the same place -, and a plain run spreads its steps over the map and seldom does that. `--dense` keeps a
# seed's steps in three fields: A on flat ground, B on the slopes of a hill laid before the clean map's checkpoint, C over
# the map's bottom right corner. Each step picks a field (the last one again more often than not) and a place in it (one
# of the field's last places more often than not), so a place gets several different tools on it and the same tool
# again. A checkpoint follows every step (depth, marks, paint, ...); a third of the steps are taken back at once by the
# tool's own way back and compared with the map before them (reverse); then everything is cleaned with the tools, the
# newest first, against the clean map (cleaned), and Ctrl+Z goes the whole way back (whole). A failing checkpoint
# writes the shortest series that should give it again (the new map, the field's own steps before it, the failing step:
# the fields do not touch) into the run's folder, `repro_<seed>_<step>.txt`; the run's `dense.md` counts, by tool, how
# often it was used and how often it left something.

FIELDS = {"A": (200, 150, 480, 400), "B": (560, 220, 840, 500), "C": (800, 560, 1040, 784)}   # screen at view 0, 0
HILL_B = (700, 360)   # the hill whose slopes field B is on
DENSE_GROUPS = {}     # seed -> [(group, field, tool)] for each action of its plan
HEIGHT_SIZE_STEPS = 6   # the height brush's radius for the cleaning, in cells (8 px; the editor's 0-12, 2 at start)


def at(button, x, y, wait=1):
    """A click (k left, p right) at a point of the picture; past the screen's edge or under the bar in the moved view."""
    if x <= 1000 and y <= BAR_TOP:
        return f"{button}{x:.0f}:{y:.0f}@{wait}"
    v = EDGE_VIEW
    return f"V{v}:{v}@2,{button}{x - v:.0f}:{y - v:.0f}@{wait},V0:0@2"


def height_brush(size, hard=True):
    """The height brush at a known size and edge, whatever it was (the smallest first), at full strength."""
    return ",".join([f"k{HEIGHT_ROW['size-']}:659@1"] * 13 + [f"k{HEIGHT_ROW['size+']}:659@1"] * size +
                    [f"k{HEIGHT_ROW['strength+']}:659@1"] * 5 + [f"k{HEIGHT_ROW['hard' if hard else 'soft']}:659@1"])


def flatten_over(box, level_point=(40, 40), repair=False):
    """FLATTEN (at the level Alt+click takes at `level_point`, untouched ground of the new map's level) in rows over a
    box of the picture, a little more below it (lowered ground is drawn lower on the screen); REPAIR over it after."""
    x0, y0, x1, y1 = box
    rows = range(int(max(16, y0 - 60)), int(y1 + 120), 40)   # the brush 48 px round
    xs = (max(16, x0 - 60), x1 + 60)
    strokes = ",".join(drag("l", f"{xs[0]:.0f}:{y:.0f}-{xs[1]:.0f}:{y:.0f}") for y in rows)
    s = (f"k{TOOLS['height']}:698@1,k{HEIGHT_MODES['flatten']}:659@1,{height_brush(HEIGHT_SIZE_STEPS)},"
         f"K18,k{level_point[0]}:{level_point[1]}@1,U18@1,{strokes}")
    if repair:
        s += f",k{HEIGHT_MODES['repair']}:659@1,{strokes}"
    return s


def plan_dense(seed, steps):
    """The dense scenario's actions (see above); DENSE_GROUPS[seed] says each action's step, field and tool."""
    r = random.Random(seed * 104729 + 3)
    c = Context(seed)
    out, groups = [], []

    def add(group, field, tool, actions):
        out.extend(actions)
        groups.extend([(group, field, tool)] * len(actions))

    hill = (f"k{TOOLS['height']}:698@1,k{HEIGHT_MODES['raise']}:659@1,{height_brush(10, hard=False)},"
            + ",".join([at("k", *HILL_B)] * 6))
    add(0, "", "new", [("new", f"Nfz{seed}:20:1024:768:70@6,V0:0@2,{c.save}", "base"),
                       ("hill for B", hill, None), c.checkpoint("clean")])
    places = {f: [] for f in FIELDS}
    done = []   # (field, tool, what, its way back's steps)
    field = r.choice(list(FIELDS))
    for g in range(1, steps + 1):
        if r.random() > 0.6:
            field = r.choice(list(FIELDS))
        x0, y0, x1, y1 = FIELDS[field]
        if places[field] and r.random() < 0.75:
            px, py = r.choice(places[field][-4:])
        else:
            px, py = r.randint(x0, x1), r.randint(y0, y1)
            if field == "C" and px < 1020 and py < 764 and r.random() < 0.5:   # over the edge itself, often
                px, py = r.choice([(r.randint(1000, 1040), py), (px, r.randint(744, 784))])
        places[field].append((px, py))
        a, n = r.uniform(0, 2 * math.pi), r.randint(40, 200)
        cl = lambda v, lo, hi: max(lo, min(hi, v))
        seg = (f"{cl(px - n / 2 * math.cos(a), 16, 1040):.0f}:{cl(py - n / 2 * math.sin(a), 16, 784):.0f}-"
               f"{cl(px + n / 2 * math.cos(a), 16, 1040):.0f}:{cl(py + n / 2 * math.sin(a), 16, 784):.0f}")
        sx0, sy0, sx1, sy1 = segment(seg)
        box = (min(sx0, sx1) - c.radius, min(sy0, sy1) - c.radius, max(sx0, sx1) + c.radius, max(sy0, sy1) + c.radius)
        kinds = ["height", "paint", "water", "rekind", "two liquids", "eraser", "sheet", "repair"]
        what = r.choices(kinds, [5, 5, 4, 1, 1, 2, 1, 0 if field == "B" else 1])[0]   # B: no way back to its slopes for REPAIR
        tag, back = "point", None
        if what == "height":
            modes = ["raise", "lower"] if field == "B" else ["raise", "lower", "flatten", "smooth", "ramp", "rough"]
            mode = r.choice(modes)
            size = r.randint(1, 8)
            hb = f"k{TOOLS['height']}:698@1,k{HEIGHT_MODES['raise' if mode == 'lower' else mode]}:659@1,{height_brush(size, r.random() < 0.5)}"
            if mode in ("raise", "lower"):
                clicks = r.randint(1, 3)
                b, other = ("k", "p") if mode == "raise" else ("p", "k")
                s = hb + "," + ",".join([at(b, px, py)] * clicks)
                back = hb + "," + ",".join([at(other, px, py)] * clicks)   # the other button, as many clicks
                tool = f"height {mode}"
                hbox = (px - 60, py - 60, px + 60, py + 60)
            else:
                if mode == "flatten":   # at a level taken somewhere in the field
                    hb += f",K18,{at('k', r.randint(x0, x1), r.randint(y0, y1))},U18@1"
                s = hb + "," + drag("l", seg)
                tool = f"height {mode}"
                hbox = box
            clean = back if field == "B" else flatten_over(hbox, repair=r.random() < 0.3)
            if field != "B" and mode not in ("raise", "lower"):
                back = None   # no exact way back of its own
        elif what == "repair":
            s = f"k{TOOLS['height']}:698@1,k{HEIGHT_MODES['repair']}:659@1,{height_brush(r.randint(1, HEIGHT_SIZE_STEPS))},{drag('l', seg)}"
            tool, clean = "repair", (None if field == "B" else flatten_over(box))
        elif what == "paint":
            texture = r.randint(0, 23)
            s = [f"k{TOOLS['paint']}:698@1", f"k{165 + 20 * texture}:659@1"]
            for _ in range(r.randint(0, 3)):
                b = r.choice(["size-", "size+", "strength-", "strength+"])
                s.append(f"k{PAINT_ROW[b]}:618@1")
                c.press(b)
            hard = r.random() < 0.5
            button = "l" if r.random() < 0.8 else "b"
            s += [f"k{PAINT_ROW['hard' if hard else 'soft']}:618@1", drag(button, seg)]
            s = ",".join(s)
            meta = {"path": seg, "radius": c.radius, "strength": c.strength, "hard": hard, "button": button, "texture": texture}
            tag = "paint " + json.dumps(meta)
            tool = f"paint {'hard' if hard else 'soft'}{' right' if button == 'b' else ''}"
            # the way back and the cleaning: one pass of the right button along it, the brush as it is (the right button
            # takes all the paint whatever EDGE and STRENGTH say)
            back = f"k{TOOLS['paint']}:698@1," + drag("b", seg)
            clean = ("paint", seg, c.radius)   # at the cleaning: the brush back to this trail's size first
        elif what in ("water", "rekind", "two liquids"):
            ka, kb = r.sample(list(WATER_KINDS), 2)
            w = f"k{TOOLS['water']}:698@1"
            s = f"{w},k{WATER_KINDS[ka]}:659@1,{drag('l', seg)}"
            if what == "rekind":
                s += f",k{WATER_KINDS[kb]}:659@1,{drag('l', seg)}"
            elif what == "two liquids":   # another kind across it
                cross = (f"{cl(px - n / 2 * math.sin(a), 16, 1040):.0f}:{cl(py + n / 2 * math.cos(a), 16, 784):.0f}-"
                         f"{cl(px + n / 2 * math.sin(a), 16, 1040):.0f}:{cl(py - n / 2 * math.cos(a), 16, 784):.0f}")
                s += f",k{WATER_KINDS[kb]}:659@1,{drag('l', cross)}"
                seg = f"{seg};{cross}"
            tool = "water" if what == "water" else what
            parts = seg.split(";")
            back = clean = f"{w},107,107,107,107," + ",".join(drag("b", p) for p in parts) + ",109,109,109,109"
        elif what == "eraser":
            s = f"k{TOOLS['water']}:698@1,{drag('b', seg)}"
            tool, clean = "eraser", None
        else:   # a sheet
            kind = r.choice(list(SHEET_KINDS))
            xa, ya = min(px, x1 - 60), min(py, y1 - 60)
            xb, yb = min(x1, xa + r.randint(60, 200)), min(y1, ya + r.randint(60, 160))
            s = f"k{TOOLS['region']}:698@1,k{SHEET_KINDS[kind]}:659@1,{drag('l', f'{xa}:{ya}-{xb}:{yb}')}"
            back = clean = (f"k{TOOLS['region']}:698@1,k{SHEET_KINDS[kind]}:659@1,K16,"
                            f"{drag('l', f'{xa - 8}:{ya - 8}-{xb + 8}:{yb + 8}')},U16@1")
            tool = f"sheet {kind}"
        label = f"[{field}] {tool}"
        if back and r.random() < 0.33:
            add(g, field, tool, [(label, s, None), c.checkpoint(tag), (f"[{field}] {tool}: way back", back, None),
                                 c.checkpoint("reverse2 " + json.dumps({"kind": "way back", "what": tool}))])
            continue   # taken back: nothing to clean
        add(g, field, tool, [(label, s, None), c.checkpoint(tag)])
        done.append((field, tool, clean))
    add(steps + 1, "", "end", [c.checkpoint("scribbled")])
    ways = []
    for field, tool, clean in reversed(done):
        if isinstance(clean, tuple):
            _, seg, radius = clean
            presses = []
            while c.radius != radius:
                b = "size+" if c.radius < radius else "size-"
                presses.append(f"k{PAINT_ROW[b]}:618@1")
                c.press(b)
            clean = ",".join([f"k{TOOLS['paint']}:698@1"] + presses + [drag("b", seg)])
        if clean:
            add(steps + 2, field, "clean", [(f"clean [{field}] {tool}", clean, None)])
            ways.append((f"[{field}] {tool}", "its way back" if not tool.startswith(("height", "repair")) or field == "B" else "FLATTEN"))
    add(steps + 3, "", "end", [("cleaned", c.save, "cleaned " + json.dumps(ways)),
                               ("undo all", "K17,r90:900,U17@8", None), c.checkpoint("whole-undo"),
                               ("redo all", "K17,r89:900,U17@8", None), c.checkpoint("whole-redo")])
    DENSE_GROUPS[seed] = groups
    return out


def dense_repro(seed, actions, groups, k):
    """The shortest series that should give the failure at action k again: the new map and the hill, every earlier step's
    actions of the same field (no checkpoints), and the failing step's own actions up to k."""
    g, field, _ = groups[k]
    keep = []
    for i, (a, gr) in enumerate(zip(actions[: k + 1], groups)):
        if gr[0] == 0 or gr[0] == g or (gr[1] == field and a[0] != "checkpoint"):
            keep.append(a)
    return keep


def dense_report(failures, p, folder):
    """The run's dense.md: by seed and tool, the uses, the checkpoints that failed after it, the largest number in their
    findings; and the files of the shortest series, one for each failing step."""
    rows = ["| seed | tool | used | left something | largest (px / cells) |", "|---|---|---|---|---|"]
    repros = []
    for seed, info in p["seeds"].items():
        groups = info.get("groups")
        if not groups:
            continue
        actions = info["actions"]
        used, bad, worst = {}, {}, {}
        for i, (g, field, tool) in enumerate(groups):
            if actions[i][0] != "checkpoint" and tool not in ("new", "end"):
                used[tool] = used.get(tool, 0) + 1
        # only what a step brought: a finding the checkpoint before it had too (the same text) is an older step's
        found = {}
        for k, what in failures.get(seed, []):
            found.setdefault(k, []).extend(what.split("; "))
        new, before = [], []
        for name, k, tag in info["exports"]:
            now = found.get(k, [])
            new += [(k, w) for w in now if w not in before]
            before = now
        seen = set()
        for k, what in new:
            g, field, tool = groups[k]
            if (g, tool) in seen or tool in ("new", "end"):
                continue
            seen.add((g, tool))
            bad[tool] = bad.get(tool, 0) + 1
            worst[tool] = max([worst.get(tool, 0)] + [int(n) for n in re.findall(r"\d+", what.split(":", 1)[-1])][:1])
            keep = dense_repro(int(seed), actions, groups, k)
            name = f"repro_{seed}_{k:03d}.txt"
            text = steps_of(int(seed), keep)[0]
            open(os.path.join(folder, name), "w").write(
                f"# seed {seed}, step {k} [{field}] {tool}: {what}\n# " + " | ".join(a for a, s, c in keep if a != "checkpoint") +
                "\n# not run again: the field's steps alone should give it (the fields do not touch)\n" + text + "\n")
            repros.append(f"{name}: [{field}] {tool}: {what}")
        for tool in sorted(used):
            rows.append(f"| {seed} | {tool} | {used[tool]} | {bad.get(tool, 0)} | {worst.get(tool, '')} |")
    text = "\n".join(rows) + "\n\nshortest series:\n" + "\n".join(repros or ["(none)"]) + "\n"
    print("\nby tool, in the dense fields:\n" + text)
    open(os.path.join(folder, "dense.md"), "w").write(text)


def steps_of(seed, actions):
    """The rig's steps for a seed's actions, an export after each checkpoint: (steps, [(export name, action index, check)])."""
    parts, exports = [], []
    for k, (a, s, check) in enumerate(actions):
        parts.append(s)
        if check:
            name = f"z{seed}_{k:03d}"
            parts.append(f"c40037@3,E{{DIR}}\\{name}.zip@3")   # Check the track first: the game's own count of the depth
            exports.append((name, k, check))
    return ",".join(parts), exports


def rig(game, name, steps, timeout, maps):
    out = os.path.join(REPO, "build", "rig", name)
    cmd = (f"& '{RIG}' -Job script -Shared -Script '{GUEST}' -Game '{os.path.abspath(game)}' -Out '{out}' -Timeout {timeout} "
           f"-ScriptArgs @{{ Steps = '{steps}'; Map = 'maps\\sandbox\\sandbox.map'; Out = '{maps}'; Language = 'en'; Resolution = '1024x768' }}")
    subprocess.run(["powershell", "-NoProfile", "-Command", cmd], check=False)
    return out


# ---- reading an export ----

def unpack(zip_path, work):
    d = os.path.join(work, os.path.splitext(os.path.basename(zip_path))[0])
    if not os.path.isdir(d + "_map"):
        raw = d + "_raw"
        with zipfile.ZipFile(zip_path) as z:
            z.extractall(raw)
        m = glob.glob(os.path.join(raw, "**", "*.map"), recursive=True)[0]
        subprocess.run([sys.executable, MAP_TOOL, "unpack", m, d + "_map"], check=True, capture_output=True)
        subprocess.run([sys.executable, MAP_TOOL, "unpack", os.path.splitext(m)[0] + ".vid", d + "_vid"], check=True, capture_output=True)
    return d


def same_state(za, zb, work):
    """Whether two exports hold the same map: the picture's file byte for byte, the map's GRID and settings, and its objects
    as a set (an undo puts an object taken away back at the list's end: the same objects in another order)."""
    def vid(z):
        with zipfile.ZipFile(z) as f:
            return [hashlib.md5(f.read(n)).hexdigest() for n in f.namelist() if n.endswith(".vid")]
    if vid(za) != vid(zb):
        return False
    da, db = unpack(za, work), unpack(zb, work)
    for f in ("grid.txt", "map.json", "groups.txt"):
        if open(da + "_map/" + f, "rb").read() != open(db + "_map/" + f, "rb").read():
            return False
    objects = lambda d: sorted(l.split("\t", 1)[-1] for l in open(d + "_map/objects.tsv", encoding="utf-8", errors="replace"))
    return objects(da) == objects(db)


def read_state(d):
    from PIL import Image
    grid = [list(map(int, l.split())) for l in open(d + "_map/grid.txt") if l.strip()]
    objs = []
    for i, l in enumerate(open(d + "_map/objects.tsv", encoding="utf-8", errors="replace")):
        if i == 0:
            continue
        f = l.rstrip("\n").split("\t")
        try:
            objs.append((int(f[1]), float(f[3]), float(f[4]), float(f[5])))
        except (ValueError, IndexError):
            pass
    hp = Image.open(d + "_vid/height.png")
    colour = Image.open(d + "_vid/ground.png").convert("RGB")
    return grid, objs, hp.size, list(hp.getdata()), colour


def columns(colour, run=16):
    """Pixels in runs of `run` or more equal pixels down a column."""
    w, h = colour.size
    px = colour.load()
    n = 0
    for x in range(w):
        same = 1
        for y in range(1, h):
            if px[x, y] == px[x, y - 1]:
                same += 1
                if same == run:
                    n += run
                elif same > run:
                    n += 1
            else:
                same = 1
    return n


def depth_lines(folder):
    """Check the track's counts of the depth in the run's log, in order: (over, under, the farthest and where)."""
    out = []
    log = os.path.join(folder, "LocoFix.log")
    if not os.path.exists(log):   # a run stopped by the rig's time limit leaves no log: the other checks still run
        return out
    for l in open(log, encoding="utf-8", errors="replace"):
        m = re.search(r"check the track: the ground's depth - \d+ px seen, (\d+) over the ground, (\d+) under it, "
                      r"the farthest (-?[\d.]+) levels at (\d+,\d+); left: \d+ px off at a liquid's shore, (\d+) in squares", l)
        if m:
            out.append((int(m.group(1)), int(m.group(2)), f"{m.group(3)} levels at {m.group(4)}", int(m.group(5))))
    return out


# ---- the checks ----
#
# A check is a function registered with @check: given a checkpoint's state `st`, it returns what it finds wrong (a list of
# texts, empty when all is well). st has: grid (rows of the GRID), objs ((VID, x, y, z) each), w, h, H (the picture's
# depth, a list w * h), colour (the picture, PIL RGB), tag (the checkpoint's), depth (Check the track's count: over, under,
# the farthest, off in squares that mostly disagree - or None), zip and prev (the export and the checkpoint's before it),
# label_before (the action just before the checkpoint), memo (a dict a check keeps for the seed: a baseline of the fresh
# map), work (the folder of the unpacked exports).

CHECKS = []


def check(f):
    CHECKS.append(f)
    return f


class State:
    pass


@check
def depth_check(st):
    if st.depth is None:
        return ["depth: no Check the track line in the log for this checkpoint"]
    over, under, worst, squares = st.depth
    # the pixels the game's count leaves out in squares that mostly disagree: a lake's own (its shore is drawn a pixel at a
    # time, its bed a cell at a time); with no liquid on the map nothing is, a new map having no relief drawn into it
    if not tiles_of(st) and not any(n in SHEETS for n, x, y, z in st.objs) and squares:
        return [f"depth: {squares} px off in squares that mostly disagree, with no liquid on the map"]
    if over or under:
        return [f"depth: {over} px over the GRID's ground, {under} under it (the farthest {worst})"]
    return []


def tiles_of(st):
    return [(n, x, y, z) for n, x, y, z in st.objs if n in TILES]


# The GRID's ground as the picture shows it, worked out here from the export (--relief): the editor's walk of a column
# (editor_ground.cpp ground_relief, each_seen) - front to back by the stretches between the cells' middles, each screen
# row the first ground point that reaches it -, from past the band under the last row (Grid::band: the last row's level
# going smoothly over BAND_TAPER px to the edge's, the most common last-row level within BAND_REACH cells either way, its
# mean over BAND_SMOOTH cells either way). The fuzz's maps are new maps: the picture is the map's size, its top left
# corner at the map's 0, 0.
BAND_TAPER, BAND_REACH, BAND_SMOOTH = 64, 16, 8
DEPTH_OFF = 2.0   # levels (Check the track's DEPTH_AGREE)


def band_levels(last):
    w = len(last)
    common = []
    for cx in range(w):
        window = sorted(last[max(0, cx - BAND_REACH): min(w - 1, cx + BAND_REACH) + 1])
        best, count, i = window[0], 0, 0
        while i < len(window):
            j = i
            while j < len(window) and window[j] == window[i]:
                j += 1
            if j - i > count or (j - i == count and abs(window[i] - last[cx]) < abs(best - last[cx])):
                best, count = window[i], j - i   # a tie: the level nearest the column's own
            i = j
        common.append(best)
    out = []
    for cx in range(w):
        lo, hi = max(0, cx - BAND_SMOOTH), min(w - 1, cx + BAND_SMOOTH)
        out.append(sum(common[lo:hi + 1]) / (hi - lo + 1))
    return out


def depth_off(st):
    """The pixels some ground reaches whose depth stands more than DEPTH_OFF levels off the ground they show, worked out
    once for a checkpoint: {False: the ground's, True: the band's under the last row} each (count, seen, the farthest
    (levels, px, py), the columns they are in); None when the picture is not the GRID's size (not a new map's)."""
    if hasattr(st, "depth_off"):
        return st.depth_off
    st.depth_off = None
    gh, gw = len(st.grid), len(st.grid[0]) if st.grid else 0
    if not gw or (st.w, st.h) != (gw * 8, gh * 8):
        return None
    edge = gh * 8.0
    levels = band_levels(st.grid[-1])
    top_z = max(max(max(row) for row in st.grid), max(levels))
    out = {False: [0, 0, (0.0, 0, 0), set()], True: [0, 0, (0.0, 0, 0), set()]}

    def seen(px, py, y, z):
        o = out[y >= edge]
        o[1] += 1
        d = (st.H[py * st.w + px] - (1026 + 8 * z)) / 8
        if abs(d) > DEPTH_OFF:
            o[0] += 1
            o[3].add(px)
            if abs(d) > abs(o[2][0]):
                o[2] = (d, px, py)

    for px in range(st.w):
        fx = px + 0.5
        gx = fx / 8 - 0.5
        x0 = math.floor(gx)
        tx = gx - x0
        ca, cb = max(0, min(gw - 1, x0)), max(0, min(gw - 1, x0 + 1))
        column = [row[ca] + (row[cb] - row[ca]) * tx for row in st.grid]   # each cell row's value at x (GridColumn)
        base = levels[ca] + (levels[cb] - levels[ca]) * tx
        last = column[-1]

        def at(y):
            if y >= edge:
                t = min(1.0, (y - edge) / BAND_TAPER)
                return last + (base - last) * (1 - math.cos(t * math.pi)) / 2
            gy = y / 8 - 0.5
            y0 = math.floor(gy)
            ty = gy - y0
            a, b = column[max(0, min(gh - 1, y0))], column[max(0, min(gh - 1, y0 + 1))]
            return a + (b - a) * ty

        start = st.h + top_z + 16   # past it no ground shows in the picture
        m = math.floor((start - 5) / 8)
        ya = float(start)
        za = at(ya)
        reached = 1 << 30
        while ya > 0:
            yb = float(max(0, 8 * m + 4))
            zb = at(yb)
            sa, sb = ya - za, yb - zb
            if sb < sa:
                for r in range(min(reached - 1, math.ceil(sa) - 1), math.ceil(sb) - 1, -1):
                    y = ya - (sa - r) * (ya - yb) / (sa - sb)
                    reached = r
                    if 0 <= r < st.h:
                        seen(px, r, y, za + (zb - za) * (ya - y) / (ya - yb))
            ya, za = yb, zb
            m -= 1
    st.depth_off = out
    return out


def dry(st):
    return not tiles_of(st) and not any(n in SHEETS for n, x, y, z in st.objs)


@check
def relief_check(st):
    # Check the track's count (depth_check) leaves out the 128 px squares of the picture agreeing with their ground
    # under 90 % (a relief of the picture's own, or a lake's shore): a wall's depth left on level ground can fill such a
    # square. On a map without liquids every pixel's depth is its ground's here (a new map has no relief of its own).
    # The walk begins past the band: Check the track's (each_seen) begins at the last row, and where the band stands
    # more than about 40 levels over the last row (past a ridge's end at the bottom edge) it rises over its edge row and
    # hides the last rows' ground - that count takes the band's depth for the hidden ground's (31 px in the test rig)
    if not RELIEF or not dry(st) or depth_off(st) is None:
        return []
    n, total, (d, x, y), _ = depth_off(st)[False]
    return [f"relief: {n} of {total} px of the ground more than {DEPTH_OFF:g} levels off it (the farthest {d:+.1f} levels "
            f"at the picture's {x},{y})"] if n else []


@check
def band_check(st):
    # the band under the last row (rows the last row's ground does not reach, down to the frame): drawn from the GRID
    # alone, its depth is its ground's (Grid::band) in every column - a column a stroke left as it was showed the band
    # of the levels before (vertical streaks)
    if not RELIEF or not dry(st) or depth_off(st) is None:
        return []
    n, total, (d, x, y), columns = depth_off(st)[True]
    return [f"band: {n} of {total} px of the band under the last row more than {DEPTH_OFF:g} levels off its ground, in "
            f"{len(columns)} columns (the farthest {d:+.1f} levels at the picture's {x},{y})"] if n else []


@check
def marks_check(st):
    tiles, bad = tiles_of(st), 0
    for n, x, y, z in st.objs:
        if n not in MARKS:
            continue
        sx, sy, level = x, y - z, round(z) - 1
        if not (0 <= sx < st.w and 0 <= sy < st.h):
            continue   # off the picture: the map's edges, another check
        over = any(abs(round(tz) - level) <= 2 and tx - 64 <= sx < tx + 64 and ty - tz - 64 <= sy < ty - tz + 64 for _, tx, ty, tz in tiles)
        wet = (st.H[int(sy) * st.w + int(sx)] - 1026) / 8 < level
        if not (over and wet):
            bad += 1
    return [f"marks: {bad} effect marks without their water under them"] if bad else []


@check
def erased_check(st):
    if st.tag != "erased":
        return []
    inside = lambda sx, sy: AREA[0] + 64 <= sx <= AREA[2] - 64 and AREA[1] + 64 <= sy <= AREA[3] - 64
    left = sum(1 for n, x, y, z in tiles_of(st) if inside(x, y - z))
    marks = sum(1 for n, x, y, z in st.objs if n in MARKS and inside(x, y - z))
    return [f"erased: {left} liquid tiles and {marks} effect marks left in the area"] if left or marks else []


@check
def columns_check(st):
    c = columns(st.colour)
    base = st.memo.setdefault("columns", c)   # the fresh map's own
    return [f"columns: {c - base} px of stretched texture (runs of 16+ equal pixels down a column)"] if c > base + 64 else []


@check
def undo_check(st):
    if st.tag not in ("undo", "redo") or not st.prev:
        return []
    if not same_state(st.zip, st.prev, st.work):
        return [f"{st.tag}: the map after it differs from the one before the step" + (" undone" if st.tag == "undo" else "s")]
    return []


def state_of(z, st):
    """An export's state, read once for the seed (memo)."""
    cache = st.memo.setdefault("states", {})
    if z not in cache:
        cache.clear()   # only the last two are needed
        cache[z] = read_state(unpack(z, st.work))
    return cache[z]


def trail(meta, w, h, reach):
    """The pixels within `reach` x the brush's radius of the drag: {(x, y): (distance over the radius, where along the
    drag 0..1)} in the box round it."""
    x0, y0, x1, y1 = segment(meta["path"])
    rad = meta["radius"]
    dx, dy = x1 - x0, y1 - y0
    ll = dx * dx + dy * dy
    out = {}
    m = rad * reach + 2
    for y in range(max(0, int(min(y0, y1) - m)), min(h, int(max(y0, y1) + m) + 1)):
        for x in range(max(0, int(min(x0, x1) - m)), min(w, int(max(x0, x1) + m) + 1)):
            t = 0.0 if ll == 0 else max(0.0, min(1.0, ((x + 0.5 - x0) * dx + (y + 0.5 - y0) * dy) / ll))
            d = math.hypot(x + 0.5 - (x0 + t * dx), y + 0.5 - (y0 + t * dy)) / rad
            if d <= reach:
                out[(x, y)] = (d, t)
    return out


def straight_edges(mask, inside, w, h, run=24):
    """Straight edges of `mask` (a set of pixels) along x or y of `run` px or more where `inside` (the trail) has no edge
    within 2 px: (length, x, y, along)."""
    found = []
    for along in ("x", "y"):
        lines = {}
        for (x, y) in mask:
            nb = (x, y + 1) if along == "x" else (x + 1, y)
            for a, b in (((x, y), nb), (((x, y - 1) if along == "x" else (x - 1, y)), (x, y))):
                if (a in mask) != (b in mask):
                    key = a[1] if along == "x" else a[0]
                    lines.setdefault(key, set()).add(a[0] if along == "x" else a[1])
        for key, pos in lines.items():
            pos = sorted(pos)
            start = prev = pos[0]
            for p in pos[1:] + [None]:
                if p is not None and p == prev + 1:
                    prev = p
                    continue
                if prev - start + 1 >= run:
                    near = False
                    for q in range(start, prev + 1, 4):
                        for k in range(-2, 4):
                            a = (q, key + k) if along == "x" else (key + k, q)
                            b = (q, key + k + 1) if along == "x" else (key + k + 1, q)
                            if (a in inside) != (b in inside):
                                near = True
                    if not near:
                        found.append((prev - start + 1, start if along == "x" else key, key if along == "x" else start, along))
                if p is not None:
                    start = prev = p
    return found


SHORE_MEAN, SHORE_GRAIN = 0.03, 1.15  # the shore band against the trail's inside: brightness, grain (paint_check)


@check
def paint_check(st):
    kind, _, text = st.tag.partition(" ")
    if kind not in ("paint", "painted") or not st.prev:
        return []
    meta = json.loads(text)
    _, _, _, Hb, colb = state_of(st.prev, st)
    out = []
    moved = sum(1 for a, b in zip(st.H, Hb) if a != b)
    if moved:
        out.append(f"paint: the depth changed at {moved} px (Paint lays colours only)")
    pa, pb = st.colour.load(), colb.load()
    from PIL import ImageChops
    box = ImageChops.difference(st.colour, colb).getbbox()
    changed = set()
    if box:
        for y in range(box[1], box[3]):
            for x in range(box[0], box[2]):
                if pa[x, y] != pb[x, y]:
                    changed.add((x, y))
    hard = meta["hard"] or meta["button"] == "b"   # the right button: always a hard edge (since 2026-12-11)
    reach = 1.0 + (0.01 if hard else 0.07)
    near = trail(meta, st.w, st.h, reach + 2.0 / meta["radius"])
    outside = [p for p in changed if p not in near]
    if outside:
        xs, ys = [p[0] for p in outside], [p[1] for p in outside]
        out.append(f"paint: {len(outside)} px changed outside the brush's trail (x {min(xs)}-{max(xs)}, y {min(ys)}-{max(ys)})")
    inside = {p for p, (d, t) in near.items() if d < 1.0}
    edges = straight_edges(changed, inside, st.w, st.h)
    if edges:
        n, x, y, along = max(edges)
        out.append(f"paint: a straight edge of the change along {along}, {n} px at {x},{y} (a patch with straight sides)")
    # the edge: mean colour change by the distance from the drag (its middle part: the ends are round)
    x0, y0, x1, y1 = segment(meta["path"])
    if math.hypot(x1 - x0, y1 - y0) >= meta["radius"] and meta["radius"] >= 16:
        bins = {}
        for (x, y), (d, t) in near.items():
            if 0.2 <= t <= 0.8 and d < 1.0:
                a, b = pa[x, y], pb[x, y]
                bins.setdefault(min(19, int(d * 20)), []).append(abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2]))
        mean = lambda ks: (lambda v: sum(v) / len(v) if v else None)([x for k in ks for x in bins.get(k, [])])
        core, rim = mean(range(0, 8)), mean(range(17, 19))
        if core is not None and rim is not None and core >= 12:
            if hard and rim < 0.3 * core:
                out.append(f"paint: a HARD edge fades (the change at 0.85-0.95 of the radius {rim:.0f}, inside {core:.0f})")
            if not hard:
                if rim > 0.6 * core:
                    out.append(f"paint: a SOFT edge does not fade (the change at 0.85-0.95 of the radius {rim:.0f}, inside {core:.0f})")
                ring = [mean([k]) for k in range(10, 20)]
                for k in range(len(ring) - 1):
                    if ring[k] is not None and ring[k + 1] is not None and ring[k] - ring[k + 1] > 0.5 * core:
                        out.append(f"paint: a step in a SOFT edge at {0.5 + 0.05 * k:.2f} of the radius ({ring[k]:.0f} -> {ring[k + 1]:.0f}, inside {core:.0f})")
                        break
    # a liquid's tiles and sheets: Paint does not move them (and the depth not changed above: the water's edge stays
    # pixel for pixel)
    objs_b = state_of(st.prev, st)[1]
    liquid = lambda objs: sorted(o for o in objs if o[0] in TILES or o[0] in SHEETS or o[0] in MARKS)
    if liquid(objs_b) != liquid(st.objs):
        out.append("paint: the liquids' tiles, sheets or marks changed")
    # at full strength the trail's inside is painted all over: no rim or patch of the old ground left in it
    if meta["strength"] == 5 and meta["button"] == "l":
        core = [p for p, (d, t) in near.items() if d < (0.85 if meta["hard"] else 0.45) and 0.1 <= t <= 0.9]
        if len(core) > 200:
            kept = [p for p in core if p not in changed]
            if len(kept) < 0.5 * len(core) and len(kept) > 0.03 * len(core):
                xs, ys = [p[0] for p in kept], [p[1] for p in kept]
                out.append(f"paint: {len(kept)} of {len(core)} px inside a full-strength trail kept the old ground "
                           f"(x {min(xs)}-{max(xs)}, y {min(ys)}-{max(ys)})")
    # by a shore (a depth step of more than 3 levels within 6 px: land by a liquid's floor) the paint is the texture as
    # inside the trail: as bright and as grainy (a band of the old ground's pattern along the shore, the maintainer's
    # "rozmazane", 2026-12-11)
    if meta["strength"] == 5 and meta["button"] == "l":
        lum = lambda c: 2 * c[0] + 4 * c[1] + c[2]
        band, inner = [], []
        W = st.w
        for (x, y), (d, t) in near.items():
            if d >= (0.85 if meta["hard"] else 0.45) or (x, y) not in changed:
                continue
            h = st.H[y * W + x]
            around = lambda k: [st.H[yy * W + xx] - h for xx, yy in ((x - k, y), (x + k, y), (x, y - k), (x, y + k))
                                if 0 <= xx < W and 0 <= yy < st.h]
            near6, near12 = around(6), around(12)
            if any(abs(v) > 24 for v in near6):
                if all(v <= 24 for v in near6):   # the land's side of the step (the floor's is under the liquid)
                    band.append((h, lum(pa[x, y])))
            elif all(abs(v) <= 24 for v in near12):
                inner.append((h, lum(pa[x, y])))
        if band:
            level = sorted(h for h, _ in band)[len(band) // 2]
            inner = [v for v in inner if abs(v[0] - level) <= 24]
        if len(band) >= 60 and len(inner) >= 200:
            import statistics
            mb, mi = statistics.mean(a for _, a in band), statistics.mean(a for _, a in inner)
            sb, si = statistics.pstdev(a for _, a in band), statistics.pstdev(a for _, a in inner)
            if abs(mb - mi) > SHORE_MEAN * mi or sb > SHORE_GRAIN * max(si, 1):
                out.append(f"paint: by a shore the paint differs from the rest of the trail ({len(band)} px: brightness "
                           f"{mb:.0f} against {mi:.0f}, grain {sb:.0f} against {si:.0f})")
    if kind == "painted":
        st.memo["painted"] = (meta, st.H, st.colour, st.grid)
    return out


@check
def restored_check(st):
    if st.tag != "restored" or "painted" not in st.memo:
        return []
    meta, Hp, colp, gridp = st.memo.pop("painted")
    pa, pp = st.colour.load(), colp.load()
    same = differ = 0
    for (x, y), (d, t) in trail(meta, st.w, st.h, 0.6).items():
        i = y * st.w + x
        if st.H[i] != Hp[i]:
            continue
        same += 1
        a, b = pa[x, y], pp[x, y]
        if abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2]) > 24:
            differ += 1
    if same == 0:
        return ["restored: the ground under the trail did not come back to its height"]
    if differ > 0.02 * same:
        return [f"restored: {differ} of {same} px of the painted trail (the ground back at its height) lost their colours"]
    return []


def differences(za, zb, st):
    """Colour px (more than a step of 565 apart), depth px, GRID cells and objects (as sets) between two exports."""
    ga, oa, _, Ha, ca = state_of(za, st)
    gb, ob, _, Hb, cb = state_of(zb, st)
    from PIL import ImageChops
    diff = ImageChops.difference(ca, cb).convert("L").point(lambda v: 255 if v > 8 else 0)
    colour = sum(1 for v in diff.getdata() if v)
    depth = sum(1 for a, b in zip(Ha, Hb) if a != b)
    cells = sum(1 for ra, rb in zip(ga, gb) for a, b in zip(ra, rb) if a != b)
    sa = sorted((n, round(x), round(y), round(z)) for n, x, y, z in oa)
    sb = sorted((n, round(x), round(y), round(z)) for n, x, y, z in ob)
    objects = len(set(sa) ^ set(sb))
    return colour, depth, cells, objects


CLEANED = []   # the run's table: (seed, what was scribbled and how it was cleaned, colour px, depth px, GRID cells, objects)


@check
def clean_check(st):
    if st.tag == "clean":
        st.memo["clean"] = st.zip
        return []
    if not st.tag.startswith("cleaned ") or "clean" not in st.memo:
        return []
    ways = json.loads(st.tag.partition(" ")[2])
    d = differences(st.zip, st.memo["clean"], st)
    CLEANED.append((st.seed, "; ".join(f"{a}: {b}" for a, b in ways)) + d)
    return [f"cleaned: the map differs from the clean one by {d[0]} colour px, {d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"] if any(d) else []


@check
def whole_check(st):
    if st.tag in ("point",) and "base" not in st.memo:
        st.memo["base"] = st.zip   # the new map: the history's start
    if st.tag == "base":
        st.memo["base"] = st.zip
    if st.tag == "end" or st.tag.startswith("cleaned "):
        st.memo["end"] = st.zip
    if st.tag == "whole-undo" and "base" in st.memo:
        d = differences(st.zip, st.memo["base"], st)
        if any(d):
            return [f"whole undo: the map differs from the history's start by {d[0]} colour px, {d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"]
    if st.tag == "whole-redo" and "end" in st.memo:
        d = differences(st.zip, st.memo["end"], st)
        if any(d):
            return [f"whole redo: the map differs from the end by {d[0]} colour px, {d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"]
    return []


REVERSED = []   # the run's table: (seed, step, what, the way back, colour px, depth px, GRID cells, objects)


@check
def reverse_check(st):
    if st.tag == "rev-base":
        st.memo["rev-base"] = st.zip
        return []
    exports = st.memo.get("exports", [])
    if st.tag.startswith("reverse2 ") and len(exports) >= 3:   # the dense steps': the export before the step's own
        base = exports[-3]
    elif st.tag.startswith("reverse ") and "rev-base" in st.memo:
        base = st.memo.pop("rev-base")
    else:
        return []
    meta = json.loads(st.tag.partition(" ")[2])
    d = differences(st.zip, base, st)
    REVERSED.append((st.seed, st.step, meta["what"], meta["kind"]) + d)
    # exact by design: the eraser over a lake of this session (the ground under it given back), a sheet taken away, the
    # right button over its trail (one pass gives the original back, since 2026-12-11), the GRID after FLATTEN at the
    # ground's level; FLATTEN's picture is drawn again: its numbers go to the table only
    if meta["kind"] in ("eraser", "sheet away", "right button", "way back") and any(d):
        return [f"reverse: {meta['what']} taken back by the {meta['kind']} differs from before it by {d[0]} colour px, {d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"]
    if meta["kind"] == "flatten" and d[2]:
        return [f"reverse: FLATTEN to the ground's level left {d[2]} GRID cells off"]
    return []


def check_run(folder, quiet=False):
    """Checks the exports of a run (its plan.json): the failures, by seed."""
    p = json.load(open(os.path.join(folder, "plan.json")))
    global RELIEF
    RELIEF = RELIEF or p.get("relief", False)   # a run made with --relief is checked with it
    work = tempfile.mkdtemp(prefix="fuzz_")
    failures = {}
    depths = depth_lines(folder)
    at = 0
    for seed, info in p["seeds"].items():
        memo, prev = {}, None
        for name, k, tag in info["exports"]:
            z = os.path.join(folder, name + ".zip")
            if not os.path.exists(z):
                failures.setdefault(seed, []).append((k, "export missing (the run stopped before it)"))
                break
            d = unpack(z, work)
            st = State()
            st.grid, st.objs, (st.w, st.h), st.H, st.colour = read_state(d)
            st.tag, st.zip, st.prev, st.memo, st.work, st.seed, st.step = tag, z, prev, memo, work, seed, k
            st.depth = depths[at] if at < len(depths) else None
            memo.setdefault("exports", []).append(z)
            st.label_before = info["actions"][k - 1][0] if k else None
            at += 1
            found = [f for c in CHECKS for f in c(st)]
            for f in found:
                failures.setdefault(seed, []).append((k, f))
            if not quiet:
                print(f"seed {seed} step {k:3d} {tag:7s}: " + ("; ".join(found) if found else "ok"))
            prev = z
    return failures, p


def report(failures, p, folder=None):
    if CLEANED:
        rows = ["| seed | scribbled and cleaned (newest first) | colour px | depth px | GRID cells | objects |", "|---|---|---|---|---|---|"]
        rows += [f"| {a} | {b} | {c} | {d} | {e} | {f} |" for a, b, c, d, e, f in CLEANED]
        print("\nscribbled, cleaned with the tools, against the clean map:\n" + "\n".join(rows))
        if folder:
            open(os.path.join(folder, "cleaned.md"), "w").write("\n".join(rows) + "\n")
    if REVERSED:
        rows = ["| seed | step | change | way back | colour px | depth px | GRID cells | objects |", "|---|---|---|---|---|---|---|---|"]
        rows += [f"| {a} | {b} | {c} | {d} | {e} | {f} | {g} | {h} |" for a, b, c, d, e, f, g, h in REVERSED]
        print("\nthe tools' ways back against the map before the change:\n" + "\n".join(rows))
        if folder:
            open(os.path.join(folder, "reverse.md"), "w").write("\n".join(rows) + "\n")
    if not failures:
        print("\nall checks passed")
        return 0
    print()
    for seed, fs in failures.items():
        k, what = fs[0]
        acts = p["seeds"][seed]["actions"][: k + 1]
        print(f"seed {seed}: first failure at step {k}: {what}")
        print("  the steps up to it: " + " | ".join(a for a, s, c in acts if a != "checkpoint"))
        print("  its steps for the rig: " + ",".join(s for a, s, c in acts))
    return 1


def seeds_of(text):
    out = []
    for part in text.split(","):
        a, _, b = part.partition("-")
        out += list(range(int(a), int(b or a) + 1))
    return out


def weights_of(text):
    out = {}
    for part in filter(None, (text or "").split(",")):
        n, _, w = part.partition("=")
        if n not in STEPS:
            sys.exit(f"no step '{n}' (the steps: {', '.join(STEPS)})")
        out[n] = float(w)
    return out


def run(game, seeds, steps, name, timeout, weights=None, actions_of=None):
    all_steps, info = [], {}
    for seed in seeds:
        actions = actions_of(seed) if actions_of else plan(seed, steps, weights)
        text, exports = steps_of(seed, actions)
        all_steps.append(text)
        info[str(seed)] = {"actions": actions, "exports": exports}
        if seed in DENSE_GROUPS:
            info[str(seed)]["groups"] = DENSE_GROUPS[seed]
    maps = ";".join(f"maps\\fz{s}" for s in seeds)
    out = rig(game, name, ",".join(all_steps), timeout, maps)
    os.makedirs(out, exist_ok=True)
    json.dump({"seeds": info, "steps": steps, "weights": weights or {}, "relief": RELIEF}, open(os.path.join(out, "plan.json"), "w"), indent=1)
    return out


def minimise(game, seed, steps, name, tries, timeout, weights=None):
    """Greedy: drop each action in turn (from the last before the failure back); keep a drop when the check still fails."""
    actions = plan(seed, steps, weights)
    folder = run(game, [seed], steps, name + "_0", timeout, weights)
    failures, p = check_run(folder, quiet=True)
    if str(seed) not in failures:
        print("the seed does not fail")
        return 0
    k = failures[str(seed)][0][0]
    kept = [a for a in actions[: k + 1] if a[0] != "checkpoint"] + [("checkpoint", actions[k][1] if actions[k][0] == "checkpoint" else
                                                                     f"Smaps\\fz{seed}\\fz{seed}.map@3", actions[k][2] or "point")]
    i, n = len(kept) - 2, 1
    while i >= 1 and n <= tries:
        trial = kept[:i] + kept[i + 1:]
        folder = run(game, [seed], steps, f"{name}_{n}", timeout, weights, actions_of=lambda s: trial)
        f, _ = check_run(folder, quiet=True)
        if str(seed) in f:
            kept = trial
            print(f"try {n}: without step {i} ({kept[i - 1][0] if i <= len(kept) else ''}) it still fails")
        n += 1
        i -= 1
    print("shortest series found: " + " | ".join(a for a, s, c in kept))
    print("its steps for the rig: " + ",".join(s for a, s, c in kept))
    return 1


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    a = sub.add_parser("run"); a.add_argument("--game", required=True); a.add_argument("--seeds", default="1-5")
    a.add_argument("--steps", type=int, default=30); a.add_argument("--name", default="fuzz"); a.add_argument("--timeout", type=int, default=60)
    a.add_argument("--clean", action="store_true", help="the scribble-and-clean scenario (plan_clean): --steps scribbles a seed")
    a.add_argument("--dense", action="store_true", help="every tool one over another in three small fields (plan_dense): --steps steps a seed")
    a.add_argument("--edge", type=float, default=None, help="the share of drags over the map's right or bottom edge (0.15)")
    c = sub.add_parser("check"); c.add_argument("folder")
    s = sub.add_parser("steps"); s.add_argument("--seed", type=int, required=True); s.add_argument("--steps", type=int, default=30)
    s.add_argument("--dense", action="store_true")
    m = sub.add_parser("minimise"); m.add_argument("--game", required=True); m.add_argument("--seed", type=int, required=True)
    m.add_argument("--steps", type=int, default=30); m.add_argument("--name", default="fuzzmin"); m.add_argument("--tries", type=int, default=20)
    m.add_argument("--timeout", type=int, default=20)
    for x in (a, s, m):
        x.add_argument("--weights", default="", help="name=weight,... (the steps: " + ", ".join(STEPS) + "; 0 leaves one out)")
    for x in (a, c, s, m):
        x.add_argument("--relief", action="store_true", help=f"pits filled by a drag (the step pitfill, weight {RELIEF_PIT}) "
                       "and the checks of the relief's depth and of the band under the last row, on maps without liquids")
    o = ap.parse_args()
    global EDGE, RELIEF
    EDGE = getattr(o, "edge", None)
    RELIEF = o.relief
    if o.cmd == "steps":
        print(steps_of(o.seed, plan_dense(o.seed, o.steps) if o.dense else plan(o.seed, o.steps, weights_of(o.weights)))[0])
        return 0
    if o.cmd == "minimise":
        return minimise(o.game, o.seed, o.steps, o.name, o.tries, o.timeout, weights_of(o.weights))
    if o.cmd == "run":
        actions_of = ((lambda seed: plan_dense(seed, o.steps)) if o.dense else
                      (lambda seed: plan_clean(seed, o.steps)) if o.clean else None)
        folder = run(o.game, seeds_of(o.seeds), o.steps, o.name, o.timeout, weights_of(o.weights), actions_of=actions_of)
    else:
        folder = o.folder
    failures, p = check_run(folder)
    if any(i.get("groups") for i in p["seeds"].values()):
        dense_report(failures, p, folder)
    return report(failures, p, folder)


if __name__ == "__main__":
    sys.exit(main())
