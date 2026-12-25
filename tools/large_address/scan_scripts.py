"""Scan the game's .lgc scripts (CP1251) for operations whose result depends on the sign of an
object value (a GameObject pointer held in a script variable, flags 0x10).

The script machine compares with signed int (opcodes 0x0f-0x12: > < >= <=, ScriptValue_BinaryOp
0x43dad0), divides with idiv, shifts right arithmetically. An object value is the raw pointer, so
with large-address-aware a unit at 0x80000000+ is a negative int.

Object sources (taint), scoped per function for local names (params and `int`/`string` declared
inside a function body), global otherwise:
  - calls of the externs that return objects (FirstUnit, NextUnit, CreateSprite, GetSprite, ...)
  - Action/MenuAction with an object-returning act (ACT_GET_GOAL, ACT_GET_LINK, ACT_GET_UPLINK,
    ACT_FIRST_ENGINE, ACT_LAST_ENGINE, ACT_NEXT_ENGINE; ACT_GET_TEXT returns a heap String*)
  - the first parameter of the handlers the engine calls with an object (F<nvid>_<ANI>, events)
    and every parameter whose name looks like an object (unit, engine, train, ...)
  - parameters given a tainted argument at any call site; script functions returning a tainted value
  - variables assigned a tainted value
FOpen/FCreate (FILE*: an element of the CRT's static _iob array in the image, below 2 GB) are
tracked separately as FILE.
Every relational and / % >> << use is listed with its operands; rows with a tainted operand are
the candidates.
Output: script_relops.tsv (all), script_candidates.tsv (tainted), script_tainted_names.txt.
"""
import os, re, sys, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *

OBJ_EXTERNS = {"CreateSprite", "Flagman", "FirstUnit", "NextUnit", "GetSprite", "GetSpriteScr",
               "FindNearestSprite", "FirstInBox", "NextInBox", "FirstSprite", "NextSprite", "MenuFind",
               "MenuCreate", "FirstTrain", "NextTrain", "EntryTrain", "RepairPointFor"}
FILE_EXTERNS = {"FOpen", "FCreate"}
OBJ_ACTS = {"ACT_GET_GOAL", "ACT_GET_LINK", "ACT_GET_UPLINK", "ACT_FIRST_ENGINE", "ACT_LAST_ENGINE",
            "ACT_NEXT_ENGINE", "ACT_GET_TEXT"}
OBJNAME = re.compile(r"(?i)unit|engine|train|sprite|obj|^car$|^car\d|target|goal|enemy|depo|building|tower|"
                     r"flagman|wagon|loco|victim|killer|attacker|sender|owner|^host$")

TOK = re.compile(r"""\s*(?:(?P<num>0x[0-9a-fA-F]+|\d+)|(?P<id>[A-Za-z_]\w*)|(?P<str>"(?:\\.|[^"\\])*")|(?P<chr>'(?:\\.|[^'\\])')|(?P<op><<=|>>=|<=|>=|==|!=|&&|\|\||<<|>>|\+\+|--|[-+*/%&|^!~<>=(),;{}\[\]?:#.]))""")
KEYWORDS = {"if", "else", "while", "for", "do", "return", "int", "string", "extern", "iff", "goto", "break",
            "sizeof", "include", "define", "ifdef", "ifndef", "endif"}


def strip_comments(t):
    t = re.sub(r"/\*.*?\*/", lambda m: "\n" * m.group(0).count("\n"), t, flags=re.S)
    t = re.sub(r"//[^\n]*", "", t)
    return t


def tokens(text):
    out = []
    line = 1
    pos = 0
    n = len(text)
    while pos < n:
        m = TOK.match(text, pos)
        if not m:
            if text[pos] == "\n":
                line += 1
            pos += 1
            continue
        kind = m.lastgroup
        line += text[pos:m.start(kind)].count("\n")
        val = m.group(kind)
        out.append((kind, val, line))
        line += val.count("\n")
        pos = m.end()
    return out


def load_all():
    files = []
    for root, dirs, fs in os.walk(MAPS):
        for f in fs:
            if f.lower().endswith(".lgc"):
                p = os.path.join(root, f)
                files.append((os.path.relpath(p, MAPS), open(p, encoding="cp1251", errors="replace").read()))
    return files


def parse(files):
    funcs = {}      # name -> [param names]
    deffile = {}    # name -> file of its first definition
    locals_ = collections.defaultdict(set)   # func -> declared local names (incl. params)
    parsed = []
    for rel, text in files:
        toks = tokens(strip_comments(text))
        clean = []
        skip_line = None
        for k, v, ln in toks:
            if v == "#":
                skip_line = ln
                continue
            if skip_line == ln:
                continue
            clean.append((k, v, ln))
        depth = 0
        cur = None
        ctx = []
        i = 0
        n = len(clean)
        while i < n:
            k, v, ln = clean[i]
            if depth == 0 and k == "id" and v not in KEYWORDS and i + 1 < n and clean[i + 1][1] == "(":
                j = i + 2
                d = 1
                params, cur_param = [], []
                while j < n and d:
                    if clean[j][1] == "(":
                        d += 1
                    elif clean[j][1] == ")":
                        d -= 1
                    if d == 1 and clean[j][1] == ",":
                        params.append(cur_param); cur_param = []
                    elif d >= 1:
                        cur_param.append(clean[j][1])
                    j += 1
                if cur_param:
                    params.append(cur_param)
                if j < n and clean[j][1] == "{":
                    pnames = []
                    for p in params:
                        ids = [x for x in p if re.match(r"[A-Za-z_]\w*$", x) and x not in ("int", "string")]
                        if ids:
                            pnames.append(ids[0])
                    funcs.setdefault(v, pnames)
                    deffile.setdefault(v, rel)
                    locals_[(rel, v)] |= set(pnames)
                    cur = v
            if depth > 0 and cur and v in ("int", "string"):
                # declarators until ';' at this paren level
                j = i + 1
                pd = 0
                expect_name = True
                while j < n and not (clean[j][1] == ";" and pd == 0):
                    t = clean[j][1]
                    if t in ("(", "[", "{"):
                        pd += 1
                    elif t in (")", "]", "}"):
                        pd -= 1
                    elif t == "," and pd == 0:
                        expect_name = True
                    elif expect_name and clean[j][0] == "id" and pd == 0:
                        locals_[(rel, cur)].add(t)
                        expect_name = False
                    elif t == "*":
                        pass
                    j += 1
            if v == "{":
                depth += 1
            elif v == "}":
                depth -= 1
                if depth == 0:
                    cur = None
            ctx.append((k, v, ln, cur))
            i += 1
        parsed.append((rel, ctx))
    return funcs, deffile, locals_, parsed


def main():
    files = load_all()
    funcs, deffile, locals_, parsed = parse(files)

    def key(rel, cur, name):
        return (rel + '|' + cur, name) if cur and name in locals_.get((rel, cur), ()) else (None, name)

    tainted = {}          # key -> reason
    ret_tainted = {f: "extern" for f in OBJ_EXTERNS}
    for f, ps in funcs.items():
        if re.match(r"F\d+_", f) and ps:
            tainted[(deffile[f] + "|" + f, ps[0])] = "handler param"
        for p in ps:
            if OBJNAME.search(p):
                tainted.setdefault((deffile[f] + "|" + f, p), "object-like param name")

    def is_obj_call(vals, x):
        """vals[x] is a call name followed by '('."""
        v = vals[x]
        if v in ret_tainted:
            return v + "()"
        if v in ("Action", "MenuAction"):
            # argument list
            d = 0
            for y in range(x + 1, len(vals)):
                if vals[y] == "(":
                    d += 1
                elif vals[y] == ")":
                    d -= 1
                    if d == 0:
                        break
                if vals[y] in OBJ_ACTS:
                    return "Action(%s)" % vals[y]
        return None

    def value_taint(toks_, cur, rel):
        """Taint of a simple value expression: a call, a variable (maybe indexed), or ( that )."""
        vals = [t[1] for t in toks_]
        while vals and vals[0] == "(" and vals[-1] == ")":
            # strip one level only if the parens match each other
            d = 0
            ok = True
            for y, t in enumerate(vals):
                if t == "(":
                    d += 1
                elif t == ")":
                    d -= 1
                    if d == 0 and y != len(vals) - 1:
                        ok = False
                        break
            if not ok:
                break
            vals = vals[1:-1]
            toks_ = toks_[1:-1]
        if not vals:
            return None
        if toks_[0][0] == "id" and len(vals) >= 2 and vals[1] == "(":
            return is_obj_call(vals, 0)
        if toks_[0][0] == "id" and (len(vals) == 1 or vals[1] == "["):
            kk = key(rel, cur, vals[0])
            if kk in tainted:
                return vals[0]
        # assignment inside parentheses: (j = FirstUnit(..))
        if len(vals) >= 3 and toks_[0][0] == "id" and vals[1] == "=":
            return value_taint(toks_[2:], cur, rel)
        return None

    def operand(ctx, i, direction):
        n = len(ctx)
        if direction > 0:
            j = i + 1
            while j < n and ctx[j][1] in ("-", "!", "~"):
                j += 1
            if j >= n:
                return []
            if ctx[j][1] == "(":
                d = 0
                k = j
                while k < n:
                    if ctx[k][1] == "(":
                        d += 1
                    elif ctx[k][1] == ")":
                        d -= 1
                        if d == 0:
                            break
                    k += 1
                return ctx[j:k + 1]
            k = j + 1
            while k < n and ctx[k][1] in ("(", "["):
                d = 0
                while k < n:
                    if ctx[k][1] in ("(", "["):
                        d += 1
                    elif ctx[k][1] in (")", "]"):
                        d -= 1
                        if d == 0:
                            break
                    k += 1
                k += 1
            return ctx[j:k]
        j = i - 1
        if j < 0:
            return []
        if ctx[j][1] in (")", "]"):
            d = 0
            k = j
            while k >= 0:
                if ctx[k][1] in (")", "]"):
                    d += 1
                elif ctx[k][1] in ("(", "["):
                    d -= 1
                    if d == 0:
                        break
                k -= 1
            while k > 0 and ctx[k - 1][0] == "id" and ctx[k - 1][1] not in KEYWORDS:
                k -= 1
                break
            return ctx[k:i]
        return ctx[j:i]

    changed = True
    rounds = 0
    while changed and rounds < 30:
        changed = False
        rounds += 1
        for rel, ctx in parsed:
            n = len(ctx)
            for i, (k, v, ln, cur) in enumerate(ctx):
                if v == "=" and i > 0:
                    j = i - 1
                    if ctx[j][1] == "]":
                        d = 0
                        while j >= 0:
                            if ctx[j][1] == "]":
                                d += 1
                            elif ctx[j][1] == "[":
                                d -= 1
                                if d == 0:
                                    break
                            j -= 1
                        j -= 1
                    if j < 0 or ctx[j][0] != "id":
                        continue
                    lhs = ctx[j][1]
                    e = i + 1
                    d = 0
                    while e < n:
                        t = ctx[e][1]
                        if t in ("(", "["):
                            d += 1
                        elif t in (")", "]"):
                            if d == 0:
                                break
                            d -= 1
                        elif t in (";", ",") and d == 0:
                            break
                        e += 1
                    src = value_taint(ctx[i + 1:e], cur, rel)
                    kk = key(rel, cur, lhs)
                    if src and kk not in tainted:
                        tainted[kk] = "= " + src + " (%s:%d)" % (rel, ln)
                        changed = True
                if v == "return" and cur:
                    e = i + 1
                    while e < n and ctx[e][1] != ";":
                        e += 1
                    src = value_taint(ctx[i + 1:e], cur, rel)
                    if src and cur not in ret_tainted:
                        ret_tainted[cur] = "returns " + src + " (%s:%d)" % (rel, ln)
                        changed = True
                if k == "id" and v in funcs and i + 1 < n and ctx[i + 1][1] == "(" and not (i > 0 and ctx[i - 1][1] in ("int", "string")) and cur is not None:
                    args, cur_a = [], []
                    d = 0
                    e = i + 1
                    while e < n:
                        t = ctx[e][1]
                        if t in ("(", "["):
                            d += 1
                            if d == 1:
                                e += 1
                                continue
                        elif t in (")", "]"):
                            d -= 1
                            if d == 0:
                                break
                        if d == 1 and t == ",":
                            args.append(cur_a); cur_a = []
                        else:
                            cur_a.append(ctx[e])
                        e += 1
                    if cur_a:
                        args.append(cur_a)
                    for a, p in zip(args, funcs[v]):
                        src = value_taint(a, cur, rel)
                        pk = (deffile[v] + "|" + v, p)
                        if src and pk not in tainted:
                            tainted[pk] = "arg " + src + " from %s (%s:%d)" % (cur, rel, ln)
                            changed = True

    ops = {"<", ">", "<=", ">=", "/", "%", ">>", "<<"}
    allrows, cand = [], []
    count_ops = collections.Counter()
    for rel, ctx in parsed:
        for i, (k, v, ln, cur) in enumerate(ctx):
            if k == "op" and v in ops and cur is not None:
                L = operand(ctx, i, -1)
                R = operand(ctx, i, +1)
                lt = value_taint(L, cur, rel)
                rt = value_taint(R, cur, rel)
                ltxt = " ".join(t[1] for t in L)
                rtxt = " ".join(t[1] for t in R)
                count_ops[v] += 1
                row = (rel, ln, cur, v, ltxt, rtxt, lt or "", rt or "")
                allrows.append(row)
                if lt or rt:
                    cand.append(row)
    hdr = "file\tline\tfunction\top\tleft\tright\tleft_obj\tright_obj\n"
    with open(os.path.join(OUT, "script_relops.tsv"), "w", encoding="utf-8") as f:
        f.write(hdr)
        for r in allrows:
            f.write("\t".join(map(str, r)) + "\n")
    with open(os.path.join(OUT, "script_candidates.tsv"), "w", encoding="utf-8") as f:
        f.write(hdr)
        for r in cand:
            f.write("\t".join(map(str, r)) + "\n")
    with open(os.path.join(OUT, "script_tainted_names.txt"), "w", encoding="utf-8") as f:
        f.write("object-holding variables / params (scope, name): reason\n")
        for (s, nme), why in sorted(tainted.items(), key=lambda x: (str(x[0][0]), x[0][1])):
            f.write(f"{s or '<global>'}\t{nme}\t{why}\n")
        f.write("\nfunctions returning objects:\n")
        for fn, why in sorted(ret_tainted.items()):
            f.write(f"{fn}\t{why}\n")
    print("files", len(files), "functions", len(funcs), "tainted names", len(tainted), "obj-returning", len(ret_tainted), "rounds", rounds)
    print("ops", dict(count_ops), "total", len(allrows), "candidates", len(cand))


if __name__ == "__main__":
    main()
