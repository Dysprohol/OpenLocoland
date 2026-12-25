# Editor mode: ground, relief, new map, palette, regions

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

**Ground, gravel bed, decals** (`editor_edit.cpp`, `ground.h`, `ground.cpp`). The strip's Ground height
tool raises, lowers, flattens or smooths the GRID cells (8 x 8 px) in a circle around the cursor while
the button is held (M the brush, Ctrl+wheel or + and - the radius - Ctrl+wheel sizes the brush of
the Decals, Paint and Water tools too, where it turned nothing, and Shift+wheel stays the selected
object's height in the Select tool; checked: three notches up, one down -> radius 5, then 4; a stroke
ends - one step of the history - also when the window or the mouse's capture is lost or the tool
changes, and the brush's repeat timer stops when the button is found let go; the brush and the picture: "The relief and the
heights of objects" below), shows the brush's cells at their height coloured by it, leaves the track's
cells and their ring as they are (the row's TRACK: NOT COVERED, the default; COVERED, `g_track_covered`,
lets the brush change them too - the terrain may go over the rails; checked: a Raise stroke across a
raised line left its 3 rows of cells at 70 with NOT COVERED and raised them with COVERED; since 2026-12-03 a stroke that
leaves cells of the track as they are says so as it happens - "the track's cells stay as they are (TRACK: NOT COVERED) -
TRACK: COVERED changes them too", `MsgGroundTrackKeptNow` - and when it ends with how many - "...; 12 cells of the track
kept as they were", `MsgGroundTrackKept`: the maintainer dug beside a track with NOT COVERED on and took the wall of
ground left under the rails for "the ground goes crazy"; before, only a click on the row's buttons said what they do), puts the objects back on the new ground and makes the stroke one
undo step (World_SetGroundZ). New track gets the gravel bed decal the missions use
(VID 612, 615 ice, 616 volcanic, 617 desert: the rail's place and direction, 18 below it; B cycles it,
the map's most common one by default), deleted and undone with its rail. In the editor a bed is an
object drawn 18 px under its rail: an embankment whose slope the ground's picture hides, as the
missions' grounds do, so it shows as the band of gravel under the rails wherever the rails show
(where the ground's picture stands higher than the track, a lawn of the template, both are hidden);
in play it is painted into the ground. The
Decals tool places the chosen decal - its name (the palette's) in the status line, its icon framed in
the tool's row, its sprite at the cursor in the chosen look (R / E turn it, as the Place tool's preview -
the same `g_place_direction`, so a decal picked in the row and one picked in the palette turn alike): a
click puts one at the cursor as shown, dragging scatters 1 + radius of them a step in the circle (+ and
-; radius 0 one a step along the drag, as shown), each turned at random (a decal's directions are its
variants), none nearer than the spacing (< and >, 4-64 px, 16 by default)
to a decal already there (beds aside - a decal goes over the track's bed; a bed scattered keeps apart
from the beds too), so they do not stack; Shift takes the decals in the circle away.
The four beds of the category (612, 615, 616, 617) are decals like the others since 2026-12-03 (the
maintainer: "the block of objects it is made of should be placeable normally, so it can be used for
decorating, instead of sending me to the track painting"): picked in the strip or the palette, a bed is
placed one at a time or scattered (PLACE: SCATTER), turned, lifted, picked, dragged, copied and pasted,
mirrored and deleted as any decal, anywhere; it goes 22 under the ground (`decal_sink`), as deep as under
a plain rail laid on the ground (the rail 4 under the line's level, its bed `BED_DEPTH`, 18, under the rail),
so the embankment's slopes stay under the ground's picture and the band shows as under the track - in play
the decal is painted into the ground where the editor shows it (measured in the test rig, `build\rig\bb-bed-depth`:
a meadow bed 18 under the ground stood up as a rounded mound, 22 under showed its top as the rails' beds do
beside it, 26 and deeper was hidden). Scattered, a bed takes one of its 12 flat looks at random (the rails' straights
and curves, frames 0-11; `BED_FLAT_LOOKS`) - its other 24 are the ramps, which stood up at one end as a heap of mounds;
R / E still step through all 37. Checked in the test rig (`build\rig\bb-bed-after2`, `bb-bed-scatter`, the sandbox):
VID 612 picked in the palette stays in All objects as the Decals tool (no PAINT BED), a click put one at 300,1500 z 48
(22 under the ground), R twice and a click a second one turned (direction 13), PLACE: SCATTER and a drag 22 (later 26
and 27, all bands and curves), HEIGHT 8 and a click one lifted; in Select the first picked ("selected VID 612 ... -22
above the ground"), PgUp to -18, R to direction 6, Ctrl+C and Ctrl+V at the cursor (pasted at 420,1570, -18 kept),
dragged to 340,1540, Del; the Delete tool took the second, undo brought it back; the map saved.
A bed at a rail's place and direction (within 1 px, as `bed_of` finds it) is that rail's: `pickable`
leaves it out (`rails_bed`: the rails' places walked once a frame and after a change of the history) and
it goes with the rail; a bed placed by hand right at a rail's place is the rail's too - the two cannot be
told apart, which the maintainer accepted. The swamp's supports (602) are never picked. The track's bed
is swapped, or taken away (its KIND: NONE, or the right button), in the Track tool's PAINT BED (below) and
nowhere else. From 2026-11-06 to 2026-12-03 a bed
picked in the strip or the palette was the swap of the track's bed (`bed_brush`, a stroke of the Paint
tool's GRAVEL BED in the Decals brush's circle), from 2026-11-30 the Track tool's PAINT BED, the editor
switching tools for it; until 2026-11-06 a click dropped one at the cursor beside the rail's own bed, which
stayed, and that loose bed could not be picked. What follows is the swap as it was checked then. Checked in the game on a copy of
mission 2 (decal beds, 612 meadow): ICE picked, a click on a rail of the left line made its bed 615
("1 rails, ... 1 decals laid, 1 taken away"), undone, a drag down the line re-bedded 5 rails, the map
saved - `map_tool.py unpack` showed 5 beds 615 and 356 612 under the 361 rails -, Shift-dragged
back to no bed (saved: none of the five), two loose beds put into it with `map_tool.py place` taken
by a Shift-click ("2 taken away", gone from the saved file); on a copy of POLIGON (its own picture)
the click painted the ice band under 2 rails ("painted into the picture"), saved with the map's own
`.vid` and shown again after loading. The decals are the Decals tool's list (`GroupDecals` of `game/editor/palette.tsv`:
every class-8 VID of `objects.res` once, ordered by land - `make_editor_palette` stops the build
when the list and the file disagree; `find_decals` reads it through `panel_group_nvids`; it is not a
group of the palette, where each decal stands in the group of its land - "The palette's groups and
search" below). The row is the strip of that list ("The rows
of the ground's tools" below): each decal its palette icon (VID 944), the chosen one framed, a click
picks it, the one under the mouse has its name right above its icon (the tips' font, `draw_row_tip`,
at once - the status line at the top is far from the row in a wide window) and in the status line; as
many as the view's width takes are a page, the others behind its < and > (the last page padded, so
the arrows stay put), and the page follows [ and ], which still pick the decal, the beds included since
2026-12-03 (before, [ ] stepped past them) - from any other tool
they put the All objects entry on DECORATIONS with the next decal (`choose_decal`,
`panel_choose_group`); a decal picked in any category of the palette is the brush's the same way
("The object's panel ... the palette" above). A map's first decal is the ground cover it has most of (the beds,
wrecks, buildings and track pieces aside), else the round bush 936. A placed factory, repair point or fort gets its footprint flattened as map_tool.py place
does, and script function 81 `ReCalcGridZ(int unit)` - declared in export.lgc, missing in the exe -
now does the same (`ground.cpp`, through the hook of `restart.cpp`). Track is laid flat (the ramp
shapes of the rails, frame groups 1 and 2, are not used): the brushes leave its cells alone, so
trains never meet a slope. Checked in the game: raise and flatten strokes beside the main line of the
test map - saved, 126 cells changed and none of the track's cells or their ring (compared with
`map_tool.py unpack`), a factory's footprint then the same cell for cell as map_tool.py place makes
it on that grid, `check-track` clean, the map played with its trains running and no error; a rail
with its bed deleted and undone (rail points logged), the bed seen under new rails in the editor and
painted into the ground in play; 15 decals scattered, taken away with Shift and brought back by undo;
a test script calling `ReCalcGridZ` for every factory ("ReCalcGridZ: 192 cells ..." in
`LocoFix.log`, no "Unknown extern").

**The relief and the heights of objects** (`editor_ground.cpp` `ground_relief`, `editor_edit.cpp`
the sections "the ground" and "the height of an object"). The ground's picture is in screen
coordinates (a pixel is the screen point x, y - z; MAP_RULES.md 1) and its D16 height texture holds
1026 + 8 a GRID level, the "depth" every sprite is drawn against (a sprite pixel shows where its
height - 1024 + 8 z and its own depth - is not below the buffer's: `Vid_BlitSpanDepth`). So raising
the GRID alone made the objects stand dz px higher than the ground they were drawn on - they floated,
and the tester's "how do I change an object's height" had no answer either. Now:

- *The relief.* When the GRID changes, the picture is drawn again there: a column at a time, front to
  back (the ground's world y from the bottom of the screen up, by the stretches between the cells'
  middles, 8 px, the height linear along each), every pixel gets the first ground point that reaches it - raised ground shows higher and hides what is behind
  it, lowered ground may be hidden by the ground in front -, that point's texel from where the old
  heights showed it, lightened or darkened by the new slope against the old one (*the light* below), and its height texel
  raised by 8 a level. The old picture's rows are walked too (`shown`: the ground point each row
  showed): a point's texel is the one of the two rows around its old screen row whose point is nearest
  to it, its height texel moved from that point's level to its own new one - on a slope seen at a
  grazing angle one row is several px of ground, levels apart, and at a crest the row just above shows
  the ground behind it. A height texel within one unit (an eighth of a level) of its point's level is
  taken as that level: the unit is an earlier stroke's rounding, not relief of the picture's own, and
  carried on it stayed when the ground went back (since 2026-12-11; a hill raised and flattened at 70
  again left 256 px of its depth an eighth of a level off, in a grain, the colours equal; now 0). A point the start picture did not show - hidden behind ground in front of it
  that the stroke lowers: a hill flattened or smoothed away, the track's cutting through it, a second
  lowering stroke in front of a first one's pit - has no texel there; it takes the colour of the
  ground that hid it with that ground's light taken out and its own put in, and the height of its own
  level (1026 + 8 a level). Until 2026-11-20 it kept the hiding ground's texel and height texel as
  they were (and a seen point the nearer row's, raised by its own change): the uncovered ground stood
  in the picture's depth as high as the ground that had hidden it, so rails and objects laid there
  were drawn behind grass that looked flat - rails over a levelled or smoothed place partly gone (a
  Discord report of 2026-11-15) -, and showed the hiding ground's shaded face as dark patches and
  streaks (issue #20, 6 and 7). A point whose old row is off the picture - ground near the map's top
  edge brought down (the picture begins at the screen row its first rows of ground show at, so the
  map's first rows of ground had no texel of their own) or near the bottom edge raised - takes the
  picture's rows mirrored at its edge, as a hidden point takes the hiding ground's: until 2026-11-20
  the first or last row was repeated, vertical streaks along the edge (issue #20, 1; checked: a lower
  stroke at the top edge of a new meadow, the streaks gone). The walk goes on past the map's first and last row of
  ground (the GRID read at its edge row there), down to the picture's rows that no ground reaches - under a map's bottom
  edge, as many rows as the ground there stands high; such a point is drawn unlit since 2026-12-01: lit, it took the
  light of the edge row's slope across, so ground lowered at the bottom edge drew a dark band with straight sides from
  the hollow down to the frame - the edge's light smeared down every row (the maintainer, issue #20 point 1: "the
  smearing at the top of the map and at the bottom"; checked in the rig on a new meadow of 4096 x 3072, the ground
  lowered at its bottom edge: the band before, the hollow's own slope now, and undo gives the picture back; the top
  edge's pits as before (that strip past the last row is ground of its own since 2026-12-16: "The map's frame"). The other edges and the corners of a 1024 x 768 meadow and of l01, lowered, raised, flattened
  and smoothed at 1x and 200 %, showed no other smear; ground raised at the top edge is cut at the frame - the picture
  has no rows above the map's first). The cursor over that band under the bottom edge - the ground past the GRID's
  last row, drawn there as high as the edge stands - takes the last row since 2026-12-02 (`cursor_cell`: a cell past
  the GRID whose screen row is still above the frame, y - z < the map's height): before, the map point under it lay
  past the GRID, so a stroke started there read the ground as 0 - Flatten and Alt+click levelled to 0 and dug a pit
  with a dark wall down to the frame, raise and lower reached only the few cells their circle had inside the map
  (25 of 100 on a 2048 x 1536 meadow, 1 on l15) and the status line said "the ground here 0" (the maintainer, 2026-12-02:
  "the bottom of the map still shows damaged ground"). Checked in the test rig on new meadows of 1024 x 768,
  2048 x 1536 and 4096 x 3072, the build before and after: Flatten from the band goes to the edge's 70, Alt+click
  takes 70, lower and raise reach their whole circle (100 / 100 cells on 2048 x 1536), no pit and no band; raise
  and lower right at the last rows never left a band themselves (the picture compared pixel by pixel).
  Measured with the test step `Y` ("the picture's depth", every pixel
  where the cells show against the GRID's ground seen there) on a new meadow in the test rig, the
  same steps on the build before and after: a hill raised, a line of track laid across it, the hill
  flattened from the track and smoothed - 811 pixels up to 22 levels off, now 0; a raise, a lower
  beside it and a smooth, then a straight and a diagonal line across - 184, now 0; a line laid first,
  hills raised on both sides, levelled from the track and smoothed (radius 7) - 46, now 0; a ramp of
  the track with ground raised beside it, levelled and smoothed across, and a hill flattened into a
  plateau with a line laid down into it, smoothed and levelled around - 68 and 1837 (up to 33 levels),
  now 0; undo and redo gave each picture back as it was (the same numbers), the map saved and run
  (Run the level) shows the same ground. A picture saved with such heights keeps them in its `.vid`:
  a new stroke there draws from it. When such a map is loaded the editor puts that depth down to the
  ground seen there (`edit_repair_depth`, `ground_depth_repair`: one step of the history, said in the
  status line, saved with the map; never for a campaign's `lNN.vid`, so the missions are left as they
  are), decided by place since 2026-11-29: a 128 px square of the picture whose depth agrees with its
  ground at 95 % or more (the editor's relief made it) gets its pixels more than 2 levels over the
  ground put down, a square that agrees less (a picture's own relief, made by other means) is left -
  and under every rail, in any square, a pixel more than half a level over the ground goes down to it
  (the rail's footprint: 15 px round its line from end to middle to end, 7 px up where its sleepers
  show). A pixel never goes below the surface of a liquid whose tile covers it (it stops a level over
  it). Before, the whole map was repaired only when all of it agreed at 95 %, and every square with
  water or beside it was skipped: SHEN-KA-DOO (a corner of its own relief round the tower, its lake
  beside the tracks) kept a track buried in a band of ground (it agrees at 87 %). The engine draws a
  rail at one depth, and it goes behind ground whose picture stands more than about 4 levels over the
  rail's line (z + 8; measured in the test rig with the depth under one track set 1, 2, 3, 4, 6, 8 and
  12 levels over the line - visible to 3, half gone at 4, gone from there), which the log counts
  ("22 of 608 rails hidden by it"). Checked in the test rig, the build before and after: SHEN-KA-DOO
  as the maintainer had it (fixed5) - before nothing, now 5760 px in 45 squares and 83,579 px under
  rails put down, 59 px held over the lake, 632,944 px left in 111 squares that do not agree; the
  test step Y over its left track 0 of 1887 samples over the rails' line (before: the picture not
  read); his 16 maps loaded one after another - repairs from 0 to 13,178 px, under at most 8 rails
  of a map; the 20 missions loaded in the editor - nothing repaired. What still hides rails is the ground the GRID itself puts in
  front of them: the cells of the track's ring keep their height under TRACK: NOT COVERED, so a line
  laid through a hill and the hill flattened afterwards leaves the ring's ridges, about half the hill's
  height, along the line, and the front one hides the rails behind it. Since 2026-12-03 the depth's half of this is done
  after the editor's own tools too, not only at a load (`rails_out_of_ground`, `ground_rails_put_down`: the rails' footprints
  alone, their columns walked): after a line is laid (in its step), a Ground height stroke, a Water stroke, a paste and a
  building's footprint, the picture under the rails there goes down to the ground seen at each pixel where it stands more
  than half a level over it, never below a liquid's surface; and Check the track (the Menu) begins with it for the whole map,
  one step of the history ("check the track: the ground's picture put down under the rails at N px - it stood over M of
  them"). Before, a rail laid on ground shaped earlier - his map of that day, lines laid at level 9 to 37 in ground he had
  lowered by the lake - showed only its sleepers' ends: the load's repair puts the picture down in the squares that agree
  with their ground and under the rails there are, and the squares that do not agree kept their picture over the GRID; no
  stroke of his took it away (with NOT COVERED the track's cells are not touched, and a stroke redraws only the cells it
  changes). Checked in the test rig on his map of 10:18 (`build\rig\gf-lay-*`): a line laid there at level 9, before - the
  picture +3.5 to +61 levels over its line, the rails hidden -, now "2394 px under 3 rails near them (3 of them hidden by it
  before)" put down in the line's step. What the GRID itself puts in front of the rails is the other half: the track's ring
  is at the rail's level since that day (editor-objects.md "The ground under rising rails"), so a cutting's floor is three
  cells wide. The colours of the ground a
  stroke moves come from the land (`g_land`, since 2026-11-29): the ground's own colours - the picture
  as it was read, with what the Paint tool painted since (a texture, the gravel bed, Shift's original),
  without the Water tool's bed and without the relief's light -, kept in the picture's layout for the
  GRID it was read with, so the ground point x, y is at the pixel of its screen row y - z there. The
  Paint tool writes it for every ground point its pixel shows, from the pixel's own to the next row's
  (on a slope seen at a grazing angle a row shows several): the pixel's own point its colour, each further point its own -
  the texture's texel at that point's pixel of the land, the right button and the gravel bed's eraser its original there
  (`land_paint`'s `own`; until 2026-12-16 the pixel's colour for every one of them: a lake's steep shore painted over left
  columns of one colour in the land, up to 64 rows, and FLATTEN over the bed later showed them as vertical streaks - seen in
  the test rig on the builds before and after the rows past the map, tools/ground_fuzz.py seed 24; in a model of a column
  of a shore painted and flattened, 36,800 px in runs of 16 and more of one colour in 800 columns, 0 after, the picture
  after the paint the same) - and every row of the land between the pixel's own point's row and the next row's point's
  (`land_rows_of`): where the ground falls toward the viewer a level of it is more than a row of the land, and where the
  height texels stand a little off the GRID (a liquid's bed and shore, which REPAIR MAP leaves, a picture's fine relief)
  the land rows of two pixels in a column can be two apart; until 2026-12-18 the row between kept its old colour, and a
  Ground height stroke over the paint later drew it (green specks in a Desert stroke after SMOOTH and RAISE, the
  maintainer's ChokePoint: 132 land rows of that stroke's columns left unpainted, 0 now). The land (`land_index`: the point's pixel of the land) is the one source of a ground point's
  own colour for the relief, Paint and the Water tool's eraser; Map size's new ground takes the meadow by the screen's pixel
  (`meadow(px, py)`), the same as the land of a new map on its flat ground. A point the stroke moves takes its land
  colour lit by its new ground's light against the light the land was kept for; a point the stroke
  leaves at its height keeps its pixel. Before, each stroke drew from the picture as the stroke found
  it, and what a slope had squeezed into a row or hidden was lost: strokes painted on a meadow, a hill
  raised over them and flattened again showed the strokes' edges smeared and dark streaks where the
  hill had been (issue #20, 7), and ground raised out of lava showed the lava texture the Water tool
  paints as its bed, an orange band up the hill (12). The Water tool lowers the GRID without lighting
  the picture (as the authors' water does), so the light the picture shows is kept as a GRID of its own
  (`g_shade`): the land's GRID at first, then what the relief drew; a moved cell is lit for its own
  change from there, and the part of the difference the picture was never lit for (a lake's lowering)
  is kept until a stroke brings the ground back over it - a hill raised in lava shows its own slopes
  and not the lake's shore (lit from the GRID alone, the shore's slope came out as a dark collar around
  the hill), and lava flattened away shows the plain ground. The land takes 2 bytes a pixel; without the
  memory for it the relief draws from the picture as before (a line in `LocoFix.log`). A stroke's step
  of the history keeps the land's squares (64 px) and the light's cells it changed. The land is read
  again from the picture when the map is loaded (and after Run the level), so what the saved picture
  had hidden or squeezed stays lost. Checked in the test rig (1024 x 768, the build before and after):
  on a new meadow three swamp strokes, a hill raised over them (to level 100) and flattened in three
  strokes - before, a smear of the strokes' edges and a dark patch, now the strokes as painted; two
  strokes of lava and a hill raised twice from under one of them - before, an orange and yellow band
  up the hill, now green ground with its own light and the lava around it as it was; on the template
  map three strokes painted on flat ground are the same pixel for pixel in both builds, a stroke painted
  over a hill, undone and the hill flattened leaves no trace, one painted over the hill and flattened
  stays where it was painted; undo and redo of the raise, the flattenings and the paint strokes give
  back the same picture pixel for pixel; the map saved and loaded, a hill raised and flattened there -
  clean; a line of track through a hill, levelled from both sides, smoothed along it, undone and redone:
  the depth test step 0 pixels off in both builds, the rails shown. Two lowering strokes side by side
  (issue #20, 6) left no shadow in either build. The heights between the cells' middles are interpolated (the engine stands an
  object on its cell's value, the value at the middle). The walk counts the middles with an integer:
  it took each next middle as `8 * floor((y - 4.0001) / 8) + 4` in single precision, which from y
  2060 down the map rounds back to y itself - the walk stood still and the editor hung for good on the
  lower part of any map taller than 2048 px (issue #12; Ground height, the track's and a building's
  flattening there). Checked in the game: l08 (3072 x 2304), a raise at map y ~2150 - v0.2.9 stopped
  responding, now that stroke and three more in its lower part end at once; a new 4096 x 3072 meadow,
  all five modes and the right button's lower in its lowest rows and at its bottom-right corner, two
  rails laid there (26 cells flattened) and a factory placed on them; on the 2048 x 1536 template the
  picture after the same raise, ramp and smooth strokes is the same as v0.2.9's, pixel for pixel. Within
  a Ground height stroke every step is
  drawn from the stroke's start picture, so nothing is lost step by step; the stroke keeps the
  rectangle it changed (`PaintPatch`) and undo puts the picture back exactly. A frame of a drag draws the ground
  changed since the frame before, against the stroke's start: the walk of the start picture (`shown`, the old ground's
  rows, and `old_top`, its highest row in front of the point) goes over every row a point drawn can have shown there and
  every old ground that can show in them - from `y_start` + (`column_max` - `column_min`) down to `y_end` - `column_max`
  (since 2026-12-16). Before, it went over that frame's rows alone, so ground an earlier frame of the same drag had moved
  had its old row outside the walk: it was paired with a row its point never showed (or the crest in front that hid it
  was never walked) and took that row's depth - a wall's height over or under level ground, which every later stroke
  carried on as the picture's own fine relief. With the relief's column rewritten in Python (one column, the walk and
  a drag's frames as here): a pit dug by 8 clicks and filled by a FLATTEN drag away from the viewer left 6 to 16 px 62
  to 73 levels over level ground, and 10 of 200 random series of drags toward the viewer (at level 150) left pixels more
  than 1.5 levels off; now 0 in both, and 0 of 1000 series of random strokes more than 4 levels off (1 in the first
  300 before). In the test rig (new maps, the build before and after, Check the track's count): a pit filled by a drag,
  428 px off before (the farthest +68.2 levels), 0 after; a canyon scene, 5455 before, 0 after. A column's walk of the start picture covers `column_max` - `column_min` px
  more of ground (an eighth as many cells' middles more) and about twice that many rows of `shown` more, and stops once
  no row is left to give; the rows drawn are the same. A picture saved with such depth keeps most of it until REPAIR MAP
  is clicked: a load puts down only what stands over its ground in the squares agreeing at 95 % and under rails (above),
  not what stands under it nor anything in a square that agrees less (a mission's ground has relief of its own, which no
  rule of the picture alone tells from it, "REPAIR MAP"); since 2026-12-17 the status line says what is left, by Check
  the track's count (`edit_depth_off_said`). The track's and a
  placed building's flattening are drawn the same way, one step each. Always for the Ground height
  tool; for the track and buildings only when the picture is the map's own (an empty map, a meadow, a
  grown map, a painted one, or one the tool already redrew): a campaign terrain's `lNN.vid` is left
  as it came until the tool is used there, and then the map gets `<name>.vid` when saved, as a painted
  one does (`ground_save_image`: never over `lNN.vid`). The objects under a stroke stand on the new ground with their height
  above it kept - but a bridge's pieces keep their height whatever the ground under them does (`follows_ground`, since
  2026-12-03; below), and a gun in its host's socket and a piece of a whole go by their host (`end_height_stroke`;
  issue #14, "a gap in the Mining plant's tower"): before, each took the ground under its own point, so on a
  slope, or a stroke under the gun's spot alone, the mining plant's gun (46 px from its middle) rose 8 px over
  its tower or sank into it; the same in a drag across a slope (`continue_drag`), where the gun now keeps its
  height over the plant. Reproduced on a new map: a mining plant placed with Shift, a raise under its gun's
  spot - the gun at z 172 over the plant's 70 + 94, a gap in the picture; now 164, and a raise under the plant's
  middle takes both (78 and 172), a drag onto the hill too (87 and 181), undone and redone. The Water tool keeps its own way (it lowers the
  picture's heights where it paints, MAP_RULES.md 2). Chosen over an overlay alone because it shows
  in the game too: the hill is in the saved picture, the objects stand on what is seen, the depth hides
  what is behind it; the cost is a picture of the map's own (a few MB) once the ground is shaped.
- *Bridges* (`follows_ground`, `Stroke::bridges`; the maintainer's report of 2026-12-03: "when I lower the ground
  where bridges are, the bridges - every kind of bridge - should not sink, they should stay at the height they were
  at"). The pieces of the six bridges (`bridges::kind_of`: 776, 777, 191 under rails, 907, 906, 184) are not among the
  objects a stroke stands on the new ground: they keep their z in every mode (raise, lower, flatten, smooth, ramp,
  rough, the right button's lower), so a valley lowered under a bridge shows its pillars, as the missions' rivers do.
  Before, they went down with the ground at their point: a hollow dug under a rail bridge (TRACK: COVERED, or a piece
  whose point lies off the track's protected ring) took the pieces down while the rails on the deck stayed, and a paved
  bridge or a footbridge on open ground sank with a stroke under it. What was already right and stays so: the rails
  (class RAIL) never follow the ground, nor do their gravel beds and the swamp's supports (602) - both are a rail's,
  not picked (`pickable`), placed at the rail's z minus their depth, so they stay under their rail whatever the ground
  does (with COVERED a lowered hollow leaves them hanging under the rails as it leaves the rails, a raised one covers
  them as it covers the rails); the cars stand on the rails. The Water tool, the track's and a building's flattening
  never moved objects. Raising the ground through a bridge is allowed without a word (the tools are permissive). The
  log says how many pieces kept their height ("6 bridge pieces kept their height ..."), and in test mode each one's z
  with the ground under it before and after. Not done: an object standing on a deck (a wreck on its rails, a
  decoration put there) still follows the ground under its own point. Checked in the test rig (`build\rig\bb-bridges-before`
  and `bb-bridges-after`, the sandbox, 1024 x 768, the same steps on the build before and after): 776 laid at the track
  along the bottom main line (6 pieces, z -15), 906 (3, z 70) and a footbridge path (10, z 70) on open ground below it;
  TRACK: COVERED, radius 5, strength 5; a lower stroke along the main line - before "6 objects on them" and the GRID under
  the rails 70 -> 43, now "0 objects", each 776 piece "stays at z -15.0 (the ground under it 70.0 -> 43.0)", the rail
  points the same (76) before and after; one undo gave the GRID back to 70 cell for cell, redo; a lower stroke over 906
  and the footbridge (before: the paved bridge seen sunk; now all 13 at z 70 over ground 43-44), Flatten (Shift) from
  level 70 across them, Smooth (Ctrl) along the hollow, a raise through the footbridge (ground 43 -> 74 over a deck at 70) -
  each logged with the pieces' z unchanged; saved and run (Run the level) with `SANDBOX_DRIVE_TEST`: the reinforcement
  drove over the arched bridge (x -22, 80, 292, 638 on y 1375 at 3, 6, 9, 12 s; a shot with it on the deck), no error.
- *The light* (`Grid::light`, since 2026-12-02). The sun is where the engine's shadows put it:
  `SpriteVid_DrawShadow` throws a point of height h to x + 0.35 h, y - 0.7 h on the ground, to the right of the
  object and behind it, so the light comes from the left and from the viewer's side, 52 degrees high - toward
  (-0.35, 0.7, 1). Half of the light is ambient (a face turned away from the sun stays readable: 0.5 of flat
  ground's), the other half falls with the angle to the sun; flat ground is 1. The campaign's pictures agree:
  measured over the 20 missions (each picture's brightness, against the mean of its 97 px around, at the
  middle of every sloped GRID cell it shows, fitted to a light of every azimuth and height), 15 are lit best
  from the viewer's side at azimuth 90-120 degrees (90: straight from the front), 60-70 degrees high - the
  strongest l03, l04, l07, l08, l13 -, with about as much of it ambient. Until then the editor lit from the
  upper left and behind (-0.42, -0.50, 0.76): the face of a hill toward the viewer, the one a player sees best,
  came out dark and the hill looked like a pit. A picture lit that way keeps it - otherwise flattening an old
  hill would divide its old light by the new one and leave the hill's ghost: the picture's HEAD carries the
  model (frameSpeed 72 for the sun, 71 as before, in what the campaign's grounds and the earlier editor wrote;
  nothing reads it for a ground), and the editor takes the sun for a 72, a campaign ground (the authors' light
  only) and a picture whose GRID is flat (no light of the editor's in it); else it keeps the old light and says
  so in `LocoFix.log` ("lit by an earlier editor"). New maps, Map size of a campaign ground and every save of a
  picture lit from the sun write 72. With the sun the far side of a hill's crest is its darkest part, and a
  pre-existing slip showed: lowering a hill left the ground just behind its old crest (hidden by it by less
  than the half pixel the walk allows for "seen") with the crest's pixel, an arc of dots along the old outline
  that flattening kept; a point the stroke left whose texel stands more than 2 levels over it now takes its land
  like a moved one. Checked in the test rig (1024 x 768, the build before and after): a hill of radius 8 raised
  on a new meadow, lowered and flattened - the hill lit on its face toward the viewer and shaded behind and to
  the right, the lowered place without dots, the flattened place within 20 of the start picture in every pixel
  (as before); saved, loaded, a second hill raised beside it, played (Run the level) - both lit alike.
- *Off the map.* The engine's `GetGroundZ` (0x420ec0; `World_GetGroundZForVid` calls it for every class
  but 7, which clamps its footprint itself) reads the GRID without bounds (`BUGS.md`, Quirks), and the
  editor asked it for points off the map - the cursor's point over the black area beyond the map's edge
  (`map_point`), the brush's circle and the grid's points there, an object dragged out. Every height the
  editor asks goes through `ground_z`, which brings the point onto the map first: off it, the height is
  the edge's (the first such point of a session is logged, "a ground height asked off the map at ...").
  Checked: every tool of the bar hovered over the black area beyond the four sides and at the four
  corners of the template's map and far past them, the brush tools and the Select and Delete tools
  dragged there too (3.5 minutes) - no exception in the logs; v0.2.9 did not fail either there (the
  reads land in the game's own memory), the point is read on the map now.
- *The brush.* Raise and lower add the strength (1-5, 2 at first) a step times the edge's weight -
  soft: a smoothstep of the distance (full in the middle, 0 at the edge), hard: full to the edge -,
  the parts of a level kept per cell for its next step, so hills come out round instead of as
  flat-topped discs; flatten and smooth pull toward their aim by the weight times 0.4 a strength
  (`blend`), from the cell's exact height - its level and the part of a level the stroke's steps left it, kept per cell
  as raise keeps its parts (since 2026-12-17: before, each step started from the level and was rounded, so a soft edge's
  cell 1-3 levels off the aim never moved however long the brush went over it) -, rough adds a random -0.5 to +0.5 of the strength times the weight (`mix` of the stroke's
  seed, its step and the cell), ramp sets the cells within the brush of a dragged line to the level
  along it (`ramp_apply`, when the drag ends). The right button lowers in the Raise mode; Shift
  flattens and Ctrl smooths for a stroke (`Stroke.brush`); Alt+click takes the level under the
  cursor for Flatten (`g_flatten_level`; the Alt keys are kept, `WM_SYSKEYDOWN`/`UP` of VK_MENU are
  taken so Alt alone does not open the window's system menu). Held still the brush goes on every 150 ms (a window timer, `HEIGHT_TIMER`) - before,
  it worked only when the cursor entered a new cell. A stroke now steps every cell between two mouse moves (`height_step`): the moves
  come a frame or more apart, and a quick drag took the brush only to the cells they fell in - an 800
  px drag of a brush of radius 0 raised 11 cells 80 px apart, a ring drawn quickly did not close (the
  Paint and Water brushes already laid their dabs along the way). Over the bar, the tools' rows or an
  open panel nothing is raised or painted - the stroke goes on where the cursor comes out, not along
  the way under them -, and the button let go ends the stroke even when a panel takes the message: a
  panel opened during a stroke (F1) took the button-up, and a Paint stroke, which has no repeat timer
  to notice, went on painting under the panel and after it with no button held. Checked in the game
  (POLIGON, radius 0): the drag raised 101 cells in a band; a Paint stroke with Help opened and the
  button let go over it ended there ("231x81 px"), and one dragged down over the rows and back painted
  nothing under them (test steps `j` / `J`: the left button only pressed / let go). A Ramp stroke, laid
when it ends, ends at the last cell the cursor had on the map (`Stroke.ramp_to`): let go over the bar, the
rows or a panel - or ended by a panel, Alt+Tab, the capture lost - it ramped to the unseen ground under
the cursor (the one case of the strokes' review left, 2026-11-06); its preview over the bar shows that
end. Checked: a ramp dragged from 400,200 to 600,300 and down onto the bar, let go there - "ramp from cell
112,167 to cell 137,179" (before: the cell under the bar, 137,234). How a stroke
  ends (`end_strokes(why)`, each end logged "edit: stroke: <kind> ended - <why>", each begin "edit:
  stroke: <kind> begun at x,y"): its own button let go (anywhere - the mouse is captured), a tool
  changed (Esc, a number key, the bar), a panel opened (F1, the Help / Menu button: the Height timer
  had gone on raising the ground unseen under Help - 15 steps in 3 s), the window's menu or a dialog,
  the game left (Alt+Tab, `WM_ACTIVATE`) or the capture lost, a save, and Ctrl+Z / Ctrl+Y - the undo
  closes the stroke as its own step first (in its middle it had taken back the step before, and the
  stroke, which kept the cells as they were before the undo, brought it back on its own undo with
  nothing left to undo). The other button during a stroke is ignored (`g_held_button`, "goes on - the
  right button ignored"): a right click in a left Raise or Paint stroke began a new stroke over it,
  and the first one's ground stayed changed without a step of the history. Out of the window (the
  drag captured) nothing is raised or painted, as over the bar, and the Height timer waits there (a
  drag out to the corner had raised 655 cells beyond the view); the brush's outline goes when the
  cursor leaves the window (`WM_MOUSELEAVE`, the game left, a stroke let go outside). Alt, Ctrl and
  Shift are let go for the editor when the game is left or comes back: after Alt+Tab, Alt stayed down
  for it and the next click in Ground height or Paint was the pipette. The Water stroke keeps its
  kind (W during it is for the next one). Checked in the game: every case above in test mode (the
  log lines, one step each, undo to "nothing to undo"), and with the real mouse a stroke dragged out
  of the window and let go there, and the outline gone when the cursor leaves. Flatten's level is the cell where the stroke
  begins, now named in the status line ("flatten to level 92"): begun on the track it gives a plateau
  at the track's level - the way to put a line and its factory on a hill: lay the line up its ramps
  (Track tool PgUp, 11 levels each), raise the ground around the top, flatten it starting on the track.
- *Reading the heights.* Contour lines every 4 levels over the whole view, always with the Ground height
  tool and with any tool after H: between two neighbouring cells' middles a dash for every level of 4 the
  ground crosses there, where it crosses it (the ground taken linear between the middles) and drawn at
  that level, coloured blue - green - red by it, every 20 levels brighter; on a pair crossing more than 24
  (a cliff) only every 20th. Until 2026-12-11 a pair had one dash, at the pair's mean height: a steep side
  showed one ring of several, at a height none of them has, so the rings broke where a slope steepened and
  stood in double stairs along the seam of a hollow dug in several strokes - the maintainer's report of
  2026-12-10, which looked like seams in the ground; the picture and its depth there were right (the rig:
  touching and overlapping hollows, a hollow beside a hill, a hollow widened piece by piece, on painted
  ground and under a sheet - the depth 0 px off the GRID, undo, redo, save and load the same bytes).
- *The ground under the cursor* (`map_point`, used by the brush, placing, the Track tool's start and
  the decals) is the ground point nearest to the viewer whose y - z reaches the cursor, searched down
  the column as far as its highest cell allows; it was two guesses from the flat ground, which on a
  hill or a plateau took the wrong cell (a flatten begun on the track's top took the ground below).
- *An object's own height.* The object's height above the ground is its z less the ground under it
  (`World_GetGroundZForVid`); a drag and a Ground height stroke keep it. PgUp / PgDn (Shift: 16; Track
  and Push line tools aside, where PgUp / PgDn are the ramps), Shift+wheel and Home set it for the
  selection (a fort's or mining plant's guns go with it), -512 to 400, each change one step of the
  history; the status line shows it. Saved as the SPR z and kept when the map is loaded:
  `Object_Construct` takes the z it is given, except for the 17 VIDs with flag 0x200, which it puts
  on the ground (units 70 and 517-519, the civil robots 72 and 77, the objects 74, 79 and 414, the
  creature 421 and the generators and guns 401, 403, 404, 427, 556, 573, 706) - the editor refuses
  those with the reason, as it refuses train cars (they stand on their rails: the Track tool's ramps
  raise them) and regions (their z is their water's or fog's level). In play a unit or a creature
  that moves takes the ground's height again (`Object_Move`, `Cannon_Move`, `Creature_Move`,
  `CivRobot_Move` read it; read from the code), so a lifted unit stays lifted only while it stands; a
  lifted decal is painted into the ground picture where it is drawn.

Checked in the game (English and Polish): an empty 2048 x 1536 map; a line with two ramps up to level
92, a hill raised around its top end and flattened from the track (the log: "flatten to level 92"),
a factory at the line's dead end on the plateau, a fort beside it lifted by 12 ("12 above the ground";
after saving and loading the map: "selected VID 162 ... 12 above the ground"), the fort's panel with
WYSOKOSC: NIZEJ / WYZEJ / NA ZIEMI, a hill raised, undone (the picture flat again) and redone, the
contours with H in the Select tool; played: the hills and the plateau in the saved picture, the
objects standing on it, a locomotive placed in the editor patrolling up both ramps onto the plateau
and back, `error.log` without rail or logic errors; mission 1's terrain: a hill raised and the map
saved as `maps\camptest\camptest.map` with `camptest.vid` (`l01.vid` unchanged), loaded back with the
hill; `test_missions.ps1` all 20, `test_rail_rules.py` 3000 of 3000.

**A new map** (File > New..., `src/LocoFix/editor_newmap.cpp`). The dialog takes the map's folder in
`maps\` and its ground: an empty map - a plain ground of one of the painting's textures (grass,
sand, snow, rock ...; the 128 px sample laid mirrored, its brightness varied in soft patches so the
repeat does not show), flat at 70, nothing on it, ready to paint -, a meadow, or the terrain of one of
the 20 campaign maps (its size with it). An empty map or a meadow has a **ground height** too (GitHub issue
#21, idea 1; the row under the presets, - and + by 10, `NEW_LEVEL_MIN` / `NEW_LEVEL_MAX`): the level the whole
GRID starts at, 70 by default (the missions' plains: rails at 66), 0 to 200; the picture's depth is made at it
(`picture_height`: 1026 + 8 a level), so raising and lowering with Ground height work from there and the
objects placed stand on it. Why not more: the picture is drawn in screen coordinates (a ground point at y - z),
and the view in play stops at the map's top edge, so the top `level` px of the map's ground stand above it, out
of sight, while the picture's last `level` rows show ground past the bottom edge - at 70 as on every map until
now, and as the campaign's maps have it (their plains lie at 0 - 160: l15's south at 144, l17's north edge at
136); at 200 that band is under a sixth of the smallest map's height (512), and the Ground height tool (0 - 400)
keeps room both ways. The map's frame stays the map's footprint at z 0, so the ground stands `level` px above
it. The Water tool lowers its bed 25 under the ground, down to 0: at a level under 25 a lake is shallower. A
number out of the range is refused with `NewLevelBad`; the test step `N<name>:<line>:<w>:<h>:<level>` sets it. Checked in the test rig (Polish, 1x): a 1024 x
768 meadow at 150 - the load's depth check 632,832 of 632,832 pixels at their ground, the test step Y 0 of 7744
off; a windmill placed on it stands at z 150, a rock with the Place tool's HEIGHT at -512 at -362; a fort placed
at y 120 stands above the map's frame in the editor and is out of sight in the played map (the view at its top). An empty map or a meadow is 512 to 4096 px a side in
steps of 256 (the ground's tile; the camera, the GRID and the ground's tiles handle that), and at most
4096 x 3072 as a whole (12.6 million pixels: the bound on the area, "How big a map can be"): - and +
beside the width and the height step by 256 within the sides' limits, five buttons set the campaign's sizes
1024 x 768, 2048 x 1536, 3072 x 2304 and 1536 x 1024, 4096 x 3072, and the line beside them shows the
result in pixels and in tiles. A line under the presets (`IDC_SIZE_NOTE`) gives the area's band
(`map_area_band`, the constants `LARGE_W` x `LARGE_H` and `LIMIT_W` x `LIMIT_H` next to `MIN_SIZE` /
`MAX_SIZE` in `editor_newmap.cpp`): empty up to 3072 x 2304 as a whole, `SizeNoteLarge` above it,
`SizeNoteOver` over the bound, where OK refuses with `SizeBad` (`SizeError` in the log and for the test
steps N and Z). File > Map size has the same row; it allows any crop of the map - no side growing -
whatever its area (the way out for a map that is over the bound: its line then says the ground of
such a map cannot be painted), and growing only within the bound. The map is made the way `map_tool.py new` makes one: the chunks of the
campaign map with only the ground object (VID 1024 in OBJ, SPR and SPRD; no players, no groups), the
ground's image staying the game's own `maps\lNN\lNN.vid` (nothing is copied). A meadow is written as
`maps\<name>\<name>.vid` - value noise in two greens with drier patches (`meadow`: in three scales, 160,
48 and 12 px, drier grass where a fourth of 220 px is high, a grain a pixel; the colours of POLIGON's
ground), the same field on every map (`MEADOW_SEED`; until 2026-11-29 each new map and each growing by
Map size drew a seed from the clock, so a grown meadow met the old one along a line, and the Paint tool's
meadow could not match one), laid out as `map_tool.py
ground` lays a ground (256 x 256 R5G6B5 textures column by column, each with its height texture,
imageFlags 0x35) - on mission 1's map with the size set, the ground object in the middle (the picture
is drawn centred on it) and the GRID flat at 70. The picture's height is 1586 everywhere, what the
campaign's grounds hold where their GRID is 70 (they hold 1026 + 8 a level: l06 and l13 at 0 hold
1025-1027, l15 at 144 2181): the depth of the objects is measured against it, so the lower part of what stands below the
ground (a bed's slope) is hidden as on the campaign's maps. The template's script (with the
editor's blocks) and texts are copied under the new name, and the editor loads the map.

File > Map size... resizes the saved map: the right and the bottom edge move, from 512 to 4096 px in
steps of 256 (within the area's bound when the map grows). The objects that would fall outside are deleted - rails, beds and cars up to 300 px
past the new edge stay, the main line goes on out of sight - after a question with their count;
then the map is saved, its file is resized - HEAD's size, the GRID (a new cell gets the height of
the old cell nearest to it) - and loaded again (not undone). Growing gives the map a ground image of
its own: the old picture with its heights (read from its texture tiles: the map's own or the
campaign's) and a meadow beyond it (one field with a meadow made since 2026-11-29, so the two meet
without a line) at the height of the GRID's cell nearest to it - the one set_size gives the new cells -
(`nearest_level`; until issue #21 at 70 whatever the cells, which a map made higher or lower would have
shown as a seam of depth), the ground object moving to the middle. Cropping cuts the same
way: the map gets an image of its own of exactly the new size - the old picture with its heights
where it lay on the map (drawn centred on the ground object) up to the new edge - and the ground
object goes to the middle, so nothing of the old ground is drawn past the edge; before, the image was
kept and the old terrain still showed in the 300 px the camera goes past the map. The Water tool's
tiles outside go too, and the cars outside are deleted before the rails (a rail is not deleted while
a car stands on it). A campaign map or the template is not resized in place: it is saved under a
name of its own first, and the editor's new map gets its name first. Checked: a 1280 x 1024 meadow
made, a rail laid, saved, grown to 1792 x 1280 (the old picture kept, the rail where it was) and
cropped to 1024 x 768; a 2048 x 1536 meadow with a line of 8 rails from x 816 to 1420, a fort at
x 1400 and a hill, cropped to 1024 x 768: the ground ends at the new edge (the grid beyond it), the
line goes on to x 1384 out of sight (7 rails; the one past 300 px, the fort and its guns deleted),
the hill kept, `crop3.vid` of 1024 x 768, the ground object at 512, 384; `map_tool.py check`
round-trips every map and image of the game folder.

**How big a map can be** (measured 2026-11-10 on 3d284bf: a 1024 x 768 window, the frame limit at 60,
test maps with a labelled ground picture of their own made outside the editor, otherwise empty; memory
is the process's peak private bytes). The engine has no fixed map size - HEAD's size is a float, the
GRID, the object hash (`ObjectMap_Construct`) and the minimap follow it - and what bounds a map is
memory: the exe up to v0.2.15-beta.4 is not large-address-aware (PE characteristics 0x010F), so the game has 2 GB
of address space - 4 GB on 64-bit Windows from the next test version (large-address.md), and the ground's picture is loaded whole, two 256 x 256 16-bit textures a tile
(`GroundVid_LoadImage`). In play that is about 160 MB + 5.2 bytes a pixel: 4096 x 3072 228 MB,
8192 x 6144 440 MB, 10240 x 10240 733 MB, 12288 x 12288 954 MB, 16384 x 16384 1553 MB (1917 MB of
address space - it loads and scrolls, with nothing left for a mission), all at 60 fps, the grounds up
to 10240 x 10240 loaded in 0.3 - 1 s from a warm disk cache; 18432 x 18432 ends the game at load
(`Couldn't lock texture surface`, then the fatal `HASH_MAP: Enough memory`). A long map works too (12288 x 1536, 1536 x 12288, 32512 x 1024), and so does
a crowded one (mission 13's rails and static objects laid 12 times on 9216 x 9216: 21,685 objects, 5508
rails, 59.5 fps). Two limits of the engine come before memory. A side is at most 32767 px: the
picture's size in the image's HEAD is 16-bit, and `RailPos_Save` writes a car's rail points as 16-bit
x, y, z. And **rail crossings are marked only below 7500 px**: `RailMap_FindCrossings` sorts the rail
points into `g_railGrid`, 100 x 100 cells of 75 px, and a point with x or y from 7500 goes into no
cell - on the crowded map the copies of the track below 7500 had 49 - 56 links marked each
(`RailLink.crossing`, read from the running game), the copies across the line half of that, the corner
15; what trains do at a crossing left unmarked was not played.

The editor needs far more than the game, and its limit is Save. The first use of a ground tool reads
the picture (`ground_prepare`: the picture, its heights, the original of both and the texture of every
pixel, then a copy for each stroke that `clear()` keeps allocated) - 13.4 bytes a pixel stay (15.4 with
the land of "The relief" since 2026-11-29); the undo
history keeps the strokes' rectangles (`trim_history`: 500 steps and 256 MB by its own count, which
adds up the vectors' sizes, not what `push_back` allocated - when the first step was dropped, at 226
strokes, the process had grown by 370 MB); and writing the picture (`ground_vid`, `write_res`, `write_ground_picture`:
about seven whole copies of it, each one block) takes 22 - 30 bytes a pixel more for a moment - at
Save, at Run the level (the run's copy) and in File > Map size. On a fresh map the whole round - the
ground tools, track, a factory, Save, a reload, Run the level and back - works up to 5120 x 4096
(21 MP, 1165 MB at the peak) and Save crashes from 5120 x 4608 (23.6 MP); at 10240 x 10240 the first
click of a ground tool does. The crash is a C++ exception out of memory (`error.log`: `EXCEPTION!`
at `KERNELBASE!RaiseException`; the crash log did not write those then - since 444 an unhandled one has the line
`crash: out of memory (std::bad_alloc) - ...`), raised when the process stands at
1040 - 1180 MB and asks for one more block as long as the picture, which the 2 GB no longer have in one
piece. Because `save_map` writes the `.map`, then marks the edits saved, then writes the picture, the
map is left pointing at its old picture: the painting is lost with the session. **File > New's own
largest map is not safe:** on a 4096 x 4096 meadow Save crashed after 112 ground strokes (with 352
rails and 128 objects laid between them; the process at 761 MB before Save). On 4096 x 3072 the same
spam with 160 strokes, and 305 strokes with the history at its cap, saved, ran and saved again with
1117 and 1140 MB at the peak - inside the range where the others failed, so with little to spare; on
3072 x 2304, the campaign's largest size, 304 strokes peaked at 854 MB. Without the ground tools the editor is as good as the game: on 10240 x 10240 792
rails and 288 objects (trains of both armies, factories, repair points, forts) were laid, saved,
loaded, run and saved again at 60 fps (784 MB). With the large-address-aware flag set on a private
copy of the exe the rounds that crash passed (6144 x 4608, and 8192 x 6144 with 2554 MB) and
18432 x 18432 played - one pass each, not a test of the game.

Save no longer loses the painted ground, and the editor bounds the area of the maps it
makes (`editor.cpp` `save_map`, `editor_newmap.cpp`, `editor_ground.cpp`; "Saving" in `editor.md`).
The picture is written a 256 x 256 tile at a time straight into the file (`write_ground_vid`: byte for
byte the file the old writer built whole) and read the same way (`read_ground`: the chunks' headers
walked as `read_res` walks them, each texture read when a tile shows it), so Save, Run the
level, File > Map size and File > New need about 1 MB besides the picture instead of 22 - 30 bytes
a pixel, and the first ground stroke no longer reads the file whole on top of its own copies
(`ground_prepare` reserves the stroke's copies there, so a stroke never asks for a whole picture
again; `ground_reset` gives the memory back - `clear()` kept it for the next map; a stroke's step
of the history is allocated to its size, so `trim_history`'s count is what it holds; Run the level
moves the picture's original into its keep instead of copying it and frees the rest before the run
loads). The map and its picture are written as a pair (temporary files put in place together), out
of memory is caught - a box at Save and Run the level, a status line at the ground tools, File > Map
size's error box - and the editor stays open with the edits. Measured on the same machine and
build as above: the 6144 x 4608 round (ground strokes, track, a factory, Save as,
Load, Save as, Run the level and back) that crashed at Save (`EXCEPTION!`, 1262 MB) passes and peaks
at 708 MB (the test build with the bound lifted); the 4096 x 4096 meadow with 161 ground strokes,
track, buildings and trains (the stress pass above, three strokes a view) peaked at 1304 MB private
and 1705 MB virtual with the unchanged build, which survived it this time, and at 742 / 1132 MB now.
On File > New's own largest, 4096 x 3072, the same 161-stroke stress peaked
at 1116 / 1480 MB with the unchanged build and at 663 / 1030 MB now. Out of memory forced at every
guarded place (a test build's `LOCOFIX_FAIL`) the editor stayed open, said so, left the old pair on disk
and no temporary file, and the next attempt worked. A save that fails for another reason (a file in use
or read-only) is said in a box too.

Repeated rounds do not add up (measured 2026-12-22 in the rig on a player's 4096 x 3072 map with
958 objects, 30 rounds each, a test build that logged the process's memory at every step). Save alone
stayed at 558 MB private and 877 - 894 MB of the 2 GB address space; Run the level and back at 409 / 748
MB; zooming out to the whole map and in again at 1074 - 1143 MB used out, with no trend; a mine placed,
Save, Run, back and a zoom out each round, flat at 1100 - 1200 MB out. With three Paint strokes a round
the process grew 4.6 MB a round, which is the history's own growth (4.5 MB a round, counted by the
same build) - it stops at the history's cap (`HISTORY_BYTES`, 256 MB, or 500 steps). What holds the
peak: the zoomed-out view (its pictures in memory, about 220 MB, and on the graphics card, about 226
MB, made at the first zoom out and kept), the ground tools' copies of the picture (242 MB while the
ground is edited, 72 MB after a load until the next stroke) and the history. At round 30 the zoomed-out
view stood at 1264 MB used with 530 MB the largest free block; the history kept over Run the level
shares its strokes' pictures (`shared_ptr`), so it is not held twice.

**The save test build.** Compiled with the define `LOCOFIX_SAVE_TEST=1` (MSVC reads extra options from
the `CL` environment variable, e.g. `CL=-DLOCOFIX_SAVE_TEST=1` and `build_locofix.build(out_dir=...)`;
`build.py` and `release.py` never set it) LocoFix keeps the old whole-file reader and writer
(`read_ground_whole`, `ground_vid_whole`) and logs `editor: THE SAVE TEST BUILD` at the start. It
reads `LOCOFIX_VID_COMPARE=1` (every image written is built the old way too and compared byte for
byte, every picture read is read the old way too - `vid check:` lines), `LOCOFIX_FAIL=<place>[:<n>],...`
(the n-th pass of a place fails as an allocation does: prepare, read, stroke, begin (a stroke's copy of the picture), import (the ground import's own), save, write, map, commit -
the map's rename after the picture's -, keep, resize, new) and `LOCOFIX_NO_BOUND=1` (the area bound
lifted), and `c40090` reads and writes every `maps\*\*.vid` both ways. Checked with it: painted rounds
(ground height, paint, water) at 1024 x 768, 2048 x 1536, 3072 x 2304 and 4096 x 3072, File > New's
meadow and empty map, Map size grown and cropped, the 20 campaign grounds and images that v0.2.9 itself
painted and resized - every picture read the same both ways, every image written byte for byte
the old one, and every image of the editor's layout (File > New's, a painted one, v0.2.9's own) written
again from its picture is its file, byte for byte (the campaign's grounds have the authors' layout).

The bound (`map_area_band`, `LARGE_W` / `LIMIT_W` in `editor_newmap.cpp`): File > New and a growing
File > Map size make at most **4096 x 3072 as a whole** (12.6 million pixels; a side stays 512 - 4096
in steps of 256), and the dialogs' note line says so; a loaded map whose picture is over it (made
elsewhere, or a 4096 x 4096 meadow of v0.2.9) gets `MsgMapTooBig` when it is loaded and its ground
tools refuse (`MsgGroundTooBig`, before the picture is read), while objects, track, Save and Run the
level work, and File > Map size crops it; a picture over 3072 x 2304 gets `MsgMapLarge`. The bands
are counted on the picture's size (its HEAD), not the map's: a map made bigger than its picture by
`map_tool.py` (the template's 1024 x 768 ground in the middle of black) paints like a small one. A
map's track should still stay within 7500 px (the crossing grid).

**The map's frame.** The camera of a held level goes 300 px past the map (times the editor's interface
size, editor-ui.md), where nothing is drawn;
the outside gets a dim 32 px grid and the map's edge a frame, so an empty map stands out - the track
out there stays visible between the lines. The ground stands its level over the frame ("A new map": a point x, y at
level z is drawn at x, y - z), so the map's first rows are drawn over the top line, out of sight in play, and at the
bottom the picture shows, between the last row's ground and the frame, ground that lies past the GRID's last row - as
many rows as the ground there stands high (70 px on a new map, up to 400).

*The rows past the GRID's last* (editor_edit.cpp, the section of that name). The editor keeps 51 rows of cells past the
map's last row (`past_rows::ROWS`, ground_rows.h: ground at 400 in the 51st row is drawn under the frame, so no row
further on is ever seen), each cell with its own height, and every part of it that deals with the ground addresses them
as any cell: `ground_cell` / `set_ground_cell` take a row up to `ground_rows() - 1`, `in_grid` is true for them,
`ground_rows_grid()` hands the GRID with those rows under it to the picture's functions (editor_ground.cpp: the relief,
its walk `each_seen` and so REPAIR MAP, Check the track's count, the Paint tool's light, the land), and `ground_z` - the
height objects, the cursor and the brush's outline stand on - reads a cell there as the engine's GetGroundZ reads one,
its own level. `cursor_cell` gives the cell the cursor shows, so Ground height in every mode (raise and lower, FLATTEN and
Alt+click, SMOOTH, RAMP, ROUGH), REPAIR MAP, the Water tool (digging, its shore, the right button), the readout of the level,
the brush's cells, the contours (to the frame; a cell whose ground is drawn under the frame has none) and a building's
footprint (`flatten_under`) work there as in the middle of the map, and undo and redo take those cells as any
(`GridChange` through `set_ground_cell`). Paint and the gravel bed change the picture alone, as anywhere; Copy, paste and
the mirror carry objects, not ground. The engine's GRID stays the map's: its writer `World_SetGroundZ` leaves a point off
the map as it is, and nothing in play reads these rows - the played picture is the map's picture, drawn with them, with
its depth. An object stands in the editor on their ground and is saved at that z; in play it keeps it while it stands,
but what asks the ground there in play - a unit moving past the last row, a shot landing there, one of the VIDs the
engine puts on the ground when it is made (flag 0x200) - reads the memory after the GRID's block (the engine allocates
exactly its width x height cells and GetGroundZ checks no bounds, BUGS.md); play differs from the editor there.

One rule gives a map its rows past the last one:
1. what its `<map>.band` says (formats.md "Map files");
2. without the file, what its picture shows there (`ground_band_given`): each column's rows from the frame up give the
   points they show (a pixel of depth 1026 + 8z in screen row r shows the point at y = r + z), and a cell's middle
   between two of them at most 16 px apart takes their level there;
3. a cell the picture shows nothing of - hidden behind higher ground, or under the picture's last row - and every cell of
   a map whose picture cannot be read (`ground_band_unseen`): the level of the nearest cell shown above it in its column,
   the last GRID row's when none is. Nothing is smoothed or taken from other columns.

The picture read is the one in memory once the ground was read in the session (the one a save writes), else the image
file as loaded, so the rule gives the same rows at a save and at the next load: the file is written after a save only
when the rows differ from the ones the rule's steps 2 and 3 give, and deleted when they do not - a map whose rows were
never changed has none, and opened and saved it writes what it wrote before; a new map is flat (its picture shows its
level to the frame, and each row past it is that level). A map's own file is read when it is loaded (`edit_band_read`,
first of all); one of another GRID (the map changed since by an older LocoFix, which neither reads nor writes it, or
another map's), cut short, damaged or holding heights out of 0-400 is said in LocoFix.log and left out, and the map takes
the rows its picture gives. Run the level keeps them in memory over the run (`edit_keep_history`); the exchange's
package, the mods' zips (`mods_zips`), a rename (the map saved anew in its new folder) and Delete the map take the file
with every other `<map>.*`.

On ChokePoint's and thecliff's files (a model in Python): their pictures show 1,797 and 1,824 of the 13,056 cells past
the last row; none is hidden behind higher ground, the rest lie under the picture's last row and show only once raised.
With the strip raised evenly by 40 or by 150 levels, the ground of those cells steps by more than 4 levels from one
column to the next at 0 px on ChokePoint and at 1.7 % and 1.4 % of its pixels on thecliff (0.3 % on the cells its picture
shows): its last GRID row goes from cell to cell by up to tens of levels, and each column's goes on straight down. The
earlier rule (2026-12-11 to 2026-12-16), a taper from the last row to its neighbours' common level, gave 0.03 % on
ChokePoint and 0.3 % and 0.1 % on thecliff, and 25,057 px of ChokePoint's strip off its picture at the load against
17,948 now (all of them in its lake's tile squares).

Map size carries the rows (`resize_map_file`): grown, the rows past the old edge become the new GRID's rows where they
now lie inside the map and the new rows past it are the old ones further on; cropped, the rows past the new edge are the
old ground there (each new cell the old cell nearest to it, as `set_size` gives the GRID's). Its picture: the old picture
where it lay on the map, cut at the new edge; past it the GRID and the rows past it walked a column at a time as the
relief walks them (`ground_seen`), each pixel at the depth of the first ground point that reaches it, a meadow lit by the
slope there (the sun's light, as the relief's, unless the old picture had the earlier editor's); cropped at the right,
the old picture's last 4 px columns get their depth walked anew (they showed the ground between the last cell and the
next, which the map has no more; their colours stay). The rows are then written to `<map>.band` only where they differ
from the ones the new picture gives. In a model in Python of Map size (a 512 x 384 map at 70 with hills, pits and a
lake's bed across its bottom edge, three seeds), grown and cropped at the bottom, at the right and both ways: 0 px more
than 1.5 levels off a full redraw of the new map, the rows past the new edge the old ground. `<map>.lakes` is carried
over (`read_lakes`, `write_lakes`) when it is the old map's (its hashes those of the map as saved just before; else it
is left as it is and the load says it does not match): its pixels moved with the old picture, those past the new
picture dropped; its cells those of the new GRID and rows whose level before the lakes differs from the one they have;
and where a lake reaches past the old picture, the new picture shows its bed in the colours of the ground before it and
the file gets that ground's depth there, so the eraser gives it back as anywhere (in a model of the eraser, a lake across
the bottom edge, grown by 256 px, loaded and taken away: 0 px off).

The depth's repair at a load (`edit_repair_depth`) weighs the picture against the GRID's own rows only and leaves every
pixel that shows a point past the last row's middle: a pixel that shows the GRID shows the same point with and without
the rows past it (0 of 3,009,332 and 4,073,754 px otherwise on ChokePoint's and thecliff's files), so a map only opened
is repaired where its GRID says so and nowhere else. A picture whose strip shows other ground than its rows - drawn by
an older version, or a picture's own relief (thecliff's bottom: its depth jumps from row to row, the square of 700,2047
agrees with its ground at 68 %) - is counted by Check the track and put right by REPAIR MAP where the picture's source
allows.

In the relief's model in Python (two dimensions: the cursor, the brush's cells and the frames' changed rows as the editor
makes them, the relief's windows on the GRID with the rows under it; tools/ground_fuzz.py for the checks): raise, lower,
FLATTEN and ROUGH waved along the old edge with a hard size-2 brush and dragged across it with a soft size-6 one, on new
maps at 70 and at 200 - 0 px off a full redraw of the final ground and 0 counted by Check the track in each of the 30
strokes; a drag across the old edge draws as many columns a frame as the same drag in the middle. The file's reader and
writer: `tools/test_ground_rows.py` (written and read back; cut short at 0, 7, 8, 23, 24, 25 and 13,079 of its 13,080
bytes, a byte too many, another GRID, another width, another magic, rows 0 or 52, heights -1, 401 and -32768 - all not
read; the Python reader of ground_fuzz.py on the file the C++ writes; the rule's steps 2 and 3 on a flat map, a map
without a picture and cells hidden behind a ridge).

The top edge: the tools work on the frame only (`on_frame`), so the ground of the map's first rows, drawn over the top line,
is reached by a brush from below and not under the cursor, and the picture has no rows over the map's first (ground raised
there is cut at the frame; a point before the first row is drawn from the picture's rows mirrored at its edge, unlit) - as
before; read in the code, nothing else found there.

The tools of the ground and the liquids keep to one rule at the edges (`on_frame`, `frame_tile_rows`, `keep_on_frame`;
2026-12-10, the maintainer and paulevs's reports): a dab, click or drag of Ground height, Paint or Water off the frame
does nothing (over the top line too); a liquid's tiles and a sheet's go into the squares past the map whose drawn part is
over the frame (as a rising sheet's did, `flood_rows`). A region (the Region tool's rectangle, a Water stroke's
splash region, a sheet's) and a liquid's effect marks stand on the frame, and a drag that ends off it puts them
back on its edge. The liquids' tiles are shown past the frame like every other object out there: a tile is a
128 px square drawn wherever the picture under it is lower than its level, and past the picture there is none. From
2026-12-10 to 2026-12-16 those parts were painted black after the scene, which cut the rails, embankments and
buildings past the frame too (changes.md 343); in a played map the view stops at the map's edges.
An empty Water stroke no longer takes another kind's splash region of the same splashes (a light water stroke
begun in a swamp sheet took its rain region). Such tiles keep a region only where they lie under it: a region over
the whole map (flag 8) for any of them, the Water tool's own over its rectangle - a dark water sheet laid with the
Region tool far away at about a swamp's level kept the region of a swamp drawn and taken away there (the random
series' seed 9, its `reverse` check: one object left over, 2026-12-11). What the tools left past the frame before the rule is tidied when
the map is loaded and when it is saved (`tidy_map_edges`, one step of the history): a liquid's effect mark standing off the frame goes (the
played game never showed it), a liquid's splash region reaching past it is cut to it, its part on the map as it was;
one wholly off the frame and every other region stay (a script may name them). None of the campaign's l09, l11, l12,
l13, l17 has a liquid's mark off the frame. Checked in the test rig on 2026-12-10 (a 1024 x 768 map at 70 with a whole-map
swamp at 65; the same steps before and after): over the top line Paint 481 x 31 px, Ground height 5 cells, Water
454 cells, 4 tiles and 7 effect marks before - nothing after; a region dragged across the bottom line stood at
750,840 on a 768 map before, inside after; effect marks and regions off the frame 8 before, 0 after; the map
saved, loaded and saved again the same bytes.

**The armies' colours.** The colours of the armies are not in `objects.res`: the mission script sets
them when the level starts (`SetArmyGamma()` of `maps\script\setarmygamma.lgc`, called by
`InitDefault`: `SetVid(nvid, VID_GAMMA + army, ...)` for the units, the buildings' flags - VID 175 and
770-774 - and the state bar's icons). A held level runs no script, so every army looked the same;
the editor sets the same gammas when it holds a level (`SetVidData` 18-21: `Gamma_FromScriptInt`,
then the VID's `SetGamma`, vtable slot 7; the state bar's icons, VID 455, and the editor's own, 939, get
the script's `menu_gamma` - 0x1FF351 for the first, the one `Graphics_DrawVid`'s army-0 objects draw
with, lights them green as the game's state bar shows them; they were drawn untinted, white and grey). The
buildings' flags are their linked objects (`Object_CreateLinked` at construction: the fort and the
mine link VID 175, the factory and the repair point a light that links it), so they follow the army:
green for ours, red for the enemy, yellow for the neutrals, black for the pirates (checked with the
sandbox's factory, A three times). The status line names the army ("army 1 (enemy)"). A mission whose player takes
another side's colour (Mission settings "Player's side", editor-mission.md "The player's side") is held in its
colours: army 0 and the army whose colour it takes (1 red, 2 yellow, 3 black) take each other's for the units,
the sharers 61, 64 and 307 and the flags (VID 95's army 3 shows army 2's, as the script has it), at once when
the setting changes and when such a map is loaded; the icons keep the game's look (the build choice green as
the normal look, since `setarmygamma.lgc.patch`). The gammas are converted as
`Gamma_FromScriptInt` converts them, its masks included (0x7f, 0x7f80, 0x7f8000, 0xff800000: a higher byte
takes bit 7 of the byte below), so the held colours are the script's to the bit - the editor's own
conversion had red one step weaker (0x2e for 0xe83917's 0x2f).

**The colour of a kind** (`editor_vid_colour.cpp`; paulevs's suggestion "VID colorisation in Editor",
2026-12-10). The object's panel row KIND'S COLOUR gives a kind (a VID) a colour on this map, every army the
same. It is the engine's gamma of a picture, the one the armies' colours use: per channel out = c x (256 -
darken) / 256 + brighten, given by the script as `SetVidData(nvid, VID_GAMMA + army, 0xAARRGGBB)` (a byte below
0x80 darkens by byte x 2, from 0x80 up it brightens by (255 - byte) x 2), so nothing new runs in a match: the
mission script sets it when the level starts, as `setarmygamma.lgc` does for the units. The editor paints the
held level at once with the same call the script ends in (`SetVidData` 18-21: the VID's `SetGamma`, vtable slot
7, for armies 0-3), which also repaints the VIDs sharing its picture (the ring at Vid+0x408); the row names them
(ALSO CHANGES). The ready colours are worked out from the kind's own picture: the average of its palette's colours
weighted by how many pixels use them (every (frames / 16)-th frame sampled - all of up to 31, else 16 to 24; the
palette is 32-bit BGRA or 16-bit, decoded with the engine's masks), then a gamma per channel that brings that average
to DARK STONE 5A5C64, ASH 8E8E8A, SAND C8A878, RUST 8C4A2C or MOSS 5E6E3E - a fixed gamma for all kinds made the
bright ones grey and the dark ones black (compared in the rig). OWN... steps a channel by 4 levels, with Shift by one
(Shift is the finer step in every panel: the maintainer, 2026-12-22), and a click on its value types one (changes.md
589; until then 16
levels a click and nothing typed, so a level between two steps - +56 from +72 - could not be had: now two clicks). The value is what the engine does to the channel on a scale of 256, twice the level: +N adds N,
-N darkens by N/256 (the script's byte: 255 - level above 0, -level below), -254 .. +254; until 589 a darker
channel showed the share it keeps ("72 %"). An odd number typed is taken as the even one below it, toward 0, and
the status line says so. The Track tool's COLOUR row has the same - / + but no typed value. GAME'S takes the kind's
lines out of the script. A kind is saved in the editor's main block, after the armies' colours, as four
`SetVidData` calls; a mod's kind by its name (`N/*mod:name*/`, the number given when the game opens the script)
inside `if( N/*mod:name*/>=0 )`, so a missing mod costs nothing, and the editor writes such a line back as it
read it. Lines of the author's own outside the block are left as they are and only noted. A map whose script
the editor does not write (a campaign's mission, the author's own script) shows the row without its choices.
A kind wearing the armies' colours (a ring member with an army gamma the map did not give: units, cars, flags,
the sharers 61, 64, 307) gets a note instead, as a colour for every army would undo the sides. The held level
is shown in the light of its time of day ("The time of day" below; until 2026-12-16 the row SEEN AT showed it
only while the panel was open). Measured in the rig: a kind's four palettes repaint in 0.03 ms, the whole
level's light in about 3 ms. Undo is one step of the history; the next map loaded starts from the game's colours
(the originals are kept per VID and put back). The Track tool's COLOUR (`editor_edit.cpp` `rail_colour_groups`,
the maintainer's wish of 2026-12-16) is these rows for the rail kind chosen in its RAIL group - the same choices
and acts, one setting per kind, so the two places always agree -, the first row's colours as swatches (each
choice carries the colour it gives the kind by day: `KindColourChoice::swatch`, the picture's average for
GAME'S, the target for the ready ones) named in the tip above them, the current one framed as the chosen rail
kind is; OWN... opens the channels' rows as groups of their own, which wrap as the row's groups do. The RAIL
pictures are drawn in their kind's colour: the atlas's frame through `Graphics_DrawVid` with the kind's shift as
its stand-in object's own (`army_colours.cpp` `draw_vid_shift`: `Object_SetGamma` 0x448a20, the extra freed by
the stand-in's destructor; `SpriteVid_Draw` paints a picture of VID flag 0x800 from its original palette with
that shift alone, 0x451238-0x45127b - so the icon shows the colour by day, as the interface takes no light).
The night. The engine paints an army's palette with the army's shift and the map's light added byte by byte
(`Gamma_AddSaturated`, paddusb, in `SpriteVid_SetGamma`), so a darkening sums with the night's (the template's
GAMMA3 0x715131: red -226, green -162, blue -98): a white dome brought to a dark stone (green -130) lost all its
green at night and kept some blue - navy (the maintainer, 2026-12-10). Only darkening the ready colours could not
help; it is the sum. So the block's values carry a mark in the script value's fourth byte (`KIND_COLOUR_MARK`,
0x4B......: `SetVidData(149, VID_GAMMA, 0x4B3B26FB)`), and `army_colours.cpp` gives the engine, for a marked shift
only, the kind's darkening and brightening times (256 - the light's darkening) / 256 per channel: added to the
light that is out = light(kind(c)), the light laid over the colour, as over the game's own (a dark stone at night
is the night's grey). The VID keeps the shift it was given, so every change of the light - the times of day, the
rain, the editor's time of day, all through `Graphics::SetGamma` - paints it again from that. The fourth byte is
never read by the painting (`SpriteVid_ApplyGamma`, `SpriteVid32_ApplyGamma`, `Color_ApplyGamma`: three
channels), so a game without the mark paints such a map as before, the light added; the armies' colours and an
author's own `SetVidData` lines have no mark and are painted to the bit as before. A block written before the mark
is read the same and written marked at the next save; in the editor it shows marked from the load on.
The decals in play (changes.md 461). A decal (class 8) is painted into the ground's picture as it is made -
`Class8`'s constructor calls `GroundVid_BakeObject` of VID 1024, which draws its frame with the palette of that moment
(`SpriteVid_DrawIntoTile`) - while `Level_Load` reads the map's SPR records, and the script is loaded after them, so
the block's lines came too late for the decals: from the main menu, a players' campaign, Play the map or a match they
were in the ground in the game's colours, while the editor, which loads decals as objects (class 0, editor-objects.md),
showed them coloured in its quick test too. Outside editor mode, as a level loads (`frame_limit.cpp`
LevelLoad_measured), `kind_colour_level_loading` reads the lines of the map's script's main block (`<map>.lgc`, the name
`Level_Load` gives `Script_Load`; a mod's kind by its name, none without the mod) and, after the release of the level
before (`level_types.cpp`, once the types are back as objects.res made them), `kind_colour_level_released` gives the
decal kinds among them each line's value for its army through the type's `SetGamma`, as `SetVidData` does - from the
map's own files, the same on every machine, palettes only. Other kinds and an author's own lines outside the block
are left to the script as before; the next release puts the decals' colours back like any change of a level's.
Reading the lines (changes.md 487). The editor's `kind_colour_load` and the level-load reader take their calls from
one reader written by hand, `colour_calls` (and `light_define` for `#define GAMMA1-4`): a script is anyone's text, so
every number is checked against its type (a kind's up to 2^31 - 1, an army 0-3, a value 32 bits; 0x hex, 0 octal or
decimal, as `stoul`'s base 0 took them before) and nothing recursive runs over a line. A call that names `VID_GAMMA`
but cannot be read - a number too big, junk, fields missing, a kind this game does not have - is left out with one
line in the log (`kind colour: <script> line <n> skipped (<why>): <the line>`); the line's good calls are kept. Left
out of the block, it is not written at the next save. A GAMMA define the editor cannot read keeps daynight.lgc's
value in the editor's light; its text is the map's setting, written back as read.

**The time of day** (`editor_vid_colour.cpp` "the held level's light", `editor_edit.cpp` "the time of day"; the
maintainer's wish of 2026-12-16: "the time should be clicked with buttons in a more visible place and stay as chosen
in the settings: choose night and the map in the editor is to show in the night"). The held level is always shown in
the light of one time of day: Mission settings' TIME OF DAY (`Mission::daytime`, the script's `START_DAYNIGHT`), with
the script's own `GAMMA1-4` (read with the colours, `kind_colour_load`; a script without them gets `daynight.lgc`'s
`#ifndef` values 0, 0x272727, 0x505050, 0x272727 - until now the template's were taken; every mission and the
template define theirs), converted as the script's `SetGamma` 140 converts them and set with `Graphics::SetGamma`
(0x4101d0) - what `daynight.lgc` does a quarter of a second after a level starts. The light follows the setting
whenever it changes (`kind_light_follow`: after a load, a new map and the way back from Run the level -
`kind_colour_held` -, a change on the WORLD page or at the top right, undo and redo, and each held frame in case
anything else changed it). Four buttons choose it where they are always seen while a level is held: a plate under
the music player at the top right (in its place when the game has no music), right-aligned as it is, the music
player's plate (VID 946) cut to its width, DAY / EVENING / NIGHT / MORNING in Mission settings' own words
(`TimeDay` ... in capitals), each after a 9 px square of a light sand colour (0xC8C0A8) as that light shows it, the
time shown lit and underlined. Chosen there rather than in the bar's upper row (the strip and its sockets, full) or
the rows above the bar (they belong to the tool, and grow with it): at the top right nothing else stands under the
player, the status lines wrap before the plate (`status_room`) and nothing on the map under it is placed or picked
(`on_options`). The plate is at most 336 px wide (English, in brackets: 30 characters of 8 px, four squares; Polish
28, Hungarian 29, German 27, Russian 25, Czech 23) - a third of 1024 px; on a view narrower than twice that (1024 px
with the interface at x2: 512) the squares are left out and it is 288 px. A click is the WORLD page's own change (`mission_set_daytime`
in `editor_mission_panel.cpp`: the same checks, one step of the history, the map not saved); the plate and the page
show the same value. On a map whose script the editor does not write (`can_save`: a campaign's mission, the author's
own script) the buttons only show that light (`kind_light_choose`: kept until another map is loaded or the mission's
time changes), nothing of the map changes, and the tip and the message say so.
What the light reaches: Graphics' gamma (+0xba0), with which `Graphics::SetGamma` paints every VID's palettes again
(slot 7, army 4), and the ground's tiles, which `GroundVid_Draw` draws with it as their tint (the textures are never
changed). Pictures drawn in their own colours (VID flag 0x800, `P_Gamma`: every row of the classes B_Frame and B_Text
and of type U_Menu in objects.res - the bar, its icons, the fonts, the editor's atlases 939, 944, 948, 958 and their
bigger copies, the minimap's frame; checked over the 804 rows of an assembled objects.res) and class 8 take none, so the interface looks the same in every light; the minimap's dots are fixed colours; the armies'
colours and the kinds' are painted again with the light (`army_colours.cpp`), and by DAY are as before. What is saved:
`Level_Save` writes the field into the map's GRPH (`Graphics_WriteMapSettings`) - the one place the light could reach
a saved map. OBJ is copied from the map's own file (editor.md "Saving"), the ground's picture is written from its
textures, a baked shadow is the picture darkened by the objects' strips (`shadow_bake.cpp`, no palette read), the
relief reads the picture's original, the kinds' averages read the original palettes, and the engine's only bake of a
palette into the ground (`GroundVid_BakeObject`, `SpriteVid_DrawIntoTile`, which does take the lit palette) is for
class 8 in play - the editor loads the decals as class 0 (editor-objects.md). So the map's own light, as the load read
it from GRPH (`Graphics_ReadMapSettings` stores it even when it equals the light shown before), is kept when the level
is held and put back for every write (`editor.cpp` `write_map_files`: `kind_light_own` before `Level_Save`, the time's
light again after it, whichever way the write ends), and a map nobody changed is written byte for byte as it was.
Nothing of this runs in play: a level that runs sets its own light from its script. Seen in the test rig
(changes.md 346).

**The time of day's looks** (`light_looks.cpp`, changes.md 495; the maintainer, 2026-12-22: "it can be fixed, it makes
sense", and "the objects already standing must follow when the time of day changes - a standing rule for things like the
lamp"). In play a script swaps some kinds for others by the light: `daynight.lgc`'s `ChangeFonarState` puts the lit
street lamp 158 (its own colours, its light 583 linked) for every lamp 157 when the light's strength reaches 10000, and
157 back below it, and at the start every lamp 151 becomes 157 or 158 by the same test. The strength is the script's
`GetGammaIntensive(GetGamma())`: the squares of the light's three channel bytes added, a darkening byte (below 0x80)
counted plus, a brightening one minus - the template's evening 0x0000253F is 5338 (unlit), its night 0x00715131 21731
(lit), `daynight.lgc`'s own 0x272727 4563 and 0x505050 19200. The held level runs no script, so until now the editor
showed every lamp unlit at night. Now the editor draws such a kind as play shows it at the time of day shown - by drawing
only. One table, "kind A looks like kind B when the strength `op` N", is read at each level the editor holds from the
scripts themselves: every `if (GetGammaIntensive(GetGamma()) op N)` and its `else` (the test turned round), each
`ReplaceUnit(a, b)` of its branch a row (`light looks:` in LocoFix.log lists them). Read: `maps\script\daynight.lgc` when
the map's script includes the game's day and night (`header.lgc`, as every map the editor writes and every mission do; a
map whose script is the author's own without it shows its lamps as they stand, and the log says so), the map's own
script, and every mod's scripts as the game prepared them (`mods\.merged\scripts\<id>\`). Over the 20 missions, the
shipped maps and the example mods only `daynight.lgc` swaps by the light: 158 -> 157 below 10000, 157 -> 158 and
151 -> 158 at it or above, 151 -> 157 below; every other `ReplaceUnit` is a mission's event (l04's and l18's corkscrews
142 -> 147, the crusher drums 143 -> 139, the template's and wholes.lgc's 142 -> 147), and `night-lamps` swaps by
`SetDayNightGamma_mode` (the time's index), which is not this table's - the editor shows its lamps unlit at every time,
as before. An argument is read as a number, or as a name the same file sets to one (`#define NAME 158`, `NAME = 158;`,
`NAME = GetModVid("lamp_lit");` - a mod's own name, which the game's preparation makes `<id>:lamp_lit`); a ReplaceUnit in
such a branch whose arguments are none of these is left out and named in the log ("... not read"), and the editor draws
those objects as they stand.
How it is drawn: `World_DrawLayer`'s call of an object's `Draw` (0x41fb34) is made by LocoFix, the object's VID pointer
(+0x1c) set to the look's for that call alone and put back after it, so the map, a save, the history, Run the level's
copy, copy and paste, the panel and the status line see the object's own kind - a lamp placed at night is VID 157 in the
saved map, which is then byte for byte the same as the editor's before this (but the objects' ids, which are addresses of
memory, as in any two runs). The test is made at every draw from the light shown at that moment (`kind_light_value`),
nothing is kept per object, so whatever changes the time of day - the plate at the top right, Mission settings, a map
loaded, undo and redo of the change - shows in the next frame. A look is taken only when the two kinds are drawn the same
way (the same class and as many frames: 151, 157 and 158 are one picture, `vid\151.vid`); otherwise the object is drawn
as it is. What the look links and the kind does not (158's light 583) is drawn at the object's place with layer 8, the
lights' layer (Graphics_DrawScene's call of it, 0x40f57d), so it brightens the ground and what stands in front of it as
the light object of a lamp in play does. The placing preview draws the kind placed in the same look. What stays the
object's own: its box and so the selection frame and what a click hits (the lamps' pictures are one, so they are the same
there), the minimap's dot (fixed colours by kind and army), the palette's icon (an interface picture in its own colours,
the same at every time, as every kind's). Not in play nor while the level runs: there the script swaps the objects
themselves. With rain on, play takes the rain's light (`RAIN_GAMMA1-4`); the editor shows the time's light without rain,
and so its lamps.

**On the track** (`editor_edit.cpp`, the section of the same name). The authors put these on the
track (measured over the 20 missions): every factory (VID 102) at the dead end of a straight spur,
turned the way out along it (the nearest rail 1-38 px away), every repair point (104) on a straight
leg, turned along it like a gate, a post (152) 15-58 px beside the track (median 31), facing the
trains it is for, a money crate (169, army 3; `F169_8` gives the player 100 when a unit of
theirs takes it) on the track (1-46 px from a rail, median 17). Placing them snaps there - the
preview shows where -; farther than their reach, or with Shift, they stay where the cursor is (above:
"Placing over objects, the track as a help") - only a mine needs its rail point. (The missions'
blockers - the buffer stop, 150, "Blocker" of the palette's Railway group - stand at dead ends, all 99
within 16 px of a rail point with one link; the editor snapped one there too, but it could not be
turned and stood over the rail, so since v0.2.2 it is placed, dragged and turned freely, issue #3.)

| Object | Where it goes | With it |
|---|---|---|
| factory | the dead end (a rail point with one link) nearest to the cursor within 150 px, 22 px inside along the spur (the sandbox and l05), turned the way out (multiples of 32) | its exit push line as the missions have them: from the dead end along the spur, 140 px (they are 100-175), push_flag 1 - built cars appear in the factory and are pushed clear - with its post |
| repair point | the point of a straight piece (two links going opposite ways) nearest within 100 px, turned along it the way nearest to the direction chosen (at first the way of its link with the smaller direction: north on a vertical leg, as l05's); R / E turn it round | the push line through its leg, 120 px each side (they are 139-304), push_flag 1, one way in the direction it faces, with its posts |
| post | 24 px beside the track point nearest to the cursor, on the cursor's side of the track (R / E or Ctrl+wheel put the preview on the other side), facing along the track the way that has that side on the right of its trains - its side follows from its way (184 of the missions' 188 posts stand so, 12-40 px from the track, median 23); the status line names its trains ("for the trains going left"); R / E, Ctrl+wheel or the panel's FOR TRAINS turn a post beside a track round and put it across the track, as far from it as it stood (the track a post is beside is the one its trains pass on their right: the rail point nearest to 24 px on the post's other side - at a junction other track is as near), a post with no track within 70 px turns a step of its 8 directions | its own line at once, as the missions' posts have theirs (measured: each of the 188 posts against the nearest end of its script's lines): a line ending at the post's rail point - a red post's coming from behind it (107 of the 124 red posts; 85 with push_flag 1), so the trains it faces would enter it at its end against it and stop at the post; a green post's coming from the trains it faces (29 of the 61 green ones; 26 more at the begin of a line going on), so they run along it, pushed, and leave it at the post. The editor's are 70 px long with push_flag 1 (the red post's then pushes the trains of the other way toward it, as the missions' do). A pair at an entry - green facing the edge for the trains coming in, red facing in for those going out - owns one line from past the edge to the pair: the missions' entry (l02: `SetPushLine(-107,1203,54,1465,1)` with its pair at 54,1465). A line is a post's own by that shape alone, of any length (`owns`), so a loaded map's posts keep theirs, a pair shares one and the line of S or the Arrivals panel's entry belongs to its posts; never a factory's or repair point's line. None for a post that owns one already or stands within 40 px of an end of a line no post owns (a building's, the script's). Turning the post round, T or moving it makes its line again (a line another post owns too stays, the post gets one beside it); deleting the post deletes its line unless another post owns it (one step of the history each); L / Shift+L give a selected post its line green / red, the panel's LINE row says what the line does - STOPS THEM (red) or LETS THEM IN (green), the trains of its FOR TRAINS row - or NONE; the preview draws the line it will get. A post's line is drawn where it acts: a green post's line green (the way its trains are let in); a red post's not where the engine's line lies (behind it) but in front of it, where its trains come from and stop - red, from 35 px toward them to the post, the arrowhead and a red stop bar at the post; a pair's line green (the way in) with the red post's red mark in front of the pair (none goes back out); the status line says it in words ("the red semaphore's at 443,1399: the trains going right stop there (514,1299 -> 443,1299)"). A factory's or repair point's line keeps its flag's colour. Checked in play (`SANDBOX_DRIVE_TEST` on a copy of the sandbox): a red post on the main line for the trains going right, `SetPushLine(443,1299,301,1299,1)` - the reinforcement coming east onto that piece stopped at 387,1366 and stayed; the same post green, `SetPushLine(159,1299,301,1299,1)` - it went on east and reached its points; a pair at 194 (green south for the trains going right, red north for those going left) made one line, `SetPushLine(52,1299,194,1299,1)` - the reinforcement from past the west edge passed it east, and sent back west it stopped at 216,1375 and stayed |
| money crate | the rail point nearest within 80 px, 5 px above the point's height (`CRATE_ABOVE_POINT`): 23 of the missions' 42 crates on track stand 5 above their rail point (the others 4, 7 or 9; l05's at 80 over points at 76 and ground at 65-66; l04's four off the track 3-4 below it) - at the ground's height, as before, it sank into the rails, which stand 6-10 above the ground under them. A drag puts it onto the next point the same way; undo and redo keep its height; the status line's height above the ground is its z less the ground (11 on POLIGON's main line). Checked in play on a copy of POLIGON with `SANDBOX_DRIVE_TEST` and a crate placed at 123,1375,81 on the reinforcement's way: money 375 at 6 s against 275 without the crate - the train took it | - |
| fort | the line of the rail link nearest within 60 px (`link_spot`: any link - a straight's, a diagonal's, a curve's chord between its points), where the cursor falls on it, turned along that link to the nearest of its own directions (`along_track`: eight, nDir) the way nearest to the direction chosen - all 20 forts of the missions stand 0-6 px from a link's line, each along it to the nearest of its eight directions (forts of 0 / 128 on north-south links, 64 / 192 on east-west ones, 32 / 160 on the diagonals whose links run at 39 / 167, 96 / 224 on those at 89-90 / 217; measured against the link under each, the maintainer's decision of 2026-11-30 "as the repair point") - R / E turn the one to place round there; a placed fort selected still turns every way by hand (R / E, Ctrl+wheel) and keeps that turn until it is dragged again. Until 2026-11-30 it went onto a straight rail's line only and kept the turn chosen by hand, so over a diagonal track the gate stood across the rails | its guns |
| mining plant (165) | as the fort (eight directions too): 29 of the missions' 30 stand 0-6 px from a rail link's line, turned along it the same way, the nearest of its eight directions within 8 of the link (l14's sixteen in rows on their tracks, l18's on the line through them); `F165_0` takes it as `F162_0` a fort - a train of another army within 75 px. Placed anywhere before | its gun |
| Charybdis | the line of the straight rail nearest within 100 px through its middle - l06's diagonal passes 1 px from it, so what it pulls in comes within the 40 px it eats in | its pieces |
| citadel | over the diagonal rail nearest within 80 px, the rail's line 8 px north of its middle - the three citadels of l04 and l18 stand over the crossing of two diagonal tracks, which cross there, a grate on each southern arm | its pieces and tower |
| crusher | across the straight rail nearest within 60 px, its middle on the rail's line, the drums on both sides - its form (the stands' direction) by the track's way, as `Pirate_Crasher` puts the ten of l04 and l18 | its second stand and drums |
| Scylla | on the diagonal rail nearest within 60 px, the stand on its line, the jaws across it - direction 0 on a track rising to the right, 128 on one falling, as l06's two | its jaws |

Dragging one of them puts it at the place on the track nearest to where it is dropped (with a new
line and posts for a factory or repair point; a fort, a citadel or Charybdis with all that goes with
it); dropped farther than its reach, or with Shift held, it stays where it is dropped (its old line
goes, it gets none) - before, it went back where it was; deleting a factory or a repair point takes its line and posts with it - each one step of the
history. A factory is not turned by hand (its spur turns it); a repair
point turns round on its leg - R / E, or TURN: ROUND in its panel, also while it is being placed -,
and its line is made anew the other way with its posts (a green one at the new way in, a red one at
the far end), one step of the history. (The next lines tell the first two steps of issue #14's fix, of
2026-11-10/11; both were replaced - see "A loaded map's posts" below - and the memory they describe is gone.)
A building's posts are those its line got and those standing within 30
px of where its line's rule puts them when one is dragged or turned round (`note_building_post`,
`g_post_owner`; issue #14): before, only the second kind was found, so a post the player had moved away
stayed when the repair point was turned or the factory dragged along its spur, and the building got new
ones - its lights twice (reproduced on POLIGON: the enemy repair point's lower post dragged 70 px down the
track, the repair point turned - three posts at it in the saved map; now two, and undo brings the moved post
back, a quick test round keeps the posts with it, the factory's moved post goes when it is dragged along
its spur). A post is ONE building's (the review of 2026-11-11: it was put on the list of every building with a
post place within 30 px, and the building's step took it wherever it stood): as the missions' posts, it stands
at the end of one line and faces that line's trains, so a post dragged or turned to within 30 px of a
building's post place becomes that building's (`claim_building_post`, the nearest place's), moved elsewhere it
keeps its building, and a building takes and reuses no post that is another's (`posts_of_others` in
`take_building_lines` and `put_posts`) - checked: the repair point's lower post deleted, the factory's post
dragged to its place, the factory dragged along its spur - before, the factory's step took the post and the
repair point stood without its light; now the post stays, the repair point's. A post given a line of its own (L) is no longer the building's.
A loaded map's posts (issue #14 again, 2026-11-12: the maintainer's maps are loaded from files, and the
fix above held only within a session). The map keeps no mark of whose a post is - nor does the engine
(MAP_RULES 7) -, so after a load the editor found a building's posts only within 30 px of the places the
editor's own rule gives on the editor's own lines. A post the player had moved toward the building and saved
(The Factory: four posts 35-64 px from their places, one factory with two red posts on its spur) and every
post of a mission (its lines are the script's, of the authors' lengths, so its posts stand 60-70 px from the
editor's rule's places) was left where it stood when the building was dragged or turned, and the building got
new ones: measured over a scripted run, The Factory 23 -> 26 semaphores, mission 3 10 -> 15, mission 5 10 -> 12.
The rule now (third review, 2026-11-14) - when the editor is not sure a line or a post is the building's, it
leaves it alone: a leftover the map maker deletes with one click is the mild failure, a hand-made line or post
erased by a building's move must not happen (the tools are permissive). A building's line is only the editor
line equal to the line the editor's own rule makes for it where it stands (`lines_of` / `rule_line_index`:
`building_line`, `same_line` within 2 px); one line is at most one building's (the rule line of two buildings
is the first's by place, 647). Any other line - drawn with the Push line tool, a post's own (L), a mission's of
the authors' length, the building's own after the player turned it with R or laid track on past the factory's
dead end, the neighbour's line a pasted copy stands on - is the map maker's: no turn or deletion of a building
takes or erases it, and a building without its rule line makes a new one at its next move (so after such changes
the old line and its lights stayed as a leftover; since 647 a move takes the building's own line through it with
its lights when the building leaves it, editor-mission.md). A building's posts (`post_owners`) are found only
at that line's places (`line_posts`: red at its end, green at a begin that is joined on): at each place the
nearest post within 90 px (192 of the missions' 196 posts are within 90 px of a line's end) of its colour,
facing the same trains (direction within one step), beside that line's track (its rail point, `post_dot`, on
the line or within 90 px along the track past its ends, `line_reach`) and with no line of its own - at most one
a place; ties go to the line that is no building's, then by coordinates, never by the objects' order. The places
of every other line compete for posts the same way, except a line a post owns (its own, a pair's, S's on a
hand line): both its lights are its - the owner and any post within 30 px of one of its places, of that colour
and facing - so the green at the begin of such a line (S's, the authors' on a mission saved under a new name, a
building's old line that is not its rule line) is never claimed or reused by a building nor moved by S for
another line. A rule line already lying where the building stands (drawn by hand, or turned to match) is its
line and is reused, not copied. S on a building's own line adds a second pair of lights. A building's light the
map maker moves to another building's place becomes that building's. A post that stands as no light the building's line needs - another colour, the other way, a
second one at the same end, one placed or moved elsewhere - is never taken, and a new place reuses a post
within 30 px only when it already stands as that light and is no other building's or line's (`put_posts` with
`as_light`); S and an entry's line reuse the nearest post that has no line of its own and is no building's
light. Nothing is remembered in the session: the map answers the same in a session as after a save and load.
On a map whose lines the editor does not save - a mission opened as it is - a building's placing, move, turn or
deletion makes, takes and erases no line and no post (`give_building_line` and `take_building_lines` check
`mission_managed`, as `give_post_line` does): a save under the same name keeps the script's lines and would
have dropped a new one while keeping its posts. Save the mission under a new name first; its lines then become
the editor's, but they are the authors' (86-304 px), not the editor's rule lines, so the first move of a
building there leaves the authors' line and its lights as a leftover and makes the rule's. Measured: The
Factory's lines are the editor's rule lines, so its buildings' lights go with them (23 throughout a full run,
before 23 -> 26). Earlier versions of this fix guessed the line from its shape and fit (through the middle,
40-90 px out, nearest the dead end, the longest), took a mission's script lines as the buildings' and kept a
session memory of a building's posts; each review found a case where the guess gave a building a line or post
the map maker had made and a move erased it (a 350 px hand line through a repair point, a pasted copy taking
its neighbour's line, a post's L line of a factory without its own line), or where undo, T or L left the memory
wrong. Nothing new is stored with a map, and a map is not changed by being opened. A double saved in a map (The
Factory's second red post on one spur) stays - only one post is the light of a place. Checked in the game: a mission made on the template with the main line, a spur
with a factory at its dead end (line and red post made), a repair point on the main line (line,
green and red posts), a crate on the line and the reinforcement point; played with a test script in
the game folder's copy: the reinforcement, damaged to 60 hp, was pushed through the repair point and
came out at 150, took the crate (money 1975 -> 2075), and the factory's train appeared inside it and
was pushed out to its line's end; `check-track` clean.

**The object's panel, the guns' sockets, the palette** (`editor_edit.cpp`, `editor_panel.cpp`). The
right button on an object in the Select tool opens its panel beside it - drawn in the game's style,
not a Windows menu: rows of the factory panel's strip (VID 497, 41 px), the label in the menu font
(VID 2) and the choices in the lit font (VID 7), the current one underlined; a click on a choice
applies it as one step of the history, the right button elsewhere closes it. Its rows: the army
(ours, enemy, neutral, pirates), turn left / right, for a semaphore the trains it is for (FOR
TRAINS: the way they go, the other way turns it round), its colour and what its own line does (STOPS THEM / LETS THEM IN, or NONE;
L / Shift+L), a row for each socket of a fort, a mining plant or a citadel
(empty, a tower with a cannon 110, a missile tower 115; the citadel's the pirates' tower 117), and
delete. An object whose picture moves - its animation more than one frame, a VID that does not move,
not a unit, building, car, rail or region, no other command in its stack: the windmill 173, the wind pump
172, the oil pump 630, the gears 834 and 835, the fountains, the flags, the conveyor 166, the mine crane
167, the generators' circles and bubbles, 34 of the palette - has FROZEN: NO / YES after HEIGHT (GitHub
issue #21, idea 4; `can_freeze`, `set_frozen`): YES holds it on the frame it shows, and FRAME: - n OF m +
steps the frame round, each one step of the history, kept by copy, paste and undo (`State.frozen`), the
held frame shown again after a turn (`set_direction`); in the game it stands still too, and a frozen object
that is shot to pieces still plays its death (engine.md "Frozen animations"). A neutral object (army 2) and a pirate one (army 3) have a row IN A FIGHT, which says what
it does by the rules of the map (MAP_RULES.md 6c, `faction_rows`). On a map of the editor (its
settings have `FACTIONS 1`, LocoFix fix 33): a neutral one ONLY WHOEVER ATTACKS IT and, armed (a gun,
a fort's guns, a train with a turret), IT FIRES: WHEN ATTACKED or NEVER - its behave's bit 1,
`BEH_AGGRESSIVE`, set or cleared on its armed members, a step of the history (the editor's object
state has the behave); a pirate one AGAINST ALL SIDES (a click sets the bit on an armed one that
lacks it). A unit that becomes a neutral's or a pirate's - placed in that army or its army changed -
gets the bit (`faction_behave`). On a campaign map the engine's rules: a neutral one NO ONE FIRES AT
IT (`Object_FindTarget` 0x449ea0 takes a target of any other army but army 2, unless the shooter's
weapon has flag 0x80 or the enemy may hit neutral trains after `SetEnemyCanAttackNeutralTrains`)
and, armed, IT FIRES: AT ALL IN RANGE or NO - with the bit it fires at the player, the enemy and the
pirates alike; the missions' neutrals (civil trains and robots) have the bit clear. Checked in play
under the engine's rules: a neutral missile tower with the bit took a player's train from 320 to 15 hp in
60 s and was not fired at by it, one without the bit left a train beside it at 450. A, R, E, T, L and Del stay as the keys for them. A gun goes exactly into its socket (the
missions' offsets, MAP_RULES.md 6), with the host's army (on a citadel of army 0 the enemy's, as in
the missions) and direction, and follows it. A gun in a socket is part of its host: a click on it
selects the host (`pick`, `host_of`) and the right button opens the host's panel, where each socket
has one row - SOCKET 1, SOCKET 2, numbered on the wall while the panel is open, an empty one framed -
and a click on EMPTY, CANNON or MISSILES puts that gun in at once, underlined. The map keeps no
link between a host and its guns (they are objects of their own; the game's scripts find a fort's
towers by distance, `F162_0`), so the editor finds them by place, and a gun or a piece of a whole
belongs to one host at most (`held_near`): the sockets and slots near it are served nearest first,
so two hosts standing close keep their own guns. Until 2026-11-29 each socket took the first gun
within 10 px of it, so a socket of one host within 10 px of another's gun took that gun as well -
moving, turning, copying or deleting the one carried the other's gun along and left its own behind
on the other (GitHub issue #20.11, "towers can steal other towers' turrets"; a fort squeezed
between two others held both neighbours' guns). Where two hosts'
sockets fall on the very same point, each takes one of the two guns standing there: the one the
editor put on it in this session (placed, set in the panel, pasted; `g_part_host`), and after the
map is loaded again - the map file cannot say which was whose - the earlier host in the level's
order the earlier gun, so a cannon and a missile tower on that point may change hosts. Checked in
the game (sandbox, two forts 100 px apart with a socket of each 6 px from the other's gun, a mining
plant 7 px from a fort's gun, two forts with a socket on the same point and a cannon set in one's
panel): before, dragging, turning, deleting the second fort or the mining plant took the first
one's gun; now each moves, turns, is copied, pasted, deleted, undone and loaded with its own guns;
the 20 missions give every host the same guns and pieces as before (compared by their places:
all 73 guns and the wholes' pieces). The guns are in the palette on their own too (the maintainer's
word of 2026-12-11, asked on the project's Discord): the gun turret 110 and the missile turret 115 in
industry, the pirate missile turret 117 in pirates (`Obj117`: the game names it as 115), army as in
the missions (the enemy's). Placed within 24 px (`GUN_REACH`) of a free socket of a fort, a mining
plant or a citadel - its foot on the map or the socket itself on the screen, as a flag's slot - a gun
goes into that socket as the panel's row would put it (`Placed::Socket`, `gun_socket_near`: the
socket's place and height, the host's direction, `own_part`; the status line says so, Shift places
it at the cursor instead); anywhere else it stands alone. A lone gun is held by no host (`held_near`
finds none within 10 px of a socket), so it is an object like any other: a click selects it, its
panel has the army, the turn, the height and delete, and it moves, turns, mirrors, is copied and
deleted by itself. Every gun the editor makes is shown standing at once (`create`: ANI_STAND, the
maintainer's report of 2026-12-11): the engine starts a new gun in its BIRTH, the tower rising out of its
pit, which a held level never plays, so a fort, a mining plant or a citadel placed from the palette stood
with empty pits in its sockets - the preview under the cursor had the guns - and so did a gun set in a
socket's row, pasted or placed alone, until the map was loaded again. The engine plays a lone gun as one
on a host: in the test rig (sandbox, a cannon, a
missile turret and a pirate one of army 0 beside an enemy train) each aimed and fired at the train
and took it from 100 to 50 hp, was shot at and destroyed; error.log has "SPRITE 110: 154 Action()
have not this act" while it is attacked (the engine asks the attacker's ACT_FIRST_ENGINE of it, as of
a rail; harmless), and nothing else. The bar's entry 0, All objects, opens the palette: a
panel like Help with the groups down the left (meadow, forest, desert, ice, volcanic, swamp, park,
pirates, city, industry, railway, flags and crates, wrecks, units and creatures, effects, others - "The
palette's groups and search" below); the chosen group's name is the panel's title, ALL
OBJECTS / VEHICLES in the strip above it - the title holds about 20 letters, and "WSZYSTKIE OBIEKTY:
JEDNOSTKI, ISTOTY" in one ran past the frame), 12 icons a page on the right (VID 944, made from the
objects' own sprites when the game is assembled), the arrows or the wheel (not over the group list) for more and the name of the
one under the mouse (a unit's from the game's `[Units]`, the others' from `[Editor]`) - where each part
stands: "The palette's window" below; a click picks
it and the map takes it in the army the missions give it, a unit with the behave and build list of
one of its kind on the map or, with none there, of the first on the missions' maps; a decal picked
anywhere in the palette makes the All objects entry the Decals tool with it (`tool()`: the scatter
brush, not a single placing - one way to place a decal wherever it was picked). The palette closed
without a pick (Esc, BACK TO THE MAP, the entry's tile again) leaves the entry with nothing picked
(`nothing_picked`: its object number 0 - and VID 0 is the engine's hourglass, the loading animation,
which the preview drew at the cursor with the Place hint until 2026-11-05): no preview, the status line
says "nothing chosen - a click opens the list", the hint "click: choose an object", R / E turn nothing,
and a click on the map opens the palette again (the entry stays chosen, so the strip's category is at
hand). Across the window's bottom
an army row (ARMY: AS IN THE MISSIONS - All objects only, its first choice -, OURS, ENEMY, NEUTRAL,
PIRATES; the Vehicles palette starts on OURS) sets the army of what is placed next, the chosen one
underlined (`panel_palette_army`) - All objects' row also that of the bar's Factory, Repair point, Fort and Mining
plant, AS IN THE MISSIONS leaving each its own (editor-ui.md "The bar's tools and the army placed"); K in the Place tool (A until 2026-12-10) steps through the armies the same way, the
status line names the one placed ("..., army 1 (enemy)"), and a car coupled to a train still takes the
train's army. Checked in the game in Polish and English: a fort's panel with its army changed to ours and its sockets set to a
cannon and a missile tower (both turned with it), a mining plant with its cannon, a citadel with
its tower, a robot, a pirate wall and a bush picked from the palette and placed, decals clicked and
dragged (a band of bushes 16 px apart, none stacked), the map saved, loaded and saved again (the same
60 objects); played: the enemy's citadel, fort and mining plant fire on the player's factory and
train, the enemy's train shoots the guns of the player's fort and its missile tower fires at an
enemy robot.

**The palette's groups and search** (`editor_panel.cpp`, `game/editor/palette.tsv`; GitHub
issues #19 and #26 point 8). All objects has 16 groups - MEADOW, FOREST, DESERT, ICE, VOLCANIC, SWAMP,
PARK, PIRATES, CITY, INDUSTRY, RAILWAY, FLAGS AND CRATES, WRECKS, UNITS AND CREATURES, EFFECTS, OTHERS -
and each object stands in one of them (the maintainer's review of 2026-11-30, which did away with the
groups UNUSED and DECORATIONS). The mods in use add their own object types after
them, in the group MODS or the one their `palette.tsv` names ([mods.md](mods.md)). The rule: an object goes to the land or the kind it belongs to - the
data's own name says it for most (`лес` forest, `пустыня` desert, `болото` swamp, `парк` park,
`пираты` pirates); a generator that is part of a land's set stands with that land (the swamp's
bubbles 206 and 414, its circles 337 and the lantern plant's light 311 in SWAMP, the lava eruptions
441, the lava smoke 305 and the volcano's eruption 532 in VOLCANIC, the chimneys' smoke 291 and glow
555 and the sparks 520 in INDUSTRY), the others and the regions in EFFECTS (water circles and noise,
the polar bears, fire, the spark shower 101, acid fumes and smoke 392 / 560 / 561, rockfall dust 402,
meteor rings 432, fireflies 506, vapour 522, three fireworks, torch flames 883); what fits no land in
OTHERS (the swamp settlement 820-829 and the white palace 809, of a look unlike this game's brick and
brass - the maintainer saw them as from another world -, and the earth, stone and mineral pillars 623,
624, 628). Until then 70 kinds that no mission's map places were in UNUSED and OTHERS (found from the
data on 2026-11-29: of the 687 VIDs, those on none of the 20 maps and in no group, less what cannot
stand on a map by itself - the interface's pictures, every `U_CANNON` and `U_SPRITE`, the welding's and
the semaphore's light spots, the generators the engine or a dying unit makes, the big missile's phase
3, a train's path dots; the ice rail 613, the robot convoy 64, the bare ice and water sprites 275 / 276
and the wrecks' dead forms 112, 116, 257, 259, 261, 159, 267, which make debris without end on a held
level, were tried and left out). Every map file the game ships was checked again for them (2026-11-30:
the 20 missions, the outro, the menu's and the logo's maps, the sandbox and template, and the
original files of the nine other editions - the CD, demo and other-language copies have the same maps): the outro places the zeppelin 40 (5) and the robots on parade 74 (55) and
79 (30), l16 the polar rat 517 (3) and the bears' generator 505; none of the plants and trees (125,
126, 128, 299, 210, 232, 239, 241, 247, 924, 935, and the decals 910, 931, 856) stands on any map, nor is any made by a
script - they were moved to their lands by their names. The VIDs the game turns another object into
are not palette objects (engine.md "Command stacks and the forms of an object"), so 16 rows left the
palette: the day and night lamps 157, 158 (the lamp 151, in RAILWAY, becomes one of them when the level
starts and they swap as the light changes), the destroyed factory 103 and repair point 105 (the DEATH
forms of 102 and 104), the broken crusher drum 139 and the crusher drum 143 (the crusher 144 is placed
with its drums, which break when the towers fall), Scylla 253 (placed with its stand 252), the closed
gear pedestal 833 (a click closes the open one, 832), the volcano's plug 531 (a part of the volcano
290), the polar rats' slides 518 and 519 (the rat 517 turns into them and back), the generator's bears
511-514 (made and removed by its script) and 270 (an unused copy of 511). The volcano without its plug
530, which the eruption makes, is on no map either and is left only in the Decals tool's list (below).
The lamp needs nothing of the editor: an editor map's script includes `daynight.lgc` as the missions'
do. Checked in the rig on new maps with three lamps 151 (the developer key x's explosion, 15 damage, on
one): by day (Mission settings' time 1) they stand unlit and the one hit becomes the broken lamp 159, in
Run the level and in the played map; at night (time 3) they are lit with their light spots, the one hit
breaks and its light goes, and after the morning came (about 5.5 minutes) the two whole ones were unlit
and the broken one stayed broken; the played map at night the same. No new error lines (the map's
first load and the run's end write the same two lines on the old build).
Two different VIDs that look the same keep one row each only where they differ in what they do, and
their names say how: the corkscrew 142 and the broken one 147 (one frame, no turning; l16 places
four), the stone on rails 351 (a train obstacle) and on its pedestal 411, the robots 72 / 77 and on
parade 74 / 79, the oil tank 55 and the explosive one 56. No two rows have the same name in English
or Polish: the game calls both flies "Swamp Fly" in English (263 = `{Units:262}`) - the green one,
263, is "Green Fly" now (Polish "Bzyczek", 262 "Mucha bagienna"), Charybdis' roots 266 "Charybdis
Roots" (they were "Charybdis"), and in Polish the park's teat tree 858 and the swamp's circles 337 got
names of their own; the explosive mine 86 is "Mina" again (the Polish edition's own `86=Kopalnia`
stayed since the packs keep their capture's texts - a `!` correction now, as DEVELOPERS.md wants it).
`GroupDecals` stays in the file as the Decals tool's list - every decal of `objects.res` once (build.py
checks it), ordered by land like the groups (meadow, forest, desert, ice, volcanic, swamp, park, city,
industry, railway, wrecks), so its strip reads in that order - but `groups_of` does not show it as a
group; each decal also stands in the group of its land (the gravel beds 612, 615, 616, 617 - under
the rails of l02, l09, l11, l12, l15, l18 - in RAILWAY: picked, they are the Paint tool's bed as before;
Charybdis' roots 266 - l06, the swamp, has them under its Charybdis - in SWAMP; the desert
paving 856 in DESERT by its name, the silver grass 910 - a small blue-grey tuft, on no map - in ICE beside
the ice reeds, the park's fern 931 in PARK by its name), so these 60 are listed
twice in the file, once for the tool. [ and ] from any tool still put the strip above the bar on the
tool's list, DECORATIONS (`panel_choose_group` with `GroupDecals`, `g_strip_decals`), until the All
objects palette is opened. Names: the game's `[Units]` one where it has it, else ours (`Obj<nvid>` in
English and Polish; the other packs show the list's English). The list down the left shows 12 groups at a
time and scrolls ("The palette's window" below; until 2026-11-30 its rows came closer to fit, `group_dy`).

**The palette's favourites** (`editor_panel.cpp` "the palette's favourites", `editor_edit.cpp` `favourite_key`;
2026-12-22, change 492; GitHub issue #9 "a hotbar of user-selected objects, maybe 9"). Designed before it was built;
what the design weighed is kept below each point.
- *Keys.* The digits alone pick the bar's entries, and so do Ctrl and Shift with them (WM_KEYDOWN `'0'..'9'` ->
  `choose_entry`, whatever is held; Ctrl+0 is the zoom's reset, checked first). Alt+digit comes as WM_SYSKEYDOWN,
  which the editor handed on until then (only Alt alone was its: the pipettes' Alt+click), so Windows beeped and
  nothing happened - no tool and no menu (its letters are not digits) used it. So **Alt+1 ... Alt+9 picks favourite
  1 ... 9** from any tool and over an open panel (`edit_message` asks `favourite_key` before the panels), as a click
  on it in the palette does (`palette_pick`: an open palette closes, the bar's entry becomes All objects or Vehicles
  as the object is). Its WM_SYSCHAR is eaten (no beep). The digits of the row above the letters only: Alt with the
  keypad's digits types a character by its code. Alt+0 stays free. While a number input of change 479 is open
  (`editor_rows.cpp`), Alt+digit and Alt+Shift+digit do nothing: the input keeps its focus and its typed text, nothing
  is picked or filled, and the player ends the input with Enter or Esc first - a typed number thrown away without a
  word would be the worse surprise, and every text field waits so (2026-12-22; the first build left the input and
  picked the favourite). The palette's search is no such input: Alt+digit picks there as a click would, and the pick clears the
  search as every pick does. The same wait, for the same reason, wherever a text is typed or a step is half made
  (`favourite_key`; the keys taken, nothing picked or filled; in the tests' log "edit: Alt+n waits - why"): the Help's
  search on its contents page, a line or the search of Mission settings (a train's name, a trigger's message), a
  stroke or drag held (a move, a select box, a brush: it ends as one step when the button is let go), a point or a
  target being picked on the map (Esc or the click ends it) - a pick there would change the tool under it. The
  questions ("Save the changes?") and the name, map size and file windows are dialogs of their own, which these keys
  never reach. The Track tool's line and a push line under way end as at a tool's key: their rails are steps already.
  The tests send WM_KEYDOWN with Alt held (`K18` first): taken the same way; their key sent without a character
  following, the digit's WM_KEYUP / WM_SYSKEYUP ends the wait for one (the next character is typed as usual).
- *Filling.* A right click on an object of the palette puts it in the first empty place, or takes it out when it is
  a favourite (a greyed place too); all nine taken, the status line says how to replace one. Alt+Shift+digit puts in
  that place the palette's object under the mouse while the palette is open, else the strip's under the mouse, else
  the one placed now (the bar's entry's). An object stands in one place: put in another, its old place empties. The
  order is the map maker's: nine fixed places, an empty one stays empty.
- *Shown.* FAVOURITES (`GroupFavourites`, six packs) is the first group of both lists, All objects and Vehicles - one
  list of nine for cars and objects; a palette opened the first time starts on the group after it, as before. Its
  page shows the nine places in their cells, each with its digit at the top left: an object's icon, an empty
  place's faint frame, a greyed square with ? for a key that finds no object; the name under the icons says the
  place's state, an object that is a favourite has "Alt+n" after its VID, and its digit on its icon in every group.
  Chosen, the strip above the bar shows the nine the same way (an empty or greyed place's tip says what it is and how
  to fill it; a click on it says it in the status line); [ and ] step over the empty and greyed places, and do
  nothing when no place holds an object (`edit_pick_object` refuses a VID <= 0 for every caller: the first build's
  ] landed on an empty place and picked "VID -1", after which a click on the map opened the palette). The Vehicles
  strip lists every car in its group, not the favourites. Picked for a train (the Vehicles palette from the Arrivals
  or a factory's panel), a favourite that is no car is refused.
- *Kept per game folder, between sessions.* Not the registry: `SOFTWARE\Gromada\Locoland` is one key for every
  game folder. Not `editor\`: build.py's `OWNED_DIRS` - the build's own, written whole and cleaned by every update.
  Not Locoland.cfg: the exe's file, which an update replaces while it is one we shipped and else merges by its
  keys (`merge_player_settings`). The file is **`editor_favourites.txt` in the game folder's root**, written by
  the editor at each change (`.part` first, then moved over the old one). A folder that cannot be written (read-only,
  the disk full): the status line says the change holds only until the game closes and that the log says why; the
  file keeps what it had. Checked in the tools (2026-12-22):
  build.py's `clean_up` removes only what the last install's record lists in a pack or map it wrote, OBSOLETE,
  DEV_FILES, `editor\` / `lang\`, help pages of `maps\` it did not write, the editor's scratch and the files an older
  build copied from the Steam folder - a root file the game wrote is none of them, so an update (and Setup over an
  install, its repair) leaves it; installer.py's `players_files` counts every file the record does not list as the
  player's, so Uninstall keeps it with "keep" and removes it with the rest otherwise. The maps folder's design
  (maps-folders.md, changes 501 / 504 / 505) gives the players' maps `maps\custom_maps\` and no folder for settings,
  so the root it is, as Locoland.cfg and `OpenLocoland.json` are.
- *The file.* Text, CRLF, one line a place, tab-separated, a first line naming the format:
  `# OpenLocoland editor favourites 1`, a comment line, then `<place 1-9>	<key>	<army or ->`. The key: `vid:<nvid>`
  for the game's objects; `mod:<mod>:<type>` for a mod's (`mods_id`: its number changes between merges, the mod's
  name for its type stays); either with `:kind:<look>` after it for a kind of one VID (change 485: the kind's first
  look). A kind whose looks no longer apply finds its VID's row. A key the editor does not know is kept as it is and
  written back, its place shown greyed - so a newer key is not lost to an older game. The army is `-` (the palette's
  ARMY choice decides, as for every pick); the field is there for later.
- *A mod not loaded.* A `mod:` key whose mod is not in use (`mods_number` -1): its place is greyed with the mod's
  folder and type in its tip and under the icons; Alt+digit there says so in the status line and picks nothing; the
  line stays in the file.

**The palette's window** (`editor_panel.cpp` `draw_palette`; the maintainer's request of 2026-11-30: nothing
cut off in any language, the list scrolls, the search field, the list and the options clearly seen). The
window is the menu device (VID 466) with the Menu panel's picture (484), the menu font's 8 x 13 characters; its
light inner field is about 368 x 198 px. In it, from the picture's middle: the group list down the left from
x -179 - 12 rows 13 px apart, 19 characters wide (the longest name, Czech `[JEDNOTKY, TVOROVÉ]`, ends 4 px
before the small arrows) -, the icons from x -12 (4 x 3 cells of 41 px), under them the name of the one under
the mouse - its VID with it - or the search's Enter: VID n and its name lit, or NOTHING FOUND, broken at
spaces into lines of 24 characters (the longest name, Polish "Zniszczony pojazd zaopatrzeniowy", takes two),
and across the bottom the army row: ARMY: and its choices one after another, a choice that does not fit
beginning the next line under the first (two lines at most; German's AS IN THE MISSIONS is 22 characters). The
strip above the title has ALL OBJECTS / VEHICLES on the left and the icons' page (1 / 2) on the right while
there is more than one. Before (e2483bf) the 16 rows were squeezed 12.5 px apart down to the button bar, the
long groups ran up to the army row's column, the hover name and the Enter line ran past the frame (a 32-letter
name) or sat under the army row against the bar, and German's ARMY row ran past the frame.
The group list scrolls when it has more groups than rows (All objects' 16; the Vehicles palette's 5 fit): the
wheel over the list (or over the tube) a row a notch - down for the later groups -, the small arrows beside its
first and last row (lit while there is more that way), and Up / Down and a click keep the chosen group in view;
each palette keeps its own place. The frame's green glass tube on the right is its gauge: full at the list's
start, its liquid's surface sinks as the list goes down, to a little left at the bottom at its end (the
maintainer's choice: a level, not a scroll bar's marker); a tick on the tube's scale for each group, the chosen
one white across it, and a faint line beside the rows in view. A click on the tube brings the surface there
and a drag moves it. The search has a place of its own: a field under the window - a brass plate with a green
read-out, VID 946, made from the state bar's money plate - with its right end beside the round socket at the
window's bottom right, where a magnifier is (VID 947); both light up while a search is typed or after a click
on either, the field's text is what was typed and its blinking cursor, else TYPE A VID OR A NAME; the mouse over
either puts that in the status line (`draw_search`, which the help's search shares; the windows without a search
show the magnifier grey and no field - editor-ui.md "The help's search", "The search's socket in every window"). The field stays above the editor's strip and bar at the bigger interface
sizes: its bottom is 175 px below the device's middle, and at twice on 1920 x 1080 the strip begins about
180 px below it (three times on 2560 x 1440, where the device moves up, leaves a few pixels less - not
checked in the game). Hit boxes follow what is drawn (`group_at` the rows in view,
`list_arrow_at`, `on_tube`, `on_lens`, `on_field`, `army_at` the flowed choices). Checked in the test rig at
1024 x 768 in the six languages (a group page, the longest group chosen, "tree", 9999, 94 - the longest name -
and the mouse over it, the Vehicles palette with a search and a name) against e2483bf's build with the same
steps, the list scrolled by the wheel, the arrows, the tube and Up / Down, and at twice the size on 1920 x 1080
in Polish and German.

**The polar rats** (`editor_edit.cpp`, the section of that name; engine.md "Command stacks and the forms of
an object"). The palette's polar rat 517 (UNITS AND CREATURES) stood where it was placed, without moving:
the game's rats, l16's three, live by the command stack each has in the map - a loop of walks up the ice
hill as 517, a slide down as 518 or 519, a salute and a pause -, and a 517 made without one has nothing to
do (its STAND is a single frame). A rat placed now gets the stack of one of l16's rats, the three in turn
by how many rats the map has (`place_rat`), moved so that it begins where the rat stands (each walk's
point by the same offset, its height too). Before every save - Ctrl+S, the write of Run the level and
of Play the map - a rat whose stack is one of the three, moved, is given its route again from where it
stands now (`rats_before_save`), so a rat dragged in the editor takes its route along; l16's own rats
stand where their routes begin and are left as they are, and a rat with another stack (a map made
elsewhere) too. The route is l16's shape wherever it is put: on a flat map the rat walks and slides on
the flat, on the slope it climbs and slides as there - it looks right on an icy hill. Checked in the
rig (Polish, a new map on l16's terrain, the three placed where l16's stand and one dragged 66, 92 px):
the saved map holds the three rats and the ground, each with its loop moved by its offset (the dragged
one's by its new place); in Run the level and in the played map they walked up the hill, slid down and
went round the lake's bed (the new map has no water) as l16's own rats do in their lake in Run the level;
the old build's rats stood still where they were placed (no pixel of them changed in 12 s).
The robots on parade (74, 79) stood the same way; the outro's 85 salute on the spot by a stack of their
own - a pause of up to 3 s, then a loop of 33 salutes -, which a placed one now gets too
(`place_parade_robot`; it holds no place, so a moved robot keeps it as it is).
The other creatures the palette took from UNUSED were placed on a new map, run and played (rig): the
grey and the green fly (262, 263) and the zeppelin (40) fly about as units of their army do, the tornado
(421) wanders with its funnel - one placed stays for good, while the authors' `Tornado()` of `civil.lgc`
(a map's `TORNADO`, which the editor does not set) removes its own after 2 minutes and makes another.
Typing while the palette is open searches it (`search_objects`): letters, digits and a space make
the search (20 at most, Backspace takes one back), shown in the search field under the window (else
TYPE A VID OR A NAME there; "The palette's window" below), with SEARCH as the title and no group chosen; the page shows
the open palette's objects (All objects or Vehicles, every group, each object once) whose VID is the
number typed, then those whose VID begins with it, then those whose name has the text in it (the name
shown or the list's English one, any case), and under the icons Enter's choice (Enter: VID n and its
name, or NOTHING FOUND). Enter picks it as a click would, Esc clears the search (a second Esc closes
the palette), a group or Up / Down leave it, and the palette opens with none. A click on the magnifier or
the field lights the field with its cursor (typing works either way; a second click with nothing typed, or
Esc, puts it out). Only a character whose
key went down while the palette was open counts (`g_search_key`), so the bar's 0 that opens it types
nothing; J of Check the track still steps. Checked in the rig (POLIGON, Polish; 2026-11-29, with UNUSED): the 17 groups and
UNUSED's pages, 140 and Enter picked the machine gun, "swamp" found the swamp's objects by their
English names, 9999 showed NOTHING FOUND; the old build's palette had 16 groups and typing did nothing.
How a map maker uses the larger ones (the maintainer's follow-up, 2026-11-29; checked in the rig, old build
against new): the steam works 877 has three looks, and R / E step through them one by one (directions 0,
85, 170, then 0 again: `turn_step` by its nDir), the swamp dome 824 through its eight (0, 32 ... 224); the
brick arch 777 - the size and the four looks of the missions' white arch 776 - and the truss span 191 go
ONTO THE TRACK (N) as 776 does (the Bridges tool lays rows of them, `editor-objects.md` "Laying bridges"; `ON_LINE`:
their top under the rail points, 91 and 21 below them; on
l05's bridge 777 came to z -15 as its 776 arches, before at the rails' level, 66, standing through the
deck); a raised ground pillar (623 earth, 624 stone, 628 minerals: 50 x 50 x 80, five looks) picked while
the grid is off sets the grid to its 50 px, so Ctrl+G lays a wall of them side by side, Q draws each look
at random (the five came up) and PgUp lifts the next one: five Shift+PgUp, 80, put one on another's top.
The palette's icon of an object that draws nothing on a held level (the generators, the regions) was an empty cell; it is now what the editor shows of it there, enlarged - a
generator's cyan mark, a region's dashed frame - with its VID under it in the lit menu font
(`make_editor_palette`, `no_picture_cell`). Since 2026-11-30 an effect among them has a picture of what it makes
instead (`effect_cell`, the maintainer's wish: "surely everything possible can be photographed on a black
background"), made from the player's own pictures when the game is assembled, as every icon is - nothing of the
game goes into the repository: the particle the generator puts out (the child of its STAND or DEATH animation in
`objects.res`, followed while that draws nothing too: lava eruptions 441 -> 442, lava smoke 305 -> 303, the
volcano's eruption 532 -> 358, bubbles 206 / 414 -> 207, ripples and water circles 337 / 504 -> 339, chimney
smoke 291 -> 360, the tornado 421 -> its parts 420 stacked wider upwards, fire 446 -> the flame 730, fumes 392 and
small acid smoke 561 -> 391, rockfall dust 402 -> 302, meteor rings 432 -> 433, vapour 522 -> 523, fireworks 3
554 -> 582, acid smoke 560 -> 393) at its liveliest frame - the most light; a texture's colour times its alpha
added onto the cell, as the engine adds it to the scene, a dark smoke brought up to the light of a light one -;
`EFFECT_SOURCES` names what the data does not (a script's: the polar bears 505 -> 511 risen highest, `F505_0`;
the fireflies 506 -> 507, `F506_14`; the fireworks 550 / 552 -> their sparks' link VIDs 580 / 581, the sparks
themselves being empty.vid, scattered in two rings; the spark column 520 and the spark shower 101 -> 366, a
column and a fountain of sparks), and the lights 311, 365 and 555 (colour VIDs: the engine lights the ground round
them) are a soft round light of their colour. The VID stays in the cell's corner in small digits of our own in the
mark's cyan. The water noise 510 (a sound), the detonator 87 and the railway killer 99 (nothing to see on purpose)
and the regions keep the mark. The swamp set stays ten pieces (no named sets for now).

**The pipeline's line** (`editor_edit.cpp`, the section of that name). The pipeline 627, a decal of
DECORATIONS, is the rails' 37 shapes at a smaller size (frames 0-3 the straight pieces, 4-11 the curves,
12-35 the same raised at one end), too small and with other proportions for the Track tool's lattice;
dragged in the Decals tool it is laid as a line from the press to the release: a piece every piece's
length (16-24 px) in the look nearest the line's angle - a straight piece, or for 21 and 55 degrees two
curves one after the other, as a rail line between a straight and a diagonal is a chain of curves -,
each put so that its drawn middle is on the line (`PIPE_LOOKS`: each flat frame's axis, length and middle,
measured from the principal axis of its pixels). The preview shows the pieces while the drag goes on, the
line is one step of the history, and a line begun within 12 px of the last one's end starts there, so a
bend is lines one after another; a click puts one piece in the look shown and Shift takes away, as
before. Checked in the rig on a new map, old build against new: straight lines across, down and at 35
degrees, lines at -22, 55 and 70 degrees, a bend of three lines (across, 35 degrees, down; each began at
the last one's end), the preview during a drag, a click - 107 pieces, undone and redone as one step each,
saved, loaded with all 107, the level run; the old build laid one piece a drag.

**Wholes, fly nests and mines** (`editor_edit.cpp`, the sections "wholes", "the fly nest" and
"mines"; the runner's `PiecesTact`, `editor_mission.cpp`; MAP_RULES.md 6 and 6b). The citadel (149)
and Charybdis (254) are placed with the pieces the missions always give them (`pieces_of_kind`: the
citadel's two grates and four corkscrews, Charybdis's roots, teeth, eye, four mortars and two
cannons, found again by their offsets - `pieces_on`), as one object: preview, place, drag, height,
army and delete take them all, a click on a piece selects the whole, and its panel puts back missing
pieces. The faction is the army of what fights (the tower; the teeth, eye and guns; on the missions'
wholes, army 0 themselves, the enemy's - `faction_of`): a whole is placed in its faction's army (the
enemy's from the palette) and its panel's ARMY row shows and sets the faction. Charybdis snaps with the
line of the nearest straight track through its middle, as l06's stands, and eats the player's units. In play the
runner does what the missions' scripts do: `CitadelTact` (l04 / l18 `GratesTact`) for every citadel
whose tower stands, `CharybdisTact` (l06) for every Charybdis whose eye lives, `NestTact` (l06's two
nests) for every nest - the panel's FLIES: GREEN, IN WAVES / GREY, ON GUARD, kept as the nest's
direction (0 / 64), which a nest of one direction does not show.
The crusher and Scylla, which l04 / l18 and l06 make by script, and the decorations' sets the
missions always give their host (MAP_RULES.md 6b, 6c) are wholes the same way: a `Piece` may stand by
the host's frame (`pieces_of_kind(host, direction)`, the engine's `((direction + 128 / nDir) & 255) *
nDir >> 8`: a crusher's form, a chimney's height, a station's ridge) and a slot may hold one of
several VIDs or nothing (`choices`, `optional`: the panel's row - CORKSCREW: WHOLE / BROKEN, ON TOP:
CORKSCREW / STONE / NONE, FLAG:, SMOKE:, FOUNTAIN: -, `set_piece`, one step of the history); turning
or a snap onto a track of another way puts the pieces at their new places (`arrange_pieces`). The
crusher's host is its first stand (144): it snaps across the straight track nearest within 60 px,
its form by the track's way; Scylla's stand (252) onto a diagonal track; the track turns both. The
runner's `CrusherTact` bites as `Pirate_Crasher` (all the map's crushers together every 25 s, the
units of other armies within 20 px, paused while one of its own is within 60 px; dead drums once
its army's towers 117 are all gone - the map had some -, or never: the panel's STOPS WHEN: row,
`crusher_end`, kept as 8 * the choice past the stand's 64 * form, NEVER for one placed on a map
without a tower of its army, which the status line says), `ScyllaTact` as `scillas.lgc` (every 15 s,
every ground unit within 50 px; a Scylla given an army spares it), and `CitadelTact` breaks every
corkscrew of the map once no tower stands, as `ReplaceUnit` in l04 and l18. A mission's own records
are found by their offsets (10 px, the slot's height within 30), so editing l20 moves a flag with its
pole. The survey of all 20 missions behind these - which sets are real, which only look so - is in
MAP_RULES.md 6b / 6c. Checked in the game (a map of four straight tracks on the sandbox's ground):
the crusher took form 1 across a track falling to the right, Scylla forms 0 and 1 on the two
diagonals, every set came from the palette with its pieces, a border post's panel made its corkscrew
broken and back with Ctrl+Z, dragging and Del took the whole (`deleted VID 145 ... and 1 more`), a
station turned three steps kept its flag on its tower, records laid as the missions have them (a
flagpole and flag of l20, an exit and stone of l09, chimneys and smoke of l14, a station and flag of
l18) were each selected and deleted as one; played: the crusher and Scylla destroyed the locomotives
of ours in their reach and spared one 40 px away, an enemy Scylla spared the enemy's two beside it
(`ours 1 -> 0, enemy 2 -> 2` at its bite), and with the citadel's tower destroyed by a test line the
corkscrews broke and the crusher of its army stopped (`CRUSHER 1 stops: no tower of its army left`).
The forms the missions do not have, from the palette onto POLIGON: across the horizontal bottom line
form 0 and across a vertical track form 2 (`CRUSHER 1 at 820,1375 form 0`, `CRUSHER 2 at 958,1232
form 2`), both biting in the quick test (`CRUSHERS bite` at 25 s, the drums closed across each
track); the status line's warning of a map without a tower of its army was seen whole after the
placing in Polish and English. Factory chimneys (880) from the palette on POLIGON, played in the
quick test: the smoke (291) rose from them, a long plume drifting with the wind.
**Wholes on any map** (`wholes.cpp`, `game/maps/script/wholes.lgc` and its switches, `gametact.lgc.patch`; MAP_RULES.md
6 "The citadel and its gate", 6b "The wholes on any map"; changes.md 141). The runner was only in the scripts the
editor writes, so a whole placed on a map whose script is not the editor's did nothing: the maintainer's citadel on
mission 2's track (2026-12-03), Run the level - `mission: maps\_run\_run.lgc has no editor blocks`, no gate. Nothing
in the engine ties a whole's pieces; the authors made each one work in their missions' scripts, so the fix is a
script too. `wholes.lgc` is the runner's code under names of its own (`Whole*`, `wh_*`, never meeting a map's own
copy; its error.log lines begin `wholes.lgc:`), which `gametact.lgc` includes and `GameTact()` calls every frame of
play - every mission calls it. Each kind is compiled only when LocoFix switches it on as the level loads
(`wholes_level_loading`, the Level_Load wrapper): the map file holds the kind's host (149, 254, 265, 144, 252) and the
map's script, with the files it includes (the common ones of `maps\script\` aside), does not work that kind by the
editor's runner (`CitadelTact`, `CharybdisTact`, `NestTact`, `CrusherTact`, `ScyllaTact`). Then the game's open of
`maps\script\wholes_<kind>.lgc` opens `wholes_<kind>_on.lgc` (the launcher options' way, `options.cpp`), which
defines `WHOLES_<KIND>`; LocoFix.log says it (`wholes: maps\_run\_run.map holds 1 citadel - maps\script\wholes.lgc
works them (the map's script does not)`). So a campaign mission opened in the editor (Run the level's copy, a save
in place), the author's own script and POLIGON (whose runner has no crusher and no Scylla) get the wholes their
script lacks; an editor map of the template runs its own runner only, never a second gate.
Beside the authors' own code (MAP_RULES.md 6b): l06's (`InitHaribda`, `HELI_X` / `HELI2_X`, `Scilla`) keeps its
Charybdis, nests and Scyllas whole - it is not per object -, so a placed one of those kinds on l06 is what l06's code
makes of it, which saving says after "saved as ..." on the status line and under the file in the SAVED box
(`MsgWholesScript`, the kinds by their palette names, `mission_save_note`) and in LocoFix.log (`mission: ... works its
own ...`). l04's and l18's are kept apart: with `GratesTact` in the script and a citadel on the map that is not of the
authors' records (army 0 with a tower of another army, which the editor never makes) the citadel kind comes from
`wholes_citadel_beside.lgc`, whose `CITADEL_BESIDE_AUTHORS` leaves theirs to `GratesTact` (`CITADEL at 994,858 is
the authors'`); both gates then hit, each at its own place. While the authors' gate cycles, their
`ChangeZUnit(146, ...)` sets every grate of the map to their heights (38 to 72), ours too, for that second; our
citadels on their ground (70-71) differ by a pixel. The crusher kind runs beside `Pirate_Crasher` as anywhere: their
crushers are made in play after `GameTact()` of the same frame, so the runner's first look finds only the map's own;
l04's start removes every stand (`Genocide(144)`), and the runner makes a crusher again from a pair of drums (143)
that has no stand within 40 px (`CrusherMade`: its middle and form from the drums' offset, both stands made in the
drums' army, its STOPS WHEN the editor's first choice - when its army's towers fall, with such a tower on the map).
No mission nobody edited changes: the 20 maps' hosts are l04's and l18's citadels of the authors' records and l06's
Charybdis, two nests and two Scyllas, so nothing is switched on and every mission compiles `WholesTact()` empty.
The gate's rule (the maintainer's of 2026-12-03, `CitadelFoe`): a citadel whose tower is not the player's hits every
ground unit of another army than the tower's, the neutrals (army 2) too; a citadel of the player's (tower army 0)
spares the neutrals, hitting only units that are neither the player's nor neutral; the panel's IN PLAY says which
(KILLS ALL BUT ITS TOWER'S ARMY / KILLS ALL BUT YOURS AND THE NEUTRALS). The other wholes keep their rules, and the
authors' `GratesTact` on l04 / l18 hits the player's units only, as ever. The citadel's four gates: it stands over the crossing of two diagonal tracks; the missions give it grates (146,
nDir 2: one frame for each diagonal) on the southern arms only. The editor's citadel has two more on the northern
arms, (-34, -27) frame 0 and (+36, -25) frame 1 - the rails of l04's crossing lie 50 px north of the southern ones,
the frame that of the arm's track -, 33 below the citadel like the others; its panel's PUT THE MISSING BACK gives
them to a citadel placed before (or a mission's, which the missions' maps never are unless edited), and the runner
finds all four (`grates 4`) and raises and sinks them together. The runners' hit line gives the unit's hit points and
its gun's: the engine sends a car's damage to the gun it carries when it has one (`Engine_Action`, ACT_DAMAGE 0x55),
and 300 is more than any train unit has (125 the big locomotive, 150 with the player's army factor), so a hit kills
the car or its gun - one a cycle. `wholes.lgc` is the template's `PiecesTact` and what it calls, renamed (keep the
two the same; the template, `ARRIVALS_RUNNER` and `tools/map_tool.py` are one text).
Checked in the rig (1024x768; the maps' scripts given a measuring line in the box only, which logs every 250 ms the
hit points and places of the units near the gate and the heights of its grates; the game's own screenshots taken
every 250 ms with the test command c40058, `test.cpp`): l02 in the editor, an enemy citadel on the bottom track, Run
the level - with the original `gametact.lgc` no line, with ours `wholes.lgc: CITADEL 1 at 150,1460 army 1 grates 4`,
the incoming locomotive (hp 150) stopped and destroyed at the first cycle, the gun cart behind it losing its gun at
the next (its own hp 75 kept), the four grates logged together from -33 up to 0 in 1 s, held 1 s, down in 1 s. On
mission 4's crossing saved as a map of the template (`gSW` ... `gSE`): a locomotive of the player's driven in through
each of the four gates was caught at that gate (`gate hits vid 5 army 0 at 955,876` from the south-west, `1016,833`
north-east, `968,832` north-west, `1030,876` south-east); with an enemy citadel the enemy's locomotive drove through
unharmed (hp 100 all the way) and a neutral one was caught; with a citadel of the player's the neutral and the
player's drove through and the enemy's was caught (a citadel of the player's on l02's enemy patrol line, from wholes.lgc,
caught the enemy's mortar carts too). On l18 both authors' citadels were left to `GratesTact` and ours hit a
neutral locomotive at its own gate. Pictures of a cycle: only the southern grates show - the
northern ones stand behind the building, the game's one view looks from the south (a difference picture of the
grates up and down marks the southern arches only, while the log has all four moving). Beside the authors' on l04
(after its 15 s opening scene): the authors' citadel left to `GratesTact` (`CITADEL at 994,858 is the authors'`), ours
at 1243,734 hitting the locomotive at its own gate, the crusher placed across the track made again from its drums
after `Genocide(144)` and biting; our grates' heights twice taken by the authors' `ChangeZUnit` for a frame (55
between our 63s) while both gates cycled. On l02: Charybdis ate the incoming locomotive and its cart, Scylla's and
the crusher's bites destroyed the locomotives standing in them (hp 150 before, gone after), the nest sent its two
green flies.
**A mine's chance** (`editor_edit.cpp`, "a mine's chance"; `editor_mission.cpp`, `mine_block`; MAP_RULES.md 6b; the
players' question on Discord of 2026-12-02 - a chance of one's own for the enemy's mines, which a start script could
give by taking some away at random -, the maintainer's wish that the editor do it for the map maker). A mine's
panel has **CHANCE:** ALWAYS (the default: every mine placed, every mine of the missions), 1 IN 3, 1 IN 2 and OWN,
and below it, but for 1 IN 3, **PERCENT:** - n % + (5 a click, 1 with Shift, onto the step's grid; OWN from another
choice starts at 25 %; - and + reach ALWAYS at 100 % and 1 IN 2 at 50 %, which the row then lights). The choice
takes every mine and marker selected with the panel's one (`set_mine_chance`), one step of the history; the status
line says it ("mine: chance 1 IN 2 - rolled when the level starts"). The label on the map shows it: MINE: ENEMY,
MINE 1 IN 3: ENEMY, MINE 1 IN 2: ENEMY, MINE 30%: PIRATES (`draw_mine_labels`). A marker's panel has the row too,
at 1 IN 3 (the game's); another choice makes it an enemy mine with that chance in its place (the marker's MAKE IT: A
MINE is ALWAYS). The palette keeps the one mine: placed, it is ALWAYS, and its panel is the only step to a
chance - a second palette entry for "a mine one time in three" would only save one click and add a thing to
explain. The chance is kept as the mine's direction (`mine_chance`, `mine_direction`: 0 always, 128 one time in
three, 1-100 the percent's rest), as the fly nest's kind: a mine has one direction (nDir 1), so its picture is
frame 0 whatever it is and the game's scripts read nothing of it (only the roll), R / E refuse it ("one direction only"), the mirror keeps it (one
look), the snap onto a rail point and a drag keep it, copy and paste carry it in the clip's state (also between
two editors), Ctrl+Z puts it back, and the map file, its export and import keep the direction as they always did;
a placed mine gets 0 (`to_step` of one direction). Saving writes the roll into main()'s `iff(1)` (the block
"// <editor main>", after the push lines) when the map has a mine that is not ALWAYS (`map_mine_chances`); a map
without one gets no new lines. A script the editor does not write (the campaign's, one with "// <editor off>")
gets no roll and the status line says so on saving (MsgMinesNotWritten: its mines are always there). Why a real mine
taken away rather than the authors' placeholder made a mine, and what `Destroy` does to a mine: MAP_RULES.md 6b.
Checked in the game (rig, 2026-12-02, English): a test map with 20 mines - 4 ALWAYS, 4 at 0 %, 6 at 1 IN 2 (armies
0-3), 3 at 1 IN 3, 3 at 30 % - saved in the editor (its script had no roll before, has it after, and compiles),
then played 8 times: the block's error.log line "MINES k of 16 rolled stay" gave k = 4, 7, 5, 6, 7, 7, 5, 5, and the
armies' mine counts the same line reads (`GetVid(86, VID_COUNT0..3)`) always summed to k + 4; over the first 6 plays
the 0 % mines went 24 times of 24, the 1 IN 2 ones stayed 19 of 36, the 1 IN 3 ones 9 of 18, the 30 % ones 8 of 18.
The panel showed CHANCE with 1 IN 2 lit and PERCENT - 50 % +; the labels MINE 1 IN 2: ENEMY, MINE 30%: PIRATES,
MINE 1 IN 3: ENEMY, MINE 0%: ENEMY, and the same after the map was loaded again. A 30 % mine copied and pasted
onto the track came out MINE 30%: ENEMY, mirrored (one object) kept it, two undos took the mirror and the paste
away. l05 opened in the editor and left unsaved: its map file unchanged; a marker's panel had IN PLAY: AN ENEMY
MINE ONE TIME IN THREE and CHANCE with 1 IN 3 lit. l05 played 5 times with a probe line after its `TrainsTact()`
(in the box's copy only): its 4 markers counted, none left, the enemy's mines 0, 1, 1, 1, 0 and `mines_on`
0000, 0001, 0010, 0100, 0000 - the game's own roll, as before. Not checked in the game: copy and paste between
two editors, export and import, and a mine with a chance exploding under a train.
**Flags** (MAP_RULES.md 6c; `plan_place`, "where the object to place goes"). The palette's FLAGS,
CRATES group had the flagpole (769, with its flag 770) and the five flags as loose objects: a flag
picked went onto the ground at the direction last used - 0, its cloth seen edge on like a stick -,
the pole's flag was ours (green) and the loose ones the enemy's, the station's flag ours, while every
flag of the missions flies on a host facing 32 (the wind) and the pole flags are mostly the enemy's,
the station flags the neutrals'. Now a flag picked faces 32 (R / E still turn it) and flies on a
flagpole of its own where the cursor is (the pole and that flag in its slot, one whole), as the
missions' loose flags; 772, which has its own pole, stands on the ground as l09's four. With Shift it
goes onto the flagpole or station whose slot is within 24 px of the cursor (the slot's foot on the map
or the slot on the screen; it replaces the flag there, in the army chosen - `set_piece` with an army,
one step of the history); with Shift and no slot near it still flies on a pole of its own. (First it
was the other way round: the slot by default, Shift the flag alone - the user turned it; no mission has
a flag 770, 771, 773 or 774 without a host, so the bare flag went.) Both slots take all four flags (the
pole's FLAG: row 1 2 4 5). The preview shows the flag in the slot (the host circled) or on its new
pole, the status line "on a flagpole of its own (Shift: onto a flagpole or station near)" / "onto the
flagpole (Shift)" / "... - no flagpole or station near (Shift)". A flag in a slot turns too: R / E on a
flagpole turn its flag a step of the flag's directions (770-773 eight, 774 four - its four coloured
looks), Shift+R / E on a station its flag (R / E alone the station), and a turn or a drag of the host
keeps the flag's direction (`arrange_pieces` sets the other pieces' only). The five flags are five
pictures (770 a long flag, 771 a banner, 772 one with its pole, 773 a small square flag, 774 a pennant). A flag's colour is its army (`SetArmyGamma` gives 770-774 the
flag gammas; 774's four directions are its four coloured looks, which the gamma tints alike). Checked
in the game on POLIGON: a flagpole, each flag placed (770, 771 ours, 772, 773 neutral, 774 pirates - each
on its own pole but 772), 771 onto a new station (its ridge, red), 773 onto the first pole replacing its
flag; and again with Shift for the slot (below, "checked again").
The explosive mine (86) snaps to the
rail point nearest within 40 px - and only there: in play the original's `F086_0` closed the rail point nearest to it
(`SetSemaphore` takes the nearest one however far), and `F086_DESTROY` still opens it, so a mine away from the
track would act on some other track; Shift does not free it -, is placed **unarmed** (behave 0, as `F086_14` makes a mine born
in play; the map's mines are made so when the level is held, "mines unarmed until the level runs" in
`LocoFix.log`): a placed mine copied the behave of l12's (1, `BEH_AGGRESSIVE`, the palette's state
too), and armed from the start `F086_0` never closed its point - the test command `D` showed its rail
point with no semaphore in Run the level (no birth handler runs in editor mode), and its own army's
trains would drive onto it; then the point and its neighbour had `sem 4` + army a moment after the
level ran. (Since changes.md 463 a mine closes no point - its own army's trains drive over it safely - so the
unarmed placing only keeps the mine from going off before the level runs.) It is placed in the army of the palette's row and is marked with its
army by the editor (`draw_mines`: a square in the army's colour and MINE: ENEMY; the engine hides a
mine of another army than the player's, also on the held level, so the editor draws its sprite, and
`pick` takes it although its VID has the flag 0x800 - "select", editor-objects.md); the authors' marker (89) is marked MINE
1 IN 3: ENEMY, and its panel makes it a mine of the enemy's. In play the engine shows a mine to its
own army only (VID flag 0x20000), as it always did.
Checked in the game (a map made in the editor: a line, four of our locomotives, a citadel, Charybdis
beside the track, an enemy mine, a nest of each kind; played): the gate hit the locomotive beside
the citadel (`CITADEL 1 gate hits vid 5 army 0` in `error.log`) while its tower fired, Charybdis
pulled in and ate the one beside it, the mine blew up the two over it, the waves nest sent its green
flies and the guard nest a grey one while a train of ours was within 400 px; the citadel's ARMY row
set to OURS turned its tower green and back with Ctrl+Z.

Checked again (a review of every whole, POLIGON): the fort, the mining plant, the citadel, Charybdis,
the crusher, Scylla, a fly nest, a semaphore, the flagpole, the station, the border post, the level
exit, the oil derrick, both chimneys and the pool placed away from the track (where the cursor is),
each turned with R and its army changed with A, saved, loaded and saved again - the two saves the
same object for object (254), every piece at its offset for the new direction (the fort's guns at
(-32, -24) / (33, 23) for 32, the plant's gun on its side, the station's flag on its ridge for 64, the
chimneys' smoke and glow at their frame's top) and the faction pieces in the new army; run: the
runner found each (`CITADEL`, `CHARYBDIS`, `NEST`, `CRUSHER`, `SCYLLA` lines), Scylla and the crusher
bit and the nest sent its first fly. What changed in this review: the mining plant now goes onto the
track as the missions' (it went anywhere), the flagpole's and station's slots take every flag and
their default armies are the missions' (the enemy's, the neutrals'), a mine is placed unarmed.

**The rows of the ground's tools** (`editor_edit.cpp`, the section of the same name). While an object
of the palette is to be placed - the All objects and Vehicles entries - the row above the bar is the
quick strip of the palette: for All objects its chosen category (`strip_group`, `panel_strip`; the
decals' is DECORATIONS), CATEGORY n / m: (the category's name alone while nothing of it is chosen);
for Vehicles every vehicle, the palette's groups one after another (23: the locomotives, combat cars,
supply, civil, obstacles - since 2026-11-05; before, only the group last chosen in the palette window,
so after a start the two locomotives and no wagon), labelled with the chosen car's group and its place
among all of them (WAGONY BOJOWE 5 / 23:, POJAZDY: - `VehiclesHeader` - while none is chosen; padded to
the widest label, so the icons do not move when the group changes), the palette window's group choice
leaving it whole; the
icons of a page, the chosen one framed, the one under the mouse named right above it and in the status
line (`StatusStripHover`); a click picks it as the palette would, [ and ] step through it (for the
vehicles across the groups), < and > turn the pages. While the
Track tool is chosen, its row starts with MODE: LAY TRACK / PAINT BED (`g_track_bed`; PAINT BED: "The gravel
bed in the Track tool" below, since 2026-11-30); LAY TRACK holds RAIL: the plain, swamp and ice rails as pictures (each
in the colour its kind has on the map) and WHOLE / DESTROYED, COLOUR: the chosen kind's colour as swatches and OWN...
(since 2026-12-16, "The colour of a kind" above), and UNDER IT: NONE, the four gravel beds, the swamp's wooden supports and the three rail bridges
(the maintainer's design of 2026-11-30: "track should finally be just track"; his notes after testing it the same day
made the two free choices that combine - "Rail kinds and ramps" below), each a picture, the chosen one framed as the
strip's icons are, with a bridge the Bridges tool's HEIGHT group after them, then RAILS GO: UP / FLAT / DOWN (the ramp
of Ctrl+wheel and PgUp / PgDn), SNAP and GROUND UNDER RISING RAILS. The kinds' icons are made when the game is
assembled, as the palette's are: frames 0-5 of VID 944 (`patch_data.RAIL_ICON_KINDS`, the order of `RAIL_KINDS`) - the
middle 54 px of the kind's straight across (frame 1 of its 37, the rails alone: until the free choices the swamp rails
stood on their supports here), centred on the middle of the intact kind's rails so a destroyed kind shows its break in
the same place, fitted (BOX) into the atlas cell's inside: a straight piece of track running out of the cell at both
sides, the destroyed ones broken in the middle; its bigger copies come with VID 944's (1x, 2x, 3x). UNDER IT's beds
and supports are frames 11-15, after the water kinds (`patch_data.UNDER_ICON_KINDS`, `under_icon`): each with a piece
of plain rail lying on it - the bed's straight with the rail across its middle (the decal's top centred on the rail,
as the gravel shows in play), the supports' 25 under the rail as the Track tool lays them under plain rails - the
middle 64 px around the rail and half way down to what is under it, fitted the same way (the notes of 2026-11-30: the
bed icons were bare slabs of the decal's own picture); the bridges are the Bridges tool's pictures (VID 958). Until
2026-11-30 a kind was its rail sprite drawn by its anchor at the cell's middle: the rails 6 px above the frame's
middle, 76 px long in a 71 px cell (past the frame at both sides), the destroyed kinds' frame for that direction
a short broken curve, and at twice or three times the sprite stayed at its own size in a frame twice as big (a
rail VID has no bigger copy). While the Ground height, the Paint or the Water tool is chosen, a row of buttons stands above the bar's strip (Water: KIND - the five of `WATER_KINDS`, W cycles them, each a picture of its tile before its name, frames 6-10 of VID 944, `patch_data.WATER_ICON_KINDS`: the middle 80 px of the tile's first frame filling the cell, the chosen one framed and underlined; the Region tool's MAKES: the same pictures before the sheets' names, since 2026-11-30 - and SIZE, since 2026-11-06; before, the kind was W's alone): the depot
a dark plate the map shows through, with a thin brass edge (the maintainer's choice of 2026-11-30, voted for on the project's Discord among the windows' green glass, the bar's brass and this; it took the place of the depot panel's strip, VID 497, and is behind an object's panel too), as long as the row, centred on the view, the menu font (VID 2; VID 7 lit
for what is set and what is under the mouse, the set choice underlined; every text on the plate - here and on an
object's panel - has a shadow under it, the same text one pixel right and one down in a near-black copy of the font,
so it reads over light ground, snow and water as over dark ground: paulevs's suggestion on the project's Discord, taken
on 2026-12-01, `draw_text_shadowed`. The copy is made when the game is assembled, as the factory list's outline font
(changes.md 67): VIDs 1203, 1204, 1205 are the menu font's characters at the interface's three sizes in dark grey
16,16,16 - black is the fonts' transparent colour -, every language pack's font too (`patch_data.SHADOW_FONTS`); the
lit font has the same characters in another colour, so it uses them as well, and at twice or three times the
shadow is one pixel of the bigger font, two or three of the screen. A copy rather than the engine's colour shift
(the armies' gamma, which would add per-army palettes to the font's VIDs and change how the game's own texts are
painted) or the characters' masks filled by hand (decoding the frames again): drawn in the same lock as the text,
it costs a second text and nothing else, and a space - empty in the menu fonts - is drawn neither as a character
nor as a shadow. Measured with the frame profiler in the test rig (2026-12-01, 1920 x 1080, l11 / l18 / l07, the
rows' part `ed-rows`, medians of 2 s windows, four views each, other jobs running beside): Track 8.1 -> 8.6 ms
at the normal size and 17.1 -> 18.8 at twice, Paint 4.2 -> 4.8 and 9.2 -> 10.1, Bridges 2.4 -> 2.7 and 5.1 -> 5.5;
the frames' rate within the runs' noise. The set choice's underline (a Direct3D fill) has no shadow. A build without
the copy draws the texts alone). Ground height: the modes
RAISE/LOWER, FLATTEN, SMOOTH, RAMP, ROUGH, SIZE - n +, STRENGTH - n +, EDGE SOFT / HARD, TRACK, REPAIR MAP ("REPAIR MAP"); Paint: a
swatch of each texture (until 2026-11-30 after a MODE: TEXTURE / GRAVEL BED, the bed now the Track tool's) (its mean colour, the chosen one framed, its
name right above it under the mouse as the strip's icons have theirs - since 2026-11-20; the player's
own after them behind OWN:, see "Paint the ground"; `texture_groups` cuts them into groups no wider than
the view, as even as they can be, so no row runs off it: the 24 of the game are 480 px (25 and 500 px
until 2026-11-20, when the checks below were made, 23 and 460 px until the meadow on 2026-11-29), one group even at
640 x 480 or at three times on 2560 x 1440, and up to 32 own pictures may take two; the row's other
groups go onto the rows above when they do not fit beside them - at 1024 x 768 MODE, the textures, OWN: with
two pictures and LEFT OUT: share a row, SIZE, STRENGTH and EDGE above; at 1920 x 1080 all of it is one
row; at twice there MODE, the textures and OWN: are one), SIZE, STRENGTH (a fifth to all of the texture a pass: `ground_paint`'s
strength), EDGE (`weight` full to the edge). A group that does not fit
beside the others goes into a row above (the window's or the screen's width). A click on a button
sets it; nothing under the rows is painted, raised or picked (`on_options`, as `on_bar`). The right
button stays with the Ground height, Paint and Water tools (Esc leaves them): Raise lowers with it,
Paint and Water put the original back with it. Paint's pipette, Alt+click, reads `ground_texture_at`:
the editor keeps the texture of each pixel it paints (a byte a pixel, `NO_TEXTURE` for the original;
in each stroke's `PaintPatch` for undo, carried by the relief); a pixel it did not paint in this
session is recognized by the picture itself - a texture laid at full strength is its sample at the
pixel's place (in any of the eight ways it can be laid: TURN and LAYING, below), so the texture whose
sample 13 or more of the 25 pixels around match (within a step of each 565 channel) is the one there: a picture painted and saved before, or
painted by `map_tool.py paint`, names its textures too. Checked in the game (English and Polish): the
rows of both tools, HARD and STRENGTH set, the right button lowering, the wheel, a hill, a ramp from
level 70 up to it (106), rough ground, the level taken with Alt+click and Flatten (also with Shift)
going to it, undo; sand chosen in the row and painted, the right button putting the original back,
Alt+click on the sand ("texture: Sand (taken from the picture)") and on the original picture.

**The gravel bed in the Track tool** (`editor_edit.cpp` "the gravel bed in the Track tool",
`editor_ground.cpp` "the gravel bed's band"). Since 2026-11-30 (the maintainer's decision) the bed is painted from
the Track tool's MODE: PAINT BED (`bed_painting`, `bed_groups`): the rows, the brush, the strokes and their
history steps of the Paint tool's GRAVEL BED mode, moved as they were (`start_ground_stroke`, `ground_step`, the
right button, Alt+click, [ ], Ctrl+wheel and + - for the brush), and the Paint tool paints textures only; what
follows says "the Paint tool's GRAVEL BED" for what is now PAINT BED. From 2026-11-30 to 2026-12-03 a bed picked
in the palette (the RAILWAY group) or clicked in the Decals strip opened PAINT BED with LAYS: OBJECTS and that kind
(`bed_picked`); since then it is a decal to place like the others ("Ground, gravel bed, decals" above), and PAINT
BED's kind is chosen in its own row (or [ ], B). Alt+click in Paint on a painted band (the pipette) still opens PAINT
BED with the band's kind (`enter_bed_painting`). Before 2026-11-30, a bed picked there was a brush of the Decals tool
of its own (`start_bed_brush`, the same swap within the Decals brush's circle). The beds go under the plain and the ice rails and their destroyed (`plain_rail`); under an ice rail,
whose points stand 18 over it, the bed lies as deep under the line as under a plain rail (`bed_depth`,
`bed_rail`, `map_tool.BED_RAILS`). How the authors bedded their track: l02/l09/l15, l11,
l12 and l18 put a decal under every rail and have nothing under the track in the picture; l10
(desert), l16 (ice) and l14 (volcanic) painted the band into the picture and have no decals (l10's
~28 px across, l16's ~20, centred on the rails seen); l13 has neither. In play l02's decal beds show
as a band ~28 px across, darker than the sprite (~110, 100, 60 where the sprite's top is ~140, 115,
60). No campaign ground has a patch of gravel to sample, and a patch mirrored out of the decal's
60 x 36 px top repeats like a kaleidoscope, so the band is laid along the rail instead: MODE: GRAVEL BED in
the Paint tool's row - the Paint tool has two modes, TEXTURE (painting anywhere: the swatches) and
GRAVEL BED, the first group of its row, the one on lit and underlined and only its own options
after it; the status line starts with it ("Paint - TEXTURE: ...", "Paint - GRAVEL BED (dotted: where
it goes): ..."; before, the swatches and GRAVEL BED stood side by side and the bed's status line was
an older key of the same name, `StatusBed` defined twice in every pack, so it showed "gravel bed (B):
meadow" only), and the brush's preview dots the band's two edges along each rail whose line it
reaches (`ground_bed_path`, the line `ground_bed` lays it along, `BED_RISE` up), red with Shift
(then KIND - meadow 612, ice 615, volcanic 616, desert 617, the same variable as
the Track tool's B -, WIDTH 8-64 px, 28 by default, SIZE, STRENGTH, EDGE and UNDER THE WHOLE TRACK)
beds the plain and destroyed rails whose line comes within the brush, each once a stroke. A rail's
line is the quadratic curve from its end 0 through its middle to its end 1 (ENDS of `rail_rules.h`,
so curves, switches and ramps - each end at its point's height - are followed), 16 straight pieces,
7 px up the screen: the rail's sprite shows its sleepers 7 px above its place (frame 1's middle row
68 of a 150 px cell), and the band centred on the place looked 7 px low beside them. A pixel within
half the width of a line takes the nearest line's colour: the row of the decal's top (frame 1 of
`vid\<nvid>.vid`, columns 45-104, rows 52-87, each row brought to the mean brightness and darkened
to 13/16) by its distance from the line - the same either side, so rails joined either way round
match - and the column by the place along the rail, laid mirrored a whole number of 60 px to the
rail, so every rail's ends are on the same column. The rails beside those being painted share the
pixels without being painted, so a rail painted in a later stroke meets its neighbour without a
seam. On a picture of the map's own (`ground_own`) the band is painted (a pixel's texture becomes
`BED_TEXTURE` + the kind) and the rails' decal beds are taken away - the band is their bed now, and a
decal over it would show the bed twice; on a campaign terrain whose `lNN.vid` is not yet the map's
own the decal of the kind is laid under each rail instead (one of another kind replaced) - until
2026-11-06, see below. The right
button puts the original picture back in the band - the original of the ground point each pixel shows now, relit for
its slope (`original_shown`, as Paint's right button; since 2026-12-17, before the pixel as read, so on ground moved since
the load the band taken away showed another point's colour) -, or takes the decals away; Alt+click takes the
kind painted there, else the kind of the nearest rail's decal, else the kind whose mean colour the
picture has near a rail (`ground_bed_at`). A stroke or the button is one step of the history (the
picture's rectangle and the decals laid and taken). New track still gets the decal of the kind (B),
the band's look and width in play. Since 2026-11-06 (the maintainer's rule) the two are separate:
the Paint tool's GRAVEL BED has LAYS: OBJECTS (the default, `g_paint_objects`) and LAYS: BAND.
OBJECTS swaps the game's bed objects under the rails the brush reaches on any map, the kinds shown
as their own pictures in the row (`start_ground_stroke` goes straight to `start_bed(erase, true)`
without `ground_paintable`, so the picture is neither read nor made the map's own; the right button
or Shift takes the rails' beds and any loose bed in the brush away - a bed placed there as a decoration
too -, one step of the history a stroke; UNDER THE WHOLE TRACK lays `lay_bed` under every
plain rail; STRENGTH and EDGE are not shown). BAND paints the band and only the band
(`start_bed(erase, false)`: a campaign terrain's picture becomes the map's own, as the Ground height
tool makes it) and leaves the rails' bed objects where they are. The right button of OBJECTS
took the beds away from the start, but its hint and status line said what BAND's does ("right: original
back", "the right button puts the original back"), and where the track's bed is painted into the ground
(the sandbox, a map bedded with BAND) it found no object and said nothing - the maintainer took the objects
for not removable (2026-12-03: "the bed made of objects should also be removable - painted away, not only
painted over what is there"). Since then OBJECTS has a hint and a status line of its own ("right: beds away",
`HintBedObjects`, `StatusBedObjects`: no width, strength or edge, which the objects do not use) and a right
stroke that finds no bed object says so ("no bed objects under the brush - a bed painted into the ground goes
with LAYS: BAND", `MsgBedNoneTaken`). Checked in the test rig on the sandbox before the change: a right stroke
over its main line took nothing (its bed is painted), ICE laid under 16 rails, a right drag took the 16 away
("16 taken away"), undo brought them back (`build\rig\bb-bed-before`); after it (`bb-bed-after2`): the hint
"right: beds away" and the new status line, ICE under 16 rails, a right drag over half of them "9 taken away" with the
rail points the same before and after (`D`), undo and redo, a right drag over the painted branch "no bed objects under
the brush ...", and LAYS: BAND as before - 13 rails painted, the right button's original back over 9, both undone.
Taking away still had no place in the row, and the maintainer asked for one (2026-12-03: "wasn't there meant to be
a NONE here too?", LAY TRACK's UNDER IT has one): KIND: starts with [NONE] since then (`g_bed_away`, the row's
`OptBedNone`, its tip `TipBedNone`), and [ ] step through NONE and the four kinds in the row's order. With NONE
the left button's stroke is the right button's (`start_ground_stroke` sets `erase`): the bed objects under the
brush away with OBJECTS, the original picture back in the band with BAND; UNDER THE WHOLE TRACK takes every
rail's bed object away (`take_bed`) or puts the original back under every rail (`ground_bed` restoring), one
step of the history, and a whole-track sweep that finds no bed object says so (`MsgBedNoneOnTrack`). LEVEL THE
GROUND UNDER IT, beside it in the row (`level_under_track`, since 2026-12-03), is for track laid before: the ground under
every rail of the map put the way a line is laid now (`rail_ground` with HARD: the cells a rail crosses and the ring round
them at its level, raised where the rail stands above them, the next ring half way), rails on the swamp's supports and on a
bridge's deck left out, one step of the history, the picture following, and the message says how many cells under how many
rails. The gravel bed is an embankment drawn 18 under its rail and against the ground's depth, in play as in the editor:
over ground at the rails' level its top shows as a narrow band, over lower ground more of its slope, and on ground that
changes cell by cell - the one cell wide strip of the old rule, a soft flatten's edge - its edge is torn into bites and
points, at the bends too (the maintainer's "tracks can fall out a little on the bends"). Checked in the test rig on his map
of 10:18 (`build\rig\g2-level2-his`, three views): 5422 cells under 217 rails, the torn edges and the points at the bends
gone, the beds an even band; undo gave the map back. With the old rule only (`g2-level-his`, without raising) 2302 cells
under 204 rails, and the rails standing over the ground kept their torn embankments. All eight curves laid with a bed on
level ground (`g2-curves*`, both rules) show no point at either end: the point is not the bed's own picture nor its place
(under the rail's place and direction, 18 below, as the missions have it), it is the ground under it. The
preview's dots and the brush's circle turn red, as with Shift, without the kind's colour beside the brush; the
hint says "drag along the rails: the bed away" (`HintBedAway`, `HintBedAwayBand` adds "original back"), the
status line starts with what a drag does (`StatusBedAway`, `StatusBedAwayBand`), and choosing NONE, LAYS: or
PAINT BED with it says it in the message line (`MsgBedAway`, `MsgBedAwayBand`). The right button does what it
did whatever the kind. NONE is PAINT BED's own: `g_bed_kind` (and `g_bed`, the bed of new track) stays as it
was, so LAY TRACK's UNDER IT, B and V are not changed by it; choosing a kind again (a click, [ ], Alt+click)
leaves NONE. Checked in the test rig on the sandbox (`bn-none-en`, `bn-none-pl`, `bn-none-pl2`): the row with [NONE] first, lit when chosen, in English and Polish (BRAK); ICE laid under 16
rails, LAY TRACK's UNDER IT showing ice; NONE and a left drag over part of them "6 taken away", the rail points
the same before and after (`D`), undo and redo; UNDER THE WHOLE TRACK with NONE "181 rails, ... 10 taken away"
(the rest), undone; LAY TRACK's UNDER IT still ice afterwards; ICE chosen and a right drag "5 taken away", undone;
LAYS: BAND, a band painted over 13 rails, [ [ to NONE and a left drag "8 rails, painted into the picture" with
the original picture back under it, undone; an ice band over 21 rails, then NONE and UNDER THE WHOLE TRACK "181
rails, painted into the picture" with the original picture back along all of it, undone - the band back
(`bn-band-whole-ice`). The Track tool's row shows the four beds as pictures (GRAVEL BED: ..., NONE;
the same `g_bed` B cycles) so the bed of new track is chosen by sight. Before, the strip's beds
painted the band where the picture was the map's own and the band took the decals away, which looked
like a dummy bed to the maintainer, and the swap sat among the decorations instead of beside the
painting. Checked in the game (Polish and English): POLIGON's junctions
and curves bedded with a stroke (meadow), the kind ICE and WIDTH 40 over the main line, undone and
redone, desert UNDER THE WHOLE TRACK (166 rails, one step), the right button putting POLIGON's
original back over three rails, Alt+click naming meadow and ice; on mission 2 (a campaign terrain)
a stroke replaced 18 meadow decals with ice ones, undone and redone, Alt+click "taken from the
decal"; ICE chosen in the Paint tool and the Track tool's status line showing the bed 615, B
cycling it on; Alt+click on a band of a picture saved before (POLIGON's, painted by
`map_tool.py paint`) - also in the texture mode, near a rail - naming its kind.

**Wrecks on the track** (`editor_edit.cpp`, the section of the same name). The palette's Wrecks group
has five objects - the burnt carts and cars 13, 94, 57, 22 and 92 (class OBJECT, flags 0x4040,
moveMask 0x17, 5-7 hp) - and three decals (93, 96, 98: painted into the ground in play). The missions
stand 42 of the objects' 45 on the track: 0-40 px from a rail's middle, 6-8 above the rail (3 below
its points), turned along it (a rail of direction 6 has them at 64 or 192, 13 at 32 or 160, 20 at 96
or 224, 0 at 0 or 128); the decals they keep off it. So a wreck object placed or dragged within 40 px
of a rail link on the screen (`track_spot`, the cars' reach) goes onto the link nearest to the
cursor, 3 below its points, turned along it the way nearer to the direction chosen (R turns it
round there, also a selected wreck on the track), the preview and the status line showing it;
elsewhere it stays where it is put. The decals are not snapped. In play a wreck on the track does
not stop a train - the cars' moveMask (0x8) has no bit of its - but is run over: `Train_MoveCars`
gives 5 damage to what has VID flag 0x4000 ("run over") in the first car's box, so the first train
that passes crushes it (seen: a wreck put on the track of a patrolling locomotive was gone after its
first pass).

**Trains, the vehicles' palette, patrols** (`editor_edit.cpp`, the section "trains"). The strip's
Vehicles entry opens the palette with the 23 ENGINE VIDs of `objects.res` in their own groups -
locomotives (5, 10), combat cars (20, 25, 27, 30, 80, 62, 75, 90, 82, the zeppelin car 35, the
kamikaze 97, the bogie 15), supply (the ammo car 45, the repair car 85, the tankers 55 and 56), civil
(the tub 60, the passenger car 50, the goods car 95) and obstacles (the big stone 351, the invisible
railway killer 99) - named by the game's `[Units]` (27 and 99, without one, by `[Editor]`), their
icons the state bar's (`iconFrame` of the turret's weapon, else of the car's; the stone's frame 29
is a flat cell, so it gets its own sprite); All objects leaves these groups out. A car is placed
on the track: the rail link nearest to the cursor within 40 px (`g_railMap`, the screen position
y - z; where two tracks are within reach, the nearer one), facing along it - R turns the preview the
other way -, created there so that `Engine_Construct` (`Engine_PutOnRails`) puts its two ends on the
rails (`keep_on_spot`: PutOnRails takes the rail point nearest in 3D, which beside a crossing may be
the other track's - then the car is put again nearer the spot's point); next to a train's free end met
along the rails within 36 px (the car put right at the train's end, a quarter of a car between them at most;
70 until 2026-12-02, then 140 for a day and 72 for an hour, from which a car
jumped to a train from much too far) it is coupled behind it (`Engine_AttachToTrain`), on
a car in the middle of a train on the same link it is refused; where no end is met that way and the cursor is within
32 px on the screen of a train's free end (`nearest_free_end`: a car standing beside the end, on another link or
where the cursor's own link leads nowhere), the car is placed at that end and coupled there. The 36 px are the
rails' measure (y 1.5 times, the measure of the links' lengths) from the car's middle to the train's end, the same at
both ends of a train, either way it faces, on a horizontal, vertical or diagonal track - on the screen that is 36 px
along a horizontal track, 24 along a vertical one and about 30 along a diagonal (`plan_car_at`: the train met first
along the rails each way, a link beyond the reach, the one whose end is nearer; the end at the cursor on the screen
only for a train whose track the cursor is not on). Before 2026-12-09 the walk itself stopped at 36 and met a car only
at its rail points, which lie up to a link past its end (37.5 on a vertical track, 52 on a diagonal), the screen's
32 px around an end counted on the train's own track too, and a car coupled there could be refused as "onto another
track or branch": measured on four straight tracks, a train of three each way, a car clicked every 4 - 5 px from each
end coupled up to 33 at one end and 45 or 48 at the other on a vertical track, cars matched at 38 - 48 being refused
there (the maintainer could not add a car at a train's top end), and up to 35 - 38 on the diagonals; now at all 16 ends
the farthest click coupled lies at 33 - 36 and the nearest one left alone at 37 - 40. The army decides
which trains a car joins (`couples_with`). With the army left to the game - the palette's ARMY row, or the bar's
marker, at AS IN THE MISSIONS (`army_left_to_game`) - a car placed at a train's end is coupled to it and takes the
train's army, whatever army the missions give its type: the preview shows it in the train's colours at the coupled
spot and the status line says so ("Nuclear Mortar: joins the train of VID 20, placed as ours", `StatusCarJoins`;
after the click `MsgCarJoined`). The missions give some vehicles to the enemy (the Nuclear Mortar 75, VID 62) or the
neutrals (the Goods Car 95 and four other civil and supply cars), and from 2026-12-03 to 2026-12-10 that army counted
as chosen: the maintainer's Nuclear Mortar put behind his own engine and gear platform stood alone as the enemy's
(changes.md 243). An army chosen on purpose - the ARMY row, the marker or K set to OURS, ENEMY, NEUTRAL or PIRATES
(K while placing sets the row; A until 2026-12-10) - is kept: the car is coupled only to a train of that army, and next to a train of
another one it stands alone in it and the status line says so ("Gun: placed as enemy - not coupled to the train of
VID 25 (ours)", `StatusCarOtherArmy`), and a spot on that train's end car, closer than 44 px to its middle
(`CAR_APART`), is refused ("a car of a train stands here", or `WhyCarOtherArmy` where the end is met along the
rails). Until 2026-12-03 the car was coupled and took the train's army whatever was chosen, and the preview showed it
so (changes.md 150; the maintainer: switching the army of the object placed stopped working - his log has an enemy
gun car and an enemy gear platform put behind his own engine and placed as his own). Cars come only from the
palettes (the All objects palette hands a car to the Vehicles entry); a paste or Ctrl+D lays copied cars as they
were copied, coupled to each other and in their own armies, and joins no train. A whole train changes its army with
K on it. **One coupling, C** (2026-12-10; the maintainer: "coupling and uncoupling in the editor are to be one
system, not the mishmash of now: one key, C, and correct uncoupling and coupling in every case"). Two trains become
one only through `join_trains` and a train comes apart only through `cut_between` (`editor_edit.cpp` "one coupling
for everything", "C: the coupling at a car's end"):
- C acts on the selected car's end nearest the cursor (`coupling_now`, `step_for`). Coupled there: the train comes
  apart between the car and that neighbour, every car keeping its place and ends. A free end: the train met first
  along the rails from it whose end is within `PLACE_COUPLE_REACH` (36 px, `ends_gap`; 300 px until the maintainer's
  word of 2026-12-11, "too far") is brought and coupled there - laid car by car behind the end
  with the engine's coupling, the gap closed, each car facing as it did - and takes the selected train's army.
  Nothing to do there: the status line says why (`WhyCNone` no train's end along the track within 36 px,
  `WhyCOtherTrack` the nearest end is on another track, `WhyCMiddle` the track meets a car in the middle of a train).
- A box of several cars (`step_for_box`): cars of one train, one after another, are cut out as a train of their own
  (not one after another: said); cars of two trains join the two where their ends meet along the track, the train of
  the car clicked last staying; the whole of one train: C on the car clicked last.
- The car's panel has the same as one row, COUPLING (C): UNCOUPLE IN FRONT / UNCOUPLE BEHIND where the car is coupled,
  COUPLE IN FRONT / COUPLE BEHIND at a free end with a train to bring (`step_at_end` for each end; IN FRONT is the end
  toward the train's head) and TAKE IT OUT for a car in the middle.
- Placing a car at a train's end couples it through `join_trains` (the rules above, unchanged), and so does a train
  dragged or pasted (Ctrl+V onto a track) so that its free end touches the free end of a train of its army - its end
  car's middle within the 36 px of a placed car (`join_touching`); the moved train is brought, so it closes the gap, in
  the same step of the history as the move. Touching a train of another army it stays apart and the status line says
  so ("- not coupled to the train of VID 20 (ours): another army, C couples it"). Trains dragged together stay as they
  were among themselves; Ctrl+D lays its copy beside the original and couples nothing.
- A train's order (PATROL, DRIVE TO, GUARD, AREA, a target, the hunt) is kept by one rule (`settle_order`, on the
  train's first car): joined, the staying train's order, else the one brought in gives its own; apart (C, TAKE IT OUT,
  a cut-out, a car deleted - `delete_objects`), the part with a locomotive (VID 5 or 10) keeps it, and when both or
  neither have one, the part of the train's first car. Before, the order stayed on whatever car held it: after R and
  an uncoupling the lone last car kept the train's patrol, two trains coupled kept two orders, and deleting the car
  that held it lost it.
- In the Select tool the selected train shows its couplings (`draw_couplings`): a small green square between each two
  coupled cars, an orange one where a free end touches another train's free end without a coupling (14 px on the
  screen); the place C acts on is a bigger square - orange where it uncouples, green where it couples (the train it
  brings circled), red at both ends of a cut-out - and the line under the status line says what C does
  (`coupling_status`: "C: uncouples here, between VID 20 and VID 75 - trains of 2 + 1 cars").
- U and Shift+U, which uncoupled in front of and behind the car by the engine's chain (after R the other way on the
  screen), are gone (U says so); the panel's UNCOUPLE row (IN FRONT OF IT (U), BEHIND IT (SHIFT+U), BOTH SIDES) and
  COUPLE (C) row became COUPLING (C).
Each is one step of the history. The engine's coupling (`Engine_AttachToTrain`) decides the joined train's head: a car
coupled at a train's head end turns the train round first, so the old last car leads, as in play. Until 2026-12-10 C
was "the nearer free end" with no picture of which, and the other train took the selected one's army without a word.
R turns the train round - `Train_Reverse` swaps its head
and every car's ends and toggles every car's "stands backwards" flag (engineFlags bit 0), which keeps
each car facing the way it was (nothing turned on the screen, a lone car neither); the editor toggles
the flags back, so every car faces the other way and the train's order is reversed, every car on its
rails -, E turns only the selected car round in its place of the train (its flag toggled,
`Engine_UpdatePosition` turns it; between the same neighbours, on the same rails; a lone car is its
train, E = R); a gun cart's turret (its linked object, `link` +0x40, made with the car and not kept in
the map; at rest it faces along its car) turns half a turn with its car, in the same step of the
history. The map keeps no flag: the load sets it again (Engine `ACT_RESTORE`) only for a car whose
saved direction is exactly opposite its front end's link (the smaller of the two differences over 127,
as `Engine_AttachToTrain` decides it), while `Engine_UpdatePosition` gives a car a direction a step or
two off its link's (193 on a link of 192) - so before every save (`edit_before_save`, from `save_map`)
a car standing backwards gets exactly that direction (a 256th of a turn: nothing to see), and a turned
car comes back from a save and a load turned (checked: a locomotive turned in the middle of a train and
a mortar at its end, saved, loaded, and in Run the level driven both ways by the enemy's AI, coupled,
each car's look kept through the AI's turns). A drag lays the whole train again with the dragged car at
the spot under the cursor and the others before and behind it in their order, each with its way in the
train, Del deletes the car and Shift+Del (the Delete tool with Shift) the train, K sets the army of the
train. Its panel (the right button) has the army, TRAIN: turn round / turn car (with a neighbour),
COUPLING (C) (above), PATROL: none / to a point... (the next click on the track is the far end) and
DELETE: car / train. Every change keeps the couplings, both ends (`RailPos`), the turned-round flag
and the patrol of every car of the map before and after it, so undo puts every train back
(`ACT_UNDO_REMOVE`/`INSERT` of a car unlink and relink its neighbours; the couplings are set again
after them). A patrol is not a command kept in the map - `Engine_Action` has no case for
`ACT_PATROL` (36), so it would do nothing - but the script's `PatrolEngine` in main()'s editor
block: `PatrolEngine(FindNearestSprite(GETSPRITE_VID+<first car's VID>, x, y, 20), to_x, to_y);`
with the far end's screen position (`Engine_CommandToPoint`: COM_ENGINE_PATROL from where the train
stands to that point and back); a loaded map gives the block's patrols to the trains standing there.
A train needs a locomotive to drive (a tub alone stays: the missions' civil trains are a locomotive
with tubs). Saved, a car's SPRD is the missions' 40 bytes - both `RailPos` and the ids of the cars in
front and behind -, its couplings the same both ways as in all 20 missions (checked over the 197
cars).

**A train's activity, life and ammunition** (2026-12-10, `editor_edit.cpp` "a car's activity, life and ammunition",
`unit_state.cpp`; the maintainer: one key always for the army, K; A for the selected car's activity and Ctrl+A for the
whole train's, as in the game; a vehicle's state is its life, its ammunition and its activity, of one car or of the whole
train). Until then A stepped the army, and a change of army also set the activity the army's rules give
(`faction_behave`), so the author could not have a passive train of ours or an active neutral one. Now the army and
the activity are apart:
- K steps the army of the selection - every selected object of a box, one step of the history (`set_army`,
  `MsgArmySeveral`) - and, while placing, of what is placed; the behave bits stay as they are (`group_army`).
  `faction_behave` runs only when an object is placed in a neutral's or a pirate's army. A while placing does nothing.
- A on a car toggles that car's activity as `Unit_ToggleBehave` (0x44cb60) does - a weapon power of 0 sets or clears
  behave bit 1 (`BEH_AGGRESSIVE`, the only bit `Engine_UpdateAttack` reads for taking targets), another bit 2 -, Ctrl+A
  the whole train's as `Train_ToggleFire` (0x407d70): every car the opposite of the selected one's, bit 1 where the
  car's weapon power less its mass is at most 1, else bit 2 (`activity_key`, `set_activity`, `OpActivity`; a box: the
  selected cars, or with Ctrl their trains). Behave is saved with the object, so a map keeps it as the game does.
- The car's panel: SETS: THE WHOLE TRAIN / THIS CAR (`g_state_one_car`, for the rows under it), ACTIVITY: ACTIVE /
  PASSIVE (the game's word, strings.ini 459; for the whole train it sets the locomotive's bit too), LIFE: - n % + in
  steps of 10 % (Shift: 1 %, changes.md 430; the percent the author set is shown, `unit_state::life`) and AMMO: - n OF m + a shell at a time (a car whose gun has no limit, 999999, or no gun: no row);
  both numbers can be typed too (editor-mission.md "A number typed into a row", changes.md 479: `set_life`, `set_ammo`). A
  fort, a tower and the other armed buildings keep IT FIRES: the game has no activity switch for them.
- The life and the shells are kept by a command at the bottom of the car's own stack, `{171, life % or -1, shells or
  -1, "Stat"}` (`ACT_UNIT_STATE`, `CommandList_PushBottom` 0x438790), which `Level_Save` saves with the object's other
  commands (as the frozen frame's 170). At each level load (`unit_state_level_loaded`, from the Level_Load wrapper after
  `editor_level_loaded`) it is applied: `ACT_SET_HP` 88 with the share of the type's `maxHpArmy` (+0x388) on the car and
  its turret (the linked object whose VID is the car's +0x5c), and `ACT_ADD_AMMO` 93 by the difference of shells (Unit
  ammo +0x80 is shells x 64); outside the held editor the command is then taken out of the stack, so nothing in play
  sees it. The difficulty rescales the full value afterwards (`Vid_SetHpCoeff`), and the car keeps its share. Both -1
  removes the command, so a car never changed saves the same bytes as before.
- Every step is one step of the history (the object's state keeps `life`, `shells`); copy and paste carry them in the
  clipboard's tail `OLX2` (per object: life, shells), after `BAKD` and `OLX1`.
- The held level draws every car's life and ammunition bars and the activity dot of every army, not only the
  player's, beside what the engine draws itself (`draw_activity_points`).
- A car placed new takes the behave of one of its kind on the map, or of the missions' first one (`copy_unit_state`,
  the palette's table). The infantry car (VID 82), whose shells are its robots, stands only in l15, both of the player's
  with behave 0, so it came passive while every gun car came active; since 2026-12-10 (the maintainer's word) `create`
  gives a new one bit 1 in every army. A paste, an undo and a mirror give a car its own state back; a map saved before
  keeps its cars as they are (A once on such a car, or placing it again). The arrivals' cars are made in play by the
  runner as the authors' `StartCreateTrain` makes a train - the weapon's default behave, bit 1 added for every army but
  the player's - so a player's arrival has its gun cars and its infantry car alike passive.
Checked in the test rig (ts6, English and Polish, ptest: a mortar, a locomotive and a mortar of ours patrolling, the
enemy's gun train driving near): A on the first mortar - only its behave changed (1 -> 0); Ctrl+A - all three (the
locomotive 2 -> 0); K - the army of all three 0 -> 1, the behave as it was; three Ctrl+Z took back the army, the
train's and the car's activity, in that order. The whole train at 40 % and 3 shells (THE WHOLE TRAIN) was saved,
loaded ("unit state: VID 25 at 1341,1375: life 40 %, shells 3 of 20 (hp 20)") and run: the record has hp 20/50 and 3
shells at the start, 30/75 once the difficulty set the full value; Ctrl+Z took back one shell's step and Ctrl+Y redid
it. With THIS CAR only the selected mortar had 40 % and 3 shells; the whole train passive and then A on the other
mortar: in play that one, active, fired a shell within 3 s (20 -> 19) and the passive one kept its 3 all the run.

**The golden gear and its family** (2026-12-02). The campaign's golden gear (VID 835: `vid\835.vid`, a turn of 32
frames, its halo 558 linked on it), its pedestals (832 open, 833 closed - 833 is the state a click on 832 turns it to,
`F832_9`, so the palette lists 832 alone), the gear temple (803) and the gear house (806) are placed from the palette
as the game has them; a standalone 558 (All objects only) shows nothing at ground level, as it is only the gear's
halo. The campaign places the gear in mission 20 alone (by an open pedestal), the pedestal in missions 1 and 20, the
gear houses in 2, 3, 5 and 9; it never puts the gear on a car, and its plain platform car (VID 15) stands on none of
its maps. A car carrying the gear is the example mod `gear-car` ([mods.md](mods.md) "The second example: the gear
platform"), not a type of the game's: both are the game's own objects joined as a mod joins a car and its gun.

**On the train's own track** (2026-11-05). What the editor does to a train never takes a car onto a
neighbouring track. R, E and an uncoupling lay nothing again (the log says "rail points the same" / "ends kept").
C and a placed car find their partner by walking the rail links (`rail_walk`) from the car's free end -
the end farther from its neighbour, on from the farther of its end's two points - up to 70 px: a walk
goes on through a point only on a link that turns at most 0x30 from the way it came (a train turns
sharper only by reversing), so from a junction's stem it takes either branch but never one branch back
into the other, and it keeps to its line at a crossing; the first car met is the partner, and a train
on a parallel track or across, however near by the straight line, is not (the log names what the
straight line would have taken). The editor's track has no switch state: the engine's route search
chooses the branch when a train drives. A drag and a placed car go onto the link nearest the cursor
(`track_spot`, its distance and the next link apart in the log); the cars are laid from the spot along
the links by the engine's coupling, and the result is checked (`lay_problem`) before it is kept: every
car on the rails, none folded back on itself or over another car of its train - the engine turns the
rails back at a dead end (`RailDot_LinkTowards` at a point of one link), so a train too long for the
track from there folds -, none over a car of another train, none (for a drag) on a point the walk from
the spot does not reach; on a problem every car is put back where it was and the status line says why
("the train stays where it was: the track from there is too short for the train (a dead end)").
Engine_PutOnRails also couples to a car standing at the spot (`Engine_FindAdjacentCar`, by the points'
occupant): the cars leave their points first and `occupy_all` sets every car's points again after each
operation. The engine's chain has each car's front end toward the car in front (`Engine_AttachToTrain`,
`Train_MoveCars`), as the campaign's trains are laid (all but 4 of their couplings); POLIGON's two
trains had every car the other way round - in a run the engine logged `ENGINE 5: 0 rail 1`, `zmdots5`
and `zmdots6` (`Engine_UpdateRear`'s unusual cases) for them in `error.log` -, so R, E, C and a placed
car first give such a train's cars their ends swapped and their flag toggled (`normalize_chain`: the
same place and look). game/maps.new/sandbox now has them the campaign's way (2026-11-06): each car's
two rail positions swapped in its data (the chain's ids kept) and the east train's direction 128 ->
129, exactly opposite its new front link, so the load sets the "stands backwards" flag (128 is 127
off and would not) - the rows an E twice on a car of each train and a save give; loaded, both trains
list as before with `back 1` (`D0:0`), and a run logs none of those lines. No map shipped has such a
train any more (the 20 missions, the template), so there is no normalize at the load: a map made from
an older POLIGON keeps them until R, E or C touches the train, and only the log lines show it. The `edit:` lines of `LocoFix.log` give each decision
(`move train ... to the link ... laid / <why>`, `coupled ... px along the rails`, `couple ...: no free
end along the rails (by the straight line: ...)`, `turned car ...`, `turned round ... rail points the
same`, `uncoupled in front of / behind ... every car's place and ends kept`), and the test step `D<x>:<y>` lists the trains near the
point with each car's direction, flag and rail points (`D0:0` every train). Checked in the game on a
copy of POLIGON: R on the double track of the bottom line (two tracks 50 px apart) and beside its
junction; U; C on the same track (coupled, 2 px) and with the only other train on the parallel track
(none - 54 px by the straight line); a 3-car train dropped on the near track of the double track (the
cursor between the two), on the junction (laid through it into the loop), with its middle car at the
end of the factory spur (refused: a dead end) and in the spur's middle (laid); a car placed between the
two tracks, nearer the upper one (on it, alone) and nearer the lower one (on it, coupled 38 px along the
rails).

**At a dead end** (2026-12-22, 484). A dead end's last rail point lies half a link inside the rail's drawn end:
17.75 px on a level track, 12.5 px up the screen on an upright one (18.75 in the links' measure, where y counts
1.5 times). Engine_PutOnRails stood a car put at the end with its end on that last point, so its outer end stayed
17.5 px (level), 12 px (upright) or about 21 px (diagonal) short of the drawn end - and, aimed a little inside on
the far side of the last link's middle, the same call stood it nearer (its inner end on the point before, its outer
end 12.5 px past the last point; the stone VID 351 past the drawn end): "at a track's end they can only be put
too far away", and sometimes not. Now, within a dead end's reach - the car's middle aimed nearer the end than
where the engine's placing stands it - a placed car and a dragged single car (`end_place`, `put_at_end`) has its
middle follow the cursor along the last
link, out to where its outer end stands at the drawn end (`END_OVER`, half the last link past the last point) and
no farther: nothing hangs past the rail. The car's half length is its `Weapon.length` / 2 (24 for every car, the
stone 31.5). The two rail positions are written whole (the log line "VID ... at the dead end ..."). `Train_Update`
moves a front toward its link's other point (the distance grows) and takes one past a point of one link as arrived
(put back to the point, speed 0, a move's or patrol's order ended), so only a car's rear can stand past the last
point. So the front is always the inner end, going in from the last point (from the point before along the next
link when the inner end lies behind it). The rear counts from a point on the car's front side along a link toward
its back (`train_fold.cpp`): from the point before toward the last point, its distance past the link's length -
`Engine_UpdateRear` lays it so again each frame (its third branch, the second when the front is on the point
before) and Engine_UpdatePosition runs the line on past the point. A car that looks out to the end gets the "stands
backwards" bit, as `Train_Reverse` gives it, and the load sets the bit again from its direction. In the rig a front
written past the point either never drove away (a patrol ended at once) or, a rear counted from the last point, was
laid folded by the second branch and put back on the last point by the fold fix at the level's start. `RailPos_Save` / `RailPos_Load` keep the distance as
it is (`<< 16`, `>> 16` signed), so the place saves and loads unchanged. A car coupled at the end, a
car where another stands, and every place elsewhere on the track take the engine's placing as before; a drop
past the drawn end is refused as before ("no track where the car was dropped"). `lay_problem` measures the ends
out to `END_OVER` too, so a coupling or drag that leaves a car at most half a link past the last point is laid,
not refused.

A train of several (`settle_at_end`): the engine lays a train from its first car - each frame `Train_MoveCars`
puts every following car's front on the rear of the car in front and `Engine_UpdateRear` lays its rear a car's
length behind - so only the first car's front is the train's own, and that front cannot pass the last point. A train
stands at a dead end with its LAST car there, that car's rear past the last point out to the drawn end (for a car
with a car in front `train_fold.cpp` lays a rear past a buffer stop on the line of its link), the others in front of
it at their spacing. A train the editor laid with its outer end at the last point - a drag, a car placed and
coupled, C, R, a paste onto the track; every operation's `commit_cars`, and `move_train` itself so that the drag's
picture shows it - is moved out to the drawn end: when its first car is the one at the end the chain is turned
(`Train_Reverse` alone: every car keeps its look, as a train the game turns round, and the train's order goes to the
new first car), then the first car's front goes back along the rails by the distance missing (`front_back`) - or on
(`front_on`) when the outer end lies past the drawn end, as a car laid behind another placed a little out does on a
diagonal (81 along a last link of 51, the drawn end at 76) - and every car is laid again from it as `Train_MoveCars`
lays a standing train (each rear by `Engine_UpdateRear`). On a link that is not level the rears come a link unit or
two off the distance moved (a paste at an upright end: 36 -> 57 for 55), so the move is repeated, at most twice, by
what is still missing. The result is checked (`lay_problem`); with a problem the train is put back as the engine laid
it. A train dropped with its outer car on a dead end's last link nearer the end than the engine lays a car whole (its
two ends would both be counted from the last point - folded, and refused as "too short") is laid first with that
car's outer end on the last point, then moved out the same way, so the drag's picture shows it at the end. A train
standing at both ends of a stub it fills is left as it is, and one too long for the track there is refused as before
("the track from there is too short for the train (a dead end)"). A block moved, turned or mirrored with its rails,
and a paste with rails, keep each car's ends as they were (`put_car_ends` lets an end's distance run to the drawn end
on a link to a dead end).

A car Engine_PutOnRails stands folded - its two ends closer than `CAR_FOLDED`, which happened with R before
placing at the west end of a level track: direction 128 asked, the car stood across its track (a map maker's
picture, 2026-12-22) - no longer counts as on the spot (`keep_on_spot`): at a dead end it goes to the end place
facing the way of the track nearer the direction asked, elsewhere it is put again and, still folded, not placed.

Checked in the rig on a test map with eight dead ends (level, upright, two diagonals): placed with the cursor at
the drawn end, 20 px beyond, 10-45 px inside, after R, for VID 5, 30 and 351 - the outer end 0-1.5 px short of the
drawn end, none past it; a single car dragged to the end, short of it and 60 px past it (left where it was, as
before); saved, loaded at the same places, and played: a locomotive at each end driven away on a patrol and back, a
car coupled behind one at the end staying coupled; the missions l15 and l20 loaded and saved again with every
object's data the same as the build before gives. Trains of two (a locomotive and a gun car, either at the end) at all
eight ends, placed, dragged by either end car, pasted onto the track, turned with R, uncoupled and coupled with C:
the outer end at the drawn end, the other car coupled at its spacing; an eight-car train built at a diagonal end
kept there as each car was added, and dropped at a level end too short for it refused; undone and redone, the map
saved the same as before the undo; saved and played, every train held its place at the level's start and drove its
patrol away and back coupled - except at the bottom end of the upright track, inside a push line of the test map.
With the test map's push lines taken out of its level script, single locomotives and trains of two (either car at
the end) held and drove away and back at all eight ends; with only that one line back, only the bottom end's
locomotive stood still (and the top end's drove down into the line and stayed there), on the build before as well.

There every car - our end place, a train, the stone, a mod car 80 long, and the build before's own placing - was
moved in 12 px within the first two seconds of play, its outer end on the last point, and a locomotive there then
ended every order at once. That was the test map, not the game: it was made from the sandbox and kept its six push
lines, which the editor writes into the level script as `SetPushLine` calls (`PUSH_LINES 0` in the script, the
probe's first try at taking them out, does not touch those calls), and one of them runs from the middle of the
upright track down to its bottom end. `Train_Update` turns a train whose front faces against a push line
(`pushLink` of the point ahead is the link back) round with speed 0; turned, its front is on a pushing link
(`pushFlag`), so the train is marked `pushed`, creeps at 0.035 (`Engine_Accelerate`) to the line's end - here the
dead end's last point, where it is put back - and starts none of its orders while pushed. A locomotive placed at
the top end drove down into the line and never came back up for the same reason. A train placed inside a push
line facing against it is so at any track.

Checked in the game in Polish and English: a player's train of a locomotive and two gun cars
placed and coupled, uncoupled and coupled again, undone and redone; an enemy train (locomotive and
mortar, army set to the enemy), the big stone on the rails, a neutral locomotive with a tub on a
patrol; saved and loaded; played: the player's train driven with the mouse to the enemy, the enemy
train and fort fighting it, the neutral train going to and fro.

**Rail kinds and ramps** (the Track tool). The row's two choices make the next rails and what goes under them, and
they combine freely (the maintainer's notes of 2026-11-30, after testing the first version of the row: "for each kind
of track, a choice whether to lay a bed or supports, because I'd like to use the variant without them too"):
RAIL - plain (610), swamp (600) or ice (613), whole or destroyed (611, 601, 614; `set_rail_family`, `set_rail`) - and
UNDER IT (`g_under`, `set_under`) - nothing, a gravel bed (`g_bed`, the kind of `g_bed_kind`; B switches the bed on
and off, the kind kept), the swamp's wooden supports (the TERRAIN object 602, a deck of planks on posts) or a rail
bridge (776, 777, 191: "A bridge under the track" below). Any rail on anything: plain rails on the supports, swamp
rails bare or on a bed, ice rails on a bed. The swamp rails are the rails alone, no sleepers; the ice rails' light
trestles are drawn in the rail's own picture, so UNDER IT adds only what is chosen besides. Picking a rail leaves UNDER
IT as it is. Before (from the first version of the row that day until these notes), UNDER IT had the supports and the
ice trestles as its last two choices and they chose the rail: whole on the supports was the swamp rail, on the
trestles the ice rail, and the supports went under swamp rails only; before the row, the six kinds were V's. V still
steps through the six (`RAIL_KINDS`: plain, swamp, destroyed, destroyed swamp, ice, destroyed ice), each with its
usual UNDER IT (`usual_under`: the plain and destroyed rails the bed as B left it, the swamp ones the supports, the
ice ones nothing), so V gives what it gave before. A click on a rail's end keeps RAIL and UNDER IT as the row shows them: the tool lays what was chosen
(until 2026-12-03 the line went on as that track was - RAIL the rail's kind, UNDER IT what lay under it -, so a kind
chosen for the next stretch jumped back to the lying track's at the click; the maintainer's report). A rail of a run
where the same rail lies already - the same VID, place, direction and height - is not laid again, nor what would go under
it (editor-objects.md "Dense track"); a rail of another kind over a lying one (a destroyed rail over a whole one) is laid
as before. The row's pictures, V and B
name the result in the status line ("track: plain rails (VID 610), under them: the swamp's wooden supports (602)").
Each of the six kinds has its own colour on the map (the row's COLOUR, a laid rail's KIND'S COLOUR: "The colour of a
kind"); a whole kind and its destroyed one are two kinds, coloured apart.
The supports lie 35 under the rail points whatever the rail (`SUPPORTS_UNDER_POINTS`, `supports_depth`): 28 under a
swamp rail as l06-l08 have them, 25 under a plain one, 17 under an ice one, so the deck is in the same place under the
line; `bed_of` finds them at that depth. The beds lie as before (`bed_depth`: 18 under a plain rail, 21 under a swamp
one, 10 under an ice one - the same place under the line). A line on the supports stands SWAMP_LIFT (29) over the
ground as before; over water - a water tile there whose level is above the ground (`water_over`, the Bridges tool's
test) - SUPPORTS_WATER_LIFT (18) over the water's level (`line_level_at`): the missions' swamp rails stand 11 (l06,
157 rails over its swamp water at 17), 17 (l08, most of its 546) and 25 (l07, 438 over water at 30) over their water,
their supports 17, 11 and 2 under its surface; l08's is the middle. Before, the ground + 29 put a swamp line over the
Water tool's basin (water 25 over its bed) 3 above the surface, and under it where the water is deeper. The ground under rails on the supports is
left as it is, as under the swamp lines before. The preview draws what goes under the rails first, as it will be laid
- the bed, the supports, a bridge's pieces (the notes of 2026-11-30: a swamp line's preview showed the bare rails).
The kinds: plain (610),
swamp (600), destroyed (611), destroyed swamp (601), ice (613) and destroyed ice (614) - the ice ones since
2026-11-30: `дорога железная лед` and its `... дохлая`, RAIL class, 37 frames, sizes and hp as 610 / 611, the
death VID of each the other's as 610 / 611 (`objects.res`), but altitude 18 - the rails stand on light trestles
whose legs reach under the line, so the rail object lies 8 lower than a plain rail of the same line and its
points come to the same height (`rail_altitude` reads the VID's altitude; `map_tool.RAIL_ALTITUDE_OF`,
`RAIL_KINDS`). No map of the game has them (every edition's 20 missions, the outro, the menu: none). The engine
has nothing of its own for any kind (`Rail_Action` puts the points at the altitude, marks them broken when the
death child's VID is lower than the rail's, `Rail_RepairAt` turns such a rail back into that VID), so the ice
rails join plain rails of the line, trains run on them, and the destroyed one slows a train and is mended as 611
is. Checked in play (2026-11-30, POLIGON's drive test on four copies, the train's place every 0.5 s): the main line's
straights at x 35, 106 and 177 plain, ice, ice with the middle one destroyed ice, plain with the middle one 611 - the
plain and the ice line drove the same (x 144 at 7 s, the workshop's point at 13 s, all four points reached), the
destroyed ice and the destroyed plain the same as each other (from x 65 at 5 s a crawl of 7-8 px a 0.5 s to x 140 at
10 s, 3 s later at every point after), also in Run the level; in the editor ice rails laid in a run stand 8 lower
(z 58 where plain rails of the same level stand at 66) with their points at the same 76, saved, loaded, `check-track`
clean. A swamp rail is laid as the missions have it
(l06-l08): 28 px over the swamp's ground (the line's level is the ground + 29) on its embankment, VID
602 (TERRAIN, 37 frames like the rail, in the rail's place and direction, 28 below it), the ground
left as it is; its points stand 7 above it (the VID's altitude) where a plain rail's stand 10 - the
track rules take that into account. The destroyed rails are the death VIDs of the others:
`Rail_Action` marks their points `broken`, trains slow down there (`Options.brokenRailSpeed`) and the
repair car mends them as it passes (`Rail_RepairAt`); deleting one clears the mark of the points the
other rails keep. The ramp is a mode: UP (PgUp, Ctrl+wheel up or the row's RAILS GO: UP) makes every rail
laid climb a step after the one before, DOWN (PgDn, Ctrl+wheel down) every one descend, FLAT every one keep
the height reached, until it is changed (before, it was the next rail only and fell back to flat; a run
toward a far cursor was cut to one rail while a ramp was set) - a run of one click climbs rail by rail,
the preview draws each at its own height, the ground under each slopes with it, and a section started
at a ramp's raised end is found where that end is drawn (`line_start`: the end's point height, not the
rail's) and goes on at its height (the status line shows the level and the mode): each rail the same shape in a ramp frame -
frames 12-23 raise the point of end 0, 24-35 that of end 1, by sizeZ 11 (direction (shape + 12 or
24) * 256 / 37: 83, 89 ... 159 and 166 ... 242, the directions of the missions' 98 ramps of l11, l12
and l15) - with its far end raised (climbing) or its near end (descending, the rail then 11 lower);
the line goes on 11 higher or lower, the ground under the ramp stays as it was where the ramp is above it (it slopes
with the ramp only at the foot that lies on the ground, "Laying track" above)
and its bed is the bed VID in the rail's direction (the missions' ramp beds are, all but 7 of 98).
Checked: a new map on mission 6's swamp terrain with a swamp line on its embankment and a plain line
climbing a ramp onto a plateau raised with the Ground height tool, a train on each with a patrol,
`check-track` clean; played: both trains drove to and fro, over the swamp line and up and down the
ramp. The mode, checked in Polish on POLIGON: UP, one click laying 5 rails (z 66 ... 110, their last point
131 = 76 + 55), FLAT from its raised end 2 rails at 131 linked to it, DOWN 5 rails back to 76; Ctrl+Z took
the last run out whole (10 rail points), Ctrl+Y put it back, `check-track` of the saved map clean; on a
copy of POLIGON with `SANDBOX_DRIVE_TEST`, two rails of the reinforcement's way laid again UP and DOWN
(points at 87 between 76s): the train drove over the hill to its first point.

**The ground's picture, water, regions** (`src/LocoFix/editor_ground.cpp`, `editor_edit.cpp`;
MAP_RULES.md 2). The editor reads the held level's ground image into memory (its colours and its
heights, `editor_newmap.cpp`'s reader) when a Paint or Water stroke begins, and shows every change at
once by writing the changed texels into the image's own Direct3D surfaces: `GroundVid.tiles` and
`textures` - a colour texture (565, 555, 1555 or 4444, whatever `Texture_Construct` made) and its D16
height texture per 256 x 256 tile, locked and written in place. A stroke is one step of the history
(the rectangle it changed before and after, the GRID cells, the objects made or taken away). When the
map is saved, a painted picture is written as `maps\<name>\<name>.vid` (the layout of File > New's
grounds, imageFlags 0x35) and the map's ground record points at it - never over a campaign
`lNN.vid` (a campaign map saved under its own name gets `<name>_painted.vid` if the name would clash).
**Paint the ground**: the textures are 128 x 128 patches of the player's campaign grounds named by
`editor\textures.tsv` (game/editor/: the map and the place, nothing of the pictures in the repository)
- grass (l02), light grass (l15), forest floor (l07), sand (l11), desert (l10), snow (l18), ice (l16),
rock and dark rock (l20), lava (l13), swamp (l06), lake bed (l15), and since 2026-11-20 lawn (l01),
lush grass (l04), tall grass, dry grass and flagstones (l09), autumn grass (l02), dry scrub
and scree (l12), bog (l08), dry clay (l11), snowdrift (l16) -, laid mirrored (at
first: TURN and LAYING below), and since 2026-11-29 the meadow after them (below), the brush's edge soft and grainy; [ and ] pick one (past one whose map is missing), + and - the brush
(8-200 px), Shift puts the original picture back - in one pass, with a hard edge at full strength whatever EDGE and STRENGTH say (those are the left button's; since 2026-12-11: a soft right button over a soft trail left a rim round its line, 10,415 px of a 34,521 px trail after one pass and 7,348 after two, the hard one 0) -, its colours: since 2026-12-10 the original's colour of the ground point a pixel shows now (the original picture's pixel of that point, relit for its slope now, `original_shown`), and the height texture stays; it put the original pixel's colour and height back, so on a hill raised or a hollow dug since the map was read it laid the flat ground's depth under the ground - a liquid next to it drawn over the hill, ground of a hollow over the liquid in it - and the colours the hill had hidden (the maintainer's paint by a sheet of water, 2026-12-10; checked in the rig on a new meadow, a hill raised, a sheet of lava over it, sand painted on the hill and taken away with the right button: before, the depth of 14,742 px changed, 12,264 of them left under the ground; now 0, and a hill by a Water tool lake the same, its lake untouched). The texture is lit as the relief lights the ground each pixel shows (`ground_paint` with the GRID: the slope at the point of its screen row plus its height texel's level; 1 on flat ground, so a flat map paints as before): until 2026-11-20 it was laid as sampled, and a hill or a slope painted over lost its shading - the hill was gone from the picture though not from the GRID (issue #20, 10; checked on a new meadow: sand over a raised hill keeps the hill's light and shadow, a second hill beside it unpainted the same). The GRID is not all the relief a picture has: the
campaign pictures draw some of it into the picture alone, the GRID flat there, and the picture's height texture carries
it (the depth the sprites are drawn against) - l13's lava spikes stand up to 140 levels over flat cells (the test step
`Y`). Lit from the GRID, such a spike painted over came out flat, a cut-out of the new texture (the issue's own
screenshots were of these). Since 2026-12-01 a pixel whose height texture stands more than 2 levels off the GRID's ground it
shows takes the light the picture drew there instead (`picture_shading`): its brightness in the picture as loaded
against the mean of the same surface around it (the pixels within 6 px whose height is within 20 levels of its own -
the spike, not the lava beside it), held to 0.4-1.8, so the spike keeps its lit side, its shaded side and its drawn
detail in the new texture's colour; everywhere else the GRID's light as before. The height texture alone cannot give
that light: it holds such relief as a depth per row (a spike is about one level across its width, as a sprite's
depth), so its slope tells no lit side from a shaded one - a first try lit from it (05f051e) gave every spike one flat
light, and so had the build before, which read the GRID 140 px below the pixel (where its ground point would be at the
picture's height) and got the shore's slope there. The game keeps no light of the ground apart from the colours (the
authors painted it in). Checked in the rig: Sand painted over two of l13's spikes - before (and with 05f051e) a flat
olive cut-out, now a sand spike with its drawn form; undo gives the picture back; on a new meadow sand painted over flat
ground and a raised hill gives the same pixels as the build before outside the hill (the hill itself, raised by a held
press, came out a level apart between the two runs). A shore is not such relief (since 2026-12-11, `shore_pixel`): by a liquid the GRID's cells under it are down at its bed and the ground beside it is not, so between the cells' middles the GRID falls from the land to the bed while the land's pixels stay at their cell's level. Paint lit those pixels and the ones just above them as that fall: the ones more than 2 levels off the GRID as relief drawn into the picture, with the old picture's brightness pattern (`picture_shading`), the ones above with the GRID's slope there (`Grid::light` reads 4 px off, in the fall) - a line lit up to white (or dark, in the editor's old light) and a band of the old ground's grain about 8 px wide along every shore, flat ground too (the maintainer's "rozmazane" and "obramówka" by the water, 2026-12-10 and 11). A pixel off the GRID, or with one of those four points off it (`off_nearby`), at the level of one of the four cells around it (within 2 levels) and not on a wall (the depth two rows above or below it within a level of its own) is lit by its own surface now (`surface_light`: the slope of the height texture round it, the gentler side across and down, a neighbour on another surface - the bed beside the land - left out): flat land 1, as anywhere on flat ground. l13's spikes and walls are off every cell's level or climb a level a row and keep `picture_shading`. On the editor's own ground the rows between the GRID's last row and the first past it, and the rows past it, have no relief of the picture's own: a pixel there whose depth stands more than 2 levels off is an older version's fault (a ridge along those rows, smears under the last row), and since 2026-12-18 it takes the point the GRID gives it (`shown_y`), is lit by the GRID, and makes no shore of the pixels beside it (`off_nearby`) - before, a pixel the ridge lifted past those rows' 8 px got the ridge's light in a fresh stroke (the maintainer's ChokePoint: a seam of specks along a Desert stroke). A liquid's own pixel there (as REPAIR MAP judges it, `LiquidOwner`) is painted as before. Checked in the rig: a lake on a new meadow, sand across its shore soft and hard and along it - before, rows of the shore at brightness 1707 (the rest 1605) and 30 % more grain; now the same as the rest of the trail, the depth not changed; on l13 the same strokes over a plateau, its walls and a spike differ in 6,594 px, all on the plateau's flat rim, the lava at a wall's foot and the spike's base - the spike and the walls pixel for pixel as before. The pipette's reading of a picture painted in another session matches a texture's sample within a step, so on a slope it may not name the texture there. New rows go at the end of the table: the Water tool's
beds name rows 10-12 by their place. The 13 added were picked from all 20 grounds - every 128 px
window scored for how even it is, the candidates looked at mirrored as the brush lays them, against
the 12 and each other: plain surfaces only (no object, shadow, rail, road edge or lit hilltop in the
patch), none a near copy of another (the mean colours apart and the grain different: l05's tall grass
is l09's twin and l12's lighter ash the scree's, so only one of each is in; l14's "moss" is a forest
canopy, left out). Every edition's
`lNN.vid` is the same file (`tools/editions/*.tsv`), so the places hold for all. The grounds have no
clean 128 px patch of brown earth or mud, of a gravel road (the dirt roads of l03-l05 are ~30 px
wide), of paving (l01's plaza is crossed by its roads) or of a sandy shore: those are left to the
player's own textures. Checked in the game (Polish, 1024 x 768, POLIGON): each of the 13 picked in the
row (its name above it), painted ("ground painted: Lawn, 81x81 px" ... in LocoFix.log) and named by
Alt+click ("tekstura: Trawnik (pobrana z obrazu)" ...).
**What a brush costs** (2026-12-03; the maintainer: "when you wave the painting around it lags a little", and "raising
the ground the same"; measured in the test rig, `notes\paint-perf-tests` of the working folder, LocoFix.log's stroke
lines and the profiler). A Paint dab works out every pixel of its circle: the texture's texel, lit as the ground the
pixel shows - two slopes of the GRID, eight of its points, each point two `floor`s - and the same for the land. The
32-bit build's `std::floor`, `std::lround`, `std::sqrt` and `std::hypot` are calls into the C library, some twenty a
pixel, and a dab of the 200 px brush (125 000 px) took 47 ms in the rig; a drag lays a dab every 60 px of it, so a
brush waved at a hand's speed asked for more time than there was. And the dabs were painted in the mouse's own
messages: the game takes every waiting message before it draws a frame (`Game_Step`'s PeekMessage loop), so while the
mouse kept moving no frame came at all - 0 frames in a 4 s wave with the 200 px brush, the picture stood still until
the mouse stopped. The Ground height tool's relief (drawn once a frame already) spent 41 ms a frame with radius 12, most
of it in `Grid::at`. Now, each the same numbers as before (the saved picture and GRID byte for byte, below):
- the arithmetic without the calls (`floor_int`, `ceil_int`, `round_int`, `sqrt_float` of `editor_ground.cpp`; the
  brush's distances, `std::hypot` of the offsets, kept for its size);
- a Paint stroke keeps each pixel's colours once worked out (`paint_square`: squares of 64 x 64 px made as the brush
  reaches them, 8 bytes a pixel, at most 512 squares - 16 MB - then the rest worked out a dab at a time; freed at the
  stroke's end): a pixel gets the same texel and light from every dab of a stroke, which changes neither the heights,
  nor the GRID, nor the baked shadows; only the weight differs, and a drag lays some five dabs on a pixel. Since the
  second round (2026-12-03, for 1920 x 1080: the same drag there crosses twice the map and lays twice the dabs a
  second) a stroke's dab walks the brush's square in a loop of its own: a square of the colours looked up once for each
  of its rows the brush crosses, the pixel's weight from the brush's table (`brush_table`: each offset's distance over
  the radius, the 256 grains - weight() without its two divisions), and the land's point it paints kept with its colours
  (`land_row_of`; a pixel that shows several points takes `land_paint`'s own walk) instead of read from the GRID and
  divided out every dab; 9.8 ms a 200 px dab -> 3.1 at 1920 x 1080 in the rig. The stroke's start (its copy of the
  picture, `ground_stroke_begin`) was timed too: 1-4 ms, left as it is;
- the stroke's mouse moves are kept (the cursor's map point then) and painted before the frame (`ground_steps_flush`),
  and before any other message but those a move brings along (`WM_NCHITTEST`, `WM_SETCURSOR`), a timer's tick and
  `WM_PAINT`, so a key, the wheel or the button let go finds them painted as before - the same dabs in the same order,
  drawn a frame at a time;
- the relief reads each GRID down a column once (`GridColumn`, `LightColumns`: Grid::at's first step for the column's
  cell rows), works out the light it relights a texel by only where that texel is used (the land's ground, the most of
  a stroke, takes its own light), and the GRID's light it carries (`g_shade`) only for the cells changed since the last
  frame, not the whole GRID every frame; since the second round a column of the picture is drawn only in the screen rows
  where the changed ground of its own columns (and two on either side) showed or shows now (`rows_lo` / `rows_hi` of the
  stroke, the rows changed in each column since the last frame), not in those of the whole rectangle of the frame's
  changes - a diagonal drag's rectangle was mostly ground that had not moved; the walk down the column is the same, so
  every pixel drawn is the same number;
- the Track tool's PAINT BED band skips the squares of the picture no rail's band reaches (each dab cleared every
  square's distances first).
Measured in the test rig beside other games (POLIGON, 1024 x 768, no frame limit, the drag back and forth every 800 ms
for 3 s, a move every 8 ms; LocoFix.log's stroke lines: the frames' median / worst, ms): idle 6-7.5; Paint 16 px 9.2 /
47 before, 6.4 / 9.4 now; Paint 200 px no frame at all (a game texture, a mod's own, the meadow) before, 7.0-7.6 / 25-30
now, its dab 47 ms -> 10 ms; Ground height radius 2 8.4 / 13 -> 7.3 / 9.8; radius 12 48 / 102 -> 17 / 25, its relief 41
ms a frame -> 8. A fixed fast path (600 moves, the 200 px brush): 5 fps and a 4.1 s frame before, 60 fps and 33 ms now.
The saved picture (`.vid`) and the GRID of the same scripted strokes - slow drags of each brush, the right button's
original, a fast fixed path with the 200 px brush and the Raise brush of radius 12 - are byte for byte the same as the
build before on POLIGON and on mission 18; the `.map` differs only in what differs between two runs of the same build
(the objects' ids and a train's links are the engine's memory addresses).
The second round, at 1920 x 1080 (where the first round's 200 px brush still took 37-72 ms a frame against an idle of
14-18: the same drag crosses twice the map there and lays twice the dabs a second, and each dab still paid its pixels'
weight, a look-up of the colours with its checks and the land's point read from the GRID, beside the colour itself):
POLIGON beside other games, the 4 s drag, round6 before it against the second round's Paint loop - Paint 200 px 29.5 ->
16.1 ms median (a game texture; a mod's own 24.0 -> 15.9, the meadow 29.5 -> 14.8) at an idle of 12-14, its dab 9.8 ->
3.1 ms; the worst frame about 47 ms, the stroke's first frame, whose dabs work every pixel out. The saved picture and GRID
of the scripted strokes (the fast fixed paths too) are byte for byte those of the build before on POLIGON and on
mission 18, the `.map` again only the engine's addresses. Raise at radius 12 at 1920 x 1080 with the columns' rows,
and a table of two rounds for both maps, were still being measured when this was written.
**The meadow** (since 2026-11-29, `TexMeadow`, the 24th of the game's: after the table's, before OWN:;
a suggestion of the Discord forum): File > New's meadow, not a sample - `ground_meadow` (editor_newmap.cpp)
draws it at each pixel of the map's picture as a new map's ground is drawn, so it never repeats however
big the stroke, and painted onto a new map's own meadow (or a grown one) it is that ground to the pixel:
no seam at the brush's edge, on flat ground nothing changes at all. It is painted as the others are (the
brush's soft edge, the relief's light, undo, the session's record, saved in the picture) but has no TURN
and no LAYING (`texture_lay_groups` leaves the row out, R and E turn nothing; `ground_set_texture_lay`
keeps it at 0); the pipette tries it one way, against the meadow at the pixel's place, so it also names a
meadow made since 2026-11-29 that was never painted; its swatch is its mean over a 2048 x 1536 map.
File > New's empty maps leave it out (it is the dialog's own "a meadow"; `ground_texture_sample` refuses
it). A meadow made before 2026-11-29 was drawn with another seed: the painted meadow is the same grass
there, its patches in other places, so the brush's soft edge blends the two. On a hill the painted
meadow is the noise at the screen's pixel, not at the ground's place the relief shows there, so the hill
keeps its light and shadow with the grass a few pixels moved. Checked in the game (the test rig, English,
1024 x 768, against the build before; every map exported and its picture compared with `map_tool.py`'s
reader): the row had 24 swatches and no TURN or LAYING for the meadow ("ground: 24 textures"); on a new
2048 x 1536 meadow with a hill raised in it, two strokes of the 120 px brush (971 x 281 and 367 x 241 px,
one across half the hill) left every flat pixel as it was - the 1304 pixels that changed all on the hill,
whose shading stayed (the same strokes of Lawn with the build before changed 275458) -, undone and done
again, saved, loaded, and Alt+click named the meadow from the picture on the strokes and on ground never
painted; Map size to 3072 x 2304 gave the same picture as a new 3072 x 2304 meadow but for the hill (the
build before: a line where the old picture ended, every pixel different); on POLIGON a stroke along a
line beside the factory and a 741 x 641 px patch - the rails and buildings drawn over it, no repeat in it -
saved as a map of its own and loaded again with the meadow named by Alt+click.
Reviewed the same day, after reeds painted purple blobs in a mirrored pattern: every patch looked at
mirrored 4 x 4 as the brush lays it and counted - the pixels far from its main colour or of another
hue, the biggest clump of them, the strongest row or column stripe, how uneven its 16 px blocks are.
Two are gone: reeds (l06 32, 512) had swamp water in its corners, and no 128 px window of l06's or
l08's reeds is without water between the clumps; cracked earth (l10 928, 1248) was the edge of a
desert road's embankment, and l10's cracked ground is only those edges (~40 px wide). Eight were
moved to a clean place of the same ground: sand (l11 705, 1905 to 784, 880: a dune's dark shadow),
desert (l10 620, 1310 to 1232, 896: a road's embankment and stones), ice (l16 2050, 520 to 2496, 720:
the edge of the ice floe and the flat floor around it in the patch - now the frozen lake itself,
plain blue), rock (l20 512, 64 to 176, 1184: a bush's green in a corner), lush grass (l04 464, 768
to 1424, 688: a road in a corner), tall grass (l09 256, 1888 to 1344, 2144: the rims of two bushes),
autumn grass (l02 1168, 656 to 309, 1300: clumps of green grass) and dry scrub (l12 800, 1408 to
800, 1392: the ground's dark rows near the map's bottom edge). The lake bed keeps its place: the lake
of l15 is narrow, so every window of it has the shallows' lighter rows at an edge (a faint band when
mirrored), and its place gives the faintest. A picture painted with an old place of these eight is
not named by the pipette any more (it compares with the sample at the pixel's place); it still
shows as it was painted. Checked in the game (Polish, 1920 x 1080 full screen, POLIGON): a row of 23
("ground: 23 textures"), each picked and painted ("ground painted: Dry scrub, 81x81 px" ...), the eight
moved painted again with a 104 px brush - no blob or ring repeating in them - and, the map saved and
loaded again, all 23 named by Alt+click from the picture ("texture: Sand (taken from the picture)" ...).
**The player's own textures** (`editor_ground.cpp` `read_own_textures`, since 2026-11-20 - the first
mod support; since 2026-12-03 also a mod's own, below): the pictures of the game folder's `mods\textures\` - PNG, BMP or JPEG (`.png`, `.bmp`,
`.jpg`, `.jpeg`; read with Windows' own WIC, its first frame), any size from 8 x 8 to 1024 x 1024 px -
come after the game's in the row, behind OWN: (`OptOwnTextures`), in the order of their file names
(case ignored), each named by its file's name (with the extension, in the pack's code page). An own
picture is laid side by side as it is at first - a plain repeat at its own size, every copy upright and
the same way round, anchored to the map's picture, so strokes side by side continue one grid (until
2026-11-20 it was mirrored as the game's are, and half the copies of a player's picture showed upside
down or reversed); a seamless ground needs a picture made to tile, or LAYING: MIRRORED (below). A
PNG's transparency is kept (`Texture::alpha`, when any pixel is not opaque; a BMP or a JPEG is opaque
whatever its fourth byte holds): `ground_paint` multiplies the brush's weight and strength by the
texel's alpha, so a transparent texel paints nothing - the ground stays as it was, to the pixel - and a
half transparent one blends with it; such a pixel is not recorded as the texture's (the pipette may
name nothing there), the pipette's match counts only a texture's opaque texels, and the swatch is the
alpha-weighted mean. The folder is mods\ and not
editor\ because `editor\` is one of the folders the build owns (`build.py` `OWNED_DIRS`: an update
removes what it did not write there) and because mods\ is where later kinds of mods can go beside
textures\; `build.py` makes it with one file of its own, the note `_README.txt` (`OWN_README`, in the
game's language, written again by every update: release.md "Updating"), which LocoFix skips without a
word; nothing else of a build goes into it, so neither the clean-up nor an update touches the player's
files. Left out, each with a line in
LocoFix.log ("ground: mods\textures\broken.png left out: not a picture Windows can read") and their
count in the row after the own swatches (LEFT OUT: n, `OptOwnSkipped`, its tip and click pointing to
the log) and at the end of the Paint tool's status line (`StatusOwnSkipped` - cut off in a 1024 px
window, hence the row; no text of the packs may hold `\t`, which their reader makes a tab, so these say
"own pictures", not the folder's name): a picture Windows cannot read or
whose pixels cannot be decoded, one under 8 or over 1024 px a side (its size read before its pixels,
so a huge one costs nothing), a file over 32 MB, any after the first 32 by name, and one that would
take the pictures past 4 million pixels together (4 << 20, four of 1024 x 1024; 8 MB: the editor
shares the 32-bit game's memory with the map's picture); other files in the folder (a WebP, a GIF) are
left alone with a line and not counted, and its subfolders are not read. The folder is read
once a game run, at the textures' first use, so pictures added while the game runs show after it
starts again. Painting with one writes its pixels into the map's picture exactly as the game's
textures do, so a saved map's `<name>.vid` - and its export - carries the painted ground and needs
nothing on another computer; the pipette names an own texture by its file's name, from the session's
record or, for a picture saved before, by its pixels as the game's (where the picture is not there,
nothing). File > New's empty maps are of the game's textures only (`ground_texture_sample` refuses an
own one: its size varies; and the meadow, which has no sample). Checked in the game (the test rig, 2026-11-20): mods\textures with checker.png
(64 x 64), noise.png (200 x 150), broken.png (random bytes), huge.png (2048 x 1024) and readme.txt - the
log named the two left out and the note, the row showed OWN: with two swatches and LEFT OUT: 2 (Polish
and English, 1024 x 768 and 1920 x 1080, the interface at 1 and 2); on POLIGON (Polish, 1024 x 768) [
from the first texture went to noise.png, then checker.png, each painted with a click and a drag, lawn
and snowdrift beside them, Alt+click naming all four; saved and exported: the saved `.vid`'s picture
holds the samples of noise.png and checker.png (`map_tool.py`'s reader); imported into a copy of the
game without mods\ the picture is the saved one to the pixel and the editor shows the painted ground,
Alt+click naming lawn and snowdrift from the picture and calling the own textures' ground the original;
the same map in the copy with the pictures had them named from the picture alone. Checked again after
the upright repeat, transparency and the note (POLIGON, Polish, 1024 x 768, hard edge, 56 px; every
export read with `map_tool.py` `ground_picture` and compared with the samples computed as `texel` lays
them): an arrow-and-F picture (64 x 96) painted with a drag and a click beside it - all 35191 pixels of
the two strokes exactly the upright side-by-side repeat, one grid; a PNG of a soft-edged disc on a
transparent ground (128 x 128) stamped across grass and light grass - of the 12460 transparent texels
under the brush none changed, the 375 opaque ones exactly the texture's, the 1389 half transparent ones
each between the ground's colour and the texture's, and Ctrl+Z gave back the picture before the stroke
to the pixel; the same arrow picture as a 24-bit BMP and as a JPEG painted exactly (the JPEG decoded by
WIC as by Pillow); a WebP in the folder left alone with a line, the note skipped without one, 4 own
textures and no LEFT OUT. Setup (`release.py`'s, in a fresh box, with the language captures): installed in
English and in Polish - the note in each language, byte for byte what `languages.textures_readme`
makes; the four pictures, a subfolder with one of them and an edited note put into the Polish install,
Setup again over it (an update, the language kept): the pictures and the subfolder untouched (the same
SHA-256), the note written again (the one file it put in), and the installed editor reading the four
with no LEFT OUT and no line about the note.
*A mod's own* (since 2026-12-03, mods.md "A mod's ground textures"): after the pictures of `mods\textures\` come those
of each mod in use's `textures\` folder (`mods\<id>\textures\`, `maps\<map>\mods\<id>\textures\` for a map's mod;
`mods.cpp` `mods_in_use`, in the order the mods were applied), read the same way, behind the same OWN: and counted in
the same LEFT OUT:, each named `<id>:<file name>` (`GroundTexture::english`; the mod's name in `GroundTexture::mod`,
for the swatch's tip and the hint's "from the mod ..."). `mods\textures\` keeps the limits above for itself; the mods
share 64 pictures and 4 million pixels, a mod at most 16 and a million (`MODS_COUNT`, `MODS_PIXELS`, `MOD_COUNT`,
`MOD_PIXELS`), and each mod's pictures, taken or left out, are named in `logs\mods.txt` too. The painted pixels are
the map's, as for every texture: the map needs the mod no more. Checked in the game (the test rig, English, the
template map, 2026-12-03): `mods\textures\stripes.png` (green), two
texture-only mods `tex-a` and `tex-b` with a `stripes.png` each (red 64 x 64, blue 96 x 96), a map's mod `tex-c`
(`dots.png`) and the example mortar-test's `shelled_earth.png`, with a broken PNG, a text file and a 2048 x 16 picture
among them - at 1024 x 768 the row OWN: with five swatches and LEFT OUT: 2, the tips "stripes.png", "tex-a:stripes.png -
from the mod Texture pack A", "tex-b:stripes.png - from the mod Texture pack B", the hint's second line "from the mod
Texture pack A"; each painted in a band with the hard edge, Alt+click naming each ("texture: tex-a:stripes.png (taken
from the picture)"), saved, and the saved `textest.vid`'s picture read with `map_tool.py`: all 28121 pixels inside
each band exactly the texture as laid side by side; loaded again the same, the pipette naming all five from the
picture; Run the level and the map played showed the same bands; with `tex-a` off (`enabled=0`) the map opened with
its red band as painted, the row without its swatch and the pipette calling that band the original; with the
launcher's box Mods off only `mods\textures\` and the map's `tex-c` in the row; at 1920 x 1080 the row on one line,
`tex-b` painted and named. With more (a mod of two 1024 x 1024, one of 17 small pictures, three of 16): 65 own
swatches in two rows at 1024 x 768, LEFT OUT: 9 - "tex-k: textures\big2.png left out: the mod's pictures before it
take all the room one mod has (1 million pixels)", "tex-m1: textures\p17.png left out: more than 16 pictures of one
mod", five of `tex-m4` past the 64.
**TURN and LAYING** (since 2026-11-20): while a texture is painted the row has TURN: 0 90 180 270
(`OptTurn`; R and E turn it a quarter clockwise and back, `turn` -> `turn_texture` - in the Paint
tool's TEXTURE mode they turn nothing else, not an object still selected) and LAYING: SIDE BY SIDE /
MIRRORED (`OptLaying`), for every texture, the game's too (`texture_lay_groups`, `ground_texture_lay`).
Each texture keeps its own setting while the game runs - not in the map, which keeps only the painted
pixels -: a game texture starts at 0 and mirrored, the laying it always had (`texel` at TURN 0 and
MIRRORED is the earlier code's, so nothing changes for anyone who does not touch it), an own picture
at 0 and side by side. `texel` turns the picture (its sides swapped by a quarter turn), repeats the
turned picture side by side or mirrored every w (h) px, and takes the texel by the map's picture's
coordinates, so the repeat stays anchored for every turn. The Water tool's bed (rows 10-12,
`ground_lower`) always lays its texture the starting way (`first_lay`), and File > New's grounds take
the plain sample (`ground_texture_sample`), whatever the setting. The pipette tries all eight ways for
every texture (on a lit slope it may still name nothing, as above). Checked in the game (the test rig,
POLIGON, Polish, 1024 x 768, hard edge, 56 px): the arrow-and-F picture with each turn side by side and
mirrored, and Grass with each turn side by side and 90-270 mirrored - every stroke exactly its laying
(all its pixels against the computed samples; the next best way matched at most 86 %), the turns
clockwise (the arrow up, right, down, left); saved, loaded again (the session's record gone) and
Alt+click on each stroke: a_arrow.png and Grass named from the picture. Sand also with each turn side by side (seams where a plain repeat meets itself, as expected). A game texture left at its starting laying, painted with the same strokes by this build and by the build before the transparency, the upright repeat and these settings: the two exported pictures of Sand equal to the pixel (45066 pixels painted).
**Water and lava** (W picks the kind) does what the authors did (MAP_RULES.md 2): it lowers the
picture and the GRID under the brush to the bed (the level - 25, the shore sloping), paints the bed,
adds the kind's tiles where missing on the 128 grid at the map's level of that kind, and when the
stroke ends scatters its generators (water circles 504 and noise 510, swamp bubbles 206 and circles
337, lava eruptions 441) as far apart as the missions have them and grows one region turning
explosions there into splashes on water or lava. The brush's row EFFECTS (`g_water_effects`, change 659; kept while
the editor runs, never saved) leaves the generators out: OFF lays the tiles, the bed and the splash region alone, ON
(the default) as before; the stroke takes the row's value at its start (`GroundStroke::effects`) and the status line
ends with " - no effects" while it is OFF. Generators already on the map are left alone either way (the eraser takes
them with their water, by its rule below; one alone is a pickable mark, Del). RECTANGLE and THE WHOLE MAP lay no
generators at all (the missions' sheets have none), so the row is shown with the brush only, beside BED. Dragging one kind over another replaces it in a 128 px
square only once its brush has gone over all of the other kind's water there (that square's tiles and generators
of the other kind go, a kind left without tiles loses its splash region); until then the other water stays as it
is and the new kind lays no tile in that square (it is held; the stroke's generators stand over its own tiles
only). One kind a square is the engine's rule, not the editor's: a tile shows wherever the ground's picture is
below its level, so two kinds in one 128 px square would show each other, the higher covering the lower - and none
of the 20 campaign maps has two kinds of water at all. Until 2026-12-10 the tool replaced the other kind's tile of
every square its brush's box touched, so a short stroke in another kind's lake turned whole squares of it over: the
maintainer's Road to home, a few dabs of swamp in a dark lake - "13 taken away" and 256 x 256 px of purple; the test
rig's same case (a 60 px stroke of swamp in a 560 x 300 dark lake) took 29 tiles and generators. Now (option C of
that day's report, his choice) the rule is `tile_overlaps` and `tile_gone_over` in editor_edit.cpp: the squares are
compared on the screen, each kind at its own level (a tile at level l is drawn l px higher, so a kind at another
level meets a strip of one or two squares of another row - not the square of the same number, which is what the
tool compared before), and another kind's tile counts only when its water shows where the two meet (a lava pit dug
a row below a lake meets only the lake's dry strip); such a tile goes over to the new kind when every pixel of its
water on the frame lies under the new kind's brush - in this stroke or that kind's earlier ones since the level was
read or a step undone or redone (`g_water_cover`: an undo may bring water back under it) -, and a tile of the other
kind with no water at all goes with the square. The tool shows it first: while the cursor is over the map (no
Shift, no stroke of the right button), every tile of another kind a dab there would replace is outlined in magenta
on a dark edge (it reads on water, swamp and lava), where it lies - on the 128 grid at its own level -, and the
status line adds "replaces the other water in the outlined squares"; when the dab meets another kind's water and
replaces none, it adds "the other water stays: paint over all of it in a square to change it", and a stroke that
left squares held ends with `MsgWaterKept` ("4 squares keep the other water"). The outline and the stroke use the
same functions with the level the stroke would take (`water_stroke_level`) and the map's tiles in one pass
(`water_squares`). Checked in the test rig (2026-12-10, the same steps before and after; `tile_overlap.py`): the 60
px stroke of swamp in the dark lake took 29 before and 0 after, the lake unchanged, the status line saying why; a
small dark lake painted over with swamp in four strokes was replaced as before (8 taken: 4 tiles, 4 generators); a
dark lake at 50 and lava at 58 (laid first on dry ground a row below the lake: 4 tiles, nothing taken, before and
after) - a short lava stroke over the lake took nothing, painting the lake over took all its tiles; no pixel under
two kinds where the ground is below both in any state. Two things the rule still does: a kind new on the map begun
on dry ground lies k.below under that ground (lava begun on a lake's shore came out at 58 over water at 50), so the
tiles that replace a lake stand that many pixels off its old ones; and a higher kind's bed is kept above a lower
kind's level, so a stroke of the higher kind in the lower one's held squares digs a bed that shows no water (lava's,
at 52 over water at 50) until the square goes over. A kind new on the map begun in another kind's water takes that
water's level, so its tiles cover all of the other's water in the squares it takes over - measured from the
ground there, the other's bed, it came out below that bed, and around the brush the replaced squares
showed their bed bare; a kind already on the map keeps its level (all its tiles stand at one). The right button or Shift takes the water of every kind back: the
picture's heights and the GRID inside the brush's circle go back to the original, and its colour to the
ground's own (the land, "The relief": the original with what was painted on it, without the bed)
wherever the brush reaches - until 2026-11-29 the colour went back to the original by the brush's
edge, as the bed is painted, and the bed along the edge of a drag stayed as a ring, orange for lava,
once the water was taken away (issue #20, 12; checked in the test rig: lava in a drag taken away with
Shift along the same line - before its outline stayed, now plain grass); inside the brush's reach the
shore of water left beside it loses its bed's tint. When the stroke ends a
square it went over loses a kind's tiles - and that kind's generators there - only when no water of
the kind is left in it (`square_wet`: none of its points below the level); the generators no longer
over their water go too. v0.2.9 took the tiles of every square the brush's box touched while the
ground came back only inside the circle, so the lake bed around the circle showed bare in 128 px
squares (issue #9). Checked for the five kinds: a lake of three strokes, the right button in its middle
and at its rim - only the brush's circle dry, no square; the next kind painted across it - the squares it
took over all of the new kind; Shift over all of it - nothing left; every step undone in turn.
The original is what the picture and the GRID were when the level was read, kept only while it is
open (`g_original_pixels`, `g_grid_original`; over Run the level too) - a map's file holds no ground
from before the water. So on a map saved and loaded again the original under a lake is its bed, and
until 2026-11-29 the right button gave the bed back to itself: nothing changed, every square stayed
wet and kept its tiles, and the water could not be taken away (issue #20, 14); a mission's own lake was
the same. Now, where the original is itself under a liquid (below the level of a kind whose tile
covers that point - `liquid_over`, the tiles as the stroke began), the stroke gives back land instead
(`start_land`, `LandBack`, `ground_land_window`): as high as the dry ground around the brush (the
middle level of the GRID cells near it that no liquid covers, the reach doubled from the brush + 64 px
until 32 are found, else 20 over the liquid; 5 levels over the liquid at least, as a sheet fewer levels
under the ground shows through now and then, "Sheets of water and lava"), on the GRID cells whose
ground shows in the brush once raised, and coloured from a 128 x 128 window of the picture's own dry
ground near the brush, laid mirrored as a texture (the nearest window, every 8th pixel of it dry and
within 3 levels of that height - else any dry one -; of the windows up to 192 px farther, the most even
whose colour is near the nearest's, so plain ground rather than a bush or a lighter patch far off). A
pixel the session had not changed when the stroke began that lies lower than the land in a liquid's
square is given the land too: the shore of a lake saved before, dry but with its bed's colour, would
stay a dark rim. The land becomes the original of those pixels and cells, so later dabs, a second
stroke, Paint's Shift and Run the level give it back; where the original is dry (water painted in this
session over the ground as it was read) the exact original comes back as before. No data was added to
the map: the land is rebuilt from the ground around, so it also works on maps saved by older builds and
on the missions. LocoFix.log says it once a stroke ("water away: where the original ground is under a
liquid (at 50 here) the land comes back at 70 (the middle of 279 dry cells around), its colours from the
picture's window at 640, 32 (15 ms)"). Checked in the game (the test rig, English, 1024 x 768) with the
build before and after: on the sandbox map light water and lava painted and a stroke of the right
button along the lake before saving - both builds the same (206 cells, 4 tiles taken), the exact
original back, and both leave the thin rim of bed colour where the brush's soft edge passed; then a
bite taken out, saved and loaded - the build before took nothing away (0 cells, 0 tiles), this one
dried the water's and the lava's strokes back to grass at 70 (206 and 155 cells, 3 and 2 tiles taken),
undone and redone, saved and loaded again (the land kept), erased again there and beside it (the rim
gone under the second stroke), played with Run the level; the GRID's ground against the picture there
(the test step Y) as far off as after the same stroke before saving (1370 and 1797 of 16384 pixels more
than 1.5 levels off); mission 15's river (light water at 21: land at 82, coloured from the forest beside
it) and mission 12's lava pit (lava at 14: land at 61 of the ash around) - nothing with the build before. The land given back is also the ground's own
colour there (the land of "The relief": at the point its new height shows and at the pixel's own row,
since on a loaded map the land's rows under the water are the picture's, which the Water tool never
moved when it lowered the GRID - laid for the lowered GRID they are off by the lake's depth -; and the
picture's light and the light the land carries take the land's level on its cells), so a Ground height
stroke over it later draws it and not the bed (drawn from the bed, a hill raised on dried lava of a
loaded map showed a band of lava's colour, and lit for the old lake's shore a lighter stepped band). As the colour now comes
back whole wherever the brush reaches (above), the thin rim of bed colour along the brush's soft edge
is gone: checked in the test rig with the same strokes on the build with both changes - the sandbox's
water and lava strokes erased after saving and loading, and mission 15's river, dried without the dark
rim the stroke left before (the same cells, tiles and depth numbers as above); lava painted on the
sandbox, saved, loaded, taken away and a hill raised there - plain grass and the hill's own light, where
the build with this change alone left the orange ring; a faint dash of the loaded lake's shore can stay
where no square had the liquid's tiles.

**The depth after water is taken away** (2026-12-10; `ground_depth_follow_cells`; paulevs's Discord report "Terrain
Editor can left incorrect pixels"). The Water tool lowers the picture a pixel at a time, by the brush's soft edge, and
the GRID a cell at a time; its right button gave the cells back whole but the picture's depth again only by the edge's
weight (and over ground the Ground height tool had moved since the level was read, back toward the picture as read,
apart from the GRID). Several dabs along a drag so left a ring round the brush's way whose depth stood up to 16 levels
under the ground it shows - a liquid whose tiles still covered the square showed there on dry land, and the relief
("The relief": its "seen" path keeps a pixel's offset from its cell) carried the ring on through every later stroke.
Now a pixel's depth comes back whole where its ground is back: the cell its original picture shows (the point x,
y + the original's level), when the GRID there stands within 2 levels of that level again - inside the brush, and past
it on the cells this dab gave back (there with the cell's own colour, `land_at_original`, as the brush's colour stops at
its edge). Where the original was made anew (the land of a map loaded again, above) the depth is that land's. Checked in
the test rig (English, 1024 x 768) with the same steps on the build before and after: a lava lake drawn over two
painted bands of sand on a 1024 x 768 meadow at 70 and taken away along the same line - the colours and the GRID exactly
back on both, the depth changed against the start at 16,066 px before (10,694 of them more than 1.5 levels under
the ground), at 348 px after (11
more than 1.5 levels, at most 3.4: where the lake's dabs reached a little farther than the eraser's, 12 levels over its
liquid); taken away after saving and loading - the depth exactly back (0 px), the colours the land of above; every undo
and redo exact. The other four kinds, a lake of each in its own row over sand and taken away in turn: the depth changed at 85,160 px
before, at 1,188 after (109 more than 1.5 levels under the ground, against 47,984); undo of the four strokes
exact on both. Two things the same on both builds: a kind's tiles stay where another kind's lake reached into their
square when the stroke ended (light water's 6 tiles here, the dark water lake under them taken away later - nothing
shows, the ground is over them), and after saving and loading a swamp's land comes back on the middle of the lake only
- the swamps' bed (61) lies over their level (54), so the rest of the bed counts as dry ground and stays lowered, its
colours the bed's (736 GRID cells off, faint dark bands on the picture). Both wait for the decision on what a map keeps
of the ground under its liquids (not decided yet).

**The ground under the lakes** (2026-12-11; `editor_edit.cpp` "the ground under the lakes, kept next to the map"). The
second of the two is taken by a file of the editor's own next to the map, `<map>.lakes`: what the session knew of the
ground before its lakes, so the eraser after a load is the eraser of the session. Written after every save of a map of
its own (not Run the level's copy) when the ground was read in the session: the cells the Water tool lowered with their
levels before it (`g_grid_original`), and the pixels of the liquids' 128 px squares that water lies on (since
2026-12-16: a stroke of the Water tool went over them, or the file told about them) whose ground before it differs from
the picture, with that ground's depth and colour (the pixel before the water where the session had changed it first,
else the original and the colour the eraser gives back there, `land_at_original`: Paint's strokes of the session under
the lake in it). Binary, little-endian: `OLLAKES1`, the GRID's and the picture's sizes, FNV-1a 64 hashes
of the GRID and of the picture as saved, the cells (x, y, level as 16-bit), the pixels as runs of neighbours, their depth
as runs of one value, their colours (565) raw. Nothing under a lake (no liquid tiles, or every lake taken away) writes
no file and deletes an old one; without the ground read in the session (no ground tool used) the file is left as it
is. Read when a map is loaded into the editor (not on the way back from Run the level), first of the load's repairs:
the hashes must match the map as loaded, else the file is said in the log and left unused, and the map behaves as before
(a map changed since by an older version, the file of another map, a file cut short or of another version). Taken in,
the cells go back into `g_grid_original` and the land's GRID, light and shade, the pixels into the picture's originals
and the land - the eraser's "the original under the lake" path (`want = original`) gives them back exactly, a swamp's
bed over its level included. The game does not read it; the exchange's package, the map's zip (`mods_zips.h`
`map_file`), the rename and the delete take it as one of the map's `<map>.*` files. Measured in the test rig (build of
2026-12-11): B1 (a lava lake across two sand strips, saved, loaded, taken away) - 0 colour px, 0 depth px, 0 GRID
cells from the map before the lake (32,577 colour px and 345 depth px before); one lake of each of the four other kinds
over sand, saved, loaded, taken away - 0 / 0 / 0 (the swamps' 736 cells before); `fra.lakes` 148,344 bytes (68 KB in
the zip, the map's .vid 3 MB), the four lakes' 461,822 bytes; SeaShoreTest and a copy of Road to home opened and saved:
no file, the .vid and the GRID byte for byte as they were. The file holds at most the liquids' squares of the picture
(six bytes a pixel at worst), and is written anew on each save, so it never grows past the map's lakes.

**The ground under a lake over ground shaped in the session** (2026-12-16; `ground_lower`, `g_dry`, the bits of
`g_water_lowered`). The eraser gave back the picture as read (`g_original_*`, `land_at_original`) and its depth only
where the cell was back at the level that picture shows, and the load's and the stroke's repair (`erase_depth_to_cells`)
put a pixel back only in a square that mostly agrees: over ground the Ground height tool had moved in the session before
the lake, the lake's bed stayed in the picture, under its ground (the test rig, a lake laid and taken away across the
bottom edge of a map raised and lowered there: 4,695 px up to 51 levels under the ground at 70, 4,418 at 200; Check the
track's count put them all in "squares"), and anywhere on the map the same (a model in Python of the eraser on a 512 x
384 map at 70, hills and pits shaped first, a lake laid and taken away along a line through them, three seeds: 16,528 px
more than 1.5 levels off in the middle, 1,951 to 17,439 at the four edges and the corners, the colours off at up to
31,802 px). Now the Water tool's first touch of a pixel not under its liquid keeps the pixel as it is, its colour and
depth, when it differs from the picture as read (`WATER_KEPT`, `g_dry`), and the eraser gives that back exactly; such a
pixel is left alone by the depth's following of the cells given back (`ground_depth_follow_cells`), which now puts up
only what the Water tool lowered (a pixel Ground height had lowered by 2 levels or less beside the lake went up to the
picture as read with its cell given back: 5 px of depth, 69 of colour in the model). In the same model after: the GRID,
the depth and the colours exactly as before the lake in all seven places. The kept pixels live over Run the level with
the session's ground (`KeptGround`); a save writes the picture, so after a load the lake's ground comes from
`<map>.lakes`. Not covered: an undo of the eraser followed by new water and its eraser can give back the lake's picture
(the cells have the same limit with `g_grid_original`).

Saved and loaded, the same lake came back off two ways (the test rig, a lake on shaped ground saved, grown by Map size,
loaded and taken away: 4,031 px up to 15.7 levels over their ground). `<map>.lakes` held every pixel of the liquids'
squares whose original differed from the picture - also ground Ground height had shaped beside the lake, which no water
touched, with the picture as that session had read it (flat ground under a hill) - and after the load the eraser's stroke
put those pixels to that depth; now only pixels water lies on are written. And the eraser gave a pixel its depth back
where the nearest cell to the point it shows stood within 2 levels of that point's level - on a slope the point between
the cells stands farther from it, and the lake's bed stayed under the ground given back; now the ground at that point,
between the cells' middles, is asked (`ground_depth_follow_cells`). In the model above, saved and loaded between the lake
and its eraser, in the middle and across the bottom edge: 466 and 903 px over, 5,330 and 5,788 under (up to 77 levels),
69 px of colour before; 0 after - with the load's repair put down or not, and grown by Map size before the load (its
part of the lake, above). Both happen without Map size; the rig's run had it before the load only.

**Check the track, strict** (2026-12-16; test builds only, LocoFix.log). Check the track leaves out the pixels off in
128 px squares that mostly disagree (a relief of a picture's own), so a fault filling whole squares - the lake's bed
above - showed only as "left in squares". A test build logs a second line, `check the track strict:`, the same count
with no square left out (a liquid's tile squares still are: its shore differs on purpose); tools/ground_fuzz.py reads it
under `--relief`, where every map's picture is the editor's own.

Checked further on the same day (build fr22): renamed (`R`), the old folder went whole with its `.lakes` and the new one's
was read, the eraser after it 0 / 0 / 0; exported and imported on a fresh copy of the game (`I`), and as a zip dropped
into `maps\` (unpacked at the start, put away into `maps\.zips\`) - 0 / 0 / 0 after the load; a map whose `.lakes` an
older version left behind when it saved the map changed (Paint and Ground height there) - "does not match", and the
eraser's result byte for byte the one of the same map without the file; Run the level (its `_run` copy has no file)
and the game itself on a map with the file (52 s played, the file neither opened nor changed); a map of 2048 x 2048
with five lakes of four kinds: 3,210 cells and 202,663 px, 453,570 bytes, written in 37 ms of a save of 84 - 98 ms
(the same map's save before its lakes 28 - 38 ms; l05's 473 - 534 ms, its file 23 ms), read in 72 ms with the picture.
Delete the map sends the folder to the Recycle Bin as a whole (`custom_map_remove`); the test rig's box has no Recycle
Bin (`SHFileOperation` 120), so that one was not seen there.

A campaign terrain - a lava lake on l05's ground in a new map (`N<name>:4`) and on l05 itself, taken away with a wide
brush - showed three faults of the eraser itself, in the session as after a load; the file gave back the session's
result in each. The picture of a campaign terrain has a relief of its own: its depth does not follow the GRID (on l05 1.7
million of its 3 million pixels stand over their cells). (1) Since the eraser's depth fix of 2026-12-10 a pixel got its
original depth back only where that depth showed its cell's level (`ground_depth_follow_cells`): on such a picture
23,882 px of the lake kept the bed's depth, their squares counted as wet and 4 of the 8 tiles stayed - now also where
the cell is back at its level as the map was read (the land's GRID). (2) The colour came from the land's row of the
point the pixel's original shows, read by the GRID's level (`land_at_original`): on such a picture another row, so the
whole of the brush's way got bushes and paths shifted - 153,760 px of dry ground, 29,746 of the lake; now a pixel whose
original is as read takes the land's own pixel (the land is the picture as read, and as Paint painted it), and only an
original the eraser made anew (`g_original_made`) its row. (3) Where the ground as read is lower than the new liquid -
a valley in the lake's square - the eraser took it for a mission's lake and raised it to the land around
(`start_land`), the pixels and 5 cells; in a square the Water tool dug in this session or that `.lakes` told about
(`LandBack::known`) the ground as read is kept, and its tile goes when the brush went over the square and every cell
there is back (`square_dug_back`; before, the valley under the level kept the square wet and a pool of lava stayed).
Measured against l05's picture (the new map on its ground): colour 183,507 -> 0 px, depth 39,609 -> 58 px (2 - 5
levels, at the top left of the brush's way: `erase_depth_to_cells` laying a few pixels of the relief on their cells),
GRID 5 -> 0 cells, tiles 4 -> 0; in the session and after a load alike. On l05 itself the same, but its picture was
also laid down under 56 of its 380 rails at the load (`edit_repair_depth`, 110,090 px - what any load of a painted
campaign map does, lake or not).

The eraser's depth over its whole stroke (`erase_depth_to_cells`, a circle round the stroke's rectangle) gave the original
back to any pixel under it whose cell agreed, so a stroke across the map reached ground Ground height had lowered far from
the brush: the random series' seed 3 (a rough and a ramp, the eraser over the whole map, a hill, the eraser again) left
599 px up to 4 levels over their cells. It now takes only the pixels the Water tool lowered in the session or the `.lakes`
file gave back (`g_water_lowered`); seed 3 passes and B1's rim stays at 0.

The random series' scribble-and-clean scenario (`ground_fuzz.py --clean`) showed two more (2026-12-11). A new kind of
liquid begun in another kind's water takes that water's level (`water_stroke_level`); "in it" was the picture under its
level alone, which is all of a flat map once a sheet of the Region tool lies on it two levels over the ground - lava
begun far from a light water sheet came out at the sheet's level, its tiles flooded the dry ground of their squares, and
the eraser took that ground for a mission's lake and raised it to the dry land around (seed 11: 176 GRID cells 7
levels up). It now needs the other kind's tile in the square too. And Ground height moves the objects standing on
the cells it changes, a liquid's generators with them: an eruption generator lifted 18 levels by FLATTEN over a lava
lake's bed was never found at the lava's level again and outlived the lake (seed 12). The eraser now also takes a
generator in whose square no tile of a kind it belongs to is left. What `--clean` still leaves on those seeds is the
other tools': FLATTEN over a liquid's bed draws it up to 2 levels over the ground (REPAIR MAP counts that as agreeing),
and a soft brush's right button leaves some paint at the trail's edge.

paulevs's way of the same (Discord, 2026-12-10) is the next step: liquids as data of their own, kept apart from the
ground and laid onto it only when the map is saved, so the editor never loses the ground under them and a lake can be
moved or changed later. That changes where every tool of the ground reads and writes, and the map's own file for the
game stays as it is; the `.lakes` file is the part of it that a map needs today.

The original says nothing where Ground height moved the ground since the level was read: a hill raised beside the lake,
its foot then lowered by the lake's bed, or a pit dug there. The Water tool only lowers, so a pixel standing over its
original is a hill's and is not put back to it (`ground_depth_follow_cells`); and when the eraser's stroke ends, the
pixels in its rectangle that show a cell which is no liquid's bed any more (its GRID not under the level the Water tool
found it at) are laid on that cell's ground (`erase_depth_to_cells`, `ground_depth_true` with a
cell filter; a 128 px square agreeing under 90 % keeps its own relief), before the stroke's step is recorded and the
squares' tiles weighed. Found by `tools\ground_fuzz.py` (2026-12-10): a hill, a lake of lava beside it, the eraser over
both - 210 px up to 15 levels under the GRID's ground; a pit dug and erased over - 113 px up to 3.5 levels over it; a
plateau with a light lake at its foot, sand painted along the shore and the lake taken away along its own line - 333 px
up to 6 levels under. After: 0 px off on all three (Check the track's count), the lake's 26 tiles all taken, undo of
the eraser gives the lake back with the same picture and GRID (its tiles back at the end of the object list), redo
the same bytes again.

**REPAIR MAP** (2026-12-16; a button of the Ground height tool's rows, apart from its modes; `repair_map`,
`ground_depth_repair` with a `DepthSource`, `ground_depth_source`; the maintainer: "REPAIR should rather be a button that
repairs the whole map, not smearing with a brush"). One click puts the picture's depth of the whole map - the rows past
its last one too - to the ground each pixel shows (`each_seen`, as "The relief" draws), where it stands more than 2
levels off; no height, colour or object changes. One step of the history (`OpDepthRepaired`), the map changed only when
a pixel was; no question first. The status line says how many pixels were put right (over their ground and under it)
and how many were left and why, or "nothing to repair". It is the load's repair (`edit_repair_depth`) in another scope,
one function and one rule for "this pixel is off": the load weighs the GRID's own rows, puts down only pixels over their
ground and only in 128 px squares agreeing 95 % with it or under a rail, as before; the button weighs everything and
tells a picture's own relief from damage by evidence:
- a liquid's bed and shore stay: a pixel under a liquid's tile (`liquid_tiles_over_map`: each tile's own drawn square,
  where a moved water stands off the 128 grid too), unless every tile over it is buried - every point of the ground the
  tile's square shows on the screen (the rows past the GRID with their own ground and with the GRID's last row carried
  on) stands more than 12 levels over the highest level its water reaches, a rising water's top (`LiquidOwner`; since
  2026-12-17 - ground over a water hidden under it is dry ground, a dug lake's banks at any height its own) - the rule Check the track, the load's count and the strict count go by, so after the button it
  counts 0.
  On the editor's own ground the button also makes the colours of the rows between the last GRID row and the first row past
  it again where it moves their depth and they show a line (`border_colours`); a ground stroke over such a ridge before the
  button may leave faint marks there, which Paint clears - REPAIR MAP first is the way (changes.md 396). Until 2026-12-16 also a pixel a Water tool stroke had gone over
  (WATER_WET) and one showing a cell lowered under a lake (`g_grid_original`): when the eraser takes a square's tile away
  (no water left in it) the lake's shore and bed beside it lie in a dry square, and the button left 128 px there up to
  10 levels over their ground, which the check counted (the test rig's random series, seed 21);
- the picture's source: a mission's picture - the map's image is `maps\lNN\lNN.vid`, or a copy of it the editor saved
  (a map begun on a campaign terrain and painted), which keeps the mission's pixels wherever the editor did not change
  them - or one the editor made itself (a new map's meadow or plain ground), which has no relief of its own: the
  editor draws its depth from the GRID. So the map's picture is compared with the missions' own pictures where the
  player has them (read only, every 16th pixel either way where they overlap on the map, once a session per map): the
  share of pixels whose colour and depth are a mission's, or whose depth is where the mission's depth texel is not a
  whole level. 25 % and more: that mission is the source; 5-25 %, or no mission's picture readable: not told; under 5 %:
  the editor's own. ChokePoint's and thecliff's best are 0.6 and 1.2 % (both the editor's own), a mission against itself
  100 %;
- with a mission as the source, a pixel whose depth texel is the mission's own at that place stays, and so does one
  whose offset from its ground is the offset the mission's picture has from the mission's GRID at the same ground point
  (the relief keeps a moved point's offset, "The relief"); another is put back to its ground with the mission's relief
  there; a point the mission's picture does not show leaves the pixel, as does every off pixel when the source is not
  told ("not sure" in the status line). Missions' pictures stand off their GRID at 80-93 % of their pixels (l05, l12),
  mostly smooth patches, not grain - no rule of the picture alone tells that from damage, which is why the brush REPAIR
  (2026-12-10 to 2026-12-16, a sixth mode) left the choice to the author, and the load still does.

In the model in Python of the button (the walk, the rule and the evidence ported; `ground_fuzz.py`'s rows): damage put
in on purpose - three blobs of the old wall bug, six streaks under the last row, 200 single pixels, a whole 128 px
square - on new maps at 70, flat and shaped, with a lake and without (eight maps): 1,943 to 20,467 px off outside
liquids, 0 after the button, a second click putting nothing right; on the missions untouched, their own picture the
source: l05, l12, l15, l18 - 0 px changed (2,439,789, 2,841,042, 3,594,727 and 365,980 px off their GRID: their own
relief or liquids'); l05 and l12 damaged the same way: 18,648 and 18,292 of 19,406 damaged pixels put back to the
mission's relief, 759 and 1,114 left (within the agreement, or the lakes' squares on l12); ChokePoint (a copy): 45,502 px
off, all of them liquids' (its lake's tiles and `.lakes`) - 0 put right; thecliff (a copy): 67,451 off, 67,187 of
liquids', 264 put right (43 over, 221 under), 203 of them in its picture's last two rows past its last GRID row, the rest
single pixels - no relief of its own lost. Time: the walk and the rule over a 4096 x 3072 map with its rows, 0.2 s for the
editor's own picture and 0.5 s with a mission's (a C++ copy of the loop, compiled as the editor is); reading the missions'
pictures to compare is the slow part, once a session per map, the window answering meanwhile (`PeekMessage`) and the
cursor waiting. ground_fuzz.py's `damage` step (`--relief`) puts the four kinds of damage in through the test build's
`O<kind>` step (`ground_test_damage`) and checks the button in the game: nothing off after it, a second click finding
nothing, one undo giving the damaged picture back.

**Import and export of the ground** (changes.md 506; GitHub issue #16, paulevs: "User creates two maps of the terrain
(albedo map and height map) - Map editor allows to import it and replace default terrain"). Designed first (the
maintainer's answers taken in: the help page 64, the dialog remembering its last files and values while the editor
runs, a 16-bit picture without a mark at 164 grey a level with its lowest and highest level said before OK), then built
in `editor_ground_io.cpp` (the pictures, the dialogs), `editor_ground.cpp` (`ground_import`, `ground_export_colour`) and
`editor_edit.cpp` (`edit_import_ground`: the GRID, the objects, the step).

- *Where.* The Menu panel (the editor's File menu) has a row **GROUND PICTURES**, which asks IMPORT GROUND... or EXPORT
  GROUND... (the panel's two columns hold nine rows each: a tenth would not fit, so one row with a small box rather than
  two rows), and File > New's ground list has **FROM PICTURES**, which opens the import's dialog for a new map. The
  dialog: the colour picture and the height picture (each a file field with BROWSE), the view (FROM ABOVE / AS SEEN,
  below), **LEVEL 0 AT GREY** and **GREY A LEVEL** (below), and a note that says before OK what the import will do: both
  pictures' sizes, kinds and bit depths, the levels the height picture gives (lowest, highest, how many cells are held to
  0-400), the track's rule, the cost of its step of the history - or why it is refused. A picture chosen fills the view
  from its mark and the two values from its mark or the defaults, so they are always in sight. The files and the values
  are remembered while the editor runs (not in the map). Nothing is restricted after an import: it is an edit like a
  Ground height stroke and a Paint stroke at once, and every tool works on its result as on any ground.
- *The pictures.* Read with Windows' WIC, as the Paint tool's own textures are (`decode_picture`), so what comes for free
  is what Windows decodes: PNG, BMP, JPEG, GIF, TIFF, ICO, JPEG XR (and DDS, HEIF, WebP where Windows has their codecs);
  the export writes PNG. A picture is another person's file: its size and format are read from its header before any
  pixel, and it is refused with the reason - never a crash, never a stretch - when it is not there, is over 128 MB on disk
  (a 16-bit RGB TIFF of 4096 x 3072 is 75 MB), is not a picture Windows reads, holds floating-point values (WIC's
  conversion of those to integers applies a gamma: the note asks for 16-bit grey instead), or its size does not fit
  (below: a PNG claiming 60000 x 60000 px is refused on its header). Windows' PNG, JPEG and GIF readers give the rows of a
  file cut short without an error (nothing where its data ends - measured), so those three are checked whole first: a
  PNG's chunks walked to its IEND (their heads read through a window of 1 MB, so a file of tiny chunks costs a read a MB,
  not one a chunk: 2,000,000 empty chunks in 31 ms, tested), a JPEG's end marker in its last 4 KB, a GIF's blocks walked to its trailer; BMP and TIFF
  readers say so themselves. Pixels are read a band of 64 rows at a time (`CopyPixels` with a rectangle). Out of memory
  is caught and said.
- *The colour picture* goes through the editor's own conversion: 8 bits a channel (WIC's 32bppBGRA, whatever the file
  holds: 16 bits a channel, a palette, CMYK) to the ground's R5G6B5 rounded as `decode_picture` rounds
  (`(v x 31 + 127) / 255`), and the export widens R5G6B5 to 8 bits by repeating the top bits, as `map_tool.py` does
  (`rgb565_image`) - so a picture exported and imported again is the same pixels (all 65536 values, tested). A PNG's
  transparency is the Paint tool's: a transparent pixel keeps the colour under it, a half transparent one blends by its
  alpha. What does not apply to it: the decals are objects (in play the engine bakes them over the ground at the load,
  changes.md 461, whatever the picture is); a kind's colour paints sprites, not the ground; the time of day's light is
  the engine's, laid over the whole picture in play and by the editor's TIME OF DAY - the picture holds the day's colours,
  as the editor's painting does. The editor's baked shadows (the Select tool's INTO THE GROUND) are baked again over the
  new picture at the step's end, as after any stroke - and the export takes them out of its pixels, so a map with baked
  objects comes back without them twice.
- *The view.* The ground's picture is in screen coordinates (a ground point x, y at level z is the pixel x, y - z) and lit
  by the relief's slopes; a modder's albedo is seen from above and unlit. FROM ABOVE (the default for a picture without
  the export's mark): the pixel x, y is the colour of the ground point x, y; the picture is drawn as "The relief" draws
  (each pixel the first ground point that reaches it, front to back) and lit by the slope as the relief lights
  (`ground_lit`, the sun's light), and its depth is 1026 + 8 the level of the point it shows. AS SEEN: the pixel is the
  picture's own pixel, as the export writes it, and only its depth is made from the ground it shows. A pixel no ground
  reaches (the picture's top rows over high ground) takes the picture's colour and the depth of the nearest one reached
  in its column. The land (the ground's own colours, which the relief draws moved ground from) becomes the pixels as
  shown and its GRID and light the new GRID - as a map just read has them -, the textures painted none, the Water tool's
  bits cleared, and the picture's light the sun's (`g_light_lit`): a later Ground height stroke draws the imported
  ground as it draws the editor's own.
- *The height picture* gives the GRID: either the map's size in px (each cell, 8 x 8 px, the mean of its 64 pixels) or
  the GRID's size (a pixel a cell); any other size is refused with both sizes named. Its grey is read in its own depth
  (8-bit 0-255; a deeper one 0-65535; a colour or paletted picture as the grey WIC makes of it, which the note says), and
  level = round((grey - LEVEL 0 AT GREY) / GREY A LEVEL), held to 0-400 (the Ground height tool's range; the cells held
  are counted in the note, never silently). The defaults: the export's own mark when the PNG has it (a tEXt entry
  `OpenLocoland ground`: `view=` on the colour picture, `zero=` and `step=` on the height picture), else 0 and 1 for an
  8-bit picture (a grey a level) and 0 and 164 for a deeper one (its whole range to 0-399). The export writes a 16-bit grey
  PNG of the map's size, each cell's level in its 8 x 8 px, grey = 64 a level from 0, with the mark: the cells come back
  the same. The rows past the GRID's last row (the band, "The map's frame"), which the pictures do not hold, move with
  it: each cell by as much as the last row's cell of its column moved - their shape is kept, an export imported again
  changes none of them (at first they were set to the last row's levels, and a round trip on mission 1 changed its 2,809
  cells of them), and new ground meets them without a step.
- *A new map* (File > New, FROM PICTURES): the map's size is the colour picture's - a side 512-4096 in steps of 256 and
  at most 4096 x 3072 as a whole (File > New's bound), else refused with the rule -, the map made as an empty map of grass
  is, then the import done on it once it is held (`ground_import_after_load`), with no step of the history (there is
  nothing before it).
- *An open map*: the colour picture must be the size of the map's picture (the export's), the height picture as above. One
  step of the history: every cell of the GRID changed (as a Ground height stroke records them), the picture's whole
  rectangle with the land (as a Paint stroke records it), the land's GRID and light, the Water tool's bits and the light's
  kind (`PaintPatch::whole`, given back by `ground_apply`), and the objects moved. The objects, rails and regions stay
  where they are; what stands on the ground follows it as after a Ground height stroke (`stroke_objects_follow`, taken out
  of `end_height_stroke` for both); the track's cells keep their level unless the Ground height tool's TRACK is COVERED -
  the note says so -, and the picture is put down under the rails (`rails_out_of_ground`), as after a stroke; the
  waters' model is built again. Its cost: about 17 bytes a pixel of the picture for the step, about 210 MB on the largest
  4096 x 3072 (measured in the test rig: 193 MB, the import 0.9 s, the address space 916 to 1108 MB; a new map of that
  size FROM PICTURES 1.9 s, 870 to 1113 MB; its export 0.4 s), which the history's 256 MB holds as one step (older steps go, as `trim_history` drops them). Blocks of the
  step's size are allocated (and freed) before anything changes; without the memory the dialog asks whether to import
  without a step of the history - it cannot be undone, the steps before it go. The objects, the GRID's changes and the
  stroke's copy of the picture (about 6 bytes a pixel, 75 MB on the largest) are taken before the picture changes, in
  one try: out of memory there the GRID goes back and it is said ("not enough memory to import the ground - nothing
  changed"; tested with LOCOFIX_FAIL=begin, the allocation of that copy made to fail). A step the history could not keep
  in the end (no memory for the patch) is said as "it cannot be undone", not with Ctrl+Z. LocoFix.log's line of the import
  gives the address space before, at most during (marked at its stages: the step tried, the stroke begun, both lands held,
  the patch made, the step kept) and after. Measured on the largest map (4096 x 3072, test laptop 1, 2026-12-22): a new map
  FROM PICTURES 898 / 1127 / 1124 MB, an import with its step 917 / 1112 / 1112 MB, a second one right after it 1109 /
  1304 / 1112 MB (the history then drops the first step for memory) - under the 2 GB a process without the large-address
  flag has, as the highest of those stages (not a peak sampled throughout). A picture too big to paint
  (`ground_too_big`) is refused as the ground tools refuse it.
- *Export ground* writes `<name>_ground.png` (AS SEEN: the picture as it is, its baked shadows out; FROM ABOVE: each
  ground point's own colour - the land with its light taken out; a point hidden behind ground in front takes that
  ground's colour, the named loss of that view) and `<name>_height.png` (above) next to it, through a temporary file put in
  place at the end. When either file is there already the dialog asks once, both named, whether to replace both - for a
  name typed and one chosen by Browse alike (Browse's own question is off for it): the import's pictures follow the same
  `_ground` / `_height` names, and an export under them would replace a modder's own pictures. The round trip - export AS SEEN, import AS SEEN - gives the same pixels and the same GRID; the depth is
  made from the GRID, so on a mission's picture its own relief (depth the GRID does not hold, "REPAIR MAP") comes back as
  the GRID's - the other named loss. FROM ABOVE and back is within a step of each channel where the light brightened it
  (the light's rounding; a brightened channel at its top stays there).
- *The saved map is an ordinary map*: the `.map` with its GRID and an image of its own (`<map>.vid`, written as every
  painted map's), nothing new beside it, so an older version opens it.
- *What map_tool.py shares*: its `ground.png` / `height.png` are the picture and its depth (the D16 texture, 1026 + 8 a
  level) - the engine's layout, not a modder's height map, so the editor does not read its `height.png`; the colour
  conversion and the depth's rule are the same, and `map_tool.py` gets nothing new.
- *Proven without the game*: `tools\test_ground_io.py` builds `tools\test_ground_io.cpp` with the file's own code and
  runs it on pictures it writes and on pictures of other tools (Pillow's 16-, 8- and 1-bit and paletted grey, a colour
  picture as the height, floating-point TIFF, BMP, GIF, RGBA PNG, 16 bits a channel, CMYK JPEG, TIFF; a JPEG of Windows'
  own GDI+): the export's PNGs read back exactly, the height rule, and every bad file refused with its reason. The game's
  own proofs (an import on a map with track and objects, its undo, save and load, Run the level, the largest map's time
  and memory, a picture of another tool end to end with its relief in a screenshot) are in changes.md 506.

**Region**: drag its rectangle; it is picked at its dashed frame (inside it the
objects under it are), its panel sets the size, the explosions (as they are, on water, on lava), the
fog (none or the missions' mist, dust, haze, glow, set around its level), over the region or the
whole view, steady, rising once at the start or pulsing ("A fog that rises or pulses") - all of it kept in the history (`Region_InitFog` for the fog, the VID pairs set
as `Region_Action` loads them). The palette's Effects group has the generators (water circles and
noise, bubbles, ripples, polar bears, lava eruptions, chimney smoke, sparks, fire, glows) and the
three regions. Checked in the game in Polish and English: an empty 768 x 512 map of grass in its
frame, File > New's and File > Map size's dialogs (the - and + buttons and a preset), a 1536 x 1024
empty map with a lake of light water, a lava field, a sand path, a snow patch, a region with mist and
splashes, a fire from the palette - saved, loaded (the painted picture came back from its `.vid`),
`map_tool.py check` round-tripping the map and its ground image, played: the water rippling, the lava
erupting, the fog over the region, the fire burning.

**Regions, reviewed** (2026-11-04 and 11-05, the Region tool against the engine). A region (`B_REGION`, `struct
Region` 0xd0 bytes; `Region_Action` saves 80 bytes of it: flags, the fog's high and low levels, its
colour, width, height, an unused word, its image VID, six VID pairs) is a rectangle on layer 7 around
its place, at its z. No script refers to one (`GETSPRITE_REGION` of `export.lgc` is declared and never
used; `daynight.lgc` only gives VIDs 750 and 752 rain circles as their child while it rains). The engine
does four things with it: `Region_Draw` tiles its own VID's picture over it (750: the light water's
tiles - a lake's look without the Water tool's bed) and draws the fog between its low and high levels
in its colour (`Graphics_DrawFog`; flag 1 lets it rise once from the bottom, flag 2 darkens with it, flag 8
lays it over the whole view - "A fog that rises or pulses"): per pixel
of a quarter-resolution mask the depth buffer less 0x400 - the ground's picture is 1026 + 8 a GRID level,
so 2 + 8 a level, an object's pixels higher - against the levels times 8 (`Region_Draw` passes them,
`Graphics_DrawFog` multiplies: the fog's top - high * 8 when it stands - + (low - high) * 8): full fog below low, fading out up to high,
none above, clipped to the rectangle unless flag 8 (l05's mist 5-35 lies on its river bed, picture
depth 58-182 under the region; l18's 70-120 on ground at 563-579; l13's 7-20 on the lava at 1; l07's
30-45, flags 10, over the whole view);
`Vid_GetTerrainVariant` (from `World_CreateObject`) makes an object of a pair's first VID created inside
it, less than 25 above it, of the second - the missions' explosions 308 / 309 become the splashes 338
(water) or 528 (lava) -, and with flag 8 anywhere on the map; a creature (`Creature_Construct`,
`Creature_Move`: the underwater dragon 250, the fish 418, the golem 409) remembers the region it starts
in (`World_FindRegionAt`) and keeps to it - l11's and l17's dragons stand in theirs. So does a civil
robot (`CivRobot_Construct` is a creature's; `CivRobot_Move` 0x437410 has the same rule, and its stroll,
`CivRobot_FindNearestObject` 0x437320, takes only a house standing in a region of the same VID - l03's two
robots, army 2, in their 751 of 270 x 71 at 702,1294). The rule, read in both moves: the region is found
at the walker's first move (creature flag 1), a step whose end lies outside it is refused unless that point
is in another region of the same VID, which becomes the walker's (touching regions of one kind make one
area), and a walker that starts outside every region keeps none and walks anywhere. These are the only
callers of `World_FindRegionAt` (and `water_regions.cpp`'s hook of it, for a water's own region): nothing of a
train, the AI or the scripts reads a region, so a region cannot bound a train (a player's suggestion of
2026-12-14 asked for that; a train is kept to a part of the map by its orders - editor-mission.md "Every
army the same orders; guarding an area"). The missions' 118
regions: 751 with nothing set (creature areas and markers: l04 has 29, l17 17), splash regions over
their lakes and lava, five fogs (l01 on a 750: dust 20-60, flags 2; l05 mist; l07; l13; l18 - the
values read back from the loaded level: the file holds them in `Region_Action`'s order, which
`Region_InitFog` turns into high and low), 752 in l06, l09 and l15 (l15's flood raises its 752 with
`ChangeZUnit`). The tool has every kind: the rectangle (16 px at least) at the ground's level, its
panel's size, EXPLOSIONS (as they are / on water / on lava: the pairs), FOG (none, or the missions'
mist, dust, haze, glow around its level, in GRID levels: MIST 50-80 at level 70), OVER: THE REGION /
THE WHOLE MAP (flag 8 - the fog and the pairs both; the row said FOG OVER: THE VIEW, which hid half of
it), FOG LOOK (LIGHTENS / DARKENS - flag 2, `Graphics_DrawFog`'s source blend ZERO in place of ONE, which l01's
and l07's fogs have: the fog takes its colour away from the picture instead of adding it; added light shows
nothing on bright ground - a MIST over snow, on a player's winter map, was there and pulsing and could not be
seen -, a darkening fog nothing on dark ground, and the tint seen is the colour's opposite: HAZE's pink leaves
green, DUST's orange blue; a preset sets the look its mission has - DUST, l01's, and HAZE, l07's, DARKENS (their
flags 2 and 10), MIST, l05's, and GLOW, l13's, LIGHTENS (0 and 8) - since 2026-11-11, before the presets set
no flag and DUST and HAZE came out a pale wash; one step of the history with the fog, and the row changes it
afterwards - checked in Polish: DUST, then LIGHTENS by hand, GLOW, HAZE, each row as said, and an undo), FOG STRENGTH
(changes.md 572, with a fog: 0 .. 100 % - the maintainer's range of 2026-12-23 -, - / + by 10, Shift + click by 1, the number
typed (changes.md 589's rule; over 100 taken as 100), the region's flags' second byte 0xff00 - `fog_strength.h`: code 0 =
100 % (a fog set back to 100 saves no bits), 1..100 = 0..99 %, any other 100 % (101..200 were 101..200 % in builds never
released); the drawing's own percent for each ten is `DRAWN`, chosen so each step of 10
changes the mean colour of three test fogs (the editor's view, the game's 16-bit mode, their rectangles summed) by
about as much as the last - on the screen one thin fog still changes in a few stairs of its 16-bit colour, not at every
step; a value between two tens on the straight line between them; code 0 is 100 %, so
every map made before has it, a map not given one saves as before, and a game without it ignores the bits, which the
exe never reads and `Region_Action` saves with the whole dword. `fog_buffer.cpp`'s hook of `Graphics_DrawFog` scales the
colour it is given - the source of both looks' blend, mask x colour with INVSRCCOLOR, so what the fog adds or takes away
- by the strength. The region drawn is the one `region_pulse.cpp`'s `Region_Draw` hook is in. A preset keeps the strength, NONE
clears it; the water's panel's fog rows have the same row, `water::Fog::strength`) and FOG MOTION (STEADY, RISES AT THE START - flag 1, which the row called PULSING -, PULSES with its
row PULSE: SLOW, NORMAL, FAST: "A fog that rises or pulses"); the palette's Effects group places 750, 751 and 752 as rectangles sized in the
panel; the image VID is the region's own and not set anywhere. FOG and OVER are rows of their own: a
fog chosen stays over the region until OVER: THE WHOLE MAP is set (which says so when the region has
pairs - they go over the whole map with it). A fog's two levels are absolute, taken from the region's
height when the fog is chosen; a region dragged to ground of another height takes its fog along by the
same number of levels (`end_drag`; before, the fog stayed at the old levels: on lower ground everything
lay under its full fog and a rising or pulsing fog showed no motion, on higher ground it was gone) - a
fog over the whole map keeps its levels. The panel's HEIGHT row (LOWER, RAISE; PgUp / PgDn on the selected
region) moves the region's level by 4 and the fog's two levels with it, also a fog over the whole map
(`region_level`: the region's y goes with its z, as in `sheet_level`, so its rectangle stays on the screen;
until 2026-12-03 the only way to another level was to drag the region onto other ground). ON THE GROUND (Home)
brings the level to the ground's at the point seen under the region's handle (`region_above_ground`). The
splash region of water or lava takes its water along - a lake of the Water and lava tool as much as a sheet: the
water that belongs to a region is the kind of its splashes whose level is the region's (within 2, the rule by
which the Water tool finds a lake's region); `sheet_level_kind` lays that kind's tiles again at the new level as
the Water tool's LEVEL - + does, the generators lying on the water (the kind's `effect` and `second`, a level above
it) and the region are moved, all one step of the history - the region alone would leave the water behind (a
first build knew only a sheet's region over the whole map, and a lake's region moved alone). Since 2026-12-17 (a water
as a thing of the map, below) the HEIGHT row moves the region alone: a water's own splash region has no frame and no panel
of its own, and a water's level is the water's - the water half went from `region_level`. A fog over the
region alone on flat ground is a rectangle
of one tint with hard edges, while the missions' fogs lie over the whole map (l07, l13, l18) or in a
hollow, a lake or river bed under a big region (l01, l05), where the fog takes the terrain's shape
(`build\shots\_o_l*.png`: each mission held and run). The maintainer saw no fog after Run the level on
d43e850; in this build it shows in the run - the rectangle at 4 s and on through 40 s (`i2_fog`,
`i2_long`), and with THE WHOLE MAP the tint over the whole view (`i2_w`: the ground's colour outside
the rectangle 112,149,61 against 112,134,27 without the fog). A region of light water (750)
shows only its frame where the ground's picture is not lower than its z: its water tiles are drawn with
the depth test, so a 750 at the ground's own level (as the palette placed it) was hidden under the
ground, held or running, and the missions' lie over a lowered bed - l05's river is its 750 at level 40
over a bed at 0-27 (the map has no water tiles), l01's dust region a 750 at 60 over a hollow down to
10; lowered with the Ground height tool under it, its water shows at once in the held editor
(`i2_lower`). Until 2026-12-17, when the 750 left the palette (a 750 on a map is a water, changed in the Select tool and
the water's panel - moved, its level, its fog, deleted, and copied: Ctrl+C / Ctrl+V / Ctrl+D and the panel's COPY make
a new 750, the one way left to make one; its kind and its shape stay, one rectangle of light water -; the Water tool's
RECTANGLE lays the flat sheets; since 510 a unit drowns in it as in tiles, editor-mission.md "The water's depth"; since 546
its panel's TO TILES makes it a water of tiles, "A region's water made tiles"), the palette placed it above the ground (`lift_water_region`): over a light-water
lake of the Water tool (a tile of VID 204 in its rectangle) at that water's level, one surface with it;
elsewhere `WATER_SHEET` (2) levels above the highest ground under its rectangle, a flat sheet of water
over the ground; the rectangle stays where it was put and the status line names the level and why
("light water region at level 72, 2 above the highest ground under it (70)"). Its picture is tiled in
whole 128 px tiles from the rectangle's top-left corner, so its default 192 px width drew 256 px of
water, 64 past its frame: a 750 starts 256 x 128 and its panel's size goes by 128 (other regions by
32). The Water and lava tool is the other way - a basin with a shore, the tiles, the effects and a
splash region; the guides (3. Water, swamp, lava) and help page 11 say which is for what. Checked in
the game (POLIGON): the sheet at level 72 and a 750 over a Water tool lake at its level 50 both shown
in the editor and in Run the level, the frames only in the editor (`water750b_10`, `_14`). The regions' frames (`draw_regions` of the overlay, and the engine's
`Region_DrawDebug`, vtable slot 6, only with World flag 0x8000 - the debug key O) were not seen in a
run or in Play the map (`i2_w_12`, `_18`, `_19`). Checked in the game besides: l05's and l01's regions
read in the editor (the log line of a selected region: size, flags, fog, image, pairs); a golem inside a marker region and one outside stood where they were placed through 20 s
of a run (golems do not walk by themselves - l13's stand at its script's places), so the creature area
rests on the engine's code and the missions' dragons, not on a run; the pairs on the code path only
(an explosion inside a splash region was not provoked).

**Regions' handles, effects' marks** (`draw_regions`, `pick_class` of `editor_edit.cpp`; issue #13 and the
maintainer's request of 2026-11-10). A region's frame was a dashed line at 0x90 alpha, white for a marker
region: on l01's light paving its 751s and its big 750 lake region were not seen at all until one was
selected, and its inside is picked only where nothing else stands, so a lake's region full of generators was
reached only by its frame. In Select, Delete and Region the dashes now have a dark edge (one pixel off) and
every region a handle in its middle (an 11 px square in the frame's colour, white when selected); a point
within 7 px of the middle is `pick_class` -1, before the cars and units, so a click there selects it, a drag
moves it (Select: the region's own move, its fog following), the right button opens its panel without the
Region tool, and Delete takes it. Other tools keep the faint frames. The effects that draw nothing on a held
level - the generators, whose picture is `vid\generator.vid` (VIDs 206, 291, 305, 337, 392, 401, 402, 414,
441, 446, 504, 505, 506, 510, 520, 522: bubbles, circles, smoke, rockfalls, fumes, lava eruptions, fire, the
polar bears, fireflies, the water's noise, sparks; the lights 311 and 555 have pictures) - get a cyan mark
of 7 px where they stand (white when selected), in the same pass and in the editor's overlay only, so never
in play; their box (`box_of`, at least 20 x 12) holds the mark, so it is clicked and deleted there. All of
it is one `FillBatch`. Checked in Polish on l01 at 1024 x 768 (every frame, handle and the ring's circles
seen; the right button on the 750's handle in Select opened its panel; the 751 dragged by its handle 80 px,
undone and redone) and 1920 x 1080 (the same seen), and on a new map (fire 446 and chimney smoke 291
placed: two marks; in Run the level the fire and smoke and no marks; held again: the marks).

**A fog that rises or pulses** (2026-11-10; `Region_Draw` 0x435770, `src/LocoFix/region_pulse.cpp`,
`BUGS.md` Quirks). `Region_Draw` keeps the fog's top at +0x70, in eighths of a GRID level, and gives it
to `Graphics_DrawFog`: full fog below top + (low - high) * 8, fading out up to the top. Without flag 1
the top is set to high * 8 every frame. With flag 1 each frame takes `g_gameTime & 7` and, when that is
smaller than the frame before (+0x74: the 3-bit count wrapped), a top below high * 8 grows by 2 and one
above it becomes 0. So flag 1 - which the editor's panel called PULSING - is one rise: the fog comes up
from 0 to its level after the map is loaded and stays there for good; nothing takes it down again. No
map of the game has the flag. Measured in the game at the frame limit of 60 (the top logged every time
it changed, a region with levels 60-80 over the sandbox): 0 to 640 in 44.4 s at game speed 1 - 14.4
units a second, 0.56 s a level - and in 26.1 s of real time (51.8 s of game time) at speed 2: the rise
goes by the frames' lengths in ms, not by the time alone. On flat ground at level 70 nothing shows until
the top passes the ground's depth (562: 39 s), then the fog fades in. It rises the same while the game
is paused and in the held editor (the game's clock runs on under a pause), and it did not move in the
40 s after it arrived. The other flags, read in the exe's listing (every access to +0x7c, the beta's
too): 2 makes `Graphics_DrawFog` blend with source ZERO in place of ONE - the fog darkens the picture by
its colour instead of adding it (l01's dust, flags 2, and l07's haze, flags 10; the editor's presets
take those fogs' colours and levels but not this flag) -, 8 is the whole view (and the pairs and the
rain circles over the whole map: `Vid_GetTerrainVariant`, `Object_SpawnChildren`, `Object_Update`); no
other bit is read, the 126 regions of the game's maps have only 0, 2, 8 and 10, and `Region_Action` loads and
saves the whole dword.
The panel's row FOG MOTION has the three choices, one at a time: STEADY (none of the flags), RISES AT
THE START (flag 1; the editor sets the top to 0 when it is chosen, so the rise is seen at once - in play
it happens once after the map is loaded - and says so in the status line) and PULSES (flags 1 + 0x10),
which opens the row PULSE: SLOW (+ 0x20), NORMAL, FAST (+ 0x40). The pulse is LocoFix's
(`region_pulse.cpp`, "Changes from the original" 40): the Region vtable's Draw goes through a hook that,
for a region with flags 1 and 0x10 and a fog, writes the top - low * 8 + (high - low) * 8 *
(1 - cos(2 pi t / T)) / 2, t the game time, T 6 s (12 s slow, 3 s fast) - and a last count of 0 before
the original runs; with flag 1 set and no count below 0 the original leaves the top as it is and draws.
So the fog swings between "full below 2 low - high, none above low" and its steady look, all pulsing
regions in step. The time is the game's clock: the pulse follows the game speed and stands still under
a pause (the time the pause began at is used; the clock is put back to it when the pause ends), and the
held editor, which holds by that pause, shows it moving by the running clock. The bits 0x10, 0x20 and
0x40 were taken because nothing reads them and no map has them; 4 was left alone as the one gap in the
authors' own 1, 2, 8. A map with a pulsing region in a game without the hook (the original, an older
OpenLocoland) has flag 1 and bits it ignores: the one rise. Checked in the game (1024 x 768, limit 60,
`LOCOFIX_REGION_LOG=1`: the top of every region with flag 1 in LocoFix.log): a pulsing region over its
rectangle and one over the whole view through five tops each, 6.0 s apart (5.93-6.07),
the top between low * 8 and high * 8, the tint of the ground coming and going in the screenshots -; at
speed 2 seven tops 6.0 s of game time apart, 3.0 s real; under the Esc menu's pause the top stood for
7.9 s and went on from where it was; in the held editor the same swing; every choice of the panel
clicked with the top following (FAST 3 s, SLOW 12 s, THE WHOLE MAP, the fogs' presets, RISES from 0,
STEADY, undo and redo); a region saved as PULSES SLOW has flags 0x31 in the file (`map_tool.py`) and
pulsed in Run the level, held again and loaded again; the same map on a build without the hook (main's LocoFix) showed no
fog in the screenshots of the first 35 s and the full steady tint from 45 s on; at 1920 x 1080 once, over the
whole view (the fog buffer 512 x 512): four tops 6.0 s apart, the tint over the whole window, no error. A map
without such a region is drawn as before: the held pictures of l05, l07, l13, l18 and of a steady fog on the
sandbox differ between the build without the hook and the one with it by no more than two runs of the same
build do (2 px on l05; the animated objects elsewhere), the mean colour of the fogged view equal within 0.2
of a level; `test_missions.ps1` passed 20 of 20. The panel was seen in Polish and English (the rows inside
the panel, the row's hint whole in the status line); the other four packs' rows are at most 34 characters
of choices, the panel's width, by count only.

**Sheets of water and lava** (the Region tool's MAKES until 2026-12-17, the Water tool's RECTANGLE and THE WHOLE MAP
since - "A water as a thing of the map", below -; `editor_edit.cpp` "sheets of water and lava", now the rising water's;
issue #5, paulevsGitch: regions of water and lava like the vanilla maps', which can be raised and
lowered). The vanilla water and lava are not regions - `objects.res` has three region VIDs, 750 light
water, 751 empty and 752 empty with rain circles, and none of lava -: they are sheets of the kind's
128 px tiles (199 dark water, 204 light, 205 and 229 swamp, 293 lava; SPRITE objects on the 128 grid at
64 + 128 i, 64 + 128 j, all at one level), drawn with the depth test, so the water shows wherever the
ground's picture is lower than the level: l13's 432 lava tiles at 5 and l15's 430 light-water tiles at 21
cover the whole map, l06 has 208 swamp tiles at 17, l12 44 lava tiles round its pits. With each sheet the
missions have one small region (29-35 px) flagged THE WHOLE MAP 1-7 levels above it with the kind's
pairs (308 / 309 -> 338 over water, 528 over lava): a 752 over light water and swamp (l06, l09, l15),
a 751 over lava and dark water (l11, l12, l13, l17); l13 has a glow fog besides (7-20 over its lava at
5, over the whole view). l15's flood raises its sheet over 80 s with `ChangeZUnit(204, z)` and
`ChangeZUnit(752, z + 1)` - extern 156, which is `Object_MoveTo` for every object of the VID. The Region
tool's row MAKES: REGION (as before) / LIGHT WATER / DARK WATER / SWAMP / SWAMP 2 / LAVA lays such
sheets: a drag lays the kind's tiles over the squares of its rectangle (not where another kind's tile is:
a tile shows wherever the picture is below its level, so two kinds in one square would show each
other) at the map's level of the kind - one level a kind, as the engine moves them together -, a new
kind `WATER_SHEET` (2) above the highest ground in the rectangle (a flat sheet over the ground, as the
palette's light-water region), and the kind's splash region where the map has none (32 x 32, flag 8,
the pairs, 1 above the sheet); Shift+drag takes the kind's tiles in the rectangle away (the region
with the last of them); THE WHOLE MAP lays the sheet over every square - a new kind 5 below the map's
lowest ground, so it shows where the ground is lowered under it -; LEVEL - / + put the whole sheet a
level lower or higher with its region (and a fog of it), one step of the history each. A lake is then
the sheet over ground lowered with the Ground height tool, or the sheet raised over the ground - no
ground is lowered and no bed painted, unlike the Water and lava tool, which stays as it was. l13's glow
fog is not laid: it tints all ground below its low level, and l13's ground stands above it; over a
sheet laid on flat ground it turned the whole view orange (the region's panel has it, FOG: GLOW).
Two things found on the way: a sheet a level or two under the ground showed now and then in the held
editor for a second or two (the tiles' own depth against the ground's: at 2 under the ground 2 of 8
screenshots a second apart showed it, at 5 under none; in Run the level the same sheet at 2 under
stayed hidden in all 8), so LEVEL lays the tiles again at the new level instead of moving them - a
moved tile was suspected first and was not the cause, the depth is -, and keep a sheet 5 or more under
the ground where it must not show; and a Ground height stroke took regions along with the ground under
them (`follows_ground`: a sheet's region went 30 levels down into a pit dug under it) - a region's z is
its water's or fog's level, so regions stay now. What a map's script can do with a sheet today: move it
the way l15 floods, `ChangeZUnit(<the kind's VID>, z)` and `ChangeZUnit(<its region's VID>, z + 1)` in
its loop - code outside the editor's blocks stays in the script when the map is saved ("Mission
settings and push lines", `editor-mission.md`) -, or Mission settings' RISING WATER writes that loop itself
(`editor-mission.md` "Rising water": the kind's sheet laid over the whole map at the start level, then moved
as l15 moves its own). Checked in the game on
a copy of POLIGON (flat, ground 70): LAVA dragged over 300 x 200 px - 6 tiles at 72 and a 751 at 73
(flag 8, 308 / 309 -> 528), shown over the ground; LEVEL - three times to 69 - hidden; a pit dug with
the Ground height tool's right button - lava in it; Shift+drag took 3 tiles, undone; saved: the 6 tiles
293 at 69 on the 128 grid and the 751 at 70; loaded again - only the pits show lava; THE WHOLE MAP on a
new sheet: 191 tiles under the ground.
In the game the lava kills an infantry robot (VID 70) that walks into it, wherever its tiles come from
(the missions' sheets, this tool's, the Water and lava tool's): one standing below the level of a lava tile that
covers its place dies with the game's death and the explosion on lava (LocoFix `lava_robots.cpp`, changes.md 66);
a sheet kept under the ground is harmless there, as it is hidden. The water is not this rule's: units drown in it by
`gametact.lgc`'s `WATER_Z` - missions 11, 16 and 17 define it, and so does every editor map with water (changes.md
71, the depth over the unit since 441; what stands in water by design is spared, 452 and 488).
The Water tool's right button or Shift over a sheet the Region tool laid since the level was read takes its tiles away
in the 128 px squares the brush went over and leaves the ground under them as it is (`g_sheet_tiles`; the maintainer,
2026-12-10): a sheet dug no bed, and the eraser raised the ground under it as a lake's (348 cells of a sheet of lava
over sand at 72, the land's colours over the sand). A square the Water tool's brush digs in later is a lake's; a lake
of the Water tool, a mission's lake and a sheet of a map read again give the land back as before. Checked in the
test rig (a lava sheet at 72 over flat sand at 70, a stroke of the right button over it): 348 GRID cells and
22,237 px of colour and depth changed before, 0 and 0 after, 3 of its 18 tiles taken; undone, the same bytes.

**The waters' model** (2026-12-16, the first stage of the waters as layers; `src/LocoFix/water_layers.h` and
`water_layers.cpp`, `tools/water_layers.py`). One model of every water of the map, read from its objects, which stay the
truth in the format the game reads; this stage changes nothing a tool does, nothing saved and nothing in play. A layer is
the tiles of one kind and one level that touch or overlap (8-connected, whatever 128 grid each lies on: its grid is the
one most of its tiles are on, the others are counted off it), or a 750 region (the light water's picture over its
rectangle - l01's and l05's water). A tile marked `{174, id, 0, "Watr"}` in its own stack belongs to layer `id` whatever it
touches; the editor writes it when a water is first changed as a thing of the map (below). 174 is an act of its own: LocoFix's marks are 170-173 (173 the
targets'), export.lgc's acts end at 159 (then ACT_NONE 255), and 174 elsewhere in LocoFix is the script function FWrite's
number, another table. The engine keeps such a command through a save
and a load as it is (`Object_Action` 80 writes the whole stack, 81 reads it back and turns only the acts 0x20, 0x22, 0x4a
and 0x96-0x98 into object pointers) and has no act 174 (`Object_Action`'s default writes "Action: have not this act" to
error.log; an object takes a command from its stack when an animation ends, `Object_Update`), so in play a later stage must
take the marks out of the stacks as the mirror's and the targets' are. The table of the kinds is `water_layers.h` KINDS,
now the only one: the Water tool, the rising water and Mission settings read it (a new kind is a
row there and its picture in VID 944, `tools/patch_data.py` WATER_ICON_KINDS). Each layer has its id, kind, level, grid,
tiles, box on the screen, the generators over it - each belongs to the water under its x, y whose level is nearest under
it, of any kind: the missions' stand from 8 under their water (l12's lava fountains) to 35 over it (three of l09's), and
l17's bubbles 206 stand over dark water -, its splash regions by two rules that answer two questions and are two queries:
in play (`splash_in_play`, what the player sees) as `Vid_GetTerrainVariant` takes them (the rectangle on the map, or the
whole map with flag 8, the layer's level under the region's + 25; a 752 without pairs - rain circles - as water's), so a
region over the whole map is shared by every layer of its kind it reaches, as l12's two lava pits share one; in the editor
(`own_regions`, what a tool moves, grows and takes away with the water) its own, as the Water tool and `region_level` find
it (a 751 or 752 of its splash within 2 levels of it, over the whole map or over its tiles on the screen). The missions'
splash regions are mostly no water's own by that rule - l07's at 45 over swamp at 30, l09's at 42 over water at 40, l12's
and l13's 3 and 7 over their lava, l17's two at 45 under water at 63 - while all of them splash in play. A layer has its fogs too (its 750's own; another region's fog that reaches it with its
top not under the layer's level). An index
of 128 px squares of the screen, over the map with a margin of 512 px round it and the rows past it, and over every
layer's box wherever it lies, answers
`top_at` (the highest layer over a point, on an equal level the higher id), `layers_at`, `layers_in` and
`level_shown_at`. It is read anew when a level is held (loaded, or back from Run the level: `edit_level_held`) and after
every step that made, took away or moved a tile, a generator or a region - done (`trim_history` follows every new step),
undone or redone (`undo`): the editor changes objects only within a step; during a stroke or a drag the model is the one of
the step before. `check()` holds it to its invariants: every tile in exactly one layer, each layer one kind and level and
its own id, each unmarked layer touching itself and no other of its kind and level, a generator in one layer at most, and
the index answering as a plain scan of the objects does. In test mode the step `W<tag>` (`tools/test_game.ps1`) writes the
model, `check()`'s result, whether the model kept was a fresh read's and the time of a rebuild to LocoFix.log, and the old
helpers - `water_level_of`, `water_level_at`, `water_squares`, `water_in_square`, `liquid_over_map` - ask the model too: a
difference is counted and the first five of each written with a fresh read's answer, their own answers kept. Outside test
mode a held level with water writes one line. The operations of the next stage are planned in `water_layers.h` without
the engine (`plan_move`, `plan_set_level`, `plan_erase`, `plan_duplicate`, `plan_take_back`: the objects each moves, makes,
takes away or marks; `applied` replays a plan on a list of objects): the layer a plan changes is marked, a region marked
with a layer's id is that layer's own wherever it stands, a region another layer shares is copied rather than moved or
taken, and a lake's splash region standing off its water is found (`stray_of`) to be offered back. Unmarked waters take
the lowest ids no mark has, so a water nothing touched keeps its id while marks are added. In play the marks are taken
out of the stacks at the level's load and their ids kept in a table (`water_play.cpp`), and World_FindRegionAt leaves the
marked water regions out for every walker (`water_regions.cpp`: a water's region does a water's work only); the editor
carries a plan out on the held level (`water::carry_out`; the test step `W:move <id> <dx> <dy>`, `W:level <id> <l>`,
`W:erase <id>`, `W:duplicate <id> <dx> <dy>`, `W:takeback <id>`) as one step of the history (`water_history`, registered
when a level is held). Checked without
the game: `tools/test_water_layers.py` (grouping, marks, regions and generators, hundreds of layers, an empty map, tiles
past the frame, `check()` against the plain scan; a 4096 x 3072 map full with 50 layers, 44,800 tiles: a rebuild 21 ms,
a million `top_at` 38 ms) and the twin, `tools/water_layers.py table`, on the 20 missions and 25 players' maps: l06,
l07, l08, l09, l11, l13, l15 and l17 one layer each (l15 a tile and l17 two off the grid, in the layer), l12 and l16 two,
l01 and l05 a 750 each, no map with a kind at two levels, generators off the frame on three players' maps (which a load
takes away). Not seen in the game yet.

**A water as a thing of the map** (2026-12-17, the stage 3 plan's first delivery; `editor_edit.cpp` "the waters as
things of the map", GUIDE.md, help page 55). The Select tool takes a water as one thing: a click where no object is, or
inside a region (its frame and handle stay the region's), selects the water seen there (`top_at`), drawn round its outline
(`water::outline`: the sides of its cells whose neighbour has no tile, joined into runs, and the four sides of a tile off its
grid or of a 750's area - its shape, not a box a tile, made once a change of the model); a click again on that spot the
next one under it (`layers_at`). A drag of the selected water moves it where the button is let go, its outline showing
where it goes - nothing moves before, so a drag is one plan and one step whatever its length -, past the map's frame too
(a drag begun on a water not selected is the select box, as from the ground before: a water moves only once selected) -
its step the cursor's and the camera's (the map scrolled with the button held, by the middle button, the arrows or the edge,
carries it along: `continue_water_drag`, also once a frame, as the objects' `drag_follow_camera`), and PgUp / PgDn / Home
pressed meanwhile kept to the drop, one step with the move; Shift+arrows by 1 px or 8,
a key held down one step (`merge_steps`); PgUp / PgDn / Shift+wheel its level by 1 (Shift with a key 4; height_rule's
SheetLevel step), Home just over the ground under its middle, with the height tag (`tag_water`); Del, the Delete tool's
click and a sweep that began on a water (with no filter) take it away, its ground's hollow staying (decision 1 of 16.12) -
a sweep begun on an object or the ground leaves the waters it crosses, as before (`Sweep::waters`); Ctrl+C keeps a
`water::Copy` (its objects as they were, so it is pasted after the original changed or went), Ctrl+V puts the copy's
middle at the cursor, Ctrl+D beside the original a tile apart - in this editor only, not on the clipboard. Its panel (the
right button; `water_rows`, a panel whose object is the water's first tile or its 750, the anchor): LEVEL, KIND (a water
of tiles: `plan_convert`, its tiles laid again of the kind's VID where they are, each generator of the old kind the new
kind's in its place - its second where the new one has a second -, its own regions' pairs the kind's), FOG (`plan_set_fog`:
NONE; UNDER WATER, the authors' mist of l05 from 35 to 5 under its level, colour ff006478; MIST, DUST, HAZE, GLOW, the
region panel's presets round its level; on its 750, else its own region alone with a fog, else one not over the whole map,
else a 751 made over its box for it, marked - one fog a water, NONE takes it and a region made for a fog alone), FOG LOOK
(flag 2), SPLASH (its
own regions' count; a strayed one's TAKE BACK, `plan_take_back`; ALSO SPLASHED BY A REGION, which selects a region that
splashes it in play and is not its own), COPY, DELETE; it closes and the frame goes when the selection does. The Water
and lava tool's row WATERS lists every water, 8 a page: each its kind's picture and level, its words in the tip; a click
selects it in the Select tool and centres the view on it. Each change is a plan (`water_layers.h`) carried out by
`water::carry_out` through `water_history`: the touched objects' states before, the plan, the objects it made with a
state of not there - one `commit`, under OpMove, OpNudge, OpSheetLevel, OpDelete, OpDuplicate, OpPaste, OpSheet,
OpSheetAway, OpWaterKind or OpWaterFog, the step keeping the plan's id (`Operation::water`). `State` keeps an object's mark
(`water_mark`), so undo and redo put the marks back with the tiles. The selection and its panel go through an undo or a
redo (`water_keep_before` / `water_keep_after`): the water selected is found again after by the objects still there - the
step's, when it changed that water (its tiles laid again: a move, a level), else its own -, the one most of them belong to
(an unmarked water's id may be another's then), and a plan's step undone with none selected selects its water (an erase
undone gives it back selected); they go only when nothing of it is left. Any other step that changes a water drops the
selection. A water's own region has no frame or handle and is not picked (`water_own_region`, a set of handles made once a
read of the model) - its fog is the water's panel's. The walker rule (section 3 of the plan, `water::regions_held`,
`detail::keep_held`): a region of the water's own alone that a civilian or a creature stands in at the start - found as
World_FindRegionAt finds it, layer 7 from its end, the marked regions left out as `water_regions.cpp` leaves them - is
never taken over: it stays where it is, unmarked, its pairs cleared, as their walking area; the water gets a new region
over its box on the map with the pairs and flags, marked; the status line names who was held (MsgWaterHeld). The old
tools leave a changed water alone: the rising water's sheet (`sheet_tiles`) and the kind's level (`water_level_of`, which
the rising water and the drowning's WATER_Z read) are the unmarked tiles' - a map with no changed water reads exactly as
before; Mission settings' rising water puts the flood kind's changed waters at its start level with `plan_set_level`, in
the same step (in play `ChangeZUnit` moves every tile of the kind anyway). `water_level_of` is read from the model once a read anew (`water::held_kind_level`: the first unmarked tile of the
VID in the world's order, else the first marked one, as the scan took it) - the height tag and the rows asked every frame,
and a scan of every object was a frame's work on a big map; in test mode the scan as well, a difference logged.

The Water tool's SHAPE (`water_tool_groups`, `S`): BRUSH is the lake with a shore as before; RECTANGLE lays the kind's
tiles over the 128 squares a drag's rectangle meets (`rect_lay`), the surface only, as the missions' sheets: begun on a
water of the kind it grows it on its grid at its level (`plan_add_cells`: its tiles marked, its own region alone grown over
the new box, one made when it has none), else a new water (`plan_create`, with its own splash region over its box - the
kind's: a 752 over light water and swamp, a 751 over dark water and lava -, marked) at LEVEL: NEW is `WATER_SHEET` over the
highest ground whose place is in the rectangle (`new_level_over`, kept for the rectangle and the history's size), or the row's
- + (PgUp / PgDn / Shift+wheel; Home or NEW: back to NEW). A square any water's tile lies in is left out (`taken_squares`,
made once a read of the model); since change 661 the preview (`draw_water_rect`) draws such squares as red frames on the
rectangle's grid (`RectLay::taken`), but for those of the water the drag began on (its own: nothing to tell), and the
status line adds " - M already water" (StatusWaterRectTaken); the whole rectangle's frame stays white and what is laid
is not changed. Shift+drag or the right button takes the kind's tiles meeting the rectangle away
(`plan_remove_cells`: the generators on those squares with them; a water left with tiles marked, so it stays one however
it is cut; one left with none goes whole with its own regions alone). THE WHOLE MAP: a new water over every free square of
the map and of the rows its level shows past the frame, at LEVEL or (NEW) 5 under the lowest ground, with a splash region
flagged over the whole map as the missions' sheets. The squares are drawn while it is dragged (`draw_water_rect`; the
tiles a Shift+drag takes red) and the status line says where they go. The Region tool makes regions only: its MAKES row
with the liquids, the sheet's LEVEL - + over every tile of a kind, THE WHOLE MAP and their texts went (`lay_sheet`,
`sheet_whole_map`); a region's HEIGHT moves the region alone. The 750 left the palette; one on a map is a water. The Water tool's brush over a changed water is stage 4's; until then it
lays unmarked tiles at the kind's level as before. Where two waters overlap: World_DrawLayer draws a layer's list from its
last object to its first, the tiles with the depth test and alpha, so where the ground's picture is below both levels
both are drawn, the one earlier in layer 6's list last, over the other; where the ground is between them only the higher
shows. A plan lays tiles again (new objects at the list's end), so a water just moved, raised or copied lies under the
older ones where they overlap, and an undo puts the old tiles back at the end too; a 750 (layer 7) is drawn after every
tile. Higher wins only with stage 5's drawing hook. Water shows only where the ground's picture is under its level, so a
lake dug into flat ground and moved away lies under the ground there: `water_shown` (8 x 8 points a tile, `water_samples`,
at most ~24,000 a water, each standing for its share of the area; where `ground_seen_level` is under the level) - under
32 x 32 px of the water seen after a move, a paste, a copy or a level is said with the way out (Home), and the outline - the
frame and a drag's - turns orange-red (`water_shown_kept`, kept until the model, the history or the drag's place changes).
A share was judged first and a small lake plainly seen in 6 squares counted as hidden. The squares a water's step leaves
(its tiles moved, laid again at another level, or taken) follow the cells afterwards (`water_left_dry`:
`ground_depth_follow_stroke` with those squares as `gone`, the patch in the step): the brush keeps the picture over lowered
cells under a tile where putting it down would show or hide the water, and left dry that band stood over its ground - the
next load put it down as "an older version's levelling". SPLIT trims each part's own region to its part's box (a region
over the whole map left alone); a tile whose seen water is two patches (two lakes sharing a square) is said in the PARTS
row, which SPLIT cannot part. Since changes.md 431 only when the patches stay apart through the tiles around it too (the
tiles' own patches joined where two touching tiles' points along their common side, or at their corner, are both wet;
tiles off the grid that overlap join all theirs): one lake whose shore goes out of a square and back in was said as two
lakes before, also in the guides' picture of the water panel.

**A region's water made tiles; ADD / TEAR OFF** (2026-12-22, changes.md 546; the maintainer: "for easier tearing off
of water tiles"; `water_layers.h` `region_tiles`, `plan_region_to_tiles`, `plan_remove_tiles`, `detail::take_tiles`;
`editor_edit.cpp` `water_to_tiles`, `to_tiles_drowning`, `water_tear_off`, `TearDrag`; help page 67). The water's panel
has a row TILES. On a 750's water it is **TO TILES**: light-water tiles (204) at the 750's level over the squares its
picture is drawn in - whole 128 px tiles from its rectangle's top-left corner, as many as its width and height begin
(`Region_Draw`; up to a tile past the rectangle), so the look stays and the strip past the frame drowns now too (the
known limit of 510 gone for that water). A square is left out when its tile's middle is not over the frame (the map and
the rows its level shows past the bottom: the RECTANGLE's rule) or when another water's tile has its middle in it (one
water a square); both are counted. The tiles are marked with the water's own id, so it stays the water it was (its id,
its selection, its panel). The 750 goes and a 752 takes its place - the light water's own region (rain circles, as the
750 had from `daynight.lgc`) of the same rectangle, level, flags and fog, marked the water's own, with its pairs (the
light water's where it had none, as every water of tiles has); its other own regions are marked. A 750 a civilian or a
creature stands in at the start (`regions_held`) stays their walking area: its 752 is left unmarked with the fog and no
pairs, and the water gets a region of its own over its tiles (`keep_held`'s rule). Before it acts it asks
(`ask_whole_map`, No the default; tests only with `-Ask`) with the real counts: the tiles, the squares left out, and the
units whose drowning changes - below the water over them after and not now (the strip), or the other way (a square left
out) - both answers the model's (`covers_map`: the 750's rectangle, the tiles' squares, the highest water over a point,
GetUnitWaterZ's rule), and says that in play it counts once the map is saved. One step of the history (`OpWaterTiles`).
A unit there is what `gametact.lgc` drowns: its loop walks `FirstUnit(U_UNIT)`, objects of sprite type U_Unit (cars,
robots, guns, the armies' buildings) - a U_Object with hit points (l01's and l05's scenery houses 805/806/895-902, 170-173)
is not in that list (record.txt of l01 and l05, checked in the test rig) - with hit points, not spared
(`drowns_in_play`; F's red marks and the rising water's count read the same rule). What the map's scripts do to the
water is said in lines of their own: the rising water (Mission settings, or mission 15's FLOOD) moves its kind's tiles
and splash region by their VID (`ChangeZUnit`), never a 750, so a 750 made tiles rises and falls with a light-water
flood where it stayed before (the line gives the flood's levels); a line of the map's own scripts (every `.lgc` of its
folder, comments left out) whose code names the number 750 is named (`mission_script_names_750`, "file:line") - such a
script finds no 750 of this water after it. TO TILES asks, it does not refuse: none of the missions' or the shipped maps'
own scripts names 750 (only the shared `daynight.lgc` and `initdefault.lgc`, which set the rain's circles of a 750 and a
752 alike), and l15's flood moves a 752, never a 750.
On a water of tiles the row is **ADD / TEAR OFF**: the Water tool with RECTANGLE and the water's kind, working on that
water alone (`g_tear`) - the left button adds the free squares the cursor goes over (every 8 px of its way: a square of
its grid whose tile's middle is over the frame and in no water's square, `add_cell_at`) with `plan_add_cells` (its grid,
level, kind and own region), the right button takes its tiles the cursor goes over (`plan_remove_tiles`, the generators on
those squares with them, as the rectangle takes them), each drag one step when let go (`OpWaterAdd`, `OpWaterTear`);
Shift+drag takes a rectangle of that water alone (`plan_remove_cells`'s `only`). Before the click the square under the
cursor shows what a button does there: red on its tile, green on a free square, nothing on another water's square or
past the map; a drag's squares stay red or green until it is let go. It ends with another tool (`choose_entry`), S, another
kind, the water gone, or a level loaded or made (`edit_reset`, which puts the tool back to Select without `choose_entry`). Out of it the RECTANGLE and its Shift+drag are as before (every water of the kind in the
rectangle). Joining two waters is not in it: a square of another water is not free, so two waters that come to touch stay
two (a JOIN was proposed, not built). **The way back** (tiles to a 750) is not built - it waits for the maintainer's word;
its rule would be: only light water at one level on one grid whose tiles fill a rectangle with no hole and no generator;
the 750 over that rectangle (its width and height the tiles' whole squares) with the fog, flags and pairs of the water's
own region, which goes; anything else refused with the reason.

**The brush and the eraser on the model** (2026-12-17, delivery 3's first part; `editor_edit.cpp` `start_ground_stroke`,
`marked_dab`, `end_ground_stroke`; PLAN-water-delivery3-brush.md). A stroke begun on a marked water (`water::brush_target`:
of the waters at the press, the highest of the brush's kind, when marked) takes its id, level and grid (`g_gstroke.mark`,
`gx`, `gy`; its own cells as `tiles`); `marked_dab` lays its tiles on that grid (`water::brush_cells`, `cell_under`) marked
with its id. Another water's tile meeting a cell's square on the screen (any kind, any level, the model as the stroke began
- the stroke alone takes tiles, so `removed()` is the overlay) is weighed as `tile_overlaps` weighs another kind's: its water
where they meet (`box_wet`), all of it gone over by the kind's brush (`box_gone_over`, the stroke's and the kind's earlier
`g_water_cover`) - taken with the generators over its square (`stroke_take_tile`), else the cell held. The stroke's end
places the generators by the target's cells and grows its own marked region (a 751 / 752 of its kind made at its level + 1,
marked, when it has none). The eraser's old loop leaves marked tiles alone; a marked water's tiles go by the model, each a
tile the brush reached (`box_distance`) whose square is dry or dug back (`box_dug_back`), and a marked water left with none
takes its marked regions alone. While the map has marked waters `liquid_over` and the land's top ask the model for them, and
the eraser's squares of the unmarked come from the model's unmarked layers - the same set as `water_squares` gives on a map
without marks. A stroke begun on an unmarked water or on none is the code of before - but for the rule of 2026-12-17 below
(a square goes over when under 32 x 32 px of the other water still shows), which changes an old map's stroke only where
such a rest held a square. BED (`g_water_bed`, off by default until change 660, on since) decides whether `ground_lower` paints the kind's bed
texture. Since change 663 the row's BED group ends with a 40 px tile of that texture for the kind chosen now: the index
is `WATER_KINDS[g_water_kind].bed_texture`, the one the stroke hands `ground_lower`, and the picture its
`ground_texture_sample` (the 128 px sample the painting lays), its middle 40 x 40 pixels at their own size
(`draw_texture_tile`, kept per texture, drawn as 1 px rectangles in one FillBatch; the sample shrunk to 40 px by means
came out a flat colour, the grain averaged away) - unlit, where the painting lights each pixel by the slope. Framed in
brass with a dark line inside while ON, dimmed to about 0.4 while OFF; its tip (TipWaterBedTexture) names the kind and the texture, a click puts the
same words in the message line. A texture with no sample (not available) shows no tile; every kind has one today
(sand 3 under light and dark water, 10 swamp, 2 forest floor, 9 lava). Not yet: the sheet tiles' memory (`g_sheet_tiles`, F14), the old helpers moved onto the model, the preview's
outlines of replaced cells in a marked stroke (none are drawn there).

**The higher water wins** (2026-12-17). The engine draws a layer list from its last object to its first, so of two tiles
over one place the one earlier in the list is on top - the older. `water::draw_order` sorts the water tiles that meet one of
another level among their own slots, highest first; `water_layers.cpp` `order_for_drawing` writes it into the world's lists
before the model is read anew after a step (not at a load). The model's own rule (`layers_at`: the highest first) and the
picture now agree. `Level_Save` writes each list from its end and a load fills it in the file's order, so the save
turned the tiles round and the lower water was in front after a load and in play; `write_map_files` puts each list's water
tiles in the reverse order among their slots before the save and back after it (`water::reverse_tiles_for_save`), so the
file holds them in the list's order (2026-12-17, the random series with waters, seed 4). A square of another water goes over to a stroke when what still shows of it is under `WATER_REST_PX`
(32 x 32 px, `tile_gone_over`, `box_gone_over`); the old stroke weighs the marked waters by the model (`model_overlaps`),
the marked one weighs every water so. The eraser takes a marked tile it reached showing less, and a reached water's rest
when all of it shows less. A kind's level for a new stroke is its unmarked tiles' (`WaterSquares::free_level`);
`liquid_over_map` puts a marked tile at its own place and level. The squares a step leaves dry are judged on the map
(`water::left_dry`; `ground_depth_follow_stroke`'s `gone_ground` gets the ground's point) - on the screen at the water's
level a square's top rows were missed and a level's step counted as leaving the whole water.

**The band at a lake's edge** (2026-12-17, round d8). The brush lowers the picture in place, pixel by pixel in its circle
on the screen; the cells it lowers (their screen place inside the circle) show their ground 20-25 px lower on the screen
once lowered. Under a water the two hollows differ: along the upper edge the picture is lower than the cells, along the
ends and the lower edge the cells are lower than the picture. Until this day the stroke's end made each pixel there follow
the cells when both stood on one side of the stroke's level, and kept it where they did not - right for that level alone: a
shelf of the cells' next to a ridge of the picture, which a level raised later showed as two thin hooks at a lake's ends,
lava at another level as a strip apart along the upper edge, and a lake moved away (its band followed dry, the bed's colour
given back where the depth went up) as a hard line across its hollow. The rule now, one for every step of the waters
(`ground_depth_follow_stroke`, the stroke's end and `water_left_dry` after a plan): under a liquid's tile the picture stays
as it is - the brush's hollow is the water's shape at any level -, a dry pixel follows the cells; a step's left squares keep
their colours (the hollow and its bed stay where they were dug). The cells under a water may stand off the picture; the
load's repair keeps such depth over a liquid. Worked out in an offline model of the band (the brush's lowering, its
cells, `each_seen` and this follow): the rule before gives the rig's hooks and line, this one neither. A stroke's dab lays its tiles before it digs: a square held for another water is not dug (picture
nor cells, `ground_lower`'s `skip`), so the other water does not fill new ground there - the stroke's water and its
bed end in a straight line along that square (one water a square), which stays so until the square is replaced (the
maintainer's decision of 2026-12-17, after the random series' seed 23 found the straight edge); a stroke begun in another kind's
water takes that water's level from the model when waters were changed in the editor.

**The eraser's edge** (2026-12-17, round d9). The eraser gives the picture's depth back by the brush's weight, as the brush
lowered it: `ground_depth_follow_cells` with `EraseSoft::Dab` keeps each pixel's highest weight of the stroke
(`ground_erase_weight_at`) and puts the depth back from where the stroke found it toward the original by it, where the
pixel's cell agrees; `EraseSoft::End` at the stroke's end does the same by the kept weights, and `ground_depth_true` there
leaves every pixel the brush did not cover whole (its `liquid` answers for them). Before, a pixel got its original whole
inside a hard circle and on every cell given back past it, and the stroke's end did so wherever a cell was back: the shore
in 8 px steps. The tiles: `erase_settle`, one rule for unmarked and marked waters from the model - a tile the brush reached
goes when its square shows no water, or none the Water tool lowered with its cells back (a terrain's own valley); a rest
under `WATER_REST_PX` goes unless its water joins, across their side, a kept tile's of the same water; a sheet's tile
(`sheet_square`: the mission's flood kind in a square never dug, or a water changed in the editor over ground never dug)
goes where the brush reached. The land the eraser makes up under a liquid whose original is unknown (`start_land`) is made
only under the waters as the map was read (`land_liquid_over`); `g_sheet_tiles` is gone (F14). `liquid_over_map` reads the
model (`liquid_over_objects` while a water stroke's step is not made). A dab lays its tiles before it digs; a held square
it frees gets the digging of the stroke's earlier dabs within it. The eraser's way back is not exact in depth on shaped
ground: at its soft edge a pixel the brush reached in part ends up to `DEPTH_AGREE` (2) levels under the ground it shows -
the stroke's end makes only pixels more than that off follow the cells. Left so on purpose (the random series of
2026-12-17, --relief seeds 42 and 43: 130, 586 and 3062 px, every one 0-2 levels under, none over): a pixel under its
ground hides nothing - an object's or a rail's foot stands over it - and with no water left over it no liquid is drawn
there; `tools/ground_fuzz.py` counts the eraser's way back by its own 2 levels for that reason.

A texel `ground_relief` carries from a wet point (under a tile, where the brush's band is kept as dug) onto a dry one keeps
no relief of its own, whichever side of its ground it stands (the F1 line, widened 2026-12-17: FLATTEN beside two squares
of two levels lifted the band of a lake's lower edge, over its cells, into the dry rows between them - 15 px up to 8.5
levels over their ground, --relief seed 43). The waves' generators of a water the Ground height tool hides stay with its
tiles: the tiles stay too (open, below the decision).

Lakes of one kind and level whose squares touch are one water (the
model's rule: 8-connected tiles); the guide and help page 55 say so. When their seen water does not meet, the panel shows
PARTS: n and SPLIT (`water_parts_seen` reads the ground: two touching tiles meet where the water shows 2 px into both,
every 4 px along their common side, or at their corner; `water::parts_of` joins them, a hidden tile goes to the part it
touches; `water::plan_split` marks each part with an id of its own - the largest keeps the water's and its own regions,
each other part gets a splash region over its box -, no tile laid again).

What outlives a change of the model holds a water by its objects, never by its id (`water::WaterRef`, `water::water_of`;
2026-12-17): an unmarked water's id is its place among the unmarked, so an erase frees it for another (Del on l16's lake 1
left lake 2 selected as "water 1"). The selection, the drag, the nudge's step and the height tag keep a `WaterRef`, the
panel its own object (`context_water`: the water that object belongs to now), and a plan's water after it is the plan's
id only when that water carries the plan's mark (`water::water_after`; after an erase, none). The WATERS row and the
panel's rows are built anew each frame, so their ids are the frame's.

**One rule for "wet"** (the ground audit's F1, 2026-12-17; `water::wet_at`, `water::held_wet`): a point of the screen is wet
when a liquid tile's 128 px square at that tile's level covers it - what the game draws and `liquid_over_map` answers (a
750's area is no tile). `ground_relief` carries a texel's depth under its ground (`fine` < -1) that the Water tool lowered
(`WATER_LOWERED`) only onto a wet point; elsewhere the point takes its ground's depth. Ground raised beside a lake took the
bed's offset into the dry rows between two squares of two levels before (the audit's section 6a: seeds 42 and 43). The
model is current whenever the relief is drawn (Ground height's strokes and the steps that move the ground change no
water), and its reads are const, so the relief's worker threads ask it as they draw; with no model held a point counts as
wet (as before). Timed without the game on 4096 x 3072 with 50 waters
(`tools/test_water_layers.py`): a plan of a water of 896 tiles 2.8 ms (905 edits), its outline 0.01 ms, a click's
`layers_at` and `top_at` about 1 us. Not seen in the game yet.

**Shadows baked into the ground** (2026-12-02; the Select tool's **SHADOWS: INTO THE GROUND / LIVE**;
`src/LocoFix/shadow_bake.cpp`, `editor_ground.cpp` and `editor_edit.cpp` "baked shadows"). A wish of the Discord:
islands built of hundreds of bushes with rock sides, where the bushes' shadows overlap into a stack of dark discs
(GitHub #17 asks for the objects themselves in the ground's picture, see below). The selected objects' shadows are
drawn into the ground's picture as the engine draws them: the same strip as `SpriteVid_DrawShadow` (engine.md
"Shadows") laid over the picture in software against the picture's own depth (the z-buffer's ground is that
depth), a pixel shaded where more of the strip's faces toward the viewer than away from it pass there - the
volume's ground. The shade is the engine's, x 164/255, once wherever shadows overlap (as fix 103's ONE SHADE, which
the player may have off). Only what stands still for good is baked: the classes `B_TERRAIN` and `B_OBJECT` (plants,
stones, decorations); units, buildings and vehicles keep their live shadows - they move, turn or can be destroyed
in play, and a baked shadow would stay behind (the status line says how many were left so). A decal bakes too
(since 2026-12-03): in the editor it is an object of class 0 that casts a live shadow, but in play the engine paints
it into the ground and takes the object away as it is made, with no shadow (editor.md "`Vid_Read`",
`GroundVid_BakeObject`) - so nothing ever moves it, and its shadow reaches the game only baked. Until then it was
passed over, and a player's floating islands (2026-12-03) showed why that was wrong: the round bushes (936) on the
pillars kept dark, overlapping shadows of their own over the baked shade of everything else. Each baked object gets a
mark, the command {172, 0, 0, "Bakd"} in its command stack as `mirrored.h`'s, saved with the map; LocoFix draws no
shadow of its own for a marked object (in play the marks go out of the stacks before the engine sees them). LIVE
takes the marks away and the shade with them.

The editor keeps which pixels carry a baked shadow (a byte a pixel, in the strokes' patches too) and keeps it true:
- the brushes keep the shade: a texture or the gravel bed painted where a baked shadow lies is painted in it
  (darkened the same), and the right button or Shift puts the original back in it too;
- the ground moved (Ground height, the Water tool, a building's flattening, the depth repair): the end of every
  stroke shades the pixels it changed again from the baked objects and the picture's new depth - a shadow over a
  raised hill takes its new shape, ground laid anew has it where it falls;
- a baked object moved, turned, mirrored, deleted or put back, or its mark put on or taken away: the shadows over
  where it stood and where it stands are made again from the baked objects, as a part of that step (its picture
  patch, merged with one the step has; the Delete tool's sweep merges its steps' patches) - one undo takes both
  back. It is done once the step is complete (a caller may add to it): at the next step, undo, save, Run the
  level or frame. While a baked object is dragged its shadow stays where it was until the button is let go;
- baking again is never shade on shade - a pixel is shaded or not, and the shade comes out by dividing it back
  (exact for a pixel shaded here: the darkened channel, divided and darkened again, is the same value);
- a map loaded: its picture has the baked shadows in it; the editor finds their pixels from the marked objects and
  takes them as the ground without them for the picture's original and the ground's own colours (divided back).
In the original game, without LocoFix, the mark is a command it does not know and drops: the object casts its own
shadow over the baked one, and the ground under it is darkened twice. Limits: the shadow is the object's frame as it
stood when baked (the plants and stones have one still frame: none of them sways or bobs); it falls on the ground only (a live shadow also
darkens a sprite standing in it); a baked shadow would stay if a map's script took its object away.
Checked in the game (1920 x 1080, l02, the rig): 15 trees baked, undone, done again, saved and loaded back (the same
12531 px found again), and in Run the level their marks kept out of the engine's way; three dandelion trees placed on
the yard's sand, baked - the shade the same as their live shadows -, grass painted across it (the shade kept on
the grass), the ground raised and flattened under one (its shadow made again), the three moved (the shadows went
along, nothing left where they stood) and undone, one deleted (its shadow gone) and undone, redone - each undo
gives the picture back to the pixel; l04 in play with the old and the new build: the ground and the plants the same.
The ground pillars (623 earth, 624 stone, 628 minerals - the pieces players build islands of) were checked on maps
made for it: each of the three in its five looks alone, in blocks of one kind and in a block mixing them, and 300
earth pillars in one block. All of them bake (class TERRAIN, no flag against a shadow, not decals); alone, a baked
shadow is the live one to a few pixels at its edge, in every look; at a block's edge the original's stacked dark
discs (each pillar's shadow over the others') become one even shade, as with ONE SHADE live. Inside a block the
live shadows also fall on the neighbouring pillars and darken their lower parts; baked, those parts are lit - the
block comes out lighter (9 % of its pixels, 2-3 of 255 on average): for a dense block ONE SHADE keeps that
shading. 210 pillars bake in about 0.1 s; a frame of Run the level costs the same as before (60 fps, the shadows'
pass 0.6 ms either way).

**Baked shadows of the whole map** (2026-12-02; `editor_edit.cpp` "what stands still for good"). For one day of
2026-12-02 a placed object's shadow was baked by default (the maintainer's "daj domyślnie wypalenie" after the pillars'
test); the same evening, after a talk with a player, he went back: "default will stay as it is in game". Placed objects
cast their live shadows; baking is the author's choice with the Select row's buttons. What that day added stays as a
choice:
- With nothing selected, INTO THE GROUND bakes every object of the map that stands still for good and LIVE gives every
  baked object its own shadow back. Both change the whole map at one click, so the editor first asks (`ask_whole_map`,
  `editor.cpp`: the Yes / No box of "Back to the menu?", No the default so that Enter or a stray click does not say
  yes; the question says how many objects and that Ctrl+Z undoes it), and the change is one step of the history.
  Tests are not asked unless `test_game.ps1 -Ask` (LOCOFIX_TEST_ASK=1).
- One function decides what the whole map's bake takes (`still_for_good`), and one switch would bake a placed object
  at once again (`BAKE_NEW_OBJECTS`, false; with it, a click, a stroke or a scatter of the Decals' way, the pipeline's
  pieces and a paste from an editor whose clipboard did not hold the marks bake the objects the rule takes).
- The clipboard carries the marks (after everything else, "BAKD" and a byte an object, which an older editor does not
  read): a copy, a paste and a duplicate keep each object's choice, in another editor too.
- Maps saved during that day keep the marks their objects were saved with.
The rule takes an object that is:
- of the class `B_TERRAIN` or `B_OBJECT` and the sprite types `U_TERRAIN` / `U_OBJECT` only - never a unit, a
  building, a train car, a gun, a region, a rail or a turret;
- drawn with a shadow (`shadow_bake::casts`); a decal (class 8, 61 kinds: grass, bushes, reeds, stones, paving)
  always, whatever its flags - in play it is painted into the ground and never moves or goes;
- without hit points (`Vid.maxHp` 0): nothing destroys it;
- one still frame: no animation but `ANI_STAND`, of one frame a direction - not a flag, a fountain, a gear, a pump,
  a fire, a fan, a crane, a firework, a light spot that pulses;
- no animation that makes another object (`Vid.childNvid`, +0x1bc): not a generator of smoke or sparks, not a ruin
  that a dying turns back into a building (the repair point's ruin 105 makes a 104);
- without the VID flags 0x40 (the object map: the engine finds it by its place - walls, the decor's buildings,
  bridges, platforms, towers, pipes of the buildings, signs), 0x20 (the money crates, and one ice stone, 283),
  0x2000 (the dead forts' guns, the dead depot, Charybdis's dead pieces, the dead anthill, lanterns - what the
  missions put in the place of something destroyed) and 0x10000 (bobbing);
- not a flat light spot, a wreck, a flag, one of the palette's EFFECTS, a whole or a piece of one (the citadel's
  corkscrews, Charybdis's parts, a level exit's top - the engine and the missions' scripts swap and take those);
- offered by the palette (`palette_has`, a mod's object too): what only the missions place stays live (the
  volcano's plug 531, which a volcano's script may blow away).
Of the 264 kinds of class TERRAIN and OBJECT in objects.res that leaves 65: the trees, bushes, flowers, cacti,
mushrooms, crystals, icicles and stones of the forest, swamp, meadow, desert, ice and park lands, the three ground
pillars (623, 624, 628), the volcanic rocks (292), the fence (626), the railway lamp (151) and the oil pipes (632).
The trees do not sway (one frame). Left live: 47 kinds with hit points (the decor's buildings among them), 66 of the
object map, 43 animated, 20 that make another object, 12 of other sprite types, 4 crates, 3 wholes or pieces, 2
effects and 2 the palette does not offer. A map's own script can still find any object and take it away - its baked
shadow would stay (the help says so). The choice by hand stays wider: INTO THE GROUND with a selection bakes any
selected object of the two classes, the author's call. A map is never changed by being opened. A map on a campaign's
ground picture takes the picture as its own at the first baked shadow, as at the first stroke of paint.
A baked shadow lies on the ground only (it is the ground's picture): an object beside a baked one is not darkened by
it, which a live shadow does. A player's wish of the same talk, not decided: a choice to switch a chosen sprite's
shadow off altogether.
Speed: a step that only adds baked objects (a paste) shades just their own shadows over what is already shaded
(`ground_shadows_add`), and a stroke's end does not redo the picture after it (`g_stroke_shadows`); any other step (a
move, a turn, a delete, the ground raised under them) redoes the rectangle from the marks. Unshading puts back the
picture's own pixel when shading it gives the pixel shown, so a move there and back ends on the same picture, not one
colour step off. Measured in the rig (1920x1080, 2026-12-02): a nudge of 383 baked bushes 76-107 ms a step; a delete
of 383 6 ms; a paste of 71 objects 15 ms; the whole of mission 2 baked (541 objects) in 123 ms and made live in 39 ms,
back to the identical picture; 396 baked bushes run the level at 60 fps. At 1024x768 the row and both hints fit whole
(a hint longer than about 165 letters is cut at the view's edge).

**Baked shadows and the objects in them** (a proposal of 2026-12-03, not done). What a bake shades: the ground's
picture only - the ground, its painted textures, the gravel bed's band, and in play the decals the engine paints
into it. What it does not: anything drawn as an object over the ground - a plant or stone beside the baked one, a
building, a unit, a train, and the flat objects some maps lay over the picture (a player's floating islands of
2026-12-03 stand on clouds that are objects: their islands' baked shade never reaches the clouds, while live
shadows, one shade or not, darken them). A baked object casts no live shadow, so nothing above the ground gets its
shade. Ways to keep the one even shade without losing it on objects:
- the bake left to the original, the baked objects live again under LocoFix: at a level's load (editor and play)
  the baked shade is divided back out of the picture from the marks - exact, the editor does it already for its
  own picture (mission 2's 541 objects in 39 ms) - and the marked objects draw their volumes every frame into the
  one-shade mask of fix 110, whatever the setting: one shade among them, on the ground and on objects alike.
  Saved maps keep their marks and picture and need nothing; their ground looks as now and their objects gain the
  shade. The cost is the one-shade mask's: on the rig, l02 at 1920 x 1080, the rest of the scene (where the
  shadows are) 4.9-5.3 ms a frame with SHARED SHADOWS against 4.1-5.2 ms without, 60 fps either way; a map
  of only baked objects pays just their strips. Without LocoFix nothing changes;
- the ground marked in the frame (a stencil bit set where the ground is drawn) and the baked volumes drawn live
  only where it is not set: dgVoodoo offers a z-buffer with stencil (Z32 S8 in the formats the game's `error.log`
  lists), but the game takes the 16-bit one, so it would have to be made to take that, and every ground draw
  hooked;
- the bake as a layer of its own compared by depth per pixel: the z-buffer read in a pixel stage, which Direct3D 7
  cannot do - a matter for the drawing on the graphics card planned for v0.2.15.
The first is the one that fits today's engine; it changes what a bake means under LocoFix (the shadows are drawn,
not painted), so it waits for the maintainer's word.

The objects themselves in the ground's picture (#17) are the engine's own way with the decals:
`GroundVid_BakeObject` (0x453420) has `SpriteVid_DrawIntoTile` (0x4520f0) draw the object's frame into every tile it
overlaps - the colour texture and the D16 height texture both (it locks the two), with the object's depth - and the
object goes. The editor could do the same for any sprite (and keep it in its picture): what is baked is no longer an
object (not selected, moved or deleted any more - only painted over), nothing of it is lost in the original game (it
is the picture), and the frame has fewer objects to draw. Whether a train still passes behind a baked rock depends on
that depth: a picture with a depth per pixel (imageFlags 2, 1 and 8, as a building's) writes its own heights, one
without writes one depth for the whole sprite - to be measured before it is offered.
