# The names a mod table takes

Some columns of a mod's tables are not plain numbers but one of the engine's lists: a kind of object, a set of
switches. Those columns take **names**. This page lists every name, the number behind it, what it does in plain
words, and where that comes from. The walk-through, with a table of what is checked in the game, is
[MODDING.md](MODDING.md); the tables themselves are in
[dev/mods.md](dev/mods.md) "The tables".

## Where the names come from

- **RESTool** - siohaza's modding tool for the game's `.res` files, whose names many modders know
  (`U_Unit`, `B_Engine`, `P_Gamma`). Our tables use the same names, so values can go from one tool to the other.
  Locoland's files have the layout RESTool calls "gen0". Its names come from the authors' engine and its other
  games. A name says what the authors meant the bit for, which is not always what Locoland's engine does with it.
- **header** - the game's own `maps\script\export.lgc`, the names the authors wrote for Locoland's scripts
  (`U_UNIT`, `B_ENGINE`, `BEH_AGGRESSIVE`, `ANI_DEATH`).
- **ours** - plain English for what the engine does (`OWN_COLOURS`), from before the RESTool names were added here.
  They keep working.

The "Checked" column says whether we have seen the effect in Locoland's engine (the decompiled function is named)
or not. Where it says **not checked**, only the name is known: the description is the name in plain words, or the
game's makers' own comment beside it ("the original comment", at the flags), and it may be wrong for Locoland.

## How to write them

- One name, or several joined by `|` or `+` (RESTool's files join with `+`): `U_Unit`, `U_Unit|U_Avia`,
  `P_Gamma+P_Wave`. Spaces around them are fine.
- Every spelling in a row's "Written" and "Also read" columns works. Case does not matter: `U_Unit`, `U_UNIT`
  (the header's) and `UNIT` are all the same.
- A bit with no name is written as a number among the names: `U_Unit|0x100`.
- A number alone still works, in decimal or hex (`4`, `0x4`, `0x2800`), so old tables keep working.
- `0` means none.
- A name that is not on the list leaves the mod out. `logs\mods.txt` gives the table, the row, the column and the
  names that column takes.

`tools\res_tool.py unpack` writes the "Written" spelling: RESTool's where it has one, otherwise the header's. Compared
with RESTool's own output for the Steam game's `objects.res` (made by the maintainer), every name of the 796 objects and
55 weapons is the same, letter for letter; ours joins them with `|`. `pack`
turns the tables back into exactly the same bytes. Our other tools (`map_tool.py`, `patch_data.py`) read a class in
any spelling.

## objects.tsv

### spriteType - what kind of thing it is

A set: an object may be several kinds at once, though the game's own objects are one each. A gun finds its targets
by this column (see `kind` in weapons.tsv below). The meanings are the header's own notes.

| Written | Also read | Number | What it is |
| --- | --- | --- | --- |
| `U_Terrain` | `TERRAIN` | 1 (0x1) | ground and landscape |
| `U_Object` | `OBJECT` | 2 (0x2) | things standing on the map: buildings, trees, rocks |
| `U_Unit` | `UNIT`, `U_Monster` | 4 (0x4) | ground units: trains, cars, guns standing alone, creatures |
| `U_Avia` | `AVIA` | 8 (0x8) | flying units |
| `U_Menu` | `MENU` | 16 (0x10) | parts of the menus |
| `U_RailWay` | `RAILWAY` | 32 (0x20) | rails, paths, pipes |
| `U_Region` | `REGION` | 64 (0x40) | rectangles of water, fog and the like |
| `U_TACTIC` | `TACTIC` | 128 (0x80) | the map editor's tactics mode (header only; RESTool has no name) |
| `U_Cannon` | `CANNON` | 512 (0x200) | shells, smoke, explosions |
| `U_Sprite` | `SPRITE` | 1024 (0x400) | mostly things linked onto others: a car's gun, the gear on a platform |

256 (0x100) has no name, and no object of the game uses it.

### spriteClass - how the engine runs it

One value, not a set. The class decides which part of the engine drives the object.

| Written | Also read | Number | What it is |
| --- | --- | --- | --- |
| `B_Terrain` | `TERRAIN` | 0 | the ground |
| `B_Object` | `OBJECT` | 1 | a thing on the map |
| `B_Unit` | `UNIT`, `B_Monster` | 2 | a unit that moves or fights |
| `B_Building` | `BUILDING` | 3 | a building |
| `B_Plane` | `AVIA`, `B_AVIA` | 4 | a flying unit (the header calls it `B_AVIA`) |
| `B_Cannon` | `CANNON` | 5 | a shell, smoke, an explosion |
| `B_Primitive` | `PRIMITIVE` | 6 | the simplest and fastest kind of sprite |
| `B_Man` | | 7 | RESTool only; no object of the game has it (not checked) |
| `B_BuildedTerrain` | | 8 | a decoration painted into the ground (the game's 61 decals; our docs call it so) |
| `B_Sprite` | `SPRITE` | 9 | a plain sprite |
| `B_Frame` | `FRAME` | 10 | a part of the interface (the state bar's parts and texts) |
| `B_Linker` | `LINKER` | 12 | |
| `B_Text` | `TEXT` | 19 | a text |
| `B_CivRobot` | `CIV_ROBOT`, `B_CIV_ROBOT` | 20 | |
| `B_Engine` | `ENGINE` | 21 | a train car or locomotive |
| `B_Rail` | `RAIL` | 22 | a piece of track |
| `B_Region` | `REGION` | 23 | a region |
| `B_Depo` | `DEPO` | 24 | the factory |
| `B_Creature` | `CREATURE` | 25 | a creature |
| `B_Balloon` | `BALLOON` | 26 | the balloon |
| `B_BigMissile` | `MISSILE`, `B_MISSILE` | 27 | (the header calls it `B_MISSILE`) |

### flags - switches of an object type

A set. The game's header names none of these bits. RESTool names all of them; we have ours for those whose effect
we found.

"The original comment" is the game's makers' own Russian comment beside the bit, translated by paulevs
(2026-12-06): what the makers meant, not checked in this game. A few bits do something else in Locoland (`P_RandSpeed`,
`P_NotChangeLinkerCoor`), so trust the Checked column first. The translation was compared with the Russian comments
of the bits 0x1, 0x2, 0x4 and 0x2000 - 0x80000000; the others were not compared.

| Written | Also read | Number | What it does | Checked |
| --- | --- | --- | --- | --- |
| `P_RandBirth` | | 0x1 | the original comment: "Created with random direction" | not checked |
| `P_Gravity` | | 0x2 | falls under gravity; the original comment: "Falls down" | partly: read when a thing moves (`Object_ComputeMove`) |
| `P_Gravity2` | | 0x4 | a second kind of gravity; the original comment: "Falls down slower" | partly: as 0x2 |
| `P_BuildSizeToGridZ` | `RAISES_GROUND` | 0x8 | the ground cells under it rise to its top | yes: `Object_Construct` |
| `P_Track` | | 0x10 | the original comment: "CreateChild is called every frame instead of after the whole animation (flick) has played" | not checked |
| `P_BuildVidZToGridZ` | | 0x20 | the original comment: "When such sprite is created its Z from VID is built into MAP::gridZ" | not checked |
| `P_Map` | `IN_GRID`, `P_Hash` | 0x40 | kept in the map's grid of cells, so the engine finds it by place (targets, collisions, clicks) | yes: the object map's `FirstInBox` |
| `P_BirthAsSmoke` | | 0x80 | the original comment: "The object will be created at such moments in time to form a continuous line of smoke, the frequency of birth of the object is regulated by the size - SizeX,Y of the object" | not checked |
| `P_Noise` | `SCATTER` | 0x100 | placed a few pixels off at random (up to 8) when made | yes: `Object_Construct` |
| `P_ZeroZ` | `ON_GROUND` | 0x200 | its height follows the ground, when made and as it moves | yes: `Object_Construct`, `Object_ResolveCollision` |
| `P_RandSpeed` | `HIDE` | 0x400 | in Locoland: not drawn - the bit the scripts' `VID_HIDE` sets. RESTool's name does not fit this game | yes: `Vid_SetHidden` |
| `P_Gamma` | `OWN_COLOURS` | 0x800 | drawn in its own colours: no gamma, no light of the map, no army colour | yes: `ColorVid_Draw` |
| `P_Wind` | `WIND` | 0x1000 | moved by the wind | yes: `Object_ComputeMove` |
| `P_SkipMapEd` | | 0x2000 | left out of the map editor (the game's 384 objects with it are interface parts and what the missions put in the place of something destroyed); the original comment: "Doesn't show in the Map Editor as a placeable object" | not checked in the engine |
| `P_Crush` | `RUN_OVER` | 0x4000 | a train running over it hurts it (5 hit points a time) | yes: `Train_MoveCars` |
| `P_AlwaysTop` | `ON_TOP` | 0x8000 | drawn in the top layer, above what stands around it | yes: the drawing order |
| `P_Wave` | `BOBBING` | 0x10000 | bobs up and down, as high as its `altitude` column | yes: the drawing (sine x altitude) |
| `P_InvisibleForEnemy` | `OWN_ARMY_ONLY` | 0x20000 | only its own army sees it, and it is not painted into the ground (the mines a repair car lays) | yes: `Object_SetArmy`; `MAP_RULES.md` |
| `P_CreateChildEnd` | | 0x40000 | the original comment: "Child objects are created at the end of the Animation instead of the beginning" | not checked |
| `P_VertDir` | | 0x80000 | the original comment: "The object has directions in the vertical plane" | not checked |
| `P_MoveWithAnyDirection` | | 0x100000 | the original comment: "The direction of movement does not depend on the direction of object drawing" | not checked |
| `P_Blur` | | 0x200000 | the original comment: "The object is blurred when moving" | not checked |
| `P_RandZSpeed` | | 0x400000 | the original comment: "The object is born with a random zspeed in the range -MaxZSpeed - MaxZSpeed" | not checked |
| `P_DblLight` | | 0x800000 | a light (a colour-box picture) of the type is drawn twice as strong: the picture under it times up to 1 + 2 x its colour instead of 1 + its colour. A light only multiplies what is under it, so at night, when the map's light has taken the colour from the ground, it fades and is gone however strong (docs/dev/engine.md "The lights"); what stays lit at night is a picture with its own colours (`P_Gamma`). The original comment: "Doubles the light of the source" | yes: `ColorVid_Draw` (MODULATE2X) |
| `P_OnePhase` | | 0x1000000 | no random start: every object of the type starts on the first frame of its `STAND` (without it, on a random one) and counts its first frame from the moment it is made - so all of them made at one time, every one of a map as it loads, animate together for good (paulevs's lights, 2026-12-06), and a region of it draws all its tiles on one frame (without it each tile a frame further on). A `BIRTH` starts on its first frame anyway. It holds for the whole type: to tie only a part to its parent, see `syncWithParent` (MODDING.md "A light in step with its own lamp"). The original comment: "There is no spread in the initial phase of movement" | yes: `Object_Construct`, `Region_Draw` |
| `P_NotChangeLinkerCoor` | `GROUND_VARIANT` | 0x2000000 | in Locoland: takes one of its picture's variants from the ground under it. RESTool's name does not fit this game | yes: `Vid_GetTerrainVariant` |
| `P_RadialDamage` | `DAMAGE_FALLOFF` | 0x4000000 | its blast hurts less the farther a thing stands | yes: `Object_Action` (death explosion); `MAP_RULES.md` |
| `P_SelfMoving` | | 0x8000000 | the original comment: "For homing missiles" | partly: read when a shell's vertical speed is worked out |
| `P_Bounce` | | 0x10000000 | the original comment: "The object will bounce off the ground and other objects" | not checked |
| `P_HardwareDirect` | | 0x20000000 | the original comment: "The object is turned by the (graphics) accelerator" | not checked |
| `P_Ground` | `P_MappedBuild` | 0x40000000 | the original comment: "For the bottom layer of hardware (Direct3D-drawn) objects" | not checked |
| `P_NotDamageForFriend` | `SPARE_OWN_ARMY` | 0x80000000 | its blast does not hurt its own army | yes: `Object_Action` (death explosion) |

When a bit is not checked, copy it as it is from the game's row you start from.

### moveMask - what it bumps into

Bits of collision: two objects that share a bit block each other, and a thing with `0` blocks nothing
(`Object_ResolveCollision`, `Object_FindObstacle`). Neither the game nor RESTool names the bits, so the column stays a
hex number. The values the game uses: `0xf` (418 types, most buildings and things), `0` (282), `0x8` (the train cars,
26), `0x17` (wrecks and ground marks, 25), `0x10` (22), `0x7` (14), and `0x18`, `0x80`, `0x1f` on a few. A car with
`0x8` passes through anything without that bit. For a car of yours, copy the game car's value.

## weapons.tsv

### kind - what it aims at

The same names as `spriteType`. A gun looks only for targets whose `spriteType` shares a bit with its `kind` and that
have hit points (`Object_FindTarget`): `U_Unit` aims at trains, cars and units, never at a building; `U_Unit|U_Avia`
at those and at flying units too. `0` aims at nothing: such a weapon only holds a car's data (length, mass, price).
The game uses `0`, `U_Unit`, `U_Unit|U_Avia`, `U_Avia` and `U_RailWay`.

### flags - switches of a weapon

A set. The game's weapons use 0x1, 0x8, 0x10, 0x20, 0x40 and 0x80. A description in brackets is only a guess from the
name.

| Written | Also read | Number | What it does | Checked |
| --- | --- | --- | --- | --- |
| `P_AnyDirFire` | | 0x1 | (fires without turning to the target?) | not checked |
| `P_FrontEye` | | 0x2 | (looks for enemies only in front?) | not checked |
| `P_DirectHead` | | 0x4 | | not checked |
| `P_RandomTarget` | | 0x8 | (takes a random target, not the nearest?) | not checked |
| `P_InTurn` | | 0x10 | (fires its guns in turn?) | not checked |
| `P_SelfDirecting` | | 0x20 | (homing shells?) | not checked |
| `P_Moved` | `PUSHABLE` | 0x40 | a thing that runs into it pushes it aside instead of stopping | yes: `Object_ResolveCollision` |
| `P_AttackAnyArmy` | | 0x80 | (attacks every army?) | not checked |
| `P_Thrower` | | 0x100 | | not checked |
| `P_Pusher` | | 0x200 | | not checked |
| `P_NotBreakAnimation` | | 0x400 | | not checked |
| `P_HomoRotate` | | 0x800 | | not checked |
| `P_MoveWithAnyDirection` | | 0x1000 | | not checked |
| `P_HaveHeadToFlagman` | | 0x2000 | | not checked |
| `P_HpToDirection` | | 0x4000 | | not checked |
| `P_NotStopInAttack` | | 0x8000 | | not checked |
| `P_ImmediateFireToDirection` | | 0x10000 | | not checked |
| `P_Crusher` | | 0x20000 | | not checked |

### behave - how a unit behaves

A set. A unit made from this weapon starts with it (`Unit_Construct`). The meanings are the header's own notes.

| Written | Also read | Number | What it does |
| --- | --- | --- | --- |
| `beh_aggressive` | `AGGRESSIVE`, `BEH_AGGRESSIVE` | 1 | fires at an enemy within its range by itself |
| `beh_active` | `ACTIVE` | 2 | moves when attacked, or when it sees an enemy it cannot fire at |
| `beh_careful` | `CAREFUL` | 4 | (the header gives no description) |
| `BEH_HAUNT` | `HAUNT`, `beh_random_move` | 8 | drops everything and chases an enemy it sees. RESTool calls 8 `beh_random_move`, from another game; Locoland's header says HAUNT |
| `BEH_BIGFIRE` | `BIGFIRE` | 16 | may fire a super weapon by itself (header only) |

The game's weapons use `0`, `beh_aggressive`, `beh_active` and `beh_aggressive|beh_active`.

### army

A plain number, the same as the maps use: 0 the player's, 1 the enemy, 2 neutral, 3 the pirates. What the engine does
with a weapon's army is not settled yet. Almost all of the game's weapons have 0.

## animations.tsv

### anim - which animation the row is

One value: the header's `ANI_` names (with `ANI_` or without it), or the number 0-16. RESTool has no names for them.

| Name | Number | What it is |
| --- | --- | --- |
| `STAND` | 0 | standing |
| `STOP_MOVE` | 1 | stopping (also `BUILD`) |
| `GO` | 2 | moving |
| `START_MOVE` | 3 | starting to move |
| `L_ROTATE` | 4 | turning left |
| `R_ROTATE` | 5 | turning right |
| `OPEN` | 6 | opening |
| `CLOSE` | 7 | closing (also `HIT`, a shell's hit) |
| `FIGHT` | 8 | firing |
| `SALUT` | 9 | the salute |
| `STAND_OPEN` | 10 | standing open |
| `LOAD` | 11 | loading (also `LINK`) |
| `UNLOAD` | 12 | unloading (also `LAZY`, `CLASH`) |
| `WOUND` | 13 | being hit |
| `BIRTH` | 14 | being made |
| `DEATH` | 15 | dying |
| `DEATH2` | 16 | dying from a blow of more than half its hit points at once |

The tools write the first name of each number. The other names of the same number are read too.

## Columns that stay numbers

Everything else is a plain number: sizes, speeds, hit points, times, the pictures' gamma. The columns that point at
something (`weaponIndex`, `linkNvid`, `childNvid`, `sfx`) take a number of the game's, a name of your mod's, or
`othermod:name` ([MODDING.md](MODDING.md) "Step 3").

## The columns, with RESTool's names

Our tables' columns keep their own names. The second column is RESTool's name for the same field in its gen0 layout
(Locoland's). Where it is in **bold**, a mod's table takes it in its header in place of ours, written exactly like
that (`MaxHP`, not `maxhp`). A column given twice under both names leaves the mod out. The other RESTool names are
for reading across only. They are several of our columns at once (`SizeXYZ`), or the two tools disagree about the
field. Our tables show the values as the file stores them; how RESTool shows them is not checked, so compare
one value you know before you copy many. "Checked" says where the meaning comes from: the engine's
code, the scripts' header (`VID_...`, the names the game's own scripts read the field by), or not checked.

A mod's JSON files ([MODDING.md](MODDING.md) "One file per object") take the same names as keys: ours, or the bold
RESTool ones, and the same values (the names above, numbers, `game:342` where a field points at a thing). The list
of the fields lives in one place, `tools\mod_fields.py`, which the game's reader, the tools and the editors' schemas
(`docs\schema\`) are made from.

### objects.tsv

| Ours | RESTool | What it is | Checked |
| --- | --- | --- | --- |
| `nvid` | **`NVid`** | the object type's number (a mod's own: a name) | yes |
| `name` | **`Name`** | the authors' Russian name (the player sees the language packs' names) | yes |
| `spriteType` | **`SpriteType`** | what kind of thing it is (above) | header `VID_SPRITETYPE` |
| `spriteClass` | **`SpriteClass`** | how the engine runs it (above) | header `VID_CLASS` |
| `flags` | **`Property`** | switches (above) | per bit, above |
| `moveMask` | **`MoveMask`** | what it bumps into (above) | header `VID_MOVE_MASK`; `Object_ResolveCollision` |
| `sizeX`, `sizeY`, `sizeZ` | `SizeXYZ` | width, depth and height in pixels; a mod's new type may leave them out (empty, or `-1`): then measured from its picture ([dev/mods.md](dev/mods.md) "Sizes from the picture") | yes: collisions and the picture's box |
| `maxHp` | **`MaxHP`** | hit points | header `VID_MAXHP` |
| `speed` | **`MaxSpeed`** | top speed (the file holds px/s; 999999: does not move) | header `VID_SPEED` |
| `speedZ` | **`MaxZSpeed`** | top speed up and down | not checked |
| `acceleration`, `deceleration` | `Acceleration` (two) | speeding up and slowing down (999999: at once) | yes: the moving code |
| `rotateTime` | **`RotationPeriod`** | milliseconds for a full turn (0: at once) | yes: the turning code |
| `weaponIndex` | **`NWeapon`** | its row in weapons.tsv | yes |
| `damageRadius` | **`DeathRange`** | how far its death's blast reaches | yes: `Object_Action` |
| `damage` | **`DeathDamage`** | the damage its death does around it | header `VID_DAMAGE` |
| `linkOffsetX`, `linkOffsetY`, `linkOffsetZ` | `LinkCoor` | where the thing linked on it sits: X aside (to its right), Y ahead, Z up | yes |
| `linkNvid` | **`LinkVid`** | the thing linked on it (a gun on a car) | header `VID_LINK` |
| `altitude` | **`TopZ`** | flying height, the highest step it climbs, how high it bobs; nothing in the game for a thing that stands still - the map editor places a mod's standing thing that high above the ground or the rails (MODDING.md "How high it stands") | yes |
| `unknown_54`, bytes 0-7 | `ForMoveUpDownZ` (two) | skipped by Locoland's engine; zero in every game object | yes: skipped |
| `unknown_54`, bytes 8-11 | `LifeTime` | skipped here: Locoland takes a life time from the weapon (`lifeTime`) | yes: skipped |
| `unknown_54`, bytes 12-27 | `Reserved` | skipped; zero | yes: skipped |
| `nDir` | **`NoDir`** | how many directions its picture has, 1 or more (below 1 is read as 1) | header `VID_NO_DIR` |
| `gammaR` ... `gammaA` | `GammaRGBA` | a shift of its colours (-255 to 255) | yes |
| `scaleX` ... `scaleZ` | `ScaleXYZ` | its drawing scale (1 for almost all) | yes |
| `imageFile` | **`VidName`** | its picture | yes |
| `syncWithParent` | - | OpenLocoland's own, not in the game's file (RESTool has no place for it): 1 on a part linked on another type - it starts on its parent's frame, so the two animate in step ([MODDING.md](MODDING.md) "A light in step with its own lamp") | yes: LocoFix (`linked_phase.cpp`) |
| `price` | - | OpenLocoland's own, not in the game's file (RESTool has no place for it): what a factory takes for it, 0 or more; without it the price is the build time in seconds ([MODDING.md](MODDING.md) "Its price in a factory") | yes: LocoFix (`factory_price.cpp`) |
| `carRole` | - | OpenLocoland's own, not in the game's file: `ammo` (1) - the car fills the guns of its train as the ammunition car 45 does; `repair` (2) - it mends the train, lays mines and takes them away as the repair car 85 does; one of the two, 0 none, only on a `B_Engine` ([MODDING.md](MODDING.md) "A car that carries ammunition or repairs the train") | yes: LocoFix (`car_roles.cpp`) |
| `nextGun` | - | OpenLocoland's own, as the next seven: on a car, one more gun beside the one it links; on that gun, the next one, up to eight ([MODDING.md](MODDING.md) "More guns on one car") | yes: LocoFix (`car_guns.cpp`) |
| `gunRight`, `gunAhead`, `gunUp` | - | where such a gun sits, px from the car's middle | yes: LocoFix (`car_guns.cpp`) |
| `gunFacing` | - | the way it faces at rest, degrees from the car's front (90 its right side, -90 its left) | yes: LocoFix (`car_guns.cpp`) |
| `gunArc` | - | how far it turns to either side of that, degrees (0 or 180: all round) | yes: LocoFix (`car_guns.cpp`) |
| `shotsPerShell` | - | how many of its shots one shell of the car's store is, 1 to 64 (0: 1) | yes: LocoFix (`car_guns.cpp`) |
| `ramHoldFire` | - | 1 on a car: the guns of its train leave the train it is ordered to ram alone until the two meet | yes: LocoFix (`car_guns.cpp`) |
| `freeShots` | - | OpenLocoland's own: 1 on a gun of `nextGun` - its shots take no shells from the car's store | yes: LocoFix (`car_guns.cpp`) |
| `nightLight` | - | OpenLocoland's own: 1 on a light (a colour box) - by night it gives back what the dark took, in its own colour; on a picture - drawn only by night ([MODDING.md](MODDING.md) "Lamps that light the night") | yes: LocoFix (`mod_looks.cpp`) |
| `damagedPicture` | - | OpenLocoland's own: the type whose picture the thing is drawn with at half its life or less; the same kind, as many frames ([MODDING.md](MODDING.md) "A damaged look") | yes: LocoFix (`mod_looks.cpp`) |
| `spreadFire` | - | 1 on a gun: on a train it takes a target no other gun of the train is shooting at, while there is one in its reach | yes: LocoFix (`car_guns.cpp`) |
| `bars` | - | OpenLocoland's own: when a unit's bars are drawn - `always` (1) with the key I and under the cursor, `cursor` (2) only under the cursor, `never` (4); without it the game decides ([MODDING.md](MODDING.md) "When its bars are drawn") | yes: LocoFix (`unit_info.cpp`) |
| `minTargetHeight` | - | OpenLocoland's own, px, on a thing that fires: a target that is no flier only when it stands that high above the ground under it, a train's car never; 0 or less: any ([MODDING.md](MODDING.md) "Guns that take only fliers and high things") | yes: LocoFix (`car_guns.cpp`) |

### animations.tsv

| Ours | RESTool | What it is | Checked |
| --- | --- | --- | --- |
| `nvid`, `anim` | **`NVid`**, - | the object type and which animation (above) | yes |
| `frames` | **`NoFrame`** | frames per direction | yes |
| `sfx` | **`SFX`** | the sound it plays | yes: `Object_PlaySfx` |
| `childForward`, `childSide`, `childZ` | **`ChildX`**, **`ChildY`**, **`ChildZ`** | where what it throws starts, as `linkOffsetX/Y/Z`: `childForward` aside (to its right) and `childSide` ahead - against their names, which follow an old reading -, `childZ` up. The game's guns throw from `childSide` 18 to 36 (the barrel's length) with `childForward` near 0 | yes |
| `childNvid` | **`ChildVid`** | what it throws (a shell, smoke, a wreck) | header `VID_CHILD` |
| `childCount` | **`NoChild`** | how many | header `VID_NO_CHILD` |

### weapons.tsv

| Ours | RESTool | What it is | Checked |
| --- | --- | --- | --- |
| `index` | - | the weapon's row (a mod's own: a name) | yes |
| `kind` | **`SpriteType`** | what it aims at (above) | yes: `Object_FindTarget` |
| `flags` | **`Property`** | switches (above) | per bit, above |
| `length` | **`Length`** | a car's length on the rails | yes: the trains' code |
| `mass` | **`Weight`** | a car's mass | yes: the trains' code |
| `power` | **`Power`** | a car's pulling force (more than its mass: a locomotive) | yes: `Engine_FindLocomotive` |
| `detectRange` | **`DetectRange`** | how far it sees | header `VID_DETECTRANGE` |
| `battleRange` | **`BattleRange`** | how far it fires (0: it does not) | header `VID_BATTLERANGE` |
| `aim` | **`WeaponAim`** | its aim | header `VID_WEAPONAIM` |
| `reloadTime` | **`ReloadTime`** | milliseconds between shots | partly |
| `buildTime` | **`BuildTime`** | milliseconds a factory takes, and its price in seconds unless the car has a `price` | header `VID_BUILDTIME`; `Vid_GetBuildTimeSec` |
| `lifeTime` | (`MaxAmmo`) | how long a thing whose `weaponIndex` names this weapon lives, ms (999999: for ever) | yes: `ObjectExtra_Construct`; header `VID_LIFETIME`; a mod's tree in the test machine |
| `ammo` | (`Icon`) | the most shells it carries (999999: no end) | yes: `Engine_UpdateAttack`, `Engine_NeedsService`; header `VID_AMMO` |
| `army` | **`DefaultArmy`** | the army it is made for | not checked |
| `behave` | **`DefaultBehave`** | how a unit behaves (above) | yes: `Unit_Construct` |
| `iconFrame` | (`EnemyRating`) | its icon: the direction shown from the unit bar's picture | yes: `StateBar_SetUnitType` |
| `priority` | (`DeadZone`) | how much enemies want it as a target: the higher one is shot first | yes: `Object_IsBetterTarget` |
| `unknown_40` | (`Period`) | the dead zone: it fires only at a target farther than this, px (a float; the mortars have it) | yes: `Object_UpdateAttack` |

The names in brackets are RESTool's at the same place in the record, and there they do not fit Locoland. Its own
names are right, but one place off: what Locoland's engine does at `ammo` is RESTool's `MaxAmmo`, at `iconFrame` its
`Icon`, at `priority` its `EnemyRating`, and at `unknown_40` its `DeadZone`. Its layout has no weapon life time, which
Locoland reads at `lifeTime`. Since a value in a RESTool file stands under the name of its place, these five are not
taken as aliases: `MaxAmmo` from such a file is the number our `lifeTime` holds.

A mod's own `WEAP.ini` (RESTool's file, [dev/mods.md](dev/mods.md) "RESTool's files") is read that way, by place:
its `MaxAmmo` goes to `lifeTime`, `Icon` to `ammo`, `EnemyRating` to `iconFrame`, `DeadZone` to `priority`, `Period`
to `unknown_40`. `Period` is a whole number there - RESTool shows the float's four bytes as one number (70 px:
1116471296) -, and a number with a point leaves the mod out. In a mod's `OBJ.ini` the three RESTool fields of our
`unknown_54` (`ForMoveUpDownZ`, two floats; `LifeTime`; `Reserved`, 16 bytes in hex or empty) are read together:
one given, the others are 0.

### sounds.tsv

| Ours | RESTool | What it is | Checked |
| --- | --- | --- | --- |
| `index` | - | the sound's number (a mod's own: a name) | yes |
| `param` | `Priority` | | not checked |
| `file1` ... `file8` | `Wave` (eight) | the WAV files of the sound (up to eight) | yes |

### constants.tsv

Each row is one of 26 numbers (`index` 0-25). The table takes the index, not a name; a mod's `CNST.ini` (RESTool's
file) takes the RESTool name instead (`Gravitation=200`), and `res_tool.py restool-unpack` writes 20-23 in hex, as
RESTool does (`SelectUnitGamma=0xDD00`).

| Index | RESTool | What it is | Checked |
| --- | --- | --- | --- |
| 0, 1 | `MaxScrollSpeedX`, `MaxScrollSpeedY` | how fast the view scrolls | yes |
| 2 | `Gravitation` | the gravity of shells with flag 0x2 (`P_Gravity`) | yes: `Vid_GetVerticalSpeed` |
| 3 | `Gravitation2` | the gravity of shells with flag 0x4 (`P_Gravity2`) | yes: `Vid_GetVerticalSpeed` |
| 4 | `RepairSpeed` | hit points the repair car gives a second | yes |
| 5 | `AmmoReloadTime` | shells the arsenal gives a second | yes |
| 6 | `RailRepairSpeed` | the speed limit on a broken rail | yes |
| 7, 8 | `MasterRepairSpeed`, `PatrolRadius` | | not checked |
| 9 | `DepoMillisecondsInSecond` | the factory's time unit (a price is the build time in it) | partly |
| 10 | `DebugMode` | not used (the game takes it from its .cfg) | yes |
| 11, 12 | `DepoAutoRepairTimeInSeconds`, `MasterAutoRepairTimeInSeconds` | | not checked |
| 13 | `MouseTipsTime` | how long before a tip shows, ms | yes |
| 14, 15 | `DepoAutoAddHpPerSecond`, `MasterAutoAddHpPerSecond` | hit points factories and buildings get back a second | yes |
| 16 | `FortCannonsAutoAddHpPerSecond` | | not checked |
| 17 | `RepairSettingMineTime` | how long laying a mine takes, ms | yes |
| 18 | `RepairDestroyingMineTime` | | not checked |
| 19 | `DirijbanAmmoReloadTime` | shells the balloon gives | yes |
| 20-22 | `SelectUnitGamma`, `AttackUnitGamma`, `LightedUnitGamma` | | not checked |
| 23 | `NukeForBirth` | | not checked |
| 24 | `SafeClashSpeed` | the speed above which bumps and hard stops hurt a train | yes |
| 25 | `MessageStartDelay` | | not checked |
