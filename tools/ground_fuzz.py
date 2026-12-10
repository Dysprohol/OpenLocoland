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

    python tools/ground_fuzz.py run --game build\X [--seeds 1-5] [--steps 30] [--name fuzz] [--timeout 60] [--weights ..]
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
SHEET_KINDS = {"light": 195, "dark": 350, "swamp": 500, "swamp2": 607, "lava": 732}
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

    def checkpoint(self, tag="point"):
        return ("checkpoint", self.save, tag)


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
    elif how < 0.8:
        s.append(f"l{line(r)}@2")
    else:
        s.append(f"b{line(r)}@2")
    return [(f"height {mode}", ",".join(s), None)]


@step("water", 18)
def water_step(r, c):
    kind = r.choice(list(WATER_KINDS))
    return [(f"water {kind}", f"k{TOOLS['water']}:698@1,k{WATER_KINDS[kind]}:659@1,l{line(r)}@2", None)]


@step("unwater", 8)
def unwater_step(r, c):
    return [("unwater", f"k{TOOLS['water']}:698@1,b{line(r)}@2", None)]


@step("sheet", 6)
def sheet_step(r, c):
    kind = r.choice(list(SHEET_KINDS))
    x0, y0 = point(r)
    x1, y1 = min(AREA[2], x0 + r.randint(60, 300)), min(AREA[3], y0 + r.randint(60, 200))
    return [(f"sheet {kind}", f"k{TOOLS['region']}:698@1,k{SHEET_KINDS[kind]}:659@1,l{x0}:{y0}-{x1}:{y1}@2", None)]


@step("paint", 18)
def paint_step(r, c):
    s = [f"k{TOOLS['paint']}:698@1", f"k{165 + 20 * r.randint(0, 23)}:659@1"] + brush_row(r, PAINT_ROW, 618)
    s.append(f"{r.choice('lb')}{line(r)}@2")
    return [("paint", ",".join(s), None)]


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
    return [("saveload", f"{c.save},L{c.map}@6", None)]


@step("eraseall", 3)
def eraseall_step(r, c):
    s = [f"k{TOOLS['water']}:698@1"] + ["107"] * 22   # the brush at its largest (200)
    for y in range(AREA[1] - 60, AREA[3] + 100, 120):
        s.append(f"b{AREA[0] - 100}:{y}-{AREA[2] + 100}:{y}@2")
    s += ["109"] * 20   # back to 40
    return [("eraseall", ",".join(s), None), c.checkpoint("erased")]


def plan(seed, steps, weights=None):
    """The seed's actions: a list of (label, the rig's steps, tag)."""
    r = random.Random(seed)
    c = Context(seed)
    w = {n: (weights or {}).get(n, v[0]) for n, v in STEPS.items()}
    names = [n for n in STEPS if w[n] > 0]
    out = [("new", f"Nfz{seed}:20:1024:768:70@6,V0:0@2,{c.save}", "point")]
    for _ in range(steps):
        added = STEPS[r.choices(names, [w[n] for n in names])[0]][1](r, c)
        out += added
        if added[-1][0] != "checkpoint" and r.random() < 0.25:
            out.append(c.checkpoint())
    out.append(c.checkpoint())
    return out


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
    for l in open(os.path.join(folder, "LocoFix.log"), encoding="utf-8", errors="replace"):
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


def check_run(folder, quiet=False):
    """Checks the exports of a run (its plan.json): the failures, by seed."""
    p = json.load(open(os.path.join(folder, "plan.json")))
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
            st.tag, st.zip, st.prev, st.memo, st.work = tag, z, prev, memo, work
            st.depth = depths[at] if at < len(depths) else None
            st.label_before = info["actions"][k - 1][0] if k else None
            at += 1
            found = [f for c in CHECKS for f in c(st)]
            for f in found:
                failures.setdefault(seed, []).append((k, f))
            if not quiet:
                print(f"seed {seed} step {k:3d} {tag:7s}: " + ("; ".join(found) if found else "ok"))
            prev = z
    return failures, p


def report(failures, p):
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
    maps = ";".join(f"maps\\fz{s}" for s in seeds)
    out = rig(game, name, ",".join(all_steps), timeout, maps)
    os.makedirs(out, exist_ok=True)
    json.dump({"seeds": info, "steps": steps, "weights": weights or {}}, open(os.path.join(out, "plan.json"), "w"), indent=1)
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
    c = sub.add_parser("check"); c.add_argument("folder")
    s = sub.add_parser("steps"); s.add_argument("--seed", type=int, required=True); s.add_argument("--steps", type=int, default=30)
    m = sub.add_parser("minimise"); m.add_argument("--game", required=True); m.add_argument("--seed", type=int, required=True)
    m.add_argument("--steps", type=int, default=30); m.add_argument("--name", default="fuzzmin"); m.add_argument("--tries", type=int, default=20)
    m.add_argument("--timeout", type=int, default=20)
    for x in (a, s, m):
        x.add_argument("--weights", default="", help="name=weight,... (the steps: " + ", ".join(STEPS) + "; 0 leaves one out)")
    o = ap.parse_args()
    if o.cmd == "steps":
        print(steps_of(o.seed, plan(o.seed, o.steps, weights_of(o.weights)))[0])
        return 0
    if o.cmd == "minimise":
        return minimise(o.game, o.seed, o.steps, o.name, o.tries, o.timeout, weights_of(o.weights))
    folder = run(o.game, seeds_of(o.seeds), o.steps, o.name, o.timeout, weights_of(o.weights)) if o.cmd == "run" else o.folder
    return report(*check_run(folder))


if __name__ == "__main__":
    sys.exit(main())
