// The start and the long steps show that the game is working (changes.md 668): the Windows cursor is the hourglass
// while a step takes the game's thread, and the window keeps answering Windows meanwhile.
//
// A step that takes the game's thread for more than 5 s (the start, longest with mods whose pictures are made again;
// a big map's load) did not look at its input that long, and Windows took the window for hung: "(Not Responding)" in
// the title, the picture washed white, the offer to close it. Now, while a step is open, the thread looks at its input
// every ~200 ms (wait_cursor_alive: from the exe's file opens, the script compiler, a save's record copies and the long
// loops of LocoFix) without taking anything out of the queue: a click, a key or WM_CLOSE pressed then waits, and the game
// reads it after the step, as before; a message sent to the window then is held and handled after the step. A game that really hangs still makes no such look and is marked as any program is.
// The Windows cursor is the hourglass from the step's start to its end, and it is shown for the step: the game hides it
// (World_Construct) and draws its own only in a frame, and no frame is drawn while a step takes the thread.
#pragma once

// DllMain, early: the start's hourglass until its first level is loaded; the window's procedure, outermost.
void install_wait_cursor();
// DllMain, right after install_language (the order: locofix.cpp): the exe's file opens look at the input.
void install_wait_cursor_files();
// mods.cpp, as the launcher closes: the hourglass again (the launcher's dialog took the cursor while it was open).
void wait_cursor_launcher_closed();
// frame_limit.cpp, after a level loaded: the start's hourglass ends with the first one.
void wait_cursor_level_loaded();
// A long loop of a step: every ~200 ms a look at the input (nothing taken out of the queue; a sent message held until the step's end). Nothing outside a step.
void wait_cursor_alive();

// The hourglass from here to the end of the scope (scopes nest: the cursor before the outermost comes back).
class WaitCursor {
public:
    WaitCursor();
    ~WaitCursor();
    WaitCursor(const WaitCursor&) = delete;
    WaitCursor& operator=(const WaitCursor&) = delete;
};
