# Your first mod

This is a walk-through for players who want to change Locoland or add something of their own to it. Mod
support in OpenLocoland is new and still a work in progress: most of what is here was tried in the game (the table
near the end says exactly what was and what was not),
and the end of this page says plainly what a mod cannot do yet. The full technical reference, with every
detail, is [dev/mods.md](../dev/mods.md).

## What a mod is

A mod is a folder inside the game's `mods` folder (next to `Locoland.exe`). Inside it are a few small text
tables and, if you like, pictures, icons and sounds you made yourself. When the game starts, it reads every
mod folder and applies them on top of the game's own data, without changing any of the game's files. Take
the folder out, or untick **Mods** in the launcher, and the game is exactly as it was.

A mod can:

- **change the game's own values** - a gun's range, how often it fires, how many shells it carries, how long
  a factory takes to build something (that is also its price), hit points, speeds, sizes, a few of the
  game's constants such as the shells' gravity;
- **add new things** - a gun standing on its own, a new train car with a gun on it, a decoration for map
  makers - each starting from one of the game's objects and changed as you want;
- **give them pictures of its own** (a `.vid` sprite, the game's picture format - the example shows how to
  render one in Blender), **icons** (a PNG), **sounds** (a WAV) and **names** in every language of the game;
- **bring ground textures** for the map editor's Paint tool (plain PNG pictures, Step 4).

What a mod adds shows up everywhere the game's own things do: in the map editor's palette, in a factory's
panel with its price, on the state bar, in the train arrivals of the editor, and in the developers' cheat
build mode.

## What you need

- OpenLocoland installed (the game folder Setup made).
- A text editor that saves plain text as UTF-8 and keeps tab characters (Notepad++, VS Code, or Windows
  Notepad). The tables are columns separated by **tabs**, not spaces.
- To look up the game's own values: the OpenLocoland source from GitHub (the green **Code** button,
  **Download ZIP**) and Python 3. Its `tools\res_tool.py` unpacks the game's data into tables you can read.
  The example mod is in the same download, in `examples\mods\mortar-test`.

## Step 1: try the example

Copy `examples\mods\mortar-test` into the game's `mods` folder, so that you have
`mods\mortar-test\mod.ini`. Start the game. Then:

- The cog in the main menu's left column opens the **MODS** page: "Charybdis Mortar Star" should say **IN USE**.
- In the map editor, the palette has a new group **MODS** with the Mortar, and the Vehicles' combat cars have
  the **Charybdis mortar car**.
- Place the car behind a locomotive, or put a mortar near the enemy, press **Run the level** and watch them
  fire: the shells fly in a high arc, like the big Charybdis mortars in mission 6.
- Click a factory in the editor: its panel offers the car after the game's own units, for 40. A factory you
  give it builds it in the game.

That is the whole idea. Everything below is how to make your own.

## Step 2: a mod that changes one number

Let's make the game's mortar cars fire twice as often. Make a folder `mods\faster-mortars` (a mod's folder
name may use only small letters a-z, digits, `-` and `_`) with two files.

`mod.ini`:

```ini
[mod]
name=Faster mortars
version=1.0
author=your name
description=The mortar cars fire twice as often.
```

`weapons.tsv` (the gap between the columns is one **tab**):

```
index	reloadTime
5	2500
```

That is all. Weapon 5 is the mortar car's gun, and `reloadTime` is in milliseconds (the game has 5000).
A table needs only its key column (`index` here) and the columns you change; a row only for what you change.

Start the game: the MODS page lists "Faster mortars". If something is wrong, it says **NOT LOADED** - then
open `logs\mods.txt` in the game folder. It says, for each mod, what it did or exactly why not, with the
file and the line.

**Where do the numbers come from?** Unpack the game's data once and look:

```
python tools\res_tool.py unpack "<game folder>\objects.res" my-unpacked
```

`my-unpacked` then holds `objects.tsv` (every object type: hit points, size, speed, its weapon, its
picture), `weapons.tsv` (range, reload, shells, build time), `animations.tsv` (what an animation throws and
which sound it plays), `sounds.tsv` and `constants.tsv`. Open them in a spreadsheet program to read them
comfortably. [dev/formats.md](../dev/formats.md) explains the columns.

**Names in a cell.** Some columns take names instead of numbers: `spriteType` (`U_Unit`, `U_Sprite`),
`spriteClass` (`B_Engine`), `flags` (`P_Gamma|P_Wave`), a weapon's `kind` and `behave` (`beh_aggressive`), an
animation (`DEATH`). They are the names RESTool shows, and the game's own (`UNIT`, `ENGINE`) work too.
[MODDING-constants.md](MODDING-constants.md) lists every name, its number and what it does. Numbers still work.
A header may use RESTool's column names too where they are the same field (`MaxHP`, `NWeapon`); the page lists them.

## Step 3: something new

A new thing starts from one of the game's rows, copied into your table, with a **name** instead of a
number in the first column. The game gives it a free number when it starts (you never pick numbers, so
two mods never fight over one). Here is a part of the example's `objects.tsv` - the mortar standing alone,
made from Charybdis's mortar (the game's object 258):

```
nvid	name	spriteType	spriteClass	...	maxHp	...	weaponIndex	...	imageFile
mortar	mortar-test mortar	U_Unit	B_Unit	...	40	...	mortar	...	vid\258.vid
```

- `weaponIndex` says `mortar` - a weapon the mod defines itself in its `weapons.tsv`, also by name.
- `imageFile` is `vid\258.vid`, the game's own picture: a mod names the game's files, it never copies them.
- A cell that points at something takes a number (one of the game's: `342` is Charybdis's shell), a name
  (one of yours: `car_gun`) or `othermod:name` (one of another mod's, which you then list in `requires=` in
  your `mod.ini`).

**Names for the player** go into `lang\<language>\strings.ini` of your mod, UTF-8:

```ini
[Units]
mortar=Mortar
car=Charybdis mortar car
```

Languages are `en`, `pl`, `de`, `cs`, `hu`, `ru`. A language you leave out shows the English name.

**Where it shows in the editor** is up to `palette.tsv`: empty puts it into the MODS group, a group name
such as `GroupTrainCombat` puts a car among the combat cars (and into train arrivals), `-` hides it (a car's
gun, a wreck). The third column is the side it is placed for in the editor's AS IN THE MISSIONS (0 yours,
1 the enemy, 2 neutral, 3 pirates).

**Something riding on a car.** A car carries one thing linked on it (`linkNvid`, lifted by `linkOffsetZ`), and
that thing can carry another: the game turns and moves them all with the car and takes them away with it. A gun is
one such thing, but anything can ride: the second example, `examples\mods\gear-car`, puts the campaign's golden
gear on the game's platform car, with its shine and a patch of light on the ground under it. The thing that rides
gets sprite type `U_Sprite`, no weapon and 0 hit points, so it is never a target on its own.

**A light in step with its own lamp.** The game starts every animated thing at a random frame, so a field of lamps
doesn't blink like one machine - and a part linked on a thing is a thing of its own, so it draws its own random start
too. A buoy whose lamp blinks with a pool of light linked under it then has the two out of step. Write
`syncWithParent` on the part:

```
nvid	linkNvid	syncWithParent
buoy	buoy_light
buoy_light		1
```

or, in a JSON file, `"syncWithParent": 1` in the part written in place (the example `examples\mods\blinking-post`
does exactly that). The part then starts on the same frame as the thing it rides on, and since both move on by the
same clock, they stay together. Each buoy still gets its own random start, so ten buoys still blink out of step with
each other - only every buoy with its own light is tied. If you want all of them to blink together, that is the
game's own flag `P_OnePhase` on the type instead.

It works best when the two pictures have the same number of frames and change frame equally often (the speed is
stored in the `.vid`); with another count each one loops its own, with another speed they start together and drift
apart (`logs\LocoFix.log` says which, the first time a pair is made). The pair stays together when the map is saved
in the editor and loaded again, and with Run the level; when the buoy is shot or a car moves, the game restarts both
on their new animation together (read in the game's code, not tried yet). A type that nothing links gets a line in
`logs\mods.txt` and the value does nothing there.

**Its price in a factory.** A factory takes as long to build a car as a weapon's `buildTime` says (in thousandths
of a second), and the car costs as much as it takes seconds: 30000 is 30 seconds and a price of 30. A car with a gun
takes the time of its gun's weapon, a car without one the time of its own. The game's platforms all share weapon 3,
and that one has no build time at all - the game never builds a bare platform. So the gear platform has a weapon of
its own in `weapons.tsv`: weapon 3 copied, with `buildTime` 30000, as the game's tank car and freight car take. If
you leave a car of yours without a time, the game gives it 30 seconds all the same and says so in `logs\mods.txt`.

**What happens when it dies.** A row of `animations.tsv` says what an animation throws (`childNvid`): a car's
`DEATH` throws its explosion. Some of the game's effects - the white flash and the shaking ground of the nuclear
blast - are in the game's scripts, tied to the game's own object numbers. An `events.tsv` lets one of your things
take them over from one of the game's:

```
nvid	events
burst	345
```

The gear platform dies throwing `burst`, a plain explosion of yours that takes the nuclear blast's (345) flash and
quake, but none of its damage.

## Step 4: pictures, icons and sounds of your own

**A picture.** Put your `.vid` into your mod's `vid\` folder and name it in `imageFile`
(`vid\mortar_gun.vid`): a file in the mod's folder wins over the game folder. The game's pictures are
renders of 3D models from a fixed camera, and a picture needs its frames in a fixed order (directions,
animations, steps), the height of every pixel and the outline points for the shadow. The example's
`model\` folder has the whole way from Blender to the game: `render_mortar_gun.py` builds the model and
renders every frame, `to_vid.py` turns the renders into the game's layout, and `map_tool.py pack` writes the
`.vid`:

```
blender -b --factory-startup -P examples\mods\mortar-test\model\render_mortar_gun.py -- <folder> 100
python examples\mods\mortar-test\model\to_vid.py <folder> <sprite folder> 224
python tools\map_tool.py pack <sprite folder> mods\my-mod\vid\my_gun.vid
```

Change the model in the script (or the `.blend` beside it) and render again. [dev/mods.md](../dev/mods.md)
"A picture of one's own" has the camera, the light and the frame order the game expects.

### Turning, shadow and where the object stands

Say you made a tree in another tool and it comes out as one `.vid` with five looks. Three things decide how it
behaves, and none of them is a special setting.

**Turning.** `nDir` in `objects.tsv` is how many looks (directions) the picture has, and any count works: 1, 4, 5,
8, 32. A thing of one look has `nDir` 1 (0, or no `nDir` at all, is read as 1, and `logs\mods.txt` says "nDir 0: one
direction taken"). In the editor R and E step through them. Which frame the game shows also depends on `animations.tsv`: its
`STAND` row says how many frames each direction has. The game's own trees have `STAND 1` - one frame a look. A new
thing with no animation rows at all gets `STAND 1` from the game by itself, and `logs\mods.txt` says so ("no animation
rows, so STAND 1"). You can also write the row yourself:

```
nvid	anim	frames
spiral_tree	STAND	1
```

**Shadow.** The shadow is not a setting in the tables. It is stored in the picture: every frame carries a short list
of points along its outline, each with its height, and the game stretches the shadow from them away from the sun.
`to_vid.py` writes them from the heights of the pixels. If your tool leaves them out but writes the heights (a
picture with depth, like the game's own), the game now makes the points itself when it starts - your file stays as
it is, the made copy goes to `mods\.merged\shadows\`, and `logs\mods.txt` says which pictures got them. A picture
without heights casts no shadow; `logs\mods.txt` says that too. Better give your pictures heights anyway: every
decoration, building and unit of the game has them, and the game hides and covers things by them. If a picture should cast none (something flat),
give each frame a single point.

**Empty runs.** A row of a picture is stored as runs: so many pixels to skip, then so many pixels to draw. Some tools
also write runs with nothing to draw, for example one at the end of every row that skips to the picture's edge. That is
allowed. The original game, and OpenLocoland up to 0.2.15-beta.1, drew one stray pixel for each such run in a picture with heights, and
once the thing stood more than 128 above the ground you saw it: a thin black line beside the object, or a few coloured
dots. The game no longer does that, so you don't have to change your tool or your pictures.

**Where it stands.** The game stands an object on the middle of its picture's frame. That is where the editor's
yellow ring goes and where the tree meets the ground. So the foot of the trunk has to be in the middle of the frame,
and the frame is mostly empty below it: the game's small tree has a frame 150 px tall, the tree drawn from row 33
down to row 83, its foot a few pixels below the middle (75). A tool that crops the frame to the tree puts the middle halfway up the trunk, and the tree floats - make the
canvas taller below the tree (as tall below the foot as the tree is above it). The selection's corner marks go round
the drawn pixels, so they fit by themselves.

`sizeX`, `sizeY` and `sizeZ` are pixels: how wide, how deep on the ground and how high the thing is. They are the box
the game hits and picks: shells, the mouse in play, and the editor for a picture it cannot read. The game's trees
have 71 / 47 / 80 (a big one) or 38 / 32 / 48 (a small one); 384 would make a tree you can click from far away.

You don't have to work them out. Leave the three cells empty (or write `-1`), and the game measures your picture
when it starts: how wide the drawn part is, two thirds of that for the depth, and how high its tallest pixel stands.
`logs\mods.txt` then says what it took, for example `my-mod:tree: sizes 33 22 66 from its picture vid\tree.vid`. If you
give one of them yourself, that one stays and the others are measured. The same in RESTool's `OBJ.ini`: `SizeXYZ=` with
nothing after it, or `SizeXYZ=-1 -1 -1`. The numbers come out close to what the game's authors gave their own trees
and bushes, a little bigger, because they cover the whole picture. A picture without heights is measured too, only its
height is then how far it reaches above the middle of the frame - one more reason to give it heights and the foot in
the middle.

**An icon** (the state bar, a factory's panel, the editor) is optional. Without one, the game makes it for
you from the picture: the object turned toward you, in grey, on the game's dark cell with the gold frame,
just like the game's own icons. If you want to draw your own, save it as `icons\<name>.png` (the name from
`objects.tsv`, so `icons\car.png` for `car`): any size, square, transparent where the dark cell should show.
The example lets the game make both its icons: the car shows with its gun on it. Whichever it is, the same
icon is used everywhere: on the state bar, in a factory's panel, in a train's window and all over the editor.

**The armies' colours.** In Locoland an army's colour is laid over a whole picture: the enemy's trains are red,
the neutrals' yellow, the pirates' dark. A picture of your own (a `.vid` with a palette, as the example's
`to_vid.py` makes) for a unit, a car, a gun or a part linked on one of them wears them by itself, like the game's
units - the example car's gun does. A thing that uses one of the game's pictures wears what that picture wears in the
game: the example's standing mortar has Charybdis's picture, which the game leaves the same in every army, and so
does the mortar. If a part must keep its own colours in every army - a
golden gear on a car - make it a type of its own, linked on the car, and add a `colours.tsv`:

```
nvid	colours
gear	own
```

**A sound.** The easiest is one of the game's own, by its number: the example's car gun fires with the sound
of Charybdis's big mortar (52) - its `FIGHT` row in `animations.tsv` has `52` in the `sfx` column, where the
game's mortar car has its own shot (9). Look the numbers up in the unpacked `sounds.tsv`.

A sound of your own is a WAV in your mod's `wav\` folder (22050 Hz, 16 bit, mono, like the game's), named in
your `sounds.tsv`:

```
index	param	file1
gun_shot	50	wav\my_shot.wav
```

and then used by that name in an animation's `sfx` column. If the game cannot find the file,
`logs\error.log` names it.

**Ground textures for the map editor.** Put pictures into a `textures` folder inside your mod
(`mods\my-mod\textures\`): PNG, BMP or JPEG, anything from 8 x 8 to 1024 x 1024 pixels. One pixel of the picture
is one pixel of the ground, so 128 x 128 to 256 x 256 is about the game's own scale, and a picture made to tile
gives ground without seams. Start the game, and the editor's **Paint the ground** tool has them in its row after
the game's textures, behind OWN:. Each is named after your mod and the file, `my-mod:grass.png`, so your
`grass.png` and somebody else's `grass.png` never get mixed up, and the hint by the cursor says which mod it comes
from. A mod can bring up to 16 pictures and a million pixels (one 1024 x 1024, or sixteen 256 x 256); if one is
broken or too big, the row says LEFT OUT and `logs\mods.txt` says which file and why. That is all it takes: a mod
can be just a `mod.ini` and a `textures` folder. What you paint goes into the map's own ground picture, so a map
painted with your textures opens and looks the same on a computer without your mod. The example mortar mod has
one, `textures\shelled_earth.png`, drawn by the little script `model\make_texture.py`.

## If you come from RESTool

If you already know RESTool and its `OBJ.ini`, `WEAP.ini`, `SFX.ini` and `CNST.ini`, you can keep using them: put
the ones you need into your mod's folder next to `mod.ini`, instead of the tables (or beside them). The game reads
them just as RESTool writes them. A few things are different, because a mod lives next to other mods:

- **Keep only your own.** An Unpack of the whole game holds every record of the game. Delete every record you did not
  change, and in the records you keep, delete the lines you did not change (keep `NVid=`, and in `WEAP.ini` and
  `SFX.ini` the `;-------------------------` line with the number). Everything left in the file counts as yours,
  even a value copied unchanged: if another mod changes it, the two collide and the later one is left out.
- **New things get names, not numbers.** `NVid=my_car`, not `NVid=1206`; a new weapon's record starts with
  `;-------------------------my_gun` and the object takes it with `NWeapon=my_gun`; the same in `LinkVid`, `ChildVid`
  and `SFX`. A number always means one of the game's own (`NVid=258` changes the game's object 258), and an `NVid`
  or a record number the game does not have leaves the mod out. The game gives your names their numbers when it
  starts, so two mods never take the same one.
- **A line with nothing after `=` changes nothing.** A line with values sets all of them: all 17 of `NoFrame` and the
  other per-animation lines, all eight files of `Wave`.
- **WEAP.ini's last names are one place off in Locoland.** From `MaxAmmo` on, RESTool's names do not fit what this
  game does at those places: `MaxAmmo` is how long a thing made from the weapon lives, `Icon` is the shells it
  carries, `EnemyRating` is its icon, `DeadZone` how much enemies want it as a target, and `Period` the dead zone:
  a number with a fraction, which RESTool shows as one big whole number (its four bytes read as one) - 70 px is
  1116471296. It is easier to set in `weapons.tsv`, where `unknown_40` takes it as 70.
  [MODDING-constants.md](MODDING-constants.md) has every name and what it does.

To start from the game's own values in that layout:

```
python tools\res_tool.py restool-unpack "<game folder>\objects.res" my-restool
```

If something is wrong, `logs\mods.txt` names the file, the line and the field, for example
`OBJ.ini:12: MaxHP 'abc': not a number`. The full rules: [dev/mods.md](../dev/mods.md) "RESTool's files".

## One file per object

The tables put one thing in many places: the mortar car's values in one row of `objects.tsv`, its animations in ten
rows of `animations.tsv`, its gun in another row, the gun's weapon in `weapons.tsv`, its place in `palette.tsv`, its
names in six `strings.ini` files - held together only by the name `car` typed again in each. You can write the same
thing as one file instead: `objects\car.json`, with everything about the car in it, its gun included. Tables and
JSON files work side by side, so you can try it on one thing first.

A JSON mod has a `mod.json` where a table mod has its `mod.ini` (a mod has one or the other):

```json
{
  "format": 1,
  "name": "Charybdis Mortar Star",
  "version": "1.0",
  "author": "your name",
  "description": "A mortar car with a gun of its own."
}
```

and its things in folders by kind: `objects\` for object types, `weapons\` and `sounds\` for a weapon or a sound that
stands alone. The file's name is the thing's name: `objects\car.json` is the mod's `car`, as the first column of a
table would say. Here is the example's mortar car, the whole of it:

```json
{
  "format": 1,
  "note": "The mortar car: the game's mortar car (VID 25) carrying a gun of our own.",
  "base": "game:25",
  "name": "mortar-test car",
  "linkNvid": {
    "id": "car_gun",
    "note": "The gun: the game's car mortar (VID 26) with our picture, throwing Charybdis's shell.",
    "base": "game:26",
    "name": "mortar-test car gun",
    "imageFile": "vid/mortar_gun.vid",
    "weaponIndex": {
      "id": "car_gun",
      "base": "game:5",
      "detectRange": 700,
      "reloadTime": 6000,
      "buildTime": 40000
    },
    "animations": {
      "FIGHT": { "sfx": "game:52", "childForward": 17, "childSide": 0, "childZ": 29, "childNvid": "game:342" }
    }
  },
  "palette": { "group": "GroupTrainCombat" },
  "names": { "en": "Charybdis mortar car", "pl": "Wagon z moździerzem Charybdy" }
}
```

Read it from the top:

- `"format": 1` starts every file. It tells the game which way the file is written; a game too old for a file says
  so in `logs\mods.txt` instead of misreading it.
- `"base": "game:25"` starts the car as a copy of the game's mortar car, VID 25 - its size, hit points, speed,
  picture, animations, everything. The lines after it change only what is different. A base can also be one of your
  own things - `"base": "car"` for a second car like this one, in any of your files - or another mod's (`"other:car"`,
  with that mod in `"depends"`). Without a `base` a new thing starts from zeros, as a new row of a table does, and you
  give every value it needs. `"base"` always makes a new thing; to change one of the game's, see `"changes"` below.
- The keys are the tables' column names (`maxHp`, `imageFile`, `childZ`; RESTool's `MaxHP` works too), and the values
  are what the cells hold. Paths are written with `/` (`vid/mortar_gun.vid`): JSON takes `\` for something else.
- A thing of the game is `game:` and its number (`game:342`, Charybdis's shell; `game:52`, its mortar's shot). One of
  your own is its name (`"weaponIndex": "car_gun"`), another mod's `mod:name` - as in the tables.
- **A thing written in place.** Where a field points at a thing - `linkNvid` (what rides on it), `weaponIndex`, an
  animation's `childNvid` (what it throws) or `sfx` (its sound) - you can write that thing right there, in braces.
  Here the car's gun is written inside the car, and the gun's weapon inside the gun. Such a thing is a thing of your
  mod like any other, named by its `"id"`; without one it gets a name from its place (`car.link`, `car.link.weapon`,
  `car.DEATH.child`). Keep the `"id"` once a map uses the thing - maps find things by their names.
- `"animations"` holds the animations by name, each with its fields. With a `base`, an animation you write changes only
  the fields you give (the gun's `FIGHT` keeps VID 26's six frames); `"DEATH": null` takes one away. `null` does the
  same for any field.
- `"palette"` puts it in the editor's palette, as `palette.tsv` would. A thing you write at the top of a file is
  offered in the MODS group if you say nothing, and `"palette": false` hides it. A thing written in place - a gun, a
  wreck, a light's next phase - is hidden unless it has a `"palette"` of its own.
- `"names"` are the names the player sees, by language. A `lang\<language>\strings.ini` still works, so a translator
  can add a language without touching your files - but not for a language your file names already.
- `"note"` is a comment the game skips, and so are `// ...` and `/* ... */`. A comma after the last item is fine
  too. Keys starting with `x-` are yours, for your own tools.

**Say each thing once.** Inside one mod everything about a thing is said in one place: a name is defined by one file
or one table row, a value given once, the palette in the file or in `palette.tsv`, a name in a language in the file or
in that language's `strings.ini`. Said twice, the mod is left out and `logs\mods.txt` names both places, so nothing
wins in silence.

**The order of your things.** The game numbers your new things in the order it reads them: `objects\` by the files'
names (the same on every computer), the things written in a file right after it. `"order": ["mortar", "car"]` in
`mod.json` reads those files first, in that order - it is also their order in the editor's palette. You can leave it
out.

**Changing one of the game's things** is a file with `"changes"` instead of a name of its own:

```json
{ "format": 1, "changes": "game:5", "reloadTime": 2500 }
```

saved as, say, `weapons\faster_mortars.json`: the mortar cars fire twice as often.

**When something is wrong**, the mod is left out whole, as always, and `logs\mods.txt` says the file, the place in it
and what it found: `objects\car.json: linkNvid.weaponIndex.reloadTime 'soon': not a number`, `objects\car.json:9:3: a
comma is missing before this` (line 9, column 3), `objects\car.json: maxhp: no field maxhp in an object type - maxHp?`.
A key the game does not know is a mistake, never skipped in silence, so a typo cannot hide.

**Letting your editor help.** The download has a description of these files for editors in `docs\modding\schema\` (a JSON
schema). Put `"$schema": "../../docs/modding/schema/object.schema.json"` (the path from your file to it) at the top of a file,
and an editor that reads such descriptions - VS Code is one - can complete the keys, offer the names of classes and
flags, show what each field is and mark a key it does not know. (`mod.json` takes `mod.schema.json`, a weapon's file
`weapon.schema.json`.) The game itself skips the `$schema` line.

**From tables to JSON and back.** You don't have to rewrite a mod by hand:

```
python tools\mod_convert.py to-json mods\my-mod my-mod-json
python tools\mod_convert.py to-tables my-mod-json my-mod-tables "<game folder>\objects.res"
```

`to-json` writes every thing of your tables as its own file (a gun used by one car goes inside it), your table
comments as `"note"`, your palette rows and names into the things, and copies the rest of the folder. `to-tables`
does the opposite; it needs the game's `objects.res` only for a thing with a `base`. Both give the game exactly the
same data as before.

Not yet in JSON: the armies' colours (`colours.tsv`), a type's script events (`events.tsv`) and the game's constants
(`constants.tsv`) - keep those files beside your JSON files, they name your things as before. A mod's scripts
(`"scripts"` in `mod.json`) are described in "Your mod's own script" below.

## Switching mods on and off, and when something goes wrong

- **The launcher's Mods box** switches all mods on or off. Beside it are the names of the mods in use.
- **One mod**: add `enabled=0` to its `mod.ini`, or take its folder out of `mods`.
- **The MODS page** (the cog in the main menu) lists every mod: IN USE, OFF or NOT LOADED.
- **`logs\mods.txt`** in the game folder says why a mod was not loaded: a column that does not exist, a value
  that is not a number, a name it does not define, a mod it needs but does not have. A mod with a mistake is
  left out whole, never half applied, so the game keeps working.
- **Something that does nothing.** A few mistakes do not stop a mod but leave a part of it doing nothing - a weapon
  no thing of yours takes (a type takes its weapon by `weaponIndex`), a sound no animation plays, a name in
  `palette.tsv` or `strings.ini` that is none of your things, a number that is not one of the game's. `logs\mods.txt`
  says each in a line under the mod's, with your things named most like it, for example
  `test-plants:glowing_flowers_light_begin: weapons.tsv:2: no type of this mod takes this weapon ...; named like it: glowing_flowers_light_start (weaponIndex 0), ...`.
- **Everything about one thing in one place**:
  `python tools\res_tool.py show mods\my-mod car` prints the car's values, its animations, its weapon, its gun, its
  palette row, names and icon, each with the file and line it comes from.
- **Two mods changing the same value** differently: the later one (folders go in alphabetical order) is left
  out, and `mods.txt` says which value they fought over. If your mod is meant to build on another one, put
  that one's folder name into `requires=`.
- **Maps** you save with mods' things in them remember which mod each thing came from. On a computer without
  that mod, the map still opens - the mod's things are just left out, and `mods.txt` says which ones.

## Ideas that work well today

- **A car carrying something** - a load, a light, the golden gear (the `gear-car` example).
- **A new train car with its own gun** - like the example: a game car's platform, a gun on it, a picture
  rendered in Blender, a shot sound (one of the game's or your own), a price.
- **A rebalance** - ranges, reload times, hit points, build times (prices), shells. One small table each.
- **New guns and defences for map makers** - a gun standing alone for the enemy, with different range and
  power, placed from the editor's palette.
- **Decorations for map makers** - a new look for a building or a rock, with your own picture.
- **Sounds** - new shots and explosions for your own things.

Better to wait with anything that needs new behaviour (see below). A map that uses a mod's cars in its train
arrivals, orders or factory plans works on other computers too when it was saved with this version of the editor:
the script names those cars by their mod, and the game finds their numbers there.

## What a mod cannot do yet

- **Little new behaviour yet.** What a thing does comes from the kind of object it copies (a gun, a car, a
  building) and the game's engine. A mod's own script (above) runs at the level's start and every step, on the maps
  that use the mod; it cannot yet answer the engine's events of its own things (born, hit, destroyed) - for those, only
  the game's own script events of one of its objects, taken over with `events.tsv`.
- **No new working buildings.** A new building looks and fights as you make it, but a second factory or
  repair point of a mod's own is not one to the missions' scripts (not tried yet).
- **Not a map or a campaign.** Maps are shared as maps - the editor exports them, with their own textures
  and the mods they bring along (above).
- **Not music, the menus or the interface's pictures.**
- **A limit on numbers:** 748 new object types for all mods together, and 74 made or own icons.

## What is checked in the game, and what is not

So you know what you can rely on. "Checked" means we tried it in the game; "partly" means some cases were tried;
"not checked" means it follows from the data and the code but nobody has seen it in a game yet. Updated with each
version (this list: v0.2.15-beta.1).

| What | State |
| --- | --- |
| Changing the game's values (ranges, reloads, hit points, speeds, sizes, build times, constants) | checked - both examples, the merge tests |
| New object types copied from the game's (`objects.tsv`), their names in every language | checked |
| Animations and what they throw (`animations.tsv`: frames, children, sounds) | checked for the examples' cars, guns and explosions |
| Weapons of a mod (`weapons.tsv`): a gun that aims and fires | checked - the example's mortar car |
| `lifeTime` of a mod's type (the object ends after it) | checked - it comes from the type's weapon: the `weapons.tsv` row its `weaponIndex` names (a tree with 5000 ms is gone in the level); a row no type names does nothing |
| A part linked on another (`linkNvid`, `linkOffsetX/Y/Z`), up to four deep | checked on cars; on other objects partly |
| Icons: made from the picture or your own PNG; the palette's cell, the factory panel, the arrivals | checked |
| Army colours (`colours.tsv`) and keeping a part's own colours | partly - the gear platform's gear and halo |
| A type taking a game type's script events (`events.tsv`) | checked - the gear platform's blast |
| In a factory: build time and price | checked |
| Ground textures for the editor's Paint tool | checked |
| A map with a mod's objects: saved, exported with its mod, imported (editor or main menu) | checked |
| RESTool's files (`.ini`) as a mod | checked - the merge tests |
| Sounds of your own (WAV) | partly - the game opens the mod's own WAV (test machine); hearing it in play not checked |
| A map's script finding a mod's thing by its name (`GetModVid`) | checked - the number with the mod in use, 0 with the launcher's Mods box off; a thing made by it not yet seen on the screen |
| A mod written as JSON files (`mod.json`, `objects\*.json`) | checked - the example converted to JSON gives the game the same data, icons and palette as its tables; a broken file leaves the mod out with its line, the game starts |
| The JSON schema in an editor (VS Code) | not checked |
| A mod's own script: run on the maps that use the mod, not on others | checked - the example `night-lamps` on two maps and a players' campaign's map (lamps lit at night), the editor's Run the level, the Mods box off, the 20 missions untouched |
| A script that does not compile, a refused call, a foreign include | checked - left out with its line in `mods.txt`, the mod's things loaded, the game goes on |
| A script that loops for ever | checked - stopped after a million steps of work, the map plays on |
| One mod's script building on another's (`<id>::<name>`) | checked - the merge tests and a library mod in the game |
| `optional`, `incompatible`, `requires=x >= 1.2` | checked - the merge tests; in the game the lines of `mods.txt` |
| A part animating in step with its parent (`syncWithParent`) | checked - the example `blinking-post`: four posts, each light with its own lamp, the posts out of step with each other; placed in the editor, after Run the level and after the map was saved and played. Not tried: a parent that is shot or moves, pictures of another frame count or speed |
| An animation that plays once | read in the game's code, not tried: `OPEN`, `CLOSE`, `FIGHT`, `SALUT`, `LOAD`, `UNLOAD`, `WOUND` and `BIRTH` of a thing standing still play once and go back to `STAND` when nothing else is queued for it, the game's own way (a new thing made in play starts with its `BIRTH`); a thing placed on a map starts in `STAND`, which loops, and holding a last frame is **not possible yet** - planned |
| Every thing of a type starting on its first frame | the game's `P_OnePhase` (MODDING-constants.md) |
| A new working building (a factory or repair point of a mod's own) | not checked (see above) |

## A map that brings its mod along

Made a map that needs your mod, a mission with a car of your own? Put the mod into the map's folder, in a
`mods` folder of its own: `maps\mymap\mods\gear-car\`, laid out just as in `mods\`. The game finds it by
itself as it starts, so whoever gets the map gets the car too, with nothing to install. The map editor's
**Export map** packs it along (and any mod the map uses from your `mods\` folder), and **Import map** puts it
back where it belongs.

You don't have to keep that folder tidy by hand. Each time you save, the editor works out which mods the map
really uses - those with an object on the map, those its mission settings name (a factory's list, an arrival,
the car to bring ...) and the mods those need - and names them on the status line and in the SAVED box; if one
of them can't be found as files anywhere, it says so there too. The export packs exactly those, from wherever
the newest copy is, and leaves out a mod lying in the map's folder that nothing on the map uses (it stays in
your folder; the export's message names it). The editor also tells you which mod a thing comes from: the
first row of its panel, the hint under the cursor while you place it or have it selected, and the palette's
line under the icons.

One kind of mod it can't see: a mod that only changes the game's own values (a gun's range, a building's hit
points) and adds nothing of its own leaves no trace on the map. Such a mod is never packed by itself - it
would change every map of whoever imports yours. If your map really needs it, put it into the map's `mods`
folder yourself: a mod there that adds no object type is always kept.

If the same mod is also in `mods\`, or comes with two maps, the game uses one copy only: the one with the
higher `version=` in mod.ini, and the one in `mods\` when both are the same. `logs\mods.txt` says which copy
was left out, so raise the version when you change a mod you share with a map. A mod that comes with a map
stays on even when the launcher's **Mods** box is off, because the map needs it, and the MODS page in the
menu shows it as "with the map ...".

Two things to keep in mind: the mod takes its object numbers as the game starts, whether its map is played
or not, and only what the game reads from a mod travels with a map - tables, texts, scripts, pictures and sounds.
After importing a map with a
mod that is new to your game, the game has to start again before the map opens; IMPORT MAP, in the editor or
on the main menu's custom maps page, offers to do it.

## Your mod's things in a map's script

The game gives your things their numbers when it starts, and they are not the same on every computer, so a map's
script should not have them written in. It can ask for one by its name instead:

```
int light;
light = GetModVid("test-plants:glowing_flowers_light_start");
if(light) CreateSprite(light, x, y, z);
```

`GetModVid` takes the mod's folder name and the thing's name, joined by a colon, and gives the number that thing has
right now - or 0 when the mod is not there, switched off or not loaded, so the `if` keeps the script from making
nothing. Every map's script has it, nothing to declare. A map whose script names your mod this way uses it, as one
with your things placed on it does: the editor's **Export map** packs the mod along.

A number written plainly - `int tile_vid = 1306;` - works only in your own game: another game gives your things other
numbers. The game tells you where your map's script does that: `logs\mods.txt` gets a line for each such number, with
the line of the script and the name that number had when the map was saved. Write those as `GetModVid("mod:name")`, or
keep the number with the name in a comment right after it, `1306/*test-plants:sea_water*/`, which the game puts right
as it opens the script.

### Names at a glance

You write plain names in your own mod; the game adds your mod's folder name itself. So two mods can both have a
`white_flower`: they are `roses:white_flower` and `tulips:white_flower`.

| You mean | In a mod's files (`.json`) | In a script |
| --- | --- | --- |
| your own mod's thing | `"white_flower"` | `GetModVid("white_flower")` in the mod's own script |
| another mod's thing | `"roses:white_flower"`, with `roses` in `depends` | `GetModVid("roses:white_flower")` |
| a thing of the game | `"game:145"` | its number, `145` |

In a map's script always write the mod's name too. A plain name works there only while one mod in use has a thing of
that name; with two of them `GetModVid` gives 0.

## Your mod's own script

Some things need a little behaviour, not just values: lamps that light up at night, plants that glow, a building that
does something every few seconds. For that a mod can carry a script of its own. Put one or more `.lgc` files into a
`scripts` folder of your mod:

```
mods\night-lamps\
  mod.json
  objects\lamp.json  objects\lamp_lit.json
  scripts\lamps.lgc
```

A script is written just like a map's script (the same language as the missions' `.lgc` files): global variables,
`#define`s, functions. Two functions are special, and both are optional:

```
int dark, lit;

MapInit()                        // once, when the level starts to play
{
  dark = GetModVid("lamp");      // your own thing, by its name
  lit = GetModVid("lamp_lit");
}

MapLoop()                        // every step of the game
{
  if (SetDayNightGamma_mode == 2) ReplaceUnit(dark, lit);
}
```

That is the whole of `examples\mods\night-lamps`, give or take a few lines: copy it into `mods`, place a Night lamp
from the editor's Railway group on any map, set the map's time of day to the night, and the lamps light up. The map
itself has no line about the mod in it.

**When it runs.** Your script runs on a map that uses your mod - one with your things placed on it, or whose script
names them - and on no other. It never runs on the game's own missions. `MapInit` runs once, at the first step of
play, after the briefing is closed; `MapLoop` runs at every step of the game's world, and stands still while the Esc
menu or the end screen is up. A step is not a fixed time: for anything timed, use the game's clock as the missions
do - `GetTime()` (milliseconds of the game) or `OneTimeInSecond()`. And keep `MapLoop` light: ask `GetModVid` once in
`MapInit` and keep the number, rather than every step.

**What you can use.** Everything the game gives a map's script - every function of `export.lgc`, the helpers of
`basefunctions.lgc`, the game's own state such as `SetDayNightGamma_mode` - and OpenLocoland's `GetModVid`. You don't
declare anything. `GetModVid("lamp")` with a name of your own mod's things finds yours, even if another mod has a
thing of the same name.

**Your names are yours.** Call your variables and functions whatever you like - `count`, `i`, `Update`. The game
gives every name your script declares your mod's prefix before it joins the scripts, so two mods with a `count`
never meet, and a map's own names never clash with yours. A script split into several files can `#include` its own
files (`#include "helpers.lgc"`); each is joined once, the included one first. Without an include, the files are
joined in the order of their names, or in the order a `"scripts"` list in `mod.json` gives.

**What a mod's script may not do**, and why. A mod's script changes the level, nothing outside it, and it must play
the same on every player's computer (a multiplayer match runs both players' games in step). So these
leave your script out, with a line saying which and where:

- reading what differs from one player to another: the keys and the mouse (`GetKey`, `GetInputX`, `MenuLClick` ...),
  the screen and the view (`ScreenX`, `ToScreenX` ...), files and the registry (`FOpen`, `GetReg` ...), the language
  (`GetString`), music or films playing, the list of mods (`ModCount` ...);
- writing files, saving maps or demos, `Exec`, `Exit`;
- `extern` - everything is there already;
- `#include` of a file that is not one of your own scripts;
- a name of your own beginning with `mod_` or `MOD_` (the game uses those for the mods' prefixes).

**When something is wrong.** A script with a mistake never stops the game. Each script is compiled when the game
loads its first level, again whenever you have changed it, and with each map before the map starts; one that does not
compile is left out - only the script, your things stay - and `logs\mods.txt` says why, with your file and line:

```
night-lamps: scripts\lamps.lgc - MapInit, MapLoop; compiles (344 bytes of code)
my-mod: its script is left out - LOGIC 'my-mod's scripts\a.lgc' line 12: 0 Undeclared identifier 'Foo' (the rest of the mod loads)
maps\flowers\flowers.map: mods' scripts: night-lamps
maps\flowers\flowers.map: mods' scripts started (0.4 s of play)
```

The editor says it too when you save a map: after each mod the map uses, "(its script)" or "(its script left out)".
A script that loops for ever - a `while (1)` that never ends - is stopped after a million steps of work in one step
of the game; `mods.txt` names the mod and the function, that mod's `MapLoop` does not run again on that level, and the
map plays on.

Players are told that mods can contain scripts (and that the game blocks the ways a script is known to reach outside
it - files, the registry, other computers, the engine's own memory - but is no sandbox: a bad mod or map can still make
the game hang or crash, so they should install only what comes from people they trust), and the launcher's list of
mods says "Contains a script" for yours before they switch it on - so say in your mod's description what its script
does.

**Seeing that your script runs.** The quickest check is a line written to the game's log:

```
MapInit()
{
  Log("my-mod: MapInit ran");
}
```

Then, step by step:

1. Put one of your mod's things on a map and save the map, or name one in the map's script. Your script runs only on
   maps that use your mod: on any other map it does nothing. A map saved by a version older than 0.2.14 has no list
   of its mods yet, so save it once in the editor even if your things are on it already.
2. Play the map, or run it from the editor with QUICK TEST (Ctrl+R). While the editor holds a map for editing, no
   script runs. `MapInit` runs once the briefing is closed and play begins.
3. Look in the right file. `Log()` writes to the game's error log of this run, `logs\error<date> <time>.log`, and
   each line is there at once. The game renames that file to `logs\error.log` only when it is closed, so while the game
   runs, `logs\error.log` is still the previous run's file and your line is not in it.

`logs\mods.txt` (and `logs\LocoFix.log`) say what happened to your script on each map:

```
maps\flowers\flowers.map: mods' scripts: my-mod
maps\flowers\flowers.map: mods' scripts started (0.4 s of play) - their Log() lines are in logs\error2026-12-17 01h05m33.log (logs\error.log once the game is closed)
maps\other\other.map: the scripts of my-mod do not run here - the map uses none of their objects (...)
```

and the editor's status line says it too: when you open a map, which mods' scripts run on it, and when you come back
from QUICK TEST, whether they ran.

You don't have to restart the game while you work on a script. Save the `.lgc` file and load the map again (or run
QUICK TEST again): the game sees that your script changed, reads and checks it again, and `mods.txt` says "the scripts
of my-mod changed since they were read - read and checked again" (not in a network match: both games keep the scripts
they compared before it). A new mod, or new things in `objects.tsv`, still need a restart: the game reads the mods'
objects only when it starts.

## Mods that build on other mods

Mods often build on each other: a library of handy script functions that other mods use, a pack of plants that a
garden mod places, a mod that adds to another one's car. You say so in your mod's manifest, the way Factorio's and
RimWorld's mods do it:

```ini
[mod]
name=Garden
version=1.0
requires=plants >= 1.2, glow-lib
optional=weather
incompatible=old-garden
```

or in `mod.json`: `"depends": ["plants >= 1.2", "glow-lib"]`, `"optional": ["weather"]`, `"incompatible": ["old-garden"]`.

- **`requires` / `depends`** - mods yours needs. They are loaded first; your mod may name their things
  (`plants:glow` in a table, `GetModVid("plants:glow")`) and change their values, and its script may use theirs. Without
  one of them your mod is not loaded, and `logs\mods.txt` says which one is missing. `plants >= 1.2` asks for that
  version or a newer one (the `version` of its manifest, compared number by number: 1.10 is newer than 1.9).
- **`optional`** - mods yours can work with but does not need. When one is there it is loaded first; when it is not,
  nothing fails. Your script can ask with `#ifdef MOD_weather` (a mod's id with `-` written `_`), and use its
  functions inside that `#ifdef`.
- **`incompatible`** - mods yours does not work with. If one of them is loaded, yours is not (or the other way round,
  whichever comes later in the order), and `mods.txt` says why.

The order is the same on every computer: mods in alphabetical order of their folders, each after the ones it requires
or can work with. `logs\mods.txt` lists the order the mods were applied in.

**Using another mod's script.** Write its id, two colons and the name: `glow_lib::LightOn(x)`, `plants::count`. (Two
colons, and `_` for each `-` of the id, because a single colon and a minus already mean something in a script.)
Everything another mod declares at the top of its files - functions, global variables, `#define`s - can be used this
way; what is inside its functions cannot. Only mods in your `requires` or `optional` can be named, and a map that uses
your mod gets their scripts along, even when nothing of theirs is placed on it - so a library mod can be just
`mod.ini` and a `scripts` folder. If the mod you build on has a script that is left out, yours is left out with it, and
`mods.txt` says so.

## Sharing your mod

Zip the folder and share it - a player drops the zip into the game's `mods` folder as it is, and the game unpacks
it when it starts (put a `version=` in your mod.ini and raise it with each release: a newer zip replaces an older
folder, an older one never does). Only your own work may be in it: your tables, your pictures, your sounds, your
texts - never one of the game's files, nor a changed copy of one (a mod names the game's files instead, the
player has them already). That keeps mods free to share, as OpenLocoland itself is.
