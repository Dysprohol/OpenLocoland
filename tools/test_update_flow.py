r"""Tests of the launcher's update decisions (src/LocoFix/update_flow.h) without the game: tools/test_update_flow.cpp
built and run - what the launcher does as it opens and after a check's answer, for the boxes, UpdateLastCheck and
UpdateAsked (changes.md 567).

    python tools\test_update_flow.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_update_flow")
# not "update" in the exe's name: Windows takes such a program for an installer and asks to elevate it
TEST_EXE = os.path.join(OUT_DIR, "launcher_flow_test.exe")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_update_flow.cpp")
    inputs = [source] + [os.path.join(REPO, "src", "LocoFix", f) for f in ("update_flow.h", "update_version.h")]
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(p) for p in inputs):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "launcher_flow_test.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" /Fe:launcher_flow_test.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0 or not os.path.isfile(TEST_EXE):
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def main():
    build()
    run = subprocess.run([TEST_EXE], capture_output=True, text=True, cwd=OUT_DIR)
    print(run.stdout, end="")
    print("all passed" if run.returncode == 0 else "FAILED")
    return 0 if run.returncode == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
