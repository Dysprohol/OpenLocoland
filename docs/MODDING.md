# Your first mod

This is a walk-through for players who want to change Locoland or add something of their own to it. Mod
support in OpenLocoland is new and still a work in progress: most of what is here was tried in the game (the table
near the end says exactly what was and what was not),
and the end of this page says plainly what a mod cannot do yet. The full technical reference, with every
detail, is [dev/mods.md](dev/mods.md).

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

What a mod adds shows up everywhere the game's own things do: in the map editor's palette, in a factory's panel with its
price, on the state bar, in the train arrivals of the editor, and in the developers' cheat build mode. That mode is
Shift+B with the launcher's Cheat keys on. It shows your vehicles, then your mines, then your units and creatures, in a
box beside the game's list. A mine comes out as the player's, as the list's own `t` makes it.

## What you need

- OpenLocoland installed (the game folder Setup made).
- A text editor that saves plain text as UTF-8 and keeps tab characters (Notepad++, VS Code, or Windows
  Notepad). The tables are columns separated by **tabs**, not spaces.
- To look up the game's own values: the OpenLocoland source from GitHub (the green **Code** button,
  **Download ZIP**) and Python 3. Its `tools\res_tool.py` unpacks the game's data into tables you can read.
  The example mod is in the same download, in `examples\mods\mortar-test`.

## Which game version reads what

Each version of OpenLocoland reads a little more of a mod. This is what an older one does with something it does not
know yet:

| You write | v0.2.15-beta.2 to beta.4 | v0.2.14 and v0.2.15-beta.1 |
| --- | --- | --- |
| a table's column it does not know (`spreadFire` in `objects.tsv`) | leaves the column out with a warning in `logs\mods.txt` and loads the rest | does not load the mod ("no column spreadFire in objects") |
| a key of a thing's JSON file it does not know (`"nightLight": 1`) | leaves the key out with a warning and loads the rest | reads no JSON files: a mod with a `mod.json` and no `mod.ini` is no mod to it |
| a key of `mod.json` it does not know (`"everyMap": true`) | does not load the mod ("no such key in a mod.json") | reads no `mod.json` |
| `"openlocoland": "0.2.15-beta.5"` in `mod.json` | does not load the mod and says the version it needs | reads no `mod.json` |

Every field below that is new since beta.4 ends with the same sentence, which says this for that field.

**The version your mod needs.** Write `"openlocoland"` in `mod.json` when your mod needs a field to be what it is. The
example `twin-gun-car` is a car with two guns and a headlamp. On beta.4 it would have one gun and no lamp, so it asks
for 0.2.15-beta.5. Do not write it when the mod is fine without the field on an older version. A gun car with
`spreadFire` in its `objects.tsv` plays on beta.4 too: its guns all shoot at the nearest thing, and beta.4 says in
`logs\mods.txt` that it left the column out. A test build made after a version already counts as the next one ("One file
per object" below).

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

That is all. Weapon 5 is the mortar car's gun, and `reloadTime` is in milliseconds (the game has 5000). A very quick gun
fires more slowly than its `reloadTime`. A car's gun fires only when the car's picture changes frame (most of the game's
pictures every 71 ms), and not before its `FIGHT` animation has played. When your new car's gun really fires more than a
tenth slower, `logs\mods.txt` says how often it fires.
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
comfortably. [dev/formats.md](dev/formats.md) explains the columns.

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
- Which number is which of the game's units: `lang\unit-names.tsv` of your install lists each one's VID, its name in
  `objects.res` and its name in every language. A spreadsheet opens it, and every install and update writes it anew. The
  names are the editions' own, also where they disagree: the packs name VID 515 differently, and the table shows both.
  That is not a fault of the table.
- A cell that points at something takes a number (one of the game's: `342` is Charybdis's shell), a name (one of yours:
  `car_gun`) or `othermod:name` (one of another mod's, which you then list in `requires=` in your `mod.ini`). A number
  there is 0 or more. Since 0.2.15-beta.5 a number below 0 leaves the mod out ("Limits all mods share"), except in
  `childNvid`, where the game's own animations have such numbers too.
- Give your things names of their own; your mod's name in front helps (`tm_car`, not `car`). Two mods that both have a
  `car` are both loaded and kept apart as `a:car` and `b:car`, with nothing of one mixed into the other. Since
  0.2.15-beta.5 `logs\mods.txt` warns about it (beta.4 says nothing). But a map's script that asks for the name alone
  then finds neither, so a map's script always writes `mod:name` ("Names at a glance" below).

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

**A car that carries ammunition or repairs the train.** The game has one car of each: the ammunition car (45) fills
the guns of its train, and the repair car (85) mends it, lays mines and takes them away. It knows the two by their
numbers, so a copy of one under your own name would be just a wagon. Write `carRole` on your car and it does the job:

```
nvid	name	carRole
shell_wagon	Shell wagon	ammo
workshop	Workshop car	repair
```

or `"carRole": "ammo"` in a JSON file. It is one or the other, never both, and it works only for a car on the rails
(`spriteClass` `B_Engine`). Since 0.2.15-beta.5. v0.2.15-beta.4 leaves the field out with a warning and loads the rest;
v0.2.14 does not load a mod that has it. A few things to know:

- how fast they work is the game's setting for everybody (`AmmoReloadTime` and `RepairSpeed` in `constants.tsv`);
- the mines of a repair car are its own shells. A car without a weapon that holds shells mends the train and takes no
  mines - start from the game's 85 if you want them;
- the enemy's own plans still ask for car 85 by its number: when it decides whether a train has a repair car with it,
  it does not count yours. In a train yours does its job all the same, whoever owns it;
- a map's script can ask what a car is: `GetVid(GetUnitVid(car),VID_ROLE)` gives 45, 85 or 0.

**What your type counts as.** The game's scripts know trains, guns and buildings by their numbers. A thing made with
`"base": "game:20"` counts as the game's 20 by itself (`countsAs`). In a table write `countsAs` yourself (a game's
number); otherwise your type counts as nothing of the game's. `logs\mods.txt` says so for each new thing that can be hit
(a unit, a car, a plane, a balloon, a building, a factory) and has neither, unless it is a part of another thing. A
map's script asks `GetVid(GetUnitVid(unit),VID_BASE)`. It is defined only when a mod in use adds a type or a role, so
write it under `#ifdef VID_BASE`. The answer is the game's number, the role for a car with `carRole`, or 0. A copy of 45
or 85 without `carRole` counts as 0, since the game does not treat it as that car.

What that changes in a game: the mission counts your units as the game's. An enemy that has only your train is not
beaten until the train is, and a player with only your train has not lost. Your type gets the hit points of the type it
counts as on easy and hard, and a row and points in the end table. A car that counts as nothing still counts as a side's
unit; anything else that counts as nothing is left out of these lists, as before. The lists have room for some 60 to 80
new types each (all mods in use together); `logs\mods.txt` names a type left out when one is full. The limit of hit
points (`maxHp`) is 8191. Above it, the game's rescale to easy's double hit points runs past its numbers, and the map's
objects of that type are destroyed at the start. A new type above it keeps its own hit points on every difficulty
(`logs\mods.txt` names it as left out of that list). A game's own type you change must stay at 8191 or less
(`logs\mods.txt` says so when it does not).

The editor's arrivals (THE PLAYER HAS NO TRAIN and the like) and the reinforcement of a new map count your locomotive
made from 5 or 10 as the player's train. On a map made with an earlier version they do so once you save it again in the
editor. The game's own missions, and maps whose script counts the locomotives by number, do not: a line such as
`if( (GetVid(5,VID_COUNT0)+GetVid(10,VID_COUNT0))==0 && ... )` sees only the game's locomotives. In your map's script
write it as `if( (ArmyVidBase(5,0)+ArmyVidBase(10,0))==0 && ... )`. That is the same count plus the new types made from
5 and 10 (0 is the player's army). On a game older than v0.2.15-beta.5 the script does not compile, so keep the old line
for maps meant for those. "Destroy all of" a type and a car to bring still count that one type only.

**More guns on one car.** The thing on `linkNvid` is the car's gun; the game knows only that one. For more, write
`nextGun` on the car, and on that gun the next `nextGun`, up to eight:

```
{ "format": 1, "base": "game:20",
  "nextGun": { "id": "left_gun", "base": "game:21", "gunRight": -12, "gunAhead": 8, "gunUp": 14, "gunFacing": -90, "gunArc": 80,
               "nextGun": { "id": "right_gun", "base": "game:21", "gunRight": 12, "gunAhead": 8, "gunUp": 14, "gunFacing": 90, "gunArc": 80 } } }
```

- `gunRight`, `gunAhead`, `gunUp` say where the gun sits, in pixels from the middle of the car. `gunFacing` is the way it
  looks when it has nothing to do (degrees from the car's front: 90 is its right side), `gunArc` how far it turns to
  either side of that. Leave `gunArc` out for a gun that turns all round;
- each gun has its own weapon and its own picture, finds its own targets and fires by itself. When you order the train to
  attack something, every gun that reaches it joins in;
- they all shoot from the car's one store of shells. For a light fast gun write `shotsPerShell` (up to 64), or it leaves
  nothing for the big one. The store is the size of the first gun's `ammo`;
- the enemy's shots hurt the car's first gun, then the car. The other guns are not hit and go with the car.
- they wear the army's colours as the first gun does (`colours.tsv` works for them too).

`nextGun`, `gunAhead`, `gunRight`, `gunUp`, `gunFacing`, `gunArc` and `shotsPerShell`: Since 0.2.15-beta.5.
v0.2.15-beta.4 leaves the field out with a warning and loads the rest; v0.2.14 does not load a mod that has it.

**Three ways of saying where.** A place on a thing has three names, by what sits there. The first two are the game's own
fields, kept as the game's data has them; the third is OpenLocoland's:

| What sits there | Written on | Forward | To the side | Up |
| --- | --- | --- | --- | --- |
| the thing linked on it (`linkNvid`) | the thing that carries it | `linkOffsetX` | `linkOffsetY` | `linkOffsetZ` |
| what an animation throws (`childNvid`) | that animation | `childForward` | `childSide` | `childZ` |
| a gun of `nextGun` | the gun | `gunAhead` | `gunRight` | `gunUp` |

**Guns that share out their targets.** A gun shoots at what is nearest to it, so the guns of one train often shoot at
the same thing. Write `"spreadFire": 1` on the gun (the thing on `linkNvid`, or one named by `nextGun`): it takes a
target no other gun of its train is shooting at, while there is one in its reach. With nothing else in reach it helps
the others, and what it shoots at it keeps until that is gone. When you order the train to attack something, all its
guns fire at that. Since 0.2.15-beta.5. v0.2.15-beta.4 leaves the field out with a warning and loads the rest; v0.2.14
does not load a mod that has it.

**A train that rams.** A train with strong guns often destroys the target before it can ram it, and stops. Write
`"ramHoldFire": 1` on one of its cars, the engine for example: on the order to ram, its guns leave that train alone
until the two meet. Since 0.2.15-beta.5. v0.2.15-beta.4 leaves the field out with a warning and loads the rest; v0.2.14
does not load a mod that has it.

**Guns that need no shells.** `"freeShots": 1` on a gun of `nextGun`: it takes nothing from the car's store and fires
with the store empty too. It is meant for the crew's rifles. Since 0.2.15-beta.5. v0.2.15-beta.4 leaves the field out
with a warning and loads the rest; v0.2.14 does not load a mod that has it.

**Guns that take only fliers and high things.** A weapon's `kind` knows only what sort a target is, and the guns on a
fort's wall are `U_Unit` like a train or a robot. Take an anti-aircraft gun that should also fire at the guns on gates,
mines and citadels, but at nothing on the ground. It writes `"minTargetHeight": 55` on the thing that fires: the gun on
`linkNvid`, a gun of `nextGun`, or a tower of yours that fires itself. It takes a target that is no flier only when it
stands at least that many px above the ground under it. It never takes a train's car or what rides on one, on a bridge
or over water too. It takes fliers (`U_Avia`) as always. It only narrows what `kind` lets through, so give the weapon
`U_Unit|U_Avia`. An order works the same: told to attack a ground thing, the train goes, and such a gun does not fire at
it, as with a target of another kind. The height is measured above the ground under the target, so hills and valleys
change nothing. A robot on a hill is still 0 px up, a fort's gun in a valley still about 90, wherever the gun that fires
stands. The ground is the map's heights, so over a lake or a river a height is measured from its bed, not from the
water. In mission 6 the water lies 17 px over the bed, and Charybdis's mortar stands 79 px over the bed. How high the
game's things stand above the ground under them (measured in the missions):

| What | px above the ground |
| --- | --- |
| a fort's or gate's gun (115) | 85-99 |
| a citadel's gun (117) | 112-114 |
| a gun on a mine or a fort (110) | 89-94; 69-70 on a fort on a ridge (its picture raises the ground there) |
| the pirates' machine-gun tower's gun (140) | 67-76 |
| Charybdis's guns (258, 260) | 60-79 (over the lake's bed; 43-62 over its water) |
| a train | 3-7; 35-76 over water or a bridge - never taken |
| robots | 0; the golem 3 |
| buildings | -16 to 0 |
| fliers | always taken |

The number is yours to choose, and no number takes a fort on a ridge while leaving the machine-gun tower and Charybdis
out. With 55 all of them are targets, with 80 the forts, mines and citadels but not a fort on a ridge, with 100 only the
citadels' guns. Since 0.2.15-beta.5. v0.2.15-beta.4 leaves the field out with a warning and loads the rest, so there
such a gun fires at everything its `kind` allows; v0.2.14 does not load a mod that has it.

**Lamps that light the night.** By night the game darkens the ground, and its own lights nearly vanish with it. Write
`"nightLight": 1` or `"nightLight": 2` (a JSON file's `true` is read as 1, `false` as no field):

- 1 on a light (a type whose picture is a colour box, `"kind": "color"` in its `vid.json`): it gives the ground, the track
  and what stands in it back what the night took, in the light's own colour. White brings the day back in the middle, a
  dim warm colour (0x7a6a44 for example) makes a soft lamp. By day nothing of it is drawn; it comes on with the street lamps;
- 2 on a light: by day it is the game's ordinary light, and as the map darkens it gives back what the night took. Use
  it for a floodlight or a headlamp that is on all day;
- 1 on a picture: it is drawn only while the street lamps are lit, its shadow too. Use it for a lamp's lit glass, laid
  over the car's own picture. 2 on a picture: always drawn.

Two lights over each other multiply, so set them side by side. For another value than 1 or 2, `logs\mods.txt` names it,
and the thing is drawn as without the field. On a rainy day the map is a little dark, so a 2 gives a little back there.
A part of `nextGun` without a weapon turns with its car, so a headlamp is such a part, with the light some way ahead of
it (`gunAhead`), as in the example `examples\mods\twin-gun-car`. Since 0.2.15-beta.5. v0.2.15-beta.4 leaves the field
out with a warning and loads the rest; v0.2.14 does not load a mod that has it.

**A lamp like the game's, a tree with a light** (the example `examples\mods\night-lights`). A light of the game only
brightens what lies under it, and by night the ground under it is dark: the template's night leaves about an eighth of
the red, a third of the green and three fifths of the blue. A plain light's pool by night is then about twice that dark
ground, dim and green whatever the light's colour. A red light has next to no red under it to double, so it is gone. The
game's own lit lamp (158) has no brighter pool than that. It looks lit because its post is drawn in its own colours
(`P_Gamma`, which the night does not darken) and carries the star of VID 583. A lamp of yours the same way:

```json
{
  "format": 1,
  "base": "game:151",
  "flags": "P_Gamma",
  "linkNvid": { "id": "lamp_star", "base": "game:583" }
}
```

The post (151, or a picture of your own) is drawn in its own colours. Its part, written in place, is a copy of the star
(583), which brings the game's white pool (310) and the offsets that put it back on the ground. For a pool of your
colour by night, give the star a light of yours:
`"linkNvid": { "base": "game:555", "imageFile": "vid/my_light.vid", "animations": { "STAND": { "frames": 1 } }, "nightLight": 1 }`
inside the star's braces. With `nightLight` it is there by night only; without it, it is there by day too, and dim by
night. A picture of your own needs as many frames as the animations of the type it copies ask for (555 asks for 5). Say
how many it has, as `"animations": { "STAND": { "frames": 1 } }` here for a picture of one frame. Otherwise the game
writes "Missing noCadr for noAnimCadr and noDir" into `error.log` and shows the first frame.

- The star shines by day too. The game shows its dark lamp (157) by day and swaps it for the lit one at dusk from its
  script. The example `night-lamps` does that for a mod (two types and a script of a few lines). `"nightLight": 1` on
  the star hides it by day as well.
- A part written in place starts from zeros. Without a `base` or a picture (`imageFile`) the game makes no object of
  it, and what it links is never made either, by day too. `logs\mods.txt` says so.
- `P_Gamma` on a tree makes the whole tree shine by night. For a tree, hang the lights on the tree itself, two of them:
  one plain for the day and the evening, one with `nightLight` for the night:

```json
{
  "format": 1,
  "base": "game:125",
  "linkNvid": {
    "id": "tree_light", "base": "game:555", "imageFile": "vid/tree_light.vid",
    "animations": { "STAND": { "frames": 1 } }, "sizeX": 128, "sizeY": 128,
    "linkNvid": { "id": "tree_light_night", "base": "game:555", "imageFile": "vid/tree_light.vid",
                  "animations": { "STAND": { "frames": 1 } }, "sizeX": 128, "sizeY": 128, "nightLight": 1 }
  }
}
```

- A light with `nightLight` makes everything in its pool as bright as by day, also what the night never darkened. A
  post or a glow in its own colours standing in it is burnt to white by night. Keep such things out of the pool.
- Use few `nightLight` lights. By night each is drawn two to four times over (more for a light without `P_DblLight` and
  for a light colour close to white), and each time costs about as much as a whole plain light. Measured on a laptop
  with 50 such lights on one screen by night: about 8 ms a frame more with `P_DblLight`, about 14 ms without. The game's
  own frame there is about 17 ms. By day they cost nothing.

**A damaged look.** `"damagedPicture": "my_car_damaged"` on a thing that can be hit: while it has half its life or less,
it is drawn with that type's picture, and mending it brings the whole one back. That type is an ordinary one of your mod
that you never place. Its picture has to be of the same kind, with as many frames. Since 0.2.15-beta.5. v0.2.15-beta.4
leaves the field out with a warning and loads the rest; v0.2.14 does not load a mod that has it.

**When its bars are drawn.** A unit shows its health bar (and its ammunition bar) while you hold the key I, and when your
cursor is on it. The game decides by the kind of thing: a robot that does not fight shows them only under the cursor,
the creatures never. A thing of your mod made from a fighting robot shows them with I like any unit, so a crowd of
walking monsters fills the screen with bars. Write `bars` on the type to say it yourself: `"bars": "always"` - with I
and under the cursor (a boss; also on a creature or a robot that does not fight); `"bars": "cursor"` - only when the
cursor is on it; `"bars": "never"` - not at all. In a table it is the column `bars` with the same words. Without it the
game decides as before. It changes only what you see, not the play (a network match too), and an enemy's hidden mine
stays hidden even with `always`. Since 0.2.15-beta.5. v0.2.15-beta.4 leaves the
field out with a warning and loads the rest; v0.2.14 does not load a mod that has it.

**More or less damage to some targets.** For a gun that is strong against robots and weak against buildings, write
`damageVs` on what explodes: its shell, its rocket (the type its `FIGHT` animation throws), or a thing whose own death
hurts what stands around it:

```json
"damageVs": { "class:B_Unit": 1.5, "game:104": 0.25, "tank": 2 }
```

Each target is a class (`class:B_Unit`, `class:B_Building`, `class:B_Engine` ... as in `spriteClass`), one of the game's
types (`game:104`), or a type of your mod by its name (`tank`, or `othermod:tank` of a mod you depend on). Each number
is 0 to 100, with three decimals at most. A thing hit takes the number of its own type first, then of the game's type
your type counts as (`countsAs`, made from a `base`), then of its class; anything else takes the damage as it is. In a
table the cell says it so: `class:B_Unit x1.5, game:104 x0.25, tank x2`. On one of the game's shells:
`{"format": 1, "changes": "game:307", "damageVs": {...}}`. Damage is counted in whole points, and what a hit leaves over
is kept for the next one: 1.5 on a shell of 1 does 1, then 2, then 1 ...; 0.25 on 10 does 2, 3, 2, 3. Ramming, the
script's `ACT_DAMAGE`, lava and water do not take it. In a network match both players need the same numbers; otherwise
the match is refused, as for any difference in the mods. Since 0.2.15-beta.5. v0.2.15-beta.4 leaves the field out with a
warning and loads the rest; v0.2.14 does not load a mod that has it.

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

A car can also have a price of its own, whatever its time: the column `price` in `objects.tsv` (or `"price": 999` in its
JSON file). A car with `price` 999 and a `buildTime` of 180000 costs 999 and is ready in about three and a half minutes,
because a factory needs 1.2 seconds for each second of `buildTime`. Leave the cell empty and the price is the build
time, as before. The price is given to the car, not to its gun, and it works for a car of the game too. Since
0.2.15-beta.5. v0.2.15-beta.4 leaves the field out with a warning and loads the rest; v0.2.14 does not load a mod that
has it.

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

**A picture.** Put your `.vid` into your mod's `vid\` folder and name it in `imageFile` (`vid\mortar_gun.vid`): a file
in the mod's folder wins over the game folder. A file's path stays inside the mod's folder or the game's. A path is
refused when it has a `..` part, a `:`, a `\` or `/` at its start, a part ending in a dot or a space, or a device's name
(CON, NUL, COM1 ...). That goes for `imageFile` and for a sound's `file1` ... `file8`. The mod is then not loaded
(`logs\mods.txt` says which cell). The game's pictures are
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

Change the model in the script (or the `.blend` beside it) and render again. [dev/mods.md](dev/mods.md)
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

**The shadow points of a tall object** (a mast, a tower, a tall tree), if your tool writes them itself. The game
draws the shadow as a volume from the outline the points make, so they have to be that outline:

- Go round the object's outline as it stands on the screen, sparse and in order: up the left side, over the back
  half of the top, down the right side, then round the front half of the foot.
- Each point is (x, row in the picture + z, z). The second value is the place on the ground under the point, so all
  the points of one vertical edge share it.
- Points on every pixel of the outline, or rings of points at a few heights, cast a thin line or floating blobs.
  About 20 to 25 points are enough for a mast.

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

**How high it stands.** `altitude` is a height the game uses only for what flies, moves or bobs: the flight height of a
plane or a balloon, the highest step a moving unit climbs, how far a bobbing thing (`P_Wave`) swings. For a thing that
stands still (a firefly over the grass, a lamp on a pole, a bridge of yours) the game itself reads nothing of it, so it
stands at the height the map gives it. The map editor places such a thing of a mod `altitude` above the ground. With
ONTO TRACK it is above the rails' line. The editor's HEIGHT and RANDOM HEIGHT come on top, and the status line says so.
FIXED LEVEL puts it at the level chosen. This is only for new placing: a map saved keeps its heights, a drag or a paste
keeps the object's own, and the game's own things stay where they were.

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

**A colour of its own.** A type of yours can have one colour in every army. Write `"colour": "dark stone"`, or `ash`,
`sand`, `rust`, `moss`: the names of the editor's KIND'S COLOUR row. Each is worked out from that picture's own colours,
so "dark stone" makes a stone statue of any picture. Or write three levels of red, green and blue from -127 (darkest) to
127, `"colour": {"red": -40, "green": -40, "blue": -40}`. In a table the `colour` column takes the same, `dark stone` or
`-40 -40 -40`. A statue is a type of class OBJECT with a picture of the game's (a car's, say) and a colour. Its picture
is loaded apart for it (the same file, a copy in memory), so the game's cars keep theirs. A picture of your own is
loaded apart too, one copy for each colour. `logs\mods.txt` says it for each coloured type, with the copy's size when
the copy counts against the 32 MB: every copy of a game's picture, and of your own picture every copy after its first.
Where the colour is left out, with a warning:
- on a unit, a car, a gun or a part linked on one (they wear the armies' colours), unless `colours.tsv` says `own` for
  it;
- on a game's own type (`"changes": "game:151"`): make a type of your own from it (`"base": "game:151"`);
- past 256 colours of one picture, all mods together, or past the 32 MB the copies may take (below, "Limits"): that
  type keeps its picture's colours.

A type of your own picture that `colours.tsv` gives a game VID's number (`statue 5`) wears that VID's army colours in
play, not its `colour`. `mods.txt` warns; write `own` for it instead.

A value that is no colour (`"red"`, a level of 200) does not load the mod. A map can still colour your type its own way,
on that map only: with the editor's KIND'S COLOUR row, whose first choice then says MOD'S, or with the map's script. The
editor's palette shows your type in its `colour`. A type that is a car of the Vehicles groups shows its grey icon there,
as the game's cars do, and a type with no `colour` shows the picture's own colours. A kind a map colours keeps its own
colours there. Before beta.5 the game leaves `colour` out with a warning and loads the rest.

**A sound.** The easiest is one of the game's own, by its number: the example's car gun fires with the sound
of Charybdis's big mortar (52) - its `FIGHT` row in `animations.tsv` has `52` in the `sfx` column, where the
game's mortar car has its own shot (9). Look the numbers up in the unpacked `sounds.tsv`.

A sound of your own is a WAV in your mod's `wav\` folder (22050 Hz, 16 bit, mono, like the game's; `logs\mods.txt`
says when a file is another kind, "44100 Hz, 16 bit, stereo", or no WAV at all), named in your `sounds.tsv`:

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
`OBJ.ini:12: MaxHP 'abc': not a number`. The full rules: [dev/mods.md](dev/mods.md) "RESTool's files".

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

(`"openlocoland": "0.2.15-beta.2"` says the oldest OpenLocoland your mod works with; an older game leaves the mod out
and says why. A test version is older than the release it leads to: a mod for `0.2.15-beta.2` loads on 0.2.15-beta.2,
beta.3 and 0.2.15, and a mod for `0.2.15` does not load on a beta of it. A test build made after beta.4 already counts
as beta.5.)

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
      "FIGHT": { "sfx": "game:52", "childForward": 0, "childSide": 17, "childZ": 29, "childNvid": "game:342" }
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
- A switch (`syncWithParent`, `ramHoldFire`, `freeShots`, `nightLight`, `spreadFire`) takes `true` and `false` besides
  `1` and `0`, and the game gets the same from both. true / false work since 0.2.15-beta.5. Write 1 / 0 if the mod must
  also load on beta.4, which leaves a mod with `"syncWithParent": true` out whole. The other four it does not know, and
  it leaves them out with a warning whatever their value.
- **A thing written in place.** Where a field points at a thing, you can write that thing right there, in braces:
  `linkNvid` (what rides on it), `weaponIndex`, an animation's `childNvid` (what it throws) or `sfx` (its sound). Here
  the car's gun is written inside the car, and the gun's weapon inside the gun. Such a thing is a thing of your mod like
  any other, named by its `"id"`; without one it gets a name from its place (`car.link`, `car.link.weapon`,
  `car.DEATH.child`). Keep the `"id"` once a map uses the thing, since maps find things by their names. It starts from
  zeros, as a new thing does: give it a `base` or a picture (`imageFile`). A thing with no picture is never made in the
  game, and neither is what it links (`logs\mods.txt` warns).
- `"animations"` holds the animations by name, each with its fields. With a `base`, an animation you write changes only
  the fields you give (the gun's `FIGHT` keeps VID 26's six frames); `"DEATH": null` takes one away. `null` does the
  same for any field. The shell starts at the barrel's mouth, 17 px ahead. Here `childSide` is ahead and `childForward`
  aside: the names read the other way round.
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
and what it found: `objects\car.json: linkNvid.weaponIndex.reloadTime 'soon': not a number`,
`objects\car.json:9:3: a comma is missing before this` (line 9, column 3). A key the game does not know is the one
exception. The mod loads without it, but never in silence:
`warning: my-mod: objects\car.json: maxhp: no field maxhp in an object type - maxHp? - left out`. So a typo cannot hide,
and a mod made for a newer game still plays on an older one ("Which game version reads what" above).

**Letting your editor help.** The download has a description of these files for editors in `docs\schema\` (a JSON
schema). Put `"$schema": "../../docs/schema/object.schema.json"` (the path from your file to it) at the top of a file,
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
- **The MODS page** (the cog in the main menu) lists every mod: IN USE, OFF or NOT LOADED. A name longer than 25 letters
  is cut there with "..." (the launcher's mods window shows it whole).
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
- **Two mods with things of the same name** (both add a `car`): both are loaded and both cars are in the game, `a:car`
  and `b:car`. Your mod's own script still finds its own `car`: a `GetModVid("car")` written so in your script is made
  `GetModVid("a:car")` as the game joins it (a name put together while the script runs is not). A map's script asking
  for `GetModVid("car")` without the mod's name gets 0, so write `GetModVid("a:car")`. Since 0.2.15-beta.5 `mods.txt`
  has a warning naming both mods and the names, and the launcher's Mods line says "same names in two mods" (beta.4 loads
  them the same and says nothing). Give your things names of their own.
- **Maps** you save with mods' things in them remember which mod each thing came from. On a computer without
  that mod, the map still opens - the mod's things are just left out, and `mods.txt` says which ones.
- **Icons or shadows that look old** after you changed a picture: delete the folder `mods\.merged` - the next start
  makes everything in it again.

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
  A menu page you put in as a file, such as `maps\menu41.txt`, is still read before the same page in
  `maps\menu.txt`; the next update moves its text into `maps\menu.txt` in its place.
- **A limit on numbers:** 748 new object types for all mods together, and 74 made or own icons. Only what the editor's
  palette offers takes an icon; a car's guns, its damaged look and its wreck show the car's. A car left out of the
  palette that a factory still builds (a map's build list made before, or a script's) shows the icon of the car that
  leads to it, or else its base's. Give it a palette row for an icon of its own. All the limits are in the next section.

## Limits all mods share

Most limits are not per mod: all the mods a player has switched on share them, in the order they are applied (the
order `logs\mods.txt` lists). So your mod can be fine on its own and still run into one beside other mods. What
each one is, what you see when it runs out, and what to do:

| Limit | Value | What you see when it runs out | What to do |
|---|---|---|---|
| New object types (numbers) | 748 for all mods together (numbers 1300-2047) | `mods.txt` says at every start "object numbers: n of 748 taken", and how many of them mods not in use hold; past nine tenths the launcher's window of the mods says it too. When none is left, a mod that adds a new type is not loaded: "no free object number for my-mod:car (the numbers 1300-2047 are all taken)". A number once given to a type is kept for it, also after its mod is gone - so maps saved with it find its objects again | Fewer types: a car's guns, damaged look and wreck are types too. Players: take away the mods you no longer use (their numbers stay held for now) |
| Icon places | 74 for all mods together | `mods.txt`: "icon places: 74 of 74 taken - my-mod:car keeps its weapon's icon", a line under each mod "icons: 4 of its 7 offered types", and the launcher's window on that mod's row. Such a type shows its gun's icon (often the game's platform) on the state bar and in the factories; in the editor's palette it still has a cell of its own ("palette icon n: ... (no icon place left)") | Only what the palette offers takes a place; keep the types you offer few. The mods applied first get the places |
| A car's length (its weapon's `length`) | none set; tried up to 150 px (the game's cars are 48, a rail piece 35-51) | Since 0.2.15-beta.5 a car of 94, 81 or 150 px plays at a junction too (beta.4 could end the game there: F88). A car longer than three rail pieces (about 105 px) may jump once at the level's start (`zm-error` in error.log), and on a curve its rear end goes on straight past the next rail point | Keep a car under about 105 px for curves |
| A number in a cell that names a thing (`weaponIndex`, `linkNvid`, `nextGun`, `damagedPicture`, an animation's `sfx`) | 0 to 2147483647 | The mod is not loaded: "objects.tsv:2: damagedPicture '-1': -1 names no object (a number is 0 to 2147483647)". Before 0.2.15-beta.5 such a number was taken, and the game could crash where it read it. An animation's `childNvid` is not checked so: the game's own animations have numbers below 0 there | The game's number, or the thing's name; for no damaged look, no link or no gun leave the cell out |
| Guns on one car (`nextGun`) | 8 more guns a car | The guns line of the car in `mods.txt` lists the eight and says "the list ends at eight - my-mod:g9 is left out"; the ninth gets no place on the car | At most eight in a car's chain |
| The pictures loaded apart for the mods' colours (`colour`) | 32 MB for all mods together (one copy for each picture and colour: every copy of a game's picture counts, and of a picture of your own every copy after its first); 256 colours of one picture for all mods together | `mods.txt` at every start with a colour: "coloured pictures: n MB of 32 (...; 256 colours of one picture at most)"; past either a warning names the type and the picture (and the limit and the sum) - that type keeps its picture's colours, the mod stays loaded | Fewer colours of one picture, or of large ones |
| Sounds: files of one sound (`Wave`) | 8 | The mod is not loaded: "SFX.ini:2: Wave has at most 8 files, not 9" | Eight files at most |
| Ground textures of all mods | 64 pictures, 4 million pixels | `LocoFix.log` and `mods.txt` "left out: the mods before it took the 64 pictures"; the Paint tool's row shows LEFT OUT | Fewer or smaller pictures |
| Ground textures of one mod | 16 pictures, a million pixels | the same, "more than 16 pictures of one mod" | as above |
| The code of a map's scripts | 1,048,576 bytes for the map's own script and all the mods' scripts on it | the mods' scripts are tried one by one, and the one that does not fit is left out on that map: "my-mod's script is left out on this map - with it the map's script does not compile: ... 1048576 bytes of code at most" | A smaller script |
| A script's work in one step | a million jumps back and calls, for all the mods' scripts together | the mod running when the count passes it is stopped on that level and named in `mods.txt`; a busy mod before it counts too (above: "When something is wrong") | Do the work over several steps |
| A network match: scripts compared | the first 400 scripts a map's level includes | more than that: `LocoFix.log`, the MULTIPLAYER page and the match's chat say the rest are not compared, so a difference there is not seen (the mods' own joined scripts are always compared) | - |
| Zips | 100 MB a zip, 200 MB unpacked, 64 MB a file, 4000 files | the launcher's Zips and `mods.txt` say which | Split the mod |
| Mission lists (army, score, difficulty) | about 95 entries each; room for 79, 76, 63 and 67 new types | `mods.txt` "n new type(s) left out of the game's list of ..." and the script log "NO ROOM in:"; in a mission an enemy holding only such a type counts as beaten | - |
| The editor's factory list and a factory's list in play; the strip of a train in the game | pages: two rows of 9 cells in the editor (a held [+ CAR] too), 20 cells in play; the train's strip: no pages | A longer list shows one page at a time and says which part above it ("1-18 OF 32"). The arrows, or the mouse wheel over the cells, turn the pages; in play F1-F12, `[` and `]` build their units on any page. The strip of a long train in the game grows up the screen | - |

`logs\mods.txt` is rewritten at every start with mods, so it always says how full each one is now.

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
| A car with a role (`carRole`) | checked - a test mod's ammunition car fills the guns of its train, its repair car mends it, lays a mine and takes an enemy's away; the same cars without the field do nothing of it. Not tried: a network match with them |
| More guns on one car (`nextGun`) | checked - an engine with a cab gun and a turret on each side: each fires at its own side, they stay when the first gun is shot off, go with the car, wear the army's colours. Not tried: more than three guns, a network match |
| A train that holds its fire at the train it rams (`ramHoldFire`) | checked - against a tank wagon and an enemy's train of five cars |
| Lamps that light the night (`nightLight`) | checked - an engine's headlamps with two pools of light ahead and a glow at each car, by night, in the evening and by day. Not tried: over water, in snow or rain |
| A lamp like the game's, a tree with a light (the example `night-lights`) | checked - in play and in the editor, by day, in the evening and by night: the lamp as the game's lit 158, the tree's pool by day and by night without the tree shining, the beacon's red light by night only; a picture with `nightLight` drawn mirrored (Ctrl+M) by night only. Not tried: a network match |
| A damaged look (`damagedPicture`) | checked - cars and their guns at half life, by day and by night. Not tried: buildings and tanks |
| A gun that needs no shells (`freeShots`) | checked - rifles on a car that has no gun and no shells |
| Guns that share out their targets (`spreadFire`) | checked - four gun cars of one train against eight robots: four different targets at once instead of two; on an order all four at the ordered one; two guns on one car. Not tried: a network match |
| Guns that take only fliers and high things (`minTargetHeight`) | checked - a car's gun, an extra gun and a tower with 55 and with 100 against trains, robots, a gun on the ground, the forts', mines' and citadel's guns, the pirates' machine-gun tower, Charybdis and zeppelins (the table in docs/dev/changes.md, 601); an order at a ground thing as at one of another kind; measured above the ground under the target, so hills and valleys change nothing (a gun low and the targets on a hill 160 px up, and the other way: the same targets taken; robots standing on slopes 0 px up); a network match. Not tried: Charybdis's eye and a detonator (measured, not played) |
| An animation that plays once | read in the game's code, not tried: `OPEN`, `CLOSE`, `FIGHT`, `SALUT`, `LOAD`, `UNLOAD`, `WOUND` and `BIRTH` of a thing standing still play once and go back to `STAND` when nothing else is queued for it, the game's own way (a new thing made in play starts with its `BIRTH`); a thing placed on a map starts in `STAND`, which loops, and holding a last frame is **not possible yet** - planned |
| Every thing of a type starting on its first frame | the game's `P_OnePhase` (MODDING-constants.md) |
| A new working building (a factory or repair point of a mod's own) | not checked (see above) |
| A map's script firing at a point (`ACT_COOR_ATTACK`, "Firing at a point of the map") | checked - a mortar train (locomotive, gun car, gun), a cannon train, a rocket car, the computer's army, out of range, repeated, a gun busy with an enemy, a snowdrift on the point, on flat ground and on hills, the example; a flamethrower, a car with a gun ordered out of range and a real network match not tried |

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

A number written plainly (`int tile_vid = 1306;`) works only in your own game, because another game gives your things
other numbers. The game tells you where your map's script does that: `logs\mods.txt` gets a line for each such number,
with the line of the script and the name that number had when the map was saved. Write those as `GetModVid("mod:name")`,
or keep the number with the name in a comment right after it, `1306/*test-plants:sea_water*/`, which the game puts right
as it opens the script. The editor can do the second for you. When you save a map whose script writes such numbers, it
asks whether to write them by name. It changes only the numbers the map's list of mods names (the types placed on the
map, as numbered when it was last saved). A number of a type only the script makes stays as it is, and stays in
`logs\mods.txt`. When such a map is opened in a game that numbers the mods differently, the status line also says which
type the first number was meant to be.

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

### A thing with a part, in a script

`Action(thing, ACT_GET_LINK)` gives the part linked on a thing (its `linkNvid`: a light, a gun). Hiding and showing the
thing (`ACT_SET_INVISIBLE`) hides and shows its parts with it. A change of type (`ACT_CHANGE_VID`) takes the old parts
away and makes the new type's part as a new thing, hidden if the thing is hidden and facing the thing's direction, as
when the thing is made. So ask for the part again after the change has run. A part asked for before the change is gone
after it, and an order queued for it with `AddCommand` reaches nothing. `ACT_CHANGE_DIRECTION` on the thing turns a part
that turns by itself only if the part's own code does (a gun). A light keeps the direction it has, and a direction your
script gives the part stays. The other acts are in [A script's actions, at a glance](#a-scripts-actions-at-a-glance).

## Firing at a point of the map

A map's script can make a gun fire at a fixed point of the ground: the same spot every time, whether anything stands
there or not. It is the order the player gives with Shift and the right button on the ground:

```
Action(unit, ACT_COOR_ATTACK, x, y);     // ACT_COOR_ATTACK is 37, in maps\script\export.lgc
```

**x, y** are a point **as the screen shows it**: a spot of the ground at x, y with the ground's height h there is drawn
at x, y - h, and that is what the order takes. For a point of the map's ground write `x, y - GetGroundZ(x, y)`; for
where an object stands, `GetX(o), GetY(o) - GetZ(o)`. The game finds the ground drawn at that point and aims 19 px above
it, as for the player's click. On flat ground the shell comes down at x, y. On hills it comes down on the ground the
screen shows there: a hill in front of the point hides what is behind it, as it does for the cursor.

**unit** is who fires, and it decides who moves:

- **a gun** (a train car's gun: `Action(car, ACT_GET_LINK)`) - only that gun fires, and nothing moves; a point out of
  its range: nothing happens, the gun drops the order;
- **a car with a gun** - only that car's gun fires, but the whole train takes the order (out of range it should drive
  as below - read in the game's code, not tried);
- **the locomotive** (or any car without a gun) - every gun of the train that reaches the point fires; a point out of
  range makes the train drive until a gun reaches it, that gun fires, and the train stops.

**One shot.** Each gun that fires gives one shell (one of the train's ammunition), and the order is over: the train's or
the gun's command goes back to none. To fire again, give the order again (every 5 seconds was tried: each order fired).
The gun's own scatter (the weapon's aim) applies, so shells fall round the point, not all into one pixel.
The order works for the computer's army as for the player's, while the train drives too, and needs no target: an
empty field is fine. A gun busy with an enemy fires at the point when ordered and then takes the enemy up again. A
decoration on the point is not harmed (it has no hit points). A gun still needs ammunition.

`Action` gives 0 back for this order; to see that it was taken, read `Action(unit, ACT_GET_COMMAND)` right after it
(29, COM_ENGINE_ONEATTACK, for a train's car; 4, COM_ONEATTACK, for a gun).

In a network match the order should come out the same in both games: the point goes as it is given, and the ground is
read from the map's height grid alone. Checked: the same game at two window sizes gives the same play frame by frame;
a real match was not tried.

**An example:** when the player takes the money crate, two mortars of the enemy fire, each at its own point, every
6 seconds. Put this above `main()` in the map's script and the line `CrateFire();` in `main()` next to `GameTact();`:

```
#define CF_CRATE_X   1000   // where the money crate (VID 169) lies
#define CF_CRATE_Y   1200
#define CF_EVERY     6000   // milliseconds of the game between two salvoes

int cf_seen=0, cf_taken=0, cf_next=0;

// One shot of the gun of the mortar car (VID 25) standing nearest to car_x, car_y at the ground's point x, y.
CfFire(int car_x, int car_y, int x, int y)
{
  int car, gun;
  car = FindNearestSprite(GETSPRITE_VID+25, car_x, car_y, 40);
  gun = 0;
  if( car ) gun = Action(car, ACT_GET_LINK);
  if( gun )
    Action(gun, ACT_COOR_ATTACK, x, y - GetGroundZ(x, y));
}

CrateFire()
{
  int crate;
  if( !cf_taken )
  {
    crate = FindNearestSprite(GETSPRITE_VID+169, CF_CRATE_X, CF_CRATE_Y, 40);
    if( crate ) cf_seen = 1;
    else if( cf_seen ) { cf_taken = 1; cf_next = GetTime(); }   // it was there and is gone: taken
    return;
  }
  if( GetTime() >= cf_next )
  {
    CfFire(1437, 1375, 1500, 1150);   // the mortar at 1437,1375 at its point 1500,1150
    CfFire(1341, 1375, 1250, 1150);   // the one at 1341,1375 at its own
    cf_next = GetTime() + CF_EVERY;
  }
}
```

The mortars are looked for again at each salvo, so one destroyed meanwhile is simply left out (`FindNearestSprite`
finds a car by its place on the map; it does not find a car's gun, so the gun is taken from its car). Put your own
numbers in: the crate's place, the two mortar cars' places, and their points within the mortar's range (600 px). The
order goes to each car's gun, so the trains stay where they are.

## A script's actions, at a glance

`Action(thing, ACT_..., a, b, c)` asks a thing on the map to do something or to tell you something. `thing` is the
number `CreateSprite`, `FirstTrain` or another call gave you; `a`, `b` and `c` are what the act needs (leave out what
it does not). The answer comes back as the call's value. The names and their numbers are in the game's
`maps\script\export.lgc`, so every map's and mod's script has them.

Each row says how sure it is:

- **used by the game's scripts** - the missions (`lNN`) or the game's other scripts call it so;
- **checked in the game (changes NNN)** - tried in a running level; that entry of `docs/dev/changes.md` says how;
- **from the code - not tried** - only the name and what it takes are known.

Firing at a point of the ground (`ACT_COOR_ATTACK`) has [its own section](#firing-at-a-point-of-the-map).

### Parts, cars and trains

| Act | What it does | Sure |
| --- | --- | --- |
| `ACT_GET_LINK` (101) | the part linked on the thing: the gun on a gun car, a lamp's light; 0 when it has none | used by the game's scripts (ai_default_event, outro); checked in the game (changes 451, 462) |
| `ACT_GET_UPLINK` (103) | the other way round: the thing a part sits on | used by the game's scripts (trainstactfunctions) |
| `ACT_FIRST_ENGINE` (154) | the first car of the train the thing is in | used by the game's scripts (ai_functions, trainstact) |
| `ACT_NEXT_ENGINE` (156) | the car after this one; 0 after the last | used by the game's scripts (ai_functions, trainstact) |
| `ACT_LAST_ENGINE` (155) | the last car of the train | used by the game's scripts (trainstact) |
| `ACT_IN_TRAIN` (158) | whether the thing is in the same train as the car `a` | used by the game's scripts (the map SHEN-KA-DOO) |
| `ACT_LINK_ENGINE` (150) | couples the train with the car or train `a` | used by the game's scripts (trainstact) |
| `ACT_GET_AMMO` (92) | how many shells the car has | used by the game's scripts (ai_default_event, trainstact) |
| `ACT_ADD_AMMO` (93) | gives the car `a` more shells | checked in the game (changes 253) |
| `ACT_GET_SPEED` (109) | how fast the thing moves now | used by the game's scripts (ai_default_event, trainstact) |
| `ACT_GET_BATTLE_RANGE` (100) | how far the thing fires | used by the game's scripts (trainstactfunctions) |

Walking a train, car by car:

```
int car;
for(car = Action(train, ACT_FIRST_ENGINE); car; car = Action(car, ACT_NEXT_ENGINE))
  if(Action(car, ACT_GET_AMMO) == 0) Action(car, ACT_ADD_AMMO, 5);
```

### Life and army

| Act | What it does | Sure |
| --- | --- | --- |
| `ACT_GET_HP` (87) | the thing's hit points now | used by the game's scripts (armies) |
| `ACT_GET_PERCENT_HP` (89) | the same as a percentage of the full value | used by the game's missions (l06) |
| `ACT_SET_HP` (88) | sets the hit points to `a`; with `a` 0, to `b` percent | checked in the game (changes 253) |
| `ACT_DAMAGE` (85) | takes `a` hit points away, as a hit by the thing `b` would; enough of it destroys the thing | used by the game's missions (l04, l15, l18); checked in the game (changes 324) |
| `ACT_GET_ARMY` (96) | the thing's army | used by the game's missions (l17, l18, l20) |
| `ACT_SET_ARMY` (97) | moves the thing to army `a` | used by the game's missions (l04, l08, l10) |
| `ACT_SET_INVISIBLE` (98) | `a` 1 hides the thing and its parts, 0 shows them | checked in the game (changes 451) |
| `ACT_CHANGE_VID` (62) | makes the thing another type `a`; `b` its animation, -1 keeps it | used by the game's scripts (ai_default_event); checked in the game (changes 462, 544) |

`Destroy(thing)` takes a thing off the map at once.

### Moving and ordering

| Act | What it does | Sure |
| --- | --- | --- |
| `ACT_MOVE` (33) | goes to the point `a`, `b` of the map (its x and y, as `GetX` and `GetY` give them; `c` a height) | used by the game's missions (l04, l08) |
| `ACT_MOVE_TO` (34) | goes to the thing `a` | used by the game's scripts (ai_default_event) |
| `ACT_ATTACK` (32) | attacks the thing `a` | used by the game's missions (l04); checked in the game (changes 399, 500) |
| `ACT_STOP` (39) | stops what the thing is doing | used by the game's missions (l17, l18, l20); checked in the game (changes 324) |
| `ACT_GET_COMMAND` (111) | the order the thing is carrying out (`COM_...`), 0 for none | checked in the game (changes 324) |
| `ACT_PAUSE` (40) | waits `a` ms and a random part of `b` more | used by the game's scripts (ai_events) |
| `ACT_CLEAR_COMMAND` (42) | drops the order it has | used by the game's scripts (ai_default_event) |
| `ACT_ROTATE` (41) | turns to the direction `a` | used by the game's scripts (ai_default_event) |
| `ACT_CHANGE_DIRECTION` (60) | sets its direction to `a` | used by the game's scripts (outro) |
| `ACT_CHANGE_COOR` (63) | puts the thing at `a`, `b`, `c` | used by the game's missions (l18) |
| `ACT_CYCLE_STACK` (71), `ACT_CLEAR_STACK` (72) | run the thing's queued orders again, or empty the queue | used by the game's missions (l06) |
| `ACT_GET_BEHAVE` (94), `ACT_SET_BEHAVE` (95) | read or set how the thing behaves (`BEH_...`) | used by the game's missions (l06) |
| `ACT_GET_TIMER` (105), `ACT_SET_TIMER` (106) | the thing's own timer | used by the game's scripts (ai_default_event) |
| `ACT_GET_GOAL` (90) | the thing it is after | used by the game's scripts (ai_default_event, fly) |
| `ACT_GET_ANIMATION` (91) | the animation it plays now (`ANI_...`) | used by the game's scripts (menu, menutact) |

`AddCommand(thing, ACT_..., a, b, c)` puts an act in the thing's queue instead of doing it now.

### Factories

| Act | What it does | Sure |
| --- | --- | --- |
| `ACT_BUILD_UNIT` (35) | the factory builds a unit of type `a` | checked in the game (changes 324) |
| `ACT_ADD_ITEM` (54) | adds the type `a` to the factory's list | used by the game's scripts (the sandbox map) |

### Calls beside Action

| Call | What it does | Sure |
| --- | --- | --- |
| `CreateSprite(type, x, y, z, dir)` | makes a thing; `dir` is its direction, 0 when left out | used by the game's scripts |
| `Create(type, x, y, z)` | the older name: `CreateSprite` without a direction, so it always faces 0 | used by the game's missions (l06, l15) |
| `GetDirection(thing)` | the direction it faces | used by the game's scripts (ai_default_event, outro) |
| `DirectionTo(thing, x, y)` | the direction from the thing to a point | from the code - not tried |
| `BreakTrain(car, x, y)` | splits the train at that car; `x`, `y` are the car's own place (`GetX`, `GetY`) | used by the game's scripts (trainstact) |
| `GetVid(type, VID_...)`, `SetVid(type, VID_..., value)` | read or set a value of a whole type; older names of `GetVidData` / `SetVidData` | used by the game's scripts (default.lgc) |
| `SetGamma(n)`, `CountGamma(g1, g2, t)` | the map's light: one of its set lights, or a mix of two (`t` 0-255) | used by the game's scripts (daynight) |

### Not described yet

These acts are in `export.lgc`, but no script of the game uses them and nothing here was tried: `ACT_PATROL` (36),
`ACT_RANDOM` (38), `ACT_FLAGMAN_TRIGGER` (43), `ACT_PATH_BLOCK`, `ACT_PATH_GROUND`, `ACT_PATH_LIMIT` (50-52),
`ACT_DELETE_ITEM`, `ACT_HAVE_ITEM`, `ACT_DELETE_ALL_ITEM`, `ACT_GET_ITEM` (55-58), `ACT_CHANGE_ANIMATION` (61),
`ACT_BACKUP_COMMAND` (70), `ACT_STOP_STACK` (73), `ACT_REPAIR` (86), `ACT_SET_LINK` (102), `ACT_SET_UPLINK` (104),
`ACT_SET_SPEED` (110), `ACT_SET_DEATH_TIMER` (112), the text acts (120-123), the acts 130-135,
`ACT_FORCELINK_ENGINE` (152), `ACT_TRAIN_BEHAVE` (153), `ACT_IS_FIRST` (157), `ACT_IS_TRAIN` (159). Not described yet
either: playing a death on purpose (`ANI_DEATH`), the values `ACT_GET_BEHAVE` gives, the height speed acts (107, 108)
and `ACT_CLASH_ENGINE` (151). `ACT_SAVE` and `ACT_RESTORE` (80, 81) are how a map saves and loads a thing's queue of orders.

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

**Seen in the editor.** The editor runs no script, but it draws a pair that swaps by the light the way the game's own
street lamps do (`maps\script\daynight.lgc`, `ChangeFonarState`). At the time of day chosen at its top right, each of
your dark lamps is drawn as the lit one, with what the lit one links (its light), while it stays your dark lamp in the
map. Write the swap with the game's test of the light, with a number or with a name your file sets with `GetModVid`:

```
if (GetGammaIntensive(GetGamma()) < 10000)   // the light's strength: by day 0, the evening about 5000, the night 20000
  ReplaceUnit(lit, dark);
else
  ReplaceUnit(dark, lit);
```

The editor reads every `if (GetGammaIntensive(GetGamma()) ...)` with a number and its `else` in your scripts, and each
`ReplaceUnit` in them whose two kinds are numbers, or names set in the same file (`#define`, `= 158;`,
`= GetModVid("lamp_lit");`). One it cannot read that way (an expression, a name set somewhere else) it leaves out, and
`logs\LocoFix.log` says so ("light looks: ... not read"): those lamps are drawn as they stand. The two kinds must be
drawn alike (the same class, as many frames); otherwise the dark one is drawn as it is. A swap by anything else
(`SetDayNightGamma_mode`, as `night-lamps` does it, a timer, a trigger) plays as written but is not shown in the editor.

**The length of a day.** Day, evening, night and morning follow each other by `maps\script\daynight.lgc`: 5 minutes each
(`TIME1`-`TIME4`, in ms), with the light fading 30 s into the next (`TIME_CHANGE`). A map's script sets them with its
settings, before `header.lgc` is included: `#define TIME3 120000` gives a 2-minute night (since 0.2.15-beta.5; an older
game keeps its own and says nothing). The map editor writes them for a map it writes the script of: Mission settings >
WORLD > EACH LASTS (all four parts) and CHANGE OF LIGHT, each only when it is not the game's. A mod's own `#define` is
its own name, so a mod's script writes the lengths the script took from them instead, in `MapInit`: `Times[0] = 20000;`
(day) to `Times[3]` (morning). The game copies them at the level's first step, before your `MapInit`, and again at a
restart of the map, before it again. The fade stays 30 s then. With a phase shorter than that the light never quite
reaches the next one, and the street lamps, which switch after the fade, do not switch. `SetDayNightGamma_mode` is the
phase now (0 day to 3 morning).

**When it runs.** Your script runs on a map that uses your mod (one with your things placed on it, or whose script names
them) and on no other. It never runs on the game's own missions, unless it is a script for every map (below).

**On every map.** Some scripts are not about things of their own on a map: lights on every engine, a weather of your
own, something that should happen whatever map is played. Write in your `mod.json`

```json
  "everyMap": true,
  "openlocoland": "0.2.15-beta.5"
```

and the script runs on every map played while your mod is on: your own maps, other players' maps, the game's 20 missions
and the campaigns, the editor's QUICK TEST and a network match (where both players have your mod on; a match of two
games whose mods' scripts differ does not start and says which). It does not run on the main menu. `logs\mods.txt` says
it for each map: `mods' scripts: engine-lights (on every map: engine-lights)`. The list of mods says "It runs on every
map" before a player switches it on, so say in your description what it does. A player who does not want it switches the
mod off. Your script still meets each map's own script first: where the two do not compile together, yours is left out
of that map, with the reason in `mods.txt`, and the map plays. Since 0.2.15-beta.5. v0.2.15-beta.4 leaves the whole mod
out; v0.2.14 does not load a mod that has it. beta.4 says only "no such key", so write the `openlocoland` line: then it
says which version your mod needs. Without the line the game warns you. `MapInit` runs once, at the first step of play,
after the briefing is closed. `MapLoop` runs at every step of the game's world, and stands still while the Esc menu or
the end screen is up. A step is not a fixed time. For anything timed, use the game's clock as the missions do:
`GetTime()` (milliseconds of the game, from about 0 at every start of the level, restarts too) or `OneTimeInSecond()`.
And keep `MapLoop` light: ask `GetModVid` once in `MapInit` and keep the number, rather than every step.

**What you can use.** Everything the game gives a map's script: every function of `export.lgc`, the helpers of
`basefunctions.lgc`, the game's own state such as `SetDayNightGamma_mode`. OpenLocoland adds `GetModVid`,
`GetUnitWaterZ(unit)` (the level of the highest light, dark or swamp water, tiles or a light water's region, over the
unit's place; 0 for none) and `IsMine(unit)` (1 for a mine: the game's or a mod's type that takes the mine's script
events). You don't declare anything. `GetModVid("lamp")` with a name of your own mod's things, written so in the call,
finds yours, even if another mod has a thing of the same name.

**A thing of yours that lives in water.** Below the water of a map that defines `WATER_Z` (missions 11, 16, 17 and every
editor map with water) every unit with hit points drowns: `1 + depth / 3` a second, 300 more when it is over 25 below.
The game spares only the VIDs of `WATER_Z_ARRAY` in `maps\script\constants.lgc` (the underwater dragon, the fish, the
fly nest, the mine, the detonator and Charybdis's parts) and every mine. That includes a mine of yours, a type that
takes the mine's script events (`events.tsv`: `86`): a mine is buried, under the ground and not under the water. A mod's
thing that is no unit (an object or a sprite) or has no hit points never drowns. Any other with hit points drowns there
even when it takes a spared type's script events: the list is of VIDs, one array of the game's scripts, not a mod's
field. For a creature of yours that must live in water, give it no hit points, or ask for it in the list. The editor's
preview of the rising water reads the same list (`src/LocoFix/water_spared.h`), and `tools/test_water_spared.py` keeps
both equal.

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

The editor says it too when you save a map: after each mod the map uses, "(its script)" or "(its script left out)". A
script that loops for ever (a `while (1)` that never ends) is stopped once a million steps of work have been done in one
step of the game. That million is for all the mods' scripts together in that step, not for each one. So the mod whose
script is running when the count passes it is the one stopped; a busy mod applied before yours counts too. `mods.txt`
names the mod and the function, that mod's `MapLoop` does not run again on that level, and the map plays on.

Players are told that mods can contain scripts. They are also told that the game blocks the ways a script is known to
reach outside it (files, the registry, other computers, the engine's own memory) but is no sandbox: a bad mod or map can
still make the game hang or crash, so they should install only what comes from people they trust. The launcher's list of
mods says "Contains a script" for yours before they switch it on, so say in your mod's description what its script does.

**Seeing that your script runs.** The quickest check is a line written to the game's log:

```
MapInit()
{
  Log("my-mod: MapInit ran");
}
```

Then, step by step:

1. Put one of your mod's things on a map and save the map, or name one in the map's script. Your script runs only on
   maps that use your mod: on any other map it does nothing (unless your `mod.json` says `"everyMap": true`). A map saved by a version older than 0.2.14 has no list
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

**A map's script calling a mod's function.** A map's own script can use a mod's script as a library too. It writes the
name the game gives it when the scripts are joined: `mod_`, the mod's id with `_` for each `-`, two underscores, and the
name as the mod wrote it, capitals kept. So `LightOn` of the mod `glow-lib` is `mod_glow_lib__LightOn(x)` in a map's
script. That name exists only while the mod's script is joined on the level, so guard the call:

```
#ifdef MOD_glow_lib
  mod_glow_lib__LightOn(x);
#endif
```

`MOD_glow_lib` is defined for each mod in use on the level (the id written the same way, not in capitals). Without the
guard, a level without the mod cannot compile the map's script with that call in it. A call like this does not make the
map use the mod: the editor's save and **Export map** count only the mods whose things the map has or names (above,
[A map that brings its mod along](#a-map-that-brings-its-mod-along)). So place one of the mod's things, name one with
`GetModVid("glow-lib:...")` in the script, or, for a mod with no things of its own (a library), keep it in the map's
own `mods` folder.

## Sharing your mod

Zip the folder and share it - a player drops the zip into the game's `mods` folder as it is, and the game unpacks
it when it starts (put a `version=` in your mod.ini and raise it with each release: a newer zip replaces an older
folder, an older one never does). Only your own work may be in it: your tables, your pictures, your sounds, your
texts - never one of the game's files, nor a changed copy of one (a mod names the game's files instead, the
player has them already). That keeps mods free to share, as OpenLocoland itself is.
