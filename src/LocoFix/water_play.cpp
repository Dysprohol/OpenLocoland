// The waters' marks in play. A water the editor's water tools touched carries a mark in the command stacks of its tiles,
// its 750 and its own regions: {ACT_LAYER 174, id, 0, "Watr"} (water_layers.h). The engine has no act 174: an object
// takes a command off its stack when an animation ends (Object_Update) and Object_Action's default writes "Action: have
// not this act" to error.log and drops it - and determinism.cpp hashes every object's command count. So when a level is
// loaded to be played, every mark is read and taken out of its stack before the first update, as mirrored.cpp,
// target_mark.cpp and shadow_bake.cpp take theirs: the engine never sees it, no error line, command count or match hash
// depends on it. The ids stay here, in a table rebuilt at every load in the order of the world's layer lists - the same
// on both machines of a match -, for what reads them while the level runs (World_FindRegionAt's hook, water_regions.cpp;
// later the drawing hooks, WaterAt, the water creatures). In the held editor the marks stay where the save finds them.
//
// Every way into play loads the level through Level_Load: a mission, a custom map, Run the level (its copy, saved from
// the editor with the marks) and RESTART; the way back to the editor loads the copy held, the marks in it. The game has
// no saved games in play (the script function Save is declared in export.lgc and no script calls it). A map without
// marks: nothing here happens and nothing is written.
#include "water_play.h"
#include "water_layers.h"
#include "patch.h"

#include <unordered_map>

namespace {

constexpr size_t W_LAYERS = 0x4c, LIST_SIZE = 0x10, LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr int LAYERS = 16;
constexpr size_t O_CREATE_TIME = 0x18, O_VID = 0x1c, O_COMMANDS = 0x58;
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10;
constexpr int B_REGION = 23;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

std::vector<water_play::Marked> g_marked;
std::unordered_map<uint8_t*, size_t> g_index;   // only looked up, never walked: its order is the addresses'
bool g_any_region = false;

}  // namespace

namespace water_play {

const std::vector<Marked>& marked() { return g_marked; }

int id_of(uint8_t* o) {
    if (g_index.empty() || !o) return 0;
    const auto it = g_index.find(o);
    if (it == g_index.end()) return 0;
    const Marked& m = g_marked[it->second];
    return at<uint8_t*>(o, O_VID) == m.vid && at<uint32_t>(o, O_CREATE_TIME) == m.created ? m.id : 0;
}

bool any_region() { return g_any_region; }

}  // namespace water_play

void water_level_loaded(void* w, bool held) {
    g_marked.clear();
    g_index.clear();
    g_any_region = false;
    if (!w || held) return;
    unsigned regions = 0;
    std::vector<int> waters;
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i) {
            uint8_t* o = items[i];
            uint8_t* v = o ? at<uint8_t*>(o, O_VID) : nullptr;
            if (!v) continue;
            int& count = at<int>(o + O_COMMANDS, LIST_COUNT);
            int* commands = at<int*>(o + O_COMMANDS, LIST_ITEMS);
            if (!water::mark_in(commands, count)) continue;
            const int id = water::take_marks(commands, count);
            const bool region = at<int>(v, V_CLASS) == B_REGION;
            g_index[o] = g_marked.size();
            g_marked.push_back({o, v, at<uint32_t>(o, O_CREATE_TIME), id, at<int>(v, V_NVID), region});
            regions += region;
            if (std::find(waters.begin(), waters.end(), id) == waters.end()) waters.push_back(id);
        }
    }
    g_any_region = regions > 0;
    if (!g_marked.empty())
        patch::log("water: %u marked objects of %u waters (%u of them regions) - their marks out of the engine's way while it plays",
                   static_cast<unsigned>(g_marked.size()), static_cast<unsigned>(waters.size()), regions);
}
