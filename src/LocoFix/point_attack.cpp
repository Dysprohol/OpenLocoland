// A train's shot at a point of the ground (engine.md "Commands"; BUGS.md F75; changes.md 448).
//
// ACT_COOR_ATTACK (act 0x25, x, y) is the player's forced attack on a point (Player_HandleMouse 0x4315c7: Shift and the
// second button on the ground give the flagman Action(0x25, the mouse's map x, its map y)) and a script's Action(car,
// ACT_COOR_ATTACK, x, y). The point is one of the screen's plane - the camera plus the cursor, where a ground point
// x, y at level z is drawn at x, y - z. Engine_Action's case (0x4074da) turns it into a point of the ground: z =
// GetGroundZ(x, y) + 19, a marker of the empty VID at x, y + z - 19, z, and the train's COM_ENGINE_ONEATTACK at the
// marker; Object_Action's case (0x447855: a gun or another unit given the act itself, Action(gun, ACT_COOR_ATTACK,
// x, y)) does the same for the unit's own COM_ONEATTACK (its branch for a VID of kind 8, 80 px up, is left as it is).
// So both read the ground's height at x, y - at the screen point's own y, which on raised ground lies north of the
// ground drawn there by that ground's height - and took that height for the ground under the cursor. On flat ground
// both are one; on a slope the marker went up or down the slope from the spot clicked, and in a pass between two hills
// the height read was the hill's behind it, so the marker stood at that hill's height over the hill in front of it and
// every shell went there (a tester's report, 2026-12-22: "cannot hit between the two hills").
//
// The height is now that of the ground shown at x, y (ground.h shown_at: the point of the column nearest to the viewer
// whose y - z reaches up to y, as the editor's cursor finds it), read from the height grid alone through the engine's
// GetGroundZ - the same on every computer of a match, which sends the order's x and y. The rest of the case is the
// engine's: the 19 px of the marker's lift, its y + z - 19, the order. Where the grid's column has the same height as
// at x, y (flat ground, every original mission's spot without a slope) the height is the one the engine read, so the
// order is the same to the bit. The repair car (VID 85, a mine at the nearest rail point) and the brander (97, ramming
// there) take the rail point nearest to the screen point before this call and are not changed.
//
// Test mode: LOCOFIX_TEST_POINT_OLD=1 keeps the engine's height (a before / after in one build).
#include "ground.h"
#include "patch.h"

#include <windows.h>

#include <cmath>
#include <cstdint>

namespace {

constexpr uintptr_t COOR_ATTACK_GROUND_CALL = 0x4074f5;        // Engine_Action, act 0x25: call GetGroundZ(x, y)
constexpr uintptr_t UNIT_COOR_ATTACK_GROUND_CALL = 0x447864;   // Object_Action, act 0x25 (a gun, a unit): the same
constexpr uintptr_t GET_GROUND_Z = 0x420ec0;
constexpr size_t M_GRID = 0x204, M_GRID_WIDTH = 0x208, M_GRID_HEIGHT = 0x20c;   // the world's height grid (shorts)

template <typename T> T at(const uint8_t* p, size_t offset) { return *reinterpret_cast<const T*>(p + offset); }

using GetGroundZ_t = float(__fastcall*)(void* world, void* edx, float x, float y);

float __fastcall ground_shown(uint8_t* world, void*, float x, float screen_y) {
    const auto ground_z = reinterpret_cast<GetGroundZ_t>(GET_GROUND_Z);
    const short* grid = at<const short*>(world, M_GRID);
    const int w = at<int>(world, M_GRID_WIDTH), h = at<int>(world, M_GRID_HEIGHT);
    const int cx = static_cast<int>(std::floor(x / ground::CELL));
    if (grid && w > 0 && h > 0 && cx >= 0 && cx < w) {
        const int highest = ground::highest_under(screen_y, h, [&](int cy) { return grid[cy * w + cx]; });
        float z;
        if (ground::shown_at(screen_y, highest, [&](float wy) { return ground_z(world, nullptr, x, wy); }, z)) return z;
    }
    return ground_z(world, nullptr, x, screen_y);   // off the grid: the engine's own
}

bool old_way() {
    char value[8] = {};
    return GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1' &&
           GetEnvironmentVariableA("LOCOFIX_TEST_POINT_OLD", value, sizeof value) && value[0] == '1';
}

bool calls_ground_z(uintptr_t at) {
    const auto* call = reinterpret_cast<const uint8_t*>(at);
    return call[0] == 0xE8 && at + 5 + *reinterpret_cast<const int32_t*>(call + 1) == GET_GROUND_Z;
}

}  // namespace

void install_point_attack() {
    if (!calls_ground_z(COOR_ATTACK_GROUND_CALL) || !calls_ground_z(UNIT_COOR_ATTACK_GROUND_CALL)) {
        patch::log("skipped a shot at a point on the ground shown there: unexpected bytes");
        return;
    }
    if (old_way()) {
        patch::log("test: a shot at a point takes the ground's height at the screen's point (the engine's way)");
        return;
    }
    patch::write_call(COOR_ATTACK_GROUND_CALL, nullptr, 0, reinterpret_cast<void*>(&ground_shown), 5);
    patch::write_call(UNIT_COOR_ATTACK_GROUND_CALL, nullptr, 0, reinterpret_cast<void*>(&ground_shown), 5);
    patch::log("a shot at a point: the ground shown there");
}
