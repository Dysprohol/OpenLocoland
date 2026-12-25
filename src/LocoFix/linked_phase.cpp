// A mod's part that animates in step with the type it is linked on (docs/dev/mods.md "A part in step with its
// parent", engine.md "Linked parts and their frames"; asked by a modder on Discord, 2026-12-09: a buoy's lamp and the
// pool of light under it, each pair in step with itself, the buoys out of step with each other).
//
// What the engine does. Object_Construct (0x4457e0) gives every object a random start: its first updateTime is the game's
// time less rand() % (frameSpeed + 1), and an object that starts in STAND with more than one frame starts on frame
// rand() % its frames - both left out for a VID with flag 0x1000000 (P_OnePhase), which starts on the first frame.
// Then, still in the parent's constructor, Object_CreateLinked (0x44aaf0) makes the VID's link: an object of its own,
// constructed with no parent, so it draws its own random start, and the two are out of step by a random number of frames.
// From then on both advance by the same clock - Object_Update moves an object's frame one on whenever the game's time
// passes a multiple of its VID's frameSpeed (not by its own updateTime), so two objects whose pictures change frame
// equally often stay as far apart as they started; a Primitive (class 6, Object_AdvanceFrame) counts frameSpeed from its
// own updateTime instead. Turning keeps the frame within the animation (Object_SetDirection), and a new animation of the
// parent is passed on to a part with no weapon (Object_SetAnimation), both started on their first frame.
//
// So a part of a type a mod gives syncWithParent (mods.cpp mods_in_step: the merge's value kept beside the record) takes
// its parent's phase right after Object_CreateLinked made it: the frame as far into its animation as the parent's is
// (modulo the part's own frame count: both have counted the same ticks), and the parent's updateTime. The part's rand()
// calls were made as before and their results are simply replaced, so the random sequence - and with it every other
// object of a map - is the same as without the option; only the part's frame and updateTime change. Nothing is read from
// the drawing, the frame rate or the real clock: the start comes from the parent's state alone, as a lockstep game needs.
// Every parent keeps its own random start, so the pairs stay out of step with each other. A map saved and loaded again,
// "Run the level" and a part rebuilt by the repair point (Object_Action 86) all go through the same Object_CreateLinked.
#include "car_guns.h"
#include "patch.h"

#include <cstdint>
#include <set>
#include <string>
#include <utility>

bool mods_in_step(int nvid);   // mods.cpp

namespace {

constexpr uintptr_t OBJECT_CREATE_LINKED = 0x44aaf0;

// GameObject, Vid (re/types.txt)
constexpr size_t O_FIRST = 0x08, O_FRAME = 0x0c, O_LAST = 0x10, O_UPDATE_TIME = 0x14, O_VID = 0x1c, O_LINK = 0x40;
constexpr size_t O_ANIMATION = 0x48;
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10, V_LINK = 0x5c, V_FRAME_SPEED = 0x2a2;
constexpr int CLASS_PRIMITIVE = 6;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

using CreateLinked_t = void(__fastcall*)(uint8_t* o, void* edx);
CreateLinked_t g_create_linked = nullptr;

// One line a pair of types in LocoFix.log, the first time a part of it takes its parent's phase: whether the two stay in
// step for good (64 lines at most).
std::set<std::pair<int, int>> g_told;

void tell(uint8_t* parent, uint8_t* part, int offset) {
    uint8_t* pv = at<uint8_t*>(parent, O_VID);
    uint8_t* v = at<uint8_t*>(part, O_VID);
    const std::pair<int, int> key(at<int>(pv, V_NVID), at<int>(v, V_NVID));
    if (g_told.count(key) || g_told.size() >= 64) return;
    g_told.insert(key);
    const int speed = at<uint16_t>(pv, V_FRAME_SPEED), part_speed = at<uint16_t>(v, V_FRAME_SPEED);
    const bool primitive = at<int>(pv, V_CLASS) == CLASS_PRIMITIVE, part_primitive = at<int>(v, V_CLASS) == CLASS_PRIMITIVE;
    const int frames = at<int>(parent, O_LAST) - at<int>(parent, O_FIRST) + 1;
    const int part_frames = at<int>(part, O_LAST) - at<int>(part, O_FIRST) + 1;
    std::string why = "in step for good";
    if (speed != part_speed)
        why = "they start together but drift apart: their pictures change frame every " + std::to_string(speed) + " and " +
              std::to_string(part_speed) + " ms";
    else if (primitive != part_primitive)
        why = "they start together but drift apart: one is a Primitive (class 6), which counts its own time";
    else if (frames != part_frames)
        why = "in step for good, each looping its own animation (frames " + std::to_string(frames) + " and " +
              std::to_string(part_frames) + ")";
    patch::log("linked phase: VID %d on VID %d takes its frame (%d into animation %d) - %s", key.second, key.first, offset,
               at<int>(parent, O_ANIMATION), why.c_str());
}

void phase(uint8_t* o, uint8_t* before) {
    uint8_t* part = at<uint8_t*>(o, O_LINK);
    uint8_t* v = at<uint8_t*>(o, O_VID);
    if (!part || part == before || !v || at<uint8_t*>(part, O_VID) != at<uint8_t*>(v, V_LINK)) return;   // none made now
    uint8_t* part_vid = at<uint8_t*>(part, O_VID);
    if (!part_vid || !mods_in_step(at<int>(part_vid, V_NVID))) return;
    const int first = at<int>(part, O_FIRST), count = at<int>(part, O_LAST) - first + 1;
    const int offset = at<int>(o, O_FRAME) - at<int>(o, O_FIRST);
    if (count <= 0 || offset < 0) return;
    at<int>(part, O_FRAME) = first + offset % count;
    at<uint32_t>(part, O_UPDATE_TIME) = at<uint32_t>(o, O_UPDATE_TIME);
    tell(o, part, offset);
}

void __fastcall CreateLinked_phase(uint8_t* o, void* edx) {
    uint8_t* before = at<uint8_t*>(o, O_LINK);
    g_create_linked(o, edx);
    phase(o, before);
    car_guns_linked(o);   // a mod's car: its extra guns (car_guns.cpp)
}

}  // namespace

void install_linked_phase() {
    // push ecx / push esi / mov esi,ecx / push edi
    const uint8_t prologue[] = {0x51, 0x56, 0x8B, 0xF1, 0x57};
    g_create_linked = reinterpret_cast<CreateLinked_t>(patch::hook(OBJECT_CREATE_LINKED, prologue, sizeof prologue,
                                                                   reinterpret_cast<void*>(&CreateLinked_phase),
                                                                   "Object_CreateLinked (a mod's part in step with its parent)"));
}
