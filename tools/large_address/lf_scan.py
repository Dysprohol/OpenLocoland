import os
import re, os, sys, json, collections
ROOT = os.path.join(os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))), "src", "LocoFix")
OUT = os.environ.get("LARGE_ADDRESS_OUT") or os.path.join(os.path.dirname(ROOT), "..", "build", "large-address-audit")
os.makedirs(OUT, exist_ok=True)
P = collections.OrderedDict([
 ("reinterpret_cast<int>", r"reinterpret_cast<\s*(int|long|int32_t|INT|LONG)\s*>"),
 ("reinterpret_cast<int*/uint> any", r"reinterpret_cast<\s*(unsigned|uint32_t|DWORD|UINT|ULONG|uintptr_t|intptr_t|size_t|DWORD_PTR|LONG_PTR|INT_PTR|UINT_PTR)\s*>"),
 ("static_cast<int>(reinterpret_cast", r"static_cast<\s*(int|long|int32_t|LONG)\s*>\s*\(\s*reinterpret_cast"),
 ("static_cast<int>(...uintptr/ptr)", r"static_cast<\s*(int|long|int32_t|LONG)\s*>\s*\([^;]*(uintptr_t|intptr_t|DWORD_PTR|LONG_PTR|INT_PTR|_PTR\b)"),
 ("(int)ptr-cast C style", r"\(\s*(int|long|INT|LONG|int32_t)\s*\)\s*\(?\s*&?\s*[A-Za-z_][\w\.\->]*(ptr|Ptr|_p\b|obj|object|this|base|addr|address|block|buffer|mem)"),
 ("intptr_t", r"\b(intptr_t|INT_PTR|LONG_PTR|ptrdiff_t)\b"),
 ("at<int>", r"\bat<\s*(int|int32_t|long|LONG)\s*>"),
 ("*(int*)", r"\*\s*(\(\s*(const\s+)?(int|int32_t|long|LONG)\s*\*\s*\)|reinterpret_cast<\s*(const\s+)?(int|int32_t|long|LONG)\s*\*\s*>)"),
 ("0x7fffffff/INT_MAX/MAXINT/LONG_MAX", r"(0x7[fF]{7}\b|\bINT_MAX\b|\bMAXINT\b|\bLONG_MAX\b|\bMAXLONG\b|2147483647)"),
 ("0x80000000", r"0x80000000|0x8000'0000|2147483648|0x7[fF]{3}0000|0x7[fF]{4}000|0x7FFE"),
 ("2048 / 2GB", r"\b2048\b|2u\s*\*\s*1024|2\s*\*\s*1024\s*\*\s*1024|\b2\s*GB|2 ?GB|\bGB\b|ullAvailVirtual|ullTotalVirtual|GlobalMemoryStatus|lpMaximumApplicationAddress|MaximumApplicationAddress|GetSystemInfo"),
 ("VirtualQuery", r"\bVirtualQuery(Ex)?\b"),
 ("VirtualAlloc", r"\bVirtualAlloc(Ex)?\b"),
 ("IsBadReadPtr family", r"IsBad(Read|Write|Code|String)Ptr"),
 ("address range literal 0x400000", r"0x0*400000\b|0x10000\b\s*[<>]|< *0x10000\b|>= *0x10000\b"),
 ("ptr compared < 0 / > 0", r"\b\w*(ptr|Ptr|obj|Obj|addr|Addr|address|handle|Handle|this|object|Object|base)\w*\s*(<|>|<=|>=)\s*0\b(?!x)"),
 ("%d/%i with pointer-ish arg", r"\"[^\"]*%[-+ 0#]*\d*(d|i|ld|li)[^\"]*\"[^;]*(reinterpret_cast|\bptr\b|\bobj\b|this\b|_ptr\b|address)"),
 ("ptr to float/double", r"static_cast<\s*(float|double)\s*>\s*\(\s*reinterpret_cast|\(\s*(float|double)\s*\)\s*reinterpret_cast|static_cast<\s*(float|double)\s*>\s*\([^)]*\b(uintptr_t|ptr|obj)\b"),
 ("ptr hashing >> or %", r"reinterpret_cast<\s*(uintptr_t|unsigned|uint32_t|size_t|int|DWORD)\s*>\s*\([^)]*\)\s*(>>|%|\^|\*)"),
 ("map/set keyed by int of ptr", r"std::(map|set|multimap|unordered_map|unordered_set)\s*<\s*(int|long|int32_t)\b"),
 ("__asm / naked", r"__asm|__declspec\s*\(\s*naked\s*\)|_emit"),
 ("rel32 computation", r"(int32_t|int)\s+\w*\s*=\s*.*(-\s*\(?\s*\w*\s*\+\s*5)|rel32|\brel\b\s*="),
 ("push imm8 0x6A", r"0x6[aA]\b"),
 ("signed shift of handle/HWND/HANDLE to int", r"\(\s*(int|long)\s*\)\s*(h\w*|HWND|HANDLE|hwnd|window|wnd)\b|static_cast<\s*(int|long)\s*>\s*\(\s*(h\w*|hwnd)\b|reinterpret_cast<\s*(int|long|LONG_PTR|intptr_t)\s*>\s*\(\s*h"),
 ("LPARAM/WPARAM/LONG_PTR pointer pass", r"(SetWindowLong(Ptr)?|GetWindowLong(Ptr)?|SetPropA?|GetPropA?|GWLP_USERDATA|GWL_USERDATA|DWLP_USER|DWL_USER)"),
 ("int64 sign extended from ptr", r"static_cast<\s*(int64_t|long long|__int64|LONGLONG)\s*>\s*\(\s*reinterpret_cast<\s*(int|intptr_t|long)"),
 ("hash/sync with pointer", r"(hash|crc|fnv|digest|checksum|sync)\w*\s*[\(\[=^+].*reinterpret_cast<\s*(uintptr_t|unsigned|int|uint32_t|size_t|DWORD)\s*>\s*\(\s*(?!\w*(data|bytes|buf))"),
 ("uintptr_t in file/packet write", r"(fwrite|WriteFile|send|sendto|RegSetValue\w*|memcpy)\s*\([^;]*(&\s*\w*(ptr|obj|addr)\w*)"),
 ("LARGE_ADDRESS_AWARE / header", r"LARGE_ADDRESS|IMAGE_FILE|Characteristics|PE header|IMAGE_NT_HEADERS|e_lfanew"),
 ("std::less<ptr>/sort by ptr", r"std::sort\([^;]*\)|operator<\s*\(.*\*"),
 ("comparison of two int-cast pointers", r"(int|long)\s*>\s*\([^)]*\)\s*(<|>|<=|>=)\s*(static|reinterpret)_cast<\s*(int|long)"),
 ("abs()/labs on ptr diff", r"\b(abs|labs)\s*\(\s*(reinterpret_cast|static_cast<\s*int\s*>\s*\(\s*\w*(ptr|addr))"),
 ("ptr diff stored in int", r"\b(int|long|int32_t)\s+\w+\s*=\s*(static_cast<\s*int\s*>\s*\()?\s*\(?\s*\w*(end|ptr|p|cursor|at|pos)\w*\s*-\s*\w*(begin|start|base|data|ptr|p)\w*\s*\)?\s*\)?\s*;"),
])
rx = {k: re.compile(v) for k, v in P.items()}
counts = collections.Counter(); hits = collections.defaultdict(list)
files = []
for dp, dn, fn in os.walk(ROOT):
    for f in fn:
        if f.endswith(('.cpp', '.h', '.hlsl', '.asm', '.def', '.inc')):
            files.append(os.path.join(dp, f))
for path in sorted(files):
    rel = os.path.relpath(path, ROOT)
    with open(path, encoding='utf-8', errors='replace') as fh:
        for i, line in enumerate(fh, 1):
            s = line.strip()
            if s.startswith('//'):
                code = ''
            else:
                code = line
            for k, r in rx.items():
                target = line if k in ("2048 / 2GB", "0x80000000", "LARGE_ADDRESS_AWARE / header") else code
                if target and r.search(target):
                    counts[k] += 1
                    hits[k].append(f"{rel}:{i}: {s[:220]}")
with open(os.path.join(OUT, 'scan-hits.txt'), 'w', encoding='utf-8') as o:
    for k in P:
        o.write(f"\n===== {k}  [{counts[k]}]  /{P[k]}/\n")
        for h in hits[k]:
            o.write(h + "\n")
for k in P:
    print(f"{counts[k]:6d}  {k}")
print(len(files), "files")
