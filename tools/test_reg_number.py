r"""Test src\LocoFix\reg_number.h, the one reader of the settings page's numbers (the page's GetReg and the game).

    python tools\test_reg_number.py

Builds tools\test_reg_number.cpp into build\LocoFix\test_reg_number.exe (MSVC, as the LocoFix build finds it), which
writes each case into the scratch key HKEY_CURRENT_USER\SOFTWARE\OpenLocolandTest\reg_number, reads it back through
reg_number and removes the key. Needs no copy of the game. Exit code 1 when a case reads otherwise than EXPECTED.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "LocoFix")
EXE = os.path.join(OUT_DIR, "test_reg_number.exe")
SOURCE = os.path.join(HERE, "test_reg_number.cpp")
HEADER = os.path.join(REPO, "src", "LocoFix", "reg_number.h")

EXPECTED = {
    "long": ("number", 2),          # 5000 zeros and a 2: read whole, however long
    "long17": ("number", 2),        # the case the 16-byte readers got wrong
    "empty": ("not_number", 0),
    "spaced": ("number", 2),        # " 2 "
    "tabs": ("number", 3),
    "trailing": ("not_number", 0),  # "2x"
    "leading": ("not_number", 0),   # "1abc" (atoi's 1)
    "text": ("not_number", 0),
    "inner": ("not_number", 0),     # "1 2"
    "plus": ("number", 2),
    "minus": ("number", -1),
    "big": ("not_number", 0),       # past an int
    "intmax": ("number", 2147483647),
    "intmin": ("number", -2147483648),
    "sign": ("not_number", 0),
    "dword": ("number", 3),
    "binary": ("not_number", 0),    # another type
    "qword": ("not_number", 0),
    "expand": ("not_number", 0),
    "nonul": ("number", 12),        # a REG_SZ without its NUL
    "absent": ("missing", 0),
    "nokey": ("missing", 0),
}


def build():
    if os.path.isfile(EXE) and all(os.path.getmtime(EXE) >= os.path.getmtime(p) for p in (SOURCE, HEADER)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    os.makedirs(OUT_DIR, exist_ok=True)
    script = os.path.join(OUT_DIR, "test_reg_number.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{SOURCE}" advapi32.lib /Fe:test_reg_number.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def main():
    build()
    out = subprocess.run([EXE], capture_output=True, text=True, errors="replace")
    got = {}
    for line in out.stdout.splitlines():
        parts = line.split()
        if len(parts) == 3:
            got[parts[0]] = (parts[1], int(parts[2]))
    bad = [(n, want, got.get(n)) for n, want in EXPECTED.items() if got.get(n) != want]
    for n, want, have in bad:
        print(f"FAIL {n}: expected {want}, got {have}")
    print(f"reg_number: {len(EXPECTED) - len(bad)} of {len(EXPECTED)} cases as expected")
    return 1 if bad or out.returncode != 0 else 0


if __name__ == "__main__":
    sys.exit(main())
