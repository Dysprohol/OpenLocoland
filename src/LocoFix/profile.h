// A cheap per-frame profiler (profile.cpp): off unless LOCOFIX_PROFILE=1 is in the environment
// or the registry DWORD EditorProfile (next to FrameLimit) is 1. Each part of a frame adds its
// QueryPerformanceCounter ticks; every ~2 s LocoFix.log gets one line with the average and the
// worst frame of every part, the fps and the counts of objects drawn and iterated.
#pragma once
#include <cstdint>

namespace prof {

enum Part {
    GROUND,       // the engine's layers 0-1 (Direct3D ground tiles)
    SPRITES,      // layers 2-4 (software sprites into the locked back buffer)
    D3D_LAYERS,   // layers 5-10 (Direct3D, and layer 10 in software)
    SCENE_REST,   // the rest of Graphics_DrawScene: locks, depth copy, shadows, weather, effects
    ED_FLUSH,     // the editor's relief and ground flush before the scene
    ED_FRAME,     // the map's frame against the void
    ED_HEIGHTS,   // the heights view (contours)
    ED_MARKS,     // selection circles, a train's patrol marks, the mines
    ED_RANGES,    // the Select tool's RANGES: the weapons' rings (draw_ranges)
    ED_REGIONS,   // the regions' frames
    ED_LINES,     // the push lines
    ED_TRAINS,    // the enemy trains' orders
    ED_ARRIVALS,  // the arrivals' markers
    ED_TOOL,      // the tool under the cursor: pick / hover, the place preview, the brushes, the cursor
    ED_BAR,       // the bar
    ED_MINIMAP,   // the minimap in the held editor's bar
    ED_ROWS,      // the rows above the bar
    ED_STATUS,    // the status lines
    ED_PANELS,    // the music player, sockets, context panel, row tip, hint, the Help / Menu panels
    PRESENT,      // Graphics_EndScene (the Blt / Flip)
    WAIT,         // the frame limiter's wait
    PARTS
};

enum Counter {
    LISTED_2_4,     // objects in the lists of layers 2-4
    DRAWN_2_4,      // of them passed the view test (the sprite's Draw called)
    BELOW_2_4,      // of those, passed only by the "below the view" rule
    LISTED_ALL,     // objects in every layer list
    DRAWN_ALL,      // Draw called, every layer
    ED_ITERATED,    // objects the editor's for_each_object walked this frame
    LOCKS,          // Surface_Lock calls (the back and the depth buffer for software drawing)
    LIGHTS,         // Graphics_DrawLight calls (the lights of colour-box VIDs, layer 8)
    PUTS,           // software pixels put on the picture without a lock (soft_overlay.cpp: messages, the editor's overlay)
    CACHE_HITS,     // of the editor's overlay's puts, those of pixels kept from the frame before (overlay_cache.cpp)
    CACHE_MISSES,   // ... and those drawn (the batches the cache was asked for)
    CACHE_KB,       // the overlay cache's kept memory, KB (overlay_cache.cpp)
    RANGE_ARMED,    // RANGES: the armed objects whose rings were looked at this frame
    RANGE_RINGS,    // ... the rings drawn (a fire's and a sight's each count)
    RANGE_CALLS,    // ... the calls into the device they took (a FillRect, a batch's list)
    COUNTERS
};

extern bool g_on;
inline bool on() { return g_on; }
int64_t now();
void add(Part part, int64_t ticks);
int64_t locks();                      // the locks of this frame so far
void add_locks(Part part, int64_t n);  // ... of them taken in a part
int64_t put_count();                   // the puts of this frame so far (soft_overlay.cpp)
void add_put_count(Part part, int64_t n);  // ... of them made in a part
void count(Counter counter, int n);
// The overlay's time by its stage (soft_overlay.cpp, editor_edit.cpp's soft::): what a put costs where.
enum PutStage { PS_DRAW, PS_COLLECT, PS_SCAN, PS_BOX, PS_RECTS, PS_CUT, PS_BACK, PS_KEY, PS_CLEAR, PS_MINIMAP_PUT, PS_MINIMAP_DRAW, PS_CACHE, PUT_STAGES };
void add_put_stage(PutStage stage, int64_t ticks);
int current_layer();   // the layer World_DrawLayer draws now, -1 outside it

// Ticks from the last mark to now go to a part.
struct Lap {
    int64_t t, l = 0, u = 0;
    Lap() : t(g_on ? now() : 0) {
        if (t) {
            l = locks();
            u = put_count();
        }
    }
    void to(Part part) {
        if (!t) return;
        const int64_t n = now(), k = locks(), q = put_count();
        add(part, n - t);
        add_locks(part, k - l);
        add_put_count(part, q - u);
        t = n;
        l = k;
        u = q;
    }
};

// lost_surfaces.cpp's guard of the surfaces' Lock / Unlock: every lock of the back and the depth buffer, also
// those the engine takes through the surface itself (the minimap's points), with its time and the code that took it.
void surface_lock(void* surface, uintptr_t caller, int64_t ticks);
void surface_unlock(void* surface, int64_t ticks);

void frame_end();   // frame_limit.cpp, after the present and the wait
void start_sampler();   // sampler.cpp: the main thread sampled (EditorProfile = 2), called on it

}  // namespace prof
