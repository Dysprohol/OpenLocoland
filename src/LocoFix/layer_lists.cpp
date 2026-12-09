// The world's layer lists compacted while the game's clock stands still (fix 103; engine.md "Rendering",
// BUGS.md F39).
//
// An object leaving the world leaves a null slot in its layer list (World_RemoveObject 0x41fcd0 clears it,
// ObjectList_Add 0x44b970 always appends), and Game_Step (0x41f3a0) closes the gaps - every list, the objects
// kept in their order - only on a step whose game time is a multiple of 4 ms ((g_gameTime & 3) == 0). While the
// game is paused (World_Pause: script Pause(1), and the map editor's held level) the clock stands still, so on 3
// clocks of 4 the lists are never compacted while it lasts - and every picture Graphics_DrawVid (0x411a00) draws
// (the health bars, the editor's texts and previews: each character a picture) constructs an object on its stack,
// which adds itself to a layer list and leaves its slot empty again at once. The lists grew by every picture
// drawn: in the test rig, the editor on mission 11 with an object's panel open walked 20 000 slots a frame
// at first and 10 million a minute later, every part of the overlay and the engine's own walks over the lists
// slower with it - the longer the editor stayed open, the slower it drew.
//
// The same with a fixed step whose clock never comes to a multiple of 4: the determinism probe and the network mode
// (mp.cpp) start the clock at 10 and add 16 ms a step (10, 26, 42 ...), so Game_Step never compacted a list in a
// match - the health bars and texts drawn every frame left their slots behind, and a PvP match got slower minute by
// minute (from 25 to 3 frames a second in a few minutes of play).
//
// After every frame whose clock is not a multiple of 4 (whether it moved or not), the lists are compacted the way
// Game_Step compacts them: the
// objects slide down over the gaps in their order, the count shrinks (the array is kept; Game_Step frees an
// empty one, which changes nothing a list's reader sees). Nothing else changes: the same objects in the same
// order, so every walk and every picture is the same. perf::off(103) (test command 40060): the engine's way.
#include "patch.h"
#include "perf.h"
#include <cstdint>

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;       // g_world
constexpr uintptr_t G_GAME_TIME = 0x4a9d64;   // ms, advanced by Game_Step
constexpr size_t W_LAYERS = 0x4c;             // World.layers: 16 ObjectLists of 0x10 bytes
constexpr int LAYERS = 16;
constexpr size_t LIST_SIZE = 0x10, LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;

uint32_t g_last_time = 0;
bool g_known = false;

}  // namespace

// frame_limit.cpp: after the frame is presented.
void layer_lists_frame_end() {
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    const uint32_t now = *reinterpret_cast<const uint32_t*>(G_GAME_TIME);
    const bool still = g_known && now == g_last_time;
    g_last_time = now;
    g_known = true;
    // Game_Step compacts them itself on a step whose clock is a multiple of 4 - every other frame here, still or not
    if (!w || (now & 3) == 0 || perf::off(103)) return;
    (void)still;
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = w + W_LAYERS + layer * LIST_SIZE;
        int& count = *reinterpret_cast<int*>(list + LIST_COUNT);
        void** items = *reinterpret_cast<void***>(list + LIST_ITEMS);
        if (!items || count <= 0) continue;
        int kept = 0;
        for (int i = 0; i < count; ++i)
            if (items[i]) items[kept++] = items[i];
        count = kept;
    }
}
