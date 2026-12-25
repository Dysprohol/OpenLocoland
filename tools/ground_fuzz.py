r"""Random runs of the editor's ground and liquid tools in the test rig, with checks after them.

A seed gives a repeatable series of steps on a new 1024 x 768 map: Ground height in every mode (raise and lower, FLATTEN,
SMOOTH, RAMP, ROUGH, REPAIR) with random size, strength and edge, the Water tool's kinds laid and taken away, its
RECTANGLE's sheets (the Region tool's MAKES until 2026-12-17), Paint with random textures, size, strength and edge (left and right button), undo and redo, save and load,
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
            (a liquid's shore included), the liquids' tiles and sheets not moved; and no specks of the old ground's
            colours inside it (old_specks)
  shaped    (the step paintshape, --weights paintshape=N) a trail painted at full strength, then SMOOTH and RAISE over it:
            no specks of the ground's colours from before the paint inside the trail (the maintainer's ChokePoint,
            2026-12-17: green specks in a Desert stroke after SMOOTH / RAISE / SMOOTH)
  restored  a trail painted, a liquid laid over it and the whole area erased in the same session: where the ground is
            back at its height, its colours are the painted ones
  whole     at the seed's end Ctrl+Z as far as the history goes gives the map at the history's start (the new map, or the
            last load: a load starts the history again) and Ctrl+Y all the way the map at the end, the same as `undo`
  reverse   a change and the tool's own way back (the Water eraser over a lake of this session, Paint's right button over
            its trail, a RECTANGLE's sheet taken away with Shift+drag, FLATTEN back to the ground's level) against the map before the change:
            colour px, depth px, GRID cells and objects that differ, into the run's table (reverse.md); a way back that
            should give the map back exactly (the eraser, the sheet, FLATTEN's GRID) fails when it does not
  relief    (--relief) on a map without liquids every pixel's depth within 2 levels of the GRID's ground it shows,
            worked out here from the export with the editor's walk - no part of the picture left out (Check the track's
            count leaves out its 128 px squares agreeing with their ground under 90 %)
  band      (--relief) the same for the band under the last row (down to the frame), which Check the track does not count

    python tools/ground_fuzz.py run --game build\X [--seeds 1-5] [--steps 30] [--name fuzz] [--timeout 150] [--weights ..]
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
import argparse, array, glob, hashlib, json, math, os, random, re, shutil, subprocess, sys, tempfile, zipfile
try:   # the whole-picture walks in arrays when numpy is there (a 4096 x 3072 map: seconds, not minutes, a checkpoint)
    import numpy as np
except ImportError:
    np = None

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
MAP_TOOL = os.path.join(HERE, "map_tool.py")
RIG = os.path.join(HERE, "rig", "rig.ps1")
GUEST = os.path.join(HERE, "rig", "guest", "editor_steps.ps1")

AREA = (160, 130, 860, 520)          # the working area on the screen at camera 0, 0 (1024 x 768, the map at level 70)
AREA0 = AREA
# --size: the new map's size (File > New: 512 to 4096 a side, 256 a step, the area up to 4096 x 3072). The plan's points
# are the picture's (the map's screen at the view 0, 0); drag() and at() pick the view that shows them. On a map bigger
# than the default each step's working area is moved (`where_of`): the middle, along the four edges and into the four
# corners - the whole map, not its top left corner
MAP_W, MAP_H = 1024, 768
# --terrain N: the seed's map made on mission N's terrain (File > New's "the terrain of mission N", its size: editor_newmap.cpp
# CAMPAIGN), a ground with relief of its own - the depth's checks count what the tools add to it (terrain_check)
TERRAIN = 0
PROBE_FIRST = True   # run(): a seed's probe as a job of its own before the long one (--no-probe-first: not)
PROBE_ONLY = False   # --probe-only: the probe job alone (a new size or terrain tried, the long job not run)
TERRAIN_SIZES = {1: (1024, 768), 2: (2048, 1536), 3: (2048, 1536), 4: (2048, 1536), 5: (2048, 1536), 6: (2048, 1536),
                 7: (2048, 1536), 8: (3072, 2304), 9: (3072, 2304), 10: (2048, 1536), 11: (3072, 2304), 12: (2048, 1536),
                 13: (3072, 2304), 14: (3072, 2304), 15: (3072, 2304), 16: (3072, 2304), 17: (3072, 2304), 18: (3072, 2304),
                 19: (2048, 1536), 20: (3072, 2304)}


def home():
    """The view the plan's steps start and end in: 0, 0 (a map smaller than the window shows whole there: window())."""
    return 0, 0


def window():
    """How the map's screen lies in the 1024 x 768 window: (s, left, top, own w, own h). A map smaller than the window on an
    axis has a logical screen of its own size on that axis, stretched s times into the window, centred (zoom_view.cpp
    "A small map", own_stretch); the mouse is mapped back to it. The camera then goes 300 px of the window past the map,
    300 / s of the map (camera.cpp). Until 2026-12-17 the plan took the window as the map's screen at any size.
    THE EDGE SCROLLING. The mouse is mapped to the logical screen (screen_scaling.cpp to_logical), so a click on a row's
    button beside the picture (the black bars of a small map: Ground height's RAISE/LOWER at the window's 127, 658 on
    512 x 512, left of the picture's 128; on 4096 x 512 the rows and the bar under the picture's bottom at 640) is the
    cursor at the logical screen's edge or past it: the engine scrolls the view as long as it rests there, to the
    camera's limit. So on such a map every click and drag on the map sets its view first (V puts the cursor in the
    middle, editor.cpp TEST_VIEW), and its points keep 7 px of the logical screen from the picture's sides (the engine's
    edge zone is 5, World_UpdateScroll; SAFE keeps 12 at the window's own). The rig's a-512 (V -256, -128) and a-512b_probe (V 0, 0): each probe after the RAISE/LOWER
    click landed at the picture's x 56 - the camera at -200, the left limit (a-512b's screenshots: the map's left edge
    at the window's 128 before the click, 428 after) - and at its y as V set it (a-512: cells 7,39 / 7,23 at the levels
    200 / 70; a-512b: 7,55)."""
    if MAP_W >= 1024 and MAP_H >= 768:
        return 1.0, 0.0, 0.0, 1024, 768
    lw, lh = min(MAP_W, 1024), min(MAP_H, 768)
    s = min(1024 / lw, 768 / lh)
    return s, (1024 - lw * s) / 2, (768 - lh * s) / 2, lw, lh


def plain():
    """Whether the window shows the map's screen as it is (a map as big as the window or bigger)."""
    return window()[:3] == (1.0, 0.0, 0.0)


def picture_box():
    """Where a point of the map may be in the window: SAFE, and 7 px of the logical screen in from the picture's sides
    (World_UpdateScroll 0x41c830 scrolls with the cursor at 5 px from the logical screen's side or nearer)."""
    s, left, top, lw, lh = window()
    e = 7 * s   # whole window pixels: a point rounded to the step's pixel stays inside
    return (max(SAFE[0], math.ceil(left + e)), max(SAFE[1], math.ceil(top + e)), min(SAFE[2], math.floor(left + lw * s - e)),
            min(SAFE[3], math.floor(top + lh * s - e)))


def view_margin():
    """How far past the map's sides the plan lets the view's top left go, in map px (the camera's 300 of the window)."""
    return VIEW_MAX / window()[0]


def to_window(x, y, v):
    """A point of the picture as the window shows it with the view's top left at v."""
    s, left, top, _, _ = window()
    return left + s * (x - v[0]), top + s * (y - v[1])


def home_step():
    return "V%d:%d@2" % home()
TILES = {199: "dark water", 204: "light water", 205: "swamp", 229: "swamp 2", 293: "lava"}
SHEETS = {750}                       # the Region tool's own (light water region)
MARKS = {504, 510, 206, 337, 441}    # the liquids' effect marks (generators), a level over their liquid
# the editor's rows at 1024 x 768 (the y of the row, the x of each button)
# the Ground height tool's modes, clicked by their words in the rows (test_game.ps1's T step, editor_edit.cpp
# edit_option_middle): until 2026-12-16 by fixed places (90, 185, 260, 330, 390 at y 659), and on the build with REPAIR MAP
# apart from the modes 260 was FLATTEN - the series never tested SMOOTH (--relief seed 42: "smooth" raised a plateau,
# FLATTEN to the level an Alt+click had taken on the map before)
HEIGHT_MODES = {"raise": "RAISE/LOWER", "flatten": "FLATTEN", "smooth": "SMOOTH", "ramp": "RAMP", "rough": "ROUGH"}


def mode_step(name):
    """The rig's step that clicks a mode of the Ground height tool."""
    return f"T{HEIGHT_MODES[name]}@1"
# REPAIR MAP (since 2026-12-16 a button of Ground height's rows, the whole map at once; before, a sixth mode at x 455 drawn
# with the brush): "repair" stays among the plans' choices where the mode was, so the plans' other steps are as before
REPAIR_MAP = "k327:698@1,TREPAIR MAP@3"
MODES_PLANNED = list(HEIGHT_MODES) + ["repair"]
# the Water tool's KIND, clicked by its words (T<label>:><words>): until 2026-12-17 by fixed places at y 659 (235, 390, 518,
# 630, 745), which the row's other groups move (its rows are centred: WATERS on a map without water, SHAPE). The sheets
# were the Region tool's MAKES (k450, then 280 ... 815); since the waters as things of the map they are the Water tool's
# SHAPE: RECTANGLE, the Region tool makes regions only. Every brush step sets SHAPE: BRUSH first (WATER_TOOL).
WATER_KINDS = {"light": "LIGHT WATER", "dark": "DARK WATER", "swamp": "SWAMP", "swamp2": "SWAMP 2", "lava": "LAVA"}
SHEET_KINDS = WATER_KINDS


def kind_step(kind):
    """The rig's step that picks a kind of the Water tool."""
    return f"TKIND:>{WATER_KINDS[kind]}@1"


WATER_TOOL = "k409:698@1,TSHAPE:>BRUSH@1,TBED:>ON@1"   # the Water tool with its brush, the bed painted as before 2026-12-17
# (BED: OFF by default from then until change 660, ON since; the step sets it either way, and a build without the row
# clicks nothing there, so old and new builds run alike)


def sheet_tool(kind):
    """The Water tool's RECTANGLE of a kind (the Region tool's sheet before)."""
    return f"k409:698@1,{kind_step(kind)},TSHAPE:>RECTANGLE@1"
# the brush's buttons of Ground height's and Paint's rows, clicked by their words (test_game.ps1's T<text>: the editor gives
# the button's middle wherever its row puts it, editor_edit.cpp edit_option_middle). Until 2026-12-16 fixed places, of
# which Ground height's SIZE - and + (600, 650) and Paint's STRENGTH - and + (609, 670) were off: Paint's "strength +"
# was its "-", the label's "strength -" nothing, so a stroke the plan took for full strength was not (the paint checks'
# "full-strength trail kept the old ground", "a HARD edge fades"), and Ground height's size never changed. Seeds planned
# before give other rig steps now.
BRUSH = {"size-": "SIZE:>-", "size+": "SIZE:>+", "strength-": "STRENGTH:>-", "strength+": "STRENGTH:>+", "soft": "EDGE:>SOFT",
         "hard": "EDGE:>HARD"}


def brush(button):
    """The rig's step that clicks a brush button of the tool chosen (Ground height or Paint)."""
    return f"T{BRUSH[button]}@1"


# Paint's brush as the plan takes it at a seed's start (Context: 40 px, strength 5) - the editor keeps its brush from the
# seed before (one game for all the seeds), so each seed sets it: the smallest, then up to 40, and the strongest
BRUSH_RESET = ",".join(["k368:698@1"] + [brush("size-")] * 24 + [brush("size+")] * 4 + [brush("strength+")] * 4)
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
    x0, y0 = r.randint(max(16, MAP_W - 724), MAP_W - 164), r.randint(max(16, MAP_H - 508), MAP_H - 248)
    x1, y1 = r.choice([(MAP_W + 16, r.randint(max(16, MAP_H - 508), MAP_H - 8)), (r.randint(max(16, MAP_W - 724), MAP_W - 14), MAP_H + 16),
                       (MAP_W + 16, MAP_H + 16)])
    return f"{x0}:{y0}-{x1}:{y1}" if r.random() < 0.5 else f"{x1}:{y1}-{x0}:{y0}"


SPLIT_DRAGS = []   # drag(): the drags made in pieces on a map smaller than the window


def drag(button, seg, wait=2, depth=0):
    """A drag's rig steps (`seg`: its two points on the picture, i.e. the screen's at the view 0, 0): as it is when the
    screen's map area shows all of it, else in the view nearest to 0, 0 that does (view_for) and the view back. Until
    2026-12-16 a drag past the screen went to the view 200, 200 whatever it was: a drag at the map's top or left went
    off the screen (a negative row: the rig's job stopped), and nothing kept off the tool's rows or the plates at the
    top right."""
    x0, y0, x1, y1 = segment(seg)
    v = view_for([(x0 + (x1 - x0) * k / 16, y0 + (y1 - y0) * k / 16) for k in range(17)])
    if v is None and not plain() and depth < 3 and math.hypot(x1 - x0, y1 - y0) > 64:
        # a map smaller than the window shows less of itself than a drag across it (512 x 512: 498 x 384 of it away from
        # the edge zone): the drag in two halves, each in its view - two strokes (SPLIT_DRAGS: the plans check that no
        # undo or redo takes one of them back alone)
        xm, ym = (x0 + x1) / 2, (y0 + y1) / 2
        SPLIT_DRAGS.append(seg)
        return (drag(button, f"{x0:.0f}:{y0:.0f}-{xm:.0f}:{ym:.0f}", wait, depth + 1) + "," +
                drag(button, f"{xm:.0f}:{ym:.0f}-{x1:.0f}:{y1:.0f}", wait, depth + 1))
    if v is None:
        raise PlanError(f"no view shows the drag {seg}")
    if v == (0, 0) and plain():
        return f"{button}{seg}@{wait}"
    (a, b), (c, d) = to_window(x0, y0, v), to_window(x1, y1, v)
    vx, vy = v
    return f"V{vx}:{vy}@2,{button}{a:.0f}:{b:.0f}-{c:.0f}:{d:.0f}@{wait}" + ("" if v == home() else f",{home_step()}")


# Where a step may point on the screen (1024 x 768, test_game.ps1's mouse): the map's view, 12 px in from the window's
# sides (the edge scrolls the view), above the tool's rows over the bar (their top at 597 with two rows) and not under the
# plates at the top right (the time of day, the music and its volume: x over 672 above y 84). The view (V<x>:<y>, its
# top left corner on the map) goes up to 300 px past a 1024 x 768 map's sides; the plan keeps within 256.
SAFE = (12, 12, 1011, 588)
PLATES = (672, 84)
UI_ROWS = (618, 659, 698, 740)   # 740: the bar's second row (the Select tool)   # the tool's rows and the bar: clicks there (in the view 0, 0) are buttons, not the map
VIEW_MAX = 256


class PlanError(Exception):
    pass


def on_screen(x, y):
    x_lo, y_lo, x_hi, y_hi = picture_box()
    return x_lo <= x <= x_hi and y_lo <= y <= y_hi and not (x > PLATES[0] and y < PLATES[1])


def view_for(points):
    """The view (vx, vy) that shows every point (the picture's, i.e. the screen's at the view 0, 0) on the screen's map
    area - (0, 0) when it does, else the nearest one -, None when none does."""
    xs, ys = [p[0] for p in points], [p[1] for p in points]
    s, left, top, lw, lh = window()
    m = view_margin()
    # a point's window x is left + s (x - vx): inside SAFE and the picture's part of the window
    x_lo, y_lo, x_hi, y_hi = picture_box()
    lox, hix = max(max(xs) - (x_hi - left) / s, -m), min(min(xs) - (x_lo - left) / s, MAP_W - lw + m)
    loy, hiy = max(max(ys) - (y_hi - top) / s, -m), min(min(ys) - (y_lo - top) / s, MAP_H - lh + m)
    if lox > hix or loy > hiy:
        return None
    hx, hy = home()
    near = lambda lo, hi, h: int(math.ceil(lo)) if lo > h else int(math.floor(hi)) if hi < h else h
    vx0, vy0 = near(lox, hix, hx), near(loy, hiy, hy)
    ok = lambda vx, vy: all(on_screen(*to_window(x, y, (vx, vy))) for x, y in points)
    if ok(vx0, vy0):
        return vx0, vy0
    # under the plates: the points moved down (a smaller vy) or left (a bigger vx), the least first
    tries = sorted({(vx, vy) for vx in range(int(math.ceil(lox)), int(math.floor(hix)) + 1, 8)
                    for vy in range(int(math.ceil(loy)), int(math.floor(hiy)) + 1, 8)}, key=lambda v: abs(v[0] - hx) + abs(v[1] - hy))
    for vx, vy in tries:
        if ok(vx, vy):
            return vx, vy
    return None


def check_steps(text):
    """The places a step string points at that are not on the screen's map area (with the views it sets), [] when none."""
    bad, view = [], home()
    for tok in text.split(","):
        body = tok.split("@", 1)[0]
        m = re.fullmatch(r"V(-?\d+):(-?\d+)", body)
        if m:
            view = (int(m.group(1)), int(m.group(2)))
            _, _, _, lw, lh = window()
            m = view_margin()
            if not (-m <= view[0] <= MAP_W - lw + m and -m <= view[1] <= MAP_H - lh + m):
                bad.append(f"{tok} (a view past the camera's reach)")
            continue
        m = re.fullmatch(r"([lbdg])(-?\d+(?:\.\d+)?):(-?\d+(?:\.\d+)?)-(-?\d+(?:\.\d+)?):(-?\d+(?:\.\d+)?)(?::.*)?", body)
        if m:
            x0, y0, x1, y1 = (float(m.group(k)) for k in range(2, 6))
            if not all(on_screen(x0 + (x1 - x0) * k / 16, y0 + (y1 - y0) * k / 16) for k in range(17)):
                bad.append(f"{tok} (view {view[0]}:{view[1]})")
            continue
        m = re.fullmatch(r"([kpjJms])(-?\d+):(-?\d+)(?::-?\d+)*", body)
        if m:
            x, y = int(m.group(2)), int(m.group(3))
            if view == home() and y in UI_ROWS and 0 <= x < 1024:
                continue   # a button of the tool's rows or the bar
            if not on_screen(x, y):
                bad.append(f"{tok} (view {view[0]}:{view[1]})")
    return bad


def check_plan(seed, actions):
    """Every place every action of a seed's plan points at: (step, label, what) for each that is off the map area."""
    out = []
    for k, (label, s, tag) in enumerate(actions):
        if s:
            out += [(k, label, b) for b in check_steps(s)]
    return out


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
        self.level = 70                     # the new map's ground level (--relief: 70 or 200)
        self.spots = []                     # screen points where liquids, sheets and hills were laid: paint goes there too
        self.waters, self.wn = [], 0        # --waters: the waters the plan laid (water_steps), the W tags made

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
        return f"{cl(x0, 16, MAP_W - 24)}:{cl(y0, 16, AREA[3] + 60)}-{cl(x1, 16, MAP_W - 24)}:{cl(y1, 16, AREA[3] + 60)}"

    def laid(self, seg):
        (x0, y0), (x1, y1) = [map(int, e.split(":")) for e in seg.split("-")]
        self.spots.append(((x0 + x1) // 2, (y0 + y1) // 2))


def brush_row(r, choices=("size-", "size+", "strength-", "strength+")):
    out = [brush(r.choice(choices)) for _ in range(r.randint(0, 3))]
    return out + [brush(r.choice(['soft', 'hard']))]


@step("height", 30)
def height_step(r, c):
    mode = r.choice(MODES_PLANNED)
    s = [f"k{TOOLS['height']}:698@1", mode_step(mode) if mode in HEIGHT_MODES else "k0:659@1"] + brush_row(r)
    how = r.random()
    if how < 0.4:
        x, y = point(r)
        s += [at("k", x, y)] * r.randint(1, 4)
        c.spots.append((x, y))
    else:
        seg = line(r) if r.random() < (0.85 if EDGE is None else 1 - EDGE) else edge_line(r)
        s.append(drag('l' if how < 0.8 else 'b', seg))
        c.laid(seg)
    if mode == "repair":   # the button (the brush's numbers drawn as before, unused)
        return [("height repair map", REPAIR_MAP, None)]
    return [(f"height {mode}", ",".join(s), None)]


@step("water", 18)
def water_step(r, c):
    kind = r.choice(list(WATER_KINDS))
    seg = line(r) if r.random() < (0.85 if EDGE is None else 1 - EDGE) else edge_line(r)
    c.laid(seg)
    return [(f"water {kind}", f"{WATER_TOOL},{kind_step(kind)},{drag('l', seg)}", None)]


@step("rekind", 5)
def rekind_step(r, c):
    # a liquid laid, then another kind drawn over it along the same line (the rule C: a stroke changes the kind)
    a, b = r.sample(list(WATER_KINDS), 2)
    seg = line(r)
    c.laid(seg)
    w = f"{WATER_TOOL}"
    return [(f"rekind {a} -> {b}", f"{w},{kind_step(a)},{drag('l', seg)},{kind_step(b)},{drag('l', seg)}", None)]


@step("lakes", 4)
def lakes_step(r, c):
    # two kinds side by side, the second a little higher up the screen (another ground, another level)
    a, b = r.sample(list(WATER_KINDS), 2)
    x0, y0, x1, y1 = segment(line(r, 200))
    d = r.randint(50, 90)
    s1, s2 = f"{x0:.0f}:{y0:.0f}-{x1:.0f}:{y1:.0f}", f"{x0:.0f}:{max(4, y0 - d):.0f}-{x1:.0f}:{max(4, y1 - d):.0f}"
    c.laid(s1)
    c.laid(s2)
    w = f"{WATER_TOOL}"
    return [(f"lakes {a} + {b}", f"{w},{kind_step(a)},{drag('l', s1)},{kind_step(b)},{drag('l', s2)}", None)]


@step("object", 6)
def object_step(r, c):
    # a footbridge (the maintainer's paint by a lake had one), a gun turret or a run of track, at a place something
    # was laid - over water, on a shore or a slope
    x, y = c.spot(r)
    what = r.choice(["footbridge", "turret", "track"])
    if what == "track":
        s = f"51@1,{drag('l', f'{max(4, x - 90)}:{y}-{min(MAP_W - 5, x + 90)}:{max(4, y + r.randint(-40, 40))}')},27@1"
    else:
        s = f"P{184 if what == 'footbridge' else 110}:0@1,{at('k', x, y, 2)},27@1"
    return [(f"object {what}", s, None)]


@step("unwater", 8)
def unwater_step(r, c):
    return [("unwater", f"{WATER_TOOL},{drag('b', line(r))}", None)]


@step("sheet", 6)
def sheet_step(r, c):
    kind = r.choice(list(SHEET_KINDS))
    x0, y0 = point(r)
    x1, y1 = min(AREA[2], x0 + r.randint(60, 300)), min(AREA[3], y0 + r.randint(60, 200))
    c.spots.append(((x0 + x1) // 2, (y0 + y1) // 2))
    return [(f"sheet {kind}", f"{sheet_tool(kind)},{drag('l', f'{x0}:{y0}-{x1}:{y1}')}", None)]


def paint_stroke(r, c, button=None):
    """Paint's steps and what the checks need to know of the stroke (its drag, the brush's radius, strength and edge)."""
    texture = r.randint(0, 23)
    s = [f"k{TOOLS['paint']}:698@1", f"k{165 + 20 * texture}:659@1"]
    for _ in range(r.randint(0, 3)):
        b = r.choice(["size-", "size+", "strength-", "strength+"])
        s.append(brush(b))
        c.press(b)
    hard = r.random() < 0.5
    s.append(brush('hard' if hard else 'soft'))
    button = button or r.choice("lb")
    seg = c.near_line(r)
    s.append(drag(button, seg))
    meta = {"path": seg, "radius": c.radius, "strength": c.strength, "hard": hard, "button": button, "texture": texture}
    return ",".join(s), meta


@step("paint", 18)
def paint_step(r, c):
    s, meta = paint_stroke(r, c)
    return [c.checkpoint(), ("paint", s, None), c.checkpoint("paint " + json.dumps(meta))]


@step("paintshape", 0)
def paintshape_step(r, c):
    # a trail painted at full strength (hard edge, left button), then SMOOTH along it, RAISE at two points of it and SMOOTH
    # again: a checkpoint after each (shaped_check: no colours of the ground before the paint come back inside it)
    texture = r.randint(0, 23)
    s = [f"k{TOOLS['paint']}:698@1", f"k{165 + 20 * texture}:659@1"]
    for _ in range(5 - c.strength):
        s.append(brush("strength+"))
        c.press("strength+")
    while c.radius < 48:
        s.append(brush("size+"))
        c.press("size+")
    s.append(brush("hard"))
    seg = c.near_line(r)
    s.append(drag("l", seg))
    meta = {"path": seg, "radius": c.radius, "strength": c.strength, "hard": True, "button": "l", "texture": texture}
    c.laid(seg)
    x0, y0, x1, y1 = segment(seg)
    mid = lambda f: (round(x0 + (x1 - x0) * f), round(y0 + (y1 - y0) * f))
    h = f"k{TOOLS['height']}:698@1"
    shaped = "shaped " + json.dumps(meta)
    out = [c.checkpoint(), ("paint", ",".join(s), None), c.checkpoint("paint " + json.dumps(meta)),
           ("smooth over the paint", f"{h},{mode_step('smooth')},{height_brush(7, False)},{drag('l', seg)}", None), c.checkpoint(shaped)]
    for f in (0.35, 0.65):
        x, y = mid(f)
        out += [(f"raise over the paint", f"{h},{mode_step('raise')},{height_brush(5, False)},{at('k', x, y)}", None), c.checkpoint(shaped)]
    out += [("smooth over the paint", f"{h},{mode_step('smooth')},{height_brush(7, False)},{drag('l', seg)}", None), c.checkpoint(shaped)]
    return out


@step("canyon", 0)
def canyon_step(r, c):
    # a deep canyon dug beside a slope (paulevs's white patches, 2026-12-16: FLATTEN across a canyon left pixels 70 levels
    # off - 345): a wide band lowered again and again, a narrower floor in it lowered further, FLATTEN at the ground's level
    # dragged across it both ways, SMOOTH along the upper rim and RAISE over the lower one
    xa, xb = AREA[0] + 20, AREA[2] - 20
    ym = r.randint(AREA[1] + 80, max(AREA[1] + 80, AREA[3] - 120))
    h = f"k{TOOLS['height']}:698@1"
    s = [h, mode_step('raise'), height_brush(8, True)]
    for _ in range(r.randint(8, 14)):
        for dy in (-40, 0, 40):
            s.append(drag('b', f"{xa}:{ym + dy}-{xb}:{ym + dy}"))
    s.append(height_brush(4, True))
    for _ in range(r.randint(8, 14)):
        for dy in (-5, 15):
            s.append(drag('b', f"{xa + 80}:{ym + dy}-{xb - 80}:{ym + dy}"))
    xs = sorted(r.sample(range(xa + 60, xb - 60), 2))
    flat = [mode_step('flatten'), height_brush(6, False), "K18", at('k', 40, 40), "U18@1",
            drag('l', f"{xs[0]}:{max(16, ym - 200)}-{xs[0]}:{min(AREA[3] + 60, ym + 200)}"),
            drag('l', f"{xs[1]}:{min(AREA[3] + 60, ym + 200)}-{xs[1]}:{max(16, ym - 200)}")]
    rims = [mode_step('smooth'), height_brush(7, False), drag('l', f"{xa + 30}:{ym - 80}-{xb - 30}:{ym - 80}"),
            mode_step('raise'), height_brush(5, False), drag('l', f"{xa + 100}:{ym + 90}-{xb - 100}:{ym + 100}")]
    c.spots.append(((xa + xb) // 2, ym))
    return [("canyon dug", ",".join(s), None), c.checkpoint(), ("canyon flattened across", ",".join([h] + flat), None),
            c.checkpoint(), ("canyon's rims", ",".join([h] + rims), None)]


@step("paintwater", 4)
def paintwater_step(r, c):
    # a trail painted, a liquid laid over it and everything erased: the painted ground comes back (the same session)
    global AREA
    s, meta = paint_stroke(r, c, "l")
    kind = r.choice(list(WATER_KINDS))
    w = f"{WATER_TOOL},{kind_step(kind)},{drag('l', meta['path'])}"
    kept = AREA
    if (MAP_W, MAP_H) != (1024, 768):
        # the trail goes through a spot an earlier step laid (near_line), which on a bigger map can lie in another step's
        # area: the eraser goes over the area round the trail's middle (until 2026-12-17 over this step's area: the rig's
        # a-4096-relief seed 61 step 14, the liquid laid at the picture's 534, 196 and the eraser at 2717 - 3617, "0 cells
        # of ground, 0 taken away", and "the ground under the trail did not come back")
        x0, y0, x1, y1 = segment(meta["path"])
        bx0, by0 = min(AREA0[0], MAP_W // 5), min(AREA0[1], MAP_H // 5)
        bx1, by1 = min(AREA0[2], MAP_W - MAP_W // 5), min(AREA0[3], MAP_H - MAP_H // 4)
        ox = max(0, min(max(0, MAP_W - 1024), int((x0 + x1) / 2 - (bx0 + bx1) / 2)))
        oy = max(0, min(max(0, MAP_H - 768), int((y0 + y1) / 2 - (by0 + by1) / 2)))
        AREA = (bx0 + ox, by0 + oy, bx1 + ox, by1 + oy)
    try:
        erase = eraseall_step(r, c)[0]
    finally:
        AREA = kept
    return [c.checkpoint(), ("paint", s, None), c.checkpoint("painted " + json.dumps(meta)), (f"water {kind}", w, None),
            erase, c.checkpoint("restored")]


@step("reverse", 8)
def reverse_step(r, c):
    # a change and the tool's own way back, against the map before the change (reverse_check, the run's reverse.md)
    kind = r.choice(["eraser", "right button", "sheet away", "flatten"])
    rect = None
    seg = line(r, 220)
    x0, y0, x1, y1 = segment(seg)
    if kind == "eraser":
        w = r.choice(list(WATER_KINDS))
        do = f"{WATER_TOOL},{kind_step(w)},{drag('l', seg)}"
        back = f"{WATER_TOOL},{drag('b', seg)}"
        what = f"water {w}"
    elif kind == "right button":
        s, meta = paint_stroke(r, c, "l")
        do, back, what = s, f"k{TOOLS['paint']}:698@1,{drag('b', meta['path'])}", f"paint {meta['radius']} px"
    elif kind == "sheet away":
        w = r.choice(list(SHEET_KINDS))
        xa, ya = point(r)
        xb, yb = min(AREA[2], xa + r.randint(60, 260)), min(AREA[3], ya + r.randint(60, 180))
        do = f"{sheet_tool(w)},{drag('l', f'{xa}:{ya}-{xb}:{yb}')}"
        # Shift+drag over its rectangle takes the kind's tiles and, with the last of them, its region (the right
        # button opens the region's panel)
        back = f"{sheet_tool(w)},K16,{drag('l', f'{xa - 8}:{ya - 8}-{xb + 8}:{yb + 8}')},U16@1"
        what = f"sheet {w}"
        rect = [xa - 8, ya - 8, xb + 8, yb + 8]
    else:
        x, y = point(r)
        do = f"k{TOOLS['height']}:698@1,{mode_step('raise')}," + ",".join([at('k', x, y)] * r.randint(1, 3))
        # FLATTEN at the new map's level (70): Alt+click on ground no stroke has touched (the area's corner), then over it in
        # rows 30 px apart - with a brush that reaches every cell between them at full share (radius 3, a hard edge, full
        # strength: each cell within it goes to the level in one step). Until 2026-12-17 the brush was whatever the seed had
        # left (at the editor's start radius 2, soft, strength 2): a row 30 px from the drags got two soft dabs in all
        # (shares 0.64 and 0.17) and stayed a level or two off - the check expected more than the strokes do (--relief
        # seed 41 step 23, a cell 202 for 200, in a model of the strokes with the rig's 10-move drag too)
        back = (f"{mode_step('flatten')},{height_brush(3, True)},K18,{at('k', AREA[0] - 120, AREA[1] - 90)},U18@1," +
                ",".join(drag('l', f"{x - 90}:{min(BAR_TOP, y + dy)}-{x + 90}:{min(BAR_TOP, y + dy)}") for dy in (-60, -30, 0, 30, 60)))
        what = "hill"
    c.laid(seg)
    return [c.checkpoint("rev-base"), (f"{what} ({kind} back)", do, None), (f"{kind}", back, None),
            c.checkpoint("reverse " + json.dumps(dict({"kind": kind, "what": what}, **({"rect": rect} if rect else {}))))]


@step("undo", 6)
def undo_step(r, c):
    # a step that surely changes the map, then Ctrl+Z: the map of the checkpoint before it
    x, y = point(r)
    split = len(SPLIT_DRAGS)
    s = r.choice([[f"k{TOOLS['height']}:698@1", f"{mode_step('raise')}", at('k', x, y)],
                  [f"{WATER_TOOL}", f"{kind_step(r.choice(list(WATER_KINDS)))}", drag('l', line(r))],
                  [f"k{TOOLS['paint']}:698@1", f"k{165 + 20 * r.randint(0, 23)}:659@1", drag('l', line(r))]])
    if len(SPLIT_DRAGS) > split:   # two strokes: one Ctrl+Z takes back the second alone
        raise PlanError("an undo's drag made in pieces (a map smaller than the window)")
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
    s = [f"{WATER_TOOL}"] + ["107"] * 22   # the brush at its largest (200)
    for y in range(AREA[1] - 60, AREA[3] + 100, 120):
        s.append(drag('b', f"{AREA[0] - 100}:{y}-{AREA[2] + 100}:{y}"))
    s += ["109"] * 20   # back to 40
    c.radius = 40
    return [("eraseall", ",".join(s), None), c.checkpoint("erased" if AREA == AREA0 else "erased " + json.dumps(AREA))]


RELIEF = False   # --relief: the pit and edge steps below in the plan (weights RELIEF_PIT and RELIEF_EDGE unless --weights
RELIEF_PIT = 8   # says), a map at level 70 or 200, and the checks of the relief's depth, of the ground past the last row
RELIEF_EDGE = 10   # and of its file (relief_check, band_check, band_file_check); without it a seed is as before
RELIEF_DAMAGE = 8   # damage put into the picture's depth and REPAIR MAP (damage_step)
RELIEF_LAKE = 8   # the lake laid and taken away on shaped ground (lake_back_step), and Map size at the end of a seed:
MAP_SIZES = ((1024, 1024), (1280, 1024), (1024, 768), (1024, 512), (768, 512))   # grown and cropped both ways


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
    y = r.randint(MAP_H - 82, MAP_H - 68) if bottom else r.randint(AREA[1] + 110, AREA[3] - 110)   # the last row's ground: 694
    toward = r.random() < 0.5
    span = 8 * size + 40
    ya, yb = max(16, y - span), min(MAP_H - 8, y + span)   # inside the frame (768): a stroke begun past it is refused
    if not toward:
        ya, yb = yb, ya
    dig = (f"k{TOOLS['height']}:698@1,{mode_step('raise')},{height_brush(size, r.random() < 0.5)}," +
           ",".join([at("p", x, y)] * clicks))
    # FLATTEN at the level Alt+click takes on ground no other step of this kind touches (the area's corner)
    fill = f"{mode_step('flatten')},K18,{at('k', AREA[0] - 120, AREA[1] - 90)},U18@1," + drag("l", f"{x}:{ya}-{x}:{yb}")
    c.spots.append((x, y))
    where = " at the bottom edge" if bottom else ""
    return [(f"pit of {clicks} clicks, size {size}{where}", dig, None),
            (f"pit filled {'toward' if toward else 'away from'} the viewer", fill, None), c.checkpoint("pitfill")]


@step("edgetools", 0)
def edge_tools_step(r, c):
    """A ground tool across the map's old edge - the GRID's last rows and the rows past it, shown between the last row's
    ground and the frame -, where every tool works as anywhere since 2026-12-16 (raise and lower, FLATTEN, SMOOTH, ROUGH,
    RAMP, REPAIR, Water laid and taken away, Paint); now and then taken back at once (undo)."""
    y_last = MAP_H - 4 - c.level   # the last row's ground on the screen at view 0, 0
    x = r.randint(AREA[0] + 80, AREA[2] - 80)
    ya, yb = r.randint(max(40, y_last - 60), y_last), r.randint(y_last + 8, MAP_H - 6)   # from the map over its old edge
    if r.random() < 0.5:
        ya, yb = yb, ya
    seg = f"{x - r.randint(0, 120)}:{ya}-{x + r.randint(0, 120)}:{yb}"
    tool = r.choice(["raise", "lower", "flatten", "smooth", "rough", "ramp", "repair", "water", "unwater", "paint"])
    height = f"k{TOOLS['height']}:698@1"
    brush = height_brush(r.randint(1, 8), r.random() < 0.5)
    undo = "^90@2"   # one step of the history; each click of raise / lower is one (seed 43 --relief: 6 clicks, one undo, and
    # the 5 left were counted as an undo that did not give the map back - and the 6th, left to redo, as a whole redo past the end)
    if tool in ("raise", "lower"):
        b, d = ("k", "l") if tool == "raise" else ("p", "b")
        clicks = r.randint(1, 6) if r.random() < 0.5 else 0
        s = f"{height},{mode_step('raise')},{brush}," + (",".join([at(b, x, yb)] * clicks) if clicks else drag(d, seg))
        undo = ",".join(["^90@2"] * max(1, clicks))
    elif tool == "flatten":
        s = f"{height},{mode_step('flatten')},{brush},K18,{at('k', AREA[0] - 120, AREA[1] - 90)},U18@1,{drag('l', seg)}"
    elif tool == "repair":
        s = REPAIR_MAP
        undo = "^90@2?" + NOTHING_REPAIRED_ONCE   # nothing to repair: no step to take back
    elif tool in ("smooth", "rough", "ramp"):
        s = f"{height},{mode_step(tool)},{brush},{drag('l', seg)}"
    elif tool in ("water", "unwater"):
        s = f"{WATER_TOOL},{kind_step(r.choice(list(WATER_KINDS)))},{drag('l' if tool == 'water' else 'b', seg)}"
    else:
        s = f"k{TOOLS['paint']}:698@1,k{165 + 20 * r.randint(0, 23)}:659@1,{drag(r.choice('lb'), seg)}"
    if tool in ("flatten", "smooth", "rough", "ramp"):
        # a stroke that changes no cell (SMOOTH or FLATTEN over level ground, a RAMP of one cell) makes no step of the
        # history: its undo is skipped then, or it took an older step back (the rig's a-4096-relief seed 61 step 21: SMOOTH
        # over flat ground by the map's bottom edge, and Ctrl+Z undid the lava laid before - "edit: undo: water")
        undo = "^90@2?" + NO_HEIGHT_STEP
    c.spots.append((x, (ya + yb) // 2))
    # the eraser where there is no water makes no step (end_ground_stroke): taken back, an undo would take an older one
    if r.random() < 0.3 and tool != "unwater":
        return [c.checkpoint(), (f"edge {tool}, undone", s + "," + undo, None), c.checkpoint("undo")]
    return [(f"edge {tool}", s, None), c.checkpoint("edge")]


# Both REPAIR MAP clicks since the last result that put pixels right said "nothing to repair" (test_game.ps1 skips a step
# whose regex the log already matches): the last two results of the button in the log, nothing between them and its end.
_RESULT = r"repair map: (?:nothing to repair|the picture.s depth put)"
NOTHING_REPAIRED = (r"repair map: nothing to repair(?:(?!" + _RESULT + r").)*repair map: nothing to repair(?:(?!" + _RESULT +
                    r").)*\z")
# the last click of the button said "nothing to repair" (it made no step of the history)
NOTHING_REPAIRED_ONCE = r"repair map: nothing to repair(?:(?!" + _RESULT + r").)*\z"
DAMAGE_KINDS = ("blob", "streaks", "pixels", "square")
# the last Ground height stroke made no step of the history: no "ground: <mode> - N cells" (editor_edit.cpp, the stroke's
# commit) after it ended
NO_HEIGHT_STEP = r"edit: stroke: ground height ended(?:(?!edit: stroke: |edit: ground: [^\n]* - \d+ cells).)*\z"


def damage_undone(kind):
    """The last damage of the kind changed no pixel (edit_test_damage: no step of the history then): its undo is skipped."""
    return rf"edit test: damage {kind} [^\n]* - 0 px of the picture(?:(?!edit test: damage {kind} ).)*\z"


for _rx in (NOTHING_REPAIRED, NOTHING_REPAIRED_ONCE, NO_HEIGHT_STEP) + tuple(damage_undone(k) for k in DAMAGE_KINDS):
    assert not any(c in _rx for c in ",@'\"")   # a step's separators, the script file's quotes


@step("damage", 0)
def damage_step(r, c):
    """REPAIR MAP after damage put into the picture's depth on purpose (test_game.ps1 O<kind>, editor_ground.h
    ground_test_damage): a blob of the old wall bug, streaks under the last row, single pixels, a whole 128 px square -
    on whatever ground and liquids the seed has made. After the button Check the track finds nothing off (depth_check;
    --relief: strict too), a second click puts nothing right (repair_check, from the log), and one undo gives the damaged
    picture back exactly. Then the damage is undone as well (one step of the history each), which gives the map before it
    back exactly: until 2026-12-16 the seed went on with the damage in it, and every check after counted it (--relief seeds
    41, 42, 44: up to 18,000 px)."""
    x, y = point(r)
    bx, by = point(r)
    damage = [f"Oblob:{x}:{y}:{r.randint(10, 25)}:{r.choice([-1, 1]) * r.randint(15, 40)}@1",
              f"Ostreaks:{r.randint(60, 480)}:{r.randint(540, 960)}:{r.randint(3, 8)}:{r.randint(8, 30)}@1",
              f"Opixels:200:{r.randint(1, 9999)}:{r.randint(5, 50)}@1",
              f"Osquare:{bx}:{by}:12@1"]
    return [c.checkpoint("predamage"), ("damage", ",".join(damage), None), c.checkpoint("damaged"),
            ("repair map", REPAIR_MAP, None), c.checkpoint("repaired"),
            ("repair map again", REPAIR_MAP, None), c.checkpoint("repaired-again"),
            ("undo the repair", "^90@2?" + NOTHING_REPAIRED, None), c.checkpoint("unrepaired"),
            ("undo the damage", ",".join("^90@2?" + damage_undone(k) for k in reversed(DAMAGE_KINDS)), None),
            c.checkpoint("undamaged")] + ([] if (MAP_W, MAP_H) == (1024, 768) else [
            # on a bigger map the repair's step is most of the picture (the single pixels lie all over it): 2 of them
            # took 145 MB of the history's 256 on 4096 x 3072, its oldest steps went - the damage's among them - and the
            # undo left the damage in, which every check after counted (a-4096-relief seed 61 steps 48-60, 2,010 px).
            # The history's trim is checked from the log (history_trims); the damage left is put right here (on a map
            # the undo gave back whole there is nothing to repair, and no step is made)
            ("repair what the history no longer held", REPAIR_MAP, None), c.checkpoint()])


# ---- the waters as things of the map (--waters) ----
#
# The Water tool's RECTANGLE (a new water, one grown, one cut, LEVEL from NEW, THE WHOLE MAP) and a water selected - by a
# click on it in the Select tool or by its icon in the Water tool's WATERS row - moved by a drag and by Shift+arrows, its
# level by PgUp / PgDn / Home, its panel's KIND, FOG, FOG LOOK, LEVEL, DUPLICATE, SPLIT and DELETE, Ctrl+C Ctrl+V, Ctrl+D,
# Del; save and load. Each step is followed by W<tag> (test_game.ps1: the waters' model dumped, its invariants and the
# kept model against a fresh read, in LocoFix.log), then undone and redone, an export after each (water_dump_check,
# water_undo_check). The planner keeps the waters it laid (Context.waters: kind, the rectangle on the picture, the level
# when it knows it) and gives their places to the other steps' drags (Context.spots), so brush, eraser, paint and height
# go over and beside them. Off unless --waters: the default plans are as before.
WATERS = False
WATER_STEP_WEIGHTS = {"wrect": 6, "wgrow": 3, "wcut": 3, "wwhole": 1, "wmove": 4, "wnudge": 2, "wlevel": 3, "wpanel": 7,
                      "wcopy": 3, "wdel": 2, "wsaveload": 2}
SELECT_TOOL = "k328:740@1"   # the bar's Select tool (its second row)


def water_tag(c):
    c.wn += 1
    return f"w{c.seed}x{c.wn}"


def water_steps(c, label, steps, what):
    """A step of the waters with W after it, undone and redone (W after each), an export after each of the three."""
    tg = water_tag(c)
    meta = lambda suffix: json.dumps({"w": tg + suffix, "what": what})
    return [c.checkpoint(), (label, f"{steps},W{tg}@0.5", None), c.checkpoint("water " + meta("")),
            (f"{label}: undo", f"^90@2,W{tg}u@0.5", None), c.checkpoint("wundo " + meta("u")),
            (f"{label}: redo", f"^89@2,W{tg}r@0.5", None), c.checkpoint("wredo " + meta("r"))]


def rect_on(r):
    x0, y0 = point(r)
    x1 = min(AREA[2] + 40, x0 + r.randint(150, 330))
    y1 = min(AREA[3] + 40, y0 + r.randint(110, 240))
    return [x0, y0, x1, y1]


def middle(w):
    x0, y0, x1, y1 = w["box"]
    return (x0 + x1) // 2, (y0 + y1) // 2


def water_select(r, c, w, how=None):
    """The rig's steps that select the planner's water w: a click on its middle in the Select tool, or its icon in the Water
    tool's WATERS row by its level (tried for each level the planner thinks a water of it may have: a try after one that
    selected is skipped by test_game's ?regex - "selected" logged since the W just before - and the view put back)."""
    how = how or ("list" if w.get("level") is not None and r.random() < 0.35 else "click")
    if how == "click":
        mx, my = middle(w)
        return f"{SELECT_TOOL},{at('k', mx, my)}"
    pre = water_tag(c) + "p"
    done = f"water check {pre}: (?:(?!water check ).)*edit: selected "
    levels = [w["level"]] + [o["level"] for o in reversed(c.waters) if o.get("level") is not None and o["level"] != w["level"]]
    tries = list(dict.fromkeys(levels))[:4]
    return f"W{pre}@0.3,k{TOOLS['water']}:698@1," + ",".join(f"TWATERS:>{lv}@1?{done}" for lv in tries) + f",{home_step()}"


def a_water(r, c):
    return r.choice(c.waters[-5:]) if c.waters else None


@step("wrect", 0)
def wrect_step(r, c):
    kind = r.choice(list(WATER_KINDS))
    box = rect_on(r)
    level, lv, back = c.level + 2, "", ""
    if r.random() < 0.3:   # LEVEL - + from NEW, then Home: NEW again
        lv = ",".join([f"TLEVEL:>{r.choice('+-')}@0.5"] * r.randint(1, 4)) + ","
        level, back = None, ",36@0.5"
    s = f"{sheet_tool(kind)},{lv}{drag('l', '%d:%d-%d:%d' % tuple(box))}{back}"
    c.waters.append({"kind": kind, "box": box, "level": level})
    c.spots.append(middle(c.waters[-1]))
    return water_steps(c, f"rectangle {kind}", s, "rectangle new")


@step("wgrow", 0)
def wgrow_step(r, c):
    w = a_water(r, c)
    if not w:
        return wrect_step(r, c)
    mx, my = middle(w)
    x0, y0, x1, y1 = w["box"]
    tx = max(AREA[0] - 40, min(AREA[2] + 40, mx + r.choice([-1, 1]) * ((x1 - x0) // 2 + r.randint(60, 180))))
    ty = max(AREA[1] - 40, min(AREA[3] + 40, my + r.choice([-1, 1]) * ((y1 - y0) // 2 + r.randint(40, 140))))
    w["box"] = [min(x0, tx), min(y0, ty), max(x1, tx), max(y1, ty)]
    return water_steps(c, f"rectangle grows {w['kind']}", f"{sheet_tool(w['kind'])},{drag('l', f'{mx}:{my}-{tx}:{ty}')}", "rectangle grown")


@step("wcut", 0)
def wcut_step(r, c):
    w = a_water(r, c)
    if not w:
        return wrect_step(r, c)
    x0, y0, x1, y1 = w["box"]
    a = (r.randint(x0 - 40, x1), r.randint(y0 - 40, y1))
    b = (a[0] + r.randint(100, 260), a[1] + r.randint(80, 200))
    seg = f"{a[0]}:{a[1]}-{min(AREA[2] + 60, b[0])}:{min(AREA[3] + 60, b[1])}"
    s = f"{sheet_tool(w['kind'])}," + (f"K16,{drag('l', seg)},U16@1" if r.random() < 0.5 else drag('b', seg))
    return water_steps(c, f"rectangle cut {w['kind']}", s, "rectangle cut")


@step("wwhole", 0)
def wwhole_step(r, c):
    kind = r.choice(list(WATER_KINDS))
    c.waters.append({"kind": kind, "box": [AREA[0], AREA[1], AREA[2], AREA[3]], "level": None})
    return water_steps(c, f"the whole map {kind}", f"{sheet_tool(kind)},TTHE WHOLE MAP@4", "the whole map")


@step("wmove", 0)
def wmove_step(r, c):
    w = a_water(r, c)
    if not w:
        return wrect_step(r, c)
    mx, my = middle(w)
    dx, dy = r.randint(-180, 180), r.randint(-120, 120)
    tx = max(AREA[0] - 40, min(AREA[2] + 40, mx + dx))
    ty = max(AREA[1] - 40, min(AREA[3] + 40, my + dy))
    w["box"] = [w["box"][0] + tx - mx, w["box"][1] + ty - my, w["box"][2] + tx - mx, w["box"][3] + ty - my]
    c.spots.append((tx, ty))
    s = f"{SELECT_TOOL},{at('k', mx, my)},{drag('l', f'{mx}:{my}-{tx}:{ty}')}"
    return water_steps(c, "water moved", s, "moved by a drag")


@step("wnudge", 0)
def wnudge_step(r, c):
    w = a_water(r, c)
    if not w:
        return wrect_step(r, c)
    return water_steps(c, "water nudged", f"{water_select(r, c, w)},+{r.choice([37, 38, 39, 40])}@0.5", "Shift+arrow")


@step("wlevel", 0)
def wlevel_step(r, c):
    w = a_water(r, c)
    if not w:
        return wrect_step(r, c)
    key = r.choice(["33", "34", "36", "+33", "+34"])
    sel = water_select(r, c, w)
    if w.get("level") is not None:
        w["level"] = None if key == "36" else w["level"] + {"33": 1, "34": -1, "+33": 4, "+34": -4}[key]
    return water_steps(c, f"water level {key}", f"{sel},{key}@0.8", "level key")


@step("wpanel", 0)
def wpanel_step(r, c):
    w = a_water(r, c)
    if not w:
        return wrect_step(r, c)
    mx, my = middle(w)
    choice = r.choice(["kind", "kind", "fog", "fog", "look", "level", "duplicate", "split", "delete"])
    if choice == "kind":
        k = r.choice([k for k in WATER_KINDS if k != w["kind"]])
        do, w["kind"] = f"TKIND:>{WATER_KINDS[k]}@1", k
    elif choice == "fog":
        f = r.choice(["UNDER WATER", "MIST", "DUST", "HAZE", "GLOW", "NONE"])
        do, w["fog"] = f"TFOG:>{f}@1", f != "NONE"
    elif choice == "look" and w.get("fog"):
        do = f"TFOG LOOK:>{r.choice(['DARKENS', 'LIGHTENS'])}@1"
    elif choice == "look":   # no fog yet: one first, the look its own step after
        do, w["fog"] = "TFOG:>MIST@1", True
        choice = "fog"
    elif choice == "level":
        do = f"TLEVEL:>{r.choice(['RAISE', 'LOWER'])}@1"
        w["level"] = None
    elif choice == "duplicate":
        do = "TCOPY:>DUPLICATE (CTRL+D)@1"
    elif choice == "split":
        do = "TPARTS:>SPLIT@1"
    else:
        do = "TDELETE (DEL):>DELETE@1"
        c.waters.remove(w)
    # the panel's DELETE closes the panel with its water: an Esc after it opened the Editor menu over the map, and the steps
    # after it went to the menu (until 2026-12-17: wat2-5to6, seed 5 step 59's undo and redo, all of seed 6)
    close = "" if choice == "delete" else ",27@0.5"
    return water_steps(c, f"water panel {choice}", f"{SELECT_TOOL},{at('p', mx, my)},{do}{close}", f"panel {choice}")


@step("wcopy", 0)
def wcopy_step(r, c):
    w = a_water(r, c)
    if not w:
        return wrect_step(r, c)
    mx, my = middle(w)
    if r.random() < 0.4:
        return water_steps(c, "water Ctrl+D", f"{water_select(r, c, w, 'click')},^68@1", "Ctrl+D")
    tx, ty = point(r)
    v = view_for([(mx, my), (tx, ty)])
    if v is None:
        return water_steps(c, "water Ctrl+D", f"{water_select(r, c, w, 'click')},^68@1", "Ctrl+D")
    (a, b), (e, f) = to_window(mx, my, v), to_window(tx, ty, v)
    x0, y0, x1, y1 = w["box"]
    c.waters.append({"kind": w["kind"], "box": [x0 + tx - mx, y0 + ty - my, x1 + tx - mx, y1 + ty - my], "level": w.get("level")})
    s = (f"{SELECT_TOOL},V{v[0]}:{v[1]}@2,k{a:.0f}:{b:.0f}@1,^67@0.5,m{e:.0f}:{f:.0f}@0.5,^86@1,{home_step()}")
    return water_steps(c, "water Ctrl+C Ctrl+V", s, "Ctrl+C Ctrl+V")


@step("wdel", 0)
def wdel_step(r, c):
    w = a_water(r, c)
    if not w:
        return wrect_step(r, c)
    c.waters.remove(w)
    return water_steps(c, "water Del", f"{water_select(r, c, w)},46@1", "Del")


@step("wsaveload", 0)
def wsaveload_step(r, c):
    # saved and loaded between W dumps: the marked waters' ids, levels, kinds and fogs kept (water_saveload_check); a load
    # starts the history again ("base")
    tg = water_tag(c)
    return [("water save and load", f"W{tg}s@0.5,{c.save},L{c.map}@8,{home_step()},W{tg}l@0.5", None),
            c.checkpoint("base " + json.dumps({"w": tg}))]


@step("lakeback", 0)
def lake_back_step(r, c):
    """Ground shaped first (raised, lowered, ROUGH), then a liquid laid along a line over it and taken away along the same
    line with the Water tool's right button: the GRID, the rows past it, the depth and the colours as before the liquid
    (reverse_check, kind "eraser": exact) - in the middle, at the four edges and in the corners. Until 2026-12-16 the eraser
    gave back the picture as read there, and over shaped ground the lake's bed stayed (the test rig: 4695 px up to 51 levels
    under their ground; in a model of the eraser 16,528 px in the middle of the map too)."""
    place = r.choice(["middle", "top", "bottom", "left", "right", "top-left", "top-right", "bottom-left", "bottom-right"])
    y_last = MAP_H - 4 - c.level   # the last row's ground on the screen at view 0, 0
    x = 40 if "left" in place else MAP_W - 40 if "right" in place else r.randint(AREA[0] + 140, AREA[2] - 160)
    y = 36 if "top" in place else y_last - 8 if "bottom" in place else r.randint(AREA[1] + 120, AREA[3] - 70)
    height = f"k{TOOLS['height']}:698@1"
    shape = [height, f"{mode_step('raise')}", height_brush(4, False)]
    for _ in range(r.randint(2, 4)):
        shape.append(at(r.choice("kp"), x + r.randint(-60, 60), y + r.randint(-30, 30)))
    shape += [f"{mode_step('rough')}", drag("l", f"{max(8, x - 90)}:{y}-{min(MAP_W - 8, x + 90)}:{y}")]
    kind = r.choice(list(WATER_KINDS))
    seg = f"{max(8, x - 80)}:{max(16, y - 10)}-{min(MAP_W - 8, x + 80)}:{y + 10}"
    w = WATER_TOOL
    # half the time the map saved and loaded between: the eraser then has the ground from <map>.lakes (until 2026-12-16 a
    # pixel Ground height had shaped in the lake's squares came back as the session that saved had read it - 4,031 px up to
    # 15.7 levels over their ground in the test rig -, and on slopes the lake's bed stayed). The load starts the history
    # anew: the whole undo's start is the map as loaded ("base")
    reload = r.random() < 0.5
    between = [("saved and loaded", f"{c.save},L{c.map}@8,{home_step()}", None), c.checkpoint("base")] if reload else []
    what = f"{kind} on shaped ground ({place}{', saved and loaded' if reload else ''})"
    return [(f"shaped ({place})", ",".join(shape), None), c.checkpoint("rev-base"),
            (f"{kind} laid ({place})", f"{w},{kind_step(kind)},{drag('l', seg)}", None)] + between + [
            ("taken away along it", f"{w},{kind_step(kind)},{drag('b', seg)}", None),
            c.checkpoint("reverse " + json.dumps({"kind": "eraser", "what": what}))]


def plan(seed, steps, weights=None):
    """The seed's actions: a list of (label, the rig's steps, tag)."""
    r = random.Random(seed)
    c = Context(seed)
    w = {n: (weights or {}).get(n, v[0]) for n, v in STEPS.items()}
    if RELIEF:
        for name, weight in (("pitfill", RELIEF_PIT), ("edgetools", RELIEF_EDGE), ("lakeback", RELIEF_LAKE), ("damage", RELIEF_DAMAGE)):
            if name not in (weights or {}):
                w[name] = weight
        c.level = r.choice([70, 200])
    if WATERS:
        for name, weight in WATER_STEP_WEIGHTS.items():
            if name not in (weights or {}):
                w[name] = weight
    names = [n for n in STEPS if w[n] > 0]
    global AREA
    ground = f"{TERRAIN - 1}" if TERRAIN else f"20:{MAP_W}:{MAP_H}:{c.level}"   # a mission's terrain, or the meadow
    out = [("new", f"Nfz{seed}:{ground}@{10 if TERRAIN else 6},{home_step()},{BRUSH_RESET},{c.save}", "point")]
    where = random.Random(seed * 104729 + MAP_W * 7 + MAP_H)   # its own numbers: the default size plans as before
    base = (min(AREA0[0], MAP_W // 5), min(AREA0[1], MAP_H // 5), min(AREA0[2], MAP_W - MAP_W // 5), min(AREA0[3], MAP_H - MAP_H // 4))
    if (MAP_W, MAP_H) != (1024, 768):
        # the probe: one raise at a point of the map, which must change the GRID's cell there (probe_check) - the camera
        # where the plan takes it (a map smaller than the window: window(); a failed probe stops the run, run())
        px, py = (base[0] + base[2]) // 2, (base[1] + base[3]) // 2
        out += [c.checkpoint(), ("probe", f"k{TOOLS['height']}:698@1,{mode_step('raise')},{at('k', px, py)}", None),
                c.checkpoint("probe " + json.dumps({"x": px, "y": py, "level": c.level})), ("probe undone", "^90@2", None),
                c.checkpoint()]   # (not "undo": the probe's own export is between - undo_check compares with the one before)
    for _ in range(steps):
        if (MAP_W, MAP_H) != (1024, 768):
            ox, oy = where_of(where)
            AREA = (base[0] + ox, base[1] + oy, base[2] + ox, base[3] + oy)
        added = STEPS[r.choices(names, [w[n] for n in names])[0]][1](r, c)
        out += added
        if added[-1][0] != "checkpoint" and r.random() < 0.25:
            out.append(c.checkpoint())
    if out[-1][0] == "checkpoint" and (out[-1][2] in ("undo", "undamaged") or out[-2][0] == "repair what the history no longer held"):
        # the last step was taken back: what it undid is still there to redo, and the whole redo below would do it too
        # (seed 43 --relief: "the map differs from the end by 4014 colour px") - one more step clears the list
        out += STEPS["paint"][1](r, c)
    AREA = AREA0
    out.append(c.checkpoint("end"))
    # the whole way back and forth (more presses than the history holds: 500)
    out += [("undo all", "K17,r90:600,U17@8", None), c.checkpoint("whole-undo"),
            ("redo all", "K17,r89:600,U17@8", None), c.checkpoint("whole-redo")]
    if RELIEF:   # Map size, grown and cropped both ways: the picture against a full redraw at each (relief_check, band_check)
        for w_, h_ in map_sizes():
            out += [(f"map size {w_}x{h_}", f"Z{w_}:{h_}@8,{home_step()}", None), c.checkpoint("base")]
    return out


def where_of(r):
    """A step's working area on a map bigger than the default: its offset from the top left - the middle (a third of the
    steps, anywhere), along one of the four edges (a third) or in one of the four corners (a third)."""
    sx, sy = max(0, MAP_W - 1024), max(0, MAP_H - 768)
    k = r.random()
    if k < 1 / 3:
        return r.randint(0, sx), r.randint(0, sy)
    if k < 2 / 3:
        side = r.choice("tblr")
        return ((r.randint(0, sx), 0) if side == "t" else (r.randint(0, sx), sy) if side == "b" else
                (0, r.randint(0, sy)) if side == "l" else (sx, r.randint(0, sy)))
    return r.choice([(0, 0), (sx, 0), (0, sy), (sx, sy)])


def map_sizes():
    """Map size's steps (--relief): grown and cropped both ways, around the map's own size within the editor's bounds
    (512 - 4096 a side, the area up to 4096 x 3072)."""
    if (MAP_W, MAP_H) == (1024, 768):
        return MAP_SIZES
    out = []
    for w_, h_ in ((MAP_W, MAP_H + 256), (MAP_W + 256, MAP_H + 256), (MAP_W, MAP_H), (MAP_W, MAP_H - 256), (MAP_W - 256, MAP_H - 256)):
        if 512 <= w_ <= 4096 and 512 <= h_ <= 4096 and w_ * h_ <= 4096 * 3072 and (w_, h_) not in out:
            out.append((w_, h_))
    return out


def plan_clean(seed, scribbles):
    """The scenario of an author who scribbles on a clean map and then cleans it all with the tools, no Ctrl+Z: phase 1
    lays liquids, sheets, hills and hollows and textures, one over another; phase 2 takes each away again, the newest
    first, a way picked at random for it. The checkpoint "cleaned" is compared with the clean map (clean_check); the
    first export is the clean map, "scribbled" the map before the cleaning."""
    r = random.Random(seed * 7919 + 17)
    c = Context(seed)
    out = [("new", f"Nfz{seed}:20:1024:768:70@6,V0:0@2,{BRUSH_RESET},{c.save}", "clean")]
    done = []
    for _ in range(scribbles):
        what = r.choices(["water", "sheet", "height", "paint"], [3, 1, 3, 3])[0]
        if what == "water":
            kind, seg = r.choice(list(WATER_KINDS)), line(r, 240)
            out.append((f"water {kind}", f"{WATER_TOOL},{kind_step(kind)},{drag('l', seg)}", None))
            done.append(("water " + kind, seg))
        elif what == "sheet":
            kind = r.choice(list(SHEET_KINDS))
            xa, ya = point(r)
            xb, yb = min(AREA[2], xa + r.randint(60, 240)), min(AREA[3], ya + r.randint(60, 160))
            out.append((f"sheet {kind}", f"{sheet_tool(kind)},{drag('l', f'{xa}:{ya}-{xb}:{yb}')}", None))
            done.append(("sheet " + kind, f"{xa}:{ya}-{xb}:{yb}"))
        elif what == "height":
            x, y = point(r)
            up = r.random() < 0.5
            out.append((f"{'hill' if up else 'hollow'}", f"k{TOOLS['height']}:698@1,{mode_step('raise')}," +
                        ",".join([f"{'k' if up else 'p'}{x}:{y}@1"] * r.randint(1, 3)), None))
            done.append(("hill" if up else "hollow", f"{x}:{y}-{x}:{y}"))
        else:
            sx, meta = paint_stroke(r, c, "l")
            out += [c.checkpoint(), ("paint", sx, None), c.checkpoint("paint " + json.dumps(meta))]
            done.append((f"texture {meta['texture']}", meta["path"]))
    out.append(c.checkpoint("scribbled"))
    ways = []
    w_tool = f"{WATER_TOOL}"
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
            s = f"{sheet_tool(kind)},K16,{drag('l', f'{x0 - 8:.0f}:{y0 - 8:.0f}-{x1 + 8:.0f}:{y1 + 8:.0f}')},U16@1"
        elif what in ("hill", "hollow"):
            way = r.choice(["FLATTEN at the ground's level", "FLATTEN, then REPAIR"])
            rows = sorted({min(BAR_TOP, max(20, y0 + dy)) for dy in range(-90, 91, 30)})   # drags above the bar
            s = (f"k{TOOLS['height']}:698@1,{mode_step('flatten')},K18,{at('k', AREA[0] - 120, AREA[1] - 90)},U18@1," +
                 ",".join(drag('l', f"{x0 - 110:.0f}:{y:.0f}-{x0 + 110:.0f}:{y:.0f}") for y in rows))
            if way.endswith("REPAIR"):
                s += "," + REPAIR_MAP
        else:
            way = r.choice(["right button along it", "another texture, then the right button"])
            s = f"k{TOOLS['paint']}:698@1,{brush('soft')}"   # a SOFT edge: the right button takes all the same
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
    """A click (k left, p right) at a point of the picture: as drag() places it."""
    v = view_for([(x, y)])
    if v is None:
        raise PlanError(f"no view shows the point {x}:{y}")
    if v == (0, 0) and plain():
        return f"{button}{x:.0f}:{y:.0f}@{wait}"
    a, b = to_window(x, y, v)
    vx, vy = v
    return f"V{vx}:{vy}@2,{button}{a:.0f}:{b:.0f}@{wait}" + ("" if v == home() else f",{home_step()}")


def height_brush(size, hard=True):
    """The height brush at a known size and edge, whatever it was (the smallest first), at full strength."""
    return ",".join([brush("size-")] * 13 + [brush("size+")] * size + [brush("strength+")] * 5 + [brush('hard' if hard else 'soft')])


def flatten_over(box, level_point=(40, 40), repair=False):
    """FLATTEN (at the level Alt+click takes at `level_point`, untouched ground of the new map's level) in rows over a
    box of the picture, a little more below it (lowered ground is drawn lower on the screen); REPAIR over it after."""
    x0, y0, x1, y1 = box
    # the brush 48 px round; on the map's frame (1024 x 768): a drag past it is refused, and one past the reach of the view
    # was a drag over the tool's rows until 2026-12-16 (the field C's cleaning, 152 of 200 dense seeds)
    rows = sorted({min(760, y) for y in range(int(max(16, y0 - 60)), int(y1 + 120), 40)})
    xs = (max(16, x0 - 60), min(1016, x1 + 60))
    strokes = ",".join(drag("l", f"{xs[0]:.0f}:{y:.0f}-{xs[1]:.0f}:{y:.0f}") for y in rows)
    s = (f"k{TOOLS['height']}:698@1,{mode_step('flatten')},{height_brush(HEIGHT_SIZE_STEPS)},"
         f"K18,k{level_point[0]}:{level_point[1]}@1,U18@1,{strokes}")
    if repair:
        s += "," + REPAIR_MAP
    return s


def plan_dense(seed, steps):
    """The dense scenario's actions (see above); DENSE_GROUPS[seed] says each action's step, field and tool."""
    r = random.Random(seed * 104729 + 3)
    c = Context(seed)
    out, groups = [], []

    def add(group, field, tool, actions):
        out.extend(actions)
        groups.extend([(group, field, tool)] * len(actions))

    hill = (f"k{TOOLS['height']}:698@1,{mode_step('raise')},{height_brush(10, hard=False)},"
            + ",".join([at("k", *HILL_B)] * 6))
    add(0, "", "new", [("new", f"Nfz{seed}:20:1024:768:70@6,V0:0@2,{BRUSH_RESET},{c.save}", "base"),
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
            hb = f"k{TOOLS['height']}:698@1,{mode_step('raise' if mode == 'lower' else mode)},{height_brush(size, r.random() < 0.5)}"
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
            height_brush(r.randint(1, HEIGHT_SIZE_STEPS))   # (drawn as before)
            s = REPAIR_MAP
            tool, clean = "repair", (None if field == "B" else flatten_over(box))
        elif what == "paint":
            texture = r.randint(0, 23)
            s = [f"k{TOOLS['paint']}:698@1", f"k{165 + 20 * texture}:659@1"]
            for _ in range(r.randint(0, 3)):
                b = r.choice(["size-", "size+", "strength-", "strength+"])
                s.append(brush(b))
                c.press(b)
            hard = r.random() < 0.5
            button = "l" if r.random() < 0.8 else "b"
            s += [brush('hard' if hard else 'soft'), drag(button, seg)]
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
            w = f"{WATER_TOOL}"
            s = f"{w},{kind_step(ka)},{drag('l', seg)}"
            if what == "rekind":
                s += f",{kind_step(kb)},{drag('l', seg)}"
            elif what == "two liquids":   # another kind across it
                cross = (f"{cl(px - n / 2 * math.sin(a), 16, 1040):.0f}:{cl(py + n / 2 * math.cos(a), 16, 784):.0f}-"
                         f"{cl(px + n / 2 * math.sin(a), 16, 1040):.0f}:{cl(py - n / 2 * math.cos(a), 16, 784):.0f}")
                s += f",{kind_step(kb)},{drag('l', cross)}"
                seg = f"{seg};{cross}"
            tool = "water" if what == "water" else what
            parts = seg.split(";")
            back = clean = f"{w},107,107,107,107," + ",".join(drag("b", p) for p in parts) + ",109,109,109,109"
        elif what == "eraser":
            s = f"{WATER_TOOL},{drag('b', seg)}"
            tool, clean = "eraser", None
        else:   # a sheet
            kind = r.choice(list(SHEET_KINDS))
            xa, ya = min(px, x1 - 60), min(py, y1 - 60)
            xb, yb = min(x1, xa + r.randint(60, 200)), min(y1, ya + r.randint(60, 160))
            s = f"{sheet_tool(kind)},{drag('l', f'{xa}:{ya}-{xb}:{yb}')}"
            back = clean = (f"{sheet_tool(kind)},K16,"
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
                presses.append(brush(b))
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
    """One rig job of the steps. The call goes through a small script file on this computer (the steps in it as a
    here-string), not the command line: a run of several seeds under --relief made a line longer than Windows takes
    (WinError 206). Inside the box the steps reach the game through the job's file and PowerShell alone (rig.ps1
    -ScriptArgs, runjob.ps1, editor_steps.ps1, test_game.ps1), so no command line there holds them."""
    out = os.path.join(REPO, "build", "rig", name)
    if "\n" in steps or "'@" in steps:
        raise ValueError("a step holds a line break or '@")
    script = ("$ErrorActionPreference = 'Continue'\n"
              f"$steps = @'\n{steps}\n'@\n"
              f"& '{RIG}' -Job script -Shared -Script '{GUEST}' -Game '{os.path.abspath(game)}' -Out '{out}' -Timeout {timeout} "
              f"-ScriptArgs @{{ Steps = $steps; Map = 'maps\\rigtest\\rigtest.map'; Out = '{maps}'; Language = 'en'; Resolution = '1024x768' }}\n")
    fd, path = tempfile.mkstemp(prefix="ground_fuzz_", suffix=".ps1")
    try:
        with os.fdopen(fd, "w", encoding="utf-8-sig") as f:
            f.write(script)
        subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", path], check=False)
    finally:
        os.remove(path)
    return out


# ---- reading an export ----

GAME = None   # the game folder the run played in (plan.json "game", check --game): a mission's terrain picture is read there


class ExportError(Exception):
    pass


def own_picture(zip_path):
    """Whether an export packs a picture of its own (a .vid): not a map on a mission's terrain no tool has painted."""
    with zipfile.ZipFile(zip_path) as z:
        return any(n.lower().endswith(".vid") for n in z.namelist())


def tool(args, what):
    r = subprocess.run([sys.executable, MAP_TOOL] + args, capture_output=True, text=True, errors="replace")
    if r.returncode:
        last = (r.stderr or r.stdout).strip().splitlines()
        raise ExportError(f"{what}: map_tool.py {args[0]} failed ({last[-1] if last else 'exit ' + str(r.returncode)})")


def picture_file(d):
    """The picture an unpacked export's map shows: the export's own .vid, or - a map on a mission's terrain whose picture no
    tool has made its own yet - the file its ground names (vids.tsv imageFile, maps\\lNN\\lNN.vid), which a test-mode
    Export does not pack: read from the game the run played in (GAME). Until 2026-12-17 the check took the export's .vid
    alone and crashed at the first export of --terrain (the rig's a-l05: map_tool.py unpack of a missing fz69.vid)."""
    own = glob.glob(os.path.join(d + "_raw", "**", "*.vid"), recursive=True)
    if own:
        return own[0]
    names = []
    with open(d + "_map/vids.tsv", encoding="utf-8", errors="replace") as f:
        head = f.readline().rstrip("\n").split("\t")
        col = head.index("imageFile") if "imageFile" in head else -1
        for l in f:
            v = l.rstrip("\n").split("\t")
            if 0 <= col < len(v) and v[col].lower().endswith(".vid"):
                names.append(v[col])
    if not names:
        raise ExportError("the export has no picture and its map names none")
    if not GAME:
        raise ExportError(f"the export has no picture: its map shows the game's {names[0]} - check with --game <the run's game>")
    path = os.path.join(GAME, names[0])
    if not os.path.exists(path):
        raise ExportError(f"the export has no picture and {path} is not there")
    return path


def unpack(zip_path, work):
    """An export unpacked (its map and its picture), once per work folder. ExportError when it cannot be read."""
    d = os.path.join(work, os.path.splitext(os.path.basename(zip_path))[0])
    if not os.path.isdir(d + "_vid"):
        raw = d + "_raw"
        try:
            with zipfile.ZipFile(zip_path) as z:
                z.extractall(raw)
        except (zipfile.BadZipFile, OSError) as e:
            raise ExportError(f"the export cannot be opened ({e})")
        m = glob.glob(os.path.join(raw, "**", "*.map"), recursive=True)
        if not m:
            raise ExportError("the export holds no .map")
        if not os.path.isdir(d + "_map"):
            tool(["unpack", m[0], d + "_map"], "its map")
        pic = picture_file(d)
        shared = os.path.join(work, "game_" + hashlib.md5(os.path.abspath(pic).lower().encode()).hexdigest()[:10] + "_vid")
        if pic.startswith(raw):
            tool(["unpack", pic, d + "_vid"], "its picture")
        else:   # the game's picture: unpacked once for the run, copied for this export
            if not os.path.isdir(shared):
                tool(["unpack", pic, shared], "the game's picture")
            shutil.copytree(shared, d + "_vid")
    return d


def same_state(za, zb, work):
    """Whether two exports hold the same map: the picture's file byte for byte, the map's GRID and settings, and its objects
    as a set (an undo puts an object taken away back at the list's end: the same objects in another order)."""
    da, db = unpack(za, work), unpack(zb, work)
    vid = lambda d: hashlib.md5(open(picture_file(d), "rb").read()).hexdigest()   # the export's own, or the game's it shows
    if vid(da) != vid(db):
        return False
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
    return grid, objs, hp.size, array.array("H", hp.getdata()), colour


def band_file(d):
    """The bytes of the export's <map>.band (the rows past the GRID's last), None when it has none."""
    found = glob.glob(os.path.join(d + "_raw", "**", "*.band"), recursive=True)
    return open(found[0], "rb").read() if found else None


def columns(colour, run=16):
    """Pixels in runs of `run` or more equal pixels down a column."""
    if np is not None:
        c = np.asarray(colour, dtype=np.int64)
        packed = (c[:, :, 0] << 16) | (c[:, :, 1] << 8) | c[:, :, 2]
        same, length, n = packed[1:] == packed[:-1], np.ones(c.shape[1], dtype=np.int64), 0
        for row in same:
            length = np.where(row, length + 1, 1)
            n += int((length == run).sum()) * run + int((length > run).sum())
        return n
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


def depth_by_export(folder, strict=False):
    """Check the track's depth counts (as depth_lines) by the export each was made for: the last count before the log's
    "packed into ...\\<name>.zip" since the export before it. An export with no count of its own gets none (the editor
    counts no depth on a mission's picture as it came - --terrain, before a tool made it the map's own); until
    2026-12-17 the counts went to the exports in order, so one missing put every later count on the export before
    (the rig's a-l05: steps 1 and 3 "no Check the track line", step 0 with step 3's)."""
    out, last = {}, None
    log = os.path.join(folder, "LocoFix.log")
    if not os.path.exists(log):
        return out
    for l in open(log, encoding="utf-8", errors="replace"):
        m = re.search(r"packed into .*\\(z\d+_\d+)\.zip", l)
        if m:
            out[m.group(1)] = last
            last = None
            continue
        one = depth_lines_of([l], strict)
        if one:
            last = one[0]
    return out


def depth_lines(folder, strict=False):
    log = os.path.join(folder, "LocoFix.log")
    if not os.path.exists(log):   # a run stopped by the rig's time limit leaves no log: the other checks still run
        return []
    return depth_lines_of(open(log, encoding="utf-8", errors="replace"), strict)


def depth_lines_of(lines, strict=False):
    """Check the track's counts of the depth in the run's log, in order: (over, under, the farthest and where, px off in
    squares that mostly disagree); `strict`: the test build's count with no square left out (editor_edit.cpp
    check_ground_depth, "check the track strict"), its last field the px left out in a liquid's tile squares."""
    out = []
    for l in lines:
        if strict:
            m = re.search(r"check the track strict: \d+ px seen, (\d+) over the ground, (\d+) under it, the farthest (-?[\d.]+) "
                          r"levels at (\d+,\d+); (\d+) px in a liquid's", l)
        else:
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
        # none on a mission's picture as it came (the export packs no picture of its own): the editor does not count it
        if TERRAIN and not own_picture(st.zip):
            return []
        return ["depth: no Check the track line in the log for this checkpoint"]
    if TERRAIN:   # a mission's own relief is in the game's counts from the start: terrain_check, pixel by pixel
        return []
    over, under, worst, squares = st.depth
    # the pixels the game's count leaves out in squares that mostly disagree: a lake's own (its shore is drawn a pixel at a
    # time, its bed a cell at a time); with no liquid on the map nothing is, a new map having no relief drawn into it
    if not tiles_of(st) and not any(n in SHEETS for n, x, y, z in st.objs) and squares:
        return [f"depth: {squares} px off in squares that mostly disagree, with no liquid on the map"]
    if over or under:
        return [f"depth: {over} px over the GRID's ground, {under} under it (the farthest {worst})"]
    # --relief: the count with no square left out (a fault filling whole squares - a lake's bed left under ground given
    # back - was all "in squares" above); a liquid's tile squares are still left out (its shore differs on purpose)
    strict = getattr(st, "strict", None)
    if RELIEF and strict and (strict[0] or strict[1]):
        return [f"depth (strict): {strict[0]} px over the GRID's ground, {strict[1]} under it (the farthest {strict[2]})"]
    return []


BORDER_OFF = 16   # px: the border rows' pixels off their ground a map may have before border_check fails


@check
def border_check(st):
    """The rows between the GRID's last row and the first row past it (the ground points within 4 px of the GRID's edge,
    from the last row's middle to the first band row's): every pixel's depth within 2 levels of the ground it shows - also
    under a liquid's tile buried under that ground (liquid_owned: the editor's LiquidOwner). The maintainer's map (2026-12-17) had a ridge of 4-8 levels there along
    700 px, over a dark-water sheet at 25 under ground at 79, which the game's count left as a liquid's shore and the
    series never looked at."""
    if np is None or depth_off(st) is None or TERRAIN:
        return []
    D, Y = st.depth_map, getattr(st, "depth_y", None)
    if Y is None:
        return []
    edge = len(st.grid) * 8.0
    on = ~np.isnan(D) & ~np.isnan(Y) & (np.abs(np.nan_to_num(Y) - edge) <= 4)
    off = on & (np.abs(np.nan_to_num(D)) > DEPTH_OFF)
    H = np.frombuffer(st.H, dtype=np.uint16).reshape(st.h, st.w).astype(np.float64)
    owned = off & liquid_owned(st)   # a liquid's own pixels: under a tile of its not buried
    off &= ~owned
    out = border_colour_faults(st, D, Y, H, edge, owned)
    n = int(off.sum())
    if n < BORDER_OFF:
        return out
    ys, xs = np.nonzero(off)
    a = np.abs(D[ys, xs])
    k = int(a.argmax())
    return [f"border: {n} px of the rows between the GRID's last row and the first row past it off their ground (the farthest "
            f"{D[ys[k], xs[k]]:+.1f} levels at the picture's {xs[k]},{ys[k]}; x {xs.min()}-{xs.max()})"] + out


def border_colour_faults(st, D, Y, H, edge, owned=None):
    """The border rows' colours (2026-12-17, the maintainer's map: a line of coarse pixels 70 px from the bottom that
    REPAIR MAP's depth and a stroke's redraw left in the colours): the worst border row's grain - where the GRID is flat
    there - and light against the rows 10-25 px above and below in the same columns, the colours divided by the light the
    GRID gives each pixel's point (a real slope is no line), smoothed over 32 columns. A line over 64 px or more fails when
    the export before had none there, or when this step changed the border rows' depth there (a repair or a stroke that
    went over them must leave no line)."""
    rows = np.asarray(ground_rows(st), dtype=np.float64)
    ratio, light, has = border_profile(np.array(st.colour, dtype=np.int64), Y, rows, edge)
    now = border_line(ratio, light)
    on = ~np.isnan(Y) & (np.abs(np.nan_to_num(Y, nan=-1e9) - edge) <= 4)
    if owned is not None:   # a liquid's own shore or bed on the border rows (as border_check judges it): no line of a fault
        now &= ~(np.convolve((owned & on).any(0).astype(float), np.ones(32), "same") > 0)
    kept = st.memo.get("border colours")
    st.memo["border colours"] = (st.zip, now, H, on)
    if not kept or kept[2].shape != H.shape:
        return []
    _, before, H0, _ = kept
    # a line where the export before had none fails; one that was there before (a stroke over a ridge no REPAIR MAP took
    # away leaves faint marks, which Paint clears) is listed as a note
    for a, b in border_runs(now & before):
        BORDER_NOTES.append((getattr(st, "seed", "?"), getattr(st, "step", "?"), f"a line in the border rows' colours as before, x {a}-{b}"))
    runs = border_runs(now & ~before)
    if not runs:
        return []
    worst = max(runs, key=lambda r: r[1] - r[0])
    return [f"border: a line in the colours of the rows between the GRID's last row and the first row past it along "
            f"{sum(b - a + 1 for a, b in runs)} px (x {worst[0]}-{worst[1]}; the grain up to {np.nanmax(ratio[worst[0]:worst[1] + 1]):.2f} "
            f"times the rows around's, the light {np.nanmax(np.abs(np.nan_to_num(light[worst[0]:worst[1] + 1]))):+.0f})"]


BORDER_SUN = (-0.2756, 0.5513, 0.7875)


def border_grid_at(rows, x, y):
    """Grid::at for arrays of map points (rows: the GRID and the rows past it, levels)."""
    gh, gw = rows.shape
    fx, fy = x / 8 - 0.5, y / 8 - 0.5
    x0, y0 = np.floor(fx).astype(np.int64), np.floor(fy).astype(np.int64)
    tx, ty = fx - x0, fy - y0
    c = lambda cx, cy: rows[np.clip(cy, 0, gh - 1), np.clip(cx, 0, gw - 1)]
    top = c(x0, y0) + (c(x0 + 1, y0) - c(x0, y0)) * tx
    bot = c(x0, y0 + 1) + (c(x0 + 1, y0 + 1) - c(x0, y0 + 1)) * tx
    return top + (bot - top) * ty


def border_grid_light(rows, x, y):
    dx = (border_grid_at(rows, x + 4, y) - border_grid_at(rows, x - 4, y)) / 8
    dy = (border_grid_at(rows, x, y + 4) - border_grid_at(rows, x, y - 4)) / 8
    n = np.sqrt(dx * dx + dy * dy + 1)
    return 0.5 + 0.5 * np.maximum(0, (-dx * BORDER_SUN[0] - dy * BORDER_SUN[1] + BORDER_SUN[2]) / n) / BORDER_SUN[2]


def border_profile(C, Y, rows, edge, smooth=32):
    """Per column: the worst border row's grain over the rows around's (10-25 px above and below), and its light less
    theirs - colours divided by the light the GRID gives each pixel's point, so a real slope is no line; smoothed over
    `smooth` columns along each border row."""
    h, w = Y.shape
    xs = np.arange(w) + 0.5
    Lexp = np.where(np.isnan(Y), np.nan, border_grid_light(rows, np.broadcast_to(xs, Y.shape), np.nan_to_num(Y)))
    lum = (C.astype(np.float64) @ np.array([0.3, 0.59, 0.11])) / Lexp
    grain = np.full((h, w), np.nan)
    grain[:, :-1] = np.abs(np.diff(C.astype(np.int64), axis=1)).sum(2) / Lexp[:, :-1]
    on = ~np.isnan(Y) & (np.abs(np.nan_to_num(Y, nan=-1e9) - edge) <= 4)
    has = on.any(0)
    ra = np.where(has, np.argmax(on, 0), 0)
    rb = np.where(has, h - 1 - np.argmax(on[::-1], 0), 0)
    k = np.ones(smooth) / smooth

    def sm(v):
        ok = ~np.isnan(v)
        num = np.convolve(np.where(ok, v, 0), k, "same")
        den = np.convolve(ok.astype(float), k, "same")
        return np.where(den > 0.5, num / np.maximum(den, 1e-9), np.nan)
    cols = np.arange(w)

    def at_rows(a, r):
        r = np.clip(r, 0, h - 1)
        return np.where(has, a[r, cols], np.nan)
    # the rows around: 10-25 above the band and below it
    ga = np.nanmean([at_rows(grain, ra - d) for d in range(10, 26)] + [at_rows(grain, rb + d) for d in range(10, 26)], 0)
    la = np.nanmean([at_rows(lum, ra - d) for d in range(10, 26)] + [at_rows(lum, rb + d) for d in range(10, 26)], 0)
    sga, sla = sm(ga), sm(la)
    ratio = np.full(w, np.nan)
    light = np.full(w, np.nan)
    for j in range(0, 9):
        r = ra + j
        ok = has & (r <= rb)
        gk, lk = sm(np.where(ok, at_rows(grain, r), np.nan)), sm(np.where(ok, at_rows(lum, r), np.nan))
        ratio = np.fmax(ratio, gk / sga)
        dl = lk - sla
        light = np.where(np.abs(np.nan_to_num(dl)) > np.abs(np.nan_to_num(light)), dl, light)
    # flat at the border (the GRID's light there within 3 % of a flat ground's): only there the grain says a line - on a
    # face the texture is drawn compressed or stretched by right
    flatb = np.array([np.nanmax(np.abs(np.nan_to_num(Lexp[ra[c]:rb[c] + 1, c], nan=1.0) - 1.0)) if has[c] else 1.0 for c in range(w)]) < 0.03
    ratio = np.where(flatb, ratio, np.nan)
    ratio[:smooth] = np.nan; ratio[-smooth:] = np.nan; light[:smooth] = np.nan; light[-smooth:] = np.nan
    return ratio, light, has


def border_runs(flag, min_len=64, gap=8):
    """The runs of flagged columns at least `min_len` long, runs `gap` columns apart or less joined."""
    xs = np.nonzero(flag)[0]
    out = []
    if not len(xs):
        return out
    a = b = int(xs[0])
    for x in xs[1:]:
        if x - b <= gap + 1:
            b = int(x)
            continue
        if b - a + 1 >= min_len:
            out.append((a, b))
        a = b = int(x)
    if b - a + 1 >= min_len:
        out.append((a, b))
    return out


def border_line(ratio, light, tg=1.25, tl=10.0):
    return (np.nan_to_num(ratio) > tg) | (np.abs(np.nan_to_num(light)) > tl)


def tiles_of(st):
    return [(n, x, y, z) for n, x, y, z in st.objs if n in TILES]


# The GRID's ground as the picture shows it, worked out here from the export (--relief): the editor's walk of a column
# (editor_ground.cpp ground_relief, each_seen) - front to back by the stretches between the cells' middles, each screen
# row the first ground point that reaches it - over the GRID and, after its last row, the editor's rows past it
# (editor_edit.cpp "the rows past the GRID's last"): from the export's <map>.band (ground_rows.h) when it is there and is
# the GRID's, else the ones its picture gives (band_from_picture). The fuzz's maps are new maps: the picture is the map's
# size, its top left corner at the map's 0, 0.
ROWS_PAST = 51   # ground_rows.h ROWS
DEPTH_OFF = 2.0   # levels (Check the track's DEPTH_AGREE)


def band_from_picture(grid, heights, pw, ph, left=0.0, top=0.0):
    """The rows past the GRID's last a map without its own <map>.band gets (editor_ground.cpp ground_band_given): as its
    picture (`heights`, pw x ph, its top left corner at left, top; pw 0: none) shows them - each column's rows from the
    frame up give the points they show (y = the screen row + z), a cell's middle between two of them at most 16 px apart
    takes their level there -, a cell it shows nothing of the level of the nearest one shown above it in its column, the
    last GRID row's when none is."""
    gh, gw = len(grid), len(grid[0])
    rows = [[None] * gw for _ in range(ROWS_PAST)]
    edge = gh * 8.0
    for cx in range(gw):
        px = math.floor(cx * 8 + 4.0 - left)
        if not 0 <= px < pw:
            continue
        seen, last = [], 1e30
        for py in range(ph - 1, -1, -1):
            z = (heights[py * pw + px] - 1026) / 8.0
            y = py + top + z
            if y >= last:
                continue
            last = y
            seen.append((y, z))
            if y < edge - 8:
                break
        for k in range(ROWS_PAST):
            yk = (gh + k) * 8 + 4.0
            for i in range(len(seen) - 1):
                ya, yb = seen[i][0], seen[i + 1][0]
                if ya < yk or yb > yk:
                    continue
                if ya - yb <= 16:
                    z = seen[i][1] + (seen[i + 1][1] - seen[i][1]) * (ya - yk) / max(1e-3, ya - yb)
                    rows[k][cx] = max(0, min(400, int(math.floor(abs(z) + 0.5)) * (1 if z >= 0 else -1)))
                break
    for cx in range(gw):
        above = grid[-1][cx]
        for k in range(ROWS_PAST):
            if rows[k][cx] is None:
                rows[k][cx] = above
            else:
                above = rows[k][cx]
    return rows


def grid_hash(grid):
    """The GRID's hash as <map>.lakes and <map>.band hold it (ground_rows.h grid_hash)."""
    h = 1469598103934665603
    for v in [len(grid[0]), len(grid)] + [c & 0xFFFF for row in grid for c in row]:
        h = ((h ^ v) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    return h


def read_band(data, grid):
    """(rows, why): the rows of a <map>.band's bytes for this GRID (ground_rows.h unpack), None and the reason when it is
    not read."""
    import struct
    if len(data) < 24:
        return None, "cut short" if data[:8] == b"OLBAND1\0"[:len(data)] else "not a file of rows past the map"
    if data[:8] != b"OLBAND1\0":
        return None, "not a file of rows past the map"
    w, n, h = struct.unpack_from("<IIQ", data, 8)
    if w != len(grid[0]) or not 1 <= n <= ROWS_PAST:
        return None, "of another map's size"
    if len(data) < 24 + 2 * w * n:
        return None, "cut short"
    if len(data) > 24 + 2 * w * n:
        return None, "of another map's size"
    if h != grid_hash(grid):
        return None, "written for another GRID"
    values = struct.unpack_from(f"<{w * n}h", data, 24)
    if any(v < 0 or v > 400 for v in values):
        return None, "holding heights out of 0-400"
    return [list(values[k * w:(k + 1) * w]) for k in range(n)], "read"


def ground_rows(st):
    """The GRID with the editor's rows past its last under it (the export's <map>.band, or the ones its picture gives)."""
    if getattr(st, "rows", None) is None:
        rows = band_from_picture(st.grid, st.H, st.w, st.h)
        if getattr(st, "band", None) is not None:
            got, _ = read_band(st.band, st.grid)
            if got:
                rows[:len(got)] = got
        st.rows = st.grid + rows
    return st.rows


def depth_off(st):
    """The pixels some ground reaches whose depth stands more than DEPTH_OFF levels off the ground they show, worked out
    once for a checkpoint: {False: the GRID's ground's, True: the rows' past its last} each (count, seen, the farthest
    (levels, px, py), the columns they are in); None when the picture is not the GRID's size (not a new map's)."""
    if hasattr(st, "depth_off"):
        return st.depth_off
    st.depth_off = None
    gh, gw = len(st.grid), len(st.grid[0]) if st.grid else 0
    if not gw or (st.w, st.h) != (gw * 8, gh * 8):
        return None
    if np is not None:
        st.depth_off = depth_off_arrays(st)
        return st.depth_off
    edge = gh * 8.0
    rows = ground_rows(st)
    nrows = len(rows)
    top_z = max(max(row) for row in rows)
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
        column = [row[ca] + (row[cb] - row[ca]) * tx for row in rows]   # each cell row's value at x (GridColumn)

        def at(y):
            gy = y / 8 - 0.5
            y0 = math.floor(gy)
            ty = gy - y0
            a, b = column[max(0, min(nrows - 1, y0))], column[max(0, min(nrows - 1, y0 + 1))]
            return a + (b - a) * ty

        start = max(st.h + top_z + 16, nrows * 8)   # past it no ground shows in the picture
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


def depth_off_arrays(st):
    """depth_off with numpy: every column of the picture at once, the same walk and arithmetic, the same answer - the
    farthest the one the column-by-column walk meets first (the lowest column, in it the lowest row on the screen)."""
    rows = np.asarray(ground_rows(st), dtype=np.float64)
    nrows = rows.shape[0]
    gh, gw = len(st.grid), len(st.grid[0])
    w, h = st.w, st.h
    edge = gh * 8.0
    gx = (np.arange(w) + 0.5) / 8 - 0.5
    x0 = np.floor(gx).astype(np.int64)
    tx = gx - x0
    ca, cb = np.clip(x0, 0, gw - 1), np.clip(x0 + 1, 0, gw - 1)
    column = rows[:, ca] + (rows[:, cb] - rows[:, ca]) * tx

    def at(y):
        gy = y / 8 - 0.5
        y0 = math.floor(gy)
        ty = gy - y0
        a, b = column[max(0, min(nrows - 1, y0))], column[max(0, min(nrows - 1, y0 + 1))]
        return a + (b - a) * ty
    H = np.frombuffer(st.H, dtype=np.uint16).reshape(h, w).astype(np.float64)
    D = np.full((h, w), np.nan)     # the picture's depth less the ground it shows, in levels
    P = np.zeros((h, w), dtype=bool)   # the ground point past the GRID's last row
    Y = np.full((h, w), np.nan)     # the ground point's y on the map (border_check)
    start = max(h + rows.max() + 16, nrows * 8)
    m = math.floor((start - 5) / 8)
    ya = float(start)
    za = at(ya)
    reached = np.full(w, 1 << 30, dtype=np.int64)
    cols = np.arange(w)
    while ya > 0:
        yb = float(max(0, 8 * m + 4))
        zb = at(yb)
        sa, sb = ya - za, yb - zb
        valid = sb < sa
        hi = np.minimum(reached - 1, np.ceil(sa).astype(np.int64) - 1)
        lo = np.ceil(sb).astype(np.int64)
        span = np.where(valid, hi - lo, -1)
        for k in range(int(span.max()) + 1 if span.max() >= 0 else 0):
            r = hi - k
            ok = valid & (r >= lo) & (r >= 0) & (r < h)
            if not ok.any():
                continue
            rr = r[ok]
            y = ya - (sa[ok] - rr) * (ya - yb) / (sa[ok] - sb[ok])
            z = za[ok] + (zb[ok] - za[ok]) * (ya - y) / (ya - yb)
            c = cols[ok]
            D[rr, c] = (H[rr, c] - (1026 + 8 * z)) / 8
            P[rr, c] = y >= edge
            Y[rr, c] = y
        reached = np.where(valid & (lo <= hi), lo, reached)
        ya, za = yb, zb
        m -= 1
    st.depth_map = D
    st.depth_y = Y
    out = {}
    seen = ~np.isnan(D)
    for past in (False, True):
        part = seen & (P == past)
        off = part & (np.abs(np.where(part, D, 0)) > DEPTH_OFF)
        far = (0.0, 0, 0)
        if off.any():
            a = np.where(off, np.abs(D), -1.0)
            top = a.max()
            ys, xs = np.nonzero(a == top)
            first = np.lexsort((-ys, xs))[0]   # the lowest column, in it the row nearest the screen's bottom
            far = (float(D[ys[first], xs[first]]), int(xs[first]), int(ys[first]))
        out[past] = [int(off.sum()), int(part.sum()), far, set(int(x) for x in np.unique(np.nonzero(off)[1]))]
    return out


@check
def terrain_check(st):
    # --terrain: what the tools add to the depth off its ground on a mission's terrain, pixel by pixel against the map as
    # made - a pixel more than DEPTH_OFF levels off now that was not at the start, or off by another amount than then
    # (its own relief moved); in a liquid tile's square left out (the game's rule)
    if not TERRAIN or np is None or depth_off(st) is None:
        return ["terrain: the check needs numpy (run the check with a Python that has it)"] if TERRAIN and np is None else []
    D = st.depth_map
    base = st.memo.setdefault("terrain base", D)
    if D.shape != base.shape:   # Map size: a new start
        st.memo["terrain base"] = D
        return []
    off = ~np.isnan(D) & (np.abs(np.nan_to_num(D)) > DEPTH_OFF)
    was = ~np.isnan(base) & (np.abs(np.nan_to_num(base)) > DEPTH_OFF)
    new = off & ~(was & (np.abs(np.nan_to_num(D) - np.nan_to_num(base)) <= 0.125))
    wet = liquid_squares(st)
    new &= ~wet
    n = int(new.sum())
    if not n:
        return []
    a = np.where(new, np.abs(np.nan_to_num(D)), -1.0)
    ys, xs = np.nonzero(a == a.max())
    k = np.lexsort((-ys, xs))[0]
    return [f"terrain: {n} px more than {DEPTH_OFF:g} levels off their ground that were not so on the terrain as made "
            f"(the farthest {D[ys[k], xs[k]]:+.1f} levels at the picture's {xs[k]},{ys[k]})"]


def liquid_squares(st):
    """The pixels in a liquid tile's 128 px square at its level (editor_edit.cpp liquid_over_map), as an array."""
    wet = np.zeros((st.h, st.w), dtype=bool)
    levels = {}
    for n, x, y, z in tiles_of(st):
        levels.setdefault(int(round(z)), set()).add((math.floor(x / 128), math.floor(y / 128)))
    qx = np.arange(st.w) // 128
    for level, squares in levels.items():
        qy = (np.arange(st.h) + level) // 128
        for i, j in squares:
            rows = np.nonzero(qy == j)[0]
            cols = np.nonzero(qx == i)[0]
            if rows.size and cols.size:
                wet[rows[0]:rows[-1] + 1, cols[0]:cols[-1] + 1] = True
    return wet


BURIED_OVER = 12   # editor_ground.cpp BURIED_OVER


def liquid_owned(st, reach=None):
    """The pixels a liquid owns (editor_ground.cpp LiquidOwner): those under a liquid tile - its own drawn square, its own
    place and level (a water moved off the 128 grid has its squares there) - that is not buried; a tile is buried when every
    point of the ground its square shows, over the GRID and the rows past it and with the GRID's last row carried on there,
    stands more than BURIED_OVER levels over the level its water reaches (`reach`: {VID: level} for a mission's rising
    water, which the export does not hold; else the tile's level). Under several tiles a pixel is owned when any is not."""
    out = np.zeros((st.h, st.w), dtype=bool)
    if depth_off(st) is None:
        return out
    reach = reach or {}
    D = st.depth_map
    H = np.frombuffer(st.H, dtype=np.uint16).reshape(st.h, st.w).astype(np.float64)
    shown = [((H - 1026) / 8 - np.nan_to_num(D), ~np.isnan(D))]
    rows = ground_rows(st)
    gh = len(st.grid)
    if len(rows) > gh:   # the rows past the GRID as its last row carried on
        s2 = State()
        s2.grid, s2.w, s2.h, s2.H = st.grid, st.w, st.h, st.H
        s2.rows = rows[:gh] + [rows[gh - 1]] * (len(rows) - gh)
        depth_off_arrays(s2)
        shown.append(((H - 1026) / 8 - np.nan_to_num(s2.depth_map), ~np.isnan(s2.depth_map)))
    for n, x, y, z in set(tiles_of(st)):
        l = int(round(z))
        top = max(l, reach.get(n, -1)) + BURIED_OVER
        x0, x1 = max(0, math.floor(x - 64)), min(st.w, math.ceil(x + 64))
        y0, y1 = max(0, math.floor(y - l - 64)), min(st.h, math.ceil(y - l + 64))
        if x1 <= x0 or y1 <= y0:
            continue
        if any(((zz[y0:y1, x0:x1] <= top) & s[y0:y1, x0:x1]).any() for zz, s in shown):
            out[y0:y1, x0:x1] = True
    return out


def dry(st):
    return not tiles_of(st) and not any(n in SHEETS for n, x, y, z in st.objs)


@check
def relief_check(st):
    # Check the track's count (depth_check) leaves out the 128 px squares of the picture agreeing with their ground
    # under 90 % (a relief of the picture's own, or a lake's shore): a wall's depth left on level ground can fill such a
    # square. On a map without liquids every pixel's depth is its ground's here (a new map has no relief of its own).
    # The walk begins past the rows past the GRID's last, so ground they hide is not taken as seen (until 2026-12-16 the
    # game's walk began at the last row and counted, past a ridge's end at the bottom edge, the strip's depth against the
    # ground behind it: 31 px in the test rig)
    if not RELIEF or TERRAIN or not dry(st) or depth_off(st) is None:
        return []
    n, total, (d, x, y), _ = depth_off(st)[False]
    return [f"relief: {n} of {total} px of the ground more than {DEPTH_OFF:g} levels off it (the farthest {d:+.1f} levels "
            f"at the picture's {x},{y})"] if n else []


@check
def band_check(st):
    # the ground past the GRID's last row (down to the frame): the editor's rows there, stored or given by the last row -
    # its depth is theirs in every column, whatever tool worked there, after undo, redo, a save and a load
    if not RELIEF or TERRAIN or not dry(st) or depth_off(st) is None:
        return []
    n, total, (d, x, y), columns = depth_off(st)[True]
    return [f"band: {n} of {total} px of the ground past the last row more than {DEPTH_OFF:g} levels off it, in "
            f"{len(columns)} columns (the farthest {d:+.1f} levels at the picture's {x},{y})"] if n else []


@check
def band_file_check(st):
    # a <map>.band in the export is the GRID's and readable (the editor writes one only when the rows differ from the
    # ones its picture gives)
    if not RELIEF or getattr(st, "band", None) is None:
        return []
    got, why = read_band(st.band, st.grid)
    if not got:
        return [f"band file: {why}"]
    if got == band_from_picture(st.grid, st.H, st.w, st.h)[:len(got)]:
        return ["band file: written though its rows are the ones its picture gives"]
    return []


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
    if st.tag.split(" ")[0] != "erased":
        return []
    area = json.loads(st.tag.partition(" ")[2]) if " " in st.tag else AREA0
    inside = lambda sx, sy: area[0] + 64 <= sx <= area[2] - 64 and area[1] + 64 <= sy <= area[3] - 64
    left = sum(1 for n, x, y, z in tiles_of(st) if inside(x, y - z))
    marks = sum(1 for n, x, y, z in st.objs if n in MARKS and inside(x, y - z))
    return [f"erased: {left} liquid tiles and {marks} effect marks left in the area"] if left or marks else []


@check
def probe_check(st):
    # --size: the probe's raise changed the GRID's cell under its point (the plan's points are where the editor takes them)
    if not st.tag.startswith("probe ") or not st.prev:
        return []
    p = json.loads(st.tag.partition(" ")[2])
    before = state_of(st.prev, st)[0]
    # the cell under the point: its column, at the ground's level there (a mission's terrain is not at the plan's 70)
    cx = p["x"] // 8
    near = [(x, y) for y in range(max(0, p["y"] // 8 - 3), min(len(st.grid), (p["y"] + 400) // 8 + 4)) for x in range(cx - 3, cx + 4)
            if 0 <= x < len(st.grid[0]) and st.grid[y][x] != before[y][x]]
    if near:
        return []
    changed = [(x, y) for y in range(len(st.grid)) for x in range(len(st.grid[0])) if st.grid[y][x] != before[y][x]]
    where = f"it changed cells round {changed[0][0] * 8},{changed[0][1] * 8 - p['level']}" if changed else "it changed nothing"
    return [f"probe: a raise at the picture's {p['x']},{p['y']} did not change the cell there ({where}) - the view is not where "
            f"the plan takes it, and the run's points are off"]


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
SHORE_LIGHT_BIN = 0.03   # the band and the inside compared light against the same light (surface_light), in bins this wide
SUN = (-0.2756, 0.5513, 0.7875)   # editor_ground.cpp SUN: a new map's picture is lit from it


def light_of(dx, dy):
    """editor_ground.cpp Grid::light_of: half ambient, 1 on flat ground."""
    n = math.sqrt(dx * dx + dy * dy + 1)
    return 0.5 + 0.5 * max(0.0, (-dx * SUN[0] - dy * SUN[1] + SUN[2]) / n) / SUN[2]


def surface_light(H, w, h, px, py):
    """editor_ground.cpp surface_light: the light of the surface the pixel shows, from the picture's depth alone - its
    slope across (4 px each side) and down the ground (the rows 4 px above and below, each at the ground point it shows),
    the gentler side of each, a neighbour more than 3 levels off (another surface) left out. Paint lights a shore's
    pixel so; elsewhere it takes the GRID's slope, which the picture follows (a new map: no relief of its own)."""
    v0 = H[py * w + px]
    gy = py + (v0 - 1026) / 8.0

    def slope(x, y, across):
        if x < 0 or y < 0 or x >= w or y >= h:
            return None
        v = H[y * w + x]
        if abs(v - v0) > 24:
            return None
        run = (x - px) if across else y + (v - 1026) / 8.0 - gy
        if abs(run) < 0.5:
            return None
        return (v - v0) / 8.0 / run

    def gentler(a, b):
        if a is not None and b is not None:
            return a if abs(a) <= abs(b) else b
        return a if a is not None else b if b is not None else 0.0
    return light_of(gentler(slope(px - 4, py, True), slope(px + 4, py, True)),
                    gentler(slope(px, py - 4, False), slope(px, py + 4, False)))


def grid_at(rows, x, y):
    """editor_ground.cpp Grid::at over the GRID with the rows past its last (ground_rows)."""
    gh, gw = len(rows), len(rows[0])
    fx, fy = x / 8 - 0.5, y / 8 - 0.5
    x0, y0 = math.floor(fx), math.floor(fy)
    tx, ty = fx - x0, fy - y0
    cell = lambda cx, cy: rows[max(0, min(gh - 1, cy))][max(0, min(gw - 1, cx))]
    top = cell(x0, y0) + (cell(x0 + 1, y0) - cell(x0, y0)) * tx
    bottom = cell(x0, y0 + 1) + (cell(x0 + 1, y0 + 1) - cell(x0, y0 + 1)) * tx
    return top + (bottom - top) * ty


PICTURE_RELIEF = 2   # editor_ground.cpp: a pixel this many levels off its GRID's ground shows relief of the picture's own


def paint_light(st, px, py):
    """The light Paint's rules give the pixel (editor_ground.cpp ground_paint): the GRID's slope at the ground point it
    shows (Grid::light), but a shore's pixel (shore_pixel: off its ground or beside one that is, at the level of a cell
    around it, not on a wall) the surface's own (surface_light). None for a pixel of the picture's own relief, which
    Paint lights with the old picture's brightness (picture_shading) - not compared. A new map's picture: its corner at
    the map's 0, 0."""
    rows, W, H = ground_rows(st), st.w, st.H
    z = lambda x, y: (H[y * W + x] - 1026) / 8.0
    pz = z(px, py)
    gx, gy = px + 0.5, py + pz
    off = abs(pz - grid_at(rows, gx, gy)) > PICTURE_RELIEF
    near_off = any(0 <= x < W and 0 <= y < st.h and abs(z(x, y) - grid_at(rows, x + 0.5, y + z(x, y))) > PICTURE_RELIEF
                   for x, y in ((px - 4, py), (px + 4, py), (px, py - 4), (px, py + 4)))
    shore = False
    if off or near_off:
        cx, cy = math.floor(gx / 8 - 0.5), math.floor(gy / 8 - 0.5)
        gh, gw = len(rows), len(rows[0])
        level = any(abs(pz - rows[max(0, min(gh - 1, cy + (k >> 1)))][max(0, min(gw - 1, cx + (k & 1)))]) <= PICTURE_RELIEF
                    for k in range(4))
        h = H[py * W + px]
        wall = min(abs(H[max(0, py - 2) * W + px] - h), abs(H[min(st.h - 1, py + 2) * W + px] - h)) > 8
        shore = level and not wall
    if shore:
        return surface_light(H, W, st.h, px, py)
    if off:
        return None
    dx = (grid_at(rows, gx + 4, gy) - grid_at(rows, gx - 4, gy)) / 8
    dy = (grid_at(rows, gx, gy + 4) - grid_at(rows, gx, gy - 4)) / 8
    return light_of(dx, dy)


def old_specks(before, after, pts, rows):
    """The pixels of `pts` (a trail's core) showing a colour of the ground before the paint, where the paint is plain to
    see: the core's colour (its median) moved by OLD_CONTRAST or more, and such a pixel stands OLD_SPECK or more off its
    own 7 x 7 median after, within OLD_MATCH of a pixel before at most 2 px across and `rows` up or down (a stroke of
    Ground height moves the ground on the screen). (count, x0, x1, y0, y1)."""
    if np is None or not pts:
        return 0, 0, 0, 0, 0
    xs, ys = np.array([p[0] for p in pts]), np.array([p[1] for p in pts])
    w, h = after.size
    x0, x1 = max(0, xs.min() - 4), min(w, xs.max() + 5)
    y0, y1 = max(0, ys.min() - rows - 4), min(h, ys.max() + rows + 5)
    A = np.asarray(after.convert("RGB"), dtype=np.int32)[y0:y1, x0:x1]
    B = np.asarray(before.convert("RGB"), dtype=np.int32)[y0:y1, x0:x1]
    lx, ly = xs - x0, ys - y0
    if np.abs(np.median(A[ly, lx], axis=0) - np.median(B[ly, lx], axis=0)).sum() < OLD_CONTRAST:
        return 0, 0, 0, 0, 0
    P = np.pad(A, ((3, 3), (3, 3), (0, 0)), mode="edge")
    win = np.lib.stride_tricks.sliding_window_view(P, (7, 7), axis=(0, 1))   # (h, w, 3, 7, 7)
    med = np.median(win[ly, lx].reshape(len(lx), 3, 49), axis=2)
    far = np.abs(A[ly, lx] - med).sum(axis=1) >= OLD_SPECK
    if not far.any():
        return 0, 0, 0, 0, 0
    lx, ly = lx[far], ly[far]
    a = A[ly, lx]
    best = np.full(len(lx), 1 << 20)
    for dy in range(-rows, rows + 1):
        yy = ly + dy
        ok = (yy >= 0) & (yy < B.shape[0])
        for dx in range(-2, 3):
            xx = lx + dx
            o = ok & (xx >= 0) & (xx < B.shape[1])
            d = np.full(len(lx), 1 << 20)
            d[o] = np.abs(B[yy[o], xx[o]] - a[o]).sum(axis=1)
            best = np.minimum(best, d)
    hit = best <= OLD_MATCH
    n = int(hit.sum())
    if not n:
        return 0, 0, 0, 0, 0
    hx, hy = lx[hit] + x0, ly[hit] + y0
    return n, int(hx.min()), int(hx.max()), int(hy.min()), int(hy.max())


OLD_CONTRAST, OLD_SPECK, OLD_MATCH, OLD_COUNT = 60, 60, 12, 8


@check
def shaped_check(st):
    # SMOOTH and RAISE over a trail painted at full strength (the step paintshape): no colours of the ground from before
    # the paint come back inside it as specks (the maintainer's ChokePoint, 2026-12-17)
    if not st.tag.startswith("shaped ") or "fresh" not in st.memo:
        return []
    meta, before, painted = st.memo["fresh"]
    if meta != json.loads(st.tag.partition(" ")[2]):
        return []
    core = [p for p, (d, t) in trail(meta, st.w, st.h, 1.0).items() if d < 0.7 and 0.1 <= t <= 0.9]
    n, x0, x1, y0, y1 = old_specks(before, st.colour, core, 40)
    return [f"shaped: {n} px inside the painted trail show the ground's colours from before the paint (x {x0}-{x1}, "
            f"y {y0}-{y1})"] if n >= OLD_COUNT else []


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
        # specks of the old ground's colours in it (the maintainer's ChokePoint, 2026-12-17: a seam of the old picture's
        # light along a fresh Desert stroke)
        n, sx0, sx1, sy0, sy1 = old_specks(colb, st.colour, core, 3)
        if n >= OLD_COUNT:
            out.append(f"paint: {n} px inside a full-strength trail show the old ground's colours (x {sx0}-{sx1}, y {sy0}-{sy1})")
        st.memo["fresh"] = (meta, colb, st.colour)
    # by a shore (a depth step of more than 3 levels within 6 px down to a liquid's floor: a point under a liquid's tile
    # below its level) the paint is the texture as inside the trail: as bright and as grainy (a band of the old ground's
    # pattern along the shore, the maintainer's "rozmazane", 2026-12-11). Until 2026-12-16 any step of 3 levels was taken
    # for a shore: on a hill the Ground height tool raised or ramped Paint lights the texture by the slope, so the band
    # there was grainier than the flat inside (the random series, seeds 21, 22, 24: grain 107 against 84 on a ramp's face,
    # the paint itself right). Since 2026-12-17 the band is compared with the trail's pixels of the same light, bin by
    # bin - the light Paint's rules give each (paint_light: the GRID's slope, a shore's pixel the surface's own): a shore
    # down a ramp's face toward a lake is lit by its slope as the ramp is elsewhere (the candidate's plain seed 24, steps
    # 42 and 45: brightness 8 % over the flat inside, the paint right). A pixel lit with the old picture's own shading
    # (the band of 2026-12-11) has no light of the rules: it is never matched, and a band of them goes on failing
    if meta["strength"] == 5 and meta["button"] == "l":
        lum = lambda c: 2 * c[0] + 4 * c[1] + c[2]
        band, inner = [], []
        W = st.w
        wet_tiles = [(x, y - z, z) for n, x, y, z in st.objs if n in TILES]

        def floor(xx, yy):   # a liquid's floor: in a liquid tile's square, below its level
            d = st.H[yy * W + xx]
            return any(tx - 64 <= xx < tx + 64 and ty - 64 <= yy < ty + 64 and d < 1026 + 8 * tz for tx, ty, tz in wet_tiles)
        for (x, y), (d, t) in near.items():
            if d >= (0.85 if meta["hard"] else 0.45) or (x, y) not in changed:
                continue
            h = st.H[y * W + x]
            points = lambda k: [(xx, yy) for xx, yy in ((x - k, y), (x + k, y), (x, y - k), (x, y + k)) if 0 <= xx < W and 0 <= yy < st.h]
            around = lambda k: [st.H[yy * W + xx] - h for xx, yy in points(k)]
            near2, near6 = around(2), around(6)
            light = paint_light(st, x, y)
            if light is None:   # the picture's own relief: no light of the rules to compare it with
                if any(abs(v) > 24 for v in near6) and all(v <= 24 for v in near6) and all(abs(v) <= 24 for v in near2) and \
                        any(st.H[yy * W + xx] - h < -24 and floor(xx, yy) for xx, yy in points(6)):
                    band.append((None, lum(pa[x, y])))
                continue
            light = round(light / SHORE_LIGHT_BIN)
            if any(abs(v) > 24 for v in near6):
                # the land's side of the step (the floor's is under the liquid), the step down to a liquid's floor - 3 to 6 px
                # from it: the shore's crest itself, the 2 px at the drop, is its face lit by the slope (darker specks along
                # the drop where a pixel shows the steep face: seeds 21 and 24, grain 80 against 44 at full brightness)
                if all(v <= 24 for v in near6) and all(abs(v) <= 24 for v in near2) and \
                        any(st.H[yy * W + xx] - h < -24 and floor(xx, yy) for xx, yy in points(6)):
                    band.append((light, lum(pa[x, y])))
            else:   # no step within 6 px: the trail's own ground, flat or sloped
                inner.append((light, lum(pa[x, y])))
        # the band's pixels against the inside's of the same light: each light's pixels against that light's inside
        import statistics
        by_light = {}
        for k, a in inner:
            by_light.setdefault(k, []).append(a)
        # a band pixel the rules give no light (None) counts as unmatched: a band of them fails on its own below
        unlit = sum(1 for k, _ in band if k is None)
        if unlit >= 60:
            out.append(f"paint: by a shore {unlit} of {len(band)} px are lit as relief of the picture's own (picture_shading), "
                       f"not by the ground's slope")
        pairs = [(a, by_light[k]) for k, a in band if len(by_light.get(k, ())) >= 20]
        matched = sum(len(v) for k, v in by_light.items() if any(k == kb for kb, _ in band) and len(v) >= 20)
        if len(pairs) >= 60 and matched >= 200:
            stats = {k: (statistics.mean(v), statistics.pstdev(v)) for k, v in by_light.items() if len(v) >= 20}
            light_of_band = [k for k, a in band if k in stats]
            mb = statistics.mean(a for a, _ in pairs)
            mi = statistics.mean(stats[k][0] for k in light_of_band)   # the inside as the band's lights weigh it
            # the grain: each pixel against its own light's mean inside, the band's (its shift as a whole taken out: that is the
            # brightness's, above - as the band's own spread before) and the inside's
            sb = math.sqrt(max(0.0, statistics.mean((a - stats[k][0]) ** 2 for k, a in band if k in stats) - (mb - mi) ** 2))
            si = math.sqrt(statistics.mean(stats[k][1] ** 2 for k in light_of_band))
            if abs(mb - mi) > SHORE_MEAN * mi or sb > SHORE_GRAIN * max(si, 1):
                out.append(f"paint: by a shore the paint differs from the trail's of the same light ({len(pairs)} px: "
                           f"brightness {mb:.0f} against {mi:.0f}, grain {sb:.0f} against {si:.0f})")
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
    # and the rows past the GRID's last (the export's <map>.band, or the ones its picture gives) - counted with the cells
    def rows_past(z, g, hs):
        s = State()
        s.grid, s.H = g, hs
        s.w, s.h = len(g[0]) * 8, len(g) * 8
        s.band = band_file(unpack(z, st.work))
        if len(hs) != s.w * s.h:
            return []
        return ground_rows(s)[len(g):]
    if len(ga) == len(gb) and ga and len(ga[0]) == len(gb[0]):
        cells += sum(1 for ra, rb in zip(rows_past(za, ga, Ha), rows_past(zb, gb, Hb)) for a, b in zip(ra, rb) if a != b)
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


LOAD_REPAIRS = {}   # seed -> the px the depth's repair put down at each load of its map (load_repairs)


def load_repairs(folder):
    """The depth's repair at each load of a seed's map (editor_edit.cpp edit_repair_depth, "the ground's depth put down to
    the ground at N px" after "editor: load maps\\fzS\\fzS.map"): its own step of the history, so the whole undo after a
    saveload takes it back too - before the map as loaded, which the "base" export is after."""
    out, seed = {}, None
    log = os.path.join(folder, "LocoFix.log")
    if not os.path.exists(log):
        return out
    for l in open(log, encoding="utf-8", errors="replace"):
        m = re.search(r"editor: load maps\\fz(\d+)\\", l)
        if m:
            seed = m.group(1)
        m = re.search(r"the ground's depth put down to the ground at (\d+) px", l)
        if m and seed is not None:
            out.setdefault(seed, []).append(int(m.group(1)))
    return out


@check
def whole_check(st):
    if st.tag in ("point",) and "base" not in st.memo:
        st.memo["base"] = st.zip   # the new map: the history's start
    if st.tag == "base" or st.tag.startswith("base "):
        st.memo["base"] = st.zip
    if st.tag == "end" or st.tag.startswith("cleaned "):
        st.memo["end"] = st.zip
    if st.tag == "whole-undo" and "base" in st.memo:
        if trimmed(st, "whole undo"):
            return []
        d = differences(st.zip, st.memo["base"], st)
        # only the depth, by as many px as a load's repair of this seed's map put down: that repair taken back as well
        if d[0] == 0 and d[2] == 0 and d[3] == 0 and d[1] in LOAD_REPAIRS.get(str(st.seed), []):
            return []
        if any(d):
            return [f"whole undo: the map differs from the history's start by {d[0]} colour px, {d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"]
    if st.tag == "whole-redo" and "end" in st.memo:
        d = differences(st.zip, st.memo["end"], st)
        if any(d):
            return [f"whole redo: the map differs from the end by {d[0]} colour px, {d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"]
    return []


# ---- the waters' checks (--waters) ----
WDUMPS = {}   # W tag -> {"ok": invariants hold, "broken": the first broken line, "kept": "same" / "differs" / "new", "model": the
#               dump's first line's numbers, "layers": [...], "regions": [...]} from the run's LocoFix.log (water_dumps)

LAYER_RE = re.compile(r"layer (\d+) (.+?) \(VID (\d+)\) level (-?\d+) from (tiles|a region), (\d+) tiles, origin \S+, off grid \d+, "
                      r"box ([-\d.]+),([-\d.]+)-([-\d.]+),([-\d.]+), effects (\d+), splash in play \[(.*?)\], own regions \[(.*?)\], "
                      r"fog \[(.*?)\], touched (\d)")
REGION_RE = re.compile(r"region (\d+) VID (\d+) at ([-\d.]+),([-\d.]+),([-\d.]+) size ([-\d.]+)x([-\d.]+) flags \d+ splash (-?\d+) "
                       r"fog (-?\d+)-(-?\d+), water of layer (-?\d+), in play \[(.*?)\], own of \[(.*?)\]")
MODEL_RE = re.compile(r"water model: (\d+) layers .*?, (\d+) tiles, (\d+) effects \((\d+) over no water\), (\d+) regions of water "
                      r"\((\d+) over no water\), off grid (\d+), duplicates (\d+), mark conflicts (\d+), touched (\d+)")


def ints(text):
    return [int(v) for v in text.split(",") if v.strip()]


def water_dumps(folder):
    out = {}
    log = os.path.join(folder, "LocoFix.log")
    if not os.path.exists(log):
        return out
    broken_of, last = None, None
    for l in open(log, encoding="utf-8", errors="replace"):
        l = l.rstrip("\n")
        # a save that tidied the map's edges (a liquid's marks or splash regions past the frame: a step of the history of
        # its own, "Ctrl+Z puts them back") after this W: the next Ctrl+Z takes that back, not the step
        if last and "the map's edges - " in l and re.search(r"[1-9]\d* liquid", l):
            out.setdefault(last, {"layers": [], "regions": []})["edges"] = True
        m = re.match(r"water dump (\S+): (.*)$", l)
        if m:
            broken_of = None
            d = out.setdefault(m.group(1), {"layers": [], "regions": []})
            text = m.group(2)
            if (mm := MODEL_RE.match(text)):
                d["model"] = [int(v) for v in mm.groups()]
            elif (mm := LAYER_RE.match(text)):
                g = mm.groups()
                d["layers"].append({"id": int(g[0]), "kind": g[1], "level": int(g[3]), "region": g[4] != "tiles", "tiles": int(g[5]),
                                    "box": tuple(float(v) for v in g[6:10]), "effects": int(g[10]), "own": ints(g[12]),
                                    "fog": ints(g[13]), "touched": g[14] == "1"})
            elif (mm := REGION_RE.match(text)):
                g = mm.groups()
                d["regions"].append({"i": int(g[0]), "x": float(g[2]), "y": float(g[3]), "z": float(g[4]), "w": float(g[5]),
                                     "h": float(g[6]), "fog": (int(g[8]), int(g[9])), "layer": int(g[10]), "own": ints(g[12])})
            continue
        m = re.match(r"water check (\S+): the invariants (hold|are broken)", l)
        if m:
            last = m.group(1)
            d = out.setdefault(m.group(1), {"layers": [], "regions": []})
            d["ok"] = m.group(2) == "hold"
            broken_of = None if d["ok"] else m.group(1)
            continue
        m = re.match(r"water check (\S+): the model the editor kept (is the same as|DIFFERS from|was not built before)", l)
        if m:
            broken_of = None
            out.setdefault(m.group(1), {"layers": [], "regions": []})["kept"] = {"is the same as": "same", "DIFFERS from": "differs"}.get(m.group(2), "new")
            continue
        if broken_of and l.strip() and "broken" not in out[broken_of]:
            out[broken_of]["broken"] = l.strip()[:200]
    return out


def water_meta(st):
    if not WATERS:
        return None
    for head in ("water ", "wundo ", "wredo ", "base "):
        if st.tag.startswith(head):
            return json.loads(st.tag[len(head):])
    return None


def dump_faults(tag, what):
    d = WDUMPS.get(tag)
    if not d or "ok" not in d:
        return [f"water ({what}): no W {tag} in the log"]
    out = []
    if not d["ok"]:
        out.append(f"water ({what}): the invariants are broken - {d.get('broken', '?')}")
    if d.get("kept") == "differs":
        out.append(f"water ({what}): the model the editor kept differs from a fresh read")
    m = d.get("model")
    if m:
        if m[7]:
            out.append(f"water ({what}): {m[7]} tiles twice in one place of one water")
        if m[3]:
            out.append(f"water ({what}): {m[3]} generators over no water")
    regions = {g["i"]: g for g in d["regions"]}
    for l in d["layers"]:
        if l["region"]:
            continue
        for i in l["own"]:
            g = regions.get(i)
            if not g:
                continue
            rl, rt = g["x"] - g["w"] / 2, g["y"] - g["z"] - g["h"] / 2
            rr, rb = g["x"] + g["w"] / 2, g["y"] - g["z"] + g["h"] / 2
            bl, bt, br, bb = l["box"]
            # a water's own region need not match its tiles' 128 px squares (the box): a brush lake's covers its stroke, a
            # rectangle's the rectangle dragged (squares of another water in it get no tile: one water a square), a part
            # split off keeps the region it had. It must meet the squares (until 2026-12-17 it had to cover them, then hold
            # their middle within 64 px of them - the rig's wat-1to4 seeds 3 and 4, wat2 seed 1 step 57, seed 5 step 49)
            if rr < bl - 2 or rl > br + 2 or rb < bt - 2 or rt > bb + 2:
                out.append(f"water ({what}): water {l['id']}'s own region {i} ({rl:.0f},{rt:.0f}-{rr:.0f},{rb:.0f}) stands apart from "
                           f"its squares ({bl:.0f},{bt:.0f}-{br:.0f},{bb:.0f})")
    return out


@check
def water_dump_check(st):
    meta = water_meta(st)
    if meta is None:
        return []
    if st.tag.startswith("base "):
        return dump_faults(meta["w"] + "s", "before the save") + dump_faults(meta["w"] + "l", "after the load") + saveload_faults(meta["w"])
    return dump_faults(meta["w"], meta["what"])


def saveload_faults(tag):
    a, b = WDUMPS.get(tag + "s"), WDUMPS.get(tag + "l")
    if not a or not b:
        return []
    def own_fogs(d, l):
        regions = {g["i"]: g for g in d["regions"]}
        return sorted(regions[i]["fog"] for i in l["own"] if i in regions and regions[i]["fog"] != (0, 0))
    key = lambda d, l: (l["kind"], l["level"], l["tiles"], tuple(round(v) for v in l["box"]), tuple(own_fogs(d, l)))
    marked = lambda d: {l["id"]: key(d, l) for l in d["layers"] if l["touched"]}
    plain = lambda d: sorted(key(d, l) for l in d["layers"] if not l["touched"])
    out = []
    ma, mb = marked(a), marked(b)
    for i in sorted(set(ma) | set(mb)):
        if ma.get(i) != mb.get(i):
            out.append(f"water save and load: marked water {i} was {ma.get(i)}, is {mb.get(i)}")
    if plain(a) != plain(b):
        out.append(f"water save and load: the unmarked waters were {len(plain(a))}, are {len(plain(b))} (or differ)")
    return out


@check
def water_undo_check(st):
    if water_meta(st) is None:
        return []
    if st.tag.startswith("water "):
        st.memo["wA"], st.memo["wB"] = st.prev, st.zip
        tg = json.loads(st.tag[6:])["w"]
        if WDUMPS.get(tg, {}).get("edges"):   # the save's tidy of the map's edges came between: undo and redo not judged
            NOT_CHECKED.append((st.seed, st.step, f"undo and redo of {json.loads(st.tag[6:])['what']}: the save tidied the map's edges (a step of its own) before them"))
            st.memo["wA"] = st.memo["wB"] = None
        return []
    if st.tag.startswith("wundo ") and st.memo.get("wA"):
        a, b = st.memo["wA"], st.memo["wB"]
        if same_state(a, b, st.work):   # the step changed nothing: no step of the history, the undo took an older one
            NOT_CHECKED.append((st.seed, st.step, f"undo of {json.loads(st.tag[6:])['what']}: the step changed nothing"))
            return []
        d = differences(st.zip, a, st)
        return [f"water undo ({json.loads(st.tag[6:])['what']}): the map differs from before the step by {d[0]} colour px, "
                f"{d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"] if any(d) else []
    if st.tag.startswith("wredo ") and st.memo.get("wB"):
        d = differences(st.zip, st.memo["wB"], st)
        return [f"water redo ({json.loads(st.tag[6:])['what']}): the map differs from after the step by {d[0]} colour px, "
                f"{d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"] if any(d) else []
    return []


@check
def water_order_check(st):
    """Where tiles of two levels meet, the higher one earlier in the objects' list (drawn on top; editor water::draw_order)."""
    if not WATERS:
        return []
    tiles = [(i, x, y, z) for i, (n, x, y, z) in enumerate(st.objs) if n in TILES]
    bad, first = 0, None
    for a in range(len(tiles)):
        i, x, y, z = tiles[a]
        for b in range(a + 1, len(tiles)):
            j, u, v, w = tiles[b]
            if round(z) == round(w) or abs(x - u) >= 128 or abs((y - z) - (v - w)) >= 128:
                continue
            if w > z:   # the later one is higher: it should come first
                bad += 1
                first = first or f"level {round(w)} at {u:.0f},{v:.0f} after level {round(z)} at {x:.0f},{y:.0f}"
    return [f"water draw order: {bad} pairs of tiles meeting with the lower first ({first})"] if bad else []


REPAIR_LINES = []   # the run's REPAIR MAP clicks in order (repair_lines): (put right, off)
HISTORY_TRIMMED = {}   # (seed, export's action) -> the log's line of the history's trim since the level began (history_trims)
NOT_CHECKED = []      # (seed, step, what): checks left out, said in the report
BORDER_NOTES = []     # (seed, step, what): border_check's colour lines that were there before (notes, not failures)


def history_trims(folder):
    """Which exports come after the history dropped its oldest steps (editor_edit.cpp trim_history: at most 500 steps and
    256 MB, "the history keeps the last N steps" logged once a level) since the level began (a new map or a load): an undo
    there cannot reach past the trim, so the checks that undo that far (the damage's undo, the whole undo) are left out."""
    out, seed, trim = {}, None, None
    log = os.path.join(folder, "LocoFix.log")
    if not os.path.exists(log):
        return out
    for l in open(log, encoding="utf-8", errors="replace"):
        m = re.search(r"(?:new map: |editor: load )maps\\fz(\d+)\\", l)
        if m:
            seed, trim = m.group(1), None
            continue
        m = re.search(r"edit: the history keeps the last (\d+) steps \((\d+) KB\); the oldest (\d+) gone", l)
        if m:
            trim = f"the history kept the last {m.group(1)} steps ({int(m.group(2)) >> 10} MB), the oldest {m.group(3)} gone"
            continue
        m = re.search(r"exchange: maps\\fz\d+\\fz\d+\.map packed into .*\\z(\d+)_(\d+)\.zip", l)
        if m and trim:
            out[(m.group(1), int(m.group(2)))] = trim
    return out


def trimmed(st, what):
    """Whether the history was trimmed before this checkpoint (history_trims): the check left out and said in the report."""
    why = HISTORY_TRIMMED.get((str(st.seed), st.step))
    if why:
        NOT_CHECKED.append((st.seed, st.step, f"{what}: {why}"))
    return bool(why)


def repair_lines(folder):
    out = []
    log = os.path.join(folder, "LocoFix.log")
    if os.path.exists(log):
        for l in open(log, encoding="utf-8", errors="replace"):
            m = re.search(r"edit: repair map: \d+ px seen, (\d+) off their ground; put right (\d+)", l)
            if m:
                out.append((int(m.group(2)), int(m.group(1))))
    return out


@check
def repair_check(st):
    if st.tag == "predamage":
        st.memo["predamage"] = st.zip
        return []
    if st.tag == "damaged":
        st.memo["damaged"] = st.zip
        return []
    if st.tag == "undamaged" and "predamage" in st.memo:
        if trimmed(st, "the damage's undo"):
            st.memo.pop("predamage")
            return []
        d = differences(st.zip, st.memo.pop("predamage"), st)
        return [f"repair map: undoing the damage differs from the map before it by {d[0]} colour px, {d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"] if any(d) else []
    if st.tag == "repaired-again":
        k = getattr(st, "repair_index", -1)
        if k < 0 or k >= len(REPAIR_LINES):
            return [f"repair map: no line of the second click in the log (click {k + 1}, {len(REPAIR_LINES)} lines)"]
        return [f"repair map: a second click put {REPAIR_LINES[k][0]} px right"] if REPAIR_LINES[k][0] else []
    if st.tag == "unrepaired" and "damaged" in st.memo:
        d = differences(st.zip, st.memo.pop("damaged"), st)
        return [f"repair map: undo differs from the damaged map by {d[0]} colour px, {d[1]} depth px, {d[2]} GRID cells, {d[3]} objects"] if any(d) else []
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
    # The eraser gives the picture's depth back by the brush's weight (since 2026-12-17, its soft shore): at the edge of
    # its stroke a pixel the brush reached in part ends up to DEPTH_OFF (2) levels under the ground it shows, where the
    # stroke's end leaves it (it moves only pixels more than that off), and it was so under the lake before. Such a pixel
    # hides nothing: under the ground, with no water left over it, an object's or a rail's foot stands over it, and no
    # liquid is drawn there. So for the eraser a depth px counts only when it stands more than DEPTH_OFF off its ground
    # afterwards - the series' own measure. (w10-relief: seeds 42 and 43, 130 / 586 / 3062 px, all 0-2 levels under.)
    # As in depth_check, a liquid tile's square left on the map is left out: its shore is drawn a pixel at a time (in
    # seed 42 step 76 the save and load before the eraser moved 1002 px of another lake's dry shore, all inside its
    # squares and above its level, the same with waters6).
    if meta["kind"] == "eraser" and d[1]:
        off = depth_off(st)
        dm = getattr(st, "depth_map", None)
        if off is not None and dm is not None:
            _, _, _, Hb, _ = state_of(base, st)
            Ha = np.frombuffer(st.H, dtype=np.uint16).reshape(st.h, st.w)
            Hb = np.frombuffer(Hb, dtype=np.uint16).reshape(st.h, st.w)
            moved = Ha != Hb
            d = (d[0], int((moved & (np.abs(np.nan_to_num(dm)) > DEPTH_OFF) & ~liquid_squares(st)).sum()), d[2], d[3])
    # Shift+drag takes every tile of the kind its rectangle meets: an older water's of that kind under it go too (the tool's
    # rule, not the sheet's way back) - left out of the objects, said (until 2026-12-17 a fault: wat-1to4 seed 1 step 39,
    # two squares of an older lava under the rectangle)
    if meta["kind"] == "sheet away" and meta.get("rect") and d[3]:
        _, ob, _, _, _ = state_of(base, st)
        _, oa, _, _, _ = state_of(st.zip, st)
        from collections import Counter
        gone, made = Counter(ob) - Counter(oa), Counter(oa) - Counter(ob)
        x0, y0, x1, y1 = meta["rect"]
        vid = {"light": 204, "dark": 199, "swamp": 205, "swamp2": 229, "lava": 293}.get(meta["what"].split()[-1])
        under = [o for o in gone.elements() if o[0] == vid and o[1] + 64 > x0 and o[1] - 64 < x1 and o[2] - o[3] + 64 > y0 and o[2] - o[3] - 64 < y1]
        if under:
            NOT_CHECKED.append((st.seed, st.step, f"{len(under)} tiles of an older {meta['what'][6:]} under the Shift+drag taken with the sheet"))
            d = d[:3] + (sum(gone.values()) - len(under) + sum(made.values()),)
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
    global RELIEF, TERRAIN, MAP_W, MAP_H
    RELIEF = RELIEF or p.get("relief", False)   # a run made with --relief is checked with it
    TERRAIN = TERRAIN or p.get("terrain", 0)    # and one made on a mission's terrain, or of another size, so
    MAP_W, MAP_H = p.get("size", [MAP_W, MAP_H])
    global WATERS
    WATERS = WATERS or p.get("waters", False)
    global GAME
    GAME = GAME or p.get("game")   # check --game first (a run of before 2026-12-17 has none in its plan)
    work = tempfile.mkdtemp(prefix="fuzz_")
    failures = {}
    depths = depth_lines(folder)
    stricts = depth_lines(folder, strict=True)
    by_export, strict_by_export = depth_by_export(folder), depth_by_export(folder, strict=True)
    LOAD_REPAIRS.clear()
    LOAD_REPAIRS.update(load_repairs(folder))
    REPAIR_LINES[:] = repair_lines(folder)
    WDUMPS.clear()
    WDUMPS.update(water_dumps(folder))
    HISTORY_TRIMMED.clear()
    HISTORY_TRIMMED.update(history_trims(folder))
    NOT_CHECKED.clear()
    BORDER_NOTES.clear()
    clicks, before = {}, 0   # each seed's actions: the REPAIR MAP clicks up to each one, the seeds before counted
    for seed, info in p["seeds"].items():
        for k, a in enumerate(info["actions"]):
            before += a[1].count(REPAIR_MAP) if a[1] else 0
            clicks[(seed, k)] = before
    at = 0
    for seed, info in p["seeds"].items():
        memo, prev = {}, None
        for name, k, tag in info["exports"]:
            z = os.path.join(folder, name + ".zip")
            if not os.path.exists(z):
                failures.setdefault(seed, []).append((k, "export missing (the run stopped before it)"))
                break
            st = State()
            st.tag, st.zip, st.prev, st.memo, st.work, st.seed, st.step = tag, z, prev, memo, work, seed, k
            if name in by_export:   # the log names the export: its own count, or none
                st.depth, st.strict = by_export[name], strict_by_export.get(name)
            else:                   # a log without the exports' lines: the counts in order
                st.depth = depths[at] if at < len(depths) else None
                st.strict = stricts[at] if at < len(stricts) else None
            st.label_before = info["actions"][k - 1][0] if k else None
            st.repair_index = clicks.get((seed, k), 0) - 1
            at += 1
            # one export that cannot be read, or a check that breaks on it, is this step's failure; the others are
            # checked on (until 2026-12-17 the first such stopped the whole check: the rig's a-l05)
            try:
                d = unpack(z, work)
                st.grid, st.objs, (st.w, st.h), st.H, st.colour = read_state(d)
                st.band = band_file(d)
            except (ExportError, OSError, ValueError) as e:
                found = [f"export unreadable: {e}"]
                for f in found:
                    failures.setdefault(seed, []).append((k, f))
                if not quiet:
                    print(f"seed {seed} step {k:3d} {tag:7s}: " + found[0])
                continue   # prev stays the last export read
            memo.setdefault("exports", []).append(z)
            found = []
            for c in CHECKS:
                try:
                    found += c(st)
                except ExportError as e:   # an export before it (st.prev) unreadable
                    found.append(f"{c.__name__}: export unreadable: {e}")
                except Exception as e:
                    found.append(f"{c.__name__} broke: {type(e).__name__}: {e}")
            if tag in ("damaged", "unrepaired"):   # the damage put in on purpose (damage_step): REPAIR MAP's checks only
                found = [f for f in found if f.startswith("repair map")]
            for f in found:
                failures.setdefault(seed, []).append((k, f))
            if not quiet:
                print(f"seed {seed} step {k:3d} {tag:7s}: " + ("; ".join(found) if found else "ok"))
            prev = z
    return failures, p


def report(failures, p, folder=None):
    if BORDER_NOTES:
        print("\nnotes (border rows):\n" + "\n".join(f"  seed {s} step {k}: {w}" for s, k, w in BORDER_NOTES))
    if NOT_CHECKED:
        print("\nleft out (the history no longer held the steps):\n" + "\n".join(f"  seed {s} step {k}: {w}" for s, k, w in NOT_CHECKED))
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
    # each seed's plan checked before the rig starts (check_plan: every point on the screen's map area): a seed whose plan
    # cannot be made or points off it is said and left out, the others run (until 2026-12-16 one step off the screen
    # stopped the one job of every seed)
    good = []
    for seed in seeds:
        try:
            actions = actions_of(seed) if actions_of else plan(seed, steps, weights)
        except PlanError as e:
            print(f"seed {seed}: left out - its plan cannot be made: {e}")
            continue
        bad = check_plan(seed, actions)
        if bad:
            k, label, what = bad[0]
            print(f"seed {seed}: left out - step {k} ({label}) points off the screen's map area: {what} ({len(bad)} such)")
            continue
        good.append((seed, actions))
    if not good:
        raise SystemExit("no seed left to run")
    seeds = [s for s, a in good]
    if PROBE_FIRST and good and any(a[0] == "probe" for a in good[0][1]):
        # the first seed's map and probe alone, checked at once (a few minutes): a camera the plan does not know stops the
        # run here, not after its hour and more (the rig's a-512 of 2026-12-17 went the whole way with every point off)
        seed, actions = good[0]
        k = [i for i, a in enumerate(actions) if a[0] == "checkpoint" and str(a[2]).startswith("probe ")][0]
        short = actions[:k + 1]
        text, exports = steps_of(seed, short)
        out = rig(game, name + "_probe", text, 30, f"maps\\fz{seed}")
        os.makedirs(out, exist_ok=True)
        json.dump({"seeds": {str(seed): {"actions": short, "exports": exports}}, "steps": steps, "weights": weights or {},
                   "relief": RELIEF, "size": [MAP_W, MAP_H], "terrain": TERRAIN, "game": os.path.abspath(game), "waters": WATERS},
                  open(os.path.join(out, "plan.json"), "w"), indent=1)
        failures, _ = check_run(out, quiet=True)
        found = [f for fs in failures.values() for _, f in fs if f.startswith("probe") or "export unreadable" in f]
        if found or not exports or not os.path.exists(os.path.join(out, exports[-1][0] + ".zip")):
            print("the probe job (" + out + "): " + (found[0] if found else "no probe export - the job stopped before it"))
            raise SystemExit("stopped: the probe failed - the run's points would be off the map's cells")
        print(f"the probe job ({out}): the click hit its cell" + (" (--probe-only: the run ends here)" if PROBE_ONLY else " - the run goes on"))
        if PROBE_ONLY:
            raise SystemExit(0)
    for seed, actions in good:
        text, exports = steps_of(seed, actions)
        all_steps.append(text)
        info[str(seed)] = {"actions": actions, "exports": exports}
        if seed in DENSE_GROUPS:
            info[str(seed)]["groups"] = DENSE_GROUPS[seed]
    maps = ";".join(f"maps\\fz{s}" for s in seeds)
    out = rig(game, name, ",".join(all_steps), timeout, maps)
    os.makedirs(out, exist_ok=True)
    json.dump({"seeds": info, "steps": steps, "weights": weights or {}, "relief": RELIEF, "size": [MAP_W, MAP_H], "terrain": TERRAIN,
               "game": os.path.abspath(game), "waters": WATERS}, open(os.path.join(out, "plan.json"), "w"), indent=1)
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
    a.add_argument("--steps", type=int, default=30); a.add_argument("--name", default="fuzz"); a.add_argument("--timeout", type=int, default=150)
    a.add_argument("--clean", action="store_true", help="the scribble-and-clean scenario (plan_clean): --steps scribbles a seed")
    a.add_argument("--dense", action="store_true", help="every tool one over another in three small fields (plan_dense): --steps steps a seed")
    a.add_argument("--edge", type=float, default=None, help="the share of drags over the map's right or bottom edge (0.15)")
    c = sub.add_parser("check"); c.add_argument("folder")
    c.add_argument("--game", default=None, help="the game folder the run played in (a mission's terrain picture is read "
                   "there; a run's plan.json names it since 2026-12-17)")
    pl = sub.add_parser("plans", help="the plans of many seeds checked offline: every point on the screen's map area (check_plan)")
    pl.add_argument("--seeds", default="1-200"); pl.add_argument("--steps", type=int, default=30)
    pl.add_argument("--clean", action="store_true"); pl.add_argument("--dense", action="store_true")
    pl.add_argument("--edge", type=float, default=None)
    s = sub.add_parser("steps"); s.add_argument("--seed", type=int, required=True); s.add_argument("--steps", type=int, default=30)
    s.add_argument("--dense", action="store_true")
    m = sub.add_parser("minimise"); m.add_argument("--game", required=True); m.add_argument("--seed", type=int, required=True)
    m.add_argument("--steps", type=int, default=30); m.add_argument("--name", default="fuzzmin"); m.add_argument("--tries", type=int, default=20)
    m.add_argument("--timeout", type=int, default=20)
    for x in (a, s, m):
        x.add_argument("--weights", default="", help="name=weight,... (the steps: " + ", ".join(STEPS) + "; 0 leaves one out)")
    for x in (a, c, s, m, pl):
        x.add_argument("--terrain", type=int, default=0, help="the map made on mission N's terrain (1-20, its own size; "
                       "--size is then left out): the tools on a ground with relief of its own")
    a.add_argument("--probe-only", action="store_true", help="the probe job alone, the run not (exit 0 when it hits)")
    a.add_argument("--no-probe-first", action="store_true", help="no probe job before the run (a map of another size or a "
                   "mission's terrain gets one: a failed probe stops the run)")
    for x in (a, s, m, pl):
        x.add_argument("--waters", action="store_true", help="the waters as things of the map among the steps: RECTANGLE, a water "
                       "selected, moved, its level, its panel, copies, Del, save and load - W after each, undone and redone")
    for x in (a, s, m, pl):
        x.add_argument("--size", default="1024x768", help="the new map's size, WxH (512-4096 a side, 256 a step, the area "
                       "up to 4096x3072): the steps go all over it - the middle, the edges, the corners")
    for x in (a, c, s, m, pl):
        x.add_argument("--relief", action="store_true", help=f"pits filled by a drag (the step pitfill, weight {RELIEF_PIT}) "
                       "and the checks of the relief's depth and of the band under the last row, on maps without liquids")
    o = ap.parse_args()
    global EDGE, RELIEF, MAP_W, MAP_H, TERRAIN, PROBE_FIRST, PROBE_ONLY, GAME
    GAME = getattr(o, "game", None)
    PROBE_FIRST = not getattr(o, "no_probe_first", False)
    PROBE_ONLY = getattr(o, "probe_only", False)
    global WATERS
    WATERS = getattr(o, "waters", False)
    if PROBE_ONLY and not PROBE_FIRST:
        sys.exit("--probe-only with --no-probe-first: nothing to run")
    EDGE = getattr(o, "edge", None)
    RELIEF = o.relief
    TERRAIN = getattr(o, "terrain", 0) or 0
    if TERRAIN:
        if TERRAIN not in TERRAIN_SIZES:
            sys.exit("--terrain: a mission 1-20")
        MAP_W, MAP_H = TERRAIN_SIZES[TERRAIN]
    elif getattr(o, "size", None):
        MAP_W, MAP_H = (int(v) for v in o.size.lower().split("x"))
        if not (512 <= MAP_W <= 4096 and 512 <= MAP_H <= 4096 and MAP_W % 256 == 0 and MAP_H % 256 == 0 and MAP_W * MAP_H <= 4096 * 3072):
            sys.exit(f"--size {o.size}: File > New makes 512 to 4096 a side, 256 a step, the area up to 4096 x 3072")
    if o.cmd == "steps":
        print(steps_of(o.seed, plan_dense(o.seed, o.steps) if o.dense else plan(o.seed, o.steps, weights_of(o.weights)))[0])
        return 0
    if o.cmd == "plans":
        bad = 0
        seeds = seeds_of(o.seeds)
        for seed in seeds:
            try:
                acts = plan_dense(seed, o.steps) if o.dense else plan_clean(seed, o.steps) if o.clean else plan(seed, o.steps)
                found = check_plan(seed, acts)
            except PlanError as e:
                found = [(-1, "the plan", str(e))]
            if found:
                bad += 1
                k, label, what = found[0]
                print(f"seed {seed} step {k} ({label}): {what} ({len(found)} such)")
        print(f"{len(seeds)} seeds checked, {bad} with a point off the screen's map area")
        return 1 if bad else 0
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
