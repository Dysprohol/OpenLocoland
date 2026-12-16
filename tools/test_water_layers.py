r"""Tests of the waters' model (src/LocoFix/water_layers.h) without the game: tools/test_water_layers.cpp built and run
(grouping, the index against a plain scan, the regions and generators, timings on a full 4096 x 3072 map), then the
Python twin (tools/water_layers.py) on the same kinds of cases - both must group alike.

    python tools\test_water_layers.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_water_layers")
TEST_EXE = os.path.join(OUT_DIR, "test_water_layers.exe")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_water_layers.cpp")
    header = os.path.join(REPO, "src", "LocoFix", "water_layers.h")
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(source), os.path.getmtime(header)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_water_layers.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" /Fe:test_water_layers.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def twin_checks():
    """The Python twin on cases with known answers (the same as the C++ test's)."""
    import water_layers as wl
    n = [0]

    def obj(nvid, x, y, z, mark=0, **kw):
        n[0] += 1
        o = wl.Obj(handle=n[0], nvid=nvid, x=float(x), y=float(y), z=float(z), mark=mark)
        for k, v in kw.items():
            setattr(o, k, v)
        return o

    def cell(nvid, i, j, z, mark=0):
        return obj(nvid, 64 + 128 * i, 64 + 128 * j, z, mark)

    checks = []
    m = wl.build([cell(204, 0, 0, 40), cell(204, 1, 0, 40), cell(204, 2, 1, 40), cell(204, 5, 1, 40)])
    checks.append(([len(l.tiles) for l in m.layers] == [3, 1], "twin: side by side and at a corner one layer, a square apart another"))
    m = wl.build([cell(199, 0, 0, 60), obj(199, 128, 64, 60), obj(199, 228, 86, 60), cell(199, 4, 0, 60)])
    checks.append(([(len(l.tiles), l.off_grid) for l in m.layers] == [(3, 2), (1, 0)], "twin: overlapping and on another grid: one layer"))
    m = wl.build([cell(204, 0, 0, 40), cell(204, 1, 0, 41), cell(205, 2, 0, 41), cell(293, 0, 0, 40)])
    checks.append((len(m.layers) == 4, "twin: levels 1 apart and other kinds: 4 layers"))
    m = wl.build([cell(204, 0, 0, 40, 7), cell(204, 6, 0, 40, 7), cell(204, 1, 0, 40), cell(204, 3, 3, 30, 7), cell(199, 9, 9, 50, 3)])
    checks.append(([(l.id, len(l.tiles), l.touched) for l in m.layers] == [(1, 1, False), (2, 1, True), (3, 1, True), (7, 2, True)]
                   and m.stats["mark_conflicts"] == 1, "twin: marks keep their ids, a conflict apart"))
    o = [obj(750, 1000, 800, 40, w=400.0, h=300.0, fog_low=5, fog_high=35), cell(204, 0, 0, 20), cell(293, 3, 0, 14),
         obj(751, 1235, 1553, 41, w=32.0, h=32.0, flags=8, splash=1), obj(751, 64 + 384, 64, 17, w=128.0, h=128.0, splash=2),
         obj(751, 3000, 3000, 17, w=64.0, h=64.0, splash=2), obj(504, 1000, 800, 42), obj(504, 64, 64, 21), obj(441, 64 + 384, 64, 6),
         obj(206, 64, 64, 21), obj(504, 2000, 2000, 50)]
    m = wl.build(o, 2048, 2048)
    checks.append(([len(l.effects) for l in m.layers] == [2, 1, 1] and m.stats["loose_effects"] == 1 and m.stats["loose_regions"] == 1,
                   "twin: generators and regions as the C++ has them"))
    whole = next(g for g in m.regions if g.whole_map())
    lava = next(l for l in m.layers if l.nvid() == 293)
    checks.append((len(whole.play) == 2 and len(whole.own) == 1 and len(lava.splash_play) == 1 and not lava.own_regions,
                   "twin: splash in play and own regions apart"))
    m = wl.build([cell(199, 2, 2, 63), cell(199, 3, 2, 63), obj(751, 320, 320, 45, w=300.0, h=300.0, splash=1),
                  obj(751, 448, 320, 64, w=64.0, h=64.0, splash=1), obj(751, 3000, 3000, 64, w=64.0, h=64.0, splash=1)], 4096, 4096)
    checks.append((len(m.layers[0].splash_play) == 2 and len(m.layers[0].own_regions) == 1 and m.stats["loose_regions"] == 1,
                   "twin: l17's regions in play, not its own"))
    child = obj(337, 64, 64, 31, uplink=1)
    m = wl.build([cell(205, 0, 0, 30), cell(205, 1, 0, 30), obj(206, 64, 64, 31), child])
    checks.append((m.stats["effects"] == 1 and child.handle not in m.owner, "twin: a linked part (337 on a 206) left out"))
    failed = False
    for ok, what in checks:
        print(("ok   " if ok else "FAIL ") + what)
        failed |= not ok
    return failed


def main():
    build()
    run = subprocess.run([TEST_EXE], capture_output=True, text=True)
    print(run.stdout, end="")
    failed = run.returncode != 0
    failed |= twin_checks()
    print("all passed" if not failed else "FAILED")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
