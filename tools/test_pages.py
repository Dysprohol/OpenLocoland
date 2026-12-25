r"""Test the numbered pages put together in one file a family (tools/pages.py, src/LocoFix/pages.h, changes.md 667).

    python tools\test_pages.py [--games <built game> <the same version built with the pages as files>]

Without arguments: pages of every shape (CRLF, LF, no last line end, empty, a code page's letters, a bracket line
that is not a name) go into a file and come back byte for byte, a page with a name's line is refused, and the pages
of the repository's sources (game/maps/editor_help, the packs' lang/<code>/maps, lang/thanks.txt) survive the trip.
With --games: every page file of the second game (maps\, maps\editor_help\, each lang\<code>\maps\) is split back
out of the first game's merged file with the same bytes, and the first game has no page file left.
"""
import argparse
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pages  # noqa: E402

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
failed = []


def check(ok, what):
    if not ok:
        failed.append(what)


def round_trip(found, merged_name, where):
    data = pages.merge(found, merged_name)
    back = pages.split(data)
    check(set(back) == set(found), f"{where}: the names back {sorted(back)} != {sorted(found)}")
    for name, page in found.items():
        check(pages.find(back, name) == page, f"{where}: {name} not the same bytes")
        check(pages.find(back, name.upper()) == page, f"{where}: {name} not found in another case")


def units():
    samples = {
        "menu1.txt": b"line one\r\nline two\r\n",
        "menu2.txt": b"no last line end",
        "menu3.txt": b"",
        "menu41.txt": b"lf only\nsecond\n",
        "menu42.txt": b"\r\n\r\n",
        "menu43.txt": "Zażółć gęślą jaźń\r\n".encode("cp1250"),
        "menu44.txt": b"[not a name]\r\n[menu5]\r\n[a b.txt]\r\n",
        "menu100.txt": b"\r\n",
    }
    round_trip(samples, "menu.txt", "samples")
    data = pages.merge(samples, "menu.txt")
    check(data.startswith(pages.NOTES["menu.txt"]), "the note is not first")
    names = [line[1:-2].decode() for line in data.split(b"\n") if pages.MARK.match(line)]
    check(names == ["menu1.txt", "menu2.txt", "menu3.txt", "menu41.txt", "menu42.txt", "menu43.txt", "menu44.txt",
                    "menu100.txt"], f"the order {names}")
    try:
        pages.merge({"menu1.txt": b"x\r\n[menu2.txt]\r\ny"}, "menu.txt")
        failed.append("a page with a name's line was put in")
    except ValueError:
        pass
    check(pages.find(pages.split(b"[menu1.txt]\r\nfirst\r\n[MENU1.TXT]\r\nsecond"), "menu1.txt") == b"first",
          "a name twice: not the first")
    # the last page of a file, without a final line end and with one (a pack with one page of its own); the bytes
    # written are the ones tools/test_maps_place.cpp gives pages.h
    for page, tail in ((b"my language", b"[menu1.txt]\r\nmy language\r\n"),
                       (b"my language\r\n", b"[menu1.txt]\r\nmy language\r\n\r\n")):
        data = pages.merge({"menu1.txt": page}, "menu.txt")
        check(data == pages.NOTES["menu.txt"] + tail, f"the last page {page!r}: written as {data[-40:]!r}")
        check(pages.find(pages.split(data), "menu1.txt") == page, f"the last page {page!r}: not the same bytes")
    for rel, want in [("maps\\menu41.txt", ("maps\\menu.txt", "menu41.txt")),
                      ("maps/menu5.lst", ("maps\\menu.lst", "menu5.lst")),
                      ("maps\\thanks.lst", ("maps\\thanks.txt", "thanks.lst")),
                      ("maps\\thanks3.txt", ("maps\\thanks.txt", "thanks3.txt")),
                      ("maps\\editor_help\\edithelp.lst", ("maps\\editor_help.txt", "edithelp.lst")),
                      ("maps\\editor_help\\EditHelp12.txt", ("maps\\editor_help.txt", "EditHelp12.txt")),
                      ("lang\\pl\\maps\\menu6.txt", ("lang\\pl\\maps\\menu.txt", "menu6.txt")),
                      ("maps\\edithelp5.txt", ("maps\\editor_help.txt", "edithelp5.txt")),
                      ("lang\\de\\maps\\edithelp.lst", ("lang\\de\\maps\\editor_help.txt", "edithelp.lst")),
                      ("maps\\menu.txt", None), ("maps\\shiftb.txt", None), ("maps\\menu.lgc", None),
                      ("maps\\l01\\menu1.txt", None), ("maps\\editor_help\\other.txt", None),
                      ("maps\\custom.lst", None), ("lang\\pl\\menu1.txt", None)]:
        got = pages.family_of(rel)
        got = (got[0].replace("/", "\\"), got[1]) if got else None
        check(got == want, f"family_of({rel}) = {got}, not {want}")


def sources():
    help_dir = os.path.join(REPO, "game", "maps", "editor_help")
    found = {f: open(os.path.join(help_dir, f), "rb").read() for f in os.listdir(help_dir)
             if pages.family_of("maps\\editor_help\\" + f)}
    check(len(found) > 60, f"game/maps/editor_help: {len(found)} pages")
    round_trip(found, "editor_help.txt", "game/maps/editor_help")
    lang = os.path.join(REPO, "lang")
    for code in sorted(os.listdir(lang)):
        for sub in ("maps", os.path.join("maps", "editor_help")):
            folder = os.path.join(lang, code, sub)
            if not os.path.isdir(folder):
                continue
            by = {}
            for f in os.listdir(folder):
                fam = pages.family_of(os.path.join("lang", code, sub, f))
                if fam and os.path.isfile(os.path.join(folder, f)):
                    by.setdefault(fam[0], {})[fam[1]] = open(os.path.join(folder, f), "rb").read()
            for merged, found in by.items():
                round_trip(found, os.path.basename(merged), f"lang/{code}/{sub}")


def games(merged_game, loose_game):
    places = ["maps"]
    lang = os.path.join(loose_game, "lang")
    places += [os.path.join("lang", c, "maps") for c in sorted(os.listdir(lang))] if os.path.isdir(lang) else []
    total = 0
    for place in places:
        for sub in ("", "editor_help"):
            folder = os.path.join(loose_game, place, sub)
            for f in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
                rel = os.path.join(place, sub, f) if sub else os.path.join(place, f)
                fam = pages.family_of(rel)
                if not fam:
                    continue
                merged = os.path.join(merged_game, fam[0])
                if not os.path.isfile(merged):
                    failed.append(f"{rel}: no {fam[0]} in {merged_game}")
                    continue
                page = pages.find(pages.split(open(merged, "rb").read()), fam[1])
                check(page == open(os.path.join(loose_game, rel), "rb").read(), f"{rel}: not the same bytes")
                check(not os.path.exists(os.path.join(merged_game, rel)), f"{rel}: still a file in {merged_game}")
                total += 1
    print(f"{total} page files of {loose_game} split back out of {merged_game}'s merged files")
    check(total > 0, "no page files compared")


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--games", nargs=2, metavar=("MERGED", "LOOSE"))
    a = p.parse_args()
    units()
    sources()
    if a.games:
        games(*a.games)
    for f in failed:
        print("FAIL", f)
    print("test_pages:", "FAILED" if failed else "ok")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
