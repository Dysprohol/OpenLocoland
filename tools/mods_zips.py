r"""Mods and custom maps that come as zips, as the game takes them in when it starts: src/LocoFix/mods_zips.h, rule for
rule (docs/dev/mods.md "Mods as zips"); tools/test_mods.py compares the two on the same folders.

    python tools\mods_zips.py <game folder>

takes in the zips lying in <game>\mods and <game>\maps as the game would - a map by a plain copy into maps\<name>\
(the game uses the editor's import there, which renames the map's files for a folder of another name) - and prints
the log's lines, then "not taken <n>".
"""
import os
import shutil
import sys
import time
import zlib
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import res_tool  # noqa: E402

MAX_ZIP = 100 << 20
MAX_TOTAL = 200 << 20
MAX_FILE = 64 << 20
MAX_FILES = 4000
MAX_DEPTH = 8

FINE, SKIPPED, REFUSED = 0, 1, 2
DEVICES = {"con", "prn", "aux", "nul", "conin$", "conout$", "clock$"} | {f"com{i}" for i in range(10)} | {f"lpt{i}" for i in range(10)}
MOD_KINDS = (".ini", ".tsv", ".json", ".txt", ".lgc", ".vid", ".png", ".bmp", ".jpg", ".jpeg", ".wav")
TAKEN, SAME, REPLACED, OLDER, SAME_AS, WAITS = "taken", "same", "replaced", "older", "same-as", "waits"
DONE = (TAKEN, SAME, REPLACED, OLDER, SAME_AS)


def name_part(p):
    """One part of a file's path in a zip: REFUSED, SKIPPED or FINE, as mods_zips.h's name_part."""
    if p.strip(". ") == "" or ":" in p:
        return REFUSED
    if p.split(".")[0].lower().rstrip(" ") in DEVICES:
        return REFUSED
    if len(p) > 64 or p[-1] in ". ":
        return SKIPPED
    if any(ord(c) < 32 or ord(c) >= 127 or c in '<>"|?*' for c in p):
        return SKIPPED
    return FINE


def ends_with(name, ext):
    low = name.lower()
    return len(low) > len(ext) and low.endswith(ext)


def junk(path):
    """What a system leaves in a folder it shows (mods_zips.h junk): left out quietly, at any depth."""
    for part in split(path):
        low = part.lower()
        if low in ("__macosx", "desktop.ini", "thumbs.db", "ehthumbs.db", ".ds_store") or low.startswith("._"):
            return True
    return False


def mod_file(name):
    return not junk(name) and any(ends_with(name, k) for k in MOD_KINDS)


def map_file(name):
    return mod_file(name) or ends_with(name, ".map") or ends_with(name, ".mods") or ends_with(name, ".lst") \
        or ends_with(name, ".lakes") or ends_with(name, ".band") or any(ends_with(name, k) for k in (".ogg", ".dat", ".csv"))


def split(name):
    return name.replace("\\", "/").split("/")


def by_name(names):
    return sorted(names, key=lambda n: (n.lower(), n))


def zips_of(folder):
    if not os.path.isdir(folder):
        return []
    return by_name([n for n in os.listdir(folder) if ends_with(n, ".zip") and not os.path.isdir(os.path.join(folder, n))])


def listed(names):
    out = ", ".join(names[:5])
    return out + ", ..." if len(names) > 5 else out


class Thing:
    def __init__(self, is_map, id_, prefix):
        self.map, self.id, self.prefix = is_map, id_, prefix
        self.files = []      # [(rel with backslashes, name in the zip)]
        self.skipped = []
        self.data = {}       # a map's files: rel -> bytes
        self.temp = ""
        self.version = ""
        self.outcome = None
        self.line = ""


class Zip:
    def __init__(self, game, where, name):
        self.where, self.name = where, name
        self.label = where + "\\" + name
        self.path = os.path.join(game, where, name)
        self.error = ""
        self.things = []
        self.outside = []


def sizes_fit(method, packed, size):
    """A file's packed size against its declared size (zip_read.cpp sizes_fit)."""
    if method == 0:
        return size == packed
    if method != 8:
        return True
    return size <= packed * 1032 + 1024 and packed <= size + size // 16 + 1024


def scan(z, zf, zip_size=None):
    """The zip's mods and maps and their files; z.error when it is not taken at all (mods_zips.h scan)."""
    # the names as the zip writes them (orig_filename: zipfile turns a '\\' into '/' on Windows), as mods_zips.h reads them
    infos = [i for i in zf.infolist() if not i.orig_filename.endswith("/") and not i.orig_filename.endswith("\\")]
    packed_total = 0
    for i in infos:   # zip_read.cpp list_zip: no file's data far from its size, all of them in the zip once
        packed_total += i.compress_size
        if not sizes_fit(i.compress_type, i.compress_size, i.file_size) or (zip_size is not None and packed_total > zip_size):
            z.error = "the zip is damaged"
            return
    if len(infos) > MAX_FILES:
        z.error = "it has more than 4000 files"
        return
    paths, total = [], 0
    for i in infos:
        if i.file_size > MAX_FILE:
            z.error = "a file in it is bigger than 64 MB: " + i.orig_filename
            return
        total += i.file_size
        parts = split(i.orig_filename)
        kinds = [name_part(p) for p in parts]
        if REFUSED in kinds:
            z.error = "a file's name in it points outside its folder, to a drive or a device: " + i.orig_filename
            return
        if junk(i.orig_filename):
            continue
        paths.append((i.orig_filename, parts, SKIPPED in kinds))
    if total > MAX_TOTAL:
        z.error = "it unpacks to more than 200 MB"
        return
    candidates = []   # [depth, key, prefix, id, map, length of the map's name]
    stem = z.name[:-4]
    for name, parts, _ in paths:
        depth = len(parts) - 1
        if depth > 2:
            continue
        file = parts[-1].lower()
        mod = file in ("mod.ini", "mod.json")
        is_map = not mod and len(file) > 4 and ends_with(file, ".map")
        if not mod and not is_map:
            continue
        prefix = "".join(p + "/" for p in parts[:depth])
        key = prefix.lower()
        same = next((c for c in candidates if c[1] == key), None)
        if same is not None:
            if mod and same[4]:
                same[:] = [depth, key, prefix, parts[depth - 1] if depth else stem, False, 0]
            elif is_map and same[4] and len(name) < same[5]:
                same[3], same[5] = parts[-1][:-4], len(name)
            continue
        if mod:
            candidates.append([depth, key, prefix, parts[depth - 1] if depth else stem, False, 0])
        else:
            candidates.append([depth, key, prefix, parts[-1][:-4], True, len(name)])
    candidates.sort(key=lambda c: (c[0], c[1].encode("latin-1", "replace")))
    for c in candidates:
        if any(c[1].startswith(t.prefix.lower()) for t in z.things):
            continue
        z.things.append(Thing(c[4], c[3], c[2]))
    for name, parts, skip in paths:
        low = name.replace("\\", "/").lower()   # mods_zips.h slashed: a folder written with '\\' (Compress-Archive)
        owner = None
        for t in z.things:
            if low.startswith(t.prefix.lower()) and (owner is None or len(t.prefix) > len(owner.prefix)):
                owner = t
        if owner is None:
            z.outside.append(name)
            continue
        rel = parts[len(split(owner.prefix)) - 1:]
        path = "\\".join(rel)
        fits = not skip and len(rel) <= MAX_DEPTH
        if owner.map:
            fits = fits and (map_file(path) if len(rel) == 1 else len(rel) >= 3 and rel[0].lower() == "mods" and mod_file(path))
        else:
            fits = fits and mod_file(path)
        fits = fits and all(f[0].lower() != path.lower() for f in owner.files)
        if fits:
            owner.files.append((path, name))
        else:
            owner.skipped.append(name)


def read(path):
    try:
        with open(path, "rb") as f:
            return f.read()
    except OSError:
        return None


def write_whole(path, data):
    try:
        os.makedirs(os.path.dirname(path), exist_ok=True)
        with open(path, "wb") as f:
            f.write(data)
        return True
    except OSError:
        return False


def same_files(t, a, b):
    for rel, _ in t.files:
        x, y = read(os.path.join(a, rel)), read(os.path.join(b, rel))
        if x is None or y is None or x != y:
            return False
    return True


def is_mod(folder):
    return os.path.isfile(os.path.join(folder, "mod.ini")) or os.path.isfile(os.path.join(folder, "mod.json"))


def version_in(folder):
    return (res_tool.manifest_of(folder)[0].get("version") or "").strip(res_tool.SPACE)


def shown(v):
    return v if v else "no version"


def free_name(folder, stem, ext):
    name, k = stem + ext, 2
    while os.path.exists(os.path.join(folder, name)):
        name, k = f"{stem} ({k}){ext}", k + 1
    return name


# mods_zips.h move_retrying (629): a move denied or in use - a file just written held a moment by a virus scanner or the
# indexer - tried again, MOVE_TRIES tries MOVE_PAUSE_MS apart; MOVES_RETRIED counts the moves that needed more than one.
MOVE_TRIES = 8
MOVE_PAUSE_MS = 50
MOVES_RETRIED = [0]


def move(a, b):
    if os.path.exists(b):
        return False
    for k in range(1, MOVE_TRIES + 1):
        try:
            os.rename(a, b)
            if k > 1:
                MOVES_RETRIED[0] += 1
            return True
        except PermissionError:   # ERROR_ACCESS_DENIED (5) and ERROR_SHARING_VIOLATION (32)
            if k == MOVE_TRIES:
                return False
            time.sleep(MOVE_PAUSE_MS / 1000)
        except OSError:
            return False
    return False


def take(game, take_map):
    """The zips of <game>\\mods and <game>\\maps taken in; maps through take_map(thing) -> (outcome, line).
    ([lines], how many zips of mods or maps were left where they lie)."""
    lines, not_taken = [], 0
    zips = [Zip(game, where, n) for where in ("mods", "maps") for n in zips_of(os.path.join(game, where))]
    mods = os.path.join(game, "mods")
    unpacking = os.path.join(mods, ".zips", ".unpacking")
    if os.path.isdir(unpacking):
        shutil.rmtree(unpacking, ignore_errors=True)
    if not zips:
        return lines, not_taken
    temp_count = 0
    for z in zips:
        try:
            size = os.path.getsize(z.path)
        except OSError:
            z.error = "it cannot be read"
            continue
        if size > MAX_ZIP:
            z.error = "it is bigger than 100 MB"
            continue
        try:
            zf = zipfile.ZipFile(z.path)
        except zipfile.BadZipFile as e:
            z.error = "it is not a zip file" if str(e) == "File is not a zip file" else "the zip is damaged"
            continue
        except OSError:
            z.error = "it cannot be read"
            continue
        with zf:
            scan(z, zf, size)
            if z.error or not z.things:
                continue
            wanted = {name for t in z.things for _, name in t.files}
            data = {}
            try:
                for i in zf.infolist():
                    if i.orig_filename in wanted and i.orig_filename not in data:
                        data[i.orig_filename] = zf.read(i)
                        if len(data[i.orig_filename]) != i.file_size:
                            raise zipfile.BadZipFile("not its declared size")
            except (zipfile.BadZipFile, zlib.error, OSError, EOFError, NotImplementedError, RuntimeError):
                z.error = "the zip is damaged"
                continue
        for t in z.things:
            for rel, name in t.files:
                if name not in data:
                    continue
                if t.map:
                    t.data[rel] = data[name]
                elif t.outcome is None:
                    if not t.temp:
                        temp_count += 1
                        t.temp = os.path.join(unpacking, str(temp_count), t.id)
                    if not write_whole(os.path.join(t.temp, rel), data[name]):
                        t.outcome, t.line = WAITS, f"the mod {t.id} not taken: mods\\ cannot be written"
            if not t.map and t.outcome is None and (name_part(t.id) != FINE or t.id[0] in "._" or not t.temp):
                t.outcome, t.line = WAITS, f"the mod {t.id} not taken: its name cannot be a mod's folder in mods\\"
            if t.map:
                t.outcome, t.line = take_map(t)
                t.data = {}
    ids = []
    for z in zips:
        for t in z.things:
            if not t.map and t.outcome is None and t.id.lower() not in ids:
                ids.append(t.id.lower())
    for id_ in ids:
        group = []
        for z in zips:
            for t in z.things:
                if not t.map and t.outcome is None and t.id.lower() == id_:
                    t.version = version_in(t.temp)
                    group.append((z, t))
        best = 0
        for i in range(1, len(group)):
            if res_tool.version_of(group[i][1].version) > res_tool.version_of(group[best][1].version):
                best = i
        wz, w = group[best]
        ambiguous = False
        for i, (z, t) in enumerate(group):
            if i == best:
                continue
            if res_tool.version_of(t.version) < res_tool.version_of(w.version):
                t.outcome = OLDER
                t.line = f"the mod {t.id} ({shown(t.version)}) not needed: {wz.label} has a newer one ({shown(w.version)})"
            elif same_files(t, t.temp, w.temp) and same_files(w, w.temp, t.temp):
                t.outcome, t.line = SAME_AS, f"the mod {t.id} is the same as in {wz.label}"
            else:
                t.outcome = WAITS
                t.line = (f"the mod {t.id} not taken: {wz.label} has it too, the same version ({shown(t.version)}) with other files - "
                          "keep one of the two zips")
                if not ambiguous:
                    ambiguous = True
                    w.outcome = WAITS
                    w.line = (f"the mod {w.id} not taken: {z.label} has it too, the same version ({shown(w.version)}) with other files - "
                              "keep one of the two zips")
        if ambiguous:
            continue
        folder = os.path.join(mods, w.id)
        if not os.path.exists(folder):
            if move(w.temp, folder):
                w.outcome, w.line = TAKEN, f"the mod {w.id} taken in: mods\\{w.id}"
            else:
                w.outcome, w.line = WAITS, f"the mod {w.id} not taken: mods\\{w.id} cannot be written"
        elif not os.path.isdir(folder) or not is_mod(folder):
            w.outcome = WAITS
            w.line = (f"the mod {w.id} not taken: mods\\{w.id} is there and is not a mod - rename or remove it, and the game takes "
                      "the zip in at its next start")
        elif same_files(w, w.temp, folder):
            w.outcome, w.line = SAME, f"the mod {w.id} is in mods\\{w.id} already, the same files"
        else:
            had = version_in(folder)
            if res_tool.version_of(w.version) > res_tool.version_of(had):
                kept = free_name(os.path.join(mods, ".zips"), w.id + " " + (had if had else "old"), "")
                if move(folder, os.path.join(mods, ".zips", kept)):
                    if move(w.temp, folder):
                        w.outcome = REPLACED
                        w.line = (f"the mod {w.id} taken in: its version {w.version} replaces {shown(had)} in mods\\{w.id}, "
                                  f"the old folder is kept as mods\\.zips\\{kept}")
                    else:
                        move(os.path.join(mods, ".zips", kept), folder)
                        w.outcome, w.line = WAITS, f"the mod {w.id} not taken: mods\\{w.id} cannot be written"
                else:
                    w.outcome, w.line = WAITS, f"the mod {w.id} not taken: mods\\{w.id} cannot be moved (is a file of it open?)"
            else:
                w.outcome = WAITS
                w.line = (f"the mod {w.id} not taken: mods\\{w.id} has other files and is not older ({shown(had)}, the zip's "
                          f"{shown(w.version)}) - rename or remove that folder, and the game takes the zip in at its next start")
    for z in zips:
        if z.error:
            lines.append(f"{z.label}: not taken - {z.error}")
            not_taken += 1
            continue
        if not z.things:
            lines.append(f"{z.label}: no mod or map in it (no mod.ini, mod.json or .map) - left as it is")
            continue
        every = True
        for t in z.things:
            if t.skipped:
                lines.append(f"{z.label}: {t.id}: {len(t.skipped)} file(s) left in the zip, not {'a map' if t.map else 'a mod'}'s data: "
                             + listed(t.skipped))
            lines.append(f"{z.label}: {t.line}")
            every = every and t.outcome in DONE
        if z.outside:
            lines.append(f"{z.label}: {len(z.outside)} file(s) of no mod or map left in the zip: {listed(z.outside)}")
        if not every:
            lines.append(f"{z.label}: stays where it is (not all of it taken in)")
            not_taken += 1
            continue
        folder = os.path.join(game, z.where, ".zips")
        put = free_name(folder, z.name[:-4], ".zip")
        try:
            os.makedirs(folder, exist_ok=True)
            ok = move(z.path, os.path.join(folder, put))
        except OSError:
            ok = False
        lines.append(f"{z.label}: moved to {z.where}\\.zips\\{put}" if ok else
                     f"{z.label}: cannot be moved to {z.where}\\.zips - it is looked at again at the next start")
    if os.path.isdir(unpacking):
        shutil.rmtree(unpacking, ignore_errors=True)
    return lines, not_taken


def copy_map(game):
    """The plain map taker of the tests (tools/test_mods.cpp's): maps\\<name>\\ written when there is none."""
    def taker(t):
        folder = os.path.join(game, "maps", t.id)
        if not os.path.exists(folder):
            for rel, data in t.data.items():
                if not write_whole(os.path.join(folder, rel), data):
                    return WAITS, f"the map {t.id} not taken: maps\\{t.id} cannot be written"
            return TAKEN, f"the map {t.id} taken in: maps\\{t.id}"
        same = all(read(os.path.join(folder, rel)) == data for rel, data in t.data.items())
        return (SAME, f"the map {t.id} is in maps\\{t.id} already, the same files") if same else \
            (WAITS, f"the map {t.id} not taken: maps\\{t.id} has other files")
    return taker


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    found, left = take(sys.argv[1], copy_map(sys.argv[1]))
    for line in found:
        print(line)
    print(f"not taken {left}")
