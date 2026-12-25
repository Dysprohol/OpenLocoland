import os
import re, os, sys, collections
ROOT = sys.argv[1]
# functions of the script machine that give an object (unit) value - names as the game's scripts use them
OBJ_FUNCS = r"(GetUnit\w*|FindNearest\w*|FindUnit\w*|NextTrain|NextUnit\w*|FirstUnit\w*|CreateUnit\w*|CreateObject\w*|CreateSprite\w*|CreateText\w*|CreateFrame\w*|GetGoal|GetLink|GetUplink|GetFlagman|GetTrain\w*|GetEngine\w*|GetEnemy\w*|GetTarget\w*|Find\w*Object\w*|GetObject\w*|GetRegion\w*|PlaceUnit\w*|NewUnit\w*|Unit\w*At|GetCar\w*|GetHead\w*|GetFirst\w*|GetLast\w*|GetNext\w*|GetPrev\w*)"
assign = re.compile(r"\b([A-Za-z_]\w*)(\s*\[[^\]]*\])?\s*=\s*" + OBJ_FUNCS + r"\s*\(")
cmp_ = re.compile(r"\b([A-Za-z_]\w*)(\s*\[[^\]]*\])?\s*(>|<|>=|<=)\s*(-?\d+)\b|\b(-?\d+)\s*(>|<|>=|<=)\s*([A-Za-z_]\w*)")
objvars = collections.defaultdict(set)
lines = []
for dp, dn, fn in os.walk(ROOT):
    for f in fn:
        if not f.lower().endswith('.lgc'): continue
        p = os.path.join(dp, f)
        try: text = open(p, encoding='cp1251', errors='replace').read().splitlines()
        except Exception: continue
        for i, l in enumerate(text, 1):
            code = l.split('//')[0]
            for m in assign.finditer(code):
                objvars[m.group(1)].add(m.group(3))
            lines.append((os.path.relpath(p, ROOT), i, code))
numeric = set()
numre = re.compile(r"\b([A-Za-z_]\w*)\s*(\[[^\]]*\])?\s*(=\s*-?\d|\+\+|--|\+=|-=)")
for (f, i, code) in lines:
    for m in numre.finditer(code): numeric.add(m.group(1))
objvars = {k: v for k, v in objvars.items() if k not in numeric}
hits = []
for (f, i, code) in lines:
    for m in cmp_.finditer(code):
        v = m.group(1) or m.group(7)
        if v in objvars:
            hits.append(f"{f}:{i}: {code.strip()[:160]}   [{v} <- {sorted(objvars[v])[:3]}]")
print(len(objvars), "variables assigned from object-giving functions")
print(len(hits), "sign/order comparisons of such variables with a number")
for h in hits[:200]: print(h)
