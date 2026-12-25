# Editor mode: mission, arrivals, orders, factories, AI

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

**Mission settings and push lines** (`src/LocoFix/editor_mission.cpp`, the Push line tool of
`editor_edit.cpp`). A mission is its map and its script, and the editor keeps what it manages
in two marked blocks of the script (`<map>.lgc`), which it writes anew whenever the map is
saved - the rest of the file, the mission's own code, stays as it is:

- `// <editor>` ... `// </editor>` before `#include "maps\script\header.lgc"`: the settings the
  scripts of `maps\script\` read (MAP_RULES.md 8) - `CUSTOM_MAP`, `MONEY`, the time of day
  (`START_DAYNIGHT`), `RAIN`, lightning (`NUKE`), the text files (`OBJECTIVES_FILE`, `WIN_FILE`,
  `LOOSE_FILE`, `BRIEF_LIST`, `BRIEF_HEADER`, `HISCORES_FILE`), the player's reinforcement
  (`PLAYER_REINFORCEMENT`, `player_reinforcement_train[]`), the enemy (`LIMIT_ATACKERS`, the
  patrol points `ATA_PATROLn_X1` ... `_Y2`, `start_trains*[]`, `level_queue_*[]`) and the other
  settings of the template (music, weather, the gammas, the AI timings) as they were read; a
  `// title:` line keeps the map's title for the custom maps page - for a custom map, like
  `BRIEF_HEADER`, its name in capitals, written so on every save (`formats.md` "Map files"),
- `// <editor main>` ... `// </editor main>` in `main()`'s `iff(1)` block: the `SetPushLine`
  calls.

File > Mission settings... (or the gear of the bar's strip) shows them - in a window of the editor's own since v0.2.14
("The window's pages" below), until then in a Windows dialog -
the title on the custom maps page and the briefing's header (read-only for a custom map and the new
map without a name: they are the map's name, which Rename changes; editable for POLIGON, the
template and the campaign), money at the start (`SetMoney(0, MONEY)`
of `initdefault.lgc`), the time of day at the start (`START_DAYNIGHT` 1-4: day, evening, night,
morning; `daynight.lgc` then goes on, 5 minutes each, or as the block's `TIME1`-`TIME4` and `TIME_CHANGE` say -
"The length of a day"), the weather (`RAIN_TYPE`: rain, snow, clouds,
storm clouds, meteorites - `environmenttact.lgc` makes the last three) and how often (`RAIN`: 0
never, 1 now and then - it comes and goes, about half a minute each -, 2 all the time;
`daynight.lgc`'s own comment has 1 and 2 the other way round, its code does this), lightning
(`NUKE`: a flash and its sound at random in a clear sky, with rain only while it rains, never with
the other weathers), the fliers over the map (since v0.2.12, FLIERS OVER THE MAP: none or the kind - 268
the dragon-fly of missions 2, 3, 4, 8, 9, 416 the bird of 12-14 and 20, 422 the winter hornet of 16-19, by
the game's names - and how many, 0-50: `MUXI` and `MUXI_NVID` as the missions have them; `environmenttact.lgc`
calls `Muxi()` of `civil.lgc`, which brings one more in from beyond a random map edge in army 2 while fewer
are there; none writes `MUXI 0` and keeps the kind; test file keys `flies:` (the VID, 0 none) and
`flies_count:`; 268 and 422 are in the palette's units beside 416 now; checked on a POLIGON copy: 422 x 7
written, 5 hornets at 5 s, 7 from 10 s on), the level's music - none, one file or a list of
up to 30 played in turn (MUSIC, PLAYED IN TURN: the list, a drop-down of the files of the game's
`music\` folder but the menu's `musicmenu.ogg` - `mission_music_files` -, Add (after the file chosen in
the list, or at its end), Remove, Up, Down; `mus00` is the victory's, `menuend.lgc`). The standard scripts
play `music0` when the level starts (`initdefault.lgc`) and, each time one ends (`IsPlayMusic` 0,
`gametact.lgc`), `music1` and `music0` by turns - the missions pair two files, l05 `mus07` / `mus08`. The
editor's block keeps them as they are and makes both the next file of the list: `#define MUSIC_FILES n`,
`MUSIC_FILE0` ... (`"music\\mus05.ogg"`), `#define music0 MissionMusic()` and the same `music1`, and a
function `MissionMusic()` in the block that steps `music_turn` round the list and returns its file, or
`""` with none (`music_of` reads it back, `settings_block` writes it). With none `PlayMusicFile("", 0)`
fades out what plays and loads nothing - the engine's sound update (0x444950) loads a file only for a
name that is not empty -, so the level is silent; one file starts again each time it ends (with loop 0
`Sound_LoadWave` keeps no name, so the engine does not restart it by itself; the same name again reuses
the open stream, without a new "open" line in the log). A script without `MUSIC_FILES` - every map made
before 2026-11-05, the campaign's, the template's - is read as the list of its `music0` and `music1`
(the template's mus08 / mus07 when it has neither), and its next save writes the list. The test file's
key is `music` (the files separated by commas; empty: none). Checked in the game (test mode's
`LocoFix.log`, which names every file opened, and the music's state logged when a run ends - "the run ends
- its music ..."): POLIGON's dialog showing mus08, mus07; three files (two 3 s test files and mus00)
saved and run: opened in turn twice round in 20 s; none: nothing opened, the editor's own music faded out
and the run ended with "none, not playing"; one 3 s file: "playing" again at 15 s; the list's buttons
driven in the open dialog (mus00 up, mus05 added after it, the first removed, Down greyed on the last),
OK, saved - `MUSIC_FILE0` mus00, mus05, the test file -, the dialog read back the same), the reinforcement
waves and their train (VIDs), the enemy trains attacking at once,
the enemy's trains at the start (a line each: its type - `light_gun`, `medium_mortair`, ... the
`ATT_` names of `TrainsTactDeclares.lgc` - and the point it starts at, or two rail points it
patrols between, screen coordinates), the trains its factory builds later (the time, the type and
optionally the patrol), the objectives, the win and the loss texts and the briefing's pages (a
line `---` starts the next page; the dialog shows the texts the game shows - the pack's copy of a
file when it has one). A save writes the texts into the map's folder (or the pack's copy of a file, see the sandbox below) in capitals, in the pack's code page,
at most 44 characters a line (broken between words), CRLF: `objectives.txt`, `win.txt`,
`loose.txt`, the pages `brief.txt`, `brief2.txt` ... and `brief.lst`. The dialog had rain as a
check box that wrote `RAIN 1` - a campaign map's `RAIN 2` became 1 when it was saved under a new
name - and dropped `RAIN_TYPE`, so a map with snow got rain; its labels were cut short in some
packs. Now each setting has a row with its label in full words, the map's settings on the right of the trains'
rows (which stay as they were). Checked in play: money 12345, night, snow all the time and a new
objectives text set, saved and played - $12345 in the state bar, the night's gamma, the snow
falling all the time, the objectives line at the start. The dialog as it is now, filled in on
POLIGON saved under three names and each played (Polish, English, Polish): money 7777, night, rain
all the time, lightning, a title and header, objectives, win, loss and a two-page briefing with
Polish letters - $7777, the night, the rain, flashes about every 20 s, "CEL: ZNISZCZ WROGA ŻÓŁTY",
the header (in ASCII capitals, as written) over the briefing's first page in the Esc menu, the
win's text on the victory screen; money 4321, morning, snow now and then, no lightning - the
morning's light, the snow, no flash in a minute, the second briefing page (the right arrow), the
loss's text on the defeat screen; money 100, evening, meteorites all the time, lightning ticked -
the meteorites, no flash (lightning comes only in a clear sky or the rain). A map saved as
`maps\<name>\<name>.map` shows on the WLASNE MAPY page with the title of its script ("Map files";
before, the editor added a line to `maps\custom.lst` and `build.py` merged the repository's list with
the lines the editor had added - a folder renamed or deleted by hand left its line behind). A new map
(no script of its name yet) gets the script of the map it was saved from when that one has the
blocks, otherwise the template's (`maps\template\template.lgc`, made by `map_tool.py new
--script`: a whole mission like the sandbox - `CUSTOM_MAP`, the texts, the reinforcement, the
win when the enemy had units and has none left, the loss when the player had units and has
neither units nor a factory, and `MAP_WIN_TEST`, which destroys the enemy at 20 s to check the
end). A map saved from the template does not keep its name: a title or a briefing header "TEMPLATE"
(the template's own - the Esc menu's first page showed it in a map played from the editor) becomes
the map's folder name in capitals (`mission_save`; checked: the template saved as `maps\tpltest\` has
"TPLTEST" in its script and on the custom maps page). A script without the blocks (the campaign) is not changed: its settings and
its push lines are read and shown, read-only, and saved under a new name the map becomes an
editor mission with them.

The sandbox (POLIGON) is an editor mission too: its script has both blocks, written as File > Save
writes them (the order of the settings, `int start_trains[]={ATT_LIGHT_GUN,ATT_LIGHT_MORTAIR,-1};`,
the bare `SetPushLine` calls), so a save gives the same script back (checked by repeating the
parse and the write of `editor_mission.cpp` on the file). What the editor does not manage stays
outside the blocks: the mission's own car lists of the train types (`int this_train0[]` ... - they
come before the block, as `TrainsTactDeclares.lgc` takes them only when they are declared before
it), the comments of the push lines (above the `// <editor main>` marker), the tests
(`SANDBOX_DRIVE_TEST` takes the start trains out of the lists in `iff(1)`, before `TrainsTact()`
first reads them, instead of an `#ifdef` inside the block, which a save would lose) and its own
win and loss. Its texts had lines of 45-47 characters, which a save would have broken; they are
broken at the sentence. A save keeps the briefing's high scores page (`hiscores.txt`, last in
`brief.lst`, as the sandbox and the campaign have it) when the list had it and the folder has the
page, and writes a text the language pack has a copy of (SANDBOX's,
`lang\<code>\maps\SANDBOX\`) into that copy - the game reads it instead of the root's, so an edit
written to the root never showed.

**The window's pages** (v0.2.14, the maintainer's choice of 2026-11-30, "proposal C"; `editor_mission_panel.cpp`, the
model `mission_values` / `mission_change` in `editor_mission.cpp`). The dialog had grown to about 30 rows on one crowded
page, and a Windows dialog cannot let the map be clicked: Mission settings is now a window of the editor's own, one of
editor_panel.cpp's panels like the Arrivals panel - the menu device with its seven sockets (Mission settings' own lit,
a click on it does nothing; Help opens page 9), the menu page (VID 484), the menu font. Its pages - MISSION (title,
header, objectives, win, loss), BRIEFING, PLAYER (side, money, the arrivals or the authors' reinforcement and its train),
ENEMY (the start trains, the factory's plan, the attackers at once), WORLD (time of day, each lasts, change of light,
weather, how often, lightning, fliers), WATER (the rising water), MUSIC and SCRIPT - are a list down the left as the palette's groups (`MissionPage...`
keys; the chosen one lit and underlined, Up / Down or the wheel over the list turn them), "n / N" on the strip, and the
chosen page's rows on the right in two columns - the labels, and what each row offers in a column of its own ("The two
columns and the parts" below) - the player's side with a square of its colour; numbers as `[-] n [+]`: a click on - / + moves by the row's `step`, with Shift by 1 - the smallest unit, as Shift is
the finer step in every panel (changes.md 589, the maintainer 2026-12-22; until then Shift was the big step here: MONEY
50 / 500, WAVES 1 / 5, the water's times 5 / 30 s, while the object's, Arrivals' and factory's panels had it the other
way) - MONEY and START MONEY 10, the water's times 1 s, WITHIN 5 px, the PvP AFTER 10 s, the rest 1; a click on n types
it (`number_input`, the NumberInput of 479: Enter takes it as one step of the history, out of the row's range held to
it with the message), and the PvP icons' corners open their unit's AT MOST / AFTER input instead of stepping (+1 / +30
s, with Shift the other way, before 589). The guides
say it in the window's part; held 0.4 s they step every 70 ms,
the whole hold one step of the history); the title, header and the water's warning typed in the window (a click, the
keys, Enter or a click elsewhere keeps it, Esc leaves it; not editable where they are the map's name); the four long
texts as their first lines and EDIT..., a small Windows box over the game (`text_box`: the prototype's green colours -
`WM_CTLCOLOR...`, owner-drawn OK / Cancel -, the text an Edit 1001 so test step `O` can drive it; OK writes it back as
one step, Cancel leaves it). The start trains are a list of three a page (name and `[X]`; `[TEMPLATE...]` - the authors'
templates -, `[FIGHTS]` / `[PATROLS]`; the point and `[PICK]`): `+ NEW` and `PICK` let the window step aside and take a
rail point on the map as the Arrivals panel's PICK does (`edit_pick_mission`, `mission_panel_point`; PATROLS picks the
patrol's other end; the right button or Esc come back without one). The music: a row a file with `[^] [V] [X]`, a click on
a file chooses it, `+ ADD...` a page of the music folder's files - a click adds one after the chosen. Every change goes
through `mission_change`, which fills the old dialog's boxes (`current_fields`), puts the new values in and reads them
with `apply_fields` - the same reading, ranges and messages as the dialog's OK and the test file (step M, whose keys are
unchanged) -: a value it refuses changes nothing, the window turns to the page the message is about (by the English
message's start) and shows it above the title, the status line in full, `LocoFix.log` "mission window: refused - ...".
There is no OK: each change is one step of the editor's history (`edit_commit_settings`: the whole Mission and the
script choice before and after, `mission_settings_state`; Undo, Ctrl+Z and the Undo socket take it back, and the
armies' colours follow the side), and BACK TO THE MAP, Esc or the right button close the window - closing lays the
rising water's sheet when the water changed while it was open (`edit_flood_sheet`, a step of its own, as the dialog's OK
did; also before a PICK lets the window step aside). Typing finds the settings (the search; the palette's field under
the window and its magnifier VID 947 in the round socket, drawn by the window itself): the settings whose label or
choices - and the old dialog's longer label - have every word typed at a word's start, in the pack's language or in
English, any case, with or without accents (`FoldStringW`, Polish l with stroke as l), the
ones whose label has them first, in the pages' order; they are listed with their pages in place of the page, Up / Down
choose, Enter or a click goes to the page with the setting's label lit and underlined (until the next click), Esc or the
right button clear the search. A save writes the script and texts exactly as before: the window only changes what the
dialog's OK changed. The prototype's Windows dialog in pages (`mission_dialog`) is gone - nothing needs it; File >
Mission settings, the Menu panel's row, the bar's gear and the socket open the window. Test mode: the window's rows are
recorded as the Arrivals panel's (`mission_panel_rows`; steps H, G and T read and click them). Checked in the test rig
(POLIGON, 1024 x 768 and the editor interface twice as big at 1920 x 1080, Polish and English; German and Hungarian
pages for the labels' fit): every page; a long text edited in its box; a start train's point and its patrol's other
end picked on the map; a music file added, moved up and the move undone by the Undo socket; the water's end level
lowered to its start - refused with the old message on the WATER page; money held on `[+]` - 300 to 1050 in one step;
"deszcz" / "rain" found on WORLD and WATER, Enter to WEATHER lit, "qqq" NOTHING FOUND; a map saved after settings
made in the window and the same settings given to the prototype's dialog (step M and its OK) saved: the same `.lgc`,
texts and briefing byte for byte (the `.map` differs between any two runs in the objects' animation state); step M
on the new build saves the same `.lgc` too. The 20 missions were not run (nothing they play changed).

**The two columns and the parts** (2026-12-03, the maintainer's wish of that day: he framed the labels' and the
choices' columns of the WORLD page and asked that they hold; `editor_mission_panel.cpp` "drawing a row", `PanelRows`'
`quiet` and `kind`). Every page of Mission settings has two columns: the labels from the column after the page list,
and from the values' column - one place a page, after its longest label of up to 16 characters in the language shown
(`label_column`, the same rule on every page; a longer label has its values on the next line) - what each row offers,
up to the frame's inside (`right_x`). A row's choices that do not fit go on in the next line at the values' column,
never back under the labels (`place`, `choice`): the player's sides with their colour squares (now clickable too), the
weathers, the fliers, the liquids' pictures (as many a line as fit), the numbers' `[-] n [+]` as one piece. A choice
wider than the whole values' column - a long word of a pack - gets a line of its own and ends at the right edge,
starting as far left as it needs (the label's line only when it leaves the label free); the test log calls it
"wide" - none is, in the six packs at 1024 x 768, 1920 x 1080 and the interface twice as big. A text longer than the
column - a car's name, a typed line, the script page's note - is wrapped at its spaces into lines of the column, a
typed line's lines each clickable (`wrapped`). The long texts' previews (objectives, win, loss, the briefing's first
page) are in the values' column too, wrapped there, as many lines as the row had (the briefing down to the last line),
the last ending with ".." when there is more - an excerpt; EDIT... shows it whole. Lists stay blocks across both
columns, indented under their first line: the start trains (each train's second and third lines one character in, so
TEMPLATE... FIGHTS PATROLS fit on a line), the music files, the search's finds, the sub-pages. A row of no values
(F IN THE EDITOR: ITS PREVIEW) is a note across both columns. More lines mean that a page may not fit between the
window's top and last line: the page is first drawn quietly (`measure`: `PanelRows::quiet` - nothing drawn, clickable
or recorded) to learn where each row starts and ends (a row: a label and what goes under it, or a start train; never
split), and the rows that do not fit go on to the page's next part, its last line `[<] n / m [>]`. The strip counts
the parts of every page ("6 / 11"); Up / Down and the wheel go through the parts and on to the next page, PgUp / PgDn
and Left / Right through the parts first (then the start trains' own pages), a click on a page in the list to its first
part, and the search to the part that has the setting it found. BRIEFING and MUSIC lay themselves out as before (the
briefing's lines down to the last line, the music list's own pages). With the rising water, fliers, a car to bring
and four start trains set, the window has 11 parts in English, Polish, German and Russian (WORLD and WATER two each;
Polish 12 while the list shows its first three start trains, whose third line wraps) and 10 in Czech and Hungarian,
whose shorter weather words keep WORLD on one; on the bare sandbox 10 in English, Polish and German (WORLD two) and 9
in Czech, Hungarian and Russian - 9 everywhere before (changes.md 155). Test mode: each text and choice is recorded with its kind - label, value, wide, list, note, pager, page,
strip, search - and step H also logs the window's columns (`mission_panel_layout`: the page list's left edge, the
labels', the values', the right edge, the rows' top and bottom, page and part), which `check_columns.py` of the round's
notes checks for every page: labels at their column, values in theirs, nothing past the right edge or below the last
line, no two boxes overlapping. The Arrivals panel and the factory's share `PanelRows` but not these functions: only
the two new members, off for them, so they draw as before.
**The player's side** (2026-11-29, after SHEN-KA-DOO, which plays the enemy's side by swapping the colours
of armies 0 and 1 in a function of its own; `game/maps/script/armyside.lgc`, `editor_mission.cpp`,
`army_colours.cpp`). The row "Player's side:" of Mission settings (right column, under the fliers) chooses
green - the game's, nothing written - or the colour of another side: red (the enemy's, army 1), yellow (the
neutrals', army 2) or black (the pirates', army 3). The settings' block gets `#define PLAYER_SIDE <n>` (1-3;
read back as the setting; the test file's key `side`, 0-3) and `main()`'s block, after `InitDefault()`, the
three lines `#ifdef SIDE_COLOURS` / `SetPlayerSide(PLAYER_SIDE);` / `#endif`. The player is army 0 in the
engine either way; only colours change. `SetPlayerSide` (ours, `maps\script\armyside.lgc`, included by
`header.lgc` after `SetArmyGamma.lgc` - `game/maps/script/header.lgc.patch` - which also defines
`SIDE_COLOURS`) gives army 0 and the army whose colour the player takes each other's colours - the other two
keep theirs - for everything that means a side: every unit of `SetArmyGamma`'s list, the sharers of their
pictures 61, 64 and 307 (the engine keeps a shared picture's colours since F36; with them the colours hold on
a game without that fix too), VID 95 the way `SetArmyGamma` has it (army 3's shows army 2's colour - on the
yellow side the green the neutrals took), the buildings' flags (175, 770-774), and the state bar's icons
(455), whose look is a state: the normal look (the bar) and the build choice (the factory's list of what it
can build, since change 77 the bar's colour on every side) in the player's colour - red 0xEF4848 (green and blue darkened alike, so the white and grey icons read red;
0xF31F51 made them copper-brown), yellow
0xE7E750 (brighter than the game's queue yellow 0xF4FA4E, so the queue's darker yellow tiles stand apart; the
maintainer's choice), on the black side a dark purple (0x1E450F, a player's idea on the Discord: the icons are white and
grey pictures, so a grey - 0x303030 at first - read as the untinted look of a car that cannot be built, and
the pirates' near-black would hide them; the pirates' units read dark purple-brown); the factory's queue and an empty slot of the list the game's yellow
tiles on every side; a car that cannot be built untinted. Not swapped: the path dots (603, 604), whose colour is
the order (move green, attack red, couple yellow, ram dark) for every side, the civilian robots 72, 73, 77, 78
(the game leaves them untinted for every army, so their sharers 74 and 79 are not set either), the health
bar (by hp) and the mouse tip. What the exe colours itself follows by LocoFix, which reads which colour each
army shows from the colours the locomotive (VID 5) got (`army_side_colour`, `player_side`, `army_shows`):
the minimap's dots (engine.md "The minimap") and the glow of the selected train and of an enemy under the
cursor (engine.md "The state bar": red, gold on the yellow side, grey on the black side; an own object
under the cursor a lighter shade of the player's colour, change 78; a neutral one the game's pale yellow) - for SHEN-KA-DOO's
hand-made swap as well. The held level shows the chosen colours at once (`set_army_gammas`, editor-ground.md
"The armies' colours"); the editor's palette and bar keep the game's icons; the bar's markers of the army placed and of the
player's side and the minimap's dots show the colours (editor-ui.md "The bar's tools and the army placed", "The
bar's upper row and its markers", "The minimap in the editor").

On an editor map army 3 is the pirates, and also the reinforcement's point locomotive at the main line's entry
(VID 5, army 3, sandbox.lgc's and the template's `AddReinforcement`): on the black side it shows the green the
pirates took, as every army-3 unit does; it still only marks the entry. The money crates (VID 169) are army 3
too but their picture is not coloured by army, so no side changes them. The campaign never calls
`SetPlayerSide`: its armies, the crates and the point locomotive look as they always did. The runner's flash
when the player captures a factory or a repair point takes the player's colour too ("Capturing", "The flash by
the side").

A map saved with a side runs on a game without `armyside.lgc` (OpenLocoland 0.2.13 and older): `SIDE_COLOURS`
is not defined there, so the call is skipped and the map plays in the game's colours (the player green). An
unguarded call - what the editor wrote for a few hours on 2026-11-29 - stops such a game when it compiles the
script (`Undeclared identifier`, engine.md "Loading"); a save in the new editor writes the guarded lines.

For more colours later (multiplayer factions, a colour of one's own): the army is a slot, the colour a
property of the slot - `SetPlayerSide` is where a slot's colour is given, and LocoFix's reading of the slots
(`army_side_colour`) knows the game's four colours, keeping the engine's colours for anything else. Checked in
the test rig (a job of the editor's test steps on a copy of POLIGON with a train of armies 1-3, a factory of
armies 2 and 3, a robot and a rocket tower of each army, paratroopers of each army and a change of the light at 14 s), each of the four sides:
set from a settings file and saved twice - the three lines once -, the held level with objects of every army
placed, played (units, flags, the bar and the factory's list, the minimap, the selected train, an enemy and a
neutral under the cursor, the colours after the light changed), then switched green - red - yellow - black and
back several times, saving twice each time - the lines once, none for green; the 20 missions pass.

**The water's depth** (changes.md 71 and 441; `editor_mission.cpp`, `map_water_z` in `editor_edit.cpp`,
`water_depth.cpp`, `game/maps/script/gametact.lgc.patch`). The missions' drowning is `gametact.lgc`'s block `#ifdef
WATER_Z`: once a second every unit with hp (not the VIDs of `WATER_Z_ARRAY`: the original's 250 and 418, and since 452
and 488 what else the originals place in water - the fly nest 265, the mine 86, the detonator 87 and Charybdis's eye
256, mortars 258 and cannons 260; and every mine, a mod's too, by `IsMine`; `water_spared.h`) below `WATER_Z` takes `1 + depth / 3`, and 300 more when
it is over 25 below. Missions 11, 16 and 17 define `WATER_Z` themselves, a few levels under their water's surface on
purpose (l11 tiles at 60 / `WATER_Z` 50, l16 16 / 12, l17 63 / 55), so a unit in shallow water there takes nothing.
The editor writes, when the map has still water and no rising water, `#define WATER_Z` with the level of `map_water_z`
- the highest of its kinds' levels (light, dark and swamp water; each kind's level is its first tile's,
`water_level_of`; not the lava) - and beside it `#define WATER_Z_LOCAL 1` (both on the list of the editor's own
defines, so a map saved again has each once). `WATER_Z` turns the rule on and is what the pumpkins' sowing and other
scripts read; `WATER_Z_LOCAL` makes the rule measure the depth from the water over the unit itself: `GetUnitWaterZ(i1)`
(extern 171, `water_depth.cpp`), the level of the highest light, dark or swamp tile whose square covers the unit's
place, and a unit no tile covers takes nothing. Without it a map with waters at 38 and 63 blew up a train in the
shallow water at 38 at once (the depth counted from 63) and harmed a unit on dry ground lower than 63 anywhere.
Water is water (changes.md 510; the maintainer, 2026-12-22): a 750 region's light water counts as tiles do - its
rectangle on the map (x, y, half its width and height round it, as `World_FindRegionAt` and the editor's water model
take it) at its own level, the higher surface where it and tiles lie over the same place - and `map_water_z` takes its
level too, so a map whose only water is a 750 gets `WATER_Z` and the marker. The missions with a 750 (l01, l05) define
no `WATER_Z`, so nothing changes there; until 510 a unit in a 750 never drowned on an editor map. **What a map maker
sees:** a map saved before keeps what it did until it is saved again; once saved, a unit standing below a 750's level
inside its rectangle drowns in play as in tile water. F (the rising water's preview key) on a map with still water and
no rising water marks in red every unit the water will drown - below the water over its own place, not spared - and the
status line counts them ("water's drowning (F): on - red: N units below the water over them, they drown in play",
`each_drowning`, the same answer as `GetUnitWaterZ` through `water_surface_at`); the save's log line counts them too.
Help page 35 says it in one sentence. Known limit: a 750's picture is tiled in whole 128 px tiles from its corner and
can show up to one tile past its rectangle; a unit standing in that strip stands in water on the screen but does not
drown and is not marked (the rectangle decides, as for `World_FindRegionAt`). The water's panel's TO TILES (changes.md
546) makes such a water tiles over every square its picture shows, the strip with them, and its question counts the
units that will drown there.
Only the editor writes the marker: the missions, hand-written scripts (permafrost, which
keeps l17's `WATER_Z` 55 under its tiles at 63), the rising water (`WATER_Z flood_now_z`) and every editor map saved
before 2026-12-22 keep the whole-map rule, byte for byte the original's line (`#else`), until the map is saved again in
the editor or run from it. The editor still writes the water's surface itself as `WATER_Z`, not some levels under it
as the missions do. Checked in the test rig (2026-12-22): a map with light water at 84 (a train at 76 in it), swamp
water at 110 (a train), dark water at 120 away from all units and swamp water 2 at 66 under a repair point at 70,
saved by the editor before the change and played on both builds - every unit at 70-76 destroyed within 2 s; saved
again after - the locomotive in the shallow water loses 3 hp (1 + 8 / 3) at each of the rule's ticks while it is in it, the train in the deep water
is destroyed at the first second, the buildings on the dry ground at 70 and the repair point over the lower water keep
all their hp.

**Where the view starts** (2026-12-22, change 489, GitHub issue #26 point 7: "the camera starts in the corner";
`editor_mission.cpp`, `editor_mission_panel.cpp` R_VIEW, `editor_edit.cpp` `draw_start_view`, `edit_view_middle`,
`edit_view_to`; help page 58). The row START VIEW on the PLAYER page of Mission settings, under the money: **AS
SAVED** (as before: nothing written, the view opens where the HEAD's camera stood at the save) or **HERE**, the
middle of the editor's view as it is now, clamped to the map; when set, the point's numbers follow, and a click on
them moves the view there (its middle on the point). The settings' block gets `#define START_VIEW_X <x>` /
`#define START_VIEW_Y <y>` (map pixels, the view's middle; the test file's keys `view` 0/1, `view_x`, `view_y`) and
`main()`'s `// <editor main>` block, in its `iff(1)`, the line `SetPosition(START_VIEW_X, START_VIEW_Y);` - the
script's SetPosition takes the view's middle, as the missions' own calls do. So the view is there on the first frame
of Run the level, Play, a start from the game's menu and RESTART MISSION alike, and a map's own code after the block
still wins: POLIGON's `SetPosition(0,1536)` and the missions' own calls stand (the template has none). A match: the
same point for both players (a camera is each machine's own; a point per army is not done). While the window is open
(`mission_panel_shown`) a dashed frame of the view's size, with a cross at its middle and the words START VIEW, marks
that first view on the map, and the same rectangle the editor's minimap (`START_VIEW_COLOUR`); closed, or AS SAVED,
nothing is drawn or looked at. The change is one undo step, like every row. Checked in the test rig on the laptop
(1024x768 English, 1920x1080 Polish): the row, the frame and the minimap's rectangle, HERE, the point's click,
AS SAVED and its undo, the map saved with the two defines and the line, Run the level starting with the view's
middle there (the camera `w` step: 500,300 for the point 1012,684 at 1024x768; at 1920x1080 the point 1388,840 of
mission 3's copy gave 128,300 - the view kept inside the map), and POLIGON with a point, whose own SetPosition
still decides (the run's camera at 0,816). In play (2026-12-22): RESTART MISSION from the Esc menu, after the view
was scrolled away, starts at the point again (500,300); a match of two games on SANDBOX with a point (its own
SetPosition taken out for the test), started through the menu, opened both players at the point, no desync. The
game cannot be saved in play, so there is no load to keep a view for. A map given to the test with `--test-map`
opens at 0,0 whatever it asks: it is the first level of the process, and the Direct3D device made in its frame 0
puts the camera back after Level_Load and the script placed it (mission 11 there: 0,0, after a restart its own
2048,1584) - a player's first level is the menu's scene, so only a load from a running level shows the first view.
The menu's Play list loads it that way (`Load(map)`, as the restart) - the click itself was not tried.

**Rising water** (2026-11-29, a roadmap item of 0.2.14; `editor_mission.cpp` `flood_tact`, `editor_edit.cpp`
"the rising water", Mission settings' row RISING WATER, help page 35). Mission 15's flood is the script's, not the
engine's: `l15.lgc` defines `FLOOD`, `FLOOD_Z1` 21, `FLOOD_Z2` 94, `FLOOD_TIME` 80, `FLOOD_NVID` 204 (light water),
`FLOOD_REGION_NVID` 752, `FLOOD_REGION_Z` 1, `FLOOD_WARNING` 30, `FLOOD_SAVE_X/Y` 1500, 400 and `int flood_now_z`,
and its `main()` runs a loop every 128 ms (`Time1In100`): 80 s of waiting (the rain starts 10 s before the end,
`StartRain`, with `PlaySFX(18)`), then `flood_now_z` rises from 21 to 94 over 80 s - `ChangeZUnit(204, z)` and
`ChangeZUnit(752, z + 1)`, extern 156, `Object_MoveTo` of every object of the VID: its 430 tiles cover the whole
map, so the water comes up wherever the ground's picture is lower -, at the top `StopRain` and at once 80 s back
down, and again for ever. Once a second it damages every unit with hp (not VID 86, 250, 418) under `flood_now_z`:
`1 + depth / 3`, and 300 more 25 levels down, with bubbles (207) and a splash (509) - the rule `gametact.lgc` has for
`WATER_Z`. The AI is `trainstact.lgc`'s `#ifdef FLOOD`: while `flood_now_z - FLOOD_Z1` is 5 or more a train makes
no raid, no repair, no rebuilding, no link and no attack (`ATA_FIGHT` waits); a patrol stops and goes to its first
point (`MoveZ`) once it is more than `FLOOD_WARNING`; any other train under the water drives to `FLOOD_SAVE_X/Y`
(within 100 px at random, `ABT_GOFLOOD`). The rails are not touched: a train on a flooded rail drowns as a unit.

The editor gives a map the same. Mission settings has a row under the texts: **Rising water, as in mission 15**,
the **liquid** (light water 204, dark water 199, swamp 205 and 229, lava 293 - the sheets of the Region tool,
editor-ground.md "Sheets of water and lava": `ChangeZUnit` moves any of them), the **levels** from and to (the
end above the start, 0-400), **rises after** and **for** (s), **then falls and comes again** (l15's cycle: as
long down, then the wait again), **rain with it** (l15's rain and sound from 10 s before the rise to the top)
and a **warning** (a text of the map, `flood.txt`, shown as a message 10 s before it rises - as `PrintObjectives`
prints the objectives -, in capitals, 44 characters a line, like the other texts). A map that has a sheet starts
from it: the first kind it has, at its level, 30 levels up; a kind chosen that the map has takes its level as
the start. Closing the window (until v0.2.14 the dialog's OK) puts the kind's sheet at the start level (laid again there, as LEVEL - + does) and lays its tiles
over every 128 px square that has no water tile - also over the rows past the map's bottom edge the risen sheet is
drawn over (a tile at level z is drawn z px higher, so a sheet over the map alone leaves the bottom `to` px of
the picture dry at the end level) - and the kind's splash region where the map has none (`edit_flood_sheet`, one
step of the history; squares of another kind of water stay: two kinds in a square would show each other).

The settings' block gets l15's names - `FLOOD 1`, `FLOOD_NVID`, `FLOOD_REGION_NVID` (752 for light water and swamp,
751 for dark water and lava: every region of that VID moves with the water, as l15's one 752 does; a region's z
matters only for its splash pairs), `FLOOD_REGION_Z 1`, `FLOOD_WARNING` (two fifths of the rise, 5 at least: l15's
30 of 73), `FLOOD_SAVE_X/Y` - and ours: `FLOOD_FROM`, `FLOOD_TO`, `FLOOD_START`, `FLOOD_TIME`, `FLOOD_REPEAT`,
`FLOOD_RAIN`, `FLOOD_FILE` (only with a warning), then `int flood_now_z=<from>,flood_base_z=<from>,flood_step=0,
flood_clock=0,flood_told=0,flood_file=0;`, `#define FLOOD_Z1 flood_base_z`, `#define FLOOD_Z2 FLOOD_TO` and
`#define WATER_Z flood_now_z` in place of the water's fixed level. So `gametact.lgc`'s drowning - the same rule as
l15's own loop - follows the water (and from the start under the start level, as an editor map's still water
drowns; l15's `flood_now_z` is 0 until its first flood), and `FLOOD_Z1` is a variable: the start level while the
water rises, falls or waits, the end level once it has risen for good - the AI is itself again then (in l15 the
water always goes back down; with the end level fixed the AI would wait for ever) and a train still under the
water drives to the refuge. The refuge (`map_flood_refuge`) is a rail the end level does not reach, the nearest
to the enemy's factory (l15's lies by the enemy's base), else the highest; the highest rail of all when the water
covers every one. The loop is the block `// <editor tact>` after `TrainsTact();` in `main()` (with
`ArrivalsTact();` in a map that runs arrivals; a map that runs none gets the block for the water alone, and keeps
it emptied when the water is taken away; a script without `TrainsTact();` is saved without the water and the
status line says so): l15's steps on the variables of the block - the sheet put at the start level when the level
starts, the wait, the warning and the rain, the rise, the top (`flood_base_z = FLOOD_TO`, or the fall with
`FLOOD_REPEAT`), and the water's level exactly `FLOOD_TO` at the end of the rise (l15's last step stops a little
under it). The FLOOD names are on the list of the editor's own (`OWN`), so a second save writes each once; the
campaign's l15 read in the editor shows its flood in the dialog (its `FLOOD_Z1`, `FLOOD_Z2`, `FLOOD_TIME`, falling
again, with rain), and a copy saved under a new name gets it as an editor flood. The test file's keys are
`flood`, `flood_kind`, `flood_from`, `flood_to`, `flood_start`, `flood_time`, `flood_repeat`, `flood_rain` and
`flood_text`.

No guard is needed for an older game: everything the water does is in the map's own script and uses only the
scripts' own functions (`ChangeZUnit`, `GetTime`, `StartRain`, `FOpen`, `MessageText`) and the authors'
`#ifdef FLOOD` of `trainstact.lgc` - OpenLocoland 0.2.13 plays such a map the same, the rise, the drowning and the
AI included. Only its editor does not know the settings: saved there, the block loses the `int flood_...`
line (it keeps the defines as the author's own), and the script no longer compiles - open such a map in this
editor or later.

The preview: **F** in the held editor (help page 35; the status line says what it shows) draws over the level
what the end level floods - blue where the risen sheet shows over ground the start level leaves dry (the
engine's own test, the ground's picture lower than the level, `ground_level_at`, in the squares the kind's
tiles cover once risen), a red mark on every rail and every unit or building with hp under the end level (the
drowning's own test, the object's z), and a green one with its name at the enemy's refuge; F again, a level
loaded or a new map turns it off. Only the overlay - nothing of it is in play. The key is said where the
water is set, since nothing else on the screen names it: Mission settings has it as the WATER page's last row
(`MwFloodKey`; in the old dialog a bold line, at the end of the grey note nobody read it), and after the window closed having changed
the water's settings the status line's message starts with it (`MsgFloodSheet` when the sheet was laid or
moved, `MsgFloodSet` when only numbers changed - before, a change that laid nothing said nothing).

**The track under the water** (2026-11-29, the maintainer's request: the AI must know which rails are flooded).
Without it the enemy's trains waited and fled while the water rose and, once it stood for good, were sent as on
a dry map - orders, patrols, raids, the factory's new trains and the engine's own route search all went over
rails under the water, and the trains drowned there. The engine has one way to keep a side's trains off a piece of
track: the rail point's `semaphore` (engine.md "The rail network"). A value 4 + army on both ends of a link closes
it to that army's route search (`RailDot_CanPass`: no route over it; a goal beyond it gives the reachable point
nearest to it, as any unreachable goal does), and a train of that army stops before a point with the value
(`Train_Update`); the player's trains and the other armies' are not touched. The scripts set it with
`SetSemaphore(x, y, value, army)` (0x434840): the AI's scripts hold trains with it, the original's mine marked its point for
its own side (`ai_default_event.lgc`; not since changes.md 463), and `l15.lgc` has, commented out, five `SetSemaphore(x, y, 5, 0)` calls for the
enemy's track at the flood's start and `(x, y, 0, 0)` at its end - the authors' own plan for this. So the editor
closes the flooded track the same way: at a save it lists the links of the network whose higher point stands at
least `FLOOD_SHUT` (10) levels under the end level (`map_flood_gates`; a car stands at its rail's points, so a
point's z is the level its train drowns at), each with a screen point where `SetSemaphore`'s own lookup - the
point with links nearest by screen position, then its linked point nearest by map position - finds exactly the
link's two points (tried along the link from its middle, each answer unique, so the network's order does not
matter; a link with no such place is left out and counted in `LocoFix.log`: 3 of 205 on the test map). The
settings' block gets `FLOOD_SHUT`, `FLOOD_ARMY` 1 (the AI of `TrainsTact`), `FLOOD_GATES` and the arrays
`flood_gate_x/y/z/shut[]`, z the level the water closes it at. The loop, after each change of the water's level,
closes the links the water stands `FLOOD_SHUT` over (`SetSemaphore(x, y, FLOOD_ARMY + 4, 0)`) and opens the
ones it has fallen under again (`(x, y, 0, 0)`), then sets the ones still closed once more (an opened link may
share a point with a closed one); `flood_shut` counts them. The 10 levels let a train caught by the water drive
out of it: it flees at once (`trainstact.lgc`), and its own points and those uphill stay open until the water
stands 10 over them - by then it takes 1 + 10 / 3 damage a second. What follows from the engine's rules alone:
a target, a patrol's end or a post under the water is replaced by the nearest point it can reach, so a patrol runs
on its dry part only; a train of the factory whose way out lies under the water stays at the factory; when the
water falls (FALLS AND COMES AGAIN) the links open as it goes down. Only army 1: one semaphore value per point
closes one army, and the AI of `TrainsTact` is army 1; the neutrals' and the pirates' trains of the arrivals'
orders and the player's own are not closed - the maintainer's decision for the player (he may drive into the water;
his choice). An army-1 mine standing on a link that is opened again loses its mark (its own side may drive onto
it); a point shared with a real use of the semaphore by a map's own script is overwritten the same. Mission 15 is
left as it is: there the AI makes no move while the water is 5 or more over its start (`FLOOD_Z1`), and its water
always falls back to the start, so its trains never get orders onto flooded track - not the same fault. The
preview's message counts the links the end level closes.

Checked in the test rig (a9e90c1 against this build, Polish) on a map made of l15's terrain and its 1046 rails
without its water, a locomotive and a car of the player on a valley rail at 37, a locomotive on a rail at 143 and
an enemy light gun train at the start (`start:` line) in the valley: the settings from a test file - OK laid 456
tiles of light water at 21 and its 752 -, saved twice (each FLOOD line once, one `int flood_now_z` line, one loop
in the block), loaded again (the log reads the water back), another setting changed and saved (the same), F: the
valley blue, 129 rails and 3 units marked (the preview's blue where the run's water later stood); in Run the level,
played and on OpenLocoland 0.2.13 (built from its tag) the same course every time, logged by the map's own script
every 5 s: the warning and the rain at 10 s, the water from 21 at 20 s to 94 at 80 s (26, 32, 39 ... 87, 93, 94),
the valley's car and locomotive drowned as it passed over them (45-80 s), the enemy's train waiting in the valley
until the water reached it (60 s, `ABT_GOFLOOD`), then driving up out of the water to the refuge (z 65 -> 164 in
15 s), and once the water stood at 94 (`flood_base_z` 94) attacking the player's locomotive on the hill again; the
screenshots show the valley a lake at the end. The same on a map whose script had no arrivals' or tact block (an
older editor map: the block written after `TrainsTact();`, once over two saves). On a9e90c1 the same settings file
is taken without the water (no FLOOD lines) and the valley stays dry, the trains fight in it. Mission 15 played
past its first flood on both builds, the same rise and fall in the screenshots; the dialog seen in Polish and
English; the 20 missions pass. The second round (the track under the water; the build before it, e3cb5e4, against
this one), the same map with a player's locomotive far off on the hill and an enemy light gun train patrolling from the
hill (153) down into the valley (65): 202 links listed, 3 left out; the patrol stopped and went to its first point once
the water was 30 over its start (`FLOOD_WARNING` 29, at 35 s), and after the water stood at 94 the old build sent it
back down its patrol - into the water at 70 s, gone at 75 s - while this one ran it between the hill and the shore
(never under 92) for the two minutes to the end, the closed links 0, 102, 202 as the water rose. FALLS AND COMES
AGAIN (10 s, 25 s up, 25 s down): three rises and falls in 180 s, the links closed 0 -> 102 -> 202 -> 102 -> 0 each
time, the patrol back in the valley at 65 whenever the water was down and up out of it as it rose. Each other
liquid - dark water, swamp, swamp 2, lava - from 21 to 94 in play: the sheet laid and risen (the screenshots), the
valley's locomotive drowned by the same rule, the links closed the same; in lava the two enemy infantry robots in the
valley died as lava kills them (`lava_robots.cpp`: "in the lava at 63 ... it dies") - the lava's rule and the flood's
drowning both, as on any lava. A map of l15's terrain with no rail at all: saved with `FLOOD_GATES 0`, the refuge
0, 0, played with the water rising and no error lines but the engine's usual ones of every editor run. The dialog in
German, Czech, Hungarian and Russian (the new rows in English, nothing cut or overlapping) and help page 35 in all six
packs (the English page in the four, whole). The 20 missions were left to the combined build's run.

**A car to bring** (2026-12-02, the maintainer's wish of that day - a map where the red side quietly carries the
golden gear across the map, or guards it to its goal; `editor_mission.cpp` `delivery_tact`, `editor_mission_panel.cpp`
the page TRANSPORT, help page 45; changes.md 114). Mission settings' page TRANSPORT: A CAR TO BRING YES / NO; THE CAR
`< VID n >` with its name under it - any kind of car: the mods' cars first (the example mod `gear-car`'s gear platform,
mods.md "The second example: the gear platform"), then the player's cars of the Vehicles palette (`hold_units`) and
the map's own if another; YES with no kind chosen takes the first; THE PLACE, a
rail point picked on the map as the start trains' points are (PICK; YES without a place starts the pick at once),
in screen coordinates; WITHIN 20-400 px (60; - + 5, Shift 1, typed; 10 / Shift 50 until 589); LOST WITH IT YES / NO. The settings' block gets
`DELIVERY`, `DELIVERY_NVID` (a mod's car by its mod's name, `1300/*gear-car:platform*/` - mods.md "Maps with
mods' objects": put right on another computer, -1 there without the mod, and the rule then rests), `DELIVERY_X`, `DELIVERY_Y`, `DELIVERY_R`, `DELIVERY_LOSE` and the variables of its
state, main()'s block "// <editor tact>" the lines of `delivery_tact` (beside the arrivals' call and the water's;
a map without the block gets one after TrainsTact(), as for the water); with no place yet nothing is written and the
status line says so. Twice a second (`OneTimeInHalfSecond`) the player's cars of the kind are counted
(`GetVid(n, VID_COUNT0)`, as the template counts its locomotives) and the box round the place walked as
`CaptureTrain` walks it (map coordinates, 400 px further down; a car of that VID, army 0, not dying, whose GetX,
GetY - GetZ lies within the radius): one there is the game's own `Win()` (menuend.lgc: the fanfare, the flash, the win
text). With LOST WITH IT, `Loose()` once the player had such a car and has none left - destroyed, or coupled into
another army's train (`Train_HandleContact` gives a coupled enemy car to the train's army). The player is army 0
whatever colours the side shows ("The player's side"), so a red side carries it the same. The template's rules stay:
beating the enemy still wins, losing everything still loses, and the water can rise on the same map. The test
file's keys `delivery`, `delivery_vid`, `delivery_x`, `delivery_y`, `delivery_radius`, `delivery_lose`. The game
has no message of its own about the gear (the theft is told only in mission 1's briefing, and mission 20 is won by
destroying the enemy), so the texts are the map's objectives, win and loss. Stealth (guards that wake, an alarm,
night and lights) is not built; its options are in the notes of this round. Checked in the test rig (POLIGON,
1920 x 1080; the window also at 1024 x 768 in Polish): the page set by clicks (YES, the pick on the track, `<` `>`
through the cars and back), saved and loaded with the settings read back, Run the level - the train driven to the
place won (the log's "DELIVERY: VID 961 brought to ... - won", the flash, VICTORY), driven into the enemy lost when
its gear cars died (DEFEAT); a map made so, exported and imported again, both ways. Again with the gear platform of the
example mod (VID 1300 on that install; sandbox, 1920 x 1080): YES took it as the first kind, the script got
`#define DELIVERY_NVID 1300/*gear-car:platform*/`, the game opened it by name ("1 mods' numbers by name, all as they
are here") and the train driven to the place won ("DELIVERY: VID 1300 brought to 958,961 - won").

**Out through an exit** (2026-12-10, the maintainer's wish for his map "Road to home": the gear platform escapes at the
right edge's entry; `editor_mission.cpp` `delivery_exit_tact`, `editor_edit.cpp` `map_exits` / `map_exit_way`,
`red_lights.cpp` the exit's line, `delivery_mark.cpp` the place shown, help page 45; changes.md 245, 275). What was there
before (seen in the rig on a copy of his map): an entry is a one-way line from past the edge onto the map, with its
lights at the map-side end, and a train ordered out along it does not move - the route search refuses a link entered
against a line (`RailDot_CanPass`) - while a line running toward the lights pushes a train up to them and leaves it
there; a car past the edge is never found by `FirstInBox`, which sees only the map's grid (a car standing at 2165,1467
of a 2048 map was read by GetX but never returned); and in play the camera stops at the edge, so the player cannot
click a point past the lights. The page TRANSPORT gets two rows at its end. THE GOAL: A POINT (the rule above, as it
was) or AN EXIT; switching starts the pick. With AN EXIT the place row reads EXIT x, y and its PICK shows every line of
the map that leaves it - a push line with one end on the map and the other past its edge (an arrival's PUT LIGHTS
lays one; `map_exits`) - as dashes with a square and EXIT n at the map-side end, the one nearest the cursor lit; a
click takes the nearest (MapExit x, y: the end on the map, lx, ly: the end past the edge); a map with none says so on
the status line. WITHIN reads PAST THE LIGHTS and is not edited. SHOW THE PLACE: YES or NO - YES when A CAR TO BRING is
turned on with no place yet (a map without the rule; a map saved with the rule keeps its own, NO included). The
settings' block then gets `DELIVERY_EXIT 1`, `DELIVERY_LX`, `DELIVERY_LY`, and what the save works out from the track
(`map_exit_way`): `DELIVERY_UX`, `DELIVERY_UY` (the way out along the line, times 256) and `DELIVERY_TX`, `DELIVERY_TY`,
`DELIVERY_TZ` (the last rail point of the track past the edge, followed from the line's outer end with the least turn,
staying outside the map), `DELIVERY_NEAR` 400; `DELIVERY_SHOW 1` only when on. A map with the goal A POINT and SHOW NO
is written byte for byte as before. The engine side: on such a map the trains of army 0 may run along that one line
against its direction (`red_lights.cpp`: the line found by its outer end as SetPushLine finds its points, both tests
- the route search and `Train_Update` - asked only for travel against a line), so the player's train can drive out
there; every other army's trains, and the player's at every other line, stop as before, and the line's push is
untouched. **The lights decide** (the maintainer, 2026-12-10: on his map two green lights stand at the exit, and a red
one only needs saying that the train must be let out). In the engine a semaphore is only a picture - its colour ties
to no rail (MAP_RULES.md 7) - and what refused the player's train was the line itself (`RailDot_CanPass`: no route
into a link against a one-way line; `Train_Update`: a train heading into one stops), green posts or red. So the save
reads the posts: `map_exit_closed` (editor_edit.cpp) takes the semaphores within 60 px of the exit's rail point on the
map that face the trains going out (a post faces the trains it is for, so its facing runs against the way out; on
"Road to home" the pair at 2023 is one facing in, for the arrivals, and one facing the map, both green) and writes
`DELIVERY_OPEN 1` when none of them is red, `0` when one is. Only an open exit lets the player's trains out
(`red_lights.cpp` reads `DELIVERY_OPEN`) and sends a standing train on; a closed one is not forced: the train stops at
the red light as anywhere and the rule cannot be met, nothing more. The editor says so in three places - a line under
the place on the page TRANSPORT (`MwDeliveryClosed`: "! RED LIGHT CLOSES THE EXIT (T)", two lines at
most - the page holds 13, and a longer one pushed WITHIN onto a part of its own), PICK drawing a closed exit red with the status line saying why (`MwPickExitClosed`), and Check the track
(a message, `MsgCheckExitClosed`, and when the track has nothing to report the notice THE EXIT IS CLOSED with the view
moved there). The rule A POINT (any rail point, within its radius) stays as it was, an exit being one more kind of
goal. The lights are read when the map is saved: a light switched while the level runs (a script's `SetAnimation`)
neither opens nor closes the exit - help page 45 says that the save reads them. The script's defines LocoFix reads as
the level loads (`map_script_defines`: PASS_RED_LIGHTS and DELIVERY...) take a name's first `#define` line, as the
reading of PASS_RED_LIGHTS before it did; the editor writes each once. The script (`delivery_exit_tact`, twice a second): a car of the kind, army 0, not dying, within 400 px of
the lights on the map's side is taken and followed by its variable (the engine clears a variable holding a unit that
is deleted, BUGS F32); its middle measured along the way out - 24 px or more past the lights and within 48 px of the
line is `Win()` (log: "DELIVERY: VID n out through the exit x,y at X,Y, t ms - won"), so a car standing at the lights
does not win; a train standing (speed 0) with a car within 60 px of the lights is sent on to `DELIVERY_TX`,
`DELIVERY_TY` (log: "... stands at the exit ... - out to ..."), as the player cannot order it there. LOST WITH IT as
for a point. The place shown (`delivery_mark.cpp`, only drawn, the real clock - nothing of it is in the world or read
by the simulation; determinism-rules.md): a dot of a building's size on the minimap that blinks white over a dark
ring, and a ring of dots on the ground round the place - WITHIN (`DELIVERY_R`) for a point, 40 px round the lights
for an exit - every dot dark-edged (6 x 6) with a 4 x 4 middle that pulses gold to pale yellow once in 1.2 s, each at
the ground's height under it (`GetGroundZ`, drawn at y - z) and spaced about 12 px. It is drawn right after the
ground: Graphics_DrawScene's call of `World_DrawLayer(g_world, 1)` (0x40f271) goes to `draw_ground_layer`, which
draws the layer and then the ring with `Graphics_FillRect` while the back buffer is not locked, so the units of
layers 2-4, drawn in software afterwards, cover it - the trains drive over it. In the map's own pixels, so the zoom
scales it with the ground. Not in the held editor, shown in Run the level and in the game. (Until 2026-12-10 the
player's flag, VID 175, stood 56 px beside the track there instead; it never showed, as it read Graphics' view
rectangle - left, right, top, bottom - in the wrong order, and it was dropped for the ring.) The objectives stay the
author's own text (an exit's map says e.g. "Escape with the gear before the pursuit catches you!"; the test file's
`objectives:` takes it as typed). Test
file keys `delivery_exit`, `delivery_lx`, `delivery_ly`, `delivery_show`. Points to mind: on "Road to home" the line
running toward the lights pushes any of the player's trains there, so a train that reaches it with the car is driven
out at once; an arrival coming in through the same entry with the car would be driven back out; with the car's mod
missing the rule rests (`DELIVERY_NVID` -1) and the exit stays closed.

**Only the car's train goes out** (2026-12-10, a review of the branch). At first the exit let every train of the
player's out, so any of them could drive past the edge and stand on the track there, and an arrival through that entry
would wait for it for ever (`EntryTrain` sees it) - a way to hold the enemy's reinforcements off for good that the
original never had; the original's exploits stay, ours are not added. `passes()` now gets the car too (`ebp` in
RailDot_CanPass's test, `esi` in Train_Update's - each pushes it as a third argument) and lets army 0 against the
exit's line only when that car's train (prevCar to the first, then nextCar, 64 at most) has a car of `DELIVERY_NVID`:
every other train of the player's stops at the exit's lights as at any. A mod's car is written
`1303/*gear-car:platform*/`, and the script's number is remapped as the level loads, so `red_lights.cpp` takes the
name in the comment to this game's number (`mods_number_of`), the number itself only without one.

**A train longer than the track past the edge** (the same review). The rule sends a train standing at the exit to the
last rail point past the edge, and wins when the car is 24 px past the lights; with the car at the train's end and
less track out there than the cars before it, the car never got past and the train, standing within 60 px of the
lights, was sent again every half second. Now a train standing with any of its cars within 48 px of that last point
(`DELIVERY_TX`, `DELIVERY_TY`) is as far out as it can go, and that is a win too ("the train of VID n stands at the end
of the track past the exit x,y - won"); and a standing train is sent once (`delivery_sent`, cleared when it moves).

**An arrival of the player's through the exit** (the same review). A train of the player's arriving through that
entry with such a car stands in at the lights for a moment before its arrival's order; the rule took the car (on the
map's side, within 400 px) and sent the train back out - a win without a move. Now the sending and the win at the
track's end wait for the car to have been more than 120 px from the lights since it was taken (`delivery_far`): an
arrival standing in is left to its order.

**The cargo left on the track** (2026-12-10, the maintainer's wish for "Road to home": the gear, lost with its platform,
should lie on the track like a crate and be taken back by whoever comes first with a repair car; `editor_mission.cpp`
`cargo_tact`, `ARRIVALS_RUNNER` its CARGO lines, `editor_mission_panel.cpp` WHEN DESTROYED, `editor_arrivals.cpp`
WHEN THE CARGO IS DROPPED and TAKES THE CARGO, help page 51; changes.md 271-274). The page TRANSPORT gets WHEN
DESTROYED: IS GONE (the default, the rule as it was) or IT LIES (`Delivery::drop`, the settings' `DELIVERY_DROP 1` and
`DELIVERY_CARGO 835`). What lies there is always the campaign's golden gear 835 - its halo 558 comes with it from
`Create` - for any kind of car to bring, the mod's platform or a game car without a cargo of its own: a map object no
train stops at and that reads as a thing to pick up. The script (`cargo_tact`, inside `delivery_tact`'s half-second
block, as `OneTimeInHalfSecond` cannot be asked twice in a tick): the player's first car of the kind found is watched
(`cargo_car`), its place kept; once its handle is cleared or it dies (the engine clears a variable holding a deleted
unit at once), the gear is made on that point, `cargo_lies` 1, `cargo_drops` counts it, and the message `CargoDropped`
is shown. While it lies, a standing train (speed 0) with a car within 40 px of it and a repair car 85 with a mine in it
lays it as a mine (the maintainer's wish, 2026-12-11), as the engine has a repair car lay one (`Engine_Action` 0x406cb0,
its action 0x56: stopped with COM_ENGINE_MINE it makes the welding smoke VID 588 at itself every step and, past
`Options.mineLayTime` - CNST 17, 2000 ms - from `mineStartTime`, the laying's effect 595 at the point, the mine 86 and
one mine less; the car's own animation stays the standing one): from the half-second it is first counted (`cargo_t`,
`GetTime`) a block after the half-second one makes the smoke 588 at the repair car every step, and a train that moves
- or a repair car gone - stops it and the time starts again when it stands; past 2000 ms the half-second block makes
the effect 595 on the cargo and takes it: the mine spent
(`ACT_ADD_AMMO -1`; the repair car holds one), a new car of `DELIVERY_NVID` made on the train's end car nearer the cargo and coupled
(`ACT_IN_TRAIN`; when it is not, it is removed with `RemoveCar` and tried again a second later), set to that train's
army, the gear destroyed, the new car watched (on an exit, the player's new car is the exit's `delivery_unit` at once
with `delivery_far` 1: a car from the map, so its train wins standing at the track's end even when it took the cargo
near the lights); `CargoTaken0` (ours) or `CargoTaken1` (the enemy's) - in a match
`CargoTaken`+`PvpSide`. A repair car without a mine at the cargo is logged once and the player is told
(`CargoNoMine`) when it is theirs. **One train at a time, the same on every machine**: the train already counting keeps
its turn while it stands there; otherwise the first train with a mine that the engine's box walk (`FirstInBox` /
`NextInBox`, the world's own order) meets. Two sides arriving in the same tick: the one met first counts, the other
waits until the first leaves or takes it. All of it runs on game time in the simulation, so a network match stays the
same (determinism-rules.md). LOST WITH IT with IT LIES: lost once the car carrying the cargo is in a train of another
army than the player's - taken from the track, or coupled by the engine - instead of when the last such car is gone;
the exit rule finds the new car as it found the first (a car of the kind, army 0), so a retaken gear still escapes.
The arrivals: WHEN THE CARGO IS DROPPED (`IF_CARGO_DROPPED`, code 12, an arrival's alone - the factory plan does not
offer it) comes once a drop (`cargo_drops > arrival_done`; new: from the start, EACH TIME); TAKES THE CARGO
(`TASK_TAKE`, written -8, any army) keeps the train out of the AI and sends it (`ACT_MOVE`) to where the cargo lies,
again when it lies somewhere else; with none lying - somebody took it - the enemy's train goes to an AI slot with
ATA_FIGHT and the others' stop. Both are offered only while the map's cargo is on; a TAKES THE CARGO left when it is
turned off is written as the army's usual order. The runner's lines for this are marked `CARGO` and written only on a
map with IT LIES (`arrivals_runner`), so every other map, arrivals or not, is written byte for byte as before.

**The ways to win and to lose** (2026-12-11, the maintainer's wish for a page of win conditions, layout A of the
mock-ups; `editor_mission.cpp` `goals_block` / `goal_slots` / `end_rules_calls`, `editor_mission_panel.cpp`
`draw_transport_page`, `EndRules` in `editor_mission.h`, help page 45; changes.md 276). The page that was TRANSPORT is
WIN CONDITIONS (GOALS in the list on the left): WIN WHEN and LOSE WHEN, each ANY / ALL, their conditions one a row (a
click picks one, its settings under the lists, with REMOVE), + ADD for a kind a list does not hold yet, GOALS SHOWN NO
/ AT START / ALWAYS. The conditions of this stage are the settings the map had: BEAT THE ENEMY and LOSE EVERYTHING are
the template's own rules in main() (`NoArmyUnits` with `map_enemy` / `map_player` and `ArrivalsLeft`, `IsNoDepo`),
BRING A CAR is the car to bring (`MS_DELIVERY`) and THE CAR LOST its LOST WITH IT (`MS_DELIVERY_LOSE`; named CARGO
TAKEN with IT LIES); the car's own rows show under the lists when it is picked. Each condition has a goal line, the
kind's own sentence of the pack (`GoalBeat`, `GoalCar` / `GoalCarExit`, `GoalEverything`, `GoalCarLost` / `GoalCargo`)
unless the author types one (GOAL LINE), saved as `GOAL_BEAT`, `GOAL_CAR`, `GOAL_EVERYTHING`, `GOAL_CAR_LOST` only
when typed. The settings' block gets `WIN_BEAT_ENEMY 0`, `LOSE_EVERYTHING 0`, `WIN_WHEN_ALL 1`, `LOSE_WHEN_ALL 1`,
`GOALS_SHOWN 0` / `2` only when they differ from the game's way, and GOALS SHOWN NO leaves `OBJECTIVES_FILE` out (the
objectives are then printed neither at the start nor on O, basefunctions.lgc's `#ifdef`). A map with none of it is
written byte for byte as before. Otherwise (`end_rules_written`: a rule switched off, ALL, or ALWAYS) the block
"// <editor goals>" goes after the arrivals' block (or header.lgc's line) and `GoalsTact();` first into
"// <editor tact>". Each condition gets a slot of the goals' block (`goals_block.cpp`, notes\round8\goals-contract.md:
0-3 the wins, 4-7 the losses, in the lists' order) and a state - 1 open, 2 met, 3 happened - kept once reached
(`GoalHit`); the first `GoalsTact()` opens them and, with ALWAYS, calls `SetGoalsShown(2)` and `SetGoal` for each
(externs 95 and 129, declared in the block - a game without them logs the call and plays on), and `GoalHit` calls
`SetGoal` again only when a state changes. Then a loss (LOSE WHEN ANY: one; ALL: every one) is the game's `Loose()`,
else a win the game's `Win()`: a tie is lost, as in the missions, where the template's `Loose()` came after its
`Win()`. The car to bring's lines call `GoalHit` with its slots in place of `Win()` / `Loose()` (`end_rules_calls`);
the template's own calls in main() - which may stand in another form in an older map - are taken by two defines at the
block's end, `#define Win GoalsWin` and `#define Loose GoalsLoose`: the script's lexer puts a define's text in place of
a name from there on (engine.md "Loading"), so the runner above them, header.lgc's scripts and the cheat key W keep the
game's own `Win()`, and every `Win()` after them - the template's, or one of the author's - counts as BEAT THE ENEMY,
every `Loose()` as LOSE EVERYTHING (nothing, when that condition is not in its list). THE CAR LOST is not counted once
the car was brought (an exit's car leaves the map). Other end rules outside the page: a map's own script (the SCRIPT
page), and the rising water, which ends nothing itself - drowned units count for LOSE EVERYTHING.

**A map of the editor's fight rules or with a table of the armies** (`FACTIONS`, every map the editor saved;
armies.md "A map's own table": a `ROLE_ARMY` or `ARMY_STANCE` line in its script) always gets the block, also with the game's own two conditions. The template's test in main() asks about
"the enemy" and "the player" as armies 1 and 0 (`NoArmyUnits(1)`, `ArrivalsLeft(1)`, `NoArmyUnits(0)`,
`ArrivalsLeft(0)`), and main() is the map's own text, which the editor does not write. So on such a map the block
ends with two more defines, `#define NoArmyUnits GoalsUnits` and (a map with arrivals) `#define ArrivalsLeft
GoalsToCome`, and its two functions answer those questions by the roles: 1 is every army the first player's army must beat (`ArmyIsEnemy`: its foe, or one that fires at it on its own; changes.md 420)
and what stands of it (`FoesStand(PlayerArmy(0))`, the enemies' trains to arrive), 0 is that player's army
(`PlayerUnits`, its trains to arrive), any other army as before. `Win()` and `Loose()` are reached as on any map, and
an author's own `Win()` counts as it always did (armies.md "The mission's end and the score"; changes.md 406).

**Survive** (2026-12-11, the first kind of stage 2b; changes.md 279). SURVIVE in WIN WHEN is `EndRules::survive`
minutes (0: not in the list; + ADD puts `SURVIVE_DEFAULT` 10; MINUTES - + a minute (typed by a click on it; Shift ten until 589), 1 to
`SURVIVE_MAX` 240), saved as `WIN_SURVIVE <minutes>` (a typed goal line as `GOAL_SURVIVE`); the define alone makes the
goals' block written. Its slot follows the car's among the wins. `GoalsTact()` meets it when `GetTime()` reaches the
minutes - `g_gameTime`, the simulation's milliseconds since the level began, which stops while the game is paused,
runs at the game's speed and in a match moves by the fixed step on both machines (editor-ui.md "Ctrl+R", "The
runner's clock and lockstep" above) - before it counts the losses and the wins, so a loss in the same tick still
wins over it. Its own line is the pack's `GoalSurvive` ("HOLD OUT FOR %d MIN."). Help page 52 describes the kinds
one by one.

**Destroy all** (2026-12-11, stage 2b; changes.md 298). DESTROY ALL in WIN WHEN is `EndRules::destroy_all`, a kind's
VID (0: not in the list), saved as `WIN_DESTROY_ALL <vid_ref>` - a mod's kind by its name, as the car to bring's, so
on a computer without that mod it opens as -1 and the condition rests (never met). The kinds THE KIND steps through
(`destroy_kinds`): the factory 102, the repair point 104, the fort 162, the mine 165, then `hold_units` (the trains'
cars, the mods' cars) and the map's own. It is met when `GetVid(WIN_DESTROY_ALL, VID_COUNT1)` - the enemy's, army 1 -
is 0, so taking them counts as much as destroying them, and a kind the enemy has none of at the start is met on the
first tact (the first `GoalsTact()` logs the count: "GOALS: destroy all of VID n - the enemy has k"). Its line is
the pack's `GoalDestroyAll` with the palette's name. The goals' block has four slots for the wins, so + ADD offers no
fifth (`cond_can_add`), and `goal_slots` leaves a fifth out.

**The targets** (2026-12-11, stage 2b; changes.md 299; `target_mark.cpp`, `editor_mission_panel.cpp` `targets_take` /
`draw_targets_rows`, `editor_mission.cpp` `goals_block`). DESTROY THE TARGETS in WIN WHEN and THE TARGETS LOST in LOSE
WHEN count objects the author marks: `EndRules::targets` / `defend` hold HOW MANY - 1..16, or `TARGETS_ALL` 99 for
every one (ANY is 1) - saved as `WIN_TARGETS` / `LOSE_TARGETS`. The mark is a command of the object's own stack,
{ACT_TARGET 173, kind (1 destroy, 2 defend), 0, "Targ"}, as `mirrored.h`'s: it goes with the object when it is moved
and is saved and loaded with the map; the editor's delete takes the object out of the layer lists and its undo puts it
back with its stack, and the history's state of an object keeps the kind too (`State::goal_target`), so Ctrl+Z gives
a deleted target back marked. A copy, a paste (between two editors too) and a duplicate set the new object's state
field by field, the mark not among them, so a copy is no target. TAKE (`edit_selected_objects`, the selection's roots)
marks what can be destroyed - its type has hit points (`Vid.maxHp`, the field `Object_FindTarget` takes a target by)
and is no decal (class 8) - and says in the status line how many were taken, skipped, already marked or over the limit
of 16 a kind; DROP takes the selection's marks away, CLEAR every one, NEXT puts the view on the next target. The held
editor draws a small mark at each target - a red crosshair to destroy (5 x 5 px, the size of a car's activity point), a
small blue shield to defend (5 x 6 px) - just over that square left of the car's health bar; on the factory and the
repair point left of their wide health bar, at its height, where the engine draws it in play; over the scene, `DrawScene_editor`
- a ring of dots round the foot ran into one chain on a train and was dropped at the maintainer's word) and says in the status line when one leaves the list (deleted: "a target is gone
from the list ... Ctrl+Z brings a deleted one back"). A condition with no target marked is said at the save and by
Check the track (`mission_targets_problem`) and shows NONE - NEVER MET on its page. In play the marks are taken out of
the stacks as the level loads (`target_mark_level_loaded`), and the goals' block carries the targets as they were
saved - their VIDs and map x, y in arrays (`tgt_d_*` to destroy, `tgt_f_*` to defend). Its first tact finds each by
its VID within 24 px of its place (the nearest not already taken: a train may have moved a little; one not found is
logged and left out) and keeps its army; then every tact a target that is gone, dying, or taken by the captor - the
player (army 0) for one to destroy, the enemy (army 1) for one to defend, when it was not theirs at the start -
counts once, for good. The condition is met when the count reaches HOW MANY, capped at the targets found; its goal
line is the sentence with "k / N", given anew to the goals' block (SetGoal) at each count with GOALS SHOWN ALWAYS.
"**The targets in play.** The player sees the same marks (`target_mark.cpp`): as the level loads the map's marks of a
condition its script has (`#define WIN_TARGETS` / `LOSE_TARGETS`, read by `map_script_defines`) become the list shown -
the object, its type and its army then. They are drawn after the scene's layer 9 (the units and their bars:
Graphics_DrawScene's call at 0x40f5ac), each while it stands - not dead, not taken by the side it counts for, the same
object in the world's lists. A crosshair is drawn when the engine shows the object's bars (`World_ShowsUnitInfo`: every
one with the key I, else the one under the cursor), a shield always (the maintainer's word, 2026-12-11). Only drawn:
nothing written, the real clock for the pulse, the same on every machine of a match (checked: missions 1, 4, 13 frame
records the same as without it, a network match on PERMAFROST with 16 targets the same on both sides).

**Capture buildings** (2026-12-11, stage 2b; changes.md 307; `editor_mission.cpp` `goals_block`,
`editor_mission_panel.cpp`, `target_mark.cpp` `buildings_not_players`). CAPTURE BUILDINGS in WIN WHEN counts the
buildings a player can take - the factory 102, the repair point 104, the fort 162 and the mine 165 - by the script's
own counts, `GetVid(n, VID_COUNT0)` the player's and `GetVid(n, VID_COUNT)` less it everybody else's, so a building
placed by a mod's script or rebuilt counts as any other. `EndRules::capture` holds HOW MANY - 1..`CAPTURE_MAX` (64) or
`TARGETS_ALL` 99 - saved as `WIN_CAPTURE`. The goals' block's first tact keeps the player's count (`cap_start`) and
caps the number at the buildings that are not the player's then (`cap_need`; none: never met, the line says 0); each
tact the count is the player's buildings over the start (never below 0), so one the player loses takes one off and
one lost and taken back counts nothing. The number is met when the count reaches it; ALL when the player has taken one
or more and nobody else has any left - a destroyed building does not stand in the way (the fort and the mine cannot be
destroyed: `maxHp` 0). The goal line is "CAPTURE BUILDINGS k / N", given anew at each change with GOALS SHOWN ALWAYS;
`GOALS: buildings ...` lines in error.log say the start and each change. The page shows HOW MANY as ALL or < n >, up
to the buildings not the player's on the map as it is in the editor, and the condition's row "ALL OF 6".

**Triggers: a thing appears or goes when a train comes** (2026-12-22, the maintainer's wish for decoy tracks on his map:
the real track broken by one missing piece hidden under a bush, which goes and the piece comes when his train enters a
region at its start, a decoy's bush only goes; changes.md 480 and 481; `trigger_mark.cpp`, `editor_edit.cpp` the
panels' rows, `editor_mission.cpp` `triggers_block`). The conditions the editor had: an arrival's WHEN and a factory
plan's WHILE are the runner's `MissionIf(code, n)` - codes 1-12 of `ArrivalIf`, one table of names, `mission_conditions()`
-, asked once a second; a placed train's STARTS (AT ONCE / AFTER n S, `Order::wait`); WIN WHEN / LOSE WHEN, the goals'
block's slots asked every tact. All of them read only the world in the simulation. A **trigger** is one more such
condition with a number 1..255 (the mark's 8 bits, `trigger_mark::MAX`) that, once it happens, stays happened: a
region (any `B_REGION`) - A TRAIN OF an army
ENTERS (one of its cars has its foot, x and y - z, inside the region's rectangle as the editor draws it) - or a money
crate - TAKEN BY A TRAIN OF an army (the crate gone, and the last goal its weapon had while it lay there of that army:
the engine's taker is the crate's goal, `F169_8`, read at each TriggersTact (the script's main(), the game's
tact); a crate gone without the script ever seeing it with a goal (taken within the tact it got one) by the old test,
the nearest engine within 90 px of where it lay, `CRATE_NEAR`; error.log says which way each crate went. Nothing in a
fight aims at a crate - no IN A FIGHT row, `in_fights` - so a crate goes only by its taker). Two regions or crates with one number (a pasted one keeps its number; a hand-edited map) are two
places of that trigger: either sets it off, and the script's arrays are as long as the map's list. What happens
then is the objects': a rail, or any object that is no unit, car, region or crate, has IN PLAY: ALWAYS (as before),
APPEARS or GOES, and WHEN: the trigger. A rail only APPEARS - one that went from under a train would be refused or
leave the train on nothing, so a rail is never taken away in play.
The rows, each in the panel the thing already has: the region's TRIGGER: NONE / A TRAIN ENTERS and TRAIN OF: ANYONE,
OURS, ENEMY, NEUTRAL, PIRATES (the ARMY row's names; ANYONE: whoever's train, the mark's bit 10 - `ANYONE_BIT`, 1024 in
its third value beside the number and the army, which an older game, reading only those, takes as the army stored with
it; the script's `trig_army[]` -1); the crate's TRIGGER: NONE / WHEN TAKEN and TAKEN BY: the same five; the
object's IN PLAY: ALWAYS / APPEARS / GOES and WHEN: - TRIGGER n + (the map's triggers in turn; NONE YET without one).
Turning a region's or crate's trigger off keeps the objects' marks - such an object stays as it is in play (APPEARS:
never comes) and the save says so. Every change is one step of the history. The held editor shows every object, and the
number of its trigger beside a trigger's region, crate and objects.
Kept as the targets' marks are (above): a command of the object's own stack, {ACT_TRIGGER 176, kind, trigger + army *
256, "Trig"} - kind 1 appears, 2 goes, 3 a region's trigger, 4 a crate's -, saved and loaded with the map, going with the
object when it is moved, in the history's state of an object; a copy does not carry it. As the level loads to be played
LocoFix takes the marks out of the stacks (the engine would log an act it does not know), keeps the objects of each
trigger in the world's order, and takes the APPEARS ones out of the world as the editor's delete does
(`ACT_UNDO_REMOVE`, a rail's points and links with it: `rail_take_out`) - not drawn, not on the minimap, no rail for a
route; the cars by them find their links again. When a trigger happens the script calls `TriggerFire(t)` (LocoFix's
extern 181, a number the engine never had and LocoFix had not taken - 219 is the menu's LanMap): the APPEARS objects come back as the editor's undo brings them (`ACT_UNDO_INSERT`, a rail's direction set
again, which lays its points and links them as loading does - engine.md "The rail network"), the GOES ones go the same
way. Nothing of it asks the screen, the clock or the local player, so a network match stays the same on both machines.
The script: a map with a trigger gets the block `// <editor triggers>` after header.lgc's line, above the arrivals'
block: `#define TRIGGERS n`, the columns `trig_kind[]` (1 a region, 2 a crate), `trig_army[]`, `trig_x/y[]` (a region's
middle on the screen, a crate's place), `trig_w/h[]` (half its width and height; a crate's VID in `trig_w`), `trig_u[]`
and `trig_f[]` (a crate found by its VID within 24 px of its place at the first tact, as the targets; the engine clears a
variable that holds a deleted unit, so "gone" is `!trig_u[i]` or another VID there), `trig_s[]` and `trig_t[]` (a
crate seen with a goal, and that goal's army: its taker), `trig_done[]`, `TriggerDone(t)`
and `TriggersTact()`, which the tact block calls before ArrivalsTact (after GoalsTact; a match's runner too), every tact, for each trigger
not yet happened. The runner's `MissionIf` gets code 13,
`IF_TRIGGER` - "trigger n has happened" - in a line marked TRIGGER, which only such a map gets, so any WHEN that takes a
condition can wait for one: 481's STARTS of a unit's fire at a point (when the panel's TARGET: POINT is there), an
arrival (`if=13 n=<t>` in a test file; the panel does not offer it yet). A map without a trigger gets neither block nor
line: its script is written byte for byte as before, and an older map opens and plays as it did.
In a match both machines run the script and the world the same (lockstep, changes.md 209): a trigger happens in the same
step on both and TriggerFire changes the same objects in the world's order. The editor's match function (`pvp_runner`)
calls TriggersTact before ArrivalsTact; a script with a match branch of its own (sandbox's `#ifdef PVP` in main():
`PvpTact(); ... ArrivalsTact(); return;`, which never reaches the tact's block) gets the call right after that
branch's `PvpTact();`, between `// <editor pvp triggers>` and its closing marker (emptied when the map has no trigger
left). The editor's match function returns before such a branch, so no tact runs it twice. A script the editor does
not write - one without the editor's blocks (permafrost, cliffwood) or the author's own (`// <editor off>`) - gets no
triggers: the save says so (MsgTriggersOwnScript), and in play its APPEARS objects never come.
**The game's levels: from a level up** (2026-12-22, GitHub #11 - the maintainer's answer: the levels exist in the menu,
the editor should deal with them as the game's developers did; changes.md 568-570; help page 68). The level is the
main menu's, a player's (`Players\d<n>`: 1 EASY, 2 NORMAL, 3 HARD), and `GetDifficulty()` (basefunctions.lgc) gives it
to the scripts - 2 in a match (`#ifdef PVP`). The shared scripts read it for the player's hit points (InitDefault:
200 / 150 / 100 %), the score's weights (menuend.lgc), the computer's attacks (trainstact.lgc: trains at once
`FortCaptured + level / 2`, the first attack after `FIRSTATTACKTIME * (4 - level) / 2`; trainstactfunctions.lgc: an
attack train of 1 / 2 / 3 cars after its locomotive) and the flies (fly.lgc); an editor map includes them, so it had
all of that already. Two missions have their own: l08 makes VID 25 of army 1 at its posts `ATA_STAND1` and
`ATA_STAND2` in main()'s `iff(1)`, one each on EASY, two on NORMAL, three on HARD; l10 one, two, three at
`ATA_STAND0` as the level starts. Each tests `GetDifficulty()==` the three levels, but what it does only grows with
the level - never fewer of a thing, never one only on EASY -, so the editor offers "from a level up" alone:
- **TEST AT** (Mission settings, MISSION page; 568): PLAYER'S / EASY / NORMAL / HARD, the level Run the level plays
  at. While the level runs inside the editor (`editor_level_running`) script_safety.cpp answers the script's `GetReg`
  of the Players key's `d<n>` with it - the one value GetDifficulty reads -; nothing is written, nothing saved, the
  menus and a match read the player's own.
- **ON LEVELS** (an object's panel; 569): ALL / NORMAL+ / HARD, kept as `{ACT_TRIGGER 176, from, 0, "Levl"}` in the
  object's stack (`trigger_mark::level`), each car its own (l08's guns are cars of one train: the engine couples each
made on the place of the one before, so a train longer on a harder level is its cars each with a level). Offered for a car and for what a trigger's
  GOES takes (no unit, rail, region or crate). As the level loads LocoFix takes the marks out and keeps the objects; the
  line the editor writes into main()'s block, after InitDefault,
  `Log("LEVEL "+itoa(GetDifficulty())+": "+itoa(TriggerFire(-GetDifficulty()))+" objects of a higher level gone ...")`,
  takes away every one of a higher level - a car by its Delete with the script's events off (RemoveCar's,
  `remove_car_quietly`), another as GOES does - and a trigger of its never brings it back. The extern's line (480's)
  is written into the triggers' block, which a map with ON LEVELS and no trigger gets with that line alone.
- **THE LEVEL IS AT LEAST** (an arrival's WHEN, a factory plan's WHILE; 570): `MissionIf(14, n)`, `GetDifficulty()>=n`,
  n 2 or 3, in two runner lines marked LEVEL (`\x07`), which only a map that asks it gets.
A match plays everything as NORMAL on both machines: NORMAL+ there, HARD not. The 20 missions and the shared scripts
are not touched; a map with none of it saves byte for byte as before. An older game: one with extern 181 (480) leaves
the marked objects on every level (its TriggerFire(-n) finds no trigger) and the engine drops the mark's act; one
before 480 (v0.2.15-beta.4 and older) refuses the script at compile, as for triggers - played 2026-12-22 on beta.4: the
CUSTOM MAPS start falls back to the menu, its editor opens the map without the script. Saved there in that older editor,
the map keeps the marks and the extern's line but its `<editor main>` is written anew without the level line: the
script then compiles, and the map is the same on every level from then on - in beta.4 (each marked car logs "176
Action() have not this act" once at the load, all of them there and fighting, no crash) and in this version too (no
line fires the marks). Saving it again in this version writes the line back. Not done: a placed train's STARTS by the level (its train
is ON LEVELS), the balance numbers per level (the game's own reach an editor map), a non-car unit or a rail ON LEVELS.

**An older game** (v0.2.15-beta.4 and before) has no extern 181: script_bounds refuses `TriggerFire` at compile
("Invalid extern TriggerFire 181 with 1 parameters: no function of the game", error.log). Its editor opens the map
without the script and says so ("The map's script does not compile - the map is open without it"); its CUSTOM MAPS page
does not load the map and says why (CustomMapScriptError), and a map started straight away falls back to the menu - no
crash, nothing played wrong. Saving the map in the older editor keeps the block, so it stays so. A map maker who wants a
map for older versions takes its triggers away (TRIGGER: NONE in each region and crate) and saves in this version: the
block is then empty, and the objects' marks are acts the older game does not have, which its engine logs as it does a
car's life mark (above) - read from the code, not played in an older game.
Once the real track is there it is a rail like any other, and the enemy's AI may route over it (the maintainer's
decision, 2026-12-22: wanted, not a gap to close).
Measured in the rig (2026-12-22, the sandbox's track with the rail at 1810,575 marked APPEARS under a bush that GOES):
in play the rail's two points are gone and its neighbours' links to them with them (4 points with 2+2 links in the
editor, 2 with 1 each after the load); TriggerFire brings back the 4 points with the same links as in the editor. An
enemy train sent past the gap (an arrival driving to 1810,400) stopped at its end; with the trigger in its way (a
region of its army) the rail came at 32 s and it drove through to its point. The arrival waiting for `if=13 n=3` (the
crate) came when the crate was taken. A map without triggers saved by the build before and after: its script the same
byte for byte.

**The length of a day** (565, the maintainer's word of 2026-12-22 after 561; `editor_mission.cpp` `read_mission` /
`settings_block` / `apply_fields`, `editor_mission_panel.cpp` the page WORLD, help page 70). Two rows under TIME OF DAY:
EACH LASTS (m:ss, - + 30 s, with Shift 1 s as every row since 589, 1:00 to 60:00) sets `daynight.lgc`'s `TIME1`-`TIME4` (ms: day, evening,
night, morning) all four, and CHANGE OF LIGHT (5 s, with Shift 1 s, 0:05 to 1:00; both typed by a click on the value, m:ss or seconds - NumberInput's `time` - and held to their range with the status line's message) its `TIME_CHANGE`, the light's fade at the
start of each part - which the part's length counts in, so once either is changed the fade is cut to half the shortest
part. They are written into the settings block, before `header.lgc` as `daynight.lgc`'s `#ifndef` needs (561), only
when not the game's 300000 / 30000: a map that keeps them has no line, and its save is the same byte for byte. A block
whose four parts differ (written by hand) shows them as "5:00/2:00/5:00/2:00" and keeps them until EACH LASTS is
changed; a value that is not a number shows "?" and is kept the same way. Set in the script's own code instead, out of the block (an author's #define TIME1 above it or before
header.lgc), the rows show those values, a change is refused ("The day's length is set in the map's own script code")
and the block writes no line of them - it would be a second #define. The test file's (M) names: `day_part`,
`day_fade` (seconds). An older game ignores the lines (its `daynight.lgc` has no `#ifndef`) and plays 5 minutes.

**Pumpkins** (2026-12-03, the maintainer's wish of that day; `editor_mission.cpp` `read_mission` / `settings_block`,
`editor_mission_panel.cpp` the page WORLD, `game/editor/palette.tsv`, help page 46; changes.md 148). The plants of
missions 4, 10 and 11 that fly up, burst and grow again elsewhere are the game's own mechanism, and the editor only
drives it. What the originals do (read in the scripts and `objects.res`, then measured with a `Log()` line in each
handler of the rig's copy of `ai_default_event.lgc`, the round's notes): the pumpkins are objects of the map -
VID 545 (`ТЫКВА - лежит земле`, B_Terrain, army 2), four in l04, one in l10, two in l11 - and no script makes them;
the missions' scripts only define `TYKVA_COUNT` (20, 5, 20; `ai_default_event.lgc` gives 20 through `#ifndef`). A
pumpkin's weapon 45 has `lifeTime` 30000, so 30-32 s after it is born it dies: `F545_15` (ANI_DEATH) makes 546, the
one taking off (sound 149), whose weapon 46 lives 900 ms; its `F546_15` bursts it and, while 545 + 546 + 548 on the
map are fewer than `TYKVA_COUNT`, makes one seed 548 (two more below 3/5 of it, three more below 1/5), else one to
three 547, bits of the burst that do nothing. A seed that comes to rest within 10 of the ground becomes a new 545
(`F548_15`), whose birth (`F545_14`) remembers its place - and removes it when it is off the map; a seed that stops
higher (on an object) bursts, and with fewer than two of the three kinds left one pumpkin grows again at the place
remembered. A hit (`F545_7`, ANI_HIT) bursts a pumpkin without seeds, and grows one at that place when none is left.
The pumpkins born together fly together, so the map's number moves in waves, and since the flying ones and the seeds
count, it settles well below the limit: l04 (limit 20) went 4, 11 at 35 s, then 8-11 for the rest of 143 s (13 with
the seeds and the flying ones at most); the sandbox with three placed, the same 20 (no define), 6, 11, then 8-12 over
four minutes. The "small" pumpkin is no type of its own: 545's 30 frames of STAND (1200 ms each) are one pumpkin
growing from a pale bud a few pixels wide to the big orange one, so every pumpkin - the map's at the start, one
grown from a seed, one placed - starts as that bud and flies when it is grown (frame 30 is the hit's brown one).
The other VIDs are moments of the flight - 546 taking off, 548 a seed in the air, 547 the burst's bits (548's
picture), 549 the take-off's effect, 557 the burst's red smoke - and a map that holds one would only see it fly or burst at once, so the palette
does not offer them. An editor map's placed pumpkins therefore always spread so; but the editor had no row for it,
and the palette (`palette.tsv`, a list made by hand of what the missions place) had no entry for 545, so neither its
name nor its number was found by the palette's search (P545 of the test steps could place one). Now the palette's
UNITS, CREATURES have Pumpkin (`Obj545`, the name the game's own Shift+B list gives it: Тыква, Pumpkin, Dynia; the
other packs Kürbis, Dýně, Tök), its icon the grown frame 29 (`patch_data.py` `PALETTE_ICON_FRAME`; frame 0, the bud,
would be a dot), and Mission settings' page WORLD has PUMPKINS
YES / NO and AT MOST 1-999 (- + 1, typed; Shift 10 until 589; dim while NO). Off unless the author turns them on (the maintainer's
word of 2026-12-03, as the fliers start at none): the block always gets `#define TYKVA_COUNT n` - NO writes 0 (a burst
then sows nothing, so the pumpkins fly once and are gone - the define can do no other "no"), YES the limit chosen, 20
at first as the game's; the template's script (`game/maps.new/template`, `map_tool.py new --script`) has the 0 line,
so a new map plays without spreading. Read back: 0 is NO (the window then offers 20 for YES), a number YES with it;
no define is NO in a script the editor writes (its next save writes the 0 - an editor map that held pumpkins and no
line, which only a build of the same day could make, stops spreading then), and YES 20 in one it does not write
(the 17 missions of the game without the line, a script without the editor's blocks, the author's own script),
because that is what the game plays there and the window only shows it. The campaign's scripts are not written by
a save in place; saved under a new name they get the line read: l04 and l11 YES 20, l10 YES 5, the others YES 20 -
as they play (they hold no pumpkins). A custom map made from 4, 10 or 11 keeps their line, so none can read as NO by
mistake. YES alone gives a map its pumpkins (the maintainer's word of 2026-12-03: his map without any showed none):
when the map holds no pumpkin of its author's, `pumpkins_tact` in main()'s block "// <editor tact>" sows
`PUMPKINS_SOW` at the start - a fifth of AT MOST, at least 2, as mission 4 starts with 4 for its 20 - by the game's own
seeds: twice a second a seed (VID 548) let fall from 80 over a random point of the map, away from its edges and, on a
map with water (`WATER_Z`, the rising water's level too), where the ground and the ground 100 px round it lie over the
water; `F548_15` grows a pumpkin where it lands on the ground and bursts it where it lands on something, so a seed that
does not take is followed by the next, up to ten seeds a pumpkin. Seeds rather than pumpkins made on the spot: they
come down and take or burst by the game's own rule, and the first ones grow as every other does. The place a pumpkin
grows back at (`F545_x/y/z`, 0, 0 before any is born, which would put one in the map's corner) is set to the seed's
point first - so a seed that bursts on something while fewer than two are about grows one there, on the ground
(`F548_15`'s own rule; seen once in the test: 4 grown from 4 seeds within 5 s on the sandbox, YES 20, then 8-11). The author's own placed pumpkins are the start
and nothing is sown; NO sows nothing. Water: the game's own seeds of a burst can come down in a lake - `F548_15` grows a
pumpkin wherever the seed comes to rest near the ground under it, the lake's bed too, and that stays as the original's -
but no seed is sown over water. Only the editor's scripts get it; the game's missions are not written. Nothing is
refused: a number out of range is kept within 1-999. Test file keys `pumpkins:` (0/1) and `pumpkins_limit:`.Checked in the test rig: see changes.md 148.

**A building's line** (2026-11-17, the maintainer's request and decision; `editor_edit.cpp`
`line_buildings`, `LineDrag`, `set_line_building`). A factory's exit line is two points, and the engine
pushes the new cars along the shortest way between them (`SetPushLine`); the editor's own line for a
factory (`building_line`) walks 140 px from the dead end and takes, at a switch, the branch nearest to
the spur's way. Since v0.2.12 nothing could change that branch: a line drawn by hand to the other branch
stayed the map maker's - not the factory's for its lights, its capture or its plan (the maintainer's
map "Vulcanic Uprising": before v0.2.12 the order of laying the track chose the branch). Now:

- *An end of a line is dragged.* In the Select or the Push line tool the button pressed within 10 px of
  a line's bar or arrow selects the line (as a click did) and drags that end: it follows the rail point
  under the cursor - the line it would be drawn in cyan, the status line saying what it would do - and
  let go there the line runs to it, one step of the history (`OpLineEnd` / `OpLineBegin`), keeping its
  flag and its BUILDING'S. The only refusal is the engine's: no way between the two points ("Can't
  PushLineFindDot") - the line then stays as it was; let go where it began it is only selected; any other
  end of the drag (another tool, a panel, the window left) leaves it. The line's lights go with it: the
  posts that stood as its lights (`post_owners`: its building's when it was the building's rule line, or
  the line's own) move to the places its new way gives (`line_posts`: red at the end, green at a begin
  that is joined on), a missing one is made and one too many deleted; a line without lights gets none,
  and a post's own line (a light's L line, a pair's - not a building's) leaves its post as it is. So a factory's exit is
  dragged from the branch the editor chose onto the other one at the switch, and its red light with it.
- *A line through a building is its line.* A factory's or repair point's own line is its rule line (the
  one `building_line` gives it where it stands, as before) or else a line through it: one that leaves the
  factory from the dead end it stands at (that rail point is the line's begin - a line ending there
  pushes trains into the factory, no exit) or that runs over the repair point's rail point
  (`building_dot`: its leg's point within 40 px) anywhere on its way - drawn by hand or with an end
  moved; on a line through several buildings the first met from its begin. A building has one line: its
  rule line first, else the first line through it in the editor's order (which a save keeps). A line of
  two buildings' rule (one standing on the other's place) is the first's by place (x, then y, then the
  objects' order; 647 - until then it was neither's, and the one dropped there got a second red light on the
  first one's); the other gets no line and no lights of its own there. A line through a
  building is the building's even when a post stands at its end as if it owned it (`owns`): a factory's
  exit with its red light at the end has that shape - POLIGON's own line, and every exit whose end was
  dragged with its light - so the building comes first, as for a rule line, and that post has no line of
  its own. A building's turn or deletion takes only its rule line and the lights of it - a line drawn or
  changed by the map maker is not erased by them, its lights stay with it -, and a building moved or placed
  where a line runs through it keeps that line (`MsgBuildingLineThrough`) instead of getting a second one. A
  move takes its rule line with its lights, and (647, since 2026-12-23) also its own line through it when,
  after the move, that line runs through it no more and is no other building's: the line and its lights
  (the posts `post_owners` gives that line) go in the move's step of the history, the building gets the
  editor's line at its new place, and the status line says so (`MsgBuildingLineLeft`). Before, such a line
  stayed with its two lights on the track the building had left - the maintainer's "the lights duplicate
  when moved along the tracks, or come off": on a map whose lines are not the editor's rule lines (a map
  from an older editor - the sandbox's repair point has a 350 px line -, a line drawn by hand or with an end
  dragged; l05 opened in the editor: its repair point at 1741,390 and both factories) every move away left a
  second set behind. A short move along
  the line, which still runs through the building, keeps the line and its lights where they are. A block
  moved, turned or mirrored with its rails (`change_selection`) takes a building's line with it only when
  the block's rails hold both its ends; else (647) that line - rule or through - goes with its lights in the
  block's step and the building gets the editor's line at its new place (`lines_left_by_block`). Turning a
  repair point round (R) turns only its rule line; a line through it is turned with the line's own R.
- *BUILDING'S: YES / NO.* The line's panel (the right button on it) has the row when the line runs through
  a building or was set to no building's; B on a selected line switches it. NO keeps the line from every
  building: in the editor it is the map maker's (no building's move takes it), in play no factory's exit
  and no building's capture line; the building it ran through has then no line, or the next one through
  it. The status line says " - no building's (its panel)". It is kept in the script as a comment after
  the line's call, `SetPushLine(...);   // no building's line` (`NO_BUILDING_MARK`): the engine reads the
  call alone, the editor reads the comment back.

What the runner takes as a building's line is the editor's answer: the settings' block has, beside
`push_bx/by/ex/ey[]`, `push_of_x[]` and `push_of_y[]` - the map point of the building each line is the own
line of, 0 for none (`edit_line_buildings`) - and the runner's `OwnLine(b)` is the line whose point is the
building's within 4 px. It replaces `FactoryLine` and `CaptureLine`, which guessed the line from its shape
(a factory's: a begin within 75 px; a repair point's: a begin within 240 px, a chord of at most 480 px
passing within 90 px of it), so a long hand line through a repair point was never its line in play, and a
line the map maker set apart could still be taken. `PlanExit` (the plan waits while a car stands on the
factory's exit) and `CaptureTact` read `OwnLine`; the editor's own `edit_factory_exit_car` (the factory
panel's `A TRAIN ON ITS EXIT`) reads `lines_of`, the same answer. A map gets it when it is saved again in
the editor (the runner and the arrays are written together); POLIGON's shipped script keeps its older
runner (`CaptureLine` by shape) until it is saved.

**The author's own script** (2026-11-25; `g_own_script`, `own_script_save` in `editor_mission.cpp`; a
modder asked how to keep the editor from filling his `.lgc`). The rule above was hidden: the editor
writes only its four blocks (`// <editor>`, `// <editor main>`, `// <editor arrivals>`,
`// <editor tact>`, each to its `// </editor ...>` line), a script without them is left as it is (its
title line and `BRIEF_HEADER` follow a custom map's name, nothing else), but a save under a new name
builds the new map's script from the template with the blocks - so a hand-written script could not be
saved under another name without being changed. Now Mission settings has a box, **The editor writes the
map's script (its marked blocks)**, ticked by default. Unticked, the choice is kept in the script itself,
where the editor keeps the map's other settings, so it goes with the map (export, a folder sent by hand):
the next save puts the line `// <editor off> ...` first (`OWN_LINE`; the line anywhere in the script counts,
so an author can type it in), and from then on a save writes nothing into the script - no block, no title,
no text file (`objectives.txt` ...): in place the file is left as it is, a save under a new name and Run
the level's copy get it byte for byte from the map the editor stands on (`save_map` passes it as `from`;
a copy written only when its bytes differ). The settings, push lines, orders and plans of such a map are
shown, not saved (`mission_managed()` is false, so the Push line tool says why and the building lines are
not taken or given, CONVERT is refused with `ArrOwnScript`); the SCRIPT page's note says so while it is NO, the status line when the map is loaded and on every save ("saved as ... - its script as it was").
The paths in the script are the author's: a copy under a new name still names the old folder's files where
the script does. Ticking it again takes the line out at the next save, and the blocks are written as before
(the push lines of `main()`'s block were read as the editor's all the while). Rename and Import under another
name still put the new folder's name into the script's paths and title (`exchange_renamed`), as for any map.
A map without the line - every map before - behaves as before. `LocoFix.log` gives the script's size and
CRC-32 when it is loaded and when an own script is saved; test mode's settings file takes `own_script: 0|1`.
The wholes (citadel, Charybdis, fly nest, crusher, Scylla) work on such a map all the same: the common
`maps\script\wholes.lgc` runs each kind the script does not work itself (editor-ground.md "Wholes on any map").

**The enemy's trains of the script** (`draw_enemy_trains`, `editor_edit.cpp`). The start trains
and the factory's queue (`start_trains*`, `level_queue_*`) are made by the AI while the level
runs (`TrainsTact.lgc`, `ai_events.lgc`), so the map has no object for them. On the held level the
editor marks them: the reinforcement point's icon in a red frame where a start train starts, a
patrol's way along the track (traced as a push line is) in red to a ringed far end, and the icon on
the enemy's factory (VID 102, army 1) for the trains it builds that attack; the mouse over a mark
describes it below the status line ("enemy train: light gun, patrol 1810,1061 - 1810,736", the
queue's with its time). The start trains are edited in File > Mission settings..., the queue in
an enemy factory's panel (its plan); the marks follow them at once.

The Push line tool (the strip, the rails under a green arrow) picks two points of the rail
network - the cursor's point is shown in cyan with its screen coordinates, which are also the
ones the dialog's patrol points take - the begin and then the end of a line, and checks it the
way `SetPushLine` (0x4346b0) builds it: both ends are the rail points with links nearest to the
given screen points (`RailMap_FindNearestDot`: x, and y against the point's y - z), the begin
needs a link ("Can't SetPushLine"), an end on the same point as the begin moves to its neighbour
nearest to the end, and there must be a way between them (`RailDot_Flood`: "Can't PushLineFindDot").
A line that would fail is refused with the engine's reason; the lines of a loaded map are checked
and logged too (`LocoFix.log`: "push line ... ok"). The lines are drawn over the track: green for
push_flag 1, yellow for 0, light blue for the script's own lines, each with a bar across the track
at its begin, a small arrow on every link pointing the way it runs and an arrowhead at its end, on a
dark outline (in their colours whatever the tool draws before them: a light's preview left the
device's specular light on and turned them white - see "Editing objects", the bar); the mouse over
a line names it in a status line, in any tool: its begin and end and
what it does (push_flag 1: the trains on it are pushed the way of the arrows and none may go
against them; 0: none may go against them, none is pushed). A click on an end of a line selects it - its bar or arrow, in the
Select tool too, where a line is an object like the others: it turns white, the status line names it
(its begin, end, what it does and whose it is - a semaphore's, a factory's or repair point's, the
level's entry or exit) while the mouse is over no other, and the right button opens its panel in the
game's style (DIRECTION: TURN ROUND (R), ACTION (T): PUSHES TRAINS / ONE WAY ONLY, DELETE (DEL)): T switches its flag
(a new line has 1: the level entry, factory exits, repair point legs; the level exit has 0), R (or E,
Ctrl+wheel) turns it round, Del deletes it - all undoable - and S puts its semaphores
the way the missions have them (MAP_RULES.md 7): a post faces the trains it is for and stands
24 px to their right, a red one at the line's end for the trains that would enter it against
its way, a green one at its begin for those it lets in (none at a dead end - a factory's); a line
that begins past the edge of the map (the level's entry or exit) has the pair at its end, moved
33 px into the map when the end is nearer the edge than 40 px; a post already standing within
30 px of such a place is moved, turned and coloured instead of a new one (the rule as the
sandbox's ten posts and the missions' stand).

Checked end to end in the game: from "EDYTOR MAP" (the template) a new mission - a main line from
past the south-west corner of the map to past the north-east one (18 rails), a junction with a
spur to the player's factory (direction 192, at the dead end), a spur to the enemy's factory, a fort
on the main line, the reinforcement's point past the edge, four push lines (the entry from past
the edge, flag 1; the exit pointing into the map, flag 0; both factory exits, flag 1) with their
semaphores put by S, money 500, an enemy train patrolling the main line, Polish texts and a
two-page briefing - saved as `maps\editortest\editortest.map`: `map_tool.py check-track` finds
no problem, the semaphores stand as the rule says, the script compiles; the map shows as
"PROBA EDYTORA" on the WLASNE MAPY page with its briefing, starts from its start button with the
objectives and the money, its trains run, `error.log` has no `R_MAP` or `LOGIC` line, and with
`MAP_WIN_TEST` the win comes with the map's own text. File > Play the map played it and came
back to the editor after the end screen. A variant with two trains of the factory's queue (one
patrolling), night and rain plays without errors too.

**Train arrivals** (`src/LocoFix/editor_arrivals.cpp` the panel, `editor_mission.cpp` the script,
`editor_edit.cpp` "arrivals on the map"). The missions bring trains from past the edge of the map
in a few ways: the player's reinforcement - `AddReinforcement()` of `reinforcement.lgc` makes
`player_reinforcement_train[]` at the place of the army-3 VID 5 locomotive that `ReinforcementInit`
takes away, at most `PLAYER_REINFORCEMENT` times, each mission calling it every 5 s when the player
has no locomotive (and, l02-l20, a neutral factory still stands); seven missions really give one
(l01-l04, l06, l08, l11; l04 sells it for 300) - and the queues of templates of l13 (the player's)
and l19 (both sides: times, nine entries with their push lines, "fewer than 3 locomotives" bringing
a train earlier, the enemy's trains given to the AI, the win and loss waiting for the queues).
`AI_REINFORCEMENT` and the text `EnemyReinforcementArrived` exist and are never used. The editor
follows l19's way. An **arrival** (`Arrival`, `editor_mission.h`) is the army, the cars, the entry (a
rail point: screen x, y and its z), the first time, the time between waves and their number (0: no
end), a condition (`ArrivalIf`: none, the player has no train / fewer than n / fewer units than n /
no factory, a neutral factory stands, the enemy has fewer than n trains, fewer than n attack, the
player pays n, the campaign's "no train and a neutral factory"; for a factory's plan also the player has more than n trains - code 11, after the others, so the codes of older maps stay, shown in the list beside fewer than n, GitHub issue #13; maps using it need v0.2.12 to be edited - the editor of v0.2.11 clamps an unknown code to 10 and saves the entry as NO TRAIN, A FACTORY OF ITS OWN) that either gates the time ("only
then", as l01-l13) or brings the wave earlier ("also earlier", as l19), the task after it (the
enemy's: `ATA_FIGHT`, `ATA_FIGHT_FORT`, `ATA_STANDn` at a point, `ATA_PATROLn` between two points -
the AI of `TrainsTact` runs them, only army 1 has one -; ours, the neutrals' and the pirates':
`ACT_MOVE` to a point on the train's first car once it is whole, a patrol - `ACT_MOVE` to its first
point, then `PatrolEngine` to the other end once a car of it is within 40 px of it (`ArrivalOnPoint`,
`MissionAt`: the train stops there with its front or its back, as `ACT_MOVE` brings it; the
arrays `arrival_to2_x/y[]` and `arrival_unit[]`, task -3) - or "stays", no order: in play such a
train stood behind the entry and held every later arrival at it, so the panel warns when another one
comes from there), the enemy's raids
(`ai_trains_random_task`) and the message (`ReinforcementArrived` / `EnemyReinforcementArrived` with
sound 100, the game's own texts).

In the script (`editor_mission.cpp`, "arrivals", has the details): `#define ARRIVALS n`, a train of
its own cars as `int this_trainNN[]={...,0}` - the authors' way of redefining a template, with a type
no template has (ones digit 4, 6, 7 or 8; the tens digit the kind the AI treats it as: 1x mortars, 2x
rockets, 3x airships, 5x flame, 6x landing, 7x the super weapons, 0x the rest; a template's cars as
they are keep its ATT_ type; never 4x, the AI's helpers, and never 81-84, 86-88, 91-94 or 96-98, kept
for the maps' authors - 580, `train_types.h`: 28 types in all, the next tens' after a kind's four;
given anew at every save; a number the script declares itself outside the block, `author_types` - not
one the game declares or a template's, so the sandbox's own cars of 0, 1, 10, 11 stay as they were - is
never given, and a train of the same cars as such a list gets its number with no list written; when
none of the 28 is left the save writes no script and names the trains, and Check the track names a
number the script declares twice or an own list of a number the editor gives) -, the posts and patrols (`ATA_STANDn_X/Y`, `ATA_PATROLn_*`, numbered
after the start trains' and the queue's) before `TrainsTactDeclares.lgc`, the columns
`arrival_army[]` ... `arrival_last[]` (each with a 0 after the last arrival) after it. The runner is
the block `// <editor arrivals>` after `header.lgc` - the same text in every map (`ARRIVALS_RUNNER` of
`editor_mission.cpp` and of `map_tool.py`, kept the same), so an exported map runs in any game -,
called from the block `// <editor tact>` after main()'s `TrainsTact();`. Once a second `ArrivalTry`
looks at each arrival: its time and condition; then it waits while a car stands on its entry's own track
(`EntryTrain(x, y, reach)`, LocoFix's function 150: from the rail point nearest the entry along the rails, both
ways, as far as the train needs - 48 px a car and one more, 180 px at least - `ARRIVAL n wave w waits at t s: VID
v of army a stands on its entry's track`, once a wave, and `... comes at t s: its entry's track is free` once after
a wait - not again at each try while the AI is full or the car is not made) or the AI has its 16 trains (`find_num()`). Till 2026-12-10 it waited for any car within 180 px of the entry
(`FindNearestSprite(GETSPRITE_CLASS+B_ENGINE, ...)`, as l13), so two entries on parallel lines closer than that - his
"Road to home": 112 px - held each other's trains: the second started only after the first had driven off. Two
arrivals at one entry still come one after the other, and a train of any army on the entry's track still holds it.
A map saved before gets the new wait when it is saved again in the editor (the runner is written on save, not
changed when a map loads); it needs a LocoFix that knows function 150.
It makes the cars (up to 30: the scripts' `temp_array`, which `arr_cpp` fills) in the army (behave | 1
for the other armies) the way `StartCreateTrain` (`trainstactfunctions.lgc`) and `AddReinforcement` make
a train: `Create` on an occupied place, where the engine lays the car on the nearest free track and
couples it (engine.md "How the cars follow") - the first car with `Create(vid, x, y+z, z)` on the entry's
rail point, each next one with `Create` on the place of the last car made (`arrival_head/car/at_x/at_y[]`).
The authors put every car on the one point, and the engine lays a new car behind the train's last car
only when it lies nearer that end, turning the train round when it lies nearer its first car - so their
way gives 20,5,20 as 5,20,20 and 5,20,25,80,85 as 80,25,5,20,85 (seen in play, on the reporter's entry
and on the map); on the last car's place every car is laid behind it and the train keeps its order. **The
cars' order** (the maintainer's report of 2026-12-09: arrivals "should always come in the order set in the editor,
not change their layout once the mission starts"): the panel's first car is the one that comes into the map
first, whatever the entry and its direction. The engine lays a car made on an occupied place at the end of the
train nearer that place, and the second car, made on the lone first car's middle, at either end - by the link
`Create` put the first one on, not the same at one entry each time -, every next car beyond it; a train came in
with its first car first or last: on Road to home (the report's map) the locomotive of 5,20,25,85 led at the entry
-159,329 but came in last at -177,-120 (the report's), the map's own 20,5,82 came in 82 first at -213,-132, and at
-142,-95 the first car led in the map as it was and came last once the test's arrivals were put in and the level
run from the editor; on foundry, past the north-east corner, 5,20,25,85 came in last at four of five entries. The
editor now decides the side from the rails when it writes the map (`edit_arrival_ways`, one `arrival n: entry ...`
line each in `LocoFix.log`): `arrival_in_x/y[]`, the rail point 48 px of track in from the entry the way the train
goes first - along the entry's line (the push line through it, which moves the train in, past the edge or on the
map); past the edge without one, along `entry_way`; on the map without one, along the shortest track to its point
(drives to a point, patrols - its first point -, the enemy's post) or, with none (stays, attacks: the AI's target is
known only in play), to the rail point nearest the middle of the map, where a way into the map leads
(`arrival_heading`) - and `arrival_out_x/y[]`, a point 8 px out along the entry's other link when the track there
takes the train while it is made: two cars where the entry's line pushes it in as it grows, else the whole train and
the first car's half (a train of 20 at Road to home's -213,-132, 71 px of track out and no line, ran out of it after
the second car, and the engine went on laying the cars at its other end, the first car in the middle). Otherwise
0,0, and the train grows the other way, into the map. The engine couples a car made beside a train behind the end
of it the car lies nearer (`Engine_AttachToTrain`), and one made on a lone car's middle at either end, by the link
the engine puts it on (`Engine_PutOnRails`: the link nearest the car's direction at the nearest rail point). So the
runner makes the first car on the entry's rail point as before and the second on it, 16 px from its middle out along
the line from `arrival_in` to the entry (`ArrivalNext`), and every next car on the last one's place, beyond it; the
first car comes in first. Where the train grows into the map it is made from its last car (`arrival_rev[]`,
`ArrivalRev`, `ArrivalCar` counting from the last car) and the second car 22 px in from the first one's middle. Tried
and dropped: 36 px (past the first car's half) - laid apart at times, not coupled (foundry, a buffer stop,
-213,-132); 16 px in - the second car went out at -159,329. The line is the entry's and not the first car's: the engine may lay the lone
first car a little way in (46 px on foundry's 3550,86, onto its `arrival_in`). Nothing is taken away for the order:
a second car that still lies the other way (`ArrivalInward`: nearer `arrival_in` than the first car, or not) is only
logged. (A first version took the two cars away and made the train again from its other end: `Destroy`, the
object's Delete, fires the engine's TrainDestroy event, and the game showed TRAIN DESTROYED! for an arriving train.)
The `made` line of the log lists the cars from the one that comes in first. The
runner's new lines use only the map's numbers and the units' places (`GetX`, `GetY`, `SizeTo`) in whole numbers,
nothing of the screen, the frame or the local player. A map saved before keeps its runner, and the order it gave,
until it is saved again (Run the level writes the new one). The arrivals' list kept its order and numbers after a
save and a load, in the old build too - the report's "layout" is the cars' order, not the list's.
The next car comes at once while the train stands, and while the entry's push line moves it (`ACT_GET_SPEED`)
only once the last car has left its place by 40 px, so a long train does not reach back past the end of
the track behind the entry: a lone car is not pushed (seen: the first car stood on the reporter's entry
until the second came), two are, and the cars are laid behind the entry - it needs the track of two
cars behind it (48 px each, engine.md "How the cars follow"), of the whole train where no push line moves
it. A car that did not couple (`ACT_IN_TRAIN` of the first car) is taken away and made again a second
later; after 30 s without a car the train goes as it is. It is taken away unseen (since 2026-12-09):
`RemoveCar(unit)`, LocoFix's extern 218 (`restart.cpp`), runs the car's Delete(1) as `Destroy` does but with the
World's script events off (flags 0x20000), so `Engine_Destruct` (0x406320) calls none of the script's UnitDestroy,
TrainDestroy (the game's TRAIN DESTROYED! for a lone car), TrainDestroyPower, TrainSplit, TrainCreated; the rails are
let go and the references cleared as before, and the destructor plays no sound and counts nothing. `Destroy` showed
the message once a second while a car would not couple; the old runner's ways of getting there - a car made beside
the lone first one where the track was short (seen with the second car 36 px in, 30 times a train) - and a train
standing at the end are what the log line `its car n did not couple - taken away` names. A map saved by this editor
and played in a game before it would log `Unknown extern Function 218` there and keep the car (read in the code,
not tried). Once it is whole and stands - pushed off the
entry's line, 30 s at most, as `OrderTry` waits for a train on a push line -, the runner registers the
enemy's train in `ai_trains[]` (as l19 and `TrainsTact`'s start), gives the others' first car its drive,
shows the message and logs `ARRIVAL n army a wave w at t s task k slot s cars <planned>` and `ARRIVAL n
made <the train's cars from its first one>` in `error.log` (with `- not whole: k of its n cars, sent as it
is` when a car never coupled; `lost` when a car was destroyed while it was made); a paid arrival is paid
as its first car comes. The runner of v0.2.9 and before made a car once the last one had moved 36 px
off the point and, after 5 s, on the last one: on the reporter's map (an entry past the west edge, issue
W2 of the stabilization patch) the lone first car stood for 5 s, the second came on it and the two were
pushed off, the third came after they had left - alone at the entry, not coupled - and got the drive,
so the log said `ARRIVAL 1 made 20,` and the 20,5 stood at the end of the push line. A map saved by such
a version keeps that runner in its script until it is saved again: Run the level writes its copy with
the new one (`mission_save` writes the whole block at every save), a map played from the custom maps page
runs the runner it was saved with - open it in the editor and save it once. `ArrivalsLeft(army)` counts the waves still to
come (those of a gating condition only while it holds); the template's win and loss wait for it. The
template (`map_tool.py new --script`) has both blocks, no arrivals and no reinforcement waves.
The editor sets no limits of its own: any number of arrivals, waves and trains in the factory's queue;
an arrival's train up to 30 cars (`temp_array`), a train of the queue up to 16 (the AI builds and
takes `ARR_LENGTH` cars). The Arrivals panel's list (its last rows) and a factory's plan (the row above its
line) name a limit of the game's AI only once it is reached: more than 10 patrols or posts (the rest attack), more than 16 enemy trains (they wait for a
free place in `ai_trains`).
**The runner's clock and lockstep**: the runner does its work "once a second" by game time - `ArrivalsTact` (the
block `// <editor arrivals>`) returns unless `OneTimeInSecond()` (`maps\scriptasefunctions.lgc`: true on the first
call more than 1023 ms after the last) and takes `t=(GetTime()-time_game_total)/1000`; `GetTime` (extern 157) is
`g_gameTime` (0x4a9d64). Out of a match `Game_Step` (0x41f3a0) advances it each step by the real milliseconds since
the step before (at most 71) times the game's speed; in a network match every step is the same 16 ms of game time
(lockstep-design.md section 4), so `GetTime`, `OneTimeInSecond`, the runner and the engine's own timers count steps
and land on the same step on both machines - the runner needs nothing of its own for a match (checked 2026-12-10;
the built-in maps of `maps\pvp.lst` have no arrivals anyway). A map saved with MATCH MAP on is in HOST GAME's list by
itself (lockstep-design.md section 2, "The maps"); the save says "in HOST GAME's list", or why not (a name with a
space, a letter with a mark, too long), and so does switching MATCH MAP on. The match function (`PvpApply`, the block
`// <editor pvp>`) stands below the arrivals' block, whose `ArrivalsTact` it calls only when the script has the arrivals' runner - every map the editor writes, with or
without arrivals to bring (the
script knows a function only below its body; a block an earlier version wrote above the arrivals' one is moved on the
next save). After the save of a match map the editor compiles its script once more as a network match compiles it -
`PVP` defined (`script_check_match`: `maps\script\pvp.lgc` opens as `pvp_on.lgc` for the check's thread alone), only
compiled, nothing run and nothing of the level held changed - and the SAVED notice and LocoFix.log say the first error
when the match branch does not compile, which otherwise only the match itself would show.

An editor map made before keeps its reinforcement and its blocks until the panel's CONVERT: the new
blocks are added at the next save (refused with the reason when `main()` has no `TrainsTact();` after
`header.lgc`), the reinforcement becomes two arrivals at its point (the first wave at the start, the
others when the player has no locomotive and has a factory of its own - `IF_OWN_FACTORY`, condition
10 of `MissionIf`, as the old template and POLIGON bring their second wave), driving where the marker's
order 33 sent it, `PLAYER_REINFORCEMENT` becomes 0 and the point locomotives go. The script's start
trains (`start_trains*`, which the AI makes when the level starts and the editor showed as marks on the
track) become trains of the map (`place_start_train`): the cars of their type as the map's script has
them (its own `this_trainNN[]` wherever it stands in the script, else the authors'), the enemy's, laid
from the start point along the track as a drag lays a train (the first car at the point), with the
order in their panel - `ATA_PATROLn` a patrol to the far end of its patrol, else an attack - which
`OrdersTact` hands to the AI as before; the arrays are written empty. Rebuilding a lost start train
(`start_trains_renew`, read only for the start trains by `ai_events.lgc` DepoFree) and its raids
(`start_trains_random_task`) are not kept: a train of the map has no such setting. The queue
(`level_queue_*`) is already the enemy factory's plan in a map that runs arrivals. All of it is one
step of the history (the start trains are in it: `Operation::start`). Until a map is converted, a left
or right click on a start train's mark opens the Arrivals panel with CONVERT (`start_mark_click`), not
the panel of the rail under it, and the status line says what the mark is. Checked in play on POLIGON
converted: the light gun train came out as 20,5,20 at 1810,1061 and the light mortar train as 25,10,25
at 1437,1299, both patrolled between the same points as before for 90 s (the AI's `STTEST` log of the
old and the converted map side by side), the queue's first train was queued at 240 s and the AI took
it; SANDBOX_DRIVE_TEST (points 0-4 reached, the enemy's 6 cars taken away first), SANDBOX_WIN_TEST
(VICTORY) and SANDBOX_LOSE_TEST (DEFEAT, no second wave without a factory) pass.
`game/maps.new/sandbox` is POLIGON so converted (its map and script). A campaign mission or the sandbox (no editor blocks) shows
the reason only. A script edited outside the editor so that it lost `TrainsTact();` is saved without
the arrivals, unit limits and later units; the editor keeps them and says so in the status line. The marker locomotive's panel (VID 5, army 3) shows what it is in play - "ours arrive
here" with reinforcement waves, "taken away at the start" without - instead of its parking army 3,
and opens the Arrivals panel.

**Capturing** on the maps of the editor (`CaptureTact` of the same runner). The campaign captures in
two ways: a fort or a mining plant by its event handler `F162_0` / `F165_0` (`ai_default_event.lgc`,
every map has it: a train of another army within 75 px and no gun left within 150 px - none needed
for a neutral one), and a neutral factory or repair point only by the calls `LDepoCapture` and
`LMasterCapture` (`Captures.lgc`) that each mission makes in its own `main()` for its one such building
at a point of its own (MAP_RULES.md 7, "Capturing a neutral factory or repair point", has the table): the
factory's point lies at the outer end of its exit line, where a train coming in stops at the light (the
line pushes out), the repair point's where trains enter its one-way leg; radius 50-150, the player's
trains only, and a building taken stays the player's. So a map made in the editor, with none of those
calls, never captured those two (and `LDepoCapture` takes once "the" factory of army 2 or 0, which on a map
with the player's factory can be that one). `CaptureTact` (v0.2.0 to v0.2.11) took every neutral factory
and repair point when a train of the player's came within 100 px of the building's middle - but the editor
puts a factory 22 px inside its dead end with a 140 px exit line and a red light at its end, so a train
driven to the factory stops at the light about 120-170 px from its middle and nothing happened (issue of a
player on Discord, 2026-11-13; reproduced on main: the engine stopped 15 px from the line's end, 167 px from
the factory, which stayed neutral). Now `CaptureTact` takes a neutral factory when a car of the player's
comes within 90 px (`CAPTURE_FACTORY`, the missions' median) of the outer end of its own line, a neutral
repair point within 50 px (`CAPTURE_REPAIR`, the missions' most common) of the begin of its own line, and
either within 100 px of the building as before. It is a radius, not a stop: a train passing within 90 px of
the light takes the factory too, as the missions' radii (up to 150 at l07, l16) do. The runner reads the
lines from `PUSH_LINES`, `push_bx/by/ex/ey[]`, which the editor writes into the settings' block with the
arrivals' arrays - the same lines as main()'s `SetPushLine` calls, in the screen's points (y less the
height). A building's own line is, since 2026-11-25, the editor's answer (`OwnLine`, `push_of_x/y[]`: "A
building's line"); until then (`CaptureLine`) it was one of the shape the editor gives it: a factory's begins
within 75 px of its middle (`building_line` takes the dead end within 40 px of a point 22 px behind the
middle; rail and ground heights apart add a little) and its end is farther from it than its begin - the
nearest such begin; a repair point's begins within 240 px of it, is at most 480 px from begin to end and
passes within 90 px of it - the nearest such line. The editor's repair line follows the track 120 px each
way and stops at the first point past that, so a rail more (up to about 87 px) can end it; on a track
that curves within those 120-210 px (a radius of 250 px) the building stands about 80 px off the straight
from begin to end (the review of 2026-11-14 found the 30 px first used too tight there). Any other line - a light's, a level entry's, a
hand-drawn one, another building's - is not taken, and a building without a line of its own (no dead end
near, the line deleted with its rails, a map through CONVERT whose lines are elsewhere) keeps the 100 px
alone. The vector of a long line is halved until it is short before the products, so nothing passes 32
bits (a 1300 px line did). The trains are compared on the screen too: `CaptureTrain` walks the engine's
box round the point (`FirstInBox`, map coordinates, reaching 400 px further down since a car stands that
much lower on the screen than on the map by its height) and takes a car of class B_ENGINE and army 0, not dying (its
animation below ANI_DEATH, as the engine's `AskPlace` leaves dying ones out), whose GetX, GetY - GetZ lies
within the radius - so the height of the track at the light (a ramp, a bridge, high
ground) does not move the point. The neutral buildings are listed first and looked at after, so the units'
walk and the box's are never under way together. Without the arrays (a script written before) the runner
keeps the 100 px alone (`#ifdef PUSH_LINES`); POLIGON (`maps.new/sandbox`) has its six lines written in. The moment is the missions':
`PlaySFX(25)`, the green flash (in the player's colour since 2026-12-06, below) and `act_setarmy 0`, whose ACT_SET_ARMY fires the engine's `BuildingCapture`
event (`Depo_Action` 0x404984; `Unit_Action` 0x44d61f for VID 104), so `dBuildingCapture` shows
`DepoCaptured` / `MasterCaptured` - the runner called `BuildingCapture` itself too, a second message, and
no longer does; a `CAPTURE` line in `error.log` names the train and its distance. **The flash by the side**
(2026-12-06): on a map whose player plays the red side (PLAYER_SIDE 1) the player's capture shows the game's
own red flash of a capture, 0x990000 - the one `dBuildingCapture` shows when another army takes a fort or a
mine (the maintainer: the game has it ready, switch to it rather than mix a colour; a mixed red 0x600000 read
orange on grass). Green, yellow and black keep the missions' green 0x006000: the game has no flash of its own
for the other two, and their colour is the maintainer's choice still (CaptureColour; a map without PLAYER_SIDE
compiles the line Effect(eff_nuke,0x006000) as before, #ifdef PLAYER_SIDE / #else). EFF_NUKE's colour is
0xRRGGBB - the Direct3D vertex colour of Graphics_BrightenRect's quad (FVF 0xc4), blended DESTCOLOR + ONE three
times, so the screen is multiplied by (1 + colour)^3 at the peak and a flash can only brighten (a dark flash
cannot be made). Without SIDE_COLOURS (a game without armyside.lgc) the flash stays green. Since change 168 the colour's top byte asks LocoFix (side_flash.cpp) for a tint of the whole screen: the player's capture and, on our maps (CUSTOM_MAP), every fort's and mining plant's capture (ai_default_event_inherit.lgc.patch, SideFlash) flash in the colour the taking army shows - green, red, yellow, and for black a darkening. Since change 190
(2026-12-09) they are as light as the game's own green and come in and go as it does: the brightening is the
engine's own, of the game's strength for the case (0x60 for a factory or repair point, as the missions' 0x006000;
0xff for a fort or mining plant, as 0x00ff00), the green side is the game's own flash, and red and yellow hold the
channels they leave out back only as far as 0.6 of their value, by the brightening turned round, so the tint grows
and leaves with it (side_flash.cpp FLOOR; 0.45 one step stronger). The black side flashes the violet of its icons in
the state bar (armyside.lgc's bar colour; on the screen hue 285-294): a brightening only multiplies and grass has almost
no blue, so a violet built as the red turns grass pink-red; the dark violet (BLACK_FLASH 2) brightens red little
against blue (BLACK_VIOLET 0x4000FF, at the strength the colour gives) over the screen dimmed by the same curve, so
the light ground, the bar and glass show the icons' hue and the grass goes dark (1: the violet as the red, 0: only
dimmed). A map saved with the earlier black 0x03404040 flashes the same dark violet at strength 0x40.
Change 168 held them back to 0.15 within 100 ms, with a brightening of 0xA0 for every case, and kept them there
until 1.3 s: the screen filled with one colour at once. Other captures keep the
game's flash, on every side: a fort or a mining plant taken by any army but the neutrals (F162_0 /
F165_0 -> BuildingCapture -> dBuildingCapture of i_default_event_inherit.lgc) flashes 0x00ff00 when the
player takes it and 0x990000 when another army does - so on the red side the player's fort flashes green and
the enemy's red. Since 2026-12-06 (change 167, ai_default_event_inherit.lgc.patch, inside #ifdef PLAYER_SIDE) a map of the red side swaps them: the player's fort red, the enemy's green. Those colours are literals in a shared script of the missions, which a map's script cannot
reach: the compiler takes no call of a function defined later (Undeclared identifier), so a
BuildingCapture of the map's own, which must stand before header.lgc for i_default_event.lgc's
#ifndef BuildingCapture, cannot call the runner or even Effect (tried in the rig: the level did not load).
Recolouring them needs a LocoFix hook or a guarded change of dBuildingCapture. No script makes another army
take a factory or a repair point, and a repair point taking over wagons (Building_UpdateWorkshop) changes
the wagons' army, not a building's, with no flash. A repair point taking
over the enemy's wagons brought by the player's locomotive is the engine's own (`Building_UpdateWorkshop`),
on any map. A map gets the new runner when it is saved (a map with the arrivals' blocks: every map made
since v0.2.0) or by CONVERT in the Arrivals panel (an older one); a map saved now still runs in v0.2.11's
game (the runner is script; v0.2.11's editor, saving it again, writes its own runner and keeps
`PUSH_LINES` as an unknown define, harmless). Checked in play (rig, a 1024x768 map made in the editor:
Track tool main line and spur, a factory placed with army 2 - snapped to the spur's dead end with its line and
light -, an engine of the player's ordered to the factory): on main the engine stopped at the light, 167 px
from the factory, which stayed neutral; with the change, the map re-saved, the same stop captured it
(`CAPTURE vid 102 ... by a train at 434,376, 168 px from it`). A neutral repair point on the main line
(facing east, line 656 -> 940) was captured by a train driving through it, 180 px before the building at its
line's begin (main took it too, within 100 px, as the train went on through). With a build list set on the neutral factory
(5 20), F1 on it once captured queued a locomotive, which was built - the list survives the capture. The
released v0.2.11 game, a map saved by v0.2.11: not captured at the light (the player's report); the same game,
a map saved with the change: captured, with one message (`DepoCaptured`). The 20 missions pass. A neutral
factory placed in the editor starts with an empty build list (`copy_unit_state` gives the 14 units to the
player's only; every mission's neutral factory has a list), so the map maker must tick its units, or the
captured factory builds nothing. After the review of 2026-11-14 (a building's own line, the screen
compare): the same map re-saved, the factory taken as the train came into its light (30 px from the line's
end on the screen); a new map made in the editor wrote both buildings' lines, and its repair point was taken
by a train 1 px from its line's begin. Several lines, the arrays changed by hand on that map: a line
beginning 280 px away that passes 6 px from the factory and ends where the player's engine stands, a 5400
px line through the factory and a light's 70 px line ending at the engine - the runner before took the
factory in the first second (`by a train at 250,475, 403 px from it`), the new one never did (the engine
stopped at the light, 167 px away: no line of its own, the 100 px alone); with the factory's own line among
them it was taken at its light. The 20 missions pass. The second review (a dying car, a factory's reach,
a repair point on a curve): a repair point placed by the editor on the straight point after a bend (the
Track tool's run from a straight line into a 35-degree diagonal) got its line round the bend, 272 px from
begin to end with the building 30 px off that straight, and a train driving through took it at the line's
begin (3 px on the screen); the re-saved factory map was taken as before; the 20 missions pass. A dying car
was read in the code only. Not checked in play: CONVERT of a map without the
arrivals' blocks; a light on a ramp or a bridge (the test map is flat - the point does not use any height
but the car's own).

**The AI and the trains of an editor map - the review of 2026-11-05.** What the editor gives the trains,
read in the code and the scripts and tried on POLIGON copies: the Train arrivals panel (an army's train made
on a rail point past the edge at a time, n times, under a condition, then driving, patrolling or - the
enemy's - given to its AI as `ATA_FIGHT` / `ATA_STANDn` / `ATA_PATROLn`), a factory's plan (the enemy's
through the authors' queue and `DepoFree`, the others' car by car by the runner), the AI's knobs
(`LIMIT_ATACKERS`, the start trains' renew and raids, `CLEVER_ATTACK`), the trains of the map with their
orders (`OrdersTact`), the FACTIONS rules (fix 34: the neutrals answer only who hit them, the pirates fight
all) and the push lines with their posts (the post only shows the line; the line is what holds trains, for
every army). What was missing or wrong, and is done since: a train placed on a line that pushes got no
order (found too late - below); an order past a one-way line looked like a train doing nothing (the editor
now names the line); no train of any army could be let through a line (fix 35, the neutrals' and pirates'
red lights); a lost train of the map was never built again (the start trains' renew did not survive
CONVERT - "Rebuilt when lost" below); no order to attack a given object, no delayed start, no way to let the
enemy fire at neutral trains ("A target and a start" below); and the panels had no word on what their rows
do (the status line now says it for every row of the object panel, the Arrivals panel and a factory's
panel, "The panel" below). Left as it is: the start trains' own renew and raids in a map not converted,
the AI's own linkers (`BuildLinker`, a locomotive the AI builds to fetch a lost train's wagons - seen
leaving the enemy factory in the tests), and the AI's fixed limits (16 trains, 10 patrols and posts).

**The trains' orders** (`editor_edit.cpp` "trains", `OrdersTact` of the runner). A train of the map has
an order in its object panel, kept with its first car in the editor's state (undoable) - the same kinds
as the arrivals' and the factory queue's: in a map that runs arrivals, ORDERS: NONE, DRIVE TO... and
PATROL... for ours, the neutrals' and the pirates' trains, NONE, ATTACK, GUARD... and PATROL... for the
enemy's (its AI: `ATA_FIGHT`, `ATA_STANDn`, `ATA_PATROLn` between where it stands and the point, with a
train type of its cars); in an older map the patrol alone, as `PatrolEngine` lines in `main()`. The
block's arrays `ORDERS`, `order_vid/x/y[]` (the first car, as it stands), `order_task[]` (-2 drive, -3
patrol, an `ATA_` task), `order_type[]`, `order_to_x/y/z[]`, `order_from_x/y/z[]` (below) and the runner's
`order_unit/state[]`; `OrdersFind` runs on the level's first frame and finds each train with
`FindNearestSprite` (20 px), `OrdersTact` once a second gives each found train its order and logs `ORDER n
task t train 1 slot k at <s> s at <x,y>` (`train 0: none at x,y` for one not found).
**A train placed on a light's line did nothing** (the maintainer's report, reproduced on a POLIGON copy):
before 2026-11-05 the runner looked for the trains at its first 1-second tick, and a train standing on a
line that pushes (push_flag 1 - a factory's exit, a repair point's leg, an editor post's line) had been
pushed on by then - `ORDER 1 task -3 train 0`, the train at the line's end with no order. Now it is found
on the first frame, and the editor writes the end of such a line as the order's start (`order_from`,
`edit_train_patrols` / `pushed_to_end`): the order waits until the train has stopped there (within its
length and 40 px, `ACT_GET_SPEED` 0; at most 30 s), so a patrol runs between that end and its point (a
patrol from a point inside a factory's spur could never come back into it: the line forbids it) and the
enemy's AI patrol gets that end as its first point. The second way a train "does nothing": an order whose
point lies past a one-way line the train may not enter (`RailDot_CanPass`) - the engine drives to the point
nearest to the goal it can reach and stops at the line. The editor walks the network as the lines allow
(`reachable`, every link both ways but against a line, the red lights of `PASS_RED_LIGHTS` counted - in
play a factory's exit line keeps the rule for every army since 2026-11-10, changes.md 35, which
`reachable` does not know yet; a reversal's room is not) and says it when the order is given and in the ORDERS row's tip ("319,1000 cannot
be reached: the one-way line 319,936 -> 319,1061 is in the way - the train stops at it"; the line named is
the one without which the point would be reached), and "it stands on the line ..., which pushes it to ...
first". Checked in play: a neutral train on the player's repair point line with a patrol - found, ordered at
1 s, two rounds of the loop in 60 s; one in the player's factory spur with a patrol to the main line - found,
pushed out, ordered at 3 s past the spur's end, three rounds in 65 s (with the old runner: `train 0`, it
stood at the line's end); one ordered into the factory spur - the warning above, and in play it stopped
at 319,1184, below the line's end. A train the AI gets must be armed: a bare locomotive is made a ram (`ATA_CLASH`)
and waits. Checked in play: the enemy's trains with a gun car went to their post and stayed, patrolled
between their two points and drove at the player's train to attack it; ours drove to its point and
patrolled. Test mode: `order: vid x y drive|patrol|attack|guard [to_x to_y to_z]` lines of `M<file>`.

**A target and a start** (2026-11-05). What else the engine does for a train cheaply, and the scripts
can tell it: `Action(train, ACT_ATTACK, object)` (the player's own attack command: COM_ENGINE_ATTACK, the
train drives to shooting distance of the object and its turrets fire at it - for any army, outside the AI)
and simply waiting. A train's panel (a map that runs arrivals) has TARGET: PICK... - the next click takes a
unit or building of another army, a fort's or a mining plant's first gun for the host (the host has no hit
points) - which replaces its other order (`TASK_TARGET`, `order_task` -4, the object found at the start by
its VID `order_tvid` and place, 30 px): `OrderTry` gives ACT_ATTACK and `OrderTarget` watches it (state
3) until the object is gone, then the enemy's train goes to its AI to attack (`ATA_FIGHT`), the others'
stays; and STARTS: AT ONCE / AFTER n S (`order_wait`; - + by 10 s, with Shift by 1 s - issue #13: to the second, so that
trains with orders can be kept apart; the runner counts whole seconds once a second, `t` of `OrdersTact`, so a
second is exact - checked on a POLIGON copy: the order set to 13 s began "at 13 s") for any order: the train stands until
then. A train with a target is not rebuilt (the AI's queue has no such task). Checked in play on a POLIGON
copy: a neutral train 5,20 stood until 20 s, drove to the enemy fort and destroyed the gun it was told to
(hp 40, 30, 15, 5, gone at 55 s, `ORDER n target gone`), then stood; the enemy's patrolling train told to
attack the player's factory drove round to the factory's spur and fired at it. Per army, beside the red
lights and the AI's knobs: the enemy factory's AI screen has NEUTRAL TRAINS: FIRES / ONLY WHEN HIT
(`AiKnobs.neutral_trains`, `#define NEUTRAL_TRAINS 1`, the runner calls `SetEnemyCanAttackNeutralTrains(1)`
- World flags 2, which `Object_FindTarget` and `factions.cpp`'s `may_target` read): with it the neutral
train above was shot from 250 to 0 hp by the enemy on its way, without it not once. The same value is on the ENEMY
page of Mission settings, under ATTACKERS, as NEUTRAL TRAINS [FIRES] [ONLY WHEN HIT] (`R_NEUTRAL_TRAINS` in
editor_mission_panel.cpp; 2026-12-19, a player's report: a map without an enemy factory had nowhere to set it) -
one value, two places to set it, each a step of the history; the saved form is the same
`#define NEUTRAL_TRAINS 1`, so older maps and the factory's screen read and write it as before. It was first
tried as a row of a neutral car's panel: that panel is full at 1024x768, a row more runs into the tool's bar.
NEVER is its third value (the maintainer, 2026-12-19: "where is the NO FIRE option?"): no gun of the enemy takes
a car of a neutral train as its target - not one its shell has hit, not an armed one that fires at it (the
neutral still answers; a map's author who wants that fight picks one of the other two), not a weapon that fires
at every army. An explosion beside the train damages it as before, and so does an order to attack it: neither
is the pick of a target. Stored as `#define NEUTRAL_TRAINS_NEVER 1` (`AiKnobs.neutral_trains` 2), a name of its
own and not `NEUTRAL_TRAINS 2`: the runner's `#ifdef NEUTRAL_TRAINS` would switch the engine's flag on, and a
game older than this would read the map as FIRES - the opposite. With its own name an older game reads ONLY WHEN
HIT (it knows no such line), an older editor keeps the line as the author's own and writes it back. The rule is
`army_target_rule` of the armies' roles (army_roles.cpp), the one function `may_target` asks for the enemy's gun and a neutral train's car
(or its turret): ANSWERS / FIGHTS / NEVER, the words of the armies' table that is to answer there. In a network
match it is not asked: army 1 is a player there. The AI screen lays the three choices on the knob's second row,
where the others name their script switch (46 characters a row do not hold them beside the label).

**A train's own NEUTRAL TRAINS** (the maintainer, 2026-12-19: "why can it still not be set per train as well?").
A neutral car's panel has THE ENEMY: [AS MAP] [FIRES] [ONLY WHEN HIT] [NEVER] under IN A FIGHT (`enemy_at_row`,
editor_edit.cpp; only for a car of the neutrals on a map of the editor) - one value for the train, set on any of
its cars for all of them, a step of the history, copied with the train. `army_target_rule` takes the car's value
first, then the map's: the same function, no second mechanism; an armed train at NEVER still answers whoever hit
it and is still not fired at by the enemy.
Where it is kept: in each car's own command stack, `{ACT_TRAIN_STANCE 175, value, 0, "Stnc"}` at its bottom
(`train_stance.cpp`), as a car's life and ammunition are (`unit_state.cpp`). The map's file saves the stack with
the object, so a map loaded again in the editor has the value with nothing to find by a place, and the script has
no line of it (the runner is not involved: it could name a train to LocoFix only through a function of ours, which
a game older than the map does not have). When a level that is played is loaded LocoFix names every such car to
factions.cpp and takes the command out of the stack. A car without the command is AS MAP: old maps are unchanged
and a train set back to AS MAP is saved as it always was. A game older than this meets the command when the car's
stack runs and logs an act it does not have, as with a car's life; the train then has the map's value.
What it does not reach: a train built again in a factory (REBUILT WHEN LOST, a plan's train) is new cars with the
map's value; a car coupled to the train later in the editor keeps the value it came with until the row is set
again (the row shows the value of the car the panel is of); in a network match no value is asked.
The panel's height: its rows were 41 px each whatever their number and the panel ended at the bar, so a car's
twelve rows already ran over the tool's rows above the bar at 1024x768 and over the bar at 800x600. Now
(`context_shape`) the panel ends at the top of the tool's rows and its rows are as high as the room lets them
be: 41 px while they fit, closer when they do not, down to the text's height with its underline (19 px); a row
of two lines keeps its two lines. Every object's panel is laid out so, not the cars' alone.
Not offered: "hold
until something happens" beyond the start time (each would be a condition of `MissionIf` on a train;
cheap to add per condition when wanted), the AI's aggressiveness beyond CLEVER ATTACK and LIMIT_ATACKERS
(the tactics scripts read no other per-army value), the pirates' and neutrals' own AI (they have none:
their trains do only what the orders and the arrivals tell them).
**Every army the same orders; guarding an area** (2026-11-05, the maintainer: every side can be given every
kind of order and keeps its own ways by default). A train's panel has ORDERS: NONE / DRIVE TO... / PATROL...
and FIGHTS: ATTACK / GUARD... / AREA... for every army; the enemy's ATTACK, GUARD and PATROL stay its AI's
tasks (`ATA_FIGHT`, `ATA_STANDn`, `ATA_PATROLn` - the default way of the enemy), the rest is the runner's:
-2 drive and -3 patrol (now for the enemy too, outside its AI), -4 target, -5 area, -6 hunt (ours', the
neutrals' and the pirates' ATTACK: the nearest hostile train of the whole map, one after another), -7 guard
(theirs: the point, 150 px). AREA (`TASK_AREA`, `order_radius`, `order_chase`) first held a post - the point - and
(it watches from the train's own place now: the next paragraph),
once a second, takes the nearest hostile train within the radius of it (`OrderFoe`: per hostile army a
`FindNearestSprite` of class ENGINE with that army's `GETSPRITE_ARMYn`, the nearest by `SizeTo`) with
ACT_ATTACK (`OrderArea`, state 5); back to the post with ACT_MOVE when the target is gone or - RETURNS, the
default - when the target is 1.5 radii from the post or the train 2 radii; with CHASES only when the target
is gone. The panel's AREA row: - n PX + (50 ... 2000, steps of 50, with Shift 10: `order_radius_step`, changes.md 430) and
RETURNS / CHASES; the selected
train's area is a ring of dots in its army's colour round the post (a GUARD of the others' too, 150 px).
Hostile follows the FACTIONS rules (`OrderHostile`, `OrderPeaceful`): ours and the enemy fight each other, a
peaceful army (the neutrals by default) attacks nobody first and is attacked first only by an army against
all sides (the pirates) or, its trains, by the enemy with NEUTRAL_TRAINS - so a neutral's AREA reacts to
nothing unless its army fights all sides. REBUILT WHEN LOST is now for every army and order: the rebuilt
train gets its order again from the order's runner (`PlanReorder`; the enemy's train of a non-AI order is
taken out of the AI's slot), ours from the player's factory. A map saved before keeps its own runner and
arrays; a save writes the new ones (`order_radius`, `order_chase` only matter for -5 ... -7). Checked in
play on a POLIGON copy: the enemy's train on the east line guarding 450 px round where it stood (RETURNS)
attacked the player's patrolling train each time it came within the area (12, 41, 69 s; 340-443 px from the
post) and went back to the post each time it left (19, 49, 77 s); with CHASES it followed the target west to
1178,1330, came back when it was gone (57 s) and took the next one at 68 s.

**AREA watches from where the train stands** (2026-11-05, the maintainer: AREA went to its point like
GUARD and clashed with it). GUARD (-7) goes to the point and holds it; AREA (-5) does not move: the area
(`order_radius` round `order_to`) can be anywhere - in the editor a click off the track takes the ground
point under it (`map_point`), near a track the rail point as before - and the train watches it from its
own place, where it stands when it first gets the order (after a pushing line; a train built again
drives back to the lost one's place, "Rebuilt when lost"): `order_home_x/y`, two arrays of the runner the save writes (zeros, filled by `OrderTry`; the hunt's
place is its start, the guard's its point). Once a second `OrderArea` takes the nearest hostile train
within the radius + 120 px of the area's centre - one coming near is taken before it is in - and lets it go
at the radius + 240 px (RETURNS; the second margin so that it does not turn back and forth at the edge),
CHASES only when it is gone; then it takes the next hostile train in the area, else it drives back to its
own place (ACT_MOVE `order_home`; a train attacked again on its way back keeps that place). A lost train is
logged (`ORDER n area: the train is lost`). The guard keeps its old rule (1.5 radii, the train 2 radii
from its point). The editor draws the selected train's area as before - the ring in its army's colour -
and a line of small dots from its first car to the area's middle; the AREA row is unchanged. Checked in
play on a POLIGON copy (Polish, 1024x768, the bottom line's mortar train made ours patrolling west, the
east line's gun train watching 150 px round 700,1299 from 1810,1128): it stood until the patrol came
260 px from the centre (9 s), went back to 1810,1128 at 25 s (the target 400 px off), was taken again on
its way back at 35 s and back at 42 s, again 53 - 95 s; a patrol turning 240 px from the centre (in the
margin, never in the area) was attacked at 254 - 266 px (10, 25, 42, 57, 74 s) and let go each time, one
turning 310 px away caused nothing in 70 s; with CHASES and the roles swapped (the mortar train watching
1810,700 from 1437,1375) it set off at 3 s (238 px), followed, took the next car at 85 s and was back on
1437,1375 at 100 s once the train was gone. In the editor: AREA... and a click on the grass set the area
on 1550,930, the ring there and the dotted line from the train.

**A patrol at an enemy** (2026-12-10, `OrderPatrol` of the runner, `editor_edit.cpp` `patrol_fight_row`; the
maintainer's question whether a patrol chases or returns). Before, a patrol of ours, the neutrals' or the pirates'
never left its route - `PatrolEngine` (COM_ENGINE_PATROL) drives to and fro and the guns fire in passing (in the rig
72 s beside a firing enemy, never off the route) -, while the enemy's patrol is its AI's (`ATA_PATROLn`): it goes
after a hostile train near its route's ends and comes back. On a map that runs arrivals the train's panel now has AT
AN ENEMY: KEEPS ITS ROUTE / RETURNS / CHASES, with the distance (- 300 PX +) for the last two. Stored as the order's
`order_chase` (0 the army's default - KEEPS ITS ROUTE, the enemy's RETURNS, its AI's as before -, 1 CHASES, 2
RETURNS, 3 KEEPS ITS ROUTE) and `order_radius`, written only when the choice is not 0, so an old map's arrays stay as
they were (its script, written again at a save, carries the new runner all the same). The enemy's patrol goes to its
AI only with 0; its other two are the runner's. The runner's order states 7 (on its route), 8 (after a target) and 9
(back to its route): from 7 or 9 a hostile train within the distance of the train (`OrderFoe`) is attacked
(`ACT_ATTACK`) and the place where it left the route kept (`order_leave`); RETURNS lets the target go once it is 240
px past the distance from there and takes no other one farther than that from there, CHASES once it is gone; then the next one within the distance, else `ACT_MOVE` to
the nearer end of the route, and from there `PatrolEngine` to the other end (from a place between the ends it would
shorten the route). LocoFix's error.log names each step ("ORDER 1 patrol: attacks VID 20 army 1 at 18 s, 341 px from
the train at 1095,1375", "back to its route", "on its route again"). Checked in the test rig (ts6, ptest: the mortar
train of ours patrolling 1437,1375 - 700,1299, the enemy's gun train driving to 1250,1249 and stopping on the
parallel track at 1344,1325, the distance 400): KEEPS ITS ROUTE drove the whole route back and forth for 108 s as
before (807 - 1422); RETURNS left it at 18 s, stood at 1175,1375 firing, took the enemy's locomotive at 61 s and the
gun car again at 69 s, and at 105 s, the enemy gone, drove back towards the route's near end (1294 at 108 s); CHASES
left it at 18 s, crossed to the enemy's track at 69 s and followed it east to 1573,1325 until its own first car, the
one that holds the order, was destroyed at 105 s ("patrol: the train is lost"; the rest of the train then stands, as
with AREA). The patrols of the arrivals (`arrival_task` -3) have no AT AN ENEMY yet. The distance's - + go by 50 px, with
Shift by 10 (`order_radius_step`, as AREA's).

**A train's route and plan - the design** (2026-12-22, GitHub issue #13: "an exact planned route for a train? AI can
choose routes that cause clashes between trains" and "an action plan for a train: 1) drive to a place, 2) guard the
place, 3) delay, 4) attack"; changes.md 493 the route - built 2026-12-22 as below, except that a copied train does not
take its route along -, 494 the plan - not built yet: this paragraph is the design its build follows). Both are for the trains of the map with an order of the editor, in a map that runs arrivals (the
runner's `OrdersTact`); a map without the runner offers neither (CONVERT first, as for every order but the patrol).
The engine's route search (`RailDot_CanPass`, `Train_Update`) is not changed: the runner gives the train one goal
after another, and the engine finds the way to each, as it does for any order. The enemy AI's own trains (the
`ai_trains[]` of `trainstact.lgc`: start trains, the factory's queue, arrivals given to the AI) are no objects of the
map and get neither. **Byte for byte**: what is new is written only for an order that has way points or more than one
step - its own columns and the runner's lines marked WAY and PLAN (`arrivals_runner`, as FIGHT and CARGO are) - so a
map without them saves the same script as before, and a train of one step is today's train in the script and in play.

*The route (493).* DRIVE TO... and PATROL... get a row ROUTE: DIRECT / VIA n [+ POINTS...] [REMOVE LAST] [CLEAR]. + POINTS
takes clicks on the track as the order's PICK does (the rail point nearest the cursor, cyan), each one appended, until
Esc, the right button or a click on the order's own point ends it; at most 8 a step (`ROUTE_POINTS`; at the limit the
pick ends and the status line says `MsgRouteFull`). The train drives through them in order, then to the order's point;
a patrol runs start - 1 - ... - n - point and back the same way. The map shows the selected train's route as the
order's line is shown today, joined through its points, each with its number. The editor walks each leg with
`reachable` as it does the order's point and names the first leg that cannot be done in the ROUTE row's tip ("point
2 cannot be reached from point 1: the one-way line ... is in the way"). In the script (only with points): `WAYS n`,
`way_x/y/z[]`, `order_way[]` (the first point + 1, 0 none), `order_ways[]` (how many) and the runner's state
`order_leg[]`, `order_still[]`. The runner (WAY lines) gives ACT_MOVE to the leg's point and, at every call of
`ArrivalsTact` (as `PiecesTact`, not only once a second, so a train does not stop at each point), gives the next leg
as soon as the engine has ended the leg's move (its command no longer COM_ENGINE_MOVE) with a car of the train within
`WAY_NEAR` (200 px) of the point. Measured in the rig (2026-12-22, a mortar train at 64 px/s, proof
`train-plan-proof\493-speed`): a new ACT_MOVE to a moving train keeps its speed; the engine ends the move and brakes
about 160 px before the goal (the train stands about 110 px short of it, measured at the car the order found), so a next
leg given within a frame of that end keeps the speed (one sample at 60 px/s), one given a second late finds the train
almost standing (12 px/s) and costs 1.5 s to speed up again - hence every call, not once a second, and the end of the
move, not a distance of 40 px, which comes when it is already braking. So a way point counts as passed when the train's
front is still about 70 px short of it (rig, 2026-12-22: a 3-car train's next leg at 1165 for a point at 1000, its
front 96 px ahead): a point meant to take the train through a switch goes a car's length or more past the switch. A
patrol's two ends are not passed but turned at: there the next leg waits until the train stands (the first rig run
turned 150 px short of each end). A patrol with points is driven by the runner leg by
leg instead of `PatrolEngine`. The enemy's patrol with points is the runner's, not its AI's (as with AT AN ENEMY set);
its ATTACK and GUARD are the AI's and offer no route (the AI chooses its way; the tip says so). AT AN ENEMY RETURNS
or CHASES with points: back on the route at the leg it left. **A point not reached**: the engine stops a train short of
a goal it cannot reach - the nearest point it can reach, as for any order: a cut track, a one-way line, a semaphore
closed for its army (a flood, its own side's mine), a train standing in the way - or, the move given again, it shuttles
there (the rig, a track island: for 70 s and more). The runner counts progress: the closest the train has been to its
leg's point (`order_best`) not bettered by 16 px for 30 s (`WAY_GIVE_UP`) leaves that way point out for the next,
logging `ORDER n route: leg k to x,y not reached - no nearer than d px for 30 s, at x,y - on to the next`; standing
with the engine's move ended, it gets the ACT_MOVE again every 5 s (`WAY_RETRY`). Waiting - speed 0 with the move
still on (a red light, a train ahead) - starts the count again: a held train never skips its point (rig 2026-12-22,
`r493j-drive\red`: the bottom line's link closed for army 0 by `SetSemaphore(x, y, 4, 0)` for 45 s - the train stood
before it 40 s with the move on, no "not reached", and passed its point 4 s after the link opened). The order's own
point is never left out: a drive's route ends there, short of it, as today.
A train that drives onto an enemy's mine is the engine's (it is hit, as any train); one destroyed is lost as today.
Two trains of the map routed against each other on one track can still stand nose to nose - each leaves out its point
after 30 s, then the engine decides; keeping them apart is what the points are for.
In the editor: each point clicked, REMOVE LAST and CLEAR is one step of the history ("route"; Ctrl+Z / Ctrl+Y, rig
2026-12-22). A pick's end (`end_train_pick`) sets `g_order_task` back to none with `g_patrol_train`, so no later click
is taken as a route point (the three places that start a pick - + POINTS, TARGET's PICK, the ORDERS row's - each set
the task first). A copy leaves the route out (`clip_of` clears `State::way`): its points are the copied place's, so a
pasted train keeps its order (its point moved with the paste or dropped, as before) and has no route, on this map or
another. Check the track (`check_track_start`) logs every bad route; on screen the first one is said by the box A ROUTE
CANNOT BE DRIVEN when nothing else is wrong, by the status line beside THE EXIT IS CLOSED's box, and inside the start
message (`MsgCheckStartRoute`) when there are places to look at (the status line shows the last message only; rig
screenshots 2026-12-22, `train-plan-proof\493\r493-screens`). **An older editor** (v0.2.15-beta.4 and before) saving a
map with a route writes its own runner and columns: the route is lost and the train drives straight to its point, the
script compiles (played 2026-12-22, `r493-oldsave`); the line `#define WAYS n` it keeps as the author's is dropped
again by this editor (`WAYS` is on `OWN`; before, a second save of a route map had the line twice). The ROUTE row's tip
says so, as ON LEVELS' does.

*The plan (494).* A train's order becomes a list of steps; the first step is today's order (ORDERS, FIGHTS, AREA, AT
AN ENEMY, TARGET and ROUTE rows), written in today's `order_*[]` columns, so a game or an editor that knows no plan
still runs it. A step is any of the existing kinds - DRIVE TO, PATROL, ATTACK (the hunt; the enemy's AI attack),
GUARD, AREA, TARGET - or WAIT n S (the train stands: ACT_STOP; its guns fire as IT FIRES says). Each step ends: a
drive when the train has ended its route at its point (`WayNext`: `order_leg` 0) or, without a route, stands within
`WAY_NEAR` of it with the engine's move ended, or gives up by the route's rule (`WayCheck`: 30 s without 16 px of
progress, waiting at a red light or behind a train starts the count again - one rule for both, 2026-12-22); a target
when it is gone; WAIT after its time; the lasting kinds (patrol, attack, guard, area) after NEXT AFTER n s, or never
(WHEN DONE - for them: never). The end of the list: STOP (the train stands; an enemy's train leaves the AI), REPEAT
FROM STEP 1 (STARTS AFTER is not counted again), KEEP THE LAST (the last step goes on, its NEXT AFTER not counted -
the default, which is today's train). STARTS AFTER n S stays the whole plan's start. The runner (PLAN lines) keeps
`order_cur[]` (the step) and `order_since[]` (when it began: the second at which StepTact gave it, 637); when a step
ends it copies the next step's columns into the order's `order_task/to/tvid/radius/chase/type[]`, clears `order_home`
and `order_target` and sets `order_state` 1, so `OrderTry`, `OrderArea`, `OrderTarget` and `OrderPatrol` run it
unchanged. An enemy's step of its AI (ATTACK, GUARD; a PATROL without route or AT AN ENEMY only as step 1 - a later
PATROL step is the runner's RETURNS, chase 2) puts the train in an AI slot as today (`find_num`; with none free it
tries again every second, logged once - "no free AI slot" - and its NEXT AFTER counts from that first try, 637); when
the step ends the runner takes the slot back as `MissionDrop` frees it. A plan's train writes at most 200 lines into
the game's log (`PlanSay`, `PLAN_SAID`; the log is `logs\error<date>.log` in every game), then one line that says so
- its route's, steps', targets' and fire lines alike (a fire line asks `PlanSay` on a map without a plan too: there
it is a line marked FIRES_NOPLAN that writes every line); an order without a plan is not counted (637). In the script
(only on a map with an order of two steps or more; the runner's lines marked PLAN `\x0F` / NOPLAN `\x10`): `STEPS n`,
`step_task/to_x/to_y/to_z/tvid/radius/chase/type/for/if/if_n/way/ways[]` (every step of such an order, the first one
too, an order's steps together; a step's way points in the routes' `way_x/y/z[]` from `step_way` - 1, `step_ways` of
them), `order_step[]` (its first step + 1, 0 none), `order_steps[]`, `order_end[]` (the plan's end: 0 KEEP THE LAST,
1 STOP, 2 REPEAT), `order_cur[]`, `order_since[]`. WAIT is task -12 in the script (registered 2026-12-22; -10 and -11
are 498's). `step_if`, `step_if_n` are the hook for WAIT UNTIL: a step that waits for `MissionIf(if, n)` - the
arrivals' conditions list; with the triggers' code 13 (`IF_TRIGGER`, branch of 480-481) "a train enters a region" or
"a crate is taken" -; 494 writes them 0 and offers WAIT n S only, the condition comes as a choice of the WAIT step
once the triggers are in.

Not built in 494: FIRES AT A POINT (498) as a step - `step_task` takes -10 / -11 and the runner's copy carries them,
but the panel does not offer it in a step (control, 2026-12-22); WAIT UNTIL (the `step_if` hook, written 0).

*What interrupts a plan* - each rule is the one the game has for a single order:
- another army takes the train (capture, coupling): `OrderKept` drops the order for good (state 6) - the whole plan.
- the player gives the train an order in play (a train of ours; in a match either player's own): the plan is dropped
  for good, as an arrival's fight is ("The player's order wins": `OrderPlayer`, a line of every map with orders and
  older than the plan, through `PlayerOrder`, function 180) - a single order is dropped the same way.
- the train is lost and REBUILT WHEN LOST: the new train starts the plan from step 1, without STARTS AFTER
  (`PlanReorder` resets `order_cur` with `order_wait`); for an enemy's plan whose first step is its AI's, the new
  train is taken out of the AI's slot first (`PlanReorder` today leaves an AI task to the AI).
- repair: a train with an editor order is not sent to a repair point today, and the plan does not change that (the
  enemy's repair rules of task 469 are the AI's, for `ai_trains[]`). The hook, if a later rule sends such a train for
  repair: `order_pause[i]` - while it is set `OrdersTact` leaves the order alone; cleared, the step it was in begins
  again (`order_state` 1; a route from the leg it was on).
- an arrival's THEN and the factory's plan entries keep one task; a plan for them would use the same columns with
  the arrival's number - not in 494.
- RESTART MISSION loads the level and its script again: every plan from step 1. The game has no save in play (the
  engine keeps no save of its whole state, determinism-rules.md), so there is nothing to resume.
- a network match: the runner uses the game's time and the world's state alone, `t` and the per-call route check
  run at the same step on both machines (lockstep-design.md section 4), and `PlayerOrder` is marked in `mp_step` -
  both sides get the same steps at the same step. RESTART MISSION is off in a match.

*The panel.* The train's object panel keeps its rows; the order rows (ORDERS ... TARGET, ROUTE) are those of the step
chosen. One row more: PLAN: STEP [<] 2 / 3 [>] [+ STEP] [REMOVE] - with one step only [+ STEP] (+ STEP adds one after
the chosen step, a WAIT of 10 s, and chooses it; REMOVE not on the only step). With two steps or more two rows more:
NEXT AFTER: WHEN DONE (NEVER for the lasting kinds) / - AFTER n S + (the chosen step's) and AT THE END: STOP / REPEAT
/ KEEP THE LAST. WAIT is a choice of ORDERS from step 2 on, with a row of its own, WAIT: - n S +. So a train of 1
step has one row more than today (and ROUTE under a drive or patrol), a train of 3 or of 10 steps three more - the
same for 3 and 10; the list itself is the PLAN row's tip ("Plan: 1 DRIVE TO 1200,400; 2 GUARD 1200,400; 3 WAIT 20 S;
4 ATTACK; the last goes on. ..."), and on the map the selected train's steps' points are named "step 2", "step 3" ... At 1024x768 a
car's panel has about 15 rows and `context_shape` closes the rows up to fit (down to 19 px); 18 rows are to be
checked with `panel_rows_check.py` in all six packs at 1024x768 and at the interface x2. At most 10 steps a train
(`PLAN_STEPS`; + STEP is not shown then). The number field of task 479 types into NEXT AFTER's and WAIT's seconds (as
into STARTS), and into AREA's and AT AN ENEMY's px as today; points are only clicked. Every change is one step of the
history (the plan is in the object's editor state with the order, `State`); copy and paste drop the plan: a pasted
train has its order, step 1, only (`clip_of`). Test file: `order:` takes `via=x:y:z/x:y:z`, and `step:` / `plan_end:`
lines add steps and the end to the train of the `order:` line before them.

*Size.* For 50 trains of 4 steps, 2 of them with 4 way points: 200 steps of 14 columns (about 14 KB of text), 400
way points (about 6 KB) and the WAY and PLAN lines of the runner (about 8 KB) - the bytecode is to be measured in the
first build against the compile's 1 MB (the largest real map so far about 147 KB). An older game (v0.2.15-beta.4) plays
such a map whole: the plan is script, its only function of LocoFix is `PlayerOrder` (180), which beta.3 has. An older
editor keeps the first step of every order and the defines as the author's own, and drops the plan's and the route's
columns at its save - the trains then do their first step without a route (the rig, 494: so they do).

*Order of work.* First 493 alone (the route: rows, pick, drawing, `reachable` per leg, columns, WAY lines, help page
60, changes 493) - self-contained and smaller; then 494 on it (the drive's end the plan needs is the route's
standing-short test; help page 61, changes 494). Each with texts in six packs, the guides, and the proof in the test rig: the rows clicked as a
map maker clicks them, each interruption above in play, a map without them saved byte for byte, a match of two games
on a map with a plan, two runs logging the same steps at the same seconds.

**Fires at a point** (task 498, 2026-12-22; the maintainer: the order a tester found works, `ACT_COOR_ATTACK`, offered
to map makers; changes.md 447 measured it). A train's panel (a map that runs arrivals) has FIGHTS: ... AT A POINT... -
the next click takes the point of the ground the cursor shows (`map_point`, as AREA's, anywhere on the map), which
replaces the train's other order (`TASK_POINT`). What the engine does with one order (447, measured): given to the
locomotive, every gun of the train that reaches the point fires one shell and the order is over; out of every gun's
range the train drives along its track until one reaches it, fires once and stops; given to a gun (a car's
`ACT_GET_LINK`), only that gun fires and nothing moves - out of its range it drops the order. Mortar, cannon and rocket
car alike, the computer's army too, while driving too; a gun busy with an enemy fires at the point and takes the enemy
up again. So the order's rows are about repeating it and about range:
- SALVOS: - EVERY n S + (1 ... 600 s, by 10, with Shift by 1, as STARTS; 10 at first) and TIMES: WITHOUT END (0, the
  first) / - k TIMES + (up to 99) - the runner gives the order again every n s, k times or for as long as the order
  stands (two rows: one row of two - + pairs could not be told apart, by the test steps' `T` either);
- OUT OF RANGE: DRIVES INTO RANGE (the locomotive gets the order: the player's own forced attack) / STAYS (each gun car's
  gun gets it: a gun out of range does nothing, the train never moves);
- STARTS: AT ONCE / AFTER n S, as every order (`order_wait`).
The map shows the selected train's point as the other orders' points are shown (a square, the word "fires", a line of
dots from its first car), and, when no gun of the train reaches the point from where it stands, a ring of the longest
range of its guns round that gun (`point_reach`: `battleRange` of each gun's weapon, the distance on the map) - STAYS
then fires never, DRIVES drives; the click's message says so too (no gun at all: it fires at nothing). Help page 62.
In the script: `order_task` -10 (DRIVES INTO RANGE) or -11 (STAYS); `order_to_x/y/z` the point as the screen shows it
(x, y - z, z the ground's height there: the runner gives `ACT_COOR_ATTACK, order_to_x, order_to_y`, and since 448 the
shell lands on that ground on hills too); `order_radius` the seconds between salvos, `order_chase` the times (0 without
end) - the columns every order has, so a step of a train's plan (494) carries them without new columns. The runner:
`OrderTry` (after STARTS and the pushing line, as every order) sets `order_state` 10, and `OrderShoot(i,t)` once a
second gives the salvo when `t` reaches `order_home_x[i]` (its next second; 0 at the start, the column the save writes
as zeros) and counts it in `order_target[i]`; after the last one `order_state` 2 (done: the train stands, a plan's
step ends). `OrderSalvo(u,stay,x,y)`: DRIVES - to the train's locomotive (VID 5 or 10, else its first car without a
gun, else its first car - never the repair car 85 nor the brander 97, which would lay a mine or ram there); STAYS - to
each car's gun; a unit that is no train (a gun standing alone) gets it itself. A train built again (REBUILT WHEN LOST,
`PlanReorder`) starts its salvos anew. A train
lost or taken by another army ends the order as every order (`OrderKept`). The log: `ORDER n fires at x,y: salvo k at
t s, ammo a`. The runner's new lines are marked FIRES (one old line NOFIRES, `arrivals_runner`): only a map with a
train firing at a point gets them, so every other map is written byte for byte as before; an older game reading a map
with one runs that map's own script, so the order works there too. Deterministic in a match: the runner reads only the
world, once a second of the game's clock.
**For the triggers (481, `editor-triggers`):** a trigger that starts the fire is a STARTS condition: in `OrderTry` the
line `if( t<order_wait[i] ) return 0;` is where a condition `MissionIf(order_if[i], order_if_n[i])` (code 13, the
trigger) goes - for every kind of order at once, this one too. **For the plan (494, `train-plan`):** the step kind
FIRES AT A POINT is `step_task` -10 / -11 with `step_to_x/y/z`, `step_radius` (every n s), `step_chase` (k times);
the step ends when `order_state` is 2 after its k salvos; with WITHOUT END it is a lasting kind (NEXT AFTER m:ss).
A gun building (a fort's gun, a gun standing alone) has no order of the map yet - the orders are kept with a train's
first car (`g_patrols`, `edit_train_patrols`); the runner already takes such a unit (above), the panel does not.

**A captured train loses its order** (2026-11-21, the maintainer's report: trains that had a guard or patrol
order in the editor kept it after the player captured them). How the player takes an enemy train is the
engine's (the original's exploit, kept): its locomotive destroyed, the player's locomotive couples to its
wagons (`Train_HandleContact`: both trains' commands are cleared, attacks on the wagons are called off,
the script event `EnemyLinked` frees the AI's slot - the wagons stay the enemy's) and tows them; a repair
point the player's train passes takes the towed wagons over (`Building_UpdateWorkshop`, army 0 from then
on). The runner never looked at the army: an AREA, hunt or guard order (`OrderArea`) went on ordering the
order's first car - and so the player's whole train - with `ACT_ATTACK` and `ACT_MOVE`, and chose its
"foes" by the first car's army. Reproduced on a POLIGON copy (the enemy's 25,10,25 on the bottom line
watching 500 px round its place; a test script destroyed its locomotive and other wagon at 8 s, made a
locomotive of the player's 284 px west and gave it `ACT_LINK_ENGINE` to the wagon, then at 15 s the
player's order to drive to 674,950 past the player's repair point): coupled at 12 s, driving west at 112
px/s, then `ORDER 1 area: back to its place 1437,1375 at 22 s` turned the player's train round and `ORDER
1 area: attacks VID 5 army 0 at 28 s` - its own locomotive - left it standing at 954,1375 with
`COM_ENGINE_ATTACK` to the end of the run (113 s); the maintainer's SandStand log has the same lines
(`back to its place 1913,172 at 891 s from 1384,300`, then `attacks VID 90 army 1` once the repair point
had made the wagon his). Now the runner keeps, for each order, the army of its train when it is found
(`order_army`, a new array the save writes as zeros like `order_unit`; a train built again gets its
entry's army, `PlanReorder`), and once a second, for every order not yet done or watching (states 1-5,
2 included: a drive, a patrol, the AI's post or patrol), `OrderKept` asks `MissionOwner` which army has
the train now - that of a locomotive (VID 5, 10, 97) of another army in it, else the first car's own.
When it is another army's, the order is dropped for good (`order_state` 6; taken back later, the train is
not ordered again) and `MissionDrop` frees the AI's slot that holds the train (as `EnemyLinked` does) and
takes back a drive, patrol or attack command it still has (`ACT_STOP`; the coupling has cleared it
already, so in play it stops nothing). The log says it once: `ORDER n task t: the train is now army a's -
order dropped at s s at x,y, its command c`. A patrol of an arrival or of a factory's plan still on its
way to its first point (`ArrivalOnPoint`, `PlanOnPoint`) is dropped the same way (`ARRIVAL n: its train is
now army a's - its patrol dropped`, `ARRIVAL Fn: ...`) instead of being given `PatrolEngine` there. Not
touched: how a train is captured (the coupling, the repair point), a train the order keeps (its own army's
locomotive, e.g. the AI's linker), and a train already patrolling between its points (the engine's
`COM_ENGINE_PATROL` goes with the destroyed locomotive and the coupling: seen as command 0 after it). A
`REBUILT` train of the map dropped before `PlanAdopt` took it is adopted all the same (state 6 counts),
so its loss is seen and it is built again. Checked in play on the same POLIGON copy: dropped at 11 s
(`its command 0`), the player's order taken at 15 s, the train drove through the repair point (the wagon
army 0 at 28 s) and stood at its goal 674,939 to the end, no runner line after the drop; a runner patrol
(-3) and an AI patrol (`ATA_PATROL0`) of the east line's 20,5,20 captured the same way - dropped at 23 s
(command 0, the AI's slot already free), the player's drive taken, the trains the same as with the old
runner apart from the drop's line; the orders not captured (the bottom line's AI patrol, the AREA train
untouched) logged and moved as before. The maintainer's SandStand loaded in the editor, saved and run (Run
the level), with the editor before and after the change: the script of the run's copy grew from 134088 to
135834 bytes of code (the new runner, written at the save as before), and the 9 orders, the plans and the
arrival logged the same lines at the same seconds for 90 s. A map gets the new runner when it is saved
again in the editor; one not saved again keeps its old runner and the old behaviour.

**The armies' fight rules** (2026-11-05, the same request: every side keeps its own ways by default and can
be set otherwise). The roles' table (`army_roles.cpp`, armies.md; `factions.cpp` asks it) reads `#define FACTIONS_PEACEFUL <mask>` beside FACTIONS (bit n army n,
4 - the neutrals - without it; only the neutrals' and pirates' bits count: ours and the enemy always fight
each other): a peaceful army fires only at an army it holds a grudge against (one that hit it, `note_hit`,
now for any peaceful army), and is fired at first only by an army against all sides (a non-peaceful army 2
or 3), a weapon of flag 0x80 or, the neutrals' trains, the enemy with NEUTRAL_TRAINS. Only an object that can
answer takes a grudge - one with a weapon, its own or its turret's (2026-12-18, armies.md "Who answers a hit":
before, a shell meant for the player's train made the neutral cars of crates beside it targets for the rest of
the level); one without is never a target by a hit. A neutral's or a pirate's
panel: IN A FIGHT: ANSWERS ATTACKERS / ALL SIDES (`AiKnobs.peaceful`, one step of the history; the define
written only when it is not the default). IT FIRES (the armed members' behave bit 1) is now offered for
every army: a peaceful one's WHEN ATTACKED / NEVER, the others' ON ITS OWN / ONLY WHEN TOLD; AT RED LIGHTS
(fix 35) for every army's trains. The runner's hostility (`OrderPeaceful`) reads the same define, so an
AREA order of a neutral reacts only when the neutrals fight all sides. Checked in play on a POLIGON copy: a
neutral train guarding 400 px of the bottom line with the neutrals on ALL SIDES took the enemy's mortar
train 337 px from its post at 2 s, followed it east and came back at 53 s (`factions: ... peaceful armies
mask 0`); with the default it stayed on its post the whole run (mask 4).

**The money crate is no side in a fight** (2026-12-03, the maintainer's question with a picture: why does a crate
with money have attack settings?). The crate (VID 169) is picked up through the engine's targeting: its weapon (41:
60 px, army 3) makes a train of another army within reach its goal, and the script's `F169_8` then gives the player
100 for a train of ours (army 0) and ends the crate - for the enemy's (army 1) it ends with no money; a goal of
another army does nothing. So the crate's army decides who can take it, and its behave bit 1 is its pick-up. The
editor offered it every unit's rows: ARMY, IN A FIGHT (the pirates' rule, as army 3) and IT FIRES - whose NEVER
cleared bit 1 and made a crate nobody could take. And `factions.cpp` treated a crate as one of the pirates: with the
pirates set to ANSWERS ATTACKERS (`FACTIONS_PEACEFUL` 12) a crate of army 3 took only a goal it held a grudge
against - none. Checked in the test rig on POLIGON copies made by the editor before the fix (a locomotive of ours
on the top track, a crate 17 px from it), played; the money says whether the crate was taken:

| crate's army | pirates ALL SIDES (mask 4), before / after | pirates ANSWER ATTACKERS (mask 12), before / after |
|---|---|---|
| 0 (ours) | no / no | no / no |
| 1 (the enemy) | yes / yes | yes / yes |
| 2 (the neutrals) | no / yes | no / yes |
| 3 (the pirates, the game's) | yes / yes | **no** / yes |

Now (`in_fights` in `editor_edit.cpp`, `may_target` in `factions.cpp`): a crate keeps the engine's own test whatever
the fight rules of the map's armies (so it also no longer takes a neutral train as its goal, which paid nothing); its
panel has no ARMY, IN A FIGHT or IT FIRES row; a crate placed is always army 3, K (A until 2026-12-10) does not change it (`CRATE_ARMY`,
`MsgCrateArmy`); and a map opened in the editor has its crates of another army, or without bit 1, put back as the
game makes them (`edit_repair_crates`, said in the status line, kept with the next save) - a crate of army 0 could
never be taken by the player, and one of army 1 or 2 would be another rule than the game's. The rule for the fight
rows is the engine's: an object is a side in a fight when something can fight it - Object_FindTarget takes only a
sprite type of a unit (a weapon's kind 4, 8 or 12 matches it), with hit points and without the VID flag 0x20000 - or
when it has a gun of its own; the crate's weapon is no gun (nothing in objects.res says so: its own event does).
That leaves out also a neutrals' or pirates' decoration (sprite type 1 or 2) and a mine (flag 0x20000, no weapon);
the mine marker (VID 89, a unit's sprite type with 50 hit points) keeps the rows.

**The pirates for the player** (2026-11-21, the maintainer's decision): on a map with FACTIONS the pirates
look and handle like an enemy. The minimap draws them a dark grey, 0xff303030 (`minimap.cpp`; black at first, which hardly showed on the minimap's dark
green - changed 2026-11-29; at Minimap_Draw's two loads of
the colour it gives armies 2 and 3 - yellow - for their trains, buildings and factories; what is drawn stays
the engine's, so their other armed units are not shown, as for the neutrals). The player's mouse takes them
as the enemy (`factions.cpp`, `enemy_test`): the engine's four tests of army 1 - Player_HandleMouse's attack
test (an object of spriteType above 2: the attack cursor 5, far 6, out of reach 12, no ammo 1; the right
click attacks, ACT 0x20) and its repair point test (the enemy's repair point is a target, not a place to be
repaired at), Player_HandleInput's hidden objects (the enemy's mines are never under the cursor) and its
click (ACT 9, the answer of a clicked unit, not sent to the enemy) - take army 3 too. The pirates that answer
only whoever attacks them are attacked by the right click as well (the hit gives the armed ones their grudge;
the order itself needs none), so they get the attack cursor too. The money crates of an editor map are army 3
but are never under the cursor (the
engine's pick takes no crate) and the minimap does not draw them: nothing changes for them. The neutrals keep
the engine's tests (their trains can be attacked by a right click, their buildings captured), and so does a
map without FACTIONS - the campaign, where army 3 is the crates and the reinforcements' point locomotive.
Checked on the rig on a POLIGON copy with our mortar train, a pirate train, the pirates' factory and repair
point, the neutrals' factory and repair point and the enemy's fort: the minimap the old build's but for the
pirates' 42 pixels, yellow to black; over a pirate the attack cursor (5 near, 6 far; the old build's move
cursor 2, and over their repair point its repair cursor 4), and a right click made the pirate the train's
goal (command 28, its hp falling) in both fight modes - the old build moved there (command 23); the enemy's
towers and the neutrals' repair point (capture, 15) as before, and the same map without FACTIONS as before.
Mission 17's crates: the same cursor (2), click (a move) and minimap dots in both builds.

**View walls** (GitHub issue #14 point 2, a map maker's request, and the maintainer's decision of 2026-12-22: useful,
and clearly marked in the editor; built the same day, `view_walls.cpp`, `view_walls.h`, the editor's tool in
`editor_edit.cpp` "view walls", changes.md 500; its name from the maintainer: "ściana blokowania ostrzału / widoku",
in English "Wall blocking fire / view"). An invisible line a map's author draws so that units on one side do not see -
and so do not pick, fire at or drive to fire at - units on the other. *What the engine had*: no line of sight at all.
Every unit that fires on its own takes its target in `Object_FindTarget` (0x449ea0; called by Unit_Action four times,
Engine_UpdateAttack, Creature_Action, Avia_Wander, Avia_AttackGoal, Balloon_AttackGoal): the unit list of
`g_objectMap`, the weapon's `kind` as the mask of target types (`U_UNIT` 4, `U_AVIA` 8), the army test (`factions.cpp`,
0x449f7b), the octagonal distance against `detectRange` and `deadZone`, the weapon flag 2's 0x20 turn limit, then
`Object_CanSee(target)` (0x44b4a0) - a stub, `mov eax,1; ret 4`, the original's own unfinished place for this test -,
`Object_IsBetterTarget` and the spared trains (`unit_commander.cpp`, 0x44a120). A flying seeker without a goal
(`spriteType` 8, +0x6c clear) skips CanSee and the comparison. Firing is `Object_UpdateAttack` (0x44b4f0): turn, then
distance against `battleRange`; results 1 / 2 are "out of range" (a standing unit drops the goal and searches again, a
moving one goes nearer). A train's guns are kept in line with the train's order by Engine_UpdateAttack; a train
ordered to attack drives to "shooting distance" (`RailMap_BeginSearch`, `Train_GetAttackRange`; in `RailDot_Search`,
for COM_ENGINE_ATTACK / ONEATTACK, a rail point whose octagonal distance to the goal is within it and better than the
best so far is recorded by `RailSearch_Found`, 0x432e2a ... 0x432eb0; with none the route ends at the point nearest
the goal) and stops when `Train_GetGoalRangeState` (0x40b2c0) says 1 (Train_Update asks it at a point and at the
route's end, and for a standing train one frame in five: not 1 sets it moving again). The scripts know everything: the
AI (`trainstact.lgc`, `ai_*.lgc`) and the editor's runner choose with `FirstUnit` / `FindNearestSprite` over the whole
map or a radius and give `ACT_ATTACK` or `ACT_COOR_ATTACK`; `CanAttackEngine` (254) is a stub nobody calls. Nothing
stopped a shot or a target choice - shells fly and fall by gravity (`Cannon_Move`, `Cannon_Action`: path blocks and
the ground), buildings and relief stop no aim; the only "seeing" LocoFix had is the grudge's "within detectRange"
(`factions.cpp` `note_hit`). The game has no fog of war (a region's fog is a picture), so a wall hides nothing on the
player's screen and on the minimap; it changes only what units do. Of three ways - a wall as a polyline tested against
the sight line; an invisible placed object with a footprint (a new type in the map's objects, which an older version
keeps as an unknown object, many of them for a long line); a region kind "no firing across" (axis-aligned rectangles
saved in the map, a kind an older version does not know) - the first is built.

*Where the engine asks* (each site's bytes checked before it is written, "skipped view walls: unexpected bytes"
otherwise): `Object_CanSee` itself, so every target search of the engine obeys; the shot in `Object_UpdateAttack`
(0x44b792, after the range test: a goal not seen takes the engine's own "out of range" exit, 0x44b77b - so an order or
a script's `ACT_ATTACK` does not fire through either); `Train_GetGoalRangeState` (a goal in range but not seen from the
train's attacking car, else its first car, is not "in range"); the route search, twice: at 0x432e2a a point within
shooting distance ends the route only when the goal is seen from it, else the search goes on as for a point out of
range; and `RailMap_BeginSearch` (0x435180, hooked at its entry) gets a goal point of its own for an attack. A train
with an attacking car has no shooting distance to speak of (`Train_GetAttackRange` is 0 then, the distance 20), and an
attack's search has no goal point (`Train_Update` passes the engine's goalDot, 0), so its route ends at the rail point
nearest to the goal and the train stops on the way where the range test says 1. Behind a wall that point does not see
the goal: the first build's train (the test rig, case E below) drove there, could not fire, set off again and shuttled
back and forth. Now the train does one of two things, decided when the rail point nearest to the goal does not see
it: (1) a rail point sees the goal from the whole stretch of track within the train's length of it (its first car to
its last, octagonal, + 16; places every 8 px along the links, through the rail points beyond - the points of a straight
track lie too far apart to say it) and has the goal within the attacking car's reach (its gun's battleRange, as
Train_GetAttackRange reads it, or a mod's extra guns' longest - `car_guns_reach`: nextGun guns with shells in the
car's store, freeShots ones with none -, whichever is longer; a train with no attacking car: the longest reach of its
cars that can fire) less the
farthest that car stands from the train's front, either end leading (rounded up to 16 px: wherever the front stops
on the point, that car reaches the goal - a long train with its gun car last gets a nearer point): the nearest
such point (octagonal distance) is the search's goal point, the train drives there and stops on the way where its
attacking car sees and reaches the goal; (2) there is no such point - points see the goal but none within reach, or
none sees it at all (walled in all round) - : the range test drops the attack (`Engine_SetTrainCommand` with nothing,
0x4078f0, as Train_Update itself drops an order it finds no route for, 0x40b889) and the train stops where it is,
behind the wall, until its player orders it again. Shown in the test rig, the train's x and the tower's hp each second
(sheet `500-sciana-widoku`): case E (the cannon reaches 350 px octagonal, the nearest point that sees is 389 px off)
- before, the train shuttled between x 730 and 1035 and never fired; a first fix (the nearest point that sees, no
reach) killed the tower in 50 s but swung between x 1010 and 1320 all the while; standing at the nearest point that
sees left the train in the sight of a tower that outranged it (destroyed at 59 s, the tower at 35 of 40 hp); now
the order is dropped at once and the train stays at its start, unhurt. Case E2 (the wall 100 px shorter: a point in
reach sees) drives to x 964, stands and destroys the tower by 41 s. Case E3 (the wall 100 px longer: the track
sees the tower only some 500 px from it) and case F (walled in all round): dropped at once. An answer is a function of its key alone,
never of the order in which trains asked (16 answers kept, replaced in turn - which one goes changes only a later
answer's cost; all of them go when a rail point is released in play - a script's Destroy, Genocide, ReplaceUnit, act
134 or act 60, `dot_release` in engine_acts.cpp -, and one is used only while its point is still in the rail map's
list at its index and place, since the point count alone may come back the same and a kept point could be freed): the goal's 8 px cell (the point is chosen for the cell's middle, at most 4 px from the goal, half the
8 px step of the stretch check), the rail map and its point count, and the train's needs (`view_walls::needs_of`:
its length rounded up to 16 px, its reach, the reach less the car's place): two trains of different reach at one goal
get an answer each (case R: the cannon train drops the order, the mortar train beside it drives to x 1189 and
destroys the tower), a train whose length changes by a few pixels on a curve keeps its answer (a new one only where
a 16 px step is crossed: one more scan), a goal that moves costs one scan per 8 px cell it enters, a building one
scan. `tools/test_view_walls.cpp` tests the needs and the cells. Integers of the map only, the points in the rail
map's order.
The cost (LocoFix.log's `view walls: so far` lines, at the 1st, 2nd, 4th... scan, and at the level's end): a scan reads each rail point once - PERMAFROST
(3072 x 2304, one of the largest maps: 1298 rail points; the most track is SHEN-KA-DOO's and l15's, about 1.7 and 1.4
times as much) takes 90 us on average and 311 us at the longest; two trains chasing each other across a walled map
made over 128 scans in some 40 s, a building attacked one scan, the rest answered from the kept answers. A network
match on PERMAFROST with two walls and a train behind each (the rig, two games, 2189 and 15510 steps): every step's
hash the same on both machines, no desync. And the grudge of a neutral's armed bystanders
(`note_hit` asks `view_walls_see`: they answer a hit they see; the unit hit answers as before). Not blocked: a shell
already flying and its splash; an attack on a point (`ACT_COOR_ATTACK`, the goal the empty-VID marker - the player's or
a script's blind fire over a wall, which keeps mortars useful; shown in the rig: a mortar train's point order over a wall
lands 37 shells and fells a neutral tower in 17 s, as without the wall, while the same tower attacked as a unit makes the
train drive past the wall's end first, 33 s); flying units, as seekers and as targets, and anything
riding on one (they see over a wall; the engine skips CanSee for a flier already). Indirect weapons get no exception of
their own: no flag of a weapon tells a mortar from a gun (flag 2, gravity, is on most shells), and a list would have to
cover the mods too. Not asked either: `Object_Attack`'s immediate shot of a Linker (class 12) with a weapon - the
game's only one is VID 64, the outro's convoy (`maps\outro\outro.lgc`), no fight.

*The test* (`view_walls.h`): the walls are read once at the level's load into a table; on a map without walls every
hook returns at its first test and the level plays exactly as before - the 20 missions, the old maps, a match. The
segments are in whole pixels of the map (x, y; the height is not asked - a wall is a curtain of any height); the
seeker's and the candidate's places are rounded half up the same way (a double's compare and truncation, no rounding
mode asked); the answer is integer orientation tests in 64 bits - the same on every machine and at every frame rate,
the walls from the map's script, the places from the world, nothing from drawing. Both ways the same (A sees B exactly
when B sees A); a unit standing on a segment sees both sides of it and is seen from both; a sight line through a point
of a wall - a joint of two segments or an end - is blocked, so there is no gap at a joint; one along a segment from
beyond one end to beyond the other is blocked. One-way walls would cost one sign test, but they make a side that is
fired at and cannot answer - left out unless asked for. Cost: a test runs only for a candidate already in range; a
wall, then a segment, is first left by its box. Measured (`tools/test_view_walls.py`): 50 walls of 64 points (3150
segments) 0.26 microseconds a sight line, 4 walls (252) 0.03 - no grid is needed. The test compares 200000 random
cases, both ways, with an exact reference in fractions (blocked exactly when the two closed segments meet and neither
end of the sight line lies on the wall's segment) and checks the fixed cases above, the reading and the rounding (CI).

*Saved* in the script's `// <editor>` block, as the settings are: `#define VIEW_WALL<n> "x,y;x,y;..."`, one per wall
(the order of `n` is the table's; spaces and a `//` comment after it are allowed; a wall of fewer than two different
points or of more than 256 is left out with a log line), read at the level's load by `map_script_defines`
(`red_lights.cpp` takes the names starting `VIEW_WALL`). A count define such as `VIEW_WALLS` is not read. The game's
compiler keeps a define's line up to 4095 characters (`Script_ReadLine`, 0x4396a0: "Very long line" ends the run) and
expands a define only where its name is used - none of these is used, so they cost the compile nothing; a wall of 64
points of five-digit places is 833 characters, so the editor is to write at most 64 points a wall and split a longer
line into several walls. No object and no extern: a map without walls is written byte for byte as before, and an older
version reads defines it does not use - it plays the map as if there were no wall and logs nothing; only an older
editor saving the map writes its block anew without them. LocoFix.log names a level's walls as it loads ("view walls:
maps\x\x.map - 2 walls of 9 segments") and, when the next level loads, how many choices each kind blocked. Test mode
only, never in a network match: `LOCOFIX_VIEW_WALLS=off` leaves a map's walls unread (the same map without them),
`=log` writes the blocked choices to LocoFix.log (the first 200 of a level, then every 500th of each kind).

*The editor* (as built; the help's last page, 64 of 64 - its file edithelp63.txt -, appended so that no other page's number moves): a tool
of its own, `Tool::ViewWall`, the bar's entry `ToolViewWall` (icon frame 15, `patch_data.py`'s "view_wall"), in a cell
of its own no longer (the maintainer, 2026-12-22: "w regionie ma dać"): the Region tool's options row DRAW: [REGION]
[VIEW WALL] chooses it (`option_groups`; the entry stays, `hidden_entry`: no icon, no key, its place the Region
cell's, which stays lit), so the bar keeps its 20 cells. Before, it sat in a cell past the strip's right end (a row
over the strip, the first place, lay under the tools' option rows). The switch ends a wall being laid
(`wall_tool_left`, as any other tool) and a region's rectangle not let go. Drawing a region opens the region's context panel,
and a click outside that panel only closes it; a click on the DRAW row with it open closes it and switches at once
(WM_LBUTTONDOWN, before `context_click`) - before, the view wall took a second click. Clicks lay
the points: onto an existing point under the cursor, else onto the grid with Ctrl+G; Shift keeps each piece to one of
eight directions. Enter, the right button, Esc or a click on the last point ends it; a click on its first point closes
it round; a click on another wall's end joins the two (refused past 64 points); Backspace, Del or Ctrl+Z while laying
take the last point back. Not laying: a press on a point selects and drags it, a drag on the line adds a point there,
Del deletes the selected point (a point dragged stays selected; with no point selected Del does nothing but say so) and
Shift+Del the wall, and a selected end continues on a click on the map (a wall dragged down to one point is deleted,
and nothing stays selected: the index would name the next wall). File > Map size grows or crops the map at its right
and bottom edges, so no coordinate moves and the walls stay right; a wall past a cropped edge is kept (the objects
there go) - it blocks nothing on the map, and the editor no longer reaches it to delete it. The editor's mirror
(Ctrl+M) mirrors a selection of objects, regions among them; walls are not in a selection and stay. There is no
whole-map shift or mirror (mirrored.cpp turns one object's picture over). Each change
is one history step (`Operation::walls`, `commit_walls`); changing the tool or saving ends a wall being laid. Drawn in
`draw_overlay` only - the held level, never a played map nor a level run from the editor: a translucent violet curtain
24 px over the ground along the line, a dark-edged bright line on the ground, a dotted top edge, square handles (the
selected wall lit, the point under the cursor cyan, the selected one yellow), violet lines on the editor's minimap, the
wall under the cursor named in the status line. Saved in the `// <editor>` block (`settings_block`, `VIEW_WALL0..`
after the extras); a wall outside the block, or in a script without blocks, is drawn grey and is not editable; a new
map made from a script without blocks takes its walls in, as the push lines. Texts in the six packs (26 keys after
`ToolRegion`), the guide, MAP_RULES.md. Not done: the Select tool, a box selection, copy / paste and a block's move,
turn or mirror do not take walls (they are edited with their own tool only); there is no mark along the curtain besides
its colour. They are always drawn in the editor, as the push lines, the arrivals and the regions: the editor has no
switch that hides its helper marks (its one such switch is the height contours').
*What is not done, and what it would take.* The editor's own orders (AREA, guard, hunt: the runner's
`FindNearestSprite` within a radius, `OrderFoe`) and the AI's choice of a train to send (`trainstact.lgc`) still choose
by distance over walls; the train sets off and its guns fire only once they see. For a script to ask a wall it needs a
script function, and no number is free: `export.lgc`'s undeclared numbers are all LocoFix's now (engine.md "LocoFix's
own script functions"). Three ways, each with its cost: (1) give 254 `CanAttackEngine(engine, enemy)` - declared by
`export.lgc`, a stub that pops its two arguments and pushes nothing, called by no script of the game - its declared
meaning (1 when the engine sees the enemy and has it in range): no number taken, but a map whose script calls it, played
by a version before this, gets nothing pushed, and the call's use reads a missing value (the expression stack one short:
a wrong answer or a script error) - so the runner would call it only on maps with walls, which an older version then
plays wrongly; (2) one of LocoFix's own functions taking a "question" argument (one number, many questions - e.g.
`LanText`'s kind), which an older version answers as before, with no view wall question in it - the same break as (1);
(3) no script function: the runner's choice made in the engine (a hook of `FindNearestSprite` 0x420840 for the calls
of the runner only, told apart by their return address) - no script change, but a hook that has to know the runner's
code, which changes with the editor. (1) is the plainest if the maintainer accepts that a map with walls needs this
version or later.

**What a row does, and click-and-hold** (2026-11-05; `editor_rows.cpp` `PanelRows::tip` / `hold_area`,
`ContextRow.tip` and `LABEL_TIPS` of `editor_edit.cpp`, `ROW_TIPS` of `editor_arrivals.cpp` and
`editor_factory.cpp`). The status line at the top names what the row under the mouse does - every row of an
object's panel that has a tip (army, in a fight, it fires, at red lights, train, orders, target, starts,
rebuilt, a post's way, colour and line, a line's action and direction, height, delete), and the labelled
rows of the Arrivals panel and of a factory's plan entry (who, cars, entry, when, repeat, next, then, the
points, the train); an order the train cannot carry out puts the reason there in place of the row's words
(the ORDERS row). A train's panel is grouped by meaning: the army and its rules (army, in a fight, it fires,
at red lights - the last three are rules of the whole army), then the train (turn round, couple), its orders
(orders, target, starts, rebuilt) and delete. The maintainer's idea for the arrivals, the building menus of
the Anno games: a car icon or + CAR of an arrival or of a factory's train held down for 350 ms opens a strip
of the game's 14 factory units above it (two rows of seven, inside the panel's width), the status line names
the unit under the mouse, and letting go on one puts it in that car's place (or adds it at the end for
+ CAR) - one step of the history; a short click does what it did (chooses the car, opens the Vehicles
palette), letting go elsewhere nothing. The panels' `WM_LBUTTONUP` now reaches the rows (`panel_message`),
which keep the pressed area of the last frame (`press` / `release`). Checked in the game (Polish 1024x768,
English 1920x1080): the CARS and REPEAT tips in the status line, the train panel's tips and order, the strip
over arrival 1's second car with "Miotacz ognia (VID 90): pusc, by go tu wstawic", the car replaced by it
on letting go (undo 1), the factory entry's NEXT row.

**A number typed into a row** (changes.md 479; `editor_rows.h` `NumberInput` and `number_field`, `PanelRows::number`,
`Choice::input` of `editor_edit.cpp`; the maintainer's wish of 2026-12-19, "typing one's own value everywhere"). A
row's number could only be stepped with its - + (Shift a smaller step, changes.md 430). Now a click on the number
itself - not on its [-] / [+] - opens a small input in its place: the number lit with a cursor after it, in the
row's own font. The first digit typed replaces the number, the next ones go after it, Backspace takes the last one
away; a time (m:ss) takes "90" or "1:30" alike (both 90 s). Enter takes it, Esc leaves the number as it was, a
click elsewhere takes it too (and then does what it does there, so a click on the row's - or + steps from the
number taken), the right button leaves it. Taken, the number is held to the row's own limits - the ones its - +
already keep (LIFE 10-100 %, AREA 50-2000 px, a wave's time at least 10 s ...) - and the status line says so when
it was moved there ("3000 typed - the most this row holds is 2000"). Every row has an upper limit (589: a time in
seconds a day, a count 999, money 999999, ALL ATTACK's minutes 1440 - `ROW_*_MAX` in `editor_rows.h`), and the input
takes at most one digit more than it, 5 at least, so a number above it can be typed and is held to it. What the row stores is what its setter makes of the number (LIFE as the car's hit points, as a click of + does).
It is the same setter the row's - + call, so a number taken is one step of the history, as a click on + is; a number
not changed (Enter at once) is no step. One mechanism, described once: a row opts in by giving its limits and its
setter (`NumberInput`: the number now, min, max, whether it is a time, the setter, and a name that tells the rows of
a panel apart); `PanelRows::number` draws the opted number as a value that lights under the mouse, the object's
panel draws a choice with `input` the same way, and both show the input's text while it is open. While it is open
the editor's keys do not fire - digits and letters are shortcuts there: `edit_message` asks the input first, before
the music player, the panels and the tools, as Mission settings' typed line takes the keys before the editor's in its
window. The same guard as that line's and the palette's search: a character is typed only when its key went down
while the input was open (the click that opened it types nothing), and a key with Ctrl is never typed - it leaves the
input and goes on as usual (Ctrl+Z, Ctrl+Y); Ctrl+S and Ctrl+R are the window's own and come before the editor's
keys, as they do for Mission settings' line. Alt+digit and Alt+Shift+digit (the palette's favourites, change 492) wait
while the input is open: it keeps its focus and its typed text and nothing is picked or filled, where the palette's
search lets Alt+digit pick (editor-ground.md "The palette's favourites"). The input closes by itself, taking nothing, when two of the editor's
frames in a row ended without its row drawn (the panel closed, its screen changed, a level loaded:
`number_field::frame` at the end of `draw_interface`); counted in frames, not time: a screenshot or a slow
frame holds one longer than any fixed time would allow (250 ms closed it in the rig). Why in place and not the Win32 prompt the
editor uses for Mission settings' long texts: both panels draw their rows as texts every frame and know where the
number stands, Mission settings already types its lines in place in the same font, and a Windows box over the
game's picture takes the focus and hides the row it is for. The status line over a typable number says "A click
types a number: Enter takes it, Esc leaves it" (`TipNumberType`). Wired: the object's panel - AREA's radius, AT AN
ENEMY's distance, STARTS' AFTER n S (while it is not AT ONCE: there a click still sets AFTER 10 S, as before),
REBUILT IN, LIFE, AMMO, FRAME, PERCENT; the Arrivals panel - WHEN's AFTER and NOT BEFORE, WHEN THE PLAYER PAYS,
REPEAT's times, EVERY, a guard's area radius; a factory's panel - IN THE LIST's AFTER, AT MOST, an entry's time
(AT, AFTER ANOTHER, NOT BEFORE), WHILE's N, REPEAT's times, EVERY, and the AI's ATTACK AT ONCE, AGAIN AFTER, RAIDS FROM and A RAID
LASTS. Left out: RAIDS (its value is NONE, EVERY m:ss or EACH ITS OWN - no one number), ALL ATTACK (no effect on an
editor map, its note says so), Mission settings' own - + rows (a window of its own with its own typed line and
repeat), and the rows of the tools above the bar (no panel: the tools' keys are theirs).

**The templates** (TEMPLATE... in the Arrivals panel and in the enemy factory's queue) are the authors'
trains exactly, read from the game's own scripts when the list is first shown
(`mission_author_trains`, `editor_mission.cpp`): every `int this_trainNN[]={...}` of
`maps\script\TrainsTactDeclares.lgc`, named by the `#define ATT_...` before it, and every one a
campaign mission redefines before it includes that file (`maps\lNN\lNN.lgc`, lines that are not
comments; 107 different compositions with the 20 missions - the missions put the locomotive in the
middle or at the back, e.g. `{20,5,30,20}`, `{80,5,80}`). The cars keep the authors' order; a mission's
own is named "(MISSION n)". The missions' queues (`level_queue_trains`, `start_trains`, l13/l19's
`our_queue`/`enemy_queue`) take their trains from these types, so they add no compositions of their own.
The engine drives a train whatever the locomotive's place (checked in play: 20,5,20 and 20,20,5 drove
to their points), so the only rule is a locomotive somewhere in the train.

**The panel** (the strip's Train arrivals entry, a click on an arrival's entry or point on the map, the marker's
panel, Mission settings' ARRIVALS... on its PLAYER page) is drawn
in editor_panel.cpp's frame, in three screens. The list: each arrival in two rows of plain words
(number, army, entry, the first car's name and the number of cars; when and how often), a click
opening it, + NEW (the entry first, see **A new arrival** below), COPY n and
DELETE n for the one opened last, pages of five (every row stays above the button bar). An arrival, one thing a row: WHO (the four armies from the value column, or a character after the label where they do not fit there - German WER: took a second row, and a driving arrival's POINT: row fell into the button bar, 2026-12-09); CARS (the palette's
icons over three rows, in the train's order - on the left what goes for the whole train: + CAR opens the Vehicles
palette, which adds the car picked at the end and goes back, TEMPLATE... the list of the authors' trains of the normal
difficulty by name, the defence trains aside - they have no locomotive; a click on a car picks it, and the picked
car's own on the right: < n > moves it (n its place), + AFTER adds one right after it - the Vehicles palette's car or,
held, the units' strip's, the new one picked then - and REMOVE; see "The panel's rows"); ENTRY (PICK: the next click takes the
rail point nearest to the cursor, shown in cyan; "line ok" when a push_flag 1 line of the editor or
the script runs from it); WHEN - one choice of AT THE START, AFTER n s, WHEN THE PLAYER HAS NO TRAIN,
WHEN THE PLAYER PAYS n (the first time, or the condition `IF_NO_TRAIN` / `IF_MONEY` "only then" with
the first time as NOT BEFORE); an older map's other condition is shown as it is; REPEAT - ONCE, n TIMES,
WITHOUT END, EVERY m s (- + by 10 s, with Shift by 1 s, as every time of the panels: AFTER, NOT BEFORE, a
factory plan's AT and EVERY, REBUILT IN - `edit_time_step`; Shift reaches the editor's key state also while a
panel takes the keys); THEN and the POINT(S) (PICK; a patrol's two ends one after
the other); MESSAGE (ours and the enemy's) on the title's line at its right. The strip above the title names a real problem with the button that
mends it: no entry (PICK THE ENTRY), no track at it, no entry line - the line and its lights are one
thing (the posts own a line that ends at them, `edit_post_line` of the signals' side): with a pair of
posts within 400 px on the way in (`edit_posts_on_way`) LINE TO THE LIGHTS lays the line from the
entry to them, else PUT LIGHTS puts the pair the first place 50 px inside the map with its line
(`edit_place_entry_posts`); the entry row shows "LIGHTS x,y" once they are there (checked on a POLIGON
copy without the top-left exit's two posts and line, an arrival entering there: "! NO LIGHTS AT THE
ENTRY - PUT LIGHTS", one click, `entry line -195,149 -> 52,149 with its lights`, the pair at the map's
edge and LIGHTS 52,149 in the row; played, the train came in at 11 s and stopped at them) -, no locomotive anywhere in the train (ADD ONE), no point or no other
end (PICK IT), an endless enemy - the map is not won by destroying it - (10 TIMES), a train that stays
where the next ones come (DRIVE ON). The list's last rows: a limit of the game's AI once reached, the
authors' reinforcement to convert. The arrow at the bottom left, Esc and the right button go a screen
back, from the list they close the panel. Each change is one step of the history
(`edit_commit_arrivals`; Ctrl+Z / Ctrl+Y reach it while the panel is open). The entries are drawn on
the map ("ENTRY n"), the chosen arrival's points too, joined to its entry. An entry's mark is dragged with the
Select tool (since v0.2.12, GitHub issue #9; `start_entry_drag`, `finish_entry_drag`): pressed on its square or
its "ENTRY n" the mark follows the rail point under the cursor (`cursor_dot`, drawn cyan), and let go there
every arrival of that entry gets the rail point - one step of the history, `OpArrivalEntry` as the panel's
ENTRY pick; let go within 3 px of where it began it is the click it was (the arrival in its panel), off the
view or on its own rail point the entry stays (`MsgEntryStays`). Only the button let go ends it so: any other
end of the strokes (`end_strokes`: a tool chosen, a panel opened, undo or redo, a save, the menu, Alt+Tab, the
capture lost) cancels it - the mark where it was, no step, no panel. (The Select tool's object drag and the
Region tool's rectangle do take what they have at such an end: `end_drag` and `finish_region` run for any
reason.) A deletion of rails that
takes an entry's or a point's rail point unsets it in the same step of the history
(`edit_arrivals_track_gone`), so no marker stays in the grass and Ctrl+Z brings it back. Test mode: `arrival:` lines
of the `M<file>` settings (`arrival_of_line`: `army=`, `cars=`, `at=x,y,z`, `first=`, `every=`,
`times=`, `if=`, `n=`, `earlier=`, `task=`, `to=`, `to2=`, `raid=`, `msg=`).

**A new arrival** (`editor_arrivals.cpp` `arrivals_new_at`, `editor_edit.cpp` `edit_pick_new_arrival`; the
maintainer, 2026-12-10: "point first where from, then the choice of what"). + NEW starts at once the entry's pick, as
PICK at an arrival's entry: the window steps aside and the cursor shows the rail point and the entry lines; a click
makes the arrival there (ours, the engine and two gun cars, at the start, once, driving to a point still to pick: one step of the history)
and the panel comes back on THE AUTHORS' TRAINS: a click there takes that train and goes back to the list; ITS OWN
CARS... opens the arrival's own screen (+ CAR); Esc or the back button keeps the train it was made with. The rest
(who, when, how often, the task) stays as made, to change in its rows. The right button or Esc during the pick go
back to the list and make nothing - no arrival to delete afterwards; Undo takes the made one away in one step.
Till then + NEW made the arrival at once at the entry of the one chosen (or at none) and opened all its rows.

Checked in play (three test maps on POLIGON's ground and track, scripts in the editor's format with a
logger of the trains' places every 5 s - the `ARRIVAL` lines of the runner in `error.log`; the maps
and their generator are kept outside the repository): every arrival came at its time - at the start
(1 s), at a set time (70 and 90 s), every 45 s three times (70, 115, 160 s), when the player's last
train was lost (4 s after the enemy destroyed it, never while a train was left), while a neutral
factory stood, the campaign's "no train and a neutral factory" (and not again once that factory was
gone), when the player had no factory, when the player had no units (the game counts the cars and the
guns, `ARMY0_NVID_ARRAY`, not the factory), "also earlier" while the player had fewer than 3 trains
(at 7 s for a time of 999 s), only when fewer than 1 enemy train attacked, not while the enemy had 2
trains or more, and the bought one at its time with the money taken; a wave waited while a train
stood at the entry. After it: the player's, the neutrals' and the pirates' trains drove to their
points and stopped there (the pirates fired at the player's trains in passing), the enemy's patrolled
between its two points again and again, went to its post and stayed, and attacked the player's trains;
the messages showed. "Stays at the entry": such a train stood behind the entry line and held every
later arrival there - the panel warns when another one comes from there. Not offered: "attacks the
forts" (`ATA_FIGHT_FORT` drove at the player's base, not at the player's fort beside it), the raids
(no sortie seen) and the conditions other than "no train" and "pays" (read from a map and kept). The template's script compiles
and runs with no arrivals; POLIGON and a copy of it saved on the template (its reinforcement not
converted) bring the player's train as before (in the player's unit bar); a map's CONVERT turns
POLIGON's reinforcement into two arrivals of its cars at its entry (with "line ok").

**Attacks, guards and targets of the arrivals** (2026-12-16, the maintainer: an arrival of any army should also be
able to come in and simply attack, or drive to a point and attack from there; changes.md 344; `editor_arrivals.cpp`
`tasks_of` / `draw_then`, `editor_mission.cpp` `arrival_fight_task` and the runner's `ArrivalFight`). THEN has the same
list for every army: STAYS (not the enemy's), DRIVES TO A POINT, PATROLS, GUARDS A POINT, ATTACKS, TARGET, and TAKES
THE CARGO on a map whose car to bring leaves it. The enemy keeps its AI for what it had - ATTACKS from the entry
(`ATA_FIGHT`), GUARDS A POINT (`ATA_STANDn`) and PATROLS (`ATA_PATROLn`) are written as before -, and its new choices
are the runner's, as a placed train's are ("Every army the same orders"): DRIVES TO A POINT (`arrival_task` -2, an
`ACT_MOVE` once it is whole), ATTACKS from a point and TARGET. For ours, the neutrals' and the pirates' GUARDS A POINT
is -7, ATTACKS -6 from the entry and -9 from a point, TARGET -4. A choice without its point or object is written as
before (the others' stay, the enemy's attacks), and the problem strip says `! NO POINT YET` / `! NO TARGET YET`. The
runner's choices take no slot of the AI and wait for none: `ArrivalDone` gives the train none (`k=-1` for any task
below 0), `ArrivalTry` waits for a free one only for an AI task or the cargo, and `mission_ai_use` and the list's
warning of the AI's 16 trains count none of them. The row under THEN changes with the choice, so the screen has no
row more: POINT(S) and PICK as before; for a guard of ours, the neutrals' or the pirates' also `- 300 PX +` (50 to
2000 by 50; the point's coordinates left out where the row would run past the panel, the map shows it); for ATTACKS
`FROM: [THE ENTRY] [A POINT]`, with PICK for a point; for TARGET `TARGET:` the object's name and place and PICK, whose
next click takes a unit or building of another army - a fort's or a mining plant's first gun for the host - as a
placed train's TARGET: PICK... does (`pick_arrival_target`). The THEN row itself starts a character after its label
when that takes fewer rows (as WHO): six choices took a row more from the value column. Counted from the packs, not
seen: two rows in every language without the cargo (before: two in English, Polish and German, one in Czech, Hungarian
and Russian), three with it. On the map the chosen arrival's point, target (red) and a guard's ring are drawn.
In the script, written only when an arrival has one of these (`arrivals_fight`), so every other map keeps its
script byte for byte: `#define FIGHTS n` (16 slots for an arrival without end or of more than 16 waves, else its
waves, 64 at most), `arrival_radius[]`, `arrival_tvid[]`, the slots `fight_unit/arrival/army/state/target[]`, and the
runner's lines marked FIGHT in `ARRIVALS_RUNNER` (NOFIGHT: the line one of them stands in for in the other maps;
`arrivals_runner`). `arrival_to_x/y/z[]` has the point - for TARGET the object's place, for ATTACKS from the entry
the rail point nearest the middle of the map that the track from the entry leads to (`edit_arrival_home`, the way
`arrival_heading` finds for an attacking arrival on the map), worked out again at each save. Once a second
`ArrivalFight` leads each slot's train: a target is found by its VID and place (30 px, as `OrderTry`) and attacked
until it is gone - then the enemy's train goes to its AI to attack and the others' stays, as `OrderTarget`; none
there, the train drives to its place. An attack from a point drives there first (`MissionAt`, `ACT_MOVE` again
when it stopped short). An attack takes the hostile train nearest to itself on the whole map and keeps after it while
it lasts, then the next. A guard takes the nearest hostile train within its radius of the point, but only while it is
itself within 2 radii of the point - on its way there from farther it takes none (it took one, was past 2 radii, let it
go at once and turned back to its point, every second, seen in the test rig) -, and lets it go once that train is 1.5
radii from the point or the guard 2 radii (as `OrderArea`'s guard); then the next one, else back. With none left the train drives to its point, so a train that attacks
never goes back to its entry and holds no later wave there; a train that attacks from the entry and finds a hostile
train at once takes it at once, else it drives to its point. Hostile is the map's rule (`OrderHostile`), but a train
that attacks (-6, -9) of an army that answers only its attackers - the neutrals by default - takes on every other
army (`ArrivalHostile`, the maintainer's decision): that train alone, `FACTIONS_PEACEFUL` and the army's other
trains are left as they are. A slot is free again once its train is gone (a variable of an object reads 0 then), its
target is gone, another army has it (`MissionOwner`, `MissionDrop`, as `OrderKept`: "A captured train loses its
order") or its player gave it an order (below). With every slot taken the train drives to its point and the log says
so. The log lines begin `ARRIVAL n fight k:`. Test mode: the `arrival:` lines take `task=target`, `target=<VID>`,
`radius=`, `from=entry|point`. Seen in the test rig (2026-12-16, scenario files on POLIGON's sandbox, the entry
-89,1299): the scripts compile; ours attacking from the entry took target after target and its second wave came in, and
from a point it drove there first; a neutral train attacking took the enemy's train in one run and ours in another,
the neutrals' rule still mask 4; the enemy attacking from a point took a train of ours 235 px away, then its next car;
both TARGETs (ours at the enemy's repair point, the enemy's at the player's) fired at the building; the enemy's
attack from the entry and guard went to the AI's slots as before. Not seen: a match, a captured fighting train, a full
pool, a target destroyed (not within the 2 minutes run).
**The arrival's screen when it is crowded** (the same day, the rig's pictures: an older map's condition, REPEAT with
EVERY and a guard's THEN ran two rows into the bar's BACK TO THE MAP). `draw_arrival_screen` first counts the rows of
text it needs (laid out with the rows quiet). The panel holds 14 rows under the title, the cars' three among them; an
arrival that fits looks as before. With more, EVERY - m:ss + stands after WITHOUT END on its row where it has the room
(`g_tight`), and if that is not enough the rows of text from ENTRY down stand closer together (`g_row`), so the last one
keeps clear of the bar. WHO and the cars' icons stay where they are; the choices' click and hover bands
(`PanelRows::band`) and the hints follow the pitch.

**The player's order wins** (2026-12-16, the same change; `player_orders.cpp`, the runner's `PlayerOrder`). The
runner gives a fighting arrival's train its orders once a second, so without more a train of the player's that the
player sent somewhere was taken back at once - the hunt attacked the next hostile train, the guard drove back to its
point. When a player - in a match either side's - gives such a train an order of their own, its arrival order is
dropped for good (`ARRIVAL n fight k: its player gave the train an order - the arrival's order dropped`). The signal
is LocoFix's script function 180, `PlayerOrder(unit, reset)`: the runner starts to watch the train's first car when it
gives it its order (reset 1) and asks each second (reset 0). A car is marked when its order changes while a player's
order runs, and only then: in a single game around `Player_HandleInput` (0x431cc0, the Player's vtable slot 6, the
wrapper put in before the network mode's and the probe's), in a network match around `mp_step`, where both machines
run the turn's commands at the same step (determinism.cpp's `Game_Step` wrapper; the input itself only queues them
there, so the wrapper of the input does nothing in a match). Why nothing else marks it, read in the engine's code
(`re/c`): `Player_HandleInput` returns at once for a player whose type is not 1 or 3; `World_CallScript`, the only
way into the script machine, is not reached from it (its call graph in the decompiled code); the acts it gives through the objects' `Action` - 9 (the salute: the animation
alone), 0x23, 0x25, 0x5f, 0x78, 0x97, 0x9f, 0x56 - are none of those that call the script (0x55, 0x61, 0x82, 0x83); and
the objects' updates and the script run outside it (GameWorld_Run's own loop, right after `Game_Step`). `mp_step` runs
nothing else that orders a train but the test switches that give a player's commands. What is compared: the command
(flags bits 2-6), its goal object, the rail points of a move or a patrol (`goalDot`, `patrolFrom`, `patrolTo`) and the
command stack's length - `Engine_SetTrainCommand` sets them on every car of the train, and every order the input gives
goes through it or clears the stack. Selecting a train, firing on or off and the salute change none of them; an order
that leaves them all as they were (the same point again, STOP for a train that stands) is not seen and changes nothing
the runner would take back. The cars are kept by their address only while they are in the world's unit list (looked up
before every watch), and a car the runner starts to watch forgets an earlier mark, so a car made where one gone stood
inherits nothing. A map saved with these choices needs a LocoFix that knows function 180. Seen in the test rig, a
single game: the player's order to ours attacking from the entry logged `player order: ... command 28 -> 23` and
`the arrival's order dropped at 45 s`, and the second wave still attacked. Not seen in a match.
**A train of the map too** (2026-12-22, changes.md 499). The trains' orders (`OrdersTact`) had no such rule: a GUARD
of the player's drove back to its point and attacked as soon as the player sent it away, AREA, ATTACK (the hunt) and a
patrol that RETURNS or CHASES gave their commands again, and an order not begun yet (STARTS AFTER, a train waiting at
a line's end) began over whatever the player had ordered meanwhile. A DRIVE TO, a patrol that keeps its route and a
TARGET give one command and leave the train alone once it is given. Now `OrdersFind` starts to watch every train it
finds (`PlayerOrder(u,1)`, and `PlanReorder` a train built again), and `OrderPlayer`, after `OrderKept` once a second
in every state of the order, drops it for good when its player has given the train an order (`order_state` 6; `ORDER
n task t: its player gave the train an order - order dropped at s s at x,y, its command c`): the AI's slot is freed
(`MissionFree`, the first half of `MissionDrop`), the player's command is left as it is. So the five kinds are the
same: the editor's order holds until the player orders the train, then never again. The enemy's trains in a single
game are no player's and never marked; in a match each side's own are. The extern's declaration is in every runner
now (it was in the FIGHT lines only); a game before function 180 (v0.2.15-beta.3) would log the unknown function and keep the old rule (read in the code, not tried).

**A factory's build options** (`src/LocoFix/editor_factory.cpp` the panel, `editor_mission.cpp`
"factories", `editor_edit.cpp` "a factory's panel's side"). How the missions do it: what a factory
builds is its build list, the `Unit.items` of its SPRD record, in the order of its keys (F1-F12, [
and ] - `Player_SetPanel`); the campaign grows the player's units mission by mission through these
lists alone (l02's neutral factory has 5 and 20, l14's player's ten, l15-l20 the super weapons) -
no script adds or removes an item (`ACT_ADD_ITEM` 54 and `ACT_DELETE_ALL_ITEM` 57 are not called by
any mission). The enemy's factories have empty lists in 11 of the 13 missions with one: the AI
(`ai_events.lgc` `DepoFree`, only for a factory of army 1 - the factories of the neutrals and the
pirates build nothing by themselves; a neutral one is there to be captured, a pirate one is not:
`Captures.lgc` `LDepoCapture` and the runner's `CaptureTact` take army 2 only) builds with `ACT_BUILD_UNIT`
commands what `level_queue_*` and the rebuilding of lost start trains ask for, in its first free
factory, and ignores the list. Unit limits: `InitDefault` would call `AddUnitLimit(0, nvid, LIMITxx)`
for `#define LIMITxx`, but every one of those defines is commented out in the missions, and the
function takes its arguments swapped (the first is the limit, the last the slot: 255 the total,
else the army - `BUGS.md`), so that path would set a limit 0 in the slot LIMITxx; the editor calls
`AddUnitLimit(max, nvid, army)`, which `Player_CanBuild` checks against the army's units on the map
and in the factories' queues (with LocoFix fix 14) - a script's `Create` is not limited by it.
**The panel** (the factory's object panel: FACTORY: WHAT IT BUILDS...): for ours, the neutrals' and
the pirates' factory the game's 14 factory units as the palette's icons - a click ticks or unticks
one, the ticked ones keep the game's order and show their key -, and for the unit clicked last IN
THE LIST: at the start or after a time (steps of 30 s) and AT MOST: the player's limit of it (army 0,
0 none); a neutral factory says that the AI builds nothing there and the list is what the
player builds after capturing it, a pirate one that the player captures only neutral factories. For the enemy's factory:
its plan (below). In the script: the start list stays the factory's
SPRD items (the map's file), the units it gets later are `UNLOCKS` and `unlock_x/y/vid/time[]` (the
factory by its place, kept with the factory when it is moved and dropped with it when it is deleted,
written as it stands at the save) and the limits `UNIT_LIMITS` and `limit_army/vid/max[]`, both in the
settings' block and run by `FactoryTact` of the arrivals' runner (the limits once at the start; a
unit `ACT_ADD_ITEM` at its time, logged `UNLOCK vid n at t s` in `error.log`) - so these two need a map
that runs arrivals (the panel says so and leads to the conversion), while the list and the enemy's
plan (once each, at a time) work in any editor map. Every
change is one step of the history (the factory's list is in the editor's state of an object now).
Test mode: `limit: army nvid max` and `unlock: x y nvid seconds` lines of the `M<file>` settings.
Checked in play: with a limit of 1 on VID 20, F3 twice queued one and F4 (no limit) twice queued two;
a unit put into the list at 30 s (`UNLOCK vid 30 at 30 s, factory 1`) was there the next time the
factory was selected; the keys stay the game's own per unit (a list without the airship cart leaves F8
out). In play the factory's panel shows both (`depot_rows.cpp`, engine.md "The factory panels"): a
unit with a limit has `used/limit` in its icon's bottom-left corner (the price is top left, the key
bottom right) - used as `Player_CanBuild` counts it, the army's units of the VID on the map and the VID
in the factories' queues; at the limit the icon is grey -, and a unit that comes later (the runner's
`unlock_x/y/vid/time[]` of a factory within 30 px, its time still to come, read from the running
script's variables) stands after the list's units in the order of the times, greyed (its click does
nothing) with no key and the time left, `m:ss`, by the runner's clock (`(GetTime() - time_game_total)
/ 1000` against `unlock_time`); at its time the runner puts it into the list and the open panel is made
again, so it lights up with its key in the same place. The mouse tip over such an icon (the unit's name)
adds "- at most 2 on this map, 1 built or queued" / "- can be built in 0:35" (`[Editor]` keys
`PlayFactoryLimit`, `PlayFactoryUnlock`, in every pack). A map without the runner shows no later units;
a unit without a limit gets an empty text, so a list without either looks as before.
**The panel's rows** (2026-11-13; the maintainer's report: in the enemy factory's list of the authors' trains
the last row lay on the page arrow, and every page should read more plainly - what can be clicked and what
cannot). A page has 13 rows (`ROWS` from `TOP`, 14 px apart, the last clear of the button bar) and the strip
above the title, and a row means the same in every army's factory (`ROW_HEAD`, `ROW_NOTE`, `ROW_LINE`,
`ROW_ACTIONS` ... of `editor_factory.cpp`, named for the coming interface scale): row 0 the tabs (ours, the
neutrals', the pirates': BUILD LIST, TRAINS IT BUILDS) or what the list under it is (the enemy's plan, the
authors' trains, the AI's settings); row 1 (rows 1-2 on the build list) a note on what the factory does with
it - ours: a click puts a unit in or takes it out, a neutral or pirate one: the AI builds nothing there -;
then the page; under a list a groove line (row 11) and the actions (row 12) at the left - + NEW, COPY n,
DELETE n, AI... - with the pages `< n/m >` at the row's right end; an entry's problem and the button that
mends it in the strip above the title, as an arrival's in the Arrivals panel. The plan shows 4 entries a
page (two rows each, row 10 kept for the game AI's limit once reached), the authors' trains 10 - both from the
rows there are (`LIST_PAGE`, `TEMPLATE_PAGE`). The editor's own signs, the same on every page: a label ends
with ":" and a note is in parentheses - neither is ever clicked -; a choice is lit under the mouse, and lit and
underlined when it is set; "..." at its end opens another page (TEMPLATE..., AI..., CONVERT IT IN THE
ARRIVALS PANEL...); - + change a number, < > move a car or turn the pages; a list entry's two rows are one
choice. What is neither: a word that names the number after it (NOT BEFORE, EVERY, N:, the Arrivals panel's
words, shared), a knob's authors' name under its label (a value), a warning beginning with "!" (with the button
that mends it after it), and the counts 1/3. A text longer than its row is cut and ends with "." (an abbreviation's dot; trailing spaces and commas
dropped first, and never inside a number or a time: back to the space before it, as "EVERY 1:3." would read
as another time) and its whole text is the status line's while the mouse is over it (`fit`, `cut_to`; a cut
note's whole text over all its rows) - a list entry's
task and a train's price stay whole, its name is cut (`fit_head`); a long note wraps at spaces into its rows
(`note`); a value starts at the value column, or a character after a label longer than that column (English
IN THE LIST:, Hungarian KIVÁLASZTVA:, a knob's Czech NEUTRÁLNÍ VLAKY:), and a train's car icons a character
after the longest of CARS:, + CAR, TEMPLATE... (English TEMPLATE... took clicks of the first car's
click-and-hold area, which is checked first). The cars (`draw_train_cars` in `editor_rows.cpp`, one layout for the
Arrivals panel and a factory's entry; the maintainer's report of 2026-11-30: "how am I supposed to add a new wagon ...
when, after picking an existing one, the delete and move options cover it"): until then a picked car's `[<] [>]` and
`[REMOVE]` were drawn in the left column where `[+ CAR]` and `[TEMPLATE...]` stood, so a train could not grow, nor
take a template, while a car was picked. Now the left column keeps CARS:, `[+ CAR]` and `[TEMPLATE...]` always, the
icons stand in the middle, and a right column - its room kept with no car picked too, so nothing moves on a click -
has the picked car's `[<] n [>]` (n its place: a value between two choices, as `[-] 120 PX [+]`), `[+ AFTER]` (it
adds right after the picked car, which the new one becomes; held, the units' strip) and `[REMOVE]` (not on a train of
one car). The icons' room is what the two columns leave: four cars in every language (164-180 px for icons of 41;
English TEMPLATE... and [<] nn [>], German VORLAGE... and ENTFERNEN the widest), at the normal size and at the
interface's x2 alike, as the panel is laid out in the same 46 characters. A fifth would need 205 px: the panel would
have to lose a column. **Scrolling** (the maintainer's report of 2026-12-09: "can the train's list be scrolled, can
five cars be seen at once, is it readable" - with a car picked, two of five were shown): a longer train scrolls with
its own `[<] [>]` on the CARS: row, after the label, half a character apart so their click areas do not meet - until
then they stood at the strip's two ends and took 56 px of the icons' room, so a
train of five or more showed two cars, picked or not. An arrow that can go no further is a plain `<` or `>` in its
place. The picked car is always in view: the arrows scroll only as far as it stays (car 1 of eight picked: cars 1-4,
both arrows plain; none picked: any four). The left column ends half a character before the icons (until then a
whole one), so German, Hungarian and Russian, whose CARS: label with the arrows is longer, keep four icons too.
Checked in the test rig (Road to home, trains of 1, 4, 5, 8 and 30 cars and an enemy factory's entry of 8; English
1024 x 768 and 1920 x 1080 at x2 before and after, German, Russian and Polish after): four icons with a car picked or
none, the arrows to the end and back, no row past the panel's edge (`panel_rows_check.py`: the same faults as before,
none in the cars' rows). Each of them says what it does (`TipCarAdd`, `TipCarTemplate`, `TipCarMove`, `TipCarAddAfter`,
`TipCarRemove`, `TipCarIcon` with the car's place, name and VID, `TipCarsScroll`) in the status line and beside it.
The factory's plan list (+ NEW, COPY n, DELETE n, AI... and the pages) had no such covering: its entry's train had,
and has the same layout now. The arrow back's tip only while the factory panel is drawn
(`PanelRows::fresh`). The arrow back at the bottom left says so in the status line ("Back one
page", Esc and the right button too). What the old layout got wrong (found with the test steps `H` and `G<n>`,
below, and `tools\rig\panel_rows_check.py`): the authors' trains' 12th row lay on the page arrows' row - a
click on > took that train into the entry instead of turning the page; a neutral or pirate factory's note
was drawn over the limit's note; with WHILE and a number, a repeat, NEXT and a point an entry's problem line
fell into the button bar; texts cut at the panel's edge without a mark, a condition's > could go past it;
"(CONVERT IT IN THE ARRIVALS PANEL)" was a choice that looked like a note and FROM THE START, AFTER THE LAST,
AFTER TRAIN n IS MADE notes that looked like choices; a list entry joined name and task with ": " after
names that hold one ("MORTAR + CARS: 7: PATROLS", now " - "). What the panel does did not change: the same
choices, the same steps of the history, the same data. Test mode: `H` writes the open factory panel's texts
and choices with their boxes to `LocoFix.log` (WM_COPYDATA 40052), `G<n>` clicks the middle of the n-th one
(40051) as `k<x>:<y>` does - the same numbers in every language, so one list of steps walks all six;
`T[<k>|]<text>` clicks the k-th whose text begins so, one list of steps for builds numbered differently.
The groove line is two Direct3D fills: drawn among the queued texts, the texts' lock waits for the GPU. On the
enemy's plan and the authors' trains that was the page's only Direct3D drawing (+1 to 1.5 ms a frame there),
so it is drawn after `panel_draw`'s last lock (`factory_draw_after`); the other pages draw Direct3D before
that lock anyway - the icons, and a set choice's underline (`PanelRows::put`), e.g. the open tab of our
factory's plan. Checked in the rig (2026-11-13/14, a test map from
TheFactory with a factory of every army, 12 + 7 + 3 + 1 entries): every page walked in all six languages at
1024 x 768, 1920 x 1080 and 640 x 480 and the map without arrivals - `panel_rows_check.py` 0 faults on every
page (the old layout 8-16 a walk); the same edits by text in the old and the new build - every row's choices,
- +, < >, the problem's button, the pages, the tabs, + CAR (the Vehicles palette), the click-and-hold strip
on + CAR and on a car, the convert link, the arrow back - gave the same history lines, a byte-identical
saved script and the same map, undo x5 + redo x5 the same script again, and a load + save the panel's
entries, unlocks, limits and AI values unchanged; the panel's draw time with the box alone (`EditorProfile`,
60 fps throughout) the same as before or less (1024 x 768: the plan 1.99 ms against 2.03, the authors'
trains 1.70 against 1.79, an entry 3.20 against 3.06, the build list 2.7-2.9 against 3.3); the 20 missions
passed.

**A factory's plan** (`editor_factory.cpp` the panel, `editor_mission.cpp` "factories" and the
runner's `PlanTact`). What a script can make a factory build, seen in play (probe maps of the
sandbox, `ARRIVAL`/`FQP` lines in `error.log`): `AddCommand(f, ACT_BUILD_UNIT, v)` - what the AI's
`BuildTrain` does - makes a factory of any army build the cars in the order given, each paid from
that army's money when it starts (the price the factory panel shows: the build time in s - 5: 30,
20: 25, 25: 30, 10: 50; `GetVidData(v, VID_BUILDTIME)` gives it for locomotives only, 0 for cars,
so the editor writes the prices, `price_vid/price_of[]`), and drops a car the money does not cover;
the factory's build list does not limit it and stays as it is; the cars line up on the factory's
push line and link into one train (without a push line each new car is made on the last one, which
is destroyed). The AI's `BuildTrain` (`ai_functions.lgc`) swaps a train's first two cars before it
builds them, so the authors' queue builds LIGHT GUN `{5,20,20}` as 20,5,20; types ending in 5 change
with the difficulty (`arr_gettype`); the destruction of any enemy factory (`DepoDestroy`) resets the
AI's one build (`depo_task`, `depo_array`), so a train under way in another factory loses its AI
slot while that factory still makes the cars already ordered (in fqtest, a copy of arrtest2, our
fort's two guns - VID 115 at 1171,192 and 1171,259 - destroy the enemy factory at 1313,565 at 15 s:
"ENEMY FACTORY DESTROYED" is that one; the factory switched from ours to the enemy stands). The
original's queue and these quirks stay; the editor's plan works around them.
**The data**: `FactoryState.queue`, entries (`FactoryTrain`) of the enemy (`factory` null) and of a
factory of ours, the neutrals' or the pirates' (the factory by its place `fx, fy`, found by
`edit_level_held` and placed by `edit_place_plans` at a save - an entry of a deleted factory or of
one that became the enemy's is not written); each with its cars as the train is to leave the
factory, WHEN (`when`: at `time` s, `time` s after the first train of the entry before it of the
same factory is made, or while a condition holds and not before `time` s - the conditions are one
list, `mission_conditions()`, tested by the runner's `MissionIf(c, n)`, which the arrivals use
too), REPEAT (`times` 1, n or 0 without end, the next one `every` s after the last one was made) and
THEN (the enemy's: `ATA_FIGHT`, `ATA_STANDn`, `ATA_PATROLn`; the others': stays, drives to a point,
patrols, as an arrival's -1 / -2 / -3), and `AiKnobs` (below).
**The script**: a map that runs arrivals gets `PLANS` and the columns
`plan_type/task/when/first/every/times/if/if_n/prev/fx/fy/army/to_x/to_y/to_z/to2_x/to2_y[]`, the
runner's state `plan_state/done/last/since/slot/fifo/next/base/unit[]`, `PRICES` with the prices,
and an empty authors' queue with a place for each entry. `PlanTact` puts an enemy wave that is due
into the queue's first empty place with a time already past (`DepoFree` builds the queue's first
one, in the AI's first free factory, while fewer than `LIMIT_ATACKERS` attack) and follows it to the
AI's slot (`ATT_DEPO_CREATED`) and the train made; an enemy entry's type is its cars with the first
two swapped (`declared_order`), so `BuildTrain` swaps them back, and never one ending in 5, so the
difficulty does not change it. The others' factory is ordered car by car (`PlanBuild`): a car when
the factory is free (`ACT_GET_COMMAND` not `COM_BUILD` and its `GetCommands` back to its length
before) and the army has its price, then the train gets its order on its first car once it is whole
(its last car of its army within 300 px of the factory, its cars linked) and stands - the factory's
push line moves it until its last car is past the line's end, as `OrderTry` waits for a train on a
push line -, 30 s at most (`- not whole` in the
log when cars are missing then); a patrol starts from its first point once a car of it is within 40 px
(`PlanOnPoint`, `MissionAt`); an entry runs only while its factory stands and has its army, one entry at a time in a
factory (seen in play: two entries started together mixed their cars, 5,20 and 5,25 came as 5,25,5,20)
and not while a car stands on the factory's exit (`PlanExit`). The exit is where the new cars go:
`Depo_ReleaseUnit` makes each one at the factory's place and deletes what stands there, and the push line
pushes them along until the last one is past its end, coupling them to a train of their army they touch
(the cars of the next train joined one that stayed at the door) and pushing another army's along
(engine.md "How the cars follow"). So the runner takes the factory's own line (`OwnLine`, the editor's
answer - "A building's line": its rule line, or an exit dragged onto another branch or drawn by hand from
its dead end; until 2026-11-25 `FactoryLine`, the editor's line whose begin was within 75 px of the factory
and whose end was not nearer) from its begin, behind the place, to its end and on past it along
its direction by 48 px a car of the entry's train, 20 px to either side, and waits while a car of any
army (not a dying one) has its screen point there; a factory without a line of its own waits while a
car is within 48 px of its place, where the cars are made on one another. Until 2026-11 it waited while
any train stood within 250 px of the factory, so a factory with trains parked beside it - not on its
spur - never built (the maintainer's Capture The Gear: the pirates' and the neutrals' factory stayed idle
with cars standing 165-216 px from them, off the spur). The wait is logged once, when it begins
(`ARRIVAL F<n> wave w waits at t s: a train on the factory's exit (VID v army a at x,y)`, `plan_wait[]`:
its start + 1), and the `ordered` line after it adds `- it waited for its exit from t s`. The rule is
in the runner, which the editor writes anew at every save (the block "// <editor arrivals>"): a map
saved before keeps the 250 px rule until it is saved again in the editor (Run the level writes its copy
with the new runner already). Checked on the rig (2026-11-20, copies of Capture The Gear): as the map
was saved (the old runner) the pirates' and the neutrals' factory ordered nothing in 100 s while the
enemy's queued its wave at 60 s; saved again in the editor and run, both ordered at 31 s and built
5,20,20 at 136 s, the enemy's as before (queued 60 s, taken 62 s), and the pirates' next entry waited 4 s
while the train just built was leaving its line's end; with a pirate locomotive placed on the pirates'
spur (its push line pushed it to the line's end) the pirates' first entry waited from 30 s, the
neutrals' was ordered at 30 s and built at 135 s, and after the test copy's own code sent the
locomotive away at 100 s the pirates' was ordered at 102 s and built 5,20,20 at 207 s, its next entry
ordered at 211 s. The panel says it of the held level: on the list of ours, the neutrals' or the
pirates' factory, while a car of the map stands on that exit for the longest of its entries
(`edit_factory_exit_car`, the same numbers), the spare row reads `! A TRAIN ON ITS EXIT: THE PLAN
WAITS` with the whole reason in the status line - only then, so the page's texts keep their numbers
(checked: with that locomotive placed, the pirates' list showed it under its 4th entry, the neutrals'
list nothing). Every
wave is in `error.log`: the enemy's `ARRIVAL F<n> wave w queued ... cars <planned, as built>`,
`taken ... slot k`, `built ... made <the cars from the first one>` or `lost` (the AI dropped it);
the others' `ordered ... cars` and `built ... army a made` or `lost` (the factory gone); an
arrival's line has its `cars` and then `ARRIVAL n made <the train's cars>`. A map that
does not run arrivals writes the enemy's entries into the authors' queue as before (each once, at
its time; the panel offers no more there). Mission settings shows the number of the enemy's entries
and opens an enemy factory's panel (Plan...); a test file's `queue:` lines still give the enemy's
entries (each once), and `plan:` lines (`plan_of_line`: `cars= when=at|after|if first= if= n=
times= every= task= to= to2= factory=x,y`) the whole plan.
**Rebuilt when lost** (2026-11-05; the runner's `PlanLoco`, `PlanMade`, `PlanWatch`, `PlanAdopt`). How the
authors rebuild: `start_trains_renew[i]` of a start train - `DepoFree` (`ai_events.lgc`) builds it again,
`RENEW_TIMEOUT` +- half at random after it misses a train with its task (`start_trains_task[i]`), while the
enemy has fewer units than its start trains need (4 each, + `REBUILD_ADDON` + 6 + its buildings) - only
army 1's, only start trains; CONVERT makes those trains of the map, which had no such setting. Now: an entry
of a factory of the enemy, the neutrals or the pirates with REPEAT n TIMES or WITHOUT END has, beside EVERY
n s, AFTER THE LAST IS MADE (as before) or LOST (`FactoryTrain.renew`, `plan_renew[]`): the runner keeps the
locomotive of the train it made (`plan_loco`, the first car of VID 5, 10 or 97 - `PlanLoco`) and the next wave
is due `plan_every` s after that locomotive is destroyed or taken by another army (`plan_lost`; -1 while it
is watched, as a variable of an object is 0 once the object is gone - a first try, testing the locomotive
for 0, never saw a loss). A train of the map gets the same in its panel (an enemy's, a neutral's or a
pirate's train with an order, in a map that runs arrivals): REBUILT: NO / ONCE / 3 TIMES / ALWAYS and REBUILT
IN: n S AFTER THE LOSS (`Order.rebuild`, `rebuild_wait`, in the object's editor state, so undoable), written
as one more plan entry of `plan_when` 3 (`WHEN_LOST_TRAIN`, never in the panel's list) whose `plan_order` is
its order's number: `PlanAdopt` takes the train `OrdersFind` found as the entry's first wave, and a lost one
is built again with the same cars and order - the enemy's through the AI's queue as any enemy entry, the
others' car by car in the factory of its army nearest to the train at the save (`rebuild_factory`), driving
to where the lost one stood when it patrolled. `PlanAdopt` takes the map's train once its order has been
given (`order_state` 2 and up: a drive, a patrol or the AI's task 2, a target 3, an AREA watch, hunt or guard
4 and 5) or once the train is lost or dropped (2, 6: another army took it - lost); until 2026-11-21 it took
only states 2 and 6, and a train with an AREA watch, a hunt or a guard is in 4 or 5 for as long as it lives,
so such a train was never adopted: its loss was not watched and it was never built again. A train built
again for one of those orders first drives to the lost one's own place (`order_home`, which `OrderTry` fills
only while it is 0, so the first train's place stays) and watches, hunts or guards from there: `ORDER n task
t train 1 watches x,y radius r chase c from its place x,y (built again at x,y, drives there)`. Checked in play on POLIGON copies saved by the editor (each train's every car destroyed by a
test script at 20 s, REBUILT ONCE 10 s): the enemy's 25,10,25 watching 500 px from 1437,1375 - with the old
runner adopted only when it was lost (`watched: 0`) and never built again in 280 s; with the new one adopted
at 0 s, lost at 20 s, queued at 30 s, built at 167 s in the enemy factory and back on 1423,1375 at 230 s,
watching; a neutral 20,5,20 guarding 1810,1000 (the player's factory made the neutrals') and the same train
hunting from 1810,1128 - the old runner never again, the new one ordered at 30 s, built at 134 s, at its
point 1810,1005 and its place 1802,1080 at 170-175 s; the enemy's drive (state 2) the same with both runners
(lost 20 s, built 167 s, at its goal 1139,1375 from 225 s). Read back, such an entry gives its order its REBUILT value
(`read_orders`) and is left out of the factory's plan. The train built again gets the IT FIRES of the one it replaces (since v0.2.12, GitHub issue #13): `PlanAdopt` keeps whether a car of the map's train fires on its own (`plan_fires`, behave bit 1, `PlanFires`), and `PlanMade` sets or clears the bit on every car of the new one (`PlanFire`) - a factory gives its army's usual one, so a pirate train set to ONLY WHEN TOLD came back firing on its own. Checked on a POLIGON copy (a pirate train 10,20 with its gun ONLY WHEN TOLD, REBUILT ONCE 5 s, the pirates' factory; its locomotive destroyed at 15 s): the old runner's new gun had behave 1, the new runner's 0. The player's factory and trains are the player's:
none of it is offered for army 0. A pirate train needed a locomotive 10: a VID 5 of army 3 is the authors'
reinforcement marker, which `ReinforcementInit` takes away at the start (seen: `ORDER 1 ... train 0`) - since
v0.2.12 only on a map with reinforcement waves (`PLAYER_REINFORCEMENT` > 0; `game/maps/script/reinforcement.lgc.patch`
keeps it on a custom map without them when it stands on the map - the rule: x and y of the engine, the ground
under it, within `MapSizeX()` x `MapSizeY()`; one beyond the edge, as the missions' marks are, goes all the same,
`BUGS.md` F12), and only the first one `FirstUnit` finds. The editor follows it (`reinforcement_marker`,
`on_map_xy` with the grid's size): on such a map the first such engine beyond the edge is named the marker,
IN PLAY: TAKEN AWAY AT THE START (OUTSIDE THE MAP), with its note `MsgPirateEngineOutside` when it is placed,
dragged or given army 3 there (the editor's view stops at the map's edge, so in practice such an engine comes
from a mission's copy); when a level is held LocoFix.log names the marker and what it is in play. `FirstUnit` walks the
unit list of `g_objectMap` from its end, which a loaded level fills in the map file's order, and `Level_Save`
writes each layer's list from its end (0x41e486), so in a map the editor saved the one taken is the first
one in its layer's list - the first the editor's `for_each_object` meets, which `is_marker` names alone (the
status line's note when it is placed or given army 3, its panel, CONVERT's point). A map loaded and saved
again has that order turned round: with two or more such engines another one may be the marker after the
next load and save, and the editor names the one of the map as it stands. Checked on POLIGON copies with
`PROBE` logs: without waves the engine stays (before the patch it was gone, its point kept); with one wave
of a map made by `map_tool place` the last in the file went and the reinforcement arrived there; the same
map loaded in the editor - the other engine named the marker, the first one a pirate train - and saved: in
play that one went and the others stayed.
Checked in play on a POLIGON copy (the player's factory switched to the pirates, a pirate train 10,20 with
a drive and ALWAYS, 10 s; the enemy's patrolling train 20,5,20 with ONCE, 10 s; a test script destroying
the locomotives of armies 1 and 3 at 25 s and 90 s): both adopted as wave 1 at 1 s, both lost at 25 s, the
pirates' factory ordered 10,20 at 35 s and made it at 131 s (it then stopped at a red post's line on its
way east - the one-way rule), the enemy's queued at 35 s and taken by the AI at 95 s (the AI's own linker
for the mortar train's wagons held the factory until then).
**The AI's knobs** (the enemy factory's AI... screen, `AiKnobs`, written as the defines and arrays
the scripts read): `LIMIT_ATACKERS` (the plan waits while that many attack), `start_trains_renew`
and `RENEW_TIMEOUT` (a lost start train is built again, before the plan, after that many s +- half
at random), `start_trains_random_task` (a start train's raid every n s +- 15), `FIRSTATTACKTIME` (no
raids before it, x2 on easy, x1.5 on normal), `FIRSTCONTACTTIME` (how long a raid lasts),
`SetCleverEnemyAttack` (`CLEVER_ATTACK`, set by the runner after main's own call; the engine's
attack with the weapons' range) and `STG_DESTROY_TIME` (read by no script but mission 2's own code,
shown as such). The start trains' renew and raids are one value for all of them in the panel, "each
its own" while they differ. Test mode: `F<x>:<y>` opens the panel of the factory at a map point.
Checked in play: the table in `arrivals-tests` of the session notes (each army's entries, the cars
planned and made). The WHILE conditions, every one of the list: POLIGON with five neutral and eight
pirate factories off the track, an entry of WHILE each condition at our factory, a neutral or a
pirate one (14 entries, most with `first` inside a time the condition did not hold), an arrival of the
neutrals while the enemy has fewer than 2 trains and one of the pirates while the player has no
train, and a script that took the conditions' states away one by one (our train at 75 s, money 1000
at 50 s, an enemy train at 90 s, our factory at 105 s, the neutral factories at 135 s, an attacker
coming at 100 s) and logged `MissionIf` of each every second: each entry was ordered in the second its
condition began to hold (no train 75 s, fewer than 3 units 25 s, no factory 105 s, a neutral factory
25 s, the enemy fewer than 2 trains 90 s, fewer than 1 attacker 143 s, 500 money 50 s, no train and
a neutral factory 75 s, no locomotive and a factory of its own 75 s, fewer than 2 trains 75 s after
a time with 2), the two arrivals at 75 and 90 s, and the three entries whose condition had ended
before their `first` never. An enemy entry repeated without end over a long game: POLIGON with one
entry (5,20 attacking, at 20 s, every 60 s, no end), its attackers destroyed by the test's script
once a minute so `LIMIT_ATACKERS` did not hold it, the game sped up to x2 with + (the engine's key:
x2 at most, x5 in the developer mode) - in 13.5 minutes of the game seven waves, each queued 60 s
after the one before was built (20, 150, 281, 411, 541, 671, 801 s) and built about 70 s later as
5,20, the queue's one place used again each time. The difficulty: every train a panel writes has a
type of a template or the map's own, never one ending in 5, so easy and hard build what the panel
shows - checked on POLIGON with an enemy entry LIGHT GUN, one of its own cars 5,25,20, one of our
factory 5,20 and an enemy arrival 5,80, played on easy and on hard (a test copy of `GetDifficulty`
reading another registry value): the same cars as planned on both, while the authors' `ATT_DIFF_GUN`
made 5,20 on easy and 10,20,20,20 on hard. The variant that goes: a campaign script's entry of such
a type (the authors' "BY DIFFICULTY" trains) is read as the normal difficulty's train and written
so, the same on every difficulty.
