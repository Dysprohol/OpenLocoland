r"""Tests lang\unit-names.tsv, the table of the game's unit names an install has for the mods' and maps' authors
(build.write_unit_names, written at the end of every build: an install and an update).

    python tools\test_unit_names.py [--target <an assembled game folder>]

Always, on a made-up install: the file is written and is one of the build's own files (written_files: Setup's record,
so an update keeps it current and Uninstall takes it), UTF-8 with a BOM, a header row VID, objects.res and the six
languages; a row per VID of the packs' [Units] in VID order; a name that refers to another ("{Units:511}") is the one
it refers to; a pack the install lacks gives an empty column, its code page is read right (ł, ö, Cyrillic).
With --target (an assembled game, e.g. build\base): its own file as a build writes it now, with VID 5 named in
every pack it has and its objects.res name.
"""
import argparse
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build  # noqa: E402
import languages  # noqa: E402

PACKS = {   # code: [Units] of a made-up strings.ini (invented names, none of the game's)
    "en": "5=Kettle Wagon\r\n20=Brass Spout\r\n511=Snow Weasel\r\n517={Units:511}\r\n",
    "pl": "20=Złoty kurek\r\n5=Wagon czajnik\r\n511=Śnieżna łasica\r\n517={Units:511}\r\n",
    "de": "5=Kesselwagen\r\n20=Messingtülle\r\n",
    "ru": "5=Чайный вагон\r\n20=Медный носик\r\n511=Снежная ласка\r\n",
}


def made_up(folder):
    for code, units in PACKS.items():
        cp = f"cp{languages.pack_value(code, 'codepage', '1252')}"
        os.makedirs(os.path.join(folder, "lang", code))
        text = "[strings]\r\nMenuNew=x\r\n[Units]\r\n" + units + "[MouseTips]\r\n5=not a unit\r\n"
        with open(os.path.join(folder, "lang", code, "strings.ini"), "wb") as f:
            f.write(text.encode(cp))


def read_table(folder):
    with open(os.path.join(folder, build.UNIT_NAMES), "rb") as f:
        data = f.read()
    assert data.startswith(b"\xef\xbb\xbf"), "no BOM"
    lines = data[3:].decode("utf-8").split("\r\n")
    assert lines[-1] == "", "the last row without its line end"
    return [line.split("\t") for line in lines[:-1]]


def test_made_up():
    folder = tempfile.mkdtemp(prefix="unit_names_")
    try:
        made_up(folder)
        build.WRITTEN.clear()
        assert build.write_unit_names(folder) == 1
        assert os.path.normcase(build.UNIT_NAMES) in build.written_files(folder), "not in the build's record"
        rows = read_table(folder)
        head = ["VID", "objects.res"] + list(build.UNIT_NAME_LANGUAGES)
        assert rows[0] == head, rows[0]
        table = {int(r[0]): dict(zip(head, r)) for r in rows[1:]}
        assert [int(r[0]) for r in rows[1:]] == [5, 20, 511, 517], "rows not the [Units] in VID order"
        assert all(len(r) == len(head) for r in rows)
        assert table[5]["en"] == "Kettle Wagon" and table[5]["pl"] == "Wagon czajnik" and table[5]["de"] == "Kesselwagen"
        assert table[5]["ru"] == "Чайный вагон" and table[20]["pl"] == "Złoty kurek" and table[20]["de"] == "Messingtülle"
        assert table[517]["en"] == "Snow Weasel" and table[517]["pl"] == "Śnieżna łasica", table[517]
        assert table[5]["cs"] == table[5]["hu"] == "", "a pack the install lacks"
        assert table[511]["de"] == "", "a name the pack lacks"
        assert table[5]["objects.res"] == "", "no objects.res: no internal names"
        assert build.write_unit_names(folder) == 0, "written again though nothing changed"
    finally:
        shutil.rmtree(folder, ignore_errors=True)
    print("unit-names: the made-up install's table is right")


def test_target(target):
    build.WRITTEN.clear()
    build.write_unit_names(target)
    rows = read_table(target)
    head = rows[0]
    five = next(dict(zip(head, r)) for r in rows[1:] if r[0] == "5")
    packs = [c for c in build.UNIT_NAME_LANGUAGES if os.path.isfile(os.path.join(target, "lang", c, "strings.ini"))]
    assert packs, f"{target}: no language pack"
    for code in packs:
        assert five[code], f"{target}: VID 5 has no name in {code}"
    assert five["objects.res"], f"{target}: VID 5 has no objects.res name"
    print(f"unit-names: {target}: {len(rows) - 1} units, VID 5 named in {', '.join(packs)} ({five['objects.res']})")


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("--target")
    args = parser.parse_args()
    sys.stdout.reconfigure(errors="backslashreplace")
    test_made_up()
    if args.target:
        test_target(args.target)
    print("unit-names: tests passed")


if __name__ == "__main__":
    main()
