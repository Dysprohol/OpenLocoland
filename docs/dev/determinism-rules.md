# Keeping the game deterministic: rules for new features

The network match (`src/LocoFix/mp.cpp`, `docs/dev/lockstep-design.md`) only works while both machines compute
exactly the same world, step by step, bit by bit. The original engine was not built for that; LocoFix makes it so,
and any new feature can quietly break it again. This page lists what to watch for when adding code, data or
scripts, and why each rule exists. How the match itself works is in `docs/dev/lockstep-design.md`.

## Why it is this strict

**Lockstep sends orders, not the world.** In a match only the players' commands and a hash of the state cross the
network (a turn of 4 steps of 16 ms, the commands run 2 turns after they are given, `mp.cpp`). Each machine runs
the whole simulation itself - every train, bullet, script variable and random number - and trusts that the other
one gets the same result from the same commands. Nothing corrects a difference: there is no authoritative server
and no state is sent.

**A difference never heals, it grows.** One extra random number shifts every random draw after it; one object
made on one machine only shifts the object numbers, the layer lists and the order the engine walks them in; one
car a pixel elsewhere hits or misses. Within seconds the two games are different games, each one looking fine to
its player. The hash of each turn's first step shows it (`DESYNC` in `logs\mp.txt`, both sides write the state
of the next step to `logs\mp_det.txt`), but the match cannot recover: the engine has no save of its whole state, so
there is nothing to resynchronise from.

**The engine was not deterministic; LocoFix patched it to be.** The determinism research found the
simulation clean at its core - no threads, no sorting by address, no CPU-dependent math - but surrounded by things
that made two runs differ: a step taken from the wall clock, the wall clock read inside the simulation, one random
generator shared by the simulation, the drawing, the sound and the interface, uninitialised memory, interface
objects living in the world's lists and drawing random numbers, the wind changed by the drawing, the x87 precision
changed by Direct3D, the "local player" read inside the simulation, faction grudges keyed by address. In a match
`mp.cpp` turns on the fixes for all of them (the probe's machinery from `determinism.cpp`, list in
`docs/dev/lockstep-design.md` section 4). Each fix rests on an assumption - "only the simulation phases draw from
the simulation generator", "interface objects are class 10, 19 or VID 603", "the drawing does not change the
world" - and new code that breaks one of those assumptions brings the old problem back, often only in some maps
or some situations.

**The two machines are not the same machine.** Different window size, camera, mouse, language of the menus,
registry, frame rate, CPU (Intel and AMD were checked), Windows or Wine, sometimes a window without focus or with
lost surfaces. Anything the simulation reads from that list is a desync waiting to happen. The match's handshake
(`Hello` in `mp.cpp`) only makes sure both run the same files: LocoFix.dll, Locoland.exe, `objects.res`, the
merged mods, the map and the scripts its level includes, the script's logic, the pictures, the seed, the speed and
the money (the table of what is and is not compared: `docs/dev/lockstep-design.md` section 13).

**The other machine is not trusted.** `Locoland.exe` has a fixed base address and no DEP of its own; an address or
an index taken from a packet could run code on the other player's computer. That is why commands carry object
numbers and are checked before they run (`owned()` in `mp.cpp`, `docs/dev/lockstep-design.md` section 6; the
section "The protocol and binary exploitation" below).

**Desyncs are expensive to find.** They show up minutes into a match, on someone else's machine, as "the other
player's train was somewhere else". The rules below are cheaper than the debugging.

## The rules

### Simulation and view

1. **Know which side your code is on.** The *simulation* is `Game_Step`, the script, the objects' update and the
   commands' execution; the *view* is the scene, the sound, the menus, the panels, tooltips, the minimap, the
   camera. The view may read the simulation; the simulation must never read the view.
2. **The drawing must not change the world.** In a match a frame may draw nothing (window without focus, dragged,
   lost surfaces: `g_mp_nodraw`) or run up to four steps and draw only after the last (`run_steps`, variant A of
   `docs/dev/lockstep-design.md` section 5). The squall that changed the wind only while drawing was a desync on 13 of 20
   missions. Anything that changes world state goes in the step, never in a drawing function or a per-frame hook.
3. **Do not make the logic wait on what only the drawing ends.** Screen effects (`GetEffectState`) and movies
   (`IsPlayMovie`) finish in drawn frames only.
4. **Interface objects stay out of the world.** The engine makes texts, frames, route markers and panel pieces as
   ordinary objects in the world's lists, and every new object draws a random number for its phase. In a match an
   object is treated as interface - no random draw, no object number, outside the hash - only when its VID is
   class 10 (B_TEXT) or 19 (B_FRAME) or VID 603 (`is_ui_vid` in `determinism.cpp`). A new interface element of any
   other kind (a sprite on the panel, a marker, a temporary helper object) made on one machine only is a desync:
   make it one of those classes, draw it without making an object, or extend `is_ui_vid` and check the hash still
   agrees.
5. **The local player is view.** `World.army` (+0x21c) is "who is looking at this screen" and differs between the
   two machines; `LocalArmy()` (extern 199) exists only to pick the end screen. Rules of the game use the army of
   the object they are about. Never take "army 0" to mean "the player" either: in a match the player may be army 1
   (`docs/dev/lockstep-design.md` section 7) - in the interface use the local army, in the rules the object's army.

### Randomness, time and memory

6. **Random numbers by phase.** In a match the CRT `rand()` of the exe is two generators: the simulation's (seed
   from the match) and the view's (the scene, the sound, and the interface phases - `view_caller` in
   `determinism.cpp`). Code that runs in the simulation and wants randomness uses the engine's `rand` from the
   simulation phase (or the script's `Random`); interface code is fine on the view generator. Never use LocoFix's
   own CRT `rand`/`std::random_device`/`std::mt19937` seeded by the clock for anything that reaches the world.
7. **No clocks in the simulation.** `timeGetTime`, `GetTickCount`, `QueryPerformanceCounter`, `std::chrono`, dates:
   view only (blinking, hint delays, the frame limiter). In a match the engine's own `g_realTime` is virtual (it
   starts at 1,000,000 and grows by the step); game time is the world's. A timer in the logic counts steps or game
   time.
8. **No pointers as keys or order.** Addresses differ between machines (different heap history, the checking heap
   in tests). Do not key a map, a set or a hash by a pointer when its order or its contents can reach the world
   (`factions.cpp`'s grudges once did: a new object at a freed address inherited the dead one's grudge), and never
   sort by address. Use the object's number (`mp.cpp`) or a value of the object.
9. **Initialise everything the simulation reads.** In a match the blocks of the exe's own heap are zeroed when they
   are made (its `_heap_alloc`), but LocoFix's own allocations and the stack are not, and a field the engine "never
   sets" can hold anything (`CivRobot +0xb4` was the first desync found). New structs and new fields in engine
   objects get explicit values.
10. **Floating point the engine's way.** The engine computes on x87 with the control word `0x007f` (24 bits, as
    Direct3D 7 set it in 2003 - every game holds it, `fpu_word.cpp`, and a match puts it back at level load and before
    every step); with +, -, x, / and `fsqrt` every CPU
    gives the same bits. LocoFix is built with SSE2, and both machines run the same DLL (the handshake checks its
    hash), so its own +, -, x, / and `sqrt` agree too. Do not bring CRT
    `sin`/`cos`/`atan2`/`pow`/`exp` into the simulation: their results are not guaranteed to match across CPUs and
    CRTs (the CRT may pick an implementation by the processor's features). Use the engine's sin/cos tables
    (0x47c894, 0x47cc94) or integer math. Do not change the FPU control word yourself; if a library you call does,
    restore it.

### Input and commands

11. **Every player action that changes the world is a command.** On the player's own machine input runs in
    `Player_HandleInput`; in a match the engine functions that change the world are intercepted there and become a
    command for a later turn, executed on both machines at a step boundary (`enqueue` and the executor in
    `mp.cpp`, the table in `docs/dev/lockstep-design.md` section 6). A new button, key, panel action or script
    reaction to a click that changes the world without going through a command happens on one machine only. Add a
    command type, intercept the call, execute it in the step.
12. **Commands carry checked values, never addresses.** Objects as their number, rail points as an index,
    positions as map coordinates (integers), players as an army. The executor checks the arguments itself -
    ownership, class, ranges - before it touches the engine, the same on both sides (`owned()`); an invalid command
    is skipped on both. Never read a pointer, an index or a length from a packet without a range check.
13. **Local settings must not change the rules.** Options in the launcher or the registry (difficulty, frame
    limit, interface size, language, cheats, mods switched on) differ between players. If a new option changes the
    simulation, either it is part of the match's handshake (both must agree) or the match forces one value (as the
    frame limit is forced to 16 ms in a match). The cheat keys are off in a match (`dokeys.lgc` under `PVP`),
    and a match's scripts always get the "off" files of the launcher's Cheats and All missions (`options.cpp`):
    `cheats_on.lgc` would change the scripts' state, which the step hash covers.

### Scripts and data

14. **Script logic must not read local state.** The script functions that read input, the screen, the camera, the
    menu under the cursor, gamma, the registry, files, `strings.ini`, the music, dates, mods or campaigns
    - the engine's externs 66, 71, 104-105, 108-111, 115, 118-120, 122-123, 125-126, 143, 145, 147-148, 174-179,
    182-185, 222-223, 244-245, and LocoFix's 202-203, 220-227, 232-238 - return different values on the two
    machines. Use
    them only for what a player sees. A new LocoFix script function (extern) that reads local state is the same
    kind; mark it so in its comment. Numbers of new externs: `tools/test_script_externs.py`. A player's option (a
    setting of the menus' pages or the launcher, a registry value) is such state: it may end only in the view, the
    sound or how the input is read (lockstep-design.md section 15). `tools/test_script_view_vars.py --game` fails
    on a simulation function that calls one of these externs without a reviewed reason, and
    `tools/test_player_options.py` on a LocoFix module that names an option without one.
15. **Script variables of the view are left out of the hash, by name.** The Esc menu, the end screen and the music
    keep their state in the same script machine as the mission's logic. Their variables are listed in
    `LOCOFIX_DET_SVSKIP` in `mp.cpp`; a new variable of that kind in `menutact.lgc`, `optfields.lgc`, `menuend.lgc`,
    `constants.lgc` or a map script has to be added there, or every match desyncs on it (the OPTIONS page's cores
    row did: changes.md 358). The logic must never read such a variable. `tools/test_script_view_vars.py` holds it:
    in CI every global of our scripts and patches is skipped or named as shared on purpose; with `--game <built
    game>` it also follows the PvP levels' call graphs - a hashed variable the menu or the end screen writes, a
    skipped one the simulation reads, and an `iff` that only the menu runs (its bytecode changes) all fail.
16. **The Esc menu does not pause the world, nor change it.** In a match the menu is a local overlay: the mission's
    logic runs every step (`PVP` in the scripts, `HandleInput_mp`). A new menu or page must not gate the logic or
    call `Pause`, and must not touch what the logic reads back: the map's light (`SetGamma` - `daynight.lgc` reads it
    with `GetGamma` and turns the lamps by it, so the menu's darkening is left out under `PVP`), an object of the
    world, the script's random numbers. The match's own pause (lockstep-design.md section 14) is not the script's
    `Pause`: it travels as a command of the turns and holds both machines at the same step.
17. **Messages are relative to the side.** Under `PVP` the logic reports events with the absolute army and the view
    turns them into "ours"/"theirs" with `PvpSide` (`pvp_on.lgc`). A new message keyed by army must do the same.
18. **Data is shared, so it must be the same.** Object types (`objects.override`, mods), maps and scripts reach the
    simulation directly; the handshake compares their hashes, so a match between two builds that differ refuses to
    start rather than desync. Keep it that way: a file the simulation reads and the handshake does not hash is a
    hole - add it to `Hello`, and to a group of `mp_files.cpp` so that a difference is named (lockstep-design.md
    section 13). Two clean copies of one version must always agree: an edition's own version of such a file is made
    the common one at the build (`game/editions/`, `tools/test_edition_files.py`).

### LocoFix patches in general

19. **A patch in the simulation changes the game for both, so it must run on both.** Bug fixes and new rules that
    run in the simulation are fine in a match as long as they are deterministic and both players have the same
    LocoFix (the handshake checks the DLL's hash). A patch that depends on anything local (rules 5-13) is not.
20. **When in doubt, switch it off in a match, on both machines alike.** `mp_on()` tells a feature it is in a
    match. Turning a view feature off is always safe; turning a simulation feature off is safe only when it is off
    for both players (it depends on nothing local).

## The protocol and binary exploitation

Everything that arrives from the network - the menu's handshake, the match's handshake, the turns' packets, the
chat - comes from a program we do not control: the other player may run a changed game, and on a LAN anyone who
can reach the port can connect. Such bytes must never be able to take over the receiving machine. The game makes
that easy to get wrong:

- **`Locoland.exe` has a fixed base and no ASLR**: its relocations are stripped (no `.reloc`), so it can only load at
  0x400000, and LocoFix names some 800 of its addresses. Every function, vtable and global of the engine is at a
  known address on every machine.
- **`Locoland.exe` has no NX_COMPAT**: without help its heap, stack and data could be run as code.
- **The engine trusts its callers.** Its functions take raw pointers and indexes and check little (the factory
  queue's functions compare indexes as signed numbers; `Engine_SetTrainCommand` keeps 5 bits of the command and
  takes any object as its goal). One pointer or index from a packet handed to the engine is a write or a call
  wherever the sender wants.

What the game does about it, in layers:

1. **Nothing from a packet is an address.** A command names an object by its number in the match's own table
   (section 6 of `docs/dev/lockstep-design.md`), a rail point by its index, a player by its army. A number that
   names no live simulation object makes the command skip; it never becomes a pointer.
2. **Every value is checked before the engine sees it** (`owned()` in `mp.cpp`, the same on both machines): the
   command type is known, the number of arguments is exact, the object is of the sender's army and of the class its
   function needs (told by the C++ vtable, not only by the VID), every index is inside its array, every coordinate
   is finite and on the map, only the acts and train commands the input itself gives are allowed. A packet only for
   a turn the other machine can be at, at most 64 commands; a chat line 1-100 printable bytes; the strings of
   `Hello` cut at the end of their fields; the menu's lines at most 512 printable bytes, binary fields exact-length
   hex, the seed, speed and money in their ranges, and the map's path only looked up in the local list of match maps
   (`maps\pvp.lst` and the maps switched as match maps, lockstep-design.md section 2 "The maps"): an entry of the
   same path but for the case of ASCII letters, this game's own entry taken, never `..` or a drive, never opened as
   given; nothing of a map is ever sent or
   downloaded (`mp_maps::find`, `tools/test_mp_maps.py`). Anything else ends the match or the connection.
3. **DEP for the match's process** (`enable_dep` in `mp.cpp`: `SetProcessDEPPolicy`, with `--mp-host` / `--mp-join`,
   before the connection is made; it cannot be taken back). Data, heap and stack no longer run as code; LocoFix's
   code outside its image (trampolines, stubs) is on pages made executable. The menu's process gets it too when
   HOST GAME or JOIN GAME opens its first socket (`lan.cpp`): the LAN handshake reads a stranger's bytes before any
   password is proved, and keeps it for the rest of its life - the intro, a campaign or the editor run under DEP
   after a cancelled HOST GAME. Test mode's `LOCOFIX_TEST_DEP=1` (with `LOCOFIX_TEST=1`) turns it on at a game's
   start, to run those under it in the test rig. A game that never hosts or joins is left as it was; its parsing
   must still stay text only, with fixed lengths.
4. **The engine behind the checks is tested too.** A valid command can still reach a memory bug of the engine
   itself (an attack on an object that later disappears made two use-after-free reads, BUGS.md F50, F51). The
   stress fuzzer (`LOCOFIX_MP_STRESS`: every kind of command the checks let through, also on long-gone objects)
   under the checking heap (`LOCOFIX_MP_HEAPGUARD`) looks for them; such a bug is fixed at its source. The checks
   themselves get commands of random bytes (`LOCOFIX_MP_RAWFUZZ`).

What is not protected, on purpose: the traffic is not encrypted and the match's packets carry no MAC, so someone
on the path can read a match and inject commands that pass the checks; both machines hold the whole world (no
fog of war). Those are about fairness, not about taking over a machine.

**When you add anything that is read from the network** - a command type, an argument, a packet type, a field of
`Hello`, a line of the menu's protocol:
- give it a schema: its exact size, the kind of each value and its range;
- check all of it before using any of it, and before anything is decoded into a pointer, an index or a length;
- turn object references into the match's numbers, never addresses; look names and paths up in local lists;
- reject what does not fit (skip the command on both machines, or end the match) - never clamp it into something
  the engine will take;
- add the hostile cases to the tests: `LOCOFIX_MP_EVILTEST` (malicious commands, packets and handshakes) and
  `LOCOFIX_MP_CHEATTEST` (orders for the other side) must still end with nothing run, the same on both machines.

## Checking a change

- **The hash compares itself.** Every match writes the world's hash every step (`logs\mp_det.txt`) and compares
  the first step of each turn with the other machine; a difference is a `DESYNC` line in `logs\mp.txt` and the
  state of the next step from both sides. `LOCOFIX_MP_STRICT=1` ends the game at the first one.
- **Play it against itself.** `--mp-army 0` alone runs a match through the full command queue on one machine;
  two games with `--mp-host <port>` and `--mp-join 127.0.0.1:<port>` (and the same `--mp-seed`, both with
  `LOCOFIX_MP_NOKEY=1`) run a real pair on one computer, without the menu.
- **Random players.** `LOCOFIX_MP_FUZZ=<seed>[,<period>]` gives random commands of the local army - on both sides
  it exercises the command layer for thousands of steps. A feature that adds a command should be added to the
  fuzzer.
- **A different second machine.** The cheap differences are the ones that catch most bugs: a different window
  size, the other army, another language, a window without focus (`LOCOFIX_MP_NODRAWTEST`), the mouse moving over
  different things.
- **A player's own input.** The fuzzer puts commands straight into the queue; a click goes the long way, through
  the window's messages, `Player_HandleInput` and the stubs that turn an engine call into a command. A side started
  with `LOCOFIX_TEST=1` takes its mouse from the test (`test.cpp`: `WM_APP+1` becomes the mouse message, the real
  mouse is ignored, as for `tools\test_game.ps1`), and its keys as posted `WM_KEYDOWN`, so a rig script can play
  it. `logs\mp.txt` follows each command: `I <step>` the step it was given in, `Q <step>` the turn it was sent
  with, `X <step>` the step it ran in, on both machines. A side's probe is always the match's: a `LOCOFIX_DET`
  already in its environment is not installed by test mode before the match's settings (`--mp-army` still on the
  command line), so the two machines never hash different things. Its value still counts, as any of the match's
  settings given in the environment: `LOCOFIX_DET=16` writes the steps to `logs\det.txt`, not `logs\mp_det.txt`.
- **The probe.** Outside a match `determinism.cpp` (`LOCOFIX_TEST=1 LOCOFIX_DET=16` and the
  `LOCOFIX_DET_*` switches listed in its header) runs one game with the same fixes and writes the hash
  of every step, so two single-player runs can be compared without a network.
- **Memory.** `LOCOFIX_MP_HEAPGUARD=1` puts a checking heap under the game's blocks (`heap_guard.cpp`); with
  `LOCOFIX_MP_STRESS` it found two reads of released memory in the engine (BUGS.md F50, F51).

What has not been checked yet: matches on Windows against Wine and on Intel against AMD through the network mode
itself (the probe's single-player runs were), long matches on campaign maps (PvP has only the sandbox,
PERMAFROST and CLIFFWOOD). Nothing yet refuses a PvP map whose logic calls a local-state script function.
