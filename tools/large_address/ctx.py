"""Print context of decompiled C lines: ctx.py file:line[:before[:after]] ..."""
import sys
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
for arg in sys.argv[1:]:
    p = arg.split(":")
    fn, ln = p[0], int(p[1])
    b = int(p[2]) if len(p) > 2 else 6
    a = int(p[3]) if len(p) > 3 else 3
    lines = open(os.path.join(CDIR, fn), encoding="utf-8", errors="replace").read().split("\n")
    print(f"=== {fn}:{ln}")
    for i in range(max(1, ln - b), min(len(lines), ln + a) + 1):
        print(("=>" if i == ln else "  ") + f"{i}: {lines[i-1]}")
