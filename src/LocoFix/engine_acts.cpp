// What the engine's own code does with numbers a map's script or a map's types can reach (docs/dev/engine.md "What a
// map's script may do"; the review of 2026-12-18):
//  - Object_SetAnimation (0x4488c0, act 61 ACT_CHANGE_ANIMATION and every act 0-16 that runs) refused only an
//    animation over 16 (`cmp edi,0x11; jl`, signed): a negative one indexed the VID's per-animation tables below their
//    start. Now 0-16 only; any other takes the engine's own refusal (its "new animation in ChangeAnimation" line);
//  - Class7's ammo[10] (a car with turrets: Class7_Action 0x418b90 act 62 and its end, Class7_SelectWeapon 0x419510)
//    is indexed by the nvid of its VID's link less 10 - a VID's link a map's types or SetVidData (field 59) set to
//    any VID, or none: the index is 0-9 or the store / the read is left out (and a missing link reads as none);
//  - GetGroundZ (0x420ec0, script function 158 and the engine's own calls) holds x and y to the map, but the grid has
//    map size / 8 cells rounded down: on a map whose size is no multiple of 8 the last column read the next row's first
//    cell and the last row past the grid. The cell is held to the grid (the same height wherever the original read
//    inside it); World_GetGroundZForVid's class-7 branch (0x420f70, a footprint's highest cell) the same;
//  - Cursor_SetCursor (0x4256b0: SetCursor 113, act 61 on the cursor) read its table of 36 Windows cursors by the type
//    with no bound and kept it for Cursor_Show to read again: 0-35 only;
//  - a rail point is freed when the last rail on it goes (RailDot_Release 0x432b00 at 0): an engine whose goal or patrol
//    points (goalDot +0xb0, patrolFrom +0xb4, patrolTo +0xb8) name it stops first (Engine_SetTrainCommand 0, the
//    engine's own stop, which clears all three) - its route search read the freed point. A car's own place (front and
//    rear: RailPos +0xc8, +0xd8 - the point it left and its link) is a rail's point too: in play a rail goes only by a
//    script (Destroy, Genocide, ReplaceUnit, act 134; act 60 turns a rail and makes its points anew), and those are
//    refused for a rail whose point would go from under a car (rail_under_car; the map editor moves the cars off
//    first, editor_edit.cpp); a rail that dies all the same (a type without a broken rail) leaves such a point kept
//    until the car is off (dot_release);
//  - Object_CopyCommandsTo (0x44abf0: a building's orders to the unit it makes, act 35's new unit) copies an act 74
//    without the reference its goal holds for it, so each copy released one more than it had: each copied 74 raises
//    it (script_orders.cpp's orders_copied).
#include "patch.h"
#include "script_paths.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <vector>

void live_objects_each(void (*each)(uint8_t* object, void* context), void* context);   // live_objects.cpp
bool live_object(uint32_t value);                                                         // live_objects.cpp
void orders_copied(uint8_t* target);                                                     // script_orders.cpp
void view_walls_rail_point_released();                                                   // view_walls.cpp: its kept answers go

namespace {

template <typename T> T& at(uint8_t* p, size_t offset) { return *reinterpret_cast<T*>(p + offset); }

constexpr uint32_t ENGINE_VTABLE = 0x47536c, RAIL_VTABLE = 0x475950;
constexpr size_t E_GOAL_DOT = 0xb0, E_PATROL_FROM = 0xb4, E_PATROL_TO = 0xb8, E_FRONT = 0xc8, E_REAR = 0xd8;
constexpr size_t POS_DOT = 0x00, POS_LINK = 0x0c;
constexpr size_t DOT_REFS = 0x00, DOT_LINK_COUNT = 0x18, DOT_LINKS = 0x1c, LINK_SIZE = 0x14;
constexpr size_t RAIL_NODE0 = 0x78, RAIL_NODE1 = 0x7c;
constexpr uintptr_t G_DELETING_ALL = 0x489934;   // 1 while Level_Release deletes every object
constexpr uintptr_t ENGINE_SET_TRAIN_COMMAND = 0x4078f0;

volatile long g_animation_refused = 0, g_ammo_left_out = 0, g_ground_held = 0, g_points_stopped = 0, g_engines_passed = 0,
              g_held_released = 0;

// ---- Object_SetAnimation: 0-16 ----

uintptr_t g_animation_ok = 0x4488ff, g_animation_refuse = 0x4488ce;
void __cdecl animation_negative(int animation) {
    if (InterlockedIncrement(&g_animation_refused) <= 10)
        patch::log("engine acts: an animation %d refused (0-16; the engine's own line follows in error.log)", animation);
}
// In place of `cmp edi,0x11; mov esi,ecx; jl 0x4488ff` (edi the animation, ecx the object).
__declspec(naked) void animation_stub() {
    __asm {
        mov esi, ecx
        cmp edi, 0x11
        jb ok
        test edi, edi
        jns refuse
        pushad
        push edi
        call animation_negative
        add esp, 4
        popad
    refuse:
        jmp dword ptr [g_animation_refuse]
    ok:
        jmp dword ptr [g_animation_ok]
    }
}

// ---- Class7's ammo[link nvid - 10] ----

void __cdecl ammo_left_out(int where) {
    if (InterlockedIncrement(&g_ammo_left_out) <= 10)
        patch::log("engine acts: a car's ammo slot outside 0-9 (its VID's link) - left out (%s)",
                   where == 1 ? "act 62's store" : where == 2 ? "act 62's read" : "a weapon's choice");
}
struct NoLink {
    int vtable, nvid;
} g_no_link = {0, -1};   // a link that is none: its nvid -1 makes the index none
uintptr_t g_back_a = 0x419241, g_back_b = 0x41945b, g_back_c1 = 0x419581, g_back_c2 = 0x419592, g_unit_action = 0x44cbf0;
// Class7_Action act 62: `mov edx,[edi+0x5c]; mov ecx,[edx+4]; mov [esi+ecx*4+0x78],eax` (edi the VID, esi the car)
__declspec(naked) void ammo_store_stub() {
    __asm {
        mov edx, [edi + 0x5c]
        test edx, edx
        jz skip
        mov ecx, [edx + 4]
        lea edx, [ecx - 10]
        cmp edx, 9
        ja skip
        mov [esi + ecx * 4 + 0x78], eax
        jmp dword ptr [g_back_a]
    skip:
        pushad
        push 1
        call ammo_left_out
        add esp, 4
        popad
        jmp dword ptr [g_back_a]
    }
}
// Class7_Action's end: `mov ecx,[edi+0x5c]; mov edx,[ecx+4]; mov ecx,[esi+edx*4+0x78]; sub ecx,eax; push ecx;
// push 0x5d; mov ecx,esi; call Unit_Action` - two zeros (var2, var3) pushed before; left out, they are taken off
__declspec(naked) void ammo_read_stub() {
    __asm {
        mov ecx, [edi + 0x5c]
        test ecx, ecx
        jz skip
        mov edx, [ecx + 4]
        lea ecx, [edx - 10]
        cmp ecx, 9
        ja skip
        mov ecx, [esi + edx * 4 + 0x78]
        sub ecx, eax
        push ecx
        push 0x5d
        mov ecx, esi
        call dword ptr [g_unit_action]
        jmp dword ptr [g_back_b]
    skip:
        add esp, 8
        pushad
        push 2
        call ammo_left_out
        add esp, 4
        popad
        jmp dword ptr [g_back_b]
    }
}
// Class7_SelectWeapon: `mov edx,[edi+0x5c]; lea edi,[ebx+0xa]` - a missing link reads as none
__declspec(naked) void weapon_link_stub() {
    __asm {
        mov edx, [edi + 0x5c]
        lea edi, [ebx + 0xa]
        test edx, edx
        jnz done
        lea edx, g_no_link
    done:
        jmp dword ptr [g_back_c1]
    }
}
// ... `mov [esi+ecx*4+0x78],eax; mov ecx,[esi+0x40]` (ecx the link's nvid)
__declspec(naked) void weapon_store_stub() {
    __asm {
        lea edx, [ecx - 10]
        cmp edx, 9
        ja skip
        mov [esi + ecx * 4 + 0x78], eax
        jmp cont
    skip:
        pushad
        push 3
        call ammo_left_out
        add esp, 4
        popad
    cont:
        mov ecx, [esi + 0x40]
        jmp dword ptr [g_back_c2]
    }
}

// ---- GetGroundZ: the cell within the grid ----

uintptr_t g_ftol = 0x456a0c, g_back_ground = 0x420f5f;
// In place of `mov edi,[esi+0x208]; imul edi,eax; call ftol; add edi,eax; mov eax,[esi+0x204];
// movsx ecx,word [eax+edi*2]; mov [esp+0xc],ecx` - eax the row, the column still on the FPU's stack (esi the world:
// grid +0x204, gridWidth +0x208, gridHeight +0x20c)
__declspec(naked) void ground_stub() {
    __asm {
        mov edi, [esi + 0x20c]
        dec edi
        cmp eax, edi
        jle row_low
        mov eax, edi
        lock inc dword ptr [g_ground_held]
    row_low:
        test eax, eax
        jge row_ok
        xor eax, eax
    row_ok:
        imul eax, [esi + 0x208]
        mov edi, eax
        call dword ptr [g_ftol]
        mov ecx, [esi + 0x208]
        dec ecx
        cmp eax, ecx
        jle col_low
        mov eax, ecx
        lock inc dword ptr [g_ground_held]
    col_low:
        test eax, eax
        jge col_ok
        xor eax, eax
    col_ok:
        add edi, eax
        mov eax, [esi + 0x204]
        test eax, eax
        jz none
        cmp dword ptr [esi + 0x208], 0
        jle none
        cmp dword ptr [esi + 0x20c], 0
        jle none
        movsx ecx, word ptr [eax + edi * 2]
        jmp done
    none:
        xor ecx, ecx
    done:
        mov [esp + 0xc], ecx
        jmp dword ptr [g_back_ground]
    }
}

// ---- World_GetGroundZForVid's class-7 branch: the same cells within the grid ----

uintptr_t g_back_vid_row = 0x421116, g_back_vid_col = 0x421123;
// In place of `mov esi,[ebp+0x208]; mov ebx,[ebp+0x204]; imul esi,eax` (ebp the world, eax the footprint's row)
__declspec(naked) void ground_vid_row_stub() {
    __asm {
        mov esi, [ebp + 0x20c]
        dec esi
        cmp eax, esi
        jle row_low
        mov eax, esi
        lock inc dword ptr [g_ground_held]
    row_low:
        test eax, eax
        jge row_ok
        xor eax, eax
    row_ok:
        mov esi, [ebp + 0x208]
        mov ebx, [ebp + 0x204]
        imul esi, eax
        jmp dword ptr [g_back_vid_row]
    }
}
// In place of `add eax,esi; movsx eax,word [ebx+eax*2]` (eax the column, esi row * gridWidth, ebx the grid)
__declspec(naked) void ground_vid_col_stub() {
    __asm {
        push ecx
        mov ecx, [ebp + 0x208]
        dec ecx
        cmp eax, ecx
        jle col_low
        mov eax, ecx
        lock inc dword ptr [g_ground_held]
    col_low:
        test eax, eax
        jge col_ok
        xor eax, eax
    col_ok:
        pop ecx
        test ebx, ebx
        jz none
        cmp dword ptr [ebp + 0x208], 0
        jle none
        cmp dword ptr [ebp + 0x20c], 0
        jle none
        add eax, esi
        movsx eax, word ptr [ebx + eax * 2]
        jmp dword ptr [g_back_vid_col]
    none:
        xor eax, eax
        jmp dword ptr [g_back_vid_col]
    }
}

// ---- Cursor_SetCursor: a type of the cursor table ----

// The 36 Windows cursors (Cursor_Show's names 0x47bc80-0x47bd10): Cursor_SetCursor read cursors[type] with no bound
// and kept the type as the cursor's animation, which Cursor_Show reads the table with again (script_paths.h
// cursor_type).
volatile long g_cursor_refused = 0;
using CursorSet_t = void(__fastcall*)(uint8_t* cursor, void* edx, int type);
CursorSet_t g_cursor_set = nullptr;
void __fastcall cursor_set(uint8_t* cursor, void* edx, int type) {
    if (!script_paths::cursor_type(type)) {
        if (InterlockedIncrement(&g_cursor_refused) <= 10) patch::log("engine acts: a cursor type %d refused (0-35)", type);
        return;
    }
    g_cursor_set(cursor, edx, type);
}

// ---- act 62 (ACT_CHANGE_VID): the new VID's link ----

// Object_Action's act 62 deletes the old VID's links (Object_DeleteLinkedOfVid) and makes the new VID's link
// (Object_CreateLinked) as a new object, which is shown: a parent hidden by act 98 (ACT_SET_INVISIBLE, which hides its
// whole link chain, Object_HideChain) got a visible link (BUGS.md F63). The new link is hidden with it, as act 98 would
// hide it; act 98 with 0 shows the chain again as before.
// Act 62 also sets the object's direction to 0 before it makes the link and turns it back to the old one (ebx) only
// after: the link was made facing 0, and Object_SetDirection turns a link with the parent only when the link's VID
// turns at once (rotateSpeed 0) - a link that turns by itself (a light, a gun: the game's rotateTime 2500) kept 0 (a
// gun turned back by itself; a light of several directions showed another frame, so another colour: BUGS.md F64). Object_Construct turns the object first and makes
// its link after, with its direction: the link is made so here too - the object's direction set for the call and put
// back to 0 after it, so act 62's own turn that follows sets the object's frames as before.
uintptr_t g_create_linked = 0x44aaf0, g_hide_chain = 0x432530, g_back_change_link = 0x447252;
// In place of `mov ecx,esi; call Object_CreateLinked` (esi the object, ebx its direction before act 62 set it to 0)
__declspec(naked) void change_link_stub() {
    __asm {
        mov [esi + 0x4c], ebx
        mov ecx, esi
        call dword ptr [g_create_linked]
        mov dword ptr [esi + 0x4c], 0
        test dword ptr [esi + 0x28], 0x8000
        jz shown
        mov ecx, [esi + 0x40]
        test ecx, ecx
        jz shown
        call dword ptr [g_hide_chain]
    shown:
        jmp dword ptr [g_back_change_link]
    }
}

// ---- the engines on and towards a rail point ----

struct Engines {
    std::vector<uint8_t*> list;
};
void collect_engine(uint8_t* o, void* context) {
    if (*reinterpret_cast<uint32_t*>(o) == ENGINE_VTABLE) static_cast<Engines*>(context)->list.push_back(o);
}
bool alive(uint8_t* o) { return live_object(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(o))); }

// Whether a car of `e` stands on `dot` or on a link to it (its RailPos: the point it left, and the link's other end).
bool car_on(uint8_t* e, uint8_t* dot) {
    for (size_t pos : {E_FRONT, E_REAR}) {
        uint8_t* from = at<uint8_t*>(e, pos + POS_DOT);
        if (!from) continue;
        if (from == dot) return true;
        const int link = at<int32_t>(e, pos + POS_LINK), links = at<int32_t>(from, DOT_LINK_COUNT);
        if (link >= 0 && link < links && link < 6 && at<uint8_t*>(from, DOT_LINKS + link * LINK_SIZE) == dot) return true;
    }
    return false;
}

using Release_t = void(__fastcall*)(uint8_t* dot, void* edx);
Release_t g_release = nullptr;
using SetTrainCommand_t = void(__fastcall*)(uint8_t* engine, void* edx, int command, void* goal, void* goal_dot, void* patrol_from);

bool car_on_dot(uint8_t* dot) {
    Engines e;
    live_objects_each(&collect_engine, &e);
    for (uint8_t* engine : e.list)
        if (alive(engine) && car_on(engine, dot)) return true;
    return false;
}
// Before a point goes: the engines whose goal or patrol point it is stop (a stop may end another engine of the list:
// each is looked at only while it lives).
void stop_engines_towards(uint8_t* dot) {
    Engines e;
    live_objects_each(&collect_engine, &e);
    for (uint8_t* engine : e.list) {
        if (!alive(engine)) {
            InterlockedIncrement(&g_engines_passed);
            continue;
        }
        if (at<uint8_t*>(engine, E_GOAL_DOT) == dot || at<uint8_t*>(engine, E_PATROL_FROM) == dot || at<uint8_t*>(engine, E_PATROL_TO) == dot) {
            if (InterlockedIncrement(&g_points_stopped) <= 10)
                patch::log("engine acts: a rail point an engine drove to or patrolled goes - the train stops (its goal and patrol points cleared)");
            reinterpret_cast<SetTrainCommand_t>(ENGINE_SET_TRAIN_COMMAND)(engine, nullptr, 0, nullptr, nullptr, nullptr);
        }
    }
}

// The points whose last rail went while a car stood on them or on a link to them (in play, not as the level ends):
// kept - with their one reference, in the rail map - until no car is there, then released at the next release of
// any point, and all of them after the level's release (engine_acts_level_released). A rail goes so past a script's
// refused delete when its type has no broken rail to become (Rail_Action keeps a destroyed rail only when child 15
// is a rail; SetVidData may clear it): the object ends in Object_Update, and its points went from under the car.
std::vector<uint8_t*> g_held;
volatile long g_points_held = 0;

void __fastcall dot_release(uint8_t* dot, void* edx) {
    if (!dot || *reinterpret_cast<const int32_t*>(G_DELETING_ALL)) {
        g_release(dot, edx);
        return;
    }
    view_walls_rail_point_released();
    if (!g_held.empty()) {
        std::vector<uint8_t*> held;
        held.swap(g_held);
        for (uint8_t* d : held) {
            if (d == dot) {   // a rail took it again (its reference was raised): the one kept is given back
                if (at<int32_t>(d, DOT_REFS) >= 2) g_release(d, nullptr);
                continue;
            }
            if (at<int32_t>(d, DOT_REFS) == 1 && car_on_dot(d)) {
                g_held.push_back(d);
                continue;
            }
            if (at<int32_t>(d, DOT_REFS) == 1) stop_engines_towards(d);
            g_release(d, nullptr);
            InterlockedIncrement(&g_held_released);
        }
    }
    if (at<int32_t>(dot, DOT_REFS) == 1) {
        if (car_on_dot(dot)) {
            if (InterlockedIncrement(&g_points_held) <= 10)
                patch::log("engine acts: a rail point's last rail went with a car on it - the point kept until the car is off");
            g_held.push_back(dot);
            return;
        }
        stop_engines_towards(dot);
    }
    g_release(dot, edx);
}

using Copy_t = void(__fastcall*)(uint8_t* from, void* edx, uint8_t* to);
Copy_t g_copy = nullptr;
void __fastcall copy_commands(uint8_t* from, void* edx, uint8_t* to) {
    g_copy(from, edx, to);
    if (to && to != from) orders_copied(to);
}

// `expected` (whole instructions, no relative jump or call left in them that the stub does not make itself) become a
// jump to `stub` and nops; the stub jumps back.
bool site(uintptr_t address, const uint8_t* expected, size_t size, void* stub, const char* what) {
    if (size < 5 || size > 32 || !patch::check(address, expected, size)) {
        patch::log("skipped engine acts' %s @ %08X: unexpected bytes", what, static_cast<unsigned>(address));
        return false;
    }
    uint8_t code[32];
    std::memset(code, 0x90, sizeof code);
    code[0] = 0xE9;
    const int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(stub) - (address + 5));
    std::memcpy(code + 1, &rel, 4);
    patch::write(address, code, size);
    patch::log("engine acts: %s @ %08X", what, static_cast<unsigned>(address));
    return true;
}

}  // namespace

// The VID `nvid` of the world, or nullptr.
uint8_t* world_vid(long long nvid) {
    uint8_t* world = *reinterpret_cast<uint8_t**>(0x4a9d38);
    if (!world || nvid < 0 || nvid >= at<int32_t>(world, 0x290) || nvid >= 0x800) return nullptr;
    return reinterpret_cast<uint8_t**>(world + 0x294)[nvid];   // World.vids, an array in place
}

// Act 62 (ACT_CHANGE_VID): whether `nvid` may become the VID of an object of VID `own` - none at all (the engine does
// nothing then) or one of the same spriteClass. Of another kind, the object's own fields would be read as that kind's
// (a building's as a train car's ...): the engine wrote a line and went on.
bool vid_kind_same(uint8_t* own, long long nvid) {
    uint8_t* to = world_vid(nvid);
    if (!own || !to) return true;
    return at<int32_t>(own, 0x10) == at<int32_t>(to, 0x10);
}
bool object_vid_kind_same(uint8_t* object, long long nvid) { return !object || vid_kind_same(at<uint8_t*>(object, 0x1c), nvid); }
bool nvid_kind_same(long long own, long long nvid) { return !world_vid(own) || vid_kind_same(world_vid(own), nvid); }

// Whether deleting or turning `rail` (a Rail object) would free a point a car stands on or drives along a link to.
bool rail_under_car(uint8_t* rail) {
    if (!rail || *reinterpret_cast<uint32_t*>(rail) != RAIL_VTABLE) return false;
    uint8_t* going[2] = {nullptr, nullptr};
    int n = 0;
    for (size_t node : {RAIL_NODE0, RAIL_NODE1}) {
        uint8_t* dot = at<uint8_t*>(rail, node);
        if (dot && at<int32_t>(dot, DOT_REFS) == 1) going[n++] = dot;
    }
    if (!n) return false;
    Engines e;
    live_objects_each(&collect_engine, &e);
    for (uint8_t* engine : e.list)
        for (int i = 0; i < n; ++i)
            if (car_on(engine, going[i])) return true;
    return false;
}

// After the level's release (level_types.cpp, GameWorld vtable slot 5): every object is gone, the points around a
// kept one with it (each took its link to it along), so the kept points go now - none is left in the rail map for
// the next level.
void engine_acts_level_released() {
    if (!g_release || g_held.empty()) return;
    std::vector<uint8_t*> held;
    held.swap(g_held);
    patch::log("engine acts: %u rail points kept under a car released with the level", static_cast<unsigned>(held.size()));
    for (uint8_t* d : held)
        while (at<int32_t>(d, DOT_REFS) > 0) {
            const int before = at<int32_t>(d, DOT_REFS);
            g_release(d, nullptr);
            if (before == 1) break;   // freed
        }
}

void engine_acts_report() {
    patch::log("engine acts: %ld animations refused, %ld cursor types refused, %ld ammo slots left out, %ld ground cells held "
               "to the grid, %ld trains stopped as their rail point went (%ld engines ended by an earlier stop passed by), "
               "%ld rail points kept under a car (%ld released when the car was off)",
               g_animation_refused, g_cursor_refused, g_ammo_left_out, g_ground_held, g_points_stopped, g_engines_passed,
               g_points_held, g_held_released);
}

void install_engine_acts() {
    {
        static const uint8_t b[] = {0x83, 0xFF, 0x11, 0x8B, 0xF1, 0x7C, 0x31};
        site(0x4488c7, b, sizeof b, reinterpret_cast<void*>(&animation_stub), "an animation only 0-16");
    }
    {
        static const uint8_t a[] = {0x8B, 0x57, 0x5C, 0x8B, 0x4A, 0x04, 0x89, 0x44, 0x8E, 0x78};
        site(0x419237, a, sizeof a, reinterpret_cast<void*>(&ammo_store_stub), "a car's ammo slot 0-9 (act 62's store)");
        static const uint8_t b[] = {0x8B, 0x4F, 0x5C, 0x8B, 0x51, 0x04, 0x8B, 0x4C, 0x96, 0x78, 0x2B, 0xC8, 0x51, 0x6A, 0x5D,
                                    0x8B, 0xCE, 0xE8, 0x95, 0x37, 0x03, 0x00};   // call Unit_Action from 0x419456
        site(0x419445, b, sizeof b, reinterpret_cast<void*>(&ammo_read_stub), "a car's ammo slot 0-9 (act 62's read)");
        static const uint8_t c1[] = {0x8B, 0x57, 0x5C, 0x8D, 0x7B, 0x0A};
        static const uint8_t c2[] = {0x89, 0x44, 0x8E, 0x78, 0x8B, 0x4E, 0x40};
        if (patch::check(0x41957b, c1, sizeof c1) && patch::check(0x41958b, c2, sizeof c2)) {
            site(0x41957b, c1, sizeof c1, reinterpret_cast<void*>(&weapon_link_stub), "a car's missing link read as none");
            site(0x41958b, c2, sizeof c2, reinterpret_cast<void*>(&weapon_store_stub), "a car's ammo slot 0-9 (a weapon's choice)");
        } else {
            patch::log("skipped engine acts' weapon choice @ 0041957B: unexpected bytes");
        }
    }
    {
        static const uint8_t b[] = {0x8B, 0xBE, 0x08, 0x02, 0x00, 0x00, 0x0F, 0xAF, 0xF8, 0xE8, 0xBD, 0x5A, 0x03, 0x00, 0x03, 0xF8,
                                    0x8B, 0x86, 0x04, 0x02, 0x00, 0x00, 0x0F, 0xBF, 0x0C, 0x78, 0x89, 0x4C, 0x24, 0x0C};
        site(0x420f41, b, sizeof b, reinterpret_cast<void*>(&ground_stub), "a ground cell within the grid");
        static const uint8_t r[] = {0x8B, 0xB5, 0x08, 0x02, 0x00, 0x00, 0x8B, 0x9D, 0x04, 0x02, 0x00, 0x00, 0x0F, 0xAF, 0xF0};
        static const uint8_t c[] = {0x03, 0xC6, 0x0F, 0xBF, 0x04, 0x43};
        if (patch::check(0x421107, r, sizeof r) && patch::check(0x42111d, c, sizeof c)) {
            site(0x421107, r, sizeof r, reinterpret_cast<void*>(&ground_vid_row_stub), "a ground row within the grid (a class-7 footprint)");
            site(0x42111d, c, sizeof c, reinterpret_cast<void*>(&ground_vid_col_stub), "a ground cell within the grid (a class-7 footprint)");
        } else {
            patch::log("skipped engine acts' class-7 footprint @ 00421107: unexpected bytes");
        }
    }
    {
        static const uint8_t b[] = {0x8B, 0xCE, 0xE8, 0x9E, 0x38, 0x00, 0x00};   // mov ecx,esi; call Object_CreateLinked
        site(0x44724b, b, sizeof b, reinterpret_cast<void*>(&change_link_stub), "act 62's new link made with its parent's direction, hidden with it");
    }
    {
        static const uint8_t start[] = {0x56, 0x8B, 0xF1, 0x57, 0x8B, 0x46, 0x70};   // push esi; mov esi,ecx; push edi; mov eax,[esi+0x70]
        g_cursor_set = reinterpret_cast<CursorSet_t>(
            patch::hook(0x4256b0, start, sizeof start, reinterpret_cast<void*>(&cursor_set), "Cursor_SetCursor (a type of the cursor table)"));
    }
    {
        static const uint8_t start[] = {0x56, 0x8B, 0xF1, 0x8B, 0x06};   // push esi; mov esi,ecx; mov eax,[esi]
        g_release = reinterpret_cast<Release_t>(
            patch::hook(0x432b00, start, sizeof start, reinterpret_cast<void*>(&dot_release), "RailDot_Release (the trains towards it stop)"));
    }
    {
        static const uint8_t start[] = {0x51, 0x53, 0x55, 0x8B, 0xE9};   // push ecx; push ebx; push ebp; mov ebp,ecx
        g_copy = reinterpret_cast<Copy_t>(
            patch::hook(0x44abf0, start, sizeof start, reinterpret_cast<void*>(&copy_commands), "Object_CopyCommandsTo (the copies' references)"));
    }
}
