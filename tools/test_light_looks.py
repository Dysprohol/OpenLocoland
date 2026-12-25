r"""Tests of the reader of the light's looks (src/LocoFix/light_looks.cpp) without the game: tools/test_light_looks.cpp
built and run - a script's pairs read, and a file with a number past an int's range left out without ending the
program (changes.md 524).

    python tools\test_light_looks.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_light_looks")
TEST_EXE = os.path.join(OUT_DIR, "test_light_looks.exe")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_light_looks.cpp")
    inputs = [source, os.path.join(REPO, "src", "LocoFix", "light_looks.cpp"), os.path.join(REPO, "src", "LocoFix", "patch.h")]
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(p) for p in inputs):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_light_looks.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /std:c++17 "{source}" /Fe:test_light_looks.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0 or not os.path.isfile(TEST_EXE):
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def main():
    build()
    run = subprocess.run([TEST_EXE], capture_output=True, text=True, cwd=OUT_DIR)
    print(run.stdout, end="")
    if run.returncode not in (0, 1):
        print(f"the test ended with 0x{run.returncode & 0xffffffff:08X}")
    print("all passed" if run.returncode == 0 else "FAILED")
    return 0 if run.returncode == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
