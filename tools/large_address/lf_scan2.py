import os
import re, os, collections
ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "src", "LocoFix")
OUT = os.environ.get("LARGE_ADDRESS_OUT") or os.path.join(os.path.dirname(ROOT), "..", "build", "large-address-audit")
os.makedirs(OUT, exist_ok=True)
P = collections.OrderedDict([
 # integer -> pointer conversions (the reverse direction: where an int that holds a pointer is turned back)
 ("int->ptr cast", r"reinterpret_cast<\s*(const\s+)?[\w:]+\s*\*+\s*(const\s*)?>\s*\(\s*(static_cast<\s*(uintptr_t|uint32_t|unsigned|DWORD|intptr_t|int|size_t)\s*>\s*\()?\s*(static_cast<\s*(uint32_t|unsigned)\s*>\s*\()?\s*[\w\.\->\[\]]*(value|var|arg|v\b|\.v\b|int|number|handle|id\b)"),
 ("C-style ptr cast from int", r"\(\s*(const\s+)?(void|uint8_t|char|BYTE)\s*\*\s*\)\s*\(?\s*\w*(value|var|v\b|int|number)"),
 ("script value .value compared by sign", r"\.value\s*(<|>|<=|>=)\s*-?\d|\->value\s*(<|>|<=|>=)\s*-?\d"),
 ("arg_int sign check", r"arg_int\([^)]*\)\s*(<|>|<=|>=)|(<|>|<=|>=)\s*arg_int"),
 ("pop int then sign", r"(pop_int|ToInt|int_arg|arg_int|value_int)\s*\([^;]*\)\s*;"),
 ("long long from ptr-ish", r"(long long|int64_t|__int64)\s+\w+\s*=\s*[^;]*(value|ptr|object|obj)\b"),
 ("pointer stored in float", r"(float|double)\s+\w+\s*=\s*[^;]*reinterpret_cast"),
 ("%d with pointer value names", r"\"[^\"]*%[-0-9]*[di][^\"]*\"[^;]*\b(object|obj|unit|target|goal|o|p|ptr|vid|self|world|file)\b\s*[,)]"),
 ("ptr arithmetic compare via int", r"static_cast<\s*int\s*>\s*\(\s*\w+\s*-\s*\w+\s*\)"),
 ("hwnd/handle via int", r"static_cast<\s*(int|long)\s*>\s*\(\s*reinterpret_cast<\s*(uintptr_t|intptr_t|LONG_PTR|INT_PTR)\s*>\s*\(\s*h"),
 ("memory budget", r"(HISTORY_BYTES|_BUDGET|MAX_BYTES|budget|address space|2 GB|4 GB|GB\b)"),
 ("GetModuleHandleEx / module ranges", r"SizeOfImage|GetModuleInformation|MODULEINFO|lpBaseOfDll|__ImageBase"),
 ("sort by pointer / std::less<void*>", r"std::(map|set|multimap|multiset)\s*<\s*(const\s+)?(void|uint8_t|char|GameObject|\w+)\s*\*"),
 ("pointer < pointer compare", r"\b\w*(ptr|obj|object|base|p|a|b)\s*<\s*\w*(ptr|obj|object|base|end|limit)\b"),
 ("ptr as array index", r"\[\s*(reinterpret_cast|\(\s*(int|unsigned|uintptr_t)\s*\)\s*\w+)\s*"),
 ("hash keyed by uint32 of pointer", r"std::(unordered_map|unordered_set|map|set)\s*<\s*(uint32_t|unsigned|uintptr_t|DWORD)\b"),
])
rx = {k: re.compile(v) for k, v in P.items()}
counts = collections.Counter(); hits = collections.defaultdict(list)
for dp, dn, fn in os.walk(ROOT):
    for f in sorted(fn):
        if not f.endswith(('.cpp', '.h', '.hlsl')): continue
        rel = f
        for i, line in enumerate(open(os.path.join(dp, f), encoding='utf-8', errors='replace'), 1):
            s = line.strip()
            for k, r in rx.items():
                tgt = line if k == "memory budget" else ('' if s.startswith('//') else line)
                if tgt and r.search(tgt):
                    counts[k] += 1; hits[k].append(f"{rel}:{i}: {s[:220]}")
with open(os.path.join(OUT, 'scan2-hits.txt'), 'w', encoding='utf-8') as o:
    for k in P:
        o.write(f"\n===== {k}  [{counts[k]}]  /{P[k]}/\n")
        for h in hits[k]: o.write(h + "\n")
for k in P: print(f"{counts[k]:6d}  {k}")
