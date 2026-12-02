// Camera on a map smaller than the screen.
//
// SetPosition (0x41c680) clamps the camera to [left map edge, right map edge - view
// width] (and the same vertically). When the map is narrower than the view - mission 1
// (1024x768) in widescreen or 2048x1536 maps at 2560x1440 - the range is inverted, the
// second clamp wins and the map ends up at the right and bottom edge of the screen. For
// the duration of this call we widen the map bounds symmetrically to the view size, so
// the camera lands exactly in the middle. Then the bounds go back, so the rest of the
// game (unit movement, clicks) sees the real map.
//
// A level held in editor mode (editor.cpp) gets EDITOR_MARGIN more on every side: the main line
// of a mission goes on past the edges of the map (MAP_RULES.md 4) and the editor's bar covers the
// bottom of the view, so the editor's camera goes that far out - times the editor's interface size
// (editor_edit.cpp): its bar and the rows of a tool above it, up to three (212 px at the normal size), stand that
// many times higher, and the rows take the clicks, so the map's bottom must come out from under them (600 px at
// twice, 900 at three times; 300 at the normal size as before). Under the editor's zoom (zoom.cpp) the bar and the
// rows keep their size on the screen while a map pixel does not, so the margin in map pixels is that times the map
// pixels per window pixel of the interface (zoom_view_room: 2 zoomed out to 1/2, 1/2 zoomed in twice; 1 at the own
// zoom of a map as big as the window). A map smaller than the window is stretched at its own zoom too, its
// interface at the window's pixels (zoom_view.cpp "A small map"), so there the margin is as many map pixels fewer:
// 300 px of the window, 213 of a 1024x768 map on 1920x1080 - counted from the level's own zoom (zoom_ratio, until
// 2026-12-02) it was 1.4 times what the bar takes, and at twice the interface's size a new small map came up in
// the bottom right corner, half under the bar.
#include "patch.h"

bool editor_level_held();     // editor.cpp
int edit_interface_scale();   // editor_edit.cpp: the editor's interface size now
double zoom_view_room();      // zoom_view.cpp: map pixels per window pixel of the interface (1 unzoomed)

namespace {

constexpr uintptr_t SET_POSITION = 0x41c680;
constexpr uintptr_t G_GRAPHICS = 0x4a9a14;
constexpr float EDITOR_MARGIN = 300;

// thiscall: ecx = world object, x, y, mode on the stack; callee cleans up (like fastcall)
using SetPosition_t = void(__fastcall*)(void* world, void* edx, float x, float y, int mode);
SetPosition_t g_original = nullptr;

void __fastcall SetPosition_centered(void* world, void* edx, float x, float y, int mode) {
    auto* bounds = reinterpret_cast<float*>(static_cast<uint8_t*>(world) + 0x34);   // minX, maxX, minY, maxY
    auto* graphics = *reinterpret_cast<uint8_t**>(G_GRAPHICS);
    auto* view = reinterpret_cast<float*>(graphics + 0x220);                        // left, right, top, bottom

    const float saved[4] = {bounds[0], bounds[1], bounds[2], bounds[3]};
    for (int axis = 0; axis < 2; ++axis) {
        float& lo = bounds[axis * 2];
        float& hi = bounds[axis * 2 + 1];
        const float missing = (view[axis * 2 + 1] - view[axis * 2]) - (hi - lo);
        if (missing > 0) {
            lo -= missing / 2;
            hi += missing / 2;
        }
        if (editor_level_held()) {
            const float margin = EDITOR_MARGIN * static_cast<float>(edit_interface_scale()) * static_cast<float>(zoom_view_room());
            lo -= margin;
            hi += margin;
        }
    }
    g_original(world, edx, x, y, mode);
    for (int i = 0; i < 4; ++i) bounds[i] = saved[i];
}

}  // namespace

void install_camera() {
    // sub esp,8 / push esi / push edi / mov edi,[g_graphics]
    const uint8_t prologue[] = {0x83, 0xEC, 0x08, 0x56, 0x57, 0x8B, 0x3D, 0x14, 0x9A, 0x4A, 0x00};
    g_original = reinterpret_cast<SetPosition_t>(
        patch::hook(SET_POSITION, prologue, sizeof prologue, reinterpret_cast<void*>(&SetPosition_centered),
                    "SetPosition"));
}
