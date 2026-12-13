"""Runs src/LocoFix's wormhole cryptography (spake2.h, secretbox.h, sha256.h's HKDF) against the Python libraries the
`wormhole` tool itself runs on, with random values:

    g++ -std=c++17 -O2 tools/test_wormhole_crypto.cpp -o build/test_wormhole_crypto
    python tools/test_wormhole_crypto.py build/test_wormhole_crypto

Needs `pip install magic-wormhole` (spake2, PyNaCl, cryptography come with it). The program's own run, without
arguments, checks fixed vectors of the same libraries and needs none of this.
"""
import binascii
import os
import subprocess
import sys

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.kdf.hkdf import HKDF
from nacl.secret import SecretBox
from spake2 import SPAKE2_Symmetric

APPID = "github.com/Dysprohol/OpenLocoland/multiplayer"


def hx(b):
    return binascii.hexlify(bytes(b)).decode()


def main(program):
    def run(*args):
        return subprocess.run([program, *args], capture_output=True, text=True, check=True).stdout.split()

    bad = 0

    def check(ok, what):
        nonlocal bad
        if not ok:
            bad += 1
            print("FAIL", what)

    for i in range(60):   # a key agreed with python-spake2, and not agreed on another password
        password = "%d-crossover-clockwork" % i if i % 3 else hx(os.urandom(1 + i))
        random = hx(os.urandom(64))
        mine = run("spake", password, APPID, random)[0]
        theirs = SPAKE2_Symmetric(password.encode(), idSymmetric=APPID.encode())
        message = theirs.start()
        key = theirs.finish(binascii.unhexlify(mine))
        check(run("spake", password, APPID, random, hx(message))[1] == hx(key), "spake2 key %d" % i)
        other = SPAKE2_Symmetric(b"another", idSymmetric=APPID.encode())
        message = other.start()
        key = other.finish(binascii.unhexlify(mine))
        check(run("spake", password, APPID, random, hx(message))[1] != hx(key), "spake2 wrong password %d" % i)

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
