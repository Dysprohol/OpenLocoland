# Quick start and repository layout

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

## Quick start

**Players** need only Locoland installed through Steam and `Setup.exe` of a release (see
"Release"; no Python, no Visual Studio). Setup finds the Steam game, installs OpenLocoland into
a folder of its own (`%USERPROFILE%\Games\OpenLocoland` by default; the Steam folder is only
read and never changed) and makes the shortcuts "Locoland" and "Locoland - edytor map" ("map
editor" in English) on the desktop and in the Start menu. In its window, under the game's logo
(read from the Steam copy): the window's language (the system's when the window has it -
English, Czech, German, Hungarian, Polish, Portuguese, Russian - otherwise English), the Steam
folder and the install folder (both can be chosen by hand), the game's language (for a new
install the system's when it can be built, otherwise English, otherwise the Steam copy's own; an
update keeps the one chosen; only the languages that can be built can be chosen, the others are
greyed with the Steam console commands for them; when none can be built - a copy whose language
Setup cannot tell - the box says the game stays as in its files) and the two options below. Running Setup again over the install updates it; Uninstall
in the same window removes it. The player's guide is `docs/PRZEWODNIK.md` / `docs/GUIDE.md`.

**Options** (off by default; chosen in Setup and as two boxes in the game's launcher window,
under the language - the launcher's choice counts from that start on, nothing is reinstalled):

- **Cheats** ("Kody twórców" / "Cheat keys"): the developer keys of the original game -
  h repair, W win, B create units, A change army, K destroy the enemy, M money, # a big train
  (wagons on the track nearest to the pointer), x an explosion, D the AI's debug view (`maps\script\dokeys.lgc`; see "Developer mode").
- **All missions** ("Wszystkie misje"): every mission of the strategic map can be played. The
  player's progress is not written: the later missions show as playable while the stored progress
  stays as it was, and a win advances it only when the mission won is the next one in line (as
  always in normal play, where a later mission cannot be played) - so turning the option off
  shows the real progress again. The missions' scores are saved as before.

The launcher is a wide window since 2026-12 (`launcher_layout.cpp`): the picture on the left, the
settings in a column on the right in three parts split by a line - the picture (full screen,
resolution, graphics, FPS counter, frame limit), the game (language and the two boxes above), the
updates - and Report a problem, Game folder, OK and Cancel in one row at the bottom.

**The version a player reads** (`version_text.h`, 2026-12). Asked for their version, a player
answered "1.02": the titles were the original exe's "Locoland v 1.02" with ours after it. Now the
launcher's and the game window's titles and the main menu's corner read only "OpenLocoland
v0.2.14-beta.2", the release first; a build after a tag keeps git describe's tail in brackets after
it, "OpenLocoland v0.2.14-beta.2 (32-gc0f81e9b)", and a build of build.py says "OpenLocoland dev".
The top line of the launcher's update part repeats it ("OpenLocoland version: ..."; a build's tail
that does not fit there gets the short "Version: ...", and in Russian, beside its wide button, the
version alone) with **Copy** at its end, which puts "OpenLocoland " and `LOCOFIX_VERSION` as it is
on the clipboard (the button reads "Copied" for two seconds; the log gets "launcher: the version
copied"). Locoland.exe and its file version (2.5.0.1, the original's) stay as they are.

**Updates.** "Sprawdź aktualizacje" / "Check for updates" in the launcher asks GitHub for the latest
release (LocoFix fix 33) and always answers in a box as well as on its line: a newer version as the
question "New version v0.2.13 is out (you have v0.2.12). Download and install it now?" with Yes /
Later (the buttons named in the pack's language by a hook, not Windows' Yes / No), anything else as
a plain message. Yes downloads its Setup.exe into the Downloads folder (size, SHA-256, the zone
mark) and starts it with `--target` this game's folder, and the game closes; Later leaves Download on
the line, which downloads and then asks "Version ... is downloaded. Install it now?" (Later there leaves
Run Setup, which asks first); a download the player asked for that fails says so in a box too. Three boxes under the button, each with a
one-sentence hint (a tooltip: what it does and what it does not), kept as soon as they are clicked:
"Sprawdzaj aktualizacje przy starcie" / "Check for updates at start" (`UpdateCheckAtStart`, on by
default) checks as the launcher opens, at most once a day, and asks the same question once per
version found (`UpdateAsked`, the tag asked about, written only once the box was shown and answered;
after that the line says it with Download; no connection gives no box, only a calm line). The rule
(changes.md 567, `update_flow.h`, `tools\test_update_flow.py`): nobody is left with only a passive line
for a newer version never asked about - an answer after the check's 5 s asks as one in time, one that
comes as the launcher closes (Play) shows and saves nothing, a day's check that found a version not asked
about is made again at the next start, and with the box off a newer version found earlier opens the
launcher on the line with Download; "Pobieraj aktualizacje automatycznie" / "Download updates
automatically" (`UpdateAutoDownload`, off by default: `AUTO_DOWNLOAD_DEFAULT` in `update_check.cpp`,
the one place) downloads a newer version found at start in the background instead and then asks
"Version v0.2.13 is downloaded. Install it now?"; "Także wersje testowe" / "Include pre-releases"
(off by default) takes the newest release pre-releases included and names one "(test version)"; a
build that is itself a test version takes the list whatever the box says and shows the box ticked and
greyed (changes.md 573: a beta hears of the next beta and of its stable release, `update_version.h`:
v0.2.12 < v0.2.13-beta.1 < v0.2.13); a stable build without the box gets stable releases only. The automatic download follows that box as the check does.
Nothing installs without a Yes, and the launcher never waits for the network: OK starts the game at
any time and stops a download. With no check under way the line names both versions, "You have
v0.2.14-beta.2. Latest: v0.2.14-beta.2 (checked today)." LocoFix.log gets a line for every step: the
settings, asked, the answer, downloaded, declined. A test against a stand-in release:
`LOCOFIX_UPDATE_TEST=<file.json>` (a saved or hand-written API answer with a higher `tag_name`, its
Setup a `file:///` address; changes.md item 33 has the steps) on a game built with a numbered
LocoFix (`build_locofix.build(dir, version=...)`, then `build.py --locofix`); in test mode the
settings live in the test key.

**Problem reports.** Beside it, "Folder gry" / "Game folder" (a player's idea on the project's Discord, 2026-11-30) opens the game's folder in Explorer, for one's maps, mods and music (`report.cpp`, `open_game_folder`). "Zgłoś problem" / "Report a problem" at the bottom left of the launcher writes
`OpenLocoland-report-<date>.zip` to the desktop - the logs of `logs\` (this start's and the previous
run's `LocoFix.log`, a crash's, `error.log`, Setup's `install.log`, the edition's line and, for a copy no
edition matches, its file list) and a summary of the version, the copy of the game, Windows, the
processor, the memory, the display adapters with their drivers, the drawing layer in use and the game's
own; no game file, no save, no map, and the user's folder written `<user>` everywhere (build.md "Logs").
A player who only needs to say which version they have presses **Copy** on the launcher's version line
and pastes it (see "The version a player reads" above).
It asks whether to open GitHub's page for a new issue, with the version, the edition, Windows' build and the
card already in its text, and opens the zip's folder with the zip selected; the player attaches the zip there. Nothing is sent by itself. After a crash the next start's launcher offers the same once.
The zip holds what a network match needs too (changes.md 355; lockstep-design.md "Which files differ"): the logs
of the last three matches (`mp.txt`, `mp-1.txt`, `mp-2.txt` - no chat line's text, every IPv4 address written
`<address>`), `mp-refusals.txt` (every refusal of files, in the menu or at the match, with the editions,
languages and both sides' lists of the files that differed - the last 48 KB, so the refusals before too, not
only the last run's), and `multiplayer.txt`, made at the report: the edition and the language, the build's own
list of the files a match compares (`logs\installed.tsv`, written by `build.py` and so Setup: each file's size and
SHA-256) against the files now - which are changed since and which missing -, every script of `maps\script` with
its hash and state, the mods in use with the hash of their files, and the maps of `maps\custom_maps\pvp.lst` with theirs.
`install.log` says what the install was made over ("Over an earlier install: v0.2.15-beta.1", or a new install).
After a refusal of files the MULTIPLAYER page has a row of its own, MAKE A PROBLEM REPORT (`LanReport`, extern
192), which makes the same zip as `OpenLocoland-mp-report-<date>.zip` and asks about GitHub's page, its text the
last refusal's detail and a request for both players' zips. No report holds a password, a join code, a key, an
address or a user's name.

**Developers** build the game from the repository instead. Requirements: the game installed
through Steam, Python 3, Visual Studio or Build Tools with the C++ tools (for LocoFix.dll); for
decompiling, Java 21 and Ghidra.

```bat
python -m venv .venv
.venv\Scripts\pip install -r tools\requirements.txt
.venv\Scripts\python tools\build.py
```

The game lands in `Locoland` next to the repository folder (`..\Locoland`; change with
`--target`; `--locofix <dll>` takes a prebuilt LocoFix.dll instead of compiling it and
`--captured <folder>` keeps the language captures elsewhere - both for the installer, see
"Release"; `--dev` adds the helpers `run_map.cmd` and `edit_map.cmd` of `game/`, which a build
without it and Setup leave out). Ghidra is looked for in `..\_tools\ghidra_*_PUBLIC` (or `--ghidra`). Run `Locoland.exe`. The
launcher picks the resolution, the mode (full screen unticked = window) and the language.
The choice is remembered. A map starts without the intro and the menu with
`Locoland.exe --test-map maps\l01\l01.map` in the game folder, in the editor with
`Locoland.exe --editor --test-map <map>` (the editor shortcut gives the template, which opens a
new empty map), or by a double-click on `run_map.cmd` / `edit_map.cmd` of a `--dev` build.

`build.py` copies only changed files and does not overwrite the high score tables, so it
can be run after every change in the repo. A file is left as it is when it has the same size and
date as its source, or the same content (Setup unpacks our files anew at every start, so their
dates are new each time); the patched and generated files (the patched scripts, `Locoland.exe`,
`objects.res`, the editor's images, the new maps) are made in memory or a temporary folder and
written only when they differ. An update with nothing new writes nothing but `logs\install.log`
and `OpenLocoland.json`. It also makes the folder `mods\textures\` (`OWN_TEXTURES`), where the
player puts pictures of their own for the editor's Paint tool (editor-ground.md "Paint the ground"),
with its note `_README.txt` (`OWN_README`, in the language `--language` names - Setup's game
language - from `[textures_readme]` of that pack's `language.ini`, else English; release.md
"Updating"); nothing else of a build ever goes into `mods\`, so no build, update or clean-up takes
anything else from it.

A list of ours that a player may add lines to by hand - `maps\custom_maps\pvp.lst` (`maps\pvp.lst` up to
v0.2.15-beta.4: an update reads the player's lines from the old place too, a map once, and `move_old_lists` removes the
old file once every map of it is in the new one - changes.md 665), the maps of a network match (a map of their
own: "<map> = <title>") - is merged, not copied (`PLAYER_LISTS`, `merge_player_list`; `build.py` `copy_list` when it
builds into a game folder, Setup in its work folder before it puts the files in, `installer.py` `commit` ->
`build.merge_player_lists`): ours as we ship it, a line of
ours with the title the player gave that map instead (a title no version of ours had), then every line of theirs whose
map is not among ours; their line ends and bytes stay. A file still byte for byte one of the versions we shipped
(their SHA-256 in `PLAYER_LISTS`; a change of the list adds its own, `tools/test_player_lists.py` checks it) is simply
replaced, so is one equal to ours, and a second update writes nothing. Before this an update overwrote the list and a
player's line was lost (changes.md 398). The other files a player might touch: `maps\custom_maps\custom.lst` (`maps\custom.lst` up to v0.2.15-beta.4, removed by an update) is LocoFix's (written
from the folders of `maps\`, never by a build), so is `editor_favourites.txt` (the editor palette's favourites,
changes.md 492; in `PLAYER_FILES`: an update never removes it, Uninstall keeps it with the player's files when asked
to and takes it with everything else otherwise), the high scores are never overwritten, the mods' folder and the
players' own maps and campaigns are never written.

`Locoland.cfg` (the original's settings file, which the game reads at its start: the first resolution, the start
dialog, `DebugMode`) is kept when the player changed it (`PLAYER_SETTINGS`, `merge_player_settings`, at the same
three places as the lists): a file still byte for byte a version we shipped is replaced by ours; a changed one stays
as it is - every line, value and comment, its line ends - and gets only what a version of ours brings new: a key
their section does not have, after that section's last line (a key they commented out with `;` counts as theirs
and stays out; one they deleted comes back with our value), and a section they do not have, at the end. A changed
default of ours never replaces their value. An install into an empty folder writes ours; an uninstall still takes
the file away as the game's own (`GENERATED_FILES`). Until changes.md 408 every update overwrote it.

`OpenLocoland.json`, the install's record, is Setup's and the player's: the game reads keys a player adds to it by
hand (`"wormholeServers"`, GUIDE.md). Setup writes it last in every run - an install, an update from the window,
`--silent` or `--auto` (the launcher's update), an install as it is - through `installer.py` `write_record`: Setup's
own keys (`RECORD_KEYS`: `version`, `steam`, `skip_verify`, `captured`, `shortcuts`, `files`, `edition`,
`edition_code`; no released version wrote a key that is not among them) take this run's values, and every other
key of the record already there follows them with its value as it was, in the player's order. Written as before
(`write_json_safely`: a temporary file and a rename, `json.dump` with an indent of 2, ASCII with `\u` escapes, so
the game reads either the old file or the whole new one); a second update with nothing new writes the same bytes.
The record is read as LocoFix's reader (`mod_json.h`) reads it (`read_record`, also for `read_manifest`): a byte order
mark, UTF-16 and the system's ANSI code page (what Notepad may save), `//` and `/* */` comments and a comma before
`}` or `]`, a key written twice (the first, as the game takes it). When the file had to be read so (all but the byte
order mark), or cannot be read at all (not JSON, not an object, held by another program), a copy of it as it was
goes beside it as `OpenLocoland.json.old` (`.old2`, `.old3` when there is one), install.log says so, and an
unreadable record is written anew; the update never stops on it. An empty file is written anew. Uninstall takes the
record away with everything else, also when it keeps the player's files (`GENERATED_FILES`), as before; a copy set
aside is the player's and stays then. `tools/test_record_keys.py` tests it. Until changes.md 670 every update wrote
the record anew and the player's keys were lost.

The Steam copy has to be the original. `build.py` (and so Setup) stops when `Steam.exe` is not
the exe of 2003-10-07 that LocoFix is made for (its SHA-256 in `build.py`; the same exe for every
language) and asks to restore it in Steam (Properties > Installed Files > Verify integrity of
game files; Setup says it in its own languages). The files our patches change (the targets of
`game/**/*.patch` and of the script patches of `lang/<code>/`) are checked before anything is
built: a file with the SHA-256 in `build.py` (`ORIGINAL_SHA256`: these files are byte for byte the
same in the English, German, Hungarian, Polish and Portuguese depots) takes the patches as it is; any other is
fine as long as every patch that targets it can be placed, and the log says so once ("maps\logo.lgc:
not the known Steam file, our changes still apply"). `patch_text.apply_patch` places each
change (hunk) by its lines, byte for byte - at its line number, else where they occur exactly
once in the file - and our patches avoid lines a depot changes.

One set of scripts for every edition. The Russian depot ships six scripts of an older build of the
game (`BUGS.md`, "Running on current Windows"): `maps\script\constants.lgc` and `menutact.lgc`,
`maps\l05\l05.lgc`, `maps\l07\l07.lgc`, `maps\menu.lgc` and `maps\logo.lgc`. A network match
compares the scripts (lockstep-design.md section 3), so two clean copies, one of the Russian depot,
refused each other. `build.py` (and so Setup, a first install or an update) makes each of them the
file every other edition has before anything of ours is placed: `game/editions/<edition>/<file>.patch`
turns the edition's file - only that one, by its SHA-256 in `tools/editions/<edition>.tsv` - into
`en-steam`'s, and the result must have that edition's SHA-256 (`build.common_file`; the log says it
once: "maps\script\constants.lgc: the ru-steam edition's own version, made the one of every other
edition"). Our patches then meet one original, and the language packs' copies of the scripts
(`lang\<code>\maps\script\`) are made from it too, so switching the language in the launcher
changes nothing a match compares. An update replaces the files a copy had from an earlier build
(they differ). `tools/test_edition_files.py` fails when an edition built with our changes has a file
a match compares (the exe, `objects.res`, `*.lgc`, `*.map`, `*.vid`; not the language files) other
than `en-steam`'s without such a fix; `--depots` applies each fix to its depot's file, `--built <game>
<game>` compares two built games, `lang\` too. The Russian player's single-player missions change
with it (changes.md 354). An edition's file can be kept as its own on purpose: its line in
`game/editions/<edition>/kept.txt` ("<path>  <why>") in place of its fix; the test then says it as a deliberate
exception (and fails for one that has a fix too or no longer differs). The Russian `l05.lgc` and `l07.lgc` are ready
for that (the file's two commented lines): a match on mission 5 or 7 itself would then refuse the other editions,
since a map's own script is compared; CLIFFWOOD, made from mission 5, has its own script and includes nothing of
`maps\l05\` (checked: the same in both builds). When a change cannot be
placed (its lines are not there, or twice), `build.py` and Setup stop and name the file and the
change (`build.modified_steam_files`, the one decision for both; Setup's `modified_files` text
asks to verify the game files in Steam). Setup's "Skip verification of the game files - install as it is" box (`--skip-verify`
of `build.py` and Setup) goes on instead: such a file is left as the player's, and the log and the
window say which of our features it carries will be missing (`build.FEATURES`; Setup's
`feature_*` texts). A `Steam.exe` of another version (the Italian CD's, wrapped by a copy
protection, or the English beta/demo's) is installed as it is (`build.build_as_is`): our exe
patches and LocoFix fit only the Steam exe (LocoFix, loaded by a patched exe only, also checks the
exe's build date and image size and does nothing on another), and everything else of ours needs
LocoFix - the patched scripts call its externs 200-206 (the custom maps page, the editor's entry:
on the beta they filled `error.log` with thousands of "Unknown extern" and "couldn't open
maps\custom.lst" lines) or include its option files (`cheats.lgc`), the added VIDs of
`game/objects.override` and their pictures are drawn by it, the new maps of `game/maps.new` are
reached only through its custom maps page or `--test-map`, the packs of `lang\` are read only
through it (`language.cpp`), and the editor's help pages, data and shortcut are its editor's. So
such a game gets the copy's own files unchanged - its intros (`video\`), its own language at the
root (not the English capture), its `objects.res` and `vid\110.vid` without our data fixes, the
scripts and maps as they are - with `Steam.exe` as `Locoland.exe` (and no drawing layer: the player puts one beside it; the dgVoodoo2 an older install put there stays),
`Locoland.cfg`, the two licence texts (below, "Repository layout") and `logs\`; nothing is captured, Setup writes none of LocoFix's settings (the
options, the game's language) and makes only the game's shortcut. The log says it once
("Steam.exe is not the Steam version of 2003-10-07: installed as it is - no fixes, launcher
options, editor, custom maps page", and what was left out; `build.AS_IS`), and Setup's window
ends with the same line in its language (`as_is`). So a player with the game's files can always
install. An old way to turn on the developer keys was
to edit `maps\script\constants.lgc` in the Steam folder, and the patch then stopped Setup with a
Python error: a `#define KEYS_ENABLE` line there is left out by itself - the launcher's Cheats
option does that job now. Of the Steam folder's root only the game's own
files and folders are used (`Steam.exe`, `objects.res`, `strings.ini`, `steam.cfg`, `cursores`,
`fonts`, `maps`, `music`, `vid`, `video`, `wav`): anything a player added there - another
DirectDraw wrapper (dgVoodoo2, DDrawCompat, cnc-ddraw), DxWnd, their settings - is ignored and
listed in the log, and such a file that an older build copied into the game folder is removed
(the same name and size, unless the build writes a file of that name itself).

**Languages.** Every language is a separate Steam depot with the whole game (about 180 MB
to download each). Steam ships six of them: English, German, Hungarian, Polish, Portuguese
and Russian. Steam installs one; the others can be downloaded next to it, without
touching the installed game, once - open the Steam console (`steam://open/console` in the
browser or Win+R) and enter the ones you want:

```
download_depot 352130 352131    English
download_depot 352130 352132    German
download_depot 352130 352133    Hungarian
download_depot 352130 352134    Polish
download_depot 352130 352135    Portuguese
download_depot 352130 352136    Russian
```

(The Steam name of each depot is `Locoland ENG/GER/HUN/POL/POR/RUS`. 352135 Portuguese -
Portugal is a copy of 352131 English, every file byte for byte (`tools\editions.py diff en-steam
pt-steam`, 2026-11-06); so there is no `lang/pt`.) Steam
puts them in `steamapps\content\app_352130\depot_<id>\`. The installed game's language is told
from its own `strings.ini` (the SHA-256 of each depot's, `languages.STEAM_STRINGS`; the Polish CD
1.02 has the Polish depot's files), else from Steam's `appmanifest_352130.acf` of its library
(`languages.steam_language`) - so a copy outside a Steam library is known too. `build.py` captures the language
files of the installed game and of every downloaded depot into `captured/<code>/` (outside
git) and assembles the packs that have a capture (a fan translation such as Czech: its base's,
else any captured language - "Czech" below); the others are skipped with the command to
download them. The Czech edition of the game sold on CD ("Steamland") is captured the same way
when its files are at hand - the Steam folder itself when it is the edition, or a folder named
`Steamland` in or next to it ("The Czech edition" below). The depot folders can be deleted after the build; keep `captured/`. A
checkout without `captured/` (a new worktree) uses the installer's captures in
`%LOCALAPPDATA%\OpenLocoland\captured` when there are any (`languages.CAPTURED`); `--captured`
of `build.py` and `check_lang.py` names another folder.
`python tools\languages.py capture [<code>] [--force]` captures the installed language by
hand (`--force` replaces an existing capture, e.g. after a Steam update; `--steam <folder>`
another folder, e.g. the Czech edition's).

For working on the engine, generate the local reverse-engineering output (not in git):
`.venv\Scripts\python tools\unpack.py` (`re/exe`, `re/data`) and
`.venv\Scripts\python tools\decompile.py` (`re/c`, needs Ghidra).

## Repository layout

| Folder | Contents |
|---|---|
| `game/` | Our files for the game folder (`Locoland.cfg`) and changes to original files as `<file>.patch` (`maps/logo.lgc.patch`, `maps/menu.lgc.patch`) - same structure as the game folder; `maps/script/cheats.lgc`, `unlock.lgc` and their `_on` variants are the launcher's options (LocoFix fix 30); `update.txt` is the launcher's notice when the update check cannot reach GitHub (fix 33). `objects.override/` would hold changed values of `objects.res` (see "Editing objects.res"), `maps.override/<map>/` changed objects of a map (`l11`: a rail of mission 11, `BUGS.md` F21) and `maps.new/<map>/` whole new maps (see "Editing maps and images"); `maps.new/template` (the empty template), the try-out map `maps.new/SANDBOX`, the match maps `PERMAFROST` and `CLIFFWOOD` (their folders in capitals) and a campaign at the moment (POLIGON's files are the tests' map `rigtest` in `tools/test_maps/` since changes.md 666, installed by `build.py --dev` only), and `run_map.cmd` - a double-click at the game starts the sample map, `run_map <map>` any map; `edit_map.cmd` the same in editor mode (see "Editor mode"); these two are developer helpers, copied only by `build.py --dev`. |
| `examples/` | Examples for modders, not installed by Setup: `mods/mortar-test/`, a mod with a mortar gun and a mortar car of its own, and in its `model/` how the car gun's picture was made in Blender (see [mods.md](mods.md)); copied into a game's `mods\` folder to try it, and used by `tools/test_mods.py`. |
| `docs/` | The player's guide for the release, in Polish and English only (the German, Hungarian and Russian players get the English one): `PRZEWODNIK.md` (Polish) and `GUIDE.md` (English) - installing, what is new in the game, the custom maps page, the map editor with a tutorial and its keys - and a few screenshots of the game in `docs/img/`; `MODDING.md`, "Your first mod", a walk-through for players who make mods (English; the reference is `docs/dev/mods.md`), beside `MODDING-constants.md` and the JSON schemas in `schema/`; `TRANSLATING.md`; `MULTIPLAYER-SERVER.md`; `README.md`, the index. Version 0.2.9; keep the guides in step with the in-game help pages (`maps/editor_help/edithelp*.txt`) and "Editor mode" below. |
| `lang/<code>/` | Our translation work for each language pack (`cs`, `de`, `en`, `hu`, `pl`, `ru`): `language.ini` (the launcher's name and labels, `codepage`, `base` for a translation Steam does not ship) and in `game/` the texts by kind, each assembled into its place in `<game>\lang\<code>\` (`languages.pack_path`): `game/strings.override.ini` -> `strings.ini` (changes to the captured file), `game/briefings/<map>/` -> `maps\<map>\` (the missions', POLIGON's and the template's texts), `game/menus/menu*.txt` -> `maps\` (the menu's pages), `game/editor/edithelp*.txt` -> `maps\` (the editor's help pages), `game/scripts/*.lgc.patch` -> `maps\script\` and `game/scripts/shiftb.txt.patch` -> `maps\` (the developer mode); and in `fonts/` a pack's own letters, `<font>.png` pasted into the captured `fonts\<font>*.bmp` (`tools/font_cells.py`, Czech - see "Languages"). A pack ships only what it changes; the rest comes from its capture. `lang/_template/` is the starting point of a new translation (a placeholder for every file and `README.md` notes per folder) and not a pack: `languages.packs()` leaves out folders starting with `_`, and no `README.md` is shipped. Each pack's texts are in its code page (CP1250/1251/1252); format details in `docs/TRANSLATING.md` and `tools/patch_text.py`. |
| `docs/dev/` | This developer documentation, one file per area; `DEVELOPERS.md` is its index. |
| `.github/workflows/ci.yml` | CI on every push and pull request: builds `LocoFix.dll` (MSVC x86) and runs the tests that need no copy of the game. |
| `external/dgVoodoo2/` | dgVoodoo2 2.87.5 (`DDraw.dll`, `D3DImm.dll`, unmodified; credit in `NOTICE.md`) and the `dgVoodoo.conf` the game was shipped with up to v0.2.14: the developers' only - `build.py --dev` puts them into `draw\dgVoodoo\` for the test rig's comparisons; Setup carries none of it (engine.md "The gateway of the drawing layers"). |
| `LICENSE` | Our licence, the GNU GPLv3 (our work only). `build.py` (and so Setup) puts it into the root of every game folder as `OpenLocoland-LICENSE.txt` (`build.NOTICES`: the text as it is, one copy in the repository; release.md "The package's shape"); dgVoodoo2's `NOTICE.md` goes only with a `--dev` build's `draw\dgVoodoo\`, as `dgVoodoo2-NOTICE.txt`. |
| `src/LocoFix/` | Game fixes in C++ - a library loaded by the exe before WinMain. |
| `tools/` | Game assembly, language capture, text/exe/data patches, LocoFix build, decompilation, data unpacking, editing of objects.res, maps and images, tests; the installer (`installer.py`) and the release (`release.py`, and `editions.py`, the editions every release is checked on - see "Release"); the translator's kit (`translate_kit.py`: a pack's texts exported as UTF-8 files with the English beside them for a volunteer without git, and imported back checked and committed with the translator as the author - `docs/TRANSLATING.md` "For translators without git"). |
| `re/symbols.csv` | Names and descriptions of functions and variables in the exe - everything we learn about the code goes here. |
| `re/types.txt` | Struct types (fields at their offsets), vtables, types of globals and function prototypes. |

Local only (in `.gitignore`), made from the player's own copy:

| Folder | Contents |
|---|---|
| `captured/<code>/` | Original language files captured from Steam, one folder per language (`languages.py`). |
| `editions/<code>/` | The files of the game's editions for `tools/editions.py` (en-steam whole, the others what differs from it; their manifests, in git, are `tools/editions/<code>.tsv`; see "Release"). |
| `re/c/` | C code from Ghidra (`decompile.py`, with names from `symbols.csv` and types from `types.txt`; `types.h` lists the structs). |
| `re/exe/`, `re/data/` | Imports, strings, dialogs of the exe; objects and weapons from `objects.res` (`unpack.py`). |
| `build/` | Ghidra project, LocoFix build, test results, previews. |
