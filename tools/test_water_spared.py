r"""Test of the list of what does not drown: the scripts' WATER_Z_ARRAY and the editor's WATER_SPARED agree.

    python tools\test_water_spared.py

The drowning rule of gametact.lgc passes over the VIDs of WATER_Z_ARRAY (maps\script\constants.lgc); the game's copy
is changed by game/maps/script/constants.lgc.patch, and a language pack with its own constants.lgc
(lang/<code>/game/scripts/constants.lgc.patch) is read first, so it carries the list too. The editor's preview of the
rising water marks what will drown by src/LocoFix/water_spared.h. Checked: every patch that sets WATER_Z_ARRAY sets the
same numbers as WATER_SPARED, in any order; the game's patch and every pack's real patch (one with a hunk; the
template's placeholder has none) set it. Exits with 1 when a check fails.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)


def numbers(text):
    return sorted(int(n) for n in re.findall(r"\d+", text) if int(n) != 0)


def main():
    with open(os.path.join(REPO, "src", "LocoFix", "water_spared.h"), encoding="utf-8") as f:
        m = re.search(r"WATER_SPARED\[\]\s*=\s*\{([^}]*)\}", f.read())
    if not m:
        print("water_spared.h: no WATER_SPARED")
        return 1
    want = numbers(m.group(1))
    patches = [os.path.join(REPO, "game", "maps", "script", "constants.lgc.patch")]
    patches += sorted(glob.glob(os.path.join(REPO, "lang", "*", "game", "scripts", "constants.lgc.patch")))
    bad = 0
    seen = 0
    for p in patches:
        with open(p, "rb") as f:
            lines = [l.decode("latin-1") for l in f.read().split(b"\n")]
        added = [l for l in lines if l.startswith("+int WATER_Z_ARRAY[]")]
        rel = os.path.relpath(p, REPO)
        if not added:
            # a real patch (a pack's own constants.lgc) without the list gives the game the original's list
            if p == patches[0] or any(l.startswith("@@") for l in lines):
                print("%s: does not set WATER_Z_ARRAY" % rel)
                bad += 1
            continue
        seen += 1
        got = numbers(added[-1].split("{", 1)[1].split("}", 1)[0])
        if got != want:
            print("%s: WATER_Z_ARRAY %s, water_spared.h %s" % (rel, got, want))
            bad += 1
    print("%d patch(es) set WATER_Z_ARRAY, %s: %s" % (seen, "FAILED" if bad else "the same as water_spared.h", want))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
