# Editor mode: the mode, menu, saving, starting

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## Editor mode

The authors edited their maps with a separate program (`MapEdit.exe`, not shipped; `export.lgc`
mentions it at `SetGamma` 140, `CURSOR_DELETE` and `ACT_UNDO_REMOVE`/`INSERT` 132/133), and the
game exe kept the engine's side of it: the editor mode, World flags 0x1, which `World_Construct`
copies from bit 0 of `g_settings`+0x220 (0x47b410) - 0 in the exe, and nothing sets it. LocoFix
sets it with `--editor` (`src/LocoFix/editor.cpp`): `Locoland.exe --editor --test-map
maps\l01\l01.map` in the game folder opens a map that way (`edit_map.cmd [map]` of a
`build.py --dev` build too, the sandbox by default), and `--editor` alone starts with the intro and the main menu, where
a mission picked on the strategic map opens in the editor. In the game, "EDYTOR MAP" on the
custom maps page of the menu starts it (see "Starting it and going back" below). The switch is taken out of the
process command line before `WinMain` passes it on (`World_Construct` would open a command line
without ".cfg" in it as the map). The mode is fixed for the run: decals are converted while
`objects.res` loads.

What the mode changes in the engine:

| Where | Effect |
|---|---|
| `World_Construct` 0x41a658 | the window class gets the menu `AppMenu`: File (Load, Save, About, Exit) and Options |
| `Vid_Read` 0x44e35d | decals (spriteClass 8, 61 VIDs: grass, bushes, flowers, reeds, stones, paving, the gravel bed of the tracks, road posts, wreckage) are loaded as class 0, ordinary objects drawn as sprites - so they can be moved and are saved with the map. Outside editor mode a decal is painted into the ground (`GroundVid_BakeObject`) and removed as it is created |
| `Object_Construct` 0x445b0b | no `World_SetGroundZ` for VIDs with flag 8 - seven decals: the gun and unit wreckage 96 / 98, the curb stones 817 / 853, the desert fence 849, the road posts 869 / 871 (outside editor mode the cells under them go up to their top, z + sizeZ): the ground is not raised under them, GRID stays as the map file has it |
| `Level_Load`, `World_CreateObject` | no `ANI_BIRTH` handlers of the loaded objects, no BIRTH script of new ones |
| `Minimap_Draw` | the terrain objects are drawn on the minimap too |
| `Graphics_Construct` | Graphics flag 0x400: in full screen the frame is presented with Blt like in a window, not flipped, so a menu bar would stay visible (no effect in a window; the editor has no window menu, "No window menu" below) |

The other bits of the same byte: 1 is VSYNC, 2 shows the technical boxes of the launcher
(Full-Screen, "Do'nt show this dialog at startup", Triple video buffer, Use Palette, Low detail,
Save demo, Sound High Quality - `Launcher_DialogProc` hides them otherwise), set from the .cfg's
`StartDialogIsFull` (`World_Construct`); they are developer options, not part of the editor, and
LocoFix leaves them alone.

**The level is held.** The rest of the game runs as usual in that mode - the mission script
(its `main` brings reinforcements, sets the weather, opens the interface), the AI, the trains,
the red semaphores taking their first command - and a save would write that running state
(tried: 139 puffs of steam and smoke, the reinforcement trains and the semaphores without their
command in the saved sandbox). So LocoFix holds every map in the current format (with `GRPH` -
the logo and the menu maps run as usual) as soon as it is loaded: paused as script `Pause(1)`
does (`World_Pause`, no object updates) and with the script events off (World flags 0x20000,
not even `main` runs). The map shows as authored, without the interface; the camera moves with
the screen edge, the arrow keys (the scroll type the script would set is set) and the middle
mouse button. Options > Run the level runs it from a copy written for the run and holds it again (below).

**The menu.** The exe's window procedure handles only Exit (40004) and the screenshot key
(Shift+F9, 40023); Load, Save and About lost their handlers (comdlg32 is not even imported) and
Options (0xFFFF) never had a popup. In editor mode LocoFix handles them in a window procedure in
front of the game's:

- File > Load... (Alt+F3): a Windows open dialog in `maps\` with no name proposed (a map of the
  scratch folders `maps\_new*\` and `maps\_run\` (`_run2` ...) is refused with "This is the editor's scratch
  folder - choose a map in another folder.", `ScratchFolder`); the map is
  then loaded the way script `Load()` does it (`World.nextLevelFile` and flags 0x40, loaded by
  `Game_Step`) and held,
- File > Save... (Alt+F2): a save dialog, then `Level_Save` with the name as a String of the
  game's heap (a new folder of the name is made), then the map's mission: its script, texts and
  its line on the custom maps page ("Mission settings and push lines" below); the status line says
  "saved as ...". A map of the player's own (`maps\<name>\<name>.map`) saved under another name
  moves there and its old folder is deleted ("Saving" below),
- Ctrl+S: the same save into the map's own file without the dialog - the file it was loaded from or
  last saved as -, and with the dialog when it has none: a campaign map, a map of the release or the
  editor's new map; a Yes to "Save the changes?" saves the same way. The maps of the release,
  SANDBOX (`maps\custom_maps\SANDBOX\`) and the template, are written again by every Setup update (the template's folder hidden as well - Setup and build.py mark it, `HIDDEN_MAPS`, so Explorer and File > Load do not list it, and File > Load chosen on it gives a new empty map as the menu does: its own ground is mission 1's picture and nobody needs to see it), so edits
  saved into them were lost (a user's track added to POLIGON went with the next update): the editor
  treats them as the campaign's maps (`release_map`, part of `game_folder_map`) - the save dialog
  opens in `maps\` with the first free `poligon<n>.map` (POLIGON) or `map<n>.map` and says why in
  its title and the status line ("POLIGON is a map of the release - save it under a name of its
  own, an update would overwrite it"), a release map chosen in it is not saved over (the same text
  in a box), Run the level runs them from a copy (below) and an unchanged one from its own file, and
  Map size, Export and Import leave them alone.
  Checked in the game (Polish and English): POLIGON painted, Ctrl+R refused, Ctrl+S opening the
  dialog titled with the reason and `poligon1.map`, saved as `maps\poligon1\poligon1.map` (its
  ground, script and texts; on the custom maps page), then Ctrl+S there saving without the dialog
  and Ctrl+R running it; the template loaded, Ctrl+S proposing `map1.map` with its reason,
- File > New...: a new map in its own folder, on a campaign map's terrain or a meadow (below),
- File > Map size...: the map's size (below),
- File > Mission settings...: the mission's settings and texts in a window of eight pages (editor-mission.md),
- Rename or delete (the Menu panel's RENAME OR DELETE, id 40018): the map's folder renamed (the old one
  deleted), or the map deleted to the Recycle Bin ("Rename or delete" in the data section),
- File > Play the map: the game starts again in normal mode at the current map's briefing (the one
  last loaded or saved), as a player starts it from the custom maps page, to play what was edited,
  and comes back to the editor when the map is left for the main menu; File > Back to the menu: the same to the main menu (both below),
- File > About (Alt+F10) and File > Exit (Alt+F4); with edits not saved, Load, Play, Back, Exit
  and closing the window ask whether to save them first,
- Edit: Undo (Ctrl+Z), Redo (Ctrl+Y), Delete (Del), Turn right (R), Turn left (E), Next army
  (K; A until 2026-12-10, when A became the activity as in the game), Semaphore red/green (T) - the commands of "Editing objects" below (ids 40030-40036),
- Options > Run the level (a check item; LocoFix's own, id 40010).

The menu of the exe says F3, F2 and F1, but its accelerators (`AppAccel`, loaded in every mode)
are Alt+F3, Alt+F2 and Alt+F10 - the plain function keys are the factory build list - so LocoFix
shows those. A dialog runs with the game in GDI mode (`Graphics_EnterGdiMode`, as the menu loop:
drawing stops, `FlipToGDISurface` in full screen) and the Windows cursor shown (the game hides
it for its own; it is also shown over the menu bar and the frame), the game's current
directory is kept, and the menu commands wait while a dialog is open; the sound is fed meanwhile
(`editor_feed_sound`: the game loop's own per-frame update, `SoundBuffer_Process(g_sound)` 0x444950 -
the stream's feed, its restart at the end, the fades -, called every 30 ms from a timer of the thread,
whose `WM_TIMER` every modal loop dispatches; `DialogScope`, `ui_message_box`, the menu loop and
`level_save.cpp`'s boxes turn it on and off; before, a dialog left the DirectSound buffer with nothing
new in it, looping its last fragment - with the music player on, Mission settings opened to a stutter;
the count fed and the stream's state go to `LocoFix.log` when the loop ends). When a dialog or a question
closes, the mouse buttons are let go in the game's mouse state (`~DialogScope`: World +0x230's held bits 0x20 and
0x40); the release of the click that opened it went to the dialog, so the game had the button down until the next
click, which it took as no click - until 473 the first click on a map after NO in the main menu's "start the game
again?" did nothing. Paths inside the game
folder are passed as the game writes them (`maps\...`). Outside editor mode the accelerators do
nothing, as before.

**Saving.** `Level_Save` writes the level as it is in memory: OBJ copied from the map file it
was loaded from (the level's own VIDs: the ground), GRPH, HEAD with the current camera, GRID,
SPR and SPRD of every object (its id is its address in this session; turrets, smoke and other
objects linked to a parent are left to the parent, menu objects are skipped), PLAY and GROU.
LocoFix makes it safe (`level_save.cpp`, `BUGS.md` F16-F20): the file is written as
`<target>.saving` and replaces the target only when that worked, so the loaded map is never
renamed or truncated and a failed save keeps the old file. Checked: the sandbox and mission 1
(212 objects, 69 of them decals) saved in editor mode, the saved sandbox loaded and saved over
itself, also under another spelling of its name, and to a new name - every object comes back
with its place, direction, army, commands and unit state, GRID, GROU and the OBJ record are
the same and the files have the size of the originals; HEAD differs only in the camera (the
view at the save) and the time (0). The saved sandbox plays from `--test-map` like the
original. Outside editor mode a save loses the decals and holds the raised GRID and the
running state (`BUGS.md`, Quirks).

The editor's save (`save_map`, `write_map_files` in `editor.cpp`) writes a map and its ground image
as one pair: the painted picture first - the step that needs memory - as `<image>.saving`, a 256 x 256
tile at a time (`ground_write`, `write_ground_vid` in `editor_newmap.cpp`), then the level as
`<map>.saving` (Level_Save as above, so it is written as `<map>.saving.saving` and renamed), the
picture it is to point at set in it (the painted one, or another map's picture taken along as a copy
of its own), and only then both are put in place (`replace_map_files`: the old image goes aside as
`<image>.old`, the new one and the map take their names, the old one is deleted; when a step fails
the steps before it are undone). The edits are marked saved after that. Any failure - out of
memory, a disk full, a file in use - leaves the old map with its old picture and no temporary
file. Before, the `.map` was written first, the edits marked saved, and the picture written after
it from about seven whole copies in memory: on a big painted map that ran out of memory, the C++
exception ended the game, and the map was left pointing at its old picture - the painting was lost
with the session. Out of memory now is caught: the save says so in a box (`MsgSaveNoMemory`; Run the
level's copy `RunNoMemory`), and when the undo history has steps - they hold the strokes'
rectangles - it offers to clear them and try again (`SaveDropHistory`). A file that cannot be written or put in place
(in use, read-only, a disk full) is said in a box too (`SaveNotWritten`); before, a picture that
could not be written was only logged. Run the level writes its
copy (`maps\_run\`) the same way; the copy points at the picture of the level held, which stays while the copy
runs, and takes it along only when it lies in another scratch folder than the current map's: the new map's
`maps\_new\` after its first save - the level held is still the new map, but the editor's map is the saved one, so
`maps\_new\` goes as the copy loads (`leave_map`), and the copy ran and came back on a black ground, from which a
save (after its question) wrote the map without any ground (a player's report, "Broken terrain", changes.md 456;
the folder made by hand for the map in that report played no part). A picture of a scratch folder that cannot be
taken along (its `.saving` file not written: read-only, a disk full) stops the save with `SaveNotWritten`; before,
the map was saved pointing into the scratch folder and lost its ground at its next load, when that folder had gone.
A map the editor opens that has no ground record (such a save), or whose record names a picture that is not there,
while its own `<name>.vid` of the map's size (HEAD) lies beside it, points at that picture again before the engine
reads it (`recover_map_ground` from the `Level_Load` wrapper's `editor_ground_recover`; the record copied from
`maps\l01\l01.map` as File > New takes it, the map file replaced through `<map>.saving`), said in the status line
(`MsgGroundBack`). It is the one place where the editor writes a map maker's file merely because it was opened, so the
file as it was is kept beside it first, once - `<map>.before-ground`, never written over when it is there already
(the first broken state stays), named in the status line (`MsgGroundKept`) and the log; when it cannot be written the
map is left as it is. A wrong repair is taken back by hand: the kept file renamed to `<name>.map`. A second open finds
the ground there and does nothing. A player who only plays such a map (the custom maps page, a campaign) is not
helped: the repair runs in the editor only, so the map plays on a black ground until someone opens it there; a picture of another size is left, and said (`MsgGroundNotBack`). Such a save leaves out the ground
object as well (its SPR entry and SPRD record; checked on a map saved so by the code before this fix): it is put back
first, in the middle of the map, as File > New makes it, under an id no other object has. Not while the level runs, nor a scratch folder's map. Before, such a
map stayed black, REPAIR MAP said "no ground object", and only re-pointing it by hand helped. File > Map size writes the resized map and its new picture as
`.saving` files and puts them in place the same way (`resize_map_file`). After Run the level the
level held is the copy, so a save takes OBJ from the copy's file; when that file is gone (removed
by hand, or by another game as v0.2.13-beta.1 let it - "Scratch folders of one game" below), the
map the copy was written from stands in for it (`editor_obj_source`; its OBJ is the copy's: the copy
took it from there, and a painted ground is written and pointed at by the save itself), so the save
works; before, it stopped with "The map was not saved: the map file it was loaded from is missing."
(a player's report on v0.2.13-beta.1). Any other level whose map file is gone is still not saved.

Save under a new name MOVES a map of the player's own (`save_moving` in `editor.cpp`; the maintainer's
word of 2026-12-03: "it simply has to make a new folder with the map under the new name and throw the
old one out"). Before, it was a copy: the old folder stayed, with its ground picture of tens of MB, and
nothing said so - he fixed a typo in a map's name that way twice and had three folders. A map of its
own is `maps\<name>\<name>.map` that is not a campaign map, POLIGON, the template, the new map without a
name (`maps\_new`) or Run the level's copy (`own_folder`, the same test as Rename's). Saved under
another name whose folder is not there yet, it is saved into its own folder first (as Ctrl+S, all or
nothing as above), then that folder is copied under the new name as Rename copies it
(`custom_map_rename`: every file renamed, written and read back, its paths, title and briefing header
the new name's, the high scores along, its place on the custom maps page kept, and the maps whose
ground lies in the old folder given a copy of it), the copy is opened, and once it is loaded the old
folder is deleted for good (`custom_map_delete`), the status line saying so (`MsgSavedMoved`). The copy is
opened rather than the level kept, because the level held still reads the old folder: `Level_Save`
takes OBJ from the map file the level was loaded from, and the ground's tools from its `.vid` - a log
of his showed that after a Save As and Run the level the original picture was the OLD folder's again.
Deleting the old folder under a level that still refers to it would have broken the next save. So
every reference is the new folder's before the old one goes. The load would clear the undo history
(as Rename's does); since issue 509 the move keeps what the editor holds over it as Run the level does:
before the load the view, the zoom, the selection and the tool are remembered (`edit_remember_selection`)
and the history is taken over, not copied (`edit_keep_history(true)`: moved into the kept lists, so it is
not in memory twice; out of memory, it is dropped and the log says so), and when the moved map is held
(`editor_level_loaded`, `g_move_back`) all of it comes back (`edit_restore_history`, matching the objects
in order and by place, then `edit_restore_selection`). The log says the address space used and the
largest free block at both ends and the milliseconds from the load asked to the map held. A key or a
click between the load asked and the level changed (the engine changes it at its next frame) is not
taken - it would act on the level that goes away - and the log counts them: only what starts something (a press, a
double click, the wheel, a typed character); every release goes through as before, so no key or button stays held for
the engine on the new level (`editor_wndproc`; this covers Load and New too); during the load itself the
engine reads no messages, so what is pressed then comes after it, on the moved map. Run the level
remembers only the first selected object, and so does the move. Everything else stays a plain save, as before: a map of the game (it
makes the player's copy and the source stays), the same name (also in other capitals - the folder
keeps its spelling), and a name whose folder is there already (the dialog asked to overwrite that
map; the old folder then stays too - left open, as deleting another map's folder there was not asked
for). When the copy fails the old folder stays, with the edits saved into it, and the editor says what
failed (a box, the status line). When the old folder cannot be deleted completely (a file of it in
use), the new map is whole and open, and the editor says which files are left and where (`RemoveLeft`).
The test step `S<file>` of `test_game.ps1` goes the same way as File > Save. Checked in the test rig
(2026-12-03): POLIGON saved as `movea` - a copy with its own ground picture, `maps\sandbox` unchanged
byte for byte; `movea` saved as `movea` - nothing moved; `movea` (with a `hiscores.txt`) saved as
`Moved Map` - every file under the new name (the high scores along, no old path left in its script),
`maps\movea` gone and not in the Recycle Bin, the map open, the ground's tools reading
`maps\Moved Map\Moved Map.vid`, Run the level and back ("the original picture is maps\Moved Map\Moved
Map.vid's again"), a second save; `moveb`, whose ground was `maps\movea\movea.vid`, kept it as its own
`moveb.vid`; a map saved under a new name while a file of its folder was held open - the new map whole
and open, the old folder left with that one file and the status line saying so; Rename still the
same (the old folder deleted), Delete still to the Recycle Bin.

**Starting it and going back** (`src/LocoFix/restart.cpp`). The mode is fixed for a run, so the
menu starts the editor by starting the game again: "EDYTOR MAP" on the custom maps page calls
`StartEditor()` (`game/maps/menu.lgc.patch`), which calls `StartEditorMode("maps\\template\\
template.map")` - a script function of LocoFix's, declared there as `extern
StartEditorMode(string map) 200;` (200 is free in `export.lgc`; `Script_CallExtern` is hooked
for it and pops the name, pushing nothing). The game starts `Locoland.exe --editor --test-map
<map> --no-launcher --after <pid>` and closes itself (`WM_CLOSE`, a normal exit that saves its
settings and the window position). `--after` makes the new game wait (at most 30 s) for the old
one to end before anything else; `--no-launcher` skips the launcher, whose settings the game has
already read from the registry by then (the cfg's `StartDialog=0` would do the same) - so the
editor opens without a click. File > Play the map and Back to the menu start the game the same
way without `--editor`, with the current map or none (the intro is off, so the main menu comes
up). Play the map adds `--return-editor`: when the played map is left for the main menu (the end
screen of a win or a loss, or "exit to the main menu" of the Esc menu - the next level loaded is
`maps\menu.map`), the game starts again in editor mode on that map (`restart_level_loading`,
from the `Level_Load` wrapper of `frame_limit.cpp`); the Esc menu's restart of the map does not
count. Since 2026-12-01 (GitHub issue #23 point 6: "Play map should start with the briefing menu before actually
playing the map - this allows to check anything written in the briefing fits correctly") Play the map starts the
game on `maps\menu.map` with `--return-editor --briefing <map>` (`restart.cpp`): the menu asks LocoFix
`EditorBriefing()` (extern 210, `menu.lgc.patch`) at its start - once, so a later visit of the menu does not open it
again - and with a player chosen it opens that map's briefing as the custom maps page does (`active_map` from
`EditorBriefing(1)`, the map's file - a campaign's map lies at `maps\custom_story\<campaign>\<map>\`, not at
`maps\<folder>\<folder>.map`; `brief_list`, `CustomMapTitle(folder)`, extern 211, `SetMenuBriefState(-1)`): the title, the briefing's pages and
the start button, whose Load plays the map; its back arrow leads to the custom maps page as there. The way back to
the editor is then the menu loading after a map was played (the menu loaded first does not count); with no player
yet the menu asks for one first, as at any start, and the briefing is not opened. Run the level (Ctrl+R) stays the
quick test without the briefing (checked in the rig with a player in the Players key: a new map, Play the map ->
the menu on its briefing, PLAYTEST and its text, START -> the map played -> Esc, BACK TO THE EDITOR -> the editor
on the map; with no player the menu asked for one first; and through the end of a mission: a map of our locomotive
under an enemy fort - the briefing, the play, the loss page, Enter, the menu loaded and the editor back on the map - and
of our fort over an enemy locomotive - the win page and the editor back the same way). In editor mode already, `StartEditorMode` just loads the map. Without LocoFix the extern
is unknown ("Unknown extern" in the log) and the entry does nothing. Checked through the menu
(player screen, the arrow to the custom page, a click on "EDYTOR MAP" -> the template map held
in the editor; File > Back to the menu -> the main menu) and from a script (a mission calling
`StartEditorMode` -> the editor on the sandbox; edits, File > Save, File > Play the map -> the
saved map playing with its interface).
None of these games passes through the main menu, and the main menu's script is the only place
that sets the player's sound and music volumes (the Players key's `sound` and `music`, `BUGS.md`
F33): the editor, its Run the level and every map loaded in it, a map played from it and the editor
after the way back played at full volume until the player touched a volume on the settings page (two
players' reports on v0.2.13-beta.2). LocoFix now sets both the menu's way before the first level of
any game loads (`sound_volumes.cpp`); `LocoFix.log` says the engine's volumes before every level
load ("sound volumes at the load of ..."). Checked in the test rig with sound 11 and music 20 saved (the
engine's 37 and 68), old and new LocoFix: the editor on the template, Run the level and back, mission 1
loaded, Ctrl+R and back - old 100 and the music "not set" (100) at every load, new 37 and 68; Play the map
of mission 1 and, in the played game, the Esc menu's BACK TO THE EDITOR - the played game and the editor
after it old 100, new 37 and 68; mission 1 started from the main menu - 37 and 68 with both.

**Back to the editor** (`restart.cpp`, `game/maps/script/menutact.lgc.patch`). A map played from
the editor (Play the map: `--return-editor`) also has a way straight back: the Esc menu's exit page
(ABORT GAME, `SetMenuState(5)`) gets a row like the custom maps page's - the lamp VID 472 and BACK TO
THE EDITOR (`[strings]` `MenuBackToEditor`: WROC DO EDYTORA, ZURUCK ZUM EDITOR ...) - under the
question, next to YES, EXIT TO MAIN MENU; a click on the row (the lamp or the text, tested by the
screen point on the click's frame, as the custom page does) starts the game again in editor mode on
the map. Since v0.2.13 the menu's first page - the one Esc opens, with the map's title, its briefing
and CONTINUE GAME - has the row too, so the way back is one click from Esc; the click does what the exit
page's does. It stands outside the screen, on the panel's frame: the riveted brass strip under the button
bar, centred between the bottom-left hand-wheel and the pipes on the right (the maintainer's choice of
2026-12-06; `EDITOR_ROW_UNDER_X` -58 and `_Y` 169 from the page's middle, the lamp 8 px left of the row's
start, the text's width taken as 8 px a letter, so the row is centred in every language). The green menu font
alone was hard to read on the brass, so the text has a dark outline: the same text four times one pixel left,
right, up and down in the menu font's dark copy (VID 1203, `tools/patch_data.py` `SHADOW_FONTS`), a z below it.
The longest text, Hungarian VISSZA A SZERKESZTOBE (21 letters, 192 px with the lamp), fits the strip (about
258 px) with room on both sides; none was shortened. The bar itself is as before (CONTINUE GAME, the page
buttons), and the text box keeps all its 14 lines. Until then (v0.2.13 - 2026-12-06) the row stood on the
text box's last line at its right, just over the bar, which the text left to it (13 lines a page, below), and it
looked squeezed against the briefing's last line. The engine does not wrap or cut a text (`Text_Draw`, 0x40c660:
a line end goes one line down), so a page file of 14 lines filled the box and its last line ran under the row
(the maintainer's test of 2026-12-02: Shen-Ka-Doo's one page of 14 lines, its "GLORY!" beside the row), and a
longer one ran on over the bar. Now LocoFix gives the menus the pages as the screen shows them
(`briefing_pages.cpp`, three script functions free in `export.lgc`: `BriefingPages(list, lines) 215` - 212 until
v0.2.14-beta.4, the engine's `TrainProperty` (engine.md "LocoFix's own script functions") -,
`BriefingPageFile(list, page, lines) 213` and `BriefingPageText(list, page, lines) 214`): a page file that
fits is one page, printed from its file as before; a longer one goes on to the next page, as the game's
briefings are cut into files, its pieces printed as texts (`PrintText` of the lines). A page holds 14 lines,
with the row too since it went under the bar (13 with it until 2026-12-06) - the custom maps page's briefing
too (`game/maps/menu.lgc.patch`), and a campaign mission played from the menu, whose pages fit, is printed as
it was. Checked in the rig (2026-12-06, the notes' editor-back-bar sheets): Run the level of Shen-Ka-Doo in
all six languages at 1024 x 768 and in English and Hungarian at 1366 x 768, 1920 x 1080 and 2560 x 1440 -
its 14 lines on one page and the row on the frame; POLIGON in English and Polish - the row there on both
pages, the next page's button and a click on the row (the editor held the level again); CONTINUE GAME; Play
the map of a saved POLIGON copy - the row, and a click back to the editor on the map; mission 1 and POLIGON
loaded without the editor - no row. Until 2026-12-02 the row had
three places (under a page of at most 10 lines, beside a title that left room, else at the bottom). Seen in
the rig: Run the level of Shen-Ka-Doo in English at 1024 x 768 - 13 lines, the row alone on the last line,
the next page's button in the bar (with the row 2 pixels higher than now, where the lamp's glow touched the
13th line); the rest is checked on the combined build. The
places are from the page's middle, so the row moves and scales with the 1024 x 768 menu at
every resolution and interface size; the click is tested on the row's own box (the lamp and the text's
length). The keys of the menu are as they were (Enter and Space continue the game). Checked in Polish
and English at 1024 x 768 and 1920 x 1080 (interface size 2): Run the level of the template (the row
under its one line), mission 5 (13 lines, beside SZTORM), mission 16 (a long title, at the bottom) and
mission 6 (10 lines, under them) - a click on the row held the level again, and the exit page's row and
going from it back to the first page as before; Play the map of a saved map - the row on both pages and a
click back to the editor on the map; mission 5 and POLIGON played without the editor - no row on either
page. The script asks LocoFix two new externs (free in `export.lgc`, handled by the hook of
`Script_CallExtern`): `PlayedFromEditor() 202` (1 in such a map, so a mission played from the menu
shows no row) and `BackToEditor() 203`. Tried first the way back as it was - a map played from the
editor, won (the template's `MAP_WIN_TEST`, VICTORY, CONTINUE), lost, and left through Esc - ABORT
GAME - YES: each came back to the editor on the same map, held, nothing of the map lost (the map file
is the one played; the game writes the map's `hiscores` and `hiscores.txt` next to it, which export
leaves out). What was wrong: the way back first loads the main menu (`menu.map`; the restart starts at
its `Level_Load`) and the menu never starts, so the menu's `return` flag of the Players key, which
every custom map's `InitDefault` sets to 2 (the menu opens on the custom maps page after it) and the
menu sets back to 1 when it starts, stayed 2 - the next start of the game opened on the custom maps
page. Now the value it had before the map was played (read when the game starts with
`--return-editor`, before the map's script runs) is put back on the way to the editor, by either way.
Checked in English and Polish: the row on the exit page of a map played from the editor and not on a
mission played normally, a click on it -> the editor on the same map, `return` 1 as before; YES, EXIT
TO MAIN MENU -> the editor, `return` 1 too.

A tester's way into a running map: Run the level (Ctrl+R) runs the level inside the editor's own game,
with the game's interface, its Esc menu and its zoom with the wheel (as a mission; the editor's zoom comes back
with the editor: editor-ui.md "Zoom in the editor"). The script is compiled when a level loads, so resuming the
held level would run the script of the load - without what the panels changed since (an arrival set in
the Arrivals panel never came). So Run the level (the Menu panel's QUICK TEST, NO SAVE / TEST BEZ ZAPISU) writes the
map and loads it again running, never asking and saving nothing: the map - the player's own, a
campaign map, POLIGON or the template, the start's new map without a name - is written with its script
(its editor blocks anew; a script without them as it is), ground and texts into a hidden copy,
`maps\_run\` (marked as `maps\_new\` is, written for every run, removed when the editor leaves the map
and swept at the next start; the game's own - `_run2` ... while another game running from the same
folder has `_run`, "Scratch folders of one game" below), which runs; only a campaign map, POLIGON or the template without edits
runs from its own file, which is not written either. Until v0.2.9 a map of the player's own was written
in place, as a save writes it - the button says NO SAVE, and a quick test of an edit the player did not
want kept saved it all the same; since, its files (`.map`, `.lgc`, `.vid`, the texts) are not touched by a
run, and the high scores of a run go with the copy (its `hiscores.txt` is copied in, so the briefing's page
shows them). Checked: a map of the player's own with a stroke not saved - its `.map`, `.lgc`, `.vid` and
texts the same before and after Ctrl+R and back (v0.2.9: `.map` and `.lgc` written, "saved as" in the
log), the stroke there in the running level, "not saved" after it, and Ctrl+S then writing the map with
its own picture; l01 and the template, loaded and edited - run from the copy, their files unchanged; l01
without edits - from its own file; `maps\_run` removed every time. Back, the copy is held again
with the editor on the original map (Ctrl+S, the dialogs' names, "not saved" and the history as
before the run; a close of the game during the run asks to save, and Yes saves from the copy held
again); while a level runs, the menu's other commands are not taken. Checked in Polish and English:
POLIGON with a semaphore placed, Ctrl+R at once, the semaphore in the running level, Ctrl+R and the
Esc menu's way back - the semaphore there, "not saved", Ctrl+Z undoing it; a second run from the
copy; Ctrl+S then asking for a name; the start map and mission 1 run the same way; `maps\_run` gone
after the game is closed. File > Play the map (PLAY THE SAVED MAP /
ZAGRAJ ZAPISANA MAPE) needs the saved map for the separate game and asks to save first; in the Menu
panel the status line says what each of the two does (`TipRun`, `TipPlay`). The run
(`run_level`: `g_running` on, `editor_level_loaded` does not hold it). Back - Ctrl+R, BACK TO
THE EDITOR in the Esc menu, or any level change while it runs: ABORT GAME's menu, a won or lost
level's next map (`editor_level_redirect` in the Level_Load wrapper of `frame_limit.cpp` turns the
name into the map's, in a string of the game's heap, which the load frees) - stops the music
(`StopMusic(g_sound)`, 0x444e50, as script function 134, and the music file's name at g_sound
+0x3d8 made empty: the sound's update, every frame, starts a stopped stream again from that name, and
the victory's music, `music\mus00.ogg`, came back in the held editor a few seconds after a won run;
checked by the stream's state - its playing slot, the name - for 30 s after a won and a lost run
and after Play the map's way back, where the editor's new game has no music at all) and loads the saved map again, held: the
state of the run does not stay, the editor's bar comes back as before (the state bar's icons, VID
455, and the editor's, 939, get the menu gammas the editor gives them again), the view and
the chosen object (found again by VID and place) and the tool as they were (the tool since 2026-11-11:
`edit_reset` put Select back for the load and nothing chose the tool again - the to-do list's "after QUICK
TEST the tool returns to Select" - chosen the way a click chooses it, `choose_entry`, so the Place and Decals
tools drop the selection found again, and the palette's entries without opening the palette; checked: a
flower selected, the Factory chosen, a run and back - the Factory, and Del deleted nothing; a panel's entry, Train arrivals or Mission settings, is not a tool to go
back to), Ctrl, Shift and Alt as the keyboard has them (`keys_forget`: Ctrl of the Ctrl+R that started the run,
let go while the level was not held, stayed down for the editor's tools, so the plain wheel was the tools'
Ctrl+wheel and zoomed no more after the Esc menu's way back - editor-ui.md "Zoom in the editor"), and the undo history: before
the run the editor keeps it with every object of the level in the world's order and the rail points
its cars stand on (their places and their links' other points); after the load held again
(`edit_restore_history`) the new objects are matched by that order, VID and place (the save keeps the
order), a deleted one the history can bring back is made again and hidden (an object taken away is out
of the layer lists, so `edit_keep_history` takes those from the history's own changes; until 2026-11-10 it
walked only the lists, every change of such an object was dropped - "N changes lost" in the log - and an
undo after the run left a hole where one water had been painted over another and did not bring a
deleted object back); a car's gun (an object with an uplink) is the gun of the car it goes with, matched or
made again, never made on its own (changes.md 460: a turn round keeps its cars' guns, and a car taken away before
the run came back with its own gun and its old one made again beside it, which undo and redo then put in and out
of the map alone - a gun left where no car was), and the history's objects,
the cars' couplings and rail positions and the later units' factories point at the new ones. The
ground's picture is read again from the copy as soon as the level is held again (`edit_restore_history`),
and what the copy cannot tell is kept over the run (`ground_keep`, `ground_take_kept`): the original
picture the right button or Shift restores, the textures painted on it, whether it was painted, and the
Water tool's cells as the level had them. Before, the picture was read only when a ground tool was used
next: an undo or redo of a stroke straight after the run put its picture patch nowhere (the GRID went
back, the stroke's picture stayed - issue #9; the same for Paint and Water steps), and the copy's
picture, every stroke in it, became the original. Checked: a hill raised, Ctrl+R there and back, Ctrl+Z -
the hill's picture gone with its GRID (v0.2.9: "undo: ground height" and the hill still drawn), Ctrl+Y -
back; the same straight after a run for a Paint stroke (sand) and two Water strokes; the Paint tool with
Shift over the hill after a run - the map's flat meadow back (v0.2.9: the hill, the copy's picture).
RESTART of the same map keeps it running.

**A script that does not compile** (`src/LocoFix/script_check.cpp`, engine.md "Loading"). The engine
compiles a level's whole script as the level loads, and on almost every compile error the compiler ends
the game where it stands (`exit(1)`): a map of the editor with a slip in its `.lgc` - a `)` missing, a
name declared nowhere, `Undeclared identifier`, in a function that would run only late - closed the
game at Run the level or as Play the map's game started, the editor with it, and a run's edits not saved
were lost (a player's error logs of 2026-11-21 show it: Run the level's copy, then the map itself in the
next game, both ending at `Undeclared identifier`). Now the
editor compiles the script first - Run the level the copy it runs (after writing it), Play the map the
saved map's - with the engine's own `Script_Load` into a script machine of LocoFix's, apart from the
World's, on a thread of its own: the hook of the CRT's `exit` ends only that thread when the compiler
gives up, and the files it had open on it are closed (the hooks of `fopen` and `fclose` keep the list;
the engine's code runs on the main thread only, its CRT is the single-threaded one, and the main thread
waits for the check). A script that does not compile, or a missing one (which ran the level without its
script), is not run: the editor stays on the held map with its history and its edits, the status line
says the compiler's first error as `error.log` has it (`LOGIC 'maps\_run\_run.lgc' line 2219: 0 Missing
)`), and a message (not in a test) gives it with the 60 characters of source around it, says when the
file is Run the level's copy and of which script, and that the game's error log has it (`ScriptErrorText`,
`ScriptErrorCopy`, `ScriptMissingText`, `MsgScriptError`, `ScriptErrorTitle`). The editor's own load
compiled the script too, so such a map closed the game as it was opened (File > Load, the start on it,
the way back from Play the map): in editor mode a level loaded to be held is checked first (the hook of
`Script_Load`), and one that does not compile is held without its script (released, as with a missing
file) and the status line says why (`MsgScriptHeld`); the run's own load is not checked again. Each
check is logged (`script check: ... compiles`, `... does not compile (...) - <the error> | <the source
around it>`); a good script is compiled twice that way, once by the check and once by the load, and the
check's success adds the compiler's `LoadScript::ByteCode` line to `error.log` a second time. A crash
while the level loads is not caught by this (the engine's own filter writes `EXCEPTION!` and the game
ends). The interpreter's errors while the level runs are only logged but one, the `'pop, but not push'`
stack error, which ends the game (engine.md "Loading"); in Run the level it still does.

The mods' scripts a map joins (mods.md "A mod's script") are in these checks too: the level's
`maps\script\mods.lgc` is the mods' file while the map is checked, held and run, so a map that compiles alone but
not with a mod's script never reaches the compiler's exit - the mods' own check before the load leaves that mod's
script out for the map and says why in `logs\mods.txt`. A script larger than the compiler's 1 MB of code is refused by
these checks with the compiler's own line (engine.md "The code buffer"). At a save the status line and the SAVED box
name after each mod the map uses whether its script runs there, "(its script)", or was left out, "(its script left out
- logs\mods.txt)" (`ModScriptRuns`, `ModScriptLeftOut`).

Outside the editor nothing checked a custom map's script (issue #26 point 5): started from the main
menu's custom maps page (formats.md "The custom maps page") - or again by "restart the mission" of its
Esc menu, the way an author tries a changed script - a map whose script does not compile closed the
game. Now the `Level_Load` wrapper checks it the same way before the level loads
(`custom_maps_level_guard`, not in editor mode, for `maps\<folder>\<folder>.map` but the campaign's
`lNN`, `script` and `outro`; a missing script still runs the level without one): one that does not
compile is not loaded, the main menu is loaded instead, and the menu (`CustomMapScriptError()`, extern
209, `menu.lgc.patch`) opens on the custom maps page with the reason on the lines under the list -
`MenuScriptError` and the compiler's first error, the editor's status line's text in capitals and
shortened to fit two lines of the page (`short_error`, `menu_lines`: the file without its folder, no
`0` value - `B_UNKNOWN.LGC LINE 1468: UNDECLARED IDENTIFIER 'NOSUCHFUNCTION'`; the whole line is in
the logs); under such a message the list shows five rows instead of six (`custom_msg_long`,
`custom_rows`), so the three lines keep clear of the button bar. The map fixed, its next start loads
it; a campaign mission's load is not touched. The stack error cannot be turned back where it
happens, deep in `Script_CallFunction`: in a custom map played outside the editor the hook of `exit` (its caller's
address, 0x43d76c) starts the game again straight into the main menu (`restart_after_script_error`:
`--test-map maps\menu.map`, not through the intro, whose script sets the menu's `return` flag to 0 and
so opens the player list) - for a map played from the editor (File > Play the map) the editor on that
map, as BACK TO THE EDITOR does it - before this game ends as it did; `--script-error` hands the error
to the next game, whose menu shows `MenuScriptStopped` with `<map>.lgc: LOGIC: 'pop, but not push'
stack error` (the editor: `MsgScriptStopped` in the status line). Logged as `custom maps: the script of
... does not compile - the main menu instead`, `script check: ... stopped the interpreter`, `custom
maps: the menu says why: ...`. Checked in the test rig (d21ad00 against the new build, English, 1024 x 768)
on copies of POLIGON started from the page: a `)` missing in an extern's call (the old game froze -
`BUGS.md` F37), in a script function's call (the old one crashed), a function declared nowhere, an
`#include` of a missing file (the old one closed) - the new one back on the page with the error each
time; then the first map fixed and played, broken again and restarted from its Esc menu (back on the
page), POLIGON and mission 1 played in the same game; the stack error (the old game closed, the new
one started again on the page, then POLIGON and mission 1), and the same map played from the editor
(back in the editor, the status line saying it).

**Hints under the cursor** (`editor_edit.cpp`, "the hint under the cursor"). The status line explains
the tool; a hint is a few words beside the cursor - the keys of the tool on the map, or of the bar's
entry under the cursor (`hint_of`: `HintSelect` ... `HintRegion`, the Track tool's PAINT BED mode
`HintBed`) - in the mouse tips' font, 14 px right of and 22 below the cursor (above it over the bar,
kept inside the view), shown when the cursor has rested 350 ms (700 until 2026-11-06, which a tester
found too long) and gone with its next move - any move starts the rest anew, so none shows while the
cursor goes across a row; never while a button is held, a stroke or a drag is under way, a panel is
open or the cursor is on the rows. The strip's last two icons of its upper row, Train arrivals and
Mission settings (panels, not tools), had none - the tester's "two icons at the top right" -: now
`HintArrivals` and `HintSettings`, so every entry of the bar has one. The other buttons that are not
tools have theirs too since then: the music player's name, |<, || / > and >|
(`HintMusicName`, `...Previous`, `...Stop` / `...Play`, `...Next`) and the bar's Help and Menu buttons
(`HintHelpButton`, `HintMenuButton`; `panel_on_help` / `panel_on_menu`). The rows' buttons are their own
words and the strip's icons have their name above them at once (`draw_row_tip`), so they have none; the
Track tool's four kinds of rail, pictures as the beds beside them, had no such tip (issue #9) - now
`TipRailPlain`, `TipRailSwamp`, `TipRailDestroyed`, `TipRailSwampDestroyed` say what each is. An object's
panel (the right button) is drawn by Direct3D, which comes out over the software text of a hint drawn
after it, so the hint of the cursor resting on the object beside the panel was hidden under the panel
(issue #9, the tester's picture): the hint now takes the first side of the cursor the panel does not
cover - below right as before, below left, above right, above left (`context_rect`) - and none while the
cursor is on the panel, whose rows have their tips in the status line. Checked in Polish at 1024 x 768
(a flower's panel: the hint left of the cursor; on the panel none; the four rail tips and a bed's) and
1920 x 1080 (the panel left of the object near the view's right edge, the hint right of it).
Checked in Polish: each of the four parts of the player, the two buttons, Train arrivals and Mission
settings, the hint after a rest (the strip's empty slot, no button, has none). The Menu panel's line in the strip above its title, HINTS UNDER THE
CURSOR: ON / OFF (`PanelHintsOn` / `Off`, its tip `TipHints`), turns them off and on; `EditorHints`
(DWORD, next to `FrameLimit`, on when missing) keeps it. The panel's other setting, WHEEL: ZOOM / TOOL on its
title's line, is in editor-ui.md "The wheel the other way round". Checked in Polish and English: the Track
tool's hint after a rest, the Decals entry's above the bar, the Paint tool's at the view's right edge
pulled inside it, the Menu line turning them off - no hint after a rest then.

**The hint beside a control** (`editor_edit.cpp` "the hint beside a control", `editor_panel.cpp` "the hints beside
the windows' controls"; the maintainer's wish of 2026-11-30: "next to it, as a context hint, not in the corner of the
screen"). What a control does was said only in the status line at the view's top left; now the same words stand
beside the control too once the cursor has rested on it 350 ms, in the hint's look (the mouse tips' font) and in front
of a window (step 25, as the status line drawn over a panel at three times the size): the frame's seven sockets, the
palette's magnifier, search field, tube, list arrows, groups and army row, the pages' arrows, the help's contents
(a category: how many pages; a page: its whole title, cut in the row), every row of the Menu panel (the eleven that had
no tip got one: `TipNew` ... `TipExit`), the Arrivals and factory panels' rows and their trains' cars
(editor-mission.md "The panel's rows"), an object's panel's rows, the bar's entries (their name, key and keys - the
hint above the entry instead of under the cursor), its Help and Menu buttons and the music player. `panel_hint` gives
the window's control - its words (`panel_tip`, the rows' `PanelRows::tip_at` with the band they belong to), its box
and the sides to try in turn (r, l, b, a: a socket left first, over the frame and the map; the palette's groups left,
so the icons they show stay in sight; a row of the Arrivals or a factory panel below, a choice of a few words there -
+ CAR, [<] n [>] ... - on the side of the panel it stands at, out of the panel; the bar's entries and buttons above,
over the rows standing on the bar too; the player below); the hint takes the first side where it fits whole inside
the view, never over the control, in lines of at most 58 characters - beside a control as wide as the room there,
down to 24 (`hint_lines`) -, and none when no side has room. On
an object's panel only right or left of the panel (Direct3D draws the panel over a software text, issue #9 above).
Moving on the same control keeps it; another control, a button held, a drag or HINTS UNDER THE CURSOR: OFF
(`EditorHints`) - none. The status line keeps its words as before (at three times the size it is the one drawn over
the panel), the rows above the bar keep their names over the icons (`draw_row_tip`), and the hint of the tool on the
map stays by the cursor.

**Music while editing** (`editor_edit.cpp`, "the editor's music"). A held level plays nothing (its script
does not run, and the way back from a run stops the music, above), so the editor has a small player in the
top right corner of the view: the file's name, `|<`, `>` (`||` while it plays)
and `>|` - the files of the game's `music\` folder but the menu's (`mission_music_files`, the list of
Mission settings' drop-downs), the one under the mouse underlined and said in the status line; it stands
on the first line of the top whose status text does not reach it (`g_status_ends`), and its box is part of
`on_options`, so nothing under it is painted, picked or placed, also with a panel open. The engine's
`PlayMusicFile(g_sound, file, loop)` (0x445090, script function 136) only names the file (+0x3d8) and the
sound's update plays it and starts it again when it ends, so a file plays on until another is chosen;
`||` is `stop_music` (StopMusic and the name taken away), and the file starts from its beginning when
played again. Off by default; `EditorMusic` (DWORD) and `EditorMusicFile` (the name) next to `FrameLimit`
keep the choice, so the editor comes back silent unless it was playing. A dialog does not stop it (the
sound is fed while one is open, "The menu" above). Only the held level ticks it
(`music_tick` from the overlay): Run the level loads the map running and its script's
`PlayMusicFile(music0)` names the level's file, Play the map is a game of its own, and the way back
stops the run's music as before - then the player names its file again. Under the file's switches `-` and `+`
with ten bars between them set the game's own music volume (`music_volume_step`), exactly as the settings page of
the menus does (menu.lgc, menutact.lgc): "music" in the Players key (0-29 as a text, HKCU through
`player_registry.cpp`; a missing value is 29, one outside 0-29 is 14), a step of 3 (0 below 3, 29 above 25), and
`SetMusicVolume(v * 100 / 29)` (0x444fc0, 0 under 4), so the settings page shows the new value and the file plays
on - stopped or playing, nothing is started or stopped; a bar is lit per 3 (29 all ten). LocoFix.log: "editor
music: quieter - the music volume 29 -> 26 of 29 ...". The look (2026-12-11, the maintainer's wish: no orange
box, a frame that fits the game): two plates one under the other - the windows' search field (VID 946, the state
bar's money plate made long, brass round a green read-out) made the player's width - the picture's two ends and
its middle column repeated between, each piece drawn under the engine's software clip (`music_plate`) - and the
texts in the windows' menu font (VID 2, lit VID 7 under the mouse, as the windows' rows); without that picture, or
with it not drawn by the software, the rows' dark plate with its brass edge. The plates are as wide as the file's
name needs (a player's own music may have a long name), growing to the left with the right edge fixed, the
switches at the right; the volume's plate under it is as wide as `-`, the bars and `+` need, at the right edge,
whatever the name (the maintainer's word, 2026-12-11), and the map left of it stays the map's; a name over 28 characters is cut with "..", the whole name in the
hint under the cursor and in the status line. The FPS counter stands beside it on the left, in the same row
(`fps_counter_beside`, frame_limit.cpp: told every frame the player is drawn, so a played level has the counter
at its usual place). It always stands in the top row: a status line at the top left that would reach the FPS
counter or the player's plates wraps at a word onto the next row before them, in the same style, and the lines
under it go down by that much (`status_line`, `status_room`: the counter's and the plates' last places; the
maintainer's word of 2026-12-11) - until then the player went down a row under a long status line. The hint and the status line name the two new switches (`HintMusicQuieter`,
`TipMusicQuieter` ...). Under the player, right-aligned, stands the time of day's plate in the same look - DAY,
EVENING, NIGHT, MORNING, the held level's light (editor-ground.md "The time of day", since 2026-12-16); the status
lines wrap before it as before the player's plates. Checked in the test rig (English, FPS counter on) at 1024 x 768 and 1920 x 1080 with the
interface at x2, with mus01 and two files put into the box's game: a name of 24 characters and one of 43 (cut). With the player off, `music_tick` stops
any music that still plays in the held level ("editor music: ... was playing in the held level"): issue #26
point 3 heard a lost run's music (Loose, menuend.lgc, `PlayWAV` = `PlayMusicFile` of mus00) go on in the editor;
in the test rig both ways back - the run ending and the loss screen's CONTINUE, which leaves for the menu - stop it
already, so the guard is for any other way. Checked (Polish, English, the
files opened in `LocoFix.log` of test mode): `>` played mus01, `>|` mus02; Ctrl+R opened POLIGON's own
mus08, Ctrl+R back the player's mus02 again; `||` stopped it; turned on and the game closed, the next
start of the editor played mus02 at once.

**The map the editor starts on** (`editor.cpp`, "the map the editor starts on"; `editor_newmap.cpp`
`make_start_map`). Started on the template - `StartEditorMode("maps\\template\\template.map")` from
the menu, or `--editor --test-map maps\template\template.map` as the desktop shortcut passes
it (`test_map.cpp` asks `editor_start_map` before the first `Level_Load`) - the editor opens a new
empty map instead, at once and without a question: what File > New makes with "an empty map: Grass"
and 2048 x 1536 (the template's script and texts), a map with no name yet, titled NEW MAP (the pack's
`NewMapTitle`); the view starts at its top-left corner. The engine loads a level only from its files
(`Level_Load` reads the map, the script is compiled from its file, the ground from its image), so
the map is held in a hidden scratch folder, `maps\_new\` (`_new2` ... while an older one is still in
use), marked with `editor_new.txt`; it is never put on the custom maps page. The first save - File >
Save, Ctrl+S, a Yes to "Save the changes?" (of Load, New, Play, Back, Exit), Export, Map size - asks
for the name in the save dialog, which opens in `maps\` with the first free `mapN` offered; a name
typed straight into `maps\` becomes `maps\<name>\<name>.map` (a map already there is overwritten
only after a question), the map's own folder with its ground image (`<name>.vid`), script and texts,
and so on the custom maps page. A custom map has one name: every save of `maps\<name>\<name>.map` -
under a new name or its own - writes the title (`// title:`, the custom maps page) and the briefing's
header (`BRIEF_HEADER`) as the name in capitals (`custom_map_name_title`, `formats.md` "Map files"),
whatever they were: NEW MAP, TEMPLATE, POLIGON, the New map dialog's `mymap`, a title typed before;
Mission settings shows the two read-only (for the new map without a name too - it gets the name at its
first save). POLIGON, the template and the campaign keep their own (checked before: POLIGON and the
template saved as `pp1` / `tt1` - PP1 and TT1 in the script's title, `BRIEF_HEADER` and `custom.lst`).
A map is not saved outside the game folder ("A map is saved in the maps
folder of this game."): its script and texts are found by game paths, and not into a scratch
folder (refused as Load refuses it). The file dialogs are `IFileOpenDialog` / `IFileSaveDialog`
with `SetFolder`: the old `GetOpenFileNameW` opened in the folder it remembers for the program -
every `Locoland.exe`, another game folder's too - and not in `lpstrInitialDir`, so a save went into
another installation of the game. Run the level runs it from a copy in
`maps\_run\` (above), so the map stays unnamed, its edits not saved, and leaving it asks. The scratch
folder goes when the editor leaves the map - another map loaded, made or imported, Back to the menu,
Exit, the window closed ("the new map maps\_new left unsaved - removed" in `LocoFix.log`). Play the map
and Export ask for the name first, as a save does, so the played game never runs from the scratch
folder (the next start's sweep could remove it under that game) and a package never holds it; a marked
folder left behind (the game was ended) is removed at the next start of the editor, but the folder of
the map it opens and the folders of another game that still runs ("Scratch folders of one game"). The template stays as it was: it can be loaded, and every new map takes its script and texts
from it. Checked in the game
(in a window, `--test-map` on the template): `maps\_new\_new.map` made, hidden, nothing added to
`custom.lst`; a hill raised, a fort placed, Ctrl+S -> the Save map dialog in the game's own `maps\`
with `map1.map` offered, "edtest2" typed -> `maps\edtest2\edtest2.map` with its `.vid`, script and
texts, "edtest2 / EDTEST2" on the custom maps page, the script titled EDTEST2; a second Ctrl+S saved
without a dialog; the game closed -> `maps\_new` removed.

**Scratch folders of one game** (`editor.cpp`, "several games can run from one folder"). Two games can
run from one game folder at once (two windows of the editor, or a game started twice), and they share
`maps\`. Until v0.2.13-beta.1 the scratch folders had fixed names and every game took them as its own:
a second game's start swept the first one's `maps\_run\` away (the sweep of folders "left behind"), a
second game's Run the level wrote its own map over the copy the first one held, and its exit removed
the folder - so the first game's save after Run the level stopped with "The map was not saved: the map
file it was loaded from is missing." (a player's report on v0.2.13-beta.1, with logs of several games
started at about the same time), or, after the other game's run, would have taken that map's ground,
and its way back from a run would have loaded the other map. Now a scratch folder is one game's own: the
game keeps its mark `editor_new.txt` open, shared for reading only (no delete sharing), for as long as
the folder is its (made at the start, at a run, or a level of a marked folder loaded), and lets it go
when it removes the folder. Another game sees such a mark as held - it cannot be opened for deleting,
`ERROR_SHARING_VIOLATION` - and leaves the folder alone ("maps\_run is another game's (it runs) - left as
it is" in `LocoFix.log`); Windows closes the mark when its game ends however it ends, so a folder left by
a crash or a killed game is free again and swept as before. Run the level takes `maps\_run\_run.map`, or
`maps\_run2\_run2.map` ... while another running game has `_run` (a folder of a game that ended is cleared
and taken); the start's new map took `_new2` ... before already, when `_new` was there. The custom maps
page and the names' rule count `_run2` ... as scratch with `_run` (`formats.md` "Map files"). And a save
of the copy held again no longer depends on the copy's file ("Saving" above). Checked in the rig, two
games from one folder (a `-Job script` of the rig, in English at 1024 x 768): A made a new map
snek, ran it and came back; B started in the editor, ran its new map and closed; then A saved. With
v0.2.13-beta.1's DLL B's start removed `maps\_run` ("the run's copy maps\_run left - removed"), B ran
from a new `maps\_run` and removed it at its exit, and A's save and a run after it failed ("its VIDs come
from maps\_run\_run.map, which is not there", the message box). With the fix B's start left `maps\_run`,
B ran from `maps\_run2`, A saved snek (99292 bytes, as a save without the second game) and loaded, ran and
saved it again; both games removed their own folders at their ends. With A alone and the copy's `.map`
deleted while held: before, the same message; now "maps\_run\_run.map is gone - OBJ from
maps\snek\snek.map" and the save written, the same file as a normal save but for the objects' ids.

**A level change resets the editor** (`editor_level_loading` -> `edit_reset`, `editor_level_loaded`).
Every level that loads - File > Load, New, Import, Map size, StartEditorMode, a mission picked in the
game's menus, Run the level's return - first clears what the editor kept of the old one: the history,
the selection, a drag, a line of track or a push line under way, a stroke of the ground's tools and
its repeat timer, the picture's buffers and painted textures (`ground_reset`), the panels and their
picks (`panel_reset`, `arrivals_reset`, `factory_reset`), the trains' orders, the status line's texts
and its message, the hit boxes of the last frame and the heights' view (H); the tool goes back to
Select. The mission's settings, push lines and arrivals are read again from the new map's script
(`mission_load`), and the map Ctrl+S saves into becomes the level loaded (before, a level loaded
another way than File > Load kept the old map's path, so Ctrl+S would have saved into it). The
brushes' settings and the palette (read from `objects.res`) stay. Checked in the game: a map with
track, a hill (saved), the heights' view on and an unsaved stroke, then the sandbox loaded - the
Select tool, no heights' view, "nothing to undo" - and the map again: its saved track and hill, no
unsaved stroke, nothing to undo; the sandbox painted (unsaved), another map loaded and the sandbox
again: its picture as it was.
