import os
import re, os, collections
ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "src", "LocoFix")
OUT = os.environ.get("LARGE_ADDRESS_OUT") or os.path.join(os.path.dirname(ROOT), "..", "build", "large-address-audit")
os.makedirs(OUT, exist_ok=True)
# at<T>(base, CONST) / field<T> : collect, per file, which constant names are read with pointer types and int types
r = re.compile(r"\b(?:at|field|get)<\s*((?:const\s+)?[\w:]+\s*\**)\s*>\s*\(\s*([^,()]+(?:\([^()]*\))?)\s*,\s*([A-Za-z_]\w*|0x[0-9a-fA-F]+|\d+)\s*\)")
INT = {"int", "int32_t", "long", "LONG", "INT"}
per = collections.defaultdict(lambda: collections.defaultdict(set))
lines = collections.defaultdict(list)
for dp, dn, fn in os.walk(ROOT):
    for f in fn:
        if not f.endswith(('.cpp', '.h')): continue
        p = os.path.join(dp, f)
        for i, line in enumerate(open(p, encoding='utf-8', errors='replace'), 1):
            if line.strip().startswith('//'): continue
            for m in r.finditer(line):
                t = m.group(1).replace(' ', '')
                c = m.group(3)
                kind = 'ptr' if t.endswith('*') else ('int' if t in INT else ('u32' if t in ('uint32_t', 'unsigned', 'DWORD', 'uintptr_t') else 'other'))
                per[f][c].add(kind)
                if kind == 'int':
                    lines[(f, c)].append(f"{f}:{i}: {line.strip()[:200]}")
with open(os.path.join(OUT, 'cross-int-vs-ptr.txt'), 'w', encoding='utf-8') as o:
    n = 0
    for f in sorted(per):
        for c, kinds in sorted(per[f].items()):
            if 'int' in kinds and ('ptr' in kinds or 'u32' in kinds):
                n += 1
                o.write(f"\n## {f} {c}: {sorted(kinds)}\n")
                for l in lines[(f, c)]: o.write("  " + l + "\n")
    print(n)
# global: constant names used as pointer in any file and as int in any file
g = collections.defaultdict(set)
for f in per:
    for c, k in per[f].items(): g[c] |= k
both = [c for c, k in g.items() if 'int' in k and 'ptr' in k]
print("global int+ptr names:", both)
