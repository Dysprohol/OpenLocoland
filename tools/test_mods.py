r"""Differential test of the mods' merge: LocoFix's C++ (src/LocoFix/mods_merge.h) against
tools/res_tool.py's `mods`, so the two do not drift apart.

    python tools\test_mods.py [<objects.res>]

Builds tools\test_mods.cpp (which includes mods_merge.h) with MSVC into build\tests, writes the cases
below as mods folders into build\tests\mods (good mods, conflicts, errors, names and requires=, the
number table kept from an earlier merge, a full pool, a mod's own files, odd values) and the example
mods of examples\mods, merges each case with both on top of objects.res (default:
build\game\objects.res, a game build.py made) and compares the report lines, the object types each mod
added with their numbers, the number table and the bytes written. Exits with 1 on a difference or when
a case's report is not the one expected.
"""
import os
import shutil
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


def own_vid(name, version):
    """A mod with a picture of its own (vid\\own.vid) and the version given."""
    return {"mod.ini": f"[mod]\nname={name}\nversion={version}\n", "objects.tsv": mortar().replace("vid\\258.vid", "vid\\own.vid"),
            "vid/own.vid": b"not a picture"}


# Mods the maps bring along (maps\<map>\mods\<id>\): case -> ({"mods": {folder: files}, "maps": {map: {folder: files}}},
# {folder: the start of its report line}, [the notes' starts], the imageFile expected for 1300 or None)
MAP_CASES = {
    "map-only": ({"mods": {}, "maps": {"m1": {"g": own_vid("G", "1.0")}}},
                 {"g": "on - 1 new objects, 0 new weapons, 0 new sounds, 12 values - with the map m1"}, [], r"maps\m1\mods\g\vid\own.vid"),
    "map-tie": ({"mods": {"g": own_vid("G", "1.0")}, "maps": {"m1": {"g": own_vid("G", "1.0")}}},
                {"g": "on - 1 new objects"}, ["g: its copy with the map m1 is not used - the one of mods\\ is (the same version 1.0)"],
                r"mods\g\vid\own.vid"),
    "map-newer": ({"mods": {"g": own_vid("G", "1.0")}, "maps": {"m1": {"g": own_vid("G", "1.0")}, "m2": {"g": own_vid("G", "1.10")}}},
                  {"g": "on - 1 new objects, 0 new weapons, 0 new sounds, 12 values - with the map m2"},
                  ["g: its copy with the map m1 is not used - the one of mods\\ is (the same version 1.0)",
                   "g: its copy in mods\\ is not used - the one with the map m2 is (version 1.10, that one 1.0)"],
                  r"maps\m2\mods\g\vid\own.vid"),
    "map-no-map": ({"mods": {}, "maps": {"m1": {"g": own_vid("G", "1.0")}}}, {}, [], None),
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
    "use-leftover": ({"mods": {"used": {"mod.ini": "[mod]\nname=Used\nversion=1.1\n", "objects.tsv": mortar()},
                               "dep": mod("Dep", objects__tsv=mortar())},
                      "maps": {"m1": {"files": {"m1.mods": "1300\tused:mortar\n"},
                                      "mods": {"used": mod("Used", objects__tsv=mortar()),
                                               "unused": mod("Unused", objects__tsv=mortar()),
                                               "values": mod("Values", requires="dep", objects__tsv=VALUES_ONLY),
                                               "plain": mod("Plain"),
                                               "named": mod("Named", objects__tsv="nvid\tmaxHp\ndep:mortar\t5\n258\t6\n"),
                                               "_hidden": mod("Hidden", objects__tsv=mortar()),
                                               "no-ini": {"objects.tsv": mortar()}}}}},
                     ["use dep mods\\dep needed by values", "use named maps\\m1\\mods\\named kept - in the map's mods folder, it adds no object type",
                      "use plain maps\\m1\\mods\\plain kept - in the map's mods folder, it adds no object type",
                      "use used mods\\used its objects: mortar",
                      "use values maps\\m1\\mods\\values kept - in the map's mods folder, it adds no object type", "left unused"]),
}


def build_test_host():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_mods.cpp")
    header = os.path.join(REPO, "src", "LocoFix", "mods_merge.h")
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(source), os.path.getmtime(header)):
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
    data, report, applied, table = res_tool.apply_mods(open(res_path, "rb").read(), mods_dir, res_tool.read_numbers(num_in), maps_dir)
    res_tool.write_numbers(num_py, table)
    py = (report, [f"added {f}:" + "".join(f" {n}={v}" for n, v in added) for f, added in applied], data, open(num_py, "rb").read())
    return c, py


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
    res_path = argv[0] if argv else os.path.join(REPO, "build", "game", "objects.res")
    if not os.path.isfile(res_path):
        sys.exit(f"{res_path} not found - build a game first (tools\\build.py) or name an objects.res")
    build_test_host()
    work = os.path.join(OUT_DIR, "mods")
    os.makedirs(work, exist_ok=True)
    failures = 0
    cases = dict(CASES)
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
        got = {l.split(": ", 1)[0]: l.split(": ", 1)[1] for l in py[0]}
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
                with open(os.path.join(game, "maps", m, m + ".map"), "wb") as f:
                    f.write(b"MAP")
        c, py = run_case(res_path, os.path.join(game, "mods"), work, None, os.path.join(game, "maps"))
        problems = []
        if c[0] != py[0]:
            problems.append("reports differ:\n  C++:    " + "\n          ".join(c[0]) + "\n  Python: " + "\n          ".join(py[0]))
        if c[1] != py[1] or c[2] != py[2] or c[3] != py[3]:
            problems.append("added, bytes or number tables differ")
        got = {l.split(": ", 1)[0]: l.split(": ", 1)[1] for l in py[0] if not l.startswith("note: ")}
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
    for case, (layout, expected) in USE_CASES.items():
        failures += not use_case(work, case, layout, expected)
        cases[case] = None
    print(f"{len(cases) - failures} of {len(cases)} cases agree")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
