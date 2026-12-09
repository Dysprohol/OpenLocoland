r"""Differential test of the mods' merge: LocoFix's C++ (src/LocoFix/mods_merge.h) against
tools/res_tool.py's `mods`, so the two do not drift apart.

    python tools\test_mods.py [<objects.res>] [--restool-sample <folder RESTool's Unpack wrote for that objects.res>]

Builds tools\test_mods.cpp (which includes mods_merge.h) with MSVC into build\tests, writes the cases
below as mods folders into build\tests\mods (good mods, conflicts, errors, names and requires=, the
number table kept from an earlier merge, a full pool, a mod's own files, odd values) and the example
mods of examples\mods, merges each case with both on top of objects.res (default:
build\game\objects.res, a game build.py made) and compares the report lines, the object types each mod
added with their numbers, the number table and the bytes written. Mods in RESTool's files (RT_CASES,
restool_cases): the same, the game's own data written as those files and read back, the whole game as such
a mod, each example mod in that form. Sizes a new type leaves out, measured from its picture (SIZE_CASES): the
report word for word and the sizes in the merged file. nDir below 1 (NDIR_CASES): the report word for word, nDir and
STAND in the merged file. What a mod gives that does nothing (WARN_CASES): the report word for word. Exits with 1 on a difference or when a case's report is not the one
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
    "bad-column": ({"a": mod("A", objects__tsv="nvid\tmaxHP\n258\t5\n"), "b": mod("B", objects__tsv="maxHp\n5\n"),
                    "c": mod("C", animations__tsv="nvid\tframes\n258\t5\n")},
                   {"a": "not loaded - objects.tsv: no column maxHP in objects",
                    "b": "not loaded - objects.tsv: the key column nvid is missing",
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


def sprite(looks, flags=0xd, width=40, height=80):
    """A sprite .vid's bytes for the sizes' cases (not a picture of the game): a frame per look, each a block of
    `w` x `h` drawn pixels standing on the middle row of the box (the object's place), x from 4, its pixels' height half
    their rows above the middle (with flags 0xd; 0x9 has no heights). Measured: the width w, the tallest pixel h // 2,
    or without heights h (the rows above the middle)."""
    foot = height // 2
    frames = []
    for w, h in looks:
        rec = struct.pack("<hhh", 0, foot - h, h + 1)   # no shadow points, the first row, the rows
        for y in range(foot - h, foot + 1):
            rec += bytes([4, w]) + (b"".join(struct.pack("<H", 1024 + 8 * ((foot - y) // 2)) for _ in range(w)) if flags & 4 else b"")
            rec += bytes([7]) * w + b"\0\0"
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
                        "game\t2\tOBJECT\t1\t\t\t\t1\tvid\\258.vid\n"               # the game's picture
                        "lost\t2\tOBJECT\t1\t\t\t\t1\tvid\\nothing.vid\n"           # no such file
                        "junk\t2\tOBJECT\t1\t\t\t\t1\tvid\\junk.vid\n"              # not a picture
                        "nopic\t2\tOBJECT\t1\t\t\t9\t1\t\n"                         # no picture at all
                        "258\t\t\t\t\t\t\t\t\n"                                     # a game's type: an empty cell no change
                        "259\t\t\t\t-1\t\t\t\t\n",                                  # ... and -1 written as it is
                        animations__tsv="nvid\tanim\tframes\nsteps\tSTAND\t2\n",
                        **{"vid/tree.vid": sprite(SIZE_LOOKS), "vid/flat.vid": sprite(SIZE_LOOKS, 0x9),
                           "vid/junk.vid": b"RES not a picture"})},
              ["a: on - 10 new objects, 0 new weapons, 0 new sounds, 56 values - no animation rows, so STAND 1 (a frame a direction): "
               "empty, flat, game, junk, kept, lost, minus, nopic, one",
               "a:empty: sizes 30 20 15 from its picture vid\\tree.vid",
               "a:flat: sizes 30 20 30 from its picture vid\\flat.vid (no heights of its pixels: sizeZ is how far it reaches above "
               "its middle)",
               "a:game: sizes 22 15 28 from the game's picture vid\\258.vid",
               "a:junk: sizes 30 20 30 (a bush's) - its picture vid\\junk.vid cannot be measured: not a picture file",
               "a:lost: sizes 30 20 30 (a bush's) - its picture vid\\nothing.vid cannot be measured: no such file",
               "a:minus: sizes 30 20 15 from its picture vid\\tree.vid",
               "a:nopic: sizeX 30, sizeY 20 (a bush's) - it names no picture (imageFile)",
               "a:one: sizeY 20, sizeZ 15 from its picture vid\\tree.vid",
               "a:steps: sizes 20 13 10 from its picture vid\\tree.vid"],
              {"kept": (384, 384, 384), "empty": (30, 20, 15), "minus": (30, 20, 15), "one": (0, 20, 15), "steps": (20, 13, 10),
               "flat": (30, 20, 30), "game": (22, 15, 28), "lost": (30, 20, 30), "junk": (30, 20, 30), "nopic": (30, 20, 9),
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


def build_test_host():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_mods.cpp")
    headers = [os.path.join(REPO, "src", "LocoFix", h) for h in ("mods_merge.h", "vid_sizes.h")]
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
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /std:c++17 "{source}" /Fe:test_mods.exe\r\n')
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


def run_case(res_path, mods_dir, work, numbers, maps_dir=None):
    """(report lines, added lines, bytes or None, number table text) of both."""
    out_c, out_py = os.path.join(work, "c.res"), os.path.join(work, "py.res")
    num_in, num_c, num_py = (os.path.join(work, n) for n in ("numbers-in.tsv", "numbers-c.tsv", "numbers-py.tsv"))
    for p in (out_c, out_py, num_c, num_py):
        if os.path.exists(p):
            os.remove(p)
    with open(num_in, "w", encoding="utf-8", newline="\n") as f:
        f.write(numbers or "")
    r = subprocess.run([TEST_EXE, res_path, mods_dir, out_c, num_in, num_c] + (["--maps", maps_dir] if maps_dir else []),
                       capture_output=True, text=True, encoding="utf-8")
    if r.returncode != 0:
        raise SystemExit(f"test_mods.exe failed: {r.stderr}")
    lines = r.stdout.splitlines()
    c = ([l for l in lines if not l.startswith("added ")], [l for l in lines if l.startswith("added ")],
         open(out_c, "rb").read() if os.path.exists(out_c) else None, open(num_c, "rb").read())
    data, report, applied, table = res_tool.apply_mods(open(res_path, "rb").read(), mods_dir, res_tool.read_numbers(num_in), maps_dir,
                                                       os.path.dirname(os.path.abspath(res_path)))
    res_tool.write_numbers(num_py, table)
    py = (report, [f"added {f}:" + "".join(f" {n}={v}" for n, v in added) for f, added in applied], data, open(num_py, "rb").read())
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


def main(argv):
    sample = None
    if "--restool-sample" in argv[:-1]:   # a folder RESTool's Unpack wrote for this objects.res: compared byte for byte
        at = argv.index("--restool-sample")
        sample, argv = argv[at + 1], argv[:at] + argv[at + 2:]
    res_path = argv[0] if argv else os.path.join(REPO, "build", "game", "objects.res")
    if not os.path.isfile(res_path):
        sys.exit(f"{res_path} not found - build a game first (tools\\build.py) or name an objects.res")
    build_test_host()
    work = os.path.join(OUT_DIR, "mods")
    os.makedirs(work, exist_ok=True)
    failures = 0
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
    count, failed = restool_cases(res_path, work, sample)
    cases.update((f"restool {i}", None) for i in range(count))
    failures += failed
    for case, (layout, expected) in USE_CASES.items():
        failures += not use_case(work, case, layout, expected)
        cases[case] = None
    print(f"{len(cases) - failures} of {len(cases)} cases agree")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
