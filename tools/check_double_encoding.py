r"""Finds text encoded twice in the repository's UTF-8 files: UTF-8 bytes read once more as cp1250 or cp1252 and written
as UTF-8 again (the square sign of BUGS.md F27; 632, the letter table of editor_mission.cpp's ascii_upper, which broke
the titles of saved maps).

    python tools\check_double_encoding.py

A run of two or three characters is counted when, written back in cp1250 or cp1252, its bytes are the UTF-8 of ONE
character a text of ours holds (Latin-1, Latin Extended-A, Cyrillic, dashes, quotes, per mille, euro, the square
sign's carons) - so Polish capitals such as E-ogonek before Z-dot (they decode to an IPA letter) pass. Every file git
tracks that decodes as UTF-8 is read (the language packs in their own code pages are not). A self-test runs first.
Exit code 1 and the places when a line holds such a run.
"""
import subprocess
import sys

KEPT = [(0x00A0, 0x017F), (0x0400, 0x045F), (0x2010, 0x2030), (0x20AC, 0x20AC), (0x02C7, 0x02C7), (0x02D8, 0x02DD)]


def to_bytes(text, cp):
    out = bytearray()
    for c in text:
        if 0x80 <= ord(c) < 0xA0:   # a byte the code page has no character for, kept as a C1 control
            out.append(ord(c))
        else:
            out += c.encode(cp)     # UnicodeEncodeError: not text of that code page
    return bytes(out)


def found(line):
    for i, c in enumerate(line):
        if ord(c) < 0x80:
            continue
        for n in (2, 3):
            for cp in ("cp1250", "cp1252"):
                try:
                    one = to_bytes(line[i:i + n], cp).decode("utf-8")
                except UnicodeError:
                    continue
                if len(one) == 1 and any(a <= ord(one) <= b for a, b in KEPT):
                    return i
    return -1


def twice(text, cp):   # what passing `text` through `cp` once more makes of it
    return "".join(chr(b) if 0x80 <= b < 0xA0 and chr(b).encode(cp, "ignore") == b""
                   else bytes([b]).decode(cp, "replace") for b in text.encode("utf-8"))


def self_test():
    must = [twice("\u0104\u0106\u0118\u0141\u0143\u00d3\u015a\u0179\u017b", "cp1250"),
            "(768 / height)\u00c2\u02db",
            twice("a \u2013 b", "cp1252"),
            twice("a \u2013 b", "cp1250"), twice("\u041c\u043e\u0441\u043a\u0432\u0430", "cp1252")]
    must_not = ["KSI\u0118\u017bYC", "CI\u0118\u017bKI CZO\u0141G", "W\u0118\u017bE", "M\u0118\u017bCZYZNA",
                "Pr\u00e2\u017ee",
                "\u00c4pfel \u00d6l \u00dcber Stra\u00dfe",
                "\u010ce\u0161tina \u0158eka \u00fa\u017easn\u00fd \u010f\u011b\u0148\u0165\u016f",
                "\u041c\u043e\u0441\u043a\u0432\u0430",
                "\u0141\u00f3d\u017a \u017b\u00f3\u0142\u0107 \u0104\u0119 \u0119\u017c\u0105",
                "\u010c \u010e \u011a \u0147 \u0158 \u0160 \u0164 \u016e \u00dd \u017d \u0150 \u0170"
                " T\u0165 \u2013 30\u00b0 \u2030"]
    bad = [ascii(s) + " not found" for s in must if found(s) < 0]
    bad += [ascii(s) + " found" for s in must_not if found(s) >= 0]
    for b in bad:
        print("SELF-TEST FAIL", b)
    return not bad


def main():
    if not self_test():
        return 1
    listed = subprocess.run(["git", "ls-files", "-z"], capture_output=True, check=True).stdout
    files = listed.decode("utf-8").split("\0")
    count = 0
    for name in filter(None, files):
        try:
            text = open(name, encoding="utf-8").read()
        except (UnicodeDecodeError, OSError):
            continue
        for number, line in enumerate(text.splitlines(), 1):
            at = found(line)
            if at >= 0:
                count += 1
                print(f"{name}:{number}: text encoded twice: {ascii(line[max(0, at - 30):at + 20])}")
    print(f"check_double_encoding: self-test passed; {count} line(s) with text encoded twice")
    return 1 if count else 0


if __name__ == "__main__":
    sys.exit(main())
