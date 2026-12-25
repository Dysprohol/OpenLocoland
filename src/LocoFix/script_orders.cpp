// The orders of the world's objects - what a script gives them, and what the engine keeps of them (docs/dev/engine.md
// "What a map's script may do").
//
// Each object has a stack of commands (GameObject +0x58: count +0x5c, capacity +0x60, items +0x64, each act, var1,
// var2, var3): Object_Update (0x446700) takes the top one and runs it (the object's Action). A script fills it with
// AddCommand, SetCommands (a text GetCommands wrote) and act 71, ACT_CYCLE_STACK, which raises the count again so the
// commands under it run once more. Some acts' vars are objects (script_paths::object_arg), and act 74 - an order with its
// goal - gives an engine two points of the rail map in var2 and var3 (its goalDot and patrol point, read through by the
// route search). Here:
//  - when an object has been destroyed, no order of any object names it any more: every object's commands, all of their
//    slots (also those above the count, which act 71 brings back), are looked through and each naming it is dropped the
//    engine's own way (act 0xff, var1 0 - Object_OnObjectDeleted's, which looks only under the count, only at some acts,
//    and only for an object something still holds); act 85's var2 (the unit that did the damage) is set to 0 - the
//    damage stays. So an address a later object gets is never taken for the one that ended;
//  - when an order is taken to run (0x446b2d), its object is looked at again (dropped when it is none) and an engine's
//    rail points too (set to 0 - no point - when they are no longer points of the rail map: a rail's destruction frees
//    them);
//  - act 71 brings back only slots there are (var1 -1 to the capacity less one; else nothing changes), and the new
//    slots a command stack grows by are the engine's empty command (act 0xff), never what the heap held;
//  - act 74's goal: the handlers lower its reference count (and delete it at 0 - a move's marker lives only by its
//    references), which only the engine's own act 70 raised before: through a script's Action, AddCommand or SetCommands
//    it went one below its holders. Now each raises it once, as act 70 does - but a SetCommands command first takes
//    over a reference an earlier holder's queued order left on that goal when the holder was destroyed (the engine frees
//    a queue without its references): the game's reinforcement (GetCommands of the pirates' engine, Destroy, then
//    SetCommands of the new one) keeps the very counts it had. A 74 act 71 brings back is armed again the same way;
//  - SetCommands: each command is taken only when the objects and rail points it names are the very ones the text was
//    written for (GetCommands' texts are kept with each object's serial - live_objects.cpp - and each point's place);
//    else that command alone is left out, the engine's way, as for a target deleted: the same on both computers of a
//    match, by what the game did, not by where the heap put things. A command of a text GetCommands did not write
//    names no object and no point;
//  - an object being destroyed (from Engine_Destruct's or Object_Destruct's start) is not deleted again by a script its
//    destruction runs (its F<nvid>_DESTROY, an engine's TrainDestroy): Destroy, Genocide and ReplaceUnit pass it by - it
//    reads as before until its destructor ends.
#include "guard_time.h"
#include "patch.h"
#include "script_paths.h"
#include "script_value.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

bool live_object(uint32_t value);                                         // live_objects.cpp
uint32_t live_serial(uint32_t value);                                     // live_objects.cpp
void live_object_dying(const void* object);                               // live_objects.cpp
bool live_object_dying_now(uint32_t value);                               // live_objects.cpp
void live_objects_each(void (*each)(uint8_t* object, void* context), void* context);   // live_objects.cpp
bool rail_under_car(uint8_t* rail);                              // engine_acts.cpp
bool object_vid_kind_same(uint8_t* object, long long nvid);      // engine_acts.cpp

namespace {

constexpr size_t O_REFS = 0x2c, O_STACK = 0x58, O_COUNT = 0x5c, O_CAPACITY = 0x60, O_ITEMS = 0x64;
constexpr uint32_t ENGINE_VTABLE = 0x47536c;   // Engine_Action's class (an engine's car)
constexpr uintptr_t RAIL_DOTS_COUNT = 0x5ced44, RAIL_DOTS_ITEMS = 0x5ced4c;   // g_railMap.dots (a PtrArray of RailDot*)
constexpr size_t DOT_X = 0xe0, DOT_Y = 0xe4;
constexpr int ACT_ORDER = 74, ACT_CYCLE = 71, ACT_EMPTY = 0xff, ACT_DAMAGE = 85;
constexpr uintptr_t G_WORLD = 0x4a9d38;   // World* g_world
constexpr size_t WORLD_SCRIPT = 0x14c, SCRIPT_COUNT = 0x04, SCRIPT_VALUES = 0x0c;
constexpr int EXTERN_GET_COMMANDS = 96, EXTERN_SET_COMMANDS = 97;
constexpr int CAPACITY_MAX = 1 << 20;   // a stack's capacity past which its memory is taken for none

struct Command {
    int32_t act, var1, var2, var3;
};

template <typename T> T& at(uint8_t* p, size_t offset) { return *reinterpret_cast<T*>(p + offset); }

bool is_engine(uint8_t* o) { return o && *reinterpret_cast<uint32_t*>(o) == ENGINE_VTABLE; }

Command* commands(uint8_t* o, int& count, int& capacity) {
    count = at<int32_t>(o, O_COUNT);
    capacity = at<int32_t>(o, O_CAPACITY);
    Command* items = at<Command*>(o, O_ITEMS);
    if (!items || capacity <= 0 || capacity > CAPACITY_MAX || count < 0 || count > capacity) return nullptr;
    return items;
}

void drop(Command& c) {   // the engine's own way (Object_OnObjectDeleted)
    c.act = ACT_EMPTY;
    c.var1 = 0;
}

// The var of an act that is an object (1 var1, 2 var2), as the engine takes the act: by its low byte.
int32_t* object_var(Command& c) {
    const int k = script_paths::object_arg(c.act & 0xff);
    return k == 1 ? &c.var1 : k == 2 ? &c.var2 : nullptr;
}

// Left out from an order (`c`'s object `v` gone): a damage keeps its damage (the unit that did it 0), the rest dropped.
void leave_out(Command& c, int32_t* v) {
    if ((c.act & 0xff) == ACT_DAMAGE) *v = 0;
    else drop(c);
}

long g_said = 0;
void say(const char* format, ...) {
    if (++g_said > 40) return;
    char text[400];
    va_list args;
    va_start(args, format);
    _vsnprintf_s(text, sizeof text, _TRUNCATE, format, args);
    va_end(args);
    patch::log("script orders: %s", text);
}

// ---- the rail map's points ----

bool rail_point_at(uint32_t v, int* x = nullptr, int* y = nullptr) {
    const int count = *reinterpret_cast<const int32_t*>(RAIL_DOTS_COUNT);
    uint8_t* const* items = *reinterpret_cast<uint8_t* const* const*>(RAIL_DOTS_ITEMS);
    if (!items || count <= 0) return false;
    for (int i = 0; i < count; ++i)
        if (reinterpret_cast<uintptr_t>(items[i]) == v) {
            if (x) *x = static_cast<int>(at<float>(items[i], DOT_X));
            if (y) *y = static_cast<int>(at<float>(items[i], DOT_Y));
            return true;
        }
    return false;
}

// ---- references an order holds on its goal ----

// The references queued 74s of destroyed holders left on each goal (the engine frees a queue without its references):
// a SetCommands 74 naming that goal takes one over before it raises the count itself.
std::unordered_map<uintptr_t, int> g_left;
long g_refs_raised = 0, g_refs_taken_over = 0;

void raise_ref(uint32_t goal) {
    if (!goal || !live_object(goal)) return;
    ++at<int32_t>(reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(goal)), O_REFS);
    ++g_refs_raised;
}

// ---- the pass over every object's commands when one has ended ----

struct Forget {
    uint32_t dead;
    long changed;
};

void forget_in(uint8_t* o, void* context) {
    Forget& f = *static_cast<Forget*>(context);
    int count = 0, capacity = 0;
    Command* items = commands(o, count, capacity);
    if (!items) return;
    for (int i = 0; i < capacity; ++i) {
        int32_t* v = object_var(items[i]);
        if (v && static_cast<uint32_t>(*v) == f.dead) {
            leave_out(items[i], v);
            ++f.changed;
        }
    }
}

long g_forgotten = 0;

// ---- GetCommands' texts ----

struct Written {
    std::vector<std::pair<uint32_t, uint32_t>> objects;              // a number, the serial of the object it was
    std::vector<std::pair<uint32_t, std::pair<int, int>>> points;    // a number, the place of the point it was
};
std::unordered_map<std::string, Written> g_written;
std::deque<std::string> g_written_order;   // the oldest first: at most WRITTEN kept
constexpr size_t WRITTEN = 4096;

// The commands of a text as SetCommands takes them (after the first "\x02"; script_paths::read_commands): act, var1..3.
std::vector<Command> parse(const std::string& text, bool mark = true) {
    std::vector<script_paths::TextCommand> read;
    script_paths::read_commands(text, read, mark);   // a fault: the commands before it (the door refused such a text)
    std::vector<Command> out;
    out.reserve(read.size());
    for (const auto& c : read) out.push_back({c.act, c.var[0], c.var[1], c.var[2]});
    return out;
}

// Object_SetCommandsFromString (0x44ada0, only SetCommands calls it, with the text after the "\x02"): each command pushed
// as the engine did (CommandList_Push, the act its character less 0x3c), read in its place (an ACT_NONE's ';' is its act).
constexpr uintptr_t COMMAND_LIST_PUSH = 0x4022b0;
using Push_t = void(__fastcall*)(uint8_t* list, void* edx, int act, int var1, int var2, int var3);
long g_none_read = 0;
void __fastcall set_commands_from_string(uint8_t* o, void*, char** text) {
    if (!o || !text || !*text) return;
    for (const Command& c : parse(*text, false)) {
        if ((c.act & 0xff) == ACT_EMPTY) ++g_none_read;
        reinterpret_cast<Push_t>(COMMAND_LIST_PUSH)(o + 0x58, nullptr, c.act, c.var1, c.var2, c.var3);
    }
}

// ---- the extern calls (restart.cpp's hook, through script_safety.cpp) ----

uint8_t* g_get_unit = nullptr;   // GetCommands' unit
uint8_t* g_set_unit = nullptr;   // SetCommands' unit, its count before, its text
int g_set_before = 0;
std::string g_set_text;

uint8_t* world_script() {
    uint8_t* world = *reinterpret_cast<uint8_t**>(G_WORLD);
    return world ? world + WORLD_SCRIPT : nullptr;
}

const sv::Value* value_back(int back) {
    uint8_t* script = world_script();
    if (!script) return nullptr;
    const int count = at<int32_t>(script, SCRIPT_COUNT);
    const sv::Value* values = at<sv::Value*>(script, SCRIPT_VALUES);
    return values && back < count ? &values[count - 1 - back] : nullptr;
}

uint8_t* object_back(int back) {
    const sv::Value* v = value_back(back);
    if (!v || !(v->flags & 0x10) || (v->flags & 1) || !v->value || !live_object(static_cast<uint32_t>(v->value))) return nullptr;
    return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(v->value)));
}

std::string text_back(int back) {
    const sv::Value* v = value_back(back);
    return v && (v->flags & 1) && v->text ? v->text : "";
}

// ---- the engine's code ----

using Destruct_t = void(__fastcall*)(uint8_t* object, void* edx);
Destruct_t g_engine_destruct = nullptr;
void __fastcall engine_destruct(uint8_t* engine, void* edx) {
    live_object_dying(engine);   // its TrainDestroy and the rest run before Object_Destruct
    g_engine_destruct(engine, edx);
}

// The objects that have a stack of commands: every stack gets its memory from CommandList_Reserve (the engine's other
// writes of a stack's items only clear it), so the pass at an object's end looks at these alone - not at every object
// of the world (a battle ends hundreds of shells and puffs of smoke a second, each of them once a pass over all).
// A list that is no object's (list - 0x58 no live object) is passed by.
std::unordered_set<uintptr_t> g_holders;

using Reserve_t = void(__fastcall*)(uint8_t* list, void* edx, int capacity);
Reserve_t g_reserve = nullptr;
void __fastcall reserve(uint8_t* list, void* edx, int capacity) {   // CommandList_Reserve (this = object + 0x58)
    const int before = at<int32_t>(list, 8);
    g_reserve(list, edx, capacity);
    const int after = at<int32_t>(list, 8);
    Command* items = at<Command*>(list, 0xc);
    if (items && after > before && after <= CAPACITY_MAX)
        for (int i = before < 0 ? 0 : before; i < after; ++i) items[i] = {ACT_EMPTY, 0, 0, 0};
    if (items && after > 0) g_holders.insert(reinterpret_cast<uintptr_t>(list) - O_STACK);
}

long g_delete_passed = 0, g_rails_kept = 0;
// Destroy's, Genocide's, ReplaceUnit's, act 134's delete of an object (mov ecx,<object>; call): not of one being
// destroyed, nor of a rail whose point would go from under a car (engine_acts.cpp).
void __fastcall delete_once(uint8_t* o) {
    if (live_object_dying_now(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(o)))) {
        if (++g_delete_passed <= 10) say("a delete of an object being destroyed (from a script its destruction runs) passed by - it ends once");
        return;
    }
    if (rail_under_car(o)) {
        if (++g_rails_kept <= 10) say("a script's delete of a rail with a car on its point refused - the rail stays");
        return;
    }
    using Delete_t = void*(__fastcall*)(uint8_t* object, void* edx, int flags);
    (*reinterpret_cast<Delete_t*>(*reinterpret_cast<uint8_t**>(o)))(o, nullptr, 1);
}

long g_pop_changed = 0;
// The order Object_Update takes to run (the stub at 0x446b2d: the popped entry, the object).
void __cdecl order_runs(Command* c, uint8_t* o) {
    GuardTimer timer;
    if (int32_t* v = object_var(*c)) {
        if (*v && !live_object(static_cast<uint32_t>(*v))) {
            if (++g_pop_changed <= 10) say("an order (act %d) whose object 0x%08x is none any more left out as it was to run", c->act & 0xff, static_cast<uint32_t>(*v));
            leave_out(*c, v);
            return;
        }
    }
    // what may have changed since the order was queued: the object's kind for act 62, the cars on a rail's points for 60
    const int low = c->act & 0xff;
    if ((low == script_paths::ACT_CHANGE_VID && !object_vid_kind_same(o, c->var1)) ||
        (low == script_paths::ACT_CHANGE_DIRECTION && rail_under_car(o))) {
        if (++g_pop_changed <= 10)
            say("an order (act %d) left out as it was to run - %s", low,
                low == script_paths::ACT_CHANGE_VID ? "a VID of another kind than the object's" : "a rail with a car on its point");
        drop(*c);
        return;
    }
    if ((c->act & 0xff) == ACT_ORDER && is_engine(o)) {
        for (int32_t* p : {&c->var2, &c->var3})
            if (*p && !rail_point_at(static_cast<uint32_t>(*p))) {
                if (++g_pop_changed <= 10) say("an engine's order (act 74) whose rail point 0x%08x is none any more: no point", static_cast<uint32_t>(*p));
                *p = 0;
            }
    }
}

long g_cycle_changed = 0;
// Act 71 (Object_Action's case, the stub at 0x446fb5): `*var1` + 1 becomes the count.
void __cdecl cycle_runs(uint8_t* o, int32_t* var1) {
    GuardTimer timer;
    int count = 0, capacity = 0;
    Command* items = commands(o, count, capacity);
    const int n = *var1;
    if (!items || n < -1 || n >= capacity) {
        if (++g_cycle_changed <= 10)
            say("act 71 (ACT_CYCLE_STACK) with var1 %d: the stack has %d slots - nothing brought back", n, items ? capacity : 0);
        *var1 = count - 1;   // the count stays
        return;
    }
    for (int i = count; i <= n; ++i) {   // the slots brought back
        Command& c = items[i];
        if (int32_t* v = object_var(c))
            if (*v && !live_object(static_cast<uint32_t>(*v))) leave_out(c, v);   // not reached: forget_in keeps them
        if ((c.act & 0xff) == ACT_ORDER && c.var1) raise_ref(static_cast<uint32_t>(c.var1));   // it runs, and releases, again
    }
}

uint8_t* new_stub(size_t size) { return static_cast<uint8_t*>(VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)); }

void put_rel(uint8_t* p, size_t& n, uintptr_t target) {
    const uint32_t r = static_cast<uint32_t>(target - (reinterpret_cast<uintptr_t>(p) + n + 4));
    std::memcpy(p + n, &r, 4);
    n += 4;
}

bool jump_to(uintptr_t at_, const uint8_t* expected, size_t size, const uint8_t* stub, const char* what) {
    if (!patch::check(at_, expected, size)) {
        patch::log("skipped script orders' %s @ %08X: unexpected bytes", what, static_cast<unsigned>(at_));
        return false;
    }
    uint8_t jump[16];
    jump[0] = 0xE9;
    const uint32_t r = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stub) - (at_ + 5));
    std::memcpy(jump + 1, &r, 4);
    for (size_t i = 5; i < size; ++i) jump[i] = 0x90;
    patch::write(at_, jump, size);
    patch::log("script orders: %s @ %08X", what, static_cast<unsigned>(at_));
    return true;
}

}  // namespace

// ---- for script_safety.cpp and script_refs.cpp ----

bool orders_rail_point(uint32_t value) { return !value || rail_point_at(value); }
bool orders_is_engine(uint8_t* object) { return is_engine(object); }

// An order a script gave through Action or AddCommand, taken (script_safety.cpp): act 74 raises its goal's count once.
void orders_given(uint8_t* unit, long long act, long long var1) {
    if (unit && (act & 0xff) == ACT_ORDER && var1) raise_ref(static_cast<uint32_t>(var1));
}

// After Object_CopyCommandsTo (engine_acts.cpp: a building's orders to the unit it made, act 35's unit): the copy's 74s
// run and release their goals as the original's do - each gets its reference (the stack is the copy's alone, cleared
// before it; what is above its count is armed by act 71 when brought back).
long g_refs_copied = 0;
void orders_copied(uint8_t* target) {
    int count = 0, capacity = 0;
    Command* items = commands(target, count, capacity);
    if (!items) return;
    for (int i = 0; i < count; ++i)
        if ((items[i].act & 0xff) == ACT_ORDER && items[i].var1 && live_object(static_cast<uint32_t>(items[i].var1))) {
            raise_ref(static_cast<uint32_t>(items[i].var1));
            ++g_refs_copied;
        }
}

// Object_Destruct's start (script_refs.cpp): the references its queued 74s hold stay on their goals.
void orders_holder_dies(uint8_t* object) {
    int count = 0, capacity = 0;
    Command* items = commands(object, count, capacity);
    if (!items) return;
    for (int i = 0; i < count; ++i)
        if ((items[i].act & 0xff) == ACT_ORDER && items[i].var1 && live_object(static_cast<uint32_t>(items[i].var1)))
            ++g_left[static_cast<uint32_t>(items[i].var1)];
}

// After Object_Destruct (script_refs.cpp): no order names the object any more.
void orders_forget(uint8_t* object) {
    GuardTimer timer;
    Forget f{static_cast<uint32_t>(reinterpret_cast<uintptr_t>(object)), 0};
    g_holders.erase(reinterpret_cast<uintptr_t>(object));
    for (auto it = g_holders.begin(); it != g_holders.end();) {
        if (live_object(static_cast<uint32_t>(*it))) {
            forget_in(reinterpret_cast<uint8_t*>(*it), &f);
            ++it;
        } else {
            it = g_holders.erase(it);   // no object (a list of something else, or one whose end was not seen)
        }
    }
    g_forgotten += f.changed;
    g_left.erase(reinterpret_cast<uintptr_t>(object));
}

// Before an extern call (script_safety.cpp, which has let it through).
void orders_before_extern(int function) {
    if (function == EXTERN_GET_COMMANDS) {
        g_get_unit = object_back(0);
    } else if (function == EXTERN_SET_COMMANDS) {
        g_set_unit = object_back(1);
        g_set_text = text_back(0);
        int capacity = 0;
        g_set_before = g_set_unit && commands(g_set_unit, g_set_before, capacity) ? g_set_before : 0;
    }
}

// After it (restart.cpp's hook).
void orders_after_extern(int function) {
    GuardTimer timer;
    if (function == EXTERN_GET_COMMANDS) {
        const std::string text = text_back(0);
        if (text.empty()) return;
        Written w;
        for (Command& c : parse(text)) {
            if (int32_t* v = object_var(c))
                if (*v) w.objects.push_back({static_cast<uint32_t>(*v), live_serial(static_cast<uint32_t>(*v))});
            if ((c.act & 0xff) == ACT_ORDER && is_engine(g_get_unit))
                for (int32_t p : {c.var2, c.var3}) {
                    int x = 0, y = 0;
                    if (p && rail_point_at(static_cast<uint32_t>(p), &x, &y)) w.points.push_back({static_cast<uint32_t>(p), {x, y}});
                }
        }
        if (!g_written.count(text)) {
            g_written_order.push_back(text);
            if (g_written_order.size() > WRITTEN) {
                g_written.erase(g_written_order.front());
                g_written_order.pop_front();
            }
        }
        g_written[text] = std::move(w);
        g_get_unit = nullptr;
        return;
    }
    if (function != EXTERN_SET_COMMANDS || !g_set_unit) return;
    uint8_t* unit = g_set_unit;
    g_set_unit = nullptr;
    if (!live_object(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(unit)))) return;
    int count = 0, capacity = 0;
    Command* items = commands(unit, count, capacity);
    if (!items) return;
    const auto it = g_written.find(g_set_text);
    const Written* w = it == g_written.end() ? nullptr : &it->second;
    const bool engine = is_engine(unit);
    for (int i = g_set_before; i < count; ++i) {
        Command& c = items[i];
        const char* why = nullptr;
        if (int32_t* v = object_var(c)) {
            if (*v) {
                uint32_t serial = 0;
                if (w)
                    for (const auto& o : w->objects)
                        if (o.first == static_cast<uint32_t>(*v)) serial = o.second;
                if (!serial || live_serial(static_cast<uint32_t>(*v)) != serial)
                    why = w ? "its object is no longer the one the text was written for" : "it names an object, and GetCommands did not write the text";
            }
            if (why) {
                say("SetCommands: a command (act %d) left out - %s", c.act & 0xff, why);
                leave_out(c, v);
                continue;
            }
        }
        if ((c.act & 0xff) == ACT_ORDER && engine) {
            for (int32_t p : {c.var2, c.var3}) {
                if (!p) continue;
                bool same = false;
                int x = 0, y = 0;
                if (w && rail_point_at(static_cast<uint32_t>(p), &x, &y))
                    for (const auto& d : w->points)
                        if (d.first == static_cast<uint32_t>(p) && d.second.first == x && d.second.second == y) same = true;
                if (!same) why = w ? "its rail point is no longer the one the text was written for" : "it names a rail point, and GetCommands did not write the text";
            }
            if (why) {
                say("SetCommands: an order (act 74) left out - %s", why);
                drop(c);
                continue;
            }
        }
        if ((c.act & 0xff) == ACT_ORDER && c.var1) {   // its reference: one a destroyed holder left, else a new one
            auto left = g_left.find(static_cast<uint32_t>(c.var1));
            if (left != g_left.end() && left->second > 0) {
                if (--left->second == 0) g_left.erase(left);
                ++g_refs_taken_over;
            } else {
                raise_ref(static_cast<uint32_t>(c.var1));
            }
        }
    }
}

void orders_report() {
    patch::log("script orders: %ld orders naming an ended object dropped from the stacks, %ld changed as they were to run, %ld act 71s held "
               "to the slots there are, %ld goal references raised, %ld taken over from destroyed holders, %ld deletes of a dying object "
               "passed by, %u texts of GetCommands kept",
               g_forgotten, g_pop_changed, g_cycle_changed, g_refs_raised, g_refs_taken_over, g_delete_passed,
               static_cast<unsigned>(g_written.size()));
    patch::log("script orders: %ld of the raised for copied orders (a building's unit, act 35), %ld ACT_NONE commands read back "
               "in their place by SetCommands, %ld deletes of a rail with a car on its point refused",
               g_refs_copied, g_none_read, g_rails_kept);
    void engine_acts_report();   // engine_acts.cpp
    engine_acts_report();
}

void install_script_orders() {
    {
        static const uint8_t start[] = {0x6A, 0xFF, 0x68, 0x28, 0x25, 0x47, 0x00};   // push -1; push 0x472528
        g_engine_destruct = reinterpret_cast<Destruct_t>(
            patch::hook(0x406320, start, sizeof start, reinterpret_cast<void*>(&engine_destruct), "Engine_Destruct (dying)"));
    }
    {
        static const uint8_t start[] = {0x51, 0x53, 0x8B, 0x5C, 0x24, 0x0C};   // push ecx; push ebx; mov ebx,[esp+0xc]
        g_reserve = reinterpret_cast<Reserve_t>(
            patch::hook(0x402300, start, sizeof start, reinterpret_cast<void*>(&reserve), "CommandList_Reserve (empty commands)"));
    }
    {
        static const uint8_t start[] = {0x6A, 0xFF, 0x68, 0xC0, 0x45, 0x47, 0x00};   // push -1; push 0x4745c0
        if (patch::redirect(0x44ada0, start, sizeof start, reinterpret_cast<void*>(&set_commands_from_string),
                            "Object_SetCommandsFromString (read in place)"))
            patch::log("script orders: SetCommands' text read in its place, as GetCommands wrote it @ 0044ADA0");
    }
    // Destroy, Genocide, ReplaceUnit, act 134 (ACT_DELETE_SPRITE, Object_Action):
    // mov edx,[r]; push 1; mov ecx,r; call [edx] -> mov ecx,r; call delete_once; nop
    struct Site { uintptr_t at; uint8_t r; };   // the object's register: eax 0, edi 7
    static const Site sites[] = {{0x43edd8, 0}, {0x441332, 7}, {0x4413f0, 7}, {0x446d6a, 0}};
    for (const Site& site : sites) {
        const uint8_t r = site.r;
        const uint8_t expected[] = {0x8B, static_cast<uint8_t>(0x10 | r), 0x6A, 0x01, 0x8B, static_cast<uint8_t>(0xC8 | r), 0xFF, 0x12};
        if (!patch::check(site.at, expected, sizeof expected)) {
            patch::log("skipped script orders' delete @ %08X: unexpected bytes", static_cast<unsigned>(site.at));
            continue;
        }
        uint8_t code[8] = {0x8B, static_cast<uint8_t>(0xC8 | r), 0xE8, 0, 0, 0, 0, 0x90};
        const uint32_t rel = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&delete_once) - (site.at + 7));
        std::memcpy(code + 3, &rel, 4);
        patch::write(site.at, code, sizeof code);
        patch::log("script orders: a delete not of an object being destroyed @ %08X", static_cast<unsigned>(site.at));
    }
    // Object_Update's pop: mov edi,[eax]; mov edx,[eax+0xc]; mov ebx,[eax+4]; mov ebp,[eax+8] (eax the entry, esi the object)
    {
        constexpr uintptr_t AT = 0x446b2d, BACK = 0x446b38;
        static const uint8_t expected[] = {0x8B, 0x38, 0x8B, 0x50, 0x0C, 0x8B, 0x58, 0x04, 0x8B, 0x68, 0x08};
        if (uint8_t* s = new_stub(64)) {
            size_t n = 0;
            static const uint8_t head[] = {0x60, 0x56, 0x50, 0xE8};   // pushad; push esi; push eax; call order_runs
            for (uint8_t b : head) s[n++] = b;
            put_rel(s, n, reinterpret_cast<uintptr_t>(&order_runs));
            static const uint8_t tail[] = {0x83, 0xC4, 0x08, 0x61};   // add esp, 8; popad
            for (uint8_t b : tail) s[n++] = b;
            for (uint8_t b : expected) s[n++] = b;
            s[n++] = 0xE9;
            put_rel(s, n, BACK);
            jump_to(AT, expected, sizeof expected, s, "an order's object and rail points looked at as it is to run");
        }
    }
    // act 71: mov edx,[esp+0x30] (var1); lea ecx,[esi+0x58] - esi the object
    {
        constexpr uintptr_t AT = 0x446fb5, BACK = 0x446fbc;
        static const uint8_t expected[] = {0x8B, 0x54, 0x24, 0x30, 0x8D, 0x4E, 0x58};
        if (uint8_t* s = new_stub(64)) {
            size_t n = 0;
            static const uint8_t head[] = {0x60, 0x8D, 0x44, 0x24, 0x50, 0x50, 0x56, 0xE8};   // pushad; lea eax,[esp+0x50]; push eax; push esi; call
            for (uint8_t b : head) s[n++] = b;
            put_rel(s, n, reinterpret_cast<uintptr_t>(&cycle_runs));
            static const uint8_t tail[] = {0x83, 0xC4, 0x08, 0x61};   // add esp, 8; popad
            for (uint8_t b : tail) s[n++] = b;
            for (uint8_t b : expected) s[n++] = b;
            s[n++] = 0xE9;
            put_rel(s, n, BACK);
            jump_to(AT, expected, sizeof expected, s, "act 71 only over the slots there are");
        }
    }
}
