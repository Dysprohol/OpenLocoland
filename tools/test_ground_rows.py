r"""Tests of the file of the rows past a map's last GRID row, <map>.band (src/LocoFix/ground_rows.h), without the game: the
C++ writer and reader (tools/test_ground_rows.cpp: written and read back, cut short, another GRID, another size, another
magic, rows out of range, heights out of 0-400) and the Python reader of tools/ground_fuzz.py on the file the C++ writes.

    python tools\test_ground_rows.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_ground_rows")
TEST_EXE = os.path.join(OUT_DIR, "test_ground_rows.exe")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_ground_rows.cpp")
    header = os.path.join(REPO, "src", "LocoFix", "ground_rows.h")
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(source), os.path.getmtime(header)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_ground_rows.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" /Fe:test_ground_rows.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def hidden_rows(ground_fuzz):
    """One column, the GRID at 60 (40 rows: its edge at y 320); its picture shows ground at 70 to y 327 and a ridge at 94
    from y 352 on (drawn from screen row 258 down), which hides the cells' middles at y 332, 340 and 348: the first five
    rows past the map."""
    gh, ph = 40, 300
    heights = []
    for py in range(ph):
        heights += [1026 + 8 * (94 if py >= 258 else 70)] * 8
    return [r[0] for r in ground_fuzz.band_from_picture([[60]] * gh, heights, 8, ph)[:5]]


def main():
    build()
    sample = os.path.join(OUT_DIR, "sample.band")
    run = subprocess.run([TEST_EXE, sample], capture_output=True, text=True)
    print(run.stdout, end="")
    failed = run.returncode != 0
    import ground_fuzz
    w, gh = 128, 96
    grid = [[70] * w for _ in range(gh)]
    grid[0][5] = 71
    data = open(sample, "rb").read()
    rows, why = ground_fuzz.read_band(data, grid)
    want = [[(i * 37 + 11) % 401 for i in range(k * w, (k + 1) * w)] for k in range(ground_fuzz.ROWS_PAST)]
    checks = [
        (rows == want, "the Python reader: the C++ writer's rows"),
        (ground_fuzz.read_band(data[:-1], grid)[0] is None, "the Python reader: cut short, not read"),
        (ground_fuzz.read_band(data, [[70] * w for _ in range(gh)])[0] is None, "the Python reader: another GRID, not read"),
        (ground_fuzz.read_band(data, [[70] * (w + 8) for _ in range(gh)])[0] is None, "the Python reader: another size, not read"),
        (ground_fuzz.read_band(b"OLLAKES1" + data[8:], grid)[0] is None, "the Python reader: another magic, not read"),
        (ground_fuzz.band_from_picture(grid, [], 0, 0) == [grid[-1]] * ground_fuzz.ROWS_PAST,
         "no picture: every row past the map the last GRID row"),
        (ground_fuzz.band_from_picture([[70] * w for _ in range(gh)], [1026 + 8 * 70] * (w * 8 * gh * 8), w * 8, gh * 8) ==
         [[70] * w] * ground_fuzz.ROWS_PAST, "a flat map at 70 and its picture: every row past it at 70"),
        (hidden_rows(ground_fuzz) == [70, 70, 70, 70, 94], "cells hidden behind higher ground: the level shown above them"),
    ]
    for ok, what in checks:
        print(("ok   " if ok else "FAIL ") + what)
        failed |= not ok
    print("all passed" if not failed else "FAILED")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
