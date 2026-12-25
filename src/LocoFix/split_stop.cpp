// A moving train split in two: the part behind no longer drives into the part it was uncoupled from (BUGS.md F76).
//
// BreakTrain (script function 239: no script of the game calls it - trainstact.lgc's one call is commented out) and
// Train_Detach (the player's second button, without Shift, on a car of the flagman's train - Player_HandleMouse; a
// network match's C_DETACH) split the chain, then brake the part behind - the one whose first car
// was coupled to the other part, so its front faces that part - with Train_Stop, and let the part in front keep its
// route (Train_StartRoute). Train_Stop brakes but keeps the train's command. Trains move toward their first car's front,
// so the part behind moves on into the other part: in the first frame it touches it (Train_HandleContact,
// Train_Collide), its own step is cut to 0, and standing with its MOVE order still set, Train_Update starts it again
// (Object_StartMoving) on the old route - which lies through the cars it has just left. From then on it pushes into them
// every frame, held there, until they have stopped or it gets an order the other way; an order the other way given while
// it moves with them has to brake it first (Engine_Accelerate's -(speed * 1000 + 10) / 2), so it stayed at the cars until
// they stood (seen: about 3 s at 0.074 px/ms on a straight). In a curve the two parts came to overlap (33 px between
// the cars' middles, 48 when coupled) and the locomotive touched the cars whichever way it moved: held for good, an order
// back given half a second after the split never freed it. Only an order in the very frame of the split (a script's)
// went clear. The original game does it the same way (tested on v0.2.14, which does not touch this code either).
//
// Now the call of Train_Stop on the part behind, in both functions, stops that part without its order when it can drive
// (it has a car with power) and was moving: Engine_SetTrainCommand(0x1e) - the stop that leaves the turrets' targets as
// they are - which brakes it with Train_Stop as before and leaves no move order to start it again. It stands after the
// first touch and goes wherever it is ordered next, at once. A part behind without power (cars cut off from the
// locomotive in front) and a train split while standing (the original turns that part round and pushes it apart) are
// left as they were. The part in front keeps its order as before. Game state only: the same on both machines of a match.
#include "patch.h"

#include <cstdint>

void split_apart_remember(void* front, void* behind);   // split_apart.cpp: the two parts of this split

namespace {

constexpr uintptr_t TRAIN_STOP = 0x4085a0;
constexpr uintptr_t ENGINE_GET_FIRST = 0x409570;
constexpr uintptr_t TRAIN_IS_UNPOWERED = 0x408970;
constexpr uintptr_t ENGINE_SET_TRAIN_COMMAND = 0x4078f0;
// mov ecx,<part behind> / call Train_Stop (one constant a line: the hook-overlap listing reads them)
constexpr uintptr_t BREAK_TRAIN_STOP = 0x409093;
constexpr uintptr_t DETACH_STOP = 0x4091e0;
constexpr size_t O_SPEED = 0x20, O_FLAGS = 0x28;
constexpr int COM_STOP_KEEP_TURRETS = 0x1e;

using Method0 = void*(__thiscall*)(void*);
using SetCommand = void(__thiscall*)(void*, int, void*, void*, void*);

void stop_part_behind(void* car) {
    void* first = reinterpret_cast<Method0>(ENGINE_GET_FIRST)(car);
    const auto* p = static_cast<const uint8_t*>(first);
    const bool moving = *reinterpret_cast<const float*>(p + O_SPEED) != 0.0f;
    const bool ordered = (*reinterpret_cast<const uint32_t*>(p + O_FLAGS) & 0x7c) != 0;
    const bool powered = !reinterpret_cast<int(__thiscall*)(void*)>(TRAIN_IS_UNPOWERED)(first);
    const bool drop = moving && ordered && powered;
    if (drop)
        reinterpret_cast<SetCommand>(ENGINE_SET_TRAIN_COMMAND)(first, COM_STOP_KEEP_TURRETS, nullptr, nullptr, nullptr);
    else
        reinterpret_cast<Method0>(TRAIN_STOP)(car);
    // a split is rare (a player's click, a script's BreakTrain): one line each, so a played comparison shows whether any happened
    patch::log("split stop: the part behind (VID %d) %s", *reinterpret_cast<const int*>(*reinterpret_cast<const uint8_t* const*>(p + 0x1c) + 4),
               drop ? "stopped without its order" : moving ? (powered ? "braked (it had no order)" : "braked (no locomotive)") : "standing: as before");
}

void __cdecl split_stop(void* car, void* front) {
    stop_part_behind(car);
    split_apart_remember(front, car);
}

// the part behind comes in ecx (mov ecx,edi / mov ecx,ebp before the call), the old first car - in the part in front -
// in ebx (both functions compare it with the last just before: cmp edi,ebx / cmp ebp,ebx)
__declspec(naked) void split_stop_stub() {
    __asm {
        push ebx
        push ecx
        call split_stop
        add esp, 8
        ret
    }
}

}  // namespace

void install_split_stop() {
    // BreakTrain: mov ecx,edi / call Train_Stop; Train_Detach: mov ecx,ebp / call Train_Stop
    const uint8_t break_train[] = {0x8B, 0xCF, 0xE8};
    const uint8_t detach[] = {0x8B, 0xCD, 0xE8};
    const auto call_to = [](uintptr_t at) { return at + 2 + 5 + *reinterpret_cast<const int32_t*>(at + 3); };
    const bool ok_break = patch::check(BREAK_TRAIN_STOP, break_train, sizeof break_train) && call_to(BREAK_TRAIN_STOP) == TRAIN_STOP;
    const bool ok_detach = patch::check(DETACH_STOP, detach, sizeof detach) && call_to(DETACH_STOP) == TRAIN_STOP;
    if (!ok_break || !ok_detach) {
        patch::log("skipped split stop: unexpected bytes in BreakTrain or Train_Detach");
        return;
    }
    patch::write_call(BREAK_TRAIN_STOP + 2, nullptr, 0, reinterpret_cast<void*>(&split_stop_stub), 5);
    patch::write_call(DETACH_STOP + 2, nullptr, 0, reinterpret_cast<void*>(&split_stop_stub), 5);
}
