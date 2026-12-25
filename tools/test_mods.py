r"""Differential test of the mods' merge: LocoFix's C++ (src/LocoFix/mods_merge.h) against
tools/res_tool.py's `mods`, so the two do not drift apart.

    python tools\test_mods.py [<objects.res>] [--restool-sample <folder RESTool's Unpack wrote for that objects.res>]
                              [--round-trip <a mod folder>] ...

Builds tools\test_mods.cpp (which includes mods_merge.h) with MSVC into build\tests, writes the cases
below as mods folders into build\tests\mods (good mods, conflicts, errors, names and requires=, the
number table kept from an earlier merge, a full pool, a mod's own files, odd values) and the example
mods of examples\mods, merges each case with both on top of objects.res (default:
build\game\objects.res, a game build.py made) and compares the report lines, the object types each mod
added with their numbers, the number table and the bytes written. Mods in RESTool's files (RT_CASES,
restool_cases): the same, the game's own data written as those files and read back, the whole game as such
a mod, each example mod in that form. Sizes a new type leaves out, measured from its picture (SIZE_CASES): the
report word for word and the sizes in the merged file. nDir below 1 (NDIR_CASES): the report word for word, nDir and
STAND in the merged file. What a mod gives that does nothing (WARN_CASES): the report word for word. Mods of JSON
files (JSON_CASES): the report, the things' palette rows and names, the values. Each example mod (and each mod given
with --round-trip) written as JSON files and back as tables by mod_convert.py: the same merged file. Exits with 1 on a difference or when a case's report is not the one
expected.
"""
import json
import os
import shutil
import stat
import struct
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT_DIR = os.path.join(REPO, "build", "tests")
TEST_EXE = os.path.join(OUT_DIR, "test_mods.exe")
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402
import mod_convert  # noqa: E402
import mod_fields  # noqa: E402
import res_tool  # noqa: E402

INI = "[mod]\nname={0}\nversion=1.0\nauthor=test\n"
OBJ_HEAD = "nvid\tname\tspriteType\tspriteClass\tflags\tmoveMask\tsizeX\tsizeY\tsizeZ\tmaxHp\tweaponIndex\tnDir\timageFile\n"


def mod(name, requires="", **files):
    """A mod folder's files: mod.ini (unless given) and the files named (dots as __: objects__tsv)."""
    out = {"mod.ini": INI.format(name) + (f"requires={requires}\n" if requires else "")}
    out.update({k.replace("__", "."): v for k, v in files.items()})
    return out


def no_picture_link(linked):
    """The warning for a new type with no picture that links another (change 558)."""
    return ("it has no picture (imageFile) - the game makes no object of it, so what it links (" + linked +
            ") is never made either; give it a picture or a base that has one (\"base\": \"game:583\")")


def same_names(name, other, things, first, obj=None):
    """The warning on mod `name` whose new things `things` have the names of mod `other`'s (mods_merge.h apply_mod):
    `first` the first of them, `obj` the first object type (default: `first`, None given as "")."""
    obj = first if obj is None else obj
    line = (f"warning: {name}: {things} - the mod {other} has the same name{'s' if ', ' in things else ''}: both mods' things "
            f"are in the game, each named by its mod ({other}:{first} and {name}:{first})")
    if obj:
        line += (f"; a map's script's GetModVid(\"{obj}\") without the mod's name finds neither (0) - write GetModVid(\"{other}:{obj}\") "
                 f"or GetModVid(\"{name}:{obj}\")")
    return line


def mortar(name="mortar", weapon="26"):
    return OBJ_HEAD + f"{name}\tmortar\t0x4\tUNIT\t0x40\t0x17\t10\t10\t20\t40\t{weapon}\t1\tvid\\258.vid\n"


FULL_POOL = "".join(f"other:thing{n}\t{n}\n" for n in range(res_tool.POOL_FIRST, res_tool.POOL_LAST + 1))

# case -> ({folder: {file: text or bytes}}, {folder: the start of its report line}, numbers.tsv before or None)
CASES = {
    "one": ({"a": mod("A", objects__tsv=mortar(),
                      animations__tsv="nvid\tanim\tframes\tchildZ\tchildNvid\nmortar\tFIGHT\t7\t25\t342\nmortar\tSTAND\t1\t\t\n")},
            {"a": "on - 1 new objects, 0 new weapons, 0 new sounds, 16 values"}, None),
    "same-value": ({"a": mod("A", objects__tsv="nvid\tmaxHp\n258\t50\n"),
                    "b": mod("B", objects__tsv="nvid\tmaxHp\n258\t50\n"),
                    "c": mod("C", objects__tsv="nvid\tmaxHp\n258\t0x32\n")},
                   {"a": "on", "b": "on", "c": "on"}, None),
    "field-conflict": ({"a": mod("A", objects__tsv="nvid\tmaxHp\n258\t50\n"),
                        "b": mod("B", objects__tsv="nvid\tspeed\tmaxHp\n258\t5\t60\n"),
                        "c": mod("C", objects__tsv="nvid\tspeed\n258\t5\n")},
                       {"a": "on", "b": "not loaded - conflict with a: objects 258 maxHp", "c": "on"}, None),
    "same-names": ({"a": mod("A", objects__tsv=mortar()), "b": mod("B", objects__tsv=mortar())},
                   {"a": "on - 1 new objects", "b": "on - 1 new objects"}, None),
    "anim-conflict": ({"a": mod("A", animations__tsv="nvid\tanim\tframes\n258\tFIGHT\t3\n"),
                       "b": mod("B", animations__tsv="nvid\tanim\tframes\n258\tANI_FIGHT\t4\n"),
                       "c": mod("C", animations__tsv="nvid\tanim\tframes\n258\t8\t3\n")},
                      {"a": "on", "b": "not loaded - conflict with a: animations 258 FIGHT frames", "c": "on"}, None),
    "requires": ({"z-base": mod("Base", objects__tsv=mortar(), weapons__tsv="index\tkind\tbattleRange\ngun\t4\t300\n"),
                  "a-user": mod("User", requires="z-base",
                                objects__tsv=OBJ_HEAD.replace("\tweaponIndex", "\tlinkNvid\tweaponIndex") +
                                "car\tcar\t0x4\tENGINE\t0x40\t0x8\t48\t32\t20\t50\tz-base:mortar\tz-base:gun\t32\tvid\\015wheel.vid\n" +
                                "z-base:mortar\t\t\t\t\t\t\t\t\t99\t\t\t\n"),
                  "b-change": mod("Change", requires="z-base", objects__tsv="nvid\tmaxHp\nz-base:mortar\t98\n"),
                  "c-norequire": mod("No", objects__tsv="nvid\tlinkNvid\n258\tz-base:mortar\n")},
                 {"z-base": "on - 1 new objects, 1 new weapons", "a-user": "on - 1 new objects",
                  "b-change": "not loaded - conflict with a-user: objects z-base:mortar maxHp",
                  "c-norequire": "not loaded - objects.tsv:2: linkNvid 'z-base:mortar': names z-base:mortar, but z-base is not in requires="},
                 None),
    "requires-missing": ({"a": mod("A", requires="nothere", objects__tsv=mortar()),
                          "b": mod("B", objects__tsv="nvid\tmaxHp\nfoo:bar\t1\n"),
                          "c": mod("C", requires="b", objects__tsv=mortar()),
                          "d": mod("D", requires="e"), "e": mod("E", requires="d")},
                         {"a": "not loaded - needs the mod nothere, which is not in the mods folder",
                          "b": "not loaded - objects.tsv:2: names foo:bar, but foo is not in requires=",
                          "c": "not loaded - needs the mod b, which is not loaded",
                          "d": "not loaded - its requires= go round in a circle (e)",
                          "e": "not loaded - its requires= go round in a circle (d)"}, None),
    # building on other mods as Factorio and RimWorld modders expect (docs/dev/mods.md "Several mods together"): an
    # optional mod comes first when it is there (and nothing fails when it is not; two that name each other both load),
    # a mod that does not work with another one, the oldest version of a mod it requires
    "depends-optional": ({"a-user": mod("User", objects__tsv=mortar("car")) | {"mod.ini": INI.format("User") + "optional=z-lib, nothere\n"},
                          "z-lib": mod("Lib", objects__tsv=mortar()),
                          "c-cyc": {"mod.ini": INI.format("C") + "optional=d-cyc\n"},
                          "d-cyc": {"mod.ini": INI.format("D") + "optional=c-cyc\n"},
                          "e-json": {"mod.json": '{"format": 1, "optional": ["z-lib"], "incompatible": []}'}},
                         {"a-user": "on", "z-lib": "on", "c-cyc": "on", "d-cyc": "on", "e-json": "on"}, None),
    "depends-incompatible": ({"a": {"mod.ini": INI.format("A") + "incompatible=b\n"}, "b": mod("B"),
                              "c": {"mod.ini": INI.format("C") + "incompatible=zz\n"},
                              "d": {"mod.json": '{"format": 1, "incompatible": ["c"]}'},
                              "e": {"mod.json": '{"format": 1, "incompatible": ["no such/mod"]}'}},
                             {"a": "on", "b": "not loaded - a, which is loaded, does not work with it (a's incompatible list)",
                              "c": "on", "d": "not loaded - it does not work with c, which is loaded (its incompatible list)",
                              "e": "not loaded - mod.json: incompatible: 'no such/mod' is not a mod's id (letters a-z, digits, - and _)"},
                             None),
    "depends-version": ({"lib": mod("Lib"), "new": mod("New", requires="lib >= 1.2"), "ok": mod("Ok", requires="lib >= 0.9, "),
                         "same": mod("Same", requires="lib>=1.0"),
                         "jv": {"mod.json": '{"format": 1, "depends": ["lib >= x"]}'},
                         "jok": {"mod.json": '{"format": 1, "depends": ["lib >= 1"]}'},
                         "bad": mod("Bad", requires="lib >= 1.x")},
                        {"lib": "on", "new": "not loaded - needs the mod lib 1.2 or newer, and its copy is 1.0", "ok": "on",
                         "same": "on", "jv": "not loaded - mod.json: depends: 'lib >= x': a version is numbers with dots (1.2)",
                         "jok": "on", "bad": "not loaded - mod.ini: requires: 'lib >= 1.x': a version is numbers with dots (1.2)"},
                        None),
    "numbered-mod-object": ({"a": mod("A", objects__tsv=mortar()), "b": mod("B", objects__tsv="nvid\tmaxHp\n1300\t5\n"),
                             "c": mod("C", objects__tsv="nvid\tmaxHp\n9abc\t5\n"),
                             "d": mod("D", objects__tsv=mortar().replace("vid\\258.vid", "x") + "e\t\t\t\t\t\t\t\t\t\t\t\t\n" +
                                      "nvid\tlinkNvid\n")},
                            {"a": "on", "b": "not loaded - objects.tsv:2: no object 1300 in the game",
                             "c": "not loaded - objects.tsv:2: nvid '9abc' is not a number nor a name", "d": "on"}, None),
    "own-references": ({"a": mod("A", objects__tsv=OBJ_HEAD.replace("\tweaponIndex", "\tlinkNvid\tweaponIndex") +
                                 "car\tcar\t0x4\tENGINE\t0x40\t0x8\t48\t32\t20\t50\tgun\tcarw\t32\tvid\\015wheel.vid\n" +
                                 "gun\tgun\t0x400\tOBJECT\t0\t0xf\t48\t42\t30\t150\t0\tgunw\t32\tvid\\026.vid\n",
                                 weapons__tsv="index\tkind\treloadTime\ncarw\t0\t0\ngunw\t4\t6000\n26\t\t9000\n",
                                 sounds__tsv="index\tparam\tfile1\nboom\t3\twav\\boom.wav\n",
                                 animations__tsv="nvid\tanim\tframes\tsfx\tchildNvid\ngun\tFIGHT\t6\tboom\t342\ncar\tDEATH\t0\t20\tgun\n",
                                 **{"wav/boom.wav": b"RIFF"}),
                        "b": mod("B", objects__tsv="nvid\tlinkNvid\n258\tnothing\n"),
                        "c": mod("C", weapons__tsv="index\tkind\n55\t4\n")},
                       {"a": "on - 2 new objects, 2 new weapons, 1 new sounds",
                        "b": "not loaded - objects.tsv:2: linkNvid 'nothing': no object nothing in this mod",
                        "c": "not loaded - weapons.tsv:2: no weapon 55 in the game"}, None),
    "numbers-kept": ({"a": mod("A", objects__tsv=mortar() + mortar("cannon").split("\n", 1)[1]),
                      "b": mod("B", objects__tsv=mortar())},
                     {"a": "on - 2 new objects", "b": "on - 1 new objects"},
                     "# an earlier merge\na:cannon\t1500\ngone:thing\t1300\nb:mortar\t1301\nbad line\nx:y\t99\n"),
    "pool-full": ({"a": mod("A", objects__tsv=mortar())},
                  {"a": "not loaded - no free object number for a:mortar (the numbers 1300-2047 are all taken)"}, FULL_POOL),
    "bad-value": ({"a": mod("A", objects__tsv="nvid\tmaxHp\n258\tabc\n"),
                   "b": mod("B", objects__tsv="nvid\tsizeX\n258\t1,5\n"),
                   "c": mod("C", objects__tsv="nvid\tmaxHp\n258\t0x1ffffffff\n"),
                   "d": mod("D", objects__tsv="nvid\tspriteClass\n258\tTRAIN\n"),
                   "e": mod("E", objects__tsv="nvid\tunknown_54\n258\t00ff\n"),
                   "f": mod("F", objects__tsv="nvid\tsizeX\n258\t1_0\n"),
                   "g": mod("G", objects__tsv="nvid\tsizeX\n258\t1e39\n")},
                  {"a": "not loaded - objects.tsv:2: maxHp 'abc': not a number",
                   "b": "not loaded - objects.tsv:2: sizeX '1,5': not a number",
                   "c": "not loaded - objects.tsv:2: maxHp '0x1ffffffff': does not fit in 32 bits",
                   "d": "not loaded - objects.tsv:2: spriteClass 'TRAIN': not a class",
                   "e": "not loaded - objects.tsv:2: unknown_54 '00ff': needs 28 bytes in hex",
                   "f": "not loaded - objects.tsv:2: sizeX '1_0': not a number",
                   "g": "not loaded - objects.tsv:2: sizeX '1e39': too big for a float"}, None),
    "values": ({"a": mod("A", objects__tsv="nvid\tsizeX\tsizeY\tsizeZ\tspriteClass\tflags\trotateTime\tunknown_54\tgammaR\n"
                                           "258\t1e2\t0x3f800000\t-0\tunit\t64\t 2.5 \t" + "01" * 28 + "\t-255\n"
                                           "259\t+3\t.5\t-1.25\t5\t-0x10\t1e-45\t" + "00 " * 28 + "\t\n")},
               {"a": "on - 0 new objects, 0 new weapons, 0 new sounds, 15 values"}, None),
    "bit-names": ({"a": mod("A", objects__tsv="nvid\tspriteType\tspriteClass\tflags\n"
                                              "258\tunit|sprite\tB_UNIT\tOWN_COLOURS | 0x2000\n"
                                              "259\t4\tUNIT\t0x40\n"
                                              "260\tU_Terrain\tB_Engine\t0\n"
                                              "261\tU_RailWay\tB_BuildedTerrain\tP_Gamma|p_alwaystop|0x40000000\n"
                                              "262\t+4\t8\tP_Gamma+P_SkipMapEd + P_AlwaysTop|0x100\n",
                            weapons__tsv="index\tkind\tflags\tbehave\n26\tUNIT|U_Avia\tPUSHABLE\tBeh_Aggressive|active\n"
                                         "27\tU_Unit\tP_Moved|P_AttackAnyArmy\tbeh_random_move\n")},
                  {"a": "on - 0 new objects, 0 new weapons, 0 new sounds, 21 values"}, None),
    "restool-columns": ({"a": mod("A", objects__tsv="NVid\tMaxHP\tProperty\tSpriteClass\n258\t7\tP_Map|P_Gamma\tB_Unit\n",
                                  animations__tsv="NVid\tanim\tNoFrame\tSFX\n258\tFIGHT\t4\t52\n",
                                  weapons__tsv="index\tSpriteType\tDefaultBehave\tWeight\n26\tU_Unit\tbeh_active\t12\n"),
                         "b": mod("B", objects__tsv="nvid\tmaxHp\tMaxHP\n258\t5\t6\n")},
                        {"a": "on - 0 new objects, 0 new weapons, 0 new sounds, 8 values",
                         "b": "not loaded - objects.tsv: the column maxHp twice"}, None),
    "bad-names": ({"a": mod("A", objects__tsv="nvid\tspriteType\n258\tUNIT|TRAIN\n"),
                   "b": mod("B", weapons__tsv="index\tbehave\n26\tCALM\n"),
                   "c": mod("C", objects__tsv="nvid\tflags\n258\tHIDE|0x1ffffffff\n")},
                  {"a": "not loaded - objects.tsv:2: spriteType 'UNIT|TRAIN': 'TRAIN' is not a sprite type (U_Terrain, U_Object, "
                        "U_Unit, U_Avia, U_Menu, U_RailWay, U_Region, U_TACTIC, U_Cannon, U_Sprite) nor a number",
                   "b": "not loaded - weapons.tsv:2: behave 'CALM': 'CALM' is not a behaviour (beh_aggressive, beh_active, "
                        "beh_careful, BEH_HAUNT, BEH_BIGFIRE) nor a number",
                   "c": "not loaded - objects.tsv:2: flags 'HIDE|0x1ffffffff': does not fit in 32 bits"}, None),
    "bad-column": ({"b": mod("B", objects__tsv="maxHp\n5\n"),
                    "c": mod("C", animations__tsv="nvid\tframes\n258\t5\n")},
                   {"b": "not loaded - objects.tsv: the key column nvid is missing",
                    "c": "not loaded - animations.tsv: the key column anim is missing"}, None),
    "too-many-cells": ({"a": mod("A", objects__tsv="nvid\tmaxHp\n258\t5\t6\n")},
                       {"a": "not loaded - objects.tsv:2: 3 cells, 2 columns"}, None),
    "switches": ({"a": {"mod.ini": "[mod]\nname=A\nenabled=0\n", "objects.tsv": "nvid\tmaxHp\n258\t5\n"},
                  "my mod": mod("Spaces", objects__tsv="nvid\tmaxHp\n258\t5\n"),
                  "_hidden": mod("Hidden", objects__tsv="nvid\tmaxHp\n258\t5\n"),
                  "no-ini": {"objects.tsv": "nvid\tmaxHp\n258\t5\n"},
                  "z": mod("Z", requires="a", objects__tsv=mortar())},
                 {"a": "off (enabled=0 in its mod.ini)",
                  "my mod": "not loaded - the folder's name may have only letters a-z, digits, - and _",
                  "z": "not loaded - needs the mod a, which is not loaded"}, None),
    "own-files": ({"a": mod("A", objects__tsv=mortar().replace("vid\\258.vid", "vid/own.vid") +
                            "other\tother\t0x4\tUNIT\t0x40\t0x17\t10\t10\t20\t40\t26\t1\tvid\\258.vid\n",
                            sounds__tsv="index\tparam\tfile1\tfile2\nboom\t3\twav\\boom.wav\twav\\001.wav\n",
                            animations__tsv="nvid\tanim\tframes\tsfx\nmortar\tFIGHT\t1\tboom\n",
                            **{"vid/own.vid": b"RES not a real picture", "wav/boom.wav": b"RIFF"})},
                  {"a": "on - 2 new objects, 0 new weapons, 1 new sounds"}, None),
    "constants": ({"a": mod("A", constants__tsv="index\tvalue\n2\t200\n"),
                   "b": mod("B", constants__tsv="index\tvalue\n2\t300\n"),
                   "c": mod("C", constants__tsv="index\tvalue\n26\t1\n")},
                  {"a": "on", "b": "not loaded - conflict with a: constants 2 value",
                   "c": "not loaded - constants.tsv:2: no constant 26 (0-25)"}, None),
    "names": ({"a": mod("A", objects__tsv="nvid\tname\n258\tмортира\n"),
               "b": mod("B", objects__tsv="nvid\tname\n259\tmoździerz\n")},
              {"a": "on", "b": "not loaded - objects.tsv:2: name 'moździerz': a letter the game's code page"}, None),
    "file-forms": ({"a": {"mod.ini": "﻿[mod]\r\nname=A\r\n", "Objects.TSV": "﻿# comment\r\nnvid\tmaxHp\r\n\r\n258\t7\r\n"}},
                   {"a": "on - 0 new objects, 0 new weapons, 0 new sounds, 1 values"}, None),
    "anim-names": ({"a": mod("A", animations__tsv="nvid\tanim\tframes\n258\tani_hit\t1\n259\tCLASH\t1\n260\tDEATH2\t1\n")},
                   {"a": "on - 0 new objects, 0 new weapons, 0 new sounds, 3 values"}, None),
    "bad-anim": ({"a": mod("A", animations__tsv="nvid\tanim\tframes\n258\tJUMP\t1\n"),
                  "b": mod("B", animations__tsv="nvid\tanim\tframes\n1700\tSTAND\t1\n")},
                 {"a": "not loaded - animations.tsv:2: animation is 0-16 or one of STAND, STOP_MOVE, GO, START_MOVE, L_ROTATE, "
                       "R_ROTATE, OPEN, CLOSE, FIGHT, SALUT, STAND_OPEN, LOAD, UNLOAD, WOUND, BIRTH, DEATH, DEATH2, BUILD, HIT, "
                       "LINK, LAZY, CLASH",
                  "b": "not loaded - animations.tsv:2: no object 1700 in the game"}, None),
}


def sprite(looks, flags=0xd, width=40, height=80, empty_runs=False):
    """A sprite .vid's bytes for the sizes' cases (not a picture of the game): a frame per look, each a block of
    `w` x `h` drawn pixels standing on the middle row of the box (the object's place), x from 4, its pixels' height half
    their rows above the middle (with flags 0xd; 0x9 has no heights). Measured: the width w, the tallest pixel h // 2,
    or without heights h (the rows above the middle). With `empty_runs` each row also has runs of 0 pixels, as some
    exporters write them (engine.md "A run of no pixels"): its skip of 4 as (1, 0) (3, w), and one more to the width at
    its end - the same picture."""
    foot = height // 2
    frames = []
    for w, h in looks:
        rec = struct.pack("<hhh", 0, foot - h, h + 1)   # no shadow points, the first row, the rows
        for y in range(foot - h, foot + 1):
            rec += (bytes([1, 0, 3, w]) if empty_runs else bytes([4, w])) + \
                (b"".join(struct.pack("<H", 1024 + 8 * ((foot - y) // 2)) for _ in range(w)) if flags & 4 else b"")
            rec += bytes([7]) * w + (bytes([width - 4 - w, 0]) if empty_runs and width > 4 + w else b"") + b"\0\0"
        frames.append(struct.pack("<I", len(rec)) + rec)
    head = struct.pack("<HHhhh", flags, 71, len(frames), width, height)
    return res_tool.write_chunks([(b"HEAD", 0x80000000, 0, [head]), (b"PAL ", 0x80000000, 0, [bytes(768)]),
                                  (b"DATA", 0x80000000, 0, frames)], b"VID ")


# A mod's new types without sizes (docs/dev/mods.md "Sizes from the picture"): case -> (its mods, the report lines
# expected, {type: (sizeX, sizeY, sizeZ) in the merged file}); the game's types named by number
DASHES_B = b";" + b"-" * 25
SIZE_HEAD = "nvid\tspriteType\tspriteClass\tflags\tsizeX\tsizeY\tsizeZ\tnDir\timageFile\n"
SIZE_LOOKS = [(10, 20), (30, 60), (20, 40), (50, 30), (40, 10)]   # widths 10-50: the lower median 30; heights 20-60: 30
SIZE_CASES = {
    "sizes": ({"a": mod("A", objects__tsv=SIZE_HEAD +
                        "kept\t2\tOBJECT\t1\t384\t384\t384\t5\tvid\\tree.vid\n"     # given: kept
                        "empty\t2\tOBJECT\t1\t\t\t\t5\tvid\\tree.vid\n"             # all three measured
                        "minus\t2\tOBJECT\t1\t-1\t-1.0\t-1\t5\tvid/tree.vid\n"      # -1 the same as empty
                        "one\t2\tOBJECT\t1\t0\t-1\t\t5\tvid\\tree.vid\n"            # sizeX 0 given, the others measured
                        "steps\t2\tOBJECT\t1\t\t\t\t3\tvid\\tree.vid\n"             # STAND 2: the looks are frames 0, 2, 4
                        "flat\t2\tOBJECT\t1\t\t\t\t5\tvid\\flat.vid\n"              # no heights: sizeZ the rows above
                        "runs\t2\tOBJECT\t1\t\t\t\t5\tvid\\runs.vid\n"              # runs of 0 pixels: the same as tree
                        "game\t2\tOBJECT\t1\t\t\t\t1\tvid\\258.vid\n"               # the game's picture
                        "lost\t2\tOBJECT\t1\t\t\t\t1\tvid\\nothing.vid\n"           # no such file
                        "junk\t2\tOBJECT\t1\t\t\t\t1\tvid\\junk.vid\n"              # not a picture
                        "nopic\t2\tOBJECT\t1\t\t\t9\t1\t\n"                         # no picture at all
                        "258\t\t\t\t\t\t\t\t\n"                                     # a game's type: an empty cell no change
                        "259\t\t\t\t-1\t\t\t\t\n",                                  # ... and -1 written as it is
                        animations__tsv="nvid\tanim\tframes\nsteps\tSTAND\t2\n",
                        **{"vid/tree.vid": sprite(SIZE_LOOKS), "vid/flat.vid": sprite(SIZE_LOOKS, 0x9),
                           "vid/runs.vid": sprite(SIZE_LOOKS, empty_runs=True),
                           "vid/junk.vid": b"RES not a picture"})},
              ["a: on - 11 new objects, 0 new weapons, 0 new sounds, 61 values - no animation rows, so STAND 1 (a frame a direction): "
               "empty, flat, game, junk, kept, lost, minus, nopic, one, runs",
               "a:empty: sizes 30 20 15 from its picture vid\\tree.vid",
               "a:flat: sizes 30 20 30 from its picture vid\\flat.vid (no heights of its pixels: sizeZ is how far it reaches above "
               "its middle)",
               "a:game: sizes 22 15 28 from the game's picture vid\\258.vid",
               "a:junk: sizes 30 20 30 (a bush's) - its picture vid\\junk.vid cannot be measured: not a picture file",
               "a:lost: sizes 30 20 30 (a bush's) - its picture vid\\nothing.vid cannot be measured: no such file",
               "a:minus: sizes 30 20 15 from its picture vid\\tree.vid",
               "a:nopic: sizeX 30, sizeY 20 (a bush's) - it names no picture (imageFile)",
               "a:one: sizeY 20, sizeZ 15 from its picture vid\\tree.vid",
               "a:runs: sizes 30 20 15 from its picture vid\\runs.vid",
               "a:steps: sizes 20 13 10 from its picture vid\\tree.vid"],
              {"kept": (384, 384, 384), "empty": (30, 20, 15), "minus": (30, 20, 15), "one": (0, 20, 15), "steps": (20, 13, 10),
               "flat": (30, 20, 30), "runs": (30, 20, 15), "game": (22, 15, 28), "lost": (30, 20, 30), "junk": (30, 20, 30), "nopic": (30, 20, 9),
               "258": (10, 10, 20), "259": (-1, None, None)}),
    "sizes-restool": ({"r": mod("R", OBJ__ini=b"".join(l + b"\r\n" for l in [
                          DASHES_B, b"NVid=tree", b"SpriteClass=B_Object", b"SizeXYZ=", b"NoDir=5", b"VidName=vid\\tree.vid",
                          DASHES_B, b"NVid=part", b"SizeXYZ=-1 47 -1", b"NoDir=5", b"VidName=vid\\tree.vid",
                          DASHES_B, b"NVid=whole", b"SizeXYZ=71 47 80", b"NoDir=5", b"VidName=vid\\tree.vid",
                          DASHES_B, b"NVid=258", b"SizeXYZ=", b"MaxHP=41"]),
                                  **{"vid/tree.vid": sprite(SIZE_LOOKS)})},
                      ["r: on - 3 new objects, 0 new weapons, 0 new sounds, 12 values - no animation rows, so STAND 1 (a frame a "
                       "direction): part, tree, whole",
                       "r:part: sizeX 30, sizeZ 15 from its picture vid\\tree.vid",
                       "r:tree: sizes 30 20 15 from its picture vid\\tree.vid"],
                      {"tree": (30, 20, 15), "part": (30, 47, 15), "whole": (71, 47, 80), "258": (10, 10, 20)}),
}


# nDir below 1 (BUGS.md F44: the engine divided by it as the game started): case -> (its mods, the report lines expected,
# {type: (nDir, STAND frames) in the merged file}); a mod's own new type takes 1, a type it does not add keeps its own.
# Mod a is written as a modder's test mod was (CRLF, no line end after the last row, a key cell with a space after the
# name in objects.tsv and before it in animations.tsv): its STAND row reaches the type all the same.
NDIR_HEAD = "nvid\tspriteType\tspriteClass\tflags\tsizeX\tsizeY\tsizeZ\tnDir\timageFile\n"
NDIR_CASES = {
    "ndir": ({"a": mod("A", objects__tsv=(NDIR_HEAD +
                                          "zero\t2\tOBJECT\t1\t10\t10\t10\t0\tvid\258.vid\n"
                                          "minus\t2\tOBJECT\t1\t10\t10\t10\t-3\tvid\258.vid\n"
                                          "blank\t2\tOBJECT\t1\t10\t10\t10\t\tvid\258.vid\n"
                                          "five \t2\tOBJECT\t1\t10\t10\t10\t5\tvid\258.vid\n"
                                          "102\t\t\t\t\t\t\t0\t").replace("\n", "\r\n"),
                       animations__tsv="nvid\tanim\tframes\r\n five\tSTAND\t2"),
              "b": mod("B", requires="a", objects__tsv="nvid\tnDir\na:zero\t0\na:five\t-1\n")},
             ["a: on - 4 new objects, 0 new weapons, 0 new sounds, 32 values - no animation rows, so STAND 1 (a frame a "
              "direction): blank, minus, zero",
              "a:zero: nDir 0: one direction taken",
              "a:minus: nDir -3: one direction taken",
              "a:102: nDir 0 in objects.tsv:6 is below 1 - its nDir 8 kept",
              "a:blank: no nDir: one direction taken",
              "b: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values",
              "b:a:zero: nDir 0 in objects.tsv:2 is below 1 - its nDir 1 kept",
              "b:a:five: nDir -1 in objects.tsv:3 is below 1 - its nDir 5 kept"],
             {"a:zero": (1, 1), "a:minus": (1, 1), "a:blank": (1, 1), "a:five": (5, 2), "102": (8, 1)}),
}

# What the game takes in silence but nothing uses (docs/dev/mods.md "Links the report checks"): case -> (its mods, the
# report lines expected word for word). Mod p is written after a modder's plants (To_do 6.12): a weapon named after the
# picture instead of the type, which names weapon 0; numbers that are not the game's; names of the side files that are
# no type of the mod.
WARN_HEAD = "nvid\tspriteType\tspriteClass\tnDir\tsizeX\tsizeY\tsizeZ\tweaponIndex\tlinkNvid\timageFile\n"
WARN_CASES = {
    "dead-links": ({"p": mod("P", objects__tsv=WARN_HEAD +
                             "light_start\t2\tOBJECT\t1\t1\t1\t1\t0\t0\tvid\\258.vid\n"
                             "light_loop\t2\tOBJECT\t1\t1\t1\t1\t0\t1700\tvid\\258.vid\n"
                             "gun\t2\tOBJECT\t1\t1\t1\t1\t99\t0\tvid\\258.vid\n",
                             animations__tsv="nvid\tanim\tframes\tsfx\tchildNvid\nlight_start\tSTAND\t20\t999\tlight_loop\n"
                                             "light_loop\tSTAND\t20\t0\t5000\n",
                             weapons__tsv="index\tlifeTime\nlight_begin\t900\n",
                             sounds__tsv="index\tparam\tfile1\ngun_shot\t50\twav\\001.wav\n",
                             palette__tsv="nvid\tgroup\tarmy\nlight_glow\t-\t0\nlight_start\t-\t0\n",
                             colours__tsv="nvid\tcolours\nlight_loop\town\n",
                             **{"lang/ru/strings.ini": "[Units]\nlight_start=Свет\nlight_strat=Опечатка\n",
                                "icons/gun.png": b"PNG", "icons/gunn.png": b"PNG"}),
                    "q": mod("Q", objects__tsv="nvid\tmaxHp\n258\t5\n")},
                   ["p: on - 3 new objects, 1 new weapons, 1 new sounds, 36 values - no animation rows, so STAND 1 (a frame a "
                    "direction): gun",
                    "p:light_loop: objects.tsv:3: linkNvid 1700: no object 1700 in the game - nothing is linked (a mod's type is "
                    "named, not numbered)",
                    "p:gun: objects.tsv:4: weaponIndex 99: no weapon 99 in the game (0-54; a mod's weapon is named)",
                    "p:light_start STAND: animations.tsv:2: sfx 999: no sound 999 in the game (0-163; a mod's sound is named) - "
                    "nothing is heard",
                    "p:light_loop STAND: animations.tsv:3: childNvid 5000: no object 5000 in the game - nothing is thrown (a mod's "
                    "type is named, not numbered)",
                    "p:light_begin: weapons.tsv:2: no type of this mod takes this weapon (a type takes a weapon by its weaponIndex) "
                    "- its values do nothing; named like it: light_start (weaponIndex 0), light_loop (weaponIndex 0)",
                    "p:gun_shot: sounds.tsv:2: no animation of this mod plays this sound (an animation takes a sound by its sfx) - "
                    "it is never heard",
                    "p:light_glow: palette.tsv:2: no type light_glow in this mod - the row does nothing; named like it: "
                    "light_start, light_loop",
                    "p:light_strat: lang\\ru\\strings.ini:3: no type light_strat in this mod - the name is never shown; named like "
                    "it: light_start",
                    "p:gunn: icons\\gunn.png: no type gunn in this mod - the picture is never shown; named like it: gun",
                    "q: on - 0 new objects, 0 new weapons, 0 new sounds, 1 values"]),
}


# One file per thing (docs/dev/mods.md "One file per thing"): case -> (its mods, the report lines expected word for word,
# the JSON things' palette and name lines expected, OpenLocoland's version given or None). The values are checked by
# json_case_checks.
MJ = '{"format": 1, "name": "%s"}'


def wav(rate, channels, bits):
    """A WAV file's bytes: its RIFF header, fmt chunk and a little silence."""
    import struct as st
    data = bytes(64)
    fmt = st.pack("<HHIIHH", 1, channels, rate, rate * channels * bits // 8, channels * bits // 8, bits)
    return b"RIFF" + st.pack("<I", 4 + 8 + len(fmt) + 8 + len(data)) + b"WAVE" + b"fmt " + st.pack("<I", len(fmt)) + fmt + \
        b"data" + st.pack("<I", len(data)) + data


def jmod(name, manifest=None, **files):
    """A mod folder of JSON files: mod.json (unless given) and the files named (objects/car.json as objects__car)."""
    out = {"mod.json": manifest if manifest is not None else MJ % name}
    out.update({k.replace("__", "/", 1) + ("" if "." in k.split("__")[-1] else ".json"): v for k, v in files.items()})
    return out


# syncWithParent (docs/dev/mods.md "A part in step with its parent"): taken on a part another type links - the mod's
# own, written in place in JSON, one of the game's (26, the gun VID 25 links); a type nobody links gets a line and the
# value does nothing; 0 says nothing; a value that is not a number leaves the mod out
WARN_CASES["in-step"] = ({"s": mod("S", objects__tsv=WARN_HEAD.replace("\timageFile", "\tsyncWithParent\timageFile") +
                          "post\t2\tOBJECT\t1\t1\t1\t1\t0\tpost_light\t\tvid\\258.vid\n"
                          "post_light\t2\tOBJECT\t1\t1\t1\t1\t0\t0\t1\tvid\\258.vid\n"
                          "lone\t2\tOBJECT\t1\t1\t1\t1\t0\t0\t1\tvid\\258.vid\n"
                          "quiet\t2\tOBJECT\t1\t1\t1\t1\t0\tlone\t0\tvid\\258.vid\n"
                          "26\t\t\t\t\t\t\t\t\t1\t\n"),
                 "t": jmod("T", objects__post='{"format": 1, "base": "game:151", "linkNvid": {"base": "game:555", "syncWithParent": 1}}',
                           objects__alone='{"format": 1, "base": "game:555", "syncWithParent": 1}'),
                 "u": mod("U", objects__tsv="nvid\tsyncWithParent\n26\tyes\n")},
                ["s: on - 4 new objects, 0 new weapons, 0 new sounds, 40 values - no animation rows, so STAND 1 (a frame a "
                 "direction): lone, post, post_light, quiet",
                 "s:26: syncWithParent: starts on the frame of the type it is linked on (25); the two stay in step when their pictures change frame at the same pace (LocoFix.log says it for each pair)",
                 "s:post_light: syncWithParent: starts on the frame of the type it is linked on (s:post); the two stay in step when their pictures change frame at the same pace (LocoFix.log says it for each pair)",
                 "s:lone: syncWithParent: starts on the frame of the type it is linked on (s:quiet); the two stay in step when their pictures change frame at the same pace (LocoFix.log says it for each pair)",
                 "t: on - 3 new objects, 0 new weapons, 0 new sounds, 434 values",
                 "t:alone: syncWithParent: no type links it (linkNvid) - it is nobody's part, so the value does nothing",
                 "t:post.link: syncWithParent: starts on the frame of the type it is linked on (t:post); the two stay in step when their pictures change frame at the same pace (LocoFix.log says it for each pair)",
                 same_names("t", "s", "post (an object type)", "post"),
                 "u: not loaded - objects.tsv:2: syncWithParent 'yes': not a number"])
# price (docs/dev/mods.md "In a factory"): a mod's own type in a table and in JSON, one of the game's (25), 0; below 0 the
# build time stays the price; a value that is not a number leaves the mod out
WARN_CASES["price"] = ({"s": mod("S", objects__tsv=WARN_HEAD.replace("\timageFile", "\tprice\timageFile") +
                        "post\t2\tOBJECT\t1\t1\t1\t1\t0\t0\t999\tvid\\258.vid\n"
                        "free\t2\tOBJECT\t1\t1\t1\t1\t0\t0\t0\tvid\\258.vid\n"
                        "wrong\t2\tOBJECT\t1\t1\t1\t1\t0\t0\t-5\tvid\\258.vid\n"
                        "25\t\t\t\t\t\t\t\t\t70\t\n"),
                        "t": jmod("T", objects__car='{"format": 1, "base": "game:151", "price": 500}'),
                        "u": mod("U", objects__tsv="nvid\tprice\n26\tdear\n")},
                       ["s: on - 3 new objects, 0 new weapons, 0 new sounds, 31 values - no animation rows, so STAND 1 (a frame a "
                        "direction): free, post, wrong",
                        "s:25: price: it costs 70 in a factory, however long it takes to build",
                        "s:post: price: it costs 999 in a factory, however long it takes to build",
                        "s:free: price: it costs 0 in a factory, however long it takes to build",
                        "s:wrong: price: -5 is below 0 - it costs its build time in seconds",
                        "t: on - 1 new objects, 0 new weapons, 0 new sounds, 145 values",
                        "t:car: price: it costs 500 in a factory, however long it takes to build",
                        "u: not loaded - objects.tsv:2: price 'dear': not a number"])
# carRole (docs/dev/mods.md "A car's role"): on a car of the mod's own, on one of the game's, on a thing that is no car;
# 0 says nothing; two roles at once, a role there is not and a number that is none leave the mod out
WARN_CASES["car-role"] = ({"s": jmod("S", objects__shells='{"format": 1, "base": "game:60", "carRole": "ammo"}',
                                     objects__smith='{"format": 1, "base": "game:55", "carRole": "Repair"}',
                                     objects__none='{"format": 1, "base": "game:60", "carRole": 0}',
                                     objects__post='{"format": 1, "base": "game:151", "carRole": "ammo"}',
                                     objects__again='{"format": 1, "base": "s:shells"}'),
                           "t": mod("T", objects__tsv="nvid\tcarRole\n60\trepair\n"),
                           "u": mod("U", objects__tsv="nvid\tcarRole\n55\tammo|repair\n"),
                           "v": mod("V", objects__tsv="nvid\tcarRole\n55\tmedic\n"),
                           "w": mod("W", objects__tsv="nvid\tcarRole\n55\t4\n")},
                          ["s: on - 5 new objects, 0 new weapons, 0 new sounds, 725 values",
                           "s:again: carRole: works as the ammunition car (VID 45)",
                           "s:post: carRole: not a car on the rails (spriteClass B_Engine), so the value does nothing",
                           "s:shells: carRole: works as the ammunition car (VID 45)",
                           "s:smith: carRole: works as the repair car (VID 85)",
                           "t: on - 0 new objects, 0 new weapons, 0 new sounds, 1 values",
                           "t:60: carRole: works as the repair car (VID 85)",
                           "u: not loaded - objects.tsv:2: carRole 'ammo|repair': one role, ammo or repair (0: none)",
                           "v: not loaded - objects.tsv:2: carRole 'medic': 'medic' is not a role (ammo, repair) nor a number",
                           "w: not loaded - objects.tsv:2: carRole '4': one role, ammo or repair (0: none)"])
# bars (docs/dev/mods.md "When a unit's bars are drawn"): always, cursor and never on the mod's own robots, always on a
# creature of its own and on one of the game's; 0 says nothing; two at once, a word there is not and a number that is
# none leave the mod out
WARN_CASES["bars"] = ({"s": jmod("S", objects__boss='{"format": 1, "base": "game:70", "bars": "always"}',
                                 objects__mob='{"format": 1, "base": "game:70", "bars": "Cursor"}',
                                 objects__ghost='{"format": 1, "base": "game:70", "bars": "never"}',
                                 objects__plain='{"format": 1, "base": "game:70", "bars": 0}',
                                 objects__bear='{"format": 1, "base": "game:511", "bars": 1}'),
                       "t": mod("T", objects__tsv="nvid\tbars\n416\talways\n"),
                       "u": mod("U", objects__tsv="nvid\tbars\n416\talways|never\n"),
                       "v": mod("V", objects__tsv="nvid\tbars\n416\tsometimes\n"),
                       "w": mod("W", objects__tsv="nvid\tbars\n416\t3\n")},
                      ["s: on - 5 new objects, 0 new weapons, 0 new sounds, 725 values",
                       "s:bear: bars: always - with the key I and under the cursor",
                       "s:boss: bars: always - with the key I and under the cursor",
                       "s:ghost: bars: never - no bars",
                       "s:mob: bars: cursor - only under the cursor, not with the key I",
                       "t: on - 0 new objects, 0 new weapons, 0 new sounds, 1 values",
                       "t:416: bars: always - with the key I and under the cursor",
                       "u: not loaded - objects.tsv:2: bars 'always|never': one of always, cursor or never (0: as the game decides)",
                       "v: not loaded - objects.tsv:2: bars 'sometimes': 'sometimes' is not a way to draw the bars (always, cursor, "
                       "never) nor a number",
                       "w: not loaded - objects.tsv:2: bars '3': one of always, cursor or never (0: as the game decides)"])
# nextGun (docs/dev/mods.md "More guns on a car"): a car with two more guns written in place, one inside the other; one
# whose list comes back; two cars that name each other; a gun no car leads to; ramHoldFire on a car and on a thing that
# is no car; spreadFire on a gun
WARN_CASES["car-guns"] = ({"s": jmod("S", objects__engine='{"format": 1, "base": "game:5", "ramHoldFire": 1, "nextGun": {"id": "left", '
                                                          '"base": "game:21", "gunRight": -12, "gunAhead": 5, "gunUp": 20, "gunFacing": -90, '
                                                          '"gunArc": 80, "nextGun": {"id": "right", "base": "game:21", "gunRight": 12, "shotsPerShell": 20, "spreadFire": 1}}}',
                                     objects__round='{"format": 1, "base": "game:20", "nextGun": "ring"}',
                                     objects__pair_a='{"format": 1, "base": "game:20", "nextGun": "pair_b"}',
                                     objects__pair_b='{"format": 1, "base": "game:20", "nextGun": "pair_a"}',
                                     objects__ring='{"format": 1, "base": "game:26", "nextGun": "ring"}',
                                     objects__lone='{"format": 1, "base": "game:26", "nextGun": "game:26", "ramHoldFire": 1}')},
                          ["s: on - 8 new objects, 0 new weapons, 0 new sounds, 1169 values",
                           "s:engine: nextGun: more guns on the car: s:left, s:right",
                           "s:engine: ramHoldFire: the guns of its train leave the train it is to ram alone",
                           "s:left: gunAhead, gunRight, gunUp, gunFacing, gunArc: its place on the car whose list of guns names it",
                           "s:right: gunRight: its place on the car whose list of guns names it",
                           "s:right: shotsPerShell: 20 of its shots take one shell of its car's store",
                           "s:right: spreadFire: on a train it leaves the targets of the train's other guns alone while it has another",
                           "s:lone: nextGun: no car's list of guns leads to it, so the value does nothing",
                           "s:lone: ramHoldFire: not a car on the rails (spriteClass B_Engine), so the value does nothing",
                           "s:pair_a: nextGun: more guns on the car: none; s:pair_b is a car itself (spriteClass B_Engine), so the list ends there",
                           "s:pair_b: nextGun: more guns on the car: none; s:pair_a is a car itself (spriteClass B_Engine), so the list ends there",
                           "s:round: nextGun: more guns on the car: s:ring; s:ring is named again, so the list ends there"])
# minTargetHeight (docs/dev/mods.md "Guns that take only fliers and high things"): on a car's own gun, on a gun of nextGun,
# on a gun that stands alone (a fort's, 115; taken as 1000 above it), 0 or less, and on a locomotive, which fires nothing
WARN_CASES["min-target-height"] = ({"s": jmod("S", objects__car='{"format": 1, "base": "game:20", "linkNvid": {"base": "game:21", '
                                                                '"minTargetHeight": 55}, "nextGun": {"id": "flak", "base": "game:21", '
                                                                '"minTargetHeight": 55.5}}',
                                              objects__tower='{"format": 1, "base": "game:115", "minTargetHeight": 5000}',
                                              objects__low='{"format": 1, "base": "game:148", "minTargetHeight": -3}',
                                              objects__loco='{"format": 1, "base": "game:5", "minTargetHeight": 55}')},
                                   ["s: on - 6 new objects, 0 new weapons, 0 new sounds, 870 values",
                                    "s:car: nextGun: more guns on the car: s:flak",
                                    "s:car.link: minTargetHeight: it takes a target that is no flier only 55 px or more above the ground "
                                    "under it, and never a train's car or what rides on one",
                                    "s:flak: minTargetHeight: it takes a target that is no flier only 55.5 px or more above the ground under "
                                    "it, and never a train's car or what rides on one",
                                    "s:loco: minTargetHeight: it does not fire itself (its weapon aims at nothing), so the value does "
                                    "nothing - give it to the type that fires",
                                    "s:low: minTargetHeight: 0 or less, or not a number, so the value does nothing",
                                    "s:tower: minTargetHeight: it takes a target that is no flier only 1000 px or more above the ground "
                                    "under it, and never a train's car or what rides on one (above 1000 is taken as 1000)"])
# nextGun past eight (599): a car whose list names ten guns - the 9th and the 10th are left out, and the guns line says so
WARN_CASES["car-guns-ten"] = ({"s": jmod("S", objects__car='{"format": 1, "base": "game:20", "nextGun": "g01"}',
                                         **{f"objects__g{k:02d}": '{"format": 1, "base": "game:21"%s}' %
                                            (f', "nextGun": "g{k + 1:02d}"' if k < 10 else "") for k in range(1, 11)})},
                              ["s: on - 11 new objects, 0 new weapons, 0 new sounds, 1594 values",
                               "s:car: nextGun: more guns on the car: s:g01, s:g02, s:g03, s:g04, s:g05, s:g06, s:g07, s:g08; "
                               "the list ends at eight - s:g09, s:g10 are left out",
                               "s:g09: nextGun: no car's list of guns leads to it, so the value does nothing"])
# a reference cell's number below 0 or past the int32's 2147483647 (4294967295 is -1 there) refuses the mod - in every
# reference field but childNvid, whose numbers below 0 are the game's own (619)
CASES["reference-below-0"] = ({"a-look": jmod("A", objects__glow='{"format": 1, "base": "game:5", "nightLight": 2, "damagedPicture": -1}'),
                               "b-wrap": mod("B", objects__tsv="nvid\tdamagedPicture\n258\t4294967295\n"),
                               "c-weapon": mod("C", objects__tsv="nvid\tweaponIndex\n258\t-1\n"),
                               "d-link": mod("D", objects__tsv="nvid\tlinkNvid\n258\t-1\n"),
                               "e-gun": mod("E", objects__tsv="nvid\tnextGun\n258\t-2\n"),
                               "f-sfx": mod("F", animations__tsv="nvid\tanim\tsfx\n258\tFIGHT\t-1\n"),
                               "g-child": mod("G", animations__tsv="nvid\tanim\tchildNvid\n258\tFIGHT\t-207\n")},
                              {"a-look": "not loaded - objects\\glow.json: damagedPicture '-1': -1 names no object (a number is 0 to 2147483647)",
                               "b-wrap": "not loaded - objects.tsv:2: damagedPicture '4294967295': 4294967295 names no object",
                               "c-weapon": "not loaded - objects.tsv:2: weaponIndex '-1': -1 names no weapon",
                               "d-link": "not loaded - objects.tsv:2: linkNvid '-1': -1 names no object",
                               "e-gun": "not loaded - objects.tsv:2: nextGun '-2': -2 names no object",
                               "f-sfx": "not loaded - animations.tsv:2: sfx '-1': -1 names no sound",
                               "g-child": "on - 0 new objects, 0 new weapons, 0 new sounds, 1 values"}, None)
# nightLight, damagedPicture, freeShots (docs/dev/mods.md "Lamps at night", "A damaged look")
WARN_CASES["mod-looks"] = ({"s": jmod("S", objects__engine='{"format": 1, "base": "game:5", "damagedPicture": "broken", "nextGun": {"id": "rifle", '
                                                           '"base": "game:21", "gunArc": 60, "freeShots": 1, "nextGun": {"id": "lamp", "base": "game:26", '
                                                           '"nightLight": 1, "gunAhead": 20}}}',
                                      objects__broken='{"format": 1, "base": "game:5"}'),
                            # nightLight 2 (by day too) has its line as 1 has; a value neither 1 nor 2 is named, the light ordinary
                            "t": jmod("T", objects__glow_day='{"format": 1, "base": "game:311", "nightLight": 2}',
                                      objects__glow_odd='{"format": 1, "base": "game:311", "nightLight": 3}')},
                           ["s: on - 4 new objects, 0 new weapons, 0 new sounds, 583 values",
                            "s:engine: nextGun: more guns on the car: s:rifle, s:lamp",
                            "s:engine: damagedPicture: drawn as s:broken while it has half its life or less",
                            "s:rifle: gunArc: its place on the car whose list of guns names it",
                            "s:rifle: freeShots: it takes no shells from its car's store",
                            "s:lamp: gunAhead: its place on the car whose list of guns names it",
                            "s:lamp: nightLight: 1: it belongs to the dark (a light gives back what the night took, a picture is seen "
                            "while the street lamps are lit)",
                            "t: on - 2 new objects, 0 new weapons, 0 new sounds, 290 values",
                            "t:glow_day: nightLight: 2: an ordinary light by day that gives back what the night took "
                            "(a picture: always seen)",
                            "t:glow_odd: nightLight: 3 is neither 1 (by night only) nor 2 (an ordinary light by day, more by night), "
                            "so it is drawn as without the field"])
# nightLight's values in a JSON file: true is 1, false no field (silent), 1 and 2 named, 3 named as drawn without the
# field; "x" is no number
WARN_CASES["night-values"] = ({"s": jmod("S", objects__n_true='{"format": 1, "base": "game:311", "nightLight": true}',
                                         objects__n_false='{"format": 1, "base": "game:311", "nightLight": false}',
                                         objects__n_one='{"format": 1, "base": "game:311", "nightLight": 1}',
                                         objects__n_two='{"format": 1, "base": "game:311", "nightLight": 2}',
                                         objects__n_three='{"format": 1, "base": "game:311", "nightLight": 3}'),
                               "t": jmod("T", objects__n_x='{"format": 1, "base": "game:311", "nightLight": "x"}')},
                              ["s: on - 5 new objects, 0 new weapons, 0 new sounds, 725 values",
                               "s:n_one: nightLight: 1: it belongs to the dark (a light gives back what the night took, a picture is seen "
                               "while the street lamps are lit)",
                               "s:n_three: nightLight: 3 is neither 1 (by night only) nor 2 (an ordinary light by day, more by night), "
                               "so it is drawn as without the field",
                               "s:n_true: nightLight: 1: it belongs to the dark (a light gives back what the night took, a picture is seen "
                               "while the street lamps are lit)",
                               "s:n_two: nightLight: 2: an ordinary light by day that gives back what the night took (a picture: always seen)",
                               "t: not loaded - objects\\n_x.json: nightLight 'x': not a number"])
# The switches (mod_fields.py SWITCHES) take a JSON file's true and false as 1 and 0: every switch true on its own place,
# and false; switches_alike checks the same mod written with 1 and 0 gives the same report, data and numbers
def switches(on, off):
    return jmod("S", objects__engine='{"format": 1, "base": "game:5", "ramHoldFire": %s, "nextGun": {"id": "rifle", "base": "game:21", '
                                     '"freeShots": %s, "spreadFire": %s, "nextGun": {"id": "lamp", "base": "game:26", "nightLight": %s}}}'
                                     % (on, on, on, on),
                objects__post='{"format": 1, "base": "game:151", "linkNvid": {"base": "game:555", "syncWithParent": %s}}' % on,
                objects__off='{"format": 1, "base": "game:5", "ramHoldFire": %s, "spreadFire": %s, "nightLight": %s, '
                             '"syncWithParent": %s}' % (off, off, off, off))


SWITCH_LINES = ["s: on - 6 new objects, 0 new weapons, 0 new sounds, 875 values",
                "s:post.link: syncWithParent: starts on the frame of the type it is linked on (s:post); the two stay in step when their "
                "pictures change frame at the same pace (LocoFix.log says it for each pair)",
                "s:engine: nextGun: more guns on the car: s:rifle, s:lamp",
                "s:engine: ramHoldFire: the guns of its train leave the train it is to ram alone",
                "s:rifle: freeShots: it takes no shells from its car's store",
                "s:rifle: spreadFire: on a train it leaves the targets of the train's other guns alone while it has another",
                "s:lamp: nightLight: 1: it belongs to the dark (a light gives back what the night took, "
                "a picture is seen while the street lamps are lit)"]
# An unknown column or key is only a warning (mods_merge.h WARNINGS): the mod is applied without it, a line says so -
# syncWithParent misspelt in a table, in a JSON thing, in its animation and in its palette block
WARN_CASES["unknown-column"] = ({"v": mod("V", objects__tsv=WARN_HEAD.replace("\timageFile", "\tsyncWithParrent\timageFile") +
                                          "post\t2\tOBJECT\t1\t1\t1\t1\t0\t0\t1\tvid\\258.vid\n"),
                                 "w": jmod("W", objects__post='{"format": 1, "base": "game:151", "syncwithparent": 1, '
                                                             '"animations": {"STAND": {"frames": 1, "speeed": 2}}, '
                                                             '"palette": {"group": "GroupRailway", "armi": 0}}')},
                                ["v: on - 1 new objects, 0 new weapons, 0 new sounds, 9 values - no animation rows, so STAND 1 (a frame a "
                                 "direction): post",
                                 "warning: v: objects.tsv: no column syncWithParrent in objects - syncWithParent? - left out",
                                 "w: on - 1 new objects, 0 new weapons, 0 new sounds, 144 values",
                                 "warning: w: objects\\post.json: syncwithparent: no field syncwithparent in an object type - "
                                 "syncWithParent? - left out",
                                 "warning: w: objects\\post.json: animations.STAND.speeed: no field speeed in an animation - left out",
                                 "warning: w: objects\\post.json: palette.armi: no field armi in a palette block - army? - left out",
                                 same_names("w", "v", "post (an object type)", "post")])
# 640: a table's column with no near name (base: a JSON thing's key, not a column) - the C++ warned and went on, the
# Python tool ended in a traceback (like_name lowered a name it had not found); now both warn alike
WARN_CASES["unknown-column-far"] = ({"x": mod("X", objects__tsv=WARN_HEAD.replace("\timageFile", "\tbase\timageFile") +
                                              "post\t2\tOBJECT\t1\t1\t1\t1\t0\t0\tgame:151\tvid\\258.vid\n")},
                                    ["x: on - 1 new objects, 0 new weapons, 0 new sounds, 9 values - no animation rows, so STAND 1 (a frame a "
                                     "direction): post",
                                     "warning: x: objects.tsv: no column base in objects - left out"])
# New things of the same names in two mods (mods_merge.h apply_mod): no conflict, both in the game as a:car and b:car,
# but GetModVid("car") finds neither - a warning on the later mod for each earlier one, naming both and the names
WARN_CASES["same-names-warning"] = ({"a": jmod("A", objects__car='{"format": 1, "base": "game:258"}',
                                       sounds__boom='{"format": 1, "param": 50, "file1": "wav/001.wav"}'),
                             "b": jmod("B", objects__car='{"format": 1, "base": "game:258"}',
                                       objects__post='{"format": 1, "base": "game:258", "animations": {"FIGHT": {"sfx": "boom"}}}',
                                       sounds__boom='{"format": 1, "param": 50, "file1": "wav/001.wav"}'),
                             "c": jmod("C", objects__post='{"format": 1, "base": "game:258", "weaponIndex": "w"}',
                                       weapons__w='{"format": 1, "base": "game:5"}'),
                             "d": jmod("D", objects__x='{"format": 1, "base": "game:258", "weaponIndex": "w"}',
                                       weapons__w='{"format": 1, "base": "game:5"}')},
                            ["a: on - 1 new objects, 0 new weapons, 1 new sounds, 146 values",
                             "a:boom: sounds\\boom.json: no animation of this mod plays this sound (an animation takes a sound by its "
                             "sfx) - it is never heard",
                             "b: on - 2 new objects, 0 new weapons, 1 new sounds, 290 values",
                             same_names("b", "a", "car (an object type), boom (a sound)", "car"),
                             "c: on - 1 new objects, 1 new weapons, 0 new sounds, 161 values",
                             same_names("c", "b", "post (an object type)", "post"),
                             "d: on - 1 new objects, 1 new weapons, 0 new sounds, 161 values",
                             same_names("d", "c", "w (a weapon)", "w", "")])

BS = "\\"
JSON_CAR = """{
  // the mortar car of the example, written in one file: its gun, the gun's weapon and the car's wreck in place
  "format": 1, "$schema": "../schema/object.schema.json", "x-made-by": "hand",
  "note": "a car with a gun",
  "name": "j car", "spriteType": "U_Unit", "spriteClass": "B_Engine", "flags": "P_Map", "moveMask": "0x8",
  "sizeX": 48, "sizeY": 32, "sizeZ": 20, "MaxHP": 50, "weaponIndex": "game:3", "linkOffsetZ": 11, "nDir": 32,
  "imageFile": "vid/015wheel.vid",
  "linkNvid": {
    "name": "j gun", "spriteType": "U_Sprite", "spriteClass": "B_Object", "sizeX": 48, "sizeY": 42, "sizeZ": 30,
    "nDir": 32, "imageFile": "vid/own.vid",
    "weaponIndex": {"kind": "U_Unit", "battleRange": 600, "reloadTime": 6000, "buildTime": 40000, "lifeTime": null,},
    "animations": {"STAND": {"frames": 1}, "FIGHT": {"frames": 6, "sfx": "boom", "childNvid": "game:342", "NoChild": 1}},
    "palette": {"army": 2, "note": "offered, for the test"},
  },
  /* the car's own */
  "animations": {
    "STAND": {"frames": 1, "childCount": 1},
    "ANI_DEATH": {"sfx": {"id": "crash", "param": 50, "file1": "wav/boom.wav"}, "childZ": 10,
                  "childNvid": {"name": "j wreck", "spriteType": "U_Cannon", "nDir": 1, "sizeX": 16, "sizeY": 12, "sizeZ": 12,
                                "imageFile": "vid/309expl.vid", "animations": {"DEATH": {"frames": 13}}}}
  },
  "palette": {"group": "GroupTrainCombat"},
  "names": {"en": "J car", "pl": "Wagon J", "note": "two languages"},
}
"""
JSON_CASES = {
    "json-thing": ({"j": jmod("J", '{"format": 1, "name": "J", "version": "1.0", "order": ["car", "boom_box"], "x-tool": 1}',
                              objects__car=JSON_CAR,
                              objects__boom_box='{"format": 1, "base": "game:258", "maxHp": 41, "palette": false,'
                                                ' "animations": {"FIGHT": {"sfx": "boom"}}}',
                              sounds__boom='{"format": 1, "param": 50, "file1": "wav/boom.wav", "file2": "wav/001.wav"}',
                              **{"vid/own.vid": b"not a picture", "wav/boom.wav": b"RIFF"})},
                   [
                     'j: on - 4 new objects, 1 new weapons, 2 new sounds, 195 values',
                     # the test's WAV is a few bytes, no WAV: said where a row names it (587)
                     'warning: j: objects\\car.json: animations.ANI_DEATH.sfx.file1 wav\\boom.wav: not a WAV file (RIFF WAVE)',
                     'warning: j: sounds\\boom.json: file1 wav\\boom.wav: not a WAV file (RIFF WAVE)',
                     "j:car: counts as a unit of either side in the missions' lists, with no points and no hit points by difficulty - write countsAs (the game's type it stands for: 5 a locomotive, 20 a gun car ...) or make it from one (base)",
                    ], [
                     "palette j: car.link '' 2",
                     "palette j: car.DEATH.child '-' 0",
                     "palette j: car 'GroupTrainCombat' 0",
                     "palette j: boom_box '-' 0",
                     'name j: car en J car',
                     'name j: car pl Wagon J',
                    ], None),
    "json-base": ({"a": mod("A", objects__tsv=mortar("thing")),
                   "b": jmod("B", '{"format": 1, "name": "B", "depends": ["a"]}',
                             objects__car='{"format": 1, "base": "game:25", "maxHp": 77, "animations": {"FIGHT": {"childZ": 2},'
                                          ' "DEATH": null}, "weaponIndex": {"base": "game:5", "reloadTime": 2500}}',
                             objects__copy='{"format": 1, "base": "a:thing", "maxHp": 9, "palette": {"group": "GroupTrainSupply"}}',
                             objects__change258='{"format": 1, "changes": "game:258", "maxHp": 44, "linkNvid": {"base": "game:26"}}',
                             weapons__faster='{"format": 1, "changes": "game:5", "battleRange": 650}')},
                  [
                    'a: on - 1 new objects, 0 new weapons, 0 new sounds, 12 values - no animation rows, so STAND 1 (a frame a direction): thing',
                    "a:thing: counts as nothing in the missions' lists (who has won or lost, the points, the hit points by difficulty) - write countsAs (the game's type it stands for) or make it from one (base)",
                    'b: on - 3 new objects, 1 new weapons, 0 new sounds, 347 values',
                    "b:copy: counts as nothing in the missions' lists (who has won or lost, the points, the hit points by difficulty) - write countsAs (the game's type it stands for) or make it from one (base)",
                   ], [
                    "palette b: change258.link '-' 0",
                    "palette b: copy 'GroupTrainSupply' 0",
                   ], None),
    # countsAs (578, docs/dev/mods.md "What a new type counts as"): a base of the game gives it, a base of another mod
    # passes that type's on (also through a base of the mod's own), a value written wins, a table row of no base has none
    "json-counts-as": ({"a": jmod("A", objects__car='{"format": 1, "base": "game:20"}'),
                        "b": jmod("B", '{"format": 1, "name": "B", "depends": ["a"]}',
                                  objects__copy='{"format": 1, "base": "a:car"}',
                                  objects__again='{"format": 1, "base": "copy"}',
                                  objects__other='{"format": 1, "base": "a:car", "countsAs": 25}'),
                        "c": mod("C", objects__tsv=mortar("plain")),
                        # the whole chain: a type of a third mod made from b:again (a:car -> copy -> again) counts as 20
                        "d": jmod("D", '{"format": 1, "name": "D", "depends": ["b"]}',
                                  objects__far='{"format": 1, "base": "b:again"}')}, None, None, None),
    # damageVs (587, docs/dev/mods.md "Damage by target"): a JSON object and a table's cell give the same bytes, a copy made
    # from the type keeps them (its own type then by number), and every wrong target or number refuses the mod
    "json-damage-vs": ({"a": jmod("A", objects__shell='{"format": 1, "base": "game:20", "damageVs": {"class:B_Unit": 1.5, '
                                                      '"game:85": 2, "tank": 0.25, "class:21": 0.5, "x-why": "a note"}}',
                                  objects__tank='{"format": 1, "base": "game:20"}'),
                        "b": jmod("B", '{"format": 1, "name": "B", "depends": ["a"]}',
                                  objects__copy='{"format": 1, "base": "a:shell"}',
                                  objects__own='{"format": 1, "base": "game:20", "damageVs": "a:tank x0, class:B_Building x100"}'),
                        "c": mod("C", objects__tsv="nvid\tdamageVs\n342\tclass:B_Building x0.5,  85 x1.125 ,\n"),
                        "e1": jmod("E1", objects__x='{"format": 1, "damageVs": {"class:B_Unit": "1.5"}}'),
                        "e2": jmod("E2", objects__x='{"format": 1, "damageVs": "class:B_Unit 1.5"}'),
                        "e3": jmod("E3", objects__x='{"format": 1, "damageVs": "class:B_Unit x100.5"}'),
                        "e4": jmod("E4", objects__x='{"format": 1, "damageVs": "class:B_Unit x1.2345"}'),
                        "e5": jmod("E5", objects__x='{"format": 1, "damageVs": "class:B_Robot x2"}'),
                        "e6": jmod("E6", objects__x='{"format": 1, "damageVs": "nothing x2"}'),
                        "e7": jmod("E7", objects__x='{"format": 1, "damageVs": "85 x2, game:85 x3"}'),
                        "e8": jmod("E8", objects__x='{"format": 1, "damageVs": "game:tank x2"}'),
                        "e9": jmod("E9", objects__x='{"format": 1, "damageVs": "-5 x2"}'),
                        # a number above the types' (623): no type, on both sides alike - not cut to 32 bits
                        "e10": jmod("E10", objects__x='{"format": 1, "damageVs": "4294966296 x2"}'),
                        "e11": jmod("E11", objects__x='{"format": 1, "damageVs": "2048 x2"}')}, None, None, None),
    # how often a gun fires (fire_lines) with a reloadTime and FIGHT frames as large as an int holds (623): the same line
    # from both, in 64 bits
    "json-fire-big": ({"a": jmod("A", objects__car='{"format": 1, "base": "game:20", "linkNvid": {"id": "big", "base": "game:21", '
                                                   '"animations": {"FIGHT": {"frames": 2000000000}}, '
                                                   '"weaponIndex": {"id": "big_gun", "base": "game:5", "reloadTime": 2147483647}}}')},
                      None, None, None),
    # The report's help (587 step 2): a table's column that is no column says the nearest name, a mod's WAV that is not
    # the game's kind says what it is, a new thing that can be hit and counts as none of the game's types says so
    "json-diagnostics": ({"a": mod("A", objects__tsv="nvid\tspriteClass\tmaxhp\tdamageVz\txyz\tsizeA\tcountsAs\npost\tB_Object\t5\t\t\t\t0\n"),
                          "b": jmod("B", sounds__ok='{"format": 1, "param": 50, "file1": "wav/ok.wav"}',
                                    sounds__hi='{"format": 1, "param": 50, "file1": "wav/hi.wav"}',
                                    sounds__bad='{"format": 1, "param": 50, "file1": "wav/bad.wav"}',
                                    sounds__huge='{"format": 1, "param": 50, "file1": "wav/huge.wav"}',
                                    sounds__all='{"format": 1, "param": 50, "file1": "wav/all.wav"}',
                                    # a first chunk's size that would make the step 0 in 32 bits (0xFFFFFFF8), or one past the end
                                    **{"wav/ok.wav": wav(22050, 1, 16), "wav/hi.wav": wav(44100, 2, 16), "wav/bad.wav": b"RIFF....AVI ",
                                       "wav/huge.wav": b"RIFF\x20\0\0\0WAVEjunk\xf8\xff\xff\xff" + bytes(16),
                                       "wav/all.wav": b"RIFF\x20\0\0\0WAVEjunk\xff\xff\xff\xff" + bytes(16)}),
                          "c": jmod("C", objects__unit='{"format": 1, "spriteClass": "B_Unit", "maxHp": 10}',
                                    objects__car='{"format": 1, "spriteClass": "B_Engine", "maxHp": 10, '
                                                 '"linkNvid": {"spriteClass": "B_Unit", "maxHp": 5}}',
                                    objects__counted='{"format": 1, "spriteClass": "B_Unit", "maxHp": 10, "countsAs": 25}',
                                    objects__based='{"format": 1, "base": "game:256"}',
                                    objects__stone='{"format": 1, "spriteClass": "B_Object", "maxHp": 10}',
                                    objects__gcar='{"format": 1, "base": "game:20", "linkNvid": {"id": "quick", "base": "game:21", '
                                                  '"weaponIndex": {"id": "quick_gun", "base": "game:5", "reloadTime": 100}}}')}, None, None, None),
    # colour (591, docs/dev/mods.md "A type's colour"): a ready colour or three levels, in a JSON object or a cell, the
    # same bytes; on a thing that is no unit, on a unit only with own in colours.tsv, never on the game's own type; a
    # picture of the game's types loaded apart (its size from the game's folder); every wrong value refuses the mod
    "json-colour": ({"a": jmod("A", objects__statue='{"format": 1, "base": "game:151", "colour": "Dark  Stone"}',
                               objects__levels='{"format": 1, "base": "game:151", "colour": {"red": -40, "green": -40, '
                                               '"blue": -40, "note": "grey"}}',
                               objects__plain='{"format": 1, "base": "game:151", "colour": "-40 -40 -40"}',
                               objects__unit='{"format": 1, "base": "game:20", "colour": "rust"}',
                               objects__painted='{"format": 1, "base": "game:20", "colour": {"green": 127, "blue": -127}}',
                               objects__none='{"format": 1, "base": "game:151", "colour": null}',
                               **{"colours.tsv": "nvid\tcolours\npainted\town\n"}),
                     "b": jmod("B", '{"format": 1, "name": "B", "depends": ["a"]}',
                               objects__copy='{"format": 1, "base": "a:statue"}',
                               objects__change='{"format": 1, "changes": "game:151", "colour": "moss"}'),
                     "c": mod("C", objects__tsv="nvid\tcolour\n342\tsand\n"),
                     "e1": jmod("E1", objects__x='{"format": 1, "colour": "red"}'),
                     "e2": jmod("E2", objects__x='{"format": 1, "colour": "-40 -40"}'),
                     "e3": jmod("E3", objects__x='{"format": 1, "colour": "-128 0 0"}'),
                     "e4": jmod("E4", objects__x='{"format": 1, "colour": {"red": "-40"}}'),
                     "e5": jmod("E5", objects__x='{"format": 1, "colour": {"alpha": 1}}'),
                     "e6": jmod("E6", objects__x='{"format": 1, "colour": 40}')}, None, None, None),
    # the pictures loaded apart for the mods' colours, 32 MB for all mods: the game's largest (VID 1176, 11.6 MB) in three
    # colours passes it at the third - a warning, that type keeps its picture's colours, the mod stays loaded; the same
    # colour again takes the copy already loaded, and a mod after it is counted with it
    "json-colour-limit": ({"a": jmod("A", **{f"objects__{k}": '{"format": 1, "base": "game:1176", "spriteClass": "B_Object", '
                                             f'"colour": "{c}"' + '}' for k, c in (("p1", "ash"), ("p2", "sand"), ("p3", "rust"),
                                                                                  ("p4", "ash"))}),
                           "b": jmod("B", objects__q='{"format": 1, "base": "game:1176", "spriteClass": "B_Object", "colour": "moss"}')},
                          None, None, None),
    # 636, 640: one picture takes 256 colours, all mods together (what picture_apart's eight parts spell): the 257th - here
    # the 57th of B after 200 of A - a warning, that type keeps its picture's colours; the same colour again takes the
    # copy already loaded and counts no colour more
    "json-colour-cap": ({"a": jmod("A", **{f"objects__l{i:03d}": '{"format": 1, "base": "game:151", "colour": "' + f"{-100 + i} -40 -40" + '"}'
                                           for i in range(200)}),
                         "b": jmod("B", objects__same='{"format": 1, "base": "game:151", "colour": "-100 -40 -40"}',
                                   **{f"objects__m{i:02d}": '{"format": 1, "base": "game:151", "colour": "' + f"{-100 + i} -30 -40" + '"}'
                                      for i in range(58)})}, None, None, None),
    # 636: a table's cell naming the game's file with / is spelled with \ as a JSON file's is: the game's 11.6 MB picture
    # counts against the 32 MB (the third colour passes it), and a mod copying such a coloured type ("base": "a:x") is
    # loaded with the copy already made, not refused for a . part
    "table-colour-slash": ({"a": mod("A", objects__tsv="nvid\tspriteClass\timageFile\tcolour\n"
                                                       "b1\tB_Object\tvid/944palx3.vid\tash\nb2\tB_Object\tvid/944palx3.vid\tsand\n"
                                                       "b3\tB_Object\tvid/944palx3.vid\trust\nlamp\tB_Object\tvid/151.vid\tash\n"),
                            "b": jmod("B", '{"format": 1, "name": "B", "depends": ["a"]}', objects__copy='{"format": 1, "base": "a:lamp"}')},
                           None, None, None),
    # 636: a mod's own picture in several colours: the first copy is the picture's first use, every later one counts its
    # size (from the mod's folder, not read) against the 32 MB; a coloured type colours.tsv gives a game VID's number
    # wears that VID's army colours in play - a warning, its colour kept
    "json-colour-own": ({"a": jmod("A", objects__o1='{"format": 1, "base": "game:151", "imageFile": "vid/own.vid", "colour": "ash"}',
                                   objects__o2='{"format": 1, "base": "game:151", "imageFile": "vid/own.vid", "colour": "sand"}',
                                   objects__o3='{"format": 1, "base": "game:151", "imageFile": "vid/own.vid", "colour": "rust"}',
                                   objects__o4='{"format": 1, "base": "game:151", "imageFile": "vid/own.vid", "colour": "ash"}',
                                   **{"vid/own.vid": b"x" * 5000, "colours.tsv": "nvid\tcolours\no3\t5\n"})}, None, None, None),
    # 642: colours.tsv's number read as the game reads it (mods_merge.h parse_int): "--5" and a digit not of ASCII are no
    # number - no warning; " 5 " and "+5" are 5 - the warning
    "json-colour-own-number": ({"a": jmod("A", **{f"objects__o{i}": '{"format": 1, "base": "game:151", "imageFile": '
                                                  '"vid/own.vid", "colour": "' + c + '"}'
                                                  for i, c in ((1, "ash"), (2, "sand"), (3, "rust"), (4, "moss"), (5, "dark stone"))},
                                          **{"vid/own.vid": b"x" * 5000,
                                             "colours.tsv": "nvid\tcolours\no2\t--5\no3\t５\no4\t+5\no5\t 5 \n"})},
                               None, None, None),
    # 636: a file of the game's folder no game's type shows (vid\generatorslow.vid, 20 KB) counts by where it is, as a
    # shared one does: every copy, its size from the game's folder
    "json-colour-game-file": ({"a": jmod("A", **{f"objects__g{i}": '{"format": 1, "base": "game:151", "imageFile": '
                                                 f'"vid/generatorslow.vid", "colour": "{c}"' + '}'
                                                 for i, c in ((1, "ash"), (2, "sand"))})}, None, None, None),
    # a file a mod's cell names stays in its folder or the game's (621): every refused shape of a path refuses the mod,
    # in a JSON file and in a table; the plain paths - its own file, the game's, with / or \\ - are taken
    "json-file-paths": ({**{k: jmod(k.upper(), objects__x='{"format": 1, "base": "game:151", "imageFile": "' + p + '"}')
                            for k, p in (("p1", "../../x.vid"), ("p2", "vid/../../../x.vid"), ("p3", "C:/x.vid"), ("p4", "/x.vid"),
                                         ("p5", "\\\\x.vid"), ("p6", "vid//x.vid"), ("p7", "vid/x.vid."), ("p8", "vid /x.vid"),
                                         ("p9", "vid/./x.vid"), ("p10", "vid/con.vid"), ("p11", "vid/NUL"), ("p12", "vid/x.vid:s"),
                                         ("p13", "vid/com1 .vid"))},
                         "s1": jmod("S1", sounds__boom='{"format": 1, "param": 50, "file1": "wav/boom.wav", "file2": "../../wav/x.wav"}',
                                    **{"wav/boom.wav": b"RIFF"}),
                         "t1": mod("T1", objects__tsv="nvid\timageFile\n151\t..\\..\\x.vid\n"),
                         "sc": jmod("SC", '{"format": 1, "name": "SC", "scripts": ["con.lgc"]}', **{"scripts/con.lgc": "int a=1;\n"}),
                         "ok": jmod("OK", objects__own='{"format": 1, "base": "game:151", "imageFile": "vid/own.vid"}',
                                    objects__game='{"format": 1, "base": "game:151", "imageFile": "vid\\\\015wheel.vid"}',
                                    **{"vid/own.vid": b"not a picture"})}, None, None, None),
    "json-errors": ({k: jmod(k.upper(), **v) if "mod.ini" not in v else v for k, v in {
        "a": {"objects__x": '{"format": 1, "maxhp": 5}'},
        "b": {"objects__x": '{"format": 2, "maxHp": 5, "colour": "red"}'},
        "c": {"objects__x": '{"maxHp": 5}'},
        "d": {"objects__x": '{"format": 1,\n  "maxHp": 5\n  "speed": 3\n}'},
        "e": {"objects__x": '{"format": 1, "imageFile": "vid' + BS + '015wheel.vid"}'},
        "f": {"objects__x": '{"format": 1, /* the car\n "maxHp": 5}'},
        "g": {"objects.tsv": "nvid\tmaxHp\ncar\t5\n", "objects__car": '{"format": 1, "maxHp": 6}'},
        "h": {"objects__a": '{"format": 1}', "objects__b": '{"format": 1, "linkNvid": {"id": "a"}}'},
        "i": {"mod.ini": INI.format("I"), "mod.json": '{"format": 1}'},
        "k": {"mod.json": '{"format": 1, "requires": "a"}'},
        "l": {"objects__x": '{"format": 1, "linkNvid": {"changes": "game:26"}}'},
        "m": {"objects__x": '{"format": 1, "base": "y"}', "objects__y": '{"format": 1, "base": "m:x"}'},
        "n": {"objects__x": '{"format": 1, "palette": {"army": 5}}'},
        "o": {"objects__x": '{"format": 1, "names": {"EN": "X"}}'},
        "p": {"objects__x": '{"format": 1, "linkNvid": "nothing"}'},
        "q": {"objects__x": '{"format": 1, "maxHp": "abc"}'},
        "r": {"objects__x": '{"format": 1, "maxHp": true}'},
        "s": {"objects__x": '{"format": 1, "maxHp": NaN}'},
        "t": {"objects__1bad": '{"format": 1}'},
        "u": {"mod.json": '{"format": 1, "order": ["car"]}', "objects__x": '{"format": 1}'},
        "v": {"objects__x": '{"format": 1, "linkNvid": "game:abc"}'},
        "w": {"objects__x": '{"format": 1, "animations": {"JUMP": {"frames": 1}}}'},
        "x": {"objects__x": '{"format": 1, "name": "x\n'},
        "y": {"objects__x": '{"format": 1} {}'},
        "z": {"objects__x": '{format: 1}'},
        "za": {"objects__x": '{"format": 1, "maxHp": 5, "MaxHP": 6}'},
        "zb": {"objects__x": '{"format": 1, "maxHp": 5, "maxHp": 6}'},
        "zc": {"objects.tsv": "nvid\tmaxHp\n258\t5\n", "objects__x": '{"format": 1, "changes": "game:258", "maxHp": 6}'},
        "zd": {"objects__x": '{"format": 1, "id": "y"}'},
        "ze": {"objects__x": '[1, 2]'},
        "zf": {"objects__x": '{"format": 1, "weaponIndex": {"base": "game:99"}}'},
        "zg": {"objects__x": '﻿{"format": 1, "maxHp": 5,}\n// end'},
        "zh": {"objects__x": b'{"format": 1, "name": "\xff"}'},
    }.items()}, [
      'a: on - 1 new objects, 0 new weapons, 0 new sounds, 0 values - no animation rows, so STAND 1 (a frame a direction): x',
      'warning: a: objects\\x.json: maxhp: no field maxhp in an object type - maxHp? - left out',
      'a:x: no nDir: one direction taken',
      "a:x: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
      'b: not loaded - objects\\x.json: format 2: this OpenLocoland reads format 1 - the mod needs a newer one',
      'c: not loaded - objects\\x.json: format: missing - every file says "format": 1',
      'd: not loaded - objects\\x.json:3:3: a comma is missing before this',
      'e: not loaded - objects\\x.json:1:32: a backslash JSON does not know: write a path with / (vid/my.vid), or \\\\',
      'f: not loaded - objects\\x.json:1:15: a /* comment is never closed',
      'g: not loaded - objects\\car.json: car is defined in objects.tsv:2 too - a name is defined once, in a table or in a JSON file',
      'h: not loaded - objects\\b.json: linkNvid: a is defined twice - also in objects\\a.json',
      'i: not loaded - mod.ini and mod.json both - a mod has one or the other',
      'k: not loaded - mod.json: requires: no such key in a mod.json (format, id, name, version, author, description, openlocoland, depends, optional, incompatible, enabled, order, scripts, everyMap, note)',
      "l: not loaded - objects\\x.json: linkNvid.changes: only a file's own thing changes one that exists - a thing written in place is new",
      "m: not loaded - objects\\y.json: base: 'm:x': the bases go round in a circle - objects\\x.json, objects\\y.json",
      "n: not loaded - objects\\x.json: palette.army: 5: 0 ours, 1 the enemy's, 2 neutral, 3 pirates",
      'o: not loaded - objects\\x.json: names.EN: a language is its code: en, pl, de, cs, hu, ru',
      "p: not loaded - objects\\x.json: linkNvid 'nothing': no object nothing in this mod",
      "q: not loaded - objects\\x.json: maxHp 'abc': not a number",
      'r: not loaded - objects\\x.json: maxHp: true where a value is expected',
      's: not loaded - objects\\x.json: maxHp: NaN (not a number of JSON) where a value is expected',
      "t: not loaded - objects\\1bad.json: '1bad' is not a name (a letter or _ first, then letters, digits, _ - .)",
      'u: not loaded - mod.json: order: no objects\\car.json',
      "v: not loaded - objects\\x.json: linkNvid: 'game:abc': the game's things are numbers (game:342)",
      'w: not loaded - objects\\x.json: animations.JUMP: not an animation (STAND, STOP_MOVE, GO, START_MOVE, L_ROTATE, R_ROTATE, OPEN, CLOSE, FIGHT, SALUT, STAND_OPEN, LOAD, UNLOAD, WOUND, BIRTH, DEATH, DEATH2)',
      'x: not loaded - objects\\x.json:1:25: a line break or a tab inside a text (write \\n or \\t)',
      "y: not loaded - objects\\x.json:1:15: more after the end of the file's { }",
      'z: not loaded - objects\\x.json:1:2: a key in "quotes" is expected here',
      'za: not loaded - objects\\x.json: MaxHP: the field maxHp twice',
      'zb: not loaded - objects\\x.json: maxHp: given twice',
      "zc: not loaded - objects\\x.json: maxHp '6': this mod gives objects 258 maxHp another value already",
      "zd: not loaded - objects\\x.json: id: 'y': a file's thing is named by the file (objects\\x.json is x)",
      'ze: not loaded - objects\\x.json: the file holds a list [ ], not an object { }',
      "zf: not loaded - objects\\x.json: weaponIndex.base: 'game:99': no weapon 99 in the game",
      'zg: on - 1 new objects, 0 new weapons, 0 new sounds, 1 values - no animation rows, so STAND 1 (a frame a direction): x',
      'zg:x: no nDir: one direction taken',
      "zg:x: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
      same_names("zg", "a", "x (an object type)", "x"),
      'zh: not loaded - objects\\x.json: not UTF-8 text',
     ], [
     ], None),
    "json-manifest": ({"a": jmod("A", '{"format": 1, "name": "A", "enabled": false}'),
                       "b": jmod("B", '{"format": 1, "name": "B", "openlocoland": "9.0"}'),
                       "c": jmod("C", '{"format": 1, "name": "C", "openlocoland": "0.2.15-beta.1", "scripts": ["day.lgc"], '
                                      '"categories": {"x": 1}}', **{"scripts/day.lgc": "MapInit() {}"}),
                       "d": jmod("D", '{"format": 1, "id": "e"}'),
                       "e": jmod("E", '{"format": 1, "depends": ["c", "a"]}'),
                       "f": jmod("F", '{"format": 1, "depends": "c"}')},
                      [
                        'a: off ("enabled": false in its mod.json)',
                        'b: not loaded - mod.json: it needs OpenLocoland 9.0 or newer, this is 0.2.15-beta.2 (a test build after 0.2.15-beta.1)',
                        'c: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                        "c:mod.json: categories: the palette's categories are not supported yet - the rest of the mod loads",
                        "d: not loaded - mod.json: id 'e': a mod's id is its folder's name (d)",
                        'e: not loaded - needs the mod a, which is not loaded',
                        'f: not loaded - mod.json: depends: a list of texts is expected (["a", "b"])',
                       ], [
                       ], "v0.2.15-beta.1 (3-gabc1234)"),
    # "openlocoland" read as the game's own version is compared (update_version.h): a pre-release below the release it
    # leads to - a mod for 0.2.15-beta.2 loads on beta.2, beta.3 and 0.2.15, one for 0.2.15 not on a beta of it; the
    # game's version as LOCOFIX_VERSION has it, here a tag (a build after it: json-game-after-*)
    "json-game-beta": ({k: jmod(k.upper(), '{"format": 1, "openlocoland": "%s"}' % v) for k, v in {
                            "b2": "0.2.15-beta.2", "b3": "0.2.15-beta.3", "b4": "0.2.15-beta.4", "rc": "0.2.15-rc.1",
                            "rel": "0.2.15", "old": "0.2.14", "two": "0.2", "one": "1", "odd": " 0.2.15-Beta3 "}.items()},
                       [
                         'b2: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                         'b3: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                         'b4: not loaded - mod.json: it needs OpenLocoland 0.2.15-beta.4 or newer, this is 0.2.15-beta.3',
                         'odd: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                         'old: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                         'one: not loaded - mod.json: it needs OpenLocoland 1 or newer, this is 0.2.15-beta.3',
                         'rc: not loaded - mod.json: it needs OpenLocoland 0.2.15-rc.1 or newer, this is 0.2.15-beta.3',
                         'rel: not loaded - mod.json: it needs OpenLocoland 0.2.15 or newer, this is 0.2.15-beta.3',
                         'two: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                        ], [], "v0.2.15-beta.3"),
    "json-game-release": ({k: jmod(k.upper(), '{"format": 1, "openlocoland": "%s"}' % v) for k, v in {
                               "b2": "0.2.15-beta.2", "rel": "0.2.15.0", "next": "0.2.16-beta.1"}.items()},
                          [
                            'b2: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                            'next: not loaded - mod.json: it needs OpenLocoland 0.2.16-beta.1 or newer, this is 0.2.15',
                            'rel: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                           ], [], "v0.2.15-dirty"),
    "json-game-dev": ({"b2": jmod("B2", '{"format": 1, "openlocoland": "9.0-beta.2"}')},
                      ['b2: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values'], [], "dev"),
    # a base of the same mod, whatever the files' order: a JSON thing (with a base of its own), one written in place,
    # one of the mod's tables; a weapon from another of the mod's weapons
    "json-base-own": ({"own": jmod("Own", **{"objects.tsv": "nvid\tmaxHp\tnDir\timageFile\ntbl_thing\t7\t1\tvid\\258.vid\n",
                                            "animations.tsv": "nvid\tanim\tframes\ntbl_thing\tSTAND\t3\n"},
                                   objects__a='{"format": 1, "base": "b", "sizeX": 11, "weaponIndex": "w1"}',
                                   objects__b='{"format": 1, "base": "game:258", "maxHp": 33, "animations": {"FIGHT": {"childZ": 5}}}',
                                   objects__c='{"format": 1, "base": "tbl_thing", "speed": 9}',
                                   objects__d='{"format": 1, "linkNvid": {"maxHp": 2, "nDir": 1}}',
                                   objects__e='{"format": 1, "base": "own:d.link"}',
                                   weapons__w1='{"format": 1, "base": "w2", "ammo": 3}',
                                   weapons__w2='{"format": 1, "base": "game:5"}')},
                      [
                        'own: on - 7 new objects, 2 new weapons, 0 new sounds, 336 values - no animation rows, so STAND 1 (a frame a direction): d, d.link, e',
                        'own:d: no nDir: one direction taken',
                        "own:c: sizes 22 15 28 from the game's picture vid\\258.vid",
                        "own:d: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
                        "own:d.link: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
                        "own:e: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
                        "own:tbl_thing: sizes 22 15 28 from the game's picture vid\\258.vid",
                        "own:d: " + no_picture_link("d.link"),
                       ], [
                        "palette own: d.link '-' 0",
                       ], None),
    # a part written in place with only flags (no picture, no base) that links a light: the game makes no object of it,
    # so the light is never made (a modder's tree, 2026-12-22) - a warning; with a base that has a picture none
    "json-pictureless-link": ({"t": jmod("T", objects__tree='{"format": 1, "base": "game:258", "linkNvid": '
                                                         '{"flags": "OWN_COLOURS", "linkNvid": 555}}',
                                         objects__good='{"format": 1, "base": "game:258", "linkNvid": '
                                                       '{"base": "game:583", "linkNvid": 555}}')},
                              ["t: on - 4 new objects, 0 new weapons, 0 new sounds, 434 values - no animation rows, so STAND 1 (a frame a "
                               "direction): tree.link",
                               "t:tree.link: no nDir: one direction taken",
                               "t:tree.link: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
                               "t:tree.link: " + no_picture_link("555")],
                              ["palette t: good.link '-' 0", "palette t: tree.link '-' 0"], None),
    # a thing said in two places inside one mod (docs/dev/mods.md "One thing, one place")
    "json-doubles": ({"p1": jmod("P1", **{"palette.tsv": "nvid\tgroup\tarmy\ncar\t\t1\n",
                                          "objects/car.json": '{"format": 1, "palette": {"army": 2}}'}),
                      "p2": jmod("P2", **{"lang/en/strings.ini": "[Units]\ncar=Car\n",
                                          "objects/car.json": '{"format": 1, "names": {"en": "Car", "pl": "Wagon"}}'}),
                      "p3": jmod("P3", **{"lang/pl/strings.ini": "[Units]\ncar=Wagon\n",
                                          "objects/car.json": '{"format": 1, "names": {"en": "Car"}}'}),
                      "p4": jmod("P4", **{"palette.tsv": "nvid\tgroup\tarmy\ncar.link\t\t0\n",
                                          "objects/car.json": '{"format": 1, "linkNvid": {"maxHp": 1}}'}),
                      "p5": mod("P5", objects__tsv="nvid\tmaxHp\nt\t1\n", palette__tsv="nvid\tgroup\tarmy\nt\t\t0\nt\t-\t0\n",
                                **{"lang/en/strings.ini": "[Units]\nt=T\nt=T2\n"})},
                     [
                       "p1: not loaded - objects\\car.json (palette): car has a row in palette.tsv:2 too - a thing's place in the palette is given once, in palette.tsv or in its JSON file",
                       "p2: not loaded - objects\\car.json (names.en): car has a name in lang\\en\\strings.ini:2 too - a thing's name in a language is given once, in strings.ini or in its JSON file",
                       'p3: on - 1 new objects, 0 new weapons, 0 new sounds, 0 values - no animation rows, so STAND 1 (a frame a direction): car',
                       'p3:car: no nDir: one direction taken',
                       "p3:car: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
                       'p4: on - 2 new objects, 0 new weapons, 0 new sounds, 2 values - no animation rows, so STAND 1 (a frame a direction): car, car.link',
                       'p4:car: no nDir: one direction taken',
                       'p4:car.link: no nDir: one direction taken',
                       "p4:car: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
                       "p4:car.link: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
                       "p4:car: " + no_picture_link("car.link"),
                       same_names("p4", "p3", "car (an object type)", "car"),
                       'p5: on - 1 new objects, 0 new weapons, 0 new sounds, 1 values - no animation rows, so STAND 1 (a frame a direction): t',
                       'p5:t: no nDir: one direction taken',
                       "p5:t: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
                       'p5:t: palette.tsv:3: a row of t again (also palette.tsv:2) - the later is taken; a thing is said once',
                       'p5:t: lang\\en\\strings.ini:3: a name of t again (also lang\\en\\strings.ini:2) - the later is taken; a thing is said once',
                      ], [
                       'name p3: car en Car',
                       "palette p4: car.link '-' 0",
                      ], None),
    # "everyMap" (a mod's script on every map, changes.md 554): true or false; true asks for the first OpenLocoland that
    # reads it ("openlocoland"), else a warning naming it
    "json-every-map": ({"e1": jmod("E1", '{"format": 1, "everyMap": true, "openlocoland": "0.2.15-beta.5"}'),
                        "e2": jmod("E2", '{"format": 1, "everyMap": true}'),
                        "e3": jmod("E3", '{"format": 1, "everyMap": true, "openlocoland": "0.2.14"}'),
                        "e4": jmod("E4", '{"format": 1, "everyMap": false}'),
                        "e5": jmod("E5", '{"format": 1, "everyMap": "yes"}'),
                        "e6": jmod("E6", '{"format": 1, "everymap": true}')},
                       [
                         'e1: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                         'e2: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                         'warning: e2: mod.json: everyMap: OpenLocoland reads it since 0.2.15-beta.5 - v0.2.15-beta.4 and older do not load the mod ("everyMap: no such key in a mod.json"), with "openlocoland" or without it, as they read every key before the version asked for; write "openlocoland": "0.2.15-beta.5" so that the mod says which version it needs',
                         'e3: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                         'warning: e3: mod.json: everyMap: OpenLocoland reads it since 0.2.15-beta.5 - v0.2.15-beta.4 and older do not load the mod ("everyMap: no such key in a mod.json"), with "openlocoland" or without it, as they read every key before the version asked for; write "openlocoland": "0.2.15-beta.5" so that the mod says which version it needs',
                         'e4: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                         'e5: not loaded - mod.json: everyMap: a text where true or false is expected',
                         'e6: not loaded - mod.json: everymap: no such key in a mod.json (format, id, name, version, author, description, openlocoland, depends, optional, incompatible, enabled, order, scripts, everyMap, note)',
                        ], [], None),
}
# A build after a tag (changes.md 560, mods_merge.h game_release): N > 0 commits after a test version's tag count as
# the next test version (beta.4-1-g... as beta.5) - the refusal says what it counts as -; after a full release, as that
# release; the tag itself and -0-g as the tag; "dev" takes every mod.
FLOORS = {k: jmod(k.upper(), '{"format": 1, "openlocoland": "%s"}' % v) for k, v in {
    "b5": "0.2.15-beta.5", "b6": "0.2.15-beta.6", "n": "0.2.16-beta.1", "rel": "0.2.15"}.items()}
ON = "%s: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values"
NEEDS = "%s: not loaded - mod.json: it needs OpenLocoland %s or newer, this is %s"
AFTER_B4 = "0.2.15-beta.5 (a test build after 0.2.15-beta.4)"
for case, version, lines in [
        ("tag", "v0.2.15-beta.4", [NEEDS % ("b5", "0.2.15-beta.5", "0.2.15-beta.4"), NEEDS % ("b6", "0.2.15-beta.6", "0.2.15-beta.4"),
                                   NEEDS % ("n", "0.2.16-beta.1", "0.2.15-beta.4"), NEEDS % ("rel", "0.2.15", "0.2.15-beta.4")]),
        ("0", "v0.2.15-beta.4-0-gabc1234", [NEEDS % ("b5", "0.2.15-beta.5", "0.2.15-beta.4"),
                                            NEEDS % ("b6", "0.2.15-beta.6", "0.2.15-beta.4"),
                                            NEEDS % ("n", "0.2.16-beta.1", "0.2.15-beta.4"), NEEDS % ("rel", "0.2.15", "0.2.15-beta.4")]),
        ("1", "v0.2.15-beta.4-1-gabc1234", [ON % "b5", NEEDS % ("b6", "0.2.15-beta.6", AFTER_B4),
                                            NEEDS % ("n", "0.2.16-beta.1", AFTER_B4), NEEDS % ("rel", "0.2.15", AFTER_B4)]),
        ("128", "v0.2.15-beta.4-128-gabc1234-dirty", [ON % "b5", NEEDS % ("b6", "0.2.15-beta.6", AFTER_B4),
                                                      NEEDS % ("n", "0.2.16-beta.1", AFTER_B4), NEEDS % ("rel", "0.2.15", AFTER_B4)]),
        ("shown", "v0.2.15-beta.4 (128-gabc1234)", [ON % "b5", NEEDS % ("b6", "0.2.15-beta.6", AFTER_B4),
                                                    NEEDS % ("n", "0.2.16-beta.1", AFTER_B4), NEEDS % ("rel", "0.2.15", AFTER_B4)]),
        ("release", "v0.2.15", [ON % "b5", ON % "b6", NEEDS % ("n", "0.2.16-beta.1", "0.2.15"), ON % "rel"]),
        ("release-n", "v0.2.15-7-gabc1234", [ON % "b5", ON % "b6", NEEDS % ("n", "0.2.16-beta.1", "0.2.15"), ON % "rel"]),
        ("dev", "dev", [ON % "b5", ON % "b6", ON % "n", ON % "rel"])]:
    JSON_CASES["json-game-after-" + case] = (FLOORS, lines, [], version)


def rt(*lines):
    """A RESTool file's bytes (code page 1251, CRLF) of its lines."""
    return "".join(l + "\r\n" for l in lines).encode("cp1251")


RT_ANIMS = "\t" + "\t".join(["1", "0", "0", "0", "0", "0", "0", "0", "7"] + ["0"] * 8)
RT_SFX = "\t\t" + "\t".join(["0"] * 8 + ["boom"] + ["0"] * 8)
RT_CHILD = "\t" + "\t".join(["0"] * 8 + ["342"] + ["0"] * 6 + ["mortar", "0"])
DASHES = ";" + "-" * 25

# Mods in RESTool's layout (OBJ.ini, WEAP.ini, SFX.ini, CNST.ini; docs/dev/mods.md "RESTool's files"), as CASES
RT_CASES = {
    "rt-good": ({"a": mod("A", OBJ__ini=rt("[Vid=OBJ ]", "", "; a test", "DWORD  NVid", "STRING Name", "const U_Unit 4 ;x=y", "",
                                           DASHES + " ", "NVid=258", "MaxHP=50", "Name=мортира", DASHES + " ",
                                           "NVid=mortar", "Name=mortar", "SpriteType=U_Unit", "SpriteClass=B_Unit",
                                           "Property=P_Map+P_Gamma", "MoveMask=23", "SizeXYZ=10 10\t20", "MaxHP=40", "NWeapon=gun",
                                           "LinkVid=0", "NoDir=1", "NoFrame=" + RT_ANIMS, "SFX=" + RT_SFX, "ChildVid=" + RT_CHILD,
                                           "ForMoveUpDownZ=1.5 2", "LifeTime=7", "Reserved=", "GammaRGBA=\t0 0 -5 0",
                                           "VidName=vid\\own.vid", ";       \tstand"),
                          WEAP__ini=rt("[Weapon=WEAP]", DASHES + "026", "ReloadTime=9000", DASHES + "gun", "SpriteType=U_Unit",
                                       "Property=P_AnyDirFire", "BattleRange=600", "DefaultBehave=beh_aggressive+beh_active",
                                       "MaxAmmo=999999", "Icon=20", "EnemyRating=15", "DeadZone=3", "Period=1116471296"),
                          SFX__ini=rt("[SFX=SFX ]", "BYTE Priority", DASHES + "boom", "Priority=50", "Wave=wav\\boom.wav wav\\001.wav ",
                                      DASHES + "011", "Priority=60", "Wave=wav\\a.wav wav\\b.wav        "),
                          CNST__ini=rt("[BaseConstant=CNST]", "DWORD Gravitation", "Gravitation=200", DASHES, "SelectUnitGamma=0xDD01"),
                          **{"vid/own.vid": b"not a picture", "wav/boom.wav": b"RIFF"})},
                {"a": "on - 1 new objects, 1 new weapons, 1 new sounds"}, None),
    "rt-forms": ({"a": {"mod.ini": INI.format("A"), "obj.ini": "﻿" + "\n".join([DASHES, "NVid=258", "Name=Мортира", "MaxHP=7", ""])},
                  "b": mod("B", objects__tsv="nvid\tmaxHp\n259\t5\n", OBJ__ini=rt(DASHES, "NVid=259", "MaxHP=5", "MaxSpeed=3")),
                  "c": mod("C", requires="b", OBJ__ini=rt(DASHES, "NVid=car", "LinkVid=b:nothing")),
                  "d": mod("D", OBJ__ini=rt(DASHES, "NVid=thing", "MaxHP=3"), objects__tsv="nvid\tmaxHp\n260\t4\n")},
                 {"a": "on - 0 new objects, 0 new weapons, 0 new sounds, 2 values",
                  "b": "on - 0 new objects, 0 new weapons, 0 new sounds, 3 values",
                  "c": "not loaded - OBJ.ini:3: LinkVid 'b:nothing': no object nothing in b",
                  "d": "on - 1 new objects"}, None),
    "rt-twice": ({"a": mod("A", objects__tsv="nvid\tmaxHp\n259\t5\n", OBJ__ini=rt(DASHES, "NVid=259", "MaxHP=6")),
                  "b": mod("B", OBJ__ini=rt(DASHES, "NVid=260", "MaxSpeed=1", DASHES, "NVid=260", "MaxSpeed=2")),
                  "c": mod("C", OBJ__ini=rt(DASHES, "NVid=258", "MaxHP=9")), "d": mod("D", objects__tsv="nvid\tmaxHp\n258\t8\n")},
                 {"a": "not loaded - OBJ.ini:3: MaxHP '6': this mod gives objects 259 maxHp another value already",
                  "b": "not loaded - OBJ.ini:6: MaxSpeed '2': this mod gives objects 260 speed another value already",
                  "c": "on", "d": "not loaded - conflict with c: objects 258 maxHp"}, None),
    "rt-errors": ({"a": mod("A", OBJ__ini=rt("MaxHP=5")),
                   "b": mod("B", OBJ__ini=rt(DASHES, "NVid=258", "MaxHp=5")),
                   "c": mod("C", OBJ__ini=rt(DASHES, "NVid=258", "MaxHP=5", "MaxHP=6")),
                   "d": mod("D", OBJ__ini=rt(DASHES, "MaxHP=5")),
                   "e": mod("E", OBJ__ini=rt(DASHES, "NVid=258", "SizeXYZ=1 2")),
                   "f": mod("F", WEAP__ini=rt(DASHES + "005", "Period=70.5")),
                   "g": mod("G", WEAP__ini=rt(DASHES, "ReloadTime=5")),
                   "h": mod("H", OBJ__ini=rt(DASHES, "NVid=1300", "MaxHP=5")),
                   "i": mod("I", WEAP__ini=rt(DASHES + "055", "ReloadTime=5")),
                   "j": mod("J", CNST__ini=rt("Gravity=5")),
                   "k": mod("K", SFX__ini=rt(DASHES + "001", "Wave=1 2 3 4 5 6 7 8 9")),
                   "l": mod("L", OBJ__ini=rt(DASHES, "NVid=258", "MaxHP 50")),
                   "m": mod("M", OBJ__ini=rt(DASHES, "NVid=258", "Name=x", "MaxHP=abc")),
                   "n": mod("N", OBJ__ini=rt(DASHES, "NVid=258", "ChildVid=" + RT_CHILD.replace("mortar", "nothing"))),
                   "o": mod("O", OBJ__ini=rt(DASHES, "NVid=258") + b"Name=\x98\r\n"),
                   "p": mod("P", OBJ__ini=rt(DASHES, "NVid=258", "Reserved=00ff")),
                   "q": mod("Q", OBJ__ini=rt(DASHES, "NVid=9abc")),
                   "r": mod("R", WEAP__ini=rt(DASHES + "gun", "Period=0x1ffffffff")),
                   "s": mod("S", SFX__ini=rt(DASHES + "x-y", "Priority=300")),
                   "t": mod("T", OBJ__ini=rt(DASHES, "NVid=258", "ForMoveUpDownZ=1")),
                   "u": mod("U", OBJ__ini=rt(DASHES, "NVid=258", "LifeTime=x")),
                   "v": mod("V", WEAP__ini=rt(DASHES + "026", "DefaultBehave=beh_cowardly"))},
                  {"a": "not loaded - OBJ.ini:1: MaxHP= before the first record's ;------------------------- line",
                   "b": "not loaded - OBJ.ini:3: MaxHp is not a field of OBJ.ini",
                   "c": "not loaded - OBJ.ini:4: MaxHP twice in one record",
                   "d": "not loaded - OBJ.ini:1: a record without NVid=",
                   "e": "not loaded - OBJ.ini:3: SizeXYZ needs 3 values, not 2",
                   "f": "not loaded - WEAP.ini:2: Period '70.5': not a whole number (a float's bits)",
                   "g": "not loaded - WEAP.ini:1: a record needs its weapon's number or a name after the dashes",
                   "h": "not loaded - OBJ.ini:2: no object 1300 in the game (a mod's object is named, not numbered)",
                   "i": "not loaded - WEAP.ini:1: no weapon 55 in the game (a mod's is named, not numbered)",
                   "j": "not loaded - CNST.ini:1: Gravity is not a field of CNST.ini",
                   "k": "not loaded - SFX.ini:2: Wave has at most 8 files, not 9",
                   "l": "not loaded - OBJ.ini:3: not a Field=value line",
                   "m": "not loaded - OBJ.ini:4: MaxHP 'abc': not a number",
                   "n": "not loaded - OBJ.ini:3: ChildVid 'nothing': no object nothing in this mod",
                   "o": "not loaded - OBJ.ini:3: a byte (0x98) that code page 1251 does not have",
                   "p": "not loaded - OBJ.ini:3: Reserved '00ff': needs 16 bytes in hex",
                   "q": "not loaded - OBJ.ini:2: NVid '9abc' is not a number nor a name",
                   "r": "not loaded - WEAP.ini:2: Period '0x1ffffffff': does not fit in 32 bits",
                   "s": "not loaded - SFX.ini:2: Priority '300': is a byte, 0-255",
                   "t": "not loaded - OBJ.ini:3: ForMoveUpDownZ needs 2 values, not 1",
                   "u": "not loaded - OBJ.ini:3: LifeTime 'x': not a number",
                   "v": "not loaded - WEAP.ini:2: DefaultBehave 'beh_cowardly': 'beh_cowardly' is not a behaviour"}, None),
}


def restool_form(folder):
    """A mod's tables as RESTool's files ({file name: text}), for the test that the two forms load alike: each
    objects.tsv row a record of the fields its cells give whole, the 17 values of an animations column from the
    object's animations.tsv rows (0 where it has none: right for a mod's new objects, which start at 0), a weapon or a
    sound a record with its key after the dashes. Only for that test: a row that gives a part of a field (sizeX
    alone) loses it, and a change to a game object's animations would set the ones it does not list to 0."""
    def table(name):
        path = os.path.join(folder, name + ".tsv")
        return res_tool.load_tsv(path) if os.path.isfile(path) else ([], [])

    def text(v):
        return v.replace("|", "+")
    out = {}
    _, objects = table("objects")
    anim_columns, anims = table("animations")
    lines = []
    for _, row in objects:
        lines += [DASHES + " ", "NVid=" + row["nvid"]]
        rows = [r for _, r in anims if r["nvid"] == row["nvid"]]
        for field, _, count, columns in res_tool.RT_OBJ[1:]:
            if count == 17:
                if rows and columns[0] in anim_columns:
                    values = ["0"] * 17
                    for r in rows:
                        values[res_tool.anim_index(r["anim"])] = r[columns[0]] or "0"
                    lines.append(f"{field}={res_tool.RT_LEAD[field]}" + "\t".join(values))
            elif field in res_tool.RT_UNKNOWN_54:
                raw = bytes.fromhex(row.get("unknown_54", ""))
                if raw:
                    at, kind = res_tool.RT_UNKNOWN_54[field]
                    lines.append(f"{field}=" + (raw[12:].hex() if field == "Reserved" else " ".join(
                        res_tool.rt_show(kind, raw[at + 4 * i:at + 4 * i + 4]) for i in range(count))))
            elif all(row.get(c, "") != "" for c in columns):
                lines.append(f"{field}={res_tool.RT_LEAD.get(field, '')}" + " ".join(text(row[c]) for c in columns))
    if objects:
        out["OBJ.ini"] = lines
    _, weapons = table("weapons")
    lines = []
    for _, row in weapons:
        lines.append(DASHES + row["index"])
        for field, _, column in res_tool.RT_WEAP:
            if row.get(column, "") != "":
                v = row[column]
                if field == "Period":
                    v = str(struct.unpack("<i", res_tool.mod_cell("f", v))[0])
                lines.append(f"{field}={text(v)}")
    if weapons:
        out["WEAP.ini"] = lines
    _, sounds = table("sounds")
    lines = []
    for _, row in sounds:
        lines.append(DASHES + row["index"])
        if row.get("param", "") != "":
            lines.append("Priority=" + row["param"])
        files = [row.get(f"file{i + 1}", "") for i in range(res_tool.SOUND_FILES)]
        if any(files):
            lines.append("Wave=" + "".join(f + " " for f in files))
    if sounds:
        out["SFX.ini"] = lines
    _, constants = table("constants")
    if constants:
        out["CNST.ini"] = [f"{res_tool.RT_CONSTANTS[int(r['index'])]}={r['value']}" for _, r in constants]
    return {name: rt(*lines) for name, lines in out.items()}


def check_restool_files(res_path, sample=None):
    """Our writer of RESTool's files and our reader: the game's objects.res written and read back is the same file;
    with `sample` (a folder RESTool's Unpack wrote for that objects.res), our files equal it byte for byte - with its
    own text before the first record and its own line after each OBJ.ini record, taken from it, as ours are not its
    words - and its files read back give that objects.res. Returns the problems."""
    data = open(res_path, "rb").read()
    problems = []
    if res_tool.restool_data(res_tool.restool_files(data)) != data:
        problems.append("our RESTool files do not read back to the same objects.res")
    if not sample:
        return problems
    theirs = res_tool.rt_files_of(sample)
    heads, legend = {}, None
    for fname, content in theirs.items():
        lines = content.split(b"\r\n")
        first = next(i for i, l in enumerate(lines) if l.startswith(b";-") or (fname == "CNST.ini" and b"=" in l and l[:1] != b"["))
        heads[fname] = b"".join(l + b"\r\n" for l in lines[:first])
        if fname == "OBJ.ini":
            legend = lines[first + len(res_tool.RT_OBJ) + 1].decode("cp1251")
    ours = res_tool.restool_files(data, heads, legend)
    for fname in ours:
        if fname not in theirs:
            problems.append(f"the sample has no {fname}")
        elif ours[fname] != theirs[fname]:
            a, b = ours[fname].split(b"\r\n"), theirs[fname].split(b"\r\n")
            at = next((i for i, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
            problems.append(f"{fname} differs from the sample at line {at + 1}")
        else:
            print(f"    {fname}: {len(ours[fname])} bytes, the same as the sample's")
    if len(theirs) == 4 and res_tool.restool_data(theirs) != data:
        problems.append("the sample does not read back to the same objects.res")
    elif len(theirs) == 4:
        print(f"    the sample read back: {len(data)} bytes, the same objects.res")
    return problems


def restool_case_checks(case, py):
    """The values a RESTool case must give, beyond the report (the problems)."""
    if case != "rt-good" or not py[2]:
        return []
    t = res_tool.read_tables(py[2])
    objects = {r["nvid"]: r for r in t["objects"]}
    anims = {(r["nvid"], r["anim"]): r for r in t["animations"]}
    w26, gun = t["weapons"][26], t["weapons"][-1]
    boom, s11 = t["sounds"][-1], t["sounds"][11]
    got = (objects["258"]["maxHp"], objects["258"]["name"], objects["1300"]["weaponIndex"], objects["1300"]["sizeZ"],
           objects["1300"]["moveMask"], objects["1300"]["unknown_54"][:24], objects["1300"]["gammaB"], objects["1300"]["imageFile"],
           anims[("1300", "FIGHT")]["sfx"], anims[("1300", "DEATH")]["childNvid"], w26["reloadTime"], gun["lifeTime"], gun["ammo"],
           gun["behave"], gun["iconFrame"], gun["priority"], gun["unknown_40"], boom["file1"], boom["file2"], s11["param"],
           s11["file3"], t["constants"][2]["value"], t["constants"][20]["value"])
    want = ("50", "мортира", "55", "20", "0x17", "0000c03f0000004007000000", "-5", r"mods\a\vid\own.vid", "164", "1300", "9000",
            "999999", "20", "beh_aggressive|beh_active", "15", "3", "70", r"mods\a\wav\boom.wav", r"wav\001.wav", "60", "", "200",
            str(0xDD01))
    return [] if got == want else [f"values not as written: {got}"]


def restool_cases(res_path, work, sample):
    """The RESTool checks beyond CASES: our files of the game written and read back (and compared with `sample`, a
    folder RESTool wrote, when given); the whole game's files as a mod - every value set to itself; each example mod
    in RESTool's form loading as its tables do (the same bytes, the same names and numbers). (cases, failures)."""
    count, failures = 0, 0

    def report(case, problems, lines=()):
        print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
        for line in lines:
            print("    " + line)
        return bool(problems)
    print("restool-files:")
    problems = check_restool_files(res_path, sample)
    count, failures = count + 1, failures + report("restool-files", problems)
    data = open(res_path, "rb").read()
    whole = os.path.join(work, "restool-whole-game")
    write_case(whole, {"game": dict(mod("Game"), **{f: b for f, b in res_tool.restool_files(data).items()})})
    c, py = run_case(res_path, whole, work, None)
    problems = [] if c == py else ["C++ and Python differ"]
    if py[2] != data:
        problems.append("the game's own values as a mod changed the file")
    count, failures = count + 1, failures + report("restool-whole-game", problems, py[0])
    examples = os.path.join(REPO, "examples", "mods")
    for name in sorted(os.listdir(examples)) if os.path.isdir(examples) else []:
        case = "restool-example-" + name
        forms = {}
        for form in ("tables", "restool"):
            folder = os.path.join(work, case, form)
            if os.path.isdir(folder):
                shutil.rmtree(folder)
            shutil.copytree(os.path.join(examples, name), os.path.join(folder, name))
            if form == "restool":
                files = restool_form(os.path.join(folder, name))
                for table in res_tool.MOD_TABLES:
                    if os.path.isfile(os.path.join(folder, name, table + ".tsv")):
                        os.remove(os.path.join(folder, name, table + ".tsv"))
                for fname, content in files.items():
                    open(os.path.join(folder, name, fname), "wb").write(content)
            forms[form] = run_case(res_path, folder, work, None)
        problems = []
        for form, (c, py) in forms.items():
            if c != py:
                problems.append(f"{form}: C++ and Python differ")
            if not py[0][0].startswith(f"{name}: on"):
                problems.append(f"{form}: {py[0][0]}")
        if forms["tables"][1][2] != forms["restool"][1][2] or forms["tables"][1][1] != forms["restool"][1][1]:
            problems.append("the two forms do not give the same objects.res and numbers")
        count, failures = count + 1, failures + report(case, problems, forms["restool"][1][0] + forms["restool"][1][1])
    return count, failures


def own_vid(name, version):
    """A mod with a picture of its own (vid\\own.vid) and the version given."""
    return {"mod.ini": f"[mod]\nname={name}\nversion={version}\n", "objects.tsv": mortar().replace("vid\\258.vid", "vid\\own.vid"),
            "vid/own.vid": b"not a picture"}


# Mods the maps bring along (maps\<map>\mods\<id>\): case -> ({"mods": {folder: files}, "maps": {map: {folder: files}}},
# {folder: the start of its report line}, [the notes' starts], the imageFile expected for 1300 or None)
MAP_CASES = {
    "map-only": ({"mods": {}, "maps": {"m1": {"g": own_vid("G", "1.0")}}},
                 {"g": "on - 1 new objects, 0 new weapons, 0 new sounds, 12 values - no animation rows, so STAND 1 (a frame a direction): mortar - with the map m1"}, [], r"maps\m1\mods\g\vid\own.vid"),
    "map-tie": ({"mods": {"g": own_vid("G", "1.0")}, "maps": {"m1": {"g": own_vid("G", "1.0")}}},
                {"g": "on - 1 new objects"}, ["g: its copy with the map m1 is not used - the one of mods\\ is (the same version 1.0)"],
                r"mods\g\vid\own.vid"),
    "map-newer": ({"mods": {"g": own_vid("G", "1.0")}, "maps": {"m1": {"g": own_vid("G", "1.0")}, "m2": {"g": own_vid("G", "1.10")}}},
                  {"g": "on - 1 new objects, 0 new weapons, 0 new sounds, 12 values - no animation rows, so STAND 1 (a frame a direction): mortar - with the map m2"},
                  ["g: its copy with the map m1 is not used - the one of mods\\ is (the same version 1.0)",
                   "g: its copy in mods\\ is not used - the one with the map m2 is (version 1.10, that one 1.0)"],
                  r"maps\m2\mods\g\vid\own.vid"),
    "map-no-map": ({"mods": {}, "maps": {"m1": {"g": own_vid("G", "1.0")}}}, {}, [], None),
    # the maps of the players' campaigns (maps\custom_story\<campaign>\<map>, and a campaign at the old place); a
    # map in maps\custom_story\ outside a campaign (no campaign.ini) brings nothing
    "map-campaign": ({"mods": {}, "campaigns": ["custom_story\\c1", "oldc"],
                      "maps": {"custom_story\\c1\\M1": {"g": own_vid("G", "1.0")}, "oldc\\M2": {"h": own_vid("H", "1.0")},
                               "custom_story\\loose\\M3": {"k": own_vid("K", "1.0")}}},
                     {"g": "on - 1 new objects, 0 new weapons, 0 new sounds, 12 values - no animation rows, so STAND 1 (a frame a "
                           "direction): mortar - with the map custom_story\\c1\\M1",
                      "h": "on - 1 new objects, 0 new weapons, 0 new sounds, 12 values - no animation rows, so STAND 1 (a frame a "
                           "direction): mortar - with the map oldc\\M2"}, [], r"maps\custom_story\c1\M1\mods\g\vid\own.vid"),
    # the players' maps' folder maps\custom_maps\<map> (docs/dev/maps-folders.md): a map there by its name - its mods'
    # paths are the name's, maps\<map>\mods\...; a map of the same name at the old place is not taken as well; a
    # folder there of a game's name (l01) brings nothing
    "map-custom": ({"mods": {}, "maps": {"custom_maps\\A": {"g": own_vid("G", "1.0")}, "B": {"h": own_vid("H", "1.0")},
                                         "custom_maps\\B": {"j": own_vid("J", "1.0")},
                                         "custom_maps\\l01": {"k": own_vid("K", "1.0")}}},
                   {"g": "on - 1 new objects, 0 new weapons, 0 new sounds, 12 values - no animation rows, so STAND 1 (a frame a "
                         "direction): mortar - with the map A",
                    "j": "on - 1 new objects, 0 new weapons, 0 new sounds, 12 values - no animation rows, so STAND 1 (a frame a "
                         "direction): mortar - with the map B"}, [], r"maps\A\mods\g\vid\own.vid"),
}

VALUES_ONLY = "nvid\tmaxHp\n258\t5\n"   # a mod's objects.tsv that adds no type of its own

# The mods a map uses (mods_merge.h map_mods, res_tool.py map_mods): case -> ({"mods": {folder: files}, "maps": {map:
# {"files": {file: text}, "mods": {folder: files}}}}, the lines of the map m1 expected: "use <id> <copy> <why>",
# "left <id>"). Every map gets its <map>.map.
USE_CASES = {
    "use-objects": ({"mods": {"a": mod("A", objects__tsv=mortar() + "cannon\tc\t0x4\tUNIT\t0x40\t0x17\t1\t1\t1\t1\t26\t1\tx\n"),
                              "b": mod("B", objects__tsv=mortar())},
                     "maps": {"m1": {"files": {"m1.mods": "# a comment\n1300\ta:mortar\r\n1302\tA:cannon\nbad line\n1303\t:x\n",
                                               "m1.lgc": "// no mods named\nSetVid(258, 1);\n"}, "mods": {}}}},
                    ["use a mods\\a its objects: mortar, cannon"]),
    "use-requires": ({"mods": {"base": mod("Base", objects__tsv=mortar()), "user": mod("User", requires="base, other",
                                                                                         objects__tsv=mortar("car")),
                               "other": mod("Other", objects__tsv=VALUES_ONLY), "unused": mod("Unused", requires="base")},
                      "maps": {"m1": {"files": {"m1.mods": "1301\tuser:car\n"}, "mods": {}}}},
                     ["use base mods\\base needed by user", "use other mods\\other needed by user", "use user mods\\user its objects: car"]),
    "use-script-only": ({"mods": {"a": mod("A", objects__tsv=mortar())},
                         "maps": {"m1": {"files": {"m1.lgc": "x = 1300/*g:platform*/; y = -1/*gone:car*/;\n"
                                                             "z = 1300 /*a:b*/; w = abc1300/*a:b*/; v = 12/*no colon*/;\n"
                                                             "u = 12/*a:b c*/; t = 5/* a:mortar */; /* a:mortar */\n",
                                                   "z-extra.lgc": "Car(1301/*g:gear*/, 1300/*G:platform*/);\n",
                                                   "notes.lgc.txt": "1300/*a:mortar*/"}, "mods": {}},
                                  "m2": {"files": {}, "mods": {"g": mod("G", objects__tsv=mortar("platform"))}}}},
                        ["use g maps\\m2\\mods\\g its script: platform, gear", "use gone - its script: car"]),
    "use-getmodvid": ({"mods": {"a": mod("A", objects__tsv=mortar()), "b": mod("B", objects__tsv=mortar())},
                       "maps": {"m1": {"files": {"m1.lgc": 'x = GetModVid("a:mortar"); y = GetModVid ( "b:mortar" );\n'
                                                           'z = MyGetModVid("c:x"); w = GetModVid(name); v = GetModVid("d");\n'
                                                           'u = GetModVid("e:" + n); t = GetModVid("f:car");\n'},
                                       "mods": {}}}},
                      ["use a mods\\a its script: mortar", "use b mods\\b its script: mortar", "use f - its script: car"]),
    "use-json": ({"mods": {"jm": jmod("JM", objects__car='{"format": 1}')},
                  "maps": {"m1": {"files": {"m1.mods": "1300\tjm:car\n"},
                                  "mods": {"json-new": jmod("New", objects__x='{"format": 1}'),
                                           "json-change": jmod("Change", objects__x='{"format": 1, "changes": "game:258", "maxHp": 5}'),
                                           "json-part": jmod("Part", objects__x='{"format": 1, "changes": "game:258", '
                                                                                '"animations": {"DEATH": {"childNvid": {"maxHp": 1}}}}'),
                                           "json-bad": jmod("Bad", objects__x='{"format": 1,'),
                                           "only-json": {"mod.json": MJ % "Only"}}}}},
                 ["use jm mods\\jm its objects: car",
                  "use json-bad maps\\m1\\mods\\json-bad kept - in the map's mods folder, it adds no object type",
                  "use json-change maps\\m1\\mods\\json-change kept - in the map's mods folder, it adds no object type",
                  "use only-json maps\\m1\\mods\\only-json kept - in the map's mods folder, it adds no object type",
                  "left json-new", "left json-part"]),
    "use-leftover": ({"mods": {"used": {"mod.ini": "[mod]\nname=Used\nversion=1.1\n", "objects.tsv": mortar()},
                               "dep": mod("Dep", objects__tsv=mortar())},
                      "maps": {"m1": {"files": {"m1.mods": "1300\tused:mortar\n"},
                                      "mods": {"used": mod("Used", objects__tsv=mortar()),
                                               "unused": mod("Unused", objects__tsv=mortar()),
                                               "values": mod("Values", requires="dep", objects__tsv=VALUES_ONLY),
                                               "plain": mod("Plain"),
                                               "named": mod("Named", objects__tsv="nvid\tmaxHp\ndep:mortar\t5\n258\t6\n"),
                                               "_hidden": mod("Hidden", objects__tsv=mortar()),
                                               "rt-new": {"mod.ini": "[mod]\nname=Rt new\n",
                                                          "OBJ.ini": ";-------------------------\r\nNVid=cart\r\nMaxHP=5\r\n"},
                                               "rt-values": {"mod.ini": "[mod]\nname=Rt values\n",
                                                             "OBJ.ini": ";-------------------------\r\nNVid=258\r\nMaxHP=5\r\n"},
                                               "no-ini": {"objects.tsv": mortar()}}}}},
                     ["use dep mods\\dep needed by values", "use named maps\\m1\\mods\\named kept - in the map's mods folder, it adds no object type",
                      "use plain maps\\m1\\mods\\plain kept - in the map's mods folder, it adds no object type",
                      "use rt-values maps\\m1\\mods\\rt-values kept - in the map's mods folder, it adds no object type",
                      "use used mods\\used its objects: mortar",
                      "use values maps\\m1\\mods\\values kept - in the map's mods folder, it adds no object type", "left rt-new",
                      "left unused"]),
}


# A mod's scripts (src/LocoFix/mod_scripts.h, res_tool.py prepare_mod_scripts): case -> ({folder: files}, the lines the
# output must hold). Both print "script <id>: ready | left out - <why> | none", the globals, the mods built on, the entry
# functions, the notes, each ready file's renamed text ("  | " lines) and the level file of every ready mod; the two
# outputs are compared word for word.
LIGHTS = r"""// lights driven by day and night; a "string with MapLoop and count" stays as it is
#include "helpers.lgc"
#define LIGHT_EVERY 2
int count = 0, *where, lamps[4] = {0, 0, 0, 0};
string label = "MapInit: not renamed in a text";
MapInit()
{
  int i;
  light = GetModVid("glow");          /* its own type: completed */
  other = GetModVid("base-mod:glow"); // another mod's, as written
  for (i = 0; i < 4; i++) lamps[i] = 1305/*test-plants:glow*/;
}
MapLoop()
{
  static int n;
  if (!OneTimeInSecond()) return;
  n++;
  if (n % LIGHT_EVERY) goto done;
  count = Lamps(count, 'c');
done:
  Log("tick");
}
"""
HELPERS = r"""int light, other;
Lamps(int c, int sign)
{
  int i;
  for (i = 0; i < 4; i++) c = c + 1;
  return c;
}
"""
SCRIPT_CASES = {
    "script-good": ({"test-plants": mod("Test plants", objects__tsv=mortar("glow"),
                                        **{"scripts/lights.lgc": LIGHTS, "scripts/helpers.lgc": HELPERS})},
                    ["script test-plants: ready", "  globals: light, other, Lamps, LIGHT_EVERY, count, where, lamps, label, MapInit, MapLoop",
                     "  entries: MapInit MapLoop", "  file helpers.lgc:", "  file lights.lgc:",
                     '  | /*#include "helpers.lgc"*/',
                     "  | int mod_test_plants__count = 0, *mod_test_plants__where, mod_test_plants__lamps[4] = {0, 0, 0, 0};",
                     '  | string mod_test_plants__label = "MapInit: not renamed in a text";',
                     '  |   mod_test_plants__light = GetModVid("test-plants:glow");          /* its own type: completed */',
                     '  |   mod_test_plants__other = GetModVid("base-mod:glow"); // another mod\'s, as written',
                     "  |   for (mod_test_plants__i = 0; mod_test_plants__i < 4; mod_test_plants__i++) mod_test_plants__lamps[mod_test_plants__i] = 1305/*test-plants:glow*/;",
                     "  |   if (mod_test_plants__n % mod_test_plants__LIGHT_EVERY) goto mod_test_plants__done;",
                     "  |   mod_test_plants__count = mod_test_plants__Lamps(mod_test_plants__count, 'c');",
                     "  | mod_test_plants__done:",
                     "  | mod_test_plants__Lamps(int mod_test_plants__c, int mod_test_plants__sign)",
                     "  mod_test_plants__MapLoop();"]),
    # two mods with the same names: each its own prefix; ids differing only by - and _: the later one's script left out
    "script-same-names": ({"a": mod("A", **{"scripts/s.lgc": "int count;\nMapLoop() { count++; }\n"}),
                           "b": mod("B", **{"scripts/s.lgc": "int count;\nMapLoop() { count--; }\n"}),
                           "gear-car": mod("Gear", **{"scripts/s.lgc": "MapInit() {}\n"}),
                           "gear_car": mod("Gear 2", **{"scripts/s.lgc": "MapInit() {}\n"})},
                          ["script a: ready", "script b: ready", "  | int mod_a__count;", "  | int mod_b__count;",
                           "script gear-car: ready",
                           "script gear_car: left out - its names would be written mod_gear_car__<name>, as those of gear-car are - "
                           "the two mods' ids differ only by - and _ (or capitals): one of the folders must be renamed",
                           "  iff(1) mod_gear_car__MapInit();", "  mod_a__MapLoop();", "  mod_b__MapLoop();"]),
    # read as the engine reads it: "/*/" is a whole comment, '\' one character - what follows is code, and refused
    "script-lexer": ({"cmt": mod("Cmt", **{"scripts/c.lgc": "MapInit()\n{\n  /*/ FCreate(\"x.txt\"); /* */\n}\n"}),
                      "chr": mod("Chr", **{"scripts/h.lgc": "MapInit()\n{\n  int c; c='\\'; c=FCreate(\"x.txt\");\n}\n"}),
                      "str": mod("Str", **{"scripts/s.lgc": "MapInit()\n{\n  Log(\"a\nb\"); Log(\"c\");\n}\n"})},
                     ["script cmt: left out - scripts\\c.lgc:3: FCreate - a mod's script may not use what differs from one "
                      "player's computer to another's (keys, mouse, screen, files, registry, language, music, real time, the mods "
                      "list)",
                      "script chr: left out - scripts\\h.lgc:3: FCreate - a mod's script may not use what differs from one "
                      "player's computer to another's (keys, mouse, screen, files, registry, language, music, real time, the mods "
                      "list)"]),
    # what a mod's script may not do: each leaves its script out (the mod itself loads)
    "script-refused": ({"keys": mod("Keys", **{"scripts/k.lgc": "MapLoop()\n{\n  if (GetKey() == 32) Log(\"space\");\n}\n"}),
                        "reg": mod("Reg", **{"scripts/r.lgc": "MapInit()\n{\n  string s;\n  s = GetReg(\"a\", \"b\", \"c\");\n}\n"}),
                        "ext": mod("Ext", **{"scripts/e.lgc": "extern Mine(int x) 255;\nMapInit() { Mine(1); }\n"}),
                        "inc": mod("Inc", **{"scripts/i.lgc": "#include \"maps\\script\\header.lgc\"\nMapInit() {}\n"}),
                        "pre": mod("Pre", **{"scripts/p.lgc": "int mod_x__y;\n"}),
                        "use": mod("Use", **{"scripts/u.lgc": "MapInit() { mod_a__count = 1; }\n"}),
                        "arg": mod("Arg", **{"scripts/a.lgc": "MapLoop(int x) {}\n"}),
                        "evt": mod("Evt", **{"scripts/v.lgc": "UnitCreated(int unit) {}\nF1305_0(int u) {}\nMapInit() {}\n"}),
                        "own": mod("Own", **{"scripts/o.lgc": "int GetKey;\nMapInit() { GetKey = 1; }\n"}),
                        "ifdef": mod("Ifdef", **{"scripts/d.lgc": "MapInit()\n{\n#ifdef MOD_keys\n  Log(\"keys too\");\n#endif\n}\n"})},
                       ["script keys: left out - scripts\\k.lgc:3: GetKey - a mod's script may not use what differs from one player's "
                        "computer to another's (keys, mouse, screen, files, registry, language, music, real time, the mods list)",
                        "script reg: left out - scripts\\r.lgc:4: GetReg - a mod's script may not use what differs from one player's "
                        "computer to another's (keys, mouse, screen, files, registry, language, music, real time, the mods list)",
                        "script ext: left out - scripts\\e.lgc:1: extern: a mod's script declares no engine functions - the game's "
                        "and OpenLocoland's are there already",
                        "script inc: left out - scripts\\i.lgc:1: #include \"maps\\script\\header.lgc\": a mod's script includes "
                        "only its own files of its scripts folder (the game's script functions are there already)",
                        "script pre: left out - it declares mod_x__y - names beginning with mod_ or MOD_ are OpenLocoland's, for "
                        "the mods' scripts",
                        "script use: left out - scripts\\u.lgc:1: mod_a__count - another mod's names are written <id>::<name>, "
                        "for a mod in its depends",
                        "script arg: left out - scripts\\a.lgc:1: MapLoop(): the entry functions take no parameters",
                        "script evt: ready",
                        "  note: scripts\\v.lgc:1: UnitCreated() is named like an engine event - in a mod's script it is an "
                        "ordinary function, which the engine never calls",
                        "  note: scripts\\v.lgc:2: F1305_0() is named like an engine event - in a mod's script it is an "
                        "ordinary function, which the engine never calls",
                        "script own: ready", "  | int mod_own__GetKey;",
                        "script ifdef: ready", "  | #ifdef MOD_keys", "#define MOD_keys 1"]),
    # own includes: each file once, the included one first; a circle; a file of mod.json's list that is not there
    "script-include": ({"order": mod("Order", **{"scripts/a.lgc": "#include \"c.lgc\"\nA() { C(); }\n",
                                               "scripts/b.lgc": "#include \"scripts\\a.lgc\"\n#include \"c.lgc\"\nMapInit() { A(); }\n",
                                               "scripts/c.lgc": "C() {}\n"}),
                        "circle": mod("Circle", **{"scripts/a.lgc": "#include \"b.lgc\"\n", "scripts/b.lgc": "#include \"a.lgc\"\n"}),
                        "listed": jmod("Listed", '{"format": 1, "scripts": ["second.lgc", "first.lgc"]}',
                                       **{"scripts/first.lgc": "First() {}\n", "scripts/second.lgc": "MapInit() {}\n",
                                          "scripts/spare.lgc": "Spare() {}\n"}),
                        "missing": jmod("Missing", '{"format": 1, "scripts": ["gone.lgc"]}', **{"scripts/here.lgc": "MapInit() {}\n"}),
                        "badlist": jmod("Badlist", '{"format": 1, "scripts": ["..\\\\x.lgc"]}')},
                       ["script order: ready", "  globals: C, A, MapInit",
                        "script circle: left out - #include goes round in a circle: a.lgc, b.lgc, a.lgc",
                        "script listed: ready", "  globals: MapInit, First",
                        "  note: scripts\\spare.lgc is not in mod.json's scripts - it is not joined",
                        "script missing: left out - mod.json: scripts: 'gone.lgc' is not in its scripts folder",
                        '#include "mods\\.merged\\scripts\\order\\c.lgc"', '#include "mods\\.merged\\scripts\\order\\a.lgc"',
                        '#include "mods\\.merged\\scripts\\order\\b.lgc"',
                        '#include "mods\\.merged\\scripts\\listed\\second.lgc"', '#include "mods\\.merged\\scripts\\listed\\first.lgc"']),
    # building on another mod's script: a library with no objects, a mod on it, one more on that (three deep), a mod that
    # names a library it does not depend on, a name the library does not declare, a library whose script is left out
    "script-depends": ({"glow-lib": mod("Glow library", **{"scripts/lib.lgc": "#define GLOW_ON 1\nint glows;\nLightOn(int x) "
                                                                              "{ int k; k = x; glows++; return k; }\nMapInit() {}\n"}),
                        "plants": mod("Plants", requires="glow-lib", objects__tsv=mortar("glow"),
                                      **{"scripts/p.lgc": "Bloom(int x) { return glow_lib::LightOn(x) + glow_lib::GLOW_ON; }\n"
                                                          "MapLoop() { Bloom(glow_lib::glows); }\n"}),
                        "garden": mod("Garden", requires="plants", **{"scripts/g.lgc": "MapLoop() { plants::Bloom(1); }\n"}),
                        "stranger": mod("Stranger", **{"scripts/s.lgc": "MapLoop() { glow_lib::LightOn(1); }\n"}),
                        "typo": mod("Typo", requires="glow-lib", **{"scripts/t.lgc": "MapLoop() { glow_lib::LightOff(1); }\n"}),
                        "inner": mod("Inner", requires="glow-lib", **{"scripts/n.lgc": "MapLoop() { glow_lib::k = 1; }\n"}),
                        "broken": mod("Broken", **{"scripts/b.lgc": "extern X() 255;\nHelp() {}\n"}),
                        "on-broken": mod("On broken", requires="broken", **{"scripts/o.lgc": "MapLoop() { broken::Help(); }\n"}),
                        "on-none": mod("On none", requires="garden-tools", **{"scripts/o.lgc": "MapLoop() {}\n"}),
                        "garden-tools": mod("Tools", objects__tsv=mortar("rake")),
                        "on-tools": mod("On tools", requires="garden-tools", **{"scripts/o.lgc": "MapLoop() { garden_tools::Rake(); }\n"})},
                       ["script glow-lib: ready", "  globals: GLOW_ON, glows, LightOn, MapInit",
                        "script plants: ready", "  needs: glow-lib",
                        "  | mod_plants__Bloom(int mod_plants__x) { return mod_glow_lib__LightOn(mod_plants__x) + mod_glow_lib__GLOW_ON; }",
                        "script garden: ready", "  | mod_garden__MapLoop() { mod_plants__Bloom(1); }",
                        "script stranger: left out - scripts\\s.lgc:1: glow_lib::LightOn - the mod glow_lib is not in stranger's "
                        "depends (requires=) nor in its optional mods",
                        "script typo: left out - scripts\\t.lgc:1: glow_lib::LightOff - the scripts of glow-lib declare no LightOff "
                        "at the top level",
                        "script inner: left out - scripts\\n.lgc:1: glow_lib::k - the scripts of glow-lib declare no k at the top level",
                        "script on-broken: left out - scripts\\o.lgc:1: broken::Help - the script of broken is left out, so "
                        "on-broken cannot build on it",
                        "script on-none: ready",
                        "script on-tools: left out - scripts\\o.lgc:1: garden_tools::Rake - the mod garden_tools has no script in "
                        "use for on-tools to build on"]),
}


# Which mods' scripts a level joins (mod_scripts.h level_mods, res_tool.py level_mods): case -> ({"mods": {folder: files},
# "maps": {map: {"files": {file: text}, "mods": {folder: files}}}}, the file the level of maps\m1\m1.map gets, line for
# line, or ["no mods' scripts"]). A map uses a mod by its objects (m1.mods), its script's tags or GetModVid, and what
# those require; the level takes also what they build on.
LIB = mod("Glow library", **{"scripts/lib.lgc": "int glows;\nLightOn(int x) { glows++; return x; }\nMapInit() {}\n"})
PLANTS = mod("Plants", requires="glow-lib", objects__tsv=mortar("glow"),
             **{"scripts/p.lgc": "Bloom(int x) { return glow_lib::LightOn(x); }\nMapLoop() { Bloom(1); }\n"})
GARDEN = mod("Garden", requires="plants", objects__tsv=mortar("rake"), **{"scripts/g.lgc": "MapLoop() { plants::Bloom(2); }\n"})
LEVEL_CASES = {
    # three deep, a library with scripts and no objects at the bottom, the map naming only the top one
    "level-chain": ({"mods": {"glow-lib": LIB, "plants": PLANTS, "garden": GARDEN,
                              "other": mod("Other", objects__tsv=mortar("pot"), **{"scripts/o.lgc": "MapLoop() {}\n"})},
                     "maps": {"m1": {"files": {"m1.mods": "1301\tgarden:rake\n"}, "mods": {}}}},
                    ["// The mods' scripts of maps\\m1\\m1.map (written by OpenLocoland; docs/dev/mods.md \"A mod's script\")",
                     "#define MODS_TACT 1", "#define MOD_glow_lib 1", "#define MOD_plants 1", "#define MOD_garden 1",
                     '#include "mods\\.merged\\scripts\\glow-lib\\lib.lgc"', '#include "mods\\.merged\\scripts\\plants\\p.lgc"',
                     '#include "mods\\.merged\\scripts\\garden\\g.lgc"', "extern ModScriptsStarted() 229;", "ModsTact()", "{",
                     "  iff(1) mod_glow_lib__MapInit();", "  iff(1) ModScriptsStarted();", "  mod_plants__MapLoop();",
                     "  mod_garden__MapLoop();", "}"]),
    # the map uses nothing; a mod with a script that no map of it uses is not joined
    "level-none": ({"mods": {"glow-lib": LIB, "plants": PLANTS},
                    "maps": {"m1": {"files": {"m1.lgc": "// nothing of a mod\n"}, "mods": {}}}},
                   ["no mods' scripts"]),
    # by the script's GetModVid, a mod of the map's own folder; a mod gone and one switched off join nothing
    "level-script-and-map": ({"mods": {"glow-lib": LIB, "off": dict(mod("Off", objects__tsv=mortar("x"),
                                                                        **{"scripts/o.lgc": "MapLoop() {}\n"}),
                                                                    **{"mod.ini": "[mod]\nname=Off\nenabled=0\n"})},
                              "maps": {"m1": {"files": {"m1.lgc": 'x = GetModVid("plants:glow"); y = GetModVid("off:x");\n'
                                                                  "z = 1305/*gone:car*/;\n"},
                                              "mods": {"plants": PLANTS}}}},
                             ["// The mods' scripts of maps\\m1\\m1.map (written by OpenLocoland; docs/dev/mods.md \"A mod's script\")",
                              "#define MODS_TACT 1", "#define MOD_glow_lib 1", "#define MOD_plants 1",
                              '#include "mods\\.merged\\scripts\\glow-lib\\lib.lgc"', '#include "mods\\.merged\\scripts\\plants\\p.lgc"',
                              "extern ModScriptsStarted() 229;", "ModsTact()", "{", "  iff(1) mod_glow_lib__MapInit();",
                              "  iff(1) ModScriptsStarted();", "  mod_plants__MapLoop();", "}"]),
    # a used mod whose script is refused: nothing to join
    "level-refused": ({"mods": {"keys": mod("Keys", objects__tsv=mortar("k"), **{"scripts/k.lgc": "MapLoop() { GetKey(); }\n"})},
                       "maps": {"m1": {"files": {"m1.mods": "1300\tkeys:k\n"}, "mods": {}}}},
                      ["no mods' scripts"]),
}
# an optional mod: its script first when it is there, its names inside #ifdef MOD_<id> skipped when it is not
WEATHER = mod("Weather", **{"scripts/w.lgc": "Rain() { return 1; }\n"})
OPT_GARDEN = dict(mod("Garden", objects__tsv=mortar("rake"), **{"scripts/g.lgc": "MapLoop()\n{\n#ifdef MOD_weather\n  weather::Rain();\n#endif\n}\n"}),
                  **{"mod.ini": INI.format("Garden") + "optional=weather\n"})
LEVEL_CASES["level-optional"] = ({"mods": {"weather": WEATHER, "garden": OPT_GARDEN},
                                  "maps": {"m1": {"files": {"m1.mods": "1300\tgarden:rake\n"}, "mods": {}}}},
                                 ["// The mods' scripts of maps\\m1\\m1.map (written by OpenLocoland; docs/dev/mods.md \"A mod's script\")",
                                  "#define MODS_TACT 1", "#define MOD_weather 1", "#define MOD_garden 1",
                                  '#include "mods\\.merged\\scripts\\weather\\w.lgc"', '#include "mods\\.merged\\scripts\\garden\\g.lgc"',
                                  "extern ModScriptsStarted() 229;", "ModsTact()", "{", "  iff(1) ModScriptsStarted();",
                                  "  mod_garden__MapLoop();", "}"])
LEVEL_CASES["level-optional-absent"] = ({"mods": {"garden": OPT_GARDEN},
                                         "maps": {"m1": {"files": {"m1.mods": "1300\tgarden:rake\n"}, "mods": {}}}},
                                        ["// The mods' scripts of maps\\m1\\m1.map (written by OpenLocoland; docs/dev/mods.md \"A mod's script\")",
                                         "#define MODS_TACT 1", "#define MOD_garden 1",
                                         '#include "mods\\.merged\\scripts\\garden\\g.lgc"',
                                         "extern ModScriptsStarted() 229;", "ModsTact()", "{", "  iff(1) ModScriptsStarted();",
                                         "  mod_garden__MapLoop();", "}"])
# "everyMap" (changes.md 554): its script joins a level whose map uses nothing of it - with what it builds on -, and a
# mod without the key does not; never the main menu or the intro
LIGHTS = jmod("Lights", '{"format": 1, "everyMap": true, "openlocoland": "0.2.15-beta.5", "depends": ["glow-lib"]}',
              **{"scripts/l.lgc": "MapInit() { glow_lib::LightOn(1); }\nMapLoop() {}\n"})
LEVEL_CASES["level-every-map"] = ({"mods": {"glow-lib": LIB, "lights": LIGHTS, "plants": PLANTS},
                                   "maps": {"m1": {"files": {"m1.lgc": "// nothing of a mod\n"}, "mods": {}}}},
                                  ["// The mods' scripts of maps\\m1\\m1.map (written by OpenLocoland; docs/dev/mods.md \"A mod's script\")",
                                   "#define MODS_TACT 1", "#define MOD_glow_lib 1", "#define MOD_lights 1",
                                   '#include "mods\\.merged\\scripts\\glow-lib\\lib.lgc"', '#include "mods\\.merged\\scripts\\lights\\l.lgc"',
                                   "extern ModScriptsStarted() 229;", "ModsTact()", "{", "  iff(1) mod_glow_lib__MapInit();",
                                   "  iff(1) mod_lights__MapInit();", "  iff(1) ModScriptsStarted();", "  mod_lights__MapLoop();", "}"])
LEVEL_CASES["level-every-map-menu"] = ({"map": "menu", "mods": {"glow-lib": LIB, "lights": LIGHTS},
                                        "maps": {"menu": {"files": {"menu.lgc": "// the main menu\n"}, "mods": {}}}},
                                       ["no mods' scripts"])


def level_case(res_path, work, case, layout, expected):
    """One case of LEVEL_CASES: both give the same level file, the one expected."""
    game = os.path.join(work, case)
    if os.path.isdir(game):
        shutil.rmtree(game)
    mods_dir, maps_dir = os.path.join(game, "mods"), os.path.join(game, "maps")
    write_case(mods_dir, layout["mods"])
    os.makedirs(mods_dir, exist_ok=True)
    for m, parts in layout["maps"].items():
        write_case(os.path.join(maps_dir, m, "mods"), parts["mods"])
        os.makedirs(os.path.join(maps_dir, m), exist_ok=True)
        for file, content in dict(parts["files"], **{m + ".map": b"MAP"}).items():
            with open(os.path.join(maps_dir, m, file), "wb") as f:
                f.write(content if isinstance(content, bytes) else content.encode("utf-8"))
    name = layout.get("map", "m1")   # "menu" / "logo": no level of play
    r = subprocess.run([TEST_EXE, "--level", res_path, mods_dir, maps_dir, name], capture_output=True, text=True, encoding="latin-1")
    if r.returncode != 0:
        raise SystemExit(f"test_mods.exe --level failed: {r.stderr}")
    c = r.stdout.splitlines()
    sources = res_tool.mod_sources(mods_dir, maps_dir)[0]
    _, _, applied, _ = res_tool.apply_mods(open(res_path, "rb").read(), mods_dir, maps_dir=maps_dir)
    path_of = {s[0]: s[1] for s in sources}
    mods = [res_tool.mod_scripts_input(f, path_of[f], [n for n, _ in added]) for f, added in applied]
    prepared = res_tool.prepare_mod_scripts(mods)
    used, _ = res_tool.map_mods(os.path.join(maps_dir, name), name, sources)
    in_use, joined = res_tool.level_mods(mods, prepared, [u[0] for u in used], name not in ("menu", "logo"))
    py = (res_tool.scripts_level_text(f"maps\\{name}\\{name}.map", in_use, [prepared[k] for k in joined], 229).replace("\r\n", "\n").splitlines()
          if joined else ["no mods' scripts"])
    problems = []
    if c != py:
        problems.append("the files differ:\n  C++:    " + "\n          ".join(c) + "\n  Python: " + "\n          ".join(py))
    if py != expected:
        problems.append("expected:\n          " + "\n          ".join(expected))
    print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
    for line in py:
        print("    " + line)
    return not problems


def scripts_case(res_path, work, case, mods, expected):
    """One case of SCRIPT_CASES: both outputs the same, and holding the lines expected."""
    mods_dir = os.path.join(work, case)
    write_case(mods_dir, mods)
    r = subprocess.run([TEST_EXE, "--scripts", res_path, mods_dir], capture_output=True, text=True, encoding="latin-1")
    if r.returncode != 0:
        raise SystemExit(f"test_mods.exe --scripts failed: {r.stderr}")
    c = r.stdout.splitlines()
    _, _, applied, _ = res_tool.apply_mods(open(res_path, "rb").read(), mods_dir)
    prepared = res_tool.prepare_mod_scripts([res_tool.mod_scripts_input(f, os.path.join(mods_dir, f), [n for n, _ in added])
                                             for f, added in applied])
    py, joined = [], []
    for p in prepared:
        py.append(f"script {p['id']}: " + ("ready" if p["ok"] else f"left out - {p['error']}" if p["error"] else "none"))
        py += [f"  globals: {', '.join(p['globals'])}"] if p["globals"] else []
        py += [f"  needs: {', '.join(p['needs'])}"] if p["needs"] else []
        if p["map_init"] or p["map_loop"]:
            py.append("  entries:" + (" MapInit" if p["map_init"] else "") + (" MapLoop" if p["map_loop"] else ""))
        py += [f"  note: {n}" for n in p["notes"]]
        if not p["ok"]:
            continue
        joined.append(p)
        for f in p["files"]:
            py.append(f"  file {f['name']}:")
            lines = f["text"].split("\n")
            if f["text"].endswith("\n"):
                lines.pop()   # as the C++ side reads them: no line after the last line end
            py += ["  | " + (l[:-1] if l.endswith("\r") else l) for l in lines] if f["text"] else []
    py += ["level:"] + res_tool.scripts_level_text("maps\\test\\test.map", [f for f, _ in applied], joined, 229).replace("\r\n", "\n").splitlines()
    problems = []
    if c != py:
        problems.append("the outputs differ:\n  C++:    " + "\n          ".join(c) + "\n  Python: " + "\n          ".join(py))
    missing = [e for e in expected if e not in py]
    if missing:
        problems.append("not in the output:\n          " + "\n          ".join(missing))
    print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
    for line in py:
        print("    " + line)
    return not problems


def build_test_host():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_mods.cpp")
    headers = [os.path.join(REPO, "src", "LocoFix", h) for h in ("mods_merge.h", "vid_sizes.h", "mod_json.h", "mod_fields.h", "mod_scripts.h",
                                                                 "mods_zips.h", "zip_read.h", "zip_read.cpp")]
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(f) for f in [source] + headers):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_mods.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /std:c++17 "{source}" "{headers[-1]}" /Fe:test_mods.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def write_case(folder, mods):
    if os.path.isdir(folder):
        shutil.rmtree(folder)
    for name, files in mods.items():
        for rel, content in files.items():
            path = os.path.join(folder, name, rel)
            os.makedirs(os.path.dirname(path), exist_ok=True)
            data = content if isinstance(content, bytes) else content.encode("utf-8")
            with open(path, "wb") as f:
                f.write(data)


def thing_line(line):
    """A line test_mods.exe prints of a JSON thing's palette row or name."""
    return (line.startswith("palette ") or line.startswith("name ") or line.startswith("counts ") or line.startswith("damage ")
            or line.startswith("colour "))


def run_case(res_path, mods_dir, work, numbers, maps_dir=None, version=None):
    """(report lines, added lines, bytes or None, number table text, the JSON things' palette and name lines) of both."""
    out_c, out_py = os.path.join(work, "c.res"), os.path.join(work, "py.res")
    num_in, num_c, num_py = (os.path.join(work, n) for n in ("numbers-in.tsv", "numbers-c.tsv", "numbers-py.tsv"))
    for p in (out_c, out_py, num_c, num_py):
        if os.path.exists(p):
            os.remove(p)
    with open(num_in, "w", encoding="utf-8", newline="\n") as f:
        f.write(numbers or "")
    r = subprocess.run([TEST_EXE, res_path, mods_dir, out_c, num_in, num_c] + (["--maps", maps_dir] if maps_dir else []) +
                       (["--version", version] if version else []), capture_output=True, text=True, encoding="utf-8")
    if r.returncode != 0:
        raise SystemExit(f"test_mods.exe failed: {r.stderr}")
    lines = r.stdout.splitlines()
    c = ([l for l in lines if not l.startswith("added ") and not thing_line(l) and not l.startswith("numbering ")], [l for l in lines if l.startswith("added ")],
         open(out_c, "rb").read() if os.path.exists(out_c) else None, open(num_c, "rb").read(), [l for l in lines if thing_line(l)])
    things = {}
    data, report, applied, table = res_tool.apply_mods(open(res_path, "rb").read(), mods_dir, res_tool.read_numbers(num_in), maps_dir,
                                                       os.path.dirname(os.path.abspath(res_path)), version, things)
    res_tool.write_numbers(num_py, table)
    py = (report, [f"added {f}:" + "".join(f" {n}={v}" for n, v in added) for f, added in applied], data, open(num_py, "rb").read(),
          [line for f, _ in applied for line in [f"palette {f}: {i} '{g}' {a}" for i, g, a in things[f][0]] +
           [f"name {f}: {i} {lang} {text}" for i, lang, text in things[f][1]]] +
          [f"counts {n} {a}" for n, a in things.get("#counts", [])] + [f"damage {n} {t}" for n, t in things.get("#damage", [])] +
          [f"colour {n} {t}" for n, t in things.get("#colour", [])])
    return c, py


def size_case(res_path, work, case, mods, expected, sizes):
    """One case of SIZE_CASES: the report exactly as expected, by both alike, and the sizes in the merged file."""
    mods_dir = os.path.join(work, case)
    write_case(mods_dir, mods)
    c, py = run_case(res_path, mods_dir, work, None)
    problems = []
    gap = "\n          "
    if c != py:
        problems.append("C++ and Python differ:\n  C++:    " + gap.join(c[0] + c[1]) + "\n  Python: " + gap.join(py[0] + py[1]))
    if py[0] != expected:
        problems.append("expected:" + gap + gap.join(expected))
    numbers = dict(part.split("=") for line in py[1] for part in line.split(": ", 1)[1].split())
    objects = {r["nvid"]: r for r in res_tool.read_tables(py[2])["objects"]} if py[2] else {}
    for name, want in sizes.items():
        row = objects.get(numbers.get(name, name))
        got = tuple(float(row[a]) for a in ("sizeX", "sizeY", "sizeZ")) if row else None
        if got is None or any(w is not None and w != g for w, g in zip(want, got)):
            problems.append(f"{name}: sizes {got}, expected {want}")
    print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
    for line in py[0] + py[1]:
        print("    " + line)
    return not problems


def ndir_case(res_path, work, case, mods, expected, values):
    """One case of NDIR_CASES: the report exactly as expected, by both alike, and nDir and STAND in the merged file."""
    mods_dir = os.path.join(work, case)
    write_case(mods_dir, mods)
    c, py = run_case(res_path, mods_dir, work, None)
    problems = []
    gap = "\n          "
    if c != py:
        problems.append("C++ and Python differ:\n  C++:    " + gap.join(c[0] + c[1]) + "\n  Python: " + gap.join(py[0] + py[1]))
    if py[0] != expected:
        problems.append("expected:" + gap + gap.join(expected))
    numbers = {f"{folder}:{k}": v for folder, _, added in (line[len("added "):].partition(":") for line in py[1])
               for k, v in (part.split("=") for part in added.split())}
    tables = res_tool.read_tables(py[2]) if py[2] else {"objects": [], "animations": []}
    objects = {r["nvid"]: r for r in tables["objects"]}
    stand = {r["nvid"]: r["frames"] for r in tables["animations"] if r["anim"] == "STAND"}
    for name, want in values.items():
        nvid = numbers.get(name, name)
        row = objects.get(nvid)
        got = (int(row["nDir"]), int(stand.get(nvid, "0") or 0)) if row else None
        if got != want:
            problems.append(f"{name}: nDir and STAND {got}, expected {want}")
    print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
    for line in py[0] + py[1]:
        print("    " + line)
    return not problems

def exact_case(res_path, work, case, mods, expected, numbers=None):
    """A case whose report must be `expected` word for word, by both alike. Returns (ok, the run's results)."""
    mods_dir = os.path.join(work, case)
    write_case(mods_dir, mods)
    c, py = run_case(res_path, mods_dir, work, numbers)
    problems = []
    gap = "\n          "
    if c != py:
        problems.append("C++ and Python differ:\n  C++:    " + gap.join(c[0] + c[1]) + "\n  Python: " + gap.join(py[0] + py[1]))
    if py[0] != expected:
        problems.append("expected:" + gap + gap.join(expected))
    print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
    for line in py[0] + py[1]:
        print("    " + line)
    return not problems, py


def json_case(res_path, work, case, mods, expected, things, version):
    """One case of JSON_CASES: by both alike, the report and the things' lines as expected, and the values
    json_case_checks wants. True when it passes."""
    mods_dir = os.path.join(work, case)
    write_case(mods_dir, mods)
    c, py = run_case(res_path, mods_dir, work, None, None, version)
    problems = []
    gap = "\n          "
    if c != py:
        problems.append("C++ and Python differ:\n  C++:    " + gap.join(c[0] + c[1] + c[4]) + "\n  Python: " + gap.join(py[0] + py[1] + py[4]))
    if expected is not None and py[0] != expected:
        problems.append("expected:" + gap + gap.join(expected))
    if things is not None and [l for l in py[4] if l.split(" ", 1)[0] not in ("counts", "damage", "colour")] != things:
        problems.append("expected things:" + gap + gap.join(things))
    problems += json_case_checks(case, py)
    print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
    for line in py[0] + py[1] + py[4]:
        print("    " + line)
    return not problems


def round_trip(res_path, work, folder):
    r"""A mod in its three forms: as it is (tables), written as JSON files (mod_convert.py to-json) and those written
    back as tables (to-tables). Each merged by both alike; the JSON form and the tables written back give the same
    objects.res, the same new types with the same numbers and the same report line as the mod as it is. True when
    they do."""
    name = os.path.basename(os.path.normpath(folder))
    case = "round-trip-" + name
    base = os.path.join(work, case)
    if os.path.isdir(base):
        shutil.rmtree(base)
    forms = {"tables": os.path.join(base, "tables"), "json": os.path.join(base, "json"), "back": os.path.join(base, "back")}
    shutil.copytree(folder, os.path.join(forms["tables"], name))
    mod_convert.to_json(folder, os.path.join(forms["json"], name))
    mod_convert.to_tables(os.path.join(forms["json"], name), os.path.join(forms["back"], name), res_path)
    runs = {form: run_case(res_path, d, work, None) for form, d in forms.items()}
    problems = []
    for form, (c, py) in runs.items():
        if c != py:
            problems.append(f"{form}: C++ and Python differ")
        if not py[0] or not py[0][0].startswith(f"{name}: on"):
            problems.append(f"{form}: {py[0][:1]}")
        problems += [f"{form}: {line}" for line in py[0] if line.startswith("warning:")]   # an example loads clean
    t = runs["tables"][1]
    for form in ("json", "back"):
        py = runs[form][1]
        if py[2] != t[2]:
            problems.append(f"{form}: not the same objects.res as the tables")
        if py[1] != t[1] or py[3] != t[3]:
            problems.append(f"{form}: not the same new types and numbers ({py[1]})")
        if py[0][:1] != t[0][:1]:
            problems.append(f"{form}: another report line: {py[0][:1]}")
    print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
    for form in forms:
        print(f"    {form}: " + "; ".join(runs[form][1][0][:1] + runs[form][1][1]))
    print(f"    json things: {len(runs['json'][1][4])} palette rows and names, files: " +
          ", ".join(sorted(os.path.relpath(os.path.join(r, f), forms["json"]) for r, _, fs in os.walk(forms["json"]) for f in fs
                           if f.endswith(".json"))))
    return not problems


def doc_example():
    r"""The worked example of docs/MODDING.md "One file per object" as a mod: its JSON blocks in order are mod.json, the
    mortar car's objects\car.json and weapons\faster_mortars.json; the gun's picture is the example mod's."""
    text = open(os.path.join(REPO, "docs", "MODDING.md"), encoding="utf-8").read()
    section = text[text.index("## One file per object"):]
    section = section[:section.index("\n## ", 10)]
    blocks = [b.split("```", 1)[0] for b in section.split("```json\n")[1:]]
    picture = open(os.path.join(REPO, "examples", "mods", "mortar-test", "vid", "mortar_gun.vid"), "rb").read()
    return {"mortar-test": {"mod.json": blocks[0], "objects/car.json": blocks[1], "weapons/faster_mortars.json": blocks[2],
                            "vid/mortar_gun.vid": picture}}


def json_case_checks(case, py):
    """The values a JSON case must give in the merged file, beyond the report (the problems)."""
    if not py[2]:
        return []
    t = res_tool.read_tables(py[2])
    objects = {r["nvid"]: r for r in t["objects"]}
    anims = {(r["nvid"], r["anim"]): r for r in t["animations"]}
    numbers = {k: str(v) for line in py[1] for k, v in (p.split("=") for p in line.split(":", 1)[1].split())}
    problems = []

    def want(what, got, expected):
        if got != expected:
            problems.append(f"{what}: {got}, expected {expected}")
    if case == "json-diagnostics":
        report = "\n".join(py[0])
        car = ("c:car: counts as a unit of either side in the missions' lists, with no points and no hit points by difficulty - "
               "write countsAs (the game's type it stands for: 5 a locomotive, 20 a gun car ...) or make it from one (base)")
        unit = ("c:unit: counts as nothing in the missions' lists (who has won or lost, the points, the hit points by difficulty) - "
                "write countsAs (the game's type it stands for) or make it from one (base)")
        for words in ("warning: a: objects.tsv: no column maxhp in objects - maxHp? - left out",
                      "warning: a: objects.tsv: no column damageVz in objects - damageVs? - left out",
                      "b:hi: sounds\\hi.json: file1 wav\\hi.wav: 44100 Hz, 16 bit, stereo - the game's own sounds are 22050 Hz, "
                      "16 bit, mono; another kind is not tried (it may play at another pitch or not at all)",
                      "warning: b: sounds\\bad.json: file1 wav\\bad.wav: not a WAV file (RIFF WAVE)",
                      "warning: b: sounds\\huge.json: file1 wav\\huge.wav: not a WAV file (RIFF WAVE)",
                      "warning: b: sounds\\all.json: file1 wav\\all.wav: not a WAV file (RIFF WAVE)",
                      # a short key with no name one letter off, and one as near to three names: no hint
                      "warning: a: objects.tsv: no column xyz in objects - left out",
                      "warning: a: objects.tsv: no column sizeA in objects - left out", car, unit):
            if words not in report:
                problems.append(f"no report line: {words}")
        if not any(line.startswith("c:gcar: its gun quick fires about every ") and " fires about every " in line and "then on the car's next picture step" in line
                   for line in py[0]):
            problems.append("no report line: c:gcar: its gun ... fires about every")
        for words in ("b:ok: sounds\\ok.json: file1", "c:counted: counts as", "c:based: counts as", "c:stone: counts as", "c:car.link: counts as"):
            if any(line.startswith(words) for line in py[0]):
                problems.append(f"a line it should not have: {words}")
    if case == "json-damage-vs":
        damage = dict(line.split(" ", 2)[1:] for line in py[4] if line.startswith("damage "))
        tank = numbers["tank"]
        want("damageVs of shell, copy, own, 342", tuple(damage.get(n) for n in (numbers["shell"], numbers["copy"], numbers["own"], "342")),
             (f"class:B_Unit x1.5, 85 x2, {tank} x0.25, class:B_Engine x0.5", f"class:B_Unit x1.5, 85 x2, {tank} x0.25, class:B_Engine x0.5",
              f"{tank} x0, class:B_Building x100", "class:B_Building x0.5, 85 x1.125"))
        report = "\n".join(py[0])
        for words in ("damageVs.class:B_Unit: a text where a multiplier is expected (1.5)",
                      "'class:B_Unit 1.5': a target and its multiplier (class:B_Unit x1.5, game:85 x2, tank x0.5)",
                      "'class:B_Unit x100.5': the multiplier is a number 0 to 100, three decimals at most (x1.5)",
                      "'class:B_Unit x1.2345': the multiplier is a number 0 to 100",
                      "'class:B_Robot x2': not a class (",
                      "'nothing x2': no object nothing in this mod",
                      "'game:85' twice",
                      "'game:tank x2': the game's things are numbers (game:85)",
                      "'-5 x2': no type -5", "'4294966296 x2': no type 4294966296", "'2048 x2': no type 2048"):
            if words not in report:
                problems.append(f"no report line with: {words}")
    if case == "json-colour":
        colour = dict(line.split(" ", 2)[1:] for line in py[4] if line.startswith("colour "))
        want("colour of statue, levels, plain, unit, painted, none, copy, 151, 342",
             tuple(colour.get(numbers.get(k, k)) for k in ("statue", "levels", "plain", "unit", "painted", "none", "copy", "151", "342")),
             ("dark stone", "-40 -40 -40", "-40 -40 -40", None, "0 127 -127", None, "dark stone", None, None))
        # each coloured type's picture loaded apart, one copy for each picture and colour - eight parts . ending in \ or /
        # by the copy's bits (640); a colour left out leaves it
        first, second = "vid\\" + ".\\" * 8, "vid\\./" + ".\\" * 7
        want("pictures of statue, levels, plain, unit, painted, copy, 151",
             tuple(objects[numbers.get(k, k)]["imageFile"] for k in ("statue", "levels", "plain", "unit", "painted", "copy", "151")),
             (second + "151.vid", first + "151.vid", first + "151.vid", "vid\\015wheel.vid",
              first + "015wheel.vid", second + "151.vid", "vid\\151.vid"))
        report = "\n".join(py[0])
        for words in ("a:statue: colour dark stone - its picture vid\\151.vid is the game's 151, 157, 158 too: loaded apart for it (",
                      "a:plain: colour -40 -40 -40 - its picture vid\\151.vid is the game's 151, 157, 158 too: the copy loaded apart for a:levels",
                      "a:levels: colour -40 -40 -40 - its picture vid\\151.vid is the game's 151, 157, 158 too: loaded apart for it (",
                      "warning: a: unit: colour rust - left out: a unit wears the armies' colours",
                      "a:painted: colour 0 127 -127 - its picture ",
                      "b:copy: colour dark stone - its picture vid\\151.vid is the game's 151, 157, 158 too: the copy loaded apart for a:statue",
                      "warning: b: 151: colour moss - left out: only a type a mod adds takes a colour - make one from it (\"base\": \"game:151\")",
                      "warning: c: 342: colour sand - left out: only a type a mod adds takes a colour",
                      "e1: not loaded - objects\\x.json: colour 'red': not a colour (dark stone, ash, sand, rust, moss) nor three "
                      "levels of red, green and blue (-40 -40 -40)",
                      "e2: not loaded - objects\\x.json: colour '-40 -40': not a colour",
                      "e3: not loaded - objects\\x.json: colour '-128 0 0': a level is -127 to 127 (-40 -40 -40)",
                      "colour.red: a text where a level is expected (-40)", "colour.alpha: not a level of a colour (red, green, blue)",
                      "e6: not loaded - objects\\x.json: colour '40': not a colour"):
            if words not in report:
                problems.append(f"no report line with: {words}")
    if case == "json-colour-limit":
        report = "\n".join(py[0])
        for words in ("a: on - 4 new objects", "a:p1: colour ash - its picture vid\\944palx3.vid is the game's 1176 too: loaded apart for it (11913 KB)",
                      "a:p2: colour sand - its picture vid\\944palx3.vid is the game's 1176 too: loaded apart for it (11913 KB)",
                      "warning: a: p3: colour rust - left out: its picture vid\\944palx3.vid (11913 KB) is the game's too, and the pictures "
                      "loaded apart for the mods' colours would pass 32 MB (23825 KB taken, all mods) - it keeps its picture's colours",
                      "a:p4: colour ash - its picture vid\\944palx3.vid is the game's 1176 too: the copy loaded apart for a:p1",
                      "b: on - 1 new objects", "warning: b: q: colour moss - left out: its picture vid\\944palx3.vid (11913 KB)"):
            if words not in report:
                problems.append(f"no report line with: {words}")
    if case == "json-fire-big":
        if not any(line.startswith("a:car: its gun big fires about every ") and "reloadTime 2147483647, FIGHT 2000000000 frames" in line
                   for line in py[0]):
            problems.append("no report line: a:car: its gun big fires about every ... (reloadTime 2147483647, FIGHT 2000000000 frames")
    if case == "json-file-paths":
        report = "\n".join(py[0])
        why = ("a file's path stays in the mod's folder or the game's - no .. part, no :, no \\ or / at its start, no part ending in a "
               "dot or a space, no device name (CON, NUL, COM1 ...)")
        for k, p in (("p1", "../../x.vid"), ("p2", "vid/../../../x.vid"), ("p3", "C:/x.vid"), ("p4", "/x.vid"), ("p5", "\\x.vid"),
                     ("p6", "vid//x.vid"), ("p7", "vid/x.vid."), ("p8", "vid /x.vid"), ("p9", "vid/./x.vid"), ("p10", "vid/con.vid"),
                     ("p11", "vid/NUL"), ("p12", "vid/x.vid:s"), ("p13", "vid/com1 .vid")):
            words = f"{k}: not loaded - objects\\x.json: imageFile '{p.replace(chr(47), chr(92))}': {why}"
            if words not in report:
                problems.append(f"no report line: {words}")
        for words in (f"s1: not loaded - sounds\\boom.json: file2 '..\\..\\wav\\x.wav': {why}",
                      f"t1: not loaded - objects.tsv:2: imageFile '..\\..\\x.vid': {why}", "ok: on - 2 new objects", "sc: not loaded - mod.json: scripts: 'con.lgc' is not the name of a file of its scripts folder (name.lgc)"):
            if words not in report:
                problems.append(f"no report line: {words}")
        want("the plain paths", (objects[numbers["own"]]["imageFile"], objects[numbers["game"]]["imageFile"]),
             ("mods\\ok\\vid\\own.vid", "vid\\015wheel.vid"))
    if case == "json-counts-as":
        counts = dict(line.split()[1:] for line in py[4] if line.startswith("counts "))
        want("countsAs of car, copy, again, other, plain",
             tuple(counts.get(numbers[k]) for k in ("car", "copy", "again", "other", "plain")), ("20", "20", "20", "25", None))
    if case == "json-thing":
        car, gun, wreck = objects[numbers["car"]], objects[numbers["car.link"]], objects[numbers["car.DEATH.child"]]
        want("car", (car["maxHp"], car["linkNvid"], car["weaponIndex"], car["imageFile"], car["name"]),
             ("50", numbers["car.link"], "3", r"vid\015wheel.vid", "j car"))
        weapon = t["weapons"][int(gun["weaponIndex"])]
        want("the gun's weapon", (gun["imageFile"], weapon["battleRange"], weapon["buildTime"], weapon["lifeTime"]),
             (r"mods\j\vid\own.vid", "600", "40000", "0"))
        fight, death = anims[(numbers["car.link"], "FIGHT")], anims[(numbers["car"], "DEATH")]
        boom = t["sounds"][int(fight["sfx"])]
        crash = t["sounds"][int(death["sfx"])]
        want("sounds", (boom["file1"], boom["file2"], crash["file1"], fight["childNvid"], fight["childCount"]),
             (r"mods\j\wav\boom.wav", r"wav\001.wav", r"mods\j\wav\boom.wav", "342", "1"))
        want("the wreck", (death["childNvid"], wreck["imageFile"], anims[(numbers["car.DEATH.child"], "DEATH")]["frames"]),
             (numbers["car.DEATH.child"], r"vid\309expl.vid", "13"))
        box, game258 = objects[numbers["boom_box"]], objects["258"]
        want("the box from 258", (box["maxHp"], box["sizeX"], box["imageFile"], box["weaponIndex"]),
             ("41", game258["sizeX"], game258["imageFile"], game258["weaponIndex"]))
    if case == "json-base":
        car, game25 = objects[numbers["car"]], objects["25"]
        want("the car from 25", (car["maxHp"], car["sizeX"], car["speed"], car["imageFile"]),
             ("77", game25["sizeX"], game25["speed"], game25["imageFile"]))
        f25, f = anims[("25", "FIGHT")], anims[(numbers["car"], "FIGHT")]
        want("FIGHT merged", (f["childZ"], f["sfx"], f["childNvid"], f["frames"]), ("2", f25["sfx"], f25["childNvid"], f25["frames"]))
        want("DEATH taken away", (numbers["car"], "DEATH") in anims, False)
        weapon, w5 = t["weapons"][int(car["weaponIndex"])], t["weapons"][5]
        want("the weapon from 5", (weapon["reloadTime"], weapon["ammo"], weapon["kind"], w5["battleRange"]),
             ("2500", w5["ammo"], w5["kind"], "650"))
        copy, thing = objects[numbers["copy"]], objects[numbers["thing"]]
        want("the copy of a:thing", (copy["maxHp"], copy["sizeZ"], copy["weaponIndex"]), ("9", thing["sizeZ"], thing["weaponIndex"]))
        want("258 changed", (objects["258"]["maxHp"], objects["258"]["linkNvid"]), ("44", numbers["change258.link"]))
    if case == "json-base-own":   # the bases of the same mod, read in any order
        a, b, c, e = (objects[numbers[k]] for k in ("a", "b", "c", "e"))
        g258 = objects["258"]
        want("a from b from 258", (a["maxHp"], a["sizeX"], a["sizeY"], a["imageFile"], b["maxHp"], b["sizeX"]),
             ("33", "11", g258["sizeY"], g258["imageFile"], "33", g258["sizeX"]))
        fa, f258 = anims[(numbers["a"], "FIGHT")], anims[("258", "FIGHT")]
        want("a's FIGHT", (fa["childZ"], fa["frames"], fa["childNvid"]), ("5", f258["frames"], f258["childNvid"]))
        want("c from the table", (c["maxHp"], c["speed"], anims[(numbers["c"], "STAND")]["frames"]), ("7", "9", "3"))
        want("e from d.link", e["maxHp"], "2")
        w1, w5 = t["weapons"][int(a["weaponIndex"])], t["weapons"][5]
        want("w1 from w2 from 5", (w1["ammo"], w1["reloadTime"], w1["battleRange"]), ("3", w5["reloadTime"], w5["battleRange"]))
    if case == "json-doc-example":   # the example's mortar car: VID 25 with a gun of VID 26, as the tables write it
        car, gun = objects[numbers["car"]], objects[numbers["car_gun"]]
        game25, game26 = objects["25"], objects["26"]
        for column in res_tool.RECORD_COLUMNS["objects"][2:]:
            if column not in ("linkNvid", "imageFile"):
                want(f"car {column}", car[column], game25[column])
            if column not in ("weaponIndex", "imageFile"):
                want(f"gun {column}", gun[column], game26[column])
        want("the car's gun and the gun's picture", (car["linkNvid"], gun["imageFile"]),
             (numbers["car_gun"], r"mods\mortar-test\vid\mortar_gun.vid"))
        weapon, w5 = t["weapons"][int(gun["weaponIndex"])], t["weapons"][5]
        for column in res_tool.COLUMNS["weapons"][1:]:
            want(f"weapon {column}", weapon[column], {"detectRange": "700", "reloadTime": "6000", "buildTime": "40000",
                                                      "unknown_40": "70"}.get(column, w5[column] if column != "reloadTime" else ""))
        want("weapon 5 changed", w5["reloadTime"], "2500")
        fight = anims[(numbers["car_gun"], "FIGHT")]
        want("the gun's FIGHT", tuple(fight[c] for c in ("frames", "sfx", "childForward", "childSide", "childZ", "childNvid")),
             ("6", "52", "0", "17", "29", "342"))
    return problems


# A map's script naming a mod's type by a plain number (mods_merge.h plain_type_numbers, the lines of logs\mods.txt):
# the script and the lines expected ("<line> <number> | <source>"). Taken: the whole value of a type's argument of the
# engine's functions, after ACT_CHANGE_VID, given to a name with "vid" in it; not: arithmetic, coordinates, times, a
# number named by its comment, comments, texts, the editor's blocks, numbers outside the pool 1300-2047.
PLAIN_SCRIPT = """// <editor> the mission's settings
#define START_VID 1310
// </editor>
#define GLOWING_FLOWER_VID 1307
#define GLOWING_FLOWER_LIGHT_START_VID 1321
#define FLOWER_X 1500
GenerateOcean() {
  int tile_vid = 1306;
  int named_vid = 1306/*test-plants:sea_water*/;
  int edge_side_y = 56 * 1000 / 1333;
  int wave_vid_gizmo = 1333;
  int far_vid = 2048;
  CreateSprite(tile_vid, 1352, 1465, 0);
  CreateSprite(1335, x, y, z);
  CreateSprite( 5,163,1675,76);
  ChangeZUnit(1334, ocean_height + 2);
  ReplaceUnit(1333, 1332);
  SetPushLine(1966,1476,1965,1476,0);
  Action(light, ACT_SET_TIMER, 1500);
  Action(light, ACT_CHANGE_VID, 1323);
  if (GetUnitVid(flower) == 1307) x = 1306 + 1;
  // CreateSprite(1336, x, y, z);
  /* ChangeZUnit(1337, 0); */
  PrintGoal("CreateSprite(1338, 0, 0, 0)");
  Max(1306, 1);
}
"""
PLAIN_EXPECTED = ["4 1307 | #define GLOWING_FLOWER_VID 1307",
                  "5 1321 | #define GLOWING_FLOWER_LIGHT_START_VID 1321",
                  "8 1306 | int tile_vid = 1306;",
                  "11 1333 | int wave_vid_gizmo = 1333;",
                  "14 1335 | CreateSprite(1335, x, y, z);",
                  "16 1334 | ChangeZUnit(1334, ocean_height + 2);",
                  "17 1333 | ReplaceUnit(1333, 1332);",
                  "17 1332 | ReplaceUnit(1333, 1332);",
                  "20 1323 | Action(light, ACT_CHANGE_VID, 1323);"]


def plain_case(work):
    """PLAIN_SCRIPT through test_mods.exe --plain-numbers: True when the lines are PLAIN_EXPECTED."""
    path = os.path.join(work, "plain.lgc")
    with open(path, "w", encoding="latin-1", newline="\r\n") as f:
        f.write(PLAIN_SCRIPT)
    r = subprocess.run([TEST_EXE, "--plain-numbers", path], capture_output=True, text=True, encoding="latin-1")
    got = r.stdout.splitlines()
    ok = r.returncode == 0 and got == PLAIN_EXPECTED
    print(f"plain-numbers: {'ok' if ok else 'FAILED'}")
    for line in got:
        print("    " + line)
    if not ok:
        print("  expected:\n    " + "\n    ".join(PLAIN_EXPECTED))
    return ok


# The editor's save writing a map's plain numbers by name (605, mods_merge.h name_plain_numbers; test_mods.exe
# --name-plain): PLAIN_SCRIPT after an include line, the map's .mods naming numbers of every kind of place - a type's
# place (written by name), the editor's block, a comment, a text in quotes, a number outside a type's place (left alone)
# -, a name whose mod is not in use (its number stays, the name after it), numbers the .mods does not name (left, listed).
NAME_PLAIN_TABLE = {1306: "sea_water", 1307: "flower", 1310: "start", 1333: "wave", 1335: "rock", 1336: "c1", 1337: "c2",
                    1338: "s1", 1500: "x", 1352: "y", 1465: "z", 1966: "p"}
NAME_PLAIN_NOW = {"sea_water": 1406, "wave": 1433, "rock": 1335, "start": 1410, "c1": 1436, "c2": 1437, "s1": 1438,
                  "x": 1600, "y": 1452, "z": 1565, "p": 1866}   # flower: its mod not in use
NAME_PLAIN_CHANGES = {5: ("VID 1307", "VID 1307/*test-plants:flower*/"), 9: ("1306;", "1406/*test-plants:sea_water*/;"),
                      12: ("1333;", "1433/*test-plants:wave*/;"), 15: ("(1335,", "(1335/*test-plants:rock*/,"),
                      18: ("(1333,", "(1433/*test-plants:wave*/,")}
NAME_PLAIN_EXPECTED = ["named 5 1307 test-plants:flower 1307", "named 9 1306 test-plants:sea_water 1406",
                       "named 12 1333 test-plants:wave 1433", "named 15 1335 test-plants:rock 1335",
                       "named 18 1333 test-plants:wave 1433", "left 6 1321", "left 17 1334", "left 18 1332", "left 21 1323"]


def name_plain_case(work):
    """NAME_PLAIN_*: True when test_mods.exe --name-plain writes the script as expected byte for byte, prints
    NAME_PLAIN_EXPECTED, leaves the included file as it was, and leaves a script none of whose numbers the .mods names
    as it was."""
    folder = os.path.join(work, "name-plain")
    if os.path.isdir(folder):
        shutil.rmtree(folder)
    os.makedirs(folder)
    script, inc, table, now = (os.path.join(folder, n) for n in ("m.lgc", "plain_inc.lgc", "m.mods", "now.mods"))
    with open(script, "w", encoding="latin-1", newline="\r\n") as f:
        f.write('#include "plain_inc.lgc"\n' + PLAIN_SCRIPT)
    inc_bytes = b"CreateSprite(1306, 0, 0, 0);\r\n"
    with open(inc, "wb") as f:
        f.write(inc_bytes)
    with open(table, "w", encoding="latin-1", newline="\r\n") as f:
        f.write("# the map's mods\n" + "".join(f"{n}\ttest-plants:{i}\n" for n, i in NAME_PLAIN_TABLE.items()))
    with open(now, "w", encoding="latin-1", newline="\r\n") as f:
        f.write("".join(f"{n}\ttest-plants:{i}\n" for i, n in NAME_PLAIN_NOW.items()))
    with open(script, "rb") as f:
        lines = f.read().decode("latin-1").split("\r\n")
    for k, (a, b) in NAME_PLAIN_CHANGES.items():
        assert a in lines[k - 1], (k, lines[k - 1])
        lines[k - 1] = lines[k - 1].replace(a, b, 1)
    expected = "\r\n".join(lines).encode("latin-1")
    r = subprocess.run([TEST_EXE, "--name-plain", script, table, now], capture_output=True, text=True, encoding="latin-1")
    got = r.stdout.splitlines()
    problems = []
    if r.returncode != 0 or got != NAME_PLAIN_EXPECTED:
        problems.append(f"lines {got} (exit {r.returncode}), expected {NAME_PLAIN_EXPECTED}")
    with open(script, "rb") as f:
        written = f.read()
    if written != expected:
        problems.append("the script written: " + " | ".join(l for l, e in zip(written.decode("latin-1").split("\r\n"),
                                                                         expected.decode("latin-1").split("\r\n")) if l != e))
    # each kind of place left alone, by its lines (their numbers all named by the .mods)
    before = ('#include "plain_inc.lgc"\n' + PLAIN_SCRIPT).split("\n")
    after = written.decode("latin-1").split("\r\n")
    with open(inc, "rb") as f:
        inc_same = f.read() == inc_bytes
    for kind, rows in (("the editor's block", [3]), ("comments", [23, 24]), ("texts in quotes", [25]),
                       ("numbers outside a type's place", [7, 11, 14, 19, 20, 22]), ("the include line", [1])):
        same = all(len(after) >= k and after[k - 1] == before[k - 1] for k in rows)
        print(f"name-plain: {kind} left alone: {'ok' if same else 'FAILED'}")
        if not same:
            problems.append(f"{kind} changed")
    print(f"name-plain: the included file left alone: {'ok' if inc_same else 'FAILED'}")
    if not inc_same:
        problems.append("the included file changed")
    # none of its numbers named: the file is not written
    plain = os.path.join(folder, "p.lgc")
    with open(plain, "wb") as f:
        f.write(PLAIN_SCRIPT.encode("latin-1"))
    with open(table, "w", encoding="latin-1", newline="\r\n") as f:
        f.write("1999\ttest-plants:other\n")
    r = subprocess.run([TEST_EXE, "--name-plain", plain, table, now], capture_output=True, text=True, encoding="latin-1")
    with open(plain, "rb") as f:
        untouched = f.read() == PLAIN_SCRIPT.encode("latin-1") and not any(l.startswith("named") for l in r.stdout.splitlines())
    print(f"name-plain: a script with no number its .mods names left byte for byte: {'ok' if untouched else 'FAILED'}")
    if not untouched:
        problems.append("a script with no number its .mods names was changed")
    # a read-only script: not replaced, byte for byte as it was, nothing left beside it, and said
    ro = os.path.join(folder, "ro.lgc")
    with open(ro, "w", encoding="latin-1", newline="\r\n") as f:
        f.write(PLAIN_SCRIPT)
    with open(ro, "rb") as f:
        ro_bytes = f.read()
    with open(table, "w", encoding="latin-1", newline="\r\n") as f:
        f.write("".join(f"{n}\ttest-plants:{i}\n" for n, i in NAME_PLAIN_TABLE.items()))
    os.chmod(ro, stat.S_IREAD)
    try:
        r = subprocess.run([TEST_EXE, "--name-plain", ro, table, now], capture_output=True, text=True, encoding="latin-1")
    finally:
        os.chmod(ro, stat.S_IREAD | stat.S_IWRITE)
    with open(ro, "rb") as f:
        same = f.read() == ro_bytes
    said = any(l.startswith("not written") for l in r.stdout.splitlines())
    ro_ok = same and said and not os.path.exists(ro + ".new")
    print(f"name-plain: a read-only script left byte for byte and said: {'ok' if ro_ok else 'FAILED'}")
    if not ro_ok:
        problems.append(f"read-only script: same {same}, said {said}, .new left {os.path.exists(ro + '.new')}")
    print("name-plain: " + ("ok" if not problems else "FAILED") + "".join("\n  " + p for p in problems))
    for line in got:
        print("    " + line)
    return not problems


# The plain numbering (606, mods_merge.h plain_numbering; test_mods.exe's "numbering" line): the mods in use numbered as
# a fresh merge of the same mods numbers them. A mod of two new types each.
def two_types(name):
    return mod(name, objects__tsv=mortar("t1") + mortar("t2")[len(OBJ_HEAD):])


def numbering_run(work, case, mods, numbers):
    """(the numbering line, the added lines, numbers.tsv after) of test_mods.exe on `mods` with numbers.tsv `numbers`."""
    folder = os.path.join(work, "numbering", case)
    write_case(os.path.join(folder, "mods"), mods)
    num_in, num_out = os.path.join(folder, "in.tsv"), os.path.join(folder, "out.tsv")
    with open(num_in, "w", encoding="utf-8", newline="\n") as f:
        f.write(numbers or "")
    r = subprocess.run([TEST_EXE, RES_FOR_NUMBERING[0], os.path.join(folder, "mods"), os.path.join(folder, "c.res"), num_in, num_out],
                       capture_output=True, text=True, encoding="utf-8")
    lines = r.stdout.splitlines()
    line = next((l for l in lines if l.startswith("numbering ")), "no numbering line (exit %d)" % r.returncode)
    return line, [l for l in lines if l.startswith("added ")], open(num_out, encoding="utf-8").read() if os.path.exists(num_out) else ""


RES_FOR_NUMBERING = [""]


def numbering_case(work, res_path):
    """The cases of the plain numbering, each a line "numbering: <case>: ok|FAILED"; True when all are as expected."""
    RES_FOR_NUMBERING[0] = res_path
    problems = []

    def want(case, ok, more):
        print(f"numbering: {case}: {'ok' if ok else 'FAILED'}" + ("" if ok else f"\n  {more}"))
        if not ok:
            problems.append(case)

    both = {"a": two_types("A"), "b": two_types("B")}
    # a fresh merge: plain
    line, added, fresh_table = numbering_run(work, "fresh", both, None)
    want("a fresh merge is plain", line == "numbering plain", (line, added))
    # a history: b merged alone first, then both - b keeps the first numbers, a comes after: not plain
    _, _, table_b = numbering_run(work, "history-b", {"b": two_types("B")}, None)
    line, added, _ = numbering_run(work, "history", both, table_b)
    want("b merged first, then both: not plain", line.startswith("numbering not plain: a:t1"), (line, added))
    # the order the names are met in does not depend on the numbers already given: a table that gives a's names in the
    # other order (a:t2 the lower number) - met in the same order as fresh, so not plain, and the order of the added
    # names the same as the fresh merge's
    line, added_swapped, _ = numbering_run(work, "swapped", both, "a:t2\t1300\na:t1\t1301\n")
    _, added_fresh, _ = numbering_run(work, "fresh2", both, None)
    names = lambda lines: [[p.split("=")[0] for p in l.split(": ", 1)[1].split()] for l in lines]
    want("the order met does not depend on the numbers given", names(added_swapped) == names(added_fresh) and line.startswith("numbering not plain"),
         (added_swapped, added_fresh, line))
    # a mod refused part way (its second row names a mod it does not require, after its first new name was given a
    # number on the trial): its names get no number, the mod after it follows a's - plain
    refused = mod("M", objects__tsv=mortar("t1") + "foo:bar" + "\t" * (OBJ_HEAD.count("\t")) + "\n")
    line, added, table = numbering_run(work, "refused", {"a": two_types("A"), "m": refused, "z": two_types("Z")}, None)
    want("a mod refused part way gives no number, the rest stays plain",
         line == "numbering plain" and "m:" not in table and any(l.startswith("added z: t1=1302") for l in added), (line, added, table))
    # only the mods in use count: c merged first and then switched off holds 1300-1301 - a and b in use are not plain;
    # c merged after them and switched off - a and b keep the fresh numbers: plain
    off = {"mod.ini": INI.format("C") + "enabled=0\n", "objects.tsv": mortar("t1") + mortar("t2")[len(OBJ_HEAD):]}
    _, _, table_c = numbering_run(work, "off-first-c", {"c": two_types("C")}, None)
    line, added, _ = numbering_run(work, "off-first", dict(both, c=off), table_c)
    want("a switched-off mod's old numbers before them: not plain", line.startswith("numbering not plain: a:t1"), (line, added))
    _, _, table_abc = numbering_run(work, "off-after-abc", dict(both, zc=two_types("C")), None)
    line, added, _ = numbering_run(work, "off-after", dict(both, zc=dict(off)), table_abc)
    want("a switched-off mod's old numbers after them: plain", line == "numbering plain", (line, added))
    return not problems


def convert_manifest_case(work, res_path):
    """mod_convert.py to-json of a mod.ini with every key a mod.json has a place for: requires= with the oldest version
    of a mod ("lib >= 1.2" stays in depends, as docs/dev/mods.md has it), optional=, incompatible=, openlocoland=; an
    unknown key as x-<key>. True when mod.json says that, and it and the mod.ini to-tables writes back from it read as
    the first mod.ini does."""
    folder, out = os.path.join(work, "convert-manifest", "m"), os.path.join(work, "convert-manifest", "json", "m")
    if os.path.isdir(os.path.dirname(folder)):
        shutil.rmtree(os.path.dirname(folder))
    write_case(os.path.dirname(folder), {"m": {"mod.ini": INI.format("M") + "requires=lib >= 1.2, glow\noptional=weather\n"
                                                          "incompatible=old-garden\nopenlocoland=0.2.15-beta.2\nhomepage=x\n",
                                               "objects.tsv": mortar()}})
    mod_convert.to_json(folder, out)
    got = json.load(open(os.path.join(out, "mod.json"), encoding="utf-8"))
    expected = {"format": 1, "name": "M", "version": "1.0", "author": "test", "openlocoland": "0.2.15-beta.2",
                "depends": ["lib >= 1.2", "glow"], "optional": ["weather"], "incompatible": ["old-garden"], "x-homepage": "x"}
    problems = [f"mod.json: {got}, expected {expected}"] if got != expected else []
    back = os.path.join(work, "convert-manifest", "back", "m")
    mod_convert.to_tables(out, back, res_path)
    keys = ("requires", "optional", "incompatible", "openlocoland", "minimum")
    ini = res_tool.manifest_of(folder)
    for form in (out, back):
        m = res_tool.manifest_of(form)
        if m[1] or [ini[0].get(k) for k in keys] != [m[0].get(k) for k in keys]:
            problems.append(f"{os.path.basename(os.path.dirname(form))} read back: {m[1] or [m[0].get(k) for k in keys]}, "
                            f"the mod.ini's {[ini[0].get(k) for k in keys]}")
    print("convert-manifest: " + ("ok" if not problems else "FAILED") + "".join("\n  " + p for p in problems))
    return not problems


def use_case(work, case, layout, expected):
    """One case of USE_CASES: the mods the map m1 uses, by both; True when they agree and give what is expected."""
    game = os.path.join(work, case)
    if os.path.isdir(game):
        shutil.rmtree(game)
    mods_dir, maps_dir = os.path.join(game, "mods"), os.path.join(game, "maps")
    write_case(mods_dir, layout["mods"])
    os.makedirs(mods_dir, exist_ok=True)
    for m, parts in layout["maps"].items():
        write_case(os.path.join(maps_dir, m, "mods"), parts["mods"])
        os.makedirs(os.path.join(maps_dir, m), exist_ok=True)
        for file, content in dict(parts["files"], **{m + ".map": b"MAP"}).items():
            with open(os.path.join(maps_dir, m, file), "wb") as f:
                f.write(content if isinstance(content, bytes) else content.encode("utf-8"))
    r = subprocess.run([TEST_EXE, "--map-mods", mods_dir, maps_dir, "m1"], capture_output=True, text=True, encoding="utf-8")
    if r.returncode != 0:
        raise SystemExit(f"test_mods.exe --map-mods failed: {r.stderr}")
    c = r.stdout.splitlines()
    used, left = res_tool.map_mods(os.path.join(maps_dir, "m1"), "m1", res_tool.mod_sources(mods_dir, maps_dir)[0])
    py = [f"use {i} {s[2] if s else '-'} {why}" for i, why, s in used] + [f"left {i}" for i in left]
    problems = []
    if c != py:
        problems.append("the lists differ:\n  C++:    " + "\n          ".join(c) + "\n  Python: " + "\n          ".join(py))
    if py != expected:
        problems.append("expected:\n          " + "\n          ".join(expected))
    print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
    for line in py:
        print("    " + line)
    return not problems


# ---- mods and maps as zips (src/LocoFix/mods_zips.h, tools/mods_zips.py; docs/dev/mods.md "Mods as zips") ----

def example_files(name, top=None):
    """The files of examples\\mods\\<name> as a zip's entries {name in the zip: bytes}, under `top`/ (default: the
    mod's own name; "" for the zip's root)."""
    folder = os.path.join(REPO, "examples", "mods", name)
    top = name if top is None else top
    out = {}
    for base, _, files in os.walk(folder):
        for f in sorted(files):
            path = os.path.join(base, f)
            rel = os.path.relpath(path, folder).replace("\\", "/")
            with open(path, "rb") as fh:
                out[(top + "/" if top else "") + rel] = fh.read()
    return out


def with_version(files, top, version):
    """`files` with the mod.ini under `top`/ saying version=`version`."""
    out = dict(files)
    key = top + "/mod.ini"
    text = out[key].decode("utf-8").replace("version=1.0", "version=" + version)
    out[key] = text.encode("utf-8")
    return out


def zip_bytes(entries):
    """A zip of `entries` {name: bytes}, deflated, the names as given (a "../" too)."""
    import io
    import zipfile
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        for name, data in entries.items():
            info = zipfile.ZipInfo("x", (2026, 12, 10, 12, 0, 0))
            info.filename = name   # as given: ZipInfo itself turns a "\\" into "/" on Windows
            z.writestr(info, data, zipfile.ZIP_DEFLATED)
    return buf.getvalue()


def backslashed(entries):
    """The same entries named with '\\' between folders, as Windows PowerShell 5.1's Compress-Archive writes them."""
    return {name.replace("/", "\\"): data for name, data in entries.items()}


def damaged(entries):
    """A zip whose first file's packed data has a byte changed: read, but not unpacked (CRC or inflate)."""
    z = bytearray(zip_bytes(entries))
    name_len, extra = struct.unpack_from("<HH", z, 26)
    z[30 + name_len + extra + 2] ^= 0x55
    return bytes(z)


def lying(entries, name, size):
    """A zip whose file `name` declares `size` bytes unpacked (local header and directory), not its own."""
    z = bytearray(zip_bytes(entries))
    key = name.encode("utf-8")
    at = 0
    while True:
        at = z.find(b"PK\x03\x04", at)
        if at < 0:
            break
        n, e = struct.unpack_from("<HH", z, at + 26)
        if bytes(z[at + 30:at + 30 + n]) == key:
            struct.pack_into("<I", z, at + 22, size)
        at += 4
    at = 0
    while True:
        at = z.find(b"PK\x01\x02", at)
        if at < 0:
            break
        n = struct.unpack_from("<H", z, at + 28)[0]
        if bytes(z[at + 46:at + 46 + n]) == key:
            struct.pack_into("<I", z, at + 24, size)
        at += 4
    return bytes(z)


JUNK = {"__MACOSX/gear-car/._mod.ini": b"\x00\x05\x16\x07", "gear-car/._mod.ini": b"\x00\x05\x16\x07",
        "gear-car/desktop.ini": b"[.ShellClassInfo]\r\nIconResource=\\\\server\\share\\x.ico,0\r\n", "gear-car/Thumbs.db": b"x",
        "gear-car/.DS_Store": b"x", "gear-car/vid/Desktop.INI": b"[.ShellClassInfo]\r\n"}

MAP_FILES = {"brief.lst": b"brief.txt\r\n", "brief.txt": b"A test map\r\n", "win.txt": b"Won\r\n"}


def test_map(name, top=None, mods=None):
    """A small custom map's files (the stand-in taker does not read them) as a zip's entries, with mods it brings along."""
    top = name if top is None else top
    p = top + "/" if top else ""
    out = {p + name + ".map": b"MAP " + name.encode(), p + name + ".lgc": b"// title: " + name.upper().encode() + b"\r\n",
           p + name + ".vid": b"VID" * 100, p + "hiscores": b"not the map's", p + "tools.bat": b"@echo off\r\n"}
    out.update({p + k: v for k, v in MAP_FILES.items()})
    for mod_name in mods or []:
        out.update({p + "mods/" + k: v for k, v in example_files(mod_name).items()})
    return out


def folder_of(name, version=None):
    """An example mod as a folder layout {file: bytes} for write_case (mod.ini's version changed when given)."""
    files = {k.split("/", 1)[1]: v for k, v in example_files(name).items()}
    if version:
        files["mod.ini"] = files["mod.ini"].decode("utf-8").replace("version=1.0", "version=" + version).encode("utf-8")
    return files


# case -> {"mods": {folder: files}, "maps": {folder: files}, "zips": {"mods\\x.zip": bytes}, "kept": {"mods\\.zips\\x": bytes}},
#         the log's lines of the first start, those of the second, "not taken" of the two
ZIP_CASES = {
    "zip-alone": ({"zips": {"mods\\gear-car.zip": zip_bytes(example_files("gear-car"))}}, [
        "mods\\gear-car.zip: the mod gear-car taken in: mods\\gear-car",
        "mods\\gear-car.zip: moved to mods\\.zips\\gear-car.zip"], [], (0, 0)),
    "zip-root": ({"zips": {"mods\\My Lamps.zip": zip_bytes(example_files("night-lamps", ""))}}, [
        "mods\\My Lamps.zip: the mod My Lamps taken in: mods\\My Lamps",
        "mods\\My Lamps.zip: moved to mods\\.zips\\My Lamps.zip"], [], (0, 0)),
    "zip-same-folder": ({"mods": {"gear-car": folder_of("gear-car")}, "zips": {"mods\\gear-car.zip": zip_bytes(example_files("gear-car"))}}, [
        "mods\\gear-car.zip: the mod gear-car is in mods\\gear-car already, the same files",
        "mods\\gear-car.zip: moved to mods\\.zips\\gear-car.zip"], [], (0, 0)),
    "zip-newer": ({"mods": {"gear-car": dict(folder_of("gear-car"), **{"objects.tsv": b"nvid\tmaxHp\n"})},
                   "zips": {"mods\\gear-car.zip": zip_bytes(with_version(example_files("gear-car"), "gear-car", "1.1"))}}, [
        "mods\\gear-car.zip: the mod gear-car taken in: its version 1.1 replaces 1.0 in mods\\gear-car, the old folder is kept as "
        "mods\\.zips\\gear-car 1.0",
        "mods\\gear-car.zip: moved to mods\\.zips\\gear-car.zip"], [], (0, 0)),
    "zip-not-newer": ({"mods": {"gear-car": dict(folder_of("gear-car"), **{"objects.tsv": b"nvid\tmaxHp\n"})},
                       "zips": {"mods\\gear-car.zip": zip_bytes(example_files("gear-car"))}}, [
        "mods\\gear-car.zip: the mod gear-car not taken: mods\\gear-car has other files and is not older (1.0, the zip's 1.0) - rename or "
        "remove that folder, and the game takes the zip in at its next start",
        "mods\\gear-car.zip: stays where it is (not all of it taken in)"], "same", (1, 1)),
    "zip-older": ({"mods": {"gear-car": folder_of("gear-car", "2.0")},
                   "zips": {"mods\\gear-car.zip": zip_bytes(example_files("gear-car"))}}, [
        "mods\\gear-car.zip: the mod gear-car not taken: mods\\gear-car has other files and is not older (2.0, the zip's 1.0) - rename or "
        "remove that folder, and the game takes the zip in at its next start",
        "mods\\gear-car.zip: stays where it is (not all of it taken in)"], "same", (1, 1)),
    "zip-not-a-mod": ({"mods": {"textures": {"grass.png": b"PNG"}},
                       "zips": {"mods\\textures.zip": zip_bytes({"textures/mod.ini": b"[mod]\nname=T\nversion=1.0\n"})}}, [
        "mods\\textures.zip: the mod textures not taken: mods\\textures is there and is not a mod - rename or remove it, and the game "
        "takes the zip in at its next start",
        "mods\\textures.zip: stays where it is (not all of it taken in)"], "same", (1, 1)),
    "zip-two-versions": ({"zips": {"mods\\a.zip": zip_bytes(example_files("gear-car")),
                                   "mods\\b.zip": zip_bytes(with_version(example_files("gear-car"), "gear-car", "1.2"))}}, [
        "mods\\a.zip: the mod gear-car (1.0) not needed: mods\\b.zip has a newer one (1.2)",
        "mods\\a.zip: moved to mods\\.zips\\a.zip",
        "mods\\b.zip: the mod gear-car taken in: mods\\gear-car",
        "mods\\b.zip: moved to mods\\.zips\\b.zip"], [], (0, 0)),
    "zip-two-same": ({"zips": {"mods\\a.zip": zip_bytes(example_files("gear-car")), "mods\\b.zip": zip_bytes(example_files("gear-car"))}}, [
        "mods\\a.zip: the mod gear-car taken in: mods\\gear-car",
        "mods\\a.zip: moved to mods\\.zips\\a.zip",
        "mods\\b.zip: the mod gear-car is the same as in mods\\a.zip",
        "mods\\b.zip: moved to mods\\.zips\\b.zip"], [], (0, 0)),
    "zip-two-differ": ({"zips": {"mods\\a.zip": zip_bytes(example_files("gear-car")),
                                 "mods\\b.zip": zip_bytes(dict(example_files("gear-car"), **{"gear-car/objects.tsv": b"nvid\tmaxHp\n"}))}}, [
        "mods\\a.zip: the mod gear-car not taken: mods\\b.zip has it too, the same version (1.0) with other files - keep one of the two zips",
        "mods\\a.zip: stays where it is (not all of it taken in)",
        "mods\\b.zip: the mod gear-car not taken: mods\\a.zip has it too, the same version (1.0) with other files - keep one of the two zips",
        "mods\\b.zip: stays where it is (not all of it taken in)"], "same", (2, 2)),
    "zip-map": ({"zips": {"mods\\SeaShore.zip": zip_bytes(test_map("SeaShore", mods=["gear-car"]))}}, [
        "mods\\SeaShore.zip: SeaShore: 2 file(s) left in the zip, not a map's data: SeaShore/hiscores, SeaShore/tools.bat",
        "mods\\SeaShore.zip: the map SeaShore taken in: maps\\SeaShore",
        "mods\\SeaShore.zip: moved to mods\\.zips\\SeaShore.zip"], [], (0, 0)),
    "zip-map-in-maps": ({"zips": {"maps\\Spiral.zip": zip_bytes(test_map("Spiral", top=""))}}, [
        "maps\\Spiral.zip: Spiral: 2 file(s) left in the zip, not a map's data: hiscores, tools.bat",
        "maps\\Spiral.zip: the map Spiral taken in: maps\\Spiral",
        "maps\\Spiral.zip: moved to maps\\.zips\\Spiral.zip"], [], (0, 0)),
    "zip-map-there": ({"maps": {"Spiral": {"Spiral.map": b"MAP Spiral, edited"}}, "zips": {"maps\\Spiral.zip": zip_bytes(test_map("Spiral"))}}, [
        "maps\\Spiral.zip: Spiral: 2 file(s) left in the zip, not a map's data: Spiral/hiscores, Spiral/tools.bat",
        "maps\\Spiral.zip: the map Spiral not taken: maps\\Spiral has other files",
        "maps\\Spiral.zip: stays where it is (not all of it taken in)"], "same", (1, 1)),
    "zip-pack": ({"zips": {"mods\\pack.zip": zip_bytes(dict({"pack/readme.md": b"read me"},
                                                            **{"pack/" + k: v for k, v in dict(example_files("gear-car"), **example_files("night-lamps")).items()},
                                                            **test_map("Duel")))}}, [
        "mods\\pack.zip: Duel: 2 file(s) left in the zip, not a map's data: Duel/hiscores, Duel/tools.bat",
        "mods\\pack.zip: the map Duel taken in: maps\\Duel",
        "mods\\pack.zip: the mod gear-car taken in: mods\\gear-car",
        "mods\\pack.zip: the mod night-lamps taken in: mods\\night-lamps",
        "mods\\pack.zip: 1 file(s) of no mod or map left in the zip: pack/readme.md",
        "mods\\pack.zip: moved to mods\\.zips\\pack.zip"], [], (0, 0)),
    "zip-not-data": ({"zips": {"mods\\mortar-test.zip": zip_bytes(dict(example_files("mortar-test"), **{"mortar-test/cleanup.bat": b"del *.vid\r\n",
                                                                                                         "mortar-test/run.exe": b"MZ"}))}}, [
        "mods\\mortar-test.zip: mortar-test: 6 file(s) left in the zip, not a mod's data: mortar-test/model/make_texture.py, "
        "mortar-test/model/mortar_gun.blend, mortar-test/model/render_mortar_gun.py, mortar-test/model/to_vid.py, mortar-test/cleanup.bat, ...",
        "mods\\mortar-test.zip: the mod mortar-test taken in: mods\\mortar-test",
        "mods\\mortar-test.zip: moved to mods\\.zips\\mortar-test.zip"], [], (0, 0)),
    "zip-unsafe": ({"zips": {"mods\\up.zip": zip_bytes(dict(example_files("gear-car"), **{"gear-car/../../evil.txt": b"x"})),
                             "mods\\drive.zip": zip_bytes(dict(example_files("gear-car"), **{"C:/evil.txt": b"x"})),
                             "mods\\device.zip": zip_bytes(dict(example_files("gear-car"), **{"gear-car/con.txt": b"x"})),
                             "mods\\absolute.zip": zip_bytes(dict(example_files("gear-car"), **{"/evil.txt": b"x"}))}}, [
        "mods\\absolute.zip: not taken - a file's name in it points outside its folder, to a drive or a device: /evil.txt",
        "mods\\device.zip: not taken - a file's name in it points outside its folder, to a drive or a device: gear-car/con.txt",
        "mods\\drive.zip: not taken - a file's name in it points outside its folder, to a drive or a device: C:/evil.txt",
        "mods\\up.zip: not taken - a file's name in it points outside its folder, to a drive or a device: gear-car/../../evil.txt"],
                   "same", (4, 4)),
    # change 557: entries with '\\' (Windows PowerShell 5.1's Compress-Archive) are folders as '/' are - a map, a mod,
    # a map with the mods it brings - and the refusals hold for '\\' as for '/'
    "zip-backslash": ({"zips": {"maps\\Bay.zip": zip_bytes(backslashed(test_map("Bay", mods=["gear-car"]))),
                                "mods\\gear-car.zip": zip_bytes(backslashed(example_files("gear-car")))}}, [
        "mods\\gear-car.zip: the mod gear-car taken in: mods\\gear-car",
        "mods\\gear-car.zip: moved to mods\\.zips\\gear-car.zip",
        "maps\\Bay.zip: Bay: 2 file(s) left in the zip, not a map's data: Bay\\hiscores, Bay\\tools.bat",
        "maps\\Bay.zip: the map Bay taken in: maps\\Bay",
        "maps\\Bay.zip: moved to maps\\.zips\\Bay.zip"], [], (0, 0)),
    "zip-backslash-unsafe": ({"zips": {"mods\\up.zip": zip_bytes(dict(example_files("gear-car"), **{"gear-car\\..\\..\\evil.txt": b"x"})),
                                       "mods\\drive.zip": zip_bytes(dict(example_files("gear-car"), **{"C:\\evil.txt": b"x"})),
                                       "mods\\mixed.zip": zip_bytes(dict(example_files("gear-car"), **{"gear-car/..\\evil.txt": b"x"})),
                                       "mods\\absolute.zip": zip_bytes(dict(example_files("gear-car"), **{"\\evil.txt": b"x"})),
                                       "maps\\Bay.zip": zip_bytes(dict(backslashed(test_map("Bay")), **{"Bay\\..\\l01\\l01.map": b"x"}))}}, [
        "mods\\absolute.zip: not taken - a file's name in it points outside its folder, to a drive or a device: \\evil.txt",
        "mods\\drive.zip: not taken - a file's name in it points outside its folder, to a drive or a device: C:\\evil.txt",
        "mods\\mixed.zip: not taken - a file's name in it points outside its folder, to a drive or a device: gear-car/..\\evil.txt",
        "mods\\up.zip: not taken - a file's name in it points outside its folder, to a drive or a device: gear-car\\..\\..\\evil.txt",
        "maps\\Bay.zip: not taken - a file's name in it points outside its folder, to a drive or a device: Bay\\..\\l01\\l01.map"],
                             "same", (5, 5)),
    "zip-damaged": ({"zips": {"mods\\cut.zip": zip_bytes(example_files("gear-car"))[:200],
                              "mods\\bad.zip": damaged(example_files("gear-car"))}}, [
        "mods\\bad.zip: not taken - the zip is damaged",
        "mods\\cut.zip: not taken - it is not a zip file"], "same", (2, 2)),
    "zip-junk": ({"zips": {"mods\\gear-car.zip": zip_bytes(dict(example_files("gear-car"), **JUNK))}}, [
        "mods\\gear-car.zip: the mod gear-car taken in: mods\\gear-car",
        "mods\\gear-car.zip: moved to mods\\.zips\\gear-car.zip"], [], (0, 0)),
    "zip-lying": ({"zips": {"mods\\small.zip": lying(example_files("gear-car"), "gear-car/mod.ini", 8),
                            "mods\\big.zip": lying(example_files("gear-car"), "gear-car/mod.ini", 60 << 20)}}, [
        "mods\\big.zip: not taken - the zip is damaged",
        "mods\\small.zip: not taken - the zip is damaged"], "same", (2, 2)),
    "zip-neither": ({"zips": {"mods\\backup.zip": zip_bytes({"notes/readme.txt": b"mine"})}}, [
        "mods\\backup.zip: no mod or map in it (no mod.ini, mod.json or .map) - left as it is"], "same", (0, 0)),
    "zip-put-away-again": ({"kept": {"mods\\.zips\\gear-car.zip": b"an older zip"},
                            "zips": {"mods\\gear-car.zip": zip_bytes(example_files("gear-car"))}}, [
        "mods\\gear-car.zip: the mod gear-car taken in: mods\\gear-car",
        "mods\\gear-car.zip: moved to mods\\.zips\\gear-car (2).zip"], [], (0, 0)),
}


def mods_zips_junk(rel):
    import mods_zips
    return mods_zips.junk(rel)


def tree(folder):
    """{relative path: bytes} of every file under `folder`, and every empty folder as path\\ -> None."""
    out = {}
    for base, dirs, files in os.walk(folder):
        for f in files:
            with open(os.path.join(base, f), "rb") as fh:
                out[os.path.relpath(os.path.join(base, f), folder)] = fh.read()
        if not dirs and not files:
            out[os.path.relpath(base, folder) + "\\"] = None
    return out


def zip_case(work, case, layout, first, second, counts):
    """One case of ZIP_CASES: the same game folder taken in by both, twice; True when the lines, the counts and the
    folders agree and are what is expected."""
    import mods_zips
    games = {}
    for side in ("c", "py"):
        game = os.path.join(work, case, side)
        if os.path.isdir(os.path.join(work, case)) and side == "c":
            shutil.rmtree(os.path.join(work, case))
        write_case(os.path.join(game, "mods"), layout.get("mods", {}))
        write_case(os.path.join(game, "maps"), layout.get("maps", {}))
        os.makedirs(os.path.join(game, "mods"), exist_ok=True)
        os.makedirs(os.path.join(game, "maps"), exist_ok=True)
        for rel, data in dict(layout.get("zips", {}), **layout.get("kept", {})).items():
            os.makedirs(os.path.dirname(os.path.join(game, rel)), exist_ok=True)
            with open(os.path.join(game, rel), "wb") as f:
                f.write(data)
        games[side] = game
    problems, shown_lines = [], []
    for run, expected, count in ((1, first, counts[0]), (2, first if second == "same" else second, counts[1])):
        r = subprocess.run([TEST_EXE, "--zips", games["c"]], capture_output=True, text=True, encoding="utf-8")
        if r.returncode != 0:
            raise SystemExit(f"test_mods.exe --zips failed: {r.stderr}")
        c = r.stdout.splitlines()
        py, left = mods_zips.take(games["py"], mods_zips.copy_map(games["py"]))
        py = py + [f"not taken {left}"]
        if c != py:
            problems.append(f"start {run}: the lines differ:\n  C++:    " + "\n          ".join(c) + "\n  Python: " + "\n          ".join(py))
        if py != expected + [f"not taken {count}"]:
            problems.append(f"start {run}: expected:\n          " + "\n          ".join(expected + [f"not taken {count}"]))
        tc, tp = tree(games["c"]), tree(games["py"])
        if tc != tp:
            problems.append(f"start {run}: the folders differ: only C++ {sorted(set(tc) - set(tp))}, only Python {sorted(set(tp) - set(tc))}, "
                            f"other bytes {sorted(k for k in set(tc) & set(tp) if tc[k] != tp[k])}")
        if run == 1:
            after_first = tp
            shown_lines = py
        elif tp != after_first:
            problems.append("the second start changed the folders")
        outside = [k for k in tp if not (k.startswith("mods\\") or k.startswith("maps\\"))]
        if outside:
            problems.append(f"written outside mods\\ and maps\\: {outside}")
    print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
    for line in shown_lines:
        print("    " + line)
    return not problems


def main(argv):
    sample = None
    if "--restool-sample" in argv[:-1]:   # a folder RESTool's Unpack wrote for this objects.res: compared byte for byte
        at = argv.index("--restool-sample")
        sample, argv = argv[at + 1], argv[:at] + argv[at + 2:]
    round_trips = []   # more mods to write as JSON and back (a modder's, outside the repository)
    while "--round-trip" in argv[:-1]:
        at = argv.index("--round-trip")
        round_trips.append(argv[at + 1])
        argv = argv[:at] + argv[at + 2:]
    res_path = argv[0] if argv else os.path.join(REPO, "build", "game", "objects.res")
    if not os.path.isfile(res_path):
        sys.exit(f"{res_path} not found - build a game first (tools\\build.py) or name an objects.res")
    # the one description of the fields: mod_fields.h and the schemas made from it as it is now (decision 10 of the plan)
    drifted = mod_fields.check()
    print("fields: " + ("ok - src/LocoFix/mod_fields.h and docs/schema/ are what tools/mod_fields.py makes" if not drifted else
                        "FAILED\n  " + "\n  ".join(os.path.relpath(p, REPO) + " is not what tools/mod_fields.py makes - run it"
                                                   for p in drifted)))
    build_test_host()
    work = os.path.join(OUT_DIR, "mods")
    os.makedirs(work, exist_ok=True)
    failures = int(bool(drifted))
    cases = dict(CASES)
    cases.update(RT_CASES)
    examples = os.path.join(REPO, "examples", "mods")
    for name in sorted(os.listdir(examples)) if os.path.isdir(examples) else []:
        cases["example-" + name] = (None, {name: "on"}, None)
    for case, (mods, expected, numbers) in cases.items():
        mods_dir = os.path.join(work, case)
        if mods is None:
            if os.path.isdir(mods_dir):
                shutil.rmtree(mods_dir)
            shutil.copytree(os.path.join(examples, case[len("example-"):]), os.path.join(mods_dir, case[len("example-"):]))
        else:
            write_case(mods_dir, mods)
        c, py = run_case(res_path, mods_dir, work, numbers)
        problems = []
        if c[0] != py[0]:
            problems.append("reports differ:\n  C++:    " + "\n          ".join(c[0]) + "\n  Python: " + "\n          ".join(py[0]))
        if c[1] != py[1]:
            problems.append(f"added differ: C++ {c[1]}, Python {py[1]}")
        if c[2] != py[2]:
            problems.append("the bytes differ" if c[2] and py[2] else f"one wrote nothing (C++ {c[2] is not None}, Python {py[2] is not None})")
        if c[3] != py[3]:
            problems.append("the number tables differ")
        got = {l.split(": ", 1)[0]: l.split(": ", 1)[1] for l in py[0]   # not a type's sizes, not a warning
               if ":" not in l.split(": ", 1)[0] and not l.startswith("warning: ")}
        for folder, start in expected.items():
            if not got.get(folder, "").startswith(start):
                problems.append(f"{folder}: expected '{start}...', got '{got.get(folder)}'")
        for folder in got:
            if folder not in expected:
                problems.append(f"{folder}: not expected in the report ({got[folder]})")
        if case == "own-files" and py[2]:
            t = res_tool.read_tables(py[2])
            images = {r["nvid"]: r["imageFile"] for r in t["objects"]}
            files = t["sounds"][-1]
            if (images.get("1300"), images.get("1301"), files["file1"], files["file2"]) != (
                    r"mods\a\vid\own.vid", r"vid\258.vid", r"mods\a\wav\boom.wav", r"wav\001.wav"):
                problems.append(f"own files not as expected: {images.get('1300')}, {images.get('1301')}, {files}")
        if case == "numbers-kept" and py[1] != ["added a: mortar=1302 cannon=1500", "added b: mortar=1301"]:
            problems.append(f"numbers not kept: {py[1]}")
        if case == "depends-optional" and [l.split(":")[0] for l in py[1] if l.split(":")[0] in ("added z-lib", "added a-user")] != ["added z-lib", "added a-user"]:
            problems.append(f"the optional mod is not first: {py[1]}")
        if case == "requires" and py[1] != ["added z-base: mortar=1300", "added a-user: car=1301"]:
            problems.append(f"requires= order or numbers: {py[1]}")
        if case == "own-references" and py[2]:
            t = res_tool.read_tables(py[2])
            car = next(r for r in t["objects"] if r["nvid"] == "1300")
            fight = next(r for r in t["animations"] if r["nvid"] == "1301" and r["anim"] == "FIGHT")
            if (car["linkNvid"], car["weaponIndex"], fight["sfx"], fight["childNvid"]) != ("1301", "55", "164", "342"):
                problems.append(f"references: car {car['linkNvid']} {car['weaponIndex']}, gun FIGHT {fight['sfx']} {fight['childNvid']}")
        problems += restool_case_checks(case, py)
        print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
        for line in py[0] + py[1]:
            print("    " + line)
        failures += bool(problems)
    for case, (layout, expected, notes, image) in MAP_CASES.items():
        game = os.path.join(work, case)
        if os.path.isdir(game):
            shutil.rmtree(game)
        write_case(os.path.join(game, "mods"), layout["mods"])
        os.makedirs(os.path.join(game, "mods"), exist_ok=True)
        for m, mods in layout["maps"].items():
            write_case(os.path.join(game, "maps", m, "mods"), mods)
            if case != "map-no-map":
                with open(os.path.join(game, "maps", m, m.split("\\")[-1] + ".map"), "wb") as f:
                    f.write(b"MAP")
        for c in layout.get("campaigns", []):
            with open(os.path.join(game, "maps", c, "campaign.ini"), "w", encoding="utf-8") as f:
                f.write("[campaign]\ntitle=Test\n")
        c, py = run_case(res_path, os.path.join(game, "mods"), work, None, os.path.join(game, "maps"))
        problems = []
        if c[0] != py[0]:
            problems.append("reports differ:\n  C++:    " + "\n          ".join(c[0]) + "\n  Python: " + "\n          ".join(py[0]))
        if c[1] != py[1] or c[2] != py[2] or c[3] != py[3]:
            problems.append("added, bytes or number tables differ")
        got = {l.split(": ", 1)[0]: l.split(": ", 1)[1] for l in py[0] if not l.startswith(("note: ", "warning: ")) and ":" not in l.split(": ", 1)[0]}
        for folder, start in expected.items():
            if not got.get(folder, "").startswith(start):
                problems.append(f"{folder}: expected '{start}...', got '{got.get(folder)}'")
        if set(got) != set(expected):
            problems.append(f"folders {sorted(got)}, expected {sorted(expected)}")
        if [l[len("note: "):] for l in py[0] if l.startswith("note: ")] != notes:
            problems.append(f"notes {[l for l in py[0] if l.startswith('note: ')]}")
        if image and py[2] and next(r["imageFile"] for r in res_tool.read_tables(py[2])["objects"] if r["nvid"] == "1300") != image:
            problems.append("the mod's own picture is not named by its folder")
        print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
        for line in py[0] + py[1]:
            print("    " + line)
        failures += bool(problems)
        cases[case] = None
    for case, (mods, expected, sizes) in SIZE_CASES.items():
        failures += not size_case(res_path, work, case, mods, expected, sizes)
        cases[case] = None
    for case, (mods, expected, values) in NDIR_CASES.items():
        failures += not ndir_case(res_path, work, case, mods, expected, values)
        cases[case] = None
    for case, (mods, expected) in WARN_CASES.items():
        failures += not exact_case(res_path, work, case, mods, expected)[0]
        cases[case] = None
    # the switches written true and false, and 1 and 0: the same report, merged data and numbers, by both loaders
    alike = [exact_case(res_path, work, f"switch-{k}", {"s": switches(on, off)}, SWITCH_LINES)[1]
             for k, on, off in (("words", "true", "false"), ("numbers", "1", "0"))]
    if alike[0][:4] != alike[1][:4]:
        print("switch-alike: FAILED\n  true / false and 1 / 0 do not give the same merge")
        failures += 1
    cases["switch-alike"] = None
    for case, (mods, expected, things, version) in dict(JSON_CASES, **{"json-doc-example": (doc_example(), None, [
            "palette mortar-test: car_gun '-' 0", "palette mortar-test: car 'GroupTrainCombat' 0",
            "name mortar-test: car en Charybdis mortar car", "name mortar-test: car pl Wagon z moździerzem Charybdy"], None)}).items():
        failures += not json_case(res_path, work, case, mods, expected, things, version)
        cases[case] = None
    failures += not plain_case(work)
    failures += not name_plain_case(work)
    failures += not numbering_case(work, res_path)
    cases["plain-numbers"] = None
    failures += not convert_manifest_case(work, res_path)
    cases["convert-manifest"] = None
    for folder in [os.path.join(examples, n) for n in sorted(os.listdir(examples))] + round_trips:
        failures += not round_trip(res_path, work, folder)
        cases["round-trip " + folder] = None
    count, failed = restool_cases(res_path, work, sample)
    cases.update((f"restool {i}", None) for i in range(count))
    failures += failed
    for case, (layout, expected) in USE_CASES.items():
        failures += not use_case(work, case, layout, expected)
        cases[case] = None
    for case, (mods, expected) in SCRIPT_CASES.items():
        failures += not scripts_case(res_path, work, case, mods, expected)
        cases[case] = None
    for case, (layout, expected) in LEVEL_CASES.items():
        failures += not level_case(res_path, work, case, layout, expected)
        cases[case] = None
    for case, (layout, first, second, counts) in ZIP_CASES.items():
        failures += not zip_case(work, case, layout, first, second, counts)
        cases[case] = None
    # a system's junk is not taken in: no desktop.ini (an icon from another computer), no "._" file, no __MACOSX
    junk_in = [os.path.join(side, rel) for side in ("c", "py")
               for rel in tree(os.path.join(work, "zip-junk", side, "mods")) if mods_zips_junk(rel)]
    if junk_in:
        print("FAIL zip-junk: taken in - " + ", ".join(junk_in))
        failures += 1
    cases["zip-junk-files"] = None
    cases["fields"] = None
    print(f"{len(cases) - failures} of {len(cases)} cases agree")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
