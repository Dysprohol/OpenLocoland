// The presentation's own random numbers (draw_random.cpp): while a scope of this lives, the engine's rand() works
// on the presentation's state, the simulation's put aside - for the interface's objects made through the engine
// (Object_Construct takes rand() for an animation's start frame), whose number follows the screen, the mouse or the
// player's clicks.
#pragma once

void draw_random_enter();
void draw_random_leave();

struct DrawRandomScope {
    DrawRandomScope() { draw_random_enter(); }
    ~DrawRandomScope() { draw_random_leave(); }
    DrawRandomScope(const DrawRandomScope&) = delete;
    DrawRandomScope& operator=(const DrawRandomScope&) = delete;
};
