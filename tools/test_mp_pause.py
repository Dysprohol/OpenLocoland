r"""Tests of the network match's pause rules (src/LocoFix/mp_pause.h: asks, agreement, lapse, withdrawal, the count to go
on, both Esc menus, what becomes of a command in a hold, the same decision on both machines) without the game:
tools/test_mp_pause.cpp built and run.

    python tools\test_mp_pause.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_mp_pause")
TEST_EXE = os.path.join(OUT_DIR, "test_mp_pause.exe")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_mp_pause.cpp")
    header = os.path.join(REPO, "src", "LocoFix", "mp_pause.h")
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(source), os.path.getmtime(header)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_mp_pause.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" /Fe:test_mp_pause.exe\r\n')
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
