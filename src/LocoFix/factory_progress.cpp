// A factory's progress bar divides by the unit's build time (BUGS.md F40).
//
// Depo_GetProgress255 (0x404c00, a factory's method: the entry of its queue) gives the state bar
// (Player_UpdateStateBar) the time left of an entry scaled to 0-255 of its build time:
//
//   timeLeft * 255 / Vid_GetBuildTimeSec(vid) / g_options->depoBuildTimeUnit
//
//   404c81: call Vid_GetBuildTimeSec
//   404c86: mov ecx,eax
//   404c88: mov eax,esi           ; timeLeft * 255
//   404c8a: xor edx,edx
//   404c8c: pop edi
//   404c8d: div ecx               ; / build time in seconds
//   404c8f: mov ecx,[g_options]
//   ...
//   404c99: div dword [ecx+0x24]  ; / depoBuildTimeUnit
//
// A type whose build time is 0 - its weapon's buildTime, or its link's when the link has a weapon:
// the game's plain platform VID 15 and its weapon 3, a mod's car taking that weapon - is queued and
// built by the engine (the timer is 0, so Depo_Action releases it at once, free), but the first
// frame the player's state bar shows the queue the `div ecx` raises EXCEPTION_INT_DIVIDE_BY_ZERO
// and the game dies. None of the game's own factories offers such a type, so the original never
// got there; a map's build list or a mod's car can.
//
// The fix replaces the whole function with the same steps in C++: an entry past the queue (or with
// no VID at all) is 0xff as before; a build time or a time unit of 0 gives 0 - nothing left to wait
// for - instead of the division. Every other answer is the engine's, bit for bit (the same unsigned
// 32-bit arithmetic).
#include "patch.h"

namespace {

constexpr uintptr_t PROGRESS = 0x404c00;           // Depo_GetProgress255
constexpr uintptr_t VID_GET_BUILD_TIME_SEC = 0x44e440;
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr uintptr_t G_EMPTY_VID = 0x5d3a60;
constexpr uintptr_t G_OPTIONS = 0x489918;

constexpr size_t DEPO_TIMER = 0x50;                // base.timer: the entry being built
constexpr size_t DEPO_QUEUE = 0xa4;                // short queue[]: the VIDs
constexpr size_t DEPO_TIME_LEFT = 0x16c;           // int timeLeft[]
constexpr size_t DEPO_BUILDING = 0x48c;            // the entry being built, 1-based (0 none)
constexpr size_t DEPO_QUEUE_COUNT = 0x494;
constexpr size_t WORLD_VID_COUNT = 0x290, WORLD_VIDS = 0x294;
constexpr size_t OPTIONS_BUILD_TIME_UNIT = 0x24;   // depoBuildTimeUnit

using BuildTime_t = int(__fastcall*)(void* vid, void* edx);

template <typename T>
T at(const uint8_t* p, size_t offset) {
    T v;
    std::memcpy(&v, p + offset, sizeof v);
    return v;
}

// __thiscall int Depo_GetProgress255(Depo* this, int index): this in ecx, ret 4.
int __fastcall progress255(const uint8_t* depo, void*, int index) {
    if (index >= at<int>(depo, DEPO_QUEUE_COUNT)) return 0xff;
    const unsigned nvid = at<uint16_t>(depo, DEPO_QUEUE + 2 * static_cast<size_t>(index));
    const uint8_t* world = *reinterpret_cast<uint8_t* const*>(G_WORLD);
    void* vid = nullptr;
    if (static_cast<int>(nvid) < at<int>(world, WORLD_VID_COUNT)) vid = at<void*>(world, WORLD_VIDS + 4 * nvid);
    if (!vid) vid = *reinterpret_cast<void* const*>(G_EMPTY_VID);
    if (!vid) return 0xff;
    const unsigned left = index == at<int>(depo, DEPO_BUILDING) - 1
                              ? at<unsigned>(depo, DEPO_TIMER)
                              : at<unsigned>(depo, DEPO_TIME_LEFT + 4 * static_cast<size_t>(index));
    const unsigned seconds = static_cast<unsigned>(reinterpret_cast<BuildTime_t>(VID_GET_BUILD_TIME_SEC)(vid, nullptr));
    const uint8_t* options = *reinterpret_cast<uint8_t* const*>(G_OPTIONS);
    const unsigned unit = at<unsigned>(options, OPTIONS_BUILD_TIME_UNIT);
    if (seconds == 0 || unit == 0) return 0;   // the engine divided by 0 here
    return static_cast<int>(left * 255u / seconds / unit);
}

}  // namespace

void install_factory_progress() {
    // mov eax,[ecx+494h]  (queueCount)
    static const uint8_t expected[] = {0x8b, 0x81, 0x94, 0x04, 0x00, 0x00};
    if (patch::redirect(PROGRESS, expected, sizeof expected, reinterpret_cast<void*>(&progress255), "Depo_GetProgress255"))
        patch::log("factory progress fix installed @ %08X (a build time of 0 no longer divides by zero)",
                   static_cast<unsigned>(PROGRESS));
}
