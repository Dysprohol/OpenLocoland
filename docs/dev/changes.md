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
      as the minimap; with a bigger frame the camera may go below the map as far as the frame is
      high, so its corner hides no more of the map than the original's. A small map's logical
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
      for a bigger one the line "A STRIP SHOWS UNDER THE MAP" above it (the pack's text and font);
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
      only a minimap bigger than the interface leaves a strip below the map,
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
      any other unit; the water stays as it was (the scripts' own rule of missions 11, 16 and 17, `WATER_Z`).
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
      lava, whose robots die at once), with the mission's other settings. As in the missions it holds for the whole
      map: dry ground lower than the water is under the rule too. A map gets it when it is saved again. Checked in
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
  Every fix checks the expected bytes; when something doesn't match, it skips the fix and
  writes the reason to `logs\LocoFix.log` of the game folder. The library works only with the exe
  from 2003-10-07 (date in the PE header).
