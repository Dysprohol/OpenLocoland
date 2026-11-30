![OpenLocoland logo](docs/img/openlocoland_logo.png)

![The Factory, a custom map made in the editor, zoomed out with the mouse wheel, at 1920 x 1080](docs/img/widescreen.jpg)

**[Download this map - The Factory (8 MB)](https://github.com/Dysprohol/OpenLocoland/releases/download/v0.2.12/TheFactory-1.4.zip)**
and add it in the editor with Menu > IMPORT MAP; it needs v0.2.10 or newer.

**Locoland** (Gromada, 2003) is a little-known strategy game about armed trains: you lay track,
send out locomotives with cannons and rocket launchers, and drive the invaders out of a land of
living trains. **OpenLocoland** brings it back to today's Windows: it runs in a window or on full
screen in any resolution, plays well on a wide screen, fixes some of the old crashes and bugs - and it has a **map editor inside the game** (work in progress), so you can make your own missions and share
them with friends.

It is a fan project, not affiliated with the makers of Locoland. It does not contain the game: you
need your own copy of [Locoland from Steam](https://store.steampowered.com/app/352130/Locoland/),
and OpenLocoland is put together from it on your computer. Your Steam game stays untouched.

## Trailer

[![The OpenLocoland trailer on YouTube](https://img.youtube.com/vi/04BeRSnfL6o/hqdefault.jpg)](https://www.youtube.com/watch?v=04BeRSnfL6o)

The [trailer](https://www.youtube.com/watch?v=04BeRSnfL6o) and more videos of the project are on the
[OpenLocoland YouTube channel](https://www.youtube.com/@OpenLocoOffical).

## What you get

- **The game on today's Windows.** It runs in a window or on full screen in any resolution up to
  4K, shows more of the map on a wide screen and keeps a steady 60 frames a second. The mouse wheel
  zooms the map in and out, and on a big screen the bar, the minimap and the editor can be drawn twice
  or three times as big (the game's settings page).
- **Old bugs fixed.** Some of the original's crashes, missing sounds and a car the factory could
  never build are fixed; the ones still open are listed in [BUGS.md](BUGS.md).
- **Languages with their gaps filled.** English, German, Hungarian, Polish and Russian get their
  missing texts, and Czech is there too: a fan translation (unofficial) that works on any Steam
  language - with the files of the Czech CD edition at hand, that edition is used as its base. Setup's
  list shows every language, and for the ones still to be downloaded from Steam, how to get them.
  Volunteers can translate the game into their own language without git: they get a folder of texts
  to fill in (see [TRANSLATING.md](docs/TRANSLATING.md)).
- **Custom maps.** A second page of the strategic map holds **POLIGON**, a ready mission to try,
  and every map you make or get from a friend.
- **A map editor inside the game (work in progress).** Make your own missions - lay the track,
  shape the ground, put up buildings with their guns, give trains their orders, send in new trains
  during the mission, plan what the enemy's factory builds, decide who fights whom - and play them
  at once. The trains that come onto the map, the enemy factory's plan and every train's orders are
  set from panels in the editor, and a quick test runs the map without saving it. The help inside
  the editor has 35 pages, and the custom maps page lists every map folder it finds.
- **Maps for friends.** A map goes to a friend as one file and turns up on their custom maps page.
- **An OpenLocoland logo at the start.** The game opens with the project's logo for a few seconds in
  place of the original intro movies; any key or a click skips it.
- **Updates.** The launcher tells you when there is a newer version and downloads it, and an update
  keeps your maps, scores and progress.
- **Two extras, off by default**: the developers' cheat keys and all missions open from the start
  (your real progress is not touched).

## Pictures

| | |
|---|---|
| ![A battle](docs/img/battle.jpg) | ![The custom maps page](docs/img/custom-maps-en.jpg) |
| A battle over the lava at 1920 x 1080 | Custom maps: POLIGON, your own maps and the editor |
| ![The Factory: the player's base](docs/img/thefactory-play-en.jpg) | ![The Factory: the enemy's base](docs/img/thefactory-city-en.jpg) |
| The Factory - a map made in the editor (Dysprohol), at 1920 x 1080 | The Factory: the enemy's factory town in the south |
| ![The map editor](docs/img/editor-factory-en.jpg) | ![The train arrivals](docs/img/arrivals-en.jpg) |
| The editor on POLIGON: the two factories | The trains that come during the mission |
| ![A train's panel](docs/img/train-panel-en.jpg) | ![A train guarding an area](docs/img/area-watch-en.jpg) |
| A train's orders and fight rules | A train watching an area from where it stands |
| ![The editor's help](docs/img/help-contents-en.jpg) | ![The launcher](docs/img/launcher-update-en.jpg) |
| Help inside the editor | The launcher, checking for updates |

## Installing

1. Install Locoland through Steam (any language).
2. Download `Setup.exe` from [Releases](https://github.com/Dysprohol/OpenLocoland/releases) and run
   it (Windows may warn about an unknown publisher: "More info" > "Run anyway"). It finds the
   Steam game and installs OpenLocoland into a folder of its own; you choose the language and the
   two extras there.
3. Start **Locoland** or **Locoland - map editor** from the desktop or the Start menu.

**Which copies of the game work:** the Steam version in every language it comes in (English,
German, Hungarian, Polish, Portuguese, Russian), and the CD editions built from the same program
(the Polish and the Czech ones). A CD edition with another program file - the Italian one, the
English beta/demo - can be installed "as it is" (a box in Setup): the game runs as the original with
its intros, without our fixes, the launcher's options or the editor. Support for those is planned.

Running a newer `Setup.exe` updates the game and keeps your maps, scores and progress; **Check for
updates** in the launcher finds a newer release and downloads its `Setup.exe` for you. The
player's guide tells the rest, the editor with a step-by-step first mission included:
[GUIDE.md](docs/GUIDE.md) (English), [PRZEWODNIK.md](docs/PRZEWODNIK.md) (Polish).

**Privacy.** The update check in the launcher is the only part of OpenLocoland that goes online.
It asks GitHub (`api.github.com`) for the latest release when you press **Check for updates**, and
on its own when the launcher opens, at most once a day; with **Include pre-releases** ticked it asks
for the list of releases instead, sending the same. If it got no answer, it tries again the
next time. The request carries the version you have and nothing about you; GitHub sees your IP
address, as any website does. Untick **at start** to turn the automatic check off. A new
`Setup.exe` is downloaded only when you press **Download**. Setup itself does not go online; its
GitHub link only opens your browser when you click it.

The game's logs (`logs\` of the game folder) and **Report a problem** in the launcher hold what a bug
report needs: OpenLocoland's version, which copy of the game you have, Windows' version, the
processor, the memory, the graphics card with its driver, the game's and dgVoodoo2's settings, and
what went wrong while the game ran. They never hold your name or anything else about you: the path
of your user folder is written as `<user>`, and no save, map or other file of yours goes in. The
report is a zip on your desktop; nothing is sent anywhere by itself - you attach it to an issue on
GitHub yourself (the launcher asks before it opens that page in your browser).

The map editor is still work in progress. Bugs and ideas are welcome in
[Issues](https://github.com/Dysprohol/OpenLocoland/issues).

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

## Plans

- **Multiplayer.** The engine already lists network functions for its mission scripts, but the
  authors never wrote them. The goal is to play with or against a friend.
- **The other editions.** The fixes and the editor for the copies with another program file (the
  Italian CD, the English beta/demo), which now install as they are.
- **New missions.** Our own missions and an alternative campaign made in the editor, next to the
  original twenty.
- **More fixes and polish.** The bugs still open in [BUGS.md](BUGS.md), the editor tried in full
  screen, and whatever turns up while playing.
- **Releases after players' reports.** The next releases follow what players report and ask for in
  Issues.
- **The engine in readable code.** The understood parts of the engine rewritten in C++ one by one,
  so the game can grow past the limits of the original program.
- **Ideas for later**: a modding tool for new objects, music and sounds of our own.

## For developers

- [DEVELOPERS.md](DEVELOPERS.md) - building from the repository, the layout, everything known
  about the engine and its data, the fixes, the editor, the release.
- [BUGS.md](BUGS.md) - the bugs of the original game, fixed and open.
- [MAP_RULES.md](MAP_RULES.md) - what a map needs to work.

Nothing of the game is in this repository: game files are taken from the player's own Steam copy
when the game is put together, and our changes to them are kept as patches.

## Contributing

Bug reports, maps that show a problem and ideas are welcome in Issues, translations as described in
[TRANSLATING.md](docs/TRANSLATING.md). Bigger changes are agreed with the maintainer before the work
starts, and tools built around the game stay in their authors' own repositories - see
[CONTRIBUTING.md](CONTRIBUTING.md).

## Discord
- https://discord.gg/meYzd2gTgf - OpenLocoland's official place: its section on the CSG server -
  releases, bug reports, suggestions and custom maps.
- https://discord.gg/NG5DnHFvYM - a server about the game Locoland in general, made by spacenerdy.

## Thanks

OpenLocoland is better thanks to the people who gave something of their own to it:

- **spacenerdy** (from Discord) - the server about the game Locoland in general.
- **Danetry** (from Discord) - support of the Czech fan translation of the game.
- **just_Martin** (from Discord) - the OpenLocoland logo (the installer's header and the launcher's
  picture).
- **[JohnVitoScaletta](https://steamcommunity.com/profiles/76561199078710882/)** (from Steam) - the
  Czech fan translation of the game.

## Credits

* **Locoland** was originally developed by Gromada and published by ESDigital Games.
* **dgVoodoo2** was created by Dege.

## ☕ Support

If you find this project useful and would like to support the time I dedicate to developing and maintaining it, you can buy me a coffee!

[![ko-fi](https://ko-fi.com/img/githubbutton_sm.svg)](https://ko-fi.com/Dysprohol)

## License

OpenLocoland is an open-source project licensed under the **GNU GPLv3 License** (see [LICENSE](LICENSE)).
Copyright © 2026 Dysprohol and OpenLocoland contributors.

*Disclaimer: This is an independent, non-commercial fan project. It is strictly not affiliated with, endorsed by, or connected to Gromada or ESDigital Games. Locoland and all related assets are the property of their respective rights holders.*

*dgVoodoo2 is subject to its own license terms. See [`external/dgVoodoo2/NOTICE.md`](external/dgVoodoo2/NOTICE.md) for details.*
