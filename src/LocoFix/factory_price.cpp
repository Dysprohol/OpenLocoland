// A mod's own price of a unit in a factory, apart from its build time (docs/dev/mods.md "In a factory").
//
// The engine has one number for both: Vid_GetBuildTimeSec (0x44e440: the weapon's buildTime / 1000, of the link when the
// link has a weapon, else of the type) is the time a factory takes and the money it costs. A type a mod gives `price`
// (objects.tsv or its JSON; mods.cpp mods_price: the merge's value kept beside the record) costs that instead. Only the
// calls that ask for money are pointed here; those that ask for time - Depo_AddToQueue's and Depo_ReplaceInQueue's time
// left, Depo_StartNext, Depo_GetProgress255, a train's sum of build times - stay the engine's:
//
//   404d4e  Depo_RemoveFromQueue    the refund
//   404e23  Depo_AddToQueue         is there the money
//   404e62  Depo_AddToQueue         the money taken
//   405024  Depo_ReplaceInQueue     the old entry's refund
//   405068  Depo_ReplaceInQueue     the new entry's money
//   42f19a  StateBar_DrawUnitIcon   the number under the icon
//   430c02, 430c0b, 430c51  Player_CanAfford
//
// A type without `price` costs what it did, its build time as the level has it now. The answer comes from the merge
// alone, the same on both machines of a match (mods\.merged\prices.tsv is compared with the other merged files: mods.cpp).
// All nine calls are patched or none: a price taken but not given back would be worse than none.
#include "patch.h"

#include <cstdint>
#include <cstring>

int mods_price(int nvid);   // mods.cpp: -1 none

namespace {

constexpr uintptr_t VID_GET_BUILD_TIME_SEC = 0x44e440;
constexpr uintptr_t MONEY_CALLS[] = {0x404d4e, 0x404e23, 0x404e62, 0x405024, 0x405068, 0x42f19a, 0x430c02, 0x430c0b, 0x430c51};
constexpr size_t V_NVID = 0x04;

using BuildTime_t = int(__fastcall*)(void* vid, void* edx);
bool g_installed = false;

// In place of Vid_GetBuildTimeSec (__thiscall int(Vid*)) where the engine asks for money.
int __fastcall price_sec(void* vid, void*) {
    int nvid;
    std::memcpy(&nvid, static_cast<const uint8_t*>(vid) + V_NVID, sizeof nvid);
    const int own = mods_price(nvid);
    return own >= 0 ? own : reinterpret_cast<BuildTime_t>(VID_GET_BUILD_TIME_SEC)(vid, nullptr);
}

}  // namespace

// What a unit costs in a factory, for our own panels and checks (depot_rows.cpp, mp.cpp): the engine's answer above.
int vid_price(void* vid) {
    if (!vid) return 0;
    return g_installed ? price_sec(vid, nullptr) : reinterpret_cast<BuildTime_t>(VID_GET_BUILD_TIME_SEC)(vid, nullptr);
}

void install_factory_price() {
    for (const uintptr_t at : MONEY_CALLS) {
        uint8_t expected[5] = {0xe8};
        const int32_t rel = static_cast<int32_t>(VID_GET_BUILD_TIME_SEC - (at + 5));
        std::memcpy(expected + 1, &rel, sizeof rel);
        if (!patch::check(at, expected, sizeof expected)) {
            patch::log("skipped the mods' prices: unexpected bytes @ %08X", static_cast<unsigned>(at));
            return;
        }
    }
    for (const uintptr_t at : MONEY_CALLS) patch::write_call(at, nullptr, 0, reinterpret_cast<void*>(&price_sec), 5);
    g_installed = true;
    patch::log("the mods' own prices installed (%zu calls)", sizeof MONEY_CALLS / sizeof *MONEY_CALLS);
}
