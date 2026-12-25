# Mods: the player's own object types

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## Mods

A mod changes the game's object types or adds new ones - a gun, a building, a car - without touching
the game's own files. It is a folder in the game's `mods\` folder; the game picks it up at its next start
and the launcher can switch all mods off again. This part is for modders first (what goes into a mod),
then for us (how the game applies it). A friendlier first walk-through, for players who want to try:
[MODDING.md](../MODDING.md).

**What a mod may carry.** Only its author's own work: tables of values, the author's own pictures and
sounds (ground textures for the editor's Paint tool too, "A mod's ground textures" below), texts. Never a file of the game - not a copied `.vid`, `.wav` or `objects.res`, not a changed
copy of one. A mod that needs one of the game's pictures names it (`vid\258.vid`); the player has the
file already. The same rule as for OpenLocoland itself ("Distribution" in [release.md](release.md)).

**What a mod cannot do yet.** A mod is data: the types' values, pictures, sounds, icons and names. It
brings little new behaviour yet: a script of its own runs at the level's start and every step on the maps that use
the mod ("A mod's script" below), but cannot answer the engine's events of its own types (what a type does comes from
its class and the engine's code, and the missions' scripts know the game's types by number; a type can take the
scripts' events of one of the game's types, "A type's script events" below); a new building is a copy of an existing
class (a gun, a decoration, a tower ...) and keeps that class's work, but a second factory or repair point of
a mod's own is not one to the scripts, which look for VIDs 102 and 104 (not tried). The scripts' other lists of
the game's numbers leave a mod's types out as well ("A mod's gun car in a fight" below: the units counted for a
won or lost level, the hit points by the difficulty, the score). Not in a mod either: maps
and campaigns (a map is shared as a map, the editor's export; its folder can hold the map's own textures
and the mods it needs),
music, the interface's pictures and the menus, new languages (those are `lang\` packs: TRANSLATING.md).

**A mod's folder** (`<game>\mods\<name>\`, or `<game>\maps\<map>\mods\<name>\` for one a map brings along -
"Mods a map brings along" below; the name is the mod's id: letters a-z, digits, `-` and `_`):

```
mods\mortar-test\
  mod.ini                  the mod's name, version, author, a short description, the mods it needs
  objects.tsv              object types: new ones (named) or changes to the game's (numbered)
  animations.tsv           their animations: frames, sounds, what they throw (shells, debris)
  weapons.tsv              weapons: new ones (named) or changes to the game's
  sounds.tsv               sounds: new ones (named) or changes (optional)
  constants.tsv            the game's constants (optional; gravity, repair speed ...)
  OBJ.ini WEAP.ini ...     the same in RESTool's files, instead of the tables or beside them (optional)
  objects\<name>.json      one file per thing, instead of the tables or beside them (optional; then mod.json
  weapons\ sounds\ *.json  instead of mod.ini: "One file per thing" below)
  palette.tsv              where the editor shows the new types (optional)
  events.tsv               the game's script events a new type takes (optional)
  colours.tsv              which army colours the new types wear (optional)
  vid\*.vid                the mod's own pictures (optional)
  icons\<name>.png         a type's own icon for the state bar, the factory and the editor (optional)
  wav\*.wav                the mod's own sounds (optional)
  textures\*.png           ground textures for the editor's Paint tool, PNG, BMP or JPEG (optional)
  lang\<code>\strings.ini  the new types' names, one file per language (en, pl, de, cs, hu, ru)
  scripts\*.lgc            the mod's own script (optional; "A mod's script" below)
```

Folders starting with `.` or `_` are skipped, and so is any folder without a `mod.ini` or a `mod.json` - the editor's own
textures in `mods\textures\` are not a mod. A mod may be nothing but `mod.ini` and `textures\` (it applies with
"0 new objects ..., 0 values").

`mod.ini` is UTF-8:

```ini
[mod]
name=Charybdis Mortar Star
version=1.0
author=OpenLocoland
description=A mortar gun of its own ...
requires=
```

`enabled=0` in it leaves that one mod out. `requires=` lists the mods (their folders' names, with
commas) this one builds on: they are applied before it, it may name their objects and change their values,
and it is not loaded without them. The name is what the launcher shows.

**The tables** are the ones `tools\res_tool.py unpack` writes from the game's objects.res, with the
same columns ([formats.md](formats.md) "objects.res" and "Editing objects.res" say what each one means),
written the way `game/objects.override/` is: UTF-8, tab-separated, a header row, `#` for comment lines,
and only the rows and columns that change. The key columns are needed (`nvid`; `nvid` and `anim`;
`index`); an empty cell leaves the value as it is. A key cell is read without the spaces around it (`tree ` and
` tree` are `tree`, in every table). **`nDir` below 1** is a value the engine cannot take: `Vid_Read` divides
by it, and a type of `nDir` 0 ended the game as it loaded (BUGS.md F44, now guarded in LocoFix as well). The merge
therefore gives a mod's new type of `nDir` below 1 - or with no `nDir` at all, which a new type's zeros were - 1, its
picture read as one look, and leaves a type the mod does not add (the game's, or a required mod's) as it is; a line
each in `logs\mods.txt`: "test-plants:sea_waves: nDir 0: one direction taken", "a:102: nDir 0 in objects.tsv:6 is
below 1 - its nDir 8 kept". Nothing is refused for it. **A column the table does not have** (a misspelt
name, or one of a newer OpenLocoland) is a warning, not a mistake: the mod is loaded without that column, and a line
in `logs\mods.txt` names the mod, the file and the column - "warning: v: objects.tsv: no column syncWithParrent in
objects - left out". Which mistakes are only warnings is one list, `WARNINGS` in `mods_merge.h` and in `res_tool.py`
(the maintainer's word of 2026-12-10: they are sorted one kind at a time); today it holds the unknown column alone,
and every other mistake still leaves the mod out. A warning is not counted in the launcher's "N not loaded", and the
player sees it nowhere but in `logs\mods.txt` (and `LocoFix.log`). Unpack the game's file to see the rows to start from:

```
python tools\res_tool.py unpack <game>\objects.res <a folder of your own>
```

**Names, not numbers.** What a mod adds it names - `mortar`, `car`, `car_gun` in the key column (a letter or
`_` first, then letters, digits, `_`, `-`, `.`) - and the game gives it a number when it starts; a mod never
picks numbers, so two mods can never take each other's. A cell that refers to an object, a weapon or a sound
(`linkNvid`, `childNvid`, `weaponIndex`, `sfx`) takes one of three things:

- a number: one of the game's (`342`, Charybdis's shell; `26`, a weapon),
- a name: one of this mod's own (`car_gun`),
- `mod:name`: one of another mod's, which must be in `requires=` (`big-guns:howitzer`).

A number in a key column changes that object, weapon or sound of the game; a mod's object is always named
there too (`other-mod:thing`, with `requires=`), since its number is not the same on every computer.

**Names in a cell.** The columns that are one of the engine's lists take names: `spriteType` and a weapon's `kind`
(`U_Unit`, `U_Unit|U_Avia`), `spriteClass` (`B_Engine`), the object's and the weapon's `flags` (`P_Gamma|P_Wave`,
`P_Moved`), `behave` (`beh_aggressive`) and `anim` (`DEATH`, `HIT`). The names are RESTool's (another modding tool for
these files; Locoland's layout is its "gen0"), so a modder who knows it reads our tables as they are; where RESTool
has none, the game's header's (`export.lgc`: `U_TACTIC`, `BEH_HAUNT`, the `ANI_` names). The header's own spellings
(`UNIT`, `ENGINE`, `B_AVIA`) and our older plain ones (`OWN_COLOURS`, `PUSHABLE`) are read too, in any case. Several
are joined by `|` or `+` (as RESTool writes them); a bit with no name stays a hex number among them, and a number
alone is taken as before.
`moveMask` and `army` have no names and stay numbers. A name not on the list leaves the mod out: `mods.txt` says
"objects.tsv:5: spriteType 'UNIT|TRAIN': 'TRAIN' is not a sprite type (U_Terrain, U_Object, ...) nor a number".
`res_tool.py unpack` writes the first spelling of each value (`P_Gamma|P_SkipMapEd|P_AlwaysTop`) and `pack` reads it
back to the same bytes; `map_tool.py` and `patch_data.py` read a class through `res_tool.class_name`, in any spelling.
The game and `res_tool.py` share the lists (`res_tool.py` `CLASS_NAMES`, `SPRITE_TYPES`, `OBJECT_FLAGS`,
`WEAPON_FLAGS`, `BEHAVES`; `mods_merge.h` the same entries), and `test_mods.py` checks that both read every case
alike. A RESTool name is a name, not a finding: two of them do not fit what Locoland's engine does with the bit
(0x400 `P_RandSpeed` is the bit the scripts' `VID_HIDE` sets, `Vid_SetHidden`; 0x2000000 `P_NotChangeLinkerCoor` picks
a picture by the ground, `Vid_GetTerrainVariant`), and RESTool's 8 `beh_random_move` is the header's `BEH_HAUNT`.
A table's header also takes RESTool's name of a column where it is the same single field (`MaxHP` for `maxHp`,
`NWeapon`, `Weight`, `DefaultBehave`; `res_tool.py` `COLUMN_ALIASES`, `mods_merge.h` the same), exactly as written; a
column given twice under both names leaves the mod out ("objects.tsv: the column maxHp twice"). Our own column names
stay what unpack writes. Every name, its number, its meaning, whether the engine confirms it, and RESTool's column names:
[../MODDING-constants.md](../MODDING-constants.md).

**RESTool's files.** A mod may also hold the four files RESTool writes - `OBJ.ini` (object types and their
animations), `WEAP.ini` (weapons), `SFX.ini` (sounds), `CNST.ini` (the constants) - or only the ones it needs, instead
of its tables or beside them (the maintainer's word on Discord, 2026-12-03: RESTool's way as an option for mods). They
are read in RESTool's "gen0" layout, Locoland's (`res_tool.py` `rt_records` and `rt_tables`, `mods_merge.h`
`read_restool`, the same rule; RESTool's program itself was never run here, only its text files and a real output of
it were read):

- code page 1251, as RESTool writes them (a file starting with UTF-8's BOM is read as UTF-8); CRLF or LF;
- a record is `Field=value` lines after a `;-------------------------` line (a `;` and dashes). In `OBJ.ini` its
  `NVid=` says which type; in `WEAP.ini` and `SFX.ini` the text after the dashes says which weapon or sound
  (`;-------------------------026`, `;-------------------------car_gun`); `CNST.ini` is `Name=value` lines, one
  constant each by RESTool's name (`Gravitation=200`, MODDING-constants.md "constants.tsv");
- skipped: blank lines, comments (`;`), the section line (`[Vid=OBJ ]`) and the lines of the layout RESTool copies to
  a file's top (`const ...`, `DWORD NVid ...`). Any other line must be `Field=value` with a field of that file, once
  in a record;
- a set's names joined by `+` (or `|`), as in the tables; a short array's values with spaces (`SizeXYZ=10 10 20`);
  the 17 values of `NoFrame`, `SFX`, `ChildX`, `ChildY`, `ChildZ`, `ChildVid` and `NoChild`, one per animation from
  STAND to DEATH2, with tabs (or spaces); `Wave=` the sound's files with spaces;
- a field the record leaves out, or gives with nothing after its `=`, stays as it is. A field given sets all its
  values: all 17 of an array (a new type starts at 0 anyway), all eight files of `Wave` (those not written empty);
- the fields are our columns (MODDING-constants.md "The columns, with RESTool's names"); `ForMoveUpDownZ`, `LifeTime`
  and `Reserved` together are our `unknown_54` (one of them given, the others are 0; `Reserved` is 16 bytes in hex,
  or empty), skipped by the engine anyway. `WEAP.ini` is read by PLACE: its `MaxAmmo` is our `lifeTime`, `Icon` our
  `ammo`, `EnemyRating` our `iconFrame`, `DeadZone` our `priority` and `Period` our `unknown_40`, the dead zone - a
  float, which RESTool shows as the whole number of its bits (70 px: 1116471296), so a number with a point there
  leaves the mod out.

Numbers in such a file are read as in the tables ("Names, not numbers"): `NVid`, the number after a weapon's or a
sound's dashes, and the numbers in `LinkVid`, `NWeapon`, `ChildVid` and `SFX` are the game's own (`NVid=258` changes
Charybdis's mortar, `ChildVid` 342 throws its shell); what the mod adds it names - `NVid=car`,
`;-------------------------car_gun` and `NWeapon=car_gun`, a name among the 17 `ChildVid` or `SFX` values - or takes
from a mod of its `requires=` as `mod:name`. An `NVid` or a record's number that is not the game's leaves the mod out:
`NVid=1300` "no object 1300 in the game (a mod's object is named, not numbered)", a weapon 055 "no weapon 55 in the
game" (a number in `LinkVid` and the others is taken as it is, as in the tables). A file
exported from a whole game shows the things a modder added there by numbers that mean nothing on another computer,
so he names them. Numbers local to the mod, renumbered at the merge as a map's are, were weighed and left out: the
game's own range grows with OpenLocoland's types (938-958, 1100-1205 so far), so a mod's number of today could mean
one of the game's types tomorrow, and nothing in the file would show it.

A mistake leaves the mod out as one in its tables does, and `logs\mods.txt` names the file, the line and the field:
"OBJ.ini:12: MaxHP 'abc': not a number", "WEAP.ini:3: Period '70.5': not a whole number (a float's bits)",
"OBJ.ini:20: MaxHp is not a field of OBJ.ini", "OBJ.ini:7: a record without NVid=", "SFX.ini:2: Wave has at most 8
files, not 9", "WEAP.ini:1: a record needs its weapon's number or a name after the dashes". A value the same mod
gives twice, differently - in a table and in a RESTool file, or in two records - leaves it out too ("OBJ.ini:3: MaxHP
'6': this mod gives objects 259 maxHp another value already"); the same value twice is fine. Every value a record
gives is the mod's: a record of the game kept as it was exported sets all its values to themselves, and another mod
that changes one of them is then in conflict with it. So from a whole game's export a mod keeps only the records it
changes or adds, and in them only the fields it changes (MODDING.md "If you come from RESTool").

`res_tool.py restool-unpack <objects.res> <folder>` writes the game's data in that layout (code page 1251, CRLF; the
text at each file's top is ours: the section line, a note, the layout's lines; after each OBJ.ini record a comment
line naming the 17 animations), after checking that it reads back to the same bytes, and `restool-pack <folder>
<objects.res>` reads such a folder back, every record whole. A set is written with RESTool's names joined by `+` (for
8 `beh_random_move`; a value with a bit RESTool has no name for as one number), a class by its name, the CNST colours
in hex (`SelectUnitGamma=0xDD00`). Compared with RESTool's own Unpack of the Polish Steam game's `objects.res` (536,629
bytes; the maintainer's, 2026-12-03): with the top of each of its files and its own comment line under each OBJ.ini
record put in place of ours, our files are its files byte for byte (OBJ.ini 695,623 bytes, 796 records; WEAP.ini
18,355, 55; SFX.ini 13,039, 164; CNST.ini 2,679, 26), and its files read back give that `objects.res` byte for byte
(`test_mods.py <objects.res> --restool-sample <folder>`; the sample stays outside the repository). Whether RESTool's
Pack takes our files was not tried. `test_mods.py` also applies a mod made of the whole game's four files (every value
set to itself: the same file, C++ and Python alike), each example mod rewritten in RESTool's form (the same bytes and
numbers as its tables), and 4 cases of RESTool files with the mistakes above, names, `requires=`, UTF-8 and a table
beside them. Checked in the rig (2026-12-03, POLIGON, 1024 x 768): the example mortar-test with its tables replaced by
`OBJ.ini` and `WEAP.ini` (made from them as that test makes them), beside gear-car and a copy of it - `mods.txt`
"mortar-test: on - 3 new objects, 2 new weapons", its car on the factory's list, named in the panel's tip ("Charybdis
mortar car"), priced 40, queued from the player's panel and released 48 s after the car before it (40 s in the
factory's time unit of 1200 ms), the money 900 -> 770 for the four cars, and the train with them leaving the factory.

**One file per thing** (`mod_json.h`, `mods_merge.h` `read_manifest`, `read_json`, `JsonThings`; `res_tool.py`
`manifest_of`, `json_parts`, the same rule; `notes\plany\plan-mod-formats.md`, its decisions of 2026-12-09; asked on
Discord by a modder, 2026-12-04: "smaller json files instead of one giant table"). A mod may write its things as JSON
files, one per thing, instead of the tables or beside them: `objects\<name>.json` an object type (its fields, its
animations, its palette and names, and the parts it names written in place), `weapons\<name>.json` and
`sounds\<name>.json` a weapon or a sound that stands alone. MODDING.md "One file per object" has the mortar car as the
worked example; here is the rule.

- *Reading.* UTF-8 (a BOM taken), read leniently - `//` and `/* */` comments and a comma before a `}` or `]` are made
  spaces first, every other letter keeping its line and column -, and otherwise as Python's `json` reads, mistake for
  mistake at the same line and column: the C++ reader (`mod_json.h`, our own, no outside code) follows the scanner of
  Python's `_json` module check for check, because `res_tool.py` reads the same files with Python's `json` and
  `test_mods.py` compares the two reports word for word. Numbers are kept as written (a cell's text: `1e2` stays
  `1e2`), a key written twice is an error. Our tools write plain JSON any program reads (`mod_convert.py`).
- *Every file says its format*: `"format": 1` at a file's top (and in `mod.json`); missing, not a whole number, or higher
  than the reader knows (`JSON_FORMAT`) leaves the mod out with "format 2: this OpenLocoland reads format 1 - the mod
  needs a newer one". An unknown key - of a thing, of its animation, of its palette block - is a warning (the list
  `WARNINGS`, as an unknown column above): the key is left out, the mod loaded, and `logs\mods.txt` names the file and
  the key, with the field it probably meant ("warning: w: objects\post.json: syncwithparent: no field syncwithparent
  in an object type - syncWithParent? - left out"; `like_name` in mods_merge.h and res_tool.py: the same name in other
  capitals, else the nearest by letters changed, added, left out or swapped side by side - one for a key under 6
  letters, two from 6 up, none under 3 - and no hint when two names are as near: a wrong hint is worse than none; a
  table's unknown column says it the same way, "no column damageVz in objects - damageVs?"); `"note"` (anything) and
  keys starting with `x-` are skipped, and `"$schema"` at a file's top.
- *The manifest*, `mod.json`: `format`, `id` (when given, the folder's name), `name`, `version`, `author`,
  `description`, `openlocoland` (the version it needs: a game with a lower one leaves it out, "it needs OpenLocoland 0.3
  or newer, this is 0.2.15-beta.3"; both read as the launcher's update check reads the game's own version,
  `update_version.h` - a pre-release below the release it leads to, so `0.2.15-beta.2` loads on 0.2.15-beta.2, beta.3
  and 0.2.15 and `0.2.15` not on a beta of it; a build after a test version's tag counts as the next test version,
  `v0.2.15-beta.4-128-g...` as 0.2.15-beta.5, one after a release as that release, `game_release`, 560; an ask that is no such version,
  `1`, read as version= is; a build without a version number, `dev`, takes it), `depends` (a list: what `requires=`
  is), `enabled` (`false` is `enabled=0`), `order` (below), `scripts` (the order of its script files, "A mod's script"
  below), `everyMap` (`true`: its script runs on every level of play, "Which levels" below; true or false, anything
  else is the mod's error; read since 0.2.15-beta.5, `mods_merge.h` `EVERY_MAP_SINCE` - an older game refuses the
  whole mod.json for a key it does not know, and v0.2.15-beta.4 does so before it reads `openlocoland`: a floor there
  does not change its message ("everyMap: no such key in a mod.json", checked on the released beta.4); a mod with
  `true` and no `openlocoland` of at least that version gets a warning naming it, so that it says what it needs), `note`, `x-...`. `categories` is kept for later: the report says "not supported yet - the rest of the mod
  loads". A folder with `mod.ini` and `mod.json` both is
  left out ("a mod has one or the other"). Everything that read `mod.ini` reads either (`read_manifest`: the mods'
  copies and versions, `requires=`, the names the launcher and the MODS page show, the mods a map uses).
- *Things become rows.* Each file gives rows of the tables (objects, animations, weapons, sounds), as RESTool's files do,
  each cell named by its path in the file (`Tsv.labels`); everything after that is the tables' rule, unchanged - the
  names, `requires=`, the values (`cell_bytes`), the owners and conflicts, the numbers, the sizes, `STAND 1`, the
  report's counts. The keys are the tables' column names (and RESTool's, where they are the same field: `MaxHP`),
  `"animations"` an object of animations by name (`STAND`, `ANI_DEATH`, `HIT` ...: `anim_index`), each of the
  animation's fields. A value is a cell's text: a number as written, a text as it is, `/` made `\` in a path (in JSON
  `\0` of `vid\015wheel.vid` is a mistake: "a backslash JSON does not know"), `game:<number>` a thing of the game where
  a field names a thing, `null` 0 (or nothing, for a text), `true`, `false`, a list or an object where a value is
  expected an error. The rows come after the tables' and RESTool's, in the order the files are read: `objects\` first -
  those `mod.json`'s `"order"` names first, in that order, the rest by name -, then `weapons\` and `sounds\`; within a
  file a thing's own row before the things written in it, depth first. The order is the order the new names are
  numbered (a fresh game's numbers) and the palette's. `"order"` is optional: without it the files are read by their
  names (compared in ASCII, small letters first, then as written - `json_names`, `json_files`), so the same mod gives
  the same numbers on every computer: nothing here depends on the file system's listing, the locale or the time (a
  game played in lockstep by several players will need that). `mod_convert.py` writes `"order"` so a converted mod
  numbers its things as its tables did.
- *Things written in place.* Where a field names a thing (`linkNvid`, `weaponIndex`, an animation's `childNvid` and `sfx`:
  `REFERENCES` of `mod_fields.h`) an object there is a thing of its own, of the table the field names, named by its
  `"id"`, else from its place: `<owner>.link`, `<owner>.weapon`, `<owner>.<ANIMATION>.child`, `<owner>.<ANIMATION>.sfx`
  (stable from one start to the next, so maps keep their objects). It is a thing of the mod like any other
  (`mod:car.link` in `numbers.tsv`, a map's `.mods`, another mod's cell).
- *`base`.* `"base"` starts a new thing as a copy of another of its kind, and the file's own fields then replace the
  copy's, an animation's field by field; `null` takes a field or an animation away (zeros). The base may be one of the
  game's (`"game:25"`) or of a mod of `depends` (`"mod:name"`) - every field of its record (a float by its bits,
  `0x...`, so nothing is rounded), every animation that is not all zeros - or a thing of this mod (`"name"`, or
  `"<this mod>:name"`, a thing written in place too: `"car.link"`), in any of its JSON files or its tables: the values
  that thing's own rows give, its own base's taken in first. So the bases are taken in once every file is read
  (`JsonThings::take_bases`, `res_tool.py` `json_bases`), whatever order the files come in; bases that go round in a
  circle are a mistake naming the files ("objects\y.json: base: 'x': the bases go round in a circle - objects\x.json,
  objects\y.json"). A copy shares what its base names (the base's gun, its weapon) unless it names its own. The copied
  cells count among the report's values. A base's own numbers (its link, its weapon) are taken as they are, without
  the warnings of "Links the report checks"; a weapon or a sound of the mod that is only a base counts as used.
  `"base"` makes a new thing; to change one that exists there is `"changes"`, below.
- *`changes`.* A file's thing with `"changes": "game:258"` (or `"mod:name"`) changes that thing instead of adding one, as
  a numbered row of a table does; things written in it are new. Not in a thing written in place, nor with `base`;
  `palette` and `names` are only for a new type.
- *The palette and the names* (`ThingPalette`, `ThingName` of `ModResult`; `mods.cpp` `read_palette` and the names'
  loop). A file's own type is offered (MODS, army 0) unless
  its `"palette"` says `false`; a type written in place is not offered (a `-` row) unless it has a `"palette"` of its
  own (`true`, or `{"group": ..., "army": 0-3}`): it is a part - a gun, a wreck, a light's next phase -, and its icon in
  the user's cell shows it already. The tables keep their rule (a linked type is offered unless `-`), so no mod of
  today changes. `"names"`: `{"en": ..., "pl": ...}`, a language's code of two or three small letters.
- *One thing, one place* (decision 9 of the plan, for everything a mod says of a thing). Inside one mod a thing is
  defined once, and each of its values said once: a mistake that leaves the mod out and names both places. A name
  defined in a JSON file and in a table row (or `OBJ.ini`): "objects\car.json: car is defined in objects.tsv:2 too - a
  name is defined once, in a table or in a JSON file"; in two JSON files the same. A value given by a JSON file and by a
  table or RESTool's file differently ("this mod gives ... another value already"). A thing's place in the palette in
  its JSON file and in `palette.tsv` ("objects\car.json (palette): car has a row in palette.tsv:2 too"), its name in a
  language in its `"names"` and in that language's `strings.ini` (`json_doubles`); a part written in place that says
  nothing of its palette gives no palette, so `palette.tsv` may offer it. When `colours`, `events` or an icon come into
  the JSON files, the same rule. Within the tables themselves the old rule stays, so the mods of today load as they did:
  a type's later row is taken - and `logs\mods.txt` now says it of the side files ("p5:t: palette.tsv:3: a row of t
  again (also palette.tsv:2) - the later is taken; a thing is said once"; the same of `colours.tsv`, `events.tsv` and a
  `strings.ini`'s `[Units]`). Across mods the order decides, as today.
- *Mistakes* leave the mod out whole and name the file, the path in it, what was found and what was expected:
  `objects\car.json: linkNvid.weaponIndex.reloadTime 'soon': not a number`, `objects\car.json:3:3: a comma is missing
  before this` (a mistake of the text: its line and column), `objects\x.json: names.EN: a language is its code`.
- *What else.* A map's export packs a mod's `.json` files as its other data files (`editor_exchange.cpp`
  `mod_data_file`); a mod that adds a type only in JSON counts as one that adds types (`adds_objects`). Not in JSON yet:
  `colours.tsv`, `events.tsv` and the constants (they stay files beside the JSON ones and name the things as before),
  a mod's palette categories.

**From tables to JSON and back** (`tools\mod_convert.py`). `to-json <mod folder> <new folder>` writes what the tables and
RESTool's files say as JSON files: a file for each type the palette offers or the mod changes; a type one other type
links or one animation throws and the palette leaves out (`-`) inside its user; a weapon or a sound one type takes
inside it; every cell the tables give (zeros too, so the merged file and the report's count stay the same); the `#`
lines above a row as its `"note"`; `palette.tsv` rows and `[Units]` names in the things; `mod.ini` as `mod.json`,
with `"order"` the tables' order of the types (a thing that would be met out of that order gets a file of its own). What
has no place in a thing stays in its file (a palette row of no type, `constants.tsv`, `colours.tsv`, `events.tsv`), and
the rest of the folder is copied. `to-tables <mod folder> <new folder> [<objects.res>]` writes the rows back (after the
mod's own tables), `"note"` as `#` lines, palette rows, names and `mod.ini`; a thing with a `base` is written out
whole, so it needs the game's `objects.res`. `test_mods.py` converts each example mod (and each mod given with
`--round-trip <folder>`) to JSON and back and checks that the three forms give the same merged `objects.res`, the
same new types with the same numbers and the same report line, by C++ and Python alike (2026-12-09: both examples and a
modder's two plant mods, `test-plants` with its weapon used by no type and with its `plant_life` used by two).

Checked in the rig (2026-12-09, the sandbox map, 1024 x 768, one job of five starts): the example `mortar-test` as
tables, then its JSON twin from `mod_convert.py to-json` (the number table of the first start kept, as on a player's
game) - `mods\.merged\` byte for byte the same (`objects.res`, `numbers.tsv`, the icon atlases 455icon / 944pal at all
three sizes), `logs\mods.txt` the same mod, name and icon lines, the car picked in the editor's palette by its number
named the same; the twin with the sandbox's script asking `GetModVid` (1300, 1302, `car` alone 1301,
`mortar-test:nothing` 0) and with the launcher's box Mods unticked (0 for all); a mod with a comma missing beside it -
"broken: not loaded - objects\thing.json:4:3: a comma is missing before this", the twin loaded, the map started. Not seen
there: the mortar the script made by its number (it was outside the screenshot's view).

**One description of the fields** (`tools\mod_fields.py`; decision 10 of the plan: as more becomes moddable, the lists
must not drift). The fields of an object type, an animation, a weapon and a sound - name, kind of value, place in the
game's record, RESTool's name of the same field, the table of things it names, a few words of what it is - and the
names the engine's values take (classes, sprite types, flags, behaviours, animations) are written once there.
`res_tool.py` takes its lists from it (`OBJ_HEAD`, `WEAPON`, `KINDS`, `COLUMN_ALIASES`, `REFERENCES` ...), and
`python tools\mod_fields.py` makes the rest from it: `src\LocoFix\mod_fields.h` (`CLASSES`, `SPRITE_TYPES` ...,
`OBJECT_COLUMNS` ..., `COLUMN_ALIASES`, `ANIMATIONS`, `REFERENCES`, included by `mods_merge.h`) and the JSON schemas
for editors in `docs\schema\` (`object`, `weapon`, `sound`, `mod`: the keys with their words, the names of classes and
flags to complete, a thing written in place as the other file's schema). `test_mods.py` runs `mod_fields.py --check`
first and fails when a made file is not what the description makes. Still by hand, in both languages and checked by the
RESTool cases: RESTool's own file layout (`RT_OBJ`, `RT_WEAP`, `RT_CONSTANTS`), which is that tool's format, not our
fields; and the words of the errors.

- **The mod's own files.** `imageFile` and the sounds' files are names in the game folder (`vid\258.vid`).
  When the mod's folder has a file of that name (`mods\<name>\vid\my.vid`), that one is used. A type whose
  picture cannot be read is not loaded at all: `logs\error.log` says "Unknown format file" or "Couldn't
  open" with the name, and a map's objects of that type are skipped (see "Switching mods off").
- **Names for the player** are not in the tables (the `name` column is only the data's own label, like the
  authors' Russian ones). The player sees the name from the mod's `lang\<code>\strings.ini`, UTF-8 like the
  rest of the mod (the game converts it to the language's code page), keyed by the mod's names:

  ```ini
  [Units]
  mortar=Mortar
  car=Charybdis mortar car
  ```

  The chosen language's file first, then English, then the `name` column.

**The editor's palette.** Every new type of a mod in use is in the palette, in the group MODS by default,
named as above (the search finds it by name or number), with its icon (below, "Icons"). `palette.tsv` can put a type into another group - a car
into one of the Vehicles' groups (`GroupTrainCombat`, `GroupTrainSupply` ...), where Train arrivals offers
it too, also in its click-and-hold strip -, leave one out (`-`: a car's gun, a dead form, a part linked on
another type, which that type's cell shows on it already) and give it the
army it is placed in with AS IN THE MISSIONS (0 ours, 1 the enemy's, 2 neutral, 3 pirates; 0 by default):

```
nvid	group	army
mortar		1
car	GroupTrainCombat	0
car_gun	-	0
```

The group is a key of `game/editor/palette.tsv`; empty is MODS. A type with no row here (nor a JSON `"palette"`)
whose `flags` hold the game's own `P_SkipMapEd` (0x2000, "not placed in the map editor") is left out of the palette
as `-` leaves it out (`read_palette`; `logs\LocoFix.log` says "not in the editor's palette (P_SkipMapEd)" for each):
a light or a dead form marked the way the game marks its own (paulevs's suggestion on the project's Discord,
2026-12-06). A row wins over the flag, since a copy of one of the game's types takes its flags with it: 392 of the
game's 804 types have it - the street lamp 157, which the example `night-lamps` offers in GroupRailway, among them -
and 8 of those are in the editor's palette all the same. `res_tool.py show` says which applies.

**A thing riding on a car.** A car carries one type linked on it (`linkNvid`, at `linkOffsetX/Y/Z` from the car's
middle: forward, aside, up), and that type may carry one of its own, and so on: the engine makes the chain with the car,
turns and moves every link with it in its 32 directions, on ramps and bridges, and deletes it with the car. The game's
armed cars link their gun so; nothing makes the link a gun but its data. A thing that is not a gun - a load, a light -
is a type of sprite type `U_Sprite` (0x400, the cars' guns' type: nothing takes it for a target or a building on its own) with
no weapon (`weaponIndex` 0) and 0 hit points (as the game's decorations: never shot off the car, so the repair point
has nothing to rebuild on it); it shows its picture's `STAND` frames, turning if it has more than one. A light riding
along is one more link: the game's halos and patches of light (VID 558, the gear's shine; VID 555, the big chimney's
light on the ground) linked under the thing, with an offset that brings them down to the ground (`linkOffsetZ`
below 0). The example `gear-car` links the golden gear on the platform car and its halo and light under the gear.

**A part in step with its parent** (`syncWithParent`; `linked_phase.cpp`, `mods.cpp` `mods_in_step`, `mods_merge.h`
`in_step_lines`, the same in `res_tool.py`; asked on Discord, 2026-12-09: a buoy's blinking lamp and the pool of light
linked under it out of step, each pair differently). Every object starts at a random frame of its `STAND` and a random
moment of its first frame, and a linked part is an object of its own with its own random start (engine.md "Linked parts
and their frames"). `syncWithParent` 1 on a part makes it take its parent's phase as it is made: the frame as far into
its animation as the parent's is (modulo the part's own frame count) and the parent's `updateTime`. The rule, and why:
- *Not scaled.* Both move one frame on whenever the game's time passes a multiple of their picture's frame time, one
  frame a step, so "as far in" counts the same ticks for both; scaling a 4-frame light onto an 8-frame lamp would only
  line them up once. Same count and same frame time: in step for good. Another count: each loops its own, tied in
  time (a 4-frame light blinks twice to the lamp's once). Another frame time, or one of the two a Primitive (class 6,
  which counts its own time): they start together and drift. `LocoFix.log` says which for each pair of types, once.
- *The parent's phase, whatever it is.* A parent with `P_OnePhase` is on its first frame, so its part is too; one with a
  random start passes its random start on. Every parent keeps its own, so the pairs stay out of step with each other.
- *Mods only, one type at a time.* The value is OpenLocoland's own, kept beside the game's record (`OWN` in
  `mod_fields.py`, `Object::own` in the merge; never written into `objects.res`, so a map's `vids.tsv` and `res_tool.py
  unpack` / `pack` have no such column: `RECORD_COLUMNS`). The game's types and every type a mod does not give it are
  made exactly as before.
- *The random numbers.* The part's own `rand()` calls (its `updateTime` and its frame, in `Object_Construct`) are made
  as before and their results replaced, so the sequence - and every other object of a map with mods - is the same as
  without the option; nothing comes from the drawing, the frame rate or the real clock (multiplayer in lockstep).
- *When.* At `Object_CreateLinked`, so a part placed in the editor, made as a level loads (a saved map, Run the level),
  made again by `ACT_CHANGE_VID` or rebuilt by the repair point all take it. Later the engine keeps them together itself:
  turning keeps a frame's place in its animation, and the parent's new animation (`DEATH` of a buoy shot, `GO` of a car
  that moves) is passed on to a part with no weapon, both restarted on their first frame (`Object_SetAnimation`) - in
  step again when the part's update comes before the parent's in that step (`GameWorld_Run` updates each layer's list
  from its end, and a part is added after its parent, so in one layer it usually is; one frame apart otherwise); not
  looked at in the game.
- *The report.* `logs\mods.txt` says each type given it: "blinking-post:post_light: syncWithParent: starts on the
  frame of the type it is linked on (blinking-post:post); the two stay in step when their pictures change frame at the
  same pace (LocoFix.log says it for each pair)" - the report does not read the pictures, so whether a pair stays
  together is said by the game itself, in LocoFix.log's `linked phase:` line - or for a type no type links (its
  `linkNvid`, after the mod is applied) "...: syncWithParent: no type links it (linkNvid) - it is nobody's part, so the
  value does nothing" - the mod loads. A value that is not a number leaves the mod out, as any. `test_mods.py` case
  `in-step` and the example `blinking-post` check both readers alike.
- *Checked in the test rig* (2026-12-09, the sandbox map, four posts of `blinking-post`, the object dumps of
  `LOCOFIX_RECORD_DUMP`): placed in the editor, after Run the level and with the saved map played at seed 777 every
  light on its own lamp's frame (160 of 160 pairs), the posts on four different frames; the same mod without the field
  on the build before: 40 of 160 (one pair by chance), and the posts' own frames the same as with it - the random
  sequence untouched. Missions 1 and 8 at a fixed seed and a 16 ms step: the frame record (`LOCOFIX_RECORD_TICKS`) the
  same as the build before, frame for frame, mission 1 also with the mod in use. Not tried: a parent shot or moving, a
  Primitive part, pictures of another frame count or frame time.

**A car's role** (`carRole`; `car_roles.cpp`, `mods.cpp` `write_car_roles`, `mods_merge.h` `car_role_of` /
`car_role_lines`, the same in `res_tool.py`). The engine knows the ammunition car and the repair car by their type's
number alone, 45 and 85, in 22 places of 9 functions (engine.md "Repair car and arsenal"). A mod's type has a number
of its own (1300 and up), so a copy of either was a plain wagon. `carRole` `ammo` / `repair` on a type makes each of
those places take it for the game's car:
- *One table.* `g_counts_as[nvid]`: a type's own number, or 45 / 85 for a type with a role. A place is a stub that
  looks the number up and then does the engine's own comparison and jump, every other register and the flags as they
  were. The list with the bytes is `SITES`; it is the whole of them (every comparison of `Vid.nvid` with 45 or 85 in
  the exe).
- *Only when a mod gives a role.* The stubs go in as the game opens the merged `objects.res`, all of them or - other
  bytes at one - none. Without such a mod not a byte of the engine's code changes.
- *Kept beside the record* (`OWN`, as `syncWithParent`), so `objects.res` and a map's `vids.tsv` know nothing of it. A
  network match compares the files of `mods\.merged\`, so the roles are written there too (`roles.tsv`, only when there
  are any): two games whose mods give other roles are refused, as with any other difference of the mods.
- *A mistake.* Both roles at once, another word or number: the mod is left out, as with any wrong value. On a type that
  is no `B_Engine` the report says that it does nothing. `test_mods.py` case `car-role`: both readers the same.
- *Scripts.* `GetVid(nvid, VID_ROLE)` (130, `export.lgc`; `car_roles_extern`) gives 45, 85 or 0. The mine's script
  (`F086_0`, `ai_default_event.lgc`) asks it instead of the number 85: the engine lets such a car drive at a mine with
  the "take it away" cursor, and the script blew it up. The room for one more mine is the car's own type's.
- *Left as they are.* The enemy's scripts that count repair cars (`ai_functions.lgc`, `trainstact.lgc`: a train goes
  home to be mended or not) and the missions the editor writes ask for 85 by its number; a mod's repair car in an
  enemy's train mends it, but the plans do not count on it.
- *The report's help for a new type* (587 step 2; `counts_lines` and `wav_problem`, the same in both languages): a
  new type that can be hit - spriteClass B_Unit, B_Building, B_Plane, B_Engine, B_Depo or B_Balloon (2, 3, 4, 21, 24,
  26) with maxHp above 0 - with no `countsAs` (`base` writes it) and no `carRole`, and not a part of another type (a
  `linkNvid`, a `nextGun`, a thrown child of an animation), gets a line in `logs\mods.txt`: it counts as nothing in the
  missions' lists, and a car (B_Engine) as a unit of either side with no points - `armies.lgc` `ModLists`: a new type
  whose `VID_BASE` is 0 goes into ARMY0 and ARMY1 when its class is B_ENGINE (`k=3`) and into none of SCORE and DIFF,
  any other class into no list. A WAV a mod's sound row names that is not 22050 Hz, 16 bit, mono PCM gets a line saying
  what it is, where the row names it; how such a file plays is not measured. A file that is no WAV at all gets
  `warning: <mod>: <file>: <cell> <wav>: not a WAV file (RIFF WAVE)` - a sound never heard is the mod's fault. Only the
  file's first 64 KB are read (`WAV_HEAD_READ`): a fmt chunk beyond them is not looked at, and no line; a chunk's size
  is checked against what is left before it is stepped over (a broken size cannot stop the loop in the 32-bit DLL).
  These lines (but "not a WAV file"), the rate of fire's below and the other lines of a mod's types (carRole, prices,
  sizes) do not start with `warning: `: the launcher's window of the mods counts and shows only those (mods.cpp
  `window_content`; the menu's MODS page and the launcher's Mods line show no count of warnings), so they raise no
  count and no colour there - they are in `logs\mods.txt` and res_tool.py's output. The read files: each sound file of a mod (its head) and
  the picture of each new car with a gun of `reloadTime` above 0 and of its guns (their first 4 KB, `VID_HEAD_READ`: the
  HEAD is the first chunk of every picture of the game), the game's own under the game folder when a mod's type uses
  one - each picture once a merge (`State.frame_speeds`). The stand-in set of 126 types (9 mods, no sounds): 28 more
  files opened, about 5 ms of a merge of about 150 ms (the lowest of 48 runs each, a busy machine).
- *What a new type counts as* (`countsAs`, 578; `car_roles.cpp` `car_base`, `mods.cpp` `write_bases`, `mods_merge.h`
  `counts_as_of`). The game's scripts know the trains, guns and buildings by their numbers - the lists of who has won
  or lost, the points, the hit points by difficulty (`constants.lgc`), the enemy's plans. A new type is in none of
  them. `countsAs` (kept beside the record) is the game's type it counts as there: a JSON thing's `"base": "game:N"`
  gives N by itself, a base of the mod's own or of a mod it depends on passes its own on, a table row writes it (only
  a number below 1300 counts). `GetVid(nvid, VID_BASE)` (131; `#define`d with `MOD_BASES` in `mods\.merged\bases.lgc`, so only when a mod in
  use adds a type or a role - a level without one keeps its defines' count) gives: a game's type itself; a car with a role its role
  (the role decides, not the base); a new type its `countsAs`, but never 45 / 85 without the role (the engine does not
  take such a car for one, so the scripts must not); else 0, a type made from nothing; -1 for a number from 1300 up that
  no type has (a script walks the new types by it). The new types are written to
  `mods\.merged\bases.tsv` (nvid, countsAs; every new type, only when there are any), so two games whose mods count
  otherwise are refused. The report's values do not count it.
  The lists take them (`armies.lgc` `ModLists`, run by InitDefault): constants.lgc's ARMY0 / ARMY1, SCORE (with its
  weight) and DIFF lists have room for 96 under `#ifdef MOD_BASES`, and each new type goes after the game's types it
  counts as; a car counting as nothing goes into both sides' lists (UnitStands counts every car). The room is 95
  entries (the 96th stays 0): the game's own take 16 (ARMY0), 19 (ARMY1), 32 (SCORE), 28 (DIFF), so 79, 76, 63 and
  67 new types fit, the first by their numbers. ModLists stops at the end - nothing is written past it - and logs
  "NO ROOM in:" for a type left out; `logs\mods.txt` names them too ("N new type(s) left out of the game's list of
  ...", `mod_lists.h`, whose lists `tools/test_mod_lists.py` checks against every constants.lgc patch). `MOD_BASES` is
  defined only when a mod in use has new types: `maps\script\mod_bases.lgc` (a comment, included by constants.lgc) is
  opened as `mods\.merged\bases.lgc` then (`mod_bases_file`, options.cpp's CreateFileA, as `mods.lgc` for the mods'
  scripts), so every other level compiles to the bytecode it had but for ArmyVidBase (outside `#ifdef`: +54 bytes, one
  symbol). Not summed in `GetVid(N, VID_COUNTn)`: scripts compare
  a count with the units they then find by that number - the towers (117, the editor's lines), wholes.lgc's fountains,
  IsNoDepo (102), the enemy's factory and repair point (102 / 104, trainstact.lgc), the planes (40 / 262 / 263,
  fly.lgc), the mines and their repair cars (86 / 85), the robots (84 / 70), the fort's guns (162 / 165,
  ai_functions.lgc), the money of 165 (gametact.lgc) - and a mod's type would be counted and never found.
  The enemy's plans ask `GetVid(GetUnitVid(car), VID_BASE)` where they asked the car's number, under `#ifdef
  MOD_BASES`: TrainHasUnitVid and TrainHasWoundedRepair (ai_functions.lgc), CountNVidInTrain and the train's handle
  moved to its locomotive (trainstactfunctions.lgc, also in the en / pl packs' own copies: `test_mod_lists.py`), the
  repair car's mines (trainstact.lgc), the FIRES AT A POINT order's car (OrderSalvo, editor_mission.cpp). So a mod's
  locomotive made from 5 / 10 is a locomotive to the computer's trains and a car with a role does its car's work.
  "Has the player a train" asks `ArmyVidBase(nvid, army)` (armies.lgc): ArmyVid's count and, under `MOD_BASES`, the
  counts of the new types whose base is nvid (ModLists keeps them, every new type with a base: room for 748, not the
  lists' 95; a type made from another mod's type has
  that type's `countsAs` already, the whole chain down to the game's type, so one look is enough). The editor's
  arrivals ask it (`ArrivalTrains`: THE PLAYER HAS NO TRAIN, fewer / more trains than n, the enemy's trains; NO
  LOCOMOTIVE AND A FACTORY OF ITS OWN), and the template's and the sandbox's reinforcement line. ArmyVid itself stays the
  type's own count: the lists' walkers (NoArmyUnits, PlayerUnits, PvpUnits) call it for every entry, the new types
  among them, and would count a mod's locomotive twice. Left as they were: DESTROY ALL OF a type and the car to bring
  (the author named that type), CAPTURE BUILDINGS and the factory questions (a mod's building - with the fort's
  sockets, later). The game's own missions (l01-l20) and authors' maps keep their own line
  `GetVid(5,VID_COUNT0)+GetVid(10,VID_COUNT0)==0` - a mod's locomotive is not a train there (MODDING.md says the
  line to write instead).
- *Mines need shells.* A mine is one of the repair car's own shells (`Engine_Action`), so a mod's car whose weapon has
  none mends the train and lays nothing; it takes no mine either (the explosion of a full car).
- *Checked in the game* (2026-12-22, a neutral test mod on one map, recorded): the game's own 45 and 85, a mod's copies of
  them with the role, the copies without it, platform cars with the role. With the role the guns of the train fill a
  shot a second and the damaged cars are mended, a mine is laid by the mouse (the car's shell 1 to 0) and an enemy's
  mine taken away (0 to 1, the cursor is the repair car's), a click on an enemy's factory from the ammunition car gives
  the attack cursor; without it nothing is filled or mended and the train blows up on the mine. A platform car mends and
  fills and lays no mines. Not tried: a network match with such cars.

**More guns on a car** (`nextGun` and what goes with it; `car_guns.cpp`, `mods.cpp` `car_guns_of` / `write_car_guns`,
`mods_merge.h` `gun_chain` / `car_gun_lines`, the same in `res_tool.py`). A car's gun is the object its type links
(`linkNvid`). The links of an object are a chain that moves, shows, changes army and goes with it, but the engine aims
only the first of them (`Engine_UpdateAttack`) and keeps only the first at its place when the car turns
(`Object_SetDirection`). `nextGun` on a car names one more gun, on that gun the next, up to eight; each says where it
sits (`gunRight`, `gunAhead`, `gunUp`, px from the car's own place, the same axes as `linkOffsetX`, `linkOffsetY`,
`linkOffsetZ`: ahead is Y), the way it faces at rest (`gunFacing`, degrees clockwise from the car's front) and how far it
turns to either side of that (`gunArc`).
- *Made* right after `Object_CreateLinked` (linked_phase.cpp's hook), at the end of the car's chain: a car placed, built,
  or loaded from a save (a save holds no parts, so aim and reloading start anew, as for the car's own gun).
- *Aimed* after the car's own step (`Engine_Action` 0x82): a target out of its range or its arc is dropped, a new one
  looked for with the engine's `Object_FindTarget`, the shot is the engine's `Object_UpdateAttack`. It fires on its own only
  when the car's gun would (`beh_aggressive` of the car; on a car that links no gun, of the extra gun's own weapon), and at the target the train is ordered to attack first when it
  can. The arc is asked in `may_target` (factions.cpp), so a gun picks the best target of its own side. No `rand()`:
  a gun without a target looks for one in its own quarter of every half second.
- *Its shells* come from the car's store, as the engine has it for any part of the chain. `shotsPerShell` makes one shell
  of the store that many of its shots.
- *Damage* goes to the car's own gun while it stands, then to the car: an extra gun is not hit and needs no hit points.
  When the car's own gun is shot off the others stay (`car_guns_dying`: the engine would delete what is linked behind
  it) and a gun made again by a repair goes in front of them. A car's death is passed on to them, and the glow of the
  player's train and of the car under the cursor.
- *Fires.* The fire of a damaged car or gun (VID 300, a Linker) is hung at the end of the chain, so behind the extra guns:
  it is put back on what it burns on after each turn, and the car's own gun takes its fire along when it goes (the fire
  reads its place from the gun).
- *Only when a mod asks.* The four hooks go in as the game opens the merged `objects.res`. The fields are kept beside the
  record; `mods\.merged\guns.tsv` holds them for a network match, as `roles.tsv` the roles.
- *A car is no gun.* A list ends at a type of class B_Engine, so nothing of that type is made: it would be made with guns
  of its own, and two cars that name each other would make one another until the game ends.
- *Another type for the car* (`ACT_CHANGE_VID`): the engine takes only the old type's own link off, so the extra guns are
  taken off before it and the new type's made with its link.
- *The report* names a car's extra guns in order, a list that comes back to itself or names a car (it ends there) and a gun
  no car's list leads to. `test_mods.py` case `car-guns`: both readers the same.

**A train that rams holds its fire** (`ramHoldFire`: 1 on a car; `car_guns.cpp` `held`, asked by `may_target`). A train
ordered to ram (`COM_ENGINE_CLASH`) fires on its way like any other. With guns that reach far it often destroys the car it
was sent at before it gets there: the order loses its goal and the train stops short. With such a car in the train no gun
of it picks a car of the train to be rammed until the two stand against each other, and one it was firing at already is
taken from it (the engine asks nobody about a target a gun has). Other enemies are fired at as
always, and a train without such a car does what the original's does.

**Guns that share out their targets** (`spreadFire`: 1 on a gun, the car's own or an extra one; `car_guns.cpp`
`Object_FindTarget_spread`). `Object_FindTarget` takes the nearest of the best targets, and a gun keeps what it has until
that is gone or out of reach, so guns side by side often have the same one. A gun with the field asks twice: first
without what the other guns of its train are shooting at (`may_target` leaves those out), then, when that gives nothing
in its reach, as always - so it helps rather than waits. A target counts as another gun's while it stands and is in that
gun's reach, whether that gun has the field or not. An ordered target never comes from `Object_FindTarget`, so on an
order all the train's guns fire at it. The one hook goes in only when a mod asks; the value is in `guns.tsv`. The game's
own `P_RandomTarget` (a weapon's flag 0x8: while it goes through the candidates, each better one is taken at once with one
chance in three) spreads less and picks farther targets.

**Guns that take only fliers and high things** (`minTargetHeight`: px, on a type that fires; `car_guns.cpp`
`car_guns_high_enough`, asked by `may_target` and by `Object_CanAttack`). A weapon's `kind` is tested against the target's
spriteType alone, and a fort's gun (115, 117, 110) is `U_Unit` as a train, a robot and Charybdis's guns are. For a candidate
of a shooter whose type has the field: a flier (`U_Avia`) passes; a train's car or what rides on one (`carrier_car`'s
walk up the uplinks, any army) does not; anything else passes when its z minus the GRID's ground under its x, y (the cell
`GetGroundZ` 0x420ec0 reads, kept inside the grid) is at least the value. It only narrows `kind`. The same for the car's
own gun, a gun of `nextGun` and a type that fires standing alone: the value is kept by type number (`CarGun.min_height`,
`guns.tsv` column `height`, which a network match compares), and one flag (`g_height_any`) is the only test while no
mod asks. The GRID is the map's heights with the buildings' pictures written into it (`SpriteVid_MarkGroundHeight`), so a
gun on a fort on a slope reads less, and over water it is the bed: the water is not taken as ground (it would part
Charybdis's own guns, and costs a walk over every water tile per candidate). Measured in play (the rig, 2026-12-22,
missions 4, 6, 13, 15, 18 and the try-out map; z - ground): fort or gate gun 115 85-99, citadel 117 112-114, 110 on a mine
or fort 89-94 and 69-70 on the try-out map's ridge fort (its GRID 105 under the gun, the fort at 81), the pirates' tower
gun 140 (uplink 148) 67-76, Charybdis 258 76-79 / 260 60 / eye 256 71 over l06's bed (its swamp tiles at 17), trains 3-7 on
the ground and 35-76 over water and bridges, robots 0, the golem 3, buildings -16 to 0, a detonator 27, fliers 91-175 in
the air and the zeppelin on its cart 16. No value separates the pirates' tower and Charybdis from the ridge fort.
An order: the player's attack (ACT 0x20, `Engine_SetTrainCommand`) and `Engine_UpdateAttack`'s ordered branch ask
`Object_CanAttack` (kind only), not `may_target`, and the cursor asks neither, so a target of the wrong kind gets the
attack cursor, the train takes the order, and its guns do not fire at it. With the field `Object_CanAttack` is hooked
(only when a type has the field; the first 7 bytes checked) and says no for the gun whose kind lets the target through
when the height does not: an order at a ground thing is refused as one of another kind is. An extra gun's ordered target
asks the same (`ordered_here`).

In the test rig (2026-12-22), a private mod's engine with a cab gun and a turret on each side: each turret aims and fires at
its own side only, stops and turns home when its target is gone, and keeps its place on curves. The cab gun shot off, the
turrets stay and go on; made again by a repair, it stands in front of them. The engine destroyed takes them along. A fire on
the cab gun or on the engine keeps its place on a curve, and the gun's goes with the gun. An enemy's engine has them in its
army's colour. With `ramHoldFire` the train sent at a tank wagon and at an enemy's train of five cars fired at neither before
it reached them, then rammed and fired. Missions 1 and 8 without a mod: no frame differs from main's build at a fixed step
(4109 and 4033 frames), nor with the mod in use and none of its cars on the map. Not tried: a network match, more than three guns on a car.

**Lamps at night** (`nightLight`; `mod_looks.cpp`). The map's light darkens the ground and every picture without its own
colours before anything else is drawn (Graphics +0xba0: a channel times (256 - darken) / 256), and a light multiplies what is
on the screen by 1 + itself, two at most (`P_DblLight` doubles the light before it is cut off at 1, so it is two in the middle too). The template's night leaves an eighth of the red, so a
light over dark ground hardly shows. A colour box with `nightLight` is drawn by the engine's own `ColorVid_Draw` as many times
as it takes (six at most) for its middle to reach `1 + (256 / (256 - darken) - 1) * colour` in each channel: white is the day
again. A `P_DblLight` light's
passes are counted as three times each, as before 585, though the light is cut off at 1 before the doubling counts in its
middle: there it stays short of the day (left so: the lamps made on it, the example `night-lights` among them, keep their look). With 1 that is all, drawn exactly as before 585: nothing until the street lamps
are lit (the scripts' limit, below), then the whole of it, the levels rounded to the nearest. With 2 the engine's ordinary pass is drawn first, as without the field, and each
channel then gets the rest up to the more of the two - the ordinary light (`1 + colour * (256 - darken) / 256`, two with
`P_DblLight`) or what the night took: by day the ordinary light alone, by night the night's, with no step at dusk; its levels
are rounded down, so together the passes never give more than the night took. A rainy day (`RAIN_GAMMA1`, not 0 on the
shipped maps) is a little dark, so a 2 gives a little back there. Lights over each other multiply: the engine's layer has no
MIN / MAX blend (the D3D11 layer could have, the dgVoodoo / DX7 path has none). The glow of the chosen train and of the car
under the cursor (`Object_SetGamma`) passes a lamp by: it would turn the light green and several times stronger. The hook
goes in whenever a mod has a lamp (`car_guns_lamps`, 614), not only with extra guns or held fire as before. A picture
with `nightLight` 1 - a sprite (`SpriteVid_Draw`) or a texture picture (`GroundVid_Draw`, the star 583) - is left out while the
street lamps are out (the scripts' limit, `ChangeFonarState`: the squares of the three halved channels added, 10000; lit or
not, as the game's 157 / 158), and its shadow with it (`shadow_visible`, view_culling.cpp); with 2 it is always drawn. Another
value: `logs\mods.txt` names it, and the type is drawn as without the field. In the drawing alone: the simulation has the
thing by day too.
**A damaged look** (`damagedPicture`; `mod_looks.cpp`). `SpriteVid_Draw` gets the other type's VID while the thing has half its
life or less, the engine's own limit for `WOUND` and the fire (`Object_SetHp` 0x44a840). Drawn alone: size, hits, shadow and
`nvid` stay the thing's own. A picture of another class or frame count is not used. The look is kept only for a number above 0, and the
hook tests it so (619): a number below 0 passed `< VID count` and read the world's count itself (+0x290) as a picture. The
merge refuses a number below 0 or above 2147483647 in every reference cell (`reference_number_ok`, `weaponIndex`,
`linkNvid`, `nextGun`, `damagedPicture`, `sfx`) but `childNvid`, where the game's own animations have numbers below 0 (a
child made at a spread, `Object_SpawnChildren` 0x44a1a0); a negative `weaponIndex` passed the engine's own signed
`< weaponCount` (`ReloadVid` 0x421630) and pointed the type's weapon before the table.
They sit in three draw slots of the engine's tables (the colour box's, the sprite's after mirrored.cpp's, the texture
picture's), taken as the game opens the merged `objects.res` and only when a mod asks. Neither goes into a file for a network match: they change no state. `freeShots` does (`guns.tsv`, column `free`).
In the test rig (2026-12-22), a private mod's train: by night the lamps' glasses and lights show, in the evening and by day
nothing of them; every car and turret takes its damaged picture at half life and burns; the chosen train's light keeps its colour; rifles on a car without a gun fire at
both sides, its store empty. Missions 1 and 8 without a mod: the same as the build before at every tick (4162 and 4124). A map
with the mod played twice: the same at every tick (3908). Not tried: a network match, the frame rate with many lamps in sight.

**When a unit's bars are drawn** (`bars`, 676; `unit_bars.h` `unit_bars_drawn`, `unit_info.cpp`, `mod_looks.cpp`
`mod_look_bars`). Unit_Draw asks `unit_info_drawn` only while the engine would draw the info (the key I, or the unit under
the local player's cursor; armies.md "What a player sees"). The field is a set of `mod_fields.py` (`BARS`: always 1, cursor
2, never 4; the merge takes one of them or 0, `always|never` or 3 leave the mod out). always: drawn, also for a type the
game's rule gives none (the NO_BAR VIDs, class 25, class 20 by the key); cursor: only when it is the object under the
cursor; never: not at all. The hidden rule stays above it (`army_sees_hidden`), so always never shows an enemy's mine.
Without the field `unit_bars_drawn` runs the old tests in the old order and asks the cursor and the side where they asked
them (`tools/test_army_roles.cpp` checks it against a copy of the old function for every class and the game's no-bar
VIDs). The value rides in `ModLook` with the lamps' and the damaged looks' but needs no draw hook: `mod_looks_use` takes
the draw slots only for those two. Nothing of the simulation reads it and no file of `mods\.merged\` holds it, so a
network match neither compares nor needs it, as `nightLight`.

**Damage by target** (`damageVs`, 587; `damage_vs.cpp`, `mods_merge.h` `damage_vs_bytes` / `damage_vs_text`, the same in
`res_tool.py`; `factions.cpp`'s two hooks). An explosion (`Object_Action` 15) gives every object in its reach `ACT_DAMAGE`
85 with the damage of the exploding object's type (its VID's +0x48, the record's `damage`; reduced with the distance
when the type has `P_RadialDamage`): the call at 0x447e9c (with the radius) or 0x447eb0 (whole). Those two calls already
go through `factions.cpp` (`note_hit`, the grudges); after it, `damage_vs_scaled(target, projectile, damage)` gives the
damage to push in its place. So a shell, a rocket, a bomb and a thing whose own explosion hurts take it; ramming
(`crashSpeed`), the script's `ACT_DAMAGE`, lava and water do not (not explosions); a mine not checked. The field is on the exploding type: `damageVs` a list of targets and multipliers - `class:<class>` (a name of
the classes' list or a number), `game:<n>` or a number (a type), a name of the mod or `mod:name` (resolved as any cell
that names an object) - each `x` a number 0 to 100 with three decimals at most (per mille 0 to 100000); 32 targets at
most, none twice. A JSON object (`{"class:B_Unit": 1.5}`) is the same cell. Its bytes (OWN, beside the record) are pairs
of int32: the target (a type's number; a class c as -1000 - c) and the per mille, in the order written; a copy made
from the type keeps them (its target types then by number). Which entry counts for a target: its own type, else the
game's type it counts as (`countsAs`, 578), else its class; with none the damage is as it came. A mod may give it to a
game's type too (`changes: game:307`, or a table row of that number).
The sum is whole numbers only, so a match's two machines count alike: `damage * per mille + left`, the whole
thousands the hit's damage, the rest kept with the target (`g_rest`, by object) for its next hit - 1.5 on a damage
of 1 does 1, 2, 1, 2; 0.25 on 10 does 2, 3, 2, 3. What is kept goes with the object (`script_refs.cpp`
object_destruct) and with the level (`frame_limit.cpp`'s Level_Load), and determinism.cpp's step hash takes it with
the object in the objects' own order (`object_hash`: added only when not 0, so a game without it hashes as before).
`mods\.merged\damage.tsv` (`nvid`, the list as text) is written only when a type has it, so a network match with
different multipliers is refused at the handshake ("mods"), as `bases.tsv`. Without any: no file, the table empty, the
hook gives the damage back as it came - the game as before. A hit made 0 is the engine's hit of 0: `ACT_DAMAGE`
(0x447430) gives `Object_SetHp` the same hit points (nothing for a thing alive) and returns before the hit's animation
(7), the script's event and the sound - no path takes 0 as "no damage given" or as a kill; `note_hit` runs before the
multiplier, so a grudge (an army that answers only whoever attacks it) is taken for such a hit too. v0.2.15-beta.4 leaves the field out with a warning
("no field damageVs in an object type - left out", its tables "no column damageVs") and loads the rest.

**A type's script events** (`events.tsv`, LocoFix only: `mods.cpp`). What the game does when one of its objects is
born, fires, is hit or dies is partly in the scripts: a level binds the functions `F<nvid>_<ANI>` and
`F<nvid>_DESTROY` of its script by the type's number (engine.md "Calls from the engine"), and no script knows a mod's
numbers. A new type can take those of one of the game's types instead:

```
nvid	events
burst	345
```

After a level loaded (`mods_level_loaded`, from frame_limit.cpp's Level_Load wrapper) each type named there gets that
game type's handlers it has none of its own for (`Vid.animScript`, `destroyScript`). The game's handlers are in
`maps\script\ai_default_event.lgc`: VID 345, the nuclear blast, flashes the screen white and shakes the ground when
it ends (`F345_15`), VID 431 only shakes it, the factory and the repair point (102, 104) run their own work - a mod
picks the type whose events it wants, and its own data (a copy of 332, a plain explosion, with no damage) decides
the rest. It is the scripts' events only: what the engine does by the type's class comes from the type's own row.
A type that takes the mine's events (86) is a mine to the editor too
(`editor_edit.cpp` `is_mine`): it snaps onto the track, is placed unarmed, and has the mine's label and CHANCE.
`logs\mods.txt` names each binding, or why a row was left out (a type the mod does not add, a number that is not one
of the game's types). The example `gear-car`'s platform dies throwing `burst`, a copy of the explosion 332 with the
explosions of a building's death (533) in its `BIRTH` and VID 345's events: the gear is lost with a blast, a white
flash and the ground shaking, without the nuclear blast's damage.

**In a factory.** A factory builds what its build list holds (a unit's items in the map), and any type can stand
there: the engine shows it in the factory's panel with its icon and price, and only the game's own 14 units get a
key (F1 ... ], `Player_SetPanel` picks the label by number). The price is the build time in seconds, the weapon's
`buildTime` / 1000 - of the gun on a car when it has one (`Vid_GetBuildTimeSec`), else of the type itself -, and the
factory takes it from the money (`Player_CanAfford`, `Depo_AddToQueue`). The editor's factory panel offers the cars of
the mods in use after the game's units (its two rows widen up to nine icons, so four of them fit), without a key.
The test mod's car costs 40 (its gun's weapon is built in 40 s), the game's mortar car 30.

A type may have a price apart from that time: `price` in `objects.tsv` or its JSON, 0 or more, on the car itself (not
its gun), a mod's or one of the game's. It is kept beside the record like `syncWithParent` (`Object::own`); `mods.cpp`
`mods_price` gives it and `factory_price.cpp` puts it in place of the build time in the nine calls of
`Vid_GetBuildTimeSec` that ask for money - the check and the payment of `Depo_AddToQueue`, both sides of
`Depo_ReplaceInQueue`, the refund of `Depo_RemoveFromQueue`, `Player_CanAfford`, the number under the icon - and
`vid_price` in our own panels, the queue's refund of a destroyed factory and a match's check of a replacement. The calls
that ask for time are the engine's, so how long it builds and the progress bar do not change. A value below 0 is told in
the report and the build time stays the price. In a match both sides must have the same prices: they are written to
`mods\.merged\prices.tsv` (only when a mod gives one), which is compared with the other merged files.

A car without a gun that takes the game's weapon 3 - the platforms' weapon, as the game's plain platform VID 15 does -
has a build time of 0: the game never builds such a car, and the engine, given one, built it at once and for nothing,
and its state bar then divided by the 0 and the game died (BUGS.md F40, fixed in `factory_progress.cpp`). Two things
see to a mod's car. LocoFix gives every car a mod adds (class `ENGINE`, not the link of another of its types) whose
time comes out 0 a default of 30 s, so a price of 30, as the game's cars without a gun (the tank car, the wagonette, the
freight car: weapons 16-18): on a copy of the weapon when it is the game's, on the mod's own weapon otherwise
(`mods.cpp` `default_build_times`, before the icons), and `logs\mods.txt` says so
(`gear-car:platform has no build time of its own - a factory builds it in 30 s, for 30 ...`). A mod sets its own
time in `weapons.tsv`: the example `gear-car` gives its platform a weapon of its own, weapon 3's row with `buildTime`
30000. The icons take a car's link's weapon only when the link has one (`weaponIndex` not 0), as the engine does; they
once took the gear's weapon 0 for the gear platform's gun, gave the gear a copy of it, and the engine then took the
car's time from that copy, 0.

**Icons.** The state bar, a factory's panel, the editor's palette, factory panel and Train arrivals show a unit by a
frame of the game's icon atlas (VID 455, `vid\455icon.vid`: 54 cells of 40 x 40 px; the bigger interface's copies
VIDs 1102 and 1152, 80 and 120 px), the frame its weapon's `iconFrame` names - of the gun on a car when that has a
weapon, else its own. A mod's type gets a frame of its own there, every type the mod adds that has a weapon (its
own or its gun's) and is not itself the gun of another of its types:

- `icons\<name>.png` in the mod's folder, `<name>` the type's name in `objects.tsv` (`icons\car.png`), is its icon
  (optional - without one the icon is made, below):
  any size from 8 to 1024 px, square is best (it is fitted inside the cell's gold frame, centred), transparent
  where the cell's dark ground should show. A PNG with an alpha channel; BMP and JPEG are read too, opaque. Its
  colours stay as they are, but the state bar tints its icons with the armies' colours as it tints the game's, so
  a grey picture like the game's looks most at home.
- Without one, LocoFix makes it from the type's own picture: its standing frame (`STAND`, the first frame of
  its direction) turned as the game's icons show its units - toward the viewer, its front to the lower left -, and
  the type linked on it (a car's gun, at its `linkOffset`) drawn over it, turned the same way (the test mod's
  mortar looks out of the icon at the viewer, the icon the maintainer chose for it); cut to what is drawn, fitted inside the cell, in grey
  stretched from the picture's darkest to its lightest and a little sharpened, on the cell's dark ground with the
  gold frame - as the game's own cells are. A type whose picture is not a sprite this reads (a texture picture,
  compressed frames) keeps the icon of the weapon it took, unless the mod gives one.

**One icon, every place.** A mod's type's icon is made in one place (`mod_icons.h` `icon_of`: the own picture or the
made one, as above) once, when the game opens `objects.res` (after the launcher), and added to every atlas that
shows units, as their next frames (one small texture each, at 16 bits as the atlas's), at that atlas's size:

- the game's icon atlas, VID 455 and its copies 1102 / 1152: the merged `objects.res` names
  `mods\.merged\455icon.vid`, `455iconx2.vid`, `455iconx3.vid`. The type's weapon gets that frame as its
  `iconFrame` - a copy of the weapon, added after the others, when it is one of the game's or another type's (a car
  whose gun is the game's own keeps that gun's icon: give it a gun of its own). Everything in the game that shows
  a unit draws it from there by that frame, as it draws the game's: the state bar, a factory's panel, its build
  list and queue, a train's window. The mouse tip over such an icon (`[MouseTips] MenuVid455Dir<frame>`) is the
  type's name.
- the editor's palette atlas, VID 944 (`vid\944pal.vid`, made by the build: `patch_data.py make_editor_palette`) and
  its copies 1126 / 1176: `mods\.merged\944pal.vid`, `944palx2.vid`, `944palx3.vid`. 455 drawn in the editor comes
  out tinted green, so the editor never draws it; it draws every object's icon from 944. The build puts there, for
  a car of the Vehicles groups, its state bar cell as it is (the game's icons pixel for pixel), and for any other
  object its own first picture in colour on the dark cell; a mod's type gets the same there: a car of the Vehicles
  groups (its `palette.tsv` group `GroupTrain...`) its icon of 455, anything else its own first picture in colour on
  the cell (`palette_cell`, as the build's) - its own PNG, when it has one, in both. What the engine links to such a
  type on the map (`linkNvid` at `linkOffsetX/Y/Z`, and that one's own link, up to four deep: a tree's flowers, a
  building's flag) is drawn over it at its place, each its first picture, the offset seen from the game's camera as
  the made icon places a car's gun (forward across, aside three quarters of it down the screen, up raised), and the
  whole - the type and its links - cut to what is drawn and fitted into the cell, so the offset shrinks with the
  picture and nothing reaches out of the cell (`mod_icons.h` `palette_layers`). A link the engine does not draw
  (flag 0x400) or whose picture is not a sprite this reads is left out. A type with nothing linked on it looks as
  before, pixel for pixel. The game's own objects keep the build's cells (their own picture alone).
- a frame of the palette's atlases alone for every type of a mod the palette offers that has no icon of 455: a type
  linked on another of the mods' types (its state bar icon is that one's, above) that `palette.tsv` does not leave
  out with `-`, or a type past the limit below. Its cell is made the same way (`mods.cpp` `g_palette_extra`, after
  the icons; `logs\mods.txt` "palette icon n: ..."). Before, the palette had no frame for such a type and drew its
  sprite as it is - at full size, its box's middle on the cell's middle, over the cell's frame and the neighbouring
  cells; an attached part, drawn in its box where it sits on its host, showed off to the side, and how far depended on
  its picture and on the interface's size (the picture was not enlarged with the cell). The examples leave all their
  linked types out, so they get no such frame.

In the editor one function finds an object's icon (`editor_panel.cpp` `palette_icon`: the build's frame, else
the mods' frame, `mods_palette_frame`), and every place that shows one goes through it: the palette window, the
Vehicles strip over the bar and its click-and-hold, the factory panel, Train arrivals, the mission panel, the
Delete tool's filter. A mod's type without a frame there (the atlas could not be read, or a picture that is not a
sprite this reads and no PNG) still shows its own first picture as it is, at its own size.
The Shift+B box and the menu's MODS page show names, no icons.

`logs\mods.txt` says which frame each type got and what it was made of. All the atlases are written only when
their bytes change; the game's own files stay as they are. The limit: the state bar turns a frame into a direction
of the atlas's type (frame x 256 / nDir) and back, so the atlas types' `nDir` grows with the frames (50 in the
game, the frames it reaches), and up to 128 frames that comes back as the same frame: 74 icons for all the mods in
use, after which a type keeps its weapon's icon. With mods off, or an atlas that cannot be read, nothing changes.

Only a type the editor's palette offers takes one of the 74 (`g_palette`: not one `palette.tsv` or `"palette": false`
leaves out with `-`, not a part written in place, not one with P_SkipMapEd and no row; the factories' lists are taken
from the palette too, `mods_cars`). A type left out shows the frame of the first type of its own mod, in the mods'
order, that takes one and leads to it by `linkNvid`, `nextGun`, `damagedPicture` or an animation's `childNvid`, at any
depth: its weapon (its link's, when that has one) is set to that frame, a copy of it when the weapon is the game's or
shows another frame - a car's extra gun, its damaged look, its wreck. Places and copies are two things: a copy is the
weapon's bytes with only `iconFrame` changed, so a gun fires the same with or without one; a type with weapon 0 (a
light, a star) gets none. A type nothing offered leads to (`lamp_lit` of the example night-lamps, which only its script
makes) keeps the icon of the weapon it took from its base. `logs\LocoFix.log` says "... shows the icon of ..." for each.
Until 579 every new type with a sprite took a place - each gun, damaged look and wreck of a car as well as the car;
`tools\test_mod_icons.cpp` prints both lists. The damaged look is only a picture
drawn (`mod_looks.cpp`): a damaged car is still its own type. Below half its life, though, the train's panel shows
the icon of the car's own weapon instead of its gun's (seen on a copy of the game's mortar car: the bare platform,
VID 25's weapon 3, frame 13), so a car that shows its gun's icon gets the same frame on its own weapon too (a copy).

The game's own Vehicles all have an icon of the game's atlas (the Bogie, VID 15, its frame 13, the flat
platform). Two share one there, as in the game: the Anti-air Gun (30) shows the icon of 27 (frame 19), and the
Explosive Tank (56) the Passenger Car's (31) - in the palette 56 shows its own picture instead
(`STATE_BAR_ICON_NOT_ITS_OWN`); 99 draws nothing.

The test mod lets the game make both its icons: the mortar's (a unit: grey in the game, its picture in colour in
the editor's All objects) and the mortar car's (the car with the gun on it, in both). An own picture is shown by
the docs, not by the example: a picture made from the made icon would carry the game's platform car.

**The armies' colours.** The game has no army-coloured parts in its pictures: an army's colour is a shift of a
sprite's whole palette (engine.md "Shared pictures and the armies' colours"), which the scripts give each VID by its
number (`setarmygamma.lgc` SetArmyGamma, `armyside.lgc` SetPlayerSide: `SetVid(nvid, VID_GAMMA + army, ...)`), and
VIDs that use one picture file share it. So:

- a mod's type that uses one of the game's pictures (`imageFile` `vid\...` of the game) wears what the game's types
  of that picture wear, in every army - the test mod's car (`vid\015wheel.vid`, the game's carriages' wheels) as
  the game's cars; its standing mortar (`vid\258.vid`) as Charybdis's mortar, which no script colours;
- a type with a picture of its own (`mods\<folder>\...`) is named by no script, so LocoFix colours it: it follows a
  VID of the game - whatever colour any script gives that VID for an army, `army_colours.cpp` gives the follower
  too (`mods_colour_followers`, from `mods.cpp` `plan_colours`), the player's side swap (editor-mission.md "The
  player's side") included; the map's light (night, rain) changes it as any picture. By default it follows the
  locomotive (VID 5: every unit of the scripts' lists wears its colours) when its class is one the game colours
  (UNIT, AVIA, CANNON, ENGINE, BALLOON) or it is linked on a type of such a class (a car's gun - the ones `nextGun` adds too -, class OBJECT as the
  game's gun 26, which the scripts colour with its car), else nothing. Only a sprite with a palette (imageFlags 8, as the example's
  `to_vid.py` writes it) can take a colour; another picture keeps its own, said once in `LocoFix.log`;
- `colours.tsv` chooses per type, by the mod's name of it:

```
nvid	colours
car_gun	army
gear	own
```

  empty or `army` - the default above; a VID number of the game - that VID's colours (only for a picture of its
  own: a game's picture wears its own); `own` - its own colours in every army. A game's picture is then loaded apart
  from the game's types (its name in the merged `objects.res` spelled `vid\.\<file>`: the same file, not shared), so
  no colour a script gives the game's VID reaches it: the golden gear (VID 835's picture) on a car of any army stays
  golden, and keeps the map's light. The car under it still wears the army's colours: the switch is per type, and a
  linked part is a type of its own.

A modder who wants a part of a car to keep its colours therefore makes it a type of its own, linked on the car
(`linkNvid`), with `own` - there is no mask of army-coloured pixels to draw.

The icons follow the game's own: the state bar's and the factory panel's (VID 455, with the mods' icons in it)
are tinted by the scripts per army (the bar's colours), the editor's palette atlas (VID 944) is drawn as it is.

**A type's colour** (`colour`, 591; `mod_fields.py` kind g, `mods_merge.h` `colour_bytes` / `colour_lines`, the same in
`res_tool.py`; `editor_vid_colour.cpp` `kind_colour_mods_apply`). One colour in every army, written as one of the
editor's ready colours (`COLOURS`: dark stone, ash, sand, rust, moss - targets, worked out for each picture from its
mean colour, editor_vid_colour.cpp READY) or as three levels -127..127 (the editor's OWN... rows). Kept beside the
record (OWN), 4 bytes: the three levels as signed bytes, then the ready colour's number from 1 (0: the levels). The
merge keeps it only on a type a mod adds, of a class no army colours (UNIT, AVIA, CANNON, ENGINE, BALLOON, or linked on
one) unless `colours.tsv` says `own`; else the field is erased and a warning says why ("warning: <mod>: <type>: colour
... - left out: ..."). A coloured type's picture is spelled apart in the merged objects.res (`picture_apart`, 640:
eight parts `.` before the file's name, part i ending in `/` when bit i of the copy's number is set, else in `\`; the
engine keeps a picture by its name's bytes - World_LoadVid 0x4219eb, a strcmp, no case or separator folded - so each
is a copy of its own, 16 letters over the plain name; none is colours.tsv's `own`, one `.\`; until 640 `.\` copy + 2
times; `picture_plain` drops every part `.` and undoes both), one spelling for each picture and colour, so the engine
loads a copy that no other type shares and no script's colour reaches. A copy counts its file's size against
`APART_MOST` (32 MB, all mods), by where its file is: every copy of a file of the game's (a game's type shows it or
not), and of a mod's own picture (`State::own_pictures`, its file in the mod's folder, sized by `file_size` without
reading it) every copy after its first (636; until then a mod's own picture, and a game's picture a table wrote with
`/`, counted nothing). One picture takes `COLOURS_MOST` (256, what the eight parts spell) colours, all mods. Until 640
it was 16: each spelling was two letters longer than the last, and past MAX_PATH the engine could not open it - in the
rig (636) the 104th colour of `vid\151.vid` was "Couldn't open" in error.log, that type had no picture and could not
be placed; the game did not end. Past either the colour is left out with a warning and the type keeps the picture's
own colours; `mods.txt` says "coloured pictures: n MB of 32 (...; 256 colours of one picture at most)"
(`mods_limits.h`). A table's cell naming the game's file (not one of the mod's folder) is spelled with `\` as a JSON
file's is (636), so `vid/944palx3.vid` is the game's `vid\944palx3.vid` to the count, to the copies' key
(`apart_copies`), to `picture_plain` (a base copied from it, 621's check) and to the shadows' reader; the engine opens
either. A coloured type of the mod's own picture that `colours.tsv` gives a game VID's number follows that VID's army
colours in play (mods.cpp `plan_colours`): a warning, the colour kept (636). The merged
`mods\.merged\kind_colours.tsv` lists the kept colours (nvid, then the levels or the name); it is written at every
start beside roles.tsv and the others, not by the making the key covers (mods_key.h, 593), and a match's handshake
compares it with the merged files (a side with other levels: "different mods\.merged\kind_colours.tsv"). The picture's
spelling is in objects.res, which the handshake compares too. Applied once a game, by `kind_colour_mods_apply()` in
level_types.cpp `release_level` before it takes the types' picture: the colour becomes the type's own (SetGamma, the
map's light on it as for any VID), a map's KIND'S COLOUR line or its script's VID_GAMMA runs later and wins on that
map, and level_types puts it back after each level. The editor's row offers MOD'S as its first choice for such a type
(no line in the map), and OWN... starts from the mod's levels; `wears_army_colours` does not take the mod's colour for
an army's. A base copied from a coloured type (`"base": "a:statue"`) reads the picture plainly (`picture_plain`) - a
file cell may hold no `.` part (621) - and gets a spelling of its own when it has a colour. The palette's cell (not a
car's, which is its state bar icon) is made in the type's colour (641, `mod_icons.h` `colour_own`): the engine's shift
- the levels as the script's value, Gamma_FromScriptInt, c x (256 - darken) / 256 + brighten - on the first picture's
pixels before the cell is made, each linked part by its own colour; a ready colour by the picture's average of every
(frames / 16)-th frame - all of up to 31, else 16 to 24 (editor_vid_colour.cpp `ready_value`). Integers only, from the
file's bytes (its PAL, not the screen's 16-bit format): the atlases are among the files a match compares
(mp_files.cpp), so every machine makes them alike; the editor averages the loaded picture, so a ready colour's cell
may be a step or two off the play's. The colour is in the key of the made pictures (`made_of_hash`: every own value),
so a changed colour makes the atlases again. A kind a map colours (its KIND'S COLOUR line or script) keeps the
picture's own colours in the palette: the atlas is made once, at the start.

**The cheat keys.** With the launcher's Cheats on, the developers' build mode (Shift+B, then a letter: a vehicle at
the pointer) makes the mods' things of the kinds its list has too. They have a box of their own to the right of the
game's list (which stays as it is), in its style: a line each - its digit, its number, its name - 24 to a page (26
before 576), as many pages as there are things: first the mods' vehicles (the types their palette.tsv puts into a vehicles' group), then
their mines (a type that takes 086 Mine's script events, events.tsv, in whatever group), then the rest of their
GroupUnits (robots, creatures, fliers), each in the order of the mods and of their palette.tsv (`mods_build_things`).
A click on a line (before 576: made that thing where the pointer was when Shift+B was pressed; the digits 1-9 the
page's first nine at the pointer, as the letters do - since 576 both start placing, below); Page Up and Page Down, or a click on the left or right half of the box's
last line (`< PgUp  1/3  PgDn >`, there when there is more than one page), turn the pages. Esc, a letter or a thing
made closes both boxes. Each is made as the game's list makes its kind (`mods_build_kind`, the letters' lines of
dokeys.lgc): a mine the player's, as `t` makes 086 (the script sets army 0; before 574 it took the type's own army,
the enemy's for a copy of 086); a flier (spriteType U_Avia) 140 px up, as `y` makes 040 Zeppelin; a thing of the
ground (U_Terrain) on the ground, as `z` makes 545 Pumpkin; the rest 10 px up at the pointer, as the vehicles and the
robots, in the type's own army. The script asks that as `ModVehicle(-n)` (0, 1 mine, 2 flier, 3 on the ground): every
number a script function could take is in use (`tools\test_script_externs.py`).

**The developer tool (576).** The box grew into the tool the maintainer asked for (22.12, "in the style of those
popups", not the editor's): the same box and font, a **group line** under the title - `< VEHICLES   2/6 >`, a click on
its left half a group back, on its right half on - then the side line, then the group's lines, 24 to a page in every
screen size. The groups: FUNCTIONS; VEHICLES (the editor's GroupTrain...); UNITS AND CREATURES (GroupUnits, the mods'
mines too); FLAGS AND CRATES (GroupFlags); EFFECTS (GroupEffects); WRECKS (GroupWrecks) - in each the game's own kinds
from the game's `editor\palette.tsv` (each type once, the editor's order; not 099, the invisible railway killer, or
the regions 751 / 752, which only the editor's tools use), named as the editor's palette names them (`object_name`:
strings.ini's `[Units]` in the chosen language, else the palette row's key through the language pack - the effects',
the creatures' -, else the palette's English), then the mods' (as above for the first two groups; their palette.tsv's group for the
others), `(MOD)` after a mod's name. The land, city and industry groups stay out (forts, bridges and rails need the
editor's rules). **Placing:** a click on a thing's line, or its digit, closes the boxes and shows a placing box in
their place - `PLACING: <name>`, the side, `CLICK - PLACE, RIGHT OR ESC - END` - and every left click on the map
then makes one at the pointer, in the side chosen, made as above (`BuildMake`: a mine 10 px up and the player's, a
flier 140 px up, a unit 10 px up, the rest - its `VID_SPRITETYPE` neither U_UNIT nor U_AVIA - on the ground); a right
click or Esc ends it, Shift+B ends it and opens the box again. The clicks of placing are the build mode's own as the
boxes' are (`BuildTook`, below): the selected train keeps its selection and is not sent. **FUNCTIONS:** eight lines
that do what a cheat key does, the key shown after each - money (Shift+M), repair the selected (h), an explosion (x),
win the level (Shift+W, a won level as the key's), damage the enemies (Shift+K), the selected to the other side
(Shift+A), the big train (Shift+3, #), the AI debug text (Shift+D); a click or the digit does it and closes the box,
the explosion and the big train at the point Shift+B was pressed at. The keys and the lines call the same script
functions (`Cheat*` in dokeys.lgc) - but the explosion: the key x is the game's own `Explode()` at the pointer, the
line `CheatExplodeAt` at the Shift+B point. The group and page are held with the side for the level (`BuildGroup`,
`BuildModPage`; the first Shift+B opens on VEHICLES). The script asks LocoFix for a group's things through the same
function: `ModVehicle(g*10000+k)` the k-th thing of group g, `ModVehicle(g*10000)` how many, `ModVehicle(-(g*10000+k))`
1 for a mine. The pages are `maps\shiftb_mods<page>s<side>g<group>.txt`, the placing box
`maps\shiftb_place<k>g<group>s<side>.txt`, written by LocoFix as the game opens them (`build_mode_page`,
`build_mode_place`); the texts `build_mode_title`, `build_mode_g_*`, `build_mode_f_*`, `build_mode_placing`,
`build_mode_place_keys`, `build_mode_of_mod` of the six packs. None of it in a network match: `DoKeys` returns under
`PVP`, and each of the tool's entry points (`BuildOpen`, `BuildPick`, `BuildMake`, `BuildFunction`, `BuildModClick`,
`BuildPlacing`) returns at once there too, whoever calls it.

**The side (575).** The mods' box's second line, under its title, is `0 SIDE: AS LISTED`: key `0` or a click on the
line turns it AS LISTED -> OURS -> ENEMY -> NEUTRAL -> PIRATES -> AS LISTED, and whatever the build mode makes after -
a letter of the game's list, a digit or a click in the mods' box - is put in that army (0 the player, 1 the computer's
enemy, 2 the neutrals, 3 the pirates; armies.md) with `act_setarmy`; AS LISTED leaves it as the letter makes it (a
vehicle or a robot the type's own army, `t` the player's mine). `T` (Enemy Mine) stays the enemy's whatever the line
says. The side is the script's variable `BuildSide` (dokeys.lgc): it holds while the level is played, through every
Shift+B, and a new level, a restart or a new start of the game begin at AS LISTED, as the script does. It is passed to
LocoFix in the page's name (`maps\shiftb_mods<page>s<side>.txt`; the side line's words from the language's
`build_mode_side*`), so the box is there with no mods' things too (until 576 its title then said MODS: NONE; since
576 the game's own kinds are in it). A thing put among the pirates on a map where the pirates are the player's friends (the factions,
`FACTIONS_PEACEFUL`) is not shot at, as the map says. In a network match the build mode
is not there at all (`DoKeys` returns under `PVP`).

**The line under the pointer** of the box is drawn lighter, as a menu's item is: its rows and its group, side page lines (`mods.cpp` `mods_build_hover` finds the line from the script's `BuildMode` / `BuildGroup` /
`BuildModPage` and the pointer's place; `zoom_view.cpp` `draw_box_hover` brightens it with the game's
`Graphics_BrightenRect`, also at interface x2). The game's own list beside it is not lit. The pages and placing LocoFix writes in `mods\.merged` (`shiftb_mods*`, `shiftb_place*`) are not among the merged files a compares (`mp_files.cpp` `mp_mods_group`): one player has them only after a single game's Shift+B.

**Its clicks are its own.** A frame runs the level script (`World_CallScript`, where `DoKeys` reads the click and
the key) before the players' input (`Player_HandleInput`, `GameWorld_Run`), and until 574 / 575 the input took the
same click again: a click on a line of the boxes, or on the map while they were up, also selected, deselected or gave
the selected train an order, a right click sent the train (both seen on the laptop, 2026-12-22), and a digit also
chose a bar slot (`Player_HandleHotkey` reads 1-9 so - from the code, not seen).
`dokeys.lgc` sets `BuildTook` in every frame the build mode had when it began or has (the click that closes it too);
LocoFix's wrapper of the Player's `HandleInput` (`mods.cpp` `HandleInput_build`) then clears the left and right click
with the game's own `Mouse_ClearLeftButton` / `Mouse_ClearRightButton` - as `Menu_Update` does after a menu item took
a click - and the frame's key, and sets `BuildTook` back to 0, so a level that stops calling
`DoKeys` leaves no input held. The game selects by `INPUT_FIRST` (`Mouse.buttons` 0x4000), which stays set while the
button is held, so the clearing goes on (the release bits 0x08 / 0x10 too) until neither button is held - else the
click that closes the boxes would select what lies under the box in the frames after it. `BuildTook` is searched for by name once per loaded script (`determinism.cpp` `det_script_int_at`: the symbols' table and count say when to search again), not in every frame; each frame the symbol at the kept index is checked by its type and name, and searched for again when it is another, since a new script's table can come back at the same address with as many symbols (`LocoFix.log`: "script: BuildTook searched ..."); a script without it is passed through untouched. The state bar, the camera and the menu go on as ever; not in a network match. The box's pages are `maps\shiftb_mods<page>s<side>g<group>.txt`,
which LocoFix writes as the game opens them (`mods\.merged\...`; the texts from the chosen language's `build_mode_*`,
in the list font's letters: the names without diacritics, as the game's list has them,
Cyrillic in Russian). The script (`game/maps/script/dokeys.lgc.patch`) asks LocoFix for the vehicles' numbers, as
numbers differ between computers - `ModVehicle(n)` (220) the n-th, `ModVehicles()` (221) how many - and for the
pointer on the screen, `MouseScreenX()` and `MouseScreenY()` (222, 223: the engine's `Mouse` + 0x10 and + 0x14,
floats, in the pixels of the scripts' texts), and finds the line under it: the box's top is the game list's, its
lines 12 px (font 12), the vehicles from its fourth line. The box is as wide as its longest line needs - of all its
pages, so it keeps one width while they turn - but at least 27 letters (the game's list) and at most 48 (288 px,
which still fit right of the middle on an 800 pixels wide screen); a longer name loses its end. The script asks
its width in pixels, `ModBoxWidth()` (227), for the clicks.

**Several mods together.** The mods are applied in the order of their folders' names, each after the mods
its `requires=` names. New objects, weapons and sounds never collide: two mods' new things of the same name are both
in the game, each named by its mod (`a:car`, `b:car`; a mod's own script's `GetModVid("car")` is its own). Only a
map's script's `GetModVid("car")` without the mod's name finds neither (0, below), so the later mod gets a warning
for each earlier one, naming both and the names ("warning: b: car (an object type), boom (a sound) - the mod a has
the same names: both mods' things are in the game, each named by its mod (a:car and b:car); a map's script's
GetModVid("car") without the mod's name finds neither (0) - write GetModVid("a:car") or GetModVid("b:car")"), and the
launcher's Mods line counts them after the mods' names, in its own colour, not in the red note of the mods not
loaded - nothing is wrong or doubled ("pairs of mods with a shared type name: 1", one for each warning; left out
of the line first when the line is short). Changes can: when a mod sets a value
another mod set to something else - a field of one of the game's objects, or of another mod's - and that
mod is not in its `requires=`, that is a conflict: the later mod is left out whole - not half applied -, and
so is every mod that requires it. The same happens to a mod with a mistake in it (a column that does not
exist, a value that is not a number, a name it does not define, a mod it names but does not require).
The rules of one mod building on another, for its objects and its script alike (`mods_merge.h` `read_manifest`,
`mod_entry`, `apply_mods`; `res_tool.py` the same; asked by the maintainer on 2026-12-09: "as in Factorio or
RimWorld"):

- *requires* (`requires=` of mod.ini, `"depends"` of mod.json): needed - applied first, its things may be named and
  changed, its script's names used (`<id>::<name>`, "A mod's script" below); missing or not loaded leaves the mod out
  with a line naming it. `plants >= 1.2` takes that version or a newer one only (version= compared number by number:
  1.10 is newer than 1.9): "not loaded - needs the mod plants 1.2 or newer, and its copy is 1.0"; a version that is
  not numbers with dots is a mistake of the manifest. The other forms Factorio has (`=`, `<`, a range) are not read.
- *optional* (`optional=`, `"optional"`): a mod it can work with. When it is there and loads, it is applied first;
  when it is not, or fails, nothing happens to this one. Two mods that name each other both load: a pass that finds no
  mod ready stops waiting for the optional ones. Its things may not be named in the tables (they would be missing
  without it); its script's names may be used, inside `#ifdef MOD_<id>` - when the mod is absent the names pass to the
  compiler as they would be written and the `#ifdef` skips them; outside one the compile says the name is declared
  nowhere and the script is left out.
- *incompatible* (`incompatible=`, `"incompatible"`): a mod it does not work with. When both would load, the one
  applied later is left out, whichever named the other: "not loaded - it does not work with c, which is loaded (its
  incompatible list)" or "... a, which is loaded, does not work with it (a's incompatible list)".
- *The order*: the folders' names, each mod after what it requires and the optional mods that are there - the same on
  every computer. `logs\mods.txt` ends the mods' lines with "The order they were applied in: ..." (and `res_tool.py
  mods` prints it too).

Not there, against those two games: an order the player sets by hand (RimWorld's list), a mod's settings for the
player (Factorio's settings stage), versions other than "or newer", a mod offering to fetch what it needs.

`logs\mods.txt` says for each mod folder what it did or exactly why not (the file and line), and the number
each new object got, for example:

```
mortar-test: on - 3 new objects, 2 new weapons, 0 new sounds, 358 values
other-mod: not loaded - conflict with mortar-test: objects 258 maxHp
mortar-test:mortar = 1300: Moździerz
```

`logs\mods.txt` is written each time the game starts, and goes into the launcher's problem report.

**The numbers and their limit.** The engine keeps object types in a table of 2048 (`World.vids`,
`Vid*[0x800]` at World+0x294; `Objects_Load` refuses a number over 0x7ff): the game uses 687 numbers of
0-937, OpenLocoland 938-958 and 1100-1205, and every map 1024 for its ground. The mods' objects get numbers
of 1300-2047 - 748 of them -, the lowest free one first. A name keeps its number from one start to the next
(`mods\.merged\numbers.tsv`: `mod:name`, number), even while its mod is off or gone, so a map saved here
always finds its objects; when all 748 are taken, the next new name stops its mod ("no free object number").
Weapons and sounds have no such limit worth the name (the game reads as many as objects.res holds) and get
the next indices at each start, which nothing outside objects.res stores. More than 2048 object types would
mean moving the table out of World: some 190 places in the exe read `World.vids` (`Player_ShowStateBar` 36,
`Objects_Load` 12, `Unit_Draw` 10, the script's calls, the factories' queues ...), each would have to be
patched to the new table, and the 0x7ff checks raised - possible in LocoFix, a larger job of its own.

**The plain numbering** (606; `mods_merge.h` `plain_numbering`, `mods.cpp` `mods_numbering_plain`, `mp_files.h`
`numbering_case`). Since a name keeps its number, two games with the same mods can number them differently: one that
had other mods first, or these mods in another order, or a mod since switched off whose names took the lower numbers.
Their merged `objects.res` then differ and a network match refuses them, though their mods are the same. At every merge
the game checks whether the mods in use carry the numbers a fresh merge of the same mods gives them - each applied
mod in turn, its new names in the order they are met, from 1300 on, the game's own numbers skipped - and LocoFix.log
says "the numbering of the mods in use is the plain one" or "is not the plain one - <the first name off>, fresh
<its number there>". A switched-off mod's old numbers count only where they push a mod in use off its plain number. A
match whose mod lists agree but whose merged files differ then says on the MULTIPLAYER page, on the game whose
numbering is not the plain one: close the game, delete `numbers.tsv` in `mods\.merged`, join again, and that bare
numbers in its maps' scripts then mean other objects (the editor's question of 605 puts them right); on the game whose
numbering is plain, with the other side's merged `objects.res` different: merged differently, and if the other player's
page says to delete `numbers.tsv` that is the cause, beside the earlier what-to-do - a hint, not a promise: an icon
atlas one side could not read (`plan_icons`) changes `objects.res` too, and a difference in the game's own
`objects.res` is said first by its own group's words;
otherwise the words stay "merged their mods differently". Each game decides from its own numbering and the list of
files the other side sends already; nothing new is sent, and a game of another version is refused for that before any
file is compared. A renumbered copy of a map's script that the numbering no longer needs is removed when the script
is opened; since 633 the copies lie in `mods\.merged\.renumbered\`, which no match compares at all. The page's words
name the file as "numbers.tsv in mods\.merged": in a pack's text a backslash and n is a new line.

**The limits all mods share, and where each is said** (change 599; measured in the test rig with generated mods
on 2026-12-22: twelve mods of 25 types each, then a set past each limit). M = `logs\mods.txt`, F = `LocoFix.log`,
L = the launcher's window of the mods, S = on the screen. Modders' version: MODDING.md "Limits all mods share".

| Limit | Value | Shared | When full | Said |
|---|---|---|---|---|
| object numbers | 748 (`mods_merge.h` POOL_FIRST..POOL_LAST) | all mods, and kept for ever (`numbers.tsv` never frees a number) | the mod with a new name is not loaded | M + F "object numbers: n of 748 taken, m of them held by mods not in use" at every start with mods (`mods_limits::numbers_line`); L above the rows past nine tenths (`nearly_full`); the refusal "no free object number for ..." as before |
| icon places | 74 (`mod_icons.h` MOST_FRAMES 128 - the game's 54) | all mods, in the apply order; only the palette's types (579) | the type keeps its weapon's icon (state bar, factories); the palette gives it a cell of its own | M + F "icon places: n of 74 taken - a, b and n more keep their weapon's icon" (`plan_icons`' `over`, 20 named at most); M under each mod "icons: k of its n offered types"; L on the mod's row (warning tone); M "palette icon n: x (no icon place left)" or "(linked on m:y, ...)" |
| guns of one car | 8 (`car_guns.cpp`, `gun_chain`) | per car | the 9th and later get no place | M the car's guns line "; the list ends at eight - x is left out" (`guns_past_eight`, res_tool.py the same) |
| files of one sound | 8 (SOUND_FILES) | per sound | the mod is refused | M + F "Wave has at most 8 files, not 9" |
| ground textures | 64 pictures / 4 M px all mods, 16 / 1 M px one mod, 32 / 4 M px `mods\textures` (`editor_ground.cpp`) | as named | the picture is left out | F + M "left out: ...", S the Paint row's LEFT OUT |
| joined script code | 1,048,576 bytes, the map's script and the mods' together (`script_buffer.cpp`) | the map and all mods | the mod's script that does not fit is left out on that map | M "X's script is left out on this map - with it the map's script does not compile: ... 1048576 bytes of code at most" |
| script work in one step | 1,000,000 jumps back and calls (`mods_scripts_guard.cpp` LIMIT) | all the mods' scripts together per step | the mod running at the passing is stopped on the level | M + F, the line says the count is of all of them together (599) |
| match: scripts compared | 400 a level (`mp_files.cpp` MAX_SCRIPTS) | the level's includes | the rest not compared (unchanged) | F once a map + the MULTIPLAYER page + a system line in the match's chat (`LanScriptsCut`, 599); the mods' joined scripts have their own hash |
| match: files of one mod hashed | 4000 (`mp_files.cpp`) | per mod | past it not hashed for the words (the merged hash still compares) | - |
| zips | 100 MB, 200 MB unpacked, 64 MB a file, 4000 files, depth 8 (`mods_zips.h`) | per zip | the zip waits | M, L Zips |
| editor factory list | 4 mods' cars beside the game's 14 (stage) | all mods | the rest not offered - silent | pages from 582 |
| the game's strip of a train / factory | no cap: wraps and grows up the screen | all mods | - silent | from 582 |
| mission script lists ARMY0/ARMY1/SCORE/DIFF | 95 entries each: room for 79/76/63/67 new types | all mods | the type is in no list: an enemy holding only such types counts as beaten | from 578: M "N new type(s) left out of the game's list of ...", the script log "NO ROOM in:" |
| weapons, sounds, objects on a map | no cap found in the merge; the engine's own table sizes not determined | - | - | - |

**Maps with mods' objects.** A map stores its objects' numbers (SPR: id, nvid, place ... 28 bytes each; a
unit's build list in SPRD: shorts). So every map the game saves gets `<map>.mods` beside it - the editor's
Save, Run the level's copy; the export and Rename take every file of the map's name along - with the numbers
of mods' objects it holds and whose they are (`1301<tab>mortar-test:car`). When the game opens a map that has
one and a number there now stands for something else - the map came from another computer, or its mod is
not in use -, it opens a copy in `mods\.merged\maps\` with the numbers put right; an object of a mod not in
use gets -1, which the game's loader skips ("this vid not exist") instead of making another object of it, and
`LocoFix.log` and `logs\mods.txt` name the mod and its objects.

**A mod's type in a map's script.** The editor writes a mod's type into the script's blocks - an order's train,
a target, an arrival's or a plan's cars, an unlock, a limit, a price, the car to bring - as its number with the
mod's name of it in a comment right after: `1300/*gear-car:platform*/` (`vid_ref`, `editor_mission.cpp`; it reads
such a number back by the name, `to_int`). When the game opens a script (any `.lgc`: the map's and what it
includes - the same file hook), every number followed by such a comment is put right (`script_copy`, `mods.cpp`):
the number that name has now, `-1` when its mod is not in use (the car to bring then rests: `DELIVERY_NVID>0`). A
script that changes so opens as a copy, `mods\.merged\.renumbered\<its path>` (633: before, `mods\.merged\scripts\`,
the joined scripts' folder a match compares whole, so a copy of any map once opened refused later matches; a start
removes such leftovers there but `level.lgc`, `check.lgc` and the mods' folders); `logs\mods.txt` says how many numbers
it named and which it put right ("maps\x\x.lgc: 1 mods' numbers by name, put right: gear-car:platform 1300 ->
1304"). An author's own code may write a mod's type the same way. Still not put right: a plain number of a map
saved before the names were written (when the map opens renumbered and its editor blocks hold one of the old
numbers without a name, `logs\mods.txt` says so - "its script names the old numbers ... - they are not
renumbered": the author opens the map in the editor and saves it once, which writes the names), a region's VID and
the commands' arguments a map stores with its objects.

A map's script can also ask for the number by the name, with nothing written in: `GetModVid("mod:name")` (LocoFix's
extern 228, `mods.cpp` `mods_extern`; declared in `export.lgc`, so every map's script has it - engine.md "LocoFix's own
script functions") gives the number the type has in this game now, and 0 when no mod in use has it - its mod
switched off, gone, or not loaded - which no type of the game has, so a script tests it before it makes anything
(`if(v) CreateSprite(v, ...)`). A name without its mod (`GetModVid("platform")`) is taken when exactly one mod in use
has a type of that name, else 0. Each name a script asks for is in `LocoFix.log` once, with its answer ("mods: a
script's GetModVid("gear-car:platform") is 1300"). A `GetModVid("mod:name")` with the name written as a text there
makes the mod one the map uses, as the comment does ("The mods a map uses" below); a name put together while the script
runs is not seen. Asked by a modder on Discord (2026-12-05: his lights made by the map's script with their numbers
written in).

**A plain mod's number in a map's script** (`mods_merge.h` `plain_type_numbers`, `mods.cpp` `plain_numbers_lines`;
`tools/test_mods.py` "plain-numbers"). A map's own code that writes a mod's type as a plain number - `int tile_vid =
1306;`, `ChangeZUnit(1306, h)` - works only in the game it was written in, and nothing said so: a map maker's ocean,
made by its script with the numbers of the game it was made in, became in another game a grid of a light that had
1306 there, and 1332-1335 did not exist ("Invalid nvid" in `error.log` only). The objects placed on the map are put right by the map's `.mods`;
numbers in the code cannot be, a number does not say what it is (the same script divides by 1333, the old number of
one of its types). So when the game opens a map's own script (a `.lgc` beside a `.map` of its name - also Run the
level's copy and a held map in the editor), `logs\mods.txt` and `LocoFix.log` get a line for each number of the pool
(1300-2047) that stands, plain, where a type's number goes: the whole value of a type's argument of the engine's
functions (the first of `CreateSprite`, `ChangeZUnit`, `GetVidData`, `SetVidData`, `Genocide`, `AskPlace`, `MenuFind`,
`MenuAction`, `MenuCreate`, both of `ReplaceUnit`), the value after `ACT_CHANGE_VID`, or the whole value given to a name
with "vid" in it (an assignment, an initializer, a `#define`) - comments, texts, the editor's blocks and the named form
`1306/*mod:name*/` left out. The line names the script's line, the number, whose it was when the map was saved (the
`.mods`) and its number in this game - or, for a number the `.mods` does not name (a type only the script makes),
whose it is in this game or that none has it - and the two ways to write it ("maps\SeaShoreTest\SeaShoreTest.lgc line
2304: 1306 is a plain number where a type's number goes (int tile_vid = 1306;) - the map's .mods:
test-plants:sea_water when it was saved; in this game 1314; ... write it by name, GetModVid("test-plants:sea_water") or
1306/*test-plants:sea_water*/"); in the author's own game too, where the numbers still agree. At most 20 lines a script,
said again only when they change. Run the level's copy (`maps\_run`) gets one line when its numbers are the held map's
("maps\_run\_run.lgc: the same 7 plain numbers of mods' types as maps\SeaShoreTest\SeaShoreTest.lgc (above)"): its
`.mods` is written with this game's numbers, so the map's own lines are the ones that know whose each number was - and
once the editor has saved such a map in another game, its `.mods` has this game's numbers too and the lines can only
say whose a number is here. Only said: the script runs as written. Measured on 1234 scripts at hand (the
game's missions and their includes, OpenLocoland's and players' maps): only the two maps of that author have such a
number - 11 lines, every one a type; in other places of the same scripts the pool's numbers are coordinates (`SetPushLine(1966,
1476, ...)`, `#define ATA_STAND0_X 1882`) and are not taken. A comparison `GetUnitVid(u) == 1307` is not taken either
(the same reason: an `==` against a coordinate looks alike).

**A plain number written by name** (605; `mods_merge.h` `name_plain_numbers`, `mods.cpp` `mods_name_plain`, `editor.cpp`
`ask_plain_names` / `plain_open_line`; `tools/test_mods.py` "name-plain"). The editor's save asks, before it writes
anything, when the map open has a `.mods` and its script has a plain number (as above) that the `.mods` names: "The
map's script writes N mods' types as plain numbers (line L: X meant mod:name) ... Write them by name in the script now,
so that every game finds them?", with the count of the plain numbers the `.mods` does not name, which stay. The `.mods`
is read before the save rewrites it, so the names are the ones the numbers had when the map was last saved - also when
it is opened renumbered. A map opened renumbered keeps, for the session (and over Save under a new name), the `.mods`
it was opened with: its first save rewrites the `.mods` with this game's numbers, and a plain number that save left (one
the old `.mods` did not name, typed in the old game) would then read as another type of this game - a second Ctrl+S
offered 1605 as `zz-f:car6`, a type of this game the number never meant, in the test rig before this was so. The table
is kept for the session only and never written: the map opened again in the same session (its `.mods` now this game's,
so it does not open renumbered) is still asked about by the old table - meant, the numbers left plain were written in
the old game; a number typed in after that in this game is then read by the old table, and the lines shown are there to
catch it. The known limit: after the editor starts again the old table is gone, and a number left plain is asked
about again by the map's new list - the guess above, one session later (the box then reads "line 2799: 1605 meant
zz-f:car6", as in the rig's second save before the table was kept). Check the line before saying Yes; No keeps it. Run the
level's copy of such a map (`maps\_run`, its `.mods` written with this game's numbers) has its plain numbers read by
that `.mods` too (`mods_map_reads_by`): `logs\mods.txt` said "1605 ... the map's .mods: zz-f:car6 when it was saved"
before. Yes: after the save has written the script (`mission_save`), each such number becomes
`<its name's number here>/*mod:name*/` (a mod not in use: the number stays, the name after it), in the map's own
`.lgc` only - never a file it includes; the editor's blocks, comments, texts, numbers outside a type's place and numbers
already named are left alone. The status line and the SAVED box get "script: N mods' numbers written by name[, M left
as they were]". No: nothing changes, and the map is not asked about again in that session. Nothing is guessed: a
number the `.mods` does not name stays plain. The change is not a step of the editor's history - Ctrl+Z after such a
save takes back the map's last change as before and the script stays written by name (the next save reads the script
from the disk). A map with no such number saves as before: nothing asked, nothing written. In test mode the question is
asked only with `LOCOFIX_TEST_ASK=1` (else the numbers stay, said in `LocoFix.log`). When a map opens renumbered (a
number of its `.mods` stands for another name here), the status line says once "the map's script writes N mods' types as
plain numbers that are other types here (line L: X meant mod:name) - saving offers to write them by name", and
`LocoFix.log` a line each; a map opened as numbered when saved gets no such line. `logs\mods.txt` then no longer offers
a number the `.mods` does not name as this game's type: it says whose it is here and that this may not be the type
meant.

**A mod's script** (`mod_scripts.h` the reading and the renaming, `res_tool.py` `prepare_mod_scripts` the same rule;
`mods_scripts.cpp` the checks and the level's file, `mods_scripts_guard.cpp` the guard; the design:
`notes\plany\plan-mod-scripts.md` and its decisions of 2026-12-09; asked by a modder on Discord, "Custom mod scripts",
2026-12-04: his plants' lights were driven by his map's script, so the plants could not go onto another map). A mod may
carry `scripts\*.lgc`: ordinary script text with two optional entry functions of no parameters, `MapInit()` and
`MapLoop()`. MODDING.md "Your mod's own script" is the modders' page; here is the rule.

- *The files.* The `.lgc` files of `scripts\` (not its subfolders), by name (ASCII, small letters first, then as
  written - `lgc_names`, as `json_names`), or in the order of `mod.json`'s `"scripts"` (a listed file that is not there
  leaves the script out; a file not listed is said and not joined). A file `#include`s its own files by name
  (`#include "helpers.lgc"`, or `scripts\helpers.lgc`): each is joined once, an included one before the file including
  it, a circle is a mistake. The `#include` line stays in the text as a comment, so the lines do not move. A UTF-8 mark
  at a file's start becomes spaces. Nothing depends on the listing, the locale or the time.
- *The names.* The engine compiles a level's script and everything it includes as one text with one flat list of names
  (engine.md "Values and variables"): a name declared twice ends the compile, and a local may not have the name of any
  global declared before it. So every name a mod's files declare - functions, their parameters, globals (`int`,
  `string`, arrays, `int *p`, `static`), locals, labels, `#define` names - is written `mod_<id>__<name>` (the id's `-` as
  `_`: `night-lamps` -> `mod_night_lamps__MapLoop`) everywhere in its text outside strings, characters and comments,
  `#ifdef` names included; a name it does not declare is the game's (`export.lgc`, `basefunctions.lgc`, `daynight.lgc`
  ... - every common file `header.lgc` includes before `gametact.lgc`) or OpenLocoland's (`GetModVid`) and stays. The
  scanner (`lex`, `scan`) follows the compiler's lexer: `//` and `/* */`, `"..."` and `'c'` with backslash escapes,
  names of letters, digits and `_`, numbers with `0x`. Only the names change, so every line stays where it was:
  the compiler's error names the mod's file and line. `GetModVid("name")` of one of the mod's own types is written
  `GetModVid("<id>:name")`, so another mod's type of the same name is never taken. A number written `1301/*mod:name*/`
  is put right as the game opens the file (`script_copy`, below).
- *Building on another mod.* A mod may use the top-level names - functions, globals, `#define`s - of a mod of its
  `depends` (`requires=`) or of its optional mods, written `<id>::<name>` (`glow_lib::LightOn(x)`), the id with its
  `-` written `_`: a `-` in a script is the minus, and the compiler's single `:` is a label, so the two colons cannot
  be mistaken for code. Everything a mod declares at the top level is visible so - the simplest rule, the one that does
  not trap a library mod's users -, a name declared inside a function is not. A name of a mod that is not in its
  depends, a name that mod does not declare at the top level, a mod with no script, or one whose script is left out,
  each leave the script out with a line naming both mods. Another mod's prefixed name written by hand (`mod_x__y`) is
  refused: the two-colon form is the only way in.
- *Refused*, each leaving the mod's script out with a line naming the file and the line: `#include` of anything but
  its own files; `extern` (the game's functions and ours are there already; a wrong parameter count is the
  interpreter's one fatal error, and the numbers are not a mod's to take); a name declared that begins with `mod_` or
  `MOD_`; `MapInit` or `MapLoop` with parameters; a call that reads what differs between players' computers or reaches
  outside the level (`REFUSED`): the keys, the mouse and the menus under it (`GetKey`, `GetInputX/Y`, `GetInputState`,
  `GetScreenInputX/Y`, `MouseScreenX/Y`, `MenuNVidUnderCursor`, `MenuNDirUnderCursor`, `MenuLClick`, `MenuRClick`,
  `SetMouseClick`), the screen and the view (`ScreenX/Y`, `ToScreenX/Y`, `GetScrollType`), music and films
  (`IsPlayMusic`, `IsPlayMovie`), real time (`GetEffectState`), the language (`GetString`), the registry (`GetReg`,
  `SetReg`, `DelReg`, `GetDefaultRegPath`), files (`FOpen`, `FCreate`, `FRead`, `FWrite`, `FEof`, `FClose`, `Load`,
  `MenuLoad`, `Save`, `SaveDemo`), `Exec`, `Exit`, the network functions and the mods list (`ModCount`, `ModName`,
  `ModState`). The game's own helpers that read the registry (`GetDifficulty()` of `basefunctions.lgc`) are not
  refused: the level's difficulty is part of the level, as for the map's own script. A function named like an engine
  event (`main`, `UnitCreated`, `F1305_0` ...) is said in a note: renamed like any, the engine never calls it.
- *Two mods, one prefix.* Ids that differ only by `-` and `_` or by capitals (`gear-car`, `gear_car`) would give one
  prefix: the later mod's script is left out.
- *The level's file.* The game's `gametact.lgc` includes `maps\script\mods.lgc` (shipped as a comment) and its
  `GameTact()` calls `ModsTact()` only `#ifdef MODS_TACT` (engine.md "Common files a level may be given"). For a level
  that joins mods' scripts, the game's open of `maps\script\mods.lgc` gets `mods\.merged\scripts\level.lgc` instead
  (`options.cpp`'s `CreateFileA`, as for the wholes): `#define MODS_TACT 1`, `#define MOD_<id> 1` for each mod in use
  on that level (`#ifdef MOD_glow_lib` in a script), an `#include` of each mod's renamed file
  (`mods\.merged\scripts\<id>\<file>.lgc`), `extern ModScriptsStarted() 229;` and
  `ModsTact() { iff(1) mod_a__MapInit(); ... iff(1) ModScriptsStarted(); mod_a__MapLoop(); ... }` - each `MapInit` a
  statement of its own, in the mods' order (a mod after those it depends on: `apply_mods`' order).
- *Which levels.* A level joins the scripts of the mods its map uses (`map_mods`: its objects in `<map>.mods`, the mods
  its script names, what those require), each in use, and of what those depend on, may work with (optional) or build
  on (`<id>::`), closed over - a library mod with scripts and no objects comes with the mod that needs it. A mod the map
  uses that is not in use (switched off, gone, not loaded) and has a `scripts` folder gets a line ("uses x, which is
  not in use - its script does not run"). An original mission uses no mod (no `.mods`, no tags in its scripts), so
  nothing is joined and its bytecode is what it was. A mod in use with `"everyMap": true` (changes.md 554) joins
  every level of play as if its map used it - the custom maps, the game's 20 missions and the campaigns, the editor's
  Run the level, a network match - with what it depends on; not the intro and the main menu (`scene`), and a level the
  editor holds runs no script as before (`mod_scripts.h` `level_mods`' `play`; `res_tool.py` `level_mods`). Its script
  goes through the same check 2 with each map's script, so one that does not compile there is left out of that level
  only. `mods.txt` says it: "mods' scripts: lights (on every map: lights)"; the launcher's and the MODS page's details
  say "It runs on every map" (`modlist_scripts_every`). A game without such a mod joins exactly what it did - an
  original mission's bytecode is what it was -, and a mission with one in use compiles with its script, as a custom
  map does. A network match compares the joined scripts as before (the Hello's `mods_scripts`, the tree of
  `mods\.merged\scripts\`, since 228): two games whose levels join different scripts do not start, and the files that
  differ are listed by mod. There are no saved games of play: a level is always loaded from its `.map`, its script and
  the mods' with it started anew (`MapInit` at its first step).
- *Read again when changed* (`mods_scripts.cpp` `read_again`, `scripts_now`). At every level load each mod's scripts
  as they are on the disk now - its manifest's `"scripts"` list and every `scripts\*.lgc`, name and bytes - are compared
  with what was read; when any differ, every mod's scripts are read, renamed and checked again (check 1 below) and
  `mods.txt` says "the scripts of x changed since they were read - read and checked again". Before 2026-12-17 they were
  read once a run, at its first level load (the intro or the main menu, as the game starts): a script written or changed while the game ran was not
  seen before the next start, in silence (a modder on Discord, 2026-12-17: "I tested script with `Log` and there is
  nothing in the output", later "it probably just didn't load first time"). Only the contents count, never a time, so
  the same files read the same on every computer. Not in a network match (`mp_on()`): both games run what they compared.
  The mods in use, their objects, `requires=` and `optional` stay those of the start (objects.res is read once).
- *Checks: no compile error of a mod reaches a level.* At the first level load of a run (and after a change, above),
  each mod's script is compiled with the map template's script (`maps\template\template.lgc`, a whole mission) and the scripts it builds
  on, with the engine's compiler on a thread of its own (`script_check.cpp`); a mod whose script fails is left out
  alone - its objects stay, maps hold them -, and so is every mod that builds on it. Before every level that joins
  scripts, the map's own script is compiled with the level's file; when that fails, the map's script is compiled
  without them (a failure there is the map's own, said as always, and nothing is joined), then the mods are added one
  at a time in their order and those that break it are left out for that map, each with the compiler's line. The
  compiler's lines are given in the mod's words: `<id>'s scripts\<file>` for the renamed copy, `<id>::<name>` for a
  renamed name. The code size of each check is read before the check's machine is released (`ScriptCheck.code_size`):
  `mods.txt` says the bytes of code of each mod.
- *What `logs\mods.txt` says* (after the merge's lines, as levels load):

  ```
  night-lamps: scripts\lamps.lgc - MapInit, MapLoop; compiles (344 bytes of code)
  bad-compile: its script is left out - LOGIC 'bad-compile's scripts\b.lgc' line 4: 0 Undeclared identifier 'undeclared_thing' (the rest of the mod loads)
  maps\mslamps1\mslamps1.map: mods' scripts: night-lamps
  maps\mslamps1\mslamps1.map: mods' scripts started (0.0 s of play) - their Log() lines are in logs\error2026-12-17 01h05m33.log (logs\error.log once the game is closed)
  maps\mslamps1\mslamps1.map uses night-lamps, which is not in use - its script does not run
  maps\l01\l01.map: the scripts of night-lamps do not run here - the map uses none of their objects (an object of the mod placed on it and the map saved, or named in its script, makes the mod one it uses)
  maps\old\old.map: it holds objects of night-lamps but has no old.mods (saved by a version before 0.2.14, or copied without it), so it is not known to use them - their scripts do not run here; open the map in the editor and save it once
  maps\mslamps1\mslamps1.map: the mods' scripts (night-lamps) did not start - the level ended before its first step of play
  ```

  Every way a mod's script is left out has a line (2026-12-17; before, the three below were silent): a mod in use with a
  ready script that the map does not use (said once a run for each map, not for `logo.map` and `menu.map`); among
  those, a mod whose objects the map file holds by this game's numbers while it has no `<map>.mods`
  (`mods.cpp` `mods_of_map_without_table`: the numbers only choose the words - which mods a level joins comes from the
  table and the scripts alone, so nothing of it depends on the computer); a level that joined scripts and was left
  before `ModScriptsStarted()` came (not for a level the editor held). The "started" line names the error log of this
  run (`g_log`'s path, `Log.path` +0x0c), where the scripts' `Log()` writes, each line flushed (`Log_Write` calls
  `fflush`): the game renames it to `logs\error.log` only as it ends, so while it runs `logs\error.log` is the run
  before's - the likeliest reason for "nothing in the output". The "mods' scripts:" line of a level loaded to be held
  in the editor adds "(the level is held in the editor, where they do not run ...)".

  A map whose script does not include `maps\script\header.lgc` (an author's own) has no `GameTact()`: "its script does
  not include maps\script\header.lgc - the mods' scripts do not run". The editor's SAVED box and status line add
  "(its script)" or "(its script left out - logs\mods.txt)" after each mod of "uses mods" (`ModScriptRuns`,
  `ModScriptLeftOut` of `[Editor]`, every pack); the held level compiles the level's file and runs none of it. The
  status line also says, as a map is opened (`editor.cpp` `say_mod_scripts`, before the messages that matter more): the
  mods whose scripts it joins and that they run when the level runs (`MsgModScriptsHeld`), or the mods whose objects it
  holds without its `.mods` (`MsgModScriptsNoTable`); back from the quick test, whether the run's mods' scripts started
  (`MsgModScriptsRan`, naming the newest error log, `MsgModScriptsNotRun`) or that it ran none because the map uses none
  of their objects (`MsgModScriptsUnused`), every pack.
- *The tick and lockstep.* `MapLoop` runs once in each call of `main()` that reaches `GameTact()`: one step of the
  game's world, after the day and night and the weather (`EnvironmentTact`) and the wholes of the same step, before the
  map's `TrainsTact()`, never while the briefing, the Esc menu or the end screen is up. Its length is the game's step,
  not a fixed time (engine.md "Loading"): a mod times itself by the game's clock (`GetTime()`, `OneTimeInSecond()`),
  and when the simulation's step becomes fixed (`notes\plany\plan-multicore.md`) the tick is fixed with it. The calls
  stand in a fixed order and nothing a mod may call reads the machine, so a mod's script is as deterministic as the
  mission's own.
- *A script that runs away* (`mods_scripts_guard.cpp`). The interpreter's switch takes the opcodes 0x18 (a jump back of
  do-while), 0x1c (the jump back of while, for, goto) and 0x1e (a call) from a jump table; three stubs of ours count,
  for the World's script machine only, each jump back and each call made by code between the mods' first function and
  `ModsTact()` - the mods' code, never the map's. The count starts again at each call of `ModsTact()`. Past 1000000 in
  one step the step's script ends there (the interpreter's position set to the end of the code: its loop stops and
  puts the value stack back where it was before `main()`), the call in `ModsTact()` that was running becomes a
  `push 0` of the same size (so that mod's `MapLoop()` - and, for a `MapInit()` that ran away, its `MapLoop()` too -
  never runs again on this level), and `mods.txt` names the mod and the function. A count, not a time: the same on
  every computer.

**Mods a map brings along.** A map's folder may hold the mods it needs: `maps\<map>\mods\<id>\`, each laid out
exactly as a mod of `mods\` (mod.ini, the tables, `lang\`, its own pictures and sounds), for a map that should
be whole wherever it goes - a mission with a car of its own, say. Nothing to install: as LocoFix starts it
looks into every map folder that holds `<map>.map` and applies the mods there with those of `mods\`
(`mods_merge::mod_sources`, `res_tool.py mod_sources`, the same rules). There is one copy of each id: when the
same mod is in `mods\` and with a map, or with two maps, the newest `version=` of mod.ini is used (compared
number by number: 1.10 is newer than 1.9), the one of `mods\` when they are as new, else the first map's by
name; `logs\mods.txt` names each copy left and why ("gear-car: its copy with the map gearcar is not used - the
one of mods\ is (the same version 1.0)"), and the report's line of a map's copy ends "- with the map
gearcar". Two different mods are two mods, whoever brought them: a value both change is a conflict as
always. The cost is in the 748 numbers: a map's mod takes its numbers as the game starts, whether its map is
played or not, as a mod of `mods\` does; the same mod in two places takes them once. Collecting them at the
start is the simple way and the correct one: the game reads objects.res once, before any map, so a mod
cannot come in later with its map (merging when a map opens would mean reading every type again in a
running game). The launcher's box **Mods** unticked keeps a map's mods: as the game opens objects.res
it merges again with only the maps' copies (numbered as before), and the mods of `mods\` are listed as off;
a map needs its mods to be whole. The MODS page lists a map's mod as "Gear platform (with the map gearcar)"
(`ModWithMap` of `[Editor]`, every pack). Its script finds its types by their names, as above, so the map's
numbers and its script are put right on another computer too. The editor's export packs the mods the map uses
(below), from `maps\<map>\mods\` or from elsewhere, as `<map>/mods/<id>/...`, only the kinds of file the game reads
from a mod - the list of "Mods as zips" (`mods_zips::mod_file`: `.ini .tsv .json .txt .lgc .vid .png .bmp .jpg .jpeg
.wav`), so a map's package and a mod's zip carry the same; up to 2026-12-10 the exchange had a list of its own without
`.lgc`, and a mod's `scripts\` were lost on the way. A package of an older version has no scripts and imports as before;
a package with scripts imported by such a version leaves them out (its LocoFix.log: "N files of its mods left out") and
takes the rest - the mod then runs without its script there (v0.2.14 also leaves out `.json`, so a mod of `mod.json`
alone is no mod in it). The import takes only such files, at most 5 folders below the mod's (as the export packs and a
zip takes), every part of their paths a plain name (no `..`, no drive, no device name, no link followed), into `maps\<new>\mods\`, and
on Overwrite only the old map's files and its `mods\` folder go (`editor_exchange.cpp`). A map imported with
mods this run has not merged is opened only after a new start (the editor asks and starts the game again on
it; the main menu's IMPORT MAP asks too and starts it again at the main menu): opened at once, its objects of those
mods would be left out - and lost at its next save. Until that start the custom maps page does not open it, to play
or to edit (`CustomMapProblem`: "This map brings mods that the game takes in at its next start", with the offer of a new
start; `mods.cpp` `mods_map_waits` - a mod of `maps\<map>\mods\` that the next start would take and this one did not), and
HOST GAME does not offer it. The question comes once a click: the briefing's start asks `CustomMapProblem` twice in a
row, so the same map is not asked again within 500 ms of the question's answer (`editor.cpp` `menu_map_waits`; it was
3 s, and a second click soon after NO only showed the line under the list); a map without mods, or one whose copy of a mod is left for another (`mods\`'s, as new or
newer), opens as before. Rename and copy
of a map take its `mods\` folder along.

**The mods a map uses** (`mods_merge.h` `map_mods`, the same rule in `res_tool.py` `map_mods`; the editor's
`mods.cpp` `mods_map_use`; the maintainer's request of 2026-12-03: the pack of mods really used on a map, not the
leftovers of mods somebody tried and threw out). Worked out from the saved map's files, after every save and at the
export:

- the mods of its objects: `<map>.mods`, the table every save writes - every mod's object in SPR and in a unit's build
  list. A linked part (a car's gun), a shell or a weapon a mod's type names is that mod's own or one of a mod its
  `requires=` names (the merge refuses anything else, "Names, not numbers"), so it comes with the closure below;
- the mods its scripts name: every `.lgc` of the map's folder, each number followed by `/*mod:name*/` (`script_tags`,
  the form `renumber_script` puts right) - what Mission settings writes there (build lists, plans, arrivals, unlocks,
  limits, prices, the orders' trains and targets, the car to bring) and an author's own code written the same way -,
  and each `GetModVid("mod:name")` with its name written as a text;
- what those need: `requires=` of their mod.ini, closed over.

Each is taken from the copy the game takes (`mod_sources` as the files are now: the highest `version=`, `mods\` on a
tie), so a mod copied in after the start counts. A mod used but found nowhere as files is named all the same.

A mod's ground textures do not make it used: what the Paint tool paints is pixels in the map's own picture, and no
file of the map names the texture ("A mod's ground textures" below), so the map needs the mod no more once it is
painted.

A mod that only changes values - no object type of its own (`adds_objects`: no name in its objects.tsv's key column, nor as an `NVid` of its `OBJ.ini`)
- leaves nothing on a map to show it used, and its changes would reach every map of whoever imports this one (a map's
mods apply to the whole game). The rule: it is never packed by itself (a used mod's `requires=` still brings it);
put into the map's own `mods\` folder by the author, it is kept, with what it requires. A mod of that folder that adds
object types and that nothing uses is left out of the package - not deleted from the folder.

At a save (`editor.cpp` `save_map`) the status line ends "- uses mods: Gear platform, Charybdis Mortar Star", the SAVED box
has the same line under the file, and one more when a used mod is found nowhere ("not found as files anywhere:
gone-mod"; the box then stays 4 s); `LocoFix.log` has each mod's reason and copy ("editor: maps\x\x.map - mods:
gear-car (its script: platform, mods\gear-car); ... spare (in its folder, not used)"). Nothing is asked or refused.
The export packs exactly the used mods, each once, and its message adds the mods packed, those of the map's folder
left out, and those found nowhere (`ExportModsPacked`, `ExportModsLeft`, `ExportModsNoFiles`; `LocoFix.log`
"exchange: the message adds: ..."). A mod's name is mod.ini's `name=`, with the folder's id after it when another
mod has the same name.

Which mod an object comes from, in the editor (`mods_title_of`): its panel's first row MOD: (`CtxMod`), the hint
under the cursor while the Place tool holds a mod's type or the selection holds one ("from the mod Charybdis Mortar Star",
`HintFromMod`, a line under the tool's keys), and the palette window's line under the icons ("mod: Charybdis Mortar Star",
`PaletteFromMod`, after the name and the VID).

**Mods as zips** (`mods_zips.h`, `mods.cpp` `install_mods`, `editor_exchange.cpp` `exchange_take_map`; `tools\mods_zips.py`
is the same rule, compared with it by `test_mods.py`; asked by the maintainer on 2026-12-10, his `mods\` holding the
zips beside the folders unpacked from them, and two maps' zips put there by mistake). Players get mods and maps from
the project's Discord as zips and drop them where they think they belong; nobody has to unpack anything. As LocoFix
starts, before the mods are merged, every `*.zip` lying in `mods\` or in `maps\` (not in their subfolders) is looked at:

- **What is taken.** A mod: a `mod.ini` or `mod.json` at the zip's root - the folder is then the zip's name
  (`My Lamps.zip` -> `mods\My Lamps\`) - or in a folder, whose name is the mod's id. A custom map: a `.map` at the root or
  in a folder, with what the editor's export packs beside it (its `mods\<id>\` too), put into `maps\<name>\` by the map
  import's own code - the name the import would give it (`exchange_import_name`), and a folder of the game's or one that
  is not a custom map is never written (`<name>_2` ...). A zip may hold several of them, also inside one wrapping
  folder (a mod or map at most two folders deep); each is taken by itself. A zip with none is left where it is, with
  one line in the log.
- **Unpacked once.** A mod goes into `mods\<id>\`, where everything else reads it as any mod's folder; it is in use in
  the same start, and a map is on the custom maps page. A zip whose every mod and map was taken in, or was there
  already, is moved to `.zips\` beside where it lay (`mods\.zips\gear-car.zip`, `maps\.zips\...`; `gear-car (2).zip`
  when the name is taken): it is not looked at again, does not lie beside its folder, and the player still has it. A
  folder whose name starts with a dot is no mod and no map, so nothing in `.zips\` is used. Nothing of the player's is
  ever deleted.
- **A mod that is there already** (by its id, the folder's name). The same files - every file the zip would give is in
  the folder with the same bytes; files the player added do not count -: only the zip is put away. Other files and a
  newer version (`version=` of mod.ini, `"version"` of mod.json, compared as `mod_sources` compares a map's copy):
  the old folder is moved to `mods\.zips\<id> <its version>\` (`<id> old` with none) and the zip's mod takes its place.
  Other files and not a newer version: the folder stays and the zip stays where it lies, looked at again at every
  start, until the player removes or renames the folder. A folder of that name that is not a mod (`mods\textures\`)
  is never touched. Two zips of one mod: the newest version counts and an older zip is put away; the same version and
  the same files, the first by name is taken; the same version with other files, neither is taken.
- **A map that is there already.** The same files (as the import would write them, or as the zip holds them - a folder
  unpacked by hand): the zip is put away. Other files: the map stays and the zip waits (a map has no version, and the
  player may have edited it in the editor).
- **Only what the game reads, nothing that runs.** A zip is another player's data. Only the kinds of file the game
  reads from a mod are unpacked (`.ini .tsv .json .txt .lgc .vid .png .bmp .jpg .jpeg .wav`, for a map also `.map .mods
  .lst .lakes`); the rest (a `.bat`, an `.exe`, a mod's sources such as `model\*.blend` or `*.py`) stays in the zip and the log
  names it. A folder in a file's name is written with `/` (the zip format's) or with `\` (Windows PowerShell 5.1's
  `Compress-Archive` writes its zips so), both alike (`mods_zips::slashed`; before 557 a map or mod in a folder
  written with `\` was not found: "there is no .map in it"). A file's name with a part that is empty (an absolute
  path), only dots (`..`), holds a `:` (a drive) or names a device of Windows (`con`, `nul`, `com1` ...) makes the whole zip refused - no honest zip has one; a name
  Windows would change or cannot hold, or one not in ASCII, leaves that file in the zip. Not taken at all: a zip over
  100 MB, of more than 4000 files, unpacking to more than 200 MB, or with a file over 64 MB (a map's own ground is
  12 MB). A mod is written into `mods\.zips\.unpacking\` first and moved into `mods\` whole, so a write that fails
  leaves no half mod (that folder is LocoFix's own and is cleared each time); a map the same way in
  `maps\.zips\.unpacking\`.
- **What the player sees.** Nothing in the way when all is well: the mod's name in the launcher's Mods line and on the
  MODS page, the map on its page. A zip of a mod or map not taken in (it waits, or is damaged or refused) adds a note
  in bold red to the line ("zips not taken: 1 - see logs\mods.txt", `mods_zips` in the language packs, after the
  note of the mods not loaded; shorter when the line is full, and alone, without "4 in use", when not even the short one
  fits beside it - only both notes together in a long language, Polish or Russian, are still cut with three dots); a
  zip of neither adds none. `logs\mods.txt` has a part "Zips in mods\ and maps\" with
  a line for each zip - what each mod or map in it became and why, the files left in it, and where the zip is now
  ("mods\gear-car.zip: the mod gear-car not taken: mods\gear-car has other files and is not older (1.0, the zip's
  1.0) - rename or remove that folder, and the game takes the zip in at its next start"); `LocoFix.log` the same
  lines as "mods: zip ...".

The host test (`test_mods.py`, 19 cases `zip-*`) runs the C++ and the Python side on the same folders twice - the
second start must change nothing - and compares their lines and the folders after; a map there is copied plainly (the
game's import is tried in the test rig).

**Switching mods off.** The launcher's row under Cheat keys and All missions: the box **Mods** (ticked by
default) and beside it the names of the mods in use - as many as the line holds, then "and N more", or "N in
use" when not even one fits (`status_text`; every name of fifty mods ran past the line's end; checked in the rig on
2026-12-03 with 2, 12 and 50 mods, two of them not loaded, in English, Polish, Russian and German). The note of the
mods not loaded ("1 not loaded - see logs\mods.txt") ends the line in bold red since 2026-12-10, the names before it as
before (the line is drawn by `draw_status`, SS_OWNERDRAW; paulevs's suggestion on the project's Discord: in the same
black text a mod left out was easy to miss); nothing changes while every mod loads. The whole list
is on the menu's MODS page and in `logs\mods.txt`. Unticked, the game starts as if there were no mods in
`mods\` - the game's own objects.res, the names and the palette as they were, and a map's mods' objects left
out as above, and no mod's ground textures in the editor - but the mods the maps bring along stay in use (above), their
textures too. Deleting a mod's folder does the same for that one mod. The main menu's MODS page (the cog in
OpenLocoland's column) lists the mods found, each in use, off or not loaded, through LocoFix's script
functions `ModCount()`, `ModName(n)` and `ModState(n)` (externs 224-226, `mods.cpp`; formats.md "The
OPENLOCOLAND page"); it only shows them. A mod switched off by `enabled=0` in its own mod.ini is listed as not
loaded (`logs\mods.txt`: "off (enabled=0 in its mod.ini)").

**The launcher's window of the mods** (`mods_window.cpp`, filled by `mods.cpp` `window_content`; the maintainer's
wish of 2026-12-10: the line shows "Gear platform and 2 more", and the whole list, the custom maps alike, should open
from the launcher too). A small "..." at the Mods line's end (12 x 10 dialog units; the line is 13 narrower for it, the
launcher keeps its size and nothing else moves - `launcher_layout.cpp` puts both and has the line measured again at
its width), or a click on the line itself (SS_NOTIFY, the hand cursor), opens a modal window "Mods and custom maps"
with a tab for each page, a list (comctl32's list view, loaded as `update_check.cpp`'s hints load it) and under it a
box with the picked row in full:
- **Mods**: every mod found, in the order of `logs\mods.txt` - name, version and author (mod.ini / mod.json), the
  state (in use; in use with N warnings, dark yellow - the report's "warning: " lines; off, grey; not loaded, red)
  and where from (the mods folder; "from gear-car.zip, at this start" when `mods_zips.h` took it in at this start;
  "came with the map X" for a mod a map brings along). The box: the report's line first (the reason a mod was not
  loaded) and its warnings, then, for a mod in use with `scripts\*.lgc`, a line naming them with when they are read and
  that they run only on the maps that use the mod (`modlist_scripts`: the launcher comes before any level, so no map's
  line can be there yet; 2026-12-17), then its folder, its description last.
- **Custom maps**: the maps the page lists, in its order (`custom_maps_found`, which only looks - a folder whose
  files carry another name is renamed by the page, not here), with the mods each one needs (its `<map>.mods` table,
  "The mods a map uses") and its state: ready, "missing: ghost-car" (a needed mod not in use, red) or "cannot be
  opened" (`custom_map_problem`).
- **Zips**, when the game looked at any as it started: each zip's fate (taken in, waits, not taken, neither a mod
  nor a map) and its lines of `logs\mods.txt` in the box.

The rows are drawn in MS Sans Serif's TrueType form, as the Graphics list (Russian came out as bars in the bitmap
font). The buttons open the mods folder, the maps folder and `logs\mods.txt` - written again first, as things stand
(the game writes it as it opens objects.res, after the launcher: before, the file is the last start's). The window
only shows and opens: nothing is switched, moved or deleted there. It shows the state the game started with: a box
Mods unticked in this launcher takes effect after OK, as before. Checked in the test rig on 2026-12-10 (English,
Polish, Russian; a mod in use, one not loaded, one with a warning, a map whose mod is missing, five zips).

**Checking a mod without the game.** `res_tool.py mods` applies a mods folder exactly as the game does and
prints the same report with the numbers (the merged file is for a look with `unpack`; the game makes its
own); with a fourth argument it reads and writes a number table as the game does, and with `--maps` it takes
the mods the maps bring along too (and says which copies it left):

```
python tools\res_tool.py mods <game>\objects.res <game>\mods merged.res [numbers.tsv] [--maps <game>\maps]
python tools\res_tool.py unpack merged.res merged
```

**Links the report checks** (`mods_merge.h` `apply_mod` and `side_file_warnings`, the same in `res_tool.py`; the plan
of 2026-12-09, `notes\plany\plan-mod-formats.md` stage 0). Some things the merge takes in silence, because they are no
mistake to the engine, but they do nothing. `logs\mods.txt` says each in a line after the mod's own (and its sizes'),
`<mod>:<name>: <file>:<row>: ...`, without leaving the mod out:

- a number the game does not have in a cell that points at something (a number is taken as it is): `linkNvid` or
  `childNvid` naming no object of the game ("nothing is linked", "nothing is thrown" - a mod's type there is named, its
  number differs between computers), `weaponIndex` past the game's weapons, `sfx` past its sounds;
- a weapon or a sound the mod names that no row of the mod uses: a type takes a weapon by its `weaponIndex` (its
  `lifeTime` too), an animation a sound by its `sfx`. The mod's types named most like it (the longest same start, at
  least three letters and half the longer name) are listed with the weapon each takes, as the likely one meant. A
  modder's plants (2026-12-06) had their light's life time in a weapon named after the picture
  (`glowing_flowers_light_begin`), while the type `glowing_flowers_light_start` named weapon 0:
  `test-plants:glowing_flowers_light_begin: weapons.tsv:2: no type of this mod takes this weapon (a type takes a weapon by its weaponIndex) - its values do nothing; named like it: glowing_flowers_light_start (weaponIndex 0), glowing_flowers_light_loop (weaponIndex 0), glowing_flowers_light_end (weaponIndex 0)`;
- a name in `palette.tsv`, `colours.tsv` or `events.tsv`, a `[Units]` key of a `lang\<code>\strings.ini` or an
  `icons\<name>.png` that is none of the types the mod adds (`mods.cpp` reads them for those only), with the types named
  like it.

A weapon another mod uses (one that requires this one) is still listed: the line says "no type of this mod". Not
checked: whether an animation row does anything for its type (an animation the type's class never plays).

**One thing in one view.** `res_tool.py show <mod folder> <name>` prints what a mod says about one of its things: an
object type's values, its animations, its weapon, the things linked on it or thrown by it (each after it), its
palette row, colours, events, names, icon and its price in a factory - every value with the file and the row it comes
from, gathered from all the mod's files (tables, RESTool's files, JSON files). Given a weapon or a sound, it lists the rows
that use it ("used by nothing" for a dead one). It reads only the mod: the game's things are their numbers.

```
python tools\res_tool.py show examples\mods\mortar-test car
mortar-test:car - an object type of this mod
  ...
  linkNvid       car_gun (below)                      objects.tsv:7
  animation DEATH       frames 0, sfx 20 (the game's), ..., childNvid 332 (the game's), childCount 1   animations.tsv:29
  palette        GroupTrainCombat 0                   palette.tsv:3
  name en        Charybdis mortar car                 lang\en\strings.ini:3
  price          40 in a factory - buildTime 40000 of the weapon car_gun (weapons.tsv:8)
mortar-test:car_gun - an object type of this mod
  ...
```

The icons the game would make, without it: `tools\test_mod_icons.cpp` (built with `cl /EHsc /std:c++17`, as
`test_mods.py` builds its program) applies `<game>\mods`, plans the icons as LocoFix does and writes each icon at
40, 80 and 120 px as a BMP and the three merged atlases into a folder, after checking that an atlas written back
with nothing added is its own bytes: `test_mod_icons.exe <game> <folder>`.

**The test mod: a mortar of its own** (`examples/mods/mortar-test`, copied into `<game>\mods\` to try it).
A request on the project's Discord was a mod with a mortar firing Charybdis's shells. Charybdis (VID 254,
l06) is a whole of the editor (editor-ground.md "Wholes, fly nests and mines"): a body with roots, teeth,
an eye, four mortars and two cannons. Its mortar is VID 258: a `UNIT` with one direction (`nDir` 1, a
`rotateTime` of 999999 - it does not turn; it needs not to, its shells fly anywhere), 40 hit points, size
10 x 10 x 20, its picture `vid\258.vid` (8 frames: standing and its 7-step `FIGHT`, no directions), weapon 26
(seen at 1300 px, fired at 1200, a shot every 15 s, `behave` 1: it fires by itself, never runs out). Its
`FIGHT` throws VID 342, the shell, 25 px up; its `DEATH` leaves VID 259, the dead mortar, which throws three
bits of debris (325). The shell (342) is a `CANNON` flying at 200 px/s and hitting for 25 in a radius of 5.
Its arc is the engine's (`Vid_GetVerticalSpeed` 0x44e6b0, `Cannon_Move` 0x4024d0): a shell type with flag 2
rises with the speed `dz * v / d + d * g / (2 v)` (1.1 times that) and falls by `g` = constant 2 of
objects.res (174, per ms squared x 1e-6) - slow and far makes a high arc -, and steers after its target while
it is more than 100 px away, so it follows a moving train. It hurts what is near where it bursts (`Object`
action 0xf: the shell's half size plus its `damageRadius`, plus the other object's half size - for 342 and a
mortar about 18 px across, 16 down). It lands within a few dozen pixels of its aim: two of these mortars
450 px apart hit each other once in about 50 shots; trains, bigger, are hit more often. A gun's weapon `kind`
4 picks only units and train cars as targets, never a building (formats.md, WEAP). Charybdis's script
(`CharybdisTact`, l06 and the editor's runner) only clears bit 1 of `behave` on the mortars and cannons within
90 px of a Charybdis until it wakes; a mortar of another type standing elsewhere is not touched, so nothing of
Charybdis is needed for it to fight.

The mod has three object types and two weapons:

- `mortar`: that mortar standing by itself, with a weapon of its own (`mortar`: weapon 26 seen at 700 px,
  fired at 600, every 6 s), the same picture, shell and death; in MODS, placed as the enemy's with AS IN THE
  MISSIONS, named Mortar / Moździerz / Mörser / Moždíř / Mozsár / Мортира.
- `car`: a mortar car, built as the game's armed cars are - the platform of the game's mortar car (VID 25,
  an `ENGINE`, its length, mass and power the car's weapon 3) with its gun linked on it (`linkNvid`
  `car_gun`, 11 px up) -, in the Vehicles' combat cars.
- `car_gun`: the gun, turning toward its target as the game's car guns do (VID 26's data: 32 directions),
  throwing Charybdis's shell, with a weapon of its own (`car_gun`: VID 26's weapon 5 - 20 shells, refilled
  by the ammo car - seen at 700 px, fired at 600, every 6 s) and a picture of its own: `vid\mortar_gun.vid`.
  It fires with Charybdis's mortar's shot, as the standing mortar does (the maintainer's choice): sound 52,
  `wav\big_mortar.wav`, the game's own, named by its number in the gun's `FIGHT` row instead of the game's
  mortar car's shot (9, `shot2.wav`). The shell is Charybdis's (342), so its flight and its burst (342's
  `DEATH`: sound 11) are Charybdis's too.

**The second example: the gear platform** (`examples/mods/gear-car`; the idea from a test map of paulevs's, where a
script carried the gear on a platform car frame by frame). Nothing drawn anew - every picture is the game's own:

- `platform`: the game's platform car (VID 15, "Bogie": its picture, size, 50 hit points and weapon 3, the car's
  length, mass and power) with `gear` linked on it 14 px up, in the Vehicles' Supply group; named Gear platform /
  Platforma z zębatką / Zahnradplattform / Plošina s ozubeným kolem / Fogaskerekes platform / Платформа с шестерёнкой.
  Its icon is made (the car with the gear on it). Its `DEATH` throws `burst` instead of the plain explosion.
- `gear`: the campaign's golden gear (VID 835: its picture, 32 frames of turning) as a thing riding on the car
  ("A thing riding on a car"), carrying `halo`.
- `halo`: the gear's shine (VID 558), with the big chimney's patch of light (VID 555) linked under it, on the ground.
- `burst`: the gear lost - the explosion 332's picture and debris, the explosions of a building's death (533) when it
  is born, and VID 345's script events (`events.tsv`): a white flash and the ground shaking.
- `colours.tsv` keeps the gear and its halo golden in every army (`own`; the armies' colours rule of the mods).

The platform VID 15 itself stays as it is; the campaign never places it (none of the 20 maps, factory lists or
scripts has it), and the golden gear stands only in mission 20. Checked in the rig (2026-12-02, sandbox, 1920 x
1080): two gear platforms coupled behind a locomotive in the editor, each with its turning gear, its shine and the
light under it; run, driven into the enemy's train and shot at, the gear riding with each car; a car destroyed - a
blast, the explosions, the white flash over the screen and the ground's sound - and its gear gone with it; the
made icon on the state bar among the train's cars; `logs\mods.txt`: 4 types, "icon 54: gear-car:platform, made
from its picture and its link's", "gear-car:burst takes the script events of VID 345".

**How often a car's gun fires** (587 step 2; `fire_lines` in mods_merge.h and res_tool.py; from Steam.exe). After a
shot `Object_UpdateAttack` (0x44b4f0) sets the gun's counter (object +0x50) to `reloadTime` + 5000 and fires again only
when it is 5000 or less and the gun's `FIGHT` has played out (busy while the animation is FIGHT and its frame not past
the last). The counter goes down only in `Object_Update` (0x446700), on the steps of the gun's own picture (each time
the game's time passes a multiple of its VID's `frameSpeed`), by the time since the last. And the gun is asked only on
its car's steps: `Engine_UpdateAttack` (0x408040) calls `Object_UpdateAttack` on the car, which goes on to the linked
gun. So a shot comes every `max(reloadTime` rounded up to the gun's step`, FIGHT frames x the gun's step)`, rounded up
to the car's step - the gatling-car example: `max(100 -> 120, 4 x 30)` = 120, so 142 ms on the game's wheels' 71 ms
(its author measured about 150 ms in the game: the game's own steps of 16 ms come on top). `logs\mods.txt` says it for
a mod's new car whose gun (linked, nextGun's, or the car's own weapon when nothing linked has one) comes out more than a
tenth slower than its `reloadTime`: "gatling-car:gatling_car: its gun gatling_gun fires about every 142 ms - ready
after 120 ms (reloadTime 100, FIGHT 4 frames, its picture's step 30 ms), then on the car's next picture step (every
71 ms)". A picture that cannot be read (a gun of a required mod's own picture) gives no line. A tower or a unit (no
car) is not said. Measured in the rig (2026-12-23, a stand-in mod: four cars of the game's 20 with a gun of 21, FIGHT 4
frames, the pictures 021.vid and 015wheel.vid with only their frameSpeed changed; each against a target that never
fires back, the shots counted from the recorder's ammunition every second over 48 s):

| gun's step | car's step | reloadTime | the line | measured |
| --- | --- | --- | --- | --- |
| 30 ms | 71 ms | 100 | 142 ms | 145 ms a shot |
| 71 ms | 71 ms | 100 | 284 ms | 285 ms |
| 30 ms | 40 ms | 100 | 120 ms | 124 ms |
| 30 ms | 71 ms | 2000 | no line | 2008 ms |

The few ms more are the game's own steps of about 16 ms (a shot waits for the first one past the car's step).

**A mod's gun car in a fight** (2026-12-03; the maintainer: "the modded gun does not go on shelling when it is
given an order by hand"). What a car and its gun do in a fight is the engine's, by the types' data alone: the order
of the player's mouse (`Player_HandleMouse` 0x4313c0: ACT_ATTACK on a unit, ACT_COOR_ATTACK on a point) becomes the
train's COM_ENGINE_ATTACK / ONEATTACK (`Engine_SetTrainCommand` 0x4078f0), the train drives to its guns' shortest
`battleRange` (`Train_GetAttackRange` 0x4086e0), each car keeps its gun's command in line with it and fires
(`Engine_UpdateAttack` 0x408040, `Object_UpdateAttack` 0x44b4f0: turned to the goal, `reloadTime` + 5000 ms between
shots, one of the weapon's `ammo` a shot), and with nothing ordered the gun picks targets by itself while its car's
behave has bit 0 (`beh_aggressive`, from the gun's weapon as the car is made, `Unit_Construct` 0x44c0a0). The only
type numbers this code asks for are 35 (the airship cart), 45 (the arsenal), 82, 85, 97, 104 and 351 - no gun car or
gun; the scripts have no events of 25 or 26 (`F25_...`, `F26_...`). The refills too go by the data: the arsenal car
(`Engine_UpdateArsenal` 0x407e00) and the repair point (ACT_REPAIR: the gun's weapon's `ammo`) fill whichever car
misses the most. Measured in the rig (a build of 2026-12-06, the sandbox's terrain and rails, 1920 x 1080; a
target of a test mod that never fires back, 30000 hit points, army 1; the shots counted by the sound log,
`LOCOFIX_SOUND_LOG`: VID 26 plays 9 at a shot, the example's gun 52), a train of an engine and the game's mortar car
(VID 25) beside one of an engine and the example's mortar car, each against its own target:

| case | the game's car (reload 5 s) | the example's car (reload 6 s) |
| --- | --- | --- |
| no order, the target 350 px away | 20 shots, one every 5-6 s, then out of shells | 20, one every 6 s, then out of shells |
| ordered by hand (the engine selected), the target 350 px away | 20, the same | not measured (the test's click missed this train) |
| ordered by hand, the target about 1000 px away: the train drives up, stops, fires | 20 from 79 s on | 19 in the 125 s after its order, firing when the run ended |
| ordered by hand with the gun car selected instead of the engine, the target about 1000 px away | 20 | 18 when the run ended, still firing |
| ordered by hand on an enemy train (an engine and a gun car) 750 px away | 19 shots until both cars were destroyed | 14 until both were destroyed (25 a hit, the game's shell 10) |
| no order, an arsenal car (VID 45) behind the mortar car | 46 in 240 s, never out of shells | 39 in 240 s, never out of shells |

So the example's gun goes on shelling after an order as the game's does, and both stop when their 20 shells are spent
until the arsenal car or the repair point fills them. What the maintainer saw was not reproduced; his logs of
2026-12-02/03 hold no session of a mortar car of the mod in a fight. Not tried: an order on a moving train, several
of the mod's cars in one train, SHEN-KA-DOO's script.

What does go by number, in the scripts (`maps\script\`), and leaves a mod's types out: `NoArmyUnits` (basefunctions.lgc)
counts a side's units by `ARMY0_NVID_ARRAY` / `ARMY1_NVID_ARRAY` of constants.lgc for a won or lost level (a train of
the mod's cars counts by its engine; the example's standing mortar alone is no unit there); InitDefault gives the
types of `DIFF_NVID_ARRAY` their hit points by the difficulty (`SetHpCoeff`), so a mod's car keeps its own at every
difficulty; `SCORE_NVID_ARRAY` gives the points of a kill; ai_events.lgc weighs the AI's guns by `GetVid(20, 25, 30,
35, 80, VID_COUNT0)`; the armies' colours of setarmygamma.lgc and armyside.lgc are LocoFix's to give ("The armies'
colours" above). None of them is about firing. A mod's type counts as the game's type it is built on in these lists
since 578 ("What a new type counts as": `countsAs`, `ModLists`); the gun weights of ai_events.lgc are commented out.
Except the difficulty's list for a type of too many hit points (608): `Vid_SetHpCoeff` (0x44e4c0) sets maxHpArmy =
maxHp * percent / 100 and rescales the hit points of the objects already there (the map's) as hp * maxHpArmy (new) *
16 / maxHpArmy (old) in one signed 32-bit number (imul, shl 4, idiv). A match rescales twice (InitDefault's
difficulty, then PvpInit's hard). ModLists leaves a type out of `DIFF_NVID_ARRAY` when either rescale would pass 2^31
with constants.lgc's largest percents (`ModHpRescaleFits`; mod_lists.h `hp_fits` the same, its `hp_last` 8191 with
the game's 200 / 150 / 100): it keeps its own hit points; `logs\mods.txt` names it, error.log's `MODS:` line too.

**A mod's own sound** is a WAV in the mod's `wav\` folder (22050 Hz, 16 bit, mono, as the game's), a row of
`sounds.tsv` with a name (`gun_shot	50	wav\my_shot.wav`; the second column is the game's unidentified byte, 50 as
its gun shots), and that name in an animation's `sfx` cell. The game opens it from the mod's folder when it
starts - with the file taken away, `logs\error.log` says `Couldn't open 'wav\my_shot.wav'` (tried in the rig with
a test shot of the mod's own, 2026-12-02).

**Which sound an object plays**, for a test: with the environment variable `LOCOFIX_SOUND_LOG=1`, LocoFix
hooks `Object_PlaySfx` (0x44a7e0: an animation's sound, a shot, a burst, and the engine's own) and logs each
one - `sound: VID 1302 plays 52 wav\big_mortar.wav` - once a second at most for the same type and sound. Off,
nothing is hooked.

Charybdis's mortar cannot be that gun's picture: it has one direction. The gun's picture was made in Blender
for the mod, a mix of the two the maintainer chose: the game's car mortar's riveted olive armour - a tall drum,
a round armoured pot with a hatch's dome and side boxes - holding a living barrel like Charybdis's mortar - a
mottled ochre bulb, a short neck and a flared lip, hollow, tilted 55 degrees - as big as the game's car guns
(about 37 x 42 px) and its shell thrown from the barrel's mouth (`FIGHT`: 17 px forward, 0 aside, 29 up). Its
frames are those of VID 26's
row: `STAND` in 32 directions, then `FIGHT`, 6 steps a direction, as the game's car guns fire - the barrel
jerks back and returns, a flash lights the whole gun (strongest in the second and third steps), and the
living barrel squeezes the shell out, its lip opening, then swells back and settles. `model\` holds how it was
made, for a modder to see and change: `render_mortar_gun.py` (the Blender script: the model, its materials
with the game's worn look, the camera and light, the frames), `mortar_gun.blend` (the scene it builds) and
`to_vid.py` (the renders into a sprite folder for `map_tool.py pack`):

```
blender -b --factory-startup -P examples\mods\mortar-test\model\render_mortar_gun.py -- <folder> 100
python examples\mods\mortar-test\model\to_vid.py <folder> <sprite folder> 224
python tools\map_tool.py pack <sprite folder> examples\mods\mortar-test\vid\mortar_gun.vid
```

(`to_vid.py` needs numpy and Pillow; Blender 5.2 made it.)

**A picture of one's own.** A new type needs a sprite `.vid` ([formats.md](formats.md) "objects.res": the
`HEAD`, the frames, the shadow points). What the game's sprites are, measured on them: renders of 3D models in
an orthographic camera pitched 45 degrees above the ground, looking north (in Blender: Rotation X 45, the
camera's location with y = -z, as `render_mortar_gun.py` sets it). How the 45 is known, for anyone to check: a
diagonal step of the game's rails, as far east as north on the ground, is 71 px across and 50 px down the screen,
and 50 / 71 = sin 44.8 degrees; and the middle of a turning sprite's upper part, put down to the ground (its screen
y plus its height), goes through the 32 directions round an ellipse whose height over its width is the sine of
the pitch - 45.8 degrees, the median of the 15 of the game's 32-direction sprites with a clean track (they scatter
from 39 to 49, and the measure reads about 2 degrees low on pictures of a known camera, so it says "about 45",
the rails more closely). The example's first pictures used 40.5 degrees, a figure written without its method.
1 px of height on the screen is 1 unit of height, and the depth picture holds `1024 + 8 x height` for every drawn
pixel; a shadow point is an outline pixel stored as (x, y + z, z) with z = depth / 8 - 128, about every third
pixel of the outline (the second value the ground under the point, shared by a vertical edge's points; the game draws a volume from the outline
they make, so a tall object's go round it in order - up the left side, over the back half of the top, down the
right side, round the front half of the foot - about 20-25 for a mast; points on every outline pixel or rings at a
few heights cast a thin line or floating blobs: proven in the game on two generated masts, 24 and 22 points); the light from
the left, the viewer's side and above; direction 0 is north and the next ones turn clockwise seen from above;
the object's place is the middle of the frame. A type's row says what frames it needs: `nDir` directions, and
per direction the frames of each animation it names - in the file ordered by animation, then direction,
then step (a `STAND` 1 and `FIGHT` 6 gun in 32 directions: 32 + 32 x 6 = 224 frames). `sizeX/Y/Z` are the box
the game hits and picks (left out, they are measured from the picture: "Sizes from the picture" below). A dead form is a type of its own with its own picture. Whatever tool draws it, the
mod needs a `.vid` of that layout - a sprite with its frames in that order, the height of each pixel
(imageFlags 4) and the shadow points - for the game to draw, cover and shade it as its own (points missing from a
picture with heights LocoFix makes, below).

**Turning, shadow and where the object stands** (a modder's tree made with an outside Blender exporter, Discord
2026-12-03: its row `spriteType 2, OBJECT, flags 1, sizes 384, nDir 5`, no animation rows; changes.md 137; MODDING.md
step 4 has the same for modders). What the engine does, from the decompiled code:

- *The look of a direction.* `Object_SetDirection` (0x448660) and `Object_SetAnimation` (0x4488c0) set an object's
  frames to `animFirstFrame[ani] + ((direction + dirHalfStep) & 255) * nDir >> 8) * animFrameCount[ani]`; both arrays
  are made by `Vid_Read` (0x44dd80) from the row's 17 `frames` (`animFrames`): an animation with frames starts after
  the ones before it, one without borrows the count of the first animation that has some (`animFirstFrame` 0), and a
  type with no frames at all has 0 everywhere - every direction is frame 0. `Object_Construct` (0x4457e0) starts it in
  `STAND` (`DEATH` when `STAND` has none and `DEATH` has some). `nDir` may be any count from 1 (`dirHalfStep` = 128 / nDir;
  below 1 see "The tables";
  `Vid_Read` lowers it to the picture's frames when there are fewer, "noCadr < noDir"): 5 is as good as the game's 4, 6, 8
  and 16 of its trees and bushes, and R / E step through any count (`turn_step`, GitHub issue #20). A mod's new type
  starts with every value 0, so one made only in `objects.tsv` had no frames and stood in frame 0 whatever its turn.
  **The merge now gives a new type whose 17 animations have no frames `STAND 1`** (`mods_merge.h` `apply_mod`, the same in
  `res_tool.py`; not an owner's value, so a mod that requires it may still give it animations), and the mod's line in
  `logs\mods.txt` ends "- no animation rows, so STAND 1 (a frame a direction): tree, ...". Of `nDir` 1 that is the frame
  0 it showed anyway. The game's own types all have their rows (VID 530, the one without any, has `nDir` 1).
- *The editor's preview* (`editor_edit.cpp` `frame_for`) took the row's `STAND` frames (at least 1) instead of the
  engine's arrays, so it turned such a type through its looks while the placed object showed frame 0. It now takes
  `animFirstFrame[0] + index * animFrameCount[0]` as the engine does, and R / E count the looks as the engine shows them
  (`looks_of`: 1 when `animFrameCount[0]` is 0 - "VID n has one direction only", as for `nDir` 1). Of the game's 760
  types with a picture, the old and the new frame differ only for 14 of sprite type `U_Cannon` with no `STAND` frames
  (shells and debris: 272, 301, 304, 312, 325, 375-377, 382, 394, 395, 403, 587, 596), which the editor never offers;
  the looks of everything it places are as before (a script simulating `Vid_Read` over `objects.res` and the pictures'
  frame counts).
- *The shadow* is drawn from the frame's own points (`SpriteVid_DrawShadow`, 0x451df0; engine.md "Shadows"): short n,
  then n x (x, y, z), x and y counted from the top-left of the picture's box (its HEAD width and height, centred on the
  object), drawn at (x, y - z) and stretched to the ground at x + 0.35 z, y - 0.7 z, as a strip of 2n + 2 vertices in a
  buffer on the stack (0x3000 bytes: 255 points at most). n = 0 draws nothing; so does a single point (a strip of one
  point and its own copy), the way to have a picture with heights cast none. The VID flag 0x400 hides the object (the
  scripts' `VID_HIDE`), its shadow with it. 288 of the game's 596 pictures have points; 63 have heights and none (the
  rails 600-611, the mine 86, the lantern plant 216, the golem 409 ...), 88 neither, and 307cann has points of height 0
  without heights. Nothing in `objects.res` says anything of a shadow.
- *Points made for a mod's picture* (`vid_shadow.h`, `mods.cpp` `make_shadows`): a picture of a mod's own folder (or a
  map's mod's) with no points in any frame and the pixels' heights (imageFlags 1 | 4 | 8, `0xd`, as the game's own and
  `to_vid.py`'s) gets points by the game's rule - the outline of each frame's largest 8-connected piece, traced clockwise
  from its top-left pixel, every third pixel, (x, y + z, z) with z = height / 8 - 128 (0 at least), halved while over
  255. Measured on the game: with their own points taken away, the made ones lie within 6 px of 90 % or more of the
  game's points in 284 of the 288 pictures that have them (`tools\test_vid_shadow.cpp`; the four others - 214, 255, 279,
  850 - carry points of only a part of the picture). The copy is written as the game opens `objects.res`, to
  `mods\.merged\shadows\<mod>\<its path>` (only when its bytes change), and the game is given it when it opens the mod's
  file (`CreateFileA_mods`); the mod's file and the merged `objects.res` stay as they are. `logs\mods.txt`: "looktest:tree:
  its picture vid\tree5.vid has no shadow points - made from its pixels' heights for 5 frames (mods\.merged\shadows\...)",
  or "... has no shadow points and no heights of its pixels (imageFlags 0x9, not 0xd: 1 | 4 | 8) - it casts no shadow". A
  picture with points of its own, a texture or compressed frames is opened as it is. A picture without heights gets
  none: a point needs its height, and a flat card stood up at the lowest row would be a guess that is wrong for anything
  lying on the ground. (The test tree without heights, imageFlags 0x9, placed on the template map's ground, was drawn
  neither under the cursor nor placed nor in play; on that map the editor's own selection ring, VID_CIRCLE, a picture
  without heights too, did not show either, for the game's tree 123 as for the mod's - so it is likely that map's
  ground against pictures without heights, not looked into further; the
  game's own pictures without heights are those of 101 types of sprite type U_Sprite, U_Menu and U_Cannon - the
  interface, shells and a few sprites -, none of a decoration, building or unit.) The game's
  own pictures are never given points (`make_shadows` looks only at the mods' folders).
  `test_vid_shadow.exe --make <in.vid> <out.vid>` writes such a copy for a look, `--strip` a picture without its points.
- *Where it stands, the ring and the corner marks.* `SpriteVid_Draw` puts the picture's box (HEAD width x height) with
  its middle at the object's (x, y - z), and the object stands on its (x, y): the middle of the box is the foot. The
  game's sprites are drawn so: the small tree 123's box is 150 x 150, the tree in rows 33-83, its foot a few pixels below
  row 75; the big tree 122's 256 x 256, rows 25-130. A tool that crops the box to the drawn pixels puts the middle halfway
  up, and that point is where the game takes the object to be: the ground's height under it, the ring, the box it is
  picked and hit by. (Its shadow still meets the foot: the points are counted from the same box.) The editor's yellow ring (VID_CIRCLE, `circle`)
  is drawn at the object's place, so it shows that point; the corner marks of a selection go round the frame's drawn
  pixels (`marked_box`, `frame_pixels_box`; a picture without imageFlags 1, which the editor does not read, gets its
  box from the sizes). `sizeX`, `sizeY`, `sizeZ` are pixels: the box `GetSpriteScr` (0x41fe80) picks by in play - x
  within half `sizeX`, the screen y from (y - z) - `sizeZ` - half `sizeY` to (y - z) + half `sizeY`, the smallest box of
  those under the pointer first - and the box shells and blasts hit. The fix for a cropped picture is the picture's: a
  box as tall below the foot as above it (`make_looktest.py` in the test notes makes both kinds). A proposal, not built:
  the editor could say in the panel's MOD line when a mod's picture's lowest drawn row lies far below its middle.
- *Checked in the rig* (2026-12-03, the template map, English, 1024 x 768 and 1920 x 1080) with a test mod of trees of
  five looks drawn for it (each look's crown its own colour; no animation rows; pictures with heights and no points, one
  cropped as the modder's, one with the foot in the middle, one without heights; one type of class 8): `mods.txt` gave
  the four types `STAND 1` and named the two pictures given points and the one that cannot have them; five of each
  placed with R between them stood in the five looks the cursor showed (directions 0, 51, 102, 153, 204), cast shadows,
  were saved, loaded again the same and played the same (the class 8 one painted into the ground without a shadow in
  play, as the game's decals); the cropped tree stood with its middle where it was put (its foot 35 px lower), the
  other with its foot there; the corner marks of a selection fitted both pictures. The game's own trees and bushes (123, 134,
  936) placed through their looks without mods as before. The pictures: `build\rig\looks1` - `looks3` of the branch.
  Not seen there: the yellow ring (see above); the modder's own screenshot shows it halfway up his cropped tree.

**Sizes from the picture** (`vid_sizes.h`, `mods_merge.h` `apply_mod`, `res_tool.py` `picture_sizes`; the same modder,
Discord 2026-12-03: "calculate bounds from the sprite itself if they are not defined (for example have value, like,
-1), same as shadows"; changes.md 143). A new type of a mod (a named row) may leave `sizeX`, `sizeY` and `sizeZ` out: a
cell left empty (or the column not there) or a number below 0 (`-1`; in `OBJ.ini` `SizeXYZ=` with nothing after it, or
`SizeXYZ=-1 47 -1`) is measured from the type's picture at the merge, each of the three on its own; a size written
(0 too) stays. A row that changes one of the game's types is never measured: an empty cell there leaves the value as it
was, and `-1` is written as it is, as before. The picture is the one `imageFile` names: the mod's own file, else the
game's (the game folder's, as the engine opens it). The measure, in the looks the type stands in (the first frame of
each of its `nDir` directions, as `Object_SetDirection` picks them: the direction times the frames a direction of its
first animation with frames, after the `STAND 1` above), each around the object's place, the middle of the picture's
box:

- `sizeX` the drawn pixels' width,
- `sizeY` two thirds of `sizeX`: the ground under a round thing seen at the game's camera pitch (45 degrees, "A
  picture of one's own": sin 45 = 0.71) is about that much shallower on the screen than wide, and the authors gave
  most of their types so (the median of their sizeY / sizeX is 0.71),
- `sizeZ` the tallest pixel's height (depth / 8 - 128, imageFlags 1 | 4 | 8); without heights (`0x9`) how far the drawn
  rows reach above the middle of the box - right for a picture with the foot in the middle, half the thing for a cropped
  one,

each the lower median over the looks (a type whose looks are different trees, as the game's with `P_RandBirth`, gets a
typical one's; a car turning through 32 a middle one's), at least 1, rounded to whole pixels. A picture that cannot be
measured - no `imageFile`, no such file, not a picture, a texture, compressed frames, no drawn pixel - gives 30 20 30, the
game's bush's (VID 936), and nothing is refused. `logs\mods.txt` has a line for each type measured, after its mod's line:

```
looktest:tree: sizes 33 22 66 from its picture vid\tree5.vid
looktest:part: sizeX 33, sizeZ 66 from its picture vid\tree5.vid
looktest:flat: sizes 33 22 66 from its picture vid\tree5_flat.vid (no heights of its pixels: sizeZ is how far it reaches above its middle)
looktest:car: sizes 22 15 28 from the game's picture vid\258.vid
looktest:odd: sizes 30 20 30 (a bush's) - its picture vid\odd.vid cannot be measured: compressed frames
```

Not an owner's value, as `STAND 1`: a mod that requires this one may give the sizes. `res_tool.py mods` gives the same
(it takes the game's pictures from the folder of the `objects.res` it is given).

The rule was chosen on the game itself: the 338 types the editor can place (decorations, trees and bushes, cars, units,
buildings; not shells, sprites, the interface, rails or regions) whose pictures have heights, measured so and set
against their authors' sizes (by two scripts kept outside the repository, `measure_sizes.py` and `analyse_looks.py`). The
median of |measured - the authors'| / the authors', and the share within 25 %:

| kind (types) | sizeX | sizeY | sizeZ | sizeZ without heights |
| --- | --- | --- | --- | --- |
| trees and bushes, `P_RandBirth` (53) | 25 % (51 %) | 26 % (49 %) | 31 % (40 %) | 34 % |
| other decorations (231) | 29 % (48 %) | 25 % (50 %) | 16 % (61 %) | 31 % |
| cars (22) | 21 % (95 %) | 22 % (100 %) | 45 % (23 %) | 20 % |
| units (21) | 31 % (38 %) | 26 % (48 %) | 43 % (29 %) | 43 % |
| buildings (4) | 28 % | 37 % | 100 % | 102 % |

Where it is off, the authors' numbers are mostly not the picture's: 21 of the 22 cars have 48 32 20 (a locomotive
standing 29-37 px high), the factory and the repair point 100 70 70 (their pictures 150 and 130 px high), and eight of
the trees 8 5 4, 8 5 40 or 2 2 2 (small boxes, it seems on purpose). For the rest the
measure is a little larger than the authors', as it covers the whole crown: the big tree 122 85 57 101 (the authors'
71 47 80), the small tree 123 41 27 44 (38 32 48), the bush 936 25 17 16 (30 20 30), Charybdis's mortar 258 22 15 28
(10 10 20). Other rules tried were worse over all kinds: the first look alone (cars 38 % off in sizeX: frame 0 shows
a car end-on), the widest look (trees 48 % off: their looks are different trees), the ground's depth from the pixels'
heights (y + z: trees 156 % off; the crowns' heights do not reach the ground) or twice its front half (close for cars,
42 % off for trees).

Checked in the rig (2026-12-03, the template map, English, 1024 x 768) with the five-look test tree of "Turning,
shadow and where the object stands" in a test mod: the cropped tree with its sizes left out, the same with the modder's
384 384 384, the tree with its foot in the middle with `-1 -1 -1`, the one without heights left out, and two of the
middle one with flag 0x40 (left out and 384). `mods.txt`: "sizes 33 22 66 from its picture" for each measured one (the
one without heights with its note), none for the 384s. In the editor a click on each crown selected it and a click 40 px
beside it selected nothing, the 384 tree's too: the editor picks by the drawn pixels ("The picture under the cursor",
editor-objects.md), so the sizes do not change it. The engine's own debug view (`DebugMode=1` under `[game]` of
`Locoland.cfg`, the key O: `Object_DrawDebugBox`, half `sizeX` and half `sizeY` around the object's place and a line
`sizeZ` up) showed, in the editor and in play, the measured trees' boxes 33 x 22 at their places with a 66 px line, the
game's tree 123 its 38 x 32 beside them, and the 384 tree a box 384 px wide over three trees with its line out of the
picture's top. Not shown: the pointer's object in play (`Player_HandleInput`, `GetSpriteScr`) stayed empty over every
object in those runs, the game's tree and a placed factory included, so whether a box makes a tree pickable in play was
not seen; nor were shells hitting it.

**A mod's ground textures** (`editor_ground.cpp` `read_own_textures`, `mods.cpp` `mods_in_use`, since 2026-12-03;
a modder's request on Discord). A mod's `textures\` folder holds pictures for the editor's Paint the ground tool - PNG,
BMP or JPEG, 8 to 1024 px a side, read and laid exactly as the player's own of `mods\textures\` are (editor-ground.md
"The player's own textures": side by side at their own size, a PNG's transparency kept, TURN and LAYING). They come in
the row after those of `mods\textures\`, behind the same OWN:, mod by mod in the order the mods were applied (a mod
after the mods its `requires=` names, else by folder name), each mod's pictures by file name; subfolders are not
read, a file that is not such a picture is left alone with a line. Only a mod in use gives its pictures: none from a
mod switched off (`enabled=0`), left out (a mistake, a conflict, a missing `requires=`), from the copy of a mod that
is not the one used (`mod_sources`), or from the mods of `mods\` while the launcher's box Mods is unticked; a mod a map
brings along (`maps\<map>\mods\<id>\textures\`) gives its own like any other, with the box unticked too. Each is named
`<id>:<file name>` (`tex-a:stripes.png`) in the swatch's tip, the status line, the pipette's message and the logs, so
two mods' files of one name never clash and a mod's never clashes with one of `mods\textures\` (whose names have no
`:`). The swatch's tip and the hint under the cursor while one of them is chosen add "from the mod <name>"
(`HintFromMod`, the mod named as `mods_title_of` names a mod's object).

The limits. `mods\textures\` keeps its own - 32 pictures, 4 million pixels -, whatever the mods bring, so no mod can
push the player's own pictures out. The mods have a pool of their own beside it, 64 pictures and 4 million pixels for
all of them together, and one mod takes at most a quarter of it, 16 pictures and a million pixels (one 1024 x 1024, or
sixteen 256 x 256), so one big mod leaves room for three more. The first ones by name are taken, the rest left out,
each with its reason. Together that is at most 8 million pixels, 16 MB in the 32-bit game's memory (the editor needs
most of its 2 GB for a big map's picture: editor-ground.md "How big a map can be"), and 24 + 32 + 64 = 120 textures,
under the 200 a pixel's record of its texture can name (`BED_TEXTURE`). A file over 32 MB, a picture under 8 or over
1024 px a side, or one Windows cannot read is left out as in `mods\textures\`; the row shows what fits, LEFT OUT: and
the count of all own pictures left out, and nothing is refused or asked.

`logs\mods.txt` gets a line for each picture of a mod as the editor reads them, at the textures' first use (after the
report's other lines, which are written as the game opens objects.res): "mortar-test: textures\shelled_earth.png 128 x
128 px: the texture mortar-test:shelled_earth.png of the editor's Paint tool", "tex-b: textures\huge.png left out:
bigger than 1024 x 1024 px (2048 x 16)", "tex-a: textures\notes.txt is not a PNG, BMP or JPEG picture - left alone".
`LocoFix.log` has the same with the folder's path ("ground: mods\tex-a\textures\stripes.png: 64 x 64 px -
tex-a:stripes.png").

**A painted map needs no mod.** The Paint tool writes the texture's colours into the map's own ground picture (the
saved `<map>.vid`), and nothing in a map's files names a texture: which texture painted a pixel is kept only while
the editor runs (`g_textures_of`, for the pipette and the history, over Run the level too), and a map loaded again
is recognized by its pixels. So a mod's textures do not make it one the map uses ("The mods a map uses"), the export
does not pack a mod for them, and the map opens and shows its painted ground wherever it goes, with the mod switched
off or gone; only the pipette there calls such pixels the original. A mod of nothing but textures in a map's own
`mods\` folder is kept and exported as a values-only mod is (it adds no object type); there it puts its textures into
the row of whoever imports the map.

The example `mortar-test` has one, `textures\shelled_earth.png` (128 x 128: brown earth with shell craters, tiling
side by side), drawn by `model\make_texture.py` from numbers alone, with Python's standard library. Checked in the rig
(2026-12-03, editor-ground.md "The player's own textures" has the whole run): two mods with a `stripes.png` each and
one in `mods\textures\` side by side in the row with their names, painted (the saved picture exactly the textures'
pixels), loaded again, run and played looking the same; with one of the mods switched off the map opened with its
band as painted.

**Checked in the test rig** (2026-12-01 and 02, on POLIGON): the palette's search finds the mortar in English
(Mortar), Polish (Moździerz) and Czech (Moždíř); one of ours and one of the enemy's 450 px apart fire at each
other every 6 s, the shells rise in a high arc and come down by the other one, and a hit took 25 of 40 hit
points; beside the enemy's trains (the test copy's mortars at 2000 hit points, so the trains' guns could not
destroy them first) a hit took 25 of an enemy locomotive's; with the launcher's box off, and with the mod's
folder deleted, the same map loads and plays without them. The mortar car: in the Vehicles palette, coupled
behind our locomotive in the editor, its train patrolling by its order, its gun (the mod's own picture) firing
Charybdis's shells onto the enemy's train; in the editor's factory panel, and built in play for 45, its price then (the money
300 -> 255); the cheat build mode's list names it with its number, and its digit 1 makes one at the pointer.
The numbers: on the first start 1300, 1301, 1302 in `numbers.tsv`; the saved map's `modtest.mods` names its car;
on a copy whose table had given 1300 and 1301 to other names the map opened renumbered (the car 1303, its gun
1400, the factory's list too) and played; with mods off its car was left out and `mods.txt` named the mod. A
picture of a mod's own (a test block, `mods\cube-test\vid\kostka.vid`) is opened from the mod's folder and
placed. The launcher's row shows the mods in use, unticked keeps them off, and a mod with a mistake shows
"1 not loaded - see logs\mods.txt"; `mods.txt` is in the problem report's zip. The icons (2026-12-02): the mortar car's made icon
(its gun on it) in the editor's factory panel, in the game's factory panel with its price and on the state
bar among its train's cars, tinted as the game's icons are, at 1024 x 768 and at 1920 x 1080 with the interface
twice its size (the 80 px atlas); the mouse tip over it names it, the game's icons beside it keep theirs. A mod's
own `icons\car.png` (a test picture) took its place in both, named the same. The gun's shots counted by its
ammo in 100 s of a fight: 6 shots, 6 shells by its barrel, 2 hits on the enemy's locomotive (125 -> 75) before
that train left its range; the enemy's two game mortar cars took 90 from ours in that time. The cheat build mode's box
(2026-12-02, English and Polish): beside the game's list, the car's line clicked made it on the track nearest the
point Shift+B was pressed at, at 1024 x 768 and at 1920 x 1080 with the interface twice its size (the boxes at the
normal size, as the game's list); with 27 copies of the mod (28 cars) two pages, Page Down and a click on the pages'
line's halves turned them, the digit 1 on page 2 made its first car at the pointer. The example mod's own
`icons\car.png` was used for the car and the mortar's icon made, as `mods.txt` says. Later the same day: the box
widened to the Polish name (37 letters) and stopped at 48 for a longer one, its line clicked at the far right made
the car; in the game's factory panel the example's own `icons\car.png`, its tip in Polish, German, Hungarian and
Russian, and the Russian box in Cyrillic; ordered there, the car was charged (40) and built - the queue went down
and a car of its type was made (its "unit created" sound) - but it was not seen leaving onto the track. The sound
log: the standing mortar (the enemy's, by our car) and the car's gun both played 52 (`big_mortar.wav`) at their
shots, their shells' bursts 11; a mod's own test sound was opened from its folder (with the file taken away,
`error.log` named it).

**How the game applies mods** (`src/LocoFix/mods.cpp`, `mods_merge.h`). As LocoFix starts it reads the
game folder's `objects.res` - the file Setup built, which stays as it is - and applies the mods in use
to it in memory (`mods_merge::apply_mods`: each mod on a copy, kept only when the whole mod applies;
every value remembers the mod that set it, for the conflicts; the names numbered from `numbers.tsv`, which
it writes back when a name got a new number). When the game opens `objects.res` (its `CreateFileA`, after the
launcher's OK, so the box counts from that start on) it gets `mods\.merged\objects.res` instead, written when
its bytes differ from the last one; with the box off or no mod applied it gets its own file. A map it opens
goes through the same hook (`map_copy`: its `<map>.mods`, the renumbered copy), and `Level_Save`
(`level_save.cpp`) writes the table after a save (`mods_map_saved`). The `[Units]` names of the new types are
answered in front of the game's `GetPrivateProfileStringA` of `strings.ini`, the palette appends
`mods_palette()` to `editor\palette.tsv`'s objects, the Arrivals' strip `mods_cars()` to the game's units, and
the icons come from `palette_draw_icon` (`editor_panel.cpp`) for every panel that shows a unit. The types'
icons are planned in the merge (`plan_icons`, `mod_icons.h`: the frames, the weapons' `iconFrame`, the atlas
types' pictures and `nDir`) and made as the game opens `objects.res` (`write_icons`); should an atlas not be
written, the game gets the merged file without them. The launcher's
row is the registry's `Mods` (DWORD, 1 when missing) next to the other options, placed by
`launcher_layout.cpp`. `tools/res_tool.py mods` is the same rule in Python, and `tools/test_mods.py` compares
the two - the bytes, the report, the types each mod added with their numbers and the number table - on 21
cases (names and `requires=`, conflicts, errors, the number table kept, a full pool, new weapons and sounds, a
mod's own files, odd values), on each mod of `examples/mods/`, on 4 cases of mods the maps bring along (a
map's copy alone, a tie with `mods\`, a newer copy with a map, a mod folder whose map is gone: which copy, the
notes, the picture's path), and on 4 cases of the mods a map uses (`map_mods`: by its objects, needed by
`requires=`, only in its scripts - another map's copy, one found nowhere, comments that are not tags -, and the
map's own folder: a used mod packed from the newer copy in `mods\`, values-only mods kept with what they require,
an unused one left), and on 2 cases of sizes from the pictures (`SIZE_CASES`: in the tables - sizes given and kept, left
out, `-1`, one given and two measured, a `STAND` of two frames a direction, a picture without heights, the game's
picture, a missing file, a file that is not a picture, no picture, a game type's empty cell and `-1` - and in `OBJ.ini`:
the report's lines word for word and the sizes in the merged file, with test pictures the test makes).
