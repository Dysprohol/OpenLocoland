r"""OpenLocoland's thanks: the game's thanks pages and the README's "Thanks", from lang/thanks.txt.

    python tools\thanks.py --readme          the README's section (Markdown)
    python tools\thanks.py --show [<code>]   the pages as the game shows them (English, or a pack's)

The pages come after the game's own Credits (game/maps/menu.lgc.patch, CreditsPage): maps\thanks.lst
lists them (maps\thanks1.txt, ...) as maps\menu5.lst lists Credits' pages. build.py writes them with
pages_files() into the game's root (English) and into the pack of every language lang/thanks.txt
has words for (lang\<code>\maps\, which the pack's player reads first: src/LocoFix/language.cpp).
A page is the game's own menu page: lines of at most WIDTH characters, at most LINES of them, CRLF,
in the pack's code page, ESC 07 ... ESC 02 around the words shown white. The first page holds the
author's opening words, then come the credits and the thanks; words longer than a page go on to the
next one (tools/check_lang.py checks every page's lines and widths).
"""
import argparse
import configparser
import os
import re
import sys

REPO = getattr(sys, "_MEIPASS", None) or os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SOURCE = os.path.join(REPO, "lang", "thanks.txt")
LANG = os.path.join(REPO, "lang")
WIDTH = 44       # the characters of a menu page's line (8 x 13 font, the page's green field)
LINES = 14       # the lines above the page's button bar
LIST = os.path.join("maps", "thanks.lst")
PAGE = os.path.join("maps", "thanks{}.txt")
WHITE, GREEN = "\x1b\x07", "\x1b\x02"


def read(path=SOURCE):
    """(entries, languages): entries [(kind, nick, words)] of [thanks]; languages {code: {key: words}}."""
    entries, languages, section = [], {}, None
    with open(path, encoding="utf-8") as f:
        for number, line in enumerate(f, 1):
            line = line.strip()
            if not line or line.startswith(";"):
                continue
            m = re.fullmatch(r"\[(\w+)\]", line)
            if m:
                section = m.group(1)
                if section != "thanks":
                    languages.setdefault(section, {})
                continue
            if section == "thanks":
                parts = [p.strip() for p in line.split("|")]
                if len(parts) != 3 or parts[0] not in ("author", "credit", "thanks") or not parts[1]:
                    raise ValueError(f"{path}:{number}: not 'kind | nick | words': {line}")
                entries.append(tuple(parts))
            elif section and "=" in line:
                key, words = (p.strip() for p in line.split("=", 1))
                languages[section][key] = words
            else:
                raise ValueError(f"{path}:{number}: outside a section: {line}")
    if "en" not in languages or not {"title", "opening", "thanks_to"} <= languages["en"].keys():
        raise ValueError(f"{path}: [en] needs title, opening and thanks_to")
    return entries, languages


def _words(text, nicks, white=False):
    """[(word, white, tail)] of `text`: braces mark white words; a nick keeps its letters, the rest in
    capitals; tail: the punctuation glued to a white word's end from after its brace."""
    out = []
    for i, part in enumerate(re.split(r"[{}]", text)):
        for k, word in enumerate(part.split()):
            core = word.strip(",.:;!?")
            word = word if core in nicks else word.upper()
            if out and k == 0 and not part[:1].isspace() and not core:
                out[-1] = (out[-1][0] + word, out[-1][1], word)   # punctuation right after a brace
            else:
                out.append((word, white or i % 2 == 1, ""))
    return out


def _wrap(words):
    """The lines of [(word, white, tail)], each at most WIDTH characters, ESC codes around the white
    words (a word's tail - punctuation after a brace - is not white)."""
    lines, line, length = [], [], 0
    for word, white, tail in words:
        if line and length + 1 + len(word) > WIDTH:
            lines.append(line)
            line, length = [], 0
        length += len(word) + (1 if line else 0)
        line.append((word, white, tail))
    if line:
        lines.append(line)
    out = []
    for line in lines:
        text, lit = "", False
        for k, (word, white, tail) in enumerate(line):
            if white and not lit:
                text += (" " if k else "") + WHITE
                lit = True
            elif not white and lit:
                text += GREEN + " "
                lit = False
            elif k:
                text += " "
            if tail and lit:
                text += word[:-len(tail)] + GREEN + tail
                lit = False
            else:
                text += word
        out.append(text + (GREEN if lit else ""))
    return out


def pages(code="en", path=SOURCE):
    """The thanks pages in language `code` (English where it has no words): [[line, ...], ...]."""
    entries, languages = read(path)
    words = dict(languages["en"])
    words.update(languages.get(code, {}))
    nicks = {nick for _, nick, _ in entries if nick != "*"}
    result = []

    def lay(heading, blocks):
        """Pages of `heading` over `blocks`, as many to a page as fit; a block longer than a page
        goes on, from a line's end, on the next page under the same heading."""
        head = _wrap(_words(words[heading], nicks)) + [""]
        page = None
        for block in blocks:
            if page is not None and len(page) + 1 + len(block) <= LINES:
                page += [""] + block
                continue
            while True:
                page = head + block[:LINES - len(head)]
                result.append(page)
                block = block[LINES - len(head):]
                if not block:
                    break

    def said(kind, nick, english):
        return words.get(f"{kind} {nick}", english)

    lay("title", [_wrap(_words(words["opening"], nicks))])
    lay("title", [_wrap(_words(said(k, n, w), nicks)) + _wrap([(n, True, "")])
                  for k, n, w in entries if k == "credit"])
    lay("thanks_to", [_wrap(_words(said(k, n, w), nicks) if n == "*" else [(n, True, "")] + _words(said(k, n, w), nicks))
                      for k, n, w in entries if k == "thanks"])
    return result


def codepage(code):
    """The code page of language pack `code` (its language.ini), cp1252 for English."""
    ini = configparser.ConfigParser(interpolation=None, strict=False)
    ini.read(os.path.join(LANG, code, "language.ini"), encoding="utf-8")
    return "cp" + ini.get("language", "codepage", fallback="1252")


def pages_files(packs=(), path=SOURCE):
    """{file relative to the game folder: bytes}: the English pages in the root and, for each code of
    `packs` lang/thanks.txt has words for, the pack's own in lang\\<code>\\."""
    _, languages = read(path)
    files = {}
    for code in ["en"] + [c for c in packs if c != "en" and c in languages]:
        folder = "" if code == "en" else os.path.join("lang", code)
        encoding = "ascii" if code == "en" else codepage(code)
        names = []
        for n, page in enumerate(pages(code, path), 1):
            name = PAGE.format(n)
            names.append(name)
            try:
                files[os.path.join(folder, name)] = "".join(line + "\r\n" for line in page).encode(encoding)
            except UnicodeEncodeError as e:
                raise ValueError(f"{code}: a letter outside the pack's code page {encoding}: {e}")
        files[os.path.join(folder, LIST)] = "\r\n".join(names).encode("ascii")
    return files


def readme(path=SOURCE):
    """The README's "Thanks" section: the author's opening words, then the same people with the same
    words, one line per person (a second entry of a nick joined with "also")."""
    entries, languages = read(path)
    said = {}
    for kind, nick, words in entries:
        if kind == "author":
            continue
        words = words.replace("{", "").replace("}", "")
        said[nick] = f"{said[nick]}; also {words}" if nick in said and nick != "*" else words
    out = ["## Thanks", "", languages["en"]["opening"].replace("{", "").replace("}", ""), ""]
    for nick, words in said.items():
        out.append(f"- {words[:1].upper()}{words[1:]}" if nick == "*" else f"- **{nick}** - {words}")
    return "\n".join(out) + "\n"


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--readme", action="store_true", help="print the README's section")
    p.add_argument("--show", nargs="?", const="en", metavar="CODE", help="print the pages")
    a = p.parse_args()
    if a.readme:
        sys.stdout.write(readme())
    if a.show:
        for n, page in enumerate(pages(a.show), 1):
            print(f"--- page {n} ({len(page)} lines)")
            for line in page:
                print(line.replace(WHITE, "[").replace(GREEN, "]"))
    if not (a.readme or a.show):
        p.print_help()


if __name__ == "__main__":
    main()
