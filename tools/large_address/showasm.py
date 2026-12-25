"""Print the disassembly around addresses: dis.py addr[:before[:after]] ...  (function-aligned start)."""
import sys
import os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import *
from capstone import Cs, CS_ARCH_X86, CS_MODE_32

data, base, secs, chars = load_exe()
fidx = FuncIndex()
imp = imports()
md = Cs(CS_ARCH_X86, CS_MODE_32)
for arg in sys.argv[1:]:
    p = arg.split(":")
    a = int(p[0], 16)
    before = int(p[1]) if len(p) > 1 else 15
    after = int(p[2]) if len(p) > 2 else 10
    fs, fn = fidx.at(a)
    k = fidx.starts.index(fs)
    fe = fidx.starts[k + 1] if k + 1 < len(fidx.starts) else fs + 0x1000
    ins = list(md.disasm(data[fs - base:fe - base], fs))
    idx = [n for n, x in enumerate(ins) if x.address == a]
    if not idx:
        print("not an instruction start", hex(a)); continue
    i = idx[0]
    print(f"=== {fn} @ {fs:x}  site {a:x}")
    for x in ins[max(0, i - before): i + after + 1]:
        extra = ""
        if x.mnemonic == "call":
            try:
                t = int(x.op_str, 16)
                s, n = fidx.at(t)
                extra = "  ; " + (n if s == t else "?")
            except ValueError:
                if "[0x" in x.op_str:
                    t = int(x.op_str.split("[0x")[1].rstrip("]"), 16)
                    extra = "  ; " + imp.get(t, "")
        print(("=> " if x.address == a else "   ") + f"{x.address:x}: {x.mnemonic} {x.op_str}{extra}")
