# Data formats

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## Data formats

What the loading code shows (`ResFile` methods 0x436590-0x4370b0, `Objects_Load`,
`World_LoadVid`, `Vid_Read`, `Level_Load`, `Level_Save`, object `Action(ACT_SAVE/RESTORE)`),
checked against objects.res and all maps. All numbers are little-endian; the structs the
fields land in are in `re/types.txt`.

**Container** (`.res`, `.map`, `.vid`, demos):

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | `RES ` (`RIFF` is accepted too, without the record layer) |
| 4 | 4 | size of the rest (file length - 8) |
| 8 | 4 | type: `MAP `, `VID `, `DATA` (objects.res), `DEMO` |
| 12 | | chunks |

A chunk is a four-letter id, a size (bytes after these 8; the next chunk starts at the size
rounded up to even), then a header and records. Header: a dword `flags`; with bit 31 set two
dwords follow (`extra` - 0 in all game files - and the record count), with bit 31 clear (old
files) `flags` is the record count. Each record is a 4-byte size + data. An id may appear in
several chunks; reading record by record (`ResFile_NextRecord`) walks into the next chunk of
the same id, and the order of the chunks matters because the loaders search forward. In all
game files every chunk has the bit-31 header, the size in the container header counts the
chunks without their pad bytes, and the last chunk is not padded.

**objects.res** (type `DATA`): `OBJ ` 687 records, `CNST` one record of 26 ints, `WEAP` 55
records of 0x44 bytes, `SFX ` 164 records (one byte, not identified, + 8 strings with
alternative `wav\...` files). `Objects_Load` reads WEAP into `World.weapons`, then each OBJ
record through `World_LoadVid` and `Vid_Read`. OBJ record (strings end with 0; offsets after
the name count from the byte after its 0):

| Offset | Size | Field (`Vid` offset) | Meaning |
|---|---|---|---|
| 0 | 4 | nvid | object number, < 0x800 |
| 4 | var | name (+0x08) | CP1251 name |
| +0x00 | 4 | spriteType (+0x0c) | `U_...` flags |
| +0x04 | 4 | spriteClass (+0x10) | `B_...` class; 8 = decoration baked into the ground |
| +0x08 | 4 | flags (+0x14) | 0x400 hidden, 0x800 drawn in its own colours (no gamma), 0x10000 bobbing... |
| +0x0c | 4 | moveMask (+0x18) | `VID_MOVE_MASK` |
| +0x10 | 3x4 | sizeX, sizeY, sizeZ (+0x1c) | float, pixels |
| +0x1c | 4 | maxHp (+0x28) | |
| +0x20 | 4 | speed (+0x2c) | float, px/s (stored x0.001); 999999 = none |
| +0x24 | 4 | speedZ (+0x30) | float (stored x0.001) |
| +0x28 | 2x4 | acceleration, deceleration (+0x34) | float (stored x1e-6); 999999 = instant |
| +0x30 | 4 | rotation time (+0x3c) | float, ms per full turn (stored as 256/x) |
| +0x34 | 4 | weaponIndex (+0x40) | WEAP record |
| +0x38 | 4 | damageRadius (+0x44) | float |
| +0x3c | 4 | damage (+0x48) | done around on death |
| +0x40 | 3x4 | link offset x, y, z (+0x4c) | float, position of the linked object (turret...) |
| +0x4c | 4 | linkNvid (+0x58) | linked VID (`VID_LINK`) |
| +0x50 | 4 | altitude (+0x60) | float: flight height / max step / bobbing amplitude |
| +0x54 | 28 | - | skipped, always zero |
| +0x70 | 4 | nDir (+0x64) | number of directions |
| +0x74 | 17x4 | animFrames (+0x68) | frames per direction of each animation (`ANI_...`) |
| +0xb8 | 17x4 | animSfx (+0xac) | sound per animation |
| +0xfc | 3x17x4 | childForward, childSide, childZ (+0xf0) | float spawn offsets per animation |
| +0x1c8 | 17x4 | childNvid (+0x1bc) | object created with each animation (`VID_CHILD`) |
| +0x20c | 17x4 | childCount (+0x244) | how many (`VID_NO_CHILD`) |
| +0x250 | 4x4 | gamma R, G, B, A | -255..255 colour shift (+0x288) |
| +0x260 | 3x4 | scale x, y, z (+0x290) | float, 1.0 for almost all |
| +0x26c | var | imageFile (+0x29c) | e.g. `vid\005.vid`; `.bmp`/`.tga` are converted to a temporary .vid |

Objects with the same image file share it (`Clone`). The image (`.vid`, type `VID `) has
`HEAD` (one record of 10 bytes: u16 imageFlags, u16 frameSpeed in ms, s16 frameCount, s16
width, s16 height; a map's ground has 71 there, which nothing reads - the editor writes 72 into a picture whose
relief it lights from the engine's sun, editor-ground.md "The relief and the heights of objects"), then chunks by the VID class that imageFlags pick (the 545 images of the
game: 368 sprites with a palette, 32 without, 137 texture images, 8 colour boxes):

- 0x80 colour boxes (`ColorVid`): `DATA`, one record with a uint ARGB colour per frame.
- 0x20 texture tiles (`GroundVid` - map grounds, cursors, many effects): `SURF`, one record:
  short texture count, then per texture short width, short height, (with imageFlags 8 a
  0x300-byte palette - no file has it), int size and the pixels, 2 bytes each: A4R4G4B4 when
  imageFlags has both 1 and 2, otherwise R5G6B5; with imageFlags 4 a height texture follows
  each colour one (int size + 16-bit heights, same size, counted in the texture count, so
  colour textures are the even ones). `DATA`, one record with the tiles: an unknown int
  (uninitialised memory in most files), texture (index into the textures), offsetX, offsetY,
  width, height (the part of the texture), x, y (where it goes in the frame), next (the
  next tile of the same frame, 0 = last) - ints with imageFlags 0x10 (`GroundTile` as in
  memory), otherwise the int and 8 shorts. Frame f starts at tile f. Most images keep many
  frames in one texture (atlases); a map ground (imageFlags 0x35 or 0x25, one frame) is a
  grid of 256x256 textures listed column by column (tile 1 is below tile 0), each tile
  showing the whole texture its texture field names (the colour textures are the even
  ones, so field 2k is the k-th picture). The original converter sorted them: in every
  ground of the game (l01, l02, l05, l08) tile 0 shows the picture `count / 2` (its field
  is the number of tiles) and tile count / 2 the picture 0; `map_tool.py` follows the
  fields both ways. The ground image is drawn centred on the ground object, which stands
  in the middle of the map (512, 384 in l01, 1024, 768 in l05). The loader would look for a
  `SHAD` chunk next;
  no file has one.
- otherwise software RLE sprites (`SpriteVid`, 16- or 32-bit by the screen depth): with
  imageFlags 8 `PAL ` (256 R, G, B triplets, or with imageFlags 0x10 256 B, G, R, A), then
  `DATA` with one record per frame.

A sprite frame (one `DATA` record) is an int size of the rest, short n, n shadow points (3
shorts x, y, z), short top, short height, then each row from top to top + height - 1: runs
of byte skip, byte count and count pixels, ended by two zero bytes. A pixel is a palette
byte with imageFlags 8 - with imageFlags 4 as well the run holds count shorts of height
first, then the count palette bytes - and an R5G6B5 short without a palette. The game's
encoder was canonical: a run covers every drawn pixel up to the next gap, more than 255
pixels continue in runs with skip 0, a skip over 255 is written as (255, 0) runs, the first
and last row hold drawn pixels and an empty frame is top 0, height 0 - so the pixels and a
mask give the same bytes back (all 11264 frames). A run of 0 pixels is a gap only; the original game drew one
stray pixel for it in a sprite with heights, which LocoFix stops (engine.md "A run of no pixels"). A record with size 2 holds the index of
an earlier frame, which is reused (2311 frames); one frame of `vid\344.vid` is cut short.
Frames are ordered by animation (`ANI_...`), then direction, then animation step: frame =
start of the animation + direction x frames per direction + step, where direction =
((angle + 128 / nDir) & 255) x nDir / 256.

WEAP record (0x44 bytes, `Weapon`): 0x00 kind (0/4/8/12/32): the `spriteType` bits of what it seeks to fire at (`Object_FindTarget` 0x449ea0 takes from the map's unit list only a target whose `spriteType` shares a bit with it and has hit points; 0, or a detect range of 0, seeks none - so 4, the guns', takes trains and other units, never a building), 0x04 flags, for train
cars three floats - 0x08 length (px between the car's front and rear on the rails, 48), 0x0c
mass, 0x10 power (a car with power - mass > 1 is a locomotive; see "Trains and rails") - 0x14
detect range, 0x18 weapon range (0 = none), 0x1c aim (floats),
0x20 reload time ms (guess), 0x24 build time ms, 0x28 life time ms, 0x2c ammo (999999 =
unlimited), 0x30 army of created objects (guess), 0x34 initial `BEH_...` (guess), 0x38 icon
frame in `vid\455icon.vid` (`StateBar_SetUnitType`), 0x3c target priority (`Object_IsBetterTarget`: the candidate
whose own weapon has the higher one is taken first), 0x40 float dead zone (`Object_UpdateAttack` fires only at a
target farther than it; the mortars have one). RESTool names 0x2c-0x40 one place off; MODDING-constants.md.

**Editing objects.res** (`tools\res_tool.py`). `unpack <objects.res> <folder>` writes the
chunks as TSV tables (UTF-8, tab-separated, a header row; lines starting with `#` are
comments) and `pack <folder> <objects.res>` builds the file again. Unpack checks that the
tables pack back to the same bytes and refuses otherwise (the Steam file and the one with
the sound fix both round-trip). Columns are the record fields in file order, named as in
`re/types.txt`, with the values as stored in the file (the OBJ table above: speed in px/s,
rotateTime in ms per turn...): ints in decimal, bit fields in hex (`0x...`; decimal is
accepted too), floats in the shortest form that keeps the exact value, `spriteClass` as the
`B_...` name without `B_` (`UNIT`; a number for the classes export.lgc does not name, e.g. 8).

| Table | Rows | Columns |
|---|---|---|
| `objects.tsv` | OBJ, one per object type, in file order (687) | nvid, name, spriteType, spriteClass, flags, moveMask, sizeX, sizeY, sizeZ, maxHp, speed, speedZ, acceleration, deceleration, rotateTime, weaponIndex, damageRadius, damage, linkOffsetX/Y/Z, linkNvid, altitude, unknown_54 (the 28 skipped bytes in hex, empty when zero), nDir, gammaR/G/B/A, scaleX/Y/Z, imageFile |
| `animations.tsv` | the 17-entry arrays of OBJ: one row per object and animation, only those not all zero (10993) | nvid, anim (`ANI_...` without `ANI_`: STAND, STOP_MOVE, GO, START_MOVE, L_ROTATE, R_ROTATE, OPEN, CLOSE, FIGHT, SALUT, STAND_OPEN, LOAD, UNLOAD, WOUND, BIRTH, DEATH, DEATH2; or 0-16), frames, sfx, childForward, childSide, childZ, childNvid, childCount |
| `weapons.tsv` | WEAP (55) | index, kind, flags, length, mass, power, detectRange, battleRange, aim, reloadTime, buildTime, lifeTime, ammo, army, behave, iconFrame, priority, unknown_40 |
| `constants.tsv` | CNST: 26 ints, read into `Options` (`g_options`) by `Options_LoadConstants`, which scales 0, 1, 6, 7, 24 by 0.001 and 2, 3 by 1e-6. Known: 0/1 scroll speed, 2 gravity of shells (the types with flag 2 - Charybdis's mortar's 342 and most others; `Vid_GetVerticalSpeed` 0x44e6b0, `Cannon_Move`), 3 gravity of the two shells with flag 4 (347, 435), 4 hp the repair car gives per second, 5 ammo the arsenal gives per second, 6 speed limit on a broken rail, 9 factory build time unit (guess), 10 unused (DebugMode comes from the .cfg), 13 mouse tip delay ms, 14/15 hp per second regenerated by factories/buildings, 17 time to lay a mine ms, 19 ammo given by a balloon, 24 speed above which collisions and hard stops damage trains | index, value |
| `sounds.tsv` | SFX (164) | index, param (the unidentified byte), file1 ... file8 |

The tables are made from the game's data, so like `re/data` they stay local (unpack them
into `build\`). The repository keeps only changed values, in `game/objects.override/`: TSV
files named like the tables, each with the key columns (`nvid`; `nvid` and `anim`;
`index`) and only the rows and columns that change. An empty cell keeps the value. A row
with an nvid that objects.res does not have adds an object type (the columns it leaves out
are 0 or empty, so it needs at least nDir, the animation frames in `animations.tsv` and an
image; `objects.tsv` is applied first, so `animations.tsv` can give the new type its frames).
VID 938, the side tiles of the state bar, and VID 939, the icons of the editor's bar, are added that way (`game/objects.override`). A row
with the next free index adds a weapon or a sound. `build.py` applies the folder after the
sound fix and prints how many values changed (`res_tool.py
apply <objects.res> <folder> <output>` does the same by hand); an unknown table, column or
key, or a bad value, stops the build with the file and line. For example
`game/objects.override/objects.tsv`:

```
# the small locomotive: more hit points, faster
nvid	maxHp	speed
5	150	200
```

**Map** (`.map`, type `MAP `) - read by `Level_Load`, written by `Level_Save`, chunks in this
order:

| Chunk | Records | Content |
|---|---|---|
| `OBJ ` | 1 | Level-local VIDs as in objects.res (`Objects_Load`). In every mission it is VID 1024, the ground, whose image is `maps\lNN\lNN.vid`; the record goes on after the image file name with the rest of the editor's buffer (uninitialised memory, 816 bytes in l01). |
| `GRPH` | 1 | 20 bytes (`Graphics_ReadMapSettings`): int environment flags (`ENV_...`), 8 bytes gamma, int wind direction and float wind (script `SetWind`). Its presence marks the current format. |
| `HEAD` | 1 | 24 bytes: float width, height, cameraX, cameraY (top-left of the first view), uint time (ignored; the clock restarts at 10 ms; the shipped maps hold the time of the authors' editor session, LocoFix saves 0), int version (10; before 10 the four values were ints). |
| `GRID` | 1 | short ground height per 8x8 pixel cell, row-major, (width/8) x (height/8). Missing or wrong size -> flat. |
| `SPR ` | 1 | Objects, 28 bytes each, until id -1 (`Level_ReadSpr`): int id, int nvid, float x, y, z (ints before version 10), int direction (0-255, 0x40 = quarter turn), int army. Objects are created in this order; the first is the ground. |
| `SPRD` | n | One record per object: int id + what the object's `Action(ACT_RESTORE)` reads; a last record with id -1. |
| `PLAY` | 1 | 4 ints: the Flagman id of each army (0 = none). |
| `GROU` | 1 | Unit groups: member ids and -1 for each group, then a final -1. |

Ids are the object addresses in the editor session that saved the map; while loading they
are mapped to the new objects (`IdMap`, World +0x1e4), so references in commands survive.
Saving skips objects linked to another one (`uplink`: turrets, smoke - their parent recreates
them) and menu objects. SPRD data by class (what `ACT_SAVE` writes):

| Class | Data after the id |
|---|---|
| every object | command count (4) + commands of 16 bytes `act, var1, var2, var3` (`ACT_...`; a stack, the last entry runs first) |
| Unit and derived (classes UNIT, BUILDING, AVIA, CIV_ROBOT, ENGINE, DEPO, CREATURE, BALLOON) | + behave (4, `BEH_...`) + item count (4) + items (2 bytes each, nvids; the factories list what they build) |
| Engine | Unit data + front and rear rail position (16 bytes each: the point's x, y, z and the next point's x, y, z as shorts, distance << 16; `RailPos_Save`) + the ids of the car in front and behind |
| Text | base + behave (4) + source text (zero-terminated) |
| Region | base + 80 bytes (sizes, colours, VID, 6 pairs of object ids) |

In the shipped maps the records are 4 bytes for terrain, objects, rails, decals and plain
sprites, 12 for units, 52 for engines (68 with one command), 84 for regions. After the chunks
`Level_Load` compiles `<map name>.lgc`, binds the script functions `F<nvid>_<ANI>` and
`F<nvid>_DESTROY` (VID event handlers, `Vid.animScript`) and the engine events (`main`,
`TrainNotAmmo`...), and runs the `ANI_BIRTH` handler of every object.

Old format (no `GRPH`, version 6: `menu.map` and `logo.map`, both without objects): `HEAD` =
int width, height, short cameraX, cameraY, uint time (used), int version, then int, 4 gamma
bytes, byte, short (the record has 16 more bytes, not read); `SPR ` entries of 14 bytes (int
id, short nvid, x, y, z, byte direction, byte); `SPRD` read with action 200; `PLAY` (33
bytes in both files) and `GROU` not read.

**Demo** (type `DEMO`): recorded after script `SaveDemo(file)` for the next map loaded,
played when `Level_Load` is given a demo. One record: map file name, uint random seed, uint
start time, then per frame uint game time + the 28-byte mouse state (World +0x230); -1 ends
it. No demos are shipped.

**Editing maps and images** (`tools\map_tool.py`). `unpack <file> <folder>` turns a `.map` or
a `.vid` into text, TSV and PNG files, `pack <folder> <file>` builds the file again, and
`check <game folder>` unpacks and packs every map and image of a game through the disk and
compares the results: all 23 maps and 545 images of the game come back byte for byte (the
Steam folder and the assembled game, about 4 s). TSV files are as in res_tool.py (UTF-8,
tab-separated, `#` comments, floats in the shortest exact form); anything the tool does not
read stays in hex, so nothing is lost. A map unpacks to:

| File | Content |
|---|---|
| `map.json` | the chunk order, `graphics` (GRPH: environment flags, gamma bytes, wind direction, wind), `head` (HEAD: width, height, cameraX, cameraY, time, version; the old format adds the unread bytes as `rest`), `players` (PLAY) and `raw`: the records of chunks the tool does not read, in hex (the old-format PLAY) |
| `objects.tsv` | SPR + SPRD, one row per object in file order: id, nvid, name (from objects.res - only for reading, pack ignores it), x, y, z, direction, army, commands (`act,var1,var2,var3` separated by spaces), behave and items (the Unit data; both empty for classes without it), data (the rest of the SPRD record in hex: engine rail positions, region data) |
| `groups.txt` | GROU, one group per line: the member ids |
| `grid.txt` | GRID, one row of 8x8 cells per line: the ground heights |
| `vids.tsv`, `vid_animations.tsv` | OBJ, the level's own VIDs, columns as `objects.tsv`/`animations.tsv` of res_tool.py plus `trailing` (the bytes after the image file name, hex) |

The object classes that decide the SPRD layout come from objects.res: the one of the game the
map belongs to (found up to three folders above it) or `--objects <objects.res>`. An image
unpacks to `vid.json` (the chunk order, HEAD, the kind and how the files are laid out) and:

| Kind | Files |
|---|---|
| sprite | `frames.png`: every frame in a cell of a sheet (16 columns, cells of the HEAD size, frame i at column i % 16, row i / 16), `frames.tsv`: frame, reference (the frame it reuses; its cell stays empty), shadow (the points as `x,y,z` separated by spaces), raw (a record that is not a whole frame, in hex). With a palette `frames.png` is an indexed image of the palette indices and `palette.tsv` the palette (index, red, green, blue, alpha with imageFlags 0x10; it counts, not the PNG palette); undrawn pixels have `transparentIndex` (an index no frame uses), or, when a sprite uses all 256 (46 files), `mask.png` marks the drawn pixels. `depth.png` (imageFlags 4) holds the 16-bit heights. Without a palette `frames.png` is RGBA (alpha 0 = undrawn). Top, height and the runs are computed from the drawn pixels. |
| texture | `texture_NNN.png` per colour texture (RGBA for A4R4G4B4, RGB for R5G6B5) and `height_NNN.png` (imageFlags 4, 16-bit), or for a map ground one `ground.png` and `height.png` of the whole map, cut back into the textures by the tiles; `tiles.tsv`: tile, unknown_00 (hex), texture, offsetX, offsetY, width, height, x, y, next. The textures of a ground come in pairs - the picture and its height - so the tile of the picture k is the texture 2k (with the wrong number the game cannot blit the height into the z-buffer) |
| color | `colors.tsv`: frame, color (0xAARRGGBB) |

Colours keep their exact values: the 5-, 6- and 4-bit channels are widened to 8 bits by
repeating their top bits, and packing takes the top bits again, so a colour painted in an
editor is rounded down to what the format holds. Indexed images must stay indexed.

The repository keeps changed objects of a map in `game/maps.override/<map name>/objects.tsv`
(`l01` for `maps\l01\l01.map`, `menu` for `maps\menu.map`): the key column id and only the
rows and columns that change, an empty cell keeps the value. A row with an id the map does
not have adds an object (any unused number; it needs nvid, the columns left out are 0 or
empty, behave 0 for the classes with Unit data - engines and regions also need `data`, copy
it from a similar object), a column `remove` with 1 deletes the object. `build.py` writes
such maps into the game from the Steam file with the changes and prints how many values
changed (`map_tool.py apply <map> <folder> <output>` by hand); a bad column, key or value
stops the build. For example (tried in mission 1: the tower left the palace and stood on
the square, the tree grew on the maze):

```
# a tower of the palace moved to the square, a new round tree on the maze
id	nvid	x	y	z
10180224		420	600	70
1	923	520	380	62
```

z is the ground height under the object: the `grid.txt` value of the cell (x / 8, y / 8).

**New maps** (`map_tool.py new <folder> <template.map> [--vid <image>] [--script]`). A map
the game does not have starts as a template: the terrain of an existing map - its ground
object (VID 1024) with the image, GRPH, HEAD and GRID - without the other objects, the groups
and the players; `--script` also writes `<folder name>.lgc`, a mission script that compiles
and runs with the standard scripts (`InitDefault`, the game tactics and the menu) - a whole
mission like the sandbox, with the map editor's blocks for its settings and push lines (see
"Editor mode": `CUSTOM_MAP`, its own texts, the reinforcement, the win and loss checks) - and
its texts (`objectives.txt`, `win.txt`, `loose.txt`, `brief.txt`, `brief.lst`), and `--vid`
points the ground at another image. The script declares the arrays the tactics read
(`start_trains[]={-1}` and the other `start_trains_*`, before `header.lgc`): without them the
defaults of `TrainsTactFunctions.lgc` are 0 and `TrainsTact()` puts an AI train at (0, 0)
(`BUGS.md` F10). The template map shares the ground image of the map it
came from (here `maps\l01\l01.vid`), so the terrain looks the same until a `.vid` of its own
is packed into the game. `--size 2048x1536` makes the map bigger: the ground height of the
cells is flat then, the camera looks at the middle of the map and the ground object moves
to the middle too - the ground image is drawn centred on that object (l01 has it at 512,
384, l05 at 1024, 768), so left at the template's place the picture would be drawn off by
the difference and part of the map would have no ground at all.

**A map made from a mission** (`build.py` `new_map`). A folder of `game/maps.new` may hold `base.json` in place
of the unpacked map (`map.json` and the rest): `{"map": "maps\\l17\\l17.map"}` names a map of the game, and the
build makes `maps\<folder>\<folder>.map` from the player's own copy of it with the folder's `objects.tsv` applied as
`game/maps.override` applies one (the key column id; `remove`, changed columns, new objects). The ground stays the
mission's picture (the map's ground object names it), so the repository holds none of the game's files; the
script, the texts and the other files of the folder are copied as for any new map. `game/maps.new/permafrost` is
such a map (mission 17 for two players, `maps\pvp.lst`), and so is `game/maps.new/cliffwood` (mission 5); their
`pvp_only.txt` keeps them off the custom maps page
(`custom_maps.cpp`: a map of network matches, with no enemy of its own).

**A map to play** - the way the missions do it. `map_tool.py copy <folder> <map> <nvid>` adds
every object of one VID of another map, so the template map takes the rails of mission 1 with
`copy game/maps.new/<name> maps\l01\l01.map 610 --objects <game>\objects.res`. `track` lays a
new line of rails instead: each step of the path must be one step of the rail lattice
(71 px in x and 50 px in y, or their halves) and `--clear` removes the old rails first. The
command validates the geometry the engine needs: each rail must join the one before it the
way `Rail_Action` links rails (see "Trains and rails") - its end at the joint pointing the
opposite way - so a straight run turns only through a curve, e.g. `track
game/maps.new/<name> 70.5,750 141.5,750 212.5,725 283.5,675` (a horizontal rail, a curve, a
diagonal); a horizontal rail followed straight by a diagonal does not link in the game and
is refused. The first and the last point join the rails already there by the same rule (and a
rail that is already there, the same shape at the same place, is refused too), so
a branch starts from a track (`track <folder> 425.5,575 496.5,550 567.5,550` leaves a
diagonal through a curve); a track that goes on past the map edge has negative points, which
go after the options and `--` (`track --z 66 --objects <res> -- <folder> -213.5,1375 ...`;
`--z` because there is no ground under the first rail; a track that continues a rail takes the
height of that rail's point, so it links to a ramp's raised end too). Consecutive steps may not turn sharper than 45 degrees (trains
would reverse at the node), and no rail point may get more than six links, the rails already
there counted (the engine's "Too many links" limit; the rail ends pointing the same way at a
joint share one point, so the limit is per point, not per joint - `rail_point_links`). Every rule
counts the ramps (the rail frames 12-35, one point 11 higher - `rail_of`) and the heights of the
rail points: two rails link only where their points are at the same height. `check-track <map>`
looks at every rail of a map the way the engine links them (checked against the engine's own
links: every point of the 20 missions): a rail laid twice, a rail point with more than six
links, and a joint where several rails end but a rail end has no rail ending the opposite way at
its height (a dead end of two rails, or rails at different heights) - the sandbox and the
editor's tracks pass it; the missions have a few (BUGS.md, Quirks). Every grid cell crossed by a rail
whose ground is at most `FLAT_SLACK` 4 below the track height, or above it (a cutting), is
flattened to the track height and such cells of the one-cell buffer around it are ramped half way
toward it, so there are no cliffs under the track -- the rail sits 4 px below the ground surface,
as in the game's own maps; a rail above the ground (`--z` over the terrain, a track continuing a
raised rail) leaves the ground under it as it is, as the editor's Track tool does (since 2026-11-05;
checked on a copy of POLIGON: a track on its flat ground and one at `--z 88` changed no cell, one
through a hill of 80 cut it to 70 with a ring of 75). Objects go in with
`place <folder> <nvid> <x> <y> --from <a mission map> --objects <game>\objects.res` -- it
copies the object's state (army, behave, items) from the reference map so the level starts.

`game/maps.new/sandbox` is such a map - 2048x1536, a flat ground painted for it (meadow,
gravel under the track, packed earth under the bases) and a track laid out the way mission 5
does it: a factory stands at the dead end of a straight spur that meets the line through a Y
(two curves each way), with a push line from the factory down the spur, and a repair point
stands on a track that trains drive through. The main line runs along the bottom from the
west edge, up the east side and west along the top. The player's base is in the south-west:
the main line comes from past the west edge of the map and goes back past it at the top,
as in the campaign: the reinforcement (VID 5 army 3 locomotive outside the map, `BUGS.md` F12)
is pushed onto the map by the level-entry push line, the level exit lets no train off the map,
and semaphores mark both and the factory exits - red for the way out of the map and into the
factories, green for the way in (checked in the game: the four red posts run animation 10). The factory (direction 128, exit south)
stands at the top of a spur north of the line and the repair point on the west leg of a loop
next to it. Every spur and loop leg meets the line through a Y, so trains reach the loops and
leave them both ways, and the repair point legs are one way, as in mission 5 (north through the
player's, south through the enemy's), with semaphores at their ends. The east line has a passing loop; the enemy factory (direction 0, exit north)
hangs on a spur below the top line, the enemy repair point on the west leg of a loop hanging
from the top line (a Y at each leg, like the player's), and a fort with
two guns stands on the east line below the corner - a gate the trains drive through, so the
player has to break through it to reach the enemy base and destroy it. The enemy (army 1)
patrols the east line and the bottom line with trains (`start_trains`, `TrainsTact`,
`SetCleverEnemyAttack`), more gun trains come from its factory over time (`level_queue_*`),
and the player gets a second reinforcement wave when its train is gone. The queue
(`DepoFree` in `ai_events.lgc`) builds an entry when the enemy factory is free, its time has
passed and fewer than `LIMIT_ATACKERS` trains attack, after rebuilding lost start trains -
so the times are the earliest ones: in a 10-minute game the trains of 240 and 420 s left the
factory at 280 and 456 s. Push lines and patrol
points in the script are screen coordinates (world y minus the 76 of the rail points:
`RailMap_FindNearestDot`), `start_trains_x/y` too (the tactics add the ground height), but
`Action(train, ACT_MOVE, x, y)` of a script takes the world position (`Engine_MoveToPoint`
with screen 0, a 3D search; only the mouse passes screen 1). `#define
SANDBOX_DRIVE_TEST 1` in the script turns the enemy trains off and drives the player's
trains through every part of the track, logging their positions to `error.log` ("DRIVE").

Buildings have 8 directions (nDir 8 for the factory, the repair point and the fort): the shipped
maps turn a factory so that its direction is the way out (0 north, 64 east, 128 south, 192
west), a repair point on its track along it, and a fort is a gate: it stands on the track (0-6
px from it in every shipped map, l10 ... l20), turned along it (0/128 on a vertical track,
64/192 on a horizontal one, 32/96/160/224 on a diagonal), and its guns stand on its wall - at
x +-47, z +92/+93 for direction 0 or 128, at (-32, -24) and (+33, +23), z +93 for 32 or
160. A fort cannot be destroyed: it is a static object without hit points (`U_OBJECT`,
maxHp 0); its launchers (VID 115) are the units. The usual win check `!NoArmyUnits(1)` counts
the VIDs of `ARMY1_NVID_ARRAY` (`constants.lgc`: the trains' cars, the factory 102, the
launchers 115 ...) - not the fort and not the repair point 104.

The main line of a mission does not end on the map: its rails go on past the edge (17 of the
20 missions have rails outside the map), and the point locomotive of the reinforcement (VID 5,
army 3) usually stands out there (l02 at -107, 1327). The script gives the line two push lines
(see "Trains and rails"), the **level entry** - from the point outside the map onto it, with
push_flag 1, so the arriving train is pushed in (l02 `SetPushLine(-107,1203,54,1465,1)`) - and
the **level exit** at the other end, short and pointing into the map with push_flag 0
(l05 `SetPushLine(1952,35,1952,60,0)`), so no train may drive off the map into the hidden end
of the track. **Semaphores** (VID 152 `семафор`, an `OBJECT` with 8 directions, army 0, on the
ground) are posts 16-29 px beside the track where such one-way sections are: a pair either side
of the track at the level entry and at the exit, one at the factory exits and at both ends of the
repair point lines (l05: the pair (82, 1545) and (129, 1544) by the entry, (485, 1198) by the
player's factory line), turned along the track, red or green (below). They only show the way:
no script refers to VID 152, and the semaphores of the rail network are something else - `SetSemaphore(x, y, value, army)`
(231) sets `RailDot.semaphore` of the two nearest points, and 4 + army on both ends of a link
closes it for that army (`RailDot_CanPass`, `Train_Update` stops in front of it). The original's
scripts used it for mines: an armed mine (VID 86, once the repair car that laid it has moved away)
closed its point for its own army, so its trains did not run over it, and its destruction
opens it again (`F086_0`, `F086_DESTROY` in `ai_default_event.lgc`); OpenLocoland's mines close
nothing - every army's trains drive over their own mines (changes.md 463); mission 3 has calls for
its entry, exit, factories and repair points written and commented out. The post has a green state
(`ANI_STAND`, the default) and a red one (`ANI_STAND_OPEN`), with its light (VID 154 halo,
VID 155 spot: green and red); no code ties it to the rails - the map's author sets it: a red
post has the command `10,0,0,0` (act 10 = `ANI_STAND_OPEN`, an animation run as the first
command when the level loads), and 126 of the 188 posts of the missions have it. A post faces
the trains it is for (its direction points at them) and is red where the push line forbids
their way, green where it lets them go: l05's entry pair is red for the trains heading off the
map and green for those coming in, the posts of the factories are red for the trains that would
drive into them, a repair point line has a green post at its way in and a red one for the way
back. Of the 196 posts of the 20 missions, 192 stand within 90 px of an end of a push line
named in the script (the entries 50, the exits 55, the repair points 49 and the factories 29). VID 831 (`указатель стрелки`) is a decorative
switch sign about 50 px from a junction (6 missions), with no code either.

The mission has its own texts: `objectives.txt` (shown at the start, instead of mission 1's
two lines - the script sets `OBJECTIVES_FILE`, `WIN_FILE` and `LOOSE_FILE`, small
backward-compatible hooks in `basefunctions.lgc` and `menuend.lgc`), `win.txt` and
`loose.txt`, and the briefing of the Esc menu: `BRIEF_LIST` names the pages (`brief.lst`:
`brief.txt`, `brief2.txt` with hints, `hiscores.txt`; in the pack's code page, at most 44
characters a line, CRLF; English at the root of a map of the repository and the other
languages in `lang/<code>/game/briefings/<map>/`, a campaign's map in `custom_story/<campaign>/<map>/` there, see "Languages") and `BRIEF_HEADER` the title (ASCII - the script is CP1251), hooks in `menutact.lgc`.
Without them a map shows the briefing and the header of mission `LEVEL + 1`. `HISCORES_FILE`
(hooks in `menuend.lgc`) keeps the map's high score table (`hiscores`, written on a win) and
its page (`hiscores.txt`) in its own folder - without it a win went into mission 1's table
(`maps\l01\hiscores`). `build.py` copies a `hiscores.txt` of `maps.new` only while the game
has not written one. It is won when no enemy unit remains (`!NoArmyUnits(1)`) and lost when the
player has no units and no factory (`IsNoDepo()`). `test_game.ps1 -Map maps\<name>\<name>.map`
starts it in a window (LocoFix's test map, `--test-map`), and `Locoland.exe --test-map
maps\<name>\<name>.map` in the game folder starts it the same way by hand, after the launcher
(window or full screen as chosen there); in a `build.py --dev` build `run_map.cmd` does that too:
a double-click starts the sample, `run_map maps\<name>\<name>.map` any map.

**The custom maps page** (`game/maps/menu.lgc.patch`). "WLASNE MAPY" / "CUSTOM MAPS" opens from
the first row of the OPENLOCOLAND page (below); its previous button (VID 475, also the left arrow
key) and Esc go back to that page. Without the column (no VID 949: "The OPENLOCOLAND page") it is the strategic map's second
page as it was first made: the page buttons of the briefings (VID 476 next, VID 475 previous;
also the arrow keys) lead from the map of the campaign to it and back. It
uses only graphics of the game: the empty picture with the button bar (VID 484, like the help
pages) and, for each entry, the lamp of the in-game strategic map (VID 472, the mission dots
VID 468 would show the name of a campaign mission as their mouse tip) with its title in the
menu font; a click on a row (lamp or title) picks it. Seven rows show the list of maps (title:
`MenuHeader7` of `strings.ini`; without it the English text is shown); without the column
"EDYTOR MAP" / "MAP EDITOR" (`MenuCustomEditor`) is the first row and six rows of the list are
under it. The list has any length and scrolls: the
up and down arrows beside it (the arrows of the player list's difficulty, VID 447/448, as types of
their own, VIDs 940/941 in `game/objects.override`, so their mouse tips say "Przewin liste w
gore/dol" - `MenuVid940AllDir`/`MenuVid941AllDir` - and not the difficulty's; each shows only when
the list goes on that way), the mouse wheel (LocoFix's script function `GetMouseWheel()`, extern
201, `menu_input.cpp`: the engine keeps the wheel's turn in the mouse state but no script function
read it), the up and down keys and Page Up / Page Down. The entries come from `maps\custom.lst`
(ASCII, CRLF), two lines per map - its folder in `maps\` and its title -, which LocoFix writes
from the folders of `maps\` each time the page is made (the script language cannot list a folder:
"Map files" below); the menu shows what the list holds. A map shows its
briefing pages (`maps\<folder>\brief.lst`) under its title, with a previous button back to the
list on the first page (a page file longer than the box's 14 lines goes on to the next page, as in the
Esc menu: editor.md "Back to the editor", `briefing_pages.cpp`), and the start button loads `maps\<folder>\<folder>.map` the way a
campaign mission starts. The column's MAP EDITOR button (and "EDYTOR MAP" without the column)
calls `StartEditor(map)` in `menu.lgc`, the one place the menu starts the editor from: fade, music off, then LocoFix's `StartEditorMode` (extern 200)
starts the game again in editor mode on `maps\template\template.map`, which opens as a new empty
map (see "Editor mode", "The map the editor starts on"). Each map row has an "edit the map" icon
right of its title (VID 945, `Custom maps edit`: the hammer and the wrench of the state bar's atlas,
VID 455 frame 2, as the page's green glyph, made by `patch_data.make_custom_edit_icon` into
`vid\945edit.vid`; dim, lit under the mouse as the lamps are - STOP_MOVE / START_MOVE -, its mouse
tip "Edytuj mape" / "Edit the map", `MenuVid945AllDir`), which starts the editor on that row's
`maps\<folder>\<folder>.map` - POLIGON too, which the editor then saves only under a name of its
own. Its column is not part of the row: a click there is the icon's (`MenuVid()` 945, the row by
its y), the rest of the row still shows the briefing.

`CUSTOM_MAP` (the map's own file, `#define CUSTOM_MAP "maps\\SANDBOX\\SANDBOX.map"` before
`header.lgc`) marks a map that is not a campaign mission, hooks in `menuend.lgc` (the root and
the `lang/pl`, `lang/en` versions), `menutact.lgc` and `initdefault.lgc`: a win does not
unlock the next mission (`l<player>`), does not write the mission score `s<player>l<LEVEL>`,
the rank or the hall of fame (`maps\hiscores`) - the end screen shows the map's score, its own
high score table (`HISCORES_FILE`) and the player's unchanged total; "restart the mission" in
the Esc menu loads the map itself instead of `maps\l<LEVEL+1>`; and `InitDefault` sets the
menu's `return` flag to 2 instead of 1, so the main menu comes back on the custom maps page
(an older menu reads 2 as 1). The sandbox and the template define it. Checked in the game
through the menu: the page, POLIGON's three briefing pages and back, the sandbox loading from
its start button and its script compiling, the restart in its Esc menu, "EDYTOR MAP" loading
the template, mission 1 starting from the first page after a visit to the second, and the
page opening at the menu's start when the flag matches, and - with the player data in
HKCU (`BUGS.md` F15) - the return: after the sandbox, "Wyjdz do menu glownego" of its Esc menu
opens the main menu on the custom maps page, and so does a new start of the game straight
into `maps\menu.map` after a run of the sandbox (the flag 2 read from the registry).

**The OPENLOCOLAND page** (`game/maps/menu.lgc.patch`). OpenLocoland's own part of the main
menu, made to look like part of the original. The menu's picture (VID 465, `vid\465back.vid`)
gets a short second column of the machine left of the game's own, level with its top, with four
sockets (`patch_data.make_menu_background`, at build time from the player's picture: its top with
the first socket, the third socket's piece twice and the last socket with the foot, 80 px to the left,
each row from where the game's column's left edge really is - no chips of the wall it was cut from
-, its light scaled to the wall it now stands on; the valve beside its top is copied whole and its
pipe runs on into the game's column, whose elbow there becomes a straight pipe). A picture it does
not know is copied as it is. The four buttons are VID 949 (`Menu OpenLocoland buttons`,
`vid\949olbutt.vid`, `patch_data.make_menu_buttons`): the game's round button (VID 467) without its
sign - each look's disc the median of its seven directions, the sign's pixels filled in from around
-, with a sign of our own drawn in its colour (the brightest for the lit looks, the darkest for the
unlit, dim and blurred for the disabled one; lines about two pixels wide with soft edges, drawn four
times as big and reduced, all inside the disc's rim, as the game's signs), top to bottom: direction 0
an "OL", 1 a hammer and a wrench, 2 two arrows, 3 a cog; the five looks (STAND, STOP_MOVE open page,
GO under the mouse with the game's click sound, START_MOVE, OPEN off) are the game's, one frame
each, frame = look * 4 + direction. Their mouse tips are `MenuVid949Dir0`-`3` of `[MouseTips]`. OL
opens this page, MAP EDITOR starts the editor on the template, MULTIPLAYER opens the MULTIPLAYER page
(below); MODS opens the MODS page (below); the button of the page shown is lit as the game's are
(`EnableButtons`: 467 for the game's pages, 949 direction 0 for this page, its custom maps and
campaigns, 3 for the MODS page), all are off with no player, and Tab goes on from EXIT to OL and
MODS. The menu's states 8 (`MENU_MODULE`), 9 (`MENU_CAMPAIGNS`) and 10 (`MENU_MODS`) are ours, with
titles `MenuHeader8`-`10`. The end screen after a mission (`menuend.lgc`) is drawn on the same picture: there the
four stand off (`act_menudisable`, the game's lit glass with the sign faint) beside the game's own buttons, which
it shows off but one - until 2026-12-10 the side column's sockets were empty black holes there (the maintainer's
wish: ours lit when inactive as the game's are).

The page is the custom maps page's empty picture (VID 484) with two rows of lit lamps (VID 472):
CUSTOM MAPS and CUSTOM CAMPAIGNS (`MenuModuleRow0`-`1`), the players' own maps and campaigns (below,
"Campaigns"). A click on a row opens it; up and down (or the wheel) choose a row, shown
white, and Enter or Space opens it. Until v0.2.14-beta.4 CAMPAIGNS was a text page (`maps\campaign.lst`,
`maps\campaign1.txt`) that said there were none yet; `build.py` removes those two files (`OBSOLETE`). The thanks are in Credits
alone, not on this page: `maps\thanks.lst` lists the thanks pages after `maps\menu5.lst`'s
(`CreditsPage`, `MenuPageCount`), so they turn like Credits' and the previous button goes on into
the game's credits. They are written at build time by `tools/thanks.py` from `lang/thanks.txt`, the
one list of thanks - the author's opening words (the first page, edited there), then the nicks and
what each gave, in English and in the packs' languages (what a language does not have is English;
words longer than a page go on to the next one) - which the README's "Thanks" is printed from too
(`tools/thanks.py --readme`): pages of the game's own format, at most 14 lines of 44 characters,
CRLF, the pack's code page, the nicks white (ESC 07 ... ESC 02) and in their own letters, the
rest in capitals; English in the root's `maps\`, a pack's own in `lang\<code>\maps\`.
`check_lang.py` checks their letters against the packs' fonts, and their lines and widths against the
page. Credits and Help also turn with Page Up / Page Down and the mouse wheel.

The MULTIPLAYER page (`MENU_MULTI`, 11; the side column's third button) starts a network match over the LAN, one
game hosting and the other joining (`src/LocoFix/lan.cpp`, `docs/dev/lockstep-design.md`). It is one of its pages at a
time, rows of text on a page picture of its own (VID 964: VID 484 without its bar) without lamps - a button in
brackets, the row chosen white: HOST GAME and JOIN GAME; HOST GAME's page (the game's password - 10 to 32
characters -, the port, 7790 at first, the map of `maps\pvp.lst` or one switched as a match map, the speed 0.5-2.0 and the money at the start 0-20000
by 50, left / right, then HOST); while it waits for the other player (this machine's addresses with the port, the
map and the money, CANCEL); JOIN GAME's page (the host's address - an IP or a name, `:port` when it is not 7790 - and
the password, then JOIN). The password, the port and the address are typed into LocoFix's own fields, each on a
field drawn as the player page's name fields (VID 965, `Menu text field`: the page's picture under it darkened;
`patch_data.make_menu_field`), on a page picture of its own without the bar at the bottom (VID 964,
`patch_data.make_menu_page`), and a text that is not a row to choose starts left of the lamps' column (`LanFocus`,
`LanField`): the engine's `GetKey` gives arrows and signs the same numbers. Why a try failed (a wrong password, no
answer, another version, a map the joiner does not have) is in the page's last three lines. When the two games
have proved the password to each other the game starts again into the match, whatever page is open (`MultiTick`),
and after the match it comes back to this page with how it ended (LocoFix `--mp-back`). Up / down and the wheel
choose a row, Enter does it, Esc goes a page back. The functions are LocoFix's externs 91-94, 186-187, 189-191 and
219 (`lan.cpp`): numbers no script of the game names, not even in a comment. The texts are `MenuHeader11` and
`MenuMulti*` of `[strings]`.

The MODS page (`MENU_MODS`) lists the mods LocoFix found when the game started (the folders of
`mods\` with a `mod.ini`: `src/LocoFix/mods.cpp`, `docs/dev/mods.md`) through three
script functions of LocoFix: `ModCount()` (extern 224), `ModName(n)` (225, the n-th mod's name in
the pack's code page, with "(with the map ...)" after it for a mod a map brings along, cut to 25 letters with "..."
at its end - the name column, up to the state's, is 214 px: 26 letters of the menu font) and `ModState(n)` (226: 1 in use, 0 not loaded, 2 not loaded because the
launcher's Mods box is off). Each row is the custom maps page's: a lit lamp for a mod in use, its
name, and its state at `MODS_STATE_X` (`MenuModInUse`, `MenuModOff`, `MenuModNotLoaded`); seven rows
at a time, scrolled by the arrows (VIDs 940/941), the wheel, up / down and Page Up / Page Down. The
page's last line says what to do when there are none (`MenuModsNone`), when they are off
(`MenuModsOff`) or when one was not loaded (`MenuModsWhy`: `logs\mods.txt` says why). The page only
shows; mods are switched in the launcher.

**Campaigns** (`src/LocoFix/campaigns.cpp`, `game/maps/menu.lgc.patch`, `initdefault.lgc.patch`,
`menuend.lgc.patch`). A campaign of the players is one folder of `maps\custom_story\`, the one folder of
all campaigns (the maintainer's name for it, 2026-12-09): it holds `campaign.ini` (UTF-8, its `[campaign]`
section), and each of its maps is a custom map in a subfolder - `maps\custom_story\<campaign>\<map>\<map>.map`
with its script, texts and `brief.lst`, whose paths name that folder
(`maps\\custom_story\\alternative_story\\SHEN-KA-DOO\\...` in the script). `title=` is its
name (`title_<code>=` a pack's own; shown in the menu's capitals), `places=` the number of missions
planned, `map<n>=` the folder of mission n's map and `by<n>=` its author's nick; a place without a map is
not made yet, and `places` is at least the last `map<n>`. The game ships one, `alternative_story`
(`game/maps.new/custom_story/alternative_story/`: `build.py` copies each folder of `maps.new/custom_story/`
with a `campaign.ini` as a campaign and packs each of its subfolders as one of its maps; a folder of
`maps.new` itself with a `campaign.ini` stops the build): Alternative Story, ten places, the first
`SHEN-KA-DOO` by owczar (below, "A ground on a campaign mission's ground"). A campaign folder copied into
`maps\custom_story\` by hand is found as any is. `custom_story` is not a map: the custom maps page does not
list it, the editor does not save, rename, delete or import a map under that name (`game_folder`,
`map_name_problem`: `NameCampaigns`), and a map of a campaign is not a single custom map anywhere in it.

**Campaigns at the old place.** Up to v0.2.15-beta.1 a campaign was a folder of `maps\` itself
(`maps\alternative_story\`). Such a folder - a campaign a player copied there by hand - is still found and
played from there (`campaigns.cpp`, `old_place`; its paths name `maps\<campaign>\`), unless
`maps\custom_story\` holds a campaign of the same folder name: one name is one campaign, the new place's
(`LocoFix.log`: "maps\x is not listed - maps\custom_story\x has the campaign of that name"). A campaign is the
player's by its folder's name, not by its place - the progress `c<player>_<campaign>`, the menu's `campaign`
and the random way of its page are keyed by that name -, so a campaign moved from the old place to the new
one keeps every mission won. An update over an install of v0.2.14 or v0.2.15-beta.1 (`build.py` `clean_up`,
`move_old_campaigns`) installs Alternative Story at the new place and removes the old
`maps\alternative_story\` only when it holds nothing but the files the last install's record lists (Setup's
own: `files` of `OpenLocoland.json`) and the high score tables, which are copied first to the same map's folder
at the new place when it has none (`SHEN-KA-DOO\hiscores`, `hiscores.txt`; a table the new place has already,
another one, keeps the old folder). A file the record does not list - the player's - keeps the whole old folder
as it is (the log says which: "kept maps\alternative_story\: ..."); it is then not listed, as above. A build
without a record (`build.py` into a developer's folder) leaves the old folder as it is. The language packs' old copies
(`lang\<code>\maps\alternative_story\`) go as any file of a pack the build no longer writes.

**How long a campaign's names may be.** Every file of a campaign's map is opened by its path -
`maps\custom_story\<campaign>\<map>\<map>.lgc` (and `.map`, `.vid`, `.mods`, the texts), relative to the game
folder, and a pack's own text with `lang\<code>\` in front (`language.cpp` `redirect`). No buffer of a fixed
size holds such a path on the way: the engine keeps file names as its `String` (`Level_Load`, `Script_Load`,
`World_LoadVid`'s image file, the script's strings; the lines of `brief.lst` are read in chunks of 255 to any
length, `String_ReadFileLine`), LocoFix as `std::string`. The limit is Windows' own: the game opens files through
the ANSI calls (`CreateFileA`, `fopen`) without long paths, which take a whole path - the game folder included -
of at most 259 characters. A map's name is at most 64 characters (`plain_name`; the editor's names,
`map_name_problem`); a campaign's folder name has no limit of its own. With a campaign and a map of 64
characters each, the longest path under the game folder is 217 characters (`<map>.mods`; the `.lgc` 216), so a
game folder of up to 42 characters with its backslash (Setup's default, `C:\Users\<name>\Games\OpenLocoland\`,
is 35 with a user name of 6) takes them; a pack's text of such a
map is not a problem, its file names being short (`objectives.txt`). Past 259 the file is not found, as if it
were not there: the campaign's page shows the mission as not there and says why ("This map is no longer in the
maps folder", `map_folder_problem`), and a pack's own text past it is read in English (its copy not found).
Checked in the test rig (a game folder of 28 characters): a campaign and a map of 64 characters (the `.lgc` at
244) and a campaign of 79 (the `.lgc` at 259) were listed, started from the page and their scripts compiled; a
campaign of 82 (the `.lgc` at 262) was listed, and its mission said "not there" with that reason.

The menu's script cannot list folders nor read an ini: it asks LocoFix (the hook of `Script_CallExtern`,
`restart.cpp`) - `CampaignCount()` (extern 234: looks through `maps\` again, the folders with a
`campaign.ini`, by title), `CampaignPlaces(n)` (235) and `CampaignText(n, m, what)` (236), which the
menu's small functions name: `CampaignFolder(n)` (what 0), `CampaignTitle(n)` (1), `CampaignMission(n, m)`
(2: the folder of mission m's map, "" for a place not made), `CampaignMissionTitle(n, m)` (3: the folder's
name in capitals, as a custom map's title), `CampaignMissionAuthor(n, m)` (4: the nick in its own letters,
white - ESC 07 ... ESC 02 around it, as the thanks pages show nicks; the engine's `Text_Draw` takes ESC and
a font VID in any text), `CampaignMissionProblem(n, m)` (5: why it cannot be played - `map_folder_problem`,
the custom maps page's checks: not there, no ground image, no script ...) and `CampaignMissionMap(n, m)`
(6: its `.map`); the map page's `CampaignLayout(n, i, what)` (237) and `CampaignShown(n, page, won)` (238)
below. An extern's number is a byte of the bytecode (0x41-0xfe) and `export.lgc` declares most of
65-254 for the engine: 232-238 are free, 240-254 the engine's own (`FirstTrain` 240, `SetPushLine` 243 ...).
A first build took 240-250 and the menu's script stopped at its start ("'return' stack error", then a
crash in `Script_CallFunction`): the engine's `FirstTrain` answered there, not LocoFix.

The page (`MENU_CAMPAIGNS`, `CreateCampMenu`) is the custom maps page's picture (VID 484). First it lists
the campaigns, rows of the custom maps page's lamps `CAMP_DY` (18) px apart from `CAMP_Y`, each with its title
and the player's places won of all (`1 / 10`); a click on a row, or up / down / the wheel (the row chosen white)
and Enter or Space, opens one. A campaign opens as the game's strategic map shows its twenty missions
(`CreateLevelMenu`: the picture VID 482 with the way and its dots painted in, a point VID 468 of direction n on
each dot at `xmaps` / `ymaps` of `maps_create.lgc`, drawn by hand; won as it stands - green -, the next one lit
- `act_menustandup` -, the others off - `act_menudisable` -, the mission's name as the mouse tip
`MenuVid468Dir<n>`, a click opening its briefing). The header is the campaign's title, and its missions are
points on a way across the page, laid out by LocoFix from their number (`CampaignLayout`, extern 237;
`campaign_way.h`, the code `tools/test_campaign_way.py` checks and draws without the game):
- a page holds at most `PAGE_POINTS` (20, as the game's map); more places take as few pages as hold them,
  sharing the places evenly: a second page from 21 places, a third from 41, a fifth from 81 (24 places 12 and
  12, 41 places 14, 14 and 13), so no page is a stub of one or two;
- the way winds freely across the map as the game's does (the maintainer's words of 2026-12-03 evening, "jak w
  oryginale" after a first version of even rows, then "bardziej wygładzone jak w oryginale" after a second of
  Catmull-Rom curves with kinks): the map's area (x -165 to 165, y -68 to 74 from the picture's centre) is cut
  into about a quarter more cells than the way needs (46 to 90 px: big ones for few missions, so the way spreads
  over the whole map); a random walk through the cells, never into one twice (a depth-first search that backs out
  of dead ends, a cell with fewer free neighbours first), from a corner; the cells' centres, each moved up to 0.22
  of a cell at random, are the control points of a clamped cubic B-spline - which runs between them, not through
  them, so the walk's corners become round bends -, eased once more (each sample the mean of its neighbours 15 px
  either side, twice); the missions lie along that finished curve at slightly uneven distances (0.8 to 1.2 of the
  mean), the first close in its corner, the last at the way's end, at least 110 px from the first - the curve is
  never bent to reach a point;
- every try is measured on the curve sampled every 3 px, as the game's own way was measured from its picture
  (radius 20 px at its tightest 5 %, 52 px typically, 8.5 px at one spot; 25 px between neighbouring stretches,
  centre to centre). Kept always: no bend tighter than 15 px (the circle through the samples 9 px either side),
  no two stretches nearer than 27 px (samples more than 86 px apart along the way) - so it never crosses itself -,
  the curve inside the area, no two points nearer than 24 px, the way nowhere within 12 px of a point but where
  it runs into it. Kept as well as 300 tries can (the try that breaks it least is taken): no straight stretch (a
  radius over 220 px) longer than 55 px, the way over at least 80 % of the area's width and height. The random
  numbers are seeded from the campaign's folder name (small letters) and the page (FNV-1a, xorshift32), so a page
  looks the same at every start and on every machine, and another campaign or page gets its own shape;
  `test_campaign_way.py` lays out 1-100 places for five names (1500 pages) and checks them again, with each
  point's tip (below);
- the line is the game map's: one continuous line (dots of VID 971 every 2 px, about 3 px wide, of the core
  colour of the game map's way - 46,166,6; `patch_data.make_campaign_way`, no picture of the game), stopping at
  each point's rim (the point is drawn over it). VID 971 has `moveMask` 0, so the menu never takes a dot for the
  item under the cursor (`Menu_Update`: the first item whose box holds it, of the highest z) and none hides a
  point's tip.
The points are VID 970, VID 468 as a type of its own (its picture and looks) so their mouse tips are the
campaign's: LocoFix answers `[MouseTips] MenuVid970Dir<n>` (`campaigns_tip`, the hook of
GetPrivateProfileStringA of `mods.cpp`; the engine asks for a tip each time it shows one,
`World_GetMouseTipText`) with the mission's number and title, as the game's map names its missions
(`CampaignTip`: "Mission 1: SHEN-KA-DOO") - the menu tells LocoFix what it shows (`CampaignShown`, extern 238: the
campaign, its page, the places won). The engine puts every tip 5 px right of the cursor and 10 px above it,
pushed left only at the screen's edge (`MouseTip_Update`): over the page's points it lay on the line under the
map and ran out of the page (the maintainer's word: "nachodzenie tekstów"). So a tip just made over a point is
moved (`campaigns_tip_place`, through `interface_texts.cpp`'s hook of `MouseTip_Update`; the place itself is
`campaign_way::tip_place`): held inside the page's map and never over its own point (13 px clear of the point's
lit sun), it takes the place, right above or below the point or slid sideways or up to 36 px further off, that
covers none of the page's other points and the least of the line - right above the point when nothing is in the
way. It never covers its point, the line under the map or the page's frame; `test_campaign_way.py` checks that
with a long tip (190 px, "Misja 10: jeszcze nie zrobiona") on every page and counts what such a tip still hides:
on a crowded page (20 points) there is sometimes no room clear of every other point. States: won as the
game's (`MenuCreate`), the next one lit, one further on or whose map is not in its folder off; a place not made
yet is a ring of the way's colour on the way (VID 972, its tip "Mission 2: not made yet"), not a point. Under
the map, below a clear band (the area ends at 74, a point's sun at 84, the line's letters begin at 98), one
line (`CAMP_INFO_Y`): the mission chosen - the mouse over its point, up / down / the wheel; Enter or Space opens
it - with its number and, when the mouse chose it (its tip says the title), `BY` (`MenuCampaignBy`) and the
author, else its title; `WON` or `NOT THERE` at `CAMP_STATE_X` and the custom maps page's edit icon (VID 945,
at `CAMP_EDIT_X`) that opens its map in the editor (`CampEdit`, `StartEditor`); in its place why the mission
last picked cannot be played (`MenuCampaignNotMadeWhy`, `MenuCampaignLockedWhy`, a problem of
`CampaignMissionProblem`). The progress (`MenuCampaignProgress`: MISSIONS WON: 1 / 10) is in the middle of the
button bar, where a briefing has its start button; on the list, the line says when there are no campaigns
(`MenuCampaignsNone`). Nothing of it runs into the next: a mission's title is at most 24 letters
(`clean_title`), a nick is cut to 16 with "..." (`nick_text`), the campaign's title in the header to 20 big
letters, and `check_lang.py` checks every pack's words against their places (`CAMPAIGN_WIDTHS`: a state 8 before
the icon, the progress 18 with " 100 / 100" after it in the bar's middle, ...).
More pages turn as the briefings' do: the next button (VID 476), the right arrow and Page Down on, the previous
button, the left arrow, Page Up and Esc back - from the first page to the list, from the list to the
OPENLOCOLAND page. A click on a point (or Enter) opens its mission's briefing (`brief.lst` of the folder
`CampaignText(n, m, 7)` names, `maps\custom_story\<campaign>\<map>`,
`SetMenuBriefState(-2)`, paged as a custom map's), whose previous button on its first page goes back to the
map with that mission chosen, and the start button loads the map as a custom map is loaded; a map gone
meanwhile sends the page back with the reason. The page is made again when `maps\` changes while it is open
(`CustomMapsChanged`). `campaign.ini` may give a mission's own point (`point<n>=x,y`, from the picture's centre,
-165 to 165 and -68 to 74, the map's area), which the way then passes through, a smooth curve through all of the page's points; a picture of the campaign's own instead of the
empty page (`picture=`) is kept for later and not read yet.

A mission knows it is a campaign's from its path. Every level's load passes LocoFix's
`custom_maps_level_guard` (the `Level_Load` wrapper), which looks the path up (`campaigns_level_loading`:
`maps\custom_story\<campaign>\<map>\<map>.map`, or `maps\<campaign>\...` of the old place, of a folder with a
`campaign.ini` whose `map<n>` names it) and keeps
the campaign and place until another level than the menu loads; the guard compiles such a map's script
first, as a custom map's (`custom_folder_of`, `campaign_map_folder_of`). The map's script defines
`CUSTOM_MAP` as any custom map's, so its high scores are its own and the game's progress and scores stay
as they are, and `InitDefault` (`initdefault.lgc.patch`) asks `CampaignOfLevel()` (232) and
`CampaignMissionOfLevel()` (233): for a campaign's mission it writes the campaign and the place into the
player registry (`campaign`, `campaign_place` of `SOFTWARE\Gromada\steam\Players`) and the menu's
return flag 3, for any other custom map 2 as before. A win - `ImmediateWin` and `InstantWin` of
`menuend.lgc`, the root's and the Polish and English packs' - calls `CampaignWin()`, which sets the
player's progress `c<player>_<campaign>` (the places won in order: 1 after mission 1) to the place won
when it was lower; the game's own `l<player>`, `s<player>l<n>`, `r<player>` and its hall of fame are not
touched. The menu, started with the flag 3, opens the page on the campaign of `campaign` (a loss, Esc's
"exit to the main menu" and a win all come back so); with a script error the menu is opened by LocoFix
(`CustomMapScriptError`) and `CampaignOfLevel()` still names the campaign, so the page says why there.
Deleting a player deletes its `c<player>_<campaign>` of every campaign found (`DeletePlayer`). The
editor opens a campaign's map as a custom map (File > Load, the edit tools, Run the level), but treats it
as a map of the game (`game_folder_map`: `campaign_map_path`): Ctrl+S proposes a name of its own, it is
not exported, renamed or deleted, and a campaign folder's name is not a name for a new map
(`map_name_problem`, `NameCampaign`). Not built: a campaign's own first pages (a `brief.lst` of the
campaign folder), editing a campaign in the editor, a campaign's own picture (`picture=`), more than 100
places (`MAX_PLACES`) and more than ten campaigns on the list (it shows the first ten).

**A ground on a campaign mission's ground** (`map_tool.py cut-base`). A map started in the editor on a
mission of the game keeps part of that mission's ground picture as it was: owczar's Shen-Ka-Doo began on
mission 1's (the gear's garden, top left; 375927 of its 1024 x 768 pixels are mission 1's, colour and
height alike, 48 % of it and 6 % of the map's 2560 x 2304; the rest is painted with the editor's
textures). That piece is the game's own picture, which the repository does not hold ("What must not be
shared", release.md). So the repository keeps such a ground without it: `cut-base <vid folder> <base.vid>
<its game path>` makes those pixels 0 in `ground.png` and `height.png`, marks them black in `base.png`
(1 bit; white the author's own) and names the picture in `vid.json` (`base`, `baseX`, `baseY`); `pack`
(and `build.py`, from the game it builds) takes them again from the player's own `maps\l01\l01.vid`
(`fill_base`), so the `.vid` comes out byte for byte as the author's (checked for the original and the
fixed one: `cmp` equal). `maps\l01\l01.vid` is the same file in every edition we know
(`tools/editions/*.tsv`: one SHA-256).

Without VID 949 (`patch_data.make_menu_buttons` refuses button pictures it does not know; `build.py`
says so) the menu has no column buttons and works as before the page: the custom maps page is the
strategic map's second page with its editor row (`ol_buttons` in `menu.lgc`).

**Map files** (`src/LocoFix/custom_maps.cpp`). A custom map is a folder of `maps\` that holds
`<folder>.map` - with its script `<folder>.lgc`, its texts, `brief.lst` and, with a picture of its
own, `<folder>.vid` (and the editor's `<folder>.lakes`, the ground under its lakes - editor-ground.md "The ground
under the lakes" -, and `<folder>.band`, below; the game reads neither); nothing else makes it one.

Where a map lies (`src/LocoFix/maps_place.h` / `maps_place.cpp`, maps-folders.md): the players' maps have a folder
of their own, `maps\custom_maps\<name>\`, and a map's name is its address - its files, the lists, the match and the
logs say `maps\<name>\...` wherever the folder lies, and the game finds it in `custom_maps\` when it is there, else at
`maps\<name>\` (a map not moved there yet: both places are listed, and of one name in both the one in `custom_maps\`
is the map). Every new map goes into `custom_maps\` - File > New's first save, Save under a name, Rename, Import, a
zip's map; a map already at the old place is saved where it lies. Placed: the exe's `CreateFileA` and `MoveFileA`
(every open of the engine, the scripts' `FOpen` / `FCreate`, `Level_Save`), LocoFix's own file calls (its import
table: the `...A` functions and the wide ones, the C runtime's `fopen` with them), and the two script functions whose
file DirectShow opens itself, `PlayMusicFile` and `PlayMovie` (`script_safety.cpp`). Never placed: the game's own
folders by their names (the missions `l01` ... `l20`, `script`, `outro`, `template`, the scratch, `custom_maps`,
`custom_story`, `editor_help`, `.zips`) and a folder whose old place is marked as the game's (`editor_new.txt`,
`pvp_only.txt`, `campaign.ini`). The maps of the release - SANDBOX, PERMAFROST and CLIFFWOOD, their folders and
files in capitals - lie in `custom_maps\` too since changes.md 665 (directly in `maps\` up to v0.2.15-beta.4) and are
placed as any map: their paths stay `maps\<NAME>\...` (any case the same), a language pack keeps their texts at
`lang\<code>\maps\<NAME>\` (the
pack's copy is looked up by the name's path), and the lists `pvp.lst` and `custom.lst` lie there with them. An older version finds a map of
`custom_maps\` once the folder is moved back into `maps\` (its bytes are the same). Since 2026-12 (GitHub issue #26).

`<map>.band` (since 2026-12-16; `src/LocoFix/ground_rows.h`, editor-ground.md "The map's frame"): the editor's rows of
ground past the GRID's last row, the strip the picture shows between the last row's ground and the frame. Little endian:
the magic `OLBAND1\0` (8 bytes), the GRID's width in cells (u32), the rows (u32, 1 to 51), the hash of the map's GRID it
was written with (u64: starting from 1469598103934665603, for the GRID's width, its height and each cell as a whole
value v in turn, hash = (hash xor v) x 1099511628211 - the one `<map>.lakes` holds), then rows x width heights (i16, 0-400), a row at a
time from the one next to the last GRID row. Written after a save only when the rows differ from the ones a map without
the file gets from its picture (each cell's middle that a column of the picture shows, read from the frame up - a pixel
of depth 1026 + 8z in screen row r shows the point at y = r + z -, takes the level shown there; a cell none shows takes
the level of the nearest one shown above it in its column, the last GRID row's when none is), deleted when they do not; a file of another
width or GRID, cut short, too long, of another magic or with a height out of 0-400 is not read (LocoFix.log says which).
Map size writes the resized map's own. An older LocoFix and the game leave it alone; it goes with the map in the
exchange's package and the mods' zips. The page lists every such folder, however it came
(saved in the editor, imported, copied in by hand, renamed in Explorer), but the campaign's `l01` ... `l20`,
`script`, `outro`, the template and the editor's scratch (`_new*`, `_run` and `_run2` ..., a folder marked with
`editor_new.txt`): the menu's script calls LocoFix's `ListCustomMaps()` (extern 204, free in
`export.lgc`) in `ReadCustomList`, which writes `maps\custom.lst` anew when it changed - POLIGON
first, then the maps by their titles from A to Z, case ignored (two of one title by folder name; before
2026-12-10 the maps kept the order the list had them and only new ones came after by folder name, which a
page of many maps could not be searched by - paulevs's suggestion on the project's Discord); a folder is written
as spelled on disk and compared without case, so a map is never listed twice and a folder that is
gone leaves the list. A custom map has one name: its title is its folder's name in ASCII capitals
(`clean_title`: no quotes or backslashes, at most 24 characters - the menu's font, the same list in
every pack), and the editor writes the same into the script's `// title:` line and `BRIEF_HEADER` (the
briefing's header, the Esc menu's first page) on every save of the map, under a new name or its own,
on a rename and an import (`custom_map_retitled`); Mission settings shows the two read-only. Only
POLIGON's title is read from its script (`// title:`, else `BRIEF_HEADER`); POLIGON, the template and
the campaign keep the titles of their scripts. Two maps whose names give one title show as TITLE,
TITLE 2 .... Before, the title was the script's alone, and a map saved under a name of its own kept
the new map's default (the user's `small winter lake` and `SandStand` showed MYMAP and MYMAP 2,
`Guarded Highground` NOVA MAPA): a save replaced only the placeholders TEMPLATE, POLIGON and the
pack's NEW MAP, a rename only a title that was the old name, and Mission settings let the title
differ from the name.
While the page is open, `CustomMapsChanged()` (205: a change notification on `maps\` and its
subfolders - a file or folder added, removed or renamed) makes the page again, so a folder copied in
or deleted shows at once. Before a row's briefing, its edit icon or the briefing's start button,
`CustomMapProblem(folder)` (206: the reason in the pack's words, in capitals, or "") checks the map:
gone, its folder's name not ASCII, the `.map` unreadable, its ground image or its script missing; the
reason shows on the line under the list (`CUSTOM_MSG_Y`; a reason longer than the line's 44 letters - a map that
waits for its mods, mods.md "Mods a map brings along" - in lines of 44, as the script's error, with the list a row
shorter: `CUSTOM_MSG_CHARS`, `custom_maps.cpp` `MESSAGE_WIDTH`; until 474 it ran past the panel's right edge) and
the page is made again, so a ghost
leaves it - before, a row of a missing folder showed an empty briefing and its start left the game on a
black screen (the user's `custom.lst` had kept `map1` after the folder became `point`). Any level
whose `.map` is not there loads the main menu instead (`custom_maps_level_guard` in the `Level_Load`
wrapper of `frame_limit.cpp`), and so does a custom map whose script does not compile, played outside
the editor - the page then says why, the compiler's first error under the list (editor.md "A script
that does not compile"). A map whose ground image is missing plays on a black ground, so the
page refuses it, and the editor says so in the status line and asks before saving it: the engine
holds a black ground of its own then, which a save does not write - the saved map has no ground at
all (checked: a copy of `village` without its `.vid`, saved: 164 objects instead of 165, no OBJ; the
user's POINT lost its picture so, `point.vid` lying unused next to it).

A folder whose files or paths carry another name - `maps\<new>\<old>.map` (the only `.map` of a
folder without `<new>.map`), or a script whose `CUSTOM_MAP` names `maps\<old>\` - is brought in line
when the list is made, as an import under a new name does it (`exchange_read_folder` and
`exchange_renamed` of `editor_exchange.cpp`): the files `<old>.*` renamed, the folder in the paths of
the script, the lists and the texts, the ground record when its picture is one of the folder's files,
and the title and briefing header become the new name's (whatever they were) - the new files
written first, then the old names removed; a folder written to in the last 3 s (a copy under way) is
looked at again 3 s later. So a map renamed or copied by hand, a package unzipped by hand and an
imported one end the same (checked: a package imported as `point_2` and unzipped by hand as `point_4`,
every file the same but the names).

The names (`map_name_problem`, the one rule for File > New, the save dialog, Rename and Import): 1 to
64 characters (the paths stay far below MAX_PATH), printable ASCII (the script and the list keep the
name as bytes, which another code page reads as other letters), none of Windows' `\ / : * ? " < > |`,
no space at either end and no dot at the end, not a device name (CON, NUL, COM1 ...), not a folder of
the game (`l01` ... `l20` - `l00` and `l21` ... `l99` are names a map may have: `mission_folder`, changes.md 504 -, `script`, `outro`, `sandbox`, `template`, `_new...`, `_run`, `_run2` ...). Capitals, spaces,
dots and signs are fine: a folder with a space was checked in the engine (its script, texts,
briefing and the page). Before, a name was small letters, digits and `_`, at most 24 - none of it
needed. Every map the editor saves is `maps\<name>\<name>.map` (its folder in `custom_maps\` for a new one, above), whatever folder the save dialog was
in (before, only a name typed into `maps\` got its folder; one typed into another map's folder or a
campaign folder was saved there, off the page or over the campaign's files). A map of the player's own
saved under a new name moves into that folder and its old folder is deleted (editor.md "Saving"); a
map of the game saved under a name leaves a copy and stays.

**Rename or delete** (the Menu panel's RENAME OR DELETE, `editor.cpp`): a dialog with the map's title
and folder, its new name (`IDC_FILES_NAME` 1001, so `test_game.ps1`'s `Q` step types into it), the
rule and Rename / Delete the map... / Cancel, for a map of its own (not a campaign map, POLIGON, the
template or the new map without a name). Rename saves edits first (asked), copies the folder under the
new name with every file renamed, its paths fixed and its title and briefing header the new name's
(as above; the high scores come along),
checks each file written, opens the copy and deletes the old folder for good once the copy is loaded
(`custom_map_delete`: the folder's files and its `mods\` tree, what the copy carries; a subfolder of
another name is not the map's and stays, said as left); the map keeps its place in the list. A name
that breaks the rule or is taken is refused with the reason, and the old folder stays as it was when
anything fails; a file of the old folder that cannot be deleted (in use) is named, with where it is,
and the new map stays whole. Save under a new name does the same to a map of its own (editor.md
"Saving"). Before 2026-12-03 the old folder went to the Recycle Bin; the maintainer's word: "it has to
throw it out completely" - the map is whole in its new folder, checked file by file, before the old
one goes. Delete asks, then the editor goes on with a new empty map and the folder goes to the Recycle
Bin (`SHFileOperationW`, `FOF_ALLOWUNDO`): there the map really goes away, so the bin stays as the
safety. A map saved from another (its ground image in the other's folder) gets a copy of the picture
before that folder is renamed, moved or deleted (`custom_maps_keep_grounds`, in every one of the three),
and Save As takes the picture along whenever it lies in another map's folder (before: only from the
scratch folder). Test mode: `R<name>` and `X` steps of `test_game.ps1` (WM_COPYDATA 40048 / 40049, no
dialog); `S<file>` saves as File > Save does, moving a map of its own.

**The ground of a map** (`map_tool.py ground <folder> <width> <height>`). The ground of a
map is a picture cut into 256x256 tiles (`ground.png`, its height `height.png` and the
tiles in `tiles.tsv`); the command writes an empty one of the given size, so a map can
have a terrain of its own: paint the picture, then point the map at it with `--vid`. The
tiles of a ground point at the textures in pairs - the picture and its height - so the
tile of the picture k is the texture 2k.

The height of the picture is **1026 + 8 a GRID level** (`map_tool.picture_height`: l02 holds
1025-1028 at GRID 0, l01 1586 at 70; the editor's `picture_height` in `editor_ground.cpp` and
`FLAT_PICTURE_HEIGHT` of `editor_newmap.cpp` are the same). The engine blits it into the depth
buffer and draws every object and its shadow against it, so it has to match the map's GRID:
`ground` writes a flat ground at 70 (1586), the level of a new map. Until 2026-10-28 it wrote 0,
and POLIGON (made with it, GRID 70) had a height of 0 under the whole map - its objects stood
~1500 above the ground the engine saw, their shadows detached from them (the "floating" the
user saw in the editor); its `height.png` is 1586 now. The missions set many objects a few px
below their GRID (factories 9-11, repair points 6-8, semaphores 0-5); setting POLIGON's the same
way was tried and dropped: with the height right, its objects at the GRID's height look as
grounded as the missions' (their shadows attached, side by side with missions 2, 5 and 10), so
the editor and `place` keep putting an object at the ground's height.

**A picture painted as the editor paints** (`map_tool.py paint <folder> <game folder>`). POLIGON's
picture was painted by `map_tool` with colours of its own (a meadow, gravel, earth), which the
editor's pipette could not name and which looked like nothing a player paints. `paint` paints an
unpacked map's `vid\ground.png` the way the Paint tool does (`editor_ground.cpp`, the arithmetic
ported - doubles where the editor has floats, so an edge pixel may differ by a step): the 128 x 128
patches that the game folder's `editor	extures.tsv` names in the campaign grounds (read with
`ground_picture`), laid mirrored at the pixel's place - the grass everywhere, light grass in soft
strokes of 3-6 dabs (an LCG of its own, so the picture comes out the same every time), the sand as
packed earth under the factories, repair points and forts (three dabs of 72 px across each) - and
the meadow gravel bed under every plain rail (`paint_bed`, as `ground_bed`: the band of the decal's
top along each rail's line, 28 px across, 7 px up the screen). The height stays as it is (POLIGON's
1586, its GRID 70). `game/maps.new/sandbox/vid/ground.png` is painted so: in the editor Alt+click
names the grass, the light grass, the sand and the meadow bed, and in play the factories' shadows
lie on the ground as before and `SANDBOX_DRIVE_TEST` reaches its points 0-4 (the train stops at
the west edge).

The repository keeps such maps in `game/maps.new/<name>/`: `build.py` packs the folder as
`maps\<name>\<name>.map`, its `vid/` folder (an unpacked image, optional) as
`maps\<name>\<name>.vid`, and copies every other file (the script, briefing texts) next to
them. `game/maps.new/template/` is what the tool makes from mission 1 - it loads with
`test_game.ps1 -Map maps\template\template.map`, shows mission 1's terrain and has no units
on it: a starting point for a mission of its own (set LEVEL, MONEY and the rest in the
script).

The mission number in the script (`LEVEL`) also selects the briefing of the level
(`maps\l<LEVEL+1>\brief.lst`) and its header text (`MapHeader<LEVEL+1>` in
`strings.ini`), so a map of its own reuses the number of a mission until the script and
the texts are changed.

**Editing a map** (`map_tool.py list <file.map>`, `vids <objects.res>`, `place <folder>
<nvid> <x> <y>`). `list` prints the size, the ground image, the objects with their
positions and the grid; `vids` prints the objects of `objects.res` (the ones to place,
`--grep` filters by name or number); `place` puts an object into an unpacked map: it takes
the id, the position, the direction and the army, the height from the ground (the grid
cell) and copies the state (`behave`, `items`, `data`) of another object of the same VID -
in the map itself or in the map given with `--from` - because the engine reads that state
when the level starts. A unit without such an object is refused; the commands of the source
are not copied, they are the orders of its mission (a move to its own place). A car (the class
ENGINE: an engine or a wagon) is the exception for `data`: its data names the rail points its
two ends stand on and the cars in front and behind (RailPos x, y, z, see engine.md), so another
map's would name points and cars this map has not - RailPos_Load leaves such an end on no point,
and the editor's next save of the map (RailPos_Save writes the point's x unchecked) ends the game
(C0000005 reading 0xE0, RailDot.x; 588). `place` puts a car on this map's rails instead - on the
rail whose way passes within 12 px of the point, turned the way nearer to `--direction`, its data
made from the rails' own points and in a train of its own - and refuses a point off the rails or
a map without rails. `map_tool.car_problems` lists a map's cars whose ends or train are not the
map's (tools/test_place_car.py); `copy` refuses cars (its copies get new ids, so their trains' links would name other cars). Pass `--objects
<game>/objects.res` as well: without it the class of the object is unknown, so the check
cannot tell a unit (an engine, a building - they need the state) from a rail or a rock, and
the tool only warns; a unit placed that way has no state and the level does not start.
`delete <folder> <nvid>` removes every object of one VID (the old rails before a new
track, for example).
