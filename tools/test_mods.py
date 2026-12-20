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
import os
import shutil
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
                 "u: not loaded - objects.tsv:2: syncWithParent 'yes': not a number"])
# An unknown column or key is only a warning (mods_merge.h WARNINGS): the mod is applied without it, a line says so -
# syncWithParent misspelt in a table, in a JSON thing, in its animation and in its palette block
WARN_CASES["unknown-column"] = ({"v": mod("V", objects__tsv=WARN_HEAD.replace("\timageFile", "\tsyncWithParrent\timageFile") +
                                          "post\t2\tOBJECT\t1\t1\t1\t1\t0\t0\t1\tvid\\258.vid\n"),
                                 "w": jmod("W", objects__post='{"format": 1, "base": "game:151", "syncwithparent": 1, '
                                                             '"animations": {"STAND": {"frames": 1, "speeed": 2}}, '
                                                             '"palette": {"group": "GroupRailway", "armi": 0}}')},
                                ["v: on - 1 new objects, 0 new weapons, 0 new sounds, 9 values - no animation rows, so STAND 1 (a frame a "
                                 "direction): post",
                                 "warning: v: objects.tsv: no column syncWithParrent in objects - left out",
                                 "w: on - 1 new objects, 0 new weapons, 0 new sounds, 144 values",
                                 "warning: w: objects\\post.json: syncwithparent: no field syncwithparent in an object type - "
                                 "syncWithParent? - left out",
                                 "warning: w: objects\\post.json: animations.STAND.speeed: no field speeed in an animation - left out",
                                 "warning: w: objects\\post.json: palette.armi: no field armi in a palette block - left out"])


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
                    'b: on - 3 new objects, 1 new weapons, 0 new sounds, 347 values',
                   ], [
                    "palette b: change258.link '-' 0",
                    "palette b: copy 'GroupTrainSupply' 0",
                   ], None),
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
      'k: not loaded - mod.json: requires: no such key in a mod.json (format, id, name, version, author, description, openlocoland, depends, optional, incompatible, enabled, order, scripts, note)',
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
      'zh: not loaded - objects\\x.json: not UTF-8 text',
     ], [
     ], None),
    "json-manifest": ({"a": jmod("A", '{"format": 1, "name": "A", "enabled": false}'),
                       "b": jmod("B", '{"format": 1, "name": "B", "openlocoland": "9.0"}'),
                       "c": jmod("C", '{"format": 1, "name": "C", "openlocoland": "0.2.15", "scripts": ["day.lgc"], '
                                      '"categories": {"x": 1}}', **{"scripts/day.lgc": "MapInit() {}"}),
                       "d": jmod("D", '{"format": 1, "id": "e"}'),
                       "e": jmod("E", '{"format": 1, "depends": ["c", "a"]}'),
                       "f": jmod("F", '{"format": 1, "depends": "c"}')},
                      [
                        'a: off ("enabled": false in its mod.json)',
                        'b: not loaded - mod.json: it needs OpenLocoland 9.0 or newer, this is 0.2.15',
                        'c: on - 0 new objects, 0 new weapons, 0 new sounds, 0 values',
                        "c:mod.json: categories: the palette's categories are not supported yet - the rest of the mod loads",
                        "d: not loaded - mod.json: id 'e': a mod's id is its folder's name (d)",
                        'e: not loaded - needs the mod a, which is not loaded',
                        'f: not loaded - mod.json: depends: a list of texts is expected (["a", "b"])',
                       ], [
                       ], "v0.2.15-beta.1 (3-gabc1234)"),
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
                       ], [
                        "palette own: d.link '-' 0",
                       ], None),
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
                       'p5: on - 1 new objects, 0 new weapons, 0 new sounds, 1 values - no animation rows, so STAND 1 (a frame a direction): t',
                       'p5:t: no nDir: one direction taken',
                       "p5:t: sizes 30 20 30 (a bush's) - it names no picture (imageFile)",
                       'p5:t: palette.tsv:3: a row of t again (also palette.tsv:2) - the later is taken; a thing is said once',
                       'p5:t: lang\\en\\strings.ini:3: a name of t again (also lang\\en\\strings.ini:2) - the later is taken; a thing is said once',
                      ], [
                       'name p3: car en Car',
                       "palette p4: car.link '-' 0",
                      ], None),
}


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
    r = subprocess.run([TEST_EXE, "--level", res_path, mods_dir, maps_dir, "m1"], capture_output=True, text=True, encoding="latin-1")
    if r.returncode != 0:
        raise SystemExit(f"test_mods.exe --level failed: {r.stderr}")
    c = r.stdout.splitlines()
    sources = res_tool.mod_sources(mods_dir, maps_dir)[0]
    _, _, applied, _ = res_tool.apply_mods(open(res_path, "rb").read(), mods_dir, maps_dir=maps_dir)
    path_of = {s[0]: s[1] for s in sources}
    mods = [res_tool.mod_scripts_input(f, path_of[f], [n for n, _ in added]) for f, added in applied]
    prepared = res_tool.prepare_mod_scripts(mods)
    used, _ = res_tool.map_mods(os.path.join(maps_dir, "m1"), "m1", sources)
    in_use, joined = res_tool.level_mods(mods, prepared, [u[0] for u in used])
    py = (res_tool.scripts_level_text("maps\\m1\\m1.map", in_use, [prepared[k] for k in joined], 229).replace("\r\n", "\n").splitlines()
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
    return line.startswith("palette ") or line.startswith("name ")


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
    c = ([l for l in lines if not l.startswith("added ") and not thing_line(l)], [l for l in lines if l.startswith("added ")],
         open(out_c, "rb").read() if os.path.exists(out_c) else None, open(num_c, "rb").read(), [l for l in lines if thing_line(l)])
    things = {}
    data, report, applied, table = res_tool.apply_mods(open(res_path, "rb").read(), mods_dir, res_tool.read_numbers(num_in), maps_dir,
                                                       os.path.dirname(os.path.abspath(res_path)), version, things)
    res_tool.write_numbers(num_py, table)
    py = (report, [f"added {f}:" + "".join(f" {n}={v}" for n, v in added) for f, added in applied], data, open(num_py, "rb").read(),
          [line for f, _ in applied for line in [f"palette {f}: {i} '{g}' {a}" for i, g, a in things[f][0]] +
           [f"name {f}: {i} {lang} {text}" for i, lang, text in things[f][1]]])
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
    if things is not None and py[4] != things:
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
    r"""The worked example of docs/modding/MODDING.md "One file per object" as a mod: its JSON blocks in order are mod.json, the
    mortar car's objects\car.json and weapons\faster_mortars.json; the gun's picture is the example mod's."""
    text = open(os.path.join(REPO, "docs", "modding", "MODDING.md"), encoding="utf-8").read()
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
             ("6", "52", "17", "0", "29", "342"))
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
            z.writestr(zipfile.ZipInfo(name, (2026, 12, 10, 12, 0, 0)), data, zipfile.ZIP_DEFLATED)
    return buf.getvalue()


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
    print("fields: " + ("ok - src/LocoFix/mod_fields.h and docs/modding/schema/ are what tools/mod_fields.py makes" if not drifted else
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
        got = {l.split(": ", 1)[0]: l.split(": ", 1)[1] for l in py[0] if ":" not in l.split(": ", 1)[0]}   # not a type's sizes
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
        got = {l.split(": ", 1)[0]: l.split(": ", 1)[1] for l in py[0] if not l.startswith("note: ") and ":" not in l.split(": ", 1)[0]}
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
    for case, (mods, expected, things, version) in dict(JSON_CASES, **{"json-doc-example": (doc_example(), None, [
            "palette mortar-test: car_gun '-' 0", "palette mortar-test: car 'GroupTrainCombat' 0",
            "name mortar-test: car en Charybdis mortar car", "name mortar-test: car pl Wagon z moździerzem Charybdy"], None)}).items():
        failures += not json_case(res_path, work, case, mods, expected, things, version)
        cases[case] = None
    failures += not plain_case(work)
    cases["plain-numbers"] = None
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
