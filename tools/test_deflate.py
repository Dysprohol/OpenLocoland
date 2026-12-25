r"""The map exchange's zip writer (src/LocoFix/zip_write.cpp: File > Export map) against two readers: the game's own
(zip_read.cpp's inflate, in the program tools/test_deflate.cpp) and Python's zlib and zipfile as a judge that shares no
code with it. A wrong package loses a player's map, so every stream must give its bytes back to both, byte for byte.

    python tools\test_deflate.py [--work <folder>] [--keep]

Cases: empty, one to four bytes, zeros and random bytes around the limits of a block (16384 symbols) and of a stored
block (65535 bytes), small alphabets, repeats of every period from 1 to 300, a match at every distance from 1 to 32768
and of every length from 3 to 258 (both read out of the stream by a decoder of its own here, so the cases do reach every
code), matches at the window's edge and just past it, 3000 random cases of fixed seeds, and a 4096 x 3072 stand-in of a
map's ground picture (about 50 MB), whose stream must be at most 5 % larger than zlib's level 6. Then a zip of a few of
them: Python's zipfile reads every file back (testzip), and the CRC-32 and sizes of each local header and of the
directory are those of the file.

The program is built into build\tests\ (tools/build_test_program.py); the cases go to build\tests\deflate (or --work),
removed afterwards unless --keep. Exits with 1 when anything differs.
"""
import argparse
import math
import os
import random
import shutil
import struct
import subprocess
import sys
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
failures = []


def fail(text):
    failures.append(text)
    print("FAIL " + text)


def build():
    r = subprocess.run([sys.executable, os.path.join(HERE, "build_test_program.py"), os.path.join(HERE, "test_deflate.cpp")],
                       capture_output=True, text=True)
    if r.returncode:
        sys.exit("test_deflate.cpp did not build:\n" + r.stdout + r.stderr)
    return os.path.join(REPO, "build", "tests", "test_deflate.exe")


def run(exe, *args):
    r = subprocess.run([exe, *map(str, args)], capture_output=True, text=True)
    print("  " + r.stdout.strip().replace("\n", "\n  "))
    if r.returncode:
        fail(f"test_deflate {args[0]} exited with {r.returncode}")
    return r.stdout


def zlib_inflate(stream):
    """The stream unpacked by zlib, or None when zlib finds it wrong, unfinished or followed by more bytes."""
    d = zlib.decompressobj(-15)
    try:
        out = d.decompress(stream) + d.flush()
    except zlib.error:
        return None
    return out if d.eof and not d.unused_data else None


# ---- a decoder of its own, for what the streams hold (the lengths and distances they use) ----

LBASE = [3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258]
LEXTRA = [0] * 8 + [1] * 4 + [2] * 4 + [3] * 4 + [4] * 4 + [5] * 4 + [0]
DBASE = [1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145,
         8193, 12289, 16385, 24577]
DEXTRA = [0, 0, 0, 0] + [k // 2 for k in range(2, 28)]


def matches(stream):
    """The (length, distance, where it begins in the output) of every match of a deflate stream, and the kinds of its blocks."""
    data = stream + bytes(4)
    pos = 0

    def bits(n):   # n <= 16
        nonlocal pos
        v = (int.from_bytes(data[pos >> 3:(pos >> 3) + 4], "little") >> (pos & 7)) & ((1 << n) - 1)
        pos += n
        return v

    def table(lengths):
        count = [0] * 16
        for l in lengths:
            count[l] += 1
        count[0] = 0
        code, nxt = 0, [0] * 16
        for b in range(1, 16):
            code = (code + count[b - 1]) << 1
            nxt[b] = code
        t = {}
        for s, l in enumerate(lengths):
            if l:
                t[(l, nxt[l])] = s
                nxt[l] += 1
        return t

    def sym(t):
        code = 0
        for l in range(1, 16):
            code = code << 1 | bits(1)
            if (l, code) in t:
                return t[(l, code)]
        raise ValueError("a code no table holds")

    fixed = (table([8] * 144 + [9] * 112 + [7] * 24 + [8] * 8), table([5] * 30))
    found, kinds, at = [], [], 0
    last = 0
    while not last:
        last, kind = bits(1), bits(2)
        kinds.append(kind)
        if kind == 0:
            pos = (pos + 7) // 8 * 8
            n = bits(16)
            bits(16)
            pos += 8 * n
            at += n
            continue
        if kind == 1:
            lit, dist = fixed
        else:
            hlit, hdist, hclen = bits(5) + 257, bits(5) + 1, bits(4) + 4
            order = [16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15]
            cl = [0] * 19
            for k in range(hclen):
                cl[order[k]] = bits(3)
            ct, lengths = table(cl), []
            while len(lengths) < hlit + hdist:
                s = sym(ct)
                if s < 16:
                    lengths.append(s)
                elif s == 16:
                    lengths += [lengths[-1]] * (3 + bits(2))
                elif s == 17:
                    lengths += [0] * (3 + bits(3))
                else:
                    lengths += [0] * (11 + bits(7))
            lit, dist = table(lengths[:hlit]), table(lengths[hlit:])
        while True:
            s = sym(lit)
            if s < 256:
                at += 1
                continue
            if s == 256:
                break
            k = s - 257
            length = LBASE[k] + bits(LEXTRA[k])
            d = sym(dist)
            found.append((length, DBASE[d] + bits(DEXTRA[d]), at))
            at += length
    return found, kinds


# ---- the cases ----

def copy(buf, dist, n):
    """n bytes from dist back appended to buf, overlapping as deflate's copy does."""
    src = buf[len(buf) - dist:len(buf) - dist + n]
    if dist < n:
        src = (src * (n // dist + 1))[:n]
    buf += src


def every_distance(rng):
    """A match of 8 bytes at each distance 1 .. 32768, between them fresh random bytes: a fresh byte more while the 8
    bytes also stand nearer, and the byte after the copy one that follows them nowhere in the window - so the one longest
    match is the copy at that distance."""
    buf = bytearray(rng.randbytes(32768 + 16))
    for d in range(1, 32769):
        while d > 8:
            src = bytes(buf[len(buf) - d:len(buf) - d + 8])
            if buf.find(src, len(buf) - d + 1) >= 0:   # nearer too: one more byte
                buf.append(rng.randrange(256))
                continue
            if not lone_before(rng, buf, src):   # the byte before the copy starts no longer match elsewhere
                buf.append(rng.randrange(256))
                continue
            if buf.find(src, len(buf) - d + 1) < 0:
                break
        copy(buf, d, 8)
        nine = bytearray(buf[-8:] + b"\0")
        for nine[8] in rng.sample(range(256), 256):
            if buf.find(nine, max(0, len(buf) - 8 - 32768)) < 0:
                break
        buf += nine[8:] + rng.randbytes(7)
    return bytes(buf)


def lone_before(rng, buf, src):
    """The last byte of buf set to one that stands before src nowhere in the window (False: no such byte)."""
    for v in rng.sample(range(256), 256):
        buf[-1] = v
        if buf.find(bytes([v]) + src, max(0, len(buf) - 1 - 32768)) < 0:
            return True
    return False


def every_length(rng):
    """A match of each length 3 .. 258, near, then a byte that ends it."""
    buf = bytearray(rng.randbytes(600))
    for n in range(3, 259):
        src = bytes(buf[len(buf) - 300:len(buf) - 300 + n])
        while not lone_before(rng, buf, src[:8]):
            buf.append(rng.randrange(256))
            src = bytes(buf[len(buf) - 300:len(buf) - 300 + n])
        buf += src
        nxt = rng.randrange(256)
        while nxt == buf[len(buf) - 300]:   # the byte after the copy differs from the source's next one
            nxt = rng.randrange(256)
        buf.append(nxt)
        buf += rng.randbytes(40)
    return bytes(buf)


def window_edge(rng, dist):
    r = bytearray(rng.randbytes(dist + 300))
    copy(r, dist, 258)
    return bytes(r)


def random_case(seed):
    rng = random.Random(seed)
    size = int(math.exp(rng.uniform(0, math.log(70000))))
    kind = rng.randrange(5)
    if kind == 0:
        return rng.randbytes(size)
    if kind == 1:
        alphabet = rng.randbytes(rng.choice((1, 2, 3, 4, 16)))
        return bytes(rng.choice(alphabet) for _ in range(size))
    if kind == 2:
        return bytes([rng.randrange(256)]) * size
    buf = bytearray()
    far = 40000 if kind == 3 else 300
    while len(buf) < size:
        if buf and rng.random() < 0.6:
            dist = rng.randint(1, min(len(buf), far))
            copy(buf, dist, rng.randint(1, 300))
        else:
            buf += rng.randbytes(rng.randint(1, 40))
    return bytes(buf[:size])


def cases():
    rng = random.Random(648)
    yield "empty", b""
    for b in (0, 1, 255):
        yield f"one byte {b}", bytes([b])
    yield "two bytes", b"ab"
    yield "three bytes", b"aaa"
    yield "four bytes", b"aaaa"
    for n in (1, 2, 3, 4, 5, 257, 258, 259, 260, 1000, 65535, 65536, 65537, 1 << 20, 16384 * 258 - 1, 16384 * 258,
              16384 * 258 + 1, 5 << 20):
        yield f"zeros {n}", bytes(n)
    for n in (16383, 16384, 16385, 32767, 32768, 32769, 65534, 65535, 65536, 65537, 131070, 131071, 131072, 200000):
        yield f"random {n}", rng.randbytes(n)
    yield "random, zeros, random, text", rng.randbytes(40000) + bytes(100000) + rng.randbytes(70000) + b"the map's ground " * 3000
    for letters in (2, 4, 16):
        yield f"{letters} letters", bytes(rng.randrange(letters) + 97 for _ in range(100000))
    for period in range(1, 301):
        unit = rng.randbytes(period)
        yield f"period {period}", (unit * (1200 // period + 1))[:1200]
    yield "every distance", every_distance(rng)
    yield "every length", every_length(rng)
    for dist in (32767, 32768, 32769, 40000):
        yield f"258 bytes at distance {dist}", window_edge(rng, dist)
    for k in range(3000):
        yield f"random case {k}", random_case(648000 + k)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--work", default=os.path.join(REPO, "build", "tests", "deflate"))
    ap.add_argument("--keep", action="store_true")
    a = ap.parse_args()
    exe = build()
    os.makedirs(a.work, exist_ok=True)
    try:
        test(exe, a.work)
    finally:
        if not a.keep:
            shutil.rmtree(a.work, ignore_errors=True)
    print(f"{len(failures)} failed" if failures else "all passed")
    return 1 if failures else 0


def test(exe, work):
    names, inputs = [], []
    for name, data in cases():
        names.append(name)
        inputs.append(data)
    with open(os.path.join(work, "cases.bin"), "wb") as f:
        for d in inputs:
            f.write(struct.pack("<I", len(d)) + d)
    print(f"{len(inputs)} cases, {sum(map(len, inputs))} bytes: deflated, inflated by zip_read.cpp")
    run(exe, "stream", os.path.join(work, "cases.bin"), os.path.join(work, "streams.bin"))
    raw = open(os.path.join(work, "streams.bin"), "rb").read()
    streams, at = [], 0
    while at + 4 <= len(raw):
        n = struct.unpack_from("<I", raw, at)[0]
        streams.append(raw[at + 4:at + 4 + n])
        at += 4 + n
    if len(streams) != len(inputs):
        fail(f"{len(streams)} streams for {len(inputs)} cases")
    print("judged by zlib")
    for name, data, s in zip(names, inputs, streams):
        if zlib_inflate(s) != data:
            fail(f"{name}: zlib does not give it back")
    kinds = {0: 0, 1: 0, 2: 0}
    for name, data, s in zip(names, inputs, streams):
        if len(data) <= 2000 or name in ("every distance", "every length", "random, zeros, random, text", "random 200000"):
            found, k = matches(s)
            for x in k:
                kinds[x] += 1
            if name == "every distance":
                missing = set(range(1, 32769)) - {d for n, d, _ in found}
                if missing:
                    fail(f"every distance: no match at {len(missing)} distances, e.g. {sorted(missing)[:10]}")
                else:
                    print("  a match at every distance 1 .. 32768")
            if name == "every length":
                missing = set(range(3, 259)) - {n for n, d, _ in found}
                if missing:
                    fail(f"every length: no match of {len(missing)} lengths, e.g. {sorted(missing)[:10]}")
                else:
                    print("  a match of every length 3 .. 258")
    for name, s in zip(names, streams):
        if name.startswith("258 bytes at distance"):
            dists = {d for n, d, _ in matches(s)[0]}
            far = int(name.split()[-1])
            if any(d > 32768 for d in dists):
                fail(f"{name}: a distance past the window")
            if far <= 32768 and far not in dists:
                fail(f"{name}: the match at the window's edge not used")
    print(f"  blocks seen: {kinds[0]} stored, {kinds[1]} fixed, {kinds[2]} dynamic")
    if not all(kinds.values()):
        fail("not every kind of block was written")

    # a stand-in of a 4096 x 3072 map's ground picture
    pic, packed = os.path.join(work, "picture.bin"), os.path.join(work, "picture.deflate")
    run(exe, "picture", pic, 4096, 3072, 648)
    data = open(pic, "rb").read()
    out = run(exe, "file", pic, packed)
    ours = open(packed, "rb").read()
    if zlib_inflate(ours) != data:
        fail("the picture: zlib does not give it back")
    c = zlib.compressobj(6, zlib.DEFLATED, -15)
    level6 = len(c.compress(data) + c.flush())
    print(f"  the picture: {len(data)} bytes, ours {len(ours)}, zlib level 6 {level6} ({100.0 * len(ours) / level6:.1f} %)")
    if len(ours) > level6 * 1.05:
        fail("the picture: more than 5 % over zlib's level 6")

    # a zip of a few of them
    files = [("m/m.map", b"MAP " + bytes(300)), ("m/empty.txt", b""), ("m/one.txt", b"x"),
             ("m/m.vid", data[:3 << 20]), ("m/noise.bin", random.Random(5).randbytes(70000)),
             ("m/mods/x/scripts/a.lgc", b"// a script\r\n" * 200)]
    args = []
    for k, (name, d) in enumerate(files):
        p = os.path.join(work, f"file{k}")
        open(p, "wb").write(d)
        args += [name, p]
    z = os.path.join(work, "package.zip")
    run(exe, "zip", z, *args)
    with zipfile.ZipFile(z) as zf:
        bad = zf.testzip()
        if bad:
            fail(f"zipfile: {bad} is damaged")
        infos = zf.infolist()
        if [i.filename for i in infos] != [n for n, _ in files]:
            fail("zipfile: other names or order")
        blob = open(z, "rb").read()
        for i, (name, d) in zip(infos, files):
            if zf.read(i) != d:
                fail(f"zipfile: {name} read back different")
            if i.CRC != zlib.crc32(d) or i.file_size != len(d):
                fail(f"{name}: the directory's CRC or size wrong")
            sig, _, _, method, _, _, crc, csize, usize, nlen, xlen = struct.unpack_from("<IHHHHHIIIHH", blob, i.header_offset)
            if (sig, method, crc, csize, usize) != (0x04034b50, i.compress_type, i.CRC, i.compress_size, i.file_size):
                fail(f"{name}: the local header differs from the directory")
            if i.compress_type == zipfile.ZIP_DEFLATED and i.compress_size >= i.file_size:
                fail(f"{name}: deflated larger than stored")
        methods = {n: i.compress_type for n, i in zip([n for n, _ in files], infos)}
        if methods["m/noise.bin"] != zipfile.ZIP_STORED or methods["m/m.vid"] != zipfile.ZIP_DEFLATED:
            fail("the random file not stored or the picture not deflated")
        print(f"  zipfile read the {len(infos)} files back: CRC-32 and sizes right in both headers")


if __name__ == "__main__":
    sys.exit(main())
