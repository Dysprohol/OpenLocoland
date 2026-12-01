r"""Differential test of the mods' merge: LocoFix's C++ (src/LocoFix/mods_merge.h) against
tools/res_tool.py's `mods`, so the two do not drift apart.

    python tools\test_mods.py [<objects.res>]

Builds tools\test_mods.cpp (which includes mods_merge.h) with MSVC into build\tests, writes the cases
below as mods folders into build\tests\mods (good mods, conflicts, errors, new weapons and sounds, a
mod's own picture, odd values) and the example mod of examples\mods, merges each case with both on top
of objects.res (default: build\game\objects.res, a game build.py made) and compares the report lines,
the object types each mod added and the bytes written. Exits with 1 on a difference or when a case's
report is not the one expected.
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


def mod(name, **files):
    """A mod folder's files: mod.ini (unless given) and the files named (dots as __: objects__tsv)."""
    out = {"mod.ini": INI.format(name)}
    out.update({k.replace("__", "."): v for k, v in files.items()})
    return out


MORTAR = OBJ_HEAD + "1600\tmortar\t0x4\tUNIT\t0x40\t0x17\t10\t10\t20\t40\t26\t1\tvid\\258.vid\n"

# case -> ({folder: {file: text or bytes}}, {folder: the start of its report line})
CASES = {
    "one": ({"a": mod("A", objects__tsv=MORTAR,
                      animations__tsv="nvid\tanim\tframes\tchildZ\tchildNvid\n1600\tFIGHT\t7\t25\t342\n1600\tSTAND\t1\t\t\n")},
            {"a": "on - 1 new objects, 0 new weapons, 0 new sounds, 16 values"}),
    "same-value": ({"a": mod("A", objects__tsv="nvid\tmaxHp\n258\t50\n"),
                    "b": mod("B", objects__tsv="nvid\tmaxHp\n258\t50\n"),
                    "c": mod("C", objects__tsv="nvid\tmaxHp\n258\t0x32\n")},
                   {"a": "on", "b": "on", "c": "on"}),
    "field-conflict": ({"a": mod("A", objects__tsv="nvid\tmaxHp\n258\t50\n"),
                        "b": mod("B", objects__tsv="nvid\tspeed\tmaxHp\n258\t5\t60\n"),
                        "c": mod("C", objects__tsv="nvid\tspeed\n258\t5\n")},
                       {"a": "on", "b": "not loaded - conflict with a: objects 258 maxHp", "c": "on"}),
    "both-add": ({"a": mod("A", objects__tsv=MORTAR), "b": mod("B", objects__tsv=MORTAR)},
                 {"a": "on", "b": "not loaded - conflict with a: both add object 1600"}),
    "anim-of-other": ({"a": mod("A", objects__tsv=MORTAR),
                       "b": mod("B", animations__tsv="nvid\tanim\tframes\n1600\tSTAND\t2\n")},
                      {"a": "on", "b": "not loaded - conflict with a: object 1600 is that mod's"}),
    "anim-conflict": ({"a": mod("A", animations__tsv="nvid\tanim\tframes\n258\tFIGHT\t3\n"),
                       "b": mod("B", animations__tsv="nvid\tanim\tframes\n258\tANI_FIGHT\t4\n"),
                       "c": mod("C", animations__tsv="nvid\tanim\tframes\n258\t8\t3\n")},
                      {"a": "on", "b": "not loaded - conflict with a: animations 258 FIGHT frames", "c": "on"}),
    "out-of-range": ({"a": mod("A", objects__tsv=OBJ_HEAD.split("\tname")[0] + "\tmaxHp\n1000\t5\n"),
                      "b": mod("B", objects__tsv="nvid\tmaxHp\n950\t5\n")},
                     {"a": "not loaded - objects.tsv:2: a new object takes a number from 1600 to 1999, not 1000",
                      "b": "on"}),
    "weapons": ({"a": mod("A", objects__tsv=MORTAR.replace("\t26\t1\t", "\t+2\t1\t"),
                          weapons__tsv="index\tkind\treloadTime\tbattleRange\n+1\t4\t1000\t100\n+2\t4\t2000\t200.5\n26\t\t9000\t\n"),
                 "b": mod("B", objects__tsv=MORTAR.replace("1600", "1601").replace("\t26\t1\t", "\t+1\t1\t"),
                          weapons__tsv="index\tkind\tdetectRange\n+1\t4\t300\n")},
                {"a": "on - 1 new objects, 2 new weapons", "b": "on - 1 new objects, 1 new weapons"}),
    "weapons-order": ({"a": mod("A", weapons__tsv="index\tkind\n+2\t4\n")},
                      {"a": "not loaded - weapons.tsv:2: new weapons are +1, +2 ... in order, not +2"}),
    "weapons-plain-new": ({"a": mod("A", weapons__tsv="index\tkind\n55\t4\n")},
                          {"a": "not loaded - weapons.tsv:2: no weapon 55 in the game"}),
    "plus-missing": ({"a": mod("A", objects__tsv=MORTAR.replace("\t26\t1\t", "\t+2\t1\t"),
                               weapons__tsv="index\tkind\n+1\t4\n")},
                     {"a": "not loaded - +2 names a new weapon the mod does not add (weapons.tsv adds 1)"}),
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
                   "g": "not loaded - objects.tsv:2: sizeX '1e39': too big for a float"}),
    "values": ({"a": mod("A", objects__tsv="nvid\tsizeX\tsizeY\tsizeZ\tspriteClass\tflags\trotateTime\tunknown_54\tgammaR\n"
                                           "258\t1e2\t0x3f800000\t-0\tunit\t64\t 2.5 \t" + "01" * 28 + "\t-255\n"
                                           "259\t+3\t.5\t-1.25\t5\t-0x10\t1e-45\t" + "00 " * 28 + "\t\n")},
               {"a": "on - 0 new objects, 0 new weapons, 0 new sounds, 15 values"}),
    "bad-column": ({"a": mod("A", objects__tsv="nvid\tmaxHP\n258\t5\n"), "b": mod("B", objects__tsv="maxHp\n5\n"),
                    "c": mod("C", animations__tsv="nvid\tframes\n258\t5\n")},
                   {"a": "not loaded - objects.tsv: no column maxHP in objects",
                    "b": "not loaded - objects.tsv: the key column nvid is missing",
                    "c": "not loaded - animations.tsv: the key column anim is missing"}),
    "too-many-cells": ({"a": mod("A", objects__tsv="nvid\tmaxHp\n258\t5\t6\n")},
                       {"a": "not loaded - objects.tsv:2: 3 cells, 2 columns"}),
    "switches": ({"a": {"mod.ini": "[mod]\nname=A\nenabled=0\n", "objects.tsv": "nvid\tmaxHp\n258\t5\n"},
                  "my mod": mod("Spaces", objects__tsv="nvid\tmaxHp\n258\t5\n"),
                  "_hidden": mod("Hidden", objects__tsv="nvid\tmaxHp\n258\t5\n"),
                  "no-ini": {"objects.tsv": "nvid\tmaxHp\n258\t5\n"}},
                 {"a": "off (enabled=0 in its mod.ini)",
                  "my mod": "not loaded - the folder's name may have only letters a-z, digits, - and _"}),
    "own-files": ({"a": mod("A", objects__tsv=MORTAR.replace("vid\\258.vid", "vid/own.vid") +
                            "1601\tother\t0x4\tUNIT\t0x40\t0x17\t10\t10\t20\t40\t26\t1\tvid\\258.vid\n",
                            sounds__tsv="index\tparam\tfile1\tfile2\n+1\t3\twav\\boom.wav\twav\\001.wav\n",
                            animations__tsv="nvid\tanim\tframes\tsfx\n1600\tFIGHT\t1\t+1\n",
                            **{"vid/own.vid": b"RES not a real picture", "wav/boom.wav": b"RIFF"})},
                  {"a": "on - 2 new objects, 0 new weapons, 1 new sounds"}),
    "constants": ({"a": mod("A", constants__tsv="index\tvalue\n2\t200\n"),
                   "b": mod("B", constants__tsv="index\tvalue\n2\t300\n"),
                   "c": mod("C", constants__tsv="index\tvalue\n26\t1\n")},
                  {"a": "on", "b": "not loaded - conflict with a: constants 2 value",
                   "c": "not loaded - constants.tsv:2: no constant 26 (0-25)"}),
    "names": ({"a": mod("A", objects__tsv="nvid\tname\n258\tмортира\n"),
               "b": mod("B", objects__tsv="nvid\tname\n259\tmoździerz\n")},
              {"a": "on", "b": "not loaded - objects.tsv:2: name 'moździerz': a letter the game's code page"}),
    "file-forms": ({"a": {"mod.ini": "﻿[mod]\r\nname=A\r\n", "Objects.TSV": "﻿# comment\r\nnvid\tmaxHp\r\n\r\n258\t7\r\n"}},
                   {"a": "on - 0 new objects, 0 new weapons, 0 new sounds, 1 values"}),
    "bad-anim": ({"a": mod("A", animations__tsv="nvid\tanim\tframes\n258\tJUMP\t1\n"),
                  "b": mod("B", animations__tsv="nvid\tanim\tframes\n1700\tSTAND\t1\n"),
                  "c": mod("C", objects__tsv="nvid\tmaxHp\nfoo\t1\n")},
                 {"a": "not loaded - animations.tsv:2: animation is 0-16 or an ANI_ name",
                  "b": "not loaded - animations.tsv:2: no object 1700",
                  "c": "not loaded - objects.tsv:2: nvid foo is not a number"}),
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


def run_case(res_path, mods_dir, work):
    """(report lines, added lines, bytes or None) of both."""
    out_c, out_py = os.path.join(work, "c.res"), os.path.join(work, "py.res")
    for p in (out_c, out_py):
        if os.path.exists(p):
            os.remove(p)
    r = subprocess.run([TEST_EXE, res_path, mods_dir, out_c], capture_output=True, text=True, encoding="utf-8")
    if r.returncode != 0:
        raise SystemExit(f"test_mods.exe failed: {r.stderr}")
    lines = r.stdout.splitlines()
    c = ([l for l in lines if not l.startswith("added ")], [l for l in lines if l.startswith("added ")],
         open(out_c, "rb").read() if os.path.exists(out_c) else None)
    data, report, applied = res_tool.apply_mods(open(res_path, "rb").read(), mods_dir)
    py = (report, [f"added {f}:" + "".join(f" {n}" for n in added) for f, added in applied], data)
    return c, py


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
        cases["example-" + name] = (None, {name: "on"})
    for case, (mods, expected) in cases.items():
        mods_dir = os.path.join(work, case)
        if mods is None:
            if os.path.isdir(mods_dir):
                shutil.rmtree(mods_dir)
            shutil.copytree(os.path.join(examples, case[len("example-"):]), os.path.join(mods_dir, case[len("example-"):]))
        else:
            write_case(mods_dir, mods)
        c, py = run_case(res_path, mods_dir, work)
        problems = []
        if c[0] != py[0]:
            problems.append("reports differ:\n  C++:    " + "\n          ".join(c[0]) + "\n  Python: " + "\n          ".join(py[0]))
        if c[1] != py[1]:
            problems.append(f"added differ: C++ {c[1]}, Python {py[1]}")
        if c[2] != py[2]:
            problems.append("the bytes differ" if c[2] and py[2] else f"one wrote nothing (C++ {c[2] is not None}, Python {py[2] is not None})")
        if py[2] is not None and res_tool.read_tables(py[2]) is None:
            problems.append("the output does not read back")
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
            if (images.get("1600"), images.get("1601"), files["file1"], files["file2"]) != (
                    r"mods\a\vid\own.vid", r"vid\258.vid", r"mods\a\wav\boom.wav", r"wav\001.wav"):
                problems.append(f"own files not as expected: {images.get('1600')}, {images.get('1601')}, {files}")
        print(f"{case}: {'ok' if not problems else 'FAILED'}" + "".join("\n  " + p for p in problems))
        for line in py[0]:
            print("    " + line)
        failures += bool(problems)
    print(f"{len(cases) - failures} of {len(cases)} cases agree")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
