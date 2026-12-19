r"""Tests of an update's merge of the lists a player may add lines to (build.py PLAYER_LISTS, merge_player_list:
maps\pvp.lst), without the game:

- a file never changed (ours, or a version we shipped) is replaced as it is;
- a player's own line (a map not among ours) is kept after ours, a changed title of one of our maps is kept, a title
  we shipped before is not taken for theirs, a line of ours the player took away comes back;
- their line ends (CRLF, LF, a last line without one) and their bytes (a code page's letters) stay;
- the merge of its own result changes nothing (the second update);
- the repository's list is one of the versions listed as shipped, and copy_list writes into a folder as an update
  does;
- Setup's own way (installer.commit: built into a work folder, then put in): a fresh install, an update over a
  player's line, a second update that writes nothing, an older list of ours replaced.

And of the settings file a player may change (build.py PLAYER_SETTINGS, merge_player_settings: Locoland.cfg):

- no file, ours or a version we shipped: ours; the repository's file is one of the versions listed as shipped;
- a changed file (another resolution) stays byte for byte while ours brings nothing new, with any line ends;
- a version of ours with a new key and a new section: the key goes after the last line of their section, the section
  to the end, in their line ends; their values, their comments and a key they commented out stay; the merge of its
  own result changes nothing;
- copy_settings into a folder and Setup's own way: a fresh install, an update over a changed file that is not
  written at all, an update over an untouched older one that is replaced.

    python tools\test_player_lists.py
"""
import hashlib
import os
import shutil
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import build  # noqa: E402

LIST = os.path.join("maps", "pvp.lst")
KNOWN = build.PLAYER_LISTS[LIST]
OURS = open(os.path.join(REPO, "game", LIST), "rb").read()
HEAD = (b"; The maps a network match (HOST GAME on the MULTIPLAYER page) can be played on (LocoFix lan.cpp, "
        b"docs/dev/lockstep-design.md):\r\n"
        b"; \"<map> = <title>\" a line. Both players need the same map; the menu offers only maps that are there; "
        b"the first is chosen at the start.\r\n")
OLD = HEAD + b"maps\\permafrost\\permafrost.map = PERMAFROST\r\nmaps\\sandbox\\sandbox.map = SANDBOX\r\n"

CFG = "Locoland.cfg"
CFG_KNOWN = build.PLAYER_SETTINGS[CFG]
CFG_OURS = open(os.path.join(REPO, "game", CFG), "rb").read()

failures = []
checks = [0]


def check(ok, what):
    checks[0] += 1
    if not ok:
        failures.append(what)
        print("FAIL " + what)


def merge(theirs, ours=OURS):
    return build.merge_player_list(ours, theirs, KNOWN["shipped"], KNOWN["titles"])


def merge_cfg(theirs, ours=CFG_OURS, shipped=None):
    return build.merge_player_settings(ours, theirs, CFG_KNOWN["shipped"] if shipped is None else shipped)


def settings():
    check(hashlib.sha256(CFG_OURS).hexdigest() in CFG_KNOWN["shipped"],
          "the repository's Locoland.cfg is not among PLAYER_SETTINGS' shipped versions (add its SHA-256)")
    check(b"DefaultScreenX=1024\r\n" in CFG_OURS and b"[graph]" in CFG_OURS, "the repository's Locoland.cfg: its resolution line")
    # never changed: ours
    check(merge_cfg(None) == CFG_OURS, "settings, no file: ours")
    check(merge_cfg(CFG_OURS) == CFG_OURS, "settings, ours: ours")
    older = CFG_OURS.replace(b"Title=Locoland v 1.02", b"Title=Locoland v 1.01")
    check(merge_cfg(older, shipped={hashlib.sha256(older).hexdigest()}) == CFG_OURS, "settings, an older shipped version: ours")
    check(merge_cfg(older) == older, "settings, the same file when no version of ours was it: theirs")
    # the player's resolution: the file stays byte for byte
    mine = CFG_OURS.replace(b"DefaultScreenX=1024", b"DefaultScreenX=1920").replace(b"DefaultScreenY=768", b"DefaultScreenY=1080")
    check(mine != CFG_OURS and merge_cfg(mine) == mine, "settings, a changed resolution: kept as it is")
    lf = mine.replace(b"\r\n", b"\n").rstrip(b"\n") + b"\n; my note \xa3\xbf"
    check(merge_cfg(lf) == lf, "settings, LF, no last line end, their comment and bytes: kept as it is")
    # a version of ours with a new key in a section of theirs, a new section, another default
    ours_new = CFG_OURS.replace(b"DefaultColorBPP=16\r\n", b"DefaultColorBPP=32\r\nVSync=1\r\n") + b"\r\n[net]\r\nPort=7777\r\n"
    got = merge_cfg(mine, ours_new)
    want = mine.replace(b"FontSizeY=8\r\n", b"FontSizeY=8\r\nVSync=1\r\n") + b"\r\n[net]\r\nPort=7777\r\n"
    check(got == want, f"settings, our new key and section added, theirs unchanged: {got!r}")
    check(b"DefaultScreenX=1920" in got and b"DefaultColorBPP=16" in got and b"DefaultColorBPP=32" not in got,
          "settings: their values stay, a changed default of ours is not put in")
    check(merge_cfg(got, ours_new) == got, "settings: the second update changes nothing")
    got = merge_cfg(lf, ours_new)
    want = lf.replace(b"FontSizeY=8\n", b"FontSizeY=8\nVSync=1\n") + b"\n\n[net]\nPort=7777"
    check(got == want, f"settings, LF: the new lines in their line ends: {got!r}")
    check(merge_cfg(got, ours_new) == got, "settings, LF: the second update changes nothing")
    # a key they switched off with a comment, a section in other letters, a key of ours they took away
    off = mine.replace(b"StartDialog=1\r\n", b";StartDialog=1\r\n").replace(b"[graph]", b"[GRAPH]")
    got = merge_cfg(off, ours_new)
    check(got.count(b"StartDialog=1") == 1 and b";StartDialog=1" in got and got.count(b"VSync=1") == 1 and b"[graph]" not in got,
          f"settings: a key commented out stays out, the section found in any letters: {got!r}")
    gone = mine.replace(b"Font=Courier New\r\n", b"")
    got = merge_cfg(gone)
    check(got == gone.replace(b"FontSizeY=8\r\n", b"FontSizeY=8\r\nFont=Courier New\r\n"),
          f"settings: a key of ours they deleted comes back at the section's end, nothing else moves: {got!r}")
    for theirs in (mine, lf, off, gone):   # nothing of theirs is ever lost
        got = merge_cfg(theirs, ours_new)
        kept = [line for line in theirs.replace(b"\r\n", b"\n").split(b"\n") if line]
        out = got.replace(b"\r\n", b"\n").split(b"\n")
        check(all(line in out for line in kept) and [l for l in out if l in kept] == kept, "settings: every line of theirs stays, in its order")
    # copy_settings into a folder as an update does
    folder = tempfile.mkdtemp(prefix="cfg_")
    try:
        src = os.path.join(folder, "ours.cfg")
        dst = os.path.join(folder, "game", CFG)
        os.makedirs(os.path.dirname(dst))
        open(src, "wb").write(CFG_OURS)
        counter = [0]
        build.copy_settings(src, dst, CFG, counter)
        check(open(dst, "rb").read() == CFG_OURS and counter[0] == 1, "settings, a new install: ours written")
        open(dst, "wb").write(mine)
        build.copy_settings(src, dst, CFG, counter)
        check(open(dst, "rb").read() == mine and counter[0] == 1, "settings, an update: theirs kept, nothing written")
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    # Setup's way (installer.commit)
    import installer
    target = tempfile.mkdtemp(prefix="cfg_setup_")
    try:
        dst = os.path.join(target, CFG)

        def update(before, ours=CFG_OURS):
            staged = installer.new_stage(target)
            open(os.path.join(staged, CFG), "wb").write(ours)
            if before is not None:
                open(dst, "wb").write(before)
            when = os.stat(dst).st_mtime_ns if os.path.isfile(dst) else None
            installer.commit(target, staged, "test", {})
            return open(dst, "rb").read(), when is not None and os.stat(dst).st_mtime_ns == when

        got, _ = update(None)
        check(got == CFG_OURS, f"Setup, settings, a fresh install: ours: {got!r}")
        got, untouched = update(mine)
        check(got == mine and untouched, f"Setup, settings, an update over a changed file: kept, not written ({untouched}): {got!r}")
        got, _ = update(mine, ours_new)
        check(got == mine.replace(b"FontSizeY=8\r\n", b"FontSizeY=8\r\nVSync=1\r\n") + b"\r\n[net]\r\nPort=7777\r\n",
              f"Setup, settings, a version with new keys: added to theirs: {got!r}")
        got, _ = update(CFG_OURS, ours_new)
        check(got == ours_new, f"Setup, settings, an untouched file of an older version: replaced: {got!r}")
        check(not os.path.exists(installer.work_folder(target)), "Setup, settings: the work folder removed")
    finally:
        shutil.rmtree(target, ignore_errors=True)


def main():
    check(hashlib.sha256(OURS).hexdigest() in KNOWN["shipped"],
          "the repository's maps\\pvp.lst is not among PLAYER_LISTS' shipped versions (add its SHA-256)")
    for key in (build.list_map(line) for line in OURS.split(b"\r\n")):
        if key is not None:
            title = [build.list_title(l) for l in OURS.split(b"\r\n") if build.list_map(l) == key][0]
            check(title in KNOWN["titles"].get(key, ()), f"{key!r}: its title {title!r} not among the shipped titles")
    # never changed: replaced
    check(merge(None) == OURS, "no file: ours")
    check(merge(OURS) == OURS, "ours: ours")
    check(merge(OLD) == OURS, "an older shipped version: replaced by ours")
    # a line of their own (the maintainer's case), CRLF
    mine = b"maps\\my map\\my map.map = MY MAP\r\n"
    got = merge(OLD + mine)
    check(got == OURS + mine, f"their own line kept after ours: {got!r}")
    check(merge(got) == got, "the second update changes nothing")
    # LF and no last line end, a code page's letters (CP1250: Ł, ż)
    lf = OLD.replace(b"\r\n", b"\n") + b"maps\\moja\\moja.map = \xa3\xbfKA"
    got = merge(lf)
    check(got == OURS.replace(b"\r\n", b"\n") + b"maps\\moja\\moja.map = \xa3\xbfKA", f"LF and its bytes kept: {got!r}")
    check(merge(got) == got, "LF: the second update changes nothing")
    # their title of one of our maps kept; the map's line stays in our place
    renamed = OURS.replace(b"= CLIFFWOOD", b"= THE CLIFFS") + mine
    got = merge(renamed)
    check(got == renamed, f"their title of our map kept: {got!r}")
    # a title we shipped before is ours, not theirs (a title of ours changed in a later version)
    ours_new = OURS.replace(b"= SANDBOX", b"= THE SANDBOX")
    got = merge(OURS + mine, ours_new)
    check(got == ours_new + mine, f"an older title of ours replaced by the new one: {got!r}")
    # a line of ours they took away comes back; their spelling of our map's path is ours
    gone = OURS.replace(b"maps\\sandbox\\sandbox.map = SANDBOX\r\n", b"") + b"MAPS/Permafrost/PERMAFROST.MAP = PERMAFROST\r\n" + mine
    got = merge(gone)
    check(got == OURS + mine, f"ours back, their duplicate of ours left out: {got!r}")
    # their comments of their own are not kept, a map twice in theirs once
    got = merge(OURS + b"; my maps\r\n" + mine + mine)
    check(got == OURS + mine, f"one line a map: {got!r}")
    # copy_list into a folder as an update does
    folder = tempfile.mkdtemp(prefix="pvplst_")
    try:
        src = os.path.join(folder, "ours.lst")
        dst = os.path.join(folder, "game", LIST)
        os.makedirs(os.path.dirname(dst))
        open(src, "wb").write(OURS)
        counter = [0]
        build.copy_list(src, dst, LIST, counter)
        check(open(dst, "rb").read() == OURS and counter[0] == 1, "a new install: ours written")
        open(dst, "wb").write(OLD + mine)
        build.copy_list(src, dst, LIST, counter)
        check(open(dst, "rb").read() == OURS + mine and counter[0] == 2, "an update: theirs kept")
        build.copy_list(src, dst, LIST, counter)
        check(open(dst, "rb").read() == OURS + mine and counter[0] == 2, "the second update: nothing written")
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    # Setup's way (installer.commit): the build goes into a work folder, then what differs is put in
    import installer
    target = tempfile.mkdtemp(prefix="pvplst_setup_")
    try:
        dst = os.path.join(target, LIST)

        def update(before):
            staged = installer.new_stage(target)
            os.makedirs(os.path.join(staged, "maps"))
            open(os.path.join(staged, LIST), "wb").write(OURS)
            if before is not None:
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                open(dst, "wb").write(before)
            when = os.stat(dst).st_mtime_ns if os.path.isfile(dst) else None
            installer.commit(target, staged, "test", {})
            return open(dst, "rb").read(), when is not None and os.stat(dst).st_mtime_ns == when

        got, _ = update(None)
        check(got == OURS, f"Setup, a fresh install: ours: {got!r}")
        got, _ = update(OLD + mine)
        check(got == OURS + mine, f"Setup, an update: their line kept: {got!r}")
        got, untouched = update(OURS + mine)
        check(got == OURS + mine and untouched, f"Setup, the second update: not written ({untouched}): {got!r}")
        got, _ = update(OLD)
        check(got == OURS, f"Setup, an older list of ours unchanged: replaced: {got!r}")
        check(not os.path.exists(installer.work_folder(target)), "Setup: the work folder removed")
    finally:
        shutil.rmtree(target, ignore_errors=True)
    settings()
    print(f"{checks[0]} checks, {len(failures)} failed")
    print("all passed" if not failures else "FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
