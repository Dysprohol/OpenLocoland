r"""Test that every text LocoFix reads from a language pack's [Editor] section is in that section of the pack.

    python tools\test_lang_sections.py

LocoFix's texts (editor_text.cpp: ui_text, ui_wtext, ui_format, and the tables of keys handed to them) come from
[Editor] of the pack's strings.ini; a key the pack has under another section is not found there, and the player
sees the English text - the Polish pack's MpLost*, MpConnecting and MpPause* stood under a second [MouseTips] header
(the network match's lost connection and pause in English on a Polish game, seen in the test rig 2026-12-17). For
each pack (lang\<code>\game\strings.override.ini) a key read from [Editor] that the pack has, but not in [Editor],
fails. Exit code 1 when one does.
"""
import glob
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)


def keys_read():
    """The keys LocoFix reads from [Editor]: the calls' first argument, and the names of the key tables ({"Key", ...})."""
    direct, tables = set(), set()
    for path in glob.glob(os.path.join(REPO, "src", "LocoFix", "*.cpp")):
        text = open(path, encoding="utf-8", errors="replace").read()
        direct |= set(re.findall(r'ui_(?:w?text|format)\(\s*"(\w+)"', text))
        tables |= set(re.findall(r'\{\s*"([A-Z]\w+)"\s*,\s*"', text))
    return direct, tables


def sections(path):
    """{key: [section, ...]} of an override file."""
    out, section = {}, None
    for line in open(path, "rb").read().splitlines():
        s = line.strip().decode("latin-1")
        m = re.match(r"^\[(\w+)\]", s)
        if m:
            section = m.group(1)
        elif "=" in s and not s.startswith(";"):
            out.setdefault(s.split("=", 1)[0].lstrip("!-"), []).append(section)
    return out


def main():
    direct, tables = keys_read()
    failed, checked = [], 0
    for path in sorted(glob.glob(os.path.join(REPO, "lang", "*", "game", "strings.override.ini"))):
        code = os.path.basename(os.path.dirname(os.path.dirname(path)))
        found = sections(path)
        for key, where in sorted(found.items()):
            # a table's name counts as a text key only where some pack has it in [Editor] (the tables hold other names)
            read = key in direct or (key in tables and "Editor" in where)
            if not read:
                continue
            checked += 1
            if "Editor" not in where:
                failed.append(f"lang\\{code}: {key} is under [{', '.join(sorted(set(w or '?' for w in where)))}], "
                              "not [Editor] - LocoFix does not find it there and shows the English text")
    for f in failed:
        print("FAIL", f)
    print(f"{len(direct)} keys read from [Editor], {checked} found in the packs: {'FAILED' if failed else 'all in [Editor]'}")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
