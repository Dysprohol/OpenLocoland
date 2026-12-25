r"""Builds one test program of tools\ with MSVC (x86, as the other compiled tests) into build\tests\<name>.exe, for a
test that takes its program as an argument (tools/test_wormhole_crypto.py).

    python tools\build_test_program.py tools\test_wormhole_crypto.cpp

Exits with the compiler's code.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

source = os.path.abspath(sys.argv[1])
out = os.path.join(os.path.dirname(HERE), "build", "tests")
os.makedirs(out, exist_ok=True)
bat = vcvars32()
if not bat:
    sys.exit("No MSVC compiler with the C++ tools.")
name = os.path.splitext(os.path.basename(source))[0]
script = os.path.join(out, name + ".bat")
with open(script, "w", encoding="ascii") as f:
    f.write(f'@echo off\r\ncall "{bat}" >nul || exit /b 1\r\ncd /d "{out}"\r\n')
    f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /std:c++17 "{source}" /Fe:{name}.exe\r\n')
r = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
if r.returncode:
    print(r.stdout + r.stderr)
else:
    print(os.path.join(out, name + ".exe"))
sys.exit(r.returncode)
