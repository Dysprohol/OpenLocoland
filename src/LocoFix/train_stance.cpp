// A neutral train's own NEUTRAL TRAINS, as the map's author set it on the train's panel (THE ENEMY: AS MAP / FIRES /
// ONLY WHEN HIT / NEVER).
//
// A map has no field for it, and the level's script cannot name a train to LocoFix without a function an older game
// does not have. So it rides in each car's own command stack, as a car's life and ammunition do (unit_state.cpp):
// {ACT_TRAIN_STANCE 175, the value, 0, MAGIC} at the bottom of the stack, which Level_Save writes with the object and
// a map loaded again has - nothing in the script, nothing to match by a place. When a level that is played is loaded
// every such car is named to factions.cpp (factions_train_stance: army_target_rule takes the car's value before the
// map's) and the command leaves the stack; in the editor's held level it stays, so a save keeps it. A game older than
// this meets the command once the car's stack runs and logs it as an act it does not have (Object_Action), as with
// unit_state's: the train then has the map's value.
// What it does not reach: a train built again in a factory (REBUILT WHEN LOST) is new cars - the map's value -, and
// the values are LocoFix's, given at the level's load as the grudges are kept: not part of what the engine saves.
#include "train_stance.h"
#include "patch.h"

#include <algorithm>

void factions_train_stance(void* car, int value);   // factions.cpp

namespace {

// GameObject, Vid, World (re/types.txt)
constexpr size_t O_VID = 0x1c, O_COMMANDS = 0x58;
constexpr size_t LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t V_NUMBER = 0x04, V_CLASS = 0x10;
constexpr size_t W_LAYERS = 0x4c, W_LIST_SIZE = 0x10;
constexpr int LAYERS = 16, B_ENGINE = 0x15;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

using PushBottom_t = void(__fastcall*)(void* list, void* edx, int act, int v1, int v2, int v3);
constexpr uintptr_t COMMAND_PUSH_BOTTOM = 0x438790;   // CommandList_PushBottom

int class_of(uint8_t* o) { return at<uint8_t*>(o, O_VID) ? at<int>(at<uint8_t*>(o, O_VID), V_CLASS) : -1; }

// The command of the object's stack: its index, else -1.
int index_of(uint8_t* o) {
    const int count = at<int>(o + O_COMMANDS, LIST_COUNT);
    const int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
    if (count <= 0 || !items) return -1;
    for (int i = 0; i < count; ++i)
        if (items[4 * i] == train_stance::ACT_TRAIN_STANCE && items[4 * i + 3] == train_stance::MAGIC) return i;
    return -1;
}

void take_out(uint8_t* o) {   // the command holds no reference: no release
    for (int i = index_of(o); i >= 0; i = index_of(o)) {
        int& n = at<int>(o + O_COMMANDS, LIST_COUNT);
        int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
        std::copy(items + 4 * (i + 1), items + 4 * n, items + 4 * i);
        --n;
    }
}

}  // namespace

namespace train_stance {

int value(uint8_t* car) {
    const int i = car ? index_of(car) : -1;
    const int v = i < 0 ? AS_MAP : at<int*>(car + O_COMMANDS, LIST_ITEMS)[4 * i + 1];
    return v >= FIRES && v <= NEVER ? v : AS_MAP;
}

void set(uint8_t* car, int value) {
    if (!car) return;
    take_out(car);
    if (value >= FIRES && value <= NEVER)
        reinterpret_cast<PushBottom_t>(COMMAND_PUSH_BOTTOM)(car + O_COMMANDS, nullptr, ACT_TRAIN_STANCE, value, 0, MAGIC);
}

}  // namespace train_stance

void train_stance_level_loaded(void* w, bool held) {
    if (!w) return;
    static const char* const NAMES[] = {"as the map", "FIRES", "ONLY WHEN HIT", "NEVER"};
    int count = 0;
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * W_LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i) {
            uint8_t* o = items[i];
            if (!o || index_of(o) < 0) continue;
            const int v = train_stance::value(o);
            if (!held) {
                if (class_of(o) == B_ENGINE) factions_train_stance(o, v);
                take_out(o);
            }
            if (++count <= 64)
                patch::log("train stance: VID %d at %.0f,%.0f: the enemy %s%s", at<int>(at<uint8_t*>(o, O_VID), V_NUMBER), at<float>(o, 0x30),
                           at<float>(o, 0x34), NAMES[v], held ? "" : " - the command taken out");
        }
    }
    if (count) patch::log("train stance: %d cars of the map with their train's own NEUTRAL TRAINS", count);
}
