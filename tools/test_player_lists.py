r"""Tests of an update's merge of the lists a player may add lines to (build.py PLAYER_LISTS, merge_player_list:
maps\custom_maps\pvp.lst, maps\pvp.lst up to v0.2.15-beta.4), without the game:

- a file never changed (ours, or a version we shipped) is replaced as it is;
- a player's own line (a map not among ours) is kept after ours, a changed title of one of our maps is kept, a title
  we shipped before is not taken for theirs, a line of ours the player took away comes back;
- their line ends (CRLF, LF, a last line without one) and their bytes (a code page's letters) stay;
- the merge of its own result changes nothing (the second update);
- the repository's list is one of the versions listed as shipped, and copy_list writes into a folder as an update
  does;
- Setup's own way (installer.commit: built into a work folder, then put in): a fresh install, an update over a
  player's line, a second update that writes nothing, an older list of ours replaced;
- the list at its old place (build.OLD_LISTS, changes.md 665): its lines carried over into the new one - alone, or
  with a list at the new place too (a map once) -, then the old file removed (move_old_lists) only when every map of
  it is in the new one; the old maps\custom.lst removed;
- the old places of the maps of the release (build.move_old_maps): a folder of nothing but ours goes, its high scores
  copied to the new place first; a file of the player's keeps the whole folder.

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

LIST = os.path.join("maps", "custom_maps", "pvp.lst")
OLD_LIST = os.path.join("maps", "pvp.lst")   # its place up to v0.2.15-beta.4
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


def old_places():
    mine = b"maps\\ChokePoint\\ChokePoint.map = ChokePoint\r\n"
    other = b"maps\\duel\\duel.map = DUEL\r\n"
    allowed = lambda rel: True   # noqa: E731 (clean_up's guards: the folder is a test's)
    # copy_list (build.py into a game folder): the list only at the old place
    for before_old, before_new, want, what in (
            (OLD + mine, None, OURS + mine, "only the old list, with their line"),
            (OLD, None, OURS, "only the old list, one we shipped"),
            (OLD + mine, OURS + other, OURS + other + mine, "both, each with a line of theirs"),
            (OLD + mine, OURS + mine, OURS + mine, "both, the same line")):
        folder = tempfile.mkdtemp(prefix="pvplst_old_")
        try:
            src = os.path.join(folder, "ours.lst")
            game = os.path.join(folder, "game")
            dst, old = os.path.join(game, LIST), os.path.join(game, OLD_LIST)
            os.makedirs(os.path.dirname(old))
            open(src, "wb").write(OURS)
            open(old, "wb").write(before_old)
            if before_new is not None:
                os.makedirs(os.path.dirname(dst))
                open(dst, "wb").write(before_new)
            build.copy_list(src, dst, LIST, [0])
            got = open(dst, "rb").read()
            check(got == want, f"old place, {what}: {got!r}")
            removed = build.move_old_lists(game, allowed)
            check(removed == [OLD_LIST] and not os.path.exists(old), f"old place, {what}: the old list removed ({removed})")
        finally:
            shutil.rmtree(folder, ignore_errors=True)
    # the old list kept when the new one lacks a map of it (nothing carried over: a build that wrote no list)
    folder = tempfile.mkdtemp(prefix="pvplst_old_")
    try:
        old, dst = os.path.join(folder, OLD_LIST), os.path.join(folder, LIST)
        os.makedirs(os.path.dirname(dst))
        open(old, "wb").write(OLD + mine)
        open(dst, "wb").write(OURS)
        removed = build.move_old_lists(folder, allowed)
        check(removed == [] and os.path.isfile(old), f"old place: a line the new list lacks keeps the old file ({removed})")
        open(os.path.join(folder, "maps", "custom.lst"), "wb").write(b"sandbox\r\nPOLIGON\r\n")
        removed = build.move_old_lists(folder, allowed)
        check(removed == [os.path.join("maps", "custom.lst")], f"old place: maps\\custom.lst removed ({removed})")
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    # Setup's way (installer.commit) with the list at the old place
    import installer
    target = tempfile.mkdtemp(prefix="pvplst_setup_old_")
    try:
        staged = installer.new_stage(target)
        os.makedirs(os.path.join(staged, "maps", "custom_maps"))
        open(os.path.join(staged, LIST), "wb").write(OURS)
        os.makedirs(os.path.join(target, "maps"))
        open(os.path.join(target, OLD_LIST), "wb").write(OLD + mine)
        installer.commit(target, staged, "test", {})
        got = open(os.path.join(target, LIST), "rb").read()
        check(got == OURS + mine, f"Setup, the list at the old place: their line carried over: {got!r}")
        removed = build.move_old_lists(target, allowed)
        check(removed == [OLD_LIST], f"Setup, the list at the old place: removed after ({removed})")
    finally:
        shutil.rmtree(target, ignore_errors=True)
    # the maps of the release at their old place (move_old_maps): no folder of their names stays in maps\
    for extra, scores_new, taken, what in ((None, False, 0, "all ours, high scores"),
                                           ("notes.txt", False, 0, "a file of the player's"),
                                           ("notes.txt", False, 2, "a file of the player's, _OLD and _OLD_2 taken"),
                                           (None, True, 0, "high scores at both places, different"),
                                           ("sub" + os.sep + "empty" + os.sep, False, 0, "an empty folder of theirs")):
        target = tempfile.mkdtemp(prefix="oldmaps_")
        try:
            old = os.path.join(target, "maps", "permafrost")                         # beta.4's spelling
            new = os.path.join(target, "maps", "custom_maps", "PERMAFROST")
            os.makedirs(os.path.join(old, "sub"))
            os.makedirs(new)
            for f in ("PERMAFROST.map", "brief.txt"):
                open(os.path.join(new, f), "wb").write(b"new " + f.encode())
            open(os.path.join(old, "permafrost.map"), "wb").write(b"old map")        # in the record
            open(os.path.join(old, "brief.txt"), "wb").write(b"new brief.txt")       # = the new place's
            open(os.path.join(old, "sub", "x.txt"), "wb").write(b"x")                # in the record
            open(os.path.join(old, "hiscores"), "wb").write(b"my scores")
            os.chmod(os.path.join(old, "sub", "x.txt"), 0o444)                       # read-only
            if extra and extra.endswith(os.sep):
                os.makedirs(os.path.join(old, extra))
            elif extra:
                open(os.path.join(old, extra), "wb").write(b"mine")
            if scores_new:
                open(os.path.join(new, "hiscores"), "wb").write(b"other scores")
            olds = ["PERMAFROST_OLD", "PERMAFROST_OLD_2", "PERMAFROST_OLD_3"]
            for k in range(taken):   # names taken: one at each place, in another case
                os.makedirs(os.path.join(target, "maps", "" if k % 2 else "custom_maps", olds[k].lower()))
            before = {os.path.relpath(os.path.join(d, f), old): open(os.path.join(d, f), "rb").read()
                      for d, _, fs in os.walk(old) for f in fs}
            previous = [os.path.join("maps", "permafrost", "permafrost.map"), os.path.join("maps", "permafrost", "sub", "x.txt")]
            written = {os.path.normcase(os.path.join("maps", "custom_maps", "PERMAFROST", f)) for f in ("PERMAFROST.map", "brief.txt")}
            removed = build.move_old_maps(target, previous, written, allowed)
            check(not os.path.exists(old), f"old map, {what}: nothing left at maps\\permafrost")
            if not extra and not scores_new:
                check(len(removed) == 4, f"old map, {what}: emptied ({removed})")
                check(open(os.path.join(new, "hiscores"), "rb").read() == b"my scores", f"old map, {what}: scores copied")
            else:
                moved = os.path.join(target, "maps", "custom_maps", olds[taken])
                check(olds[taken] in os.listdir(os.path.join(target, "maps", "custom_maps")),
                      f"old map, {what}: kept as {olds[taken]}, spelled so")
                after = {os.path.relpath(os.path.join(d, f), moved): open(os.path.join(d, f), "rb").read()
                         for d, _, fs in os.walk(moved) for f in fs}
                check(removed == [] and after == before, f"old map, {what}: moved whole to {moved} ({removed})")
                if extra and extra.endswith(os.sep):
                    check(os.path.isdir(os.path.join(moved, extra)), f"old map, {what}: their empty folder moved too")
                check(sorted(os.listdir(new)) == sorted(["PERMAFROST.map", "brief.txt"] + (["hiscores"] if scores_new else [])),
                      f"old map, {what}: the new place untouched")
            # a second update: nothing to do
            check(build.move_old_maps(target, previous, written, allowed) == [], f"old map, {what}: the second run")
        finally:
            for d, _, fs in os.walk(target):
                for f in fs:
                    os.chmod(os.path.join(d, f), 0o666)
            shutil.rmtree(target, ignore_errors=True)
    # a map of the release this build did not write at the new place: never touched
    target = tempfile.mkdtemp(prefix="oldmaps_")
    try:
        os.makedirs(os.path.join(target, "maps", "permafrost"))
        open(os.path.join(target, "maps", "permafrost", "permafrost.map"), "wb").write(b"m")
        check(build.move_old_maps(target, [], set(), allowed) == [] and
              os.path.isfile(os.path.join(target, "maps", "permafrost", "permafrost.map")), "old map: nothing without the new place")
    finally:
        shutil.rmtree(target, ignore_errors=True)
    # POLIGON's old folder maps\sandbox\ is not move_old_maps' (retire_old_maps takes it, tools/test_update_states.py)
    target = tempfile.mkdtemp(prefix="oldmaps_")
    try:
        old = os.path.join(target, "maps", "sandbox")
        os.makedirs(old)
        open(os.path.join(old, "sandbox.map"), "wb").write(b"poligon")
        written = {os.path.normcase(os.path.join("maps", "custom_maps", "SANDBOX", "SANDBOX.map"))}
        check(build.move_old_maps(target, [os.path.join("maps", "sandbox", "sandbox.map")], written, allowed) == [] and
              os.path.isfile(os.path.join(old, "sandbox.map")), "POLIGON's old folder: left to retire_old_maps")
    finally:
        shutil.rmtree(target, ignore_errors=True)
    # a junction at the old place: never moved nor followed
    target = tempfile.mkdtemp(prefix="oldmaps_")
    try:
        elsewhere = os.path.join(target, "elsewhere")
        os.makedirs(elsewhere)
        open(os.path.join(elsewhere, "permafrost.map"), "wb").write(b"theirs")
        os.makedirs(os.path.join(target, "maps", "custom_maps", "PERMAFROST"))
        open(os.path.join(target, "maps", "custom_maps", "PERMAFROST", "PERMAFROST.map"), "wb").write(b"new")
        import subprocess
        made = subprocess.run(["cmd", "/c", "mklink", "/J", os.path.join(target, "maps", "permafrost"), elsewhere],
                              capture_output=True).returncode == 0
        if made:
            written = {os.path.normcase(os.path.join("maps", "custom_maps", "PERMAFROST", "PERMAFROST.map"))}
            build.move_old_maps(target, [os.path.join("maps", "permafrost", "permafrost.map")], written, allowed)
            check(os.path.isjunction(os.path.join(target, "maps", "permafrost")) and
                  open(os.path.join(elsewhere, "permafrost.map"), "rb").read() == b"theirs" and
                  not os.path.exists(os.path.join(target, "maps", "custom_maps", "PERMAFROST_OLD")),
                  "old map, a junction: left as it is")
            os.rmdir(os.path.join(target, "maps", "permafrost"))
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
    ours_new = OURS.replace(b"= CLIFFWOOD", b"= THE CLIFFWOOD")
    got = merge(OURS + mine, ours_new)
    check(got == ours_new + mine, f"an older title of ours replaced by the new one: {got!r}")
    # a line of ours they took away comes back; their spelling of our map's path is ours
    gone = OURS.replace(b"maps\\CLIFFWOOD\\CLIFFWOOD.map = CLIFFWOOD\r\n", b"") + b"MAPS/Permafrost/PERMAFROST.MAP = PERMAFROST\r\n" + mine
    got = merge(gone)
    check(got == OURS + mine, f"ours back, their duplicate of ours left out: {got!r}")
    # POLIGON's line, ours until changes.md 666, goes with our list; their own line for it (a title of theirs) stays
    with_poligon = OURS + b"maps\\sandbox\\sandbox.map = POLIGON\r\n" + mine
    got = merge(with_poligon)
    check(got == OURS + mine, f"our old POLIGON line taken out, theirs kept: {got!r}")
    got = merge(OLD + mine)
    check(b"sandbox" not in got and got.endswith(mine), f"an older list's SANDBOX line of POLIGON taken out: {got!r}")
    own_poligon = OURS + b"maps\\sandbox\\sandbox.map = MY POLIGON\r\n" + mine
    check(merge(own_poligon) == OURS + mine, "their own title for POLIGON: out too (the path is SANDBOX's now)")
    # beta.4's spelling of our map's path, with their title: our line in capitals, their title, once
    old_case = OURS.replace(b"maps\\PERMAFROST\\PERMAFROST.map = PERMAFROST", b"maps\\permafrost\\permafrost.map = FROST") + mine
    got = merge(old_case)
    check(got == OURS.replace(b"= PERMAFROST", b"= FROST") + mine and got.lower().count(b"permafrost.map") == 1,
          f"an old spelling of our map's line: ours, in capitals, their title, once: {got!r}")
    got = merge(OLD.replace(b"PERMAFROST\r\n", b"PERMAFROST\r\n") + mine)
    check(got.count(b"PERMAFROST.map") == 1 and b"permafrost.map" not in got, f"beta.4's line: ours, once: {got!r}")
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
            os.makedirs(os.path.join(staged, "maps", "custom_maps"))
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
    # an uninstall that keeps the player's files (installer.players_files): the list is in the install's record, so
    # only a file still one of the versions we shipped is ours; one with their lines (merged by an update) is theirs
    for before, theirs, what in ((OURS, False, "ours"), (OLD, False, "an older one of ours"),
                                 (OURS + mine, True, "ours with their line")):
        target = tempfile.mkdtemp(prefix="pvplst_uninstall_")
        try:
            dst = os.path.join(target, LIST)
            os.makedirs(os.path.dirname(dst))
            open(dst, "wb").write(before)
            open(os.path.join(target, "Locoland.exe"), "wb").write(b"exe")
            manifest = {"files": [LIST, "Locoland.exe"]}
            own = installer.players_files(target, manifest)
            check((LIST in own) == theirs and "Locoland.exe" not in own, f"uninstall, {what}: the player's files {own}")
            left = installer.remove_install(target, manifest, keep=True)
            there = os.path.isfile(dst)
            check(there == theirs and (not theirs or open(dst, "rb").read() == before),
                  f"uninstall keeping the player's files, {what}: {'kept' if there else 'removed'} ({left})")
            installer.remove_install(target, manifest, keep=False)
            check(not os.path.exists(target), f"uninstall of everything, {what}: the folder gone")
        finally:
            shutil.rmtree(target, ignore_errors=True)
    old_places()
    settings()
    print(f"{checks[0]} checks, {len(failures)} failed")
    print("all passed" if not failures else "FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
