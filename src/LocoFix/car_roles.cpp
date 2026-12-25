// A mod's car as the ammunition car or the repair car (docs/dev/mods.md "A car's role"): the field `carRole` of an
// object type, which the merge keeps beside the record (mods.cpp).
//
// The engine knows the two cars by their type's number alone: 45 fills the guns of its train, 85 repairs it, lays mines
// and takes them away. It asks `vid->nvid == 45` or `== 85` in 22 places of 9 functions (SITES: once a second in
// Engine_Move, the orders, the train's step, its stats, the mouse, the way's search), and a mod's type has a number of
// its own, 1300 and up. Here each of the places asks a table instead: the number a type counts as - its own for every
// type, 45 or 85 for a type a mod gave the role.
//
// The places are changed only when a mod in use gives a role, as the game opens the merged objects.res; without one not
// a byte of the engine's code is touched. All of them or none: a car that repairs but takes no orders is no repair car.
// The table is filled from the merge alone, so two computers with the same mods work the same (a network match compares
// mods\.merged\roles.tsv with the rest of that folder).
//
// A place is either `mov reg,[vid+4]` (the number compared later, in reg) or `cmp dword ptr [vid+4], 45 / 85` (or a
// register that holds it) with the jump or the setcc after it. A jump to a stub takes the place of the first whole
// instructions; the stub does the same with the number looked up, keeps every other register and the flags of the
// comparison, and goes back.
#include "car_roles.h"
#include "patch.h"
#include "script_value.h"

#include <cstring>

namespace {

constexpr int TYPES = 2048;   // World.vids ends at 0x7ff (mods_merge.h POOL_LAST)
int g_counts_as[TYPES];       // the number each type counts as in the places below
int g_base[TYPES];            // a new type's countsAs (0 none, -1 no type of that number) - GetVid(nvid, VID_BASE), 578
constexpr int NEW_FIRST = 1300;   // the first number of a new type (mods_merge.h POOL_FIRST)
bool g_any = false;           // a role is given and the places ask the table

struct Site {
    uintptr_t address;
    uint8_t size;       // the whole instructions taken, 5 bytes or more
    uint8_t role;       // 0: a load (mov reg,[vid+4]); else what the number is compared with
    uint8_t bytes[10];
    const char* where;
};
constexpr Site SITES[] = {
    {0x40661d, 6, 0, {0x8B, 0x42, 0x04, 0x83, 0xF8, 0x55}, "Engine_Move"},   // 85, then 45
    {0x4070fb, 10, 85, {0x83, 0x79, 0x04, 0x55, 0x0F, 0x85, 0x4A, 0x06, 0x00, 0x00}, "Engine_Action (a mine laid)"},
    {0x407468, 6, 85, {0x83, 0x78, 0x04, 0x55, 0x75, 0x29}, "Engine_Action (an order to a point)"},
    {0x407957, 6, 85, {0x83, 0x78, 0x04, 0x55, 0x75, 0x13}, "Engine_SetTrainCommand (a mine to lay)"},
    {0x407a54, 6, 45, {0x83, 0x78, 0x04, 0x2D, 0x74, 0x23}, "Engine_SetTrainCommand (who leads an attack)"},
    {0x407b10, 6, 45, {0x83, 0x78, 0x04, 0x2D, 0x74, 0x1E}, "Engine_SetTrainCommand (the guns)"},
    {0x407c7e, 6, 85, {0x83, 0x7A, 0x04, 0x55, 0x75, 0x1B}, "Engine_SetTrainCommand (already there)"},
    {0x407e30, 6, 85, {0x83, 0x79, 0x04, 0x55, 0x74, 0x04}, "Engine_UpdateArsenal"},
    {0x409551, 5, 85, {0x39, 0x4A, 0x04, 0x74, 0x0C}, "Train_FindRepairCar"},
    {0x40b524, 6, 85, {0x83, 0x78, 0x04, 0x55, 0x74, 0x75}, "Train_Update"},
    {0x40b7dd, 6, 85, {0x83, 0x7A, 0x04, 0x55, 0x75, 0x0A}, "Train_Update"},
    {0x40b901, 6, 85, {0x83, 0x7A, 0x04, 0x55, 0x74, 0x07}, "Train_Update"},
    {0x40bbf8, 5, 85, {0x39, 0x7A, 0x04, 0x74, 0x4F}, "Train_Update"},
    {0x40bdb4, 5, 85, {0x39, 0x69, 0x04, 0x75, 0x0D}, "Train_Update (at the mine's point)"},
    {0x40c05d, 5, 0, {0x8B, 0x48, 0x04, 0x8B, 0x06}, "TrainStats_AddCar"},   // 45
    {0x40c125, 6, 85, {0x83, 0x78, 0x04, 0x55, 0x74, 0x2B}, "TrainStats_AddCar (ammunition)"},
    {0x43143b, 6, 45, {0x83, 0x79, 0x04, 0x2D, 0x74, 0x54}, "Player_HandleMouse"},
    {0x431556, 6, 85, {0x83, 0x79, 0x04, 0x55, 0x75, 0x63}, "Player_HandleMouse (over a mine)"},
    {0x431607, 6, 45, {0x83, 0x79, 0x04, 0x2D, 0x74, 0x16}, "Player_HandleMouse (range)"},
    {0x43195b, 6, 0, {0x8B, 0x7B, 0x04, 0x83, 0xFF, 0x55}, "Player_HandleMouse"},   // 85, then 45
    {0x4351ee, 6, 0, {0x8B, 0x48, 0x04, 0x83, 0xF9, 0x55}, "RailMap_BeginSearch (the first car)"},
    {0x435209, 7, 85, {0x83, 0x78, 0x04, 0x55, 0x0F, 0x94, 0xC1}, "RailMap_BeginSearch (the last car)"},
};
constexpr size_t STUB = 64;   // bytes a stub has at most

struct Code {
    uint8_t* at;
    void bytes(std::initializer_list<uint8_t> b) { for (const uint8_t x : b) *at++ = x; }
    void copy(const uint8_t* from, size_t n) { std::memcpy(at, from, n); at += n; }
    void value(uint32_t v) { std::memcpy(at, &v, 4); at += 4; }
    void relative(uintptr_t target) { value(static_cast<uint32_t>(target - (reinterpret_cast<uintptr_t>(at) + 4))); }
    void jump(uintptr_t target) { *at++ = 0xE9; relative(target); }
    void look_up(uint8_t reg) {   // reg = g_counts_as[reg], a number past the table as it is
        bytes({0x81, static_cast<uint8_t>(0xF8 | reg)});   // cmp reg, TYPES
        value(TYPES);
        bytes({0x73, 0x07});                               // jae past the next one
        bytes({0x8B, static_cast<uint8_t>(0x04 | reg << 3), static_cast<uint8_t>(0x85 | reg << 3)});   // mov reg, [reg*4 + table]
        value(reinterpret_cast<uint32_t>(g_counts_as));
    }
};

void make_stub(const Site& s, uint8_t* where) {
    Code c{where};
    const uintptr_t back = s.address + s.size;
    const uint8_t vid = s.bytes[1] & 7;   // the register the VID is in (never esp: no SIB byte)
    if (!s.role) {
        const uint8_t reg = s.bytes[1] >> 3 & 7;
        c.copy(s.bytes, 3);   // mov reg, [vid + 4]
        c.look_up(reg);
        c.copy(s.bytes + 3, s.size - 3u);
        c.jump(back);
        return;
    }
    c.bytes({0x50, 0x8B, static_cast<uint8_t>(0x40 | vid), 0x04});   // push eax / mov eax, [vid + 4]
    c.look_up(0);
    c.bytes({0x83, 0xF8, s.role, 0x58});   // cmp eax, role / pop eax (the flags stay)
    const size_t n = s.bytes[0] == 0x83 ? 4 : 3;   // cmp [vid+4], imm8 or a register
    const uint8_t* next = s.bytes + n;
    if (*next == 0x74 || *next == 0x75) {   // je / jne short: the same, long
        c.bytes({0x0F, static_cast<uint8_t>(0x80 | (*next & 0x0F))});
        c.relative(back + static_cast<intptr_t>(static_cast<int8_t>(next[1])));
    } else if (*next == 0x0F && next[1] == 0x85) {   // jne long
        int32_t rel;
        std::memcpy(&rel, next + 2, 4);
        c.bytes({0x0F, 0x85});
        c.relative(back + rel);
    } else {
        c.copy(next, s.size - n);   // sete cl
    }
    c.jump(back);
}

bool ask_the_table() {
    static int done = 0;   // 1 changed, -1 not possible
    if (done) return done > 0;
    done = -1;
    for (const Site& s : SITES)
        if (!patch::check(s.address, s.bytes, s.size)) {
            patch::log("skipped the mods' car roles: unexpected bytes in %s @ %08X", s.where, static_cast<unsigned>(s.address));
            return false;
        }
    auto* page = static_cast<uint8_t*>(VirtualAlloc(nullptr, std::size(SITES) * STUB, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!page) {
        patch::log("skipped the mods' car roles: VirtualAlloc failed");
        return false;
    }
    std::memset(page, 0xCC, std::size(SITES) * STUB);
    for (const Site& s : SITES) {
        uint8_t* stub = page + (&s - SITES) * STUB;
        make_stub(s, stub);
        uint8_t code[10];
        std::memset(code, 0x90, sizeof code);
        code[0] = 0xE9;
        const uint32_t rel = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stub) - (s.address + 5));
        std::memcpy(code + 1, &rel, 4);
        patch::write(s.address, code, s.size);
    }
    done = 1;
    return true;
}

}  // namespace

void car_roles_use(const std::map<int, int>& roles) {
    for (int i = 0; i < TYPES; ++i) g_counts_as[i] = i;
    g_any = false;
    if (roles.empty() || !ask_the_table()) return;
    for (const auto& [nvid, as] : roles)
        if (nvid >= 0 && nvid < TYPES) g_counts_as[nvid] = as;
    g_any = true;
    for (const auto& [nvid, as] : roles) patch::log("mods: VID %d works as the %s car (carRole)", nvid, as == VID_AMMO_CAR ? "ammunition" : "repair");
}

int car_role(int nvid) {
    const int as = g_any && nvid >= 0 && nvid < TYPES ? g_counts_as[nvid] : nvid;
    return as == VID_AMMO_CAR || as == VID_REPAIR_CAR ? as : 0;
}

void car_bases_use(const std::map<int, int>& bases) {
    for (int i = 0; i < TYPES; ++i) g_base[i] = -1;
    for (const auto& [nvid, as] : bases)
        if (nvid >= NEW_FIRST && nvid < TYPES) g_base[nvid] = as;
    if (!bases.empty()) {
        int counted = 0;
        for (const auto& [nvid, as] : bases) counted += car_base(nvid) > 0;
        patch::log("mods: %zu new type(s), %d count as one of the game's in the scripts' lists (countsAs, VID_BASE)", bases.size(), counted);
    }
}

int car_base(int nvid) {
    if (nvid <= 0 || nvid >= TYPES) return 0;
    if (nvid >= NEW_FIRST && g_base[nvid] < 0) return -1;   // no type of that number: a script walks the new ones by it
    if (const int role = car_role(nvid)) return role;   // the role decides, not the base
    if (nvid < NEW_FIRST) return nvid;
    const int as = g_base[nvid];
    return as == VID_AMMO_CAR || as == VID_REPAIR_CAR ? 0 : as;   // a copy of 45 / 85 without carRole is a plain car
}

// GetVid(nvid, VID_ROLE) and GetVid(nvid, VID_BASE): the engine's GetVidData (162) has neither value (it logs "GetVid
// type" and pushes nothing).
bool car_roles_extern(uint8_t* world, int function) {
    constexpr int EXTERN_GET_VID_DATA = 162, VID_ROLE = 130, VID_BASE = 131;   // export.lgc.patch; VID_BASE: mods.cpp's bases.lgc
    constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
    constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;   // void __thiscall Script_PushInt(Script*, int)
    if (function != EXTERN_GET_VID_DATA) return false;
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    const auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count < 2 || (values[count - 1].flags & 1) || (values[count - 2].flags & 1)) return false;
    const int what = values[count - 1].value;
    if (what != VID_ROLE && what != VID_BASE) return false;
    const int nvid = values[count - 2].value;
    count -= 2;
    using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);
    reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, what == VID_ROLE ? car_role(nvid) : car_base(nvid));
    return true;
}
