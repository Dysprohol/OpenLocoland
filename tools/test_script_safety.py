r"""The rules of what a map's script may name (src/LocoFix/script_paths.h; docs/dev/engine.md "What a map's script may
do"): builds tools\test_script_safety.cpp with MSVC into build\tests and runs it - every write, read, registry value
and link the game's own scripts and the editor's maps use must pass, every way out tried there must not; and the
disk's answer (src/LocoFix/script_disk.h) on this computer's disk, in %TEMP%: a junction out of a map's folder and a
hard link to a file beside the exe refused, the name removed before a write keeping the other name's content. Then every
SetReg / DelReg value name the scripts at hand write (game\ of this checkout - LocoFix's script patches - and a game
folder given as an argument: the game's own scripts and the players' maps there) is put to the same rule.

    python tools\test_script_safety.py [<game folder> ...]

Exits with 1 on a failure.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT_DIR = os.path.join(REPO, "build", "tests")
TEST_EXE = os.path.join(OUT_DIR, "test_script_safety.exe")
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402


def build_test_host():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_script_safety.cpp")
    headers = [os.path.join(REPO, "src", "LocoFix", h) for h in ("script_paths.h", "script_disk.h", "mods_merge.h")]
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max([os.path.getmtime(source)] + [os.path.getmtime(h) for h in headers]):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_script_safety.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /std:c++17 "{source}" /Fe:test_script_safety.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


# SetReg / DelReg with the key as a text (or CAMP_PLAYERS, menu.lgc's name for it) and the value's name: texts,
# itoa(...) and a campaign's folder joined with '+'.
CALL = re.compile(r'\b(SetReg|DelReg)\s*\(\s*("[^"]*"|CAMP_PLAYERS)\s*,\s*((?:"[^"]*"|itoa\([^()]*(?:\([^()]*\))?[^()]*\)|CampaignFolder\([^()]*\)|\bc\b|\+|\s)+)')


def value_name(expr):
    """The name the scripts' expression gives, its numbers 0 and a campaign's folder "camp"; None for another kind."""
    name = ""
    for token in re.findall(r'"[^"]*"|itoa\([^()]*(?:\([^()]*\))?[^()]*\)|CampaignFolder\([^()]*\)|\bc\b|\+|\S+', expr):
        if token == "+":
            continue
        if token.startswith('"'):
            name += token[1:-1]
        elif token.startswith("itoa("):
            name += "0"
        elif token == "c" or token.startswith("CampaignFolder("):
            name += "camp"
        else:
            return None
    return name


def scripts(folder):
    for d, _, files in os.walk(folder):
        for f in files:
            if f.lower().endswith((".lgc", ".lgc.patch")):
                yield os.path.join(d, f)


def main():
    build_test_host()
    result = subprocess.run([TEST_EXE], capture_output=True, text=True, errors="replace")
    sys.stdout.write(result.stdout)
    failed = result.returncode != 0
    names = {}
    for folder in [os.path.join(REPO, "game")] + sys.argv[1:]:
        if not os.path.isdir(folder):
            print(f"note: {folder} is not there - skipped")
            continue
        for path in scripts(folder):
            text = re.sub(r"//[^\n]*", "", open(path, "rb").read().decode("cp1251", "replace"))
            for m in CALL.finditer(text):
                name = value_name(m.group(3))
                if name is not None:
                    names.setdefault(name, path)
    listed = sorted(names)
    answers = subprocess.run([TEST_EXE, "--names"], input="\n".join(listed) + "\n", capture_output=True, text=True).stdout.split()
    bad = [n for n, a in zip(listed, answers) if a != "yes"]
    print(f"{len(listed)} value names the scripts write, {len(bad)} refused by the rule")
    for n in bad:
        print(f"FAIL the script {names[n]} writes the value {n!r}, which the rule refuses")
    return 1 if failed or bad or len(answers) != len(listed) else 0


if __name__ == "__main__":
    sys.exit(main())
