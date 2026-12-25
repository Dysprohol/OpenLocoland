// Triggers (editor-mission.md "Triggers"; the maintainer's decoy tracks, 2026-12-22): a region whose trigger a train of
// an army sets off by entering it, or a money crate whose trigger it sets off by taking it, and the objects that appear
// or go when that happens - a rail that fills the gap of the real track, the bush that hid the gap.
//
// Each is a command of the object's own stack, saved with the map as target_mark.cpp's is: {ACT_TRIGGER 176, kind,
// trigger + army * 256, MAGIC} - kind 1 appears, 2 goes, 3 a region's trigger, 4 a crate's. So the mark goes with the
// object wherever the editor moves it, is saved and loaded with it, and goes with it when it is deleted (the editor's
// delete flags it as removed, its undo takes the flag away, the stack untouched); the history's state of an object
// keeps it too (editor_edit.cpp). A copy does not carry it.
//
// In play the script finds the regions and crates by what the editor wrote of them (editor_mission.cpp
// triggers_block) and calls TriggerFire(t) when trigger t happens. The marks are taken out of the stacks as the level
// is loaded to be played - the engine never sees the command (it would log an act it does not have and drop it) -, the
// objects of each trigger kept here in the world's order, and the ones that appear taken out of the world until then.
// Only the world is read and changed, by the simulation's own call, so both machines of a match do the same.
#include "trigger_mark.h"
#include "patch.h"
#include "script_value.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr uintptr_t COMMAND_PUSH_BOTTOM = 0x438790;   // CommandList_PushBottom
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;       // void __thiscall Script_PushInt(Script*, int)
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_Z = 0x38, O_COMMANDS = 0x58;
constexpr uint32_t REMOVED = 0x100;   // the editor's delete (editor_edit.cpp: ACT_UNDO_REMOVE)
constexpr size_t LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t W_LAYERS = 0x4c, W_LIST_SIZE = 0x10;
constexpr int LAYERS = 16;
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10;
constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
// classes (B_... of export.lgc)
constexpr int B_UNIT = 2, B_BUILDING = 3, B_AVIA = 4, B_CIV_ROBOT = 20, B_ENGINE = 21, B_RAIL = 22, B_REGION = 23,
              B_DEPO = 24, B_CREATURE = 25, B_BALLOON = 26;
constexpr int VID_CRATE = 169;
constexpr size_t RG_WIDTH = 0x90, RG_HEIGHT = 0x94;   // a region's size (editor_edit.cpp "regions")
constexpr int EXTERN_TRIGGER_FIRE = 181;   // TriggerFire(int t): the triggers' block of editor_mission.cpp

using PushBottom_t = void(__fastcall*)(void* list, void* edx, int act, int v1, int v2, int v3);
using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }
uint8_t* vid_of(uint8_t* o) { return at<uint8_t*>(o, O_VID); }
int class_of(uint8_t* o) { return vid_of(o) ? at<int>(vid_of(o), V_CLASS) : -1; }
int nvid_of(uint8_t* o) { return vid_of(o) ? at<int>(vid_of(o), V_NVID) : -1; }
bool removed(uint8_t* o) { return (at<uint32_t>(o, O_FLAGS) & REMOVED) != 0; }
bool is_unit_class(int c) {
    return c == B_UNIT || c == B_BUILDING || c == B_AVIA || c == B_CIV_ROBOT || c == B_ENGINE || c == B_DEPO ||
           c == B_CREATURE || c == B_BALLOON;
}

// The index of the mark of `magic` (a trigger's, MAGIC, or ON LEVELS', MAGIC_LEVEL) in the object's stack, -1 none.
int mark_index(uint8_t* o, int magic = trigger_mark::MAGIC) {
    const int count = at<int>(o + O_COMMANDS, LIST_COUNT);
    if (count <= 0) return -1;
    const int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
    if (!items) return -1;
    for (int i = 0; i < count; ++i)
        if (items[4 * i] == trigger_mark::ACT_TRIGGER && items[4 * i + 3] == magic) return i;
    return -1;
}

void take_mark(uint8_t* o, int magic = trigger_mark::MAGIC) {
    for (int i = mark_index(o, magic); i >= 0; i = mark_index(o, magic)) {
        int& n = at<int>(o + O_COMMANDS, LIST_COUNT);
        int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
        std::copy(items + 4 * (i + 1), items + 4 * n, items + 4 * i);
        --n;
    }
}

template <typename F> void each_object(void* w, F f) {
    for (int layer = 0; w && layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * W_LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i)
            if (items[i]) f(items[i]);
    }
}

// In play: the objects of the triggers as the level was loaded, in the world's order; `done` once its trigger fired.
struct Change {
    uint8_t* o;
    int kind, trigger, nvid;
    bool done;
};

// An object to go still in the world's lists, of its type (one destroyed meanwhile is gone: nothing to take away).
bool still_there(const Change& c) {
    bool found = false;
    each_object(*reinterpret_cast<void**>(G_WORLD), [&](uint8_t* o) {
        if (o == c.o) found = true;
    });
    return found && nvid_of(c.o) == c.nvid && !removed(c.o);
}
std::vector<Change> g_changes;

// In play: the objects of a level of their own (ON LEVELS) as the level was loaded, in the world's order.
struct Leveled {
    uint8_t* o;
    int from, nvid;
    bool car;
};
std::vector<Leveled> g_leveled;

// In play: the objects this file took out of the world (edit_trigger_hide: ACT_UNDO_REMOVE, out of the layer lists and the
// object map) and has not brought back. Level_Release deletes only what its layer lists hold, so these are put back as the
// level is released (trigger_mark_level_releasing) and deleted with the rest - before, each stayed in memory, with its link
// chain, until the game closed (610b). One brought back (APPEARS) leaves the list: the world deletes it as any other.
std::vector<uint8_t*> g_hidden;
void hide(uint8_t* o) {
    edit_trigger_hide(o);
    if (removed(o) && std::find(g_hidden.begin(), g_hidden.end(), o) == g_hidden.end()) g_hidden.push_back(o);
}
void show(uint8_t* o) {
    edit_trigger_show(o);
    if (!removed(o)) g_hidden.erase(std::remove(g_hidden.begin(), g_hidden.end(), o), g_hidden.end());
}

int pop_int(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return 0;
    return sv::ToInt(values[--count]);
}

}  // namespace

namespace trigger_mark {

Mark get(uint8_t* o) {
    Mark m;
    if (!o) return m;
    const int i = mark_index(o);
    if (i < 0) return m;
    const int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
    m.kind = items[4 * i + 1];
    m.trigger = items[4 * i + 2] & 255;
    m.army = (items[4 * i + 2] >> 8) & 3;
    m.anyone = (items[4 * i + 2] >> 10) & 1;
    return m;
}

void set(uint8_t* o, const Mark& m) {
    if (!o) return;
    const Mark now = get(o);
    if (now.kind == m.kind && now.trigger == m.trigger && now.army == m.army && now.anyone == m.anyone) return;
    take_mark(o);
    if (m.kind) reinterpret_cast<PushBottom_t>(COMMAND_PUSH_BOTTOM)(o + O_COMMANDS, nullptr, ACT_TRIGGER, m.kind, m.trigger + m.army * 256 + ANYONE_BIT * static_cast<int>(m.anyone), MAGIC);
}

int trigger_value(uint8_t* o) {
    const Mark m = get(o);
    if (!m.kind) return level(o) << LEVEL_SHIFT;
    // a kind the editor does not write (a hand-edited map) stays one - UNKNOWN - and does not run into the trigger's bits
    const int kind = m.kind >= APPEARS && m.kind <= CRATE ? m.kind : UNKNOWN;
    return kind | m.trigger << 4 | m.army << 12 | static_cast<int>(m.anyone) << 14 | level(o) << LEVEL_SHIFT;
}

int value(uint8_t* o) { return o ? trigger_value(o) : 0; }

void set_value(uint8_t* o, int v) {
    set(o, {v & 15, (v >> 4) & 255, (v >> 12) & 3, ((v >> 14) & 1) != 0});
    set_level(o, (v & LEVEL_MASK) >> LEVEL_SHIFT);
}

int level(uint8_t* o) {
    if (!o) return 0;
    const int i = mark_index(o, MAGIC_LEVEL);
    if (i < 0) return 0;
    const int from = at<int*>(o + O_COMMANDS, LIST_ITEMS)[4 * i + 1];
    return from >= 2 && from <= 3 ? from : 0;   // another number (a hand-edited map): every level, as an older game plays it
}

void set_level(uint8_t* o, int from) {
    if (!o) return;
    if (from != 2 && from != 3) from = 0;
    if (level(o) == from && (from || mark_index(o, MAGIC_LEVEL) < 0)) return;
    take_mark(o, MAGIC_LEVEL);
    if (from) reinterpret_cast<PushBottom_t>(COMMAND_PUSH_BOTTOM)(o + O_COMMANDS, nullptr, ACT_TRIGGER, from, 0, MAGIC_LEVEL);
}

bool can_level(uint8_t* o) {
    if (!o || removed(o)) return false;
    return class_of(o) == B_ENGINE || (can_change(o) && class_of(o) != B_RAIL);
}

std::vector<uint8_t*> leveled() {
    std::vector<uint8_t*> out;
    each_object(*reinterpret_cast<void**>(G_WORLD), [&](uint8_t* o) {
        if (!removed(o) && level(o)) out.push_back(o);
    });
    return out;
}

bool can_source(uint8_t* o) { return o && !removed(o) && (class_of(o) == B_REGION || nvid_of(o) == VID_CRATE); }

bool can_change(uint8_t* o) {
    if (!o || removed(o)) return false;
    const int c = class_of(o);
    return c >= 0 && !is_unit_class(c) && c != B_REGION && nvid_of(o) != VID_CRATE;
}

bool can_go(uint8_t* o) { return can_change(o) && class_of(o) != B_RAIL; }

std::vector<Source> sources() {
    std::vector<Source> out;
    each_object(*reinterpret_cast<void**>(G_WORLD), [&](uint8_t* o) {
        if (removed(o)) return;
        const Mark m = get(o);
        if ((m.kind == AREA || m.kind == CRATE) && m.trigger >= 1 && m.trigger <= MAX) {
            const bool region = class_of(o) == B_REGION;
            out.push_back({o, m, nvid_of(o), at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z),
                           region ? at<float>(o, RG_WIDTH) : 0.0f, region ? at<float>(o, RG_HEIGHT) : 0.0f});
        }
    });
    std::stable_sort(out.begin(), out.end(), [](const Source& a, const Source& b) { return a.mark.trigger < b.mark.trigger; });
    return out;
}

std::vector<uint8_t*> changes(int trigger) {
    std::vector<uint8_t*> out;
    each_object(*reinterpret_cast<void**>(G_WORLD), [&](uint8_t* o) {
        if (removed(o)) return;
        const Mark m = get(o);
        if ((m.kind == APPEARS || m.kind == GOES) && (!trigger || m.trigger == trigger)) out.push_back(o);
    });
    return out;
}

int next_free() {
    bool used[MAX + 1] = {};
    for (const Source& s : sources()) used[s.mark.trigger] = true;
    for (int t = 1; t <= MAX; ++t)
        if (!used[t]) return t;
    return 0;
}

}  // namespace trigger_mark

bool remove_car_quietly(uint8_t* world, uint8_t* car);   // restart.cpp: RemoveCar's way

// The level's release (level_types.cpp, before Level_Release): every object still taken out goes back into the world,
// which then deletes it with the others.
void trigger_mark_level_releasing() {
    int back = 0;
    for (uint8_t* o : g_hidden)
        if (removed(o)) {
            edit_trigger_show(o);
            back += !removed(o);
        }
    if (!g_hidden.empty())
        patch::log("triggers: %d of %u objects still taken out put back for the level's release", back,
                   static_cast<unsigned>(g_hidden.size()));
    g_hidden.clear();
}

void trigger_mark_level_loaded(void* w, bool held) {
    g_changes.clear();
    g_leveled.clear();
    g_hidden.clear();
    if (held) return;   // the editor keeps the marks: it shows them and saves them again
    {   // ON LEVELS: the marks out of the stacks, the objects kept until the script's first frame says the level
        std::vector<uint8_t*> leveled;
        each_object(w, [&](uint8_t* o) {
            if (mark_index(o, trigger_mark::MAGIC_LEVEL) >= 0) leveled.push_back(o);
        });
        int normal = 0, hard = 0;
        for (uint8_t* o : leveled) {
            const int from = trigger_mark::level(o);
            take_mark(o, trigger_mark::MAGIC_LEVEL);
            if (!from) continue;
            g_leveled.push_back({o, from, nvid_of(o), class_of(o) == B_ENGINE});
            ++(from == 2 ? normal : hard);
        }
        if (!leveled.empty())
            patch::log("levels: %d objects from NORMAL up, %d on HARD only - the marks taken out of the stacks", normal, hard);
    }
    std::vector<uint8_t*> marked;
    each_object(w, [&](uint8_t* o) {
        if (trigger_mark::get(o).kind) marked.push_back(o);
    });
    int sources = 0, appear = 0, go = 0;
    for (uint8_t* o : marked) {
        const trigger_mark::Mark m = trigger_mark::get(o);
        take_mark(o);
        if (m.kind == trigger_mark::AREA || m.kind == trigger_mark::CRATE) {
            ++sources;
            continue;
        }
        if (m.kind != trigger_mark::APPEARS && m.kind != trigger_mark::GOES) continue;
        if (m.kind == trigger_mark::GOES && class_of(o) == B_RAIL) {   // the editor offers none: a rail never goes in play
            patch::log("triggers: a rail at %.0f,%.0f marked to go is left as it is", at<float>(o, O_X), at<float>(o, O_Y));
            continue;
        }
        g_changes.push_back({o, m.kind, m.trigger, nvid_of(o), false});
        if (m.kind == trigger_mark::APPEARS) {
            hide(o);
            ++appear;
        } else {
            ++go;
        }
    }
    if (!marked.empty())
        patch::log("triggers: %d regions and crates, %d objects to appear (taken out until then), %d to go - the marks taken out of "
                   "the stacks",
                   sources, appear, go);
}

// TriggerFire(t): the objects of trigger t appear or go, once; pushes how many changed.
// TriggerFire(-n), ON LEVELS: the level is n (the script's GetDifficulty()) - every object of a higher level goes: a car as
// RemoveCar takes it (no script event: no TRAIN DESTROYED, nothing counted), another object as a trigger's GOES takes it
// (and a trigger of its never brings it); pushes how many went.
int levels_fire(uint8_t* world, int level) {
    int gone = 0, kept = 0;
    for (const Leveled& l : g_leveled) {
        if (l.from <= level) {
            ++kept;
            continue;
        }
        // its trigger finds it gone - first: one that waits for its trigger to APPEAR is out of the world until then, and
        // a trigger would bring it on a level it is not of (610)
        bool waits = false;
        for (Change& c : g_changes)
            if (c.o == l.o) {
                waits = waits || (c.kind == trigger_mark::APPEARS && !c.done);
                c.done = true;
            }
        if (waits) {
            ++gone;
            patch::log("levels: VID %d (from %s) waits for its trigger to appear - it does not at level %d", l.nvid,
                       l.from == 2 ? "NORMAL" : "HARD", level);
            continue;
        }
        const Change probe{l.o, 0, 0, l.nvid, false};
        if (!still_there(probe)) {
            patch::log("levels: VID %d of level %d is no longer there", l.nvid, l.from);
            continue;
        }
        const float x = at<float>(l.o, O_X), y = at<float>(l.o, O_Y);
        if (l.car) {
            if (!remove_car_quietly(world, l.o)) continue;
        } else {
            hide(l.o);
        }
        ++gone;
        patch::log("levels: VID %d at %.0f,%.0f (from %s) goes at level %d", l.nvid, x, y, l.from == 2 ? "NORMAL" : "HARD", level);
    }
    patch::log("levels: TriggerFire(-%d) - %d gone, %d of a level of their own stay", level, gone, kept);
    g_leveled.clear();   // once: the level's start
    return gone;
}

bool triggers_extern(uint8_t* world, int function) {
    if (function != EXTERN_TRIGGER_FIRE) return false;
    const int t = pop_int(world);
    if (t < 0) {
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, levels_fire(world, -t));
        return true;
    }
    int appeared = 0, gone = 0;
    for (Change& c : g_changes) {
        if (c.trigger != t || c.done) continue;
        c.done = true;
        if (c.kind == trigger_mark::APPEARS) {
            show(c.o);
            ++appeared;
        } else if (still_there(c)) {
            hide(c.o);
            ++gone;
        } else {
            patch::log("triggers: %d - VID %d to go is no longer there", t, c.nvid);
            continue;
        }
        patch::log("triggers: %d - VID %d at %.0f,%.0f %s", t, nvid_of(c.o), at<float>(c.o, O_X), at<float>(c.o, O_Y),
                   c.kind == trigger_mark::APPEARS ? "appears" : "goes");
    }
    patch::log("triggers: TriggerFire(%d) - %d appeared, %d gone", t, appeared, gone);
    reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, appeared + gone);
    return true;
}
