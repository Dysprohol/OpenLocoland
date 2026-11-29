r"""Which edition of the game a copy is: its files compared with the manifests of tools/editions/.

build.py (and so Setup) tells the copy it builds from before anything else: every file of the
game's own entries of the folder's root (the root files and folders that the game or any known
edition has - a DirectDraw wrapper or anything else a player added there is not looked at) is read
and its SHA-256 taken, and the result is compared with every manifest (`tools/editions/<code>.tsv`,
names, sizes and SHA-256 - nothing of the game). The score tables (hiscores, hiscores.txt) are left
out on both sides: a copy played as it is writes its own.

    known      every file the same as one edition's (pt-steam is en-steam byte for byte: both named)
    unknown    the nearest edition, the files no edition has with that content ("not recognised")
               and the edition's files the copy lacks

The result goes into the build's logs\ folder: `edition.txt` (the line LocoFix puts into its
summary and Setup into OpenLocoland.json) and, for an unknown copy, `edition-report.tsv` - every
file read, its size and SHA-256 (the manifests' format, no file contents), which a developer
compares with `tools\editions.py compare <report>`.
"""
import fnmatch
import hashlib
import os

HERE = os.path.dirname(os.path.abspath(__file__))
MANIFESTS = os.path.join(HERE, "editions")
EDITION_FILE = "edition.txt"            # in logs\ of the game folder
REPORT_FILE = "edition-report.tsv"      # in logs\, only for a copy no edition matches
LEFT_OUT = ["unins*", "*.log"]          # an installer's files, logs (as editions.py)
LEFT_OUT_DIRS = {"logs"}
SCORES = {"hiscores", "hiscores.txt"}   # the player's score tables: never compared
# the game's own entries of the root (build.GAME_ROOT_FILES / GAME_ROOT_DIRS); the manifests add theirs
GAME_ROOT_FILES = {"steam.exe", "steam.cfg", "steam_appid.txt", "objects.res", "strings.ini"}
GAME_ROOT_DIRS = {"cursores", "fonts", "maps", "music", "vid", "video", "wav"}


def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def read_manifest(path):
    """(meta {code, source, captured}, files {path: (size, sha)}) of a manifest or a report, or None."""
    try:
        lines = open(path, encoding="utf-8").read().splitlines()
    except OSError:
        return None
    meta, files = {}, {}
    for line in lines:
        if line.startswith("# ") and "\t" in line:
            key, value = line[2:].split("\t", 1)
            meta[key] = value
        elif line and not line.startswith("#") and not line.startswith("path\t"):
            parts = line.split("\t")
            if len(parts) != 3 or not parts[1].isdigit() or len(parts[2]) != 64:
                return None   # not a manifest
            files[parts[0]] = (int(parts[1]), parts[2])
    return meta, files


def manifests(folder=MANIFESTS):
    """{code: (meta, files)} of every manifest in `folder`."""
    out = {}
    try:
        names = sorted(os.listdir(folder))
    except OSError:
        return out
    for name in names:
        if name.endswith(".tsv"):
            m = read_manifest(os.path.join(folder, name))
            if m:
                out[name[:-4]] = m
    return out


def compared(files):
    """`files` without the score tables, keyed by the lower-case path: {path: (size, sha, path as written)}."""
    return {p.lower(): (v[0], v[1], p) for p, v in files.items() if os.path.basename(p).lower() not in SCORES}


def root_entries(known):
    """The root's files and folders that are looked at: the game's own and every one a manifest has."""
    files, dirs = set(GAME_ROOT_FILES), set(GAME_ROOT_DIRS)
    for _, m in known.items():
        for p in m[1]:
            parts = p.lower().replace("/", "\\").split("\\")
            (dirs if len(parts) > 1 else files).add(parts[0])
    return files, dirs


def scan(folder, known):
    """{relative path: (size, sha256)} of the copy's files that are compared (the root entries of
    root_entries; installers' files, logs and the score tables left out)."""
    root_files, root_dirs = root_entries(known)
    out = {}
    for directory, dirs, names in os.walk(folder):
        rel_dir = os.path.relpath(directory, folder)
        if rel_dir == ".":
            dirs[:] = [d for d in dirs if d.lower() in root_dirs]
        dirs[:] = [d for d in dirs if d.lower() not in LEFT_OUT_DIRS]
        for name in names:
            low = name.lower()
            if rel_dir == "." and low not in root_files:
                continue
            if low in SCORES or any(fnmatch.fnmatch(low, p) for p in LEFT_OUT):
                continue
            path = os.path.join(directory, name)
            rel = os.path.normpath(os.path.join(rel_dir, name)) if rel_dir != "." else name
            try:
                out[rel] = (os.path.getsize(path), sha256(path))
            except OSError:
                pass   # unreadable: the build says so when it needs the file
    return out


def compare(files, known):
    """The copy's `files` against every edition: a list of (code, changed, only_copy, only_edition)
    sorted nearest first, each a list of paths (as the copy writes them, or the edition's)."""
    mine = compared(files)
    rows = []
    for code, (_, other) in known.items():
        theirs = compared(other)
        changed = sorted(v[2] for p, v in mine.items() if p in theirs and theirs[p][1] != v[1])
        only_copy = sorted(v[2] for p, v in mine.items() if p not in theirs)
        only_edition = sorted(v[2] for p, v in theirs.items() if p not in mine)
        rows.append((code, changed, only_copy, only_edition))
    rows.sort(key=lambda r: (len(r[1]) + len(r[2]) + len(r[3]), len(r[1]), r[0]))
    return rows


def not_recognised(files, known):
    """The copy's files whose content no edition has at that path."""
    seen = {}
    for _, (_, other) in known.items():
        for p, v in other.items():
            seen.setdefault(p.lower(), set()).add(v[1])
    return sorted(p for p, v in compared(files).items() if v[1] not in seen.get(p, ()))


def identify(folder, known=None):
    """What the copy in `folder` is: a dict with `code` (the edition, or None), `same` (other
    editions with the very same files), `nearest`, `differ` (the files of the nearest that differ,
    the copy has more or lacks), `unrecognised`, `missing`, `files` (the scan) and `line`, the
    one line said in the logs."""
    known = manifests() if known is None else known
    files = scan(folder, known)
    if not known:
        return {"code": None, "same": [], "nearest": None, "differ": [], "unrecognised": [], "missing": [],
                "files": files, "line": f"not compared - no manifests of the editions ({len(files)} files read)"}
    rows = compare(files, known)
    exact = [r[0] for r in rows if not (r[1] or r[2] or r[3])]
    nearest = rows[0]
    unrecognised = not_recognised(files, known)
    result = {"code": exact[0] if exact else None, "same": exact[1:], "nearest": nearest[0],
              "differ": nearest[1] + nearest[2] + nearest[3], "unrecognised": unrecognised,
              "missing": nearest[3], "files": files}
    if exact:
        source = known[exact[0]][0].get("source", "")
        also = f", the same files as {', '.join(exact[1:])}" if exact[1:] else ""
        result["line"] = f"{exact[0]} ({source}{also}; {len(files)} files, all as that edition has them)"
    else:
        n, k = len(unrecognised), len(nearest[1]) + len(nearest[2])
        missing = f", {len(nearest[3])} of its files missing" if nearest[3] else ""
        result["line"] = (f"unknown copy - nearest {nearest[0]} ({k} file{'' if k == 1 else 's'} differ{'s' if k == 1 else ''}"
                          f"{missing}); {n} file{'' if n == 1 else 's'} not recognised")
    return result


def write_report(path, files):
    """The copy's files in the manifests' format: relative path, size, SHA-256 (no contents)."""
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# A copy of the game no known edition matches: every file read, its size and SHA-256 "
                "(tools/editions.py compare)\n")
        f.write(f"# files\t{len(files)}\n")
        f.write("path\tsize\tsha256\n")
        for p in sorted(files, key=str.lower):
            f.write(f"{p}\t{files[p][0]}\t{files[p][1]}\n")


def record(result, logs_folder):
    """edition.txt (the line, then the code or "unknown") into `logs_folder`, and for an unknown copy
    edition-report.tsv beside it; a known copy's folder keeps no older report."""
    os.makedirs(logs_folder, exist_ok=True)
    with open(os.path.join(logs_folder, EDITION_FILE), "w", encoding="utf-8", newline="\r\n") as f:
        f.write(result["line"] + "\n" + (result["code"] or "unknown") + "\n")
    report = os.path.join(logs_folder, REPORT_FILE)
    if result["code"]:
        try:
            os.remove(report)
        except OSError:
            pass
    else:
        write_report(report, result["files"])
