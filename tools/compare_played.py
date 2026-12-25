"""Compares two results of tools\\played_missions.ps1 (main and a change), mission by mission.

    python tools\\compare_played.py <results A> <results B> [--units 12]
    python tools\\compare_played.py <results>                 (only the run's own facts)

<results> is the -Dir given to played_missions.ps1 (or its played\\ folder, or a rig job's -Out), or a
wildcard for a pass split into several jobs, e.g. "out\\run-main-*" (quoted).
For each mission it prints:
  - each run's facts: reached the end of the stretch, the script's errors, EXCEPTION!, the units alive per army at
    the last sample, won or lost by then (the script's `end`) and when;
  - "identical to the end" when the game's logic was the same in every frame (ticks.txt, the part before "|":
    game time, random state, the objects' hash, the script variables' hash, the wind) and every unit sample matched;
  - otherwise the first frame whose logic differs (its game time and which parts: h objects, s script variables,
    r random numbers, ...) and the first unit sample that differs: which units, and how (place, hp, command, goal,
    missing in B, extra in B).
The part after "|" (the camera, who called rand(), the music file's hash "f") is left out: it changes with the
screen and the files the game opens, not with the game's logic. Frames after the clock is held (the end of the
stretch) are left out too: their number depends on how long the run took to close the game.
Exit code: 0 when every mission compared is identical and every run reached its end, 1 otherwise.
"""
import glob
import os
import re
import sys
from collections import Counter

EXTRA = re.compile(r"LOGIC|Undeclared|redefinition")


def played_dirs(path):
    """The played folders of one side: a path, or a wildcard for a pass split into several jobs (run-main-*)."""
    out = []
    for p in sorted(glob.glob(path)) or [path]:
        for cand in (os.path.join(p, "played"), p):
            if os.path.isdir(cand) and any(re.fullmatch(r"l\d\d", d) for d in os.listdir(cand)
                                           if os.path.isdir(os.path.join(cand, d))):
                out.append(cand)
                break
    if not out:
        sys.exit(f"no played\\lNN folders in {path}")
    return out


def read(path):
    try:
        with open(path, encoding="cp1251", errors="replace") as f:
            return f.read().splitlines()
    except OSError:
        return None


def parse_unit(line):
    # U <id> v<VID> c<class> a<army> <x>,<y> hp <hp>/<max> com <n> [goal ...] [train ...]
    p = line.split()
    u = {"id": int(p[1]), "v": p[2], "c": p[3], "a": p[4], "xy": p[5], "hp": p[7], "com": p[9]}
    rest = " ".join(p[10:])
    m = re.search(r"goal (\S+ \S+ \S+)", rest)
    u["goal"] = m.group(1) if m else ""
    m = re.search(r"train (\S+) ammo (\S+)", rest)
    u["train"], u["ammo"] = (m.group(1), m.group(2)) if m else ("", "")
    m = re.search(r" to (\S+)", " " + rest)
    u["to"] = m.group(1) if m else ""
    return u


def parse_record(lines):
    samples, events = [], []
    for line in lines or []:
        if line.startswith("T "):
            samples.append((int(line.split()[1]), {}))
        elif line.startswith("U ") and samples:
            u = parse_unit(line)
            samples[-1][1][u["id"]] = u
        elif line[:2] in ("L ", "E ", "N "):
            events.append(line)
    return samples, events


def parse_ticks(lines, frames):
    """[(game time, {field: value})] of the level's frames 1 .. frames + 1: LOCOFIX_TEST_FREEZE's <frames> steps of
    16 ms each begin a frame, and the frame after the last is the one the clock is held at. The frames after it are
    left out (how many there are depends on how long the run took to close the game). Frames whose time does not go
    on before that (a pause) are compared like any other. Without the frame count (an older LocoFix.log) it stops at
    the first frame whose time does not go on, and says so."""
    out = []
    for line in lines or []:
        if line.startswith("L "):   # a level loaded (again): its frames start over
            out = []
            continue
        if not line.startswith("F "):
            continue
        p = line.split("|")[0].split()
        fields = {tok[0]: tok[1:] for tok in p[2:]}
        t = int(fields.get("t", "0"))
        if frames:
            if int(p[1]) > frames + 1:
                break
        elif out and t <= out[-1][0]:
            break
        out.append((t, fields))
    return out


def still_frames(ticks):
    return sum(1 for i in range(1, len(ticks)) if ticks[i][0] <= ticks[i - 1][0])


def load(roots, nr):
    found = [os.path.join(r, f"l{nr:02d}") for r in roots if os.path.isdir(os.path.join(r, f"l{nr:02d}"))]
    if not found:
        return None
    d = found[-1]
    samples, events = parse_record(read(os.path.join(d, "record.txt")))
    errlog = read(os.path.join(d, "error.log")) or []
    fixlog = read(os.path.join(d, "LocoFix.log")) or []
    frames = 0
    for l in fixlog:
        m = re.search(r"the clock taken over at the level's load: (\d+) frames", l)
        if m:
            frames = int(m.group(1))
    run = {
        "samples": samples, "events": events, "ticks": parse_ticks(read(os.path.join(d, "ticks.txt")), frames),
        "frames": frames,
        "script_errors": sum(1 for l in errlog if EXTRA.search(l)),
        "exceptions": sum(1 for l in errlog if "EXCEPTION!" in l),
        "held": any("test: the clock held" in l for l in fixlog),
        "has_log": bool(errlog),
    }
    return run


def sec(ms):
    return f"{ms / 1000:.1f} s"


def facts(run):
    alive = Counter()
    if run["samples"]:
        for u in run["samples"][-1][1].values():
            hp = int(u["hp"].split("/")[0])
            if hp > 0:
                alive[u["a"][1:]] += 1
    end = "neither won nor lost"
    for e in run["events"]:
        if e.startswith("E "):
            _, t, v = e.split()
            v = v.split("=")[1]
            if v in ("1", "2"):
                end = f"{'won' if v == '1' else 'lost'} at {sec(int(t))}"
    last = sec(run["ticks"][-1][0]) if run["ticks"] else (sec(run["samples"][-1][0]) if run["samples"] else "-")
    armies = " ".join(f"a{a}:{n}" for a, n in sorted(alive.items(), key=lambda x: int(x[0])))
    return (f"end reached={run['held']} (game time {last}), script errors {run['script_errors']}"
            f"{'' if run['has_log'] else ' (no error.log)'}, EXCEPTION! {run['exceptions']}, "
            f"alive per army: {armies or '-'}, {end}")


def goal_of(u):
    return u["goal"].split("|", 1)[-1]   # "<id>|v<VID> a<army> <x>,<y>": without the recorder's id


def unit_key(u):
    return (u["v"], u["c"], u["a"], u["xy"], u["hp"], u["com"], goal_of(u), u["ammo"], u["to"], bool(u["train"]))


def distance(x, y):
    try:
        (x1, y1), (x2, y2) = (map(float, x["xy"].split(",")), map(float, y["xy"].split(",")))
        return abs(x1 - x2) + abs(y1 - y2)
    except ValueError:
        return 0


def unit_name(u):
    return f"#{u['id']} {u['v']} {u['a']} at {u['xy']}"


def unit_diff(a, b):
    parts = []
    for k, label in (("xy", "place"), ("hp", "hp"), ("com", "command"), ("goal", "goal"), ("to", "to"),
                     ("ammo", "ammo"), ("v", "VID"), ("a", "army")):
        if k == "goal":
            if goal_of(a) != goal_of(b):
                parts.append(f"goal {goal_of(a) or '-'} -> {goal_of(b) or '-'}")
        elif a[k] != b[k]:
            parts.append(f"{label} {a[k] or '-'} -> {b[k] or '-'}")
    return ", ".join(parts)


def compare(a, b, max_units):
    out = []
    same = True
    ta, tb = a["ticks"], b["ticks"]
    first = None
    for i in range(min(len(ta), len(tb))):
        if ta[i][1] != tb[i][1]:
            first = i
            break
    if first is not None:
        same = False
        fa, fb = ta[first][1], tb[first][1]
        which = [k for k in sorted(set(fa) | set(fb)) if fa.get(k) != fb.get(k)]
        names = {"t": "game time", "r": "random state", "h": "objects", "o": "object count", "w": "x87 word",
                 "s": "script variables", "e": "weather/wind"}
        out.append(f"  logic first differs at frame {first + 1}, game time {sec(ta[first][0])}: "
                   + ", ".join(names.get(k, k) for k in which))
        if which == ["s"]:
            # only the script's variables: a change that adds a script global or array element differs here from
            # the first frame without any other effect - so also the first frame the rest of the logic differs
            rest = next((i for i in range(first, min(len(ta), len(tb)))
                         if {k: v for k, v in ta[i][1].items() if k != "s"} != {k: v for k, v in tb[i][1].items() if k != "s"}), None)
            if rest is None:
                out.append(f"  the rest of the logic (objects, random state, wind) the same in all {min(len(ta), len(tb))} frames")
            else:
                fa, fb = ta[rest][1], tb[rest][1]
                out.append(f"  the rest of the logic first differs at frame {rest + 1}, game time {sec(ta[rest][0])}: "
                           + ", ".join(names.get(k, k) for k in sorted(set(fa) | set(fb)) if k != "s" and fa.get(k) != fb.get(k)))
    elif len(ta) != len(tb):
        same = False
        out.append(f"  logic the same for {min(len(ta), len(tb))} frames, then one run stops: A {len(ta)}, B {len(tb)} frames")
    elif not ta:
        out.append("  no ticks to compare")
    sa, sb = a["samples"], b["samples"]
    for i in range(min(len(sa), len(sb))):
        (t1, u1), (t2, u2) = sa[i], sb[i]
        # The record's ids are the recorder's numbers for the objects' addresses (recorder.cpp id_of): an object made
        # where a freed one was keeps the freed one's number, and where the heap puts things differs between two
        # builds - so two builds' ids (a unit's, its goal's, its train's) may differ while the world is the same.
        # A sample is compared as a multiset of units without ids; a unit that differs shows as missing on one
        # side and extra on the other, paired here by VID and army.
        ka, kb = Counter(unit_key(u) for u in u1.values()), Counter(unit_key(u) for u in u2.values())
        if t1 != t2 or ka != kb:
            same = False
            gone = list((ka - kb).elements())
            new = list((kb - ka).elements())
            by_key_a = {}
            for u in u1.values():
                by_key_a.setdefault(unit_key(u), []).append(u)
            by_key_b = {}
            for u in u2.values():
                by_key_b.setdefault(unit_key(u), []).append(u)
            gone = [by_key_a[k].pop() for k in gone]
            new = [by_key_b[k].pop() for k in new]
            changed, missing = [], []
            for x in gone:
                twin = [y for y in new if y["v"] == x["v"] and y["a"] == x["a"]]
                if twin:
                    y = min(twin, key=lambda y: distance(x, y))
                    new.remove(y)
                    changed.append((x, y))
                else:
                    missing.append(x)
            extra = new
            out.append(f"  units first differ at sample {i + 1}, game time {sec(t1)}"
                       f"{'' if t1 == t2 else f' (B {sec(t2)})'}: {len(changed)} changed, "
                       f"{len(missing)} missing in B, {len(extra)} extra in B")
            shown = 0
            for x, y in changed:
                if shown < max_units:
                    out.append(f"    {unit_name(x)}: {unit_diff(x, y)}")
                shown += 1
            for x in missing:
                if shown < max_units:
                    out.append(f"    {unit_name(x)}: missing in B (A: {x['xy']} hp {x['hp']})")
                shown += 1
            for x in extra:
                if shown < max_units:
                    out.append(f"    {unit_name(x)}: extra in B ({x['xy']} hp {x['hp']})")
                shown += 1
            if shown > max_units:
                out.append(f"    ... and {shown - max_units} more")
            break
    else:
        if len(sa) != len(sb):
            same = False
            out.append(f"  unit samples the same for {min(len(sa), len(sb))}, then one run stops: A {len(sa)}, B {len(sb)}")
    ea = [e for e in a["events"] if not e.startswith("L ")]
    eb = [e for e in b["events"] if not e.startswith("L ")]
    if ea != eb:
        same = False
        out.append(f"  events differ: A {ea or '-'}, B {eb or '-'}")
    return same, out


def main():
    args = [x for x in sys.argv[1:] if not x.startswith("--")]
    max_units = 12
    if "--units" in sys.argv:
        max_units = int(sys.argv[sys.argv.index("--units") + 1])
        args.remove(str(max_units))
    if len(args) not in (1, 2):
        sys.exit(__doc__)
    roots = [played_dirs(p) for p in args]
    missions = sorted({int(d[1:]) for side in roots for r in side for d in os.listdir(r) if re.fullmatch(r"l\d\d", d)})
    ok = True
    summary = []
    for nr in missions:
        runs = [load(r, nr) for r in roots]
        print(f"l{nr:02d}")
        for tag, run in zip("AB", runs):
            if run is None:
                print(f"  {tag}: not played")
                ok = False
            else:
                print(f"  {tag}: {facts(run)}")
                ok &= run["held"] and run["exceptions"] == 0 and bool(run["ticks"]) and bool(run["samples"])
        if len(runs) == 2 and None not in runs:
            for tag, run in zip("AB", runs):
                t = run["ticks"]
                print(f"  {tag} compared: {len(t)} frames"
                      + (f" (of {run['frames']} + 1 asked)" if run["frames"] else " (the frame count not in LocoFix.log:"
                         " up to the first frame whose time stands)")
                      + (f", {still_frames(t)} of them with the time standing" if still_frames(t) else "")
                      + (f", up to game time {sec(t[-1][0])}" if t else "")
                      + f"; {len(run['samples'])} unit samples")
            empty = [tag for tag, run in zip("AB", runs) if not run["ticks"] or not run["samples"]]
            same, lines = compare(runs[0], runs[1], max_units)
            for line in lines:
                print(line)
            cut = not (runs[0]["held"] and runs[1]["held"])
            if empty:
                # nothing to compare is not "identical"
                ok = False
                print(f"  NO DATA: run {' and '.join(empty)} has no frames or no unit samples - not compared")
                summary.append(f"l{nr:02d} NO DATA in {' and '.join(empty)}")
            elif cut and all("then one run stops" in l for l in lines):
                # nothing differs in what both have: a run was cut off (cancelled, timed out), not a difference
                ok = False
                n = min(len(runs[0]["ticks"]), len(runs[1]["ticks"]))
                print(f"  INCOMPLETE: a run did not reach the end; the same over the {n} frames both have")
                summary.append(f"l{nr:02d} INCOMPLETE (the same over {n} frames)")
            elif (len(lines) == 2 and lines[0].endswith(": script variables")
                  and lines[1].strip().startswith("the rest of the logic (objects, random state, wind) the same")):
                # only the script's variables' hash: a script that has more (or other) globals, nothing played otherwise
                n = len(runs[0]["ticks"])
                print(f"  same play to the end ({n} frames, {len(runs[0]['samples'])} samples): only the script"
                      " variables' hash differs")
                summary.append(f"l{nr:02d} same play (only script variables)")
            elif same:
                n = len(runs[0]["ticks"])
                print(f"  identical to the end ({n} frames, {len(runs[0]['samples'])} samples)")
                summary.append(f"l{nr:02d} identical")
            else:
                ok = False
                main_line = next((l for l in lines if not l.endswith(": script variables")), lines[0] if lines else "")
                summary.append(f"l{nr:02d} DIFFERS" + (f" ({main_line.strip()})" if main_line else ""))
    if len(roots) == 2:
        same_n = sum(1 for s in summary if s.endswith("identical"))
        play_n = sum(1 for s in summary if "same play" in s)
        cut_n = sum(1 for s in summary if "INCOMPLETE" in s)
        print(f"\nsummary: {same_n} of {len(summary)} missions identical to the end"
              + (f", {play_n} the same play with only the script variables' hash different" if play_n else "")
              + (f", {cut_n} not played to the end in one run" if cut_n else ""))
        for s in summary:
            if not s.endswith("identical") and "same play" not in s:
                print("  " + s)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
