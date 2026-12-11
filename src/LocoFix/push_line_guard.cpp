// A push line with no way between its ends hung the game (2026-12-11, a sandbox map whose track
// was changed under the template's push lines: Run the level stopped after the first frame).
//
// SetPushLine (0x4346b0, script function 243) floods the rails from the point nearest to the line's
// end (RailDot_Flood) and then walks back from the begin's point to the end, each step to the
// neighbour one flood step nearer. RailDot_Flood answers "found" not only when it reaches the begin's
// point but also when it meets a car standing on the rails (it is the route search's flood too), so
// when the two points are on track not joined by rails and a car stands on the end's part, the walk
// starts from a point the flood never reached: no neighbour is one step nearer, the point stays the
// same and the loop never ends. Without a car it fails as it should ("Can't PushLineFindDot").
//
// The guard asks first whether the begin's point can be reached from the end's along the rails (the
// links the flood follows, cars not counted) and leaves the line out, with one line in LocoFix.log,
// when it cannot - the engine would have left it out too, or hung. Everything else goes to the
// engine's SetPushLine unchanged. Only the rail network is read: the same on every machine of a match.

#include "patch.h"
#include <cstdint>
#include <unordered_set>
#include <vector>

namespace {

constexpr uintptr_t SET_PUSH_LINE = 0x4346b0;   // void __thiscall SetPushLine(RailMap*, bx, by, ex, ey, flag)
constexpr uintptr_t G_RAIL_MAP = 0x5ced30;      // RailMap: dots at +0x10 (PtrArray: count +4, items +0xc)
constexpr size_t RAIL_MAP_COUNT = 0x14, RAIL_MAP_ITEMS = 0x1c;
constexpr size_t DOT_LINK_COUNT = 0x18, DOT_LINKS = 0x1c, LINK_SIZE = 0x14;
constexpr size_t DOT_X = 0xe0, DOT_Y = 0xe4, DOT_Z = 0xe8;

using SetPushLine_t = void(__fastcall*)(void* map, void* edx, int bx, int by, int ex, int ey, int flag);
SetPushLine_t g_original = nullptr;

template <typename T> T at(const void* p, size_t offset) { return *reinterpret_cast<const T*>(static_cast<const uint8_t*>(p) + offset); }

int links(const void* d) { return at<int>(d, DOT_LINK_COUNT); }
const void* link(const void* d, int k) { return at<const void*>(d, DOT_LINKS + k * LINK_SIZE); }   // the links lie in the point

// RailMap_FindNearestDot: the point with links nearest on the screen (y less z), squared ints, the first of equals.
const void* nearest(int x, int y) {
    const int count = at<int>(reinterpret_cast<const void*>(G_RAIL_MAP), RAIL_MAP_COUNT);
    const void* const* items = at<const void* const*>(reinterpret_cast<const void*>(G_RAIL_MAP), RAIL_MAP_ITEMS);
    const void* best = nullptr;
    int gap = 0x7fffffff;
    for (int i = 0; items && i < count; ++i) {
        const void* d = items[i];
        if (!d || links(d) < 1) continue;
        const int dx = at<int>(d, DOT_X) - x, dy = at<int>(d, DOT_Y) - at<int>(d, DOT_Z) - y;
        if (dx * dx + dy * dy < gap) gap = dx * dx + dy * dy, best = d;
    }
    return best;
}

bool joined(const void* from, const void* to) {
    std::vector<const void*> todo{from};
    std::unordered_set<const void*> seen{from};
    for (size_t i = 0; i < todo.size(); ++i) {
        if (todo[i] == to) return true;
        for (int k = 0; k < links(todo[i]) && k < 6; ++k)
            if (const void* o = link(todo[i], k); o && seen.insert(o).second) todo.push_back(o);
    }
    return false;
}

void __fastcall set_push_line(void* map, void* edx, int bx, int by, int ex, int ey, int flag) {
    const void* begin = nearest(bx, by);
    const void* end = nearest(ex, ey);
    if (begin && end && begin != end && links(begin) >= 1 && !joined(end, begin)) {
        patch::log("push line %d,%d -> %d,%d: no way along the rails between its ends - left out (SetPushLine would hang "
                   "with a car on the end's track)", bx, by, ex, ey);
        return;
    }
    g_original(map, edx, bx, by, ex, ey, flag);
}

}  // namespace

void install_push_line_guard() {
    // sub esp,0xc / mov eax,[esp+0x14]
    const uint8_t prologue[] = {0x83, 0xEC, 0x0C, 0x8B, 0x44, 0x24, 0x14};
    g_original = reinterpret_cast<SetPushLine_t>(
        patch::hook(SET_PUSH_LINE, prologue, sizeof prologue, reinterpret_cast<void*>(&set_push_line), "SetPushLine"));
}
