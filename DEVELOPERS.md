# OpenLocoland - developer documentation

The technical side of the project: how the game is assembled, what we know about the engine and
its data, the fixes, the editor, the release. The front page for players is `README.md`.

An open, maintained version of the Locoland engine (Gromada / ESDigital Games, 2003), in the
spirit of OpenRCT2 and OpenTTD. It needs the original game - the Steam version - and builds
on top of it: today the original exe runs with our fixes loaded as LocoFix.dll; step by step
the engine is documented (names and struct types for the decompiled code) and its functions
are rewritten in readable C++ that replaces the originals one at a time, so the game stays
playable all the way. Not affiliated with the rights holders of Locoland.

OpenLocoland is by Dysprohol and its contributors, under the GNU GPLv3 (`LICENSE`); that covers our own
work in this repository - the game belongs to its rights holders, and dgVoodoo2 has its own terms
(`external/dgVoodoo2/NOTICE.md`).

The goals: run well on current Windows (window, any resolution, no external setup), fix the
game's bugs, open it up for mods, new missions and translations.

The principle for what goes where: the repository is for our own work - code, tools,
documentation, names and types, and our changes to game files as patches. Everything that
belongs to the game is taken from the player's own copy when the game is assembled, and
everything derived from it (decompiled code, unpacked data) is generated locally (see
"Distribution").

Code, tools and documentation are in English. Other languages appear only in the game's
translations (`lang/`).

Buildings are named the way the game names them to the player: VID 102 is the **factory**
(Polish "Fabryka", strings.ini `102=`) and VID 104 the **repair point** (Polish "Punkt
naprawczy"; the English game calls it "Repair Depot", which is why "depot" is not used for
either). VID 165 (`завод`, the industrial building with two tower sockets like the fort's) is
the **mine** - Polish "Kopalnia", English "Mining plant" (the game has no name for it; ours are
in `lang/<code>/game/strings.override.ini`) - and VID 86 is the explosive **mine** the repair car lays
(`МИНА`, English "Mine"): the Polish translation called it "Kopalnia", mistaking it for a mine
pit, so the Polish pack now names it "Mina" and keeps "Kopalnia" for VID 165 alone. Our texts in
the other languages take the names of that language's own `strings.ini` (German Fabrik and
Werkstatt, Hungarian Gyáregység and Szervízdepó, the authors' Russian Депо and Ремонтная
мастерская), so they read like the rest of that version of the game. The engine's
own identifiers keep the authors' names - `B_DEPO`, `Depo_*`, `IsNoDepo`
come from the Russian "депо", `Building_UpdateWorkshop` is ours - and so do the names of
files and functions already in the code.

**Network matches need a deterministic game.** Two players' machines each run the whole simulation and exchange only
the commands (lockstep), so any new code, data or script that makes the two simulations differ - by reading the clock,
the camera, the local player, a pointer, or by changing the world while drawing - breaks every match. Before adding a
feature that runs while a level is played, read [determinism-rules.md](docs/dev/determinism-rules.md): the rules, why
the engine needs them and how to check a change.

## Where things are

The documentation is split by area into `docs/dev/`. Read the part of the area you work on;
a reference such as `DEVELOPERS.md "Editor mode"` or `see "Updating"` (in the code, in `BUGS.md`,
`MAP_RULES.md` and in the parts themselves) names a section or a paragraph's bold lead below -
find the name here and open its file. New findings go into the part they belong to, not here;
a new section or bold lead is added to this list.

### [setup.md](docs/dev/setup.md) (~16 KB)

Sections: "Quick start"; "Repository layout".

Paragraphs: Players; Options; The version a player reads; Updates; Problem reports; Developers; Languages.

### [build.md](docs/dev/build.md) (~19 KB)

Sections: "How the game is built".

Paragraphs: Engine; Graphics and dgVoodoo; Configuration; Game logic in scripts; Data; Texts; Developer mode; Languages; Czech; The Czech letters; The Czech edition; Logs.

### [large-address.md](docs/dev/large-address.md) (~15 KB)

Sections: "4 GB of memory: the large-address-aware exe"; "How the flag is set"; "Is it safe: the audit"; "The test build"; "The tests"; "What to do with it".

Paragraphs: Why; Where; The switch; A network match; The exe; The scripts; LocoFix; The libraries.

### [czech-edition.md](docs/dev/czech-edition.md) (~7 KB)

Sections: "The Czech edition of the game"; "What it is"; "The same as Steam"; "What differs"; "Slips in the edition's texts"; "What OpenLocoland does with it".

### [formats.md](docs/dev/formats.md) (~46 KB)

Sections: "Data formats".

Paragraphs: Container; objects.res; Editing objects.res; Map; Demo; Editing maps and images; New maps; A map to play; The custom maps page; The OPENLOCOLAND page; Campaigns; Campaigns at the old place; How long a campaign's names may be; A ground on a campaign mission's ground; Map files; Rename or delete; The ground of a map; A picture painted as the editor paints; Editing a map.

### [maps-folders.md](docs/dev/maps-folders.md) (~44 KB)

Sections: "Maps folder" (a design, being built in stages): the maintainer's decisions; what `maps\` holds today and every place that builds a path under it; the tree; every way a file under `maps\` is reached (the exe, the editions, LocoFix, Setup and the tools); the move, the notice, retiring POLIGON, the match maps, the help pages; folder names of other letters and their helper; two faults of ours; stages; the move at the update; the work; the proof; the questions.

### [mods.md](docs/dev/mods.md) (~23 KB)

Sections: "Mods".

Paragraphs: What a mod may carry; What a mod cannot do yet; A mod's folder; The tables; Names, not numbers; Names in a cell; RESTool's files; One file per thing; From tables to JSON and back; One description of the fields; The mod's own files; Names for the player; The editor's palette; A part in step with its parent; In a factory; Icons; The cheat keys; Several mods together; The numbers and their limit; Maps with mods' objects; A mod's script; Mods a map brings along; The mods a map uses; Mods as zips; Switching mods off; The launcher's window of the mods; Checking a mod without the game; Links the report checks; One thing in one view; The test mod: a mortar of its own; A mod's gun car in a fight; A mod's own sound; Which sound an object plays; A picture of one's own; Turning, shadow and where the object stands; Sizes from the picture; A mod's ground textures; Checked in the test rig; How the game applies mods.

### [engine.md](docs/dev/engine.md) (~41 KB)

Sections: "Rendering"; "Script machine"; "Support library"; "Pictures and animations"; "Trains and rails"; "Player and the state bar".

Paragraphs: Locks under dgVoodoo; Lost surfaces; The fog buffer; The rain; Random numbers; What the game's logic may touch; The FPU's control word; The lights; Shadows; LocoFixDraw, our own drawing layer; The gateway of the drawing layers; Adding dgVoodoo2 from the launcher; Loading; The code buffer; Common files a level may be given; Language; Values and variables; Calls from the engine; Command stacks and the forms of an object; Bytecode; LocoFix's own script functions; What a map's script may do; A level's changes to the types; String; The error log; CRC32; `File`; The ini file and the registry; `Picture`; `PictureImpl`; Three ways to animate; Linked parts and their frames; Frozen animations; Screenshots; The VID converter; A run of no pixels; Compressed frames; The coder; The model; Shared pictures and the armies' colours; The rail network; A train; Commands; Driving; How the cars follow; Repair car and arsenal; The repair point a train goes to; A missile's steering and target; Factories; The balloon; One Player per army; The flagman; The state bar; The minimap; The interface's size; Zoom; Panels; The factory panels; Messages.

### [editor.md](docs/dev/editor.md) (~24 KB)

Sections: "Editor mode".

Paragraphs: The level is held; The menu; Saving; Starting it and going back; Back to the editor; A script that does not compile; Hints under the cursor; The hint beside a control; Music while editing; The map the editor starts on; Scratch folders of one game; A level change resets the editor.

### [editor-objects.md](docs/dev/editor-objects.md) (~22 KB)

Sections: "Editor mode" (continued).

Paragraphs: Editing objects; Placing over objects, the track as a help; The track's objects on raised track; The factory's and the repair point's height; Placing helps: the grid, onto the track, the height, the turn, scattering; A nudge; The picture under the cursor; Several objects at once; The picture of a drag; The Delete tool's filter; Copy, paste, duplicate; Between two editors; A train and the rails under it; Mirroring; Turning a selection; The history's limits; Laying track; The track's joints; The network's answer; Snap; Dense track; A line from a rail's middle; Other ways of a run (R / E); The snap at a rail's middle and the end pointed at; Rails lying there already; The hint off the track; Check the track; What the joints cost a frame; The ground under rising rails; Laying bridges; The bridges' heights; The footbridge's path; ONTO BRIDGES and ramps; ONTO BRIDGES; A line going on from a lying rail keeps its height; A bridge under the track; Debug keys.

### [editor-mission.md](docs/dev/editor-mission.md) (~58 KB)

Sections: "Editor mode" (continued).

Paragraphs: Mission settings and push lines; The window's pages; The two columns and the parts; The player's side; The water's depth; Rising water; The track under the water; A car to bring; Out through an exit; The cargo left on the track; The ways to win and to lose; Survive; Destroy all; The targets; Capture buildings; Triggers: a thing appears or goes when a train comes; The game's levels: from a level up; Pumpkins; A building's line; The author's own script; The enemy's trains of the script; Train arrivals; Capturing; The AI and the trains of an editor map - the review of 2026-11-05; The trains' orders; A train placed on a light's line did nothing; A target and a start; The targets in play; Every army the same orders; guarding an area; AREA watches from where the train stands; A patrol at an enemy; A train's route and plan - the design; A captured train loses its order; The armies' fight rules; The money crate is no side in a fight; The pirates for the player; What a row does, and click-and-hold; A number typed into a row; The templates; The panel; A new arrival; Attacks, guards and targets of the arrivals; The arrival's screen when it is crowded; The player's order wins; A train of the map too; A factory's build options; The panel's rows; A factory's plan; The data; The script; Rebuilt when lost; The AI's knobs.

### [editor-ground.md](docs/dev/editor-ground.md) (~95 KB)

Sections: "Editor mode" (continued).

Paragraphs: Ground, gravel bed, decals; The relief and the heights of objects; A new map; How big a map can be; The map's frame; The armies' colours; The colour of a kind; On the track; The object's panel, the guns' sockets, the palette; The palette's groups and search; The palette's window; The polar rats; The pipeline's line; Wholes, fly nests and mines; Wholes on any map; A mine's chance; Flags; The rows of the ground's tools; The gravel bed in the Track tool; Wrecks on the track; Trains, the vehicles' palette, patrols; A train's activity, life and ammunition; The golden gear and its family; On the train's own track; Rail kinds and ramps; The ground's picture, water, regions; Paint the ground; What a brush costs; The player's own textures; The depth after water is taken away; REPAIR; Regions, reviewed; Regions' handles, effects' marks; A fog that rises or pulses; Sheets of water and lava; The waters' model; Shadows baked into the ground; Baked shadows of the whole map; Baked shadows and the objects in them; The ground under the lakes.

### [editor-ui.md](docs/dev/editor-ui.md) (~26 KB)

Sections: "Editor mode" (continued).

Paragraphs: Map exchange; The texts of the editor; Clickable texts; The Help and Menu buttons; The help's search; The search's socket in every window; The frame's sockets; The bar's tools and the army placed; A window ends placing; The bar's Bridges; The bar's upper row and its markers; The minimap in the editor; The height tag; Ctrl+R; No window menu; Full screen, 1920 x 1080; The interface's size in the editor; Zoom in the editor; The wheel the other way round; The frame and the profiler.

### [tryout-map.md](docs/dev/tryout-map.md) (~11 KB)

Sections: "The try-out map"; "What it is for"; "What the study of the existing maps gave"; "The size and what it costs"; "The network"; "The places to try things"; "The enemy sleeps until started"; "The script that makes it"; "The name"; "Where it ships"; "Proof".

### [determinism-rules.md](docs/dev/determinism-rules.md) (~14 KB)

Sections: "Keeping the game deterministic: rules for new features"; "Why it is this strict"; "The rules"; "The protocol and binary exploitation"; "Checking a change".

Paragraphs: Simulation and view; Randomness, time and memory; Input and commands; Scripts and data; LocoFix patches in general.

### [lockstep-design.md](docs/dev/lockstep-design.md) (~18 KB)

Sections: "The network match"; "Starting a match"; "The menu's handshake (protocol OL-LAN 3)"; "The match connection"; "The deterministic mode"; "Steps, turns and the pace"; "Commands"; "Two players in the engine"; "The match in the scripts"; "The hash and a desync"; "The chat"; "The end of a match".

### [armies.md](docs/dev/armies.md) (~8 KB)

Sections: "What an army is in the level".

Paragraphs: The one place; A map's own table; No army by its number; Who answers a hit; The scripts' questions; Money; The salute's army; The factory panel's limits; What a player sees; The player of any army; Tests; Not yet.

### [changes.md](docs/dev/changes.md) (~43 KB)

Sections: "Changes from the original".

### [working.md](docs/dev/working.md) (~31 KB)

Sections: "Working with the code"; "Resolutions and widescreen"; "Status and known bugs".

Paragraphs: A record of a level's units; Threads: the worker pool; The test rig; Zoom with the wheel; Frame rate at high resolutions; CI.

### [release.md](docs/dev/release.md) (~41 KB)

Sections: "Release"; "Distribution"; "Next".

Paragraphs: Built by GitHub Actions; A 32-bit Setup; Every edition before the tag; What Setup does; Updating; A run stopped half way; The package's shape; Uninstalling; Checked; By hand; Rights holders; Working on one's own copy; What can be shared; What must not be shared; Published that way.
