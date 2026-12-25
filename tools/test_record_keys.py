r"""Tests of the install's record OpenLocoland.json over an update (installer.write_record, read_record), without the
game: the player's keys a record already there has stay, Setup's are written anew.

- "wormholeServers" as docs/GUIDE.md shows it, an unknown key with a number, nested objects, letters beyond ASCII:
  kept with their values, after Setup's keys in the player's order;
- Setup's keys (installer.RECORD_KEYS) take this update's values, a stale value of ours is never kept, and the keys
  install() writes are exactly RECORD_KEYS;
- an older version's record (v0.2.1, v0.2.14) and the player's keys in it;
- a byte order mark, UTF-16, the ANSI code page, comments and a comma before }, a key written twice: read as the game
  reads them, a copy of the file kept beside it as OpenLocoland.json.old; an unreadable file (not JSON, not an object):
  copied aside, the record written anew, the log says so; an empty file; a read-only file; never an exception;
- a second update with the same values: the file byte for byte the same;
- what Setup writes, the game's reader takes (UTF-8 without a byte order mark, plain JSON);
- Setup's way: installer.install with the build and the system stood in for (no game, no registry, no shortcuts),
  over a record with the player's keys, then again;
- an uninstall (both kinds) removes the record as before; a copy set aside stays as the player's with the files kept.

    python tools\test_record_keys.py [--keep <folder>]

--keep writes each case's file before and after into <folder>.
"""
import codecs
import io
import json
import os
import shutil
import stat
import sys
import tempfile
from contextlib import redirect_stdout

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import installer  # noqa: E402

KEEP = sys.argv[sys.argv.index("--keep") + 1] if "--keep" in sys.argv else None
failures = []
checks = [0]

WORMHOLE = [{"name": "Our server", "mailbox": "wss://mailbox.example.org/v1", "relay": "tcp://relay.example.org:4001"}]
OURS = {"version": "0.2.15-beta.5", "steam": "C:\\Games\\Locoland", "skip_verify": False, "captured": "C:\\captured",
        "shortcuts": [], "files": ["Locoland.exe", "LocoFix.dll"], "edition": "Steam, English", "edition_code": "en-steam"}
OLDER = {"version": "0.2.14", "steam": "D:\\Old\\Locoland", "captured": "C:\\captured", "shortcuts": ["x.lnk"],
         "files": ["Locoland.exe"], "edition": "Steam, English", "edition_code": "en-steam"}


def check(ok, what):
    checks[0] += 1
    if not ok:
        failures.append(what)
    print(("ok   " if ok else "FAIL ") + what)


def dumps(obj, **kw):
    """As write_json_safely writes: json.dump, indent 2, in a text file (the system's line ends)."""
    return json.dumps(obj, indent=2, **kw).replace("\n", os.linesep).encode("utf-8")


def game_reads(raw):
    """What LocoFix's reader (mod_json.h) needs of a file Setup writes: UTF-8, no byte order mark, valid JSON."""
    return not raw.startswith(codecs.BOM_UTF8) and isinstance(json.loads(raw.decode("utf-8")), dict)


def keep(name, before, after, log):
    if KEEP:
        os.makedirs(KEEP, exist_ok=True)
        slug = "".join(c if c.isalnum() else "-" for c in name)
        if before is not None:
            open(os.path.join(KEEP, slug + ".before.json"), "wb").write(before)
        open(os.path.join(KEEP, slug + ".after.json"), "wb").write(after)
        open(os.path.join(KEEP, slug + ".log.txt"), "w", encoding="utf-8").write(log)


def update(name, before, data=OURS, read_only=False):
    """`before` (bytes, or None: no file) as the record in a temporary folder, then write_record with `data`:
    (the record's bytes after, its object, the log, the folder's other files {name: bytes})."""
    target = tempfile.mkdtemp(prefix="record_")
    path = os.path.join(target, installer.MANIFEST)
    try:
        if before is not None:
            open(path, "wb").write(before)
            if read_only:
                os.chmod(path, stat.S_IREAD)
        log = io.StringIO()
        with redirect_stdout(log):
            try:
                installer.write_record(target, data)
                error = None
            except Exception as e:   # never: an update does not fail because of this file
                error = e
        check(error is None, f"{name}: no exception ({error!r})")
        after = open(path, "rb").read()
        others = {f: open(os.path.join(target, f), "rb").read() for f in os.listdir(target) if f != installer.MANIFEST}
        keep(name, before, after, log.getvalue())
        return after, json.loads(after.decode("utf-8")), log.getvalue(), others
    finally:
        for f in os.listdir(target):
            os.chmod(os.path.join(target, f), stat.S_IWRITE | stat.S_IREAD)
        shutil.rmtree(target, ignore_errors=True)


def keys_kept():
    player = dict(OLDER, wormholeServers=WORMHOLE, playerTestOption="kept-501", answer=42, ratio=0.5, off=None,
                  nested={"a": {"b": [1, 2, {"c": "d"}]}, "e": []}, name="Zażółć gęślą jaźń - Größe ÿ ру́сский")
    after, got, log, others = update("player's keys over an older version's record", dumps(player))
    theirs = ["wormholeServers", "playerTestOption", "answer", "ratio", "off", "nested", "name"]
    check(list(got) == list(OURS) + theirs, f"order: Setup's keys, then the player's in their order: {list(got)}")
    check(all(got[k] == player[k] for k in theirs), "the player's values as they were (array, number, null, nested, non-ASCII)")
    check(all(got[k] == OURS[k] for k in OURS), "Setup's keys refreshed with this update's values")
    check("skip_verify" in got and got["shortcuts"] == [], "keys an older record lacked are written; a stale value of ours not kept")
    check("the player's keys kept: " + ", ".join(theirs) in log, f"the log names the keys kept: {log.strip()!r}")
    check(not others, f"nothing set aside for a valid record: {sorted(others)}")
    check(game_reads(after) and after.startswith(("{" + os.linesep + '  "version"').encode()),
          "written as before: UTF-8, indent 2, no byte order mark")
    # a second update with the same values: byte for byte the same file
    again, _, _, _ = update("a second update", after)
    check(again == after, "a second update changes nothing (byte for byte)")
    # GUIDE.md's own example: the file is the record with the key beside the others
    guide = dict(OURS, version="0.2.15-beta.4", wormholeServers=WORMHOLE)
    _, got, _, _ = update("GUIDE.md's example", dumps(guide))
    check(got.get("wormholeServers") == WORMHOLE and got["version"] == OURS["version"], "GUIDE.md's wormholeServers kept")
    # a record of v0.2.1 (no edition keys), nothing of the player's: just ours
    v021 = {"version": "0.2.1", "steam": "C:\\S", "captured": "C:\\c", "shortcuts": [], "files": []}
    after, got, log, others = update("v0.2.1's record", dumps(v021))
    check(after == dumps(OURS), "an older record without the player's keys: exactly what Setup writes")
    check("kept" not in log and not others, f"nothing to keep, nothing set aside: {log!r}")
    # no record: a new install writes just ours
    after, _, log, _ = update("a new install", None)
    check(after == dumps(OURS) and not log, "no record before: exactly what Setup writes, nothing in the log")
    # the record's keys and install()'s write agree
    import inspect
    source = inspect.getsource(installer.install)
    written = source[source.index("write_record(target"):]
    written = written[:written.index("})") + 2]
    check(all(f'"{k}":' in written for k in installer.RECORD_KEYS) and written.count('":') == len(installer.RECORD_KEYS),
          "install() writes exactly RECORD_KEYS through write_record")


def odd_files():
    mine = dict(OURS, version="0.2.15-beta.4", wormholeServers=WORMHOLE, name="gęś")
    # a byte order mark (Notepad's "UTF-8 with BOM"): read, written back without it, nothing set aside
    after, got, log, others = update("a byte order mark", codecs.BOM_UTF8 + dumps(mine, ensure_ascii=False))
    check(got.get("wormholeServers") == WORMHOLE and got.get("name") == "gęś", "BOM: the player's keys kept")
    check(game_reads(after) and not others and "byte order mark" in log, f"BOM: written without one, said in the log: {log!r}")
    # UTF-16 (Notepad's "Unicode")
    after, got, log, others = update("UTF-16", codecs.BOM_UTF16_LE + json.dumps(mine, ensure_ascii=False).encode("utf-16-le"))
    check(got.get("wormholeServers") == WORMHOLE and got.get("name") == "gęś" and game_reads(after), "UTF-16: kept, written as UTF-8")
    check(list(others) == ["OpenLocoland.json.old"] and "UTF-16" in log, f"UTF-16: the original kept beside it: {sorted(others)} {log!r}")
    # the ANSI code page (Notepad's "ANSI"): read in the system's code page, the original kept
    ansi = "mbcs" if sys.platform == "win32" else "cp1252"
    plain = dict(mine, name="caf\u00e9")
    try:
        raw = json.dumps(plain, ensure_ascii=False).encode(ansi)
    except UnicodeEncodeError:
        raw = None
    if raw is not None and raw != json.dumps(plain, ensure_ascii=False).encode("utf-8"):
        after, got, log, others = update("ANSI", raw)
        check(got.get("wormholeServers") == WORMHOLE and got.get("name") == "caf\u00e9" and game_reads(after),
              "ANSI: the keys kept, written as UTF-8")
        check(list(others) == ["OpenLocoland.json.old"] and others["OpenLocoland.json.old"] == raw and "UTF-8" in log,
              f"ANSI: the original kept byte for byte: {log!r}")
    # comments and a comma before } (the game's reader takes them): kept, the original beside it
    text = ('{\n  // ours\n  "version": "0.2.15-beta.4", /* the game\'s list */\n'
            '  "wormholeServers": [ { "name": "a // b", "mailbox": "wss://m/*x*/", "relay": "tcp://r:1", }, ],\n}\n').encode()
    after, got, log, others = update("comments and a trailing comma", text)
    check(got.get("wormholeServers") == [{"name": "a // b", "mailbox": "wss://m/*x*/", "relay": "tcp://r:1"}],
          f"comments: read as the game reads them, strings untouched: {got.get('wormholeServers')}")
    check(others.get("OpenLocoland.json.old") == text and game_reads(after), "comments: the original kept beside it")
    # a key written twice: the first, as the game takes it
    text = b'{"version": "x", "mine": 1, "mine": 2}'
    _, got, log, others = update("a key written twice", text)
    check(got.get("mine") == 1 and others.get("OpenLocoland.json.old") == text and "twice" in log, f"twice: the first kept: {log!r}")
    # not JSON: copied aside, written anew, the log says so
    text = b'{"version": "x", "wormholeServers": [ {"name": "a"} '
    after, got, log, others = update("not valid JSON", text)
    check(after == dumps(OURS) and others.get("OpenLocoland.json.old") == text, "invalid JSON: copied aside, written anew")
    check("is not valid JSON" in log and "OpenLocoland.json.old" in log and "written anew" in log, f"invalid JSON: the log: {log!r}")
    # an earlier copy set aside is never overwritten: the next is .old2
    target = tempfile.mkdtemp(prefix="record_old2_")
    try:
        path = os.path.join(target, installer.MANIFEST)
        open(path + ".old", "wb").write(b"earlier")
        open(path, "wb").write(b"[1, 2]")
        with redirect_stdout(io.StringIO()) as log:
            installer.write_record(target, OURS)
        check(open(path + ".old", "rb").read() == b"earlier" and open(path + ".old2", "rb").read() == b"[1, 2]",
              f"not an object: copied aside as .old2 beside an earlier .old: {log.getvalue()!r}")
    finally:
        shutil.rmtree(target, ignore_errors=True)
    # empty: written anew, nothing to keep
    after, _, log, others = update("empty", b"  \r\n")
    check(after == dumps(OURS) and not others and "empty" in log, f"empty: written anew: {log!r}")
    # read-only: replaced all the same, the keys kept
    after, got, log, _ = update("read-only", dumps(mine), read_only=True)
    check(got.get("wormholeServers") == WORMHOLE and got["version"] == OURS["version"], "read-only: written, the keys kept")
    # a record that cannot be read (held by another program): read_record's error is caught (a stand-in raises it)
    real = installer.read_record

    def locked(path):
        raise PermissionError(13, "locked")

    installer.read_record = locked
    try:
        after, _, log, others = update("unreadable", dumps(mine))
        check(after == dumps(OURS) and others.get("OpenLocoland.json.old") == dumps(mine) and "could not be read" in log,
              f"unreadable: copied aside, written anew: {log!r}")
    finally:
        installer.read_record = real
    # read_manifest (an update's earlier version, shortcuts, the Steam folder) reads what the game reads
    target = tempfile.mkdtemp(prefix="record_manifest_")
    try:
        path = os.path.join(target, installer.MANIFEST)
        open(path, "wb").write(codecs.BOM_UTF8 + dumps(mine))
        check((installer.read_manifest(target) or {}).get("version") == "0.2.15-beta.4", "read_manifest: a BOM read")
        open(path, "wb").write(b"[1]")
        check(installer.read_manifest(target) is None, "read_manifest: not an object: None, as no record")
        open(path, "wb").write(b"")
        check(installer.read_manifest(target) is None, "read_manifest: empty: None")
    finally:
        shutil.rmtree(target, ignore_errors=True)


def setup_way():
    """installer.install over a record with the player's keys, the build and everything outside the folder stood in."""
    import build
    target = tempfile.mkdtemp(prefix="record_install_")
    steam = tempfile.mkdtemp(prefix="record_steam_")
    saved = {}

    def fake_build(steam_, staged, **kw):
        open(os.path.join(staged, "Locoland.exe"), "wb").write(b"exe")
        return ["Locoland.exe"]

    for owner, name, value in ((installer, "is_game", lambda f: True), (installer, "steam_files_check", lambda *a: (None, [])),
                               (installer, "game_running", lambda t: False), (installer, "missing_own_files", lambda: []),
                               (installer, "free_space_check", lambda *a: None), (installer, "write_setting", lambda *a: None),
                               (installer, "make_shortcuts", lambda *a, **k: []), (installer, "remember_install", lambda t: None),
                               (installer, "CAPTURED", os.path.join(target, "captured-test")),
                               (build, "steam_exe_original", lambda *a, **k: True), (build, "build", fake_build),
                               (build, "hide", lambda p: None), (build, "move_dgvoodoo_aside", lambda t: None)):
        saved[(owner, name)] = getattr(owner, name)
        setattr(owner, name, value)
    choices = {"cheats": False, "unlock": False, "desktop": False, "start_menu": False, "game_language": "en",
               "lang": "en", "clean": False, "remember": False}
    path = os.path.join(target, installer.MANIFEST)
    try:
        before = dumps(dict(OLDER, wormholeServers=WORMHOLE, playerTestOption="kept-501"))
        open(path, "wb").write(before)
        with redirect_stdout(io.StringIO()) as log:
            installer.install(steam, target, choices, "0.2.15-beta.5")
        first = open(path, "rb").read()
        got = json.loads(first)
        check(got["version"] == "0.2.15-beta.5" and got["wormholeServers"] == WORMHOLE and got["playerTestOption"] == "kept-501",
              "Setup's way: an update keeps wormholeServers and playerTestOption")
        check(list(got)[:len(installer.RECORD_KEYS)] == list(installer.RECORD_KEYS), f"Setup's way: Setup's keys first: {list(got)}")
        check("the player's keys kept: wormholeServers, playerTestOption" in log.getvalue(), "Setup's way: install.log names them")
        with redirect_stdout(io.StringIO()):
            installer.install(steam, target, choices, "0.2.15-beta.5")
        check(open(path, "rb").read() == first, "Setup's way: a second update, the record byte for byte the same")
        keep("setup-way", before, first, log.getvalue())
    finally:
        for (owner, name), value in saved.items():
            setattr(owner, name, value)
        shutil.rmtree(target, ignore_errors=True)
        shutil.rmtree(steam, ignore_errors=True)


def uninstall():
    """Both kinds of uninstall remove the record as before (it is Setup's, GENERATED_FILES); a copy set aside is the
    player's file and stays with the files kept."""
    for keep_files in (True, False):
        target = tempfile.mkdtemp(prefix="record_uninstall_")
        try:
            path = os.path.join(target, installer.MANIFEST)
            open(path, "wb").write(dumps(dict(OURS, wormholeServers=WORMHOLE)))
            open(path + ".old", "wb").write(b"{ not json")
            os.makedirs(os.path.join(target, "maps", "mine"))
            open(os.path.join(target, "maps", "mine", "mine.map"), "wb").write(b"map")
            open(os.path.join(target, "Locoland.exe"), "wb").write(b"exe")
            manifest = installer.read_manifest(target)
            manifest["files"] = ["Locoland.exe"]
            left = installer.remove_install(target, manifest, keep_files)
            if keep_files:
                check(not os.path.exists(path) and os.path.isfile(path + ".old") and
                      sorted(left) == sorted(["OpenLocoland.json.old", os.path.join("maps", "mine", "mine.map")]),
                      f"uninstall keeping the player's files: the record removed, the copy set aside kept: {left}")
            else:
                check(not os.path.exists(target), "uninstall of everything: the folder gone")
        finally:
            shutil.rmtree(target, ignore_errors=True)


def main():
    keys_kept()
    odd_files()
    setup_way()
    uninstall()
    print(f"{checks[0]} checks, {len(failures)} failed")
    print("all passed" if not failures else "FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
