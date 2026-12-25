r"""Tests the packs' word maps (lang/<code>/letters.tsv, languages.letters_map / apply_letters): the words of a
language's own edition written with their letters when its pack is assembled.

    python tools\test_letters.py [--captured <folder>]

Always: every map's lines are words with their letters (the second column is the first with letters, nothing else),
and applying a map to its own words changes nothing but letters - in a value, never in a key, a section or a comment.
With the captures (languages.CAPTURED, or --captured): for each pack with a map and its own capture, the capture's
strings.ini with the map applied equals the capture with the letters stripped, and no value still holds a word of the
map. Printed, not failed: the capture's words still without letters whose lettered form our own texts of that pack
use (strings.override.ini, the help pages) - the ones the map likely still lacks.
"""
import argparse
import collections
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import languages  # noqa: E402

WORD = re.compile(r"[^\W\d_]+")


def check_map(code):
    pairs = languages.letters_map(code)   # raises on a bad line
    cp = f"cp{languages.pack_value(code, 'codepage', '1252')}"
    for plain, lettered in pairs:
        lettered.encode(cp)   # every letter in the pack's code page
    # the map on its own words: in a value they change, as a key or in a comment they do not
    ini = "[strings]\r\n" + "".join(f"k{i}=x {p} y\r\n" for i, (p, _) in enumerate(pairs))
    ini += "".join(f";{p}=\r\n" for p, _ in pairs[:3])
    data = ini.encode(cp)
    out = languages.apply_letters(code, data).decode(cp)
    want = "[strings]\r\n" + "".join(f"k{i}=x {lettered} y\r\n" for i, (_, lettered) in enumerate(pairs))
    want += "".join(f";{p}=\r\n" for p, _ in pairs[:3])
    assert out == want, f"{code}: the map on its own words"
    assert languages.strip_letters(out) == languages.strip_letters(ini), code
    # a byte the code page does not define, in a value and in a comment: it comes back as it was, the words around it
    # are lettered, and the file keeps its length in bytes (an edition we have not captured never fails an install)
    undefined = next(bytes([b]) for b in range(0x80, 0x100) if not _defined(b, cp))
    plain, lettered = pairs[0]
    raw = (b"[strings]\r\nk=" + plain.encode(cp) + b" " + undefined + b" " + plain.encode(cp) + b"\r\n;" + undefined +
           b" " + plain.encode(cp) + b"\r\n")
    got = languages.apply_letters(code, raw)
    assert got == raw.replace(b"k=" + plain.encode(cp), b"k=" + lettered.encode(cp)).replace(
        undefined + b" " + plain.encode(cp) + b"\r\n;", undefined + b" " + lettered.encode(cp) + b"\r\n;"), (code, got)
    assert len(got) == len(raw), f"{code}: the length in bytes changed"
    return len(pairs)


def _defined(byte, cp):
    try:
        bytes([byte]).decode(cp)
        return True
    except UnicodeDecodeError:
        return False


def our_words(code, cp):
    """The words with letters of our own texts of pack `code`: {stripped: lettered}."""
    texts = [open(os.path.join(languages.LANG, code, "game", "strings.override.ini"), "rb").read().decode(cp)]
    texts += [open(p, "rb").read().decode(cp) for p in glob.glob(os.path.join(languages.LANG, code, "game", "editor", "*.txt"))]
    out = {}
    for t in texts:
        for w in WORD.findall(t):
            if languages.strip_letters(w) != w:
                out.setdefault(languages.strip_letters(w), w)
    return out


def check_capture(code, captured):
    path = os.path.join(captured, code, "strings.ini")
    if not os.path.isfile(path):
        return None
    cp = f"cp{languages.pack_value(code, 'codepage', '1252')}"
    data = open(path, "rb").read()
    out = languages.apply_letters(code, data)
    a, b = data.decode(cp), out.decode(cp)
    assert languages.strip_letters(b) == languages.strip_letters(a), f"{code}: more than letters changed"
    assert len(a) == len(b) and all(x == y or languages.strip_letters(y) == languages.strip_letters(x) for x, y in zip(a, b)), code
    plain = {p for p, _ in languages.letters_map(code)}
    values = [l.split("=", 1)[1] for l in b.splitlines() if "=" in l and not l.lstrip().startswith((";", "["))]
    left = [w for v in values for w in WORD.findall(v) if w in plain]
    assert not left, f"{code}: words of the map still without letters: {left[:10]}"
    ours = our_words(code, cp)
    likely = collections.Counter()
    for v in values:
        for w in WORD.findall(v):
            if languages.strip_letters(w) == w and w in ours and ours[w] != w:
                likely[f"{w} -> {ours[w]}"] += 1
            elif w.isupper() and w.lower() in ours and languages.strip_letters(ours[w.lower()]) == w.lower() and ours[w.lower()] != w.lower():
                likely[f"{w} -> {ours[w.lower()].upper()}"] += 1
    return likely


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--captured", default=languages.CAPTURED)
    args = parser.parse_args()
    sys.stdout.reconfigure(errors="backslashreplace")
    codes = [c for c in languages.packs() if os.path.isfile(os.path.join(languages.LANG, c, languages.LETTERS))]
    for code in codes:
        n = check_map(code)
        likely = check_capture(code, args.captured)
        if likely is None:
            print(f"{code}: {n} words, the map's own test passed (no capture of {code} here)")
            continue
        print(f"{code}: {n} words, its capture written with them")
        if likely:
            print(f"  the capture's words still without letters that our texts write with them ({len(likely)}): "
                  + ", ".join(sorted(likely)))
    print("letters: tests passed")


if __name__ == "__main__":
    main()
