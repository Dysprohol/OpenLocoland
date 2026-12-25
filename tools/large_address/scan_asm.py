"""Capstone scan of Locoland.exe's .text for operations that treat a 32-bit value as signed
where the value looks like an address.

For every function (headers of re/c/*.c) the code is disassembled linearly and these sites
are collected:
  SIGNED  - jl/jge/jle/jg/js/jns, setl.., cmovl.. after a flag-setting instruction
  SAR     - sar on a register
  IDIV    - idiv (dividend edx:eax from cdq)
  FILD    - fild dword (signed int -> x87)
  TOPBIT  - and/test/or/xor/bt with 0x7fffffff / 0x80000000 / bt 31, shl/add r,r followed by jc
For each register operand the origin is looked for: its last definition in the preceding
instructions (call return -> callee name, load from memory, lea, constant) and whether
the register is dereferenced as a memory base near the site (before or after, until
redefined). Evidence classes:
  ALLOC  - value is the return of an allocator (crt_new/malloc/realloc/calloc/HeapAlloc/...)
  DEREF  - the same register (same value) is used as a memory base [reg+disp] in the window
  LEA    - value made by lea [reg+disp] / lea [reg+idx*s+disp] with a non-stack base
  IMMADDR- immediate in the image range 0x400000-0x700000 (an address constant)
  STKADDR- lea of a stack address (esp/ebp based)
Everything is written to asm_candidates.tsv (all sites, with evidence) and a summary.
"""
import bisect, collections, sys
from capstone import Cs, CS_ARCH_X86, CS_MODE_32, CS_OP_REG, CS_OP_MEM, CS_OP_IMM
from capstone import x86_const as X
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *

data, base, secs, chars = load_exe()
text = [s for s in secs if s["name"] == ".text"][0]
imp = imports()
fidx = FuncIndex()
md = Cs(CS_ARCH_X86, CS_MODE_32)
md.detail = True

ALLOC = {0x456b11: "crt_new", 0x456bb0: "crt_malloc", 0x456c3a: "crt_realloc", 0x456c5f: "crt_calloc",
         0x456d13: "crt_aligned_alloc", 0x456d88: "crt_heap_alloc", 0x459652: "_malloc", 0x459664: "__nh_malloc"}
ALLOC_IMP = {"HeapAlloc", "HeapReAlloc", "VirtualAlloc", "HeapCreate"}

SIGNED = {"jl", "jge", "jle", "jg", "js", "jns", "setl", "setge", "setle", "setg", "sets", "setns",
          "cmovl", "cmovge", "cmovle", "cmovg", "cmovs", "cmovns"}
NOFLAGS = {"mov", "lea", "push", "pop", "movzx", "movsx", "xchg", "nop", "not", "bswap", "call", "jmp",
           "fld", "fstp", "fst", "fild", "fistp", "fist", "fxch", "fmul", "fadd", "fsub", "fdiv", "fmulp",
           "faddp", "fsubp", "fdivp", "fsubr", "fsubrp", "fdivr", "fdivrp", "fldz", "fld1", "fchs", "fabs",
           "fsqrt", "fcos", "fsin", "fnstsw", "fnstcw", "fldcw", "wait", "fwait", "fcom", "fcomp", "fcompp",
           "ficom", "ficomp", "fucom", "fucomp", "fucompp", "cdq", "cwde", "cbw", "movsb", "movsd",
           "movsw", "stosb", "stosd", "stosw", "rep movsd", "rep movsb", "rep stosd", "rep stosb",
           "lodsb", "lodsd", "leave", "fild", "fdecstp", "fincstp", "ffree", "fninit", "fnclex", "frndint",
           "fpatan", "fptan", "fyl2x", "f2xm1", "fscale", "fprem", "fxtract", "fldpi", "fldl2e", "fldln2",
           "fldlg2", "fldl2t", "fistp", "fisttp", "fiadd", "fimul", "fisub", "fidiv", "fisubr", "fidivr"}
FLAGSET = {"cmp", "test", "sub", "add", "and", "or", "xor", "inc", "dec", "neg", "sbb", "adc", "shl",
           "shr", "sar", "imul", "bt", "sahf", "popfd", "scasb", "cmpsb", "repe cmpsb", "repne scasb",
           "rol", "ror", "mul", "div", "idiv", "bsf", "bsr", "fcomi", "fcomip", "fucomi", "fucomip"}

RN = lambda r: md.reg_name(r) if r else ""
FULL = {}
for full, subs in {"eax": ("eax", "ax", "al", "ah"), "ebx": ("ebx", "bx", "bl", "bh"), "ecx": ("ecx", "cx", "cl", "ch"),
                   "edx": ("edx", "dx", "dl", "dh"), "esi": ("esi", "si"), "edi": ("edi", "di"),
                   "ebp": ("ebp", "bp"), "esp": ("esp", "sp")}.items():
    for s in subs:
        FULL[s] = full


def full(r):
    return FULL.get(r, r)


def writes(ins):
    try:
        _, w = ins.regs_access()
    except Exception:
        return set()
    s = {full(RN(r)) for r in w}
    if ins.mnemonic == "call":
        s |= {"eax", "ecx", "edx"}
    return s


def target_name(ins):
    """Name of the callee of a direct or import call."""
    if ins.mnemonic != "call" or not ins.operands:
        return None
    op = ins.operands[0]
    if op.type == CS_OP_IMM:
        a = op.imm
        if a in ALLOC:
            return ALLOC[a]
        s, n = fidx.at(a)
        return n if s == a else "sub_%x" % a
    if op.type == CS_OP_MEM and op.mem.base == 0 and op.mem.index == 0:
        return imp.get(op.mem.disp & 0xffffffff, "[%x]" % (op.mem.disp & 0xffffffff))
    return "indirect"


def memstr(ins, op):
    m = op.mem
    p = []
    if m.base:
        p.append(RN(m.base))
    if m.index:
        p.append("%s*%d" % (RN(m.index), m.scale))
    if m.disp or not p:
        p.append("0x%x" % (m.disp & 0xffffffff))
    return "[" + "+".join(p) + "]"


def deref_regs(ins):
    """Registers used as a pointer base in this instruction's memory operands (not lea)."""
    out = set()
    if ins.mnemonic == "lea":
        return out
    for op in ins.operands:
        if op.type == CS_OP_MEM:
            m = op.mem
            if m.base and RN(m.base) not in ("esp", "ebp"):
                # [base+index*1] is ambiguous (which one is the pointer) - count only when no index
                if not m.index:
                    out.add(full(RN(m.base)))
                elif m.scale > 1:
                    out.add(full(RN(m.base)))
    # string instructions use esi/edi implicitly
    if ins.mnemonic.split()[-1] in ("movsb", "movsd", "movsw", "lodsb", "lodsd", "cmpsb"):
        out |= {"esi", "edi"} if "lods" not in ins.mnemonic else {"esi"}
    if ins.mnemonic.split()[-1] in ("stosb", "stosd", "stosw", "scasb"):
        out.add("edi")
    return out


def origin(insns, i, reg, depth=0):
    """Find the definition of reg before index i (linear, <= 40 insns). Returns (kind, text, defidx)."""
    j = i - 1
    while j >= 0 and i - j <= 40:
        ins = insns[j]
        if ins.mnemonic in ("ret", "jmp") and j != i - 1:
            return ("block", "", j)
        if reg in writes(ins):
            mn = ins.mnemonic
            ops = ins.operands
            if mn == "call":
                if reg == "eax":
                    return ("call", target_name(ins), j)
                return ("clobber", "call", j)
            if mn in ("mov", "movzx", "movsx") and len(ops) == 2:
                s = ops[1]
                if s.type == CS_OP_IMM:
                    v = s.imm & 0xffffffff
                    return ("imm", "0x%x" % v, j)
                if s.type == CS_OP_MEM:
                    return ("load" + ("" if mn == "mov" else "_" + mn), memstr(ins, s), j)
                if s.type == CS_OP_REG:
                    if depth < 3:
                        k = origin(insns, j, full(RN(s.reg)), depth + 1)
                        return (k[0], k[1] + " (via %s)" % RN(s.reg), k[2])
                    return ("reg", RN(s.reg), j)
            if mn == "lea" and len(ops) == 2:
                m = ops[1].mem
                if m.base and RN(m.base) in ("esp", "ebp"):
                    return ("stkaddr", memstr(ins, ops[1]), j)
                return ("lea", memstr(ins, ops[1]), j)
            if mn == "pop":
                return ("pop", "", j)
            if mn == "xor" and len(ops) == 2 and ops[0].type == ops[1].type == CS_OP_REG and ops[0].reg == ops[1].reg:
                return ("imm", "0", j)
            return ("arith", ins.mnemonic + " " + ins.op_str, j)
        j -= 1
    return ("unknown", "", j)


def deref_evidence(insns, i, reg, defidx, tgt_index=None):
    """Is reg dereferenced as a base between its definition and i, or after i until it is rewritten?"""
    hits = []
    for j in range(max(defidx + 1, 0), i):
        if reg in deref_regs(insns[j]):
            hits.append(insns[j].address)
    for start in [i] + ([tgt_index] if tgt_index is not None else []):
        j = start
        n = 0
        while j < len(insns) and n < 40:
            ins = insns[j]
            if j != i and reg in deref_regs(ins):
                hits.append(ins.address)
            if j != i and reg in writes(ins):
                break
            if ins.mnemonic in ("ret", "jmp"):
                break
            j += 1
            n += 1
    return hits


def setter_index(insns, i, targets):
    j = i - 1
    while j >= 0 and i - j <= 12:
        ins = insns[j]
        mn = ins.mnemonic
        if mn in FLAGSET or mn.startswith("set") is False and mn in FLAGSET:
            return j
        if mn in FLAGSET:
            return j
        if mn.startswith("j") or mn.startswith("set") or mn.startswith("cmov"):
            # a previous conditional uses the same flags; keep going back
            j -= 1
            continue
        if mn in NOFLAGS or mn.startswith("f") or mn.startswith("rep") or mn.startswith("mov"):
            j -= 1
            continue
        return j
    return None


def classify(kind, text, derefs, mn=None):
    ev = []
    if kind == "call" and (text in ALLOC.values() or text in ALLOC_IMP):
        ev.append("ALLOC")
    if derefs:
        ev.append("DEREF")
    if kind == "lea":
        ev.append("LEA")
    if kind == "stkaddr":
        ev.append("STKADDR")
    if kind == "imm":
        try:
            v = int(text.split()[0], 16)
            if 0x400000 <= v < 0x700000:
                ev.append("IMMADDR")
        except ValueError:
            pass
    return ev


def main():
    rows = []
    fl = fidx.fl
    tstart, tend = text["va"], text["va"] + text["vsize"]
    stats = collections.Counter()
    for k, (fa, fname) in enumerate(fl):
        if not (tstart <= fa < tend):
            continue
        if any(a <= fa < b for a, b in IGNORE):
            continue
        fe = fl[k + 1][0] if k + 1 < len(fl) else tend
        fe = min(fe, tend)
        code = data[fa - base: fe - base]
        insns = list(md.disasm(code, fa))
        addr2i = {ins.address: n for n, ins in enumerate(insns)}
        targets = set()
        for ins in insns:
            if ins.mnemonic.startswith("j") and ins.operands and ins.operands[0].type == CS_OP_IMM:
                targets.add(ins.operands[0].imm)
        for i, ins in enumerate(insns):
            mn = ins.mnemonic
            site = None
            if mn in SIGNED:
                stats["signed_total"] += 1
                si = setter_index(insns, i, targets)
                if si is None:
                    rows.append(dict(kind="SIGNED", addr=ins.address, func=fname, insn=f"{mn} {ins.op_str}",
                                     setter="?", ops="", ev="NOSETTER"))
                    continue
                st = insns[si]
                if st.mnemonic in ("fcomi", "fcomip", "fucomi", "fucomip", "sahf"):
                    stats["signed_float"] += 1
                    continue
                tgt = None
                if mn.startswith("j") and ins.operands and ins.operands[0].type == CS_OP_IMM:
                    tgt = addr2i.get(ins.operands[0].imm)
                evs, desc = [], []
                for n, op in enumerate(st.operands):
                    if op.type == CS_OP_REG:
                        r = full(RN(op.reg))
                        if r in ("esp", "ebp"):
                            continue
                        kind, txt, di = origin(insns, si, r)
                        d = deref_evidence(insns, si, r, di, tgt)
                        ev = classify(kind, txt, d)
                        evs += ev
                        desc.append(f"{RN(op.reg)}<={kind}:{txt}" + (f" deref@{','.join('%x' % h for h in d[:3])}" if d else ""))
                    elif op.type == CS_OP_MEM:
                        ms = memstr(st, op)
                        # memory value: is it loaded into a register later and dereferenced?
                        hit = []
                        for j in range(si + 1, min(len(insns), si + 30)):
                            x = insns[j]
                            if x.mnemonic == "mov" and len(x.operands) == 2 and x.operands[1].type == CS_OP_MEM \
                                    and memstr(x, x.operands[1]) == ms and x.operands[0].type == CS_OP_REG:
                                r = full(RN(x.operands[0].reg))
                                dd = deref_evidence(insns, j + 1, r, j)
                                if dd:
                                    hit.append(dd[0])
                                    break
                        if hit:
                            evs.append("DEREF")
                        desc.append(f"{ms}" + (f" deref@{hit[0]:x}" if hit else ""))
                    elif op.type == CS_OP_IMM:
                        v = op.imm & 0xffffffff
                        desc.append("0x%x" % v)
                        if 0x400000 <= v < 0x700000:
                            evs.append("IMMADDR")
                rows.append(dict(kind="SIGNED", addr=ins.address, func=fname, insn=f"{mn} {ins.op_str}",
                                 setter=f"{st.address:x}: {st.mnemonic} {st.op_str}", ops=" | ".join(desc),
                                 ev=",".join(sorted(set(evs)))))
            elif mn in ("sar", "idiv", "fild", "and", "test", "or", "xor", "bt", "btr", "bts", "shl", "add") :
                if mn in ("sar", "idiv"):
                    stats[mn] += 1
                    r = None
                    if mn == "sar" and ins.operands[0].type == CS_OP_REG:
                        r = full(RN(ins.operands[0].reg))
                    if mn == "idiv":
                        r = "eax"
                    if r:
                        kind, txt, di = origin(insns, i, r)
                        if mn == "idiv" and kind == "arith" and txt.startswith("cdq"):
                            kind, txt, di = origin(insns, di, r)
                        d = deref_evidence(insns, i, r, di)
                        ev = classify(kind, txt, d)
                        rows.append(dict(kind=mn.upper(), addr=ins.address, func=fname, insn=f"{mn} {ins.op_str}",
                                         setter="", ops=f"{r}<={kind}:{txt}" + (f" deref@{d[0]:x}" if d else ""),
                                         ev=",".join(ev)))
                    else:
                        rows.append(dict(kind=mn.upper(), addr=ins.address, func=fname, insn=f"{mn} {ins.op_str}",
                                         setter="", ops="mem", ev=""))
                elif mn == "fild":
                    if ins.operands and ins.operands[0].size == 4:
                        stats["fild32"] += 1
                        op = ins.operands[0]
                        ms = memstr(ins, op)
                        # what was stored there last?
                        src = ""
                        ev = []
                        for j in range(i - 1, max(-1, i - 25), -1):
                            x = insns[j]
                            if x.mnemonic == "mov" and len(x.operands) == 2 and x.operands[0].type == CS_OP_MEM \
                                    and memstr(x, x.operands[0]) == ms:
                                if x.operands[1].type == CS_OP_REG:
                                    r = full(RN(x.operands[1].reg))
                                    kind, txt, di = origin(insns, j, r)
                                    d = deref_evidence(insns, j, r, di)
                                    ev = classify(kind, txt, d)
                                    src = f"{r}<={kind}:{txt}" + (f" deref@{d[0]:x}" if d else "")
                                else:
                                    src = x.op_str
                                break
                            if x.mnemonic == "push" and ms.startswith("[esp") and x.operands[0].type == CS_OP_REG:
                                r = full(RN(x.operands[0].reg))
                                kind, txt, di = origin(insns, j, r)
                                d = deref_evidence(insns, j, r, di)
                                ev = classify(kind, txt, d)
                                src = f"push {r}<={kind}:{txt}" + (f" deref@{d[0]:x}" if d else "")
                                break
                        if not src:
                            # direct field read: is the same memory later loaded and dereferenced?
                            for j in range(i + 1, min(len(insns), i + 25)):
                                x = insns[j]
                                if x.mnemonic == "mov" and len(x.operands) == 2 and x.operands[1].type == CS_OP_MEM \
                                        and memstr(x, x.operands[1]) == ms and x.operands[0].type == CS_OP_REG:
                                    r = full(RN(x.operands[0].reg))
                                    if deref_evidence(insns, j + 1, r, j):
                                        ev = ["DEREF"]
                                        src = "same memory dereferenced later"
                                    break
                        rows.append(dict(kind="FILD", addr=ins.address, func=fname, insn=f"fild {ins.op_str}",
                                         setter="", ops=src or ms, ev=",".join(ev)))
                else:
                    # top bit tests / masks
                    imms = [op.imm & 0xffffffff for op in ins.operands if op.type == CS_OP_IMM]
                    hit = False
                    if mn in ("and", "test", "or", "xor") and any(v in (0x7fffffff, 0x80000000) for v in imms):
                        hit = True
                    if mn in ("bt", "btr", "bts") and 31 in imms:
                        hit = True
                    if mn in ("shl", "add") and i + 1 < len(insns) and insns[i + 1].mnemonic in ("jb", "jae", "jc", "jnc", "setb", "setae", "adc", "sbb", "rcl", "rcr"):
                        ops = ins.operands
                        if mn == "shl" and len(ops) == 2 and ops[1].type == CS_OP_IMM and ops[1].imm == 1:
                            hit = True
                        if mn == "add" and len(ops) == 2 and ops[0].type == ops[1].type == CS_OP_REG and ops[0].reg == ops[1].reg:
                            hit = True
                    if hit:
                        stats["topbit"] += 1
                        r = full(RN(ins.operands[0].reg)) if ins.operands[0].type == CS_OP_REG else None
                        ev, src = [], ""
                        if r:
                            kind, txt, di = origin(insns, i, r)
                            d = deref_evidence(insns, i, r, di)
                            ev = classify(kind, txt, d)
                            src = f"{r}<={kind}:{txt}" + (f" deref@{d[0]:x}" if d else "")
                        else:
                            src = memstr(ins, ins.operands[0])
                        rows.append(dict(kind="TOPBIT", addr=ins.address, func=fname, insn=f"{mn} {ins.op_str}",
                                         setter="", ops=src, ev=",".join(ev)))
    with open(os.path.join(OUT, "asm_candidates.tsv"), "w", encoding="utf-8") as f:
        f.write("kind\taddr\tfunc\tinsn\tsetter\toperands\tevidence\n")
        for r in rows:
            f.write(f"{r['kind']}\t{r['addr']:x}\t{r['func']}\t{r['insn']}\t{r['setter']}\t{r['ops']}\t{r['ev']}\n")
    c = collections.Counter((r["kind"], bool(r["ev"]) and r["ev"] != "NOSETTER") for r in rows)
    ce = collections.Counter()
    for r in rows:
        for e in (r["ev"].split(",") if r["ev"] else ["none"]):
            ce[(r["kind"], e)] += 1
    print("stats", dict(stats))
    print("rows by kind/has-evidence", dict(c))
    print("evidence", dict(ce))


if __name__ == "__main__":
    main()
