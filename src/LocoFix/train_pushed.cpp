// TrainPushed(int unit), script function 73 (changes.md 550): 1 when the unit is a train car and a car of its train
// is pushed along a push line (a factory's exit, a repair point's line, a level's entry), else 0 - also for a value
// that is no object, a null or removed one, or an object that is no car. trainstact.lgc's AI splits two of its trains
// that coupled on touch only off a push line: on one, the engine couples two trains of an army again at their next
// touch (`Engine_CanCoupleWith` 0x40ab30 asks either car's `pushed`, which `Train_Update` sets on every car of a train
// on a push line, 0x40b6e5, and clears off it).
//
// 73 was the original's FindNearestSpriteScr, declared in export.lgc only as a comment and never implemented.
// Only the world is read, so both machines of a match would get the same answer (the AI does not run in a match).
#include "patch.h"
#include "script_value.h"

#include <cstdint>

namespace {

constexpr int EXTERN_TRAIN_PUSHED = 73;   // extern TrainPushed(int unit) 73; (trainstact.lgc.patch)
constexpr int W_SCRIPT = 0x14c, W_SCRIPT_COUNT = 0x150, W_SCRIPT_VALUES = 0x158;   // World (re/types.txt)
constexpr int O_VID = 0x1c, O_FLAGS = 0x28;                                       // GameObject
constexpr int V_CLASS = 0x10;                                                      // Vid
constexpr int E_PREV_CAR = 0xa4, E_NEXT_CAR = 0xa8, E_PUSHED = 0xc4;               // Engine
constexpr int B_ENGINE = 21;
constexpr uint32_t OBJ_REMOVED = 0x100;
constexpr uint8_t VALUE_OBJECT = 0x10;
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;   // void __thiscall Script_PushInt(Script*, int)
using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);

template <typename T> T at(const uint8_t* p, int offset) { return *reinterpret_cast<const T*>(p + offset); }

bool is_car(const uint8_t* o) {
    if (!o || (at<uint32_t>(o, O_FLAGS) & OBJ_REMOVED)) return false;
    const uint8_t* vid = at<uint8_t*>(o, O_VID);
    return vid && at<int>(vid, V_CLASS) == B_ENGINE;
}

int train_pushed(uint8_t* car) {
    if (!is_car(car)) return 0;
    for (int n = 0; n < 256 && at<uint8_t*>(car, E_PREV_CAR); n++) car = at<uint8_t*>(car, E_PREV_CAR);
    for (int n = 0; n < 256 && car; n++, car = at<uint8_t*>(car, E_NEXT_CAR))
        if (at<int>(car, E_PUSHED)) return 1;
    return 0;
}

}  // namespace

bool train_pushed_extern(uint8_t* w, int function) {
    if (function != EXTERN_TRAIN_PUSHED) return false;
    int32_t& count = *reinterpret_cast<int32_t*>(w + W_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(w + W_SCRIPT_VALUES);
    uint8_t* unit = nullptr;
    if (count > 0) {
        const sv::Value& top = values[--count];
        if (top.flags & VALUE_OBJECT) unit = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(top.value)));
    }
    reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(w + W_SCRIPT, nullptr, train_pushed(unit));
    return true;
}
