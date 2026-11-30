# OpenLocoland - player's guide

Version 0.2.14; the map editor is still work in progress. [Polish version: PRZEWODNIK.md](PRZEWODNIK.md)

**OpenLocoland** is an unofficial, fan-made new edition of **Locoland** (Gromada / ESDigital
Games, 2003): the original game runs with fixes for today's Windows, a few improvements, a page
of custom maps in the menu and a **map editor** inside the game. It is not affiliated with the
rights holders of Locoland.

It does **not** contain the game. It needs your own copy of **Locoland from Steam**: Setup takes
the game's files from it and puts OpenLocoland together in a folder of its own. Your Steam
installation is not changed - you can still start the original from Steam.

Contents:

1. [Installing, updating, uninstalling](#1-installing-updating-uninstalling)
2. [The first start](#2-the-first-start)
3. [What is new in the game](#3-what-is-new-in-the-game)
4. [Custom maps and POLIGON](#4-custom-maps-and-poligon)
5. [The map editor](#5-the-map-editor)
6. [Tutorial: your first mission](#6-tutorial-your-first-mission)
7. [Keys and tools of the editor](#7-keys-and-tools-of-the-editor)
8. [Questions and problems](#8-questions-and-problems)

## 1. Installing, updating, uninstalling

You need: Windows 10 or 11 and Locoland installed through Steam (any of its languages).

**Installing.** Run `Setup.exe`. It finds your Steam copy of Locoland and installs
OpenLocoland into `C:\Users\<you>\Games\OpenLocoland` (you can choose another folder). It makes these shortcuts:
- **Locoland** - the game,
- **Locoland - map editor** - the editor on an empty map,

on the desktop and in the Start menu (Setup can leave them out).

**Game language.** Setup's list shows all the game's languages. The ones you can choose are those
of your Steam copy, plus the fan translations marked **(unofficial)** (Czech), which Setup builds on
whatever language you have. If you have the Czech edition of the game (the CD "Steamland"), put its
folder, named `Steamland`, next to the Steam game's folder - or choose it as the Steam folder when
you have no Steam copy: Setup then uses its own texts and fonts for Czech. The others are greyed, with the line that gets them from Steam
(e.g. `download_depot 352130 352132` for German): type it into the Steam console
(`steam://open/console` in the browser's address bar or Win+R), wait until Steam has downloaded it
and run Setup again - it keeps your chosen language and adds the new one. Setup picks your
Windows language when it can, otherwise English, otherwise your Steam copy's own; change it in the list.

![Setup's list of languages](img/setup-languages-en.jpg)

The game folder is self-contained: the maps you make, your high scores and the logs live there.
Your profile (the player's name, the missions won, the scores, the sound settings) is kept in your
Windows user's registry, as the original kept it.

**Updating.** Run a newer `Setup.exe` and press **Update**: it finds the installed game and copies only what changed. Your own maps (in `maps\` of the game folder), your own textures (in `mods\textures\`, see [your own textures](#5-the-map-editor)) and your profile are kept.

The version you have is written small in the bottom right corner of the main menu (and in the
title of the launcher and of the game's window). To find out whether there is a newer version, press **Check for updates** in the launcher (see
[the first start](#2-the-first-start)). It asks the project's page on GitHub and says "You have the
latest version" or "New version ... is available"; then **Download** saves the new `Setup.exe` in
your Downloads folder, and **Run Setup** starts it (after a question) and closes the game, so Setup
can update it - Windows may ask whether to run a downloaded program, as it does after a browser's
download. The **GitHub** link opens the releases page in your browser instead (right-click it to
copy the address). **at start** is on by default: the launcher checks as it opens, at most once a
day and without a window - only its line, which says calmly when there is no connection; untick the
box beside the button to turn it off (it is kept at once). **Include pre-releases** under the
button (off by default) also offers test versions - releases published before a version to try it
out, which say "(test version)" after their number; without it you are offered only the stable
releases, and a test version you installed is followed by its stable release as usual. Nothing is
downloaded or installed without your click. When the button's check cannot reach GitHub (no
internet, or the project has moved) the launcher says so with the project's address, taken from
`update.txt` in the game folder - a later Setup may change that file, and you may too.

**Privacy.** The update check is the only part of OpenLocoland that goes online. What it does:
- it asks GitHub (`https://api.github.com/repos/Dysprohol/OpenLocoland/releases/latest`) which
  release is the latest - when you press **Check for updates**, and with **at start** ticked when
  the launcher opens, at most once a day (when it got no answer, it tries again the next time the
  launcher opens); with **Include pre-releases** ticked it asks for the list of releases instead
  (`.../releases?per_page=10`), and sends the same;
- the request carries only the program's name and version (`OpenLocoland/v0.2.12`, for example) -
  no name, no ID, nothing about your computer or your games; GitHub sees your IP address, as any
  website does;
- what it found - the date and the latest version - is kept in your Windows registry (the line
  "Last check ..." under the button); nothing else is sent;
- **Download** fetches the release's `Setup.exe` from GitHub into your Downloads folder and checks its
  size and, when GitHub gives it, its SHA-256 against the release's; nothing is downloaded or
  started without your click.

Untick **at start** to turn the automatic check off; the button still works when you want it.
Setup does not go online: its **GitHub** link only opens your browser when you click it.

**Uninstalling.** Run `Setup.exe` and press **Uninstall**: it removes the shortcuts and the game folder with everything in it (OpenLocoland is not listed in Windows "Apps"). The Steam game stays as it is. Copy your own maps somewhere first
if you want to keep them (each one is a folder in `maps\`, see [sharing a map](#13-save-export-and-share)), and your
pictures of `mods\textures\`.

## 2. The first start

The game starts with its launcher (the window with the Locoland picture):

![The launcher](img/launcher-update-en.jpg)

- **Resolution** - besides 640 x 480 ... 1024 x 768 the list has the widescreen modes that fit your
  screen (from 1280 x 720 up to your screen's own resolution). A bigger mode is not offered: in full
  screen part of the picture would be out of the mouse's reach.
- **Full screen** - the box under the picture. Unticked, the game runs in a **window** (the window
  remembers its place).
- **Language** - the list next to it: the languages you have (Polish, English, ...; a fan
  translation is marked "(unofficial)"). The launcher's labels change with it. If the language you
  chose is no longer there, the game starts in English, or without English in your Steam copy's.
- **FPS counter** and **Frame limit** - the row under the resolution: a small counter at the top of
  the screen and how many frames a second the game draws (60 by default; ∞ = no limit). In the
  editor's quick test (QUICK TEST, NO SAVE, Ctrl+R) the counter shows the mission's time beside it.
- **Cheat keys** and **All missions** - the two extras, off by default: the developers' keys and
  every mission open from the start (your real progress is not touched).
- **Graphics** - how the picture is drawn: **Automatic** (the default) is right for most computers. If some
  pictures come out white - the ground, the bar's icons - pick **DirectX 12** (it helped on an AMD card), or
  **DirectX 11**. It takes effect when you press OK, and an update keeps it.
- **Check for updates** - the row above OK: whether there is a newer OpenLocoland, see
  [updating](#1-installing-updating-uninstalling).

Your choice is remembered. The intro movies are skipped: the game opens on the player's screen.
Make a player (or pick yours) and the strategic map with the campaign's 20 missions comes up.

## 3. What is new in the game

The missions play as they always did. What changed:

- **A window or full screen, any resolution.** The game area of the window is exactly the chosen
  resolution, the picture and the mouse are right in a window, and the window starts in the middle
  of your screen (it also never comes back off-screen after the game was closed while minimised).
- **Widescreen.** On a big screen you see more of the map; the interface goes to the edges. Mission 1
  (a 1024 x 768 map) and the menus are scaled up to fill the height of the window. The objects and
  the shadows are drawn across the whole screen.

  ![A mission at 1920 x 1080](img/widescreen-mission.jpg)

- **The state bar across the whole screen.** On a wide screen the bar at the bottom runs from edge
  to edge instead of stopping in the middle.
- **A bigger interface.** In the game's settings (Options in the main menu, and in a mission's Esc
  menu), **INTERFACE SIZE** makes the bar at the bottom, its numbers and texts, the money, the
  minimap, the messages, the mouse tips and the cursor twice or three times as big; the map itself
  stays as sharp as before. While the page is open, the bottom of the screen shows the bar and the
  minimap as big and where they will stand. Only the sizes your
  screen has room for are offered: twice on a screen at least 960 pixels high and 1328 wide (1920 x 1080,
  for example), three times from 1440 high and 1992 wide (2560 x 1440). It
  changes when you go back to the game or start a mission. Mission 1 is a small map that is already
  shown enlarged to fill the screen, so its bar stays as it is there.
- **The minimap's size.** **MINIMAP SIZE** on the same page: **AS THE INTERFACE** (the default) or
  normal, twice or three times as big whatever the interface's size. While the page is open, the
  bottom right corner of the screen shows the minimap's frame as big and where it will stand in a
  mission. On a screen too narrow for the size you chose the minimap is as big as fits (the corner
  shows that size). A minimap bigger than the interface lets the view go a little further down, past
  the map's bottom edge, so a strip shows there and the minimap covers nothing of the map; at the
  interface's own size there is no strip. A click on the minimap still takes you to the place you
  clicked, and the bright frame that shows what you are looking at stays inside it and never gets too
  small to find, even on a huge map.
- **A second row in the factory panel.** A factory can build up to 14 kinds of cars (keys F1 - F12,
  `[` and `]`), but its panel showed ten. The 11th and further now show in a second row above the
  first, and a click on them works.
- **The factory panel stays up to date.** A car that became affordable while the panel was open (or
  whose limit freed up) stayed grey, and its click and key did nothing, until the factory was selected
  again; now it lights up as soon as it can be built, and a car added to the list appears at once.
- **The factory's list in the player's colour.** The cars a factory can build were shown reddish beside
  the green state bar; now they are green like the bar (on a custom map whose player has another side's
  colour, in that colour).
- **Your own units glow in your colour under the cursor.** Every object under the mouse that was not the
  enemy's glowed the same pale yellow, yours as the neutrals'; yours now glow a pale green (lighter than
  the selected train), the neutrals' stay yellow and the enemy's red.
- **The middle mouse button** drags the map, in the missions too.
- **Zoom with the mouse wheel.** In a mission, turning the wheel away from you brings the map closer
  (up to three times), turning it towards you shows more of it (until the map fills the screen - nothing beyond its edges), a
  little with every notch and smoothly; zoomed in, the picture stays sharp. The point under the cursor stays where it is, and the bar, the minimap,
  the messages and the cursor keep their size. Not over the interface or in a menu; in the editor too, over the map. A
  zoomed-out view takes longer to draw, so the game runs slower while it is on; a zoomed-in one is
  quicker.
- **A steady frame rate** (60 by default) instead of the game using a whole processor core.
- **Your progress carries over.** The profile you had in the original (missions won, scores,
  settings) is taken over the first time you start OpenLocoland.
- **Fixes** of crashes and mistakes of the original: a crash when the repair point took over an
  enemy car, crashes of some mission scripts, a car kind the factory could never build, the mouse
  stuck at the bottom of the screen on a second monitor left of or above the main one, sounds that
  were missing, the fort's cannon rising out of its pit in every direction, and more.
- **The translations** are completed (Polish and English): the missing tips and unit names. The
  explosive mine (**Mine**) and the mining plant (**Mining plant**) have names of their own.

## 4. Custom maps and POLIGON

The strategic map has a **second page**: the `►►►` button at its bottom right leads to
**CUSTOM MAPS**, `◄◄◄` back to the campaign.

![The custom maps page](img/custom-maps-en.jpg)

- **MAP EDITOR** (the first row) starts the editor - see [the map editor](#5-the-map-editor).
- Under it are the custom maps: those that came with the game and those you make or get from
  friends - every map folder in `maps\` of the game folder, found by itself (a folder copied in or
  deleted shows or goes even while the page is open). A long list scrolls - the arrows beside it, the
  mouse wheel, the up and down keys.
- A map that cannot be opened (its folder gone, its ground image or script missing) says why on the
  line under the list.
- A click on a map shows its briefing; **START GAME** plays it like a campaign mission.
- The hammer and wrench right of a map's title (**Edit the map**) opens that map in the editor.

**POLIGON** is a ready mission made with the same tools as the editor: the enemy has built a
bastion in the east - a fort with two guns guards its gates, behind it stand its factory and repair
point, and new trains come out of the factory. Break through and destroy them. The enemy's trains
patrol its lines, and a loop of track east of the bottom line gives you room to manoeuvre.

![POLIGON in play](img/poligon-en.jpg)

A custom map is not a campaign mission: winning it does not unlock missions or add to your
campaign score, rank or the hall of fame. It keeps its own high score table, "restart the mission"
in the Esc menu plays it again, and after it the menu comes back on the custom maps page.

## 5. The map editor

The editor is the engine's own editor mode, which the authors used for their maps and which the
game never offered: what you place is what the game plays. You can open any map in it - a new
one, POLIGON or a campaign mission (save a campaign map under a name of its own before changing it;
POLIGON and the template too - every update of the game writes them again, so the editor always saves
them under a new name, proposing e.g. `poligon1`).

**Starting it:** **MAP EDITOR** on the custom maps page - the game starts again in the editor, on a
new empty map of 2048 x 1536 grass that has no name yet (NEW MAP). The desktop shortcut **Locoland -
map editor** opens one straight away. `Ctrl+S` (or Menu → **SAVE MAP**) saves it: the first time it
asks for the name - type e.g. `bridge_1` and the map goes into a folder of its own,
`maps\bridge_1\bridge_1.map`, and onto the custom maps page. A new map never saved is gone when you
leave it (another map, back to the menu, exit), so trying the editor out leaves nothing behind.

![The editor](img/editor-factory-en.jpg)

What you see:

- **The map** as authored, standing still: the level is *held* - nothing moves, no script runs.
  Outside the map there is a dim grid and the map's edge has a frame (you can scroll 300 px past
  the edge, more with a bigger **EDITOR INTERFACE**: the track goes on out there).
- **The bar** at the bottom in the look of the game's state bar: tools 1 - 0 in its slots, more
  tools in the **strip** above it. The chosen one is framed. Above the strip, the chosen tool has a
  **row** of its own settings: the kind of rail and its ramp, or the gravel bed, for Track, the textures
  for Paint the ground, the list of cars for Vehicles, the theme's objects for All objects.
  Factory, Repair point, Fort and Mining plant place the army chosen in the palette's army row (A, or a click on the
  flag marker above the knobs; AS IN THE MISSIONS: each its own) - the flag shows that army in the colour it has on
  this map, and the preview at the cursor shows the object, its guns and parts in that army's colours.
  Beside it a lamp shows the player's side of the map (a click: Mission settings). In the
  bottom right corner is the game's minimap; a click on it moves the view there.

  ![The Track tool's row above the bar](img/track-row-en.jpg)

- **The status line** at the top: the tool (or the one under the mouse), the undo and redo counts,
  "not saved" and the last message - why something could not be done is always written there.
- **Hints**: when the cursor rests a moment, a few words beside it give the keys of the tool, e.g. for
  Track "click: start / end, Ctrl+wheel: ramp, V: kind"; the next move takes them away. Over a button or a
  row - the bar's entries, the round buttons of a window, a window's rows, the palette's magnifier - what it
  does stands right beside it (the status line says it too). **HINTS UNDER THE CURSOR** at the top of the
  Menu panel turns them off and on.
- **Music** in the top right corner: the file's name, `|<` the one before, `>` plays it while you edit
  (`||` stops it), `>|` the next - to listen through the game's music and pick the map's in Mission
  settings. Off at first; the editor remembers whether it played and which file. **QUICK TEST, NO
  SAVE** and **PLAY THE SAVED MAP** play the map's own music.
- **The ? and menu buttons** at the left end of the bar (where the game has its pause button).
  **?** (or F1) opens the help: 36 pages with everything of this chapter in short. It starts on
  its **contents**: the categories - BASICS; TRACK AND TRAINS; OBJECTS; MISSION, SAVING; GROUND;
  ARRIVALS, FACTORIES - on the left, the pages of the one under the mouse on the right - a click opens
  one. A page has its category for the title and its number (5 / 36); the arrows, Page Up / Down and
  the wheel turn the pages, and **CONTENTS**, `Esc` or the right button go back to the contents.
  **To find something, type a word** (or click the magnifier at the window's bottom right first): the
  field under the window shows it, and the help lists the pages that have every word typed - in the
  title or the text, in capitals or not, with or without accents, in your language or in English -,
  the best first, each with the line where the word is. `Up` / `Down` and `Enter` or a click open one,
  with the words lit and underlined; `Esc` goes back to the list, and `Esc` there clears the search.

  ![The help's contents](img/help-contents-en.jpg)

  ![A page of the help](img/editor-help-en.jpg)

  The **menu button** opens the editor's menu with every command - **NEW MAP**, **LOAD MAP**, **SAVE
  MAP**, **EXPORT MAP**, **IMPORT MAP**, **RENAME OR DELETE**, **MISSION SETTINGS**, **MAP SIZE**, **PLAY THE SAVED MAP**,
  **UNDO**, **REDO**, **CHECK THE TRACK**, **QUICK TEST, NO SAVE**, **BACK TO THE MENU**, **EXIT THE GAME**; the status line
  says what the one under the mouse does. `Esc` opens it too, when no panel is open and nothing is
  under way.

  ![The editor's menu](img/editor-menu-en.jpg)

  Every editor window (the help, the menu, All objects, Vehicles, Train arrivals, a factory's panel) has the
  same **seven round buttons** down its left side, where the game's Esc menu has its own; from the top:
  **Mission settings**, **Undo**, options (always dark: the game's settings are in the main menu, or under
  `Esc` while the map runs with **QUICK TEST, NO SAVE**), **help** on this window, **the army**, **back to
  the menu** (it asks first: whether to save the changes, or with nothing to save whether to go back) and
  **back to the map**. The army button is a flag in
  the colour that army has on this map; a click steps AS IN THE MISSIONS, OURS, ENEMY, NEUTRAL, PIRATES - the
  same choice as the window's **ARMY** row (in Train arrivals the arrival's **WHO**). A dark button does
  nothing in that window; the one under the mouse is named beside it. The round socket at the
  bottom right holds the **magnifier** of the search - in All objects, Vehicles and the help; in Train
  arrivals, a factory's panel and the menu, which have no search, it is grey and dim, with no field
  under the window.

**A bigger editor:** **EDITOR INTERFACE** in the game's settings (under **INTERFACE SIZE**) makes the
editor's bar, its rows, the status line, the hints, the ? and menu buttons and every panel twice or three
times as big, apart from the game's own interface; the map stays as sharp as before. It is offered as the
game's is (twice from 1920 x 1080, three times from 2560 x 1440) and shows the next time the editor is
drawn. **QUICK TEST, NO SAVE** shows the game's bar at the game's size.

**Moving around:** the screen edge, the arrow keys, or drag with the middle mouse button.

**Zoom:** the mouse wheel over the map shows more of it (down to the whole map where it fits) or brings it
closer (up to three times), the point under the cursor staying where it is, as in a mission; `Ctrl+0` goes
back to 100 %. What the wheel did for the tools before - turning, a brush's size, the Track tool's ramp, the
scatter's radius - is now Ctrl+wheel (Shift+wheel and the keys as before); over the bar and its rows the
wheel does nothing, and in an open panel (the help, the palette) it turns the pages as before. The status line says how far you are zoomed. The bar, the rows, the panels and
the status line keep their size; everything on the map - picking, dragging, the tools - works as before.
Zoomed out the editor draws more and runs slower. Run the level starts at the game's own zoom, and coming
back you get yours again.

**Your own textures** (the first mod support). Put pictures into the folder `mods\textures\` of the game
folder (Setup makes it, with a note) and **Paint the ground** has them after the game's textures, behind
**OWN:**, in the order of their file names; the name under the mouse and in the status line is the
file's name. PNG, BMP or JPEG, from 8 x 8 to 1024 x 1024 pixels, at most 32 of them and 4 million
pixels together (sixteen of 512 x 512, for example); a small one repeats more often - 128 x 128 to
256 x 256 is about the game's scale.
A picture is laid side by side as it is, every copy upright (for a ground without seams use one made to tile).
The row's **TURN** (0, 90, 180, 270; also R and E) and **LAYING** (**SIDE BY SIDE** or **MIRRORED**) set how the chosen texture is laid - the game's own textures too, which start mirrored as they always were.
A PNG's transparency is kept: its transparent parts leave the ground as it was, half transparent ones blend with it.
The folder's `_README.txt`, in your game's language, says all this; Setup writes it again at every update.
The editor reads the
folder when it first needs the textures, so start the game again after adding pictures. A picture it
cannot take (broken, too small, too big, one too many) is left out: the row says **LEFT OUT:** and how
many (so does the status line), `logs\LocoFix.log` which and why. What you paint goes into the map's own ground picture,
so a saved or exported map shows it on any computer, without your pictures. Setup's updates do not
touch your pictures there. Use only pictures you have the right to use - your own, or ones whose licence lets
you put them into a map you share.

**The basic editing** (the Select tool, key 1):

| Action | How |
|---|---|
| select | click an object (a car or unit before any other object, those before the rails; the smallest of them under the cursor); the circle marks it |
| move | drag it |
| turn | R / E or Ctrl+wheel |
| raise / lower it | PgUp / PgDn by 4 (with Shift by 16), or Shift+wheel, from 512 below the ground to 400 above; Home puts it back on the ground - the status line shows its height above the ground |
| change its army | A: ours, enemy, neutral, pirates - the flags change colour (while placing, A sets the army of the next object) |
| delete | Del (Shift+Del: a whole train); the Delete tool: a click, or a drag with the button held deletes everything the cursor passes over (one undo step); Shift+click: a whole section of track |
| undo / redo | Ctrl+Z / Ctrl+Y - every change; the last 500 steps are kept |
| its panel | the right mouse button on it |

**Placing.** An object goes where you put it, over other objects too. Near a rail a factory, a repair
point, a fort, a mining plant, a semaphore, a money crate, a wreck and the track's pirate pieces snap
onto the track the way the missions have them - the preview shows where and the status line says
"onto the track"; with **Shift** held, or with no track near, it stays where the cursor is, turned as
you chose (a factory or repair point there gets no line, a semaphore none either). A **mine** goes onto
a rail point only. Nothing is placed in a **factory's door** (its middle): the factory deletes what
stands there when it builds a car. A **flag** flies on a flagpole of its own where you put it, facing
the wind like all the missions' flags; with Shift over a flagpole or a station it goes onto it,
replacing the flag there. R / E turn a pole's flag, Shift+R / E a station's.

The **object's panel** (right button) has its army, turning, its height (lower, raise, on the ground) and delete, a semaphore's colour and
its line, and - for a fort, a mining plant or a citadel - the gun in each of its sockets (empty, a
cannon or missiles; while the panel is open the sockets are numbered on the wall, and a click on a
gun opens its host's panel). The right button elsewhere or Esc closes it. In every panel - an
object's, the Arrivals panel, a factory's - the status line at the top says what the row under the
mouse does, and what you can click is in brackets, [LIKE THIS]; the other texts say what a row is or what
is set.

![A fort's panel](img/editor-fort-panel-en.jpg)

## 6. Tutorial: your first mission

We will make a small mission: the player's train arrives from past the west edge, the player has
a factory and a repair point; the enemy has a fort with two guns on the line and a train on patrol.
The mission is won when the enemy has no units left.

### 1. A new map

The editor starts on an empty 2048 x 1536 grass map - you can build the mission right on it and
save it under a name of your own (`Ctrl+S` asks for it the first time, e.g. `bridge_1`). For another
ground or size, Menu button → **NEW MAP**:

![The New map dialog](img/new-map-en.jpg)

- **Name** - the map's name, which is also its folder in `maps\` (e.g. `bridge_1`: the map is
  `maps\bridge_1\bridge_1.map`). Up to 64 English letters, digits, spaces and the signs Windows allows
  in file names.
- **Ground** - *an empty map* of one texture (grass, sand, snow, rock ... - flat and bare, to paint
  on), *a meadow*, or the terrain of one of the campaign's maps.
- **Size** - for an empty map or a meadow: from 512 to 4096 px each way in steps of 256 (`-` and
  `+`), and at most 4096 x 3072 as a whole (a wider map must be lower: the editor keeps the ground's
  picture in memory, and the game has 2 GB), or a preset: 1024 x 768 (small, like mission 1),
  2048 x 1536 (most missions), 3072 x 2304 (big). The line under the presets says when a map is big
  (over 3072 x 2304 as a whole: save often while painting it) or too big. Take 2048 x 1536 for a
  start.

OK - the editor opens the new map. It already has a mission script and texts made from the
template; you will fill them in at step 10. (**MAP SIZE** in the menu changes the size later: a
smaller map loses the ground and the objects past its new edge - the track may go on 300 px further,
out of sight.)

### 2. Paint the ground

The strip's **Paint the ground**: its row of buttons above the bar has the textures (grass, light
grass, forest floor, sand, desert, snow, ice, rock, dark rock, lava, swamp, lake bed, lawn, lush grass,
tall grass, dry grass, autumn grass, dry scrub, bog, flagstones, dry clay, scree,
snowdrift - taken from the campaign's maps, each named above it under the mouse -, the meadow - the
ground of a new *meadow* map, which never repeats and meets that ground without a seam; it has no
TURN or LAYING -; then your own, if you
added any, see [your own textures](#5-the-map-editor); `[` and `]` pick them too), **SIZE** (8 - 200 px; Ctrl+wheel too), **STRENGTH**
(how much a pass covers: lower it to blend textures) and **EDGE** soft or hard. Paint by dragging
with the left button; the right button (or Shift+drag) puts the original picture back; Alt+click
takes the texture under the cursor (also one of a picture painted and saved before). A stroke begun on
the map goes on under the bar and its rows until you let go of the button. Paint a sand path where the track will run and some
patches of other textures. The painted picture is saved with the map.

### 3. Water, swamp, lava

The strip's **Water and lava**: its row's **KIND** (light water, dark water, swamp, swamp 2, lava; `W` cycles them) and **SIZE**; drag to lay it. Dragging one kind over another replaces it in whole 128 px squares - one kind a square, as the game draws water -; the squares a stroke would replace are outlined before you paint. The right button or Shift takes any water away - on a map saved before, and on a mission's own lakes, it gives back dry ground as high as the land around, coloured like the ground nearby. It lowers the
ground into a basin with a shore, lays the water's surface and adds its effects (circles on the
water, bubbles, lava eruptions) and a region where explosions splash. Shift+drag takes it away.
One kind of water has one level on a map, as in the missions. An infantry robot that walks into
lava - below the lava's level where the lava covers the ground - dies there; water harms nobody
unless a map's script says so (missions 11, 16 and 17 do).

The other way is the **Region of light water** (All objects, theme **Effects**): a rectangle of
water with straight edges and no shore or effects - a pool, a flooded field, or more of a lake's
surface. Placed, it lies 2 levels above the highest ground under it, so its water shows over the
ground; placed over a light-water lake of the Water tool it takes that lake's level (one surface).
Its size goes by whole tiles of the water (128 px). Which to use: a lake, a river or lava with a
shore - the Water and lava tool; a flat sheet of light water - the region.

The third way is the missions' own (help page 32): the **Region** tool's row **MAKES** - light water,
dark water, swamp, swamp 2 or lava. A drag lays a sheet of that water over the rectangle at one level
(a new one just over the ground), Shift+drag takes it away, **THE WHOLE MAP** lays it everywhere under
the ground, and **LEVEL** `-` `+` raise or lower the whole sheet. It shows only where the ground is lower
than its level: lower the ground under it with Ground height for a lake or a lava pit (keep it 5 levels
or more under the ground where it must not show), or raise the sheet to flood. A map's script can
raise and lower it during the game as mission 15's flood does - Mission settings' **Rising water** writes
that for you (step 10).

The **Ground height** tool shapes the ground with its row of buttons above the bar: the mode -
**RAISE/LOWER** (the left button raises, the right one lowers), **FLATTEN**, **SMOOTH**, **RAMP** (drag
from one point to another: an even slope between their levels, for a driveway up to a plateau) and
**ROUGH** (a slight random unevenness); **SIZE** (Ctrl+wheel too), **STRENGTH** (how fast it works)
and **EDGE** soft or hard (hard for cliffs and plateaus). Shift flattens and Ctrl smooths for a stroke
without changing the mode; `M` steps through the modes. The brush goes on while you hold it still,
and the level under the cursor is always in the status line. The ground's picture follows: a hill shows as a
shaded hill and hides what stands behind it, in the editor and in the game (the picture is saved
with the map; on a campaign terrain it becomes the map's own). Contour lines every 4 levels show
the heights while the tool is chosen; `H` shows them with any tool. **Flatten** takes the level
where the stroke begins - begin it on the track to make a plateau at the track's level - or the level
you take with Alt+click. Objects
stay on the ground; the tool leaves the track and the ground beside it alone - the row's **TRACK: NOT
COVERED** -, so rails stay in sight in a cutting; **COVERED** lets the brush change them too, and the
terrain may go over the rails.

An object can stand higher or lower on its own: select it and press `PgUp` / `PgDn` (or Shift+wheel,
or HEIGHT in its panel) - from 512 below the ground (sunk into it) to 400 above; `Home` puts it back on the ground. Train cars and rails stay on the track.
A few units and guns are always put on the ground by the game itself; the status line says so.

### 4. The main line

**Track** (key 3). Click to start a section - at the end of a rail of the map or anywhere - and the
next click lays it toward the cursor - **one rail** when the cursor is near the start, a whole **run**
of straight rails and curves toward it when it is farther - and ends it; the click after that starts
a new section (at the end of a rail within 20 px, so going on is one click more). The right button
(or Esc) cancels a section started, and a click of the mouse wheel deletes the rail under the cursor (Ctrl+Z puts
it back). The preview always shows the rails the click lays; the tool lays what you click - over other
track, across its joints, a dead end, a sharp turn, the same rail again. Only a 7th rail at one point
is not laid (the game allows 6): its ends are **red** and the status line says so. Good track to know:

- one step is 71 x 50 px or its half (the rails' lattice);
- a turn goes through a **curve** (a straight rail does not join a diagonal directly); a sharper turn
  is laid, but the trains reverse there;
- a **junction**: start a new line at a point of an existing line - a branch is a straight rail and
  a curve with the same middle, a **Y junction** like in the missions;
- a **crossing**: lay a line on across any track, also across the point where two of its rails meet;
  trains cross it but cannot turn onto the other track there. Help page 23 describes the lattice.

**Joints.** Two rails join only where their ends meet pointing opposite ways at the same height, so
track can look joined and not be. In the Track tool every end of track has a small **yellow** mark - a
siding, a line beyond the edge - and a **red** one shows where the track looks joined but is not, or
where trains can only turn round: an end a few px short of another rail, rails meeting at two heights or
at an angle, a V (two rails from one point with nothing going on), an end that only touches another
rail's side. The marks ask the rail network the game builds when the map runs, so they tell where the
trains go on, not only how the track looks. The third status line counts them.
While you lay a line, the preview's end is **green** where the click joins the track and **orange** where it
ends at a rail without joining it; the status line says why. **SNAP: ON** in the row (the default) lays
such a click's last rails again so that its end meets a rail end nearby and joins it - the preview shows
it; **OFF** lays the rails exactly as clicked, for tracks meant to stay apart. Menu -> **CHECK THE TRACK**
goes through the places to look at one by one - the camera on each, a yellow ring round it and a line
saying what is wrong; `J` the next, `Shift+J` the one before, `Esc` done. Help page 33 sums it up.

Lay the main line the way the missions do: from **past the west edge** (scroll out over the grid)
along the map, so the trains come and go out of sight. Then a spur for the factory: a branch off
the line through a Y, a straight piece ending in a **dead end**.

The row above the bar starts with the Track tool's two modes, **LAY TRACK** and **PAINT BED** (below). LAY TRACK's
row has two choices, each shown as pictures. **RAIL** is the rails themselves: plain, swamp (thin rails without
sleepers) or ice (rails on light trestles), whole or destroyed. **UNDER IT** is what goes under them: nothing, a
gravel bed (meadow, ice, volcanic, desert), the swamp's wooden supports, or a bridge (arched, brick arch or span).
The two mix freely - plain rails on the supports, bare swamp rails, swamp rails on a bed - and the pictures show
what you get, each bed and the supports with a piece of rail lying on it. While you lay, the preview shows what
goes under the rails too. A line on the supports stands above the ground like the swamp lines in the missions;
start it over water and it stands above the water instead. A click on the end of a rail goes on the way that track
is (its rails and what is under them); you can still change either choice before the next click. With a bridge
under the rails, the bridge's pieces go under the straight stretches, joined end to end, with the rails on the
deck; curves and ramps get no bridge (the status line says how many). The row then also shows the bridge's
**HEIGHT**, as in the Bridges tool: at the track's level the bridge shows where a valley or water lies under it.
The rails and their bridge are one undo. `V` steps through the six usual kinds (plain on a bed, swamp on the
supports, ice, and the destroyed ones), and the status line names the result. The row also sets whether the rails
go up, flat or down: `PgUp` / `PgDn` or Ctrl+wheel make every rail laid climb or descend a step after the one before, until you change it (ramps onto higher
ground: each ramp 11 levels; the status line shows the level). Rails on the ground keep the ground
just above them (a hill in their way is cut down to them); a ramp or a raised line leaves the ground under
it as it was and stands on its gravel bed, which looks like an embankment - unless the row's **GROUND
UNDER RISING RAILS** (or `G`) is **SOFT** or **HARD**: then the ground is raised under the climbing rails,
with a wide or a short slope (one undo with the rail). For a line on a hill, lay it up its ramps first, then raise the ground around the top and
flatten it starting on the track. `B` switches the gravel bed under new rails on and off (the kind kept). The wheel's click, Del
or the Delete tool removes a rail; Shift+click with the Delete tool removes a whole section.

**The gravel bed.** The bed is an object of the game under each rail, as most missions have it.
New track gets the bed chosen in the Track tool's row, **UNDER IT** (meadow, ice, volcanic, desert
or none; `B` switches it on and off). To swap the bed of track already laid - the meadow one for the volcanic,
say - **Track** -> **MODE: PAINT BED** -> **LAYS: OBJECTS**: pick a bed picture in the
row, then drag along the rails - dots show which rails the brush reaches - and they get that bed
instead of the one they had; the right button or Shift takes their beds away (also a loose bed left
by an older version of the editor), **UNDER THE WHOLE TRACK** swaps every rail's at once. Nothing is
dropped loose on the ground, and the picture is not touched. (A gravel bed picked in the palette - the
**Railway** theme - or in the Decals strip opens PAINT BED with that bed. Paint the ground paints textures
only.)

**LAYS: BAND** is a different thing: it paints a band of gravel into the ground's picture under
the rails the brush goes over, as three missions did instead of laying objects: **KIND**, **WIDTH**
(28 px, as the missions have it), **SIZE**, **STRENGTH**, **EDGE**; the band follows curves,
switches and ramps and leaves the rails' bed objects alone. The right button puts the original
picture back, Alt+click takes the kind, **UNDER THE WHOLE TRACK** paints it under every rail of the
map at once. A stroke is one undo.

![The gravel bed under a junction](img/paint-bed-en.jpg)

### 5. Train arrivals

**Train arrivals** (the strip) opens a panel with the trains that come onto the map during the mission -
the player's train at the start, reinforcements, enemy waves. It first lists them, one arrival in two
lines of plain words ("1. OURS, ENTRY 1: Engine + CARS: 1", "AT THE START, ONCE"); a click on one
opens it, **+ NEW** makes one, **COPY n** and **DELETE n** act on the one opened last.

![The Arrivals list](img/arrivals-en.jpg)

An arrival has one thing a row (a new one comes as a train of ours that drives to a point):

- **WHO** - ours, the enemy, the neutrals or the pirates;
- **CARS** - in the train's order. On the left what goes for the whole train: **+ CAR** adds one at the
  end from the Vehicles palette, **TEMPLATE...** lists the authors' trains by name. A click on a car picks
  it (again: none), and on the right are its own: **< n >** moves it (n is its place), **+ AFTER** adds one
  right after it, **REMOVE** takes it away - all of them at once. Hold a car (or **+ CAR**, **+ AFTER**)
  down and the units open above it: let go on one to put it in that car's place (or add it). The locomotive may stand anywhere in the train;
- **ENTRY** - **PICK**, then click the main line **past the west edge**, at least two cars from the
  end of the track: the train is made there, car behind car (without lights at the entry the whole
  train lies behind it), and sets off once it is whole;
- **WHEN** - **AT THE START**, **AFTER** a time, **WHEN THE PLAYER HAS NO TRAIN** or **WHEN THE PLAYER
  PAYS** an amount (those two **NOT BEFORE** a time);
- **REPEAT** - **ONCE**, a number of **TIMES** or **WITHOUT END**, **EVERY** so many seconds;
- **THEN** - ours, the neutrals' and the pirates' train **STAYS**, **DRIVES TO A POINT** or **PATROLS**
  between two points; the enemy's **ATTACKS**, **GUARDS A POINT** or **PATROLS** (the game's AI does
  it). **PICK** the points on the track, off the main line;
- **MESSAGE** at the top right, **YES** or **NO** ("reinforcements have arrived", for ours and the
  enemy's).

The strip above the title names a real problem with the button that mends it - no entry yet (**PICK THE ENTRY**),
no lights at the entry (**PUT LIGHTS**: a pair of posts the first place inside the map and their line,
which pushes the train in - the entry's line and its lights are one thing, as in the missions) or lights
on the way in without a line to them (**LINE TO THE LIGHTS**), no locomotive in the train, no point. A
wave waits while a train stands at its entry. The arrow at the bottom left, Esc or the right button go
back to the list; a click on an entry or a point on the map opens its arrival, and an entry dragged with the
Select tool moves along the track - every arrival from it comes from where it is let go. Every change is undone
with Ctrl+Z. Maps made with an older version keep their reinforcement and the enemy's start trains of
their script (shown as marks on the track; a click on one opens this panel) until **CONVERT TO
ARRIVALS** in the panel: the start trains then stand on the map as trains with their orders (patrol or
attack), editable like any train.

### 6. The factory, the repair point, one-way lines and semaphores

**Factory** (key 5) and **Repair point** (key 6) go where the authors put them - the preview
shows where; away from the track, or with Shift, they stay where the cursor is, without a line:

- a **factory** at the **dead end of a spur**, turned the way out. It comes with its **exit line**:
  a one-way line along the spur (built cars appear in the factory and are pushed out) and a red
  semaphore at it;
- a **repair point** on a **straight piece** of track, turned along it like a gate. It comes with a
  one-way line through it (trains are pushed through and every car is repaired) and its semaphores.
  `R` or `E` (or **TURN: ROUND** in its panel) turns it round on its leg: the line then
  runs the other way and the semaphores change places.

Dragging one of them moves it, with its line and its semaphores, to the nearest right place (dropped away from the
track or with Shift: where it is dropped); deleting it deletes them too. Its semaphores are those at
the ends of its line, also one you moved closer or along the line - in a map loaded from a file too;
one of its own colour, facing its trains, at each end. Its line is the one the editor made for it, or else a
line that runs through it: one that leaves the factory from its dead end - for example its exit line with the
end dragged onto the other branch at a switch, so its trains leave that way - or one over the repair point's
track. Such a line counts as the building's in play (its trains, its capture), but moving or deleting the
building leaves it where it is, with its semaphores; the building gets no second line where one runs through
it. A line's panel says **BUILDING'S: YES / NO** (`B`): NO makes it a line of no building at all. In a mission opened as it is the lines belong to the mission's script: moving a
building changes no line and no semaphore - save the mission under a new name first. Any other semaphore - moved far away, another colour, turned the other way, a second one at the same end - is not the building's and stays where you put it. A **blocker** (the buffer stop, in the RAILWAY group of All objects) is placed freely and
turned with R / E like any object: set it at the end of a track yourself.

**One-way lines** (**Push line**, key 4): a line on the track no train may enter against its
direction, as the missions mark the entry onto the map, the exit, the factories and the repair
points. Click its beginning and its end on the track - on the map a line has a bar at its beginning
and arrows the way it runs, and the mouse over it tells what it does; then, on a selected line - the status line names its beginning, its end and what it does; in the
Select tool too a click on a line's bar or arrow selects it, and the right button opens its panel -, `T` switches
pushing on or off, `R` turns it round, `S` puts its semaphores, `B` makes it its building's or no
building's, Del deletes it. Drag a line's bar or arrow to move that end to another point of the track
(its semaphores go with it); a point no track leads to from the other end leaves it as it was. Make two:

- the **map's entry**: from the main line's end past the edge onto the map, pushing on - if the
  arrival's **PUT LIGHTS** (step 5) made it, it is there already;
- the **map's exit** at the other end, short and pointing into the map, pushing off - so no train
  drives off the map.

**Semaphores** (keys 8 green, 9 red) are signs only - they show the way of the one-way lines and
stand beside the track, to the right of the trains they face, as in the missions: one goes on the
side of the track you point at (`R` / `E` or Ctrl+wheel: the other side), and on a placed one `R` / `E`
turn it round - it goes across the track to the trains of the other way; the status line and its
panel (FOR TRAINS) say whose it is.
`T` switches the colour. A semaphore you place gets its own one-way line at once, as the missions'
semaphores have them, and the preview shows it: a **green** semaphore's way in is drawn green, a **red** one's stop as a short red mark in front of it, ending at it: a **green** one
lets the trains it faces in (the line comes from them and pushes them past it), a **red** one stops
them at it (the line comes from behind it, and they may not go against it). A green and a red one
across the track from each other share one line - the map's entry, if you put them where the main
line comes in. Turning it round, `T` or moving it changes the line, deleting it deletes it (unless the
other one of a pair still has it). One put at an end of another line belongs to that line and gets none; `L` (green) and `Shift+L` (red) give a
selected semaphore its own line all the same, and its panel's LINE row takes it away (NONE).

**What a factory builds**: the right button on a factory, **WHAT IT BUILDS...**. For your factory
(and a neutral one, whose list is yours once you capture it) click the units it may build - they keep
the game's order and keys F1-F12, [ and ]; for the unit clicked last **IN THE LIST** sets from when (at
the start or after a time) and **AT MOST** how many of them the player may have. In the game the
factory's panel shows it: a car with a limit has a counter in its icon's bottom-left corner (`1/2`: one
of the two allowed is on the map or in a factory's queue; at the limit the car is grey), and a car that
comes later stands after the others, grey, with the time left (`1:30`); the mouse tip over it says the
same in words.

**What a factory builds by the script - its plan**: the enemy's factory shows the trains its AI
builds (only the enemy has an AI), in the second tab **TRAINS IT BUILDS** of yours, a neutral one or a
pirate one the trains the map's script orders it to build. A list of them, and a screen for each,
like the Arrivals panel: the **TRAIN** (its cars in order - the locomotive anywhere -, **+ CAR**,
**TEMPLATE...** the authors' trains), **WHEN** (**AT** a time, **AFTER ANOTHER** - so long after the
train before it in the list is made -, or **WHILE** a condition holds, e.g. the player has fewer
trains than n, not before a time), **REPEAT** (once, n times or without end, every so long - **AFTER
THE LAST IS MADE** or after **ITS LOSS**) and **THEN** (the enemy's attacks, guards a point
or patrols; the others' stay, drive to a point or patrol). A train of yours, the neutrals' or the
pirates' is built car by car when the factory is free and its side has the money for the next car (the
price under each), whatever the factory's list, and only while no train stands on the factory's **exit** -
its exit line, or just past the line's end where the new train comes out (the list then says **A TRAIN ON
ITS EXIT: THE PLAN WAITS**); trains parked beside the factory do not hold it. A map saved before v0.2.13
keeps its old script, which waited while any train stood near the factory, until it is saved again in the
editor. The enemy builds one at a time while fewer of its trains
attack than **AI...** allows. **AI...** has the authors' other settings of the enemy, a line on each:
whether a lost start train is built again and after how long, the start trains' raids, when raids begin
and how long they last, the clever attack, and whether its guns fire at neutral trains (**NEUTRAL
TRAINS: FIRES** or **ONLY WHEN HIT**). Everything except a train at a time once needs a map
that runs arrivals (older maps: CONVERT in the Arrivals panel).

![The enemy factory's plan](img/factory-plan-en.jpg)

### 7. The enemy

- **Fort** (key 7, the enemy's): it goes **onto the track** - it is a gate the trains drive through - and
  turns along its track by itself, on straights, diagonals and curves alike, to the nearest of its eight directions, its
  guns with it, as the missions' forts stand (`R`, `E` turn it round while you place it; a placed fort still turns every
  way with `R`, `E`, Ctrl+wheel). The mining plant does the same. It comes armed: its panel (right button) sets the gun in each socket - a cannon or
  missiles. The fort itself cannot be destroyed; its guns can.
- **All objects** (key 0) opens the palette with the game's objects by theme (meadow, forest, desert,
  ice, volcanic, swamp, park, pirates, city, industry, railway, flags and crates, wrecks, units and
  creatures, effects, others) - each object in one theme, a decal in the theme of its land, the
  objects no mission uses among the rest of their land or kind, and in **OTHERS** what fits no land
  (a green metal swamp works, a white palace, the earth, stone and mineral pillars). A day or night
  lamp, a destroyed factory or a polar rat sliding are not in it: the game makes them itself (the lamp
  of the railway theme lights up at night). A **polar rat** placed from the palette walks and slides
  down a slope in a loop, as the rats of mission 16 do - its route begins where you put it and moves
  with it; it looks best on an icy hill, as there.
  The brick arch and the truss span go onto the track with `N` (ONTO TRACK) under the rails, as the
  white arch of the missions; the earth, stone and mineral pillars set the grid to 50 px, so `Ctrl+G`
  lays them side by side and `Q` gives each a look at random. An effect that shows nothing while you
  edit has the editor's cyan mark and its VID number as its icon. The **pipeline** (industry) is laid
  as a line: drag from where it begins to where it ends; a line started at the end of the last one
  goes on from it, so a bend is a few lines one after another.
  Click one, then place it. To find an object, type while the palette is open: its VID number or a
  part of its name (the Backspace key takes a letter back) - the page shows what matches, Enter takes
  the first, Esc clears the search. Under the icons the **ARMY** row
  sets whose it will be - AS IN THE MISSIONS, OURS, ENEMY, NEUTRAL or PIRATES (the Vehicles palette
  starts on ours); `A` while placing does the same. Here are the **mining plant** (one gun socket; it
  goes onto the track like the fort, as 29 of the missions' 30 do),
  the citadel, walls, buildings, robots. A **wreck** (a burnt
  cart or car) put or dragged near a rail goes onto the track, along it (`R` turns it round), as the
  missions have them; elsewhere it stays where you put it. In the game a train runs it over and
  crushes it - it does not stop the train.

  ![All objects](img/editor-palette-en.jpg)

- **Citadel** (pirates): it stands over a **diagonal track**, with its tower, the grates of its gate
  and its corkscrews, as one object. In the game, while its tower stands, its gate stops and hits whatever of another army than
  the tower's comes near (the neutrals aside); without the tower it is harmless.
- **Charybdis** (swamp): it goes **on the track** - the track runs through its mouth -, with its
  eye, teeth and guns, as one object. It pulls in the trains of other armies that pass it and eats
  yours; its guns sleep until it is hurt. Kill
  its eye to destroy it.
- **Fly nest** (units and creatures): its panel chooses **GREEN, IN WAVES** (waves of green flies)
  or **GREY, ON GUARD** (grey flies when your trains come near, a swarm when it is destroyed).
- **Mine** (units and creatures): it goes onto a rail point, in the army of the palette's row. The
  editor marks every mine with its army (MINE: ENEMY); in the game only its own army sees it - a train
  of another army sets it off, its own trains stop in front of it (the mine closes its rail point to
  them once the level runs).

- **Trains**: the strip's **Vehicles** opens the cars - locomotives, combat cars, supply cars
  (ammunition, repair car, tankers), civil cars, obstacles; the row above the bar shows all of them, group
  after group (its arrows turn the pages, `[` `]` step through them, its label names the chosen car's
  group and its number, e.g. COMBAT CARS 5 / 23). A car goes on the track under the
  cursor (where two tracks are near, the nearer one); next to a train's end on that track it is coupled
  to it. Make the enemy's train: choose **ENEMY** in the
  palette's **ARMY** row (or `A` while placing, or `A` on the placed train), then a locomotive and a
  gun car. `U` uncouples in front of the selected car, `Shift+U` behind it (nothing moves), `C` couples to the train met along the same track (not one on a parallel
  track), `R` turns the train round, `E` turns one car round in its place (a locomotive backwards in the
  middle, a gun car at the end), a drag lays the train on the track under the cursor - when it does not
  fit there (a dead end too short, another train) it stays and the status line says why. A train needs a
  **locomotive** to move. The pirates' small **Engine** (VID 5) is the game's mark for where reinforcements
  arrive on a map with reinforcement waves: the game takes it away when the map starts (only one, if there
  are more - the status line names it when you select it), and the status line says so when you place it
  or give it the pirates' army.
  On a map made in the editor without waves it stays as a train when it stands on the map (beyond the
  map's edge, where the missions keep theirs, it is taken away all the same), and in another army it
  stays; a campaign mission opened as it is still loses it, and CONVERT takes it away as the authors' mark.

  ![The Vehicles row above the bar](img/vehicles-strip-en.jpg)

- **A patrol**: the train's panel (right button) → ORDERS: **PATROL...**, then click the far end on
  the track. The train drives to and fro between where it stands and that point. Pick it inside the
  map: past the map's entry, whose one-way line no train may enter against its arrow, the train cannot
  go - the status line says so.
- More enemy trains: more trains on the map with their orders, the enemy's arrivals (step 5) and the
  trains the enemy's factory builds - its plan (step 6). For those the enemy needs a factory: put one
  (key 5) at a dead end of its own and `A` to the enemy.
- A **money crate** (strip) lies on the track: a unit of the player that takes it gets 100.

**A train's panel** (the right button on one of its cars) - besides its army, turning, uncoupling and
delete, a map that runs arrivals gives it these rows (a map made with an older version has **PATROL**
only, until **CONVERT TO ARRIVALS** in the Arrivals panel):

- **ORDERS: DRIVE TO...** a point or **PATROL...** between where the train stands and a point, and
  **FIGHTS: ATTACK**, **GUARD...** a point or **AREA...** - for a train of any army; a point is a click
  on the track. The enemy's ATTACK, GUARD and PATROL are its AI's (with a gun car - its AI makes a
  bare locomotive a ram); for the others ATTACK hunts the nearest hostile train, one after another, and
  GUARD goes to the point and holds it (it takes a hostile train within 150 px).
- **AREA...** is different: the train goes nowhere - it stays where it stands and defends the area
  round the point clicked (anywhere on the map, far from the train too). When a hostile train enters
  the area or comes within 120 px of it, the train sets off and attacks the nearest one; the **AREA**
  row sets the radius (- 300 PX +) and **RETURNS** (back to its own place once the target is gone or
  240 px out of the area) or **CHASES** (after the target until it is gone, then back to its place).
  The selected train shows its area as a ring and a dotted line from the train to its middle. Hostile
  means by the map's rules: the neutrals start no fight.
- A train that another side takes (in play: its locomotive destroyed, your locomotive couples to its
  wagons) loses its order for good - it then does only what its new side tells it.
- **TARGET: PICK...** and a click on a unit or building of another army (a fort: one of its guns) -
  the train attacks it when the level starts, in place of its other order; the enemy's train then goes
  to its AI, the others' stay. **STARTS: AT ONCE** or **AFTER n S** holds the order until then; `-` `+` change it by 10 s, with
  `Shift` by 1 s (so do all the times of the Arrivals panel and a factory's plan).
- **REBUILT: NO / ONCE / 3 TIMES / ALWAYS** and **REBUILT IN** (seconds after the loss), for an enemy,
  neutral or pirate train with an order: when its locomotive is destroyed or taken, the enemy's AI (in
  its first free factory) or the nearest factory of its army builds the same train again and gives it
  the same order (a train that watched an area, hunted or guarded first goes back to where the lost one
  stood). Not for your own trains. A pirate train needs the locomotive 10: the scripts take a
  pirate locomotive 5 away at the start (it marks the reinforcement).
- **AT RED LIGHTS: STOPS** (as every train) or **DRIVES ON** - then every train of that army may run
  along a one-way line against its arrow, where your and the enemy's trains are held (the level's exit
  lets them off the map too, onto the hidden track) - but not up a factory's line to its door. One rule
  for the whole army.
- **IT FIRES: ON ITS OWN** or **ONLY WHEN TOLD** - every armed unit has this row (a neutral one:
  **WHEN ATTACKED** or **NEVER**).

![A train's panel](img/train-panel-en.jpg)

![A train guarding an area](img/area-watch-en.jpg)

A train standing on a line that pushes (a factory's exit, a repair point's leg, a post's line) is pushed
to the line's end when the level starts, and its order begins there. A point the train cannot reach -
past a one-way line it may not enter - is named when the order is given and in the ORDERS row's text in
the status line: in play such a train drives up to the line and stops.

**The armies.** On a map of the editor the neutrals (army 2) never fire first: when a side hits a
neutral gun, fort or train, it and the neutrals that see it answer that side only - to the end of the
mission, and that side may fire at them then. The pirates (army 3) fight every side, and every side
fights them. A neutral's or a pirate's panel changes that for its whole army: **IN A FIGHT: ANSWERS
ATTACKERS** (the neutrals' way) or **ALL SIDES** (the pirates' way). For you the pirates are an enemy
in both ways: dark grey on the minimap, the attack cursor over them, and a right click with a train attacks
them. The campaign's missions keep the game's old rules. A neutral factory becomes yours where the campaign's missions take theirs: when one of
your trains comes to its light, at the end of its exit line where trains coming in stop - within about
90 px of the light, so a train passing that near takes it too, as in the missions (or within about 100
px of the building); a neutral repair point when your train enters its line or comes near it. Only your
trains take them, and they stay yours. A map made before this version takes them this way once it is
saved again in the editor. A fort or a mining plant is taken once its guns are gone.

Remember the rule of the game: the factory, the repair point and the fort stand **on the track or
right next to it**.

### 8. Decorate

**Decals**: grass, bushes, flowers, stones, paving, the gravel beds (they re-bed the track, see
"The gravel bed" above), wrecks... - in All objects each in the theme of its land, and every decal in
one list, **DECORATIONS**, which `[` `]` from any tool put on the row above the bar. The row above the
bar shows the theme (its arrows turn the pages); the name of the one under the pointer shows above it, a
click there picks one, and so do `[` `]`. A click on the map
puts one as shown (`R` `E` turn it), a drag scatters them in the radius (Ctrl+wheel, `+` `-`) in their looks
at random, never nearer than the spacing (`<` `>`). Shift+drag takes them away. A decal picked in any
theme of **All objects** is placed the same way. Trees, houses and the rest are in All objects too, and
while one of them is to be placed the row above the bar shows its theme the same way.

**Placing helps** (a row above the strip while something is to be placed, all off at first; help page
30): **GRID** (`Ctrl+G`) puts what you place, and what you drag in Select, on the points of a grid of
the size you choose - bridge parts, lamps and fences in a row; **ONTO TRACK** (`N`) puts an object that comes near a rail onto its
line, turned along the track by itself (`R` `E` turn it round), an arched bridge at its height under the rails and
turned as in the missions;
**HEIGHT** (`PgUp` / `PgDn`, `Home`) sets the height before you place, the preview shows it; **TURN:
RANDOM** (`Q`) turns each object differently, the preview showing the next turn (`R` `E` draw another);
**PLACE: ONE / SCATTER** (`X`), chosen per object and remembered for the next time: grass, bushes and the like scatter on a drag, the rest
goes one at a time (a wreck decal no longer scatters), and a tree or a flower can be scattered too.

**Copy and paste**: `Ctrl+C` copies the selected object (a fort with its guns), `Ctrl+V` puts a copy
under the pointer, `Ctrl+D` one beside it - each one undo. Rails and train cars are not copied, and a
copied factory or semaphore has no push line of its own until it is dragged onto the track.

**Sets of the missions** (All objects): what the authors always put together is one object, its panel
choosing the part - the border post with its corkscrew (whole or broken), the level exit with its top,
a flagpole or a station with its flag, chimneys with their smoke or glow, an oil derrick, a pool. The
**crusher** (pirates) stands across the track and bites all but its army every 25 seconds; its panel
says when it stops - when its army's towers fall, or never. **Scylla** (swamp) bites everyone on a
diagonal track every 15 seconds. When the pirates' towers fall, the corkscrews break.
A **Region** (strip): drag its rectangle; its panel sets fog (mist, dust, haze, glow) and splashes, over
it or the whole map (**OVER**, a row of its own); a creature placed inside keeps to it. In Select, Delete and Region every region's dashed frame shows, with a small **handle** in its middle: a click on the handle selects the region even when other objects stand in it, a drag there moves it, the right button opens its panel (in Select too); a click inside where nothing else stands selects it as well (the Delete tool and `Del` delete it). Effects that have no picture while you edit - bubbles, water circles, smoke, sparks, fire - have a small cyan mark where they stand (only in the editor, not in the game), so you can see, select and delete them. A fog is
thickest low down, objects rise out of it: over the region it takes the shape of a hollow (a lake bed),
on flat ground it is a tinted rectangle; **OVER: THE WHOLE MAP** makes it a haze over the whole view, as
in missions 7, 13 and 18 (it also turns a region's explosions into splashes everywhere). **FOG LOOK** chooses how
the fog shows: **LIGHTENS** adds its colour (for dark ground - on snow or sand it cannot be seen) or **DARKENS**
takes light away, as the fogs of missions 1 and 7 do (for bright ground; the tint you see is then the opposite
of the fog's colour: the pink haze turns the snow green). Choosing **DUST** or **HAZE** sets DARKENS, as
missions 1 and 7 have them, **MIST** or **GLOW** LIGHTENS; you can change it after. **FOG MOTION** says what
the fog does: **STEADY**, **RISES AT THE START** (it comes up once from the bottom after the map is loaded -
about half a second for each level of height - and stays; the editor shows the rise when you choose it) or
**PULSES** (it swells and sinks for as long as the map runs: **PULSE: SLOW, NORMAL, FAST** - once in 12, 6 or
3 seconds of game time). The **Effects** theme of All objects has the region of light water and the
one with rain circles; the water shows only where the ground under it is lower than the region, so the
light water's region is placed above the ground (see 3. Water, swamp, lava).

### 9. Look at it working

Menu → **QUICK TEST, NO SAVE** (or `Ctrl+R`): the map runs in the editor as it is now, saved or not, as it
will in the game - the trains drive, the guns shoot, the arrivals come. Nothing is asked and nothing is
saved: the map runs from a hidden copy, so your map's files stay as they were (a high score made in the
test is not kept). `Ctrl+R` brings the editor back with the map as you left it -
the edits not saved still not saved, `Ctrl+Z` undoing them as before -, and so do the game's own `Esc`
menu (BACK TO THE EDITOR on the page Esc opens, the one with the briefing, or ABORT GAME → BACK TO THE
EDITOR or YES) and the end of the level (won or lost).

### 10. Mission settings and texts

Menu → **MISSION SETTINGS** (or the gear in the strip) opens a window in the game's own frame. Its pages -
MISSION, BRIEFING, PLAYER, ENEMY, WORLD, WATER, MUSIC and SCRIPT - are listed down its left; a click (or Up /
Down) shows one. A choice is clicked, the one set is lit and underlined; a number has `[-]` and `[+]` (with
Shift a bigger step; held down, it goes on counting); a line - the title, the header, the water's warning - is
clicked and typed, Enter keeps it. There is no OK: each change is one step you can undo (`Ctrl+Z`, or the
round Undo button on the window's left), and **BACK TO THE MAP** closes the window. A value that cannot be used
is refused, and the window says why above the page's title. To find a setting, type a word of it (in your
language or in English, accents or not): the window lists the settings that have it, with their pages, and
Enter or a click goes to the page with that setting lit; Esc clears the search. The settings:


- **Title** on the custom maps page and the **briefing's header** - always the map's name in capitals,
  shown here but not changed here: to change them, give the map another name (**RENAME OR DELETE**
  in the Menu, or save it under another name);
- **Money at the start** - a new map starts with 0: give the player some (e.g. 1000), or the factory
  cannot build anything; the **time of day at the start** (day, evening, night, morning - then it
  goes on, 5 minutes each);
- **Weather** - rain, snow, clouds, storm clouds or meteorites - and **how often**: never, now and
  then (it comes and goes, about half a minute each) or all the time;
- **Lightning** - flashes in a clear sky; with rain only while it rains, none with snow, clouds or
  meteorites;
- **Fliers over the map** - none, or the missions' dragon-flies, birds or winter hornets and how many:
  while fewer are there, one more flies in from beyond an edge of the map, as in the missions; a click
  that squashes one gives the player 1 money. They can also be placed by hand (the palette's units);
- **Player's side** - green, the game's, or the colour of another side: red (the enemy's), yellow (the
  neutrals') or black (the pirates'). The player's units, flags, state bar and the factory's list take
  that colour and that side takes the green; the other sides keep theirs (the minimap and the glow of the
  selected train follow, and an own unit under the cursor glows a lighter shade of the player's colour).
  The player's units stay the player's; only the colours change. On the yellow
  side the bar and the list are a bright yellow, so the queue's darker yellow tiles stand out; on the black side the bar
  and the list are a dark purple and the selected train glows grey, so they can be seen. The path's dots
  keep their colours, which are the orders (move green, attack red);
- **Music, played in turn** - a list of files of the game's `music` folder: each file's row has `[^]` and
  `[V]` to move it and `[X]` to take it out; **+ ADD...** lists the folder's files, and a click adds one after
  the file chosen in the list (a click on a file of the list chooses it) or at the end; the level plays them from the first, again and again, one file plays on, and
  an empty list means no music (`mus00` is the victory's music);
- **Enemy attackers at once** - how many enemy trains attack together;
- **Train arrivals** - their count and the button to their panel (step 5); a map made with an older
  version has the **player's reinforcement waves** and **their train** (VIDs, e.g. `5,20`) here
  until it is converted;
- **Start trains** - the enemy's trains there when the mission starts: **+ NEW**, then a click on the
  track puts one there (the authors' light gun train; **TEMPLATE...** gives it another of their trains),
  **FIGHTS** (it fights from its point) or **PATROLS** (then a click on the track for the other end of its
  patrol), **PICK** picks its point again and **X** takes it away. While a point is picked the window steps
  aside; the right button or Esc bring it back without one;
- **Enemy factory's plan**: how many trains it has; **Plan...** opens an enemy factory's panel, where
  they are set;
- **Rising water, as in mission 15** - the map's water (or swamp, or lava) rises from the **level** you
  give to a higher one: it starts **after** so many seconds and rises **for** so many, then stays - or,
  with **Then falls and comes again**, goes back down as slowly and comes again, as in mission 15;
  **Rain with it** brings the mission's rain from 10 s before it rises until the top, and a **warning**
  text comes as a message 10 s before. Units and trains under the water drown as in the mission, and the
  enemy's trains run from it to track it does not reach and keep off the track under it (yours may still
  drive in). Closing the window lays the liquid's sheet over the whole map at
  the start level, so it can rise everywhere. In the editor **F** shows what the end level floods: blue the
  ground it covers, red marks on the rails and units under it, green where the enemy's trains will go;
- **Objectives**, the **win** and **loss** texts and the **briefing** (a line `---` starts the next
  page): the window shows their first lines, and **EDIT...** opens a box over the game to write one - OK
  keeps the text, Cancel leaves it. They are written in capitals, 44 characters a line, when the map is saved;
- **The editor writes the map's script** (SCRIPT) - YES as it comes. The editor keeps its settings in marked
  blocks of the map's script (`<name>.lgc`): the lines from `// <editor>`, `// <editor main>`,
  `// <editor arrivals>` and `// <editor tact>` to their `// </editor ...>` lines. It writes only those
  blocks; whatever you write outside them stays. A script without the blocks is left alone, but saved
  under a new name it gets them. If you write the whole script yourself, choose **NO**: the script
  gets the line `// <editor off>` at its next save (you can also type it in yourself), and from then
  on no save, save under a new name or quick test writes anything into it - nor into the texts; the
  settings in this window are only shown, and the status line says so. **YES** again and the editor
  writes its blocks as before.

The mission is **won** when the enemy had units and has none left (its trains, its factory, the
fort's guns), and **lost** when the player has no units left and no factory.

### 11. Play it

Menu → **PLAY THE SAVED MAP**: the game starts again with your saved map as a mission - the briefing in the Esc
menu, the reinforcement arriving, the enemy attacking. When it ends, the game comes back to the
editor on your map; to go back at once, press Esc and click **BACK TO THE EDITOR** (on the briefing's
page, and on the exit button's page, ABORT GAME, too). Unsaved changes are asked about first.

A map whose script (its `.lgc`, edited by hand) has an error the game's script compiler stops at does
not start - neither QUICK TEST nor PLAY THE SAVED MAP: the editor stays on the map and says the error -
the file, the line and what is wrong - in the status line and in a message (before, the game closed).
Opened in the editor, such a map is shown without its script, and the status line says so. Fix the
script and try again. Started from the main menu's **CUSTOM MAPS** page (or restarted from its Esc
menu), such a map does not close the game either: the game goes back to the page, which shows the error
under the list - and so does a script that stops the game while the map runs, which starts the game
again at that page.

### 12. Save

`Ctrl+S` saves the map into its file; a map that has none yet (a campaign map, a new map) asks for
the name - and so do POLIGON and the template, which an update would overwrite (the dialog proposes
`poligon1`, `map1` ... and its title says why). Menu → **SAVE MAP** (Alt+F2) always asks - to save under another name. A map saved as
`maps\<name>\<name>.map` is written with its script and texts and appears on the **custom maps** page
under its name in capitals (two maps whose names give the same title show as NAME and NAME 2). Open it again with **LOAD MAP** (Alt+F3). Every save shows a large **SAVED** with the
map's file in the middle of the view for a moment, with the menus' click.

### 13. Save, export and share

**Export:** Menu -> **EXPORT MAP** packs the current map - the map, its painted ground, its script, texts and briefing - into one `.zip` file; the save dialog starts on the Desktop. Save your edits first (the editor offers it). Campaign maps and the empty template cannot be exported.

**Import:** Menu -> **IMPORT MAP** takes such a `.zip` (also one packed again by Windows) and puts the map on the **CUSTOM MAPS** page. When you already have a map of that name, the editor asks: **Yes** overwrites yours, **No** keeps both (the new one comes as `<name>_2`), **Cancel** stops. Then it offers to open the map in the editor.

A map is its folder: `maps\<name>\` in the game folder holds the map (`<name>.map`), its painted
ground (`<name>.vid`), its script (`<name>.lgc`) and its texts. To give it to a friend by hand:
send the whole folder; they put it into `maps\` of their game folder and it is on the custom maps
page. A folder renamed in Explorer works too: the game renames the files inside after the folder.

**Rename or delete:** Menu -> **RENAME OR DELETE** gives the map a new name (its folder and files
follow, so do its title on the custom maps page and its briefing's header, the old folder goes to the
Recycle Bin) or deletes it (after a question, into the Recycle Bin).
A name may have up to 64 English letters, digits, spaces and the signs Windows allows in file names,
and must not be a folder of the game (`l01`-`l20`, `sandbox`, `template`, `script`, `outro`).

## 7. Keys and tools of the editor

**The bar** (slots 1 - 0):

| Key | Tool | |
|---|---|---|
| 1 | Select | select, drag, turn, army, panel |
| 2 | Delete | a click deletes; a drag with the button held deletes all it passes over (one undo step); Shift+click on a rail: its section |
| 3 | Track | lays rails (V kind, PgUp/PgDn or Ctrl+wheel ramp, B bed); PAINT BED paints the gravel bed along them |
| 4 | Push line | a one-way line on the track |
| 5 | Factory | at a dead end, with its exit line |
| 6 | Repair point | on a straight piece, with its line |
| 7 | Fort | on the track, armed |
| 8 / 9 | Semaphore green / red | beside the track |
| 0 | All objects | the palette |

**The strip** (above the bar, left to right): Ground height, Paint the ground, Water and lava, Region,
Mining plant, Money crate, Vehicles, Bridges, Train arrivals, Mission settings - the ground's
tools, the rarer things placed, the two panels last.

**Bridges** (the strip, after Vehicles; help page 37): press and drag along the bridge's line - the pieces
join end to end at one height, one undo step; a click lays one piece. Its row picks the bridge (B), its
turn (R / E: only the four ways that bridge has) and the height (N): **AT THE TRACK** puts a chain that
starts near a track on the track's line with its deck at the rails' level (elsewhere above the ground),
**ABOVE GROUND** stands its pillars on the lowest ground under it (over water the deck stands well above the
water, as the missions' river bridges do, with the pillars down in the bed), **ON THE
GROUND** keeps it at the ground's height where you press; - + (PgUp / PgDn) lifts it more. A press at the
end of a bridge goes on from it. The **footbridge** is drawn as a path, like track - curves included - and
floats on water. Over flat ground a bridge at the track's level stands in the ground; lay water under it
(Water and lava) or lower the ground. The Track tool's **ONTO BRIDGES** (on by default) lays rails over the
deck of an arched bridge or a span onto it.

**Keys:**

| Key | |
|---|---|
| wheel | zoom over the map; over the bar and its rows nothing; in the help and the palette: the pages |
| Ctrl+0 | the zoom back to 100 % |
| R / E, Ctrl+wheel | turn: a step of the object's directions (R right, E left); turn round a train (E: only the selected car), a wreck on the track, a semaphore beside the track and, in the Push line tool, the line; a factory and a repair point follow their track (help page 15) |
| A | next army; while placing: the army of the next object |
| T | semaphore red / green; on a line: pushing on / off |
| L / Shift+L | a line at the selected semaphore: lets in / keeps out |
| Del / Shift+Del | delete / a whole train or section |
| Ctrl+Z / Ctrl+Y | undo / redo |
| U / Shift+U / C | uncouple in front of / behind the car, couple it (to the train along its track) |
| `[` `]` | the next object of the row above the bar, the texture |
| `<` `>` | the decals' spacing |
| Ctrl+wheel, `+` `-` | the brush's size (Ground height, Decals, Paint, Water), the scatter's radius |
| Shift+wheel | the selected object up / down by 4 |
| M | Ground height: the next mode (raise/lower, flatten, smooth, ramp, rough) |
| H | the ground's heights (contour lines) with any tool |
| B | the gravel bed of new track |
| V | the kind of new rails |
| PgUp / PgDn | the selected object up / down by 4 (Shift: 16); while placing: the height of the object to place; Track tool: the next rail climbs / descends (Ctrl+wheel too) |
| Home | the selected object back on the ground; while placing: the object to place on the ground |
| Ctrl+C / Ctrl+V / Ctrl+D | copy the selected object / paste it under the pointer / duplicate it beside the original |
| Ctrl+G | placing on a grid (its size in the row) |
| N | placing onto a nearby track's line |
| J / Shift+J | Check the track (the menu): the next / the one before |
| Q | placing: turned as shown or at random |
| X | placing: one at a time or scattered by a drag (for the object chosen) |
| G | Track tool: the ground under rising rails as it is / raised soft / raised hard |
| W | water, swamp or lava |
| S | the selected line's semaphores (Push line tool) |
| B | the selected line: its building's or no building's |
| Shift (with a brush) | take away |
| Esc, right button | back to Select; cancel a section of track started; close a panel. Esc with nothing under way: the editor's menu |
| middle button | drag the map; in the Track tool a click deletes the rail under the cursor (at a junction too) |
| Ctrl+R | QUICK TEST, NO SAVE: run the map here / back to the editor |
| F1 | help, opening on its contents |
| Ctrl+S | save the map |
| Alt+F2 / Alt+F3 | save under a name / load |

## 8. Questions and problems

- **The game does not start, or Setup does not find Locoland.** Locoland must be installed through
  Steam (any language).
- **Where are my maps?** In `maps\` of the game folder (C:\Users\<you>\Games\OpenLocoland), one folder each;
  the custom maps page lists every one of them by itself (`maps\custom.lst` is the game's own list of them).
  **Game folder** in the launcher (the window before the game, beside Report a problem) opens that folder in
  Explorer - with `maps\`, `mods\` and `music\` in it.
- **Something went wrong.** Start the game and click **Report a problem** in the launcher (the window
  before the game): it puts a zip with the game's logs on your desktop and asks whether to open
  GitHub's page for a new problem report in your browser. Write there what happened and how to make it
  happen again, and attach the zip. The zip holds the logs of `logs\` in the game folder and a summary
  (OpenLocoland's version, your copy of the game, Windows, the graphics card and its driver, the
  settings); never your name - your user folder is written `<user>` - and no save or map. Nothing is
  sent by itself. After a crash the launcher offers this by itself, once. Without GitHub, send the zip
  on the project's Discord.
- **Full screen.** It works, but windowed mode is the tested one; if the screen stays black, untick
  "full screen" in the launcher.

---

OpenLocoland is an unofficial project; Locoland belongs to its rights holders (Gromada, ESDigital
Games, Alawar). It uses dgVoodoo2 by Dege for the graphics on current Windows.
