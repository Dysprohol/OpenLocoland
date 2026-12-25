// The presentation's own random numbers (draw_random.cpp): while a scope of this lives, the engine's rand() works
// on the presentation's state, the simulation's put aside - for the interface's objects made through the engine
// (Object_Construct takes rand() for an animation's start frame), whose number follows the screen, the mouse or the
// player's clicks.
#pragma once
#include <cstdint>

void draw_random_enter();
void draw_random_leave();

// The presentation's state between pictures (overlay_cache.cpp: a batch of the editor's overlay not drawn again moves it
// as drawing it did). draw_random_own: false when Graphics_DrawVid takes the simulation's numbers (the test's engine
// way, or its hook not made) - what it draws then changes the game's state, so nothing may be left undrawn.
bool draw_random_own();
uint32_t draw_random_state();
// The steps from `from` to `to` (at most `limit`; -1: not within it), and the state moved `steps` on.
int draw_random_steps(uint32_t from, uint32_t to, int limit);
void draw_random_advance(int steps);
void draw_random_set(uint32_t state);   // overlay_cache's test check: the state put back after a batch drawn to compare

struct DrawRandomScope {
    DrawRandomScope() { draw_random_enter(); }
    ~DrawRandomScope() { draw_random_leave(); }
    DrawRandomScope(const DrawRandomScope&) = delete;
    DrawRandomScope& operator=(const DrawRandomScope&) = delete;
};
