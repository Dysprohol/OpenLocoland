// Values of an object type's record that crashed the game as it loaded (BUGS.md F44).
//
// Vid_Read (0x44dd80) reads an OBJ record - of objects.res at the start, of a map's own records
// when the map loads (World_LoadVid 0x421900 reads each record twice: into a temporary Vid and
// into the real one; ReloadVid 0x421630 again) - and right after the record's fields computes the
// rounding of a direction into a frame:
//
//   44e133: mov ecx,[edi+64h]        ; nDir
//   44e136: mov [edi+410h],eax       ; canMove
//   44e13c: mov eax,80h
//   44e141: cdq
//   44e142: fld dword [edi+1Ch]
//   44e145: idiv ecx                 ; dirHalfStep = 0x80 / nDir
//
// with no check of nDir. A record of nDir 0 raises EXCEPTION_INT_DIVIDE_BY_ZERO at 0x44e145 and
// the game dies before its window shows anything (a modder's test mod, 2026-12-03: a new type of
// nDir 0). The game's own 796 types all have nDir 1 or more, so the original never got there.
// The engine's later uses of nDir (Object_SetDirection, the child's direction) check it for 0
// themselves; a negative one passes there and turns a direction into a frame before the first
// of the animation (direction * nDir >> 8 is below 0), outside the picture's frames.
//
// The fix: the 14 bytes from 0x44e133 become `mov [edi+410h],eax` and a call of read_directions,
// which takes nDir into ecx as before - and first, when it is below 1, writes 1 into the record's
// Vid (the record is read as one direction: what a type whose picture is one look needs) with a
// line in LocoFix.log naming the type. The temporary Vid of World_LoadVid (nvid -1) is mended the
// same way without a line, so each type is named once. A record of nDir 1 or more goes through
// with the same registers as before: ecx = nDir, eax = 0x80, edx left to the `cdq` after.
//
// The record's weapon is the same kind of value: Objects_Load (0x4212d0) and ReloadVid point the
// type at World.weapons[weaponIndex] when `weaponIndex < weaponCount` - a signed compare, `jge` to
// the other branch - so a negative index points before the array, and Vid_ResolveLinks reads the
// weapon's lifeTime from there as the objects are loaded: some bytes of the heap for -1, an access
// violation for an index far enough below. The other branch is the engine's own answer to an index
// past the last weapon: Objects_Load logs "nWeapon > noWeapon" with it and both take weapon 0.
// `jae` in place of the `jge` (one byte each, 7D -> 73) sends a negative index there too; an index
// of 0 or more compares as before (the count is never below 0).
#include "patch.h"

namespace {

constexpr uintptr_t DIR_STEP = 0x44e133;   // mov ecx,[edi+64h]; mov [edi+410h],eax; mov eax,80h
constexpr size_t VID_NVID = 0x04, VID_NAME = 0x08, VID_NDIR = 0x64;

constexpr uintptr_t WEAPON_TEST_LOAD = 0x42144a;     // Objects_Load: cmp eax,edx; jge 42145c
constexpr uintptr_t WEAPON_TEST_RELOAD = 0x421830;   // ReloadVid: cmp eax,edx; jge 421848

LONG g_mended = 0;

void __stdcall mend_directions(uint8_t* vid) {
    int32_t n_dir;
    std::memcpy(&n_dir, vid + VID_NDIR, 4);
    const int32_t one = 1;
    std::memcpy(vid + VID_NDIR, &one, 4);
    int32_t nvid;
    std::memcpy(&nvid, vid + VID_NVID, 4);
    if (nvid == -1) return;   // World_LoadVid's temporary: the real Vid of the same record follows
    if (InterlockedIncrement(&g_mended) > 64) return;
    const char* name = *reinterpret_cast<const char* const*>(vid + VID_NAME);
    patch::log("VID %d '%s': nDir %d - read as 1 direction (the engine divided by it)", nvid, name ? name : "", n_dir);
}

__declspec(naked) void read_directions() {
    __asm {
        mov ecx, [edi + 0x64]
        cmp ecx, 1
        jge done
        push edi
        call mend_directions
        mov ecx, [edi + 0x64]
    done:
        mov eax, 0x80
        ret
    }
}

void install_directions() {
    const uint8_t expected[] = {0x8B, 0x4F, 0x64, 0x89, 0x87, 0x10, 0x04, 0x00, 0x00, 0xB8, 0x80, 0x00, 0x00, 0x00};
    static_assert(VID_NDIR == 0x64, "the record's nDir");
    if (!patch::check(DIR_STEP, expected, sizeof expected)) {
        patch::log("skipped the directions guard @ %08X: unexpected bytes", static_cast<unsigned>(DIR_STEP));
        return;
    }
    const uint8_t store_can_move[] = {0x89, 0x87, 0x10, 0x04, 0x00, 0x00};   // mov [edi+410h],eax
    patch::write_call(DIR_STEP, store_can_move, sizeof store_can_move, reinterpret_cast<void*>(&read_directions), sizeof expected);
    patch::log("directions guard installed @ %08X (an object type of nDir below 1 is read as one direction)",
               static_cast<unsigned>(DIR_STEP));
}

void install_weapon_index() {
    const uint8_t load[] = {0x3B, 0xC2, 0x7D, 0x0E};     // cmp eax,edx; jge +0e
    const uint8_t reload[] = {0x3B, 0xC2, 0x7D, 0x14};   // cmp eax,edx; jge +14
    if (!patch::check(WEAPON_TEST_LOAD, load, sizeof load) || !patch::check(WEAPON_TEST_RELOAD, reload, sizeof reload)) {
        patch::log("skipped the weapon index guard @ %08X: unexpected bytes", static_cast<unsigned>(WEAPON_TEST_LOAD));
        return;
    }
    const uint8_t jae = 0x73;
    patch::write(WEAPON_TEST_LOAD + 2, &jae, 1);
    patch::write(WEAPON_TEST_RELOAD + 2, &jae, 1);
}

}  // namespace

void install_vid_record() {
    install_directions();
    install_weapon_index();
}
