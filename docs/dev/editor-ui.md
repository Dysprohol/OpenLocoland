# Editor mode: map exchange, texts, Help/Menu, profiler

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

**Map exchange** (`src/LocoFix/editor_exchange.cpp`, `editor.cpp`; MAP_RULES.md 11). File > Export
map (and the Menu panel's EXPORT MAP) packs the current map of the custom maps page into an ordinary
`.zip` - `<folder>/<file>` for the map, its own ground image when it has one, the script, the texts
and the briefing pages; not the high scores, not a stale `.vid`, not the map's own picture `<folder>.png` (and its
`.png.part`) that SAVE A MAP PICTURE writes there (648: nothing reads it, and at 4096 x 3072 it is 18 MB that a PNG
does not pack - the closing box names it with its size, `ExportPictureLeft`) - written by our own deflate
(`zip_write.cpp`, 649: hash chains over the whole 32 KB window, lazy matching, blocks of at most 16384 symbols each
written with its own Huffman codes, the fixed ones or stored, whichever is smallest - an ordinary zip, deflate or stored;
within about 1 % of zlib's level 6 and in about the old packer's time: a 4096 x 3072 painted ground of 50 MB into
about 14.7 MB in 2 s, where the old greedy LZ77 with the fixed codes made 18.9 MB; a map on a campaign terrain into a
few KB, since its ground stays the player's own `maps\lNN\lNN.vid`; the log's "packed into" line gives the bytes
and the milliseconds). The save
dialog starts on the Desktop; unsaved edits are offered to be saved first, and a campaign map or the
template is not exported. File > Import map (IMPORT MAP) reads a `.zip` - ours or one made again by
Windows or any tool: stored and deflate entries, fixed and dynamic Huffman blocks, CRC checked; a
damaged one (a record cut off, data past the end of the file, a size its data cannot hold) is
refused with Import's failure message - the reader, `zip_read.cpp`, checks every record against
the file's end and lets no exception out (a cut-off zip ended the game up to v0.2.10) -
takes the folder that holds its `.map`, only the files directly in it and by their names alone (so
nothing is written outside `maps\<folder>\`), and checks that a map with a ground of its own carries
it. The mods a map brings along travel with it (mods.md "Mods a map brings along"): the export packs
exactly the mods the map uses (mods.md "The mods a map uses"), from `maps\<folder>\mods\` or `mods\`, as
`<folder>/mods/<id>/...`, only the kinds of file the game reads from a mod (its scripts too; `mods_zips::mod_file`, the zips' list), and leaves out a mod of its folder that nothing uses; the import takes only such files under `mods/`, every part of the path checked
(`mod_file_path`, `safe_part`), and writes them into `maps\<folder>\mods\`; Overwrite removes the old
map's files and its `mods\` folder, nothing else. A map whose mods this run has not merged is opened
only after a new start (`ImportDoneMods` asks; `restart_game`). A folder of that name on the custom maps page is overwritten when the player answers Yes
(No: the map comes as `<folder>_2` ...; Cancel: nothing); a game folder (a campaign map, the
template, the scripts) is never overwritten. A renamed map gets its files, the paths of its script
and lists and its ground record renamed, and a title that was the old name follows the new one. The
folder keeps the package's name when the rules of "Map files" allow it (before: small letters, digits
and `_` only, so `Point` became `point`); the page lists it as it does a folder copied in by hand, and
it is offered to be opened in the editor (after the
question about unsaved edits). The question about unsaved edits comes before every way the level
goes - Load, New, Play the map, Back to the menu, Exit, closing the window, opening an imported map -
from the window's menu and the Menu panel alike. Test mode: `E<zip>` and `I<zip>|overwrite|rename|ask`
steps of `test_game.ps1`; `LOCOFIX_TEST_ASK=1` lets a test see the questions. Checked in the game in
Polish and English: world4 (a painted ground) exported, its folder deleted, imported back - on the
WLASNE MAPY page, started from there and played with its picture; rampswamp (mission 6's terrain)
exported (6 KB) and imported over the existing one: the question shown in both languages, No - it
came as rampswamp_2 (RAMPSWAMP 2), its script's paths renamed, played on the player's `l06.vid`; the
packages read by Python's `zipfile` (testzip clean); the question about unsaved edits on BACK TO THE
MENU of the Menu panel, Cancel keeping the editor.

**The texts of the editor** (`src/LocoFix/editor_text.h`, `editor_text.cpp`). Every text the editor
shows - its menus, the file dialogs and message boxes, File > New, File > Map size and File > Mission
settings, the bar's tools, the status line and its messages, the panels below - has a key in the
section `[Editor]` of `strings.ini`: `ui_text("MenuLoad", "&Load...\tAlt+F3")` returns the chosen
language pack's text or, when the pack has none, the English one given in the code;
`ui_format` is the same for a printf format and uses the translation only when it has the English
text's conversions (`%d`, `%s`, `%.1f` ...) in the same order, otherwise the English text and a
line in `LocoFix.log`; `ui_wtext` gives UTF-16 for the W dialogs, converted from the pack's code
page (`language.ini`), and the menus, file dialogs and message boxes are the W functions too
(`ui_modify_menu`, `ui_message_box` ...), so every pack's letters show whatever the system's code
page; `UiText`
keeps a key with its English text for a reason found now and shown later (why a factory cannot go
there, why a rail does not fit). `ui_upper` puts a pack's text in capitals in the pack's code page,
the letters with marks too (an object panel's title, the custom maps page's texts) - `std::toupper` knows
only a-z, and the title read "LáVOVý šTěRK" in Czech; a title the script and the map's files keep in
ASCII (`ascii_upper`, the custom maps' `clean_title`) is made otherwise. In a value `\n` is a new line and `\t` a tab, and a value
starting or ending with a space is quoted. The lookup calls the game's own import of
`GetPrivateProfileStringA`, which `language.cpp` points at `lang\<code>\strings.ini`, with the
game folder's `strings.ini` (the String at 0x4a9d34 that the game uses is not a plain pointer
there - read through it the lookups found nothing), and keeps each text (the language does not
change in a run); a key not found is logged once. The status line's messages are made twice: in
the pack's language for the screen and in English for `LocoFix.log` (`ui_english`), so tests read
the same log lines in any language; the test commands (`WM_COPYDATA`) run in English as well. The
670 keys are in `[Editor]` of `lang/en/game/strings.override.ini` (the English texts),
`lang/pl/game/strings.override.ini` (Polish without diacritics, the Polish game's names: Fabryka, Punkt
naprawczy, Fortyfikacja, Wieza rakietowa) and the German, Hungarian and Russian ones (with the
names of each pack's own `strings.ini`: Fabrik / Gyáregység / Депо, Werkstatt / Szervízdepó /
Ремонтная мастерская; Bergwerk / Bánya / Рудник for VID 165, which the games do not name), grouped by where they are used; `patch_text.py merge` adds a
section the original `strings.ini` does not have at its end. `LOCOFIX_TEXT_TEST=1` logs a few
lookups at the start ("text test" in `LocoFix.log`). Checked in the game with the pl and en packs:
the menus (Plik, Edycja, Opcje), the status line, the file dialog's title, the panels; and in all
five packs (pl, en, de, hu, ru, on a Polish Windows): the custom maps page and POLIGON's briefing
pages, the bar and the status line, Help and the Menu panel, File > Mission settings (POLIGON's
texts of the pack) and the Load dialog - the Russian dialogs in Cyrillic -, and File > New, whose
new map got the template's texts in the pack's language.

**Clickable texts** (`ui_clickable` in `editor_text.h`; a suggestion of the Discord, 2026-11-16). A text the
author can click in the editor's panels and rows is shown in brackets, `[TEXT]`, so it is told at once from the
labels, values and notes beside it, which stay as they were (ARMY: `[OURS] [ENEMY]`, `[-] 120 PX [+]`). One function
makes them, used by every place that draws one: an object's and a push line's panel (`draw_context`), the rows
of the tools above the bar (`option_text`), the time of day's plate at the top right (`daytime_draw`, since
2026-12-16), the factory and Arrivals panels (`PanelRows::put` and `hold_text`
bracket every text with an act, and a list's entry - two rows that are one choice - has its head row in brackets),
the palette's groups and armies and the help's categories. Not bracketed: a row with a lamp before its text (the
Menu panel's commands, its hints line, the help's pages and CONTENTS) - the lamp is the game's own menus' mark of a
choice, and the Menu panel's two columns have no room for two more characters in German -, a text on a button's
picture (BACK TO THE MAP), the icons, and a statement in a panel's row that is no choice (IN PLAY: ..., the value
between `[-]` and `[+]`, BY ITS TRACK). Such a statement had an act that did nothing; it has none now, so it is not
lit under the mouse any more. What is set keeps its underline, under the words only. A choice is a character
wider on each side, so the room was made where it ran out: an object's panel puts the choices that do not fit
after the label (from the value column to 8 px before the panel's end) on a second line in the same 41 px row,
from the label's column, and breaks a statement at its spaces - the Hungarian TRAIN row and the German ARMY, SIZE
and FOG rows were already wider than the panel before the brackets, the English TRAIN row with all three choices
too; with LocoFix's test mode a row that still does not fit says so in `LocoFix.log` ("context panel ...: the row
runs past the panel"). The factory and Arrivals panels keep their 46 characters: a choice cut to its row leaves
room for its brackets, the page arrows `[<] n/m [>]` take four more, and a train longer than the panel shows
scrolls with its `[<] [>]` on the CARS: row, four icons beside them (editor-mission.md "The panel's rows"); the
Arrivals panel's cars now start after the longest of its left column's texts, as the factory's did (`[TEMPLATE...]`
reached the first car).
The rows of several choices still ran past the 46 characters with their brackets (the gate's factory panel walk,
`tools\rig\panel_rows_check.py`: REPEAT, THEN, the AI's NEUTRAL TRAINS, `[AI...]` over the pages' `[<]`, in every
language). The Arrivals panel moves such a choice to the next row (`wrap`); the factory panel has no row to spare
(an entry's POINTS: can be on its last row), so a row that does not fit as usual is laid tight
(`editor_factory.cpp` `choices_row`): from a character after its label's own text, the choices half a character
apart - a click takes a choice 2 px beyond its text, so the two click areas only touch - and a choice that still
does not fit is cut (fit's mark, the whole text in the status line). The plan's actions row is laid tight the same
way when it would reach the pages' arrows, and the arrows lose their `n/m` when it still does. The texts that were
the longest were made shorter so that nothing is cut: NEUTRAL TRAINS: FIRES (English, Czech, Hungarian and Polish
said "fires at them", the German and Russian only "fires"), and the first choice of NEXT: in Polish, Russian and
Hungarian ("after the last is made" now says "after the last" or "after it is made").
The rows above the bar wrap into another row by the same rule as before. The test steps `H`, `G` and `T` read the
Arrivals panel too now, and the panels' rows are recorded from the start of a test (`PanelRows::record`); `T`
matches a choice's words without its brackets.

**The Help and Menu buttons** (`src/LocoFix/editor_panel.cpp`). The bar's two round sockets at its
left end - in play the pause button (VID 498, 25 px, at x = the bar's middle - 274, y = the view's
bottom - 19: `Player_ShowStateBar`) and "up to the menu" (VID 499, 38 px, at the middle - 236, the
bottom - 24) - hold the editor's Help and Menu buttons: VIDs 942 and 943 (`game/objects.override`),
whose images `vid\942help.vid` and `vid\943menu.vid` `build.py` makes from the two buttons
(`patch_data.make_editor_buttons`): the same discs with their sign taken away (filled from the
disc itself, turned) and "?" or three bars drawn in its colours, frame 0 dark and 1 lit like the
models - lit under the mouse and while their panel is open, the status line naming them. A panel
looks like the game's own menu pages and is drawn with their pictures in front of the held level
(the scripts are off there): the in-game menu device (VID 466) in the middle of the view, in it
the picture with the button bar (VID 486 for Help, 484 for Menu) where the menu script puts its
pictures (22 px right of the device's middle, 18 up), the title in the menu titles' font (VID 3),
the text in the menu font (VID 2), the page arrows (VIDs 475/476) and the start button (VID 477)
with "back to the map". **Help** (the ? button or F1) shows the editor's help pages the way the
game shows its own (`maps\menu4.lst` -> `menu41.txt` ...): `maps\editor_help\edithelp.lst` lists
`maps\editor_help\edithelp1.txt` ... `edithelp45.txt` (their own folder since changes.md 501; loose in `maps\` before) - in the order a new user needs them: what the editor
is (the bar, the status line, the two buttons), the bar's tools, selecting and placing (the mouse,
undo), the keys, laying track, trains, the object's panel, all objects and decals, the mission,
saving and playing, the ground (height, paint, water, regions, map size), the ground tools' rows,
then the train arrivals and the orders (13, 14) turning (15) and the citadel, Charybdis, fly nests, mines (and a mine's chance, 2026-12-02, in all six packs), the polar rat, the robots on parade and the pipeline (16), a factory's plan (17), the crusher, Scylla and the decorations' sets (18), the gravel bed (19), the neutrals and the pirates (20), the map files (21: a map is its folder, the
page finds it, Rename or delete, the names), placing - the track as a help, overlaps, flags (22), the rails' lattice and the ramps with the ground under rising rails (23), the placing helps (30: the grid, onto the track, the height, the turn, scattering), the windows' round buttons and their search (31), sheets of water (32), the track's joints (33), the map's own script (34), rising water (35) and the Paint tool's textures, the meadow, one's own and the depth repair on load (36), the Bridges tool and ONTO BRIDGES (37), the Delete tool's filter, the nudge with Shift+arrows and RANDOM HEIGHT (38, 2026-12-01), more about objects - a frozen animation, the depth, copying to another editor, a new map's ground height (39; GitHub issue #21: English and Polish, the other packs show the English page), coupling cars at both ends and placing a car near a train (40, 2026-12-02), the money crate on and off the track and RANDOM HEIGHT and TURN: RANDOM for every object (41, 2026-12-02; both in all six packs), a car to bring and the golden gear car (45, 2026-12-02, all six packs; in TRACK AND TRAINS, which has its titles in one line already, so MISSION, SAVING keeps six), the ground's depth and Ground height's REPAIR (50, GROUND, 2026-12-10; English and Polish, the other packs show the English page), HEIGHT: ABOVE GROUND / FIXED LEVEL (56, 2026-12-20, all six packs; in BASICS next to selecting and placing, as OBJECTS has the twelve titles its column holds) - in the format of those pages (CP1250, CRLF, the first line the page's title, at most
44 characters a line - the ESC pairs not counted, so a line with lit words is longer in the file - and 14
lines, ESC 7 / ESC 2 switch to the lit font VID 7 and back to VID 2; the pages were checked against the editor
and made clearer on 2026-11-30: copy and paste moved to page 3, the ground under rising rails to 23, page 31 became
the windows' page, 36 is new, and the keys are written alike - `PGUP / PGDN`, `R / E, CTRL+WHEEL`, `PAGE n`; on
2026-12-01 every page was written again in plain words, as one person explains to another - the maintainer's wish,
after Danetry's Czech and the game's own hints - and the Czech, German, Hungarian and Russian packs got all 37):
English in `game/maps/` (the fallback of every pack) and the others in `lang/<code>/game/editor/`; the files are
opened through the game's own `CreateFileA` import, so the chosen pack's copies are read. Help opens on
its **contents**, built from the pages' first lines and the categories of `edithelp.lst`: a line of the
list is the page's file, the `[Editor]` key of its category and the category's English name,
tab-separated (`maps\editor_help\edithelp5.txt<TAB>HelpCatTrack<TAB>TRACK AND TRAINS`); the categories come in
the order of their first pages, a page keeps its number (its line), and a line with the file alone is
in the category of the page before - so a new page is one line of the list, with a category of its
own (a new `HelpCat...` key in the six packs) or an existing one. Six now, six pages each but TRACK AND TRAINS and OBJECTS, so every
title but those keeps its two lines: BASICS (1-4, 15, 31), TRACK AND TRAINS (5, 6, 23, 24, 28, 33, 37, 40, 45 - nine since the car to bring's page of 2026-12-02, eight since the coupling page of that day, seven since the
Bridges tool's page of 2026-11-30, its titles one line each), OBJECTS (7, 8, 16, 18, 22, 30, 38, 39, 41, 42 - ten since pages 41 and 42 of 2026-12-02, its titles one line each),
MISSION, SAVING (9, 10, 20, 21, 29, 34), GROUND (11, 12, 19, 32, 35, 36), ARRIVALS, FACTORIES (13, 14, 17, 25, 26,
27) - until 2026-11-30 MISSION, SAVING had seven (35 there), and its titles were cut to one line. The contents has a row for every page of a category and no
second page. Six rows of two lines fill the panel's height above the bottom strip; until 2026-11-25 a category of
more ran over the strip and out of the panel (OBJECTS had 9 pages in v0.2.11, TRACK AND TRAINS 7 with page 33; 20,
26, 29 and 31 were moved on 2026-11-15, and the list kept to six a category). Now a column of more than six rows -
a category's pages or the categories themselves - has them closer in the same height, one line each (a title cut to
it), down to a line and 2 px apart: twelve at the normal font (`contents_layout` in `editor_panel.cpp`); what even
that cannot hold is left out and `LocoFix.log` says "the help's contents lists 12 of 13 ...". Six a category keeps
the two-line titles. The 29 rows of categories and titles (up to 37 characters) do not fit a page's 14 lines, so
the contents are laid out as the palette: the categories down the left (two lines at most, the chosen
one lit and underlined; the mouse over one, Up / Down or a click chooses it), the chosen one's pages on
the right as the Menu panel's rows - the lamp (VID 472, pulsing under the mouse) and the page's title
in two lines at most, lit under the mouse; a click or Enter opens a page. A page has its category for
the title (VID 3, so a category's name is at most 19 characters) and in the strip above it CONTENTS
with its lamp and the page's number (`HelpPageNumber`, "5 / 17"); CONTENTS, Esc or the right button go
back to the contents, at that page's category; the arrows, Left / Right, Page Up / Down and the wheel
turn the pages with the contents before page 1 (LocoFix.log: "panel: help page 5", "panel: help
contents"). `check_lang.py` checks the `HelpCat...` keys against the title font as well.
**The help's search** (`editor_panel.cpp`, "the help's search"; the maintainer's question of 2026-11-30: the
magnifier and the field were there but searched only the palette). Typing while the help is open - on the contents
or a page, as in the palette: letters, digits, a space, Backspace, 24 characters at most, the key's character only
when its key went down in the window (`g_search_key`) - or a click on the magnifier or the field (the field then
waits for a key, lit with its cursor; a second click with nothing typed puts it out) is a search of the pages. The
field and the magnifier are the palette's (`draw_search`, below; the hint TYPE A WORD TO FIND, `HelpSearchHint`). A
page is found when every word typed is in its title or its text - any case, and a letter with or without its
accent (each code page's bytes folded by `FoldStringW` to their base letter, the Polish l with stroke too; the
typed text in the system's code page, as an ANSI window's `WM_CHAR` brings it, the pages in the pack's), in the
pack's own page or, failing that, in the English one (the game folder's `maps\editor_help\edithelp*.txt`, read past the pack's
redirection, kept only where it differs), so an English word finds a page in every pack. The lines are joined for
the search, so two words broken over two lines are found together. The best first: a word in the title counts 200,
the words together as typed in the title 1000 and in the text 60 a time (three at most), each time a word comes in
the text 10 (six at most); a page found only in English counts half. In place of the contents the window shows
SEARCH for the title, CONTENTS with its lamp and the list's page (1 / 3) above it, and a row a page - six a page of
the list, the contents' rows' height - with its lamp, its title and under it the line that matched best (the words
together first, else the most of them; the title alone: the first line of text), cut round the first word found
with ".." where it is cut; the words found are lit and underlined, the row Enter opens lit (or the one under the
mouse), NOTHING FOUND when nothing has the words. Up / Down choose the row, Enter or a click opens the page with
the words found lit and underlined (`draw_marked`: the lit font and a line under them, `edit_fill` drawn before
the texts), the arrows, Left / Right, Page Up / Down and the wheel turn the list's pages - on a page the help's
pages as before, with the words marked wherever they are. Esc or the right button on a page go back to the list,
Esc or the right button on the list put the search away (the contents), CONTENTS and the help socket go to the
contents. LocoFix.log: `panel: help search "water" - 4 found`, "panel: help search's first: page 32", "panel: help
page 35 (the search's words marked)". The help opens with no search. Checked in the test rig at 1024 x 768 against
4353ba1's build (where typing in the help did nothing): in English "water" (4 pages), "rising water" (2, page 35
first), "copy" (2) and "xyzzy" (NOTHING FOUND), Down and Enter, the page with the words marked, Esc back to the list
and again to the contents; in Polish "woda" (4), "track" (17, found in the English pages, the Polish titles with the
English lines), "wlasne" and "wysokosc" (5 and 9: the pages' WŁASNE and WYSOKOŚĆ), the 36 pages turned one by one
in both languages; the magnifier grey in Menu (its status line), Train arrivals and an enemy factory's panel, and
unchanged in All objects.
**The search's socket in every window** (`draw_search`; the maintainer's wish of 2026-11-30). The round socket at
the window's bottom right holds the magnifier in every window of the frame: in All objects, Vehicles and the help
it is the search's (dark, lit under the mouse and while a search is typed or the field waits, the field under the
window); in Train arrivals, a factory's panel and Menu, which have no search, it is VID 947's third frame - the
magnifier faint in the game's lit off glass (`patch_data.make_editor_search`; a dim grey disc until 2026-12-10), as a
socket that does nothing - with
no field under the window, and the status line says "Search: this window has none" (`SearchNone`) with the mouse
over it. **Menu**
has a row per command - the lamp of the custom maps page (VID 472, pulsing under the mouse) and the
text, lit under the mouse - New map, Load, Save, Export, Import, Mission settings, Map size (two
columns of seven), Play the map, Undo, Redo, Run the level, Back to the menu and Exit the game - the right
column after the left one's widest text, as far right as its own widest text leaves inside the field (at most
where it always stood): German's MISSIONSEINSTELLUNGEN ran into the right column's lamps and Hungarian's
saved-map line reached the field's edge, so those two texts are shorter now (MISSION EINSTELLEN, KÜLDETÉS
ADATAI; 2026-11-30); a click closes the panel and posts the
window menu's command (`WM_COMMAND` with `ID_NEW` ... of `editor.cpp`), so it does exactly what
File, Edit and Options do and the panel adds no logic of its own - the way to reach every command
when the Windows menu bar does not open. A panel is modal: Esc, the right button or "back to the
map" close it; Left / Right, Page Up / Down, the wheel and the arrows turn the help's pages. Esc
with no panel open opens Menu only when nothing is under way in the editor (`edit_escape`): it first
closes an object's or a line's panel, drops a train's point being picked, ends a line of track being
laid or a push line whose begin is picked, or leaves a tool for Select - before, Esc always opened
Menu and none of these could be done with it.

**The frame's sockets** (`editor_panel.cpp`, "the frame's sockets"; the maintainer's choice of 2026-11-30, "option
A"). The device has seven round black sockets down its left side, where the game's pause menu (`menutact.lgc`) puts
its buttons (VID 471 at `BTN_X` 288, `BTN_Y` 223, `BTN_DY` 47 of its 1024 x 768 screen with the device in its
middle: 224 px left of the device's middle, from 161 px above it, 47 px apart). In every editor window drawn in the
device - Help, Menu, All objects, Vehicles, Train arrivals, a factory's panel - they hold the same seven, from the
top: **Mission settings** (its window, as the Menu panel's row: the window closes and the command is posted; in the
Mission settings window itself it is lit as the open page and does nothing),
**Undo** (`ID_UNDO` posted, the window stays: the Arrivals and factory panels show the step undone; off while the
history has nothing to undo, `edit_can_undo`), **Options** (always off, below), **Help** (the Help panel on the
window's page - All objects and Vehicles page 8, Train arrivals 13, a factory 14, Menu 10, Mission settings 9 - as the bar's ? opens
it; in the help itself it is lit as the pause menu lights the page that is open, and a click goes to the contents),
**the army** (below), **Back to the menu** (`ID_BACK`, as the Menu panel's BACK TO THE MENU: the editor's own
question whether to save the changes comes first - and with nothing to save a plain "Back to the menu?" Yes / No in
the same box, `ask_back` in `editor.cpp`, the maintainer's wish of 2026-11-30: the door left at once until then; the
Menu panel's row and File > Back to the menu ask the same, tests only with `LOCOFIX_TEST_ASK=1`) and **Back to the map** (as the window's BACK TO THE MAP: the
window closes; the Vehicles palette of a train goes back to the train's panel). The mouse over one names it in the
status line (`Socket...` keys of `[Editor]`) and, after a rest, beside it (editor.md "The hint beside a control"). A socket that does nothing in a window is drawn off; a click on it
does nothing. The game's own pause menu keeps its own buttons as they were.
The army socket shows and steps the window's army row: in All objects AS IN THE MISSIONS, OURS, ENEMY, NEUTRAL,
PIRATES and round again (the Vehicles palette from OURS), the same choice as the row - a click on either changes
both; in Train arrivals the opened arrival's WHO (OURS ... PIRATES, a step of the history as a click on the row);
on the arrivals' list, in a factory's panel, Help and Menu it is off (no army row there). Its picture is a flag in
the colour that army has on this map, as `set_army_gammas` colours the units: on a map whose player took red
(Mission settings' "Player's side") OURS is red and ENEMY the game's green; NEUTRAL yellow, PIRATES grey; AS IN
THE MISSIONS the flag as it is, unlit. The colour only shows how the army looks on this map - the choice itself
(ours, the enemy's, the neutrals', the pirates') is the same whatever side the player took.
The pictures are VID 948 (`vid\948sockets.vid`, `patch_data.make_editor_sockets`, a texture of 40 tiles of 35 px,
frame = picture x 4 + look; enlarged with the editor's interface size as its other pictures): the pause menu's own
buttons (VID 471) - the notes, the restart arrow, options, ?, the door and the play arrow - and the main menu's flag
(VID 467) in the four colours (its green disc and sign recoloured by brightness - a lit pixel gets the colour itself, so the lit sign stays apart from the lit disc -, the brass rim kept: the game's own
army shift on the green button turns red into orange). The looks are VID 471's animations: normal (STAND), chosen
(STOP_MOVE, the pause menu's open page), under the mouse (GO) and off - VID 471's own off look (OPEN, the lit glass
with the sign faint in it; the flag's the same in every army's colour), as the game's menus show a button that does
nothing. Until 2026-12-10 off was a dark grey disc, for side by side the two looks are close; the maintainer asked for
the game's lit look in every socket of ours.
What the pictures mean in the game's own menus, against their meaning here: the notes are the pause menu's briefing
(the mission's text) - here Mission settings, the mission's text and rules; the circular arrow is RESTART MISSION -
here Undo, one step back (the status line says Undo (Ctrl+Z); it was the maintainer's choice); options, ? (the
game's CONTROLS pages), the door (ABORT GAME: back to the main menu after a question) and the play arrow (CONTINUE
GAME: the menu closes) mean the same here. The pause menu's fifth picture, a face, is its CREDITS - not an army -
so the army socket has the main menu's flag (its SELECT PLAYER) instead, coloured as the armies' flags on the map.
Options stays off: the game's settings page is a page of the menu scripts (`menu.lgc`, `menutact.lgc` with
`optfields.lgc`), and the held level runs no script (World flags 0x20000, "The level is held"), so it cannot be
opened over it and come back; the way to it from the editor is Ctrl+R (Run the level) and Esc there, or the main
menu. Giving the socket that page would take either running the menu script over the held level for the page alone
(its events off, so the level's own `main` would not run with it) or drawing the page's rows in the editor's own
panel - which the project does not want (player options live on the game's settings page).

**The bar's tools and the army placed** (`editor_edit.cpp` "the bar"; the maintainer's wish of 2026-11-30).
The bar's entries that place a side's building - Factory (5), Repair point (6), Fort (7) and the strip's Mining
plant - place the army chosen for placing, which is ONE choice for everything the editor places with an army
(`editor_panel.cpp` `g_palette_army`; the maintainer, 2026-12-03: "always from one source for everything, so that
it does not change the army on me when I switch to another tool" - until then the Vehicles palette kept a row of
its own, OURS at the start, beside All objects' row, and going from one to the other changed the army; the
Vehicles palette offers AS IN THE MISSIONS too now, which gives its vehicles ours): the palettes' army row (its socket, K in the Place tool - A until 2026-12-10 -,
the bar's flag marker below); AS IN THE MISSIONS leaves each its own (the fort and the mining plant the enemy's, the
factory and the repair point ours) - until then these four always placed their own and only the palettes' entries
followed the row. The money crate stays army 3 (what the game makes of a crate) and the posts are no side's. The
status line names the army of such an entry ("Fort: VID 162, direction 0, army 1 (enemy)"). The icons stay the
bar's green: the colour of the army placed is shown by the flag marker above the knobs and the player's side by the
lamp beside it ("The bar's upper row and its markers"; the maintainer's choice of 2026-11-30 - a first build tinted
the icons of these entries in the army's colour, and he wanted the colour on the markers only). Checked in the rig
(2026-11-30, the sandbox, English): a fort placed with OURS chosen ("placed VID 162 ... army 0", its flag green) and A
stepping the army of the next one ("army 1 (enemy)").
The preview at the cursor shows the colours of the army the object will be placed with (the maintainer's wish of
2026-11-30; until then it was drawn in the colours of the VID's default army, whatever army was chosen): the object
and its default guns in `place_army()` with what the engine links to each (`draw_linked_in`, as `Object_CreateLinked`
makes it: the fort's, the mining plant's, the factory's and the repair point's flag - the preview showed a bare
flagpole before, `Graphics_DrawVid` drawing only its stand-in's own picture - and a gun carriage's gun), its pieces (a fort's or the mining plant's parts, a flag and its flagpole)
in the army `make_piece` gives them (`piece_army`: the faction's pieces the host's, the others army 0), a flag into a
slot as `set_piece` makes it, a car in the army of the train it couples to or else the one chosen, the Decals tool's
decals and the pipeline's pieces in army 0 (what they are placed with), and the mines' hidden pictures in their own
army. A car couples only to a train of the army it is placed with (editor-ground.md "Trains, the vehicles' palette,
patrols"; since 2026-12-03), so the army chosen is the one the preview and the placed car show - before, a car put
by a train's end of another army took that train's colours. Drawn by the engine's own palettes (engine.md "Shared pictures and the armies' colours": `draw_vid_in`), so on a
map whose player took another side's colour the preview follows it as the placed objects do (OURS red on a red-side map).

**A window ends placing** (`editor_edit.cpp` `put_tool_down`; the maintainer's report of 2026-12-10: from the
Vehicles palette to Train arrivals, the preview car kept hanging under the cursor, also while an entry was picked).
Opening a window of another task - Mission settings, Train arrivals (also from its strip entry, which opens the panel
without taking the bar), a factory's panel, the Menu, the Help - and Check the track put the Place tool (the bar's
buildings, All objects, Vehicles) and the Decals brush down: the bar goes to Select, as the key 1 does, the preview
is gone and a stroke or a line being laid ends. Every PICK on the map starts from one of these windows, so it never
shows a preview. The tool does not come back when the window closes; the author takes it again. Only the palettes
(All objects, Vehicles) keep it: what is picked there is the tool. One place does it, `editor_panel.cpp` `open()`
for every window but the palette, and `check_track_start`.

**The bar's Bridges** (the maintainer's wish of 2026-11-30). The upper row's empty cell, after Vehicles, is the Bridges
tool: its icon two arches of the arched bridge in the bar's lit green (VID 958 frame 0, made at build time with the
gamma the bar gives VID 939, so the rest of VID 958 - the row's pictures - keeps its colours); what it does is
`editor-objects.md` "Laying bridges". Seen in the rig (2026-11-30, Polish): the bar and the row at the normal size and
at twice (`build\rig\bridges-1`, `-4`, `-5`).

**The bar's upper row and its markers** (`editor_edit.cpp` "the bar's upper row"; the maintainer's choice of
2026-11-30). The strip of entries 10-19 floated over the map with nothing round it; it now stands in the bar's own
housing: the base's picture (VID 450) drawn again a slot higher, its slots under the strip's entries, its brass round
them and its two round sockets above the Help and Menu knobs. The copy is cut to the shape of the base's raised part,
read off the picture (`housing_left_at`, `housing_right_at`): on the left the big knob's shoulder, the pipe between
the knobs and the small knob's ring, on the right the slots' housing's rounded cap - so the row ends where the bar's
own pieces end, not in a straight cut through the flat brass and its hoses (as the first mock-up had it). The cut is
the engine's clip of software drawing (`g_drawClip*`, set for each band and put back): the picture is drawn in
bands of rows, each clipped to the shape's columns on those rows (`housing_spans`: about thirty, the left end row
by row, the middle once); the bigger copies of the picture are the same picture enlarged pixel by pixel, so the
same columns and rows times the interface's scale. The flat brass beside the raised part has its top two rows empty,
so beside it the copy goes on over them (its rows 41 and 42) and the ring and the cap sit on the base's flat top with
no gap; over the raised part the copy ends at the base's top, whose light edge stays as the line between the two
rows. In the sockets, two markers of two kinds: the army chosen for placing - the row the chosen entry follows, the
Vehicles palette's while the Vehicles entry is chosen, else All objects' - as the windows' army socket (VID 948: the
main menu's flag in the colour that army has on this map, the plain green flag as in the missions, lit under the
mouse) in the big socket, a click stepping it as that socket does (AS IN THE MISSIONS (All objects only), OURS,
ENEMY, NEUTRAL, PIRATES); the player's side of this map as a round lamp of its colour in the small socket, a click
opening Mission settings on its PLAYER page, where the side is set (the maintainer's wish of 2026-11-30). The mouse over one says it in the status line (`SocketArmy`, `MarkerSide`); a hint beside
them can take the same words. Over the housing (its shape) nothing on the map is placed or picked (`on_bar`). An
objects.res without the bar's picture keeps the depot panel's strip (VID 497) and no markers. Seen in the rig
(2026-11-30, the sandbox, Polish): both ends against the first cut at the normal size and at twice, and at three times
(a 2560 x 1440 window), on the game's colours and on a red-side map; each army stepped with the flag marker at the
normal size and at twice on the red side (OURS red, ENEMY the game's green, NEUTRAL yellow, PIRATES grey), the icons
green throughout; the lamp's words in the status line. Not seen: a click on the lamp (it opens the Mission settings
dialog), under a zoom of the wheel.

**The minimap in the editor** (`editor_edit.cpp` "the minimap", `minimap.cpp` "the held editor's minimap"). The
held level has no state bar, so it had no minimap; the editor now draws the game's, where and as big as play has it
(engine.md "The minimap"): the frame's picture - VID 464, at the editor's interface size its bigger copies 950 and
951 as far as the screen keeps the frame clear of the bar's controls, play's rule - in the view's bottom right
corner as `Player_ShowStateBar` places it, and in it the engine's `Minimap_Draw` on a `Minimap` of that rectangle
(`minimap_editor_draw`): `Minimap_Draw` needs no bar - it reads the rail network's points, the objects' map and the
camera -, and through LocoFix's hooks the rectangle's opening, the dots' size, each army in the colour it shows on
this map (the player's side too) and the points without a lock work as in play. A left click in it puts the view's
middle at that map point (`SetPosition`, at once: the held level runs no scroll effect, so not play's mode 2); the
right button, an order in play, does nothing here; over it no tool acts (`on_bar`). Checked in the rig (2026-11-30,
the sandbox): the frame and the dots (the player's and the enemy's buildings, the rails, the view's part lit) at the
normal size and at twice, the side's colours, and a click moving the view ("edit: minimap click, the view's middle
at ..."). Not checked: under a zoom of the wheel (the editor's interface pass; `Minimap_Draw` then takes the engine's
own way, as play's minimap there), three times on 2560 x 1440.

**The height tag** (`src/LocoFix/editor_height_tag.h`, `editor_height_tag.cpp`, `editor_edit.cpp` "the height tag"; the
maintainer's wish of 2026-12-16: the height of what is raised in a sensible place - the message at the top left is hard to
read). While something's height changes, a small plate stands beside it: the rows' dark plate with its thin brass edge,
the windows' menu font (its lit copy for the first line), so it is as big as the rows at every interface size. First line:
the level now and the change since this raising began - `HEIGHT 86  +16`; water `LEVEL 44  +4` (the rows' own word for a
water's height); several objects their lowest..highest level and the change, one number when all moved alike (each keeps
to its own limits, so one may stop at 400 or -512). Second line: an object's height above the ground at its point
(`16 ABOVE THE GROUND`, `16 BELOW THE GROUND`, `ON THE GROUND` - what Home puts back, `lift_of`); a region's or a water's
level against the ground seen at its place (`16 ABOVE THE GROUND`, `4 BELOW: HIDDEN HERE`, `AT THE GROUND: HIDDEN HERE` -
the engine draws water only where the ground seen there is lower); several objects: how many. On the map a thin light line
in a dark border runs from the thing's point down (or up) to the ground there, with a small foot mark, so the height is
seen and not only read; several objects each have theirs. The plate stands right of the thing (its box and its line),
level with its middle, else left of it, else above or below it; pushed into the view at its edges and above the rows and
the bar; never over the thing, the cursor, an object's panel, the plates at the top right, the FPS counter, the minimap,
the status lines or the hint under the cursor (`hint_layout`, the place it will be drawn at this frame; the test rig,
2026-12-16: at twice the size the hint covered the plate's first line by an object at the top) - the place:
`height_tag::place`. When none of those places is free, the free place nearest the thing anywhere in the view (a 4 px
search: below the hint, left of it under the status lines ...), and when nothing in the view is free the place that
covers least - while the thing is in the view the plate is always shown (the test rig, 2026-12-16: at twice the size, an
object at the top, every place beside it met the status lines, the hint or the top plates and no plate was shown). While
one raising goes on the plate keeps its place as long as that stays free and within 48 px of the thing
(`height_tag::place_kept`): it does not jump about as the thing rises. When the thing is off the view, or a window is
open, only the line shows. Where: an object at its point (its z over its x, y), a region at its handle, a selected water (the waters as things of the map, editor-ground.md) at its box's middle, the
rising water's sheet (until 2026-12-17 also the Region tool's sheet, LEVEL - + clicked on the rows) at the view's point nearest the cursor where its water shows - else the view's middle -, kept while
the raising goes on; what is about to be placed at its preview, where it was last drawn when the cursor is on the rows.
An object to place whose height the track decides (a fort, a factory, a semaphore, a crate: `own_height` false) takes no
HEIGHT, so it gets no tag; PgUp / PgDn / Home say so and leave HEIGHT as it is (they set it and said "48 above the
ground" while the preview stayed, the test rig's fort).
It shows while the height changes - PgUp / PgDn / Home and Shift+wheel (One rule for height, below), the object's panel's LOWER /
RAISE / ON THE GROUND (a region's HEIGHT too), a selected water's level (its panel's LOWER / RAISE, the keys, the wheel), the placing's HEIGHT however it is set
(its value is looked at once a frame), undo and redo of such a step (`OpLift`, `OpSheetLevel`, a region's `OpRegion` that
changed its level) - and 2 s (`LIFE_MS`) after the last change; the same things again within that time go on from the
same start. A plain move shows nothing; the message at the top left stays as it was. One call for all of them,
`height_tag::show(ids, kind, reader)`, made before the change: the reader gives the things as they are each frame (they
may move, go or come back), so a waters' panel to come (`water_layers.h`) gives the same tag with its own reader. Only
the view: nothing of it is in the map, the history or the play; with no tag shown the frame costs one comparison of the
placing's HEIGHT and two calls that return at once. A level that goes takes the tag with it (`edit_reset`). Not covered:
Mission settings' rising water. Since 2026-12-17 the Decals tool's HEIGHT (at the cursor's point, `place_lift_follow`),
the Bridges' height on top (`tag_bridge`: by the piece a press would lay, or the drag's first) and the Track tool's ramp
(`tag_track`: by the line's end, or the start a click takes, at the level the next rail reaches) have it too, shown
from `set_bridge_lift` and `set_ramp`, so their rows' buttons and Ctrl+wheel show it as well. No handle is dragged for a height today. Tested without the game:
`tools/test_height_tag.py` (the words for one, several, water, below the ground; the place at the view's edges, by the
cursor, beside a panel, and 20,000 things at random: never on the thing, the cursor or what stands there).

**One rule for height** (`editor_edit.cpp` `height_change`, `src/LocoFix/editor_height_rule.h`; the maintainer's decision
of 2026-12-17). Shift+wheel and PgUp / PgDn change the height of what the tool works on, whatever the Menu's WHEEL: ZOOM /
TOOL says, and Home puts it back; Ctrl+wheel (or the plain wheel the other way round) stays the tool's own. What changes
(`height_rule::target`): the Bridges tool's `g_bridge_lift`; the Track tool's ramp (`set_ramp`: the wheel a step at a time,
a key toggles its way as before; Home nothing); a water selected in the Select tool: its level by 1, Shift with a key 4, Home just over the ground under its middle
(`water_height`, before the rule); the Water tool with RECTANGLE: the LEVEL of a new water (`water_new_level`, Home: NEW)
- the Region tool's sheet (MAKES water or lava, its LEVEL) went to these on 2026-12-17; HEIGHT of the object to place and of the Decals brush (an
object whose height the track or the ground decides says so, `own_height`); else the selection (`lift`; a region its
level). The Water tool says that a lake takes its level from the water there or the ground (`MsgWaterLevelNot`) and, in
a stroke, nothing (Shift is its eraser); the Region tool making regions with nothing selected says to pick a sheet or a
region (`MsgRegionLevelNot`). Paint, the gravel bed and Ground height have no height of their own: Shift+wheel sizes
their brush as before (and a key lifts the selection as before); the Push line tool's keys stay its own. The steps
(`height_rule::step`): an object 4 a notch or a key, 16 with Shift and a key; a sheet 1, 4 with Shift and a key; Ctrl with
PgUp / PgDn 1 for everything (changes.md 455; Ctrl+Home is nothing, Ctrl+wheel stays the tool's own). Until
then Shift+wheel turned the object to place, sized the Water and Decals brushes, and lifted only the selection; PgUp /
PgDn had four branches of their own. Tested without the game: `tools/test_height_rule.py` (what each tool changes, the
steps).

**Ctrl+R** runs the level or holds it again (Options > Run the level): the bar and its buttons are
not there while the level runs. With the launcher's FPS counter on, the counter shows the mission's time beside the
frames while the level runs - "60 FPS   2:35", m:ss, h:mm:ss past an hour (`draw_fps_counter` in
`frame_limit.cpp`, issue #23.8): the script's clock (`GetTime`, `g_gameTime` 0x4a9d64, 10 ms when a level starts),
so it stops while the game is paused and runs at the game's speed; in a mission played from the menu the counter is
as it was. **Every save** (`save_map` in `editor.cpp`: Ctrl+S, Save map, a Yes to
"Save the changes?", the save before Play the map; not Run the level's copy, which saves nothing) shows SAVED (`SavedNotice`, in the
menu titles' font VID 3) in the middle of the view, the map's file under it in the menu font when it
was saved under a name (not the scratch folder of a new map), on a dark box whose last 0.4 s fade -
the box over the held level only, as a running level's lighting turns the untextured quad light -,
for 1.5 s from the first frame drawn after the save (`panel_draw_saved` from `DrawScene_editor`, so
Run the level shows it once the level is loaded and running), in front of everything and taking no
input; the status line's "saved as ..." stays. The menus' click sounds with it: `PlaySFX(g_sound, 24,
0, 0)` (0x4447e0, thiscall; `menu.lgc` plays SFX 24 for its clicks). Play the map starts the game
again right after its save, so only the click is heard there. Checked in the game in Polish and English: the bar with both
buttons, the six help pages and back, the Menu panel; from it Save (the dialog titled "Zapisz mape"
/ "Save map"; saved into a new folder: the map, its script and texts written and its line on the
custom maps page), Undo, Run the level and Ctrl+R back (the log: "the level runs", "is held").

Not there yet: moving train cars, placing new cars (only the reinforcement point), ramps (rail frame
groups 1 and 2), painting the ground's picture itself, crossings of new track with old
(`RailMap_FindCrossings` runs when a level loads, so a crossing laid in the editor counts after
the map is loaded again), more object types in the bar (the start trains' points are picked on the map in Mission settings' window since
v0.2.14).

**No window menu.** The editor leaves the exe's menu (AppMenu) out of the window class
(`RegisterClassA_editor` in `editor.cpp`), so its window has no menu bar: the Menu panel of the bar has every
command, the panel posts the same `WM_COMMAND` ids, and the game's accelerators (Alt+F2, Alt+F3,
Alt+F10) stay. Testers found the bar both broken and in the way: in a window bigger than the map it
did not open (fix 6 below), and in full screen it pushed the game area down by its height while the
picture stayed at the top, so every click landed below the cursor. The commands and menu sections
above still name the File / Edit / Options items they were - the ids are the same.

**Full screen, 1920 x 1080** (2026-11-06, Polish, a copy of POLIGON on a 2560 x 1440 screen; `-SetFull 1`,
the registry's ScreenX / ScreenY / FullScreen put back after). Seen with nothing cut off or off the
screen: the bar and its strip, Help (the contents and a page), the Menu panel, the palette (also the
long title JEDNOSTKI, ISTOTY, which the to-do list had outside the frame - it fits), the rows of the Place
tool with the placing helps (beside the strip on one row at this width), of Paint, Ground height and
Track, an object's panel, an enemy factory's panel, the Arrivals panel, and the dialogs Load, Mission
settings, New map and Map size (opened from the Menu panel, closed with Cancel; the editor draws again
after each). While a dialog was open the game's window went to the taskbar and came back when it closed - gone since
v0.2.10, where full screen is a screen-size window (`FullscreenAttributes = fake` in `game/dgVoodoo.conf`,
"Graphics and dgVoodoo"). Not clean but not broken: an object's panel on a rail was titled "(VID 610)" without a name (since
2026-11-11 the Track row's word and the rail's kind, "SZYNA: ZWYKLE (VID 610)"; the New map dialog the to-do
list had without Cancel has had one since 2026-10-22 - its id 2 found and clicked in the game, the dialog
closed with no map made); the
palette's list of categories starts right under its title and ends close to the bottom strip; the
grid's points of the placing helps are faint on bright ground. At 2560 x 1440 (2026-12-02, the rig, the interface
at 1 and 3, in a window and in full screen) the same dialogs were whole and readable, in Windows' own fonts on the
game's monitor, but Load, Save and Import opened at the top-left corner of the game's window, which there is the
corner of the screen; since then every window the game opens with an owner stands in the middle of it until the
player moves it (`dialog_place.cpp`, changes.md fix 116).

**The interface's size in the editor** (`editor_edit.cpp` "the editor's interface size", `interface_scale.cpp`
`interface_editor_scale`). The editor's own interface - the bar and its strip, the rows above it, the status
lines, the music player, the hints under the cursor and the strip's and rows' tips, an object's panel, the
Help and Menu buttons and every panel (Help, Menu, the palettes, Arrivals, a factory's), the SAVED notice -
can be drawn twice or three times as big, with a size of its own: **EDITOR INTERFACE** on the game's
settings page under **INTERFACE SIZE** (`EditorInterfaceScale` "1"-"3" in the Players key, absent =
normal; arrows VIDs 956/957, script function 208 `EditorInterfaceSizeMax()`). It is used as far as the
editor's screen takes it, by the play interface's rule (twice from 960 px of height and 1328 of width,
three times from 1440 and 1992; the screen is the window also on a map smaller than the window, where the
editor's interface is drawn at the window's pixels at every zoom - "Zoom in the editor"), and
only when the bigger copies of the editor's own pictures are there too; it is read at most 4 times a
second, so a change shows when the editor is drawn next. How: the interface is laid out in a screen of
the view's size divided by the scale (`ui_view`) by the same numbers as at the normal size, and its
drawing multiplies every place by the scale (`draw_screen`, `draw_text` through it, `ui_fill` /
`edit_fill`, all while a `UiDrawing` scope is open) and draws the bigger copy of each picture
(`interface_vid`): the play interface's enlarged pictures and fonts (the bar 450, its side tiles 938, the
icon atlas 455, the slot frame 456, the strip 497, fonts 2, 6 and 8) and the editor's own, enlarged by
the same build step (`INTERFACE_VIDS`: the editor's icons 939, the buttons 942/943, the palette's icons
944, the panels' device 466 - its bigger copies only the middle 584 x 532 of its 1024 x 768, where all of
it is drawn -, the pictures 484/486, the lamp 472, the buttons 475-477, the titles' font 3 and the lit
font 7, the palette's search field and magnifier 946/947). A text advances by its original font's box, so its bigger letters land exactly s times as far
apart. The mouse is divided by the scale for the interface's hit tests (`ui_mouse`), so the hit boxes,
the click-and-hold strips and the tips move with what is drawn; the panels get the interface's screen
from `edit_view_box` and the mouse already divided. What is drawn on the map stays one map pixel to a
screen pixel: the marks, the mines' and sockets' labels, the regions, the push lines, the tools'
previews. The bar and a tool's rows (up to three, 212 px at the normal size) stand s times as high and take the
clicks over them, so the camera goes 300 px past the map's edges times the scale (`camera.cpp`: 600 / 900 px) -
the map's bottom row comes out from under three rows of the Paint tool at three times too. A picture with no bigger copy is drawn at its own size in its place: the Track tool's kinds
of rail (the rails' own pictures) and a decal's picture where the palette has no icon. A panel stands
on the menu device, whose visible part is 579 x 479 round its middle, so it fits at both sizes (the
interface's screen is 960 x 540 at twice on 1920 x 1080, 853 x 480 at three times on 2560 x 1440); where
the screen is too short for it centred (three times on 2560 x 1440) the device moves up into it
(`device()` in `editor_panel.cpp`; never at the normal size), and the first status line - it says what the
panel's row under the mouse does - is drawn again in front of it. The cursor follows the editor's size while
the level is held (`interface_cursor_scale` every held frame); Run the level shows the game's own bar at
the game's **INTERFACE SIZE**, the cursor with it, and back in the editor the next frame puts the
editor's again. At the normal size every number and every picture is what it was. The settings page's
preview shows the play bar only (no picture of the editor's bar). The test mode's factory panel rows
(`H`) are logged in the interface's screen (so `tools\rig\panel_rows_check.py` reads them at any size),
and `G` / `T` click their middle times the scale, in the window's pixels (`logical_to_window`: a map narrower
than the window has its logical screen centred in it). Checked in the rig (2026-11-14, a copy of The Factory with
the factory panel's test settings): at the normal size the editor's bar, strip, rows and every panel
pixel-identical to the build before at 1024 x 768, 1920 x 1080 and 2560 x 1440 in the same 34 steps (only the
map's animations differ); at twice (1920 x 1080, 2560 x 1440) and three times (2560 x 1440) every bar entry, the
palettes (a pick), the Arrivals panel, Help (contents and a page), the Menu panel, the Track and Paint rows, a
hint, an object's panel by the right button, a drag and its undo, a click-and-hold strip, Run the level and back,
Save and Load; the factory panel's 30 pages in Polish, German and Hungarian at both sizes with no fault of
`panel_rows_check.py`; the settings page's row (its arrows, its tip, back in the editor at the size chosen).

**Zoom in the editor** (`zoom.cpp`, `zoom_view.cpp`, `editor_edit.cpp`; engine.md "Zoom"). The **mouse
wheel** over the map zooms the held level's map in and out by play's steps and caps (zoom.cpp's ladder, its
ends and its glide, whatever they are - except that out it goes on to the whole map with the void and the
map's frame round it, where play stops at the map filling the window), the map point under the cursor kept, as in a mission; **Ctrl+0** goes
back to 100 % (help page 3). What the wheel did for the tools until then moved to **Ctrl+wheel**: a brush's
size, the Track tool's ramp, turning what is placed or selected, the scatter's radius, a post's side (the keys
stay: R / E, + / -, PgUp / PgDn); Shift+wheel is the height (One rule for height); an open panel takes
the wheel first (Help's pages, the palette's pages); over the bar, its rows, an object's panel and the music
player the plain wheel does nothing (as in play over the bar); the wheel's click is unchanged. An author can swap
the two meanings in the Menu panel ("The wheel the other way round" below; `wheel_zoom_keys`, `wheel_tool_keys`). The
status line says " - zoom 50% (Ctrl+0: 100%)" (`StatusZoom`) after "not saved" while zoomed, nothing at 100 %.
No zoom while a panel is open or a drag or a stroke is under way (`refused`, in the test log). How: the map is
drawn at the zoom in a logical screen of the window / z and stretched to the window, as in play; the editor's
drawing is split in two - `draw_overlay` (the marks on the map, the tools' previews, the cursor) right after
`Graphics_DrawScene` in logical pixels, so it is stretched with the map, and `draw_interface` (the bar, the rows,
the status lines, the music player, an object's panel, the tips, the hints, the panels, the SAVED notice) after
it at zoom 1 - the same calls in the same order as before -, under a zoom in zoom_view.cpp's second pass over the
stretched picture at the window's pixels (`edit_interface_pass`: the game's window-sized surfaces, the
window's software depth surface cleared to the engine's empty value and locked by the engine as it draws, the
hardware z-buffer cleared, the render states `Graphics_DrawScene` leaves; play's interface pass is not run, the
held level has no interface objects). Not memory of ours for the depth, as play's pass has: the engine's
`Graphics_DrawVid` locks the back buffer itself for a picture drawn outside a lock and unlocks the back and the
depth buffer after it, so the window's own depth surface came in, never cleared there - the texts of earlier
frames kept the rows' strip and a panel's device out of their letters (the map showed through as old text), and
that surface stayed locked, so back at 100 % its locks failed ("surface busy") and the frames lost pictures. A map smaller than the window
(a new 1024 x 768 map on 1920 x 1080) is drawn this way at 100 % too, from its load on (engine.md "Zoom", a small
map): its logical screen is the map's, stretched to the window, and the editor's interface drawn in it was 1.4
times the size chosen until the wheel was turned, then the size chosen, at the window's edges (until 2026-12-02). Under a zoom - and on a small map at every zoom - the interface's screen is the window's (`ui_view`), its scale is
chosen for the window (`interface_editor_scale`), and its mouse is the message's own window point
(`g_win_mouse`, `ui_mouse`, `ui_of`) divided by the scale; everything on the map keeps the logical mouse
(`g_mouse`): picking, drags, the tools, the regions' handles, the edge scrolling - which there acts only at the
window's own edge (issue 512, `edit_border_scroll_off`, asked by mouse_pan.cpp's hook of World_UpdateScroll while
the editor holds a level): the black beside a small map lies past the logical screen's edge, and the cursor
resting there, or on the plates, the status lines and the bar's ends standing in it, ran the map to its far side. The two places that put
the interface by a map point convert it (`map_to_ui`): an object's panel beside the object and the mines'
labels' test against the bar; the mines' labels and the socket numbers of an object's panel are drawn with
the map then. The camera's margin past the map (camera.cpp, 300 px times the interface's size) is in map
pixels, times the map pixels a window pixel of the interface is (`zoom_view_room()`: at the normal size 600 at
1/2, 150 at 2; on a small map, stretched at 100 % too, 213 of a 1024 x 768 map on 1920 x 1080 - 300 px of the
window, as on a big map). Run the level loads its level at its own zoom,
and the running level zooms with the plain wheel as a mission does (the game's own wheel, play's refusals: over the
bar, in a menu, paused); editor.cpp keeps the editor's zoom and the view's middle (`zoom_editor_kept`) and asks for
it again when the editor holds the map again (`zoom_editor_restore`, after the next frame). The editor's way of the
wheel is taken only while a level is held (`editor_zoom` in zoom.cpp): the editor mode's flag (World flags 0x1) stays
for the whole game, and until 2026-11-20 zoom.cpp chose the editor's way by that flag, so in a running level it
waited for the editor's window procedure, which passes the wheel only while the level is held, and refused ("the
level not held") - the wheel did nothing in Run the level. Checked in the rig (POLIGON, 1024 x 768): the editor at
125 %, Ctrl+R, two notches in (125 %, the map point under the cursor kept), three out (89 %), two over the bar not
taken ("over the interface"), the Esc menu and back still at 89 %, a notch in (100 %), Ctrl+R - the editor's 125 %
back, its wheel zooming as before; a mission's wheel as before. After that the plain wheel still zoomed no more
in the editor once back from a run (the maintainer, 2026-11-20): the editor's tools know Ctrl, Shift and Alt by
their own key messages besides the keyboard (a test posts its keys, which are not in the keyboard's state), and
those come only while the level is held - Ctrl of the Ctrl+R that started the run was let go once the run's level
was loading (the load is the next frame), so for the tools it stayed down and every plain notch was Ctrl+wheel,
the tools'. Back by Ctrl+R its own Ctrl, let go after the load, put
it right - the control's check came back that way; back by the Esc menu's BACK TO THE EDITOR (or a won or lost
run) nothing did. Now the editor forgets the three keys when it holds a level and when a dialog closes, as it
did after Alt+Tab (`keys_forget`, `edit_keys_forget`; a key still held is read from the keyboard), and the test
log says "edit: wheel N: the tool's (Ctrl held)" for a notch the tools take. Checked in the rig (mission 13 in
the editor, Ctrl let go seconds after R): before - back by the Esc menu, two notches and no step (back by Ctrl+R,
the test's keys or the guest's own keyboard, Ctrl let go 0.1 - 0.3 s after R: zooming); now - back by
the Esc menu zooming (1024 x 768, after a run zoomed and after one not), back by Ctrl+R (full screen 1920 x 1080,
two runs in a row), with real keys (Ctrl+R with the guest's keyboard both ways), Ctrl+wheel the tools', Ctrl+0
100 %; mission 5's wheel as before, the 20 missions load. Load, New map and a level change reset it (the level's
load, as in play). The test mode's factory panel click (`G` / `T`) takes the interface's point as a window
point under a zoom. Checked in the rig (2026-11-14, mission 13's map, 1920 x 1080, the interface at the normal
size and twice): at 2/3, 1/2, the whole map (47 %), 1.5, 2 and 3 a house placed lands on the map point under the
cursor and dragged lands under the new one, track starts at the clicked point's lattice spot, Shift+wheel lifts
the selected object, Ctrl+wheel sets the Track tool's ramp, undo, Help and its pages; the wheel over the bar
zooms nothing; Ctrl+0; Run the level and back at 67 %; Save. Paint strokes at the map's four corners at 2/3, 1/2,
the whole map, 1.5 and 2, the camera's limits exactly the margin in map pixels past the map. At 100 % the editor is
pixel for pixel 3cf0f07's (27 steps; only the map's own animations differ) and as fast (alone in the test box:
47.6 / 49.8 fps). Frame time zoomed out (the test box's virtual adapter, alone, no frame limit, mission 13): 100 %
50.8 fps, 2/3 23.9, 1/2 17.7, the whole map 17.5 (57 ms); 1.5 / 2 / 3: 63 / 75 / 107; private memory 301 -> 314
MB, the address space 659 -> 678 MB of 2048. A 4096 x 3072 map: 100 % 78.5 fps, 2/3 33.8 (its last step: 1/2 and
the whole map are over the pixel cap), 327 MB private. Zoomed out the void's 1-pixel grid past the map's edge
thins with the shrink.

**The wheel the other way round** (`editor_edit.cpp` "the mouse wheel in the editor", `editor_panel.cpp` "the Menu
panel's line on its title's line"; the maintainer's wish of 2026-12-10: the wheel and Ctrl+wheel in the editor as an
option of the editor). The Menu panel has a line on its title's line, at the right, in the rows' look: **WHEEL:
ZOOM** (`PanelWheelZoom`, the default: the plain wheel zooms, Ctrl+wheel is the tools', all as above) or **WHEEL:
TOOL** (`PanelWheelTool`: the plain wheel is the tools' - a held object's turn, a brush's size, the Track tool's
ramp, the scatter's radius, a post's side, a selection's turn - and Ctrl+wheel zooms). A click swaps them; its lamp is
lit while it is TOOL; its tip (`TipWheel`) says both. `EditorWheelSwap` (DWORD, next to `EditorHints`, off when
missing) keeps it between runs, so the editor comes back as it was left. It is a pure swap of the two gestures,
nothing else: Shift+wheel stays the height (One rule for height); Alt+wheel is the plain wheel (the wheel's message has
no Alt; before too); over the bar, its rows, an object's panel and the music player the zoom's gesture does nothing
and the tools' gesture works, as before (so with TOOL the plain wheel there turns or sizes, and Ctrl+wheel there does
nothing); in a tool with no value for the wheel (Delete, Region, Bridges, Select with nothing selected but the copy
for Ctrl+V) the tools' gesture does what it did (nothing, or turns the copy) - the plain wheel does not fall back to
the zoom there, so that one gesture always zooms and selecting an object never turns the plain wheel from a zoom
into a turn. An open window (Help, the palette, Mission settings, Train arrivals, a factory) takes the wheel first, as
before, the same with either setting; the played game, Play the map and Quick test (Run the level) zoom with the
game's own plain wheel, as before (the option is read only while a level is held). The texts that name the tools'
wheel say the gesture of the setting: the status lines and hints of the brushes, the Track tool, the scatter, the
object panel's TURN row's tip and the About box go through `wheel_words`, which with TOOL puts the pack's
`WordWheel` for its `WordCtrlWheel` (and the English words in a text the pack has not translated); the help pages
go through `help_wheel` at drawing, which puts the pack's `HelpWheel` for CTRL+`HelpWheel` and CTRL+`HelpWheel`,
CTRL+0 for `HelpWheel`, CTRL+0 (page 3's zoom), leaving the other wheels of the pages (a window's pages, a list, a
click of the wheel) as they are. Why the title's line: the strip above the title holds the hints' line, which fills
it in Polish, and a ninth row would have moved the eight rows closer (the two mock-ups of 2026-12-10, A chosen as the
one where nothing else moves); the wider of the two texts ends at the rows' right end and the lamp stays put at a
click; the log says once if a pack's line would run into the title. Checked in the test rig (2026-12-10, the sandbox map,
1024 x 768, English; five games in one box, the test key kept between them): with nothing set, the plain wheel zoomed
and Ctrl+wheel turned a held car (direction 128, 0), set the Track tool's ramp and sized the Paint brush; the line
clicked (EditorWheelSwap 1) - the plain wheel did those and Ctrl+wheel zoomed, the Paint status line said "(wheel)",
help pages 3 and 15 the new gestures; a new game read it back and did the same, Quick test zoomed with the plain wheel
and the editor's zoom came back after it; clicked again (0) and a new game zoomed with the plain wheel; mission 1
played with EditorWheelSwap 1 zoomed with the plain wheel and Ctrl+wheel as before. Polish and Hungarian: the line
beside the title, help page 3 with the pack's word.

**The frame and the profiler** (`src/LocoFix/profile.cpp`, `profile.h`). `LOCOFIX_PROFILE=1` in the
environment (`$env:LOCOFIX_PROFILE = "1"` before `test_game.ps1`) or the DWORD `EditorProfile` = 1 next
to `FrameLimit` turns on a per-frame profiler for the run, in the editor and in play; off it costs one
bool test per measuring point. It hooks `World_DrawLayer` (the layers 0-1 ground, 2-4 software
sprites, 5-10 Direct3D), the call of `Graphics_DrawScene` in `GameWorld_Run` (the rest of the scene:
locks, the depth copy, shadows, weather) and `Surface_Lock`; the overlay's parts (`prof::Lap` in
`draw_overlay`: heights, marks, regions, push lines, enemy trains, arrivals, tool, bar, the minimap in the bar (`ed-minimap`), rows, status,
panels), the present and the frame limiter's wait add their own, and the rest of the frame is
"other". Every ~2 s `LocoFix.log` gets a `profile:` line: fps, the whole frame's median and 95th percentile (`frame med
... p95 ...`: a stutter shows there and not in the average; since 2026-12-03), avg/max ms of every part, the time in
locks, the objects listed and drawn (and drawn only by the engine's "below the view" rule), the objects
the editor walked, the locks a frame, `puts` (software pixels put on the picture without a lock:
`soft_overlay.cpp`, the messages of fix 59 and the editor's overlay of fix 61 - each a Blt of its own, also
between two halves of a scene), the locks by part and `puts by part`, and `in puts`: the overlay's ms a frame by
stage - `draw2` its pictures drawn twice, `collect` the pixels found, `scan` the key chosen, `box` the pixels
written into their surface, `rects` the 2 x 2 blocks worked out, `cut` and `back` the copies through the 16-bit
texture, `key` the colour-keyed Blt of the pixels, `clear` the passes filled again, `mm-put` the minimap's two
batches of points put and `mm-all` its whole `Minimap_Draw` (minimap.cpp); then the time in `Graphics_DrawLight` and the
lights a frame (`in lights`, `lights`: it is part of `d3d`) and the locks by the code that took them
(`locks by caller`: the return address in the exe, how many a frame and their ms - in play 0x40F294 and
0x40F2CE are the sprites' back and depth buffer, 0x40F39E the depth buffer again after the depth copy,
0x40F613 and 0x40F64D the pair of layer 10). Locks the engine takes through the surface's vtable
itself are not among them (the minimap's dots in `Graphics_PutPoint` / `Graphics_PutPoint2x2`; their
time falls into `other`), so the line ends with every lock of the back and the depth buffer, counted
where the surfaces' `Lock` and `Unlock` are guarded (`lost_surfaces.cpp`): `bb` the back buffer's locks
a frame and their ms, the ms of its unlocks, `z` the same for the depth buffer, and `bb by caller` -
a lock taken inside `Surface_Lock` under the address that called it, the others under the address
after their own call (in play 0x405D5D the minimap's rail points, 0x405EA5 its dots; addresses outside
the exe are LocoFix's). With dgVoodoo each back-buffer lock after Direct3D drawing is a wait for the
GPU; the depth buffer's first lock of a frame (0x40F2CE, after the ground's height blits into it) costs
time as well (1.7 ms a frame on mission 13 at 1920x1080 in the test rig, before fix 56). `in zcopy` is the
time of `Graphics_CopyDepthToZBuffer`, the depth buffer's copy into the hardware z-buffer between the scene's two
halves (part of `scene-rest`). `EditorProfile` = 2 (or `LOCOFIX_PROFILE=2`) also starts the sampler
(`src/LocoFix/sampler.cpp`): a thread of its own stops the main thread about every millisecond and notes
where it is - its instruction pointer, the first return address into the exe on its stack (for the time
spent in dgVoodoo or the driver: the engine's call that led there) and the view's width (to tell a zoom
out apart) - into `logs\sampler.bin`, the modules into `logs\sampler.txt`; `tools\profile_samples.py
<logs folder> [--from s] [--to s] [--view-over w] [--map LocoFix.map]` prints the shares (exe functions
by `re/symbols.csv`, LocoFix's by a link map when one is given). Nothing is allocated, logged or loaded
while the main thread is stopped. What it found on The Factory (1889
objects, 17 push lines, 23 posts, 3 mines; 2026-11-06, Polish, a 2560 x 1440 screen): the editor ran
at 42-55 fps at 1024 x 768 in a window and 23-33 fps at 1920 x 1080 in full screen (play: 55-58).
The decals drawn as sprites were not the cost (layers 2-4 took 2.3-3.9 ms against 2.3 in play, where
they are baked) and neither was `pick` (under 0.1 ms); the cost was the overlay: (1) the push lines
searched every line's way and every post's rail point again each frame - 8.8 ms, now kept while the
rail network is the same (`RailMemo`, a hash of its points and links), 0.5 ms; (2) every character of
a text locked the back and the depth buffer for itself (`SoftwareLock`), and with dgVoodoo a lock after
Direct3D drawing reads the picture back - 190-310 locks a frame, 12-25 ms in full screen; now one lock
a text, one for all the status lines, the mines' labels after their squares under one lock, the rows
above the bar in three passes (strips, Direct3D, software) - 17-23 locks; (3) the arrows' triangles
were a FillRect a row of pixels, ~3000 calls a frame - now one fan each (`fill_triangle`), and the
heights' contours one list of triangles (`FillBatch`); (4) `track_cells` (the Ground height tool's
brush) is kept for the same rails. Now: 60 fps at 1024 x 768 with ~8 ms to spare, and at 1920 x 1080
in full screen 58-60 fps with Select, Paint and Ground height (0-1.5 ms to spare). What is left is the
locks themselves, ~8 ms at 1920 x 1080: the engine's own three and the overlay's mines' labels, bar,
status lines and rows, each a sync with the GPU of 1-2 ms there; fewer would need the overlay's
software pictures drawn together, which changes what is drawn over what.
A stroke of the ground's brushes (Paint, Water, the Track tool's PAINT BED, Ground height) writes a line of its own to
`LocoFix.log` in test mode, or when its frames took over 20 ms on average (`stroke_timing_end`): its steps, frames
and fps, the frames' median and worst time from one frame's start to the next (`frame med ... max ...`, since
2026-12-03), the relief's, the textures' and the brush's own time, and a frame's parts. `test_game.ps1`'s step
`g<x>:<y>-<x>:<y>:<ms>[:<period>[:<l|r|n>[:<every>]]]` waves the cursor back and forth between two points with a
button held (n: none), a move every 8 ms as a 125 Hz mouse sends them - or, `<every>` 0, a fixed number of moves on
a fixed path, the same in every run (a byte comparison of what a fast stroke saves).

Measured again on 2026-11-11 (issue #9: "FPS drops from 70 to 22 upon opening ESC menu"; the to-do's 56-58 fps
on The Factory at 1920 x 1080). The Menu panel cost 11.5-12 ms a frame at 1024 x 768 on POLIGON (0.13 without
it; still 60 fps there, with 0.5-1.6 ms to spare): timed inside `draw_menu`, the device's and the picture's
pictures 1 ms, the lamps 1.4, its fifteen texts 10 ms - each text a lock of its own after Direct3D drawing, a
sync each, more costly on a bigger screen. A panel's texts are now queued while it is drawn and written after
its pictures under one lock (`edit_texts_begin` / `edit_texts_flush` / `edit_texts_end` of `editor_edit.cpp`,
around `panel_draw`; the Arrivals and factory panels flush before their click-and-hold strip, which comes over
their rows): the Menu 2.1-2.4 ms, Help 2.1-2.3 ms, the same picture. The Factory at 1920 x 1080 in a window
(the profiler's lines): Select 53-55 fps, Track 45-53, the Menu open 52; of its ~18.5 ms the engine's parts
(sprites 2.6, Direct3D 1.2, the rest of the scene 6 ms) and our software passes - the mines' labels 2.9 ms (a
lock of their own right before the status lines took theirs), the bar 2.3, the status lines 1.9. The mines'
labels and hidden pictures are now drawn in the status lines' lock (`draw_mine_labels`; their squares stay
where they were), so they come over what is drawn between - the push lines' arrows, the tool, the bar -,
which only matters for a mine under the bar - there the label's characters and a hidden mine's picture that
fall on the bar or the rows are left out (`draw_mine_labels`, the review of 2026-11-11: they came out over the
strip; checked with a mine on POLIGON's track under the strip, its label over the strip before, covered
now): Select 59-60 fps with 3-3.7 ms to spare, Track 59-60, the Menu
open 57.5-60 in that run - but the frame had no time to spare with it (wait 0-0.7 ms), and the control
session's run of the same build with the game-picture commits measured 49-53 fps with the Menu (ed-panels
4.26 ms, 16 locks), as did one of two runs of mine. The 16 locks: the music player's four texts (8, cheap - no
Direct3D between them), the queued texts (2), and the device (466), the picture (484) and the start button
(477), software sprites (layers 2-4) that locked for themselves after Direct3D drawing - a sync each. Those
go into the same queue now, in call order (`edit_draw_picture`), with a flush after the panel's background
(`draw_frame`, so the lamps and icons Direct3D draws come over it) and one at the end: 12 locks, 2 syncs.
Measured back to back on The Factory, 1920 x 1080 in a window, 14 s Select then 14 s Menu, two pairs: before
57.2-59.9 and 49.3-50.4 fps with the Menu (ed-panels 3.6-4.8 ms, max 5.2-7.1, wait 0), after 59.8-60.2 in both
(3.6-3.7 ms, max 4.2-4.7, wait 0.1-0.7 ms); Select 60 in all; Help, the Arrivals panel and the palette drawn as
before. Not measured in full screen (the automatic tests do not switch the mode); the bar's own lock is
needed for its plates, which are software pictures. The track's joints of issue #7 (the Track tool's marks,
the preview's dot, snap, Check the track's ring) are Direct3D triangles in the regions' batch and their
answers are kept while the rails are the same: see editor-objects.md "What the joints cost a frame".

**The overlay's pixels kept from frame to frame** (changes.md 482; issue #9 again: the reporter's 2560 x 1440 full
screen). After the texts' queue the Menu and Help panels still cost 6-7 and 9-10 ms a frame at 1024 x 768 in the test
rig's box and 14-16 ms at 1920 x 1080 on an Intel Iris Xe laptop (both drawing layers): not locks any more but fix 61's
own work for the panel's big software pictures - the device (466) and the picture (484 / 486) drawn twice into the
passes (`draw2`), the passes read for what was drawn (`collect`), the box and the blocks' mask written, the passes
filled again (`clear`), then the Blts of the 16-bit cut and the pixels (`cut`, `back`, `key`). Help costs as much as
the Menu; any panel or plate of big software pictures would. The cache, `overlay_cache.cpp` (`soft_overlay::Cache`,
one per `soft_overlay::Overlay`, owned by it as its passes are), takes out the part that is the same from one frame to
the next:
- What is kept: for each run of software pictures put on the picture at once (a "batch": what one `soft::flush` puts),
  the list of its calls and what the run made of them - the box of the pixels drawn with their values (the box's
  surface, its key), the mask of the 2 x 2 blocks, the depth every drawn pixel left in the depth buffer, and how far
  the run moved the drawing's random numbers. Nothing of the picture under it: `cut`, `back` and `key` read and write
  the back buffer as it is this frame and are done every frame, hit or not. A batch is kept the second time the same
  calls come (a ring of the last 256 call lists' hashes, no memory taken a frame): one that changes every frame - a lamp
  pulsing under the mouse, the status line under a moving cursor - is drawn as before and never takes the overlay's
  surfaces for nothing. With more than 256 different batches a frame the ring turns over before a batch comes again:
  none is kept and each is drawn as before (no surface is taken for it, nothing thrashes but the ring's numbers).
- The key: the calls themselves, compared in full one by one as they come (not a hash alone): the VID's address, the
  frame, x, y, z, the VID's flags as drawn (the bar's hidden tiles are shown for their call), the army and the colour
  shift `army_colours.cpp` gives the picture, the camera (the stand-in is made at x + camera and drawn at its place -
  camera), the drawing's clip rectangle; per batch the light (Graphics' gamma) and the world's loading flag; and at
  the batch's end a hash of every byte SpriteVid_Draw reads for its pixels besides the call: per VID its palettes
  (all four armies' when it has them), `armyGamma`, where its frames' offsets and data are and how big, its size and
  image flags; per frame drawn that frame's bytes (from its offset to the next frame's start). Any difference is a
  miss. No timer, no "assumed unchanged" - a picture rewritten in place at the same address is seen by its bytes.
  What is made or changed at run time and how it reaches the key: the palettes painted by the light (the time of day),
  a kind's colour (461, the GAMMA rows) and the bar's side colour - the palettes' hash; the interface's bigger copies
  and the shadow fonts are made when the game is assembled, and the mods' icons when it starts (other VIDs, another
  address); a mirrored picture (mirrored.cpp) swaps a VID's frames only for a marked world object, never for
  Graphics_DrawVid's stand-in; the minimap's picture and points are put by minimap.cpp's own way, not `soft::draw`.
- What a batch may hold: only the kinds fix 61 draws twice (`soft::twice`), and only VIDs whose drawing does nothing
  but the picture: not those placed at random (VID flag 0x100), on the ground (0x200), raising the ground (8), in the
  map's hash (0x40, units), hidden by army (0x20000), bobbing with the game's time (0x10000), linked (a link object
  is made), with a birth's children or sound. Such a call ends the batch's chance: it is drawn and the batch is not
  kept.
- The depth buffer. The software pictures test `depth <= theirs` and write theirs (SpriteVid_Draw, flags without 8 or
  6), so what a run draws depends on the scene's depth under it. A run is now drawn against a depth of our own filled
  with 0 (a third screen-sized memory, refilled in the box only, as the passes), so every pixel of every picture
  shows unless one of the run's own covers it: its pixels are then the run's alone. They are the engine's pixels when
  no scene depth under them is above the run's lowest depth - checked over the drawn pixels at every put, miss or
  hit. The interface is drawn at 1900 + its step, but a run behind the scene's depth was seen: in 17 of the rig's
  runs with the cache on (LocoFix.log: "a batch of N pictures behind the scene's depth", told once a game); the one
  looked at, in sandbox: the editor's bar at 1024 x 768 - 45 pictures, the bar's base VID 450 x34, VID 8 x10 and the slot frame
  VID 456, z 1900-1904, box 0,677-1024,768. At 210 of its pixels the scene's depth was 16248 against the run's
  lowest 16224: something drawn before it at z 1903, three steps above the base, first at 160,720, left of the
  base (by its place most likely one of the bar's side tiles; not confirmed pixel by pixel). How often a game
  meets it is not counted. Such a run is drawn again against the real depth, as before, and not kept: every
  picture of it goes through Graphics_DrawVid four times that frame (fix 61's two passes against our depth, then
  two against the scene's), against the engine's one. What else the pictures that cannot be kept do in the extra
  draws (a link object's stand-in made and freed again) is not settled; fix 61 already drew them twice. The depths the run wrote are written into the real depth
  buffer over its pixels, as the engine's drawing leaves them.
- A hit: every call of the batch matched one kept batch's, in order and in number. The calls are not drawn; for each,
  what drawing it does besides the pixels is done: the render states Graphics_DrawVid sets for layers 2-4 (cached by
  the engine), the VID's `lastCreateTime`, the test mode's census of VIDs drawn; the drawing's random numbers moved
  as the run moved them (draw_random.cpp: the same number of steps). Then the kept box and mask go up through the
  same Blts. A miss after some calls matched draws those calls first, with their kept state, then goes on as before.
- Memory: the depth of our own is a screen of 16-bit values (4 MB at 1920 x 1080, 7.4 MB at 2560 x 1440) next to the
  two passes; a kept batch holds its calls (60 bytes each), its box and its mask (system-memory surfaces, as the
  boxes fix 60 keeps) and its depths (2 bytes a pixel of its box).
- When it is let go: a kept batch not met while its overlay was drawn (one `soft::Window`, the overlay's part of a
  frame) is freed at that part's end - a panel's batches the frame after it closes; all of them when the
  overlay's size changes (the window, the game's resolution, a zoom's second size), a surface of theirs is lost
  (a lost box is a miss and the batch is made again; Alt+Tab in full screen would do it, but see "Where it runs"), the editor is left or the level
  released. The language does not change while the game runs. The interface's size, the palettes and the time of
  day's light come through the key (another VID, another palette's hash, another light).
- Writes that are not a picture's. Inside a SoftwareLock on the overlay `backBufferBits` is its first pass, and code
  that writes pixels into it directly - the minimap's points (minimap.cpp `put_points`, the engine's
  Graphics_PutPoint) - wrote into the pass; fix 61 put them with the batch. A hit draws nothing, so such pixels would
  be left out. Now the minimap puts what the overlay drew so far first (`edit_soft_unlock`, as the engine's unlock
  would) and its points go their own way after it, in the same order. Any other such write is seen: a picture drawn
  twice writes the same offsets and values into both passes, a direct write only into the first - a batch whose
  first pass has a page or a pixel the second has not is never kept, and a batch about to be put from the cache whose
  passes were written at all is drawn as before. (Not seen: a white pixel, 0xFFFF, written that way into a page the
  batch drew in and on a pixel it did not draw - none is known; the test's check below would show it.)
- The test's check: `LOCOFIX_TEST_OVERLAY_CACHE=check` keeps and puts as usual, and on every hit also draws the
  batch as before and compares the box, every pixel, the depths and the random numbers' steps with the kept ones
  (`CHECK FAILED` in LocoFix.log with the first difference; the count of hits compared every 500 and at the end).
  It compares the cache with itself - a hit against the same batch drawn the cache's way - and not with the picture
  as it was before the cache: it did not see the fault below, which only screenshots with the cache off and on
  showed. The proof of a change here is those screenshots, the check only a help.
- The engine's back after a flush. `soft::flush` gave the engine its own back (`backBufferBits` 0) before the cache's
  part of it, which may still draw the batch's waiting pictures (a miss, a batch behind the scene's depth, the
  check) - and `draw_twice` leaves `backBufferBits` on our pass. Right after the minimap's frame (its batch of one
  picture) the minimap's points then found the back "locked", took the engine's way and went into our pass, to be
  put later with another batch, under the frame's rail points in the wrong order: the signals' and the selected
  track's dots under grey rail points (seen on the laptop and in the box, whenever that batch missed - every frame in
  the check, after the time of day changed, under load). The flush now gives the engine its back after its work,
  and `draw_twice` sets the pass's pitch itself (a flush had set the back buffer's).
- The proof against the picture before the cache: the same 39 screenshots with the cache off twice and on once, the
  clock held and moving, on the laptop (Intel Iris Xe) under LocoFixDraw and dgVoodoo and in the test rig's box (RTX
  4070 Ti SUPER); where the two runs without it differ from each other is the runs' own noise. What differs with the
  cache from both of them, away from that noise, is all of something with its own clock: the Menu's lamps and the
  text cursor (GetTickCount, which the test's held clock does not hold), the hint under the cursor (the mouse's wave
  moves in real time), the lamps' glow on the map (a moving clock) and 4 pixels of the map's corner line that differ
  between runs without the cache too. The minimap the same in every shot.
- An editor round on l07 (zoom in and out by the wheel, Mission settings, delete and undo, the level run and back): with
  the cache the view after the zoom stood a pixel or less elsewhere, the overlay's lines and marks a pixel off. The
  cache is not the cause: the zoom's glide (zoom.cpp, show_zoom) puts the camera at every frame from the cursor in whole
  pixels, so where it ends depends on how many frames the 220 ms glide had and when - the cache changes the frames'
  timing. With the glide off (the test key's ZoomGlide=0) the runs with and without the cache are the same but for the
  things with their own clock (the turning crate, the hint under the moving cursor).
- One mechanism: every software picture of the editor's overlay goes through `soft::draw` (the panels, the bar's
  plates and keys, the status lines, the rows' and the plates' texts, the hint, the mines' labels), so all of them
  use it; the messages of layer 10 (fix 59, in play) draw real objects of the world and do not.
- Where it runs: only in a game started in editor mode (`--editor`: `install_editor_edit` hooks Graphics_DrawScene
  there alone), and there only while the editor holds the level (`soft::Window(held)`): not over a level run from the
  editor (its SAVED notice is drawn as before), never in play from the menu, a mission or a match. Not in full screen
  either (Graphics.flags 0x80, read in `soft::Window`): the test rig's runs are hidden, so their Alt+Tab never loses
  the screen, and losing and restoring the surfaces with batches kept has not been seen in a run yet; full screen draws
  as before until it has.
- The random numbers moved on a hit are the drawing's own generator (draw_random.cpp's `g_state`, seeded at each level
  load), never the simulation's `holdrand`: nothing is kept unless Graphics_DrawVid runs on the drawing's state
  (`draw_random_own`: not under the test's engine way, LOCOFIX_TEST_DRAW_RANDOM=0 or command 40070, nor without its
  hook).
- The switch: `LOCOFIX_TEST_OVERLAY_CACHE=0` in test mode, read once at the start, draws as before (kept, to compare
  the two ways); the profiler's `in puts` gets `cache` (the hits' own work) and the `puts` line the hits and misses.
- In full screen it is switched on only by the same test switch, `LOCOFIX_TEST_OVERLAY_CACHE=full` (or `full-check`),
  in test mode; there is no player's setting for it. Off by default in full screen: one close hang was seen once in
  18 runs and not explained (the game did not end after WM_CLOSE, at 85 % of a core; 16 runs after it, with the
  probe of test_game.ps1 `-HangProbe` ready, closed in 0.7-4.8 s).
**A picture of the whole map** (`map_picture.cpp`, `editor_edit.cpp` `DrawScene_editor`; the Menu's SAVE A MAP
PICTURE, command 40081 - not 4006x, which test.cpp's measuring commands take). The map, `grid_width() * 8` x
`grid_height() * 8` px, is cut into tiles of the view's size less 32 px on every side (the scene's last rows at the
view's edge are drawn otherwise: mission 13 showed a red band 5 px high at each tile's bottom). Each frame
`map_picture_before` sets the camera (SetPosition 0x41c680) to one tile, the game draws the scene with the cursor's
chain hidden (`zoom_draw_filter` asks `map_picture_hides`) and nothing of the interface, and `map_picture_after`
reads the back buffer (DDLOCK_READONLY) into a band of one tile row, written by WIC row by row. Then the view is put
back exactly: the camera, the bound objects and the cursor (Object_MoveTo 0x446640) and the camera's sums. Nothing of
the map is written, so no step of the history and the unsaved flag is untouched; `edit_reset` and running the level
cancel a picture being made. Measured in the test rig (1024 x 768 window): mission 13, 3072 x 2304, 16 tiles in 0.5 s
(9 tiles of 1221 x 899 under a zoom); a 1536 x 1024 map 4 tiles in 0.17 s; memory 1-2 MB more during it, none after.
The editor's largest map (4096 x 3072) needs a band under 13 MB at 1920 x 1080 and about 1 s. GUIDE's picture of the
Menu (`img/editor-menu-en.jpg`) shows it without the new row.
The file: the map's preview, `maps\<name>\<name>.png` beside its `.map` (written as `.png.part` and moved over the one before with `MoveFileExW` once whole; a failure deletes only the `.part`); a map with no folder yet (never saved) to `Screens\<map>-<date> <time>.png` (the maintainer, 2026-12-19).
