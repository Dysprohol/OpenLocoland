r"""Tests of the lines that say how full the limits all mods share are (src/LocoFix/mods_limits.h: the object numbers, the
icon places, a mod's icons, why a palette icon has a cell of its own) and of the icon places running out
(src/LocoFix/mod_icons.h plan_icons: the types that found them taken) - change 599, without the game:
tools/test_mods_limits.cpp built and run.

    python tools\test_mods_limits.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_mods_limits")
TEST_EXE = os.path.join(OUT_DIR, "test_mods_limits.exe")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_mods_limits.cpp")
    headers = [os.path.join(REPO, "src", "LocoFix", h) for h in ("mods_limits.h", "mod_icons.h", "mods_merge.h")]
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(p) for p in [source] + headers):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_mods_limits.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /std:c++17 "{source}" /Fe:test_mods_limits.exe\r\n')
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
