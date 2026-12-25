r"""Test ascii_upper of src/LocoFix/editor_mission.cpp: a map's title and header for the menu font and the script,
in capitals and ASCII (632: Polish, German, Hungarian and Czech letters lose their marks, Cyrillic is written in Latin
letters, nothing else outside ASCII is written).

    python tools\test_ascii_upper.py

The function and the two it calls (trim, upper of a wide string) are taken from the source as they are and built
alone with MSVC into build\LocoFix\test_ascii_upper.exe; each case's text is given by its code points. Needs no copy of
the game. Exit code 1 when a case comes out otherwise than expected.
"""
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "LocoFix")
SOURCE = os.path.join(REPO, "src", "LocoFix", "editor_mission.cpp")
HOST = os.path.join(OUT_DIR, "test_ascii_upper.cpp")
EXE = os.path.join(OUT_DIR, "test_ascii_upper.exe")

# (text, length, expected)
CASES = [
    ("\u0141\u00f3d\u017a \u017b\u00f3\u0142\u0107 \u0104\u0119", 24, "LODZ ZOLC AE"),
    ("\u0105\u0107\u0119\u0142\u0144\u00f3\u015b\u017a\u017c", 24, "ACELNOSZZ"),
    ("\u00c4pfel \u00d6l \u00dcber Stra\u00dfe", 32, "AEPFEL OEL UEBER STRASSE"),
    ("\u00e1\u00e9\u00ed\u00fa\u0151\u0171", 24, "AEIUOU"),
    ("\u010ce\u0161tina \u0158eka \u00fa\u017easn\u00fd \u010f\u011b\u0148\u0165\u016f", 32, "CESTINA REKA UZASNY DENTU"),
    ("\u041c\u043e\u0441\u043a\u0432\u0430", 24, "MOSKVA"),
    ("\u0401\u043b\u043a\u0430 \u0429\u0438 \u042f", 24, "YOLKA SHCHI YA"),
    ("\u0430\u0431\u0432\u0433\u0434\u0435\u0436\u0437\u0438\u0439\u043a\u043b\u043c\u043d\u043e\u043f", 64, "ABVGDEZHZIYKLMNOP"),
    ("\u0440\u0441\u0442\u0443\u0444\u0445\u0446\u0447\u0448\u0449\u044a\u044b\u044c\u044d\u044e\u044f", 64,
     "RSTUFKHTSCHSHSHCHYEYUYA"),
    # the characters the table held by mistake until 632 (an en dash, per mille, the degree sign, a-breve) and others
    # outside the table: left out, never a name past the table's end
    ("T\u0165 \u2013 30\u00b0 \u2030 \u0103 \u20ac", 24, "TT  30"),
    ("\u2013\u00b0\u2030", 24, ""),
    ('say "no" \\ here', 24, "SAY NO  HERE"),
    ("a very long title that goes on", 24, "A VERY LONG TITLE THAT G"),
    ("\u0429\u0429\u0429\u0429\u0429\u0429\u0429", 10, "SHCHSHCHSH"),
]


def function(text, head):
    start = text.index(head)
    depth, i = 0, text.index("{", start)
    while True:
        depth += {"{": 1, "}": -1}.get(text[i], 0)
        i += 1
        if depth == 0:
            return text[start:i]


def cpp_wide(s):
    return 'L"' + "".join(c if 32 <= ord(c) < 127 and c not in '"\\' else f"\\x{ord(c):04x}\" L\"" for c in s) + '"'


def build():
    text = open(SOURCE, encoding="utf-8").read()
    parts = [function(text, "std::string trim(const std::string& s) {"), function(text, "std::wstring upper(std::wstring w) {"),
             function(text, "std::string ascii_upper(const std::wstring& text, size_t length) {")]
    host = ["// made by tools/test_ascii_upper.py from src/LocoFix/editor_mission.cpp", "#include <windows.h>",
            "#include <cstdio>", "#include <cwchar>", "#include <string>", ""] + parts + ["", "int main() {"]
    for n, (s, length, _) in enumerate(CASES):
        host.append(f'    std::printf("%d|%s|\\n", {n}, ascii_upper({cpp_wide(s)}, {length}).c_str());')
    host += ["    return 0;", "}", ""]
    os.makedirs(OUT_DIR, exist_ok=True)
    with open(HOST, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(host))
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_ascii_upper.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{HOST}" user32.lib /Fe:test_ascii_upper.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def main():
    build()
    out = subprocess.run([EXE], capture_output=True, text=True, errors="replace")
    got = {}
    for line in out.stdout.splitlines():
        m = re.fullmatch(r"(\d+)\|(.*)\|", line)
        if m:
            got[int(m.group(1))] = m.group(2)
    bad = 0
    for n, (s, length, want) in enumerate(CASES):
        if got.get(n) != want:
            bad += 1
            print(f"FAIL {ascii(s)} ({length}): expected {want!r}, got {got.get(n)!r}")
    print(f"ascii_upper: {len(CASES) - bad} of {len(CASES)} cases as expected")
    return 1 if bad or out.returncode != 0 else 0


if __name__ == "__main__":
    sys.exit(main())
