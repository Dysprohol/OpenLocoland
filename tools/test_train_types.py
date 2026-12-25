r"""The types the editor gives its own trains (src/LocoFix/train_types.h; changes.md 580): builds
tools\test_train_types.cpp with MSVC into build\tests and runs it with the train types the scripts at hand declare -
game\ of this checkout and any game folder given as an argument (TrainsTactDeclares.lgc, the missions' scripts) -
beside its own list of the game's. It fails when the editor could give one of the 14 numbers kept for the maps'
authors (81-84, 86-88, 91-94, 96-98), a 4x (the AI's helpers) or a type the game declares, or one twice.

    python tools\test_train_types.py [<game folder> ...]

Exits with 1 on a failure.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
OUT_DIR = os.path.join(REPO, "build", "tests")
TEST_EXE = os.path.join(OUT_DIR, "test_train_types.exe")
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

DECLARED = re.compile(rb"^\s*int\s+this_train(\d+)\s*\[", re.M)


def build_test_host():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_train_types.cpp")
    header = os.path.join(REPO, "src", "LocoFix", "train_types.h")
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(source), os.path.getmtime(header)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_train_types.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /std:c++17 "{source}" /Fe:test_train_types.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def declared_types(folders):
    """The train types the game's scripts declare: maps\\script\\*.lgc and the missions' maps\\lNN\\lNN.lgc (an editor
    map's own types are its own, not the game's)."""
    found = set()
    for folder in folders:
        for root, _dirs, files in os.walk(folder):
            rel = os.path.relpath(root, folder).replace("\\", "/").lower()
            for name in files:
                if not name.lower().endswith(".lgc"):
                    continue
                mission = re.fullmatch(r"(?:game/)?maps/l\d\d", rel) and re.fullmatch(r"l\d\d\.lgc", name.lower())
                if not (rel.endswith("maps/script") or mission):
                    continue
                with open(os.path.join(root, name), "rb") as f:
                    found.update(int(n) for n in DECLARED.findall(f.read()))
    return found


def main():
    build_test_host()
    folders = [os.path.join(REPO, "game")] + sys.argv[1:]
    types = declared_types(folders)
    print(f"train types the scripts at hand declare: {len(types)}" + (f" ({', '.join(map(str, sorted(types)))})" if types else ""))
    result = subprocess.run([TEST_EXE] + [str(t) for t in sorted(types)], capture_output=True, text=True, errors="replace")
    sys.stdout.write(result.stdout)
    sys.exit(result.returncode)


if __name__ == "__main__":
    main()
