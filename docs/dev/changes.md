# Changes from the original

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## Changes from the original

- Language packs with a choice in the launcher: `lang/pl`, `lang/en`, `lang/de`, `lang/hu`,
  `lang/ru` and the Czech fan translation `lang/cs` (each with the custom maps page, the map editor and its help, POLIGON's texts; the
  German, Hungarian and Russian ones are assembled once their Steam depot is downloaded). Polish: translated developer mode and completed `strings.ini` (tips
  for the unit bar, buttons, strategic map, unit names). English: the same developer mode
  texts and `strings.ini` gaps filled in, the duplicate key 251 fixed (250/251 = Water
  Dragon).
- New languages use `lang/_template` as a starting point: copy to `lang/<code>/`, edit `language.ini`,
  translate the files of `game/`, add font mapping if needed. See `docs/TRANSLATING.md`.
- The intro: the OpenLocoland logo instead of the original's movies and title. The original starts
  with a chain of movies that `maps\logo.lgc` plays with `PlayMovie` (script function 142,
  `Movie_Play` 0x412ec0: a DirectShow filter graph - `RenderFile` - in a 640x480 child window over
  the game, any key or click stops the one playing and the next starts): `video\publisher1.wmv`
  (not shipped by Steam, so the original logs a `MOVIE ... RenderFile` error at every start and goes
  on), `publisher2.wmv` (the publisher, 12 s), `developer.wmv` (the developer's logo, 10 s) and
  `intro.wmv` (the story, 80 s; all Windows Media Video 8, 640x480, with a Windows Media Audio 2
  track), then two still pictures - VID 500 (`vid\500menu.vid`, a 640x480 sprite of (8, 8, 8),
  shown for the first half of a fade) and VID 481 (`vid\logo.bmp` of the language: LOCOLAND /
  STEAMLAND on black, 640x480, 24-bit BMP converted to a sprite at load) for 6 s (`WAIT_TIME`) or
  until a key or a click, both `MenuCreate`d at the screen's centre - then a fade and the menu.
  (The Russian depot has the same movies as `.avi` files, and its `logo.lgc` plays those names.)
  `build.py` does not copy the Steam `video\` folder (`SKIPPED_DIRS`) and `game/maps/logo.lgc.patch`
  puts the movies' part of the chain under `#ifdef ORIGINAL_MOVIES` (never defined), with an `#else`
  that takes the same steps without the movies (the same `iff` blocks, each `Pause(1)`) - so the
  patch does not touch the movies' lines and fits both depots (until 0.2.2 it commented the four
  `PlayMovie` lines out, which the Russian file does not have) - and the start is the title board alone: `game/objects.override`
  points VID 481 at `vid\481logo.vid`, which `build.py` makes at install time
  (`patch_data.make_logo_board`, so nothing of it is in the repository or the payload): a sprite of
  the board's kind and size (640x480, 16-bit, no palette, one frame) with only the logo's pixels
  drawn - `tools/icon/openlocoland_logo.png` (drawn by just_Martin, used as it is) cut to its letters,
  560 px wide, the soft edge laid onto black -, the rest undrawn, so the board is the logo over the
  game's black and nothing else, with the script's own fade in, 6 s and fade out. The board sits at
  the centre of the game area at every size: the logo map is 1024x768, so LocoFix's logical screen
  (`screen_scaling.cpp`) stretches that 4:3 picture to the window's height and centres it. Measured
  on screenshots (the bounding box of the non-black pixels against the centre of the game area): a
  1024x768 window (512, 384), a 1920x1080 window (960, 540), full screen 2560x1440 (1280, 720);
  every sampled point off the logo (0, 0, 0). The game's loading hourglass goes before the fade begins
  (shots at 60 ms steps), during the board the Windows cursor is hidden (the script's `SetCursor(-1)`,
  `Cursor_Hide`) and the menu shows the game's cursor again (sampled with `GetCursorInfo` through a
  full-screen start). The Steam `vid\logo.bmp` of the root and the packs
  stays in place, unused by the game (Setup's header still reads it as its fallback). A test build
  after v0.2.0 played an 8-second WMV clip of the logo first (`video\openlocoland.wmv`,
  `make_logo_video.py`); it went: the engine's 640x480 DirectShow window is not placed with the
  logical screen (it sat at the top left of a big window), `Movie_Play` moves the cursor to the
  window's corner and the game's loading hourglass (`vid\000load.vid`, drawn at the cursor while a
  level loads) froze there, since no frame is presented while a movie plays, and the logo came twice.
  An update removes that file and the empty `video\` folder (`OBSOLETE`, `clean_up`). The outro is a
  scene in `maps\outro` and stays.
- Mission 11 (`maps\l11\l11.map`): a rail at 745,2075 laid as a ramp the wrong way up
  is laid flat (`game/maps.override/l11/objects.tsv`, `BUGS.md` F21), so the line at x 745
  goes on south there instead of ending; trains no longer go round through the fort gate.
- A fort or a mine taken back from the pirates or the neutral army changes hands whole:
  `game/maps/script/export.lgc.patch` corrects the script library's `GETSPRITE_ARMY` (the mask of
  army 2 and 3 named the wrong armies, `BUGS.md` F29, GitHub issue #10), so the capture handler
  hands the dead gun sockets over with the building and the guns rebuilt there are the new owner's,
  not the pirates'.
- Maps made in the editor: a train that another army takes - the player's locomotive coupled to the
  wagons of an enemy train whose locomotive is gone, or a repair point taking towed wagons over - loses
  the order the editor gave it (an AREA watch, hunt, guard, target, drive or patrol, the AI's post or
  patrol, the patrol of an arrival or of a factory's plan on its way): the runner of the editor's
  arrivals block logs `ORDER n task t: the train is now army a's - order dropped`, frees the AI's slot
  that held it and gives it nothing more, so the player's train does only what the player orders. It
  used to drive the player's train back to the order's place and at the order's "foes". A map gets the
  new runner when it is saved again in the editor (editor-mission.md "A captured train loses its order").
- Maps made in the editor: a train of the map with an AREA watch, a hunt or a guard and REBUILT WHEN LOST
  is built again when it is lost, as a train with a drive or a patrol always was; the runner never took
  such a train as its plan entry's first train (it looked only for an order in the state of a drive or a
  patrol), so its loss went unseen. The train built again goes back to the lost one's place and watches,
  hunts or guards from there. A map gets the new runner when it is saved again in the editor
  (editor-mission.md "Rebuilt when lost").
- Maps made in the editor: a push line's end is dragged to another point of the track (its lights go
  with it), so a factory's exit line can lead onto the other branch at a switch and its trains leave
  that way; a line that leaves a factory from its dead end or runs over a repair point's track is that
  building's own line (its capture, the factory's plan waiting for a train on its exit), unless the
  line's panel says BUILDING'S: NO. The runner takes the building's line from the editor (`push_of_x/y[]`)
  instead of guessing it from the line's shape. A map gets it when it is saved again in the editor
  (editor-mission.md "A building's line").
- The strategic map of the menu has a second page with the custom maps (every map folder of
  `maps\`, POLIGON first: "Map files") and the map editor entry (`game/maps/menu.lgc.patch`; "The custom
  maps page" above).
- `objects.res`: 24 sounds pointing to non-existent files get `wav\null.wav` (the game's
  empty sound), so the engine does not look for them and missions do not report "Invalid
  nsfx". Sounds as in the original (`tools/patch_data.py`). The patch checks the `wav`
  folder of the assembled game: a sound whose file is found there (e.g. added to
  `game/wav/`) is left unchanged.
- `vid\110.vid`, the fort cannon: the animation of a newly built cannon rising out of its
  pit (`ANI_BIRTH`, 6 frames per direction) was rendered only for directions 0-19 of 32 and
  the file ends early, so `Vid_Read` logged "noCadr for noAnimCadr and noDir" and "14/15/16
  noCadr and noAnimCadr and noDir" (animations 14-16, not directions) and dropped the
  animation: a built cannon just appeared. Directions 20-31 now reuse frames the file
  already has - the pit, the rising frames of the nearest rendered direction and the
  cannon standing in its own direction (`tools/patch_data.py`) - and every direction has
  it (direction 0 needed the LocoFix fix of `Object_Construct` below).
  Cannons placed on the map at the start never play it (no birth while a level loads).
- `vid\450side.vid`, a new image: the side tiles of the state bar for screens wider than
  1024 (LocoFix fix 23). `patch_data.make_status_bar_sides` cuts them from the bar's own
  image (`vid\450sbar.vid`, 1024 x 50) when the game is assembled: the left end with its
  seam (columns 2-107) and the right one (916-1021), each as a tile repeated outward and
  as one next to the bar, with 16 columns at every join cross-faded, so tile after tile
  and the bar run into each other without an edge. `game/objects.override` adds VID 938
  (`Statebar side`, like VID 450: screen coordinates, layer 2000, 4 directions = the 4
  tiles) for it.
- `vid\939edit.vid`, a new image: the icons of the editor's bar that the state bar's atlas
  (`vid\455icon.vid`) has no icon for (see "Editor mode"). `patch_data.make_editor_icons`
  makes them from the game's own pictures when the game is assembled, in the atlas' style -
  a 40 x 40 cell with the gold frame and the dark striped ground of an atlas cell (cut from
  one) and the object in light grey: the cursor's arrow (`vid\001curs.vid`), the middle of a
  diagonal rail (`vid\610.vid`), the same with the atlas' cross over it (a section to
  delete), the fort (`vid\162.vid`), the semaphore with its green and its red lamp
  (`vid\152.vid`, the lamp keeps its colour), a bush (`vid\135.vid`) and a horizontal rail
  under the green arrow of the atlas' exit button (a push line), as a texture image like the
  atlas (a 256 x 256 R5G6B5 texture, six cells a row). `game/objects.override` adds VID 939
  (`Editor icons`, like VID 455, one direction per icon) for it; besides those, the ground
  height brush, the money crate and the palette (a fort, a bush, a semaphore and a crate in
  four quarters), the ground's paint (a brush stroke), water (a pool of the light water's own
  picture), a region (a dashed rectangle) and Mission settings (a gear: eight teeth round a ring).
- `editor\palette.tsv` and `vid\944pal.vid`, the editor's palette ("All objects"):
  `patch_data.make_editor_palette` reads `game/editor/palette.tsv` (the 244 kinds of object the
  missions use, by group, with the army the missions give them and the `[Editor]` key of the
  name, or none for a unit named by the game's `[Units]`) and writes it to the game folder with,
  for each object, its icon's frame and - for a unit - the behave and build list of the first one
  on the missions' maps; the icons, the object's first frame of its own sprite scaled into a 40 x
  40 atlas cell, are VID 944 (`Editor palette`, `game/objects.override`, one direction per icon);
  a car of the Vehicles palette has the state bar's icon of `vid\455icon.vid` instead (its turret's
  weapon's `iconFrame`, else its own), but the explosive tank (56) - the oil tank's sprite - has the
  passenger car's icon 31 (its weapon 32; the state bar in play shows that too), so it gets its own
  sprite (`STATE_BAR_ICON_NOT_ITS_OWN`; the two had looked like one car twice). Before the objects' icons, frames
  0-10 are the Track tool's six kinds of rail and the Water tool's five kinds (`RAIL_ICON_KINDS`, `WATER_ICON_KINDS`),
  and an effect that draws nothing has a picture of what it makes (`effect_cell`; editor-ground.md "The palette's
  groups and search").
  `build.py` leaves `game/editor/` out of the plain copy.
- `vid\946search.vid` and `vid\947lens.vid`, the palette's search field and magnifier (editor-ground.md
  "The palette's window"): `patch_data.make_editor_search` makes the field from the state bar's money plate
  (`vid\469back.vid`, 122 x 25, two green read-outs): the right end of its money read-out, mirrored for the left
  end, and a clean column of it between, 252 px long; the magnifier is drawn (a lens and a handle in the
  read-outs' green on dark glass, 30 px, the size of the menu device's round socket at the window's bottom right).
  Both are sprites like the money plate, two frames - dark and lit (the read-out's green brighter, the glass
  glowing) -, VIDs 946 and 947 in `game/objects.override`, and both are among the pictures the editor's interface
  size enlarges (`INTERFACE_VIDS`).
- `Locoland.exe` = `Steam.exe` after the patches from `tools/patch_exe.py`:
  1. loads `LocoFix.dll` before WinMain (the call at 0x45952b goes through code at
     0x474830: `LoadLibraryA`, then a jump to WinMain; without the library the game starts
     without the fixes),
  2. launcher: the "Pełny ekran" box under the picture, no device list (they are all
     dgVoodoo) and no technical fields, "Anuluj"; the picture (`START_BITMAP`) gets our
     OpenLocoland wordmark over the original artwork (transparent PNG cut to its letters,
     soft black gradient behind it, written in place - the bitmap keeps its size).
- `LocoFix.dll` (`src/LocoFix`) - in-memory fixes applied on load:
  1. the launcher does not force full screen with dgVoodoo (test at 0x40d95e skipped),
  2. the window's game area equals the chosen resolution (AdjustWindowRectEx), and without
     a saved position it starts in the middle of the monitor's work area (CreateWindowExA
     at 0x41a832) - and so it does when the saved position is on no monitor: the game saves
     the window rectangle on exit, which is (-32000, -32000) for a minimised window, so
     the next start put the window out of sight; the menu bar of the editor mode is counted
     in, so the game area keeps its size there too; the frame is computed for the monitor the
     window opens on, and a window moved to a monitor of another display scale keeps its game
     area's size (`WM_DPICHANGED`, the game being DPI-aware - fix 46),
  3. picture and mouse are computed relative to the game area, not the whole window
     (6 GetWindowRect calls),
  4. more resolutions in the launcher: the built-in list (640x480, 800x600, 1024x768, in
     the settings struct `0x47b1f0`) gets 1280x720 ... 3840x2160 and the desktop
     resolution - only the modes no wider and no taller than a monitor in real pixels (fix 46),
     each monitor's own size among them, each device the first 16 of them that fit its monitor
     (fix 45), and each display device (a monitor:
     the registry's Device, 0 = the primary display driver) measured against its own monitor - its
     list, the start window's test and the saved mode's check; the game shows those the card supports. A saved mode bigger than the
     screen (another monitor, another display scale, a remote desktop) is replaced for that run
     by the largest mode of the list that fits (after `Graphics_Construct`, before the start
     window), so full screen is never bigger than the screen; the saved one stays in the
     registry unless the player chooses another in the start window (written back after
     `Graphics_Init`, which saves the mode it starts with),
  5. a map smaller than the screen sits in the middle instead of at the right and bottom
     edge (`SetPosition` hooked - while the camera is clamped, the map bounds are widened
     to the view size; for a level held in editor mode by 300 px more on every side, times the
     editor's interface size),
  6. logical screen (`screen_scaling.cpp`, see "Resolutions and widescreen"): on a map
     smaller than the window the game runs at min(window, map) and the picture is
     stretched to the window; menus made for 1024x768 (background VID 465 or 466) are
     stretched the same way; the mouse is mapped back in `WM_NCHITTEST` - only a point in the
     game area: mapped, a point over the editor's menu bar landed outside the window, the hit test
     said HTNOWHERE and File / Edit / Options never opened in a window bigger than the map,
  7. log clean-up at startup (see "Logs" above),
  8. languages (`language.cpp`): the game reads files from `lang\<code>\` of the chosen pack
     first (`CreateFileA` and `GetPrivateProfileStringA/IntA` imports replaced) - every open of
     an existing file, also one that asks for writing: script `FOpen` opens with `"r+t"`, and
     until the installer's English default showed it (English fonts, the Polish Steam copy's
     objectives) the mission texts - objectives, win and loss - came from the game folder's
     language whatever pack was chosen; files the game creates (high scores, logs) are not
     redirected and no pack holds player data (`languages.NOT_LANGUAGE_FILES`); the launcher
     gets a language list next to the full screen box, which switches the launcher labels
     (`[launcher]` in `language.ini`; the game's own Full screen and Cancel are ANSI controls,
     whose `SetWindowTextW` went through the system's code page - "??????" for Russian on a
     Polish Windows -, so their text is set with `DefWindowProcW`, kept as it is; checked in
     Russian and Czech) and is saved in the registry (`Language` next to the
     game's settings); without a saved choice the system language is used if there is a pack,
     and a saved language without a pack (a depot not downloaded) falls back to English, or
     without it to the root's language (`lang\root.txt`); the list is owner-drawn so that the
     open list can add the unofficial mark after a fan translation's name (`base=` another
     language) while the narrow closed box shows the name only,
  9. objects and shadows across the whole screen (`view_culling.cpp`): before drawing, the
     engine skips objects outside a fixed box around the screen centre (x +-1024, y +-512;
     for shadows x +-512, y +-512), so at 1920x1080 shadows ended 512 pixels left and right
     of the centre, and on screens wider than 2048 or taller than 1024 pixels whole objects
     were missing at the edges; the box now grows with the screen (the same up to 1024x768),
     and the shadows get the objects' margin at the sides (`BUGS.md` F28): a shadow no longer
     vanishes when the middle of its object passes the left edge of the screen (GitHub issue #13),
  10. camera panning with the middle mouse button (`mouse_pan.cpp`): hold it and drag the
     map, next to the arrows and the screen edge (the engine declares `SCROLL_WITH_MOUSE`
     but never implemented it). `World_UpdateScroll` puts the camera at the start
     position minus the cursor movement in logical pixels through `SetPosition`, so the
     map bounds apply; only when the script allows border or arrow scrolling, not while
     paused or in a menu,
  11. frame rate limit and counter (`frame_limit.cpp`): the game drew as many frames as it
     could (about 500-600 fps on the logo, 310-330 in the menu, 180 in a mission, a whole
     CPU core busy); now `GameWorld_Run` waits after presenting each frame until the next
     one is due (Sleep with a 1 ms timer resolution and a short spin for the last 1.5 ms).
     The launcher gets a row under the resolution: "Limit FPS" (30, 60, 75, 120, 144, 165,
     240 or ∞ = none; default 60) and "Licznik FPS", the counter, drawn on the final picture
     at the top edge left of the game speed and money boxes, so it covers no part of the
     interface. The game speed does not change: every game step advances the game clock
     by the real time since the previous one (at most 71 ms). `LocoFix.log` gets the frame
     rate of every level with the game clock against real time (the game's own "Average
     fps" in `error.log` comes out as 0 for missions),
  12. the whole birth animation of objects created facing direction 0
     (`birth_animation.cpp`): `Object_Construct` set the last frame of the start
     animation to its frame count - 1 without adding its first frame, and
     `Object_SetDirection`, which computes the range for the other directions, skips a
     direction that has not changed - so an object created facing 0 (the default of
     script `CreateSprite`), and any object of a VID with one direction, played only the
     first frame of its birth (or death) animation. One byte at 0x445a28 (`mov` -> `add`)
     makes it first frame + count - 1,
  13. `Engine_AdoptNeighbourCommand` (`adopt_command.cpp`, `BUGS.md` C1): the branch that
     takes the command and goal from the car in front read them from the car behind
     instead, and read from address 0x28 (a crash) when there was no car behind. Two
     instructions at 0x407d46 now use the car in front, like the branch before them,
  14. `Player_CanBuild` (`unit_limit.cpp`, `BUGS.md` C2): the check of the per-army unit
      limit (`VID_MAXUNITARMY`) compared the per-army count against the **total** limit
      (`VID_MAXUNIT`), so a VID with only a per-army limit could never be added to a factory
      build list. Six nops at 0x432492 leave the per-army limit in the register for the
      comparison; nothing changes in the original missions (they set no per-army limit),
  15. script `Random(max)` (`script_random.cpp`, `BUGS.md` F6): the engine evaluates
      `rand() % (max + 1)`, so `Random(-1)` divided by zero and killed the process with
      `EXCEPTION_INT_DIVIDE_BY_ZERO`. `call crt_rand` at 0x44063a is replaced by a
      trampoline that turns a zero divisor into 1 - a negative max now returns 0,
  16. script `Log(text)` (`script_log.cpp`, `BUGS.md` F7): the text went to `Log_Write` as
      the printf format, so a `%` in a logged string read stack garbage or crashed on `%s`.
      The `call Log_Write` at 0x4405fb is replaced by a trampoline that passes "%s" as
      the format and the text as its argument,
  17. the shadow point buffer leak of `VidConverter_BuildShadowPoints` (`shadow_leak.cpp`,
      `BUGS.md` F5): the failure path returned 2 without freeing the first buffer,
  18. the script value helpers rewritten natively (`script_value.cpp`, `script_value.h`,
      `world_script.cpp`, `world_script.h`): `String_ToInt` (0x43d8c0),
      `ScriptValue_BinaryOp` (0x43da60), `ScriptValue_ToString` (0x4424c0),
      `World_PopInt` (0x4429c0), `World_PopString` (0x442a20),
      `World_PopObject` (0x442a40), `World_PopVid` (0x442ae0) and `Script_PopObject`
      (0x442670) - the helpers every script extern reads its arguments with - are
      reimplemented in C++ and hooked at their entries instead of patched byte by byte.
      `a % 0` now returns 0x0FFFFFFF like `/ 0` instead of raising
      `EXCEPTION_INT_DIVIDE_BY_ZERO`, and `INT_MIN / -1` / `INT_MIN % -1` no longer
      overflow the `idiv` (`BUGS.md` F8); a text that `sscanf` does not convert gives 0
      instead of the String pointer (`String_ToInt`), the World pointer (`World_PopInt`,
      `World_PopObject`), the script machine (`Script_PopObject`) or the text of the
      caller (`World_PopVid`) it did not overwrite (`BUGS.md` F9).
      `tools\test_script_value.py` checks the C++ against the original emulated in Unicorn
      on 2000 random cases plus edge cases,
  19. test mode (only with `LOCOFIX_TEST=1`; with `LOCOFIX_QUIET=1` as well the sound and music
      stay at 0; the settings in `HKCU\SOFTWARE\Gromada\Locoland-test`, not the player's key,
      `test_registry.cpp`) - described below in "Working with the code",
  20. test map (`test_map.cpp`, only with `--test-map <map>` or `-map <map>` on the command
      line): the game loads that map in place of the first level, so the intro and the menu
      are skipped and a test starts a mission the way the menu's "Uruchom grę" does with a
      script's `Load()` (`World->levelFile` then shows whether it really loaded). The
      switch cannot be passed to the game as it is: `World_Construct` takes a non-empty
      command line as the map to start with, so the name is replaced just before
      `Level_Load`. `Level_Load` takes the name as a String by value and frees it, so the
      replacement is allocated on the game's heap (`crt_new`) and the requested one is
      freed in its place (a static buffer of the DLL there made the game's heap crash
      after loading the script once other variables moved in front of it),
  21. the mouse position with its sign (`mouse_coords.cpp`, `BUGS.md` F13):
      `Mouse_HandleMessage` split the `WM_NCHITTEST` position with `and 0xffff` / `shr 16`,
      so on a monitor left of or above the primary one, and in a minimised window (Windows
      puts it at -32000), the cursor came out 65536 px off and was clamped to the right or
      bottom edge of the view - over the HUD bar, so no unit could be selected or ordered
      and the map scrolled to that edge. `movsx` / `sar` (same length) read it signed,
  22. a second row in the factory panel (`depot_rows.cpp`): the panel shows ten units of a
      factory's build list in one row (bar objects 80-89), but the game has 14 factory units
      (the hotkeys F1-F12, `[` and `]`). After `Player_SetPanel` builds the list, a row 41 px
      above it shows units 11-20 - a strip (VID 497), icons (VID 455) with the affordability
      of the engine's own (`Player_CanBuild`), build times and hotkey labels (VID 8) - and
      `Player_HandlePanelAction` turns a click on it into the right entry (the engine would
      read another row as a queue slot) and refuses an entry over ten the factory cannot build.
      Checked on the sandbox (a factory with all 14 units): a click on the new row queues the
      eleventh unit, the first row and F12 work as before; at 1024x768 and 1920x1080 the row
      stays 41 px above the first one while the map scrolls,
  23. the state bar across the whole screen (`status_bar.cpp`): the bar's base (VID 450)
      is 1024 px wide and centred, so on a wider screen the map showed on both sides of it.
      When `Player_ShowStateBar` creates the bar, side tiles (VID 938, `vid\450side.vid`,
      above) are lined up from both ends of the base to the edges of the view on its layer
      (z 2000, under the minimap and the other parts of the bar), and
      `Player_HideStateBar`/`Player_ShowStateBar` hide and show VID 938 with the bar (the
      Esc menu, the strategic map). Without VID 938 in objects.res nothing is added.
      Checked at 1920x1080 on the sandbox: ten tiles, the plates and seams run on from the
      bar to both edges.
  24. the player data in `HKEY_CURRENT_USER` (`player_registry.cpp`, `BUGS.md` F15): the
      scripts keep the players, their progress, scores, rank, sound settings and the menu's
      `return` flag with `GetReg`/`SetReg` under `SOFTWARE\Gromada\steam\Players` in HKLM,
      and current Windows 11 refuses those writes (`ERROR_ACCESS_DENIED`) instead of
      virtualizing them, so nothing was saved. `Registry_ParsePath` (0x427340) is hooked:
      that key and the keys under it go to `HKEY_CURRENT_USER\SOFTWARE\Gromada\Locoland\Players`
      (the path is allocated with the game's `crt_new`, the old one freed with `crt_delete`).
      At the first start that key does not exist; it is created and filled with the values of
      the HKLM key and then those of the VirtualStore copy
      (`HKCU\Software\Classes\VirtualStore\MACHINE\SOFTWARE\WOW6432Node\Gromada\steam\Players`)
      over them, so the player keeps the progress; `LocoFix.log` says how many values came
      from each. Deleting the HKCU key makes the next start copy the old data again.
      Test runs of the game save there too (a test map writes the `return` flag; the missions
      are not won, so no scores),
  25. the editor mode (`editor.cpp`, only with `--editor` on the command line): the engine's
      own mode for the authors' map editor, with the File menu's commands handled, the
      loaded map held so that it is saved as authored, and its objects edited in the game
      (`editor_edit.cpp`: select, move, turn, army, delete, undo and redo, a bar in the state
      bar's look to place new ones, the Track tool laying rails by the rules of `rail_rules.h`, a
      deleted rail leaving the rail network, the Push line tool, the ground's heights, the gravel bed and
      decals in quantity; `editor_newmap.cpp`: File > New; `editor_mission.cpp`: the
      mission's settings, texts and push lines in the script's editor blocks) - see "Editor mode",
  26. safe map saving (`level_save.cpp`, `BUGS.md` F16-F20): `Level_Save` writes every map to
      `<target>.saving` and replaces the target only when that worked, so the loaded map is
      never renamed to `tmp_del!.map` (in the current directory, and left there when the
      save failed), another spelling of its name no longer truncates it before its OBJ chunk
      is copied, and a failed save keeps the old file; a level whose VIDs come from a map file
      that is gone is not saved (but the editor's Run the level copy held again, whose OBJ is
      taken from the map it was written from - "Saving" in `editor.md`); the ground the engine
      makes itself does not make it copy OBJ;
      `ResFile_CopyChunk` is rewritten to copy record by record (it appended 16 bytes of the
      next chunk to the OBJ record on every save); and HEAD gets the time 0 instead of the
      game time, so a map saved twice gives the same file,
  27. restarting the game (`restart.cpp`): script `StartEditorMode(map)` (extern 200, used by
      the menu's "EDYTOR MAP") and the editor's File > Play the map / Back to the menu start the
      game again with or without the editor mode; `--no-launcher` skips the launcher (the
      settings are in the registry already), `--after <pid>` waits for the old game to end and
      `--return-editor` (Play the map) goes back to the editor when the played map is left for
      the main menu.
  28. the mouse wheel for scripts (`menu_input.cpp`): script `GetMouseWheel()` (extern 201,
      dispatched by `restart.cpp`'s hook of `Script_CallExtern`) pushes the wheel's turn of the
      frame (Mouse+0x04, delta / 120, which `Mouse_HandleMessage` keeps but no script function
      read); the custom maps page of the menu scrolls its list with it,
  29. the editor's texts in the chosen language (`editor_text.cpp`: `[Editor]` of `strings.ini`, the
      English text when the pack has none) and its Help and Menu buttons in the bar's round
      sockets with their panels in the look of the game's menu pages (`editor_panel.cpp`, F1 the
      help, Ctrl+R runs or holds the level) - see "Editor mode",
  30. the player's options (`options.cpp`): the launcher gets a row under the frame limit with
      "Kody twórców" / "Cheat keys" and "Wszystkie misje" / "All missions" (labels `cheats`,
      `all_missions` of `[launcher]` in `language.ini`), saved as `Cheats` and `UnlockMissions`
      next to the game's settings; both off by default (see "Quick start"). The scripts read
      them at compile time from two files of `game/maps/script/`: `constants.lgc` includes
      `cheats.lgc` (nothing defined: no developer keys) and `menu.lgc` includes `unlock.lgc`
      (`option_unlock_all=0`); when an option is on, the game's `CreateFileA` of that file opens
      `cheats_on.lgc` (`#define KEYS_ENABLE 1`) or `unlock_on.lgc` (`option_unlock_all=1`)
      instead - the hook is in front of the language packs' (`language.cpp`), whose lookup gets
      the new name. A file the compiler includes must end with a declaration: one ending with a
      directive (`#define`) stops the compile with "End of file", so each holds an `int option_...`.
      `CreateLevelMenu` of `menu.lgc` does not disable the dots after the progress while
      `option_unlock_all` is set; the progress itself (`l<player>` under `Players`) is written by
      `menuend.lgc` (the win and `InstantWin`, the root's and the `lang/pl`, `lang/en` patches)
      only when the mission won is the next one in line (`defle==LEVEL`; the original's
      `defle<=LEVEL` would let a later mission won while unlocked move it forward). The launcher's
      caption shows the version (since 2026-12 only "OpenLocoland v0.2.x", setup.md "The version a
      player reads"). Checked in the game: with
      Cheats on M gives the money (300 -> 1000) and W wins mission 2, with it off neither does;
      with All missions on a test player of progress 3 sees all 20 dots playable, plays mission 10
      and wins it (W): the score `s1l9` is saved and the progress stays 3; with it off the map
      shows the progress 3 again (mission 10 cannot be clicked) and a win of mission 4 makes it 4,
  31. a faster float-to-integer conversion (`fast_ftol.cpp`): the exe turns every float into an
      integer through VC6's `_ftol` (`crt_ftol` 0x456a0c, 351 call sites - the software sprites,
      the light buffers, every coordinate), which sets the FPU's rounding to zero and back around
      a `fistp`; the two control word changes stall the FPU. With SSE3 (every x86 CPU since 2005)
      the function becomes `fisttp`, which truncates by itself: the same 64-bit result in
      edx:eax for every value (out of range and NaN give the same integer indefinite), st0
      popped as before. In a sampling profile of mission 13 at 2560x1440 `crt_ftol` was 8% of the
      main thread, after it 1.4%,
  32. no second lock for an empty layer 10 (`layer10_lock.cpp`): `Graphics_DrawScene` locks the
      back buffer and the depth buffer once for the software sprites of layers 2-4 and again, after
      the Direct3D layers 5-9, for layer 10 - which holds only the on-screen messages (VID 14) and
      is empty most of the time. Each lock of a surface the GPU drew on makes dgVoodoo wait for the
      GPU and copy the whole surface to the CPU (and back at the unlock); at 2560x1440 the locks
      were about a quarter of the main thread. With nothing in layer 10 (no object, and no member
      of the cursor chain drawn there) the block is skipped; with a message on the screen the
      original code runs. 5 locks per frame became 3,
  33. "check for updates" in the launcher (`update_check.cpp`): a row under the options with the
      button "Sprawdź aktualizacje" / "Check for updates", the box "przy starcie" / "at start"
      (`UpdateCheckAtStart`: the check runs as the launcher opens; ON by default since 2026-11-06 -
      no value in the registry is on, the player's saved choice stays, so whoever unticked it keeps
      it off; the box is saved as soon as it is clicked, not only with OK; at most once a day: not
      when `UpdateLastCheck` is today's - "update check at start: skipped - already checked today",
      the button always checks; no window, only the line, and without a connection the check at
      the start says calmly `update_offline_start` - "No connection - the check at start was
      skipped; the box beside turns it off." - instead of `update.txt`'s notice, which stays for
      the button; before, it was off so that the game asked the internet only when the player said
      so; checked with LOCOFIX_UPDATE_URL on a host that does not exist (the calm line at once),
      GitHub itself (up to date), a second start the same day (no request in the log), the box
      unticked and the launcher started again ("off (the player's choice)", no check), the test's
      release (New version and Download at start), the line in Polish and German), a link "GitHub"
      (the releases page, or the new release's; its right button opens it or copies the address)
      and a result line with a button beside it (labels `check_updates`, `check_at_start`,
      `update_*`, `open_link`, `copy_link` of `[launcher]`, filled in with %1 / %2). The check
      runs in a thread of its own: a GET of
      `https://api.github.com/repos/Dysprohol/OpenLocoland/releases/latest` with WinHTTP (a
      User-Agent "OpenLocoland/<version>", 5 s timeouts and a 5 s deadline of the dialog's own -
      WinHTTP let a host that does not answer take 8 s; an answer after it still counts), and the
      answer is read as text: `tag_name`, the release's `html_url` and of the asset whose name ends
      with `Setup.exe` its `browser_download_url`, `size` and `digest`. The tag is compared with
      `LOCOFIX_VERSION` by its numbers (a leading "v" dropped, a missing number 0): a newer tag
      shows "Jest nowa wersja ... (masz ...)" / "New version ... (you have ...)" with Download, the same
      or an older one "Masz aktualną wersję" / "You have the latest version"; a build after a tag
      (v0.1.10-17-gcef9557) counts as the tag, and "dev" has no numbers, so it shows the latest
      version without Download. Download writes the Setup into the Downloads folder
      (`FOLDERID_Downloads`) as `<name>.part` with the progress in the line and Cancel on the button,
      checks its size and SHA-256 against the release's (`bcrypt`), marks it as downloaded from the
      internet (`Zone.Identifier`, as a browser does: Windows checks it when it starts) and renames
      it; Run Setup asks first and starts it, then closes the game (the launcher's Cancel), so Setup
      can update the install. No answer, an HTTP error (404: the repository gone) or an answer
      without a release shows the notice of `update.txt` in the game folder (`game/update.txt`,
      UTF-8: a line per language pack code, `en=` for the packs without one, and `link=`, the
      address the link opens then) or, without the file, the English one built in; a later Setup or
      the player can replace the file. The date and the tag of the last answer are kept as
      `UpdateLastCheck` and shown until the next check. WinHTTP, bcrypt, shell32 and ole32 are
      delay-loaded (`build_locofix.py`): a launcher where nobody checks loads none of them. The
      controls use the TrueType Microsoft Sans Serif in the dialog font's size: the bitmap MS Sans
      Serif has only the letters of code page 1252, and a button measured its Russian label with it
      but drew it with a wider fallback, cut off. `LOCOFIX_UPDATE_URL` replaces the API's address
      (tests). `LOCOFIX_UPDATE_TEST=<file.json>` makes the check read that file instead of asking
      GitHub (an answer of the API saved, or written by hand: `tag_name`, `html_url` with
      `/releases/tag/`, an asset with `size`, `digest` "sha256:<hex>" and `browser_download_url`),
      and the Setup may then be a `file:///` address (`%20` for a space), read from the disk with
      the same checks, zone mark and Downloads folder; every step is logged ("update check: the
      test's release ...", "update download: the test's Setup ...", "update: Setup ... started, the
      game closes", "update: the link ... opened"). The flow against a real Setup: build it
      (`tools\release.py`), a game with its LocoFix.dll (`build.py --target build\game_upd --locofix
      build\release\LocoFix\LocoFix.dll`: a numbered version, which a dev build is not), copy
      Setup.exe to a name of its own ending in Setup.exe (Downloads may hold the player's
      Setup.exe), write the JSON with a higher tag, its size and SHA-256, start the game with the
      variable set, then Check, Download, Run Setup, Yes. Windows then shows its own "Open File -
      Security Warning" (unknown publisher: the file carries the internet zone mark, as a browser's
      download does) before Setup starts, and the game stays open until it is answered; Run starts
      Setup and the game closes. Checked 2026-11-06 with v0.2.2-30-g0fbebfe-dirty against a v9.9.9
      of its own Setup (24554127 bytes): New version, Download (size and SHA-256 checked), the
      question, the warning, Setup's window open with the game closed (then closed unused, the test
      file deleted), and a left click on GitHub opened the release page in the browser. Not tried:
      Cancel in the warning (ShellExecute then fails and the game should stay - "did not start").
      The check writes `UpdateLastCheck` into the game's registry key, shared with an installed
      game: put the old value back after such a test. Checked in the game with DLLs built as v0.1.9 (New version v0.1.10, Download: 37158157
      bytes and the release's SHA-256, the zone mark, Run Setup's question; Cancel halfway removed the
      part), v0.1.10 and v0.1.10-17-gcef9557 (the latest version) and dev, in all six languages;
      unreachable: a host that does not exist, a repository that does not exist (404) and an address
      that does not answer (the notice after 5.2 s), with the shipped `update.txt`, a replaced one
      (its notice, and its `link=` copied by the menu) and none (the built-in English); the box
      ticked checks as the launcher opens, a click on it saves it; since v0.2.13-beta.1 a box under
      the button, "Także wersje testowe" / "Include pre-releases" (`check_prereleases`; off by
      default: `UpdatePrereleases`, DWORD, no value is off, saved as soon as it is clicked; disabled
      while a check or a download runs, and a click puts a shown result back to the idle line, so no
      Download of the other setting stays), asks for
      `https://api.github.com/repos/Dysprohol/OpenLocoland/releases?per_page=10` instead and offers
      the release with the highest version, pre-releases included and drafts left out; a release
      marked a pre-release (or whose tag is one) is named with `update_prerelease`, "%1 (test
      version)". The versions are compared by `update_version.h` (`tools\test_release_versions.py`):
      a pre-release word after the numbers (`v0.2.13-beta.1`) makes a version older than the same
      numbers without it and newer than the version before; the commits after a tag and `-dirty` are
      left out as before; a bare commit hash, which used to read as a number when it began with a
      digit, is no version now. With the box off nothing changes for a stable install, and a player on
      a pre-release is offered the next release, never an older one. `LOCOFIX_UPDATE_TEST_LIST` gives
      a test the list's answer beside `LOCOFIX_UPDATE_TEST`'s latest. Checked 2026-11-20 on the test
      rig with DLLs built as v0.2.12, v0.2.13-beta.1 and v0.2.13-beta.1-2-gabc1234 against answers
      written by hand (the latest v0.2.12 or v0.2.13; a list holding v0.2.13-beta.1 marked a
      pre-release, or v0.2.13 over it): v0.2.12 with no value - the box unticked, "You have the latest
      version"; ticked, "New version v0.2.13-beta.1 (test version)" with Download (all six
      languages); a click on the box saved 1 and put the line back to "Last check", the button then
      offered the beta; v0.2.13-beta.1 with the box off and the latest v0.2.12 - "the latest
      version", no Download; with v0.2.13 out - offered with the box off and on, and to the build
      after the beta tag; the beta with the box on and only the beta listed - "the latest version";
      the launcher's row with the box in Polish, English and Russian looked at in its screenshots,
      and missions 1, 2 and 8 loading after its OK.
      Since 2026-12 (the maintainer's "clear updates") the button always answers in a box too, and a
      newer version is a question, "New version ... is out (you have ...). Download and install it
      now?", Yes / Later (named in the pack's language by a CBT hook); Yes downloads and starts
      Setup with `--target` at once. The check at start asks once per version (`UpdateAsked`); the
      box "Download updates automatically" (`UpdateAutoDownload`, off: `AUTO_DOWNLOAD_DEFAULT`)
      downloads it in the background instead and then asks "Version ... is downloaded. Install it
      now?". "at start" became "Check for updates at start", the three boxes stand under the button,
      each with a tooltip hint (comctl32 loaded by LocoFix: the exe does not load it), and the idle
      line names both versions ("You have ... Latest: ... (checked today)."). A question waits until
      the launcher is on the screen (a dialog shows itself only once its first messages are done; a
      saved test answer came before it). Checked 2026-12-02 in the rig with a DLL built as
      v0.2.14-beta.2 against a saved answer v0.2.14 (file:/// Setup): the question at start and
      Later (the line keeps Download, UpdateAsked written); the next start no box, "was asked about
      before"; the button asks again; the line "You have v0.2.14-beta.2. Latest: v0.2.14 (checked
      today)" and "(checked 2026-11-30)"; the automatic download (size, SHA-256, zone mark,
      Downloads) then the install question, Later leaving Run Setup; an unreachable host - no box at
      start, the calm line, the button's box with the notice; Yes - downloaded, Setup started with
      --target the game's folder, the game closed; English and Polish. The hints are registered (3
      tools) but the rig's cursor did not bring one up: not seen. End to end the same day: v0.2.12
      installed by its Setup (--silent), its LocoFix.dll swapped for this updater, a stand-in
      release whose Setup was v0.2.13's from CI; the question at start, Yes, the download, Setup's
      window on that install (Steam found through its registry), Update - "Gotowe. OpenLocoland
      v0.2.13 jest w ...", LocoFix.dll then v0.2.13. Windows' download warning did not come up in
      the sandbox,
  34. the neutrals and the pirates of an editor map (`factions.cpp`, MAP_RULES.md 6d): on a map
      whose script has `#define FACTIONS 1` (the editor writes it, read from `<map>.lgc` in the
      `Level_Load` wrapper of `frame_limit.cpp`) the army test of `Object_FindTarget` (0x449f7b ...
      0x449ff3) jumps to `may_target`, and the two `ACT_DAMAGE` calls of an explosion
      (`Object_Action` 15, 0x447e9c and 0x447eb0) first call `note_hit`: a neutral hit by an army,
      and every armed neutral that sees it, answer that army - and only it - to the end of the level,
      and that army may fire at them; the pirates may fire at the neutrals. The player's mouse takes
      the pirates as the enemy (`enemy_test` in place of the four `and eax,0xc00 / cmp eax,0x400` of
      `Player_HandleMouse` 0x431914 and 0x431a17 and `Player_HandleInput` 0x4320b9 and 0x432120: the
      attack cursor and order, no repairs at their repair point, their hidden objects not under the
      cursor, no answer to a click) and the minimap draws them black (`minimap.cpp`, the loads of the
      colour of armies 2 and 3 at 0x405bd9 and 0x405c08) - editor-mission.md "The pirates for the
      player". On any other map
      `may_target` is the engine's test and nothing is noted, so the missions play as before,
  35. the red lights for chosen armies (`red_lights.cpp`, MAP_RULES.md 5): on a map whose script has
      `#define PASS_RED_LIGHTS <mask>` (bit n: army n; the editor writes it from any train's panel - every
      army's since the fight rules, at first the neutrals' and pirates' only -, AT RED LIGHTS: DRIVES ON, kept in `AiKnobs.red_lights`, so a change is one
      step of the history) a train of such an army runs along a one-way line against its way. The
      engine tests a line in two places, both against the car's army bits: `RailDot_CanPass`'s last
      test (0x433860: the far point's pushLink against the link's backLink, ebp the engine) - ours
      gives a chosen army's train a value that never matches - and `Train_Update`'s stop of a car
      heading into a line (0x40b60e, `cmp [edx+0xc],edi / je 0x40b636`: it stops the train, sounds
      0x94, turns it round and, moving to a point, drops its command) - ours goes on as if no line
      were there. A line's push is untouched: a train running along a push_flag 1 line is pushed,
      one running against it is not (the push needs the car's link to be the line's). Per army, not
      per train: the army is the one thing every car keeps and the map saves, while a train's cars
      swap ends when it turns round and trains couple in play. Checked in play on a POLIGON copy: a
      neutral train north of the player's repair point, ordered south against its line - with the
      rule off it drove round the loop's other leg (937,864 at 5 s), with `PASS_RED_LIGHTS 4` straight
      down the repair point's line (674,1164 at 5 s); both reached the point.
      A factory's exit line keeps the engine's rule (2026-11-10): a train of a chosen army ordered to a
      point on its factory's line drove up it to the door (a copy of a reporter's map with the pirates'
      factory at 501,1500 and its line 479,1424 -> 621,1424: with `PASS_RED_LIGHTS 8` the pirate train
      stood at 503..551,1500, without it past the line's end at 644..692,1500), where it holds the
      factory's next car. Both tests follow the point the train would enter back along its line to the
      line's first point, and a line starting within 100 px of a factory (VID 102; the campaign's start
      22-79 px from theirs) is not passed - LocoFix.log: `red lights: the line from x,y is the exit of
      the factory at x,y`, once a line. With it the pirate train stops past the line's end as without
      the rule. A repair point's line, which runs through the building, stays passable.
  36. lost surfaces (`lost_surfaces.cpp`, `BUGS.md` F22, "Rendering"): a frame waits until lost
      surfaces can be restored, and a lock that fails in the middle of a frame gets a stand-in
      buffer instead of the null pointer the software sprites drew through - Alt+Tab in full screen
      no longer crashes the game,
  37. the crash log (`crash_log.cpp`): a vectored exception handler writes an exception that is a bug
      (access violation, division by zero, illegal instruction, stack overflow ...) to `LocoFix.log`
      first chance - the code, the address as module+offset, the address read or written, the
      registers and the top 24 words of the stack, each pointer into a module's code named the same
      way - at most 4 a run; it handles nothing (the engine's filter still writes "EXCEPTION!" to
      `error.log` and ends the game),
  38. the fog buffer (`fog_buffer.cpp`, `BUGS.md` F23, "Rendering"): region fog and snow on the
      ground are drawn through a scratch texture of their own, big enough for the screen (the
      smallest power of two holding a quarter of it on each side: 512x512 at 1920x1080, 1024x512
      at 2560x1440; up to 1024x1024 the engine's 256x256 grey texture as before) - a fog over the
      whole view (missions 7, 13, 18, the editor's OVER: THE WHOLE MAP) no longer crashes the game
      above 1024 pixels,
  39. a car's rear end laid on its own side (`train_fold.cpp`, `BUGS.md` F24, "How the cars
      follow"): `Engine_UpdateRear` laid the rear end of a car coupled behind a car hanging past a
      buffer stop forward along the stop's one link - turned round, under the car in front - and
      sent a rear end meant to lie beyond a point back onto the car when the rear's link led back
      toward the front (at a dead end, and for cars `Engine_PutOnRails` made on open track); only a
      result that comes out folded is corrected - the rear end laid past the dead end, or beyond the
      point on the way on - and every other one is left as it was; LocoFix.log has a "train fold:"
      line for each car it lays so,
  40. a region's fog that pulses (`region_pulse.cpp`, `BUGS.md` Quirks, "A fog that rises or
      pulses"): the engine's flag 1 of a region only lets its fog rise once after the map is loaded
      (kept as it is), so a pulse is added on flag bits the engine does not read - with flags 1 and
      0x10 the Region vtable's Draw (0x4759a0 -> `Region_Draw`) goes through a hook that sets the
      fog's top (+0x70) from the game time before the original runs, swinging between the fog's low
      and high level once in 6 s (flag 0x20: 12 s, 0x40: 3 s), and the last count (+0x74) to 0, so
      the original leaves the top alone and draws as ever; it follows the game speed, stands under
      a pause and moves in the held editor; a region without both flags is drawn exactly as before,
      and without the hook such a map shows the one rise; `LOCOFIX_REGION_LOG=1` logs the top of
      every region with flag 1,
  41. a region's fog table freed twice (`region_fog.cpp`, `BUGS.md` F25): `Region_InitFog` frees the fog
      table of a region and keeps the pointer when the new fog is none, so choosing a fog again - or
      deleting the region - freed it a second time and the game crashed a little later (the editor:
      FOG: MIST, FOG: NONE or an undo, FOG: MIST); the pointer is cleared after the original ran with
      no fog to make,
  42. the minimap (`minimap.cpp`, `BUGS.md` F26, "The minimap"): its rectangle fitted to the frame's
      opening (a row higher - a click lands one row of the minimap higher than in the original) and
      the view's highlight kept on the map - the engine's ran up to three rows onto the frame at the
      bottom - and at least 7 x 5 px, so it can be found on a huge map; the dots stay inside. The
      minimap's size can be chosen on the game's settings page (main menu and Esc menu, a row of
      ours under the page's own: `game/maps/script/optfields.lgc`, arrows VIDs 952/953): the normal
      size (the default), twice (208 x 156) or three times as big, used as far as it keeps the frame
      clear of the bar's slots; the frames are VIDs 950 and 951
      (`vid\464x2.vid`, `vid\464x3.vid`, the frame enlarged pixel by pixel by `build.py`; an edition
      whose frame it cannot enlarge gets the frame copied as it is, which LocoFix keeps at its size), the dots
      grow with them, and clicks, the right-click orders, the cursor and the mouse tip treat them
      as the minimap; a bigger frame hides more of the map's bottom right corner (until 445 the camera
      went below the map as far as the frame was high, a strip under the map). A small map's logical
      screen (mission 1: 1024 px wide) takes twice at most and is stretched as before. The choice is
      `MinimapSize` of the Players key, written by the script next to the sound settings ("1"-"3";
      absent = the normal size, so Setup writes nothing), read each time the bar is built,
  43. the version in the main menu (`menu_version.cpp`): "OpenLocoland v0.2.x" (`version_text.h`:
      `LOCOFIX_VERSION`, a build's git tail in brackets after the release, "OpenLocoland dev" for a build
      of `build.py`) in the menu's own font (VID 2,
      `fonts\font8x13.bmp`) at half its brightness, in the bottom right corner of the window - in
      the black bar beside the menu's picture on a wide screen (under it on a 5:4 one), on a 4:3
      screen in the picture's own bottom right corner, where the menu's wall has only its dark rim
      in every language - so the version can be seen in full screen too. It is drawn on the final
      picture before it is presented (`screen_scaling.cpp`, as the FPS counter), whole steps of the
      menu's stretch big (at 2160 px of height twice), only while the main menu's buttons (VID 467)
      are there and no briefing (VID 501): not in a mission or its Esc menu, not on the end screen,
      not in the editor; nothing reacts to the mouse there. While the settings page is open (its
      minimap row's arrows, VID 952, exist - in the main menu or the Esc menu) the corner shows the
      minimap's frame instead, in real pixels and where the bar will put it, at the size the game
      would use on this window (`vid\464preview1-3.bmp`, made by `build.py` from the same frame), and
      until 445 for a bigger one the line "A STRIP SHOWS UNDER THE MAP" above it (the pack's text and font);
      the version gives way meanwhile, and both follow a click and go with the page,
  44. the rain over the whole view (`rain.cpp`, `BUGS.md` F27, "The rain"): `Graphics_DrawRain` in C++,
      the same up to 1024x768; on a bigger view as many drops as the original has per 1024 x 768 px, and
      on a view higher than 768 px a drop made again starts at the top only with the chance
      (768 / height)², else anywhere in the view - the rain reaches the bottom of a big screen (it
      stopped at about 790 px, GitHub issue #13),
  45. 16 display modes at most (`mode_list.cpp`, `BUGS.md` F30): `Graphics_FilterDisplayMode` wrote
      every matching mode into a device's lists of 16 without a check, so a 17th overwrote the first
      mode's height and format (the start window's first line read "640 x 2560 x 0bpp" on a 2560 x
      1440 screen) and more would reach the device's flags; a mode that finds the list full is left
      out and named in LocoFix.log, and `resolutions.cpp` gives each device the first 16 of its list
      that fit its monitor,
  46. real pixels at any display scale (`dpi_aware.cpp`, "Graphics and dgVoodoo"): the game declares
      itself per-monitor DPI-aware when LocoFix loads, before any window; at 125 % or 150 % Windows no
      longer shrinks the screen the game measures (a 1920x1080 screen was 1536x864 / 1280x720 to it)
      nor enlarges the game's window as a picture. The start window opens unaware and looks as
      before (its picture has fixed pixels); its test of the screen size gets the real pixels,
  47. the interface's size (`interface_scale.cpp`, `status_bar.cpp`, `depot_rows.cpp`, `minimap.cpp`,
      engine.md "The interface's size"): the state bar - its base and side tiles, the slot numbers,
      icons, lines and texts, the two round buttons, the factory list and its second row, the money
      plate with the speed and money texts - and the minimap twice or three times as big, the map
      drawn as before. `Player_ShowStateBar` is ours in C++ (at the normal size the same objects at
      the same places as the engine's), the pictures are VIDs 1100-1172 made by `build.py` (the
      originals enlarged pixel by pixel, their boxes with them; an edition whose pictures cannot be
      enlarged keeps the normal size), the slot under the cursor is found with the bigger pitch and
      the camera's room below the map follows the bar's height by itself. The choice is a row of ours
      on the game's settings page (**INTERFACE SIZE**, arrows VIDs 954/955, `InterfaceScale` "1"-"3"
      of the Players key; absent = normal), offering only what the window takes (twice from 960 px of
      height and 1328 of width, three times from 1440 and 1992); applied when the bar is built (a mission's start, the way back
      from the Esc menu); a small map's logical screen (mission 1) keeps the normal size. The
      minimap's row got a first value, as the interface (`MinimapSize` "0" or absent, the default);
      a minimap bigger than the interface left a strip below the map until 445,
  48. the messages, the objectives, the mouse tip and the cursor at the interface's size
      (`interface_texts.cpp`, engine.md "The interface's size"): the message lines in the bigger fonts
      (red, yellow and green too) with their click strips and spacing times the scale, the mouse tip in
      the bigger font beside the cursor while the bar is up, and the Windows cursors loaded bigger with their
      hot spots in proportion (as many times bigger until fix 116, 1.5 and 2 times since),
  49. the settings page's preview (`menu_version.cpp`): while the page is open the bottom of the window
      shows the state bar at the interface's size the game would use there, across the window, and the
      minimap's frame at its size on it in the corner - one picture where they will stand, following a
      click on either row; it replaces the corner's minimap-only preview (`vid\barpreview.bmp`, made by
      `build.py` from the bar's own pictures),
  50. the selected-slot marker off the screen (`depot_rows.cpp`, `BUGS.md` F31): the engine hides it by moving
      it 1000 px left, which leaves it on a screen wider than about 1960 px (a white frame at x 280 on a 2560
      one) when the bar was just built; after every `Player_SetPanel` a marker under no slot goes far off
      the screen,
  51. the editor's interface size (`editor_edit.cpp`, `editor_panel.cpp`, `interface_scale.cpp`, editor-ui.md
      "The interface's size in the editor"): the editor's bar and its strip, the rows above it, the status
      lines, the music player, the hints and tips, an object's panel, the Help and Menu buttons and every panel
      twice or three times as big, the map and its marks drawn as before; a row of its own on the game's
      settings page (**EDITOR INTERFACE** under **INTERFACE SIZE**, arrows VIDs 956/957,
      `EditorInterfaceScale` "1"-"3" of the Players key; absent = normal), offering what the window takes by
      the play interface's rule; the editor's own pictures (icons, buttons, the palette's icons, the panels'
      device, pictures, lamp and buttons, fonts 3 and 7) enlarged by the build as the bar's are (VIDs
      1123-1135, 1173-1185); the cursor at the editor's size while the level is held, Run the level at the
      game's,
  52. zoom with the mouse wheel in play (`zoom.cpp`, `zoom_view.cpp`, engine.md "Zoom", working.md "Zoom
      with the wheel"): away from the player in, towards the player out, 12 % a notch (up to 3 times in, out
      until the map fills the window - nothing beyond its edges, as at the level's own zoom), with a soft glide of 220 ms and the map point under the cursor kept, no sound; the world is drawn
      at the zoom and stretched to the window - zoomed in sharp, exact big pixels at 2 and 3 -, the interface after it at the window's own pixels, so it keeps
      its size at every zoom and interface size; up to the whole view of a 3072 x 2304 map; border and arrow
      scrolling as fast on the screen at every zoom; nothing over the interface, in a menu, while paused,
      during an intro or in the editor (its own: 53); a menu keeps the zoom and looks as at zoom 1; a level change goes back
      to the level's own zoom, at which nothing of it runs. The engine stored the wheel and nothing in a
      mission read it,
  53. zoom in the map editor (`zoom.cpp`, `zoom_view.cpp`, `editor_edit.cpp`, editor-ui.md "Zoom in the
      editor"): the mouse wheel over the map through play's steps, the map point under the cursor kept, Ctrl+0
      back to 100 %, the zoom in the status line; the tools' wheel (turning, a brush's size, the ramp, the
      scatter's radius, a post's side) is Ctrl+wheel now; the map and its marks drawn at the zoom, the editor's own interface after the
      stretch at the window's pixels and its own size; picking, drags and the tools on the map as before; the
      camera's margin past the map in map pixels; Run the level at the level's own zoom and the editor's zoom
      again after it,
  54. the lights' fill (`light_fill.cpp`, engine.md "The lights"): `Graphics_DrawLight` fills a light's texture
      texel by texel (one per 4 x 4 screen pixels, up to 128 x 128) and did per texel what is the same for the
      whole light - four float-to-integer conversions of its position, eight comparisons with the view's edges -
      and a division. The loop (0x41207b-0x412314) is C++ now: the view tests once per column and once per row
      with the engine's own x87 instructions (the same rounding at any FPU precision), the position converted
      once, no division where the brightness is 0 anyway; the same texels written, the same left alone. In the
      test rig, mission 13 at 1920x1080 (35-52 lights a frame), the lights took 10.6 ms a frame against 13.2
      with the engine's loop (the two switched in one run); a held frame is the same to the pixel both ways,
  55. a texture of its own for each light (`light_textures.cpp`, engine.md "The lights"): the engine draws every
      light through one of its two scratch textures, in turn, so under dgVoodoo the next light but one locks a
      texture the GPU is still drawing, and the draw after the fill waits for the GPU and uploads it - 160 us a
      light against 1.4 us for an ordinary textured draw. The engine still fills its own texture (so it keeps
      the texels it always had, which a later light reuses where it writes nothing), then the filled rectangle
      is copied into a texture of a pool - the same size, format and grey palette - and that one is drawn with
      the same rectangle; the engine's texture is never drawn, so never uploaded. A pool texture is used once a
      frame (64 of each kind; more lights take them again from the first). In the test rig, mission 13 at
      1920x1080 (35-52 lights a frame), with 54: the lights 12.2 -> 2.2 ms a frame, `d3d` 14.1 -> 4.2 ms, the
      frame's CPU time 28.8 -> 18.7 ms (part of the wait moves to the next lock of the back buffer, which then
      waits for the GPU instead); a held frame is the same to the pixel both ways,
  56. the depth buffer's fill and the ground's heights by the CPU (`depth_blits.cpp`): the ground's tiles with
      heights (imageFlags 4 - the missions' grounds; seen on missions 1, 3, 7, 13 and 18) are put into the
      system-memory depth buffer with a DirectDraw Blt each (`Graphics_BlitToDepthBuffer`), and `Graphics_Clear`
      fills it with the empty depth 0x3ff (a depth-fill Blt) whenever the view is not all map - zoomed out to the
      whole map, a camera past an edge. Under dgVoodoo the first lock of the depth buffer after those Blts (for
      the software sprites) waits for them and copies the buffer back. The same fill and the same rectangles are
      now written by the CPU into the locked depth buffer, clipped by its clipper's rectangles as the Blt was, and
      it stays locked for the sprites as the engine's lock would leave it; anything else (a stretch, a
      rectangle outside the texture, no clip list) goes the engine's way. In the test rig, mission 13, the two
      switched in one run: at 1920x1080 the depth lock 1.69 -> 0.03 ms a frame, the ground 1.0 -> 1.6 ms (the
      copies), so about 1.1 ms less; zoomed out to the whole map (3072x2304) the lock 4.8 -> 0.1 ms, the ground
      1.0 -> 2.2 ms; missions 1, 3, 7 and 18 at 1920x1080 the lock 1.5-1.7 -> 0.03 ms. Held frames are the same
      to the pixel both ways (missions 13 at 1920x1080 and zoomed out, 1, 3, 7, 18),
  57. no layer 10 lock in a zoom view's world pass (`layer10_lock.cpp`): zoomed in or out, the world is drawn in
      one pass without the interface's objects and the interface in a second pass into an overlay of ours
      (`zoom_view.cpp`); the messages are interface objects, so in the world pass layer 10 draws nothing, but
      fix 32 saw objects in it and kept the engine's lock of the back and the depth buffer - a wait for the GPU
      and nothing else. An object the zoom's filter leaves out of the pass now counts as none. A lock in which
      nothing changes leaves the picture as it was (engine.md "Locks under dgVoodoo").
      Mission 13 zoomed out to the whole map in the test rig: that lock 5.7 -> 0 ms a frame; a held frame is
      the same to the pixel both ways,
  58. the minimap's points without a lock of the picture (`minimap.cpp`): the engine writes the rail points and
      the dots into the back buffer, locking it through the surface - the dots' lock always after the view's
      highlight (a Direct3D quad), the rail points' after the bar's drawing when no message is on the screen;
      each such lock is a wait for the GPU. The points now go into a buffer of ours (the same pixels by the
      engine's tests and its 16-bit colour), and each batch - the rail points before the highlight, the dots at
      the end - is put on the picture as dgVoodoo's unlock leaves it (engine.md "Locks under dgVoodoo"): the
      minimap's rectangle copied by the GPU through a 16-bit texture and back through a clip list of the 2 x 2
      blocks up-left of every point, then the points with a colour-keyed Blt. Round 1 tried the overlay alone and
      found 35 pixels in the view's highlight a few levels off - those blocks. A point drawn in exactly the 16-bit
      colour already under it would be no change to dgVoodoo, and here its block would get the 16-bit colour: where
      the colour under it was finer (the view's highlight), up to 4 pixels by less than one 16-bit step - not seen
      in any comparison. If a surface of ours cannot be made or a Blt fails, the batch goes the engine's way.
      Mission 13 at 1920x1080 in the test rig, switched in one run: the minimap's locks 2.0 -> 0 ms a frame,
      `other` 3.3 -> 1.8 ms; a held frame with the minimap drawn (c40054) is the same to the pixel both ways
      (screen captures, not the game's own 16-bit screenshot),
  59. the messages without a lock of the picture (`layer10_lock.cpp`): with a message line on the screen (the
      missions' objectives keep one there) `Graphics_DrawScene` locks the back buffer for layer 10 after the
      Direct3D layers 5-9 - a wait for the GPU every frame. Layer 10 holds the message lines and the scripts'
      texts: Text objects whose font is a 16-bit software sprite, written letter by letter with no blending. It
      is now drawn into memory of ours twice (filled with two different values, against the real depth buffer),
      so every pixel it draws is known exactly; only the rows the letters touched are read (the memory's writes
      are watched). The pixels go on the picture as dgVoodoo's unlock would leave them, the same way as fix 58.
      Anything else in layer 10 (another kind of object, a text that switches to another VID or reads a script
      variable when drawn, a font that is no 16-bit sprite or blends, a cursor drawn there) keeps the engine's
      lock; so does a failure of a surface or a Blt. The same exception as 58: a letter drawn in exactly the
      16-bit colour already under it, on a part Direct3D drew with finer colour after the sprites' lock, would
      leave up to 4 pixels less than one 16-bit step off - not seen in any comparison. With 57 and 58 a frame in
      play now has one lock of the back buffer, the sprites'. Mission 13 at 1920x1080 in the test rig, switched
      in one run: the back buffer's locks 7.3 -> 3.9 ms a frame (4 -> 1), `other` 3.6 -> 1.5 ms; held frames with
      the minimap drawn are the same to the pixel both ways on missions 13, 7 (fog), 1 and 3 and on mission 18
      (night) but for a white spark that moves from frame to frame even in a held level (screen captures),
  60. the messages' pixels put on from a surface of their own size (`soft_overlay.cpp`, engine.md "Locks under
      dgVoodoo"): fix 59 put the letters on the picture with a colour-keyed Blt from a system-memory surface as big
      as the screen, and dgVoodoo uploads the whole of such a surface at every Blt from it - 1.2 ms a frame at
      1920x1080 in the test rig, a wait of its own while a message line is on the screen. The pixels now go into a
      surface the size of their box (rounded up to 64 x 32; a few kept), and the Blt takes 0.02 ms; the same
      pixels, the same place. Fix 59's way of drawing and putting on is shared now (`soft_overlay.cpp`) with the
      editor's overlay (61). Mission 13 at 1920x1080 in the test rig, switched in one run (c40057): the frame's
      CPU time 17.4-18.2 -> 14.9-15.4 ms (the put 1.2 ms less, and the sprites' lock of the next frame about 1 ms
      less: it no longer waits for that upload); held frames the same to the pixel both ways,
  61. the editor's overlay without locks of the picture (`editor_edit.cpp`): its texts and software pictures - the
      bar's pieces and keys, the status lines, the rows', the panels' and the mines' texts - were drawn into the
      locked back buffer, a lock of their own after Direct3D drawing each (6 a frame on mission 13, about 5 ms in
      the test rig). Within the overlay's part of a frame such a picture is drawn twice into memory of ours, as
      fix 59 draws the messages, and put on the picture the same way at the moment the engine's code unlocked: a
      picture of its own at once, inside one of the overlay's locks at its end or before anything that unlocks the
      picture inside it (a Direct3D picture or rectangle - their unlock through the surface comes to
      `edit_soft_unlock`). Only SpriteVid_Draw's kinds that write the same pixels when drawn again are drawn so (one
      depth for the picture, no blending); a picture with a depth per pixel (a building, a rail) or one that blends
      keeps the engine's lock, inside one of the overlay's locks to its end as before. The editor on mission 13 at
      1920x1080 in the test rig, switched in one run: the back buffer's locks 7 -> 1 a frame, the frame's CPU time
      14.8-15.0 -> 10.6-10.8 ms (the bar 4.0 -> 1.4 ms, the status lines 2.2 -> 0.2 ms); held frames the same to
      the pixel both ways with the Select tool, the Menu and Help panels, a help page, the Track tool's rows and the
      Factory and Repair point tools' previews (where a part blinks or a status line changes by itself between two
      shots, the same part differs between two shots of the same way),
  62. every factory's builds in `LocoFix.log` (`factory_log.cpp`, engine.md "Factories"): `Depo_AddToQueue`
      (0x404dd0), `Depo_ReplaceInQueue` (0x404fd0) and `Depo_ReleaseUnit` (0x405290) are hooked only to log, one
      line per unit queued, refused, replaced, released or not released - `factory: army 1 at 643,1100 queued
      VID 35 (queue 1/10) at 10 s - a command`, `factory: army 0 at 319,1035 queued VID 5 (queue 1/10) at 15 s -
      the player's panel`, `factory: army 1 at 643,1100 released VID 35 (queue 0/10) at 46 s` -, so a log shows
      who built what; nothing the engine does changes. "the player's panel" is a build asked for while
      `Player_HandlePanelAction` runs (a click or a hotkey there), "a command" any other (a script's AI, the
      editor's runner, a mission). A refusal or a failed release that repeats within 5 s is logged once.
      Checked in the test rig: POLIGON's player factory with F1 twice (two lines "the player's panel", the
      release 34 s later), an editor map's enemy plan (35, 5, 35, then 90, each queued as the one before was
      released, "a command"), mission 18's enemy AI (80, 5, 80 from 1 s); the 20 missions pass,
  63. a script's variable reads 0 once its object is gone, for every object (`script_refs.cpp`, `BUGS.md` F32,
      engine.md "Values and variables"): the engine cleared the script values holding a deleted object only
      for units, regions, menu frames and objects something else still held, so a decoration or a sprite that
      only a script held stayed in its variable after it was freed - `GetX`/`GetY` read freed memory and the
      next `Destroy` crashed. After every object's destructor the engine's own clearing (`Script_ObjectDeleted`)
      now runs for it; one of the script's own variables cleared only so gets a `LocoFix.log` line with its
      name (`script: object 0x... (VID n at x,y) was deleted while variable fruit held it - it reads 0 now`,
      the first 20 objects of a run). What a script sees changes only there: such a variable reads 0 instead
      of freed memory, as a unit's always did,
  64. the title of the editor's object panel in capitals in the pack's code page (`ui_upper`, editor-ui.md
      "The texts of the editor"): the title was made capitals byte by byte with `std::toupper`, which changes
      only a-z, so a name's letters with marks stayed small - Czech "LáVOVý šTěRK (VID 294)", a Russian name in
      small Cyrillic letters; now "LÁVOVÝ ŠTĚRK (VID 294)". Checked in the test rig with the Czech, Russian,
      Polish and English packs; the 20 missions pass,
  65. the player's sound and music volumes in a game that does not start at the main menu
      (`sound_volumes.cpp`, `BUGS.md` F33, editor.md "Starting it and going back"): only the main menu's
      script sets the volumes saved in the Players key, so the editor, Run the level, a map played from the
      editor and the editor after the way back played everything at full volume until a volume was touched
      on the settings page. Before the first level of any game loads, LocoFix reads `sound` and `music`
      and sets them as the menu does (a missing value 29, one outside 0-29 14, the volume `v * 100 / 29`,
      through `SetSoundVolume` and `SetMusicVolume`); a game that starts at the menu gets the same values
      from it again, so nothing changes there. `LocoFix.log` says the volumes before every level load.
      Checked in the test rig, old and new LocoFix, sound 11 and music 20 saved (37 and 68): every editor
      path and the way back at 100 before, at 37 and 68 now; mission 1 from the main menu 37 and 68 both
      ways; the 20 missions pass,
  66. a map's script that does not compile no longer closes the editor (`script_check.cpp`, editor.md "A
      script that does not compile"): the engine's compiler ends the game on almost every compile error, so
      Run the level, Play the map or just opening such a map in the editor closed the game. The editor now
      compiles the script first with the engine's compiler, apart from the level and on a thread of its own
      whose `exit` ends only that thread; a run or a play of a script that does not compile (or is missing)
      is not started - the editor stays on the map and says the compiler's first error as `error.log` has
      it -, and a map opened in the editor with such a script is held without it. A map that compiles runs
      as before; a game started from the menu is not touched,
  67. the factory's panel in play (`depot_rows.cpp`, `BUGS.md` F34, engine.md "The factory panels",
      editor-mission.md "A factory's build options"; issues #20 point 2 and #23 points 2 and 3): the list
      follows what the factory can build while it is open - a unit that became affordable or whose limit
      freed up lights up at once (its click and key work again), a unit put into the list appears at once.
      On an editor map with the factory build options a unit with a limit shows `used/limit` in its
      icon's bottom-left corner (its units on the map and in the factories' queues, as the engine counts
      them), and a unit that comes later stands after the list's units, greyed, with no key and the time
      left (`m:ss`, by the runner's own clock); the mouse tip over such an icon adds it in words
      (`[Editor] PlayFactoryLimit`, `PlayFactoryUnlock`). A list with no limit and no later unit - every
      campaign mission - looks as before. Every language pack's copy of the price's font (VID 8) gets `/`
      and `:` (`lang/<code>/fonts/font-unitnumbersonscreen.png`, build.md "The Czech letters"). The counter
      and the time stand on the unit's picture, where the white font alone was hard to read on its light parts:
      they have a dark outline, eight copies one font pixel round them in a dark copy of the price's font that
      the build makes (VIDs 1200-1202 for the interface at x1, x2, x3, `tools/patch_data.py` SHADOW_FONTS,
      every language pack's font too); the price and the key, on the icon's dark ground, stay as the game
      draws them,
  68. an infantry robot dies in lava (`lava_robots.cpp`, editor-ground.md "Sheets of water and lava"): the lava
      of a map is a sheet of the lava's tiles (VID 293) at one level, shown wherever the ground is lower, and the
      engine let a unit walk through it as over any ground (its only lava rule turns the explosions over a lava
      region into the explosion on lava, 528). Now the infantry robot (VID 70, which the paratrooper 84 becomes
      when it lands) dies when it stands below the level of a lava tile covering its place: ACT_DAMAGE of all its
      hp (the game's own death, its kill counted, its explosion 332) and the explosion on lava (528) at the
      lava's level on its place - checked after `Unit_Move` (0x44c640), its step in every update of the world.
      A robot on the shore, beside the lava or over a sheet below the ground (hidden there) is not touched, nor
      any other unit; the water stays as it was (the scripts' own rule, `WATER_Z`: missions 11, 16 and 17 then, and
      since 71 every editor map with water).
      `LocoFix.log` names the first 20 robots of a run (`lava: infantry robot (army 1) at 512,221, z 70 - in the
      lava at 72 (tile at 576,192): it dies`). Checked in the test rig on a copy of POLIGON (flat, ground 70) with a
      sheet of 10 lava tiles at 72 over the ground and one of 5 at 65 under it, seven robots sent across by the
      script: the old build - the three sent through the lava walked through it and out on the far side; this
      one - the three died at its edge (x 512) with the explosion on lava, the two sent to 5 px before the edge
      and the two over the hidden sheet walked on as before, the 15 tiles all there to the end. (A sheet only 2
      levels over the ground is sometimes not drawn for a moment in both builds - the tiles' depth against the
      ground's, as found with the Region tool's sheets),
  69. a civil robot is told when the house it walks to is deleted (`robot_walk.cpp`, `BUGS.md` F35): its walk
      to a house kept the house in its command stack without a reference, the engine told nobody of a house
      deleted while nobody held one, and the robot read the freed house at the end of its walk - a crash once
      that memory was used again. When one of the 16 houses civil robots walk to is deleted, every object
      whose command stack holds a walk to it is told through its own `OnObjectDeleted`, as the engine's round
      would; the robot strolls on. Checked in the test rig with a script destroying a house every 2 s among 30
      civil robots: the old build crashed at 0x4378d4 within two minutes, this one ran 13 minutes (330 houses,
      more than 20 of them walked to) without an exception; the 20 missions pass,
  70. lava glows at night (`game/objects.override/objects.tsv`, VID 293, editor-ground.md "Sheets of water and
      lava"): the lava's tiles darkened with the time of day's gamma as all ground does, so lava went dark at
      night - on the maps of the editor, whose night darkens red the most, it could hardly be told from grass.
      The tiles get VID flag 0x800, as the lights and the lava stream (801) have it: the engine leaves their
      colours as by day, so lava glows evenly by day and by night, at no cost (the gamma is not applied, the
      frame does less). It holds for the missions' lava too (l12, l13). Checked in the test rig: an editor map's
      lava at night, dark before, its day colours now,
  71. the water of an editor map drowns units as the missions' water does (`editor_mission.cpp`, `map_water_z` in
      `editor_edit.cpp`): the missions 11, 16 and 17 define `WATER_Z` and `gametact.lgc` gives every unit below it damage
      every second (1 + its depth / 3, bubbles and a sound); the editor's maps defined none, so their water harmed
      nobody. The editor now writes `WATER_Z`, the highest level of the map's light, dark and swamp water (not the
      lava, whose robots die at once), with the mission's other settings. As in the missions it held for the whole
      map: dry ground lower than the water was under the rule too - since 441 a map the editor saves measures the depth
      from the water over each unit instead. A map gets it when it is saved again. Checked in
      the test rig: WinterLake run from the editor writes `WATER_Z 34` and its script compiles and runs.
  72. a map's script can no longer reach outside the game (`script_safety.cpp`, engine.md "What a map's script
      may do"): `Exec` (152) starts nothing - a web link only after the player says yes, as Steam asks -,
      `FOpen` / `FCreate` / `Save` / `SaveDemo` take only paths inside the
      game's folder and `SetReg` / `DelReg` only keys under `SOFTWARE\Gromada\`; a refusal is logged. The game's
      own scripts and the players' maps never go outside these, so they work as before.
  73. the launcher's Graphics list (`options.cpp`): how dgVoodoo2 draws - Automatic (its own `bestavailable`, the
      default), DirectX 11 or DirectX 12 - for the cards where the automatic choice draws the textures white (an AMD
      Radeon RX 580, Discord 2026-11-27: right with DirectX 12 only). Kept in the registry (GraphicsApi) and written
      into the `OutputAPI` line of `dgVoodoo.conf` on OK and at every start, so an update does not undo it;
      `LocoFix.log` says which Direct3D the game drew with. Checked in the test rig: DirectX 12 picked, the game drew
      through Direct3D 12 at once; Automatic back, Direct3D 11; on the rig's card DirectX 12 is about 6 % slower in
      a window and the same in full screen, the picture identical.
  74. shared pictures keep their armies' colours when the light changes (`army_colours.cpp`, `BUGS.md` F36, engine.md
      "Shared pictures and the armies' colours"): VIDs with one image file share its per-army palettes, and every
      change of the map's light (the day's cycle and the rain of `daynight.lgc`, in every mission) painted them again
      from each sharer's own colours in turn - the one with the highest number won. So from the first change on the
      enemy's falling paratroopers (VID 84, sharing with the mortar's ball 307) fell untinted, green as the player's,
      and a map that colours the miner or the mechanic (72, 77) lost them to 74 and 79. Now each army's palette is
      painted by the sharer that was given that army's colours last, as the picture looked before the change. Checked
      in the test rig (a copy of POLIGON with both armies' paratroopers and miners and a `SetGamma` at 8 s): before,
      the enemy's paratroopers red, after, grey; with the fix red after it too; the 20 missions pass.
  75. a mission can give the player the colour of another side (`armyside.lgc`, `editor_mission.cpp`,
      editor-mission.md "The player's side"): the editor's Mission settings has "Player's side: green / red / yellow /
      black"; another than green writes `PLAYER_SIDE` 1-3 and a call of `SetPlayerSide` after `InitDefault` (between
      `#ifdef SIDE_COLOURS` and `#endif`, so OpenLocoland 0.2.13 and older run such a map in the game's colours), which
      swaps the colours of the player (army 0) and of the army whose colour it takes - the enemy, the neutrals or the
      pirates - for every unit, the sharers of their pictures and the flags, and lights the state bar and the
      factory's build list in the player's colour: red; a bright yellow, so the queue's darker yellow tiles stand out; on the
      black side a dark purple (a grey looked like a car that cannot be built, near-black could not be read). The other two armies keep their colours, the path dots
      the orders' colours; the player stays army 0. The held level shows the chosen colours. Checked in the test
      rig on each of the four sides: set, saved twice (the lines once), the held level, played (units, flags, the
      bar and the factory's list, the minimap, the selected train, an enemy and a neutral under the cursor, the
      light changed), switched between the sides and saved several times (the lines once, none for green).
  76. the minimap and the highlight of the selected follow the sides' colours (`minimap.cpp`, `army_colours.cpp`):
      their colours are fixed in the exe - the minimap's dots of armies 0 and 1, the green glow of the player's
      selected train (CNST 20) and the red of an enemy under the cursor (CNST 21), the glowing object drawn on its
      picture's untinted palette -, so on a map whose player is red the minimap and the selected train stayed green
      (SHEN-KA-DOO). LocoFix reads which colour each army shows from the colours the script gave the locomotive
      (VID 5): with army 0 and another army swapped, each army's minimap dots are those of the colour it shows (the
      player's a dark grey on the black side, as the pirates' on an editor map, whose black hardly showed), the selected train glows red, gold or
      grey (the game's yellow glow stays the hover of a neutral object), an enemy under the cursor
      in the enemy's colour; any other map keeps the engine's colours exactly. Maps that swap the colours by hand
      are covered too. Checked in the test rig on the four sides of a copy of POLIGON; on the default one as before.
  77. the factory's build list in the player's colour (`game/maps/script/setarmygamma.lgc.patch`): the icons of
      what a factory can build had the look of the state bar's icons number 3, red (0xD40539), beside the bar's
      green - in every mission. `menu_gamma[3]` is now the bar's own green (0x1FF351); the factory's queue and an
      empty slot stay yellow, a car that cannot be built untinted. A side of another colour (75) lights the list
      as its bar. Checked in the test rig: a campaign mission's factory panel green, the 20 missions pass.
  78. the player's own objects under the cursor glow in the player's colour (`army_colours.cpp` `other_highlight`,
      engine.md "The state bar"): the engine lights every object under the cursor that is not the enemy's with
      CNST 22, a pale yellow - the player's own as the neutrals'. An own object (army 0) now glows a lighter shade
      of the player's colour than the selected train, so the two stay apart: pale green in the game (the
      campaign too), a light salmon red on the red side, a light amber on the yellow side (warmer and brighter than the
      neutrals' lemon-pale yellow), a neutral light grey on the black side (whose selected train glows a darker mid
      grey). The neutrals and the pirates keep the game's yellow, the enemy its colour. Checked in the test rig on the four sides and in mission 18, before and after.
  79. a custom map whose script fails no longer closes the game when it is started from the main menu (issue #26
      point 5; `custom_maps.cpp`, `script_check.cpp`, `restart.cpp`, `menu.lgc.patch`, editor.md "A script that does
      not compile"): the custom maps page's start button (and "restart the mission" of the map's Esc menu) loaded the
      map, whose script the engine's compiler compiles as the level loads and on almost every error ends the game. A
      custom map played outside the editor now has its script compiled first, as the editor does it; one that does
      not compile is not loaded - the main menu comes back on the custom maps page and says, under the list, that
      the map's script does not compile and the compiler's first error (the file, the line, the error). The one
      error of the running script that ends the game - a pop from an empty stack, e.g. an extern declared with fewer
      parameters than the engine takes - starts the game again at the main menu (or the editor, for a map played
      from it), which says the same. A call with its `)` missing, which froze the game (or crashed it) as the
      level loaded with no error at all, now ends the compile with the engine's own "Missing )" (`BUGS.md` F37), so
      it is caught the same way - in the editor's check too. A campaign mission's script and the editor's own runs
      behave as before. Checked in the test rig, d21ad00 against the new build, on copies of POLIGON started from
      the custom maps page: a `)` missing in an extern's call (old: froze), a script function's call (old: crashed),
      a function declared nowhere and an `#include` of a missing file (old: closed) - the new build comes back to the
      page each time with the error; the first map then fixed and played, broken again and restarted from its Esc
      menu (back to the page), POLIGON and mission 1 played in the same game; the stack error (old: closed; new:
      the game starts again on the page, then POLIGON and mission 1), and the same map played from the editor (back
      in the editor, the status line says it); the 20 missions pass.
  80. a wagon standing at a buffer stop couples the right way round (`train_fold.cpp`, `BUGS.md` F38, engine.md "How the
      cars follow"): a single car standing at a dead end is laid with both ends counted from the dead end, facing the
      track, and turning it round (`Train_Reverse`) left it so - coupled to from the track it became the first car of a
      train it faced into, the cars behind slid onto it and the train drove through itself, the locomotive coming out at
      the dead end beyond its wagons; pushed, it drove into the pusher. Now such a car is laid facing the dead end, whole
      where it stood, when it is turned round or leads a train; a car alone that nobody touches stays as it was. Checked
      in the test rig on a copy of the maintainer's map: before, the wagons 28 px apart and the train turned inside out
      when sent off; after, the train pulls the wagons away and pushes them back whole; the 20 missions pass.
  81. rising water for the editor's maps (editor-mission.md "Rising water", help page 35): Mission settings' RISING
      WATER gives a map mission 15's flood - its water, swamp or lava rises from one level to another after so many
      seconds over so many, stays or falls and comes again, with the mission's rain and a warning if wanted. The
      map's script gets l15's own loop (`ChangeZUnit` of the sheet and its region every 128 ms) and l15's names, so
      units under the water drown by the game's rule and the enemy's trains keep off fights and run from the water as
      `trainstact.lgc` makes them; OK lays the sheet over the whole map, and F in the held editor shows what the end
      level floods (the ground, the rails and units under it, the enemy's refuge). The map needs nothing new of the
      game: OpenLocoland 0.2.13 plays it the same. The track under the water is closed to the AI's trains (army 1) the
      engine's way - the rail points' semaphore 4 + army, set by the script's SetSemaphore as the water passes 10 levels
      over a link, and taken off when it falls -, so no route, patrol or factory train is sent over flooded track; the
      player's own trains may still drive into it. Mission 15 is unchanged. Checked in the test rig on a map of l15's
      terrain and rails: the water from 21 to 94, the valley's train drowned, the enemy's train fled up out of it and
      fought again once the water stood, the same on 0.2.13; before (a9e90c1) the valley stayed dry; an enemy patrol
      into the valley drowned there after the water stood without the closed track, and kept to its dry part with it;
      the water falling and coming again three times, the track closing and opening with it; the other liquids, lava
      killing its robots; a map with no track; mission 15 the same on both builds.
  82. what a problem report needs, and nothing private (`report.cpp`, `surface_log.cpp`, `crash_log.cpp`,
      `tools/edition_id.py`, build.md "Logs", setup.md "Problem reports"): a player's white textures (an AMD
      card, Discord 2026-11-27) could not be told from his logs - not his copy of the game, his card, its
      driver or his settings. `LocoFix.log` now begins with a summary: the version, the edition of the game
      (Setup and `build.py` compare the copy's files with the manifests of `tools/editions/`: an edition we
      know, or "unknown copy - nearest ..., N files not recognised", with `logs\edition-report.tsv` - names,
      sizes, SHA-256 - which `tools\editions.py compare` reads), Windows and its build, the processor, the
      memory, every display adapter with its vendor, driver version and video memory, dgVoodoo2's version and
      the settings we ship, the Graphics choice, the screen and the Windows scale, the game mode, the
      interface scale and the language. A surface or texture the game cannot make or lock is a line with its
      size, format and error code. The user's folder is written `<user>` in every line of `LocoFix.log`, of
      `error.log` (the engine's one writer, `Log_Write`, formats through ours - its header named the exe's
      full path, the VID converter its files under `%TEMP%`) and of Setup's `install.log`, which the window
      now writes too. The launcher has **Report a problem** at the left of OK: a zip of those logs and the
      summary on the desktop (no game file, save or map), a question before GitHub's new issue page opens with
      the version, edition, Windows build and display adapters in its text, then the zip's folder opened;
      nothing is sent by itself. The previous run's `LocoFix.log` is kept (`LocoFix-previous.log`), and after a crash
      (`LocoFix-crash.log`, written by our last-chance filter in front of the engine's) the next start offers
      the report once.
      Checked in the test rig (Windows Sandbox, its users rigslot1 and WDAGUtilityAccount), a9e90c1 against the
      new build: mission 1 from the English Steam copy, the Polish depot, the Czech CD and a made-up copy of the
      Polish depot with one sound file changed - the summary names each (the last "unknown copy - nearest
      pl-steam (1 file differs); 1 file not recognised", and `editions.py compare` names `wav\arsenal_working.wav`
      under the sounds), the box's two display adapters with their drivers, Direct3D 11; the user's name was in 3
      lines of the old build's `error.log` and 33 of its `LocoFix.log`, in none of the new; the 60th texture made
      to fail (test mode) is a `surface:` line and mission 1 still loads; the launcher in Polish and English
      with the button beside OK, the zip's contents listed, the question answered No (no browser), the folder
      opened with the zip selected, no user name in the zip (a planted crash log's full path masked in it); the
      planted crash log offers the report once; Setup installs (mission 1 runs) and updates v0.2.13's install
      (its install.log had the user's name twice, the new one none); the 20 missions pass.
  83. the editor's palette sorted (editor-ground.md "The palette's groups and search", "The polar rats"; the maintainer's
      review of 2026-11-30): the groups UNUSED and DECORATIONS are gone - All objects has 16 groups and each object
      stands in one of them: the objects no mission places went to their land or kind (the plants and trees to forest,
      desert, swamp and park by their names in the data, the bridges to railway, the desert walls to desert, the
      machine gun to the pirates, the flies, zeppelin, tornado and robots on parade to units and creatures, the
      generators to effects or to the land whose set they belong to), the rest to OTHERS; each decal stands in its
      land's group, and `GroupDecals` stays only as the Decals tool's list, ordered by land. The VIDs the game turns
      another object into left the palette: the day and night lamps (the lamp becomes one of them by itself), the
      destroyed factory and repair point, the crusher's drums and Scylla (placed with their stands), the closed gear
      pedestal, the volcano's plug, the polar bears of their generator and the polar rat's slides. No two rows share
      a name in English or Polish (the green fly 263 is "Green Fly" in English, the explosive mine 86 "Mina" in Polish
      again). A polar rat placed from the palette stood still: it now gets the loop of one of mission 16's rats from
      where it is put and walks up and slides down as they do; its route moves with it when it is dragged.
      Checked in the test rig (Polish): the 16 groups and each changed group's pages, [ and ] on the decals' strip,
      the search for 517; three rats on a new map of l16's terrain, one dragged, saved (the map holds the three with
      their routes), run and played - they climbed and slid as l16's own; the old build's (92f88be) 18 groups and
      its rats standing still; lamps placed on a new map unlit by day, lit at night, swapped when the morning
      came and broken by an explosion either way (the broken one left alone), in Run the level and played;
      robots on parade saluting.
  84. the editor's palette window laid out for every language (editor-ground.md "The palette's window"; the
      maintainer's request of 2026-11-30): the group list shows 12 rows and scrolls - the wheel over it, small
      arrows beside it, Up / Down keeping the chosen group in view - with the frame's green tube as its gauge (full
      at the list's start, its liquid sinking as the list goes down; a click or a drag on it scrolls too); the
      icons moved right so the longest group name (Czech, 19 characters) ends before them; under the icons the
      name of the one under the mouse or the search's Enter line, broken into lines of their own (a long name ran
      past the frame); the army row across the bottom on as many lines as the language needs (German's ran past the
      frame); the search's field is a brass plate with a green read-out under the window and a magnifier in the
      frame's round socket (a click on either makes the field wait for a key, lit with its cursor), instead of a
      small text at the strip's end; the strip shows the icons' page (1 / 2). Checked in the test rig in the six
      languages, at the normal and the double interface size (Polish, German): the groups, the longest group, a
      search, NOTHING FOUND, a long name, the Vehicles palette; the old build's (e2483bf) for the same steps.
      The editor's Menu panel (Esc) puts its right column after the left one's widest text: German's MISSION
      SETTINGS ran into the right column and Hungarian's PLAY THE SAVED MAP reached the frame; the two texts that
      still did not fit are shorter (German MISSION EINSTELLEN, Hungarian KÜLDETÉS ADATAI).
  85. the seven sockets down the left of the editor's windows (editor-ui.md "The frame's sockets"; the maintainer's
      choice of 2026-11-30): empty until now, they hold the same seven buttons in every window drawn in the menu
      device - Mission settings, Undo, Options (off: the game's settings page cannot be opened over the held level),
      Help on the window's page, the army, Back to the menu (with the editor's question whether to save) and Back to
      the map. The army button is a flag in the colour that army has on the map and steps the window's army row
      (All objects, Vehicles) or the opened arrival's WHO; a button that does nothing in a window is drawn off. The
      pictures are the pause menu's own (VID 471) and the main menu's flag (VID 467), cut into VID 948 at build
      time; the game's own pause menu is unchanged.
  86. the editor's help searches its pages, and is up to date (editor-ui.md "The help's search", "The search's
      socket in every window", "The Help and Menu buttons"; the maintainer's question of 2026-11-30): the help
      window had the palette's magnifier socket but no search. Typing in the help (or a click on the magnifier or
      the field under the window, the palette's own) lists the pages that have every word typed - in the title or
      the text, any case, with or without accents, in the language shown or in English -, the best first, each
      with the line that matched; Enter or a click opens the page with the words lit and underlined, Esc goes
      back to the list and clears it there. The windows without a search (Train arrivals, a factory's panel,
      Menu) show the magnifier grey and dim, with no field. The 35 pages were checked against the editor: the
      palette's groups, its search, scrolling list and tube, the seven sockets, the player's side, rising water,
      the polar rats and robots on parade, the meadow and one's own textures, the pipeline, bridges onto the
      track, the depth repair on load and the fort that turns every way were missing or out of date (English
      pages 1, 3, 4, 5, 8, 9, 11, 15, 16, 22, 23, 30, 31, Polish the same but 4 and 5; a new page 36 on the Paint
      tool's textures);
      page 31 is now the windows' round buttons and search (copy and paste went to page 3, the ground under
      rising rails to 23), rising water moved to GROUND, so every category has six pages and no title is cut to
      a line. The other packs' pages 8 and 15 lost what is no longer true (the DECORATIONS theme, the fort turned
      only round); their new texts are left to the translators.
  87. the editor's windows (editor.md "The hint beside a control", editor-ui.md "The frame's sockets", editor-mission.md
      "The panel's rows"; the maintainer's wishes of 2026-11-30): what a control does - a socket, the palette's
      magnifier, a window's row, the bar's entry - stands beside it after a short rest as well as in the status line;
      the door socket (Back to the menu) asks "Back to the menu?" also with nothing to save; and a train's cars in the
      Arrivals panel and a factory's entry keep + CAR and TEMPLATE... while a car is picked, its < n >, + AFTER and
      REMOVE in a column of their own.
  88. Mission settings as a window in the game's own frame (editor-mission.md "The window's pages"; the maintainer's
      choice of 2026-11-30): the Windows dialog of some 30 crowded rows is now a window like Train arrivals, its
      settings on eight pages (mission, briefing, player, enemy, world, water, music, script). Choices are clicked,
      numbers have - and + (Shift a bigger step, held they go on counting), the title and the water's warning are
      typed in the window, the four long texts open a small text box over the game. The enemy's start trains are a
      list whose points are picked on the map (they were screen coordinates typed in), the music a list with up,
      down and remove and a page of the music folder's files. Every change is a step of Undo; a wrong value is
      refused with the dialog's old message on its page; typing finds a setting by its words. What a save writes
      is unchanged.
  89. the editor's pictures of choices (editor-ground.md "The rows of the ground's tools", "Rail kinds and ramps",
      "The gravel bed in the Track tool", "The palette's groups and search"; the maintainer's questions of 2026-11-30):
      the Track tool's row is two choices, RAIL whole or destroyed and UNDER IT nothing, a gravel bed, the swamp's
      wooden supports or the ice trestles (B switches the bed), each a picture made when the game is assembled, as the
      palette's are - a piece of the straight rail fitted into its cell, the destroyed kinds broken in the middle -,
      where the rail's sprite stood off its frame and ran past it; the ice rails (613, the destroyed 614), which the
      game has and no mission uses, are the trestles' choice; the Water tool's kinds, the Region tool's sheets and Mission settings' rising
      liquid show a picture of their tile; the effects that draw nothing on a held level (smoke, sparks, bubbles,
      fire, fireworks, the tornado, the polar bears...) have a picture of what they make in the palette instead of
      the generator's mark (the VID stays in a corner); and the gravel bed is painted from the Track tool's PAINT BED
      mode (the Paint tool's GRAVEL BED until then; a bed picked in the palette opens it), Paint painting textures
      only.
  90. the Track tool's RAIL and UNDER IT combine freely (editor-ground.md "Rail kinds and ramps", "The rows of the
      ground's tools"; editor-objects.md "A bridge under the track", "The bridges' heights"; the maintainer's notes after
      testing item 89, 2026-11-30): RAIL plain, swamp or ice, whole or destroyed, and UNDER IT nothing, a gravel bed,
      the swamp's wooden supports or a rail bridge, any with any (before, the supports came only under swamp rails and
      chose them); the bed and supports pictures show a piece of plain rail lying on them; the line's preview shows what
      goes under the rails (the supports were missing); a line on the supports over water stands 17-18 over the water's
      level as l08's swamp lines (it stood the ground + 29, under the surface of deep water); a bridge under the track
      lays the Bridges tool's pieces under the straights, the rails on the deck, curves and ramps left without (the
      status line counts them), one undo with the rails; and a bridge over water has its deck 34 over the water's level,
      the middle of the missions' river bridges (l09 30, l15 38), its pillars down in the bed.
  91. the launcher's layout (`launcher_layout.cpp`; setup.md "Options"; the maintainer's choice of three trial
      layouts, 2026-12-01): the window is wider, the picture on the left and the settings in a column on the right
      in three parts split by an etched line - the picture (full screen, resolution, graphics, FPS counter, frame
      limit), the game (language, cheat keys, all missions) and the updates (the check, at start, GitHub, test
      versions, the result line and its Download) - with Report a problem, Game folder, OK and Cancel in one row at
      the bottom; before, every row was stacked under the picture in a window as narrow as it (287 x 571 pixels at
      100 %, now 555 x 344). Only the places change: each control is still its module's window, handled and saved
      there; the modules place their rows as before and this one moves them once all are placed (after
      report.cpp's buttons) and again on a change of language. The Tab key follows the reading order - it went
      Report, Game folder, OK, Cancel, the resolution, ... - and no longer stops on the template's fields
      patch_exe.py moved out of the window, where Space could tick "Don't show this dialog" unseen (they keep
      their state; the game reads them). update_check.cpp fits its row from where its controls stand rather than
      from fixed places (the same places for its own row). The language list no longer runs 1 unit into the picture.
  92. small wishes of the players for the editor (editor-objects.md "Editing objects", "Placing helps ...", "A nudge",
      "The Delete tool's filter"; GitHub issues #26 point 6 and #23 points 4 and 5, a Discord suggestion of paulevs; the
      maintainer's yes of 2026-12-01): a selected object's status line gives its z with x and y; Shift+arrows move the
      selection a pixel (Ctrl+Shift 8), a key held down one undo; scattering has RANDOM HEIGHT, each object scattered a
      little higher or lower at random, up to a number the map maker sets; and the Delete tool has a filter row - TAKES:
      everything, one kind (Alt+click picks it), the rails, the plants and decor, the buildings, the units and trains or
      the effects, and ARMY: one side's - so a sweep takes only that. Help page 38 in the six packs.
  93. File > Play the map starts at the map's briefing (editor.md "Starting it and going back"; GitHub issue #23 point
      6): the game starts again at the main menu, which opens the map's briefing as the custom maps page does - its
      title, pages and start button - and the start button plays it; before, the map was loaded straight into play, and
      the author never saw the briefing a player sees. The way back to the editor is as before.
  94. a frozen animation (`frozen.cpp`; engine.md "Frozen animations", editor-ground.md "The object's panel, the
      guns' sockets, the palette"; GitHub issue #21, idea 4): the panel of an object whose picture moves - a windmill,
      a pump, a fountain, a flag, 34 of the palette - has FROZEN: NO / YES and FRAME: - +, and the object stands on
      that frame in the editor, in Run the level and in the played map. The engine has no hold of one object's frame,
      so it is a command of the object's own stack, saved with the map (170,frame,animation,"Froz"), and LocoFix's
      hook at Object_Update runs a held object's tick as the engine runs an object's first one: no frame, no children,
      script or sound of the animation's frames, its timed children still; any other animation - its death when shot
      to pieces - runs as before. Without LocoFix the engine drops the command after the first cycle and the object
      moves.
  95. copy and paste between two editors (editor-objects.md "Between two editors"; GitHub issue #21, idea 3): Ctrl+C
      puts the copy on the Windows clipboard too, in a format of its own with its version and as text, so Ctrl+V
      pastes it in another game's editor running beside this one - VIDs, places, heights, turns, armies, a post's red,
      a region's size and kind, a unit's behave, a factory's list, a frozen frame, the guns and pieces with their
      host; a clipboard of another version is refused, a VID the other game does not have is left out and named.
  96. a new map's ground height (editor-ground.md "A new map"; GitHub issue #21, idea 1): File > New's empty map
      and meadow start at a level of the user's choice, 0 to 200 (70 as before by default), the GRID and the
      picture's depth both at it; a map grown by Map size gets the new meadow at the height of its nearest cells
      (it was 70 whatever the cells).
  97. placing and coupling in the editor (editor-objects.md "Placing helps ...", editor-ground.md "Trains, the
      vehicles' palette, patrols", "The relief and the heights of objects"; the maintainer's wishes of 2026-12-02): the
      cursor over the band of ground under the map's bottom edge works on the last row, so Flatten, Alt+click, raise
      and lower there no longer dig a pit to 0 with a dark wall down to the frame; RANDOM HEIGHT is offered for every
      object placed, not only scattered, and wherever the engine lets the object stand off the ground; the money
      crate stands one height step higher on its rail point and, with its own ONTO TRACK: OFF, lies loose where the
      cursor is, as eight of the missions' crates do; a car placed couples to a train's end up to two cars' length
      along the rails, or to the end beside the cursor; the car's panel offers UNCOUPLE: BOTH SIDES and a COUPLE (C)
      row for each free end, so the first and last cars of a train can be coupled and uncoupled too. Help pages 38,
      40 and 41 in the six packs.
  98. picking by the picture, and several objects at once in the editor (editor-objects.md "The picture under the
      cursor", "Several objects at once"; the maintainer's wishes of 2026-12-02): a click takes the object whose
      picture is under the cursor - read pixel by pixel as the engine draws it, the one on top where two overlap,
      a click again on the same spot the next one there - so a bush beside or under a mining plant is no longer
      lost to the plant's box. Ctrl+click adds or takes out an object, a box dragged from empty ground selects what
      stands in it (not the rails); the selected move together (a drag, Shift+arrows), are deleted together and
      copied together (also into another editor), each one step of the history. Cars, rails, mines, factories,
      repair points and semaphores stay where they are when the others move. Help page 42 in the six packs.
  99. mods (mods.md): folders of `mods\` with a mod.ini add object types, weapons and sounds - named, the
      game numbering them at its start (object types 1300-2047, a name keeping its number) - or change the game's,
      with their names per language and a place in the editor's palette (MODS, or the Vehicles' groups and Train
      arrivals for a car); `requires=` lets one mod build on another; LocoFix applies them over the game's own
      objects.res, which stays as it is, into mods\.merged\objects.res; a mod with a mistake or a conflict is left
      out whole and `logs\mods.txt` says why; a saved map keeps `<map>.mods`, so its mods' objects are renumbered
      or left out by name on another computer; the launcher's new row Mods switches them all off. First mod:
      `examples/mods/mortar-test`, Charybdis's mortar as a gun of its own and a mortar car with a turning gun made
      in Blender.
  100. the interface keeps its size on a small map (`zoom_view.cpp` "A small map", `screen_scaling.cpp`; engine.md
      "The interface's size", "Zoom"; reported on Discord for v0.2.14-beta.2, 2026-12-01): on a map smaller than
      the window - mission 1 on a wide screen, a small custom map - the bar, the minimap, the texts and the
      editor's interface were drawn inside the map's picture and stretched with it (1.4 times on 1920 x 1080,
      whatever INTERFACE SIZE said), and at the first notch of the wheel they went to the size chosen and to the
      window's edges: the interface resized with the zoom. Now it is drawn apart from the map at every zoom, the
      normal one too, from the level's load on: the size chosen, at the window's edges. The map itself is shown as
      before - whole, as big as the window takes, black beside it, the wheel going in from there. The menus and
      the intro are as before; so is every map as big as the window or bigger, and a 1024 x 768 window.
  101. mirroring in the editor, and track in a copy (editor-objects.md "Mirroring"; a player's wish of the Discord,
      2026-12): Ctrl+M mirrors the selection left-right where it stands, Ctrl+Shift+M top-bottom (the Select tool's
      row MIRROR, the Menu's MIRROR THE SELECTED); with nothing selected the copy is mirrored for the next Ctrl+V.
      The Select tool's BOX TAKES: TRACK TOO lets a box take rails; Ctrl+C / V / D now take rails with their beds, the
      trains standing on them and the push lines between their points, laid through the Track tool's own pieces.
      Mirrored track is laid again in its mirrored shapes and stays joined, ramps, supports and the bridge under it
      with it; objects take the look that faces the mirrored way, guns go to their host's mirrored sockets, a post
      is put across its track; an object whose pictures have no mirrored look is drawn turned over by the engine's
      own sprite code from mirrored frames (mirrored.cpp; the mark is saved with the map and works in play); trains'
      orders, arrivals', plans' and start trains' points follow the mirrored track. One step of the history. Not
      mirrored: the ground (its heights, picture and the water that shows through it), and top-bottom the picture of
      an object that has one only. Help page 43 in the six packs.
  102. OpenLocoland's place in the main menu (formats.md "The OPENLOCOLAND page", "The custom maps page"; working.md
      "Resolutions and widescreen"; the maintainer's wishes of 2026-12-02): a short second column of the menu's
      machine left of the game's, level with its top - made of the picture's own column, lit as the wall it stands
      on, the valve's pipe going on into the game's column - with four buttons of the game's look (VID 949, the
      game's button with a sign of our own in all five looks, mouse tips in the six packs), top to bottom: OL opens
      a page of its own with CUSTOM MAPS (no longer the strategic map's second page; its editor row gives way to a
      seventh map row) and CUSTOM CAMPAIGNS (none yet, the page says so); MAP EDITOR starts the editor;
      MULTIPLAYER is a work in progress, always off; MODS opens a page listing the mods found, in use, off or not
      loaded (LocoFix externs 224-226). The thanks pages follow the game's own Credits, open with the author's own
      words and are written from one list, `lang/thanks.txt`, which the README's "Thanks" comes from too
      (`tools/thanks.py`; `check_lang.py` checks that every page fits). Credits, Help and the campaigns page turn
      with Page Up / Page Down and the wheel too. In a window wider than the menu's picture the black bars beside it
      are the machine's wall going on from each edge with no line or step of light, fading in and out with the
      picture (working.md "Resolutions and widescreen"). Without VID 949 (button pictures the build did not know) the menu
      is as before.
  103. the world's layer lists compacted while the game's clock stands still (`layer_lists.cpp`, `BUGS.md` F39,
      engine.md "Rendering"): an object that leaves the world leaves a null slot in its layer list, and `Game_Step`
      closes the gaps only on a step whose game time is a multiple of 4 ms. A paused game (script `Pause(1)`, the
      editor's held level) keeps its clock still, so on 3 clocks of 4 the lists were never compacted while it
      lasted - and `Graphics_DrawVid` adds and removes an object of its own for every picture it draws (each
      character of the editor's texts, a preview, a health bar). The editor got slower the longer it stayed open:
      in the test rig on mission 11 with an object's panel open, from 20 000 slots walked a frame to 10 million a
      minute later and the frame from 33 to 41 ms in 30 s. After every frame whose clock did not move the lists are
      compacted the way `Game_Step` does it (the objects keep their order, so every picture is the same); the
      frame stays at 33 ms. Test command `c40060` switches it,
  104. the software puts found and refilled in their box (`soft_overlay.cpp`, fixes 59 and 61): every put of the messages' or
      the editor overlay's pixels scanned the whole rows its two passes wrote to, a pixel at a time, and filled those rows
      whole again - at 1920 x 1080 a row is 1920 pixels, and the palette window's puts wrote hundreds of rows. Now 8 pixels
      are compared at a time (SSE2), a group nothing drew is passed over, and only the box of the pixels drawn is filled again
      (every pixel a pass changed is one of them). In the test rig, the editor on mission 13 at 1920 x 1080: the palette's
      part 11.6 -> 10.6 ms a frame, the Select tool's frame 16.4 -> 15.6 ms; held frames the same to the pixel both ways.
      Test command `c40061` switches it,
  105. no pass over the script stack for a picture's stand-in (`script_refs.cpp`, fix 63): after every object's destructor
      fix 63 looks through the whole script stack for values that held it. `Graphics_DrawVid` draws every picture through an
      object of its own made on the thread's stack (a health bar, a preview, each character of the editor's texts), which
      was never in the world, so no script value can hold it: the pass is left out for an object on the stack. In the test
      rig 2-2.5 % of an editor frame before; with the palette open the frame 0.7-2.4 ms less (the rig's spread). Nothing
      a script sees changes. Test command `c40062` switches it,
  106. the 2 x 2 blocks of a software put cut to 16 bits without a clip list (`soft_overlay.cpp`, fixes 59 and 61;
      engine.md "Locks under dgVoodoo"): a put copied its area through a 16-bit texture and back through a clip list of
      the blocks around the pixels drawn, and dgVoodoo draws such a Blt once for every rectangle of the list - the
      blocks of text are thousands. Now the texture gets a mask first: every pixel outside the blocks takes a key
      colour (a colour-keyed Blt from a surface of the area's size), and the texture goes back onto the picture with
      that key, so only the blocks change, to their 16-bit colour. A block whose 16-bit colour is the key itself
      would stay as it was, so it is done twice with two keys: what the first leaves out has the first key's colour,
      not the second's. In the test rig, the held editor on mission 13 at 1920 x 1080, switched in one run: the
      copy back 1.5 -> 0.04 ms a frame with the Select tool (the rows above the bar 1.55 -> 0.28 ms), the palette
      window's part 10.8 -> 6.0 ms (26 -> 42 frames a second), an object's panel 5.5 -> 2.05 ms; held frames the
      same to the pixel both ways. The mask holds the two rounds one above the other, so it can be up to twice the
      screen's height: it is never cut to the screen's size (cut, a box taller than half the screen - the cheats'
      Shift+B list in a 1600 x 900 window - wrote past its end and the game crashed, found on a test build), and
      every surface a put writes is checked against what it must hold first (too small: that put goes the engine's
      way, once in `LocoFix.log`). Test command `c40063` switches it,
  107. the minimap's points the same way (`minimap.cpp`, fix 58): its two batches a frame, the rail points and the
      dots, went back through a clip list of their blocks too; now through the keyed mask of 106. In the test rig,
      the held editor on mission 13 at 1920 x 1080: the minimap 1.6 -> 0.55 ms a frame (its two puts 1.25 -> 0.15
      ms); in play on mission 13 (a held frame, 106 and 107 together) the minimap's puts 0.95 -> 0.15 ms and the
      frame's CPU time about 2.5 ms less (the next frame's sprites' lock waits less); held frames the same to the
      pixel both ways, in the editor and in play. Test command `c40064` switches it,
  108. a put's own loops faster (`soft_overlay.cpp`): the colours of the pixels drawn (for the key no pixel has) are
      noted while `collect` finds them, not in a pass of their own over the box, and the box's pixels and the mask of
      106 are written 8 at a time (SSE2). In the test rig, the held editor on mission 13 at 1920 x 1080, switched in
      one run: the bar 2.2 -> 1.6 ms a frame with the Select tool, the palette window's part 7.5 -> 5.9 ms, an
      object's panel and the bar 0.9 ms less; held frames the same to the pixel both ways. Test command `c40065`
      switches it.
  109. the relief's light from the engine's sun (editor-ground.md "The relief and the heights of objects", *The
      light*): ground raised or lowered in the editor is lit from the left and from the viewer's side, high - where
      the engine's own shadows say the sun is, and where the missions' painted pictures have it -, so a hill shows
      its lit face toward the viewer and its shaded side behind and to the right. Until now it was lit from behind,
      and the face of a hill seen best came out dark: a raised hill looked like a pit. Flattening gives the flat
      ground back as before, and a hill lowered or flattened no longer leaves dark dots along its old crest. A map's
      own picture saved by an earlier editor keeps the light it was drawn with (marked in its picture's head), new
      maps and the missions' grounds take the sun.
  110. overlapping shadows as one shade, the player's choice (`shadow_stencil.cpp`, engine.md "Shadows"): a row
      of ours on the game's settings page, **OVERLAPPING SHADOWS** (arrows VIDs 959/960, `MergedShadows` "1" of
      the Players key; absent or "0" = as the original, the default). The engine draws a shadow as a volume that
      multiplies the ground by 0.643, so where two shadows meet the ground is darkened twice (x 0.41): a row of
      trees or bushes built into ground shows a stack of dark discs. With the choice on, the same volumes, drawn
      the same way against the same depth, go into a mask of ours, and the ground is darkened once wherever the
      mask says a volume is - as under a single shadow. A change shows at once (the Esc menu's page too); off,
      the picture is the original's. Its cost at 1920 x 1080 is within the measure's noise (the frame's Direct3D
      time 0.93 ms against 0.92 on the test rig).
  111. shadows baked into the ground in the editor (editor-ground.md "Shadows baked into the ground",
      `shadow_bake.cpp`): the Select tool's **SHADOWS: INTO THE GROUND** paints the selected plants' and stones'
      shadows into the map's own ground picture - the engine's shadow volume laid over the picture against its
      depth, one even shade where they overlap - and marks the objects (a command of theirs, saved with the map) so
      that they cast none of their own; **LIVE** gives them back. Painting keeps the shade, moving the ground
      reshapes it, moving or deleting a baked object takes its shadow along, all of it one step of the history.
      Units, buildings and vehicles keep their live shadows. The original game, without LocoFix, draws the
      objects' own shadows over the baked ones (the ground there darker twice). Baking is the author's choice:
      placed objects cast their live shadows, as in the game. With nothing selected the two buttons act on the
      whole map after a question (editor-ground.md "Baked shadows of the whole map"), one undo step. Maps
      opened are not changed.
  112. a train copied, pasted, duplicated and mirrored in the editor with no switch to set (editor-objects.md "A
      train and the rails under it"): selected cars bring the rails under their train and the bridge pieces under
      those by themselves. Ctrl+V on a track puts the train onto that track (as many cars as the track holds, from
      the locomotive's end), on open ground it comes with its rails; Ctrl+D aims the same way beside the original.
      The train keeps its order of cars, coupling, directions, army, the cars' settings and its order; a mod's car
      is copied by its mod's name, so another game with the mod pastes it too. A box with only rails in it takes
      them. Before, the copy and the mirror refused a car without its rails selected.
  113. a dragged selection of several in the editor takes everything along (editor-objects.md "Several objects at
      once"): a press on any selected object or within its marks drags the whole selection; a train goes onto the
      track where it is let go (or along its own track to the nearest point), a factory, post or mine to the track
      there, and with rails selected the track moves as one block with what stands on it. One undo. Before, the
      cars, rails and buildings of the track stayed where they were.
  114. a briefing longer than its box goes on to the next page (`briefing_pages.cpp`, editor.md "Back to the
      editor"): the engine prints a page file whole and its box holds 14 lines, so a longer page ran over the
      button bar, and the Esc menu's BACK TO THE EDITOR row, on the box's last line, had a 14-line page's last
      line under it. The menus now ask LocoFix for the pages as the screen shows them (script functions 213-215):
      a file that fits is printed as before, a longer one is cut into pages of 14 lines, 13 with the row,
      which now always has that one place.
  115. a car to bring, and the gear platform as an example mod (editor-mission.md "A car to bring", mods.md "The
      second example: the gear platform", "A type's script events", "Maps with mods' objects"; an idea of
      paulevs's test map): Mission settings' new **TRANSPORT** page adds a way to win: a car of a chosen kind of
      the player's - any kind, a mod's too - brought to a place picked on the track (the game's own victory),
      and, if asked, the game's own defeat when the last such car is destroyed or taken. Help page 45. A map's
      script names a mod's object type by its mod (`1300/*gear-car:platform*/`), and the game puts the number
      right as it opens the script, so such a rule, an order or an arrival of a mod's car holds on another
      computer. A mod's new type can take the game's script events of one of its types (`events.tsv`). The
      example mod `gear-car` puts the campaign's golden gear on the game's platform car, with its glow; destroyed,
      the gear is lost with a flash and a quake. A map can bring the mods it needs in its own folder
      (`maps\<map>\mods\<id>\`, mods.md "Mods a map brings along"): found as the game starts, one copy of
      each (the newest version), on even with the launcher's Mods box off, packed by the map's export and
      unpacked by its import as data only.
  116. a smaller cursor at a bigger interface, and the Windows windows in the middle of the game (`interface_texts.cpp`,
      `dialog_place.cpp`, engine.md "The interface's size"; the maintainer's report of 2026-12-02 at 2560 x 1440,
      "a huge cursor and the windows from Windows"): the game's cursors (32 x 32 pictures) were loaded as many
      times bigger as the interface, 96 x 96 at three times - the arrow 54 px tall against Windows' 19. They grow
      slower now, 1.5 and 2 times at two and three times the interface (48 and 64 px), never smaller than the
      system's own cursor, so a Windows scale above 100 % and the interface's size are not multiplied; the hot spot
      goes with the picture. The editor's file dialogs (File > Load, Save, Export, Import) opened at the top-left
      corner of the game's window - at 2560 x 1440 the corner of the screen; every window the game opens over
      itself with an owner (the file dialogs, the question and message boxes, New map, Map size, the long texts
      of Mission settings) now stands in the middle of the window that owns it, inside its monitor's work area,
      until the player moves it (a file dialog grows to its remembered size after it shows: it is kept in the middle).
      Their size and fonts stay Windows' own. At 1024 x 768 with the interface at its normal size the cursor is
      what it was; the file dialogs are centred there too.
  117. a mine's chance in the editor (`editor_edit.cpp`, `editor_mission.cpp`, editor-ground.md "A mine's chance",
      MAP_RULES.md 6b; the players' question on Discord of 2026-12-02): a mine's panel has a CHANCE row - ALWAYS
      (as before, the default), 1 IN 3, 1 IN 2 or a percent of the map maker's own (PERCENT: - +) -, for a mine of
      any army and any number of mines; the label on the map shows it (MINE 1 IN 2: ENEMY). When the map is saved,
      the editor writes the roll into the map's script itself: as the level starts each such mine rolls on its own,
      and the ones that lose are taken away before anyone sees them, quietly (the way a repair car takes a mine),
      their rail points open again. The chance is kept in the mine's direction, which a mine does not show, so
      save and load, copy and paste, mirror, undo, export and import carry it. The missions' mine markers stay the
      game's: one time in three by the game's own script, and their maps and scripts as they were; a marker's
      row can turn it into a mine with another chance. Help page 16 says it in all six packs.
  118. saving a map under a new name moves it (`editor.cpp` `save_moving`, `custom_maps.cpp` `custom_map_delete`,
      editor.md "Saving", formats.md "Rename or delete"; the maintainer's word of 2026-12-03): the player's own map
      saved under another name goes into the new folder with every file renamed - its script's paths, title,
      briefing header and high scores too, its place on the custom maps page kept - the editor goes on with it
      there, and the old folder is deleted. Before, it was a copy: the old folder stayed behind with its ground
      picture and nothing said so (he fixed a typo in a name that way twice and had three folders). The menu's
      RENAME OR DELETE renames the same way: the old folder is deleted now, not put in the Recycle Bin; only
      Delete the map still uses the bin. A campaign map, POLIGON, the template and the new map without a name
      still make the player's copy and stay; the same name saves in place. When a file of the old folder is in
      use, the new map is whole and open and the editor says what is left and where. Help page 21 (and 34, a
      script without the editor's blocks now stays as it is under a new name) in all six packs.
  119. the money crate and the track (`editor_edit.cpp` `snap_crate`, editor-objects.md "Placing helps ..."; the
      maintainer's report of 2026-12-03 with a picture: a crate he moved jumped onto the track "from too far
      away"): a crate placed or dragged goes onto a rail point only within the placing helps' reach, 30 px (it was
      80); farther it lies where it is put, on the ground, and the status line says so plainly. The crate's own
      ONTO TRACK choice is now reachable where a crate is handled: with a crate selected in the Select tool N
      switches it, and the crate's panel has the row (OFF / ON) - before, N there switched the other objects'
      choice, which a crate does not follow. ON stays the default.
  120. the money crate is no side in a fight (`editor_edit.cpp` `in_fights`, `factions.cpp` `may_target`,
      editor-mission.md "The money crate is no side in a fight"; the maintainer's question of 2026-12-03 with a
      picture: why does a crate with money have attack settings?): the crate's panel shows no ARMY, IN A FIGHT or
      IT FIRES row any more, a crate is always the pirates' as the game makes it, and a map opened in the editor
      has its crates put back so. Behind the rows was a real fault of editor maps: a crate is picked up through
      the engine's targeting, so with the pirates set to ANSWERS ATTACKERS no train could take a crate, and a
      crate set to NEVER fire, or of our own army, could never be taken either. Now a crate takes its goal by the
      game's own rule whatever the map's fight rules (checked in the test rig, also on maps saved before the
      fix). Decorations and mines of the neutrals or the pirates lose the fight rows too: nothing fights them.
  121. R / E turn a selection with track as one block in the editor (editor-objects.md "Turning a selection"): a
      selection that holds rails (a single rail too) or several objects turns a quarter to the right (R) or left (E)
      where it stands - the rails laid again in their turned shapes and still joined, the trains, beds, bridges,
      one-way lines, orders and the things on the track with it, each object a quarter of its looks on. One undo;
      the result stays selected, so R again turns it on, and four presses give it back. With nothing selected the
      copy is turned for Ctrl+V. The engine's rail shapes allow quarter turns only (no shape lies halfway). Before,
      a rail said "lay it again with the Track tool" and a selection of several turned only its first object.
      Help pages 15 and 43 say it in all six packs.
  122. the launcher's Mods line with many mods (`mods.cpp` `status_text`, mods.md "Switching mods off"): the line
      beside the Mods box listed every mod in use and ran past its end with three dots; it shows as many names as
      fit and "and N more", or "N in use", and keeps the note of the mods not loaded.
  123. the Track tool lays what is chosen from a rail's end (`editor_edit.cpp` `start_line`, editor-ground.md "Rail
      kinds and ramps"): a click on the end of a lying rail took that track's kind and what lay under it, so a
      kind chosen for the next stretch jumped back; the row's RAIL and UNDER IT now stay as chosen.
  124. the editor's bridges keep their height when the ground under them changes (`editor_edit.cpp`
      `follows_ground`, editor-ground.md "The relief and the heights of objects"; the maintainer's report of
      2026-12-03: "every kind of bridge should stay at the height it was at"): the Ground height tool stood every
      object of a stroke on the new ground at its old height over it, the pieces of a bridge too, so a valley
      lowered under a rail bridge took its pieces down into it while the rails on its deck stayed up. Now the
      pieces of all six bridges (the arched, the brick arch and the span under rails, the lattice and the paved
      bridge, the footbridge) stand where they were in every mode of the tool - raise, lower, flatten, smooth,
      ramp, rough -, so the river goes under them; the rails never moved with the ground, nor did their gravel
      beds and the swamp's supports. Raising the ground through a bridge is allowed, without a word. One undo
      still takes the stroke back.
  125. the gravel bed's objects in the editor (`editor_edit.cpp`, editor-ground.md "Ground, gravel bed, decals",
      "The gravel bed in the Track tool"; the maintainer's report of 2026-12-03): a bed picked in the palette or the
      Decals strip switched the editor to the Track tool's PAINT BED; now it is a decal like the others - placed
      one at a time or scattered, turned, lifted, copied and pasted, deleted -, for decorating anywhere, at the
      depth a bed has under a rail, so its band shows as under the track. A bed lying at a rail's place stays the
      rail's (not picked, it goes with the rail); a bed placed by hand right there becomes the rail's too. PAINT
      BED with LAYS: OBJECTS already took the bed objects away with the right button, but its hint and status line
      said "original back", the band's meaning: they say "beds away" now, and a stroke that finds no bed object
      says that a bed painted into the ground is LAYS: BAND's.
  126. a car with no build time in a factory (`factory_progress.cpp`, BUGS.md F40; the maintainer's own play of
      v0.2.14-beta.3, 2026-12-02): the factory's progress bar divided by the car's build time, and a car whose time
      is 0 (the game's plain platform, the gear platform of the `gear-car` example) crashed the game the moment it
      was queued. The bar now shows such an entry as done, and the factory builds it as the engine always did. A
      mod's car without a time of its own gets 30 s, a price of 30, said in `logs\mods.txt`; the `gear-car` example
      sets its 30 s itself (mods.md "In a factory").
  127. dense track in the editor's Track tool (`editor_edit.cpp`, `rail_rules.h`, editor-objects.md "Dense track";
      the maintainer's map of 2026-12-03, three lines side by side with crossovers, "easy to get irritated" and
      crossovers that "head not the way I would like"): a click on the middle of a straight rail starts a line
      there, going along it or curving off it and joined to it (the engine links a rail that starts at another's
      middle in its way) - the crossovers of lines one step apart start there; R / E, while a section is under
      way, show the other ways of the same run with as many rails (turn first or last, the other curve), the
      preview and the status line saying which ("way 2 of 3"), and a way that joins the rail clicked comes first
      when the run would end beside it unjoined; the snap also aims at the middle of a straight rail and only at
      the rail end the cursor points at - before, a run clicked onto the middle of three stubs 25 px apart was laid
      onto the one beside it, green - and a click right on a rail joins it when the run would end loose beside it;
      a rail lying exactly there already is not laid a second time (his map had four
      such twins, two made by runs that went on along a curve lying there); the hint beside the cursor takes a
      side free of rails. The engine's limits stay: on straight stretches a crossover needs two steps of the
      lattice between the lines (50 px east-west, 71 px north-south, 41 px diagonal), at the bends one curve fits
      at one step. Help page 5 says it in all six packs.
  128. a line going on from a lying rail keeps its height (`editor_edit.cpp`, editor-objects.md "A line going on from a
      lying rail keeps its height"; the maintainer's report of 2026-12-03, "the tracks, in spite of the snap being shown,
      did not join"): a line started on a rail's end or middle took the level of a bridge's deck under the cursor (ONTO
      BRIDGES), so a rail laid again over his arched bridges came 4 under its neighbours, at two heights at both ends -
      in the editor since ONTO BRIDGES. It is laid at that rail's height now, the one drawn nearest the cursor where rails
      of two heights end at a point, and the preview judges the run's start as well as its end: orange there, and the
      status line says so, when the start will not join the rail it begins on.
  129. NONE among PAINT BED's kinds (`editor_edit.cpp`, editor-ground.md "The gravel bed in the Track tool"; the
      maintainer's question of 2026-12-03, "wasn't there meant to be a NONE here too?"): the bed could be taken
      away only with the right button or Shift, which the row did not show. KIND: now starts with [NONE], as LAY
      TRACK's UNDER IT does; with it a drag of the left button takes the bed away along the rails - the bed objects
      with LAYS: OBJECTS, the original picture back with LAYS: BAND - and UNDER THE WHOLE TRACK takes it away under
      every rail of the map, one undo step. The dots of the preview turn red, and the hint and the status line say
      "the bed away". The right button does what it did, whatever the kind. NONE belongs to this row only: the bed
      LAY TRACK's UNDER IT, B and V give new track stays as it was. Help page 19 names NONE in all six packs.
  130. rails out from under the ground in the editor (`editor_edit.cpp`, `editor_ground.cpp`, editor-ground.md "The
      relief and the heights of objects", editor-objects.md "The ground under rising rails"; the maintainer's map of
      2026-12-03): rails laid on ground he had shaped showed only their sleepers' ends - the ground's picture stood over
      them, and only a map's load put it down. Now the picture under the rails is put down to the ground after every
      tool of the editor that lays rails or shapes the ground near them (a line, Ground height, Water, a paste, a
      building), in the same step of the history, and Check the track does it for the whole map first. The ground a
      line is laid on is its level three cells wide (the ring round the cells it crosses at its level too, the half
      way one ring further out): a cutting no longer hides one of the rails, and a gravel bed on a raised or lowered
      line no longer shows its embankment torn into bites along diagonals and curves. A Ground height stroke that
      leaves the track's cells as they are (TRACK: NOT COVERED) says so in the status line, with how many. The
      editor's texts MsgBedObjects and MsgBedBand, missing in every pack, are there now.
  131. names in mod tables (`mods_merge.h`, `tools/res_tool.py`, `docs/MODDING-constants.md`, mods.md "Names in a
      cell"; a modder's question on Discord, 2026-12-03): the columns that are engine lists took only numbers -
      `spriteType` 0x4, `flags` 0x2800. They take names now, several joined by `|` or `+`: `U_Unit`, `B_Engine`,
      `P_Gamma|P_SkipMapEd`, a weapon's `kind`, `flags` and `behave` (`beh_aggressive`), and the animations' other
      header names (`HIT`, `LINK`, `CLASH`). The names are the ones RESTool shows (the maintainer's word: a modder who
      knows that tool reads ours as they are), the game's header's (`export.lgc`) where it has none; the header's
      spellings and our older plain ones (`OWN_COLOURS`) are read too, in any case. Numbers still work. A name that is
      not on the list leaves the mod out, and `logs\mods.txt` gives the row, the column and the names it takes.
      `res_tool.py unpack` writes the names, and `pack` gives back the same bytes; `map_tool.py` and `patch_data.py`
      read a class in any spelling (the built game's files are the same as before); the two example mods are
      written with the names. A table's header also takes RESTool's column names where they are the same single
      field (`MaxHP`, `NWeapon`). The constants page says for each bit and each column whether the engine confirms
      its meaning.
  132. RESTool's files as an option for mods (`mods_merge.h` `read_restool`, `tools/res_tool.py`, mods.md "RESTool's
      files", MODDING.md "If you come from RESTool"; the maintainer's word on Discord, 2026-12-03): a mod may hold
      `OBJ.ini`, `WEAP.ini`, `SFX.ini` and `CNST.ini` as RESTool writes them, instead of its tables or beside them.
      Numbers there are the game's own, what a mod adds it names (`NVid=car`, `;-------------------------car_gun`),
      `WEAP.ini` is read by place (its names from `MaxAmmo` on sit one place off for Locoland), and a mistake leaves
      the mod out with the file, the line and the field in `logs\mods.txt`, as the tables' do. `res_tool.py
      restool-unpack` writes the game's data in that layout and `restool-pack` reads it back: compared with RESTool's
      own Unpack of the Steam game's `objects.res`, the four files are the same byte for byte under our own text at
      their tops, and read back they give the same `objects.res`. The example mortar-test, rewritten so, was built in
      a factory in the rig as its tables' form is.
  133. the ground under laid track levelled by hand (`editor_edit.cpp` `level_under_track`, `tools/map_tool.py`
      `track`, editor-ground.md "The gravel bed in the Track tool"; the maintainer's map of 2026-12-03, "tracks can fall
      out a little on the bends"): PAINT BED's row has LEVEL THE GROUND UNDER IT - the ground under every rail of the map
      put at the rails' level the way new track lays it since 130 (raised where a rail stands over it), one undo step,
      the message saying how many cells. Gravel beds over ground that changed cell by cell showed their embankment torn
      and sticking out at the bends; after it they are an even band. Laid on level ground, all eight curves' beds end
      flush - the points were the ground's, not the beds'. map_tool.py's `track` lays the ground the same way.
  134. the mods a map really uses (`mods_merge.h` `map_mods`, `tools/res_tool.py`, `mods.cpp`, `editor.cpp`,
      `editor_exchange.cpp`, mods.md "The mods a map uses"; the maintainer's request of 2026-12-03): Export map packed
      whatever lay in the map's mods folder - a mod tried once and thrown out went along with every copy of the map -
      and nothing in the editor said which mod a thing came from. Now every save works out the mods the map uses: those
      with an object on it, those its script names (the car to bring, a factory's list, an arrival ...), and what they
      require. The status line and the SAVED box name them, with one more line when one of them is nowhere as files;
      nothing is asked. The export packs exactly those, each once, from its newest copy, and its message names the mods
      of the map's folder it left out (they stay in the folder). A mod that only changes the game's values is never
      packed by itself; put into the map's folder by hand, it is kept. An object's panel, the hint under the cursor and
      the palette name the mod a thing comes from. In all six packs.
  135. decals' shadows baked with the rest (`editor_edit.cpp`, editor-ground.md "Shadows baked into the ground";
      a player's report on v0.2.14-beta.3, 2026-12-03: "some objects are not merged into shadow, grass bushes for
      example"). In the editor a decal (class 8: the bushes, grass tufts, flowers and stones of the Decals strip) is
      an object with a shadow of its own, live; in play the engine paints it into the ground's picture without a
      shadow (`GroundVid_BakeObject` 0x453420). INTO THE GROUND left the decals out, so after a bake their shadows
      stayed the only live ones - darker where they overlapped the baked shade, and gone in the level. A decal with a
      shadow now bakes like a plant or a stone, from a selection and map-wide; its shade stays in the ground in play,
      where the original had none. The game's own SHARED SHADOWS already took every shadow of layers 2 and 3, the
      decals' in the editor too.
  136. no shadow lights a sprite up (`shadow_stencil.cpp`, BUGS.md F41, engine.md "Shadows"; a player's picture of
      2026-12-03): the engine's shadow volume multiplies by x 0.643 and then x 1.56, and a sprite standing inside
      another object's volume (or its own) passed only the x 1.56 - trunks, grass and bushes in a forest or a thicket
      came out yellow-green, brighter than out of the shadow. With SHARED SHADOWS off the engine still draws every
      shadow as it did; its strips are drawn once more into a mask, and only where the mask says the lightening won
      is the picture taken back down (x 0.643: 1.56 x 0.643 = 1.004, the engine's own pair). Every other pixel stays
      the original's, the stacked darkening included. With SHARED SHADOWS on, the mask's lightening is not used: the
      one shade only darkens. LOCOFIX_SHADOW_CLAMP=0 leaves the original's lightening (for comparing).
  137. a mod's object turns as the cursor showed it (`mods_merge.h` `apply_mod`, `tools/res_tool.py`, `editor_edit.cpp`
      `frame_for`, `looks_of`; mods.md "Turning, shadow and where the object stands"; a modder's tree on Discord,
      2026-12-03: "object has rotation in editor on mouse, but after placement it got its frame set to 0"). A new type
      made only in `objects.tsv` has no animation rows, so its `STAND` has 0 frames a direction and the engine shows
      frame 0 whatever way it is turned; the editor's picture under the cursor counted at least one frame a direction
      and turned through the looks. Now the merge gives a new type with no frames in any animation `STAND 1` (one frame
      a direction, as the game's trees have; `logs\mods.txt` says so), and the preview and R / E take the engine's own
      tables, so what the cursor shows is what is placed, saved, loaded again and played. The game's own objects look as
      before: of its 760 types with a picture, only 14 shells and pieces of debris that the editor never offers would
      have been drawn differently. Checked in the rig with a test tree of five looks (mods.md "Turning, shadow and
      where the object stands"): placed in all five, saved, loaded and played the same.
  138. shadows for a mod's picture without them (`vid_shadow.h`, `mods.cpp` `make_shadows`, `tools/test_vid_shadow.cpp`;
      the same modder: "how are shadows configured?"). The engine draws a shadow only from outline points stored in each
      frame of a `.vid`; a picture from a tool that does not write them casts none. When a mod's own picture has no
      points but has its pixels' heights, LocoFix makes them as the game's own pictures have them (every third outline
      pixel, at its height) and gives the game that copy (`mods\.merged\shadows\`); the mod's file stays as it is. On
      the game's own pictures with their points taken away, the made ones fall where the authors' are in 284 of 288. A
      picture without heights still casts none, and `logs\mods.txt` says which is which. In the rig the test trees cast
      their shadows in the editor and in play.
  139. an invisible object casts no shadow (`view_culling.cpp`, BUGS.md F42; the maintainer's guess on Discord,
      2026-12-03, and a player's map with invisible mountains): the engine drew the shadow of an object it does
      not draw - a script's invisible object, an enemy's hidden mine -, and what stood in that shadow lit up.
      The shadows' loop now leaves such an object out, as the drawing of the layers always did.
  140. a mod brings its own ground textures (`editor_ground.cpp` `read_own_textures`, `mods.cpp` `mods_in_use`;
      a modder's request on Discord, 2026-12-03): the pictures of `mods\<id>\textures\` (or of a map's mod) of every
      mod in use come in the Paint tool's row after those of the shared `mods\textures\`, which works as before. A
      mod's texture is named `<id>:<file>` everywhere, so two mods' files of one name never clash, and its tip and the
      hint under the cursor say which mod it is from. The shared folder keeps its 32 pictures and 4 million pixels;
      the mods have 64 pictures and 4 million pixels of their own, at most 16 and a million a mod. A picture left out
      is named, with the reason, in `LocoFix.log` and `logs\mods.txt`. Painting writes pixels into the map's own
      picture, so a painted map needs neither the mod nor its pictures afterwards (mods.md "A mod's ground textures").
  141. the editor's wholes work on every map, and the editor's citadel has a grate in each of its four gates
      (`wholes.cpp`, `game/maps/script/wholes.lgc`, `gametact.lgc.patch`, `editor_edit.cpp` `make_pieces`; the
      maintainer, 2026-12-03: a citadel placed on mission 2's track never closed its gate). What a citadel,
      Charybdis, a fly nest, a crusher or Scylla does is script - the missions' own, and the runner the editor writes
      into its maps' scripts -, so on a map whose script the editor does not write (a campaign mission opened in the
      editor, Run the level's copy of it, the author's own script) they stood idle. The same code is now a common
      script too, called by `GameTact()`, which every mission calls; LocoFix switches each kind on as the level loads
      only when the map holds it and the map's script does not work that kind itself. Beside missions 4 and 18 a
      placed citadel or crusher works next to the authors' own (their citadels and crushers are told apart and left
      to their script, a crusher whose stands mission 4 removes at its start is made again from its drums); mission
      6's Charybdis, nests and Scyllas keep their kinds to its script, which the editor says when such a map is
      saved. An editor map of the template keeps its own runner alone. The citadel stands over two crossing tracks,
      four gates; the missions give it grates on the two southern ones, the editor now on all four (a citadel placed
      before gets them from its panel), and the gate raises all of them. A mission nobody edited compiles the common
      runner empty and plays as before (editor-ground.md "Wholes on any map").
  142. no read of the cursor before it exists (`mouse_coords.cpp`, BUGS.md F43; the Linux tests of 2026-12-03):
      the mouse handling moves the game's cursor on every mouse position the window gets, but at the start the
      window is up before the cursor is made, and a position then read through an empty pointer. The system
      swallowed the fault and the game went on (Wine logged it three times a start); an emulator on an ARM phone
      did not, and the game hung there. On Windows it did not happen in the test rig (the window gets no mouse
      position that early). The cursor is now moved only when it exists; once it does, nothing changes.
  143. a mod's sizes from its picture (`vid_sizes.h`, `mods_merge.h` `apply_mod`, `tools/res_tool.py` `picture_sizes`;
      mods.md "Sizes from the picture"; the modder of the tree, Discord 2026-12-03: "calculate bounds from the sprite
      itself if they are not defined (for example have value, like, -1), same as shadows?"). A new type of a mod that
      leaves `sizeX`, `sizeY` or `sizeZ` out - an empty cell, or `-1` (any number below 0), in `OBJ.ini` `SizeXYZ=` or
      `SizeXYZ=-1 -1 -1` - gets it from its picture as the game starts, each of the three on its own: the drawn width,
      two thirds of it for the depth, the tallest pixel's height (without heights, how far the picture reaches above
      its middle), the middle value over the looks it stands in. A size the modder wrote stays, and a row that changes
      one of the game's types is never measured. On the game's own trees, bushes and decorations the measure lands on
      average a quarter or less away from the authors' numbers, a little larger, as it covers the whole picture. A
      picture that cannot be measured gives a bush's 30 20 30; nothing is refused. `logs\mods.txt` says for each type
      what it took ("sizetest:tree: sizes 33 22 66 from its picture vid\tree5.vid").
  144. the licence texts in the game folder (`tools/build.py` `NOTICES`, `tools/release.py`; the maintainer,
      2026-12-03): every built and installed game has `OpenLocoland-LICENSE.txt` - our licence, the GPLv3 of the
      repository's `LICENSE`, which covers our work only, under a name that says whose it is - and
      `dgVoodoo2-NOTICE.txt`, dgVoodoo2's own terms from `external/dgVoodoo2/NOTICE.md`, beside its DLLs. Both are
      the repository's texts as they are, copied by the build; Setup carries them in its payload, records them as
      its own files and removes them with the rest on Uninstall. The original game's own `license.txt` or
      `readme.txt` of some editions stays in the game's folder, as before (release.md "The package's shape").
  145. the players' campaigns are played (`campaigns.cpp`, `game/maps/menu.lgc.patch`, `initdefault.lgc.patch`,
      `menuend.lgc.patch`; the maintainer, 2026-12-03: the first mission of the campaign Alternative Story, the map
      Shen-Ka-Doo by owczar, properly fixed, about ten missions planned). CUSTOM CAMPAIGNS of the OPENLOCOLAND
      page was a text page saying there were none; it lists the campaigns - a folder of `maps\` with a
      `campaign.ini`, its maps in subfolders - and opens one as the game's strategic map shows its missions
      (the maintainer's wishes of the same evening): a point a mission on one line winding freely across the
      map as the game's does, generated from the number of missions (up to 100, 20 a page, the pages sharing them
      evenly) and the campaign's name - the same shape at every start, another for another campaign -, with the
      game's looks - won, the next one lit, not open yet -, a ring for a place not made yet, the mission's name
      in the point's mouse tip (placed so it covers neither the point nor the line under the map, and as little of
      the way and the other points as there is room for), the author, the state
      and the editor's icon on the line under the map, the progress in the button bar, NOT THERE for a map
      missing from its folder (the rest of the campaign plays). A mission starts from its briefing as a
      custom map; its win sets the player's progress `c<player>_<campaign>` beside the game's values (the
      game's campaign, scores, rank and hall of fame untouched) and opens the next mission; a win, a loss or
      Esc's exit come back to the campaign's page. A deleted player's progress goes with it. The game ships
      Alternative Story with mission 1, owczar's map with the fixes of 2026-11-29 (formats.md "Campaigns"), its
      ground without the part that is mission 1's own picture, which the build takes from the player's copy
      (formats.md "A ground on a campaign mission's ground"). The thanks name owczar.
  146. an object type of no directions no longer crashes the game as it loads (`vid_record.cpp`, BUGS.md F44;
      `mods_merge.h` `apply_mod`, `tools/res_tool.py`; a modder's test mod on Discord, 2026-12-03, "will instantly
      crash the game"): `Vid_Read` divided 128 by the record's `nDir`, so a type of `nDir` 0 - a mod's, or a map's own
      record - ended the game with a division by zero at 0x44e145 before its window showed. A record of `nDir` below 1
      is now read as one direction, with a line in `LocoFix.log` naming the type; a negative `weaponIndex` takes
      weapon 0 as an index past the last one always did, instead of pointing before the weapons. The mods' merge gives
      a mod's new type of `nDir` below 1, or with none given, 1 ("test-plants:sea_waves: nDir 0: one direction taken"
      in `logs\mods.txt`), and leaves a type it does not add as it is ("a:102: nDir 0 in objects.tsv:6 is below 1 - its
      nDir 8 kept"); nothing is refused. Every record of `nDir` 1 or more reads as before.
  147. the enemy's trains of the missions behave as in the original again (`briefing_pages.cpp`, issue 27; a player's
      report on mission 4, CITADEL, and the maintainer's own game): from v0.2.14-beta.3 every enemy train of a
      mission rushed at the player's train from the start - with the player idle, mission 2 or 4 was lost within
      three minutes in three of nine runs - or, on a map with an enemy repair point, only drove to and from the repair point instead of patrolling
      (mission 3). The briefing's pages (114) had taken the script function number 212 for
      `BriefingPages`, but 212 is the engine's `TrainProperty`, which the enemy's train tactics (`trainstact.lgc`)
      ask for every train's health, ammunition and speed: LocoFix answered it instead of the engine, every train read
      0, and the tactics took every train for an empty wreck - to ram the nearest train of the player, or to repair.
      `BriefingPages` is 215 now and 212 the engine's again; `tools\test_script_externs.py` (in CI) refuses a script
      function of ours on a number the engine implements (engine.md "LocoFix's own script functions"). It touched
      the 19 missions whose enemy trains `TrainsTact` drives (all but 6) in v0.2.14-beta.3 and beta.4. Checked in
      the test rig with the recorder (working.md "A record of a level's units"), the player idle, three runs each:
      missions 4 (4 min), 2 and 3 (2.5 min) behave on the fixed build as on v0.2.13 - the same patrols, stands and
      attacks, no train ramming -, where beta.3 and round 6 sent every enemy train to ram (2, 4) or to the repair
      point (3) within the first 30 s.
  148. the pumpkins in the editor (`editor_mission.cpp`, `editor_mission_panel.cpp`, `game/editor/palette.tsv`,
      editor-mission.md "Pumpkins", help page 46; the maintainer's wish of 2026-12-03): the plants of missions 4,
      10 and 11 that fly up half a minute after they grow, burst and grow again where their seeds fall are in the
      palette's UNITS, CREATURES as Pumpkin (VID 545, every pack names it), and Mission settings' page WORLD has
      PUMPKINS YES / NO and AT MOST, written as the missions' own `TYKVA_COUNT` (`ai_default_event.lgc`): off unless
      the author turns them on (NO is 0: they burst once without seeds and are gone; the template's script has the
      0 line), YES the limit, 20 at first - and on a map whose author placed none, a fifth of it sown at the start by the
      game's own seeds at random dry places. The campaign plays as before (a save in place does not write its script;
      its missions read as they play: 4, 10, 11 YES 20 / 5 / 20, the others the game's 20), and the original's
      mechanism is untouched. Checked in the test
      rig with a `Log()` line in each pumpkin handler of the box's copy of `ai_default_event.lgc`:
      three pumpkins placed on the sandbox, saved, run for about four minutes - with no define (20) 6, 11, then 8-12;
      AT MOST 8 (`#define TYKVA_COUNT 8`) 2-4; 40: 12, 22, then 17-22; NO: the three flew at 32 s and nothing more
      happened in the next three and a half minutes. Each read back into the window as set; mission 4 played as it
      did before (4 pumpkins, 11 at 35 s, then 8-11 with the limit 20, before and after). The palette's search
      finds it by "pumpkin", "dynia" and "rbis" (of Kürbis) in English, Polish and German at 1024 x 768 and
      1920 x 1080; two picked so and placed by hand grew to 5, then 9-10 in three minutes of play. The window's
      new rows checked at 1024 x 768 and 1920 x 1080 in Polish, English and German (on mission 4, with its
      fliers' extra row, too); clicked: NO, YES, AT MOST + + saved as `#define TYKVA_COUNT 22`.
      Until now the pumpkin was in no group of the palette (`palette.tsv` is a list made by hand, and 545 was
      not on it), so neither "pumpkin" nor 545 found anything; a pumpkin is one type that grows from a bud a few
      pixels wide to the big orange one over its half minute (545's 30 frames), so it is offered once, its icon
      the grown frame - the take-off, the seed and the burst's bits are moments of the flight and are not offered.
      With NO the default and YES sowing (the same day), checked again on the sandbox: nothing set - the three placed flew at
      32 s and none came back; YES with none placed - `PUMPKINS: 4 grown from 4 seeds` within 5 s, then 8-11; YES with three
      placed - none sown, 3, 8, then 8-11; mission 4 - 4, 12 at 35 s, then 10-11, no sowing line.
  149. a car placed in the editor joins a train only when put right at its end (`editor_edit.cpp`
      `PLACE_COUPLE_REACH`, `END_SNAP`; editor-ground.md "Trains, the vehicles' palette, patrols"; the maintainer,
      2026-12-03: "it snaps to the train from half a metre, that is definitely too far", and after a first cut to
      72 px, with two pictures: "still too far - the most as in the picture beside it", the car put touching the
      train's last car). Since change 97 a car put on the track went to the free end of a train met within 140 px
      along the rails and was coupled there, so it jumped up to two cars' length from where it was put. The reach
      is 36 px now (it was 70 before change 97): the car put down at the train's end with a quarter of a car between
      them at most, their middles about 60 px apart; the other way - the cursor beside a train's free end on the
      screen - 32 px instead of 60. A car put further away stands alone where it was put; C or the panel's COUPLE
      still bring a train from up to 300 px. In the test rig on POLIGON, with the reach at 72, a gun car clicked
      60, 110 and 135 px from an engine's middle: the old build coupled all three (30, 83 and 111 px along the
      rails, the last one moved 88 px), the new one coupled the first and left the other two where they were
      clicked.
  150. a car placed in the editor keeps the army chosen for it (`editor_edit.cpp` `couples_with`, `plan_car_at`;
      editor-ground.md "Trains, the vehicles' palette, patrols"; the maintainer, 2026-12-03: "switching the colour
      stopped working for the choice of the army of the object being placed"). A car put by a train's free end was
      coupled to that train and took its army, whatever the palette's ARMY row, A or the bar's marker said, and the
      picture under the cursor showed the train's colours - his log has an enemy gun car (VID 20) and an enemy gear
      platform put behind his own engine and placed as his own, green. With the reach of 140 px of change 97 nearly
      every car put on a track with trains did. Now a car couples only to a train of the army it is placed with; by a
      train of another army it stands alone in its own (the status line: "Gun: placed as enemy - not coupled to the
      train of VID 25 (ours)"), and a spot on that train's end car is refused. A mod's car built on a game's car wears
      the armies' colours as that car does (its picture is the game's, shared; its own gun follows VID 5) - that part
      worked and still does. In the test rig (sandbox terrain, 1920 x 1080 and 1024 x 768, the example mortar-test):
      before, an enemy mortar car of the mod placed 50 px behind our engine and mortar car was coupled and green
      under the cursor and placed; after, an enemy gun car (VID 20) and an enemy mod car put there stood alone and red,
      an enemy mod car put by them coupled to them, an own one by the enemy's stood alone and green, and with the
      player's side RED (Mission settings) the own cars were red and the enemy's green, under the cursor, placed and
      in play.
  152. painting and the ground's height without the stutter (`editor_ground.cpp`, `editor_edit.cpp`; editor-ground.md
      "What a brush costs"; the maintainer, 2026-12-03: "when you wave the painting around it lags a little", "raising
      the ground the same"). A Paint dab worked every pixel of its circle out from scratch through some twenty calls into
      the C library (47 ms for the 200 px brush in the test rig), and the dabs ran in the mouse's own messages, which the
      game takes all before it draws: a big brush waved over the map drew no frame until the mouse stopped. The Ground
      height tool's relief spent 41 ms a frame with radius 12. Now the arithmetic is done without the calls, a stroke
      keeps each pixel's colours once worked out, the mouse moves are painted a frame at a time, and the relief reads the
      GRID down a column once: the 200 px brush paints at the idle frame rate (a dab 10 ms in the rig), radius 12 raises
      at 17 ms a frame instead of 48. The brush, its shape and strength, the history's steps and what is saved are the
      same - the saved picture and GRID of the same scripted strokes byte for byte as before. A second round for a big
      screen: at 1920 x 1080 the same drag crosses twice the map and lays twice the dabs a second, and the 200 px brush
      still took 37-72 ms a frame against an idle of 14-18 - each dab paid, beside the colour, its pixels' weight (two
      divisions), a look-up of the kept colours with its checks and the land's point read from the GRID. A dab now walks
      its square in a loop of its own, with the weights from a table of the brush and the land's point kept with the
      colours, and the Ground height tool redraws a column only in the rows where its own changed ground shows: Paint
      200 px at 1920 x 1080 29.5 -> 16.1 ms median at an idle of 12-14 in the rig (a dab 9.8 -> 3.1 ms); the saved picture
      and GRID again byte for byte as before. Raise at 1920 x 1080 and a table of two rounds were still being measured
      when this was written.
  153. a region's level can be raised and lowered in the editor (`editor_edit.cpp` `region_level`, the region's
      panel; editor-ground.md; the maintainer, 2026-12-03: "where is the higher / lower option?"). A region's fog lay
      at the level of the ground the region was made on, and the only way to another level was to drag the region
      onto other ground: its panel had no row for it, and PgUp / PgDn answered that a region's height is its
      water's or fog's level. The panel has the other objects' HEIGHT row now - LOWER and RAISE, 4 levels a click,
      PgUp and PgDn the same - which moves the region's level and its fog's two levels together, one step of the
      history each; the rectangle stays where it is on the screen. In the test rig on POLIGON: a region made at
      level 70 with MIST (fog 50-80), RAISE three times - level 82, fog 62-92 -, LOWER once - 78, fog 58-88; PgDn
      from 70 to 66. No new texts: the row and its words are the ones the other objects have. ON THE GROUND and
      Home put the level back at the ground's (82 to 70 in the rig, the fog 50-80 again), a fog over the whole map
      moves the same way, and a map saved and opened again has the region as it was set (level 78, fog 58-88; the
      mist seen in Run the level). The splash region of water or lava takes its water with it: in mission 15,
      PgUp on the sheet's region moved the region from 22 to 26 and the 430 tiles of light water from 21 to 25;
      on POLIGON a lake dragged with the Water and lava tool (9 tiles, 8 bubble generators, its region over the
      lake only) went from 50 to 54 to 58 and back to 54 with PgUp / PgDn on its region - the tiles, the
      generators and the region together -, each one step of the history.
  154. a dragged selection is seen where it will lie while it is dragged (`editor_edit.cpp` "the picture of a drag",
      `DragShowScene`, `view_culling.cpp`, `zoom_view.cpp`; editor-objects.md "The picture of a drag"; the
      maintainer, 2026-12-03, after a box with WITH RAILS: "wasn't dragging WITH RAILS supposed to show everything as
      it moves?"). Since change 113 the rails, the trains and what keeps to the track stayed where
      they were until the button was let go - only their corner marks went with the cursor - and then jumped. Now
      every part is drawn where the drop will put it while the button is held: a block with rails on the lattice and at
      the height the drop lays it, the trains on it, its bridge pieces, buildings and push lines with it; without rails
      each train where the drop lays it on the track and the factories, repair points, posts and mines where they snap.
      Nothing of the map is changed for it: each part's shown place is put into it only while the engine draws the
      scene, so the engine draws it there, shadow and all, and not where it stood; the drop is the same code as before -
      the same result, one step of the history, the same status line. Esc or the right button while the left one is held now cancel the
      drag - everything back where it was, nothing in the history (Esc let it go there and opened the Menu before, the
      right button did nothing). In the test rig on POLIGON (English, 1024 x 768 and 1920 x
      1080): a box with WITH RAILS over a repair point, its track, a train of two, a post and a bridge piece, held in
      mid-drag - all of it drawn at +142,+75 on the lattice, the old place empty - and let go: "moved with the track by
      +142,+75", the same places; the same objects with OBJECTS: the train on the track 284 px to the right, the repair
      point and the post snapped to it, as the drop then put them; Esc and the right button in mid-drag: all back, no
      step. The same scripted drags let go and saved by the build before and after the change: the same objects, places,
      directions and script; only the memory addresses the map keeps for the objects and the cars' couplings differ.
  155. Mission settings in two columns (`editor_mission_panel.cpp`, `editor_rows.h` `quiet` / `kind`, `editor.cpp` step H;
      editor-mission.md "The two columns and the parts"; the maintainer's wish of 2026-12-03, his frames on the WORLD
      page): on every page the labels keep their column and what a row offers starts at the values' column - one place
      a page, after its longest label - and wraps there, never back under the labels; a choice wider than the column
      gets a line of its own ending at the frame (none is, in any pack); names, typed lines and notes wrap at their
      spaces; the long texts' previews are excerpts in the values' column. A page that no longer fits goes on to a
      next part (`[<] n / m [>]` on its last line; the strip counts every part, the keys and the wheel go through them,
      the search goes to the part of its setting). The colour squares of the player's side are clickable too.
      Checked in the test rig by a dump of every drawn box per page and part (step H, with each box's kind and the
      window's columns) and a check of it (labels at their column, values in theirs, nothing past the frame or below
      the last line, no overlaps): all nine pages and their parts in all six packs at 1024 x 768 (the bare sandbox and
      one with the rising water, fliers, a car to bring and four start trains), 1920 x 1080 and the interface twice as
      big - no failure; METEORITEN on the fourth line of the German weather clicked by its drawn box: `RAIN_TYPE 4`
      saved. 9 parts before in every pack; now 9-12 by pack and settings. The Arrivals and factory panels share
      `PanelRows` but not its new members, which are off for them (not run in the rig for this change).
  156. one army for everything placed in the editor (`editor_panel.cpp` `g_palette_army`; editor-ui.md "The bar's
      tools and the army placed"; the maintainer, 2026-12-03). The Vehicles palette kept an army row of its own
      (OURS at the start) beside the row of All objects, which the bar's factory, repair point, fort and mining
      plant follow, so the army placed changed by itself when one went from vehicles to another tool or back.
      There is one choice now for both palettes, the bar's buildings, the bar's marker and A; the Vehicles palette
      offers AS IN THE MISSIONS as well (its vehicles are ours then). In the test rig: the neutrals chosen with A
      while the Fort was the tool were the army of the mortar car picked next in Vehicles ("place: Mortar (VID
      25), army 2 (neutral)"), and the car picked AS IN THE MISSIONS was placed as ours.
  157. an update keeps the shortcuts the install has (`tools/installer.py` `kept_shortcuts`; release.md "What Setup
      does"; the maintainer, 2026-12-04: "a toggle for making the desktop shortcuts, as any self-respecting
      installer has"). Setup's window has had a box for the desktop and one for the Start menu, but the updates
      that show no choice - the launcher's Check for updates (`--auto`) and `--silent` - made both shortcuts anew
      every time, so a desktop unticked at the install, or shortcuts deleted by hand, came back with each update.
      An update now leaves each place as the install has it: a place has its shortcuts when the install's record
      lists one there that is still there. A first install offers both as before, the window's boxes show the
      chosen folder's state, and `--no-shortcuts` still makes none. In a fresh box of the test rig, the
      shortcuts going into a folder of the test: first install 2 + 2; the desktop's deleted, update `--silent`
      0 + 2; update through the window (`--auto`) 0 + 2; the menu's deleted too, update 0 + 0; another folder
      installed with `--no-shortcuts` 0 + 0, updated without the option 0 + 0.
  158. Setup carries only what an install runs (`tools/release.py` `collect`, `install_modules`; release.md
      "Built by GitHub Actions", step 3). The whole `tools\` folder used to be packed, so Setup unpacked the
      developers' files too at every start: the test rig's PowerShell scripts, the tests, the Ghidra scripts.
      An install never ran them, but an antivirus's sandbox sees them: Kaspersky's reported a PowerShell
      detection for the Setup of v0.2.14-beta.5 (2026-12-04). Now `tools\` in Setup is the installer's own
      modules, `tools\icon` and `tools\editions`, and `game\`'s two developers' `.cmd` helpers stay out.
      The payload is carried as one `payload.zip`, unpacked by the installer at its start
      (`release.pack_payload`, `installer.unpack_payload`), and the frozen Python leaves out what an install
      never uses (OpenSSL, Pillow's AVIF / WebP / colour management / FreeType, Tcl's time zone files):
      Setup is 25.2 MB instead of 33.5 MB. On VirusTotal the build with the zipped payload is the first one
      Kaspersky does not name HEUR:Trojan.Win32.Generic (release.md, step 4, has the test builds). In a
      fresh box of the test rig it installs as before (the same install log, the edition recognised,
      mission 1 plays).
  159. the height keys move every object of a selection of several (`editor_edit.cpp` `lift_several`, called by
      `lift`; editor-objects.md "Several objects at once"; paulevs on Discord, 2026-12-04: "If you select several
      objects and try to move them up/down then the only one of them will be moved"). PgUp / PgDn and Home acted on
      the object clicked last and its guns only, though a drag, Shift+arrows and Del took the whole selection. Now
      they raise or lower every object of the selection that can be lifted by the same step, each with its guns and
      pieces and within its own limits, and Home puts each on the ground under itself - one step of the history. The
      train cars, the rails, the objects the game always puts on the ground and the regions stay where they are,
      without a refusal, and the status line says how many moved and how many stayed (three new texts, in every
      pack). With one object selected nothing changed. A right click on a selected object still opens that object's
      panel alone and ends the selection, so the panel's HEIGHT row moves that one object. Checked in the rig on
      POLIGON: 6 bushes boxed - PgUp x5 "moved 6 objects by +4 in height (one undo)" each, Shift+PgDn -16, one Ctrl+Z
      undid the step (and ended the selection, as an undo does), Home "put 6 objects on the ground"; one bush alone
      4 / 8 / 0 above the ground as before; a fort and bushes - the fort's two guns rose with it in their sockets
      (saved map); 3 bushes, a post, a train of 2 cars, 14 rails and a region boxed WITH RAILS - 4 moved, 17 stay;
      a bush already at 400 not moved and not counted. The status line fits in all six packs at 1024x768.
      Not checked: a mining plant, Shift+wheel (in the Select tool it turns).
  160. a mod's linked parts in the editor's palette (`mod_icons.h` `palette_layers`, `palette_cell`; `mods.cpp`
      `plan_icons`, `write_icons`, `mods_palette_frame`; mods.md "Icons"; paulevs on Discord, 2026-12-04: "Custom VIDs
      have incorrect attached VID placement in editor icons"). A type linked on another of a mod's types (`linkNvid`:
      the flowers on his orange tree, a part of its own) gets no icon of the state bar's atlas - it shows as its host -
      but stood in the palette (group MODS unless `palette.tsv` leaves it out with `-`) with no frame of the palette's
      atlas either, and the palette then drew its sprite as it is (`editor_panel.cpp` `palette_draw_icon`): at full
      size, the middle of its box on the cell's middle, over the cell's frame and into the neighbouring cells - the
      flowers below and to the right of the tree, partly in the next cell, and the place different from one picture
      to another and with the interface's size. The host's own cell showed its picture alone. Now every type the
      palette offers has a cell of the palette's atlas (a type without an icon of the state bar gets one there
      alone, after the icons), and a type that is not a car shows over its first picture what the engine links to it
      on the map, at its offset, the whole fitted into the cell, so nothing is drawn outside a cell. The game's
      objects, the example mods (they leave their linked types out) and every mod type with nothing linked on it
      look as before. Checked in the rig: with the example mods every file of mods\.merged (the six atlases,
      objects.res, numbers.tsv) is byte for byte the one of the build before; with mortar-test's "-" row taken out
      the gun car's gun (car_gun) gets "palette icon 352" in mods.txt and a cell of its own in the palette, where
      before it was drawn at its own size over the cell's edge. A test mod of trees with a gear linked forward, up,
      to each side and hidden: each palette cell shows the gear where the map does (a positive side offset goes up
      the screen behind the host and is drawn under it), the hidden one not at all, every cell inside its frame at
      x1, x2 and x3; a linked part offered in a GroupTrain group gets a fitted cell in the factory panel and Train
      arrivals; the game's own objects' cells are the same pixels as before. Not checked: an object placed in another
      direction, Train arrivals at x2 / x3, the reporter's own mod.
  161. Setup's window does not close while it installs (`tools/installer.py` `Installer.close`, the window's close box
      and the CLOSE button): until now the close box ended Setup at once with exit code 0 and its install thread with
      it, the game half copied and the work folder `.openlocoland-setup` left (the next run finishes such an install);
      found by the release gate in the test rig, closing the window during an update. Now a message in the window's
      language says to wait until it has finished, and the window stays.
  162. Shen-Ka-Doo's texts (Alternative Story's mission 1; `game/maps.new/alternative_story/SHEN-KA-DOO/`) follow
      the map as it now plays and are in every pack: the briefing keeps owczar's words and says that we come tonight (the
      map starts at night), that our trains from the south take the factory and repair depot there and that the enemy rebuilds its trains while its production
      stands; the objectives name the factory, which the win needs (all of the enemy's units, its factory among
      them). The briefing was hard-wrapped with words alone on a line, trailing spaces and 14 lines (the Esc menu's
      page holds 13); now 13 lines at most in every language, the objectives 2 lines (a third was pushed
      off the message lines by the arrival's message at once). The Polish, Czech, German, Hungarian and Russian
      copies are in `lang/<code>/game/briefings/alternative_story/SHEN-KA-DOO/`: `languages.py` `pack_path` shipped
      only `briefings/<map>/` and left a campaign's `<campaign>/<map>/` out of the pack (and out of `check_lang`).
      Checked in the rig in all six languages at 1024x768 and 1920x1080: the objectives at the start, the briefing
      page of the Esc menu and the win text.
  163. a repaired car keeps none of its fires (`repair_fire.cpp`, `BUGS.md` F45, engine.md "Fire on damaged
      cars"): a hook at `Object_SetHp` (0x44a840) deletes, after a rise of the hp above half, every fire generator
      (VID 300, its ANI_WOUND child) the object still has linked of its own. The engine deletes one only, and a car
      taken from the player's army to another at 34-50 % of its hp (`Object_SetArmy`: an enemy repair point taking
      over the player's wagons) has two - repaired, it burned on at full hp (the maintainer's report of
      2026-12-06). Checked in the test rig on POLIGON (a gun wagon at 40 % taken to army 1 with the repair point
      beside it, driven through it): before, 100 % and one fire left; now none. A train damaged without a
      capture (in one step or in small hits) burns and is put out at the repair point as before.
  164. BACK TO THE EDITOR under the Esc menu's button bar (`game/maps/script/menutact.lgc.patch`, editor.md "Back
      to the editor"; the maintainer's wish of 2026-12-06): on the first page of a map played from the editor (the
      map's title, its briefing, CONTINUE GAME) the row stood on the text box's last line, just over the bar, and
      looked squeezed against the briefing's last line. It now stands outside the screen, on the riveted brass strip
      of the panel's frame under the bar, centred between the hand-wheel and the pipes, its green text outlined in
      the menu font's dark copy so it reads on the metal; a click on the lamp or the text goes back as before. The
      briefing's pages hold 14 lines again with the row too (13 since fix 114). The exit page's row (ABORT GAME)
      is as it was; a mission played from the menu shows no row.
  165. the player's capture flash on a map of the other sides (`editor_mission.cpp` `CaptureColour` in the arrivals'
      runner, the template, POLIGON and `map_tool.py`'s script; editor-mission.md; the maintainer's wish of
      2026-12-06): a neutral factory or repair point taken by the player's train flashed green on every side. The
      game has two flashes of its own for a capture (`dBuildingCapture`): green when the player takes a fort or a
      mine, red (0x990000) when another army does. A map whose player plays the red side now shows the game's red
      one for the player's capture; green, yellow and black keep the green (no flash of the game's for those two -
      the maintainer decides). A map without PLAYER_SIDE compiles the old line, so the missions and older maps are as
      they were; a map gets it when it is saved again. Not yet checked in the game on screen; the forts' and mines'
      flashes (`dBuildingCapture`, shared with the missions) are as they were.
  166. Setup's button that starts the game asks Explorer to open `Locoland.exe` (`tools/installer.py`
      `start_game`), so the game is the shell's process and not Setup's child. Started as Setup's child
      (`os.startfile` from the frozen Setup), the game on the maintainer's computer loaded Windows' own
      `DDRAW.dll` from System32 instead of dgVoodoo's beside it, and the launcher's list of resolutions was empty
      (v0.2.14, 2026-12-06: `LocoFix.log` "DDraw.dll NOT the game folder's"; started from its shortcut the same
      install was fine). In a fresh box of the test rig both ways load dgVoodoo's - the fault was not
      reproduced there - and with the new way the game's parent process is Explorer (hidden options
      `--run-game` and `--run-game-child` for that test). Not yet confirmed on the computer that showed it.
  167. forts and mining plants flash by the side too (`game/maps/script/ai_default_event_inherit.lgc.patch`,
      `dBuildingCapture`; the maintainer: "they should not flash the old way"): the game flashes green (0x00ff00)
      when the player takes a fort or a mine and red (0x990000) when another army does. On a map whose player
      plays the red side (PLAYER_SIDE 1) the two are swapped: the player's capture red, the enemy's (army 1, which
      shows the green there) green; the neutrals' and the pirates' keep the red. Lines inside #ifdef PLAYER_SIDE, so
      the missions and every map without a player's side compile the game's own lines. Yellow and black keep the
      game's flashes until the maintainer chooses theirs.
  168. a side's capture flash tints the whole screen (`side_flash.cpp`; the maintainer: "the whole screen should
      flash red, not only the HUD - the same for yellow, black and green"): the game's flash only brightens
      (Graphics_BrightenRect, times 1 + colour), so a red one over grass read orange and only the grey bar read
      red. A script now asks for a tint with the colour's top byte, which the engine never reads: 0x01 - LocoFix
      first darkens the channels the colour leaves at 0 (Graphics_DarkenRect) by as much as the flash has risen,
      then brightens as before; 0x03 - only darkens, every channel (the black side). On our maps (CUSTOM_MAP) the
      player's capture of a factory or repair point (the arrivals' runner) and every capture of a fort or a
      mining plant (dBuildingCapture) flash in the colour the taking army shows - green 0x0100A000, red
      0x01A00000, yellow 0x01909000, black 0x03404040; the game's own flashes and the missions are as they were.
      Replaces the plain colours of 165 and 167.
  169. the game's folder is the working folder whatever starts it (`locofix.cpp` DllMain): Setup's Play button
      starts the game through Explorer (change 166), which left Explorer's folder (System32) as the working folder,
      so Locoland.cfg was not read and the launcher had no full screen box (its StartDialogIsFull; the maintainer's
      copy, 2026-12-06). LocoFix now sets the exe's folder first thing, as a double click in Explorer does, and
      LocoFix.log says when it had to. Checked in the test rig: started by Explorer's command line, as Setup's
      child and by Setup's Play button - the full screen box shown and dgVoodoo's DDraw.dll loaded in all three.
  170. BACK TO THE EDITOR on a plate of its own (`game/maps/script/menutact.lgc.patch`, EditorRowOnBriefing; the
      maintainer: "it stands loose, not in a place made for it"): under the Esc menu's button bar the row now sits
      in the editor's search field (VID 946, vid\946search.vid - the state bar's money plate made long: brass,
      rivets, a green read-out), centred on the row, between the frame (z 2220) and the lamp (2230). Checked in
      the test rig at 1920x1080 in English and Hungarian (the longest text fits in the read-out). Not checked:
      1024x768, the other packs, a click on the plate.
  171. a car placed at a train on a diagonal track is coupled as on a straight one (`editor_edit.cpp` `end_gap`,
      `plan_car_at`; the maintainer, 2026-12-06: the editor "does not understand that one adds a car to a diagonal
      train as to a level or upright one"). The walk along the rails stopped at a car's rail points - its ends'
      points and the points their links lead to, up to a whole link past its end - and a diagonal link is about 52
      in the links' measure, so on one side of a diagonal train a car clicked 70 px from the engine still coupled
      ("3 px along the rails") while on the other 56 px was too far. Now the car's own nearer end must be within
      PLACE_COUPLE_REACH. Checked in the test rig (an engine on Shen-Ka-Doo's diagonal run at 323,1128, a gun car
      clicked 44-70 px from it on both sides, each undone): coupled at 44-50 px on one side and 44 on the other, alone
      from 56 on both (before: 44-70 coupled on one side, 44-50 on the other); POLIGON's straight line as before (55
      coupled, 70 and 100 alone).
  172. IMPORT MAP and a delete icon on the main menu's CUSTOM MAPS page (`game/maps/menu.lgc.patch`, `custom_maps.cpp`
      externs 216 ImportCustomMap and 217 DeleteCustomMap, `editor.cpp` menu_import_map / menu_delete_map, VID 961 in
      game/objects.override - the player list's delete icon; amethyst on Discord, 2026-12-06: "I download a map to
      play it, not to check it in the editor"; the maintainer: two confirmations for a delete). IMPORT MAP stands in
      the button bar's middle field and takes a map package (.zip) as the editor's IMPORT MAP does, without its "open
      it in the editor" question; a map row (not POLIGON) has the delete icon left of its edit icon, which asks twice
      (No by default) and sends the folder to the Recycle Bin. Texts in every pack. Checked in the test rig: a
      player's package imported through the file dialog (maps\ProceduralMap, 10 files, on the page at once), and a
      map deleted after Yes, Yes (gone from maps\ and from the page).
  173. the red semaphore is red under the cursor before it is placed (`editor_edit.cpp` `draw_linked_in`, `frame_for`;
      the maintainer's report of 2026-12-09 on v0.2.15-beta.1: "while placing, the red light is green and not red", and
      a player's on Discord the same). The Place tool's preview drew every object in its standing look (`ANI_STAND`),
      so the bar's red semaphore (9) showed the green post, halo and light spot, while the post placed was red (its
      command 10,0,0,0, `ANI_STAND_OPEN`). The preview now draws the post, its halo (154) and its light spot (155) in the
      `ANI_STAND_OPEN` look, as `Object_SetAnimation` gives it to a placed red post's linked parts. Checked in the test
      rig on POLIGON at 1024x768 and 1920x1080, before and after (`semaphore.ps1`): the red entry's preview beside the
      track and away from it, turned with R / E through every way - green in every picture before, red in every one
      after; the green entry green both times; the red post placed red both times, saved with its command 10,0,0,0.
  174. a car placed at a train's end couples from the same distance at both ends, on every track (`editor_edit.cpp`
      `plan_car_at`, `plan_car`, `COUPLE_WALK`, `LAY_WALK`; editor-ground.md "Trains, the vehicles' palette, patrols"; the
      maintainer's report of 2026-12-09 on v0.2.15-beta.1: a train on a vertical track, the locomotive at the bottom -
      "coupling from every side must work the same and correctly, from the top it did not go"). Three causes: the walk
      along the rails went only PLACE_COUPLE_REACH (36) and meets a car at its rail points, which lie up to a link past
      its end (37.5 on a vertical track, 52 on a diagonal), so whether it met the train at all depended on where a point
      happened to lie; where it did not, END_SNAP's 32 px on the screen around the end took over, which on a vertical
      track is 48 along the rails; and a car coupled so far could stand on a rail point past the 80 the lay check walks
      and was refused ("a car would go onto another track or branch") and left alone. Now the walk goes a link farther
      each way and the train whose end is nearer is taken, the car's middle within 36 of that end (change 171's
      measure); the end at the cursor on the screen only for a train whose track the cursor is not on; the lay check
      walks a car and a link (104). Measured in the test rig (`couple16.ps1` on a map with four straight tracks, a train
      of three on each, either way, a gun car clicked every 4 - 5 px from 12 to 75 beyond each of the 16 ends, each
      undone; `couple16_table.py`): before, the farthest coupled click was 33 - 36 on the horizontal track, 33 / 45 and
      36 / 48 at the two ends of the vertical trains (cars at 38 - 48 matched and refused at the other end), 35 - 38 on
      the diagonals; after, 33 - 36 at every end, the nearest left alone 37 - 40, none refused. Not checked: a curve, a
      train ending at a junction, a car of another army near an end (the same walk decides it).
  175. the track's objects take the height of a raised track (`editor_edit.cpp` `track_object_z`, `onto_raised_level`,
      `Snap.track`; editor-objects.md "The track's objects on raised track"; a player on Discord, 2026-12-07: semaphores
      and the other rail objects "placed far away from actual rails", their height not to be changed). The factory, the
      repair point, the semaphores, the fort, the mining plant, the citadel, Charybdis, the crusher, Scylla and the mines
      took the ground's height wherever they snapped, and the cursor was read at the ground's level, so beside a ramp, a
      high line or rails on a bridge they stood on the ground under the track, a post went to the line's far side and a
      fort missed the line. Where the track runs more than 8 above the ground under it they now stand at its bed
      (placed, dragged, turned, dropped with a selection; the guns and pieces with them) and the cursor is read at its
      level; on track on the ground nothing changes. Checked in the test rig before and after on a map with a ramp and
      a raised line over two arched bridges (posts at 125 and 103 instead of 70, the fort on the line at 125 instead of
      loose on the ground, dragged along it over the bridges, the factory at 125; a post beside track on the ground at 70
      both times). Not checked: the citadel, Charybdis, the crusher, Scylla and the mines on raised track, a repair
      point turned there, an original mission's map.
  176. the players' campaigns have one place of their own, `maps\custom_story\<campaign>\` (the maintainer's
      decision and name for it, 2026-12-09: a campaign lay loose in `maps\` among the single custom maps;
      `campaigns.cpp`, `custom_maps.cpp`, `build.py` `new_maps` and `move_old_campaigns`, `languages.py`
      `pack_path`, `mods_merge.h` / `res_tool.py` `map_folders`; formats.md "Campaigns", "Campaigns at the old
      place"). Alternative Story is built and installed at `maps\custom_story\alternative_story\`, its map's paths
      and the packs' texts with it. A campaign a player copied to the old place (`maps\<campaign>\campaign.ini`) is
      still found and played from there, unless the new place has one of the same folder name. The progress
      stays: it is the player's by the campaign's folder name (`c<player>_<campaign>`), not its place. An update
      over v0.2.14 or v0.2.15-beta.1 removes the old `maps\alternative_story\` only when it holds nothing but the
      files Setup put there (the install's record) and the high score tables, which go to the new place first; a
      file of the player's keeps the old folder whole. `custom_story` is not a map on the custom maps page nor a
      name for one (`NameCampaigns`, every pack). The mods a campaign's map brings along (`<map>\mods\`) are found
      too - before, only those of a map at `maps\<map>\`. File > Play the map of a campaign's map opens its
      briefing and plays it: `EditorBriefing(1)` gives the map's file (the menu made it as `maps\<folder>\<folder>.map`,
      a single map's, which a campaign's map is not). Checked in the test rig: the page lists Alternative Story from
      the new place, mission 1's briefing in English and in Polish (the pack's text), the mission starts and a win
      records 1 / 10; a campaign copied to the old place is listed and its mission starts, a copy of Alternative
      Story left at the old place is not listed; the custom maps page lists POLIGON and a single map copied in by
      hand and no campaign folder; the editor opens the campaign's map, Run the level, BACK TO THE EDITOR, saves it
      as a single map (its paths its own, the campaign's files unchanged), Play the map (its briefing, the start,
      back to the editor); names of 64 and paths up to 259 characters load (formats.md). An update from the
      published v0.2.15-beta.1 Setup with mission 1 won: one Alternative Story, mission 1 still won, the old
      folder gone, the high score table byte for byte at the new place; with a file of the player's in the old
      folder: the folder kept whole, still one Alternative Story on the page.
  177. a train arrival comes in with the Arrivals panel's first car first, from any entry (the arrivals' runner of
      `editor_mission.cpp` and `map_tool.py`, `ArrivalNext`, `edit_arrival_ways`; the maintainer's report of
      2026-12-09: arrivals "should always come in the order set in the editor, not change their layout once the
      mission starts"). The engine laid an arrival's second car on either side of the first one, and the rest
      beyond it, so a train came in with its first car first or last - by the entry, and at one entry not the same
      each time. The editor now works the side out from the rails as it writes the map (the entry's way in, along
      its line, and whether the track goes on out of the map) and the runner makes the second car on the first
      one's outer half, where the engine lays it out of the map - or, where the track ends at the entry, makes the
      train from its last car. No car is made and taken away for it. Checked in the test rig, cars 5,20,25,85 at
      ten entries (Road to home past the west edge, the north-west corner and the east edge; foundry past the
      north-east corner): before, the locomotive came in last at six of the nine that brought a train; after,
      first at all ten. The enemy's, the neutrals' and the waves of a REPEAT in the same order, with their orders;
      an entry on the map with its line too; a factory's trains as before; the arrivals' list kept its order and
      numbers after a save and a load. A map saved before keeps its runner and the order it gave until it is saved
      again; Run the level writes the new one.
  178. a train's cars in the Arrivals panel and a factory's plan show four at once, scrolled by `[<] [>]` on the CARS:
      row (`editor_rows.cpp` `draw_train_cars`; the maintainer's report of 2026-12-09: "can the train's list be
      scrolled, can five cars be seen at once, is it readable" - with a car picked, two of five were shown): the
      strip's arrows stood at its two ends and took the room of two icons, so a train of five or more showed two
      cars, picked or not. Four is the limit beside the train's column and the picked car's (41 px icons in the
      panel's 46 characters); an arrow that can go no further is a plain mark, and the picked car always stays in
      view. Checked in the test rig on Road to home (trains of 1, 4, 5, 8 and 30 cars, an enemy factory's entry of
      8): two icons before, four after with a car picked or none, the arrows to the end and back; English at
      1024 x 768 and 1920 x 1080 at x2, German, Russian and Polish - no text of the cars' rows past the panel.
  179. a chain of the editor's Bridges tool is one level deck over falling ground (`editor_edit.cpp` `bridge_start`,
      `bridge_pieces`; a player on the project's Discord, 2026-12-09: "Bridges will follow terrain height in any
      mode"). AT THE TRACK away from a track took ABOVE GROUND's height - the lowest ground under the whole chain -, so
      the default mode's chain dragged from a bank over falling ground sank into the bank as it grew, and the footbridge
      put each piece on its own ground, loose planks stepping down a slope. Every chain is one level now. AT THE TRACK
      away from a track is ON THE GROUND (one height, the ground where the press is), but a footbridge's path over water
      lies on the water (13 over it, as l06's; the maintainer: "the water's level"); ABOVE GROUND is a mode of its own -
      over water the water's height (a bridge's deck 34 over it, a footbridge 13), over dry ground the lowest ground
      under the chain (the pillars on the ground, the missions' valley bridges). Bridges already on a map do not move.
      Checked in the test rig, the old and the new build on one trough dug in the sandbox, dry and with light water at
      40 in it (`editor-objects.md` "The bridges' heights"): all six bridges in AT THE TRACK at the bank's 70 (before:
      0, in the bank; the footbridge stepping 70 - 61 - 0); over the water the footbridge 13 over it in AT THE TRACK and
      ABOVE GROUND (before: 70 - 61 - 53), 776 and 191 in ABOVE GROUND 34 over it, ON THE GROUND the bank's height.
  180. `logs\mods.txt` names what a mod gives that does nothing (`mods_merge.h` `apply_mod`, `side_file_warnings`, the
      same in `res_tool.py`; dev/mods.md "Links the report checks"): a number in `linkNvid`, `childNvid`,
      `weaponIndex` or `sfx` that the game does not have, a weapon or a sound of the mod no row uses (with the mod's
      types named like it and the weapon each takes), and a name in palette.tsv, colours.tsv, events.tsv, a
      strings.ini's `[Units]` or `icons\` that is none of its types - a line each after the mod's, the mod still
      loaded. A modder's plants (2026-12-06) had their light's life time in a weapon no type took; the report now says
      so. `res_tool.py show <mod folder> <name>` prints one thing of a mod with every value's file and row ("One thing
      in one view"). Checked by `test_mods.py` (the case `dead-links`, C++ and Python word for word).
  181. `GetModVid("mod:name")` for any map's script (`mods.cpp` `mods_extern`, LocoFix's extern 228, declared in
      `export.lgc` by `game/maps/script/export.lgc.patch`; dev/mods.md "A mod's type in a map's script"; a modder on
      Discord, 2026-12-05): the number a mod's type has in this game now, 0 when no mod in use has it, so a script
      makes a mod's thing without its number written in. A name alone is taken when one mod in use has it. Such a call
      with its name as a text makes the mod one the map uses (`script_tags`, both languages; test_mods.py
      `use-getmodvid`). 228 is free of the engine's 122 (`test_script_externs.py`).
  182. A mod's things as JSON files, one per thing (`mod_json.h`, `mods_merge.h` `read_manifest` / `read_json`, the same
      in `res_tool.py`; dev/mods.md "One file per thing"; the plan of 2026-12-09 and its decisions; asked by a modder on
      Discord): `objects\<name>.json` with the type's fields, animations, palette and names and the parts it names
      written in place (its gun, the gun's weapon, what an animation throws, its sound), `weapons\` and `sounds\` for
      one that stands alone, `mod.json` instead of `mod.ini`. `"format": 1` in every file, comments and a trailing comma
      taken, an unknown key an error, `"base"` to start from a game's or another mod's thing, `"changes"` to change one,
      a part written in place left out of the palette unless it says otherwise, `scripts` kept for later. Each file
      becomes rows of the tables, so numbers, icons, names and maps work as with tables; a mistake names the file, the
      path in it (or the line and column) and leaves the mod out. `tools\mod_convert.py` writes tables as JSON and back
      (both examples and a modder's two plant mods give the same merged objects.res in all three forms);
      `tools\mod_fields.py` describes the fields once and makes `src\LocoFix\mod_fields.h` and the editors' JSON schemas
      (`docs\schema\`) from it, `res_tool.py` reads it (dev/mods.md "One description of the fields"). Tables, RESTool's
      files and `mod.ini` work as before. `test_mods.py`: JSON cases word for word in C++ and Python (a thing in one
      file, `base`, 34 mistakes, the manifest), MODDING.md's worked example, the round trips. A `"base"` may be a thing
      of the same mod too (in any of its files or tables; a circle of bases is a mistake naming the files), and a thing
      said twice inside one mod - its palette or a name in JSON and in palette.tsv or a strings.ini - is a mistake naming
      both places (dev/mods.md "One thing, one place"); a type's row twice in one side table is now said in the report.
      point turned there, an original mission's map (all checked under 176).
  183. a money crate and the posts of a line on raised track (`editor_edit.cpp` `plan_place`, `post_z`, `put_posts`; the
      maintainer's second look at 175, 2026-12-09). Checking the other objects of the track on a ramp and a raised line
      over bridges found two left out of 175: the money crate's cursor was still read at the ground's level, so over a
      line 55 high it found no rail point within 30 px and lay loose on the ground; and the posts a line puts beside the
      track (a factory's or repair point's, S, the Arrivals panel's entry, a building dragged with its posts) were made at
      the ground's height. Now the crate's cursor is read at the track's level as the others' and such posts stand as a
      post placed there. Checked in the test rig (before - main -, 175 and now): Charybdis, the
      crusher, the citadel, Scylla, the mine and a turned repair point at the bed of the raised lines (from 70 to 125)
      and on the ramps, the crate 9 over its rail point (before and with 175 loose at 74), the repair point's and
      factory's posts at 125 (before 70); l12 and l06 opened and saved with no edit: every object as it was (1600 and
      1412). Also checked: a red and a green semaphore placed on POLIGON and the level played - red and green in play,
      as with the build before these changes.
  184. a factory or a repair point placed onto the track stands so low that the track is seen running through it
      (`editor_edit.cpp` `BUILDING_UNDER_POINTS`, `building_vid`, `plan_place`, `plan_resnap`; editor-objects.md "The
      factory's and the repair point's height"; the maintainer, 2026-12-09: "the repair point and the factory should
      have the height at which the track is seen passing through them; on my maps I take care of it, and it would be
      better so by default"). They were placed at the ground's height, 6 under the rail points, the floor over the
      rails; now 18 under the points of their track, on the ground and on raised track alike - the value of his maps (17
      of the 32 buildings he set by hand: 12 under the ground beside track on the ground) and among the missions' (53
      buildings, 13 - 21 under the points). A building dragged or turned keeps its height against its track, so a map's
      buildings keep theirs; PgUp / PgDn and Home (the ground) as before; the missions unchanged. Checked in the test
      rig (before and after): a factory at a dead end and a repair point on the ground track at 58 (before 70),
      both on a line 55 high at 113 (before 70); the repair point lifted 8 with PgUp and dragged along the line kept 121,
      Home put it on the ground. Waits for the maintainer's look at the pictures (a look changed on purpose).
  185. the Arrivals panel's WHO row on one row in every pack (`editor_arrivals.cpp` `draw_who`): German WER:
      [UNSERE] [FEIND] [NEUTRAL] [PIRATEN] did not fit from the value column and took a second row, so a driving
      arrival's POINT: row ran 12 px into the button bar (the test rig's row check, seen while checking 174). The
      four armies now start a character after the label where they do not fit from the value column. Checked in
      the test rig at 1024 x 768: German, five arrivals, no row below the last one; English as before (the same
      places). A screen with a condition, NOT BEFORE, several waves and a point can still need more than its 13
      rows in every language (counted from the rows, not tried in the game) - not changed here.
  186. an arrival's first car comes first also from an entry on the map without a line and where the track out of
      the map is short (`editor_edit.cpp` `arrival_heading`, `edit_arrival_ways`; the arrivals' runner `ArrivalNext`;
      the maintainer, 2026-12-09: "have a look and fix them"). On the map nothing pushes the train, so "first" is the
      end ahead as it first goes: to its point (drives, patrols, the enemy's post), else (stays, attacks) towards the
      middle of the map. Past the edge without a line the track out has to take the whole train, else it is made
      from its last car into the map (a train of 20 at -213,-132 had come in with its first car in the middle).
      Checked in the test rig on Road to home without its trains (neutral arrivals): in the middle of a line, at a
      buffer stop, beside a switch, staying - each with its first car at the end it goes to; 20 cars at -213,-132
      and 4 at -159,329 whole, first car first.
  187. a car of an arrival that did not couple is taken away unseen (`restart.cpp` extern 218 `RemoveCar`): Destroy
      ran the engine's destructor with the script's events, so a lone car showed the game's TRAIN DESTROYED! (and ran
      UnitDestroy) once a second while it would not couple. Now its Delete runs with the World's script events off -
      no message, no sound, no count, no event; the rails and references as before. The rule stays the runner's:
      made again a second later, after 30 s the train goes as it is. Checked in the test rig: a build placing the
      second car where it could not couple, our trains at a buffer stop and at -213,-132 - a car taken away 60
      times in 30 s, no message on the screen; the build of the change took none away in any test.
  188. the census of the drawing calls and the choice of our own drawing layer (`draw_census.cpp`, `options.cpp`;
      engine.md "LocoFixDraw, our own drawing layer"; stage 0 of the plan for v0.2.15 to draw without dgVoodoo). In
      test mode, `DrawCalls` = 1 counts every DirectDraw and Direct3D 7 call of the engine and of LocoFix with the
      shape of the call into logs\draw_calls.txt and draw_frames.txt (off for players). The launcher's Graphics list
      has a fourth line, "LocoFixDraw (test)" (`GraphicsApi` 3; dgVoodoo.conf is then left alone; an older LocoFix reads
      3 as Automatic); with any other line nothing changes. Measured in the test rig with dgVoodoo: the menu, missions 1,
      13 and 18, the editor, 1024x768 and 1600x900 in a window - every method and call shape is listed in the control
      notes; not measured: full screen, a movie, the FPS counter, Alt+Tab.
  189. LocoFixDraw, our own DirectDraw 7 and Direct3D 7 on Direct3D 11 (`draw_layer.cpp`, `draw_ddraw.cpp`,
      `draw_device.cpp`, `draw_d3d11.cpp`, `draw_backend.h`, `draw_shaders.hlsl`; engine.md "LocoFixDraw, our own
      drawing layer"), chosen with the launcher's "LocoFixDraw (test)": the exe's two DDRAW imports go to LocoFix and the
      game draws without dgVoodoo, in a window or in full screen over the monitor (the mode stretched with its
      proportions, the mouse mapped to it, the cursor held in the picture).
      The rules dgVoodoo's picture follows are kept: 32-bit render targets, a lock that cuts to 16 bits and an unlock
      that puts back only the 2 x 2 blocks of the changed pixels, Blts into 16-bit surfaces cut on the card, 16-bit
      textures widened to 32 bits. Graphics card at feature level 10.0 or better, else WARP; the shaders
      compiled into the DLL at build time (`tools/build_locofix.py`, the SDK's fxc). Test mode: `LOCOFIX_TEST_FREEZE`,
      c40090 / c40091 (pictures of the layer), `DrawLayerWarp`. Checked in the test rig (held frames of the same
      game time, the game's own screenshots of both layers compared pixel by pixel): see the control notes of
      2026-12-09.
  190. LocoFixDraw: what the engine asks at start, a lost device, test helpers (`draw_ddraw.cpp`, `draw_layer.h`,
      `draw_d3d11.cpp`, `draw_layer.cpp`, `test.cpp`; engine.md "LocoFixDraw, our own drawing layer"). The exe's one
      request for the first `IDirectDraw` interface (`Graphics_InitDirectDraw` 0x414749) gets an object of the layer's
      own - its only user, the VID converter's DXT compression, is never reached - so `error.log` no longer says "GRAPH:
      0 Can't query interface"; `DDCAPS_GDI` reported as dgVoodoo does, so no "zm_nongdi" line either. Nothing on the
      screen changes (mission 1's held frame equal to the build before it in every pixel two runs agree on). A device
      the driver removes or resets is made again at the next present with every picture; the held frame of missions 1
      and 13 is the same pixel for pixel before and after (test mode c40092; a real removal cannot be made in the test
      rig). Test mode: c40093 the window's picture as shown, c40094 / c40095 / c40096 resize, minimise and restore the
      window, `LOCOFIX_TEST_SCREEN` a bigger monitor for the layer's mode list (2560x1440 full screen on the rig's
      1920x1080: the mode's picture scaled down, the mouse mapped to the mode's corners).
  191. the script compiler's code buffer (`script_buffer.cpp`; engine.md "The code buffer"): 1 MB instead of 256000
      bytes, and a script that would not fit is stopped with the compiler's own error before it writes past it - the
      engine checked the size only after the compile, so a bigger script wrote into the heap (a map of 522328 bytes of
      code crashed as it loaded). The buffer is pages of its own with reserved, never committed address space after
      them; the first write past the end faults there and becomes "1048576 bytes of code at most - the script is
      larger": a checked map (the editor, the custom maps' guard) is refused with that line and the game goes on.
      `maps\script\mods.lgc` (empty) is included by `gametact.lgc`, whose `GameTact()` calls `ModsTact()` only
      `#ifdef MODS_TACT`, both on lines that were there. Checked in the test rig: the 20 missions' LoadScript lines
      the same as before, the 522328-byte map loaded and played, a 1.2 MB one refused, the game at the menu.
  192. a mod's own script (`mod_scripts.h`, `mods_scripts.cpp`, `res_tool.py` `prepare_mod_scripts`; mods.md "A mod's
      script", MODDING.md "Your mod's own script"): `scripts\*.lgc` of a mod with `MapInit()` (once, at the first
      step of play) and `MapLoop()` (every step), run on the maps that use the mod and on no other - never on an
      original mission. Every name the mod declares is given the mod's prefix, so mods and maps never clash; a mod
      builds on another's script with `<id>::<name>`. Refused, with a line: includes of anything but its own files,
      extern, calls that read what differs between players' computers (keys, mouse, screen, files, registry,
      language, music, real time, the mods list). Each script is compiled with the template's mission at the first
      level load and with the map before each level; one that does not compile is left out alone (the mod's objects
      stay), said in logs\mods.txt with its file and line, and after the mod in the editor's "uses mods". The example
      `night-lamps`: lamps lit for the evening and the night on any map they stand on. Checked in the test rig: two
      maps and a players' campaign's map with the lamps and no line for the mod (the script started once, the lamps
      changed with the night), a map without the mod and the 20 missions (nothing joined, LoadScript lines the same),
      the launcher's Mods unticked (a line, the map plays), the editor's Run the level.
  193. a mod's script that runs away is stopped (`mods_scripts_guard.cpp`): the interpreter's jumps back and calls
      made by the mods' code are counted per step; past 1000000 the step's script ends, that mod's `MapLoop()` does not
      run again on the level, mods.txt names the mod and the function, and the map plays on. The map's own code is
      never counted. Checked in the test rig with a `while (1)` in a mod's `MapLoop`: stopped once (about 70 ms that
      step), the map played on. The cost, measured in one job of a loaded box: `main()` about 50 us a step with a mod
      walking every unit, 0-9 us more with the guard than without - within the noise; a map without mods' scripts the
      same either way.
  194. mods that build on other mods - optional and incompatible ones, a required mod's oldest version (`mods_merge.h` `apply_mods`, `read_manifest`;
      MODDING.md "Mods that build on other mods"): `optional=` / `"optional"` (loaded first when there, nothing fails
      when not; `#ifdef MOD_<id>` in a script), `incompatible=` / `"incompatible"` (the later of the two is left out),
      `requires=plants >= 1.2` / `"depends": ["plants >= 1.2"]` (that version or newer), and the order the mods were
      applied in, in logs\mods.txt.
  195. a side's capture flash as light as the game's own green (`side_flash.cpp`; the colour tables of the arrivals'
      runner - `editor_mission.cpp`, the template, POLIGON, `map_tool.py` - and of
      `ai_default_event_inherit.lgc.patch`; editor-mission.md "The flash by the side"; the maintainer, 2026-12-09:
      the game's flash was lighter and smoother, the sides' came in all at once): change 168 held the channels a
      side's colour leaves out down to 0.15 of their value within about 100 ms of the start and kept them there
      until 1.3 s, under a brightening of 0xA0 for every capture, so the screen filled with one colour at once (on
      grass 106/139/12 -> 248/20/0 for the red, 18/252/0 for the green, 18/26/0 for the black). Now the
      brightening is the engine's own, with its k and its integers, at the game's strength for the case (0x60 for
      a factory or repair point, as the missions' 0x006000; 0xff for a fort or mining plant, as 0x00ff00); the
      green side is the game's own flash; red and yellow hold the channels they leave out back by the brightening
      turned round, 1 / (1 + c k/256)^3, never below 0.6 of their value (`FLOOR`; 0.45 one step stronger), and the
      black side dims every channel the same way - so the tint grows with the brightening, frame by frame, and
      leaves with it. A map saved with change 168's colours flashes lighter too (its green with nothing held
      back). Checked in the test rig on an editor map of each side, the clock stepped 16 ms a frame: the
      player's capture of a factory and of a fort and another army's capture of the player's fort flash once
      each, in the taking army's colour, with the same frames under dgVoodoo and LocoFixDraw; the game's own
      flashes (0x006000, 0x00ff00, 0x990000) frame for frame as before, and mission 3's repair point flashes the
      plain 0x006000.
  196. the drawing and the sound take random numbers of their own, not the simulation's (`draw_random.cpp`,
      `rain.cpp`; engine.md "Random numbers"; the maintainer, 2026-12-09, for the multiplayer to come: the drawing gets
      its own random source, and a seeded run need not repeat today's sequence). The game had one `rand()` for both, so
      what was drawn and heard changed what the units did: the rain (more drops on a bigger view), the snow, the
      earthquake's shake, the sound (by the camera and the volume) and every health bar and unit number on the screen
      (and the loading frame, by how long the load took) took numbers the simulation would have had next. Now those
      callers have a generator of their own with the same arithmetic, seeded at each level load from the simulation's
      state; the missions' rules are the same, only which random numbers the simulation gets is new. Checked in the
      test rig with a fixed seed and a fixed 16 ms step (`working.md` "A record of a level's units"): before it two runs
      of one build parted at the first frame (the loading frame), and runs with rain, snow, an earthquake, every unit's
      bar or the sound parted by window size; since it mission 1 at 640x480, 800x600 and 1280x1024 with rain, snow
      (mission 16), an earthquake, every unit's bar, the sound on, a zoom in the middle, and under LocoFixDraw at 800x600
      and 1600x900, gives the same world frame for frame (game time, random state, every object but the interface's)
      over 25 s; the scripts' stack still holds the interface's screen positions (engine.md "Random numbers"). Rain, snow
      and the bars look as before (screenshots). Missions 3 and 16 load and run in the mission runner. Also found, not
      changed: the x87 precision differs between dgVoodoo and LocoFixDraw (engine.md).
      The interface's objects (state bar, side tiles, panels, message lines, mouse tip, route markers) take the
      drawing's numbers too, and the empty slots `Graphics_DrawVid`'s stand-in leaves in a layer list are taken back.
  197. the gateway of the drawing layers, LocoFixDraw the default (`draw_gateway.cpp`, `options.cpp`,
      `launcher_layout.cpp`, `report.cpp`, `perf.h`, `lang/*/language.ini`; engine.md "The gateway of the drawing
      layers"). One place answers the exe's two DDRAW imports: LocoFixDraw, or a layer the player put into
      `draw\<name>\` of the game folder (its DLLs and a `layer.ini` with the name to show), loaded by its full path;
      a `DDraw.dll` beside the exe; under Wine, Wine's own DirectDraw. The launcher's Graphics list shows LocoFixDraw
      first and each layer by its name, says once that another layer is somebody else's program running with the
      game's rights and that only LocoFixDraw is supported, and its "?" opens the guide's "Other drawing layers"
      (`DrawLayer` in the registry; the old `GraphicsApi` 1 / 2 - dgVoodoo2 on DirectX 11 / 12 - becomes
      `draw\dgVoodoo\` with that `OutputAPI` in its conf, everything else LocoFixDraw). With no Direct3D 11 device
      at all, LocoFixDraw says so and the game draws through the first layer of `draw\`, else Windows' own
      DirectDraw. The fixes that do dgVoodoo2's lock rule without a lock (58-61, 104, 106-108) give the locks back
      to the engine under a layer that is neither LocoFixDraw nor dgVoodoo2. `LocoFix.log` names the layer in use
      ("drawing layer: ..."), the problem report's summary the layers of `draw\`. Test mode: `DrawLayerFail` = 1 (no
      device), `LOCOFIX_TEST_LAUNCHER` = 1 (the Graphics list's lines and pictures of the launcher at OK).
  198. Setup carries no dgVoodoo2 (`build.py`, `installer.py`, `release.py`; release.md "The package's shape",
      build.md "Graphics and dgVoodoo"): a fresh install has no drawing layer but LocoFixDraw; an update of an install
      up to v0.2.14 moves its `DDraw.dll`, `D3DImm.dll`, `dgVoodoo.conf` and `dgVoodoo2-NOTICE.txt` from beside the
      exe into `draw\dgVoodoo\` with a `layer.ini`, so the player's picture of before stays a choice of the launcher;
      the exe's import then loads Windows' own `DDRAW.dll`, unused. A game installed as it is (another exe, no
      LocoFix) gets no layer: the dgVoodoo2 an older install put beside its exe stays there, and Setup's last line
      and the guide say to put one there. `build.py --dev` puts the repository's dgVoodoo2 (`external/dgVoodoo2`,
      its conf moved there from `game/`) into `draw\dgVoodoo\` for the test rig's comparisons; the licence file
      Setup ships is only `OpenLocoland-LICENSE.txt`. The guides (GUIDE.md, PRZEWODNIK.md) have "Other drawing
      layers", the README a line pointing to it.
  199. a sprite's run of no pixels draws nothing (`sprite_runs.cpp`, BUGS.md F46, engine.md "A run of no pixels"; a
      player's report on Discord, 2026-12-06: a black line beside a mod's object raised more than 128 above the ground).
      The engine drew one stray pixel for each run of 0 pixels in a sprite with heights: black, 128 below the object, at
      the end of every row of pictures whose exporter ends rows so - a line beside the object once it stands more than
      128 above what is behind it, with any mod's object of such pictures, tables or JSON, the sizes written or measured;
      and a few coloured dots by the game's mine 165 turned to direction 224 and by its volcano 290, whose pictures skip
      more than 255 pixels that way. The four drawing loops now leave such a run out. The picture of l09, l15, l18, l12
      and l13 changes by exactly those dots (BUGS.md F46 lists them), on the maintainer's word of 2026-12-09; nothing
      else of any picture changes. Test command 40097 switches the engine's own way back, so the same frame is taken
      both ways.
  200. the black side's capture flash in the violet of its icons (`side_flash.cpp` BLACK_VIOLET, BLACK_FLASH;
      editor-mission.md "The flash by the side"; the maintainer, 2026-12-09: "a dark violet, as for the icons"): the
      flash of the change before only dimmed the screen. The black side's icons in the state bar are violet
      (armyside.lgc's bar colour 0x1E450F; on the screen hue 285-294). A brightening only multiplies, and grass has
      almost no blue (12 of 255): a violet built as the red (the icons' hue, red and blue brightened, green held back)
      turns the grass pink-red and the light ground magenta. The dark violet brightens red little against blue
      (0x4000FF at the strength the script's colour gives, 0x60 for a factory or repair point, 0xff for a fort or
      mining plant) over every channel dimmed by the same curve as the holding back, to 0.6 (FLOOR), the green held
      back as well: the sand, the bar and glass show the icons' hue (sand 192/178/106 -> 207/65/238 at a fort's
      peak, hue 289), the grass goes dark (106/139/12 -> 120/49/55; at a factory's strength 77/49/16). BLACK_FLASH 1
      is the violet built as the red, 0 the dimming alone. The scripts' colours stay (0x03606060, 0x03ffffff); a map
      saved with the earlier black 0x03404040 flashes the same dark violet at strength 0x40, weaker than a factory's.
      Checked in the test rig, the clock stepped 16 ms a frame: the black player's capture of a factory and of a fort
      and the pirates' capture of a green player's fort flash once each, the same frames under dgVoodoo and
      LocoFixDraw; mission 3's repair point flash frame for frame as before. Not checked in the game: a map saved
      with 0x03404040.
  201. a mod's part can animate in step with the type it is linked on (`linked_phase.cpp`, `mods.cpp`
      `mods_in_step`, `mods_merge.h` and `res_tool.py` `in_step_lines`, `mod_fields.py` `OWN`; mods.md "A part in step
      with its parent", engine.md "Linked parts and their frames", MODDING.md "A light in step with its own lamp";
      asked on Discord, 2026-12-09: a buoy's blinking lamp and the pool of light linked under it out of step). Every
      object starts at a random frame of its `STAND`, and a linked part, an object of its own, at another random one.
      `syncWithParent` 1 on a mod's part type (a table column or a JSON key, described once in `mod_fields.py`; kept
      beside the game's record, never in `objects.res`) makes `Object_CreateLinked` (0x44aaf0, hooked at its entry)
      give the part its parent's phase: the frame as far into its animation as the parent's (modulo the part's
      count) and the parent's `updateTime`. Both move by the game time's multiples of their frame time, so with the
      same frame time and count they stay together; each parent keeps its own random start (or `P_OnePhase`'s first
      frame), so the pairs stay out of step with each other. The part's `rand()` calls are made as before and their
      results replaced: the random sequence, and every type that does not ask for it, are as they were.
      `logs\mods.txt` names each type given it, and a type nobody links ("it is nobody's part, so the value does
      nothing"); `LocoFix.log` says once per pair of types whether they stay in step (another frame time or a
      Primitive drifts). The example `examples\mods\blinking-post` (a post with a blinking lamp and its light, the
      pictures drawn by its `model\make_pictures.py`). `P_OnePhase` (0x1000000) is now documented from the code:
      no random start for every object of the type, and a region's tiles on one frame (`Region_Draw`).
      Checked in the test rig (the sandbox, four posts of the example): placed in the editor, after Run the level and
      after the map was saved and played with a fixed seed, every light blinks with its own lamp and the posts out of
      step with each other (object dumps: 160 of 160 pairs in step; the mod without the field on the build before
      it: 40 of 160, the posts' own frames the same in both); missions 1 and 8 with a fixed seed and a 16 ms step give
      the same frame record as the build before it, mission 1 also with the mod in use. Not checked in the game: a
      parent that changes its animation (shot, moving), a Primitive part, another frame time or count.
  202. the game's logic computes with the x87 control word it had in 2003 (`fpu_word.cpp`, `draw_device.cpp`; engine.md
      "The FPU's control word"; the maintainer, 2026-12-09: "establish the right one"). The exe asks DirectDraw for
      neither `DDSCL_FPUSETUP` nor `DDSCL_FPUPRESERVE`, so Direct3D 7 set single precision, round to nearest, all
      exceptions masked (0x007f) when the exe made its device, before any level, and left it - dgVoodoo2 does the same
      (0x027f just before its `CreateDevice`, 0x007f just after, never changed). LocoFixDraw left the C runtime's 0x027f
      (53 bits), and the same seeded run under the two layers parted at frame 171 of mission 1. Now LocoFixDraw's
      `CreateDevice` sets the word as Direct3D 7 did, and LocoFix puts 0x007f back for the logic at every turn of the
      game's loop and before every level load if anything left another one, whatever the layer. Nothing changes under
      dgVoodoo2. Checked in the test rig (mission 1, rain, 800x600, a fixed seed and step): the record under dgVoodoo2
      the same with the fix as without it over 50 s; under LocoFixDraw with the fix the same as under dgVoodoo2 over the
      whole run (before: parted at frame 171); missions 4 and 13 for 100-150 s at two sizes, a zoom and both layers,
      the same record. The picture under LocoFixDraw with and without the fix (a held frame of missions 1 and 13):
      no difference to the eye; by pixels the two differ about as much as two shots of one run do (water, clouds and
      smoke still move in a held frame), with thin lines along the cars' edges besides - not separated from that noise.
  203. the squall's wind is updated after the scene, not inside it (`logic_side.cpp`, `profile.cpp`; engine.md "What the
      game's logic may touch"). `Graphics_UpdateSquall` changes the wind that `Object_ComputeMove` drifts objects by,
      and the engine called it from inside `Graphics_DrawScene`; it is called right after the scene now, from the
      scene's call in the game loop - the same point of the step for every reader, so nothing changes in play, but
      the drawing writes nothing of the logic. Checked: mission 4 (15 of the 20 missions have random squalls) the same
      record with the call in the scene and after it over 140 s.
  204. `Class7_Action`'s shot at a point takes the ground's height, never the depth buffer's (`logic_side.cpp`,
      `BUGS.md` F47). No object of the game is of class 7, so no mission changes; a mod's object could have aimed by
      the picture.
  205. an object's flags start from 0 (`logic_side.cpp`, `BUGS.md` F48): bits 16-31 were heap leftovers, read by
      nothing.
  206. the engine's new memory comes cleared (`logic_side.cpp`, `BUGS.md` F49). A civil robot's first decision
      followed a flag its constructor never sets, so it was what an earlier object had left in that memory: two runs
      of one seed of mission 4 parted at frame 5, by chance (three different outcomes over eleven runs; with every new
      block filled with 0xff instead of 0, another one). Now every field a constructor leaves unset starts as on fresh
      pages - the original's way on a freshly started game, and the same in every run; a mission plays as before
      except that its civil robots' first choice no longer depends on chance. Checked: mission 4 at 800x600,
      1280x1024 and under LocoFixDraw at 1600x900, five runs, the same record over 50 s (and missions 4 and 13 over
      100-150 s, item 202).
  207. LocoFixDraw sends a 16-bit picture to the card by a table, and for a copy only the copied part
      (`draw_ddraw.cpp`). A weak laptop's numbers of 2026-12-09 showed 18 ms a frame in the end of the scene in
      mission 1 at 1920x1080: on a map smaller than the screen the interface is an overlay of the window's size, put
      on the picture in bands, and every such copy widened and sent the whole overlay, pixel by pixel. The 65536
      widened values are now made once by `widen()` itself - the same colours - and a copy from a surface in memory
      into one on the card sends only its own rectangle. Checked in the test rig (mission 1 at 1920x1080, the old way
      kept by `LOCOFIX_UPLOAD_OLD=1` in test mode): the end of the scene 11.1 ms -> 1.0 ms a frame, 65 -> 294
      frames a second; the bar, the minimap and the texts of the two pictures the same pixel for pixel. Not measured
      on the laptop yet.
  208. a worker pool for loops of our own, and the settings row PROCESSOR CORES: AUTOMATIC / ONE CORE
      (`thread_pool.cpp`, `editor_ground.cpp`, `shadow_bake.cpp`, `optfields.lgc`; working.md "Threads: the worker
      pool"). A loop is split over the cores and joined before the call returns; with one thread the same code runs on
      the game's thread, so the game is whole on one core. Its first users are the editor's ground tools: the relief
      under a Ground height stroke, a Paint dab, the baked shadows. The engine, the simulation and the scripts stay on
      one thread. Checked in the test rig: a saved map's picture byte for byte the same with 1 thread, with 8 and on
      the build before; Ground height at radius 12 from 13.1 to 2.2 ms a frame, baking a whole map's shadows from 93 to
      19 ms, one thread no slower than before; mission 13 with a fixed seed and step gives the same record with one
      thread, with the pool and with the pool's parts delayed at random, and the same held frame pixel for pixel; in
      check mode a worker that calls the engine stops the game with a line in LocoFix.log. Not checked: the row
      switched during a mission, the memory with eight threads (seven stacks of 256 KB are reserved).
  209. a network match of two players, army 0 against army 1, in lockstep (`mp.cpp`, `determinism.cpp`;
      `docs/dev/lockstep-design.md`, `docs/dev/determinism-rules.md`). Each machine runs the whole simulation; only
      the players' commands and the state's hash go over TCP. In a match the simulation is made deterministic: a
      fixed 16 ms step and a virtual real-time clock, the x87 control word `0x007f` held at the level's load and
      before every step, interface objects (VID class 10, 19, VID 603) without a random draw and outside the hash,
      the exe's new heap blocks zeroed; with what every game has (202-206: the word, the squall after the scene, the
      drawing's own random numbers, operator new's blocks cleared, an object's flags from 0). Simulation objects get a number of the match's own when they are made (`GameWorld_CreateObject`;
      the number ends when the object's block is released, and an object the engine deletes at once gets none):
      commands and the hash name objects by it. A turn is 4 steps; commands run 2 turns after they are given, army
      0's first. Every step's hash goes to `logs\mp_det.txt`, the first step of each turn is compared with the other
      machine's, and a difference is `DESYNC` in `logs\mp.txt` with both machines' state of the next step. Before
      the match the two games compare LocoFix.dll, Locoland.exe, `objects.res`, the merged mods, the map, its script,
      `maps\script\*.lgc`, the language pack's scripts, the language, the seed, the speed and the money, and refuse
      with what differs. Started with `--mp-army <0|1>` and `--mp-host <port>` / `--mp-join <host[:port]>`
      (`--mp-seed`, `--mp-speed`, `--mp-money`), or from the menu (210). The speed is the host's, 0.5-2.0, for the
      whole match.
  210. HOST GAME / JOIN GAME on the main menu's MULTIPLAYER page (`lan.cpp`, `lan_auth.h`, `sha256.h`,
      `game/maps/menu.lgc.patch`, `maps\pvp.lst`, VIDs 964-965 in `game/objects.override`, `patch_data.make_menu_page`,
      `make_menu_field`, `build.py`). The side column's third button, which did nothing, opens the page. HOST GAME:
      a password of 10 to 32 characters, the port (7790), a map of `maps\pvp.lst`, the speed and each army's money at
      the start (0-20000 $ in steps of 50); the game listens on every interface and shows the machine's addresses,
      three at most and "+ N OTHER INTERFACES" for the rest. JOIN GAME: the host's address, `:port` when it is not
      7790, and the password. The password is never sent: both sides prove they know it with HMACs over
      PBKDF2-HMAC-SHA256 (the host's salt, 600000 rounds) and both nonces, the joiner first; a wrong one is told after
      1 s. Both games then start again into the match with a match key derived from the same exchange
      (`--mp-key`), which the match's connection proves both ways before anything else. The traffic is not
      encrypted. When the match ends both come back to the page with how it ended (`--mp-back`). The page is the
      empty page picture without its bar (VID 964, made from VIDs 483 and 484), its text fields drawn as the player
      page's name fields (VID 965); the row chosen is white, a button is in brackets, the mouse over a row chooses it;
      the fields take printable characters, Backspace and Ctrl+V. The menu's functions are LocoFix's externs 91-92,
      93-94, 186-187, 189-191 and 219; `LocalArmy()` 199 and `MatchMoney()` 198 serve the match's scripts (209,
      214).
  211. the commands of a match are checked before they run (`mp.cpp` `owned()`), alike on both machines: the
      command's army is the machine it came from; its object is numbered, of that army and of the class its function
      needs (a train or a factory, told by its vtable); every argument is of its kind and in the range the input can
      give (queue indexes, a vehicle of the factory's list, coordinates on the map, a train command only stop, mine
      or patrol, the six acts the input gives); a command that fails is skipped on both. A packet only for a turn the
      other machine can be at, at most 64 commands; anything else ends the match, and so do 60 s without a packet.
      In a match the process runs with DEP (`SetProcessDEPPolicy`): Locoland.exe has a fixed base and no
      NX_COMPAT, so data from a packet must never run as code.
  212. the two armies under the same rules in a match (`mp.cpp`, `factions.cpp`). Where the engine took the player to
      be army 0, a match uses the local army in the interface (`Player_CanSelect`, the enemy of an attack order,
      `Player_CanBuild`'s money, the flagman's highlight, the route marks, the units' numbers, enemy mines) and the
      object's army in the rules: a shooter of either army spares a train with a car of its own army in it (in the
      engine only army 0's did); nobody targets the neutrals' trains on its own (army 1 did on maps calling
      `SetEnemyCanAttackNeutralTrains(1)`); coupling another army's car releases it from the coupling side's units
      for either side (in the engine only for cars not of army 0); R sends a train to its own army's repair point.
      Both armies' factories share the build lists.
  213. a match's pace apart from its pictures (`mp.cpp` `run_steps`, `mp_gate`, `mp_wndproc`, `frame_limit.cpp`,
      `lost_surfaces.cpp`, `minimap.cpp`). As many 16 ms steps run as the wall clock asks for, up to 4 between two
      pictures, and only the frame's first pass draws; a step that starts a turn waits for the other machine's packet
      without holding the picture. A frame that cannot be drawn - the window without focus, in GDI mode, its surfaces
      lost - still runs its step without drawing. The window is moved by LocoFix itself, so Windows' modal move loop
      never stops the game, and its system menu does not open in a match. The frame is 16 ms whatever the launcher's
      frame limit.
  214. the match in the scripts (`game/maps/script/pvp.lgc`, `pvp_on.lgc`, `pvp_tact.lgc`, the `PVP` parts of
      `header.lgc`, `menutact.lgc`, `dokeys.lgc`, `ai_events.lgc`, `ai_default_event.lgc`,
      `ai_default_event_inherit.lgc`, sandbox; `options.cpp`, `restart.cpp`). In a match LocoFix opens `pvp.lgc` as
      `pvp_on.lgc` (`#define PVP 1`). Under `PVP`: no AI for army 1; both armies start with the host's money and the
      same hit points (the difficulty does not count); the result - an army without units and factories has lost,
      both at once a draw - is computed alike on both machines, and each shows its own end screen by `LocalArmy()`;
      the map's logic runs every step, not behind the Esc menu; the Esc menu does not pause the match, the map takes
      no input while it is open, its cursor is the arrow, and RESTART MISSION is off; the cheat keys are off; D and
      Ctrl+D are commands; event messages are the player's own ("train destroyed" / "enemy train destroyed", by
      `PvpSide`), "mine set" only for the side that set it; a money crate pays the army that took it (it paid only
      army 0). The script variables of one machine's own (the music, the Esc menu and its options page, the end
      screen, the registry's player) are left out of the hash (`LOCOFIX_DET_SVSKIP`).
  215. a chat in a match (`mp.cpp`): Tab opens a line, Enter sends it, Esc or Tab closes it; while it is open every
      key is the line's. A line is at most 100 printable characters, in its own packets between the turns'; the last
      6 lines show for 15 s, "You:" green and "Opponent:" orange, the game's own lines (the hint at the start) light
      blue; at most 3 of the other player's lines a second are shown. Every line is also in `logs\mp.txt`.
  216. PERMAFROST, a map for a match (`game/maps.new/permafrost`, `build.py` `new_map`, `maps\pvp.lst`,
      `custom_maps.cpp`): mission 17's map, symmetric left to right, with a script of its own; each player starts
      with a kamikaze by their station and a big locomotive with a flamethrower car brought in from the map's edge.
      The repository keeps no file of the game for it: a folder of `maps.new` with `base.json` in place of
      `map.json` is a map made from one of the game's (formats.md "A map made from a mission") - the build applies
      the folder's `objects.tsv` to the player's own `maps\l17\l17.map` as a `maps.override`. `pvp_only.txt` keeps
      it off the custom maps page and the editor's Save. `pvp.lst` lists it first, then the sandbox.
  217. two reads of released memory in the engine (`script_refs.cpp`; BUGS.md F50 and F51), in every game:
      `Object_OnObjectDeleted` (0x445ed0) compared a command-list entry's whole type with 0x4a and left an entry the
      engine had put aside (`Engine_Action` 70) pointing at its deleted goal - now the low byte is compared (0x445f3c),
      as `Object_ClearCommands` does; a rail point kept a deleted car as its occupant (+0xdc) when the car had left it
      before - now the destructor's call (0x4063f7) clears the car on every point of the rail map.
  218. in every game: a faction's grudge goes with its object (`factions.cpp`, from `script_refs.cpp`'s
      `Object_Destruct`), so a new object at a freed one's address no longer inherits it; the world's layer lists
      are compacted after every frame whose step did not do it (`layer_lists.cpp`) - with a fixed step the game clock
      never comes to a multiple of 4 ms, where the engine compacts them.
  219. the MULTIPLAYER page in the language packs (`lang/*/game/strings.override.ini`, `lan.cpp`): the page's texts
      (`[strings]` `MenuHeader11`, `MenuMulti*`) and its messages and the last match's end (`[Editor]` `Lan*`, read
      by `ui_text`) in cs, de, hu and pl. The match's end comes from `mp.cpp` in English through the command line
      (ASCII only); `lan.cpp` looks the five ends a match has up as `LanMatchWon`, `LanMatchLost`, `LanMatchDraw`,
      `LanMatchLeft`, `LanOtherLeft`, and any other reason stays English. German writes ae/oe/ue (the page shows its
      messages in capitals, the pack has no capital umlauts).
  220. a network match's attack and salute take only Units (`mp.cpp` `owned()`, `is_unit`): the target of ACT 32 and
      the unit of ACT 9 from the other machine were any numbered live object, a shell or an effect too, whose heap
      block is smaller than a Unit's that the act's code reads; now they are of the C++ classes built on `Unit`, and
      the target is the other army's or a neutral train, as the input gives it.
  221. a network match's connection is encrypted (`mp.cpp`, `x25519.h`, `lan_auth.h`, `tools/test_x25519.cpp`): the
      proof of the match key ("OLM2") carries an X25519 public key of each side, which both proofs cover, and the
      X25519 secret with the match key gives an AES-256 key for each direction; every message after it - the `Hello`,
      each turn's packet, each chat line - is a record encrypted with AES-256-GCM (Windows' CNG), the record's number
      its nonce, and a wrong tag ends the match before the message is used. A recording of a match cannot be read
      even with the password learnt later. The protocol is 5; without `--mp-key` (tests) the records go unencrypted.
      `LOCOFIX_MP_EVILTEST=5` (tests) sends a record changed on the way at turn 50. X25519 is TweetNaCl's (public
      domain), checked by `tools/test_x25519.cpp` against RFC 7748's vectors.
  222. HOST GAME says under the password why a strong one matters (`game/maps/menu.lgc.patch`, `[strings]`
      `MenuMultiPasswordHint` in en, cs, de, hu and pl): a strong password keeps the chat from eavesdroppers. The row
      is text only - up / down and the mouse pass over it.
  223. the menu's handshake encrypts the game's settings (`lan.cpp`, `lan_auth.h`; protocol OL-LAN-2): CHALLENGE and
      PROOF carry an X25519 public key of each side, which both password proofs cover, and after WELCOME (now only
      the host's proof) the settings - seed, speed, money, map - and the joiner's READY / ERROR map go as records
      encrypted with AES-256-GCM under keys from the X25519 secret. Only the version, the salt, the nonces, the
      public keys and the proofs are in the clear. The match key comes from the secret too, so a recorded handshake
      does not give it even with the password learnt later. The record layer (`lan_auth::Channel`) is shared with
      the match's connection.
  224. the match's messages have a layout fixed in the code, not left to the compiler (`mp.cpp`): `Command`,
      `Arg`, `PacketHead` and `Hello` have every gap as a field of its own (an `Arg`'s three bytes after the tag,
      zero, were padding and left the machine as whatever the stack held) and their sizes and offsets checked by
      `static_assert`; the build stops on anything but 32-bit x86 and on floats other than IEEE 754. A record's
      nonce is written byte by byte (little-endian) instead of copying the counter. `Snap` (`determinism.cpp`,
      compared with `memcmp`), the heap guard's block head and the engine's script value (`lan.cpp`) are checked
      the same way. The bytes on the wire are the same as before.
  225. the host limits a connection's handshake (`lan.cpp`, `mp.cpp`, `lan_auth::Deadline`): the joiner's first
      message within 5 s of the accept (in the menu a line that does not begin `HELLO OL-LAN ` is dropped at its
      first wrong byte), the whole handshake within 15 s; a limit was 15 s for each receive, so one who sent a byte
      every few seconds held the host - which takes one connection at a time - for hours. The joiner waits up to
      30 s for the host's CHALLENGE, since the host may be busy with another connection for 15 s.
  226. a desync ends a match of the menu (`mp.cpp`, `report.cpp`): both machines see it at the same turn, write the
      full state of the next step, then a report to the desktop (`OpenLocoland-desync-host|join-<date>.zip`: the
      problem report's files with `mp.txt`, its chat lines written out, and `mp_det.txt`) and offer it the way the
      launcher's "Report a problem" does: the match ended (`MpDesync`, in cs, de, hu and pl), the zip's name and
      the question about GitHub's page for a new issue (`report_question`), whose text names the desync, the side,
      the map, the turn and step, the two hashes and asks for both players' zips in that one issue; then the game
      ends. Until now the match went on after a desync, the two games showing two different matches, and only the
      log said so. The reports - this one and the launcher's - write the IPv4 addresses of the network lines and a
      host given by its name `<address>`, and restart.cpp logs the match key as `<key>`. `LOCOFIX_MP_EVILTEST=6` (tests) makes a desync at step 200.
  227. `LOCOFIX_MP_RAWFUZZ=<seed>[,<most a turn>]` (tests, `mp.cpp`): commands as a hostile game could put into its
      packets, of random fields (any type, army, argument count, tag and value: edge numbers, NaN, raw addresses,
      object and rail point numbers out of range) and the queue's own commands with bytes changed, plus chat packets
      of random bytes. Found: the log of a command (`log_command`) wrote as many arguments as its count said, up to
      255, reading past the six there are - only for this machine's own queue (`Q`), as the other machine's commands
      are left out before (`nargs > 6`); it writes at most six now. An hour of it (with `LOCOFIX_MP_STRESS` and
      `LOCOFIX_MP_FUZZ`) after the fix's cause: some 4400 single games and 450 network matches of 20000 steps, no
      other crash, no desync, nothing for `LOCOFIX_MP_HEAPGUARD`.
  228. the network match on the game's own fixes (`game_loop.cpp`, `mp.cpp`, `determinism.cpp`, `fpu_word.cpp`,
      `logic_side.cpp`, `profile.cpp`, `recorder.cpp`): GameWorld_Run's vtable slot and the call of Graphics_DrawScene
      in GameWorld_Run are each one chain in a fixed order (`game_loop.h`) - the match's steps call the x87 word's
      guard before every step, the match's scene gate sits inside the squall's update after the scene; a part of
      the match that cannot go in, or a chain something else took over, is said in `LocoFix.log` and the match does
      not start (the game ends with the reason, back on the MULTIPLAYER page for a match of the menu). A match
      computes on 0x007f as a single game does (no `DDSCL_FPUPRESERVE`, no 0x027f), takes the squall, the drawing's
      random numbers, the cleared memory and the flags from 0 from 202-206 instead of switches of its own, and hashes
      an object's whole flags. The check before a match also covers the mods' scripts joined into the level
      (`mods\.merged\scripts\`). A match's scripts get `cheats.lgc` whatever the launcher's Cheats says (one
      player's Cheats ended the match at its first step); outside a match the option works as before.
  229. a network match: waiting for the other machine is not time this one owes (`mp.cpp` `run_steps`, `exchange`): a
      step that stood waiting for the other machine's turn packet had that wait counted as steps owed, so the next
      picture ran 2 steps, reached the next turn's edge early, waited again - and the game stayed at half the pictures
      for the rest of the match (the host of the real match of 2026-12-09). The wait is left out; a stall of the
      machine itself is still caught up. `LOCOFIX_MP_HOLD=<ms>` (tests): one side stands still once at step 400.
  230. a network match between two games in different languages (`determinism.cpp`, `mp.cpp`): the language packs'
      copies of the scripts differ only in texts, but a text in the bytecode moves every jump after it, and the
      handshake compared the pack's script files and the language itself, so two languages could not play. The
      handshake now compares the script's logic - the compiled code without its texts and line numbers, jumps and
      calls as instruction numbers - and only tells the language (protocol 6); the step's hash takes the code the
      same way. A script that differs in what it does is still refused (lockstep-design.md, "Languages"). A match
      side in test mode (`LOCOFIX_TEST=1`) now runs with its fixed step and hashes, and `mp.txt`'s `I` lines give
      the step each order was given in.
  231. the custom maps page lists the maps by their titles from A to Z, POLIGON first (`custom_maps.cpp` `scan`): before,
      the maps kept the order `maps\custom.lst` had them in and only new ones came after it by folder name, so a page
      of many maps had no order a player could follow.
  232. the launcher's Mods line shows the note of the mods not loaded in bold red at its end (`mods.cpp` `draw_status`):
      in the same black text as the names of the mods in use it was easy to miss. Nothing changes while every mod loads.
  233. a mod's type with the game's own flag `P_SkipMapEd` (0x2000) and no palette row is not in the editor's palette
      (`mods.cpp` `read_palette`), as a `palette.tsv` row with the group `-` leaves one out: a mod marks a light or a
      dead form the way the game marks its own. A palette row (or a JSON `"palette"`) still puts it in - a copy of one
      of the game's types inherits its flags.
  234. the end screen's losses table goes onto as many pages as it needs, 18 kinds a page, the dashed line under its
      header saying which page of how many (`menuend.lgc`, BUGS.md F52): before, a mission where more kinds of units
      took part ran the table past its frame and over the buttons (Нэйт's report on the project's Discord). Up to 18
      kinds the screen is as before.
  235. the editor's RANDOM MIRROR: OFF / ON while the Place tool scatters a plain object: each one scattered turned over
      left to right or not, at random, as Ctrl+M turns one over (`editor_edit.cpp` `g_random_mirror`; paulevs's
      suggestion on the project's Discord).
  236. our round sockets show the game's own lit look when inactive, as the game's do (the maintainer's wish of
      2026-12-10): the main menu picture's side column holds its four buttons off on the end screen after a mission
      (`menuend.lgc`; empty black holes before), and the editor's frame sockets and its search socket that do nothing
      show the buttons' own off look, the lit glass with the sign faint (`patch_data.make_editor_sockets`,
      `make_editor_search`; a dark grey disc before). The active looks are as they were.
  237. a network match waits for the other machine only when the network is slower than the turn delay (`mp.cpp`):
      each turn waited for the other machine's packet of the same turn, so DELAY hid nothing and every turn took the
      network's one-way time on top of its 64 ms - at 60 ms each way the match ran at about half speed. A turn now
      waits for the packet of DELAY turns back, the one with the other machine's commands for it, and compares that
      packet's hash then. The delay is the match's own: the host times five echoes before the Hellos and picks the
      fewest turns that hold half the median echo with a margin (1 on a home network, 2 at 60 ms one way), sends it in
      its Hello and both write it to `mp.txt` (protocol 7). The PACE lines give the wall time and the waits;
      `LOCOFIX_MP_LAG=<ms>` and `LOCOFIX_MP_DELAY=<n>` (tests) add a latency and force the delay.
  240. the editor's ONTO TRACK places a mod's own plain type its VID's `altitude` above the rails' line, HEIGHT on top
      of it (`editor_edit.cpp` `altitude_on_track`; paulevs's suggestion on the project's Discord); not for the
      classes and types whose altitude the engine reads itself, and the game's own types as before.
  241. a mod's column or JSON key the game does not know (a typo, or one of a newer version) is a warning in
      `logs\mods.txt` and is left out, the mod loaded: before, it left the whole mod out (`mods_merge.h` `WARNINGS`, the
      one list of the mistakes that are only warnings, the same in `res_tool.py`; the launcher counts only the mods not
      loaded; `mod_convert.py` still refuses such a column, which the other form would lose).
  242. the launcher's Graphics list ends with "Picture or stability problems? Try dgVoodoo2...": a small window of three steps (open dgVoodoo2's page in
      the browser, choose or drop the zip the player downloaded, the two 32-bit DLLs taken into `draw\dgVoodoo\` with a
      `layer.ini` and the settings OpenLocoland used up to v0.2.14), then the layer listed and picked
      (`draw_voodoo.cpp`, `options.cpp`, `draw_gateway.cpp` `draw_layer_relist`; engine.md "Adding dgVoodoo2 from the
      launcher"). Nothing is downloaded or run by us; a dgVoodoo2 already there is replaced only after a question.
      The line is left out while the game has a dgVoodoo2 already (the maintainer, 2026-12-10: it offered what was
      there).
  243. a car placed at a train's end in the editor with the army left to the game (the palette's ARMY row or the bar's
      marker at AS IN THE MISSIONS) joins that train and takes its army (`editor_edit.cpp` `army_left_to_game`,
      `couples_with`, `place_car`; editor-ground.md "Trains, the vehicles' palette, patrols"; the maintainer,
      2026-12-10: "it still does not understand that I want to put something into the train, it was meant to work in
      every direction"). Since change 150 the army the missions give a type counted as chosen, and the missions give
      some vehicles to the enemy (the Nuclear Mortar 75, VID 62) or the neutrals (the Goods Car 95 and four more): his
      Nuclear Mortar put behind his own engine and gear platform on SkyIslands stood alone as the enemy's - the
      reach at the ends was not the cause. The preview shows the car in the train's colours at the coupled spot and
      the status line says "Nuclear Mortar: joins the train of VID 20, placed as ours" (`StatusCarJoins`, after the
      click `MsgCarJoined`). An army chosen on purpose (OURS, ENEMY, NEUTRAL or PIRATES in the ARMY row, with A or
      the marker) is kept as change 150 made it: coupled only to a train of that army, else alone. In the test rig
      (couple4.map's four straight lines at rail level 76, each with a train of two facing either way - the eight rail
      directions -, a Nuclear Mortar with the army left clicked 24, 32 and 44 beyond each end): coupled in the train's army at every end while the gap
      to the end car was at most 9 - 12, alone at 13 - 14 and more, the same on all 16 ends (the reach of 36 as
      2026-12-09 made it); on his SkyIslands both ends of a train on the raised diagonal track and on the bridge
      coupled. With ENEMY chosen, or A pressed, the Mortar stood alone; OURS chosen at our train and the army left at an
      enemy train coupled (a gun car placed as the enemy's); Undo took the car out and the train was of two again; a
      save and load kept the train of three whole, the Mortar in army 0.
  244. a map's changes to the object types end with the map (BUGS.md F56, `level_types.cpp`): what a script may change of
      a type with SetVidData - the armies' colours, hp, speed, the children, hidden, the weapon's values, an exchange of two
      types - goes back to what objects.res and the mods made as the level is released, so a map that darkened the game's
      buildings no longer leaves them dark on the maps loaded after it. The missions set their colours again as they load
      and play as before (missions 1, 4 and 13 each loaded after a copy of itself: the frame records the same before and after).
  245. mods and custom maps as zips (`mods_zips.h`, `mods.cpp`, `editor_exchange.cpp` `exchange_take_map`,
      `zip_read.cpp` `list_zip`, `tools\mods_zips.py`; mods.md "Mods as zips"; asked by the maintainer, 2026-12-10, his
      `mods\` holding zips beside the folders unpacked from them): a zip lying in `mods\` or `maps\` is taken in as the
      game starts, before the mods are merged - a mod into `mods\<id>\` (in use in the same start), a map into
      `maps\<name>\` by the map import's code - and moved to `.zips\` beside where it lay. A mod there as a folder
      already: the same files, only the zip is put away; a newer version replaces the folder (kept in `mods\.zips\`);
      otherwise the folder stays and the zip waits, and the launcher's Mods line notes it ("zips not taken: 1").
      Only the kinds of file the game reads are unpacked; a file name pointing outside its folder refuses the zip.
      The map exchange (File > Export / Import map, and a map's zip) takes the same kinds since: a mod's `scripts\*.lgc`
      had been left out of a map's package and of its import, so a map's mod came without its script (mods.md "Mods a
      map brings along").
  246. the launcher's window of the mods and the custom maps (`mods_window.cpp`, `mods.cpp` `window_content`,
      `custom_maps.cpp` `custom_maps_found`; mods.md "The launcher's window of the mods"; the maintainer's wish of
      2026-12-10: the Mods line shows only "Gear platform and 2 more"): a small "..." at the line's end, or a click
      on the line, opens a window with a tab for the mods (name, version, author, in use / with warnings / off / not
      loaded, where from - the mods folder, a zip of this start, a map), one for the custom maps (the mods each needs,
      the missing ones in red) and one for the zips of this start; the box under the list gives the row in full, the
      reason as `logs\mods.txt` says it. It only shows and opens the mods folder, the maps folder and
      `logs\mods.txt` (written again first, so it is this start's). The launcher keeps its size; the Mods line is 13
      dialog units narrower for the button.
  247. a car to bring may leave the map through an exit, and its place may be shown (editor-mission.md "Out through an
      exit"; the maintainer, 2026-12-10, for his map "Road to home"). Mission settings' TRANSPORT gets THE GOAL - A POINT
      as before or AN EXIT, picked among the map's lines out past its edge - and SHOW THE PLACE (NO by default). With an
      exit, the player's trains (army 0) may drive out along that one line, which the engine refused (`red_lights.cpp`);
      a train standing at its lights with the car is sent on out, and the mission is won once the car is past the
      lights (not while it stands there); LOST WITH IT works as for a point. SHOW THE PLACE draws a blinking dot on the
      minimap and the player's flag beside the track (`delivery_mark.cpp`), only drawn, so a network match is the same
      with it. A map with a point and the place not shown is written byte for byte as before. The exit's lights decide:
      green (or none) facing the trains going out opens it; a red one closes it, and the editor says so on the page,
      during the pick and in Check the track - the train is not forced past a red light. Only a train with the car in it
      goes out: any other of the player's stops at the exit's lights, so none can stand past the edge and hold an
      arrival through that entry off for ever. A train longer than the track past the edge, with the car at its end,
      wins when it stands at the end of that track; a train standing at the exit is sent on once, not every half second.
      A train of the player's arriving through that entry with the car is left to its arrival's order.
  248. arrivals at neighbouring entries no longer wait for each other (editor-mission.md "Train arrivals"; the
      maintainer, 2026-12-10, his "Road to home": ENTRY 1 and ENTRY 2 on parallel lines 112 px apart, the second train
      coming only after the first had driven off). The runner waited while any car stood within 180 px of the entry;
      now it waits only for a car on the entry's own track, along the rails as far as the train needs (LocoFix's
      function 150, `arrival_entry.cpp`: the rails' links in their order, so every machine answers the same). Two
      arrivals at one entry and a train standing on the entry's track still hold an arrival as before. Maps get it
      when saved again in the editor. The end of a wait is logged once, not again at each try while the AI is full.
  249. Train arrivals' + NEW picks the entry first, then the train (editor-mission.md "A new arrival"; the maintainer,
      2026-12-10). The window steps aside for the entry's pick; a click makes the arrival there and shows THE
      AUTHORS' TRAINS to choose its train; Esc during the pick makes nothing.
  250. a window of another task ends placing (editor-ui.md "A window ends placing"; the maintainer's report of
      2026-12-10: from the Vehicles palette to Train arrivals the preview car stayed under the cursor, also while an
      entry was picked). Mission settings, Train arrivals, a factory's panel, the Menu, the Help and Check the track
      put the Place tool and the Decals brush down (Select); it does not come back by itself.
  251. a kind's colour on a map (editor-ground.md "The colour of a kind"; paulevs's suggestion "VID colorisation in
      Editor", 2026-12-10). The object's panel gets KIND'S COLOUR: GAME'S, DARK STONE, ASH, SAND, RUST, MOSS - worked
      out from the kind's own colours - and OWN... (red, green, blue, all darker / lighter), every army the same, shown
      at once and saved in the editor's block of the map's script as the engine's gamma (`SetVidData(.., VID_GAMMA +
      army, ..)`), a mod's kind by name. SEEN AT previews the evening, night or morning light while the panel is open.
      Kinds wearing the armies' colours and maps with their own script show a note instead. Maps without it are
      written as before.
  252. the editor's army and activity are two things (`editor_edit.cpp` `set_army`, `activity_key`; editor-ground.md "A
      train's activity, life and ammunition"; the maintainer, 2026-12-10: one key always for the army, K; A the
      activity of the car, Ctrl+A of the whole train, as in the game): K steps the army of the selection - a box's every
      object in one step of the history - or of what is placed, and no longer changes the activity; A and Ctrl+A set the
      behave bits as the game's own keys do, and the train's panel has SETS: THE WHOLE TRAIN / THIS CAR and ACTIVITY:
      ACTIVE / PASSIVE (forts and towers keep IT FIRES). The held level shows the life and ammunition bars and the
      activity dot of every army's cars. Until then A stepped the army and the army's change set the activity its rules
      give, so a passive train of ours could not be made. The status line, the messages, the tips, the menu (Next army
      K), the help pages 4 and 8, the new pages 48 and 49 and GUIDE / PRZEWODNIK say K for the army in every pack.
  253. a car's life and ammunition set in the editor are kept in the map and hold when the level starts (`unit_state.cpp`,
      `editor_edit.cpp` `step_life`, `step_ammo`): LIFE - n % + by 10 % and AMMO - n OF m + by a shell, for the whole
      train or one car, saved as a command of the car's own stack (171, the life's percent, the shells, "Stat") that
      each level load applies (`ACT_SET_HP` on the car and its turret, `ACT_ADD_AMMO`) and, in play, takes out; the
      difficulty keeps the car's share. A car never changed is saved as before. Checked in the test rig: 40 % and 3
      shells after a save, a load and the level's start (hp 20/50, then 30/75 at the difficulty's full value; 3 shells),
      Undo / Redo of each step, one car alone with THIS CAR.
  254. a patrol of the editor's map may leave its route for a hostile train (`editor_mission.cpp` `OrderPatrol`,
      `editor_edit.cpp` `patrol_fight_row`; editor-mission.md "A patrol at an enemy"): the train's panel's AT AN ENEMY -
      KEEPS ITS ROUTE (the engine's patrol, as before), RETURNS (after it within the distance, back once it is gone or
      240 px farther) or CHASES (after it until it is gone, then back to the route's nearer end). The enemy's RETURNS
      stays its AI's patrol. In the test rig RETURNS left the route at 18 s and came back after the target was gone at
      105 s; CHASES followed the enemy's train onto another track; KEEPS ITS ROUTE drove as before.
  255. the editor's wheel and Ctrl+wheel can be swapped (`editor_edit.cpp` `wheel_swapped`, `editor_panel.cpp`
      `wheel_text`; editor-ui.md "The wheel the other way round"; the maintainer, 2026-12-10): the Menu panel's line
      WHEEL: ZOOM / TOOL on its title's line, kept between runs (`EditorWheelSwap`, off by default, so nothing changes
      until it is clicked). With TOOL the plain wheel turns, sizes the brush and sets the ramp and Ctrl+wheel zooms;
      Shift+wheel, the open windows' wheel, the played game and Quick test are the same either way. The status lines,
      the hints, the object panel's TURN tip, the About box and the help pages name the gesture of the setting in every
      pack.
  256. The ground's depth stays with its heights (editor-ground.md "The depth after water is taken away" and "REPAIR";
      paulevs's Discord reports of 2026-12-10, "Fluid regions can cause texture loss on the terrain" and "Terrain
      Editor can left incorrect pixels"). The Water tool's right button gave the GRID back but the picture's depth
      only by the brush's weight, so its soft edge left a ring of pixels up to 16 levels under the ground: a lake's
      liquid showed there on dry land, and the relief kept the offset for good. Now the depth comes back with the
      cell. Ground height's new mode REPAIR puts the picture's depth under the brush to the ground it shows, the
      colours and the GRID untouched, one step of the history, for maps an earlier build left so.
  257. Paint's right button keeps the ground's shape (editor-ground.md "Paint the ground"; the maintainer, 2026-12-10).
      It put back the original picture's colour and height pixel by pixel: on a hill raised or a hollow dug since the
      map was read, the flat ground's depth - a liquid beside the hill drawn over it, the hollow's ground over its
      liquid - and the colours the hill had hidden. It now takes the original's colour of the ground point the pixel
      shows, relit for its slope, and leaves the depth as it is.
  258. The keys at a glance (`controls_card.cpp`; lockstep-design.md "The chat"; the maintainer's choice of 2026-12-10, the
      mock-up "a small table on a dark see-through box"). F1, without Shift, Ctrl or Alt, shows a table of the game's
      keys at the top centre for 8 s, and F1 while it is shown hides it; a network match shows it at its start for 12 s.
      While a factory's build list is open F1 builds its first car as ever (`depot_rows.cpp` tells the card) and the
      card leaves it alone; its row says so. Its words are each pack's, from the game's own help pages (TAB says "chat"
      in a match and the info panel otherwise), it grows with the interface's size and narrows its font when a pack's
      words would not fit. Not in the editor, the menus or the Esc menu, nor while the chat is being written. F1 and not
      a letter: with the cheats on the scripts read letters (and the cheats' build mode every lowercase one, 1-9 and
      Page Up / Down); each of F1-F12 builds a car that some player's factory of the campaign has, so none is free all
      the time, and F1 has no other meaning (the authors' F1 help is commented out of the scripts). Only a view: the
      clock and the keyboard, nothing of the simulation.
  259. A damaged train goes to its own army's repair point nearest by the rails (engine.md "The repair point a train
      goes to", BUGS.md F57; the maintainer, 2026-12-10: "own before the not captured, the same for everyone, it is a
      repair of the game's mechanics", "the nearest one logically by the route"). The key R took the repair point
      nearest in a straight line among the player's and the neutral ones alike, so a train could be sent to a
      neutral point that repairs nobody, or across the map by the rails; the enemy's trains all went to one point
      chosen at the level's start. Now, for every side: the own army's points first, the neutral ones only when it
      has none, the ruins last, and among them the nearest by the engine's own route search; the enemy's AI picks
      its point when a train needs one (`repair_choice.cpp`, `game/maps/script/trainstact.lgc.patch`, extern 188
      `RepairPointFor`; in a match `mp.cpp`'s `C_REPAIR` runs the same rule). A map with at most one point of each
      kind - every mission - plays as before.
  260. R says when the player has no repair point of their own (engine.md "The repair point a train goes to"): "NO
      REPAIR POINT OF YOURS - THE TRAIN GOES TO CAPTURE ONE!" when it sends the train to a neutral one, "NO REPAIR
      POINT OF YOURS!" when there is none to go to; before, R did nothing there without a word (`[Editor]
      PlayRepairCapture`, `PlayRepairNone`, every pack; not in a network match).
  261. In the band at the bottom of the map's frame the Ground height brush and the Water tool's dab work round the
      cursor, where the brush is drawn (editor-ground.md "The map's frame"; the maintainer, 2026-12-10). They were
      laid round the last row's ground, the band's height over the cursor: a click at the frame raised a hill
      70 px above it. A map loaded or saved loses the liquids' effect marks the tools had left off the frame, and a liquid's
      splash region reaching past the frame is cut to it.
  262. The map's edges keep one rule for the tools of the ground and the liquids (editor-ground.md "The map's
      frame"; the maintainer and paulevs, 2026-12-10). Paint, Ground height and Water worked up to the ground's
      level over the top line and laid water and its effect marks there, Water laid nothing in the band at the
      bottom, and a region could be made or dragged past the map. Now nothing works off the frame, the band is
      the last row's, regions and effect marks stay on the frame, and the liquids' tiles are not drawn past it.
  263. Another kind's water goes over to the Water tool's kind only once painted over whole (editor-ground.md "The
      ground's picture, water, regions"; the maintainer's Road to home, 2026-12-10). A short stroke in another kind's
      lake replaced the whole 128 px squares its brush's box touched, and they showed purple; the squares were also
      compared by number, not where each kind's level draws them. Now a square changes kind once the kind's brush has
      gone over all of the other water there, the squares are compared on the screen at each kind's level, and the
      outline and the status line say which squares change and why the others do not.
  264. an infantry car placed in the editor is active (`editor_edit.cpp` `create`; editor-ground.md "A train's activity,
      life and ammunition"; the maintainer, 2026-12-10: "the car with robots should be active by default"). A new
      object takes the behave of one of its kind on the map, or else of the missions' first one, and the infantry car
      (VID 82) stands only in l15, both of the player's passive, so every one placed was passive while every gun car
      was active. Now one placed new, of any army, gets behave bit 1; a paste, an undo and a mirror keep their own state,
      and a map saved before keeps its cars as they are.
  265. a kind's colour from the editor darkens with the night as the game's own colours do (army_colours.cpp "a
      kind's colour under the map's light", editor-ground.md "The colour of a kind"; the maintainer, 2026-12-10: the
      dark stone went navy at night). The engine adds the map's light to a picture's colour shift byte by byte, so
      the night's darkening (red -226, green -162, blue -98) summed with a kind darkened to a grey took the whole of
      its red and green and left blue. The editor's block now marks its values in the script value's fourth byte
      (0x4B......), which the engine's painting never reads, and for a marked shift LocoFix lays the light over the
      kind's colour: the kind's shift times (256 - the light's darkening) / 256 per channel, before the engine adds
      the light - the same for the rain, the change between the times of day and the editor's SEEN AT. Every other
      shift (the armies' colours, an author's own SetVidData) is painted as before; a game without this reads the
      fourth byte as nothing and paints the map as before. A block saved before is read as it was and written
      marked.
  266. One coupling in the editor, the key C (editor-ground.md "Trains, the vehicles' palette, patrols"; the maintainer,
      2026-12-10: one key and correct coupling and uncoupling in every case). C acts at the selected car's end nearest
      the cursor - uncouples there, or brings the next train along the track and couples it -, on a box of cars cuts
      them out or joins their two trains; placing, a drag and Ctrl+V onto a track couple through the same function,
      and only to a train of their own army. U and Shift+U are gone, the panel's UNCOUPLE and COUPLE rows became one
      COUPLING (C) row, the selected train shows its couplings, and a train's order now follows one rule (joined: the
      staying train's; apart or a car deleted: the part with the locomotive) instead of the car that happened to hold it.
      Checked in the test rig on 2026-12-11 on a curve, across a switch, on tracks 25 to 100 px apart, past the map's
      edge, after R and E and with six kinds of order through save, load and Run the level; that mended four things. A
      train on a switch's branch joins one on the stem: when the engine refuses to lay the brought train the way the
      switch is set, the staying train is laid behind it instead, with the same result. A car clicked onto one of two
      tracks 25 px apart stays on that track, not at the end of the other one's train. A car lying wholly within one
      diagonal link (longer than a car) sees a train behind either of its ends. And C names "another track" only for
      a train not met along the rails from either end of the selected train. C couples only a train standing right
      at the end, its end within 36 px as for a car placed (the maintainer, 2026-12-11: 300 px was too far); one
      farther off stays where it is.
  267. The Water tool's eraser leaves the ground under a Region tool's sheet as it is (editor-ground.md "Sheets of
      water and lava"; the maintainer, 2026-12-10). It raised the ground under the sheet as if it were a lake's bed
      and painted the land's colours over it; now it takes the sheet's squares the brush went over and nothing else.
  268. The Water tool's eraser leaves the picture's depth on the ground it gives back (editor-ground.md "The ground's
      picture, water, regions"; the maintainer's video of 2026-12-10, water left behind in steps). Where Ground height
      had raised a hill or dug a pit beside the lake, the eraser put the picture back to the flat ground read with the
      level: up to 15 levels under a hill, over a pit, and the lake's squares there kept their tiles. Now the pixels it
      went over are laid on the ground they show; `tools\ground_fuzz.py` runs random series of the ground and liquid
      tools in the test rig and checks the depth, the effects' marks, the eraser, stretched texture and undo/redo.
  269. The heights' contour lines in the editor are whole rings on steep sides too (editor-ground.md "Reading the
      heights"): a dash for every contour two cells cross, at its own level, instead of one at the pair's mean height,
      which broke the rings and drew double stairs along the seam of a hollow dug in several strokes (the maintainer,
      2026-12-10). Only the lines drawn over the view change; the ground was right.
  270. The goals' block: a map's script may show its goals at the top right, under the speed and money plates, in the
      game's own font of the objectives - white an open goal, green one met, red one failed (engine.md "LocoFix's own
      script functions", `goals_block.cpp`). Two script functions: `SetGoalsShown(mode)` (95, 2 = the block drawn)
      and `SetGoal(slot, state, text)` (129, slots 0-3 to win, 4-7 to lose; state 0 hidden, 1 open, 2 met, 3 failed).
      Both push nothing, so a game without them logs "Unknown extern" and plays the map on without the block. A new
      level or a restart starts with none; only a view, the same in a network match on both machines.
  271. a car to bring may leave its cargo on the track when destroyed (editor-mission.md "The cargo left on the track";
      the maintainer, 2026-12-10, for "Road to home"). Mission settings' TRANSPORT gets WHEN DESTROYED: IS GONE (as
      before, the default) or IT LIES. With IT LIES the destroyed car leaves the campaign's golden gear (835, its halo
      with it) on its point, for any kind of car to bring, and the player sees CARGO DROPPED!. A map with IS GONE - every
      map made before - is written byte for byte as before: the settings, the tact and the arrivals' runner get their
      cargo lines only with IT LIES.
  272. the cargo is taken by any side's repair car (the same entry). A standing train with a car within 40 px of the
      cargo and a repair car (85) with a mine takes it after 3 s, as a repair car takes a mine: the mine is spent and a
      new car of the kind, carrying the cargo, is coupled at the train's end nearer the cargo, in that train's army - the player,
      the enemy, or the second player of a match. Without a mine it takes nothing and the player is told (NO MINE TO
      TAKE THE CARGO!). One train at a time, the first the engine's box walk meets, so two machines of a match agree;
      everything runs on game time in the simulation. The exit's and the point's rules follow the new car; on an exit,
      the player's new car counts as one come from the map, so its train wins standing at the track's end out there
      even when it took the cargo near the lights.
  273. arrivals WHEN THE CARGO IS DROPPED with the order TAKES THE CARGO (the same entry; the Arrivals panel, offered
      only on a map whose cargo lies). Such an arrival comes once for each drop, from the entry the author picks, and its
      train - of any army - drives to the cargo and, with a repair car with a mine, takes it. When someone else takes it
      first, the enemy's train goes to the AI to attack and the others' stop. The factory's plan does not offer the
      condition.
  274. lost when another side takes the cargo (the same entry). With IT LIES, LOST WITH IT means the mission is lost once
      the car carrying the cargo is in a train of another army than the player's - taken from the track or coupled by
      the engine - instead of when the last such car is gone.
  275. the place of a car to bring is a ring on the ground (`delivery_mark.cpp`; editor-mission.md "A car to bring").
      SHOW THE PLACE draws a ring of pulsing golden dots round the place - WITHIN for a point, round the lights for an
      exit - over the ground and under the units, with the blinking dot on the minimap; the flag that was to stand
      beside the track never showed (the view rectangle read in the wrong order) and is gone. A car to bring turned on
      on a map without the rule starts with SHOW THE PLACE YES; a saved map keeps its own choice, byte for byte.
  276. CLIFFWOOD, a second map for a match (`game/maps.new/cliffwood`, `maps\pvp.lst`; the maintainer, 2026-12-11:
      mission 5's green map "was planned for multiplayer too"): mission 5's map, made as PERMAFROST is - `base.json`
      names the player's own `maps\l05\l05.map`, `objects.tsv` takes out the player's train beyond the edge, the
      reinforcement's marker and the enemy's four mine markers, and gives the red factory the green one's build
      list; the script has no enemy AI, no arrivals and no mines of the AI. Each player starts with mission 5's own
      train, a small locomotive between two gun cars, brought in from beyond the map's edge - the green one at
      mission 5's entry, the red one on the track beyond the north edge, which was mission 5's exit. `pvp.lst`
      lists it second; mission 5 itself is untouched.
  277. The Water tool's eraser gives the ground back exactly after a save and a load too (editor-ground.md "The ground
      under the lakes"; the maintainer's videos of 2026-12-10). The map's file holds only the lake's bed, so after a
      load the eraser rebuilt land from the dry ground around: colours lost, a swamp's bed left lowered. The editor now
      keeps the ground under its lakes next to the map, in `<map>.lakes`, and puts it back when the map is loaded; the
      file goes with the map in the exchange, the zip, a rename and a delete, the game does not read it, and a map
      without lakes or a file that does not match the map is as before. The eraser also lays the picture's depth on the
      cells it gave back over its whole stroke, not a dab's circle only (a rim of up to 2 levels under at its soft edge).
  278. Mission settings' TRANSPORT page is WIN CONDITIONS (editor-mission.md "The ways to win and to lose"): the
      ways to win and to lose as two lists, ANY or ALL each, the game's own rules (beat the enemy, lose everything)
      as conditions that can be removed, the car to bring and its loss as conditions, and the goals shown at the
      start (as before), always (the goals' block at the top right) or not at all. A map that changes none of it
      is saved byte for byte as before.
  279. WIN CONDITIONS: SURVIVE, a way to win by holding out so many minutes of the game's time (editor-mission.md
      "Survive"; help page 52).
  280. a repair car taking the cargo lays it as a mine (editor-mission.md "The cargo left on the track"): the
      welding smoke the engine makes while a mine is laid, every step while the train stands, the laying's effect on
      the cargo when it is taken, and the mine's own time, 2 s (it was 3 s); a train that moves starts again. Every
      side the same - the player, an enemy's arrival that takes the cargo, either player of a match.
  290. the goals' block is not drawn over the screens of a mission's end (VICTORY, a defeat) nor over any other
      menu's picture (`goals_block.cpp`): those screens come from the script's own menu (menuend.lgc), which the Esc
      menu's test did not see. Only the drawing - the goals stay as they are.
  291. a push line with no way between its ends no longer hangs the game (`push_line_guard.cpp`; engine.md "The rail
      network"). SetPushLine (0x4346b0) floods from the end's rail point and walks back from the begin's; the flood
      also answers "found" at a car standing on the rails, so with the two points on track not joined by rails and a
      car on the end's part the walk started from a point never reached and never moved - the level stopped after its
      first frame (2026-12-11: a sandbox map whose track was changed under the template's lines; the build before the
      round's changes hung the same). The guard looks for a way along the links first and, without one, leaves the
      line out with one line in LocoFix.log, as the engine does when no car stands there; every other line goes to the
      engine unchanged. In the editor, Check the track names such a line (and an arrival whose entry has no track,
      which the map's script now leaves out: its count of times is written as -1 - times and read back) and goes to
      the first; saving says so in the status line.
  292. the picked entry of a factory's queue follows its unit or is dropped (`depot_rows.cpp`, `factory_log.cpp`;
      `BUGS.md` F58, engine.md "The factory panels"): `Player.queueEntry` was a number only a click on the queue
      changed, so a finished unit left the mark on the next one or past the queue, another unit selected kept it
      (the factory's list then replaced a queued unit, or played the click and built nothing) and it outlived the
      level. Now a unit finished before it moves it up; its own unit finished, another unit or none selected, a
      number past the queue or the level's end (`Player_ReleaseLevel` hooked) leave nothing picked and the queue's
      panel goes back to the list; the same factory clicked again keeps it, as before. Interface only (no command,
      not in a match's hash). Checked in the test rig on mission 5 against the build before (the factory's state
      read after each step): every case of F58 before, none after; missions 1, 4 and 13 recorded the same; a
      match on CLIFFWOOD with both factories building, steps the same.
  293. Paint by a shore lays the texture as on the rest of the ground (editor-ground.md "Paint the ground"; the
      maintainer, 2026-12-10 and 11: blurred by the water, on flat ground too). The land beside a liquid stands over
      the GRID there (its cells are down at the bed), and Paint lit it as that fall: a line lit up to white (or dark) and
      a band of the old ground's grain about 8 px wide along the shore. A pixel at the level of one of its cells and not on
      a wall is lit by its own surface now; the campaigns' drawn relief (l13's spikes and walls) keeps the picture's light.
  294. Ground brought back by Ground height is the same depth it was (editor-ground.md "The relief and the heights of
      objects"; the maintainer, 2026-12-11: scribble, then clean it with the tools). The relief carried every height
      texel's difference from its point's level as the picture's own relief, an earlier stroke's rounding to an eighth
      of a level too: a hill raised and flattened at its level again left a grain of such eighths in the depth. A
      difference within one unit is taken as rounding now.
  295. the editor's music player (top right) has quieter and louder under its switches, with ten bars for the level:
      the game's own music volume, set as the settings page sets it (the Players key's "music", steps of 3 of 29,
      SetMusicVolume), so that page shows the same value and the file plays on; and the orange box of the tips' font
      gave way to two of the windows' brass plates with a green read-out, as wide as the file's name needs (a long
      name cut with ".." at 28 characters, whole in the hint), in the windows' menu font, the FPS counter beside
      it on the left; a long status line at the top left wraps at a word before the counter and the player
      instead of pushing the player down (editor.md "Music while editing").
  302. Paint's right button (and Shift) takes the paint away in one pass, whatever EDGE and STRENGTH say (editor-ground.md
      "Paint the ground"; the maintainer's decision, 2026-12-11): it used the brush's edge and strength as the left
      button does, and a soft one over a soft trail left a rim round its line - 10,415 px of a 34,521 px trail after one
      pass, 7,348 after two -; it lays the original with a hard edge at full strength now, and EDGE and STRENGTH are for
      painting only.
  296. The Water tool's eraser on a campaign terrain gives the ground back as it was (editor-ground.md "The ground under
      the lakes"). The picture of a campaign map's terrain has a relief of its own that does not follow the GRID; a lake
      laid there and taken away left part of its bed in the picture and 4 of its 8 tiles (since 268), bushes and paths
      redrawn shifted over the whole way of the brush, and a valley under the lake's level raised to the land around.
      Measured on l05's ground: colour 183,507 -> 0 px, depth 39,609 -> 58 px, 5 -> 0 GRID cells, 4 -> 0 tiles left.
      Its stroke as a whole gives the depth back only to the pixels the Water tool lowered: a stroke across the map
      also put back ground that Ground height had lowered far from the brush (599 px up to 4 levels over their cells).
      `tools\mods_zips.py` takes a map's `.lakes` too, as `mods_zips.h` does.
  297. The Water tool's eraser takes a lake's splash region away when the lake goes, also where a sheet of another
      kind with the same splashes lies elsewhere at about its level (editor-ground.md "The map's frame"): a swamp drawn
      and taken away beside a far dark water sheet left its region (one object) behind.
  299. WIN CONDITIONS: DESTROY THE TARGETS and THE TARGETS LOST, objects marked on the map to destroy or to defend,
      any, all or a number of them (editor-mission.md "The targets"; help page 53).
  301. a fort, a mining plant or a citadel placed in the editor has its guns in the sockets at once: they stood as
      empty pits (the first picture of a gun rising out of the ground, which the editor never plays on) until the
      map was loaded again, as did a gun set in a socket from the panel, pasted or placed alone (editor-ground.md
      "The object's panel, the guns' sockets, the palette").
  303. the fort's gun turret and missile turret and the citadel's pirate missile turret are in the editor's
      palette on their own (industry, pirates): placed by a free socket of a fort, a mining plant or a citadel
      a gun goes into it as the host's panel puts it, anywhere else (or with Shift) it stands alone - selected,
      turned, moved, copied and deleted by itself, and in the game it aims and fires like a fort's (editor-ground.md
      "The object's panel, the guns' sockets, the palette").
  304. The Water tool takes another kind's level only where it is begun in that kind's water (a tile of it in the
      square), not anywhere under that level (editor-ground.md "The ground under the lakes"): with a sheet of
      the Region tool lying two levels over a flat map, a lake begun far from it came out at the sheet's level and
      flooded the dry ground of its squares, which the eraser then raised to the land around.
  305. The Water tool's eraser takes a liquid's generators whose square has no tile of their kind left, also where
      Ground height has lifted them with the ground (an eruption generator outlived the lava lake under FLATTEN).
  306. WIN CONDITIONS: DESTROY ALL, a way to win once the enemy has nothing of one kind left (editor-mission.md
      "Destroy all"; help page 52).
  307. WIN CONDITIONS: CAPTURE BUILDINGS, won once the player holds so many more factories, repair points, forts and
      mines than at the start, or every one (editor-mission.md "Capture buildings"; help page 54).
  308. WIN CONDITIONS' targets shown in play: a red crosshair at each target to destroy (with the health bars: the key I
      or the cursor), a small blue shield at each to defend (always), while it stands (editor-mission.md "The targets in
      play").
  309. Ground height at the map's bottom edge draws the raised or lowered last row down to the frame (editor-ground.md
      "The map's frame"; the maintainer, 2026-12-11: "the bottom strip still cuts it off", the only tool that does):
      below the last row's ground the band shows that row going on, and the relief redrew the rows only down to the
      row's own ground - a click at the frame raised a line, its edge, over the old band (69 rows of the band under it
      at 1024 x 768 left as they were, their depth 15 levels too low); it draws every row down to the frame now. The
      contours take the band's rows too (frame_row) and run down to the frame; they stopped a row over the map's edge.
      Not the screen's bottom strip: the same hill raised at the window's bottom and at its middle saved the same bytes.
  310. In the band below the map's bottom edge the last row's ground goes smoothly down (or up) to the edge's level
      (editor-ground.md "The map's frame"; the maintainer's choice, 2026-12-11, of a taper over a mirror of the ground
      over the edge): it was the last row going on straight down, so after 309 a hill at the edge drew straight
      contours to the frame and an unlit stretch; now its foot is rounded off, lit, its contours closed, and ground
      that ends before the edge leaves the band flat.
  311. A change of a script patch whose lines occur twice in the file is placed as far from its line number as
      the change ahead of it (`tools/patch_text.py` `apply_patch`). The Russian Steam depot's `menutact.lgc` has a
      line more than the others, and the network match's two `#ifndef PVP` changes around `Pause(1)` have twin
      lines 45 lines apart: one of them was left unplaced there since 2026-12-09 (`editions.py check`: ru-steam
      24 exact, 1 not placed; now 24 exact, 1 shifted). The other depots place every change at its own line as
      before.
  312. a match through the internet with a code, no port opened (`wormhole.cpp`, `wormhole_key.h`, `spake2.h`,
      `secretbox.h`, `sha1.h`, `hashcash.h`, `wormhole_words.h`, `lan.cpp`, `mp.cpp`, `game/maps/menu.lgc.patch`).
      The MULTIPLAYER page asks first for the way, LOCAL NETWORK or INTERNET, and
      then has HOST GAME and JOIN GAME of it. INTERNET's HOST GAME: the map, the speed and the money, no password
      and no port. The game takes a code from a magic-wormhole Mailbox server ("7-crossover-clockwork":
      the server's number, two words of the game's) and shows it; the other player types it into INTERNET's JOIN GAME, a
      field for the code alone. The two games agree on a key from the code (SPAKE2, as the `wormhole` tool does: its client protocol on
      the wire, our own AppID), the host hands over the settings, and both start again with `--mp-relay-host` /
      `--mp-relay-join <relay>`: each connects out to a Transit Relay, which glues the two connections of one token
      (an HMAC of the match key), and the match's own proof and AES-GCM records run through it unchanged. A wrong
      code, another version or another map spends the code and the host gets a new one. The servers are Least
      Authority's (`wss://mailbox.winden.app/v1`, `relay.winden.app:4001`) unless `OpenLocoland.json` names others
      (`"wormholeMailbox"`, `"wormholeRelay"`). The Mailbox connection is Windows' WinHTTP WebSocket; a host's
      connection that ends while it waits is made again. Hashcash stamps for a server that asks for them are
      implemented but met no server yet. Checked under Wine 10.0, two games on one machine: matches from the code to
      the handshake through local servers and through the Winden ones (turn delay 2), by `LOCOFIX_LAN_TEST` and
      by hand in the menu; a wrong code; a host waiting past the server's ping at 60 s; the cryptography against
      python-spake2, PyNaCl and RFC 5869 (`tools/test_wormhole_crypto.cpp`, `.py`, `tools/test_hashcash.cpp`), the
      meeting against the Python `wormhole` library (`tools/wormhole_peer.py`). Not run on Windows itself yet.
  313. the match through the internet hardened after a review (`mod_json.h`, `wormhole.cpp`, `lan.cpp`, `hashcash.h`,
      `mp.cpp`). The JSON reader called itself for every `{` and `[` with no limit, and the other side's first
      message (`pake`) is read before it has proved anything: one who knew a host's nameplate alone (a small number)
      could send some 8000 brackets and run the waiting game's thread out of its 1 MB stack. The reader now refuses
      more than 200 levels, and the first message more than 256 characters. A host stops after three meetings in a
      row that did not become the match (a wrong code, another version or map, silence) and says so, instead of
      taking new codes for ever - each was one more guess in 65536 for whoever kept coming. The joiner no longer
      connects to the relay the host's SETTINGS name: it must be the joiner's own (the default, or its
      `"wormholeRelay"`), else the meeting ends with `ERROR relay` and a message on both pages - a host could name a
      machine of its own to learn the joiner's address, or one on the joiner's network. Of the other side's
      messages only the phases `pake`, `version` and `0` are kept, and the queue of the server's messages holds 64.
      A Hashcash stamp is made for 24 bits at most (was 28: a minute at every connection). A `ws://` meeting server
      is named in the log as one without TLS. The relay's token goes as plain TCP by the relay's protocol: one who
      reads it can keep a match from starting and nothing more (noted at `RELAY_TOKEN`).
  314. a LAN match agrees its key as a match through the internet does (`lan.cpp`, `lan_auth.h`, `sha256.h`,
      `mp.cpp`; protocol OL-LAN 4, docs/dev/lockstep-design.md section 2). The menu's connection had its own
      agreement: PBKDF2 of the password with the host's salt, an X25519 key pair each and proofs over the nonces.
      The joiner's proof - heard on the network, or given to anything that answered as a host - could be tried
      against a dictionary of passwords at leisure. Now both sides send one SPAKE2 message (`spake2.h`, the
      wormhole's own: HELLO carries the joiner's, the new PAKE line the host's) and prove the key that comes of it;
      a listener learns nothing of the password and a false host or joiner gets one guess a connection. The
      records' keys and the match key come from that key alone (it is of one connection). PBKDF2, the salt, the
      nonces and the key pairs of the menu's connection are gone, and `tools/test_sha256.cpp`'s PBKDF2 vectors with
      them; the match's own connection (mp.cpp, the same for LAN and internet) is as it was. A game of the old
      protocol is told `ERROR protocol` either way. Checked under Wine 10.0, two games on one machine: a LAN
      match with the right password, a wrong password (both pages say so), and by hand-made connections an
      OL-LAN-2 HELLO, a HELLO without a SPAKE2 message, the identity, a non-point, and a valid element with a
      wrong proof; a match through the internet again after it. (Made on protocol 2 with one joiner at a time; put
      onto protocol 3's host of several joiners at once on 2026-12-11 as protocol 4, each joiner's thread making its
      own SPAKE2 with the hosting's password.)
  315. the code of a match through the internet is `<nameplate>/<4 signs>/<4 signs>`, as `7/K3XM/9TQ4`
      (`wormhole_key.h`, `lan.cpp` `code_signs`; the maintainer of the multiplayer branch, 2026-12-11: no word list,
      four cryptographically random signs twice, none that reads as another). The two words of the `wormhole`
      tool's list (16 bits: one guess in 65536) and `wormhole_words.h` are gone. Each of the eight signs is drawn
      from `BCryptGenRandom` out of 31 - the digits and capitals without 0, O, 1, I and L - a byte of 248 or more
      drawn again, so every sign is as likely as any other: 31^8 codes, 39.6 bits, still one guess a code. The
      joiner may type small letters, and a dash or spaces for the strokes. Checked: `tools/test_wormhole_crypto.cpp`
      (the alphabet, the even draw, typed forms, 20 texts that are not codes), and under Wine 10.0 a match by such a
      code through local servers.
  316. a match through the internet goes through a game server the player chooses: a Mailbox server and a
      Transit Relay under one name (`wormhole.h` `Server`, `server_list`; the maintainer of the multiplayer branch,
      2026-12-11: a list in the configuration, the two addresses chosen together and never apart). The list is
      `OpenLocoland.json`'s `"wormholeServers"` (`name` of up to 32 printable ASCII characters, `mailbox`
      `ws://` or `wss://`, `relay` `tcp://host:port`, `ws://` or `wss://`; 16 entries, a wrong one left out with a
      log line), which replaces the keys `"wormholeMailbox"` and `"wormholeRelay"` of 312, or the game's own:
      Magic Wormhole (by Brian Warner) `wss://relay.magic-wormhole.io/v1` + `tcp://transit.magic-wormhole.io:4001`,
      Destiny (by Least Authority) `wss://mailbox.mw.leastauthority.com/v1` + `tcp://relay.mw.leastauthority.com:4001`,
      Winden (by Least Authority) `wss://mailbox.winden.app/v1` + `wss://relay.winden.app`. Checked on 2026-12-11:
      the first two are the defaults of the `wormhole` tool (its `public_relay.py`: "a relay I run on a personal
      server"; `ws://relay.magic-wormhole.io:4000/v1` is the same server without TLS), the Destiny pair is what the
      Destiny app is built with (`lib/main_la.dart`) - the addresses on its page, `wss://wormhole.app:4001/v1` and
      `wss://wormhole.app:4003`, answered nothing - and the Winden pair is the Winden web app's. The four Least
      Authority names are one machine with one certificate, but the joiner's relay must still be the host's
      (313), so Destiny and Winden are two servers to the game. MULTIPLAYER -> INTERNET opens the page of the
      servers (`menu.lgc` `MP_SERVER`): the warning that the other player must choose the same one, then three
      servers at a time, each its name, the origins (scheme, host, port) of its mailbox and of its relay
      (`wormhole::origin`; one over 42 characters is cut) and the relay's ping; up and down move the list when it
      has more. `LanHostNet` and `LanJoinNet` take the server's place in the list, `LanText(100 + 10 * place + 0..3)`
      gives the page's four lines. The ping is the time a TCP connection to the relay's host and port takes to open
      (`wormhole::ping_ms`, the shorter of two, each relay in a thread of its own, again when the page asks 10 s
      later): a Transit Relay says nothing to a connection before the other side has come, so there is no answer
      to time, and the connection's own handshake is one trip there and back. A relay at `ws://` or `wss://` is
      reached through WinHTTP's WebSocket (`wormhole::relay_socket`): two threads pass the bytes between it and one
      end of a socket pair on 127.0.0.1 (the accepted end's peer port checked against ours), each chunk a binary
      message, so `mp.cpp` reads and writes the relay as before; `--mp-relay-host` and `--mp-relay-join` take the
      relay's address in that form. The code's field takes the stroke and the space too (315 let the joiner type
      them, the field did not). Checked under Wine 10.0: the page with the game's list and with a list of six in
      the file (one wrong, one over-long, the list moving), and matches through local servers, through Winden
      (the `wss://` relay) and through Magic Wormhole; a joiner on Destiny against a host on Winden is refused
      with the message on both pages; a wrong code ends the meeting as before. Not checked: under Windows, and
      the build under MSVC.
  317. the pages of a match through the internet after the maintainer's look at them (2026-12-12): the page of
      the servers shows a server's name and under it only `PING:` (the two addresses were too much text; they stay
      in `OpenLocoland.json` and in `LocoFix.log`'s line of a hosted game), an empty line between servers;
      `LanText(100 + 10 * place + 1)` and `+ 2` and `wormhole::origin` are gone. An empty line stands between the
      chosen server's name and HOST GAME / JOIN GAME, and before HOST on the host's page. The waiting page names
      the game server above the code, and the code is `JOIN CODE:` there and on the joiner's field
      (`MenuMultiCode`, `MenuMultiCodeField` in every pack). Checked under Wine 10.0 by the pages' pictures.
  318. the game connects to no game server the player has not chosen (the maintainer of the multiplayer branch,
      2026-12-12: a ping shows the server the player's address, which needs the player's choice). The page of the
      servers shows names only, five at a time, and asks for no ping; the page after it shows the chosen server's
      name and `PING:` above HOST GAME / JOIN GAME. `ping_text` measures the one relay it is asked for (316
      measured every relay of the list at the first question). Checked under Wine 10.0 with a list of three whose
      relays are local listening sockets: none gets a connection while the list is shown, and only the chosen
      one's does after the click.
  319. A match's secrets are set to zero once they are no longer needed (a review of the multiplayer, 2026-12-12):
      they stayed in the process's memory, for a crash dump or another program of the same user to read. Wiped now
      (`sha256::wipe`, through a volatile pointer so the compiler keeps the writes): in `spake2.h` the password's
      point `pw*S` (a guess of the password could be tested against it), the shared point and the points that led
      to them; in `sha256.h` a `Hash`'s state when it goes (an `Hmac`'s holds the key), the HMAC's pads and inner
      hash, HKDF's `prk` and blocks; in `secretbox.h` the copies of a message and the tag's key; in `lan.cpp` the
      password and the code in the hosting's or joining's `Game` as soon as its thread has taken them and in the
      threads' own copies, the host's code of a meeting that ended, the menu's password and code fields when the
      match starts (the fields no longer move in memory as they grow, so no earlier copy is left behind), the
      match key's copies; in `mp.cpp` the match key once the connection's proofs are done and the records have
      their keys. Not reached: the script engine's own copies of what the menu's fields show. Checked:
      `test_sha256`, `test_x25519`, `test_hashcash` and `test_wormhole_crypto` (against the Python library) pass,
      also under ASan/UBSan; under Wine a LAN match and a match through the internet connect and play as before.
  320. The password and the code leave the process's memory with the page they were on (after 319, which left "the
      script engine's own copies" out). A search of the whole memory of the game at the menu for a password typed
      on JOIN GAME found, after the page was left: the field itself (`g_field[1]`, cleared only when a match
      started - the menu never called `LanFocus(-n)`), and six copies of the text `MultiShown` builds every frame
      ("3|0|0|4|1|10|1000|<password>|7790|..."), in blocks the game's C runtime had released without clearing.
      Now: (1) `menu.lgc`'s `MultiForget` clears the password and the code fields (`LanFocus(-1)`, `(-4)`) when
      MULTIPLAYER shows another page than HOST GAME / JOIN GAME and when the menu leaves MULTIPLAYER, before the
      page's rows are deleted, and asks `MultiShown` once more - a script function's own variables keep their last
      value until it is called again, and its `s` held the password (found by the same search: one copy left when
      the page was left for another button of the menu). A password typed is typed again after coming back.
      (2) `lan.cpp` clears every block the game releases (`HeapFree` through the exe's import, 0x4750dc, as
      `mp.cpp` hooks it in a match) while the script is being handed a secret - `LanField(1)`, `(4)`, the host's
      code in `LanText(5)`, a field forgotten - in that picture and the 7 after it (counted at the end of
      `GameWorld_Run`, `RUN_LAN_SECRETS` of game_loop.h; pictures and not time, so a game standing still uses
      none up); not otherwise, since the game has reads of released blocks that work by luck
      (`GameWorld_CreateObject`, mp.cpp). (3) `push_string` hands the
      engine the field itself, not a copy of ours; `cancel` clears the host's code at once, not when the meeting's
      thread has ended. Checked under Wine with a test build that searches every readable page of the process for
      a text (and for its tail alone: a released block's first bytes are reused by the heap): the password typed
      on JOIN GAME and left on the page for 10 s: still there (6 copies, the page shows it); then BACK, or another
      button of the menu, or a JOIN that fails and BACK: 0 copies; typed on HOST GAME
      and hosting: 1 (the one the joiners' handshakes are made with), 0 after CANCEL; a code typed on the
      internet's JOIN GAME: 0 after BACK or another button; the code an internet host is shown (read off the
      screen): 8 while shown, 0 right after CANCEL. A LAN match and one through the internet play as before. Not
      looked for: the password while the page shows it (6 copies, all in use), the window's messages of the keys.
  321. a connection lost in the middle of a network match is made again (`mp.cpp`, lockstep-design.md section 12;
      protocol 8). Until now any break - a cable, Wi-Fi changed for another network, a relay that dropped the pair -
      ended the match for both ("The other player left the match."), though both games still held the same match,
      each standing at a turn's edge. Now: a failed send or receive, or a turn's packet 5 s overdue, starts a
      recovery on both sides; each connects again the way the match first did - the host listens again, the joiner
      connects, or both go to the relay - with a recovery key made at the first connection's proof (HMAC of the
      match key over that connection's X25519 secret and transcript), which gives the relay's token, the proofs
      and new record keys; then each says which turn's packet it needs (`RESUME`) and gets the missing ones again
      (the last 64 turns' are kept), and the match goes on. The tries: at once, then after 2, 4, 8, 16, 32 and
      64 s (a public relay limits how often one may come), all within 180 s; a try that did not get out at all
      (no network on this side: the name not found, nothing answered) is not counted and the next comes after the
      same wait; one try's connection and the lookup of the relay's name get 3 s each (the lookup on its own
      thread, beside a connection to the address kept from the match's start), so that this loop does not stand
      20 s in the system's own wait, and a refusal counts only when the name was found (a NAT without its network
      refuses by itself). A game that leaves on purpose says so first (`BYE`), so the other ends at once as before; a game
      that was killed sends none, and the other gives up after its tries ("The connection to the other player was
      lost.", `LanConnectionLost`). While it lasts a small window says what happens and has a button to leave
      (`MpLost`, `MpLostTry`, `MpLostWait`, `MpLostLeave`; cs, de, hu and pl). Not made again: a connection lost
      after the match is decided, and one after ten recoveries of a match. `wormhole::relay_socket` tells whether
      the relay was reached. Tests: `LOCOFIX_MP_DROPTEST=<step>[,1]`.
  322. what was written in a network match's chat no longer reaches the game (`mp.cpp` `mp_wndproc`,
      lockstep-design.md section 10; reported 2026-12-12 with v0.2.15 beta 2: digits written in the chat changed the
      selected train, and with the chat open at the end of a match the game went on to the next screen). The chat
      took the `WM_KEYDOWN` of its keys, but the game's loop translates messages and the game reads its hotkeys from
      the `WM_CHAR` that follows (`Player_HandleHotkey` 0x430c70; the scripts' `GetKey`): a space stopped the train,
      A and R gave it orders, and on the end screen Enter, space or Esc pressed CONTINUE. Now the characters of a
      key the chat took are the chat's too. Checked with `LOCOFIX_MP_KEYLOG=1` (tests: the keys that reach the
      game, in `logs\mp.txt`): before, every character of a line and the Enter after it reached the game; after,
      none. The chat on the end screen stays: the turns go on there and carry the lines. The end screen of a
      network match goes on only by a click on CONTINUE - space, Enter and Esc no longer do it there (a player
      about to write who pressed Enter without the line open left the match for both).
  323. the chat is in no log (`mp.cpp` `chat_add`, lockstep-design.md section 10): `logs\mp.txt` had every line's
      text, and a report's copy its length; now it has `CHAT mine` / `CHAT theirs` alone (`report.cpp` cuts the text
      from an `mp.txt` an older build left). And the match's first connection no longer hangs the game
      (`first_connection`, section 3): the game restarted into the match and stood, taking no messages, until the
      other player was there - up to 120 s as "not responding". The connection and the handshake run on a thread;
      the game's thread keeps the window answering and shows "Connecting to the other player..." with "Leave the
      match" (`MpConnecting`; cs, de, hu and pl). Checked under Wine: the window while a host waits, its button,
      a handshake that disagrees (different maps) ending both games with the reason, a match with chat.
  324. The train's horn (SFX 153, wav\horn2.wav) seldom (the maintainer's word, 2026-12-13): every sound - the
      scripts' PlaySFX and the engine's own, the horn on a command among them - goes through PlaySFX (0x4447e0);
      a hook there (horn_chance.cpp) lets SFX 153 through with a 20% chance from a generator of its own, seeded
      at install, so four of five commands stay quiet and no other sound changes. A skipped sound changes
      nothing in the world and the simulation's random numbers are untouched (draw_random.cpp; BUGS.md F61).
  325 Network match: orders the engine takes but the input never gives are left out (`mp.cpp` `owned()`,
      lockstep-design.md section 6; a review of the commands, 2026-12-11, read from the code and not played): the
      input's rules sit in `Player_HandleMouse`, `Player_HandleInput` and the factory panel, so a changed game
      could send, with no desync, a coupling to the other player's train with its locomotive (`Train_IsUnpowered`
      is asked at 0x43187d only, `Engine_CanCoupleWith` couples whatever has the link command), a ram of its own
      train, an attack given to a fort's gun or a mine, an attack on a mine its type hides, a salute of the other
      player's units (the animation is set at once) or of a dying one, a unit over its limit (`Player_CanBuild`
      only greys the panel) and a queue entry replaced by a dearer one without the money (`Depo_ReplaceInQueue`
      takes the price unasked: the money went below 0). Each is now checked as the input checks it, from the
      world alone. Built, not yet run in a match.
  326 Network match: army 1's destroyed factory came back unable to build (a player's report, 2026-12-11: "the
      factory comes back, looks working, but its build list is empty"). The ruin (VID 103) turns back into a
      factory (VID 102) after 120 s of game time - a new object with no build list; the script gives the destroyed
      one's list and orders back (`dDepoDestroy` / `dDepoBirth`, `depo_com`) only to army 0 and the neutrals, and
      army 1's list is not the map's but `mp.cpp`'s `share_build_lists`, given once at step 0. Under `PVP` the
      script now keeps and gives back army 1's too (`depo_com1`, `ai_default_event_inherit.lgc.patch`). Checked in
      a loopback match on the sandbox (a test hook destroys one factory at step 300, speed 2.0, 4700 steps): army
      1's factory came back with a list of 0 units before and of its 14 after, army 0's with its 14 as before.
  327 Network match: the mods are compared only when the game uses them (a review of the handshake, 2026-12-12).
      `Hello` hashed `mods\.merged\` as it lies on the disk, and the folder stays there when the launcher's Mods
      box is switched off: two games with the same merged mods, one with the box ticked and one without, agreed on
      every hash and then played with different object types (the merged `objects.res` against the game's own) -
      refused only when the mods also brought scripts (the script's logic). Now `mods.cpp` says whether the game's
      open of `objects.res` went to the merged one (`mods_opened_merged`), and `Hello`'s mods are the folder's hash
      only then, 0 otherwise ("mods (in use on one side only, or not the same)"). Checked under Wine, two games on
      one machine with `examples/mods/gear-car`: both with mods the match starts; the joiner's box off, its
      `mods\.merged\` still there: refused at the handshake on both sides.
  328 Network match: the pictures are compared (the same review). `Hello` hashed the map and its script, but no
      `.vid`: not the map's ground (`maps\l17\l17.vid` for PERMAFROST - the heights of the map are in it), not the
      objects' pictures (`vid\*.vid`, whose own heights go into the world's grid where an object stands,
      `SpriteVid_MarkGroundHeight`, read by `GetGroundZ` and `AskPlace`), not a mod's. Two games with a different
      ground or picture passed the handshake. `Hello` (protocol 8, 172 bytes) now carries `pictures`: the image
      file of every type of the world but the interface's (VID +0x29c; `det_is_ui_vid` leaves those out, a language
      pack may have its own), each name and its bytes as the game opens them - through the exe's import of
      `CreateFileA`, so a language pack's or a mod's copy counts in place of the game's file (`pictures_hash`).
      Checked under Wine, two games on one machine, PERMAFROST: 471 files in about 0.2 s, the same on both; one
      bit changed in the joiner's `maps\l17\l17.vid`: refused on both sides ("the pictures (.vid)"); with
      `gear-car` on both sides 473 files, the same. Not hashed still: `Locoland.cfg`, a mod's `syncWithParent`.
  329 Network match: a coupling calls off the other army's orders to couple to that train (`mp.cpp`
      `mp_cancel_links`, `mp_coupled` in place of the call at 0x40acd0; lockstep-design.md, section 7; a player's
      report, 2026-12-13: red's locomotive, green's locomotive and a red car a few metres apart - green orders its
      locomotive to couple the car, red orders its own to the same car before green's has arrived, and the three
      become one train with both players' locomotives that takes both players' orders). The order is checked when
      it is given (`may_couple`: a train with no working locomotive, or with a car of one's own), but
      `Engine_CanCoupleWith` asks at the contact only for the link command and its goal, and after a coupling of
      two armies' trains `Train_HandleContact` calls off the attacks on the cars (`Object_CancelAttacksOn`), not the
      orders to couple. The single player's enemy gives no such orders. Now, right after every coupling that leaves
      the train with a locomotive, each train of another army than the coupling train's that has
      `COM_ENGINE_LINK` with its goal in the new train is stopped (`Engine_SetTrainCommand` 0; `L` line in
      `logs\mp.txt`). The same when red's locomotive comes first: green's order, given to a car standing alone,
      would have coupled red's whole train. Checked under Wine, two games on one machine, sandbox, a test build
      that gives the orders as each side's commands (red's 25,10,25 loses its last car and drives 400 px off,
      green's 5,20 is ordered to the car, red's locomotive is ordered to it when green's is 139 px from it): before,
      green coupled the car at step 1083 and red's train joined at about 1400 - one train `a0 20, a0 5, a1 25, a1 10,
      a1 25`; now `L 1083 a1: the order to couple is called off (army 0 coupled the train)`, red's train stands
      where it was to the end (1500 steps). Red ordered first from beside its car: it couples at step 294, `L 294
      a0: the order to couple is called off`, green's train stops at 133,1375 (before: still driving to the car
      with its order). The same lines in both games, no desync; a fuzzed pair (4000 steps): no desync, the rule not met. An order given
      after the coupling is left out too (`couple_own` in `may_couple`, and in place of `Train_HasArmy` at 0x431839
      so the cursor offers the same): a car of one's own in the train allows the coupling only while no other
      army's car with power is in it - the original let the player couple to the enemy's train that held a car of
      his, which in a match made the same train of two players' locomotives by a second click. Checked the same
      way, red's order given the step after green coupled: `REJECT 1088 a1 action`, red's train stands, the same in
      both games. The cursor's side of it was not clicked through.
  330 PERMAFROST without kamikazes and the two heaviest weapons (`game/maps.new/permafrost`: `permafrost.lgc`,
      `objects.tsv`, `brief.txt`; GUIDE.md / PRZEWODNIK.md "One of two maps"; the maintainer, 2026-12-13). The
      start no longer makes a kamikaze (VID 97) on each player's loop - a start is the big locomotive with the
      flamethrower car alone - and both factories' build lists are `10 25 80 85 45 82 90`: the kamikaze, the
      Nuclear Mortar (VID 75, range 850) and the Nuclear Missile (VID 62, range 1200) taken out. The green
      factory has a row in `objects.tsv` now too: a match gives each factory what the other's list has (changes.md
      "the factories' build lists shared"), so a list cut on one side alone would come back. Checked under Wine, two
      games on one machine, the map made by `map_tool.apply_map` from the slot's `l17.map` (the old `objects.tsv`
      gives the installed `permafrost.map` byte for byte, the new one a map 12 bytes shorter): `BUILD LISTS 2
      factories, 7 units, 0 added` (before: 10), the only trains at step 40 are the two `10, 90` of the start, 700
      steps without a desync. The factory's panel was not looked at.
  331 The key R sends a train to the repair point of its locomotive's army (`repair_choice.cpp`, engine.md "The
      repair point a train goes to"; the maintainer, 2026-12-13: "find the locomotive, check its colour and then
      look for the repair point by that colour"). The pick took the army of the train's first car, so a train
      towing another army's cars in front of its locomotive - cars it coupled from the other side - went to the
      other side's repair point, which takes nothing over and repairs none of the train's own cars. Now the army is
      that of `Engine_FindLocomotive` (0x407fa0, the first car that pulls), the first car's only for a train
      without one; for the player's key, a match's `C_REPAIR` and the enemy's AI (`RepairPointFor`) alike. A train
      of one army's cars is picked for as before. Checked under Wine, two games on one machine, sandbox, a test
      build that gives the orders as each side's commands: green's 5,20 couples a car red left (the train `a1 25,
      a0 5, a0 20`) and presses R at step 1084 - with the first car's army `train of army 1 ... -> own point at
      745,500 (army 1)`, now `train of army 0 ... -> own point at 674,1100 (army 0)`; the same line in both
      games, 1500 steps without a desync. Not played by hand, and not tried in a single-player mission.
  332 Network match: a train takes the orders of its locomotive's army (`mp.cpp` `mp_commander`,
      lockstep-design.md sections 6 and 7; the maintainer, 2026-12-13, who saw both in a game: "the player whose
      locomotive is coupled has the power ... the original player should lose control of the car and of the whole
      train while the enemy's locomotive is coupled", "deselect the train when he has it selected and has just lost
      it"). Selecting (`Player_CanSelect`) and the commands' check (`owned()`) went by the army of the car itself,
      and a train's orders are the whole train's: the player whose car the other one towed could select that car,
      drive the other's train off and end all of it with Ctrl+D. Now a car of a train is its locomotive's army's
      (`Engine_FindLocomotive` 0x407fa0; a train without one, and a factory, as before): in `Player_CanSelect`
      (0x432364), in the input's "the train to ram is ours" (0x431503) and in `owned()` for every train command, the
      selection, the bar slot and the train to ram. So the towing player selects the towed car, orders through it
      and may destroy it (D), and the other player's commands on it are left out. A player whose selected train
      went to the other army has nothing selected from that step (`drop_lost_flagmen`, each step after the turn's
      commands; `U` line in `logs\mp.txt`). And a coupling now calls off the orders to ram a car of the coupled
      train given to the coupling army's other trains (`mp_cancel_links`, `COM_ENGINE_CLASH` 27): the cars were
      another army's when the order was given, and the engine asks nothing more, so the train rammed its own
      army's train. Checked under Wine, two games on one machine, sandbox, a test build that gives the orders as
      each side's commands. Green's 5,20 couples the car red left, which red has selected: before, red's
      `CanSelect` of it 1, `X 1088 a1 move` (green's train drove from 1290 to 1434), `X 1340 a1 train-death`
      (green's train gone); now `CanSelect` 0, `U 1084 a1: the selected train is army 0's now, no longer
      selected`, `REJECT 1088 a1 move`, `REJECT 1340 a1 train-death`, green's `CanSelect` of the car 1 and `X 1360
      a0 kill` takes the car alone. The ram: green leaves a car, red's 25,10,25 is ordered to couple it and red's
      20,5,20 to ram it: `L 3192 a1: the order to ram is called off (army 1 coupled the train)`, the second train
      stands with command 0; with the rule off it kept command 27 behind the first. The same lines in both games,
      no desync. Not clicked by hand: the cursor over such cars, and the attack order's target, which still goes
      by the car's own army (a towed car of the other army is offered as a target and the order is left out).
  333 Network match: towing a car of the other player no longer keeps that player's fire off the train
      (`mp.cpp` `mp_spare`, lockstep-design.md section 7; the maintainer, who saw it in a game, 2026-12-13:
      "coupling another's car gives a complete shield against the automatic attacks; other trains should attack
      the other army's cars - all of them destroyed, the train goes back to its first colour and its first owner
      has it again"). `Object_FindTarget` leaves out, for a shooter of army 0, every train with a car of army 0 in
      it - the player's car the enemy coupled, to be got back - and a match gave both players that rule
      (`mp_own_cars`): a train towing one car of the other player was never fired at by that player's units
      unless ordered, and the forts' guns take no orders. Now a shooter of army 0 or 1 leaves alone only a car of
      a train that takes its own army's orders (`mp_commander`: the cars its side's locomotive tows) and a car of
      the train it stands on (a towed car's gun, found by the top of its links, does not fire at its own train);
      every other car of the other army is a target. Played by the maintainer in a match of two games on one
      machine (Wine, sandbox, speed 2.0, 2026-12-13): "the fix works". Not measured in the rig.
  334 Network match: in a train without a locomotive a player ends and uncouples only their own cars (`mp.cpp`
      `execute` `C_TRAIN_DEATH`, `owned()` `C_DETACH`; the maintainer, 2026-12-13). Such a train is nobody's as a
      whole (`mp_commander`: each car its own army's), and it can hold both players' cars - what is left when the
      locomotive that towed the other player's cars is destroyed. Ctrl+D given through one's own car ended every
      car of it, the other player's too, and either player could uncouple any car. Now Ctrl+D there ends the cars
      of the army that gave it, and a car to uncouple must be that army's; a train with a locomotive is as
      before, all of it its locomotive's army's. Checked under Wine, two games on one machine, sandbox, a test
      build that gives the orders as each side's commands: red's 25,10,25 couples a car green left and loses its
      locomotive (D), which leaves the train `a1 25, a0 20`; red's order to uncouple green's car is `REJECT 3348
      a1 detach`, green's Ctrl+D (`X 3368 a0 train-death`) takes the green car and the red one stands alone. The
      same lines in both games, no desync. Not clicked by hand: the train's panel still offers the other
      player's car to uncouple, and the command is left out.
  335 A repair car stands while it takes a mine (`ai_default_event.lgc.patch`, `F086_0`; BUGS.md F59; the
      maintainer, 2026-12-13, from a player's game: "the repair car should not be able to fly through a mine").
      The script stopped the car once (`ACT_STOP` 1 when it starts the mine's timer at 10000) and took the mine
      3 s later with any repair car within 30 px, moving or not: an order in between - in a match also one given
      just before the stop and carried out after it - drove the car over the mine, which went all the same; and
      the timer, running on after the car had left, let a car that came within its 10 s pass unstopped and take
      the mine in passing. Now a car in reach with a command again (`ACT_GET_COMMAND`, 0 after the stop) is
      stopped again while the timer is 7000 or more, and the timer is set to 0 when no car is within 30 px. Not
      under `#ifdef PVP`: the missions too. Played by the maintainer in a match of two games on one machine
      (Wine, sandbox, 2026-12-13): the bug before the change, "works" after it. Not measured in the rig.
  336 A factory destroyed gives back what its queue cost (`factory_log.cpp`, a hook on `Depo_Move`; BUGS.md
      F60; a player's report of a match, 2026-12-13, the maintainer: "add the refund - in single and in
      multiplayer"). The original takes a unit's price when it is queued and gives it back only when the panel
      removes or replaces the entry; a destroyed factory is deleted with its queue, so the money of the units not
      yet built was gone - in a mission as in a match. Now a factory in its death animation pays every entry's
      full price back to its army (the one being built too, as the panel's remove does) and empties its queue;
      a computer's factory too. Checked on this machine under Wine with a test line in a copy of the sandbox's
      script (both factories: money set to 1000, units queued by `ACT_BUILD_UNIT` at 6 s, `ACT_DAMAGE` 100000 at
      10 s, `GetMoney` logged each second): one game, the DLL before the change - 915 / 945 before the hit and
      after it; with the change - 915 / 945 before, 1000 / 1000 after, `factory: army 0 at 319,1035 destroyed -
      3 queued units paid back, 85 money`. Played by the maintainer in a match of two games on one
      machine (Wine, sandbox): green's factory with ten VID 20 queued (money 750) destroyed at 128 s - the same
      line in both games, `destroyed - 10 queued units paid back, 250 money`, the hashes the same up to step 8192;
      "everything worked". Not run on Windows, not in the rig; the DLL was built with clang-cl here, not by the
      project's build.
  337 The match's chat on a black translucent ground (`mp.cpp` `mp_draw_chat`, the controls card's box as
      `ui_dark_box`, `controls_card.cpp`; the maintainer, 2026-12-13: the maps have every colour, and no colour
      of text shows on all of them). A line shown for its 15 s has the box (black at 150 of 255) under itself, as
      wide as its text; with the chat open (TAB) one box lies under the whole chat - every line kept and the line
      being written - always across the picture (the left margin on the right too), whatever the lines' lengths.
      The rows go by the font's cell (`GetTextMetrics`, taller than its 14 px) with 3 px above and below and 8 px
      at the sides: the first try's rows of 17 px cut the box under the descenders (the maintainer: "the margins
      are too thin, the text is cut at the bottom"). The text and its shadow as before. Only this machine's
      picture. Seen under Wine in a match of two games on one machine (sandbox): the first try in both states,
      by the maintainer too; the wider margins on a shown line. The open chat's full width was not seen (the keys
      could not be sent to the window here). Not run on Windows; the DLL was built with clang-cl here.
  338. Network match: the sides' highlights follow the local army (`army_colours.cpp`, `depot_rows.cpp`; BUGS.md F62; the maintainer's screenshots, 2026-12-13). Ours/enemy/own-hover glows were hard-coded to armies 0/1, so the army-1 player's selected trains and buildings glowed green and the enemy's red, and the factory panel's buildable states and limit counters were counted for army 0; in a match they now follow World.army (the local army) and the local player object. Outside a match unchanged.
  The parts of the state bar are FRAME objects (texts too): `Frame_Construct` (0x40c4d0)
  takes a screen position, adds the camera to it and puts the object on `World.menu`, whose
  objects `SetPosition` moves with the camera, so they stay on the screen. Objects that
  fixes 22 and 23 add are created at the screen position (an object's position minus the
  camera); given a map position, they came out shifted by the camera - the second factory row
  showed as a sliver at the bottom right edge of a scrolled view.
  The last row and the last column of the window showed an old picture (a line of the map
  under the bar): with `Bilinear2DOperations = true` dgVoodoo filters every Blt, the game's
  1:1 present of the back buffer to the window too, and the picture came out one pixel up
  and to the left, blended, so the window's edge row and column were never refreshed. The
  back buffer is right (read in the game: the bar fills its last row). `game/dgVoodoo.conf`
  now has the setting off, and the window matches the back buffer pixel for pixel (checked
  at 1024x768 and 1920x1080; mission 1 stretched to 1440x1080 ends exactly at its edge).
  The stretch of LocoFix's screen scaling (mission 1, the menus in a window bigger than
  1024x768) is nearest-pixel since - a filtered stretch of its own (Direct3D) would bring
  the smoothing back.
  339. Network match: the state bar's and the factory list's icons in the local army's colour (`army_colours.cpp`,
      `depot_rows.cpp`, `status_bar.cpp`; the maintainer's screenshots, 2026-12-14). VID 455's four armies are the
      game's four looks, not the four sides (`setarmygamma.lgc`'s menu_gamma: the bar's normal look, the factory
      queue's yellow, a unit that cannot be built, the build choice), and a local game of another side lights the
      two that mean the player - armies 0 and 3 - in that side's colour (`armyside.lgc`'s SetPlayerSide, bar_gamma).
      A red player in a match is army 1, so the picture kept the game's green: `match_bar_colours` paints 455's
      armies 0 and 3 in the colour the local army shows (`army_shows(local_army())`, so a match of any side and a
      local game of any side go through the same tables, STATE_BAR_PICTURES and STATE_BAR_SIDE_ARMIES) before the
      bar's bigger copies are made, and `depot_rows.cpp` paints the picture each slot draws whenever it is up, since
      a level's own 455 need not be the shared one and a panel change builds the list's objects with the scale's
      copies. 455 has no per-army palettes (imageFlags 0x21), so the sprite class's SetGamma stores nothing
      (re/c/0044c000.c:2711 needs imageFlags 8); the shift is kept in armyGamma, which the drawing adds to the
      picture's pixels (re/c/0044c000.c:3262). The queue stays yellow and a unit that cannot be built untinted on
      every side, as in a local game. The game's scripts are not changed: in a local game armyside.lgc still does
      it, and in a match there is no such line. Seen by the maintainer in play (red player, this machine): red icons
      in the bar and in the build list.
  340. Network match: a click on the waiting page's join code copies it (`lan.cpp` `EX_COPY`, `game/maps/menu.lgc.patch`
      `LanCopyCode`, the note `LanJoinCopied` in every pack), with the mouse over it as over the page's buttons.
      The number was 239, which the game's `export.lgc` declares as the engine's `BreakTrain`: any map's script
      calling `BreakTrain` would have got the copy instead, silently. `tools\test_script_externs.py` found it in CI
      (the hook's constant was not named `EXTERN_...`, so the test saw only the script's declaration); it is 78 now,
      which `export.lgc` does not declare. The 239-254 range is the engine's own; the comment in `lan.cpp` says so.
      Checked by the maintainer in play (the click copies the code) and by `test_script_externs.py`.
  341. Network match: LAN passwords and internet join codes agree on CPace with fresh session nonces; internet codes
      have twelve signs. Three wrong LAN passwords stop hosting, internet hosting stops after three failed meetings,
      and each recovered match connection gets its own key. The match Hello also verifies which side sent it. The
      protocol stays at 9, which combines this with the integration's protocol-8 resume and world-picture checks.
      Checked locally in the Windows Sandbox rig: en/pl LAN match, random orders, forced disconnect at step 1500,
      and a failed first reconnect proof; both sides resumed and all 8,956 compared steps matched. CI build and
      tests passed.
  342. Network match: the copied join code comes with the game server's name, a line each, and the code's field takes
      the code out of a pasted page (Yeriyahu's advice in #30: paste the code alone, the host's two lines as they
      are, or a full phrase - "Destiny by Least Authority : 7/K3XM/9TQ4/H7WB"). `LanCopyCode` puts
      `server name\r\ncode` on the clipboard; Ctrl+V in the code field (focus 4, `field_wndproc`, `code_in_line`)
      scans the pasted lines for the first part `wormhole_key::code_of` reads as a code and fills the field with
      it, else with the first line as before. No server is chosen and no joining starts: the player still picks the
      server and presses JOIN GAME. The other fields keep the first line. The note to the player (`LanJoinCopied`)
      stays the same text in every pack. Checked by reading; not seen in play yet.
  343. In the held editor level everything standing past the map's frame is drawn whole again, the liquids' tiles too
      (editor-ground.md "The map's frame"; the maintainer, 2026-12-16): since 262 the parts of those tiles past the
      frame were painted black after the whole scene (`draw_map_frame`), so over the rails, embankments, towers and
      reeds there as well - a black strip over the top line with the objects visible again above it, and an embankment
      ending at the bottom line. On ChokePoint the water tiles at y 64, level 25, reach 25 px over the top line and
      those at y 1600 about 103 px under the bottom one. The black fill is gone; only the editor drew it.
      Checked in the test rig on ChokePoint at 1920 x 1080, before and after: the top and the bottom edge, zoomed out
      to 80 %, and Run the level, which looks the same.
  344. Editor, Train arrivals: THEN has the same list for every army - STAYS (not the enemy), DRIVES TO A POINT,
      PATROLS, GUARDS A POINT (ours, the neutrals' and the pirates': an area of - n PX + round the point), ATTACKS
      (FROM THE ENTRY or FROM A POINT picked, driven to first) and TARGET (an object picked on the map), with TAKES THE
      CARGO as before (editor-mission.md "Attacks, guards and targets of the arrivals"; the maintainer, 2026-12-16).
      The enemy's attack from the entry, guard and patrol stay its AI's tasks; the rest is the runner's
      (`ArrivalFight`), takes no AI slot and waits for none. A neutral arrival that attacks fights every side, that
      train alone. A train that attacks never goes back to its entry: from the entry it waits at the rail point
      nearest the middle of the map the track leads to. A player's own order to such a train drops its arrival order
      for good (`PlayerOrder`, LocoFix's script function 180, `player_orders.cpp`: seen around the player's input and
      a network match's commands only); a captured train loses it as placed trains do. A guard takes a hostile train
      only while it is itself within 2 radii of its point. A map without these choices is written as before, byte for
      byte (its runner compared with the one before). An arrival's screen with more rows than the panel holds puts
      EVERY beside WITHOUT END and, if need be, its rows of text closer, so nothing runs into the bar; those that fit
      look as before. Seen in the test rig: the scripts compile; ours attacking from the entry (target after target, the
      second wave came in) and from a point; a neutral attacking the enemy's train and, in another run, ours, the
      neutrals' rule unchanged; the enemy attacking from a point; both TARGETs firing at their building; the enemy's
      AI tasks in the AI's slots as before; a player's order dropping the arrival's order, the next wave attacking.
      The
      crowded screen seen in English and German; the 20 missions and a network match of 3 minutes with random orders (on
      a map without these arrivals) passed. Not seen: these arrivals in a match, a captured fighting train, a full
      pool, a target destroyed.
  345. Editor, Ground height: a drag no longer leaves a wall's depth over or under level ground (editor-ground.md "The
      relief and the heights of objects"; `ground_relief`). Each frame of a drag draws what changed since the frame
      before against the stroke's start picture, whose walk covered that frame's rows alone: ground an earlier frame had
      moved was paired with a row it never showed and took that row's depth, and later strokes carried it on. The walk
      now covers every row a drawn point can have shown and every old ground in front of it. Maps saved with such depth
      are not repaired at a load (REPAIR does it where drawn). `tools/ground_fuzz.py --relief` adds pits filled by a drag
      and checks every pixel's depth on maps without liquids. Seen in the test rig (a pit filled by a drag: 428 px up to
      68 levels off before, 0 after; a canyon flattened over: 5455 px up to 70 levels off before, 0 after, and 0 after
      undo). The strip under the last row, which this entry also redrew over more columns (its streaks gone in the rig,
      6 ms a frame against 1.9, then 3 ms), is ground of its own instead since 347.
  346. Editor: the held level is always shown in the light of its time of day, chosen by four buttons at the top
      right, and the Track tool sets its rails' colour (editor-ground.md "The time of day" and "The colour of a kind";
      the maintainer, 2026-12-16). DAY, EVENING, NIGHT and MORNING stand on a plate of their own over the music
      player, in its look, and are Mission settings' TIME OF DAY (START_DAYNIGHT): one value, a click there is the WORLD
      page's change - one step of the history, the map not saved -, and the level is shown in that time's light with
      the script's own GAMMA1-4 after a load, a new map, a change in either place, undo, redo and the way back from Run
      the level. On a campaign's mission or a map with the author's own script the buttons only show the light and the
      map keeps its time; the tip says so. The object's panel loses SEEN AT, which showed it only while open. The map's
      own light (its GRPH) is put back around every write, so a map nobody changed is saved byte for byte as before;
      the light reaches nothing else that is saved (the ground's tiles take it as their tint when drawn, the
      interface's pictures, VID flag 0x800, none). The Track tool's row has COLOUR after RAIL: the panel's KIND'S
      COLOUR rows for the kind chosen there - the same setting -, the colours as framed swatches named in their tip,
      OWN... opening the channels; the RAIL pictures show their kinds' colours. A script without GAMMA1-4 now gets
      daynight.lgc's values, not the template's. Help pages 1 and 47 and the six packs' texts follow. Compiled, the
      packs checked (`check_lang.py`). Seen in the test rig: evening and night, undo and redo, Run the level, a rail
      kind coloured and taken back, the rows in English, German, Hungarian and Russian; the sandbox saved in place by
      the build before and by this one, and after NIGHT and DAY, has the same script, picture, OBJ and GRPH; the 20
      missions passed.
  347. Editor: the ground between the map's last row and its frame is real ground, rows of cells of their own (editor-ground.md
      "The map's frame"; the maintainer, 2026-12-16: "let us build the map out properly so that it finally stops breaking
      there"). The editor keeps 51 rows past the GRID's last (the ground is 0-400, so no row further on is ever seen), and
      every ground tool reads and writes them as any cell: raise and lower, FLATTEN and Alt+click, SMOOTH, RAMP, ROUGH,
      REPAIR, the Water tool, the cursor's cell and level, the brush's cells, the contours, a building's footprint, undo
      and redo; the relief and its walk draw and check them as any ground. One rule gives a map those rows: its
      `<map>.band` (formats.md "Map files"); without it, what its picture shows there; a cell the picture shows nothing
      of, and a map whose picture cannot be read, the nearest cell shown above it in its column, else the last GRID row.
      The file is written only when the rows differ from what the picture gives, so a map whose rows never changed gets
      none and is saved as before, and a new map is flat; a file of another GRID, cut short or damaged is said in
      LocoFix.log and left out. Run the level keeps the rows, the exchange and the mods' zips take the file, and Map size
      carries them (grown, they become the map's rows; cropped, the rows past the new edge are its old ground), drawing
      the new picture by the relief's walk, lit by the slope, and carrying `<map>.lakes` with the lakes' ground there.
      The Water tool's eraser gives back each pixel as it was before the water, after a save and a load too
      (`<map>.lakes` holds the pixels water lies on); the depth's repair at a load weighs the GRID's own rows only, so
      a map only opened is repaired as its GRID says. The engine's GRID, play, the scripts and matches are as before:
      nothing in play reads the rows (the played picture is drawn with them), and objects past the last row keep the
      height the editor saved while they stand. Until then that ground was made up from the last row and every tool
      there worked on the last row. A test build logs Check the track's count with no square left out, for
      tools/ground_fuzz.py (`--relief`: ground shaped at the edges, a lake laid and taken away on it - saved and loaded
      between half the time -, Map size grown and cropped; its rig run takes the steps through a script file).
      Checked: models in Python of the relief (30 strokes of five tools along and across the old edge at levels 70 and
      200: 0 px off a full redraw), the eraser (a lake on shaped ground in the middle, at the edges and corners, in the
      session and saved, loaded, grown: GRID, depth and colours exactly back), Map size (grown and cropped both ways:
      0 px off a full redraw) and the load's repair on ChokePoint's and thecliff's files; the file's reader and writer
      (`tools/test_ground_rows.py`); built. Seen in the test rig: water laid over the old edge, saved, loaded, erased, the map grown and cropped (0 px off), the random series. With it: a Ground height stroke leaves a liquid's
      effect marks at their liquid's level (FLATTEN over a lava lake lifted four of them 27 levels, over no lava), and
      tools/ground_fuzz.py clicks the brush's SIZE, STRENGTH and EDGE by their words (test_game.ps1's T step, which a
      test build answers for the tool's rows too) and sets Paint's brush at each seed's start - its fixed places missed
      Ground height's SIZE and took Paint's STRENGTH + for -, so its paint checks judged strength-1 strokes as full ones.
      Map size cropped keeps a liquid's tiles drawn over the rows past its new last one (`edit_outside`, the rule
      `frame_tile_rows` lays tiles by): it took every tile whose square lay past the new height, and the lake's bed in
      those rows - kept as the map's old ground - showed dry, up to 33 levels under it (the test rig's --relief series,
      seeds 41, 43, 44).
  348. Editor: one model of every water of the map (editor-ground.md "The waters' model"; the first stage of the waters
      as layers, the maintainer's plan of 2026-12-16). The tiles of a kind and level that touch or overlap are a layer, a
      750 region is one, a tile marked {174, id, 0, "Watr"} is its id's (read only); each with its generators, its splash
      regions - those that splash it in play and its own in the editor, two rules kept apart - and fogs, and an index of
      the screen for the questions where the water is. It is read from the objects when
      a level is held and after every step that changes a water's object, done, undone or redone, and changes nothing a
      tool does, nothing saved, nothing in play. The kinds' table is one (`water_layers.h` KINDS: the Water tool, the
      Region tool, the rising water and Mission settings read it). In test mode the step `W<tag>` writes the model, its
      invariants and the time of a rebuild to LocoFix.log, and the editor's old water helpers ask the model too and
      write where it answers otherwise. `tools/water_layers.py` reads the same model from a .map file. Checked:
      `tools/test_water_layers.py` (on a 4096 x 3072 map full with 50 layers a rebuild 21 ms, a million point questions
      38 ms) and the twin on the 20 missions and 25 players' maps; built. Seen in the test rig on 12 missions (l01, l05-l09,
      l11-l13, l15-l17) and 6 players' maps (ChokePoint, Detour, MPMap, permafrost, Road to home, Vulcanic Uprising): the
      invariants held, the model kept was a fresh read's, no shadow difference at the load, a rebuild 0.01-0.31 ms, a
      million point questions 19-35 ms, the dump the twin's; the parts the engine links to a generator (each bubbles
      206's ripples 337, never saved with the map) are no map objects and left out, as the twin counts them.
  349. Editor, Ground height: REPAIR is a button, REPAIR MAP, apart from the modes (the maintainer, 2026-12-16: "REPAIR
      should rather be a button that repairs the whole map, not smearing with a brush"; editor-ground.md "REPAIR MAP").
      One click puts the picture's depth of the whole map, the rows past its last one too, to the ground each pixel
      shows; no height, colour or object changes; one step of the history, the map changed only when a pixel was; the
      status line says how many were put right and how many were left and why. It is the load's repair in another scope,
      one rule for a pixel off its ground; the load stays as careful as it was. A liquid's bed and shore stay (its tiles'
      squares - since the test rig's random series of 2026-12-16 only those, Check the track's own rule: the Water tool's
      pixels and cells under a lake it also left lay in a dry square once the eraser took its tile, 128 px up to 10
      levels over the ground left by the button), and so does a mission's own relief: the
      map's picture is compared with the missions' own pictures where the player has them (read only), and a map begun on
      one keeps every pixel that still shows the mission's relief at its ground point; a picture the editor made itself
      has none; when the source cannot be told, every off pixel is left and said. The sixth mode, its texts and `M`'s
      step to it went; the help page 50, the six packs, GUIDE.md and tools/ground_fuzz.py ("damage": damage put in by
      the test build's new O<kind> step, then the button) follow. Checked in a model in Python: damage of four kinds on
      eight new maps put right to 0 px outside liquids, a second click finding nothing; l05, l12, l15, l18 untouched -
      0 px changed; ChokePoint 0 and thecliff 264 px put right. Built. Seen in the test rig: the four kinds of damage put right to 0 px, the second click nothing, undo and redo; mission 15 in 0.5 s. With it: Paint (and the
      gravel bed's eraser) gives each ground point a pixel shows at a grazing angle its own colour in the land, not the
      pixel's - FLATTEN over a lake's bed painted over left vertical streaks of one colour (an old fault, seen in the test
      rig on the build before the rows past the map too).
  350. Waters as layers, stage 3 begun (editor-ground.md "The waters' model"): a water's mark {174, id, 0, "Watr"} is
      taken out of its object's stack when a level is loaded to be played, before the first update (`water_play.cpp`,
      as the mirror's, the targets' and the baked shadows' marks are), its id kept in a table rebuilt at every load in the
      order of the world's lists; in the held editor the marks stay. A water's own region holds no walker
      (`water_regions.cpp`): World_FindRegionAt leaves the marked water regions out for every civilian and creature, and
      on a level without one it is the engine's own, unchanged. The editor can carry a plan of `water_layers.h` out on the
      held level (move, level, erase, copy, a strayed region taken back), and the test step `W:<operation>` runs one with
      no interface; its step of the history comes with the editor's part, still to be written. No map has marks yet:
      nothing changes in play. Checked: `tools/test_water_layers.py`; built. Seen in the test rig: mission 16's lakes moved, levelled, copied, erased, saved, opened and played; missions 11 and 17 step for step as before.
  351. Editor, three old faults the test rig's random series found (2026-12-16, seeds 21, 23, 24): the Water tool's eraser
      weighed a square's water every 8 px and took the tile of a square whose last rows were still under the level - they
      showed as a dry hole, 11 px up to 24 levels deep - now pixel by pixel, as laying a tile does (`square_wet`); a step
      that holds an object twice keeps its first state before it - a Water tool stroke that laid no tile (every square held
      by another water) made its splash region and took it again, and undo brought the region back for good (one region
      left after Undo-all); the Region tool's sheet taken away takes its region over the whole map along when the kind's
      tiles left are a lake's of the Water tool under its own region - it stayed while any tile of the kind was on the map
      (a rain region left). Built. Seen in the test rig's random series.
  352. Editor: the height tag (editor-ui.md "The height tag"; the maintainer's wish of 2026-12-16: the height of what is
      raised shown in a sensible place, not in the message at the top left, which is hard to read). While an object,
      several, a region or the Region tool's sheet of water is raised or lowered - PgUp / PgDn / Home, Shift+wheel, the
      object's panel's LOWER / RAISE / ON THE GROUND, LEVEL - + in the rows, the placing's HEIGHT, and undo or redo of
      such a step - a small plate in the rows' look stands beside it with its level and the change since this raising
      began ("HEIGHT 86  +16"; several: their lowest..highest level), and how far that is above or below the ground
      there (water: "4 BELOW: HIDDEN HERE"); a thin line runs from it down or up to the ground, with a foot mark. It
      goes 2 s after the last change; the message at the top left stays as it was. Only the view: nothing in the map,
      the history or the play. One call for every such place (`height_tag::show`, `editor_height_tag.h`), which the
      waters' own panels can use later. With it: PgUp / PgDn / Home while placing an object whose height the track
      decides (a fort, a factory, a semaphore...) say so and leave HEIGHT as it is - they said "the object to place: 48
      above the ground" and the preview stayed where it was; and an object below the ground is said "VID 162: 16 below
      the ground" (it said "-16 above the ground"). The plate's words and place tested
      (`tools/test_height_tag.py`); built. Seen in the test rig at interface scales 1 and 2.
  353. Editor, the Water tool: the cells and the picture never part (`ground_depth_follow_stroke`, at the end of every
      stroke, both buttons, a part of its step). The picture follows the cells - they are what objects and units stand on,
      and it holds for maps saved before as for new ones: every pixel the stroke changed, or whose ground lies on a cell it
      changed, more than 2 levels off that ground goes to it, unless that would show or hide its water under a tile (the
      water painted stays where it is); on a campaign terrain's picture one the stroke did not change keeps its own relief
      in a square agreeing under 90 % with its ground; a bed's colour raised out of every tile gets the ground's colour.
      Before, the eraser gave the land back to the picture where it did not raise the cells (a FLATTEN pit under a sheet,
      saved and loaded: 21,119 px 137 levels over), and the left button lowered pixels where it laid no tile (a held
      square, the rows between two levels' squares) and cells past its pixels at the squares' edges (old faults; the test
      rig's random series, plain seeds 22, 23, --relief 42, 43, 44). In a model on those exports the pixels off their
      ground outside the tiles go to 0 (198, 32, 1,064, 24,065 before), no pixel of water shown changes. The square of a
      tile the stroke takes away follows too: an eraser stroke left the picture off under a tile it kept (its water
      shown), and the stroke that took the tile later had changed nothing there itself (the test rig, --relief seed 44 on
      the candidate: 8,764 px up to 110 levels over, one square; the model had taken the whole map as one stroke). Left:
      under a tile, the band between the shore the brush painted and the one the cells give (7,500-20,800 px a case) -
      closing it needs the cells to follow the painted water. Built. Seen in the test rig's random series (that square 0 px off).
  354. One set of scripts for every edition (setup.md "One set of scripts for every edition"; the Discord report
      "Unable to connect", 2026-12-16: two players of v0.2.15-beta.2 who changed nothing, refused at every match with
      "maps\script 452ac69d vs 3d849af2, the script's logic 43ac7309 vs c0642ce8"). The Russian Steam depot ships six
      scripts of an older build of the game (its `constants.lgc` and `logo.lgc` are byte for byte the English
      beta/demo disc's); the English, German, Hungarian, Polish and Portuguese depots and the Czech and Polish CDs all
      have the later ones. Built from the depots as v0.2.15-beta.2 builds them, `maps\script` hashes to 3d849af2 from
      the English depot and 452ac69d from the Russian one - the two values of the report. `build.py` (and Setup) now
      makes each of the six the later file before anything of ours (`game/editions/ru-steam/`, checked by SHA-256),
      and `tools/test_edition_files.py` fails when two editions built with our changes differ in a file a match
      compares; built from both depots, the two games agree in every such file, `lang\` too. What changes for a
      player whose Steam copy is Russian, in every mode: the end screen's score no longer counts Charybdis's
      mortars (VID 258, weight 7) and its second part (VID 260, weight 5) among the units destroyed - the score is
      shown, kept as the mission's best in the player's record, summed into the rank and the high score tables,
      and decides nothing in play; mission 5 has no day and night background sounds (sounds 138 and 137 - the
      later build turned them off); mission 7 sends 30 flies on every difficulty (40, 50, 60 before) and says
      "Flies killed: N" at each one; the menu's player line lays out the score and rank as in the other languages
      (`%-20s` / `%25s`), a new player's name takes up to 12 characters (13) with no upper bound on the
      character's code (`ch<='z'` before) and a backspace on an empty name does nothing; the intro's movie names (`.avi`) are not played either way (the intro has
      no movies, changes above). Built and compared; A match between a copy of the English and one of the Russian edition played in the test rig; missions 5 and 7 of the Russian edition not looked at.
  355. Network match: which files differ, said in words (lockstep-design.md section 13; the maintainer's wish of
      2026-12-16: "handier and faster than guessing"). Two games whose files differ were told so only with hashes,
      after both had started into the match and come back. Now: (1) before the match, the menu's handshake
      (OL-LAN 6, and through the internet the meeting's phases 1 and 2) compares what the match will - the scripts the
      map's level includes, the map's files, `objects.res`, the mods in use - and where a sum differs the two games
      send each other the lists (each file's size, hash and state against `logs\installed.tsv`, the build's own new
      list) and the page says, in the pack's language on up to five lines, which files (the first three, "and N
      more"), whose copy has them changed and what to do - Setup again (it puts the game's files back; the player's
      maps, high scores and progress stay: checked in `build.py`/`installer.py`), the same copy of the map, the same
      mods (named: only here, only there, another version); two copies as Setup installed them that still differ are
      called the game's fault, never the player's. (2) The match's own check (Hello 10) stays the last word and sends
      the lists too, for what only the level knows (the pictures, the script's logic: then whose language pack is
      changed); the page the game comes back to says it the same way. (3) What is compared: the scripts the level
      includes in place of every `maps\script\*.lgc` (a leftover or a mod's script no level includes no longer refuses
      a match; a file outside `maps\script` that the map's script includes is now compared; the logic still covers all
      the compiled code), the mods without their developer list's pages (written in the player's language when first
      opened: two games of the same mods parted by them) and their scripts apart; the table of everything a match reads
      and what can part it in lockstep-design.md section 13. (4) The other failures in words: the host's computer
      refused the connection, or nothing came back (a firewall, a VPN's address to be used); both versions named; the
      other player of another protocol. (5) The problem report holds the last three matches' logs (`mp-1.txt`,
      `mp-2.txt` kept), every refusal with both sides' lists and editions (`logs\mp-refusals.txt`), and
      `multiplayer.txt` (the build's list against the files, `maps\script`, the mods, the PvP maps' hashes); Setup's
      log says what it was installed over; after a refusal the MULTIPLAYER page offers MAKE A PROBLEM REPORT, the
      host's waiting page too. (6) The Hello keeps protocol 9's 172 bytes, the new fields follow in a message of
      their own: a game of 9 says the protocols differ, not "no handshake". (7) The Russian pack gets the
      multiplayer page's and messages' texts it lacked (80 lines; it showed them in English). No
      password, code, key, address or name in any of it. The lists from the other side are untrusted: bounded and
      checked whole (`mp_files.h parse`). Tested: `tools/test_mp_files.py` (266 checks: the parser with hostile and
      random input, the comparison, whose, the words, the page's fit, the includes); built, no new warning. Seen in the test rig over a local network: a changed script, picture and mod on one side, an unused script, the desync report; not tried through the internet.
  357. Editor: one rule for height (editor-ui.md "One rule for height"; the maintainer's decision of 2026-12-17).
      Shift+wheel and PgUp / PgDn change the height of what the tool works on, whatever the Menu's WHEEL: ZOOM / TOOL
      says, and Home puts it back: the selected object (a region its level), HEIGHT of the object to place and of the
      Decals brush, the Bridges tool's height on top, the Track tool's ramp, the Region tool's sheet of water or lava
      (its LEVEL, as LEVEL - +). An object moves 4 a notch or a key (Shift with a key 16), a sheet 1 (Shift with a key
      4). The Water tool's lake takes its level from the water there or the ground: the keys say so, and in a stroke
      (Shift is the eraser) do nothing. Paint, the gravel bed and Ground height have no height of their own: Shift+wheel
      sizes their brush as before; Ctrl+wheel stays the tool's own everywhere. Before, Shift+wheel turned the object to
      place and sized the Water and Decals brushes. The height tag now also shows for the Decals brush, the bridges'
      height (also their row's - +) and the Track tool's ramp (also its row and Ctrl+wheel). The status lines, hints, a
      tip, three new messages, help pages 4, 23, 30 and 32 in the six packs and the guide name the keys. The rule tested (`tools/test_height_rule.py`); built. Seen in the test rig with both settings of the wheel.
  358. Network match: the Esc menu no longer ends a match in a DESYNC (four host reports of 2026-12-17, v0.2.15-beta.2:
      steps 1968, 25244, 33152, 61088; lockstep-design.md section 8, determinism-rules.md rules 15-16). (1) The
      OPTIONS page's processor cores row (`opt_cores`, `opt_cores_name`, `opt_cores_value`, `optfields.lgc`) and the
      briefing's editor row (`menu_editor_dark1`-`4`, `menu_editor_plate`) were missing from `LOCOFIX_DET_SVSKIP`:
      the page opened on one machine made interface objects whose numbers went into the script variables' hash
      ("sv") - in the reports the host's dump has them 0, the joiner had opened the settings. Now skipped; nothing
      outside the menu's files names them. `tools/test_script_view_vars.py` (CI) fails on a global of our scripts
      that is neither skipped nor named as shared with a reason; with `--game` it follows the call graphs of the PvP
      levels: a hashed variable the menu or the end screen writes, a skipped one the simulation reads, an `iff` that
      only the menu runs. (2) The menu darkened the map's light (`SetGamma(MENU_GAMMA)`) and put back the light it
      had found when it closed; `daynight.lgc` reads the light (`GetGamma`) when the rain or the night comes and
      turns the street lamps (157 / 158) by it - so one machine's menu changed its own world alone, possibly minutes
      later. Under `PVP` the menu leaves the light alone (it is not darkened in a match). (3) Its `Pause(0)` (on
      closing) is left out under `PVP`: the menu never paused a match, and once the match is paused for both one
      machine's `Pause(0)` would let its game run on. The rest of what opening, using and closing the menu does was
      followed and reaches nothing the simulation reads: its objects are B_Frame / B_Text (outside the hash, no
      random draw), `Effect`, `PlaySFX` / `StopSFX`, `ScrollLock` and `SetStateBar` are the drawing's, the sound's
      and the view's (none calls the simulation's `rand()`), the settings go to the registry and to LocoFix's
      drawing, minimap and worker pool (whose results are the same for any number of threads), functions' local
      variables are not hashed, and MenuTact's one `iff` runs at the first step on both. Built; the single game's
      scripts are the same but for comments; seen in matches of two games in the test rig.
  359. Network match: every destroyed factory comes back with its own build list (lockstep-design.md section 8; 326
      gave each army's last destroyed one's). Under `PVP`, `dDepoDestroy` keeps a factory's list and orders by its
      place and `dDepoBirth` gives them to the factory that comes back there (`depo_keep[]`, `DepoKeepSlot` in
      `ai_default_event_inherit.lgc.patch`), whatever its army: two factories of one army no longer both come back
      with the one destroyed last, and a captured, neutral or pirate factory gets its own. A place with nothing kept
      falls back to 326's lists. The queue is not carried over: a reborn factory starts with an empty queue and no
      entry being built (its `Depo_Action` releases a unit only for one), so nothing is built free after 336's
      refund. Not changed, as in the single game: a map rule that adds a unit to a factory at a time while it lies in
      ruins finds no factory. The single game's script is the same. Built; seen in matches of two games in the test rig. The rig's hook
      `LOCOFIX_MP_DEPOTEST` (test mode only: factories destroyed, captured, given a unit at given steps, every
      factory's list in mp.txt) shows it.
  360. Network match: the pause (lockstep-design.md section 14; the maintainer's wish of 2026-12-17). Both players'
      Esc menus open hold the match for both at the same step, with PAUSE at the bottom; it goes on when one of them
      closes. P asks for a pause ("The other player asks for a pause - P: agree"); the other's P agrees and the
      match is held at the same step on both; P again withdraws; an ask not answered lapses after 15 s, and the same
      player asks again only after 10 s more; in the pause either P counts 3, 2, 1 on both screens and the match
      goes on. All of it travels as a command of the turns (`C_PAUSE`, protocol 11), its rules kept per player
      (`mp_pause.h`: "every active player asked", "every active player's menu open" - more players need no other
      rules; where the code still assumes two is listed in the design). In a hold the turns, the chat and the hash's
      comparison go on and the picture with them; the world does not move: the objects' updates and the map's logic
      are left out (the engine's own paused branch at 0x423afb taken, the script's main running only MenuEnd and
      MenuTact), the clock is World_Pause's and is put back at the end with every object's time, the wind and the
      rain's drops stand, the sounds stop. The camera, the zoom, the minimap, the selection, the hints, the chat, F1
      and the Esc menu work; any other order becomes none ("No orders during the pause"), and one sent before the hold
      began runs at its end. A connection lost in a hold is made again as ever, leaving ends the match for both, the
      60 s limit is never met (the packets go every turn), no hold begins after the result. In a match the P key is
      the pause's (in the chat's line a letter); the single game is unchanged. Texts in the six packs, the keys' card has the row, GUIDE.md and PRZEWODNIK.md say it. Tested:
      `tools/test_mp_pause.py` (133 567 checks: the rules, the fates of commands, three players, two machines
      deciding alike over random commands); built, no new warning. Run in the test rig: sequence-pause.txt.
  361. Every player's options stay their own (lockstep-design.md section 15; the maintainer, 2026-12-17: "all options
      on each individual's side, built so that it scales"). The table of every option - the settings pages, the
      launcher, the engine's registry values, the keys - with where it is kept, who reads it and where it ends:
      view, sound or input, or compared / set aside in a match; none reaches the simulation, the hash or a message.
      No new exception found (the cores row and the menu's light were 358's; the difficulty answers 2 in a match;
      the worker pool's only users are the editor's). The mouse swap: only which physical button is the engine's
      first; a command carries no button, so both make the same command. The menus take the physical left button
      whatever the swap - after a swap the SWAP MOUSE BUTTONS row switches back with the left button, not the right
      (as in the single game). Kept so for later options without a list to remember: `tools/test_player_options.py`
      (CI) finds the options by their names (the pages' SetReg, LocoFix's registry names) and fails on a place in
      LocoFix that names one without a reviewed reason; `tools/test_script_view_vars.py --game` now reads the
      scripts as a match compiles them (`#ifdef PVP`, code after a first return left out) and fails on a simulation
      function calling a script function that reads this machine's state (GetReg, the input, the screen ...) without
      a reviewed reason. A prefix rule for the OPTIONS page's variables (`opt_` skipped by its name) is proposed in
      the design, not made.
  362. Network match: its texts in the player's language (the test rig's first pause match, 2026-12-17: a Polish
      game showed the pause, the lost connection's window and the chat in English). (1) The Polish pack had MpLost*,
      MpConnecting - and with them 360's MpPause* - under a second [MouseTips] header of strings.override.ini, where
      LocoFix's lookup in [Editor] does not find them: moved into [Editor]. `tools/test_lang_sections.py` (CI) now
      fails on a key LocoFix reads from [Editor] that a pack has under another section. (2) The chat's names (Say,
      You, Opponent) and the hint at the match's start were English in the code: now the packs' MpChatSay,
      MpChatYou, MpChatOpponent, MpChatHint (the log keeps the English hint). (3) The pause's lines go above the
      chat's lines, however many and with the line being written; the chat's lowest row stands above the state bar
      at every interface size (it was placed for size 1). (4) The menu's darkening as a picture (360) is taken out:
      the objects turned green while the ground kept its colours; a match's menu does not darken the map. (5) A
      C_PAUSE gets its X line in mp.txt as any command that ran, and the reasons of REJECT / KEEP go on a line of
      their own, so mp-test's summary matches them.
      (6) While this machine's Esc menu is open the pause stands at the picture's very bottom (the state bar is hidden),
      clear of the menu's CONTINUE button (it covered it at 800x600), the chat's lines above it.
      (7) The chat is drawn at the interface's size as the pause is (at size 2 it stayed small beside the rest), its
      lowest box above the state bar at every size, a line too wide for the picture - the hint, in every pack -
      wrapped at its spaces; the pause's rows are wrapped to their room too. The rig's sequence-depo-build.txt has
      each player build in their rebuilt factory.
  363. Network match: a map of one's own in HOST GAME's list without editing a file (lockstep-design.md section 2,
      "The maps"; the maintainer, 2026-12-17: "a more convenient way to add a map to multiplayer than only flagging
      it in the editor"). The MAP row offers, after the lines of maps\pvp.lst (as they are), every installed map whose
      own script says it is a match map - the editor's Mission settings > MULTIPLAYER > MATCH MAP, `#define PVP_MAP`
      not 0 outside comments in the script's first 64 KB, read as bytes (`mp_maps.h marked`) -, found and titled as
      the custom maps page does (never the scratch folders, the template, the campaign's or a players' campaign's
      missions), sorted, no doubles, at most 200; read when the page opens and at each step of the row, so a map
      switched off or removed is gone without a restart, and the map hosted is the one the row showed. The row steps
      ten maps with Shift. The joining side looks the host's map up in its own list by the same rule, the same path but
      for the case of its ASCII letters, its own entry taken (`mp_maps::find`: never "..", a drive, a path as sent; nothing of a map is ever sent or
      downloaded), and says what is missing: the map, or its switch, and what to do. A map whose path cannot go on the
      wire (a space, a letter outside ASCII, over 64 characters) is not carried but said: in the editor when MATCH MAP
      is switched on and after the save - also a save under a new name and a rename, which move the map (otherwise the save says
      "in HOST GAME's list"), on the MULTIPLAYER page's
      lines and in LocoFix.log. Found by the test: a map made a match map in the editor did not compile in the match
      (`Undeclared identifier 'ArrivalsTact'`, back to the menu) - the editor wrote its match function (PvpApply,
      `<editor pvp>`) right below header.lgc's line, above the arrivals' block whose ArrivalsTact it calls (on a script
      with no arrivals' runner it called it all the same); the block now goes below the arrivals' block (an earlier
      save's block is moved there on the next save) and calls ArrivalsTact only when the script has the runner; the template's empty match block
      (`game/maps.new/template/template.lgc`) stands below the arrivals' block too. After the save of a match map the
      editor compiles its script as a match compiles it (PVP defined, only compiled: `script_check_match`) and the SAVED
      notice says the first error. The note of the maps not offered stands on HOST GAME's page alone (LAN and internet:
      LanText 23-27), not on the other pages of MULTIPLAYER. Found by the same test: a map saved twice gave another
      script each time - the trains' orders (`order_*[]`, the enemy's `ATA_PATROLn`) were written in the order of the
      objects' addresses, which differ at every load; they are written in the order of the trains' places now
      (`edit_train_patrols`). Texts in the six packs, GUIDE.md and PRZEWODNIK.md. Tested: `tools/test_mp_maps.py`
      (the mark - on, off, commented out, in a block comment, a big file, CR / LF / CRLF -, the path rule, the lookup
      refusing "..", absolute, a map not listed; another case found as this game's own entry); built, no new warning. Checked in the test rig (two games over
      127.0.0.1, the page by its keys): a map saved and switched in the editor is in the MAP row, hosted and joined, the
      match ran with every step's hash the same on both sides (6241 steps), also with the joiner's folder and files
      spelled in lower case (3105 steps); the joiner without the map, and with it switched off, is refused with what to
      do; a map switched off leaves the host's row; a name with a space is said in the editor and on the page.
  365. Mods: a mod's script that seemed not to load the first time (mods.md "A mod's script"; a modder on Discord,
      2026-12-17: "I tested script with `Log` and there is nothing in the output", three hours later "it probably just
      didn't load first time"). Three ways it was silent: (1) the mods' scripts were read once a run, at the game's
      first level load, so a script written or changed while the game ran was not seen before the next start - now
      each level load compares them with the disk (contents only) and reads, renames and checks them again when they
      changed (not in a network match); (2) the scripts' `Log()` writes to this run's dated error log, which becomes
      `logs\error.log` only when the game closes - the line "mods' scripts started" now names that file; (3) a mod with a
      ready script that the map does not use (no object of it on the map, placed and not saved, a map of a version
      before 0.2.14 with no `.mods`), a level held in the editor, a level left before its first step of play - each now
      has a line in `logs\mods.txt` and `LocoFix.log`, and the editor's status line says which mods' scripts a map
      opened runs, and, back from the quick test, whether they started (5 new texts, every pack). MODDING.md "Seeing
      that your script runs". Built, no new warning; `tools/test_mods.py` 102 of 102; seen in the test rig.
  366. A map's script held to what the game's own scripts do (engine.md "What a map's script may do";
      `script_safety.cpp`, `script_paths.h`, `script_disk.h`, `world_script.h`, `briefing_pages.cpp`, `custom_maps.cpp`,
      `editor_exchange.cpp`). Open until now: `FCreate`, `FOpen` (`r+t`) with `FWrite`, `Save`, `SaveDemo` wrote any
      file inside the game's folder (a program or a library beside the exe, the game's scripts, another map); `SetReg`
      any value under `SOFTWARE\Gromada\` (in `HKEY_LOCAL_MACHINE` for a game run as administrator), `GetReg` read any
      key; `Load`, `MenuLoad`, `PlayMusicFile`, `PlayMovie` (also an address or a playlist), the briefing's pages, an
      `#include`, a text object's or a picture's file opened a server's path (Windows connects and offers the user's
      sign-in); the engine took a script's numbers as its own pointers - a `FILE*` in `FWrite` / `FRead` / `FClose` /
      `FEof`, an object (`Script_PopObject`, `World_PopObject` returned any value), a stream or a text in acts 80, 81,
      120, 122, 123, 200 (`Action`, `AddCommand`, `MenuAction`, `SetCommands`) - and bounded no index of an array or a
      pointer variable; the compiler copied an `#include` name into 1024 bytes of its stack unchecked and loaded a file
      starting like bytecode as code; LocoFix's own `StartEditorMode` put a map's text between quotes on its command
      line, and the network game's and the custom maps page's functions answered any map; File > Import map took a
      package's files of any kind and name, with no limit. Now: writing is allowed, not refused - a data file in the
      running map's own folder (the quick test's copy: the map it stands for too) or a map's high scores in `maps\`, the
      path judged as Windows takes it and the disk asked through handles held until the engine's own open (the folder no
      junction or link; a file there judged as itself, removed through that handle and made anew: a second name keeps
      its content - the test rig's folder of game copies counts no hard links, where the first version wrote through
      one); `FOpen` always read-only; files only those `FOpen` / `FCreate` gave; a value that is no object is none (by
      its flags); the pointer acts refused (120 and 123 only with the address of a script's own text, as export.lgc's
      `CreateText` gives it); an index outside the script's values its first value, counted; a text's character written
      only inside the text, `charat` outside it 0; an act only 0-255 from a script and judged by its low byte as the
      engine takes it; an act's object (var1 of 32, 34, 74, 150-152, 158, var2 of 85) only 0 or a live object, a weapon
      slot of 92 / 93 only 0-9, `ACT_CYCLE_STACK` only within the object's commands, act 74 to an engine with var2 and
      var3 only 0 or points of the rail map - at all four doors, a `SetCommands` text read command by command as the
      engine reads it; an object a script gives only one of the world's objects now (counted from `Object_Construct` to
      the end of `Object_Destruct`, `live_objects.cpp`) and never a value that is also a text; `Printf` only one
      conversion of d i u x X c s that fits its value, its width and output bounded; `AddUnitLimit`'s army 0-3 or 255;
      the registry written only in the Players key's 19 kinds of value, read only under `SOFTWARE\Gromada\`; no other
      computer's path or device in the exe's `CreateFileA` (an outermost hook), but the game's own folder on a share; a
      script that is bytecode or holds an `#include` name over 260 characters not opened; the main menu's functions
      (also those of HOST GAME / JOIN GAME: fields, state, texts, maps, start, report) only from `maps\menu.map`, no
      quote in a map's name for the editor's start; the import only a map's kinds of file, plain names, the mods' zips'
      limits; DEP for every run (`LOCOFIX_NODEP=1` leaves it off). The compiler and the interpreter
      (`script_bounds.cpp`): a declared function called only when the game has it with that many parameters
      (`script_externs_table.h`, `tools/script_externs_table.py`, checked in CI); an `#include`'s name bounded as it is
      copied and judged as its file is opened (every included file); a `#define`'s text within its buffer - each the
      compiler's own error; an indexed access within the script's own variables; every operation and every call of a
      game function has the values it takes above the call's frame (a call of a function that gives no value, used as a
      value, read the caller's return position from under it - assigned, the script went on; popped by an operation,
      the game stopped with "'pop, but not push' stack error" at the next one: it now takes a copy of that same value
      and goes on), each call's position and frame are kept in LocoFix's own memory and given back at its return,
      and a compile's code is read through once (whole instructions, every jump
      and call to an instruction's start, every variable one of the script's); an array's size 1-65536 and the script's
      variables 1048576 values in all (a size of 0 or below gave the array no slot of its own); a string variable's
      initial text within the compiler's buffer (4000 characters). A file a script may have read (`FOpen`, a text
      object's file, an `#include`) only of the game's folder and no device's name, and no device in the exe's
      `CreateFileA`; `GetEffectState` only 0-15; the ground image a map names never another computer's for LocoFix's own
      looks at it; a mod's script read by the engine's own rules of comments, texts and characters before it is judged.
      The import (and a map's zip in `mods\`) takes a map's music and data too (`.ogg`, `.dat`, `.csv`); films, logs and
      anything else stay out; a file unpacks to at most the size its zip declares, each file's packed data is near that
      size and all of them lie in the zip once; `desktop.ini` (a folder's look, which may name another computer's icon),
      `Thumbs.db` and a Mac's `__MACOSX` and `._` files are left out. `Load` and `MenuLoad` only a file inside the
      game's folder. The objects' orders (`script_orders.cpp`): when an object ends, every queued order of every object
      that names it is dropped the engine's way (only objects that have a stack are looked at: a battle ends hundreds of
      shells and puffs a second), in all of the stack's slots (`ACT_CYCLE_STACK` brought back those above
      the count, the engine's own clearing looked only below it), and an order is looked at again as it is taken to run
      - an address a later object gets is never taken for the ended one; new slots of a stack are the empty command, act
      71 brings back only slots there are; an order with a goal that a script gives (act 74, whose handlers release the
      goal's reference that only the engine's act 70 raised: through a script it went one below its holders) raises it
      once, and a `SetCommands` order first takes over the reference a destroyed holder's queued order left on that
      goal, so the game's reinforcement keeps the counts it had; `SetCommands` leaves out only the command whose objects
      or rail points are not the ones its `GetCommands` text was written for (each object's serial and each point's
      place are kept with the text; a text `GetCommands` did not write names no object and no point), the rest of the
      text is taken - as the engine leaves out a command whose target was deleted, the same on every computer of a
      match; an object being destroyed is not deleted again by a script its destruction runs (`Destroy`, `Genocide`,
      `ReplaceUnit`, act 134); `SetCommands` reads its text in place, as `GetCommands` wrote it (the empty command,
      written as `;`, was read by the engine as the command's end and became two commands). What the engine does with
      an act's numbers (`engine_acts.cpp`): act 62 only to a VID of the object's own kind or none, act 60 of a rail only
      when no point of it goes from under a car (both again as a queued order runs), act 40 not with var2 -1 (a division
      by zero), acts 132 / 133 (the map editor's undo) refused; an animation only 0-16 (a negative one was read below
      the VID's tables); a class-7 car's ammo slot (its VID's link less 10) 0-9 or the store and the read left out;
      `GetGroundZ`'s cell within the height grid (on a map whose size is no multiple of 8 the last column read the next
      row and the last row past the grid), a class-7 footprint's cells the same; a cursor type 0-35 (`SetCursor`, act
      61 on the cursor: its table of 36 was read by any number); a rail point freed first stops the trains whose goal
      or patrol point it is, a script's delete of a rail whose point would go from under a car is refused, and a rail
      that dies all the same (a type without its broken rail) leaves such a point kept until the car is off or the
      level ends; each act 74 a building or act 35
      copies to its new unit raises its goal's reference. objects.res's chunk and record sizes compared by subtraction
      (a size near 4 GB wrapped the sum on 32 bits); the frames the interpreter's guard keeps for a run left without its
      returns go with that run. What remains: the interpreter and the compiler are not proven beyond these - the fixes
      take the ways a script could make a pointer of its own, not every way the engine could misuse one; a map can
      still make the game hang (a loop that never ends) or crash it through the engine's own code; a `SetCommands` text
      written once more, the same, for other objects that got the earlier ones' addresses names the later ones (texts go
      by what they say). Looked for first in every edition's scripts, LocoFix's patches, the example mods and players'
      maps: none of them uses what is refused. The guards' own time in a mission: 0.45-0.7 % of the run (LocoFix.log's
      line at the end; l13's battle and l20, also with 160 texts on the screen), frames per second as the December
      build's. Tested: `tools/test_script_safety.py` (665 cases of the rules, the compiled code's reading, the arrays'
      sizes, the functions' counts of values, the disk's on NTFS with a real junction and hard link, every value name
      the scripts write; in CI), `tools/test_script_value.py` (the pops against the original, the new rule the one
      difference); `tools/test_mods.py` (a zip's junk and a zip that lies about a file's size, the game's code and the
      Python twin alike); built, no new warning; the test rig (`notes\script-safety`): every refused write left its bait
      byte for byte, a junction and a hard link made and confirmed first; the high scores of a mission, a custom map,
      the editor's Play the map and a player's own campaign written and read back as on the December build; settings,
      players, progress, custom maps, campaigns, briefings, music, a film, a web link as before; the 40 zips of players'
      maps from the Discord and the maintainer's map folders imported, played and edited; every act and value above
      given by a script in a level and refused or taken as said, the game going on; the 20 missions; six missions and
      l01's reinforcement step by step against the December build (the determinism probe, 2400 and 4000 steps: every
      object, the money, the random numbers the same); a two-player match the same on both sides.
  367. "Maps contain scripts. Install only maps from people you trust." (the maintainer's wording, 2026-12-17): added to
      the message of the editor's File > Import map and of the main menu's import, and in the editor's status line -
      no box of its own (`ImportTrust`, every pack; GUIDE.md and PRZEWODNIK.md "Import"). Not on the CUSTOM MAPS page:
      its one free line (under the list, shared with "why a map could not be opened") holds 44 characters, the
      sentence 62 to 82, and a second line would take a row of the list.
      Mods the same way (the maintainer's addition): "Mods can contain scripts. Install only mods from people you trust." -
      in the launcher's window of the mods, standing in its box while no row is picked (the window has no free line at
      100 % or 150 %: the box is the one place with room in every language), and in the box of a mod taken from a zip at
      this start or brought by a map, of a zip taken in, of a custom map whose mods are missing (`modlist_mods_trust`);
      after the import of a map that brings mods along (`ImportTrustMods`). A mod with a script says so in its box,
      whatever its state - "Contains a script (scripts\lamps.lgc). It runs only on the maps that use this mod ..." -
      before it is switched on. Not on the game's MODS page nor the CUSTOM MAPS page: their last line (44 characters) is
      their messages'. A mod's script may not call anything that writes or reaches outside at all - FCreate, FOpen, SetReg, Save,
      Exec, extern, an #include outside its own files leave it out as it is read (mods.md "A mod's script") - and what it
      can call runs in the level's script machine under the map's guards (366: acts, indexes, texts, network paths; rig). Every pack, GUIDE.md / PRZEWODNIK.md, MODDING.md one sentence for
      the authors.
  370. Editor: a water is one thing of the map (editor-ground.md "The waters' model", "A water as a thing of the map";
      the stage 3 plan's first delivery). In the Select tool a click where no object is - or inside a region, whose
      frame and handle stay the region's - selects the water seen there, its tiles or its 750 with its generators and
      its own splash regions, framed by its outline; a click again on the spot the water under it. A drag of the
      selected water moves it at its level (its outline shows where it goes; past the map's frame too; a drag begun on
      a water not selected is the select box, as before), Shift+arrows by 1 px (Ctrl 8, a key held
      one step), PgUp / PgDn / Shift+wheel its level (Shift with a key 4, Home just over the ground under its middle)
      with the height tag; Del, the Delete tool's click and a sweep begun on a water (nothing filtered out) take it away,
      the ground's hollow staying - a sweep begun elsewhere leaves the waters it passes over; Ctrl+C / V / D copy it in the editor. Its panel (the right button): LEVEL, SPLASH (its own
      region, one standing apart taken back, another region splashing it in play selected), COPY, DELETE. The Water
      and lava tool's row lists the map's WATERS, a page of 8 at a time; a click selects one and centres it. Each change
      is one step of the history (`water::carry_out` through the editor's commit; the objects' marks are a part of their
      state, so undo and redo give them back). The first change marks the water ({174, id, 0, "Watr"}): it stays apart
      from a water of its kind and level it comes to touch, and a map none of whose waters was changed saves as it was
      read. A water's own splash region has no frame or handle of its own (one with a fog keeps them: its fog's rows are
      still the region panel's). A region of its own that a civilian or a creature stands in is never taken over: it
      stays where it was as their walking area, its pairs cleared, the water gets a region of its own over its box, and
      the status line names them (`water::regions_held`, World_FindRegionAt's rule with the marked regions left out).
      The Region tool's sheet (LEVEL - +, the rising water's sheet) and the kind's level leave a changed water's tiles
      as they are. Where two waters overlap, both show where the ground's picture is below both levels, the one earlier
      in the layer's list drawn last over the other (World_DrawLayer draws a list from its end; a change lays the tiles
      again at the end, so a water just changed lies under the others there) - the higher does not hide the lower yet.
      Texts in the six packs, help page 55, the guide. Tested: `tools/test_water_layers.py` (the walkers' regions, a
      copy pasted after its original went, the outline; on 4096 x 3072 with 50 waters a plan of a water of 896 tiles
      2.8 ms, its outline 0.01 ms, a click's queries 1 us); built, no new warning. Seen in the test rig 2026-12-17: l16's lakes
      selected, dragged, raised, deleted, copied over each other, saved, opened, run and back; l11's dragon kept in its area;
      l15's sheet of 430 tiles; a new map of 4096 x 3072.
  371. Editor, the waters as things of the map, three faults of 370 the test rig's first round found (2026-12-17): after
      an undo or a redo the water was no longer selected, so PgUp, Del or Ctrl+C right after Ctrl+Z did nothing - now it is
      found again by its objects still there (the step's, when it changed that water; the one most of them belong to) with
      its panel, and an erase undone gives the water back selected; the selection goes only when nothing of it is left. A
      water's drag counted the cursor's move on the screen only, so a map scrolled with the button held (the middle button,
      the arrows, the edge) dropped it elsewhere - now the camera's move counts too, also once a frame while the cursor stands
      still, as the objects' drag does since its own fix; PgUp / PgDn / Home pressed during the drag are kept to the drop, one
      step with the move. The kind's level (`water_level_of`, which the rows, the height tag and the drowning's WATER_Z read,
      some of them every frame) is read from the waters' model once a change instead of a scan of every object; the own
      regions' set and the panel read only the model. Built, no new warning. Seen in the test rig 2026-12-17 (Del twice and its
      undo, a drag while the map scrolls).
  372. Editor: liquids only in the Water tool, regions only in the Region tool (the maintainer's decision of 2026-12-16;
      the stage 3 plan's second delivery). The Water and lava tool's row has SHAPE: BRUSH (the lake with a shore, as
      before) / RECTANGLE (S): a drag lays the kind over the 128 squares of a rectangle, the surface only, as the missions'
      sheets - begun on a water of the kind it grows that water at its level, else a new water just over the ground under
      it or at the row's LEVEL - + (PgUp / PgDn / Shift+wheel, Home: NEW), with its own splash region; Shift+drag or the
      right button takes the kind's squares in it away; THE WHOLE MAP lays a new water over every free square. The squares
      it lays or takes are drawn while it is dragged. The water's panel has KIND (the water made of another kind: its tiles,
      its circles, bubbles or fountains, its region's splashes) and FOG (NONE, UNDER WATER - the authors' mist of mission 5,
      35 to 5 under the surface -, MIST, DUST, HAZE, GLOW round its level, FOG LOOK), the fog on its own region, so a water's
      own region with a fog has no frame of its own any more either. The Region tool's MAKES row, its sheet's LEVEL - + (every
      tile of a kind at once) and THE WHOLE MAP went, with their texts; a region's HEIGHT moves the region alone (it took the
      tiles of the kind within 2 levels along); the Region of light water (750) left All objects - one on a map is a water.
      Old maps keep working: their sheets are waters like any other, the rising water's sheet is laid as before, and
      Mission settings put the flood kind's waters changed in the editor at the start level too (`plan_set_level`). Each one
      step of the history. Texts in the six packs (the water words de, hu, ru and cs had in English translated), help pages
      11, 32 and 55, the guide; `tools/ground_fuzz.py` picks the Water tool's kinds by their words and lays its sheets with
      RECTANGLE. Tested: `tools/test_water_layers.py` (plan_create, plan_add_cells, plan_remove_cells, plan_convert,
      plan_set_fog with the invariants after each); built, no new warning. Seen in the test rig 2026-12-17: RECTANGLE, growing,
      cutting, THE WHOLE MAP, undo and redo, save and load, run and back; KIND LAVA, FOG UNDER WATER and DARKENS; the random
      series (seeds 23, 24) with RECTANGLE's sheets, every way back 0 px.
  373. Editor, a water the ground hides is said (the test rig's pictures of 370, 2026-12-17): a lake dug into flat ground and
      dragged away lies under the ground at its level (its hollow stays where it was dug, decision 1 of 16.12), and nothing
      was drawn or said. After a move, a paste, a copy or a level change a water of which under a tenth shows (the ground
      seen over its tiles against its level, at most 2400 points a water) is said in the status line with the way out
      (Home: just over the ground under its middle), and its outline turns orange-red; while it is dragged the outline of
      where it would lie does so too, and the status line says it once. Help page 55 and the guide also say that lakes of
      one kind whose squares touch are one water. Built, no new warning. Seen in the test rig 2026-12-17 (Home out of the
      ground, THE WHOLE MAP said hidden).
  374. Editor: one rule for "wet" (the ground audit of 2026-12-17, F1): a point is wet only under a liquid tile's square at
      that tile's level, and a bed of the Water tool's is carried by Ground height (and by any step that moves the ground:
      track, buildings) only onto a wet point. Carried as any fine relief, ground raised beside a lake took its bed's depth
      into the dry rows between two squares of two levels (the test rig, --relief seeds 42 and 43: 1-24 px up to ~26
      levels under their ground, an object standing there cut). The rule is the waters' model's (`water::wet_at`, the same
      answer as `liquid_over_map`); a mission's own relief under its ground has no water bit and is kept as before. Tested
      (`tools/test_water_layers.py`: seed 43's rows between the swamp's square and the dark one's dry); built. Not seen in
      the game yet.
  375. Editor, the waters as things of the map, three faults the test rig's second round found (2026-12-17): after Del on
      l16's lake 1 (marked, id 1) the other lake was left selected - the model numbers the unmarked waters anew, lake 2
      became "water 1", and the selection, kept as a number, took it: a second Del would have deleted it, and an undo
      selected the wrong lake. A water is now held by its objects (`water::WaterRef`: its first, middle and last tile, its
      750) - the selection, the drag, the nudge's step, the height tag -, the panel by its own object, and a plan's water
      after it by the plan's mark (`water::water_after`: after an erase none). LEVEL - + from NEW began at what NEW gives
      under the cursor, which is on the rows when they are clicked (a map of ground 70 went 3, 4, 5, and THE WHOLE MAP lay
      unseen under it all) - now from the last new water's level, else from the ground at the view's middle; a new water
      the ground hides is said as a moved one is (373). The height tag said "HIDDEN HERE" on a lake plainly seen when its
      box's middle lay on an island - it now stands on the point nearest the middle where the water shows. Tested
      (`tools/test_water_layers.py`: an erase frees its id, the other lake found again by its tiles); built. Seen in the test
      rig 2026-12-17.
  376. Editor: a water's PARTS, SPLIT (the maintainer's wish of 2026-12-17: two lakes painted near each other count as one
      water, as their squares touch). The panel of a water whose seen water falls into parts that do not meet shows PARTS:
      n with SPLIT: each part becomes a water of its own by marks alone (`water::parts_of`, `water::plan_split`) - no tile
      moves; the largest keeps its id and its own regions, each other part gets a splash region of its own over its box;
      one step of the history. Two touching tiles' water meets where it shows 2 px into both, every 4 px along their common
      side (at a corner, at the corner); a tile whose water is all hidden joins the part it touches, never two parts into
      one. Texts in the six packs, the guide. Tested (`tools/test_water_layers.py`); built. Seen in the test rig 2026-12-17:
      SPLIT with undo, redo, save and load, each lake moving alone.
  377. Editor, the Water tool's NEW (the test rig, 2026-12-17): a rectangle of 1 px - the one LEVEL - + start from at the
      view's middle, and the preview's at a drag's start - or a thin one holds no cell's middle, so NEW was 2 on ground 70
      (LEVEL + went 3, 4, 5; "1 squares at level 2"). Now such a rectangle takes the ground seen at its middle (the front
      cell whose place holds it; past the map's edges the nearest), and a middle hidden by ground in front no longer counts
      (it is always lower than the cell hiding it, so a big rectangle's level is the same as before) -
      `water::new_water_level`, tested on a 1 px box, a thin one, one past the bottom edge and one on a hill's face; built.
      Seen in the test rig 2026-12-17 (LEVEL 73 from NEW on ground 70).
  378. Editor, the waters as things of the map, four things of the test rig's pictures (2026-12-17): a small lake plainly
      seen was outlined as hidden (under a tenth of its squares showed) - a water is hidden now when under 32 x 32 px of it
      shows, weighed at 8 x 8 points a tile (at most ~24,000 a water); SPLIT left the largest part its old region over both
      lakes, so the other lake's place went on splashing after it moved - each part's own rectangle is trimmed to its part
      (one over the whole map left alone); two lakes sharing a square showed no PARTS row - the row says so now ("1 - TWO
      LAKES SHARE A SQUARE"), with the way to part them in its tip; a map with brush lakes moved away said at its next load
      "the ground's depth put down ... where an older version's levelling left it" (90 and 465 px) - the brush keeps the
      picture over lowered cells under a tile where putting it down would show or hide the water, and a lake moved, raised or
      cut left that band in squares now dry: the squares a water's step leaves dry follow the cells now (the F1 rule's
      other half), a part of the step. In test mode T<text> clicks the open panel's choices by their words too. Built, no
      new warning.
  379. Editor, the Water tool's brush and eraser on the waters' model (delivery 3's first part, PLAN-water-delivery3-brush):
      a stroke begun on a water changed in the editor (marked) paints into that water - its level, its grid (a moved
      water is off the missions' grid), its mark, so it stays one water apart from a lake of its kind it comes to touch -,
      its generators and its own region (marked; made when it has none) grown over the stroke. Another water in a cell
      there, of any kind and any level, goes over to it only when the stroke has gone over all of the water its tile shows
      (judged pixel by pixel on that tile's own square at its own level), else the cell is held, as today's stroke holds
      another kind's square. The eraser takes a marked water's tiles by the model, each by its own square at its own level
      (one the brush reached whose square is dry or dug back), with the generators over it, and a marked water left with
      no tile with its own regions; the land under a liquid comes back at the marked waters' levels too. A stroke begun on
      an unmarked water or on none is today's stroke, byte for byte, and the eraser takes the unmarked waters as before:
      an old map the brush paints is the same as before. BED: OFF / ON in the brush's row (the maintainer's decision 2 of
      2026-12-16): the kind's bed texture under the brush only when on, off by default; `tools/ground_fuzz.py` presses
      BED: ON at its brush steps, so its runs compare with the builds before (a build without the row clicks nothing
      there). Texts in the six packs, the guide. Tested: `tools/test_water_layers.py` (the target, the cells of a moved
      water's grid); built, no new warning. Seen in the test rig 2026-12-17 (painting into a moved lake at its level, two
      waters counted, the eraser by tile, every undo exact, BED).
  380. Editor, the waters, six faults of the test rig's seventh round (2026-12-17). (1) Lava at 58 painted over a light
      water at 55 showed the light water's pale blue over it: the engine draws a layer list from its end, so the older tile,
      first in the list, is drawn on top. After every step of the waters the tiles that meet one of another level are put
      in order among their own slots, the highest first (`water::draw_order`; a map whose waters of different levels do
      not overlap keeps its order, and a load changes nothing): the higher water is the one seen, in the editor and in the
      game. (2) Today's stroke never weighed a water changed in the editor (marked, on its own grid and level) - the lava
      laid its tiles beside the moved lake's; now it weighs them by the model as the marked stroke does, and both replace a
      square when less than 32 x 32 px of the other water would still show there (slivers 2 px wide outside the strokes
      held squares before; an old map's stroke changes too, where only such a rest held a square); the status line says
      how many squares were held and why. (3, 6) The squares a step of the
      waters leaves dry were judged on the screen at the water's level, so the top 20 px of a square on ground 70 under a
      water at 50 were missed (the load then put 1039 px down as "an older version's levelling", and the hollow had a hard
      notch where the follow stopped), and a level's step counted the whole water as left: each PgUp put a little of the
      band the brush keeps over lowered cells down, and the raised water showed it as two thin hooks. Now they are judged
      on the map, by the ground's point (`water::left_dry`, `ground_depth_follow_stroke`'s `gone_ground`), a tile laid
      again in its place leaves none, and the water under a point is the model's at its own level and grid
      (`liquid_over_map` too: it put a moved lake's tiles on the kind's grid at the kind's level). (4) A new lake took a
      moved lake's level, 55, not the 50 the kind's rule gives: a kind's level is now its unmarked tiles' alone
      (`WaterSquares::free_level`), and the old stroke no longer grows a marked water's own region for a lake of its own.
      (5) The eraser takes a marked tile it reached that shows less than 32 x 32 px, and the rest of a water it reached
      once all of it together shows less (specks of a few px stayed); a marked water left with no tile, by the eraser or
      by another water's stroke, loses its own regions (one a walker stands in stays). Maps saved by the builds of
      2026-12-17 after such a drag can still say the levelling once at their next load. Tested
      (`tools/test_water_layers.py`: the drawing order, the dry squares of a move, a drag, a level's step, an erase);
      built, no new warning. Seen in the test rig 2026-12-17 (the new lake at 50 with its own region, lava replacing the
      squares, the eraser, every undo, no "older version" line after a drag).
  381. Editor, the band at a lake's edge (the test rig's round d8, 2026-12-17): thin hooks at the ends of a lake moved and
      raised, a strip of lava apart from its body along the upper edge, a hard line across a lake's hollow once the lake was
      moved away. One cause: under a water the brush's hollow in the picture and the cells' (which shows 20-25 px lower on
      the screen) differ, and the stroke's end made each pixel there follow the cells when both stood on one side of the
      level at the time - a mix right for that level alone. Now one rule after every step of the waters: under a liquid's
      tile the picture stays as dug (the water's shape at any level), a dry pixel follows the cells, and the squares a step
      leaves dry keep their colours (the bed's colour was given back where the depth went up). Worked out in an offline
      model of the band, which gives the hooks and the line with the rule before and neither with this one. A lava stroke
      whose squares were held dug the ground, and the light water there filled it (the lake grew while lava was painted):
      a dab lays its tiles first and does not dig a held square. The lava there was at 50, not 55: begun in a moved light
      lake it took the light kind's other lake's level - a stroke begun in another kind's water takes that water's level
      from the model while the map has waters changed in the editor. Maps made by the builds of 2026-12-17 keep hooks and
      ridges their strokes made; brush strokes on any map now leave the picture under the water as dug. Built, no new
      warning. Seen in the test rig 2026-12-17 (round d9: no hooks, the raised and grown lake smooth, the hollow soft with
      its bed before and after a load, lava at 55 without a strip, no bump while held, every undo exact).
  382. Editor, the Water tool's eraser and the last of the waters' stage 3 (the test rig's round d9, 2026-12-17). The
      eraser's shore was cut in the cells' 8 px steps and straight along the squares, with crumbs beside - main's eraser
      does the same: its dab gave a pixel its original depth whole inside a hard circle and on every cell it gave back past
      it, its stroke's end did so wherever a cell was back, and a tile stayed while one pixel of its square showed water and
      went once its cells were back whatever still showed. Now the depth goes back by the brush's weight, as the brush
      lowered it (ground_depth_follow_cells's EraseSoft: each pixel's highest weight of the stroke kept, from where the
      stroke found it, never past the original), the stroke's end leaves the soft edge alone, and the tiles are settled
      by one rule for every water, from the model (erase_settle): a tile the brush reached goes when its square shows no
      water, or none the Water tool lowered with its cells back; a rest under 32 x 32 px goes unless its water joins a
      kept tile's of its water across their side. Worked out in the offline model of the band (main's eraser gives the
      steps and the straight cut, this one a soft shore). A held square freed later in the same stroke gets the digging of
      the stroke's earlier dabs within it (the lava's arm ended in a straight edge there). Stage 3: the flood sheet's
      squares are derived (a tile of the flood's kind in a square the Water tool never dug, which <map>.lakes keeps over a
      load) instead of a set kept for the session (g_sheet_tiles, gone) - the eraser no longer makes land up over a
      reloaded map's sheet (F14 of the ground audit), mission 15's own too; nor under a water changed in the editor (a
      RECTANGLE's sheet, a moved lake's new place: the map's own ground), and such a water over ground never dug goes where
      the eraser reaches, as a sheet. liquid_over_map reads the waters' model (its shadow check found no difference since
      the marked tiles stand at their own place; the objects while a water stroke's step is not made yet); water_squares and
      water_in_square stay as they are (their shadow checks differ: the kinds' squares are not the model's waters). F15
      stays open. Built, no new warning. Seen in the test rig 2026-12-17 (round d10).
  383. Editor, the Water tool: a stroke that replaces another water's square makes that square's dry pixels follow the
      cells wherever the square reaches (the test rig's random series, --relief seed 42: a dark lake at 50 replaced a
      lava square at 58; its tile, 8 levels lower, begins 8 rows lower on the screen, and those rows of the lava's band -
      dry now, up to 16 levels off their ground - lay past the dark stroke's columns, which alone its end walked: 75 px
      kept to the end). The stroke's end walks the columns of every tile it took too, each by its own square at its level
      (a moved water's off the 128 grid). Reproduced in the offline model of the band first (75 px, none with the fix).
      Not the eraser's: waters9 has it as well. Built, no new warning. Seen in the random series 2026-12-17 (w10-relief:
      the 75 px gone, and the depth lines between lakes).
  384. Editor, Ground height beside a water (the random series, --relief seed 43, 2026-12-17): FLATTEN next to two squares
      of two levels left 15 px up to 8.5 levels over their ground in the dry rows between them, kept to the end. The
      relief carried there texels of the lower lake's band, which stands over its cells under the water (the brush's
      cells reach past its pixels; kept as dug since 381); the F1 line dropped only a bed texel under its ground. A texel
      carried from a wet point onto a dry one now keeps no relief of its own, whichever side. The eraser's way back on
      shaped ground differs in depth from before the lake at its soft edge, 0-2 levels under the ground every pixel (seeds
      42 and 43: 130, 586, 3062 px): left so and written in editor-ground.md; `tools/ground_fuzz.py` counts the eraser's
      way back by its own 2 levels and leaves a remaining liquid's squares out, as its depth check does. Built, no new
      warning. Seen in the test rig (w11-relief2).
  385. Editor, the waters' drawing order kept by a save (the random series with waters, seed 4, 2026-12-17): `Level_Save`
      writes each layer list from its end and a load fills it in the file's order, so a save turned the water tiles round -
      the higher water, put first in the list since 380 and drawn in front in the editor, was behind the lower one after a
      load and in play (a lava sheet at 72 over a lake at 50: the lake's water in front). The editor's save puts each list's
      water tiles in the reverse order among their own slots before `Level_Save` and back after it
      (`water::reverse_tiles_for_save`): the file holds them in the list's order, the other objects as before. A map saved
      by the builds of 2026-12-17 has its overlapping waters turned round until a step of the waters orders them again.
      Built; seen in the test rig (a lake, a RECTANGLE of lava over it, save and load).
  390. Editor, Ground height: FLATTEN and SMOOTH reach their aim at the soft edge (editor-ground.md "The brush"). A step
      goes its share toward the aim from the cell's exact height - its level and the part of a level the stroke's steps
      left it, kept per cell as RAISE keeps its parts. Before, each step started from the level and was rounded, so a
      cell whose step came to under half a level - a soft edge's cell 1-3 levels off the aim, at radius 8 the rim up to
      some 30 - never moved however long the brush went over it (the audit of the ground's layers, F4; the test rig's
      random series, --relief seed 41: a cell 202 after FLATTEN to 200). The GRID keeps whole levels, so undo and redo
      are as before; on level ground at the aim the part stays 0 (no drift while the brush stands still). The parts are
      the stroke's: a cell left within half a level of its aim at a stroke's end stays as it is. Checked on a model of the arithmetic.
  391. Editor, the gravel bed's eraser (the right button, KIND: NONE, UNDER THE WHOLE TRACK) gives back the original of
      the ground point each pixel shows now, relit for its slope - as Paint's right button since 2026-12-10
      (`original_shown`). Before, the picture's pixel as read: on ground moved since the load (a ramp's embankment, a hill
      raised by the track) the band taken away showed another point's colour (the audit, F6). Seen in the test rig on a ramp.
  392. Editor: a map loaded says once in the status line when its ground's picture stands off its ground by Check the
      track's count - a liquid's tile squares and the squares agreeing under 90 % (a mission's own relief) left -, with
      how many pixels over and under and the farthest, and that Ground height's REPAIR MAP puts it right
      (`edit_depth_off_said`, after the load's own repair; nothing of the map changed; not for a campaign's own picture
      as it came). Before, only LocoFix.log had the figure, and maps saved by older builds opened with 1,000-11,000 px
      off their ground with nothing said (the audit, F3). The six packs have the line. editor-ground.md said in one place
      that a load puts nothing down; it puts down what stands over the ground in squares agreeing at 95 % and under
      rails (F10). Seen in the test rig on two old maps.
  393. Editor: the history's oldest steps dropped for memory are said in the status line (how many gone, how many kept),
      after the message of the step that dropped them and once in a run of such steps, and Ctrl+Z at the start of a
      history trimmed so says that the older steps were dropped instead of "nothing to undo" (`trim_history`,
      `MsgHistoryTrimmed`, `MsgUndoTrimmed` in the six packs). Before, only LocoFix.log had it, once a level. A stroke's
      picture patch now counts toward the 256 MB as it is made, not at the next step. Built. Seen in the test rig on a 4096 x 3072 map.
  394. Editor: a height changed while an object is dragged stays (editor-objects.md "Several objects at once", the
      height during a drag; the Discord report of 2026-12-13 "Dragging object will reset its height"). PgUp / PgDn /
      Home or Shift+wheel with the left button held lifted the object at once as a step of its own, and the next move
      of the mouse put it back at the height it was dragged with; undo then put it half-way along the drag. Now the
      change is kept with the drag and drawn at once (the height tag with it), and at the drop it is made as those keys
      make it on the selection after the drop - an object with its guns and pieces that far above the ground where it
      lies, what the track puts at its height (a factory, a fort, a post) from the track's height there, a selection
      of several each by the same step -, in one step of the history with the move. A car dragged alone says it cannot
      be lifted, as before; with rails in a selection of several nothing is drawn higher until the drop. Two new
      messages in the six packs. Built, no new warning; seen in the test rig.
  395. Editor: objects dragged while the map scrolls follow the cursor (the Discord report of 2026-12-13, "Incorrect
      behaviour of objects when holding them and moving around the map"): the drag's step is the cursor's point of the
      map, so with the middle button held the object no longer goes the other way, and with the arrows or the edge it
      moves with the view instead of staying (`continue_drag`, `drag_follow_camera` once a frame). Built; seen in the test rig.
  396. Editor: a line along a map's bottom edge, where the GRID's last row meets the editor's rows past it (the
      maintainer's map, 2026-12-17: "a horizontal line of odd coarse pixels 70 px from the bottom" that painting did not take
      away and REPAIR MAP did not see). Two causes. (1) Stale light of rows a stroke left: a point whose height a stroke left
      while the ground beside it moved - the middle of a cell row FLATTEN found at its aim between rows it moved - kept its
      old pixel unrelit, lit for the old slope and drawn stretched on it: a row of other light across the stroke, one pixel
      high (a new map: RAISE along the bottom, then FLATTEN). Now a pixel is kept only where its point's height and its light
      both stay; any other goes through the land and is relit like every row (`ground_relief`). (2) A water buried under the
      ground hid a ridge from REPAIR MAP: the map's picture stood 4-8 levels over its ground along those rows, and a rising
      water's sheet far under the ground there had its drawn squares over them - REPAIR MAP and Check the track left every
      pixel in a liquid's square as its bed and shore, and every stroke carried the ridge on as a picture's own relief. Now a
      pixel under a liquid's tile is left out only where that tile is not buried: a tile is buried when every point of the
      ground its own drawn square shows on the screen (its place and the level it is drawn at - a water moved off the 128
      grid has its squares there; the rows past the GRID with both grounds that can show there) stands more than 12 levels
      over the highest level its water reaches (a rising water: the level it rises to); a pixel under several tiles is the
      liquid's when any of them is not buried. Any other keeps all its pixels as before - a dug lake's bed and banks at any
      height, the Water tool's shore up to some 10 levels over the water (`LiquidOwner` with `liquid_tiles_over_map`: the
      tiles from the waters' model, or at a load before the model is read from the objects, the same tiles; one rule for
      REPAIR MAP, Check the track, the count at a load and the test build's strict count). The first form of this fix (a pixel the liquid's only within 16 levels of that level) took
      the banks of lakes dug into a new map's ground and counted them over their ground, and REPAIR MAP lowered them (the
      test rig's random series on the combined build, before it was published); on the earlier runs' 777 checkpoints the
      count by the buried rule is the one before this change. A map's load no longer puts down the bed and banks of a water
      changed in the editor (moved, copied, its level, a RECTANGLE) in a square of its not buried, except under a rail: a
      lake moved off the grid, saved and loaded, had 579 px of its bank put down as "an older version's levelling" (a map
      with no such water loads as before). On the editor's own ground (as REPAIR MAP tells
      it from a mission's picture) the rows between the last GRID row's middle and the first band row's follow the cells in
      a stroke's redraw (`ground_relief_border`) and Paint lights them by the GRID; and where REPAIR MAP or a stroke moves
      the depth of such a ridge and its rows show a line (their grain 1.3 times the rows around's), their colours are made
      again - the ridge's light taken out against the rows above and below, the grain brought to theirs, a texture painted
      this session its own texel (`border_colours`); elsewhere only the depth moves. A stroke over a ridge REPAIR MAP has
      not taken away may leave faint marks, which Paint clears; REPAIR MAP first is the way. The random series checks those
      rows (`tools/ground_fuzz.py` border_check: the depth, also in buried waters' squares, and the colours' grain and light
      against the rows around). Built; seen in the test rig on a new map and on two copies of the map.
  397. Network match: the red side earns as the green does (a player's report: red got nothing from a captured mine
      nor from clicking the flying creatures). The cause: the game's scripts give that money to army 0 by number - a
      mine's income (`SetMoney(0, GetMoney(0) + GetVid(165, VID_COUNT0))`), the creatures' and polar bears' coin
      (`AddDengu`), the map's money and unit limits - whoever holds the mine or clicked. Now one place says what each
      army is in the level (armies.md: `army_roles.cpp`, its controller - a player, the computer or nobody -, the
      computer's way, whom it fires at on its own, whom its click attacks, its allies; the original rules the default,
      a match's players, `FACTIONS` / `FACTIONS_PEACEFUL`; the same on both machines, never the local player), with
      script functions 193-195 (`maps\script\armies.lgc`), and every place of money asks it, for any army 0-3: the
      mines pay each player's army by the mines it holds, a creature's coin goes to the army whose player clicked it
      (the match notes the army of each salute command as it runs it, at the same step on both machines; the script's
      handler runs later, in the unit's update), the crate, the map's money and limits, a match's start money, the
      enemy's endless money, the editor runner's "THE PLAYER PAYS" (the arriving army when it is a player's) and the
      money cheat key. The single game, the missions and maps saved before give the same as before (the default roles).
      Also the factory panel of a player of another army: its limits counted the queues of army 0's factories
      (Player_CanBuild, depot_rows.cpp), so a red player's entries were greyed by green's queues; now its own army's
      (view only). A build of the old and the new does not start a match together (the handshake compares LocoFix.dll
      and the scripts the level includes). `LOCOFIX_MONEYTEST` (test mode) takes a mine and clicks a creature for an army
      at a step; `tools/test_army_roles.py` checks the roles and that no script gives money by an army's number.
  398. Setup: an update keeps the player's own lines of `maps\pvp.lst` (the maintainer's copy lost the line of a map of
      his own at an update). The installer copied the list as any file of ours. Now it is merged (setup.md, `build.py`
      `PLAYER_LISTS`, `merge_player_list`; Setup merges it in its work folder before it puts the files in,
      `installer.py` `commit`): ours as we ship it, a line of ours with the title the player gave that map
      kept, then every line of theirs whose map is not among ours; their line ends and bytes stay as they are. A list
      still one of the versions we shipped is simply replaced, and an update over its own result writes nothing.
      `maps\custom.lst` was never written by an update (LocoFix makes it); `Locoland.cfg` is still ours and overwritten.
      `tools/test_player_lists.py` checks the merge.
  399. Editor maps: neutral cars standing as decoration are no longer shot to pieces once a fight comes near them
      (players' report of 2026-12-18: yellow cars with crates on the rails, destroyed by the red side with NEUTRAL TRAINS
      at ONLY WHEN HIT; the maintainer saw the same in his own play). The neutrals answer only whoever attacks them, and
      `factions.cpp` kept that as a grudge of the object hit: every neutral object damaged by another army's explosion
      took one, and that army's guns could take it as a target from then on - also a car with no gun, hit by the splash
      of a shell fired at the player's car beside it. And the cars of a train stand 32 px apart: the shell aimed at
      the car with the grudge reached the next one, which took its own, and so on to the last. In the test rig (the
      sandbox map, a train of five yellow cars of crates on a siding, the red train standing 71 px beside it, a green
      car 50 px from the yellow train's end; fixed step, three minutes): the red guns shot the green car, gone after
      17 s, and a shell of theirs cost the last yellow car 10 hit points. Before, that car was gone at step 600 and the
      others at 760, 860, 1060 and 1260, with nothing green near, and the red train had spent every shell it had; now
      the five stand to the end at 90, 100, 100, 100, 100 and the red guns fire nothing after the green car's end. The
      same with one aimed hit and no green car at all (a locomotive and three cars, the red train told to attack one
      car and stopped at its first hit): before, all four gone 24-26 s after the hit and 34 shells fired; now one
      shell, and 100, 95, 95, 100 to the end. Yellow cars alone in the same guns' range stayed whole before and now.
      Now only an object that can answer takes a grudge - one with a weapon, its own or its turret's
      (`can_answer` in `note_hit`, the one place a grudge is made: armies.md "Who answers a hit"). A car of crates, a
      locomotive or a building of an army that only answers is never a target by a hit, a stray one or an aimed one; it
      still takes the damage of an explosion right beside it. Unchanged: an armed neutral and every armed neutral that
      sees a hit answer that army and are fought by it; an order to attack (the player's right click on a neutral train,
      a script's `ACT_ATTACK`) needs no grudge and works on an unarmed car as before - only the player's other guns no
      longer join in on their own; NEUTRAL TRAINS at FIRES, the neutrals or the pirates in a fight with every side, a
      weapon of flag 0x80, the money crate, a network match, a map without FACTIONS and the campaign. A train of armed
      and unarmed cars: its combat car is fought, its other cars are not aimed at (the original fired at no neutral on
      its own) but take the splash of the shells meant for the combat car - in the rig the combat car was gone 18 s
      after the order, the car coupled to it was left with 35 of its 100 hit points, the next with 80, the third whole,
      and nothing more was fired at them; before, all four were gone. `tools/test_factions.py` (CI) runs
      `factions.cpp` itself on objects of the test's own: each pair of armies, armed and unarmed, hit and not, under
      each setting.
  400. Editor, Paint: a fresh stroke no longer brings back an old seam along a map's bottom edge (editor-ground.md "Paint the
      ground"; the maintainer's ChokePoint, 2026-12-17: a Desert stroke with a seam of dark and light specks along its middle,
      gently curved). The seam was in the map as loaded: a ridge of an older version's along the rows between the GRID's last
      row and the first past it, its depth 8-14 levels over its ground (821 px in that place; REPAIR MAP finds it) and its
      light in the colours. Paint keeps the light a picture drew into its own relief where the depth stands more than 2
      levels off the GRID (`picture_shading`), and since 396 lights those border rows by the GRID instead - but it judged a
      pixel to be in those rows by the point its damaged depth gave, so a pixel the ridge lifted past their 8 px was taken for
      the picture's own relief and the new texture got the ridge's old light. Now such a pixel (on the editor's own ground,
      its depth more than 2 levels off) takes the point the GRID gives it (`shown_y`): in those rows or past them, it is lit
      by the GRID; and a pixel beside it is not lit as a shore by its slope (`off_nearby`). A liquid's own pixel stays as
      before - a lake's bed and shore at the bottom edge, judged as REPAIR MAP judges them (`LiquidOwner`, the stroke's
      tiles). On the map's copy as loaded: the ridge's 821 px - 815 lit by the GRID now, the 6 left are its upper fringe 2
      levels over, its ground's points just above the rows - and 1,233 px of old vertical smears under the last row, all
      covered; a dotted piece by the left end stays where the ridge lies in the square of the mission's rising water (its
      tile not buried, so its pixels are the water's, and REPAIR MAP leaves them too). A new map's strokes at its bottom edge give the same picture, depth and GRID as before (the test rig);
      a mission's own relief is not on the editor's own ground and is painted as before. The green specks after SMOOTH and
      RAISE over that stroke are another matter (401).
  401. Editor, Paint: SMOOTH, RAISE or any Ground height stroke over fresh paint no longer brings back specks of the
      ground's colours from before it (editor-ground.md "The relief and the heights of objects", the land; the
      maintainer's ChokePoint, 2026-12-17: green specks in a Desert stroke after SMOOTH / RAISE / SMOOTH). Paint writes
      the land - the ground's own colours a Ground height stroke draws moved ground from - at the ground points its
      pixels show, a level apart from a pixel's own to the next row's. Where the ground falls toward the viewer a level
      is more than a row of the land, and where the height texels stand a little off the GRID (the rising water's bed
      and shore along the map's bottom edge, which REPAIR MAP leaves; a picture's fine relief) the land rows of two
      pixels in a column were two apart: the row between kept the old grass, and the stroke over the paint drew it. Now
      Paint also writes every land row between them (`land_rows_of`). In the test rig (his map as loaded, REPAIR MAP,
      the Desert stroke, SMOOTH / RAISE x 3 / SMOOTH, the strokes' redraw traced): every one of the 167 green pixels
      traced took its colour from such a land row; in a model of that stroke 132 land rows of its columns were left
      unpainted, 0 now. On a new map's ground (texels on the GRID) a pixel's rows are as before.
  403. The health and ammunition bars over the units of every army (a player's report of 2026-12-13: no bar with the
      key I for the neutrals and the pirates; armies.md "What a player sees"). Unit_Draw (0x44c240) drew nothing for
      armies 2 and 3. Now the bars show for any army's unit wherever army 0's would (the key I, the cursor over it);
      the unit's number and the activity point stay the viewing player's own army's (World.army: alone army 0, in a
      match the local army), and a hidden mine stays hidden from every army not on its side (`army_sees_hidden`) - the
      match's patches of those tests moved from mp.cpp to `unit_info.cpp`, for every game. Only the drawing: in the test
      rig a map with trains of the four armies alone ran 2671 steps the same as before, and a match on it compared SAME.
      `tools/test_army_roles.py` checks the hidden objects' rule and that only unit_info.cpp patches these tests.
  404. The armies' roles: one table, and LocoFix's own rules ask it (armies.md; nothing a player sees changes). What
      each army is - its controller, how the computer plays it, how it stands to each other army - was worked out at
      each question and only for money (397), while the fight rules had their own reading of `FACTIONS` and their own
      tests of an army's number (`factions.cpp`), a match had a third set (`mp.cpp`: the four tests of "the enemy is
      army 1" patched to the other army, the neutrals' trains switched off in the engine's test), and the repair
      point, the exit of the car to bring and the targets' marks each named army 0, 1 or 2. Now `army_roles.cpp` holds
      a table of the four armies, computed when a level loads and when a match's players are known, and read from
      then on: per army the controller, the player's number, the computer's way, and for each ordered pair of armies
      a stance - fights (fires on its own), answers (only who attacked it), never - with the bits `fires`, `answers`,
      `trains`, `attacks` (a player's click), `allies` and `foes` (the enemy in the goals and the score, a thing apart
      from the stance). `FACTIONS` / `FACTIONS_PEACEFUL` are read there and nowhere else, and the script's
      `SetEnemyCanAttackNeutralTrains` is asked by it alone. `factions.cpp` plays the table in every game (`may_target` through `army_target_rule`, the grudge where a
      stance is "answers", the click by `attacks` of the local player's army) and has no army number left; the
      match's own patches of those tests are gone (a match is the same table with two players: nobody fires at
      nobody's trains there because no army is the computer's that builds and attacks), and a match does not start
      when the engine's army test could not be taken over. `repair_choice.cpp` (the points nobody controls are the
      ones to capture), `red_lights.cpp` (the first player's car to bring) and `target_mark.cpp` (a target taken by
      the player, or by the player's enemy) ask the table. A map may now carry a table of its own - `ROLE_ARMY<n>`,
      `ARMY_STANCE<n>` (how army n treats each other army: a map author's choice for each ordered pair), `ARMY_ALLIES`,
      and for a computer's army `ROLE_CAPTURES<n>`, `ROLE_MONEY<n>`, `ROLE_INCOME<n>`
      (armies.md "A map's own table"; `ArmyRole` answers 6-11 for them) - which only this module reads so far: no
      map has one, the editor writes none, and the interface, the scripts and the computer's AI still play the
      original's armies. A map without a table plays exactly as before, the uneven parts of the old rules kept:
      `tools/test_army_roles.py` holds the old rules by number as they were and compares them with the table for
      every pair of armies, every `FACTIONS_PEACEFUL` mask, the single game and a match, every kind of shooter and
      target (13,575 checks). `tools/test_army_numbers.py` (in CI) counts the places that still tie a role to an
      army's number and fails when a file gets more: LocoFix 149 before, 134 now. In the test rig each of the 20
      missions, run 2400 steps on a fixed step with one seed and no input, gave the same line of the step hash at
      every step as the build before the change.
      The bars of 403 ask the same base: `unit_info.cpp` takes who is looking from `local_army()` and whose hidden
      objects are shown from the table (`army_sees_hidden`: the army's own and its allies'); with 403's match patches
      out of mp.cpp the count of army numbers is 133.
  405. The player of any army: the interface follows the roles in every game (armies.md "The player of any army";
      on a map without a table of its own nothing a player sees changes). The engine's "ours is army 0" was made
      "the local army" only in a match, by mp.cpp's own patches for its two armies; a single game and the editor's
      test play kept army 0, and four places of LocoFix read "who is looking" by a second rule (0 outside a match).
      Now `own_army.cpp` sets `World.army` and the four players' types from the roles' table at every level's start
      and answers eight of the engine's tests by the player's army - what may be selected and what is one's own target
      (by `unit_commander.cpp`: whose orders a unit takes), which army pays for a build (a player's, and a
      computer's that has an account), whose selected unit is highlighted and whose route is drawn. mp.cpp's seven
      stubs and its NOP of the money test are gone; a match says only which player sits at this machine
      (`mp_local_player`) and does not start unless all eight tests are in. `local_army()` / `local_player()`
      (local_army.h) are the one answer to "who is looking": army_colours.cpp, interface_texts.cpp, depot_rows.cpp
      and zoom_view.cpp ask them, the hover glow is one function, target_mark.cpp's marks are the local player's and
      red_lights.cpp's car to bring is any player's train. The engine's "a train of army 2 is attacked by a click
      too" (0x431a30, 0x432138) asks the table (`train_clicks`), so on a map with a table NEVER stops the click on a
      train as well; a match's check of an attack command and of a salute asks the same two answers as the click (on
      a `FACTIONS` map a click on a pirate was let through by the cursor and then left out by the check).
      Two things a match plays otherwise by this, both by the same rule as the single game and both meant (the
      maintainer, 2026-12-19): the second player's
      train that carries the car to bring leaves through the "out" point as the first player's does (red_lights.cpp
      `passes` asked `army == player_army(0)`; it asks `army_is_player`), and on a `FACTIONS` map an order to attack
      a pirate is taken by the match's check while a salute to a pirate that is no golem is left out (mp.cpp `owned`,
      cases 9 and 32: the click's own two answers, `army_attacks` / `army_attacks_trains`).
      The table's reader, after a reading of step 404: one pass over a line; a stance is exactly four of the signs
      `- F A N`, a list of sides takes groups of any size (`"012"`, `"01 23"`), and a line with anything else is not
      read at all and said in the log (`ArmyMapRules::refused`), the first line of a name counting also when it is
      refused; lines in comments are not read, lines inside an `#ifdef` are; a table that gives no army to a player
      is refused whole (a stance written by hand as `"F?AN"` is refused like any other: the compiler's "? not
      supported in this version" is for a `?` between a script's words, not inside quotes - the level starts and
      the log names the line); an allied army's trains are not the computer's targets whatever
      `SetEnemyCanAttackNeutralTrains` says. A player keeps its number when another is absent (the seats are not
      packed). `ArmyRole` answers 12 (`train_clicks`) and armies.lgc names 6-12. `ArmyRole(a, 3)` on a `FACTIONS` map
      is what the guns do (armies 0 and 1: bit 2 when the neutrals are not peaceful, no bit 3 when the pirates are),
      not the original's fixed sets the first version (397) gave; no script reads it.
      `tools/test_army_numbers.py` counts more kinds of places (a literal army given to a variable or a function,
      lists of armies, truth tests, armies under other names, the bytes and the assembly of patched tests) and
      prints the lines exempt by their own word apart. By the first count LocoFix had 133 places before this change
      and has 129; by the wider one 206 before and 185 now (the repository's scripts 27 by the first count, 44 by
      the wider, the built game's 111 and 140 - the scripts are the next step's), with 13 places exempt by their own
      word: 9 lines of bytes of the engine's tests that a patch takes out and answers from the roles, the two of the
      authors' record (wholes.cpp), the army the engine's glow test picks, the scripts' own player in the bar's colours.
  406. The shared scripts ask the roles: messages, keys, hit points, reinforcement, the score, and the mission's end
      on a map with a table (armies.md "The scripts' questions", "The mission's end and the score"; a map without a
      table and the 20 missions play as before, step for step). `armies.lgc` has the questions: `LocalArmy()` (moved
      from pvp_on.lgc, in every game), `ArmySide` / `ArmyIsLocal` (an army as this machine's player sees it),
      `ArmyIsFoe`, `ArmiesHpCoeff`, `ArmyStands` / `FoesStand`, `PlayerUnits`. The fifteen messages of
      ai_default_event*.lgc had two texts each (`#ifdef PVP` with `PvpSide`, else the army's number): one now
      (`PvpSide` stays as a name, for maps saved with it). InitDefault's and a match's PvpInit's hit points are one
      function by the roles (armies 0, 1 and 3 were written out, three times and once). The authors' reinforcement
      train is the first player's; the keys of dokeys.lgc act for this machine's player. The score (menuend.lgc, and
      the en and pl packs' copies of it) counts what the player lost, what it destroyed and took of its enemies' and
      what it destroyed of nobody's by the roles - three blocks by the difficulty are one; `IsNoDepo()` is
      `ArmyNoDepo` of the first player's army. With the original roles every one of these answers what the game's
      numbers did. A map with a table of the armies always gets the goals' block when the editor saves it, and there
      two more defines hand the template's own questions about "the enemy" and "the player" (`NoArmyUnits(1)`,
      `ArrivalsLeft(1)`, `NoArmyUnits(0)`, `ArrivalsLeft(0)` in main(), the map's own text) to the roles: the enemy
      is every enemy of the first player's army and what stands of it - every train car and every building, and
      the kinds the game counts as an army -, so with `#define ROLE_ARMY3 3` and a save the pirates are an enemy to
      beat and their units count in the score as the red army's do (asked for on Discord with the map Detour,
      2026-12-13). In the test rig, on a copy of that map with the one line added and saved by the editor: with
      every unit of the pirates destroyed the mission is won by itself and scored 822 (52200 for the enemy's
      losses); before, on the same copy without the line, it was not won and a forced win scored 300 (0); with
      their repair point alone left standing, or one train car alone, it is not won; with a robot alone left it is
      (812). A hand-written `"F?AN"` stance inside an `#ifdef` that is skipped stops the map before it loads (the
      compiler's walk over a skipped block does not know quotes; armies.md "A map's own table").
      The runner the editor writes into a map asks the roles too (a map saved before keeps its text, which plays
      the same with the original roles): an arrival's conditions ("the player" is the first player's army, "the
      enemy" its enemies, "neutral" an army nobody controls), capture (a building nobody controls goes to the army
      of the train that takes it - a player's always may, the computer's with `ROLE_CAPTURES`; in a match the
      second player's trains take buildings as the first's do, which only army 0's did), the car to bring, CAPTURE
      BUILDINGS, DESTROY ALL, which armies an ordered train takes on (`ArmyFires`, the roles' stances, where the
      script worked `FACTIONS_PEACEFUL` out again), and the copies of the wholes' rules with wholes.lgc itself (a
      player's citadel spares nobody's units; the Charybdis takes its army's enemies, and one that is no player's
      every player's units; a Scylla nobody controls takes all). The game's Captures.lgc (`LDepoCapture`,
      `LMasterCapture`) reads "neutral" as an army nobody controls and "ours" as a player's. What the runner hands
      to the computer's AI stays by the army the AI is written for, under one name in the editor (`AI_ARMY`).
      A match's players are one list in mp.cpp (`MATCH_ARMIES`), and what a match keeps per player goes by the
      player's number from it: the pause's rules, the order of a turn's commands, whose commands are taken, the
      factories that share build lists, the test modes; pvp_tact.lgc ends the match when one player's army is left
      (`pvp_result` 1 + that player's number, -1 for none: a draw was 3) and a match keeps the last build list of
      every army (`depo_last`; army 1 had a second variable, armies 0 and 2 shared one). What still makes a match
      one of two is listed in armies.md "A match is for two".
      A train without a locomotive, where the roles were chosen (a map's table, a match): the whole of it is its
      first car's army's (unit_commander.cpp `train_owner_car`), as a locomotive's train is its locomotive's; each
      car was its own army's there (334).
      An unarmed object takes no grudge (399) through the roles' table: `note_hit` asks the pair's stance ANSWERS
      and then `can_answer`, one rule under any table (tools/test_factions.py, built with army_roles.cpp).
      Completing 405: the three rules of a train with several armies' cars (which cars a player's guns
      spare, which keep their pursuers after a coupling, coupling to a train with a car of one's own) are
      unit_commander.cpp's, installed in every game, and go by one switch - the level has a table of its own or a
      match's players - instead of "more than one player"; with the original roles each is the engine's own rule for
      the player's army (mp.cpp's three copies are gone, a match does not start without them). The hover glow has no
      test of the army's number left (the engine's `cmp edx,0x400` at 0x42390a is taken out; every object under the
      cursor asks the roles). `World.army` has one writer (own_army.cpp; determinism.cpp's `LOCOFIX_DET_ARMY` is
      asked by it, mp.cpp no longer sets it), set once at a level's start. `tools/test_army_numbers.py` also counts
      one of two armies by arithmetic (`^ 1`, `& 1`, `1 + army`, `% n`), a state kept per seat of two, players[0]
      by its offset, more of the engine's tests in a patch's bytes and an array declared for two; by it LocoFix
      had 199 places before this change and has 134, the repository's scripts 44 and 5, the built game's scripts
      140 and 91, with 23 lines exempt by their own word (13 before: the four byte lists of own_army.cpp and the
      glow test's bytes are marked now, the two unjustified ones are gone - one removed with its test, one counted;
      new are the shape of the authors' own citadel in two places, the engine's count of a kind per army in
      `ArmyVid`, and a wrong army's number the match's random test sends on purpose).
  407. Editor: NEUTRAL TRAINS can be set on every map (a player's report of 2026-12-18: the setting sat only on the AI
      screen of an enemy factory, so a map without one had nowhere to set it and stayed at ONLY WHEN HIT). Mission
      settings, the ENEMY page, has it under ATTACKERS: NEUTRAL TRAINS: [FIRES] [ONLY WHEN HIT] - the same value as the
      factory's screen (`AiKnobs.neutral_trains`), a step of the history from either place, saved in the same form
      (`#define NEUTRAL_TRAINS 1`, which the runner turns into `SetEnemyCanAttackNeutralTrains(1)`); nothing in the
      saving or the runner changed. In the test rig, the sandbox map with its enemy factory deleted, five neutral cars
      of crates 71 px beside the standing enemy train, two minutes: left alone or set back to ONLY WHEN HIT the script
      has no such line and the five cars stand at 100 hit points; at FIRES it has the line and the cars are gone after
      15, 23, 25, 33 and 41 s. With the factory there, FIRES set on its AI screen by the build before, by this one, and
      on the new page gives the same script byte for byte, and each place shows what the other set. The label is the
      page's longest, so its values' column starts 14 px further right ([PLAN...] goes under 2 TRAINS). It was first
      tried as a row of a neutral car's panel: that panel is full at 1024x768 (editor-mission.md).
  408. Setup: an update keeps a `Locoland.cfg` the player changed (setup.md, beside the lists of 398, which left it
      "still ours and overwritten"). It is the original's settings file the game reads at its start - the first
      resolution, the start dialog, `DebugMode` - and every update wrote ours over it. Now (`PLAYER_SETTINGS`,
      `merge_player_settings` in build.py; Setup merges in its work folder before it puts the files in, as for
      `maps\pvp.lst`): a file still byte for byte a version we shipped (one so far, its SHA-256 listed) is replaced
      by ours; a changed one stays as it is, every line and value, and gets only a key or a section a version of ours
      brings new - a key the player commented out stays out, a changed default of ours never replaces their value;
      an install into an empty folder writes ours. The uninstall is as it was (the file goes as the game's own).
      `tools/test_player_lists.py` has the cases: unchanged, another resolution, LF line ends, a version of ours
      with a new key and a new section, the second update writing nothing, Setup's own way.
  409. Editor: NEUTRAL TRAINS has a third value, NEVER (the maintainer on seeing 407's page: "where is the NO FIRE
      option?"): [FIRES] [ONLY WHEN HIT] [NEVER], on Mission settings' ENEMY page and the enemy factory's AI screen,
      one value. At NEVER no gun of the enemy takes a neutral train's car or its turret as a target on its own - not
      one its shell has hit, not an armed one that fires at it (the neutral still answers; "never" means never, an
      author who wants that fight picks one of the other two); an explosion beside the train damages it as before.
      Stored as `#define NEUTRAL_TRAINS_NEVER 1`, read by factions.cpp as the level loads; no line is ONLY WHEN HIT
      and `#define NEUTRAL_TRAINS 1` FIRES, as before. A name of its own, not `NEUTRAL_TRAINS 2`: the runner's
      `#ifdef NEUTRAL_TRAINS` would make a game older than this read NEVER as FIRES; with its own name an older
      game runs the map as ONLY WHEN HIT and an older editor keeps the line. The rule is one function,
      `enemy_stance` (ANSWERS / FIGHTS / NEVER), which `may_target` asks; not asked in a network match.
      With the armies' roles (404) it rides on their table: `#define NEUTRAL_TRAINS_NEVER 1` is read with the
      table's lines (`army_rules_read`), and `army_target_rule` answers NEVER for the pairs of `neutral_trains` - the
      computer's army that builds and attacks toward nobody's army -, FIRES being the table's `trains` (the script's
      switch) and ONLY WHEN HIT the pair's stance; `enemy_stance` is gone into it, no army's number is tested.
      `tools/test_factions.py`: 825 checks (NEVER with and without a hit, armed and unarmed, a turret, the
      engine's switch on as well, a weapon of every army, the other armies' guns and a match as before).
  410. Editor: a neutral train can have its own NEUTRAL TRAINS (the maintainer: "why can it still not be set per train
      as well?"). A neutral car's panel has THE ENEMY: [AS MAP] [FIRES] [ONLY WHEN HIT] [NEVER] - one value for the
      train, set on any of its cars, a step of the history; only on a car of the neutrals of an editor's map. The rule
      stays one function: factions.cpp's `enemy_stance` asks the car's own value first, then the map's (409). Kept in
      each car's command stack, `{ACT_TRAIN_STANCE 175, value, 0, "Stnc"}` (`train_stance.cpp`), as a car's life is
      kept (253): the map's file saves it, the script has no line of it, a car without it is AS MAP - old maps are
      unchanged. As a level that is played loads, `frame_limit.cpp`'s Level_Load wrapper (where unit_state's runs)
      calls `train_stance_level_loaded`, which names the cars to factions.cpp and takes the command out of the stack.
      A game older than this runs such a map with the map's value (in the test rig: no crash, both trains as the map).
      Not reached: a train built again in a factory (the map's value), a match (not asked). The object panels' rows
      are now as high as the room lets them be (`context_shape`): a car's panel of 15 rows ends at the tool's rows,
      38 px a row at 1024x768 and 25 px at 800x600 (before, its 13 rows of 41 px already ran over the tool's rows).
      In the test rig, a map at ONLY WHEN HIT with the enemy factory deleted, two neutral trains beside the standing
      enemy train: the one at NEVER (a combat car and a car of crates; the combat car was hit and answers) untouched
      for two minutes, the one at FIRES gone after 12 and 13 s; the map opened again shows NEVER on the panel.
      `tools/test_factions.py`: 835 checks.
      With the armies' roles (404) the train's value is the `own` argument of the table's `army_target_rule`
      (`may_target` looks it up for the car a target is or rides on), taken before the map's for a pair of
      `neutral_trains`; the panel's row shows for a car of nobody's army (`army_role(..).control`), not of army 2.
  411. Editor, Water: a water's fog lies over the water (the maintainer's pictures of 2026-12-19: DUST / DARKENS over a
      straight-edged part of a lake, inset in a RECTANGLE water, and left over dry ground after the eraser). The fog is
      drawn over its region's rectangle (Region_Draw 0x435770 -> Graphics_DrawFog 0x4103c0), and the Water tool's splash
      region only grew to its strokes' dab boxes and kept its rectangle through the eraser, a move by another way and the
      tiles laid past the dabs. Now every step that lays, takes or moves tiles fits the own splash regions of the waters
      there (not over the whole map, not a 750) to the pixels under their levels in their squares, 8 px round them, as a
      part of the same step (`water_fit_regions`, editor_edit.cpp): undo puts the rectangle back with the tiles. A
      mission's region is touched only when a step changes tiles under it; l05, l06, l09 and l15 run 2400 steps the same.
  412. Editor, Water: the eraser's row ERASER - WATER ONLY (the default) takes only the water and leaves the ground as it
      is now (the basin, its bed, what was shaped there since); GROUND BACK TOO gives the ground from before the lake back
      as before (`<map>.lakes` unchanged). A tile goes in both modes by one rule (`erase_settle`): when the brush went
      over its water but a rest of under 32 x 32 px past the brush (that rest kept when it joins a kept tile's water) -
      until then a square counted as a sheet's or with its cells back went whole however much of its water lay past the
      brush: the lakes cut straight along the squares with their basin and bed left bare, the lava's flat orange bed as an
      L-shaped patch (the maintainer's pictures). Its generators go with it. Texts in the six packs.
  413. Editor, Water: BED: ON paints sand (textures.tsv 3) under light and dark water - the ground round the authors' lakes
      in l11 and near l09's river bed, where l15's purple lake bed (11) showed bare at a shore as a stain -, the swamp's
      own (10) and forest floor (2, swamp 2's bed in l07); the lava keeps its flat orange (9): the lava is drawn half
      see-through and needs it under itself (dark rock under it was tried: the lava vanished on many frames). Maps painted before keep their beds (11 still counts as a bed's
      pixels to the eraser). No bed is painted below the map's bottom line, where no tile can lie.
  414. Editor, Menu: SAVE A MAP PICTURE (a player's wish on Discord; editor-ui.md "A picture of the whole map"). One PNG
      of the whole map at 1:1 - the ground, water, objects and rails in the editor's current light, nothing of the
      interface, the markers, the selection or the cursor - saved as `Screens\<map>-<date time>.png`; the status line
      says where. The game's own drawing, a tile a frame (`map_picture.cpp`); the view, the selection, the map and its
      unsaved flag are as before, and no step of the history. In the test rig mission 13 (3072 x 2304) took 16 tiles in
      0.5 s, 9 under a zoom; a band of one tile row is all it holds (the map's width x 3 bytes x the tile's height: 4096
      x 3072, the editor's largest, under 13 MB), the game's memory 1-2 MB more while it ran and none after.
  415. Minimap: the pirates' dots (army 3 on an editor's map, and the black side's) are a deep purple, #39156B, their planes
      and balloons a lighter one, #6A3FB0 (a player's suggestion on Discord, 2026-12-19: the dark grey of before was hard to tell
      from the minimap's dark green). `minimap.cpp` PIRATES_COLOR and BLACK_AIR_COLOR only; the campaign's colours are the engine's.
  416. Game: two forts side by side are captured one at a time (a player's report on Discord, 2026-12-19: over two parallel
      tracks, capturing one fort took half of the other one as well). The capture (`ai_default_event.lgc` `F162_0`, the
      mining plant's too) handed over every dead gun socket of the old side within 150 px of the fort, and the map keeps no
      link between a fort and its guns, so the neighbour's sockets nearer than that changed sides too: its guns came back
      for two sides and shot each other, and while a gun of the first fort stood within 150 px the neighbour could not be
      captured at all. Now a gun or socket belongs to the fort or mining plant with a socket nearest to it (the places of
      the editor's sockets); only a fort's own live guns keep it from being captured, and only its own sockets change
      sides with it. Checked in the test rig with two forts 71 px apart: before, all four sockets went to the player with
      the first fort and the second could not be taken; now the second fort stays the enemy's, whole, and is captured on
      its own beside the first one's guns. The campaign's forts and mines stand 198 px apart or more and every gun stands
      in its own fort's socket, so the missions play as before.
  417. Bars: the money crates and the creatures show no health bar, not even under the cursor (a player's picture, 2026-12-19). 403 gave the bars to
      every army, and the crates, army 3 in the campaign, and the flies, birds, hornets, fish, golems, tornadoes, pumpkins and
      polar bears got them too; `unit_info.cpp` NO_BAR leaves out those VIDs, whatever their army.
  418. Editor: the place of a car to bring shows in the editor too - the ring on the ground and the minimap's dot, from
      Mission settings as they are (a new place, radius or exit at once), whether SHOW THE PLACE is on or not; not on a
      picture of the whole map. Until now only a level that runs showed it (the maintainer's report). `delivery_mark.cpp`.
  419. Editor, Menu: SAVE A MAP PICTURE writes the map's preview into its own folder, `maps\<name>\<name>.png`, in place
      of the one before (written whole as `.part` first, then put in its place, so a failed picture never spoils the
      last one); a map not saved yet still to `Screens`. The maintainer: a preview in the map's folder, not a new folder.
      When it ends, a box says the picture's full path and size, or why it was not saved (shown after the frame, not
      inside the scene's drawing); the status line says it as before.
  420. Editor maps: BEAT THE ENEMY is won only when every army the player must beat has nothing left (a player's
      report on Detour, 2026-12-19: a few of the black side's buildings destroyed and the mission was won). The
      template's test in a map's main() asks "the enemy" as army 1 alone (`NoArmyUnits(1)`, `ArrivalsLeft(1)`),
      so on a map whose pirates fight every side the mission ended with the red army's last building while the
      pirates' factory still built. The editor now writes the goals' block, with the two defines that give those
      questions to the roles (406), on every map of its fight rules (`FACTIONS`, every map it saved), not only on one
      with a table; "the enemy" there is every army the player's army must beat (armies.lgc `ArmyIsEnemy`: its foe,
      or an army not on its side that fires at it on its own - the pirates of a FACTIONS map, not the neutrals who
      only answer), and its trains still to arrive. What counts of an enemy (`ArmyStands`): its train cars, its guns and its factory while it stands and
      works - a factory destroyed is a ruin until it rises again (as the original's does) and does not count then;
      not its repair point or other buildings, its robots, its creatures, its mines. While the enemy is not beaten the goals' block writes to
      `logs\error.log` every 30 s `GOALS: the enemy still has N:` and up to 5 of them (VID, place, army). The guns
      of armies 2 and 3 (the pirates' turrets and the machine guns on their fort's walls) are now dots on the minimap in
      the army's colour, as the armed units of armies 0 and 1 always were (`minimap.cpp`, only drawing): on Detour the
      machine guns on the fort's walls, missed by a player, kept the win off unseen. A map takes it at its next save in the editor; a map not
      saved again plays as before. The missions of the campaign do not use the template and play step for step as before.
  421. Editor: back from a level that ended (won, lost, ABORT) the editor is there at once again - it took one to two
      minutes on a big map (the window not responding; the maintainer, 2026-12-19, Detour). The undo history's objects
      were matched to the level's one by one against all (35 000 x 35 000 on Detour) when the level came back in another
      order; `editor_edit.cpp` `edit_restore_history` finds them by kind and place in 4 px cells now (143 ms), and a
      lack of memory there starts the history anew instead of ending the game.
  422. Editor: a mod's mine is a mine - a type that takes the script events of the mine 86 (its `events.tsv`) snaps onto the
      track, is placed unarmed, has the MINE label, IN PLAY and CHANCE on its panel, and its chance is rolled when the
      level starts (the roll's block asks `GetModVid("mod:name")` for it); before, the editor knew the mine by its number
      only and a mod's mine stood where it was clicked, off the track (asked on Discord, a modder's nuclear mine).
      `editor_edit.cpp` `is_mine`, `mods.cpp` `mods_events_of`, `editor_mission.cpp` `mine_block`.
  423. Bars: a robot that does not fight (class CIV_ROBOT - miners, engineers, the ones on parade), a mod's too, in any
      army, shows its health bar only under the cursor, never with the key I; every creature (class CREATURE) and the money
      crate never (the maintainer, 2026-12-19: they do not matter); the golem (409), a creature that fights, keeps its bars. The armed robots keep theirs. `unit_info.cpp`.
  424. Main menu: a map imported on the custom maps page that brings mods along asks to start the game again (its mods
      come in as the game starts), as the editor's import does; Yes starts it again at the main menu. Until then the page
      does not open such a map - neither to play nor in the editor - and says why under the list, offering the new start
      again; HOST GAME leaves it out of the match maps. Before, it was played at once without its mods' objects, saying
      nothing. A map without mods, or whose mods this run took in, opens as before. `editor.cpp` `menu_map_waits`,
      `mods.cpp` `mods_map_waits`, `custom_maps.cpp` (CustomMapProblem), `lan.cpp`.
  425. Editor: SAVE A MAP PICTURE of a map not saved yet goes to `Screens\` (with the time in its name), as it says in its
      box - it went into the editor's scratch folder of the new map (`maps\_new\`), which goes when the editor leaves
      the map, and the picture was gone with it. `map_picture.cpp`.
  426. Editor: in a level run from the editor (Run the level), the Esc menu's ABORT GAME - YES, BACK TO THE MAIN MENU goes to
      the main menu, as File > Back to the menu does (asking to save the map's edits first); before, it came back to the
      editor like the level's end. The level's end (won, lost) and BACK TO THE EDITOR still come back to the editor.
      `menutact.lgc.patch` (MainMenuAfterRun, 230), `restart.cpp`, `editor.cpp` `editor_main_menu_after_run`.
  427. Editor: a custom map whose script has no editor blocks (the author's own game, e.g. LocoSnake) keeps what Mission
      settings' OBJECTIVES, WIN, LOSS and BRIEFING were changed to: a save writes those texts into the files its script
      names (OBJECTIVES_FILE, WIN_FILE, LOOSE_FILE, BRIEF_LIST's pages) when they are in the map's folder; before, the
      save left them out with the rest of the settings and the map opened again with the old texts. The script itself
      and its other settings stay the author's, as before. `editor_mission.cpp` `texts_into_own_files`.
  428. Editor: HEIGHT before placing is ABOVE GROUND or FIXED LEVEL (the row's HEIGHT: ABOVE GROUND / FIXED LEVEL - n +,
      `Ctrl+L`; paulevs on Discord: pieces of a cliff placed side by side on a slope rose and sank with the ground and had
      to be set one by one). FIXED LEVEL makes the number one level of the map: every object placed - one by one, dragged,
      scattered, the Decals brush, the pipeline - stands at it whatever the ground under it (its lift kept within -512 to
      400 over that ground), RANDOM HEIGHT going up and down from it; `Home` takes the ground's level under the cursor
      (the preview's last spot with the cursor on the rows). The first switch starts the level where the preview stands,
      later ones find it as it was left; the two numbers are kept apart for the game's run, as the row's others. The
      preview, the height tag and the status line show the level (and how far above or below the ground it is there).
      What the track, a socket or the ground decides keeps its height (MsgPlaceLiftNot); ONTO TRACK still places on the
      line and turns, the level giving the height. The map's format is unchanged: an object's z was its height on the map
      already. Help page 56. `editor_edit.cpp` `placed_z`, `set_place_fixed`, `ground_level_here`. Checked in the rig on
      l02's slope (ground 65, 58, 18 under three stone pillars): FIXED LEVEL 77 put all three at z 77, ABOVE GROUND 16
      at 47, 32, 19 over ground 31, 16, 3; a scatter of 13 at level 34 all at z 34; Home took 1 and 34; saved, loaded and
      run as a level they stood where they were.
  429. Editor: RANDOM HEIGHT has a range up and another down (the row's RANDOM HEIGHT: OFF / ON  UP: - n +  DOWN: - n +;
      Kuro's request) instead of one +-n: each object placed stands at HEIGHT plus a whole number from -DOWN to +UP, each
      0-64 (8 at first, as the one number was, so the start is the same); 0 on one side puts them on the other only. The
      numbers were never kept between runs or in a map, so nothing saved changes. Help page 38. `editor_edit.cpp`
      `random_lift_draw`. Checked in the rig on l02: 11 stone pillars scattered at UP 0 / DOWN 8 stood 1-8 below HEIGHT,
      11 at UP 12 / DOWN 0 2-11 above.
  430. Editor: in the unit panel Shift makes the - + of every value row a smaller step, as the times' (10 s, Shift 1 s)
      and the mine's PERCENT (5, Shift 1) already did: AREA's radius and the patrol's distance at an enemy 50 px, Shift
      10 px (`order_radius_step`; within 50-2000 as before), LIFE 10 %, Shift 1 % (from 10 % up as before). AMMO and
      FRAME go by one already. A value cannot be typed in yet. `editor_edit.cpp` `area_row`, `patrol_fight_row`,
      `state_rows`. LIFE shows the percent the author set (`unit_state::life`) where a car has one, its hit points'
      share only where not: read back from the hit points a car set to 91 % could show 90 (the engine keeps them against
      another full value), and a train showed "90-91 %". Checked in the rig on POLIGON (sandbox), the east line's enemy
      gun train: AREA 300 + 50, then with Shift + 10 + 10 - 10 = 360 (before: Shift ignored, 400); AT AN ENEMY: CHASES
      300 + 50, Shift + 10 + 10 - 10, then - 50 = 310 (before: 350); LIFE 100 - 10, then with Shift 91, 92, 93, 92, one
      value each (before the display fix "90-91 %"; before 430 Shift + gave 100). The tips say it in English and Polish.
  431. Editor: the water panel's PARTS says "1 - TWO LAKES SHARE A SQUARE" only when two lakes really share one: a
      square whose seen water is two patches or more counted as two lakes even when the patches join through the squares
      around it (one lake whose shore goes out of a square and back in; the guides' picture of the panel showed it on one
      lake). The patches are joined
      across touching squares where both squares' points along the common side (or at the corner) are wet.
      `editor_edit.cpp` `water_parts_seen`. Checked in the rig on a new map (RECTANGLE of light water, level 72 on
      ground 70, a ridge of the ground raised into it): the ridge ending inside the lake - before "1 - TWO LAKES SHARE A
      SQUARE", now no PARTS row; the ridge cutting the lake through - the row says it before and now. The guides'
      pictures of the water panel (water-panel-en / -pl), whose lake showed the false row, made again (800x600).
  432. Mods: a mod.json's `"openlocoland"` is read as the launcher's update check reads the game's own version
      (`update_version.h`): a pre-release is below the release it leads to, so a mod for `0.2.15-beta.2` loads on
      0.2.15-beta.2, beta.3 and 0.2.15 - before, "0.2.15-beta.2" was read as 0.2.15.2, above the game's 0.2.15 (its
      "-beta.3" cut off), and the mod was left out even on beta.3. A mod for `0.2.15` is not loaded on a beta of it; the
      line names the game's whole version ("this is 0.2.15-beta.3"). `mods_merge.h` `release_of`, `res_tool.py` the same.
      `mod_convert.py` to-json kept the oldest versions of the mods a mod.ini's `requires=` names as an `x-minimum` key
      nobody reads (and `optional=`, `incompatible=`, `openlocoland=` as `x-` keys): they are now `"depends": ["plants
      >= 1.2"]`, `"optional"`, `"incompatible"`, `"openlocoland"`, and to-tables writes them back into mod.ini.
  433. Mods: two mods adding things of the same name (an object type, a weapon, a sound) say so. Both stay in the game as
      before, each named by its mod (`a:car`, `b:car`), but a map's script's `GetModVid("car")` without the mod's name
      found neither (0) with only a line in `LocoFix.log`. Now `logs\mods.txt` has a warning under the later mod for
      each earlier one, naming both mods and the names ("warning: b: car (an object type), boom (a sound) - the mod a has
      the same names: both mods' things are in the game ...; a map's script's GetModVid("car") ... finds neither (0) -
      write GetModVid("a:car") or GetModVid("b:car")"); the launcher's mods window shows the mod "in use, warnings: 1"
      with the line, and the Mods line ends with "same names in two mods: 1 - see logs\mods.txt" (`mods_same`, six
      packs). `mods_merge.h` `apply_mod`, `res_tool.py` the same, `mods.cpp` `status_text`.
  434. Main menu, MODS page: a mod's name longer than the name column - a mod a map brings along has "(with the map
      ...)" after it - ran over the IN USE / NOT LOADED column. The column is 214 px, 26 letters of the menu font, at
      every window size (the menu is laid out on its 1024 x 768 screen); a longer name is cut to 25 letters, the last
      three "..." (`MOD_NAME_LETTERS`), so one letter's gap stays before the state. The whole name is in the
      launcher's mods window. `mods.cpp` `mods_extern` (ModName, 225).
  435. Editor: RESTART MISSION in a level run from the editor (Run the level) of a map whose script has its own main()
      (no editor blocks) restarts the level - its script loads the map's own file (its CUSTOM_MAP), not the run's copy,
      and that was taken for leaving the test: the editor came back on the map. The map the copy was written from,
      loaded while the copy runs, is the copy again. A map with the editor's blocks restarts as before; the level's
      end, ABORT GAME and BACK TO THE EDITOR leave the test as before. `editor.cpp` `editor_level_redirect`.
  436. Main menu: a click on a map of the custom maps page that waits for its mods (424) asks to start again each time,
      also right after the player answered NO; before, a click within 3 s of the answer only showed the line under the
      list and looked like nothing. The briefing's start, which asks twice in a row, still asks once (the same map is
      not asked again within 500 ms of the answer). `editor.cpp` `menu_map_waits`.
  437. A factory's build panel no longer crashes the game on a map that limits how many of a train may be built (a
      player's report on Vulcanic Uprising, v0.2.15-beta.3). The test of 397 that counts the queues of the player's own
      army named its offsets as C++ constants inside `__asm`, and the compiler took them as variables: the code read
      the object's address plus the constant's address instead of its flags. The offsets are numbers now.
      `unit_limit.cpp` (queue_of_army).
  438. Editor: saving a map no longer ends the game when a car stands on a rail point by a link the point does not have
      (after a load that said "RAIL: Read error", or rails changed under it): the save wrote the link's other point
      and read it from a null pointer. Before the save such a car's end takes the first link its point has, at the point
      itself, and the log names the car; a point with no link left is named in the log too. `editor_edit.cpp`
      (edit_before_save).
  439. MULTIPLAYER: a line of `maps\pvp.lst` that HOST GAME does not offer - its path over 64 characters, outside
      ASCII, with ".." or a space, or no such file - is named with the reason in `logs\LocoFix.log` and in HOST GAME's
      lines while nothing else is said there (after a switched match map's note), as a switched map with such a name
      is; before, it was left out saying nothing. The same lines are refused as before. `lan.cpp` `read_maps`,
      `not_offered_note`.
  440. MULTIPLAYER: the page remembers between runs what was used last - the way (LOCAL NETWORK or INTERNET, HOST GAME
      or JOIN GAME, those rows chosen when the page opens), the game server (by its meeting server's address, so an
      edited or reordered list of `OpenLocoland.json` finds the same one, or the first when it is gone), the map (by its
      title), the speed, the money and JOIN GAME's address - kept when HOST or JOIN is pressed, in the players' key with
      the game's other settings. Never the password, the port or the code. Before, every start began with the first
      server, the first map, 1.0, $1000 and an empty address. `menu.lgc.patch` (MultiRemember, MultiRecall), `lan.cpp`
      `remember_address` and `server_text` (LanText 101 + 10 * place: a server's address), `script_paths.h` `reg_value`.
  441. Editor maps: a unit drowns by the depth of the water over it, not of the map's highest water. The editor writes
      one `WATER_Z` for a map, the highest level of its light, dark and swamp water (71), and `gametact.lgc` damaged every
      unit below it: on a map with waters at 38 and 63 a train in the shallow water at 38 was more than 25 below 63 and
      blew up at once, and a unit on dry ground lower than 63 anywhere on the map lost hit points. The editor now writes
      `#define WATER_Z_LOCAL 1` beside that `WATER_Z`, and under it the rule takes the level of the highest water tile
      over the unit's place (the new script function `GetUnitWaterZ(int unit)`, 171, declared in `export.lgc`): shallow
      water takes 1 + depth / 3 a second, more than 25 deep still destroys, dry ground and a bridge over water take
      nothing, and a water drawn by a 750 region (no tiles) drowned no one (until 510: it drowns as tiles do). Only the editor
      writes the marker, so everything without it plays exactly as before: the missions (which keep their `WATER_Z` a few
      levels under the surface on purpose: l11 60 / 50, l16 16 / 12, l17 63 / 55), the rising water (`WATER_Z
      flood_now_z`), hand-written scripts - permafrost and SHEN-KA-DOO among them - and every editor map saved before:
      such a map gets the fix only when it is saved again in the editor (or run from it). An automatic rule for every
      editor map was not taken: it would have changed mission 17's map as a match map (permafrost: tiles over the whole
      map at 63, `WATER_Z` 55) and hand-written maps nobody can list. Checked in the test rig: the map saved before the
      change plays the same on both builds; saved again, the shallow water drowns slowly, the deep water at once, dry
      ground and lower water under a unit harm nothing; permafrost, the rising water and missions 11, 16 and 17 as before.
      `water_depth.cpp`, `restart.cpp`, `editor_mission.cpp`, `gametact.lgc.patch`, `export.lgc.patch`.
  443. Logs: a second game started from the same folder while the first runs writes `logs\LocoFix-2.log` (`-3` ...) and
      leaves the first one's `LocoFix.log`, `LocoFix-previous.log` and `LocoFix-crash.log` and the dated error logs alone;
      before, its start moved the running game's `LocoFix.log` aside and both wrote into one new `LocoFix.log` (a player's
      crash log of 2026-12-21 held the crashed game's last minutes mixed with a second game's lines). The problem report
      takes the `LocoFix-<n>.log` there are. `locofix.cpp` (take_copy_number, clean_up_logs), `report.cpp`.
  444. Crash log: a game that ends on an out-of-memory C++ exception (`std::bad_alloc`, nothing caught it) says so under
      the crash line, with the address space used and the largest free block left; before, the log named only the
      exception's code E06D7363 at `KERNELBASE`. `crash_log.cpp` (is_bad_alloc).
  445. In a level the camera no longer goes below the map's bottom edge: its room below the map is the engine's own (the
      state bar's height less 2) at every minimap size. A minimap bigger than the interface (MINIMAP TWICE at the normal
      interface, a player's report on v0.2.15-beta.4) let it go down as far as its frame was high (42, 47), so that the
      frame hid no more of the map's bottom right corner than the original's - and a strip of what lies outside the map
      (black, or the edge of the map's ground) as high as the frame stands over the bar showed across the whole view,
      with the track that leaves the map drawn into it. Now the bigger frame hides the corner under it, as the original's
      frame hides its own: at the normal interface 104 x 30 map pixels for the normal frame (the original's), 208 x 108
      twice and 312 x 186 three times; at the interface twice the frame three times 312 x 136 (at the level's own zoom;
      under a zoom the same window pixels). What stands there can still be reached by a click on the minimap and the
      right-click orders there, not seen or clicked on the map. The settings page no longer says "A STRIP SHOWS UNDER
      THE MAP" over a bigger minimap's preview, and the bigger minimap arrow's mouse tip says it covers more of the
      corner. A map smaller than the window, shown whole with black below its picture (a 4:3 map in a 5:4 window:
      mission 1 at 1280 x 1024), took the whole bar's height as room though the bar stood partly over that black, so a
      black strip showed above the bar at the bottom; the room is now only what of the bar stands over the map's
      picture. The editor's camera is as before. `status_bar.cpp` (set_bounds), `zoom_view.cpp` (zoom_view_below),
      `minimap.cpp`, `menu_version.cpp`, the packs' `strings.override.ini`.
  446. The big missile steers after a moving train at any frame rate (a tester's video, v0.2.15-beta.4, his map and the
      mission Ore: launched at a locomotive coming toward the launcher, it flew straight on over it and set off its
      nuclear blast 200 px past the map's edge). Every object turns by whole direction units a step, rounded on each
      step alone, and the step is the real time since the previous frame: the big missile (a full turn in 5000 ms)
      turned by 0 on every step of 9 ms or less - with the frame limit 120, 144, 165, 240 or none it never turned;
      the rocket car's and the towers' missiles (2500 ms) stopped with steps of 4 ms or less. Their steering now
      carries the fraction over in the game's own time, so they turn at their rate whatever the frame rate; at the
      default 60 and in a network match (16 ms steps) nothing changes. Besides, a steered missile whose target a
      command takes from it - every attack on a car is called off when the car changes its army, by a coupling or a
      repair point - flies on to the target's place at that moment and explodes there, as it does when its target is
      destroyed in flight; before, it flew straight off the map. Shells, mortar balls and every other object turn and
      aim as before (the shared turning of guns, trains and aircraft rounds the same way; changing it is a task of
      its own). BUGS.md F65, F66, `cannon_goal.cpp`.
  447. Docs: a map's script firing at a fixed point of the map - `Action(unit, ACT_COOR_ATTACK, x, y)` (37), the order
      the player gives with Shift and the right button - measured in the test rig and written down (`MODDING.md`
      "Firing at a point of the map", with an example: when the player takes the crate two mortars fire, each at its
      own point, every 6 s; `engine.md` "A shot at a point"). No engine change: it already does what map makers asked
      for. x, y is a point as the screen shows it (a map point: `x, y - GetGroundZ(x, y)`; the game's own AI writes
      `GetY(o) - GetZ(o)`). Given to a gun (a car's `ACT_GET_LINK`) only that gun fires and nothing moves - out of range
      it drops the order; to a car with a gun, that gun (out of range not tried); to the locomotive, every gun
      in range, and the train drives into range when none is. One shell a gun, then the order is over; given again every
      5 s it fired each time; a mortar, a cannon and a rocket car alike; the computer's army too, while driving. A gun attacking an enemy fires at the point when
      ordered and goes back to the enemy; a snowdrift on the point stays (it has no hit points). `ACT_ATTACK` on a
      decoration still does nothing (the train keeps COM_ENGINE_ATTACK at it, no gun takes it): `ACT_COOR_ATTACK` at its
      point is the way, so it was left as it is.
  448. A shot at a point hits the ground the cursor shows on raised ground too (a tester's report, 2026-12-22: a mortar
      "cannot hit between the two hills"; `BUGS.md` F75). The player's forced attack (Shift and the right button on the
      ground) and a script's `ACT_COOR_ATTACK` give a point of the screen's plane; the act read the ground's height at
      that point's own y and put the target there plus that height - over a pass between two hills the height of the
      hill behind it, so the target stood on the hill in front and every shell fell there; on a slope up or down the
      slope from the spot. Now the height is that of the ground drawn at the point, found as the editor's cursor finds
      it (`ground.h` `shown_at`, shared with `editor_edit.cpp` map_point), from the height grid alone - the same in both
      games of a match. Flat ground gives the very height of before, so on flat ground the order is the same to the bit.
      For a train (the flagman, a car) and for a gun given the order itself. `point_attack.cpp`; the test switch
      `LOCOFIX_TEST_POINT_OLD=1` keeps the old height; `tools\test_ground_shown.py` checks the rule without the game.
  451. A thing hidden by a script (`ACT_SET_INVISIBLE` 1) and then given another type (`ACT_CHANGE_VID`) keeps its
      linked part hidden: the change of type made the new type's part (its `linkNvid`, a light) as a new, shown
      object, so the light shone with nothing under it until the thing was shown again (a modder's report, 2026-12-20;
      the game's own fault, BUGS.md F63). Hiding and showing a thing without a change of type was right before and is
      unchanged. `engine_acts.cpp` (change_link_stub).
  452. The fly nest (VID 265) no longer drowns: a nest placed in an editor map's water lost hit points every second
      (a player's report, 2026-12-20). `gametact.lgc`'s drowning passes over the VIDs of `WATER_Z_ARRAY` in
      `constants.lgc` - the underwater dragon 250 and the fish 418 -, and the nest is now among them (the game's copy and
      the English and Polish packs' own, which the game reads first). No mission changes: the missions that define
      `WATER_Z` (11, 16, 17) have no nest, and l06's two nests stand in a map without `WATER_Z`. A train in the same water
      drowns as before; the rising water's preview in the editor no longer marks a nest. Left as they were then: Charybdis's eye
      (256, 100 hp) and the mine (86), which l15's own flood spares - both spared since 488.
      Checked in the test rig: two nests in an editor map's water, before the change one lost 5 hp at each tick and the
      one in deep water was destroyed at once, after it both keep 225; the locomotive in the same shallow water still
      loses its 3 at a time. `constants.lgc.patch` (game, lang/en, lang/pl), `editor_edit.cpp`.
  453. Editor: a fence turned with a selected block (R / E) keeps its kind - the fence 626 is a wall's four ways (its
      looks 0-3) and a picket fence's (4-7), and a quarter turn took every wall to the picket fence along the same line
      and every picket fence to the wall (a player's report, 2026-12-20). Its looks were taken for eight ways over half
      a turn (128 a quarter); a type whose every look has its mirror image in its own half is now two kinds of half a
      turn each, a quarter two looks on within that half. Every other type turns as before. Checked in the test rig: a
      block of the fence's eight looks, the walls 106 and 908, the desert fence 849, a high-rise, a plant, a
      locomotive and a gun car turned four times right and once left - the fences now a quarter each, kind kept, back
      as they were after four; the rest the same directions as before. `editor_edit.cpp` (halves_of_kinds,
      turned_look).
  455. Editor: Ctrl+PgUp / Ctrl+PgDn change a height by 1 (a map maker's wish of 2026-12-19, promised for this
      version): the selected or dragged objects, HEIGHT of the object to place and of the Decals brush, the Bridges'
      height on top - where PgUp / PgDn move 4 and Shift+PgUp 16; a water's level and a sheet's moved by 1 already.
      Ctrl+PgUp / PgDn had no meaning in the editor (the key went to the held level, which does nothing with it), and
      Ctrl+Home stays nothing; the wheel is left as it is (Ctrl+wheel is the tool's own, Ctrl+Shift+wheel turns). The
      selected object's status line and help page 4 (KEYS) name it in the six packs. `editor_height_rule.h` (step),
      `editor_edit.cpp` (height_change, the keys); `tools/test_height_rule.py`.
  456. Editor: Run the level after the first save of a new map no longer runs, and comes back, on a black ground (a
      player's report, "Broken terrain": a folder made by hand under `maps\`, the map saved into it - the folder had no
      part in it, the plain save is the same without it). After that save the level held is still the new map of
      `maps\_new\` and its copy for the run pointed at that folder's picture, but the editor's map was the saved one,
      so `maps\_new\` was removed as the copy loaded: the run and the editor after it had a black ground, and a save
      from there (after its question) wrote the map with no ground at all. The copy now takes the picture along into
      `maps\_run\` in that case only - the picture lies in another scratch folder than the current map's -, as a save
      under a new name does; every other run points at the picture of the level held, as before. A map already saved
      so has no ground record, its own `<name>.vid` lying beside it unused (formats.md "Map files"). `editor.cpp`
      (write_map_files).
      Then, for the maps it already broke: a map the editor opens with no ground record, or with one naming a picture
      that is not there, while its own `<name>.vid` of the map's size lies beside it, points at that picture again
      before it is read - the ground object such a save also left out put back in the middle, as File > New makes it,
      the map file written so (the file as it was kept first, once, as `<name>.map.before-ground`), the status line says
      both (3 new texts, every pack); played without the editor such a map stays black until it is opened there; a
      picture of
      another size is left, and said. Before, such a map stayed black and REPAIR MAP found "no ground object". A save
      whose scratch folder's picture cannot be taken along (read-only, a disk full) now stops with its message; before,
      it saved the map pointing into the scratch folder, black at its next load. `editor.cpp` (editor_ground_recover,
      write_map_files), `editor_newmap.cpp` (recover_map_ground), `frame_limit.cpp`.
  458. Editor, Track tool: laying a line no longer drags the frame rate down (a report: 47 -> 6 fps on a big map, a run of
      15 rails on an ice bed). The preview's rails and beds are software sprites the engine drew with a lock of the back
      and the depth buffer each - two locks a rail and two a bed every frame, each a sync with the GPU; they are now
      drawn in the same order under one lock. On 3190 rails at 1920 x 1080 (LocoFixDraw, an Intel Iris Xe laptop): 33-52
      locks a frame -> 3, 9.5-14 -> 25-27.5 fps with a line under way (39-47 without one, as before); under dgVoodoo,
      where a lock costs less, 22.5-26 -> 23-28.5. The same
      picture (screenshots byte for byte) and the same track laid (the saved maps' objects the same). Whether a rail
      lies on a bridge's deck no longer walks every object of the level for each rail of the preview, nor for each
      rail of the map when the ground under the track is levelled. `editor_edit.cpp` (draw_track, draw_vids_locked,
      on_bridge_deck, rail_bridge_pieces); editor-objects.md "What the line's preview costs a frame".
  460. Editor: an armed car's gun no longer stays on the map without its car after an undo (a map maker's report,
      2026-12-21: a gun left standing that nothing could select or undo). A step that turns a train round keeps its
      cars' guns (their direction); when such a car was taken away (undone, deleted) before Run the level, the
      history kept over the run made the car again - with its own gun - and its old gun again beside it, alone; the
      history's undo and redo then put that gun in and out of the map by itself, and it stayed where no car was (and
      the redone turn turned that gun, not the car's own, which faced back along the car). Now a car's gun is the gun
      of the car it goes with (matched or made again), never made on its own, and an undo or a redo never puts a
      linked object in or takes it out without its car. Checked in the test rig: a gun car placed, turned round, both
      undone, Ctrl+R there and back, redone and undone - before, the gun stood alone on the track; now nothing stays,
      and the redone car's gun faces with it. `editor_edit.cpp` (apply, edit_keep_history, restore_history_objects).
  461. A kind's colour from the editor (KIND'S COLOUR) now shows on the decals - grass, bushes, flowers, stones - however
      the map is started (a player's report, 2026-12-21: the colours shown in the editor's quick test, not from the main
      menu). The colours were saved in the map's script and ran at its start, but the engine paints a decal (class 8)
      into the ground's picture as the level reads its objects, before the script is loaded, so in play the decals were
      in the ground in the game's colours; in the editor (its quick test too) decals are objects and were drawn coloured.
      Other kinds were coloured in play already. As a level loads outside the editor, the colour lines of its script's
      editor block are read and the decal kinds among them are given those values before the objects are read - the
      values of the map's own files, the same on every machine; the script gives them again at its start, and they go
      back to the game's at the level's end as every change of a level's (244). Maps saved before need no new save: the
      lines were in their script. `editor_vid_colour.cpp` (kind_colour_level_loading, kind_colour_level_released),
      `frame_limit.cpp`, `level_types.cpp`; editor-ground.md "The colour of a kind".
  462. After a change of type (`ACT_CHANGE_VID`, given at once or queued with `AddCommand`) the new linked part faces
      its thing's direction, as when the thing is made: it was made facing direction 0, and a part that turns by
      itself (a light, a gun) stayed so - a light of several directions changed its colour, a gun turned back by
      itself (a modder's report, 2026-12-21; the game's own fault, BUGS.md F64). The other orders - showing and hiding,
      `ACT_CLEAR_STACK`, `ACT_CHANGE_DIRECTION` - never turned the part, and a direction a script gives the part after
      the change stays; a thing turned by `ACT_CHANGE_DIRECTION` turns a part that turns by itself as before (a gun
      follows by its own code, a light does not). `engine_acts.cpp` (change_link_stub).
  463. A mine no longer goes off under a train of its own army, and its own army's trains drive over it - every
      army's alike, a player's and the computer's, in a single game and in a match (a player's report of a network
      match, v0.2.15-beta.2: their train blew up on their own mine, and their trains were routed round their own
      mines). The original set an armed mine off under any car within 30 px but a repair car, and kept its own army
      away only by closing the mine's rail point to that army's trains. Now a mine goes off only under a car of
      another army - the same army number, so an ally's mine still goes off as before - and closes no point; for the
      other armies nothing changes, and a point with an own and an enemy mine is the enemy's mine to everyone else.
      One rule for every side, so the missions and a match work alike: the computer's trains, which went round their
      own mines or lost a car on one, now drive over them on the missions where it has mines (l05, l09, l10, l12,
      l14). Played against the per-army rule for 10 minutes with no input, l05, l09 and l14 do not change, on l10 the
      seeds where the computer gets a mine bring its second wave sooner and with a brander, as its seeds without a
      mine already do, and on l12 the computer's attack train, which stood for good in front of its own mines from
      508 s, now reaches the player's train at about 540 s. A repair car that drives onto a mine, its own army's or
      an enemy's, takes it - into its stock when it has room (0 to 1), else the mine is only removed; the original's
      took an enemy's mine the same way, but never reached its own army's, whose closed point routed it round. The
      mine's script stops the car at once to take it, and a stop at once from full speed costs each car of the
      train 2 (`Train_HardStop`, the original's). The editor's mine-chance block no longer closes the points of the
      mines that stay. `ai_default_event.lgc.patch` (F086_0), `editor_mission.cpp` (mine_block), BUGS.md F73,
      MAP_RULES.md 7.
  464. A flamethrower's flame no longer flies on across the map when it misses (players' reports, single game and
      network match). A flame at a target closer than about 100 px passed over it still too high to hit - it starts at
      the turret's height and sinks slowly - and, unable to turn, flew straight on until something stood in its way or
      it left the map (on DESERT HEAT: 11 s and 900 px). Such a flame now ends right past its target, with the
      original's own end of a shell; flames that hit are as before. `flame_end.cpp`, BUGS.md F70.
  465. Network match: the red player's train with an infantry car goes where it is sent while its robots are out (a
      player's report on Permafrost, v0.2.15-beta.2: the train kept stopping and would not take a move order). A robot
      with nothing to do looks for an infantry car of its army with room for it; the original let it take a moving car
      only for army 1, the computer's enemy, and then stopped that train where it stood (a move to its own place and a
      stop) so the robot could board - in a match army 1 is the red player, whose orders were called off again each
      time a robot looked. The test asks the armies' roles now (`ArmyIsFullAI`): only the computer's enemy stops its
      train for its robots; a player's robots, of any army, walk to their car when it stands, as army 0's always did.
      `ai_default_event.lgc.patch` (F070_0), armies.md "The scripts' questions".
  469. The enemy's AI sends its damaged trains (or those out of ammunition) to a repair point one at a time. Sent all
      at once, as the original did, they met on the point's line and coupled (mission 17: 6 cars) or stood nose to
      nose for good (missions 11 and 17); the maintainer saw a map with its repair depot on a loop jammed full. A train
      that needs a repair now keeps its task while the point is busy: another train of its army is on its way and not
      stuck (it has moved within 30 s and come nearer within 120 s), or has just been there and is not yet 250 px off
      (40 s at most; one that stops nearer is sent off once). A stuck trip has its move given again every 30 s (the
      original never gave it again while the train had a command). The price: with many damaged at once the last
      waits its turn (mission 17, nine trains hit at once: one trip every 30-90 s, none stuck; before, six were
      repaired in 50 s and two stood for good). The enemy's trains still couple with each other on a push line (missions 11
      and 14); 550 splits them again. `trainstact.lgc.patch`
      (RepairStart, RepairProgress, RepairEnd, RepairLeave, RepairBusy, RepairFree); the trains under the editor's
      orders (drive, patrol, AREA and the others) still do not go for repairs.
      The 120 s and its retry are what free a train that shuttles to and fro without coming nearer: in mission 11 a
      train shuttled between two places for some 120 s (it was not on a long way round, as first read), was let go and
      given its move again, and then went round and arrived. Over 22 rig runs (some 120 trips) the 120 s let go of 5
      trips that arrived later, at least two of them only after that retry; a limit of 240 s, or "has moved within
      30 s" alone, held mission 11's point for the shuttling train for the rest of the run (180 s and more) and no
      other train got its trip (the box, 2026-12-22). The cost: "one at a time" is not a guarantee - a second trip may
      start while the one let go still travels, and that one holds the point again once it comes nearer. In the runs
      with this rule (4 such overlaps) the two did not couple and did not stand nose to nose: in the foundry and
      Guarded Highground the second arrived and went while the first still travelled. Not checked: two such trains
      meeting at the point (mission 11: the run ended as the freed train arrived). With the first round-2 rule (no
      nearer for 30 s) two overlaps ended in a coupling at mission 11's point (6 and 16 cars).
  471. Settings page: the preview of the bar along the window's bottom (49) - the bar a player sees only on this page
      is that preview, on purpose - no longer has a magenta line along its top under LocoFixDraw. The layer took a
      surface's colour key only from SetColorKey, not from the description it is made with (`DDSD_CKSRCBLT`), as
      DirectDraw and dgVoodoo2 do, so `menu_version.cpp`'s pictures were keyed on black: the bar's transparent
      magenta rows showed and its black pixels were left out. `draw_ddraw.cpp` (Surface).
  473. Main menu: after a question box or a dialog (DialogScope: the custom maps page's "start the game again?",
      IMPORT MAP, the delete questions, the editor's dialogs) the next click counts again. The release of the click that
      opened the box went to the box, so the game had the left button down until the next click, which it took as no
      click: the first click on a map after NO did nothing. The game's held mouse bits are cleared when the box closes.
      `editor.cpp` (~DialogScope).
  474. Main menu: on the custom maps page a reason longer than the line under the list (a map that waits for its mods,
      424: 80-98 letters) comes in lines of 44 letters as the script's error does, with the list a row shorter; before,
      it ran past the panel's right edge. A one-line reason shows as before. `custom_maps.cpp` (CustomMapProblem),
      `menu.lgc.patch` (CUSTOM_MSG_CHARS).
  475. MULTIPLAYER: a line of `maps\pvp.lst` whose path is not a map file - a folder such as `maps\`, or a file that
      does not end in `.map` - is not offered and is named with its reason "not a map file" as the other refused lines
      (439); before, HOST GAME offered a folder line as a map titled "MAPS\". `lan.cpp` `read_maps` (map_file),
      `not_offered_note`.
  479. Editor: a number of a panel's row can be typed (the maintainer's wish of 2026-12-19: "typing one's own value
      everywhere"; before, only its - + stepped it). A click on the number itself opens a small input in its place:
      the digits typed replace it (a time as 90 or 1:30), Enter takes it, Esc leaves it, a click elsewhere takes it,
      the right button leaves it. The number taken is held to the row's own limits, which its - + keep already (the
      status line says so when it was: "3000 typed - the most this row holds is 2000"), and goes through the row's own
      setter, so it is one step of the history as a click of + is (a number not changed is none). While it is open
      the editor's keys do not fire (digits pick the tools, letters are the tools' keys): the editor's message
      function asks the input first, with Mission settings' guard (a character is typed only when its key went down
      there; a key with Ctrl leaves the input and goes on). One mechanism (`editor_rows.h` `NumberInput`,
      `number_field`): a row opts in with its number, limits and setter. Wired: the object's panel - AREA, AT AN
      ENEMY's distance, STARTS (AFTER n S), REBUILT IN, LIFE, AMMO, FRAME, PERCENT; the Arrivals panel - WHEN's AFTER
      and NOT BEFORE, WHEN THE PLAYER PAYS, REPEAT's times, EVERY, a guard's radius; a factory's panel - IN THE LIST,
      AT MOST, an entry's time, WHILE's N, EVERY, REPEAT's times, the AI's ATTACK AT ONCE, AGAIN AFTER, RAIDS FROM, A
      RAID LASTS. Left out: RAIDS (no one number: NONE / EVERY m:ss / EACH ITS OWN), ALL ATTACK (no effect on an
      editor map), Mission settings' own rows (its own window and typed line). The factory's IN THE LIST and AT MOST
      - + now step from the number as it is rather than as the last frame drew it (a typed one is taken by the same
      click). Help page 27, the status tip over a typable number (`TipNumberType`), `MsgNumberLow` / `MsgNumberHigh`,
      6 packs. `editor_rows.cpp`, `editor_edit.cpp` (`Choice::input`, `set_life`, `set_ammo`), `editor_arrivals.cpp`,
      `editor_factory.cpp`; editor-mission.md "A number typed into a row". The input closes on its own when two
      frames in a row ended without its row (`number_field::frame`); the first version's 250 ms closed it in the rig
      before a key came. Checked in the rig (sandbox, 1024x768): AREA 125 typed and taken, letters typed between did
      nothing, Ctrl+Z / Ctrl+Y one step; 3000 held to 2000 with the message; Esc left 2000; a click on the map took
      400; LIFE 55, LIFE 5 held to 10 with the message; AMMO 99 held to 25 (no step), 12 taken; an arrival's AFTER
      typed 1:30 (90 s); REPEAT 1 held to 2, Esc after 50 left it, R / E / Backspace / 7 gave 7 taken by a click
      elsewhere; a factory's IN THE LIST 60 (1:00), AT MOST 3, the AI's ATTACK AT ONCE 0 held to 1, AGAIN AFTER 90 by a
      click elsewhere. On the build before it, the same click on AREA's 300 PX did nothing and 1 / 2 picked the Select
      and Delete tools. Help page 27 in en and pl fits its frame.
  480. Editor: triggers - a thing appears or goes when a train comes. A region's panel has TRIGGER: NONE / A TRAIN
      ENTERS with its NUMBER (1-16) and TRAIN OF: an army, a money crate's TRIGGER: WHEN TAKEN and TAKEN BY:; any other
      object that is no unit, car, region or crate has IN PLAY: ALWAYS / APPEARS / GOES and WHEN: the trigger (a rail
      only APPEARS: a rail is never taken away in play). The held editor shows the numbers on the map. Each is a command
      of the object's own stack ({176, kind, trigger + army * 256, "Trig"}), saved with the map as the targets' marks
      are; as the level loads to be played LocoFix takes the marks out and takes the APPEARS objects out of the world as
      the editor's delete does (a rail's points and links with it), and the script's TriggerFire (extern 181) brings
      them back as the editor's undo does, or takes the GOES ones away, once. A map with a trigger gets the script block
      "<editor triggers>" (TriggersTact every tact: a car of the army with its foot in the region's rectangle; the crate
      gone with the nearest car within 90 px of that army); a map without one is written byte for byte as before. A
      rail that appeared is track for every train, the enemy's too (the maintainer's decision). In a match the triggers
      run on both machines in the same step: the editor's match function calls TriggersTact, and a script with a match
      branch of its own (sandbox's #ifdef PVP) gets the call after that branch's PvpTact() ("<editor pvp triggers>"). A
      script the editor does not write (no editor blocks, the author's own) gets no triggers, and the save says so
      (MsgTriggersOwnScript). Two labels on one spot (a rail and its bush) stand one under the other. An older game
      (v0.2.15-beta.4 and before) does not play a map with triggers: its script does not compile there (TriggerFire
      181 is no function it knows) - its editor opens the map without the script and says so, its CUSTOM MAPS page
      refuses the map with the reason. Help page 57. `trigger_mark.cpp`, `editor_edit.cpp` (trigger_rows,
      draw_trigger_labels), `editor_mission.cpp` (triggers_block, pvp_runner), `frame_limit.cpp`, `restart.cpp`.
  481. Editor: a trigger as a condition - the runner's MissionIf has code 13, "trigger n has happened" (IF_TRIGGER), in
      lines only a map with triggers gets, so an arrival can wait for a crate taken or a region entered (`if=13 n=<t>`
      in a test file; the arrivals' and factories' panels do not offer it yet). The rest of the plan's item - chosen
      units firing at fixed points when a crate is taken - waits for the units' fire at a point; its STARTS row is
      to take WHEN TRIGGER n through this condition. `editor_mission.cpp` (ARRIVALS_RUNNER, arrivals_runner,
      mission_conditions), `editor_mission.h`, `editor_factory.cpp`.
  482. Editor: the Menu, Help and every software picture of the editor's overlay that is the same as in the frame
      before are no longer drawn again (issue #9: "FPS drops from 70 to 22 upon opening ESC menu"). Only in a window
      for now: the issue's reporter plays in full screen (2560 x 1440), where it is off, so for him and every player
      in full screen nothing changes yet. Fix 61 drew each of them twice into memory of ours every frame and read the
      two passes for what was drawn - the panels' big pictures (466, 484) made that 6-10 ms a frame at 1024 x 768 and 14-16 at 1920 x 1080 on a laptop. A run of them put on the
      picture at once is now kept with its calls - every input the drawing reads - and when the next frame's run makes
      the same calls, the kept pixels, mask and depths go up through the same Blts. The run is drawn against a depth of
      our own and its pixels are checked against the scene's depth, so what is kept never depends on the scene behind.
      On by default in a window. In full screen the overlay is drawn as before; the cache is switched on there only
      by the test switch `LOCOFIX_TEST_OVERLAY_CACHE=full` (or `full-check`) in test mode - there is no player's
      setting. Off by default in full screen: one close hang was seen once in 18 runs and not explained (Alt+Tab there
      not proven either). Measured in the test rig's box alone, bigtrack at 1920 x 1080 full screen (the test switch),
      the editor's interface twice, 5 runs each: without it 33.6 fps on the map, 26.3 in the Menu, 22.5 in Help; with
      it 62.2, 55.0 and 44.4; at the normal size (3 runs each) 38.9 / 39.1 / 43.3 without, 61.6 / 70.2 / 61.2 with (in
      the Menu at twice the bar, minimap and rows 18.2 / 13.7 / 10.7 ms a frame before, 0.8 / 0.9 / 0.1 after; the
      map's figures include the first seconds after loading - the runs' steps began 3 s after it, not 11). It
      holds at most 5.3 MB at the normal size, 17.8 MB at twice. A run behind the scene's depth, thought not to
      happen, was seen (the editor's bar in sandbox, the scene 3 steps in front at its left - editor-ui.md "The depth
      buffer"): it is drawn again against the real depth and not kept, four draws a picture that frame. Checked:
      screenshots with it against two runs without it on the laptop (Intel Iris Xe) and in the box (RTX 4070 Ti SUPER), LocoFixDraw and dgVoodoo, the clock held and moving - what differs is
      only what has a clock of its own (the Menu's lamps, the text cursor, the hint under a moving cursor, lamps and
      flags on the map); the check mode (`LOCOFIX_TEST_OVERLAY_CACHE=check`: every hit drawn again and compared) 0
      differed in 25 000 - 45 000 hits a run; the random numbers of a level run from the editor and back the same with
      it and without. A fault found on the way and fixed: a flush gave the engine its back buffer before drawing the
      batch's waiting pictures, so the minimap's points after its frame went into our pass and up later, under the
      rail points (editor-ui.md). Not checked: what a picture that cannot be kept does besides its pixels when such a
      run is drawn again (a link object's stand-in made and freed twice more) - not settled; fix 61 already drew those
      pictures twice. How often a game meets a run behind the depth is not counted.
      `overlay_cache.cpp`, `soft_overlay.cpp`, `editor_edit.cpp` (soft::draw, soft::flush); editor-ui.md "The overlay's
      pixels kept from frame to frame".
  484. Editor: a car placed, or dragged alone, to a dead end stands as near the rail's end as the cursor takes it, its
      outer end at most at the rail's drawn end. Before, it stood with its end on the last rail point, 12-21 px short of the drawn
      end, and aimed a little inside it stood nearer, the stone past the rail's end. A car the engine stood folded (R
      before placing at a level track's west end: across its track, a map maker's picture) is no longer left so: at a
      dead end it goes to the end place, elsewhere it is not placed. A coupling or drag that leaves a car at most half a
      link past the last point is laid instead of refused. Maps saved before load as they were. A train of several
      placed, dragged, pasted onto the track or turned at a dead end goes out to the drawn end too, the car at the end
      last in the chain and the others coupled at their spacing (before: its end on the last point, a train dragged
      by its end car to the end refused as "too short", one laid past the end on a diagonal left 3 px over it); a
      train too long for the track is refused as before. A block moved, turned or mirrored with its rails keeps a car's
      end out at the drawn end. `editor_edit.cpp` (end_place, put_at_end, settle_at_end, keep_on_spot, place_car,
      move_train, commit_cars, put_car_ends, lay_problem); `docs/dev/editor-ground.md` ("At a dead end").
  485. Editor: twelve objects that are different things under one VID are an entry each in the palette, with their own
      picture and name (a map maker's report, 2026-12-21, and the maintainer's marks on the question sheet,
      2026-12-22): the fence 626 (white wall / white picket fence), the platform stairs 818 (ramp / stairs), the tall
      building 816 (building / golden spire), 808 (glass dome / round building), the mine annex 168 (annex / crane
      tower), the oil tank 885 (standing / lying), the oil pipes 632 (arch / zigzag), the blue bush 121 (round /
      square), the road posts 871 (short, obelisk, golden, white), the signs 887 (gear, red cross, tools, dollar), the
      lava stream 801 (mound / pool) and the small mushroom 921 (five colours). Before, each was one entry and R / E,
      TURN: RANDOM, a scatter or a block's turn went through all its looks, so a wall became a picket fence. Now
      they keep the kind: R / E and the panel's TURN step through its looks, TURN: RANDOM and a scatter draw one of
      them, a block's quarter turn is a quarter of the kind's looks (a kind whose looks do not split in quarters keeps
      its look, a kind of one look keeps it everywhere), a mirror stays in the kind; the mine annex's two empty looks
      (16, 17 - the only empty looks of a drawn object in the palette) are in no kind and nothing turns an object to
      them (one a map has there stays, and selecting it says it is an empty look); the strip, its tip, the status line
      and the object's panel name the kind. Nothing changes in a map: the object is the VID with its direction as
      ever, so old maps and the missions load and save the same objects. `game/editor/palette.tsv` (a `looks` column),
      `tools/patch_data.py` (palette_looks, the kinds' icons), `editor_kinds.h`, `editor_panel.cpp`,
      `editor_edit.cpp` (kind_turn_step, kind_random, turned_look, mirrored_look, unused_look); the names in the six
      packs. Checked in the test rig: every kind placed and turned through its looks with R (only its own), a block of
      both kinds of 626 and 818 turned four times right (back as it was, kinds kept) and mirrored twice, TURN: RANDOM
      and a scatter of six kinds (all of the kind picked), save, load and Run the level and back the same; the
      missions l04, l08, l09, l13, l14 and l15 (all twelve VIDs among them) opened and saved with every object as it
      was; objects without kinds turned and mirrored as before (the same map as the build before). A mirror of 818
      twice need not give back the same look of its kind: where the VID's own mirror image of a look is of the other
      kind, the kind's angle is mirrored instead.
  486. The screenshot (Shift+F9) no longer ends the game in a 1680 x 1050 window (found in the test rig; BUGS.md
      F71, the original's). A 24-bit picture's pixel is read and written as a 4-byte word, and the last one reached a
      byte past the pixel buffer; at 1680 x 1050 the buffer ends exactly at the end of its pages, so that byte was not
      there. Every picture's buffer now has 3 bytes more (`picture_buffer.cpp`, the `crt_new` of `PictureImpl_SetSize`);
      its size, its pixels and the file are as before. In the test rig, mission 1, the menu command: before, at
      1680 x 1050 the game ended at 16 bit, at 32 bit and with the interface twice (`reading 1868F000` from the last
      pixel's word at `1868EFFD`); 1024 x 768, 1280 x 1024 and 1920 x 1080 wrote their files. After, every one of those
      writes `Screens\<date> <time>.tga` whole (`width * height * 3 + 18` bytes, 5292018 at 1680 x 1050). The
      launcher's other sizes never met it (`width * height * 3 + 32` a whole number of pages only at 1680 x 1050); a
      window of another size could. Nothing of the simulation reads a picture's buffer: a network match is as before.
  487. A map's script with a bad colour line no longer ends the editor. The editor read the numbers of its scripts'
      colour lines (`SetVidData(<kind>, VID_GAMMA[+<army>], <value>)`) and `#define GAMMA1-4` lines with a regex and
      std::stoi / stoul: a kind's number or a value too big for its type (`SetVidData(99999999999, ...)`,
      `#define GAMMA2 0x123456789A`) threw an exception nobody caught, and the game ended as the map opened. Junk took
      part of a number silently (`#define GAMMA2 0x00zz` read as 0), and a kind this game does not have was written
      again at every save. Both readers - the editor's and the level-load one of 461 - now take their calls from one
      reader written by hand: every number is checked against its type, no regex runs over a line of thousands of
      characters, and a bad line is left out with one line in `LocoFix.log` naming the script, the line's number and
      why; the rest of the map loads, and the next save writes only the good lines (a GAMMA define is a setting the
      editor writes back as it was read: its text stays, the editor's light shows daynight.lgc's own value for it).
      Good lines read as before: a map with colours saved before loads to the same colours and saves to the same
      bytes. Also read now: a mod's kind written while its mod was not in use (`-1/*folder:name*/`), which the
      editor's own next save had dropped. `editor_vid_colour.cpp` (colour_calls, light_define), editor-ground.md
      "The colour of a kind".
  488. What the originals place in water does not drown on an editor map, and no mine drowns. The 20 missions' maps
      were read for every unit with hit points over a water tile or under its mission's `WATER_Z`: the underwater
      dragon 250 and the fish 418 (l09, l11, l15, l17 - already spared), the fly nest 265 (452), and on l06's swamp
      Charybdis's eye 256, mortars 258 and cannons 260 and the detonator 87 - l06 defines no `WATER_Z`, so they had
      never met the rule, and an editor map's water drowned them (a Charybdis 64 under at once). They are now in
      `WATER_Z_ARRAY` beside the mine 86. Every mine is spared besides, a mod's too (a type that takes 86's script
      events): a mine is buried, under the ground and not under the water (the maintainer, 2026-12-22) - the script
      asks the new `IsMine(unit)` (extern 67, `water_depth.cpp`, the editor's own `is_mine`). Before, l15 spared the
      mine in its own flood and no other mission with `WATER_Z` has a rail under it but l11's eight at the map's
      corners, off the play area, so no mission mine ever drowned. The list chosen over a type's class: the creatures,
      the nest and Charybdis's parts are B_Creature / B_Unit like a fort's guns, which must keep drowning, and the
      engine has no "lives in water" flag. Trains, robots, buildings, depots and repair points drown as before. One
      list (`water_spared.h`) for the editor's preview of the rising water, which read a second hand-written
      condition; `tools/test_water_spared.py` (CI) checks the game's and the en / pl packs' `WATER_Z_ARRAY` against
      it (cs, de, hu and ru carry no `constants.lgc` of their own; the game's patch applies to each of the eight editions' file, `editions.py check`). Checked in the test rig: an
      editor map with plain water and the same map with rising water, two Charybdis (in shallow water and 64-75 under),
      mines (86 and a test mod's), detonators and nests - before, all of them drowned (the deep ones at once), after,
      none loses a hit point to the water, in English and Polish; the locomotive in the shallow lake still loses its 3
      at a time; mission 6 the same on both builds over 190 s; the 20 missions pass. `constants.lgc.patch` (game,
      lang/en, lang/pl), `gametact.lgc.patch`, `export.lgc.patch`, `water_depth.cpp`, `water_spared.h`, `editor_edit.cpp`.
  489. Editor: Mission settings' PLAYER page has START VIEW - where the player's view opens when the map is played
      (GitHub issue #26 point 7). AS SAVED keeps the old way; HERE takes the middle of the editor's view, the point's
      numbers move the view back there, and while the window is open a dashed frame shows that first view on the map
      and the minimap. The map's script gets `START_VIEW_X` / `START_VIEW_Y` and a `SetPosition` in main()'s editor
      block, so Run the level, Play, the menu and RESTART MISSION start there; a map's own SetPosition after it still
      wins. In a match both players start at the same point (a map with a base for each side keeps AS SAVED and
      places each player in its script). Texts in the six packs, help page 58, the guides. `editor_mission.cpp`,
      `editor_mission_panel.cpp`, `editor_edit.cpp`; editor-mission.md "Where the view starts".
  490. Editor: the Select tool's row has RANGES: OFF / SELECTED / ALL - two rings round the selected (or every) armed
      unit and building: how far it fires (battleRange, the ring of dots) and how far it looks for a target
      (detectRange, the sparse ring), in the army's colour, a mod's weapon with its own numbers (GitHub issue #26
      point 1). Only shown, never saved. Texts in the six packs, help page 59, the guides. `editor_edit.cpp`;
      editor-objects.md "The weapons' ranges".
  491. Editor: what a click would take is drawn lighter under the cursor before the click (GitHub issue #13) - the
      Select tool's pick, on the selected one's spot the next one there, what the Delete tool would delete, and the
      target a train's or an arrival's TARGET pick would take, with their guns, pieces and turrets. The object keeps its army's and its kind's colours (KIND'S COLOUR), only brighter;
      drawn for the frame only, never saved, not in the history, none in a running level. Help page 65, the guides.
      `editor_edit.cpp`; editor-objects.md "What a click would take, lit".
  492. Editor: nine favourite objects of the palette (GitHub issue #9). Alt+1 ... Alt+9 picks favourite 1 ... 9 from
      any tool, as a click in the palette; a right click on an object of the palette puts it in the first empty place
      or takes it out, Alt+Shift+digit puts the object under the mouse (else the one placed now) in that place.
      FAVOURITES at the top of the All objects and Vehicles lists shows the nine places with their digits, and so does
      the strip above the bar while it is chosen ([ and ] step over its empty and greyed places); a favourite's digit
      is on its icon in every group. The keys wait - nothing picked or filled - while a text is typed (a number input,
      the Help's search, Mission settings' lines and search), a stroke or drag is held or a point is being picked. They
      are kept for the game folder in `editor_favourites.txt` in its root - an update and Setup over an install leave
      it, Uninstall keeps it with the player's files (`PLAYER_FILES`) -, a mod's object by its mod's name for it,
      greyed while the mod is not in use and kept in the file. Texts in the six packs, help page 66, the guides.
      `editor_panel.cpp`, `editor_edit.cpp`, `editor_rows.cpp`, `editor_mission_panel.cpp`, `build.py`;
      editor-ground.md "The palette's favourites".
  493. Editor: a train's route (GitHub issue #13, "an exact planned route for a train"). On a map that runs arrivals a
      train with DRIVE TO or PATROL has a row ROUTE: DIRECT (the engine finds the way, as before) or VIA n way points -
      + POINTS... and clicks on the track, in order, at most 8 (Esc, the right button or the order's own point ends the
      pick and gives the train's panel back), REMOVE LAST, CLEAR. The train drives through them in order, then to its
      point; a patrol back the same way and so on. The map shows the selected train's route as a dotted line through its numbered points; the row's tip
      names the first leg that cannot be driven (`reachable` per leg, a one-way line in the way or no track). In play the
      runner gives the next leg at every call of `ArrivalsTact` as soon as the engine has ended the leg's move near its
      point - a new move to a moving train keeps its speed (measured in the rig: 64 px/s through a point, against 12 px/s
      for a leg given a second late), so a point counts as passed with the train's front about 70 px short of it (a
      point that takes it through a switch goes a car's length past the switch); a patrol turns at its ends once it
      stands there -; a train that gets no nearer to a point for 30 s (the closest it has been not bettered by 16 px)
      goes on to the next (`ORDER n route: ... not reached`), one standing with the engine's move ended gets the move
      again every 5 s, and waiting - speed 0 with the move still on: a red light, a train ahead - does not count, so a
      held train never skips its point (the rig: on a track island a train shuttled short of the point for 70 s and
      more under the first rule, 30 s standing). Check the track lists every route that cannot be driven or whose point
      is no longer on the track (its rail deleted: more than 4 px from a rail point), the first in its notice, and the
      row's tip names such a point first. A block moved, turned or mirrored in place takes the route's points along with
      their rails, as the order's own point (`change_selection`). An enemy's patrol with a route is the runner's (RETURNS by
      default; saved as -3 with chase 2 and read back as the AI's RETURNS, so CLEAR gives back the AI's patrol), not its
      AI's; AT AN ENEMY's RETURNS and CHASES come back to the leg they left. Only a map with a route
      gets the new columns (`WAYS`, `way_x/y/z[]`, `order_way[]`, `order_ways[]`, `order_leg/dir/still/best[]`) and the
      runner's WAY lines; every other map saves the script it saved before. A copied train does not take its route
      along (its points are the copied place's; the editor has no cut - Ctrl+X is no command -, so a paste is always
      of a copy; a block moved, turned or mirrored keeps them). A click off the track while picking says the route's
      own line (`MsgRouteTrack`). Check the track's route reaches the screen in each outcome (alone: its
      box; with the car to bring's exit closed: the status line; with places to look at: the start message). A map
      with a route saved in an older editor (v0.2.15-beta.4) loses the route, the train drives straight and the script
      compiles; the row's tip says so. `WAYS` is the editor's own define, so a second save does not write it twice.
      Help page 60. `editor_mission.cpp` (WayStart, WaysTact, WayCheck; read_orders, the test file's `via=`),
      `editor_edit.cpp` (route_row, route_click, route_problem), `editor_mission.h` (WayPoint); editor-mission.md
      "A train's route and plan - the design".
  494. Editor: a train's plan (GitHub issue #13: "an exact planned route ... a plan of several steps").
      A train's order may be the first of up to 10 steps, each DRIVE TO (with its own route), PATROL, ATTACK, GUARD,
      AREA, TARGET or WAIT n s (FIRES AT A POINT is read and written as a step, not yet offered), with NEXT AFTER n s
      for the lasting kinds, and AT THE END: KEEP THE LAST (the last step goes on), STOP (the train stands, out of the
      AI's slot) or REPEAT FROM STEP 1. The runner (StepCopy, StepTact) gives each step as an order of its own kind,
      checked once a second: a drive ends by the route's rules of 493 (its point reached, or given up after 30 s
      without 16 px nearer; waiting at a red light does not count), a target when it is gone, a fire at a point after
      its salvos, WAIT after its time, any step after its NEXT AFTER; the train's command is taken back and its AI
      slot freed between steps, and the next step is given at once. An enemy's ATTACK / GUARD step is its AI's task,
      and its PATROL with RETURNS when that is step 1 without a route (taken back into an AI slot; a step with no free
      slot tries again every second), its drives and its later PATROL steps the runner's. The player's own order drops
      the whole plan, as it drops an order today. A train rebuilt when lost starts its plan at step 1 without STARTS
      AFTER. The rig (p499, laptops and the box): route drive - guard 20 s - wait 10 s - drive - STOP done at 45 s;
      REPEAT four rounds in 120 s; KEEP THE LAST's patrol to the end; the enemy's AI post 20 s - drive - AI attack,
      and REPEAT of post and drive; area 15 s - hunt 20 s - drive; a train destroyed at 30 s rebuilt at 175 s and its
      plan from step 1 to its STOP at 257 s; a match with both armies' plans, player 0 giving orders: its plan
      dropped, the enemy's steps at the same seconds on both machines, logs identical. Only a map with a plan of two
      steps or more gets the plan's columns (`STEPS`, `step_task/to_x/to_y/
      to_z/tvid/radius/chase/type/for/if/if_n/way/ways[]`, `order_step/steps/end/cur/since[]`) and the runner's PLAN
      lines (with the WAY lines, a plan's drives being route legs); every other map saves the script it saved before
      (byte for byte against the stage in the rig). 50 trains of 4 steps: the same bytecode (the columns are data),
      the script's stack 9,693 entries against 4,451, its text 127 KB. A map with a plan saved in an older editor
      (v0.2.15-beta.4) keeps every order's first step and loses the rest and the routes; read back here it is a map of
      one step a train. The published game (v0.2.15-beta.4) plays the plan whole (the plan is script; its only
      function of LocoFix, `PlayerOrder`, is older; the map's `ArmyVidBase` calls stand under `#ifdef ARMY_VID_BASE`):
      in the rig a map with a plan of three steps saved here ran its steps in v0.2.15-beta.4 at the same seconds as
      here (6, 27 s), its `logs\error.log` the same five `!!!ERROR` lines (the map's RES / VID / sprite lines, SPRITE
      -1 twice) as the same map saved with step 1 only. `STEPS` is the editor's own define: an author's own `#define
      STEPS` inside the editor's settings block is taken as the editor's and goes at the next save, as `WAYS` does
      since 493. The editor reads a plan back held as 611 holds a route (`map_columns::ways`): its rows only inside
      `step_task[]`, at most 10, an `order_step` past it or below 1 is no plan, `step_for` below 0 reads 0, an
      `order_end` of none of the three ends reads KEEP THE LAST. In the rig on the box, a plan map with `order_step` /
      `order_steps` 2147483647 ended the game as it opened before this (C0000005) and one with `order_step`
      -2147483648 read a plan from before the array; now both open with no plan and play, and the map unchanged plays
      its steps at the same seconds. The test file has `step:` and `plan_end:` lines and `next=`. The panel (help page
      61): the train's panel shows one step at a time - PLAN: < STEP n / m > + STEP REMOVE (a new step is a WAIT of 10
      s; ORDERS / FIGHTS give it its kind; ORDERS has WAIT from step 2 on and NONE only on step 1, FIGHTS has AT A
      POINT and its point rows only on step 1, and STARTS is only on step 1); ORDERS, FIGHTS, ROUTE and TARGET set the
      shown step; WAIT: n S and NEXT AFTER: WHEN DONE / NEVER - AFTER n S + (a plain click 10 s, Shift 1 s, a click on
      the number types it - the context rows' number field of 479; both hold 1 s to a day, a time row's
      `ROW_SECONDS_MAX` of 589, 86400 s: + stops there (`step_capped`), a bigger number typed is taken as 86400 with
      "the most this row holds", a bigger one read from a map stays until - or a typed one lowers it); AT THE END:
      KEEP THE LAST / STOP / REPEAT FROM STEP 1. A kind changed into WAIT keeps the step's time as the wait (10 s if
      it had none); WAIT changed into another kind gives back WHEN DONE / NEVER; other changes keep NEXT AFTER. Step 1
      cannot be removed while step 2 is a WAIT; when the last step after it is removed the plan goes whole (its NEXT
      AFTER and AT THE END with it, not kept for the next + STEP). The map shows the other steps' points as "step n"
      and a later step's route from the point of the step before it that drives to one; the ROUTE row's tip and Check
      the track check a later step's route from that same point (Check the track names the step: "step n: ..."). A
      block moved, turned or mirrored with its rails takes every step with it by the step's own kind, as the order's:
      a drive's, a patrol's and a guard's point with its route, an area's middle, a target's object; undo brings them
      back. An enemy's later PATROL step (written as the runner's RETURNS, chase 2, as the order's is) is read back as
      its RETURNS again, as the order's is: its AT AN ENEMY row shows no distance after a reload, as before the save.
      A copied train gets step 1 only. The step shown is kept for one train and forgotten when that train is deleted,
      an undo / redo takes it away or a level is loaded (any other train shows step 1). The rig (p494f, 1024x768): a
      plan of three steps clicked in the panel, saved, loaded and played - its saved script byte for byte the same as
      the test file's plan and its steps at the same seconds (1, 6, 27 s; the second round 38-39 s, as two runs of the
      same file differ there); the panel fits in English, Polish, German, Russian and Hungarian; mirror and undo of
      the steps' points; 99999 typed into WAIT taken as 86400; a train shown at step 3 deleted, a car placed in its
      place and given a plan of three: its panel at STEP 1. On the box, before / after this entry's last changes: an
      AREA order with step 2 a DRIVE TO through two way points and step 3 a GUARD, the block moved 100 px up and
      mirrored - before, the area's middle moved and the steps' points and way points stayed; now all follow (798 ->
      1117, 1011 <-> 904, 1286 -> 1186, 1299 -> 1199), two undos give the script before byte for byte; an enemy's
      guard then PATROL with a route: before, its AT AN ENEMY row had a distance after save + load that it had not
      before; now none, and the second save is the first byte for byte; step 2 a TARGET of nothing there: "no VID 20
      at 1500,900" and step 3 at the next second. On the merged build (51169c96): the plan made by hand, saved,
      loaded, played (1, 19, 40 s, stop at 51 s); the match on a plan map, player 0 giving orders: its plan dropped at
      1 s, the enemy's steps at 1, 21, 30 s on both machines, the ORDER lines and the hashes the same, three
      `!!!ERROR` lines each, the same. Not checked: a later step's route that can be driven from the step before it
      and not from where the train stands (no such track on the test map: the tip and Check the track then name no
      problem, in the code only); a Shift seen held once in the rig (a plain + gave 1 s) - not seen again, its cause
      not proven; a TARGET step whose object is destroyed (in the run the train attacked VID 20 for 60 s and did not
      destroy it); drag, copy, mirror / undo and the deleted train's shown step not repeated on the merged tip (mirror
      / undo and the move are in the box run above); a plan's map as a match on the published v0.2.15-beta.4; page 61
      and the plan's strings are English in cs, de, hu and ru until the translations' round. `editor_mission.cpp`
      (StepCopy, StepTact, plans_on, read_orders), `editor_mission.h` (PlanStep, Plan, TASK_WAIT), `editor_edit.cpp`
      (the plan carried with the order: undo, block moves, step_start, route_problem); editor-mission.md "A train's
      route and plan - the design".
  495. Editor: the street lamps look in every time of day as they will in play - at night lit, with their light, where
      the editor showed them unlit (`daynight.lgc` swaps the lamp 157 for the lit 158, and every 151 for one of them, by
      the light's strength; the held level runs no script). One table, read from the scripts' own
      `if (GetGammaIntensive(GetGamma()) op N) ReplaceUnit(a, b) else ...` - the game's, the map's, the mods' - says which
      kind looks like which at which light; the editor draws an object in its look for that draw alone, tested at every
      frame from the light shown, so the lamps on the map follow at once whatever changes the time (the plate, Mission
      settings, a load, undo). The object stays its own kind in the map, a save, the history, Run the level's copy and
      every panel; a look's light (583) is drawn with the lights' layer; the placing preview shows the look. A pair whose
      kinds the editor cannot read is left as it stands and named in the log. Over the missions, the shipped maps and the
      example mods only the lamps swap so. `light_looks.cpp` (new), `editor_vid_colour.cpp` (kind_light_value),
      `editor_edit.cpp` (the preview, edit_draw_links), `editor.cpp`; editor-ground.md "The time of day's looks",
      MODDING.md "Seen in the editor", GUIDE.md.
  496. The exe may be made large-address-aware (4 GB of address space on 64-bit Windows instead of 2 GB; a player's
      editor ended at 1988 of 2048 MB): `patch_exe.py` sets IMAGE_FILE_LARGE_ADDRESS_AWARE of `Locoland.exe` when
      `LARGE_ADDRESS` is on - ON for players from the test version after v0.2.15-beta.4 (the maintainer, 2026-12-22;
      off up to beta.4: an update sets it in the installed exe, never in the Steam copy); `build.py --large-address on|off`
      for a build. A network match hashes the exe with that bit taken as clear, so a game with the flag meets one
      without it, and an exe without it hashes as before. The audit (docs/dev/large-address.md, `tools/large_address`)
      found one place where an address above 2 GB changed what the game does: TrainsTact took a train's target below
      5 for a mine's number, and the script compares signed, so an object there passed and its write went outside
      the script's values (`script_bounds.cpp` puts such a write on the script's first value). The test is `> -1 &&
      < 5`, as the line above it: every value below 2 GB gives what it gave before. `trainstact.lgc.patch`,
      `patch_exe.py`, `build.py`, `mp.cpp` (exe_hash).
  497. Every level starts its game clock at zero. A level loaded while the game was paused - RESTART MISSION, ABORT GAME
      and the main menu after it, the end screen after a win or a loss, a mission started from the menu after one - went
      on from the time the level before was paused at: Level_Load sets the game time to 10 ms but keeps the pause, and
      the new level's first Pause(0) (initdefault.lgc InitDefault, World_Resume) put the pause's old time back. The
      clock Run the level shows beside the FPS counter went on from the run before, and a script's own GetTime()
      (a map's "GetTime() < 20000" at its start) saw the old time. Times taken from time_game_total - the missions'
      timers, STARTS AFTER, the end screen's time and score - were right before and are the same now. `frame_limit.cpp`
      `pause_time_from_level_start` (the pause's time is set to the level's start before every load).
  498. Editor: a train's order FIRES AT A POINT (a map that runs arrivals; the panel's FIGHTS: AT A POINT..., then a
      click on any ground). Its guns fire at the point when the order starts, again every n s (SALVOS), k times or
      without end (TIMES); OUT OF RANGE: DRIVES INTO RANGE (the locomotive gets the order, as the player's forced
      attack) or STAYS (each gun gets it). The map shows the point, and a ring of the guns' longest range when none
      reaches it; help page 62. Built on the orders' runner (`order_task` -10 / -11, `OrderSalvo`, `OrderShoot`) with
      the columns every order has, so a map without the order keeps its orders' lines as they were.
      `editor_edit.cpp` (point_rows, point_reach), `editor_mission.cpp`; `editor-mission.md` "Fires at a point".
  499. A train of the map with an editor's order obeys its player: an order the player gives it in play (in a match,
      either player's own train) ends the editor's order for good, as it ends an arrival's fight since change 344
      (`PlayerOrder`, function 180). Before, the runner gave its own commands again and took the train back from the
      player: a GUARD drove back to its point and attacked whoever came near it, AREA and ATTACK went back to their
      place or took the next hostile train, a patrol that RETURNS or CHASES drove back to its route - and any order
      that had not begun yet (STARTS AFTER, a train waiting at a line's end) began over the player's order. A DRIVE TO,
      a patrol that keeps its route and a TARGET give their command once and were already left to the player once given.
      The AI's slot of an enemy's order is freed, the player's command is not touched. A map gets it when it is saved
      again in the editor. `editor_mission.cpp` (OrderPlayer, MissionFree), `player_orders.cpp`.
  500. View walls: a map's script may draw lines that units do not see across (GitHub issue #14 point 2, a map maker's
      request; editor-mission.md "View walls"). `#define VIEW_WALL<n> "x,y;x,y;..."` (map pixels) in the script: a
      unit on one side does not choose, fire at or drive to fire at a unit on the other - the engine's target search
      (`Object_CanSee`, 0x44b4a0, the original's own empty test), the shot (`Object_UpdateAttack`: such a goal is out
      of range, so an order or a script's ACT_ATTACK does not fire through either), a train's range and its route to
      shooting distance (it drives to where it sees its goal: when the rail point nearest to its goal does not see it,
      the route's goal point is the nearest one that sees it from the whole train's length and lies within the
      attacking car's reach, `RailMap_BeginSearch` 0x435180; with no such point the attack is dropped and the train
      stops where it is, `Engine_SetTrainCommand` as for a goal with no route - it no longer swings to and fro), a neutral's armed
      bystanders' grudge. In plain words: a train sent at a target behind a wall drives to where it sees and reaches it,
      or, when no track gives it such a place, drops the order and stands; a target walled in on every side (case F) is
      no longer driven up to and stood beside without a shot - the order is dropped at once. A target on the rails is
      always seen from the track under it, so a train attacking a train never drops it this way. Chasing a target
      that moves loses the order when the target goes where no track lets the train see and reach it; it is not taken
      up again when the target comes back into sight. A script that orders a standing train again (the AI's
      TrainsTact: COM_NONE, ACT_ATTACK again) does so every tick while the goal stays out of reach: the train stands,
      each order costs a kept answer, not a scan. A mod's car whose guns are nextGun or freeShots guns counts their reach
too. The kept answers go when a script takes a rail point away in play. Not blocked: a shell in flight, an attack on a point, flying units. A map without the lines
      plays exactly as before, and an older version plays a map with them as if they were not there. Test mode:
      `LOCOFIX_VIEW_WALLS=off` / `=log`. The editor's tool **Wall blocking fire / view** (the Region tool's row DRAW: VIEW WALL, help's
      last page): clicks lay a wall's points (Ctrl+G the grid, Shift eight directions), its points are dragged, added on
      the line, deleted, two walls' ends joined, each change one undo step; drawn as a violet curtain and on the
      minimap in the editor only, never in a level, not even one run from the editor; saved in the script's
      `// <editor>` block. `view_walls.cpp`, `view_walls.h`, `editor_edit.cpp`, `editor_mission.cpp`,
      `tools/test_view_walls.py` (CI).
  501. The players' maps get a folder of their own, `maps\custom_maps\` (GitHub issue #26, point 4: a map maker asked
      for it; the design and the maintainer's decisions: docs/dev/maps-folders.md). Stage 2 of it: every new map -
      File > New's first save, Save under a name, Rename, Import, a zip's map - is made there; the maps at the old
      place stay and work as before (nothing is moved yet); the custom maps page, the match's list and the mods a map
      brings list both places, one of a name in both taken from `custom_maps\`. A map's name is its address: its
      files and every path the game keeps, shows, sends and compares stay `maps\<name>\...` (formats.md "Map files",
      "Where a map lies"), so its bytes - and its match hashes - are the same in either place, and an older version
      plays it when the folder is moved back. `maps_place.h` (the rules, `test_maps_place.py`), `maps_place.cpp` (the
      exe's `CreateFileA` and `MoveFileA`, LocoFix's own file calls through its import table), `custom_maps.cpp` (the
      scan, the Recycle Bin), `editor.cpp` (the dialogs open in `custom_maps\`, a chosen path back to the name's),
      `script_safety.cpp` (`PlayMusicFile` / `PlayMovie`: DirectShow is given the folder's path), `mods_merge.h` and
      `res_tool.py` (`map_folders`; `test_mods` case `map-custom`), `test_rail_rules.py`.
      Stage 3: the move. At the start, and when the custom maps page sees `maps\` change, a player's map lying
      directly in `maps\` is moved into `maps\custom_maps\<name>\`, and a players' campaign at the old place
      (`campaign.ini`) into `maps\custom_story\<campaign>\` - the folder renamed within the disk, no file opened or
      changed, nothing deleted or overwritten (a name the new place has already: both stay); not the game's folders,
      the editor's scratch, a match map without enemies (`pvp_only.txt`), a link, a folder of no map or of two maps
      none its own, a folder written to in the last 3 s, one that cannot be moved (it plays from where it is, the
      next start tries again). A campaign's paths `maps\<campaign>\...` find it in `custom_story\` (`maps_place`).
      `logs\maps-moved.txt` says what moved, and once each, why a folder of the player's stayed (two `.map` none
      named after it, none, ...: so where a map is can be answered from it; it goes into the problem report's zip);
      `custom_maps\_README.txt` and `maps-moved.txt` give the way back (the campaigns': v0.2.15-beta.2 to beta.4 find
      them in `custom_story\`, v0.2.14 and v0.2.15-beta.1 need them moved back into `maps\`). The main menu says it
      once, a line above the version for 12 s of the menu, then fading, and when maps moved a second line: an older
      version finds them only after they are moved back into `maps\`; kept until the menu has shown it (`MapsMoved`,
      `MapsMovedCampaigns`, `MapsMovedOlder`, `MapsMovedList` - the log's path when campaigns moved - of `[Editor]`,
      every pack, their width checked by
      `check_lang.py`; `MapsMovedLast` / `MapsMovedShown` in the registry). Setup's Uninstall question names
      `maps\custom_maps`. `maps_move.cpp`, `maps_place.h` (`what_moves`, the campaigns' set), `menu_version.cpp`,
      `report.cpp`, `installer.py`.
      Stage 1: the editor's help pages leave the root of `maps\` for `maps\editor_help\` (`edithelp.lst` and
      `edithelp<n>.txt`, the same names; every pack's own pages there too, `languages.py` `pack_path`); an update
      removes the old ones at the root (`build.py` `clean_up`, `HELP_PAGE`, as it removed older pages). The list's lines
      and the five pages the windows open (`editor_panel.cpp`, `editor_mission_panel.cpp`), `HelpMissing` in the six
      packs, `check_lang.py`, `translate_kit.py`, TRANSLATING.md, editor-ui.md. `test_help_pages.py` (in CI) fails on a
      page at the old place (a branch made before this one brings it in with no conflict), a line of the list not
      naming `maps\editor_help\`, a page the list does not name, and a pack's page outside `lang/<code>/game/editor/`.
      The players' guides in the game folder: `guides\GUIDE.txt`, `PRZEWODNIK.txt`, `MODDING.txt` - docs/*.md as they
      are (`build.py` `GUIDES`, `release.py`'s payload); GUIDE.md / PRZEWODNIK.md "Where your maps are".
      The maps of the release are one list (`maps_place.h` `release_name`: sandbox, template, ironford), read by
      `game_name` and by `custom_map_release_folder`: the try-out map maps\ironford is never moved, and a player's
      custom_maps\ironford never takes its paths. A file name LocoFix hands to WIC is placed by hand: the editor's map
      picture of a map in custom_maps was not written (80070003), the own icon and the ground textures of a map's own
      mod were not read (`map_picture.cpp`, `mods.cpp`, `editor_ground.cpp`). `test_file_calls.py` (in CI) reads the
      built LocoFix.dll's import table and the sources: a kernel32 import that may take a path and is not hooked, or a
      call that hands a file name to another DLL, fails unless it is on its lists with the reason.
      "Their files are as they were" (maps-moved.txt, custom_maps\_README.txt) is the move's: a folder renamed, nothing
      in it opened. The same start may still rename the files of a map that carries another map's name (a copy of the
      template whose files say template) - the custom maps page's older rule (custom_maps.cpp "carried the name"),
      which renames them after the folder wherever the map lies, not the move.
      Not done: one folder of seven files dropped into `custom_maps\` while the page is shown makes the page again
      four times (Windows says each change apart) - the same list each time.
  504. A player's map named `l00` or `l21` ... `l99` is a custom map like any other (GitHub issue #26, found while
      planning the maps folder - docs/dev/maps-folders.md): any `l` with two digits was taken for one of the game's
      missions, so such a folder copied in by hand was left off the custom maps page without a word and the editor
      refused the name ("the name of a folder of the game"); the editor also took such a map's own ground for a
      mission's (not resized, its painted ground saved as `<name>_painted.vid`, its picture not taken along on a Save
      As). The game's missions are `l01` ... `l20`, one rule (`custom_maps.cpp` `mission_folder` / `mission_path`), used
      by the page's scan, the names' rule, the level guard, the editor's game maps, resizing and saving
      (`editor.cpp`), a package's campaign ground (`editor_exchange.cpp`) and the ground's tools
      (`editor_ground.cpp`). The missions themselves are as before.
  505. Setup's Uninstall that keeps the player's files keeps `maps\pvp.lst` when it holds lines of the player's
      (`installer.py` `players_files`, `shipped_list`; release.md "Uninstalling"). The list is in the install's record,
      and an update merges the player's own lines into ours (`merge_player_list`, changes.md 398: their maps after
      ours, their titles of our maps kept), so the "keep" counted it as ours and removed it with their lines. A list
      that is not byte for byte one of the versions we shipped (`PLAYER_LISTS` "shipped") is the player's now; one
      still ours goes as before, and "remove everything" removes it as before. `test_player_lists.py`: ours, an older
      one of ours and ours with a line of theirs, both answers (before the change the third was removed).
  506. Editor: the ground from pictures and back (GitHub issue #16). The Menu panel's GROUND PICTURES asks IMPORT GROUND
      or EXPORT GROUND, and File > New's ground list has FROM PICTURES. Import: a colour picture (the map's picture's
      size) and a height picture (the map's size, a cell its 8 x 8 px, or the GRID's size, a pixel a cell) become the
      open map's picture and GRID in one step of the history (Ctrl+Z); the objects, rails and regions stay and stand on
      the new ground as after a Ground height stroke, the track's cells keep their level unless TRACK is COVERED, the
      picture is put down under the rails, the waters' model is built again. The colour picture is FROM ABOVE (unlit,
      lit by the slopes as the relief lights) or AS SEEN (the picture as the game shows it); the height picture's grey
      gives the levels by LEVEL 0 AT GREY and GREY A LEVEL (the export's mark, else 8-bit 0 / 1, 16-bit 0 / 164), held
      to 0-400 and counted. The dialog's note says before OK both pictures' sizes and depths, the lowest and highest
      level, the cells held, the track's rule and the step's memory; a picture of another size, a file that is not a
      picture, is cut short (Windows' PNG, JPEG and GIF readers would give its missing rows as nothing) or holds
      floating-point values is refused with the reason, never stretched. Export writes `<name>_ground.png` (AS SEEN or
      FROM ABOVE) and `<name>_height.png` (16-bit grey, 64 a level, with the mark): imported AS SEEN they come back the
      same pixels and the same GRID; when either file is there already the export asks once, both named. A new map FROM
      PICTURES is the colour picture's size (File > New's sizes) with the import done on it as it is held. Without the
      memory for the step (about 17 bytes a pixel, 210 MB on the largest map) the dialog asks to import without undo;
      out of memory at the import's start the GRID goes back and it is said, nothing changed. The saved map is an
      ordinary map. `editor_ground_io.cpp`,
      `editor_ground.cpp` (ground_import, ground_export_colour, PaintPatch::whole), `editor_edit.cpp`
      (edit_import_ground, stroke_objects_follow), `editor_newmap.cpp`, `editor_panel.cpp`, `editor.cpp`; help page 64;
      editor-ground.md "Import and export of the ground"; `tools\test_ground_io.py`; test_game.ps1's `u` and `v` steps.
  507. A new try-out map, made by a script: `tools/tryout_map.py` builds it from its tables (the lines and their
      waypoints, the terrain, the buildings, the trains) into `game/maps.new/ironford/`, kept in the repository as
      made - its ground picture and heights too - with `tools/tryout_map.sha256`, the SHA-256 of every file the
      generator made, which CI's `tools/test_tryout_map.py` checks (and the generator not changed since; with a game
      folder it builds the map again and compares the bytes). The map titled SANDBOX lives
      in the folder `ironford`: the one map whose title is not its folder's name (`custom_maps.cpp` name_title - the
      custom maps page, its briefing's header and the editor's saves say SANDBOX; the editor's open and save dialogs
      and its files say ironford; `maps\sandbox\` stays POLIGON's). On the custom maps page it comes right after
      POLIGON. A map of the release, as POLIGON and the template: an update writes it again, so the editor saves it
      only under a name of its own and it cannot be deleted or renamed (no delete icon on the page) -
      `custom_maps.cpp` custom_map_release_folder, the one list the editor's release_map and the deletes read. Its texts in all six packs (`lang/<code>/game/briefings/ironford/`). 3072 x 2304 px, 510 rails, 34
      independent loops: a ring round the
      valley, a double track with four crossovers, three crossings of the river (the south one double), a pass over a
      ridge with the flat way round and a second, lower crossing, passing loops on every long single line, a turning
      loop by a lake, a yard of parking sidings, wyes, a diamond crossing, a range of neutral guns of each kind with the
      pirates' citadel; the player's, the enemy's and a neutral base, lamps, robots, regions. The enemy sleeps until a
      train of the player's passes its border posts or its watch tower falls; there is no losing unless switched on;
      money 20000; a scripted drive (`TRYOUT_DRIVE_TEST`). `check` walks the network as the engine links it: no bad
      joint, every rail reached from the yard (the push lines' one way). Checked in the test rig: the editor opens it
      with no warning (the picture's depth agrees with its ground at every pixel, Check the track has nothing to
      report), its script compiles, it saves and loads, and it plays. POLIGON is unchanged. docs/dev/tryout-map.md.
  509. Editor: Save under a new name keeps the undo history, the selection, the tool, the view and the zoom (before,
      the move to the new folder loaded the map again and all of it was gone - Ctrl+Z had nothing to undo after the
      save). The move keeps them over its load as Run the level does (`save_moving`, `editor_level_loaded` in
      `editor.cpp`); the history is taken over rather than copied (`edit_keep_history(true)` in `editor_edit.cpp`),
      so it is not held twice, and the log says the address space used and the largest free block when it is kept
      and when it comes back, and the milliseconds the change took. A press, a double click, the wheel or a typed
      character between the load asked and the level changed is not taken (it would act on the level that goes away;
      the log counts them); every release goes through as before, so nothing stays held on the new level; keys pressed
      while the engine loads come after the load, on the moved map. Run the level remembers only the first selected
      object; the move does the same. Checked in the game on l13 (1878 objects): saved as a map of its own, two walls
      placed, one of them selected, the map saved under a new name, Del sent 0.05 s after that save - "the move - 1878 objects and 2 steps of
      the history kept (taken over), address space used 856 MB, the largest free block 963 MB", "back from the move -
      2 steps of the history ... 1876 by place (27 ms), address space used 855 MB, the largest free block 963 MB";
      the Del deleted the selected wall on the moved map, Ctrl+Z twice took back the Del and the second wall, Ctrl+Y
      put the wall back, the title bar "undo 2, redo 1 - not saved - zoom 125 %". On the merged base (82e0c459) the
      same steps: "the moved map held 2765 ms after its load was asked", 2 steps kept and back, address space 856 /
      855 MB, the largest free block 949 MB at both ends; the build before (b8f69e20) with the same steps: "nothing to
      undo" twice, "nothing to redo", the Del deleted nothing (the selection gone), the title bar "undo 0, redo 0", the
      zoom back to the editor's own. Not checked: memory with a large history, several selected objects - only the
      first comes back. The gap the input guard covers (between the load asked and the engine's next frame) is not hit
      by any run; the guard is shown by its code.
  510. Water is water: on an editor map a unit drowns in a 750 region's light water as in tiles (the maintainer,
      2026-12-22). A 750 - the light water's picture over a rectangle: l01, l05, cliffwood, SHEN-KA-DOO, the sheets the
      palette placed until 2026-12-17, and one copied today (Ctrl+C / V / D, the water panel's COPY) - had no tiles, so
      `GetUnitWaterZ` saw no water there and `map_water_z` no level: a map whose only water was a 750 got no `WATER_Z`
      and nothing drowned, and on a map with tiles too a unit in the 750 was safe. Now `GetUnitWaterZ` reads the 750s
      with the tiles - the rectangle on the map (x, y, half its width and height round it, as `World_FindRegionAt` and
      the editor's water model take it; its picture, tiled in whole 128 px tiles from the corner, may show up to a tile
      past it) at its own level, the higher surface where both lie - and `map_water_z` takes its level. Nothing changes
      where no `WATER_Z` is defined: the missions with a 750 (l01, l05) define none; a shipped or older map keeps what
      it did until it is saved again in the editor (cliffwood and SHEN-KA-DOO are not re-saved; SHEN-KA-DOO keeps its
      own whole-map rule, no marker). What a map maker sees: F on a map with still water and no rising water (until now
      "the map has no rising water") marks in red every unit the water will drown - below the water over its own place,
      tiles or 750, not spared - and counts them in the status line, before the map is saved; the save's log line counts
      them too. Checked in the test rig: a map with only a 750 pond at 84 saved by the new editor gets `WATER_Z 84`
      and the marker (by the build before: no `WATER_Z`); the locomotive standing in the pond kept 187 hp on the
      build before and loses 3 hp a tick after, the same as in a tile lake at 84; a 750 at 90 over a tile lake at 84:
      3 a tick before (the tiles), 5 after (the higher surface); the nest and the mine in a 750 lose nothing; the same
      map with rising water over the 750 the same on both builds; F marked the 3 units in the pond, not the nest;
      missions 1 and 5 frame for frame the same on both builds (the logic's hash of every frame, 16 ms steps, seed 7,
      about 3 minutes); cliffwood in a two-game match the same world hash for all 8339 common steps (133 s) on both
      builds, no desync; the 20 missions pass. `water_depth.cpp`, `editor_edit.cpp` (`map_water_z`, `each_drowning`,
      the preview), `editor_mission.cpp`, `water_spared.h`, `export.lgc.patch` (a comment), the packs' strings. Help
      page 35 (`edithelp35.txt`, all six languages) says what F shows without rising water. Known limit: a 750's
      picture can show up to one 128 px tile past its rectangle, and a unit in that strip does not drown.
  512. Editor: on a map smaller than the window the view no longer scrolls while the cursor rests beside the map -
      on the black there or on what stands in it: the plates of the time of day and the music at the top right, the
      status lines, the bar's ends. With the map drawn into the window (a zoom's view, and a small map at any zoom) all
      the black lies past the logical screen's edge, where the engine's World_UpdateScroll scrolls; resting the cursor
      on EVENING ran the map to its far side (seen while looking into issue 454). There the editor now scrolls only at
      the window's own edge (5 px, as the engine's), over the bar along the bottom too. A map larger than the window,
      the arrows, the middle button's drag and play are as they were. `editor_edit.cpp` (edit_border_scroll_off),
      `mouse_pan.cpp` (the scroll's hook: the border's bit off for that frame). Checked in the test rig with the cursor
      resting and the camera read: l01 in 1920 x 1080, on EVENING and on the black at the left, the camera ran to the
      far side before and stays now; at the window's right and left edge and over the bar at the bottom it scrolls as
      before; l01 in 1024 x 768 (larger than the window) and l04 in play scroll at every edge alike before and after.
  513. Editor: the Decals tool's list shows the blue bush 121 and the road posts 871 as their kinds (485), each its own
      entry with its icon and name - round and square bush; short post, obelisk, golden and white post - where it had
      one entry of the whole VID whose R / E stayed in the kind of the look it had, so the square bush and three of the
      posts could be picked only in Meadow and Railway. A click picks the kind; R / E, TURN: RANDOM and a scatter stay
      in it; the frame and "decal:" follow it. The list of decals itself is as it was (`[` / `]` from another tool
      still go through each decal once), and a mod's type of either with another number of looks is one entry again.
      `editor_panel.cpp` (panel_strip), `editor_edit.cpp` (the decal's name). Checked in the test rig: the six entries
      each clicked and laid, R / E on each within its looks, a scatter of the square bush with TURN: RANDOM only square
      bushes, a map saved and loaded with the same; l13, l14 and l15 (98 blue bushes, 84 road posts) opened and saved
      with every object as it was.
  514. Editor: a rail end joining another rail in its middle is said for what it is (a player's report of "another
      false connection", 2026-12-22). The Track tool said "ok, the end joins the track there (green)" for a run ending
      on the centre of a curve, where no other rail ends. Such an end is linked into the other rail's point, and the
      engine takes it as a switch: driven in the test rig through every one of the 26 on the player's map, a
      locomotive and a locomotive with 2 cars passed every way the links allow, and a way they do not allow was taken
      round by a reversal beyond, never through; none of the 20 missions has one. The editor now says so: the run's
      status line "ok, the end joins a rail in its middle, not at an end - the game makes a switch there (green)", a
      small green diamond in the Track tool counted in its status line ("branches off a rail's middle: N (small
      green)"), and Check the track lists it after the faults as a notice; `map_tool.py check-track` prints it as a
      notice. An end within 2 px of another rail's end is an ordinary joint for the engine and is not counted. Nothing
      of a map changes on load. `rail_rules.h` (`Joint::Middle`), `rail_net.h` (`network_report`), `editor_edit.cpp`
      (the marks, the status, the check's list and words), `tools/map_tool.py` (`network_report`, `track_notices`),
      `tools/test_rail_rules.py` (the middle cases), the six language packs. Checked in the test rig: the before / after
      on the reporter's shape (the new status line and notice; the live links the same in both builds); a map of broken
      joints (1 px off linked, 2 px and more not - Check the track's 18 places the same as `check-track`'s).
  515. Editor: a rail end joined to a curve's centre from one side only is told apart (F77). The link of such an end
      is made by its own look-out alone - the curve's look-outs never find its point - so it exists only while the
      branch comes after the curve in the file, and the editor's save, which wrote the rails in the reverse order,
      flipped it with every save: linked, then a near miss where a train's move ends short of it, then linked again
      (the player's map as sent was linked at 2698,400; reversed, a near miss there). `rail::links_both_ways` tells it
      from a join that holds in either order (a shared point); such an end is `Joint::OneSided` - with this change a
      fault (an orange run dot, "from one side only - lost when the map is saved", listed by Check the track and
      `check-track` as a problem), a notice since 553. `rail_rules.h`, `rail_net.h`, `editor_edit.cpp`,
      `tools/map_tool.py`, `tools/test_rail_rules.py` (the reported join in both orders, a shared-point branch in both),
      the six language packs, BUGS.md F77. Checked in the test rig: the reported join in each file order loaded by
      the editor - the curve first linked (point 359,400 with 3 links), the branch first a near miss (395,400 with 1) -
      and each saved and played, the save having turned the order round: the map loaded linked then stopped a
      locomotive's move at 419,400, short of the join, the one loaded as a near miss let it through to 241,400; Check
      the track "onesided" / "near" on the new build, "middle" / "near" on the one before.
  517. Settings page: FLASHES - FULL / SOFT / OFF, for players sensitive to flashing light (the maintainer, 2026-12-22).
      Every flash of the whole screen is the script effect EFF_NUKE: the storm's lightning, the nuclear blast, the
      volcano, the captures, the win and the outro's salute. FULL draws it as the original (at first); OFF draws none;
      SOFT draws a glow one sees, about a third of FULL's: a grey picture's relative luminance at most 1.8 times at
      the peak (SOFT_GAIN) - the strength worked out per colour, the hue kept -, rising over 700 ms at the fastest,
      falling over 1500 ms, and for 1 s from a rise's start only rising or holding, so strikes closer than 1 s make one
      glow; a stall of the drawing does not drop it, and the glow is never more than can fall by the effect's end (the
      game's flashes all last the engine's 2304 ms and never meet this; a mod's shorter one, Effect's fourth argument,
      comes lower instead of being cut: 500 ms, +0.04). Measured at 1024x768: a storm strike on mission 15 +0.14 of
      the whole picture's mean relative luminance (FULL +0.45; at 1920x1080 +0.13 and +0.47), the nuclear blast +0.15
      (FULL +0.65), the brightest third of the screen +0.17 / +0.19; two strikes 0.4 s apart one glow (FULL: two
      flashes). A picture of mostly one hue rises more under a flash of it: on mission 15, mostly green, a captured
      fort's green +0.19 (FULL +0.46) and the volcano's magenta +0.07 (FULL +0.20) - SOFT 31-40 % of FULL's. By
      WCAG 2.3.1 that is a flash (a change of 0.1 or more), at most one a second where it allows three. It was chosen
      from three candidates, x1.48 / x1.80 / x2.16 (+0.09 / +0.14 / +0.18); a first SOFT of at most 1.05 times the
      strongest channel (+0.009) could not be told from OFF. SOFT and OFF leave the level's own fade-in and fade-out
      (FADE / FADE_IN / FADE_OUT, darkening, not a flash) as they are, and the local lights of shots, flames and
      explosions too: measured in a battle on screen (a match, up to 18 flames and 3 rockets at once, a factory's end)
      at 1024x768 and 1920x1080, no third of the screen had more than 1 flash in a second (WCAG's limit is 3). Drawing
      only: the script's call, the effect's start and length, the random draws that time a storm and the screen's
      shaking (motion, not light) stay, so the players of a match may choose differently. A comfort setting, not a
      medical guarantee. The row stands in the free half row between the sound and the music, on the main menu's and
      the Esc menu's page, `Flashes` of the Players key, a change counts at once. The page and the game read it, and
      the page's other numbers (MinimapSize, InterfaceScale, EditorInterfaceScale, MergedShadows, Cores), through one
      reader, `reg_number.h` (`tools/test_reg_number.py`): `script_safety.cpp` answers a script's GetReg with it only
      for these six names under the Players key, in either spelling a script asks it (the scripts'
      `SOFTWARE\Gromada\steam\Players` or `SOFTWARE\Gromada\Locoland\Players`, any case) - every other GetReg reads
      as before -, so a value edited by hand shows and counts alike: a text of any length that is a
      whole number without the spaces around it (" 2 ", "00000000000000002") or a DWORD is that number, anything else
      ("2x", "1abc", "abc", "", another type) or none the row's default; each row keeps its own range (Flashes 0-2,
      else FULL). Before, the game read 15 characters and the page a text's leading digits, so a long "0...02" was
      TWICE AS BIG on the page and NORMAL in the game. `side_flash.cpp` (flashes,
      soft_light, soft_strength), `optfields.lgc`, arrows VIDs 966/967, `mp.cpp`'s skipped variables; test mode's
      `LOCOFIX_TEST_LUMA` (`draw_layer.cpp`) and `tools/flash_luma.py` measure it, `LOCOFIX_TEST_SOFT_GAIN` tries
      another strength. Not checked: SOFT under dgVoodoo.
  518. Settings page: our rows' values fit between their arrows. The English MINIMAP SIZE's first value, AS THE
      INTERFACE (16 letters), touched the right arrow at 1024x768; it is AS INTERFACE now, and the Czech OVERLAPPING
      SHADOWS' "Jako v originále" (16) is "Jako originál". `check_lang.py` checks it for every pack (OPTION_ROWS: a
      row's name at most 20 characters, a value at most 15), which it did not before.
  523. Editor: a mod's standing type is placed its `altitude` above the ground, as ONTO TRACK has placed it above the
      rails' line since 240 (a modder asked on Discord why the editor ignores `altitude`; a mod of fireflies told its
      players to raise each one by hand; the maintainer: for mods too). A click, Shift, the preview, each one scattered
      and the Decals brush; HEIGHT and RANDOM HEIGHT on top, FIXED LEVEL's level instead. The status line says it
      ("... - its altitude 40, HEIGHT on top", `StatusOwnAltitude`, six packs), the log each one placed.
      The same types as 240: only a mod's, and not what the engine lifts itself (Avia, Balloon, Cannon, CivRobot, Rail,
      a type that moves or bobs); the game's own stay where they were. A drag, a paste, a map loaded and saved keep each
      object's z. `editor_edit.cpp` `own_altitude` (was `altitude_on_track`), `plan_place`, `decal_step`. Checked in
      the test rig on POLIGON (sandbox) with a test mod's standing object of altitude 40 on flat ground at 70, the saved
      z read back, before / after: a click 70 / 110, Shift 70 / 110, a scatter of 20 at the same points 70 / 110 each,
      HEIGHT 20 (PgUp x5) 90 / 130, FIXED LEVEL 90 (Home + 20) 90 / 90, ONTO TRACK 106 / 106; the game's VID 624 by a
      click and Shift 70 / 70; the preview stood where the object then stood in both; a map saved before the change
      loaded and saved again with every z as it was. A mod's type of the Decals tool (palette group GroupDecals,
      altitude 40) laid by the brush: 70 / 110. The fireflies mod itself (mod.json, a still object, no `P_Wave`,
      not moving): its green one has `"altitude": 64` in its file - 70 / 134 -, the other three none - 70 / 70; a copy
      of the green one with `"altitude": 12` 70 / 82.
  524. Editor: a script with a number past an int's range in the light's test of the time of day's looks (495) - `if
      (GetGammaIntensive(GetGamma()) >= 99999999999)`, or such a `#define` or `NAME = ...;` behind a `ReplaceUnit`'s
      name - no longer ends the game as the editor holds the level: `std::stoi` threw and nothing caught it. The map's
      own script, `daynight.lgc` and every mod's merged script are read so; a file the reader cannot take (that number,
      or a text too long for the regular expressions) is left out with all its pairs and named in the log, the other
      files' looks as before. `light_looks.cpp` (read_file_or_skip); `tools/test_light_looks.py` (in the CI list): the
      lamps' pair and its else read, the three kinds of number past an int left out without an end of the program -
      the reader of the version before ended at the first.
  525. Editor: a map is never overwritten with the main menu's scene. A load of another map while Run the level ran
      removed the run's copy (`maps\_run\`) and the load was sent back to that copy (435), so the main menu came
      instead; a save from there wrote the menu's scene under the map's name, which then held no object, and the next
      map opened was taken for the copy held again and Ctrl+S would have saved it into the file of the map that ran. The player's
      commands could not do it (File and the Menu panel refuse all but Run while the level runs), the test mode's load
      and save could. Now a load while the level runs takes only the run's own copy, every save (Ctrl+S, File > Save,
      Alt+F2, the save before Run, a resize, Save as) refuses a level the editor does not hold, with a line in the log
      and a box (`SaveNotHeld`), and a way back that ends on a level not held drops the run's state. `editor.cpp`
      (load_map, save_map, editor_level_loaded); the six packs' `strings.override.ini`.
  526. A script's shot at a point far below the map (`Action(car, ACT_COOR_ATTACK, x, y)` with x on the map and y from
      16777216 on) no longer hangs the game. The search for the ground shown at the point (448, `ground.h` shown_at)
      went down the column a pixel at a time with `y - 1` of a float, which from 2^24 is the same y; its steps are now
      counted, as many as before (the highest ground under the point and 16), each the same y as before. The mouse
      cannot give such a point (the editor's cursor takes the same search, over the map). `ground.h`;
      `tools/test_ground_shown.py` (now in the CI list): the same answer as the old loop at 17124 points of a flat
      column, two hills and a slope, whole and fractional, and an end at y 16777215 and 20000000.
  527. Editor: RANGES (490) draws a ring of at most 4096 dots - a dot every 5 px as before for a range up to 20480 px.
      A mod's weapon with a range of millions drew millions of dots a frame, and the editor stood still while such a unit
      was in view with RANGES on. `editor_edit.cpp` (draw_ranges).
  528. Editor, triggers (480): a money crate's trigger goes by the train that took the crate - the last goal its weapon
      had while it lay there, the engine's taker (`F169_8`) - where it took the nearest car of any army within 90 px of
      where the crate lay. A car of another army standing nearer than the taker's cars lost the trigger for good, and a
      car of the trigger's army standing nearer set it off for a crate another army took. A crate gone without ever
      being seen with a goal (taken within the step it got one) still goes by the nearest engine, and error.log says which way
      each crate went. `editor_mission.cpp` (triggers_block: trig_s, trig_t).
  529. Editor, triggers (480): the script's arrays of the triggers are as long as the map's list of regions and crates
      (`TRIGGERS`), where they had 16 places: a pasted region or crate keeps its number, so a map can have more than 16
      (a hand-edited one too), and the 17th and on wrote past them. Two of one number are two places of the same
      trigger: either sets it off, once, and WHEN TRIGGER n (481) follows it. And a map has up to 255 triggers, where
      the editor stopped at 16 - the mark's 8 bits of the number, no format of a saved map or script changed; a game
      before this one leaves out those above 16. `editor_mission.cpp` (triggers_block), `trigger_mark.h` (MAX).
  530. Editor, triggers (480): a region's objects appear or go after the walk over the region's box (`FirstInBox` /
      `NextInBox`), not in the middle of it. `editor_mission.cpp` (triggers_block).
  540. A mod's car can work as the ammunition car or the repair car (`carRole`: `ammo` or `repair` on a type, a table's
      column or a JSON key). The engine asks for the two by the numbers 45 and 85 in 22 places; with such a mod in use
      each looks the number up in a table that counts the mod's type as one of them, without one the code is as it was.
      The roles go to `mods\.merged\roles.tsv`, so a network match refuses other ones. `GetVid(nvid, VID_ROLE)` tells a
      script; the mine's script asks it. `car_roles.cpp`, `mods.cpp`, `mods_merge.h`, `mod_fields.py`, `res_tool.py`,
      `restart.cpp`, `export.lgc.patch`, `ai_default_event.lgc.patch`; mods.md "A car's role".
  541. A mod's car can have more guns than one (`nextGun`, `gunRight`, `gunAhead`, `gunUp`, `gunFacing`, `gunArc`,
      `shotsPerShell`): the engine aims and turns only the first thing linked on a car; the others are made at its end of the
      chain, kept at their places when it turns, and find and shoot their targets by the engine's own functions. They stay
      when the first gun is shot off. And a mod's train can hold its fire at the train it is ordered to ram
      (`ramHoldFire`), which its guns often destroyed on the way, so the ram never came. Only with a mod that asks;
      `mods\.merged\guns.tsv` for a network match. `car_guns.cpp`, `linked_phase.cpp`, `script_refs.cpp`, `factions.cpp`,
      `mods.cpp`, `mods_merge.h`, `mod_fields.py`, `res_tool.py`; mods.md "More guns on a car".
  542. Editor maps: a mod's car that works as the repair car (`carRole: repair`, 540) takes the cargo a destroyed car
      left on the track (271-274) as the repair car 85 does; the written script asked for the number 85 alone. A game
      without the roles reads the old line (`#ifdef VID_ROLE`), and a map gets the new one at its next save.
      `editor_mission.cpp` (cargo_tact, delivery_tact).
  543. A mod's list of extra guns (`nextGun`, 541) ends at a car: two cars that named each other as a gun made one another
      without an end, and the game closed as a level with one of them loaded. The mods' report says where the list
      ended. `mods_merge.h` and `res_tool.py` (gun_chain), `mods.cpp`; `test_mods.py` car-guns.
  544. A mod's car a script gives another type (`ACT_CHANGE_VID`) no longer keeps the old type's extra guns (541), which
      stayed on it unaimed and silent: they go before the change, and the new type's are made with its own gun.
      `car_guns.cpp`.
  545. A mod's lamps can light the night (`nightLight`): the game's lights fade with the dark, these give the ground back
      what the night took, from the moment the street lamps come on. `mod_looks.cpp`; mods.md "Lamps at night".
  546. Editor: a region's water made tiles, and a water of tiles grown and torn off square by square (the maintainer,
      2026-12-22: "for easier tearing off of water tiles"). The water's panel has a row TILES. On a 750's water (one
      rectangle of light water: l01, l05, copies of them) **TO TILES** lays light-water tiles at its level over every
      square its picture shows - whole 128 px tiles from its rectangle's corner, up to a tile past it, so the look stays
      and the strip past the frame (510's known limit) drowns now too. A square is left out when its tile's middle is
      past the map's frame or another water's tile lies in it; both are counted. The water keeps its id; the 750 goes
      and a 752 of the same rectangle, level, flags and fog takes its place as its own region with its pairs; a 750 a
      civilian or creature stands in stays theirs (an unmarked 752, and the water gets a region of its own over its
      tiles). It asks first (No the default) with the real counts: tiles, squares left out, and the units whose drowning
      changes - and that in play it counts once the map is saved; a mission's map or an older one drowns as before until
      then. One step of the history. On a water of tiles the row is **ADD / TEAR OFF**: the Water tool on that water alone
      - the left button adds the free squares the cursor goes over (its grid, level, kind, own region), the right
      button takes off its squares the cursor goes over (their generators with them); before the click the square under
      the cursor shows green (adds), red (takes) or nothing (another water's square, past the map); each drag one step of
      the history; Shift+drag takes a rectangle of that water alone. Another tool, S, another kind or the water gone ends
      it; out of it RECTANGLE and its Shift+drag are as before. Two waters are never joined by it (a square of another
      water is not free). The way back (tiles to a 750) is not built; its rule is in editor-ground.md. Help page 67 in
      the six packs, the guides. `water_layers.h` (`region_tiles`, `plan_region_to_tiles`, `plan_remove_tiles`),
      `editor_edit.cpp`, `test_water_layers.cpp`. Checked in the test rig, by clicks in the editor (Polish, with the
      questions asked): a 750 of 300 x 150 at level 84 whose picture shows a strip past its frame, a unit standing
      in it - the question with its counts (6 tiles, 0 left out, 1 more drowning), Yes: 6 tiles, the strip water;
      ADD / TEAR OFF: red over its tile, green over a free square, a right drag took 2 squares, a left drag added 2,
      Shift+drag in the mode took 1 of it, after S the old Shift+drag 1; 5 undos back to the map as loaded (no
      tiles), 5 redos, saved and loaded: the same waters (4 tiles). Played with the seed 7: the unit in the strip
      kept 150 hp on the map saved untouched, and lost 8 hp every 2 s (150 to 61 in 22 s) on the same map saved after
      TO TILES; the other units the same. Mission 5's river (280 x 1585): 39 tiles, the look the same, not saved -
      no mission file was changed. After the review: the question says in lines of their own what the map's scripts
      do to the water - a light-water rising water moves it after TO TILES (it moved no 750), a line of the map's own
      scripts naming VID 750 is named (none of the missions' or shipped maps' own scripts does); ADD / TEAR OFF ends
      when a level is loaded or made; the drowning counts (the question, F, the rising water's marks) take only what
      gametact.lgc drowns - objects of sprite type U_Unit with hit points (its FirstUnit(U_UNIT) loop), not the
      scenery's houses with hit points (not in that list: record.txt of l01 and l05). Checked in the test rig: l01,
      cliffwood and SHEN-KA-DOO made tiles (20, 39, 20 tiles; the look the same; drowning 0 and 0 as asked); a
      map with a light-water flood and a script line naming 750 - the question with both lines; a 750 a civil robot
      stands in - its 752 kept unmarked as its area, the water a region of its own, the log names the walker.
  547. Editor, triggers (480): an object's trigger mark of a kind the editor does not write (a hand-edited map) keeps
      its kind through an undo or redo of the object's other changes - as UNKNOWN (15), taken out at a level's load as
      before. The history's value of the mark ran such a kind into the trigger's number: kind 17 came back as APPEARS on
      the next trigger, and the object was hidden in play. `trigger_mark.cpp` (value).
  548. Editor, triggers (480): a region's TRAIN OF and a crate's TAKEN BY offer ANYONE before the four armies - the
      trigger happens for whoever's train enters the region or takes the crate (the maintainer's wish: whether the army
      decides is the map's choice). The mark's bit 10 (`ANYONE_BIT`, + 1024 to its number and army), which no map saved
      before has, so they keep their meaning; an older game takes such a trigger as the army stored with it. The
      script's `trig_army[]` -1. Text `CtxTriggerAnyone` in the six packs. `trigger_mark.cpp` / `.h`, `editor_edit.cpp`
      (trigger_rows, the map's label), `editor_mission.cpp` (triggers_block).
  549. `tools/map_tool.py check-track` exits 1 when it lists a track problem and 0 when it lists none; it exited 0
      whatever it found (its return value never reached the exit code). The notices (a rail end joining another rail's
      middle) do not count. Nothing in the tools or the CI ran it for its exit code. Checked: the reported join's map
      (1 problem) and the player's map (1 problem, 25 notices) 1, l01 and l06 0, l02 (6 rails laid twice) 1.
  550. The enemy's trains that couple on touch are split again, each to its own task. Two of its trains couple when one
      of them is on a push line (a factory's exit, a repair point's line); the original then let one of the two go:
      the long train drove on under the other's orders and the lost one was built again where its start train renews
      - mission 14 kept a train of 7 cars, two locomotives, for 192-195 s in two runs of three, mission 11 one of 16
      cars with five. Each of the enemy's trains now remembers its make-up while it runs alone (its first and last car
      and how many), and two in one chain are split back where they met, once off the push line (on one the engine
      would couple them again at the next touch) and when each part keeps a locomotive; the part split off stands
      10 s while the other drives on, then each goes on with its task. Mission 14: 7 or 10 cars split in 2-4 s, both
      couplings of each of three runs; mission 11: 13 cars back into its four trains within 1 s. A make-up that no
      longer fits or a split not possible in 90 s: the original's rule. Missions without such a coupling play as
      before (11, 14 and 17 without the probe: no coupling, the same log; the 20 missions load with no script
      error). Not in a match (the enemy's AI does not run there), not for the player's trains or a train coupled by
      an order. A mod's locomotive counts as the game's type it stands for (`GetVid(type, VID_BASE)` under
      `MOD_BASES`, 578), so a part with only a mod's locomotive is split off like the game's. `trainstact.lgc.patch` (CoupledTact), `train_pushed.cpp` (TrainPushed, script function 73); engine.md
      "The enemy's trains coupling with each other". 73 was the original's FindNearestSpriteScr, declared in export.lgc
      only as a comment and never implemented: no shipped script declares it, so none could call it, and a map that
      declared it itself got nothing back but the line "Unknown extern Function 73" in the log (Script_CallExtern).
  551. Editor: the 31 palette entries of the twelve VIDs with kinds (485) have new names in the six packs, as the
      maintainer approved on 2026-12-22 a proposal with every entry's look beside its name: the thing first, then the
      variant, so the palette's search finds every kind of one thing by one word (Oil tank, standing / lying; Oil
      pipe, arch / zigzag; Sign: gear / red cross / tools / dollar; Road post, short / obelisk / golden / tower;
      Mushroom, purple / pink / yellow / red / green; Blue bush, round), and names that said the wrong thing or
      nothing were changed to what the picture shows: Tall building 1 is a Round tower, the Crane tower a Tower with
      stairs (it has no crane), the Square blue bush a Blue hedge, the White road post a Road post, tower (a white
      rook), the Lava mound a Lava cone, the Round building 808 a Round hall (VID 813 is a Round building too); the
      Polish picket fence is Bialy plot. The five mushrooms stay five entries, nothing joined or dropped, the groups
      as they were. Names are texts only: a map keeps the VID and its direction, so maps load as before.
      `lang/*/game/strings.override.ini` (the Obj names), `game/editor/palette.tsv` (the English fallback).
      Checked in the game: each of the 31 entries clicked in its group's strip in English and Polish, the tip and the
      status line showing its new name; the longest name of each pack (Hungarian "Útjelző karó, alacsony", Russian
      "Нефтяная труба, зигзаг" and the others) whole in its tip; the search for sign / road post / mushroom / oil
      (znak / slupek / grzybek / rura) found as many entries as the pack has names with that word (6, 5, 8, 8 and
      4, 6, 5, 3), every kind of the thing among them.
  552. Editor: a block turned or mirrored (R / E, Ctrl+M) takes the things of the track - the factory, repair point,
      semaphore, money crate, mines, Charybdis, fort, mining plant, citadel, crusher and Scylla - only with their track.
      One whose rail is in the block goes with it and is put onto the turned rails as placing puts it (a crusher in the
      form that track asks, keeping its end); one whose rail is not stays where it stands with its pieces, guns and
      line, and the status line says how many stayed (selected alone: nothing turns, and it says why). A thing standing
      free, a fort away from the track or a crate on the ground, turns as before. Before, a crusher selected with a wall
      and turned went round the block's middle off its rail, its drums on whatever stood there, and mirrored went along
      the line onto a rail outside the block; turned with its rails it stood on them in the form of a diagonal track.
      One undo step as before; the drag of several and the copy turned on the clipboard do not change. Texts
      `MsgTrackThingsStay`, `MsgTrackThingsOff`, `MsgTurnTrackStays`, `MsgMirrorTrackStays` in the six packs.
      `editor_edit.cpp` (sort_track_things, stands_on_track, track_things_snap, change_selection); editor-objects.md
      "The things of the track". Checked in the test rig: each kind turned and mirrored with and without its
      rails - without them it stays (the status line's count), with them it goes onto the turned track, and undo and redo
      bring every one back; a free fort and a crate on the ground turn as before; a crusher turned with its track (with
      an engine and a push line) stands across the vertical track with its drums on both sides, where before it stood
      in the diagonal form, and in Run the level of the saved map the engine was pushed through it and on. A factory or
      repair point keeps its height against its rail points (placing's 18 under them, or what the author set), as a drag
      keeps it; before, it went down to the ground's height. On a flat map with no enemy: a block of a crusher, depot,
      two semaphores, an engine and a push line turned four times comes back to the first map's rails, and Check the
      track finds no fault on any of the maps. Saved and loaded, the map's car check finds no fault, and in Run the level
      the engine pushed through the turned crusher is crushed, the same as through one that was placed. A turn
      with its rails levels the ground under them, as it did before 552. A block turned or mirrored without rails
      turns about the middle of the objects that move, not of a thing of the track that stays (627): before, a wall
      selected with a factory whose rail was not selected was turned about the point between the two and went off
      the map's edge; checked in the test rig on one machine with the build before - the wall now turns about the
      middle of what moved and stays on the map.
  553. Editor: the save keeps the rails' order (F77). `Level_Save` writes the object list from its end, so every save
      turned the rails' order round and a join made only by the order it was laid in (515) held after every second
      save. The six rail kinds (610 611 600 601 613 614) are one layer list; `reverse_rails_for_save` turns them round
      before the save and back after it, as `water::reverse_tiles_for_save` does the waters' tiles - the file then
      holds the list's order, and a load gives the editor's network. The six rail kinds only, among their own slots:
      every other object is still turned round by each save as before (the fences 626 too, though their VID is among
      the rails'), so the rails' places among the other objects change from save to save while their order among
      themselves stays; and the game's load is unchanged. The track is the rails' order alone: the game's l03 saved
      twice keeps its network exactly - the points, the order of each point's links, their directions - where a save
      before this one changed the first link of 68 of its junctions and the second save put them back. With it the one-sided join (515) becomes a notice: a small orange mark, counted as
      "joined by the order of laying", listed after the faults, an orange run dot "joins only because of the order it is
      laid in - deleting and putting back that rail loses it"; `check-track` lists it as a notice. A near miss stays a
      fault; one its rail laid again would join (the end's own look-out finds the other rail's point - what a save by
      an older editor leaves) is listed with "delete that end's rail and lay it again: it then joins" (`network_report`
      Near with value 1; on the player's map turned round the one near miss, 2698,400; none in the 20 missions).
      `editor.cpp`, `editor_edit.cpp`, `rail_net.h`, `rail_rules.h`, `tools/map_tool.py`, `tools/test_rail_rules.py`,
      the six language packs, editor-objects.md, BUGS.md F77, GUIDE / PRZEWODNIK. Checked in the test rig: 18 rails of
      the six kinds interleaved came out of a save of the editor before exactly reversed, of this one in order; the
      reported join saved 3 times - the same order each time, point 359,400 with 3 links after each load, a locomotive
      crossing after the third; a map saved the old way (a near miss) stays a near miss, its end rail laid again joins
      and stays joined over 2 saves; a map saved by this editor and then by v0.2.15-beta.4 loads here as the near miss
      with the words above; the sandbox saved by this build and the one before differs only in the rails' order (one
      exactly the other's reverse) and the memory addresses saved (the object ids, pointers in 6 objects' data), and
      plays the same (40 s, units within the run-to-run jitter); the 20 missions' 220 files are unchanged. The turn back
      (rails and waters) is a scope guard and neither turn allocates: a bad_alloc in Level_Save's hook went up to the
      save's retry with the list still turned round, and the next save wrote the old order. The save's cost, measured
      alone in the test rig, the build before and this one in the order before / this / this / before, each map from its
      untouched copy saved twice: the player's map (855 rails) 1744-2170 ms against 1982-2022 ms (and one save of 8.4 s
      and of 9.1 s, both on the build before), PERMAFROST (730 rails) 1005-1142 ms against 947-1502 ms - no cost the
      runs can tell from their spread.
  554. Mods: a mod's script can run on every map. `"everyMap": true` in its `mod.json` joins its script into every
      level of play while the mod is on - custom maps, the game's 20 missions and the campaigns, the editor's QUICK
      TEST, a network match -, not only into maps that hold or name its things (a modder's lights on every engine,
      2026-12-22). Not the intro or the main menu; a map held in the editor runs no script as before. Such a script
      meets each map's own script as any mod's does: where they do not compile together it is left out of that map,
      the reason in `logs\mods.txt`, and the map plays. `mods.txt` names it ("mods' scripts: x (on every map: x)"),
      and the list of mods says "It runs on every map" before it is switched on (six languages). The key is read since
      0.2.15-beta.5: an older game leaves a mod.json with it out ("no such key"), so a mod with it that asks for no
      such `"openlocoland"` gets a warning naming the version. A match with different mods' scripts is refused,
      naming the mod - since 228 (the Hello's `mods_scripts`, the tree of `mods\.merged\scripts\`: `level.lgc` and
      each mod's renamed files, listed under `mods\.merged\scripts\<mod>\`), unchanged; proven again for an
      every-map script. A game without such a mod, and a mod without the key, are as before. `mods_merge.h`
      (read_manifest, EVERY_MAP_SINCE), `mod_scripts.h` (level_mods), `mods_scripts.cpp`, `mods.cpp`, `res_tool.py`,
      MODDING.md "On every map".
  555. A mod's thing can have a price of its own in a factory: the field `price` of an object (`objects.tsv`, the JSON
      files), whole money, beside the build time. The game has one number for both (`Vid_GetBuildTimeSec`, the weapon's
      `buildTime` / 1000), so a dear car was a slow one too. `factory_price.cpp` replaces the nine calls that ask for
      the money (the purchase, the refund, the grey icons, the number under the icon), all or none with the bytes
      checked; the calls that ask for the time stay the game's. With no `price` nothing changes. The merged prices are
      in `mods\.merged\prices.tsv`, which a match compares with the other merged files. Checked in the test rig with a
      gear car of 999: the icon says 999, 1500 becomes 501, a second one is refused and its icon is grey, a locomotive
      still costs 30, taking the car off the queue gives 999 back; the same car without the field costs 180 as before;
      a match with the same price on both sides stays the same for 2048 steps, one with the price on one side only ends
      at the start with "The two games are not the same" and names the file. Not checked: the priced car leaving the
      factory at the end of its build. `test_mods.py` has the case "price".
  556. MODDING.md "A lamp like the game's, a tree with a light" and the example `examples\mods\night-lights` (paulevs on
      Discord, "If time is set to night in editor some lights may dissapear"): why a plain light fades by night (it
      multiplies the dark ground: its pool is about twice the night ground, green whatever its colour, and a red one
      has no red under it), what makes the game's lit lamp look lit (its post in its own colours, P_Gamma, and the star
      583 - its pool is no brighter), a lamp so made of the game's post 151 with a copy of 583 in place, a tree with
      two lights hung on it (one plain for the day and the evening, one with `nightLight` for the night) so the tree
      itself never shines, a red beacon lit only by night; the star shines by day too (583 is a texture picture, which
      `nightLight` does not hide - only a sprite), a thing in its own colours in a `nightLight` pool is burnt white by
      night. Tried on the laptop in play and in the editor, by day, in the evening and by night: the example's lamp
      looks as the game's 158 by night; the modder's own tree and buoy made the same way keep their pool by day and
      by night. The cost of `nightLight` on a light (545), measured for the docs' warning on the laptop in shared seats,
      plain against the field in interleaved pairs, by night: 50 lights spread over a screen, orange with P_DblLight
      (2 passes) frame +8.4 ms (pairs +4.7 to +9.6), white without it (4 passes) +14.4 ms (+11.1 to +20.7), over a frame
      of 16-23 ms; 1000 crowded +100 ms. No engine code.
  557. A map or a mod from a zip made by Windows PowerShell 5.1's `Compress-Archive` (or another tool of Windows that
      writes a folder in a zip's names with `\`, where the zip format has `/`) is taken in: a map dropped into `maps\`
      or `mods\` as such a zip was left in the zip with "a map not taken: there is no .map in it" in the log - every file
      of it fell outside its folder, whose name was looked for with `/` - and a mod in a folder of such a zip with
      "the mod ... not taken: its name cannot be a mod's folder in mods\", its files left in the zip; the editor's File > Import of such a zip took the map but not the mods it brings. Found while testing
      the maps' folder (changes.md 501) in the test rig; v0.2.15-beta.2, -beta.3 and -beta.4 have it (the zips of
      mods and maps came in beta.2). Both separators now mean a folder (`mods_zips.h` `slashed`,
      `editor_exchange.cpp` `exchange_read_entries`, `tools/mods_zips.py`); a name that leaves its folder is refused as before with `\` too
      (`..`, a drive, a leading separator, a mix of both). `test_mods.py` cases `zip-backslash` (a map with a mod it
      brings, and a mod) and `zip-backslash-unsafe` (five refusals), made by the test.
  558. A mod's new thing with no picture that links another is warned of in `logs\mods.txt`: "<mod>:<thing>: it has no
      picture (imageFile) - the game makes no object of it, so what it links (<part>) is never made either; give it a
      picture or a base that has one ("base": "game:583")". A thing written in place starts from zeros: one given only
      flags and a `linkNvid` (paulevs's umbrella tree on Discord, "If time is set to night in editor some lights may
      dissapear": `{"flags": "OWN_COLOURS", "linkNvid": "kho_umbrella_tree_light"}`) has no VID, the game makes no object
      of it, and the light it carries is never made - by day too (tried: the tree's light gone, error.log lists no
      object of the part; with `"base": "game:583"` the part and its light are made). Before, the report said only its
      sizes were a bush's. Both readers (res_tool.py, mods_merge.h), test_mods.py "json-pictureless-link"; MODDING.md
      "A thing written in place".
  559. A train split while moving: the part behind stops and takes the next order at once (BUGS.md F76; the
      maintainer's report, 2026-12-22: a locomotive uncoupled while braking stuck at its own cars). Before, the part
      behind - the one facing the cars it was uncoupled from - was braked with its move order kept, so after the first
      touch it started again on its old route, through those cars, and pushed into them until they stood; an order
      back given meanwhile had to brake it first (on a straight about 3 s at full speed, in the rig: the locomotive
      ordered back half a second after the split was clear of the cars at 3.1 s, now at 0.43 s; an order toward the
      cars 2 s after it, 6.5 s, now 0.43 s). Now that part, when it can drive (it has a locomotive) and was moving,
      gets the engine's stop that drops its order (`Engine_SetTrainCommand` 0x1e, the stop that leaves the turrets'
      targets as they are): it stands after the first touch and goes wherever it is ordered next. As before: a part
      behind without a locomotive (braked, rolls to a stop), a train split while standing (pushed apart), the part in
      front (keeps its order), and an order given in the split's own frame. The original game behaves as before the
      fix (tested on v0.2.14: the same times). Both engine paths: the player's second button on a car of the
      flagman's train (`Train_Detach`, a match's C_DETACH) and the script function `BreakTrain` 239 (no script of the
      game calls it - `trainstact.lgc`'s one call is commented out; the computer's split of coupled trains,
      changes.md 550, does, and orders the part it splits off at once). One line in `LocoFix.log` a split
      ("split stop: the part behind (VID n) ..."). Game state only: a network match's stress run (1 429 uncouple
      commands, 70 trains split on each side, 30 of them the case changed - a part
      behind moving under an order) had 0 desyncs; missions 11 and 17 played the same to the end. LocoFix `split_stop.cpp`.
      In a curve the two parts are no longer held at each other (BUGS.md F83): right after a split there both parts'
      ends lie at one rail point, and the engine counted every step of either part as a touch - a locomotive of two
      split off in a curve and ordered back in the split's own frame stood 45 px from its cars for good, with the fix
      above as well; now clear of them at 0.87 s. A touch between the two parts of one split is no collision when the moving part's step takes
      its front away from every end of the touched car along the rails (by the rail point and link each end is on,
      not the straight distance); a step toward the cars collides or couples as before (an order toward them in a
      curve in the split's own frame stays held, as in the original), and so does any other train: the step is excused
      only when the split's other part is all it meets - with another car touching at the next rail point, or a car on
      a crossing link, the engine's handling stands (a gap shown in the code - Engine_FindTouchingCar returns one car -
      not reached by a run). The pair is held
      from the split (each part's car count and one car's address, creation time and VID, compared with live cars
      only) and forgotten 96 px apart, when either part changes, at a level's load (a restart, a saved game loaded
      in the middle of a split plays the engine's way) or past 8 pairs. Its lines in `LocoFix.log` ("split apart:
      ...") in test mode only. The other split cases of the rig's table unchanged; the same match's stress run 0
      desyncs; missions 11 and 17 the same to the end. LocoFix `split_apart.cpp`.
      A part let go this way meets what stands behind it as the engine has any train meet it. In the rig a locomotive
      of two split off in a curve, ordered back in the split's own frame, with a train or a lone car standing 8 or
      24 px behind it, against a lone locomotive (no split) given the stop and the order back in the same place - end
      places of the locomotive and of what it met (the x of their middles), the same place, not the same frame (the
      lone one first brakes from driving forward: it gets there at about 4.3 s, the split one at 1.4 s). The fix
      alone has no row for the split one: there it stays held at its cars (F83) and never gets there.

      | Behind it | Lone locomotive, the fix alone | Lone locomotive, with the rule | Split off, with the rule |
      |---|---|---|---|
      | a locomotive 8 px off (at 1645) | stops at 1692, pushes it to 1596 | the same | stops at 1690, pushes it to 1613 |
      | a lone car 8 px off (at 1645) | 1692, to 1615 | the same | 1689, to 1626 |
      | a locomotive 24 px off (at 1630) | 1677, to 1588 | the same | 1674, to 1605 |
      | a lone car 24 px off (at 1630) | 1677, to 1605 | the same | 1674, to 1615 |

      Nothing couples; the split-off locomotive pushes less far than the engine's own case, and stops within 3 px of
      it. Not checked: a dead end behind the part (the test map has none near the curve; Train_HandleContact does
      not handle a rail end, so the rule's early return skips none).
  560. Mods: a test build made after a test version counts as the next one for a mod's `"openlocoland"`. A build
      `v0.2.15-beta.4-N-g...` with N above 0 holds what beta.5 will and is what is tested before it, so a mod for
      0.2.15-beta.5 loads on it (before, it counted as beta.4 and left such a mod out until the tag existed). The
      refusal says what the build counts as: "this is 0.2.15-beta.5 (a test build after 0.2.15-beta.4)". A build
      after a full release counts as that release (what comes next is not known), the tag itself as the tag, `dev`
      takes every mod as before. Only the mods' check: the launcher's update check reads the version as before.
      `mods_merge.h` (game_release, commits_after), `res_tool.py`, MODDING.md.
  561. Scripts: a map's script can set the length of a day. `maps\script\daynight.lgc`'s `TIME1`-`TIME4` (day,
      evening, night, morning, 300000 ms each) and `TIME_CHANGE` (the 30 s fade) stand in `#ifndef` as its light
      values always did, so a map's `#define TIME3 120000` before `header.lgc` is taken; before, the file's own
      `#define` came later and silently won (a modder's report, 2026-12-17). The `#ifndef` and `#endif` stand on the
      lines that were there, so every line and the code the bytecode carries stay where they were
      (`game/maps/script/daynight.lgc.patch`). A mod's script, whose `#define`s are its own names, writes `Times[0..3]`
      in `MapInit` (MODDING.md "The length of a day"). Checked on the second test machine: the 20 missions compile to
      the same `LoadScript` line (size, variables, defines, stack) with the file and with the game's own, all passed;
      a map defining all five got 20 s phases and the 5 s fade, the same map on the game's own file 300 s and no
      error; a map's script and an every-map mod writing `Times` in their first step got 20 s phases, the mod's again
      after the map was loaded anew. No editor field for it yet.
  562. A mod's gun can leave the targets of its train's other guns alone while it has another in its reach
      (`spreadFire`), so the guns of a train share out what comes; on an order all fire at the ordered target. Only with
      a mod that asks; `mods\.merged\guns.tsv` for a network match. `car_guns.cpp`, `mods.cpp`, `mods_merge.h`,
      `mod_fields.py`, `res_tool.py`; mods.md "Guns that share out their targets".
  563. A mod's thing can look damaged at half its life (`damagedPicture`), and whole again once mended. `mod_looks.cpp`;
      mods.md "A damaged look".
  564. A mod's extra gun can fire without the car's shells (`freeShots`), and a part of `nextGun` without a weapon (a lamp)
      turns with its car. `car_guns.cpp`; mods.md "More guns on a car".
  565. Editor: Mission settings > WORLD sets the length of a day. Two rows under TIME OF DAY: EACH LASTS (m:ss, - + 30 s,
      with Shift 1 s, 1:00 to 60:00) sets day, evening, night and morning (`daynight.lgc`'s `TIME1`-`TIME4`), CHANGE OF
      LIGHT (- + 5 s, with Shift 1 s, 0:05 to 1:00) the light's change as each begins (`TIME_CHANGE`), cut to half the
      shortest part. Both are typed by a click on the time, as m:ss or seconds (589's input, its `time`), and a
      number past the row's range is held to it with the status line's message. Written into the editor's settings block before `header.lgc` (561's `#ifndef`), only when not the
      game's 5 minutes and 30 s, so a map that keeps them saves as before; "mission: the day's length written - TIME1
      ... ms" in LocoFix.log. A block whose four parts differ shows "0:30/5:00/5:00/5:00" and keeps them until EACH LASTS
      is changed: its input opens at the first part's time, and - from 0:30 goes to 1:00, the row's least - each one
      step of the history. Set in the script's own code outside the block, the rows show those values and refuse a change ("The
      day's length is set in the map's own script code") and nothing of them is written - it would be a second
      `#define`. A map's script is the same on both sides of a match (the handshake compares it, `mp_map_hash`), and
      nothing of this is read from a player's settings. `editor_mission.cpp`, `editor_mission_panel.cpp`,
      `editor_mission.h`; the six packs (`MwDayPart`, `MwDayFade`, `MissionDayPart`, `MissionDayFade`, their tips,
      `ErrDayOwn`, `MissionDayNote` reworded); help page 70 (after the pumpkins' 46 in `edithelp.lst`); GUIDE.md,
      PRZEWODNIK.md, MODDING.md "The length of a day", editor-mission.md "The length of a day".
      Checked in the test rig (sandbox, editor clicks): saved untouched by the build before and by this one, the
      scripts and texts of the map the same byte for byte (`.lgc`, `brief.lst`, `brief*.txt`, `objectives.txt`,
      `win.txt`, `loose.txt`, `.vid`; the `.map` differs between any two saves); EACH LASTS - eight times and CHANGE OF
      LIGHT - five times showed 1:00 and 0:05 and wrote TIME1-TIME4 60000 and TIME_CHANGE 5000; Run the level then went
      darker twice within 2.5 minutes (the picture's mean 120, 95, 37, shots 30 s apart); the build before's stayed day. The
      published v0.2.15-beta.4 loads and plays both maps with the same three error.log lines as the game's own map and
      keeps its 5 minutes (its `daynight.lgc` has no `#ifndef`): the light did not change in 160 s. Sandbox with TIME1
      30000 and TIME_CHANGE 5000 written above the block, and mission 1 (no editor blocks) with them before
      `header.lgc`: the rows show 0:30/5:00/5:00/5:00 and 0:05; on the sandbox copy a change is refused, both saved
      untouched the same as by the build before (mission 1's script as it was), the sandbox copy's day ending at about
      30 s. Mission 1 has no editor blocks, so its rows change like its other settings: EACH LASTS - gave 1:00, saved in
      place nothing of it was written (its script byte for byte as it was, the two lines kept - a map without the
      blocks gets no settings written), saved under a new name the script was made from the template with TIME1-TIME4
      60000 and TIME_CHANGE 5000 once, in its block before `header.lgc`.
      With 589's typing (sandbox, typed keys and the character each gives): EACH LASTS "2:30" taken as 150 s and
      shown 2:30, "150" taken the same, "9999" held to 60:00 with "166:39 typed - the most this row holds is 60:00";
      CHANGE OF LIGHT "12" 0:12; Shift + - 59:59 and 0:11, plain - 59:29, plain + 0:16; saved as TIME1-TIME4 3569000
      and TIME_CHANGE 16000, read back as 59:29; Ctrl+Z took the fade back to 0:11. The four parts' block: the input
      opened at 0:30, Esc left it, - gave 1:00, Ctrl+Z 0:30/5:00/5:00/5:00 again. A hand-set TIME1 above the block: a
      typed 90 and a - refused with that line. The published beta.4 played the typed map with the same three
      error.log lines.
      Not checked: the light's change at each part's start shorter than its fade on a slow machine, a match on such
      a map, mission 1's own day played to its change, a real keyboard's typing (the rig posts its keys).
  566. Setup's Play closes Setup: the game starts as before (asked of Explorer, so it is no child of Setup) and Setup's
      window and process end at once - after an install or an update, the window's own or one the launcher started
      (`--target`). Up to now the window stayed open beside the launcher until it was closed by hand. `--auto` and
      `--silent` are unchanged (no Play). `installer.py` run_game.
  567. The launcher never leaves a player with only a passive line for a newer version nobody asked about (a tester,
      2026-12-20: "it kept saying I had a new version, but no window asked"). Two ways led there: a check at start
      whose answer came after its 5 s (taken for the line, never asked) and a check answered as the player pressed
      Play (the question's message lost with the window) - both had saved the day's date, so "already checked today"
      left only the line "You have ... Latest: ..." without a button until the next day. Now (`update_flow.h`, tested
      by `tools\test_update_flow.py`): a late answer asks as one in time; an answer that comes as the launcher closes
      shows nothing and saves nothing as asked; a day's check that found a newer version not asked about is made
      again at the next start; a version asked about - or any newer one found earlier when the check at start is
      off - opens the launcher on "New version ... is available" with Download, which checks the release first and
      then downloads it. `UpdateAsked` is written only once the question was shown and answered. The line's Download
      ends in "Version ... is downloaded. Install it now?" (it used to leave Run Setup alone); a download the player
      asked for that fails says so in a box, and Download tries again. A question that comes while a box of ours is
      open waits for it. `update_check.cpp`.
  568. Editor, the game's levels (GitHub #11; the maintainer's answer: as the game's developers did it): Mission settings'
      MISSION page has TEST AT: PLAYER'S / EASY / NORMAL / HARD - the level Run the level (Ctrl+R) plays the map at, so
      a map maker sees each level without going to the main menu. While the level runs inside the editor the script's
      reading of a player's level (`GetReg` of `Players\d<n>`, which `GetDifficulty()` of basefunctions.lgc asks) is
      answered with it: the game's hit points (InitDefault), its attacks (trainstact.lgc), the flies, a mission's own
      tests (l08, l10) and the map's ON LEVELS (569) and conditions (570) go by it. PLAYER'S: the main menu's level, as
      before. This editor's choice for the session: never in the map, never written to the registry; a match and a
      level played from the menus read the player's as they always did. `editor.cpp` (editor_test_level),
      `script_safety.cpp` (GetReg), `editor_mission_panel.cpp` (R_TEST_LEVEL); the six packs' strings.override.ini.
  569. Editor, the game's levels: ON LEVELS: ALL / NORMAL+ / HARD in the panel of a car (each its own) and of any
      object that is no unit, rail, region or crate - there from that level up; the label LEVEL: NORMAL+ / LEVEL: HARD
      beside it. The missions' way, never another: l08 makes two of the enemy's guns at each of its two posts on EASY,
      four on NORMAL, six on HARD, l10 one, two, three at its post - more on a harder level, never fewer, so "from a
      level up" says all of it. Kept as the triggers' mark (480) is: a command of the object's stack, {176, from, 0,
      "Levl"}, saved, copied and undone with the object (the history's value of the trigger mark, bits 15-16). In play
      LocoFix takes the marks out as the level loads; the script's first frame (main()'s `// <editor main>`, after
      InitDefault) calls `TriggerFire(-GetDifficulty())` - the extern 181 of the triggers, a negative number for the
      level, no new extern - and every object of a higher level goes: a car as RemoveCar takes it (no script event: no
      TRAIN DESTROYED, nothing counted), another as a trigger's GOES. A train whose cars are NORMAL+ or HARD is on EASY a
      shorter train: those cars go, the others stay where they stand, coupled as they were - a car taken from between
      two leaves those past it a train of their own, standing there (l08's extra guns are the end cars of their
      trains). A match plays as NORMAL on both machines
      (GetDifficulty's `#ifdef PVP`), so HARD things are not there. A map with none of it saves as before, byte for
      byte. An older game (beta.4 and before) refuses the script at compile; a save in its editor drops the level line,
      so the map is the same on every level from then on (the tip says so) until saved again in this version. Found by
      the stage's check: the messages the save itself gives (`mission_save`: saved without ON LEVELS, the triggers, the
      mines' chances, the arrivals, the car to bring, the rising water and the others) were at once written over by the
      save's own line ("saved as ...", `editor.cpp` save_map), so none was ever seen - only LocoFix.log had them. Now each
      also goes into that line and the SAVED box (`save_message`, `editor_mission.cpp`); a Run's copy keeps the status
      line's message as before. `trigger_mark.cpp` / `.h` (level, set_level, levels_fire), `restart.cpp` (remove_car_quietly),
      `editor_edit.cpp` (level_row, the labels), `editor_mission.cpp` (push_block, the triggers' block's extern line);
      the six packs.
  570. Editor, the game's levels: an arrival's WHEN and a factory plan's WHILE have THE LEVEL IS AT LEAST NORMAL / HARD -
      the runner's `MissionIf` 14, `GetDifficulty()>=n` (NORMAL in a match), in two lines marked LEVEL (the runner's
      marker byte \x07) which only a map whose arrival or plan asks it gets: every other map's runner stays byte for
      byte. EASY is not offered: "at least EASY" is every level, AT THE START. The help page 68 says the three pieces
      and that the game's missions 8 and 10 do it so. `editor_mission.cpp` (ARRIVALS_RUNNER, mission_conditions,
      level_word), `editor_arrivals.cpp`, `editor_factory.cpp`; `game/maps/edithelp68.txt` and the packs' pages.
  571. Mods: the switches of a mod's thing in a JSON file take `true` and `false` as `1` and `0` - `syncWithParent`,
      `ramHoldFire`, `freeShots`, `nightLight`, `spreadFire` (mod_fields.py `SWITCHES`, made into mod_fields.h and the
      object schema), as `mod.json`'s `everyMap` and a thing's `"palette"` always took them; before, `"spreadFire": true`
      left the whole mod out ("true where a value is expected"). Both make the same cell, so the merged data, the
      numbers and what a match compares are the same: test_mods.py `switch-words` and `switch-numbers` give one report,
      one `objects.res` and one number table by both loaders (`switch-alike`). Any other field still takes no `true`.
      And `logs\mods.txt` now says the five fields that said nothing, as their neighbours do: a gun's place
      (`gunAhead` ... `gunArc`, one line), `shotsPerShell` (how many shots a shell is, 1 to 64 as the game takes it),
      `freeShots` - each "no car's list of guns leads to it, so the value does nothing" on a gun no car's list reaches,
      as the game uses them only there -, `nightLight`, and `damagedPicture` (the type it is drawn as). `mods_merge.h`,
      `res_tool.py` `car_gun_lines`; MODDING.md (JSON, "A switch").
  572. Editor: a fog's strength (a tester's wish, and the suggestion "Fog density and level options", Planned). The
      region panel has a row FOG STRENGTH under FOG LOOK while the region has a fog - 0 .. 100 %, - / + by 10, Shift +
      click by 1, a click on the number types it (589's rule for every value; a number over 100 is taken as 100): 0 % no
      fog, 100 % as the missions' fogs and every fog made before (the range on the maintainer's word) -, and a lake's panel the same row for its fog. The strength scales the fog's colour as it is
      drawn, which is what a fog adds (LIGHTENS) or takes away (DARKENS). The panel's tens are drawn at a percent of
      their own (`fog_strength.h` `DRAWN`; a value between two tens on the straight line between them), measured in the editor's view (the game's 16-bit mode) on a test map with three fogs (a MIST over light water, a MIST on grass, a DUST darkening),
      1024x768 - the mean change of colour against no fog over each fog's rectangle, 0..255, their sum:

          panel   0    10    20    30    40    50    60    70    80    90   100
          drawn   0    11    21    31    40    50    60    71    81    91   100
          sum     0   6.0  11.5  16.2  20.5  27.1  31.6  37.9  42.7  48.3  53.6

      In play the game draws in 16 bits and a fog's colour reaches the screen in a few levels per channel: the grass
      MIST over the whole view (its mean change at 100 % only 12 of 255) moves by 0.1 .. 2.5 between two tens -
      steps that come in stairs of those levels, not in even ones (eleven shots of the same view at 0, 10 .. 100: no
      change from 0 to 10, then jumps of 0.2 .. 2.5); a map maker sees a thin fog grow in a few jumps, not at every step. The maintainer saw the steps in play and
      accepted them, 2026-12-23. A first
      try of 25 .. 200 % (never released) looked the same below 100 and too strong at 200; 101..200 was taken out on
      the maintainer's word. A map made before shows its fogs as before: the same map in the editor before this change
      and at 100 % after differs only in the water's own animated pixels (107 px; two runs of the old build alone
      differ by 361 there). RISES AT THE START and PULSES move the fog's top as before, at its strength. It is kept in
      the second byte of the region's flags (0xff00), which the exe never reads (no instruction of it touches that
      byte; it tests 1, 2 and 8, region_pulse.cpp 0x10, 0x20, 0x40) and no map of the game sets: code 0 is 100 %, so a
      map with no strength set, or set back to 100, saves byte for byte as before, codes 1..100 are 0..99 % and every
      other code reads as 100 %; a game without this change shows every fog at 100 %. In a match the strength is the
      map's data that only the drawing reads: the step's hash (determinism.cpp) takes an object's own flags (+0x28),
      not a region's (+0x7c), and both sides have the same map file anyway (the handshake's map hash is the whole
      file); the released v0.2.15-beta.4, which has none of this, draws such a map's fogs at 100 % (seen on w572a /
      w572c in its editor). Not checked: a match. Another fog chosen keeps the strength, NONE clears it. One step of
      the history. `fog_strength.h`, `fog_buffer.cpp` (the Graphics_DrawFog hook), `region_pulse.cpp`,
      `editor_edit.cpp`, `water_layers.h`, the packs' strings (all six languages), the guides.
  573. A test version is offered the newer test versions without "Include pre-releases": a build whose own version is a
      pre-release (or a build after one's tag) asks for the list of releases whatever the box says, so a player on a
      beta hears of the next beta - up to now, with the box off (as Setup leaves it), only of the next stable release
      - and of the stable release that holds it (v0.2.15 is above v0.2.15-beta.N). The box then shows ticked and
      greyed; `UpdatePrereleases` keeps the player's own choice, which a stable version goes by again. A stable build
      and dev are unchanged. `update_flow.h` (test_build, list_of_releases), `update_check.cpp`;
      `tools\test_update_flow.py`.
  574. The cheat keys' build mode (Shift+B): the mods' box lists more than vehicles - after the mods' vehicles (as
      before: their digits stay) their mines (a type taking 086's events) and the rest of their units and creatures
      (GroupUnits), each in the mods' order; before, a mod's mine or robot could not be made there. Each is made as the
      game's list makes its kind: a mine the player's, as `t` (it took the type's army, the enemy's for a copy of 086),
      a flier 140 px up as `y`, a thing of the ground on it as `z`. The script asks the kind as `ModVehicle(-n)`: no
      number for a function of its own is free. `mods.cpp` `mods_build_things` / `mods_build_kind`, `dokeys.lgc.patch`;
      mods.md "The cheat keys".
  575. The cheat keys' build mode chooses the side of what it makes: the mods' box's line `0 SIDE: AS LISTED` (key 0
      or a click) turns AS LISTED, OURS, ENEMY, NEUTRAL, PIRATES, and every thing made after - the game list's letters,
      the mods' digits and clicks - takes that army; `T` stays the enemy's mine. Held for the level in play (the
      script's variable: a new level, a restart, a new start begin at AS LISTED). The box shows with no mods' things
      too ("MODS: NONE"), for the line. Before, only the mine had two letters and everything else came in its own
      army. `dokeys.lgc.patch`, `mods.cpp` (the page's name carries the side), the six language packs
      (`build_mode_side*`, `build_mode_mods_none`); mods.md "The side", GUIDE.md. And the build mode's clicks and keys
      are its own: a click on a box's line, or on the map while the boxes are up, no longer also selects, deselects or
      orders the selected train, a right click no longer sends it, a digit no longer chooses a bar slot - the script
      marks the frame (`BuildTook`) and LocoFix clears its clicks and key before the player's input, with the game's
      own functions its menu uses, until the buttons are up. `mods.cpp` `HandleInput_build`, `determinism.cpp` `det_script_int_at`; mods.md
      "Its clicks are its own". The box's pages are written with `mods\` made first, so a game folder with no
      `mods\` at all has the box too. Checked in the game: the eight armies of the things made (the side line by key
      and by click, the digits, a letter, `T`) and the mines - an engine drives over its own side's mine and the
      enemy's goes off under it; a fight with an enemy car or robot, and the pirates' side, not checked.
  576. The cheat keys' build mode's box is the developer tool (the maintainer, 22.12: in the style of those popups,
      not the editor's): a group line under its title turns FUNCTIONS, VEHICLES, UNITS AND CREATURES, FLAGS AND
      CRATES, EFFECTS and WRECKS, each with the game's own kinds (the game's `editor\palette.tsv`, named as the
      editor's palette names them in the pack's language) and the mods' ("(MOD)"), 24 to a page; a thing's line or digit starts placing - each left click on the
      map makes one, in the side chosen, a right click or Esc ends, Shift+B reopens the box at its group and page -,
      its clicks kept from the game as the boxes' are; FUNCTIONS has the cheat keys' actions as lines (money, repair,
      explosion, win, damage the enemies, the other side, the big train, the AI text) with their keys shown, the keys
      and the lines calling the same script functions - but the explosion: the key x is the game's own Explode() at
      the pointer, the line CheatExplodeAt at the point Shift+B was pressed at. The game's list and its letters stay as they were. Not in a
      network match: `DoKeys` returns there, and the tool's entry points return at once under `PVP` whoever calls
      them. `dokeys.lgc.patch`, `mods.cpp` (the groups, the pages, the placing box; `ModVehicle(g*10000+k)`), the
      six language packs (`build_mode_title`, `build_mode_g_*`, `build_mode_f_*`, `build_mode_placing`,
      `build_mode_place_keys`, `build_mode_of_mod`; `build_mode_mods*` gone), `test_script_view_vars.py`; mods.md
      "The developer tool (576)", GUIDE.md, PRZEWODNIK.md. The box's line under the pointer is drawn lighter (the
      rows, the group, side and page lines; `mods.cpp` `mods_build_hover`, `zoom_view.cpp` `draw_box_hover`); the
      game's own list beside it is not. Its pages and placing boxes in `mods\.merged` (`shiftb_mods*`, `shiftb_place*`)
      are left out of a match's comparison of the merged mods' files (`mp_files.cpp`): written as a single game's
      Shift+B opens them, they refused a match where only one player had them.
      Checked in the test rig (1024x768 and 1920x1080, Polish): every line of the five groups made once by the script
      (85 things with the stand-in mod's, none refused, no script error); by click the game's and the stand-in mod's
      flag, crate, fire and wreck, the right types; the groups' names in the pack's language; the line under the
      pointer lighter in the game's own screenshot; Esc ends placing with no menu; a restart of the level from the Esc
      menu leaves none of the things and Shift+B opens at VEHICLES, AS LISTED. In a match: side B's script calling the
      tool's entry points got 0 and made nothing (5250 steps the same); a match where only the host had a page and a
      placing box in `mods\.merged` started (5632 steps the same, the test waiting for the merged files, 603), where
      the build before refused it ("only here mods\.merged\shiftb_place1g1s0.txt"). Not checked: the FUNCTIONS lines
      other than MONEY one by one, the tool at interface x3, a mod with more than 24 kinds of one group on a real map.
      In a zoom view the box's clicks missed and its bar was not drawn: the script's `MouseScreenX()` / `MouseScreenY()`
      (LocoFix externs 222 / 223) and the bar read the engine's cursor, which is in the zoomed view's pixels there,
      while the box is laid out in the window's (`ScreenX()` / `ScreenY()` give the window's size in a zoom view). Both
      now take the window's cursor in a zoom view (`zoom_view.cpp` `zoom_view_script_cursor`, `mods.cpp`
      `script_cursor`); without a zoom view the engine's, as before. The only script calling them is the box's
      `BuildModClick` (`dokeys.lgc.patch`), which needs the window's pixels; the game's menus read the cursor through
      `GetScreenInputX/Y`, not changed. In a match the values are each machine's own, as they were, and no shipped
      script feeds them into the game's state (`BuildModClick` returns at once under `PVP`). Checked in the test rig:
      without a zoom view `MouseScreenX/Y` logged at seven cursor places the same on the build before and after;
      zoomed in two steps the build before drew no bar and a click on VEHICLES' line 12 opened nothing, the build after
      drew the bar on line 3 and opened line 12's placing box; the build after, zoomed in, zoomed out, at interface x2
      (1920x1080) and x2 zoomed in: the bar on the line under the pointer, line 12 opening its placing box and a click
      on the map making vid 35, line 2 making vid 10, the group line turning to UNITS AND CREATURES, PgDn to its page 2,
      the bar on its line 1 and a click on it and on the map making that line's vid 1307 (the stand-in mod's). Known, not a fault of this change: at interface x2 the box is drawn 1:1, not
      doubled (whether it should grow with the interface is a question to the maintainer); the bar sits on the box as
      drawn.
  577. An update finds the original Locoland without Steam's registry, and says so when there is none: Setup builds
      the game anew from the original copy, and found it only through Steam's registry - after Steam was moved,
      reinstalled or its registry lost, an update started from the launcher opened on an empty "Locoland in Steam"
      field, listed Steam's language downloads and stopped at Update with "not found in Steam". The install's record
      (`OpenLocoland.json`) now keeps the copy it was built from - found or chosen by hand - and whether it was taken
      with "install as it is"; when the registry names none, the window, `--silent` and `--auto` take that copy if
      it still is one Setup can build from (the game's files, the original Steam.exe, files ours fit; never the
      install itself), and the log says where it came from. Where neither leads to a copy, an update says so before
      anything is changed - the current OpenLocoland is unchanged and still plays (Play), to update install Locoland
      in Steam or choose its folder - and lists no Steam downloads. `installer.py` (steam_folder, usable_steam);
      `tools\test_steam_folder.py`.
  578. A mod's new type knows the game's type it was made from: the field `countsAs` (kept beside the record, as
      `carRole`), which a JSON thing's `"base": "game:N"` gives it by itself - also through a base of the mod's own or
      of a mod it depends on - and a table row can write. A script asks `GetVid(nvid, VID_BASE)` (131, defined beside `MOD_BASES` below):
      a game's type gives itself; a car with a role gives the role (45, 85); a new type its `countsAs`, except 45 / 85
      (a copy of either without `carRole` is a plain car to the engine, so to the scripts too); else 0 - a type made
      from nothing (a table row with no `countsAs`: the example mods gear-car and mortar-test); -1 a number from 1300 up
      that no type has. The new types' values
      go into `mods\.merged\bases.tsv` for a network match. Not counted among the report's values (a base gives it to
      every copy). `car_roles.cpp` (car_base), `mods.cpp` (write_bases), `mods_merge.h` / `res_tool.py` (the base's
      rule, counts_as_of); mods.md "What a new type counts as".
      The game's lists take the new types: a level whose mods add a type compiles with `MOD_BASES`
      (`maps\script\mod_bases.lgc`, a comment, opened as `mods\.merged\bases.lgc` then), and InitDefault's `ModLists()`
      (armies.lgc) puts each new type after the game's types it counts as in the lists of constants.lgc - a side's units
      (ARMY0 / ARMY1_NVID_ARRAY), the points (SCORE_NVID_ARRAY, with that type's weight), the hit points by difficulty
      (DIFF_NVID_ARRAY); a mod's car that counts as nothing goes into both sides' lists. Each list has room for 95 (79, 76, 63, 67 new
      types after the game's own); a type past that is left out of that list, never written past its end, and named
      in `logs\mods.txt` (`mod_lists.h`, `tools/test_mod_lists.py`). So a mission whose enemy has only
      a mod's train is no longer won after 5 s (the sandbox's main and the missions copied from it: `!NoArmyUnits(1)`),
      a player with only a mod's train no longer loses after 5 s (the editor's goals block too: `PlayerUnits`), the new
      template's map ends when such an enemy is beaten. What a player sees change with a mod that exists today: a mod's
      type made from one of the game's (a JSON `base`) now gets that type's hit points by
      difficulty (easy / hard, as the game's car) and a row and points in the end table; a type made from nothing (the
      example mods gear-car and mortar-test: table rows) gets nothing new, except a car, which now counts as a side's
      unit. `GetVid`'s counts are left each type's own: the scripts that compare a count with the units they find by the
      number (towers, fountains, the factory, the planes, the mines, the fort's guns) would miscount a mod's type.
      Without a mod's new type or role nothing changes: the lines stand in `#ifdef MOD_BASES`, `VID_BASE` is defined
      only there too; every level compiles as before but for ArmyVidBase (below), which armies.lgc has outside `#ifdef`:
      +54 bytes of bytecode and one symbol more (the function; its locals are not symbols), the defines' count the same
      (the 20 missions without mods, against the build before). `armies.lgc` (ModLists), `constants.lgc.patch` (also the en and pl packs' own), `initdefault.lgc.patch`,
      `mod_bases.lgc`, `mod_lists.h`, `mods.cpp` (mod_bases_file, bases_left_out), `options.cpp`.
      The enemy's plans take them too, also under `#ifdef MOD_BASES` / `#else` the line as it was: a mod's locomotive
      made from 5 or 10 is a locomotive to the computer's trains (TrainHasUnitVid, CountNVidInTrain - which trains are
      rebuilt, joined, sent alone; trainstactfunctions.lgc's train handle moved to its locomotive), a car with the
      repair car's role mends and lays mines (TrainHasWoundedRepair, trainstact.lgc's mines), and FIRES AT A POINT gives
      the order to a mod's locomotive as to the game's (OrderSalvo, VID_BASE; VID_ROLE as before without a mod's type).
      `ai_functions.lgc.patch`, `trainstactfunctions.lgc.patch` (and the en and pl packs' own), `trainstact.lgc.patch`,
      `editor_mission.cpp`.
      "Has the player a train" counts a mod's locomotive: `ArmyVidBase(nvid, army)` (armies.lgc) is ArmyVid's count
      plus, under `MOD_BASES`, the new types whose base is nvid (kept by ModLists). The editor's arrivals ask it
      (ArrivalTrains: THE PLAYER HAS NO TRAIN, fewer / more trains, the enemy's trains; NO LOCOMOTIVE AND A FACTORY OF ITS
      OWN), and so do the template's and the sandbox's reinforcement. Before, a player with only a mod's train got the
      arrival "when the player has no train" and the reinforcement at once. ArmyVid stays each type's own count (the
      lists' walkers would count a mod's locomotive twice). ModLists keeps every new type with a base for it (room for all
      748, not the lists' 95: a locomotive numbered after 95 based guns and looks is still a train). A map saved by an
      earlier editor keeps its block (ArmyVid, FoesVid) until it is saved again in the editor or run from it (the runner is
      written then, never as the game starts a map). The game's own missions keep their line; MODDING.md says the
      line for a map's own script. `armies.lgc`, `editor_mission.cpp`, `map_tool.py`, the sandbox's and the template's
      scripts.
      Not checked: a wave coming in on "the enemy has fewer than n trains" - in the test map its condition held
      first when the enemy's mod train was destroyed (40 s; the build before: at 1 s), but its train waited on the entry
      track it shared with the first arrival's train.
      Then: a map the editor saves with arrivals compiles in v0.2.15-beta.4 again. The runner's lines (`editor_mission.cpp`)
      and the template's and the sandbox's arrivals and reinforcement use `ArmyVidBase` only under `#ifdef ARMY_VID_BASE`
      (armies.lgc defines it), else beta.4's own lines (`ArmyVid(5,army)+...`, `PlayerVid(5)+PlayerVid(10)==0 && ...`):
      in beta.4 such a map stopped at "Undeclared identifier 'ArmyVidBase'" and ran no script. v0.2.14 is not the aim -
      its editor writes no arrivals. Checked in the rig (the box, the published beta.4 beside the build, the map p499 with
      six arrivals of conditions 1, 2, 9, 10, 11 and a stand-in mod locomotive as the player's train): saved by the stage's
      editor, beta.4 logs `!!!ERROR!!!LOGIC 'maps\p499\p499.lgc' line 308: 0 Undeclared identifier 'ArmyVidBase'`; saved by
      the fixed one it compiles and its arrivals 1, 2, 3 and 5 come (12 - 46 s); saved by beta.4's editor, then by ours, then
      by beta.4's again, each compiles in the other and the arrivals come. In this version the fixed build and the stage's
      give the same bytecode size and the same arrivals at the same times (1, 6, 2 at 12, 38, 53 s - beta.4 also sends 3
      and 5, the "no train" conditions: it does not count the mod's locomotive). The other calls the editor writes that
      beta.4 lacks: extern 181 TriggerFire (beta.4 says "Unknown extern" and plays on); MOD_BASES / VID_ROLE / VID_BASE are
      under their #ifdef. Not checked: v0.2.15-beta.3 and older.
  579. A mod's types take the 74 icon places all mods share only when the editor's palette offers them (and so the
      factories); a type left out - a car's gun or extra gun, its damaged look, its wreck - shows the icon of the first
      offered type of its mod that leads to it (linkNvid, nextGun, damagedPicture, an animation's childNvid, at any
      depth), through its weapon's iconFrame (a copy of the weapon where it was the game's or showed another frame: the
      same bytes, so a gun fires as before); one nothing offered leads to keeps its weapon's icon, and a type with weapon
      0 (a light) gets no copy. A car that shows its gun's icon gets that frame on its own weapon too: below half its
      life the train's panel showed the car's own weapon's icon, the game's bare platform. Before, every new type with a sprite took a place: a train mod of four cars with their
      guns, damaged looks and wrecks took 35, now 4; night-lamps 2 -> 1, a car with two guns and a headlamp 2 -> 1, a
      test mod with one part of each kind 7 -> 2; 72 filler types + night-lamps + a car ran out at the car before (lamp_lit took the last place)
      and give the car the last place now. The made icon also draws a gun linked ahead of the car's middle ahead of it:
      linkOffsetY was taken the other way round (checked against the editor's drawing of a car with its gun 25 px ahead
      and one 25 px aside, direction 193). Tried in the game: the car's made icon in the factory's panel, built from
      it; two of the cars behind an engine under fire, at 20-50 % life, selected and uncoupled - the panel shows the
      car's icon at every life (the game's platform below half before the own weapon's frame); LocoFix.log "... shows the
      icon of ..."; a two-game match with both armies' cars on the map, the same world hash at all 14 checks (53 s). `mod_icons.h` `plan_icons`, `icon_layers`; `mods.cpp`;
      `tools\test_mod_icons.cpp` (the palette's rule, the shared list); mods.md, MODDING.md "What a mod cannot do".
  580. Editor: the train types 81-84, 86-88, 91-94 and 96-98 are kept for the maps' authors, the numbers promised to the
      map makers on 2026-12-22. A train of the editor's own (an arrival's or a factory plan's cars that are no template's)
      gets a type of its own, `int this_trainNN[]` in the editor's block: x4, x6, x7, x8 of its kind's ten, then of the
      next tens round, never 4x (the AI's helpers). Until now the round went on into 8x and 9x, so a fifth train of one
      kind took 84 (and on to 86-88, 94, 96-98) - a number an author may have declared above `// <editor>`, and the same
      name twice ends the script's compile. Now the round skips the 14 (`train_types.h`: AUTHORS, editor_type, kind_of
      moved there from `editor_mission.cpp`): 28 types for the editor's own trains. `tools/test_train_types.py` (in the CI)
      fails when the editor could give one of the 14, a 4x or a type the game's scripts declare, or one twice.
      MAP_RULES.md, the guides: declare own lists above `// <editor>` with those numbers, never refer to a number the
      editor gave (it is given anew at every save). The rest (`editor_mission.cpp`): the numbers a script declares
      itself outside the block (`author_types`; not one the game declares or a template's - the sandbox's own cars of
      0, 1, 10, 11 are read and written as before) are read before the mission (`mission_load`), so a plan or an
      arrival of type 81 keeps its cars - before, one save made it a lone locomotive of the editor's number 4 (kuro81).
      The save takes those numbers as used before its first train and gives a train of the same cars that number with
      no list written; so a script an older editor saved with the author's 74 twice ("int redefinition", the map not
      started - kuro74) is mended by one save (the editor's train gets 76). When all 28 are taken the save writes no
      script and names the trains (MsgTrainTypesFull; before, a second `this_train0`). Check the track names a number
      the script declares twice, or an own list of a number the editor gives (MsgCheckTypeTwice, MsgCheckTypeEditors).
      `tools/test_train_types.cpp`: an author's 74 is passed by, `editor_gives` knows the 28. Checked in the game (with
      the train routes of 493 in the build): kuro74 as an older editor saved it - Check the track says this_train74 is
      declared twice, one save writes the editor's train as 76, Run starts, from the menu the plan's type 76 is queued
      at 10 s; kuro81 - after a save plan 1 stays type 81, from the menu it comes with its cars 25,5,45,25; a map with
      all 28 numbers declared - the map saved, its script byte for byte as it was, the trains named in the status
      line and the SAVED box; a train with a route through two points (DRIVE TO), turned to the enemy, whose cars an
      author's this_train81 has - saved as type 81 with no list of its own and the route's columns, it drives its
      route in Run and from the menu; the three new texts on screen in the Polish and German packs at 1024 x 768. Not
      checked: the texts in the Czech, Hungarian and Russian packs on screen (the language check only); an arrival
      of an author's type made in the editor by hand.
  581. The unit bar draws the factories first (GitHub issue #23 point 7: "When there are multiple factories, they
      should be added to the complete left"; the maintainer chose to change the drawing only). The engine gives a
      factory slot 0 when it is free and otherwise, as every train, the first free slot (`Player_AddBarUnit`, engine.md
      "Panels"), so a factory captured during play stood among the trains. Now the bar draws the factories (stations
      too) in their slots' order, then the trains in theirs, then the empty slots; each place keeps its slot's own
      digit, which is still the key that selects it, and a click on a place selects what it shows. Nothing of the
      slots, their numbers or the units changes - only where the bar's objects are drawn (`bar_order.cpp`, called from
      `depot_rows.cpp`'s Player_SetPanel and Player_UpdateStateBar hooks, `status_bar.cpp` when the bar is built or
      given up, `frame_limit.cpp` forgetting the order as a level loads; the click in `interface_scale.cpp`
      `slot_entry`). The objects moved are the interface's: a map saved from the editor and a match's state and hash are
      as before. A factory the engine leaves off a full bar stays off. The cars' panel and a factory's list keep their
      own order. Checked in the game: at 1024 x 768 and at 1920 x 1080 with the interface twice as big, a factory in
      slot 8 behind seven trains is drawn second, digit 8 on it; keys 0-9 select what they selected before, the same as
      the build without the change; a click on a drawn place - its icon or its digit's corner - selects what it shows, a
      click on its hp line nothing (as before); the flagman's marker stands under the drawn place; the order is laid again
      after a train is moved to another slot, and after seven RESTART MISSIONs in one game start; a two-game match with a
      reordered bar on both sides kept equal hashes. Not checked: Ctrl+digit on a real keyboard (shown only with keys
      sent to the window with Ctrl in its keyboard state), the interface three times as big.
  582. Lists of unit types longer than their cells show a page and say which part ("1-18 of 32", `ListShown`): the
      editor's factory BUILD LIST (two rows of 9) offers every mod's car, not the first four - the palette's arrows in the
      button bar, the wheel while the pointer is over the cells, the mark above the title; a held [+ CAR] (Arrivals,
      a factory's entry) keeps to two rows with a band above them - its arrows turn by the pointer resting on one, the
      wheel over the strip too. Before, the BUILD LIST stopped at 18 types and the held strip grew upward over the panel's
      title. The wheel elsewhere keeps its zoom; the page is a view only (not in a map, save or match); the game's units
      keep their keys. Without mods nothing of it is drawn: the panel and the held strip are the same to the pixel as
      before (only the map's blinking lamps differ). Tried in the editor with 18 mods' cars (32 types): the arrow, the
      wheel over the cells and over the strip, the pointer resting on the strip's arrow, the wheel below the panel (the
      page stays), the wheel zooming the map once the panel is shut. `type_list.h`, `editor_factory.cpp`, `editor_rows.cpp`,
      `editor_panel.cpp`; help page 69 "LONG LISTS OF UNITS"; `TipListPages`.
      In play a factory's list longer than its two rows (20 cells) shows 20 at a time: the page's first ten in the
      engine's row, drawn as `Player_SetPanel` draws a cell, the next ten in the second row; the palette's arrows beside the
      rows, "21-32 OF 32" above them in the objectives' font (capitals: the price's font has figures only); the wheel over
      the list turns the page and the zoom takes nothing of it - anywhere in the box round the page's cells and arrows, the
      seams between two cells too, where the menu's hover is none; notches that reach the zoom after the frame are handed
      to the list (`factory_list_wheel`) and the next input turns the page; beside the list the wheel zooms as before. A
      later page shorter than 20 shows empty places, and a click on one builds nothing (the engine would count it as the
      list's place by its x). A click on a cell of a later page goes to the engine with the
      factory's list seen from the page's first unit for that one call, so the engine builds the cell's unit as ever and a
      match's command names the type (ACT_BUILD_UNIT), never the cell or the page; a click while the list has just changed
      (a unit come or gone this step) is left out - the panel is made again at the end of that frame. F1-F12, `[` and `]`
      build their units on any page. Before, units past the 20th had no cell and could not be built at all. The Vehicles
      palette's page now says which part as the other lists do ("13-24 of 40", `ListShown`, was "2 / 4"); Hungarian
      `ListShown` "%d-%d, összesen %d" (the objectives' font has no "/"); `tools/check_lang.py` checks that text in
      capitals, with figures for its %d, against the objectives' font of every pack (a "/" back in Hungarian's is
      reported). `depot_rows.cpp`, `zoom.cpp`.
  583. The launcher's Mods line no longer shows two mods' shared type names in red: two mods with new things of the
      same type names (two engine mods that both have a `loco`) are both in the game, each under its mod's name
      (`a:loco`, `b:loco`), and only a map's script that asks `GetModVid` for the bare name finds neither -
      the red "same names in two mods: 2" read as doubled mods. The count is said after the names in the line's own
      colour, as "pairs of mods with a shared type name: 2" in all six packs (the pairs, as
      `logs\mods.txt` has a warning for each), and is the first thing left out when the line
      is short; red stays for mods not loaded and zips not taken. The warnings stay in the mods window and
      `logs\mods.txt`. Left out: red only when a map's script really calls `GetModVid` with a shared bare name.
      `mods.cpp` (status_text), `lang\*\language.ini` (mods_same, mods_same_short).
  584. The build no longer keeps a file of the target whose content differs from the one it should copy when both
      have the same size and the same date: a folder filled again from another build's copy that kept the dates
      ran the other build's file, a script among them. A file is now kept only when its bytes are the same, which
      reads the kept files once at every build; a full build over an existing target took about as long as before
      (50-60 s with the machine busy, the reading within the noise). `tools/build.py` (copy, same_content);
      `tools/test_build_copy.py` checks it (four cases) and runs in CI.
  585. Mods: `"nightLight": 2` - a light that is the game's ordinary light by day and, as the map darkens, gives back
      what the night took (a floodlight, a headlamp on all day); a picture with 2 is always drawn. Each channel gets the
      more of the two, with no step at the street lamps' limit, the levels rounded down so that the passes never give
      more than the night took. Before, a 2 was read as 1 and drew nothing by day. `nightLight` 1 is drawn exactly as
      before: nothing until the street lamps are lit, the levels rounded to the nearest. A picture with 1 now takes its
      shadow along while it is hidden, and a texture picture with 1 (the star 583) is hidden by day as a sprite was
      (the third draw slot, `GroundVid_Draw`). Another value than 1 or 2 is named in `logs\mods.txt` and the thing drawn
      as without the field; the mod's report line says which value it has. `mod_looks.cpp`, `mirrored.cpp`,
      `view_culling.cpp` (`shadow_visible`), `mods_merge.h` / `res_tool.py` (the report's line), `mod_fields.py`, the
      schema; `tools/test_mods.py` cases; MODDING.md, mods.md "Lamps at night".
      Checked in the test rig at 1024x768 with a stand-in mod (lights with 1 and with 2, a `P_DblLight` light with 1, a
      glass with 1), the build before (the stage with 582) against this one on the same maps. Every light with 1: by day
      and at dusk the same to the pixel in three runs each; just above the lamps' limit two of three pairs the same to
      the pixel (each build gives the middle's red 92 in some runs, 96 in others), by night the middles within what one
      build gives from run to run (the lamp flickers); on a rainy day the
      middle's red 71 in both (88 with a first try of this change, which drew 1 by the smooth rule of 2), the
      `P_DblLight` one at dusk green 98 in both (106 with that try). With 2 by day the middle's red 93 before (read as 1)
      and 167-174 now, on a rainy day 68-69 and 122-126, by night 74-75 and 126-132. The cost, the frame's median in ms of
      three alternating runs each with 1, 20 or 100 lights in view at night (the game's light 311 / `nightLight` 1 /
      `nightLight` 2; the rows of 1 and 20 measured on the first try, the row of 100 on this build):
  586. The packs' own letters (the maintainer, 2026-12-22: "fix the languages"). Polish: our texts were written without
      the Polish letters, as the Polish edition writes its interface (its `strings.ini`: none in 248 texts, while its
      missions and menu pages have them) - yet every font that draws the game's texts has all 18 (font8x13, its light,
      Mousetips, font5x5; Objectives and MainMenuTitles the 9 capitals, and they draw capitals only). Now with them:
      1681 lines of `lang/pl/game/strings.override.ini` (the editor, its windows, our menu and match texts), the help
      pages (page 50 had lost its letters as "?") and the note of `mods\textures`; each corrected value with its letters
      taken off is the old one byte for byte. The editions' own texts are not copied into the repository: a word map,
      `lang/<code>/letters.tsv` (the edition's word as it writes it, a tab, the word with its letters; whole words, each
      case form its own line, a phrase where a word takes two forms), is applied by `languages.install` to the
      capture's `strings.ini` when a pack is built on its own language's capture - 94 Polish words (USUNIETA
      -> USUNIĘTA, KOTLOWY -> KOTŁOWY) and 26 German ones (the German edition writes
      AUSWAHLEN, ZURUCK, zuruck, loschen). German: our FUER, ZURUECK, GROESSE, OBERFLAECHE written FÜR, ZURÜCK, GRÖSSE,
      OBERFLÄCHE. `check_lang.py` checks the letters the map writes against the fonts of their places and a message
      (`[Messages]`) against font-Objectives as well; `tools/test_letters.py` (in the CI): a map holds only words with
      their letters, writes nothing but letters and only into values, and - with the captures - leaves no word of
      its own unwritten, printing the capture's words our texts write with letters that the map lacks. The developer
      menu's font (shiftb.bmp) has no ż, Ś, Ź: left as it is. The editor help's contents (and its search's list)
      cut a long page title at a word and showed what was left as if it were whole ("TURNING: R, E AND", "WINDOWS: ROUND
      BUTTONS,"; every pack): a cut title now ends in "..." after its last whole word that leaves room for it, a comma
      or colon before the cut dropped (`editor_panel.cpp` wrap_cut). Czech: the fan translation's tip of mission 11
      (`l11\brief3.txt`, shown where the Czech edition is not captured) was still English; now Czech. Looked at and
      left: the Hungarian objective of mission 1 fits a 1024 px window whole; the Czech credits pages (53, 521-525) are
      names. At the end of the line (2026-12-23) the texts the other changes had added meanwhile were given their
      letters the same way - the routes, plans, view walls, limits, mods' colours, the day's length, the car preview,
      the triggers; of 636-643 TipTarget, MsgPlanNone, MsgOrderPostsOver, with HintRegion, StatusRegion, MissionDayNote
      and help page 60 (CtxColourMod / MsgKindColourMod need none). TipTarget's sentence added in English to cs, de,
      hu and ru followed the old text without a full stop: given one; the English sentence itself is left for the
      collective translation at the end. The palette's header still gives way to the pages' band of a search with
      hundreds of results in Polish (WSZYSTKIE OBIEKTY: 378 px, the strip holds 354) - kept so. The CI holds the
      branch's two steps beside the stage's 51 (53 run: lines).

      | lights in view | 311 before / now | 1 before / now | 2 before (read as 1) / now |
      |---|---|---|---|
      | 1 | 2.2 / 2.2 | 2.7 / 2.9 | 2.6 / 2.8 |
      | 20 | 5.5 / 5.0 | 14.2 / 14.0 | 15.7 / 16.5 |
      | 100 | 20.3 / 22.2 | 76.2 / 75.1 | 58.1 / 82.0 |

      The one to watch: 100 lights with 2 in view at night, +24 ms a frame (the first try: +11), against a spread of
      17-26 ms between runs of one build (the ordinary pass drawn first, then the passes of the night). Not tried: a network match (the drawing
      only, no state changes), a light with 2 on a car in a mission.
  587. Mods: damage by target (`damageVs`). A type that explodes - a shell, a rocket, a thing whose death hurts around
      it - does its damage times a number to the targets it names: a class (`class:B_Unit`), one of the game's types
      (`game:104`), a type of the mod or of one it depends on; 0 to 100, three decimals at most, 32 targets at most. The
      target's own type counts first, then the game's type it counts as (578's `countsAs`), then its class; any other
      target takes the damage as before. JSON `"damageVs": {"class:B_Unit": 1.5}`, a table's cell `class:B_Unit x1.5,
      game:104 x0.25`; a mod may give it to one of the game's shells (`changes: game:313`). Counted in whole points, what
      a hit leaves over kept with the target for its next hit (1.5 on 5: 7, 8, 7, 8), so the two machines of a match count
      alike; that rest goes with the object and the level and is in the step's hash. `mods\.merged\damage.tsv` is
      compared in a match. Explosions only: ramming, the script's `ACT_DAMAGE`, lava and water are not changed. Without
      the field: no file, the hook gives the damage back as it came. v0.2.15-beta.4 leaves the field out with a warning.
      `damage_vs.cpp` (new), `factions.cpp` (the two ACT_DAMAGE hooks), `mods.cpp` (write_damage), `mods_merge.h` /
      `res_tool.py` (damage_vs_bytes, damage_vs_text), `mod_fields.py` (kind m), `determinism.cpp`, `script_refs.cpp`,
      `frame_limit.cpp`; `tools/test_mods.py` "json-damage-vs" (both merges alike, every wrong target or number
      refused); MODDING.md "More or less damage to some targets", mods.md "Damage by target".
      A hit made 0 (x0, or a small multiplier's first hits) is the engine's own hit of 0: `ACT_DAMAGE` (0x447430) calls
      `Object_SetHp` with the same hit points - nothing for a thing alive - and ends before the hit's animation, the
      script's event and the sound; it is still a hit to the armies' rules (factions.cpp's `note_hit` runs before, so an
      army that answers only whoever attacks it takes a grudge for it - meant: it was fired at).
      Checked in the test rig with a stand-in mod giving the game's tower shell 313 (damage 5) `game:256 x2,
      class:B_Unit x1.5, game:104 x0.25, game:265 x0, botown x3`, an enemy tower 110 ordered at each target: the robot 256
      lost 10 a hit, the unit 265 with `class:B_Unit x1.5` 7, 8, 7, 8 ..., the civil robot 72 (no entry) 5; a mod's type
      made from 256 (`countsAs` 256) 10 a hit; one made from 256 with an entry of its own (x3) 15 - its own wins over
      256's; the building 104 (x0.25) 1, 1, 1, 2, 1, 1 (it mends 1 now and then, which the hits do not change); 265
      under `game:265 x0` stayed at 225 for 50 s with its tower on it all along, not destroyed. The same map without the
      mod: 5 each. A match with the mod on both sides: no DESYNC, the hits the same on both. Not checked: a mine, a
      rocket's or a bomb's explosion (the same two calls; only the tower's shell was fired).
      `logs\mods.txt` helps more (res_tool.py the same): a table's unknown column says the name it most likely meant
      ("no column damageVz in objects - damageVs?"; a JSON key had it for other capitals only, now both take the
      nearest name - one letter off for a name under 6 letters, two from 6 up, none when two are as near); a mod's WAV that is not 22050 Hz, 16 bit, mono PCM says what it is; a new
      type that can be hit with no `countsAs`, no `base` and no `carRole` says it counts as nothing in the missions'
      lists; a mod's new car whose gun fires more than a tenth slower than its reloadTime says how often it does
      (the gun is ready after max(reloadTime, FIGHT frames x its picture's step) and fires on the car's next picture
      step; the gatling-car example: 142 ms, as its author measured about 150). Checked by test_mods (case
      json-diagnostics, C++ and Python alike); the rate of fire measured in the rig with four stand-in cars (142 / 284 /
      120 ms said, 145 / 285 / 124 measured; a gun of 2000 ms: no line, 2008 measured). The report's checks read a WAV's
      first 64 KB and a picture's first 4 KB, each picture once a merge; a chunk size past what was read ends the look
      (a broken size could have stopped the loop: size_t is 32 bits in the DLL). A file that is no WAV is a warning (counted
      and coloured in the launcher's window of the mods: the sound is never heard); the other lines are not, and that
      window shows none of them.
      Not checked how another kind of WAV plays.
  588. `map_tool.py place` of a car (the class ENGINE: an engine or a wagon) no longer makes a map the editor dies on.
      It copied the car's data from another map (`--from`): that names the rail points its ends stand on and the
      cars of its train - the other map's. RailPos_Load (0x4354d0) finds no point at those coordinates and leaves
      the end on none, and the editor's next save of the map - Save, or Run the level, which saves - writes the
      point's x unchecked (RailPos_Save 0x435400 -> ResFile_Write -> fwrite -> memcpy at Locoland.exe+5B9CC reading
      0xE0, RailDot.x) and the game ends; a map made by `new` with one engine placed so did it, on a track of its own
      or not. `place` now puts a car on this map's rails - on the rail whose way passes within 12 px, turned the way
      nearer to `--direction`, its data made from the rails' own points and in a train of its own - and refuses a
      point off the rails or a map without rails; `copy` refuses cars (new ids would break their trains' links).
      The trains' code is one: the try-out map's generator now uses map_tool's `train_cars` / `car_data`, its map
      the same bytes (`tools/test_tryout_map.py` with a game folder). `map_tool.car_problems` lists a map's cars
      whose ends are not on its rail points or whose train's cars are not its cars - none on POLIGON or SANDBOX.
      Checked in the test rig: the reproducing map (one engine, VID 5) made again with the fixed `place`, opened,
      saved, loaded, saved again and Run the level - no crash. `tools/test_place_car.py` (CI), docs/dev/formats.md.
  589. Editor: every value of a row takes a typed number and steps lightly (paulevs on the Discord, 2026-12-22: "Why
      gamma edit step is 8? It makes impossible to get some values like 56 if your value is 72"; the maintainer: the
      steps were meant to be free everywhere, by lighter jumps). One rule for every row with - / + (all 81
      audited): a click on the number types it (the input of 479: Enter takes it, Esc leaves
      it, a number out of the row's range is held to it and the status line says so); - / + by the row's ordinary
      step, made lighter where it was too coarse to reach a value; Shift + click by the smallest unit - Shift is the
      finer step in every panel, as the object panel, Arrivals and the factory panel had it (issue #13); the keys
      (PgUp / PgDn, Ctrl+Shift+arrows) stay as they are; nothing saved or read changes, only how a value is entered.
      KIND'S COLOUR's OWN... rows first: RED / GREEN / BLUE typed (-254 .. +254), - / + by 8 (4 levels; 16 levels
      until now), Shift by 2 (1 level, the smallest the script holds), ALL the same - so +56 from +72 is two clicks or
      one number. The value is what the engine does to the channel on a scale of 256 (+N adds N, -N darkens by N/256):
      brighter as before, darker "-N" instead of the share kept ("72 %"), so one typed number covers both ways; an odd
      number is taken as the even one toward 0, and the status line says so. The Track tool's COLOUR row: below.
      `editor_vid_colour.cpp`, `editor_edit.cpp`; editor-ground.md "The colour of a kind", the guides.
      Mission settings: every - n + row's number is typed by a click on it (MONEY, WAVES, ATTACKERS, the fliers'
      HOW MANY, the pumpkins' AT MOST, the water's LEVEL FROM / TO and RISES AFTER / FOR, WITHIN, MINUTES, START
      MONEY, the PvP AFTER and AT MOST), each number taken one step of the history; a typed number may have one digit
      more than the row's highest (so 2000000 for MONEY is held to 999999 with the message, where five digits were
      the most before). TURNED ROUND: Shift + click was the big step on this window's rows (MONEY and START MONEY
      500, WAVES / ATTACKERS / fliers 5, the water's levels, AT MOST and MINUTES 10, the water's times 30 s, WITHIN
      50 px, the PvP AFTER 300 s) and is now 1, the smallest unit. Lighter plain steps: MONEY and START MONEY 50 ->
      10, RISES AFTER / FOR 5 s -> 1 s, WITHIN 10 px -> 5, the PvP AFTER 30 s -> 10 s; the others stay 1. The PvP
      units' icon corners stepped (+1 / +30 s, Shift the other way); a click on one now chooses the unit and opens its
      AT MOST or AFTER row's input. The tips with the steps in them are new texts in the six packs (MwTip...2).
      `editor_mission_panel.cpp` (`number`, `number_input`, `set_number`), `editor_rows.cpp` (the digits);
      editor-mission.md, the guides.
      The object's panel (its Shift was already the finer step, issue #13, and stays): SALVOS (1-600 s) and TIMES
      (1-99, while it is a count - WITHOUT END keeps its click) and a water's LEVEL (0-400) are typed by a click on
      the number; HEIGHT's LOWER / RAISE of an object and of a region go 4 a click and 1 with Shift (no Shift
      before), a region's SIZE 32 px and 8 with Shift (a light water's region by its tile either way). The keys
      (PgUp / PgDn 4, Shift 16, Ctrl 1) are as they were. `editor_edit.cpp` (`point_rows`, `context_rows`,
      `water_rows`); the guides.
      Arrivals and the factory's panel (Shift the finer step there as before; now on every - + row): an arrival's
      WHEN THE PLAYER PAYS and a plan's THE PLAYER PAYS go by 10 (50 before; 50 still the least), Shift 1; the
      arrival's POINT radius by 50, Shift 10 (as AREA; no Shift before); the factory's IN THE LIST by 10 s (30 s),
      Shift 1 s; the AI's RAIDS by 10 s (30 s), Shift 1 s, typed (m:ss or seconds; EACH ITS OWN is still the
      script's alone), RAIDS FROM 10 s, Shift 1 s (no Shift before), AGAIN AFTER and A RAID LASTS 5 s, Shift 1 s,
      ALL ATTACK typed. `editor_arrivals.cpp`, `editor_factory.cpp`.
      The rows above the bar (TURNED ROUND too: their - + had no Shift; now 1): every number there is typed by a
      click on it - GRID (4-256), SIZE, SPACING, STRENGTH, the bed's WIDTH and SIZE, the Place tool's HEIGHT (ABOVE
      GROUND -512..400, FIXED LEVEL), RANDOM HEIGHT's UP / DOWN (0-64), the Bridges tool's HEIGHT, the Water tool's
      rectangle LEVEL (0-400; Home still NEW) and the Track tool's COLOUR channels (as KIND'S COLOUR above: until now
      the one row of the colour not typed) - and - / + keep their step, with Shift 1 (a colour channel 2). A minus
      is typed first where the row goes below 0: until now the input took digits alone, so a colour channel's dark
      half (-2 .. -254) and a negative height could not be typed, only stepped to. `editor_edit.cpp` (`OptionItem`'s
      `input`, `option_number`, the drawing of a value), `editor_rows.cpp` (the minus); the guides.
      Every typed row has a real highest number, typed or by + (a number above it typed is held to it, with the
      message): until now 16 rows took any number up to 2 147 483 647, and the runner's tests add to some of them
      (STARTS: `t < 30 + order_wait[i]` overflowed near it). A time in seconds a day, 86400 (STARTS, REBUILT IN, the
      factory's IN THE LIST, the plan's time and EVERY, the AI's AGAIN AFTER, RAIDS, RAIDS FROM, A RAID LASTS); a count
      999 (AT MOST, REPEAT's times of an arrival and of a plan, ATTACK AT ONCE); money 999999 as MONEY (WHEN THE PLAYER
      PAYS of an arrival, a plan's number); ALL ATTACK's minutes 1440. A number read from a map above it is kept as it
      is: + leaves it, - and typing lower it. `editor_rows.h` (`ROW_*_MAX`, `step_capped`), `editor_edit.cpp`,
      `editor_arrivals.cpp`, `editor_factory.cpp`.
      Checked in the test rig, every row with the test's posted keys and clicks: each panel's typed numbers, a number
      above the row's highest held to it with the message, the saved map read back, Ctrl+Z after a typed number, and
      each row's Shift step with a posted Shift (the key's own message, which the editor reads besides GetKeyState:
      both are read the same way for a real key). Not made in a run: a real Shift held while clicking, and a real
      mouse click at all - test mode drops the real mouse (an attempt in the test rig showed it); real digit keys
      reach the game (the real keys' step of 492). The maintainer's own test after installing covers the real mouse.
  590. Editor: a placed object turned with R / E turns its parts with it (paulevs on the Discord, 2026-12-22:
      "rotating object on placement rotates it together with linked nVid, while rotating it after placement - not").
      The engine's Object_SetDirection moves a part to its new place but turns it only when it does not turn by itself
      (its type's rotateSpeed 0); a turret, the desert drier's fan (866) or a mod's turning part kept facing the old
      way. Yet the part is made at its parent's direction - in the placing preview and at every load (a map saves no
      part: Object_CreateLinked makes it anew) - so the map looked one way until saved and loaded, and another after.
      Now every part of the VID (up to four deep) faces the parent's direction after R / E, undo and redo, a drag, a
      mirror or a turned block, as the next load makes it - also a fort dragged with its guns onto a track of another
      way (its flag, 175, kept the old way there until an undo, a redo or a load); nothing in the map's file changes. In
      play a turret aims by itself from there, as before. `editor_edit.cpp` (`turn_parts` in `set_direction` and in the
      drag of a track object with its guns); editor-objects.md "turn".
  591. Mods: a type of a mod can have a colour of its own (`colour`). One of the editor's ready colours by name
      (`"colour": "dark stone"`, ash, sand, rust, moss) or three levels of red, green and blue, -127 to 127
      (`{"red": -40, "green": -40, "blue": -40}`; a table's cell `dark stone` or `-40 -40 -40`), the same in every army
      and under the map's light. A statue of a game's car picture keeps the game's cars as they are: the coloured type's
      picture is loaded apart (one copy for each picture and colour, spelled with `.\` in the merged objects.res), and
      the copies of the game's pictures may take 32 MB for all mods ("coloured pictures: n MB of 32" in
      `logs\mods.txt`). Left out with a warning, the mod still loaded: a colour on a unit, car or gun (the armies'
      colours; `own` in colours.tsv lets it), on a game's own type, and past the 32 MB; a value that is no colour does
      not load the mod. The editor's KIND'S COLOUR row says MOD'S for such a type and OWN... starts from the mod's
      levels; a map's own colour and script still win on that map. `mods\.merged\kind_colours.tsv` holds the colours,
      and a match's handshake compares it. Checked: `tools/test_mods.py` json-colour and json-colour-limit in C++ and
      Python alike, `tools/test_mods_limits.py`; in the rig (the box) with a generated mod: two carts of one game picture
      in rust and dark stone and a grey lamp beside the game's lamp, in the editor and in play; the row's MOD'S; a match
      of the map with the mod on both sides (no DESYNC), and with one colour's levels other on one side (refused, the
      file named); the released beta.4 loads the mod with a warning for each file's `colour` and nothing else. Known:
      the editor palette's icons take no colour (they show the picture's own). Not checked: a mod past the 32 MB in
      play.
      `mods_merge.h`, `mods.cpp`, `mods_limits.h`, `editor_vid_colour.cpp`, `level_types.cpp`, `tools/res_tool.py`,
      `tools/mod_fields.py`, `tools/test_mods.py`, `tools/test_mods_limits.py`, the six packs, MODDING.md,
      docs/dev/mods.md, the schema.
  593. A start with mods no longer makes the mods' icon and palette atlases and the shadows' copies again when nothing
      they are made of changed. Every start with mods made them all again (measured with 9 stand-in mods of 126 types
      the editor opened 19.5 s after the launcher's OK, 10-11.6 s without mods: about 2.7 s for the icons' atlases,
      3.5 s the palettes', 1.7 s the shadows' copies, while the files written were byte for byte the ones already
      there - published v0.2.15-beta.4 took the same 19.3-19.9 s, so the cost is an old one). Now the making writes a
      key, `mods\.merged\cache\key.txt` (a folder of its own: a match compares only the files at the top of
      `mods\.merged`, in every build since the comparison), and a start whose key still holds keeps them: the editor
      11.6-12.5 s, the menu 18.2-18.4 s against 26.6-37.6 s (the test machine with nothing else running, three starts
      each; checking the key's 358 inputs takes 0.35 s, writing it at a start that makes them as much). What they are
      made of is not a list kept by hand: while they are made, every file that thread opens to read, every file it
      asks about and every folder it lists through LocoFix.dll's own imports is noted (`mods_key.cpp` hooks the import
      table at the start and keeps the hooks for the whole game - each call checks one thread id; the C runtime is
      linked in, so fopen comes there too). A file read is kept with its size, time and a hash of its bytes; a file
      asked about, there or not; an environment variable read, by its value. Beside them: LocoFix.dll's own hash (a
      dev build too), the language, the launcher's Mods box and a hash of what the merge gave the making (the types,
      the icons' plan, the palette's rows, the mods and their folders) - a mod's table or a mod switched on or off
      reaches the key that way, and so do the folders the merge lists (a mod's `icons\`): the making lists none. The
      made files are kept by their size and time. A start compares the values, then the outputs (cheap: is each there,
      the same size and time), then each input by its size and time and, when those are the same, its bytes; the first
      that differs is the reason in `LocoFix.log` ("mods: the atlases and shadows made again -
      mods\ashgrove\vid\ashgrove_0.vid differs: its bytes (same size and time)"). Inputs by their bytes because a
      mod's picture copied over keeps its source's time; outputs by size and time only because nothing but the making
      writes them, and a copy or an edit of one changes its time - a file put there with its old time and size kept is
      not seen. What the making leaves in memory besides its files (each icon's note, the shadows' notes and the
      copies the game is given) comes back from the key's lines, so `LocoFix.log` and `logs\mods.txt` say the same as
      at a start that made them. No key is kept, and the log says why, when the making reads a setting (the registry,
      an .ini), lists a folder (the listing of `mods\` holds `.merged`'s own time), or when a file it read is not, at
      the key's writing, the size and time it had at its open (newer or older), or one it asked about came or went -
      its pictures may hold the state before; the next start makes them again. A start that makes them removes the key
      first and writes it last, through a temporary file and a rename, so a game ended half way leaves none; each made
      file goes through `<file>.<process id>.new`, so two games started from one folder at once never write into one
      temporary. Paths in the key are relative to the game folder (none outside it in a key of the 9 mods: 358 inputs,
      179 under `lang\`, 172 under `mods\`, 7 under `vid\`); the key is not in the problem report. Deleting
      `mods\.merged` makes everything again. `LocoFix.log` has one `start:` line when the menu or the editor first
      draws: the time from the process's start with the mods' parts (merge, icons, palettes, shadows, key, scripts)
      and the engine's, the launcher's open time left out.
      `tools/test_mods_key_imports.py` (CI, after the build) reads LocoFix.dll's import and delay-load tables
      (`tools/pe_imports.py`) and fails on a call that touches a file, a folder, the registry, an ini or the
      environment that is neither hooked nor allowed with a reason, on a DLL it does not know, on a hooked call that
      is delay-loaded (the hooks are in the import table only), and, in the sources the making runs through, on
      getenv, on a hooked function's address taken, on GetProcAddress, and on a pointer read from the game's own
      import table called outside the game-side hook it serves; it says how many calls are hooked (27), and a
      test-mode game's log says the same ("mods' key: 27 of LocoFix.dll's file and setting imports noted").
      Checked in the test rig (test mode, LOCOFIX_TEST_MODS_KEY=check: after every kept start the pictures are made
      again in memory and compared with the kept files and notes - every check passed), 71 starts with 8 stand-in
      mods of 55 types on the box: a cold start makes and writes a key, the next keeps (the same icon and shadow
      lines, the same mods.txt); each change below made them again with its reason and the start after kept: one
      byte of a mod's picture (its time), the same with its time put back (its bytes), a mod's picture dated a day
      ahead (made once, then kept), a mod's own icon added and changed, a mod's table, a mod off and on, a mod
      added, a mod's folder renamed and back, the game's own atlas picture changed and back, a language pack's copy
      of a picture appearing and going, the language, the Mods box and the maps-only mode both ways, a mod brought
      only by a map, another dev build of LocoFix.dll and back, an output deleted, an output cut short, the key cut
      in half, a key of another kind, `mods\.merged` deleted whole, published v0.2.15-beta.4 started over a folder
      with a key (it plays; the build after it says "mods\.merged\944pal.vid was changed after it was made"), two
      games started from one folder at once (both made, no temporary left, the next kept). The test switches:
      `die` ends the game after the first atlas is written (no key left; the next start "no key yet"), `touch`
      gives a mod's picture the time of now half way through the making and `older` replaces it by other bytes of
      its size dated a day back (both: "no key kept: ... was changed while they were made", then made, then kept);
      `0` makes them at every start. The import test was itself checked by planting a delay-loaded hooked call, a
      hooked function's address taken and a GetProcAddress in a source of the making: each failed it. An earlier run
      of the cases (cases13) started a dev build of beta.4's source over the key, not the published one; the run
      that counts (cases19) started the published v0.2.15-beta.4. A network match with one side warm (its folder
      copied to another path: kept) and one cold played 36 steps' hashes, all the same, and the cold folder's
      top-level `mods\.merged` files were byte for byte the warm one's. With 9 mods (126 types, one with damageVs)
      PERMAFROST played cold and warm: made, then kept, `damage.tsv` (written by the merge) the same size and time.
      Not seen: a change of an input that keeps both its size and its time between the making's read and the key's
      writing; a read made by another DLL from a file name (Windows' picture reader would be one - so the mods'
      own icon pictures are read by LocoFix first and given to it as bytes); a made file replaced by another with
      the same size and time. Not checked: a game folder on a network drive or with a short (8.3) name; a mod set of
      hundreds of types. `src/LocoFix/mods_key.cpp` / `.h` (new), `start_time.cpp` / `.h` (new), `mods.cpp`
      (make_outputs, made_of_hash, restore, check_kept), `mod_icons.h` (load_picture from bytes), `frame_limit.cpp`,
      `tools/test_mods_key_imports.py`, `tools/pe_imports.py` (new).
  594. The game coming back to the front refreshes the mouse: the held buttons let go and the cursor's real place
      taken (`mouse_coords.cpp`, a hook of `World_HandleMessage` acting only when the game was inactive and is active
      again; a match never makes the game inactive). The maintainer's report: the first click after returning to the
      game's window landed where the cursor had been before. The cause found in the code: while inactive the game
      takes no mouse message, the hit test (`WM_NCHITTEST`) that moves its cursor's place either, so a click whose
      hit test comes before the game is active again lands at the old place. That fault was reproduced only in that
      order made by a test switch (`test.cpp` `LOCOFIX_TEST_FOCUS`, `test_game.ps1`'s `~0`): before this change the
      click on the build mode's box's line 12 took line 3, where the pointer had been, and a click on an engine
      selected nothing; with it line 12 and the engine (on a laptop with its screen locked, where the cursor cannot
      be read and the place of the last message is taken - "the last message's place" in LocoFix.log). With real
      input in a window on the test rig, the game brought back by the click itself into its inactive window after
      Alt+Tab away, the build WITHOUT this change already took the clicked line 12 and selected the engine; the
      build with it selected the engine the same, the place read from the real cursor ("the cursor's place" in
      LocoFix.log; its box case shows nothing: that game never came to the front). Full screen: Alt+Tab away and
      back with this change - the game in front, drawing, "the cursor's place" logged. Not checked: the full-screen
      case on the build without it, a return by the taskbar or by Alt+Tab followed by a click, the maintainer's own
      case - his test.
  595. `lang\unit-names.tsv` in every install (the maintainer, 2026-12-22: a table of the units' names for the modders):
      written at the end of every build - an install and an update, no button - by `build.write_unit_names`, so it is
      one of the install's own files (Setup's record: an update rewrites it, Uninstall takes it; not in
      `logs\installed.tsv`, which lists what a network match compares). UTF-8 with a BOM, a row per object of the game's
      own `[Units]` in VID order: the VID, its name in `objects.res`, and its name in en, pl, de, cs, hu and ru as that
      pack's `strings.ini` has it (empty for a pack the install lacks or a name the pack lacks; "{Units:511}" written as
      the name it refers to). The mods' types are not in it, nor the packs' names for 65 and 163, which `objects.res`
      has no object of. Seen while making it: the packs name VID 515 differently; unit-names.tsv of an install
      shows both - left as the editions have it. `tools/test_unit_names.py` (in the
      CI; `--target` for an assembled game). MODDING.md and TRANSLATING.md say where it is.
  596. Editor: the preview of a car that will join a train now shows it at the train's end, not on top of the last
      car - where the click lays it and facing the way it will face, also on a curve and at a junction. The preview
      is the placing itself, tried (the car made, coupled as the click couples it, read and taken away, every car put
      back): once for each train end, car, way and army while the trains stand as they are, so moving the cursor along
      the track costs nothing. Where the try does not keep the car (a crossing too close) and near a dead end, the
      preview stays where it was drawn before, under the cursor. Placing itself does not change; the car's look in the
      preview (no bogies) neither. `editor_edit.cpp` (coupled_place, the car's preview in draw_overlay). Checked in the
      test rig with the mortar on a straight track, a curve and both branches of a junction, at both ends of a train,
      the cursor on the last car, half a car beyond it and at the edge of the reach: each click laid the car at the
      preview's place and direction to the pixel; before, the preview stood on the last car. At the junction the coupling
      took the main line in every case tried, never the branch - and the preview showed it there, as the click laid
      it: the preview shows what the click does, whichever way that is. The try leaves the map as it found it: the
      cars' places, ends, couplings, directions and orders, the rail points, the objects, the history, the map's
      changed mark and the selection (in test mode each try's line says so, or names what differs). Putting a car back
      works out its direction again from its ends, so a car whose stored direction was one step off what its ends gave
      was turned by the try; that direction is now written back. A map saved after many tries equals the same map saved
      without them, apart from the memory addresses it holds. The try's car is deleted
      afterwards (the engine's Delete, as RemoveCar takes a car away, the script events off); taken out of the world as
      the editor's delete takes it, it stayed in memory, hidden, until the game ended - one car for every try. A try
      takes about 1 ms (0.4 ms on average with a train of ten cars, measured on a test machine shared with another
      user), in the frame the cursor reaches another train end; a failed try is not made again while the cursor stays
      where it was. Of 324 tries on the test rig's box with nine other games running, the car's making took at most
      0.15 ms and its deleting at most 0.08 ms; the three slowest tries (85, 44 and 35 ms) lost their time in the part
      the build before had too. Tries over 20 ms come on a loaded test machine with the trial car hidden as before as
      well as deleted (the build before: 1 and 6 of 324 in two runs).
  597. A map whose car has an end the engine cannot use no longer ends the game. Two kinds: an end on no rail point
      of its own (its data names another map's points, as the maps of `map_tool place --from` before 588 did; the
      editor's save crashed, C0000005 at Locoland.exe+5B9CC reading 0xE0), and an end on a real point but along a link
      that point does not have (the editor of 0.2.15-beta.3 and beta.4 could save it, `BUGS.md` F86, prevented by
      602; "RAIL: Read error" at the load, then C0000005 at 0040BA8D in Train_Update in the first frames, in play and
      at Run the level). LocoFix checks every car as the level reads it (Engine_Action's load: RailPos_Load, the ids
      of the cars in front and behind) and writes a line to `logs\LocoFix.log` for each fault, always: an end on no
      rail point or without its link, a car in front or behind that is no object of the map, the end marker or no
      car, a link not returned; one count line per level, with the cars put on the rails and those left off them.
      The rule: a car with a broken end is never coupled by the repair - it is taken out of its train and stands alone
      on the nearest free stretch of track within 400 px along the track, or, when there is none, alone on no rails,
      with a line saying where it went and how many px it moved. In detail: an end without its link is made an end on
      no point while the car is read, before the engine occupies the points with it; once the whole level is read the
      car leaves its points, the walk goes from its nearest rail point along the links (shortest way first, the rail
      map's order on ties, only the map's numbers - the same on both machines of a match) to the first point whose
      points within three links hold no car, the car is moved there (Object_MoveTo, so the object map's cell moves
      with it) and the engine's own Engine_PutOnRails puts it on; if it then has a neighbour or an end off the rails
      it is taken off again. A neighbour that is no car becomes none. As a belt, the save writes a broken end as
      0,0,0 instead of reading through it (RailPos_Save). Nothing new is saved by the game: a level played again or
      restarted is repaired the same way. No car of a map the game ships is touched: the 20 missions, POLIGON,
      SANDBOX, the template, CLIFFWOOD, PERMAFROST, SHEN-KA-DOO and the outro - 475 cars - load without a line.
      Checked in the test rig, on copies of SANDBOX: an engine broken under a standing train of three, of its own and
      of the enemy's army - it stood alone 190 px on, the train kept its three cars in their places and both drove
      apart on orders; the middle engine of a train of three - alone 189 px on, the two wagons alone in their places;
      an engine at a junction (7 px) and at a track's end (9 px) - alone, and it drove; a short track wholly taken by
      six cars - the car left on no rails with its line, the map saved and loaded; a restart of the level - the same
      lines and the same repair; every one saved by the editor and loaded again with no line. On the map of F86 (the
      engine's front along a link that is not there): no crash in play or at Run the level, the engine alone 20 px
      on (its track, 36 px, is shorter than a car, so it does not drive), the map saved, loaded again with no line.
      Network matches on the broken SANDBOX copy and on the F86 map stayed in step, the same repair on both sides.
      With the repair off (test mode, CarRepair = 0) the belt alone saved the first kind and Run the level played.
      No false repair: the 27 maps the game ships saved by the editor and loaded again - 475 cars before and after,
      no fault and no belt line; rail-place's maps with cars at the very end of a track the same; and a scan without
      the game (the same two tests on every car end, map_tool's reader) of 53 maps of a player's game folder, the
      community's and mods' cars among them (1481 cars), found no fault. Not checked: other players' maps in the
      game, a car whose free stretch is found only across a junction's turned points (the walk follows every link whatever the points' setting), and
      the car put down facing the other way than on the map. `src/LocoFix/car_guard.cpp`. For the release notes
      (with 602's): such a map - one that said "RAIL: Read error" and ended the game right after it started - now
      loads and plays; the car stands alone on the nearest free track (or off the rails when none is within reach),
      and `logs\LocoFix.log` says where it went.
  598. Setup's build stops on what an install would miss. A Setup built in a folder where two pictures of a new
      map were not in git printed "left out (not in git)", built anyway, and every install of it then failed at
      that map ("No such file", the install left as it was). Now `tools/release.py` stops before anything is
      built when a file Setup would carry - under game\ or lang\, or a module or data folder of tools\ the
      install runs - is neither tracked nor ignored by git, and names the files; `--allow-untracked` builds
      anyway, leaving them out as before, with the version marked `+untracked` (version.txt: Setup's title, its
      exe's version, LocoFix.dll's), so such a build cannot pass for a release. Ignored files (local test output)
      are still left out without a stop; and since a picture can be ignored too (as those two were), the payload
      is then checked as an install reads it: every map of game\maps.new is packed into a scratch file (a ground
      that takes part of the game's picture, which needs the player's game, has its own pictures and tiles.tsv
      checked instead), and the payload's zip is checked to hold every file payload.txt lists. A missing file
      stops the build with the map and the file ("game/maps.new/sandbox/vid: ground.png: missing").
      `tools/release.py` (untracked_files, untracked_rule, check_maps, check_zip); `tools/test_release_payload.py`
      (a temporary git repository with an untracked, an ignored and a tools\ file; three new maps with a picture
      deleted) runs in CI.
  599. Mods: every limit all mods share says when it runs out. Measured in the test rig with twelve generated mods
      of 25 types each (and a set past each limit): the 74 icon places filled at the 74th offered type and the rest
      kept their weapon's icon with no word, a ninth gun of a car was dropped with its guns line listing eight, and
      nothing said how many of the 748 object numbers were taken. Now `logs\mods.txt` and `LocoFix.log` say at
      every start with mods "object numbers: n of 748 taken, m of them held by mods not in use" (the launcher's window
      of the mods too, past nine tenths; no number is freed); "icon places: n of 74 taken - a, b ... and n more keep
      their weapon's icon" when the places run out (20 named at most), under each mod "icons: k of its n offered
      types", and the launcher's window on that mod's row; each "palette icon n" line says why the type has a cell of
      its own (no icon place left, or linked on another mod's type); a car's guns line says "the list ends at eight -
      x is left out"; the runaway guard's line says its million is counted over all the mods' scripts together in a
      step; a match whose level includes more than 400 scripts says in `LocoFix.log`, on the MULTIPLAYER page and in the
      match's chat as it begins that the rest are not compared (what is compared is unchanged). MODDING.md has a "Limits all mods share" table,
      docs/dev/mods.md the full list, and MODDING.md's guard sentence is right now (the count is all scripts
      together). `mods_limits.h` (new), `mod_icons.h` (plan_icons: the types that found the places taken),
      `mods.cpp`, `mods_merge.h` and `tools/res_tool.py` (guns_past_eight), `mods_scripts_guard.cpp`,
      `mp_files.cpp`, `lan.cpp`, `lang\*\language.ini` (modlist_icons_full, modlist_numbers_full),
      `lang\*\game\strings.override.ini` (LanScriptsCut); `tools/test_mods_limits.py` checks the lines and the
      places running out (17 cases) and runs in CI, `tools/test_mods.py` a car of ten guns (car-guns-ten).
  601. A mod's gun can take only fliers and things standing high (`minTargetHeight`, px, on a type that fires: the gun
      on `linkNvid`, a gun of `nextGun`, a tower that fires itself). A weapon's `kind` sees only what sort a target is,
      and the guns on forts, mines and citadels are `U_Unit` as trains and robots are; with the field a target that is
      no flier is taken only when its z stands that many px over the GRID's ground under it, a train's car or what
      rides on one never, fliers as always. The gun's own choice asks it in `may_target`; the player's order asks
      `Object_CanAttack` (0x44b360, hooked only when a loaded type has the field, its bytes checked), whose "yes" turns
      into "no" only when a shooter with the field aims at the target's kind and finds it too low and neither the object
      nor its own gun would fire at it otherwise. So an order at a ground thing does today's wrong-kind behaviour: the
      cursor offers the attack, the train takes the order and goes, and no gun fires at it; `logs\LocoFix.log` says
      each refusal once (`refused by height`, the first 200). The value goes into
      `mods\.merged\guns.tsv` (column `height`), so a network match refuses another one; the report says it to a tenth.
      The height is measured above the ground under the target, so hills and valleys change nothing (not above the
      shooter: a robot on a hill would turn into a target, a fort's gun in a valley stop being one). The ground is the
      GRID's cell under the target's x, y (8 px, no blending, as `GetGroundZ`), the water not (over a lake a height
      counts from its bed). Measured in the rig (z - GRID,
      missions 4, 6, 13, 15, 18 and the try-out map): a fort's or gate's gun 85-99, a citadel's 112-114, 110 on a mine or
      fort 89-94 and 69-70 on a ridge fort, the pirates' machine-gun tower's gun 67-76, Charybdis 60-79, trains 3-7
      (35-76 over water and bridges), robots 0, buildings -16 to 0; no value takes a ridge fort and leaves the
      machine-gun tower and Charybdis out (MODDING.md says so). `car_guns.cpp`, `factions.cpp`, `mods.cpp`,
      `mods_merge.h`, `mod_fields.py`, `res_tool.py`, `test_mods.py`, `test_factions.cpp`; mods.md "Guns that take only
      fliers and high things".
      Checked in the test rig, on a ground-and-high map made from the try-out map with a stand-in mod (a car with its
      gun and an extra gun, a tower), each variant alone in the game, what the mod's guns took as their goal:

      | Target (px over the ground) | no field | 55 | 100 | `kind` U_Avia only |
      | --- | --- | --- | --- | --- |
      | locomotives on the ground (5-6), on a bridge (64) | taken | never | never | never |
      | a 110 on the ground (24), a robot (0) | taken | never | never | never |
      | the pirates' machine-gun gun 140 (74) | taken | taken | never | never |
      | Charybdis 258 (79), 260 (63) | taken | taken | never | never |
      | a fort's gun 115 (93), a 110 on a mine (96) | taken | taken | never | never |
      | a citadel's gun 117 (111) | taken | taken | taken | never |
      | zeppelins | taken | taken | taken | taken |

      On the ground-only maps 55, 100 and the wrong kind made no goal in 100 s, no field 107. The script's order
      (`ACT_ATTACK`, the click's action) at a flat locomotive: the train took it in every variant (command 28); with no
      field the guns fired at it, with 55, 100 or the wrong kind none did and the order stayed to the end - the same
      lines as the wrong kind's. The player's right click alone (no order of the script), with the cursor naming the
      flat locomotive under it (attack cursor): the flagman took the order (command 28) with no field, 55 and the wrong
      kind alike; with no field the guns destroyed it, with 55 and the wrong kind no gun took it and the order stayed
      with the locomotive at full life to the end. Hills: a plateau raised 160 px over the valley in the GRID; with 55
      the mod's guns in the valley took a 115 on the plateau (93 px over its ground) and never a robot or a 110 on its
      ground (0), the tower on the plateau took the 115 in the valley and never the robot or the 110 there; with no field
      they took the ground ones too. Robots standing on slopes of up to 31 px a cell: z - ground 0 in every sample (4400,
      every 250 ms) - a ground unit's z is the same cell's ground plus its altitude. With the stand-in mod loaded (its field on its own types only) and the stage
      build without a mod, frame for frame the same: missions 1 and 8 at a fixed step and seed, and the orders of the
      game's own gun car, robot and airship cart (its zeppelin flying, gone off, and docked on it as its linked part).
      A network match on one machine (a map with the stand-in mod's car and tower, its lines written by the map's
      script), on the build merged with the stage: both sides with 55 - 54 hashes the same to step 13568, no DESYNC,
      242 goals of the mod's guns alike on both sides, none under 63 px, one `refused by height` line on each;
      the same match with the field taken out - ground goals at 24, 6 and 0 px as before; a `height` column that
      differs: refused at the handshake (`mods\.merged\guns.tsv` named). The first three rounds of this proof were
      not valid and are not counted: every map brought its own copy of the stand-in mod under one name and version,
      and the game used one copy for all, so their "no field" and wrong-kind maps ran with a value. Not checked:
      Charybdis's eye 256, its 260 at 45 px and a detonator 87 (measured, not played: out of reach on the map); a
      unit walking down a steep slope (the ordered robots stayed where they stood); a
      match between two machines (both games ran on one).
  602. Editor: a car taken away holds no rail point (F86). A car the editor deletes, or whose placing is undone, is kept
      for the undo with its ends (RailPos) still naming the rail points it stood on, and the engine keeps a point whose
      last rail goes while a car names it (the rule of 3d9375a7, for play); so a rail deleted with its car on it left
      its points and their link in the session's rail network with no rail, and undone back to an empty map two points
      linked to each other stayed. A rail laid again over such a point took its link to nowhere, a car put on that rail
      stood on the point by that link, Check the track said nothing and the save wrote it: the map then loaded with
      "RAIL: Read error", and with the car's front end on that link the game ended at the level's first frames
      (C0000005 at 0x40BA8D, Train_Update) - Run the level too, and a plain load, on v0.2.15-beta.3 and beta.4 alike.
      The engine asks whether a car names a point of every engine not yet destroyed (`car_on_dot` walks the objects
      between their construction and destruction, so a car the editor took away and holds hidden counts too, and one
      never put back held its point until the level went). Every place the editor takes an object out of the world now
      goes through one function, `take_out_of_world`, which also clears a car's ends, so it names no point and the
      engine keeps none; put back by undo or redo, a car finds its points again by their places (`set_car_ends`, as
      after a mirror). Its places: a delete or an undo (`apply`), a placing that does not stay (`place_car`), a pasted
      train's car that does not fit, a pasted train with no room and a pasted car off its copied rails (`paste`), the
      history's deleted car made again after a load (Run the level and back). Not through it: a trigger's hide in play
      (`edit_trigger_hide`), whose car comes back on its own ends, while in play no rail goes from under a car (a
      destroyed rail becomes its broken rail on the same points; a script's delete there is refused); and the water
      objects' own removal (`water_layers.cpp`), never a car. The fix is the editor's alone: `engine_acts.cpp`
      (`car_on_dot`, `dot_release`) is not touched, so play keeps a point under a car as before. `editor_edit.cpp`. Checked in the test rig on the fixed build (each editor run
      printing 553's line and this build's mark "a car taken away holds no rail point (602)" at every save): a rail
      with its car deleted leaves no point (before: 301,400 linked to 266); laid again, deleted again and undone to an
      empty map, 0 points left (before: 266 and 301 linked) and the count "0 rail points kept under a car" (before:
      8); a rail laid on that spot and a car on it saves a good map, Run the level loads it with no read error and the
      train stops at the track's real end; five rounds of delete-undo-redo, ending once on redo and once on undo, the
      live network equal to the saved file at each of the 23 saves; a car deleted alone and never restored with a copy
      of it pasted on the track (a paste makes new objects: not the kept car's path; the editor has no cut), and that
      paste and delete undone and redone - files and live network equal; after a fresh load a train stops at the gap
      where the deleted rail was, crosses the track laid again, the car restored by undo drives off, and the pasted car
      drives; each other door by a run of its own, the car taken away by it and its rail deleted - no point left, "0
      rail points kept under a car", the track laid again with a car saved and loaded with no read error: a car on a
      lone rail too short for it (not placed), a pasted car onto another's spot (no room), a rail and its car deleted
      before Run the level and back (the history's car made again, then undone back onto its track); 3d9375a7's own case in play (a rail without its broken rail killed under an engine: its point kept,
      released when the engine went and with the level; no crash), on the fix's build told by its content id. Not
      checked: a map already saved with such a car still loads with the read error and can end the game - the load's
      repair is car-guard's (597); the pasted car off its copied rails (its copy holds the rails under it - not
      reached from the editor's own copy); the editor's Run in place of a train inside the editor's own session (Run the level
      saves a copy and loads it). For the release notes: an editor of v0.2.15-beta.3 or beta.4 could save a map with a
      car standing on a rail link that leads nowhere (a rail and its car deleted, undone, the track laid again and a
      car put on it); such a map says "RAIL: Read error" in error.log and may end the game right after it starts - this
      version's editor no longer saves one.
  603. Test mode: the match test waits for the mods' merged files before it hosts or joins. LOCOFIX_LAN_TEST's thread
      (`lan.cpp` `test_thread`) hosted or joined 4 s after the start, and the match's file lists are made at that
      moment (`my_files`); a game that had not yet opened its objects.res had an empty mods group (`mp_mods_group`),
      so the other side's merged files were all "only there" and the match was refused by chance. With the icon
      atlases (579) the merge ends later, so any match test in the rig - the stage's gate match too - could be
      refused so. A player cannot get there first: the menu is a level, and the game opens objects.res before its
      first level. The thread now waits until the game has opened objects.res, its own or the merged one (a flag
      set in `mods.cpp`'s `CreateFileA_mods`, read only by this thread), at most 120 s, and says so in LocoFix.log
      ("lan test: waits for the mods", "... ready (waited N ms; ...)"). Nothing outside the test changes.
      Checked in the test rig: a match with mods where only the host had a build-mode page and a placing box in
      `mods\.merged` - the host waited 94 ms, the match started, 5632 steps the same; again 0 ms waited and 5120
      steps the same; a match without mods - 0 ms waited on both sides, 5120 steps the same (a first form that
      waited for a level instead had waited 27 s and 10 s there).
  604. Editor: Check the track reports a car on a rail link that leads to no rail. Each end of a car (RailPos) names a
      rail point and one of its links; an end along a link its point does not have, or along a link to a point no
      rail has (a point kept under a car whose rail went - F86, before 602), is saved as it stands and the map loads
      with "RAIL: Read error", with the car's front end so ending the game at the level's first frames. Check the
      track (the Menu's CHECK THE TRACK) now looks at every car's two ends against the points the map's rails have,
      after the mission's targets and train types and before the push lines, the arrivals, the routes and the
      track's places, as the one that can end the game: each such car a line in `logs\LocoFix.log` (its VID, place,
      which end, the point and the link), a message with the count and the first car's place, and with no other
      place to look at the view goes to that car with a panel saying to delete it and put it on the track again -
      the push lines, arrivals and routes then said only once the car is put right, as each of those stops the ones
      after it; with places to look at, the last message names the cars too (the status line shows the last message
      only) - with a route bad as well, the car's words are the last and the route's own message came before them.
      An end on no point at all is left to the load's car check (597). `editor_edit.cpp` (check_track_start),
      `lang\*\game\strings.override.ini` (MsgCheckCarLink, CheckCarLinkTitle, CheckCarLinkLine,
      MsgCheckStartCarLink). Checked in the test rig: c26r.map (a car's front end on 301,400 along a link the point
      does not have, the map that ends the game) and c26_b4_1.map (the rear end so, saved by the editor of
      v0.2.15-beta.4) opened in the editor of a build of this change without 597's load repair - both reported, the
      car VID 5 at 305,400 by its front end and at 306,400 by its rear end; with 597 (this branch) the load puts the
      car on the rails first and the check has nothing to report; and on this branch's build the shipped maps opened in the editor and checked
      - l01-l20, cliffwood, ironford, permafrost, outro, sandbox, SHEN-KA-DOO (26; the load's car check putting none
      right) - no car reported. With 597 the load's repair acts first and puts such a car on the rails, so this check is a
      safety net for a car the repair leaves as it is. Not checked: a car on such a link made in the editor's own
      session (after 602 no way to make one is known); logo.map and menu.map (no cars; the check did not run there).
  605. Mods: the editor offers to write a map's plain mods' numbers by name. A map's own script that writes a mod's type
      as a plain number (`CreateSprite(1359, ...)`, `int car_vid = 1301;`) makes that type only in a game whose mods are
      numbered the same; elsewhere it silently makes another type (in the test rig, renumbered: `CreateSprite(1359)`
      made zz-i's car, not zz-c's locomotive; `logs\mods.txt` said so, nothing else did). Now, before a save of a map
      that has a `.mods`, the editor asks when its script has such numbers that the `.mods` names: the box lists up to
      five ("line 2841: 1359 meant zz-c:a_loco"), says that a number typed in after the last save may mean another type
      and that `logs\mods.txt` lists them, and how many other plain numbers stay. Yes trusts the map's `.mods` as it was
      last saved (read before the save rewrites it; for a map opened renumbered, the one it was opened with, for every
      save of the session): each such number becomes `<its number here>/*mod:name*/`, which every game puts right (a mod
      not in use: its number stays, the name after it). Nothing is guessed - a number the `.mods` does not name stays
      plain and stays listed. Only the map's own script is changed, never a file it includes; the editor's blocks,
      comments, texts, numbers outside a type's place and numbers already named are left alone. The script is written
      whole or not at all (beside it, then put in its place, as a map is), and a failure is said in the SAVED box. No
      leaves everything and is remembered for the session only. The change is not a step of the history: Ctrl+Z after
      it takes back the map's last change as before, and the script stays written by name. A map opened renumbered says
      once on the status line which type its first such number meant; a map opened as numbered when saved does not.
      `logs\mods.txt` no longer offers a number the `.mods` does not name as this game's type on a map opened renumbered,
      and Run the level's copy reads its plain numbers by the map's old `.mods` too. A map with no such number saves as
      before: no question; its script, `.mods` and texts byte for byte as the build before (the `.map` differs between
      any two saves, by the same build too). The question can come at a plain save and at the save before a move (Save
      under a new name; the row goes into the moved map's SAVED box), never at Run the level's copy (a scratch save:
      its script is the map's own as it stands). `mods_merge.h` (name_plain_numbers, map_table, replace_file), `mods.cpp`
      (mods_map_table, mods_plain_check, mods_name_plain, mods_map_reads_by; plain_numbers_lines), `editor.cpp`
      (ask_plain_names, plain_open_line, save_map, save_moving, Run's copy), `lang\*\game\strings.override.ini`
      (PlainOne, PlainMore, MsgPlainOpen, AskPlainNames, AskPlainLeft, SavedPlainNamed, SavedPlainNamedLeft,
      SavedPlainNotWritten); `tools/test_mods.py` "name-plain": each place left alone, a script with nothing named byte
      for byte, a read-only script byte for byte and said. Proven in the test rig with twelve stand-in mods (a map made
      in one numbering, opened renumbered: the open line, the question, Yes, the script, Ctrl+Z and Ctrl+S again with no
      second question, Run making zz-c's locomotive, the German SAVED row, a read-only script). The known limit: the
      table a map was opened renumbered with is kept for the session only; after the editor starts again a number left
      plain is asked about again by the map's new list of mods, which may name it as another type ("line 2799: 1605
      meant zz-f:car6" in the rig) - check the line before saying Yes. Not checked: a match, the launcher, a map lying
      outside the game folder.
  606. Mods: the match page says which game is to delete its `numbers.tsv` when only the numbering differs. Two games
      with the same mods could number them differently (one had other mods first, or a mod since switched off took the
      lower numbers); their merged files then differ and the MULTIPLAYER page said to use the same mods, which both
      did. Each game now knows at every merge whether the mods in use carry the numbers a fresh merge of the same mods
      gives (`mods_merge.h` plain_numbering; LocoFix.log "the numbering of the mods in use is the plain one" or "is not
      the plain one - <first name off>"). When the mod lists agree and the merged files differ: the game whose
      numbering is not plain says to close the game, delete `numbers.tsv` in `mods\.merged`, join again, and that bare
      numbers in its maps' scripts then mean other objects (the editor offers a fix, 605); the plain one, with the other
      side's merged `objects.res` different, says the mods were merged differently and that if the other player's page
      says to delete `numbers.tsv` that is the cause, beside the earlier what-to-do (only a hint: an icon atlas one side
      could not read changes `objects.res` too); otherwise the words are as before. Nothing new is sent: each game
      uses its own numbering and the list of files the other side sends already; a game of another version is refused
      for the version before any file is compared, as before. A renumbered copy of a map's script in
      `mods\.merged\scripts\` (since 633 in `mods\.merged\.renumbered\`, which no match compares) that the numbering
      no longer needs is removed when the script is opened (before, it stayed and a game whose `numbers.tsv` was
      deleted still differed by it). `mods_merge.h`,
      `mods.cpp` (mods_numbering_plain, script_copy), `mp_files.h` (numbering_case, words_for_mods), `mp_files.cpp`,
      `lang\*\game\strings.override.ini` (MpModsNumbering, MpDoNumbering, MpCauseNumbering, MpModsNumberedThere);
      `tools/test_mods.py` "numbering" (a fresh merge, a history, the order met not by the numbers given, a mod refused
      part way, a switched-off mod's numbers before and after the mods in use), `tools/test_mp_files.py` (the words,
      every pack's texts whole on the page as the game reads them), now a CI step. Proven in the test rig with twelve
      stand-in mods, two games on one machine: through the MULTIPLAYER page (HOST GAME / JOIN GAME) one side with a
      history gets the delete text, the other the hint, both whole on the page in English, Polish, German and Hungarian
      (shots); B's game closed, only `numbers.tsv` deleted, joined again - the match plays (21 hashes the same); in
      command-line matches the same words, after the deletion 8 hashes the same; both plain with a switched-off mod's
      numbers in `numbers.tsv` - the earlier words, as the build before 606; against the released v0.2.15-beta.4 -
      refused for the version; the host in English and the joiner in Polish, German or Hungarian, the same mods - all
      merged files the same, the match plays (hashes the same). In one run of 10 under heavy load 4 matches did not get
      past "connected" within the test's 60 s; not met again in 40 runs of 150 s (20 of this build, 20 of the build
      before 606, taken in turn), where under the same load "connected" came up to 115 s after the start and the
      hello took up to 21 s after it in both builds alike. Not checked: the launcher, two computers.
  607. A level with a mod's new types no longer fills `logs\error.log` with "!!!ERROR!!!SCRIPT: Invalid nvid for GetVid
      <n>". ModLists (`armies.lgc`, 578) walks the mods' whole room, 1300 to 2047, and asked the engine's GetVid for the
      class of every number with no base - also of a number no type has: the script's `&&` does not stop at its first
      false, so `b==0 && GetVid(v,VID_CLASS)==B_ENGINE` asked even when `b` was -1 (`car_base`: no type of that
      number). A player with mods got one line for each number not taken at every level start, on each side of a
      match: 747 with one new type, 744 with four, 559 with the 126 types of nine mods. Now the class is asked inside
      `if( b==0 )`. Checked in the rig (the box) against the build before: with a stand-in mod of one new type no such
      line in the mission l01, in an editor map with arrivals and on both sides of a match (747 each before), and
      error.log's other lines, "!!!ERROR <time>!!!...", the same as without the mod - three in l01 (RES
      'maps\l01\l01.map' 'MAP ': Invalid resource type, SPRITE -1 twice), seven in the map with arrivals, one on each
      side of the match (RES of its map), as on the build before; the lists the same - the `MODS:` lines of the 126
      types (numbers up to 1478, 44 in the lists) equal before and after, both sides of the match equal, no DESYNC;
      without a mod of new types the level's bytecode the same (ModLists is under `#ifdef MOD_BASES`); with one, 4
      bytes more. Not measured: the time ModLists takes at a level start (the script has no clock there; the fix takes
      away up to 747 calls of the engine and as many lines written to the log). The proof of 578 missed it: its checks
      looked for its own lines and `ERROR.*lgc`, which this line does not match - the lines were in its logs (740 a
      side in its match). The same pattern looked for in the rest of the scripts the editor and 578 write: no other
      call of the engine over the mods' room (`UnitStands` asks about a unit's own type, ArmyVidBase walks only the
      types with a base). `armies.lgc`.
  608. A mod's type of many hit points (99999, the usual "can't be destroyed") no longer vanishes at a level's start.
      578 put every type with a base in the difficulty's list (`DIFF_NVID_ARRAY`), and InitDefault (a match's PvpInit too)
      gives that list SetHpCoeff: the game's `Vid_SetHpCoeff` (0x44e4c0) sets maxHpArmy = maxHp * percent / 100 and
      rescales the hit points of the objects already there - the map's - as hp * maxHpArmy (new) * 16 / maxHpArmy (old),
      imul, shl 4 and idiv in one signed 32-bit number. Past 2^31 the hit points came out broken: in 601's test map
      t601 (a car on game:20 and a tower on game:115, maxHp 99999, placed by the map) the two were gone in the first second
      on easy (46 units -> 44) and the car had 676 of 99999 on hard; no log line. Now ModLists leaves such a type out of
      the difficulty's list only (it stays in the sides' and the points' lists) and it keeps its own hit points at every
      difficulty; error.log has a `MODS:` line and `logs\mods.txt` one naming it. The limit is worked out from
      constants.lgc's largest percents - the six DIFF_* for InitDefault's rescale, and from it to the hard ones for
      PvpInit's - not a constant: with the game's 200 / 150 / 100 it is 8191 (the percents read from a `#define` at a
      line's start, not one in a comment). A car of no base never goes into that list; 578 added no other SetHpCoeff.
      The same overflow is older than 578 for a game's own type of the list that a mod gives more hit points (a mod's
      `"changes": "game:20", "maxHp": 9000`: on easy the map's three cars 20 of the player were gone in the first second,
      44 units -> 41, on the build before this change as on this one; on hard kept): there is no list to leave it out of,
      so it is only said - `logs\mods.txt` names the type and asks for 8191 or less. Checked: `tools/test_mod_lists.py`
      (8191, 8192, 99999 and other maxHp at five pairs of percents, mod_lists.h against the script's own rule, a game's
      type at 9000 / 8191, a `#define` in a comment; 70 cases); in the rig the map t601 (count of units at 0 / 1 / 2 / 3 s,
      the build before -> this one): 99999 on easy 46 44 44 44 -> 46 46 46 46, 8192 on easy 46 44 44 44 -> 46 46 46 46;
      on this one 99999 and 8192 on hard 46 throughout, kept at 99999 / 8192, and 8191 still rescaled (16382 on easy,
      8191 on hard); the error.log line "MODS: VID n left out of the difficulty's list: its maxHp ..." and the
      `logs\mods.txt` line name the same types (1300, 1301, 1303); error.log's "!!!ERROR <time>!!!..."
      lines three, the same as the map without the mod (RES 'maps\t601dh\t601dh.map' 'MAP ': Invalid resource type,
      SPRITE -1 twice); one on each side of the match below (RES of its map). A match
      on the fixed build (601's match map t601m, two games on one machine, the stand-in at 99999 on both sides): no DESYNC
      (12 hashes), both sides the same MODS: and mods.txt lines, the mod's tower and car fire on until the end (49.5 s)
      on both, the same 122 lines of the map's log. Not checked: a pack whose constants.lgc has other percents; a
      match's count of units (the recorder writes nothing in a match - the map's own log lines show the types live).
      `armies.lgc`, `mod_lists.h`, `mods.cpp`, `tools/test_mod_lists.py` / `.cpp`, MODDING.md, docs/dev/mods.md.
  609. A mod's car longer than two rail links no longer ends the game when its rear end lies at a junction (BUGS.md
      F88). A map with such a train (a mod's engine of 94 px, cars of 81) ended in the level's first frame, C0000005 at
      0x408c45 in `Engine_UpdatePosition`, after `ENGINE n: 0 rail 1` and `link>nolink` in error.log. The engine's fault:
      `Engine_UpdateRear` (0x40a310), for a front that did not cross a point, takes the link from `front.dot` to
      `rear.dot`; for a car over two links (35-51 px each) the rear point put by the map or by `Engine_PutOnRails`
      (each end on the point nearest to it) is no neighbour, so it logs "rail 1", takes the point next to `front.dot`
      the straightest way back as `rear.dot` - and keeps `rear.link`, an index into the old point's links. At a junction
      laid with its link back at index 2 (an edited map's order) the new point has two links: `Train_MoveCars` (0x40adf0)
      lays the next car's front from that link before `Engine_UpdatePosition` clamps it ("link>nolink"), and that front
      leads to no point, read at 0x408c45 (`mov eax,[ebp+0xe0]`, ebp 0). A car alone or last only logs it; an index
      inside the list is a link picked by chance (a 150 px car jumped 115 px along the track at 5 s, two cars of 94 / 81
      at another place logged six `zm-error` and two "rail 2"). Now `train_fold.cpp` (UpdateRear_fixed) notes before the call that the rear
      point is no neighbour and puts `rear.link` right after it: the new point's link toward the old point, else the one
      that goes on the straightest (`RailDot_LinkTowards`), else past a dead end on the line of the link to it; with the
      front on the link to the new point, back along it (branch one's formula). An index outside the list is put right for
      every car, one inside it only for a car longer than 63 px (the game's longest rail object, the stone on rails):
      the game's own trains meet "rail 1" too (l13 in every run) and stay exactly as the original lays them. One
      `long car:` line in LocoFix.log per car it changes (at most 64 a game) - the line only this build writes. No host
      test: the repair reads the engine's rail points and calls its `RailDot_FindLink` / `RailDot_LinkTowards`; a test on
      the host would test a copy of them. Checked in the test rig with a stand-in mod (an engine of 94 px, a car of 81, one
      of 150) on copies of the SANDBOX map whose four rails of the main line are laid last (the junctions' order of an
      edited map), the build before -> this one: the long train with its engine's rear on a junction - crash -> plays
      (`long car: ... kept link 2 of 2 ... (outside its list)`); three 81 cars coupled there - crash -> plays; one 81 car
      alone - link>nolink -> clean; the train shifted by a car - six `zm-error` -> clean; the 150 px car - a
      jump of 115 px -> stands; CreateSprite every 3-4 px across the junction (the engine, the engine with an 81 car
      behind, the 150 car: 40 each) - 5-9 link>nolink -> none; the game's own train on the same place - clean in both. On
      the build with the stage's mods fix: arrivals of the long train onto the map, the factories (three, 125-235 px from a
      junction) building the engine and the car, the long train driven from the yard through the junctions both ways
      (reached its first two points in 160 s) - clean on both builds, no `long car:` line (no index went wrong there).
      error.log "!!!ERROR!!!" on the crash map: 6 with the mod (2 "rail 1", 1 "rail 2" and the 3 every level of
      the rig logs) and 7 without it (the same 3 and 4 "this vid not exist" for the mod's cars); the game's levels l13 /
      l01 / l05 without the mod: the same error lines on both builds (l13's six "rail 1" too), no `long car:` line - a
      car of the game's is changed only with its index outside the list, which logs. A match on the box (two games, a
      long train of each army on such a junction, both sent off): 18 hashes the same, no DESYNC, the same two `long car:`
      lines on both sides. Reversing, on the box, the stage's build and this one in one game folder (the train 94 + 81 + 81
      with its engine's rear on the junction): ordered back at once - crash -> back 171 px and stopped; driven forward
      over the junction from the west, stopped with it under the middle car and ordered back - clean on both (no index
      went wrong: no `long car:` line); back, forward and back again within 3 s - crash -> stopped 126 px back; back,
      stopped, forward, stopped, back with the junction under the train all the time (the train's way changed
      over and again) - crash -> clean. On this build in every case no link>nolink, no `zm-error`, the cars' centres 88 / 81 px
      apart in every second's position before and after each reversal, and a build with TRAIN_FOLD_CHECK logged no
      FOLDED, overlap or contact line. Not checked: a car longer than three links on a curve (its rear end goes on along
      its link's line past the next point, as in the original; the 150 px car logs two `zm-error` at the level's start on
      both builds), the long train's arrival or factory place on a junction whose link order goes wrong (none of those
      placements met one), reversing on a curve, the mod it was first met with (only a stand-in of the same lengths was
      run).
  610. Editor: an object that both waits for a trigger to APPEAR and is on a higher level only (ON LEVELS: NORMAL+ or
      HARD) no longer appears on a lower level when its trigger fires. Reached by a map with such an object, played
      below its level: at the script's first frame (`TriggerFire(-n)`) ON LEVELS found it already out of the world (the
      APPEARS took it out at the level's load), wrote "VID n of level 3 is no longer there" and went on without marking
      its trigger's change done - so the trigger later brought it back. Now `levels_fire` (`trigger_mark.cpp`) marks
      every trigger change of the object done first, and one still waiting for its APPEARS counts as gone, with the line
      "levels: VID n (from HARD) waits for its trigger to appear - it does not at level 1". Checked in the rig (the map
      trigf's VID 135 given APPEARS on trigger 2 and, by the context panel, HARD; the same with GOES): the build before
      on EASY "of level 3 is no longer there", then "2 - VID 135 at 1700,1150 appears"; this one on EASY the new line
      and "TriggerFire(2) - 0 appeared"; on HARD it appears on both. GOES + HARD: on EASY ON LEVELS takes it away and
      trigger 2 has nothing to do on both builds, on HARD trigger 2 takes it on both. `trigger_mark.cpp`.
      The objects these marks take out of the world in play were never freed: the engine's act 0x84 takes an object out
      of the layer lists and the object map, and `Level_Release` (0x41ccd0) deletes only what the 16 layer lists hold - so
      an APPEARS object whose trigger never came, a GOES object after its trigger and an object ON LEVELS took away (not a
      car: that one goes as RemoveCar's, deleted) stayed in memory, with its link chain, until the game closed; a quick
      test in the editor held them on at every Run. Now `trigger_mark.cpp` keeps the objects it took out and has not
      brought back, and `release_level` (`level_types.cpp`) puts them back before the engine's release, which deletes them
      with the rest ("triggers: n of n objects still taken out put back for the level's release"). Checked in the rig
      with a count of the layer lists just before the release (a probe line, not kept): the map above with GOES + HARD,
      played on EASY in the editor's Run - ON LEVELS takes VID 135, trigger 1 takes VID 922 - and the level released
      after 50 s (trigger 3's APPEARS come) or after 2 s (not come): the build before puts nothing back; this one "2 of
      2" (779 -> 781 in the lists) and "3 of 3" (676 -> 679). On the player's way too: the same map from the main menu's
      custom maps page on EASY, RESTART MISSION from the Esc menu, then back to the main menu and the game closed - this
      build "1 of 1" (VID 135, ON LEVELS) at both releases, the build before nothing; on both the same 12 error.log lines
      (the usual resource and SPRITE -1 ones) and "Closed normally". The release runs only from Level_Load (the world's
      ReleaseLevel, before the next level) and the list is emptied there and at every load, so it never reaches another
      level; at the game's close GameWorld_Destruct releases the level past the hook (no put-back, the process ends).
      Not checked: on the player's way an APPEARS never come and a GOES that came (there trigger 1's VID 922 was gone
      before its trigger and trigger 3 came in the first 20 s) - only in the editor's Run; the end of a match (the
      test kills both games); and whether anything can delete such an object while it is out of the lists (a script's
      kill by its number, a parent's link chain) - the code does not rule it out. `level_types.cpp`.
  611. Editor: a map whose script has out-of-range order or arrival numbers no longer ends the game when it is
      opened. A map is another player's file, and the editor reads its orders and arrivals back from the script's
      arrays (read_orders, read_arrivals). A route's way points were read from way_x[] at order_way - 1 + k, an index
      only tested against the array's end: with `order_way[]={2147483647,...}` and `order_ways[]={8,...}` on a DRIVE
      TO or PATROL order the sum wrapped to a negative index and the editor read before the array (the game ended,
      C0000005). `#define ARRIVALS 2147483647` made that many arrivals of zeros (the game ended: out of memory), and
      `#define PLANS 2147483647` walked that many plan entries for every order (the map took 13 minutes to open). Now
      every index the two read is held to its array (below 0 or past the end reads 0), a route's way points are taken
      only from the place order_way names inside way_x[] (at most 8, never past its end; else no route), and ARRIVALS /
      PLANS count only the entries their arrays hold (map_columns.h). In play the runner's own array reads were
      already held to the script's variables (script_bounds.cpp: an index outside them uses the first value, counted).
      Checked: `tools/test_map_columns.py` (the old reading shown reaching index -2147483648, the new one's places for
      first / count of every sign and size, a column's value at -1 and past its end, both readers using the header);
      in the rig on the box, three maps each with one such number, opened in the editor and played (Run the level)
      on the stage build and on this one: way - before the game ends on opening, after it opens and the train drives
      its order with no route (35 s); arrivals - before out of memory, after opens and plays; plans - before 806 s
      of a core to open, after at once, plays. `editor_mission.cpp`, `map_columns.h`, `tools/test_map_columns.py` /
      `.cpp`.
  612. A number typed into an object's row and left open while another map loads no longer ends the game. A row of an
      object's panel (LIFE, AMMO, a mine's chance, an area's radius, SALVOS, TIMES ...) keeps the object in what it
      sets; the typed number's input (479, 589) closed only after two frames drawn without its row, so the keys and
      clicks of the first frames of the new level still reached it: open LIFE of a train, type 50, Load another map
      (Alt+F3, the Menu's Load, the test's L step) and press Enter as it comes up - "50 typed, 50 taken" into the
      freed train, and the game ended (exception C0000005 in LocoFix.dll, on two machines). Now the input is left,
      nothing taken, when the level goes (`edit_reset`: Load, New, Run the level and back, Save under a new name),
      with the log line "number field ... left - the level goes". The other ways an object goes cannot come first:
      Ctrl+Z leaves the input already, Delete and the other tools' keys never reach the editor while it is open (it
      takes every key but Ctrl's), and a click elsewhere - the bar's Menu too - takes the number into the object
      before the click acts. Checked in the test rig on the same machine with the same posted steps (100 Enters from
      the Load on): the build before this change ended with the crash, this one held the new map with no number
      written; `tools/test_number_field.py` / `.cpp` (the input compiled without the game) shows that an Enter or a
      click after the level goes writes nothing and that a command which leaves the level as it is (the game's
      screenshot) leaves the input open. Not checked: a real Load from the dialog while the input is open (the same
      `edit_reset`). `editor_rows.cpp` / `.h`, `editor_edit.cpp`, `tools/test_number_field.py` / `.cpp`.
  613. The editor's favourites (492) are no longer lost when their file cannot be written. `editor_favourites.txt` is
      written to a file beside it (`.part`) and put in its place; the text fits the stream's buffer, so the real write
      came only as the stream closed, and nothing checked it: a full disk left the `.part` empty or cut, and it was put
      over the good file all the same - every favourite gone at the next start, while the status line said the new
      one was set. Now the close is checked: when it fails the old file stays as it was, the `.part` is removed, the
      log says "favourites not written - ... could not be written" and the status line says the change holds until
      the game closes, as it did for a file that could not be made. Checked in the test rig on the same machine with
      the same posted steps (Alt+Shift+2 over the palette, a good file of 4 favourites): the write refused at the
      close - the `.part` held open by the job with a lock over its bytes, as a full disk refuses it, no disk filled -
      left the file 0 bytes on the build before this change and 201 bytes as it was on this one; the same steps
      without the lock write the new favourite. Not checked: a real full disk. `editor_panel.cpp`.
  614. Mods: a lamp (`nightLight`) keeps its own light on the chosen train and the one under the pointer also when no mod has
      extra guns. 563's rule that the engine's glow passes a lamp by sat in the hook of `Object_SetGamma` (0x448a20),
      and that hook went in only when a mod had extra guns (`nextGun`) or held fire (`ramHoldFire`). A mod with lamps
      alone - an engine whose link is its headlamp - got the engine's glow on the lamp, which the engine gives the flagman
      and its links and the unit under the pointer and its link: the pool of light turned green and stronger while the
      train was chosen. Now the hook goes in by itself whenever a used mod has a lamp; the extra guns' part of it stays
      with the guns. In the rig (the box, the sandbox at night, `START_DAYNIGHT 3`; a stand-in mod giving the game's
      engine 5 a lamp `game:555` with nightLight 1 as its link, the player's train of 5 chosen with the key 1): the
      lamp's pool below the engine (a box clear of the engine's own picture), mean green, not chosen -> chosen (two
      shots): 58.1 -> 67.4, 69.3 on the build before this change, 58.1 -> 58.1, 58.1 on this one and on it merged with
      the stage; the same mod with a `nextGun` on the engine as well (the hook in already on both) 58.1 -> 55.8 to 58.1
      on both builds in three pairs - the 2 between them is the frame, as on this build alone. Without the mod
      the box is 49.6 throughout. Both builds keep the pool yellow in the shots. "Panel row ...: none" and "Invalid nvid" 0; error.log
      with the mod the same 3 lines as without it. Not checked:
      the glow of a car under the pointer alone, not chosen (the same hook and test); a match.
      `car_guns.cpp` / `.h`, `mods.cpp`, docs/dev/mods.md.
  616. Editor: a match map with triggers whose script has no arrivals' block compiles in a match again. Reached by an
      older map (no `<editor arrivals>` block) given a trigger and then MULTIPLAYER - MATCH MAP: YES and saved: the
      match block (`<editor pvp>`, whose PvpApply calls TriggersTact) went right after header.lgc's line, above the
      triggers' block, and in a match the script did not compile ("Undeclared identifier 'TriggersTact'"; the save said
      the match would not start, and HOST GAME's menu would not start it). Outside a match the editor's Run compiled, as
      PvpApply's body is only there under `PVP`. Now the match block goes below the later of the arrivals' and the
      triggers' blocks, and one an earlier save put above the triggers' block is moved below it (a `mission:` line says
      so). Checked in the rig (trigf without its arrivals', tact and goals blocks, MATCH MAP set and saved by clicks, then
      a match of two games on one machine): the build before - the save's warning, the block at line 247 above the
      triggers' at 298, and in the match both sides "LOGIC ... line 292: Undeclared identifier 'TriggersTact'"; this one -
      no warning, the triggers' block at 247-364 and the match block at 365-415, in the match both sides
      "triggers: 2 - VID 135 at 1700,1150 goes", 9 hashes the same, no DESYNC. `editor_mission.cpp`.
  617. Editor: a view wall drawn on a map whose script has its own wall no longer takes that wall's place. A map's
      script may define a wall by hand outside the editor's block (`#define VIEW_WALL0 "..."` above `// <editor>`);
      the editor showed it, but wrote its own walls numbered from 0, so a wall drawn and saved there gave a second
      `VIEW_WALL0`. The script still compiled, and the level keeps one wall per number: the hand-written wall was
      silently lost in play - no message, no log line. Now the numbers of the script's own walls are kept as the map loads
      (`mission_load`) and the editor's walls are written past them (`view_walls::editor_wall_numbers`, the gaps
      used). A wall of more than 64 points in a script was never read past an array: `read_wall` keeps up to 256 and
      leaves a longer wall out with a line; 64 is only what the editor lays. Checked: `tools/test_view_walls.cpp`
      (`number_cases`: none of the script's numbers written again); in the test rig the map vw_e2 with its wall
      written by hand above the block, one wall drawn and saved, the level run - on the build before this change: two
      `VIEW_WALL0` lines, "1 walls of 1 segments" in play (the hand-written wall lost); now `VIEW_WALL0` and `VIEW_WALL1`, "2 walls of 2 segments". `editor_mission.cpp`,
      `view_walls.h`, `tools/test_view_walls.cpp`.
  619. Mods: a number below 0 in a cell that names a thing leaves the mod out, and a damaged look of such a number no
      longer crashes the game. `damagedPicture: -1` (or 4294967295 in a table, the same int32) was taken, and on a type
      with a `nightLight` too its look kept it: 563's draw hook tested it as not 0 and `< VID count`, both true for -1,
      and read the world's VID count itself (+0x290) as the damaged picture's address. A thing of that type drawn at
      half its life or less ended the game. In the rig
      (the box, the sandbox, a stand-in mod giving the game's mortar car 25 nightLight 2, damagedPicture -1 and maxHp
      30000, so that the map's two cars keep 50 of it): the build before this change wrote in `logs\LocoFix.log`
      "crash: exception C0000005 at ... (LocoFix.dll+36D58E), reading 000004B6" (the count 0x4B0 = 1200 on the stack,
      half the life 15000 in eax, the SpriteVid draw table 0x4755C8 in ebp) and "the exception was not handled - the game
      ends" in the level's first seconds; this one leaves the mod out with "rust-signal: not loaded -
      objects\mortar_car.json: damagedPicture '-1': -1 names no object (a number is 0 to 2147483647)" and the level
      runs to its end (the same on the build merged with the stage: the cheat's victory, error.log the 3 lines of the
      run without the mod and the hiscores line of a won level). Now the merge (C++ and Python alike) refuses a number below 0 or above 2147483647 in `weaponIndex`,
      `linkNvid`, `nextGun`, `damagedPicture` and an animation's `sfx`; the look keeps a damaged picture only above 0,
      and the hook tests it so. A negative `weaponIndex` passed the engine's own signed `< weaponCount` (`ReloadVid`
      0x421630) and pointed the type's weapon before the table; a negative link was only an error line, a negative sound
      one too, a gun of 0 or less ended the list. `childNvid` is left as it is: the game's own animations have 75
      numbers below 0 there (-207, -272, ...), a child made at a spread (`Object_SpawnChildren` 0x44a1a0). Checked:
      `tools/test_mods.py` case reference-below-0 (seven mods: the five fields refused, 4294967295 too, a childNvid of
      -207 taken; on the code before this change all seven loaded); in the rig the same run without the mod 3
      "!!!ERROR!!!" lines, with the refused mod 4 - the fourth "Couldn't open 'maps\sandbox\hiscores'", the level won
      by the kill cheat; "Invalid nvid" 0. Not checked: the other four fields in the game (refused by the same test).
      `mods_merge.h`, `tools/res_tool.py`, `mods.cpp`, `mod_looks.cpp`, `tools/test_mods.py`, MODDING.md, docs/dev/mods.md.
  620. A map's script no longer crashes the game through ModVehicle or reads past the campaign map's dots. Every level's
      script declares `ModVehicle(n)` (220, `dokeys.lgc` through `header.lgc`), so any map's own code can call it: since
      576 a number of 10000 or more names a thing of the build box's groups (`g * 10000 + k`), and the size of the
      smallest int, taken without its sign as an int, stayed negative - a negative group and place, read before an empty
      list, the game gone at once. Now the size is taken unsigned, a group above 5 is none and a place counts only from
      1: 0 is the answer. The same look at our other script functions that take a number: `CampaignLayout(n, i, 5 / 6)`
      (237, the campaign map page's dots) checked the page but not a negative dot, so i -1 ... -999 read before page 0's
      dots (no crash seen, the numbers read were not 0); now any negative i is 0. The rest held their bounds as read
      (ModName / ModState, CampaignText / Places, the briefing pages, ArmyRole / PlayerArmy, SetGoal, the LAN ones
      the menu's only). `mods.cpp`, `campaigns.cpp`.
      Checked in the test rig (one machine, the build before -> this one), two stand-in maps made from sandbox whose
      `main()` calls the function once and names the answer through GetModVid's log line: ModVehicle of -2147483648 -
      the game gone in the first second (LocoFix.log: exception C0000005 in LocoFix.dll) -> "zero", the level played
      60 s; CampaignLayout(1, -1 ... -999, 5 and 6) with a campaign in the game - "read before the dots" -> "all zero";
      error.log the same lines as the game's own sandbox.
      Not checked: a host test (the functions need the game's world and its script stack); `CampaignShown`'s page used
      by the campaign page's mouse tip with a page far out of range (the tip is asked on the menu's campaign page,
      whose own script sets the page as it shows it; not made to happen, so left as it is).
  621. Mods: a file a mod's cell names can no longer lead outside the mod's folder. A picture (`imageFile`) or a sound's
      file (`file1` ... `file8`) was looked for as the mod's folder plus the cell's text and taken when such a file
      existed, whatever parts the path had; the mods' making then wrote the shadow points' copy of a mod's picture under
      `mods\.merged\shadows\` plus the same text, creating the folders on the way - so a path that climbs out of the mod's
      folder made the game write a file outside its own folder at the start (older than beta.4). Now every such cell, in a
      table, a RESTool file or a JSON file, refuses the mod ("not loaded") when a part of its path is empty (a \ or / at
      its start, or two together), only dots (`.`, `..`), holds a `:`, ends in a dot or a space, or is a device's name
      (CON, NUL, COM1 ...) - mods_merge.h `file_path_problem` and res_tool.py the same, word for word; the zips already
      refused such names of their files (mods_zips.h, now with the same list of devices). Beside it, every file the
      mods' making writes from a mod's names (the atlases, the shadows' copies, the maps' and scripts' renumbered copies)
      is checked to lie under `mods\.merged\` once Windows has read its path, before a folder or the file is made.
      The same rule now holds for the names in `mod.json`'s `"scripts"` list, which took a device's name (`con.lgc`).
      Checked: `tools/test_mods.py` json-file-paths (thirteen refused shapes in a JSON file, one in a sound's file, one in
      a table, a device's name in `"scripts"`; the mod's own file and the game's taken) in C++ and Python alike; in the rig (the box) with a generated
      mod in a scratch layout of the box's own: on the build before, the game wrote the copy into its folder's parent; on
      this one the mod is not loaded with the line, and nothing is written there. The examples and the published Gatling
      Car 1.1 and 1.2 and Gear Car 1.1 load as before. `mods_merge.h`, `mods_zips.h`, `mods.cpp`, `tools/res_tool.py`,
      `tools/test_mods.py`, MODDING.md.
  622. Mods: a file left half written in `mods\.merged` no longer refuses a network match, and such files no longer
      pile up. Since 593 each file made there (objects.res, the icons' atlases, the shadows' copies, the key) is
      written first as `<file>.<process>.new` and then put in its place. A game that ended or was stopped between the
      two - killed, a crash, or a second game started from the same folder at the same time - left that file, and no
      later start took it back (before 593 the one name `<file>.new` was written again at the next start). A match
      compares the files of `mods\.merged` by name, so the player who had one was refused although the mods were the
      same: "The two games merged their mods differently", the file named "only here". Now a match leaves names ending
      in `.new` out of that comparison on both sides (`mp_files::merged_compared`, with the build mode's pages it
      already left out), and the first opening of objects.res of a start with mods removes every `.new` of
      `mods\.merged` and its folders before the pictures are made - but one whose process number is that of a game
      running now from the same exe, which may be writing it; the log says how many. The mods' key is not moved by
      such a file either way: the making neither reads nor lists `mods\.merged`, its outputs leave `.new` names out,
      and the removal runs before it notes what it reads. Checked: `tools/test_mp_files.py` (a list with a `.new` file
      and the pages against one without compares equal; `.new` in any case left out, look-alike names kept; a real
      file only on one side still differs; 270 checks); in the rig, two games on one machine with the same stand-in
      mod and `objects.res.1234.new` planted on one side: on the build before this change the match was refused (the
      handshake's "mods" group, the planted file "only here" / "only there"); on this one it played to the end, 25
      hashes the same on both sides, no DESYNC, and the side with the file logged "1 file(s) of mods\.merged left
      being written by a game that ended first - removed". Not checked: two games of one folder starting at the same
      moment. `mp_files.h` / `.cpp`, `mods.cpp`, `tools/test_mp_files.cpp`.
  623. Mods: the two readers of a mod (LocoFix's merge and `tools/res_tool.py`) no longer differ on two values past an
      int's range. A damageVs target written as a number above the types' numbers (above 2047, 4294966296 say) was
      cut to 32 bits by the merge and became a class's target (class 0), while res_tool.py stopped with an uncaught
      error: now both refuse the mod with the usual line ("'4294966296 x2': no type 4294966296"), as for a number below
      0. The report's line of how often a car's gun fires (587) multiplied a gun's FIGHT frames by its picture's step and
      added a reloadTime in an int: a mod's frames or reloadTime as large as an int holds overflowed it, so the merge left
      the line out or said another time than res_tool.py; now counted in 64 bits, the same line from both. Checked:
      `tools/test_mods.py` json-damage-vs (2048 and 4294966296 as targets) and json-fire-big (reloadTime 2147483647,
      FIGHT 2000000000 frames): on the build before, the merge took the first and said nothing of the second, and
      res_tool.py stopped; on this one both agree. `mods_merge.h`, `tools/res_tool.py`, `tools/test_mods.py`.
  625. Editor: the coupled car's preview (596) no longer leaves a train's order with its trial car. When the preview's
      try coupled the car to a train that has an order (a patrol, a drive) at the end that made the car the train's
      first one, the join gave it the train's order as every join does, and putting the cars back as they were
      restored only the cars that were there before: the order stayed in the editor's table, kept with the trial car
      that was then deleted - a key to freed memory, which a save, Check the track and a mirror go through, and which
      a car or object made later at that address would have found as its own order. Now the table of orders is put
      back whole after each try, and the try's test-mode check, which compares the map before and after it, compares
      the table's cars too (before, it compared only the cars still on the map, so it could not see this). Checked in
      the test rig on one machine, the same steps on the build before and this one: a DRIVE TO order on a train of an
      engine and an infantry car, a car's preview hovered at both its ends and at the other trains' - on the build
      before, the table held a freed car's order after the hover in 9 of 52 tries (a probe's line); the next hover's
      trial car took the same address and cleared it. In one more job holding both builds, a hover that leaves the key
      and then a save with no other hover: on the build before the key was still in the table at the save (2 of 2
      runs), but the saved script held the same three orders as on this build - a saved script with the extra order
      was not produced. On this build all 52 tries left the map and the table of orders as they were, the same 7
      tries coupled at the end of the ordered train, and the saves hold the three orders. The other tables that keep
      an object by its address were read for the same: none takes the trial car but the train fold's note of a log
      line said once (a car later at that address may miss that line, nothing more). `editor_edit.cpp`
      (coupled_place, try_world).
  626. The Arrivals panel's times have the highest number 589 gave every other time: a day (86400 s, 1440:00 as the
      rows show it). Its rows AFTER and NOT BEFORE (the first wave) and EVERY (the next ones) still took a typed
      number up to 2147483647 seconds and went up by + without an end: on an arrival whose time was near that number
      (a map's script holds it as it is) one + overflowed it, and the row showed 0:10; a typed 99999999 was taken as
      99999 (1666:39), and + went on above it. Now a typed number above a day is held to it with the status line's
      message, + stops there, and a number above it read from a map stays as it is until it is changed (- and typing
      lower it), as on the other rows (589). Checked in the test rig on the same machine with the same posted steps: a
      typed 99999999 - taken as 99999 before this change, held to 1440:00 with the message on this one, and + there
      stays; one + on a map whose AFTER was 2147483640 - 0:10 before, kept on this one. Not checked: NOT BEFORE and
      EVERY in a run (the same two lines as AFTER). `editor_arrivals.cpp`.
  629. Mods: a zip dropped into `mods\` or `maps\` is no longer refused now and then with "cannot be written" when the
      computer is busy. The game unpacks a zip into a folder of its own (`.zips\.unpacking`) and then moves that folder
      into place in one step. Windows refuses to move a folder while a file in it is open, and a file written a moment
      ago is often opened briefly by a virus scanner or the search indexer; under a busy processor that takes longer,
      and the move failed with "access denied". The player saw "the mod <id> not taken: mods\<id> cannot be written"
      (or the map's line) at that start; the zip stayed where it was and the next start took it in, so nothing was
      lost. It was seen in the tests (`tools/test_mods.py` gave 138 or 139 of 140 now and then, on either side); the
      released versions have it too. Now each such move (the mod's folder into place, an older folder put away and
      back, the zip to `.zips`, a map's folder from the editor's import) is tried up to 8 times 50 ms apart when
      Windows says denied or in use, and the log says when one needed more than one try ("mods: zip: <n> move(s)
      needed more than one try"); `tools/mods_zips.py` does the same. Checked: on this computer, the zip of an
      example mod taken in 200 times in fresh folders and 200 times in one folder deleted and written again, with a
      build running and 16 busy processes: before, 2 to 5 of 200 refused on each side, each time the move of the
      unpacked folder with error 5; after, none of 400, with 3 to 5 moves needing a second try; `tools/test_mods.py`
      140 of 140 ten times in a row; in the test rig the same zip dropped into `mods\` was taken in with the usual two
      lines and the next start had nothing to take. Not checked: a map's zip under load (the editor's import uses the
      same retry), other virus scanners than the one of this computer. `mods_zips.h`, `mods.cpp`,
      `editor_exchange.cpp`, `tools/mods_zips.py`, `tools/test_mods.cpp`.
  630. The example mod night-lights and the guide's snippets no longer put "!!!ERROR!!!" lines into error.log. Its three
      lights (the beacon's, the tree's day and night ones) copy the game's light spot 555, whose animation STAND asks for 5
      frames, and have a picture of their own of one frame: the engine's Vid_Read (0x44dd80) wrote "VID [n]: 0 Missing
      noCadr for noAnimCadr and noDir" for each as the game started with the example on, and dropped the animation - the
      light showed its first frame, its only one, so nothing looked wrong. Now each says `"animations": { "STAND": {
      "frames": 1 } }`, and MODDING.md's two snippets do the same with one sentence of the rule: a picture of your own
      needs as many frames as the animations of the type it copies ask for. The other five examples give their pictures
      their frames or use the game's. `examples/mods/night-lights/objects/beacon.json`, `tree.json`, MODDING.md.
      Checked in the test rig (one machine, the stage build; a sandbox copy at night, the six examples on): error.log's
      "!!!ERROR!!!" lines 6 with the examples as they were (the three noCadr ones), 3 with these, 3 without mods; the
      tree with a light and the red beacon placed in the editor and the map run: the pools the same by night, in the
      editor and in the level, the pictures alike but for what moves. `res_tool.py mods` gives the three STAND 1.
      Not checked: the light by day and in the evening (only the frame count changed, the picture is the same).
  631. CI runs ten tests that no line of `.github/workflows/ci.yml` ran (each passed when run by hand, but a test nobody
      runs rots): the waters' model (`test_water_layers`), the campaigns' map pages (`test_campaign_way`), the rows past a
      map's last GRID row (`test_ground_rows`), the editor's height rule and height tag (`test_height_rule`,
      `test_height_tag`), the launcher's version rule (`test_release_versions`), and the cryptography of the match and
      the wormhole: `test_wormhole_crypto` against the Python libraries the wormhole tool runs on (installed in its
      step), and the standards' vectors of SHA-256 / SHA-512 / HMAC (`test_sha256.cpp`), X25519 (`test_x25519.cpp`) and
      SHA-1 with hashcash stamps (`test_hashcash.cpp`) - those three run by nobody since they were written. Their
      programs are built first by the new `tools/build_test_program.py`, with MSVC as the other compiled tests. And a
      test added to `tools\` is no longer forgotten: `tools/test_ci_lists.py` fails when a `tools\test_*.py` is not on
      a `run:` line of ci.yml, or a compiled `tools\test_*.cpp` is neither on one nor driven by a tools `.py`, unless
      its list of the ones left out gives the reason - `test_mods` (a built game's `objects.res`), `test_script_value`
      (the game's `Steam.exe`), `test_setup_language` (the editions' game files), and the hand tools
      `test_mod_icons.cpp` and `test_vid_shadow.cpp` (a game folder, the game's pictures), all run by hand. Now 45
      `.py` tests (42 run by CI) and 32 `.cpp` (30 run by CI or driven by a `.py` test). Checked: every `run:` line of
      ci.yml from a clean export of the committed tree, with only what the steps before it give; the checker with a
      stray `.py` and `.cpp` added.
      Not checked: a run on GitHub's own machine (`windows-2025`).
  632. Editor: a map's title with letters outside ASCII is saved again as the menu font and the script take it, and
      no title ends the game. Since v0.2.15-beta.3 the table that turns a title or header into capitals and ASCII
      (Mission settings' TITLE and HEADER, written as the script's "// title:" line and BRIEF_HEADER) was text that
      had been encoded twice - 36 characters against its 18 names - and so were the letters ß, Ё and the Cyrillic
      range below it. Polish letters were dropped ("Łódź Żółć Ąę" saved as "D"), German Ä gave "A" and Ö, Ü, ß were
      dropped ("Äpfel Öl Über Straße": "APFEL L BER STRAE"), every Cyrillic letter was dropped, so a Cyrillic-only
      title was refused ("The title of the map") and such a map could not be given its settings at all; and a title
      with a character the broken table held past its 18th place - the en dash, the per mille and degree signs, the
      Czech capital T with caron (which the title's capitals make from ť) - read a name from past the table's end and
      ended the game. Now the table holds the letters by their code points (Polish, German, Hungarian: as before
      4cb9d8da), a check at compiling time keeps a name for each of its letters, ß gives "SS", Ё "YO" and the
      Cyrillic capitals their Latin letters again. Added (not a repair): the Czech capitals Č Ď Ě Ň Ř Š Ť Ů Ý Ž give
      C D E N R S T U Y Z; before they were dropped. A map saved in between keeps the title it was saved with (the
      letters left out): a save writes the title it read, so only typing the title again in Mission settings
      gives it back. Checked: `tools/test_ascii_upper.py` (the function taken from the source and built alone, 14
      cases: each language's letters, the characters outside the table, quotes, the length; it does not build from
      the source before, whose letters are wide-character constants of two characters); in the test rig on one
      machine, the four titles above and "Tť – 30° Ť" put in by the test mode's settings file (the same check as the
      window's OK) and the map saved after each: on the build before "D", "APFEL L BER STRAE", the Cyrillic title
      refused, and the game ended at the fourth (an access violation in LocoFix.dll); on this one "LODZ ZOLC AE",
      "AEPFEL OEL UEBER STRASSE", "MOSKVA" and "TT  30 T", each in the title line and BRIEF_HEADER, and the game
      closed normally.
      `tools/check_double_encoding.py` (a CI line) now finds text encoded twice in any UTF-8 file of the repository;
      it found this table and BUGS.md F27's square sign, repaired here too. `editor_mission.cpp` (ascii_upper),
      `tools/test_ascii_upper.py`, `tools/check_double_encoding.py`.
  633. Mods: a map once opened no longer refuses later network matches on other maps. When a map's script names a
      mod's type by name with a number that differs in this game (605's `1300/*mod:name*/`), the game opens a copy of
      the script with the number put right; that copy was written to `mods\.merged\scripts\`, the folder of the mods'
      scripts joined for the level, which a match compares whole. The copy stayed there, so two players with the same
      mods and the same numbering were refused ("The two games merged their mods differently", the copy "only here")
      once one of them had opened such a map - on any map, a week later - and neither could do what the page said.
      606's own advice led into it: a player who deleted `numbers.tsv` as told and then opened one of their own maps
      made under the old numbering was refused at the next match. A script at the game folder's root named
      `level.lgc` or `check.lgc` would also have taken the name of a joined file there. Now the copies are written
      to `mods\.merged\.renumbered\`, which nothing a match compares reads (the "mods" group lists the top folder's
      files, the scripts' tree and the light looks read `mods\.merged\scripts\`, and no mod's folder starts with a
      dot). Both sides still open the same bytes for the match's map: the copy is made only from the map's own script,
      which the handshake compares, and the merged objects.res and numbers.tsv, which it compares too. Copies an
      earlier build left in `mods\.merged\scripts\` are removed at the start (its own `.lgc` files but `level.lgc` and
      `check.lgc`; the mods' folders below are not looked into; LocoFix.log "renumbered copy(ies) ... removed").
      Checked: `tools/test_mp_files.py` (which leftovers are removed and which are kept; the copies' folder outside
      the joined scripts; 286 checks); in the test rig, two games on one machine with twelve stand-in mods, both
      plain, A opening a stand-in map whose script names a type with another number ("93 mods' numbers by name, put
      right"), then a match through the menu on another map: on the build before, refused ("the mods' scripts
      496deb89 vs 811c9dc5", the copy "only here" / "only there", the page "The two games merged their mods
      differently"); on this one, with a leftover copy planted on B where the build before wrote it (removed at B's
      start), the match played, 34 hashes the same on both sides, no DESYNC; then B given a history, its
      `numbers.tsv` deleted and the map of the old numbering opened first - the match played (30 hashes the same);
      and a match on that map itself, both sides opening the copy - 31 hashes the same. The error lines of each
      start equal the build before's. Not checked: two computers; the editor's own opening of such a script (it uses
      the same hook); a copy left by an earlier build in a game folder played by a build before 633 and this one in
      turn. `mods.cpp` (script_copy, remove_old_script_copies), `mp_files.h` (SCRIPT_COPIES, old_script_copy),
      `tools/test_mp_files.cpp`, `docs/dev/mods.md`.
  634. Editor: a map whose script holds a long factory plan opens at once. read_factories read a plan entry's values
      through a column taken as a whole copy of its array for every value (some 15 a plan entry), so N entries cost N x
      N copies: in the rig on the box (the stage build 51169c96) trigca with `#define PLANS 50000` and plan_first /
      plan_type / plan_fx / plan_fy / plan_when of 50,000 values (a 1.4 MB script, another player's map) took 160 s
      from the level's load to the map shown, 5,000 entries 0.9 s, the map's own 2 entries 0.5 s; no crash. Now each
      column is read in its place (by reference) and the entries are held to the places plan_first[] and plan_type[]
      have (map_columns.h, as 611's readers): on the same machine 0.6 s, 0.5 s, 0.6 s. What a well-formed map reads is
      the same: sandbox and SHEN-KA-DOO (the repository's maps with a plan; 2 and 12 entries, 9 of them built again
      when lost) opened and saved on the stage build 4556ea3e and on this one give their scripts byte for byte.
      `editor_mission.cpp` (read_factories).
  635. Editor: a map changed after it was loaded again keeps the pumpkins' and the arrivals' fights' new numbers. Three
      lines the editor writes only when their setting is on - `PUMPKINS_SOW` (PUMPKINS YES), `FIGHTS` (an arrival that
      fights) and `PVP_UNITS` (a match map, since v0.2.15-beta.3) - were missing from its own list (OWN): a map saved,
      loaded again and saved kept the old line as the author's own and wrote it after the editor's, and the later one
      wins. A setting the map maker changed then did not act: in the rig on the box (the stage build 51169c96) trigca as
      a match map with pumpkins up to 20 and an arrival that fights once, saved, loaded, changed to pumpkins up to 100 and
      the arrival three times, saved and run: 4 pumpkins sown, not 20, and the second and third waves did not fight
      ("all 1 fight slots taken - its train drives to its point"); turned off instead (pumpkins NO, the arrival not
      fighting) the old lines stayed but acted on nothing (their runner lines are gone); `PVP_UNITS` was twice, the same
      14. Now each is written once: the same run sowed 20 and the three waves fought, and a third save after another
      load still has one line each. `logs\error.log` the same five lines before and after (RES of the map twice, of
      `_run`, SPRITE -1 twice). A map saved by an earlier build with such a doubled line is put right by its next save.
      `editor_mission.cpp` (OWN).
  636. Mods: the colours of a mod's types (591) are bounded. Each colour of one picture is loaded apart under a
      spelling two letters longer than the last, and nothing bounded their number: in the rig on the box (the stage
      build 35616464) a mod of 130 types of the game's lamp picture `vid\151.vid`, each in another colour, started and
      played, but from the 104th colour on the game could not open the picture (`logs\error.log` 27 times "Couldn't
      open 'vid\.\.\...\151.vid'", 31 lines in all), those types had no picture and the editor could not place them.
      One picture now takes 16 colours for all mods together (enough for the five ready colours and eleven of levels;
      the spelling stays at most 34 letters over the plain name); past them "warning: <mod>: <type>: colour ... - left
      out: its picture ... is loaded apart in 16 colours already (all mods), the most one picture takes - it keeps its
      picture's colours", and the limit line says "coloured pictures: n MB of 32 (the pictures loaded apart for the
      mods' colours, all mods; 16 colours of one picture at most)". The same mod after it: 16 types coloured, 114
      warnings, error.log 4 lines (the map's and `_run`'s RES, SPRITE -1 twice; no Couldn't open), the last two types
      placed and played in the picture's own colours. Two kinds of copy did not count against the 32 MB: a table's
      cell naming the game's picture with `/` (`vid/944palx3.vid` was not the game's `vid\944palx3.vid`) - 40 such
      rows of the 11.6 MB picture in other levels said "0.0 MB of 32" while the game took 677 MB (202 MB without the
      mod); now such a cell is spelled with `\` as a JSON file's is, two copies are taken (23.3 MB of 32), 38 rows
      warn, 230 MB - and a mod's own picture in several colours. A copy now counts by where its file is: a mod's own
      picture every copy after its first (its size from the mod's folder, the file not read), any other the game's
      folder, every copy, whether a game's type shows it or not (`vid\generatorslow.vid`, which none shows, counted
      nothing before). The `\` reaches every cell of a table that names a file of the game's, not only pictures (a
      sound's files too): a table mod that wrote `/` there now merges to other bytes than before - the same on both
      sides of a match (one build), but two versions' merged files differ there. The same spelling put right a second
      mod refused for a `.` part it never wrote: a mod copying a table's coloured type (`"base": "pairA:statue"`, its
      picture `vid/151.vid`) was "not loaded - ... base 'vid/.\151.vid': a file's path stays in the mod's folder ...";
      now it loads with the copy already made. A coloured type of the mod's own picture that `colours.tsv` gives a
      game VID's number wears that VID's army colours in play: a warning says so (the colour is kept, as before). The
      591 test map by day with its mod looks as before, the same four types coloured, error.log the same 7 lines.
      `mods_merge.h` / `res_tool.py` `colour_lines` (COLOURS_MOST, `own_pictures`), the table reader, `mods_limits.h`;
      test_mods `json-colour-cap`, `table-colour-slash`, `json-colour-own`, `json-colour-game-file`. Script function
      162 (GetVidData) for VID_GAMMA returns nothing of the painted colour (it logs "GetVid type"), and the colour
      enters no hash of a match - read in the exe, not run. The rig's AFTER ran on the fix at 38429520 (LocoFix.dll
      E6F19C72...), before the merge of the stage's e6c60df3 (494: editor files and the packs only).
      Not checked: the count of a mod's own picture and of a game's file no type shows - in the tests only, not in
      the rig; how the editor's palette shows the types past the 16; a long game folder - in the rig the folder was
      41 letters (C:\j636-...-cap\), the 104th colour failed at 262 letters in all, the 16th spells 34 letters over
      the plain name; a match that plays with such mods (its handshake compares the files of 591); the cost at the
      start.
  637. Editor: a train's plan (494) put right after its review. (1) Each enemy GUARD step took one of the AI's 10
      posts, the same point twice two, and past the tenth the step was written as the AI's attack (ATA_FIGHT): it
      played as an attack and was read back as ATTACK with its point gone; the panel's warning counted step 1 only.
      Now a point an order or a step guards is one post however many steps guard it, and an order's or step's guard
      past the tenth is written as the runner's guard of its point (-7, 150 px round it), read back as GUARD with its
      point; the save logs each such step, naming the train and the step, and the click on GUARD says how many posts
      the map has (MsgOrderPostsOver). The queue's and the arrivals' posts are numbered as before (a map without such
      orders saves the same script). (2) An enemy's TARGET step whose target was gone never went to its AI: as the
      last step under KEEP THE LAST the train stood for good while the TARGET row's tip promised the hand-over. Now
      that step hands over as a single order does; any other step goes on to the next, and the tip says so. (3) A
      FIRES AT A POINT step played nothing unless a train's step 1 fired (the runner's fire lines were left out): the
      steps count now. (4) An enemy's AI step with no free AI slot stalled the plan with no line: now one line ("no
      free AI slot ... tries again every second") and its NEXT AFTER counts from that first try. (7) The ORDERS row's
      tip and the order's warning no longer check a WAIT step as a point at 0,0, and check a later step from where it
      starts (step_start), as the ROUTE tip does. (8) Every step after step 1 lasted a second longer than set (its
      time began at the next second): it begins when the step is given now; a WAIT of 0 s read from a map shows 0 S,
      not 1 S. (9) NONE on step 1 takes the whole plan, and now says so ("the plan's other n steps went with it"). A
      plan's train writes at most 200 lines of its plan into the game's log (logs\error<date>.log, every game,
      released ones too), then one line that says so - its route's, steps', targets' and fire lines alike (`PlanSay`):
      a REPEAT of steps that end at once wrote two lines a second for a whole match, and one of two fire steps five. A
      map with a fire at a point and no plan gets a `PlanSay` of its own that writes every line (a new mark of the
      runner's lines, FIRES_NOPLAN): its script is not the one it saved before (the stub, the fire lines asking it,
      `OrderSalvo`'s fifth argument), its lines in play are; every other map without a plan saves the script it saved
      before. A first form of the bound guarded the fire-at-a-point line with a PLAN line; on a plan map without a
      fire that line is left out, so the guard took the next statement, the WAIT step's branch - each step counted
      once more with no line written (the 200 reached after 134) and, past the 200, a WAIT step would have been
      skipped: a marked line of the runner must never guard a line of another mark. Entry 494 and editor-mission.md's
      design put right where they said what the code does not (an enemy's later PATROL step is the runner's; AT A
      POINT is in FIGHTS; + STEP gives a WAIT of 10 s; seconds, not m:ss; "step 2", not S2; copy and paste drop the
      plan; the player's order's rule is every order's). Left as it is, said in GUIDE / PRZEWODNIK: a train rebuilt
      when lost starts its plan at step 1 from where it is built - an AREA step 1 watches from there, not from the
      lost train's place (the place the runner holds at the loss is the step's then, not step 1's). The rig on the
      box, BEFORE on the stage build e6c60df3 (a copy, its DLL's hash checked), AFTER on this commit's: two enemy
      arrivals guarding (2 posts) and the enemy train's plan of 10 GUARD steps over 9 points (step 10 at step 2's
      point), REPEAT, saved, loaded, saved - before, steps 9 and 10 written ATA_FIGHT (read back as ATTACK); now step
      9 is written -7 and read back as GUARD 1000,1375, the save's log naming "the train of VID 20 at 1810,1129, step
      9", and step 10 is step 2's post (ATA_STAND3). A plan of three TARGET steps whose targets are missing, REPEAT,
      120 s: before, 252 ORDER lines; now 202 (the plan's first line, 200, and at 103 s the line that the rest are
      left out). Two FIRES AT A POINT steps of one salvo each, REPEAT, 90 s: before 475 lines, now 202 (the last at 41
      s). A fire at a point without a plan: 8 lines before and after, the same text. A drive, a FIRES AT A POINT step
      every 5 s three times, a drive: before, "slot -1" and the next step a second later; now salvos at 6, 11 and 16
      s, then the next step. A drive, WAIT 10, a drive: before, the wait at 6 s and the next step at 17 s; now at 16
      s. NONE clicked on step 1 of a plan of three: before, "patrol: none"; now "orders: none - the plan's other 2
      steps went with it (undo brings them back)". Check the track with a step 2 whose way point's rail was deleted:
      "step 2: point 1 at 904,1286 is no longer on the track", before and after. 494's round in the same runs: the
      plan made by hand, saved, loaded and played - steps at 1, 19, 40 s, stop at 51 s before; 1, 19, 39 s, stop at 49
      s now (its WAIT 20 a second shorter, as (8)); the block of an AREA order with its steps moved and mirrored as in
      494; the match on the saved plan map the same before and after, 9 ORDER lines a side, the two sides alike, no
      hash apart, three `!!!ERROR` lines a side; every case's `!!!ERROR` lines as before (4, 5 for the map saved and
      loaded). Three enemy trains of four GUARD steps each were not run (the test map has one enemy train; the test
      file places none): the one train's plan above takes the posts past ten the same way. Not checked: an enemy's
      TARGET step handing over to its AI once its target is destroyed - four tries on the test map destroyed no target
      (a car of the player's train at the editor's place, which in play stands elsewhere; the same car where it
      stands, the player's train destroying the enemy first; the player's building VID 152, not a unit; its building
      VID 104, repaired to full while the enemy wore down); an AI step with no free slot (4) - a map whose AI holds
      every slot was not built; the ORDERS row's tip itself (7), which the rig cannot read; the 0 S of (8)'s WAIT read
      from a map, shown in the panel; TipTarget's new sentence and the two new messages are English in cs, de, hu and
      ru until the translations' round. `editor_mission.cpp` (settings_block's post, mission_ai_use, orders_fire,
      OrderTry, OrderTarget, StepTact, PlanSay), `editor_edit.cpp` (order_problem, plan_time_rows, set_train_order),
      GUIDE, PRZEWODNIK, editor-mission.md.
  638. Editor: zoomed out on a map smaller than the window, a real click on what the editor draws over the black
      beside the map acts again - the time of day's and the music's plates, the volume, the status lines, the bar's
      ends, a panel reaching there (issue 454, the maintainer's report of 2026-12-23 on v0.2.15-beta.4-178). Windows
      asks the window what lies under the cursor before it sends a button's message. The engine answers "the game
      area" only for a point of its view (Mouse_HandleMessage 0x417a10) and gives any other to DefWindowProc at
      0x418525 as screen scaling rewrote it - the game area's corner plus the logical point, which zoomed out far
      enough lies past the game area itself - so no press and no move came there; over the map the plates worked. The
      test rig's clicks are posted messages, which skip that question, so they always acted. While a level is held a
      point of the client area, judged from Windows' own point, is now the game area's. A left press there acts on the
      editor's interface under it; on the black alone it is a click on nothing - an open context panel closes, else
      the Select tool's selection goes - and no tool paints, raises, places, lays or deletes at a point off the view.
      The right button ends or cancels there as on the map (a line, a wall, a pick, back to Select), its branches that
      act at a point held back; the middle one pans. The mouse there is no point on the map (no preview, hover or
      hint); a drag or a stroke under way keeps its point (as the editor knows it: any drag, a stroke, the pan), and
      Ctrl+V pastes where the cursor last stood on the map. A drag let go over the black puts the object past the
      map's edge, as before 638 (not this change's). The title bar, the frame and the window's buttons keep their
      answers; Run and play are as before. A press on a plate is written to `LocoFix.log` ("edit: plate NIGHT pressed
      (past the map's picture)"). `editor.cpp` (the hit test), `editor_edit.cpp` (take_mouse, map_mouse, the press
      past the picture), `screen_scaling.cpp` (scaling_hit_in_client); `test_game.ps1`'s H / U take a point above the
      game area (the title bar). Checked in the test rig on the box, in a 1920 x 1080 window, with real input
      (SetCursorPos and mouse_event, the game in front; test mode on, LOCOFIX_DET_HUMAN=1, so the real mouse plays),
      the frozen candidate e6c60df3 and the fix, the same steps: on l13 (3072 x 2304) zoomed out to the whole map, the
      presses on NIGHT and MUSIC >| over the black did nothing before and act now; over the map at the level's own
      zoom EVENING and >| acted in both; a press on the black alone with Ground height chosen, a press on a plate let
      go over the black and a press on the title bar wrote no stroke, no placing and no press line. On l01 (1024 x
      768) zoomed out NIGHT lay past the picture too, but its logical point (about 1100) stayed within the 1920 of the
      game area, so the build before acted there as well. With posted input on l13 zoomed out, against the stage
      0bdcc424 on the same machine: Ctrl+V over the black pasted at -904,640 before and at the last map point now; a
      right press there with Paint began a stroke at -420,1280 before and nothing now, with the Select tool it opened
      a water's panel there and now goes back to Select; a middle click in the Track tool looked for a rail there
      before and nothing now; a left press on the black closed the open context panel or dropped the selection; a
      Paint stroke out to the black and back ended as before. `logs\error.log` the same three lines before and after
      in every run (RES of the map, SPRITE -1 twice). Not checked: a real hardware mouse (the maintainer's own test;
      the rig's input is SetCursorPos and mouse_event) and a real drag past the picture, the wheel and the keys with
      the cursor over the black, full screen. In play the same answer stands (not changed).
  639. The lists of unit types longer than their cells (582) show their pages alike in all four places - the editor's
      Vehicles palette, a factory's BUILD LIST, a held [+ CAR] (an arrival's or a factory entry's), a factory's list
      in play: "<<< 1-18 OF 40 >>>" above the list at its right end, the mark in capitals between the palette's two
      arrows, each arrow only when there is a page that way (`type_list.h` `list_band`, one band for all). Before, the
      editor's mark was in small letters ("1-18 of 40") and the play's in capitals; the palette's and the BUILD LIST's
      arrows were on the window's bottom bar while their mark stood in the strip above the title, the held strip had
      its arrows at the band's two ends, the play's beside the two rows. The bottom edge holds no band in two of the
      places (the BUILD LIST's rows CHOSEN ... run on under its cells, the play's rows stand on the engine's bar); the
      top holds it in all four at interface x1 and x2 without covering a row or a button. The windows' own arrows stay
      on the bottom bar (the help's pages, an arrival's way back, a factory's way back to its queue). The palette's
      strip keeps ALL OBJECTS / VEHICLES at its left where it fits beside the band, else the band alone (the title
      names the group); `tools/check_lang.py` checks the band against the strip in every pack and names where a header
      gives way (Hungarian's ALL OBJECTS with any page, Czech's and Polish's with a search's hundreds). One text:
      `ListShown` as it was, the capitals made in code (`capitals`, now in `type_list.h` for both sides). The wheel,
      the pages' sizes (18, 18, 12, 20), the cells and a click on a cell are as before. Help page 69 says where the
      band is, in the six packs (its Hungarian example now reads as the mark does, "1-18, ÖSSZESEN 32"). Checked in
      the test rig on one machine (the box, 100 %), the same four places at x1 (1024x768) and x2 (1920x1080) with 40
      types (a stand-in mod of 26 cars) on the build before this change and on this one: the band's place and letters,
      and in each place a click on the arrow and a wheel step over the cells still turning the page (the mark's
      numbers in the shots; in play also the log's "factory menu: page"). Not checked: another language's band in a
      run (check_lang's widths only), a held strip's page turned by a click (it turns by the pointer resting on the
      arrow, as before). `type_list.h`, `editor_panel.cpp`, `editor_factory.cpp`, `editor_rows.cpp`, `depot_rows.cpp`,
      `tools/check_lang.py`, the six `edithelp69.txt`, GUIDE.md, PRZEWODNIK.md.
  640. Mods: one picture takes 256 colours, not 16. A coloured copy was spelled with one more `.\` for each colour of
      its picture, so 636 stopped at 16 to stay short of the length Windows opens. The engine keeps a loaded picture
      by its name's bytes (World_LoadVid 0x4219eb, a plain strcmp: no case and no `/` or `\` folded), so the copies
      now differ by which separator ends each of eight `.` parts before the file's name (`.\` or `./`, by the bits of
      the copy's number): 256 spellings, every one 16 letters over the plain name, which Windows opens as the same
      file; none is colours.tsv's own single `.\`, and a mod's cell never has a `.` part (621). `picture_plain` drops
      every `.` part, so it reads 636's spellings too. In practice the 32 MB is now the only bound (256 colours of
      `vid\151.vid`, 3 KB, are 0.7 MB); past 256 the same warning as in 636, and the limit line says "256 colours of
      one picture at most". In the rig on the box, the same job before (the 636 build 38429520, LocoFix.dll
      E6F19C72...) and after (6482348B...): the mod of 130 colours of `vid\151.vid` gave 16 types in their colours and
      114 warnings before, all 130 coloured and the last two placed in their colours after; `logs\error.log` 4 lines
      in both (the map's and `_run`'s RES, SPRITE -1 twice); the table of 40 rows of `vid/944palx3.vid`, the pair of
      mods and the 591 test map by day the same before and after (23.3 MB of 32, 0.1 MB, 0.3 MB; error.log 3, 3, 7).
      `mods_merge.h` / `res_tool.py` `picture_apart`, `picture_plain`, COLOURS_MOST; test_mods `json-colour-cap` (257
      colours of one picture over two mods: the 257th and 258th warn), `json-colour`'s spellings. With it, the Python
      tool (`res_tool.py`) no longer ends in a traceback ("AttributeError: 'NoneType' object has no attribute
      'lower'") on a table's column with no near name, such as `base`: it gives the game's warning, "no column base in
      objects - left out", and goes on (`like_name` lowered a name it had not found yet); test_mods
      `unknown-column-far`. Not checked: a colour past the 130th in the rig (256 only in the tests); how the editor's
      palette shows them; a match that plays with such mods; the cost at the start.
  641. Mods: a type's colour of its own on its cell of the editor's palette. The cell was made from the picture's
      pixels as they are, so two types of one picture in two colours looked the same there (591's note). Now
      `mod_icons.h` `palette_layers` paints the first picture, and each linked part by its own, with the engine's
      shift before the cell is made (`colour_own`): the levels as the script's value, Gamma_FromScriptInt (0x442300),
      per channel c x (256 - darken) / 256 + brighten (Color_ApplyGamma); a ready colour by the levels that bring the
      picture's average of up to 16 frames to its target (as editor_vid_colour.cpp `ready_value`). Integers only, from
      the picture file's bytes (its PAL, not the screen's 16-bit format), because the atlases in mods\.merged\ are
      among the files a match's handshake compares (mp_files.cpp); the editor averages the loaded picture, so a ready
      colour's cell may be a step or two off the play's. Only a palette picture is painted (the engine paints only
      those); a car of the Vehicles groups keeps its grey icon; a colour the merge left out (a unit, past 256, past 32
      MB) leaves the plain cell; no icon place more is taken. The colour is in the key of the made pictures (593:
      `made_of_hash` hashes every own value), so a changed colour makes the atlases again. A kind a map colours
      (KIND'S COLOUR, a script) keeps the picture's own colours in the palette - the atlas is made once, at the start;
      it stays on the plan. Python has no twin of the atlas step; `test_mods_limits` checks the shift on fixed pixels
      (Gamma_FromScriptInt of 0xe83917, levels, a ready colour by the average, none, a picture without a palette). In
      the rig, a stand-in mod of four types of `vid\151.vid` (red and blue by levels, moss, none) and a unit of 115
      with rust, the palette searched for LAMP: on the box before (640 build, LocoFix.dll 6482348B...) all four lamps
      alike at x1 and x2; after (194862be, 0B542B99...) red, blue, moss and plain apart, the unit's cell plain,
      mods.txt's icon lines the same as before, `logs\error.log` 3 lines in every run (the map's RES, SPRITE -1
      twice); a second start with only lamp_red's colour changed to green: its cell green, 944pal*.vid's SHA-256
      changed. The same build on laptop 1 (125 %) wrote 944pal.vid, 944palx2.vid, 944palx3.vid (ADC5C26C...,
      EAB8DC60..., 46E0036B...) and 455icon*.vid byte for byte as the box. Not checked: a match that plays with such
      mods; a linked part's own colour in the rig; a type with its own icon PNG (left as it is); the cost at the
      start.
  642. Mods: the palette's cells in a ready colour cost less to make; three small words and twins (the delta review
      2d). (1) A type in a ready colour (591, 641) read its picture's file whole once for each frame its average
      samples, twice more for its HEAD, and again for every type of that picture and colour and every one of the three
      palette atlases. Now the file's chunks are read once for a picture (`mod_icons.h` `sprite_frame` and
      `picture_average` take them read), and while the atlases are made (`ColourCache::Scope` in mods.cpp
      `write_icons` and the palette's own cells' check) the value of a picture and colour is found once and taken by
      every later type and atlas; outside a scope nothing is kept. Not the review's example: vid\944palx3.vid (11.6
      MB) is a texture, so its type's first picture does not read and no colour is painted; the largest sprite with a
      palette is vid\115.vid (2.2 MB). In the rig on the box, one job each, mods\.merged\ removed before every start:
      a stand-in of 20 types of vid\151.vid and 20 of vid\115.vid (colours.tsv own) in moss - the start line's
      palettes 1745, 2008, 1937 ms before (the stage 5179b19c, LocoFix.dll 47ADD27A...) and 811, 828, 791 ms after
      (d7c5b941, 30784C95...; the icons' part, not changed, about 1150 ms before and 890 after: the box was quicker in
      the later job - an earlier job of 1515dbe2, the same code with an assignment in a condition, gave 1002, 1016,
      977 beside 1150), the atlases' SHA-256 the same before and after (944pal.vid DDD279E7..., 944palx2.vid
      25E19E90..., 944palx3.vid 364E6E68..., 455icon*.vid alike); 641's stand-in alone gives the atlases of 641's
      proof byte for byte (944pal.vid ADC5C26C..., 944palx2.vid EAB8DC60..., 944palx3.vid 46E0036B...) before and
      after; `logs\error.log` 3 lines in every start. What is left of the palettes' second is older than 641: each
      cell reads its picture and fits it (591). (2) The average samples every (frames / 16)-th frame - all of a
      picture of up to 31 frames, else 16 to 24 of them -, as editor_vid_colour.cpp `average_colour` does (the same
      rule); the words said "up to 16" there, in mod_icons.h, mods.md and editor-ground.md and are true now (641's
      entry is left as written). (3) The Python tool read colours.tsv's number for 636's warning ("gives it the army
      colours of the game's n") with int(): "--5" was 5 and a digit of another script a number, where the game
      (mods_merge.h `parse_int`) reads neither; `res_tool.py` `parse_int_as_game` reads it as the game does. test_mods
      `json-colour-own-number` ("--5", a full-width 5, "+5", " 5 "); test_mods_limits: a value kept in a scope, none
      outside. Not checked: a mod of many pictures each in a ready colour; the time on laptop 1; a match (the atlases'
      bytes are unchanged).
  643. Three small things after 639 (the lists' bands). The editor's palette with a search typed redid the whole
      search 11 times a frame (its band's mark, its arrows and their tips each asked for the objects again; 582 did it
      6 times): `editor_panel.cpp` `palette_page()` now reads the page once - what it shows, its mark, its two arrows
      - for a frame's drawing and once for each tip, nothing kept between frames, so nothing can go stale when the
      search, the group, the page or the mods change; `object_at` and `palette_arrow_at` take what was read. Measured
      in the test rig with builds carrying a counter that is not in the code (a MEASUREMENT only; the box, search "e",
      41 objects, x1 and x2 alike): 6 runs a frame on 582 (e6c60df3, about 0.15 ms), 11 on 639 (7cd55ca1, about 0.25
      ms), 2 on this one (about 0.07 ms) - the drawing's and the status line's. In play the wheel over the empty strip
      above the factory's upper row, left of the band, turned the list's page where it zooms the map: `depot_rows.cpp`
      `over_list_area` takes the cells' box and the band's box (from the arrow there is to the band's other end, the
      mark between) apart, not one box round both; the wheel turns the page over the cells and over the band, and
      zooms everywhere else - the place being the engine's own mouse point, so over the black beside a map smaller
      than the window, past the engine's view, where Windows gives the game no move in play (638 changed that only for
      the editor), the wheel does what it does at the last point the pointer had in the view (from the code, not in a
      run) (582 had one box round the cells and the arrows beside the rows; before 582 the list had no pages).
      `tools/check_lang.py` names `type_list.h` for `capitals`. The band's right end equals the factory's rows' only
      with an 8 px font: every pack's font8x13 has the same 9 x 14 px cells (Czech its own letters in them), so none
      differs. Checked in the test rig on one machine (the box, 100 %) on the stage's frozen build (7cd55ca1) and on
      this one, at x1 and x2 with 40 types (a stand-in mod of 26 cars): the palette with a search typed the same in
      the shots; in play the wheel over the cells and over the band turns the page on both, over the strip beside the
      band the page before and the zoom now (the camera's numbers), over the map the zoom on both (at x2 the camera
      was already at the end of its zoom after the strip's step, so the map's step left it as it was - not checked
      further). Not checked: a long search with mods of thousands of types (the count of runs is what changes; their
      time grows with the palette). `editor_panel.cpp`, `depot_rows.cpp`, `tools/check_lang.py`.
  644. Editor: with the cursor on the black beside a small map (638) the keys and marks that work at the cursor no
      longer take the view's top-left corner for its place. There the mouse is no point on the map, and three paths
      still read it as one: C and its mark (the selected car's end nearest the corner was taken, and the status line
      said so), R / E of the Place tool (turned along a track at the corner or as where none is), and the view wall
      under the cursor (lit and named when one of its points lay near the corner). C and R / E act at the mouse, so
      they now work at the last point the cursor stood on the map, as Ctrl+V does - for the key and its mark alike, so
      the mark shows what the key does; with no such point C says to point at a car's end, and R / E turn as where no
      track is. The view wall's highlight takes no wall there. A middle press on the black no longer starts a rail's
      deletion: let go at the view's corner in the Track tool it deleted the rail there. `editor_edit.cpp`
      (AtLastMapPoint, coupling_now, turn, placed_along_track, draw_view_walls, the middle button; take_mouse back to
      its one argument). From the code: a double click comes as two presses (the window's class has no CS_DBLCLKS),
      and in the editor screen scaling's black bars are the zoom view's (a held level smaller than the window always
      has one), so both fall under 638's rule. Checked in the test rig on the box with posted input, l01 in a 1920 x
      1080 window, the stage ff4a457b and the fix, the same steps: a train of two cars, the first selected, the cursor
      at its coupled end, then on the black - C said "no train's end along the track within 36 px of this end" (the
      free end, nearer the corner) before and uncoupled the two now; R in the Fort tool turned it to 32 before (as at
      the corner) and to 192 now (along the rail where the cursor left the map), and with a rail laid at the corner
      the other way round; a middle press on the black let go at the view's corner looked for a rail to delete before
      and nothing now; Ctrl+V pasted at the same point in both (512,275), and 638's steps (the plates, the click on
      nothing, the right button, the drag let go on the black, Paint) gave the same lines. `logs\error.log` the same
      three lines in both (RES of the map, SPRITE -1 twice). Not checked: the view wall's highlight (the status line
      only, not the log - it rests on the code), E and the repair point's leg (the same guard as R).
  645. Zoomed out, the game's memory filled up on an Intel Iris Xe (device 9A49, driver 32.0.101.7088, a laptop at
      1920 x 1080 and 125 %): about 3 MB a frame at the 712 view, 185 MB a second, until the 4 GB address space was
      full (18 s); then no picture could be made on the card ("LocoFixDraw: a 1805x1353 picture could not be made",
      DDERR_OUTOFVIDEOMEMORY), every zoom step failed, and in one game with no weather the game hung. v0.2.15-beta.4
      does the same on that laptop (to its 2 GB). The cause, proven by turning each part off in turn: `upload_depth`
      (the engine's depth, the ground's heights, every frame) wrote a part of a texture the card was still reading
      with UpdateSubresource, and that driver kept a copy of every such part. With it off the memory stayed at 318-346
      MB; the write back of the picture and the rows' alignment were not it, and ZoomFilter off only delays it. The
      values now go into a dynamic texture of their own through Map(WRITE_DISCARD), at its top-left corner, and are
      drawn from there (ps_depth reads with point sampling: the same texels). When that texture cannot be made or
      mapped, the frame goes the old way and LocoFix.log says so once ("the depth's WxH texture could not be made or
      written"). A zoom step whose surfaces cannot be made is now tried once, not twice, going out (the glide asked
      for the step's own surfaces, then `reached` asked again in the same shortage); the log says "zoom: step N/1000
      not shown - no surfaces for its view; the zoom stays M/1000", and the next notch counts from the zoom still
      shown, not from the step not shown. `draw_d3d11.cpp` (upload_depth, depth_dynamic_), `zoom.cpp` (not_reached,
      glide). Checked in the test rig, before and after on the same machine with the same steps. Memory on the laptop
      (its screen locked in every run), a stand-in map with falling snow, ten rounds of 3 notches out, 6 in, 3 out (30
      steps, 456 s): before 3417 MB at most, 195 pictures not made, 11 of the 30 views shown; after 347 MB at most,
      321 at the end, nothing failed, 30 of 30; after with ZoomFilter off 318 / 287 MB, 30 of 30; the merged build 347
      MB at most, 30 of 30; l03 in play, about 7.5 min zoomed out (712, then 567) with the view dragged to the map's
      edges at both: 337-385 MB, nothing failed. The picture: l03 in the editor at 1024 x 768 (ZoomGlide 0), nine
      places at the level's own zoom, 712 and 1405, and a scene of three cars placed under a gantry, at a depot's arch
      and between flagpoles, the trees and buildings in front; each build twice, and a pixel counted as changed only
      where both runs of the old build agree and the new one differs. On the box (an NVIDIA card) 29221 and 30367 such
      pixels; on the laptop 34818 and 39792, against 78600 / 76490 and 82855 / 69275 between two runs of the same old
      build; every one of them is the lamps' glow, the flags and the minimap's blink (animated), none on a car, a
      building, a tree or the ground. The old way forced (a test build) gave the same picture and its line once.
      Frames: the box 16.6-17.7 ms in both; the laptop at 712 32.0-32.3 ms before and 32.4-32.9 after, at 1405 and
      1000 18-20 ms in both. Not checked: other cards (the player's AMD RX 9060 XT of plan item 33, whose memory
      jumped from 543 to 1420 MB zoomed in beta.4, is consistent with this, not proven), other window sizes, the
      laptop with its screen unlocked, a train moving under a bridge (cars standing only).
  646. The falling snow is kept on the map and fills the whole view at every window size and zoom. The engine's
      Graphics_DrawSnow kept its flakes in the view's pixels: a flake made again started in the top 40 px, so the top of
      the view always had four to six times the flakes of its bottom, and scrolling up or down slid that dense band
      across it, an empty strip at one edge; only 333 of its 1000 flakes were drawn (DrawPrimitive was given 2 vertices
      a flake of 6), the same 333 on any window, so 1920 x 1080 had the flakes of 1024 x 768 on 2.6 times the area; a
      zoom out left them in the old smaller rectangle at the view's top left for seconds (fully out: the right and
      bottom empty). `snow.cpp` draws it instead: the same flakes (three white lines of 2 - 4 px, the original's fall of
      18 - 53 px a second, its wind drift and random step, its twinkle, its depth so they pass behind hills and roofs,
      its start and stop a frame at a time), but each flake is a point of the map in a field round the view that wraps
      round it, and a flake made again is made anywhere in that field; their number follows the field's map area - 333
      on each 1024 x 768 map pixels, so the level's own zoom in a 1024 x 768 window shows the snow players know (about
      240 flakes counted on the play area, before and after) - and a view that grows gets its flakes at once. So a zoom
      in shows fewer flakes than before, each bigger (the same snow on each piece of map: 125 counted against 222), and
      a 1920 x 1080 window as many on each piece of map as 1024 x 768. At most 3200 (fully zoomed out on the largest
      view, 3072 x 2304 map pixels, 3135). Where a map pixel is smaller than a window pixel (a zoom out) a flake is a
      small square at least 1.5 window pixels wide, three quarters opaque, instead of lines that would blink; zoomed in
      the flakes are stretched with the map as before, drawn in the map's pixels with the depth test. While the world is
      held - the pause, the editor's held level (both World_Pause's flag 0x10 of the world), a network match held -
      nothing is drawn and the flakes wait where they are, as before and as the rain (rain.cpp) does. All its random
      numbers are the drawing's own (draw_rand, 196), and it writes nothing of the game's but what the original wrote
      (the snow's level and the environment's start and stop bits, which the simulation does not read), so two machines
      with other windows and zooms draw other flakes and play the same game. `snow.cpp`, `locofix.cpp`. Checked in the
      test rig on the box (1920 x 1080 at 100 %) on dark stand-in maps (the l18 and l01 grounds), the stage 01138c04 and
      the change, the same steps, white specks counted per quarter and band of the play area, the mean of 13 shots
      standing still: in 1024 x 768 the bands top to bottom were 106 / 75 / 46 / 18 before and 67 / 60 / 59 / 57 now, in
      1920 x 1080 121 / 84 / 51 / 19 (276 in all) before and 168 / 167 / 169 / 164 (668) now; scrolling down 0.3 s in,
      36 / 17 / 113 / 91 before and 181 / 147 / 152 / 177 now; 0.3 s after a zoom out of 3 notches the quarters 127 / 74
      / 26 / 13 before and 104 / 118 / 88 / 85 now; fully out 0.4 s in, 103 / 0 / 0 / 0 before and 434 / 433 / 428 / 406
      now. A frame's drawing (mean of 600 frames, timed in a test build of the change): the original's 47 us (its 1000
      flakes moved, 333 drawn), now 33 us at 1024 x 768 (380 flakes), 71 us at 1920 x 1080 (956), 194 us fully zoomed
      out in 1024 x 768 (3135, the ceiling's case) and 150 us in 1920 x 1080 (2371); the rain beside it 21 - 41 us (659
      - 1688 drops). The held states, before and after on a snow map set as the editor's WEATHER: snow sets it: opened
      in the editor no flakes in either, at once and 10 s later; Run the level snowing in both; the bar's pause button,
      its objectives page, Esc's menu and the won end screen each a page over the whole window, the same pixels in both
      (no speck over them); back in play the snow falls on. A match of two games on the snow map (LOCOFIX_MP_NOKEY=1,
      100 s): 20 hashes compared on each side, all the same, each side's own flakes; a second one with one side's
      threads stopped for 6 s: 14 hashes the same on both. Missions 16 and 18 played a minute each on the stage and on
      the change's build, the same error lines in `logs\error.log`. Not checked: a match of two different windows or
      zooms (both sides 1024 x 768 - the guarantee rests on the code); the "waiting for the other player" picture itself
      (the shots of the waiting side came out black in the test rig, before the hold as during it); the pause by the
      engine's own key; a laptop at 125 %; mission 16's avalanche (not within its first minute).
  647. Editor: a factory or repair point moved off its own line through it takes that line and its lights along. A
      building's own line is its rule line (the one the editor makes for it where it stands) or else a line through
      it - drawn by hand, with an end dragged, a line of an older editor (the sandbox's repair point has a 350 px
      line), and so some of a mission's opened in the editor (l05: the repair point at 321,1346 has its rule line,
      the one at 1741,390 and both factories a line through them). A move took only the rule line, so a building
      moved away from a line through it got the editor's line and two new lights at its new place, and the old line
      stayed with its green and red light on the track it had left, no building's (the maintainer, 2026-12-23: "the
      lights duplicate when moved along the tracks, or come off the repair point or the factory"). Now, when after
      the move that line runs through it no more and is no other building's, it goes with its lights in the move's
      step of the history (Ctrl+Z brings them back), and the status line says so (MsgBuildingLineLeft, en / pl: the
      line and its lights removed, the building has a new line there). A short move along the line, which still
      runs through the building, keeps the line and its lights as before. The same for a building moved, turned or
      mirrored in a block with its rails (a drag of a selection with a rail in it, BOX TAKES: WITH RAILS, Ctrl+M,
      R / E): its line went with the block only when the block's rails held both its ends, else it stayed with its
      lights where it was - its rule line too - and the building came to its new place with none; now such a line
      goes with its lights and the building gets the editor's line there, in the block's step (change_selection,
      lines_left_by_block). Also: a repair point or factory dropped exactly onto the place of another of its kind
      got a second red light on the same point as that one's (their line, the rule line of both, was neither's, so
      its red light counted as another line's and was not reused); now that line is the first's by place (x, then
      y, then the objects' order) and the other gets no line and no lights of its own there (line_buildings_now,
      give_building_line). Found by a random test of building moves in the editor (the invariant: each building's
      line has its lights at its places, no light of no building's line, no two on one point, the lamps 154 / 155
      one each); the published v0.2.15-beta.4 does the same, so it is old. Not changed: a turn (R) or a deletion of a
      building alone, which still take only its rule line; a line's end dragged by hand (its lights go with it).
  648. Map exchange: EXPORT MAP leaves the map's own picture out of the package. SAVE A MAP PICTURE (414, 419) writes
      the map's preview into its folder as `<name>.png`, and the export packed every file of the folder, so the picture
      went along - stored, as a PNG does not pack further, and on a 4096 x 3072 map about 18 MB: a map author's package
      grew from 18 MB to 36 MB with nothing else of the map changed, past what a chat service takes for one file.
      Nothing reads that file (the game, the editor, the custom maps page, the import and the launcher searched), so the
      export now skips exactly `<name>.png` and `<name>.png.part` (the picture while it is made) of the map's folder;
      every other picture there - a mod's icons, a briefing picture, anything the author put there - goes as before,
      and the picture stays in the folder. The closing box adds a line with the picture's name and size
      (`ExportPictureLeft`: English and Polish, the other packs the English line until their translation), and the
      log says it too. `editor_exchange.cpp`, `editor.cpp`; the guides' EXPORT MAP and SAVE A MAP PICTURE. Checked
      in the test rig on the box (EditorHints=0): three stand-in maps made in the editor - the template with the
      example mod mortar-test and one of its objects, a File > New 1024 x 768 map, a 4096 x 3072 map made FROM
      PICTURES (a noisy painted ground and hills) with four lakes - each saved, its picture made with SAVE A MAP PICTURE
      and exported, on the stage's frozen build and on this one: the packages went from 38 057 597 to 15 014 199
      bytes (the big map; 18 758 131 of it the picture, so about 19.3 MB with this change alone), 1 672 983 to
      510 256 and 1 977 365 to 404 197 (with 649's packer); each package's files are the map folder's byte for byte
      but the picture; File > Export map through the save dialog gave the same files and the box with the line, in
      English and in Polish. `logs\error.log` 6 lines before and after (RES of the maps, SPRITE -1 twice).
  649. Map exchange: EXPORT MAP packs a map about a quarter smaller. Its deflate was a greedy LZ77 written with the
      fixed Huffman codes only: a 4096 x 3072 map's painted ground (50 MB) packed to about 19 MB where an ordinary
      packer makes about 14.5. Now `zip_write.cpp` (moved out of `editor_exchange.cpp` with the zip's writing, so a
      test builds it alone) writes the deflate every packer writes: hash chains over the whole 32 KB window, a match
      taken only when the next byte does not start a longer one (lazy matching), and each block of at most 16384
      symbols with its own Huffman codes (at most 15 bits, the lengths' code at most 7; every code complete), the fixed
      codes or the bytes stored, whichever is smallest. The zip stays an ordinary one (deflate, method 8, or stored),
      which IMPORT MAP of v0.2.14 and of v0.2.15-beta.4 reads - their reader takes dynamic blocks (zips made again by
      Windows) - and any other reader of zips should: Python's zipfile is tried below, and Windows' own zip readers
      (Expand-Archive, tar) read every package; 7-Zip was not tried. The matcher's settings are zlib's level 6 but 64
      candidates instead of 128 and a match of 64 taken at once: within about 1 % of level 6 on generated 4096 x 3072
      grounds, in about the old packer's time (level 6's own took up to twice it). The log's "packed into" line gives
      the bytes and the milliseconds. `tools/test_deflate.py` (in the CI) builds the packer with the game's own reader
      (`tools/test_deflate.cpp`) and judges every stream with Python's zlib too: empty and one to four bytes, zeros and
      random bytes around a block's and a stored block's limits, small alphabets, every period of repeats from 1 to
      300, a match at every distance from 1 to 32768 and of every length from 3 to 258 (read back out of the streams
      by a decoder of its own, so the cases reach every code), matches at the window's edge and just past it, 3000
      random cases of fixed seeds, all three kinds of block, a 50 MB stand-in of a ground picture (at most 5 % over
      level 6), and a zip that Python's zipfile reads back with the CRC-32 and sizes right in both headers. Checked
      in the test rig on the box (EditorHints=0), the stand-in maps of 648 exported on the stage's frozen build and
      on this one: the big map's ground 50 340 960 bytes packed to 18 940 919 before and 14 731 565 now (zlib's
      level 6: 14 697 858), its lakes 277 669 -> 216 806, its .map 49 971 -> 39 791, the mod map's mod 412 622 ->
      374 721; the export of the big map took 2.2 s in the box (the old packer about 1.7-1.9 s on the same files on
      the host, the new one 1.9-2.0 s); each package IMPORT MAP took in a fresh game copy on this build and on the
      published v0.2.15-beta.4, and every file written is the exported map's byte for byte (9, 8 and 21 files, the
      mod's included); Python's zipfile reads every package (testzip), and so do Expand-Archive and tar.exe in the
      box, each unpacked file's SHA-256 the map folder's. `logs\error.log` the same 5 lines in both imports. The
      window shows nothing while it packs (about 2 s for a 4096 x 3072 map).
  650. Editor: an undo or a redo keeps the objects that were selected (a map author on Discord, 2026-12-23: three
      objects dragged, one of them by mistake - Ctrl+Z ended the selection, so the wanted two had to be picked again).
      Now the objects selected before the step that are on the map after it stay selected, one or several, in their
      order, the one clicked last first, each with its group found anew (a car's train as the step left it, a host's
      guns and pieces); what the step took away drops out (a placing or a paste undone, a deletion redone, the rails a
      mirror or a turn laid), and with nothing left the selection ends as before. So Ctrl+click takes the unwanted one
      off and a drag moves the rest; Del, R / E, the arrows, PgUp / PgDn, C and Ctrl+C act on them. `editor_edit.cpp`
      (keep_selection, called by undo after its select(nullptr), which still does what it did: a water's frame goes, a
      push line selected in the Select tool too; the strokes, a drag and a box were ended at the undo's start as
      before, the open panel of an object the step took away closes by its own check, nothing about the selection's
      places is cached - the marks, the status line and the ranges are drawn from it each frame). It makes no step:
      the history and "not saved" are the undone step's alone. A selected water (water_keep), a push line in its own
      tool and the view walls are kept as before; what an undo brings back (a deletion undone) is not selected.
      Checked in the test rig on the box with posted input, a new 2048 x 1536 map in a 1920 x 1080 window, the stage
      01138c04 and the fix, the same steps: (a) three walls by Ctrl+click, dragged, Ctrl+Z - before nothing selected,
      the Ctrl+click then selected one and the drag moved that one; now "3 of the 3 objects selected kept after the
      undo" at their places, the Ctrl+click took one out and the drag moved 2, Ctrl+Z and Ctrl+Y kept those 2 (the
      title bar "undo 13, redo 1", then "undo 14, redo 0", the same in both); (b) a box over three, moved, undone, Del
      - before deleted nothing, now "deleted VID 626 at 300,370 and 2 more" in one step, undone; (c) a placing, a
      paste of two and a redone deletion of two of three - "the undo took away the 1 / 2 objects selected - nothing
      selected", "1 of the 3 kept after the redo"; (d) a train of two dragged along its track and undone, then C at
      the coupled end - before "select a car", now uncoupled, undone and uncoupled again (the train found anew); a
      factory dragged off its track's end and undone - its push line and semaphore as before the move (the B dump the
      same before and after); a fort with its guns dragged and undone, then R - before the clipboard's copy turned,
      now the fort and its part turned; a rail turned and a mirror of two rails, each undone - the rails they laid
      dropped out; (e) a paint stroke, a ground height stroke, a water and a push line, each undone with two walls
      selected - both kept each time; (f) the time of day (the NIGHT plate, a Mission settings step) undone, redone
      and undone - kept; then Shift+Right, PgUp and Ctrl+C moved and copied the two. `logs\error.log` the same four
      lines in both. The texts that said an undo ends a selection of several (docs/dev/editor-objects.md) are changed,
      and the guide's undo row says it (GUIDE.md, PRZEWODNIK.md); entry 159's "as an undo does" keeps what was true
      then (509's "the selection gone" is a save's, not an undo's). Not checked: a gun selected alone in its socket
      (its host's group is), the Place tool's selection (a placing ends the selection before the step), hardware
      input.
  651. Editor: Ctrl+X cuts (the map author of 650 asked for it on Discord, 2026-12-23: "Also, what if CTRL X?" - the
      editor had no cut, Ctrl+X did nothing). It is Ctrl+C's copy of the selection - the same copy, on the Windows
      clipboard too, the same refusals said - and then its deletion as Del's, one step of the history ("cut"); Ctrl+V
      pastes it as after Ctrl+C. It deletes what the copy holds, so a cut never loses what it did not copy: one car's
      whole train (the copy's, as Shift+Del), not the rails taken only for the train; and it does nothing, saying why,
      when the copy would leave cars out (standing on no copied rails) or the rails' deletion would take what the copy
      does not hold (cars standing on them, money crates on their points). A fort goes with its guns, a factory with
      its push line and semaphore, as Del takes them. A selected water: its copy (in this editor) and its erase.
      Ctrl+Alt+X (AltGr+X, a letter on a Polish keyboard) is not the cut. While the button holds a drag, a box or a
      stroke the cut does nothing and says to let the button go first: Del there today deletes the dragged object and
      the button's release then commits a move of the deleted object ("moved VID 626 to 340,370,70" after "deleted VID
      626 at 340,370"), and Ctrl+Z undoes that move, not the deletion - a finding about Del, not changed here. The
      undo of a Del or a cut selects again what it took out of the selection, when nothing else is selected (the
      selection before the undo empty, or only of that step's objects): the step's changes mark them
      (Change.selected), so the mark lives with the step through a Save under a new name. `editor_edit.cpp`
      (cut_selection, mark_taken_selection, undo, Del and the menu's Delete), the new texts in the six packs (OpCut,
      MsgCut, MsgCutCarsLeft, MsgCutTakesMore), the keys' help page (edithelp3's DELETE row, in the six: the COPY row
      had no room), GUIDE.md / PRZEWODNIK.md (the keys' rows, the water's keys), docs/dev/editor-objects.md. Checked
      in the test rig on the box with posted input, a new 2048 x 1536 map in a 1920 x 1080 window, 650's build and
      this one, the same steps: (h) three walls by Ctrl+click, Ctrl+X - "cut: 3 objects", one step; Ctrl+V elsewhere
      pasted three; Ctrl+Z twice - "3 of the 3 objects the step took out of the selection selected again" at their old
      places; Ctrl+Y took them away, Ctrl+Z gave them back selected; before, Ctrl+X did nothing; (i) Ctrl+X with
      nothing selected - Ctrl+C's "nothing selected to copy"; on a rail a car stands on - "nothing cut: deleting these
      rails would also take 1 train cars and 0 money crates that are not selected", nothing deleted; a fort with its
      two guns, the factory (its line and post gone with it and back after the undo, the B dump the same before and
      after) and a car (its train of two, the three rails under it left) each cut and undone, back selected; a Del of
      a wall undone - back selected; (j) with Mission settings open (and then the Help) Ctrl+C and Ctrl+X copied and
      cut nothing, as Ctrl+C before; a button down on a selected wall, moved 40 px, Ctrl+X, the button up, Ctrl+Z:
      651's first build cut it under the drag as Del does, this one said "nothing cut: let the mouse button go first",
      the drag ended as a move and the undo kept the wall selected; Ctrl+Alt+X on the other wall: cut before, nothing
      now; page 3 of the help in en, pl and de drawn whole, the keys in their column; (k) a cut in one game and Ctrl+V
      in the next (the rig runs one game at a time: a new process, the Windows clipboard between them) - the second
      pasted the three ("paste - 3 objects from the clipboard, copied in another game"). `logs\error.log` the same
      four lines in each run. 650's round again on this build: the same, except that a Del undone now gives its
      objects back selected, so the round's next Ctrl+clicks added to them. Not checked: two editors open side by side
      at once, a cut of a selected water and of a box with rails and the cars on them (by the code: the cars in the
      copy, so it cuts), hardware input.
  656. Example mod and docs: the game's sprites are rendered from a camera pitched 45 degrees, not 40.5. The figure
      40.5 in docs/dev/mods.md "A picture of one's own" and in the example mortar-test's `model\` scripts was written
      without its method; measured now three ways it is about 45: a diagonal step of the game's rails is 71 x 50 px
      (50 / 71 = sin 44.8), the middle of a turning sprite's upper part put down to the ground goes round an ellipse
      whose height over its width is the sine of the pitch (45.8 degrees, the median of the 15 of the game's
      32-direction sprites with a clean track, scattered from 39 to 49; the measure reads about 2 degrees low on
      pictures of a known camera: 38.6 on the old example file, 42.7 on the new one), and the median sizeY / sizeX of
      the game's types is 0.71 = sin 45. `render_mortar_gun.py` and `to_vid.py` take THETA 45 (the .blend's camera:
      location 0, -707.1, 707.1, Rotation X 45), and `mortar_gun.blend` and `vid\mortar_gun.vid` are made again with
      the documented commands (Blender 5.2, `to_vid.py`, `map_tool.py pack`): 224 frames as before, the shadow points
      made by `to_vid.py` as before. The old scripts run the same way gave the old `.vid` byte for byte, so the angle
      is the only change in it; the track of the gun's topmost pixel band reads 40.3 degrees on the old file and 44.4
      on the new. The script now writes the `.blend` with `bpy.data.libraries.write` (the scene and what it uses - the
      same objects, meshes, materials, camera, light and world): `wm.save_as_mainfile` also stored the file browser's
      last folder, a folder of the computer that made it. The sizes a merge would measure from the new picture are
      37 25 26 (old 37 25 28; the example writes its own 48 42 30, so nothing it does changes). mods.md gives the
      method so a modder can check it, and its "Sizes from the picture" names the pitch; the two-thirds rule stays.
      Checked in the test rig on the box, the stage's build with the example mod as a zip, the old and the new `.vid`
      the only difference: `logs\mods.txt` the same lines (on, its three types, no line about shadow points),
      `logs\error.log` no line more (only the level's end counts of the fight's objects differ); the mod's car beside
      the game's gun car (VID 20) on the SANDBOX map, the two guns facing west, east and south - the new gun sits on
      the car as the old one, and at the level's zoom they look the same; enlarged, its drum's rivet ring and the
      barrel's mouth are a little rounder, seen a little more from above. `tools\test_mods.py` 154 of 154.
  657. Maps: the sandbox map (`maps\ironford`, made by `tools/tryout_map.py`) has its buildings, trackside objects,
      waiting trains and bridges where the authors' maps have theirs (the maintainer, looking at it: the neutrals'
      buildings fought the pirates from the start, "it makes no sense by the game's logic"; a neutral train stood on the
      through line by the north bridge; the bridges' pieces did not meet). Measured first on the 20 missions, Cliffwood,
      Permafrost and Shen-Ka-Doo - where each kind stands against the track, how far from a switch and from another
      building (MAP_RULES.md 6e, new), where the trains wait (6a), how a bridge's pieces follow one another (3) - and
      the mining plant's row corrected: all 30 stand on the track as the fort does, not beside it. What moved: the
      neutrals' two forts and mining plant from the range to the ways into the crossroads (the central line at
      1633,1625, the pass line at 1775,1125, the south climb at 1988,1325) - out of the pirates' reach; the range is the
      pirates' (their citadel and its two MG turrets, these army 3 now); left alone for 200 s no unit is hit (before:
      the pirates' tower was destroyed in 5 s and a neutral turret lost 40 hp). The enemy's repair point from the enemy
      loop (the north line behind it, a turnout under it) to the east loop's leg at 2982,925, turned 128, its push line
      70 px each way - and for that line **two rails are taken out: the east crossover** (from the south main at
      2950,950 into the east loop's leg), whose turnout lay on the repair point's leg; the east loop is still entered at
      its south end and left at its north end, the way its push line goes, and no other route is lost (the track check:
      482 rails both ways, 26 one way, 0 unreached). The stations as the authors' sets: the lakeside's at 426,670 with
      its platform set (l09), the central line's at 1553,825 with its flag set (l02); the neutral repair point's posts
      where the editor puts them; the border posts 66 px off the track with their corkscrews; lamps 40-65 px off (none
      over a rail); the enemy's robots off its factory's line, south of its siding (by the factory its civil robot
      strolled into the pirates' reach in 30 s and was shot); a money crate off the station. The non-player trains:
      every car on straight rail, 32 px and more from a switch (the authors' 10th percentile 43; one, the crossroads'
      area train, has 32: its stretch is 142 px between two switches) and 250 and more from a bridge - the neutral guard
      from the north line at the bridge's east end (10 px from a switch, 85 from the bridge) to the lake link at
      994,380, its guard point at its south end (994,500: a guard drives till an end of it is at its point, and with the
      point at its north end it stood on the curve above), the patrol and the enemy's three off curves. The bridges: the
      generator laid its pieces 71 px apart (a gap at every joint) and, on the north line, laid westward, two on every
      joint; now each span gets the chain the editor's Bridges tool lays (776, a piece every 63.75 px at the rails' y,
      81 under the rail, centred on the span from a whole pixel, a chain under each track of the double south main): 18
      pieces instead of 20. The tool itself, driven in the test rig over the map with its bridges taken out (AT THE
      TRACK, a drag along each span), laid exactly these 18 (place, VID, direction, height; the diff 0) and the map
      saved by it equals the generator's in all its other 888 objects. Unchanged: the rails but those two, the ground,
      the water and its splash generators, the player's base and trains, the script's functions. `tools/tryout_map.py`,
      the map's files, MAP_RULES.md, docs/dev/tryout-map.md. Checked in the test rig on the box (the candidate
      f13e9669): the editor and play mosaics of the whole map; left alone 200 s, no unit hit or gone; a test copy of the
      script driving trains (on the build before the robots' and the guard point's move, which touch neither) - the
      enemy's, damaged to 49%, into its new repair point (100% at 59 s) and out; a train over each bridge both ways
      (each track of the south one), the pieces under it whole and drawn under the train; a train through the three
      neutral gates; `logs\error.log` the same four lines in the plain runs (the drive's test copy, which destroys the
      other trains' cars, also wrote two lines about a deleted car's sprite). `tools/test_tryout_map.py`, the map tests
      and the track check pass. Not checked: a fight at the new gates, the enemy's repair point used by the enemy's own
      AI.
  658. Editor: the Select tool's RANGES are drawn as circles, not rows of dots (the maintainer, 2026-12-24: with ALL
      on a dense base the editor lagged - 36 FPS in his shot - and the overlapping dots could not be read). Each dot
      was a FillRect of its own (a sin, a cos and a draw call of the game's Direct3D path): ALL on mission 20's base
      made 5,600 - 6,000 calls into the device a frame, on SHEN-KA-DOO 9,200 - 9,900, and `draw_ranges` took 3.6 -
      4.2 ms and 6.2 - 6.9 ms of the frame. Now the rings of one army and one kind (the fire, the sight) are one
      shape, their union: the arcs of a ring inside another ring of its group are left out (where two circles
      cross is worked out, not sampled), so a cluster of guns has one outline, each army its own; the fire's union
      has a faint fill of the army's colour (bands of 3 map px, so as faint over twenty guns as over one). The
      shapes are made only when a key of the shown rings changes (their places, armies, numbers and kinds: a move,
      a placing, a deletion, an undo or redo, K's next army, a mod's weapon, another selection, another map; a
      scroll or a zoom only draws them) and drawn as triangles in one list (`FillBatch`, a call every 1024 quads),
      only what is in the view. The lines are as thick in the window's pixels at every zoom (`zoom_now`, zoom.cpp)
      and lie on a darker edge, so they read on grass, lava, snow and a night map: the fire a solid line (ALL 2 px,
      fill alpha 0x30), the sight a thinner dashed one (1.5 px); SELECTED bolder (3 px and 2 px, fill 0x40). ALL
      with something selected draws the selection's rings over the rest in SELECTED's look. Two old gaps of 490
      closed with it: SELECTED now shows a selection of several (a box, Ctrl+clicks) whole - before only the
      group of the object clicked last, so a boxed base showed nothing -, and the money crate has no ring any more
      (its 60 px "weapon" is how a train picks it up, no gun: `in_fights`). Kept: the row OFF / SELECTED / ALL and
      its meaning, nothing saved, a mod's weapon's own numbers, the cap of 527 (a ring no bigger than 65536 px),
      AREA's army colours. `editor_edit.cpp` ("the weapons' ranges": range_rings, range_arc, range_fill,
      range_draw, draw_ranges), the geometry in a file of its own, `editor_ranges.cpp` / `.h` (editor_edit.cpp
      had reached MSVC's limit of a file's sections, C1128), `zoom.cpp` (zoom_now), the profile's part
      `ed-ranges` and its counters ranges-armed / -rings / -calls (`profile.h`), TipRangesRings and help page 59
      in the six packs, GUIDE.md / PRZEWODNIK.md, docs/dev/editor-objects.md. Measured in the test rig on the
      box, a 1920 x 1080 window, LOCOFIX_PROFILE=1 without a frame limit, two rounds each, the frame's median of
      a state's settled lines (the box draws more slowly than a player's computer: the ratios carry over, not the
      numbers): mission 20's base OFF 18.2 / 19.1 ms before, 18.5 / 19.3 after; ALL 22.9 / 24.1 before, 20.0 /
      19.4 after; SHEN-KA-DOO OFF 26.2 - 27.6 in both, ALL 33.7 / 35.0 before, 28.7 / 27.8 after; zoomed out to
      51 % the frame is 42 - 61 ms with or without the ranges (the sprites, the minimap and the present). With
      ALL the ranges now take 0.18 - 0.39 ms of CPU and one or two calls - the frame of ALL is OFF's within the
      box's noise. The rest of a frame on mission 20's base: the sprites 7 ms, the scene's other drawing 7.6 ms,
      the editor's marks 1.8 ms, the bar, rows and minimap 0.8 ms. An extra 3 ms after the RANGES click seen in
      the first table was the measurement's: its OFF row held frames of the map's first view before the view
      was moved onto the base. Checked on the same box: mission 20 with ALL, a fort's gun clicked (ALL with the
      fort's rings bold on top, SELECTED its rings alone), the fort dragged, Ctrl+Z, Ctrl+Y, K (its army to the
      neutrals: its outline yellow at once), Del, Ctrl+Z, OFF and ALL, the mod mortar-test's mortar placed (its
      own rings), Ctrl+R and Ctrl+R back (no rings while the level runs, the same rings back), zoomed out, a new
      map (none) - each "ranges made again" in the same frame's log; a box over the base with SELECTED (13 arcs,
      before nothing); PERMAFROST's snow with two fort guns placed; ironford's four armies; SHEN-KA-DOO at night.
      `logs\error.log` the same six lines as the candidate's in the same steps (the four maps' "Invalid resource
      type" and the two SPRITE lines at the end). Not checked: a player's real graphics card, hardware input, 1024 x 768.
  659. Editor: the Water tool's brush has a row EFFECTS: OFF / ON (the maintainer, 2026-12-24: a lake without its
      bubbles - the blue marks of the generators a stroke scatters). ON, the default, is as before: the stroke
      scatters its kind's generators over the new water (water circles 504 and noise 510, swamp bubbles 206 and
      circles 337, lava eruptions 441); OFF lays the water, its ground, its bed and its splash region without them.
      The generators already on the map are left alone either way - a map maker takes them away as before: the
      eraser takes them with their water, or the Select tool takes their marks (a box or Ctrl+clicks) and Del. The
      row is the brush's only, beside BED: RECTANGLE and THE WHOLE MAP lay no generators at all (the missions'
      sheets have none). Kept while the editor runs, never saved; the stroke takes the row's value at its start; the
      status line ends with " - no effects" while it is OFF. `editor_edit.cpp` (`g_water_effects`,
      `GroundStroke::effects`, the generators' loop of the stroke's end, `water_tool_groups`), the new texts in the
      six packs (OptEffects, TipWaterEffectsOff / On, MsgWaterEffects, MsgWaterEffectsOff, StatusWaterNoEffects),
      GUIDE.md / PRZEWODNIK.md, docs/dev/editor-ground.md. Checked in the test rig on the box, 1024 x 768 English
      (the row fits beside SIZE, BED, ERASER and WATERS), the candidate and this build, the same steps: on POLIGON
      a lake of light and one of dark water with ON (3 and 4 generators; the candidate 3 and 3) and one of each
      with OFF (0 and 0; the candidate 4 and 4), Ctrl+Z and Ctrl+Y (the model's 7 generators kept, the candidate's
      14), the waters' invariants held at each dump; on a new map, saved (Ctrl+S), Ctrl+R and back and loaded in
      the next game - the same 10 waters and generators after each; swamp on l06, swamp 2 on l07 and lava on l13
      with ON and OFF (1, 2, 4 generators against 0, 0, 0). `logs\error.log` the same lines as the candidate's in
      every run. Seen on the way, as before this change in the candidate too: on POLIGON and on a new map from
      mission 2's ground a stroke of swamp, swamp 2 or lava lays no generator (not looked into; on the missions that
      already have those generators it lays them), and on a new map whose ground makes the water's level 3
      no kind lays one. Not checked: the texts of the packs in the game (the box's game has the candidate's
      strings.ini: the English fallbacks were shown; check_lang passes), hardware input.
  660. Editor: the Water tool brush's BED is ON by default (the maintainer, 2026-12-24). This changes his decision 2 of
      2026-12-16 (change 379 above: the bed texture only when on, off by default, the lake's ground keeping its own
      colours). A new lake now gets its kind's bed under it at once; OFF still leaves the ground's own colours. Kept
      while the editor runs, never saved, as before. `editor_edit.cpp` (`g_water_bed`), GUIDE.md / PRZEWODNIK.md,
      docs/dev/editor-ground.md, the comment of `tools/ground_fuzz.py` (its Water tool step sets BED: ON itself, so its
      runs do not change; no other test drives the row). Checked in the test rig on the box, 1024 x 768, the
      candidate and this build, the same steps on POLIGON: a fresh editor, a lake of light water dragged without
      touching the row, then BED: OFF clicked and a second lake - the first lake differs from the candidate's (its
      bed under the water), the second is the same to the pixel. Not checked: hardware input.
  661. Editor: the Water tool's RECTANGLE preview shows the squares it leaves out (the maintainer, 2026-12-24). A square any water's tile
      already lies in is left out, as before; while the drag goes on it is now drawn as a red frame on the
      rectangle's grid - but for the squares of the water the drag began on (the rectangle grows that water: they are
      its own). The whole rectangle's frame stays white; the status line adds " - M already water (red: left as they
      are)". What is laid is not changed. `editor_edit.cpp` (`RectLay::taken`, `rect_lay`, `draw_water_rect`), the new
      text StatusWaterRectTaken in the six packs, GUIDE.md / PRZEWODNIK.md, docs/dev/editor-ground.md. Checked in the
      test rig on the box, 1024 x 768, the candidate and this build, the same steps on POLIGON: a light water of 2
      squares, a dark rectangle over it held (2 red, "10 squares ... - 2 already water"), a light one begun off the
      map over both held (12 red), and one begun on the light water over the dark one held (7 red, the light water's
      own square not red, "2 squares of light water onto water 1 ... - 7 already water"); the waters laid the same
      in both builds (the same lines and dumps, the invariants held). Also: the notes' closing paragraph "Every fix
      checks the expected bytes" lost its first words when change 658 was written in before it; put back. Not
      checked: the texts of the packs in the game (the box's game has the candidate's strings.ini), hardware input.
  662. A mod's train of long cars no longer jumps when it is sent the other way (BUGS.md F90; found by the maintainer
      with a mod's train of cars longer than two rail links: the whole train a piece back along the line in one step).
      `Engine_UpdateRear` (0x40a310) keeps a car's rear point at most one point from its front's and puts the rest of
      the car on that point's link, past its end for a car over two links (`rear.distance` 95-105 on links of 35-36);
      `Train_MoveCars` lays the next car's front from it with a negative distance, so the car behind - of any length -
      gets a rear past its link too. `Train_Reverse` (0x409930) swaps the ends, the first car's front is past its link,
      and the next step `RailPos_FindRoute` (0x4334f0) takes one link off and cuts the rest to the next link's length:
      the train jumps by what was cut, back the way it had come. The same rule put rear ends off the rails in curves and
      a link out of place along them (with "rail 1" and `zm-error` in error.log). Now `train_fold.cpp` lays the rear end
      of a car longer than 63 px itself, by the new `long_car.h`: from the front back along the rails point by point
      until the car's length is used up, `rear.distance` under its link's length (past a dead end on the line of the
      last link, the engine's rule there); at a junction the way that reaches the car's old rear point - the way it came
      by -, at that point its old rear link, and when the point is not found the straightest (`RailDot_LinkTowards`).
      Integers and the rail network only, the same on every machine. Cars of 63 px and less (every car of the game) are
      laid by the engine as before; if the rule cannot lay a car (no front link, more than 64 links) the engine's rule
      runs. One `long car:` line in LocoFix.log the first time a car's rear is laid past the front's neighbour (at most
      64 a game). A test build (`TRAIN_FOLD_CHECK`) logs every jump of a train with the first car's front before and
      after the move, each Train_Reverse with every car's ends, rear ends off the rails, and a summary per train;
      `LONG_CAR_OFF` leaves this change out. `tools/test_long_car.cpp` (CI): a twin of the four functions as the engine
      has them - with the engine's rule a mod's train jumps on a straight line (127 times) and in curves (242, rear
      ends 50 px off the rails), with the fix never; the game's train the same end by end, step by step; cars of 64-70
      px laid as the engine lays them (6300 cases); a junction and a dead end. Checked in the test rig on the box with a
      stand-in mod (cars of 106, 46, 80, 80, 80, 94, 80 px) on maps made from the try-out map, each train turned 20
      times, 16 ms steps, every car measured every tick (a jump: a step over 8 + dt/4 px) - the candidate / this build:
      straight 0 / 0 (biggest step 6 / 1 px), curve 0 / 0 (7 / 2), dead end 28 / 0 (26 / 2), bridge 126 / 0 (33 / 1),
      switch 3 / 0 (16 / 2), repair point 84 / 0 (33 / 1), a train built by the factory and turned into it and out 0 /
      0 (9 / 3); "rail 1" 13 / 0, `zm-error` 38 / 0. The game's cars on the same maps (a locomotive and six cars of
      the game, turned at the same places): every result and the distance travelled the same with both builds. A map
      saved by the script in the middle of the turning (a test build only - a map's script saves nothing in the game)
      by the candidate's rule and by this one, loaded with this build: 0 jumps, no "rail 1". The 20 missions played 2
      minutes (seed 1, 16 ms steps, tools/played_missions.ps1) against the candidate's: 20 of 20 identical to the end
      (7501 frames each). What a player does with such a train, the candidate / this build: the 106 px engine alone
      turned 20 times at a dead end, a switch and a curve - 0 / 0 jumps (biggest step 8 / 5 px), "rail 1" 3 / 0; the
      train uncoupled in the middle and coupled again three times at a straight, a curve and the bridge, turned 20
      times - 84 / 0 jumps (38 / 3 px), "rail 1" 7 / 0; turned again 100-300 ms after each turn, ten pairs at each of
      the five places - 134 / 0 jumps (46 / 2 px), "rail 1" 13 / 0, `zm-error` 111 / 0.
  663. Editor: the Water tool brush's BED group shows a tile of the bed texture (the maintainer, 2026-12-24: the bed
      could show the tile of the texture painted under the given water). After BED: [OFF] [ON] a 40 px tile - the size
      of the row's pictures (KIND's, WATERS') - of the texture the brush paints under the kind chosen now: the same
      index the stroke hands `ground_lower` (`WATER_KINDS[...].bed_texture`) and the same 128 px sample the painting
      lays (`ground_texture_sample`), its middle 40 x 40 pixels at their own size (the sample shrunk to 40 px by means
      came out a flat colour, the grain averaged away), unlit. While ON it is framed in brass with a dark line inside
      (the line keeps the frame seen round the pale sand); while OFF it is dimmed to about 0.4, with no frame. It
      follows the kind at once (W, a click on KIND); its tip says "the bed painted under <kind>: <texture>" (six
      packs, TipWaterBedTexture) and a click puts the same words in the message line. Every kind has a bed texture
      today (sand under light and dark water, Swamp, Forest floor under swamp 2, Lava); a texture with no sample
      would show no tile. What is painted is not changed. The beds' textures are almost flat colours (a spread of
      2 to 8 of 255 at their own size), so the tile reads mostly as their colour. `editor_edit.cpp` (`OptionItem`
      texture / dim, `draw_texture_tile` - a run of one colour on a line drawn as one rectangle -, `option_width`,
      the rows' drawing, `water_tool_groups`), GUIDE.md / PRZEWODNIK.md, docs/dev/editor-ground.md. The row at
      1024 x 768: with no water on the map it is one line as before; once the map has waters, WATERS (its label,
      tile and level) goes to a line of its own above the row - it was the line's last group and the tile's 48 px
      no longer leave it room. At 1920 x 1080 KIND, SHAPE and the brush's groups make one line and WATERS a line
      of its own above it (by the widths it went there before this change too; the candidate was not run at that
      size). Checked in the test rig on the box, 1024 x 768 and
      1920 x 1080, this build and the candidate: each kind with ON and with OFF, W twice, the tip over the tile for
      each kind and a click on it; the same lake laid in both builds (the same line in the log); `logs\error.log` the
      same lines as the candidate's. Its cost, this build and the candidate alternated twice: the rows' part of the
      frame (ed-rows) 0.48-0.69 ms against 0.25-0.32 ms while the brush's row is shown, nothing elsewhere. Not checked: the texts of the packs in the game (the box's game has the
      candidate's strings.ini), hardware input.
  664. Maps: the sandbox map's factories and repair points stand where the editor's own placing puts them, and no
      building stands on a track that is not its own (the maintainer, looking at 657: the track should be seen running
      into a factory and through a repair point, as in the editor; and no building's picture over another line's rails).
      Measured first on the 20 missions (MAP_RULES.md, beside the editor's rules): a factory stands -47 to 85 px from
      its dead end's rail point along the way out (median 22) and 18-21 px below it, a repair point 0-21 px from a
      straight point of its leg and 15-19 below; 657's six stood 6 below, the factories 4-10 px from the dead end (the
      track hardly seen going in), the repair points in mid-rail. `tools/tryout_map.py` now places them by the editor's
      rules (`editor_building`, from `src/LocoFix/editor_edit.cpp`): a factory 22 px inside its dead end's point, turned
      the way out, its exit line 140 px and the post at its outer end; a repair point on the straight point nearest its
      (x, y), turned along the leg the way asked, its line 120 px each way and the posts at both ends; both 18 below the
      point (z 58). Proved in the test rig: on a copy of the map without the six, their lines and posts, the editor's
      tools placed each one (the factories and repair points tools, R to turn the repair points); the map it saved
      equals the generator's in every object, push line, `push_of` and the GRID (906 objects; the only differences two
      robots and two lamps 1 px in height, which the editor sets on the ground it reads). What moved: the player's
      factory 639,1572 -> 639,1584, the neutral one 2214,1625 -> 2196,1625; the repair points the player's 852,1875 ->
      905,1825, the neutrals' 1562,1325 -> 1562,1312, the enemy's 2982,925 -> 2982,937. Where a building lay on another
      track its own track moved (the smallest change that keeps every route) or it was turned or moved: the enemy
      factory's spur (#9: its factory's picture lay over the south main's rails) leaves the south main 100 px further
      south, at 2950,1000, and runs west at y 875 (the factory 2684,775 -> 2560,875, 144 px from any other rail, was
      -5.6); the player's repair loop's leg 50 px north, to y 1825 (the repair point 35 px from other rails, was 15),
      and the west crossover between the two south mains, whose turnout then lay on the loop's end, 140 px west (from
      787,1975 to 937,1925); the enemy's watch tower 1846,245 -> 1775,245 (it stood on the siding's dead end); the
      pirates' MG turrets 2627,1555 -> 2657,1582 and 2809,1682 -> 2849,1692 (their tops over the range's rails; the west
      one's clearer place 2507,1675 is within the neutral factory's reach); the second border posts of the north line
      (2059,341) and the pass line (2485,741) taken out (the ground climbing south of them put their pictures over the
      rails behind; the wake posts are each line's first). Rails: 10 out, 14 in (512); the track check: 0 bad joints,
      482 rails both ways, 30 one way (26: the longer repair point lines), 0 unreached. The east crossover taken out in
      657 cannot come back (the enemy repair point's leg did not move). Left as they are, no rule clears them: the
      neutral repair point's chimney beside the central line's rails (turned either way a part of it is there; its loop
      cannot move west, the river); the neutral fort's east tower's picture over the crossroads spur's curve; the enemy
      repair point's west tower at the south main's sleepers (the map's edge 90 px east of its loop). The generator
      still flattens and paints the ground under a factory and a repair point (the editor does neither, nor did the
      authors); the GRID changed in 907 cells, most under the enemy factory's old and new spur. With the factory moved
      the pirates' tower is 505 px from the neutral factory: no armed object is within even its detect range of a foe at
      the start. `tools/tryout_map.py`, the map's files, MAP_RULES.md, docs/dev/tryout-map.md. Checked in the test rig
      on the box (the candidate f13e9669): the editor's placing (above); the play and editor mosaics; left alone 200 s,
      0 of 52 units hit or gone; a test copy of the script driving trains: each factory given money and a locomotive to
      build - each built it and pushed it out to the far end of its exit line (the player's 639,1709, the neutrals'
      2079,1625, the enemy's 2677,875), and the enemy's then drove down its moved spur onto the south main (2911,1202);
      a damaged train of each army sent into each repair point, repaired on the way through and pushed on out of the far
      side (the enemy's 49% -> 100%, out at 2915,1089; the player's 75% -> 100%, out at 1078,1884 on the moved leg; the
      neutrals' 74% -> 100%, out at 1610,1411); the player's train then east out of the repair loop and west over the
      moved crossover onto the south main 2 (622,1975); the test copy, which takes the other trains away, also wrote its
      two lines about a deleted car's sprite; `logs\error.log` the same four lines in the plain runs.
      `tools/test_tryout_map.py`, the map tests and the track check pass. Not checked: the enemy's AI building at its
      moved factory by itself, a fight near the moved buildings.
  665. Maps: the game's own maps and the match maps' list lie in `maps\custom_maps\` with the players' maps, their
      folders and files written in capitals (the maintainer, 2026-12-25, looking at an installed game's `maps\`: "make
      order in the maps"; "the multiplayer maps can go to custom maps too"; "the pvp list goes into custom maps too";
      the capitals so the game's maps stand out among the players'). Setup installs SANDBOX, PERMAFROST and CLIFFWOOD
      into `maps\custom_maps\<NAME>\` (`SANDBOX\SANDBOX.map`, `SANDBOX.lgc` ...; `build.py` `SHIPPED_CUSTOM`), and the
      lists `pvp.lst` (ours, merged with the player's lines) and `custom.lst` (the custom maps page's, which LocoFix
      writes) lie there too (`mp_maps.h` `PVP_LIST`, `custom_maps.cpp` `LIST`, `menu.lgc.patch` `CUSTOM_LIST`). A map's
      name is still its address: every path and every line of `pvp.lst` stays `maps\<NAME>\...`, `maps_place` finds the
      folder (`maps_place.h`: `game_name` no longer names them; `shipped_custom` lists them; `release_name` keeps SANDBOX
      and the template from being saved over, renamed or deleted, as before), and a language pack's texts of these maps
      stay at `lang\<code>\maps\<NAME>\` (`language.cpp` looks a pack's copy up by the name's path,
      `maps_place::name`). A name in another case is the same map everywhere: `maps_place` keys lower case, the match's
      same-map check (`lan.cpp`, `mp_maps.h` `find`), the scores, Export/Import and the editor's Open go through the
      same path or compare without case; the custom maps page's script compares the folder with `"SANDBOX"` and
      `"sandbox"` for its delete icon. The scripts' `CUSTOM_MAP` path is in capitals, so the maps' hashes in a match
      differ from v0.2.15-beta.4's: a match between the two versions on PERMAFROST or CLIFFWOOD finds the maps not the
      same. A player's match map without enemies (`pvp_only.txt`) moves into `custom_maps\` as any map (the page
      leaves it off there too); its bytes - and so its hashes in a match - do not change. The template stays at
      `maps\template\` (hidden). An update over an older install (`build.py` `move_old_maps`, `move_old_lists`,
      `player_list`): the old `maps\permafrost\` and `maps\cliffwood\` are removed when they hold only files the last
      install's record lists, files the same as the new place's and the high scores (copied to the new place first
      when it has none); anything of the player's in one (a file not ours, a file of ours changed after the install,
      other high scores, an empty folder) moves the whole folder as it is to `custom_maps\<NAME>_OLD\` (`_OLD_2`,
      `_OLD_3` ... when taken; `free_map_name`), the player's map beside ours (the maintainer's decision, 2026-12-25:
      no folder of these names stays in `maps\`), said in install.log; the custom maps page renames its files after
      the folder at the next start as for a folder renamed by hand (`bring_in_line`, for a match map's folder too). A
      folder of ours already in `custom_maps\` that is not all ours (a player's own of that name, or ours changed) is
      moved the same way before ours goes in (`move_players_shipped_names`); a link is left as it is. A folder or file
      of ours on disk in another case (`custom_maps\permafrost\` of a test build) gets our spelling after the files
      are in (`match_case`, through a name of its own in between: Windows keeps a name's old case when a file is
      written into it), also when an update cut short is finished (`installer.finish_interrupted`). The player's lines
      of the old `maps\pvp.lst` are carried over into the new list (with a list at both places: the new one's lines,
      then the old one's maps it lacks), and the old file is removed once every map of it is in the new one; a line of
      ours in an older spelling (`maps\permafrost\permafrost.map`) is our line, once, in capitals, with the player's
      title when they gave one; the old `maps\custom.lst` is removed. The texts that name the list (`LanPvpNotOffered`,
      `NamePvp` in the six packs), `[folders_readme]`, GUIDE.md / PRZEWODNIK.md, MAP_RULES.md, maps-folders.md,
      formats.md, setup.md, lockstep-design.md. A `maps\custom.lst.bak` seen in an installed game was written by no
      version of ours (nothing in the repository's history writes a `.bak` of it). An older version on the same folder
      finds none of the maps nor the lists: it offers for a match only the maps switched as match maps and writes its
      own `maps\custom.lst`; moving the folders and `pvp.lst` back into `maps\` is the way back.
      `tools/test_maps_place.cpp` (any case the same map), `tools/test_mp_maps.cpp` (beta.4's spelling found),
      `tools/test_player_lists.py` (the old places: 4 cases of the carried list, the list kept when the new one lacks
      a map, `custom.lst`, Setup's way, 5 cases of an old map folder, `_OLD` and `_OLD_2` taken, a junction; an old
      spelling of our line with the player's title).
  666. Maps: POLIGON is retired; SANDBOX is the first map of the custom maps page (the maintainer, 2026-12-25: "what
      is POLIGON and what do we need it for - we have the new sandbox, that is enough"; docs/dev/maps-folders.md
      "Retiring POLIGON", adapted to 665). Setup no longer installs `maps\sandbox\`; its files are the tests' map
      `rigtest` in `tools/test_maps/rigtest/` (its packs' texts beside it, not installed), a name no version ships and
      the page never shows, which only `build.py --dev` puts in, at `maps\custom_maps\rigtest\` (its paths
      `maps\rigtest\...`; the rig scripts and `test_game.ps1` open it). An update takes POLIGON away (`build.py`
      `retire_old_maps`, `RETIRED_MAPS`): `maps\sandbox\`, a `custom_maps\sandbox\` a test build's game moved there,
      and the packs' `lang\<code>\maps\sandbox\`. A folder with nothing of the player's in it (each file listed in the
      last install's record or one of POLIGON's file names, not changed since the last install) is removed; one with
      anything of theirs (a file changed or added, the game's high scores, an empty folder) is kept whole as their map
      `custom_maps\sandbox_OLD\` (`_OLD_2` ... when taken), its files renamed after the folder by the page at the
      next start, said in install.log; a pack's text of it the player changed is set aside (`logs\set_aside\`). A
      folder named sandbox is POLIGON's by its content, never by its spelling or place alone (`poligon_folder`): every
      POLIGON script released (0.1 to v0.2.15-beta.4) has `SANDBOX_DRIVE_TEST`, the new SANDBOX's never; a folder whose
      script lacks it - the new SANDBOX, changed or not, or a player's map of the name - is never taken away (a changed
      one is kept as `SANDBOX_OLD` by `move_players_shipped_names`, a player's `maps\sandbox\` moved to
      `SANDBOX_OLD`); a folder with no script is POLIGON's only at `maps\sandbox\`, its old place. Before anything is
      changed, every map under `maps\` whose ground is a picture in a folder that goes gets the picture beside it as
      `<map>.vid` (`<map>_poligon.vid` when `<map>.vid` is another picture; POLIGON's ground is 12 MB) and its ground
      record names `maps\<folder>\<file>`; of the map's bytes only that name, the record's length, the chunk's size
      and the file's size field change (`keep_grounds`, `with_ground`: a splice checked by reading it back; the game's
      `custom_maps_keep_grounds` writes the file anew). One that cannot be done (a read-only map, a full disk) stops
      the update before it changes anything (`GroundNotKept`: Setup's "Installation failed", the game as it was) -
      POLIGON cannot stay beside the new map, whose `SANDBOX.vid` is the same path as `sandbox\sandbox.vid`. The
      try-out map's folder of the test builds before it was named SANDBOX (`ironford`, its script naming
      `tryout_map.py`) goes the same way, a changed one kept as `SANDBOX_OLD`; a player's own map of that name stays.
      `pvp.lst`
      offers PERMAFROST and CLIFFWOOD; an update takes POLIGON's line out of a player's list whatever its title (the
      path is SANDBOX's now: `RETIRED_LINES`) and keeps their own lines. The editor proposes `map1` for SANDBOX and the
      template (`poligon1` went with POLIGON), `ReleaseSandbox` is gone from the packs, and `ResizeCampaign`,
      `ExportGameMap`, `FilesGameMap`, `NameGame`, `ArrNoBlocks` and help page 10 name SANDBOX or leave POLIGON out, in
      the six packs. `editions.py check` runs SANDBOX. GUIDE.md / PRZEWODNIK.md section 4 is "Custom maps and
      SANDBOX", README.md, TRANSLATING.md. `tools/test_update_states.py` (POLIGON all ours, changed, moved by a test
      build's game, spelled `Sandbox` or `SANDBOX`, a player's map on its ground, a pack's text changed; the new
      SANDBOX changed or spelled otherwise by the player; the test builds' folder; the case-only renames; invariant 10:
      no folder sandbox left with POLIGON's script; fixed cases of the ground's copy: the bytes, a `<map>.vid` there, a
      read-only map stopping the update), `tools/test_player_lists.py` (POLIGON's lines out), `tools/test_maps_place.cpp`, `test_place_car.py`,
      `test_release_payload.py`, `test_rail_rules.py`. Players' maps on the page look as on `b63a38c9`: a map's title
      was and is its folder's name in capitals; only the two exceptions went (`ironford` shown as SANDBOX, `sandbox`
      as POLIGON), and both folders are taken away or renamed `<name>_OLD` by the update.
  667. Maps: the numbered page files are one file a family (the maintainer, 2026-12-25: after an update the player
      should know where everything lies and see no heap of numbered files). `maps\menu.txt` holds the menu's 19 pages
      (`menu1.txt` ... `menu8.txt`), `maps\menu.lst` its 8 lists, `maps\thanks.txt` the thanks pages (`thanks.lst`,
      `thanks1.txt` ...) and `maps\editor_help.txt` the editor's help (`edithelp.lst`, `edithelp1.txt` ...; the folder
      `maps\editor_help\` is gone); each language pack's `lang\<code>\maps\` the same. In such a file each page starts
      under a line with its name in brackets, `[menu41.txt]`, with its bytes as they were (`tools/pages.py`,
      `src/LocoFix/pages.h`). The repository keeps the pages as files; `build.py` collects them and writes one file a
      family (`write_pages`) and `logs\pages.tsv`, the SHA-256 of each of our pages. The game and LocoFix still open
      each page by its name: an open of `maps\menu41.txt` that is not there as a file gets the page from the chosen
      pack's file, else the game folder's, as a temporary file gone at its close (`maps_place.cpp` `serve_page`; the
      file read again when it changes); a page file that is there - a mod's, a player's, a pack's own - is read as
      before, so a mod's own `maps\menu41.txt` still wins. An update leaves none of the numbered files: a page the
      same as ours or of an earlier version of ours (not changed since the last install) is removed; one the player
      changed, or one we never shipped (`menu999.txt`), goes into the merged file in place of ours; a page the player
      changed inside a merged file is kept (it differs from every page `logs\pages.tsv` recorded); one that cannot go
      in (a line like a page's name) is moved to `logs\set_aside\<date>\`; each said in install.log
      (`merge_player_pages`, `sweep_pages`). The help pages loose in `maps\` up to v0.2.15-beta.4 count the same, and
      a pack of a language we do not ship gets its pages put together too. `maps\custom.lst.bak`, which no version of
      ours wrote, is set aside there. A new `_README.txt` in the game folder says what lies where, in the game's
      language (`[folders_readme]` of `language.ini`; English for a pack without it: Polish has it so far). Not put
      together: `maps\lNN\script#.txt`, the videos, music and sounds. Not covered: "changed since the last install" is
      read from the time of `OpenLocoland.json`, so a page the player changed before editing that file by hand (as the
      guide says for `wormholeServers`) counts as ours and gives way to this version's - as every page did at an
      update before this change. `tools/test_pages.py` (merge and split, every source page; `--games` splits a built
      game's files back against a build with the pages as files: 583 of 583 the same bytes),
      `tools/test_maps_place.cpp` (the game's reader), and `tools/test_update_states.py`: Setup's update over installs
      as players left them, made at random from a seed - the released layouts from v0.2.14 on, maps of ours deleted,
      edited, renamed or copied, the player's maps under any name, `pvp.lst` in every shape, pages edited, emptied,
      unknown or read-only, leftovers, some packs or one of their own - checked for nothing of the player's lost, no
      numbered file left, each map of ours once, our files whole, their lines of `pvp.lst` once, a second update and
      an update stopped after any file operation ending the same, every map name found as before; 50 seeds and the
      kept cases in CI. Found by it and fixed: a map of ours the player had changed in `custom_maps\` was written over
      (now kept as `<NAME>_OLD`); a `pvp.lst` with a byte order mark lost its first line; an update stopped in its
      clean-up and run again added a line end to `pvp.lst`; an update stopped while removing the editor's scratch
      folder left it empty. What the game shows is the page of the chosen language's pack (`lang\<code>\maps\menu.txt`
      and the other merged files), as in every version before: a page edited in `maps\` is kept, put into
      `maps\menu.txt`, but shown only when the chosen pack has no such page, and the update's log says so. To change
      what the menu shows, edit the pack's file; an edited page of a pack is put into that pack's merged file
      (tools/test_update_states.py invariant 8).
  668. While the game or the editor loads, the cursor is an hourglass and the window keeps answering Windows, so it is
      no longer marked as not responding (the maintainer, 2026-12-25: the start and the editor stood still and fell into
      "not responding"). The start holds the game's thread from the launcher's OK to the logo for 10-25 s on the test
      box, the first start with mods after an update longest (it makes the mods' pictures again), and the thread looked
      at no Windows message in that time: after 5 s Windows put its ghost over the window ("(Not Responding)" in the
      title, the picture washed white, the offer to close it; in full screen the taskbar over it). The game had already
      hidden the Windows cursor (World_Construct) and draws its own only in a frame, so nothing at all was seen of it
      until the logo. Now (`src/LocoFix/wait_cursor.cpp`), from DllMain to the end of the first level's load and through
      every level load (`frame_limit.cpp`: the menu, a mission, the editor's load, Run the level and back), the mods'
      pictures made again (`mods.cpp` `make_outputs`) and a map's save (`level_save.cpp`):
      - the Windows cursor is the hourglass and shown; scopes nest; at the outermost one's end the cursor count is
        lowered as many times as it was raised, and the hourglass, and only the hourglass, gives way to the cursor from
        before (the arrow when that was none or the hourglass a new process starts with); a cursor the game set during
        the step stays;
      - every ~200 ms the game's thread looks at its input, `PeekMessageA(PM_NOREMOVE | PM_QS_INPUT)`: nothing is
        taken out of the queue, so a key, a click or a WM_CLOSE posted then waits and the game reads it after the step,
        as before; Windows sees a thread that looks at its input. The look is made from the exe's file opens (a
        CreateFileA hook installed right after language.cpp's - which takes the import only while it is Windows' own;
        the order is written at the call in `locofix.cpp`), from the script compiler's check of a declared function's
        call (`script_bounds.cpp`: the menu's scripts compile for seconds with no file opened; compiling only, never a
        running script's call), from a save's record copies (`level_save.cpp`) and from the mods' picture loops; only
        on the game's thread, only while a scope is open, never re-entered. Nothing of it runs in a played frame: a
        level's frames start after its load's scope has ended;
      - a message another thread or Windows SENDS to the window is delivered by that look whatever its filter: the
        class's outermost window procedure (its RegisterClassA hook is the first installed) answers the ones Windows'
        own procedure answers for any window (WM_NULL, a hit test, the frame's painting, a size query, the icon, the
        title ...) with DefWindowProc, WM_SETCURSOR with the hourglass, and holds the ones that carry the window's
        state (WM_ACTIVATEAPP, WM_ACTIVATE, WM_SETFOCUS / KILLFOCUS, WM_SIZE, WM_MOVE, WM_WINDOWPOSCHANGED,
        WM_DISPLAYCHANGE, WM_CLOSE, WM_SYSCOMMAND, WM_COPYDATA with a copy of its data ...); they are handled in their
        order once the outermost step is over, each once. Of WM_SIZE, WM_MOVE, WM_WINDOWPOSCHANGED, WM_DISPLAYCHANGE
        and the four activation messages only the last copy is kept: World_HandleMessage's WM_ACTIVATEAPP (0x41c56b)
        stops or plays the music again at every one, whatever the state was ("stop FWMUSIC" / "play FWMUSIC" through
        mciSendStringA, and auxSetVolume), so a switch away and back during a load gives one activation after it, the
        music where it was. At most 64 are held, anything past that is answered by DefWindowProc; the held list goes
        with its window (WM_NCDESTROY), and none is handled once the window is gone (a close handled earlier);
      - in an outside drawing layer's full screen (Windows' own DirectDraw in exclusive mode, dgVoodoo ...) no look is made:
        its DirectDraw subclasses the window above LocoFix's procedures and on a WM_ACTIVATEAPP minimises it, gives the
        screen its mode back and takes the surfaces away at once, which in the middle of a load would hit the surfaces
        being filled; there the window may be marked not responding through a long step, as before (LocoFix.log says it
        once). Covered: LocoFixDraw in a window and in full screen, an outside layer in a window; the hourglass in all;
      - a game that really hangs makes no such look and Windows marks it as any program, with the offer to close it
        (the test switch LOCOFIX_TEST_HANG=<s>, test mode only, stands still that long after the first level outside any
        scope).
      Also: test.cpp's RegisterClassA hook called Windows' own function, not the hook before it, so in test mode an
      earlier hook of the window's class was left out; it chains as the others do. Measured in the test rig on the box
      (shared, against the candidate 84eb1e28; `tools/rig/guest/wait_probe.ps1` samples the game's windows every
      100 ms: whether the window answers WM_NULL within 100 ms, `IsHungAppWindow`, the Ghost window Windows names as
      standing for it (HungWindowFromGhostWindow) and other programs' ghosts apart, the cursor shown, a screenshot every
      3 s of a stall): the box's game, start: 0 of 206 samples hung, no ghost (the candidate: hung in 59 of 187, its
      ghost); in full screen (a borderless window) 0 of 201; the six-mod set made by a seeded script, its first start
      (the pictures made again): 0 of 156; the editor started on a map, its save, Run the level, back and File > Load
      of mission 11: 0 of 911 (the candidate's ghost at its start); the longest stretch of the game's thread without a
      look, by its own log, 718-1375 ms. LOCOFIX_TEST_HANG=15: hung in 92 samples, Windows' ghost over the window in
      91. WM_NCACTIVATE, WM_ACTIVATE and WM_ACTIVATEAPP off and, 2.5 s later, on, sent from another thread during the
      start (what Windows sends at Alt+Tab; a shared slot of the box cannot change the foreground): the game is active
      after the load with one activation and the picture right, in a window and in full screen; the candidate gets off
      and on after the load. 200 rounds of WM_MOVE, WM_SIZE and WM_ACTIVATEAPP sent during the start: the last of each
      handled after it; 50 rounds and a WM_CLOSE sent: the game closes after the load, exit 0, as WM_CLOSE or Alt+F4
      posted during the load close both builds after it. Every run: no "skipped" line in LocoFix.log (the candidate has
      none), the language pack's files read (the menu's music opened). The Polish start: 0 of 161 samples hung, the menu in Polish, the pack's fonts and music read. A two-game match start
      (120 s, seed 777): the same 26 hashes as the candidate's on both sides, no DESYNC (a first run on a busier box was stopped by its 120 s after 24, the candidate's first 24). Missions 1 and 8 played for 2 minutes of game time against the candidate's records:
      identical to the end (7501 frames each). Not checked: a real Alt+Tab and the mouse on a real machine (the box has no keyboard or mouse of its
      own), File > New from pictures and Undo after a large edit, the steps under 5 s that already had the editor's
      own hourglass (repair map, ground pictures).

  669. The editor's template comes back by itself (the maintainer, 2026-12-25: he found the hidden `maps\template` and
      asked whether the editor could make it again). File > New and the editor's start (the menu's MAP EDITOR, the
      desktop shortcut) give a new map the script and the texts of `maps\template\` - `template.lgc` and
      `objectives.txt`, `win.txt`, `loose.txt`, `brief.txt` (the language pack's copies first) -, and only Setup put
      the folder there: deleted, a new map got no script and no texts. Now (`src/LocoFix/template_restore.cpp`) the
      files the project wrote - `template.lgc`, the four texts and `brief.lst`, `tools/build_locofix.py`'s
      TEMPLATE_FILES - are compiled into LocoFix.dll as `template_files.h`, made by the build from
      `game/maps.new/template/` byte for byte as Setup installs them (`tools/test_template_restore.py`, in CI, checks
      that and that every file the editor reads is among them). A missing one is written back when the game starts,
      again right before the editor makes a new map (the folder may go while the game runs) and before the mods'
      script check, which compiles with it; the folder is made hidden as Setup makes it, and LocoFix.log says in one
      line what came back and when. A file that is there stays as it is: LocoFix cannot tell a player's change from
      an older version's file other than by its bytes, and keeps both. When the folder cannot be written the log
      says so once, and the new map - and the editor's save of a map with no script yet (`editor_mission.cpp`) -
      take the copy in the DLL (`template_read`); so does a file that cannot be read (locked). `template.map` is not
      compiled in: its ground and rails are mission 1's, made at install from the player's own game, and nothing
      reads it - the editor only uses its path as a name and makes a new map in `maps\_new\` - so it comes back
      with Setup's next update (`build.py` packs it again: "maps\template: new map from game/maps.new/template").
      Checked in the test rig on the box (shared, against the candidate 5f004349, English and Polish; the editor
      started as the shortcut starts it, File > New "tmpl" on a meadow and saved): the folder deleted - all six files
      back at the start, hidden, each byte-equal to Setup's, and `tmpl.lgc` and the four texts and `brief.lst` of the
      new map byte-equal to the candidate's on an untouched folder, in both languages; only `template.lgc` deleted,
      only `win.txt` deleted - that file back, the new map the same; the folder deleted 5 s after the editor opened -
      put back at File > New, the new map the same; `maps\template` a file, so nothing can be written there - one
      log line, the new map the same from the copy in the DLL; `template.lgc` held open by another process - read
      from the DLL, the new map the same; `template.map` alone deleted - the editor starts the same as the
      candidate's with it deleted, the new map the same; an untouched folder - nothing written (the files' times
      unchanged), no new line in LocoFix.log; `logs\error.log` the candidate's but for the time and the fps line. The
      saved `tmpl.map` differs from run to run with either DLL (it differs between two runs of the same one). Not
      checked: File > Load typed onto the template in the open dialog (it needs a visible run; the code takes the
      same start_map as the shortcut), a template file changed by the player that no longer compiles (kept as it is),
      a real Setup update over a folder without `template.map` (`build.py` over the test game was run instead).
  670. Setup: an update keeps the keys a player added to `OpenLocoland.json` (the maintainer, 2026-12-25). The game
      reads the player's own list of servers for a match over the internet from that file (`"wormholeServers"`,
      GUIDE.md), but every update wrote the file anew with only Setup's keys, so the list was gone after each one and
      the guide told the player to add it again. Now `installer.py` `write_record` writes Setup's keys (`RECORD_KEYS`:
      `version`, `steam`, `skip_verify`, `captured`, `shortcuts`, `files`, `edition`, `edition_code`) with this run's
      values and keeps every other key of the record already there, after ours, in the player's order, its value as it
      was; install.log names the keys kept. Setup's keys are every key a released Setup wrote: v0.1 wrote `version`,
      `steam`, `captured` and `shortcuts`, v0.2.0 to v0.2.13 also `files`, v0.2.14 to v0.2.15-beta.4 added `edition` and
      `edition_code`, and this version `skip_verify`, so no key of an older Setup is taken for the player's and none
      of ours keeps a stale value. Every run that writes the record goes through it (it is written in one place, at
      the end of `install`: the window, `--silent`, `--auto` and so the launcher's update, an install as it is); the
      game and the other tools never write it. The record is read the way LocoFix's reader takes it (`read_record`,
      also behind `read_manifest`): a byte order mark, UTF-16 and the ANSI code page Notepad may save, comments and a
      comma before `}` or `]`, a key written twice (the first counts, as in the game). Before, a record with a byte
      order mark was not read at all, and the update took the folder for a new install. A file that had to be read
      that way, or could not be read (not JSON, not an object, held open), is copied beside it as
      `OpenLocoland.json.old` (`.old2` ... never over an earlier one) and install.log says so; an unreadable record is
      then written anew, and the update never stops on it. The write is atomic as before (a temporary file and a
      rename); a second update with nothing new writes the same bytes. Uninstall, both kinds, takes the record away
      as before; a copy set aside stays with the player's files. GUIDE.md, PRZEWODNIK.md and MULTIPLAYER-SERVER.md no
      longer tell the player to add the entry again after an update. `tools/test_record_keys.py` (in CI, 51 checks):
      the guide's `wormholeServers`, a number, `null`, nested objects, Polish and Cyrillic letters, the order, Setup's
      keys refreshed, records of v0.2.1 and v0.2.14, a byte order mark, UTF-16, ANSI, comments, a key twice, invalid
      JSON, not an object (`.old2` beside an earlier `.old`), an empty file, a read-only one, one that cannot be read,
      a second update byte for byte the same, `installer.install` itself with the build and the system stood in for,
      and both kinds of uninstall. Not checked: a real Setup.exe update in the test rig (the final runs' update test
      checks the keys), numbers written in another form (`1e2` comes back as `100.0`, the same value).
  672. A mod's car whose army colour the mod's script gives keeps it through the night (BUGS.md F91; reported by a
      mod's author: after the map went into night and back to day the enemy's cars of the mod wore the game's red
      0xe83917 instead of the script's 0xf42d14). A mod's type with a picture of its own follows VID 5's army colours,
      and each repaint of VID 5 the engine makes for a change of the light (army 4: slot 7 again for armies 0-3 from
      the VID's own colours) went on to the followers as a colour given. Now `army_colours.cpp` marks that repaint
      (`g_lighting`): it paints only the VID itself, and each follower is repainted from its own colours in its own
      turn. A colour a script gives VID 5 still goes on to the followers; nothing of the simulation reads palettes.
      Checked in the test rig on the box (1024 x 768, the same map and stand-in mod on the candidate and this build:
      an enemy mod car given 0xf42d14 by the mod's script, a mod car without a colour of its own, the game's own cars;
      day 25 s, the other parts 8 s; the mean colour of the same pixels): the candidate - the script's car 101,63,45
      by day, 59,10,27 at night (the game's red car there 58,6,24), 118,57,47 when the day came back (the game's red
      119,53,45): the fault; this build - 99,61,43 by day, 31,8,22 at night (the game's red 50,6,22): the colour kept;
      the game's own car the same in both at each time. After the night a script's SetVid of VID 5 repainted the mod
      car that follows it in both builds. The day after the night on this build before that SetVid, a level restart,
      the editor's Run the level and back, a two-game match and the logs: checked in the test rig.
  673. The OPTIONS page's rows in an order a player can follow (the maintainer, 2026-12-25: FLASHES between the two
      volumes, the interface's rows split by the sound, MINIMAP SIZE far from INTERFACE SIZE). The page - the main
      menu's and the Esc menu's in a mission, the same rows - now reads by kind: the sizes (INTERFACE SIZE, EDITOR
      INTERFACE, MINIMAP SIZE), the sound (SOUND FX VOLUME, MUSIC VOLUME), the picture (FLASHES, OVERLAPPING
      SHADOWS), the controls (SWAP MOUSE BUTTONS) and the machine (PROCESSOR CORES). Before: INTERFACE SIZE, EDITOR
      INTERFACE, SOUND FX VOLUME, FLASHES, MUSIC VOLUME, PROCESSOR CORES, SWAP MOUSE BUTTONS, MINIMAP SIZE,
      OVERLAPPING SHADOWS. Only where each row stands changed (`game/maps/script/optfields.lgc`, the rows' Y
      functions; the page's own mouse buttons' row 20 px lower by a hunk each in `game/maps/menu.lgc.patch` and
      `game/maps/script/menutact.lgc.patch` - its label, its tick, and the tick made again on a click, which goes
      by the tick's type, not its place): what each row saves and its registry value stay. The sound and music
      rows stay where the panel's picture has the dark slots behind their bars, and the half row between them is
      left free (a gap the maintainer did not want: 678 makes the rows even). Room, measured on the page at 1024 x 768 (menu pixels): an arrow's box is 17 px high, the title
      ends 17 px above the first row's middle and the bottom strip starts 10 px under the last box; the three
      sizes stand 18 px apart above the sound row (the boxes 1 px apart, the top one 2 px under the title), the
      rows under the music row 20 px apart as before, the last one (PROCESSOR CORES) where OVERLAPPING SHADOWS
      was. The page is one page of nine rows with no paging and no free place left: the next option needs the
      page split into pages (the plan). The guides' list follows the page: FLASHES before OVERLAPPING SHADOWS.
  674. The mission's last picture fades out in its place when a mission is left for the main menu (BUGS.md F92; the
      maintainer, 2026-12-25: at 1680 x 1050 in full screen it faded with its top left corner near the middle of the
      screen). `src/LocoFix/screen_scaling.cpp` `Effect_hook` laid the last stretched frame's picture into the fade's
      snapshot where that frame had taken it from - for the Esc menu of a mission the 1024 x 768 middle of the
      window-sized screen (328,141 at 1680 x 1050) - while the main menu's screen, loaded since, is 1024 x 768 at 0,0
      and the engine draws the snapshot from there. Now a level load since that frame puts the picture where the new
      level's stretch takes its picture from (0,0 for the menus); a fade within one level (the Esc menu's pages)
      is as before. Seen in the test rig at 1680 x 1050 in full screen and in a window, a shot every 0.1-0.2 s through
      the way back: before, the last frame (the Esc menu's panel and the green map behind it, the 1024 x 768 middle the screen showed)
      faded 328,141 menu pixels right and down; after, the whole frame fades over the whole menu, panel over panel.
      At 1024 x 768 nothing is stretched and nothing changed.
  675. LocoFix builds with newer MSVC too: `tools/build_locofix.py` compiles with `/bigobj`. GitHub's runner (Visual
      Studio 18, MSVC 14.52) stopped CI at its step "Build LocoFix.dll" on `editor_edit.cpp` (C1128: more sections than
      the object file's format holds) and skipped every step after it; MSVC 14.29, which the releases are built with
      (LOCOFIX_MSVC), stays under the limit. The flag changes only the objects' format: the release build pinned as
      release.py builds it (14.29, SDK 10.0.19041.0) with and without the flag - `tools/compare_builds.py`: THE SAME
      apart from timestamps; the build the way ci.yml calls it (here 14.29): the same 114 warnings. Past the build,
      14.52 failed `tools/test_file_calls.py`: its static runtime imports `GetSystemTimePreciseAsFileTime`, which the
      test took for a call that may take a path ("FileTime"); it takes a FILETIME pointer and is now on the test's
      HANDLE list. Checked with MSVC 14.52 on this computer: the build (no error; one warning class 14.29 does not
      give, C4189 twice) and the 58 steps of ci.yml from a clean checkout.
      CI no longer stops at the first failing test: every step after the build runs when the build made the DLL
      and the run was not cancelled (`if: !cancelled() && steps.build.outcome == 'success'`), so one run shows every
      failing step; a failing step still fails the run.
      Not checked: a machine with only Visual Studio 18 and no LOCOFIX_MSVC (GitHub's runner).
  676. Mods: a type can say when its unit's bars are drawn (`bars`; the maintainer, 2026-12-25: "then it is a flag for
      mods"). The bars (health, ammunition) of a unit show with the key I and under the cursor, and LocoFix decided
      by the VID and the class alone (`unit_info.cpp`, 403 and the creatures' rule): a mod had no say, so a mod's
      crowd of walking monsters made from fighting robots filled the screen with bars when I was held. The field is
      a set of `mod_fields.py` (`BARS`): `always` (1) - with I and under the cursor, also for a type the game's rule
      gives none (a creature, the money crate, a civil robot by the key); `cursor` (2) - only under the cursor, as
      the civil robots; `never` (4). A JSON thing writes `"bars": "always"`, a table the column `bars`; another word,
      two at once or another number leave the mod out with the line the others give (`one of always, cursor or
      never`), and `logs\mods.txt` says what each type has. The decision is `unit_bars.h` `unit_bars_drawn`: without
      the field (every type of the game, every other mod) it runs the old tests in the old order and asks the cursor
      and the side only where they were asked; the hidden rule stays above the field, so `always` never shows an
      enemy's hidden mine. Only the drawing reads it (`mod_look_bars`, carried in `mod_looks.h` `ModLook` with the
      lamps and the damaged looks, which alone take the draw hooks); no file of `mods\.merged\` holds it, so a
      network match neither compares nor needs it (as `nightLight`), and a match stays in step. `mods.cpp`: two
      lines in `mod_looks_of`. Host: `tools/test_army_roles.cpp` (in CI) checks the decision against a copy of the
      old function for every class 0-30 and 22 VIDs (the no-bar ones, the golem, a mod's), each with the key or the
      cursor, hidden or not: the same answers with the same questions; with the field the three values on a
      fighting robot, a creature, a civil robot and a car, `always` on the bird and the money crate, and a hidden
      thing of each army for each value (an enemy's never shown, an ally's of a map's table shown); a mutation that
      let `always` past the hidden rule fails 4 checks. `tools/test_mods.py` (the case `bars`, both merges): the
      three words, a game's type in a table, `always|never`, `sometimes` and `3` refused; 155 of 155 cases agree.
      In the test rig (the sandbox map, a test mod whose script puts six units of army 0 in a row: a fighting robot
      without the field, with always, cursor and never, a creature and a civil robot with always; the same run with
      the candidate's LocoFix.dll, which leaves the field out with a warning): with the key I held, the robot without
      the field has its bars with both, always has them, cursor and never have none, the creature and the civil robot
      have them (the candidate: every robot has them, the creature and the civil robot none); without I none has any.
      Not checked: the bars under the cursor in the game (the rig's posted mouse moves set no object under the
      cursor - "hover vid 0" with both DLLs; the host test checks that branch), a network match with the field.
  677. Polish: the sound volume's label on the OPTIONS page is GŁOŚNOŚĆ EFEKTÓW (the edition's GŁOŚNOŚĆ EFEKTÓW
      DŹWIĘKOWYCH ran onto the row's bar; the maintainer, 2026-12-25) - `lang/pl/game/strings.override.ini`.
  678. The OPTIONS page's nine rows evenly 20 px apart (the maintainer, 2026-12-25: no gap between the two volumes,
      no text running into anything). 673 had left the half row between SOUND FX VOLUME and MUSIC VOLUME free, as the
      panel's picture has the sound bar's dark slot on its own row, and stood the three sizes 18 px apart close
      under the title. Now the rows run from 40 px above the old sound row to the panel's bottom strip in steps of
      20: INTERFACE SIZE, EDITOR INTERFACE, MINIMAP SIZE (the old sound row's place), SOUND FX VOLUME (20 px lower:
      its bar, arrows and label in `game/maps/menu.lgc.patch` and `game/maps/script/menutact.lgc.patch`, also the
      bar made again after a click, which goes by the arrows' type), MUSIC VOLUME, FLASHES, OVERLAPPING SHADOWS,
      SWAP MOUSE BUTTONS, PROCESSOR CORES. The slot goes with the bar: build.py cuts two strips of the page's
      picture (`vid\485menu.vid`, both menus') into `vid\973slot.vid` (VID 973, `patch_data.make_options_slot`) -
      the slot, laid under the sound row's new place, and the plain panel under it, laid over the old slot -, drawn
      by `optfields.lgc` over the page and under the rows. What each row saves is unchanged. The first row's box
      now starts 14 px further under the title. Measured in the test rig on every pack's page
      (cs, de, en, hu, pl, ru; the main menu's and the Esc menu's, interface sizes 1 and 2): nine rows found by
      their arrows or tick, every step 20 px, no letter within 3 px of an arrow's box, a bar or the tick, the title
      above the first row and the last above the bottom strip.
  Every fix checks the expected bytes; when something doesn't match, it skips the fix and
  writes the reason to `logs\LocoFix.log` of the game folder. The library works only with the exe
  from 2003-10-07 (date in the PE header).
