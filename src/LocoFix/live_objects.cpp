// The objects of the world that exist now - for what a script gives as an object (script_safety.cpp, world_script.cpp).
//
// A script's value with flag 0x10 is an object: the engine pushes it (ScriptValue_InitObject, World_PushObject), the
// interpreter copies it, and when the object is deleted every value holding it is set to 0 (Script_ObjectDeleted; for
// every object since script_refs.cpp). So a script that only uses what the engine gave it never holds a number that is
// no object. The engine, though, takes any number where it expects an object - an act's var1, a value whose flag was
// forged (the interpreter's indexed store keeps a text's flag beside the object's, and such a value reads as the text's
// digits) - and calls through it. Every object of the world is made by Object_Construct (0x4457e0: every class's
// constructor calls it first) and ends in Object_Destruct (0x445cc0, hooked in script_refs.cpp, which tells this file):
// the set below is the objects between the two, and a number is an object only when it is one of them.
//
// The stand-ins the drawing makes on its own stack for each picture (Graphics_DrawVid: a health bar, each character of
// the editor's texts) are not counted: no script value can hold one, and they come and go thousands of times a frame.
//
// Each object also has its serial, counted up as objects are made: what a text of GetCommands named is checked by it
// (script_orders.cpp), not by the address alone, which a later object may get. "Ready" once Object_Construct has
// returned: its commands are set up then (script_orders.cpp's pass over every object's commands skips the others).
// "Dying" from its destructor's start (Engine_Destruct's or Object_Destruct's) to its end: a second delete of it -
// from a script its destruction runs - does nothing (script_orders.cpp).
#include "guard_time.h"
#include "patch.h"

#include <windows.h>

#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace {

constexpr uintptr_t OBJECT_CONSTRUCT = 0x4457e0;   // GameObject* __thiscall Object_Construct(this, vid, x, y, z, direction, parent)

using Construct_t = void*(__fastcall*)(void* self, void* edx, uint32_t vid, uint32_t x, uint32_t y, uint32_t z, uint32_t direction,
                                      uint32_t parent);
Construct_t g_construct = nullptr;
struct Live {
    uint32_t serial;
    bool ready;
};
std::unordered_map<uintptr_t, Live>* g_live = nullptr;
std::unordered_set<uintptr_t>* g_dying = nullptr;
uint32_t g_serial = 0;
SRWLOCK g_lock = SRWLOCK_INIT;
bool g_on = false;

// The last objects that ended, for what LocoFix.log says of a number that is no object (live_object_said).
struct Ended { uintptr_t at; int nvid; DWORD when; };
constexpr int ENDED = 4096;
Ended g_ended[ENDED] = {};
int g_ended_next = 0;

bool on_this_stack(const void* p) {
    const NT_TIB* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
    const uintptr_t a = reinterpret_cast<uintptr_t>(p);
    return a >= reinterpret_cast<uintptr_t>(tib->StackLimit) && a < reinterpret_cast<uintptr_t>(tib->StackBase);
}

// Counted before the constructor runs: what it does (the birth children, the VID's link object) may already hand the
// object on.
void* __fastcall object_construct(void* self, void* edx, uint32_t vid, uint32_t x, uint32_t y, uint32_t z, uint32_t direction,
                                  uint32_t parent) {
    const bool counted = self && !on_this_stack(self);
    if (counted) {
        GuardTimer timer;
        AcquireSRWLockExclusive(&g_lock);
        (*g_live)[reinterpret_cast<uintptr_t>(self)] = {++g_serial, false};
        ReleaseSRWLockExclusive(&g_lock);
    }
    void* result = g_construct(self, edx, vid, x, y, z, direction, parent);
    if (counted) {
        AcquireSRWLockExclusive(&g_lock);
        const auto it = g_live->find(reinterpret_cast<uintptr_t>(self));
        if (it != g_live->end()) it->second.ready = true;
        ReleaseSRWLockExclusive(&g_lock);
    }
    return result;
}

}  // namespace

// script_refs.cpp's Object_Destruct hook, before the destructor runs.
void live_object_ends(const void* object) {
    if (!g_on || !object || on_this_stack(object)) return;
    GuardTimer timer;
    const uint8_t* vid = *reinterpret_cast<uint8_t* const*>(static_cast<const uint8_t*>(object) + 0x1c);
    AcquireSRWLockExclusive(&g_lock);
    g_live->erase(reinterpret_cast<uintptr_t>(object));
    g_dying->erase(reinterpret_cast<uintptr_t>(object));
    g_ended[g_ended_next] = {reinterpret_cast<uintptr_t>(object), vid ? *reinterpret_cast<const int*>(vid + 4) : -1, GetTickCount()};
    g_ended_next = (g_ended_next + 1) % ENDED;
    ReleaseSRWLockExclusive(&g_lock);
}

namespace {
// The first word of `p` (an object's vtable), or 0 when it cannot be read.
uint32_t first_word(uintptr_t p) {
    __try {
        return *reinterpret_cast<const volatile uint32_t*>(p);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 0;
    }
}
}  // namespace

// What is known of a number that is no live object, for LocoFix.log: an object that ended (its VID, how long ago), or
// one never counted (its first word).
std::string live_object_said(uint32_t value) {
    char text[160];
    AcquireSRWLockShared(&g_lock);
    if (g_live->count(value)) {
        ReleaseSRWLockShared(&g_lock);
        return "a live object";
    }
    for (int k = 1; k <= ENDED; ++k) {
        const Ended& e = g_ended[(g_ended_next - k + ENDED) % ENDED];
        if (e.at == value && e.at) {
            const DWORD ago = GetTickCount() - e.when;
            ReleaseSRWLockShared(&g_lock);
            _snprintf_s(text, sizeof text, _TRUNCATE, "deleted %lu ms ago (VID %d)", static_cast<unsigned long>(ago), e.nvid);
            return text;
        }
    }
    ReleaseSRWLockShared(&g_lock);
    _snprintf_s(text, sizeof text, _TRUNCATE, "never counted (first word 0x%08X)", first_word(value));
    return text;
}

// Whether `value` is an object of the world now. Without the hook (unexpected bytes) every number is taken as before.
bool live_object(uint32_t value) {
    if (!value) return false;
    if (!g_on) return true;
    AcquireSRWLockShared(&g_lock);
    const bool live = g_live->count(value) != 0;
    ReleaseSRWLockShared(&g_lock);
    return live;
}

bool live_objects_on() { return g_on; }

// Its serial while it lives, else 0 (also without the hook).
uint32_t live_serial(uint32_t value) {
    if (!value || !g_on) return 0;
    AcquireSRWLockShared(&g_lock);
    const auto it = g_live->find(value);
    const uint32_t serial = it == g_live->end() ? 0 : it->second.serial;
    ReleaseSRWLockShared(&g_lock);
    return serial;
}

// Its destruction has begun (Engine_Destruct, Object_Destruct): until live_object_ends.
void live_object_dying(const void* object) {
    if (!g_on || !object || on_this_stack(object)) return;
    AcquireSRWLockExclusive(&g_lock);
    if (g_live->count(reinterpret_cast<uintptr_t>(object))) g_dying->insert(reinterpret_cast<uintptr_t>(object));
    ReleaseSRWLockExclusive(&g_lock);
}

bool live_object_dying_now(uint32_t value) {
    if (!value || !g_on) return false;
    AcquireSRWLockShared(&g_lock);
    const bool dying = g_dying->count(value) != 0;
    ReleaseSRWLockShared(&g_lock);
    return dying;
}

// Every live object Object_Construct has finished, to `each` (not changing the set: the pass of script_orders.cpp only
// writes the objects' commands).
void live_objects_each(void (*each)(uint8_t* object, void* context), void* context) {
    if (!g_on) return;
    AcquireSRWLockShared(&g_lock);
    for (const auto& o : *g_live)
        if (o.second.ready) each(reinterpret_cast<uint8_t*>(o.first), context);
    ReleaseSRWLockShared(&g_lock);
}

void install_live_objects() {
    g_live = new std::unordered_map<uintptr_t, Live>();
    g_dying = new std::unordered_set<uintptr_t>();
    g_live->reserve(1 << 14);
    // push -1 / push 0x4744f6 (the SEH frame of the constructor)
    const uint8_t start[] = {0x6A, 0xFF, 0x68, 0xF6, 0x44, 0x47, 0x00};
    g_construct = reinterpret_cast<Construct_t>(
        patch::hook(OBJECT_CONSTRUCT, start, sizeof start, reinterpret_cast<void*>(&object_construct), "Object_Construct"));
    g_on = g_construct != nullptr;
    if (g_on)
        patch::log("live objects: counted from Object_Construct @ %08X to Object_Destruct", static_cast<unsigned>(OBJECT_CONSTRUCT));
    else
        patch::log("live objects: not counted - a script's objects are taken as before");
}
