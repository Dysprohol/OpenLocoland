# OpenLocoland - player's guide

This guide is for v0.2.15-beta.5, the test version. The stable v0.2.14 has no parts marked
*(test version)*; its own guide: [GUIDE.md at v0.2.14](https://github.com/Dysprohol/OpenLocoland/blob/v0.2.14/docs/GUIDE.md).
Where something works differently in v0.2.14, the text says so ("in v0.2.14: ..."). The map editor is
still work in progress. [Polish version: PRZEWODNIK.md](PRZEWODNIK.md)

<!-- At the stable v0.2.15 the line above and every "(test version)" mark and "in v0.2.14" note go. -->


**OpenLocoland** is an unofficial new edition of **Locoland** (Gromada / ESDigital Games, 2003), made
by fans. It runs the original game on today's Windows, with some of its bugs fixed, a few
improvements, a page of custom maps in the menu and a **map editor** inside the game. It is not
affiliated with the rights holders of Locoland.

The game itself is **not** included. You need your own copy of **Locoland from Steam**. Setup takes
the game's files from it and puts OpenLocoland together in a folder of its own. Your Steam
installation stays as it is, so you can still start the original from Steam.

Contents:

1. [Installing, updating, uninstalling](#1-installing-updating-uninstalling)
2. [The first start](#2-the-first-start)
3. [What is new in the game](#3-what-is-new-in-the-game)
4. [Custom maps and SANDBOX](#4-custom-maps-and-sandbox)
5. [The map editor](#5-the-map-editor)
6. [Tutorial: your first mission](#6-tutorial-your-first-mission)
7. [Keys and tools of the editor](#7-keys-and-tools-of-the-editor)
8. [Questions and problems](#8-questions-and-problems)
9. [Multiplayer (experimental)](#9-multiplayer-experimental)

## 1. Installing, updating, uninstalling

You need Windows 10 or 11 and Locoland installed through Steam, in any of its languages.

**Installing.** Run `Setup.exe`. It finds your Steam copy of Locoland and installs OpenLocoland into
`C:\Users\<you>\Games\OpenLocoland`. You can choose another folder. Setup also makes two shortcuts, on
the desktop and in the Start menu (each place has its own box in Setup's window, so you can untick it; an
update keeps what you chose and does not bring back shortcuts you deleted):
- **Locoland** - the game,
- **Locoland - map editor** - the editor on an empty map.

**Game language.** Setup's list shows all the game's languages. You can choose the ones your Steam
copy has, and the fan translations marked **(unofficial)** (Czech). Setup builds a fan
translation on whatever language you have.

If you have the Czech edition of the game (the CD "Steamland"), put its folder, named `Steamland`, next
to the Steam game's folder. With no Steam copy, choose that folder as the Steam folder instead. Setup
then uses the edition's own texts and fonts for Czech.

The other languages are greyed out. Next to each one is the line that gets it from Steam, for example
`download_depot 352130 352132` for German. Open the Steam console (type `steam://open/console` into
your browser's address bar or into Win+R), type the line there and wait until Steam has downloaded it.
Then run Setup again. It keeps the language you chose and adds the new one.

Setup picks your Windows language if it can, otherwise English, otherwise your Steam copy's own. You
can change it in the list.

![Setup's list of languages](img/setup-languages-en.jpg)

Everything lives in the game folder: the maps you make, your high scores and the logs. Your profile
(the player's name, the missions won, the scores, the sound settings) is kept in your Windows user's
registry, as the original kept it.

**Updating.** Run a newer `Setup.exe` and press **Update**. It finds the installed game and copies only
what changed. Your own maps (in `maps\` of the game folder), your own textures (in `mods\textures\`,
see [your own textures](#5-the-map-editor)) and your profile stay as they are.
*(test version)* Setup builds the update from your original Locoland. If Steam no longer knows where that copy
is (Steam was moved or reinstalled), it uses the copy the game was built from last time. If it finds no copy
at all, it says so before it changes anything, and the installed game still plays. After an install or an
update, **Play** in Setup starts the game and closes Setup.

The version you have is written small in the bottom right corner of the main menu, in the title of
the launcher and of the game's window ("OpenLocoland v0.2.14"), and on its own line above **Check for
updates** in the launcher. **Copy** beside that line puts the whole version on the clipboard, ready to
paste into a problem report. The original game's own number (1.02) is not shown anywhere: it is the
same for everyone and says nothing about your OpenLocoland.

To see whether there is a newer one, press **Check for updates** in the launcher (see
[the first start](#2-the-first-start)). It asks the project's page on GitHub and always tells you
what it found in a small window. When there is a new version, it asks: "New version v0.2.15 is out
(you have v0.2.14). Download and install it now?"
- **Yes** downloads the new `Setup.exe` into your Downloads folder and starts it. The game closes so
  Setup can update it; your maps, scores and progress stay. Windows may ask whether to run a
  downloaded program, as after any browser download.
- **Later** leaves it for now. The line under the button keeps **Download** for whenever you want:
  it downloads the new Setup and then asks "Version ... is downloaded. Install it now?" (after
  **Later** there the line keeps **Run Setup**). If a download fails, the launcher says so and
  **Download** tries again. *(test version)*
- The **GitHub** link opens the releases page in your browser instead (right-click it to copy the
  address).

Nothing is installed without your Yes.

Under the button there are three boxes. Rest the mouse on one to read what it does.
- **Check for updates at start** (ticked at first): the launcher checks by itself as it opens, at
  most once a day. When it finds a new version it asks you the same question, once for that version;
  after that the line under the button mentions it, with its **Download** button, every time the
  launcher opens. If you started the game before the question came, or GitHub answered slowly, it
  asks at the next start *(test version)*. With no connection it shows no window, the line just says
  the check was skipped. With this box unticked, a new version found earlier still shows on the line
  with **Download**.
- **Download updates automatically** (off at first): a new version found at start is downloaded in
  the background, with the same checks, and then the launcher asks "Version ... is downloaded.
  Install it now?". It still installs nothing by itself, and you can start the game while it
  downloads (that stops the download).
- **Include pre-releases** (off at first): tick it to be offered test versions too: releases put
  out before a version so people can try it, marked "(test version)" after their number. Without it
  you get only stable releases. When the version you have is itself a test version, you are offered
  the newer test versions and the stable release anyway: the box then shows ticked and greyed, and
  your own choice comes back once you are on a stable version. *(test version)*

The boxes are kept as soon as you click them.

If the button cannot reach GitHub (no internet, or the project has moved), the launcher says so and
shows the project's address, which it takes from `update.txt` in the game folder. A later Setup may
change that file, and so may you.

**Privacy.** Besides a multiplayer match *(test version)* (see [multiplayer](#9-multiplayer-experimental)) - which on a
local network connects only to the other player's computer at the address you type, and through the
internet to the game server you choose from the list and through it to the other player - the update
check is the only part of OpenLocoland that goes online. This is all it does:
- It asks GitHub which release is the latest, at
  `https://api.github.com/repos/Dysprohol/OpenLocoland/releases/latest`. It asks when you press
  **Check for updates**. With **Check for updates at start** ticked, it also asks when the launcher
  opens, at most once a day. If it got no answer, it tries again the next time the launcher opens.
- With **Include pre-releases** ticked, or when you have a test version, it asks for the list of
  releases instead, at
  `https://api.github.com/repos/Dysprohol/OpenLocoland/releases?per_page=10`, and sends the same.
- The request carries only the program's name and version, for example `OpenLocoland/v0.2.14`. No
  name, no ID, nothing about your computer or your games. GitHub sees your IP address, as any website
  does.
- What it found, the date and the latest version, is kept in your Windows registry, with the
  version it last asked you about. That is the line "You have ... Latest: ..." under the button.
  Nothing else is sent.
- **Yes** or **Download** fetches the release's `Setup.exe` from GitHub into your Downloads folder.
  So does the check at start when **Download updates automatically** is ticked. It checks the file's
  size and, when GitHub gives it, its SHA-256 against the release's. Nothing is started without your
  Yes.

To turn the automatic check off, untick **Check for updates at start**. The button still works
whenever you want it.
Setup itself does not go online: its **GitHub** link only opens your browser when you click it.

**Uninstalling.** Run `Setup.exe` and press **Uninstall**. It removes the shortcuts and the game.
(OpenLocoland is not listed in Windows "Apps".) The Steam game stays as it is. When the game folder
holds files of your own - maps made in the editor or added, mods, high scores, screenshots - Setup asks
whether to keep them: **Yes** leaves them where they are and removes everything else, so a later install
into that folder has them again; **No** removes the folder with everything in it, and closing the
question removes nothing. *(test version; in v0.2.14 Uninstall removes the whole folder, so copy your
maps and `mods\textures\` away first.)*

## 2. The first start

The game starts with its launcher, the window with the Locoland picture. The settings are on the right
of the picture, in three parts - the picture, the game, the updates - and the buttons are along the bottom:

![The launcher](img/launcher-update-en.jpg)

- **Resolution** - the list at the top right. Besides 640 x 480 to 1024 x 768, it has the widescreen
  modes that fit your screen, from 1280 x 720 up to your screen's own resolution. Nothing bigger is
  offered: in full screen, part of the picture would be out of the mouse's reach.
- **Full screen** - the box to its left. Untick it and the game runs in a **window**. The window
  remembers where it was.
- **Graphics** - the list under the resolution: what draws the picture. **LocoFixDraw**, the default, is
  OpenLocoland's own and the one we test; it needs Direct3D 11, which any Windows 10 or 11 has, even
  without a proper graphics card. Below it are the drawing layers you put into the game's `draw` folder
  yourself, if any - see [other drawing layers](#other-drawing-layers), which the **?** beside the list
  opens. It takes effect when you press OK, and an update keeps it. *(test version; in v0.2.14 the list
  is Automatic, DirectX 12 and DirectX 11, drawn through dgVoodoo2.)*
- **FPS counter** and **Frame limit** - the row under Graphics. The counter is a small number at the top
  of the screen. The limit is how many frames a second the game draws: 60 at first, ∞ means no limit. In
  the editor's quick test (QUICK TEST, NO SAVE, Ctrl+R) the counter also shows the mission's time, which
  starts at 0:00 with every start of the level (also after RESTART MISSION or another quick test) *(test version)*.
- **Language** - the list in the middle part, with the languages you have (Polish, English, ...). A fan
  translation is marked "(unofficial)". The launcher's own labels change with it. If the language you
  chose is gone, the game starts in English, or in your Steam copy's language if it has no English.
- **Cheat keys** and **All missions** - under the language, two extras, off at first: the developers'
  keys, and every mission open from the start (your real progress is not touched). With the cheat keys,
  Shift+B in a mission opens the build list: a letter makes one of the game's things at the pointer. Beside
  it is the developer tool. Its second line turns the groups: a click on its left half goes back, on its
  right half on. The groups are FUNCTIONS, VEHICLES, UNITS AND CREATURES, FLAGS AND CRATES, EFFECTS and
  WRECKS, each with the game's things and the mods' ("(MOD)"). Click a thing (or press its digit), and every
  left click on the map puts one there. A right click or Esc stops. FUNCTIONS does what the other cheat keys
  do (money, repair, an explosion, win, ...), each with its key shown. The line `0 SIDE: AS LISTED` (key `0`
  or a click) chooses whose the things you make are: as listed, ours, the enemy's, the neutrals' or the
  pirates'. It keeps that until the level ends (`T`, the enemy's mine, stays the enemy's). A pirates' thing
  on a map where the pirates are your friends is not shot at. None of it works in a network match.
- **Mods** - the row under them. Mods are folders you put into the game's `mods` folder; they add new
  things to the game, like a gun of its own in the editor. The box switches them all on or off (on at
  first), and beside it are the names of the mods in use. If one could not be loaded, it says so there,
  and `logs\mods.txt` in the game folder tells you why. Untick the box and the game is as it was. *(test
  version: the zips, the whole list and the scripts below)* A mod or a map you got as a zip can go into
  `mods` as it is: the game unpacks it itself when it starts (a map
  goes to your own maps) and puts the zip away into `mods\.zips`. A zip made by Windows PowerShell
  (`Compress-Archive`) works too, for a map or a mod. If a folder of that mod is there already,
  a newer version replaces it (the old one is kept in `mods\.zips`); otherwise your folder stays, the zip
  waits, and the line says "zips not taken" - `logs\mods.txt` tells you what to do. The **...** at the
  line's end (or a click on the line) opens the whole list: every mod with its version, author and state
  - and why one was not loaded -, your custom maps with the mods each needs (one that is missing is
  shown in red), and what became of the zips; its buttons open the mods and maps folders. Mods can
  contain scripts (the list says "Contains a script" for each one that has): install only mods from
  people you trust. The game blocks the ways a script is known to reach outside the game, but that is
  no sandbox: a bad mod can still make the game hang or crash. To make a mod of your own:
  [Your first mod](MODDING.md).
- **Check for updates** - the last part on the right. It tells you whether there is a newer OpenLocoland, see
  [updating](#1-installing-updating-uninstalling).
- **Report a problem** and **Game folder** - bottom left, see [questions and problems](#8-questions-and-problems); **OK**
  starts the game, **Cancel** closes the launcher.

The launcher remembers your choices. The intro movies are skipped, so the game opens on the player's
screen. Make a player, or pick yours, and the strategic map with the campaign's 20 missions comes up.

## 3. What is new in the game

The missions play as they always did. Here is what changed:

- **A window or full screen, at any resolution.** In a window, the game area is exactly the resolution
  you chose, and the picture and the mouse line up. The window starts in the middle of your screen and
  no longer comes back off-screen after the game was closed while minimised.
- **Widescreen.** On a big screen you see more of the map, and the interface moves out to the edges.
  Mission 1 (a 1024 x 768 map) and the menus are scaled up to fill the window's height. Objects and
  shadows are drawn across the whole screen.

  ![A mission at 1920 x 1080](img/widescreen-mission.jpg)

- **The state bar across the whole screen.** On a wide screen the bar at the bottom runs from edge to
  edge instead of stopping in the middle.
- **Factories first on the bar** *(test version)*. The bar shows your factories on the left, before the trains - a
  factory captured during play too. Each keeps the number it shows, and that number is still its key.
- **A bigger interface.** Open the game's settings: Options in the main menu, or the Esc menu in a
  mission. **INTERFACE SIZE** makes things twice or three times as big: the bar at the bottom with its
  numbers and texts, the money, the minimap, the messages, the mouse tips and the cursor. The map
  itself stays as sharp as before. While the page is open, the bottom of the screen shows the bar and
  the minimap at the new size, where they will stand.
  Only the sizes your screen has room for are offered: twice from 1328 x 960 pixels (1920 x 1080, for
  example), three times from 1992 x 1440 (2560 x 1440). The change shows when you go back to the game
  or start a mission. Mission 1, a small map already enlarged to fill the screen, keeps its bar as it is.
- **The minimap's size.** **MINIMAP SIZE**, on the same page, is **AS THE INTERFACE** at first. You can
  also make it normal, twice or three times as big, whatever the interface's size. While the page is
  open, the bottom right corner shows the minimap's frame at that size, where it will stand in a
  mission. If your screen is too narrow for the size you chose, the minimap is as big as fits, and the
  corner shows that.
  The view never goes past the map's bottom edge, so a minimap bigger than the interface covers a
  bigger piece of the map's bottom right corner (at the interface's own size it covers as much as in
  the original, in proportion). A click on the minimap still takes you where you clicked. The bright frame that
  shows what you are looking at stays inside it and never gets too small to find, even on a huge map.
- **Softer flashes** *(test version)*. **FLASHES**, on the same page, is for players sensitive to flashing light. The
  storm's lightning, the nuclear blast, the volcano and a captured fort or factory flash the whole
  screen. **FULL** is as in the original, and it is the setting at first. **SOFT** turns each flash into a
  slow glow about a third as bright, which comes and goes over about two seconds. Strikes close together
  make one glow, so the screen never brightens more than once a second (the web accessibility guidelines,
  WCAG 2.3.1, allow three). **OFF** draws no flash. The thunder, the shaking of the ground, the small
  lights of shots and explosions and everything the flash stands for stay. In a network match each player
  chooses for themselves. It is a comfort setting, not a medical guarantee: if flashing light is a danger
  to you, ask your doctor before playing. The change shows at once, in the Esc menu of a mission too.
- **Shadows over each other.** **OVERLAPPING SHADOWS**, on the same page. In the original, where two
  shadows meet the ground gets darker than under one: a row of trees or a clump of bushes leaves a stack
  of dark patches on the ground. **ONE SHADE** makes them one even shadow, as dark as under a single
  object. It is **AS THE ORIGINAL** at first. The change shows at once, in the Esc menu of a mission too.
- **A second row in the factory panel.** A factory can build up to 14 kinds of cars (keys F1 - F12,
  `[` and `]`), but its panel only showed ten. The 11th and the rest now show in a second row above
  the first, and you can click them. With mods a list can be longer than the two rows' 20 cells: it then
  shows 20 at a time and says which ("1-20 OF 32") above them, between two arrows; the arrows, or the
  mouse wheel over the rows, turn to the next 20 and back.
- **The factory panel stays up to date.** Before, a car that became affordable while the panel was
  open (or whose limit freed up) stayed grey, and its click and key did nothing until you selected the
  factory again. Now it lights up as soon as it can be built, and a car added to the list shows at
  once.
- **The factory's list in the player's colour.** The cars a factory can build used to be reddish next
  to the green state bar. Now they are green like the bar. On a custom map where the player has
  another side's colour, they take that colour.
- **Your own units glow in your colour under the cursor.** Before, everything under the mouse that
  was not the enemy's glowed the same pale yellow, yours and the neutrals' alike. Now yours glow pale
  green, lighter than the selected train. The neutrals' stay yellow and the enemy's red.
- **Health and ammunition bars for every army** *(test version)*. The key **I**, or the cursor over a unit, shows its
  bars for the enemy, the neutrals and the pirates too, and for the forts' guns; the unit's number and
  its activity square only for your own army. Money crates and creatures never show a bar (the golem,
  which fights, does); robots that do not fight (miners, engineers) show theirs only under the cursor.
  Forts and mining plants have no health in the game, so they show no bar, as in the original.

  ![Bars over the units of your army, the enemy, the pirates and the neutrals](img/army-bars-en.jpg)

- **Two forts side by side are captured one at a time** *(test version)*. Every gun belongs to its own fort (the one
  with a socket nearest to it): capturing one fort no longer takes half of its neighbour.
- **The minimap** *(test version)* shows the pirates in a deep purple, easier to tell from the dark
  green (in v0.2.14: dark grey), and the guns and turrets of the pirates and the neutrals as dots in
  their colour, as it always did the enemy's.

  ![The minimap with the pirates in deep purple](img/minimap-pirates-en.jpg)

- **The middle mouse button** drags the map, in the missions too.
- **The keys at a glance** *(test version)*. Press **F1** in a mission and a small table of the keys shows at the top of
  the screen for 8 seconds: selecting, moving and attacking with the mouse, the engines' numbers, the
  repair point, the factory, centring the view. **F1** again hides it at once. While a factory is
  selected, F1 builds its first car as it always did, and the table does not show. It grows with the
  interface's size, and the help pages under Help in the main menu still have the full list.
- **Zoom with the mouse wheel.** In a mission, turn the wheel away from you to bring the map closer, up
  to three times, or towards you to see more of it, until the map fills the screen (never past its
  edges). It zooms a little with every notch, smoothly, and stays sharp when you zoom in. The point
  under the cursor stays put, and the bar, the minimap, the messages and the cursor keep their size. It
  does not zoom over the interface or in a menu; in the editor it works over the map. A zoomed-out view
  takes longer to draw, so the game runs slower; zoomed in, it runs quicker.
- **A steady frame rate** (60 at first) instead of the game using a whole processor core.
- **Your progress carries over.** The first time you start OpenLocoland, it takes over the profile you
  had in the original: the missions won, the scores, the settings.
- **R takes a damaged train to the right repair point** *(test version)*. R sends your selected train to be repaired.
  Before, it went to the repair point nearest in a straight line, a neutral one too (which repairs none
  of your cars), even when the rails took it all the way round the map. Now it goes to your own repair
  point nearest by the track. Only when you have none does it go to the nearest neutral one (a map may
  let you capture it as you come). Whose train it is goes by its locomotive: a train that tows the
  enemy's cars in front of its locomotive still goes to your point, not the enemy's. The enemy's trains do the same: each goes to its side's repair point
  nearest by the track when it needs one, no longer all to the same one. The missions play as before:
  none of them has two repair points of one side. The enemy also sends its trains to a repair point one at
  a time now: sent together, they could stand nose to nose on the way for the rest of the game, or couple
  into one train at the point. And two of its trains that couple by touching are split again, each back to
  its own job, instead of driving on as one long train.
- **Fixes** of some crashes and mistakes of the original: a crash when the repair point took over an
  enemy car, crashes in some mission scripts, a car kind the factory could never build,
  the mouse stuck at the bottom of the screen on a second monitor placed left of or above the main
  one, missing sounds, the fort's cannon rising out of its pit in every direction, and more.
- **More fixes** *(test version)*. A mine no longer goes off under a train of its own army: its own army's
  trains drive over it, yours and the computer's alike. A flamethrower's flame that misses no longer flies
  on across the map. The big missile steers after a moving train at any frame rate; at a high one it used to
  fly straight past. A shot at a point (Shift and the right button) lands on the ground the cursor shows,
  on a hill too. When you split a moving train, the part behind stops and takes your next order at once
  instead of driving on into the cars it was split from. The screenshot (Shift+F9) no longer crashes the
  game in a 1680 x 1050 window. When you come back to the game's window, your first click lands where the
  cursor is, not where it was when you left, and a button you held when you left is no longer held.
- **Falling snow fills the whole view** *(test version)*. It stays put on the map while you scroll, and it
  covers the whole screen at any window size and zoom. Before, it was thick at the top and thin at the
  bottom, and after a zoom it filled only part of the view.
- **More memory** *(test version)*. On 64-bit Windows the game can use 4 GB of memory instead of 2 GB, so a
  big map in the editor runs out later. On a laptop with Intel Iris Xe graphics, zoomed far out, the game's
  memory filled within seconds; then the picture stopped and the zoom no longer worked. That no longer
  happens.
- **The translations** are completed in Polish and English: the missing tips and unit names are there
  now. The explosive mine (**Mine**) and the mining plant (**Mining plant**) have names of their own.
  *(test version)* OpenLocoland's own Polish texts (the editor, its help, our menu pages and the match) now
  have the Polish letters.

## 4. Custom maps and SANDBOX

Left of the menu's buttons stands a short column with four more, OpenLocoland's own, from the top:

- **OL** opens the **OPENLOCOLAND** page: **CUSTOM MAPS** and **CUSTOM CAMPAIGNS**, for campaigns made
  by players (see below).
- The hammer and wrench (**Map editor**) starts the editor, see [the map editor](#5-the-map-editor).
- The two arrows (**Multiplayer**) open the **MULTIPLAYER** page: a match of two players on one local
  network or through the internet, see [multiplayer](#9-multiplayer-experimental). *(test version; in
  v0.2.14 the button is off.)*
- The cog (**Mods**) opens the **MODS** page: the mods the game found in its `mods` folder when it
  started, a lit lamp beside each one in use, and for the others whether they are off (the launcher's
  **Mods** box) or could not be loaded (`logs\mods.txt` tells you why).

![The custom maps page](img/custom-maps-en.jpg)

On the **CUSTOM MAPS** page:

- The custom maps are the ones that came with the game, and the ones you make or get from
  friends. Every map folder in `maps\` of the game folder is found by itself. A folder you copy in or
  delete appears or goes even while the page is open. A long list scrolls with the arrows beside it,
  the mouse wheel, or the up and down keys.
- A map that cannot be opened (its folder gone, its ground image or script missing) says why on the
  line under the list.
- Click a map to see its briefing. **START GAME** plays it like a campaign mission.
- The hammer and wrench to the right of a map's title (**Edit the map**) opens that map in the editor.
- *(test version)* **IMPORT MAP** in the button bar takes a map's `.zip` as the editor's IMPORT MAP does (see
  [save, export and share](#13-save-export-and-share)). The delete icon left of the hammer and wrench sends
  the map to the Recycle Bin, after two questions; the maps that are part of the game cannot be deleted.
- *(test version)* A map that brings mods along, imported while the game runs, asks to start the game again: the game
  takes mods in only as it starts. Until then the map is not opened, neither to play nor in the editor
  (the line under the list says why and offers the new start again), and HOST GAME leaves it out of
  the match maps.

*(test version)* **SANDBOX** comes first on the page, then your own maps from A to Z. It is a big map to try
trains, orders and the editor on. A ring of track runs round a valley, with three crossings of a river and a pass
over a ridge with a flat way round it. By a lake there is a turning loop, and there are a yard, a range of targets
and a neutral factory to capture. The enemy in the north-east sleeps until one of your trains passes its border
posts or its watch tower falls. It lives in the folder `maps\custom_maps\SANDBOX\` (its files are `SANDBOX.map`,
`SANDBOX.lgc` ...). The game's own maps lie in `maps\custom_maps\` beside yours since v0.2.15-beta.5 (directly in
`maps\` before), their folders written in capitals: `SANDBOX`, `PERMAFROST` and `CLIFFWOOD`. Every update writes
them again. If you changed one of them, the update keeps your copy beside it as a map of yours, e.g.
`PERMAFROST_OLD` (then `PERMAFROST_OLD_2` ...).

*(test version)* The game no longer comes with POLIGON. The update removes it, with its texts in the language
packs. If you changed it or added something to its folder, it is kept as your map `maps\custom_maps\sandbox_OLD\`.
A map of yours that used POLIGON's ground gets a copy of that picture in its own folder.

A custom map is not a campaign mission. Winning it does not unlock missions or add to your campaign
score, rank or the hall of fame. It has its own high score table. "Restart the mission" in the Esc
menu plays it again, and when it ends you are back on the custom maps page.

**CUSTOM CAMPAIGNS** are series of maps made by players, played one after another like the game's own
missions. The game comes with one: **Alternative Story**. About ten missions are planned and the first
one is ready - **Shen-Ka-Doo** by owczar, where you lead the assault on the Shen's capital. The other
places say "NOT MADE YET" for now.

- Click a campaign (or choose it with the up and down keys and press Enter). It opens as a map, like
  the game's own strategic map: each mission is a point on a winding way across it. Green points are
  won, the lit one is the mission to play next, the others wait until you win the one before. A ring is
  a mission that is not made yet. Point at a mission to see its name; the line under the map says who
  made it and whether you have won it. A campaign with more than twenty missions has more pages,
  turned with the arrows at the bottom or Page Up / Page Down.
- Click a mission to read its briefing, then **START GAME**. Win it and its point turns green; the
  next one lights up. Lose or leave and you are back on the campaign's map, ready to try again.
- Each player has their own progress in each campaign. The game's twenty missions, their scores and
  your rank are not touched by it.
- The hammer and wrench on the line under the map opens the chosen mission's map in the editor. The editor saves it only under
  a new name, so the campaign stays as it is.
- A campaign is a folder in `maps\custom_story\` with a `campaign.ini` in it and its maps in subfolders.
  To add one, copy its folder there. If a map is missing, its mission says so and the rest of the
  campaign still works. *(in v0.2.14: a folder right in `maps\`.)*

## 5. The map editor

This is the editor the authors made their maps with; the game itself never let players use it. What
you place is what the game plays. You can open any map in it: a new one, SANDBOX or a campaign
mission.

Save a campaign map under a name of its own before you change it. Every update of the game writes
SANDBOX and the template again, so the editor always saves them under a new name, proposing e.g.
`map1`.

**Starting it.** Click the hammer and wrench in the short column left of the menu's buttons
(**Map editor**). The game
starts again in the editor, on
a new empty map of 2048 x 1536 grass with no name yet (NEW MAP). The desktop shortcut **Locoland -
map editor** takes you straight there.

To save, press `Ctrl+S` (or Menu → **SAVE MAP**). The first time, it asks for a name. Type e.g.
`bridge_1` and the map goes into a folder of its own, `maps\bridge_1\bridge_1.map`, and onto the
custom maps page. A new map you never saved is gone when you leave it (another map, the menu, exit),
so trying the editor out leaves nothing behind.

![The editor](img/editor-factory-en.jpg)

What you see:

- **The map**, as its author made it, standing still. Nothing moves and no script runs while you edit.
  Around the map is a dim grid, and the map's edge has a frame. You can scroll 300 px past the edge,
  more with a bigger **EDITOR INTERFACE**, and lay track out there. *(test version:)* The ground and water tools work only
  inside the frame. The ground stands a little above it, so a band runs down to the bottom line, where the
  last row's ground goes smoothly down (or up) to the level of the edge around it. A brush in that band
  changes the last row, and water fills it. Regions and the water's
  bubbles and smoke stay inside the frame.
- **The bar** at the bottom, in the look of the game's state bar. Tools 1 - 0 sit in its slots, more
  tools in the **strip** above it. The chosen tool is framed and has a **row** of its own settings
  above the strip: the kind of rail and its ramp, or the gravel bed, for Track; the textures for Paint
  the ground; the cars for Vehicles; the theme's objects for All objects.
  Factory, Repair point, Fort and Mining plant place the army chosen in the palette's army row: press
  K (in v0.2.14: A), or click the flag marker above the ? and menu buttons. AS IN THE MISSIONS gives each its usual
  army. The flag shows that army in its colour on this map, and so does the preview at the cursor.
  Next to it, a lamp shows the player's side of the map; click it for Mission settings. In the bottom
  right corner is the game's minimap; click it to move the view there.

  ![The Track tool's row above the bar](img/track-row-en.jpg)

- **The status line** at the top. It shows the tool (or the one under the mouse), the undo and redo
  counts, "not saved" and the last message. When something cannot be done, it always says why there.
- **Hints.** Rest the cursor a moment and a few words beside it give the tool's keys, e.g. for Track
  "click: start / end, Ctrl+wheel: ramp, V: kind, middle: delete a rail". They go when you move. Over a button or a row (the
  bar's entries, a window's round buttons and rows, the palette's magnifier) what it does is written
  beside it, and in the status line. **HINTS UNDER THE CURSOR**, at the top of the Menu panel, turns
  them off and on.
- **Music**, in the top right corner, with the file's name: `|<` the one before, `>` plays it while you
  edit (`||` stops it), `>|` the next; under them *(test version)* `-` quieter and `+` louder, with ten bars for the volume -
  the game's own music volume, the same as on the settings page. A long file name is cut with `..`; the hint
  under the cursor shows the whole of it. Listen through the game's music this way
  and pick the map's own in Mission settings. It is off at first; the editor remembers whether it played and
  which file.
  **QUICK TEST, NO SAVE** and **PLAY THE SAVED MAP** play the map's own music.
- **The time of day** *(test version)*, above the music: **DAY**, **EVENING**, **NIGHT**, **MORNING**. The map is shown in
  the light of the one lit, which is the mission's time of day at the start (see "The time of day" under
  the object's panel below).
- **The ? and menu buttons**, at the left end of the bar, where the game has its pause button.
  **?** (or F1) opens the help: 45 pages with everything in this chapter, in short. It opens on its
  **contents**: the categories on the left (BASICS; TRACK AND TRAINS; OBJECTS; MISSION, SAVING;
  GROUND; ARRIVALS, FACTORIES), and the pages of the one under the mouse on the right. Click a page to
  open it. Its title is its category, with its number (5 / 45). The arrows, `PgUp` / `PgDn` and the
  wheel turn the pages; **CONTENTS**, `Esc` or the right button go back to the contents.
  **To find something, just type a word** (or click the magnifier at the bottom right first). The
  field under the window shows it, and the help lists the pages that have every word you typed, best
  first, each with the line where the word is. It searches titles and text, in your language and in
  English, and does not mind capitals or accents. `Up` / `Down` and `Enter`, or a click, open a page
  with the words lit and underlined. `Esc` goes back to the list, and `Esc` there clears the search.

  ![The help's contents](img/help-contents-en.jpg)

  ![A page of the help](img/editor-help-en.jpg)

  The **menu button** opens the editor's menu with every command: **NEW MAP**, **LOAD MAP**, **SAVE
  MAP**, **EXPORT MAP**, **IMPORT MAP**, **RENAME OR DELETE**, **MISSION SETTINGS**, **MAP SIZE**,
  **GROUND PICTURES** *(test version)*, **PLAY THE SAVED MAP**, **UNDO**, **REDO**, **CHECK THE TRACK**, **MIRROR THE SELECTED**, **SAVE A MAP
  PICTURE**, **QUICK TEST, NO SAVE**, **BACK TO THE MENU**, **EXIT THE GAME**. The status line says what the
  one under the mouse does. `Esc` opens the menu too, when no panel is open and nothing is under way.

  **SAVE A MAP PICTURE** *(test version, and MIRROR THE SELECTED in this menu)* saves the whole map as one PNG picture, one pixel of the picture for one pixel of
  the map: the ground, the water, the rails and the objects as the editor shows them now (its light and
  time of day), without the editor's marks, the selection, the bar or the cursor. It is the map's
  preview: `maps\custom_maps\<map>\<map>.png` in the map's own folder, replaced each time (a map not saved yet goes
  to the game folder's `Screens` as `<map>-<date> <time>.png`). A box then says where it was saved and
  its size in pixels, or why it was not saved; the status line says it too. The map is
  drawn piece by piece for a moment; nothing on it changes, and it is not marked as changed. The picture is yours:
  **EXPORT MAP** leaves it out of the package (it is as large as the packed map itself).

  ![The editor's menu](img/editor-menu-en.jpg)

  Every editor window (the help, the menu, All objects, Vehicles, Train arrivals, a factory's panel)
  has the same **seven round buttons** down its left side, where the game's Esc menu has its own. From
  the top:
  - **Mission settings**;
  - **Undo**;
  - options - always dark here: the game's settings are in the main menu, or under `Esc` while the
    map runs with **QUICK TEST, NO SAVE**;
  - **help** on this window;
  - **the army** - a flag in that army's colour on this map. A click steps through AS IN THE MISSIONS,
    OURS, ENEMY, NEUTRAL, PIRATES, like the window's **ARMY** row (in Train arrivals, the **WHO**);
  - **back to the menu** - it asks first: whether to save your changes, or, with nothing to save,
    whether to go back;
  - **back to the map**.

  A dark button does nothing in that window; the one under the mouse is named beside it. The round
  socket at the bottom right holds the search's **magnifier** in All objects, Vehicles and the help.
  Train arrivals, a factory's panel and the menu have no search, so there it is grey and dim.

  A few objects of the game are two different things under one number, and All objects shows each
  as an object of its own, with its own picture and a name that says the thing first: the **White
  wall** and the **White picket fence** (VID 626), the **Platform ramp** and the **Platform stairs**
  (818), the **Round tower** and the **Golden spire** (816), the **Glass dome** and the **Round hall**
  (808), the **Mine annex** and the **Tower with stairs** (168), **Oil tank, standing** and **lying**
  (885), **Oil pipe, arch** and **zigzag** (632), **Blue bush, round** and **Blue hedge, square**
  (121), **Road post, short**, **obelisk**, **golden** and **tower** (871), **Sign: gear**, **red
  cross**, **tools** and **dollar** (887), the **Lava cone** and the **Lava pool** (801), and
  **Mushroom, purple**, **pink**, **yellow**, **red** and **green** (921) - so the search finds all
  of one thing by one word ("sign", "road post"). R and E, TURN: RANDOM, scattering, turning or mirroring a block
  keep each one what it is: a wall is never turned into a picket fence. The blue bushes and the road
  posts are decals as well, and the Decals tool's list shows their kinds the same way. A map stores them as before
  (the VID and its direction), so older maps and the missions open and save the same.

**A bigger editor.** **EDITOR INTERFACE**, in the game's settings under **INTERFACE SIZE**, makes the
editor's bar, rows, status line, hints, ? and menu buttons and every panel twice or three times as
big, apart from the game's own interface. The map stays as sharp as before. The sizes are offered as
for the game (twice from 1920 x 1080, three times from 2560 x 1440), and the change shows the next
time the editor is drawn. **QUICK TEST, NO SAVE** shows the game's bar at the game's size.

**Moving around.** Push the mouse to the screen edge, use the arrow keys, or drag with the middle
mouse button. On a map smaller than the window the view moves only at the window's very edge, not while the
mouse rests on the black beside the map or on the plates there.

**Zoom.** Over the map, the mouse wheel shows more of it (down to the whole map, where it fits) or
brings it closer (up to three times). The point under the cursor stays put, as in a mission. `Ctrl+0`
goes back to 100 %, and the status line says how far you are zoomed.

What the wheel used to do for the tools - turning, a brush's size, the Track tool's ramp, the
scatter's radius - is now Ctrl+wheel; the keys work as before, and Shift+wheel is the height (below). Over the bar and its
rows the wheel does nothing, and in an open panel (the help, the palette) it turns the pages.

*(test version)* If you would rather turn and size things with the plain wheel, open the Menu panel and click **WHEEL:
ZOOM** on the line of its title. It becomes **WHEEL: TOOL**: now the wheel turns, sizes the brush and sets
the ramp, and Ctrl+wheel zooms. Click it again to go back. The editor remembers your choice, and the status
line, the hints and the help pages then name the right gesture. The game itself (a mission, a quick test of
your map) zooms with the plain wheel either way.

**One rule for height** *(test version; in v0.2.14 Shift+wheel moves the selected object only)*. Shift+wheel and `PgUp` / `PgDn` change the height of what the tool works on,
whatever WHEEL: ZOOM / TOOL is set to, and `Home` puts it back: the selected object (a region: its level);
while placing, HEIGHT of the object to place, and of the decals the Decals brush lays; the Bridges tool's
height on top of the one chosen; the Track tool's ramp (the next rails climb or descend); a selected water's
level; the LEVEL of a new water of the Water and lava tool's RECTANGLE, as LEVEL `-` `+`. A notch of the wheel or a key moves an object 4
(`Shift+PgUp` 16) and a sheet 1 (`Shift+PgUp` 4). A plate beside it shows the height while it changes. The
Water tool's lake takes its level from the water there or the ground, so there the keys only say so (and
in a stroke Shift is the eraser: nothing changes). Paint, the gravel bed and Ground height have no height
of their own: Shift+wheel sizes their brush, as before. Ctrl+wheel stays the tool's own (a brush's size,
turning, the ramp).

The bar, the rows, the panels and the status line keep their size, and on the map everything works as
before. Zoomed out, the editor runs slower. **QUICK TEST, NO SAVE** starts at the game's own zoom, and
when you come back you get yours again.

**Your own textures** (the first mod support). Put pictures into `mods\textures\` in the game folder
(Setup makes it, with a note). **Paint the ground** then has them after the game's textures, behind
**OWN:**, in the order of their file names, each named by its file name.
- PNG, BMP or JPEG, from 8 x 8 to 1024 x 1024 pixels.
- At most 32 pictures, and 4 million pixels together (sixteen of 512 x 512, for example).
- A small picture repeats more often; 128 x 128 to 256 x 256 is about the game's scale.
- A picture is laid side by side as it is, every copy upright. For ground without seams, use one made
  to tile.
- The row's **TURN** (0, 90, 180, 270; also R and E) and **LAYING** (**SIDE BY SIDE** or **MIRRORED**)
  set how the chosen texture is laid, the game's own too (they start mirrored, as they always were).
- A PNG's transparency is kept: transparent parts leave the ground as it was, half-transparent ones
  blend with it.

The folder's `_README.txt`, in your game's language, says all this. Setup writes it again at every
update, but never touches your pictures.

A mod can bring textures too, in a `textures` folder of its own (`mods\<the mod>\textures\`). They come
after yours, named after the mod and the file (`grass-pack:grass.png`), and the hint by the cursor says
which mod a texture is from. With the launcher's **Mods** box off they are not there ([MODDING.md](MODDING.md)).

The editor reads the folder when it first needs the textures, so start the game again after adding
pictures. A picture it cannot take (broken, too small, too big, one too many) is left out: the row and
the status line say **LEFT OUT:** and how many, and `logs\LocoFix.log` says which and why.

What you paint goes into the map's own ground picture, so a saved or exported map shows it on any
computer, without your pictures. Use only pictures you have the right to use: your own, or ones whose
licence lets you put them into a map you share.

**The basic editing** (the Select tool, key 1):

| Action | How |
|---|---|
| select | click an object; a circle marks it. A car or unit is picked before other objects, and those before the rails; of them, the smallest under the cursor. The status line gives its place, x, y and the height z. *(test version)* What a click would take is drawn lighter under the cursor before you click, with its guns or turret; on the spot of the selected one, the next one there (a click there takes it). The Delete tool lights what it would delete, a train's or an arrival's TARGET: PICK... the target it would take. Only shown: never saved, not in undo, none in Run the level |
| move | drag it. Shift+arrows move it a pixel, Ctrl+Shift+arrows 8, for when the grid does not suit; a key held down is one undo. A car, a rail, a mine, a factory, a repair point and a semaphore keep to the track: drag those |
| turn | R / E or Ctrl+wheel |
| raise / lower | PgUp / PgDn by 4 (with Shift by 16, with Ctrl by 1), or Shift+wheel: from 512 below the ground to 400 above. Home puts it back on the ground. The status line shows its height above the ground |
| change its army | K (in v0.2.14: A): ours, enemy, neutral, pirates; the flags change colour. While placing, K sets the army of the next object; with several things selected, K changes them all |
| switch its activity *(test version)* | A on a car: that car's activity, Ctrl+A: its whole train's, as in the game (see "A train's activity, life and ammunition" below) |
| delete | Del (Shift+Del: a whole train). The Delete tool: click, or drag with the button held to delete everything the cursor passes over (one undo step); Shift+click deletes a whole section of track. The row above the bar is a filter: **TAKES** everything, or only the rails, the plants and decor, the buildings, the units and trains, the effects, or **THIS KIND** (Alt+click an object to choose it); **ARMY** keeps it to one side's units and buildings. The rest under the cursor stays |
| undo / redo | Ctrl+Z / Ctrl+Y, for every change; the last 500 steps are kept. *(test version:)* What was selected stays selected (anything the undo takes away drops out), so you can Ctrl+click one off and move the rest; what Del or Ctrl+X took away comes back selected |
| copy / paste / beside | Ctrl+C / Ctrl+V / Ctrl+D. Ctrl+V puts the copy where the cursor is. What you copy also goes to the Windows clipboard, so you can paste it in a second editor running next to this one, on another map: a fort with its guns, a frozen windmill, whatever you copied |
| cut *(test version)* | Ctrl+X: copies the selection as Ctrl+C does and deletes it as Del does, in one step (a car: its whole train, as the copy holds it). Nothing is cut when the copy would leave something out or the deletion would take more than was copied (train cars or money crates on the selected rails): the status line says why. Ctrl+V pastes it as after Ctrl+C (objects in a second editor too); Ctrl+Z brings it back selected |
| its panel | the right mouse button on it |

**Placing.** An object goes where you put it, over other objects too. Near a rail, a factory, a
repair point, a fort, a mining plant, a semaphore, a money crate, a wreck and the track's pirate
pieces snap onto the track the way the missions have them. The preview shows where, and the status
line says "onto the track". Hold **Shift**, or place it with no track near, and it stays where the
cursor is, turned as you chose (a factory, repair point or semaphore then gets no line).
A **mine** goes only onto a rail point.

Nothing can be placed in a **factory's door** (its middle): the factory deletes whatever stands there
when it builds a car.

A **flag** flies on a flagpole of its own, facing the wind like all the missions' flags. With Shift
over a flagpole or a station it goes onto it, replacing the flag there. R / E turn a pole's flag,
Shift+R / E a station's.

The **object's panel** (right button) has its army, turning, its height (lower, raise - 4 a click, 1 with Shift - on the ground)
and delete. Something whose picture moves - a windmill, a wind pump, an oil pump, a fountain, a flag -
also has **FROZEN**: set it to **YES** and it stands still, and **FRAME** `-` / `+` picks which picture of
its movement it shows. It stays like that in the game too, a broken pump or a mill with no wind, and
it can still be shot to pieces. A semaphore's panel also has its colour and its line. A fort, a mining plant or a citadel
has the gun in each socket: empty, a cannon or missiles. While the panel is open, the sockets are
numbered on the wall, and a click on a gun opens its host's panel. The right button elsewhere, or Esc,
closes it.

**KIND'S COLOUR** *(test version)* in the panel gives every object of that kind, of every army, a colour on this map: the
buildings stay the same buildings, only in another colour. **DARK STONE**, **ASH**, **SAND**, **RUST** and
**MOSS** are worked out from that kind's own colours, so each looks right on it; **OWN...** opens
**RED**, **GREEN** and **BLUE** with `-` / `+` (by 8 a click, with Shift held by 2; click the number to type one,
from -254 to +254), and **ALL**: **DARKER** / **LIGHTER**. **GAME'S** puts the game's
colour back. The colour shows at once, it is a step of Ctrl+Z, and it is saved in the map's script, so it is
there in Run the level and in the game, however the map is started - the grass, bushes, flowers and stones
of the Decals strip too. The colour darkens in the evening and at night the way the game's own
colours do. A unit or a flag wears its army's colour, so its panel says so instead; a map with its own
script (no editor block) shows the row but does not change it. The Track tool has the same choice for the
rails it lays: **COLOUR** in its row (see the Track tool).

**The time of day** *(test version)*. Above the music player at the top right are four buttons: **DAY**, **EVENING**,
**NIGHT** and **MORNING**. The map is always shown in the light of the one that is lit, and it is the
same setting as Mission settings > **WORLD** > **TIME OF DAY**, the time the mission starts at: change it in
either place and both show it, it is a step of Ctrl+Z, and it is saved with the map. The light is only how
the map looks: the map's picture, its colours and its baked shadows are saved the same whatever time you
work in. On a campaign's mission, or a map whose script is the author's own, the buttons only show that
light - the map keeps its own time, and the hint says so. The street lamps look as they will in the game at that
time: lit, with their light, at night, unlit by day, in the evening and in the morning. Each lamp stays the lamp you
placed - the map saves it as it is, and the game lights it when night falls.

How to recolour a building to dark stone: right-click one, click **DARK STONE** in **KIND'S COLOUR**,
then **NIGHT** at the top right to see it at night, and save the map.

In every panel (an object's, the Arrivals panel, a factory's) the status line at the top says what the
row under the mouse does. What you can click is in brackets, [LIKE THIS]; the other texts tell you
what a row is or what is set.

*(test version)* A number between `[-]` and `[+]` - a train's AREA radius or LIFE, a time or the
waves of an arrival, a factory's times and limits - can also be typed: click the number itself, type
the new one (a time as seconds, `90`, or as `1:30`) and press Enter. Esc leaves the number as it was,
and a click elsewhere takes what you typed. A number beyond what the row allows is set to its nearest
limit, and the status line says so. While you type, the editor's keys do nothing, and `Ctrl+Z` undoes
the number in one step, as it undoes a click on `[+]`.

![A fort's panel](img/editor-fort-panel-en.jpg)

## 6. Tutorial: your first mission

Let's make a small mission. The player's train arrives from past the west edge, and the player has a
factory and a repair point. The enemy has a fort with two guns on the line and a train on patrol. You
win when the enemy has no units left.

### 1. A new map

The editor starts on an empty 2048 x 1536 grass map. You can build the mission right on it and save
it under a name of your own (`Ctrl+S` asks for one the first time). For another ground or size, use
Menu button → **NEW MAP**:

![The New map dialog](img/new-map-en.jpg)

- **Name** - the map's name. It is also its folder in `maps\`: for `bridge_1` the map is
  `maps\bridge_1\bridge_1.map`. Up to 64 English letters, digits, spaces and the signs Windows allows
  in file names.
- **Ground** - *an empty map* of one texture (grass, sand, snow, rock ...: flat and bare, ready to
  paint on), *a meadow*, **FROM PICTURES** *(test version)* - a colour picture and a height picture of
  your own, asked next (see [the ground from pictures](#the-ground-from-pictures) below) -, or the
  terrain of one of the campaign's maps.
- **Size** - for an empty map or a meadow: from 512 to 4096 px each way, in steps of 256 (`-` and
  `+`), and at most 4096 x 3072 as a whole, so a wider map must be lower. Or a preset: 1024 x 768
  (small, like mission 1), 2048 x 1536 (most missions), 3072 x 2304 (big). The line under the presets
  warns you when a map is big (over 3072 x 2304 as a whole: save often while you paint it) or too
  big. Take 2048 x 1536 for a start.
- **Ground height** - for an empty map or a meadow: the height of the whole ground at the start, from 0
  to 200 (`-` and `+` by 10). 70 is what the missions' plains have and what you get if you leave it.
  Start higher when you want to dig valleys, rivers and deep lakes, lower when the map is mostly hills
  you will raise. The top of the map is hidden by about as much in the game, so do not go higher than
  you need.

Press OK and the editor opens the new map. It already has a mission script and texts made from the
template; you will fill them in at step 10. If you delete the hidden folder `maps\template`, the game puts its
files back by itself the next time it starts or you make a new map. Only `template.map` waits for the next update,
and the editor works without it.

**MAP SIZE** in the menu changes the size later. A smaller map loses the ground and the objects past
its new edge; the track may go on 300 px further, out of sight.

#### The ground from pictures

*(test version)* Menu → **GROUND PICTURES** → **Import ground...** makes the ground of the open map
from two pictures you made in another program (help page 64); **Export ground...** writes this map's
ground as those two pictures, to change them elsewhere and bring them back.

- **Colour picture** - the size of the map in pixels (an exported one is). PNG, BMP, JPEG, GIF, TIFF and
  what else Windows opens. **The colour picture is**: *FROM ABOVE* - each pixel the colour of the ground
  at that point, unlit (what a texture artist paints); the editor lights it by the slopes as it lights its
  own ground - or *AS SEEN* - the picture as the game shows it, lit and with the hills drawn upward, as
  *AS SEEN* exports it.
- **Height picture** - grey, the size of the map (each 8 x 8 px square is one cell of the ground) or one
  pixel a cell (a 2048 x 1536 map: 256 x 192). **Level 0 at grey** and **Grey a level** turn grey into the
  ground's levels, 0 to 400 (the missions' plains lie at about 70). Left as the picture brings them: an
  exported picture's own, else 0 and 1 for an 8-bit picture (black level 0, white 255) and 0 and 164 for a
  16-bit one.
- The box under them says, before you press OK, what will happen: the levels from lowest to highest, how
  many cells would go past 0 or 400 (they stop there), whether the track keeps its cells (as the Ground
  height tool's **TRACK: NOT COVERED**), and how much memory its undo takes. A picture of the wrong size,
  a damaged file or a floating-point picture is refused with the reason; nothing is stretched.

The import is one step: `Ctrl+Z` takes it back. The objects, the track and the regions stay where they
are and stand on the new ground as after the Ground height tool; the waters keep their level. The map is
saved as any map (nothing else is needed to open it). **NEW MAP** with the ground **FROM PICTURES** makes
a new map of the colour picture's size (512 to 4096 px a side in steps of 256) and imports both pictures
on it.

**Export ground...** asks before it replaces anything: when the colour picture or the height picture is
there already (pictures you imported under those names, for one), it names both and asks once.

### 2. Paint the ground

Pick **Paint the ground** in the strip. Its row above the bar has:
- the textures, taken from the campaign's maps: grass, light grass, forest floor, sand, desert, snow,
  ice, rock, dark rock, lava, swamp, lake bed, lawn, lush grass, tall grass, dry grass, autumn grass,
  dry scrub, bog, flagstones, dry clay, scree, snowdrift (the name shows under the mouse);
- the meadow, the ground of a new *meadow* map: it never repeats and meets that ground without a
  seam. It has no TURN or LAYING;
- your own, if you added any (see [your own textures](#5-the-map-editor)). `[` and `]` pick them too;
- **SIZE** (8 - 200 px; Ctrl+wheel too), **STRENGTH** (how much one pass covers: lower it to blend
  textures) and **EDGE**, soft or hard.

*(test version)* Every number in the rows above the bar (here SIZE and STRENGTH; elsewhere GRID, HEIGHT, SPACING, the Track tool's
COLOUR...) can be typed: click it, type the digits, Enter (Esc leaves it as it was); **-** and **+** move it by the
row's step, with Shift by 1.

Paint by dragging with the left button. The right button (or Shift+drag) puts the original picture
back, all of it in one pass: EDGE and STRENGTH are for painting only. Alt+click takes the texture under the cursor, also from a picture painted and saved before. A
stroke begun on the map goes on under the bar until you let go.

Paint a sand path where the track will run, and some patches of other textures. The painted picture
is saved with the map.

### 3. Water, swamp, lava

*(test version: this whole step - SHAPE, BED, EFFECTS, ERASER, waters as things of the map. In v0.2.14 the tool
has KIND and SIZE only, its eraser leaves dry ground, sheets of water are laid with the Region tool's
MAKES and the Region of light water in All objects, and a lake is raised by moving its region.)*

Pick **Water and lava** in the strip. Its row has **KIND** (light water, dark water, swamp, swamp 2,
lava; `W` cycles them), **SHAPE** (BRUSH or RECTANGLE, `S` switches) and, for the brush, **SIZE** and **BED**
(ON, the default, paints the kind's bed - sand under light and dark water, the swamp's mud, forest floor under
swamp 2, the lava's orange under lava - under the brush, never below the map's bottom line; OFF leaves
the ground's own colours under the water; beside the buttons a tile of the texture the bed of the chosen kind is
painted with, framed while ON and dimmed while OFF - its tip names it). With the brush, drag to lay it: the tool lowers the ground into a basin with a
shore, lays the surface and adds its effects (circles on the water, bubbles, lava eruptions) and a
region where explosions splash. The brush's row **EFFECTS** decides the effects: ON (the default) adds them,
OFF lays the water without them. Effects already on the map stay either way - the eraser takes them with their
water, or select their cyan marks and press `Del`. RECTANGLE and THE WHOLE MAP never add effects.
The game draws water in 128 px squares, one kind to a square. Another kind's water in a square changes
to the new kind once you have painted over it there, in one stroke or several, until less than about
32 x 32 px of it still shows. Until then it stays as it was, and the status line says so: nothing changes
in that square - the ground there is not dug and your water ends at the square's straight edge - until you
have painted over enough of the other water there. The squares
that will change are outlined first. Where two waters lie over one place, the higher one is the one
you see.

The right button or Shift+drag takes any water away. What else it does is the brush's row **ERASER**:
- **WATER ONLY** (the default) takes only the water and leaves the ground as it is now - the basin, its bed and
  whatever you shaped there since. As the game draws water in whole 128 px squares, a square's water goes when the
  brush has gone over nearly all of it (less than about 32 x 32 px left past the brush); a square the brush crossed
  only in part keeps its water. To make a lake smaller along a curve, raise its shore with the Ground height tool.
- **GROUND BACK TOO** gives back the ground that was there before the lake, its height and its textures (the bed
  goes too), its edge as soft as the brush's, also after the map was saved and loaded again: the editor keeps
  that ground in a small file next to the map (`<name>.lakes`), which goes with the map when you export,
  rename or zip it. On a map saved by an older version, and on a mission's own lakes, it leaves dry
  ground as high as the land around, coloured like the ground nearby.

Either way a square's effects (circles, bubbles, eruptions) go with its water, and the water's splash region and
its fog shrink to what is left of it (and go with the last of it). Water laid with RECTANGLE lies
over the ground, so there it takes only those squares away and leaves the ground as it is.

The brush lays a kind of water at one level on a map, as in the missions - but a stroke begun on a water you
changed (moved, raised, pasted, split, or laid with RECTANGLE) paints into that water, at its own level, and keeps it
one water apart from the others. The eraser takes such a water square by square as any other. An infantry robot that
walks into lava, where it covers the ground, dies there. Water harms nobody unless a map's script says
so (missions 11, 16 and 17 do).

**A water as one thing** (help page 55). With **Select**, click a lake, a lava pit or a sheet where no
object stands: the whole water is selected - its surface, its effects and its splash region - and its
outline is drawn. Click again on the same spot for the water under it. Lakes of one kind whose 128 px squares
touch, even at a corner, are one water: selected, moved or deleted together. When the water you see of
them does not meet, its panel has **PARTS** with **SPLIT**: each part becomes a water of its own (nothing
moves; one undo step).
- Drag the selected water to move it at its level (past the map's edge too); a drag that starts on a
  water not selected draws a selection box, as before. Shift+arrows nudge it a pixel (Ctrl+Shift: 8).
- `PgUp` / `PgDn` or Shift+wheel change its level by 1 (Shift+PgUp: 4); `Home` puts it just over the
  ground under its middle. Water shows only where the ground is lower than its level: a lake dug into
  flat ground and moved away lies under the ground there (the hollow stays where it was dug). Its outline
  then turns red and the status line says so - `Home` brings it up.
- `Del`, or a click of the Delete tool, deletes it; the hollow in the ground stays. A Delete drag that
  starts on a water takes every water it passes over; one that starts elsewhere leaves them.
- Ctrl+C / Ctrl+V / Ctrl+D copy it, in this editor. *(test version:)* Ctrl+X cuts it (copies it and takes it away).
- The right button opens its panel: **LEVEL**, **KIND** (the same water made of another kind, its effects
  and splashes with it), **FOG** (NONE, UNDER WATER - the mist of mission 5 under the surface -, MIST, DUST,
  HAZE, GLOW, set around its level; **FOG LOOK** lightens or darkens), **SPLASH** (its splash region; one
  that stands apart from it can be taken back), **TILES**, **COPY** and **DELETE**.
- **TILES** (help page 67). On a region's water - one rectangle of light water, as in missions 1 and 5 or
  copied from them - **TO TILES** makes it light-water tiles at its level over the squares its picture shows,
  after a question that counts them, the squares left out (another water's, past the map's edge) and the
  units whose drowning changes; its fog stays. From then on it is a water like any other. On a water of tiles,
  **ADD / TEAR OFF** puts the Water and lava tool on that water alone: the left button adds the free squares
  the cursor goes over (at its level, on its grid), the right button takes its squares off; under the
  cursor a green square shows what the left button adds, a red one what the right button takes. Each drag is
  one undo step; Shift+drag still takes a rectangle of it. Another tool or `S` ends it.

  ![A selected lake and its panel](img/water-panel-en.jpg)

Every change is one undo step. The Water and lava tool's row lists the map's **WATERS**: click one to
select it and look at it. A water you changed keeps its own level and stays apart from a lake of its
kind beside it; the rising water's sheet leaves it alone. A map whose waters you do
not touch is saved exactly as before. If people or creatures stand in a water's splash region, that
region stays where it was as their walking area and the water gets a new region of its own - the
status line says so. Where two waters overlap, both show where the ground is lower than both; the
higher does not hide the lower yet.

The second way is the missions' own (help page 32): **SHAPE: RECTANGLE** lays the kind as a flat sheet
over the 128 px squares of a rectangle, with straight edges, no shore and no effects - for a pool, a
flooded field or lava in a pit.
- A drag begun on water of that kind grows that water, at its level; begun elsewhere, it makes a new
  water just over the ground under it, or at the row's **LEVEL** `-` `+` (`PgUp` / `PgDn`, Shift+wheel;
  `Home` or NEW: just over the ground again). The squares it lays are shown while you drag; squares another
  water already holds are framed in red and left as they are (the status line counts them).
- Shift+drag or the right button takes the kind's squares in the rectangle away.
- **THE WHOLE MAP** lays it everywhere there is no water yet, under the ground (or at LEVEL).

Until 2026-12-17 the **Region** tool's row MAKES laid such sheets, and All objects had a **Region of light
water**; both are gone - the Region tool makes regions only. A region of light water already on a map is
a water: select it as any other.

The sheet only shows where the ground is lower than its level. For a lake or a lava pit, lower the
ground under it with Ground height (keep the sheet 5 levels or more under the ground where it must
not show), or raise the sheet to flood the land. A map's script can raise and lower it during the
game, as mission 15's flood does; Mission settings' **Rising water** writes that for you (step 10).

The **Ground height** tool shapes the ground. Its row above the bar has:
- the mode: **RAISE/LOWER** (the left button raises, the right one lowers), **FLATTEN**, **SMOOTH**,
  **RAMP** (drag from one point to another for an even slope between their levels, e.g. a driveway up
  to a plateau) and **ROUGH** (a slight random unevenness). `M` steps through the modes;
- **SIZE** (Ctrl+wheel too), **STRENGTH** (how fast it works) and **EDGE**, soft or hard (hard for
  cliffs and plateaus);
- **REPAIR MAP**, a button (below).

**REPAIR MAP** *(test version)* changes no height, no colour and no object. The ground's picture knows how high each of its
points is, so water and objects show in front of it or behind it; older editors could leave patches of
it off the ground - water showing on dry land, a rim of stray pixels where a lake was taken away, or
land hiding a lake for good. One click puts every such pixel of the whole map right, and the status
line says how many; one undo takes it back. It leaves a lake's bed and shore, and the hills drawn into
the picture of a mission's own ground when the map was begun on one (it compares the map with that
mission's picture); what it cannot tell apart it leaves, and says so.

Shift flattens and Ctrl smooths for one stroke, without changing the mode. The brush keeps working
while you hold it still, and the status line always shows the level under the cursor.
**FLATTEN** takes the level where the stroke begins: begin on the track for a plateau at the track's
level, or Alt+click first to take a level.

While the tool is chosen, contour lines every 4 levels show the heights; `H` shows them with any tool.
The ground's picture follows: a hill shows shaded and hides what stands behind it, in the editor and
in the game. The picture is saved with the map (on a campaign terrain it becomes the map's own).

Objects stay on the ground. The tool leaves the track and the ground beside it alone (the row's
**TRACK: NOT COVERED**), so rails stay in sight in a cutting. **COVERED** lets the brush change them
too, and the ground may then go over the rails.

An object can also stand higher or lower: select it and press `PgUp` / `PgDn` (or Shift+wheel, or
HEIGHT in its panel), from 512 below the ground (sunk into it) to 400 above. `Home` puts it back on
the ground. Train cars and rails stay on the track. A few units and guns are always put on the ground
by the game itself; the status line tells you so.

### 4. The main line

Pick **Track** (key 3).
1. Click to start a section: at the end of a rail on the map, in the middle of a straight rail, or
   anywhere.
2. Click again to lay it toward the cursor. Near the start you get **one rail**; farther away, a whole
   **run** of straight rails and curves. That click also ends the section.
3. The next click starts a new section. Click within 20 px of a rail's end to go on from it, so going
   on is just one more click.

The right button (or Esc) cancels a section you started. A click of the mouse wheel deletes the rail
under the cursor (Ctrl+Z puts it back).

The preview always shows the rails the click will lay, and the tool lays what you click: over other
track, across its joints, a dead end, a sharp turn. It only refuses a 7th rail at one point (the game
allows 6): the ends turn **red** and the status line says so. A rail that already lies exactly there is
not laid a second time (the status line says how many were there already).

**When the run goes another way than you meant.** Between the same two clicks there are often several
ways with as many rails: turn first and run straight after, or the other way round, or take the other
curve. While a section is under way, **R** shows the next of them in the preview and **E** the one
before; the status line says "way 2 of 3". The click lays the way you see. When the first way would
end at a rail without joining it and another joins it there, that one comes first.

Good to know about track:
- One step is 71 x 50 px, or half of that (the rails' lattice).
- A turn goes through a **curve**: a straight rail does not join a diagonal directly. A sharper turn is
  laid, but trains reverse there.
- A **junction**: start a new line at a point of an existing line. A branch is a straight rail and a
  curve with the same middle - a **Y junction**, like in the missions.
- A **crossing**: lay a line on across any track, also across the point where two of its rails meet.
  Trains cross there but cannot turn onto the other track. Help page 23 explains the lattice.
- **A branch half a rail along**: click the middle of a straight rail to start there. The new line goes
  on along that rail either way, or curves off it, and joins it - the game links a rail that starts at
  another's middle in its direction.
- **Lines side by side.** Lines can lie one step of the lattice apart: 25 px between east-west lines,
  35.5 px between north-south ones, about 20 px between diagonals. At that spacing no crossover fits on
  a straight stretch: going over to the next line takes two curves (one to leave, one to come back to
  the same heading), and two curves shift a line by two steps (50 px east-west, 71 px north-south, about 41 px on a diagonal). Where the lines turn, one curve
  is enough: start it on the outer line half a rail before the bend (the middle of its rail) and end it
  on the inner line's diagonal, or lay the inner line's diagonal on past the bend and curve off its
  middle onto the outer line. Two steps apart, a crossover fits anywhere.

**Joints.** Two rails join only where their ends meet, pointing opposite ways, at the same height. So
track can look joined and not be.

In the Track tool every end of track has a small **yellow** mark: a siding, or a line going on past the
edge. A **red** mark shows where track looks joined but is not, or where trains can only turn round:
an end a few px short of another rail, rails meeting at two heights or at an angle, a V (two rails from
one point with nothing going on), an end that only touches another rail's side. The marks show where
trains will really go on when the map runs, not just how the track looks. The third status line
counts them.

While you lay a line, the preview's end is **green** where the click joins the track, and **orange**
where it stops at a rail without joining it; the status line says why.
**SNAP: ON** in the row (the default) lays such a click's last rails again, so that the end meets a rail
end nearby - or the middle of a straight rail, going along it - and joins it; the preview shows this. It
aims only at the rail end you point at (or one about as near the cursor), never at the line beside it, and
a click right on a rail joins it even when the run would end just beside it.
**OFF** lays the rails exactly as clicked, for tracks meant to stay apart.

The words beside the cursor in the Track tool keep off the track: they take a side of the cursor where
they cover no rails, and stay away where every side has some (the status line says the same).

Menu → **CHECK THE TRACK** takes you through the places to look at, one by one. The camera goes to
each, with a yellow ring round it and a line saying what is wrong. `J` goes to the next, `Shift+J` to
the one before, and `Esc` when you are done. When there is nothing to look at, a box in the middle of
the screen says the track is fine. Help page 33 sums it up. It first brings back any rails that the
ground's picture covers (only their sleepers' ends showing): the picture goes down under them, one undo.
The editor does the same by itself after you lay track, shape the ground or lay water near rails.
*(test version)* It also tells you about a one-way line with no track joining its two ends and an arrival whose entry
has no track, and takes the camera to the first one: the game leaves such a line or arrival out (it
does not come, and the level starts as usual). Lay the track there, or delete the line or the arrival;
saving the map says so in the status line too.
*(test version)* A rail end that joins another rail in its middle, not at an end (a branch off the middle of a
straight or a curve), is a switch for the game, and trains pass it. The Track tool says so while you lay such a
line ("joins a rail in its middle"), shows a small green diamond there, and **CHECK THE TRACK** lists it after
the faults as a notice, not as something wrong. An end on the **centre of a curve** joins it only because of
the order the rails were laid in: the editor keeps that order when it saves, but deleting and putting back the
curve, or saving the map in an older version of the editor, loses the join. The Track tool's dot is orange for it,
with a small orange mark, and **CHECK THE TRACK** lists it as a notice. A join at a rail's end holds always. If
such a join was lost (a save in an older version), CHECK THE TRACK lists the near miss and says to delete that end's
rail and lay it again - it then joins.

Now lay the main line the way the missions do: from **past the west edge** (scroll out over the grid)
across the map, so trains come and go out of sight. Then make a spur for the factory: a branch off the
line through a Y, and a straight piece ending in a **dead end**.

The Track tool's row starts with its two modes, **LAY TRACK** and **PAINT BED** (below). LAY TRACK has
two choices, each shown as pictures:
- **RAIL** - the rails themselves: plain, swamp (thin rails without sleepers) or ice (rails on light
  trestles), whole or destroyed;
- **UNDER IT** - what goes under them: nothing, a gravel bed (meadow, ice, volcanic, desert), the
  swamp's wooden supports, or a bridge (arched, brick arch or span).

The two mix freely (plain rails on the supports, bare swamp rails, swamp rails on a bed), and the
pictures and the preview show what you get.

After RAIL comes **COLOUR** *(test version)*: the colour of the rails chosen there, as small squares - the game's own and
the ready colours (dark stone, ash, sand, rust, moss; the mouse over a square names it), the one in use
framed - and **OWN...**, which opens red, green and blue with `-` / `+`. It is the same setting as
**KIND'S COLOUR** in a laid rail's panel: every rail of that kind on the map takes it, both places always
show the same, and the RAIL pictures show each kind in its colour.
A line on the supports stands above the ground, like the swamp lines in the missions; started over
water, it stands above the water.
Click the end of a rail to go on from it: the tool lays what you have chosen, whatever the track you
join is made of.

With a bridge under the rails, its pieces go end to end under the straight stretches, with the rails
on the deck. Curves and ramps get no bridge (the status line says how many). The row then also shows
the bridge's **HEIGHT**, as in the Bridges tool: at the track's level, the bridge shows where a valley
or water lies under it. The rails and their bridge are one undo.

`V` steps through the six usual kinds (plain on a bed, swamp on the supports, ice, and the destroyed
ones); the status line names the result. `B` switches the gravel bed under new rails on and off,
keeping its kind.

**Ramps.** `PgUp` / `PgDn`, Shift+wheel or Ctrl+wheel make every rail you lay climb or descend a step after
the one before, until you change it; the row shows which, and a plate at the line's end the level the next
rail reaches. Use it for ramps onto higher ground: each ramp is 11
levels, and the status line shows the level.

Rails on the ground keep the ground just below them, so a hill in their way is cut down. A ramp or a
raised line leaves the ground as it was and stands on its gravel bed, which looks like an embankment.
To raise the ground under climbing rails instead, set the row's **GROUND UNDER RISING RAILS** (or `G`)
to **SOFT** or **HARD**, for a wide or a short slope (one undo with the rail).

For a line on a hill, lay it up its ramps first, then raise the ground around the top and flatten it,
starting the stroke on the track.

To remove a rail, click it with the mouse wheel, press Del, or use the Delete tool; Shift+click with
the Delete tool removes a whole section.

**The gravel bed.** The bed is an object of the game under each rail, as most missions have it. New
track gets the bed chosen in the Track row's **UNDER IT** (meadow, ice, volcanic, desert or none; `B`
switches it on and off).
To swap the bed of track already laid (the meadow one for the volcanic, say), choose **Track** →
**MODE: PAINT BED** → **LAYS: OBJECTS**. Pick a bed picture in the row and drag along the rails: the
rails the brush reaches (dots show them) get the new bed. To take the bed away, pick **NONE**, the
first choice of **KIND**, and drag along the rails (the dots turn red): the beds under the brush go, so
a stretch of track is left without a bed. A drag with the right button (or Shift) does the same
whatever kind is chosen; one drag is one undo. **UNDER THE WHOLE TRACK** swaps every rail's bed at once,
or with NONE takes them all away. Nothing is dropped loose on the ground, and the ground's picture is
not touched. **LEVEL THE GROUND UNDER IT** puts the ground under every rail at the rails' level, a little
wider than the track, as new track gets it: a bed whose edge looks torn or sticks out at the bends is
even after it. One undo. If taking away finds nothing, the bed there is painted into the ground: take it away with
**LAYS: BAND**.

A gravel bed picked in the palette (the **Railway** theme) or in the Decals strip is a decoration like
any other (see "Decorate"). Paint the ground paints textures only.

**LAYS: BAND** is something else. It paints a band of gravel into the ground's picture under the rails
the brush goes over, as three missions did instead of laying objects. It has **KIND**, **WIDTH** (28
px, as in the missions), **SIZE**, **STRENGTH** and **EDGE**. The band follows curves, switches and
ramps, and leaves the rails' bed objects alone. The right button, or a drag with **NONE** chosen, puts
the original picture back, Alt+click takes the kind, and **UNDER THE WHOLE TRACK** paints it under
every rail of the map at once (with NONE, it brings the original back under all of them). A stroke is
one undo.

![The gravel bed under a junction](img/paint-bed-en.jpg)

### 5. Train arrivals

**Train arrivals**, in the strip, opens a panel with the trains that come onto the map during the
mission: the player's train at the start, reinforcements, enemy waves. It lists them, each in two
lines of plain words ("1. OURS, ENTRY 1: Engine + CARS: 1", "AT THE START, ONCE"). Click one to open
it. **COPY n** and **DELETE n** act on the one you opened last.

To add an arrival *(test version; in v0.2.14 + NEW makes a new arrival at once)*:
1. Press **+ NEW**. The window steps aside and the map waits for the entry.
2. Click the rail point of its entry, on the line past the edge. (Esc or the right button go back and
   add nothing.)
3. The authors' trains come up: click one, or **ITS OWN CARS...** to put the train together car by car.
4. The arrival is on the list - a train of ours, at the start, once. Open it to change who comes,
   when, how often and what it does. Ctrl+Z takes it away again.

*(test version)* Opening this panel, Mission settings, a factory's panel, the Menu, the Help or Check the track puts
down the object you were placing: the bar goes back to Select, and you pick the object again when you
need it.

![The Arrivals list](img/arrivals-en.jpg)

An arrival has one setting to a row. A new one starts as a train of ours that drives to a point.

- **WHO** - ours, the enemy, the neutrals or the pirates.
- **CARS** - in the train's order. On the left, for the whole train: **+ CAR** adds a car at the end
  from the Vehicles palette, **TEMPLATE...** lists the authors' trains by name. Click a car to choose it
  (again: none). On the right, for that car: **< n >** moves it (n is its place), **+ AFTER** adds one
  right after it, **REMOVE** takes it away. Both sides show at once. Hold a car (or **+ CAR**, **+
  AFTER**) down and the units open above it; let go on one to put it in that car's place, or add it.
  The locomotive may stand anywhere in the train.
- **ENTRY** - press **PICK**, then click the main line **past the west edge**, at least two cars from
  the end of the track. The train is made there, car behind car, and sets off once it is whole. With
  no lights at the entry, the whole train lies behind it.
- **WHEN** - **AT THE START**, **AFTER** a time, **WHEN THE PLAYER HAS NO TRAIN** or **WHEN THE PLAYER
  PAYS** an amount. The last two can also wait **NOT BEFORE** a time. *(test version)* On a map whose car to bring
  leaves its cargo (WIN CONDITIONS, **BRING A CAR**: **WHEN DESTROYED** - **IT LIES**) there is also **WHEN THE CARGO IS
  DROPPED**: the arrival comes once each time the cargo is dropped (**EACH TIME**).
- **REPEAT** - **ONCE**, a number of **TIMES** or **WITHOUT END**, **EVERY** so many seconds.
- **THEN** - ours, the neutrals' and the pirates' train **STAYS**, **DRIVES TO A POINT** or **PATROLS**
  between two points. The enemy's **ATTACKS**, **GUARDS A POINT** or **PATROLS**, done by the game's
  AI. **PICK** the points on the track, off the main line. *(test version)* With the cargo on the map, any army's
  train may also **TAKE THE CARGO**: it drives to where the cargo lies and takes it if it has a
  repair car with a mine. If someone else takes it first, the enemy's train goes to the AI to
  attack and the others' stop.
- **MESSAGE**, top right: **YES** or **NO** ("reinforcements have arrived", for ours and the enemy's).

If something is wrong, the strip above the title names it, with a button that mends it:
- no entry yet: **PICK THE ENTRY**;
- no lights at the entry: **PUT LIGHTS**. It puts a pair of posts at the first spot inside the map,
  with their line, which pushes the train in. As in the missions, the entry's line and its lights are
  one thing;
- lights on the way in, but no line to them: **LINE TO THE LIGHTS**;
- no locomotive in the train, or no point.

A wave waits while a train stands on its entry's own track *(test version; in v0.2.14 any train near
the entry holds it)* - a train on a neighbouring line does not hold it, so
two arrivals at the start on two parallel entries come together. A map saved before 2026-12-10 still waits for
any train near the entry until you save it again in the editor.

The arrow at the bottom left, Esc or the right button take you back to the list. Click an entry or a
point on the map to open its arrival. Drag an entry along the track with the Select tool, and every
arrival from it comes from where you let go. Ctrl+Z undoes every change.

Maps made with an older version keep their reinforcements and the enemy's start trains in their
script, shown as marks on the track (a click opens this panel), until you press **CONVERT TO
ARRIVALS** here. The start trains then stand on the map as trains with their orders (patrol or
attack), to edit like any train.

### 6. The factory, the repair point, one-way lines and semaphores

**Factory** (key 5) and **Repair point** (key 6) go where the authors put them, and the preview shows
where. Away from the track, or with Shift, they stay where the cursor is, without a line.

- Put a **factory** at the **dead end of a spur**, facing the way out. It comes with its **exit line**:
  a one-way line along the spur (built cars appear in the factory and are pushed out) and a red
  semaphore at it.
- Put a **repair point** on a **straight piece** of track, lying along it like a gate. It comes with a
  one-way line through it (trains are pushed through and every car is repaired) and its semaphores.
  `R` or `E`, or **TURN: ROUND** in its panel, turns it round on its leg. The line then runs the other
  way and the semaphores swap places.

Drag one and it moves, with its line and semaphores, to the nearest right place (away from the track,
or with Shift, it stays where you drop it). Delete it, and its line and semaphores go too.

The building's own semaphores are those at the ends of its line, one of its colour at each end facing
its trains, also one you moved closer or along the line, and in a map loaded from a file. Any other
(moved far away, another colour, turned the other way, a second one at the same end) is not the
building's and stays where you put it.

The building's own line is the one the editor made for it, or else a line that runs through it: one
leaving the factory from its dead end (say its exit line with the end dragged onto the other branch at
a switch, so its trains leave that way), or one over the repair point's track. Such a line counts as
the building's in play (its trains, its capture), but moving or deleting the building leaves it where
it is, with its semaphores, and the building gets no second line there. A line's panel says
**BUILDING'S: YES / NO** (`B`); NO makes it a line of no building at all.

In a mission opened as it is, the lines belong to the mission's script: moving a building changes no
line and no semaphore. Save the mission under a new name first.

A **blocker** (the buffer stop, in the RAILWAY group of All objects) is placed freely and turned with
R / E like any object. Set it at the end of a track yourself.

**One-way lines** (**Push line**, key 4). No train may enter a one-way line against its direction. The
missions use them at the entry onto the map, the exit, the factories and the repair points.
Click its beginning and its end on the track. On the map a line has a bar at its beginning and arrows
the way it runs; the mouse over it tells what it does. A train you place inside a line facing against
it is turned round when the level starts; if the line pushes, the train is pushed to the line's end and
takes no orders while it is pushed. Place trains outside the lines, or facing the way they run.

Click a line's bar or arrow to select it (in the Select tool too; the right button opens its panel).
The status line names its beginning, its end and what it does. Then `T` switches pushing on or off,
`R` turns it round, `S` puts its semaphores, `B` makes it its building's or no building's, and Del
deletes it.

Drag a line's bar or arrow to move that end to another point of the track; its semaphores go with it.
If no track leads to that point from the other end, the line stays as it was.

Make two lines:
- the **map's entry**: from the main line's end past the edge onto the map, pushing on. If the
  arrival's **PUT LIGHTS** (step 5) made it, it is there already;
- the **map's exit** at the other end: short, pointing into the map, pushing off, so that no train
  drives off the map.

**Semaphores** (keys 8 green, 9 red) are only signs: they show the way of the one-way lines. As in the
missions, a semaphore stands beside the track, to the right of the trains it faces.
- It goes on the side of the track you point at (`R` / `E` or Ctrl+wheel: the other side).
- On a placed one, `R` / `E` turn it round: it goes across the track, to face the trains of the other
  way. The status line and its panel (FOR TRAINS) say whose it is.
- `T` switches its colour.

A semaphore you place gets its own one-way line at once, as the missions' semaphores have them, and
the preview shows it. A **green** one lets the trains it faces in: its line comes from them and pushes
them past it (the preview draws that way in green). A **red** one stops them at it: its line comes
from behind it, and they may not go against it (a short red mark in front of it).
A green and a red one across the track from each other share one line - the map's entry, if you put
them where the main line comes in.

Turning it round, `T` or moving it changes the line; deleting it deletes the line, unless the other of
a pair still has it. One put at an end of another line belongs to that line and gets none. `L` (green)
and `Shift+L` (red) give a selected semaphore its own line all the same, and its panel's LINE row
takes it away (NONE).

**What a factory builds.** Right-click a factory and choose **WHAT IT BUILDS...**. For your factory,
and for a neutral one (whose list becomes yours once you capture it), click the units it may build.
They keep the game's order and keys F1-F12, [ and ]. For the unit you clicked last, **IN THE LIST**
sets from when (at the start or after a time), and **AT MOST** how many of them the player may have.
*(test version)* With mods a factory can offer more cars than its two rows of 9 cells. The list then shows
one page and says which part above it ("1-18 OF 32"). The arrows in the button bar, or the wheel over the
cells, turn the pages.

In the game, the factory's panel shows it. A car with a limit has a counter in its icon's bottom-left
corner (`1/2`: one of the two allowed is on the map or in a factory's queue), and at the limit it is
grey. A car that comes later stands after the others, grey, with the time left (`1:30`). The mouse
tip over it says the same in words.

**What a factory builds by the script - its plan.** The enemy's factory lists the trains its AI builds
(only the enemy has an AI). Yours, a neutral one or a pirate one has a second tab, **TRAINS IT
BUILDS**, with the trains the map's script orders it to build. A list, and a screen for each train,
like the Arrivals panel:
- **TRAIN** - its cars in order (the locomotive anywhere), **+ CAR**, and **TEMPLATE...** for the
  authors' trains;
- **WHEN** - **AT** a time, **AFTER ANOTHER** (so long after the train before it in the list is made),
  or **WHILE** a condition holds, e.g. the player has fewer trains than n, not before a time;
- **REPEAT** - once, n times or without end, every so long: **AFTER THE LAST IS MADE** or after **ITS
  LOSS**;
- **THEN** - the enemy's train attacks, guards a point or patrols; the others' stay, drive to a point
  or patrol.

A train of yours, the neutrals' or the pirates' is built car by car, when the factory is free and its
side has the money for the next car (the price is under each), whatever the factory's list. It is
built only while no train stands on the factory's **exit** (its exit line, or just past its end, where
the new train comes out); the list then says **A TRAIN ON ITS EXIT: THE PLAN WAITS**. Trains parked
beside the factory do not hold it up. A map saved before v0.2.13 keeps its old script, which waited
while any train stood near the factory, until you save it again in the editor.
The enemy builds one train at a time, while fewer of its trains attack than **AI...** allows.

**AI...** has the authors' other settings for the enemy, one line each: whether a lost start train is
built again and after how long, the start trains' raids, when raids begin and how long they last, the
clever attack, and whether its guns fire at neutral trains (**NEUTRAL TRAINS: FIRES**, **ONLY WHEN
HIT** or **NEVER**; *test version: NEVER, the ENEMY page and a train's own value - in v0.2.14 only
FIRES and ONLY WHEN HIT, in the AI... window*). FIRES: on their own, at any neutral train in range. ONLY WHEN HIT (the default): only
once a fight between them has begun - its shell hit an armed neutral, which answers. NEVER: not at all, not
even at a neutral train that fires at it; an explosion beside a neutral train still damages it. That
setting is also on the **ENEMY** page of Mission settings, so a map without an enemy factory has it too; it
is one setting, shown in both places. A single neutral train can have its own in the map's place: the panel
of any of its cars (right click) has **THE ENEMY: AS MAP / FIRES / ONLY WHEN HIT / NEVER**, one value for the
whole train - a convoy the enemy never touches on a map where it fires at the others, or the one train it
hunts. A train built again in a factory after it was lost has the map's value.

![The ENEMY page of Mission settings, NEUTRAL TRAINS: NEVER](img/mission-enemy-en.jpg)

On a map that does not run arrivals, a plan's train can only come **AT** a time, and only once. An
older map gets the rest with CONVERT in the Arrivals panel.

![The enemy factory's plan](img/factory-plan-en.jpg)

### 7. The enemy

- **Fort** (key 7, the enemy's). It goes **onto the track**: it is a gate the trains drive through. It
  turns along its track by itself (straights, diagonals and curves alike) to the nearest of its eight
  directions, guns and all, as the missions' forts stand. `R`, `E` turn it round while you place it; a
  placed fort still turns every way with `R`, `E`, Ctrl+wheel. The mining plant does the same. A fort
  comes armed: its panel (right button) sets a cannon or missiles in each socket. The fort itself
  cannot be destroyed, but its guns can.
- **All objects** (key 0) opens the palette with the game's objects by theme: meadow, forest, desert,
  ice, volcanic, swamp, park, pirates, city, industry, railway, flags and crates, wrecks, units and
  creatures, effects, others.
  Each object is in one theme, a decal in its land's. Objects no mission uses are among the rest of
  their land or kind, and **OTHERS** has what fits no land (a green metal swamp works, a white palace,
  the earth, stone and mineral pillars). A day or night lamp, a destroyed factory or a sliding polar rat
  are not in it: the game makes them itself (the railway theme's lamp lights up at night).
  Click an object, then place it. To find one, type while the palette is open: its VID number or a
  part of its name (Backspace takes a letter back). The page shows what matches; Enter takes the
  first, Esc clears the search.
  The **ARMY** row under the icons sets whose it will be: AS IN THE MISSIONS, OURS, ENEMY, NEUTRAL or
  PIRATES (the Vehicles palette starts on ours). `K` while placing does the same.
  *(test version)* **Favourites**: nine objects at hand. Right-click an object in the palette to put it in
  the first empty place (right-click it again to take it out), or press `Alt+Shift+1` ... `Alt+Shift+9`
  with the mouse over an object - or while placing one - to put it in that place. `Alt+1` ... `Alt+9` then
  picks it from any tool. **FAVOURITES** at the top of the groups shows the nine with their digits, and
  so does the strip above the bar when it is chosen. They are kept for this game folder (in
  `editor_favourites.txt`), between sessions and through updates; a mod's object is greyed while its mod
  is off, and comes back when it is on.
  Good to know:
  - the **mining plant** has one gun socket and goes onto the track like the fort, as 29 of the
    missions' 30 do. The citadel, walls, buildings and robots are here too;
  - *(test version)* the fort's **gun turret** and **missile turret** (industry) and the citadel's **pirate missile turret**
    (pirates) are here on their own too. Put one by a free socket of a fort, a mining plant or a citadel
    and it goes into that socket, as the host's panel would put it; anywhere else, or with Shift, it stands
    alone: a click selects the gun itself, it has its own panel, moves, turns and copies by itself, and in
    the game it fires at the enemy like a fort's;
  - a **polar rat** walks and slides down a slope in a loop, like the rats of mission 16. Its route
    begins where you put it and moves with it. It looks best on an icy hill, as there;
  - the brick arch and the truss span go onto the track under the rails with `N` (ONTO TRACK), like
    the missions' white arch;
  - the earth, stone and mineral pillars set the grid to 50 px, so `Ctrl+G` lays them side by side,
    and `Q` gives each a random look;
  - an effect that shows nothing while you edit has the editor's cyan mark and its VID number as its
    icon;
  - the **pipeline** (industry) is laid as a line: drag from where it begins to where it ends. A line
    started at the end of the last one goes on from it, so a bend is a few lines in a row;
  - a **wreck** (a burnt cart or car) put or dragged near a rail lies on the track, along it (`R` turns
    it round), as in the missions; elsewhere it stays where you put it. In the game a train runs it over
    and crushes it; it does not stop the train.

  ![All objects](img/editor-palette-en.jpg)

- **Citadel** (pirates). It stands over a **diagonal track**, with its tower, a grate in each of its
  four gates and its corkscrews, as one object. In the game, while its tower stands, its gate stops and
  hits anything of another army than the tower's that comes near from any side - neutral trains too, but a
  citadel of yours lets them pass -,
  and all four grates rise and sink. Without the tower it is harmless. A citadel from an older map gets
  its two missing grates from its panel (PUT THE MISSING BACK).
- **Charybdis** (swamp). It goes **on the track**, the track running through its mouth, with its eye,
  teeth and guns, as one object. It pulls in other armies' trains that pass it and eats yours. Its guns
  sleep until it is hurt. Kill its eye to destroy it.
- **Fly nest** (units and creatures). Its panel chooses **GREEN, IN WAVES** (waves of green flies) or
  **GREY, ON GUARD** (grey flies when your trains come near, and a swarm when it is destroyed).
- **Mine** (units and creatures). It goes onto a rail point, in the palette row's army. The editor
  marks every mine with its army (MINE: ENEMY). In the game only its own army sees it: a train of
  another army sets it off, and its own army's trains drive over it unharmed - every army's alike, the
  player's and the computer's. A repair car that drives onto a mine, its own army's or an enemy's, takes
  it. Its panel's **CHANCE** row says how often the mine is there when the level
  starts: ALWAYS, 1 IN 3, 1 IN 2 or OWN, with the percent in the PERCENT row (- + by 5, by 1 with Shift).
  Each mine rolls on its own, and the ones that lose are gone before anyone sees them; there is no script
  to write, the editor adds the roll when it saves the map. The label on the map shows the chance
  (MINE 1 IN 2: ENEMY). *(test version)* A mod's mine (a type that takes the mine's script events) is a mine to the editor
  too: it snaps onto the track, gets the MINE label and the CHANCE row, and its chance is rolled the same way.

- **Trains.** The strip's **Vehicles** opens the cars: locomotives, combat cars, supply cars
  (ammunition, repair car, tankers), civil cars, obstacles. The row above the bar shows them group
  after group: its arrows turn the pages, `[` `]` step through them, and its label names the chosen
  car's group and number, e.g. COMBAT CARS 5 / 23.
  Cars from mods join these groups too. The example mod `gear-car` (in `examples\mods`, copied into the
  game's `mods` folder) adds the **gear platform** to the supply cars: a platform carrying the golden
  gear the enemy stole in the campaign. If it is destroyed, the gear is lost with a flash; Mission
  settings' WIN CONDITIONS page can make bringing it somewhere the mission's goal.
  A car goes on the track under the cursor (where two tracks are near, the nearer one). Near a
  train's end on that track (put right at its last car, almost touching it), or dropped right beside the train's last car, it
  is coupled to it. *(test version; in v0.2.14 only when the train is of the army chosen for the car)*
  With the army left at **AS IN THE MISSIONS** it joins the train in the train's army, whatever
  the missions give that car (a Nuclear Mortar behind your own engine is yours); with an army you chose (the
  **ARMY** row, `K`, the bar's marker) it joins only a train of that army, and by a train of another army it stands
  alone, in the army you chose.
  Make the enemy's train: choose **ENEMY** in the palette's **ARMY** row (or `K` while placing, or `K`
  on the placed train), then place a locomotive and a gun car. The army you choose is one for everything
  you place - both palettes and the bar's factory, repair point, fort and mining plant - and stays when
  you take another tool; **AS IN THE MISSIONS** gives each object the army the missions give it (vehicles:
  mostly ours; a car put at a train's end takes the train's).
  - **One key couples and uncouples: `C`** *(test version; in v0.2.14 `U` / `Shift+U` uncouple in front
    of / behind the car and `C` couples it to the train along its track)*. Select a car and point at one of its ends; the small square
    there shows what `C` will do, and the line under the status line says it in words.
    - *To uncouple a train*: point at the end where the car is coupled to its neighbour (orange square) and
      press `C`. The train comes apart there; nothing moves.
    - *To couple a car or a train*: point at its free end (green square) and press `C`. A train standing right
      at that end on the same track (a gap of 36 px at most, as when you place a car; not one on a parallel
      track) is coupled there, the gap closed, and it takes the army of the train you selected. A train farther
      off is left where it is: drag it up to the end first.
    - Select several cars with a box: `C` cuts them out of their train as a train of their own, or, when
      they belong to two trains, couples those two.
    - At a dead end a car you place, or drag on its own, stands where the cursor takes it, up to the very end of the rail,
      and no farther; pointing just past the rail's end puts it right at the end. A whole train you place, drag, paste
      or turn there goes right up to the end too, its other cars coupled behind; one too long for the track is refused.
    - A car placed at a train's end is coupled at once (above), and so is a train you drag or paste
      (`Ctrl+V`) so that it touches a train of its own army. Touching a train of another army it stays
      apart, and the status line tells you; `C` couples it.
    - The selected train shows small green squares where its cars are coupled and an orange one where it only
      touches another train. The car's panel (right click) has the same in its **COUPLING (C)** row,
      and **TAKE IT OUT** for a car in the middle. The train's orders stay with the part that has the locomotive.
  - `R` turns the train round, `E` one car in its place (a locomotive backwards in the middle, a gun car
    at the end).
  - A drag lays the train on the track under the cursor. When it does not fit there (a dead end too
    short, another train), it stays and the status line says why.

  A train needs a **locomotive** to move.
  The pirates' small **Engine** (VID 5) is the game's mark for where reinforcements arrive, on a map
  with reinforcement waves. The game takes it away when the map starts (only one, if there are more;
  the status line names it when you select it), and the status line warns you when you place it or
  give it the pirates' army.
  On a map made in the editor without waves, it stays as a train when it stands on the map; beyond the
  map's edge, where the missions keep theirs, it is taken away all the same. In another army it stays.
  A campaign mission opened as it is still loses it, and CONVERT takes it away as the authors' mark.

  ![The Vehicles row above the bar](img/vehicles-strip-en.jpg)

- **A patrol.** In the train's panel (right button) choose ORDERS: **PATROL...**, then click the far end
  on the track. The train drives to and fro between where it stands and that point. Pick it inside the
  map: the train cannot go past the map's entry, whose one-way line no train may enter against its
  arrow (the status line says so).
- **More enemy trains**: more trains on the map with their orders, the enemy's arrivals (step 5), and
  the trains the enemy's factory builds, its plan (step 6). For those the enemy needs a factory: put
  one (key 5) at a dead end of its own and press `K` to make it the enemy's.
- A **money crate** (strip) lies on the track. A unit of the player that takes it gets 100.

**A train's panel** (right-click one of its cars). Besides its army, turning, uncoupling and delete, a
map that runs arrivals gives it the rows below. A map made with an older version has only **PATROL**,
until you press **CONVERT TO ARRIVALS** in the Arrivals panel.

- **ORDERS: DRIVE TO...** a point, or **PATROL...** between where the train stands and a point, and
  **FIGHTS: ATTACK**, **GUARD...** a point, **AREA...** or **AT A POINT...** - for a train of any army; a
  point is a click on the track (for AREA and AT A POINT, on any ground). The enemy's ATTACK, GUARD and PATROL are its AI's (with a gun car; its AI makes a bare
  locomotive a ram). For the others, ATTACK hunts the nearest hostile train, one after another, and
  GUARD goes to the point and holds it, taking on a hostile train within 150 px.
- **AREA...** is different: the train stays where it stands and defends the area round the point you
  clicked, anywhere on the map, far from the train too. When a hostile train enters the area or comes
  within 120 px of it, the train sets off and attacks the nearest one. The **AREA** row sets the radius
  (- 300 PX +, 50 px a click, 10 px with Shift) and **RETURNS** (back to its place once the target is gone or 240 px out of the area) or
  **CHASES** (after the target until it is gone, then back). The selected train shows its area as a
  ring, with a dotted line from the train to its middle. Hostile means by the map's rules: the
  neutrals start no fight.
- **AT A POINT...** *(test version)*: click any ground of the map, far from the track too. The train's guns
  fire at that point when the order starts, again every so many seconds (**SALVOS: - EVERY 10 S +**,
  Shift for steps of 1 s), so many times and then the train stands, or **WITHOUT END** (**TIMES**).
  **OUT OF RANGE: DRIVES INTO RANGE** - the train drives along its track until a gun reaches the point,
  fires and stops (as the player's forced attack); **STAYS** - it never moves, and only the guns that
  reach the point fire. When no gun reaches the point from where the train stands, a ring shows the
  longest range of its guns. It works for any army's train; a mortar, a cannon and a rocket car alike.
- **AT AN ENEMY** *(test version)*, for a train on **PATROL**: what it does when a hostile train comes near. **KEEPS ITS
  ROUTE** - it drives on and its guns fire in passing, as patrols always did. **RETURNS** - it leaves the
  route for a hostile train within the distance (- 300 PX +, 50 px a click, 10 px with Shift), and comes back once the target is gone or
  240 px farther from where it left. **CHASES** - after the target until it is gone. Then it drives to
  the nearer end of its route and patrols again. The enemy's patrol is its AI's: its **RETURNS** goes
  after a hostile train near the ends of its route and comes back, as before; its other two choices
  work as for the others.
- **ROUTE** *(test version)*, for a train with **DRIVE TO** or **PATROL**: **DIRECT** - the game finds its way, as
  before. **+ POINTS...**, then click the track where it should drive through, in order (at most 8; Esc, the right
  button or a click on the order's own point ends it and brings its panel back): the train drives through them,
  then to its point, and a patrol comes back the same way. **REMOVE LAST** and **CLEAR** take them off. The
  selected train shows its route as a dotted line through the numbered points; the row's tip names a stretch it
  cannot drive (a one-way line in the way, no track). In the game a point the train gets no nearer to for 30 s is
  left out (waiting at a red light or behind another train does not count). Use it to keep two trains off each
  other's track; to send a train through a switch, put the point a car's length or more past the switch. A copied
  train is pasted with its order but without its route (the points are the copied place's); a block moved, turned
  or mirrored takes its points along.
- **PLAN** *(test version)*, on a map with arrivals: the order is step 1 of a plan of up to 10 steps.
  **+ STEP** adds a step after the one shown (a **WAIT** of 10 s), **< >** shows another, **REMOVE** takes it off;
  while a step is shown, **ORDERS**, **FIGHTS** (and **WAIT**) and the rows below them are that step's - its kind,
  its point on the map, its route, its area. **NEXT AFTER: WHEN DONE** (a drive at its point, a target gone) or
  **AFTER n S**; a patrol, an area, an attack or a guard is never done, so for them it is **NEVER** or **AFTER n S**.
  **WAIT: n S** for a wait. **AT THE END: KEEP THE LAST**, **STOP** or **REPEAT FROM STEP 1**. The times by 10 s,
  with `Shift` by 1 s; a click on the number types it. The selected train shows the shown step's route and the
  other steps' points ("step 2"...). A train rebuilt when lost starts its plan again at step 1, from where it is
  built: an **AREA** step 1 watches from there, not from the lost train's place; your own order in play ends the
  whole plan. **NONE** on step 1 takes the whole plan off (undo brings it back). An enemy's **TARGET** step goes on
  to the next step once the target is gone; only as the last step under **KEEP THE LAST** does the train go to
  its AI to attack, as a single target order does. The enemy's **GUARD** steps share the AI's 10 posts with its
  queue and arrivals (one point takes one post however many steps guard it); a guard past the tenth still guards
  its point, the script's guard (150 px round it), and the status line says so. A copied train is pasted with its
  order (step 1) only. A map saved in an older editor keeps step 1 only.
- A train that another side takes in play (its locomotive destroyed, your locomotive couples to its
  wagons) loses its order for good and does only what its new side tells it.
- *(test version)* Your own train with an order obeys you: once you give it an order in play, its
  order from the editor ends for good (in a match, the same for each player's own trains). Before, a
  GUARD, AREA, ATTACK or a patrol that returns or chases took the train back from you.
- **TARGET: PICK...**, then click a unit or building of another army (a fort: one of its guns). The
  train attacks it when the level starts, instead of its other order; once the target is gone, the
  enemy's train goes over to its AI and the others' stay. **STARTS: AT ONCE** or **AFTER n S** holds
  the order until then. `-` `+` change it by 10 s, with `Shift` by 1 s, like every time in the Arrivals
  panel and a factory's plan.
- **REBUILT: NO / ONCE / 3 TIMES / ALWAYS** and **REBUILT IN** (seconds after the loss), for an enemy,
  neutral or pirate train with an order. When its locomotive is destroyed or taken, the enemy's AI (in
  its first free factory) or the nearest factory of its army builds the same train again, with the
  same order. A train that watched an area, hunted or guarded first goes back to where the lost one
  stood. Not for your own trains. A pirate train needs locomotive VID 10: the scripts take a pirate
  locomotive 5 away at the start (it marks the reinforcement).
- **AT RED LIGHTS: STOPS** (like every train) or **DRIVES ON**: then every train of that army may run
  along a one-way line against its arrow, where your and the enemy's trains are held, and off the map
  at the level's exit, onto the hidden track. Not up a factory's line to its door, though. One rule for
  the whole army.
- **ACTIVITY: ACTIVE** or **PASSIVE**, with **SETS**, **LIFE** and **AMMO** *(test version; in v0.2.14
  every armed unit has IT FIRES: ON ITS OWN / ONLY WHEN TOLD)*: see below. A fort, a tower
  and the other armed buildings have **IT FIRES: ON ITS OWN** or **ONLY WHEN TOLD** instead (a neutral
  one **WHEN ATTACKED** or **NEVER**): the game has no activity switch for them.

**A train's activity, life and ammunition** *(test version)*. The army and the activity are two things:
- `K` changes the army: of the selected train or object, or, while placing, of what you place next. With
  a box of several things selected, `K` changes them all at once.
- `A` switches the **activity** of the selected car, `Ctrl+A` of its whole train, as the same keys do in
  the game. An active car's guns fire on their own at enemies in range; a passive car's guns fire only at
  what it is told to attack. In the editor every car, of every army, shows its life and ammunition bars
  and the activity dot beside them: lit is active, dark is passive.
- The train's panel: **SETS: THE WHOLE TRAIN** or **THIS CAR** says what the next rows change.
  **ACTIVITY: ACTIVE / PASSIVE**. **LIFE: - 100 % +** in steps of 10 % (1 % with Shift). **AMMO: - 20 OF 20 +**, a shell
  at a time; a car with no gun has no AMMO row. The life and the shells are saved with the map, and the car
  has them when the level starts, at every difficulty: the difficulty changes the full value, the car
  keeps its share. Ctrl+Z undoes each change.

![A train's activity, life and ammunition](img/train-state-en.jpg)

![A train's panel](img/train-panel-en.jpg)

![A train guarding an area](img/area-watch-en.jpg)

A train standing on a line that pushes (a factory's exit, a repair point's leg, a post's line) is
pushed to the line's end when the level starts, and its order begins there.

A point the train cannot reach (past a one-way line it may not enter) is named when you give the
order, and in the ORDERS row's text in the status line. In play, such a train drives up to the line
and stops.

**The armies.** On a map made in the editor:
- The neutrals (army 2) never fire first. When a side hits a neutral gun, fort or armed car, that one
  and the armed neutrals that see it answer that side only, to the end of the mission. That side may
  then fire at them. *(test version)* A neutral with no gun - a car of crates, a locomotive, a building - cannot answer
  and is left alone: a shell that lands on it does not make it a target, so neutral cars can stand as
  decoration beside a fight. (They still take damage from an explosion right beside them, and a train
  you tell to attack one does attack it.)
- The pirates (army 3) fight every side, and every side fights them.

A neutral's or a pirate's panel changes that for its whole army: **IN A FIGHT: ANSWERS ATTACKERS** (the
neutrals' way) or **ALL SIDES** (the pirates' way).
For you the pirates look and handle like an enemy: deep purple on the minimap (in v0.2.14: dark grey), the attack cursor over
them, and a right click with a train attacks them.

The campaign's missions keep the game's old rules.

A neutral factory becomes yours as in the campaign: when one of your trains comes to its light, at
the end of its exit line where incoming trains stop. Within about 90 px of the light is enough, so a
train passing that near takes it too, as in the missions (or within about 100 px of the building). A
neutral repair point becomes yours when your train enters its line or comes near it. Only your trains
take them, and they stay yours. A map made before this version takes them this way once you save it
again in the editor. A fort or a mining plant is taken once its guns are gone.

Remember the game's rule: the factory, the repair point and the fort stand **on the track or right
next to it**.

### 8. Decorate

**Decals** are grass, bushes, flowers, stones, paving, the gravel beds, wrecks... In All objects each is in its land's theme, and all of them are in one
list, **DECORATIONS**, which `[` `]` put on the row above the bar from any tool. That row shows the
theme (its arrows turn the pages) and names the decal under the pointer. Click one there, or use
`[` `]`, to pick it.
- A click on the map puts one as shown (`R` `E` turn it).
- A drag scatters them within the radius (Ctrl+wheel, `+` `-`), in random looks, never nearer to each
  other than the spacing (`<` `>`).
- Shift+drag takes them away.

A decal picked in any theme of **All objects** is placed the same way. Trees, houses and the rest are
in All objects too, and while one is to be placed the row above the bar shows its theme the same way.

A gravel bed placed this way is a patch of gravel for decorating, anywhere: it sits as deep as under
a rail, so it looks like the track's bed, and you can turn, lift, copy and delete it like any decal. One
put exactly where a rail lies becomes that rail's bed (it then goes with the rail). To change the bed
under the track itself, use the Track tool's PAINT BED ("The gravel bed" above).

**Placing helps.** While something is to be placed, a row above the strip has these, all off at first
(help page 30):
- **GRID** (`Ctrl+G`) puts what you place, and what you drag in Select, on the points of a grid of the
  size you choose - for bridge parts, lamps and fences in a row;
- **ONTO TRACK** (`N`) puts an object that comes near a rail onto its line, turned along the track by
  itself (`R` `E` turn it round). An arched bridge goes under the rails at their height, turned as in
  the missions;
- **HEIGHT** (`PgUp` / `PgDn` or Shift+wheel, `Home`) sets the height before you place, the Decals brush's
  too; the preview shows it. A mod's thing that stands still and has an `altitude` in its table goes that much
  higher, HEIGHT on top, and the status line says so *(test version)*;
- **HEIGHT: ABOVE GROUND / FIXED LEVEL** (`Ctrl+L`) *(test version)*. ABOVE GROUND, as before, is the height over
  the ground under each object, so on a slope objects rise and sink with the ground. FIXED LEVEL makes the number
  one level of the map for everything you place - one by one, dragged or scattered - whatever the ground under it:
  pieces of a cliff set side by side on a slope keep their tops on one line. `Home` then takes the ground's level
  under the cursor, so you can pick a level from a spot and place elsewhere at it; RANDOM HEIGHT goes up and down
  from the level. Objects whose height the track or the ground decides keep it (help page 56);
- **TURN: RANDOM** (`Q`) turns each object differently. The preview shows the next turn, and `R` `E`
  draw another;
- **PLACE: ONE / SCATTER** (`X`), chosen for each object and remembered for next time. Grass, bushes
  and the like scatter on a drag, the rest go one at a time, and a wreck decal no longer scatters. A
  tree or a flower can be scattered too.
- **RANDOM HEIGHT** puts each object you place, one or scattered, a little higher or lower than HEIGHT, at random,
  up to UP higher and up to DOWN lower (each with its `-` `+`; 0 keeps that side out, so UP 0 puts them only lower).
  The preview shows the next one's height.
- The **money crate** goes onto the nearest point of the track up to 30 px away, a step above the rails;
  farther, it stays on the ground. With its **ONTO TRACK: OFF** (`N`, also with a crate selected, or the
  row in its panel) it stays where you put it, on the ground beside the track, as some of the missions'
  crates lie.

**Copy and paste.** `Ctrl+C` copies what is selected (a fort with its guns). `Ctrl+V` puts a copy
under the pointer, `Ctrl+D` one beside it; each is one undo. A train takes the rails it stands on by
itself: pasted onto a track it goes onto that track (as many cars as the track holds), pasted on open
ground it brings its rails along. Rails you select are copied too, with their beds, the trains standing
on them and the one-way lines between them. A box over nothing but rails takes them; to take the rails
along with the objects in a box, set **BOX TAKES: WITH RAILS** in the Select tool's row. A copied factory or semaphore without its track has no push line of its own until you drag it onto
the track.

**Mirroring.** `Ctrl+M` turns what is selected over left to right, where it stands; `Ctrl+Shift+M`
turns it top to bottom. The Select tool's **MIRROR** row and the Menu's **MIRROR THE SELECTED** do the
same. A selected train brings the rails it stands on. Selected track is laid again mirrored and stays joined - rails, switches, beds, the bridge under
them, the one-way lines between its points - and the trains on it come along. Things turn to face the
other way; a thing with only one picture is drawn turned over, in the editor and in play. Top to
bottom such a thing keeps its picture: that mirror would show its far side, which is not painted. Orders,
arrivals and plans that point at the mirrored track go with it. The ground, the water and what is painted
into the ground stay as they are.
With nothing selected the copy is mirrored instead, and `Ctrl+V` pastes it so. One undo takes a mirror
back.

**Turning a piece of the map.** Select a piece with track in it (a box with **BOX TAKES: WITH RAILS**,
or a single rail) or several things, and press `R`: it turns a quarter to the right where it
stands, `E` a quarter to the left. Press again for the next quarter; four presses bring it back. The
track is laid again turned and stays joined - rails, switches, beds, bridges, one-way lines - and the
trains, orders and things on it come along, each thing facing the turned way. The map is seen at a slant,
so a turned piece grows longer one way and shorter the other: a line of 4 rails down the screen becomes a
line of 4 rails across, which is longer. Track can only turn by quarters: a rail has no shape halfway
between. Things with one picture (a tree, a rock) keep it and only move. With nothing selected, `R` / `E`
turn your copy, and `Ctrl+V` pastes it so. One undo takes a turn back. *(test version:)* Things that
stand on the track - a factory, a repair point, a semaphore, a crusher, Scylla and the like - turn and mirror only with
their track: select the track with them and they go onto the turned track the way it asks; without it they stay where
they are, and the status line says how many stayed.

**Shadows in the ground.** Objects you place cast their own shadows, as in the game. Where many plants
or stones stand close, those shadows pile up into dark patches; if you want, select them (a box takes
many) and click **SHADOWS: INTO THE GROUND** in the Select tool's row: their shadows are painted into
the ground, one even shade where they overlap, and the objects cast none of their own any more.
**LIVE** gives them their own shadows back. With nothing selected, both buttons work on the whole map
(INTO THE GROUND takes the plants, stones and other still decorations); the editor first asks, with the
number of objects, and it is one undo step. Units, buildings, trains, and whatever moves, is animated or
can be destroyed keep their own shadows. Painting the ground keeps the shade, ground you raise or lower
gets it anew, and an object you move or delete takes its shadow along. A painted shadow lies on the
ground only, not on other objects: a bush beside a baked tree is no longer darkened by it, and if the
map's own script removes such an object, its shadow stays. The game without OpenLocoland draws both
shadows, so the ground there is darker.

*(test version)* **Weapons' ranges.** **RANGES** in the Select tool's row draws two rings round armed units
and buildings: **SELECTED** round the ones you have selected, **ALL** round every one on the map, **OFF** none.
The solid line is how far it fires (the weapon's battleRange), with the inside faintly shaded; the dashed
line is how far it looks for a target (detectRange). Both are in the army's colour, and one army's
overlapping rings make one outline, so even a dense base stays readable. With **ALL**, what is selected is
drawn bolder on top. The money crate has no ring (it is no gun). A combat car shows its turret's, and a
mod's unit its own weapon's. The rings are only shown in the editor; nothing is saved.

**Sets of the missions** (All objects). What the authors always put together is one object, and its
panel chooses the part: the border post with its corkscrew (whole or broken), the level exit with its
top, a flagpole or a station with its flag, chimneys with their smoke or glow, an oil derrick, a pool.

The **crusher** (pirates) stands across the track and bites everything but its own army every 25
seconds. Its panel says when it stops: when its army's towers fall, or never. **Scylla** (swamp) bites
everyone on a diagonal track every 15 seconds. When the pirates' towers fall, the corkscrews break.

The citadel, Charybdis, the fly nest, the crusher and Scylla work on any map, a campaign mission you
opened in the editor and a map with your own script too. A citadel or a crusher you add to mission 4 or 18 works
beside the mission's own. Only in mission 6, whose script runs its own Charybdis, nests and Scyllas, do
the ones of those kinds you place follow that script instead, and the editor tells you so when you save.

**Regions.** Pick **Region** in the strip and drag its rectangle. Its panel sets fog (mist, dust, haze,
glow) and splashes, over the region or the whole map (**OVER**, a row of its own). A region is also a
fence for the walkers: a civilian robot or a creature (the underwater dragon, a fish, a golem) that starts
inside a region never steps out of it, and a civilian robot there strolls only to the houses inside it -
as two robots of mission 3 keep to their square among the houses. It may cross into another region
of the same kind that touches its own; one placed outside every region walks anywhere. A region with no
fog and no splashes does only this. Trains are not held by regions: they go where their track and
orders take them - to keep a train to a part of the map give it **AREA...**, **GUARD...** or **PATROL**
in its panel (7. The enemy).
In Select, Delete and Region every region's dashed frame shows, with a small **handle** in its middle.
A click on the handle selects the region even when other objects stand in it, a drag there moves it,
and the right button opens its panel (in Select too). A click inside, where nothing else stands,
selects it as well; the Delete tool and `Del` delete it.

**Walls blocking fire / view** (the Region tool's row DRAW: VIEW WALL; help page "WALL BLOCKING FIRE / VIEW").
A wall is an invisible line. Units on its two sides do not see each other: they do not pick each other as
targets, do not fire across it and do not answer fire across it. A train sent at a target behind a wall drives
to a place where it sees the target and its guns reach it. If there is no such place, it drops the order and
stops, as for a target it has no route to. So a train sent at a target walled in on every side stays where it
is instead of driving up and standing there unable to fire. A target on the rails is always seen from the
track under it, so a train sent at another train never drops the order this way. A train follows a moving
target only while some track lets it see and reach it. When the target goes behind a wall where no track
does, the order is dropped at once, and the train does not take it up again when the target comes back into
sight: give it again. A script that orders its standing trains again and again (as the computer's armies do)
gives the order every moment, and the train stays where it is. Aircraft see over a wall. An attack on a point
(Shift and the right button, or a script's `ACT_COOR_ATTACK`) and a shell already flying pass through it, so
a mortar can still shell what is behind a wall when it is told where.

Click on the map for the wall's first point, then the next ones. Click its last point again, or press
`Enter` or the right button, to end it. `Shift` keeps each piece to one of eight directions, `Ctrl+G` puts
the points on the grid, `Backspace` takes the last point back, and a click on another wall's end joins the
two into one (a wall has at most 64 points). When you are not laying a wall: drag a point to move it, drag
the line between two points to add one there, click a point and press `Del` to delete it (`Shift+Del` deletes
the whole wall). Click a wall's end and then the map to make it longer. Each change is one undo step. The
walls are drawn only in the editor, as a violet curtain along the line and on the minimap. They are never
drawn in a level, not even one run from the editor. They are saved in the map's script
(`#define VIEW_WALL<n>`). An older version of the game plays the map as if they were not there.

Effects that have no picture while you edit (bubbles, water circles, smoke, sparks, fire) have a small
cyan mark where they stand, only in the editor, so you can see, select and delete them.

A fog is thickest low down, and objects rise out of it: over a region it takes the shape of a hollow
(a lake bed), on flat ground it is a tinted rectangle. **OVER: THE WHOLE MAP** makes it a haze over the
whole view, as in missions 7, 13 and 18, and turns a region's explosions into splashes everywhere.
- **HEIGHT**: **RAISE** and **LOWER** move the region's level, and its fog with it, four levels a click,
  one with Shift held (PgUp / PgDn or Shift+wheel on the selected region do the same); **ON THE GROUND** (Home) puts it back at the level
  of the ground under it. Use it when the fog lies too deep to be seen or floats too high. The rectangle
  stays where it is on the screen. A water's own splash region has no frame of its own: it goes with its
  water (select the water to raise or lower it: see 3. Water, swamp, lava).
- **FOG LOOK**: **LIGHTENS** adds its colour (for dark ground; on snow or sand it cannot be seen).
  **DARKENS** takes light away, as the fogs of missions 1 and 7 do (for bright ground; the tint you see
  is then the opposite of the fog's colour, so a pink haze turns the snow green). Choosing **DUST** or
  **HAZE** sets DARKENS, as missions 1 and 7 have them, **MIST** or **GLOW** LIGHTENS; you can change it
  after.
- **FOG STRENGTH** (with a fog): **0 %** to **100 %**, **-** and **+** by 10 (Shift + click: by 1), or click the
  number and type it; how much the fog adds or takes away; **0 %** is no fog, **100 %** the missions' fogs and every fog made before. The game
  shows a thin fog in a few levels of colour, so on the screen it grows in a few visible jumps between 0 and 100, not
  at every step. Another fog chosen keeps the strength. A lake's panel has the same row for its fog. An older
  version of the game shows every fog at 100 %.
- **FOG MOTION**: **STEADY**; **RISES AT THE START** (it comes up once from the bottom after the map is
  loaded, about half a second for each level of height, and stays; the editor shows the rise when you
  choose it); or **PULSES** (it swells and sinks as long as the map runs; **PULSE: SLOW, NORMAL, FAST**
  is once in 12, 6 or 3 seconds of game time).

The **Effects** theme of All objects has the region and the one with rain circles.

**Triggers: things that appear or go when a train comes** *(test version)*. A region or a money crate can
set off a trigger, and other things of the map wait for it:
- In a region's panel, **TRIGGER: A TRAIN ENTERS** makes it trigger **NUMBER** n (the next free one, up to
  255), and **TRAIN OF:** says whose train sets it off - when a car of that army has its foot inside the
  rectangle; **ANYONE** - any train. In a money crate's panel it is **TRIGGER: WHEN TAKEN** and **TAKEN
  BY:** - a train of that army takes the crate (**ANYONE**: whoever takes it). **NONE** takes the trigger
  away.
- In the panel of anything else (a rail, a bush, a building, a decal...) **IN PLAY:** is **ALWAYS** (as
  before), **APPEARS** (not there until the trigger happens) or **GOES** (there until then), and **WHEN:**
  picks the trigger with `-` and `+`.
- When the trigger happens, its things appear or go once, for good. The map shows each trigger's number
  and army, and **APPEARS: n** / **GOES: n** over the things that wait for it.
- A rail can only appear (rails are never taken away in play). A gap in the real track that closes when
  the train comes: mark the missing rail APPEARS and hide the gap under a bush that GOES with the same
  trigger, while a decoy track lies in plain sight. Until then the gap is a gap for everyone: a train
  that wants to go past it stops at its end or goes round; once the rail is there it is track for every
  train, the enemy's too.
- The map's script gets the triggers when it is saved; a map without triggers gets nothing new. A map whose
  script you wrote yourself (or one without the editor's blocks) gets no triggers, and the save says so.
- Triggers work in a network match too: both games see the trigger happen at the same moment.
- A map with triggers needs this version or a later one. Older versions (v0.2.15-beta.4 and before) do not
  play it: their editor opens it without its script and says the script does not compile, their **CUSTOM MAPS**
  page refuses it. To share a map with players of an older version, set each region and crate back to
  **TRIGGER: NONE** and save it again.

**The game's levels: more on a harder level** *(test version)*. A map can have more on NORMAL and HARD, as the game's
own missions 8 and 10 have more of the enemy's guns there (help page 68):
- In the panel of a car (each car its own: a train can be longer on HARD) or of a bush, a building, a decal...: **ON LEVELS: ALL**, **NORMAL+**
  (on NORMAL and HARD, not on EASY) or **HARD** (only on HARD). The map shows **LEVEL: NORMAL+** / **LEVEL: HARD**
  beside it.
- An arrival's **WHEN** and a factory plan's **WHILE**: **THE LEVEL IS AT LEAST NORMAL** or **HARD**.
- A network match plays as **NORMAL**: what is on **HARD** only is not there.
- **Mission settings**, page **MISSION**, **TEST AT**: the level **Ctrl+R** plays the map at - **PLAYER'S** is the
  one chosen in the main menu. It is not saved in the map.

### 9. Look at it working

Menu → **QUICK TEST, NO SAVE** (or `Ctrl+R`). The map runs right here, as it is now, saved or not, just
as it will in the game: the trains drive, the guns shoot, the arrivals come.
Nothing is asked and nothing is saved. The map runs from a hidden copy, so your map's files stay as
they were (a high score made in the test is not kept).

`Ctrl+R` again brings the editor back with the map as you left it: edits not saved are still not
saved, and `Ctrl+Z` undoes them as before. The game's own `Esc` menu takes you back too
(BACK TO THE EDITOR on the page Esc opens, the one with the briefing, or ABORT GAME → BACK TO THE
EDITOR), and so does the end of the level, won or lost - at once, even on a big map. ABORT GAME → YES
goes to the main menu, as **BACK TO THE MENU** does (asking first about edits not saved). *(test
version; in v0.2.14 YES comes back to the editor too, and on a big map the way back takes a minute or two.)*

### 10. Mission settings and texts

Menu → **MISSION SETTINGS** (or the gear in the strip) opens a window in the game's own frame. Its
pages - MISSION, BRIEFING, PLAYER, ENEMY, WORLD, WATER, MUSIC and SCRIPT - are listed down its left
side; click one (or use Up / Down) to show it.
- Click a choice; the one that is set is lit and underlined.
- A number has `[-]` and `[+]`. With Shift it takes a bigger step, and held down it keeps counting. (The panels of
  an object, of the arrivals and of a factory go the other way: where Shift changes a step there, it takes a smaller
  one, to set a time, a distance or the life finely.)
- A line of text - the title, the header, the water's warning - is clicked and typed into; Enter keeps
  it.

There is no OK. Each change is one step you can undo (`Ctrl+Z`, or the round Undo button on the
window's left), and **BACK TO THE MAP** closes the window. A value that cannot be used is refused, and
the window says why above the page's title.

To find a setting, type a word of it (in your language or in English, accents or not): the window
lists the settings that have it, with their pages. Enter or a click goes to the page with that setting
lit; Esc clears the search.

The settings:

- **Title** on the custom maps page and the **briefing's header** - always the map's name in capitals,
  shown but not changed here. To change them, rename the map (**RENAME OR DELETE** in the Menu, or save
  it under another name).
- **Money at the start** - a new map starts with 0: give the player some (e.g. 1000), or the factory
  cannot build anything. And the **time of day at the start** (day, evening, night, morning); then it
  moves on, 5 minutes each. *(test version)* The editor shows the map in that light; the four buttons above the music at
  the top right set the same thing. **Each lasts** sets how long each of the four lasts (1 to 60 minutes) and **change
  of light** how long the light takes to change as one begins (5 to 60 seconds, the game's 30, at most half of one) - a
  click on the time types it, as 1:30 or 90; a
  map that keeps 5:00 and 0:30 is saved as before, and an older version of the game plays 5 minutes whatever is set.
- **Weather** - rain, snow, clouds, storm clouds or meteorites - and **how often**: never, now and then
  (it comes and goes, about half a minute each), or all the time.
- **Lightning** - flashes in a clear sky. With rain, only while it rains; none with snow, clouds or
  meteorites.
- **Fliers over the map** - none, or the missions' dragon-flies, birds or winter hornets, and how many.
  While there are fewer, one more flies in from beyond an edge, as in the missions. Squashing one with
  a click gives the player 1 money. You can also place them by hand (the palette's units).
- **Pumpkins** and **at most** - the pumpkins of missions 4, 10 and 11 (Pumpkin, in the palette's units and
  creatures; the search finds it by its name). Each one starts as a tiny pale bud - that is how the editor shows
  it - and grows; half a minute later it flies up and bursts. They are off on a new map: with NO they
  burst once without seeds and are gone. YES makes them spread as in the missions - the seeds grow into
  new pumpkins where they fall - up to the limit, 20 to start with like the game's; the seeds thin out
  well before it, so 20 gives about ten pumpkins at a time. Put some down yourself to choose where they start;
  with none placed, YES lets a few start at random places on dry ground. A hit bursts one too.
- **Player's side** - green, the game's own, or another side's colour: red (the enemy's), yellow (the
  neutrals') or black (the pirates'). The player's units, flags, state bar and the factory's list take
  that colour, and that side takes the green; the others keep theirs. The minimap and the selected
  train's glow follow, and your own unit under the cursor glows a lighter shade of the player's colour.
  The player's units stay the player's; only the colours change.
  On the yellow side the bar and the list are a bright yellow, so the queue's darker yellow tiles stand
  out. On the black side they are a dark purple and the selected train glows grey, so you can see them.
  The path's dots keep their colours, which are the orders (move green, attack red).
- *(test version)* **Start view** - where the player's view opens when the map is played. **AS SAVED**, as
  at first: where the view stood when you saved the map. **HERE** takes the middle of the view as it is now -
  close the window, move the view where you want it, open the window again and click HERE. The point's numbers
  come after it; a click on them brings the view back there. While the window is open a dashed frame marked
  START VIEW shows that first view on the map and on the minimap (as big as your own view: a smaller screen sees
  less round the same middle, and the view never goes past the map's edge). A map's own script can still move
  the view at the start. In a match both players start at this same point: on a match map with
  a base for each side, leave it AS SAVED and let the map's script put each player at their own base (as
  PERMAFROST's does with `LocalArmy()`). A game in progress cannot be saved, so only the map's start and
  RESTART MISSION show this view.
- **Music, played in turn** - files from the game's `music` folder. Each row has `[^]` and `[V]` to move
  the file and `[X]` to take it out. **+ ADD...** lists the folder's files; a click adds one after the
  file chosen in the list (click it to choose it), or at the end. The level plays them from the first,
  again and again; a single file just plays on. An empty list means no music (`mus00` is the victory's
  music).
- **Enemy attackers at once** - how many enemy trains attack together.
- **Train arrivals** - their count, and the button to their panel (step 5). A map made with an older
  version has the **player's reinforcement waves** and **their train** (VIDs, e.g. `5,20`) here until it
  is converted.
- **Start trains** - the enemy's trains there when the mission starts. Press **+ NEW**, then click the
  track to put one there (the authors' light gun train; **TEMPLATE...** gives it another of their
  trains). Choose **FIGHTS** (it fights from its point) or **PATROLS** (then click the track for the
  other end of its patrol). **PICK** picks its point again, and **X** takes it away. While you pick a
  point the window steps aside; the right button or Esc bring it back without one.
- **Enemy factory's plan** - how many trains it has. **Plan...** opens an enemy factory's panel, where
  you set them.
- **Rising water, as in mission 15** - the map's water (or swamp, or lava) rises from the **level** you
  give to a higher one. It starts **after** so many seconds and rises **for** so many, then stays, or,
  with **Then falls and comes again**, goes back down as slowly and comes again, as in mission 15.
  **Rain with it** brings the mission's rain from 10 s before it rises until the top, and a **warning**
  text comes as a message 10 s before.
  Units and trains under the water drown. The enemy's trains run from it to track it does not reach and
  keep off the track under it; yours may still drive in.
  Closing the window lays the liquid's sheet over the whole map at the start level, so it can rise
  everywhere. In the editor, **F** shows what the end level floods: blue the ground it covers, red
  marks on the rails and units under it, green where the enemy's trains will go.
- **How the mission ends** *(test version: this item and the five after it; in v0.2.14 the page is
  TRANSPORT, with one more way to win - a car to bring to a place on the track, LOST WITH IT YES / NO)*
  (the WIN CONDITIONS page, GOALS in the list on the left). Two lists:
  **WIN WHEN** and **LOSE WHEN**, each with **ANY** (the first condition met ends the mission - the
  game's old way, and the start) or **ALL** (every one; each counts once it was met, even if it is not
  any more). A click on a condition shows its settings under the lists, with **REMOVE**; **+ ADD**
  under a list puts in a kind it does not hold yet. **BEAT THE ENEMY** (the enemy had units and has
  none left, and no more of its trains are to come) and **LOSE EVERYTHING** (no unit, no factory, no
  train still to come) are the game's own rules. The enemy to beat is every army that is your enemy -
  the red army, and one that fires at you on its own, like the pirates: its locomotives, cars and guns
  and its factory while it stands and works count, and its trains still to come; a repair point or other
  building, robots, creatures, mines and a factory in ruins do not. A map made before takes this rule
  when you save it again in the editor. Every map starts with both, with ANY. Without BEAT THE ENEMY, destroying the enemy does not
  win - only your other conditions do; with no condition at all the mission never ends by itself.
  Lost and won in the same moment counts as lost. **GOALS SHOWN** - **AT START** (as before: the
  objectives' text at the start and on O), **ALWAYS** (also each condition's line at the top right of
  the screen, white while open, green once met, red once lost - **GOAL LINE** in a condition's
  settings is that line: click it and type your own, or leave the kind's own) or **NO** (nothing is
  told, for a puzzle). The goals' lines need this version of the game: an older one plays the map
  the same way, only without them.

  ![The GOALS page of Mission settings with BEAT THE ENEMY chosen](img/mission-goals-en.jpg)

- **Survive** (WIN CONDITIONS, **SURVIVE** in WIN WHEN) - won once the mission has gone on so many
  minutes of the game's time, whatever is left on the map: the clock stops while the game is paused
  and runs faster at a higher game speed. **MINUTES** - **-** and **+** change it by a minute, and a
  click on the number types one (10 when you add it, at most 240). With ANY the player only has to last - LOSE
  EVERYTHING can still end it before; with ALL the other ways to win have to be met too, before the
  time is up or after.
- **Destroy all** (WIN CONDITIONS, **DESTROY ALL** in WIN WHEN) - won once the enemy (red) has
  nothing of one kind left, destroyed or taken. **THE KIND** - **<** **>** go through the buildings
  (the factory, the repair point, the fort, the mine), then the trains' cars and the mods' cars. A
  kind the enemy has none of at the start is met at once. WIN WHEN holds four conditions at most.
- **Destroy the targets** and **the targets lost** (WIN CONDITIONS, **DESTROY THE TARGETS** in WIN
  WHEN, **THE TARGETS LOST** in LOSE WHEN) - objects you mark on the map: won when so many of the
  ones to destroy are gone, lost when so many of the ones to defend are. Select the objects on the
  map (a click, Ctrl+click, a box), open the condition and press **TAKE**: only what the game can
  destroy is taken - trains' cars, buildings, guns, 16 at most - and the status line says how
  many were taken and how many were skipped. A target has a small mark by its health bar, in the editor
  and in the game: a red crosshair to destroy (in the game with the health bars - the key I, or under the
  cursor), a blue shield to defend (always). **NEXT** shows them on the map one by one, **DROP** takes the selected
  ones off the list and **CLEAR** all of them. **HOW MANY** - **ANY** (one is enough), **ALL** or a
  number with **<** **>**. A target the player takes counts as destroyed, one the enemy takes as
  lost. The mark goes with the object when you move it, a copy of it is no target, and Ctrl+Z
  brings back a deleted one with its mark. With GOALS SHOWN ALWAYS the line counts them: 1 / 3.
- **Capture buildings** (WIN CONDITIONS, **CAPTURE BUILDINGS** in WIN WHEN) - won when the player holds
  so many more factories, repair points, forts and mines than at the start, taken from the enemy or
  standing empty. A building the player loses takes one off the count. **HOW MANY** - **ALL** (no such
  building left that is not the player's; a destroyed one does not stand in the way) or a number with
  **<** **>**, up to the buildings on the map that are not the player's. A map where the player
  already has them all never meets it.
- **Bring a car** (WIN CONDITIONS, **BRING A CAR** in WIN WHEN) - bring a car of the kind you choose
  to its place. **THE CAR** - **<** **>** go through the kinds, the mods' cars first; any of the
  player's cars of that kind will do. **THE PLACE** - **PICK**, then click the track where it is to
  arrive (adding it without a place asks for one at once). **WITHIN** - how near the place it must come.
  **THE CAR LOST** in LOSE WHEN: the mission is lost when the last such car is destroyed or taken by
  the enemy. **THE GOAL** - **A POINT** (the place on the track) or **AN EXIT**: the car is to leave the
  map through one of its entries - **PICK** shows the map's lines out past the edge, click the one
  meant. The player's train with such a car in it may then drive out along that line (every other
  train still stops at its lights), and one that stops at the lights with such a car drives on out by itself
  (not one that has only just come in through that entry); the mission is
  won once the car is past them, or once its train stands at the end of the track out there (a long
  train with the car at its end). **SHOW THE PLACE** - YES: the game draws a ring on the ground
  round the place - **WITHIN** for a point, round the lights for an exit - and a blinking dot
  on the minimap; the trains drive over the ring. A new rule starts on YES (NO for a puzzle; a map
  saved with NO keeps it). The editor shows the ring and the dot either way, as the settings are now. **WHEN
  DESTROYED** - **IS GONE** (as before, the default) or **IT LIES**: a destroyed car leaves its cargo,
  a golden gear, on the track. A train of any side with a repair car in it that stands by the cargo
  for 2 seconds takes it for one mine - its repair car smokes as when it lays a mine, and a train that
  moves starts again - and a new car of the same kind with the cargo is coupled to that
  train, in its army. A repair car without a mine cannot take it (the player is told). With IT LIES,
  the loss reads **CARGO TAKEN**: lost when another side takes the cargo, and the escape rule follows
  the new car. BEAT THE ENEMY still wins too while it is in WIN WHEN (with ALL, both are needed). The objectives are your own words - say where to go, e.g. "Escape with the
  gear before the pursuit catches you!".

  To make a map won by getting away with a car, step by step:
  1. Give the map a way out: a track that runs on past the edge, with a **Push line** on it (or an
     arrival's entry and its **PUT LIGHTS**).
  2. In Mission settings, on the WIN CONDITIONS page, press **+ ADD** under WIN WHEN and pick
     **BRING A CAR**; choose **THE CAR** with **<** **>** (a mod's car too, such as the gear).
  3. Set **THE GOAL** to **AN EXIT**, press **PICK** and click the line out the car is to take.
     The lights at its end on the map decide, as they are when the map is saved: the ones facing
     the trains going out must be green.
     A red one closes the exit - then the line under BRING A CAR, the status line during PICK
     and **Check the track** say so, and in the game the train stops at it as anywhere. Select the
     light and press **T** to make it green. (The rule **A POINT** still works anywhere on the track.)
  4. If you like, add **THE CAR LOST** to LOSE WHEN (losing the car loses the mission), and remove
     BEAT THE ENEMY if only the escape should win; then write the objectives on the MISSION page.
  5. Try it with Run the level: drive the car out, past the lights - the mission is won.

  To make the mission "escape with the gear before the enemy takes it back":
  1. Make the map as above, with the gear's car to be driven out through an exit.
  2. Under BRING A CAR set **WHEN DESTROYED** to **IT LIES**, and add **CARGO TAKEN** to LOSE WHEN.
  3. Give the player a repair car with mines, in the gear's train or close behind it, so a lost gear
     can be picked up again.
  4. In the Arrivals panel add an enemy train with a repair car in it (and some guns), at the entry
     the pursuit comes from. **WHEN** - **WHEN THE CARGO IS DROPPED**, **THEN** - **TAKE THE CARGO**.
     Each time the gear is dropped, one such train comes for it.
  5. Write the objectives, for example "Escape with the gear. If it falls, take it back before the
     enemy does!", and try it with Run the level: shoot your own gear car, then race the enemy's
     train to the cargo.
- **Objectives**, the **win** and **loss** texts and the **briefing** (a line `---` starts the
  briefing's next page). The window shows their first lines, and **EDIT...** opens a box over the game
  to write one: OK keeps the text, Cancel leaves it. When the map is saved, they are written in
  capitals, 44 characters a line. A briefing page holds 14 lines; a longer one goes on to the next
  page by itself.
- **The editor writes the map's script** (SCRIPT) - YES at first; this is for map makers who write
  scripts by hand. The editor keeps its settings in marked blocks of the map's script (`<name>.lgc`):
  the lines from `// <editor>`, `// <editor main>`, `// <editor arrivals>` and `// <editor tact>` to
  their `// </editor ...>` lines. It writes only those blocks; whatever you write outside them stays. A
  script without the blocks is left alone, but saved under a new name it gets them.
  Your own trains' car lists (`int this_trainNN[]={...,0};`) go above `// <editor>`, and take the numbers
  kept for map makers: 81-84, 86-88, 91-94 and 96-98 - the editor never uses them. The numbers the
  editor gives its own trains can change at any save, so never use them in your own code.
  If you write the whole script yourself, choose **NO**: the script gets the line `// <editor off>` at
  its next save (you can also type it in yourself). From then on no save, save under a new name or
  quick test writes anything into it, nor into the texts; the settings here are only shown, and the
  status line says so. **YES** again and the editor writes its blocks as before.

The mission is **won** when the enemy had units and has none left (every army that is your enemy: its
trains, its working factory, its guns - see BEAT THE ENEMY above; *in v0.2.14: the red army alone,
its trains, its factory, the fort's guns*). It is **lost** when the player has no
units left and no factory.

### 11. Play it

Menu → **PLAY THE SAVED MAP**. The game starts again the way a player starts your map from the custom
maps page: first its briefing (the title, its pages and the start button - check that your text fits), then
the play as a mission: the briefing in the Esc menu, the reinforcement arriving, the enemy attacking. When it ends, the game comes back to the
editor on your map. To go back at once, press Esc and click **BACK TO THE EDITOR** (on the briefing's
page, and on the exit button's page, ABORT GAME, too). Unsaved changes are asked about first.

If you edited a map's script (its `.lgc`) by hand and the game finds an error in it, the map does not
start, neither with QUICK TEST nor with PLAY THE SAVED MAP. The editor stays on the map and tells you
the error - the file, the line and what is wrong - in the status line and in a message. Opened in the
editor, such a map is shown without its script, and the status line says so. Fix the script and try
again.

Started from the main menu's **CUSTOM MAPS** page (or restarted from its Esc menu), such a map does not
close the game either. You go back to the page, which shows the error under the list. The same happens
with a script that stops the game while the map runs: the game starts again at that page.

### 12. Save

`Ctrl+S` saves the map into its file. A map that has no file yet (a campaign map, a new map) asks for a
name. So do SANDBOX and the template, because an update would overwrite them: the dialog proposes
`map1`, `map2` ..., and its title says why.
Menu → **SAVE MAP** (Alt+F2) always asks, so you can save under another name.

A map saved under a name is written into its own folder, `maps\custom_maps\<name>\<name>.map`, with its script
and texts, and appears on the
**custom maps** page under its name in capitals. If two maps' names give the same title, they show as
NAME and NAME 2. Open a map again with **LOAD MAP** (Alt+F3).

Every save shows a large **SAVED** with the map's file in the middle of the view for a moment, with
the menus' click.

### 13. Save, export and share

**Export.** Menu → **EXPORT MAP** packs the current map - the map, its painted ground, its script, texts
and briefing - into one `.zip` file. *(test version)* The mods the map uses go into it too, with their pictures, sounds and
scripts, so the map is whole in your friend's game. The map's picture from **SAVE A MAP PICTURE** stays out (the box at
the end says so, with its size); everything else of the map's folder but the high scores goes in. The save dialog starts
on the Desktop. Save your edits first; the editor offers to. Campaign maps and the empty template cannot be exported.

**Import.** Menu → **IMPORT MAP** takes such a `.zip`, also one Windows has packed again or PowerShell has
made, and puts the map on the **CUSTOM MAPS** page. If you already have a map with that name, the editor asks:
**Yes** overwrites yours, **No** keeps both (the new one comes as `<name>_2`), **Cancel** stops. Then it
offers to open the map in the editor. *(test version from here to the end of the paragraph)* A map that brings
mods along asks instead to start the game again and open it then, since the game takes mods in only as it
starts. The map's own files come along - also its music (`.ogg`) and data (`.dat`,
`.csv`); a film or a program in the zip stays out. Maps contain scripts: install only maps from people you trust.
The game blocks the ways a map's script is known to reach outside the game, but that is no sandbox: a
bad map can still make the game hang or crash.

**By hand.** A map is its folder. `maps\custom_maps\<name>\` in the game folder holds the map (`<name>.map`),
its painted ground (`<name>.vid`), its script (`<name>.lgc`) and its texts. To give it to a friend, send the
whole folder. They put it into `maps\custom_maps\` of their game folder (or into `maps\`: the game moves it
into `maps\custom_maps\` as it starts), and it is on the custom maps page. A folder renamed in Explorer works
too: the game renames the files inside after the folder.

**Where your maps are.** Your maps live in `maps\custom_maps\`, one folder each, and the campaigns in
`maps\custom_story\`. *(test version)* At its first start this version moved the maps and campaigns that lay
directly in `maps\` there, once, and said so at the bottom right of the main menu: how many maps (and
campaigns) moved and where, that an older version finds them only after they are moved back into `maps\`,
and where the list is - `logs\maps-moved.txt`. That file names every folder moved and every folder left where
it was, with the reason. Nothing inside a map changes when it moves. To go back to an older version, move each
map's folder from `maps\custom_maps\` back into `maps\`; for v0.2.14 or v0.2.15-beta.1 also each campaign's
folder from `maps\custom_story\` into `maps\` (v0.2.15-beta.2 to beta.4 find the campaigns where they are).

**Rename or delete.** Menu → **RENAME OR DELETE** gives the map a new name: its folder and files
follow, and so do its title on the custom maps page and its briefing's header, and the old folder is
removed. Saving your map under a new name (Menu → **SAVE MAP**) does the same: the map moves to the new
name and nothing is left under the old one. *(test version:)* You go on where you were: Ctrl+Z and
Ctrl+Y still reach the changes made before the save, and the view, the zoom, the tool and the selected
object stay. A campaign map or SANDBOX saved under a name stays as it
is, and you get your own copy. **RENAME OR DELETE** can also delete the map, after a question, into the
Recycle Bin.

A name may have up to 64 English letters, digits, spaces and the signs Windows allows in file names.
It must not be the name of one of the game's own folders (`l01`-`l20`, `template`,
`script`, `outro`, `custom_maps`, `custom_story`, `editor_help`).

## 7. Keys and tools of the editor

**The bar** (slots 1 - 0):

| Key | Tool | |
|---|---|---|
| 1 | Select | select, drag, turn, army, panel; a click where no object stands selects the water there *(test version)* |
| 2 | Delete | a click deletes; a drag with the button held deletes all it passes over (one undo step); Shift+click on a rail deletes its section |
| 3 | Track | lays rails (V kind, PgUp/PgDn or Ctrl+wheel ramp, B bed); PAINT BED paints the gravel bed along them |
| 4 | Push line | a one-way line on the track |
| 5 | Factory | at a dead end, with its exit line |
| 6 | Repair point | on a straight piece, with its line |
| 7 | Fort | on the track, armed |
| 8 / 9 | Semaphore green / red | beside the track |
| 0 | All objects | the palette |

**The strip** (above the bar, left to right): Ground height, Paint the ground, Water and lava, Region,
Mining plant, Money crate, Vehicles, Bridges, Train arrivals, Mission settings: the ground's tools,
the rarer things to place, the two panels last. Region's row DRAW chooses REGION or VIEW WALL (walls blocking
fire / view): both are things of the map drawn by points that the player never sees.

**Bridges** (the strip, after Vehicles; help page 37). Press and drag along the bridge's line: the
pieces join end to end at one height, one undo step. A click lays one piece; a press at the end of a
bridge goes on from it. Its row picks the bridge (B), its turn (R / E: only the four ways that bridge
has) and the height (N):
- **AT THE TRACK** puts a chain that starts near a track on the track's line, its deck at the rails'
  level (elsewhere, above the ground);
- **ABOVE GROUND** stands its pillars on the lowest ground under it; over water the deck stands well
  above the water, as the missions' river bridges do, with the pillars down in the bed;
- **ON THE GROUND** keeps it at the ground's height where you press. `-` `+` (PgUp / PgDn, Shift+wheel) lift it more; a plate shows by how much.

The **footbridge** is drawn as a path, like track, curves included, and floats on water. Over flat
ground, a bridge at the track's level stands in the ground: lay water under it (Water and lava) or
lower the ground. Ground height never moves a bridge: lowering, flattening or smoothing the ground under
it leaves every kind of bridge (and the rails on it) where it was. Raising ground through a bridge is up
to you. The Track tool's **ONTO BRIDGES** (on at first) lays rails over the deck of an
arched bridge or a span onto it.

**Keys:**

| Key | What it does |
|---|---|
| wheel | zoom over the map; nothing over the bar and its rows; in the help and the palette: turn the pages |
| Ctrl+0 | zoom back to 100 % |
| Menu: WHEEL: ZOOM / TOOL *(test version)* | swaps what the wheel and Ctrl+wheel do in the editor (the rows below are for ZOOM) |
| R / E, Ctrl+wheel | turn by one step of the object's directions (R right, E left). Turn round a train (E: only the selected car), a wreck on the track, a semaphore beside the track, a repair point and, in the Push line tool, the line. A factory follows its track (help page 15). A selection with rails, or of several things, turns as one block by a quarter (help page 43; with nothing selected: the copy, for Ctrl+V). Track tool, while a section is under way: R / E the next / the previous way of the run |
| K (in v0.2.14: A) | the next army (of everything selected); while placing: the army of the next object |
| A / Ctrl+A *(test version)* | the activity of the selected car / of its whole train, as in the game |
| T | semaphore red / green; on a line: pushing on / off |
| L / Shift+L | a line at the selected semaphore that lets trains in / keeps them out |
| Del / Shift+Del | delete / delete a whole train or section; a selected water with its effects and splash region |
| Ctrl+Z / Ctrl+Y | undo / redo |
| C | at the selected car's end nearest the cursor: uncouple there, or couple the next train along the track; with a box of cars: cut them out (in v0.2.14: U / Shift+U uncouple, C couples) |
| `[` `]` | the next object of the row above the bar, or the next texture |
| `<` `>` | the decals' spacing |
| Ctrl+wheel, `+` `-` | the brush's size (Ground height, Decals, Paint, Water), the scatter's radius |
| Shift+wheel | the height, as PgUp / PgDn (a notch: 4, a water's level 1); Paint, the gravel bed, Ground height: the brush's size |
| M | Ground height: the next mode (raise/lower, flatten, smooth, ramp, rough) |
| H | show the ground's heights (contour lines) with any tool |
| B | Track tool: the gravel bed of new track on / off; Push line tool: the selected line is its building's or no building's; Bridges: the bridge |
| V | the kind of new rails |
| PgUp / PgDn | the height of what the tool works on, by 4 (Shift: 16, Ctrl: 1): the selected object; while placing: the object to place, the decals; Bridges: their height on top; Track tool: the next rail climbs / descends (Ctrl+wheel too); a selected water: its level, by 1 (Shift: 4); Water and lava with RECTANGLE: the LEVEL of a new water, by 1 (Shift: 4). Whatever WHEEL: ZOOM / TOOL says |
| Home | the selected object back on the ground; a selected water just over the ground under its middle; while placing: the object to place on the ground; Bridges: nothing on top |
| Ctrl+C / Ctrl+V / Ctrl+D | copy the selected object / paste it under the pointer / duplicate it beside the original; a selected water too (in this editor) |
| Ctrl+X *(test version)* | cut: copy the selected objects (or water) and delete them, one undo step |
| Ctrl+M / Ctrl+Shift+M | mirror what is selected left-right / top-bottom (with nothing selected: the copy, for Ctrl+V) |
| Ctrl+G | place on a grid (its size in the row) |
| N | place onto a nearby track's line |
| J / Shift+J | Check the track (in the menu): the next place / the one before |
| Q | placing: turned as shown or at random |
| X | placing: one at a time or scattered by a drag (for the object chosen) |
| G | Track tool: the ground under rising rails as it is / raised soft / raised hard |
| W | water, swamp or lava |
| S | the selected line's semaphores (Push line tool); Water and lava: SHAPE, brush or rectangle |
| Shift (with a brush) | take away |
| Esc, right button | back to Select; cancel a section of track you started; close a panel. Esc with nothing under way: the editor's menu |
| middle button | drag the map; in the Track tool a click deletes the rail under the cursor (at a junction too) |
| Ctrl+R | QUICK TEST, NO SAVE: run the map here / back to the editor |
| F1 | help, opening on its contents |
| Ctrl+S | save the map |
| Alt+F2 / Alt+F3 | save under a name / load |

## 8. Questions and problems

- **The game does not start, or Setup does not find Locoland.** Locoland must be installed through
  Steam, in any language.
- **Windows blocks the game** (Smart App Control: a box with "0xc0e90002", or the file is blocked with
  no way to run it). Our files are not signed yet, so each new version is a new file to it. The only
  way today is to turn Smart App Control off (Windows Security > App & browser control > Smart App
  Control settings); Windows cannot allow just one program there. On some Windows versions it cannot
  be turned back on without resetting Windows, so that is your call. Defender itself stays on.
- **Where are my maps?** *(test version)* In `maps\custom_maps\` of the game folder (`C:\Users\<you>\Games\OpenLocoland`),
  one folder each. The custom maps page lists every one of them by itself. **Game folder** in the launcher
  (the window before the game, beside Report a problem) opens that folder in Explorer. `_README.txt` there
  says what lies where:

  | Where | What |
  |---|---|
  | `maps\custom_maps\` | your maps, one folder each, and the game's `SANDBOX`, `PERMAFROST` and `CLIFFWOOD` (in capitals); an update writes these three again and keeps a copy you changed beside it, e.g. `PERMAFROST_OLD` |
  | `maps\custom_maps\pvp.lst` | the maps of a network match; the lines you add stay |
  | `maps\custom_story\` | your campaigns |
  | `maps\l01` ... `maps\l20` | the 20 missions of the campaign |
  | `maps\menu.txt` | the menu's pages in one file, each under its name in brackets (`[menu41.txt]`); `menu.lst`, `thanks.txt` and `editor_help.txt` (the editor's help) are the same; an update keeps a page you changed. The game shows the page of your language from `lang\<code>\maps\menu.txt` when it has one: to change what the menu shows, edit that file |
  | `mods\` | mods; `mods\textures\` holds your own textures |
  | `lang\` | the languages |
  | `logs\` | the logs; `logs\set_aside\` holds what an update took out of `maps\` |
- **Something went wrong.** Start the game and click **Report a problem** in the launcher (the window
  before the game). It puts a zip with the game's logs on your desktop and asks whether to open
  GitHub's page for a new problem report in your browser. Write there what happened and how to make it
  happen again, and attach the zip.
  The zip holds the logs from `logs\` in the game folder and a summary: OpenLocoland's version, your
  copy of the game, Windows, the graphics card and its driver, the settings. It never holds your name
  (your user folder is written as `<user>`), and no save or map. Nothing is sent by itself. After a
  crash the launcher offers this by itself, once. Without GitHub, send the zip on the project's
  Discord. *(test version)* A second game started from the same folder writes its own log,
  `logs\LocoFix-2.log`. When the game ends because it ran out of memory, the crash log says so.
- **Full screen.** It works, but windowed mode is the tested one. If the screen stays black, untick
  "full screen" in the launcher.
- **The picture looks wrong** *(test version)*. Try a window first, then another drawing layer (below), and tell us
  with **Report a problem** - the report says which layer drew.

### Other drawing layers

*(test version: the whole part.) In v0.2.14 the game draws through dgVoodoo2, which comes with it, and the launcher's Graphics list
chooses Automatic, DirectX 12 or DirectX 11; none of what follows applies.*

The game draws its picture through a *drawing layer*. Ours, **LocoFixDraw**, comes with the game and is
the one we support. Up to version 0.2.14 OpenLocoland drew through **dgVoodoo2** by Dege instead, and
some other programs can do the same job. If ours gives you trouble on your computer, you can try one of
them - at your own risk: it is somebody else's program, it runs with the game's rights, and we cannot
help with it. We do not download or share any of them; get them from their own pages.

**The `draw` folder.** Each layer lives in a folder of its own in `draw\` of the game folder (**Game
folder** in the launcher opens the game folder): `draw\dgVoodoo\`, for example. The launcher's Graphics list shows every such
folder by its name, under LocoFixDraw. An update from 0.2.14 or older has already put the dgVoodoo2 you
had into `draw\dgVoodoo\`, so you can go back to it in the list; if you had picked DirectX 11 or 12
there, the update picked dgVoodoo2 for you again.

**Adding dgVoodoo2 from the launcher.** The last line of the Graphics list, **Picture or stability problems? Try
dgVoodoo2...**, opens a small window that walks you through it. The line is there only while the game has no
dgVoodoo2 yet; once one is in the list (as **dgVoodoo**), just pick it:

1. **Open the page** opens dgVoodoo2's page, [dege.freeweb.hu/dgVoodoo2](https://dege.freeweb.hu/dgVoodoo2/),
   in your browser. Download its newest zip there.
2. **Choose the zip...** - pick the zip you downloaded (the window starts in your Downloads folder), or
   drop the zip onto the window.
3. The launcher takes the two 32-bit files the game needs out of the zip (`MS\x86\DDraw.dll` and
   `MS\x86\D3DImm.dll` - Locoland is a 32-bit game), puts them into `draw\dgVoodoo\` with the settings
   OpenLocoland used, and picks dgVoodoo2 in the list. Nothing in the zip is run. Press OK to play on it;
   to go back, pick LocoFixDraw.

If there is a dgVoodoo2 in `draw\dgVoodoo\` already, the window asks before it replaces it, and its
`dgVoodoo.conf` stays as it is. It tells you when the file is not a zip, not dgVoodoo2's zip, or holds only
the 64-bit files.

**By hand**, for dgVoodoo2 or any other layer:

1. Make the folder `draw\dgVoodoo` in the game folder (the folder's name is up to you).
2. Copy into it, from the zip's `MS\x86` folder, `DDraw.dll` and `D3DImm.dll`.
3. Optional: a text file `layer.ini` in the same folder, so the list shows a name you like:

       [layer]
       name = dgVoodoo 2.87
       file = DDraw.dll

   Without it the list shows the folder's name, and `DDraw.dll` is the file used.
4. Start the game, pick it under Graphics and press OK. To go back, pick LocoFixDraw.

dgVoodoo2's own settings are its `dgVoodoo.conf` in that folder; its control panel (`dgVoodooCpl.exe`
from the zip) writes one. What OpenLocoland used: scaling "stretched, keep aspect ratio", full screen
"fake" (a window the size of the screen), the desktop bit depth 16, no watermark.

**Other layers.** The same way works for any program that comes as a 32-bit `DDraw.dll` for DirectDraw 7
and Direct3D 7, for example [dxwrapper](https://github.com/elishacloud/dxwrapper) or
[DDrawCompat](https://github.com/narzoul/DDrawCompat). We have not tried those with Locoland.

**If nothing draws.** When LocoFixDraw cannot start at all on a computer (no Direct3D 11, not even the
software one), the game says so and draws through the first layer of `draw\` instead, or through
Windows' own DirectDraw when there is none.

**A copy installed as it is** (another program file: the Italian CD, the English beta/demo) has none of
OpenLocoland's changes, so no LocoFixDraw and no `draw` folder either. Windows' own DirectDraw does not
draw this game well, so put a layer's DLLs right beside `Locoland.exe` there - dgVoodoo2's `DDraw.dll` and
`D3DImm.dll`. An update leaves the dgVoodoo2 an older OpenLocoland put there where it is.

## 9. Multiplayer (experimental)

*(test version: the whole chapter. In v0.2.14 the multiplayer button is off.)*

The two arrows in the menu's side column open the **MULTIPLAYER** page: a match of two players, each on
their own computer, one against the other. This is the first test version of it, so expect rough edges,
and please tell us what you find.

**What you both need.**
- The same version of OpenLocoland on both computers (it is written in the main menu's bottom right
  corner). The game's language may differ: a Polish and an English game can play together.
- Two computers on one local network - at home, the ones on the same router - or each with a connection
  to the internet (see "Through the internet" below). There is no lobby: the one who joins types the
  host's address, or the host's code. A VPN that puts two computers into one network may work too, but we
  have not tried it.
- One of two maps, each made the same on both sides for two players:
  - **PERMAFROST**, the frozen plain of mission 17. Each player starts with a big locomotive with a
    flamethrower car that comes in from the map's edge. The factories build no Kamikaze, Nuclear Mortar or
    Nuclear Missile here.
  - **CLIFFWOOD**, the green meadows and cliffs of mission 5, with a river between the two bases and a
    bridge over it in the north and in the south. Each player starts with a small locomotive between two
    gun cars that comes in from the map's edge.

The MULTIPLAYER page first asks how the two of you are connected: **LOCAL NETWORK** or **INTERNET**. The next
page has **HOST GAME** and **JOIN GAME** for that way.

**Hosting on a local network.** Choose **LOCAL NETWORK**, then **HOST GAME**, and fill in its rows (up and down or the mouse
wheel choose a row, left and right change it, Enter does it, Esc goes a page back):
- **PASSWORD** - 10 to 32 letters, digits or signs, best one you use nowhere else. Tell it to the other
  player. The password itself is never sent over the network, and a strong one keeps your chat from
  eavesdroppers.
- **PORT** - 7790. Change it only if another program uses that port.
- **MAP** - PERMAFROST or CLIFFWOOD, and every map
  of yours made a match map: in the map editor, Menu → **MISSION SETTINGS**, the MULTIPLAYER page, **MATCH MAP** YES,
  then save the map - its save says "in HOST GAME's list". Left and right choose the map, with Shift ten at a time.
  The map's name must be English letters and digits without spaces (Menu → **RENAME OR DELETE** otherwise; the editor
  and this page say so). The other player needs the same map, switched the same: give them the map (Menu → **EXPORT
  MAP**) and let them import it (Menu → **IMPORT MAP**) or put its folder into `maps\`. Nothing of a map is sent over the
  network; when the joining player lacks it, their page names the map and says what to do. A line you added to
  `maps\custom_maps\pvp.lst` (`maps\pvp.lst` up to v0.2.15-beta.4; an update carries your lines over) by hand that cannot be offered (a space or a letter outside English in its path, over 64 characters,
  no such file, or not a map file - a folder) is named on this page with the reason.
- **SPEED** - the game's speed, 0.5 to 2.0.
- **START MONEY** - each army's money at the start, the same for both.

The page remembers what you used last time - the way, the game server, the map, the speed, the money and the address
you joined - and offers it again at the next start. It never keeps the password or a join code.

Then **HOST**. The page shows **YOUR ADDRESS:** - this computer's addresses with the port, for example
`192.168.1.20:7790` - and waits for the other player. Give them the address of your home network (it
usually starts with `192.168.` or `10.`). **CANCEL** stops waiting.

The first time you host, **Windows asks whether to let the game through its firewall**, and it names the
game **"Steam Application"**. Allow it - for private networks is enough at home - or the other player
cannot reach you. If you closed that window, look for "Steam Application" under "Allow an app through
firewall" in Windows' firewall settings.

**Joining on a local network.** Choose **LOCAL NETWORK**, then **JOIN GAME**, type the host's **ADDRESS** (for example `192.168.1.20`; add `:port`
only when the host changed it from 7790) and the **PASSWORD**, then **JOIN**. When the two games have
proved to each other that they know the password, both start again straight into the match. The host
commands the first army, the one who joined the second.

**Through the internet.** Two players who are not on one network meet with a code instead of an address.
Nobody opens a port in a router or a firewall: both games connect out, to a meeting server and then to a
relay that passes the match between them.
- Both players choose **INTERNET** and then the same **game server** from the list. The game connects
  to no server before you choose one - a server sees the address of whoever connects to it. Once chosen, the
  page shows the server's name and **PING** - how long its relay takes to answer from your computer, in
  thousandths of a second (`---`: it does not answer now). Two players on different servers do not meet:
  agree on one first, best the one with a low ping for both of you.
- The host then chooses **HOST GAME**, sets the map, the speed and the money, then **HOST**. The
  page shows the server and **JOIN CODE:** - a number and three times four letters or digits, for example `7/K3XM/9TQ4/H7WB`. Tell
  it to the other player by a way you trust (a call, a messenger); it has no 0, O, 1, I or L, so none of
  its signs can be read as another. There is no password: the code is one, made
  anew for every game, and whoever has it can take the other player's place.
- The other player chooses **JOIN GAME** on the same server, types the code into **JOIN CODE:**, then **JOIN**.
  Small letters are as good as capitals, and a dash or a space between the parts as good as the stroke.

  ![JOIN GAME through the internet, a code typed in](img/multiplayer-internet-en.jpg)

A code is good for one try. When somebody comes with a wrong code, another version or another map, the
host's page says so and shows a new code: tell that one. The match itself is encrypted between the two
games with a key made from the code, as a LAN match is with one made from the password; the servers on
the way see only who connects and how much is sent, not the commands or the chat. The list has public
servers of the magic-wormhole project, used under their keepers' terms: the project's own, run by its
author Brian Warner, and Least Authority's, under the two names the company gives them (Destiny and
Winden - one machine, but the game takes them for two servers). Every command goes through the
relay, so the game answers a little later than on a local network - the further the relay is from both
of you, the later.

A list of your own goes into `OpenLocoland.json` in the game's folder, in place of the game's - both
players need the same entry. That file is already there: Setup keeps its record of the install in it.
Leave what is in it and add the key `"wormholeServers"` beside the others, keeping it valid JSON (no
comments); do not replace the file or send it to anyone. An update keeps the keys you added:

```json
{
  "wormholeServers": [
    { "name": "Our server", "mailbox": "wss://mailbox.example.org/v1", "relay": "tcp://relay.example.org:4001" }
  ]
}
```

`name` is up to 32 plain characters, `mailbox` a magic-wormhole Mailbox server (`wss://`, or `ws://`
without encryption of the meeting), `relay` a Transit Relay (`tcp://host:port`, or `wss://` / `ws://` for
one that takes WebSocket connections). Up to 16 entries are read; one that is not right is left out and
named in `logs\LocoFix.log`. How to run such a server of your own: [MULTIPLAYER-SERVER.md](MULTIPLAYER-SERVER.md).

**In the match** you play as in a mission, with a few differences:
- The side that has no units and no factories left loses; both at once is a draw.
- Your Esc menu does not pause the game - the other player plays on and sees "The other player is in
  the menu" - and there is no restart and no cheat keys. When both of you have the menu open, the game
  stops for both, with **PAUSE** at the bottom, and goes on as soon as one of you closes it. In a match the
  menu does not darken the map.
- **P** asks for a pause: the other player sees "The other player asks for a pause - P: agree". When
  they press P too, the game stops for both at the same moment; when they do not within 15 seconds, the
  question goes, and you can ask again after a short while. P again withdraws your question. In the
  pause either of you presses P to go on, and the game counts 3, 2, 1 on both screens first. In a pause
  you can look around - move and zoom the view, use the minimap, select your trains, read the hints,
  write in the chat, open the Esc menu - but give no orders. A pause has no time limit, and either of
  you can leave the match from the Esc menu at any time. In the chat's line P is just a letter.
- **Tab** opens a chat line at the bottom: type, **Enter** sends it, **Esc** or Tab closes it. A line
  holds up to 100 characters, plain letters without accents.
- At the start of the match the table of the keys shows at the top of the screen for 12 seconds;
  **F1** shows it again for 8 seconds and hides it at once (not while a factory is selected: there F1
  builds). While you write in the chat, F1 leaves it alone.
- Leaving the match ends it for both. A connection lost in the middle of the match (a cable, Wi-Fi
  changed, a relay that dropped it) is made again: the game stands still and a small window says "The
  connection to the other player was lost." and which try it is, with **Leave the match**; the tries go
  on for up to three minutes, and the match goes on from where it stood. When none of them gets through
  (or after ten such breaks in one match), the match ends.
- The end screen of a match goes on only by a click on CONTINUE (not space, Enter or Esc), so a line of
  chat does not leave it.

After the match both games come back to the MULTIPLAYER page, which says how it ended: "You won the
match.", "You lost the match.", "The match ended in a draw.", "You left the match." or "The other player
left the match."

**When joining does not work**, the page says why in its last lines:
- "Wrong password." - type it again, exactly as the host wrote it.
- "The host's computer refused the connection: the game is not hosted there, or on another port." - the
  host's computer answered, but no game listens there: HOST is not pressed yet, or the port is another.
- "No answer from that address..." - nothing came back at all: the host's firewall does not let the game
  through (see above), or the address cannot be reached from your computer. With a VPN such as Radmin,
  type the host's address in the VPN (the page shows it among the host's addresses), not its home one.
- "Nobody answers there - is the game hosted, the address and the port right?" - the same, when the game
  cannot tell which of the two it is.
- "Something answers there, but not a hosted OpenLocoland game." - the address or the port points at
  another program.
- "The host has OpenLocoland v0.2.15, this game v0.2.14: both players need the same version." - update
  the older one ("The host has another version of the game." when the host's game is older than this
  page). "Both games are v0.2.15, but their LocoFix.dll or Locoland.exe differ" - one of the two was
  changed: run Setup of that version again on both computers.
- "You do not have the game's map" - the host plays a map your game lacks.
- "The host did not prove it knows the password - not the game you meant." - check the address.
- "The host closed the connection." - the host cancelled, or its game closed.
- "Wrong code." - the code's letters and digits are not the host's; the host has a new code now, ask for it.
- "No game waits under this code - is it typed right, and is the host still waiting?" - the number at the
  code's start is not one a host waits under.
- "The meeting server does not answer - is there a connection to the internet?" - this computer cannot
  reach the meeting server; a firewall that lets nothing out to the internet does that too.

**When the two games are not the same.** Before the match starts, the two games compare the files a match
plays with: the map and its script, the scripts the map's script takes in, the game's objects
(`objects.res`) and the mods in use. Music, texts, pictures only seen in the menu, scripts no level uses and
mods not in use do not count, nor does the language. When something differs, the page names it - the first
three files, whose game has them changed, and what to do - for example:

"THE OTHER PLAYER'S GAME HAS CHANGED SCRIPTS: MAPS\SCRIPT\TRAIN.LGC. RUN SETUP AGAIN ON THE OTHER PLAYER'S
COMPUTER: IT PUTS THE GAME'S OWN FILES BACK; MAPS, SCORES AND PROGRESS STAY."

- *Your game* or *the other player's game has changed ...* - a file differs from what Setup put there:
  most often a mod or a map copied over the game's own files. Running Setup again over the same folder puts
  the game's files back; your own maps, the high scores and your progress in the campaign stay as they
  are. A map of the game that you replaced with your own copy is put back too.
- *... differ in the files of the map* - the two have different copies of the match's map: copy the host's
  to the other player, or both use the one Setup installed.
- *Mods only in your game / only in the other player's game / in another version* - use the same mods on
  both (the `mods` folder, the launcher's **Mods** box).
- *(test version)* Both games have the same mods but numbered them differently (one had other mods first,
  or a mod since switched off took the lower numbers). The page of the game with the odd numbering tells
  you to close the game, delete `numbers.tsv` in `mods\.merged` and join again.
- *... though both are as Setup installed them* - that is the game's own fault, not yours: please send us
  a report with **MAKE A PROBLEM REPORT** (below).

A few things can only be compared once the map is loaded - the pictures of the map's objects and the
scripts as the game compiled them; when those differ, both games start, come back to the MULTIPLAYER page
at once, and the page says the same kind of words.

After any of these the MULTIPLAYER page has a row **MAKE A PROBLEM REPORT**: it puts a zip on your desktop
(`OpenLocoland-mp-report-...zip`) and asks whether to open GitHub's page for a new report. Please attach
**both players'** zips to one report: they hold the logs of the last three matches, the refused tries with
both sides' lists of the files that differed, and this copy's list of the files a match compares - no
name, no address, no password and no code. **Report a problem** in the launcher puts the same files in
its zip.

The host's page notes the tries that failed, too: "A player tried a wrong password", "A player came
with another version of the game" (with that player's version), "The player who came does not have this
map", each with the address they came from, and the words of the files that differ, as the other page
has them, with the row MAKE A PROBLEM REPORT (the fault may be in the host's copy). After the third wrong password hosting stops ("A wrong password was tried
three times."), as it does through the internet after three players in a row who came with a wrong code,
another version or another map: choose **HOST GAME** again - through the internet that gives a new code. "The port could not be opened (another program uses it?)" means that
port is taken: choose another one, and tell the joiner.

**Two games on one computer.** To try it on your own, make a copy of the whole game folder (**Game
folder** in the launcher opens it) somewhere else, and start `Locoland.exe` in each of the two folders.
Host in one, and in the other join with the address `127.0.0.1`. Both windows keep running side by side;
the one you clicked last takes the keys and the mouse.

**If the match ends with a desync.** Both computers run the whole battle themselves and compare it all the
time. If the two games ever stop agreeing (a *desync*), the match cannot go on: it ends on both computers
at once, and each game puts a zip on its own desktop (`OpenLocoland-desync-host-...zip` or
`OpenLocoland-desync-join-...zip`), says so in a small window and asks whether to open GitHub's page for
a new problem report, as **Report a problem** does; then the game closes. Please open one report and
attach **both players'** zips to it - the two together show where the games parted. The zips hold the
game's logs, not your name: the user folder is written as `<user>`, and the network addresses and the
chat's words are left out.

---

OpenLocoland is an unofficial project; Locoland belongs to its rights holders (Gromada, ESDigital
Games, Alawar). It draws through its own layer, LocoFixDraw; up to version 0.2.14 it used dgVoodoo2 by
Dege for the graphics on current Windows.
