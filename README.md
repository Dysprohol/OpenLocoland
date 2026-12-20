![OpenLocoland logo](docs/img/openlocoland_logo.png)

<p align="center">
  <a href="https://github.com/Dysprohol/OpenLocoland/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/Dysprohol/OpenLocoland?label=release"></a>
  <a href="https://github.com/Dysprohol/OpenLocoland/releases"><img alt="Latest test version" src="https://img.shields.io/github/v/release/Dysprohol/OpenLocoland?include_prereleases&label=test%20version&color=orange"></a>
  <a href="https://github.com/Dysprohol/OpenLocoland/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/Dysprohol/OpenLocoland/total?label=downloads"></a>
  <a href="LICENSE"><img alt="License: GPL-3.0" src="https://img.shields.io/github/license/Dysprohol/OpenLocoland?label=license"></a>
  <a href="https://discord.gg/meYzd2gTgf"><img alt="Discord" src="https://img.shields.io/badge/Discord-join-5865F2?logo=discord&logoColor=white"></a>
  <a href="https://ko-fi.com/Dysprohol"><img alt="Ko-fi" src="https://img.shields.io/badge/Ko--fi-support-ff5e5b?logo=ko-fi&logoColor=white"></a>
</p>

> **Test version:** [v0.2.15-beta.3](https://github.com/Dysprohol/OpenLocoland/releases/tag/v0.2.15-beta.3), with multiplayer
> over the internet with a join code, scripts of maps and mods closed off from your computer and a lot of map editor work,
> is out for testing. It is a pre-release: expect problems, and please tell us what you find. The stable version is
> [v0.2.14](https://github.com/Dysprohol/OpenLocoland/releases/latest).

![A battle of armed trains on the custom map Shen-Ka-Doo, at 1920 x 1080](docs/img/widescreen.jpg)

*A staged battle on the custom map Shen-Ka-Doo, made by owczar in the map editor.*

**Locoland** (Gromada, 2003) is a little-known strategy game about armed trains: you lay track,
send out locomotives with cannons and rocket launchers, and drive the invaders out of a land of
living trains. **OpenLocoland** is an open, maintained version of it for today's Windows: it runs in a
window or on full screen in any resolution, draws the picture with a drawing layer of its own, plays
well on a wide screen and fixes some of the old crashes and bugs. It has a **map editor inside the
game** (work in progress), so you can make your own missions and share them, the first steps of **mod
support**: your own units, pictures, sounds and scripts in a folder, and a first, **experimental
multiplayer**: two players against each other on one local network, or over the internet with a join code (in the
test version).

It is an unofficial fan project, not affiliated with the rights holders of Locoland. It does not
contain the game: you need your own copy of
[Locoland from Steam](https://store.steampowered.com/app/352130/Locoland/), and OpenLocoland is put
together from it on your computer. Your Steam game stays untouched.

## What you need

- Windows 10 or 11.
- Locoland from Steam, in any of its languages (the Polish and the Czech CD editions work too, see
  [Which copies of the game work](#which-copies-of-the-game-work)).
- For multiplayer: two computers on one local network, or each with an internet connection (the test version), both with
  the same version of OpenLocoland (see
  [Known limits](#known-limits)).
- Linux is not supported (see [Known limits](#known-limits)).

## Installing

1. Install Locoland through Steam (any language).
2. Download `Setup.exe` from [Releases](https://github.com/Dysprohol/OpenLocoland/releases) and run
   it (Windows may warn about an unknown publisher: "More info" > "Run anyway"). It finds the
   Steam game and installs OpenLocoland into a folder of its own; you choose the language and the
   two extras there.
3. Start **Locoland** or **Locoland - map editor** from the desktop or the Start menu.

Running a newer `Setup.exe` updates the game and keeps your maps, scores and progress; **Check for
updates** in the launcher finds a newer release and asks before it downloads and installs it. Setup's
**Uninstall** removes the game and the shortcuts, and asks whether to keep the files that are yours -
the maps you made or added, mods, high scores, screenshots; the Steam game stays.

## What is in it

- **Some of the game's bugs fixed.** Some of the original's crashes, missing sounds, a car the factory
  could never build, wagons that coupled the wrong way round at a buffer stop, units that lost their
  army's colour, shadows that lit up what stood in them, and a stray line of pixels beside an object
  raised high above the ground. The bugs still open are listed in
  [BUGS.md](BUGS.md).
- **Wide screen and today's screens.** The game runs in a window or on full screen in any resolution
  up to 4K, shows more of the map on a wide screen and keeps a steady frame rate (60 at first). The mouse
  wheel zooms the map in and out, and on a big screen the bar, the minimap and the editor can be drawn
  twice or three times as big. Overlapping shadows can stay as in the original or become one even shade
  (the game's settings page).
- **A second column in the main menu**, in the game's own look: the OpenLocoland page with the custom
  maps, the map editor, the multiplayer page and the mods page. The Credits end with OpenLocoland's
  thanks.
- **Multiplayer (experimental).** Two players, each on their own computer, play one map against each
  other: one hosts a game with a password, the other joins it by the host's address, and both games
  run the same battle step by step, with a chat on Tab. It works on one local network and, in the test version, over the
  internet with a join code (no address, no open ports), between two
  games of the same version (in two different languages too), on two maps made for it so far,
  PERMAFROST and CLIFFWOOD, and (the test version) on any map of yours made a match map in the editor. If the two games ever stop agreeing, the match ends and each game offers a report, as
  **Report a problem** does. It is a first test: see [Known limits](#known-limits) and the guide's
  [Multiplayer](docs/GUIDE.md#9-multiplayer-experimental).
- **A map editor inside the game (work in progress).** Make your own missions and play them at once:
  lay track and bridges, shape and paint the ground, put up buildings with their guns, give trains
  their orders, send in new trains during the mission, plan what the enemy's factory builds and decide
  who fights whom. Select several objects at once, copy them (trains with the rails under them), mirror
  them, and copy between two editors. Bridges keep one level over falling ground, and what is placed
  on a raised track stands at the track's height. Mission settings has rising water, the player's
  side, a car to bring as a way to win, and more. Shadows can be baked into the ground, and the help
  inside the editor can be searched.
- **Mods, first steps.** A folder in `mods` can change the game's values or add objects, cars, guns
  and weapons of its own, with its own pictures, icons, sounds, names and ground textures for the
  editor. The tables can use the names RESTool shows instead of numbers, or RESTool's own text files,
  and a mod's things can also be written as JSON files, one a thing. A mod can bring scripts of its
  own for the maps that use it, and build on other mods. Mods never claim fixed numbers, so a map made with a mod opens on another computer, and a map can
  carry the mods it uses. A new object without its sizes gets them measured from its picture. Mods are
  switched on and off in the launcher. Start with [Your first mod](docs/modding/MODDING.md); two example mods,
  [OpenLocoland-v0.2.14-example-mods.zip](https://github.com/Dysprohol/OpenLocoland/releases/download/v0.2.14/OpenLocoland-v0.2.14-example-mods.zip),
  are on the release page (Setup does not install them).
- **Custom maps.** The OpenLocoland page of the menu holds **POLIGON**, a ready mission to try, and
  every map you make or get from a friend, listed by title from A to Z. A map goes to a friend as one
  file and turns up on their custom maps page.
  **[Download a map - The Factory (8 MB)](https://github.com/Dysprohol/OpenLocoland/releases/download/v0.2.12/TheFactory-1.4.zip)**
  and add it in the editor with Menu > IMPORT MAP.
- **A first custom campaign, Alternative Story**, with one mission so far: **Shen-Ka-Doo** by owczar
  (the map's author agreed that the project uses it). It is on the OpenLocoland page of the menu, under
  Custom campaigns.
- **Languages with their gaps filled.** English, German, Hungarian, Polish and Russian get their
  missing texts, and Czech is there too: a fan translation (unofficial) that works on any Steam
  language. Volunteers can translate the game into their own language without git (see
  [TRANSLATING.md](docs/translating/TRANSLATING.md)).
- **A launcher** that shows the version you have, checks for updates and asks before it installs one,
  lets you pick what draws the picture - our own LocoFixDraw, or another drawing layer you add, such as
  dgVoodoo2 from a zip you download yourself (see
  [Other drawing layers](docs/GUIDE.md#other-drawing-layers)) - and packs the logs for a problem report.
- **An OpenLocoland logo at the start** in place of the original intro movies; any key or a click
  skips it.
- **Two extras, off by default**: the developers' cheat keys and all missions open from the start
  (your real progress is not touched).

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
| ![A train with mortar cars from the example mod firing shells in a high arc](docs/img/mod-mortar-car.jpg) | ![The player's factory in a mission listing the cars of the example mods](docs/img/mod-gear-platform.jpg) |
| The example mod's mortar car firing (mod by Dysprohol) | The example mods' cars in the factory's list |
| ![The Factory, a map made in the editor, in play](docs/img/thefactory-play-en.jpg) | ![The launcher's settings: screen, graphics, language and mods](docs/img/launcher-en.jpg) |
| The Factory, a map made in the editor (Dysprohol) | The launcher's settings |

## Trailer

[![The OpenLocoland trailer on YouTube](https://img.youtube.com/vi/04BeRSnfL6o/hqdefault.jpg)](https://www.youtube.com/watch?v=04BeRSnfL6o)

The [trailer](https://www.youtube.com/watch?v=04BeRSnfL6o) and more videos of the project are on the
[OpenLocoland YouTube channel](https://www.youtube.com/@OpenLocoOffical).

## Guides

- [GUIDE.md](docs/GUIDE.md) (English) and [PRZEWODNIK.md](docs/PRZEWODNIK.md) (Polish) - the player's
  guide: installing, what is new in the game, custom maps, the editor with a step-by-step first mission,
  multiplayer.
- [Your first mod](docs/modding/MODDING.md) - a walk-through for making a mod, and
  [MODDING-constants.md](docs/modding/MODDING-constants.md), the names a mod's tables can use.
- [TRANSLATING.md](docs/translating/TRANSLATING.md) - translating the game into your language.
- [MAP_RULES.md](MAP_RULES.md) - what a map needs to work.
- [docs/README.md](docs/README.md) - every document by who it is for.
- [BUGS.md](BUGS.md) - the bugs of the original game, fixed and open.

## Which copies of the game work

The Steam version in every language it comes in (English, German, Hungarian, Polish, Portuguese,
Russian), and the CD editions built from the same program (the Polish and the Czech ones). A CD
edition with another program file - the Italian one, the English beta/demo - can be installed "as it
is" (a box in Setup): the game runs as the original with its intros, without our fixes, the launcher's
options or the editor.

## Privacy

Besides a multiplayer match - on a local network it connects only to the other player's computer at
the address you type; over the internet (the test version) through the game server you choose, a
meeting server and relay that see your address but cannot read the match; its traffic is encrypted
either way - the update check in the launcher is the only part of OpenLocoland
that goes online. It asks GitHub
(`api.github.com`) for the latest release when you press **Check for updates**, and on its own when
the launcher opens, at most once a day; with **Include pre-releases** ticked it asks for the list of
releases instead, sending the same. If it got no answer, it tries again the next time. The request
carries the version you have and nothing about you; GitHub sees your IP address, as any website does.
Untick **Check for updates at start** to turn the automatic check off. A new `Setup.exe` is downloaded
only when you say yes (or, if you ticked **Download updates automatically**, it is downloaded and then
waits for your yes before it installs). Setup itself does not go online; its GitHub link, like the
launcher's link to dgVoodoo2's page, only opens your browser when you click it.

## Known limits

- The map editor is work in progress, and mod support is in its first steps: expect changes.
- **Linux** is not supported. A first try under Wine on a Linux PC started the game and the editor
  (drawn by Wine's own DirectDraw, without a graphics card in that test, so slowly).
- The CD editions with another program file (Italian, the English beta/demo) install only as they are,
  without OpenLocoland's changes.
- **Multiplayer is experimental.** Two players only, two maps made for it so far (in the test version also any editor
  map made a match map), and both games must
  be the same version of OpenLocoland. On a local network the joiner types the host's address; over the
  internet (the test version) the two games meet through a meeting server under a one-use join code -
  there is no lobby yet. It has been played on a few real pairs of computers and otherwise in our own
  test setup, so expect problems, and please report them. The first time a game
  is hosted, Windows asks whether to let it through the firewall and calls it "Steam Application":
  allow it, or the other player cannot join.
- The German, Hungarian, Czech and Russian texts of the newest things are short translations nobody has
  checked yet.
- OpenLocoland is not listed in Windows "Apps"; uninstall it with Setup.
- Our files are not signed yet: Windows 11's **Smart App Control** may refuse to start the game. The release notes say
  why and what you can do.

## Reporting a problem

Bugs and ideas are welcome in [Issues](https://github.com/Dysprohol/OpenLocoland/issues) and on
[Discord](#discord). **Report a problem** in the launcher packs what a bug report needs into a zip on
your desktop: OpenLocoland's version, which copy of the game you have, Windows' version, the
processor, the memory, the graphics card with its driver, the game's settings and the drawing layer in use, and
what went wrong while the game ran. It never holds your name or anything else about you: the path of
your user folder is written as `<user>`, and no save, map or other file of yours goes in. Nothing is
sent anywhere by itself - you attach the zip to an issue on GitHub yourself (the launcher asks before
it opens that page in your browser). A map that shows the problem helps a lot. When a multiplayer
match ends because the two games stopped agreeing (a desync), each game packs such a zip on its own
desktop and offers the same: please attach both players' zips to one issue.

## How it was made

Nobody has the source code of Locoland, so the work started with the program itself. The 2003
`Locoland.exe` was taken apart with the [Ghidra](https://ghidra-sre.org/) decompiler, and step by
step the engine's functions got names and descriptions: how the trains drive,
how a map is stored, how the mission scripts run. The fixes are written in C++ in `LocoFix.dll`,
which the original program loads at start, so the game stays itself and keeps working at every
step. The picture is drawn by LocoFixDraw, a DirectDraw 7 and Direct3D 7 of our own on Direct3D 11, so
the old DirectX 7 game draws properly on today's Windows; up to v0.2.14 that was the job of
[dgVoodoo2](https://dege.freeweb.hu/dgVoodoo2/).

Along the way the authors' own map editor turned up inside the engine - the mode they made the
campaign with, switched off in the game they sold. OpenLocoland switches it back on and builds the
rest around it: the bar, the tools and the help in the look of the game.

## Plans

Plans, not promises; the order can change.

- **Drawing on the graphics card.** Moving the game's drawing onto the graphics card step by step,
  with the same look, for smoother big views and dense maps.
- **Multiplayer beyond the first test.** More maps for a match, and an easier way to find each other
  than typing an address.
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
- [docs/README.md](docs/README.md) - every document by who it is for.

Nothing of the game is in this repository: game files are taken from the player's own Steam copy
when the game is put together, and our changes to them are kept as patches.

## Contributing

Bug reports, maps that show a problem and ideas are welcome in Issues, translations as described in
[TRANSLATING.md](docs/translating/TRANSLATING.md). Bigger changes are agreed with the maintainer before the work
starts, and tools built around the game stay in their authors' own repositories - see
[CONTRIBUTING.md](CONTRIBUTING.md).

## Discord
- https://discord.gg/meYzd2gTgf - OpenLocoland's official place: its section on the CSG server -
  releases, bug reports, suggestions and custom maps.
- https://discord.gg/NG5DnHFvYM - a server about the game Locoland in general, made by spacenerdy.

## Thanks

I, Dysprohol, the author of OpenLocoland, would like to thank everyone who helped along the way: with translations, pictures, maps, bug reports, ideas and a kind word. This project would not be the same without you. And of course I thank each of the game's original developers for creating it.

- **Danetry** - the Czech translation of OpenLocoland
- **JohnVitoScaletta** - the Czech fan translation of the game
- **just_Martin** - the logo, the trailer and the official YouTube channel
- **owczar** - the map Shen-Ka-Doo, the first mission of Alternative Story
- **Yeriyahu** - the base of multiplayer: two players over the network in deterministic lockstep
- **paulevs** - modding work, bug reports, ideas and the translation of the object flags
- **siohaza** - RESTool, whose names the modding tables follow
- Everyone who reported bugs and sent ideas on GitHub and Discord

## Credits

* **Locoland** was originally developed by Gromada and published by ESDigital Games.
* **dgVoodoo2**, which drew the game up to v0.2.14 and which the launcher can add as another drawing
  layer, was created by Dege.

## ☕ Support

If you find this project useful and would like to support the time I dedicate to developing and maintaining it, you can buy me a coffee!

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/Dysprohol)

## License

OpenLocoland is an open-source project licensed under the **GNU GPLv3 License** (see [LICENSE](LICENSE)).
The licence covers our own work in this repository; the installed game has it as `OpenLocoland-LICENSE.txt`. Copyright © 2026 Dysprohol and OpenLocoland contributors.

*Disclaimer: This is an independent, non-commercial fan project. It is strictly not affiliated with, endorsed by, or connected to Gromada or ESDigital Games. Locoland and all related assets are the property of their respective rights holders.*

*The copy of dgVoodoo2 in this repository (for development; Setup does not carry it) is subject to its own license terms. See [`external/dgVoodoo2/NOTICE.md`](external/dgVoodoo2/NOTICE.md) for details.*
