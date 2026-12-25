"""Variables assigned from World_PopObject / Script_PopObject / IdMap_Find / Level_ReadSprdId /
FirstInBox / NextInBox etc. (int-typed object values in the engine) and later used in a signed
relational comparison or shift in the same function of re/c. Output: popobject_candidates.tsv"""
import os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *

SRCF = r"(World_PopObject|Script_PopObject|IdMap_Find|Level_ReadSprdId|FirstInBox|NextInBox|ObjectMap_\w+|World_\w*Object\w*|Object_FindTarget|Balloon_FindCart)"
ASSIGN = re.compile(r"(\w+)\s*=\s*(?:\([^()]*\)\s*)?" + SRCF + r"\s*\(")
HDR = re.compile(r"// ---- (\S+) @ 0x([0-9a-f]+)")
rows = []
for fn in sorted(os.listdir(CDIR)):
    if not fn.endswith(".c"):
        continue
    lines = open(os.path.join(CDIR, fn), encoding="utf-8", errors="replace").read().split("\n")
    func = "?"
    vars_ = {}
    for ln, s in enumerate(lines, 1):
        m = HDR.match(s)
        if m:
            func = m.group(1); vars_ = {}
            continue
        for a in ASSIGN.finditer(s):
            vars_[a.group(1)] = (a.group(2), ln)
        for v, (src, aln) in vars_.items():
            if aln == ln:
                continue
            pat = r"(\(int\)\s*%s\b\s*(<=|>=|<|>|>>)|(<=|>=|<|>)\s*\(int\)\s*%s\b|\b%s\s*(<=|>=|<|>)\s*-?\d|-?\d+\s*(<=|>=|<|>)\s*%s\b)" % ((re.escape(v),) * 4)
            if re.search(pat, s) and "->" not in s.split(v)[0][-2:]:
                rows.append((fn, ln, func, v, src, aln, s.strip()))
with open(os.path.join(OUT, "popobject_candidates.tsv"), "w", encoding="utf-8") as f:
    f.write("file\tline\tfunction\tvar\tsource\tassigned_line\ttext\n")
    for r in rows:
        f.write("\t".join(map(str, r)) + "\n")
print(len(rows))
for r in rows:
    print(r[0], r[1], r[2], r[3], r[4], "|", r[6][:120])
