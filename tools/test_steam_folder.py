r"""The copy of Locoland Setup builds from (installer.steam_folder, changes.md 577), without Steam, the
registry or the game's files: Steam's search and the check of a copy are stood in for, and the installs are
records (OpenLocoland.json) in a temporary folder.

    python tools\test_steam_folder.py

Checks: a folder given wins; else the one Steam's registry leads to; else the install's recorded folder when
it still is a copy Setup can build from (with the record's skip_verify), never the install itself; else none -
and an update then says no_original in every language Setup has.
"""
import json
import os
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import installer  # noqa: E402

failed = []


def check(name, got, want):
    ok = got == want
    print(f"{'ok  ' if ok else 'FAIL'} {name}: {got!r}" + ("" if ok else f" (want {want!r})"))
    if not ok:
        failed.append(name)


def record(target, **fields):
    os.makedirs(target, exist_ok=True)
    with open(os.path.join(target, installer.MANIFEST), "w", encoding="utf-8") as f:
        json.dump(fields, f)


with tempfile.TemporaryDirectory() as tmp:
    copy = os.path.join(tmp, "steamapps", "common", "Locoland")
    gone = os.path.join(tmp, "moved-away", "Locoland")
    target = os.path.join(tmp, "OpenLocoland")
    fresh = os.path.join(tmp, "nothing-yet")
    usable_seen = []

    def usable(folder, skip_verify):
        usable_seen.append((folder, skip_verify))
        return folder == copy

    none = lambda: None   # noqa: E731
    steam = lambda: r"D:\Steam\steamapps\common\Locoland"   # noqa: E731

    record(target, version="v0.2.15", steam=copy, skip_verify=False)
    check("given wins", installer.steam_folder(r"E:\mine", target, find=steam, usable=usable), (r"E:\mine", "given"))
    check("Steam's registry next", installer.steam_folder(None, target, find=steam, usable=usable),
          (r"D:\Steam\steamapps\common\Locoland", "steam"))
    check("no Steam: the record's copy", installer.steam_folder(None, target, find=none, usable=usable), (copy, "record"))
    check("the record's copy is checked", usable_seen[-1], (copy, False))

    record(target, version="v0.2.15", steam=copy, skip_verify=True)
    installer.steam_folder(None, target, find=none, usable=usable)
    check("a copy taken with 'install as it is' is checked so again", usable_seen[-1], (copy, True))

    record(target, version="v0.2.15", steam=gone)
    check("the record's folder gone: none", installer.steam_folder(None, target, find=none, usable=usable), (None, None))

    record(target, version="v0.2.15", steam=os.path.join(target, "sub"))
    check("never the install itself", installer.steam_folder(None, target, find=none, usable=lambda f, s: True),
          (None, None))
    record(target, version="v0.2.15", steam=target)
    check("never the install's own folder", installer.steam_folder(None, target, find=none, usable=lambda f, s: True),
          (None, None))

    record(target, version="v0.1")   # an install before 577 without "steam"
    check("an old record with no folder: none", installer.steam_folder(None, target, find=none, usable=usable), (None, None))
    record(target, version="v0.1", steam=12)
    check("a broken record: none", installer.steam_folder(None, target, find=none, usable=usable), (None, None))
    with open(os.path.join(target, installer.MANIFEST), "w", encoding="utf-8") as f:
        f.write("{not json")
    check("an unreadable record: none", installer.steam_folder(None, target, find=none, usable=usable), (None, None))

    check("a first install (no record): none", installer.steam_folder(None, fresh, find=none, usable=usable), (None, None))
    check("no target: none", installer.steam_folder(None, "", find=none, usable=usable), (None, None))

    # the real check of a copy: an empty folder and a missing one are not copies
    os.makedirs(copy)
    check("usable_steam: a folder with no game", installer.usable_steam(copy), False)
    check("usable_steam: a missing folder", installer.usable_steam(gone), False)
    with open(os.path.join(copy, "Steam.exe"), "wb") as f:
        f.write(b"MZ not the game")
    check("usable_steam: an exe that is not the original", installer.usable_steam(copy), False)

for lang, texts in installer.TEXTS.items():
    for key in ("no_original", "steam_from_record"):
        if not texts.get(key):
            print(f"FAIL {lang} has no {key}")
            failed.append(f"{lang} {key}")
    if "{path}" not in texts.get("steam_from_record", "{path}"):
        print(f"FAIL {lang} steam_from_record has no {{path}}")
        failed.append(f"{lang} path")

print("all passed" if not failed else f"{len(failed)} failed: {', '.join(failed)}")
sys.exit(1 if failed else 0)
