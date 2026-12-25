r"""Checks our texts of each language pack against its code page and its fonts.

    python tools\check_lang.py [<code> ...] [--captured <folder>] [--fonts <code>]

A pack's texts are bytes in its code page (`codepage=` in lang/<code>/language.ini: 1250
Polish and Hungarian, 1251 Russian, 1252 English and German), and the game draws each byte
with the frame of that number in a font picture: fonts\*.bmp, a 16 x 16 grid of cells, byte
0x00 in the top-left cell, the cells of the bytes without a letter empty. The fonts differ by
pack - the English ones hold Cyrillic in 0xC0-0xFF, the Polish ones Polish letters in place of
some of it - so a letter may be in the code page and still have no picture in the pack's fonts.
A pack with its own letters (lang/<code>/fonts/*.png, Czech) is checked against the fonts as they
are assembled: its base's with its cells pasted in (font_cells.py) - and, when its own language is
captured (the Czech edition), against that capture's fonts with only their empty cells filled.

For every pack this checks what we ship in lang/<code>/ (game/strings.override.ini, the texts of
game/briefings, game/menus and game/editor)
and, for English, the root texts every pack falls back to (game/maps/*.txt, the texts of
game/maps.new/<map>/ and game/maps.new/custom_story/<campaign>/<map>/), and the thanks pages build.py writes from lang/thanks.txt (tools/thanks.py):
that each text is valid in the code page and that each character has a picture in the fonts that
draw such texts -

    strings.override.ini   font8x13 (VID 2), font8x13light (7), font-Mousetips (6); the
                           headers also font-MainMenuTitles (3): the menu's and the
                           missions' (MenuHeader*, MapHeader*), the pages after a mission
                           (MenuEndWin, MenuEndLoose, MenuEndSecond, MenuEndThird) and the
                           editor's panels' (the titles, the palette's Group*); ListShown
                           also in capitals, with figures for its %d, in font-Objectives
                           (14): a factory's longer list in play says its page so
    maps\*.txt             font8x13 (2) and font8x13light (7), objectives.txt font8x13
                           and the messages' font-Objectives (14)

- and that our own menu pages (the thanks pages) fit the menu's page: at most 14 lines of at most
44 characters (thanks.LINES, thanks.WIDTH), the texts of the CUSTOM CAMPAIGNS page its columns
(CAMPAIGN_WIDTHS: game/maps/menu.lgc.patch, CreateCampMenu), and the settings page's rows of ours their names
and values (OPTION_ROWS: game/maps/script/optfields.lgc).

A pack without a capture (captured/<code>/ or the installer's, see languages.CAPTURED) is checked against its code
page only, and the command to download its Steam depot is printed; `--fonts <code>` checks
against another pack's fonts instead (a preview: the English fonts hold the game's original
Cyrillic). Exit code 1 when anything is missing.
"""
import argparse
import configparser
import glob
import os
import re
import sys

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(REPO, "tools"))
import font_cells  # noqa: E402
import languages  # noqa: E402
import thanks  # noqa: E402
from safe_path import safe_relpath  # noqa: E402

FONT_FILES = {2: "font8x13.bmp", 3: "font-MainMenuTitles.bmp", 6: "font-Mousetips.bmp",
              7: "font8x13light.bmp", 14: "font-Objectives.bmp"}
STRINGS_FONTS = (2, 6, 7)
MAP_TEXT_FONTS = (2, 7)
OBJECTIVES_FONTS = (2, 14)
TITLE_FONT = 3
# keys a factory's panel in play draws in capitals (type_list.h capitals()) in font-Objectives, which has no small
# letters: the mark of a longer list's page (582); its bigger copies at the interface's scale have the same letters
OBJECTIVES_FONT = 14
OBJECTIVES_CAPITALS = ("ListShown",)
END_TITLES = {"MenuEndWin", "MenuEndLoose", "MenuEndSecond", "MenuEndThird"}   # the pages after a mission
EDITOR_TITLES ={"HelpHeader", "PanelMenuHeader", "PaletteHeader", "VehiclesHeader", "SavedNotice"}   # editor_panel.cpp (and HelpCat..., MissionPage...)
ESC = 0x1b


def codepage(code):
    ini = configparser.ConfigParser(interpolation=None)
    ini.read(os.path.join(REPO, "lang", code, "language.ini"), encoding="utf-8")
    return int(ini.get("language", "codepage", fallback="1252"))


def find_file(folder, name):
    """A file of the game by name, in any case (the captures keep Steam's spelling)."""
    for entry in os.listdir(folder) if os.path.isdir(folder) else []:
        if entry.lower() == name.lower():
            return os.path.join(folder, entry)
    return None


def glyphs(path, data=None):
    """The bytes that have a picture in a font: the cells that differ from the cell of 0x00 (of the
    file at `path`, or of its content `data`)."""
    import io
    from PIL import Image
    image = Image.open(io.BytesIO(data) if data is not None else path).convert("RGB")
    width, height = image.size
    cw, ch = width // 16, height // 16
    pixels = image.load()

    def cell(byte):
        x0, y0 = (byte % 16) * cw, (byte // 16) * ch
        return [pixels[x0 + x, y0 + y] for y in range(ch) for x in range(cw)]

    empty = cell(0)
    out = {byte: cell(byte) for byte in range(256)}
    return {byte: c for byte, c in out.items() if c != empty or byte == 0x20}


def ini_texts(path, data=None, label=None):
    """(where, value bytes, fonts) of every value of an override file (of its content `data` when
    given; `where` starts with `label`, by default the file's path in the repository)."""
    out = []
    section = ""
    label = label or safe_relpath(path, REPO)
    for n, raw in enumerate((open(path, "rb").read() if data is None else data).split(b"\n"), 1):
        line = raw.rstrip(b"\r")
        if not line.strip() or line.startswith(b";"):
            continue
        if line.startswith(b"["):
            section = line.strip(b"[]").decode("ascii", "replace")
            continue
        if b"=" not in line:
            continue
        key, value = line.split(b"=", 1)
        if len(value) >= 2 and value[:1] == b'"' and value[-1:] == b'"':
            value = value[1:-1]
        key = key.decode("ascii", "replace")
        header = (section == "strings" and (key.startswith(("MenuHeader", "MapHeader")) or key in END_TITLES)) or \
            (section == "Editor" and (key in EDITOR_TITLES or key.startswith(("Group", "HelpCat", "MissionPage"))))
        fonts = STRINGS_FONTS + ((TITLE_FONT,) if header else ())
        if section == "Messages":   # a message is drawn in font-Objectives' colours (its <Font=16/17/18> prefix)
            fonts += OBJECTIVES_FONTS[1:]
        # \n and \t of the editor's texts are escapes, not letters
        out.append((f"{label}:{n} [{section}] {key}",
                    value.replace(b"\\n", b" ").replace(b"\\t", b" "), fonts))
        if section == "Editor" and key in OBJECTIVES_CAPITALS:
            out.append((f"{label}:{n} [{section}] {key} (in capitals, font-Objectives)",
                        capitals(value.replace(b"%d", b"0123456789")), (OBJECTIVES_FONT,)))
    return out


def capitals(value):
    """The text in capitals as type_list.h capitals() makes it: a-z, and 0xE0-0xFE but 0xF7 (the small
    letters of code pages 1250 and 1251 alike) 0x20 lower."""
    return bytes(b - 0x20 if (0x61 <= b <= 0x7A) or (0xE0 <= b <= 0xFE and b != 0xF7) else b for b in value)


def map_texts(path, data=None, label=None):
    """(where, line bytes, fonts) of every line of a map's text (of its content `data` when given;
    `where` is `label`, by default the file's path in the repository, and the line's number)."""
    out = []
    data = open(path, "rb").read() if data is None else data
    label = label or safe_relpath(path, REPO)
    used = OBJECTIVES_FONTS if os.path.basename(path).lower() == "objectives.txt" else MAP_TEXT_FONTS
    for n, line in enumerate(data.split(b"\n"), 1):
        out.append((f"{label}:{n}", visible(line.rstrip(b"\r")), used))
    return out


def visible(line):
    """A text line's bytes without its font switches (ESC + a font number, as on a help page)."""
    clean = bytearray()
    i = 0
    while i < len(line):
        if line[i] == ESC:
            i += 2
            continue
        clean.append(line[i])
        i += 1
    return bytes(clean)


def menu_pages(code):
    """(where, bytes) of the menu pages of our own the pack shows: the thanks pages build.py writes
    from lang/thanks.txt."""
    out = []
    for rel, data in thanks.pages_files([code]).items():
        if rel.endswith(".txt") and (rel.startswith("lang") or code == "en"):
            out.append((f"lang/thanks.txt ({code}: {os.path.basename(rel)})", data))
    return out


# The CUSTOM CAMPAIGNS page's texts and the characters their places hold (8 px a character): the page's last
# line (44, from the list's left edge), the progress in the button bar's middle (18, with " 100 / 100" after it), a place not made (after its
# number " 2 ", before the state's column: 25), "BY" before a mission's author (after " 1 " and a title of up to
# 11 letters: 6), a mission won in the state's column (8, before the edit icon), one whose map is not there (12:
# no icon, to the picture's edge).
CAMPAIGN_WIDTHS = {"MenuCampaignsNone": 44, "MenuCampaignNotMadeWhy": 44, "MenuCampaignLockedWhy": 44,
                   "MenuCampaignProgress": 18, "MenuCampaignNotMade": 25, "MenuCampaignBy": 6,
                   "MenuCampaignWon": 8, "MenuCampaignMissing": 12}


# The main menu's notice of a move of the players' maps (menu_version.cpp, docs/dev/maps-folders.md "The notice"): one
# line of font8x13 right-aligned above the version, at most 76 characters (608 px of the 1024 px picture, clear of
# the menu's buttons down its left side) with each %d taken as 4 digits.
NOTICE_WIDTHS = {"MapsMoved": 76, "MapsMovedCampaigns": 76, "MapsMovedOlder": 76, "MapsMovedList": 76}   # lines 2, 3


def campaign_problems(code):
    """The campaigns page's texts of the pack that are longer than their place (CAMPAIGN_WIDTHS), and the main
    menu's notice of a maps move (NOTICE_WIDTHS: [Editor])."""
    path = os.path.join(REPO, "lang", code, "game", "strings.override.ini")
    values = ini_values(path) if os.path.isfile(path) else {}
    problems = []
    for key, width in NOTICE_WIDTHS.items():
        value = values.get(("Editor", key))
        if value is None:
            if code == "en":
                problems.append(f"{safe_relpath(path, REPO)}: [Editor] {key} is missing")
            continue
        if value.count(b"%d") != {"MapsMovedCampaigns": 2, "MapsMovedOlder": 0, "MapsMovedList": 0}.get(key, 1) or b"%" in value.replace(b"%d", b""):
            problems.append(f"{safe_relpath(path, REPO)}: [Editor] {key}: its numbers are not the English text's (%d)")
        if len(visible(value.replace(b"%d", b"9999"))) > width:
            problems.append(f"{safe_relpath(path, REPO)}: [Editor] {key}: {len(visible(value.replace(b'%d', b'9999')))} "
                            f"characters with 4-digit numbers, the main menu's notice holds {width}")
    for key, width in CAMPAIGN_WIDTHS.items():
        value = values.get(("strings", key))
        if value is None:
            if code == "en":
                problems.append(f"{safe_relpath(path, REPO)}: [strings] {key} is missing")
            continue
        if len(visible(value)) > width:
            problems.append(f"{safe_relpath(path, REPO)}: [strings] {key}: {len(visible(value))} characters, "
                            f"its place on the campaigns page holds {width}")
    return problems


# The settings page's rows of ours (game/maps/script/optfields.lgc): a row's name ends before its left arrow (20
# characters, 8 px each), its value stands centred between the two arrows, 146 px apart and 17 wide (15: one more
# touched an arrow - "AS THE INTERFACE", 518).
OPTION_ROWS = ("Minimap", "Interface", "EditorInterface", "Shadows", "Cores", "Flashes")
OPTION_NAME_WIDTH, OPTION_VALUE_WIDTH = 20, 15


def option_problems(code):
    """The settings page's names and values of our rows that are longer than their place."""
    path = os.path.join(REPO, "lang", code, "game", "strings.override.ini")
    values = ini_values(path) if os.path.isfile(path) else {}
    problems = []
    for (section, key), value in values.items():
        m = re.fullmatch(r"MenuOptions(" + "|".join(OPTION_ROWS) + r")(\d?)", key)
        if section != "strings" or not m:
            continue
        width = OPTION_VALUE_WIDTH if m.group(2) else OPTION_NAME_WIDTH
        if len(visible(value)) > width:
            problems.append(f"{safe_relpath(path, REPO)}: [strings] {key}: {len(visible(value))} characters, "
                            f"its place on the settings page holds {width}")
    return problems


# The band of a list of types in an editor window's strip (639, editor_panel.cpp window_band, type_list.h list_band):
# the arrow back, the mark (ListShown in capitals), the arrow on - 63 px each, 4 apart - ending at BAND_RIGHT 186 px
# right of the window's middle; the strip's header (VehiclesHeader, PaletteHeader) from STRIP_X -168, 4 px clear of
# the band, else left out (the title names the group). The editor's font advances 8 px a letter.
BAND_ROOM = 186 + 168
BAND_ARROWS = 2 * 63 + 2 * 4
BAND_HEADERS = ("VehiclesHeader", "PaletteHeader")
BAND_NUMBERS = ((b"13", b"24", b"40"), (b"100", b"112", b"412"))   # a page of a group; of a search's hundreds


def band_width(shown, numbers):
    mark = shown
    for n in numbers:
        mark = mark.replace(b"%d", n, 1)
    return BAND_ARROWS + 8 * len(visible(capitals(mark)))


def band_problems(code):
    """The pages' band in the editor windows' strip: (problems, notes). A problem: the band alone does not fit the
    strip, or the Vehicles palette's header and the band of a group's page (two figures) do not fit side by side.
    A note: where else a header gives way to the band."""
    def values_of(c):
        path = os.path.join(REPO, "lang", c, "game", "strings.override.ini")
        return ini_values(path) if os.path.isfile(path) else {}
    own, en = values_of(code), values_of("en")
    get = lambda key: own.get(("Editor", key), en.get(("Editor", key), b""))
    shown, where = get("ListShown") or b"%d-%d of %d", f"lang/{code}/game/strings.override.ini"
    problems, notes = [], []
    widest = band_width(shown, BAND_NUMBERS[1])
    if widest > BAND_ROOM:
        problems.append(f"{where}: [Editor] ListShown: the pages' band is {widest} px with three figures, "
                        f"the window's strip holds {BAND_ROOM}")
    for key in BAND_HEADERS:
        header = 8 * len(visible(get(key)))
        for numbers, figures in zip(BAND_NUMBERS, ("two", "three")):
            need = header + 4 + band_width(shown, numbers)
            if need <= BAND_ROOM:
                continue
            text = f"{where}: [Editor] {key} and the pages' band with {figures} figures: {need} px, the strip holds {BAND_ROOM}"
            if key == "VehiclesHeader" and figures == "two":
                problems.append(text)
            else:
                notes.append(text + " - the header gives way")
    return problems, notes


def page_problems(code):
    """What of menu_pages(code) does not fit the menu's page: more than thanks.LINES lines (the
    page's button bar is under them) or a line of more than thanks.WIDTH characters (past the
    page's field), font switches not counted."""
    problems = []
    for where, data in menu_pages(code):
        lines = data.rstrip(b"\r\n").split(b"\n") if data.strip() else []
        if len(lines) > thanks.LINES:
            problems.append(f"{where}: {len(lines)} lines, a menu page holds {thanks.LINES}")
        for n, line in enumerate(lines, 1):
            width = len(visible(line.rstrip(b"\r")))
            if width > thanks.WIDTH:
                problems.append(f"{where}:{n}: {width} characters, a menu page's line holds {thanks.WIDTH}")
    return problems


def letters_texts(code, captured):
    """The values of the capture's strings.ini (the pack's own language) that the pack's word map
    (languages.letters_map, lang/<code>/letters.tsv) writes with their letters - as the pack has them, so
    their letters are checked against the fonts too. None without the map or the capture."""
    original = os.path.join(captured, code, "strings.ini")
    if not languages.letters_map(code) or not os.path.isfile(original):
        return []
    data = open(original, "rb").read()
    lettered = languages.apply_letters(code, data)
    old, new = ini_texts(original, data, "captured strings.ini"), ini_texts(original, lettered, "captured strings.ini")
    # only the letters the map writes: the capture's own other bytes are the edition's (its "..." 0x85 has no
    # picture in any font - the game shows nothing there, as it always has)
    return [(w + " (letters.tsv)", bytes(b for a, b in zip(before, v) if a != b), f)
            for (_, before, _), (w, v, f) in zip(old, new) if before != v]


def texts(code):
    """The texts the pack ships (languages.pack_files): strings.override.ini and the maps' texts.
    The script patches are left out: their lines hold the game's frame bytes (shiftb.txt) and
    font switches."""
    out = []
    folder = os.path.join(REPO, "lang", code)
    files = []
    for rel, path in languages.pack_files(code):
        if path.lower() == "strings.override.ini":
            out += ini_texts(os.path.join(folder, rel))
        elif path.lower().endswith(".txt"):
            files.append(os.path.join(folder, rel))
    if code == "en":   # the root texts are English and every pack's fallback
        files += glob.glob(os.path.join(REPO, "game", "maps", "*.txt"))
        files += glob.glob(os.path.join(REPO, "game", "maps", "editor_help", "*.txt"))   # the help pages (501)
        files += glob.glob(os.path.join(REPO, "game", "maps.new", "*", "*.txt"))
        files += glob.glob(os.path.join(REPO, "game", "maps.new", "custom_story", "*", "*", "*.txt"))   # a campaign's maps
    for path in files:
        out += map_texts(path)
    # the thanks pages build.py writes from lang/thanks.txt (tools/thanks.py): the pack's own, the root's English
    for rel, data in thanks.pages_files([code]).items():
        if rel.endswith(".txt") and (rel.startswith("lang") or code == "en"):
            out += map_texts(rel, data, f"lang/thanks.txt ({code}: {os.path.basename(rel)})")
    return out


def ini_values(path):
    """{(section, key): value bytes} of a strings.ini."""
    out, section = {}, ""
    for raw in open(path, "rb").read().splitlines():
        line = raw.strip()
        if line.startswith(b"["):
            section = line.strip(b"[]").decode("ascii", "replace")
        elif b"=" in line and not line.startswith(b";"):
            key, value = line.split(b"=", 1)
            out[(section, key.strip().decode("ascii", "replace"))] = value
    return out


def left_to_base(code, captured, bases):
    """The keys of strings.ini a fan translation leaves to its base whose value differs between
    the captured languages: on another base (languages.build_base) they would read otherwise."""
    folder = os.path.join(REPO, "lang", code)
    ours = {}
    for rel, path in languages.pack_files(code):
        if path.lower() == "strings.override.ini":
            ours = ini_values(os.path.join(folder, rel))
    values = [ini_values(path) for path in (find_file(os.path.join(captured, c), "strings.ini") for c in bases) if path]
    keys = set().union(*values) if values else set()
    return sorted(k for k in keys if k not in ours and len({v.get(k) for v in values}) > 1)


def check_readme(code):
    """The note of mods\\textures (languages.textures_readme, [textures_readme] of language.ini - read
    in Notepad, not drawn by the game's fonts): every letter in the pack's code page. A key of the
    English it lacks is only said: the note is then the English one."""
    cp = codepage(code)
    english, texts = languages.readme_texts("en"), languages.readme_texts(code)
    problems = []
    for key, value in texts.items():
        try:
            value.encode(f"cp{cp}")
        except UnicodeEncodeError as e:
            problems.append(f"language.ini [{languages.README_SECTION}] {key}: {value[e.start]!r} is not in code page {cp}")
    missing = [key for key in english if not texts.get(key)]
    if missing:
        print(f"  language.ini [{languages.README_SECTION}] lacks {', '.join(missing)}: mods\\textures gets the English note")
    for p in problems:
        print("  " + p)
    return not problems


def check(code, captured, font_code=None):
    """A pack's texts against its fonts; a fan translation, which may be built on any captured
    language (languages.build_base), against the fonts of each and for keys left to its base; the
    note of mods\\textures against its code page (check_readme)."""
    if font_code or not languages.fan_pack(code) or languages.needs_base(code):
        ok = check_fonts(code, captured, font_code)
        return check_readme(code) and ok
    bases = [c for c in languages.FALLBACK_BASES if os.path.isdir(os.path.join(captured, c))]
    ok = all([check_fonts(code, captured, fonts, False) for fonts in font_codes(code, captured)])
    keys = left_to_base(code, captured, bases)
    if keys:
        print(f"  {len(keys)} key(s) of strings.ini left to the base differ between the captured languages "
              f"(set them in strings.override.ini), e.g. [{keys[0][0]}] {keys[0][1]}")
    return check_readme(code) and ok and not keys


def font_codes(code, captured, font_code=None):
    """The font sets check() checks pack `code` with, as check_fonts' `font_code` (None: the
    pack's base): one, or for a fan translation its own edition's capture and every captured
    language it may be built on (languages.build_base)."""
    if font_code or not languages.fan_pack(code) or languages.needs_base(code):
        return [font_code]
    own = [code] if os.path.isdir(os.path.join(captured, code)) else []   # its own edition's capture
    bases = [c for c in languages.FALLBACK_BASES if os.path.isdir(os.path.join(captured, c))]
    return [base if base != languages.pack_base(code) else None for base in own + bases or [languages.pack_base(code)]]


def load_fonts(code, captured, font_code=None):
    """The fonts that draw pack `code`'s texts - its base's (or `font_code`'s) with the pack's own
    letters pasted in - as {VID: glyphs()}, the English fonts' original Cyrillic 0xC0-0xFF for a
    pack of another code page as {VID: glyphs()}, whether the pack has letters of its own, and
    whether the fonts are its own capture's."""
    cp = codepage(code)
    fonts_folder = os.path.join(captured, font_code or languages.pack_base(code), "fonts")   # a translation: its base's
    own = (font_code or languages.pack_base(code)) == code   # the pack's own capture: its letters stay
    sheets = font_cells.sheets(os.path.join(REPO, "lang", code))   # the pack's own letters, pasted in
    fonts, cyrillic = {}, {}
    for vid, name in FONT_FILES.items():
        path = find_file(fonts_folder, name)
        if path:
            sheet = font_cells.sheet_for(name, sheets)
            fonts[vid] = glyphs(path, font_cells.apply(open(path, "rb").read(), sheet, cp, only_empty=own) if sheet else None)
        # the English fonts keep the game's original Cyrillic in 0xC0-0xFF: in a pack of another
        # code page a letter drawn with the very same picture comes out as the Cyrillic one
        path = find_file(os.path.join(captured, "en", "fonts"), name)
        if path and cp != 1251:
            cyrillic[vid] = {b: c for b, c in glyphs(path).items() if b >= 0xC0}
    return fonts, cyrillic, bool(sheets), own


def glyph_problems(items, cp, fonts, cyrillic):
    """What is wrong with texts `items` ((where, bytes, fonts) of ini_texts / map_texts) in code
    page `cp` and `fonts` (load_fonts): [text] of the bytes outside the code page and the control
    bytes, and {(font, byte, char, what): [where]} of the characters without a picture or drawn
    as the Cyrillic letter."""
    problems = []
    missing = {}   # (font, byte, char, what) -> places
    for where, data, used in items:
        try:
            text = data.decode(f"cp{cp}")
        except UnicodeDecodeError as e:
            problems.append(f"{where}: byte 0x{data[e.start]:02X} is not in code page {cp}")
            continue
        for byte, char in zip(data, text):
            if byte == 0x09:   # a tab, as the English l19\win.txt has: blank
                continue
            if byte < 0x20:
                problems.append(f"{where}: control byte 0x{byte:02X}")
                continue
            for vid in used:
                if vid not in fonts:
                    continue
                if byte not in fonts[vid]:
                    missing.setdefault((vid, byte, char, "has no picture"), []).append(where)
                elif vid in cyrillic and cyrillic[vid].get(byte) == fonts[vid][byte]:
                    letter = bytes([byte]).decode("cp1251")
                    missing.setdefault((vid, byte, char, f"is drawn as the Cyrillic {letter!r}"), []).append(where)
    return problems, missing


def check_fonts(code, captured, font_code=None, depot_note=True):
    cp = codepage(code)
    items = texts(code) + letters_texts(code, captured)
    fonts, cyrillic, sheets, own = load_fonts(code, captured, font_code)
    problems, missing = glyph_problems(items, cp, fonts, cyrillic)
    for (vid, byte, char, what), places in sorted(missing.items()):
        problems.append(f"{char!r} (0x{byte:02X}) {what} in {FONT_FILES[vid]} (VID {vid}): "
                        f"{len(places)} line(s), e.g. {places[0]}")
    problems += page_problems(code)
    problems += campaign_problems(code)
    problems += option_problems(code)
    band, band_notes = band_problems(code)
    problems += band
    if len(fonts) != len(FONT_FILES):
        status = "code page only - not captured"
    else:
        status = f"checked with the fonts of {font_code}" if font_code else "fonts checked"
        if sheets:
            status += " with its own letters" + (" in the empty cells only (its own capture)" if own else "")
    print(f"{code}: code page {cp}, {len(items)} texts, {status}")
    if depot_note and (len(fonts) != len(FONT_FILES) or font_code):
        depot = {v: k for k, v in languages.DEPOT_LANGUAGES.items()}.get(languages.pack_base(code))
        if depot:
            print(f"  the fonts come with the depot: download_depot {languages.STEAM_APP_ID} {depot}, then build.py")
    for p in problems:
        print("  " + p)
    for n in band_notes:
        print("  note: " + n)
    return not problems


def main():
    sys.stdout.reconfigure(errors="backslashreplace")   # the letters of every code page in any console
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument("codes", nargs="*", help="the packs (default: every lang/<code> with a language.ini)")
    parser.add_argument("--captured", default=languages.CAPTURED, help="the captured language files")
    parser.add_argument("--fonts", help="check against the fonts of this pack instead of each pack's own")
    args = parser.parse_args()
    print(f"captures: {args.captured}")
    codes = args.codes or languages.packs()
    ok = all([check(code, args.captured, args.fonts) for code in codes])
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
