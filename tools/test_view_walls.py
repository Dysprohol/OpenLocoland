r"""Tests of the view walls' geometry (src/LocoFix/view_walls.h, docs/dev/editor-mission.md "View walls") without the
game:

- tools/test_view_walls.cpp built with the header itself: the fixed cases (a crossing, a wall's end and joint, a unit
  standing on a wall, a sight line along one, both ways the same), the reading of a wall from its define, the rounding
  of a place, and a timing with many walls;
- random segments and sight lines on a small grid (so that ends, joints and lines along a wall come up often) and on a
  large one, each answered by the header both ways and by an exact reference here (fractions): blocked exactly when the
  two closed segments meet and neither end of the sight line lies on the wall's segment.

    python tools\test_view_walls.py [cases]
"""
import os
import random
import subprocess
import sys
from fractions import Fraction

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_view_walls")
TEST_EXE = os.path.join(OUT_DIR, "test_view_walls.exe")
HEADER = os.path.join(REPO, "src", "LocoFix", "view_walls.h")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_view_walls.cpp")
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(p) for p in (source, HEADER)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_view_walls.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" /Fe:test_view_walls.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def on_closed(a, b, p):
    """p on the closed segment a - b (exact)."""
    if (b[0] - a[0]) * (p[1] - a[1]) != (b[1] - a[1]) * (p[0] - a[0]):
        return False
    return min(a[0], b[0]) <= p[0] <= max(a[0], b[0]) and min(a[1], b[1]) <= p[1] <= max(a[1], b[1])


def meet(a, b, p, q):
    """The closed segments a-b and p-q have a point in common - by solving a + t(b-a) = p + u(q-p) in fractions."""
    if a == b:
        return on_closed(p, q, a)
    if p == q:
        return on_closed(a, b, p)
    rx, ry = b[0] - a[0], b[1] - a[1]
    sx, sy = q[0] - p[0], q[1] - p[1]
    den = rx * sy - ry * sx
    if den == 0:   # parallel: they meet only on one line, where an end of one lies on the other
        return on_closed(a, b, p) or on_closed(a, b, q) or on_closed(p, q, a) or on_closed(p, q, b)
    t = Fraction((p[0] - a[0]) * sy - (p[1] - a[1]) * sx, den)
    u = Fraction((p[0] - a[0]) * ry - (p[1] - a[1]) * rx, den)
    return 0 <= t <= 1 and 0 <= u <= 1


def reference(a, b, p, q):
    if on_closed(a, b, p) or on_closed(a, b, q):
        return 0
    return 1 if meet(a, b, p, q) else 0


def main():
    cases = int(sys.argv[1]) if len(sys.argv) > 1 else 200000
    build()
    rng = random.Random(500)
    rows = []
    for i in range(cases):
        span = 6 if i % 3 else (40 if i % 2 else 20000)
        pts = [(rng.randint(-span, span), rng.randint(-span, span)) for _ in range(4)]
        if i % 7 == 0:   # an end of the sight line on the wall's line or segment
            a, b = pts[0], pts[1]
            k = Fraction(rng.randint(-2, 6), 4)
            x, y = a[0] + k * (b[0] - a[0]), a[1] + k * (b[1] - a[1])
            if x.denominator == 1 and y.denominator == 1:
                pts[2] = (int(x), int(y))
        rows.append(pts)
    path = os.path.join(OUT_DIR, "cases.txt")
    with open(path, "w", encoding="ascii") as f:
        for a, b, p, q in rows:
            f.write(f"{a[0]} {a[1]} {b[0]} {b[1]} {p[0]} {p[1]} {q[0]} {q[1]}\n")
    run = subprocess.run([TEST_EXE, path], capture_output=True, text=True)
    print(run.stdout, end="")
    answers = open(path + ".out", encoding="ascii").read().split()
    wrong = 0
    blocked = 0
    for (a, b, p, q), got in zip(rows, answers):
        want = reference(a, b, p, q)
        blocked += want
        if got != f"{want}{want}":
            wrong += 1
            if wrong <= 10:
                print(f"FAIL wall {a}-{b}, sight {p}-{q}: the header says {got} (this way, the other), the reference {want}")
    if len(answers) != len(rows):
        print(f"FAIL {len(answers)} answers for {len(rows)} cases")
        wrong += 1
    print(f"{len(rows)} random cases ({blocked} blocked): {wrong} wrong")
    ok = run.returncode == 0 and wrong == 0
    print("all passed" if ok else "FAILED")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
