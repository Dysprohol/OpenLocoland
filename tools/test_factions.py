r"""Tests of an editor map's fight rules (src/LocoFix/factions.cpp, docs/dev/armies.md "Who answers a hit") without
the game:

- tools/test_factions.cpp built and run with factions.cpp and army_roles.cpp themselves: who takes a grudge from a hit (an object with a
  weapon, and the armed ones that see it - never one that cannot answer), and whom a gun of each army may take on
  its own, for each pair of armies, armed and unarmed, hit and not, with each setting of a map: the neutrals or the
  pirates answering only attackers, in a fight with every side, NEUTRAL TRAINS at FIRES, a weapon of flag 0x80, the
  money crate, a network match, a map without FACTIONS;
- a grudge is made in one place: factions.cpp's note_hit.

    python tools\test_factions.py
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_factions")
TEST_EXE = os.path.join(OUT_DIR, "test_factions.exe")
LOCOFIX = os.path.join(REPO, "src", "LocoFix")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_factions.cpp")
    roles = os.path.join(LOCOFIX, "army_roles.cpp")
    inputs = [source, roles, os.path.join(LOCOFIX, "factions.cpp"), os.path.join(LOCOFIX, "army_roles.h"), os.path.join(LOCOFIX, "patch.h")]
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(p) for p in inputs):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_factions.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" "{roles}" /Fe:test_factions.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def check_one_place():
    """A grudge is given by note_hit alone, and the hit object's goes through can_answer."""
    failures = []
    text = open(os.path.join(LOCOFIX, "factions.cpp"), encoding="utf-8").read()
    code = "\n".join(line.split("//")[0] for line in text.split("\n"))
    start = code.index("void __cdecl note_hit(")
    end = code.index("\n}\n", start)
    calls = [m.start() for m in re.finditer(r"\badd_grudge\(", code)]
    outside = [at for at in calls if not start <= at < end and not code[:at].rstrip().endswith("void")]
    if outside:
        failures.append(f"factions.cpp gives a grudge outside note_hit ({len(outside)} calls)")
    if "if (can_answer(target)) add_grudge(target, by);" not in code[start:end]:
        failures.append("note_hit does not ask can_answer for the object hit")
    for name in os.listdir(LOCOFIX):
        if name.endswith((".cpp", ".h")) and name != "factions.cpp":
            other = open(os.path.join(LOCOFIX, name), encoding="utf-8", errors="replace").read()
            if re.search(r"\b(?:add_grudge|g_grudges)\b", other):
                failures.append(f"{name} touches the grudges (factions.cpp's)")
    return failures


def main():
    build()
    run = subprocess.run([TEST_EXE], capture_output=True, text=True)
    print(run.stdout, end="")
    failures = check_one_place()
    for text in failures:
        print("FAIL " + text)
    if run.returncode != 0:
        failures.append("the fight rules")
    print("all passed" if not failures else "FAILED")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
