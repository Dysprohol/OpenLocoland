"""Scan of Ghidra's decompiled C (re/c/*.c) for places where a pointer (address) is treated as a
signed number, a float, a hash/division operand, or has its top bit used.

Pointer-ness of an expression after an `(int)` cast is decided from:
  - variables declared with a '*' type in the function (locals and parameters) and `this`
  - `&expr` (address-of), `*(T **)expr` (load of a pointer), `(T *)expr` casts
  - `x->field` / `x.field` where the field is declared with a '*' type in types.h
Patterns (one row per pattern per line):
  REL     relational < > <= >= with a pointer-ish (int) cast operand
  SIGN    the same against 0 / -1 / 1 (sign test)
  SHIFT   (int)ptr >> n
  FLOAT   (float)/(double)/(longlong) of a pointer-ish expression or of (int)ptr
  DIVMOD  (int)ptr / n or % n
  TOPBIT  0x7fffffff / 0x80000000 / -0x80000000 on a line with a pointer-ish cast
  PTRDIFF (int)p - (int)q compared relationally
Output: c_candidates.tsv (file, line, function, pattern, pointer-ish operand, text).
"""
import os, re, sys, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *

TYPES_H = CDIR + r"\types.h"

# pointer fields of all structs
ptr_fields = collections.defaultdict(set)   # name -> set of 'ptr'/'int'
for line in open(TYPES_H, encoding="utf-8", errors="replace"):
    m = re.match(r"\s*/\* 0x[0-9a-f]+ \*/\s+(.+?)\s*(\w+)(\[[^\]]*\])?;", line)
    if not m:
        continue
    t, n = m.group(1), m.group(2)
    if "(" in t:
        ptr_fields[n].add("ptr")    # function pointer
    elif "*" in t:
        ptr_fields[n].add("ptr")
    else:
        ptr_fields[n].add("int")
PTRF = {n for n, s in ptr_fields.items() if s == {"ptr"}}
MIXF = {n for n, s in ptr_fields.items() if "ptr" in s and len(s) > 1}

HDR = re.compile(r"// ---- (\S+) @ 0x([0-9a-f]+)")
DECL = re.compile(r"^\s+(?:const\s+)?[\w ]+?\s*(\*+)\s*(\w+)(\[[^\]]*\])?;\s*$")
SIG_PARAM = re.compile(r"([\w ]+?)\s*(\*+)\s*(\w+)\s*(?=[,)])")


def primary(s, i):
    """Return the primary expression text starting at s[i] (after a cast)."""
    n = len(s)
    j = i
    while j < n and s[j] == " ":
        j += 1
    start = j
    # unary prefixes
    while j < n and s[j] in "&*-!~":
        j += 1
    # nested casts / parens
    while j < n and s[j] == "(":
        depth = 0
        k = j
        while k < n:
            if s[k] == "(":
                depth += 1
            elif s[k] == ")":
                depth -= 1
                if depth == 0:
                    break
            k += 1
        j = k + 1
        # a cast like (T *) is followed by another primary
        while j < n and s[j] == " ":
            j += 1
        if j < n and (s[j].isalnum() or s[j] in "_&*(("):
            if s[j] == "(":
                continue
            break
        else:
            return s[start:j]
    # identifier with postfix chains
    while j < n:
        m = re.match(r"[A-Za-z_]\w*", s[j:])
        if m:
            j += m.end()
        elif s[j] == "[":
            depth = 0
            k = j
            while k < n:
                if s[k] == "[":
                    depth += 1
                elif s[k] == "]":
                    depth -= 1
                    if depth == 0:
                        break
                k += 1
            j = k + 1
        elif s.startswith("->", j):
            j += 2
        elif s[j] == ".":
            j += 1
        else:
            break
    return s[start:j]


def is_ptrish(expr, ptrvars):
    e = expr.strip()
    if not e:
        return None
    if e.startswith("&"):
        # &x->f, &local, &DAT: an address
        return "addr-of"
    if re.match(r"\*\(\s*[\w ]+\*\s*\*+\s*\)", e):
        return "load-of-ptr"
    m = re.match(r"\(\s*[\w ]+?\s*\*+\s*\)", e)
    if m:
        return "ptr-cast"
    m = re.match(r"(\w+)$", e)
    if m:
        n = m.group(1)
        if n == "this":
            return "this"
        if n in ptrvars:
            return "ptr-var"
        if re.match(r"DAT_|PTR_|g_", n):
            return None
        return None
    m = re.search(r"(?:->|\.)(\w+)$", e)
    if m:
        f = m.group(1)
        if f in PTRF:
            return "ptr-field"
        if f in MIXF:
            return "mixed-field"
    m = re.match(r"(\w+)\[", e)
    if m and m.group(1) in ptrvars and ptrvars[m.group(1)] >= 2:
        return "ptr-elem"
    return None


REL = re.compile(r"(?<![<>\-=!])(<=|>=|<|>)(?![<>=])")


def main():
    rows = []
    counts = collections.Counter()
    for fn in sorted(os.listdir(CDIR)):
        if not fn.endswith(".c"):
            continue
        lines = open(os.path.join(CDIR, fn), encoding="utf-8", errors="replace").read().split("\n")
        func, faddr = "?", 0
        ptrvars = {}
        pending_sig = False
        for ln, raw in enumerate(lines, 1):
            m = HDR.match(raw)
            if m:
                func, faddr = m.group(1), int(m.group(2), 16)
                ptrvars = {}
                pending_sig = True
                continue
            if pending_sig and "(" in raw and not raw.startswith("/*") and not raw.startswith(" ") and raw.strip():
                if not raw.strip().startswith("/*") and not raw.strip().startswith("*"):
                    for pm in SIG_PARAM.finditer(raw[raw.index("("):]):
                        ptrvars[pm.group(3)] = len(pm.group(2))
                    if raw.rstrip().endswith(")") or raw.rstrip().endswith("{"):
                        pending_sig = False
                continue
            if raw.strip() == "{":
                pending_sig = False
            dm = DECL.match(raw)
            if dm and "(" not in raw and "=" not in raw:
                ptrvars[dm.group(2)] = len(dm.group(1))
                continue
            s = re.sub(r"/\*.*?\*/", "", raw)
            s = re.sub(r'"(\\.|[^"\\])*"', '""', s)
            if s.strip().startswith("//"):
                continue
            # (int)/(uint)-casts of pointer-ish primaries
            casts = []
            for cm in re.finditer(r"\((int|uint|longlong|ulonglong|float|double|short|ushort|char|byte)\)", s):
                p = primary(s, cm.end())
                kind = is_ptrish(p, ptrvars)
                if kind:
                    casts.append((cm.group(1), p, kind, cm.start(), cm.end() + len(p)))
            # FLOAT of a raw pointer var with no cast chain: (float)(int)ptr handled above
            for ct, p, kind, a, b in casts:
                if ct in ("float", "double", "longlong", "ulonglong"):
                    rows.append((fn, ln, func, faddr, "FLOAT", kind, p, raw.strip()))
                    counts["FLOAT"] += 1
            for ct, p, kind, a, b in casts:
                if ct == "int":
                    # (float)(int)ptr
                    if re.search(r"\((float|double|longlong)\)\s*$", s[:a]):
                        rows.append((fn, ln, func, faddr, "FLOAT", kind, p, raw.strip()))
                        counts["FLOAT"] += 1
            int_casts = [c for c in casts if c[0] == "int"]
            if not int_casts:
                # top-bit masks on pointer vars without a cast
                if re.search(r"0x7fffffff|0x80000000", s):
                    for v, d in ptrvars.items():
                        if re.search(r"\b%s\b" % re.escape(v), s):
                            rows.append((fn, ln, func, faddr, "TOPBIT", "ptr-var", v, raw.strip()))
                            counts["TOPBIT"] += 1
                            break
                continue
            for ct, p, kind, a, b in int_casts:
                after = s[b:]
                before = s[:a]
                # shift / div / mod applied to the cast value
                if re.match(r"\s*>>", after):
                    rows.append((fn, ln, func, faddr, "SHIFT", kind, p, raw.strip())); counts["SHIFT"] += 1
                if re.match(r"\s*[/%]\s*[^/*]", after):
                    rows.append((fn, ln, func, faddr, "DIVMOD", kind, p, raw.strip())); counts["DIVMOD"] += 1
                # relational directly on the cast value (left or right operand)
                rel_after = re.match(r"\s*(<=|>=|<|>)(?![<>=])\s*(.*)", after)
                rel_before = re.search(r"(?<![<>\-=!])(<=|>=|<|>)(?![<>=])\s*$", before)
                other = None
                if rel_after:
                    other = rel_after.group(2)
                elif rel_before:
                    other = before[:rel_before.start()]
                if rel_after or rel_before:
                    o = (other or "").strip()
                    if rel_after:
                        o_head = re.match(r"\(?\s*(-?0x[0-9a-f]+|-?\d+)\b", o)
                    else:
                        o_head = re.search(r"(-?0x[0-9a-f]+|-?\d+)\s*$", o)
                    if o_head and o_head.group(1) in ("0", "-1", "1", "0x0"):
                        rows.append((fn, ln, func, faddr, "SIGN", kind, p, raw.strip())); counts["SIGN"] += 1
                    else:
                        rows.append((fn, ln, func, faddr, "REL", kind, p, raw.strip())); counts["REL"] += 1
                # pointer difference compared
                if re.match(r"\s*-\s*\(int\)", after) and REL.search(s):
                    rows.append((fn, ln, func, faddr, "PTRDIFF", kind, p, raw.strip())); counts["PTRDIFF"] += 1
                if re.search(r"0x7fffffff|0x80000000", s):
                    rows.append((fn, ln, func, faddr, "TOPBIT", kind, p, raw.strip())); counts["TOPBIT"] += 1
    # de-duplicate (same line, same pattern)
    seen = set()
    out = []
    for r in rows:
        k = (r[0], r[1], r[4])
        if k in seen:
            continue
        seen.add(k)
        out.append(r)
    with open(os.path.join(OUT, "c_candidates.tsv"), "w", encoding="utf-8") as f:
        f.write("file\tline\tfunction\tfuncaddr\tpattern\tptrkind\toperand\ttext\n")
        for r in out:
            f.write("\t".join([r[0], str(r[1]), r[2], "%x" % r[3], r[4], r[5], r[6], r[7].replace("\t", " ")]) + "\n")
    c2 = collections.Counter(r[4] for r in out)
    c3 = collections.Counter((r[4], r[5]) for r in out)
    print("rows", len(out), dict(c2))
    print(dict(c3))


if __name__ == "__main__":
    main()
