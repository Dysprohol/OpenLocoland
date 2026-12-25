# The maps folder: what lies where (a proposal)

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## Maps folder

**Status.** A design, not built (GitHub issue #26, point 4: a map maker asked for the custom maps in a folder of
their own; the maintainer's decision of 2026-12-22: yes, and a proper order for the players' maps apart from the
game's and the match maps, for the other files of `maps\` and for the guides, with the maps a player already has
moved at the update). Nothing below changes the game until it is built and checked.

**Decided** (the maintainer's answers to the questions at the end, 2026-12-22):
1. One folder for all the players' maps: `maps\custom_maps\`.
2. A map put into `maps\` later is moved too, and the player is told after the game starts, "in a way that does not
   intrude" - "The notice" below.
3. The players' campaigns at the old place (`maps\<campaign>\`) are moved into `maps\custom_story\` the same way.
4. The editor's help pages leave the root of `maps\` for a folder of their own (`maps\editor_help\`, "The help pages"
   below). The guides go into `guides\` as the plain text files the repository has (no converter; their form may
   still be asked once more); their text is brought up to date at the end of a release's work, as always - only
   where the files go is part of this.
5. PERMAFROST and CLIFFWOOD stay the match maps, apart from the players'; the template stays; POLIGON is retired as
   a shipped map, to be replaced by a new, better try-out map in `custom_maps\`, not offered for a match ("Retiring
   POLIGON" below; who makes the new map is not decided here).
6. The names `custom_maps`, `editor_help`, `guides`.

The order of the work: the two faults (changes.md 504, 505), then `maps_place` with both places listed and new maps
saved into `custom_maps\`, then the move with the campaigns and the notice, and the help pages last - after the
beta's other branches that add help pages are merged.

### What is there today

**The original's paths.** The exe itself names one path under `maps\`: `maps\logo.map`, the first level when
neither the command line nor `Locoland.cfg`'s `StartMap` gives one (`World_Construct`). Everything else comes from
a level's file name or from the scripts: `Level_Load` compiles `<map without .map>.lgc` beside the map; the map's
ground record (VID 1024 of its `OBJ` chunk) names its picture by a path (`maps\lNN\lNN.vid`); `World_LoadVid`
opens it. The scripts build `maps\l%02i\...` from the mission's number (`menu.lgc`, `menutact.lgc`,
`menuend.lgc`, `basefunctions.lgc`: the map, `brief.lst`, `objectives.txt`, `win.txt`, `loose.txt`, `hiscores`,
`hiscores.txt`), name `maps\menu.map`, `maps\outro\outro.map`, `maps\hiscores` (the hall of fame),
`maps\menu<n>.lst`, `maps\shiftb.txt`, and include `maps\script\...` and a mission's own files
(`maps\l04\pirates.lgc`) by paths from the game folder. No buffer of a fixed size holds a path (formats.md "How
long a campaign's names may be"); the limit is Windows' 259 characters of the ANSI calls. The exe imports four file
functions that take a path - `CreateFileA`, `GetFileAttributesA`, `DeleteFileA`, `MoveFileA` - and the two
profile readers; which of them ever see a map's path is in "Every way a file under maps\ is reached". There are no saved games: the progress, the scores and a campaign's progress are in the registry,
keyed by the mission's number or the campaign's folder name, never by a path; a demo would hold a map's path, and
no demo is made or shipped.

**What an installed game's `maps\` holds** (a build of v0.2.15, and a player's copy of it):

| What | Where | Whose |
|---|---|---|
| the 20 missions | `l01` ... `l20` | the original |
| the ending, the shared scripts | `outro`, `script` (ours patched in, and our option files) | the original, patched |
| the menu, the logo, their pages, the hall of fame, the developer page | `menu.*`, `logo.*`, `menu*.lst`, `menu*.txt`, `hiscores`, `shiftb.txt`, `default.lgc` loose in `maps\` | the original |
| POLIGON, the editor's template (hidden), two match maps | `sandbox`, `template`, `permafrost`, `cliffwood` | ours (`game/maps.new`) |
| the editor's help pages | `edithelp.lst`, `edithelp1.txt` ... `edithelp55.txt`, loose in `maps\` | ours |
| the thanks pages, the match maps' list, the custom maps page's list | `thanks*.lst/txt`, `pvp.lst` (merged with the player's lines), `custom.lst` (LocoFix's) | ours |
| the players' campaigns | `custom_story\<campaign>\<map>\` (since v0.2.15-beta.2; one at the old place `maps\<campaign>\` still plays) | Alternative Story ours, the rest the players' |
| the players' single maps - made in the editor, imported, unzipped from a zip dropped into `maps\` or `mods\`, copied in by hand | `maps\<name>\` | the players' |
| zips the game took maps from | `.zips\` | the players' |
| the editor's scratch | `_new`, `_new2` ..., `_run`, `_run2` ... (hidden, marked with `editor_new.txt`, removed when the editor leaves them) | the game's |

A player's map folder holds `<name>.map`, `<name>.lgc`, its texts and `brief.lst`, `hiscores` / `hiscores.txt`,
its own `<name>.vid` or none (then its ground record names a mission's picture, `maps\lNN\lNN.vid`, or - an older
map - another map's), the editor's `<name>.lakes`, `<name>.band`, `<name>.png` (the preview), and the mods it
brings along in `mods\`. Its own paths are written into its files: `CUSTOM_MAP`, `HISCORES_FILE`,
`OBJECTIVES_FILE` ... of the script (`maps\\<name>\\...`), the lines of `brief.lst`, the ground record, and any
`#include` a map maker wrote by hand.

**What already keeps the kinds apart:** the missions by their names (`lNN`: any `l` with two digits counts as the
game's), the scratch by its mark and the hidden flag, the template by the hidden flag, a match-only map by
`pvp_only.txt` (off the custom maps page), a match map by its script's `PVP_MAP`, the campaigns by their folder.
**What does not:** the players' single maps lie among the missions, the scripts, our four maps and about seventy
loose files; a downloaded map and one of the player's own look alike; the guides are not installed at all
(`release.py` packs no `docs\`; the only texts in a game folder are `OpenLocoland-LICENSE.txt` and
`mods\textures\_README.txt`).

**The places that build a path under `maps\`** (the whole list behind the estimate below; read line by line on
2026-12-22 - every literal `"maps\\"` of LocoFix, every call of a file function in it, the lines of `build.py` and
`installer.py` named here; what that reading changed is in "Every way a file under maps\ is reached" below):
- LocoFix, about 130 literal `"maps\\"` places in 19 files: the custom maps page (`custom_maps.cpp`: the scan over
  `maps\*`, `custom_map_exists`, `script_of`, bringing a folder in line, rename, delete, the Recycle Bin, keeping
  other maps' grounds, the level guard), the editor (`editor.cpp`: save, Save As and its moving, the file
  dialogs, Run the level's copy, export, import, Rename / Delete, the scratch sweep; `editor_newmap.cpp`: a new
  map's folder and script; `editor_mission.cpp`: the script's defines and texts; `editor_exchange.cpp`: the
  zip's folder, `exchange_renamed`, a zip's map taken in through `maps\.zips\.unpacking`; `editor_ground.cpp`,
  `editor_panel.cpp`: the campaign's pictures, the help pages), the match (`lan.cpp` `read_maps`, `mp_maps.h`'s
  path rule - `maps\<folder>\<file>.map`, ASCII, no space, at most 64 -, `mp.cpp`'s Hello and map hash,
  `mp_files.cpp`'s groups and the report), campaigns (`campaigns.cpp`, `mods_merge.h` `map_folders`), mods brought by
  maps (`mods.cpp`, `mods_merge.h`), the scripts' write rule (`script_paths.h`: a map writes only into its own
  folder and high score files), `--test-map` and the restarts (`test_map.cpp`, `restart.cpp`), the menu's script
  (`game/maps/menu.lgc.patch`: `"maps\\"+folder+"\\"+folder+".map"`, the folder's `brief.lst`).
- The tools: `build.py` (copies `maps\` of the Steam copy, `game/maps`, the new maps, the campaigns, `pvp.lst`'s
  merge, `clean_up` - which removes any `edithelp*` at the root of `maps\` it did not write -, `move_old_campaigns`,
  `logs\installed.tsv`), `installer.py` (the install record, the work folder, the uninstall's split: a file not in
  the record is the player's), `languages.py` `pack_path`, `thanks.py`, `check_lang.py`, `translate_kit.py`,
  `res_tool.py` `map_folders`, `mods_zips.py` (a zip's map into `maps\<id>\`), `map_tool.py` (`find_objects_res`
  looks three folders up; `MISSION_SCRIPT` writes one-level paths), the editions (only the original's files; ours and
  the players' are never in them), the tests (`test_mp_maps`, `test_mp_files`, `test_script_safety`, `test_mods`,
  `test_player_lists`, `test_rail_rules` reading an installed game), the rig's jobs and `test_missions.ps1`.

### The tree

The maps of the original and ours stay at their paths - the exe, the scripts, the missions' own files, the players'
maps built on a mission's picture and `pvp.lst` name them. The players' maps get a folder of their own, and our
loose help pages go into one. Folder names are English, ASCII and the same in every language (a name of other
letters is read as other letters on a Windows of another code page; the guides say what each folder is in the
player's language).

```
<game folder>\
  guides\                the player's guides: the game's new features, the map editor, mods (in English and Polish)
  maps\                  the game's maps and scripts - the original's place; nothing of it to change by hand
    l01 ... l20\         the 20 missions of the game
    outro\  script\      the game's ending; the scripts every map uses
    template\            (hidden) what a new map in the editor starts from; its script and texts put back by LocoFix (669)
    editor_help\         the editor's help pages (were edithelp*.txt loose in maps\)
    custom_maps\         YOUR MAPS: made in the editor, imported, unzipped or copied in - one folder per map;
                         the game's POLIGON, SANDBOX, PERMAFROST and CLIFFWOOD and the lists pvp.lst, custom.lst
                         too (changes.md 665)
    custom_story\        campaigns: one folder per campaign, its maps inside
    .zips\               zips the game took maps from, kept
    menu.map, logo.map, menu*.lst, hiscores ...   the original's menu files, where the game looks for them
  mods\                  mods: one folder per mod
```

`custom_maps\` and `guides\` each get a `_README.txt` of one or two sentences in the install's language (as
`mods\textures\` has), from the packs' `language.ini`.

**A map's name is its address; where its folder lies is the game's business.** A player's map keeps every path in
its files as today - `maps\<name>\...` - and the game finds its folder in `maps\custom_maps\<name>\` (then, while
it is not moved, at `maps\<name>\`). Nothing inside a map changes when it is moved: its bytes stay the same, so
the match's hashes, a zip of it, an older version of the game (the folder moved back into `maps\`) and a map maker's
own `#include "maps\\<name>\\x.lgc"` all keep working, and a map made with the new version plays in an old one.
Rewriting the paths instead (`maps\custom_maps\<name>\...` in the script, the lists and the ground record, as a
rename does) was weighed and left: every moved map's script would differ from the same map anywhere else, so two
players of one version with the same map from two places would be refused by the match's hashes, an older version
could not read a moved map, and the way back would need the original files kept.

This needs one function, `maps_place` (new; the pure part in a header tested without the game, as `mp_maps.h`):
a path of the form `maps\<name>\<rest>`, where `<name>` is not one of the game's folders (the rule
`game_folder` has), becomes `maps\custom_maps\<name>\<rest>` when that folder is there; any other path, and a
path already naming `custom_maps`, is left as it is. The folders found are kept in memory and read again when
`maps\` changes (the notification the custom maps page already uses), so an open costs no look at the disk. It is
used:
- by the exe's `CreateFileA` and `MoveFileA` (their import table entries; the next section says why these two and
  why nothing of the exe goes past them), so the engine's loads, the scripts' `FOpen` / `FCreate` (the high
  scores) and `Level_Save` go to the folder where it lies;
- by the guard of the script functions `PlayMusicFile` (136) and `PlayMovie` (142) in `script_safety.cpp`, which
  hands the engine the folder's real path: those two end in DirectShow, which opens the file itself;
- by LocoFix's own calls that touch the disk (listed in the next section). Built (stage 2) not call by call but
  through LocoFix.dll's own import table: `maps_place.cpp` gives its entries of kernel32's file functions - the
  `...A` ones and the wide ones, which the C runtime's `fopen` ends in, as it is linked in - a hook that places the
  path, so every call is placed and none can be left out (the risk "a path that misses `maps_place`" below), and
  the files the beta's other branches change (`editor_edit.cpp`'s `.lakes` / `.band`, `lan.cpp`, `mp.cpp`,
  `mods.cpp`) need no edit. A wide path goes through the system's code page (one it cannot spell is no map's
  folder). Not through it: a file name handed to another DLL, which opens the file itself - `SHFileOperationW`
  (the Recycle Bin) and WIC (the map picture, the pictures of a map's own mod), placed by hand. The same
  hooks make a new folder directly in `maps\` of a player's map's name (`CreateDirectory*`, a folder moved in by
  `MoveFile*`) in `custom_maps\`: a new map, Save As, Rename, Import, a zip's map, with no change at those places;
- in reverse (`maps_name`) where a path comes from the disk - the file dialogs, the scan - so what the game keeps,
  shows, sends and compares is always the name's path.

The literal `"maps\\"` places themselves mostly stay: read one by one, most of them are names compared or built
(`game_path`, `folder_of`, the prefix tests of `editor.cpp` 574, 1052-1067, 1385, 1450, `lan.cpp` 387 and 2049-2081,
`mp_maps.h` 89, `script_paths.h`, `mods.cpp` 2293, `editor_exchange.cpp` 509-532's renaming of a package), and a name
stays right as it is. What changes is the moment a name meets the disk.

### The rule, as built (stage 2)

**Which paths are rewritten.** A path a hooked call carries (below) is rewritten only when it is `maps\<name>`
or `maps\<name>\<rest>` - relative to the game folder (also written `.\maps\...`), or absolute with the game folder
as it is spelled in front (`C:\Games\OpenLocoland\maps\...`, or `\\server\share\...\maps\...` when the game itself
lies on that share) - and `<name>` is a folder of `maps\custom_maps\` known to the game, and not one of the game's
own names (`l01` ... `l20`, `script`, `outro`, `template`, `sandbox`, `permafrost`, `cliffwood`, `_new...`,
`_run`, `_run2` ..., `custom_maps`, `custom_story`, `editor_help`, `.zips`), and its old place `maps\<name>\` holds
no mark of a folder of the game's (`editor_new.txt`, `pvp_only.txt`, `campaign.ini`). It becomes
`maps\custom_maps\<name>\<rest>`: exactly `custom_maps\` inserted, the rest of the path as it was written.
`/` counts as `\`; ASCII letters compare without case, other bytes (a code page's letters) as they are; a trailing
dot or space of the name is dropped for the comparison, as Windows drops it when it opens the path
(`maps\cmA.\x` is `maps\cmA\x`; a leading space is kept, as Windows keeps it). Never rewritten: a path with a `.` or
`..` part after `maps\`, one with `..` before it (`C:\Games\x\..\OpenLocoland\maps\...`, `..\OpenLocoland\maps\...`:
not the game folder's own spelling), the long form `\\?\...`, a device `\\.\...`, a drive-relative `C:maps\...`, a
path on another share or drive, and everything not under `maps\`. A relative path means the game folder because the
game's current folder is the game folder (the editor's dialogs keep it: `FOS_NOCHANGEDIR`).
**Opened or created**: the same rule - a new file inside a map's folder goes where the folder lies (or stays at the
old place for a map not moved). One case more: a new folder directly in `maps\` (`maps\<name>` itself, made by
`CreateDirectory*` or moved in by `MoveFile*` from a folder) of a name not the game's, which neither place has, is
made in `custom_maps\` and the name joins the set - that is how a new map gets there.
**At most once**: a rewritten path names `custom_maps`, which is never rewritten, so a call that passes two hooked
layers (the exe's `CreateFileA` -> the language pack's hook -> LocoFix's own `CreateFileA`; `fopen` -> `CreateFileW`)
is placed once; `test_maps_place.py` checks place(place(x)) = place(x).
**Length**: the rewrite adds 12 characters; a map's name is at most 64 (the names' rule), so its paths stay far below
`MAX_PATH`.
**The set** of `custom_maps\`'s folders is read at the start, again when the custom maps page sees `maps\` change,
when the editor makes a folder there, and when an open of `maps\<name>\...` finds nothing at the old place while
`custom_maps\<name>\` is there (a folder copied in by hand a moment ago).

**Hooked**: the exe's import entries `CreateFileA` and `MoveFileA`; LocoFix.dll's own entries `CreateFileA`,
`GetFileAttributesA`, `GetFileAttributesExA`, `FindFirstFileA`, `DeleteFileA`, `RemoveDirectoryA`,
`CreateDirectoryA`, `MoveFileA`, `MoveFileExA`, `CopyFileA`, `SetFileAttributesA`, `CreateFileW`, `FindFirstFileW`,
`FindFirstFileExW`, `DeleteFileW`, `RemoveDirectoryW`, `CreateDirectoryW`, `MoveFileExW`, `SetFileAttributesW` (a
wide path through the system's code page; one it cannot spell is left as it is - no map's folder can have such a
name). By hand: `PlayMusicFile` / `PlayMovie` (their file is opened by DirectShow) in `script_safety.cpp`, the
Recycle Bin (`SHFileOperationW`) in `custom_maps.cpp`, the editor's file dialogs' start folder in `editor.cpp`, and
the pictures WIC opens: the editor's map picture (`map_picture.cpp`, written into the map's folder), a map's own mod's
ground textures (`editor_ground.cpp`) and icons (`mods.cpp`). **The check**: `tools/test_file_calls.py` (CI) reads
the built LocoFix.dll's import table and fails on a kernel32 import that may take a path and is neither hooked nor
on its list of the unhooked with the reason (today `CreateProcessA` - the game's own exe -,
`FindFirstChangeNotificationA` - the whole `maps\` -, `GetFullPathNameA` - no disk access -, `GetLongPathNameW` /
`GetShortPathNameW` - the user's profile in a report -, `GetPrivateProfileStringA` / `IntA` - `strings.ini`,
`Locoland.cfg`, the drawing layers' `layer.ini` -, `SetCurrentDirectoryA` - the game's folder -, `SetDllDirectoryA`
and `LoadLibrary*` - DLLs); on a kernel32 function fetched by `GetProcAddress` that may take a path (only
`maps_move.cpp`'s, the move on the disk's own paths); and on any call in `src/LocoFix` that hands a file name to
another DLL (WIC, `LoadImage`, `ShellExecute`, the shell, the dialogs, `PlaySound`, `mciSendString`, GDI+, ...) and
is not on its list with what its path is.
**Deliberately outside**: every other DLL's own file calls - DirectShow and any codec it loads (hence the two script
functions), the drawing layers (`draw\`: dgVoodoo2 and the others read their own files), `winmm`'s `mciSendString`
(no path), `user32`'s `LoadCursorFromFileA` (`cursores\`), `shell32` and the file dialogs (Windows' own; given a
placed folder, and their result turned back into the name's path by `game_path`); other processes - Setup and
`build.py` (they never open a player's map: "Setup and the tools" below), and the tools, of which the ones that read
a game's maps know `custom_maps\` (`res_tool.py`, `test_rail_rules.py`; `map_tool.py` finds the game from either
place). The script compiler is the exe's own code in the game's process (its opens are the exe's `CreateFileA`). The
launcher is the exe's dialog in the same process.

**The test-mode log** (`LOCOFIX_TEST=1` only; nothing otherwise): every path under `maps\` a hooked call carries,
once each - `maps place: <path> -> <placed path>`, or `maps place: kept <path>` when left as it is - so the first
game run lists every redirect and every open under `maps\` that was not redirected.

**The cost**: one test of the path's start per hooked file call; the string work only for a path under `maps\`.
Measured without the game (`test_maps_place.py`, 200 maps in `custom_maps\`, a mix of eight paths): about 140 ns a
path. In the game, test mode says at each open of a level's `.map` how many hooked calls were placed so far and the
time spent placing them (`maps place: the engine opens ... - N file calls placed so far ..., T ms placing them`;
the difference of two lines is one load's), and `LOCOFIX_NO_MAPS_PLACE=1` (test mode only) leaves the hooks out, for
the same load timed without them. Measured in the test rig (2026-12-22, the box shared with other jobs): from the
start to mission 1's `.map` about 3150-3400 hooked file calls, 2.8-4.2 ms spent placing them in all (under 1.5 us a
call, test mode's counting included); the whole run (start, load, 3 s, close) 28.6-30.8 s with the hooks and
28.2-28.4 s without - a spread of a busy box that the placing's own milliseconds do not explain; a timing of the
whole run apart from that noise needs the box to itself.

### Every way a file under `maps\` is reached

**The original exe** (`steam.exe` of the editions store, SHA-256 `a31e9e51...`, read with its import table and a
disassembly of its code; the addresses are the exe's). Its C runtime is linked in, so `fopen` is the exe's own code
(`crt_fopen` 0x457a86): every open of a file by name - its 19 callers: `ResFile_Open` / `ResFile_Create` (the `.map`,
the `.vid`, `objects.res`), `Script_Load`, `Script_Compile`, `Script_CompileTopLevel` (a script and its includes),
`String_FOpen` (the scripts' `FOpen` / `FCreate`), `String_LoadFile`, the TGA and BMP readers, `Sound_LoadSound`,
`SoundChannel_LoadFile`'s check, the log - ends in the one call of `CreateFileA` at 0x461205 (`crt_461059`), through
the import table entry 0x4750f8, which LocoFix already replaces (`script_safety.cpp`'s check outermost, then
`language.cpp`'s pack redirect). The other file functions the exe imports and who calls them:
- `MoveFileA` (entry 0x4750ec, the runtime's `rename` 0x4580f1): `Level_Save` + 0x155 renames the level's own file
  aside as `tmp_del!.map` when a save goes over it - a map's path; and `Log_Destruct`. It needs the hook.
- `DeleteFileA` (0x47512c, `remove` 0x457f6f): `Level_Save` + 0x6bd (`tmp_del!.map` in the current folder),
  `World_LoadVid` + 0x98e (its temporary file), `Log_Destruct`. Never a map's path: no hook needed.
- `GetFileAttributesA` (0x475074, `crt_45ebb9`): only `crt_458fc2`, the runtime's temporary name for
  `String_TempName` (`c:\tmp`). Never a map's path: no hook needed.
- `GetPrivateProfileStringA` / `IntA`: `IniFile_GetString` / `GetInt` on `strings.ini` and `Locoland.cfg` only
  (`World_Construct`, `Text_Action`, `World_GetMouseTipText`, `Player_GetUnitName`, the script's `GetString` on
  `g_stringsIni`). Never a map's file.
- No `FindFirstFile*` and no runtime `_findfirst` (which would import it): the exe cannot list a folder, so it
  finds a map only by a path it is given.
- What opens a file without the exe's `CreateFileA`: DirectShow - `Movie_Play` (only from `PlayMovie`, script 142)
  and `SoundChannel_LoadFile` (from `Sound_LoadWave`: `PlayMusicFile`, script 136, and the music's own replays,
  `SoundBuffer_Process` and `SetMusicVolume`, which use the name `PlayMusicFile` kept) hand the name to `RenderFile`;
  hence the guard of 136 and 142 above, which gives them the real path, kept by the engine for the replays.
  `mciSendStringA` sends only `play` / `stop` / `close FWMUSIC`, no path. `LoadCursorFromFileA` (`Cursor_Show`):
  `cursores\` only. `ShellExecuteA` (`Exec`, 152): a map's script may not start programs (`script_safety.cpp`).
- So the layer is the exe's import table, two entries, plus the two script functions; no call of the exe that can
  carry a map's path goes past it.

**The editions.** Eight of the ten editions the project knows - the Steam depots English, German, Hungarian, Polish,
Portuguese, Russian and the Polish and Czech discs - have this very exe, byte for byte (`tools/editions/*.tsv`: one
SHA-256). The built `Locoland.exe` has the same import table and the same calls of these functions; the one
difference is a `LoadLibraryA` reference of the added code that loads `LocoFix.dll`. The other two - the English
beta/demo and the Italian disc - are packed (their import tables hold only `LoadLibraryA` / `GetProcAddress`), and
Setup installs them as they are, without LocoFix (setup.md): they have no custom maps page and no editor, and their
`maps\` is never moved.

**LocoFix** - 323 calls of a file function in 45 files (`fopen` / `fopen_s` / `_wfopen`, `CreateFileA` / `W`,
`CopyFileA`, `MoveFile(Ex)A` / `W`, `DeleteFileA` / `W`, `FindFirstFileA` / `W`, `GetFileAttributes(Ex)A`,
`SetFileAttributesA`, `CreateDirectoryA` / `W`, `RemoveDirectoryA` / `W`, `SHFileOperationW`,
`FindFirstChangeNotificationA`, `GetFullPathNameA`; no `std::ifstream`). They reach the exe's import table never -
LocoFix's calls go to Windows straight - so each that may carry a player's map path goes through `maps_place`:
- the custom maps page: `custom_maps.cpp` 91, 94, 105 (`exists`, `read_file`, `write_file`), 157, 173 (`entries`,
  `quiet`; the scan lists `maps\` and `maps\custom_maps\`), 185-186, 362, 596, 616, 657-663, 699 (the Recycle Bin,
  a wide path); 419 watches `maps\` with its subfolders, so `custom_maps\` is watched already;
- the editor: `editor.cpp` 282, 312, 717, 735, 777, 799, 802, 895, 1092, 1099, 1135, 1272-1276, 1518, 1653, 1726;
  `editor_edit.cpp` 25698 (the whole path shown: the real one), 28814-28890 (`.lakes`), 28985-29020 (`.band`);
  `editor_newmap.cpp` 144, 155, 245, 425-455, 803-843, 976-1017, 1107-1141, 1188, 1322-1324, 1488-1489, 1712-1731
  (the test build's check of every `.vid`: both folders), 2111-2112; `editor_mission.cpp` 249, 260, 272;
  `editor_exchange.cpp` 57, 68, 306-353, 379, 568-628, 708-715 (a zip's map: into `custom_maps\`);
  `map_picture.cpp` 111, 261, 265, 381, 386 (the preview `<map>.png`, wide calls); `level_save.cpp` 116-197;
  `briefing_pages.cpp` 59; `test_map.cpp` 62; `script_check.cpp` 226;
- the match: `lan.cpp` 306, 322, 2065; `mp.cpp` 1504, 1515, 1539 (the map's hash); `mp_files.cpp` 80, 234;
- mods a map brings: `mods.cpp` 1124, 1625, 1712, 1908-1913, 1930 (and the paths of 297, 312, 429, 643 when they
  reach the disk); `mods_merge.h` `map_folders` 832-865 (lists `custom_maps\` too and keeps each map's name, the
  folder resolved where `mod_sources` makes the source's disk path) - its helpers 480, 489, 774, 1348, 1460, 2309
  then get real folders and stay as they are; `mod_scripts.h` 174 the same; `mods_scripts.cpp` 339, 372;
- a script's own writes: `script_disk.h` 71, 103, 121, 145 (the high scores into the map's folder, after
  `script_paths.h`'s rule has judged the name's path);
- campaigns (`campaigns.cpp` 93, 109, 249) only if the campaigns at the old place move too (question 3).
Never a player's map, read and left: `determinism.cpp`, `draw_*.cpp`, `language.cpp` (`lang\`; its redirect, inside
the exe's hook of `maps_place`, is given the folder's path: the packs hold only our maps, never in `custom_maps\`), `locofix.cpp`, `thread_pool.cpp`, `report.cpp`,
`recorder.cpp`, `sampler.cpp`, `options.cpp`, `test.cpp` (logs, screenshots), `update_check.cpp` and `wormhole.cpp`
(Downloads, the servers' list), `mods.cpp`'s `mods\` and `mods\.merged\` writes, `mods_zips.h` (a mod's zip; a map's
goes through `editor_exchange.cpp`), `mods_scripts.cpp` 115, 225, `wholes.cpp`, `mp.cpp` 4134-4137 and
`mp_files.cpp` 216, 291, 350, 454 (logs, `lang\`, `maps\script`), `interface_texts.cpp` (cursors),
`goals_block.cpp`, `menu_version.cpp`, `editor_ground.cpp` 246 (`editor\textures.tsv`), 355 (textures), 3522 and
`editor_newmap.cpp` 1547 (`maps\lNN\` only), `editor_mission.cpp` 7084 (`music\`), `editor.cpp` 559-656, 1209 and
`editor_newmap.cpp` 2052 (the scratch, which stays in `maps\`), `editor.cpp` 1466 (the Desktop),
`editor_exchange.cpp` 434 (a zip anywhere), 660-682 and 711-716 (`maps\.zips\`), `mods_window.cpp` 114
(`mods\`; its "open the maps folder" may open `custom_maps\` instead).

**Setup and the tools.** Setup and `build.py` never list a player's map (read: `clean_up` 742-826 works on the
install's record, our help pages by name, the scratch by its mark, the unfinished saves `*.saving` anywhere in
`maps\` - in `custom_maps\` too, as today; `unit()` 733 makes `maps\custom_maps` one unit as it makes
`maps\custom_story` one, which is right: the build writes nothing there but the note). The tools that read a game's
maps: `res_tool.py` `map_folders` (as `mods_merge.h`'s, both to learn `custom_maps\<map>`), `mods_zips.py` 419-429
(the tests' map taker: into `custom_maps\`), `map_tool.py` `find_objects_res` (four folders up: finds the game from
`maps\custom_maps\<map>\` - it does not from a campaign's map, three deep, today), `test_rail_rules.py` (an
installed game's maps by `custom.lst`).

**The lists.**
- CUSTOM MAPS: as today - POLIGON first, then every player's map by title A to Z (changes.md 231), from
  `custom_maps\` and any map not yet moved; match-only maps (`pvp_only.txt`) are left off as now. The page's last
  line says once when maps were moved and where to ("MAPS MOVED TO MAPS\CUSTOM_MAPS").
- HOST GAME's MAP row: as today - `pvp.lst` first, then the maps switched as match maps A to Z. A match map needs
  no folder of its own: being one is the switch in its script, and our two stay where `pvp.lst` names them. The
  wire carries the name's path `maps\<name>\<name>.map` (`mp_maps.h` unchanged), and the joiner finds it in its own
  list by the same rule.
- The editor's Open and Save As: the dialog opens in `maps\custom_maps\`; a map is always saved as
  `maps\custom_maps\<name>\` (a new map, Save As, Rename, an import, a zip's map, Run the level's copy stays in the
  hidden `maps\_run`). The game's maps open from `maps\` as now.
- Names: the rule of "Map files" stays (1 to 64 printable ASCII characters ...). A folder of Czech, Russian or Polish
  letters is listed with the reason, as today ("needs English letters"); the move takes it along with its name as it
  is (the wide calls, so no letter becomes `?`).

### The move at the update

Done by the game, not by Setup: one piece of code in LocoFix for the update and for a map put into the old place
later; Setup, as today, writes nothing of a player's map (it only puts our files in and takes our old ones out:
`edithelp*` from the root of `maps\`, by the install's record).

- **When.** At the start, before the menu or the editor reads a list, and again when the custom maps page sees
  `maps\` change (a folder written to in the last 3 s is looked at again later, as a copy under way is today).
- **What.** A folder directly in `maps\` that is a map (`<folder>.map`, or the one `.map` of a folder renamed by
  hand) and not the game's (the missions, `script`, `outro`, `permafrost`, `cliffwood`, `template`, `custom_story`,
  `custom_maps`, `editor_help`, `.zips`, the scratch, a folder with `campaign.ini`), not a match map without
  enemies (`pvp_only.txt`), not a link (a junction). A folder that is not a map (none, or two `.map` none its own) is
  left where it is. As built: `maps_place.h` `what_moves` (tested), `maps_move.cpp`.
- **How.** The folder is renamed into `maps\custom_maps\` with its name (`MoveFileExW` within one disk: nothing
  copied, no file opened or changed - its `.vid`, scripts, sounds, `mods\` and anything else of it go along as they
  are). Nothing is ever deleted or overwritten: when `custom_maps\` has a folder of that name already, both stay,
  the one in `custom_maps\` is the map, and the log and the page's line name the other.
- **Once.** A moved folder is not in `maps\` any more, so a second start moves nothing; there is no flag to keep.
- **Written down.** `logs\maps-moved.txt` (and `LocoFix.log`): the date, the version, each folder from where to
  where, and every folder of the player's that stays with why (`maps_place.h` `stays_why`: two `.map` none named
  after the folder - "rename that one to <name>.map and it moves" -, no `.map`, the editor's scratch, a match map
  without enemies, a link, a name both places have, a folder that could not be moved), so a player asking where a
  map is can be answered from this file. A "stays" line goes into the file once (the same line there already:
  not again - an old Setup's campaign kept at the old place stays so at every start, and the file must not grow);
  `LocoFix.log` says it once a run. The game's own folders are not mentioned. The problem report's zip takes it.
- **The way back.** Moving the folders back into `maps\`: the files are as they were, so an older version reads
  them. `custom_maps\_README.txt` says so in one sentence, `logs\maps-moved.txt` after each move too, and the menu's
  notice in its second line (an older version cannot tell the player anything). The campaigns: `custom_story\` is
  their place since v0.2.15-beta.2, which finds them there as they are; v0.2.14 and v0.2.15-beta.1 need
  `maps\custom_story\<name>` moved back to `maps\<name>` (`maps-moved.txt` says so when campaigns moved).
- **A folder that cannot be moved** (a file of it open, read-only, a folder of another user, a disk of other rules):
  it stays, the map still plays from the old place, the log says why, and the next start tries again.
- **Out of habit.** A map put into `maps\` later still works and is listed; the game moves it as above and the page
  says so once.
- **Paths that point at a map.** Another map's ground record or `#include` naming `maps\<name>\...`: found through
  `maps_place`. A campaign's steps name maps inside its own folder: untouched. High scores: written by the
  hooks into the folder where it lies. The registry's progress: by names, untouched. Nothing of a player's map is in
  the install's record, so no update removes it.
- **A match between versions.** A guest of v0.2.15-beta.4 and a host of the version with the move never play: the
  menu's HELLO refuses another LocoFix.dll first ("another version"), as between any two versions. Two games of the
  new version find the same map by its name wherever each keeps it, and its hashes are the same since no byte of it
  changed.
- **The Steam copy** is never written (Setup only reads it); the editions check covers the original's files, which
  do not move.
- **Uninstalling.** `custom_maps\` is the player's (not in the record): kept when the player keeps their files, gone
  with everything when they do not - as `maps\<name>\` is today. Setup's question names the folder ("maps made in
  the editor or added (maps\custom_maps)", every language).
- **Campaigns at the old place** (`maps\<campaign>\` with `campaign.ini`, formats.md "Campaigns at the old place";
  decided: moved). The same rules, into `maps\custom_story\<campaign>\`, and `maps_place` maps `maps\<campaign>\...`
  there too, so the campaign's own paths (its maps' scripts name `maps\<campaign>\<map>\...`) keep working
  unchanged. The progress is keyed by the campaign's folder name (`c<player>_<campaign>`), so every mission won stays.
  A campaign of that name already in `custom_story\` keeps the old one where it is, as today (the new place's is the
  campaign; the log says so). `campaigns.cpp` 93, 109, 249 then go through `maps_place` too.

**The notice** (decided: the player is told after the game starts, without intruding).
- What: one line, "Maps moved to maps\custom_maps: 3 (logs\maps-moved.txt)", or with campaigns "Moved - maps: 3 to
  maps\custom_maps, campaigns: 1 to custom_story" (a number after its label: right for any count in every pack), in
  the pack's words (`MapsMoved`, `MapsMovedCampaigns` of
  `[Editor]`, every pack; `check_lang.py` checks their widths against the place). When maps moved, a second line
  under it: "An older version finds them only after they are moved back into maps\" (`MapsMovedOlder`); with
  campaigns, whose first line has no room for the log's path, a last line "The list and the way back:
  logs\maps-moved.txt" (`MapsMovedList`). GUIDE.md / PRZEWODNIK.md "Where your maps are" say the same.
- Where: in the main menu, beside the version line in its corner (`menu_version.cpp` draws there already: same
  font, same place rules), not over the menu's buttons. Never in a mission, a match, the editor or the end screen:
  it is drawn only while the main menu is on screen (`main_menu_on_screen`).
- How long: 12 s of the main menu (only its own frames count: a mission or the editor between adds none), then it
  fades out over a second. No box, nothing to click; a click does not end it (as built - the menu's clicks are the
  engine's, and the line is clear of its buttons).
- Kept until shown: the counts wait in the registry (`MapsMovedLast`) till the main menu has shown the line in
  full - a move while the player is in a mission or the editor (the game started straight into a level, the
  custom maps page left for one) is said the next time the menu is on screen, a game closed first says it at the
  next start; a second move before that adds its counts to the waiting ones.
- Once: each move has a number (the time of the move, written with it in `logs\maps-moved.txt`); the registry keeps
  the number last shown (`MapsMovedShown` beside LocoFix's other values, the test key in test mode). A new move - a
  later map moved out of habit - shows its own line once.
- A move made while the game runs (a map copied into `maps\` while the CUSTOM MAPS page is open) is said the next
  time the main menu is on screen, by the same line (as built; the page's own line under the list is not used).
- Kept from the log: a folder that could not be moved is not in the line (it plays from the old place); the log
  says why.

**Retiring POLIGON** - built as changes.md 666 (the maintainer, 2026-12-25: "what do we need POLIGON for - we have
the new sandbox, that is enough"), with the plan below adapted to 665: POLIGON's files are the tests' map `rigtest`
in `tools/test_maps/rigtest/` (its packs' texts kept in `tools/test_maps/lang/<code>/rigtest/`, not installed), a
name no version ships and the page never shows; `build.py --dev` puts it into `maps\custom_maps\rigtest\` - a
player's map's place, its paths `maps\rigtest\...` - and the rig's scripts and `test_game.ps1` open it there; a
build without `--dev` (Setup) has no test map. `editions.py check` runs SANDBOX (`maps\SANDBOX\SANDBOX.map`), its
builds being without `--dev`. SANDBOX is the custom maps page's first map. `pvp.lst` lists PERMAFROST and CLIFFWOOD;
an update takes POLIGON's line out of a player's list whatever its title (`RETIRED_LINES`: its path is SANDBOX's
now) and keeps their own lines. An update takes POLIGON away (`retire_old_maps`): `maps\sandbox\` of an install up to
v0.2.15-beta.4, `maps\custom_maps\sandbox\` a test build's game moved there and the packs' `lang\<code>\maps\sandbox\`
go when nothing of the player's is in them; a folder with anything of theirs is kept whole as their map
`maps\custom_maps\sandbox_OLD\`, and a pack's text they changed is set aside. A player's map whose ground is POLIGON's
picture gets a copy of it first (`keep_grounds`). The test builds' folder of the try-out map before it was named
SANDBOX goes the same way (a changed one kept as `SANDBOX_OLD`). POLIGON is told from the new `SANDBOX\` by its
content: its script's `SANDBOX_DRIVE_TEST`, in every POLIGON released and never in SANDBOX (`poligon_folder`).

The design as it was:

**Retiring POLIGON** (decided: POLIGON is out of date; a new, better try-out map in `custom_maps\` takes its place,
not offered for a match; who makes it is open). Nothing is deleted before the new map exists. What names
`maps\sandbox\` today (`git grep -i sandbox`):
- the game: `custom_maps.cpp` (POLIGON first on the page, its title from its script, a game folder), `editor.cpp`
  (`release_map`: not saved over, its maps saved as `poligon<n>`), `editor_mission.cpp`, `editor_newmap.cpp`,
  `editor_edit.cpp`, `push_line_guard.cpp`; `pvp.lst` (`maps\sandbox\sandbox.map = SANDBOX`, and the three shipped
  versions' SHA-256 in `build.PLAYER_LISTS`); the strings of the six packs (its title, `strings.override.ini`) and
  its briefings (`lang\<code>\game\briefings\sandbox\`); help page 21 in five packs; `build.py`, `release.py`,
  `editions.py` (its `check` runs `maps\sandbox\sandbox.map`), `languages.py`, `translate_kit.py`;
- the docs: GUIDE.md, PRZEWODNIK.md, MAP_RULES.md and the developer pages (about 150 lines);
- the tests above all: `test_game.ps1`'s default map, `tools/rig/rig.ps1` (30 lines), `RigHost.cs`, `load.ps1`,
  the guest's scripts, `ground_fuzz.py`, `test_rail_rules.py`, `test_script_safety.cpp`, and most sessions' own rig
  scripts, which open `maps\sandbox\sandbox.map`;
- the players' maps: one saved from POLIGON before its picture was taken along on a Save As may still name
  `maps\sandbox\sandbox.vid` as its ground.
The plan:
1. The tests keep their map: its sources move from `game/maps.new/sandbox/` to the repository's tools (a test map,
   not shipped), and `build.py --dev` - the builds the rig runs - puts it into `maps\sandbox\` as now; Setup's builds
   do not. No rig script changes. (To check when it is built: that every rig copy comes from a `--dev` build.)
2. The new try-out map ships in `game/maps.new/custom_maps/<name>/`, built into `maps\custom_maps\<name>\`, a map
   of the page like a player's, first on the page in POLIGON's place, never in `pvp.lst` and without `PVP_MAP`.
3. An update over an install with POLIGON leaves `maps\sandbox\` where it is (the build no longer writes it, so
   `clean_up` takes none of it - only files of a unit it writes); the game's rule that it is a game folder goes, so
   the move takes it into `custom_maps\sandbox\` as a player's map: listed as POLIGON, editable, deletable by the
   player. A map whose ground is `maps\sandbox\sandbox.vid` keeps it through `maps_place`. Its high scores stay
   with it. An uninstall then counts it as the player's (not in the new record).
4. `pvp.lst`: our line `maps\sandbox\sandbox.map = SANDBOX` leaves the list we ship (its old versions stay in
   "shipped", so an untouched list is replaced); a player's copy still has the map in `custom_maps\` and may keep
   it in their own lines.
5. The docs, the guides and help page 21 name the new map when the guides are brought up to date at the end of
   that release's work.

**Changed by changes.md 665** (the maintainer, 2026-12-25: "the multiplayer maps can go to custom maps too"; "the pvp
list goes into custom maps too"; their folders in capitals so they stand out among the players' maps): the maps of
the release - SANDBOX, PERMAFROST and CLIFFWOOD - are installed into `maps\custom_maps\<NAME>\`, folders and files in
capitals (`build.py` `SHIPPED_CUSTOM`, `maps_place.h` `shipped_custom`, any case the same name; `game_name` no
longer names them, `release_name` keeps SANDBOX and the template from being saved over, renamed or deleted), and the
lists `pvp.lst` and `custom.lst` lie in `maps\custom_maps\` (`mp_maps.h` `PVP_LIST`, `custom_maps.cpp` `LIST`,
`menu.lgc.patch` `CUSTOM_LIST`). Their paths and the lists' lines stay `maps\<NAME>\...`. The template stays at
`maps\template\` (hidden). A match map without enemies (`pvp_only.txt`) of a player's moves into `custom_maps\` as any
map (the page skips it there as at the old place). An update: `move_old_maps` removes the old `maps\<name>\` of such
a map when it holds only files of the last install's record, files the same as the new place's, and high scores
(copied to the new place first); a folder with anything of the player's is moved whole to `custom_maps\<NAME>_OLD\`
(`_OLD_2` ... when taken), said in install.log; a folder of ours in another case on disk gets our spelling
(`match_case`). `pvp.lst`: the player's lines at the old place are carried over (`player_list`), our line in an older
spelling is ours, once, in capitals; then `move_old_lists` removes the old file when every map of it is in the new
one; the old `custom.lst` is removed (the game writes the new one). An older version on the same folder finds none of
these maps nor the lists: it offers only the maps switched as match maps and writes its own `maps\custom.lst`. The
text below is the design as it was before 665.

**The match maps** stay at `maps\permafrost\` and `maps\cliffwood\`: `pvp.lst` (ours and the players' lines) names
them, and their files' own paths say `maps\permafrost\...`; a folder of their own (`maps\match_maps\`) would change
nothing a player sees on HOST GAME's page, and through `maps_place` it would be a second place to resolve for no
gain. They are apart already: `pvp_only.txt` keeps them off the custom maps page, and they are not the players'.

**The help pages** go to `maps\editor_help\` (decided: a folder of their own). Under `maps\` rather than beside the
guides, because only LocoFix reads them - `editor_panel.cpp` 227 (`maps\edithelp.lst`, whose lines name each page
by its path) and the fixed pages of `editor_panel.cpp` 1575-1578 and `editor_mission_panel.cpp` 2426 - through
the language pack's redirect, which takes any path under the game folder (`lang\<code>\maps\editor_help\...`);
they are the game's data in the pack's code page and the game's page format (14 lines of 44 characters), not
text for a person to open, while `guides\` holds what a person reads. The change: the list's lines and the five
fixed names, `languages.py` `pack_path` (`game/editor/*.txt` -> `maps\editor_help\`), `build.py` (`game/maps/`
-> the new folder; `clean_up`'s `HELP_PAGE` removes the old ones at the root, as it removes older help pages
today), `check_lang.py`, `translate_kit.py`. Last, after the branches of the beta's wave that add or renumber
help pages are merged.

### Folder names of other letters

Today (read in `custom_maps.cpp` 157, 207-226, 533, 567-586, `mods.cpp` 1617, 1769, `editor.cpp` 994-1036): every
list of `maps\` is `FindFirstFileA`, which gives a name in the system's code page (Windows' "language for programs
that do not use Unicode"), and every open is an `...A` call in that code page too.
- A map folder of Polish letters on a Polish Windows (or Czech on a Czech one): the name comes back whole; the
  custom maps page lists it under a title of its English letters only (`clean_title` drops the rest), and opening
  it is refused with "Its folder's name needs English letters." (`name_chars_problem`). The launcher's list of
  mods and custom maps shows the name read as UTF-8 (`mods.cpp` 1769, `utf8()`), so its letters come out wrong.
- The same folder on a Windows of another code page (Russian letters on a Polish Windows): `FindFirstFileA` gives
  `?` for each letter it cannot write; `maps\?????\?????.map` is a name no file has, so the folder is not listed at
  all and nothing says why.
- The editor never makes such a name (save, Rename, an import or a zip's map keep to printable ASCII:
  `map_name_problem`, `exchange_import_name`); such folders come only by hand.

The move makes it the same, not worse: it lists and renames with the wide calls (`FindFirstFileW`,
`MoveFileExW`), so such a folder moves whole with its true name and is in `custom_maps\` what it was in `maps\`. It
can make one thing better at little cost: the scan, by `FindFirstFileW` and `WideCharToMultiByte` with
`WC_NO_BEST_FIT_CHARS` and its "used the default character" answer, knows a name the code page cannot write and
lists it with the reason ("Its folder's name needs English letters.") instead of leaving it out silently. Playing
such a map is still refused: its own files name its folder in their bytes, read by the engine's `...A` calls in
the code page of the Windows it runs on - a name that is right on one Windows is other letters on another, and in a
match the two sides would name different folders.

The open task "mod names in Czech / Russian shown as ?" has the same root: names travel as bytes of one code page
and are written or shown in another. A mod's folder comes from `FindFirstFileA` (`mods_merge.h` 774, 792: `?` for a
letter outside the system's code page), its `name=` is UTF-8 turned into the language pack's code page for the menu
(`mods.cpp` 1429-1430, 2027, 2207: `WideCharToMultiByte` writes `?` for a letter the pack's code page lacks - Czech
letters in the Russian pack's 1251, Russian ones in 1250). The fix they share: read names from the disk with the
wide calls, keep them as UTF-8 inside LocoFix, convert once where they are shown (the pack's code page, or the wide
text of the launcher), and say "needs English letters" where a name must reach the engine's `...A` calls - one
helper for both, built with whichever of the two comes first.

The helper, as designed (`disk_names.h`, new; built only when the task is given out):
- **Where names are read in the system's code page today:** the folders of `maps\` (`custom_maps.cpp` 157, 173,
  `editor.cpp` 656, `editor_newmap.cpp` 1712, `campaigns.cpp` 249), of `mods\` and a map's `mods\`
  (`mods_merge.h` 774, 792, 1348, 2309, `mod_scripts.h` 174, `mods.cpp` 1712), a package's files
  (`editor_exchange.cpp` 306-379, 568, 598), the match's file lists (`mp.cpp` 1515, 1539, `mp_files.cpp` 234), the
  file dialogs and Rename's field (`editor.cpp` 994-1036, 1637: `CP_ACP` by hand).
- **Where they are shown:** the menu's pages - the custom maps page's titles (`clean_title`, ASCII only), the MODS
  page (`ModName`, the pack's code page), the campaigns' page (`campaigns.cpp` 121, UTF-8 to the pack's code page) -
  drawn by the engine in the pack's font; the launcher's windows (wide text: `mods.cpp` 1531, 1769 - the latter
  decodes a code-page name as UTF-8); the editor's boxes and status line (the pack's code page, `ui_wide`); the logs
  (bytes as read).
- **What it does:** `list(folder)` lists with `FindFirstFileW` and gives each name as UTF-8 together with
  `ansi` - the system code page's bytes when `WideCharToMultiByte(CP_ACP, WC_NO_BEST_FIT_CHARS, ...)` writes it
  without the default character, else empty; `shown(name, code_page)` turns UTF-8 into the pack's code page for the
  menu (a letter it lacks as its plainest Latin form where one exists - `č` -> `c` - else `?`, the same rule in
  every place) and into UTF-16 for the launcher; `disk(name)` gives what an `...A` call may be given, or says
  "needs English letters". The listing places above take `list`, the showing places `shown`, so a name is read once
  and shown in one way everywhere; a name with an empty `ansi` is listed with its reason, never silently left out.
- **What it does not do:** make such a map playable or such a mod's folder loadable by the engine - its paths go
  through the exe's `...A` calls; the maps' names rule stays printable ASCII.

### Two faults of ours, built with it

Neither is a fault of the original game (`BUGS.md` lists those), so they go into `changes.md` when built:
- **`l` with any two digits counts as a mission's folder.** `campaign_folder` (`custom_maps.cpp` 191-194) takes
  `l00` ... `l99`; so do `editor.cpp` 795, 1385, 1450, `editor_exchange.cpp` 358 and `editor_ground.cpp` 2759. A
  player cannot name a map `l21`, and a map folder `l21` copied in by hand is left off the custom maps page without
  a word (the scan skips it as the game's). The fix: one rule - the game's missions are `l01` ... `l20` - in
  `custom_maps.cpp`, used by the other places; with `maps_place` it is needed anyway, as `maps\l21\` must resolve
  to `custom_maps\l21\`. The editor's own searches over `l01`-`l40` (`editor_ground.cpp` 3512-3521) and
  `editor_mission.cpp` 6309 only read missions that exist and stay.
- **Uninstalling with "keep my files" removes `maps\pvp.lst` with the player's own lines.** The list is in the
  install's record (`build.py` `written_files` 719-730 leaves out only `PLAYER_FILES` and the high scores), so
  `installer.py` `players_files` 1492-1521 does not count it as the player's, and `remove_install` 1524-1535 deletes
  it. An update keeps those lines (`merge_player_list`); the uninstall that promises to keep the player's files does
  not. The fix: `players_files` counts a file of `PLAYER_LISTS` as the player's when it is not byte for byte one of
  the versions we shipped (their SHA-256 are there already), and keeps it; `test_player_lists.py` gets the case.
  (`Locoland.cfg` is removed on purpose - setup.md - and stays so.)

### Stages

Each stage can ship alone and is useful alone; each needs the ones before it only where it says so. The order
decided: the two faults first (built: changes.md 504, 505), then stage 2, then stage 3, and stage 1 last.
1. **The help pages into `maps\editor_help\` and the guides into `guides\`.** (The help pages written 2026-12-22, after
   the wave's merge: `game/maps/editor_help/`, `languages.py`, the two panels, `check_lang.py`, `translate_kit.py`;
   the guides, plain text as decided 2026-12-22: `build.py` `GUIDES` - docs/GUIDE.md, PRZEWODNIK.md, MODDING.md as
   `guides\GUIDE.txt` ..., in `release.py`'s payload.) Our files only; nothing of a
   player's moves. Needs nothing else, but waits for the beta's other branches that add help pages. Proves:
   `check_lang`, the packs built, the editor's help pages opened in each language in the rig, an update over
   v0.2.15-beta.4 leaving no `edithelp*` at the root of `maps\`.
2. **`maps_place`, the listing of both places, and new maps into `custom_maps\`** (written 2026-12-22: `maps_place.h`
   with `test_maps_place.py`, `maps_place.cpp`, the page's scan, `mods_merge.h` / `res_tool.py` `map_folders` with a
   `test_mods` case, the editor's dialogs, the guard of 136 / 142; the game proof waits for the rig). The editor saves, imports and
   takes a zip's map into `maps\custom_maps\`; the maps already in `maps\` stay and work as before; nothing is
   moved. Useful: from then on the players' new maps are apart, and every path of the game passes the one function
   - the risky part, proved while no player's map has moved. Proves: the test-mode log of every open (no open of a
   player's map at a place it is not), the custom maps page with maps in both places, edit / save / Rename / Save
   As / Run the level / export / import there, a match on a map of `custom_maps\` against the same map in `maps\`
   of the other game (same name, same bytes: it starts), the 20 missions, the repository's checks. A player who
   goes back to an older version sees the maps saved in `custom_maps\` only after moving them into `maps\`
   (their bytes name `maps\<name>\`, so they work there): said in the release notes.
3. **The move** - at the start and for a map put into `maps\` later, the campaigns at the old place with them, the
   log, the notes, the notice, Setup's uninstall text (written 2026-12-22: `maps_move.cpp`, `what_moves` and the
   campaigns' set in `maps_place.h` with their tests, the notice in `menu_version.cpp`, the words in six packs; the
   game proof waits for the rig). Needs stage 2. Proves: Setup over v0.2.15-beta.4 with the prepared `maps\` of "What could break",
   every file's SHA-256 the same after it, a second start moving nothing, the way back into a v0.2.15-beta.4 copy.

### What changes in the code (estimate in working days)

| Part | Days |
|---|---|
| `maps_place` / `maps_name` with its test (the rules, the game's folders, two folders of one name, case, letters outside ASCII, the cache) | 1 |
| the exe's `CreateFileA` (in the chain after the scripts' check and the language redirect) and `MoveFileA`; the guard of `PlayMusicFile` / `PlayMovie` | 0.5 |
| LocoFix's calls through it (about 110 of the 323, listed above): the custom maps page, the editor (save, the dialogs, Rename / Delete / the moving save, export / import, a zip's map, a new map, `.lakes` / `.band` / the preview), the match's lists, hashes and file groups, the mods of maps, the scripts' writes, the level guard | 3 |
| the names of other letters listed with their reason (wide scan) | 0.5 |
| the two faults of ours (`lNN`, `pvp.lst` at the uninstall) with their tests | 0.5 |
| the move, its log, the page's line, the `_README.txt` notes, the words in every pack | 1 |
| `editor_help\`: `build.py`, `languages.py`, `check_lang.py`, `translate_kit.py`, the editor's two readers, `clean_up` | 0.5-1 |
| `guides\`: `release.py`'s payload, `build.py`, the format (below) | 0.5-1 |
| the tools: `res_tool.py` / `mods_merge.h` `map_folders`, `mods_zips.py`, `map_tool.py` `find_objects_res`, `test_rail_rules.py` | 0.5 |
| the docs: formats.md "Map files", editor.md, editor-ui.md, lockstep-design.md (the joiner's "put its folder in maps\"), GUIDE.md / PRZEWODNIK.md (every "maps\" a player reads), MAP_RULES.md, changes.md | 1-1.5 |
| the proof in the rig (below) | 1.5-2 |
| **together** | **about 11** (stage 1 about 2, stage 2 about 6, stage 3 about 3, with their proofs) |

### What could break, and how it is proved

- A path that misses `maps_place` - a LocoFix place left out, or an engine call not hooked - finds no file: a map
  not listed, a black ground, a script not found, high scores not written. Proof: in test mode every open is in
  `LocoFix.log` (`open <path>`); a rig run of the scenarios below with every open of `maps\<a player's map>\` checked
  against the files there, none missing.
- The move. Setup of the new version over v0.2.15-beta.4 in the rig, with a `maps\` prepared with: a map of its own
  ground, script, sound and `mods\`; a map on a mission's ground; a map whose ground lies in another map's folder; a
  folder renamed by hand; a folder of Polish letters; a read-only one; one with a file held open; a name in both
  places; a campaign at the old place; a folder that is not a map. Every file's SHA-256 before and after (the same,
  the places as the log says), the page's list, each map played, edited, saved, renamed; a second start moves
  nothing; a map copied into `maps\` while the game runs is moved and said; the way back - the folders moved into
  `maps\` of a v0.2.15-beta.4 copy play there.
- The 20 missions (`-Job missions`), since every file the engine opens passes the hook.
- A match: two games of the new version, the host's map in `custom_maps\`, the guest's the same map imported from a
  zip - the match starts; a guest of v0.2.15-beta.4 against it is refused as another version, as before.
- The repository's checks: `test_mp_maps`, `test_mp_files`, `test_script_safety`, `test_mods`, `test_player_lists`,
  `test_edition_files`, `check_lang`, `editions.py check`, and the new test of `maps_place`.
- Uninstall in the rig, both answers: `custom_maps\` kept / gone with the rest; the Steam copy byte for byte the same.

### Still open

- Who makes the new try-out map that replaces POLIGON.
- The helper for names of other letters (with "mod names shown as ?"): designed above, built when it is given out.

The six questions of the first version of this page are answered under "Decided" at the top.
