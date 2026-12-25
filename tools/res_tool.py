r"""objects.res as editable tables: unpack to TSV files, pack back, apply partial overrides.

    python tools\res_tool.py unpack <objects.res> <folder>
    python tools\res_tool.py pack <folder> <objects.res>
    python tools\res_tool.py apply <objects.res> <override folder> <output objects.res>
    python tools\res_tool.py mods <objects.res> <mods folder> <output objects.res> [<numbers.tsv>] [--maps <maps folder>]
    python tools\res_tool.py restool-unpack <objects.res> <folder>
    python tools\res_tool.py restool-pack <folder> <objects.res>
    python tools\res_tool.py show <mod folder> <name>

unpack writes one TSV per table (UTF-8, tab-separated, a header row of column names):

  objects.tsv     OBJ chunk, one row per object type (VID), in file order
  animations.tsv  OBJ chunk, the 17 per-animation entries of each object; only the
                  entries that are not all zero (a missing row is all zero)
  weapons.tsv     WEAP chunk, 55 records
  constants.tsv   CNST chunk, 26 ints (meaning unknown)
  sounds.tsv      SFX chunk, one row per sound

The columns are the fields of the records in file order, named as in re/types.txt (struct
Vid, Weapon), with values as they are stored in the file (not as the engine converts them
when loading, e.g. speed in px/s). Unknown bytes are kept as hex columns, so nothing is
lost: unpack checks that packing the tables gives back the same file byte for byte and
refuses otherwise. Lines starting with # are comments.

apply takes a folder with TSV files named like the tables, each with only the rows and
columns to change: the key columns (nvid; nvid + anim; index) and any others. An empty
cell keeps the value. A row with an nvid not in objects.res adds a new object type (the
columns it leaves out are 0 / empty); a row with the next free index adds a weapon or a
sound. build.py applies game/objects.override/ this way (see DEVELOPERS.md "Data formats").

restool-unpack writes the same data as RESTool's four text files (OBJ.ini, WEAP.ini, SFX.ini, CNST.ini: its
"gen0" layout, Locoland's) and restool-pack reads them back; a mod may hold such files instead of its tables
(docs/dev/mods.md "RESTool's files").

show prints everything a mod says about one of its things - its values, animations, weapon, linked parts, palette,
names and icon - each with the file and row it comes from (docs/dev/mods.md "One thing in one view").
"""
import copy
import decimal
import json
import math
import os
import re
import struct
import sys

ENCODING = "cp1251"     # object names and file names in objects.res

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mod_fields  # noqa: E402

# The engine's names of values and the tables' columns come from the one description of the fields (mod_fields.py; the
# same made into mods_merge.h's mod_fields.h): see there what each is.
ANIMATIONS = mod_fields.ANIMATIONS
ANIMATION_ALIASES = mod_fields.ANIMATION_ALIASES
ANIMATION_ERROR = "animation is 0-16 or one of " + ", ".join(ANIMATIONS + list(ANIMATION_ALIASES))
CLASSES = {0: "TERRAIN", 1: "OBJECT", 2: "UNIT", 3: "BUILDING", 4: "AVIA", 5: "CANNON",
           6: "PRIMITIVE", 9: "SPRITE", 10: "FRAME", 12: "LINKER", 19: "TEXT",
           20: "CIV_ROBOT", 21: "ENGINE", 22: "RAIL", 23: "REGION", 24: "DEPO",
           25: "CREATURE", 26: "BALLOON", 27: "MISSILE"}   # B_... of export.lgc: class_name() gives these
CLASS_NAMES = mod_fields.CLASS_NAMES   # every value's spellings, the first the one unpack writes
SPRITE_TYPES, OBJECT_FLAGS = mod_fields.SPRITE_TYPES, mod_fields.OBJECT_FLAGS   # sets of bits: names joined by | or +
WEAPON_FLAGS, BEHAVES = mod_fields.WEAPON_FLAGS, mod_fields.BEHAVES
SETS = {k: (names, what) for k, (names, what, _) in mod_fields.SETS.items()}   # kind -> (names, what a name is)


def _kind(x):
    return x.kind + str(x.size) if x.kind == "b" else x.kind


# Field kinds: i int, h int shown in hex, f float, c class (B_ name or number), b<n> n raw
# bytes in hex, u o w e r sets of bits (SETS). A field is (column, kind).
OBJ_HEAD = [(x.name, _kind(x)) for x in mod_fields.FIELDS["objects"] if 0 <= x.offset < 0x250]
OBJ_ANIM = [(x.name, _kind(x)) for x in mod_fields.FIELDS["animations"]]   # 17 of each, in turn
OBJ_TAIL = [(x.name, _kind(x)) for x in mod_fields.FIELDS["objects"] if x.offset >= 0x250]   # then imageFile
WEAPON = [(x.name, _kind(x)) for x in mod_fields.FIELDS["weapons"]]
SOUND_FILES = 8

COLUMNS = {t: mod_fields.columns(t) for t in ("objects", "animations", "weapons", "constants", "sounds")}   # what a mod gives
# the game's own file: unpack, pack, a map's vids.tsv - without the fields OpenLocoland keeps beside the record (mod_fields.OWN)
RECORD_COLUMNS = {t: mod_fields.record_columns(t) for t in ("objects", "animations", "weapons", "constants", "sounds")}
KEYS = {t: [k.name for k in mod_fields.KEYS[t]] for t in ("objects", "animations", "weapons", "constants", "sounds")}
CHUNKS = [b"OBJ ", b"CNST", b"WEAP", b"SFX "]   # order in objects.res


class DataError(Exception):
    pass


# ---------------------------------------------------------------- values -----

def show(kind, raw):
    """Text of a field stored as `raw` bytes."""
    if kind == "f":
        v = struct.unpack("<f", raw)[0]
        if math.isfinite(v):
            for p in range(1, 10):
                s = f"{v:.{p}g}"
                if struct.pack("<f", float(s)) == raw:
                    plain = format(decimal.Decimal(s), "f")    # 300, not 3e+02
                    return plain if len(plain) <= 16 else s
        return "0x%08x" % struct.unpack("<I", raw)[0]
    if kind[0] == "b":
        return "" if not any(raw) else raw.hex()
    if kind == "g":
        return colour_text(raw)
    v = struct.unpack("<i", raw)[0]
    if kind == "h":
        return "0x%x" % (v & 0xffffffff)
    if kind == "c":
        return CLASS_NAMES[v][0] if v in CLASS_NAMES else str(v)
    if kind in SETS:
        return set_text(kind, v & 0xffffffff)
    return str(v)


def set_text(kind, v):
    """The names of a set's bits joined by |, the bits without a name as one hex number after them."""
    names = SETS[kind][0]
    parts = [n[0] for b, n in names.items() if v & b]
    rest = v & ~sum(b for b in names if v & b)
    if rest or not parts:
        parts.append("0x%x" % rest if rest else "0")
    return "|".join(parts)


def set_value(kind, text):
    """The value of a set's cell: names and numbers joined by | or +; a number alone as it is. ValueError naming the
    part that is neither, with the names allowed."""
    names, what = SETS[kind]
    by_name = {n.upper(): b for b, ns in names.items() for n in ns}
    alone = mod_int(text.strip(SPACE))
    if alone is not None:
        return alone
    parts = text.replace("+", "|").split("|")   # RESTool joins with +
    v = 0
    for part in parts:
        p = part.strip(SPACE)
        if p.upper() in by_name:
            v |= by_name[p.upper()]
            continue
        n = mod_int(p)
        if n is None:
            raise ValueError(f"'{p}' is not {what} ({', '.join(ns[0] for ns in names.values())}) nor a number")
        if len(parts) == 1:
            return n
        if not -0x80000000 <= n <= 0xffffffff:
            raise ValueError("does not fit in 32 bits")
        v |= n & 0xffffffff
    return v


def class_value(text):
    """A class: one of its names or a number; None when it is neither."""
    names = {n.upper(): v for v, ns in CLASS_NAMES.items() for n in ns}
    u = text.strip(SPACE).upper()
    return names[u] if u in names else mod_int(text)


def class_name(text):
    """The class of a cell as the game's header names it (ENGINE), or its number as text ("8") - for the
    tools that look at classes, whichever spelling the table has."""
    v = class_value(text)
    return CLASSES.get(v, str(v))


CLASS_ERROR = "not a class (" + ", ".join(ns[0] for ns in CLASS_NAMES.values()) + ") nor a number"


def parse_int(text):
    t = text.strip().lower()
    neg = t.startswith("-")
    if neg:
        t = t[1:]
    v = int(t, 16) if t.startswith("0x") else int(t)
    return -v if neg else v


def parse_int_as_game(text):
    """mods_merge.h parse_int to the letter: ASCII digits (0x hex), one - then one + in front, the C++ trim's spaces; None
    when it is not one (int() takes "--5" after the - is cut, and digits of other scripts)."""
    t = text.strip(" \t\r\n\v\f").lower()
    neg = t.startswith("-")
    if neg:
        t = t[1:]
    if t.startswith("+"):
        t = t[1:]
    base = 10
    if len(t) > 2 and t.startswith("0x"):
        base, t = 16, t[2:]
    digits = "0123456789abcdef"[:base]
    if not t or any(c not in digits for c in t):
        return None
    v = 0
    for c in t:
        v = min(v * base + digits.index(c), 0x1ffffffff)
    return -v if neg else v


def store(kind, text):
    """Bytes of a field from its text."""
    if kind == "f":
        if text.lower().startswith("0x"):
            return struct.pack("<I", int(text, 16))
        return struct.pack("<f", float(text))
    if kind[0] == "b":
        n = int(kind[1:])
        raw = bytes.fromhex(text) if text else bytes(n)
        if len(raw) != n:
            raise ValueError(f"needs {n} bytes in hex")
        return raw
    if kind == "c":
        v = class_value(text)
        if v is None:
            raise ValueError(CLASS_ERROR)
    elif kind in SETS:
        v = set_value(kind, text)
    else:
        v = parse_int(text)
    if not -0x80000000 <= v <= 0xffffffff:
        raise ValueError("does not fit in 32 bits")
    return struct.pack("<I", v & 0xffffffff)


def field(row, column, kind, empty=None):
    """Bytes of a cell; `empty` stands for an empty cell. The error names the column."""
    text = row[column] or empty or ""
    try:
        return store(kind, text)
    except (ValueError, KeyError) as e:
        raise ValueError(f"{column} {text!r}: {e}") from None


def show_text(raw):
    s = raw.decode(ENCODING)
    if any(ch in s for ch in "\t\r\n"):
        raise DataError(f"text with a tab or line break: {s!r}")
    return s


def store_text(text):
    return text.encode(ENCODING) + b"\0"


def anim_index(text):
    t = text.strip().upper()
    if t.startswith("ANI_"):
        t = t[4:]
    if t in ANIMATIONS:
        return ANIMATIONS.index(t)
    if t in ANIMATION_ALIASES:
        return ANIMATION_ALIASES[t]
    i = int(t)
    if not 0 <= i < len(ANIMATIONS):
        raise ValueError(ANIMATION_ERROR)
    return i


# --------------------------------------------------------------- container ---

def read_chunks(data, kind=b"DATA"):
    """[(id, header flags, extra, [record bytes])] of a RES file with the record layer."""
    if data[:4] != b"RES " or data[8:12] != kind:
        raise DataError(f"not a RES file of type {kind.decode()}")
    chunks, o = [], 12
    while o < len(data):
        cid = data[o:o + 4]
        size, flags = struct.unpack_from("<II", data, o + 4)
        if not flags & 0x80000000:
            raise DataError(f"chunk {cid!r} has the old header")
        extra, count = struct.unpack_from("<II", data, o + 12)
        records, r, end = [], o + 20, o + 8 + size
        for _ in range(count):
            if r + 4 > end:
                raise DataError(f"chunk {cid!r}: records do not fill it")
            n = struct.unpack_from("<I", data, r)[0]
            records.append(data[r + 4:r + 4 + n])
            r += 4 + n
        if r != end:
            raise DataError(f"chunk {cid!r}: records do not fill it")
        chunks.append((cid, flags, extra, records))
        o = end + (size & 1)
    return chunks


def write_chunks(chunks, kind=b"DATA"):
    """The RES file. Chunks are padded to an even size except the last one; the size in
    the RES header counts the chunks without that padding (as in the shipped files)."""
    body, unpadded = bytearray(), 4
    for i, (cid, flags, extra, records) in enumerate(chunks):
        payload = struct.pack("<III", flags, extra, len(records)) + b"".join(
            struct.pack("<I", len(r)) + r for r in records)
        body += cid + struct.pack("<I", len(payload)) + payload
        unpadded += 8 + len(payload)
        if len(payload) & 1 and i < len(chunks) - 1:
            body += b"\0"
    return b"RES " + struct.pack("<I", unpadded) + kind + bytes(body)


# ------------------------------------------------------------ records/rows ---

def cstring(rec, o):
    e = rec.index(b"\0", o)
    return rec[o:e], e + 1


def object_rows(rec, trailing=False):
    """(objects row, animations rows) of an OBJ record. With `trailing` the bytes after the
    image file name are kept in row["trailing"] (hex) instead of being an error."""
    nvid = struct.unpack_from("<i", rec, 0)[0]
    name, o = cstring(rec, 4)
    row = {"nvid": str(nvid), "name": show_text(name)}
    for col, kind in OBJ_HEAD:
        n = int(kind[1:]) if kind[0] == "b" else 4
        row[col] = show(kind, rec[o:o + n])
        o += n
    anims = rec[o:o + 17 * 4 * len(OBJ_ANIM)]
    o += len(anims)
    for col, kind in OBJ_TAIL:
        row[col] = show(kind, rec[o:o + 4])
        o += 4
    image, o = cstring(rec, o)
    row["imageFile"] = show_text(image)
    if trailing:
        row["trailing"] = rec[o:].hex()
    elif o != len(rec):
        raise DataError(f"object {nvid}: {len(rec) - o} bytes after the image file")
    anim_rows = []
    for a in range(17):
        cells = [anims[(f * 17 + a) * 4:(f * 17 + a) * 4 + 4] for f in range(len(OBJ_ANIM))]
        if any(any(c) for c in cells):
            r = {"nvid": str(nvid), "anim": ANIMATIONS[a]}
            r.update((col, show(kind, c)) for (col, kind), c in zip(OBJ_ANIM, cells))
            anim_rows.append(r)
    return row, anim_rows


def object_record(row, anim_rows):
    rec = bytearray(field(row, "nvid", "i") + store_text(row["name"]))
    for col, kind in OBJ_HEAD:
        rec += field(row, col, kind)
    cells = [[b"\0" * 4] * 17 for _ in OBJ_ANIM]
    for r in anim_rows:
        a = anim_index(r["anim"])
        for f, (col, kind) in enumerate(OBJ_ANIM):
            cells[f][a] = field(r, col, kind, "0")
    for column in cells:
        rec += b"".join(column)
    for col, kind in OBJ_TAIL:
        rec += field(row, col, kind)
    return bytes(rec + store_text(row["imageFile"]) + bytes.fromhex(row.get("trailing", "")))


def sound_row(index, rec):
    row = {"index": str(index), "param": str(rec[0])}
    o = 1
    for i in range(SOUND_FILES):
        s, o = cstring(rec, o)
        row[f"file{i + 1}"] = show_text(s)
    if o != len(rec):
        raise DataError(f"sound {index}: {len(rec) - o} bytes after the files")
    return row


def sound_record(row):
    param = parse_int(row["param"])
    if not 0 <= param <= 255:
        raise ValueError("param is a byte")
    return bytes([param]) + b"".join(store_text(row[f"file{i + 1}"]) for i in range(SOUND_FILES))


def read_tables(data):
    """{table: [row]} of objects.res; a row is {column: text}."""
    chunks = read_chunks(data)
    if [c[0] for c in chunks] != CHUNKS or any(c[1:3] != (0x80000000, 0) for c in chunks):
        raise DataError("unexpected chunks - a different version of objects.res?")
    by_id = {c[0]: c[3] for c in chunks}
    tables = {"objects": [], "animations": []}
    for rec in by_id[b"OBJ "]:
        row, anims = object_rows(rec)
        tables["objects"].append(row)
        tables["animations"] += anims
    (cnst,) = by_id[b"CNST"]
    tables["constants"] = [{"index": str(i), "value": show("i", cnst[i * 4:i * 4 + 4])}
                           for i in range(len(cnst) // 4)]
    tables["weapons"] = []
    for i, rec in enumerate(by_id[b"WEAP"]):
        if len(rec) != 4 * len(WEAPON):
            raise DataError(f"weapon {i}: {len(rec)} bytes")
        row = {"index": str(i)}
        row.update((col, show(kind, rec[j * 4:j * 4 + 4])) for j, (col, kind) in enumerate(WEAPON))
        tables["weapons"].append(row)
    tables["sounds"] = [sound_row(i, rec) for i, rec in enumerate(by_id[b"SFX "])]
    return tables


def check_order(table, rows):
    for i, row in enumerate(rows):
        if row["index"] != str(i):
            raise DataError(f"{table}: index {row['index']} where {i} was expected")


def write_tables(tables):
    """objects.res bytes from the tables. Raises DataError naming the bad cell."""
    def cell(table, row, fn):
        try:
            return fn(row)
        except DataError:
            raise
        except Exception as e:  # noqa: BLE001 - the message names the row
            key = ", ".join(f"{k} {row.get(k)}" for k in KEYS[table])
            raise DataError(f"{table}, {key}: {e}") from None

    anims = {}
    for r in tables["animations"]:
        anims.setdefault(r["nvid"].strip(), []).append(r)
    known = {r["nvid"].strip() for r in tables["objects"]}
    for nvid in anims:
        if nvid not in known:
            raise DataError(f"animations: nvid {nvid} is not in objects")
    for r in tables["animations"]:     # checked first, so that an error names the row
        cell("animations", r, lambda r: [anim_index(r["anim"])] +
             [field(r, col, kind, "0") for col, kind in OBJ_ANIM])
    obj = [cell("objects", r, lambda r: object_record(r, anims.get(r["nvid"].strip(), [])))
           for r in tables["objects"]]
    for t in ("constants", "weapons", "sounds"):
        check_order(t, tables[t])
    cnst = b"".join(cell("constants", r, lambda r: field(r, "value", "i")) for r in tables["constants"])
    weap = [cell("weapons", r, lambda r: b"".join(field(r, col, kind) for col, kind in WEAPON))
            for r in tables["weapons"]]
    sfx = [cell("sounds", r, sound_record) for r in tables["sounds"]]
    return write_chunks([(b"OBJ ", 0x80000000, 0, obj), (b"CNST", 0x80000000, 0, [cnst]),
                         (b"WEAP", 0x80000000, 0, weap), (b"SFX ", 0x80000000, 0, sfx)])


# --------------------------------------------------------------------- TSV ---

def save_tsv(path, columns, rows):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\t".join(columns) + "\n")
        for r in rows:
            f.write("\t".join(r[c] for c in columns) + "\n")


def load_tsv(path):
    """(columns, [(line number, row)]); comment lines (#) and blank lines are skipped."""
    with open(path, encoding="utf-8-sig") as f:
        lines = [(n, line.rstrip("\r\n")) for n, line in enumerate(f, 1)]
    lines = [(n, l) for n, l in lines if l.strip() and not l.startswith("#")]
    if not lines:
        return [], []
    columns = lines[0][1].split("\t")
    rows = []
    for n, line in lines[1:]:
        cells = line.split("\t")
        if len(cells) > len(columns):
            raise DataError(f"{path}:{n}: {len(cells)} cells, {len(columns)} columns")
        cells += [""] * (len(columns) - len(cells))
        rows.append((n, dict(zip(columns, cells))))
    return columns, rows


def unpack(res_path, folder):
    data = open(res_path, "rb").read()
    tables = read_tables(data)
    if write_tables(tables) != data:
        raise DataError(f"{res_path} would not pack back to the same bytes")
    os.makedirs(folder, exist_ok=True)
    for t, rows in tables.items():
        save_tsv(os.path.join(folder, t + ".tsv"), RECORD_COLUMNS[t], rows)
    return tables


def pack(folder, res_path):
    tables = {}
    for t, columns in RECORD_COLUMNS.items():
        path = os.path.join(folder, t + ".tsv")
        cols, rows = load_tsv(path)
        missing = [c for c in columns if c not in cols]
        if missing:
            raise DataError(f"{path}: missing columns {', '.join(missing)}")
        tables[t] = [r for _, r in rows]
    data = write_tables(tables)
    open(res_path, "wb").write(data)
    return data


# --------------------------------------------------------------- overrides ---

def apply_overrides(tables, folder):
    """Applies the override TSVs in `folder` to `tables` (in place). Returns the number of
    changed cells."""
    changed = 0
    # objects first: a new object type has to exist before its animations
    for name in sorted(os.listdir(folder), key=lambda n: (n.lower() != "objects.tsv", n)):
        table, ext = os.path.splitext(name)
        path = os.path.join(folder, name)
        if ext.lower() != ".tsv":
            continue
        if table not in RECORD_COLUMNS:
            raise DataError(f"{path}: no table {table} (tables: {', '.join(RECORD_COLUMNS)})")
        columns, rows = load_tsv(path)
        keys = KEYS[table]
        for c in columns:
            if c not in RECORD_COLUMNS[table]:
                raise DataError(f"{path}: no column {c} in {table}")
        for k in keys:
            if k not in columns:
                raise DataError(f"{path}: the key column {k} is missing")

        def key_of(row):
            if table == "animations":
                return row["nvid"].strip(), ANIMATIONS[anim_index(row["anim"])]
            return tuple(row[k].strip() for k in keys)

        index = {key_of(r): r for r in tables[table]}
        nvids = {r["nvid"].strip() for r in tables["objects"]}
        for n, row in rows:
            try:
                key = key_of(row)
            except ValueError as e:
                raise DataError(f"{path}:{n}: {e}") from None
            target = index.get(key)
            if target is None:
                if table == "animations" and key[0] not in nvids:
                    raise DataError(f"{path}:{n}: nvid {key[0]} is not in objects")
                if table in ("weapons", "sounds", "constants") and key[0] != str(len(tables[table])):
                    raise DataError(f"{path}:{n}: no {table} entry {key[0]} (a new one must be "
                                    f"{len(tables[table])})")
                if table == "constants":
                    raise DataError(f"{path}:{n}: CNST has a fixed size")
                target = {c: "" if c in ("name", "imageFile") or c.startswith("file") or
                          c == "unknown_54" else "0" for c in RECORD_COLUMNS[table]}
                target.update(zip(keys, key))
                tables[table].append(target)
                index[key] = target
                if table == "objects":
                    nvids.add(key[0])
            for c in columns:
                if c not in keys and row[c] != "" and target[c] != row[c]:
                    target[c] = row[c]
                    changed += 1
    return changed


def apply(res_path, folder, output):
    """Writes `output`: `res_path` with the overrides from `folder`. Returns the number of
    changed cells."""
    tables = read_tables(open(res_path, "rb").read())
    changed = apply_overrides(tables, folder)
    data = write_tables(tables)
    open(output, "wb").write(data)
    return changed


# -------------------------------------------------------------------- mods ---
#
# The player's mods (docs/dev/mods.md): each folder of <game>\mods with a mod.ini (or a mod.json) holds TSV files
# like the overrides above (or RESTool's files, or JSON files: json_parts), applied on top of the game's objects.res in the order of the folders'
# names. LocoFix (src/LocoFix/mods_merge.h) does the same when the game starts; this is the same
# rule in Python, for a modder's check without the game and for tools/test_mods.py, which compares
# the two. Differences from `apply`: a mod names what it adds - an object type, a weapon, a sound
# (`mortar` in its key column) - and the merge numbers them: new object types get free numbers of
# POOL_FIRST..POOL_LAST, kept from one merge to the next in numbers.tsv (mod:name, number), new
# weapons and sounds the next indices; a cell that refers to one (linkNvid, childNvid, weaponIndex,
# sfx) takes a number (the game's), a name (the mod's own) or mod:name (a mod in its requires=,
# applied before it). imageFile and the sounds' files name a file of the mod's own folder when it
# has one there (vid\my.vid -> mods\<folder>\vid\my.vid). A value another mod set differently is a
# conflict, unless that mod is in this one's requires=; new things never are. A mod with a
# conflict or an error is not applied at all, nor are the mods that require it, and the report
# says why.

POOL_FIRST, POOL_LAST = 1300, 2047   # the numbers new object types get (the engine's table ends at 0x7ff)
MOD_TABLES = ["objects", "animations", "weapons", "sounds", "constants"]   # the order a mod's files are applied in
KINDS = {t: {x.name: _kind(x) for x in mod_fields.FIELDS[t]} for t in MOD_TABLES}
# RESTool's names of the same fields (its "gen0" layout, Locoland's), taken in a mod table's header in their place, as
# written there. Only the fields that are one column here and sit at the same place in both; docs/MODDING-constants.md.
COLUMN_ALIASES = {t: mod_fields.aliases(t) for t in MOD_TABLES}
MOD_KEYS = {"objects": ["nvid"], "animations": ["nvid", "anim"], "weapons": ["index"], "sounds": ["index"],
            "constants": ["index"]}
# value columns that name an object, a weapon or a sound: a number (the game's), a name (the mod's own) or mod:name
REFERENCES = mod_fields.references()
SPACE = " \t\r\n\v\f"


class ModConflict(Exception):
    def __init__(self, other, what):
        super().__init__(what)
        self.other, self.what = other, what


def read_mod_ini(path):
    """The [mod] section of a mod.ini (UTF-8): {key: value}, keys in lower case."""
    out, section = {}, ""
    with open(path, encoding="utf-8-sig", errors="replace") as f:
        for line in f:
            line = line.strip(SPACE)
            if not line or line[0] in ";#":
                continue
            if line.startswith("["):
                section = line.strip("[ ]").lower()
            elif "=" in line and section == "mod":
                k, v = line.split("=", 1)
                out[k.strip(SPACE).lower()] = v.strip(SPACE)
    return out


def mod_folders(mods_dir):
    """The mods of a mods folder: its subfolders with a mod.ini or a mod.json (not those starting with . or _),
    in the order of their names, case ignored."""
    if not os.path.isdir(mods_dir):
        return []
    names = [n for n in os.listdir(mods_dir) if n[:1] not in (".", "_") and
             (os.path.isfile(os.path.join(mods_dir, n, "mod.ini")) or os.path.isfile(os.path.join(mods_dir, n, "mod.json")))]
    return sorted(names, key=lambda n: (n.lower(), n))


def mod_folders_any(folder):
    """The subfolders of a folder (not those starting with . or _), by name, case ignored first."""
    if not os.path.isdir(folder):
        return []
    names = [n for n in os.listdir(folder) if n[:1] not in (".", "_") and os.path.isdir(os.path.join(folder, n))]
    return sorted(names, key=lambda n: (n.lower(), n))


MAPS_RESERVED = ("custom_maps", "custom_story", "editor_help", ".zips")


def maps_game_name(name):
    r"""maps_place.h's game_name: a folder of maps\ the game keeps for itself by its name (the missions l01-l20, script,
    outro, the editor's template, the editor's scratch, the reserved folders) - never a player's map. The maps of the
    release in custom_maps\ (build.SHIPPED_CUSTOM: SANDBOX, PERMAFROST, CLIFFWOOD) are maps of that folder."""
    k = name.lower()
    if re.fullmatch(r"l\d\d", k) and 1 <= int(k[1:]) <= 20:
        return True
    return (k in MAPS_RESERVED or k in ("script", "outro", "template")
            or k.startswith("_new") or re.fullmatch(r"_run\d*", k) is not None)


def map_disk_folder(maps_dir, m):
    r"""Where a map of map_folders lies, as mods_merge.h's: maps_dir\custom_maps\<map> when there, else maps_dir\<map>."""
    custom = os.path.join(maps_dir, "custom_maps", m)
    if "\\" not in m and not maps_game_name(m) and os.path.isfile(os.path.join(custom, m + ".map")):
        return custom
    return os.path.join(maps_dir, *m.split("\\"))


def map_folders(maps_dir):
    r"""The map folders of a maps folder, relative to it with backslashes, as mods_merge.h's map_folders: the players'
    maps of custom_maps\<map> by their names, then every other <map> that holds <map>.map (one of a name listed already
    not again), then the maps of the players' campaigns - custom_story\<campaign>\<map>, and <campaign>\<map> of a
    campaign at the old place (a folder with a campaign.ini) - each holding <map>.map."""
    custom = os.path.join(maps_dir, "custom_maps")
    out = [m for m in mod_folders_any(custom) if not maps_game_name(m) and os.path.isfile(os.path.join(custom, m, m + ".map"))]
    moved = {m.lower() for m in out}
    campaigns = []
    for m in mod_folders_any(maps_dir):
        if m.lower() in moved or (m.lower() in MAPS_RESERVED and m.lower() != "custom_story"):
            continue
        if os.path.isfile(os.path.join(maps_dir, m, m + ".map")):
            out.append(m)
        elif m.lower() == "custom_story":
            campaigns += [m + "\\" + c for c in mod_folders_any(os.path.join(maps_dir, m))
                          if os.path.isfile(os.path.join(maps_dir, m, c, "campaign.ini"))]
        elif os.path.isfile(os.path.join(maps_dir, m, "campaign.ini")):
            campaigns.append(m)
    campaigns.sort(key=lambda c: (not c.lower().startswith("custom_story\\"), c.lower(), c))
    for c in campaigns:
        folder = os.path.join(maps_dir, *c.split("\\"))
        out += [c + "\\" + m for m in mod_folders_any(folder) if os.path.isfile(os.path.join(folder, m, m + ".map"))]
    return out


def version_of(v):
    """mod.ini's version= as numbers: "1.10" -> [1, 10]; a part's leading digits, 0 without (as mods_merge.h)."""
    out = []
    for part in v.split("."):
        digits = ""
        for c in part[:9]:
            if not c.isascii() or not c.isdigit():
                break
            digits += c
        out.append(int(digits) if digits else 0)
    while len(out) > 1 and out[-1] == 0:
        out.pop()
    return out


def mod_sources(mods_dir, maps_dir=None):
    r"""The mods to apply, as mods_merge.h's mod_sources: [(id, path, rel, map)] of mods_dir and of maps_dir\<map>\mods
    (every map folder that holds <map>.map) - one copy of each id: the newest version=, the one of mods\ when as new,
    else the first map's - in the order of their ids; and the notes on the copies left."""
    every = [(i, os.path.join(mods_dir, i), "mods\\" + i, "") for i in mod_folders(mods_dir)] if mods_dir else []
    if maps_dir:
        for m in map_folders(maps_dir):
            every += [(i, os.path.join(map_disk_folder(maps_dir, m), "mods", i), "maps\\" + m + "\\mods\\" + i, m)
                      for i in mod_folders(os.path.join(map_disk_folder(maps_dir, m), "mods"))]
    out, notes = [], []

    def where(src):
        return "the one of mods\\" if not src[3] else f"the one with the map {src[3]}"

    def copy_of(src):
        return "its copy in mods\\" if not src[3] else f"its copy with the map {src[3]}"
    for src in every:
        k = next((n for n, o in enumerate(out) if o[0].lower() == src[0].lower()), None)
        if k is None:
            out.append(src)
            continue
        a = manifest_of(out[k][1])[0].get("version", "").strip(SPACE)
        b = manifest_of(src[1])[0].get("version", "").strip(SPACE)
        newer = version_of(b) > version_of(a)
        kept, left = (src, out[k]) if newer else (out[k], src)
        same = f" (the same version{' ' + a if a else ''})"
        notes.append(f"{kept[0]}: {copy_of(left)} is not used - {where(kept)} is" +
                     (same if a == b else f" (version {b if newer else a}, that one {a if newer else b})"))
        if newer:
            out[k] = src
    return sorted(out, key=lambda o: (o[0].lower(), o[0])), notes


def script_tags(text):
    """The mods' types a script names by name, as mods_merge.h's script_tags: a number (or -1) with /*mod:name*/ right
    after it - ["mod:name"] in the order written."""
    out, c = [], text.find("/*")
    while c >= 0:
        d = c
        while d > 0 and text[d - 1] in "0123456789":
            d -= 1
        if d != c:
            if d > 0 and text[d - 1] == "-":
                d -= 1
            if not (d > 0 and text[d - 1].isascii() and (text[d - 1].isalnum() or text[d - 1] == "_")):
                e = text.find("*/", c + 2)
                if e < 0:
                    break
                tag = text[c + 2:e]
                mod, colon, name = tag.partition(":")
                if colon and good_folder_name(mod) and good_id(name):
                    out.append(tag)
        c = text.find("/*", c + 2)
    # ... and GetModVid("mod:name") (LocoFix's extern 228: the number asked for by the name), after those
    c = text.find("GetModVid")
    while c >= 0:
        if not (c > 0 and text[c - 1].isascii() and (text[c - 1].isalnum() or text[c - 1] == "_")):
            d = c + 9
            while d < len(text) and text[d] in " \t":
                d += 1
            if d < len(text) and text[d] == "(":
                d += 1
                while d < len(text) and text[d] in " \t":
                    d += 1
                if d < len(text) and text[d] == '"':
                    e = text.find('"', d + 1)
                    if e < 0:
                        break
                    tag = text[d + 1:e]
                    mod, colon, name = tag.partition(":")
                    if colon and good_folder_name(mod) and good_id(name):
                        out.append(tag)
        c = text.find("GetModVid", c + 9)
    return out


def adds_objects(folder):
    """Whether a mod adds object types of its own: a name (not a number, not mod:name) in the key column of its
    objects.tsv, as the NVid of a record of its OBJ.ini (RESTool's layout), or in an objects\\*.json file (its own type,
    or one written in place), as mods_merge.h's adds_objects."""
    def own(cell):
        ident = cell.strip(SPACE)
        return mod_int(ident) is None and ":" not in ident and good_id(ident)

    path = os.path.join(folder, "objects.tsv")
    if os.path.isfile(path):
        rows, header = [], None
        with open(path, encoding="utf-8-sig", errors="replace", newline="") as f:
            for line in f.read().split("\n"):
                line = line.rstrip("\r\n")
                if not line.strip(SPACE) or line.startswith("#"):
                    continue
                cells = line.split("\t")
                if header is None:
                    header = cells
                else:
                    rows.append(cells)
        key = next((i for i, c in enumerate(header or []) if c in ("nvid", "NVid")), None)
        # read_tsv's error (a row longer than the header): the table is not read
        if key is not None and not any(len(cells) > len(header) for cells in rows):
            if any(own(cells[key] if key < len(cells) else "") for cells in rows):
                return True
    path = os.path.join(folder, "OBJ.ini")
    if os.path.isfile(path):
        try:
            with open(path, "rb") as f:
                records = rt_records("OBJ.ini", f.read())
        except (OSError, DataError):
            records = []
        if any(field == "NVid" and own(value) for _, _, values in records for field, _, value in values):
            return True
    # objects\*.json: a file's own type, unless it changes one that exists - and a type written in place in it
    d = os.path.join(folder, "objects")
    for f in sorted(os.listdir(d)) if os.path.isdir(d) else []:
        if f[-5:].lower() != ".json" or not os.path.isfile(os.path.join(d, f)):
            continue
        try:
            top = json_read(open(os.path.join(d, f), "rb").read(), f)
        except (OSError, DataError):
            continue
        if not isinstance(top, JObj):
            continue
        if not any(k == "changes" for k, _ in top):
            return True
        anims = next((v for k, v in top if k == "animations"), None)
        if any(k in ("linkNvid", "nextGun", "damagedPicture") and isinstance(v, JObj) for k, v in top) or (isinstance(anims, JObj) and any(
                isinstance(a, JObj) and any(k == "childNvid" and isinstance(v, JObj) for k, v in a) for _, a in anims)):
            return True
    return False


def map_mods(map_dir, name, sources):
    r"""The mods the map `name` of the folder `map_dir` uses, as mods_merge.h's map_mods: ([(id, why, source or None)] in
    the order of their ids, [the ids of its own mods folder that nothing uses]). Used: the mods of its objects (<name>.mods),
    the mods its scripts name (every .lgc of the folder), and what their requires= need, closed over; a mod of the map's
    own mods folder that nothing uses is left out - unless it adds no object type (it only changes values): then it is
    kept, with what it requires. `sources`: mod_sources of the game's mods and maps folders."""
    uses, todo = [], []

    def use(written):
        ident = next((s[0] for s in sources if s[0].lower() == written.lower()), written)
        for u in uses:
            if u["id"].lower() == ident.lower():
                return u
        uses.append({"id": ident, "objects": [], "script": [], "needed_by": [], "kept": False})
        todo.append(ident)
        return uses[-1]

    def add(items, item):
        if item not in items:
            items.append(item)
    table = os.path.join(map_dir, name + ".mods")
    if os.path.isfile(table):
        for line in open(table, "rb").read().decode("latin-1").split("\n"):
            line = line.rstrip("\r")
            if not line or line[0] == "#" or "\t" not in line:
                continue
            ident = line.split("\t", 1)[1].strip(SPACE)
            mod, colon, obj = ident.partition(":")
            if colon and mod:
                add(use(mod)["objects"], obj)
    scripts = sorted((f for f in os.listdir(map_dir) if len(f) > 4 and f.lower().endswith(".lgc") and os.path.isfile(os.path.join(map_dir, f))),
                     key=lambda f: (f.lower(), f)) if os.path.isdir(map_dir) else []
    for s in scripts:
        for tag in script_tags(open(os.path.join(map_dir, s), "rb").read().decode("latin-1")):
            mod, _, obj = tag.partition(":")
            add(use(mod)["script"], obj)

    def source_of(ident):
        return next((s for s in sources if s[0].lower() == ident.lower()), None)

    def close():
        while todo:
            s = source_of(todo.pop(0))
            if s:
                for r in manifest_of(s[1])[0].get("requires", "").split(","):
                    if r.strip(SPACE):
                        add(use(r.strip(SPACE))["needed_by"], s[0])
    close()
    left = []
    for ident in mod_folders(os.path.join(map_dir, "mods")):
        if any(u["id"].lower() == ident.lower() for u in uses):
            continue
        if adds_objects(os.path.join(map_dir, "mods", ident)):
            left.append(ident)
        else:
            use(ident)["kept"] = True
            close()
    out = []
    for u in sorted(uses, key=lambda u: (u["id"].lower(), u["id"])):
        why = ([f"its objects: {', '.join(u['objects'])}"] if u["objects"] else []) + \
              ([f"its script: {', '.join(u['script'])}"] if u["script"] else []) + \
              ([f"needed by {', '.join(u['needed_by'])}"] if u["needed_by"] else []) + \
              (["kept - in the map's mods folder, it adds no object type"] if u["kept"] else [])
        out.append((u["id"], "; ".join(why), source_of(u["id"])))
    return out, left


# ---- a mod's own scripts (src/LocoFix/mod_scripts.h, the same rule; docs/dev/mods.md "A mod's script") ----

SCRIPT_REFUSED = (
    "GetKey", "GetInputX", "GetInputY", "GetInputState", "GetScreenInputX", "GetScreenInputY", "MouseScreenX",
    "MouseScreenY", "MenuNVidUnderCursor", "MenuNDirUnderCursor", "MenuLClick", "MenuRClick", "SetMouseClick",
    "GetScrollType", "ScreenX", "ScreenY", "ToScreenX", "ToScreenY", "IsPlayMusic", "IsPlayMovie", "GetEffectState",
    "GetString", "GetReg", "SetReg", "DelReg", "GetDefaultRegPath", "FOpen", "FCreate", "FRead", "FWrite", "FEof", "FClose",
    "Load", "Save", "SaveDemo", "MenuLoad", "Exec", "Exit", "GetNetInfo", "Send", "Receive", "SetNet", "GetNetKey",
    "GetNetInputState", "ModCount", "ModName", "ModState")
SCRIPT_EVENTS = ("main", "TrainNotAmmo", "TrainNotPower", "TrainDamage", "TrainCreated", "TrainSplit", "TrainDestroy",
                 "TrainDestroyPower", "TrainArrive", "TrainAttacked", "DepoDestroy", "DepoBirth", "DepoAttacked",
                 "DepoFree", "BuildingCapture", "MasterDestroy", "MineBlast", "MineRemove", "EnemyLinked",
                 "TrainClash", "UnitCreated", "UnitDestroy")
SCRIPT_KEYWORDS = ("int", "string", "if", "else", "iff", "while", "do", "for", "break", "continue", "goto", "return",
                   "sizeof", "extern", "static")


def _alower(s):
    """ASCII lower case only (mods_merge.h lower)."""
    return "".join(chr(ord(c) + 32) if "A" <= c <= "Z" else c for c in s)


def _word_start(c):
    return "a" <= c <= "z" or "A" <= c <= "Z" or c == "_"


def _word_char(c):
    return _word_start(c) or "0" <= c <= "9"


def script_prefix(ident):
    return "mod_" + ident.replace("-", "_") + "__"


def script_id(ident):
    return ident.replace("-", "_")


def script_lex(t):
    """The compiler's lexer rules (mod_scripts.h lex): [(kind, at, size, line)], kind one of space comment string char
    number word punct; '::' one token."""
    out, i, line, n = [], 0, 1, len(t)
    while i < n:
        start, start_line, c = i, line, t[i]
        if c in " \t\r\n":
            while i < n and t[i] in " \t\r\n":
                line += t[i] == "\n"
                i += 1
            kind = "space"
        elif c == "/" and i + 1 < n and t[i + 1] == "/":
            while i < n and t[i] != "\n":
                i += 1
            kind = "comment"
        elif c == "/" and i + 1 < n and t[i + 1] == "*":
            i += 2   # the engine's rule: the comment ends at a '/' whose previous character is '*' ("/*/" is one)
            while i < n and not (t[i] == "/" and t[i - 1] == "*"):
                line += t[i] == "\n"
                i += 1
            i = i + 1 if i < n else n
            kind = "comment"
        elif c == '"':   # to the next '"', over line ends; '\' takes the next character with it
            i += 1
            while i < n and t[i] != '"':
                if t[i] == "\\" and i + 1 < n:
                    i += 1
                line += t[i] == "\n"
                i += 1
            if i < n:
                i += 1
            kind = "string"
        elif c == "'" and i + 2 < n and t[i + 2] == "'":   # exactly one character, no escape
            line += t[i + 1] == "\n"
            i += 3
            kind = "char"
        elif "0" <= c <= "9":
            while i < n and _word_char(t[i]):
                i += 1
            kind = "number"
        elif _word_start(c):
            while i < n and _word_char(t[i]):
                i += 1
            kind = "word"
        else:
            i += 2 if c == ":" and i + 1 < n and t[i + 1] == ":" else 1
            kind = "punct"
        out.append((kind, start, i - start, start_line))
    return out


def script_event_name(s):
    if s in SCRIPT_EVENTS:
        return True
    if len(s) < 4 or s[0] != "F":
        return False
    d = 1
    while d < len(s) and "0" <= s[d] <= "9":
        d += 1
    return 4 <= d <= 5 and d < len(s) and s[d] == "_"


def script_scan(text):
    """The names a script file declares (mod_scripts.h scan): {declared, top, events, includes, map_init, map_loop,
    error}."""
    toks = script_lex(text)
    sig = [k for k, t in enumerate(toks) if t[0] not in ("space", "comment")]
    sc = {"declared": [], "top": [], "events": [], "includes": [], "map_init": False, "map_loop": False, "error": ""}

    def s_(k):
        return text[toks[sig[k]][1]:toks[sig[k]][1] + toks[sig[k]][2]] if k < len(sig) else ""

    def kind(k):
        return toks[sig[k]][0] if k < len(sig) else "space"

    def line(k):
        return toks[sig[k]][3] if k < len(sig) else 0

    def add(name, top):
        if name not in sc["declared"]:
            sc["declared"].append(name)
        if top and name not in sc["top"]:
            sc["top"].append(name)

    def fail(k, why):
        if not sc["error"]:
            sc["error"] = f"{line(k)}: {why}"

    def declaration(k, top):
        expect, nest = True, 0
        while k < len(sig):
            s = s_(k)
            if nest == 0 and s == ";":
                return k
            if s in ("(", "[", "{"):
                nest += 1
            elif s in (")", "]", "}"):
                nest -= 1
            if nest < 0:
                return k
            if nest == 0 and s == ",":
                expect = True
            elif expect and s == "*":
                pass
            elif expect and kind(k) == "word":
                add(s, top)
                expect = False
            elif nest == 0:
                expect = False
            k += 1
        return k

    depth, k = 0, 0
    while k < len(sig):
        s = s_(k)
        if s == "#":
            d = s_(k + 1)
            if d == "define" and kind(k + 2) == "word":
                add(s_(k + 2), True)
                k += 2
            elif d == "include":
                if kind(k + 2) == "string":
                    sc["includes"].append((s_(k + 2), line(k)))
                else:
                    fail(k, "#include: a file name in quotes is expected")
                k += 2
            else:
                k += 1
        elif s == "{":
            depth += 1
        elif s == "}":
            depth = depth - 1 if depth > 0 else 0
        elif kind(k) != "word":
            pass
        elif s == "extern":
            fail(k, "extern: a mod's script declares no engine functions - the game's and OpenLocoland's are there already")
        elif s == "static" and s_(k + 1) in ("int", "string"):
            pass
        elif s in ("int", "string"):
            k = declaration(k + 1, depth == 0)
        elif s in SCRIPT_KEYWORDS:
            pass
        elif depth == 0 and s_(k + 1) == "(":
            add(s, True)
            if script_event_name(s):
                sc["events"].append((s, line(k)))
            j, nest, params, expect = k + 2, 0, 0, False
            while j < len(sig):
                p = s_(j)
                if nest == 0 and p == ")":
                    break
                if p in ("(", "[", "{"):
                    nest += 1
                elif p in (")", "]", "}"):
                    nest -= 1
                if nest == 0 and p in ("int", "string"):
                    expect = True
                    params += 1
                elif expect and p == "*":
                    pass
                elif expect and kind(j) == "word":
                    add(p, False)
                    expect = False
                else:
                    expect = False
                j += 1
            if s in ("MapInit", "MapLoop") and params > 0:
                fail(k, f"{s}(): the entry functions take no parameters")
            sc["map_init"] = sc["map_init"] or s == "MapInit"
            sc["map_loop"] = sc["map_loop"] or s == "MapLoop"
            k = j
        elif depth > 0 and s_(k + 1) == ":" and (k == 0 or s_(k - 1) in (";", "{", "}")):
            add(s, False)
        k += 1
    return sc


def script_lgc_names(folder):
    if not os.path.isdir(folder):
        return []
    return sorted((f for f in os.listdir(folder) if not os.path.isdir(os.path.join(folder, f)) and
                   len(f) > 4 and _alower(f[-4:]) == ".lgc"), key=lambda f: (_alower(f), f))


def read_mod_scripts(ident, folder, scripts_list=None):
    """Step 1 (mod_scripts.h read_mod): a mod's scripts read - {id, prefix, has_scripts, ok, files [(name, text,
    includes)], globals, needs, map_init, map_loop, notes, error}. `scripts_list`: mod.json's "scripts" (None: none)."""
    p = {"id": ident, "prefix": script_prefix(ident), "has_scripts": False, "ok": False, "files": [], "globals": [],
         "needs": [], "map_init": False, "map_loop": False, "notes": [], "error": ""}
    d = os.path.join(folder, "scripts")
    found = script_lgc_names(d)
    if scripts_list is not None:
        order = []
        for f in scripts_list:
            real = [g for g in found if _alower(g) == _alower(f)]
            if not real:
                p["error"] = f"mod.json: scripts: '{f}' is not in its scripts folder"
                return p
            if real[-1] not in order:
                order.append(real[-1])
        for g in found:
            if g not in order:
                p["notes"].append(f"scripts\\{g} is not in mod.json's scripts - it is not joined")
    else:
        order = list(found)
    p["has_scripts"] = scripts_list is not None or bool(found)
    files = {}
    for f in found:
        try:
            text = open(os.path.join(d, f), "rb").read().decode("latin-1")
        except OSError:
            p["error"] = f"scripts\\{f}: it cannot be read"
            return p
        if text.startswith("\xef\xbb\xbf"):
            text = "   " + text[3:]
        files[_alower(f)] = {"name": f, "text": text, "includes": []}
    placed, stack, err = [], [], [""]

    def place(name):
        if err[0] or _alower(name) in placed:
            return
        if _alower(name) in stack:
            err[0] = "#include goes round in a circle: " + "".join(files[s]["name"] + ", " for s in stack) + files[_alower(name)]["name"]
            return
        stack.append(_alower(name))
        file = files[_alower(name)]
        for inc, line in script_scan(file["text"])["includes"]:
            path = inc[1:1 + len(inc) - (2 if len(inc) > 1 and inc[-1] == '"' else 1)]
            own = path[8:] if _alower(path[:8]) in ("scripts\\", "scripts/") else path
            if not (own and not any(c in own for c in "\\/:") and _alower(own) in files):
                err[0] = (f"scripts\\{file['name']}:{line}: #include \"{path}\": a mod's script includes only its own files of its "
                          "scripts folder (the game's script functions are there already)")
                return
            file["includes"].append(files[_alower(own)]["name"])
            place(own)
        stack.pop()
        placed.append(_alower(name))

    for f in order:
        place(f)
    if err[0]:
        p["error"] = err[0]
        return p
    p["files"] = [files[f] for f in placed]
    for f in p["files"]:
        sc = script_scan(f["text"])
        if sc["error"] and not p["error"]:
            p["error"] = f"scripts\\{f['name']}:{sc['error']}"
        p["globals"] += [g for g in sc["top"] if g not in p["globals"]]
        p["map_init"] = p["map_init"] or sc["map_init"]
        p["map_loop"] = p["map_loop"] or sc["map_loop"]
        for name, line in sc["events"]:
            p["notes"].append(f"scripts\\{f['name']}:{line}: {name}() is named like an engine event - in a mod's script it is an "
                              "ordinary function, which the engine never calls")
    return p


def rename_mod_scripts(p, deps, depends_ids, types):
    """Step 2 (mod_scripts.h rename_mod): the names renamed in p's files. `deps`: the prepared mods it may name with
    <id>:: (in use), `depends_ids` its depends, `types` its own object types' names."""
    if p["error"] or not p["files"]:
        return
    declared = set()
    for f in p["files"]:
        declared.update(script_scan(f["text"])["declared"])
    bad = [dn for dn in declared if dn[:4] in ("mod_", "MOD_")]
    if bad:   # the first in byte order, as the C++ set gives them
        p["error"] = f"it declares {sorted(bad)[0]} - names beginning with mod_ or MOD_ are OpenLocoland's, for the mods' scripts"
        return
    for f in p["files"]:
        text = f["text"]
        toks = script_lex(text)
        out, done = [], 0

        def put(a, b, w):
            nonlocal done
            out.append(text[done:a] + w)
            done = b

        def where(t):
            return f"scripts\\{f['name']}:{t[3]}: "

        def next_sig(i):
            i += 1
            while i < len(toks):
                if toks[i][0] not in ("space", "comment"):
                    return i
                i += 1
            return len(toks)

        def text_of(i):
            return text[toks[i][1]:toks[i][1] + toks[i][2]] if i < len(toks) else ""

        i = 0
        while i < len(toks) and not p["error"]:
            t = toks[i]
            s = text[t[1]:t[1] + t[2]]
            if t[0] == "punct" and s == "#" and text_of(i + 1) == "include":
                name = next_sig(i + 1)
                end = name + 1 if name < len(toks) else i + 2
                last = toks[end - 1]
                put(t[1], last[1] + last[2], "/*" + text[t[1]:last[1] + last[2]] + "*/")
                i = end
                continue
            if t[0] == "word" and s == "GetModVid":
                op = next_sig(i)
                arg = next_sig(op)
                if text_of(op) == "(" and arg < len(toks) and toks[arg][0] == "string":
                    a = text_of(arg)
                    inner = a[1:len(a) - 1] if len(a) >= 2 else ""
                    if ":" not in inner and inner in types:
                        put(toks[arg][1], toks[arg][1] + toks[arg][2], f'"{p["id"]}:{inner}"')
                i += 1
                continue
            if t[0] != "word":
                i += 1
                continue
            colons = next_sig(i)
            if text_of(colons) == "::":
                name = next_sig(colons)
                if name >= len(toks) or toks[name][0] != "word":
                    p["error"] = f"{where(t)}{s}:: - a name is expected after it ({s}::Name)"
                    break
                n = text_of(name)
                listed_dep = any(_alower(script_id(d)) == _alower(s) for d in depends_ids)
                dep = None
                for d in deps:
                    if _alower(script_id(d["id"])) == _alower(s):
                        dep = d
                end = toks[name][1] + toks[name][2]
                if _alower(s) == _alower(script_id(p["id"])):
                    if n not in declared:
                        p["error"] = f"{where(t)}{s}::{n} - {p['id']}'s scripts declare no {n}"
                        break
                    put(t[1], end, p["prefix"] + n)
                elif not listed_dep:
                    p["error"] = f"{where(t)}{s}::{n} - the mod {s} is not in {p['id']}'s depends (requires=) nor in its optional mods"
                    break
                elif dep is None:   # an optional mod that is not there: skipped inside #ifdef MOD_<id>
                    ident = s
                    for d in depends_ids:
                        if _alower(script_id(d)) == _alower(s):
                            ident = d
                    put(t[1], end, script_prefix(ident) + n)
                elif not dep["files"]:
                    p["error"] = f"{where(t)}{s}::{n} - the mod {s} has no script in use for {p['id']} to build on"
                    break
                elif not dep["ok"]:
                    p["error"] = f"{where(t)}{s}::{n} - the script of {dep['id']} is left out, so {p['id']} cannot build on it"
                    break
                elif n not in dep["globals"]:
                    p["error"] = f"{where(t)}{s}::{n} - the scripts of {dep['id']} declare no {n} at the top level"
                    break
                else:
                    put(t[1], end, dep["prefix"] + n)
                    if dep["id"] not in p["needs"]:
                        p["needs"].append(dep["id"])
                i = name + 1
                continue
            if s in declared:
                put(t[1], t[1] + t[2], p["prefix"] + s)
            elif s[:4] == "mod_":
                p["error"] = f"{where(t)}{s} - another mod's names are written <id>::<name>, for a mod in its depends"
            elif s in SCRIPT_REFUSED:
                p["error"] = (f"{where(t)}{s} - a mod's script may not use what differs from one player's computer to another's "
                              "(keys, mouse, screen, files, registry, language, music, real time, the mods list)")
            i += 1
        out.append(text[done:])
        f["text"] = "".join(out)
    p["ok"] = not p["error"]


def mod_scripts_input(ident, folder, types):
    """A mod applied, its manifest read (mod_scripts.h mod_in): {id, folder, depends, optional, types, scripts}."""
    ini, _ = manifest_of(folder)
    split = lambda s: [r.strip(SPACE) for r in (s or "").split(",") if r.strip(SPACE)]
    return {"id": ident, "folder": folder, "depends": split(ini.get("requires")), "optional": split(ini.get("optional")),
            "types": list(types), "scripts": ini.get("scripts"), "every_map": ini.get("everymap") == "1"}


def prepare_mod_scripts(mods):
    """Every mod's scripts read and renamed, in the order the mods were applied (mod_scripts.h prepare_all). `mods`:
    [{id, folder, depends, optional, types, scripts (None: no list)}]; returns the prepared, in that order."""
    out = []
    for m in mods:
        p = read_mod_scripts(m["id"], m["folder"], m.get("scripts"))
        if not p["files"] and not p["error"]:
            out.append(p)
            continue
        for q in out:
            if not p["error"] and q["files"] and _alower(q["prefix"]) == _alower(p["prefix"]):
                p["error"] = (f"its names would be written {p['prefix']}<name>, as those of {q['id']} are - the two mods' ids "
                              "differ only by - and _ (or capitals): one of the folders must be renamed")
        ids = list(m.get("depends", [])) + list(m.get("optional", []))
        deps = []
        for q in out:
            for d in ids:
                if _alower(d) == _alower(q["id"]) and not any(x is q for x in deps):
                    deps.append(q)
        rename_mod_scripts(p, deps, ids, m.get("types", []))
        out.append(p)
    return out


def level_mods(mods, prepared, used, play=False):
    """The mods a level joins (mod_scripts.h level_mods): (the ids of the level's mods in use, the indices of those
    whose script is ready). `mods` and `prepared` in the mods' order, `used` the map's map_mods ids; `play` a level of
    play, which the mods with "everyMap" join too."""
    def index(ident):
        for i, p in enumerate(prepared):
            if _alower(p["id"]) == _alower(ident):
                return i
        return -1
    take = [False] * len(prepared)
    for u in used:
        if index(u) >= 0:
            take[index(u)] = True
    if play:
        for k in range(min(len(prepared), len(mods))):
            if mods[k].get("every_map"):
                take[k] = True
    more = True
    while more:
        more = False
        for k in range(len(prepared)):
            if not take[k]:
                continue
            for ident in list(mods[k].get("depends", [])) + list(mods[k].get("optional", [])) + list(prepared[k]["needs"]):
                d = index(ident)
                if d >= 0 and not take[d]:
                    take[d] = more = True
    in_use = [prepared[k]["id"] for k in range(len(prepared)) if take[k]]
    return in_use, [k for k in range(len(prepared)) if take[k] and prepared[k]["ok"] and prepared[k]["files"]]


def scripts_level_text(map_name, in_use, joined, started_extern):
    """The file a level's compile opens in place of maps\\script\\mods.lgc (mod_scripts.h level_text)."""
    t = f"// The mods' scripts of {map_name} (written by OpenLocoland; docs/dev/mods.md \"A mod's script\")\r\n"
    t += "#define MODS_TACT 1\r\n"
    t += "".join(f"#define MOD_{script_id(i)} 1\r\n" for i in in_use)
    t += "".join(f"#include \"mods\\.merged\\scripts\\{p['id']}\\{f['name']}\"\r\n" for p in joined for f in p["files"])
    t += f"extern ModScriptsStarted() {started_extern};\r\n"
    t += "ModsTact()\r\n{\r\n"
    t += "".join(f"  iff(1) {p['prefix']}MapInit();\r\n" for p in joined if p["map_init"])
    t += "  iff(1) ModScriptsStarted();\r\n"
    t += "".join(f"  {p['prefix']}MapLoop();\r\n" for p in joined if p["map_loop"])
    return t + "}\r\n"


def good_folder_name(name):
    return bool(name) and all(c.isascii() and (c.isalnum() or c in "-_") for c in name)


def good_id(name):
    """A name of a mod's object, weapon or sound: a letter or _ first, then letters, digits, _ - ."""
    return bool(name) and name.isascii() and (name[0].isalpha() or name[0] == "_") and \
        all(c.isalnum() or c in "_-." for c in name)


def mod_int(text):
    """parse_int as mods_merge.h has it (no _ in numbers); None when it is not one."""
    t = text.strip(SPACE).lower()
    neg = t.startswith("-")
    if neg:
        t = t[1:]
    if t.startswith("+"):
        t = t[1:]
    base = 10
    if len(t) > 2 and t.startswith("0x"):
        base, t = 16, t[2:]
    digits = "0123456789abcdef"[:base]
    if not t or any(c not in digits for c in t):
        return None
    v = min(int(t, base), 0x1ffffffff)
    return -v if neg else v


def colour_bytes(text):
    """A type's colour (591) as mods_merge.h's colour_bytes: one of mod_fields.COLOURS in any letters, or three levels
    of red, green and blue, -127 to 127; 4 bytes (the levels as signed bytes, then the colour's number from 1, 0 for the
    levels), none for an empty cell. ValueError with its words."""
    words = [w for w in text.replace("\t", " ").split(" ") if w]
    if not words:
        return b""
    named = " ".join(words).lower()
    if named in mod_fields.COLOURS:
        return bytes([0, 0, 0, mod_fields.COLOURS.index(named) + 1])
    levels = [mod_int(w) for w in words]
    if len(words) != 3 or None in levels:
        raise ValueError(f"not a colour ({', '.join(mod_fields.COLOURS)}) nor three levels of red, green and blue (-40 -40 -40)")
    if any(not -mod_fields.COLOUR_LEVEL <= v <= mod_fields.COLOUR_LEVEL for v in levels):
        raise ValueError(f"a level is -{mod_fields.COLOUR_LEVEL} to {mod_fields.COLOUR_LEVEL} (-40 -40 -40)")
    return bytes([v & 0xff for v in levels] + [0])


def colour_text(raw):
    """The text colour_bytes reads back to `raw`: the colour's name, or the three levels."""
    if len(raw) != 4:
        return ""
    if raw[3]:
        return mod_fields.COLOURS[raw[3] - 1] if raw[3] <= len(mod_fields.COLOURS) else str(raw[3])
    return " ".join(str(b - 256 if b > 127 else b) for b in raw[:3])


DEVICES = {"con", "prn", "aux", "nul", "conin$", "conout$", "clock$"} | {f"{p}{i}" for p in ("com", "lpt") for i in range(10)}


def file_path_problem(rel):
    """A file a mod's cell names (621; as mods_merge.h file_path_problem, the same words): every part of its path is
    refused when it is empty, only dots and spaces, holds a ':', ends in a dot or a space, or is a device's name. Empty
    when it is a plain path."""
    for part in rel.replace("/", "\\").split("\\"):
        stem = part.split(".", 1)[0].lower().rstrip(" ")
        if (not part or not part.strip(". ") or ":" in part or part[-1] in ". " or stem in DEVICES):
            return ("a file's path stays in the mod's folder or the game's - no .. part, no :, no \\ or / at its start, no part ending in a dot or a space, no device name (CON, NUL, COM1 ...)")
    return ""


def mod_cell(kind, text):
    """The bytes of a cell as mods_merge.h's cell_bytes; ValueError with its words."""
    if kind == "g":
        return colour_bytes(text)
    if kind == "t":
        try:
            return text.encode(ENCODING)
        except UnicodeEncodeError:
            raise ValueError("a letter the game's code page (1251) does not have") from None
    if kind == "p":
        v = mod_int(text)
        if v is None:
            raise ValueError("not a number")
        if not 0 <= v <= 255:
            raise ValueError("is a byte, 0-255")
        return bytes([v])
    if kind[0] == "b":
        n, h = int(kind[1:]), text.replace(" ", "")
        if not h:
            return bytes(n)
        if len(h) % 2 or any(mod_int("0x" + h[i:i + 2]) is None for i in range(0, len(h), 2)):
            raise ValueError("not hex bytes")
        raw = bytes.fromhex(h)
        if len(raw) != n:
            raise ValueError(f"needs {n} bytes in hex")
        return raw
    if kind == "f":
        t = text.strip(SPACE)
        if t.lower().startswith("0x"):
            v = mod_int(t)
            if v is None or not -0x80000000 <= v <= 0xffffffff:
                raise ValueError("not a number")
            return struct.pack("<I", v & 0xffffffff)
        try:
            if not t or "_" in t:
                raise ValueError
            d = float(t)
        except ValueError:
            raise ValueError("not a number") from None
        if math.isfinite(d) and abs(d) > 3.4028235677973366e38:
            raise ValueError("too big for a float")
        return struct.pack("<f", d)
    if kind == "c":
        v = class_value(text)
        if v is None:
            raise ValueError(CLASS_ERROR)
    elif kind in SETS:
        v = set_value(kind, text)
    else:
        v = mod_int(text)
        if v is None:
            raise ValueError("not a number")
    if not -0x80000000 <= v <= 0xffffffff:
        raise ValueError("does not fit in 32 bits")
    return struct.pack("<I", v & 0xffffffff)


DAMAGE_VS_MOST = 32         # targets of one damageVs
DAMAGE_VS_CLASS = -1000     # a class c is the target -1000 - c (a type is its number, 0 or more)
DAMAGE_VS_EXAMPLE = "class:B_Unit x1.5, game:85 x2, tank x0.5"


def damage_vs_bytes(text, resolve_type):
    """damageVs's bytes, as mods_merge.h's damage_vs_bytes: each target (class:<class>, game:<n> or a number, a type of
    the mod or mod:name - `resolve_type` gives its number) and its multiplier in per mille, int32 each, in the order
    written. ValueError with its words."""
    out, seen = b"", set()
    for item in text.split(","):
        item = item.strip(SPACE)
        if not item:
            continue
        cut = max(item.rfind(" "), item.rfind("\t"))
        factor = item[cut + 1:] if cut >= 0 else ""
        target = item[:cut].strip(SPACE) if cut >= 0 else ""
        if not target or factor[:1] not in ("x", "X"):
            raise ValueError(f"'{item}': a target and its multiplier ({DAMAGE_VS_EXAMPLE})")
        whole, dot, part = factor[1:].partition(".")
        if (not whole and not part) or not (whole + part).isdigit() or not (whole + part).isascii() or (dot and not part) \
                or len(part) > 3 or len(whole) > 3:
            raise ValueError(f"'{item}': the multiplier is a number 0 to 100, three decimals at most (x1.5)")
        per_mille = int(whole or "0") * 1000 + int((part + "000")[:3])
        if per_mille > 100000:
            raise ValueError(f"'{item}': the multiplier is a number 0 to 100, three decimals at most (x1.5)")
        if target.lower().startswith("class:"):
            c = class_value(target[6:])
            if c is None or not 0 <= c < 1000:
                raise ValueError(f"'{item}': {CLASS_ERROR}")
            key = DAMAGE_VS_CLASS - c
        else:
            t = target[5:] if target.lower().startswith("game:") else target
            if target.lower().startswith("game:") and mod_int(t) is None:
                raise ValueError(f"'{item}': the game's things are numbers (game:85)")
            try:
                key = resolve_type(t)
            except ValueError as e:
                raise ValueError(f"'{item}': {e}") from None
            if key < 0 or key > POOL_LAST:   # above the types' numbers: no type (623)
                raise ValueError(f"'{item}': no type {key}")
        if key in seen:
            raise ValueError(f"'{target}' twice")
        seen.add(key)
        if len(seen) > DAMAGE_VS_MOST:
            raise ValueError(f"more than {DAMAGE_VS_MOST} targets")
        out += struct.pack("<ii", key, per_mille)
    return out


def damage_vs_text(raw):
    """The text damage_vs_bytes reads back to `raw` (a type by its number, a class by its written name)."""
    items = []
    for i in range(0, len(raw) - 7, 8):
        key, per_mille = struct.unpack_from("<ii", raw, i)
        if key <= DAMAGE_VS_CLASS:
            c = DAMAGE_VS_CLASS - key
            target = "class:" + (CLASS_NAMES[c][0] if c in CLASS_NAMES else str(c))
        else:
            target = str(key)
        factor = str(per_mille // 1000) + ("." + ("%03d" % (per_mille % 1000)).rstrip("0") if per_mille % 1000 else "")
        items.append(f"{target} x{factor}")
    return ", ".join(items)


def mod_anim(text):
    t = text.strip(SPACE).upper()
    if t.startswith("ANI_"):
        t = t[4:]
    if t in ANIMATIONS:
        return ANIMATIONS.index(t)
    if t in ANIMATION_ALIASES:
        return ANIMATION_ALIASES[t]
    v = mod_int(t)
    return v if v is not None and "X" not in t and 0 <= v <= 16 else None


def read_numbers(path):
    """numbers.tsv: [(mod:name, number)] in its order; empty when there is none."""
    out = []
    if path and os.path.isfile(path):
        with open(path, encoding="utf-8-sig", errors="replace") as f:
            for line in f:
                cells = line.rstrip("\r\n").split("\t")
                if len(cells) >= 2 and ":" in cells[0] and not cells[0].startswith("#"):
                    n = mod_int(cells[1])
                    if n is not None and POOL_FIRST <= n <= POOL_LAST:
                        out.append((cells[0], n))
    return out


class ModState:
    """The tables in bytes, as mods_merge.h keeps them, who set what, and the mods' names."""

    def __init__(self, data, numbers=()):
        read_tables(data)   # the same checks as unpack
        chunks = {c[0]: c[3] for c in read_chunks(data)}
        self.objects = []   # [nvid, name, fixed bytearray, image]
        for rec in chunks[b"OBJ "]:
            nvid = struct.unpack_from("<i", rec, 0)[0]
            name, o = cstring(rec, 4)
            fixed = bytearray(rec[o:o + 0x26c])
            image, _ = cstring(rec, o + 0x26c)
            self.objects.append([nvid, name, fixed, image])
        self.constants = bytearray(chunks[b"CNST"][0])
        self.weapons = [bytearray(r) for r in chunks[b"WEAP"]]
        self.sounds = []
        for rec in chunks[b"SFX "]:
            files, o = [], 1
            for _ in range(SOUND_FILES):
                s, o = cstring(rec, o)
                files.append(s)
            self.sounds.append([rec[0], files])
        self.game_objects = {o[0] for o in self.objects}
        self.own = {}        # (nvid, column) -> bytes: the fields kept beside the record (mod_fields.OWN), as Object::own
        self.game_weapons, self.game_sounds = len(self.weapons), len(self.sounds)
        self.owners = {}     # "table|key|column" -> (mod, bytes)
        self.ids = {"objects": {}, "weapons": {}, "sounds": {}}   # "mod:name" -> number, of the mods applied
        self.numbers = [list(e) for e in numbers]   # the table: [mod:name, number], kept and added to
        self.standing = []   # the last mod's new types given STAND 1 (apply_mod), for its report line
        self.notes = []      # the last mod's lines of its types' sizes taken from their pictures (apply_mod)
        self.palette, self.names = [], []   # the last mod's JSON things' palette rows and names (apply_mod)
        self.game_dir = None   # where the game's own pictures are (None: not looked at)
        self.frame_speeds = {}   # a picture's frameSpeed, its head read once a merge (fire_lines)
        self.apart = 0           # the bytes of the pictures loaded apart for the mods' colours (colour_lines; 591, 636)
        self.apart_copies = {}   # (picture in small letters, colour's bytes) -> (the type it was loaded for, its spelling)
        self.own_pictures = {}   # a mod's own picture as its cells spell it, in small letters -> (its file, the mod) (636)

    def data(self):
        obj = [struct.pack("<i", n) + name + b"\0" + bytes(fixed) + image + b"\0" for n, name, fixed, image in self.objects]
        sfx = [bytes([p]) + b"".join(f + b"\0" for f in files) for p, files in self.sounds]
        return write_chunks([(b"OBJ ", 0x80000000, 0, obj), (b"CNST", 0x80000000, 0, [bytes(self.constants)]),
                             (b"WEAP", 0x80000000, 0, [bytes(w) for w in self.weapons]), (b"SFX ", 0x80000000, 0, sfx)])

    def number_of(self, full):
        """The number a new object type gets: its own from the table, else the lowest free one."""
        for name, n in self.numbers:
            if name == full:
                return n
        used = self.game_objects | {n for _, n in self.numbers}
        for n in range(POOL_FIRST, POOL_LAST + 1):
            if n not in used:
                self.numbers.append([full, n])
                return n
        raise DataError(f"no free object number for {full} (the numbers {POOL_FIRST}-{POOL_LAST} are all taken)")

    def shown(self, table, number):
        """A key as the report says it: mod:name for a mod's object, weapon or sound, else the number."""
        for full, n in self.ids.get(table, {}).items():
            if n == number:
                return full
        return str(number)


OBJ_OFFSETS = {}
_at = 0
for _c, _k in OBJ_HEAD:
    OBJ_OFFSETS[_c] = _at
    _at += int(_k[1:]) if _k[0] == "b" else 4
for _i, (_c, _k) in enumerate(OBJ_TAIL):
    OBJ_OFFSETS[_c] = 0x250 + 4 * _i
ANIM_FIELDS = {c: i for i, (c, _) in enumerate(OBJ_ANIM)}
OWN_COLUMNS = [x.name for x in mod_fields.FIELDS["objects"] if x.offset == mod_fields.OWN]   # kept beside the record
WEAPON_OFFSETS = {c: 4 * i for i, (c, _) in enumerate(WEAPON)}


def reference_number_ok(column, n):
    """A number a reference cell gives (619): 0 to 2147483647 (mods_merge.h reference_number_ok, the same rule);
    childNvid alone keeps its numbers below 0, the game's own (an animation's child made at a spread)."""
    return column == "childNvid" or 0 <= n <= 0x7fffffff


def reference_number_why(table, n):
    what = {"objects": "object", "weapons": "weapon", "sounds": "sound"}[table]
    return f"{n} names no {what} (a number is 0 to 2147483647)"


def resolve(st, table, text, name, requires, own):
    """The number a cell names: a number as it is; a name - this mod's own (`own`: its new ones of that table);
    mod:name - one of a required mod's. ValueError with the reason."""
    t = text.strip(SPACE)
    n = mod_int(t)
    if n is not None:
        return n
    what = table[:-1] if table != "objects" else "object"
    if ":" in t:
        mod, _, id_ = t.partition(":")
        if mod == name:
            t = id_
        else:
            if mod not in requires:
                raise ValueError(f"names {t}, but {mod} is not in requires= of its mod.ini")
            if t not in st.ids[table]:
                raise ValueError(f"no {what} {id_} in {mod}")
            return st.ids[table][t]
    if not good_id(t):
        raise ValueError("not a number nor a name")
    if t not in own:
        raise ValueError(f"no {what} {t} in this mod")
    return own[t]


SIZES_DEFAULT = (30, 20, 30)   # a picture that cannot be measured: the game's bushes' (936)


def picture_sizes(data, n_dir, step):
    """(sizeX, sizeY, sizeZ, heights) a sprite picture's bytes give a type of `n_dir` directions whose looks are `step`
    frames apart - mods_merge.h's vid_sizes.h, rule for rule (docs/dev/mods.md "Sizes from the picture"): in each look
    (the first frame of a direction) the drawn pixels' width, and the tallest pixel's height (depth / 8 - 128, imageFlags
    1 | 4 | 8) or, without heights, how far the drawn rows reach above the middle of the picture's box; sizeX the lower
    median of the widths, sizeY two thirds of it, sizeZ the lower median of the heights, each at least 1. ValueError
    with the reason when it cannot tell."""
    def u32(b, o):
        return struct.unpack_from("<I", b, o)[0]

    def s16(b, o):
        return struct.unpack_from("<h", b, o)[0]

    def u16(b, o):
        return struct.unpack_from("<H", b, o)[0]
    if len(data) < 12 or data[:4] != b"RES " or data[8:12] != b"VID ":
        raise ValueError("not a picture file")
    head = frames = None
    o = 12
    while o + 12 <= len(data):
        cid, size, flags = data[o:o + 4], u32(data, o + 4), u32(data, o + 8)
        if size > len(data) - o - 8:
            raise ValueError("not a picture file")
        end, count, r = o + 8 + size, flags, o + 12
        if flags & 0x80000000:
            if o + 20 > len(data):
                raise ValueError("not a picture file")
            count, r = u32(data, o + 16), o + 20
        records = []
        for _ in range(count):
            if r + 4 > end or u32(data, r) > end - r - 4:
                raise ValueError("not a picture file")
            records.append(data[r + 4:r + 4 + u32(data, r)])
            r += 4 + u32(data, r)
        if cid == b"HEAD" and head is None and records:
            head = records[0]
        elif cid == b"DATA" and frames is None:
            frames = records
        o = end + (size & 1)
    if head is None or frames is None or len(head) < 10:
        raise ValueError("no HEAD or DATA")
    flags, h = u16(head, 0), s16(head, 8)
    if flags & (0x20 | 0x80):
        raise ValueError("a texture picture, not a sprite")
    if flags & 0x100:
        raise ValueError("compressed frames")
    heights = flags & 0xf == 0xd
    pixel = (1 if flags & 8 else 2) + (2 if flags & 4 else 0)

    def look(frame):
        for _ in range(8):   # a frame of size 2 reuses another (its number after the size)
            if not 0 <= frame < len(frames):
                return None
            rec = frames[frame]
            if len(rec) == 6 and u32(rec, 0) == 2:
                frame = s16(rec, 4)
                continue
            if len(rec) < 6 or s16(rec, 4) < 0:
                return None
            at = 6 + s16(rec, 4) * 6
            if at + 4 > len(rec):
                return None
            first, rows = s16(rec, at), s16(rec, at + 2)
            at += 4
            if rows < 0:
                return None
            x0 = y0 = z = 0
            x1 = -1
            for y in range(rows):
                x = 0
                while True:
                    if at + 2 > len(rec):
                        return None
                    skip, cnt = rec[at], rec[at + 1]
                    at += 2
                    if not skip and not cnt:
                        break
                    x += skip
                    if at + cnt * pixel > len(rec):
                        return None
                    if cnt:
                        if x1 < x0:
                            x0, x1, y0 = x, x + cnt - 1, first + y
                        else:
                            x0, x1, y0 = min(x0, x), max(x1, x + cnt - 1), min(y0, first + y)
                        if heights:
                            for k in range(cnt):
                                z = max(z, u16(rec, at + 2 * k) // 8 - 128)
                    at += cnt * pixel
                    x += cnt
            if x1 < x0:
                return None
            return x1 - x0 + 1, z, max(0, int(h / 2) - y0)
        return None
    widths, tops = [], []
    for k in range(min(max(n_dir, 1), len(frames))):
        m = look(k * step) if 0 <= k * step < len(frames) else None
        if m:
            widths.append(m[0])
            tops.append(m[1] if heights else m[2])
    if not widths:
        raise ValueError("no drawn pixels in its frames")

    def lower_median(v):
        return sorted(v)[(len(v) - 1) // 2]
    x = max(1, lower_median(widths))
    return x, max(1, (2 * x + 1) // 3), max(1, lower_median(tops)), heights


def named_like(ident, types):
    """The mod's new types ([(name, number)] in the order added) whose names are most like `ident`, as mods_merge.h's
    named_like: the longest same start, at least 3 letters and half the longer name."""
    out, best = [], 0
    for t, _ in types:
        k = 0
        while k < len(ident) and k < len(t) and ident[k] == t[k]:
            k += 1
        if k < 3 or 2 * k < max(len(ident), len(t)) or k < best:
            continue
        if k > best:
            out = []
        best = k
        out.append(t)
    return out


def read_tsv_rows(path):
    """(columns, [(line, cells)]) as mods_merge.h's read_tsv reads a table (comments, blank lines and a BOM skipped, a
    short row filled with empty cells); None when it has a row longer than its header."""
    text = open(path, "rb").read().decode("utf-8", errors="replace")
    if text.startswith("﻿"):
        text = text[1:]
    columns, rows = None, []
    for number, line in enumerate(text.split("\n"), 1):
        line = line.rstrip("\r\n")
        if not line.strip(SPACE) or line[0] == "#":
            continue
        cells = line.split("\t")
        if columns is None:
            columns = cells
        elif len(cells) > len(columns):
            return None
        else:
            rows.append((number, cells + [""] * (len(columns) - len(cells))))
    return columns or [], rows


def json_doubles(folder, places):
    r"""A thing's palette or name in a language given both by a JSON file and by palette.tsv or a lang\<code>\strings.ini
    (`places`: json_parts's): a mistake naming both places, as mods_merge.h's json_doubles - inside one mod a thing is
    said once."""
    path = os.path.join(folder, "palette.tsv")
    read = read_tsv_rows(path) if os.path.isfile(path) else None
    if read and "nvid" in read[0]:
        key = read[0].index("nvid")
        for number, cells in read[1]:
            ident = cells[key].strip(SPACE)
            if ("palette", ident) in places:
                raise DataError(f"{places[('palette', ident)]}: {ident} has a row in palette.tsv:{number} too - a thing's place "
                                "in the palette is given once, in palette.tsv or in its JSON file")
    for code in mod_folders_any(os.path.join(folder, "lang")):
        for number, ident, _ in units_of(os.path.join(folder, "lang", code, "strings.ini")):
            if ("names", ident, code) in places:
                raise DataError(f"{places[('names', ident, code)]}: {ident} has a name in lang\\{code}\\strings.ini:{number} too - "
                                "a thing's name in a language is given once, in strings.ini or in its JSON file")


def units_of(path):
    """The [Units] keys of a strings.ini as mods.cpp's read_units reads them: [(line, key, value)]."""
    if not os.path.isfile(path):
        return []
    text = open(path, "rb").read().decode("utf-8", errors="replace")
    if text.startswith("﻿"):
        text = text[1:]
    out, section = [], ""
    for number, line in enumerate(text.split("\n"), 1):
        line = line.strip(SPACE)
        if not line or line[0] == ";":
            continue
        if line[0] == "[":
            section = line.lower()
        elif section == "[units]" and "=" in line:
            k, v = line.split("=", 1)
            out.append((number, k.strip(SPACE), v.strip(SPACE)))
    return out


def side_file_warnings(folder, name, types):
    r"""The report's warnings for names of the mod's palette.tsv, colours.tsv, events.tsv, lang\<code>\strings.ini
    ([Units]) and icons\*.png that are none of the types it adds (`types`: [(name, number)]), as mods_merge.h's
    side_file_warnings: mods.cpp reads them for the mod's own types only, so such a name does nothing."""
    known = {t for t, _ in types}
    out = []

    def like(ident):
        names = named_like(ident, types)
        return "; named like it: " + ", ".join(names) if names else ""
    for table in ("palette", "colours", "events"):
        fname = table + ".tsv"
        path = os.path.join(folder, fname)
        read = read_tsv_rows(path) if os.path.isfile(path) else None
        if not read or "nvid" not in read[0]:
            continue
        key = read[0].index("nvid")
        first = {}
        for number, cells in read[1]:
            ident = cells[key].strip(SPACE)
            if ident and ident not in known:
                out.append(f"{name}:{ident}: {fname}:{number}: no type {ident} in this mod - the row does nothing" + like(ident))
            elif ident and ident in first:   # a thing said twice in one table: the later row is taken, as before
                out.append(f"{name}:{ident}: {fname}:{number}: a row of {ident} again (also {fname}:{first[ident]}) - the later is "
                           "taken; a thing is said once")
            first.setdefault(ident, number)
    for code in mod_folders_any(os.path.join(folder, "lang")):
        shown = f"lang\\{code}\\strings.ini"
        path = os.path.join(folder, "lang", code, "strings.ini")
        if not os.path.isfile(path):
            continue
        text = open(path, "rb").read().decode("utf-8", errors="replace")
        if text.startswith("﻿"):
            text = text[1:]
        section, first = "", {}
        for number, line in enumerate(text.split("\n"), 1):   # as mods.cpp's read_units
            line = line.strip(SPACE)
            if not line or line[0] == ";":
                continue
            if line[0] == "[":
                section = line.lower()
                continue
            if section != "[units]" or "=" not in line:
                continue
            ident = line.split("=", 1)[0].strip(SPACE)
            if ident and ident not in known:
                out.append(f"{name}:{ident}: {shown}:{number}: no type {ident} in this mod - the name is never shown" + like(ident))
            elif ident and ident in first:
                out.append(f"{name}:{ident}: {shown}:{number}: a name of {ident} again (also {shown}:{first[ident]}) - the later is "
                           "taken; a thing is said once")
            first.setdefault(ident, number)
    icons = os.path.join(folder, "icons")
    files = sorted((f for f in os.listdir(icons) if len(f) > 4 and f[-4:].lower() == ".png" and os.path.isfile(os.path.join(icons, f))),
                   key=lambda f: (f.lower(), f)) if os.path.isdir(icons) else []
    for f in files:
        ident = f[:-4]
        if not any(t.lower() == ident.lower() for t in known):   # the game opens icons\<name>.png: Windows' names, case ignored
            out.append(f"{name}:{ident}: icons\\{f}: no type {ident} in this mod - the picture is never shown" + like(ident))
    return out


# ------------------------------------------------- one file per thing (JSON) ---
#
# A mod may write its things as JSON files, one per thing: objects\<name>.json (an object type: its fields by the
# tables' column names, its animations, its palette and names, and the parts it names written in place: the type linked
# on it, its weapon, what an animation throws, the sound it plays), weapons\<name>.json and sounds\<name>.json for one
# that stands alone; mod.json is the manifest instead of mod.ini. Read leniently (// and /* */ comments, a trailing
# comma), checked strictly ("format": 1 in every file, an unknown key an error). Each file becomes rows of the tables,
# as RESTool's files do, so everything after is the tables' rule. docs/dev/mods.md "One file per thing"; mods_merge.h's
# read_json is the same rule, word for word in its errors.

JSON_FORMAT = 1   # the files' format this reader knows
JSON_KINDS = [("objects", "objects", "an object type"), ("weapons", "weapons", "a weapon"), ("sounds", "sounds", "a sound")]
JSON_NESTED = mod_fields.IN_PLACE   # a field that names a thing, and the suffix of one written in place there
JSON_WS = " \t\r\n"
# Python's json messages in our words (the C++ reader says the same at the same place)
JSON_WORDS = [("Expecting value", "no value here (a text needs \"quotes\"; true, false and null are written small)"),
              ("Expecting property name enclosed in double quotes", "a key in \"quotes\" is expected here"),
              ("Expecting ':' delimiter", "a colon (:) is missing after the key"),
              ("Expecting ',' delimiter", "a comma is missing before this"),
              ("Unterminated string starting at", "a text starts here and is never closed with \""),
              ("Invalid control character at", "a line break or a tab inside a text (write \\n or \\t)"),
              ("Invalid \\uXXXX escape", "\\u needs four hex digits"),
              ("Invalid \\escape", "a backslash JSON does not know: write a path with / (vid/my.vid), or \\\\"),
              ("Extra data", "more after the end of the file's { }")]


class JObj(list):
    """A JSON object as read: its (key, value) pairs in the file's order, a key twice kept twice."""


class JNum(str):
    """A JSON number as written (1e2 stays 1e2: a cell's text)."""


class JConst(str):
    """NaN, Infinity or -Infinity, which Python's json takes and JSON does not."""


def json_clean(text):
    """The text with its comments (// to the line's end, /* */) and the commas before a } or ] made spaces, every
    other character in its place (so a mistake's line and column stay the file's). DataError-free: (text, None), or
    (None, index of a /* never closed)."""
    out, i, n, in_text = list(text), 0, len(text), False
    while i < n:
        ch = text[i]
        if in_text:
            if ch == "\\":
                i += 2
                continue
            in_text = ch != '"'
        elif ch == '"':
            in_text = True
        elif text.startswith("//", i):
            while i < n and text[i] != "\n":
                out[i] = " "
                i += 1
            continue
        elif text.startswith("/*", i):
            end = text.find("*/", i + 2)
            if end < 0:
                return None, i
            for j in range(i, end + 2):
                if text[j] != "\n":
                    out[j] = " "
            i = end + 2
            continue
        i += 1
    i, in_text = 0, False
    while i < n:
        ch = out[i]
        if in_text:
            if ch == "\\":
                i += 2
                continue
            in_text = ch != '"'
        elif ch == '"':
            in_text = True
        elif ch == ",":
            j = i + 1
            while j < n and out[j] in JSON_WS:
                j += 1
            if j < n and out[j] in "}]":
                out[i] = " "
        i += 1
    return "".join(out), None


def json_read(data, shown):
    r"""A JSON file's bytes read leniently (a UTF-8 BOM, comments, trailing commas): JObj, list, str, JNum, JConst,
    True, False or None. DataError "<shown>:<line>:<column>: <what is wrong>" for a mistake of the text."""
    try:
        text = data.decode("utf-8")
    except UnicodeDecodeError:
        raise DataError(f"{shown}: not UTF-8 text") from None
    if text.startswith("﻿"):
        text = text[1:]
    clean, open_at = json_clean(text)
    if clean is None:
        line = text.count("\n", 0, open_at) + 1
        raise DataError(f"{shown}:{line}:{open_at - text.rfind(chr(10), 0, open_at)}: a /* comment is never closed")
    try:
        return json.loads(clean, object_pairs_hook=JObj, parse_int=JNum, parse_float=JNum, parse_constant=JConst)
    except json.JSONDecodeError as e:
        words = next((w for m, w in JSON_WORDS if e.msg.startswith(m)), e.msg)
        raise DataError(f"{shown}:{e.lineno}:{e.colno}: {words}") from None


def json_what(value):
    """What a JSON value is, in words, for an error."""
    return ("an object { }" if isinstance(value, JObj) else "a list [ ]" if isinstance(value, list) else
            "true" if value is True else "false" if value is False else "null" if value is None else
            f"{value} (not a number of JSON)" if isinstance(value, JConst) else "a number" if isinstance(value, JNum) else "a text")


def json_text(value):
    """A JSON text (not a number): the string, else None."""
    return str(value) if isinstance(value, str) and not isinstance(value, (JNum, JConst)) else None


def json_count(value):
    """A JSON number that is a whole number: its value, else None."""
    return int(value) if isinstance(value, JNum) and mod_int(value) is not None and "x" not in value.lower() else None


def mod_entry(entry):
    """One mod of a list as depends / requires= writes it (mods_merge.h mod_entry): "glow-lib" or "glow-lib >= 1.2" -
    (id, version or ""); DataError's text when it is neither."""
    at = entry.find(">=")
    ident = (entry if at < 0 else entry[:at]).strip(SPACE)
    version = "" if at < 0 else entry[at + 2:].strip(SPACE)
    if not good_folder_name(ident):
        raise DataError(f"'{entry}' is not a mod's id (letters a-z, digits, - and _), with \">= 1.2\" after it for the oldest "
                        "version it takes")
    if at >= 0 and not (version and "0" <= version[0] <= "9" and all("0" <= c <= "9" or c == "." for c in version)):
        raise DataError(f"'{entry}': a version is numbers with dots (1.2)")
    return ident, version


def manifest_of(folder):
    r"""A mod's manifest: mod.json, or mod.ini - ({name, version, author, description, requires, optional, incompatible,
    enabled, file, order, openlocoland, notes, minimum}, None), or ({...}, the error) for a mod.json that cannot be read
    or holds a mistake, or a version asked for that is not one (as mods_merge.h's read_manifest). requires, optional and
    incompatible are comma lists of ids, minimum {id: the oldest version of it taken}, enabled "0" for a mod switched off."""
    json_path, ini_path = os.path.join(folder, "mod.json"), os.path.join(folder, "mod.ini")
    if not os.path.isfile(json_path):
        out = read_mod_ini(ini_path) if os.path.isfile(ini_path) else {}
        out.update(file="mod.ini", order=[], notes=[], minimum={})
        if "requires" in out:
            ids = []
            for entry in (e.strip(SPACE) for e in out["requires"].split(",")):
                if not entry:
                    continue
                if ">=" in entry:
                    try:
                        ident, version = mod_entry(entry)
                    except DataError as e:
                        return out, f"mod.ini: requires: {e}"
                    out["minimum"][ident] = version
                    ids.append(ident)
                else:
                    ids.append(entry)
            out["requires"] = ", ".join(ids)
        return out, None
    out = {"file": "mod.json", "order": [], "notes": [], "minimum": {}}
    if os.path.isfile(ini_path):
        return out, "mod.ini and mod.json both - a mod has one or the other"
    try:
        top = json_read(open(json_path, "rb").read(), "mod.json")
        if not isinstance(top, JObj):
            raise DataError(f"mod.json: the file holds {json_what(top)}, not an object {{ }}")
        check_format(top, "mod.json")
        seen = set()
        for key, value in top:
            if key in seen:
                raise DataError(f"mod.json: {key}: given twice")
            seen.add(key)
            if key in ("format", "$schema", "note") or key.startswith("x-"):
                continue
            if key in ("id", "name", "version", "author", "description", "openlocoland"):
                if json_text(value) is None:
                    raise DataError(f"mod.json: {key}: {json_what(value)} where a text is expected")
                if key == "id" and value != os.path.basename(os.path.abspath(folder)):
                    raise DataError(f"mod.json: id '{value}': a mod's id is its folder's name "
                                    f"({os.path.basename(os.path.abspath(folder))})")
                if key != "id":
                    out[key] = str(value).strip(SPACE)
            elif key in ("depends", "order", "optional", "incompatible"):
                if not isinstance(value, list) or isinstance(value, JObj) or any(json_text(v) is None for v in value):
                    raise DataError(f"mod.json: {key}: a list of texts is expected ([\"a\", \"b\"])")
                ids = []
                for v in value:
                    if key == "depends":
                        try:
                            ident, version = mod_entry(v)
                        except DataError as e:
                            raise DataError(f"mod.json: depends: {e}")
                        if version:
                            out["minimum"][ident] = version
                        ids.append(ident)
                    elif not (good_id(v) if key == "order" else good_folder_name(v)):
                        raise DataError(f"mod.json: {key}: '{v}' is not " +
                                        ("a thing's name" if key == "order" else "a mod's id (letters a-z, digits, - and _)"))
                    else:
                        ids.append(str(v))
                if key == "depends":
                    out["requires"] = ", ".join(ids)
                elif key == "order":
                    out["order"] = ids
                else:
                    out[key] = ", ".join(ids)
            elif key == "enabled":
                if not isinstance(value, bool):
                    raise DataError(f"mod.json: enabled: {json_what(value)} where true or false is expected")
                out["enabled"] = "1" if value else "0"
            elif key == "everyMap":   # its script runs on every map (mods_merge.h EVERY_MAP_SINCE)
                if not isinstance(value, bool):
                    raise DataError(f"mod.json: everyMap: {json_what(value)} where true or false is expected")
                out["everymap"] = "1" if value else "0"
            elif key == "scripts":
                if not isinstance(value, list) or isinstance(value, JObj) or any(json_text(v) is None for v in value):
                    raise DataError("mod.json: scripts: a list of texts is expected ([\"helpers.lgc\", \"lights.lgc\"])")
                for v in value:
                    if len(v) < 5 or _alower(v[-4:]) != ".lgc" or any(c in v for c in "\\/:") or file_path_problem(v):
                        raise DataError(f"mod.json: scripts: '{v}' is not the name of a file of its scripts folder (name.lgc)")
                out["scripts"] = [str(v) for v in value]
            elif key == "categories":
                out["notes"].append("mod.json: categories: the palette's categories are not supported yet - the rest of the mod loads")
            else:
                raise DataError(f"mod.json: {key}: no such key in a mod.json (format, id, name, version, author, description, "
                                "openlocoland, depends, optional, incompatible, enabled, order, scripts, everyMap, note)")
    except DataError as e:
        return out, str(e)
    return out, None


def check_format(top, shown):
    """A file's "format": 1 - DataError for none, one that is not a whole number, or one this reader does not know."""
    value = next((v for k, v in top if k == "format"), None)
    if not any(k == "format" for k, _ in top):
        raise DataError(f"{shown}: format: missing - every file says \"format\": {JSON_FORMAT}")
    n = json_count(value)
    if n is None:
        raise DataError(f"{shown}: format: {json_what(value)} where a whole number is expected")
    if n > JSON_FORMAT:
        raise DataError(f"{shown}: format {n}: this OpenLocoland reads format {JSON_FORMAT} - the mod needs a newer one")
    if n < 1:
        raise DataError(f"{shown}: format {n}: not a format (the first is 1)")


def cell_text(kind, raw):
    """The text of a cell that mod_cell reads back to the same bytes (a float by its bits, 0x...), for a thing that
    starts from a base."""
    if kind == "t":
        return raw.decode(ENCODING)
    if kind == "m":
        return damage_vs_text(raw)
    if kind == "g":
        return colour_text(raw)
    if kind[0] == "b":
        return raw.hex()
    if kind == "p":
        return str(raw[0])
    v = struct.unpack("<I", raw)[0]
    if kind in ("f", "h"):
        return "0x%08x" % v if kind == "f" else "0x%x" % v
    return str(struct.unpack("<i", raw)[0]) if kind in ("i", "c") else str(v)


def zero_text(kind):
    """What null sets a field to: nothing, 0."""
    return "" if kind in ("t", "m", "g") or kind[0] == "b" else "0"


WAV_HEAD_READ, VID_HEAD_READ = 65536, 4096   # how much of a file the report's checks read (as mods_merge.h)


WAV_NOT_WAV = "not a WAV file (RIFF WAVE)"   # wav_problem's answer that is a warning


def wav_problem(data, cut=False):
    """What a mod's WAV file is, when it is not the kind the game's own sounds are (22050 Hz, 16 bit, mono PCM): "" when
    it is, or when `cut` (only the file's head was read) and its fmt chunk is not in it (as mods_merge.h's wav_problem):
    a chunk whose size reaches past what was read ends the look."""
    bad = "not a WAV file (RIFF WAVE)"
    if len(data) < 12 or data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        return bad
    at = 12
    while at + 8 <= len(data):
        size = struct.unpack_from("<I", data, at + 4)[0]
        if size > len(data) - at - 8:
            return "" if cut else bad
        if data[at:at + 4] == b"fmt ":
            if size < 16:
                return bad
            fmt, channels, rate = struct.unpack_from("<HHI", data, at + 8)
            bits = struct.unpack_from("<H", data, at + 22)[0]
            if fmt == 1 and channels == 1 and rate == 22050 and bits == 16:
                return ""
            return (f"not plain PCM (format {fmt}), " if fmt != 1 else "") + f"{rate} Hz, {bits} bit, " + \
                ("mono" if channels == 1 else "stereo" if channels == 2 else f"{channels} channels") + \
                " - the game's own sounds are 22050 Hz, 16 bit, mono; another kind is not tried (it may play at another pitch or not at all)"
        at += 8 + size + (size & 1)
    return "" if cut else bad


def like_name(key, keys):
    """The name a mistaken field or column most likely meant, as mods_merge.h's like_name: one of `keys` in other
    capitals, else the one nearest by letters changed, added, left out or swapped side by side - one for a key under 6
    letters, two from 6 up, none under 3 - and only when no other name is as near; None."""
    for k in keys:
        if k.lower() == key.lower():
            return k
    a = key.lower()
    if len(a) < 3:
        return None
    reach = 1 if len(a) < 6 else 2
    best, best_d, tie = None, reach + 1, False
    for k in keys:
        b = k.lower()
        if abs(len(a) - len(b)) > reach:
            continue
        d = [[0] * (len(b) + 1) for _ in range(len(a) + 1)]
        for i in range(len(a) + 1):
            d[i][0] = i
        for j in range(len(b) + 1):
            d[0][j] = j
        for i in range(1, len(a) + 1):
            for j in range(1, len(b) + 1):
                d[i][j] = min(d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + (a[i - 1] != b[j - 1]))
                if i > 1 and j > 1 and a[i - 1] == b[j - 2] and a[i - 2] == b[j - 1]:
                    d[i][j] = min(d[i][j], d[i - 2][j - 2] + 1)
        dist = d[len(a)][len(b)]
        if dist < best_d:
            best_d, best, tie = dist, k, False
        elif dist == best_d and best is not None and b != best.lower():   # none yet: no tie (640; C++ compares with "")
            tie = True
    return None if tie else best


def json_files(folder, order):
    r"""The JSON files of a mod's things: [(table, name, shown, path)] - objects\ first (those `order` names first, in
    its order), then weapons\ and sounds\, each by name. DataError for a name that is not one."""
    out = []
    for sub, table, _ in JSON_KINDS:
        d = os.path.join(folder, sub)
        names = sorted((f for f in os.listdir(d) if f[-5:].lower() == ".json" and os.path.isfile(os.path.join(d, f))),
                       key=lambda f: (f.lower(), f)) if os.path.isdir(d) else []
        if table == "objects":
            listed = []
            for ident in order:
                f = next((f for f in names if f[:-5] == ident), None)
                if f is None:
                    raise DataError(f"mod.json: order: no objects\\{ident}.json")
                listed.append(f)
            names = listed + [f for f in names if f not in listed]
        for f in names:
            if not good_id(f[:-5]):
                raise DataError(f"{sub}\\{f}: '{f[:-5]}' is not a name (a letter or _ first, then letters, digits, _ - .)")
            out.append((table, f[:-5], f"{sub}\\{f}", os.path.join(d, f)))
    return out


# The kinds of a mod's mistakes that are only warnings (mods_merge.h WARNINGS, the same list): the mod is applied
# without the part the warning names, a "warning: ..." line after its line in the report; every other mistake leaves
# the whole mod out. The maintainer sorts them one kind at a time (2026-12-10): a kind moves by being put in or taken
# out. "unknown-column": a table's column, a JSON thing's key, its animation's field or its palette block's key.
WARNINGS = {"unknown-column"}


def json_parts(folder, name, requires, st, order=(), notes=None, skip_base=False, tables=(), places=None, slips=None):
    r"""What a mod's JSON files give the tables: (parts as mod_parts gives them - a part per file and table, `where`
    naming each cell given by its path in the file -, [(type, group, army)] of the palette, [(type, language, name)]).
    `st` (a ModState) gives the things a "base" names; without it a base is an error, or left out with `skip_base`.
    `notes`, a dict, gets each thing's "note": {(table, key) or ("animations", key, animation): text}. `tables`: the
    mod's other parts (mod_parts), whose things a base of this mod may name. `places`, a dict, gets where each palette
    block and name is: {("palette", type) or ("names", type, language): "<file> (<path>)"}. DataError naming the file
    and the path."""
    parts, palette, names, defined = [], [], [], {}
    things, bases, files = {}, [], []   # the things defined here, those that start from a base, (file, rows) of each
    for table, stem, shown, path in json_files(folder, order):
        top = json_read(open(path, "rb").read(), shown)
        if not isinstance(top, JObj):
            raise DataError(f"{shown}: the file holds {json_what(top)}, not an object {{ }}")
        check_format(top, shown)
        out = {t: ([], []) for t in ("objects", "animations", "weapons", "sounds")}

        def fail(where, text):
            raise DataError(f"{shown}: {where}{': ' if where else ''}{text}")

        def thing(table, obj, ident, path, top_level):
            """One thing (and those written in place in it) into `out`; returns its name."""
            prefix = path + "." if path else ""
            what = next(w for _, t, w in JSON_KINDS if t == table)
            pairs, seen = list(obj), set()
            for key, _ in pairs:
                if key in seen:
                    fail(prefix + key, "given twice")
                seen.add(key)
            got = dict(pairs)
            changes = None
            if "changes" in got:
                if not top_level:
                    fail(prefix + "changes", "only a file's own thing changes one that exists - a thing written in place is new")
                if "base" in got:
                    fail("changes", "a thing changes one that exists or starts from a base, not both")
                c = json_text(got["changes"])
                mod_, colon, rest = (c or "").partition(":")
                if c is None or not colon or not ((mod_ == "game" and mod_int(rest) is not None and "x" not in rest.lower())
                                                  or (good_folder_name(mod_) and good_id(rest) and mod_ != name)):
                    fail("changes", f"'{c if c is not None else json_what(got['changes'])}': game:<number> (game:258) or "
                                    "<mod>:<name> of a mod in depends")
                changes = rest if mod_ == "game" else c
            if "id" in got:
                v = json_text(got["id"])
                if top_level and v != ident:
                    fail("id", f"'{v if v is not None else json_what(got['id'])}': a file's thing is named by the file "
                               f"({shown} is {ident})")
                if not top_level:
                    if v is None or not good_id(v):
                        fail(prefix + "id", f"'{v if v is not None else json_what(got['id'])}': not a name (a letter or _ "
                                            "first, then letters, digits, _ - .)")
                    ident = v
            if changes is None:
                first = defined.setdefault((table, ident), (shown, path))
                if first != (shown, path):
                    fail(path, f"{ident} is defined twice - also in {first[0]}" + (f" ({first[1]})" if first[1] else ""))
            key_col = MOD_KEYS[table][0]
            row, cells = {c: "" for c in COLUMNS[table]}, {key_col: (None, path)}
            row[key_col] = changes if changes is not None else ident
            out[table][0].append((None, row))
            out[table][1].append(cells)
            anims = {}   # animation -> (row, cells)
            kinds = KINDS[table]
            file_out = out
            if notes is not None and "note" in got:
                notes[(table, row[key_col])] = str(got["note"])

            def anim_row(a):
                if a not in anims:
                    r = {c: "" for c in COLUMNS["animations"]}
                    r.update(nvid=row[key_col], anim=ANIMATIONS[a])
                    anims[a] = (r, {})
                    file_out["animations"][0].append((None, r))
                    file_out["animations"][1].append(anims[a][1])
                return anims[a]
            if "base" in got and not skip_base:   # read once every file is: the base may be a thing of any of them
                bases.append({"table": table, "ident": ident, "row": row, "cells": cells, "anims": anims,
                              "anim_row": anim_row, "base": got["base"], "where": prefix + "base", "shown": shown, "path": path})
            if changes is None:
                things[(table, ident)] = {"row": row, "cells": cells, "anims": anims, "shown": shown, "path": path}

            def value_of(tbl, col, value, where, owner_anim=None):
                """A field's value as a cell's text; a thing written in place is read and named."""
                if (tbl, col) in JSON_NESTED:
                    target = REFERENCES[(tbl, col)]
                    if isinstance(value, JObj):
                        suffix = JSON_NESTED[(tbl, col)]
                        return thing(target, value, f"{ident}.{owner_anim}.{suffix}" if owner_anim else f"{ident}.{suffix}",
                                     where, False)
                    t = json_text(value)
                    if t is not None and t.startswith("game:"):
                        if mod_int(t[5:]) is None or "x" in t[5:].lower():
                            fail(where, f"'{t}': the game's things are numbers (game:342)")
                        return t[5:]
                if value is None:
                    return zero_text(KINDS[tbl][col])
                if (value is True or value is False) and tbl == "objects" and col in mod_fields.SWITCHES:
                    return "1" if value else "0"   # a switch's true and false: the same cell as 1 and 0
                if isinstance(value, JObj) and KINDS[tbl][col] == "m":   # damageVs: {"class:B_Unit": 1.5} - the cell's text
                    items = []
                    for target, factor in value:
                        if target == "note" or target.startswith("x-"):
                            continue
                        if not isinstance(factor, JNum):
                            fail(f"{where}.{target}", f"{json_what(factor)} where a multiplier is expected (1.5)")
                        items.append(f"{target} x{factor}")
                    return ", ".join(items)
                if isinstance(value, JObj) and KINDS[tbl][col] == "g":   # colour: {"red": -40, "green": -40, "blue": -40}
                    levels = {"red": "0", "green": "0", "blue": "0"}
                    for channel, level in value:
                        if channel == "note" or channel.startswith("x-"):
                            continue
                        if channel not in levels:
                            fail(f"{where}.{channel}", "not a level of a colour (red, green, blue)")
                        if not isinstance(level, JNum):
                            fail(f"{where}.{channel}", f"{json_what(level)} where a level is expected (-40)")
                        levels[channel] = str(level)
                    return " ".join(levels.values())
                if not isinstance(value, str) or isinstance(value, JConst):
                    fail(where, f"{json_what(value)} where a value is expected")
                text = str(value)
                return text.replace("/", "\\") if KINDS[tbl][col] == "t" and col != "name" else text

            def unknown(where, key, keys, of):   # True: a warning (the key left out), else the mod's error
                like = like_name(key, keys)
                text = f"no field {key} in {of}" + (f" - {like}?" if like else "")
                if "unknown-column" not in WARNINGS:
                    fail(where, text)
                if slips is not None:
                    slips.append(f"{shown}: {where}: {text} - left out")
                return True
            given = set()
            for key, value in pairs:
                where = prefix + key
                if key in ("note", "id", "base", "changes") or key.startswith("x-") or (top_level and key in ("format", "$schema")):
                    continue
                if table == "objects" and key == "animations":
                    if not isinstance(value, JObj):
                        fail(where, f"{json_what(value)} where an object of animations is expected "
                                    "(\"animations\": {\"STAND\": {\"frames\": 1}})")
                    done = {}
                    for akey, avalue in value:
                        a = mod_anim(akey)
                        if a is None:
                            fail(f"{where}.{akey}", "not an animation (" + ", ".join(ANIMATIONS) + ")")
                        if a in done:
                            fail(f"{where}.{akey}", f"the animation {ANIMATIONS[a]} twice" +
                                 (f" (also as {done[a]})" if done[a] != akey else ""))
                        done[a] = akey
                        r, rc = anim_row(a)
                        if avalue is None:
                            for c, k in OBJ_ANIM:
                                r[c], rc[c] = zero_text(k), (None, f"{where}.{akey}")
                            continue
                        if not isinstance(avalue, JObj):
                            fail(f"{where}.{akey}", f"{json_what(avalue)} where an object of the animation's fields is expected")
                        anote = next((v for k, v in avalue if k == "note"), None)
                        if notes is not None and anote is not None:
                            notes[("animations", row[key_col], ANIMATIONS[a])] = str(anote)
                        aseen = set()
                        for fkey, fvalue in avalue:
                            fwhere = f"{where}.{akey}.{fkey}"
                            if fkey == "note" or fkey.startswith("x-"):
                                continue
                            c = COLUMN_ALIASES["animations"].get(fkey, fkey)
                            if c not in KINDS["animations"]:
                                if unknown(fwhere, fkey, [c for c, _ in OBJ_ANIM] + [k for k in COLUMN_ALIASES["animations"] if k != "NVid"],
                                           "an animation"):
                                    continue
                            if c in aseen:
                                fail(fwhere, f"the field {c} twice")
                            aseen.add(c)
                            r[c], rc[c] = value_of("animations", c, fvalue, fwhere, ANIMATIONS[a]), (None, fwhere)
                elif table == "objects" and key == "palette":
                    if changes is not None:
                        fail(where, "only for a new type (the game's types keep their place)")
                    if places is not None:
                        places[("palette", ident)] = shown + f" ({where})"
                    if value is False or value is True:
                        palette.append((ident, "-" if value is False else "", 0))
                        continue
                    if not isinstance(value, JObj):
                        fail(where, f"{json_what(value)} where false, true or {{\"group\": ..., \"army\": ...}} is expected")
                    group, army, pseen = "", 0, set()
                    for pkey, pvalue in value:
                        if pkey in pseen:
                            fail(f"{where}.{pkey}", "given twice")
                        pseen.add(pkey)
                        if pkey == "note" or pkey.startswith("x-"):
                            continue
                        if pkey == "group":
                            group = json_text(pvalue)
                            if group is None or not group.strip(SPACE) or group.strip(SPACE) == "-":
                                fail(f"{where}.group", f"{json_what(pvalue) if group is None else repr(group)}: a group of the "
                                                       "editor's palette (GroupTrainCombat ...); \"palette\": false leaves it out")
                            group = group.strip(SPACE)
                        elif pkey == "army":
                            army = json_count(pvalue)
                            if army is None or not 0 <= army <= 3:
                                fail(f"{where}.army", f"{json_what(pvalue) if army is None else army}: 0 ours, 1 the enemy's, "
                                                      "2 neutral, 3 pirates")
                        else:
                            unknown(f"{where}.{pkey}", pkey, ["group", "army"], "a palette block")
                    palette.append((ident, group, army))
                elif table == "objects" and key == "names":
                    if changes is not None:
                        fail(where, "only for a new type (the game's types keep their names)")
                    if not isinstance(value, JObj):
                        fail(where, f"{json_what(value)} where {{\"en\": \"...\", \"pl\": \"...\"}} is expected")
                    nseen = set()
                    for code, text in value:
                        if code == "note" or code.startswith("x-"):
                            continue
                        if not (2 <= len(code) <= 3 and code.isascii() and code.isalpha() and code.islower()):
                            fail(f"{where}.{code}", "a language is its code: en, pl, de, cs, hu, ru")
                        if code in nseen:
                            fail(f"{where}.{code}", "given twice")
                        nseen.add(code)
                        if json_text(text) is None:
                            fail(f"{where}.{code}", f"{json_what(text)} where a text is expected")
                        names.append((ident, code, str(text)))
                        if places is not None:
                            places[("names", ident, code)] = shown + f" ({where}.{code})"
                else:
                    c = COLUMN_ALIASES[table].get(key, key)
                    if c not in kinds or c in MOD_KEYS[table]:
                        extra = ["animations", "palette", "names"] if table == "objects" else []
                        if unknown(where, key, [c for c in kinds] + [k for k, v in COLUMN_ALIASES[table].items() if v in kinds] +
                                   ["base", "id", "note"] + extra, what):
                            continue
                    if c in given:
                        fail(where, f"the field {c} twice")
                    given.add(c)
                    row[c], cells[c] = value_of(table, c, value, where), (None, where)
            if table == "objects" and changes is None and not top_level and "palette" not in got:
                palette.append((ident, "-", 0))   # a part written in place: not offered unless it says so
            return ident

        thing(table, top, stem, "", True)
        files.append((shown, out))
    json_bases(bases, things, name, requires, st, tables, places)
    for shown, out in files:
        for t in ("objects", "animations", "weapons", "sounds"):
            if out[t][0]:
                parts.append((t, shown, COLUMNS[t], out[t][0], out[t][1]))
    return sorted(parts, key=lambda p: MOD_TABLES.index(p[0])), palette, names


def json_bases(bases, things, name, requires, st, tables, places=None):
    r"""The things of a mod's JSON files that start from a "base" (as mods_merge.h's JsonThings::bases), in the order the
    files give them: each takes every value of its base it does not give itself - a thing of the game (game:25), of a
    mod it depends on (mod:name; both from `st`), or of this mod, in any of its files or tables (its values as they
    give them, a base of its own first): a circle of bases is a mistake naming its files. DataError."""
    done, going = {}, []

    def where_of(e):
        return e["shown"] + (f" ({e['path']})" if e["path"] else "")

    def of_tables(table, ident):   # a thing of this mod's tables: its cells, its animations' cells
        cells, anims = {}, {}
        for t, fname, columns, rows, where in tables:
            if t not in (table, "animations") or (t == "animations" and table != "objects"):
                continue
            for i, (n, row) in enumerate(rows):
                if row[MOD_KEYS[t][0]].strip(SPACE) != ident:
                    continue
                given = where[i] if where is not None else {}
                got = {c: row[c] for c in columns if c not in MOD_KEYS[t] and (row[c] != "" or c in given)}
                if t == "animations":
                    a = mod_anim(row["anim"])
                    if a is not None:
                        anims.setdefault(a, {}).update(got)
                else:
                    cells.update(got)
        return cells, anims

    def final(table, ident):
        """This mod's thing's values, its base's taken in: ({column: text}, {animation: {column: text}})."""
        key = (table, ident)
        if key in done:
            return done[key]
        e = things.get(key)
        if e is None:
            return of_tables(table, ident)
        if key in going:
            chain = going[going.index(key):]
            b = next(x for x in bases if (x["table"], x["ident"]) == chain[-1])
            raise DataError(f"{b['shown']}: {b['where']}: '{json_text(b['base'])}': the bases go round in a circle - " +
                            ", ".join(where_of(things[k]) for k in chain))
        going.append(key)
        b = next((x for x in bases if (x["table"], x["ident"]) == key), None)
        if b is not None:
            take(b)
        going.pop()
        key_col = MOD_KEYS[table][0]
        done[key] = ({c: e["row"][c] for c in e["cells"] if c != key_col},
                     {a: {c: r[c] for c in rc} for a, (r, rc) in e["anims"].items()})
        return done[key]

    def take(e):
        table, text = e["table"], json_text(e["base"])
        what = next(w for _, t, w in JSON_KINDS if t == table)
        bare = what[what.index(" ") + 1:]

        def fail(words):
            raise DataError(f"{e['shown']}: {e['where']}: {words}")
        mod_, colon, rest = (text or "").partition(":")
        cells, anims, label = {}, {}, (None, e["where"])
        if text is not None and colon and mod_ == "game" and mod_int(rest) is not None and "x" not in rest.lower():
            if st is None:
                fail("the game's objects.res is needed to read a base of the game")
            n = mod_int(rest)
            if not (n in st.game_objects if table == "objects" else 0 <= n < (st.game_weapons if table == "weapons" else st.game_sounds)):
                fail(f"'{text}': no {bare} {n} in the game")
            cells, anims = record_cells(st, table, n)
            if table == "objects":
                cells["countsAs"] = str(n)   # the game's type it counts as (578), as mods_merge.h
        elif text is not None and colon and mod_ != name and good_folder_name(mod_) and good_id(rest):
            if mod_ not in requires:
                fail(f"'{text}': {mod_} is not in depends (requires=) of this mod")
            n = st.ids[table].get(text) if st is not None else None
            if n is None:
                fail(f"'{text}': no {bare} {rest} in {mod_}" if st is not None else "the game's objects.res is needed to read a "
                     "base of another mod")
            cells, anims = record_cells(st, table, n)
        elif text is not None and (not colon or mod_ == name) and good_id(rest if colon else text):
            own = rest if colon else text
            if (table, own) not in things and not any(p[0] == table and any(r[MOD_KEYS[table][0]].strip(SPACE) == own for _, r in p[3])
                                                      for p in tables):
                fail(f"'{text}': no {bare} {own} in this mod")
            cells, anims = final(table, own)
            if places is not None:   # a base is a use: its values reach the thing made from it
                places[("based", table, own)] = True
        else:
            fail(f"'{text if text is not None else json_what(e['base'])}': game:<number> (game:25), the name of a thing of "
                 "this mod or <mod>:<name> of a mod in depends")
        for c, v in cells.items():
            if c not in e["cells"]:
                e["row"][c], e["cells"][c] = v, label
        for a, values in sorted(anims.items()):
            r, rc = e["anim_row"](a)
            for c, v in values.items():
                if c not in rc:
                    r[c], rc[c] = v, label
    for e in bases:
        final(e["table"], e["ident"])


def record_cells(st, table, n):
    """The cells of a thing applied (the game's, or an earlier mod's) - every field of its record, every animation that is
    not all zeros: ({column: text}, {animation: {column: text}})."""
    kinds = KINDS[table]
    if table == "objects":
        obj = [o for o in st.objects if o[0] == n][-1]
        # a coloured type's picture is spelled apart (vid\\.\\.\\x.vid): its copy names the file plainly, which the 621 rule
        # takes - the copy gets a spelling of its own when it has a colour
        cells = {c: cell_text(kinds[c], obj[1] if c == "name" else picture_plain(bytes(obj[3])) if c == "imageFile" else
                              bytes(obj[2][OBJ_OFFSETS[c]:OBJ_OFFSETS[c] + (int(kinds[c][1:]) if kinds[c][0] == "b" else 4)]))
                 for c in RECORD_COLUMNS["objects"][1:]}
        # a field kept beside the record: only where a mod gave it (the game's types have none)
        cells.update((c, cell_text(kinds[c], st.own[(n, c)])) for c in COLUMNS["objects"][1:] if (n, c) in st.own)
        anims = {}
        for a in range(17):
            values = [bytes(obj[2][0x74 + (f * 17 + a) * 4:0x78 + (f * 17 + a) * 4]) for f in range(7)]
            if any(v != bytes(4) for v in values):
                anims[a] = {c: cell_text(k, v) for (c, k), v in zip(OBJ_ANIM, values)}
        return cells, anims
    if table == "weapons":
        return {c: cell_text(k, bytes(st.weapons[n][WEAPON_OFFSETS[c]:WEAPON_OFFSETS[c] + 4])) for c, k in WEAPON}, {}
    p, files = st.sounds[n]
    return dict([("param", str(p))] + [(f"file{i + 1}", f.decode(ENCODING)) for i, f in enumerate(files)]), {}


def mod_parts(folder, slips=None):
    """The rows a mod folder's files give the tables, in the order they are applied: [(table, file, columns, [(line,
    row)], where)] - a table's .tsv first (`where` None), then what RESTool's files give it (`where`: for each row the
    line and field of each cell given). DataError naming the file."""
    present = {n.lower(): n for n in os.listdir(folder)}
    files = {}
    for table in MOD_TABLES:
        fname = table + ".tsv"
        if fname not in present:
            continue
        path = os.path.join(folder, present[fname])
        try:
            files[table] = load_tsv(path)
        except DataError as e:
            raise DataError(str(e).replace(path, fname)) from None
        columns, rows = files[table]
        names = COLUMN_ALIASES[table]
        if any(c in names for c in columns):
            columns = [names.get(c, c) for c in columns]
            rows = [(n, {names.get(c, c): v for c, v in row.items()}) for n, row in rows]
            files[table] = (columns, rows)
        for i, c in enumerate(columns):
            if c in columns[:i]:
                raise DataError(f"{fname}: the column {c} twice")
        for c in [c for c in columns if c not in MOD_KEYS[table] and c not in KINDS[table]]:
            like = like_name(c, MOD_KEYS[table] + list(KINDS[table]))
            text = f"{fname}: no column {c} in {table}" + (f" - {like}?" if like else "")
            if "unknown-column" not in WARNINGS:
                raise DataError(text)
            if slips is not None:   # a warning: the column left out
                slips.append(f"{text} - left out")
            columns = [x for x in columns if x != c]
            rows = [(n, {k: v for k, v in row.items() if k != c}) for n, row in rows]
            files[table] = (columns, rows)
        for k in MOD_KEYS[table]:
            if k not in columns:
                raise DataError(f"{fname}: the key column {k} is missing")
    # RESTool's files, instead of the tables or beside them: [(table, file, columns, rows, where)], a table's .tsv first,
    # then what those files give it (`where`: each RESTool row's cells, by line and field)
    parts = [(t, t + ".tsv") + files[t] + (None,) for t in MOD_TABLES if t in files]
    return sorted(parts + rt_tables(rt_files_of(folder)), key=lambda p: MOD_TABLES.index(p[0]))


def in_step_lines(st, name, own_objects):
    """The report's lines of the types this mod gives syncWithParent (as mods_merge.h in_step_lines): a part of a type
    that links it starts in step with that type; a type no type links is nobody's part, and the value does nothing.
    In the order of the types' numbers; a parent of this mod named by its name, another by st.shown."""
    out = []
    mine = {v: k for k, v in own_objects.items()}
    nvids = sorted({k for k, c in st.own if c == "syncWithParent" and st.owners.get(f"objects|{k}|syncWithParent", ("",))[0] == name})
    for n in nvids:
        if not struct.unpack("<i", st.own[(n, "syncWithParent")])[0]:
            continue
        shown = f"{name}:{mine[n]}" if n in mine else f"{name}:{st.shown('objects', n)}"
        parents = sorted({o[0] for o in st.objects if struct.unpack_from("<i", o[2], OBJ_OFFSETS["linkNvid"])[0] == n})
        if parents:
            names = ", ".join(f"{name}:{mine[p]}" if p in mine else st.shown("objects", p) for p in parents)
            out.append(f"{shown}: syncWithParent: starts on the frame of the type it is linked on ({names}); the two stay in step when "
                       "their pictures change frame at the same pace (LocoFix.log says it for each pair)")
        else:
            out.append(f"{shown}: syncWithParent: no type links it (linkNvid) - it is nobody's part, so the value does nothing")
    return out


def price_lines(st, name, own_objects):
    """The report's lines of the types this mod gives a price of their own (as mods_merge.h price_lines), in the order of
    their numbers: what a factory takes, apart from the build time; below 0 the build time in seconds stays the price."""
    out = []
    mine = {v: k for k, v in own_objects.items()}
    for n in sorted({k for k, c in st.own if c == "price" and st.owners.get(f"objects|{k}|price", ("",))[0] == name}):
        value = struct.unpack("<i", st.own[(n, "price")])[0]
        shown = f"{name}:{mine[n]}" if n in mine else f"{name}:{st.shown('objects', n)}"
        out.append(f"{shown}: price: " + (f"{value} is below 0 - it costs its build time in seconds" if value < 0 else
                                          f"it costs {value} in a factory, however long it takes to build"))
    return out


def car_role_lines(st, name, own_objects):
    """The report's lines of the types this mod gives carRole (as mods_merge.h car_role_lines), by their numbers."""
    out = []
    mine = {v: k for k, v in own_objects.items()}
    classes = {o[0]: struct.unpack_from("<i", o[2], OBJ_OFFSETS["spriteClass"])[0] for o in st.objects}
    for n in sorted(k for k, c in st.own if c == "carRole" and st.owners.get(f"objects|{k}|carRole", ("",))[0] == name):
        role = struct.unpack("<I", st.own[(n, "carRole")])[0]
        if role:
            out.append(f"{name}:{mine[n] if n in mine else st.shown('objects', n)}: carRole: " +
                       ("not a car on the rails (spriteClass B_Engine), so the value does nothing" if classes[n] != 21 else
                        "works as the ammunition car (VID 45)" if role == 1 else "works as the repair car (VID 85)"))
    return out


def vid_frame_speed(data):
    """A picture's time a frame (its HEAD's frameSpeed, ms) from the file's first bytes: 0 when its HEAD is not in them
    or cannot be read (as mods_merge.h vid_frame_speed)."""
    if len(data) < 12 or data[:4] != b"RES " or data[8:12] != b"VID ":
        return 0
    o = 12
    while o + 12 <= len(data):
        size, flags = struct.unpack_from("<II", data, o + 4)
        if data[o:o + 4] == b"HEAD":
            r = o + (20 if flags & 0x80000000 else 12)
            if r + 8 > len(data) or struct.unpack_from("<I", data, r)[0] < 4:
                return 0
            return struct.unpack_from("<H", data, r + 6)[0]
        o += 8 + size + (size & 1)
    return 0


def fire_lines(st, name, own_objects, picture_of):
    """The report's lines of how often the guns of this mod's new car fire (as mods_merge.h fire_lines): a shot every
    max(reloadTime rounded up to the gun's picture's step, FIGHT's frames x that step), rounded up to the car's step - said
    when that is more than a tenth slower than reloadTime.
    `picture_of(n)`: the file of a type's picture to read, "" none."""
    types = {o[0]: o for o in st.objects}
    mine = {v: k for k, v in own_objects.items()}
    classes = {n: struct.unpack_from("<i", o[2], OBJ_OFFSETS["spriteClass"])[0] for n, o in types.items()}

    def weapon_of(n):
        if n not in types:
            return -1
        w = struct.unpack_from("<i", types[n][2], OBJ_OFFSETS["weaponIndex"])[0]
        return w if 0 < w < len(st.weapons) else -1

    speeds = st.frame_speeds   # a picture read once a merge, its head only

    def speed(n):
        p = picture_of(n)
        if not p:
            return 0
        if p not in speeds:
            try:
                with open(p, "rb") as fh:
                    speeds[p] = vid_frame_speed(fh.read(VID_HEAD_READ))
            except OSError:
                speeds[p] = 0
        return speeds[p]
    lines = {}
    for ident, n in own_objects.items():
        if classes.get(n) != 21:
            continue
        link = struct.unpack_from("<i", types[n][2], OBJ_OFFSETS["linkNvid"])[0]
        guns = [link] if link > 0 and weapon_of(link) > 0 else [n] if weapon_of(n) > 0 else []
        guns += [g for g in gun_chain(st, classes, n)[0] if weapon_of(g) > 0]
        parts = []
        for g in guns:
            reload = max(0, struct.unpack_from("<i", st.weapons[weapon_of(g)], 0x20)[0])
            if reload <= 0:   # no gun's
                continue
            step, own_step = speed(n), speed(g)
            if step <= 0 or own_step <= 0:
                continue
            frames = max(0, struct.unpack_from("<i", types[g][2], 0x74 + 8 * 4)[0])
            ready = max(-(-reload // own_step) * own_step, frames * own_step)
            every = max(1, -(-ready // step)) * step
            if every * 10 <= reload * 11:   # as the tables say, or near it: no line
                continue
            parts.append(("it" if g == n else f"its gun {mine[g] if g in mine else st.shown('objects', g)}") +
                         f" fires about every {every} ms - ready after {ready} ms (reloadTime {reload}, FIGHT {frames} frames, "
                         f"its picture's step {own_step} ms), then on the car's next picture step (every {step} ms)")
        if parts:
            lines[n] = f"{name}:{ident}: " + "; ".join(parts)
    return [lines[n] for n in sorted(lines)]


def counts_lines(st, name, own_objects):
    """The report's lines of this mod's new types that the missions' lists do not take as any of the game's (as
    mods_merge.h counts_lines): a thing that can be hit - a unit, a car, a plane, a balloon, a building, a factory - with no
    countsAs and no role, and not a part of another type (linked on it, a gun of nextGun, thrown by an animation)."""
    parts = set()
    for o in st.objects:
        parts.add(struct.unpack_from("<i", o[2], OBJ_OFFSETS["linkNvid"])[0])
        parts.update(struct.unpack_from("<17i", o[2], 0x74 + 5 * 17 * 4))
    parts.update(struct.unpack("<i", v)[0] for (n, c), v in st.own.items() if c == "nextGun" and len(v) == 4)
    lines = {}
    for ident, n in own_objects.items():
        o = [x for x in st.objects if x[0] == n][-1]
        if n in parts:
            continue
        cls = struct.unpack_from("<i", o[2], OBJ_OFFSETS["spriteClass"])[0]
        hp = struct.unpack_from("<i", o[2], OBJ_OFFSETS["maxHp"])[0]
        counts = struct.unpack("<i", st.own[(n, "countsAs")])[0] if len(st.own.get((n, "countsAs"), b"")) == 4 else 0
        role = struct.unpack("<I", st.own[(n, "carRole")])[0] if len(st.own.get((n, "carRole"), b"")) == 4 else 0
        # a role the scripts take (mods_merge.h car_role_of: 1 or 2 - the only ones a mod may give - on a car only)
        if hp <= 0 or cls not in (2, 3, 4, 21, 24, 26) or counts or (role in (1, 2) and cls == 21):
            continue
        lines[n] = f"{name}:{ident}: " + ("counts as a unit of either side in the missions' lists, with no points and no hit points by difficulty - write countsAs (the game's type it stands for: 5 a locomotive, 20 a gun car ...) or make it from one (base)" if cls == 21 else "counts as nothing in the missions' lists (who has won or lost, the points, the hit points by difficulty) - write countsAs (the game's type it stands for) or make it from one (base)")
    return [lines[n] for n in sorted(lines)]


COLOURED_CLASSES = (2, 4, 5, 21, 26)   # UNIT AVIA CANNON ENGINE BALLOON: the classes the game gives the armies' colours
APART_MOST = 32 << 20                  # the pictures loaded apart for the mods' colours, all mods together (591, 636)
COLOURS_MOST = 256                     # the colours of one picture, all mods together: what picture_apart spells (640)


def picture_plain(image):
    r"""A picture's file name without the parts . that load it apart, each ending in \ or / (vid\.\./015wheel.vid ->
    vid\015wheel.vid; 640's spelling and 636's .\ .\ ... alike - a mod's cell has no . part, 621)."""
    out, i = bytearray(), 0
    while i < len(image):
        part = i == 0 or image[i - 1:i] in (b"\\", b"/")
        if part and image[i:i + 1] == b"." and image[i + 1:i + 2] in (b"\\", b"/"):
            i += 2
            continue
        out += image[i:i + 1]
        i += 1
    return bytes(out)


def picture_apart(image, copy):
    r"""The spelling that loads a picture apart as its copy `copy` (0 .. COLOURS_MOST - 1): eight parts . before its file's
    name, part i ending in / when bit i of `copy` is set, else in \ (640; as mods_merge.h picture_apart: the engine keeps
    a picture by its name's bytes, so each is a copy of its own, 16 letters longer than the plain name)."""
    at = max(image.rfind(b"\\"), image.rfind(b"/")) + 1
    return image[:at] + b"".join(b"./" if copy >> i & 1 else b".\\" for i in range(8)) + image[at:]


def colour_lines(st, name, folder, own_objects):
    r"""The report's lines of the types this mod gives a colour (591; as mods_merge.h colour_lines), by their numbers,
    and the merged file's part of it. Left out - a warning, what the modder wrote and the game will not do, and the
    colour taken off the type - on a type the mod does not add, on a unit (a class the game colours by army, or linked
    on one) unless colours.tsv says own for it, and past APART_MOST. A coloured type's picture is loaded apart, its own
    colour on no other type: its name spelled with .\ (picture_apart), one copy for each picture and colour; a picture
    of the game's types counts its size, APART_MOST for all mods together."""
    out = []
    mine = {v: k for k, v in own_objects.items()}
    given = sorted(k for k, c in st.own if c == "colour" and st.own[(k, c)] and st.owners.get(f"objects|{k}|colour", ("",))[0] == name)
    if not given:
        return out
    classes = {o[0]: struct.unpack_from("<i", o[2], OBJ_OFFSETS["spriteClass"])[0] for o in st.objects}
    records = {o[0]: o for o in st.objects}
    parts = set()   # linked on a unit: a car's gun, as mods.cpp plan_colours
    for o in st.objects:
        if classes[o[0]] in COLOURED_CLASSES and struct.unpack_from("<i", o[2], OBJ_OFFSETS["linkNvid"])[0] > 0:
            parts.add(struct.unpack_from("<i", o[2], OBJ_OFFSETS["linkNvid"])[0])
        if classes[o[0]] == 21:
            parts.update(gun_chain(st, classes, o[0])[0])
    own_rows = {}   # colours.tsv: a type's choice, the later row taken (as mods.cpp)
    path = os.path.join(folder, "colours.tsv")
    read = read_tsv_rows(path) if os.path.isfile(path) else None
    if read and "nvid" in read[0]:
        key = read[0].index("nvid")
        value = read[0].index("colours") if "colours" in read[0] else None
        for _, cells in read[1]:
            own_rows[cells[key].strip(SPACE)] = cells[value].strip(SPACE) if value is not None and value < len(cells) else ""
    for n in given:
        called = mine[n] if n in mine else st.shown("objects", n)
        value = st.own[(n, "colour")]
        line = f"{name}:{called}: colour {colour_text(value)}"
        left = f"warning: {name}: {called}: colour {colour_text(value)} - left out"
        if n not in mine:
            out.append(f"{left}: only a type a mod adds takes a colour - make one from it (\"base\": \"game:{n}\")")
            del st.own[(n, "colour")]
            continue
        if (classes[n] in COLOURED_CLASSES or n in parts) and own_rows.get(mine[n], "").lower() != "own":
            out.append(f"{left}: a unit wears the armies' colours; write own for it in colours.tsv to give it one colour in "
                       "every army")
            del st.own[(n, "colour")]
            continue
        record = records[n]
        plain = picture_plain(bytes(record[3]))
        if not plain:
            out.append(line)
            continue
        shown_image = plain.decode(ENCODING)
        own_picture = st.own_pictures.get(plain.lower())
        # a game VID's number in colours.tsv (mods.cpp plan_colours: 1-1299), read as the game reads it (642)
        source = parse_int_as_game(own_rows[mine[n]]) if mine[n] in own_rows else None
        if own_picture and own_picture[1] == name and source is not None and 0 < source < 1300:
            out.append(f"warning: {name}: {called}: colour {colour_text(value)} - colours.tsv gives it the army colours of the "
                       f"game's {source}: in play it wears them, not this colour (the editor shows this one); write own for it, "
                       "or no row")
        shared = sorted(g for g in st.game_objects if g != n and picture_plain(bytes(records[g][3])).lower() == plain.lower())
        listed = ", ".join(str(g) for g in shared[:6]) + (f" and {len(shared) - 6} more" if len(shared) > 6 else "")
        copy = (plain.lower(), bytes(value))
        if copy in st.apart_copies:   # the same picture in the same colour: one copy
            record[3] = st.apart_copies[copy][1]
            out.append(f"{line} - its picture {shown_image} is the game's {listed} too: the copy loaded apart for "
                       f"{st.apart_copies[copy][0]}" if shared else line)
            continue
        copies = sum(1 for p, _ in st.apart_copies if p == plain.lower())   # its colours so far, all mods
        if copies >= COLOURS_MOST:
            out.append(f"{left}: its picture {shown_image} is loaded apart in {COLOURS_MOST} colours already (all mods), the most "
                       "one picture takes - it keeps its picture's colours")
            del st.own[(n, "colour")]
            continue
        size = None   # by where the file is (636): a mod's own picture every copy after its first; else the game's, every copy
        if own_picture:
            if copies > 0 and os.path.isfile(own_picture[0]):
                size = os.path.getsize(own_picture[0])
        elif st.game_dir and os.path.isfile(os.path.join(st.game_dir, shown_image)):
            size = os.path.getsize(os.path.join(st.game_dir, shown_image))
        kb = f"{(size or 0) + 1023 >> 10} KB"
        whose = (" is the game's too, and " if shared else " is loaded apart once more for it, and " if own_picture
                 else " is a file of the game's, and ")
        if size is not None and st.apart + size > APART_MOST:
            out.append(f"{left}: its picture {shown_image} ({kb})" + whose +
                       f"the pictures loaded apart for the mods' colours would pass {APART_MOST >> 20} MB ({(st.apart + 1023) // 1024} "
                       "KB taken, all mods) - it keeps its picture's colours")
            del st.own[(n, "colour")]
            continue
        st.apart += size or 0
        spelled = picture_apart(plain, copies)
        st.apart_copies[copy] = (f"{name}:{called}", spelled)
        record[3] = spelled
        if shared:
            out.append(f"{line} - its picture {shown_image} is the game's {listed} too: loaded apart for it" +
                       (f" ({kb})" if size is not None else ""))
        elif size is None:
            out.append(line)
        elif own_picture:
            out.append(f"{line} - its picture {shown_image} loaded apart once more for it ({kb})")
        else:
            out.append(f"{line} - its picture {shown_image} is a file of the game's: loaded apart for it ({kb})")
    return out


def gun_chain(st, classes, car):
    """(the extra guns a car's type leads to by nextGun, in their order, eight at most; the type named a second time, where
    the list ends, or 0; a car named as a gun, where it ends as well, or 0) - as mods_merge.h gun_chain."""
    out, at = [], car
    while at in classes and len(out) < 8:
        at = struct.unpack("<i", st.own.get((at, "nextGun"), bytes(4)))[0]
        if at <= 0 or at not in classes:
            break
        if at == car or at in out:
            return out, at, 0
        if classes[at] == 21:
            return out, 0, at
        out.append(at)
    return out, 0, 0


def guns_past_eight(st, classes, car, chain):
    """The guns a car's list names past the eight gun_chain takes, in their order (left out) - as mods_merge.h
    guns_past_eight."""
    out = []
    if len(chain) < 8:
        return out
    at = chain[-1]
    while at in classes and len(out) < 256:
        at = struct.unpack("<i", st.own.get((at, "nextGun"), bytes(4)))[0]
        if at <= 0 or at not in classes or at == car or classes[at] == 21 or at in chain or at in out:
            break
        out.append(at)
    return out


GUN_PLACE = ("gunAhead", "gunRight", "gunUp", "gunFacing", "gunArc")   # a gun's place on its car, said in one line


def min_target_height_words(st, n):
    """What minTargetHeight does on the type n (as mods_merge.h min_target_height_words, the same words)."""
    h = struct.unpack("<f", st.own[(n, "minTargetHeight")])[0]
    if not (h > 0) or math.isinf(h):
        return "0 or less, or not a number, so the value does nothing"
    fixed = next(o[2] for o in st.objects if o[0] == n)
    w = struct.unpack_from("<I", fixed, 0x34)[0]
    if w == 0 or w >= len(st.weapons) or struct.unpack_from("<I", st.weapons[w], 0)[0] == 0:
        return "it does not fire itself (its weapon aims at nothing), so the value does nothing - give it to the type that fires"
    tenths = math.floor(min(h, 1000.0) * 10 + 0.5)   # to a tenth, as mods_merge.h counts it
    px = f"{tenths // 10}.{tenths % 10}" if tenths % 10 else f"{tenths // 10}"
    return (f"it takes a target that is no flier only {px} px or more above the ground under it, and never a train's car "
            "or what rides on one" + (" (above 1000 is taken as 1000)" if h > 1000 else ""))


def car_gun_lines(st, name, own_objects):
    """The report's lines of the types this mod gives nextGun, a gun's place, shotsPerShell, freeShots, ramHoldFire, spreadFire,
    nightLight (and which value: one that is neither 1 nor 2 is said to be drawn as without it), damagedPicture,
    minTargetHeight or bars (as mods_merge.h car_gun_lines), by their numbers."""
    out = []
    mine = {v: k for k, v in own_objects.items()}
    classes = {o[0]: struct.unpack_from("<i", o[2], OBJ_OFFSETS["spriteClass"])[0] for o in st.objects}

    def theirs(n, column):
        return st.owners.get(f"objects|{n}|{column}", ("",))[0] == name and any(st.own.get((n, column), b""))

    def called(n):
        return f"{name}:{mine[n]}" if n in mine else st.shown("objects", n)
    given = sorted({k for k, c in st.own if c in ("nextGun", "ramHoldFire", "spreadFire", "shotsPerShell", "freeShots", "nightLight",
                                                  "damagedPicture", "minTargetHeight", "bars") + GUN_PLACE})
    if not given:
        return out
    led_to = {g for n, c in classes.items() if c == 21 for g in gun_chain(st, classes, n)[0]}
    for n in given:
        shown = f"{name}:{mine[n] if n in mine else st.shown('objects', n)}"
        car = classes[n] == 21
        if theirs(n, "nextGun"):
            if car:
                guns, again, whole = gun_chain(st, classes, n)
                cut = guns_past_eight(st, classes, n, guns)
                out.append(f"{shown}: nextGun: more guns on the car: {', '.join(called(g) for g in guns) or 'none'}" +
                           (f"; {called(again)} is named again, so the list ends there" if again else "") +
                           (f"; {called(whole)} is a car itself (spriteClass B_Engine), so the list ends there" if whole else "") +
                           (f"; the list ends at eight - {', '.join(called(g) for g in cut)} {'are' if len(cut) > 1 else 'is'} left out"
                            if cut else ""))
            elif n not in led_to:
                out.append(f"{shown}: nextGun: no car's list of guns leads to it, so the value does nothing")
        place = [c for c in GUN_PLACE if theirs(n, c)]
        if place:
            out.append(f"{shown}: {', '.join(place)}: " + ("its place on the car whose list of guns names it" if n in led_to else
                                                            "no car's list of guns leads to it, so the value does nothing"))
        if theirs(n, "shotsPerShell"):
            belt = struct.unpack("<i", st.own[(n, "shotsPerShell")])[0]
            out.append(f"{shown}: shotsPerShell: " + (f"{min(max(belt, 1), 64)} of its shots take one shell of its car's store"
                                                      if n in led_to else "no car's list of guns leads to it, so the value does nothing"))
        if theirs(n, "freeShots"):
            out.append(f"{shown}: freeShots: " + ("it takes no shells from its car's store" if n in led_to else
                                                  "no car's list of guns leads to it, so the value does nothing"))
        if theirs(n, "ramHoldFire"):
            out.append(f"{shown}: ramHoldFire: " + ("the guns of its train leave the train it is to ram alone" if car else
                                                    "not a car on the rails (spriteClass B_Engine), so the value does nothing"))
        if theirs(n, "spreadFire"):
            out.append(f"{shown}: spreadFire: on a train it leaves the targets of the train's other guns alone while it has another")
        if theirs(n, "minTargetHeight"):
            out.append(f"{shown}: minTargetHeight: {min_target_height_words(st, n)}")
        if theirs(n, "nightLight"):
            night = struct.unpack_from("<i", st.own[(n, "nightLight")], 0)[0]
            if night == 1:
                out.append(f"{shown}: nightLight: 1: it belongs to the dark (a light gives back what the night took, a picture is seen "
                           "while the street lamps are lit)")
            elif night == 2:
                out.append(f"{shown}: nightLight: 2: an ordinary light by day that gives back what the night took (a picture: always seen)")
            else:
                out.append(f"{shown}: nightLight: {night} is neither 1 (by night only) nor 2 (an ordinary light by day, "
                           "more by night), so it is drawn as without the field")
        if theirs(n, "damagedPicture"):
            out.append(f"{shown}: damagedPicture: drawn as "
                       f"{called(struct.unpack('<i', st.own[(n, 'damagedPicture')])[0])} while it has half its life or less")
        if theirs(n, "bars"):
            bars = struct.unpack("<I", st.own[(n, "bars")])[0]
            out.append(f"{shown}: bars: " + ("always - with the key I and under the cursor" if bars == 1 else
                                             "cursor - only under the cursor, not with the key I" if bars == 2 else "never - no bars"))
    return out


def apply_mod(st, folder, name, requires, new_objects, rel_folder=None):
    """One mod applied to the ModState `st` (in place), as mods_merge.h's apply_mod. Returns (new
    objects, new weapons, new sounds, values); raises DataError or ModConflict."""
    manifest, _ = manifest_of(folder)
    # the mod's JSON files after its tables and RESTool's files (json_parts), each table's rows in that order
    slips = []   # the mistakes that are only warnings (WARNINGS), for the report's lines
    tparts, places = mod_parts(folder, slips), {}
    jparts, st.palette, st.names = json_parts(folder, name, requires, st, manifest["order"], tables=tparts, places=places,
                                              slips=slips)
    json_doubles(folder, places)
    parts = sorted(tparts + jparts, key=lambda p: MOD_TABLES.index(p[0]))
    # the mod's own new objects, weapons and sounds: the names in their key column, numbered first, so any row can
    # name any of them
    own = {"objects": {}, "weapons": {}, "sounds": {}}
    defined = {"objects": {}, "weapons": {}, "sounds": {}}   # the new names in the order added: their first row
    from_json = set()   # (table, name) defined in a JSON file
    for table, key in (("objects", "nvid"), ("weapons", "index"), ("sounds", "index")):
        for n, row, fname, cells in [(n, row, p[1], p[4][i] if p[4] is not None else None)
                                     for p in parts if p[0] == table for i, (n, row) in enumerate(p[3])]:
            t = row[key].strip(SPACE)
            if mod_int(t) is not None or ":" in t:
                continue
            if not good_id(t):
                label = key if cells is None else {"objects": "NVid", "weapons": "weapon", "sounds": "sound"}[table]
                raise DataError(f"{fname}:{n}: {label} {t!r} is not a number nor a name")
            json_row = n is None
            place = f"{fname}:{n}" if not json_row else fname + (f" ({cells[key][1]})" if cells[key][1] else "")
            if t in own[table]:
                if json_row and (table, t) not in from_json:   # a name defined once: in a table or in a JSON file
                    raise DataError(f"{place}: {t} is defined in {defined[table][t]} too - a name is defined once, in a table "
                                    "or in a JSON file")
                continue
            defined[table][t] = place
            if json_row:
                from_json.add((table, t))
            if table == "objects":
                own[table][t] = st.number_of(f"{name}:{t}")
                st.objects.append([own[table][t], b"", bytearray(0x26c), b""])
                new_objects.append((t, own[table][t]))
            else:
                records = st.weapons if table == "weapons" else st.sounds
                own[table][t] = len(records)
                records.append(bytearray(0x44) if table == "weapons" else [0, [b""] * SOUND_FILES])
    # the report's lines after the mod's: what its manifest and folders keep for later, nDir below 1, the sizes taken
    # from pictures, then the warnings
    st.notes = [f"warning: {name}: {slip}" for slip in slips] + [f"{name}:{note}" for note in manifest["notes"]]
    asked = manifest.get("openlocoland") or ""
    if manifest.get("everymap") == "1" and (not asked or release_newer(asked_release(EVERY_MAP_SINCE), asked_release(asked))):
        st.notes.append(f"warning: {name}: mod.json: everyMap: OpenLocoland reads it since {EVERY_MAP_SINCE} - v0.2.15-beta.4 and "
                        f"older do not load the mod (\"everyMap: no such key in a mod.json\"), with \"openlocoland\" or without "
                        f"it, as they read every key before the version asked for; write \"openlocoland\": \"{EVERY_MAP_SINCE}\" "
                        f"so that the mod says which version it needs")
    values = 0
    # what the game takes in silence but nothing uses (as mods_merge.h): numbers that point at nothing, the mod's
    # weapons and sounds no row names, the side files' names
    warnings, used = [], {"objects": set(), "weapons": set(), "sounds": set()}
    # the mod's new types: which of sizeX, sizeY, sizeZ the mod gives (bits 1, 2, 4) and the picture each names
    # ((path or "", as the report names it, in the mod's folder)), for the sizes it leaves out (an empty cell, or a
    # number below 0 such as -1), measured from that picture below
    sizes_given, pictures = {}, {}
    for table, fname, columns, rows, where in parts:
        kinds, keys = KINDS[table], MOD_KEYS[table]
        for ri, (n, row) in enumerate(rows):
            given = where[ri] if where is not None else {}   # a RESTool or JSON row's cells: (line or None, field)
            at = f"{fname}:{n}" if n is not None else fname
            anim = 0
            try:
                if table in ("objects", "animations", "weapons", "sounds"):
                    key = resolve(st, "objects" if table == "animations" else table, row[keys[0]], name, requires,
                                  own["objects" if table == "animations" else table])
                    if table == "animations":
                        anim = mod_anim(row["anim"])
                        if anim is None:
                            raise ValueError(ANIMATION_ERROR)
                else:
                    key = mod_int(row["index"])
                    if key is None or not 0 <= key < len(st.constants) // 4:
                        raise ValueError(f"no constant {row['index'].strip(SPACE)} (0-{len(st.constants) // 4 - 1})")
            except ValueError as e:
                raise DataError(f"{at}: {e}") from None
            ref = "objects" if table == "animations" else table
            numeric = mod_int(row[keys[0]]) is not None
            if table in ("objects", "animations"):
                found = [o for o in st.objects if o[0] == key]
                if not found or (numeric and key not in st.game_objects):
                    raise DataError(f"{at}: no object {key} in the game (a mod's object is named, not numbered)")
                obj = found[-1]
            elif table in ("weapons", "sounds"):
                records = st.weapons if table == "weapons" else st.sounds
                if not 0 <= key < len(records) or (numeric and key >= (st.game_weapons if table == "weapons" else st.game_sounds)):
                    raise DataError(f"{at}: no {table[:-1]} {key} in the game (a mod's is named, not numbered)")
            shown = str(key)
            if table != "constants":
                shown = {v: f"{name}:{k}" for k, v in own[ref].items()}.get(key, st.shown(ref, key))
            key_text = f"{key}" + (f"|{ANIMATIONS[anim]}" if table == "animations" else "")
            mine = table == "objects" and key in own["objects"].values()   # one of this mod's new types
            mine_row = table != "constants" and key in own[ref].values()   # one of this mod's new things
            for c in columns:
                if c in keys or (row[c] == "" and c not in given):
                    continue
                cat, label = ((f"{fname}:{given[c][0]}" if given[c][0] is not None else fname), given[c][1]) if c in given else (at, c)
                text = row[c]
                try:
                    if (table, c) in REFERENCES:
                        names_table = REFERENCES[(table, c)]
                        n_ref = resolve(st, names_table, text, name, requires, own[names_table])
                        if not reference_number_ok(c, n_ref):   # the engine and the drawing read it as an index (619)
                            raise ValueError(reference_number_why(names_table, n_ref))
                        used[names_table].add(n_ref)
                        # a number is taken as it is (the game's); one the game does not have points at nothing
                        who = (shown if mine_row else f"{name}:{shown}") + (f" {ANIMATIONS[anim]}" if table == "animations" else "")
                        if mod_int(text) is not None and label.split(".")[-1] != "base":   # a base's numbers: what it names
                            if names_table == "objects" and n_ref > 0 and n_ref not in st.game_objects:
                                warnings.append(f"{who}: {cat}: {label} {n_ref}: no object {n_ref} in the game - " +
                                                ("nothing is linked" if c in ("linkNvid", "nextGun") else
                                                 "it has no damaged look" if c == "damagedPicture" else "nothing is thrown") +
                                                " (a mod's type is named, not numbered)")
                            elif names_table == "weapons" and not 0 <= n_ref < st.game_weapons:
                                warnings.append(f"{who}: {cat}: {label} {n_ref}: no weapon {n_ref} in the game "
                                                f"(0-{st.game_weapons - 1}; a mod's weapon is named)")
                            elif names_table == "sounds" and not 0 <= n_ref < st.game_sounds:
                                warnings.append(f"{who}: {cat}: {label} {n_ref}: no sound {n_ref} in the game "
                                                f"(0-{st.game_sounds - 1}; a mod's sound is named) - nothing is heard")
                        text = str(n_ref)
                    # a size of one of the mod's new types: below 0 (-1) is not a size but "measure it", as an empty cell
                    if mine and c in ("sizeX", "sizeY", "sizeZ"):
                        try:
                            v = struct.unpack("<f", mod_cell("f", text))[0]
                        except ValueError:
                            v = 0
                        if v < 0:
                            continue
                        sizes_given[key] = sizes_given.get(key, 0) | 1 << ("sizeX", "sizeY", "sizeZ").index(c)
                    if kinds[c] == "t" and c != "name" and text:
                        bad = file_path_problem(text)
                        if bad:   # never outside the mod's folder (621)
                            raise ValueError(bad)
                        rel = text.replace("/", "\\")
                        picture = mine and c == "imageFile"
                        if os.path.isfile(os.path.join(folder, rel)):
                            if picture:
                                pictures[key] = (os.path.join(folder, rel), rel, True)
                            if table == "sounds":
                                with open(os.path.join(folder, rel), "rb") as fh:
                                    head = fh.read(WAV_HEAD_READ)
                                why_wav = wav_problem(head, len(head) == WAV_HEAD_READ)
                                if why_wav == WAV_NOT_WAV:   # never heard: a warning (mods_merge.h the same)
                                    warnings.append(f"warning: {name}: {cat}: {label} {text}: {why_wav}")
                                elif why_wav:
                                    warnings.append(f"{shown if mine_row else f'{name}:{shown}'}: {cat}: {label} {text}: {why_wav}")
                            text = (rel_folder or "mods\\" + os.path.basename(folder)) + "\\" + rel
                            if picture:
                                st.own_pictures[text.encode(ENCODING, "replace").lower()] = (os.path.join(folder, rel), name)
                        else:
                            if picture:
                                pictures[key] = (os.path.join(st.game_dir, rel) if st.game_dir else "", rel, False)
                            text = rel   # the game's file (or none) spelled with \ as the game's types and a JSON file's cell (636)
                    if kinds[c] == "m":   # damageVs: its targets named as a cell that names an object is
                        raw = damage_vs_bytes(text, lambda t: resolve(st, "objects", t, name, requires, own["objects"]))
                        used["objects"].update(k for k, _ in struct.iter_unpack("<ii", raw) if k >= 0)
                    else:
                        raw = mod_cell(kinds[c], text)
                except ValueError as e:
                    raise DataError(f"{cat}: {label} '{row[c]}': {e}") from None
                # nDir below 1: the engine divided by it as the game started (BUGS.md F44) - a new type of the mod's own
                # takes 1, a type it does not add keeps its value; a line each in the report (as mods_merge.h)
                if table == "objects" and c == "nDir" and struct.unpack("<i", raw)[0] < 1:
                    n_dir = struct.unpack("<i", raw)[0]
                    if not mine:
                        kept = struct.unpack_from("<i", obj[2], OBJ_OFFSETS["nDir"])[0]
                        st.notes.append(f"{name}:{shown}: nDir {n_dir} in {cat} is below 1 - its nDir {kept} kept")
                        continue
                    raw = struct.pack("<i", 1)
                    st.notes.append(f"{shown}: nDir {n_dir}: one direction taken")
                if table == "objects" and c == "carRole" and struct.unpack("<I", raw)[0] > 2:   # ammo 1, repair 2: one of them
                    raise DataError(f"{cat}: {label} '{row[c]}': one role, ammo or repair (0: none)")
                if table == "objects" and c == "bars" and struct.unpack("<I", raw)[0] not in (0, 1, 2, 4):   # always, cursor, never: one
                    raise DataError(f"{cat}: {label} '{row[c]}': one of always, cursor or never (0: as the game decides)")
                okey = f"{table}|{key_text}|{c}"
                owner = st.owners.get(okey)
                what = shown + (f" {ANIMATIONS[anim]}" if table == "animations" else "")
                if owner and owner[0] != name and owner[0] not in requires:   # a mod may change what it requires
                    if owner[1] != raw:
                        raise ModConflict(owner[0], f"{table} {what} {c}")
                else:
                    if c in given and owner and owner[0] == name and owner[1] != raw:   # RESTool's file says it again
                        raise DataError(f"{cat}: {label} '{row[c]}': this mod gives {table} {what} {c} another value already")
                    st.owners[okey] = (name, raw)
                if table == "objects":
                    if c == "name":
                        obj[1] = raw
                    elif c == "imageFile":
                        obj[3] = raw
                    elif c in OWN_COLUMNS:
                        st.own[(key, c)] = raw
                    else:
                        o = OBJ_OFFSETS[c]
                        obj[2][o:o + len(raw)] = raw
                elif table == "animations":
                    o = 0x74 + (ANIM_FIELDS[c] * 17 + anim) * 4
                    obj[2][o:o + 4] = raw
                elif table == "weapons":
                    o = WEAPON_OFFSETS[c]
                    st.weapons[key][o:o + 4] = raw
                elif table == "sounds":
                    if c == "param":
                        st.sounds[key][0] = raw[0]
                    else:
                        files_ = list(st.sounds[key][1])
                        files_[int(c[4:]) - 1] = raw
                        st.sounds[key][1] = files_
                else:
                    st.constants[key * 4:key * 4 + 4] = raw
                if not (table == "objects" and c == "countsAs"):   # a base gives it to every copy: not one of the values
                    values += 1
    # a new type with no frames in any of its 17 animations stands in STAND 1, one frame a direction, as mods_merge.h
    # apply_mod gives it (the engine shows a type with none in frame 0 whichever way it is turned)
    st.standing = []
    for k, v in sorted(own["objects"].items()):   # in the names' order, as mods_merge.h's map
        obj = [o for o in st.objects if o[0] == v][-1]
        if struct.unpack_from("<i", obj[2], OBJ_OFFSETS["nDir"])[0] < 1:   # no nDir given: 0, which the engine divided by
            obj[2][OBJ_OFFSETS["nDir"]:OBJ_OFFSETS["nDir"] + 4] = struct.pack("<i", 1)
            st.notes.append(f"{name}:{k}: no nDir: one direction taken")
        if not any(obj[2][0x74:0x74 + 17 * 4]):
            obj[2][0x74:0x78] = struct.pack("<i", 1)
            st.standing.append(k)
    # a new type's sizes the mod leaves out, measured from its picture (picture_sizes), each of the three on its own -
    # as mods_merge.h apply_mod; a line each in the report
    for k, v in sorted(own["objects"].items()):
        given = sizes_given.get(v, 0)
        if given == 7:
            continue
        obj = [o for o in st.objects if o[0] == v][-1]
        step = next((n for n in struct.unpack_from("<17i", obj[2], 0x74) if n), 0)
        n_dir = struct.unpack_from("<i", obj[2], OBJ_OFFSETS["nDir"])[0]
        sizes, heights, why, measured = SIZES_DEFAULT, False, "", False
        p = pictures.get(v)
        if p is None:
            why = "it names no picture (imageFile)"
        else:
            try:
                data = open(p[0], "rb").read() if p[0] else None
            except OSError:
                data = None
            if data is None:
                why = "no such file"
            else:
                try:
                    *sizes, heights = picture_sizes(data, n_dir, step)
                    measured = True
                except ValueError as e:
                    why = str(e)
        names = ("sizeX", "sizeY", "sizeZ")
        listed = []
        for a in range(3):
            if not given & 1 << a:
                obj[2][0x10 + 4 * a:0x14 + 4 * a] = struct.pack("<f", float(sizes[a]))
                listed.append(f"{names[a]} {sizes[a]}")
        note = f"{name}:{k}: " + (", ".join(listed) if given else "sizes %d %d %d" % tuple(sizes))
        if measured:
            note += (" from its picture " if p[2] else " from the game's picture ") + p[1]
            if not heights and not given & 4:
                note += " (no heights of its pixels: sizeZ is how far it reaches above its middle)"
        else:
            note += " (a bush's) - " + (why if p is None else f"its picture {p[1]} cannot be measured: {why}")
        st.notes.append(note)
    # a new type with no picture, from itself or its base, that links another: the game makes no object of it, so its
    # part is never made either (a modder's tree, 2026-12-22: a part written in place with only flags) - as mods_merge.h
    for k, v in sorted(own["objects"].items()):
        link = struct.unpack_from("<i", [o for o in st.objects if o[0] == v][-1][2], OBJ_OFFSETS["linkNvid"])[0]
        if v in pictures or not link:
            continue
        linked = next((lk for lk, ln in sorted(own["objects"].items()) if ln == link), str(link))
        warnings.append(f"{name}:{k}: it has no picture (imageFile) - the game makes no object of it, so what it links "
                        f"({linked}) is never made either; give it a picture or a base that has one (\"base\": \"game:583\")")
    # a weapon or a sound the mod names and no row of it uses does nothing (as mods_merge.h); a type named like it is
    # likely the one meant
    for k, where in defined["weapons"].items():
        if own["weapons"][k] in used["weapons"] or ("based", "weapons", k) in places:
            continue
        line = (f"{name}:{k}: {where}: no type of this mod takes this weapon (a type takes a weapon by its weaponIndex) - "
                "its values do nothing")
        for i, t in enumerate(named_like(k, new_objects)):
            weapon = struct.unpack_from("<i", [o for o in st.objects if o[0] == own["objects"][t]][-1][2], 0x34)[0]
            w = next((wk for wk, wn in sorted(own["weapons"].items()) if wn == weapon), str(weapon))
            line += ("; named like it: " if i == 0 else ", ") + f"{t} (weaponIndex {w})"
        warnings.append(line)
    for k, where in defined["sounds"].items():
        if own["sounds"][k] in used["sounds"] or ("based", "sounds", k) in places:
            continue
        line = (f"{name}:{k}: {where}: no animation of this mod plays this sound (an animation takes a sound by its sfx) - "
                "it is never heard")
        for i, t in enumerate(named_like(k, new_objects)):
            line += ("; named like it: " if i == 0 else ", ") + t
        warnings.append(line)
    warnings += in_step_lines(st, name, own["objects"])
    warnings += price_lines(st, name, own["objects"])
    warnings += car_role_lines(st, name, own["objects"])
    warnings += counts_lines(st, name, own["objects"])

    def picture_of(n):   # this mod's own as it named it, else the game's (or an earlier mod's) under the game folder
        if n in pictures:
            return pictures[n][0]
        image = next((o[3] for o in st.objects if o[0] == n), b"")
        image = image.decode("cp1251") if isinstance(image, (bytes, bytearray)) else image
        return os.path.join(st.game_dir, image) if image and st.game_dir else ""
    warnings += fire_lines(st, name, own["objects"], picture_of)
    warnings += car_gun_lines(st, name, own["objects"])
    warnings += colour_lines(st, name, folder, own["objects"])
    warnings += side_file_warnings(folder, name, new_objects)
    # new things of the same names as those of a mod applied before: no conflict, both in the game as a:car and b:car,
    # but GetModVid("car") finds neither - a warning for each such mod (mods_merge.h apply_mod)
    kinds = {"objects": (0, " (an object type)"), "weapons": (1, " (a weapon)"), "sounds": (2, " (a sound)")}
    same = {}
    for table in own:
        for full in st.ids[table]:
            other, _, k = full.partition(":")
            if other != name and k in own[table]:
                same.setdefault(other, []).append((kinds[table][0], k, table))
    st.same_names = 0
    for other in sorted(same):
        things = sorted(same[other])
        objects = [k for i, k, _ in things if i == 0]
        first = things[0][1]
        line = (f"warning: {name}: " + ", ".join(k + kinds[t][1] for _, k, t in things) + f" - the mod {other} has the same name" +
                ("s" if len(things) > 1 else "") + f": both mods' things are in the game, each named by its mod ({other}:{first} "
                f"and {name}:{first})")
        if objects:
            line += (f"; a map's script's GetModVid(\"{objects[0]}\") without the mod's name finds neither (0) - write "
                     f"GetModVid(\"{other}:{objects[0]}\") or GetModVid(\"{name}:{objects[0]}\")")
        warnings.append(line)
        st.same_names += 1
    st.notes += warnings
    for table in own:
        for k, v in own[table].items():
            st.ids[table][f"{name}:{k}"] = v
    return len(own["objects"]), len(own["weapons"]), len(own["sounds"]), values


def release_of(version):
    """An OpenLocoland version read as the launcher's update check reads the game's own (update_version.h parse;
    mods_merge.h release_of): (numbers, pre-release word, its number) - "v0.2.15-beta.3-2-gabc" and the shown
    "v0.2.15-beta.3 (2-gabc)" are ([0, 2, 15], "beta", 3), a release has the word "". None for a build without a
    version ("dev", a commit), which takes every mod."""
    v = (version or "").strip(SPACE).split(" ")[0]
    digit = lambda c: "0" <= c <= "9"
    letter = lambda c: "a" <= c <= "z" or "A" <= c <= "Z"

    def number(i):   # (the number at i, the index after it) - None for none or more than 6 digits
        j = i
        while j < len(v) and digit(v[j]):
            if j - i >= 6:
                return None
            j += 1
        return (int(v[i:j]), j) if j > i else None
    i = 1 if v[:1] in ("v", "V") else 0
    numbers = []
    while True:
        got = number(i)
        if got is None:
            return None
        numbers.append(got[0])
        i = got[1]
        if i < len(v) and v[i] == ".":
            i += 1
            continue
        break
    if len(numbers) < 2 or (i < len(v) and v[i] != "-"):
        return None
    pre, pre_number = "", 0
    if i + 1 < len(v) and letter(v[i + 1]):
        j = i + 1
        word = ""
        while j < len(v) and letter(v[j]):
            word += v[j].lower()
            j += 1
        if word != "dirty":
            if j + 1 < len(v) and v[j] == "." and digit(v[j + 1]):
                j += 1
            if j < len(v) and digit(v[j]):
                got = number(j)
                if got is None:
                    return None
                pre_number, j = got
            if j < len(v) and v[j] != "-":
                return None
            pre = word
    return numbers, pre, pre_number


def commits_after(version):
    """The commits a build is after its tag (mods_merge.h commits_after): "v0.2.15-beta.4-128-gabc" and the shown
    "v0.2.15-beta.4 (128-gabc)" 128; a tag 0."""
    v = (version or "").strip(SPACE)
    for i, c in enumerate(v):
        if c not in "-(":
            continue
        j = i + 1
        while j < len(v) and "0" <= v[j] <= "9" and j - i <= 9:
            j += 1
        if j > i + 1 and v[j:j + 2] == "-g":
            return int(v[i + 1:j])
    return 0


def game_release(version):
    """The game's own version as a mod's "openlocoland" is compared with it (mods_merge.h game_release, changes.md
    560): release_of, but a build after a test version's tag counts as the next one (beta.4-128-g... as beta.5); after
    a release, as that release."""
    r = release_of(version)
    if r and r[1] and commits_after(version) > 0:
        return r[0], r[1], r[2] + 1
    return r


EVERY_MAP_SINCE = "0.2.15-beta.5"   # the first OpenLocoland that reads mod.json's "everyMap" (mods_merge.h)


def asked_release(asked):
    """The version a mod.json's "openlocoland" asks for: as release_of, or - for one that is not such a version ("1",
    "0.3x") - its numbers as version= is read (version_of), a release."""
    return release_of(asked) or (version_of(asked.strip(SPACE)), "", 0)


def release_newer(a, b):
    """`a` newer than `b` (both of release_of; update_version.h compare): the numbers, a missing one 0, then a release
    after its pre-releases, then the word, then its number."""
    n = max(len(a[0]), len(b[0]))
    pad = lambda r: r[0] + [0] * (n - len(r[0]))
    key = lambda r: (pad(r), r[1] == "", r[1], r[2])
    return key(a) > key(b)


def release_text(r):
    """"0.2.15-beta.3": a version as the report names it."""
    return ".".join(map(str, r[0])) + (f"-{r[1]}" + (f".{r[2]}" if r[2] else "") if r[1] else "")


def apply_mods(data, mods_dir, numbers=(), maps_dir=None, game_dir=None, game_version=None, things=None):
    """(objects.res bytes with the mods, report lines "<folder>: ..." in the folders' order (each followed by its lines
    of the sizes taken from its types' pictures, "<folder>:<type>: sizes ..."), [(folder, [(name, number)])] of the mods
    applied in the order applied, the number table [(mod:name, number)]) - the bytes are None when no mod was applied.
    `numbers`: the table of an earlier merge, whose numbers stay; `game_dir`: the game folder, whose pictures a mod's
    type may name (None: they are not looked at); `game_version`: OpenLocoland's, which a mod.json may ask for (None:
    not asked); `things`, a dict, gets {folder: (palette rows, names)} of the JSON files of each mod applied."""
    st = ModState(data, numbers)
    st.game_dir = game_dir
    lines, applied, pending, failed, notes_of = {}, [], [], set(), {}
    # a mod's optional mods (it comes after them when they are there), the mods it does not work with, the oldest
    # versions of its requires= it takes, each mod's version= (mods_merge.h apply_mods)
    optional, incompatible, minimum, version = {}, {}, {}, {}
    sources, notes = mod_sources(mods_dir, maps_dir)
    source = {s[0]: s for s in sources}
    split = lambda s: [r.strip(SPACE) for r in (s or "").split(",") if r.strip(SPACE)]
    for folder in source:
        ini, bad = manifest_of(source[folder][1])
        version[folder] = ini.get("version", "").strip(SPACE)
        enabled = ini.get("enabled")
        needs, have = ini.get("openlocoland", "").strip(SPACE), game_release(game_version)
        if not good_folder_name(folder):
            lines[folder] = "not loaded - the folder's name may have only letters a-z, digits, - and _"
            failed.add(folder)
        elif bad:
            lines[folder] = f"not loaded - {bad}"
            failed.add(folder)
        elif enabled is not None and enabled.strip(SPACE) == "0":
            lines[folder] = "off (enabled=0 in its mod.ini)" if ini["file"] == "mod.ini" else 'off ("enabled": false in its mod.json)'
            failed.add(folder)
        elif needs and have and release_newer(asked_release(needs), have):
            after = (f" (a test build after {release_text(release_of(game_version))})"
                     if commits_after(game_version) > 0 and have[1] else "")
            lines[folder] = f"not loaded - mod.json: it needs OpenLocoland {needs} or newer, this is {release_text(have)}{after}"
            failed.add(folder)
        else:
            requires = split(ini.get("requires"))
            pending.append((folder, requires))
            optional[folder], incompatible[folder] = split(ini.get("optional")), split(ini.get("incompatible"))
            minimum[folder] = dict(ini.get("minimum", {}))
    names = {f for f, _ in pending} | set(lines)
    wait_optional = True   # a pass with no mod ready lets the optional mods wait no longer (a circle of them loads all)
    while pending:
        progress = False
        for item in list(pending):
            folder, requires = item
            done = {a for a, _ in applied}
            missing = [r for r in requires if r not in names]
            down = [r for r in requires if r in failed]
            ready = all(r in done for r in requires) and (not wait_optional or all(
                q not in names or q in failed or q in done or q == folder for q in optional.get(folder, [])))
            old = refuses = ""
            if ready and not missing and not down:
                for q, at_least in minimum.get(folder, {}).items():
                    if not old and q in done and version_of(version.get(q, "")) < version_of(at_least):
                        old = (f"needs the mod {q} {at_least} or newer, and its copy is " +
                               (version[q] if version.get(q) else "of no version"))
                for q in incompatible.get(folder, []):
                    if not refuses and q in done:
                        refuses = f"it does not work with {q}, which is loaded (its incompatible list)"
                for a, _ in applied:
                    if not refuses and folder in incompatible.get(a, []):
                        refuses = f"{a}, which is loaded, does not work with it ({a}'s incompatible list)"
            if missing or down:
                lines[folder] = (f"not loaded - needs the mod {missing[0]}, which is not in the mods folder" if missing
                                 else f"not loaded - needs the mod {down[0]}, which is not loaded")
                failed.add(folder)
            elif ready and (old or refuses):
                lines[folder] = f"not loaded - {old or refuses}"
                failed.add(folder)
            elif ready:
                trial = copy.deepcopy(st)
                added = []
                try:
                    o, w, s, v = apply_mod(trial, source[folder][1], folder, requires, added, source[folder][2])
                    st = trial
                    applied.append((folder, added))
                    if things is not None:
                        things[folder] = (st.palette, st.names)
                    lines[folder] = f"on - {o} new objects, {w} new weapons, {s} new sounds, {v} values"
                    if st.standing:
                        lines[folder] += " - no animation rows, so STAND 1 (a frame a direction): " + ", ".join(st.standing)
                    st.standing = []
                    notes_of[folder], st.notes = st.notes, []
                except ModConflict as e:
                    lines[folder] = f"not loaded - conflict with {e.other}: {e.what}"
                    failed.add(folder)
                except DataError as e:
                    lines[folder] = f"not loaded - {e}"
                    failed.add(folder)
            else:
                continue
            pending.remove(item)
            progress = True
            wait_optional = True
            break
        if not progress and wait_optional:
            wait_optional = False
        elif not progress:
            for folder, requires in pending:
                lines[folder] = f"not loaded - its requires= go round in a circle ({', '.join(requires)})"
                failed.add(folder)
            pending = []
    report = [line for f in source if f in lines
              for line in [f"{f}: {lines[f]}" + (f" - with the map {source[f][3]}" if source[f][3] else "")] + notes_of.get(f, [])]
    if things is not None:   # each type's damageVs (587; tools/test_mods.py's "damage" lines)
        things["#damage"] = sorted((n, damage_vs_text(v)) for (n, c), v in st.own.items() if c == "damageVs" and v)
    if things is not None:   # each type's colour (591; tools/test_mods.py's "colour" lines)
        things["#colour"] = sorted((n, colour_text(v)) for (n, c), v in st.own.items() if c == "colour" and v)
    if things is not None:   # each new type's countsAs (578; tools/test_mods.py's "counts" lines)
        things["#counts"] = sorted((n, struct.unpack("<i", v)[0]) for (n, c), v in st.own.items()
                                   if c == "countsAs" and n >= POOL_FIRST and struct.unpack("<i", v)[0])
    return (st.data() if applied else None), report + [f"note: {n}" for n in notes], applied, [tuple(e) for e in st.numbers]


def write_numbers(path, numbers):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("# The numbers the mods' object types got (mods.md): mod:name, number. Kept, so a map saved here\n"
                "# finds its objects again; a number is never given to another name.\n")
        for full, n in numbers:
            f.write(f"{full}\t{n}\n")


def mods(res_path, mods_dir, output, numbers_path=None, maps_dir=None):
    """Writes `output`: `res_path` with the mods of `mods_dir` (nothing when none applies), and with `numbers_path`
    reads and writes the number table there; returns the report and the numbers."""
    data, report, applied, numbers = apply_mods(open(res_path, "rb").read(), mods_dir, read_numbers(numbers_path), maps_dir,
                                                os.path.dirname(os.path.abspath(res_path)))
    if data is not None:
        open(output, "wb").write(data)
    if numbers_path:
        write_numbers(numbers_path, numbers)
    order = [f"The order they were applied in: {', '.join(folder for folder, _ in applied)}"] if applied else []
    return report + order + [f"{folder}:{n} = {number}" for folder, added in applied for n, number in added]


def show_thing(folder, name):
    r"""Everything a mod folder says about one of its things, in one view (docs/dev/mods.md "One thing in one view"):
    an object type's values, its animations, its weapon, the things linked on it or thrown by it (each after it), its
    palette row, colours, events, names and icon, its price in a factory - each value with the file and the row it
    comes from, gathered from every file of the mod (tables, RESTool's files). `name` is the thing's name in the mod
    (`car`, or `mortar-test:car`), or a weapon's or a sound's. Read only: nothing of the game is looked at, so the
    game's things are named by their numbers."""
    mod = os.path.basename(os.path.abspath(folder))
    name = name[len(mod) + 1:] if name.startswith(mod + ":") else name
    manifest, _ = manifest_of(folder)
    requires = [r.strip(SPACE) for r in manifest.get("requires", "").split(",") if r.strip(SPACE)]
    jparts, jpalette, jnames = json_parts(folder, mod, requires, None, manifest["order"], skip_base=True)
    parts = sorted(mod_parts(folder) + jparts, key=lambda p: MOD_TABLES.index(p[0]))
    own = {t: [] for t in ("objects", "weapons", "sounds")}   # the names the mod defines, in order
    for table, fname, columns, rows, where in parts:
        if table in own:
            for _, row in rows:
                k = row[MOD_KEYS[table][0]].strip(SPACE)
                if mod_int(k) is None and ":" not in k and good_id(k) and k not in own[table]:
                    own[table].append(k)
    if all(name not in v for v in own.values()):
        raise DataError(f"{folder}: no object type, weapon or sound {name} in this mod (" +
                        "; ".join(f"{t}: {', '.join(v)}" for t, v in own.items() if v) + ")")

    def source(fname, n, cells, c):
        if cells is not None and c in cells:
            line, field = cells[c]
            return f"{fname}:{line} ({field})" if line is not None else f"{fname} ({field})"
        return f"{fname}:{n}"

    def rows_of(table, ident):
        out = []
        for t, fname, columns, rows, where in parts:
            if t != table:
                continue
            for i, (n, row) in enumerate(rows):
                if row[MOD_KEYS[table][0]].strip(SPACE) in (ident, f"{mod}:{ident}"):
                    out.append((fname, n, row, where[i] if where is not None else None, columns))
        return out

    def given(table, ident):
        out = []
        for fname, n, row, cells, columns in rows_of(table, ident):
            for c in columns:
                if c in MOD_KEYS[table] or (row[c] == "" and not (cells and c in cells)):
                    continue
                out.append((c, row[c], source(fname, n, cells, c)))
        return out

    def ref(table, v):
        t = v.strip(SPACE)
        if mod_int(t) is not None:
            return f"{t} (the game's)" if mod_int(t) else t
        t = t[len(mod) + 1:] if t.startswith(mod + ":") else t
        return t + (" (below)" if t in own[table] else " (another mod's)" if ":" in t else " (none of this mod's)")

    def side(fname, ident):
        path = os.path.join(folder, fname)
        read = read_tsv_rows(path) if os.path.isfile(path) else None
        if not read or "nvid" not in read[0]:
            return []
        key = read[0].index("nvid")
        return [(n, dict(zip(read[0], cells))) for n, cells in read[1] if cells[key].strip(SPACE) == ident]

    lines, todo, done = [], [name], set()
    while todo:
        ident = todo.pop(0)
        if ident in done:
            continue
        done.add(ident)
        if ident not in own["objects"]:
            table = "weapons" if ident in own["weapons"] else "sounds"
            lines.append(f"{mod}:{ident} - a {table[:-1]} of this mod")
            lines += [f"  {c:<14} {v:<36} {s}" for c, v, s in given(table, ident)]
            users = [f"{r[1]['nvid'].strip(SPACE)} {r[1].get('anim', '').strip(SPACE)}".strip() +
                     f" ({fname}" + (f":{r[0]})" if r[0] is not None else ")")
                     for t, fname, _, rows, _ in parts if t == ("objects" if table == "weapons" else "animations")
                     for r in rows if r[1].get("weaponIndex" if table == "weapons" else "sfx", "").strip(SPACE) in (ident, f"{mod}:{ident}")]
            lines.append(f"  used by        {', '.join(users) if users else 'nothing - its values do nothing'}")
            continue
        lines.append(f"{mod}:{ident} - an object type of this mod")
        values = given("objects", ident)
        for c, v, s in values:
            shown = ref("objects", v) if c == "linkNvid" else ref("weapons", v) if c == "weaponIndex" else v
            lines.append(f"  {c:<14} {shown:<36} {s}")
            if c == "linkNvid" and v.strip(SPACE) in own["objects"]:
                todo.append(v.strip(SPACE))
        for fname, n, row, cells, columns in rows_of("animations", ident):
            text = ", ".join(f"{c} {ref('objects', row[c]) if c == 'childNvid' else ref('sounds', row[c]) if c == 'sfx' else row[c]}"
                             for c in columns if c not in ("nvid", "anim") and (row[c] != "" or (cells and c in cells)))
            lines.append(f"  animation {row['anim'].strip(SPACE):<11} {text}   {fname}" + (f":{n}" if n is not None else ""))
            if row.get("childNvid", "").strip(SPACE) in own["objects"]:
                todo.append(row["childNvid"].strip(SPACE))
        weapon = next((v.strip(SPACE) for c, v, _ in reversed(values) if c == "weaponIndex"), "")
        weapon = weapon[len(mod) + 1:] if weapon.startswith(mod + ":") else weapon
        if weapon in own["weapons"]:
            lines.append(f"  its weapon {weapon}:")
            lines += [f"    {c:<12} {v:<36} {s}" for c, v, s in given("weapons", weapon)]
            done.add(weapon)
        for fname, what in (("palette.tsv", "palette"), ("colours.tsv", "colours"), ("events.tsv", "events")):
            for n, row in side(fname, ident):
                lines.append(f"  {what:<14} {' '.join(v for c, v in row.items() if c != 'nvid'):<36} {fname}:{n}")
        for i, group, army in jpalette:
            if i == ident:
                lines.append(f"  {'palette':<14} {(group or '(MODS)') + ' ' + str(army):<36} its JSON file" +
                             (" (a part written in place: not offered)" if group == "-" else ""))
        flags = next((v.strip(SPACE) for c, v, _ in reversed(values) if c == "flags"), "")
        skip = False   # the game's own P_SkipMapEd (0x2000): not in the editor's palette without a row (mods.cpp read_palette)
        for part in flags.replace(" ", "|").split("|"):
            try:
                skip = skip or part == "P_SkipMapEd" or (part != "" and int(part, 0) & 0x2000 != 0)
            except ValueError:
                pass
        if not side("palette.tsv", ident) and not any(i == ident for i, _, _ in jpalette):
            lines.append(f"  {'palette':<14} " + ("not offered: its flags hold P_SkipMapEd and no palette row puts it in" if skip
                                                  else "in the group MODS (no palette.tsv row) - unless the type it copies has P_SkipMapEd"))
        for i, code, text in jnames:
            if i == ident:
                lines.append(f"  name {code:<9} {text:<36} its JSON file")
        for code in mod_folders_any(os.path.join(folder, "lang")):
            path = os.path.join(folder, "lang", code, "strings.ini")
            if not os.path.isfile(path):
                continue
            section = ""
            for number, line in enumerate(open(path, "rb").read().decode("utf-8", errors="replace").lstrip("﻿").split("\n"), 1):
                line = line.strip(SPACE)
                if line.startswith("["):
                    section = line.lower()
                elif section == "[units]" and "=" in line and line.split("=", 1)[0].strip(SPACE) == ident:
                    lines.append(f"  name {code:<9} {line.split('=', 1)[1].strip(SPACE):<36} lang\\{code}\\strings.ini:{number}")
        icon = next((f for f in (os.listdir(os.path.join(folder, "icons")) if os.path.isdir(os.path.join(folder, "icons")) else [])
                     if f.lower() == ident.lower() + ".png"), None)
        lines.append(f"  {'icon':<14} " + (f"icons\\{icon}" if icon else "none of its own: the game makes one from its picture "
                                                                          "(when it has a weapon, or its link has)"))
        link = next((v.strip(SPACE) for c, v, _ in reversed(values) if c == "linkNvid"), "")
        holder = weapon
        if link in own["objects"]:
            gun = next((v.strip(SPACE) for c, v, _ in reversed(given("objects", link)) if c == "weaponIndex"), "")
            if gun and gun != "0":
                holder = gun[len(mod) + 1:] if gun.startswith(mod + ":") else gun
        build = next(((v, s) for c, v, s in reversed(given("weapons", holder)) if c == "buildTime"), None) if holder in own["weapons"] else None
        price = next(((v, s) for c, v, s in reversed(values) if c == "price"), None)
        if price and (mod_int(price[0]) or 0) >= 0 and mod_int(price[0]) is not None:
            lines.append(f"  {'price':<14} {mod_int(price[0])} in a factory - its own price ({price[1]}), however long it takes to build")
        elif build and mod_int(build[0]) is not None:
            lines.append(f"  {'price':<14} {mod_int(build[0]) // 1000} in a factory - buildTime {build[0]} of the weapon {holder} "
                         f"({build[1]})")
        elif holder:
            lines.append(f"  {'price':<14} from the weapon {holder}'s buildTime / 1000 (not given here)")
    return lines


# ---------------------------------------------------- RESTool's text files ---
#
# RESTool, another modding tool for these files, unpacks objects.res into four text files - OBJ.ini, WEAP.ini, SFX.ini
# and CNST.ini - in its "gen0" layout, which is Locoland's: code page 1251, CRLF, a record's Field=value lines after a
# ;------------------------- line (in WEAP.ini and SFX.ini the record's number after the dashes), a set's names joined
# by +, a short array's values space-separated, the 17 per-animation values tab-separated. `restool-unpack` writes the
# game's data in that layout and `restool-pack` reads it back to the same bytes; a mod may hold the same files instead
# of its tables, or beside them (restool_mod_tables; mods_merge.h's read_restool is the same rule).
# docs/dev/mods.md "RESTool's files". Only the layout is RESTool's: the text at the top of a written file is ours.

RT_DASHES = ";" + "-" * 25
RT_FILES = [("objects", "OBJ.ini", "[Vid=OBJ ]"), ("weapons", "WEAP.ini", "[Weapon=WEAP]"), ("sounds", "SFX.ini", "[SFX=SFX ]"),
            ("constants", "CNST.ini", "[BaseConstant=CNST]")]
RT_LAYOUT_WORDS = ("const", "DWORD", "FLOAT", "STRING", "CHAR", "BYTE")   # the layout's lines at a file's top: skipped
# OBJ.ini's fields in order: (field, layout type, values, our columns). 17 values: one per animation, of that column of
# animations.tsv. ForMoveUpDownZ, LifeTime and Reserved (no columns) are the parts of our unknown_54 (RT_UNKNOWN_54).
RT_OBJ = [("NVid", "DWORD", 1, ["nvid"]), ("Name", "STRING", 1, ["name"]), ("SpriteType", "DWORD", 1, ["spriteType"]),
          ("SpriteClass", "DWORD", 1, ["spriteClass"]), ("Property", "DWORD", 1, ["flags"]),
          ("MoveMask", "DWORD", 1, ["moveMask"]), ("SizeXYZ", "FLOAT", 3, ["sizeX", "sizeY", "sizeZ"]),
          ("MaxHP", "DWORD", 1, ["maxHp"]), ("MaxSpeed", "FLOAT", 1, ["speed"]), ("MaxZSpeed", "FLOAT", 1, ["speedZ"]),
          ("Acceleration", "FLOAT", 2, ["acceleration", "deceleration"]), ("RotationPeriod", "FLOAT", 1, ["rotateTime"]),
          ("NWeapon", "DWORD", 1, ["weaponIndex"]), ("DeathRange", "FLOAT", 1, ["damageRadius"]),
          ("DeathDamage", "DWORD", 1, ["damage"]), ("LinkCoor", "FLOAT", 3, ["linkOffsetX", "linkOffsetY", "linkOffsetZ"]),
          ("LinkVid", "DWORD", 1, ["linkNvid"]), ("TopZ", "FLOAT", 1, ["altitude"]), ("ForMoveUpDownZ", "FLOAT", 2, []),
          ("LifeTime", "DWORD", 1, []), ("Reserved", "CHAR", 1, []), ("NoDir", "DWORD", 1, ["nDir"]),
          ("NoFrame", "DWORD", 17, ["frames"]), ("SFX", "DWORD", 17, ["sfx"]), ("ChildX", "FLOAT", 17, ["childForward"]),
          ("ChildY", "FLOAT", 17, ["childSide"]), ("ChildZ", "FLOAT", 17, ["childZ"]), ("ChildVid", "DWORD", 17, ["childNvid"]),
          ("NoChild", "DWORD", 17, ["childCount"]), ("GammaRGBA", "DWORD", 4, ["gammaR", "gammaG", "gammaB", "gammaA"]),
          ("ScaleXYZ", "FLOAT", 3, ["scaleX", "scaleY", "scaleZ"]), ("VidName", "STRING", 1, ["imageFile"])]
RT_UNKNOWN_54 = {"ForMoveUpDownZ": (0, "f"), "LifeTime": (8, "i"), "Reserved": (12, "b16")}   # where in it, the kind
# WEAP.ini's fields by PLACE: from MaxAmmo on, RESTool's names sit one place off for Locoland (docs/MODDING-constants.md
# "weapons.tsv"), so its MaxAmmo is our lifeTime ... and its Period our unknown_40 - a float, which RESTool shows as the
# whole number of its bits (70 px: 1116471296).
RT_WEAP = [("SpriteType", "DWORD", "kind"), ("Property", "DWORD", "flags"), ("Length", "FLOAT", "length"),
           ("Weight", "FLOAT", "mass"), ("Power", "FLOAT", "power"), ("DetectRange", "FLOAT", "detectRange"),
           ("BattleRange", "FLOAT", "battleRange"), ("WeaponAim", "FLOAT", "aim"), ("ReloadTime", "DWORD", "reloadTime"),
           ("BuildTime", "DWORD", "buildTime"), ("MaxAmmo", "DWORD", "lifeTime"), ("Icon", "DWORD", "ammo"),
           ("DefaultArmy", "DWORD", "army"), ("DefaultBehave", "DWORD", "behave"), ("EnemyRating", "DWORD", "iconFrame"),
           ("DeadZone", "DWORD", "priority"), ("Period", "DWORD", "unknown_40")]
RT_CONSTANTS = ["MaxScrollSpeedX", "MaxScrollSpeedY", "Gravitation", "Gravitation2", "RepairSpeed", "AmmoReloadTime",
                "RailRepairSpeed", "MasterRepairSpeed", "PatrolRadius", "DepoMillisecondsInSecond", "DebugMode",
                "DepoAutoRepairTimeInSeconds", "MasterAutoRepairTimeInSeconds", "MouseTipsTime", "DepoAutoAddHpPerSecond",
                "MasterAutoAddHpPerSecond", "FortCannonsAutoAddHpPerSecond", "RepairSettingMineTime",
                "RepairDestroyingMineTime", "DirijbanAmmoReloadTime", "SelectUnitGamma", "AttackUnitGamma",
                "LightedUnitGamma", "NukeForBirth", "SafeClashSpeed", "MessageStartDelay"]   # CNST's 26, in order
RT_HEX_CONSTANTS = {"SelectUnitGamma", "AttackUnitGamma", "LightedUnitGamma", "NukeForBirth"}   # colours: written in hex
# What follows a field's "=" before its values: the arrays of 17 and two more line up at the 16th column.
RT_LEAD = {"NoFrame": "\t", "SFX": "\t\t", "ChildX": "\t\t", "ChildY": "\t\t", "ChildZ": "\t\t", "ChildVid": "\t",
           "NoChild": "\t", "GammaRGBA": "\t", "ScaleXYZ": "\t"}
# A set's names as RESTool's dictionary has them: our first spelling, but for these bits (header names it does not know)
RT_SET_NAMES = {"u": {0x80: None}, "e": {0x8: "beh_random_move", 0x10: None}}


def rt_split(text):
    """The values of an array: the parts between spaces and tabs."""
    out, part = [], ""
    for ch in text:
        if ch in SPACE:
            if part:
                out.append(part)
            part = ""
        else:
            part += ch
    return out + ([part] if part else [])


def rt_set_text(kind, v):
    """A set as RESTool writes it: its names joined by +, 0 for none; the whole value as a number when a bit has no
    name in RESTool's dictionary."""
    parts, named = [], 0
    for bit, names in SETS[kind][0].items():
        if v & bit:
            name = RT_SET_NAMES.get(kind, {}).get(bit, names[0])
            if name is not None:
                parts.append(name)
                named |= bit
    if v & ~named:
        return str(struct.unpack("<i", struct.pack("<I", v))[0])
    return "+".join(parts) or "0"


def rt_show(kind, raw):
    """A value's text in RESTool's files: ints in decimal, floats as our tables', a class or a set by its names."""
    v = struct.unpack("<i", raw)[0]
    if kind == "f":
        return show("f", raw)
    if kind == "c":
        return CLASS_NAMES[v][0] if v in CLASS_NAMES else str(v)
    if kind in SETS:
        return rt_set_text(kind, v & 0xffffffff)
    return str(v)


def rt_heads():
    """The top of each written file (ours): its section line, a note, the layout's lines, a blank line."""
    def layout(fields):
        return [f"{t} {f}" + (f"[{n}]" if n > 1 else "") for f, t, n in fields]
    obj = [(f, t, 16 if f == "Reserved" else n) for f, t, n, _ in RT_OBJ]
    return {
        "OBJ.ini": ["; objects.res's object types (OBJ) in RESTool's layout for Locoland, gen0, written by OpenLocoland's",
                    "; tools\\res_tool.py. A record per type after a ;------------------------- line; the 17 values of",
                    "; NoFrame ... NoChild are one per animation. The names: docs/MODDING-constants.md."] + layout(obj),
        "WEAP.ini": ["; objects.res's weapons (WEAP) in RESTool's layout for Locoland, gen0, written by OpenLocoland's",
                     "; tools\\res_tool.py. A record per weapon after a ;------------------------- line with its number.",
                     "; From MaxAmmo on the names sit one place off for Locoland: MaxAmmo is the life time, Icon the",
                     "; shells, EnemyRating the icon, DeadZone the target priority, Period the dead zone (a float's",
                     "; bits). docs/MODDING-constants.md."] + layout((f, t, 1) for f, t, _ in RT_WEAP),
        "SFX.ini": ["; objects.res's sounds (SFX) in RESTool's layout for Locoland, gen0, written by OpenLocoland's",
                    "; tools\\res_tool.py. A record per sound after a ;------------------------- line with its number;",
                    "; Wave: the sound's eight files, each followed by a space."] + layout([("Priority", "BYTE", 1),
                                                                                         ("Wave", "STRING", 8)]),
        "CNST.ini": ["; objects.res's 26 constants (CNST) in RESTool's layout for Locoland, gen0, written by OpenLocoland's",
                     "; tools\\res_tool.py. docs/MODDING-constants.md."] + layout((c, "DWORD", 1) for c in RT_CONSTANTS)}


RT_LEGEND = ";\t\t" + "\t".join(ANIMATIONS)   # after each OBJ.ini record: the 17 values' animations


def restool_files(data, heads=None, legend=None):
    """{file name: bytes} of RESTool's four files for objects.res `data`. `heads` ({file name: bytes}, what stands before
    the first record) and `legend` (the line after each OBJ.ini record, without its CRLF) replace ours - for a
    comparison with a file RESTool wrote."""
    read_tables(data)   # the same checks as unpack
    chunks = {c[0]: c[3] for c in read_chunks(data)}
    kinds = KINDS["objects"]

    def line(field, text):
        return field.encode() + b"=" + RT_LEAD.get(field, "").encode() + text

    obj = []
    for rec in chunks[b"OBJ "]:
        name, o = cstring(rec, 4)
        fixed = rec[o:o + 0x26c]
        image, _ = cstring(rec, o + 0x26c)
        obj.append((RT_DASHES + " ").encode())
        for field, _, count, columns in RT_OBJ:
            if field == "NVid":
                text = str(struct.unpack_from("<i", rec, 0)[0]).encode()
            elif field in ("Name", "VidName"):
                text = name if field == "Name" else image
            elif field in RT_UNKNOWN_54:
                at, kind = RT_UNKNOWN_54[field]
                part = fixed[0x54 + at:0x54 + at + (16 if field == "Reserved" else 4 * count)]
                text = (b"" if not any(part) else part.hex().encode()) if field == "Reserved" else \
                    " ".join(rt_show(kind, part[i * 4:i * 4 + 4]) for i in range(count)).encode()
            elif count == 17:
                f = ANIM_FIELDS[columns[0]]
                text = "\t".join(rt_show(OBJ_ANIM[f][1], fixed[0x74 + (f * 17 + a) * 4:0x74 + (f * 17 + a) * 4 + 4])
                                 for a in range(17)).encode()
            else:
                text = " ".join(rt_show(kinds[c], fixed[OBJ_OFFSETS[c]:OBJ_OFFSETS[c] + 4]) for c in columns).encode()
            obj.append(line(field, text))
        obj.append((RT_LEGEND if legend is None else legend).encode("cp1251"))
    weap = []
    for i, rec in enumerate(chunks[b"WEAP"]):
        weap.append(f"{RT_DASHES}{i:03d}".encode())
        for j, (field, _, column) in enumerate(RT_WEAP):
            raw = rec[j * 4:j * 4 + 4]
            weap.append(line(field, (str(struct.unpack("<i", raw)[0]) if field == "Period" else rt_show(dict(WEAPON)[column], raw)).encode()))
    sfx = []
    for i, rec in enumerate(chunks[b"SFX "]):
        files, o = [], 1
        for _ in range(SOUND_FILES):
            s, o = cstring(rec, o)
            files.append(s)
        sfx += [f"{RT_DASHES}{i:03d}".encode(), line("Priority", str(rec[0]).encode()), line("Wave", b"".join(f + b" " for f in files))]
    cnst = chunks[b"CNST"][0]
    values = []
    for i, name in enumerate(RT_CONSTANTS):
        v = struct.unpack_from("<i", cnst, i * 4)[0]
        values.append(line(name, ("0x%X" % (v & 0xffffffff) if name in RT_HEX_CONSTANTS else str(v)).encode()))
    ours = rt_heads()
    out = {}
    for (_, fname, section), body in zip(RT_FILES, (obj, weap, sfx, values)):
        head = heads[fname] if heads else ("\r\n".join([section, ""] + ours[fname] + [""]) + "\r\n").encode("cp1251")
        out[fname] = head + b"".join(l + b"\r\n" for l in body)
    return out


def restool_unpack(res_path, folder):
    """Writes RESTool's four files of objects.res into `folder`, after checking that they read back to the same bytes."""
    data = open(res_path, "rb").read()
    files = restool_files(data)
    if restool_data(files) != data:
        raise DataError(f"{res_path} would not read back from RESTool's files to the same bytes")
    os.makedirs(folder, exist_ok=True)
    for fname, content in files.items():
        open(os.path.join(folder, fname), "wb").write(content)
    return files


def rt_records(fname, data):
    """The records of one of RESTool's files: [(the line of its ;------------------------- line, the text after the
    dashes, [(field, line, value)])]; CNST.ini: one record of all its Field=value lines. Code page 1251 (UTF-8 with its
    BOM too). Blank lines, comments (;), the section line ([) and the layout's lines (const, DWORD ...) are skipped; any
    other line must be Field=value with a field of that file, once a record. DataError naming the file and line."""
    if data[:3] == b"\xef\xbb\xbf":
        text = data[3:].decode("utf-8", errors="replace")
    else:
        bad = data.find(b"\x98")
        if bad >= 0:
            line = data.count(b"\n", 0, bad) + 1
            raise DataError(f"{fname}:{line}: a byte (0x98) that code page 1251 does not have")
        text = data.decode("cp1251")
    fields = {"OBJ.ini": [f for f, *_ in RT_OBJ], "WEAP.ini": [f for f, *_ in RT_WEAP], "SFX.ini": ["Priority", "Wave"],
              "CNST.ini": RT_CONSTANTS}[fname]
    records, current = [], None
    for n, line in enumerate(text.split("\n"), 1):
        line = line.rstrip("\r")
        t = line.strip(SPACE)
        if not t:
            continue
        if t.startswith(";-"):
            if fname != "CNST.ini":
                current = (n, t[1:].lstrip("-").strip(SPACE), [])
                records.append(current)
            continue
        if t[0] in ";[" or (rt_split(t) or [""])[0] in RT_LAYOUT_WORDS:
            continue
        if "=" not in t:
            raise DataError(f"{fname}:{n}: not a Field=value line")
        field, value = line.split("=", 1)
        field = field.strip(SPACE)
        if field not in fields:
            raise DataError(f"{fname}:{n}: {field} is not a field of {fname}")
        if current is None:
            if fname != "CNST.ini":
                raise DataError(f"{fname}:{n}: {field}= before the first record's {RT_DASHES} line")
            current = (n, "", [])
            records.append(current)
        if any(f == field for f, _, _ in current[2]):
            raise DataError(f"{fname}:{n}: {field} twice in one record")
        current[2].append((field, n, value))
    return records


def rt_tables(files, whole=False):
    """What RESTool's files ({file name: bytes}, rt_files_of) give our tables: [(table, file name, columns, [(line,
    row)], [{column: (line, field)}])] - a row per record (OBJ.ini: an objects row, and an animations row for each
    animation its 17-value fields give), its cells in our columns' text, and for each row the line and the field of
    each cell the record gives (an empty value gives none: it leaves the value as it is). With `whole` every field must
    be there (restool-pack). DataError naming the file, the line and the field."""
    out = []
    for table, fname, _ in RT_FILES:
        if fname not in files:
            continue
        records = rt_records(fname, files[fname])
        rows, where, anim_rows, anim_where = [], [], [], []
        for line, key, fields in records:
            got = {f: (n, v) for f, n, v in fields}
            if table == "objects" and not fields:
                continue
            if whole:
                need = [f for f, *_ in RT_OBJ] if table == "objects" else [f for f, *_ in RT_WEAP] if table == "weapons" \
                    else ["Priority", "Wave"] if table == "sounds" else RT_CONSTANTS
                missing = [f for f in need if f not in got]
                if missing:
                    raise DataError(f"{fname}:{line}: the record has no {missing[0]}=")
            if table == "objects":
                if "NVid" not in got:
                    raise DataError(f"{fname}:{line}: a record without NVid=")
                key_line, nvid = got["NVid"]
                row, cells, anims = {c: "" for c in COLUMNS["objects"]}, {}, {}
                row["nvid"] = nvid
                for field, _, count, columns in RT_OBJ:
                    if field == "NVid" or field not in got or field in RT_UNKNOWN_54:
                        continue
                    n, value = got[field]
                    if count == 1:
                        if value != "":
                            row[columns[0]], cells[columns[0]] = value, (n, field)
                        continue
                    parts = rt_split(value)
                    if not parts:
                        continue
                    if len(parts) != count:
                        raise DataError(f"{fname}:{n}: {field} needs {count} values, not {len(parts)}")
                    if count == 17:
                        for a, p in enumerate(parts):
                            if a not in anims:
                                anims[a] = ({c: "" for c in COLUMNS["animations"]}, {})
                                anims[a][0].update(nvid=nvid, anim=ANIMATIONS[a])
                            anims[a][0][columns[0]], anims[a][1][columns[0]] = p, (n, field)
                    else:
                        for c, p in zip(columns, parts):
                            row[c], cells[c] = p, (n, field)
                given = [f for f in RT_UNKNOWN_54 if f in got and got[f][1].strip(SPACE)]
                if given:   # its parts not given are 0
                    raw = bytearray(28)
                    for field in given:
                        n, value = got[field]
                        at, kind = RT_UNKNOWN_54[field]
                        parts = [value] if field == "Reserved" else rt_split(value)
                        count = 2 if field == "ForMoveUpDownZ" else 1
                        if len(parts) != count:
                            raise DataError(f"{fname}:{n}: {field} needs {count} values, not {len(parts)}")
                        for i, p in enumerate(parts):
                            try:
                                b = mod_cell(kind, p)
                            except ValueError as e:
                                raise DataError(f"{fname}:{n}: {field} '{p}': {e}") from None
                            raw[at + 4 * i:at + 4 * i + len(b)] = b
                    row["unknown_54"], cells["unknown_54"] = raw.hex(), (got[given[0]][0], given[0])
                rows.append((key_line, row))
                where.append(cells)
                for a in sorted(anims):
                    anim_rows.append((key_line, anims[a][0]))
                    anim_where.append(anims[a][1])
                continue
            if table == "constants":
                for field, n, value in fields:
                    if value != "":
                        rows.append((n, {"index": str(RT_CONSTANTS.index(field)), "value": value}))
                        where.append({"value": (n, field)})
                continue
            if not key:
                raise DataError(f"{fname}:{line}: a record needs its {table[:-1]}'s number or a name after the dashes")
            number = mod_int(key)
            row, cells = {c: "" for c in COLUMNS[table]}, {}
            row["index"] = str(number) if whole and number is not None else key
            if table == "weapons":
                for field, _, column in RT_WEAP:
                    if field in got and got[field][1] != "":
                        n, value = got[field]
                        if field == "Period":   # the float's bits as a whole number
                            v = mod_int(value)
                            if v is None or not -0x80000000 <= v <= 0xffffffff:
                                raise DataError(f"{fname}:{n}: Period '{value}': " +
                                                ("not a whole number (a float's bits)" if v is None else "does not fit in 32 bits"))
                            value = "0x%08x" % (v & 0xffffffff)
                        row[column], cells[column] = value, (n, field)
            else:
                if "Priority" in got and got["Priority"][1] != "":
                    row["param"], cells["param"] = got["Priority"][1], (got["Priority"][0], "Priority")
                if "Wave" in got and got["Wave"][1].strip(" "):
                    n, value = got["Wave"]
                    parts = value.split(" ")
                    waves = parts[:8] if len(parts) == 9 and parts[8] == "" else [p for p in parts if p]
                    if len(waves) > SOUND_FILES:
                        raise DataError(f"{fname}:{n}: Wave has at most {SOUND_FILES} files, not {len(waves)}")
                    for i in range(SOUND_FILES):
                        row[f"file{i + 1}"] = waves[i] if i < len(waves) else ""
                        cells[f"file{i + 1}"] = (n, "Wave")
            rows.append((line, row))
            where.append(cells)
        out.append((table, fname, COLUMNS[table], rows, where))
        if table == "objects":
            out.append(("animations", fname, COLUMNS["animations"], anim_rows, anim_where))
    return out


def rt_files_of(folder):
    """{file name: bytes} of RESTool's files a folder has (its names in any case)."""
    present = {n.lower(): n for n in os.listdir(folder)}
    out = {}
    for _, fname, _ in RT_FILES:
        path = os.path.join(folder, present.get(fname.lower(), fname))
        if os.path.isfile(path):
            out[fname] = open(path, "rb").read()
    return out


def restool_data(files):
    """objects.res bytes of RESTool's four files ({file name: bytes}), every record whole."""
    for _, fname, _ in RT_FILES:
        if fname not in files:
            raise DataError(f"no {fname}")
    tables = {"objects": [], "animations": [], "weapons": [], "sounds": [], "constants": []}
    for table, _, _, rows, _ in rt_tables(files, whole=True):
        tables[table] += [r for _, r in rows]
    if len(tables["constants"]) != len(RT_CONSTANTS):
        raise DataError(f"CNST.ini: {len(tables['constants'])} constants, not {len(RT_CONSTANTS)}")
    tables["constants"].sort(key=lambda r: int(r["index"]))
    return write_tables(tables)


def restool_pack(folder, res_path):
    """Writes objects.res from RESTool's four files in `folder`."""
    data = restool_data(rt_files_of(folder))
    open(res_path, "wb").write(data)
    return data


def main(argv):
    maps_dir = None
    if argv[:1] == ["mods"] and "--maps" in argv[:-1]:   # the maps folder: the mods the maps bring along too
        at = argv.index("--maps")
        maps_dir = argv[at + 1]
        argv = argv[:at] + argv[at + 2:]
    commands = {"unpack": (unpack, 2), "pack": (pack, 2), "apply": (apply, 3), "mods": (mods, 3),
                "restool-unpack": (restool_unpack, 2), "restool-pack": (restool_pack, 2), "show": (show_thing, 2)}
    if argv[:1] == ["mods"] and len(argv) == 5:   # the optional numbers.tsv
        commands["mods"] = (mods, 4)
    if len(argv) < 1 or argv[0] not in commands or len(argv) - 1 != commands[argv[0]][1]:
        sys.exit(__doc__.split("\n\n")[1])
    fn = commands[argv[0]][0]
    try:
        result = fn(*argv[1:], **({"maps_dir": maps_dir} if maps_dir else {}))
    except DataError as e:
        sys.exit(f"error: {e}")
    if argv[0] == "unpack":
        print(", ".join(f"{t}.tsv {len(r)} rows" for t, r in result.items()))
    elif argv[0] == "restool-unpack":
        print(", ".join(f"{f} {len(b)} bytes" for f, b in result.items()))
    elif argv[0] == "apply":
        print(f"{result} values changed")
    elif argv[0] == "mods":
        print("\n".join(result) if result else "no mods (no folder with a mod.ini or a mod.json)")
    elif argv[0] == "show":
        sys.stdout.reconfigure(encoding="utf-8")
        print("\n".join(result))


if __name__ == "__main__":
    main(sys.argv[1:])
