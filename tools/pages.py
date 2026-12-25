r"""The numbered page files of maps\ put together, one file a family (changes.md 667; src/LocoFix/pages.h is the same
rule in the game): the menu's pages maps\menu<n>.txt in maps\menu.txt, the menu's page lists maps\menu<n>.lst in
maps\menu.lst, the credits' thanks pages maps\thanks.lst and maps\thanks<n>.txt in maps\thanks.txt, and the editor's
help pages maps\editor_help\edithelp.lst and edithelp<n>.txt in maps\editor_help.txt - in the game folder and in
each language pack's lang\<code>\maps\ alike. The game and LocoFix still ask for each page by its own name; LocoFix
hands them the page from the file (maps_place.cpp).

The form: any lines first (a note for a person who opens the file), then for each page a line with its name in
square brackets - [menu41.txt] - and the page's bytes after it as they are (any code page, CRLF or LF, a last line
with or without its line end), then one line end (CRLF) before the next name's line. So a page is split back byte
for byte: what lies between the end of its name's line and the line end before the next name's line (or the file's
end). A page that has a line looking like a name's line of its family cannot be put in (build.py stops).
"""
import os
import re

# (the merged file relative to the place, a page's name in it, how the page's path looks relative to the place)
FAMILIES = [
    ("menu.txt", re.compile(r"^(menu\d+\.txt)$", re.I)),
    ("menu.lst", re.compile(r"^(menu\d+\.lst)$", re.I)),
    ("thanks.txt", re.compile(r"^(thanks\.lst|thanks\d+\.txt)$", re.I)),
    # up to v0.2.15-beta.4 the help pages lay in maps\ itself (and in the packs' lang\<code>\maps\): the same family
    ("editor_help.txt", re.compile(r"^(?:editor_help[\\/])?(edithelp\.lst|edithelp\d+\.txt)$", re.I)),
]
NOTES = {
    "menu.txt": b"The texts of the menu's pages. Each page starts under its name in square brackets, [menu41.txt]\r\n"
                b"and so on: the game reads it as the file of that name. Keep the lines in brackets as they are.\r\n",
    "menu.lst": b"The lists of the menu's pages: which page files the menu shows, in order. Each list starts under\r\n"
                b"its name in square brackets, [menu5.lst] and so on. Keep the lines in brackets as they are.\r\n",
    "thanks.txt": b"The thanks pages shown after the menu's credits. Each page starts under its name in square\r\n"
                  b"brackets, [thanks1.txt] and so on. Keep the lines in brackets as they are.\r\n",
    "editor_help.txt": b"The map editor's help pages (F1 in the editor). Each page starts under its name in square\r\n"
                       b"brackets, [edithelp1.txt] and so on. Keep the lines in brackets as they are.\r\n",
}
MARK = re.compile(rb"^\[([A-Za-z0-9_]+\.(?i:txt|lst))\]\r?$")


def family_of(rel):
    r"""For a path relative to the game folder: (the merged file's path, the page's name) when it is a page of a
    family - maps\<page> or lang\<code>\maps\<page> -, else None."""
    parts = rel.replace("/", "\\").split("\\")
    if len(parts) >= 2 and parts[0].lower() == "maps":
        place, rest = "maps", "\\".join(parts[1:])
    elif len(parts) >= 4 and parts[0].lower() == "lang" and parts[2].lower() == "maps":
        place, rest = os.path.join("lang", parts[1], "maps"), "\\".join(parts[3:])
    else:
        return None
    for merged, pattern in FAMILIES:
        m = pattern.match(rest)
        if m:
            return os.path.join(place, merged), m.group(1)
    return None


def page_key(name):
    """The order of pages in a file: the list first, then by number as a person counts."""
    m = re.match(r"^[a-z_]+?(\d*)\.(txt|lst)$", name.lower())
    number = m.group(1) if m else ""
    return (0 if name.lower().endswith(".lst") else 1, int(number) if number else -1, name.lower())


def merge(pages, merged_name):
    """The merged file (bytes) of `pages` {name: bytes}. Raises ValueError for a page with a line that looks like a
    name's line."""
    out = [NOTES.get(merged_name, b"")]
    for name in sorted(pages, key=page_key):
        data = pages[name]
        for line in data.split(b"\n"):
            if MARK.match(line):
                raise ValueError(f"{name}: its line {line!r} looks like a page's name in brackets")
        out.append(b"[" + name.encode("ascii") + b"]\r\n" + data + b"\r\n")
    return b"".join(out)


def split(data):
    """{name: bytes} of a merged file, each page as it was put in (the note before the first name left out). A name
    twice: the first one counts."""
    pages = {}
    marks = []   # (name, where its line starts, where its page starts)
    at = 0
    while at <= len(data):
        end = data.find(b"\n", at)
        line_end = len(data) if end < 0 else end + 1
        line = data[at:end if end >= 0 else len(data)]
        m = MARK.match(line)
        if m:
            marks.append((m.group(1).decode("ascii"), at, line_end))
        if end < 0:
            break
        at = line_end
    for i, (name, _, start) in enumerate(marks):
        stop = marks[i + 1][1] if i + 1 < len(marks) else len(data)
        page = data[start:stop]
        if page.endswith(b"\r\n"):
            page = page[:-2]
        elif page.endswith(b"\n"):
            page = page[:-1]
        if name.lower() not in {n.lower() for n in pages}:
            pages[name] = page
    return pages


def find(pages, name):
    """The page `name` of split's result, any case; None when it is not there."""
    for n, data in pages.items():
        if n.lower() == name.lower():
            return data
    return None
