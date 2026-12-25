r"""Tests of the map's script columns the editor reads back (src/LocoFix/map_columns.h, changes.md 611) without the game:

- tools/test_map_columns.cpp built with the header itself: the reading before 611 shown reaching a negative index with
  order_way 2147483647 and order_ways 8 (the crash), and the header's places of a route's way points, a column's value
  at any index and a count held to its column (PLANS / ARRIVALS 2147483647);
- every index editor_mission.cpp's read_orders and read_arrivals take from a map goes through the header: neither
  holds a column reading of its own.

    python tools\test_map_columns.py
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_map_columns")
TEST_EXE = os.path.join(OUT_DIR, "test_map_columns.exe")
HEADER = os.path.join(REPO, "src", "LocoFix", "map_columns.h")
MISSION = os.path.join(REPO, "src", "LocoFix", "editor_mission.cpp")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_map_columns.cpp")
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(p) for p in (source, HEADER)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_map_columns.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" /Fe:test_map_columns.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def function_body(text, name):
    start = text.find(f"void {name}(const Parsed& p")
    if start < 0:
        return None
    depth, i = 0, text.index("{", start)
    for j in range(i, len(text)):
        depth += {"{": 1, "}": -1}.get(text[j], 0)
        if depth == 0:
            return text[i:j + 1]
    return None


def main():
    build()
    run = subprocess.run([TEST_EXE], capture_output=True, text=True)
    print(run.stdout, end="")
    wrong = 0
    text = open(MISSION, encoding="utf-8").read()
    for name in ("read_orders", "read_arrivals"):
        body = function_body(text, name)
        if body is None:
            print(f"FAIL {name} not found in editor_mission.cpp")
            wrong += 1
            continue
        if re.search(r"->second\[|\.second\[|second\.size\(\)", body):
            print(f"FAIL {name} reads a column by itself, not through map_columns.h")
            wrong += 1
        if "map_columns::" not in body:
            print(f"FAIL {name} does not use map_columns.h")
            wrong += 1
    ok = run.returncode == 0 and wrong == 0
    print("all passed" if ok else "FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
