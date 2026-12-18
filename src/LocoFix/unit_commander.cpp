// Whose orders a unit takes: see unit_commander.h.
#include "unit_commander.h"

#include "army_roles.h"

namespace {

constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, V_CLASS = 0x10;
constexpr int CLASS_TRAIN = 0x15;
// The class a method is written for is the object's C++ class, not what its VID says (a mod's objects.res may give
// a VID another class): an Engine has the vtable 0x47536c.
constexpr uintptr_t VT_ENGINE = 0x47536c;
constexpr uintptr_t ENGINE_FIND_LOCOMOTIVE = 0x407fa0;   // Engine method -> the train's first car that pulls, or 0
using FindLocomotive_t = void*(__fastcall*)(void* car, void* edx);

template <typename T>
T& at(void* base, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

uint32_t army_of(void* unit) { return (at<uint32_t>(unit, O_FLAGS) >> 10) & (ARMY_COUNT - 1); }

bool is_train(void* unit) {
    void* vid = at<void*>(unit, O_VID);
    return at<uintptr_t>(unit, 0) == VT_ENGINE && vid && at<int>(vid, V_CLASS) == CLASS_TRAIN;
}

}  // namespace

uint32_t unit_commander(void* unit) {
    if (!army_train_by_locomotive() || !is_train(unit)) return army_of(unit);
    void* locomotive = reinterpret_cast<FindLocomotive_t>(ENGINE_FIND_LOCOMOTIVE)(unit, nullptr);
    return army_of(locomotive ? locomotive : unit);
}

extern "C" int __cdecl unit_takes_orders(void* unit, uint32_t army) { return unit && unit_commander(unit) == army ? 1 : 0; }
