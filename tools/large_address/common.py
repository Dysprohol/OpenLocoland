r"""Shared helpers of the large-address audit's scanners (docs/dev/large-address.md), read-only over their inputs.

LARGE_ADDRESS_GAME  a built game folder (its Locoland.exe and maps\), default ..\Locoland beside the repository;
LARGE_ADDRESS_OUT   where the candidate lists go, default build\large-address-audit of the repository.
re\c (tools\decompile.py), re\symbols.csv and re\exe\imports.txt (tools\unpack.py) are read from the repository."""
import os, re, struct

SRC = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GAME = os.environ.get("LARGE_ADDRESS_GAME") or os.path.join(os.path.dirname(SRC), "Locoland")
EXE = os.path.join(GAME, "Locoland.exe")
MAPS = os.path.join(GAME, "maps")
CDIR = os.path.join(SRC, "re", "c")
SYMS = os.path.join(SRC, "re", "symbols.csv")
OUT = os.environ.get("LARGE_ADDRESS_OUT") or os.path.join(SRC, "build", "large-address-audit")
IMPORTS = os.path.join(SRC, "re", "exe", "imports.txt")
os.makedirs(OUT, exist_ok=True)

# patched areas of the candidate exe to ignore (loader stub; launcher dialog lives in .rsrc)
IGNORE = [(0x474830, 0x475000)]


def load_exe():
    data = open(EXE, "rb").read()
    pe = struct.unpack_from("<I", data, 0x3c)[0]
    nsec = struct.unpack_from("<H", data, pe + 6)[0]
    optsz = struct.unpack_from("<H", data, pe + 20)[0]
    chars = struct.unpack_from("<H", data, pe + 22)[0]
    base = struct.unpack_from("<I", data, pe + 24 + 28)[0]
    secs = []
    off = pe + 24 + optsz
    for i in range(nsec):
        name = data[off:off + 8].rstrip(b"\0").decode("latin1")
        vsize, va, rsize, rptr = struct.unpack_from("<IIII", data, off + 8)
        secs.append(dict(name=name, va=base + va, vsize=vsize, rsize=rsize, rptr=rptr))
        off += 40
    return data, base, secs, chars


def functions():
    """(start, name) for every function header of the decompiled C, sorted."""
    fl = []
    for fn in sorted(os.listdir(CDIR)):
        if not fn.endswith(".c"):
            continue
        for line in open(os.path.join(CDIR, fn), encoding="utf-8", errors="replace"):
            m = re.match(r"// ---- (\S+) @ 0x([0-9a-f]+)", line)
            if m:
                fl.append((int(m.group(2), 16), m.group(1)))
    fl.sort()
    return fl


def symbols():
    d = {}
    for line in open(SYMS, encoding="utf-8", errors="replace"):
        if line.startswith("#") or ";" not in line:
            continue
        p = line.rstrip("\n").split(";", 3)
        if len(p) < 3:
            continue
        try:
            a = int(p[0], 16)
        except ValueError:
            continue
        d.setdefault(a, []).append((p[1], p[2], p[3] if len(p) > 3 else ""))
    return d


def imports():
    d = {}
    for line in open(IMPORTS, encoding="utf-8"):
        m = re.match(r"(0x[0-9a-f]+)\s+(\S+)", line.strip())
        if m:
            d[int(m.group(1), 16)] = m.group(2).split("!")[-1]
    return d


class FuncIndex:
    def __init__(self):
        self.fl = functions()
        self.starts = [a for a, _ in self.fl]

    def at(self, addr):
        import bisect
        i = bisect.bisect_right(self.starts, addr) - 1
        if i < 0:
            return (0, "?")
        return self.fl[i]
