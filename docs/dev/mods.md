# Mods: the player's own object types

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## Mods

A mod changes the game's object types or adds new ones - a gun, a building, a car - without touching
the game's own files. It is a folder in the game's `mods\` folder; the game picks it up at its next start
and the launcher can switch all mods off again. This part is for modders first (what goes into a mod),
then for us (how the game applies it).

**What a mod may carry.** Only its author's own work: tables of values, the author's own pictures and
sounds, texts. Never a file of the game - not a copied `.vid`, `.wav` or `objects.res`, not a changed
copy of one. A mod that needs one of the game's pictures names it (`vid\258.vid`); the player has the
file already. The same rule as for OpenLocoland itself ("Distribution" in [release.md](release.md)).

**A mod's folder** (`<game>\mods\<name>\`; the name is the mod's id: letters a-z, digits, `-` and `_`):

```
mods\mortar-test\
  mod.ini                  the mod's name, version, author, a short description
  objects.tsv              object types: new ones (numbers 1600-1999) or changes to the game's
  animations.tsv           their animations: frames, sounds, what they throw (shells, debris)
  weapons.tsv              weapons: new ones (+1, +2 ...) or changes to the game's
  sounds.tsv               sounds: new ones (+1, +2 ...) or changes (optional)
  constants.tsv            the game's constants (optional; gravity, repair speed ...)
  palette.tsv              where the editor shows the new types (optional)
  vid\*.vid                the mod's own pictures (optional)
  wav\*.wav                the mod's own sounds (optional)
  lang\<code>\strings.ini  the new types' names, one file per language (en, pl, de, cs, hu, ru)
```

Folders starting with `.` or `_` are skipped, and so is any folder without a `mod.ini` - the editor's own
textures in `mods\textures\` are not a mod.

`mod.ini` is UTF-8:

```ini
[mod]
name=Mortar test
version=1.0
author=OpenLocoland
description=A mortar gun of its own ...
```

`enabled=0` in it leaves that one mod out. The name is what the launcher shows.

**The tables** are the ones `tools\res_tool.py unpack` writes from the game's objects.res, with the
same columns ([formats.md](formats.md) "objects.res" and "Editing objects.res" say what each one means),
written the way `game/objects.override/` is: UTF-8, tab-separated, a header row, `#` for comment lines,
and only the rows and columns that change. The key columns are needed (`nvid`; `nvid` and `anim`;
`index`); an empty cell leaves the value as it is. Unpack the game's file to see the rows to start from:

```
python tools\res_tool.py unpack <game>\objects.res <a folder of your own>
```

What differs from `objects.override`:

- **A new object type takes a number from 1600 to 1999.** The game's types are 0-937, OpenLocoland's own
  938-958 and 1100-1205 (pictures of the interface and the editor), and 1024 is every map's ground; a row
  with another number that the game does not have stops the mod. A row with a number the game has changes
  that type.
- **A new weapon or sound is written `+1`, `+2` ...** in the `index` column, in that order, instead of a
  number: the mod's first new one, its second ... The game puts them after its own (55 weapons today), and
  two mods that each add a weapon get different numbers without knowing of each other. `weaponIndex` in
  `objects.tsv` and `sfx` in `animations.tsv` can name them the same way (`+1`). A plain number names
  one of the game's weapons or sounds.
- **The mod's own files.** `imageFile` and the sounds' files are names in the game folder (`vid\258.vid`).
  When the mod's folder has a file of that name (`mods\<name>\vid\my.vid`), that one is used.
- **Names** are not in the tables (the `name` column is only the data's own label, like the authors'
  Russian ones). The player sees the name from the mod's `lang\<code>\strings.ini`, UTF-8 like the
  rest of the mod (the game converts it to the language's code page):

  ```ini
  [Units]
  1600=Mortar
  ```

  The chosen language's file first, then English, then the `name` column. Only the mod's own new types
  are named this way.

**The editor's palette.** Every new type of a mod in use is in the palette, in the group MODS by default,
named as above (the search finds it by name or number). Without a picture in the palette's icons it shows
its own first frame. `palette.tsv` can put a type into another group and give it the army it is placed in
with AS IN THE MISSIONS (0 ours, 1 the enemy's, 2 neutral, 3 pirates; 0 by default):

```
nvid	group	army
1600		1
```

The group is a key of `game/editor/palette.tsv` (`GroupIndustry`, `GroupUnits` ...); empty is MODS.

**Several mods together.** The mods are applied in the order of their folders' names. Two mods may change
different values of the same type; when a later mod sets a value an earlier one set to something else,
or adds a type with a number an earlier one added, or changes a type another mod added, that is a
conflict: the later mod is left out whole - not half applied - and the launcher says how many were left
out. The same happens to a mod with a mistake in it (a column that does not exist, a value that is not a
number, a new type outside 1600-1999). `logs\mods.txt` says for each mod folder what it did or exactly why
not (the file and line), for example:

```
mortar-test: on - 1 new objects, 1 new weapons, 0 new sounds, 160 values
other-mod: not loaded - conflict with mortar-test: objects 258 maxHp
```

`logs\mods.txt` is written each time the game starts, and goes into the launcher's problem report.

**Switching mods off.** The launcher's row under Cheat keys and All missions: the box **Mods** (ticked by
default) and beside it the names of the mods in use. Unticked, the game starts as if there were no mods -
the game's own objects.res, the names and the palette as they were. Deleting a mod's folder does the same
for that one mod. A map saved with objects of a mod that is not in use loads without them: the game skips
an object of a type it does not know (its log, `logs\error.log`, has a line "this vid not exist" for each).

**Checking a mod without the game.** `res_tool.py mods` applies a mods folder exactly as the game does and
prints the same report (the merged file is for a look with `unpack`; the game makes its own):

```
python tools\res_tool.py mods <game>\objects.res <game>\mods merged.res
python tools\res_tool.py unpack merged.res merged
```

**The test mod: a mortar of its own** (`examples/mods/mortar-test`, copied into `<game>\mods\` to try it).
A request on the project's Discord was a mod with a mortar firing Charybdis's shells. Charybdis (VID 254,
l06) is a whole of the editor (editor-ground.md "Wholes, fly nests and mines"): a body with roots, teeth,
an eye, four mortars and two cannons. Its mortar is VID 258: a `UNIT` with one direction (`nDir` 1, a
`rotateTime` of 999999 - it does not turn; it needs not to, its shells fly anywhere), 40 hit points, size
10 x 10 x 20, its picture `vid\258.vid`, weapon 26 (seen at 1300 px, fired at 1200, a shot every 15 s,
`behave` 1: it fires by itself, never runs out). Its `FIGHT` has 7 frames and throws VID 342, the shell,
25 px up; its `DEATH` leaves VID 259, the dead mortar, which throws three bits of debris (325). The shell
(342) is a `CANNON` flying at 200 px/s and hitting for 25 in a radius of 5. Its arc is the engine's
(`Vid_GetVerticalSpeed` 0x44e6b0, `Cannon_Move` 0x4024d0): a shell type with flag 2 rises with the speed
`dz * v / d + d * g / (2 v)` (1.1 times that) and falls by `g` = constant 2 of objects.res (174, per ms
squared x 1e-6) - slow and far makes a high arc -, and steers after its target while it is more than
100 px away, so it follows a moving train. It hurts what is near where it bursts (`Object` action 0xf: the
shell's half size plus its `damageRadius`, plus the other object's half size - for 342 and a mortar about
18 px across, 16 down). It lands within a few dozen pixels of its aim: two of these mortars 450 px
apart (the test below) hit each other once in about 50 shots. A gun's weapon `kind` 4 picks only units
and train cars as targets, never a building (formats.md, WEAP). Charybdis's script (`CharybdisTact`, l06
and the editor's runner) only clears bit 1 of `behave` on the mortars and cannons within 90 px of a
Charybdis until it wakes; a mortar of another type number standing elsewhere is not touched, so nothing
of Charybdis is needed for it to fight.

The test mod's type 1600 is that mortar with a weapon of its own (+1: weapon 26 seen at 700 px, fired at
600, every 6 s) and the same picture, shell and death; it is in the palette's MODS group, placed as the
enemy's with AS IN THE MISSIONS, named Mortar / Moździerz / Mörser / Moždíř / Mozsár / Мортира.
Checked in the test rig (2026-12-01) on POLIGON: the palette's search finds it ("1600": Enter VID 1600
Moździerz), one of ours and one of the enemy's placed 450 px apart, the map saved and played - the two
fire at each other every 6 s, the shells rise in a high arc and come down by the other mortar, and one
hit took 25 of its 40 hit points (the map's script logging both every 2 s); with the launcher's box off,
and with the mod's folder deleted, the same map loads and plays without the two mortars. Two of ours
beside the enemy's standing trains fired at them, but the trains' guns destroyed them within 18 s, before
a hit on a train was seen.

What else such a gun could be. **On a train**: the game's mortar car is two types - the car (25, an
`ENGINE` with `linkNvid` 26) and the gun on it (26, which turns: 32 directions) -; a car type of a mod
with its own gun type linked the same way is the path, with a picture drawn in 32 directions for the gun
(a mortar of one direction on a car would always point one way). **In a fort's socket**: a socket holds
any object placed at its offset (the editor's sockets offer the cannon tower 110, the missile tower 115
and the pirates' tower 117 - `editor_panel.cpp` - and the missions' scripts find the towers by type), so a
mortar there is placed by hand today and is not in the socket's row.

**A picture of one's own.** A new gun needs a sprite `.vid` ([formats.md](formats.md) "objects.res": the
`HEAD`, the frames, the shadow points); our Blender-to-`.vid` way (a camera at the game's angle, a depth
picture for the height per pixel, shadow points) has made a test block so far and is not published yet.
For a mortar like 258 the picture needs: `nDir` directions (1 like 258, or 32 for a gun that turns, as 26),
and per direction the frames of each animation the row names - `STAND` 1, `FIGHT` 7 (the shot), `WOUND`
and `DEATH` 0 here (their effects are the thrown objects, not frames); the frames are ordered by
animation, then direction, then step, so the file holds `nDir x (1 + 7)` frames for 258's row; `sizeX/Y/Z`
are the box the game hits and picks (10 x 10 x 20), and the picture is drawn around the object's place.
A dead form (like 259) is a type of its own with its own picture. Whatever tool draws it, the mod needs a
`.vid` of that layout - a sprite with its frames in that order, the height of each pixel (imageFlags 4)
and the shadow points - for the game to draw, cover and shade it as its own.

**How the game applies mods** (`src/LocoFix/mods.cpp`, `mods_merge.h`). As LocoFix starts it reads the
game folder's `objects.res` - the file Setup built, which stays as it is - and applies the mods in use
to it in memory (`mods_merge::apply_mods`: each mod on a copy, kept only when the whole mod applies;
every value remembers the mod that set it, for the conflicts). When the game opens `objects.res` (its
`CreateFileA`, after the launcher's OK, so the box counts from that start on) it gets
`mods\.merged\objects.res` instead, written when its bytes differ from the last one; with the box off or
no mod applied it gets its own file. The `[Units]` names of the new types are answered in front of the
game's `GetPrivateProfileStringA` of `strings.ini`, and the palette appends `mods_palette()` to
`editor\palette.tsv`'s objects. The launcher's row is the registry's `Mods` (DWORD, 1 when missing) next to
the other options. `tools/res_tool.py mods` is the same rule in Python, and `tools/test_mods.py` compares
the two - the bytes, the report and the types each mod added - on 21 cases (conflicts, errors, new
weapons and sounds, a mod's own files, odd values) and on each mod of `examples/mods/`.
