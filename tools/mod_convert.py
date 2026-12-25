r"""A mod's tables as JSON files, one per thing, and JSON files as tables (docs/dev/mods.md "One file per thing").

    python tools\mod_convert.py to-json <mod folder> <new folder>
    python tools\mod_convert.py to-tables <mod folder> <new folder> [<objects.res>]

to-json writes what the mod's tables and RESTool's files say as JSON files: objects\<name>.json for each object type
the editor offers or the mod changes, the parts used in one place only (a type linked on one other or thrown by one
animation and left out of the palette with "-", a weapon or a sound one type takes) written in place in their user,
the rest in files of their own (weapons\, sounds\); every cell the tables give, so the merged objects.res comes out
the same; a table's # lines above a row as the thing's "note"; palette.tsv's rows and lang\<code>\strings.ini's [Units]
names in the things; mod.ini as mod.json, with "order" keeping the tables' order of the types (the numbers a fresh
game gives them, and the palette's order). What has no place in a thing is kept in its file (a palette row of no
type, constants.tsv, colours.tsv, events.tsv); every other file of the folder (pictures, sounds, icons, textures) is
copied as it is.

to-tables writes the JSON files back as rows of the tables (after those the mod has already), palette.tsv rows,
strings.ini names and mod.ini; a "note" as # lines. A thing that starts from a "base" is written out whole, so a base
of the game's needs the game's objects.res (its values are read from it); a base of the mod itself does not.

Both refuse to write into a folder that exists. The game is not needed for to-json.
"""
import json
import os
import re
import shutil
import sys
import textwrap

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import res_tool  # noqa: E402
from res_tool import COLUMNS, MOD_KEYS, REFERENCES, SPACE, DataError  # noqa: E402

JSON_NUMBER = re.compile(r"-?(?:0|[1-9]\d*)(?:\.\d+)?(?:[eE][-+]?\d+)?")
TABLE_FILES = {"objects.tsv", "animations.tsv", "weapons.tsv", "sounds.tsv", "OBJ.ini", "WEAP.ini", "SFX.ini"}   # to-json's
RT_FILES = {"OBJ.ini", "WEAP.ini", "SFX.ini", "CNST.ini"}


def comments(path):
    """{line of a row: the # lines right above it, joined} of a table file; those above the header go to its first
    row."""
    out, pending, header_seen, first = {}, [], False, None
    if not os.path.isfile(path):
        return out
    for n, line in enumerate(open(path, encoding="utf-8-sig").read().split("\n"), 1):
        line = line.rstrip("\r")
        if line.startswith("#"):
            pending.append(line[1:].strip(SPACE))
        elif line.strip(SPACE):
            if not header_seen:
                header_seen, first = True, pending
                pending = []
                continue
            text = " ".join(p for p in (first or []) + pending if p)
            first = None
            if text:
                out[n] = text
            pending = []
    return out


def value(text, reference=None, path=False):
    """A cell's text as a JSON value: a number as one, a path with /, a number of the game's in a reference as
    game:<number> (0, none, as 0)."""
    if reference:
        n = res_tool.mod_int(text)
        if n is not None and "x" not in text.lower():
            return int(n) if n == 0 else f"game:{n}"
        return text.strip(SPACE)
    if path:
        return text.replace("\\", "/")
    t = text.strip(SPACE)
    if JSON_NUMBER.fullmatch(t):
        return res_tool.JNum(t)
    return text


def dump(obj, indent=0):
    """JSON text with a field per line, numbers as written (JNum), plain JSON any program reads."""
    pad = "  " * indent
    if isinstance(obj, dict):
        if not obj:
            return "{}"
        simple = all(not isinstance(v, (dict, list)) for v in obj.values())
        if simple and indent >= 2 and len(obj) <= 8:   # an animation: one line
            line = "{ " + ", ".join(f"{json.dumps(k, ensure_ascii=False)}: {dump(v)}" for k, v in obj.items()) + " }"
            if len(line) + len(pad) < 118:
                return line
        return "{\n" + ",\n".join(f"{pad}  {json.dumps(k, ensure_ascii=False)}: {dump(v, indent + 1)}"
                                  for k, v in obj.items()) + "\n" + pad + "}"
    if isinstance(obj, list):
        return "[" + ", ".join(dump(v, indent + 1) for v in obj) + "]"
    if isinstance(obj, res_tool.JNum):
        return str(obj)
    return json.dumps(obj, ensure_ascii=False)


def refuse_slips(slips):
    """What the game only warns of (res_tool.WARNINGS: an unknown column or key, left out) the converter refuses: the
    other form would lose it without a word."""
    if slips:
        raise DataError(slips[0].replace(" - left out", "") + " - rename it or take it out first (the other form would lose it)")


def to_json(folder, out):
    """Writes the JSON form of the mod in `folder` to `out`; returns what it wrote, a line each."""
    if os.path.exists(out):
        raise DataError(f"{out} exists - give a new folder")
    mod = os.path.basename(os.path.abspath(folder))
    manifest, bad = res_tool.manifest_of(folder)
    if bad:
        raise DataError(bad)
    slips = []
    parts = res_tool.mod_parts(folder, slips)
    refuse_slips(slips)
    notes = {}
    for table in ("objects", "animations", "weapons", "sounds"):
        found = comments(os.path.join(folder, table + ".tsv"))
        for n, text in found.items():
            notes[(table + ".tsv", n)] = text
    # each thing's cells, merged over its rows in order; the order the names are defined in
    cells = {t: {} for t in ("objects", "animations", "weapons", "sounds", "constants")}
    note_of = {}
    for table, fname, columns, rows, where in parts:
        for i, (n, row) in enumerate(rows):
            key = tuple(row[k].strip(SPACE) for k in MOD_KEYS[table])
            if table == "animations":
                a = res_tool.mod_anim(key[1])
                key = (key[0], res_tool.ANIMATIONS[a] if a is not None else key[1])
            given = where[i] if where is not None else {}
            got = cells[table].setdefault(key, {})
            for c in columns:
                if c not in MOD_KEYS[table] and (row[c] != "" or c in given):
                    got[c] = row[c]
            if (fname, n) in notes:
                note_of[(table, key)] = notes[(fname, n)]

    def own(table, ident):
        t = ident.strip(SPACE)
        t = t[len(mod) + 1:] if t.startswith(mod + ":") else t
        return t if (t,) in cells[table] and res_tool.mod_int(t) is None and ":" not in t else None

    types = [k[0] for k in cells["objects"] if res_tool.mod_int(k[0]) is None and ":" not in k[0]]
    # who names whom: an object type by linkNvid and an animation's childNvid, a weapon by weaponIndex, a sound by sfx
    users = {"objects": {}, "weapons": {}, "sounds": {}}
    for (ident,), got in cells["objects"].items():
        for c, table in (("linkNvid", "objects"), ("weaponIndex", "weapons")):
            if c in got and own(table, got[c]):
                users[table].setdefault(own(table, got[c]), []).append((ident, c, None))
    for (ident, anim), got in cells["animations"].items():
        for c, table in (("childNvid", "objects"), ("sfx", "sounds")):
            if c in got and own(table, got[c]):
                users[table].setdefault(own(table, got[c]), []).append((ident, c, anim))
    palette_rows, palette_left = {}, []
    path = os.path.join(folder, "palette.tsv")
    read = res_tool.read_tsv_rows(path) if os.path.isfile(path) else None
    if read and "nvid" in read[0]:
        for n, row in read[1]:
            r = dict(zip(read[0], row))
            ident = r["nvid"].strip(SPACE)
            if (ident,) in cells["objects"] and ident in types:
                army = res_tool.mod_int(r.get("army", "")) or 0
                palette_rows[ident] = (r.get("group", "").strip(SPACE), max(0, min(3, army)))
            else:
                palette_left.append(row)
    elif read:
        palette_left = None   # a palette.tsv without its key column: copied as it is

    # written in place: a thing one user names, the user a thing of this mod or of the game, never in a circle; a type
    # only when the palette leaves it out
    def nested_in(table, ident):
        u = users[table].get(ident, [])
        if len(u) != 1 or (table == "objects" and palette_rows.get(ident, ("", 0))[0] != "-"):
            return None
        return u[0]
    inside = {t: {} for t in users}
    for table in users:
        for ident in (types if table == "objects" else [k[0] for k in cells[table] if own(table, k[0])]):
            u = nested_in(table, ident)
            if u and not (table == "objects" and u[0] == ident):   # a weapon may be named as its type
                inside[table][ident] = u

    def chain_ok(ident):   # an object type nested in itself through others
        seen = {ident}
        while ident in inside["objects"]:
            ident = inside["objects"][ident][0]
            if ident in seen:
                return False
            seen.add(ident)
        return True
    for ident in list(inside["objects"]):
        if not chain_ok(ident):
            del inside["objects"][ident]

    def walk():
        """The order the reader meets the things in: (objects, weapons, sounds) of the top files."""
        order = {"objects": [], "weapons": [], "sounds": []}

        def visit(ident):
            order["objects"].append(ident)
            got = cells["objects"].get((ident,), {})
            for c in COLUMNS["objects"]:
                if c not in got:
                    continue
                if c == "weaponIndex" and own("weapons", got[c]) in inside["weapons"]:
                    order["weapons"].append(own("weapons", got[c]))
                if c == "linkNvid" and own("objects", got[c]) in inside["objects"]:
                    visit(own("objects", got[c]))
            for (o, anim), ag in cells["animations"].items():
                if o == ident:
                    if own("sounds", ag.get("sfx", "")) in inside["sounds"]:
                        order["sounds"].append(own("sounds", ag["sfx"]))
                    if own("objects", ag.get("childNvid", "")) in inside["objects"]:
                        visit(own("objects", ag["childNvid"]))
        for k in cells["objects"]:
            if k[0] not in inside["objects"]:
                if k[0] in types:
                    visit(k[0])
                else:   # a change to one of the game's or another mod's: its things written in place
                    got = cells["objects"][k]
                    for c in ("weaponIndex", "linkNvid"):
                        if c in got and own("weapons" if c == "weaponIndex" else "objects", got[c]) in \
                                inside["weapons" if c == "weaponIndex" else "objects"]:
                            (order["weapons"].append if c == "weaponIndex" else visit)(own("weapons" if c == "weaponIndex"
                                                                                               else "objects", got[c]))
        for t in ("weapons", "sounds"):
            order[t] += [k[0] for k in cells[t] if own(t, k[0]) and k[0] not in inside[t]]
        return order
    # the tables' order is the numbers' and the palette's: a thing written in place where the reader would meet it
    # in another order is given a file of its own
    for _ in range(100):
        order = walk()
        moved = False
        for t in ("objects", "weapons", "sounds"):
            want = [k[0] for k in cells[t] if own(t, k[0])]
            got = order[t]
            for a, b in zip(want, got):
                if a != b:
                    victim = b if b in inside[t] else a if a in inside[t] else None
                    if victim:
                        del inside[t][victim]
                        moved = True
                    break
            if moved:
                break
        if not moved:
            break

    names = {}
    for code in res_tool.mod_folders_any(os.path.join(folder, "lang")):
        p = os.path.join(folder, "lang", code, "strings.ini")
        if not os.path.isfile(p):
            continue
        section = ""
        for line in open(p, "rb").read().decode("utf-8", errors="replace").lstrip("﻿").split("\n"):
            t = line.strip(SPACE)
            if t.startswith("["):
                section = t.lower()
            elif section == "[units]" and "=" in t and not t.startswith(";"):
                k, v = t.split("=", 1)
                if k.strip(SPACE) in types:
                    names.setdefault(k.strip(SPACE), {})[code] = v.strip(SPACE)

    def thing(table, key, nested):
        got = cells[table].get(key, {})
        ident = key[0]
        out_ = {}
        if nested:
            out_["id"] = ident
        if (table, key) in note_of:
            out_["note"] = note_of[(table, key)]
        for c in COLUMNS[table]:
            if c not in got:
                continue
            ref = REFERENCES.get((table, c))
            if ref and own(ref, got[c]) in inside[ref] and inside[ref][own(ref, got[c])][0] == ident:
                out_[c] = thing(ref, (own(ref, got[c]),), True)
            else:
                out_[c] = value(got[c], ref, res_tool.KINDS[table][c] == "t" and c != "name")
        if table == "objects":
            anims = {}
            for (o, anim), ag in cells["animations"].items():
                if o != ident:
                    continue
                a = {}
                if ("animations", (o, anim)) in note_of:
                    a["note"] = note_of[("animations", (o, anim))]
                for c in COLUMNS["animations"][2:]:
                    if c not in ag:
                        continue
                    ref = REFERENCES.get(("animations", c))
                    if ref and own(ref, ag[c]) in inside[ref] and inside[ref][own(ref, ag[c])] == (ident, c, anim):
                        a[c] = thing(ref, (own(ref, ag[c]),), True)
                    else:
                        a[c] = value(ag[c], ref)
                anims[anim] = a
            if anims:
                out_["animations"] = anims
            if ident in palette_rows:
                group, army = palette_rows[ident]
                if group == "-":
                    if not nested:
                        out_["palette"] = False
                elif group or army:
                    out_["palette"] = dict(([("group", group)] if group else []) + ([("army", army)] if army else []))
                elif nested:
                    out_["palette"] = True
            if ident in names:
                out_["names"] = names[ident]
        return out_

    written = []
    os.makedirs(out)

    def write(rel, obj):
        p = os.path.join(out, rel)
        os.makedirs(os.path.dirname(p), exist_ok=True)
        with open(p, "w", encoding="utf-8", newline="\n") as f:
            f.write(dump(obj) + "\n")
        written.append(rel)
    top_types = []
    for key in cells["objects"]:
        ident = key[0]
        if ident in inside["objects"]:
            continue
        body = thing("objects", key, False)
        if ident in types:
            top_types.append(ident)
            write(os.path.join("objects", ident + ".json"), {"format": 1, **body})
        else:
            stem = "game-" + ident if res_tool.mod_int(ident) is not None else ident.replace(":", "-")
            changes = f"game:{ident}" if res_tool.mod_int(ident) is not None else ident
            write(os.path.join("objects", stem + ".json"), {"format": 1, "changes": changes, **body})
    for key in cells["animations"]:   # animations of a type with no row of its own (one of the game's)
        if (key[0],) not in cells["objects"]:
            cells["objects"][(key[0],)] = {}
            ident = key[0]
            stem = "game-" + ident if res_tool.mod_int(ident) is not None else ident.replace(":", "-")
            changes = f"game:{ident}" if res_tool.mod_int(ident) is not None else ident
            write(os.path.join("objects", stem + ".json"), {"format": 1, "changes": changes, **thing("objects", (ident,), False)})
    for table in ("weapons", "sounds"):
        for key in cells[table]:
            ident = key[0]
            if ident in inside[table]:
                continue
            body = thing(table, key, False)
            if own(table, ident):
                write(os.path.join(table, ident + ".json"), {"format": 1, **body})
            else:
                stem = "game-" + ident if res_tool.mod_int(ident) is not None else ident.replace(":", "-")
                changes = f"game:{ident}" if res_tool.mod_int(ident) is not None else ident
                write(os.path.join(table, stem + ".json"), {"format": 1, "changes": changes, **body})
    # the manifest
    if manifest["file"] == "mod.ini":
        m = {"format": 1}
        for k in ("name", "version", "author", "description"):
            if manifest.get(k):
                m[k] = manifest[k]
        if manifest.get("openlocoland", "").strip(SPACE):
            m["openlocoland"] = manifest["openlocoland"].strip(SPACE)
        # requires=plants >= 1.2: the oldest version taken stays with its mod ("plants >= 1.2", docs/dev/mods.md)
        minimum = manifest.get("minimum", {})
        requires = [r.strip(SPACE) for r in manifest.get("requires", "").split(",") if r.strip(SPACE)]
        if requires:
            m["depends"] = [f"{r} >= {minimum[r]}" if r in minimum else r for r in requires]
        for k in ("optional", "incompatible"):
            ids = [r.strip(SPACE) for r in manifest.get(k, "").split(",") if r.strip(SPACE)]
            if ids:
                m[k] = ids
        if manifest.get("enabled", "").strip(SPACE) == "0":
            m["enabled"] = False
        if len(top_types) > 1:
            m["order"] = top_types
        for k, v in manifest.items():
            if k not in ("name", "version", "author", "description", "requires", "enabled", "file", "order", "notes",
                         "minimum", "openlocoland", "optional", "incompatible"):
                m["x-" + k] = v
        write("mod.json", m)
    else:
        shutil.copyfile(os.path.join(folder, "mod.json"), os.path.join(out, "mod.json"))
        written.append("mod.json (copied)")
    # the rest of the folder
    for root, dirs, files in os.walk(folder):
        rel_root = os.path.relpath(root, folder)
        for f in files:
            rel = os.path.normpath(os.path.join(rel_root, f))
            if rel in TABLE_FILES or rel in ("mod.ini", "mod.json"):
                continue
            if rel == "palette.tsv" and palette_left is not None:
                if palette_left:
                    with open(os.path.join(out, rel), "w", encoding="utf-8", newline="\n") as fh:
                        fh.write("\t".join(read[0]) + "\n" + "".join("\t".join(r) + "\n" for r in palette_left))
                    written.append(rel + " (the rows of no type)")
                continue
            if rel.lower().startswith("lang" + os.sep) and f.lower() == "strings.ini":
                kept = strings_left(os.path.join(root, f), types)
                if kept:
                    os.makedirs(os.path.join(out, rel_root), exist_ok=True)
                    open(os.path.join(out, rel), "w", encoding="utf-8", newline="\n").write(kept)
                    written.append(rel + " (what is not a type's name)")
                continue
            os.makedirs(os.path.join(out, rel_root), exist_ok=True)
            shutil.copy2(os.path.join(root, f), os.path.join(out, rel))
    return written


def strings_left(path, types):
    """A strings.ini without the [Units] names of the mod's types: its other lines, or "" when nothing is left."""
    out, section, keep = [], "", False
    for line in open(path, "rb").read().decode("utf-8", errors="replace").lstrip("﻿").split("\n"):
        t = line.strip(SPACE)
        if t.startswith("["):
            section = t.lower()
            out.append(line.rstrip("\r"))
            continue
        if section == "[units]" and "=" in t and not t.startswith(";") and t.split("=", 1)[0].strip(SPACE) in types:
            continue
        out.append(line.rstrip("\r"))
        keep = keep or (t != "" and not t.startswith(";"))
    return "\n".join(out).rstrip("\n") + "\n" if keep else ""


def to_tables(folder, out, res_path=None):
    """Writes the tables form of the mod in `folder` (its JSON files as rows) to `out`; returns what it wrote."""
    if os.path.exists(out):
        raise DataError(f"{out} exists - give a new folder")
    mod = os.path.basename(os.path.abspath(folder))
    manifest, bad = res_tool.manifest_of(folder)
    if bad:
        raise DataError(bad)
    requires = [r.strip(SPACE) for r in manifest.get("requires", "").split(",") if r.strip(SPACE)]
    st = res_tool.ModState(open(res_path, "rb").read()) if res_path else None
    if st is not None:
        st.ids = {t: {} for t in st.ids}
    notes, slips = {}, []
    parts, palette, names = res_tool.json_parts(folder, mod, requires, st, manifest["order"], notes,
                                                tables=res_tool.mod_parts(folder, slips), slips=slips)
    refuse_slips(slips)
    written = []
    os.makedirs(out)
    tables = {}
    for table, fname, columns, rows, where in res_tool.mod_parts(folder) + parts:
        t = tables.setdefault(table, [])
        above = comments(os.path.join(folder, fname)) if fname.endswith(".tsv") else {}
        for i, (n, row) in enumerate(rows):
            given = where[i] if where is not None else {}
            key = tuple(row[k] for k in MOD_KEYS[table])
            note = notes.get(("animations", key[0], key[1])) if table == "animations" else notes.get((table, key[0]))
            t.append(({c: row[c] for c in columns if c in MOD_KEYS[table] or row[c] != "" or c in given},
                      note if n is None else above.get(n)))
    for table in res_tool.MOD_TABLES:
        if table not in tables:
            continue
        used = [c for c in COLUMNS[table] if any(c in r for r, _ in tables[table])]
        lines = ["\t".join(used)]
        for r, note in tables[table]:
            for part in textwrap.wrap(note or "", 112):
                lines.append("# " + part)
            lines.append("\t".join(r.get(c, "") for c in used))
        with open(os.path.join(out, table + ".tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("\n".join(lines) + "\n")
        written.append(table + ".tsv")
    rows = []
    path = os.path.join(folder, "palette.tsv")
    read = res_tool.read_tsv_rows(path) if os.path.isfile(path) else None
    if read:
        rows = [dict(zip(read[0], r)) for _, r in read[1]]
    rows += [{"nvid": i, "group": g, "army": str(a)} for i, g, a in palette]
    if rows:
        with open(os.path.join(out, "palette.tsv"), "w", encoding="utf-8", newline="\n") as f:
            f.write("nvid\tgroup\tarmy\n" + "".join(f"{r.get('nvid', '')}\t{r.get('group', '')}\t{r.get('army', '')}\n" for r in rows))
        written.append("palette.tsv")
    by_code = {}
    for ident, code, text in names:
        by_code.setdefault(code, []).append(f"{ident}={text}")
    for code, entries in by_code.items():
        p = os.path.join(folder, "lang", code, "strings.ini")
        old = open(p, "rb").read().decode("utf-8", errors="replace").lstrip("﻿") if os.path.isfile(p) else ""
        text = old.rstrip("\r\n") + ("\n" if old else "") + "[Units]\n" + "\n".join(entries) + "\n"
        os.makedirs(os.path.join(out, "lang", code), exist_ok=True)
        open(os.path.join(out, "lang", code, "strings.ini"), "w", encoding="utf-8", newline="\n").write(text)
        written.append(f"lang\\{code}\\strings.ini")
    if manifest["file"] == "mod.json":
        lines = ["[mod]"] + [f"{k}={manifest[k]}" for k in ("name", "version", "author", "description") if manifest.get(k)]
        minimum = manifest.get("minimum", {})
        requires = [r.strip(SPACE) for r in manifest.get("requires", "").split(",") if r.strip(SPACE)]
        if requires:   # "plants >= 1.2" keeps its version (requires=plants >= 1.2)
            lines.append("requires=" + ", ".join(f"{r} >= {minimum[r]}" if r in minimum else r for r in requires))
        lines += [f"{k}={manifest[k]}" for k in ("optional", "incompatible", "openlocoland") if manifest.get(k)]
        if manifest.get("enabled") == "0":
            lines.append("enabled=0")
        open(os.path.join(out, "mod.ini"), "w", encoding="utf-8", newline="\n").write("\n".join(lines) + "\n")
        written.append("mod.ini")
    for root, dirs, files in os.walk(folder):
        rel_root = os.path.relpath(root, folder)
        for f in files:
            rel = os.path.normpath(os.path.join(rel_root, f))
            top = rel.split(os.sep)[0]
            if rel in ("mod.json", "mod.ini", "palette.tsv") or rel in RT_FILES or rel in {t + ".tsv" for t in tables} or \
                    (top in ("objects", "weapons", "sounds") and f.lower().endswith(".json")) or \
                    (rel.lower().startswith("lang" + os.sep) and f.lower() == "strings.ini" and
                     os.path.basename(rel_root) in by_code):
                continue
            os.makedirs(os.path.join(out, rel_root), exist_ok=True)
            shutil.copy2(os.path.join(root, f), os.path.join(out, rel))
    return written


def main(argv):
    if len(argv) not in (3, 4) or argv[0] not in ("to-json", "to-tables") or (argv[0] == "to-json" and len(argv) != 3):
        sys.exit(__doc__.split("\n\n")[1])
    try:
        written = to_json(argv[1], argv[2]) if argv[0] == "to-json" else to_tables(*argv[1:])
    except DataError as e:
        sys.exit(f"error: {e}")
    print("\n".join(written))


if __name__ == "__main__":
    main(sys.argv[1:])
