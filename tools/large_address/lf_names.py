import os
import re, os, collections
ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "src", "LocoFix")
c = collections.Counter()
r = re.compile(r"\b(\w+)<\s*(int|int32_t|long|LONG|INT)\s*>\s*\(")
for dp, dn, fn in os.walk(ROOT):
    for f in fn:
        if f.endswith(('.cpp', '.h')):
            for line in open(os.path.join(dp, f), encoding='utf-8', errors='replace'):
                for m in r.finditer(line):
                    c[m.group(1)] += 1
print(c.most_common(40))
