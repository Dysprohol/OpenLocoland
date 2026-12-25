r"""Tests of the armies' roles (src/LocoFix/army_roles.cpp, docs/dev/armies.md) without the game:

- tools/test_army_roles.cpp built and run: a map without a table of its own plays as LocoFix's rules by army number
  did (who fires at whom, the grudges, the click, the repair classes: every pair of armies, every FACTIONS_PEACEFUL
  mask, the single game and a network match), then a map's own table and the reader of a map's script, and whether a
  unit's bars are drawn (unit_bars.h: without a mod's field `bars` as before, with it as it says);
- the scripts' money goes through them: in the repository's script changes and the editor's runner no money is
  given to or taken from an army by its number (SetMoney / GetMoney of a literal army), the changes that took the
  original's "army 0" lines away are there, and the creatures' coins go to the army that clicked them;
- armies.lgc declares the externs with the numbers army_roles.cpp (and, for LocalArmy, restart.cpp) answers.

    python tools\test_army_roles.py
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_army_roles")
TEST_EXE = os.path.join(OUT_DIR, "test_army_roles.exe")
SCRIPTS = os.path.join(REPO, "game", "maps", "script")
LOCOFIX = os.path.join(REPO, "src", "LocoFix")

# the original's lines of money by an army's number, each taken away by our change of its file
ORIGINAL_MONEY = {
    "gametact.lgc.patch": ["SetMoney(0,GetMoney(0)+GetVid(165,VID_COUNT0));"],
    "ai_default_event.lgc.patch": ["SetMoney(0,GetMoney(0)+100);", "SetMoney(0,GetMoney(0)+1);"],
    "initdefault.lgc.patch": ["SetMoney(0,MONEY);"],
    "ai_events.lgc.patch": ["iff(1) SetMoney(1,999999);"],
}
# what still names an army's money by its number, with the reason (docs/dev/armies.md "Money")
KEPT = {
    "dokeys.lgc.patch": "the whole file: its original lines come as removed and added lines",
}
LITERAL_MONEY = re.compile(rb"\b(?:Set|Get)Money\(\s*\d")
CREATURES = [268, 416, 422, 511, 512, 513, 514]   # their salute (a click) gives a coin

failures = []


def fail(text):
    failures.append(text)
    print("FAIL " + text)


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_army_roles.cpp")
    inputs = [source, os.path.join(LOCOFIX, "army_roles.cpp"), os.path.join(LOCOFIX, "army_roles.h"),
              os.path.join(LOCOFIX, "unit_bars.h")]
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(p) for p in inputs):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_army_roles.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" /Fe:test_army_roles.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def added_lines(patch):
    return [line[1:] for line in patch.split(b"\n") if line.startswith(b"+") and not line.startswith(b"+++")]


def removed_lines(patch):
    return [line[1:] for line in patch.split(b"\n") if line.startswith(b"-") and not line.startswith(b"---")]


def check_scripts():
    checks = 0
    for name in sorted(os.listdir(SCRIPTS)):
        path = os.path.join(SCRIPTS, name)
        data = open(path, "rb").read()
        lines = added_lines(data) if name.endswith(".patch") else data.split(b"\n")
        for line in lines:
            code = line.split(b"//")[0]
            checks += 1
            if LITERAL_MONEY.search(code) and name not in KEPT:
                fail(f"{name}: money by an army's number: {line.strip().decode('latin-1')}")
    for name, originals in ORIGINAL_MONEY.items():
        removed = [line.strip() for line in removed_lines(open(os.path.join(SCRIPTS, name), "rb").read())]
        for original in originals:
            checks += 1
            if original.encode() not in removed:
                fail(f"{name}: the original's {original} is not taken away")
    # each creature's salute handler (F<vid>_9: AddDengu(), the first player's) gives its coin to the clicking army
    event = open(os.path.join(SCRIPTS, "ai_default_event.lgc.patch"), "rb").read()
    taken = sum(line.strip() == b"AddDengu();" for line in removed_lines(event))
    given = sum(line.strip() == b"AddDenguOf(unit);" for line in added_lines(event))
    checks += 1
    if taken != len(CREATURES) or given != len(CREATURES):
        fail(f"ai_default_event.lgc.patch: {taken} AddDengu() taken away, {given} AddDenguOf(unit) given, "
             f"{len(CREATURES)} creatures")
    # the editor's runner (editor_mission.cpp's script text)
    runner = open(os.path.join(LOCOFIX, "editor_mission.cpp"), "rb").read()
    for line in re.findall(rb'^\s*(?:\w+ )?"(.*)",\s*$', runner, re.M):
        checks += 1
        if LITERAL_MONEY.search(line.split(b"//")[0]):
            fail(f"editor_mission.cpp: the runner's money by an army's number: {line.decode('latin-1')}")
    return checks


def check_externs():
    lgc = open(os.path.join(SCRIPTS, "armies.lgc"), "rb").read().decode("ascii")
    cpp = open(os.path.join(LOCOFIX, "army_roles.cpp"), encoding="utf-8").read()
    declared = dict(re.findall(r"^extern (\w+)\([^)]*\)\s*(\d+);", lgc, re.M))
    answered = {name: number for name, number in re.findall(r"constexpr int EXTERN_\w+ = (\d+);\s*// (\w+)\(", cpp)}
    answered = {v: k for k, v in answered.items()}
    # LocalArmy() - who is looking, only for what is shown - is restart.cpp's, with the other externs of the interface
    restart = open(os.path.join(LOCOFIX, "restart.cpp"), encoding="utf-8").read()
    answered.update({name: number for number, name in re.findall(r"constexpr int EXTERN_\w+ = (\d+);\s*// (LocalArmy)\(", restart)})
    if declared != answered:
        fail(f"armies.lgc declares {declared}, army_roles.cpp and restart.cpp answer {answered}")
    if not re.search(r"\nint \w+=\d+;\s*$", lgc):
        fail("armies.lgc must end with a declaration (the compiler reads one after the last directive)")
    header = open(os.path.join(SCRIPTS, "header.lgc.patch"), "rb").read()
    if b'+#include "maps\\script\\armies.lgc"' not in header:
        fail("header.lgc.patch does not include armies.lgc")
    return 3


# Unit_Draw's tests of an army (docs/dev/armies.md "What a player sees"): patched by unit_info.cpp in every game and by
# nothing else - not by mp.cpp's match alone, not twice
UNIT_DRAW_SITES = ["0x44c25d", "0x44c46c", "0x44c561", "0x44c282"]


def check_unit_info():
    info = open(os.path.join(LOCOFIX, "unit_info.cpp"), encoding="utf-8").read()
    for site in UNIT_DRAW_SITES[:3]:
        if site not in info.lower():
            fail(f"unit_info.cpp does not patch Unit_Draw's test at {site}")
    if "army_sees_hidden(" not in info:
        fail("unit_info.cpp does not ask army_sees_hidden for a hidden object")
    # a mod's bars (676): the decision test_army_roles.cpp checks is the one drawn, and only the drawing reads the field
    if "unit_bars_drawn(" not in info or "mod_look_bars(" not in info:
        fail("unit_info.cpp does not decide by unit_bars_drawn with the type's mod_look_bars")
    for name in os.listdir(LOCOFIX):
        if name.endswith((".cpp", ".h")) and name not in ("unit_info.cpp", "mod_looks.cpp", "mod_looks.h"):
            if "mod_look_bars(" in open(os.path.join(LOCOFIX, name), encoding="utf-8", errors="replace").read():
                fail(f"{name} reads a mod's bars (mod_look_bars): only unit_info.cpp's drawing may")
    for name in os.listdir(LOCOFIX):
        if name.endswith(".cpp") and name != "unit_info.cpp":
            text = open(os.path.join(LOCOFIX, name), encoding="utf-8", errors="replace").read().lower()
            for site in UNIT_DRAW_SITES:
                if re.search(r"\bpatch::\w+\(\s*(?:uintptr_t\()?" + site, text) or \
                        re.search(r"uintptr_t\(" + site + r"\)", text):
                    fail(f"{name} patches Unit_Draw at {site} (unit_info.cpp's)")
    return 1


def main():
    build()
    run = subprocess.run([TEST_EXE], capture_output=True, text=True)
    print(run.stdout, end="")
    if run.returncode != 0:
        failures.append("the roles")
    checks = check_scripts() + check_externs() + check_unit_info()
    print(f"{checks} checks of the scripts' money and the externs, {len(failures)} failed")
    print("all passed" if not failures else "FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
