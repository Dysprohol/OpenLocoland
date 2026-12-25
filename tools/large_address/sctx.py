"""Print script context: sctx.py relpath:line[:before[:after]] ... (CP1251)"""
import sys, os
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import MAPS as M
for arg in sys.argv[1:]:
    p = arg.rsplit(":", 3) if arg.count(":") >= 1 else [arg]
    parts = arg.split(":")
    fn, ln = parts[0], int(parts[1])
    b = int(parts[2]) if len(parts) > 2 else 6
    a = int(parts[3]) if len(parts) > 3 else 2
    lines = open(os.path.join(M, fn), encoding="cp1251", errors="replace").read().split("\n")
    print(f"=== {fn}:{ln}")
    for i in range(max(1, ln - b), min(len(lines), ln + a) + 1):
        s = lines[i - 1].encode("ascii", "replace").decode()
        print(("=>" if i == ln else "  ") + f"{i}: {s}")
