<!--
README PROPOSAL for v0.2.14 (draft, 2026-12-03). Markers: <!- - NEW - -> a section that is new,
<!- - CHANGED - -> a section rewritten or moved, no marker = kept as it was. Remove all comments before publishing.

CLAIMS I WAS NOT SURE OF (check before publishing):
1. The main picture: docs/img/widescreen.jpg gets the content of shot 13a, 13b or 13c (his choice); the alt text
   below does not name a resolution because I do not know the shot's size. Add "at 1920 x 1080" if it is.
2. "up to 4K" (kept from the current README) and "60 frames a second" as the default limit (GUIDE: "60 at first").
3. The example mods asset name for the full release: OpenLocoland-v0.2.14-example-mods.zip (betas used
   OpenLocoland-v0.2.14-beta.N-example-mods.zip). Change the link if the asset is named otherwise or not uploaded.
4. "The help inside the editor has 35 pages" was dropped: the help was rewritten in beta 2 and I did not count the
   pages again. Now it says only "help inside the editor, with a search".
5. Mods: "switched on and off in the launcher" = one box for all mods (GUIDE), not one by one. Worded that way.
6. The Factory download link (v0.2.12 asset TheFactory-1.4.zip) is kept, moved under "Custom maps"; I did not
   check that the map still loads in v0.2.14 (it should: v0.2.10 or newer).
7. "OpenLocoland is not listed in Windows Apps" is still true (GUIDE section 1) - so Uninstall is only through Setup.
8. The Ko-fi "Support" section is KEPT as it was (put back by the control session; it was (the brief: no line about supporting the project with money). His own
   section of v0.2.11 - he decides (open-questions.md).
9. The Discord link to the general Locoland server (NG5DnHFvYM) is KEPT as it was (put back; it was removed with the old Thanks line for that server; only the
   project's place stays. His decision (open-questions.md).
10. The Thanks section is the exact output of `tools\thanks.py --readme` (from lang\thanks.txt); the Steam profile
    link of JohnVitoScaletta that the old README had is therefore gone.
11. Nothing from docs/dev/changes.md 141-144 (citadel gates on any map, the cursor fix, mod sizes from the picture,
    licence files in the install) is in here: not released yet. If they ship, the "Mods" bullet can add "sizes
    measured from the picture" and "Licence" can name OpenLocoland-LICENSE.txt in the game folder.
12. Pictures: the new docs/img/ files do not exist yet; the mapping shot -> file is at the end of this comment.
13. Alternative Story (claude/campaign, being built, not released): the bullet under "What is in it", the Known
    limits line and owczar's Thanks line depend on it landing. "It starts from the OpenLocoland page of the menu"
    is my guess of where it shows; check on the finished branch. The Thanks line must equal lang\thanks.txt after
    the other agent adds it (rerun tools\thanks.py --readme and paste its output).

PICTURES TO ADD (shot in notes\wydania\v0.2.14-materials\shots\ -> docs/img/):
  13a / 13b / 13c (one, his pick)  -> docs/img/widescreen.jpg   (CONTENT REPLACED, name kept)
  01-menu-second-column            -> docs/img/menu-column-en.jpg
  02-menu-mods-page                -> docs/img/menu-mods-en.jpg
  03-launcher                      -> docs/img/launcher-en.jpg   (new name: launcher-update-en.jpg stays for GUIDE)
  04-editor-select-mirror          -> docs/img/editor-mirror-en.jpg
  05-editor-track                  -> docs/img/editor-track-en.jpg
  06-editor-paint-mod-texture      -> docs/img/editor-mod-texture-en.jpg
  07-editor-palette-mod            -> docs/img/editor-palette-mod-en.jpg
  08-editor-transport              -> docs/img/editor-transport-en.jpg
  09-editor-shadows-baked          -> docs/img/editor-baked-shadows-en.jpg
  11-play-mortar-car               -> docs/img/mod-mortar-car.jpg
  12-play-gear-platform            -> docs/img/mod-gear-platform.jpg
  Not used in the README (for the guides, ModDB, Steam): 10-editor-level-ground, 14-play-shadow-fix,
  15-editor-custom-map-list, the two 13s not picked.
  Existing pictures the README still uses: openlocoland_logo.png, thefactory-play-en.jpg, help-contents-en.jpg.
  Existing pictures the README no longer shows (they stay in docs/img for the guides): battle.jpg, custom-maps-en.jpg,
  thefactory-city-en.jpg, editor-factory-en.jpg, arrivals-en.jpg, train-panel-en.jpg, area-watch-en.jpg,
  launcher-update-en.jpg.
-->

![OpenLocoland logo](docs/img/openlocoland_logo.png)

<!-- CHANGED: the main picture's content (shot 13a/b/c), same file name -->
![A battle of armed trains on the custom map Shen-Ka-Doo, at 1920 x 1080](docs/img/widescreen.jpg)

*A staged battle on the custom map Shen-Ka-Doo, made by owczar in the map editor.*

<!-- CHANGED: the opening description (project-description-2026-12-03.md, point 2) -->
**Locoland** (Gromada, 2003) is a little-known strategy game about armed trains: you lay track,
send out locomotives with cannons and rocket launchers, and drive the invaders out of a land of
living trains. **OpenLocoland** is an open, maintained version of it for today's Windows: it runs in a
window or on full screen in any resolution, plays well on a wide screen and fixes some of the old
crashes and bugs. It has a **map editor inside the game** (work in progress), so you can make your own
missions and share them, and the first steps of **mod support**: your own units, pictures and sounds
in a folder.

It is an unofficial fan project, not affiliated with the rights holders of Locoland. It does not
contain the game: you need your own copy of
[Locoland from Steam](https://store.steampowered.com/app/352130/Locoland/), and OpenLocoland is put
together from it on your computer. Your Steam game stays untouched.

<!-- NEW: what you need, in short -->
## What you need

- Windows 10 or 11.
- Locoland from Steam, in any of its languages (the Polish and the Czech CD editions work too, see
  [Which copies of the game work](#which-copies-of-the-game-work)).
- Linux is not supported (see [Known limits](#known-limits)).

<!-- CHANGED: moved up and shortened; the long parts (copies, privacy) further down -->
## Installing

1. Install Locoland through Steam (any language).
2. Download `Setup.exe` from [Releases](https://github.com/Dysprohol/OpenLocoland/releases) and run
   it (Windows may warn about an unknown publisher: "More info" > "Run anyway"). It finds the
   Steam game and installs OpenLocoland into a folder of its own; you choose the language and the
   two extras there.
3. Start **Locoland** or **Locoland - map editor** from the desktop or the Start menu.

Running a newer `Setup.exe` updates the game and keeps your maps, scores and progress; **Check for
updates** in the launcher finds a newer release and asks before it downloads and installs it. Setup's
**Uninstall** removes the game folder and the shortcuts; the Steam game stays.

<!-- CHANGED: regrouped (game fixes, wide screen, editor, mods, custom maps, launcher, languages); new things of v0.2.14 added -->
## What is in it

- **Some of the game's bugs fixed.** Some of the original's crashes, missing sounds, a car the factory
  could never build, wagons that coupled the wrong way round at a buffer stop, units that lost their
  army's colour, and shadows that lit up what stood in them. The bugs still open are listed in
  [BUGS.md](BUGS.md).
- **Wide screen and today's screens.** The game runs in a window or on full screen in any resolution
  up to 4K, shows more of the map on a wide screen and keeps a steady frame rate (60 at first). The mouse
  wheel zooms the map in and out, and on a big screen the bar, the minimap and the editor can be drawn
  twice or three times as big. Overlapping shadows can stay as in the original or become one even shade
  (the game's settings page).
- **A second column in the main menu**, in the game's own look: the OpenLocoland page with the custom
  maps, the map editor, the mods page, and a place kept for multiplayer, which is not built yet. The
  Credits end with OpenLocoland's thanks.
- **A map editor inside the game (work in progress).** Make your own missions and play them at once:
  lay track and bridges, shape and paint the ground, put up buildings with their guns, give trains
  their orders, send in new trains during the mission, plan what the enemy's factory builds and decide
  who fights whom. Select several objects at once, copy them (trains with the rails under them), mirror
  them, and copy between two editors. Mission settings has rising water, the player's side, a car to
  bring as a way to win, and more. Shadows can be baked into the ground, and the help inside the editor
  can be searched.
- **Mods, first steps.** A folder in `mods` can change the game's values or add objects, cars, guns
  and weapons of its own, with its own pictures, icons, sounds, names and ground textures for the
  editor. The tables can use the names RESTool shows instead of numbers, or RESTool's own text files.
  Mods never claim fixed numbers, so a map made with a mod opens on another computer, and a map can
  carry the mods it uses. Mods are switched on and off in the launcher. Start with
  [Your first mod](docs/MODDING.md); two example mods are on the
  [release page](https://github.com/Dysprohol/OpenLocoland/releases/latest) (Setup does not install them).
- **Custom maps.** The OpenLocoland page of the menu holds **POLIGON**, a ready mission to try, and
  every map you make or get from a friend. A map goes to a friend as one file and turns up on their
  custom maps page.
  **[Download a map - The Factory (8 MB)](https://github.com/Dysprohol/OpenLocoland/releases/download/v0.2.12/TheFactory-1.4.zip)**
  and add it in the editor with Menu > IMPORT MAP.
<!-- IF IN THE RELEASE: Alternative Story (claude/campaign, not finished) - keep this bullet only if it ships -->
- **A first custom campaign, Alternative Story**, with one mission so far: **Shen-Ka-Doo** by owczar
  (the map's author agreed that the project uses it). It starts from the OpenLocoland page of the menu.
<!-- END IF -->
- **Languages with their gaps filled.** English, German, Hungarian, Polish and Russian get their
  missing texts, and Czech is there too: a fan translation (unofficial) that works on any Steam
  language. Volunteers can translate the game into their own language without git (see
  [TRANSLATING.md](docs/TRANSLATING.md)).
- **A launcher** that shows the version you have, checks for updates and asks before it installs one,
  lets you pick the graphics (Automatic, DirectX 11, DirectX 12), and packs the logs for a problem
  report.
- **An OpenLocoland logo at the start** in place of the original intro movies; any key or a click
  skips it.
- **Two extras, off by default**: the developers' cheat keys and all missions open from the start
  (your real progress is not touched).

<!-- CHANGED: new pictures from v0.2.14 (see the mapping at the top) -->
## Pictures

| | |
|---|---|
| ![The main menu with OpenLocoland's second column of buttons](docs/img/menu-column-en.jpg) | ![The MODS page of the main menu with the mods in use](docs/img/menu-mods-en.jpg) |
| The main menu's second column: custom maps, the editor, mods | The mods page: what the game found and what is in use |
| ![The map editor with several objects selected and mirrored](docs/img/editor-mirror-en.jpg) | ![The map editor's Track tool laying a line of rails](docs/img/editor-track-en.jpg) |
| Several objects at once, mirrored with their track | The Track tool |
| ![The editor's palette showing an object from a mod](docs/img/editor-palette-mod-en.jpg) | ![The editor's Paint tool with a ground texture from a mod](docs/img/editor-mod-texture-en.jpg) |
| A mod's object in the editor's palette | A mod's own ground texture in the Paint tool |
| ![Mission settings in the editor, the page for a car to bring](docs/img/editor-transport-en.jpg) | ![Ground with shadows baked into it in the editor](docs/img/editor-baked-shadows-en.jpg) |
| Mission settings: win by bringing a car to a place | Shadows baked into the ground |
| ![A mortar car from the example mod firing in a mission](docs/img/mod-mortar-car.jpg) | ![A platform car carrying the golden gear, from the example mod](docs/img/mod-gear-platform.jpg) |
| The example mod's mortar car | The example mod's platform with the golden gear |
| ![The Factory, a map made in the editor, in play](docs/img/thefactory-play-en.jpg) | ![The launcher with its settings and the update check](docs/img/launcher-en.jpg) |
| The Factory, a map made in the editor (Dysprohol) | The launcher |

## Trailer

[![The OpenLocoland trailer on YouTube](https://img.youtube.com/vi/04BeRSnfL6o/hqdefault.jpg)](https://www.youtube.com/watch?v=04BeRSnfL6o)

The [trailer](https://www.youtube.com/watch?v=04BeRSnfL6o) and more videos of the project are on the
[OpenLocoland YouTube channel](https://www.youtube.com/@OpenLocoOffical).

<!-- NEW: the guides in one place -->
## Guides

- [GUIDE.md](docs/GUIDE.md) (English) and [PRZEWODNIK.md](docs/PRZEWODNIK.md) (Polish) - the player's
  guide: installing, what is new in the game, custom maps, the editor with a step-by-step first mission.
- [Your first mod](docs/MODDING.md) - a walk-through for making a mod, and
  [MODDING-constants.md](docs/MODDING-constants.md), the names a mod's tables can use.
- [TRANSLATING.md](docs/TRANSLATING.md) - translating the game into your language.
- [MAP_RULES.md](MAP_RULES.md) - what a map needs to work.
- [BUGS.md](BUGS.md) - the bugs of the original game, fixed and open.

## Which copies of the game work

The Steam version in every language it comes in (English, German, Hungarian, Polish, Portuguese,
Russian), and the CD editions built from the same program (the Polish and the Czech ones). A CD
edition with another program file - the Italian one, the English beta/demo - can be installed "as it
is" (a box in Setup): the game runs as the original with its intros, without our fixes, the launcher's
options or the editor.

## Privacy

The update check in the launcher is the only part of OpenLocoland that goes online. It asks GitHub
(`api.github.com`) for the latest release when you press **Check for updates**, and on its own when
the launcher opens, at most once a day; with **Include pre-releases** ticked it asks for the list of
releases instead, sending the same. If it got no answer, it tries again the next time. The request
carries the version you have and nothing about you; GitHub sees your IP address, as any website does.
Untick **Check for updates at start** to turn the automatic check off. A new `Setup.exe` is downloaded
only when you say yes (or, if you ticked **Download updates automatically**, it is downloaded and then
waits for your yes before it installs). Setup itself does not go online; its GitHub link only opens
your browser when you click it.

<!-- NEW: known limits in one place -->
## Known limits

- The map editor is work in progress, and mod support is in its first steps: expect changes.
- **Linux** is not supported. A first try under Wine on a Linux PC started the game and the editor
  (drawn by Wine's own DirectDraw, without a graphics card in that test, so slowly).
- The CD editions with another program file (Italian, the English beta/demo) install only as they are,
  without OpenLocoland's changes.
<!-- If Alternative Story is NOT in the release, write: "Multiplayer and custom campaigns are places in the menu only; nothing is behind them yet." -->
- Multiplayer is a place in the menu only; nothing is behind it yet.
- The German, Hungarian, Czech and Russian texts of the newest things are short translations nobody has
  checked yet.
- OpenLocoland is not listed in Windows "Apps"; uninstall it with Setup.

<!-- CHANGED: was the "Report a problem" paragraph under Installing -->
## Reporting a problem

Bugs and ideas are welcome in [Issues](https://github.com/Dysprohol/OpenLocoland/issues) and on
[Discord](#discord). **Report a problem** in the launcher packs what a bug report needs into a zip on
your desktop: OpenLocoland's version, which copy of the game you have, Windows' version, the
processor, the memory, the graphics card with its driver, the game's and dgVoodoo2's settings, and
what went wrong while the game ran. It never holds your name or anything else about you: the path of
your user folder is written as `<user>`, and no save, map or other file of yours goes in. Nothing is
sent anywhere by itself - you attach the zip to an issue on GitHub yourself (the launcher asks before
it opens that page in your browser). A map that shows the problem helps a lot.

## How it was made

Nobody has the source code of Locoland, so the work started with the program itself. The 2003
`Locoland.exe` was taken apart with the [Ghidra](https://ghidra-sre.org/) decompiler, and step by
step the engine's functions got names and descriptions: how the trains drive,
how a map is stored, how the mission scripts run. The fixes are written in C++ in `LocoFix.dll`,
which the original program loads at start, so the game stays itself and keeps working at every
step. Graphics go through [dgVoodoo2](http://dege.freeweb.hu/dgVoodoo2/), which turns the old
DirectX 7 into something today's Windows draw properly.

Along the way the authors' own map editor turned up inside the engine - the mode they made the
campaign with, switched off in the game they sold. OpenLocoland switches it back on and builds the
rest around it: the bar, the tools and the help in the look of the game.

<!-- CHANGED: brought in line with the roadmap of 2026-12-02; things that now exist taken out -->
## Plans

Plans, not promises; the order can change.

- **Drawing on the graphics card.** Moving the game's drawing onto the graphics card step by step,
  with the same look, for smoother big views and dense maps.
- **Multiplayer.** The engine already lists network functions for its mission scripts, but the
  authors never wrote them. The goal is to play with or against a friend.
- **New missions.** Our own missions and custom campaigns of maps made in the editor, next to the
  original twenty.
- **Mods grown up.** More that a mod can change, then a tool for making mods.
- **The other editions.** The fixes and the editor for the copies with another program file (the
  Italian CD, the English beta/demo), which now install as they are.
- **More fixes and polish.** The bugs still open in [BUGS.md](BUGS.md) and whatever players report.
- **The engine in readable code.** The understood parts of the engine rewritten in C++ one by one,
  so the game can grow past the limits of the original program.

## For developers

- [DEVELOPERS.md](DEVELOPERS.md) - building from the repository, the layout, everything known
  about the engine and its data, the fixes, the editor, the mods, the release.
- [BUGS.md](BUGS.md) - the bugs of the original game, fixed and open.
- [MAP_RULES.md](MAP_RULES.md) - what a map needs to work.

Nothing of the game is in this repository: game files are taken from the player's own Steam copy
when the game is put together, and our changes to them are kept as patches.

## Contributing

Bug reports, maps that show a problem and ideas are welcome in Issues, translations as described in
[TRANSLATING.md](docs/TRANSLATING.md). Bigger changes are agreed with the maintainer before the work
starts, and tools built around the game stay in their authors' own repositories - see
[CONTRIBUTING.md](CONTRIBUTING.md).

<!-- CHANGED: only the project's place; the general Locoland server's line is gone, as is its old Thanks line -->
## Discord
- https://discord.gg/meYzd2gTgf - OpenLocoland's official place: its section on the CSG server -
  releases, bug reports, suggestions and custom maps.
- https://discord.gg/NG5DnHFvYM - a server about the game Locoland in general, made by spacenerdy.

<!-- CHANGED: the output of tools\thanks.py --readme (lang\thanks.txt), the same as the game's thanks pages -->
## Thanks

I, Dysprohol, the author of OpenLocoland, would like to thank everyone who helped along the way: with translations, pictures, maps, bug reports, ideas and a kind word. This project would not be the same without you. And of course I thank each of the game's original developers for creating it.

- **Danetry** - the Czech translation of OpenLocoland
- **JohnVitoScaletta** - the Czech fan translation of the game
- **just_Martin** - the logo, the trailer and the official YouTube channel
<!-- owczar's line: only with Alternative Story in the release, and as lang\thanks.txt has it then (rerun tools\thanks.py --readme) -->
- **owczar** - the map Shen-Ka-Doo, the first mission of Alternative Story
- Everyone who reported bugs and sent ideas on GitHub and Discord

## Credits

* **Locoland** was originally developed by Gromada and published by ESDigital Games.
* **dgVoodoo2** was created by Dege.

## ☕ Support

If you find this project useful and would like to support the time I dedicate to developing and maintaining it, you can buy me a coffee!

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/Dysprohol)

## License

OpenLocoland is an open-source project licensed under the **GNU GPLv3 License** (see [LICENSE](LICENSE)).
The licence covers our own work in this repository. Copyright © 2026 Dysprohol and OpenLocoland contributors.

*Disclaimer: This is an independent, non-commercial fan project. It is strictly not affiliated with, endorsed by, or connected to Gromada or ESDigital Games. Locoland and all related assets are the property of their respective rights holders.*

*dgVoodoo2 is subject to its own license terms. See [`external/dgVoodoo2/NOTICE.md`](external/dgVoodoo2/NOTICE.md) for details.*
