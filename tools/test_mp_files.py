r"""Tests of the pure part of the files a network match compares by name (src/LocoFix/mp_files.h: the lists' text
and its parser with hostile input, the comparison, whose copy is changed, the words and their fit on the MULTIPLAYER
page, the scripts' includes) without the game: tools/test_mp_files.cpp built and run.

    python tools\test_mp_files.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_mp_files")
TEST_EXE = os.path.join(OUT_DIR, "test_mp_files.exe")


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    source = os.path.join(HERE, "test_mp_files.cpp")
    header = os.path.join(REPO, "src", "LocoFix", "mp_files.h")
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(source), os.path.getmtime(header)):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_mp_files.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /WX /std:c++17 "{source}" /Fe:test_mp_files.exe\r\n')
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def pack_numbering():
    """606: in every pack the words of "the same mods, numbered differently" fit the MULTIPLAYER page whole (the
    page's own fit: the cost of the deletion is never the sentence left out). True when they do."""
    import configparser
    ok = True
    lang = os.path.join(REPO, "lang")
    for code in sorted(os.listdir(lang)):
        ini_path = os.path.join(lang, code, "game", "strings.override.ini")
        if code.startswith("_") or not os.path.isfile(ini_path):
            continue
        info = configparser.ConfigParser(interpolation=None)
        info.read(os.path.join(lang, code, "language.ini"), encoding="utf-8")
        cp = "cp" + info.get("language", "codepage", fallback="1252")
        texts = {}
        for raw in open(ini_path, "rb").read().split(b"\n"):
            line = raw.rstrip(b"\r")
            key, _, value = line.partition(b"=")
            # as the game reads a pack's text (editor_text.cpp read): a backslash and n or t is a new line or a tab
            texts[key.decode("ascii", "replace")] = value.replace(b"\\n", b"\n").replace(b"\\t", b"\t")
        for keys in (("MpModsNumbering", "MpDoNumbering", "MpCauseNumbering"), ("MpModsNumberedThere", "MpDoMods")):
            missing = [k for k in keys if k not in texts]
            if missing:
                print(f"FAIL {code}: no {', '.join(missing)}")
                ok = False
                continue
            sentences = [texts[k] for k in keys]
            broken = [k for k in keys if b"\n" in texts[k] or b"\t" in texts[k]]
            if broken:   # a path written mods\.merged\numbers.tsv would read as mods\.merged, a new line, umbers.tsv
                print(f"FAIL {code}: a new line or a tab in {', '.join(broken)} as the game reads it")
                ok = False
            if keys[0] == "MpModsNumbering" and not (b"numbers.tsv" in texts["MpDoNumbering"] and b"mods\\.merged" in texts["MpDoNumbering"]):
                print(f"FAIL {code}: MpDoNumbering does not name numbers.tsv and mods\\.merged")
                ok = False
            path = os.path.join(OUT_DIR, f"fit-{code}.txt")
            with open(path, "wb") as f:
                f.write(b"\n".join(sentences))
            run = subprocess.run([TEST_EXE, "--fit", path], capture_output=True)
            out = run.stdout.replace(b"\r\n", b"\n").split(b"\n", 1)
            whole = len(out) > 1 and out[1].rstrip(b"\n") == b" ".join(sentences)
            print(f"{code} {keys[0]}: {out[0].decode()}, {'whole' if whole else 'CUT'}")
            if not whole:
                print("FAIL " + out[1].decode(cp, "replace") if len(out) > 1 else "FAIL no page")
                ok = False
    return ok


def main():
    build()
    run = subprocess.run([TEST_EXE], capture_output=True, text=True)
    print(run.stdout, end="")
    packs = pack_numbering()
    print("all passed" if run.returncode == 0 and packs else "FAILED")
    return 0 if run.returncode == 0 and packs else 1


if __name__ == "__main__":
    sys.exit(main())
