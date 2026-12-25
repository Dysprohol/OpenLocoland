r"""Tests of the typed number's input (src/LocoFix/editor_rows.cpp number_field: its row's setter when the level goes,
changes.md 612) without the game: tools/test_number_field.cpp built and run.

    python tools\test_number_field.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_number_field")
TEST_EXE = os.path.join(OUT_DIR, "test_number_field.exe")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_number_field.cpp")
    header = max((os.path.join(REPO, "src", "LocoFix", n) for n in ("editor_rows.cpp", "editor_rows.h")), key=os.path.getmtime)
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(source), os.path.getmtime(header)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_number_field.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" /Fe:test_number_field.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def main():
    build()
    run = subprocess.run([TEST_EXE], capture_output=True, text=True)
    print(run.stdout, end="")
    print("all passed" if run.returncode == 0 else "FAILED")
    return run.returncode


if __name__ == "__main__":
    sys.exit(main())
