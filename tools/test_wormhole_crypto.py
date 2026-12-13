"""Runs src/LocoFix's wormhole cryptography (cpace.h, secretbox.h, sha256.h's HKDF) with random values against other
implementations: secretbox and HKDF against the Python libraries the `wormhole` tool itself runs on, CPace against
the one written here from the draft (draft-irtf-cfrg-cpace-21: hashlib's SHA-512, Python's integers for the field,
RFC 7748's ladder as the RFC writes it), which first checks itself on the draft's vectors:

    g++ -std=c++17 -O2 tools/test_wormhole_crypto.cpp -o build/test_wormhole_crypto
    python tools/test_wormhole_crypto.py build/test_wormhole_crypto

Needs `pip install pynacl cryptography` (both come with magic-wormhole). The program's own run, without arguments,
checks fixed vectors and needs none of this.
"""
import binascii
import hashlib
import os
import subprocess
import sys

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from nacl.secret import SecretBox

APPID = "github.com/Dysprohol/OpenLocoland/multiplayer"


def hx(b):
    return binascii.hexlify(bytes(b)).decode()


# CPace, CPACE-X25519-SHA512, the ordered transcript; nothing shared with cpace.h but the draft.
P = 2 ** 255 - 19
A = 486662


def leb128(n):
    out = bytearray()
    while True:
        b = n & 127
        n >>= 7
        out.append(b | 128 if n else b)
        if not n:
            return bytes(out)


def lv_cat(*parts):
    return b"".join(leb128(len(p)) + p for p in parts)


def elligator2(r):
    v = -A * pow(1 + 2 * r * r, P - 2, P) % P
    e = pow(v * v * v + A * v * v + v, (P - 1) // 2, P)
    return v if e == 1 else (-v - A) % P


def field_element(prs, ci, sid):
    zpad = max(0, 128 - 1 - len(lv_cat(prs)) - len(lv_cat(b"CPace255")))
    h = hashlib.sha512(lv_cat(b"CPace255", prs, bytes(zpad), ci, sid)).digest()[:32]
    return int.from_bytes(h, "little") & (2 ** 255 - 1)


def generator(prs, ci, sid):
    return elligator2(field_element(prs, ci, sid)).to_bytes(32, "little")


def x25519(k, u):
    k = bytearray(k)
    k[0] &= 248
    k[31] = (k[31] & 127) | 64
    k = int.from_bytes(k, "little")
    x1 = int.from_bytes(u, "little") & (2 ** 255 - 1)
    x2, z2, x3, z3, swap = 1, 0, x1, 1, 0
    for t in reversed(range(255)):
        kt = (k >> t) & 1
        if swap ^ kt:
            x2, x3, z2, z3 = x3, x2, z3, z2
        swap = kt
        a, b, c, d = (x2 + z2) % P, (x2 - z2) % P, (x3 + z3) % P, (x3 - z3) % P
        aa, bb, da, cb = a * a % P, b * b % P, d * a % P, c * b % P
        e = (aa - bb) % P
        x3, z3 = (da + cb) ** 2 % P, x1 * (da - cb) ** 2 % P
        x2, z2 = aa * bb % P, e * (aa + 121665 * e) % P
    if swap:
        x2, z2 = x3, z3
    return (x2 * pow(z2, P - 2, P) % P).to_bytes(32, "little")


def isk(sid, k, ya, ada, yb, adb):
    a, b = lv_cat(ya, ada), lv_cat(yb, adb)
    return hashlib.sha512(lv_cat(b"CPace255_ISK", sid, k) + b"oc" + (a + b if a > b else b + a)).digest()


def cpace_self_test():
    un = binascii.unhexlify
    ci, sid = b"\x0bA_initiator\x0bB_responder", un("7e4b4791d6a8ef019b936c79fb7f2c57")
    g = generator(b"Password", ci, sid)
    ya = x25519(un("21b4f4bd9e64ed355c3eb676a28ebedaf6d8f17bdc365995b319097153044080"), g)
    yb = x25519(un("848b0779ff415f0af4ea14df9dd1d3c29ac41d836c7808896c4eba19c51ac40a"), g)
    k = x25519(un("21b4f4bd9e64ed355c3eb676a28ebedaf6d8f17bdc365995b319097153044080"), yb)
    return (hx(g) == "d04bf6d41f6a289632a2e929fa29bebd51092512a7829fdde7d314b62f05a73f"
            and hx(ya) == "1d13c89278cdadd826f6d8d7f887701430f8380ddc17611cdd6dc989ce0c9f32"
            and hx(yb) == "248cccf6d5cdc3646f0ad593f9e6cef4e69d4945f8372e623512ecea32185623"
            and hx(k) == "5b067effbdc0b2a0e1d907b21ebb25cfedb96a852179a847c37e43ee71322c6b"
            and hx(isk(sid, k, ya, b"ADa", yb, b"ADb")) == "eef745e2f6e7ae2b1a1e53da340e777167a07fe150436648c51fb199c11f3cbabfc683a2b48e1af5881940dc398d375c"
                                                           "95e6b4ae9948a45b8770de0656382be4")


def main(program):
    def run(*args):
        return subprocess.run([program, *args], capture_output=True, text=True, check=True).stdout.split()

    bad = 0

    def check(ok, what):
        nonlocal bad
        if not ok:
            bad += 1
            print("FAIL", what)

    check(cpace_self_test(), "the CPace written here, on the draft's vectors")
    squares = 0
    for i in range(200):   # a key agreed with the CPace written here, and not agreed on another password
        password = "%d/K3XM/9TQ4/H7WB" % i if i % 3 else hx(os.urandom(1 + i))
        random, theirs = os.urandom(32), os.urandom(32)
        sid = os.urandom(32) if i % 5 else os.urandom(i)   # two nonces; now and then none or of another length
        g = generator(password.encode(), APPID.encode(), sid)
        r = field_element(password.encode(), APPID.encode(), sid)
        squares += int.from_bytes(g, "little") == -A * pow(1 + 2 * r * r, P - 2, P) % P   # the map's first branch
        mine = binascii.unhexlify(run("cpace", password, APPID, hx(sid), hx(random))[0])
        check(mine == x25519(random, g), "cpace message %d" % i)
        message = x25519(theirs, g)
        key = isk(sid, x25519(theirs, mine), mine, b"", message, b"")[:32]
        check(run("cpace", password, APPID, hx(sid), hx(random), hx(message))[1] == hx(key), "cpace key %d" % i)
        message = x25519(theirs, generator(b"another", APPID.encode(), sid))
        key = isk(sid, x25519(theirs, mine), mine, b"", message, b"")[:32]
        check(run("cpace", password, APPID, hx(sid), hx(random), hx(message))[1] != hx(key), "cpace wrong password %d" % i)
        message = x25519(theirs, generator(password.encode(), APPID.encode(), sid + b"x"))
        key = isk(sid + b"x", x25519(theirs, mine), mine, b"", message, b"")[:32]
        check(run("cpace", password, APPID, hx(sid), hx(random), hx(message))[1] != hx(key), "cpace another session %d" % i)
    check(40 < squares < 160, "both branches of the map were taken (%d of 200 the first)" % squares)

    for n in [0, 1, 15, 16, 17, 31, 32, 33, 63, 64, 65, 127, 128, 129, 1000, 5000]:   # PyNaCl's boxes
        key, nonce, message = os.urandom(32), os.urandom(24), os.urandom(n)
        box = bytes(SecretBox(key).encrypt(message, nonce))
        check(run("seal", hx(key), hx(nonce), hx(message)) == [hx(box)], "seal %d" % n)
        check(run("open", hx(key), hx(box)) == ([hx(message)] if n else []), "open %d" % n)
        spoiled = bytearray(box)
        spoiled[-1] ^= 1
        check(run("open", hx(key), hx(spoiled)) == ["BAD"], "a changed box %d" % n)

    for key_n, salt_n, info_n, n in [(32, 0, 10, 32), (5, 0, 9, 48), (32, 16, 0, 64), (100, 80, 50, 255), (32, 0, 79, 32)]:
        key, salt, info = os.urandom(key_n), os.urandom(salt_n), os.urandom(info_n)
        want = HKDF(hashes.SHA256(), n, salt if salt_n else None, info).derive(key)
        check(run("hkdf", hx(key), hx(salt), hx(info), str(n)) == [hx(want)], "hkdf %d %d %d %d" % (key_n, salt_n, info_n, n))

    print("%d FAILED" % bad if bad else "all passed")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1]))
