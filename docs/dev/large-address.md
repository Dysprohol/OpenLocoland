# 4 GB of memory: the large-address-aware exe

Part of the developer documentation; the index of all parts is [DEVELOPERS.md](../../DEVELOPERS.md).

**Why.** Locoland.exe (2003) has the PE characteristics 0x010F: IMAGE_FILE_LARGE_ADDRESS_AWARE (0x0020) is not set, so
the game gets 2 GB of address space on every Windows. The editor on File > New's largest map reaches that (a player's
game ended at 1988 of 2048 MB, `crash: out of memory`; editor-ground.md "How big a map can be": its peak is the
history at its cap, the ground tools' copies of the picture and the zoomed-out view). With the flag a 32-bit process on
64-bit Windows gets 4 GB; on 32-bit Windows nothing changes (2 GB, or 3 GB with the system's /3GB switch).

## How the flag is set

**Where.** The game never runs the Steam file: `build.py` (and so Setup, which runs it) makes `Locoland.exe` of the
game folder from Steam's `Steam.exe` with `patch_exe.py` (the loader of LocoFix, the launcher's look), and the Steam
folder is only read (setup.md "Quick start"). The flag is one more change there: `patch_exe.set_large_address` sets or
clears bit 0x0020 of the file header's Characteristics; nothing else of the file changes (the header's CheckSum is 0
in the original and Windows does not check it for an exe). So:
- the Steam copy stays byte for byte Steam's, and Steam's "Verify integrity of game files" has nothing to undo; a
  copy-protected or other exe (`build.build_as_is`) is copied as it is, without the flag;
- the exe is one of the files the build writes, so it is in the install's record (`OpenLocoland.json` "files") and
  Uninstall removes it with the rest: nothing of the flag stays, no registry value, no system setting; Setup's
  checks of a copy (`STEAM_EXE_SHA256`, `ORIGINAL_SHA256`, the "Steam.exe is not the original" message) are all of
  the Steam folder's files, never of the built exe;
- an update builds the game into a work folder and puts in what differs from the install (`installer.commit`), so
  an install made with the flag off gets the flagged exe at its first update, and later updates leave it.

**The switch.** `patch_exe.LARGE_ADDRESS` is the one place that decides it for players: **on** from the test version
after v0.2.15-beta.4 (the maintainer's word of 2026-12-22, after the tests below), off up to v0.2.15-beta.4.
`build.py --large-address on|off` overrides it for one build (`build(..., large_address=)`), for the
tests below. A choice in the launcher could not change anything at once: the running game is the exe the flag is in,
read by Windows when the process was made - nothing in the process can give it more address space later, and a
running exe cannot be rewritten. A launcher box would have to be applied by the next update or start a second, flagged
copy of the exe; neither is made (see the recommendation).

**A network match.** The handshake compares the exe (`mp.cpp` `make_hello`, `game_version`; lockstep-design.md
section 3). `exe_hash` hashes `Locoland.exe` with that one bit taken as clear, so a game with the flag meets one
without it, and an exe without it hashes as before (an older version meets this one exactly as before).

## Is it safe: the audit

The flag changes only where memory is given: heap blocks, VirtualAlloc, mapped files, thread stacks and the drivers'
buffers can lie at or above 0x80000000, where a 32-bit value read as signed is negative. The exe has no relocations and
stays at 0x400000; its globals and code never move. What would break is code that treats an address as a signed
number. The scanners are in `tools/large_address/` (`common.py` names the inputs: `LARGE_ADDRESS_GAME` a built game,
`LARGE_ADDRESS_OUT` the output folder; re\c of `decompile.py`, symbols.csv, re\exe of `unpack.py`).

**The exe** (2026-12-22, the build of v0.2.15-beta.4's main):
- `scan_asm.py` (Capstone over every function of re\c): every signed jump, set and cmov after its flag-setting
  instruction, `sar`, `idiv`, `fild dword`, the top bit tested or masked - 4444 sites; 186 with a sign that an operand
  is an address (an allocator's return, the register used as a base nearby, `lea` of a non-stack base, an address of
  the image, the stack). All safe: loop counters used as an index base, walks over arrays of the image (both ends
  below 0x600000), `lea` arithmetic of coordinates and counts, bytes of switch tables read as code, COM HRESULT tests,
  fields holding counts, the Vorbis decoder's and the C runtime's arithmetic.
- `scan_c.py` (re\c): an expression of pointer type compared, shifted, divided or converted to float as signed
  (Ghidra writes `(int)p` exactly there) - 311 sites, all an int in a register Ghidra typed as a pointer for another
  line of the function; no pointer is converted to float, none tags its top bit, no hash is keyed by an address (the
  object map hashes coordinates), `qsort`'s comparators compare fields.
- `scan_popobject.py`: values the engine takes as objects (World_PopObject, Script_PopObject, IdMap_Find, the
  map's ids) compared signed - 3 sites, a coordinate and a type number. The act handlers that take an object test it
  only with `!= 0`.
- The C runtime (MSVC 6, static): on Windows 2000 and later its heap selection returns the system heap at once
  (`HeapAlloc` on the CRT's heap, no small-block heap); the small-block heap would be safe too (unsigned compares).
  `GlobalAlloc` / `LocalAlloc` and the like are not imported; `IsBad*Ptr` only through the runtime's thin wrappers.
- Maps and demos: `Level_Save` writes each object's address as its id; a load compares ids only with `== -1` and
  looks them up by equality, so a map saved by a flagged game loads in an unflagged one and the other way round.
  Demos write the script's values raw - meaningless across runs already. The registry holds no pointer.

**The scripts.** A script's object is the raw `GameObject*` as an int, and the script machine's `< > <= >=` are
signed (`ScriptValue_BinaryOp`); `==`, `!=`, `!` and the jumps are not. `scan_scripts.py` follows every value that
holds an object (externs that return one, `Action`'s ACT_GET_*, handlers' parameters, through assignments, calls and
returns) to every `< > <= >= / % >> <<`: 2045 operations, 38 with an object's value, one of them a real test of an
object's sign: `trainstact.lgc` (TrainsTact), `if(ai_trains_target[i]<5) mines_on[ai_trains_target[i]]=1;` -
`ai_trains_target` is a mine's number 0-4 or a train or unit. An object below 2 GB fails `<5`; one above passes, and
the write's index is outside the script's values, which `script_bounds.cpp` turns into a write of 1 to the script's
first value: the game would play differently by where the heap put an object. `game/maps/script/trainstact.lgc.patch`
makes it `>-1 && <5`, as the line above it already tests: every value the variable holds (0-4, 0, an object below 2
GB) gives what it gave before, and an object above 2 GB is left out too. The others: loop counters that held an object
earlier in the function, slot indices, and names that only look like objects. A custom map's or a mod's script may
test an object's sign as well; `scan_scripts.py` reads any folder (`LARGE_ADDRESS_GAME`).

**LocoFix** (`lf_scan.py`, `lf_scan2.py`, `lf_cross.py`; 46 patterns over 219 files): pointers are kept and compared
as `uintptr_t` / `uint32_t` or tested for zero; every rel32 between a VirtualAlloc'd stub and the exe is computed with
wrapping 32-bit arithmetic, without a range check; no test assumes user space ends at 2 GB (the zoom's memory line
reads the real total, `GlobalMemoryStatusEx`); the simulation's hash and the network's commands use the objects'
numbers, never their addresses (`determinism.cpp`, `recorder.cpp`, `mp.cpp`). Changed: two log lines of
`script_orders.cpp` printed an object with `%d` (now `0x%08x`). Left as it is: `LOCOFIX_DET_DEEP=1`'s deep hash
(a developer's diagnosis, never in a match) takes a value for a heap address by asking VirtualQuery, so a float or a
negative int may count as an address on one machine and not on the other - with the flag more often; it compares two
runs of one build on one machine as before.

**The libraries.** LocoFixDraw (Direct3D 11) passes no pointer to the card; dgVoodoo2's own notes recommend the flag
for heavy 32-bit games; DirectSound and DirectShow are Windows' own and large-address-aware. A codec a player installed
for the intros (DirectShow picks it) or an overlay injected into the game are the unknowns - the same as for any other
large-address-aware game.

## The test build

The audit cannot prove what code does at run time with a pointer kept in an int far from where it is used, nor what
the drivers do. `LOCOFIX_HIGH_TEST=1` (a define given to the compiler through the CL environment variable, as
`LOCOFIX_SAVE_TEST`; `high_test.cpp`) makes LocoFix, first thing in DllMain, reserve all the free address space below
2 GB and fill the heaps' room there, on an exe with the flag; so every allocation after it lies above 2 GB: what
Windows' `AllocationPreference` (top-down) does for a whole machine, here for one process and without a restart of
the test machine. Its log says how much was reserved, and at "test map: loaded" where the heap blocks are. Build:

    set CL=-DLOCOFIX_HIGH_TEST=1
    python -c "import sys; sys.path.insert(0,'tools'); import build_locofix; build_locofix.build(out_dir=r'<folder>')"
    set CL=
    python tools\build.py --target <game> --large-address on --locofix <folder>\LocoFix.dll

`tools/rig/guest/mp_pair.ps1` plays two games on one machine over 127.0.0.1 (a rig script job), side B of another
build when asked (a run's fifth field), for a match of a flagged game against one without the flag.

## The tests

Run 2026-12-22 in the test rig on the base of the beta of 23.12 before its stage 2c (the high-memory build: the flag and
`LOCOFIX_HIGH_TEST`; "plain": the build as players get it, no flag; "flag": the flag alone):
- **Every allocation above 2 GB from LocoFix's start**: before LocoFix 0.6 MB of private memory lay below 2 GB; the
  test reserved 1969 - 1971 MB there and the heaps' room; at the test map's load 99.5 - 99.7 % of the heap blocks lay
  above 2 GB (about 1,200 - 1,900 below, 0.5 MB, the C runtime's start).
- **The 20 missions** (high-memory, 4 lanes): all passed, every one loaded, no script error, no exception, closed
  normally; no write outside a script's values.
- **The editor's round** on CLIFFWOOD (high-memory): Paint, Water, Save, Load, Run the level and back - each as with
  the plain build, closed normally.
- **The intro and the menu** (high-memory): the logo's level and the menu as usual. The game OpenLocoland builds plays
  no movie (Setup leaves `video\` out), so DirectShow is not reached; an exe installed as it is gets no flag.
- **A mod's map** (high-memory): the tester's 4096 x 3072 map with its nuke-mine mod merged loaded and played.
- **The heaviest editor case** of 442 (the tester's map, 150 long Paint strokes at 1024 x 768, Save, Run the level and
  back, the view zoomed out to the whole map and in twice): plain 1337 of 2048 MB at its peak (zoomed out), flag 1382
  of 4096 MB with the history at its cap (256 MB, 88 steps), high-memory the same round with everything above 2 GB
  (3332 of 4096 MB used, 1969 MB of it the test's reservation). Each closed normally. So the editor's largest map at
  this window stays under 1.4 GB; the player's 1988 MB came with a 1920 x 1200 window and two mods.
- **A network match** of two high-memory games (PERMAFROST, 150 s): 7680 steps, 31 hashes compared, all the same.
  And a mixed one: a high-memory game against the same folder with only the flag cleared (one byte of the exe, its
  memory below 2 GB): the handshake let them meet (the same exe hash), 30 hashes compared, all the same.
- **The largest map, 18432 x 18432** (empty, its picture 1296 MB), in play and in the editor, plain and flag: each
  loaded and closed normally at 1845 MB of address space - 90 % of 2 GB without the flag, 45 % of 4 GB with it. The
  editor turns its ground tools off at that size, so it holds no more than play. Without the flag no room is left
  for a mod or a bigger window; that is what the flag buys. (In November that size ended the game at load without
  the flag; it no longer does - which later change cut its memory was not traced.)
**With the flag on by default** (2026-12-22, `LARGE_ADDRESS = True`, the build made without `--large-address`, the
normal LocoFix):
- the handshake: two flag-on games, and a flag-on game against a flag-off one, met (each side sent `exe 3f273db2`)
  and played in step (15 and 21 hashes compared, all the same); against the released v0.2.15-beta.4 game the
  handshake refused for LocoFix, the scripts, the mods, the pictures and the logic - not for the exe: beta.4 sent
  `exe 3f273db2` too (its `file_hash` of the same exe bytes; `patch_exe.py` changed nothing else since);
- l12 and l14, 3 minutes each: closed normally, no script error, no write outside a script's values; at the load
  539 and 556 of 4096 MB of address space;
- the editor on a 4096 x 3072 map (the area's bound; the tester's map with its mod): loaded, saved, loaded again,
  closed normally; 572 of 4096 MB at the load;
- Setup's build step (`build.build`, as Setup calls it) into a scratch folder: an install with the flag off wrote
  `Locoland.exe` 0x010F, an update over it with the default wrote 0x012F (the record lists the exe both times); the
  Steam folder's 1011 files kept their size and time, `Steam.exe` the known one.

## What to do with it

**On for everyone**, from the test version after v0.2.15-beta.4 (the maintainer's word of 2026-12-22). An opt-in
switch in the launcher was not made: the running game cannot take the flag, so the switch would have to rewrite
`Locoland.exe` after the game closes, or keep a second exe beside it. A group may mix games with and without it.

What a player sees:
- 64-bit Windows: the same game with 4 GB of address space instead of 2 GB (`test map: memory`, the zoom lines and
  the out-of-memory crash line say "of 4096 MB").
- 32-bit Windows: nothing changes. Windows honours the flag only when started with the /3GB switch (then 3 GB);
  nothing in LocoFix asks for the flag (only the test build, `high_test.cpp`), and the memory lines read the size
  Windows gives (`GlobalMemoryStatusEx`). Not run: no 32-bit Windows in the test rig.
- dgVoodoo (the drawing layer, `draw\`): nothing changes. Its DLLs are 32-bit code in the game's process and take
  their memory where Windows gives it; LocoFix talks to them through the DirectDraw and Direct3D interfaces
  (`draw_*.cpp`), pointers kept as pointers - the LocoFix audit above found no address there held as a signed
  number. Every run above, the high-memory ones too, drew through dgVoodoo (`drawing layers in draw\: dgVoodoo`).

What stays unproven, and how to undo it: a codec or overlay a player has installed (a recorder, a chat overlay)
that keeps a game's address in a signed number would fail only with the flag - none is known, the game plays no
movie, and a report would name it in `LocoFix.log`'s crash lines; a third-party map's or mod's script that tests an
object's sign (`< 5` on an object, as TrainsTact did) - the scanner `tools/large_address/scan_scripts.py` finds the
shape in a map's folder. Turning the flag off again is the same line, in the next version that writes `Locoland.exe`.