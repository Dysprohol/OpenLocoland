// An object's animation held on one frame - a mill that does not turn, a pump that stands still, a
// broken machine (GitHub issue #21, idea 4; DEVELOPERS.md "Three ways to animate", "Frozen animations").
//
// The engine has no way to hold one object's frame. Object_Update (0x446700) moves every object's frame
// on every frameSpeed tick of its VID and wraps it within firstFrame..lastFrame, which only
// Object_SetAnimation and Object_SetDirection set, from the VID's tables of each animation; the
// primitives' update (Primitive_Update, a jump to Object_AdvanceFrame 0x44b4b0) does the same. A script
// holds an animation (Action with ANI_...), not a frame, and SetVidData(nvid, VID_FRAME_SPEED) slows
// every object of the VID alike. A map's own VID with a one-frame STAND would hold it without our code,
// but the object would then be another VID for the scripts ("F<nvid>_DESTROY", the counts of a VID) and
// for the editor.
//
// So the hold is a command of the object's own stack, saved with the map as the red semaphore's
// 10,0,0,0 is: {ACT_HOLD_FRAME 170, the frame within the animation, the animation, MAGIC}. An act the
// engine does not have - it never runs it: the command stays at the bottom of the stack, so Level_Save
// writes it (ACT_SAVE) and a map loaded again has it. While an object has it and shows that animation:
//  - Object_Update (hooked at its entry) puts the frame, firstFrame and lastFrame on the held frame of
//    the object's direction and runs with the object's createTime set to the game's time, the engine's
//    own "nothing more this tick" (an object's first tick): its movement and the children it puts out
//    on a timer (generators: the 0x80 children) go on, what comes with the animation's frames - the
//    next frame, the children, script and sound of the animation's first frame, the commands - does
//    not. Only for a VID that does not move (Vid.canMove 0), whose Move does nothing.
//  - Object_AdvanceFrame (the primitives) leaves the frame where it is held.
// Any other animation runs as before: an object shot to pieces plays its death (ANI_DEATH) and goes,
// as one that is not held does. Without LocoFix the engine takes the command at the end of the
// animation's first cycle, as any command of a stack, logs it as an act it does not have
// (Object_Action) and the object moves as before.
#include "frozen.h"
#include "patch.h"

#include <algorithm>
#include <map>

namespace {

constexpr uintptr_t OBJECT_UPDATE = 0x446700;
constexpr uintptr_t OBJECT_ADVANCE_FRAME = 0x44b4b0;
constexpr uintptr_t COMMAND_PUSH_BOTTOM = 0x438790;   // CommandList_PushBottom
constexpr uintptr_t G_GAME_TIME = 0x4a9d64;
constexpr uintptr_t G_WORLD = 0x4a9d38;

// GameObject, Vid, World (re/types.txt)
constexpr size_t O_FIRST = 0x08, O_FRAME = 0x0c, O_LAST = 0x10, O_UPDATE_TIME = 0x14, O_CREATE_TIME = 0x18, O_VID = 0x1c;
constexpr size_t O_ANIMATION = 0x48, O_DIRECTION = 0x4c, O_COMMANDS = 0x58;
constexpr size_t LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
constexpr size_t V_ND_DIR = 0x64, V_FRAME_COUNT = 0x2a4, V_ANIM_FIRST = 0x2ac, V_ANIM_COUNT = 0x2f0, V_DIR_HALF_STEP = 0x340;
constexpr size_t V_CAN_MOVE = 0x410;
constexpr size_t W_LAYERS = 0x4c, W_LIST_SIZE = 0x10;
constexpr int LAYERS = 16, ANIMATIONS = 17, ANI_DEATH = 15;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

using Update_t = int(__fastcall*)(uint8_t* o, void* edx);
using Advance_t = void(__fastcall*)(uint8_t* o, void* edx);
using PushBottom_t = void(__fastcall*)(void* list, void* edx, int act, int v1, int v2, int v3);
Update_t g_update = nullptr;
Advance_t g_advance = nullptr;

uint32_t game_time() { return *reinterpret_cast<uint32_t*>(G_GAME_TIME); }

// The hold command of the object's stack: its index, else -1.
int hold_index(uint8_t* o) {
    const int count = at<int>(o + O_COMMANDS, LIST_COUNT);
    const int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
    if (count <= 0 || !items) return -1;
    for (int i = 0; i < count; ++i)
        if (items[4 * i] == frozen::ACT_HOLD_FRAME && items[4 * i + 3] == frozen::MAGIC) return i;
    return -1;
}

// The first frame of `animation` in the object's direction, as Object_SetAnimation and Object_SetDirection
// count it (a decoration has no vertical speed, the case where they take the direction of its movement).
int first_frame(uint8_t* o, int animation) {
    uint8_t* v = at<uint8_t*>(o, O_VID);
    const int dir = at<int>(o, O_DIRECTION), n = at<int>(v, V_ND_DIR), half = at<int>(v, V_DIR_HALF_STEP);
    return at<int>(v, V_ANIM_FIRST + 4 * animation) + (((half + dir) & 0xff) * n >> 8) * at<int>(v, V_ANIM_COUNT + 4 * animation);
}

// Frames of `animation` in one direction, 0 when its frames would not all be in the picture.
int frames_of(uint8_t* o, int animation) {
    uint8_t* v = at<uint8_t*>(o, O_VID);
    if (!v || animation < 0 || animation >= ANIMATIONS) return 0;
    const int count = at<int>(v, V_ANIM_COUNT + 4 * animation), first = first_frame(o, animation);
    return count > 0 && first >= 0 && first + count <= at<short>(v, V_FRAME_COUNT) ? count : 0;
}

// The held frame put in place: the frame and the animation's range on it. False when it cannot be shown.
bool show(uint8_t* o, int frame, int animation) {
    const int count = frames_of(o, animation);
    if (!count) return false;
    const int f = first_frame(o, animation) + (std::max)(0, (std::min)(count - 1, frame));
    at<int>(o, O_FIRST) = f;
    at<int>(o, O_FRAME) = f;
    at<int>(o, O_LAST) = f;
    return true;
}

// Whether the object is held now: the command, its animation shown, a VID that does not move.
bool held_now(uint8_t* o, int& frame, int& animation) {
    const int i = hold_index(o);
    if (i < 0) return false;
    const int* c = at<int*>(o + O_COMMANDS, LIST_ITEMS) + 4 * i;
    frame = c[1];
    animation = c[2];
    uint8_t* v = at<uint8_t*>(o, O_VID);
    return v && animation == at<int>(o, O_ANIMATION) && animation < ANI_DEATH && !at<int>(v, V_CAN_MOVE);
}

// Each object with the command after a level is loaded, in LocoFix.log: held or why not, at its first tick
// and whenever that changes (64 lines a level at most).
std::map<uint8_t*, bool> g_told;
int g_told_lines = 0;
void tell(uint8_t* o, bool now) {
    const auto known = g_told.find(o);
    if (known != g_told.end() && known->second == now) return;
    g_told[o] = now;
    if (++g_told_lines > 64) return;
    const int i = hold_index(o);
    uint8_t* v = at<uint8_t*>(o, O_VID);
    patch::log("frozen: VID %d at %.0f,%.0f %s - animation %d, the command's %d, frame %d (%d-%d), canMove %d", v ? at<int>(v, 4) : -1,
               at<float>(o, 0x30), at<float>(o, 0x34), now ? "held" : "NOT held", at<int>(o, O_ANIMATION),
               i >= 0 ? at<int*>(o + O_COMMANDS, LIST_ITEMS)[4 * i + 2] : -1, at<int>(o, O_FRAME), at<int>(o, O_FIRST), at<int>(o, O_LAST),
               v ? at<int>(v, V_CAN_MOVE) : -1);
}

int __fastcall Update_held(uint8_t* o, void* edx) {
    int frame, animation;
    const bool held = held_now(o, frame, animation) && show(o, frame, animation);
    if (hold_index(o) >= 0 || (!g_told.empty() && g_told.count(o))) tell(o, held);
    if (!held) return g_update(o, edx);
    const uint32_t now = game_time(), created = at<uint32_t>(o, O_CREATE_TIME);
    at<uint32_t>(o, O_CREATE_TIME) = now;   // the engine's own: nothing of the frames this tick
    const int result = g_update(o, edx);
    at<uint32_t>(o, O_CREATE_TIME) = created;
    at<uint32_t>(o, O_UPDATE_TIME) = now;
    return result;
}

void __fastcall AdvanceFrame_held(uint8_t* o, void* edx) {
    int frame, animation;
    if (held_now(o, frame, animation) && show(o, frame, animation)) {
        at<uint32_t>(o, O_UPDATE_TIME) = game_time();
        return;
    }
    g_advance(o, edx);
}

}  // namespace

namespace frozen {

int frames(uint8_t* o) { return o ? frames_of(o, at<int>(o, O_ANIMATION)) : 0; }

int shown(uint8_t* o) {
    const int count = frames(o);
    if (!count) return 0;
    return (std::max)(0, (std::min)(count - 1, at<int>(o, O_FRAME) - first_frame(o, at<int>(o, O_ANIMATION))));
}

int held(uint8_t* o) {
    const int i = o ? hold_index(o) : -1;
    return i < 0 ? -1 : at<int*>(o + O_COMMANDS, LIST_ITEMS)[4 * i + 1];
}

void hold(uint8_t* o, int frame) {
    if (!o) return;
    const int animation = at<int>(o, O_ANIMATION);
    const int count = frames_of(o, animation);
    // the command out of the stack (it holds no reference: no release), then in again at the bottom
    for (int i = hold_index(o); i >= 0; i = hold_index(o)) {
        int& n = at<int>(o + O_COMMANDS, LIST_COUNT);
        int* items = at<int*>(o + O_COMMANDS, LIST_ITEMS);
        std::copy(items + 4 * (i + 1), items + 4 * n, items + 4 * i);
        --n;
    }
    if (frame >= 0 && count > 0) {
        frame = (std::min)(frame, count - 1);
        reinterpret_cast<PushBottom_t>(COMMAND_PUSH_BOTTOM)(o + O_COMMANDS, nullptr, ACT_HOLD_FRAME, frame, animation, MAGIC);
        show(o, frame, animation);
    } else if (count > 0) {   // let go: the animation's range again, the frame shown kept
        const int first = first_frame(o, animation), now = at<int>(o, O_FRAME);
        at<int>(o, O_FIRST) = first;
        at<int>(o, O_LAST) = first + count - 1;
        at<int>(o, O_FRAME) = (std::max)(first, (std::min)(first + count - 1, now));
    }
}

void refresh(uint8_t* o) {
    const int i = o ? hold_index(o) : -1;
    if (i < 0) return;
    const int* c = at<int*>(o + O_COMMANDS, LIST_ITEMS) + 4 * i;
    if (c[2] == at<int>(o, O_ANIMATION)) show(o, c[1], c[2]);
}

}  // namespace frozen

void frozen_level_loaded(void* w) {
    if (!w || !g_update) return;
    g_told.clear();
    g_told_lines = 0;
    int count = 0;
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = static_cast<uint8_t*>(w) + W_LAYERS + layer * W_LIST_SIZE;
        const int n = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        for (int i = 0; i < n && items; ++i) {
            int frame, animation;
            if (items[i] && held_now(items[i], frame, animation) && show(items[i], frame, animation)) ++count;
        }
    }
    if (count) patch::log("frozen: %d objects of the map held on a frame of their animation", count);
}

void install_frozen() {
    // sub esp,18h / push ebx / push ebp / push esi / mov esi,ecx
    const uint8_t update[] = {0x83, 0xEC, 0x18, 0x53, 0x55, 0x56, 0x8B, 0xF1};
    g_update = reinterpret_cast<Update_t>(patch::hook(OBJECT_UPDATE, update, sizeof update, reinterpret_cast<void*>(&Update_held),
                                                      "Object_Update (frozen animations)"));
    // mov eax,[ecx+1Ch] / xor edx,edx
    const uint8_t advance[] = {0x8B, 0x41, 0x1C, 0x33, 0xD2};
    g_advance = reinterpret_cast<Advance_t>(patch::hook(OBJECT_ADVANCE_FRAME, advance, sizeof advance,
                                                        reinterpret_cast<void*>(&AdvanceFrame_held), "Object_AdvanceFrame (frozen animations)"));
    if (!g_update || !g_advance) patch::log("frozen: the hooks are not in - held animations play as before");
}
