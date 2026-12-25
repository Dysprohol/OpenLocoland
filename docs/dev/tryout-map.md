# The try-out map

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## What it is for

A map to try things on: a change to the trains, the orders, the AI, the editor or the drawing is tried there before it is
tried in the missions. It took over from POLIGON (`maps\sandbox\` up to v0.2.15-beta.4, now the tests' map
`rigtest`): POLIGON is small (two screens by two, 181 rails, one way between any two places) and the trains on it
never have a choice to make.

The map is made by a script, `tools/tryout_map.py`, from the tables in it - the lines, the terrain, the buildings, the
trains - so it can be changed and made again; nobody draws it by hand. Its folder and its title are SANDBOX (below,
"The name").

![The plan of the map](../img/tryout-map-plan.png)

The plan above is drawn by the same script from the same tables (`python tools/tryout_map.py plan <png>`), so it is
the map's own plan, not a sketch of it.

## What the study of the existing maps gave

Before the layout, the 20 missions, the bigger maps of the players and the reports on the community's channels were
looked at for what makes a map good to play and to test on. The missions were measured by a script (their rails,
the network's points and links, its independent loops - links less points plus parts -, junctions, dead ends, and
what stands on them). The ten missions of this size (3072 x 2304) have 445 to 732 rails, 49 to 81 a screen, 51 to
104 independent loops, 88 to 184 points where three links or more meet, and 2 to 40 dead ends. The rules taken from
them and from the players, each with what this map does about it:

- The missions' big maps join their places by **rings of double track with crossovers**, and put **passing loops**
  on the single lines. Long single lines without a loop are what the players complain about most: the computer's
  trains jam on them, and a train sent the wrong way has nowhere to turn. *Here: the ring, the double track with four
  crossovers, passing loops on every long single line (west, north-west, north, two on the east side, the central
  line, the enemy's base), most of them with a crossover halfway.*
- **Every place has more than one way in.** The missions' networks are one part with dozens of loops: a blocked line
  is driven round. *Here: 34 independent loops (version 1 had 11);
  still under the missions' 51 to 104 (below, "More ways").*
- **Levels are rare and kept to one area.** Of the twenty missions only two climb (l11: 12 levels, 42 ramps; l15: 10
  levels, 51 ramps); the rest lie flat at one height. A climb is a set piece, not the rule. *Here: one climb, the
  pass, with the flat way round beside it.*
- **Water is crossed on bridges laid as the editor lays them**, 34 px over the water (l05, l09, l12 have spans of up
  to 30 pieces). *Here: three crossings (the south one double), the water at 32 and the rails at 66; under each
  track a chain of the arched bridge as the editor's Bridges tool lays it (a piece every 63.75 px, no gaps).*
- **Each base: a factory at the end of a short straight spur, a repair point on a loop's leg, a station, lamps**, and
  push lines that keep the trains out of the factory's and the repair point's lines (missions: 2 to 8 push lines).
  *Here: the player's, the enemy's and the neutral base so; 8 push lines. The factories and the repair points stand
  where the editor's own placing puts them - the track seen running into the factory and through the repair point,
  their lines and posts the editor's (proved in the test rig: changes.md 664) - and no building stands on another
  track.*
- **The time of day is set in every mission** (`START_DAYNIGHT`), and the bigger ones have lamps in dozens (l09: 37).
  *Here: day at the start, the cycle on, lamps at every station, base and bridge end.*
- **Regions name the places** the briefing and the orders speak of (l04: 29). *Here: one per place on the plan.*
- **Few crossings of a river** make the river a front: each is a place to fight over or to guard, and losing one
  still leaves a way round. *Here: three, far apart - not a mesh.*
- **Junctions are wyes.** A branch joins its trunk both ways (a second curve), so a train enters it from either
  side without backing; most of the missions' loops are these (POLIGON: 6 of its 10). *Here: five wyes - the lake,
  the neutral factory's spur, the range, the pass down the east side and the enemy's entry.*
- **Bases in the corners**, each with its own way in from off the map; factories at the end of short straight
  spurs, repair points on the legs of loops, a yard of parking sidings with buffer stops at the ends.
- A **diamond crossing** where two lines cross without meeting, and the pirates' citadel over a crossing of two
  diagonal stubs.
- Dead ends trap trains when nothing marks them; rails that look joined but are not confuse everyone. Every dead
  end here has a buffer stop, and the script checks the joints.
- The players like a map that looks like a place (water, hills, small scenes), with a clear way in; they dislike
  empty corners and missing or broken win conditions.

## The size and what it costs

3072 x 2304 px: nine screens of 1024 x 768 against POLIGON's four, and exactly the size of the largest missions
(l17 and its like). Bigger is not needed - the network (510 rails, 57 a screen) is at the missions' density (49 to
81 a screen, 45 on POLIGON) - and it keeps the cost known: the ground's image, the relief and the
engine's grids of this size are what the largest missions already load, so the frame time and the memory are those
of a mission, measured against one (below, "Proof").

## The network

The lines, as the plan shows them (the names are the script's):

- **The ring** - the long loop round the whole map: the *south main* from the level's entry past the west edge along
  the bottom, over the **south bridge**, round the flat south-east and up the east side; the *north line* on from the
  north-east corner along the top, over the **north bridge**, past the lake and down the *west line* to the player's
  base. A train sent round it passes every corner of the map.
- **Double track** from the player's base to the south-east corner (*south main 2*), with **four crossovers**, both
  ways, on either side of the south bridge.
- **Short cuts across the ring**: the *central line* from the north line straight down to the south main east of the
  river; the *pass line* (the middle line), from the west loop east under the knolls, over the **middle bridge** (the
  third crossing of the river), over the central line - **the diamond crossing**, no joint - then **climbing through
  the pass** of the ridge past the enemy's fort at the saddle and down to the east side, where a wye lets it go north
  or south. The **flat way round** the ridge is the ring's south-east; the *south climb* is a second, lower crossing
  of the ridge over its south end, from the crossroads to the range.
- **Three independent ways between the bases**: north (the north bridge), south (the south bridge and the east side),
  and through the middle (the west line, the middle bridge and the pass) - each with its own crossing of the river,
  so blocking one still leaves two.
- **Inner links**: the *lake link* from the lakeside up to the north line by the north bridge (a second way round the
  lake), the *range link* from the neutral factory's spur to the range, missing the south main.
- **Passing loops** on the west line (with a crossover), the north line west and east of the bridge, the east side
  (two), the central line by its station and at the enemy's base; a **turning loop** (a balloon) at the end of the
  *lakeside* branch, where a train turns round without stopping.
- **The yard**: a ladder of three parking sidings off the second track, buffer stops at their ends.
- **Spurs**: the factories' (the player's, the enemy's and a neutral one), the two stubs that cross under the
  citadel, the river siding by the middle line.
- **The entries**: the player's trains come in from the west edge on the south main; the enemy's reinforcements from
  the north edge, into the north line by the enemy's base.

The terrain is shaped round it: a **river** of light (shallow) water from the north edge to the south edge, a
**deep lake** of dark water in the north-west, a **ridge** in the north-east with a **pass** in it, knolls on the
plains. Where the track crosses water or a valley it is on bridges; where it climbs, on ramps (one in every two
rails at most), with cuttings and embankments where the ground does not follow it.

## The places to try things

| Place | What is there | To try |
|---|---|---|
| Home yard (south-west) | the player's factory on its spur, the repair point on a loop's leg, the station, three parking sidings, the way in from the west edge | building, repairing, parking, coupling, an arrival from the edge |
| West line | single track with a long passing loop and its crossover; the middle line and the lake's wye leave from it | two trains meeting; PATROL between the yard and the lake |
| Lake | the lakeside branch, its station and the turning loop | a train turning round; a plan of several steps (drive, wait, go on) |
| North, middle and south bridges | the three crossings of the river (the south one double) | GUARD a point; holding a choke point; the route the AI picks when one or two are blocked |
| Crossroads | the central line and its station loop, the diamond, a neutral factory (its spur with a wye and the link to the range) and repair point to capture; the neutrals' gates on the ways in - a fort on the central line, a fort on the pass line, a mining plant on the south climb | AREA; capturing; trains crossing without a joint; driving through a gate |
| The pass | the climb, the enemy's fort at the saddle, the south climb, the flat way round | ramps, the trains' speed up and down; ROUTE BY WAYPOINTS (the pass, the south climb or round it); aiming at the fort from the pass |
| Range (south-east) | the pirates' citadel over its crossing with its missile tower, their two MG turrets, mines on a stub | TARGET; the citadel's gate; a side that fires at everyone |
| Enemy base (north-east) | the enemy's factory, its repair point on the east loop's leg, loop and siding; border posts | the enemy waking; an attack on a base |
| Everywhere | lamps at the stations, the bases and the bridges; robots; regions named after the places | day and night; the regions |

Every order of a train has its place: DRIVE (to any station), PATROL (the west line), AREA (the crossroads), TARGET
(the range), GUARD (a bridge), the route by waypoints (the pass or the flat way), and the map's own plans of several
steps (a neutral train on the lakeside that runs a timetable). The crossroads' forts and mining plant are the
neutrals' (army 2): they fire back only at a train that hits them; the range is the pirates' (army 3), who fire at
everyone, and stands off the main lines. No side's guns reach another's at the start (MAP_RULES.md 6e): nothing
fights until the player comes.

## The enemy sleeps until started

The enemy (army 1) has its base, its trains and its factory, but does nothing until it is woken:

- its factory's plan is empty and its start trains make no raids (`start_trains_random_task` 0, `FIRSTATTACKTIME`
  far), so the computer's own AI does not move;
- its trains have the runner's orders (patrol the north line, guard the pass, attack the home yard) with their start
  put far off (`order_wait`), and its reinforcements' arrivals a time far off as well;
- the map's script, outside the editor's blocks, wakes it: when a train of the player's passes one of the enemy's
  **border posts**, or the player destroys the enemy's **watch tower**, it brings those times to now - the orders
  start (`OrderTry` checks `order_wait` every tick) and the arrivals come.

So the map is quiet for a test that does not want the enemy, and a test that does wants one move (drive past a post).
`#define WAKE_AT_START 1` in the map's own code wakes the enemy at once. The wake sets the sleeping orders' `order_wait`
and the arrivals' `arrival_first` to 0 and logs a `TRYOUT` line.

The player has plenty of money (20000) and there is **no losing condition** unless `#define TRYOUT_LOSE 1` is set in
the map's own code (it guards the template's own "everything lost and no factory" check); the win is the game's own,
destroying the enemy's factory, so a played test can end.

**The scripted drive.** Built with `#define TRYOUT_DRIVE_TEST`, the map takes away the guns that would shoot the
player's train and the other armies' trains, does not wake the enemy, and sends the player's first train in the yard
to the middle of every line in turn (`ACT_MOVE`), logging `DRIVE` lines: where it is every 5 s, each point reached or
missed (150 s at most each), and the end.

## More ways (version 2)

The maintainer asked for more route choices, like the maps the players and the map makers already make. Version 1
had 370 rails and 11 independent loops - most places had exactly two ways, round the ring or across it - against
445 to 732 rails and 51 to 104 loops in the missions of this size. Version 2, the one shown, adds:

1. **The middle bridge**: the pass line starts from the west loop and crosses the river in the middle - a third
   independent way between the bases. The river siding beside it keeps a dead end to try.
2. **Passing loops on the long single lines**: north-west and north of the north line, two on the east side, one on
   the central line by its station - with a crossover halfway in most, and two more crossovers on the double track.
3. **The lake link**: the lakeside joined to the north line by the north bridge.
4. **The range link**: from the neutral factory's spur to the range, missing the south main.
5. **The south climb**: a second, lower crossing of the ridge over its south end. It leaves the pass alone - the
   enemy's fort at the saddle is still the place to aim from and at; the south climb passes the range's guns
   instead.
6. **Wyes** where the lattice lets one in: the lakeside (from the west loop), the neutral factory's spur, the range,
   the pass down the east side, and the enemy's entry.

The result: 510 rails (57 a screen), 34 independent loops, 78 points where three links or more meet; `check`: 0 bad
joints, 484 rails reached both ways, 26 one way (the push lines), none not at all. The rails are inside the
missions' range; the loops are not, and the gap is where the missions have theirs: wyes at nearly every branch and
crossovers packed into their yards. Here the lattice let five wyes in of the eight tried (the player's factory's
would land at the spur's end, under the factory; the central line's and the enemy factory's on a bridge or another
junction), and the passing loops are too short for a second crossover each. More loops would need a mesh of
crossings, which would make the river no front. The three crossings stay far apart, each a place to hold.

## The script that makes it

```
python tools/tryout_map.py plan <picture.png>
python tools/tryout_map.py build <game folder> <output folder>
python tools/tryout_map.py check <map folder>
```

- `plan` needs nothing but the script: the plan picture.
- `build` writes the map in the format of `game/maps.new` (map.json, objects.tsv, grid.txt, vid\), its script and
  texts (English in the map's folder, Polish in `lang/pl/game/briefings/SANDBOX/`); the game folder gives
  objects.res, the editor's textures and the units' reference states (POLIGON's - the tests' map `rigtest` -, then the missions'). About 45 s.
  - The ground stands at 70, the rails at 66 (their points at 76), the water at 32: the river's bed at 12 and the
    lake's at 0, so a bridge stands 34 over the water as the editor lays them. The GRID is cut or built up to the
    rails' level 14 px either side and blends into the land over 46 px more.
  - The picture is drawn and lit as the editor's relief draws it (editor-ground.md), the textures blended by height,
    slope, water and the bases, the track's bed painted under the rails not on bridges.
  - The trains stand on their rails with their rail positions written as the engine keeps them.
- `check` runs map_tool.py's checks of the joints (`check-track`) and walks the network as the engine links it, from
  the home yard and from where trains are made: every rail must be reached both ways, but the rails of the push lines
  (the factories', the repair points', the entries') one way. Now: 0 bad joints; 482 rails both ways, 30 one way,
  0 not reached.

**To change the map**, change the tables in the script and build again:

- a line: its waypoints in `layout()` - a place and a heading each. A router lays the rails on the game's lattice
  (71 x 50 px, curves of 45 degrees), keeps the lines apart, takes them round water and high ground unless the
  waypoint allows a bridge or a climb, and joins a branch to its trunk with a Y as the missions do; a waypoint moved
  by a few hundred px needs no other change. Passing loops and sidings beside a straight trunk come from
  `Network.beside`.
- the terrain: `RIVER`, `LAKE`, `RIDGE`, `SADDLE`, `HILLS` - the plan and the map read the same function.
- a building: a row of `BUILDINGS`, placed by its track (the dead end of a spur, a rail of a line, beside a line, over
  a crossing), so it moves with its line. A factory and a repair point are placed as the editor places them
  (`editor_building`, from `src/LocoFix/editor_edit.cpp`: a factory 22 px inside its dead end's rail point, turned
  the way out; a repair point on the straight rail point nearest to its (x, y), turned along it the way asked; both 18
  under their rail point; the editor's push line and posts; the footprint flattened at the cell under the middle).
  A building's foot and picture must not lie on another line's rails: move its own track (a loop further out, a
  spur longer or elsewhere) before the building.
- the trains and their orders: `TRAINS`; the names of the places: `PLACES`.

The router's limits: two lines meet only where one is said to start or end on the other; a crossing must be named
(`cross=`). The ramps follow the ground (one per two rails at most, one climb and one descent per line).

## The name

**The map is SANDBOX: its folder `maps\custom_maps\SANDBOX\`, its files `SANDBOX.*`, its paths `maps\SANDBOX\...`.**
As every map's, its title is its folder's name in capitals (`custom_maps.cpp` `name_title`), so the custom maps page,
the briefing's header (`BRIEF_HEADER`), the script's `// title:`, the editor's dialogs, its export and the files all
say SANDBOX. The game's maps are written in capitals (SANDBOX, PERMAFROST, CLIFFWOOD) so they stand out among the
players' maps (the maintainer, 2026-12-25). The same title in all six packs. It is first on the custom maps page
(`custom_maps.cpp` `TRYOUT_FOLDER`); it is not a match map (not in `pvp.lst`). It is a map of the release, as the
template (`custom_map_release_folder`, the one list): an update writes it again, so the editor saves it only under a
name of its own and the page offers no delete icon for it. A copy of it the player changed is kept by an update as
`SANDBOX_OLD` (changes.md 665).

The folder name `sandbox` was POLIGON's up to v0.2.15-beta.4; Windows does not tell `sandbox\` from `SANDBOX\`, so
an update takes POLIGON's folder away before SANDBOX goes in (`build.py` `retire_old_maps`; a changed POLIGON is kept
as `sandbox_OLD`), and POLIGON's files went on as the tests' map under a name never shipped, `rigtest`. The test
builds before v0.2.15-beta.5 had this map in the folder `ironford`, its working name (the river crossed by iron); an
update takes that folder away the same way.

The briefing's texts of the other packs are under `lang/<code>/game/briefings/SANDBOX/` - the packs' files are found
by the map's path, so by the folder's name.

## Where it ships

The map is built at `game/maps.new/SANDBOX/` (`maps\custom_maps\SANDBOX\` in the game: `build.py` `SHIPPED_CUSTOM`).

**The map is kept in the repository as the generator made it, its ground picture and heights too.** `vid\ground.png`
(10.3 MB) and `vid\height.png` are committed with the rest of `game/maps.new/SANDBOX/`, so `build.py`, `release.py`
and CI pack the map from a fresh clone with no step by hand. The generator is not run at build time: it needs the
game's `objects.res` and template, which CI has not, and its bytes are not promised the same on another machine:
- No seed is involved: nothing in the build is random, and two builds on one machine give the same bytes.
- The textures' blend weights, the relief and the light are worked out in floating point (`math.sin`, `cos`,
  `sqrt`), and the C library's last bit can differ between machines. Now and then that moves a pixel's rounding by
  one.
- The PNG's compressed bytes depend on Pillow's zlib.

`tryout_map.py build` into `game/maps.new/SANDBOX` also writes `tools/tryout_map.sha256`: the SHA-256 of every file
it made there and in the packs' `lang/<code>/game/briefings/SANDBOX/`, and of the generator itself. CI's
`tools/test_tryout_map.py` (`tryout_map.py verify`) fails when a kept file is not the generator's bytes, one is
missing or added, or the generator changed since the map was made. With a game folder
(`test_tryout_map.py <game> <scratch>`) it also builds the map again and compares the bytes. After a change to the
generator: delete `game/maps.new/SANDBOX`, build into it, and commit its files with the manifest. Each rebuild that changes the picture adds about 10 MB to the repository's history: regenerate and commit only when the map really changes, never as a routine (a change to the generator that leaves the map's bytes as they were changes only the manifest's first line).

## Proof

What the map must show before it ships, and where each is checked:

- it opens in the editor with no warning, passes the editor's checks, saves, and plays (Run the level, Play the map);
- every line meant to be two-way is drivable both ways (`check`), and a scripted drive of several minutes covers every
  route;
- pictures: the whole map zoomed out, a contact sheet at play zoom by day and by night, the plan beside the map;
- frame time and memory at 1920 x 1080 on two machines, against the largest mission;
- the 20 missions' job untouched.
