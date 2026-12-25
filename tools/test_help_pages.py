r"""Test of where the editor's help pages lie (changes.md 501, stage 1): their own folder, and the list naming them.

    python tools\test_help_pages.py

Since 501 the help pages are in maps\editor_help\, not loose in maps\. A page added at the old place (game/maps/ with a
line "maps\edithelp<n>.txt" in the list) is no error to git - a merge of a branch made before 501 brings it in beside
the moved ones without a conflict - and the editor would not show it. So, checked:
- no help page (edithelp*) in game/ outside game/maps/editor_help/ (game/maps/ root above all);
- every line of game/maps/editor_help/edithelp.lst names maps\editor_help\edithelp<n>.txt, and that file is there;
- every page in game/maps/editor_help/ is named by the list (one the list does not name is never shown);
- a language pack's pages are in lang/<code>/game/editor/ (which goes to maps\editor_help\ of the pack), none elsewhere
  in lang/<code>/game/, and each of them is named by the list.
Each failure says where the page belongs. Exits with 1 when a check fails.
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
GAME = os.path.join(REPO, "game")
FOLDER = os.path.join(GAME, "maps", "editor_help")
LIST = os.path.join(FOLDER, "edithelp.lst")
PAGE = re.compile(r"^edithelp.*\.(txt|lst)$", re.I)
LINE = re.compile(r"^maps\\editor_help\\(edithelp\d+\.txt)$", re.I)
RULE = ("a new page: game/maps/editor_help/edithelp<n>.txt; its line in game/maps/editor_help/edithelp.lst "
        "starts with maps\\editor_help\\edithelp<n>.txt; a pack's own page: lang/<code>/game/editor/edithelp<n>.txt")


def rel(path):
    return os.path.relpath(path, REPO).replace("\\", "/")


def main():
    problems = []
    for directory, _, files in os.walk(GAME):
        if os.path.normcase(directory) == os.path.normcase(FOLDER):
            continue
        for f in files:
            if PAGE.match(f):
                problems.append(f"{rel(os.path.join(directory, f))}: a help page outside game/maps/editor_help/ - "
                                f"move it there (git mv) and name it in edithelp.lst as maps\\editor_help\\{f}")
    named = []
    if not os.path.isfile(LIST):
        problems.append(f"{rel(LIST)}: missing - the editor's list of help pages belongs there")
    else:
        with open(LIST, encoding="latin-1") as fh:
            for n, line in enumerate(fh.read().splitlines(), 1):
                first = line.split("\t")[0].strip()
                if not first:
                    continue
                m = LINE.match(first)
                if not m:
                    problems.append(f"{rel(LIST)}:{n}: '{first}' - a page's line names maps\\editor_help\\edithelp<n>.txt "
                                    f"(the folder since changes.md 501)")
                    continue
                named.append(m.group(1).lower())
                if not os.path.isfile(os.path.join(FOLDER, m.group(1))):
                    problems.append(f"{rel(LIST)}:{n}: names {m.group(1)}, which is not in game/maps/editor_help/")
    names = set(named)
    for d in sorted({x for x in named if named.count(x) > 1}):
        problems.append(f"{rel(LIST)}: names {d} more than once")
    if os.path.isdir(FOLDER):
        for f in sorted(os.listdir(FOLDER)):
            if f.lower() != "edithelp.lst" and f.lower() not in names:
                problems.append(f"game/maps/editor_help/{f}: not named by edithelp.lst - add its line "
                                f"(maps\\editor_help\\{f}, the category's key, its English name; tab-separated)")
    langs = os.path.join(REPO, "lang")
    for code in sorted(os.listdir(langs)):
        game = os.path.join(langs, code, "game")
        editor = os.path.join(game, "editor")
        for directory, _, files in os.walk(game):
            for f in files:
                if not PAGE.match(f):
                    continue
                where = rel(os.path.join(directory, f))
                if os.path.normcase(directory) != os.path.normcase(editor):
                    problems.append(f"{where}: a pack's help page belongs in lang/{code}/game/editor/ "
                                    f"(the pack's maps\\editor_help\\)")
                elif f.lower() not in names:
                    problems.append(f"{where}: no line of game/maps/editor_help/edithelp.lst names {f} - "
                                    f"the English page and the list's line come first")
    for p in problems:
        print("FAIL " + p)
    if problems:
        print(f"{len(problems)} problem(s). The rule - {RULE}")
        return 1
    print(f"help pages: {len(names)} named by the list, all in game/maps/editor_help/; packs' pages in lang/<code>/game/editor/")
    return 0


if __name__ == "__main__":
    sys.exit(main())
