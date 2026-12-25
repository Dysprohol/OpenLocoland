# Editor mode: editing objects and laying track

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

**Editing objects** (`src/LocoFix/editor_edit.cpp`). On the held level LocoFix does the editing
with the engine's own pieces (scripts and object updates are off, so nothing else would):

| Action | Keys and mouse | How |
|---|---|---|
| select | a click on an object (by class, `pick_class`: the train cars and units - every Unit class and the guns of the sockets - before any other object, those before the rails, a region's inside last; within a class the picture under the cursor - "The picture under the cursor" below; since 2026-12-02, before the smallest box under the cursor, and the hosts of guns with the units, so a bush beside a mining plant was hard to take; a gun in a socket still gives its host; a region inside its rectangle only when not even a rail is - on its frame as any object; since 2026-11-05, before only the frame took it, so a region was hard to pick or delete; the Delete tool's click and sweep and the Region tool's right button, which opens its panel, the same; never picked: the interface's objects - sprite types U_MENU, U_CANNON, U_SPRITE with VID flag 0x800 -, the flat light spots (the glows 311, 365, 555, 361, size z 1, up to 200 px wide, which would take the clicks all round the campaign maps' lanterns and chimneys), the gravel beds and the Water tool's tiles; until 2026-11-25 every VID with the flag 0x800 was left out, taken for the interface's, but it means "drawn in its own colours" and map objects have it too: the lava stream 801 (issue #20.13), the lantern plant 216, the golem 409 and the golden gear 835 could be placed but not selected again - now they are, as the mine 86 was) | the selection circle VID 460 ("Select Unit Circle", its outline frame) is drawn under it and the guns in its sockets; the status line says "selected VID n at x,y,z ..." - z (the object's own height, as the messages of a move and a placing give it) since 2026-12-01 (GitHub issue #26 point 6: it gave x and y only) |
| its panel | the right button on an object (Select tool) | the object's panel (below): army, turn, delete, a semaphore's colour and line, the gun in each socket, FROZEN: NO / YES and FRAME: - + for an object whose picture moves (engine.md "Frozen animations") |
| move | drag a selected object; or Shift+arrows, a pixel a press (Ctrl+Shift: 8) - "A nudge" below | `Object_MoveTo` (what `ACT_CHANGE_COOR` 63 calls); the height follows the ground (`World_GetGroundZForVid`), keeping the object's own height above it |
| height | PgUp / PgDn by 4 (Shift: 16) or Shift+wheel, Home back on the ground; HEIGHT: LOWER / RAISE / ON THE GROUND in its panel; a selection of several all together ("Several objects at once" below) | the object and its guns `Object_MoveTo` by the change of its height above the ground (z less `World_GetGroundZForVid` under it), -512 to 400 (the missions' maps have objects down to 448 below the ground - l17's VID 199, the Blue druse VID 280 to 254 on l16, most maps' deepest 50-160; it was -32 until issue #21; an object wholly under the surface is not drawn, as in the game, and is still picked where it stands. Measured again per kind on 2026-12-01, z less the GRID cell under the object's point over the 20 maps: plants to 78 below (the dandelion tree 224 on l05, the reeds 217 70, the icicle 872 180 on l16), rocks to 169 (the Blue druse 280, the volcanic rocks 292 126 - 179 of their 630 deeper than 32 -, the ice rock 283 93, the meadow stone 227 75, the ore heap 177 94), buildings to 81 (the high-rise 898 on l20; the factory, the fort and the repair point to 20), the decals (class 8) among them, the water sheets deepest - the dark water 199 448, the light 204 137; so -512 stays, for the panel's LOWER, PgDn and the Place tool's and the scattering's HEIGHT alike); shown in the status line ("height above the ground: N") and after "selected"; saved as its SPR z ("The relief and the heights of objects" below) |
| turn | R / E, Ctrl+wheel, Edit > Turn right / left or the panel's TURN | by what is turned (`turn` in `editor_edit.cpp`, help page 15): `Object_SetDirection` by one of the VID's `nDir` directions, R right and E left - the guns in its sockets go to their new places, a semaphore's lamp halo (VID 154) is turned with it so the light spot it links (155) moves with it, and every part of its VID (its link, up to four deep: a turret, the desert drier's fan 866, a mod's turning part) faces its new direction (`turn_parts`, changes.md 590: `Object_SetDirection` turns a part only when it does not turn by itself, rotateSpeed 0, so a turret was moved round but kept facing the old way - while the placing preview and every load, which makes the part anew at its parent's direction, `Object_CreateLinked`, show it turned), a decal's directions are its looks, an object of one direction (the citadel, a crate, a region) says so; turned round, R and E alike - a train (`Train_Reverse`), a wreck on the track, a post beside a track (across the track, below), in the Push line tool the selected line; turned by its track - a factory, a repair point (drag it along the track; the panel's TURN row says BY ITS TRACK); a selection that holds rails (a single rail too) or of several objects that are not one train alone is turned as one block by a quarter turn (below, "Turning a selection" under "Mirroring"; before, a rail said "lay it again with the Track tool" and a selection of several turned only its first object), and the Track tool turns nothing. Before placing, R / E turn the preview: a step of the VID's directions (the direction placed is one of its frames: a direction left from an object of more directions is rounded to them), round for a car or a post, and an object the track turns says so. A step is one look - frame k of nDir at the direction k * 256 / nDir, the one the engine turns that frame back into (`to_step`, `turn_step`), for the preview and for a selected object alike (a wreck on the track still goes exactly round) - and the preview, the Decals tool's too, draws the look placed. Before (GitHub issue #20, the pipeline VID 627) a step was 256 / nDir added and rounded to its multiples: for an nDir that does not divide 256 (627 and the embankments 37, the barrels 888 13) the Decals tool's preview showed one look and a click placed the one before it (627 from direction 0: the 4th, 5th, 11th, 12th ... press of R; 888 nearly every press), and a press sometimes kept the look. Checked in the rig: 14 presses of R with 627 and 888, each look placed beside the last, the saved map's directions those of the looks shown; a selected 627 turned a look per press (before, the 4th press kept the look); the fence 626 (8 directions), placed and selected, turned as before |
| army | K (0 -> 1 -> 2 -> 3: ours, enemy, neutral, pirates; with a box of several selected, all of them in one step of the history - `set_army`); A until 2026-12-10 | `ACT_SET_ARMY` 97; the armies' colours as in play (below); the activity is left as it is (editor-ground.md "A train's activity, life and ammunition") |
| activity | A: the selected car, Ctrl+A: its whole train, as the game's own keys (`activity_key`) | the behave bits at Unit +0x8c as `Unit_ToggleBehave` 0x44cb60 and `Train_ToggleFire` 0x407d70 set them (editor-ground.md "A train's activity, life and ammunition") |
| semaphore red / green | T | red is the command `10,0,0,0` (MAP_RULES.md 7), shown with that animation - also the red posts of a loaded map, whose first command never runs on a held level (the command stays as it is); a post's own line changes with it ("On the track"). The bar's red semaphore (9) is red under the cursor too before it is placed: the preview draws the post, its lamp's halo (154) and the light spot (155) in their `ANI_STAND_OPEN` look, as `Object_SetAnimation` gives it to the linked parts of a placed red post (`draw_linked_in`'s animation; until 2026-12-09 every post's preview was green - the maintainer's report and a player's on Discord) |
| delete | Del, or the Delete tool of the bar (the filled circle marks what a click takes, the cursor is the game's delete cursor; its status line says so) - a click, or a sweep: with the button held every object the cursor passes over goes as a click would take it (the way between two mouse messages walked in 4 px steps, nothing under the bar, a panel or the rows; `start_sweep` / `sweep_to`, captured like the ground tools' strokes), and the sweep's deletions become one step of the history when the button is let go (`merge_steps`: each object its first state before and its last after, the push lines and arrivals from the first step to the last); Shift+Del or Shift+click on a rail: its section, as far as one rail continues it at each end (up to a junction or an end) - the strip's "Delete a section of track" tool, which did only that, is gone | `ACT_UNDO_REMOVE` 132 - made for the authors' MapEdit: the object leaves the layer lists (not drawn, not updated, not saved; a train car leaves its rail points and couplings); a rail also leaves the rail network (below) |
| undo / redo | Ctrl+Z / Ctrl+Y | every change keeps the state of the objects it touched before and after (position, direction, army, present, red); undo puts the "before" back - a deleted object returns with `ACT_UNDO_INSERT` 133 - and redo the "after"; the last 500 steps are kept, at most 256 MB of them (below) |
| place | the bar at the bottom: 1-0 or a click picks an entry, a click on the map places it, Esc or the right button go back to selecting | World `CreateObject` at the point under the cursor on the ground - over other objects too ("Placing over objects, the track as a help" below); a preview of the object (its own sprite in the chosen direction, `Graphics_DrawVid`) follows the cursor, the status line says where it goes |

The bar looks like the game's state bar and is drawn with its pictures over the scene, after
`Graphics_DrawScene` (`Graphics_DrawVid`, in front of everything): the bar's base (VID 450) in
the middle of the bottom edge with its side tiles (VID 938, as LocoFix fix 23 lines them up) out
to the edges of the view, the first ten entries in the base's ten slots (where the unit bar shows
its units, 41 px apart) and the others in the factory panel's strip (VID 497) a slot higher, the
chosen one in the slot frame (VID 456) and a gold frame on its icon's edge, the one under the mouse
a thin light one (the lit icons hide the slot frame; a lit icon draws its brightening as specular light,
`Texture_Draw` turns SPECULARENABLE on for it and leaves it on, and every `Graphics_FillRect` after
it came out white - so every picture the editor draws through `Graphics_DrawVid` turns it off again
after it, as `Graphics_DrawScene` does before the effects; a light does the same, and the glows of
the oil derrick (631) and the wide chimneys (881) in the Place tool's preview turned every push line
white until 2026-11-20), each with its key in the factory panel's small
font (VID 8, right-aligned at the icon's lower edge as the panel's F-keys). The icons come from the
state bar's atlas where it has one (VID 455: the cross 3, the factory 10, the wrench 2, the cannon
36, the locomotive 11) and otherwise from the editor's own atlas (VID 939, `vid\939edit.vid`, made
when the game is assembled, below): the arrow, the track, the mine, the fort, the
semaphores green and red, a decal (unused now), the gear of Mission settings (it had the state bar's frame 0,
which the game shows for no option); both lit green as the game's state bar (the menu gamma, "The
armies' colours"). The status line at the top is in the mouse tips' font (VID 6,
each character in its orange box - the look of the game's tips): the tool or the entry under the
cursor with its key, the undo and redo counts, "not saved" and the last message. A text is drawn
the way `Text_Draw` writes one: a frame of the font VID per character (its code), the VID's
width apart. A click on the bar's plates does nothing on the map under them. Its entries are laid
out by kind, so that a map maker finds a thing where he expects it: the base's ten slots (keys 1-0)
hold the tools that act on what is there and the things of the track that are placed - Select (1),
Delete (2), Track (3, below), the Push line tool (4, below), the factory 102 (5), the repair point 104
(6), the fort 162 (7, army 1), a green (8) and a red (9) semaphore 152 and All objects (0: the
palette, below) - and the strip above the ground's tools, the rarer things placed and the two panels
last: Ground height, Paint the ground, Water and lava, Region (below), the mine 165 (army 1, placed
as the fort is: onto the track, with the missions' guns in its sockets; its icon the atlas' grey
picture of it), a money crate (VID 169, army 3), Vehicles (the cars' palette, below), Bridges ("Laying
bridges" below; until 2026-11-30 an empty slot; the decals are the Decals tool's list - the 61 decals of `objects.res`,
`GroupDecals` of `game/editor/palette.tsv`, the strip above the bar's DECORATIONS, not a group of the
palette; [ and ] from any tool put the All objects entry and its strip on it, `choose_decal` -, and a section of track is
deleted with the Delete tool's Shift+click), Train arrivals (a panel, "Train arrivals" below) and
Mission settings (the dialog of the File menu, below).
The camera of a held level goes 300 px past
every edge of the map - 600 / 900 px at the editor's interface size of twice / three times, where its bar and a
tool's rows stand as many times higher (editor-ui.md) - (`camera.cpp` widens the bounds `SetPosition` clamps to while the level is
held), so the bar does not hide the bottom of a small map and the parts of the track out of
sight - the main line's ends, the reinforcement's point - can be laid and picked. The rules of MAP_RULES.md the editor applies: a new
unit gets the behave and the build list of an object of the same VID on the map (map_tool.py
place copies them the same way; one of the same army first - the enemy factory of a mission has no
list; with none on the map, the state of one on a mission's map, from the palette's table), a new
player's factory without such an object the game's 14 factory units; a fort, a mining plant or a
citadel comes with the missions' most common guns in its sockets (MAP_RULES.md 6), which move, turn,
change army and are deleted with it; a reinforcement point is put on the nearest track by
`Engine_Construct` itself; a factory, repair point, fort, mining plant or citadel near a rail snaps
onto the track ("On the track" below), elsewhere or with Shift it stays where it is put. Rails are not moved or turned (a rail is laid again instead); train cars move with their train along the track (below) - a car
stands on its rail points).

Checked on the sandbox (`test_game.ps1 -Editor` with the steps of "Working with the code"):
select, drag, turn and change the army of the player's factory, undo twice and redo, a red
semaphore made green and a green one red, a fort with its guns, a factory, a semaphore, a
reinforcement point on the main line and a decal placed, the repair point deleted, undone and
deleted again, saved and compared with `map_tool.py unpack`: 191 objects - the 185 of the map
with the factory moved and turned, the repair point gone and the six new ones - GRID, GROU and the OBJ
record unchanged, the semaphores' commands as set, the new factory with the 14 units; then File >
Play the map: the edited map plays with its interface, and `error.log` has no `LOGIC`, `R_MAP`
or `RAIL` line.

**Placing over objects, the track as a help** (`editor_edit.cpp` "where the object to place goes":
`plan_place`, which the preview and the click share). Placing asked the engine's `AskPlace` (161) and
refused a place that another object with a common `moveMask` bit took - a tree against a wall, a flag
on a roof, a fort over the bushes beside the track were refused, while the missions are full of such
overlaps and the engine minds none of them on a map. Now an object goes where it is put, and a drag
was never asked. The track is a help, not a rule: an object of the track ("On the track" below) near
a rail snaps onto it within its reach, as before; farther away, or with **Shift** held while placing or
at the drop of a drag, it stays where the cursor is, turned as chosen (R / E turn the preview of such
an object too), and the status line says which - "onto the track (Shift: where the cursor is)",
"where the cursor is (Shift)" or "where the cursor is - <the rule's reason>"; a factory or repair
point placed so gets no push line, a post a line only if a track is near. Two refusals stay, the
places the game itself would undo: a car off the rails (`place_car`) and an object in a **factory's
door** - `Depo_ReleaseUnit` (0x405290) deletes every object that `AskPlace` finds in the way of a unit
it has just built at the factory's middle, so an object whose box overlaps that of the factory's units
there and shares a `moveMask` bit with them (`factory_door`: the cars' 0x8) is refused, placed or
dropped, with "the factory's door - the factory deletes what stands there when it builds a unit" (a
locomotive placed at the dead end inside the sandbox's factory; a bush there, without the bit, goes).
A mine keeps its rule too: onto a rail point or nowhere (below). Checked in the game on POLIGON: a
factory placed 200 px off the track (where the cursor is, no line), a fort snapped across the main
line, another with Shift beside it at its own direction, a tree placed into the fort, the locomotive
refused in the factory's door and the bush put there.

**The track's objects on raised track** (`editor_edit.cpp` `track_object_z`, `onto_raised_level`, `TrackLevel`; a player
on Discord, 2026-12-07: the semaphores and the other track objects stood "far away from actual rails" on raised track,
their height not to be changed; "they should use height of the rail under cursor instead of ground height"). The
objects the track places - the factory, the repair point, the semaphores, the fort and the mining plant, the citadel,
Charybdis, the crusher, Scylla, the mines - took the ground's height wherever the track went, so beside a ramp, a line
laid high or the rails on a bridge they stood on the ground under it; and the cursor's map point is the ground's,
which lies lower down the map than the rails on the screen by the rails' height, so a post meant beside a raised line
went to its far side and a fort over one found "no track near". Now each snap keeps the rail point or rail it went to
(`Snap.track`): where that track lies on the ground - its points `RAIL_BED` (6) above the ground under them, as every
rail laid on the ground is - nothing changes; where it runs more than `RAISED_TRACK` (8) higher, the object stands at
the track's bed (the points' height less 6; the ground under the object if that is higher), placed, dragged along the
track, turned (the repair point) or dropped with a selection alike, a fort's or plant's guns and pieces with it. And
while placing, the cursor is read at the level of the raised track nearest to it on the screen (within 100 px), so the
snap rules work there as on the ground. A money crate keeps its own rule (its rail point's height + 5, as before), and
since the second look of 2026-12-09 the cursor is read at the raised track's level for it too (before, its rail point
within 30 px was looked for at the ground's level, and a crate over a line laid 55 high lay loose on the ground 70 px
off). The posts a line puts beside the track - a factory's or repair point's, S, an entry of the Arrivals panel, the
posts a building takes along when dragged - stand as a post placed there does (`post_z`: the rail point within 40 px);
until then they stood on the ground under a raised track.
Checked in the test rig on a map of POLIGON's ground with two rails on the ground, five ramp rails and six rails laid
55 higher with two arched bridges under them (`raised.ps1`, before and after): before, a red post over the raised
line went to its far side at the ground's 70, a green one beside the ramp at 70, the fort was "no track near" and
stood loose on the ground, the factory at its dead end at 70; after, the posts at 125 (on the cursor's side) and 103,
the fort on the line at 125 with its guns 93 above it, dragged along the line over the bridges to 860 at 125, the
factory at 125; a red post beside the track on the ground at 70 both times; the saved map holds them so. Checked again
with the other objects (a map with a horizontal and a diagonal ramp and raised line, two arched bridges under
each): before, Charybdis, the crusher, the citadel, Scylla, the mine and the repair point stood at the ground's 70 on
both (the crusher and the crate over the raised line loose, off the track); now each on its track - at the bed
(points less 6) over the bridges and the raised lines, 10 - 12 under the higher end's points of a ramp rail (the middle
of a ramp), the mine on its rail point's bed, the crate 9 over its point as on the ground; a repair point turned with R
keeps its height. l12 and l06 (the missions with track objects on raised track) opened in the editor and saved with no
edit: their 1600 and 1412 objects the same (VID, place, height, direction, army, commands) before and after.

**The factory's and the repair point's height** (`editor_edit.cpp` `BUILDING_UNDER_POINTS`, `building_vid`, `plan_place`,
`plan_resnap`; the maintainer, 2026-12-09: the repair point and the factory should stand by default at the height at which
the track is seen running through them, as he sets them by hand on his maps). Placed onto the track, a factory or a repair
point now stands 18 under the rail points of its track (on track on the ground: 12 under the ground; on raised track the
same 18 under its rails), where they stood at the ground's height before (6 under the points) and the rails ran under the
building's floor. The value is the one of his maps: of the 60 factories and repair points of the 17 maps in his game,
28 stand at the editor's old 6 under the points and 17 of the other 32 at 18 - 12 under the ground beside track on the
ground (FlatFields, Guarded Highground, Road to home, Sand-off, SHEN-KA-DOO, Two Sides ChokePoint, foundry, thecliff) -,
the rest 4 - 22 under them; the missions' 53 stand 13 - 21 under the points, most at 18 - 21.
A building dragged along the track or turned keeps the height it has against
its track (a map's building at the ground's height stays so), PgUp / PgDn lift it as any object and Home puts it on the
ground as before. Nothing changes in a map's buildings until they are moved, nor in the missions.

**Placing helps: the grid, onto the track, the height, the turn, scattering** (`editor_edit.cpp`
"placing helps", `plan_place`, `decal_step`; GitHub issue #5, the suggestions of paulevsGitch). While an
object of the palette or a decal is to be placed, a row above the strip holds them, and the status line's
third line names them; each is a key as well, and all start off (as before):
- **GRID** (Ctrl+G; the row's GRID: OFF / ON, - n + px, 4-256, 32 at first): the object goes to the
  grid's nearest point of the map (x, y), the preview with it and the grid's points around the cursor
  dotted, the one it takes lit; the track's objects snap from there as before. A decal placed one at a
  time and a paste go to the grid too, and so does an object dragged in the Select tool (issue #6;
  `continue_drag`: the first object of the selection to the grid's nearest point, its guns and pieces by the
  same step, the points dotted around it; before, a drag ignored the grid). A drag that leaves every object
  where it began - dragged back, or less than half a cell from the grid point it stands on - is a click: no
  step of the history, the redo kept, nothing "not saved" (`end_drag`; the review of 2026-11-11 found an
  empty OpMove step there; checked: undo stayed at 2 over two such drags, with the grid and without).
- **ONTO TRACK** (N; Place tool): an object that is not one of the track's own (those snap anyway, "On
  the track") within 30 px of a rail link on the screen (`track_spot`, as the wrecks) goes onto the
  link's line at the rails' level; the arched bridge 776 at its height under them as the missions have it
  - all 133 of l05, l09, l12, l13 and l15 lie within 45 px of a rail at the rail's z - 81 (the points' height
  - 91; z -15 under rails at 66), and a placed one matches (a click on l02's line at z 0 put it at -81). Its brick twin 777 (the same size and
  looks, on no mission's map) goes the same way, and the truss span 191 with its top under the rails too (21
  below the points). Since 2026-11-30 the link turns what goes onto it (the maintainer's "for all of them,
  smoothly to every direction, automatically"): along the link under it - a straight's, a diagonal's or a
  curve's chord where the point falls - to the nearest of the VID's own directions (nDir; `along_track`), R / E
  only choosing the way (round), as the fort and the mining plant ("On the track"); an object of one direction
  stays as it is. The arched bridges 776 and 777 (four looks) are turned by the missions' table instead, since
  their 133 lie by the kind of link, not by its angle: 0 on every horizontal link, 64 on a diagonal falling to the
  right, 192 on one rising (`bridge_direction`); on a vertical link (no mission has one) and the truss span 191
  (none lies on a link's line) keep the turn chosen. Shift places where the cursor is.
  A mod's own type goes onto the line its VID's `altitude` higher (paulevs's suggestion on the project's Discord,
  2026-12-10: a mod's bridge or ramp says in its row how high it stands over the rails; `own_altitude`), and HEIGHT
  adds to that as before. Since changes.md 523 (the maintainer's word, 2026-12-22, after a modder asked why the editor
  ignores `altitude`; a mod of fireflies told its players to raise them by hand) the same types stand their altitude
  above the GROUND too wherever they are placed off the track: a click, Shift, the preview (`plan_place`), each one
  scattered and the Decals brush (`decal_step`, its preview and height tag); HEIGHT and RANDOM HEIGHT on top, FIXED
  LEVEL's level instead (`placed_z`). The status line's first line says it (`StatusOwnAltitude`: "... - its altitude
  40, HEIGHT on top", not with FIXED LEVEL), the log "edit: VID 1300 at z 110: 40 above the ground (its
  altitude)". A drag, a paste, a map loaded and saved keep each object's z as it is. Only where the engine reads nothing of the altitude for the type: not an Avia or a Balloon
  (their flight height), a Cannon (shells, smoke: their rise), a CivRobot (the step it climbs), a Rail (its points'
  height), a type that moves (`canMove`: `Object_Move` keeps it the altitude over the ground, `Object_FindObstacle`
  takes it for the step it climbs) or one that bobs (`P_Wave`, `GroundVid_Draw`). The game's own types keep their
  place: the plain standing ones with an altitude are the gravel beds 612, 615-617 (the Track tool lays them) and
  water sheets (199, 205, 229, 276, 293, 930, 750 bob), so the rule is for mods' types alone. Only the moment of
  placing: a saved map keeps its heights. `LocoFix.log` says it: "edit: VID 805 onto the track at z 101: 20 above
  the line (its altitude)".
- **HEIGHT** before placing (PgUp / PgDn by 4, Shift by 16, Home 0; the row's HEIGHT: - n +, -512 to
  400): the preview stands at that height above the ground and so do the objects placed (and the decals
  of the Decals tool) until it is changed; not for the VIDs the game always puts on the ground, the cars,
  regions, flags and the track's objects (`own_height`: the VID can be lifted, its turn is its own, not a wreck).
  **RANDOM HEIGHT** (the row under it: OFF / ON, - n +) adds to it a random amount up to the number, up or down,
  drawn for each object placed - in PLACE: ONE as in SCATTER since 2026-12-02 (the maintainer: "every object at
  random heights"; before, only scattering had the row). A sweep of the palette's 466 objects in the test rig: 295
  get TURN, HEIGHT and RANDOM HEIGHT, 58 of one look HEIGHT and RANDOM HEIGHT; the cars (22) get TURN only - a random
  way along the rails -, as they stand on the rails; the VIDs with the engine's flag 0x200 (keeps the object on the
  ground: units 70, 72, 74, 77, 79, 517 and others, the swamp 414) and the regions (their own level) get no height,
  the 5 wrecks and the track's objects neither turn nor height - the track decides them.
  **HEIGHT: ABOVE GROUND / FIXED LEVEL** (`Ctrl+L`, the HEIGHT row's two buttons before its - n +; changes.md 428,
  paulevs's request on Discord: pieces of a cliff side by side on a slope, their tops on one line; `g_place_fixed`,
  `g_place_level`, `placed_z`): FIXED LEVEL makes the number a level of the map (-512 to 800), and every object placed -
  plan_place's z for a click, the first of a drag and the preview, `decal_step` for each one scattered and the Decals
  brush, the pipeline's pieces - stands at it whatever the ground (or ONTO TRACK's line) under it, its lift over that
  ground kept within HEIGHT's -512 to 400; RANDOM HEIGHT's number is added to the level. `Home` (`height_change`) takes
  the ground's level where the object would go (`ground_level_here`: the cursor's point, the grid's with GRID; with the
  cursor on the bar or the rows the preview's last spot). The first switch to FIXED LEVEL takes the level the preview
  stands at then (the ground there plus HEIGHT), later ones the level left; the two numbers last the game's run, as
  GRID's and HEIGHT's do. The status line's third line says FIXED LEVEL n (`StatusHelpsLevel`), the first how far the
  preview is above or below the ground there (`StatusLevelAbove` / `StatusLevelBelow`), the height tag follows the
  number; the log has each one placed ("edit: VID 624 at 900,1140, FIXED LEVEL 77: z 77, 12 above the ground there")
  and a stroke's z. Nothing of the saved map changes: an object's z (`O_Z`) is its height on the map in either way, the
  ground's below it read only when it is placed.
  The **money crate** (VID 169, one of the track's objects) has its own ONTO TRACK row (N while it is the one
  to place; `g_crate_on_track`): ON puts it on the rail point nearest the cursor as before, now one step of HEIGHT
  (4) higher - the missions' 45 crates stand 5, 7 or 9 over their point, the editor's at 5 looked sunk into the
  rails -, OFF places it loose where the cursor is, on the ground (`Placed::Loose`), as the missions have 8 of them
  beside the track (l04 four 24 - 32 px away, l05 two at 16 - 18, l07 one at 30, l18 one at 6.6); a drag keeps the
  choice. HEIGHT and RANDOM HEIGHT lift it either way (it has one look, so no TURN). The bar's Money crate shows the
  row too (`crate_entry`). Before, PgUp / PgDn worked only on the object just placed (the
  selection); they still do in the Select tool.
  ON reaches as far as the placing helps' ONTO TRACK (`SNAP_REACH`, 30 px; `snap_crate`): a crate placed or dropped
  farther from a rail point lies there on the ground, and the status line says so plainly ("no rail point near: it
  lies on the ground"), not as a refusal. Before 2026-12-03 the reach was 80 px, and a crate the maintainer moved
  jumped onto the track "from too far away"; his words then, "it was meant not to snap to the track, as a toggle",
  are the choice above, now reachable where a crate is handled: with a crate selected in the Select tool N switches
  it (before, N there switched the other objects' ONTO TRACK, which a crate does not follow), and the crate's panel
  has the row too (ONTO TRACK: OFF / ON, `TipCrateTrack`). The status line says which it is: "onto the nearest rail
  point within 30 px" or "loose, where it is put". It stays ON at first: 37 of the missions' 45 crates lie on rail
  points, and his earlier wish (changes.md 97) asked for the choice, not for OFF.
- **TURN: AS SHOWN / RANDOM** (Q): the next turn is drawn in advance (`roll_turn`), so the preview
  shows it, and drawn again after each placing; R / E draw another. For the objects whose turn is theirs
  (not the track's objects or a flag in the wind).
- **PLACE: ONE / SCATTER** (X), per VID (`g_scatter`; kept between runs of the game since issue #6 - the
  string `EditorScatter` next to `EditorHints` in the registry, `<vid>:<0|1>` pairs, only the choices that
  are not the VID's default; before, the choice lasted until the game was closed): the decals of the ground's cover
  scatter by default (`ground_cover`: not the beds, wrecks, buildings, track and industry pieces of
  `NOT_COVER`) and everything else goes one at a time - before, every decal scattered on a drag, also a
  wreck or a paving stone. A decal one at a time: a click puts it as shown, a drag adds none (Shift+drag
  still takes away). An object that scatters (the decals and the plain objects - not units, buildings,
  the track's objects, wholes, hosts of guns, flags, wrecks, regions, cars: `scatter_able`) makes the
  Place tool's click and drag the Decals tool's stroke (`decal_step` with the stroke's VID and army): the
  first where the preview shows it, then 1 + the radius of them a step in the circle (Ctrl+wheel, + and
  -, the row's SIZE), none nearer than the spacing (< >, SPACING) to one of the same VID, each in a look at
  random; Shift takes that VID away in the circle; one step of the history.
- **RANDOM HEIGHT: OFF / ON  UP: - n +  DOWN: - n +** (GitHub issue #23 point 5, "a random height offset within small
  user defined bounds, when placing bushes with scatter"; `g_random_lift_on`, `g_random_lift_up`, `g_random_lift_down`,
  `random_lift_for`): for an object that scatters (PLACE: SCATTER, the decals of the ground's cover and the plain objects
  of the Place tool) and can be lifted, each one scattered stands at HEIGHT plus a whole number drawn from -DOWN to +UP
  (each 0-64, 8 at first; any of the row's - and + turns it on). Until changes.md 429 one number n gave -n to +n (1-64);
  UP = DOWN = n is that, and 0 on one side keeps the objects on the other only (Kuro's request). Neither number is kept
  between runs, as before. It works as TURN: RANDOM does: the first one of a stroke, where the preview stands, takes the number drawn
  in advance - the preview shows it - and the next is drawn after it; each of the others of the stroke its own. Off, or
  for what is placed one by one, nothing changes. `LocoFix.log` lists the heights a stroke gave ("edit: random height
  +UP / -DOWN over h: above the ground ..."). Checked in the rig: 27 flowers scattered at +-16 stood from 13 below to 14
  above the ground, one undo took them away; 11 stone pillars at UP 0 / DOWN 8 from 8 below to 1 below, 11 at UP 12 /
  DOWN 0 from 2 to 11 above.
- **RANDOM MIRROR: OFF / ON** (paulevs's suggestion on the project's Discord, 2026-12-03, "random mirroring for
  scatter tool"; `g_random_mirror`): under SIZE and SPACING while the Place tool scatters a plain object whose frames
  can be turned over (`mirrored::can`; not the decals): each one a drag scatters is turned over left to right or not,
  at random, as Ctrl+M turns one over ("Mirroring"), so a field of one plant shows both of its sides. The first one, a
  click's, stays as the preview shows it. Off at first, not kept between runs, no key. `LocoFix.log` says how many a
  stroke turned over ("edit: random mirror: k of n turned over"); the mark goes into the map with each one.
Checked in the game on a copy of mission 2: the arched bridge snapped onto the left line (1029,724,-81),
Ctrl+G and two flowers (220) on the grid (1216,832 and 1216,864), PgUp three times - the next one 12 above
the ground -, Q - placed at direction 16, R drew 28 -, X and a drag scattering 20 flowers, a cart
wreckage decal (93) dragged placing 1, round bushes (936) dragged scattering 15, PgUp on a selected fort
in the Select tool lifting it by 4, each undone.

**A nudge** (`editor_edit.cpp` "a nudge: Shift+arrows", `nudge`; GitHub issue #23 point 4: "Shift+Arrow keys to move the
selected object on the X / Y axes - in case the grid is not optimal"). With an object selected (in Select, or the one just
placed), Shift and an arrow move it one pixel of the map that way, Ctrl+Shift and an arrow 8 (a cell of the ground); without
a selection the arrows scroll as before. It moves as a drag dropped with Shift does: where it is put, keeping its height
above the ground, a host's guns and pieces riding on it, a region's fog with its height - and not snapped onto a track or
the grid. Each press is a step of the history; a key held down, whose repeats Windows sends with bit 30 of the message
(the key was down before), adds to the step of its first press (`merge_steps`), so one Ctrl+Z takes a long nudge back.
Not nudged, with a line saying so: a train's car (it moves along its track), a rail, a mine (on a rail point), and the
factory, the repair point and the semaphore - their push lines are found by where they stand, and a pixel off they would
no longer meet them; dragged, they find their place on the track. Checked in the rig on l02: a decoration nudged by
two presses and then a key held for ten - three steps of the history, one Ctrl+Z took the ten back; a fort placed and
nudged with its two guns; a rail refused with its line; the build before scrolled the view instead.

**The picture under the cursor** (`editor_edit.cpp` "the picture under the cursor", `sprite_frame`, `frame_hit`,
`picks_at`; the maintainer's report of 2026-12-02: a bush beside or partly under a mining plant was hard to select,
the plant's box took the click). The engine has no test of a picture's pixels: `GetSpriteScr` (0x41fe80) takes the
smallest box. So the editor reads the frame the way `SpriteVid_Draw` draws it - its place (x less half the image's
width, y - z less half its height, plus the frame's top row), its rows of runs and their pixels of 1, 2 or 3 bytes by
the VID's flags - and an object is under the cursor where its picture has a pixel within 2 px of it (a thin pole or a
post can be hit); what has no such picture (a light, a mark of the editor's own) or a frame that does not read keeps
its box. Of the pictures with a pixel right under the cursor the one on top is taken first, as the engine's depth test
leaves it on the screen: each pixel is drawn with the object's z * 8 (0x3fff more with the VID flag 0x8000), 0x400
more for the flat kinds or the pixel's own depth for the kind 1 | 8 | 4 (a building's pixels carry their height), and
the larger depth stays. That is not the order of y: a bush standing lower on the screen than a mining plant's middle
can be hidden behind it, and a click on the plant there takes the plant, not the hidden bush. Then those only near
the cursor or with a box, the smallest first. A click again on the same spot (within 4 px, let go where pressed) in
the Select tool takes the next object there, round to the first (`click_again`); a press there and a drag moves the
selected one as before. The Delete tool, its sweep, the right button's panel and the hover circle ask the same.
Checked in the rig on the template map: a mining plant with a bush hidden behind its body and one whose leaves show
beside its left tower - a click on the leaves took the bush, a click on the plant's body over the hidden bush took the
plant, a click again there the hidden bush, once more the plant.

**What a click would take, lit** (2026-12-22, change 491, GitHub issue #13 "highlight on mouse-over";
`editor_edit.cpp` "what a click would take, lit", `set_hover`, `hover_select`, `HoverScene`; help page 65). The
object a click takes is drawn lighter under the cursor before the click: for the Select tool picks_at's first (the
pick draw_overlay makes for the cursor anyway - no pick of its own), and on the spot of the click before, with the
selected one there, the next one of picks_at's list, the one click_again takes; for the Delete tool what its click
deletes (the group, or a car alone, or with Shift a section of track - the same list its red circles mark); while a
TARGET is picked (a train's PICK..., an arrival's), the unit or building the click would accept (a fort's first gun,
of another army, one that can be hurt - nothing is lit where the click would only say no). The Region tool's right
click opens a region's panel and takes nothing, so it lights nothing. With it
the parts drawn with it: a host's guns and pieces (`group_of`), and what is linked to an object the way a car's turret
is (`O_LINK` with its VID's link, as the drag's picture follows it). The light is the engine's own way of lighting the
unit under the cursor - an object's colour shift in its ObjectExtra (+0x18, Object_SetGamma), with which SpriteVid_Draw
paints the picture's original palette instead of the army's - but the shift is the object's VID's `armyGamma` of its
army made lighter (c' = c * 208/256 + 72 on top of it), not the game's fixed yellow, so an army's colour and a kind's
own (KIND'S COLOUR, changes.md 251) stay, brighter; a picture with no army colour (the civil robots) goes paler. It is
put in for the scene's drawing only (DrawScene_editor, beside the drag's picture) and taken out right after it: an
object without an ObjectExtra gets one of ours for that drawing (Object_SetGamma would make one for good), one with it
gets its own shift back. Nothing is saved, nothing is in the history, a running level has none (the held level only),
nor a map's picture, nor a drag under way. What each kind shows: rails, bridge pieces and decorations are lit like
any object (their pictures); a glow picked by its middle (`pick_glow`) is lit on its own colours; a region's handle
and frame, a water and the effects' marks are drawn by the editor, not the scene, and are not lit (a water is
outlined when clicked, as before).

**Several objects at once** (`editor_edit.cpp` "a selection of several", "several selected: Ctrl+click, a box ...",
`set_several`, `several_objects`, `finish_box`, `toggle_selected`, `delete_several`, `lift_several`, `draw_several`; the maintainer's
wish of 2026-12-02). In the Select
tool Ctrl+click puts an object into the selection or takes it out, and a drag from a point with nothing under it
draws a box: let go, what stands in it is selected - an object whose foot (x, y - z) is in it, a gun or a piece by its
host, a region whose whole rectangle is in it, a hand-laid light by its middle; with Ctrl held the box adds to the
selection. A box of a few pixels is a click on the ground (nothing selected). A box over objects and a line leaves the
line's rails unless the row's BOX TAKES is WITH RAILS ("Mirroring" below); a box with nothing in it but rails takes them,
whatever the row says (it was drawn for them: "only rails: taken" in the log). Each object selected has its circle and corner marks
round what its picture shows (its frame's pixels, not the image, which is often far wider), the one clicked last white and the others yellow; the status line says how many. A drag of any
of them moves them all by the same step, keeping their places to each other, as one object is moved (the height above
the ground kept, the guns and pieces riding with their hosts, a region's fog); one step of the history, one Ctrl+Z.
A press on a selected object, or within the corner marks round its picture, takes the whole selection (before, a press
just beside a car's pixels started a box and the selection fell back to nothing, then to the one car: the maintainer's
test of 2026-12-02, "and dragging the selected objects?"). What keeps to the track goes where the drag is let go
(`drop_several`), and while the button is held all of it is drawn where it will go (the picture of a drag, below):
- with rails in the selection everything moves as one block: the rails are taken up and laid again at the new place
  by the mirror's machinery with a shift instead of a mirror (`transform_selection`), put on the map's lattice by the
  nearest rail end as a paste puts them (`track_place`) and as high above the ground as they were; the trains on them,
  the factories, posts, mines and crates by them and the push lines between their points go with them; "moved with
  the track by +71,+50: ...";
- without rails each selected train is laid where a dragged car goes (`move_train`): the car the drag took, else a
  selected car of that train, onto the track near its new place, the others coupled along the track as they were; with
  no track there, along its own track to the point nearest to that place (`nearest_own_dot`) - so a train never leaves
  the rails and never hangs in the air; only where even that has no room it stays, and the line says so;
- a factory, repair point, semaphore, mine or money crate without its rails goes as when dragged alone
  (`resnap_on_track`): onto the track near its new place, with its line made anew, or where it was let go when there is
  none;
- all of it one step of the history (`merge_steps`); the line says what went where: "moved the selection by +215,+260 -
  2 objects - 1 trains along their own track (no track there)".
Shift+arrows (Ctrl+Shift 8) still move only what is off the track; the cars, the rails and what keeps to the track
stay, and the line says how many (the maintainer's decision). Checked in the rig on the sandbox (`build\rig\t10`,
`t11`, English, 1024 x 768): a train of four with two mod cars boxed and dragged by its third car onto the line down to
the fort - "1 trains onto the track there", the car taken at the cursor; with two trees boxed as well, dragged there
(the trees moved by the drag, the train on the line) and onto open ground (the train along its own track to the
nearest point); with WITH RAILS a box over the train, the trees and the junction beside them (9 rails) dragged one
step of the lattice (+71,+50): all of it laid again there, the train on its rails; each undone in one step. The
painted gravel bed of the ground stays where the rails were (the ground is not moved, as with the mirror). Del deletes them all in one step (a car only
itself; Shift+Del with a car its whole train, as before). PgUp / PgDn (Shift by 16) raise or lower
every object of the selection that can be lifted by the same step, each with its guns and pieces and within its own
limits (-512 to 400), and Home puts each on the ground under itself (`lift_several`; a right click on a selected
object opens its panel alone and ends the selection, so the panel's HEIGHT row moves that one object); one step of the history. The train cars, the rails, the objects the game always puts on the
ground and the regions (a region's level moves a whole sheet of water; one region selected alone still moves its level)
stay, without stopping the others, and the line counts both: "moved 10 objects by +4 in height (one undo) - 2 stay:
...". Before (paulevs on Discord, 2026-12-04), only the object clicked last moved. Ctrl+C copies them all - the guns and pieces with their
hosts, the rails with their beds, a train with the rails under it ("A train and the rails under it" below) -, Ctrl+V pastes them with the first one at the cursor and the
others where they stood from it, Ctrl+D beside the group (its whole width + 8 px), also into another editor (the
clipboard's format holds a list since its first version, unchanged); the copy is selected as several. Ctrl+X cuts them: that copy, then their deletion as
Del's, one step (651, `cut_selection`: nothing when the copy leaves cars out or the rails' deletion would take what it
does not hold); the undo of a Del or a cut selects them again. A click on
one object, a level change or a selection of one ends it; an undo or a redo keeps it, without what the step took
away (650, `keep_selection`). Checked in the rig on the template map: a plant
and a bush by Ctrl+click, dragged together (+40,+20, one undo), a box over the plant and two bushes, Shift+arrows,
Ctrl+C and Ctrl+V of the three, Ctrl+D beside them, Del of the pasted ones, Ctrl+click taking one out, each undone.
Not checked: a paste of several into another game's editor (the clipboard's format did not change).

**The height during a drag** (`drag_height`, `end_drag`, `place_dragged`; the Discord report of 2026-12-13, "Dragging
object will reset its height"). PgUp / PgDn / Home or Shift+wheel while the left button holds a drag - one object or
several - do not lift at once: the change is kept with the drag (`Drag::raise`, `to_ground`), each liftable object is
drawn at the height it will have (its root's change, its guns and pieces riding on it; the height tag shows it), and
when the button is let go the drop is made as without it and then the change as the keys make it on the selection
after the drop (`lift`, `lift_several`): an object that far above the ground where it lies, what the track puts at
its height (a factory, a fort, a post, a mine) from the track's height there, a region its level; the drop and the
change are one step of the history (`merge_steps`, "move"; without a move "object height"). Esc or the right button
cancel the change with the drag. A car dragged alone says at once that it cannot be lifted; with rails in a selection
of several nothing is drawn higher until the drop (the block is laid again there). Before, the keys lifted the object
as a step of its own in the middle of the drag and the next move of the mouse put it back at the height it had been
dragged with (`continue_drag` places each object at the ground there plus its height above the ground at the start).
The step of a drag is the cursor's point of the map (`continue_drag` adds the camera's move since the press,
`drag_follow_camera` once a frame): the map scrolled with the middle button, the arrows or the edge while the button
is held, the objects stay under the cursor (the Discord report of 2026-12-13, "Incorrect behaviour of objects when
holding them and moving around the map": they went the other way with the middle button and stayed with the arrows).

**The picture of a drag** (`editor_edit.cpp` "the picture of a drag", `drag_show_begin`, `drag_show_update`,
`DragShowScene`, `edit_drag_hides`; the maintainer's test of 2026-12-03 with BOX TAKES: WITH RAILS: "wasn't dragging
WITH RAILS supposed to show everything as it moves?" - the free objects went with the cursor, the rails, the trains and
what keeps to the track stood where they were and jumped when the button was let go). While a selection of several is
dragged, every part of it is drawn where the drop will put it, and not where it stood:
- with rails, the block where `transform_selection`'s shift lays it - on the lattice of the map's other rails by the
  nearest rail end (`track_lattice`, the first half of `track_place`) and at the height the drop gives it
  (`track_rise`, the second half): each rail, bed and bridge piece there, the trains on them moved with them, what
  stands by the track by the track's height, the rest as high above the ground there as it was, a gun or a piece on its
  host, the push lines between the block's points with it. The cars of a train standing only partly on the block (they
  go) and the push lines over the block's rails that do not go with it (they lose their way) are not drawn. The free
  objects are moved by the drag as before but drawn on the lattice with the rails, where the drop puts them;
- without rails, each selected train where `lay_dragged_trains` (the drop's own code) lays it - tried on the map and
  every car put back at once as the undo puts it back (`restore_car`; a car not back exactly as it was would be logged
  as "NOT back"); the factories, repair points, posts and mines where `resnap_on_track` puts them (`plan_resnap`, its
  first half). What stays (no room on the track, a factory's door) is left where it is; the free objects move by
  themselves.
Nothing of the map changes until the drop, which is the same code as before: each part's shown place and frame are put
into the object only while the engine's `Graphics_DrawScene` draws, and its own are put back right after it, bit for bit
(`DragShowScene`) - so the engine draws each part once, there, as it draws everything: with its shadow, its army's
colours, turned over when it is, with what it links (a flag, a post's halo, a turret). The parts that go at the drop
(the cars of a train standing partly on the block) are not drawn: the engine's `World_DrawLayer` and its shadow pass ask
`edit_drag_hides` for each object (`view_culling.cpp`, and `zoom_view.cpp`'s filter of layers 0 and 7). A first version
drew the parts after the scene as pictures of their own (`Graphics_DrawVid`, as the Place tool's preview) with the
originals left out: 2-7 ms a frame more, without shadows. The painted gravel bed and a building's sand stay on the
ground where they were (the drop does not move the ground either), and a region keeps moving by itself, off the lattice
by less than a step until it is let go. A factory's or repair point's new push line and the posts it gets come at the
drop (the old line stays drawn until then). The
selection's circles, corner marks and the mines' squares and labels are drawn on the picture. Where the block lands is
worked out once a frame at most, only when the drag's step changed - the lattice's place, and the height only when
that place changed; the trains are tried again when the step changed. Esc or the right button while the left one is
held cancel the drag: everything where it was, nothing in the history, "drag cancelled - everything stays where it
was" (before, Esc let the drag go where the cursor was and opened the Menu panel, and the right button did nothing).

**The Delete tool's filter** (`editor_edit.cpp` "the Delete tool's filter", `delete_takes`, `delete_groups`; a suggestion of
paulevs on the Discord: "with a filter you will be able to remove specific VID types (rails, bushes, enemies, etc)").
The Delete tool has a row above the bar: TAKES: ALL (as before) / THIS KIND / RAILS / PLANTS, DECOR / BUILDINGS / UNITS,
TRAINS / EFFECTS and ARMY: ALL / OURS / ENEMY / NEUTRAL / PIRATES, the two together (the enemy's units). The click, the
sweep and the circle under the cursor take only what the filter lets through - `pick` gets the filter and passes over what
it leaves out, so a bush under a fort is taken when the fort is not; a gun or a piece is judged by its host, which it goes
with. THIS KIND is one VID: Alt+click on an object takes its kind (whatever the filter, as a pipette), its picture stands
after the button; chosen with none yet, the first object deleted gives it. The kinds: RAILS - the rails (their beds go
with them, Shift+click a section as before); UNITS, TRAINS - the cars, every unit class but the buildings (units, robots,
creatures, flyers, the balloon, the mines and money crates the game counts as units) and the guns; BUILDINGS - the classes
BUILDING and DEPO (the factory, the repair point, the fort, the mining plant) and the other hosts of guns or pieces (the
citadel, Charybdis, the crusher, Scylla); EFFECTS - the palette's group EFFECTS, every region and the flat light spots;
PLANTS, DECOR - the rest (plants, trees, stones, the lands' decorations, the decals, the semaphores). An army is asked only
of what has one in play (cars, units, buildings and hosts, guns): with an army chosen the rails, plants and effects stay.
The status line's second line says what it takes ("Delete takes only: ...") while a filter is set. The filter lasts while
the game runs. Checked in the rig on l02: RAILS and a sweep across the station - only the 10 rails under it; Shift+click
there - the section; PLANTS, DECOR - 13 plants and decorations, none of the rails and buildings; BUILDINGS with OURS and
then ENEMY over a fort of each - only that army's fort with its two guns; Alt+click on a decoration, then a sweep - only
that VID; each undone.

**Copy, paste, duplicate** (`editor_edit.cpp` "copy, paste, duplicate"). Ctrl+C copies the selection - the
object with its guns in their sockets and its pieces (`group_of`) -, Ctrl+V puts a copy with its first
object at the map point under the cursor (on the grid when it is on), Ctrl+D one beside the original
(its width + 8 px to the right, whole steps of the grid when it is on); each is one step of the history,
and the copy is selected in the Select tool so it can be dragged at once. A copy keeps the original's
VID, turn, army, height above the ground, a post's red, a region's size, flags, fog and splash, a unit's
behave and a factory's build list (its `State`, put on the new object through `apply`); a building gets
its footprint flattened as a placed one. A factory, repair point or post pasted without its track has no
line of its own (dragged onto the track it snaps and gets one); rails, the cars on them and the push lines
between their points are copied since the mirror ("Mirroring" below; before, rails and cars were left out),
and a train takes the rails it stands on by itself ("A train and the rails under it" below). Checked: a fort placed across mission 2's line, copied with its two guns, pasted and duplicated
(each "and 2 more"), both undone. Several selected are copied together ("Several objects at once" above).

**Between two editors** (GitHub issue #21, idea 3; `clip_bytes`, `clip_from_clipboard`). Ctrl+C puts the copy on the
Windows clipboard too, so Ctrl+V pastes it in another game's editor running beside this one - two games of two
folders, two languages, two maps. The clipboard holds it in a format of its own, "OpenLocoland editor objects"
(`RegisterClipboardFormat`): "OLOB", the format's version (1), the copying game's process and the count, then per
object what the copy keeps - its VID and the VID's class, its place from the first object, its height above the
ground, turn, army, a post's red, a region's size, flags, fog and splash, a unit's behave, a factory's build list,
a frozen frame, and the index of the host a gun or a piece belongs to - and as text (CF_UNICODETEXT), a line an
object, so a paste into a text editor shows what was copied. A paste is the normal paste: the copy's first object
at the cursor (the grid when it is on), one step of the history, the copy selected. Ctrl+V takes the clipboard's
objects when it has them - its own copy too, the same bytes - and this game's last copy when the clipboard holds
something else since. A clipboard of another version of the format or cut short is refused ("the clipboard holds
objects of another version of the editor", "... not whole") and nothing is pasted; a VID this game does not have,
or has as another class (an objects.res of a mod), is left out and named, its guns with it. After the lists comes a
tail ("OLX1", `CLIP_MORE`; an older editor stops before it and pastes the rest as before): per object a byte of flags
(1: a rail or bridge piece taken for a train, 2: a train's order follows), the order (task, point, target, wait,
radius, chase, a factory's rebuild), the order's rail point as an end of a copied rail, and the mod's name of a mod's
VID ("folder:id", `mods_name_of`) - a mod's VIDs are numbered when the game starts and the same car can have another
number in another game, so the paste asks for the name (`mods_number_of`) before it checks the VID. Checked in the test rig with two games of two folders running at
once (Polish): an enemy fort turned to 32 and raised by 12 copied with its two guns on a meadow at 70, pasted in the
other game on a meadow at 100 - "paste - 3 objects from the clipboard, copied in another game", the fort turned the
same, 12 above its ground, its guns in their sockets; a windmill frozen on frame 2 of 6 pasted there as FROZEN: YES,
FRAME: 2 OF 6; a clipboard of the format's version 99 refused ("another version of the editor", nothing pasted).

**A train and the rails under it** (`editor_edit.cpp` "what a train stands on", `rails_under`, `decks_under`,
`with_track_for_cars`, `put_copy_train`, `paste_orders`; the maintainer's report of 2026-12-02: a locomotive, a platform
car and two mortar cars of a mod selected, Ctrl+C refused "select them too (BOX TAKES: TRACK TOO)", Ctrl+V "nothing
copied yet", the mirror the same - "nothing happened"). The editor's tools refuse only what the engine cannot do, so a
selected car now brings what it stands on by itself, for Ctrl+C, Ctrl+D and the mirror alike, with no switch to set:
- **What is under a train.** The way along its track from one end to the other: the rail points of its cars (each
  end's point and the one its link leads to) joined by the shortest way through the links (`dot_path`), every rail whose
  own link is a step of that way, and at either end the rail beyond the joint the last car stands on (the one going on
  most straight). A junction's other branch, which only shares a point with the way, is not taken. With the rails come
  their beds (as `clip_of` always took them) and the pieces of a rail bridge whose deck carries them (`decks_under`, the
  test of `deck_bridge_under`). In the copy these are marked as the train's (`Clip.for_cars`); the status line says
  "N train cars with the M rails under them". Only cars standing on no rail at all are left out, and the copy or the
  mirror is refused only when every selected car is such ("the selected train cars stand on no rails").
- **Where Ctrl+V puts a train.** Both ways, by what is under the cursor. On a track - the train's first car's place from
  the cursor is within the placing's reach (`track_spot`, 40 px) of a rail - the train goes onto that track and the
  rails it brought are left out: the cars are made at the spot and laid along the track as a drag of a train lays them
  (`put_copy_train`, `move_train`'s way: one car first, the others coupled behind and in front, the order turned when it
  comes out the wrong way, each car's backward flag as it was, `lay_problem` asked). The car under the cursor is tried
  first, then the first and the last car, each also turned round; where the track is too short for all of them, the
  cars from the locomotive's end that fit are put and the line says how many did not ("N train cars did not fit: a car
  would stand past the end of the track"); only when not even one car fits is nothing pasted, with the reason ("the
  train is not put onto this track here: ..." - another train in the way, the end of the track). Elsewhere, on open
  ground, the train comes with its rails, laid as copied track is (`lay_copy_rails`), and stands on them. A rail of the
  copy lying exactly where the same rail already lies (the same VID, look and place within 1 px) is not laid twice: the
  map's rail is used. A copy of track the user selected (rails not the train's) always lays its rails as before.
- **Ctrl+D** puts the copy beside the original by the cars' width (the rails under them do not count) and aims it like
  a paste: beside a train standing on a long line it goes onto the same line, to the left when the right has no track.
- **What the train keeps.** The cars' order, their coupling and which way each stands, the army, each car's settings
  (its `State`), and the train's order: a point of the copied rails goes to the new rails' point (`ClipEnd order_at`), an
  area to the same place from the train, an attack as it was, a target while that object still stands there, other
  points where they lie on the track; an order whose point is not on this map's track is left out and counted. A mod's
  car is copied by its mod's name, so it pastes in another game with the same mod as that game's car.
- **The mirror** takes the rails under the selected cars and their bridge pieces into the selection (`mirror_selection`),
  so the train is turned with the track it stands on; on a curve the way is cut at the train's ends, as a box would cut
  it. Another train standing partly on those rails loses its cars as before ("taken away").
- A new check in `lay_problem`, for the paste and a drag of a train alike: a car whose middle is more than
  `CAR_PAST_END` (12 px) from the middle of its two rail ends hangs past a dead end; it is refused as "the track from there is too short for the train (a dead end)".
- Nudging with Shift+arrows stays refused for the cars, the rails and the buildings on the track (the maintainer's
  decision), with a shorter line: "Shift+arrows do not move VID %d: it keeps to the track". A drag of several moves
  them ("Several objects at once" above).

Checked in the rig (2026-12-02, English, `build\rig\t2` - `t7` of the branch's build): on the sandbox the enemy's
train of 3 selected with a box and copied ("3 train cars with the 3 rails under them"), pasted on open ground (3 rails
laid, the train on them), pasted onto the main line ("pasted onto the track"), Ctrl+D beside it on the same line,
mirrored left-right and top-bottom on its own rails, each undone; a train of ours of four - a locomotive, a gun car and
two mortar cars of `examples/mods/mortar-test` - built in the editor, selected with Ctrl+clicks and with a box, copied,
pasted on open ground and onto another line, its duplicate gone left onto the track where the right had none; pasted
onto a short piece of track: "2 laid, 2 left out", the locomotive and the gun car kept; in Run the level the pasted train
driven with the right button along the line, the mod's cars shown as "Charybdis mortar car"; the enemy's train pasted
onto another line kept its patrol ("keeps its order: task 4"), pasted into l09 it was left out ("its point is not on
this map's track"); on l09's double-track arched bridge our train of four with the mod's cars mirrored left-right with
the 3 rails and 4 bridge pieces under it (all 4 cars on the mirrored rails), undone, and a train pasted onto the
bridge's other track; at 1920 x 1080 on the sandbox the box, both mirrors, the copy, a paste on open ground and Ctrl+D,
each undone. Not checked: a paste into another game's editor with the mod (the name is in the clipboard's tail, read by
the same code), a train on a ramp, an order's point on the train's own rails after a paste with its rails.

**Mirroring** (`editor_edit.cpp` "the track in a copy; the mirror", `mirror_selection`, `mirror_copy`, `mirrored_direction`,
`lay_copy_rails`, `paste_at`; the arithmetic in `editor_mirror.h`; a player's wish of the Discord, 2026-12: "Ability to
mirror a selection of rails and/or entities - select a part of a map, and mirror it either as clipboard contents or what
is already selected"). **Ctrl+M** mirrors the selection left-right where it stands, **Ctrl+Shift+M** top-bottom; the Select
tool's row MIRROR: LEFT-RIGHT / TOP-BOTTOM and the Menu's MIRROR THE SELECTED (left-right; the Menu has two columns of
eight now) do the same. With nothing selected the copy is mirrored instead - this game's last copy or the clipboard's,
put on the clipboard again -, so the next Ctrl+V pastes it mirrored around the cursor. One step of the history each.
- **Rails in a selection.** The Select tool's row BOX TAKES: OBJECTS / WITH RAILS (`g_box_track`, off at first, kept while
  the game runs; WITH RAILS was TRACK TOO until the maintainer's test of 2026-12-02, who could not find the switch nor
  tell what it did: each button has its hint now, OBJECTS saying that rails alone and a train's rails are taken
  anyway): with WITH RAILS a box takes the rails whose middle is in it as well (Ctrl+click took a rail before too).
  A selected rail shows three small marks, its ends and its middle. Rails still do not move with a drag. A box with
  only rails in it takes them with the row at OBJECTS too, and a train takes its rails by itself: the row widens a
  selection, it is never needed for an action.
- **Track in a copy.** Ctrl+C takes rails now, each with its bed or supports, the cars that stand with both ends on the
  copied rails (coupled as they were) and the push lines whose two ends are points of the copied rails. A car's ends, a
  post's rail point and a line's ends are kept as "end 0 or 1 of the copy's rail n" (`ClipEnd`), not as places: the
  rails are laid anew and their points are the new rails'. A paste lays the rails with `lay_copy_rails` - World
  `CreateObject` one by one in the order the map had them, as the Track tool's `lay_step` does and loading links them,
  the ground under each by the Track tool's own rule (`rail_ground`, taken out of `lay_step` for both: the cells a rail
  lying on the ground crosses and the ring round them to its level, the next ring half way - until 2026-12-03 the ring
  half way, below -; nothing under rails on the supports or above the ground),
  a rail that would give a point a 7th link left out and counted - moved by less than a step onto the lattice of the
  map's rails (`track_place`: the map's rail end nearest to its first rail's), its first rail as high above the ground
  as it was, or, where an end of one of its rails meets a rail end of the map the opposite way, at that end's height, so
  the piece joins the track there. What stands by the track's height keeps its height from the rails (`keeps_level`: a
  bridge's pieces, the track's own objects, a wreck on the rails), everything else its height above the ground, a gun or
  a piece its height from its host (on a slope a pasted mining plant's gun stood at its own ground's height before). The
  cars are made on the new rails' points (`put_car_ends`) and coupled; the lines are added on a map whose lines are the
  editor's. A car is copied with the rails under its train (below). The clipboard's format is version 2 when the copy holds track (an
  older editor refuses it whole rather than lay the rails as loose objects) and version 1 as before when it does not.
- **A mirror in place** takes the selection as such a copy, mirrors it (`mirror_copy`) and puts it back onto the same
  objects: the axis through the middle of the selected rails' ends (so the mirrored rails lie on the same lattice, and a
  line through the selection meets the track again at both ends), without rails through the middle of the objects. The
  objects move and turn - they stay the objects they were, a factory keeps its plan and a train its order -, keeping
  their height above the ground as a drag does (a region its level, what stands by the track its height). The selected
  rails are taken away and laid again in their mirrored shapes, in the map's order; a ramp stays raised at the same
  end. A selected car brings the rails under its train and the bridge pieces under those (`rails_under`,
  `decks_under`, below). A train with every car on the mirrored rails is mirrored with them, selected or not (its ends put on the new
  rails' points, an order to a point of those rails taken along); the cars of a train standing only partly on them go,
  as with deleted rails; the money crates and mines on their points move with the points. The push lines between points of
  the selected rails go to the new points (a building's line stays its own: the repair point's `through` line after
  either mirror); a line with one end elsewhere that lost its way goes, the script's are counted. A post beside mirrored
  track is put across it (turned over the line through its rail point along the rail): the engine's posts stand to the
  right of their trains, and a plain mirror would leave it on their left, no longer the owner of its line. `undo` now
  applies a step's removals before its insertions (the mirrored rails out before the old ones in - both at once could
  give a point a 7th link, which the engine drops for good) and takes a car that stands on changing rails off its
  points first.
- **The mirrored look** (`mirrored_look`). A direction is not the same angle for every object, so: the rails and
  what has their 37 frames (beds, the supports, the pipeline, the footbridge) by their shapes - each of the 12 shapes
  is the mirror image of another, `mirror::rail_shape` finds it from `rail::ENDS` -; a bridge by the line its look lies
  along (`editor_bridges.h`: across and down stay, the two diagonals change places, either mirror); units, cars, posts,
  the factory and the repair point by their angle (256 - d left-right, 128 - d top-bottom: 0 is up the screen, clockwise),
  as the engine and the track turn them; a host of guns to the turn whose sockets are the mirrored ones (the mining
  plant's tower is to the left at direction 0: left-right it becomes 128, not 0); the rest by their pictures
  (`looks_in_mirror`: the first frame of the standing animation in each direction, the pixels a look turned over has
  in common with another against the pixels either has): the look that is this one's mirror image where the VID has
  one (0.8 and more of the pixels; the look itself from 0.97, a picture the same both ways) - the authors' own picture
  of it, lit as every picture is -, top-bottom that look turned half round, or not turned where the looks cover half a
  turn only (look k and look k + n / 2 of different widths: the fence 626). The guns go to their host's sockets and the
  pieces to their slots for its new turn.
- **Drawn turned over** (`mirrored.cpp`, `mirrored.h`). An object of one picture, of looks that are kinds of it and not
  turns (a tree's five shapes: no look is another's mirror image), or whose look has no mirror image among the others
  has no look that faces the other way. Left-right it is marked and drawn turned over by the engine's own sprite code:
  the mark is a command of the object's stack saved with the map ({171, 0, 0, "Mirr"}, as a frozen animation's hold),
  and the four functions of SpriteVid's vtable that read an object's frame - the draw 0x450f10, the shadow 0x451df0,
  the bake into the ground 0x4520f0 (a decal in play), the height mark 0x44fb60 - go through wrappers that put the
  offsets of a mirrored copy of the VID's frames into the VID for the call (each row's runs and pixels the other way
  round, the shadow's points turned over in the other order; made when the first marked object of a VID is drawn; the
  offsets counted from the VID's own data, so its palettes - the armies' colours, the scene's light - stay the ones in
  use). The picture's own light is turned over with it. In play the engine would take the command at the end of an
  animation's cycle and drop it (and Object_Update deletes an object whose death has played, so nothing is put back
  after an update): when a level is loaded to be played the marked objects go into a list of mirrored.cpp's and their
  commands out of the stacks. A turned host has its sockets and its pieces' slots on its other side (`sockets_at`,
  `kinds_of`), its linked object (the VID's link) at the mirrored offset; the editor's picking and marks read the frame
  as it is drawn (`mirrored::frame`); the state, the history, the copy and the clipboard (version 2) carry the mark.
  A second mirror takes the mark off again.
- **The mission's points follow.** What the mission holds by map points goes with what the points stand on: a train's
  order - its rail point, the object it is to attack (the order's VID at its place), the area a mirrored train watches -,
  an arrival's entry and task points, a factory plan's points and a start train's points go to the new places of the
  rail points of the mirrored rails (kept as the copy's `marks`, mirrored with it), every train's, not only the
  mirrored ones'; a factory keeps its plan and its later units (they hold the factory, not its place); a polar rat's
  route is turned over with it (`rat_route_code`: which of l16's three and turned over which ways, kept in the object's
  state, so an undo, a paste and a save give it the route from where it stands).
- **What it cannot do** (the status line says the counts):
  - top-bottom, an object of one picture (or of kinds, not turns) keeps its picture as it is: that mirror shows its far
    side - what was its back -, which is not painted; its left is still its left, so the picture as it is is the
    nearest one, and a turned-over draw would be further from it;
  - the ground is not mirrored: its heights, its picture (the painted textures, a gravel bed painted into it, the
    lowered beds of water and lava) and so the water and lava that show through it - the sheets' tiles lie on a grid of
    128 px over the whole area and show wherever the picture is lower than their level. A selection is objects, not an
    area; the picture is the ground as it is seen at a slant, with its light painted in, and editor_ground.cpp keeps
    four more layers in step with it (the original it restores to, the painted textures, the land's own colours laid
    out by the GRID it was read with, the GRID whose light it shows). Left-right the picture's rectangle could be
    turned over exactly (its light with it); top-bottom it cannot - ground hidden behind a slope is not in the picture
    and the slopes' light would point the wrong way - and would have to be drawn again from the land;
  - a line of the mission's own script (a map whose script the editor does not write) is not the editor's to move: it
    is counted in the status line; saved under a new name the lines become the editor's.

**Turning a selection** (`turn_block`, `change_selection`, `change_copy`, `turned_look`; the arithmetic in
`editor_mirror.h` "turning"; the maintainer's report of 2026-12-03: a block of three parallel lines with their curves and
crossovers selected, "R and E do not work for turning tracks?" - he wanted the same junction the other way). **R** turns
the selection a quarter turn to the right (clockwise on the screen), **E** to the left, as one block, when it holds rails
(a single rail too) or several objects that are not one train alone (a train alone, a single object: R / E as before).
One step of the history; the result stays selected, so R again turns it on. With nothing selected in the Select tool
the copy is turned instead, so Ctrl+V pastes it so (as Ctrl+M mirrors it). It is the mirror's machinery with another
change: the selection taken as a copy, the copy turned (`change_copy`), put back onto the same objects - the rails taken
away and laid again in their turned shapes in the map's order, what stands on them, the trains, the push lines, the
orders and the mission's points with them, the ground under the rails by the Track tool's rule, each object as high
above the ground as it was (a region at its level, what stands by the track at its height).
- **Which turns the rails allow.** The engine's table of the 12 shapes (`Rail_Action`'s end vectors at 0x47e908 /
  0x47e938 and 0x47e998 / 0x47e9c8, read from the exe: the same as `rail::ENDS`) has ends that are steps of a lattice of
  35.5 x 25 px - (0, 1), (1, 0) and the four diagonal (1, 1). A quarter turn of that lattice, (u, v) to (-v, u) in its
  steps, takes every step to a step and every shape to a shape: to the right 0 <-> 1, 2 <-> 3, 4 -> 8 -> 7 -> 10 -> 4,
  5 -> 9 -> 6 -> 11 -> 5 (a ramp stays raised at the same point: the group 1 / 2 changes where the turned shape lists its
  ends the other way round). None is missing, so R / E turn by a quarter; a half turn is two of them. The lattice's
  steps are not the same length across and down the screen, so a turned block is drawn longer one way and shorter the
  other (a straight of 4 rails down the screen, 200 px, becomes one of 4 rails across, 284 px) - the track is the same,
  joined where it was joined. An eighth of a turn takes no lattice onto itself (a straight step would become a
  diagonal one, which is longer: the rails would no longer meet), so there is none. The middle of the turn is the
  lattice point nearest to the middle of the rails' ends, so the turned rails lie on the same lattice as the rest of
  the map's (without rails: the middle of the objects); every place from it is turned in the lattice's steps
  (`mirror::turn_offset`), exactly for a whole number of steps.
- **The things of the track** (issue 552; `sort_track_things`, `stands_on_track`, `track_things_snap`): the factory,
  repair point, semaphore, money crate, mines and the mine marker, Charybdis, fort, mining plant, citadel, crusher and
  Scylla - the kinds `snap` places. One stands on a track when `snap`, the placing test itself, would put it where it
  stands (within 3 px); its track is the rail whose way passes nearest to the point `snap` went to. With that rail in
  the block it goes with the block and is then snapped onto the turned or mirrored rails as placing snaps it - the place
  and look that track gives (a crusher's form, a Scylla's jaws, a factory at its spur's end), a crusher keeping its end,
  its guns in their sockets and its pieces at their places, not turned over (the crates and mines follow their rail
  points as before). Without it, it stays where it is with its pieces, guns and line, and the status line says how many
  stayed (`MsgTrackThingsStay`; only such things selected: nothing turns, `MsgTurnTrackStays` / `MsgMirrorTrackStays`).
  A selected piece (a crusher's drum) stands for its whole. A thing of the track standing free (a fort away from the
  track, a crate on the ground) turns as any object. The mirror follows the same rule; the drag of several
  (`drop_several`) and the copy turned on the clipboard do not change (a paste snaps as placing does). Before, a
  crusher selected with a wall and turned went round the block's middle like a building - off its rail, in the form of
  another way of track, its drums on what stood there - and one turned with its rails took the place of the turned
  rails but the diagonal form across a straight track (its direction a quarter of 256 on, where its four forms cover
  half a turn).
- **The looks.** Rails, beds, the swamp's supports, the pipeline and the footbridge by their shapes; a bridge piece to
  the look whose step is the turned step (across and down change places, so do the two diagonals); an object of one
  look, or of looks that are kinds of it (a tree), keeps its look and only moves; everything else a quarter of its
  looks on - 64 added to the direction where its looks are a multiple of 4 (the look nDir / 4 further on, exactly), 128
  where they cover half a turn, and 64 within its own half where they are two kinds of half a turn each
  (`halves_of_kinds`: every look's mirror image is in its own half). The fence 626 is such: looks 0-3 a wall (down,
  rising, across, falling), 4-7 a picket fence the same four ways; until changes.md 453 it got 128, so every wall came
  out a picket fence along the same line and every picket fence a wall (a player's report, 2026-12-20); since 485 the
  palette's kinds (below) give 626 that rule first, and `halves_of_kinds` stays for a type with no kinds given. That is where a turn differs from a mirror, which looks for the picture
  that is each look's mirror image: the angle that is honestly a quarter turn of a diagonal way on this lattice is 50
  or 78 and not 64 (`mirror::turned_direction`), but a step of the looks is the one rule under which four turns, and an
  E after an R, give back the very direction (a unit facing along a diagonal track ends within a look or two of the
  turned track; a car takes its way from its rails anyway). A picture drawn turned over (mirrored.h) goes the other way
  round and stays turned over; a turn never turns a picture over. A semaphore stays on its side of the track (a turn
  keeps the trains' right on their right; a mirror has to put it across), a region's sides change places (each in the
  other's steps), a watched area's middle turns with the block, a polar rat keeps its route (it can be turned over,
  not turned by a quarter; two turns give it the route turned over both ways).
- **The kinds of one VID** (changes.md 485, `editor_kinds.h`). Twelve VIDs' looks are different things, not one
  thing turned: the fence 626 (a white wall's four ways, looks 0-3, and a white picket fence's, 4-7), the platform
  stairs 818 (a plain ramp on the even looks, stairs on the odd ones, eight ways each), the tall building 816 (the
  building, 0-7, and a small golden spire, 8-11), the tall building 808 (a glass dome, 0-3, and a round building, 4-8),
  the mine annex 168 (the annex, 0-7, and a tower with a crane arm, 8-15; 16 and 17 are empty), the oil tank 885
  (standing, 0-3, and lying, 4-7), the oil pipes 632 (an arch, 0-2, and a zigzag, 3-5), and the five the maintainer
  marked on the question sheet (2026-12-22): the blue bush 121 (round, 0-3, and square, 4-7), the road posts 871 (short,
  0-1; an obelisk, 2-3; golden, 4-7; white, 8-11), the signs 887 (a gear, 0-2; a red cross, 3-5; tools, 6-8; a dollar,
  9-11), the lava stream 801 (a mound, 0, and a pool, 1) and the small mushroom 921 (five colours, a look each). The
  missions use both kinds of the first seven. A kind of one look keeps it (R / E say it has one direction, TURN:
  RANDOM gives it). 121 and 871 are decals too: the Decals tool's strip (DECORATIONS) shows them as their kinds, at the
  place of the VID's row of `GroupDecals` (issue 513, `panel_strip`) - the row stays one, the whole VID by its old name,
  so the list of decals `[` / `]` step through from another tool (`g_decals`) has every decal once; a mod's type of
  either with another number of looks is its one entry again. A kind picked there or in the land's group is the
  Decals tool's brush, and R / E, TURN: RANDOM and a scatter keep it; "decal:" and the status line name the kind.
  A look in none of a VID's kinds is unused: the mine annex 168's looks 16 and 17 are empty pictures (no pixel in
  any frame - of the palette's 335 VIDs the only empty looks of an object that is drawn at all; the tornado 421 and
  the invisible railway killer 99 have no picture in any look and are left as they are). Nothing reaches such a look:
  R / E from it go to the next look of a kind that way, TURN: RANDOM and a scatter draw only kinds' looks, a pick
  that would keep a turn on it (a turn left from another VID) takes the first kind's first look, no icon is drawn
  from it; an object a map already has in it (none of the 20 missions has one) loads and saves as it is, a block's
  turn and a mirror leave its look; it draws nothing and a right click finds no panel on it, so selecting it (a box) says "Mine annex - an empty look (16), nothing
  drawn" (`unused_look`, `NameUnusedLook`). `game/editor/palette.tsv` gives each kind a row of its own with its looks in turning order and the
  VID's number of looks (`0-3 of 8 half`, `1,3,5,7,9,11,13,15 of 16`; the build writes `0,1,2,3/8h` into the game's
  copy and the kind's icon from its first look - `patch_data.palette_looks`, which also checks the count against
  `objects.res` and that no look is in two kinds). The palette, its search and the strip above the bar show each kind
  as an object of its own with its own icon and name; picking one puts the turn placed on its first look (one of its
  own stays). The kind of an object is the one that holds its direction's look - nothing is added to a map: the
  object is the VID with its direction as ever, so old maps and the missions load and save the same objects. R / E
  (placing, a selected object, the panel's TURN) step through the kind's looks only (`kind_turn_step`); TURN: RANDOM
  and a scatter draw one of the kind's looks (`kind_random`); a block's quarter turn is a quarter of the kind's looks
  (half of them where they cover half a turn; a kind whose looks do not split so - the round building's five, the
  pipes' three - keeps its look, as an object of looks that are kinds does); a mirror takes the whole VID's look where
  it is of the same kind (the rising wall's mirror image is the falling wall) and otherwise the look of the kind facing
  the mirrored way. The status line, the strip's tip and the object's panel name the kind (`kind_name`). A mod's type
  of such a VID with another number of looks is one object again (its first row stands for it, the others are not
  shown); a mod's own type has no kinds - a mod would give them with the same `looks` column in its palette.tsv, which
  is not read yet. Left as they were, by the maintainer's answer: the resource crate 176 (small / big), the tall building 3
  819 (four colours), the big mushroom 920, the flag 774, 252 and the stones 227, 283, 284 (sizes).
- **What the status line says.** "turned by a quarter turn to the right: 12 objects, 40 rails, 3 train cars with the 6
  rails under them - R / E again for the next quarter", with the mirror's notes (rails a 7th link kept out, cars of a
  train standing only partly on the block taken away, lines that lost their way). The test log has the block's own
  rails alone before and after (`track_report` of them: the places where an end joins nothing among them - a turn
  leaves as many) and a signature of every rail's place, height and shape and every object's place and turn, so four
  turns can be compared with the start.

Checked in the rig (2026-12-03, English, 1024 x 768; `build\rig\turn-a` - `turn-e` of the branch's build): the
maintainer's junction (Two Sides ChokePoint, a box WITH RAILS: 32 rails with their beds) turned by R four times - each
time the block's own rails had 6 open places before and after, and after the fourth the rails' signature was the one
before the first; E after that gave the third turn's state back, R the start again; one Ctrl+Z took a turn back (the
picture the same as before it); the block copied, the copy turned by R with nothing selected and pasted turned;
POLIGON's enemy train with the 14 rails of its two lines and their crossover turned four times (4 open places each
time, the rails' signature back after the fourth; the cars stand where the engine puts them on their rail points - the
map's own cars were saved a fraction of a pixel and one direction step off that, so the first turn settles them once,
and from then on every turn and E give the same places back), mirrored with Ctrl+M and undone, turned left and run:
the enemy's train drove along the turned lines and across the turned crossover from one line to the other; a single
rail turned by R (a straight across to one down the screen, in place) and back by E; the fort, a single object, turned
a step of its 8 looks as before.

Checked in the rig (2026-12-02, the sandbox and three missions, English and Polish, 1024 x 768; `build\rig\m2` - `m12`
of the branch's build): a box with TRACK TOO over the sandbox's junctions and passing loop - 28 rails and the enemy's
train of 3 - mirrored left-right (the train on the mirrored loop, "track joints" 0 to look at, 10 ends of track for the
4 before: the six ends the box cut), undone (4 ends again) and redone, then top-bottom, undone; the same box with the
repair point, its `through` line and its post: after either mirror the line is the repair point's again at the mirrored
places, the post beside it on the right of its trains, undone; a mining plant turned to 96 (left-right 32, top-bottom
160, its gun in the mirrored socket), a fort with its two guns, a unit (112 -> 144 / 16), the fence 626 and the
high-rise 898 (their looks by their pictures), a wreck (look 13 -> 19 of 32), the arched and the lattice bridge (64 <->
192), the pipeline (a raised curve, frame 14 -> 15 / 27), copied, the copy mirrored top-bottom and pasted, undone; the
junction copied and pasted, the copy mirrored and pasted beside it, the train with the six rails under it copied and
pasted (3 cars on the new rails), all undone to 181 rails and 4 ends; after the left-right mirror a locomotive of ours
placed on the main line and, in Run the level, sent with the right button up the mirrored branch: it drove through the
mirrored junction and stood at 1384,1228 on the branch (the test command `D`), Check the track "nothing to report"; on
l09 the double-track arched bridge over the river with 19 rails and 77 objects mirrored top-bottom (the bridge's pieces
in the other diagonal's look under the mirrored rails), on l06 the junction on the swamp's supports (19 rails, 0 to
look at), on l11 a piece with ramps (13 rails, 0 at two heights; one V at the cut). The turned-over draw (`build\rig\n1`
- `n3`): a citadel with its gun and six pieces, an oil derrick with its glow, a dandelion tree, a lantern plant, the
high-rise, the fence 626 and a fort - left-right the citadel, the tree and the plant drawn turned over (the citadel's
pieces on its other side), the fence look 1 -> 3 and the fort by its sockets; saved and loaded again ("8 objects of the
map are drawn turned over"), Run the level (the plant turned over in play, with its shadow, error.log as before);
top-bottom the tree, the plant and the citadel kept their pictures ("8 objects of one picture keep it"); left-right
twice gave every object its first look and place again; the turned citadel copied and pasted, mirrored again; the
junctions' box once more: "1 of the mission's points followed". Not checked: a paste of track into another game's
editor (the format's version 2 is read by the same code as this game's own copy), the 7th-link refusal, a drive over
mirrored ramps and supports (their joints are the network's answer only), an arrival's, a plan's and an attack order's
points after a mirror (the one point that followed was the sandbox's own), a polar rat, a decal turned over baked into
the ground in play.

**The weapons' ranges** (2026-12-22, change 490, GitHub issue #26 point 1: "a visual range of the guns, like in
the game's own editor"; `editor_edit.cpp` "the weapons' ranges", `g_ranges`, `weapon_ranges`, `draw_ranges`; help
page 59). The Select tool's row ends with RANGES: OFF (the default, kept while the editor runs, never saved) /
SELECTED / ALL. On, every armed unit or building - of the selection (a train's or a fort's armed members, as
`armed_of` finds them; a selected car itself; a selection of several, a box or Ctrl+clicks, whole - since 658), or
of the whole map - gets two rings round its point (x, y - z, as it is drawn) in the army's colour (`RANGE_RGB`,
AREA's colours). The solid line is `battleRange` (weapons.tsv 0x18, how far it fires), with a faint fill inside;
the thinner dashed one is `detectRange` (0x14, where Object_FindTarget looks for a target), both taken from the level's weapons' table,
so a mod's weapon (its `weapons.tsv` row merged in) shows its own numbers. The weapon is the object's own, else
its linked turret's (`armed`'s rule: a combat car carries none). The rings are circles in map pixels; Object_FindTarget's
distance is an octagonal one (factions.cpp's note), so on the diagonals the real reach differs a little from the ring.
A car and its turret at the same point with the same numbers draw once; an object whose rings do not reach the
view is skipped. OFF reads nothing. The money crate is left out (its "weapon", 60 px, is how a train picks it up:
`in_fights`). Since change 658 the rings are circles, not rows of dots (one FillRect a dot made 5,600 - 9,900
calls into the device a frame with ALL over a big base, 3.6 - 6.6 ms): the rings of one army and one kind are one
union - `editor_ranges.cpp` (`ranges::arcs`: each ring less the arcs inside another ring of its group, the
crossings worked out; `ranges::bands`: the fire's union as 3 px bands, so its fill is as faint over twenty guns as
over one) -, made again only when a key of the shown rings changes (their places, armies, numbers, kinds: a
move, a placing, a deletion, an undo, another army, a mod's weapon, another selection, another map) and drawn as
triangles in one list (`FillBatch`: a call every 1024 quads), only the pieces in the view; the lines are as thick
in the window's pixels at every zoom (`zoom_now`) and lie on a darker edge, so they read on grass, snow, lava and
a night map's ground. ALL: the fire 2 px, the sight 1.5 px dashed, the fill alpha 0x30; SELECTED: 3 px, 2 px,
0x40, brighter; ALL with something selected draws the selection's rings over the rest in SELECTED's look. The
ranges cost about 0.2 - 0.4 ms of CPU a frame with ALL on mission 20's base or SHEN-KA-DOO (one or two calls). The tips are short (a 1024 x 768 status line holds about 125 characters; the
weapons' two names are on help page 59). Checked in the test rig on the laptop (1024x768 English, 1920x1080 Polish):
the mod mortar-test's mortar (detectRange 700, battleRange 600) placed for the red army and the yellow one, one
selected - SELECTED drew its rings alone, ALL both in their armies' colours, OFF none -, and the row on mission 3's
copy. Not checked then: a fort's guns, a combat car's turret, a frame's cost with ALL on a big map (658 measured
it, changes.md).

**The history's limits** (`editor_edit.cpp`, "object state and the undo history"). Undoing and
redoing far crashed the editor: a train car's state kept the pointers to the rail points its two ends
stand on (`RailPos`), but undo and redo take rails away and lay them again - `RailDot_Release`
deletes a point no rail uses any more and `RailMap_AddDot` makes a new one -, so a car put back by
`ACT_UNDO_INSERT` (which runs `Engine_OccupyDots`) wrote into a freed point and `Engine_UpdatePosition`
read from one. A car's ends are now kept by the places of their points and of the link's other end
and found again when the car is put back (`RailMap_FindDot`, `RailDot_FindLink`, as `RailPos_Load`
does); a point that is gone leaves the end empty instead. The history is bounded too: a stroke of the
ground's tools keeps the rectangle of the picture it changed before and after (10 bytes a pixel, tens
of MB for a stroke across a big map) and the game has 2 GB, so at most 500 steps and 256 MB of them
are kept, the oldest going first (`trim_history`; "the history keeps the last ..." in `LocoFix.log`). The status line says it at the first step of a run of trims - after that step's own message - and Ctrl+Z at the trimmed start says the older steps were dropped for memory (`MsgHistoryTrimmed`, `MsgUndoTrimmed`).
Checked on the sandbox: the reinforcement's locomotive deleted, the main line's section under it
deleted, 4 rails laid, three strokes of Ground height, a factory and a fort placed, then undone past
the start and redone past the end three times - the build before crashed at the undo that put the
locomotive back (`EXCEPTION!`, EIP 0x40a241 in `Engine_LeaveDots`), this one does not, and the
locomotive stands on its points again; 510 turns of a fort left 500 steps.

**Laying track** (the Track tool, key 3; `src/LocoFix/rail_rules.h`). The first click starts a
line - at the end of a rail of the map near the cursor, or at the point of the rail lattice of
the nearest rail end - and the next click lays a section of rails toward the cursor (`run_to_cursor`)
and ends the line, so the click after it starts a new one (at a rail's end within 20 px: going on is
one click more; before, every click went on from the last rail, and a click meant to start elsewhere
laid rails there): within a
step of the line's end (71 x 50) the step of the lattice (one of the 12 shapes of VID 610, 71 x 50 px
or their halves) whose end is nearest to it, any of them; farther off a run toward the lattice point
nearest to the cursor - each rail the one of the three that go on from the last (straight, a curve to
either side) whose end comes nearest, while that brings it nearer, at most 40 - laid with one click as
one step of the history, so a long straight or a curve round is one click. **The tool lays what is
clicked** (the user's choice): over other rails, across their joints, as a dead end, turning sharply,
at another height - the engine takes all of them (rails at two heights do not link; a dead end stops the
trains, a sharp turn reverses them; the missions have each of these). A rail of the run where the same
rail lies already is not laid a second time since 2026-12-03 ("Dense track" below: the engine only shares
its points, and the twin stayed when the other was deleted). The rules only choose which shape a step means -
one joining the line's last rail when there is one (`rail::plan` / `plan_track` with `lay`). The one
rail not laid is one that would give a point a 7th link, which the engine cannot take ("Too many
links"); the status line says only that ("this point already has 6 rails"), its ends red - the run
stops before it. The preview's end shows whether the click joins the track (see "The track's joints"). The preview draws the rails of the click always (the 6-link one too), wherever the
cursor is, also over the bar - before, a step that broke a rule was not drawn at all and the
preview seemed to vanish with the cursor far off. The right button or Esc cancels a line started (a second one the
tool). A click of the middle button (a drag of it pans the map, `mouse_pan.cpp`) deletes the rail under
the cursor (of the rails whose box holds it, the one whose middle is nearest), with its bed and what
stands on it (below), as one step of the history; when it was the last rail of the line being laid,
the line goes on from the point before at that point's height. (For a while the right button deleted
the rail instead: a right click meant to end a line took its last curve away and the next clicks of a
star junction - several curves from one point - were laid from the wrong point and refused.) Before
this, every click was checked by all the rules of a whole line: a line across POLIGON's main line at a
joint was refused there ("does not join the rails at its end") though `map_tool.py track` laid the
same line in one go, and so were the authors' own dead ends, duplicates and joints at two heights.
Checked in the game on POLIGON at the joint 993.5,1375: four curve branches, a vertical across the
joint in one click (a run of 4), three ramps from it (PgUp) until its point (1011,1375) had 6 links
(the test command `D`), the 7th refused with its ends red, a curve laid again (shared points); a run
of 8 rails in one click, then 3 with a curve; saved, `check-track` listing the dead ends, the
duplicate and the joints at two heights; run with a locomotive of ours patrolling east through the
cluster, `error.log` without `R_DOT`, `R_MAP` or `RAIL` lines (only the four `ENGINE ...: 0 rail 1`
lines the untouched POLIGON has too). The rules
are those of `map_tool.py track` (MAP_RULES.md 3) in C++: `rail_rules.h` mirrors `plan_track`,
`rail_candidates`, `rail_ends_at` and `track_cells` of map_tool.py, and `tools\test_rail_rules.py`
compares the two on generated cases (see "Working with the code"). A rail is created with World
`CreateObject` at the shape's direction (`RAIL_DIRECTION`) and the line's height: `Rail_Construct`
runs `ACT_CHANGE_DIRECTION`, which puts its two points into `g_railMap` and links them to the
rails at its ends, as loading does. The rails of the map are read with their ramps and point
heights (`rail::rail_of`), so a line starts at a ramp's end as well, and the rules see only the
rails whose points are at the line's height. A line continuing a rail takes the height of its
rail point there (and its VID); a new one
the ground under its first rail - the rails stand 4 below the ground - and the ground is flattened
only where the rail lies on it or under it: a cell the rail crosses whose ground was at most
`FLAT_SLACK` 4 below the track's level, or above it (a cutting), gets the level, the cells around such
cells half the way, from their height before the line (the same rule as `map_tool.py track`'s, so a
flat line laid in one go gives its grid); written with `World_SetGroundZ` and undone with the rail. A rail above the
ground - a ramp's climb, a raised line, a dip under a line - leaves the GRID as it was (2026-11-05, the
user's rule): raising it to the track's level made a ridge in the picture's relief (`relief_for`), its
bed's edges ragged, while the embankment's look is the bed's - the decal, baked into the picture in
play, or the Track tool's PAINT BED band, which follows the rail's height and a ramp's climb. (The
authors' l11 does have the GRID 6 above its raised rails too - z 105 and 116, a band of 3 cells over
ground 101-105 - and 10-15 above its ramps' z; their picture was painted beforehand and is never made
from the GRID, so it shows no ridge.) Checked on POLIGON (flat, GRID 70): two ramps up, four rails at
z 88 and two down - 20 cells changed, 1-4 up at the two ramps' feet, none under the raised part; the
older build's line beside it for comparison (`build\shots\_ba.png`: the ridge's ragged lower edge
gone); a locomotive of ours patrolling over it in Run the level, up, along and down and back. Extern 81 `ReCalcGridZ(int unit)`, which `export.lgc` describes as recalculating the
grid with a unit's size, is not used: it is not implemented in the exe and is about one object's
footprint, not the cells along a track.

**The track's joints** (issue #7, "looks connected but is not"; `rail_rules.h` `end_state` and
`track_report`, the same as `map_tool.py` `rail_end_state` and `track_report` - `check-track` prints it -,
compared by `tools	est_rail_rules.py` on generated pieces of track and on every map of the game;
the editor's `track_joints`, `draw_track_marks`, `joints_status`). How the engine links rails, read from
the code (`Rail_Action`, `RailMap_AddDot`, `RailMap_FindDot`, `RailDot_Search`): a rail's two points are
truncated to whole px, a point within 2 px (|dx| and |dy| under 2) at the same height is shared, and each
point links to the point found at its look-out three quarters of the sprite out - on the lattice that is
where two rail ends meet pointing opposite ways at the same height (MAP_RULES.md 3), off it within 2 px;
a rail laid half a rail along over another merges into it. A train reverses where the turn between the
link it came on and the next is 0x20 (45 degrees) or more; two rails linked end to end never turn that
much (the 12 shapes: at most ~35 degrees at a point), so the one linked joint a train cannot go through
is a V - two rails sharing a point, nothing the other way. So each rail end is one of: linked; **two
heights** (rails end there the opposite way only at other heights); a **V** (trains turn round there);
**not joined** (other rails end there at an angle the engine does not link: a horizontal and a diagonal
touching); a **near miss** (no other rail ends there but the end lies within 8 px of another rail's way);
or the **end of a track** (a siding, the line beyond the map's edge). The 8 px: on the lattice an end is
on a joint or at least 25 px from the next one, and none of the 20 missions has a lone end within 14.5 px
of another rail (l15's nearest); the engine's own reach is 2 px. The Track tool shows them all: a small
yellow square at an end of track, a red diamond with a dark rim at the others and at a point of more than
6 links, each at the height of its point (a ramp's raised end, two diamonds one above the other at a joint
at two heights); the third status line counts them ("track ends: 37 (yellow) - to look at: 42 (red: near
miss 4, two heights 14, not joined 19, trains turn round 4, over 6 rails 1)"). Rails laid twice are not
marked (the engine only shares their points). What the campaign shows (the 20 missions, `check-track`):
2-40 ends of track each (l14 40, l18 28, l08 26 - sidings, depot stubs, the main line past the edge), red
on two maps only: l12's four V's (the ends of a double track hidden in the rocks, one place) and l15's one
joint at two heights (1881,350: 142 against 153); 0 near misses, 0 not joined. **The issue's reference was
wrong there**: the old `check-track` linked only ends that coincide exactly, and listed The Factory's
1739.5,725 as a dead end - a diagonal laid half a rail along over the next one, whose point 1757,737 has
two rails and links on to 1721,712 in the game (the test command `D`); its 26 ends lying on other rails are
the same (curves centred half a step off, 3-link points of the line in the game). The Factory now: 14 ends
of track, nothing to look at, 2 rails laid twice. The marks are a view: they add nothing to the history
and change nothing of the map; the report is computed again only when a rail changes (a hash of every
rail's place, height, direction and VID, a walk over the rails a frame - l12 1.6 ms, the test map 2.9 ms,
once) and drawn as Direct3D triangles in one list (`FillBatch`, a triangle now goes into it as well as a
rectangle) after the regions' frames - no lock of the back buffer. Checked in the game on `tjtest` (the
sandbox with a V, an angle, two heights and a near miss each in its four mirror images, a point of 8 rails,
plain and swamp rails at the same and at other points' heights, destroyed rails, a ramp the right and the
wrong way, a rail twice): the log's count the same as `check-track`'s (37 ends of track, 42 to look at: 4
near, 14 two heights, 19 not joined, 4 V, 1 over 6 links; 1 laid twice), the marks on their joints, and `D`
showing the plain and swamp rails linked at the same points' height, apart at the swamp rail's lower point,
and the 8-rail point with 7 refs and 6 links (the engine dropped two).

**The network's answer** (issue #24, a tester's report on v0.2.12: "the track connection marker reports
incorrectly a good connection"; `rail_net.h`, `track_joints`, `run_end_state`). What the marks, the preview's
dot, snap and Check the track called joined was the look of the track: two ends meeting the opposite way at
one height, an end whose look-out landed within 2 px of another rail's point, or whose point another rail's
look-out found. The engine is narrower (engine.md "The rail network"): a rail links only through its own
look-outs when it is laid, so where only one of two look-outs finds the other's point the link is there only
if that rail came later in the map; a link into a rail's side turns 45 degrees or more, and trains reverse
there; a 7th link is dropped. Found in the game on a tester's map (CaptureTheGear, from the Discord): its
diagonal ending at 745.5,250 in the middle of a curve laid after it had no mark ("0 to look at") while `D`
showed its point 763,237 with one link only - no way on. Every pair of rails of the lattice tried (12 x 12
shapes, 9 x 9 places, both orders): the look and the network differed at 1008 rail ends - 816 called joined
where trains find no way on (an end in a curve's middle, two diagonals whose tips are a step apart, a rail
laid half along past another's end), 192 called an end of track where trains go on (two curves laid half over
each other as an S). Now the network answers: `track_joints` lays the map's rails one by one in its order on a
copy of the network (`rail::Network`: `RailMap_AddDot`'s whole px, `RailMap_FindDot`'s first point within 1 px
at the same height, `RailDot_Connect` both ways with 6 a side, the VID's size and altitude, the engine's ramp
tables) - as loading builds it, which is what Run the level and a played map run - and at every rail end asks
whether a train going toward it finds a link on within 0x20 of its way (`RailDot_Search`'s turn). The look
(`track_report`) only names what is wrong where it does not (`network_report`, `truthful`): an end the look
took for joined is "not joined" where other rails end, "trains turn round" where it links only at a sharp
angle, a near miss where its look-out lands on another rail's point or it lies within 8 px of a rail's way,
else the end of a track (yellow); an end the look took for unjoined that has a way on gets no mark. The
preview's dot and the snap lay the click's rails on that copy as `lay_step` will lay them (place, direction,
height, VID) and take them off again (`Network::mark` / `back_to`). The words of a V are now "the rails link
here only at a sharp angle (a V, or an end linked into a rail's side)" (six languages). `map_tool.py
check-track` gives the same list (`network_report`, `rail_network`; `tools/test_rail_rules.py` compares the
two on 405 random orders of rails and every map of the game, and finds them the same). In test mode the
copy's answer is compared with `g_railMap`'s at every rail end after each change, and where they differ the
log says so ("the network laid in this session differs from the map's order at N rail ends"). It never did in
the runs below: a rail laid goes to the end of the layer list, and so does one an undo puts back (it links
again then) - the session's network is the map's order. Checked in the game: CaptureTheGear before - no
mark at 745.5,250, "0 to look at" - and after - a red diamond there, "near miss 1", Check the track "2 of 2:
near at 745.5,250" -, the network and the copy the same at all its 658 rail ends; the 20 missions loaded one
after another in the editor with the Track tool, the counts the same as before at each (l12's four V's, l15's
two heights) and the copy the same as `g_railMap` at every rail end; on POLIGON a diagonal ending in the middle
of a main-line rail (-36,1375), then a curve from the next joint whose middle is under that end (laid after
it, as on the tester's map): the curve's preview dot
green "joins the track there" before - its end leads nowhere - and light now; laid, nothing to look at before,
now the diagonal's end a near miss and the curve's end yellow (6 ends of track, the copy agreeing). Ctrl+Z /
Ctrl+Y of the curve 1 near / back; the diagonal deleted (middle button) 0 to look at, put back by Ctrl+Z - laid
after the curve now, its look-out links into the curve's point: "trains turn round 1" at the curve's dead
end, as `D` and `map_tool.py` give it. A spur of three rails laid from the main line's joint 425.5,1375
(green, nothing to look at), then Run the level: a train of the arrivals, selected and sent to the spur's end
with the right button, drove through the junction and the spur's two joints and stood at its end (`D`: the
locomotive at 596,1425).

While a line is laid, the preview's end is the same question asked before the click (`run_end`: `end_state`
of the run's last rail end among the rails there and the run's own; since issue #24 the network's answer,`
`run_end_state`, above): a **green** diamond where the rails of
the click will join the track, an **orange** one where they end at a rail without joining it (a near
miss, two heights, an angle, a V), a light one at a new end of track; the run's other points are small and
light (before, every point was green), all red when the 6-link limit keeps the run out. The first status
line says it in words instead of "ok" - "ok, the end joins the track there (green)", "ok, but the end stops
5 px from a rail without joining it (orange)", "... meets a rail at another height - not joined", "...
meets rails at an angle", "ok, but the end links only at a sharp angle - trains could only turn round there (orange)". Laying is as
before. Checked in the game on `tjtest`: a run of two straights onto the near-miss cluster's loose end
(green), a curve ending 5 px from its vertical (orange, "5 px"), a curve onto a V's straight from the same
side (V), a destroyed swamp line's rail onto the swamp rail at the plain rails' height (two heights), a
diagonal onto the joint of the two-heights cluster (angle), and a line laid (two rails, one step of the
history: the counts 37 -> 39 ends of track, Ctrl+Z 37, Ctrl+Y 39).

**Snap** (`snap_run`, the row's SNAP: ON / OFF, on by default and kept while the editor runs like the
row's other choices; `g_snap`). When the rails of a click would end at a rail without joining it (the network's answer, `run_end_state`) - a near
miss, an angle, a V; not two heights, which would take a ramp - the run's last one to three rails are laid
again along the lattice, by at most one rail more, so that the run reaches a rail end within 44 px of
where it would end (half a diagonal rail) pointing the opposite way at the height of its point (or within
the engine's 2 px of it); the nearest such end wins, then the fewest rails. Off the lattice - a rail end
up to 8 px from the lattice of a new line, whose first run is not tied to a rail yet - the run is moved by
those px instead, its start with it. Nothing already laid moves; the preview shows the snapped run, its dot
green, and the status line says "ok, snapped: the end meets the rail end at x,y and joins it (green)"; the
click lays it as one step of the history and the log names where it would have ended. With SNAP: OFF
`next_step` returns before the snap: the rails are laid exactly as before. What it can and cannot do: on
the lattice two lines meet only at the joints of their rails, and a turn shifts a line by whole steps, so a
run that ends on the side of a straight line mid-rail, or arrives square to it, usually needs more than a
few rails to turn into a junction - snap leaves those (orange, said in the status line). Tried on random
pieces of track with the rules of `map_tool.py` (the editor's search, ported): of 122 runs ending at a rail
unlinked, laying again the last 1-3 rails by at most one more joined 18; two more joined 24, but with
loops round to come back from the other side, which is not a snap. The search plans only the ways that
arrive at a rail end the opposite way, and is kept while the run and the rails are the same: 0.06-1.0 ms on
`tjtest` (13-15 ms before that filter). Checked in the game on `tjtest`: a straight run ending at a
diagonal's end at an angle laid as two curves that join it (not joined 19 -> 18, Ctrl+Z / Ctrl+Y one step
each), a near miss 5 px from a vertical re-aimed onto the next loose end, a new line 3 px off the lattice
of a rail it meets moved onto it (laid at x 74 and 145 instead of 71 and 142, ending at 180.5,875), SNAP:
OFF - the row's tip shown, still OFF after Select and back - laying the first case as clicked (two straights,
not joined 19 -> 20) and previewing the second unsnapped; the map saved after two snapped runs has every
rail and bed of the map before unchanged, 4 rails and 4 beds more, the GRID the same. (The angle case joined the
diagonal of the mirrored cluster beside it, which rises the other way - an end can only be met pointing the opposite
way.) On a ramp and with swamp rails (2026-11-12): a line of two climbing rails (PgUp) from ground 70 toward a
diagonal two ramp steps up (points 98), and a new swamp line (V) toward a swamp diagonal (points 105), each arriving
at an angle, were laid as two curves - climbing, z 66 and 77, and swamp rails at z 98 - that join it: the test
command `D` shows the points 159,1512 and 195,1487 linked at 98, 443,1512 and 479,1487 at 105 (the first line 0.5 px
off the diagonal's lattice, joined within the engine's 2 px).

**A snap never doubles a rail** (the review of 2026-11-12, finding 2; `doubles_a_rail`). The search takes per step
the rail the plan would take and checks only where the way ends, so it could reach a near rail end Q, go on along
the existing rail from Q to its far end T with that rail's own shape and arrive at T joined - T being nearer won,
and the snap laid a second copy of that rail (found with the Python port of the search on the sandbox's line: from
709.5,350 toward 709.5,250 it laid the rail at 745,275 again; in the game "laid twice" 1 -> 2). A way that lays a
rail where the same rail lies (the same shape, place and heights) is not taken now; another target wins or the run
is laid as clicked (that case: two verticals, orange, "laid twice" stays 1). Laying a rail twice yourself is as
before - snap only acts when the run would end unjoined (a rail laid along an existing one, checked: laid, "laid
twice" 1 -> 2).

**Deleted rails** (the review of 2026-11-12, finding 4). The worry: rails marked deleted might stay in `map_rails()`
and count for the 6-link limit and the start's direction while the marks, the dot and the snap leave them out. They
do not stay: a deletion or an undone lay is `ACT_UNDO_REMOVE`, which takes the object out of the layer lists (not
drawn, not updated, not saved; a rail also leaves the network, `rail_take_out`), and `map_rails()` walks the layer
lists - so every path sees the same rails and main's behaviour was right. Checked in the game on `tjtest`: at a
joint of the sandbox's line four rails laid from one point, a fifth refused ("this point already has 6 rails");
after one of the four was undone (Ctrl+Z), and in another run deleted with the middle button, the same fifth was
laid. The editor's own filters for deleted rails, which could never match, are gone: one list for all.

**The level a new line is laid at** (the review of 2026-11-12, finding 1; `plan_laid`, `new_line_level`). A line
that goes on from a rail keeps that rail point's height; a new one is laid at the ground under its first rail's
centre (as `map_tool.py track` does). The preview, the dot and the snap planned with the ground at the start point
instead, and `lay_step` took the ground under the first rail only when it laid it - on uneven ground the dot said
"joins it (green)" and the click laid the joint at two heights, or orange for a run that did join; the moved (off
the lattice) snap was the most exposed. Now every plan of a click - the run, its 6-link shortening, each snap
candidate - is made at the level its rails will be laid at, and `lay_step` takes that level from the step; the
preview is drawn there and the status line names it. Checked on `tjtest` (a bump of ground 80 under the first rail
of a new line from ground 70 to a rail at 70): before, green and laid at 80 (two heights 14 -> 16); now orange
"meets a rail at another height", laid the same; a start on the bump whose first rail lies on flat ground: green,
laid at 70 and joined (orange before); a new line on flat ground: green as before.

**Dense track** (the round of 2026-12-03; the maintainer: laying dense track is "really easy to get irritated" and
his crossovers "head not the way I would like" - his map Two Sides ChokePoint: three lines 25 px apart from the west,
turning together to the south-east and to the south, crossovers between them at the bends, and a factory's line
stepping onto two lines 35.5 px apart). What the lattice allows, from the shapes (`rail_rules.h` ENDS, in steps of
35.5 x 25 px): lines lie side by side one step apart at the closest - 25 px east-west, 35.5 px north-south, 20.4 px
across diagonals (offset by one step in x or y) - and his three lines are that close everywhere. A crossover on a
straight stretch is two curves, and two curves shift a line by two steps whatever lies between them (east-west (4,2)
steps: 50 px; north-south (2,4): 71 px; diagonal via east-west or north-south: 40.8 px across), so at one step apart
no crossover fits on a straight, in any direction; at two steps one does. Where the lines turn (each line's curve
at the same place, one step apart before and after), one curve fits: from the outer line one step (half a rail)
before the bend onto the inner line's diagonal, and from the inner line's diagonal laid on past its own curve, off
its middle, onto the outer line - which is what his crossovers were, built with half-shifted rails laid first to make
a joint at the half step. The engine links such a rail (engine.md "The rail network": its point a quarter of the
sprite out is the other rail's). The study of the round (kept with the round's notes, not in the repository: a Python port of the
tool's run, plan, network answer and snap on the 8 symmetries of the lattice x the two ways a bend is laid x spacings
1-3 x both sides): laid from a straight into a diagonal (E->SE and its seven mirror images), the one-click parallel
line never came out right (the run turns first and runs straight after - the greedy run takes the step that brings
it nearest), and no single-run crossover existed at spacings 1 and 3; laid from the diagonal into the straight it
did. Before, every case behaved exactly as its mirror images. After the changes below every case can be laid as a
parallel in one run (2 clicks, + R where it is laid from the straight) and crosses over in one run in both directions at
every spacing; how many of the click spots tried give the crossover rose in nearly every case (E->SE at spacing 2:
16 -> 51 of 227), fell by one in 16 cells at spacing 1 (a start in a rail's middle that the old free start turned
into an odd curling run of 5 rails), and differs by up to 5 of ~250 between mirror images (the other ways are sorted
by their points' coordinates, which mirrors do not keep). What changed:

**A line from a rail's middle** (`rail_middle_at`, `start_entry`, `line_start`, `rail::plan`'s `start`). A click on
the middle of a straight rail (no curve, no ramp; within 20 px, as a rail's end) starts a line there, at the rail's
height; its first rail goes along that rail either way or curves off it in its way, and is linked to it. The status
line says "the middle of a rail - a line from here goes along it or branches off". Before, such a click started a
free line: the first rail could take any of the 24 steps of the lattice, and a crossover from half a rail before a
bend came out as a diagonal or a curve the wrong way round. Where the point is also another line's joint (his middle
diagonal laid on past its bend crosses the right vertical at the vertical's joint 390.5,450), the line may go either
way along both: the curve off the diagonal came out off the vertical (shape 6, south then south-east) before that.

**Other ways of a run (R / E)** (`other_ways`, `run_ways`, `step_way`). Between the same start and click there are
often several runs of as many rails - turning first or last, the other curve. While a line is open, R steps to the
next of them and E back; the preview, the dot and the snap follow the way chosen, the status line says "way 2 of 3
(R / E: another way)" and the hint under the cursor "R / E: another way". The ways are the runs of as many rails or
fewer from the start to where `run_to_cursor`'s run ends with no more curves than it or than the fewest any way has,
found by a search bounded by what a rail can cover (2 steps each way) that remembers the places from which nothing
reaches the end (a run of 10 rails took 77 ms in the rig without that memory, a hitch at every step of the cursor),
at most 8, runs of up to 14 rails. When `run_to_cursor`'s run would end at a rail without joining it (near, at an
angle, a V) and another way joins there, that way comes first.

**The snap at a rail's middle and the end pointed at** (`snap_run`, `SNAP_POINTED`). The snap also aims at the middle
of a straight rail, arriving along it (the run merges there as at a joint), and only at the rail end or middle
nearest to the cursor or within 8 px more of it, or at the ends and middles of the rails under the cursor (within 8
px of their way). A click on a rail asks for a join there: the snap acts also when the run ends loose beside it - the
run comes to the lattice point nearest the cursor, and a crossover clicked onto the neighbouring line's diagonal at
its joint ended 20 px short of it, yellow (the test map of the round: from the outer line's middle 532.5,800 half a
rail before its bend, a click on the inner diagonal's joint 710,900). Before, it took the nearest end to where the run would end. The
study's case: three stubs side by side, a new line from a free point ahead and to the side clicked onto the middle
one's end (8 directions x 3 starting places x 9 clicks a few px apart): at one step apart all 216 clicks were laid
onto a neighbouring stub, green, and at two and three steps none joined; now 144 of the 216 join the middle stub at
every spacing, and the 72 from the third starting place (an approach at 45 degrees, which no way of the click can
bring in along the stub) are left orange as clicked instead of joined to the neighbour.

**Rails lying there already** (`same_rail_at`, `lay_step`). A rail of the run where the same rail lies - VID, place,
direction and height - is not laid again, nor its bed; the line goes on over it and the status line says "N of the
run's rails lie there already - not laid twice"; a click whose rails all lie there already ends the line without a
step of the history. The engine only shares such a rail's points, but Check the track lists the twin and one stays
when the other is deleted. His map had four twins, two made between his saves of 08:32 and 08:42 (the south-east
curve at 426,450 and the vertical at 355,350): a run started at a joint in the middle of a line can go either way
from it, and the nearest way to the click was along the curve lying there.

**The hint off the track** (`hint_over_rails`). In the Track tool the hint under the cursor takes a side of the cursor
where its box covers no rail's way (with 6 px round it), and is not drawn where every side has rails - his pictures
showed it over the neighbouring lines right of the cursor, where the next click goes.

Not changed, the engine's limits: a crossover between lines one step apart on a straight stretch; a vertical line
stepping onto its neighbour 35.5 px away going on south (his factory corner: the right line can reach the left one
only where the two turn south-west, with one curve at 390.5,575). What still takes several clicks: a branch half a
rail along a run being laid (lay the run, then start the branch on its middle - his factory diagonal onto the right
vertical is two runs, 4 clicks). Checked: see the notes of the round (the before / after tables) and the rig folders
`build\rig\tc-tool2-before`, `tc-tool2-after` (his map's junction rebuilt click by click with the old and the new
build), `tc-drive-before2`, `tc-drive-after2` (trains on his map before and after the crossovers were finished).

**Check the track** (the Menu's CHECK THE TRACK, after REDO - the Menu had two columns of eight and seven
then, of eight since the mirror's row; `check_track_start`, `check_step`). What `check-track` lists - rails laid twice, points of more than 6
links, joints at two heights, V's, rails meeting at an angle, near misses: `track_report` without the ends
of track - in its order, one at a time: the camera centred on the place (World `SetPosition`, as far as
the held level's view goes past the map's edge), a yellow ring with a dark rim round it (`draw_track_marks`,
in any tool) and a status line saying what is wrong there in plain words - "CHECK THE TRACK 2 of 43 -
35.5,100.0: rails meet at an angle the game does not join - trains stop here - J: the next, Shift+J: the
one before, Esc: done". **J** goes on, Shift+J back, round from the last to the first; it works in every
tool and while a panel is open (the panel takes every other key). N, which the issue proposed, is not
free: in every tool but Track and Push line it turns "onto the track" on and off (`g_snap_track`); J is
no game key either (the debug keys are O, H, G, I, P, ~, R, E). Esc ends the check, after what it ends
before (a panel, a line or a push line under way) and before it would leave the tool; a level change ends
it too. The list is taken again at every J, so a place mended meanwhile is gone and J goes on from where it
stood. A map with nothing to report says "check the track: nothing to report - every rail end joins the
track or ends it, no rail is laid twice" and starts nothing; since the maintainer's wish of 2026-12-02 ("should
it not say the track is fine, in a box like the save's?") the save's box (`panel_notice`, the SAVED notice made
general) says it too for 2.5 s: "THE TRACK IS FINE" and under it "181 rails checked: every joint holds, no rail is
laid twice". With places to look at there is no box: the view is centred on the first and its ring would be under
the box - the status line counts them ("check the track: 2 places to look at"). A view: no step of the history. Checked in
the game: The Factory - 2 places, the rails laid twice at 852,1025 and 1065,1025, `check-track`'s two in
its order (its dead end 1739.5,725 is linked in the game, above), J round and back, J with Help open,
Esc; l01 - "nothing to report"; `tjtest` - 43 places in `check-track`'s order (1775,125 twice, 35.5,100 at
two heights ...), a snapped run laid between two J's mending one: "4 of 42".
It also counts, for LocoFix.log only, the pixels of a map's own ground picture whose depth stands more than 2 levels off
the ground they show (`check_ground_depth`, `ground_depth_true`; 2026-12-10, editor-ground.md "REPAIR MAP"): outside the
liquids' tile squares, in the picture's 128 px squares agreeing 90 % and more, with the farthest one's place
("check the track: the ground's depth - 3002368 px seen, 5071 over the ground, 0 under it, the farthest 30.6 levels at
114,207; left: ..."). It does not tell the author: a map begun on a mission's ground keeps that ground's own relief,
which no rule of the picture alone tells from a fault - the same count over the missions' own pictures gives l02
23,104, l11 63,007, l18 83,940 (l05, l06, l07, l08, l12, l15, l17 0) -, and a map does not say whether it holds one. A
fresh Water tool lake counts 0 (its shore lies in its tile squares), SeaShoreTest 5,071 (its slivers, all of them), a
lake erased by a build before 2026-12-10 10,018 (its ring).

**A branch off a rail's middle** (2026-12-22, a player's report of "another false connection": the Track tool's green
"ok, the end joins the track there" for a run ending on the centre of a curve). A rail end where no other rail ends
(none within 2 px either: a joint a rail laid 1 px off makes is one point for the engine) that the network still
passes on is linked into another rail's point - the end at a straight's centre shares that rail's point
(`rail_middle_at`, the branches the Track tool starts there), an end at a curve's centre links its look-out into the
curve's inner point (from its own side only: a fault, see the next paragraph). The engine takes it as a switch there:
on the player's map (855 rails, 26 such ends, none in the 20 missions) a locomotive and a locomotive with 2 cars drove
every way the links allow through each in the test rig - on along the rail both ways, into the branch and out - and a
way they do not allow was taken round by a reversal beyond, never through. So where the point is shared it is no
fault, and it is said for what it is: `rail::Joint::Middle` (`network_report`,
`map_tool.py network_report` "middle"), drawn as a small green diamond in the Track tool, counted in its third status
line ("branches off a rail's middle: 26 (small green)"), listed by Check the track after the faults as a notice ("a
notice, no fault: a rail end joins another rail in its middle ...", the start "26 places to look at, 26 of them only
notices"), printed by `check-track` after its problems ("notice: ...", "0 track problems, 26 notices", its exit code
from the problems only); the run's dot stays green and the status line says "ok, the end joins a rail in its middle,
not at an end - the game makes a switch there (green)" (`RunEnd::middle`). Nothing of a map changes: no rail is moved
or relinked on load. The editor's test mode writes the Track tool's status line to LocoFix.log when it changes ("edit
test: track status: ...").

**Joined from one side only** (F77, found the same day). The link of an end at a curve's centre is made by the
end's look-out alone: the curve's look-outs never find the end's point. Loading links each rail as it is laid, in
the file's order, so the join exists only while the branch comes after the curve in the file - and the editor's save
writes the rails in the reverse of the order they were laid, so every save flips it: linked, then a near miss where
trains stop, then linked again. The reporter's map as sent had it linked at 2698,400; reversed it is a near miss
there, and nothing else changes (its other 25 such ends share a point with the line, the 20 missions have none).
`rail::links_both_ways` tells the two apart: a shared point (within 1 px), or each look-out finding the other's
point. A lone end linked otherwise is `rail::Joint::OneSided` ("onesided").

**The save keeps the rails' order** (553, the cure of F77). `Level_Save` writes each layer list from its end; the
editor's `write_map_files` now turns the rails round among their own slots of the lists before it and back after it
(`edit_reverse_rails_for_save`, beside `water::reverse_tiles_for_save`, which does the same for the water tiles), so
the file holds the rails in the list's order and a load lays them as the session had them: a rail laid, or put back by
an undo, goes to the end of the list, mirror and turn lay again in the list's order - the network the editor shows
(`TrackJoints.net`, laid in the list's order) is the one the next load builds, and a join one rail's look-out makes is
the same after any number of saves. Every rail kind is in one list (checked in the test rig: 18 rails of 610 600 613
611 601 614 interleaved in a file came out of a save exactly reversed, and back with a second). Every other object
keeps its place in the file. The game's own load is untouched: the 20 missions (never saved) and a network match (both
sides load one file) are as they were.
What a one-sided join is now: a notice, a small orange diamond counted after the places to look at ("joined by the
order of laying: 1 (small orange)"), listed by Check the track after the faults and by `check-track` as a notice ("...
only because of the order the rails were laid in - deleting and putting back the other rail, or a save by an editor
older than this one, loses it; a join at a rail's end holds always"; its exit code from the problems alone); the run's
dot stays orange ("ok, the end joins a rail's middle only because of the order it is laid in - deleting and putting
back that rail loses it"). A map an older editor saved an odd number of times holds the near miss its mapper sees: the
first save keeps it, and Check the track lists it as a near miss; the branch's end rail deleted and laid again joins
and stays joined. A map saved by this editor and then by an older one is turned round once more - the join then a
near miss, which this editor shows and lists. Such a near miss is told from the others (`network_report`: a Near with
value 1 - the end's own look-out finds another rail's point at its height, so its rail laid again links), and Check the
track and `check-track` say what to do: "a rail end stops at another rail's middle and does not join it - delete that
end's rail and lay it again: it then joins (a save by an older editor turned the rails' order round)". On the
player's map turned round it is the one near miss (2698,400); the 20 missions have no near miss either way, and the
8 near misses of a map of gaps of 2 px and more are not marked. Checked in the test rig (`keep.ps1`): the report's join saved 3 times -
the same rail order each time, point 359,400 with its 3 links in every load, a locomotive through it after the third;
the near-miss order saved once (still a near miss), its end rail laid again, saved twice (the same order, linked, a
locomotive through it).

**What the joints cost a frame** (The Factory, 369 rails, 1889 objects; 1920 x 1080 in a window,
`LOCOFIX_PROFILE=1`, `-Visible`, one run of each build against 9f602d3; the shared settings had the frame
limit at 75). Select: 57.5-61.6 fps before, 58.6-65.2 after - the marks are not drawn there (`ed-marks`
0.01 ms in both). Track, no line under way: 51.0-52.5 before, 49.0-54.2 after; `ed-marks` 0.01 -> 0.03 ms
(the walk over the rails for the hash and 14 yellow squares in one list), `ed-tool` 0.21 -> 0.22,
`ed-status` 0.39 -> 0.35, `ed-rows` 3.26 -> 3.46 (the SNAP group's three texts, in the rows' passes - no
lock of their own). Track with a line under way: 47.7-50.1 before, 45.3-50.3 after; first `ed-tool` went
2.52 -> 2.79 ms - the dot's `end_state` over every rail, 0.19 ms a frame when taken afresh (timed in a
build of its own) - so `run_end` is now kept while the run, the line's level, the ramp and the rails are
the same (`ed-tool` 2.52 again), the run's points and the dot go into one list of triangles, and
`track_joints` walks the rails once a frame while the overlay draws (a click, a key or an undo between
frames walks them again). The snap's search runs only when the run changes (0.06-1.0 ms on `tjtest`, 0.1
on The Factory) and is kept otherwise (0.00-0.01 ms a frame). The run-to-run noise is 2-4 fps.
The report itself (`track_report`) asked every rail at every joint - O(rails squared), the review of 2026-11-12
(finding 3) - and is taken again at every change of the track (a click, an undo, a deletion, Check the track). Now
the rails are kept in square cells of 96 px by their centres (`RailGrid`) and a joint asks only the 3 x 3 cells round
it: everything that can matter there lies within 90 px (a rail ending there, one the engine links within 2 px through
either look-out, one whose way passes within 8 px). The test host, families of parallel lines (straight every 25 and
35.5 px, diagonals every 71): 315 rails 3.0 -> 0.7 ms a report, 960 20.4 -> 4.4, 4080 184 -> 15.3, 16660 1729 -> 58.5;
in the game, at the start of the Track tool and after a rail laid: a synthetic map of 5070 rails 196-204 -> 11-14 ms,
The Factory 3.3-3.5 -> 0.6 ms, the same counts. With the network's answer (issue #24) a change of the track
also lays the map's rails on the copy of the network: the log's "track joints" time on the 20 missions went
0.14-1.35 -> 0.25-3.81 ms (l14, 732 rails, the most) - once a change, not a frame. `test_rail_rules.py` still finds the C++ and `map_tool.py` the same
(and on the synthetic 960 and 4080 rails); `map_tool.py` keeps the plain loop (5.9 s for 4080 rails - a check of a
saved map, not a frame).
**What the line's preview costs a frame** (the to-do's 458: "47 -> 6 fps while laying track on a big map", a run of
15 rails on an ice bed). The rails and their beds are software sprites (layers 2-4) with a height for every pixel
(imageFlags 0xd): the editor's overlay cannot draw them twice (fix 61, `soft::twice`), so `Graphics_DrawVid` locked
the back and the depth buffer around each of them - two locks a rail and two a bed, every frame while a line is
under way, each a sync with the GPU. Measured on a map of 3190 rails with their beds (6381 objects; 58 rows of 55),
the cursor moving across the rows and then resting: 33-52 locks a frame in `ed-tool`; 1920 x 1080, LocoFixDraw, the
maintainer's laptop (Intel Iris Xe) with nothing else running, 39-47 fps without a line and 9.5-14 with one
(`ed-tool` 24-33 ms). The rows' count is not the cause: a map of 825 rails costs the run's checks (`next_step`, the
snap, the other ways) the same 3-5 ms a frame as the one of 3190. Now `draw_track` lists the preview's pictures - the
bridge's pieces or the beds or the supports, then the rails - and `draw_vids_locked` draws them in that order, each
run of software sprites under one `SoftwareLock` (a Direct3D picture between them drawn with nothing locked, as
before): 3 locks a frame, 25-27.5 fps with the line (`ed-tool` 8-13.6 ms). Under dgVoodoo on the same laptop a lock
costs less and the gain is small: 22.5-26 -> 23-28.5 fps with the line (`ed-tool` 10-16.7 -> 8.7-15.6 ms); what is left
there is the run's checks while the cursor moves and the sprites' own pixels. The same pixels - only where the locks
are changed: the screenshots of the same steps before and after (a line laid on a snow map with ice beds, the preview
with the cursor at four places, 12 pictures, on the laptop; two more in the test rig's box) are the same byte for
byte, and the saved maps hold the same 1668 objects
with the same values in the same order (only the objects' memory addresses, `map_tool.py`'s `id`, differ). Also
`on_bridge_deck` - whether a rail lies on a rail bridge's deck, asked for every bed of the preview - walked every
object of the level for each rail; it now takes the bridges' pieces once (`rail_bridge_pieces`) for the frame, and
`level_under_track` once for all the map's rails (it asked rails x objects). The test rig's own box draws on a fast
card (RTX 4070 Ti SUPER, LocoFixDraw), where a lock costs little: there the locks went 21-28 -> 3 a frame and the
preview with the cursor still 4.2 -> 2.2-2.5 ms.

**The ground under rising rails** (the Track tool's G, the row's GROUND UNDER RISING RAILS: AS IT IS /
SOFT / HARD; `g_raise_ground` in `lay_step`; issue #5). AS IT IS, the default, is the rule above: a rail
above the ground leaves it. HARD raises it the way a cutting is lowered: the cells the rail crosses and the ring
round them go up to its level (along a ramp, sloping with it), the ring after that half way (`rail::ramp`), so a
climbing line stands on an embankment of the grid; until 2026-12-03 (here and for a line on the ground or in a cutting)
the first ring was the half way one and the ground at the rail's level one cell wide - a staircase along a diagonal or
a curve, by which the gravel bed's embankment (a decal 18 under the rail, 28 px across) showed or hid: its edge torn into
bites and tongues on raised lines, and in a cutting the half way ring
stood over one of the rails' two lines (the maintainer's map of 2026-12-03; checked in the test rig, `build\rig\gf-hard-*`:
a HARD line at 81 over ground 70 on the sandbox, before a sandy embankment with torn edges, now a clean line); SOFT adds a slope of `RAISE_RING` (3) cells round the raised
cells, a smoothstep from the rail's level down to the ground. Only up: cells above the rail keep the
cutting's rule, cells of the line already laid stay. One step of the history with the rail, the picture
following where it is the map's own (`relief_for`). Checked on a copy of POLIGON (flat, 70): three lines
of four rails climbing from 66 to 99 - SOFT changed 70-82 cells a rail, HARD 28-32, AS IT IS none; the
relief shows the two embankments, the wide and the short slope.

`Rail_Action` has no case for `ACT_UNDO_REMOVE`/`INSERT`, so a deleted rail would leave its two
points and their links in the rail network and trains would go on driving there. The editor
removes the rail's own link and releases its points (`RailDot_Release` deletes a point no other
rail uses, with its links - a junction's shared point stays with the other rail's links), and
undo runs `ACT_CHANGE_DIRECTION` again. Rails deleted (Del, the Delete and Section tools, the
Track tool's right button) take along what depends on their points, in the same step of the
history: the train cars with an end on one of their links (an earlier version refused the deletion
instead, which left a car hanging in the grass when it did go), the money crates on a point that
goes, the editor's push lines with an end on a point that goes or whose way is cut (`SetPushLine`
would take the nearest other point - the line would jump onto other track; the script's own lines
are only counted in the status line), and an arrival's entry or task point there
(`edit_arrivals_track_gone`); the semaphores beside them and a blocker stay. `RailDot_RemoveLink`
reorders the links of a point next to a deleted rail, which a car's rail position indexes, so the
editor keeps with each car the point its ends' links lead to and finds the link again after the
deletion and after an undo or redo (`pos_relink`). Checked with the rail points logged before and after (the test
command `D`): a rail of a new loop deleted - its two points gone, the neighbours' links to them
too - and undone; the loop's section (8 rails, 14 points) deleted with Shift+Del and undone, the
junction's point keeping the main line's links.

Checked on the sandbox: a branch from the bottom main line through a curve sharing its centre with
the main line's rail (a junction), down, east and back up to the main line at another junction -
a loop of 8 rails; saved, `map_tool.py check-track` finds nothing, `unpack` shows the map with
the 8 rails added and the GRID unchanged (the ground there is flat); played with the sandbox's
`SANDBOX_DRIVE_TEST` driving the reinforcement to points on the loop: it went from the main line
through the first junction onto the loop, round to the second junction and back - `error.log`
without `R_DOT`, `R_MAP` or `RAIL` lines.
**Laying bridges** (the strip's BRIDGES, after Vehicles - its icon two arches of 776, VID 958 frame 0; `editor_bridges.cpp`
the bridges and the chains' arithmetic, `editor_edit.cpp` "the Bridges tool"; the maintainer's wish of 2026-11-30: "bridges
should have their own laying mode, at the same heights, like the track, with fewer turns: joining by dragging for every
type"). A bridge of the missions is a row of pieces of one VID in one look at one height, each the piece's own step along
its line after the one before; the tool lays such rows. Its row above the bar: BRIDGE: the six bridges as pictures (the
look across, in colour, in the palette's cell; B steps, Shift+B back), TURN: the chosen bridge's four looks as pictures (R /
E), HEIGHT: AT THE TRACK, ABOVE GROUND, ON THE GROUND (N steps through them; below) and - n + more on top of the one
chosen (PgUp / PgDn by 4, Shift by 16, Home 0) - the pictures are VID 958 (frames 1-6
the bridges, 7 + bridge * 4 + look the looks; `patch_data.make_editor_bridges` from the bridges' own sprites, enlarged for
the interface's size as VID 939). A press starts a chain, a drag along the look's line adds a piece for every step of it
(either way; the drag's length projected on the line, rounded), the preview draws the pieces as they will lie, and letting
go lays them as one step of the history ("bridges"); a click alone lays one. Where the press is: within `BRIDGE_JOIN` (24
px on the screen) of where the next piece of a chain of the same VID would stand, nothing there yet, the chain goes on from
there in its look and at its height (a mission's bridge or an earlier drag); with AT THE TRACK within `SNAP_REACH` (30 px)
of a rail link (`track_spot`, as ONTO TRACK), on the link's line with the deck's top at the rails' level - the rail points'
height - 10 + 4 - the deck - and in the look along the link where the bridge has one (within 8 degrees; a curve's chord has
none: the look chosen, the status line says so); else where the cursor is, at the height chosen. Shift
leaves the chain and the track out. Nothing is refused but a piece in a factory's door (as Place) - the others are laid and
the status line says how many were left out -, and one drag lays at most 200 pieces. Pieces on flat ground at the track's
level stand under the ground (their pillars hidden): a valley under them, the Water tool's basin or Ground height, shows
them, as the missions' rivers do. The pieces stay at their height when the ground under them changes (since 2026-12-03;
before, Ground height took them down into the valley it dug, the rails on the deck staying up - editor-ground.md "The
relief and the heights of objects").

**The bridges' heights** (the maintainer's follow-up of 2026-11-30: "an option from the ground, about as much as a given
bridge needs, or on the ground"; `BridgeHeight`, `piece_base`). Every bridge's picture has its feet at the piece's own z:
the lowest drawn pixels of each look's depth picture are 0-1.5 px above it (776 1.0, 777 0.2, 191 0.9-1.5, 907 0-0.2, 906
0.1-0.2, 184 0.2-0.4), and the decks stand 18-89 above (the table below) - so a piece at the ground's z stands on its pillars,
which the first build's free chains already did. The three choices of HEIGHT:
- AT THE TRACK (the default): near a track as above, the deck at the rails' level; elsewhere as ON THE GROUND, but a
  footbridge's path that goes over water lies on the water as in ABOVE GROUND (until 2026-12-09 all of it as ABOVE GROUND -
  below).
- ABOVE GROUND: over water above the water, over dry ground the pillars on the ground. A chain with a piece over water - a
  water tile over the piece, its level above the ground (`water_level_at`) - stands at the water's height: a bridge's deck
  `BRIDGE_WATER_DECK` (34) over the highest water under it, the pillars down into the bed, a footbridge `FOOTBRIDGE_FLOAT`
  (13) over it, as l06's 74 lie on its swamp (z 30 over the water's tiles at 17). The missions' river bridges have their
  decks 30 (l09: 29 pieces of 776 over light water at 40, z -15) and 38 (l15: 12 over light water at 21, z -26) over the
  water, 34 the middle; over lava higher (l12 56, l13 65), which the editor does not copy. Before (2026-11-30, the
  maintainer's wish the same evening: "a bridge over water at a sensible height over its surface"), the pillars stood on the
  bed and a low bridge's deck could be under the water (191's, 18 over its feet, in the Water tool's basin with 25 of
  water). A chain over dry ground stands at the lowest ground under its pieces' feet (each piece's middle and its two deck
  ends, half a step each way, `ground_z`), so the deck stays one height and no pillar hangs in the air; where the ground is
  higher, as on a valley's banks, the pillars stand in it, as the missions' 776s do on theirs (l05, l09, l12, l13: every one
  at z -15 whatever the ground under it) - so a chain dragged from a bank over falling ground goes down as it grows, its
  first piece into the bank, and over a sea it comes down to the water's height. Its own mode: never the same as ON THE
  GROUND where the ground falls away or water lies under the chain (the maintainer, 2026-12-09: "it is to be above the
  water; logically it must not do the same as ON THE GROUND").
- ON THE GROUND: one height for the chain, the ground (a press over water: the water's height - a bridge's deck 34 over it,
  a footbridge 13) where the press is; over a valley its pieces stand at the bank's height, their pillars short of the bed,
  and a chain from the shore out over water keeps the shore's height.
On flat ground ABOVE GROUND and ON THE GROUND give the same z; they part over uneven ground and water. - n + adds to any of
them (and to the track's level: a deck lifted over the rails). ONTO BRIDGES takes a lifted deck's height as any other.
Every chain is one level deck, each piece end to end with the one before, whatever the ground under it does. Until
2026-12-09 (a player's report on the project's Discord, "Bridges will follow terrain height in any mode": a footbridge
dragged from a beach out over ground falling away under the sea came out as loose planks stepping down, and a stone bridge
sank into the beach as it was extended, its first piece laid right) AT THE TRACK away from a track was ABOVE GROUND - the
default mode's chain went down into its own bank over falling ground - and the footbridge put each piece on its own
ground in AT THE TRACK and ABOVE GROUND: a piece's height is on its middle and the next one's 25 px on, so on a slope each
stood lower than the one before and their ends did not meet. Checked in the test rig (2026-12-09, the sandbox with a trough
dug by Ground height's right button: flat 70, its floor 0, a steep west wall and a gentle south slope; the old and the new
build on the same map): every bridge from the flat ground into the trough - 776 across, 777 down to the right, 191 up and
down, 907 up to the right, 906 across, the footbridge's path - in each mode. AT THE TRACK: before, the five bridges at z 0,
their first pieces in the bank, and the footbridge's ten pieces at 70, 70, 70, 70, 61, 0 ... 0 - three loose groups; now
all at 70. ABOVE GROUND: the bridges at 0 in both builds. ON THE GROUND: 70 in both. A chain going on from a piece's free
end kept 70 in both (776 and the footbridge). The saved maps hold the same z as the log. The same trough with light water at 40 in it (12 tiles; the old build and the new): from the bank out over the water, AT THE TRACK - 776 and 191 at the bank's 70 (their decks 115 and 48 over the water; before -11 and 56, 34 over it, the first pieces in the bank), the footbridge 53, 13 over the water, its land end in the bank (before 70, 70, 70, 70, 61, 53 ... - loose); ABOVE GROUND - 776 and 191 34 over the water in both builds, the footbridge 13 over it (before as AT THE TRACK); ON THE GROUND - the bank's 70 in both; - n + at -12 lowers each by 12 (the footbridge 1 over the water); Shift the same as without; a chain begun over the water and dragged onto the land - 776 34 over the water, the footbridge 13, in both builds (before the footbridge climbed the bank in steps). ABOVE GROUND over the dry trough with the new build: every bridge and the footbridge at the floor's 0.

**The footbridge's path** (the maintainer's wish of 2026-11-30: "a mode like the track, and fly over the water by default";
"the footbridge's path" in `editor_edit.cpp`). The footbridge 184 has the rails' 37 frames at a small size: its 12 flat
frames are the rails' 12 shapes and l06 lays its 74 pieces on the rails' lattice at 25 x 17 - 140 of their 148 ends meet
another piece's end where the rails' shapes put them (the 8 left are the ends of l06's four paths), so a piece's frame for a
step is the rail's shape for that step, as it is: nothing to correct. With the footbridge chosen, a press and a drag lay a path
as the Track tool lays a line: in the rails' plane (the map stretched by 35.5 / 12.5 and 25 / 8.5) the steps are the Track
tool's own - `run_to_cursor` (the Track tool's line given for the time of the call, `LineAs`) and `rail::plan`, a straight or a
curve from the step before, never a reversal; the path keeps its steps as the cursor goes on (all but the last, which follows
the cursor), a cursor near the straight line it heads along is taken onto it (so a straight stays straight rather than weaving
between lattice lines half a step apart), and letting go lays the pieces as one step of the history. A press at a free end of
a footbridge (l06's own too) goes on from it, along it; a click there lays the straight piece going on, a click elsewhere the
piece of the look chosen. The pieces are objects: no joints, no network, no beds. Their height: on the ground; over water -
a water tile (any of the Water tool's kinds) over the point, its level above the ground there - `FOOTBRIDGE_FLOAT` (13) above
the water's level: l06's footbridges stand at 30 over its swamp water's tiles at 17. One level for the path, as the track's
line keeps its own, no ramps (the maintainer, 2026-12-09: "not really; the water's level"): ON THE GROUND the press's; ABOVE
GROUND and AT THE TRACK away from a track the water's where the path goes over water, else ABOVE GROUND the lowest ground
under it and AT THE TRACK the press's; AT THE TRACK by a track the rails' level; going on from a free end that piece's.
Until 2026-12-09 each piece took its own ("The bridges' heights" above).

**ONTO BRIDGES and ramps.** A run of ramps (RAILS GO: UP / DOWN) climbing to a deck ends at the deck's edge, where ONTO
BRIDGES took the deck's level for the last ramp and broke the climb in two (seen in the rig: the train stopped there); a run
with ramps keeps its own levels now (`BridgeRun` checks `g_ramp`).

The steps, map px along the look's line (x right, y down the screen), and where they come from - the missions' chains (all
of them: the 776s of l05, l09, l12, l13 and l15, the three 906 of l09, l06's 184s; neighbours of one VID and look), or the
pictures: the deck's top (the depth picture's flat or gently curved top) end to end, the step the longest with no gap at
the joint, the missions' small overlap of 776 kept for its twin 777; every one checked in the game (below):

| VID | across | down to the right | up and down | up to the right | deck's top above z | rails on it |
|---|---|---|---|---|---|---|
| 776 arched bridge | frame 0, 63.75, 0 (l05: 4 chains of 5, 63-64) | 1, 47.33, 33.33 (l12, l13: 46-48 x 33-34, two thirds of a diagonal rail) | 2, 0, 45 (picture) | 3, 47.33, -33.33 (l09, l13, l15) | 85 (the missions' rails 81 above it) | yes |
| 777 brick arch bridge | 0, 62, 0 | 1, 44, 31 | 2, 0, 42 | 3, 44, -31 | 88 (picture) | yes |
| 191 bridge span | 2, 59, 0 | 3, 44, 31 | 0, 0, 42 | 1, 44, -31 | 18 (picture) | yes |
| 907 lattice bridge | 2, 114, 0 | 3, 80, 56 | 0, 0, 82 | 1, 80, -56 | 38 (its middle; a footway rising to it) | no |
| 906 paved bridge | 0, 132, 0 (the end posts side by side) | 1, 87.5, 61.5 | 2, 0, 92 | 3, 87.5, -61.5 (l09's three: 87-88 x 61-62) | 46 (its middle; a humped road) | no |
| 184 footbridge | 1, 25, 0 (l06) | 3, 25, 17 (l06) | 0, 0, 17 (l06) | 2, 25, -17 (l06) | 18 | no |

All six chain in all four looks (the footbridge's four straight looks are its click; a drag lays a path, above). The heights of the decks: 776 from the missions (every one of the
133 stands 81 under its rails - the points 91); the others from the depth pictures (1024 + 8 a pixel of height; 776's
flat top reads 87.5, 2.5 above where the missions' rails stand, which the others are read with). The Place tool's ONTO
TRACK keeps its own table (`ON_LINE`: 777 91 and 191 21 below the points, 3 less deep than the decks read here).

**ONTO BRIDGES** (the Track tool's row after SNAP: ON / OFF, on by default; `bridge_line_start`, `BridgeRun`,
`on_bridge_deck`). Over the deck of a rail bridge (776, 777, 191; the cursor within `DECK_REACH`, 14 px on the screen, of a
piece's deck drawn at its top - half a step each side of its middle) a new line starts on the deck's line at the deck's level,
and a run aimed at a deck goes to the deck's line under the cursor at the deck's level (from there the line keeps that
level), so the rails lie on the bridge; a rail laid on a deck gets no gravel bed (its decal hung under the deck as a slab of
gravel). The lattice bridge and the paved bridge are not rails' bridges - their decks rise to the middle, flat rails would
stand through them - and the footbridge is the swamp's planks: lines over them keep their level. OFF: the rails keep the
line's level. The hooks in the Track code, so the tool's own changes there merge apart: `TrackStep::bridge`, the first lines
of `next_step` (the run's mouse and level through `BridgeRun`), one line of `lay_step` (the deck's level kept) and the bed's
line there (`on_bridge_deck`), `start_line`'s start (`bridge_line_start`) and `draw_track`'s start and status (the same, and
"onto the bridge's deck").

**A line going on from a lying rail keeps its height** (`g_line_on_rail`, `line_start_on`, `run_start_state`; the
maintainer's report of 2026-12-03 on round5, "the tracks, in spite of the snap being shown, did not join", his map Two Sides
ChokePoint saved at 10:12). His two lines at y 1225 and 1250 cross a pit on arched bridges (776) whose pieces stand at z -7
and -8 - their decks' tops at 78 and 77, 4 under his rails (z 77, the level 81). A rail deleted and laid again from the end
of the next one (816.5,1250) toward the cursor over a deck took the deck's level (`BridgeRun`): the rail came at z 73, both
its joints at two heights ("4 at two heights"), and the preview judged only the run's far end - orange the first time, but
green when that end met a rail laid 4 low the same way before, while the start, never judged, was not joined. Main had it
since ONTO BRIDGES (2026-11-30); the rounds of 2026-12-03 neither brought nor mended it (reproduced in the rig on main and on
round5 bcd5be89: `build\rig\th-main-repro`, `th-round5-repro`, z 73, 4 at two heights). Now a line that starts on a lying
rail's end or straight middle is laid at that rail's height there - the height of the end drawn nearest the cursor where
rails of two heights end at one point (`line_start` gives it; `rail_ending_at` took the first rail in the list) -,
whatever the ground or a deck under the run; ONTO BRIDGES applies to lines started on a deck or free. And the preview
judges the start as well as the end where the line starts on a lying rail (`run_start_state`, the network's answer as for
the end, `run_joint_state`): an orange diamond at the start and the status line's " - but the start is at another height
than the rail it begins on - not joined (orange)" (or "... does not join the rail it begins on") when it will not join, so
nothing green or snapped is shown that the click does not make. Nothing is refused. Checked in the rig: his case with the
fixed build laid at z 77, "0 to look at", the test command D showing the points at 87 (`th-fix-repro`); on his save of
10:18, where the two lines over the river were taken away, both lines laid again from a lying rail's end across the
river's ground (lowered to 0) and the decks, z 77, joined at both ends, "0 to look at", the points at 87 (`th-fix-now`);
the old build the same clicks (`th-round5-now`): the line at y 1250, clicked on its far end beyond the decks, right, the
line at y 1225, clicked on a deck, at z 74 - "4 at two heights".

**A bridge under the track** (the Track tool's UNDER IT: the three rail bridges' pictures after the supports; the
maintainer's wish of 2026-11-30; `bridge_under_run`, `UnderChain`, `under_line_level` in `editor_edit.cpp` "a bridge under
the track", after ONTO BRIDGES). A line laid with a bridge under it gets the bridge's pieces under its straight rails, in the
same step of the history as the rails (one undo takes both). The pieces are the Bridges tool's: its table of looks and steps
(`editor_bridges.cpp`), the look along the rail's way (`bridges::look_along`, within 8 degrees - the four straights of the
rails' lattice each have one), one step apart along it, the deck's top at the rails' level as AT THE TRACK and ONTO
BRIDGES have it (z = the line's level - the deck; a rail stands 4 under the top). A bridge has four looks and no curve or
ramp, so a curve or a ramp of the line gets nothing under it, and the status line says how many ("3 rails without a bridge
(a bridge has no curves or ramps)"), as the message after laying. Along a straight the first piece's back end is at the
straight's start - unless a chain goes on there: the one under the line before (the last click's, `g_under_chain`, kept
while the line goes on in the same look at the same level and way) or a bridge of the map ending there in that look at that
height, whose next piece it is - and the pieces go on while their back end is short of the straight's end, so the last may
reach past it and the next straight along the same line goes on from it, the joints the Bridges tool's. A piece where the
same bridge already stands is not laid again. The line's level: going on from a rail, that rail's; a new line's (the
row shows the bridge's HEIGHT group, the Bridges tool's own, `bridge_height_group`): AT THE TRACK the ground's, so the
bridge shows where a valley or water lies under the rails; ABOVE GROUND its deck over the lowest ground under the first
rail; ON THE GROUND its deck over the ground there; over water `BRIDGE_WATER_DECK` over the water's level; - n + on top of
any. The ground under the rails is flattened where they lie on it, as for any rails (the banks), and left as it is where
they are above it. The preview draws the pieces under the rails as they will be laid. A line going on from a rail on a
rail bridge's deck takes that bridge (`go_on_as`). Deleting a rail leaves the bridge's pieces (they are objects of their
own); undoing the line takes them with it.

Checked in the rig (2026-11-30, the sandbox, Polish, 1024 x 768): every bridge in its four looks dragged 3 steps (the
footbridge 6) on flat ground and every joint looked at enlarged - no gap, no step; each set undone, four steps
(`build\rig\bridges-1`); 776 at the track along the bottom main line - 6 pieces at 150-468.75, z -15 as the missions' -,
the Water tool's river under it, saved and run with `SANDBOX_DRIVE_TEST`: the reinforcement drove over it (80 -> 294,1375
between 6 and 9 s, a shot with the train on the deck), and free 776, 777, 191 with lines along their decks: ON - rails at
z 151, 154, 84 (deck - 4) with no beds -, OFF - at the ground's 66 (`bridges-2`, `-3`, `-5`); lines over 907 and 906 stay at
66 with their beds (`bridges-5`); the saved map holds exactly the pieces laid (`map_tool.py` over `onto.map`: 18 bridge
objects at the logged places); a click lays one and a drag pressed at its end goes on from it at 1123.75 (`bridges-8`);
the row and the bar at twice the interface's size (`bridges-4`); the preview during a drag and help page 37 (`bridges-6`,
`-7`). Not seen: Shift's press (by the code only), a chain on a mission's own bridge.

The heights and the footbridge's path, checked in the rig (2026-11-30, Polish, 1024 x 768, `build\rig\height-*` of the
branch's build): every bridge on flat ground in the three modes - at the track on the passing loop (z -15, -18, 52, 32, 24
and the footbridge 52: the deck at the rails' 70, under the ground), ABOVE GROUND and ON THE GROUND both at 70 - each set
undone (`height-1`); a valley (the Water tool's river, its bed at 25) under 776 ABOVE GROUND - z 25, two pillars down to the
bed, the deck 40 over the banks - and ON THE GROUND - z 70, the bank's (`height-2`); 191 ABOVE GROUND with + 4 (z 74, its
deck at 92) on the sandbox's passing loop, the loop's upper line laid again from 70 with two ramps up, two rails onto the deck
(ONTO BRIDGES: z 88), two ramps down to 70, saved and run with `SANDBOX_DRIVE_TEST`: the reinforcement drove over it (1533,1325
at 66 s, points 3 and 4 reached; `height-5`; `height-4` was the run that stopped where a ramp took the deck's level); a
footbridge path from land over the Water tool's pond (water 50, the pieces at 63) onto land (70) with both kinds of curve and
a diagonal, undone and redone, a second path the other way round, saved: 37 footbridges, the 22 and 15 logged
(`height-11`); on l06 a path going on from its own footbridge's free end at 1224.5,169.5 in that piece's frame 3 and a click
at the free end at 1199.5,76 laying the straight piece on, undone and redone, saved - 81 footbridges, l06's 74 and the 7
laid (`height-12`), and a path through its open swamp at z 30 (`height-10`). Not seen: the error.log line `RAIL: Read error`
of `height-5` (a train car's place not found as the run loaded) came after a rail under a standing enemy train was deleted
for the test - the editor's deletion takes the car on that rail; not the bridges'.

**Debug keys.** With `DebugMode=1` in `Locoland.cfg` the game has its keys (`GameWorld_Run`).
While the level is held only O (ground height grid and object debug, World flags 0x8800) gets
the debug drawing called at all (flag 0x8000), after which H (object numbers, GameWorld flag 4; but
the editor takes H for the ground's heights while the level is held)
and G (the object map, 8) show as well; I is the flagman debug; P freezes the game entirely (no
drawing either) and ~ reloads the VIDs. R and E are the editor's keys while the level is held
(the rail debug view R works when it runs), and E (select units of any army) is player input,
which is off then. (Read from the code, not tried in editor mode.)
