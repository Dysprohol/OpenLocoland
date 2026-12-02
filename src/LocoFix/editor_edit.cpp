// Editing the objects of the held level (editor mode, editor.cpp): select, move, turn, change
// the army, delete, undo and redo, and place new objects from a bar at the bottom of the view.
//
// Scripts and object updates are off while the level is held, so all of it is done here, with
// the engine's own pieces:
//  - the input comes through the editor's window procedure (editor.cpp, in front of the game's),
//    the mouse position in logical pixels (screen_scaling.cpp) plus the camera,
//  - after Graphics_DrawScene (0x40f0c0) the overlay is drawn with the engine's drawing calls:
//    the selection circle VID 460 ("Select Unit Circle", outline frame; the filled one marks
//    what a click would delete) under the selected objects, a preview of the object to place
//    (Graphics_DrawVid of the VID itself, the frame of its direction), the bar in the state
//    bar's look - its base (VID 450) and side tiles (VID 938) across the view, the icons in the
//    base's ten slots and in the depot panel's strip (VID 497) above them, the chosen one framed
//    (VID 456); the icons from the state bar's atlas (VID 455: the cross 3, the depot 10, the
//    wrench 2, the cannon 36 - the gun's own iconFrame 29 is an empty cell -, the locomotive 11)
//    and the editor's own (VID 939, made from the game's sprites by patch_data.py), their keys in
//    the depot panel's small font (VID 8) - and a status line in the mouse tips' font (VID 6),
//  - the cursor (Cursor_SetCursor): select 7, move 2 while dragging, delete 14 (export.lgc's
//    CURSOR_DELETE says 15, which is "capture" in the cursor table - BUGS.md),
//  - every change goes through what the engine has for it: Object_MoveTo (ACT_CHANGE_COOR, z
//    from the ground: World_GetGroundZForVid, keeping the object's height above it),
//    Object_SetDirection, ACT_SET_ARMY, ACT_UNDO_REMOVE / ACT_UNDO_INSERT (132/133, made for the
//    authors' MapEdit: the object leaves the layer lists - not drawn, not updated, not saved -
//    and comes back as it was; an engine leaves and takes its rail points and couplings),
//    World CreateObject (slot 8) for a new object and AskPlace (161) to refuse a place that an
//    object with a common moveMask already takes.
// The undo history keeps the state of every object a change touched before and after it
// (position, direction, army, present, semaphore red), so undo applies the "before" states and
// redo the "after" ones. Objects taken away stay allocated (undo needs them); they go with the
// level.
//
// Rules of MAP_RULES.md applied: a new unit gets the behave and the build list (items) of an
// object of the same VID already on the map, a new depot without one the game's 14 depot units
// (5 10 20 25 80 85 45 30 35 82 97 90 75 62); a fort comes with its two guns (VID 115) on its
// wall at the places the missions use for its direction, and they move, turn, change army and
// go with it; a red semaphore is one with the command 10,0,0,0 (ANI_STAND_OPEN, shown here
// with that animation); a depot, workshop or fort far from a track gets a warning. Rails are not
// moved or turned (the Track tool lays them); train cars stand on the track and move, turn round,
// couple and uncouple with their train ("trains", below).
//
// Keys: click selects (the bar picks a tool), drag moves, R / E or the wheel turn, A changes
// the army (0-3), T switches a semaphore red / green, PgUp / PgDn / Home (Shift+wheel) set the
// object's height above the ground, H shows the ground's heights everywhere, Del deletes, Ctrl+Z / Ctrl+Y undo / redo,
// 1-0 pick the entries of the bar, [ and ] the decal to place, Esc or the right button go back
// to selecting; the Delete section entry of the strip deletes a rail's section with a click.
// The Push line tool of the strip (below, "push lines") picks two rail points for a line and
// checks it as SetPushLine does; T switches its flag, R turns it round, Del deletes it and S
// puts its semaphores. The gear of the strip opens File > Mission settings (editor.cpp).
// A factory, repair point, post or money crate snaps to its place on the track ("on the track")
// and a factory or repair point brings its push line and posts; the armies' colours are set as the
// mission script would ("the armies' colours"); outside the map a grid, at its edge a frame.
// Every text shown is looked up in [Editor] of the language pack (editor_text.h); the messages go
// to LocoFix.log in English.
#include "patch.h"
#include "perf.h"
#include "profile.h"
#include "soft_overlay.h"
#include "editor_bridges.h"
#include "editor_ground.h"
#include "editor_mission.h"
#include "editor_text.h"
#include "frozen.h"
#include "ground.h"
#include "rail_net.h"
#include "rail_rules.h"
#include <windowsx.h>
#include <ddraw.h>
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <tuple>
#include <vector>

void window_to_logical(POINT& p);   // screen_scaling.cpp
void window_size(int& w, int& h);
bool zoom_view_split();             // zoom_view.cpp: a zoom's view in effect - the interface drawn in the window
void zoom_view_to_window(float& x, float& y);   // a point of the zoom's view in the window's pixels
void zoom_editor_wheel(int notches);            // zoom.cpp: the wheel over the map, Ctrl+0
void zoom_editor_reset();
void zoom_editor_settle();                      // a glide under way to its step at once
double zoom_relative();
void army_gamma_from_script(uint32_t v, uint32_t& darken, uint32_t& brighten);   // army_colours.cpp
int draw_vid_army(int army);   // army_colours.cpp: the army whose colours Graphics_DrawVid draws in
const char* object_name(int nvid);  // editor_panel.cpp: the palette's names of the objects
bool palette_state(int nvid, int& behave, std::vector<short>& items);   // editor_panel.cpp
int palette_icon(int nvid);                                             // editor_panel.cpp
int palette_first_frame();                                              // editor_panel.cpp
uint8_t* minimap_editor_frame(int& size, int screen_w);   // minimap.cpp: the held editor's minimap
void minimap_editor_rect(float left, float top, int size, const uint8_t* frame, float& l, float& t, float& w, float& h);
void minimap_editor_draw(float l, float t, float w, float h, int size);
void editor_stop_music();                                              // editor.cpp: StopMusic and the name taken away
void panel_open_palette(bool vehicles);   // editor_panel.cpp: All objects, or the vehicles
int panel_palette_army(int which);   // editor_panel.cpp: the palette's army row, -1 the missions'
void panel_set_palette_army(int which, int army);
int palette_army(int nvid);   // editor_panel.cpp: the army the palette gives an object, -1 none
std::vector<int> panel_group_nvids(const char* group);   // editor_panel.cpp: a group's objects (GroupDecals: the decals)
void panel_strip(int which, std::vector<int>& nvids, std::vector<int>& armies, std::string& name,
                 std::vector<std::string>& group_names);   // a palette's chosen group, or every vehicle
void panel_choose_group(int which, const char* group);   // editor_panel.cpp: a palette's chosen group (its key)
void edit_pick_object(int nvid, int army);   // below: the palette's pick
void load_palette();                                                    // editor_panel.cpp
extern "C" void reset_palette_cache();                                  // editor_panel.cpp
bool editor_level_held();           // editor.cpp
std::string map_ground_image(const std::string& map);   // editor_newmap.cpp: the image file of a map's ground
void editor_mission_settings();     // editor.cpp: File > Mission settings...
void mission_panel_next_player();   // editor_mission_panel.cpp: the window opens next on its PLAYER page
int interface_editor_scale();         // interface_scale.cpp: the editor's interface size (below: "the editor's interface size")
uint8_t* interface_vid(int nvid, int s);
void interface_copy_colours(int s);
void interface_cursor_scale(int s);   // interface_texts.cpp
// editor_panel.cpp: the Help and Menu buttons of the bar and their panels
void panel_draw(POINT mouse);
void panel_draw_saved();
const char* panel_tip(POINT mouse);
bool panel_on_help(POINT mouse);   // the bar's Help and Menu buttons under the mouse
bool panel_on_menu(POINT mouse);
const char* arrivals_tip(POINT mouse);   // editor_arrivals.cpp: the row under the mouse
const char* factory_tip(POINT mouse);    // editor_factory.cpp
const char* panel_hint(POINT mouse, float* box, const char** sides);   // editor_panel.cpp: the hint beside a window's control
bool panel_message(HWND window, UINT m, WPARAM w, POINT mouse);
bool panel_open();
int edit_time_step();   // the panels' - + of a time: 10 s, Shift 1 s (below)
void panel_reset();
void panel_open_arrivals();         // editor_panel.cpp: the Arrivals panel (editor_arrivals.cpp)
void panel_open_mission();          // editor_panel.cpp: the Mission settings window (editor_mission_panel.cpp)
bool mission_panel_point(int x, int y, int z, bool second);   // editor_mission_panel.cpp: a start train's point picked
std::string mission_panel_pick_status(int x, int y);           // and the status line while it is picked
void arrivals_reset();
void factory_reset();   // editor_factory.cpp
int arrivals_selected();
void arrivals_select(int i);
void panel_open_factory(void* factory);   // editor_panel.cpp: a factory's panel (editor_factory.cpp)
void edit_commit_arrivals(const UiText& what, const ArrivalsState& before);   // below
void edit_army_colours();   // below: the armies' colours after the player's side changed
bool edit_arrivals_track_gone(ArrivalsState& s);                                 // below
void edit_commit_factories(const UiText& what, const FactoryState& before);

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr uintptr_t G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t G_CURSOR = 0x4a9d44;
constexpr uintptr_t G_OBJECT_MAP = 0x4a9c10;
constexpr uintptr_t DRAW_SCENE = 0x40f0c0;
constexpr uintptr_t DRAW_VID = 0x411a00;
constexpr uintptr_t FILL_RECT = 0x412cd0;
constexpr uintptr_t PRINTF = 0x412e70;
constexpr uintptr_t OBJECT_MOVE_TO = 0x446640;
constexpr uintptr_t OBJECT_SET_DIRECTION = 0x448660;
constexpr uintptr_t OBJECT_SET_ANIMATION = 0x4488c0;
constexpr uintptr_t COMMAND_PUSH = 0x4022b0;
constexpr uintptr_t GROUND_Z_FOR_VID = 0x420f70;
constexpr uintptr_t ASK_PLACE = 0x4174d0;
constexpr uintptr_t CURSOR_SET = 0x4256b0;

// World
constexpr size_t W_CAMERA_X = 0x44, W_CAMERA_Y = 0x48, W_LAYERS = 0x4c, W_VID_COUNT = 0x290, W_VIDS = 0x294;
constexpr size_t W_MAP_WIDTH = 0x28, W_MAP_HEIGHT = 0x2c;   // World.mapWidth, mapHeight (floats)
constexpr size_t W_VTABLE_CREATE = 0x20, W_RESOURCE_PATH = 0x1c, W_LEVEL_FILE = 0x14;
constexpr int LAYERS = 16;
constexpr size_t LIST_SIZE = 0x10, LIST_COUNT = 0x04, LIST_ITEMS = 0x0c;
// Graphics: the view rectangle (logical pixels)
constexpr size_t G_VIEW_LEFT = 0x220, G_VIEW_RIGHT = 0x224, G_VIEW_TOP = 0x228, G_VIEW_BOTTOM = 0x22c;
// GameObject
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_Z = 0x38, O_UPLINK = 0x44;
constexpr size_t O_DIRECTION = 0x4c, O_COMMANDS = 0x58, O_BEHAVE = 0x8c, O_ITEMS_COUNT = 0x94, O_ITEMS = 0x9c;
constexpr size_t LIST_COMMANDS_COUNT = 0x04, LIST_COMMANDS_ITEMS = 0x0c;   // CommandList, Command = 4 ints
constexpr uint32_t REMOVED = 0x100;
// Rail, Engine, RailDot (re/types.txt)
constexpr size_t R_NODE0 = 0x78, R_NODE1 = 0x7c, E_FRONT_DOT = 0xc8, E_REAR_DOT = 0xd8;
constexpr size_t E_FLAGS = 0xa0, E_PREV = 0xa4, E_NEXT = 0xa8;   // Engine: engineFlags, prevCar, nextCar
constexpr size_t POS_DOT = 0x0, POS_DISTANCE = 0x4, POS_LINK = 0xc;   // RailPos
constexpr size_t LINK_DOT = 0x0, LINK_LENGTH = 0x4, LINK_DIRECTION = 0x10;   // RailLink
constexpr uintptr_t ENGINE_UPDATE_POSITION = 0x408c00, ENGINE_LEAVE_DOTS = 0x40a1e0, ENGINE_OCCUPY_DOTS = 0x40a2d0,
                    ENGINE_ATTACH = 0x409270, TRAIN_REVERSE = 0x409930, ENGINE_PUT_ON_RAILS = 0x4095b0;
constexpr size_t DOT_LINK_COUNT = 0x18, DOT_LINKS = 0x1c, DOT_LINK_SIZE = 0x14, DOT_X = 0xe0, DOT_Y = 0xe4, DOT_Z = 0xe8;
constexpr size_t DOT_REF_COUNT = 0x0, DOT_BROKEN = 0x4, DOT_SEMAPHORE = 0x14;
constexpr uintptr_t G_RAIL_MAP = 0x5ced30;   // RailMap: dots at +0x10 (PtrArray: count +4, items +0xc)
constexpr size_t RAIL_MAP_COUNT = 0x14, RAIL_MAP_ITEMS = 0x1c;
constexpr size_t W_GRID = 0x204, W_GRID_WIDTH = 0x208, W_GRID_HEIGHT = 0x20c;
constexpr uintptr_t DOT_RELEASE = 0x432b00, DOT_REMOVE_LINK = 0x433880, SET_GROUND_Z = 0x421170;
constexpr int ACT_CHANGE_DIRECTION = 60;
constexpr int VID_RAIL = 610;
constexpr size_t V_DIR_HALF_STEP = 0x340;
// Vid
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10, V_FLAGS = 0x14, V_SIZE_X = 0x1c, V_SIZE_Y = 0x20, V_SIZE_Z = 0x24, V_MAX_HP = 0x28;
constexpr size_t V_ND_DIR = 0x64, V_ANIM_FRAMES = 0x68, V_MOVE_MASK = 0x18, V_FRAME_COUNT = 0x2a4;
constexpr size_t V_SPRITE_TYPE = 0x0c;   // U_... of export.lgc
constexpr uint32_t U_MENU = 16, U_CANNON = 512, U_SPRITE = 1024;
// VID flag 0x800: drawn in its own colours, without the scene's gamma (pickable, below); the name is older
constexpr uint32_t VID_SCREEN = 0x800, VID_HIDDEN = 0x400;
// classes (B_... of export.lgc)
constexpr int B_UNIT = 2, B_BUILDING = 3, B_AVIA = 4, B_FRAME = 10, B_LINKER = 12, B_TEXT = 19, B_CIV_ROBOT = 20,
              B_ENGINE = 21, B_RAIL = 22, B_DEPO = 24, B_CREATURE = 25, B_BALLOON = 26;
// actions (ACT_... of export.lgc)
constexpr int ACT_ADD_ITEM = 54, ACT_DELETE_ALL_ITEM = 57, ACT_CLEAR_COMMANDS = 0x48, ACT_SET_BEHAVE = 95,
              ACT_SET_ARMY = 97, ACT_UNDO_REMOVE = 132, ACT_UNDO_INSERT = 133;
constexpr int ANI_STAND = 0, ANI_STAND_OPEN = 10;
// cursor types (the cursor table of Cursor_Show)
constexpr int CURSOR_ARROW = 0, CURSOR_MOVE = 2, CURSOR_SELECT = 7, CURSOR_DELETE = 14;
// VIDs
constexpr int VID_GROUND = 1024, VID_DEPOT = 102, VID_WORKSHOP = 104, VID_GUN = 115, VID_SEMAPHORE = 152,
              VID_FORT = 162, VID_LOCOMOTIVE = 5, VID_CIRCLE = 460, VID_ICONS = 455, VID_CRATE = 169,
              VID_MINE = 86, VID_MINE_MARKER = 89;
// the bar: the state bar's base, its side tiles (game/objects.override), the depot panel's strip,
// the frame of the chosen slot, the editor's icons (patch_data.make_editor_icons) and two fonts:
// the small one of the depot panel's keys and the mouse tips' one; the palette's icons (the chosen decal's)
constexpr int VID_BAR = 450, VID_BAR_SIDE = 938, VID_STRIP = 497, VID_SLOT_FRAME = 456, VID_EDITOR_ICONS = 939,
              VID_PALETTE_ICONS = 944, FONT_KEYS = 8, FONT_TIPS = 6;
constexpr short DEPOT_UNITS[] = {5, 10, 20, 25, 80, 85, 45, 30, 35, 82, 97, 90, 75, 62};
// menu ids of editor.cpp's Edit menu
constexpr int ID_UNDO = 40030, ID_REDO = 40031, ID_DELETE = 40032, ID_ROTATE_RIGHT = 40033, ID_ROTATE_LEFT = 40034,
              ID_ARMY = 40035, ID_SEMAPHORE = 40036, ID_CHECK_TRACK = 40037;

using DrawScene_t = void(__fastcall*)(void* g, void* edx, int draw);
using DrawVid_t = void(__fastcall*)(void* g, void* edx, void* vid, int frame, float x, float y, float z);
using FillRect_t = void(__fastcall*)(void* g, void* edx, float l, float t, float r, float b, uint32_t argb);
using Printf_t = void(__cdecl*)(void* g, float x, float y, const char* format, ...);
using MoveTo_t = void(__fastcall*)(void* o, void* edx, float x, float y, float z);
using SetInt_t = void(__fastcall*)(void* o, void* edx, int value);
using Push_t = void(__fastcall*)(void* list, void* edx, int act, int v1, int v2, int v3);
using GroundZ_t = float(__fastcall*)(void* world, void* edx, void* vid, float x, float y);
using AskPlace_t = uint8_t*(__fastcall*)(void* map, void* edx, void* vid, float x, float y, float z);
using Create_t = uint8_t*(__fastcall*)(void* world, void* edx, void* vid, float x, float y, float z, unsigned dir,
                                       void* parent);
using Action_t = int(__fastcall*)(void* o, void* edx, int act, int v1, int v2, int v3);
using DotRelease_t = void(__fastcall*)(void* dot, void* edx);
using DotLink_t = void(__fastcall*)(void* dot, void* edx, void* other);
using SetGroundZ_t = void(__fastcall*)(void* world, void* edx, float x, float y, float z);

DrawScene_t g_draw_scene = nullptr;
bool g_test = false;

template <typename T> T& at(void* base, size_t offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

uint8_t* world() { return *reinterpret_cast<uint8_t**>(G_WORLD); }
void* graphics() { return *reinterpret_cast<void**>(G_GRAPHICS); }
uint8_t* vid_of(uint8_t* o) { return at<uint8_t*>(o, O_VID); }
int nvid_of(uint8_t* o) { return at<int>(vid_of(o), V_NVID); }
int class_of(uint8_t* o) { return at<int>(vid_of(o), V_CLASS); }
int army_of(uint8_t* o) { return (at<uint32_t>(o, O_FLAGS) >> 10) & 3; }
bool removed(uint8_t* o) { return (at<uint32_t>(o, O_FLAGS) & REMOVED) != 0; }

uint8_t* vid_by_number(int nvid) {
    uint8_t* w = world();
    if (!w || nvid < 0 || nvid >= at<int>(w, W_VID_COUNT)) return nullptr;
    return reinterpret_cast<uint8_t**>(w + W_VIDS)[nvid];
}

int act(uint8_t* o, int action, int v1 = 0) {
    return reinterpret_cast<Action_t>(at<void**>(o, 0)[1])(o, nullptr, action, v1, 0, 0);
}

short* grid();   // the ground's heights, below
int grid_width();
int grid_height();

// The ground's height under an object of `vid` at a map point. The engine's GetGroundZ (0x420ec0, which
// World_GetGroundZForVid calls for every class but 7) reads the GRID without bounds, and the editor asks
// for points off the map - the cursor over the black area beyond its edge, the brush's circle and the
// grid's points there -, so the point is brought onto the map first: off it, the height is the edge's.
float ground_z(uint8_t* vid, float x, float y) {
    const int gw = grid() ? grid_width() : 0, gh = grid() ? grid_height() : 0;
    if (gw <= 0 || gh <= 0) return 0;
    const float cx = (std::max)(0.0f, (std::min)(gw * 8 - 1.0f, x)), cy = (std::max)(0.0f, (std::min)(gh * 8 - 1.0f, y));
    static bool logged = false;
    if ((cx != x || cy != y) && !logged) {
        logged = true;
        patch::log("edit: a ground height asked off the map at %.0f,%.0f - taken at its edge, %.0f,%.0f (logged once)", x, y, cx, cy);
    }
    return reinterpret_cast<GroundZ_t>(GROUND_Z_FOR_VID)(world(), nullptr, vid, cx, cy);
}

bool is_unit_class(int c) {
    return c == B_UNIT || c == B_BUILDING || c == B_AVIA || c == B_CIV_ROBOT || c == B_ENGINE || c == B_DEPO ||
           c == B_CREATURE || c == B_BALLOON;
}

// Every object of the level, the ones in the layer lists (not the removed ones).
template <typename F> void for_each_object(F f) {
    uint8_t* w = world();
    for (int layer = 0; layer < LAYERS; ++layer) {
        uint8_t* list = w + W_LAYERS + layer * LIST_SIZE;
        const int count = at<int>(list, LIST_COUNT);
        uint8_t** items = at<uint8_t**>(list, LIST_ITEMS);
        prof::count(prof::ED_ITERATED, count);
        for (int i = 0; i < count; ++i)
            if (items && items[i]) f(items[i]);
    }
}

// ---- directions: an object turned, a semaphore's light with it ----
//
// Object_SetDirection turns an object and puts its linked object at its new place - for a post
// (152) the halo of its lamp (154) - but does not turn that one, so the light spot the halo links
// (155, 50 px in front of it) stayed where it was: after R the post faced one way and its light lay
// on the other side. The halo is turned with its post, which brings its spot along.
constexpr size_t O_LINK = 0x40;
constexpr int VID_POST_HALO = 154;

void set_direction(uint8_t* o, int direction) {
    reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(o, nullptr, direction);
    frozen::refresh(o);   // a held animation shows its frame in the new direction
    uint8_t* halo = at<uint8_t*>(o, O_LINK);
    if (at<int>(vid_of(o), V_NVID) == VID_SEMAPHORE && halo && at<int>(vid_of(halo), V_NVID) == VID_POST_HALO)
        reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(halo, nullptr, direction);
}

// ---- semaphores: red is the command 10,0,0,0 ----

bool red(uint8_t* o) {
    if (nvid_of(o) != VID_SEMAPHORE) return false;
    uint8_t* list = o + O_COMMANDS;
    const int count = at<int>(list, LIST_COMMANDS_COUNT);
    const int* items = at<int*>(list, LIST_COMMANDS_ITEMS);
    for (int i = 0; i < count && items; ++i)
        if (items[4 * i] == ANI_STAND_OPEN) return true;
    return false;
}

void set_red(uint8_t* o, bool on) {
    act(o, ACT_CLEAR_COMMANDS);
    if (on) reinterpret_cast<Push_t>(COMMAND_PUSH)(o + O_COMMANDS, nullptr, ANI_STAND_OPEN, 0, 0, 0);
    reinterpret_cast<SetInt_t>(OBJECT_SET_ANIMATION)(o, nullptr, on ? ANI_STAND_OPEN : ANI_STAND);
}

// ---- the armies' colours ----
//
// The colours of the armies are not in objects.res: the mission script sets them when the level
// starts - SetArmyGamma() of maps\script\setarmygamma.lgc, called by InitDefault - with
// SetVid(nvid, VID_GAMMA + army, value) for the units, the buildings' flags (VID 175, 770-774) and
// the state bar's icons (VID 455, menu_gamma: 0x1FF351 lights them green - the state bar draws its
// icons with the first, Graphics_DrawVid's objects are army 0 - and the other three are the factory
// queue's, the dimmed and the build choice's looks). The editor's bar takes the same for the state
// bar's atlas and its own (VID 939), so its icons are lit as the game shows them. A held level runs no
// script, so every army looked the same; the editor sets the same gammas (SetVidData 18-21: Gamma_FromScriptInt, then the VID's SetGamma, vtable
// slot 7). The buildings' flags are their linked objects (Object_CreateLinked: the fort and the
// mine link VID 175, the factory and the repair point a light that links it), coloured by army.
const char* const ARMY_NAMES[] = {"ours", "enemy", "neutral", "pirates"};   // the script's order
const char* const ARMY_KEYS[] = {"ArmyOurs", "ArmyEnemy", "ArmyNeutral", "ArmyPirates"};
const char* army_name(int army) { return ui_text(ARMY_KEYS[army & 3], ARMY_NAMES[army & 3]); }
// the same as the context panel's choices
const char* const ARMY_CHOICES[] = {"OURS", "ENEMY", "NEUTRAL", "PIRATES"};
const char* const ARMY_CHOICE_KEYS[] = {"CtxOurs", "CtxEnemy", "CtxNeutral", "CtxPirates"};
const uint32_t ARMY_GAMMA[4] = {0, 0xe83917, 0xf40059, 0x2e451f};
const uint32_t FLAG_GAMMA[4] = {0x7e007e, 0x007e7e, 0x00007e, 0x686868};
// setarmygamma.lgc's menu_gamma, the build choice green as the normal look since OpenLocoland (its patch)
const uint32_t MENU_GAMMA[4] = {0x1FF351, 0xF4FA4E, 0x000000, 0x1FF351};

const int ARMY_GAMMA_VIDS[] = {5,  10, 15, 20, 21, 25, 26, 27, 28, 30, 31, 35, 40, 41, 42,  43,  45,  50, 55,
                               56, 60, 62, 63, 70, 71, 75, 76, 80, 81, 82, 83, 84, 85, 90, 91, 97, 110, 112, 115, 116, 117};
const int FLAG_VIDS[] = {175, 770, 771, 772, 773, 774};

struct Gamma {
    uint32_t darken, brighten;
};

// Gamma_FromScriptInt (0x442300), as army_colours.cpp has it (the engine's masks: the byte below's bit 7
// comes in too).
Gamma gamma_from_script(uint32_t v) {
    Gamma g = {0, 0};
    army_gamma_from_script(v, g.darken, g.brighten);
    return g;
}

using VidSetGamma_t = void(__fastcall*)(void* vid, void* edx, Gamma* gamma, unsigned army);

void set_vid_gamma(int nvid, int army, uint32_t value) {
    uint8_t* v = vid_by_number(nvid);
    if (!v) return;
    Gamma g = gamma_from_script(value);
    reinterpret_cast<VidSetGamma_t>(at<void**>(v, 0)[7])(v, nullptr, &g, static_cast<unsigned>(army));
}

// The mission's "Player's side" (editor_mission.cpp, the script's SetPlayerSide of
// maps\script\armyside.lgc after InitDefault): army 0 and the army whose colour the player takes (1 red,
// 2 yellow, 3 black) swap their colours - the units, the sharers of their pictures (61, 64, 307), the
// flags -, so the held level shows the colours the level will have when it runs. The icons stay lit as
// the game's: the editor's bar and palette are the editor's, not the mission's (in play the script
// lights the state bar and the factory's list in the player's colour).
const int SIDE_SHARER_VIDS[] = {61, 64, 307};   // share the pictures of 70, 71 and 84

void set_army_gammas() {
    const int side = mission_player_side() & 3;
    // whose colours army `a` shows: army 0 the side's, the side's army 0's, the others their own
    auto shows = [side](int a) { return side && a == 0 ? side : side && a == side ? 0 : a; };
    for (int army = 0; army < 4; ++army) {
        const int as = shows(army);
        for (int nvid : ARMY_GAMMA_VIDS) set_vid_gamma(nvid, army, ARMY_GAMMA[as]);
        if (side && as != army)
            for (int nvid : SIDE_SHARER_VIDS) set_vid_gamma(nvid, army, ARMY_GAMMA[as]);
        set_vid_gamma(95, army, ARMY_GAMMA[army == 3 ? shows(2) : as]);   // as the script has it: army 3's is army 2's
        for (int nvid : FLAG_VIDS) set_vid_gamma(nvid, army, FLAG_GAMMA[as]);
        set_vid_gamma(VID_ICONS, army, MENU_GAMMA[army]);          // lit, as the game's state bar
        set_vid_gamma(VID_EDITOR_ICONS, army, MENU_GAMMA[army]);   // the editor's own icons the same
    }
}

// ---- object state and the undo history ----

// A car's end on the rails (RailPos: its point, the distance, the link it goes along) by the places of
// the point and of the link's other end. Undo and redo take rails away and lay them again:
// RailDot_Release deletes a point no rail uses any more and RailMap_AddDot makes a new one, so a
// pointer kept in the history could be a deleted point - Engine_OccupyDots then wrote into freed
// memory and Engine_UpdatePosition read from it, and undoing far enough crashed the editor. The
// point is found again where it was (RailMap_FindDot), the link by its other end (RailDot_FindLink).
struct RailPlace {
    bool dot = false, link = false;
    int x = 0, y = 0, z = 0, ox = 0, oy = 0, oz = 0;
};

struct State {
    float x, y, z;
    int direction, army;
    bool present, red;
    // a train car: its couplings, its two ends on the rails (RailPos), turned round or not, and the
    // patrol the editor keeps with it (written to the mission's script, editor_mission.h)
    bool car = false;
    uint8_t* prev = nullptr;
    uint8_t* next = nullptr;
    uint32_t car_flags = 0;
    int front[4] = {}, rear[4] = {};
    RailPlace front_at, rear_at;   // the points of front and rear by their place (rail_place)
    uint8_t* front_to = nullptr;   // the rail point the link of each end leads to (the link's index in its
    uint8_t* rear_to = nullptr;    // point changes when a rail next to it is deleted or put back)
    bool patrol = false;   // an order (a patrol, a drive, the enemy's AI task)
    int patrol_x = 0, patrol_y = 0, patrol_z = 0, order = 0;
    int rebuild = 0, rebuild_wait = 30;   // the order's REBUILT WHEN LOST
    int target = 0, wait = 0;             // its target's VID, its start
    int radius = 300, chase = 0;          // its area
    // a region: its size, flags, fog and what it turns explosions into (regions, below)
    bool region = false;
    float region_w = 0, region_h = 0;
    uint32_t region_flags = 0, fog_colour = 0;
    int fog_low = 0, fog_high = 0, splash = 0;
    // a unit: its behave (BEH_..., bit 1 BEH_AGGRESSIVE: it fires on its own)
    bool unit = false;
    int behave = 0;
    // a factory: its build list (Unit.items, the order of its F keys)
    bool factory = false;
    std::vector<short> items;
    // its animation held on a frame (frozen.h; the frame within the animation), -1 not held
    int frozen = -1;
};

// ---- regions ----
//
// A region (B_REGION, VIDs 750-752; Region_Action reads and saves 80 bytes of it - DEVELOPERS.md "Data
// formats") is a rectangle of the map: width and height around its place, the rectangle drawn at
// y - z. What it does, as Region_Draw, Region_InitFog and Vid_GetTerrainVariant show:
//  - fog: between two heights (low, high) of the ground's picture, in its colour (ARGB), over the
//    rectangle or - flag 8 - over the whole view (Graphics_DrawFog); with flag 1 it rises once from
//    the bottom to its level after the map is loaded, and with flag 0x10 as well it pulses
//    (region_pulse.cpp; 0x20 slowly, 0x40 fast);
//  - an image tiled over it (its VID's own: 750 is the light water's picture), drawn with the depth
//    test: it shows only where the ground's picture is lower than the region's z, as the missions'
//    lakes lie over a lowered bed - on flat ground at the region's own level only its frame shows
//    (lowering the ground under it with the Ground height tool shows the water there at once);
//  - six pairs of VIDs: an object of the first VID created in it, less than 25 above it, is made of
//    the second instead - the missions turn the big and the small explosion (308, 309) into the
//    explosion on water (338) or on lava (528) there (World_CreateObject); with flag 8 anywhere on
//    the map (Vid_GetTerrainVariant skips the rectangle);
//  - a creature (Creature_Construct, Creature_Move: the underwater dragon, the fish, the golem) keeps
//    to the region it starts in (World_FindRegionAt) - l11's and l17's dragons stand in theirs;
//  - 750 and 752 grow rain circles (VID 339) while it rains (daynight.lgc: SetVidData(VID_CHILD)).
// No script refers to a region (GETSPRITE_REGION is declared and never used).
// The missions' 41 kinds: plain markers (751 with nothing set), splash regions over lakes and lava
// (751 with the pairs, often flag 8), fog regions (l01, l05, l07, l13, l18), rain circles (752).
constexpr size_t RG_TOP = 0x70;   // the fog's top now, in eighths of a level (Region_Draw)
constexpr uint32_t RG_RISES = 1, RG_PULSES = 0x10, RG_SLOW = 0x20, RG_FAST = 0x40;   // flag 1 and region_pulse.cpp's
constexpr uint32_t RG_MOTION = RG_RISES | RG_PULSES | RG_SLOW | RG_FAST;
constexpr size_t RG_FOG_TABLE = 0x78, RG_FLAGS = 0x7c, RG_HIGH = 0x80, RG_LOW = 0x84, RG_COLOUR = 0x88,
                 RG_WIDTH = 0x90, RG_HEIGHT = 0x94, RG_IMAGE = 0x98, RG_FROM = 0xa0, RG_TO = 0xb8;   // RG_IMAGE: the Vid tiled over it (750: the light water)
constexpr uintptr_t REGION_INIT_FOG = 0x435c50;
constexpr int B_REGION = 23, VID_REGION = 751, VID_REGION_RAIN = 752, VID_REGION_WATER = 750;
constexpr int SPLASH_FROM[] = {308, 309}, SPLASH_TO[] = {0, 338, 528};   // none, water, lava
constexpr uint32_t VID_FLAG_VARIANT = 0x2000000;   // Vid.flags: Vid_GetTerrainVariant looks at it
using InitFog_t = void(__fastcall*)(void* region, void* edx, int low, int high, int colour);

// The water the missions lay (MAP_RULES.md 2): animated tiles of 128 x 128 (GroundVid with flag
// 0x10000: layer 6, drawn after the ground with the depth test) on a grid of 128 from (64, 64), all
// at one height per map - the level of the water -, over a ground whose picture is lower than it
// where the water shows. Light water 204, dark water 199, swamp water 205 and 229, lava 293.
struct WaterKind {
    int nvid;
    const char* key;
    const char* english;
    int bed_texture;            // index in editor\textures.tsv's order: 11 lake bed, 10 swamp, 9 lava
    int effect, effect_spacing; // the generator over it and how far apart (the missions')
    int second, second_spacing; // a second one (0: none)
    int splash;                 // the region's pairs: 1 water, 2 lava
    int below;                  // a new water's level: this much below the ground
};
const WaterKind WATER_KINDS[] = {
    {204, "WaterLight", "light water", 11, 504, 60, 510, 600, 1, 20},
    {199, "WaterDark", "dark water", 11, 504, 60, 510, 600, 1, 20},
    {205, "WaterSwamp", "swamp water", 10, 206, 200, 0, 0, 1, 16},
    {229, "WaterSwamp2", "swamp water 2", 10, 206, 200, 337, 220, 1, 16},
    {293, "WaterLava", "lava", 9, 441, 300, 206, 400, 2, 12},
};
constexpr int WATER_KIND_COUNT = sizeof WATER_KINDS / sizeof WATER_KINDS[0];

bool is_water_tile(int nvid) {
    for (const WaterKind& k : WATER_KINDS)
        if (k.nvid == nvid) return true;
    return false;
}

bool is_region(uint8_t* o);
int region_splash(uint8_t* o) {
    uint8_t* to = at<uint8_t*>(o, RG_TO);
    const int n = to ? at<int>(to, V_NVID) : 0;
    return n == SPLASH_TO[1] ? 1 : n == SPLASH_TO[2] ? 2 : 0;
}

void set_region_splash(uint8_t* o, int splash) {
    for (int i = 0; i < 6; ++i) at<uint8_t*>(o, RG_FROM + 4 * i) = at<uint8_t*>(o, RG_TO + 4 * i) = nullptr;
    if (!splash) return;
    for (int i = 0; i < 2; ++i) {
        uint8_t* from = vid_by_number(SPLASH_FROM[i]);
        uint8_t* to = vid_by_number(SPLASH_TO[splash]);
        if (!from || !to) continue;
        at<uint8_t*>(o, RG_FROM + 4 * i) = from;
        at<uint8_t*>(o, RG_TO + 4 * i) = to;
        at<uint32_t>(from, V_FLAGS) |= VID_FLAG_VARIANT;   // as Region_Action does when it loads them
    }
}

void set_region_fog(uint8_t* o, int low, int high, uint32_t colour) {
    reinterpret_cast<InitFog_t>(REGION_INIT_FOG)(o, nullptr, low, high, static_cast<int>(colour));
}

// A train's order for the map, kept with one of its cars: its task (ArrivalTask of editor_mission.h:
// a patrol or a drive for any army, the enemy's attack, post or patrol for the AI) and its rail point
// (the screen position, as Engine_CommandToPoint takes it, and the point's height). Engine_Action has
// no case for ACT_PATROL, so a command kept in the map would do nothing: the orders are the script's
// (PatrolEngine lines in main(), or the runner's arrays - editor_mission.cpp "orders").
struct Order {
    int task = TASK_PATROL;
    int x = 0, y = 0, z = 0;
    int rebuild = 0, rebuild_wait = 30;   // built again when lost: 0 no, n times, -1 always; s after the loss
    int target = 0;   // TASK_TARGET: the VID of the object at x, y (screen), z its height
    int wait = 0;     // it starts `wait` s after the level starts
    int radius = 300, chase = 0;   // TASK_AREA: the watched area round x, y (anywhere; the train stays put); 1 chases its target out of it
};
std::map<uint8_t*, Order> g_patrols;

bool order_of(uint8_t* o, Order& out) {
    const auto it = g_patrols.find(o);
    if (it == g_patrols.end()) return false;
    out = it->second;
    return true;
}

void set_order(uint8_t* o, bool on, const Order& order) {
    if (on) g_patrols[o] = order;
    else g_patrols.erase(o);
}

using FindDot_t = uint8_t*(__fastcall*)(void* map, void* edx, int x, int y, int z);
using FindLink_t = int(__fastcall*)(void* dot, void* edx, void* other);
constexpr uintptr_t RAIL_MAP_FIND_DOT = 0x434fd0, DOT_FIND_LINK = 0x433f20;

uint8_t* link_dot(uint8_t* dot, int link) {
    if (!dot || link < 0 || link >= (std::min)(6, at<int>(dot, DOT_LINK_COUNT))) return nullptr;
    return at<uint8_t*>(dot + DOT_LINKS + link * DOT_LINK_SIZE, LINK_DOT);
}

// The rail point the link of a RailPos leads to, and its link to that point found again.
uint8_t* pos_target(uint8_t* pos) {
    uint8_t* dot = at<uint8_t*>(pos, POS_DOT);
    const int link = at<int>(pos, POS_LINK);
    if (!dot || link < 0 || link >= (std::min)(6, at<int>(dot, DOT_LINK_COUNT))) return nullptr;
    return at<uint8_t*>(dot + DOT_LINKS + link * DOT_LINK_SIZE, LINK_DOT);
}

// Only of a car on the map: a car taken away keeps the pointers it had, which may be gone.
RailPlace rail_place(const int pos[4]) {
    RailPlace p;
    uint8_t* dot = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(pos[POS_DOT / 4])));
    if (!dot) return p;
    p.dot = true;
    p.x = at<int>(dot, DOT_X), p.y = at<int>(dot, DOT_Y), p.z = at<int>(dot, DOT_Z);
    if (uint8_t* other = link_dot(dot, pos[POS_LINK / 4])) {
        p.link = true;
        p.ox = at<int>(other, DOT_X), p.oy = at<int>(other, DOT_Y), p.oz = at<int>(other, DOT_Z);
    }
    return p;
}

// `pos` with its point and link as they are now at `p`'s places (the distance kept); no point when
// there is none there.
void place_pos(int pos[4], const RailPlace& p) {
    uint8_t* dot = nullptr;
    int link = 0;
    if (p.dot) {
        void* map = reinterpret_cast<void*>(G_RAIL_MAP);
        dot = reinterpret_cast<FindDot_t>(RAIL_MAP_FIND_DOT)(map, nullptr, p.x, p.y, p.z);
        uint8_t* other = dot && p.link ? reinterpret_cast<FindDot_t>(RAIL_MAP_FIND_DOT)(map, nullptr, p.ox, p.oy, p.oz)
                                       : nullptr;
        if (other) link = (std::max)(0, reinterpret_cast<FindLink_t>(DOT_FIND_LINK)(dot, nullptr, other));
    }
    pos[POS_DOT / 4] = static_cast<int>(reinterpret_cast<uintptr_t>(dot));
    pos[POS_LINK / 4] = link;
}

void pos_relink(uint8_t* pos, uint8_t* target) {
    uint8_t* dot = at<uint8_t*>(pos, POS_DOT);
    if (!dot || !target) return;
    for (int k = 0; k < (std::min)(6, at<int>(dot, DOT_LINK_COUNT)); ++k)
        if (at<uint8_t*>(dot + DOT_LINKS + k * DOT_LINK_SIZE, LINK_DOT) == target) at<int>(pos, POS_LINK) = k;
}

State state_of(uint8_t* o) {
    State s{at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z), at<int>(o, O_DIRECTION), army_of(o),
            !removed(o), red(o)};
    if (class_of(o) == B_ENGINE) {
        s.car = true;
        s.prev = at<uint8_t*>(o, E_PREV);
        s.next = at<uint8_t*>(o, E_NEXT);
        s.car_flags = at<uint32_t>(o, E_FLAGS);
        std::memcpy(s.front, o + E_FRONT_DOT, sizeof s.front);
        std::memcpy(s.rear, o + E_REAR_DOT, sizeof s.rear);
        if (s.present) {
            s.front_at = rail_place(s.front);
            s.rear_at = rail_place(s.rear);
        }
        s.front_to = pos_target(o + E_FRONT_DOT);
        s.rear_to = pos_target(o + E_REAR_DOT);
        Order order;
        s.patrol = order_of(o, order);
        s.patrol_x = order.x, s.patrol_y = order.y, s.patrol_z = order.z, s.order = s.patrol ? order.task : 0;
        s.rebuild = s.patrol ? order.rebuild : 0;
        s.rebuild_wait = s.patrol ? order.rebuild_wait : 30;
        s.target = s.patrol ? order.target : 0;
        s.wait = s.patrol ? order.wait : 0;
        s.radius = s.patrol ? order.radius : 300;
        s.chase = s.patrol ? order.chase : 0;
    }
    if (is_region(o)) {
        s.region = true;
        s.region_w = at<float>(o, RG_WIDTH);
        s.region_h = at<float>(o, RG_HEIGHT);
        s.region_flags = at<uint32_t>(o, RG_FLAGS);
        s.fog_low = at<int>(o, RG_LOW);
        s.fog_high = at<int>(o, RG_HIGH);
        s.fog_colour = at<uint32_t>(o, RG_COLOUR);
        s.splash = region_splash(o);
    }
    if (is_unit_class(class_of(o))) {
        s.unit = true;
        s.behave = at<int>(o, O_BEHAVE);
    }
    s.frozen = frozen::held(o);
    if (nvid_of(o) == VID_DEPOT) {
        s.factory = true;
        const short* items = at<short*>(o, O_ITEMS);
        for (int i = 0; items && i < at<int>(o, O_ITEMS_COUNT); ++i) s.items.push_back(items[i]);
    }
    return s;
}

bool is_region(uint8_t* o) { return o && class_of(o) == B_REGION; }

void restore_region(uint8_t* o, const State& s) {
    at<float>(o, RG_WIDTH) = s.region_w;
    at<float>(o, RG_HEIGHT) = s.region_h;
    at<uint32_t>(o, RG_FLAGS) = s.region_flags;
    if (s.fog_low != at<int>(o, RG_LOW) || s.fog_high != at<int>(o, RG_HIGH) || s.fog_colour != at<uint32_t>(o, RG_COLOUR))
        set_region_fog(o, s.fog_low, s.fog_high, s.fog_colour);
    if (s.splash != region_splash(o)) set_region_splash(o, s.splash);
}

// ---- rails and their points ----
//
// Rail_Action has no case for ACT_UNDO_REMOVE / ACT_UNDO_INSERT: a rail taken away that way
// would leave its two points and their links in g_railMap, and trains would still drive there.
// So the rail's own link (between its points) is removed and its points are released
// (RailDot_Release: a point no other rail uses goes with its links), and putting it back runs
// ACT_CHANGE_DIRECTION again, which adds the points and links them the way loading does
// (Rail_Construct does the same for a new rail). The train cars on a rail deleted go with it; the
// link table of a point next to it changes under the cars standing there (RailDot_RemoveLink moves
// the last link into the hole), so their ends find their link again by the point it leads to
// (pos_relink) - after the deletion and after an undo or redo of it.

uint8_t*& rail_node(uint8_t* r, int i) { return at<uint8_t*>(r, i ? R_NODE1 : R_NODE0); }
bool destroyed_rail(int nvid);   // the kinds of rail, below

void rail_take_out(uint8_t* r) {
    uint8_t* n0 = rail_node(r, 0);
    uint8_t* n1 = rail_node(r, 1);
    const auto remove_link = reinterpret_cast<DotLink_t>(DOT_REMOVE_LINK);
    // a rail laid where the same rail lies shares its two points and their link (Rail_Action adds none):
    // the link stays while another rail has it - taking it away cut the track under the laid one (an
    // undo of a line laid over the main line left a gap in it for the trains)
    bool shared = false;
    for_each_object([&](uint8_t* o) {
        if (o != r && !removed(o) && class_of(o) == B_RAIL &&
            ((rail_node(o, 0) == n0 && rail_node(o, 1) == n1) || (rail_node(o, 0) == n1 && rail_node(o, 1) == n0)))
            shared = true;
    });
    if (n0 && n1 && !shared) {
        remove_link(n0, nullptr, n1);
        remove_link(n1, nullptr, n0);
    }
    // the points other rails keep: broken only while a destroyed rail (611, 601, 614) still uses one
    std::vector<uint8_t*> kept;
    for (uint8_t* n : {n0, n1})
        if (n && at<int>(n, DOT_REF_COUNT) > 1) kept.push_back(n);
    const auto release = reinterpret_cast<DotRelease_t>(DOT_RELEASE);
    if (n0) release(n0, nullptr);
    if (n1) release(n1, nullptr);
    rail_node(r, 0) = rail_node(r, 1) = nullptr;
    for (uint8_t* n : kept) {
        int broken = 0;
        for_each_object([&](uint8_t* o) {
            if (o != r && class_of(o) == B_RAIL && destroyed_rail(nvid_of(o)) &&
                (rail_node(o, 0) == n || rail_node(o, 1) == n))
                broken = 1;
        });
        at<int>(n, DOT_BROKEN) = broken;
    }
}

void rail_put_back(uint8_t* r) { act(r, ACT_CHANGE_DIRECTION, at<int>(r, O_DIRECTION)); }

using EngineCall_t = void(__fastcall*)(void* car, void* edx);
using EngineWith_t = int(__fastcall*)(void* car, void* edx, void* other);

void car_call(uintptr_t function, uint8_t* car) { reinterpret_cast<EngineCall_t>(function)(car, nullptr); }

// A train car as it was: its couplings, its ends on the rails and its place between them
// (Engine_UpdatePosition puts it halfway and turns it, its turret with it), the points it stands
// on (Engine_LeaveDots / Engine_OccupyDots), its patrol.
// The ends of a car on the map: its points found again where they were (place_pos).
void set_car_ends(uint8_t* o, const State& s) {
    int front[4], rear[4];
    std::memcpy(front, s.front, sizeof front);
    std::memcpy(rear, s.rear, sizeof rear);
    place_pos(front, s.front_at);
    place_pos(rear, s.rear_at);
    std::memcpy(o + E_FRONT_DOT, front, sizeof front);
    std::memcpy(o + E_REAR_DOT, rear, sizeof rear);
}

void restore_car(uint8_t* o, const State& s) {
    car_call(ENGINE_LEAVE_DOTS, o);
    at<uint8_t*>(o, E_PREV) = s.prev;
    at<uint8_t*>(o, E_NEXT) = s.next;
    at<uint32_t>(o, E_FLAGS) = s.car_flags;
    set_car_ends(o, s);
    Order now;
    const bool has = order_of(o, now);
    if (has != s.patrol || now.x != s.patrol_x || now.y != s.patrol_y || now.z != s.patrol_z ||
        (has && (now.task != s.order || now.rebuild != s.rebuild || now.rebuild_wait != s.rebuild_wait || now.target != s.target ||
                 now.wait != s.wait || now.radius != s.radius || now.chase != s.chase)))
        set_order(o, s.patrol, {s.order, s.patrol_x, s.patrol_y, s.patrol_z, s.rebuild, s.rebuild_wait, s.target, s.wait, s.radius, s.chase});
    uint8_t* front = at<uint8_t*>(o, E_FRONT_DOT);
    uint8_t* rear = at<uint8_t*>(o, E_REAR_DOT);
    if (link_dot(front, at<int>(o, E_FRONT_DOT + POS_LINK)) && link_dot(rear, at<int>(o, E_REAR_DOT + POS_LINK)))
        car_call(ENGINE_UPDATE_POSITION, o);
    car_call(ENGINE_OCCUPY_DOTS, o);
}

void apply(uint8_t* o, const State& s) {
    const bool rail = class_of(o) == B_RAIL, car = class_of(o) == B_ENGINE;
    const bool inserted = s.present && removed(o);
    // ACT_UNDO_INSERT of a car occupies the points it has: the ones of the state, not the ones it
    // was taken away with
    if (inserted && car && s.car) set_car_ends(o, s);
    if (inserted) act(o, ACT_UNDO_INSERT);
    if (!car && (s.x != at<float>(o, O_X) || s.y != at<float>(o, O_Y) || s.z != at<float>(o, O_Z)))
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, s.x, s.y, s.z);
    if (!car && s.direction != at<int>(o, O_DIRECTION))
        set_direction(o, s.direction);
    if (rail && inserted) rail_put_back(o);
    if (s.army != army_of(o)) act(o, ACT_SET_ARMY, s.army);
    if (s.red != red(o)) set_red(o, s.red);
    if (car && s.present && s.car) restore_car(o, s);
    if (s.present && s.region && is_region(o)) restore_region(o, s);
    if (s.present && s.unit && at<int>(o, O_BEHAVE) != s.behave) act(o, ACT_SET_BEHAVE, s.behave);
    if (s.present && s.frozen != frozen::held(o)) frozen::hold(o, s.frozen);
    if (s.present && s.factory && state_of(o).items != s.items) {
        act(o, ACT_DELETE_ALL_ITEM);
        for (short n : s.items) act(o, ACT_ADD_ITEM, n);
    }
    if (!s.present && !removed(o)) {
        if (rail) rail_take_out(o);
        act(o, ACT_UNDO_REMOVE);
    }
}

// ---- the ground grid ----

short* grid() { return at<short*>(world(), W_GRID); }
int grid_width() { return at<int>(world(), W_GRID_WIDTH); }
int grid_height() { return at<int>(world(), W_GRID_HEIGHT); }

short ground_cell(int cx, int cy) { return grid() ? grid()[cy * grid_width() + cx] : 0; }

// Through the engine's World_SetGroundZ (the cell of the point), at the middle of the cell.
void set_ground_cell(int cx, int cy, short z) {
    reinterpret_cast<SetGroundZ_t>(SET_GROUND_Z)(world(), nullptr, cx * 8 + 4.0f, cy * 8 + 4.0f, z);
}

struct GridChange {
    int cx, cy;
    short before, after;
};

struct Change {
    uint8_t* object;
    State before, after;
};

struct Operation {
    UiText what;
    std::vector<Change> changes;
    std::vector<GridChange> grid;   // ground heights a track changed
    bool lines = false;             // the push lines changed (editor_mission.cpp)
    std::vector<PushLine> lines_before, lines_after;
    std::shared_ptr<PaintPatch> paint;   // the ground's picture a stroke changed (editor_ground.cpp)
    bool arrivals = false;               // the arrivals changed (the Arrivals panel)
    ArrivalsState arrivals_before, arrivals_after;
    bool factories = false;              // the factories' queue, later units and limits changed
    FactoryState factories_before, factories_after;
    bool start = false;                  // the script's start trains changed (CONVERT made trains of them)
    std::vector<EnemyTrain> start_before, start_after;
    std::shared_ptr<const void> settings_before, settings_after;   // Mission settings (the window) changed
};

std::vector<Operation> g_undo, g_redo;
bool g_dirty = false;

// The history is bounded: a stroke of the ground's tools keeps the picture's rectangle it changed
// before and after (10 bytes a pixel - a stroke across a big map tens of MB), and the game runs in
// 2 GB. At most HISTORY_STEPS steps and HISTORY_BYTES of them are kept, the oldest going first.
constexpr size_t HISTORY_STEPS = 500, HISTORY_BYTES = 256u << 20;
bool g_history_full = false;   // the oldest steps have gone (logged once a level)

size_t op_bytes(const Operation& op) {
    size_t n = sizeof op + op.changes.size() * sizeof(Change) + op.grid.size() * sizeof(GridChange);
    for (const Change& c : op.changes) n += (c.before.items.size() + c.after.items.size()) * sizeof(short);
    if (op.paint) {
        const PaintPatch& p = *op.paint;
        n += (p.colour_before.size() + p.height_before.size() + p.colour_after.size() + p.height_after.size()) *
                 sizeof(uint16_t) +
             p.texture_before.size() + p.texture_after.size() + p.land_tiles.size() * sizeof(int) +
             (p.land_before.size() + p.land_after.size()) * sizeof(uint16_t) +
             (p.shade_before.size() + p.shade_after.size()) * sizeof(short);
    }
    return n;
}

// After a step was added: the oldest steps of undo go while there are too many or they are too big.
void trim_history() {
    size_t bytes = 0;
    for (const Operation& op : g_undo) bytes += op_bytes(op);
    size_t drop = 0;
    while (drop + 1 < g_undo.size() && (g_undo.size() - drop > HISTORY_STEPS || bytes > HISTORY_BYTES))
        bytes -= op_bytes(g_undo[drop++]);
    if (!drop) return;
    g_undo.erase(g_undo.begin(), g_undo.begin() + static_cast<std::ptrdiff_t>(drop));
    if (g_history_full) return;
    g_history_full = true;
    patch::log("edit: the history keeps the last %u steps (%u KB); the oldest %u gone",
               static_cast<unsigned>(g_undo.size()), static_cast<unsigned>(bytes >> 10), static_cast<unsigned>(drop));
}
std::vector<uint8_t*> g_selection;   // the selected object and its group (a fort's guns)
std::string g_message;               // shown in the status line for a while
DWORD g_message_time = 0;

// A message of the status line for a while, in the pack's language; LocoFix.log gets it in English
// (tests read it): `build` makes the text twice, the second time with the texts in English.
template <typename F> void message_by(F build) {
    g_message = build();
    g_message_time = GetTickCount();
    const bool was = ui_english(true);
    const std::string english = build();
    ui_english(was);
    patch::log("edit: %s", english.c_str());
}
#define MESSAGE(key, english, ...) message_by([&] { return ui_printf(ui_format(key, english), __VA_ARGS__); })

// Records what `objects` were (`before`) and are now as one step of the history.
void commit(const UiText& what, const std::vector<uint8_t*>& objects, const std::vector<State>& before) {
    Operation op{what, {}, {}, false, {}, {}};
    for (size_t i = 0; i < objects.size(); ++i) op.changes.push_back({objects[i], before[i], state_of(objects[i])});
    g_undo.push_back(op);
    g_redo.clear();
    trim_history();
    g_dirty = true;
}

// The same for the push lines: they were `before` and are now the mission's.
void commit_lines(const UiText& what, const std::vector<PushLine>& before) {
    Operation op{what, {}, {}, true, before, mission_push_lines()};
    g_undo.push_back(op);
    g_redo.clear();
    trim_history();
    g_dirty = true;
}

std::vector<State> states(const std::vector<uint8_t*>& objects) {
    std::vector<State> s;
    for (uint8_t* o : objects) s.push_back(state_of(o));
    return s;
}

void select(uint8_t* o);
void end_line();
// on the track (below)
bool on_track_vid(int nvid);
bool snap(int nvid, float& x, float& y, int& direction, UiText& reason);
float crate_height(float x, float y, float ground);   // a money crate on a rail point, below
// A mine and the authors' marker of one go onto a rail point or nowhere: in play F086_0 closes the
// rail point nearest to the mine for its army (SetSemaphore takes the nearest one however far it is),
// and TrainsTact makes a marker such a mine.
bool on_its_point(int nvid) { return nvid == VID_MINE || nvid == VID_MINE_MARKER; }
void give_building_line(uint8_t* o);
struct PostOwners;
bool take_building_lines(uint8_t* o, std::vector<uint8_t*>& posts, const PostOwners* owners = nullptr);
bool take_buildings_lines(const std::vector<uint8_t*>& chosen, std::vector<uint8_t*>& posts);   // several, one answer of whose posts are
void resnap_on_track(uint8_t* o, float x, float y, int direction, const UiText& what, bool free = false);
uint8_t* factory_door(uint8_t* v, float x, float y, uint8_t* self);   // placing, below
bool rail_line_spot(float x, float y, float reach, bool diagonal, float& sx, float& sy, int& along);
bool post_on_track(uint8_t* o);
int post_facing_for(float x, float y);
void turn_post(uint8_t* o);
const char* way_name(int direction);
int own_line(uint8_t* o);
void remake_own_line(uint8_t* o, int index);
void lines_into_step(const std::vector<PushLine>& before);
const char* post_line_text(uint8_t* o);
void give_post_line(uint8_t* o);
std::vector<int> lines_going_with(const std::vector<uint8_t*>& objects);
void end_strokes(const char* why = nullptr);   // the mouse, below
bool ground_paintable(bool quiet);   // the ground's picture, below

void undo(bool redo) {
    // a stroke under way is a step of its own first: what it keeps of the ground before it is the
    // ground as it is now, so an undo in its middle (Ctrl+Z with the button held) took back the step
    // before it, and the stroke's own undo later brought that step back with nothing left to undo
    end_strokes(redo ? "redo" : "undo");
    auto& from = redo ? g_redo : g_undo;
    auto& to = redo ? g_undo : g_redo;
    if (from.empty()) {
        if (redo) MESSAGE("MsgNothingToRedo", "nothing to redo");
        else MESSAGE("MsgNothingToUndo", "nothing to undo");
        return;
    }
    end_line();
    Operation op = from.back();
    from.pop_back();
    // the cars leave their points before the rails under them go (RailDot_Release deletes a point no
    // rail uses, and a car taken away later would write into it) and come back after the rails
    auto is_car_change = [](const Change& c) { return class_of(c.object) == B_ENGINE; };
    for (const Change& c : op.changes)
        if (is_car_change(c) && !(redo ? c.after : c.before).present) apply(c.object, redo ? c.after : c.before);
    for (const Change& c : op.changes)
        if (!is_car_change(c)) apply(c.object, redo ? c.after : c.before);
    for (const Change& c : op.changes)
        if (is_car_change(c) && (redo ? c.after : c.before).present) apply(c.object, redo ? c.after : c.before);
    // a car taken away or put back (ACT_UNDO_REMOVE / INSERT) unlinks or relinks its neighbours:
    // the couplings of the cars of the step once more, as they are to be
    for (const Change& c : op.changes) {
        const State& s = redo ? c.after : c.before;
        if (s.car && s.present) {
            at<uint8_t*>(c.object, E_PREV) = s.prev;
            at<uint8_t*>(c.object, E_NEXT) = s.next;
        }
    }
    for (const GridChange& g : op.grid) set_ground_cell(g.cx, g.cy, redo ? g.after : g.before);
    // the picture may not be read yet in this load (back from Run the level, the step's picture patch
    // came with the history): ready first, or the patch went nowhere and the old picture stayed
    if (op.paint && ground_paintable(true)) ground_apply(*op.paint, redo);
    if (op.lines) mission_push_lines() = redo ? op.lines_after : op.lines_before;
    if (op.arrivals) mission_arrivals() = redo ? op.arrivals_after : op.arrivals_before;
    if (op.factories) mission_factories() = redo ? op.factories_after : op.factories_before;
    if (op.start) mission_start() = redo ? op.start_after : op.start_before;
    if (op.settings_before) {   // Mission settings: the player's side may have changed with them
        mission_settings_restore(redo ? op.settings_after : op.settings_before);
        edit_army_colours();
    }
    to.push_back(op);
    g_dirty = true;
    select(nullptr);
    MESSAGE("MsgUndoRedo", "%s: %s", redo ? ui_text("WordRedo", "redo") : ui_text("WordUndo", "undo"), op.what.get());
}

// ---- hosts and their guns (sockets) ----
//
// Guns stand in sockets of their host, measured over the 20 missions (the gun's offset from the
// host, its height above it): the fort (162) has two on its wall - x +-47 for the directions 0 and
// 128, y +-33 for 64 and 192, (-32, -24) / (+33, +23) for 32 and 160, (-33, +23) / (+33, -24) for 96
// and 224 - 93 up; the mine (165) one of those, the one on the side its direction picks, 94 up; the
// citadel (149) one on its top, 112 up. Every one of the missions' 73 guns stands in one of these
// (40 on forts, 30 on mines, 3 on citadels); the pirate walls (141) near some forts carry none - the
// guns beside them are the forts'. A socket holds a tower with a cannon (110) or a missile tower
// (115) - the citadel the pirates' missile tower (117) - or nothing; its gun keeps the host's army
// and turns and moves with it (a citadel is army 0 in the missions while its tower is the enemy's:
// on one of army 0 the gun is the enemy's, gun_army). The missions' fits: a fort two missile towers
// (8, as many as a cannon and a missile tower; 4 with two cannons), a mine one cannon (17, 13 a
// missile tower), a citadel its tower.

constexpr int VID_MINE_BUILDING = 165, VID_CITADEL = 149;
constexpr int GUN_CANNON = 110, GUN_MISSILE = 115, GUN_PIRATE = 117;

struct Socket {
    float dx, dy, dz;
};

const float FORT_SOCKETS[4][2][2] = {{{-47, 0}, {47, 0}},
                                     {{-32, -24}, {33, 23}},
                                     {{0, -33}, {0, 34}},
                                     {{-33, 23}, {33, -24}}};
// the mine's one socket by its direction / 32 (measured: 0, 64, 96, 128, 160, 224; 32 and 192 the
// mirrored ones)
const float MINE_SOCKETS[8][2] = {{-46, 1}, {-33, -23}, {1, -31}, {34, -22}, {47, 2}, {34, 23}, {-1, 31}, {-33, 24}};

std::vector<Socket> sockets_of(int nvid, int direction) {
    const int row = ((direction + 16) & 255) / 32 % 4, eighth = ((direction + 16) & 255) / 32;
    std::vector<Socket> out;
    if (nvid == VID_FORT)
        for (int i = 0; i < 2; ++i) out.push_back({FORT_SOCKETS[row][i][0], FORT_SOCKETS[row][i][1], 93});
    else if (nvid == VID_MINE_BUILDING)
        out.push_back({MINE_SOCKETS[eighth][0], MINE_SOCKETS[eighth][1], 94});
    else if (nvid == VID_CITADEL)
        out.push_back({0, 0, 112});
    return out;
}

bool is_gun(int nvid) { return nvid == GUN_CANNON || nvid == GUN_MISSILE || nvid == GUN_PIRATE; }

constexpr int VID_CHARYBDIS = 254;

int gun_army(int host, int host_army) {
    return (host == VID_CITADEL || host == VID_CHARYBDIS) && host_army == 0 ? 1 : host_army;
}

// What a socket of a host can hold (0: nothing) and what a new host comes with.
std::vector<int> gun_choices(int host) {
    return host == VID_CITADEL ? std::vector<int>{0, GUN_PIRATE} : std::vector<int>{0, GUN_CANNON, GUN_MISSILE};
}

std::vector<int> default_fit(int host) {
    if (host == VID_FORT) return {GUN_MISSILE, GUN_MISSILE};
    if (host == VID_MINE_BUILDING) return {GUN_CANNON};
    if (host == VID_CITADEL) return {GUN_PIRATE};
    return {};
}

// The gun in each socket of a host (nullptr where it is empty): who holds what, below the wholes.
std::vector<uint8_t*> guns_on(uint8_t* host);

// ---- wholes: the citadel, Charybdis, crushers, Scylla and the decorations' sets ----
//
// Some things of the missions are made of several objects that always stand the same way to each
// other (measured over the 20 missions, offsets rounded; MAP_RULES.md 6, 6b and 6c have the
// survey): the citadel (149) with its two grates (146) on the two tracks through it, 33 below it
// (sunk: the gate open), and four corkscrews (142) on its corners, 76-78 up - its tower in its
// socket above; Charybdis's body (254) with its roots (266, a decal), teeth (255), eye (256), four
// mortars (258) and two cannons (260); the crusher of l04 and l18 - two stands (144) and two drums
// (143) across the track, which their script makes (pirates.lgc Pirate_Crasher; the editor's host
// is the first stand) - and l06's Scylla, a stand (252) with two jaws (253), which its script makes
// too (scillas.lgc); and the decorations' sets: a border post (145) with its corkscrew (142, broken
// 147), a level exit (100) with a corkscrew or a stone on a pedestal (411) on its top, a flagpole
// (769) with its flag (770, 771), a station (170) with its flag on the roof (773, 770), an oil
// derrick (631) with its orange glow (365), factory chimneys (880) with their smoke (291), wide
// chimneys (881) with their glow (555), a pool (928) with its water (930) and fountain (903). A
// piece can stand by the host's frame (its direction in the host's nDir: the crusher's form, a
// chimney's height) and a slot can hold one of several VIDs or nothing (the panel's row for it).
// The editor places, moves, turns, raises and deletes each as one object; the runner's PiecesTact
// (editor_mission.cpp) makes the citadel, Charybdis, the crushers and Scylla work in play as l04,
// l18 and l06 do. A whole's faction is the army of what fights or shows it - the citadel's tower,
// Charybdis's teeth, eye and guns (the enemy's on the missions' wholes, which are army 0
// themselves: gun_army), the crusher's stands and drums, Scylla's jaws (neutral as l06's: it bites
// every army), a flag; the editor places a whole in its faction's army and its ARMY row sets the
// faction. The other pieces are army 0, as in the missions.

constexpr int VID_CRUSHER = 144, VID_CRUSHER_DRUM = 143, VID_SCYLLA = 252, VID_SCYLLA_JAW = 253;

// A crusher's forms (Pirate_Crasher's dir: its stands turned 64 * form): from its middle, the first
// stand at +S and the second at -S, the drums at +C and -C - across a horizontal track (0), one falling
// to the right (1), a vertical one (2), one rising (3).
const float CRUSHER_STAND[4][2] = {{0, 22}, {-22, 15}, {-33, 0}, {-22, -15}};
const float CRUSHER_DRUM[4][2] = {{0, 30}, {-30, 20}, {-45, 0}, {-30, -20}};

struct PieceChoice {
    int nvid;
    float dz;      // its height over the host
    UiText name;   // in the slot's row of the panel
};

struct Piece {
    int nvid;
    float dx, dy, dz;
    int direction;
    bool faction;
    UiText row = {};                          // a slot of several VIDs: its row in the panel
    std::vector<PieceChoice> choices = {};    // those VIDs (the first is `nvid`)
    bool optional = false;                    // or nothing (an empty slot is not missing)
    UiText none = {"CtxPieceNone", "NONE"};   // the choice of nothing
};

constexpr int WHOLES[] = {VID_CITADEL, VID_CHARYBDIS, VID_CRUSHER, VID_SCYLLA, 145, 100, 769, 170, 631, 880, 881, 928};

// The frames of a whole's host (its nDir) and the frame of a direction, as the engine draws it.
int whole_frames(int host) {
    return host == VID_CRUSHER ? 4 : host == VID_SCYLLA || host == 631 ? 2 : host == 170 ? 8 : host == 880 ? 7 : host == 881 ? 3 : 1;
}

int frame_of(int frames, int direction) { return frames > 1 ? (((direction + 128 / frames) & 255) * frames) >> 8 : 0; }

std::vector<Piece> make_pieces(int host, int frame) {
    if (host == VID_CITADEL)
        return {{146, -34, 23, -33, 128, false}, {146, 36, 25, -33, 0, false}, {142, 0, -49, 77, 0, false},
                {142, 2, 57, 77, 0, false},      {142, -73, 3, 77, 0, false},  {142, 77, 5, 77, 0, false}};
    if (host == VID_CHARYBDIS)
        return {{266, -12, -4, -11, 0, false}, {255, -40, 27, 15, 0, true}, {256, -34, 22, 56, 0, true},
                {258, 5, 27, 64, 0, true},     {258, -6, -28, 61, 0, true}, {258, 38, 6, 61, 0, true},
                {258, -42, -7, 64, 0, true},   {260, -9, 44, 45, 0, true},  {260, -67, 4, 45, 0, true}};
    if (host == VID_CRUSHER) {   // from the first stand: the second, the drums
        const float sx = CRUSHER_STAND[frame][0], sy = CRUSHER_STAND[frame][1];
        const float cx = CRUSHER_DRUM[frame][0], cy = CRUSHER_DRUM[frame][1];
        return {{VID_CRUSHER, -2 * sx, -2 * sy, 0, 64 * frame, true},
                {VID_CRUSHER_DRUM, cx - sx, cy - sy, 0, 0, true},
                {VID_CRUSHER_DRUM, -cx - sx, -cy - sy, 0, 0, true}};
    }
    if (host == VID_SCYLLA)   // the jaws 20 over the stand, across the track
        return frame == 0 ? std::vector<Piece>{{VID_SCYLLA_JAW, -15, -10, 20, 0, true}, {VID_SCYLLA_JAW, 15, 10, 20, 128, true}}
                          : std::vector<Piece>{{VID_SCYLLA_JAW, -15, 10, 20, 64, true}, {VID_SCYLLA_JAW, 15, -10, 20, 192, true}};
    if (host == 145)   // a border post's corkscrew (l16's broken)
        return {{142, 1, 1, 58, 0, false, {"CtxCorkscrew", "CORKSCREW:"},
                 {{142, 58, {"CtxCorkscrewWhole", "WHOLE"}}, {147, 58, {"CtxCorkscrewBroken", "BROKEN"}}}}};
    if (host == 100)   // a level exit's top: a corkscrew (l04, l18), a stone on a pedestal (l01, l09, l20)
        return {{142, 1, 0, 106, 0, false, {"CtxTop", "ON TOP:"},
                 {{142, 106, {"CtxTopCorkscrew", "CORKSCREW"}}, {411, 100, {"CtxTopStone", "STONE"}}}, true}};
    // The flags, turned with the wind as all of them (direction 32). The missions fly 770 and 771 on a
    // flagpole and 773 and 770 on a station; 773 and 774 on a pole and 771 and 774 on a station are the
    // editor's, at the height that puts the top of the cloth where the others' is (130 over the pole's
    // foot, 137 over the station's: the heights of their shadows' points).
    if (host == 769)
        return {{770, 0, 0, 118, 32, true, {"CtxFlag", "FLAG:"},
                 {{770, 118, {"CtxFlag1", "1"}}, {771, 92, {"CtxFlag2", "2"}}, {773, 115, {"CtxFlag4", "4"}}, {774, 114, {"CtxFlag5", "5"}}}}};
    if (host == 170) {   // the flag on the station's roof, on its ridge
        const float ridge[8][2] = {{0, -4}, {3, -2}, {3, 0}, {3, 1}, {0, 3}, {-3, 2}, {-3, 0}, {-3, -2}};
        return {{773, ridge[frame][0], ridge[frame][1], 121, 32, true, {"CtxFlag", "FLAG:"},
                 {{773, 121, {"CtxFlag4", "4"}}, {770, 127, {"CtxFlag1", "1"}}, {771, 99, {"CtxFlag2", "2"}}, {774, 121, {"CtxFlag5", "5"}}},
                 true}};
    }
    if (host == 631) return {{365, 1, -4, 150, 0, false}};   // the derrick's glow under its torch
    if (host == 880) {   // the smoke at the top of the frame's chimney
        const float top[7][2] = {{4, 100}, {2, 114}, {3, 128}, {3, 140}, {4, 100}, {4, 114}, {4, 128}};
        return {{291, 0, top[frame][0], top[frame][1], 0, false, {"CtxSmoke", "SMOKE:"},
                 {{291, top[frame][1], {"CtxYes", "YES"}}}, true, {"CtxNo", "NO"}}};
    }
    if (host == 881) {   // the glow in the frame's wide chimney
        const float top[3][3] = {{0, 4, 102}, {0, 2, 102}, {-1, 5, 82}};
        return {{555, top[frame][0], top[frame][1], top[frame][2], 0, false}};
    }
    if (host == 928)
        return {{930, 1, 1, 26, 0, false},
                {903, 0, -2, 24, 0, false, {"CtxFountain", "FOUNTAIN:"}, {{903, 24, {"CtxYes", "YES"}}}, true, {"CtxNo", "NO"}}};
    return {};
}

// The pieces of a whole's kind for the host's direction (none for the other VIDs).
const std::vector<Piece>& pieces_of_kind(int host, int direction = 0) {
    static std::map<std::pair<int, int>, std::vector<Piece>> table;
    const std::pair<int, int> key{host, frame_of(whole_frames(host), direction)};
    auto it = table.find(key);
    if (it == table.end()) it = table.emplace(key, make_pieces(key.first, key.second)).first;
    return it->second;
}

const std::vector<Piece>& kinds_of(uint8_t* host) { return pieces_of_kind(nvid_of(host), at<int>(host, O_DIRECTION)); }

// The VIDs a slot holds and their heights over the host.
std::vector<PieceChoice> slot_vids(const Piece& p) {
    return p.choices.empty() ? std::vector<PieceChoice>{{p.nvid, p.dz, {}}} : p.choices;
}

bool is_piece(int nvid) {
    static std::set<int> vids;
    if (vids.empty())
        for (int host : WHOLES)
            for (int frame = 0; frame < whole_frames(host); ++frame)
                for (const Piece& p : make_pieces(host, frame))
                    for (const PieceChoice& c : slot_vids(p)) vids.insert(c.nvid);
    return vids.count(nvid) > 0;
}

// ---- who holds what: a gun or a piece belongs to one host only ----
//
// The map keeps no link between a host and its guns or pieces: they are objects of their own, and the
// game's scripts find a fort's towers by the distance (F162_0: within 150 px). So the editor finds
// them by place - a gun within 10 px of a socket, a piece of one of its slot's VIDs within 10 px of the
// slot and 30 of its height. Until 2026-11-29 each socket took the first gun within those 10 px, so
// two hosts standing close (a socket of one within 10 px of the other's) both took the same gun:
// moving one carried the other's gun along and left its own behind on the other (issue #20.11,
// "towers can steal other towers' turrets"). Now each gun and piece is held by one slot at most: the
// slots near it are served nearest first (the distance in x, y and height, in half pixels), so a gun
// stays with the host whose socket it stands in. Where two hosts' slots fall on the very same place,
// the host the editor put the part on in this session keeps it (g_part_host: placed, set in the
// panel, pasted), else the earlier object of the level takes the earlier part - one each.
std::map<uint8_t*, uint8_t*> g_part_host;   // a gun or piece the editor gave a host in this session

void own_part(uint8_t* part, uint8_t* host) {
    if (part && host) g_part_host[part] = host;
}

constexpr float HOLD_HOSTS = 200, HOLD_PARTS = 300;   // a slot is at most ~80 px from its host

struct Held {
    uint8_t* host;
    bool gun;      // a socket's gun, or a whole's piece
    size_t slot;   // the socket's or slot's index
    uint8_t* part;
};

// Who holds the guns and pieces around the map point x, y.
std::vector<Held> held_near(float x, float y) {
    struct Near {
        uint8_t* o;
        int rank;   // its order in the level
    };
    std::vector<Near> hosts, parts;
    int rank = 0;
    for_each_object([&](uint8_t* o) {
        ++rank;
        if (removed(o)) return;
        const int nvid = nvid_of(o);
        const float d = std::hypot(at<float>(o, O_X) - x, at<float>(o, O_Y) - y);
        if (d <= HOLD_HOSTS && (!sockets_of(nvid, 0).empty() || !pieces_of_kind(nvid).empty())) hosts.push_back({o, rank});
        if (d <= HOLD_PARTS && (is_gun(nvid) || is_piece(nvid))) parts.push_back({o, rank});
    });
    struct Claim {
        long distance;   // in half pixels
        bool own;        // the editor gave it this host
        int host_rank;
        size_t slot;
        int part_rank;
        Held held;
    };
    std::vector<Claim> claims;
    for (const Near& h : hosts) {
        const float hx = at<float>(h.o, O_X), hy = at<float>(h.o, O_Y), hz = at<float>(h.o, O_Z);
        auto claim = [&](bool gun, size_t slot, const Near& p, float dx, float dy, float dz) {
            const auto own = g_part_host.find(p.o);
            claims.push_back({std::lround(2 * std::sqrt(dx * dx + dy * dy + dz * dz)), own != g_part_host.end() && own->second == h.o,
                              h.rank, slot + (gun ? 0 : 100), p.rank, {h.o, gun, slot, p.o}});
        };
        const std::vector<Socket> sockets = sockets_of(nvid_of(h.o), at<int>(h.o, O_DIRECTION));
        for (size_t i = 0; i < sockets.size(); ++i)
            for (const Near& p : parts) {
                const float dx = at<float>(p.o, O_X) - hx - sockets[i].dx, dy = at<float>(p.o, O_Y) - hy - sockets[i].dy;
                if (is_gun(nvid_of(p.o)) && std::fabs(dx) < 10 && std::fabs(dy) < 10)
                    claim(true, i, p, dx, dy, at<float>(p.o, O_Z) - hz - sockets[i].dz);
            }
        const std::vector<Piece>& kinds = kinds_of(h.o);
        for (size_t i = 0; i < kinds.size(); ++i)
            for (const Near& p : parts) {
                const float dx = at<float>(p.o, O_X) - hx - kinds[i].dx, dy = at<float>(p.o, O_Y) - hy - kinds[i].dy;
                if (p.o == h.o || std::fabs(dx) >= 10 || std::fabs(dy) >= 10) continue;
                for (const PieceChoice& c : slot_vids(kinds[i])) {
                    const float dz = at<float>(p.o, O_Z) - hz - c.dz;
                    if (nvid_of(p.o) == c.nvid && std::fabs(dz) < 30) {
                        claim(false, i, p, dx, dy, dz);
                        break;
                    }
                }
            }
    }
    std::sort(claims.begin(), claims.end(), [](const Claim& a, const Claim& b) {
        return std::make_tuple(a.distance, !a.own, a.host_rank, a.slot, a.part_rank) <
               std::make_tuple(b.distance, !b.own, b.host_rank, b.slot, b.part_rank);
    });
    std::vector<Held> out;
    std::set<std::tuple<uint8_t*, bool, size_t>> slots_taken;
    std::set<uint8_t*> parts_taken;
    for (const Claim& c : claims) {
        if (parts_taken.count(c.held.part) || slots_taken.count({c.held.host, c.held.gun, c.held.slot})) continue;
        parts_taken.insert(c.held.part);
        slots_taken.insert({c.held.host, c.held.gun, c.held.slot});
        out.push_back(c.held);
    }
    return out;
}

// What the slots of one kind of a host hold, by slot (nullptr where it is empty).
std::vector<uint8_t*> held_by(uint8_t* host, bool gun, size_t slots) {
    std::vector<uint8_t*> out(slots, nullptr);
    if (!slots) return out;
    for (const Held& h : held_near(at<float>(host, O_X), at<float>(host, O_Y)))
        if (h.host == host && h.gun == gun && h.slot < slots) out[h.slot] = h.part;
    return out;
}

std::vector<uint8_t*> guns_on(uint8_t* host) {
    return held_by(host, true, sockets_of(nvid_of(host), at<int>(host, O_DIRECTION)).size());
}

// The pieces of a whole standing at their places - one of the slot's VIDs at its height - (nullptr
// where one is missing or the slot is empty).
std::vector<uint8_t*> pieces_on(uint8_t* host) { return held_by(host, false, kinds_of(host).size()); }

// A piece's army in a whole of the faction `army`.
int piece_army(const Piece& p, int army) { return p.faction ? army : 0; }

// A whole's pieces (found before it was turned) to their places for its direction.
void arrange_pieces(uint8_t* host, const std::vector<uint8_t*>& pieces) {
    const std::vector<Piece>& kinds = kinds_of(host);
    for (size_t i = 0; i < pieces.size() && i < kinds.size(); ++i) {
        if (!pieces[i]) continue;
        float dz = kinds[i].dz;
        for (const PieceChoice& c : slot_vids(kinds[i]))
            if (c.nvid == nvid_of(pieces[i])) dz = c.dz;
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(pieces[i], nullptr, at<float>(host, O_X) + kinds[i].dx,
                                                     at<float>(host, O_Y) + kinds[i].dy, at<float>(host, O_Z) + dz);
        // a flag (770-774) keeps the direction it was turned to; the other pieces take their slot's
        if (nvid_of(pieces[i]) < 770 || nvid_of(pieces[i]) > 774) set_direction(pieces[i], kinds[i].direction);
    }
}

// The army a host's guns and fighting pieces have: a whole's faction (its tower's, its eye's...; with
// none of them, the enemy's on one of army 0 as the missions have it), the host's own for the others.
int faction_of(uint8_t* host) {
    if (pieces_of_kind(nvid_of(host)).empty() && nvid_of(host) != VID_CITADEL) return army_of(host);
    for (uint8_t* g : guns_on(host))
        if (g) return army_of(g);
    const std::vector<Piece>& kinds = kinds_of(host);
    const std::vector<uint8_t*> pieces = pieces_on(host);
    for (size_t i = 0; i < kinds.size(); ++i)
        if (pieces[i] && kinds[i].faction) return army_of(pieces[i]);
    return gun_army(nvid_of(host), army_of(host));
}

// A crusher's end in play, kept in its first stand's direction past its form (64 * form + 8 * end,
// the same frame): when its army's pirates' towers (117) are all down - as in l04 and l18, where the
// crushers stand with the citadels - or never. A crusher placed on a map without a tower of its army
// never stops, and the status line says so.
constexpr int CRUSHER_TOWERS = 0, CRUSHER_NEVER = 1;

int crusher_end(uint8_t* o) { return (at<int>(o, O_DIRECTION) & 63) / 8 ? CRUSHER_NEVER : CRUSHER_TOWERS; }

bool army_has_tower(int army) {
    bool found = false;
    for_each_object([&](uint8_t* o) {
        if (!found && !removed(o) && nvid_of(o) == 117 && army_of(o) == army) found = true;
    });
    return found;
}

const UiText CRUSHER_ENDS[] = {{"CtxStopsTowers", "ITS ARMY'S TOWERS FALL"}, {"CtxStopsNever", "NEVER"}};

void set_crusher_end(uint8_t* o, int end) {
    if (crusher_end(o) == end) return;
    const std::vector<State> before = states({o});
    reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(o, nullptr, (at<int>(o, O_DIRECTION) & ~63) + 8 * end);
    commit({"OpCrusherEnd", "crusher"}, {o}, before);
    MESSAGE("MsgCrusherEnd", "crusher: stops when %s", CRUSHER_ENDS[end].get());
}

uint8_t* create(int nvid, float x, float y, float z, int direction, int army);   // placing, below

// A piece made at its place by the host (its height for the VID of the slot chosen).
uint8_t* make_piece(uint8_t* host, const Piece& p, int nvid, int army) {
    float dz = p.dz;
    for (const PieceChoice& c : slot_vids(p))
        if (c.nvid == nvid) dz = c.dz;
    uint8_t* q = create(nvid, at<float>(host, O_X) + p.dx, at<float>(host, O_Y) + p.dy, at<float>(host, O_Z) + dz, p.direction,
                        piece_army(p, army));
    own_part(q, host);
    return q;
}

// ---- train cars ----

bool is_car(uint8_t* o) { return o && class_of(o) == B_ENGINE; }
uint8_t*& car_prev(uint8_t* c) { return at<uint8_t*>(c, E_PREV); }
uint8_t*& car_next(uint8_t* c) { return at<uint8_t*>(c, E_NEXT); }

// The cars of a car's train, from the first (no prevCar) to the last.
std::vector<uint8_t*> train_of(uint8_t* c) {
    uint8_t* first = c;
    for (int guard = 0; car_prev(first) && guard < 200; ++guard) first = car_prev(first);
    std::vector<uint8_t*> out;
    for (uint8_t* k = first; k && out.size() < 200; k = car_next(k)) out.push_back(k);
    return out;
}

// The host (fort, mining plant, a whole) a gun stands in a socket of or a piece belongs to, or
// nullptr.
uint8_t* host_of(uint8_t* part) {
    if (!part || (!is_gun(nvid_of(part)) && !is_piece(nvid_of(part)))) return nullptr;
    for (const Held& h : held_near(at<float>(part, O_X), at<float>(part, O_Y)))
        if (h.part == part) return h.host;
    return nullptr;
}

// The object and what goes with it: a host's guns in their sockets and its pieces, a car's train
// (the car first).
std::vector<uint8_t*> group_of(uint8_t* o) {
    if (is_car(o)) {
        std::vector<uint8_t*> train{o};
        for (uint8_t* k : train_of(o))
            if (k != o) train.push_back(k);
        return train;
    }
    std::vector<uint8_t*> group{o};
    for (uint8_t* g : guns_on(o))
        if (g) group.push_back(g);
    for (uint8_t* p : pieces_on(o))
        if (p) group.push_back(p);
    return group;
}

// A gun put into a socket of a host: its place, height and direction, the host's army.
uint8_t* fit_gun(uint8_t* host, const Socket& s, int nvid, int army);
// ---- the gravel bed of the track ----
//
// The missions that have one put a decal of the bed under every rail (l02, l09, l15: VID 612,
// l18: 615 ice, l12: 616 volcanic, l11: 617 desert): the rail's place and direction, 18 below the
// rail. In play a decal is painted into the ground; in editor mode it is an object, which the
// Track tool lays and deletes with its rail.
constexpr int BEDS[] = {612, 615, 616, 617};
constexpr float BED_DEPTH = 18;
int g_bed = 612;   // the kind of bed new track gets when UNDER IT is a bed (the Track tool's row, B)

int rail_altitude(int nvid);   // the kinds of rail, below
// How far under a rail its bed lies: BED_DEPTH under a plain rail; under a rail whose points stand higher over
// it (the ice rail 613: 18, not 10) that much less, so the bed lies under the line where it lies under plain rails.
float bed_depth(uint8_t* r) { return BED_DEPTH - static_cast<float>(rail_altitude(nvid_of(r)) - rail::ALTITUDE); }
// The swamp's wooden supports (VID 602) lie SUPPORTS_UNDER_POINTS under the rail points: 28 under a swamp rail (its points
// 7 over it, l06-l08), 25 under a plain one, 17 under an ice one - the same place under the line whatever the rails.
constexpr int SUPPORTS_UNDER_POINTS = 35;
float supports_depth(int rail_nvid) { return static_cast<float>(SUPPORTS_UNDER_POINTS - rail_altitude(rail_nvid)); }

// a bed, or the embankment under a swamp rail (VID 602, below), which goes with its rail the same way
bool is_bed(int nvid) { return std::find(std::begin(BEDS), std::end(BEDS), nvid) != std::end(BEDS) || nvid == 602; }

// The bed under a rail (the same place and direction): of several - a rail laid over another at
// another height, each with its bed - the one nearest under it (a bed 18 below a plain rail, the supports
// 28 below a swamp rail, 25 below a plain one), so deleting the raised rail does not take the lower one's bed.
uint8_t* bed_of(uint8_t* r) {
    uint8_t* found = nullptr;
    float best = 1e9f;
    for_each_object([&](uint8_t* o) {
        if (removed(o) || !is_bed(nvid_of(o)) || std::fabs(at<float>(o, O_X) - at<float>(r, O_X)) >= 1 ||
            std::fabs(at<float>(o, O_Y) - at<float>(r, O_Y)) >= 1 || at<int>(o, O_DIRECTION) != at<int>(r, O_DIRECTION))
            return;
        const float depth = nvid_of(o) == 602 ? supports_depth(nvid_of(r)) : bed_depth(r);
        const float d = std::fabs(at<float>(r, O_Z) - depth - at<float>(o, O_Z));
        if (d < best) {
            best = d;
            found = o;
        }
    });
    return found;
}

// ---- picking ----

struct Box {
    float l, t, r, b;
    bool contains(float x, float y) const { return x >= l && x <= r && y >= t && y <= b; }
};

// Where an object is drawn, roughly: its footprint around (x, y - z) and its height above.
bool is_region(uint8_t* o);
constexpr float REGION_BORDER = 8;   // a region is picked at its frame, not inside
constexpr float REGION_HANDLE = 5;   // half the side of the handle in a region's middle (draw_regions)

Box box_of(uint8_t* o) {
    uint8_t* v = vid_of(o);
    const float sx = at<float>(o, O_X), sy = at<float>(o, O_Y) - at<float>(o, O_Z);
    if (is_region(o)) {   // its rectangle
        const float hw = at<float>(o, RG_WIDTH) / 2, hh = at<float>(o, RG_HEIGHT) / 2;
        return {sx - hw - REGION_BORDER, sy - hh - REGION_BORDER, sx + hw + REGION_BORDER, sy + hh + REGION_BORDER};
    }
    const float hw = std::fmax(at<float>(v, V_SIZE_X) / 2, 10.0f), hd = std::fmax(at<float>(v, V_SIZE_Y) / 2, 6.0f);
    const float h = std::fmax(at<float>(v, V_SIZE_Z), 6.0f);
    return {sx - hw, sy - hd - h, sx + hw, sy + hd};
}

bool pickable(uint8_t* o) {
    uint8_t* v = vid_of(o);
    if (!v || removed(o) || at<uint8_t*>(o, O_UPLINK) || o == *reinterpret_cast<uint8_t**>(G_CURSOR)) return false;
    const int c = at<int>(v, V_CLASS);
    if (is_bed(at<int>(v, V_NVID))) return false;   // a rail's gravel bed goes with the rail
    if (is_water_tile(at<int>(v, V_NVID))) return false;   // the Water tool's
    // VID flag 0x800 is not the interface's mark: it is "drawn in its own colours" (no gamma: the scene's
    // light and the army's colour leave it as it is - ColorVid_Draw, SpriteVid_Draw), which the interface
    // has, and so do objects of the map: the lava stream (801, issue #20.13: placed, it could not be
    // selected again), the lantern plant (216), the golem (409), the mine (86), the golden gear (835). The
    // interface is told by its sprite type: U_MENU (16) and U_SPRITE (1024, the cursor, the selection's
    // circle, the health and ammo lines); the shots and explosions, U_CANNON (512), are never the map's.
    // None of them is picked, and neither are the flat light spots (size z 1: the glows 311, 365, 555, 361,
    // up to 200 px wide) - picked, a glow would take the clicks on the ground
    // all round the campaign maps' lanterns and chimneys, as it was before; the rest is picked
    const uint32_t type = at<uint32_t>(v, V_SPRITE_TYPE);
    const bool on_screen = (at<uint32_t>(v, V_FLAGS) & VID_SCREEN) && ((type & (U_MENU | U_CANNON | U_SPRITE)) || at<float>(v, V_SIZE_Z) <= 1);
    return at<int>(v, V_NVID) != VID_GROUND && !on_screen && c != B_FRAME && c != B_TEXT && c != B_LINKER;
}

// A point at a region's frame (inside it the objects under the region are picked first, pick).
bool on_region_frame(uint8_t* o, float x, float y) {
    const Box b = box_of(o);
    return b.contains(x, y) && !(x > b.l + 2 * REGION_BORDER && x < b.r - 2 * REGION_BORDER && y > b.t + 2 * REGION_BORDER &&
                                 y < b.b - 2 * REGION_BORDER);
}

uint8_t* host_of(uint8_t* gun);

// The class of what a click takes first (pick): -1 a region's handle in its middle, 0 the train cars and the units - every Unit class,
// the guns of the sockets and their hosts (a fort is a static object, its guns are the units) -, 1
// every other object (a decoration, a decal, a region's frame), 2 the rails, 3 a region's inside.
int pick_class(uint8_t* o, float x, float y) {
    if (is_region(o)) {   // its handle in the middle before everything (-1), its inside last
        const Box b = box_of(o);
        if (std::fabs(x - (b.l + b.r) / 2) <= REGION_HANDLE + 2 && std::fabs(y - (b.t + b.b) / 2) <= REGION_HANDLE + 2) return -1;
        if (!on_region_frame(o, x, y)) return 3;
    }
    const int c = class_of(o), nvid = nvid_of(o);
    if (is_car(o) || is_unit_class(c) || is_gun(nvid) || !sockets_of(nvid, 0).empty() || !pieces_of_kind(nvid, 0).empty())
        return 0;
    return c == B_RAIL ? 2 : 1;
}

// A flat light spot (a glow: VID flag 0x800, size z at most 1 - 311, 365, 555, 361 ...) is not pickable over
// its whole box, or it would take the clicks on the ground round every lantern (pickable). Where nothing
// else is under the point, the glow whose middle is within GLOW_PICK px of it is picked: so a light laid by
// hand can be selected, moved and deleted again (paulevs, 2026-11-25: lights could not be removed).
constexpr float GLOW_PICK = 16;
using PickFilter = bool (*)(uint8_t* o);   // what a pick may take (the Delete tool's filter), nullptr: anything
uint8_t* pick_glow(float x, float y, PickFilter accept = nullptr) {
    uint8_t* best = nullptr;
    float best_d = GLOW_PICK * GLOW_PICK;
    for_each_object([&](uint8_t* o) {
        uint8_t* v = vid_of(o);
        if (!v || removed(o) || at<uint8_t*>(o, O_UPLINK)) return;
        if (accept && !accept(o)) return;
        const uint32_t type = at<uint32_t>(v, V_SPRITE_TYPE);
        if (!(at<uint32_t>(v, V_FLAGS) & VID_SCREEN) || (type & (U_MENU | U_CANNON | U_SPRITE)) || at<float>(v, V_SIZE_Z) > 1) return;
        const Box b = box_of(o);
        const float dx = x - (b.l + b.r) / 2, dy = y - (b.t + b.b) / 2, d = dx * dx + dy * dy;
        if (d <= best_d) {
            best = o;
            best_d = d;
        }
    });
    return best;
}

// The object at a point of the map (screen coordinates plus the camera), by class (pick_class): a
// car or unit before any other object, those before the rails, a region's inside last; within a class
// the smallest box that holds the point. A gun in a socket is its host's part (its panel sets the gun).
// So a small decoration under or beside a car no longer takes the click (2026-11-05: the smallest box
// of all won, a bush by the track took the car's click). A region is picked on its frame as any
// object, and inside its rectangle only when nothing else is there (the smallest region holding the
// point): a click or the Delete tool takes it anywhere inside, while a region over the whole map does
// not swallow the objects in it. Select, the Delete tool (click and sweep), a drag, the right button's
// panel and the hover cursor all ask this. With `accept` (the Delete tool's filter) only what it takes -
// a gun or a piece by its host, which is what goes with it - is picked; the rest is passed over, so a bush
// under a fort is taken when the filter leaves the fort out.
uint8_t* pick(float x, float y, PickFilter accept = nullptr) {
    uint8_t* best = nullptr;
    float best_area = 0;
    int best_class = 4;
    for_each_object([&](uint8_t* o) {
        if (!pickable(o)) return;
        const Box b = box_of(o);
        if (!b.contains(x, y)) return;
        if (accept) {
            uint8_t* host = host_of(o);
            if (!accept(host ? host : o)) return;
        }
        const int k = pick_class(o, x, y);
        const float area = (b.r - b.l) * (b.b - b.t);
        if (!best || k < best_class || (k == best_class && area < best_area)) {
            best = o;
            best_area = area;
            best_class = k;
        }
    });
    if (!best) best = pick_glow(x, y, accept);
    if (!best) return nullptr;
    if (uint8_t* host = host_of(best)) return host;
    return best;
}

bool movable(uint8_t* o) { return class_of(o) != B_RAIL; }   // a car moves with its train along the track

// ---- the bar ----

enum class Tool { Select, Delete, Place, Track, PushLine, Settings, Height, Decals, Paint, Water, Region, Arrivals, Bridges };
constexpr int PALETTE_NVID = -2;   // the entry that places what the palette panel picked (editor_panel.cpp)
constexpr int VEHICLES_NVID = -3;  // the same for the vehicles' palette (the cars, below "trains")

struct Entry {
    const char* text;    // its [Editor] key
    const char* label;   // in English
    const char* key;   // shown on the icon (the small font has digits, F, [ and ])
    Tool tool;
    int nvid;     // 0: the decal chosen with [ and ]
    int atlas;    // VID_ICONS or VID_EDITOR_ICONS
    int icon;     // its frame; -1: an empty slot of the strip (nothing drawn, nothing chosen)
    int army;
    bool red;
};

// The first ten sit in the ten slots of the state bar's base (keys 1-0), the others in the
// strip above them, as the depot panel's units.
const Entry ENTRIES[] = {
    // the base (keys 1-0): the tools that act on what is there, then the things of the track that are
    // placed, All objects last
    {"ToolSelect", "Select", "1", Tool::Select, -1, VID_EDITOR_ICONS, 0, 0, false},
    {"ToolDelete", "Delete", "2", Tool::Delete, -1, VID_ICONS, 3, 0, false},
    {"ToolTrack", "Track", "3", Tool::Track, VID_RAIL, VID_EDITOR_ICONS, 1, 0, false},
    {"ToolPushLine", "Push line", "4", Tool::PushLine, -1, VID_EDITOR_ICONS, 7, 0, false},
    {"ToolFactory", "Factory", "5", Tool::Place, VID_DEPOT, VID_ICONS, 10, 0, false},
    {"ToolRepairPoint", "Repair point", "6", Tool::Place, VID_WORKSHOP, VID_ICONS, 2, 0, false},
    {"ToolFort", "Fort", "7", Tool::Place, VID_FORT, VID_EDITOR_ICONS, 3, 1, false},
    {"ToolSemaphoreGreen", "Semaphore green", "8", Tool::Place, VID_SEMAPHORE, VID_EDITOR_ICONS, 4, 0, false},
    {"ToolSemaphoreRed", "Semaphore red", "9", Tool::Place, VID_SEMAPHORE, VID_EDITOR_ICONS, 5, 0, true},
    {"ToolPalette", "All objects", "0", Tool::Place, PALETTE_NVID, VID_EDITOR_ICONS, 10, 0, false},
    // the strip: the ground's tools, the rarer things placed, the bridges, the panels last
    {"ToolHeight", "Ground height", "", Tool::Height, -1, VID_EDITOR_ICONS, 8, 0, false},
    {"ToolPaint", "Paint the ground", "", Tool::Paint, -1, VID_EDITOR_ICONS, 11, 0, false},
    {"ToolWater", "Water and lava", "", Tool::Water, -1, VID_EDITOR_ICONS, 12, 0, false},
    {"ToolRegion", "Region", "", Tool::Region, -1, VID_EDITOR_ICONS, 13, 0, false},
    {"ToolMine", "Mining plant", "", Tool::Place, VID_MINE_BUILDING, VID_EDITOR_ICONS, 2, 1, false},   // as the fort: snaps, its guns
    {"ToolCrate", "Money crate", "", Tool::Place, VID_CRATE, VID_EDITOR_ICONS, 9, 3, false},
    {"ToolVehicles", "Vehicles", "", Tool::Place, VEHICLES_NVID, VID_ICONS, 12, 0, false},
    {"ToolBridges", "Bridges", "", Tool::Bridges, -1, 958, 0, 0, false},   // VID 958 (make_editor_bridges), the Bridges tool below
    {"ToolArrivals", "Train arrivals", "", Tool::Arrivals, -1, VID_ICONS, 11, 0, false},
    {"ToolMission", "Mission settings", "", Tool::Settings, -1, VID_EDITOR_ICONS, 14, 0, false},   // the gear
};
constexpr int ENTRY_COUNT = sizeof ENTRIES / sizeof ENTRIES[0];
constexpr int SLOTS = 10;           // the slots of the base, then the strip
// The state bar's base (VID 450, 1024 x 50) with its ten slots (41 px apart, the first one's
// middle 327.5 px from the left edge and 22.5 from the top, as the unit bar uses them) and
// the depot panel's strip (VID 497, 409 x 41, ten 41 px cells) a slot higher above them.
constexpr float BASE_WIDTH = 1024, BASE_HEIGHT = 50, SIDE_WIDTH = 106;
constexpr float SLOT = 41, FIRST_SLOT_X = 327.5f, SLOT_Y = 22.5f, STRIP_WIDTH = 409;

int g_entry = 0;
std::vector<int> g_decals;   // the class 8 VIDs, for the decal entry
int g_decal = 0;
int g_place_direction = 0;
bool g_post_flip = false;   // R / E: the post to place goes to the other side of the track than the cursor
// the Push line tool: the begin is picked and the end is next; the selected line (mission_push_lines())
bool g_push_started = false;
POINT g_push_begin = {};
int g_push_selected = -1;

const Entry& entry() { return ENTRIES[g_entry]; }
const char* label_of(const Entry& e) { return e.text ? ui_text(e.text, e.label) : ""; }

// what the palette picked for its two entries: All objects (0) and Vehicles (1)
int g_picked_nvid[2] = {0, 0}, g_picked_army[2] = {0, 0};
bool is_palette(const Entry& e) { return e.nvid == PALETTE_NVID || e.nvid == VEHICLES_NVID; }
int palette_of(const Entry& e) { return e.nvid == VEHICLES_NVID ? 1 : 0; }
bool is_decal(int nvid);   // the decals, below
int bed_kind_of(int nvid);   // the gravel bed in the Track tool, below: a bed's kind (BEDS' order), -1 not a bed
void bed_picked(int nvid);   // ... a bed picked in the Decals strip or the palette: the kind of the swap

// The Decals tool's decal: the All objects entry's object when that is a decal, else the one [ and ]
// chose last (the Decals entry's).
int decal_nvid() {
    if (entry().nvid == PALETTE_NVID && is_decal(g_picked_nvid[0])) return g_picked_nvid[0];
    return g_decals.empty() ? -1 : g_decals[g_decal % g_decals.size()];
}

// The tool at work: the entry's, except that a decal picked in the All objects palette makes the entry
// the Decals tool - the scatter brush -, so a decal is placed one way wherever it was picked (the
// Decals tool's list and its row are one list, find_decals).
Tool tool() {
    if (entry().nvid == PALETTE_NVID && is_decal(g_picked_nvid[0])) return Tool::Decals;
    return entry().tool;
}

int place_nvid() {
    return is_palette(entry()) ? g_picked_nvid[palette_of(entry())] : entry().nvid != 0 ? entry().nvid : decal_nvid();
}
// A palette's entry (All objects, Vehicles) with nothing picked in it - the palette closed without a pick
// (Esc, BACK TO THE MAP, the entry's tile again). Its nvid is 0 then, and VID 0 is the engine's hourglass
// (the loading animation), which must not show as the object to place: no preview, no Place hint; the
// status line says nothing is picked and a click opens the palette again (place).
bool nothing_picked(const Entry& e) { return e.tool == Tool::Place && is_palette(e) && g_picked_nvid[palette_of(e)] <= 0; }
bool nothing_picked() { return nothing_picked(entry()); }
// The bar's entries that place a side's building - the factory, the repair point, the fort, the mining plant -
// take the army chosen for placing too (the All objects palette's army row, its socket, A): AS IN THE MISSIONS
// leaves each its own (the fort and the mining plant the enemy's, the others ours). The money crate stays the
// pirates' (army 3: what the game makes of a crate) and the posts are no side's.
bool side_entry(const Entry& e) {
    return e.tool == Tool::Place &&
           (e.nvid == VID_DEPOT || e.nvid == VID_WORKSHOP || e.nvid == VID_FORT || e.nvid == VID_MINE_BUILDING);
}
// The army an entry places: the palette's row (or the one the missions give the object picked), a side's
// building the All objects row when one is chosen, the other entries their own.
int entry_army(const Entry& e) {
    if (side_entry(e)) {
        const int row = panel_palette_army(0);
        return row >= 0 ? row : e.army;
    }
    if (!is_palette(e)) return e.army;
    const int row = panel_palette_army(palette_of(e));
    return row >= 0 ? row : g_picked_army[palette_of(e)];
}
int place_army() { return entry_army(entry()); }
// The palette whose army row an entry follows (0 All objects, 1 Vehicles), -1 none.
int army_row_of(const Entry& e) { return is_palette(e) ? palette_of(e) : side_entry(e) ? 0 : -1; }
// The name of what is placed: the palette's object by its name, the bar's entries by theirs.
const char* place_label() {
    if (!is_palette(entry())) return label_of(entry());
    const char* name = object_name(place_nvid());
    return name && *name ? name : label_of(entry());
}

// The decals: the Decals tool's list (GroupDecals of game/editor/palette.tsv - the 61 class-8 VIDs of
// objects.res, which build.py checks the list against, ordered by land), in its order: the row above the
// bar shows it as DECORATIONS (not a group of the palette, where each decal stands in its land's group);
// the editor mode loads the decals as class 0 (Vid_Read).
void find_decals() {
    if (!g_decals.empty()) return;
    g_decals = panel_group_nvids("GroupDecals");
    patch::log("edit: %u decals (the palette's GroupDecals)", static_cast<unsigned>(g_decals.size()));
}
Box view() {
    void* g = graphics();
    return {at<float>(g, G_VIEW_LEFT), at<float>(g, G_VIEW_TOP), at<float>(g, G_VIEW_RIGHT), at<float>(g, G_VIEW_BOTTOM)};
}

// ---- the editor's interface size ----
//
// The editor's own interface - the bar and the rows above it, the status lines, the music player, the
// hints, an object's panel and the panels of editor_panel.cpp - at the size the player chose for it
// (EditorInterfaceScale, interface_scale.cpp: 1, 2 or 3 as far as the screen takes it). It is laid out
// in a screen of the view's size divided by the scale (ui_view), by the same numbers at every size, and
// its drawing multiplies every place by the scale and draws the bigger copy of each picture and font
// (interface_vid: the play interface's enlarged pictures and the editor's own, made at build time); a
// picture with no bigger copy (a rail's, an object's own) is drawn at its size in its place. The mouse
// is divided by the scale for the interface's hit tests (ui_mouse). What is drawn on the map - marks,
// labels, the tools' previews - stays one map pixel to a screen pixel. At 1 nothing changes: the same
// numbers, the same pictures.
int g_ui = 1;           // the interface's scale this frame (draw_overlay)
int g_ui_drawing = 0;   // > 0 while the interface is being drawn (UiDrawing): the drawing scales by g_ui
struct UiDrawing {
    UiDrawing() { ++g_ui_drawing; }
    ~UiDrawing() { --g_ui_drawing; }
    UiDrawing(const UiDrawing&) = delete;
    UiDrawing& operator=(const UiDrawing&) = delete;
};
int drawn_scale() { return g_ui_drawing ? g_ui : 1; }
// Under a zoom (zoom.cpp, the wheel) the map is drawn at the zoom and stretched to the window, and the interface
// after it at the window's own pixels (zoom_view.cpp's second pass, edit_interface_pass): its screen is then the
// window's, whatever the logical screen is, and its mouse the window's (g_win_mouse) divided by the scale. At the
// level's own zoom none of this: the view and the logical mouse as before.
bool ui_in_window() { return zoom_view_split(); }
// The screen the interface is laid out in: the view at 1 / the scale.
Box ui_view() {
    const float s = static_cast<float>(g_ui);
    if (ui_in_window()) {
        int w = 0, h = 0;
        window_size(w, h);
        return {0, 0, w / s, h / s};
    }
    const Box v = view();
    return {v.l / s, v.t / s, v.r / s, v.b / s};
}
// A point of the view (the mouse) in the interface's screen; -1 (no mouse) stays.
POINT ui_point(POINT m) { return {m.x < 0 ? m.x : m.x / g_ui, m.y < 0 ? m.y : m.y / g_ui}; }
// A rectangle of the interface, with Graphics_FillRect's arguments: at the scale while it is drawn.
void __fastcall ui_fill(void* g, void*, float l, float t, float r, float b, uint32_t argb) {
    const float s = static_cast<float>(drawn_scale());
    reinterpret_cast<FillRect_t>(FILL_RECT)(g, nullptr, l * s, t * s, r * s, b * s, argb);
}

// The base of the bar: in the middle of the bottom edge of the view, as Player_ShowStateBar puts it.
Box bar() {
    const Box v = ui_view();
    const float left = std::floor((v.l + v.r - BASE_WIDTH) / 2);
    return {left, v.b - BASE_HEIGHT, left + BASE_WIDTH, v.b};
}

// The middle of an entry's cell.
void entry_cell(int i, float& x, float& y) {
    const Box b = bar();
    x = b.l + FIRST_SLOT_X + SLOT * (i % SLOTS);
    y = b.t + SLOT_Y - SLOT * (i / SLOTS);
}

int bar_entry_at(float x, float y) {
    for (int i = 0; i < ENTRY_COUNT; ++i) {
        if (ENTRIES[i].icon < 0) continue;   // an empty slot
        float cx, cy;
        entry_cell(i, cx, cy);
        if (std::fabs(x - cx) < SLOT / 2 && std::fabs(y - cy) < SLOT / 2) return i;
    }
    return -1;
}

// Over the bar: its base across the view, the strip, its housing with the markers, or the minimap.
bool on_upper_row(float x, float y);   // below
bool on_minimap(float x, float y);
bool on_bar(float x, float y) {
    const Box b = bar();
    if (y >= b.t || on_upper_row(x, y) || on_minimap(x, y)) return true;
    float cx, cy;
    entry_cell(SLOTS, cx, cy);
    return y >= cy - SLOT / 2 && x >= cx - SLOT / 2 && x < cx - SLOT / 2 + STRIP_WIDTH;
}

void close_context();   // the context panel, below
void clear_ground_status();   // the brushes' status line, below

void choose_entry(int i) {
    if (i < 0 || i >= ENTRY_COUNT || ENTRIES[i].icon < 0) return;
    if (ENTRIES[i].tool == Tool::Arrivals) {   // a panel, not a tool
        panel_open_arrivals();
        return;
    }
    end_strokes("the tool changed");
    end_line();
    clear_ground_status();
    g_push_started = false;
    const bool again = g_entry == i;
    g_entry = i;
    close_context();   // an object's panel goes with the tool it was opened in
    if (is_palette(entry())) panel_open_palette(entry().nvid == VEHICLES_NVID);   // pick an object there
    if (tool() == Tool::Decals && is_palette(entry()) && bed_kind_of(decal_nvid()) >= 0) {   // a bed (Track's PAINT BED): no pick
        g_selection.clear();
        g_picked_nvid[0] = 0;
    } else if (tool() == Tool::Decals && is_palette(entry())) {   // the All objects entry with a decal: the brush
        g_selection.clear();
        MESSAGE("MsgDecal", "decal: %s (VID %d)", object_name(decal_nvid()) ? object_name(decal_nvid()) : "?", decal_nvid());
    } else if (tool() == Tool::Place) {
        g_selection.clear();
        if (place_nvid() > 0) MESSAGE("MsgPlace", "place: %s (VID %d)", place_label(), place_nvid());
    } else {
        MESSAGE("MsgTool", "tool: %s", label_of(entry()));
    }
}

// The palette's entry (0 All objects, 1 Vehicles) takes the bar without opening the palette: the
// object picked in the palette or the strip is placed with it.
void take_palette_entry(int which) {
    const int nvid = which ? VEHICLES_NVID : PALETTE_NVID;
    if (entry().nvid == nvid) return;
    end_strokes("the tool changed");
    end_line();
    g_push_started = false;
    for (int i = 0; i < ENTRY_COUNT; ++i)
        if (ENTRIES[i].nvid == nvid) g_entry = i;
    close_context();
    g_selection.clear();
}

// The Decals tool's decal ([ and ] from any tool, the strip): the All objects entry with it, its strip
// on DECORATIONS.
void choose_decal(int k) {
    if (g_decals.empty()) return;
    g_decal = (std::max)(0, (std::min)(static_cast<int>(g_decals.size()) - 1, k));
    take_palette_entry(0);
    g_picked_nvid[0] = g_decals[g_decal];
    g_picked_army[0] = 0;
    panel_choose_group(0, "GroupDecals");
    if (bed_kind_of(decal_nvid()) >= 0) {
        bed_picked(decal_nvid());
        return;
    }
    const char* name = object_name(decal_nvid());
    MESSAGE("MsgDecal", "decal: %s (VID %d)", name ? name : "?", decal_nvid());
}

bool scatter_on(int nvid);   // placing helps, below
// The Place tool with an object that scatters (X): its click and drag are the Decals tool's stroke.
bool scatter_place() { return tool() == Tool::Place && !nothing_picked() && place_nvid() > 0 && scatter_on(place_nvid()); }

// ---- the mouse ----

POINT g_mouse = {-1, -1};   // logical pixels
POINT g_win_mouse = {-1, -1};   // the same in the window's pixels (the interface's under a zoom)
POINT ui_mouse() {   // in the interface's screen (above)
    if (!ui_in_window()) return ui_point(g_mouse);
    return {g_win_mouse.x < 0 ? g_win_mouse.x : g_win_mouse.x / g_ui, g_win_mouse.y < 0 ? g_win_mouse.y : g_win_mouse.y / g_ui};
}
// A point drawn on the map (logical pixels of the view) in the interface's screen.
void map_to_ui(float& x, float& y) {
    if (ui_in_window()) zoom_view_to_window(x, y);
    x /= g_ui;
    y /= g_ui;
}
void no_mouse() { g_mouse = g_win_mouse = {-1, -1}; }

// The mouse wheel in the editor, in one place: the keys held for the zoom (zoom.cpp) and for the tools (a brush's
// size, the Track tool's ramp, turning what is placed or selected, the scatter's radius, a post's side), 0 = none.
// The plain wheel zooms as in play; Ctrl+wheel is the tools'. To turn it round, swap the two.
constexpr int WHEEL_ZOOM_KEYS = 0;
constexpr int WHEEL_TOOL_KEYS = MK_CONTROL;
bool on_bar(float x, float y);       // below
bool on_options(float x, float y);
int bar_entry_at(float x, float y);
bool mouse_on_bar() { return on_bar(static_cast<float>(ui_mouse().x), static_cast<float>(ui_mouse().y)); }
bool mouse_on_options() { return on_options(static_cast<float>(ui_mouse().x), static_cast<float>(ui_mouse().y)); }
int mouse_entry() { return bar_entry_at(static_cast<float>(ui_mouse().x), static_cast<float>(ui_mouse().y)); }
POINT g_middle_down = {-1, -1};   // where the middle button went down (a click of it, not a drag)
bool g_middle_held = false;        // the middle button down: the map is being panned (mouse_pan.cpp)
// Ctrl, Shift and Alt: down by their own key messages (a test posts them, and posted keys are not in the
// keyboard's state) or by the keyboard. The messages come here only while the level is held and no dialog
// is open, so a key let go in between stayed down here: Ctrl of the Ctrl+R that started Run the level, let
// go once its level was loading or running, and after the Esc menu's way back the plain wheel was the
// tools' (Ctrl+wheel) and zoomed no more (2026-11-20; Ctrl+R back put it right only by its own Ctrl let go
// after the load). A key let go in a dialog does not come here either. The editor forgets them when the
// level is held again, a dialog closes or the game comes back from another window (edit_keys_forget); a
// key still held is read from the keyboard.
bool g_ctrl = false, g_shift = false;

bool shift_down() { return g_shift || GetKeyState(VK_SHIFT) < 0; }
bool g_alt = false;
bool alt_down() { return g_alt || GetKeyState(VK_MENU) < 0; }
bool g_tracking_leave = false;   // TrackMouseEvent asked for the cursor's leaving the window

struct Drag {
    bool active = false;
    POINT start = {};
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    std::vector<float> lift;   // height above the ground at the start
    bool moved = false;
} g_drag;

void mouse_on_map(float& x, float& y);   // the track, below

POINT logical(LPARAM l) {
    POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    window_to_logical(p);
    return p;
}
// The mouse of a message: g_mouse (logical) and g_win_mouse (the window's)
void take_mouse(LPARAM l) {
    g_mouse = logical(l);
    g_win_mouse = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
}
// A message's point in the interface's screen
POINT ui_of(LPARAM l) {
    if (!ui_in_window()) return ui_point(logical(l));
    return {GET_X_LPARAM(l) / g_ui, GET_Y_LPARAM(l) / g_ui};
}

// The map point under a logical point: x and y on the map, z the ground there. The ground drawn at
// a screen point (x, y - z) is the one nearest to the viewer (the largest y) whose y - z reaches up
// to it - raised ground hides what is behind it -, so it is searched from below the point up, as
// far as the highest ground of the column allows.
void map_point(POINT p, uint8_t* vid, float& x, float& y, float& z) {
    uint8_t* w = world();
    x = at<float>(w, W_CAMERA_X) + p.x;
    const float screen_y = at<float>(w, W_CAMERA_Y) + p.y;
    z = vid ? ground_z(vid, x, screen_y) : 0;
    y = screen_y + z;
    if (!vid) return;
    const int cx = static_cast<int>(std::floor(x / 8));
    if (grid() && cx >= 0 && cx < grid_width()) {
        int highest = 0;   // of the cells whose ground could show here (the ground is 0-400)
        const int last = (std::min)(grid_height() - 1, static_cast<int>((screen_y + 400) / 8) + 1);
        for (int cy = (std::max)(0, static_cast<int>(screen_y / 8)); cy <= last; ++cy)
            highest = (std::max)(highest, static_cast<int>(ground_cell(cx, cy)));
        for (float wy = screen_y + highest + 8; wy >= screen_y - 8; wy -= 1) {
            const float gz = ground_z(vid, x, wy);
            if (wy - gz <= screen_y) {
                z = gz;
                y = screen_y + z;
                return;
            }
        }
    }
    z = ground_z(vid, x, y);
    y = screen_y + z;
}

bool liftable(uint8_t* o);   // the height of an object, below
float lift_of(uint8_t* o);

bool is_marker(uint8_t* o);   // the context panel, below
// The pirates' small engine (VID 5 in army 3) is the authors' reinforcement point: ReinforcementInit
// takes it away when the map starts (BUGS.md F12) - on a custom map without waves only one beyond the
// map's edge (is_marker). Said when the one that goes is placed, dragged or given that army, not only
// when it is selected (issue #13: it vanished in a quick test with no word why).
#define PIRATE_ENGINE_NOTE "the pirates' Engine (VID 5) is taken away when the map starts - it marks where the reinforcements arrive; in another army it stays"
#define PIRATE_ENGINE_OUTSIDE "the pirates' Engine (VID 5) beyond the map's edge is taken away when the map starts; on the map it stays as a pirate train"
const char* pirate_engine_note() {
    return mission_keeps_pirate_engines() ? ui_text("MsgPirateEngineOutside", PIRATE_ENGINE_OUTSIDE)
                                          : ui_text("MsgPirateEngine", PIRATE_ENGINE_NOTE);
}
// What the marker is in play: the waves arrive at it, or it goes at the start - on a custom map without
// waves because it stands beyond the edge, else (a campaign mission, a script without CUSTOM_MAP) because
// the script takes it all the same.
UiText marker_in_play() {
    if (mission_waves_in_play() > 0) return {"CtxArrivesOurs", "OURS ARRIVE HERE (THE AUTHORS' REINFORCEMENT)"};
    if (mission_keeps_pirate_engines()) return {"CtxTakenAwayOutside", "TAKEN AWAY AT THE START (OUTSIDE THE MAP)"};
    return {"CtxTakenAway", "TAKEN AWAY AT THE START (NO WAVES)"};
}

void select(uint8_t* o) {
    g_selection = o ? group_of(o) : std::vector<uint8_t*>();
    if (tool() != Tool::PushLine) g_push_selected = -1;   // a line selected in the Select tool
    if (o && is_marker(o)) {   // its parking army 3 is not what it is in play
        MESSAGE("MsgSelectedMarker", "selected the reinforcement's point locomotive at %.0f,%.0f,%.0f - in play: %s", at<float>(o, O_X),
                at<float>(o, O_Y), at<float>(o, O_Z), marker_in_play().get());
        return;
    }
    if (o)
        message_by([&] {
            // x, y and z, as the messages of a move and a placing (GitHub issue #26 point 6: z was missing)
            std::string text = ui_printf(ui_format("MsgSelected", "selected VID %d at %.0f,%.0f,%.0f direction %d army %d (%s)%s"), nvid_of(o),
                                         at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z), at<int>(o, O_DIRECTION), army_of(o),
                                         army_name(army_of(o)), red(o) ? ui_text("WordRedSuffix", " red") : "");
            if (post_on_track(o)) text += ui_printf(ui_format("MsgPostFor", ", for the trains going %s"), way_name(at<int>(o, O_DIRECTION)));
            if (liftable(o))
                text += ui_printf(ui_format("MsgAboveGround", ", %d above the ground"), static_cast<int>(std::lround(lift_of(o))));
            return text;
        });
    if (o && is_region(o)) {   // what the engine holds of a region, for the log
        uint8_t* image = at<uint8_t*>(o, RG_IMAGE);
        std::string pairs;
        for (int i = 0; i < 6; ++i)
            if (uint8_t* from = at<uint8_t*>(o, RG_FROM + 4 * i))
                pairs += " " + std::to_string(at<int>(from, V_NVID)) + "->" +
                         std::to_string(at<uint8_t*>(o, RG_TO + 4 * i) ? at<int>(at<uint8_t*>(o, RG_TO + 4 * i), V_NVID) : -1);
        patch::log("edit: region VID %d at %.0f,%.0f z %.0f: %.0f x %.0f, flags 0x%x, fog low %d high %d colour %08x, image VID %d, pairs%s",
                   nvid_of(o), at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z), at<float>(o, RG_WIDTH), at<float>(o, RG_HEIGHT),
                   at<uint32_t>(o, RG_FLAGS), at<int>(o, RG_LOW), at<int>(o, RG_HIGH), at<uint32_t>(o, RG_COLOUR),
                   image ? at<int>(image, V_NVID) : -1, pairs.empty() ? " none" : pairs.c_str());
    }
}

// ---- trains ----
//
// A car (B_ENGINE: locomotives, wagons, the repair car, the arsenal, the stone on the rails ...)
// stands on the rails with its two ends (RailPos front and rear, Weapon.length apart) and is
// coupled to the car in front (prevCar) and behind (nextCar); the first car drives the train
// (DEVELOPERS.md "Trains and rails"). The editor uses the engine's own pieces for all of it: a new car
// is put on the track by Engine_Construct (Engine_PutOnRails: the rail point nearest to it, the
// link nearest to its direction), Engine_AttachToTrain couples a car behind the last car of a
// train - turning the train round first when its other end is nearer - and puts it right behind
// that car, Train_Reverse turns a train round. So:
//  - a car is placed on the track (a link within 40 px of the cursor, facing along it, R turns it
//    the other way); placed at a train's free end (within 70 px) it is coupled behind it and gets
//    its army; on a car in the middle of a train it is refused,
//  - U uncouples the selected car from the car in front, C couples the selected end car to the
//    nearest free end of another train (the other train is laid behind it and takes its army),
//    R / E turn the train round, a drag moves the whole train along the track (the dragged car to
//    where it is dropped, the others behind and in front of it as they were), Del deletes the car,
//    Shift+Del the train, A sets the army of the train,
//  - a train patrols between where it stands and a rail point chosen on the map: the script's
//    PatrolEngine(train, x, y) with the point's screen position (Engine_CommandToPoint takes the
//    rail point nearest to it, COM_ENGINE_PATROL turns round at each end), written in main()'s
//    block of the mission's script with the train found by its first car (editor_mission.h) - a
//    command kept in the map would not do (Engine_Action has no case for ACT_PATROL, 36). A train
//    needs a locomotive to move: a wagonette alone stays (the missions' civil trains have one).
// Every change keeps the state of all the cars of the map (couplings, ends, patrol) before and
// after it, so undo and redo put every train back as it was.

constexpr float CAR_REACH = 40, COUPLE_REACH = 70, CAR_OVERLAP = 30;

std::vector<uint8_t*> all_cars() {
    std::vector<uint8_t*> out;
    for_each_object([&](uint8_t* o) {
        if (is_car(o) && !removed(o)) out.push_back(o);
    });
    return out;
}

// Where a RailPos is: its point, moved along its link by the distance (the link's length counts y
// 1.5 times - the same measure as the distance).
bool pos_point(uint8_t* pos, float& x, float& y, float& z) {
    uint8_t* dot = at<uint8_t*>(pos, POS_DOT);
    if (!dot) return false;
    x = static_cast<float>(at<int>(dot, DOT_X));
    y = static_cast<float>(at<int>(dot, DOT_Y));
    z = static_cast<float>(at<int>(dot, DOT_Z));
    const int link = at<int>(pos, POS_LINK);
    if (link < 0 || link >= at<int>(dot, DOT_LINK_COUNT)) return true;
    uint8_t* l = dot + DOT_LINKS + link * DOT_LINK_SIZE;
    uint8_t* other = at<uint8_t*>(l, LINK_DOT);
    const int length = at<int>(l, LINK_LENGTH);
    if (!other || length <= 0) return true;
    const float t = (std::min)(1.0f, static_cast<float>(at<int>(pos, POS_DISTANCE)) / length);
    x += (at<int>(other, DOT_X) - x) * t;
    y += (at<int>(other, DOT_Y) - y) * t;
    z += (at<int>(other, DOT_Z) - z) * t;
    return true;
}

// A place on the track: the point of a rail link nearest to a screen point (the map's x, y - z), the
// link's direction there.
struct TrackSpot {
    bool found = false;
    float x = 0, y = 0, z = 0;
    int direction = 0;
    uint8_t* dot = nullptr;   // the nearer end of the link
    uint8_t* from = nullptr;  // the link: from this point (link `link` of it) to `to`, the spot `t` along it
    uint8_t* to = nullptr;
    int link = 0;
    float t = 0;
    float gap = 0;            // the screen point's distance from the spot
    float next = 1e9f;        // the nearest link that touches neither of its points (the next track or
                              // further along this one), from the screen point - for the log
};

TrackSpot track_spot(float sx, float sy, float reach) {
    TrackSpot best;
    float best_d = reach;
    struct Seen {
        uint8_t* a;
        uint8_t* b;
        float d;
    };
    std::vector<Seen> seen;   // every link near the screen point, for `next`
    uint8_t* map = reinterpret_cast<uint8_t*>(G_RAIL_MAP);
    const int count = at<int>(map, RAIL_MAP_COUNT);
    uint8_t** dots = at<uint8_t**>(map, RAIL_MAP_ITEMS);
    for (int i = 0; i < count && dots; ++i) {
        uint8_t* d = dots[i];
        if (!d) continue;
        const float ax = static_cast<float>(at<int>(d, DOT_X)), ay = static_cast<float>(at<int>(d, DOT_Y)),
                    az = static_cast<float>(at<int>(d, DOT_Z));
        const int links = (std::min)(6, at<int>(d, DOT_LINK_COUNT));
        for (int k = 0; k < links; ++k) {
            uint8_t* l = d + DOT_LINKS + k * DOT_LINK_SIZE;
            uint8_t* o = at<uint8_t*>(l, LINK_DOT);
            if (!o || o < d) continue;   // each link once
            const float bx = static_cast<float>(at<int>(o, DOT_X)), by = static_cast<float>(at<int>(o, DOT_Y)),
                        bz = static_cast<float>(at<int>(o, DOT_Z));
            const float ux = bx - ax, uy = (by - bz) - (ay - az);
            const float len2 = ux * ux + uy * uy;
            float t = len2 > 0 ? ((sx - ax) * ux + (sy - (ay - az)) * uy) / len2 : 0;
            t = (std::max)(0.0f, (std::min)(1.0f, t));
            const float px = ax + ux * t, py = (ay - az) + uy * t;
            const float dist = std::hypot(sx - px, sy - py);
            if (dist < 3 * reach) seen.push_back({d, o, dist});
            if (dist < best_d) {
                best_d = dist;
                best.found = true;
                best.x = ax + (bx - ax) * t;
                best.y = ay + (by - ay) * t;
                best.z = az + (bz - az) * t;
                best.direction = at<uint8_t>(l, LINK_DIRECTION);
                best.dot = t < 0.5f ? d : o;
                best.from = d;
                best.to = o;
                best.link = k;
                best.t = t;
                best.gap = dist;
            }
        }
    }
    for (const Seen& s : seen)
        if (best.found && s.a != best.from && s.a != best.to && s.b != best.from && s.b != best.to && s.d < best.next) best.next = s.d;
    return best;
}

// ---- along the track ----
//
// What the editor does to a train stays on the train's own track. A car's neighbour is the one met
// walking the rail links from its free end (rail_walk), never the nearest by the straight line, which
// may stand on a parallel track or one across. A walk goes on through a point only on a link that turns
// at most WALK_TURN from the way it came: a train turns sharper only by reversing, which neither a
// coupling nor a laid train does - so from a junction's stem it goes into either branch, but never from
// one branch back into the other, and at a crossing it keeps to its own line. (The editor's track has
// no switch state to follow: the engine's route search picks the branch when a train drives.) Placing,
// dragging and coupling lay the cars with the engine's own coupling (Engine_AttachToTrain: each car
// from the rear of the one before, along the links); before such a step is kept, lay_problem checks the
// result - every car on the rails, none folded back on itself or over another car (a dead end too short
// for the train: the engine turns the rails back there), none on a point the walk did not reach - and
// on a problem everything is put back as it was, with the reason in the status line.
constexpr int WALK_TURN = 0x30;
constexpr float CAR_FOLDED = 20, CAR_OVER = 24;   // a car's ends nearer than this: folded back; two cars' middles: one over the other

int angle_diff(int a, int b) {
    const int d = (a - b) & 255;
    return d > 128 ? 256 - d : d;
}

uint8_t* link_at(uint8_t* dot, int k) { return dot + DOT_LINKS + k * DOT_LINK_SIZE; }
int links_of(uint8_t* dot) { return dot ? (std::min)(6, at<int>(dot, DOT_LINK_COUNT)) : 0; }

// The rail points of a car: each end's point and the point its link leads to.
std::vector<uint8_t*> car_dots(uint8_t* c) {
    std::vector<uint8_t*> out;
    for (size_t e : {E_FRONT_DOT, E_REAR_DOT})
        if (uint8_t* d = at<uint8_t*>(c, e)) {
            out.push_back(d);
            if (uint8_t* t = link_dot(d, at<int>(c, e + POS_LINK))) out.push_back(t);
        }
    return out;
}

std::string dot_name(uint8_t* d) {
    return d ? ui_printf("%d,%d,%d", at<int>(d, DOT_X), at<int>(d, DOT_Y), at<int>(d, DOT_Z)) : std::string("-");
}

std::string car_dots_text(uint8_t* c) {
    std::string s;
    for (uint8_t* d : car_dots(c)) s += (s.empty() ? "" : " ") + dot_name(d);
    return s;
}

struct WalkStart {
    uint8_t* dot;   // the point reached
    int heading;    // the way the walk goes on from it
    float cost;     // the distance behind (in the links' measure, y 1.5 times)
};

struct WalkHit {
    uint8_t* car = nullptr;           // the nearest car of `others` met, nullptr none within reach
    float cost = 0;
    std::vector<uint8_t*> path;       // the points from the start to it
    std::vector<uint8_t*> walked;     // every point reached
};

// Walks the rails from the starts up to `reach`: the first car of `others` met (one of its points,
// car_dots), the nearest of all ways; a way stops at a car.
WalkHit rail_walk(const std::vector<WalkStart>& starts, float reach, const std::vector<uint8_t*>& others) {
    WalkHit hit;
    std::vector<std::pair<uint8_t*, uint8_t*>> owner;   // point -> car
    for (uint8_t* c : others)
        for (uint8_t* d : car_dots(c)) owner.push_back({d, c});
    auto car_at = [&](uint8_t* d) -> uint8_t* {
        for (const auto& p : owner)
            if (p.first == d) return p.second;
        return nullptr;
    };
    struct Node {
        uint8_t* dot;
        int heading;
        float cost;
        int parent;
    };
    std::vector<Node> nodes;
    std::vector<int> open;
    for (const WalkStart& s : starts)
        if (s.dot && s.cost <= reach) {
            nodes.push_back({s.dot, s.heading, s.cost, -1});
            open.push_back(static_cast<int>(nodes.size()) - 1);
        }
    std::vector<std::pair<uint8_t*, int>> done;   // (point, heading) reached
    while (!open.empty()) {
        auto it = std::min_element(open.begin(), open.end(), [&](int a, int b) { return nodes[a].cost < nodes[b].cost; });
        const int n = *it;
        open.erase(it);
        const Node node = nodes[n];
        if (std::find(done.begin(), done.end(), std::make_pair(node.dot, node.heading)) != done.end()) continue;
        done.push_back({node.dot, node.heading});
        if (std::find(hit.walked.begin(), hit.walked.end(), node.dot) == hit.walked.end()) hit.walked.push_back(node.dot);
        if (uint8_t* c = car_at(node.dot)) {
            if (!hit.car) {
                hit.car = c;
                hit.cost = node.cost;
                for (int k = n; k >= 0; k = nodes[k].parent) hit.path.insert(hit.path.begin(), nodes[k].dot);
            }
            continue;   // nothing past a car
        }
        for (int k = 0; k < links_of(node.dot); ++k) {
            uint8_t* l = link_at(node.dot, k);
            uint8_t* next = at<uint8_t*>(l, LINK_DOT);
            const int heading = at<uint8_t>(l, LINK_DIRECTION);
            const float cost = node.cost + static_cast<float>(at<int>(l, LINK_LENGTH));
            if (!next || angle_diff(heading, node.heading) > WALK_TURN || cost > reach) continue;
            nodes.push_back({next, heading, cost, n});
            open.push_back(static_cast<int>(nodes.size()) - 1);
        }
        if (nodes.size() > 4000) break;   // a guard: a walk of a few links
    }
    return hit;
}

// The two ways from a spot on a link: on through its `to` point and back through its `from` point.
std::vector<WalkStart> spot_starts(const TrackSpot& s) {
    if (!s.found || !s.from || !s.to) return {};
    uint8_t* l = link_at(s.from, s.link);
    const float length = static_cast<float>(at<int>(l, LINK_LENGTH));
    const int back = at<int>(l, 0x8);   // RailLink.backLink
    const int back_heading = back >= 0 && back < links_of(s.to) ? at<uint8_t>(link_at(s.to, back), LINK_DIRECTION)
                                                                 : (at<uint8_t>(l, LINK_DIRECTION) + 128) & 255;
    return {{s.to, at<uint8_t>(l, LINK_DIRECTION), (1 - s.t) * length}, {s.from, back_heading, s.t * length}};
}

// The way out of a car's free end, found by the places, not by which end is called front: the free end
// is the one farther from its neighbour in the train (a lone car: both, its front end first), and the
// walk goes on from the one of that end's two points (RailPos: the point and the one its link leads to)
// farther from the car's middle. (The engine's chain has each car's front end toward the car in front,
// Engine_AttachToTrain and Train_MoveCars, and the campaign's trains are laid so - but POLIGON's two
// trains have their cars the other way round, normalize_chain.) `front`: the train's head side (no car
// in front of it), for a lone car its front end.
struct EndStart {
    WalkStart start;
    bool front;
};

bool end_point(uint8_t* c, bool front, float& x, float& y, float& z) { return pos_point(c + (front ? E_FRONT_DOT : E_REAR_DOT), x, y, z); }

std::vector<EndStart> end_starts(uint8_t* c) {
    std::vector<EndStart> out;
    if (car_prev(c) && car_next(c)) return out;   // a car in the middle has no free end
    uint8_t* neighbour = car_next(c) ? car_next(c) : car_prev(c);
    float fx, fy, fz, rx, ry, rz;
    if (!end_point(c, true, fx, fy, fz) || !end_point(c, false, rx, ry, rz)) return out;
    const bool front_free = !neighbour || std::hypot(fx - at<float>(neighbour, O_X), fy - at<float>(neighbour, O_Y)) >
                                              std::hypot(rx - at<float>(neighbour, O_X), ry - at<float>(neighbour, O_Y));
    for (const bool front : {true, false}) {
        if (neighbour && front != front_free) continue;   // the end toward its neighbour
        uint8_t* pos = c + (front ? E_FRONT_DOT : E_REAR_DOT);
        uint8_t* d = at<uint8_t*>(pos, POS_DOT);
        const int k = at<int>(pos, POS_LINK);
        if (!d || k < 0 || k >= links_of(d)) continue;
        uint8_t* l = link_at(d, k);
        uint8_t* q = at<uint8_t*>(l, LINK_DOT);
        if (!q) continue;
        const float cx = at<float>(c, O_X), cy = at<float>(c, O_Y);
        const float to_d = std::hypot(at<int>(d, DOT_X) - cx, at<int>(d, DOT_Y) - cy);
        const float to_q = std::hypot(at<int>(q, DOT_X) - cx, at<int>(q, DOT_Y) - cy);
        const float length = static_cast<float>(at<int>(l, LINK_LENGTH)), distance = static_cast<float>(at<int>(pos, POS_DISTANCE));
        const bool head = neighbour ? car_prev(c) == nullptr : front;
        if (to_q >= to_d) {
            out.push_back({{q, at<uint8_t>(l, LINK_DIRECTION), (std::max)(0.0f, length - distance)}, head});
        } else {
            const int back = at<int>(l, 0x8);   // RailLink.backLink: from q back to d
            const int heading = back >= 0 && back < links_of(q) ? at<uint8_t>(link_at(q, back), LINK_DIRECTION)
                                                                : (at<uint8_t>(l, LINK_DIRECTION) + 128) & 255;
            out.push_back({{d, heading, (std::max)(0.0f, distance)}, head});
        }
    }
    return out;
}

// The engine's chain for every car of a train: a car whose front end is toward the car behind it (or
// its rear end toward the car in front) - POLIGON's trains are laid so - gets its two ends swapped and
// its "stands backwards" bit toggled: it stands and looks as before, and the engine's coupling
// (Engine_AttachToTrain: behind the last car's rear end) and driving (Train_MoveCars: each car's front
// at the rear of the one in front) find it as they expect. Before 2026-11-05 a car coupled to such a
// train was laid over its own cars. True when a car was changed.
bool normalize_chain(uint8_t* any) {
    bool changed = false;
    for (uint8_t* k : train_of(any)) {
        float fx, fy, fz, rx, ry, rz;
        if (!end_point(k, true, fx, fy, fz) || !end_point(k, false, rx, ry, rz)) continue;
        uint8_t* n = car_next(k) ? car_next(k) : car_prev(k);
        if (!n) continue;
        const float to_front = std::hypot(fx - at<float>(n, O_X), fy - at<float>(n, O_Y));
        const float to_rear = std::hypot(rx - at<float>(n, O_X), ry - at<float>(n, O_Y));
        const bool wrong = car_next(k) ? to_front < to_rear : to_rear < to_front;
        if (!wrong) continue;
        uint8_t ends[16];
        std::memcpy(ends, k + E_FRONT_DOT, sizeof ends);
        std::memcpy(k + E_FRONT_DOT, k + E_REAR_DOT, sizeof ends);
        std::memcpy(k + E_REAR_DOT, ends, sizeof ends);
        at<uint32_t>(k, E_FLAGS) ^= 1;
        car_call(ENGINE_UPDATE_POSITION, k);
        changed = true;
    }
    if (changed) patch::log("edit: the train of VID %d had cars the other way round in its chain - ends swapped, the looks kept", nvid_of(any));
    return changed;
}

// A car laid again near where it stood (coupled): facing the way it did, by its "stands backwards" bit.
void keep_facing(uint8_t* c, int direction) {
    car_call(ENGINE_UPDATE_POSITION, c);
    if (angle_diff(at<int>(c, O_DIRECTION), direction) > 64) {
        at<uint32_t>(c, E_FLAGS) ^= 1;
        car_call(ENGINE_UPDATE_POSITION, c);
    }
}

float center_distance(uint8_t* a, uint8_t* b) {
    return std::hypot(at<float>(a, O_X) - at<float>(b, O_X), at<float>(a, O_Y) - at<float>(b, O_Y));
}

// Why the cars of `train`, just laid, cannot stay so (an empty text: they can): a car off the rails, a car
// folded back on itself or standing over another of its train (the track from there too short: a dead
// end), over a car of another train, or on a point outside `allowed` (when it is not empty: the points
// the walk along the track reached).
UiText lay_problem(const std::vector<uint8_t*>& train, const std::vector<uint8_t*>& allowed) {
    for (size_t i = 0; i < train.size(); ++i) {
        uint8_t* c = train[i];
        float fx, fy, fz, rx, ry, rz;
        if (!link_dot(at<uint8_t*>(c, E_FRONT_DOT), at<int>(c, E_FRONT_DOT + POS_LINK)) ||
            !link_dot(at<uint8_t*>(c, E_REAR_DOT), at<int>(c, E_REAR_DOT + POS_LINK)) || !pos_point(c + E_FRONT_DOT, fx, fy, fz) ||
            !pos_point(c + E_REAR_DOT, rx, ry, rz))
            return {"WhyLayOff", "a car would stand off the rails"};
        if (std::hypot(std::hypot(fx - rx, fy - ry), fz - rz) < CAR_FOLDED)
            return {"WhyLayShort", "the track from there is too short for the train (a dead end)"};
        for (size_t j = 0; j < i; ++j)
            if (center_distance(c, train[j]) < CAR_OVER) return {"WhyLayShort", "the track from there is too short for the train (a dead end)"};
        if (!allowed.empty())
            for (uint8_t* d : car_dots(c))
                if (std::find(allowed.begin(), allowed.end(), d) == allowed.end())
                    return {"WhyLayBranch", "a car would go onto another track or branch"};
    }
    for (uint8_t* k : all_cars())
        if (std::find(train.begin(), train.end(), k) == train.end())
            for (uint8_t* c : train)
                if (center_distance(c, k) < CAR_OVER) return {"WhyLayTaken", "another train stands there"};
    return {};
}

void restore_states(const std::vector<uint8_t*>& objects, const std::vector<State>& before) {
    for (size_t i = 0; i < objects.size(); ++i) apply(objects[i], before[i]);
}

int turn_toward(int direction, int toward) {   // direction or its opposite, whichever is nearer to `toward`
    const int d = (direction - toward + 256) & 255;
    return d > 64 && d < 192 ? (direction + 128) & 255 : direction;
}

bool is_end(uint8_t* c) { return !car_prev(c) || !car_next(c); }

// Where a new car would go: on the track under the cursor, coupled to a train's free end nearby.
struct CarPlan {
    bool ok = false;
    UiText why;
    TrackSpot spot;
    int direction = 0;
    uint8_t* couple_to = nullptr;
    float couple_cost = 0;             // along the rails
    std::vector<uint8_t*> path;        // the points from the spot to it
};

// The car under the cursor goes onto the link nearest to it (track_spot) - where two tracks are within
// reach, the nearer one -, and couples to the free end of the train met first along the rails from
// there either way within COUPLE_REACH (rail_walk; before 2026-11-05 the nearest end by the straight
// line, which could be a train on a parallel track: the new car was then laid over there). A car of a
// train standing on the same link (its points) in the way refuses the spot; one on another track does not.
CarPlan plan_car(POINT mouse) {
    CarPlan p;
    uint8_t* w = world();
    p.spot = track_spot(at<float>(w, W_CAMERA_X) + mouse.x, at<float>(w, W_CAMERA_Y) + mouse.y, CAR_REACH);
    if (!p.spot.found) {
        p.why = {"WhyCarTrack", "a car stands on the rails - no track under the cursor"};
        return p;
    }
    p.direction = (p.spot.direction + (g_place_direction >= 128 ? 128 : 0)) & 255;
    if (factory_door(vid_by_number(place_nvid()), p.spot.x, p.spot.y, nullptr)) {   // Depo_ReleaseUnit would delete it
        p.why = {"PlaceDoor", "the factory's door - the factory deletes what stands there when it builds a unit"};
        return p;
    }
    const std::vector<uint8_t*> cars = all_cars();
    for (uint8_t* c : cars) {
        const float d = std::hypot(at<float>(c, O_X) - p.spot.x, at<float>(c, O_Y) - p.spot.y);
        const std::vector<uint8_t*> dots = car_dots(c);
        const bool same_link = std::find(dots.begin(), dots.end(), p.spot.from) != dots.end() ||
                               std::find(dots.begin(), dots.end(), p.spot.to) != dots.end();
        if (d < CAR_OVERLAP && same_link && !is_end(c)) {
            p.why = {"WhyCarTaken", "a car of a train stands here"};
            return p;
        }
    }
    const WalkHit hit = rail_walk(spot_starts(p.spot), COUPLE_REACH, cars);
    if (hit.car && is_end(hit.car)) {
        p.couple_to = hit.car;
        p.couple_cost = hit.cost;
        p.path = hit.path;
    }
    p.ok = true;
    return p;
}

void unlink_car(uint8_t* c);

// A car just made or moved onto a spot of the track (Engine_PutOnRails takes the rail point nearest to
// it in 3D, which beside a crossing or a close parallel track may be the other track's): on the spot's
// track, else put again nearer to the spot's nearer point. False when it does not get there.
bool keep_on_spot(uint8_t* c, const TrackSpot& s, int direction) {
    std::vector<uint8_t*> around = rail_walk(spot_starts(s), 80, {}).walked;
    around.push_back(s.from);
    around.push_back(s.to);
    auto on_spot = [&] {
        for (uint8_t* d : car_dots(c))
            if (std::find(around.begin(), around.end(), d) == around.end()) return false;
        return !car_dots(c).empty();
    };
    if (on_spot()) return true;
    patch::log("edit: VID %d put on the rails at %s, off the spot's track (%s - %s) - put again", nvid_of(c), car_dots_text(c).c_str(),
               dot_name(s.from).c_str(), dot_name(s.to).c_str());
    for (const float toward : {0.25f, 0.1f, 0.02f}) {   // nearer and nearer to the spot's nearer point
        const float k = s.t < 0.5f ? toward : 1 - toward;
        const float x = at<int>(s.from, DOT_X) + (at<int>(s.to, DOT_X) - at<int>(s.from, DOT_X)) * k;
        const float y = at<int>(s.from, DOT_Y) + (at<int>(s.to, DOT_Y) - at<int>(s.from, DOT_Y)) * k;
        const float z = at<int>(s.from, DOT_Z) + (at<int>(s.to, DOT_Z) - at<int>(s.from, DOT_Z)) * k;
        car_call(ENGINE_LEAVE_DOTS, c);
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(c, nullptr, x, y, z);
        set_direction(c, direction);
        car_call(ENGINE_PUT_ON_RAILS, c);
        unlink_car(c);
        if (on_spot()) return true;
    }
    patch::log("edit: VID %d stays off the spot's track (%s)", nvid_of(c), car_dots_text(c).c_str());
    return false;
}

// ---- wrecks on the track ----
//
// The wrecks of the palette's Wrecks group that are objects - the burnt carts and cars 13, 94, 57, 22
// and 92 - stand on the track in the missions (42 of their 45: 0-40 px from a rail's middle, 6-8
// above the rail - 3 below its points -, turned along it). So one placed or dragged within CAR_REACH
// of a rail link on the screen goes onto the link nearest to the cursor, along it (R turns it round),
// and elsewhere it stays where it is put, as before. The decal wrecks (93, 96, 98) are painted into
// the ground in play and the missions keep them off the track: they are not snapped. In play a
// wreck does not stop a train - its moveMask (0x17) has no bit of the cars' (0x8) -, the train runs
// it over: Train_MoveCars gives 5 damage to what has VID flag 0x4000 in its first car's box, and the
// wrecks have it (flags 0x4040) and 5-7 hp, so the first train that passes crushes it.
constexpr int WRECKS[] = {13, 94, 57, 22, 92};
constexpr float WRECK_BELOW_POINTS = 3;

bool wreck_vid(int nvid) { return std::find(std::begin(WRECKS), std::end(WRECKS), nvid) != std::end(WRECKS); }

// The place of a wreck of `nvid` on the track near the screen point (sx, sy), facing the way of the
// link nearer to `toward` (its direction or the opposite one); false when it is not near a rail.
bool wreck_spot(int nvid, float sx, float sy, int toward, float& x, float& y, float& z, int& direction) {
    if (!wreck_vid(nvid)) return false;
    const TrackSpot spot = track_spot(sx, sy, CAR_REACH);
    if (!spot.found) return false;
    uint8_t* v = vid_by_number(nvid);
    const int step = 256 / (std::max)(1, v ? at<int>(v, V_ND_DIR) : 32);
    x = spot.x;
    y = spot.y;
    z = spot.z - WRECK_BELOW_POINTS;
    direction = ((turn_toward(spot.direction, toward) + step / 2) / step * step) & 255;
    return true;
}

// A wreck standing on the track (where wreck_spot puts it, give or take a pixel).
bool wreck_on_track(uint8_t* o) {
    float x, y, z;
    int direction;
    return wreck_spot(nvid_of(o), at<float>(o, O_X), at<float>(o, O_Y) - at<float>(o, O_Z), at<int>(o, O_DIRECTION), x, y, z,
                      direction) &&
           std::hypot(x - at<float>(o, O_X), y - at<float>(o, O_Y)) < 2 && std::fabs(z - at<float>(o, O_Z)) < 2;
}

// Takes a car out of its train (its neighbours' couplings too).
void unlink_car(uint8_t* c) {
    if (uint8_t* p = car_prev(c))
        if (car_next(p) == c) car_next(p) = nullptr;
    if (uint8_t* n = car_next(c))
        if (car_prev(n) == c) car_prev(n) = nullptr;
    car_prev(c) = car_next(c) = nullptr;
}

// Couples a single car behind the end of `train_car`'s train nearer to it (Engine_AttachToTrain),
// after moving it to that end - so the train is turned round only when its front is that end.
void attach_car(uint8_t* c, uint8_t* train_car, bool at_front) {
    const std::vector<uint8_t*> train = train_of(train_car);
    float x, y, z;
    if (at_front ? pos_point(train.front() + E_FRONT_DOT, x, y, z) : pos_point(train.back() + E_REAR_DOT, x, y, z))
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(c, nullptr, x, y, z);
    reinterpret_cast<EngineWith_t>(ENGINE_ATTACH)(c, nullptr, train_car);
}

void occupy_all() {
    for (uint8_t* c : all_cars()) car_call(ENGINE_OCCUPY_DOTS, c);
}

void commit_cars(const UiText& what, const std::vector<uint8_t*>& cars, const std::vector<State>& before,
                 uint8_t* made = nullptr) {
    std::vector<uint8_t*> objects = cars;
    std::vector<State> was = before;
    if (made) {
        objects.push_back(made);
        State none = state_of(made);
        none.present = false;
        was.push_back(none);
    }
    commit(what, objects, was);
}

uint8_t* create(int nvid, float x, float y, float z, int direction, int army);

void place_car(POINT mouse) {
    const int nvid = place_nvid();
    const CarPlan p = plan_car(mouse);
    if (!p.ok) {
        MESSAGE("MsgLabelReason", "%s: %s", place_label(), p.why.get());
        return;
    }
    const std::vector<uint8_t*> cars = all_cars();
    const std::vector<State> before = states(cars);
    for (uint8_t* c : cars) car_call(ENGINE_LEAVE_DOTS, c);   // Engine_PutOnRails couples only where it is told
    uint8_t* o = create(nvid, p.spot.x, p.spot.y, p.spot.z, p.direction, place_army());
    if (!o) {
        occupy_all();
        MESSAGE("MsgNotCreated", "VID %d could not be created", nvid);
        return;
    }
    unlink_car(o);
    if (!keep_on_spot(o, p.spot, p.direction)) {
        car_call(ENGINE_LEAVE_DOTS, o);
        act(o, ACT_UNDO_REMOVE);   // taken away as a deletion does it, not kept in the history
        occupy_all();
        MESSAGE("MsgCarOffTrack", "%s: the car does not stay on this track here (a crossing too close) - not placed", place_label());
        return;
    }
    patch::log("edit: car VID %d placed on the link %s - %s (%.1f px from the cursor, the next link apart %.1f px): %s", nvid,
               dot_name(p.spot.from).c_str(), dot_name(p.spot.to).c_str(), p.spot.gap, p.spot.next, car_dots_text(o).c_str());
    UiText refused;
    if (p.couple_to) {
        const std::vector<uint8_t*> others = train_of(p.couple_to);
        const std::vector<State> was = states(others);
        const State alone = state_of(o);
        normalize_chain(p.couple_to);
        const std::vector<uint8_t*> train = train_of(p.couple_to);
        const bool at_front = p.couple_to == train.front() &&
                              (train.size() > 1 || [&] {   // a single car: the end of it nearer to the new one
                                  float fx, fy, fz, rx, ry, rz;
                                  return pos_point(p.couple_to + E_FRONT_DOT, fx, fy, fz) &&
                                         pos_point(p.couple_to + E_REAR_DOT, rx, ry, rz) &&
                                         std::hypot(fx - p.spot.x, fy - p.spot.y) < std::hypot(rx - p.spot.x, ry - p.spot.y);
                              }());
        attach_car(o, p.couple_to, at_front);
        keep_facing(o, p.direction);
        std::vector<uint8_t*> allowed = p.path;
        for (uint8_t* k : others)
            for (uint8_t* d : car_dots(k)) allowed.push_back(d);
        for (uint8_t* d : rail_walk(spot_starts(p.spot), 80, {}).walked) allowed.push_back(d);
        allowed.push_back(p.spot.from);
        allowed.push_back(p.spot.to);
        const UiText why = lay_problem(train_of(o), allowed);
        if (why.english[0]) {   // left standing where it was put, alone
            patch::log("edit: car VID %d not coupled to VID %d (%.0f px along the rails): %s", nvid, nvid_of(p.couple_to), p.couple_cost,
                       why.english);
            restore_states(others, was);
            apply(o, alone);
            refused = why;
        } else {
            patch::log("edit: car VID %d coupled to VID %d, %.0f px along the rails: %s", nvid, nvid_of(p.couple_to), p.couple_cost,
                       car_dots_text(o).c_str());
            if (army_of(o) != army_of(p.couple_to)) act(o, ACT_SET_ARMY, army_of(p.couple_to));
        }
    }
    occupy_all();
    commit_cars({"OpCar", "car"}, cars, before, o);
    g_selection = group_of(o);
    const size_t length = train_of(o).size();
    if (refused.english[0]) MESSAGE("MsgCarNotCoupled", "placed VID %d alone - not coupled: %s", nvid, refused.get());
    else
        MESSAGE("MsgCarPlaced", "placed VID %d at %.0f,%.0f direction %d army %d - a train of %u", nvid, at<float>(o, O_X),
                at<float>(o, O_Y), at<int>(o, O_DIRECTION), army_of(o), static_cast<unsigned>(length));
    if (is_marker(o)) message_by([] { return std::string(pirate_engine_note()); });
}

// U: the coupling in front of the car comes apart - the car and the cars behind it become a train of
// their own; Shift+U (`behind`): the coupling behind it - the car and the cars in front of it stay, the
// rest behind it is the new train. Nothing is laid again: every car keeps its ends on the rails where
// they are (the log says so). The first car of a train has no coupling in front, the last none behind.
void uncouple(uint8_t* c, bool behind) {
    if (!is_car(c) || (behind ? !car_next(c) : !car_prev(c))) {
        if (behind) MESSAGE("MsgUncoupleLast", "Shift+U uncouples the cars behind this one - it is the last of its train");
        else MESSAGE("MsgUncoupleFirst", "U uncouples a car from the car in front - this one is the first of its train");
        return;
    }
    const std::vector<uint8_t*> cars = all_cars();
    const std::vector<State> before = states(cars);
    uint8_t* front = behind ? c : car_prev(c);   // the coupling between these two comes apart
    uint8_t* back = behind ? car_next(c) : c;
    car_next(front) = nullptr;
    car_prev(back) = nullptr;
    occupy_all();
    commit_cars({"OpUncouple", "uncouple"}, cars, before);
    g_selection = group_of(c);
    bool kept = true;
    for (size_t i = 0; i < cars.size(); ++i)
        kept &= std::memcmp(cars[i] + E_FRONT_DOT, before[i].front, sizeof before[i].front) == 0 &&
                std::memcmp(cars[i] + E_REAR_DOT, before[i].rear, sizeof before[i].rear) == 0 &&
                at<float>(cars[i], O_X) == before[i].x && at<float>(cars[i], O_Y) == before[i].y &&
                at<int>(cars[i], O_DIRECTION) == before[i].direction;
    const unsigned ahead = static_cast<unsigned>(train_of(front).size()), rest = static_cast<unsigned>(train_of(back).size());
    patch::log("edit: uncoupled %s VID %d (between VID %d and VID %d): trains of %u and %u cars, every car's place and ends %s",
               behind ? "behind" : "in front of", nvid_of(c), nvid_of(front), nvid_of(back), ahead, rest, kept ? "kept" : "MOVED");
    if (behind) MESSAGE("MsgUncoupledBehind", "uncoupled behind the car: this car in a train of %u, a train of %u cars behind", ahead, rest);
    else MESSAGE("MsgUncoupled", "uncoupled in front of the car: a train of %u cars ahead, this car in a train of %u", ahead, rest);
}

// The other train C couples to: the free end met first walking the rails from a free end of the car
// within COUPLE_REACH (rail_walk) - a train on a parallel track or across is not reached; nullptr when
// none is. `front`: met from the car's front end; `path`: the points walked to it.
uint8_t* coupling_partner(uint8_t* c, bool* front, float* cost, std::vector<uint8_t*>* path) {
    if (!is_car(c) || !is_end(c)) return nullptr;
    const std::vector<uint8_t*> own = train_of(c);
    std::vector<uint8_t*> others;
    for (uint8_t* k : all_cars())
        if (std::find(own.begin(), own.end(), k) == own.end()) others.push_back(k);
    uint8_t* best = nullptr;
    float best_cost = 0;
    for (const EndStart& st : end_starts(c)) {
        const WalkHit hit = rail_walk({st.start}, COUPLE_REACH, others);
        if (hit.car && is_end(hit.car) && (!best || hit.cost < best_cost)) {
            best = hit.car;
            best_cost = hit.cost;
            if (front) *front = st.front;
            if (cost) *cost = hit.cost;
            if (path) *path = hit.path;
        }
    }
    return best;
}

uint8_t* coupling_partner(uint8_t* c) { return coupling_partner(c, nullptr, nullptr, nullptr); }

// The nearest free end of another train by the straight line (only for the log: what the old rule
// would have coupled).
uint8_t* nearest_end_by_line(uint8_t* c, float& d) {
    const std::vector<uint8_t*> own = train_of(c);
    uint8_t* best = nullptr;
    d = 1e9f;
    for (uint8_t* k : all_cars())
        if (is_end(k) && std::find(own.begin(), own.end(), k) == own.end() && center_distance(k, c) < d) {
            d = center_distance(k, c);
            best = k;
        }
    return best;
}

void couple(uint8_t* c) {
    bool from_front = false;
    float cost = 0;
    std::vector<uint8_t*> path;
    uint8_t* e = coupling_partner(c, &from_front, &cost, &path);
    if (!e) {
        float d = 0;
        uint8_t* line = is_car(c) ? nearest_end_by_line(c, d) : nullptr;
        patch::log("edit: couple VID %d: no free end along the rails within %d px (by the straight line: %s %.0f px)", nvid_of(c),
                   static_cast<int>(COUPLE_REACH), line ? ui_printf("VID %d", nvid_of(line)).c_str() : "none", line ? d : 0.0f);
        MESSAGE("MsgNoPartner", "C couples an end car to the end of another train along the track within %d px - none here",
                static_cast<int>(COUPLE_REACH));
        return;
    }
    const std::vector<uint8_t*> cars = all_cars();
    const std::vector<State> before = states(cars);
    std::vector<uint8_t*> other = train_of(e);
    if (other.front() != e) std::reverse(other.begin(), other.end());   // from the end that couples
    const std::vector<uint8_t*> own = train_of(c);
    std::vector<uint8_t*> allowed = path;   // the points the other train may take: the way to it, its own, ours
    for (uint8_t* k : cars)
        for (uint8_t* d : car_dots(k)) allowed.push_back(d);
    const bool at_front = c == own.front() && from_front;
    normalize_chain(c);
    std::vector<int> facing;
    for (uint8_t* k : other) facing.push_back(at<int>(k, O_DIRECTION));
    for (uint8_t* k : cars) car_call(ENGINE_LEAVE_DOTS, k);
    for (uint8_t* k : other) car_prev(k) = car_next(k) = nullptr;
    for (size_t i = 0; i < other.size(); ++i) {
        attach_car(other[i], c, i == 0 && at_front);
        keep_facing(other[i], facing[i]);
    }
    const UiText why = lay_problem(train_of(c), allowed);
    if (why.english[0]) {
        restore_states(cars, before);
        occupy_all();
        patch::log("edit: couple VID %d to VID %d (%.0f px along the rails) refused: %s", nvid_of(c), nvid_of(e), cost, why.english);
        MESSAGE("MsgCoupleRefused", "C: the trains are not coupled - %s", why.get());
        return;
    }
    for (uint8_t* k : other)
        if (army_of(k) != army_of(c)) act(k, ACT_SET_ARMY, army_of(c));
    occupy_all();
    commit_cars({"OpCouple", "couple"}, cars, before);
    g_selection = group_of(c);
    std::string laid;
    for (uint8_t* k : other) laid += ui_printf(" [%d: %s]", nvid_of(k), car_dots_text(k).c_str());
    patch::log("edit: coupled VID %d (its %s end) to VID %d, %.0f px along the rails: a train of %u;%s", nvid_of(c),
               from_front ? "front" : "rear", nvid_of(e), cost, static_cast<unsigned>(train_of(c).size()), laid.c_str());
    MESSAGE("MsgCoupled", "coupled: a train of %u cars", static_cast<unsigned>(train_of(c).size()));
}

// The rail points every car of a train stands on, for the log ("the same" after a turn).
std::string train_dots(uint8_t* c) {
    std::vector<std::string> all;
    for (uint8_t* k : train_of(c))
        for (uint8_t* d : car_dots(k)) all.push_back(dot_name(d));
    std::sort(all.begin(), all.end());
    all.erase(std::unique(all.begin(), all.end()), all.end());
    std::string s;
    for (const std::string& d : all) s += (s.empty() ? "" : " ") + d;
    return s;
}

// R: the train turns round where it stands - Train_Reverse swaps every car's ends (and the chain), so no
// car leaves its rails: nothing is laid again, a double track or a junction beside it is not touched.
void reverse_train(uint8_t* c) {
    // the cars and their guns (a gun cart's turret is its linked object, made with it: not in the map),
    // so one step of the history turns them back too
    std::vector<uint8_t*> cars = all_cars();
    std::vector<uint8_t*> guns;
    for (uint8_t* k : train_of(c))
        if (uint8_t* g = at<uint8_t*>(k, O_LINK))
            if (!removed(g)) guns.push_back(g);
    cars.insert(cars.end(), guns.begin(), guns.end());
    const std::vector<State> before = states(cars);
    const std::string dots_before = train_dots(c);
    normalize_chain(c);
    car_call(ENGINE_LEAVE_DOTS, c);
    // Train_Reverse only swaps the train's head: it toggles each car's "stands backwards" flag, so
    // every car still faces the way it did - taken back, the cars really turn round (a lone car too)
    car_call(TRAIN_REVERSE, c);
    for (uint8_t* k : train_of(c)) at<uint32_t>(k, E_FLAGS) ^= 1;
    for (uint8_t* k : train_of(c)) car_call(ENGINE_UPDATE_POSITION, k);
    for (uint8_t* g : guns)   // each gun half a turn with its car: aimed the same way along it
        reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(g, nullptr, (at<int>(g, O_DIRECTION) + 128) & 255);
    occupy_all();
    commit_cars({"OpReverse", "turn round"}, cars, before);
    g_selection = group_of(c);
    std::string turned;
    for (uint8_t* k : train_of(c)) {
        uint8_t* g = at<uint8_t*>(k, O_LINK);
        turned += ui_printf(" %d:%d", nvid_of(k), at<int>(k, O_DIRECTION)) + (g ? ui_printf("/gun %d", at<int>(g, O_DIRECTION)) : "");
    }
    const std::string dots_after = train_dots(c);
    patch::log("edit: turned round -%s; rail points %s (%s)", turned.c_str(), dots_after == dots_before ? "the same" : "CHANGED",
               dots_after.c_str());
    MESSAGE("MsgReversed", "the train is turned round: VID %d first", nvid_of(train_of(c).front()));
}

// E: one car turns round in its place of the train - coupled between the same neighbours, its ends on
// the same rails (the chain's order is the engine's: each car's front at the rear of the one in front,
// Train_MoveCars), only facing the other way: its "stands backwards" bit (Engine.engineFlags bit 0, as
// Engine_AttachToTrain sets it for a car coupled facing the other way) toggled and Engine_UpdatePosition
// turning it; its gun half a turn with it. A map keeps it: the car's direction is saved, and the load
// sets the bit again from it (Engine ACT_RESTORE: the direction against its front link's). A lone car
// is its whole train: E turns it as R does.
void turn_car(uint8_t* c) {
    if (!car_prev(c) && !car_next(c)) {
        reverse_train(c);
        return;
    }
    std::vector<uint8_t*> cars = all_cars();
    uint8_t* g = at<uint8_t*>(c, O_LINK);
    if (g && removed(g)) g = nullptr;
    if (g) cars.push_back(g);
    const std::vector<State> before = states(cars);
    const std::string dots_before = train_dots(c);
    normalize_chain(c);
    const int was = at<int>(c, O_DIRECTION);
    at<uint32_t>(c, E_FLAGS) ^= 1;
    car_call(ENGINE_UPDATE_POSITION, c);
    if (g) reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(g, nullptr, (at<int>(g, O_DIRECTION) + 128) & 255);
    occupy_all();
    commit_cars({"OpTurnCar", "turn car"}, cars, before);
    g_selection = group_of(c);
    const std::vector<uint8_t*> train = train_of(c);
    const size_t place = std::find(train.begin(), train.end(), c) - train.begin() + 1;
    patch::log("edit: turned car VID %d, %u of %u (between %d and %d): direction %d -> %d, backwards %u%s; rail points %s", nvid_of(c),
               static_cast<unsigned>(place), static_cast<unsigned>(train.size()), car_prev(c) ? nvid_of(car_prev(c)) : -1,
               car_next(c) ? nvid_of(car_next(c)) : -1, was, at<int>(c, O_DIRECTION), at<uint32_t>(c, E_FLAGS) & 1,
               g ? ui_printf(", gun %d", at<int>(g, O_DIRECTION)).c_str() : "", train_dots(c) == dots_before ? "the same" : "CHANGED");
    MESSAGE("MsgCarTurned", "the car is turned round in its train: VID %d, car %u of %u", nvid_of(c), static_cast<unsigned>(place),
            static_cast<unsigned>(train.size()));
}

// The train of `c` laid again along the track with `c` at the spot under the screen point (track_spot:
// the link nearest to it - where two tracks are within reach, the nearer one), the cars behind it after
// it and the ones in front of it before it, in their order, each facing as it did in the train. The
// cars are laid from `c` along the links (Engine_AttachToTrain), so the train keeps to the spot's track;
// it is kept only when lay_problem finds nothing (every car on a point the walk from the spot reaches,
// none folded back at a dead end, none over another train), else every car is put back where it was and
// `why` says why. False (nothing changed) then and off the track.
bool move_train(uint8_t* c, float sx, float sy, UiText* why = nullptr) {
    const TrackSpot spot = track_spot(sx, sy, CAR_REACH);
    if (!spot.found) {
        if (why) *why = {"WhyLayNoTrack", "no track where the car was dropped"};
        return false;
    }
    const std::vector<uint8_t*> cars = all_cars();
    const std::vector<State> before = states(cars);
    const std::vector<uint8_t*> train = train_of(c);
    const size_t k = std::find(train.begin(), train.end(), c) - train.begin();
    std::vector<uint32_t> backwards;   // each car's way in the train
    for (uint8_t* t : train) backwards.push_back(at<uint32_t>(t, E_FLAGS) & 1);
    // the way along the train at `c` (its facing, less its own backwards bit)
    const int along = (at<int>(c, O_DIRECTION) + (backwards[k] ? 128 : 0)) & 255;
    for (uint8_t* t : cars) car_call(ENGINE_LEAVE_DOTS, t);   // Engine_PutOnRails couples to no car standing there
    for (uint8_t* t : train) {
        car_prev(t) = car_next(t) = nullptr;
        at<uint32_t>(t, E_FLAGS) &= ~1u;
    }
    const int direction = turn_toward(spot.direction, along);
    reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(c, nullptr, spot.x, spot.y, spot.z);
    set_direction(c, direction);
    car_call(ENGINE_PUT_ON_RAILS, c);
    unlink_car(c);   // not coupled to whatever stands there
    UiText problem;
    if (!keep_on_spot(c, spot, direction)) problem = {"WhyLayOff", "a car would stand off the rails"};
    if (!problem.english[0]) {
        for (size_t i = k + 1; i < train.size(); ++i) attach_car(train[i], c, false);
        for (size_t i = k; i-- > 0;) attach_car(train[i], c, i + 1 == k);   // the first one at the front, then behind
        if (train_of(c).front() != train.front()) car_call(TRAIN_REVERSE, c);   // the order it had
        for (size_t i = 0; i < train.size(); ++i) at<uint32_t>(train[i], E_FLAGS) = (at<uint32_t>(train[i], E_FLAGS) & ~1u) | backwards[i];
        for (uint8_t* t : train_of(c)) car_call(ENGINE_UPDATE_POSITION, t);
        std::vector<uint8_t*> allowed = rail_walk(spot_starts(spot), 60.0f * static_cast<float>(train.size()) + 80, {}).walked;
        allowed.push_back(spot.from);
        allowed.push_back(spot.to);
        problem = train_of(c).size() != train.size() ? UiText{"WhyLayOff", "a car would stand off the rails"} : lay_problem(train, allowed);
    }
    std::string laid;
    for (uint8_t* t : train) laid += ui_printf(" [%d: %s]", nvid_of(t), car_dots_text(t).c_str());
    patch::log("edit: move train of %u (VID %d, car %u) to the link %s - %s, %.1f px from the cursor (the next link apart %.1f px): %s;%s",
               static_cast<unsigned>(train.size()), nvid_of(c), static_cast<unsigned>(k + 1), dot_name(spot.from).c_str(),
               dot_name(spot.to).c_str(), spot.gap, spot.next, problem.english[0] ? problem.english : "laid", laid.c_str());
    if (problem.english[0]) {
        restore_states(cars, before);
        occupy_all();
        if (why) *why = problem;
        return false;
    }
    occupy_all();
    return true;
}

std::string order_problem(uint8_t* car, int task, int x, int y);   // the trains' orders and the one-way lines, below
bool train_order(uint8_t* c, Order& out);   // below

// The train's patrol: kept in its first car, to the rail point under the cursor.
uint8_t* g_patrol_train = nullptr;   // a car whose train gets the next click's point
int g_order_task = TASK_PATROL;      // and the order it gets

// The train's order: `task` (0 none; the attack needs no point), its point the rail point at the
// screen point sx, sy.
void set_train_order(uint8_t* c, int task, float sx, float sy) {
    Order order{task, 0, 0, 0};
    if (task == TASK_TARGET) {   // the object under the cursor: a unit of another army (a host's first gun)
        uint8_t* t = pick(sx, sy);
        if (t && !guns_on(t).empty() && guns_on(t)[0]) t = guns_on(t)[0];
        if (!t || at<int>(vid_of(t), V_MAX_HP) <= 0 || army_of(t) == army_of(c)) {
            MESSAGE("MsgTargetNone", "target: click a unit or building of another army (a gun of a fort)");
            return;
        }
        order.x = static_cast<int>(std::lround(at<float>(t, O_X)));
        order.y = static_cast<int>(std::lround(at<float>(t, O_Y) - at<float>(t, O_Z)));
        order.z = static_cast<int>(std::lround(at<float>(t, O_Z)));
        order.target = nvid_of(t);
    } else if (task == TASK_AREA && !track_spot(sx, sy, CAR_REACH).found) {   // the watched area: any point of the map
        uint8_t* w = world();
        float x = 0, y = 0, z = 0;
        map_point({static_cast<LONG>(std::lround(sx - at<float>(w, W_CAMERA_X))), static_cast<LONG>(std::lround(sy - at<float>(w, W_CAMERA_Y)))},
                  vid_of(c), x, y, z);
        order.x = static_cast<int>(std::lround(x));
        order.y = static_cast<int>(std::lround(y - z));
        order.z = static_cast<int>(std::lround(z));
    } else if (task && task != TASK_ATTACK) {
        const TrackSpot spot = track_spot(sx, sy, CAR_REACH);
        if (!spot.found || !spot.dot) {
            MESSAGE("MsgPatrolTrack", "patrol: click a point of the track");
            return;
        }
        order.x = at<int>(spot.dot, DOT_X);
        order.y = at<int>(spot.dot, DOT_Y) - at<int>(spot.dot, DOT_Z);
        order.z = at<int>(spot.dot, DOT_Z);
    }
    Order old;
    if (train_order(c, old)) {   // the new order keeps whether the train is built again, and its start
        order.rebuild = old.rebuild;
        order.rebuild_wait = old.rebuild_wait;
        order.wait = old.wait;
        order.radius = old.radius;
        order.chase = old.chase;
    }
    const std::vector<uint8_t*> cars = all_cars();
    const std::vector<State> before = states(cars);
    for (uint8_t* k : train_of(c)) set_order(k, false, {});
    if (task) set_order(train_of(c).front(), true, order);
    commit_cars({"OpPatrol", "patrol"}, cars, before);
    g_selection = group_of(c);
    if (task == TASK_PATROL) MESSAGE("MsgPatrol", "patrol: the train goes to and fro between where it stands and %d,%d", order.x, order.y);
    else if (task == TASK_DRIVE) MESSAGE("MsgOrderDrive", "orders: the train drives to %d,%d at the start", order.x, order.y);
    else if (task == TASK_GUARD && army_of(c) == 1) MESSAGE("MsgOrderGuard", "orders: the enemy's AI keeps the train at %d,%d", order.x, order.y);
    else if (task == TASK_GUARD) MESSAGE("MsgOrderGuardOwn", "orders: the train guards %d,%d - it takes a hostile train within 150 px and comes back", order.x, order.y);
    else if (task == TASK_ATTACK && army_of(c) == 1) MESSAGE("MsgOrderAttack", "orders: the enemy's AI sends the train to attack");
    else if (task == TASK_ATTACK) MESSAGE("MsgOrderHunt", "orders: the train hunts the nearest hostile train, one after another");
    else if (task == TASK_AREA)
        MESSAGE("MsgOrderArea", "orders: the train stays where it stands and defends the area of %d px round %d,%d", order.radius, order.x, order.y);
    else if (task == TASK_TARGET)
        MESSAGE("MsgOrderTarget", "orders: the train attacks %s (VID %d) at %d,%d", object_name(order.target) ? object_name(order.target) : "",
                order.target, order.x, order.y);
    else MESSAGE("MsgPatrolNone", "patrol: none");
    if (task && task != TASK_TARGET) {
        const std::string problem = order_problem(c, task, order.x, order.y);
        if (!problem.empty()) MESSAGE("MsgOrderWarn", "orders: %s", problem.c_str());
    }
    int patrols, posts, start, queue;
    mission_ai_use(patrols, posts, start, queue);
    if (army_of(c) == 1 && mission_arrivals().on &&
        ((task == TASK_PATROL && patrols > 10) || (task == TASK_GUARD && posts > 10)))
        MESSAGE("MsgOrderOver", "orders: over 10 patrols or posts - the AI makes the rest attack");
}

void set_train_patrol(uint8_t* c, bool on, float sx, float sy) { set_train_order(c, on ? g_order_task : 0, sx, sy); }

// The train's order, if it has one.
bool train_order(uint8_t* c, Order& out) {
    for (uint8_t* k : train_of(c))
        if (order_of(k, out)) return true;
    return false;
}

bool train_patrol(uint8_t* c, int& x, int& y) {
    Order o;
    if (!train_order(c, o) || o.task == TASK_ATTACK) return false;
    x = o.x;
    y = o.y;
    return true;
}

void start_drag(POINT p) {
    g_drag = Drag();
    if (g_selection.empty() || !movable(g_selection[0])) return;
    g_drag.active = true;
    g_drag.start = p;
    g_drag.objects = g_selection;
    g_drag.before = states(g_selection);
    for (uint8_t* o : g_selection)
        g_drag.lift.push_back(at<float>(o, O_Z) - ground_z(vid_of(o), at<float>(o, O_X), at<float>(o, O_Y)));
}

void grid_snap(float& x, float& y);   // placing helps, below

void continue_drag(POINT p) {
    float dx = static_cast<float>(p.x - g_drag.start.x), dy = static_cast<float>(p.y - g_drag.start.y);
    if (!g_drag.moved && std::fabs(dx) + std::fabs(dy) < 3) return;   // a click, not a drag
    g_drag.moved = true;
    {   // the grid (Ctrl+G) as for placing: the first object to its nearest point, the others (its guns, pieces) with it
        const State& s = g_drag.before[0];
        float gx = s.x + dx, gy = s.y + dy;
        grid_snap(gx, gy);
        dx = gx - s.x;
        dy = gy - s.y;
    }
    for (size_t i = 0; i < g_drag.objects.size(); ++i) {
        uint8_t* o = g_drag.objects[i];
        const State& s = g_drag.before[i];
        const float x = s.x + dx, y = s.y + dy;
        if (wreck_vid(nvid_of(o)) && g_drag.objects.size() == 1) {   // a wreck: onto the track near it, else on the ground
            float sx, sy, wx, wy, wz;
            int direction;
            mouse_on_map(sx, sy);
            if (wreck_spot(nvid_of(o), sx, sy, s.direction, wx, wy, wz, direction)) {
                reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, wx, wy, wz);
                set_direction(o, direction);
            } else {
                reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, x, y, ground_z(vid_of(o), x, y));
                set_direction(o, s.direction);
            }
            continue;
        }
        // a gun in its host's socket or a piece of a whole rides on the host (issue #14: on a slope the ground
        // under a mining plant's gun is not the plant's, and the gun stood above or inside its tower)
        const bool rider = i > 0 && (is_gun(nvid_of(o)) || is_piece(nvid_of(o)));
        const float z = rider ? at<float>(g_drag.objects[0], O_Z) + (s.z - g_drag.before[0].z) : ground_z(vid_of(o), x, y) + g_drag.lift[i];
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, x, y, z);
    }
}

void end_drag() {
    if (g_drag.active && g_drag.moved) {
        // a drag whose objects all end where they began - back to the start, or less than half a cell of
        // the grid from a grid point (continue_drag snaps them) - is a click: no step of the history and
        // nothing "not saved" (before, OpMove was committed with no change and the redo cleared)
        bool same = true;
        for (size_t i = 0; i < g_drag.objects.size() && same; ++i) {
            const State& s = g_drag.before[i];
            uint8_t* o = g_drag.objects[i];
            same = std::fabs(at<float>(o, O_X) - s.x) < 0.5f && std::fabs(at<float>(o, O_Y) - s.y) < 0.5f &&
                   std::fabs(at<float>(o, O_Z) - s.z) < 0.5f && at<int>(o, O_DIRECTION) == s.direction;
        }
        if (same) {
            for (size_t i = 0; i < g_drag.objects.size(); ++i) apply(g_drag.objects[i], g_drag.before[i]);   // exactly as it was
            patch::log("edit: drag ended where it began - nothing moved");
            g_drag = Drag();
            if (!g_test && GetCapture()) ReleaseCapture();
            return;
        }
    }
    if (g_drag.active && g_drag.moved && is_car(g_drag.objects[0])) {   // a train, along the track
        uint8_t* c = g_drag.objects[0];
        float sx, sy;   // where it was dropped: the track under the cursor
        mouse_on_map(sx, sy);
        for (size_t i = 0; i < g_drag.objects.size(); ++i) apply(g_drag.objects[i], g_drag.before[i]);
        const std::vector<uint8_t*> cars = all_cars();
        const std::vector<State> before = states(cars);
        UiText why;
        if (move_train(c, sx, sy, &why)) {
            commit_cars({"OpMoveTrain", "move train"}, cars, before);
            MESSAGE("MsgTrainMoved", "the train of %u cars moved: VID %d at %.0f,%.0f", static_cast<unsigned>(train_of(c).size()),
                    nvid_of(c), at<float>(c, O_X), at<float>(c, O_Y));
            for (uint8_t* t : train_of(c))   // dragged beyond the edge (or so) the pirates' engine goes at the start
                if (is_marker(t)) {
                    message_by([] { return std::string(pirate_engine_note()); });
                    break;
                }
        } else {
            MESSAGE("MsgTrainStays", "the train stays where it was: %s", why.get());
        }
        g_selection = group_of(c);
        g_drag = Drag();
        if (!g_test && GetCapture()) ReleaseCapture();
        return;
    }
    if (g_drag.active && g_drag.moved && g_drag.objects.size() > 1 && on_track_vid(nvid_of(g_drag.objects[0]))) {
        // a fort, citadel or Charybdis with its guns and pieces: the whole onto the track where it was dropped
        uint8_t* o = g_drag.objects[0];
        float x = at<float>(o, O_X), y = at<float>(o, O_Y);
        int direction = at<int>(o, O_DIRECTION);
        const int end = nvid_of(o) == VID_CRUSHER ? crusher_end(o) : 0;
        UiText why;
        if (uint8_t* door = factory_door(vid_of(o), x, y, o); door && !shift_down()) {
            (void)door;
            for (size_t i = 0; i < g_drag.objects.size(); ++i) apply(g_drag.objects[i], g_drag.before[i]);
            MESSAGE("MsgDoorStays", "the factory's door - the factory deletes what stands there when it builds a unit; it stays where it was");
        } else if (shift_down() || !snap(nvid_of(o), x, y, direction, why)) {   // free: where it was dropped
            commit({"OpMove", "move"}, g_drag.objects, g_drag.before);
            MESSAGE("MsgMovedFree", "moved VID %d to %.0f,%.0f - where it was dropped%s%s", nvid_of(o), at<float>(o, O_X), at<float>(o, O_Y),
                    shift_down() ? ui_text("WordShiftSuffix", " (Shift)") : ": ", shift_down() ? "" : why.get());
        } else {
            direction += 8 * end;   // a crusher keeps its end
            const float dx = x - g_drag.before[0].x, dy = y - g_drag.before[0].y;
            for (size_t i = 0; i < g_drag.objects.size(); ++i) {
                uint8_t* m = g_drag.objects[i];
                const float mx = g_drag.before[i].x + dx, my = g_drag.before[i].y + dy;
                reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(m, nullptr, mx, my, ground_z(vid_of(m), mx, my) + g_drag.lift[i]);
            }
            const std::vector<uint8_t*> guns = guns_on(o);   // in their sockets before the turn
            const std::vector<uint8_t*> pieces = pieces_on(o);
            reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(o, nullptr, direction);
            const std::vector<Socket> sockets = sockets_of(nvid_of(o), direction);
            for (size_t i = 0; i < guns.size() && i < sockets.size(); ++i)
                if (guns[i]) {
                    reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(guns[i], nullptr, x + sockets[i].dx, y + sockets[i].dy,
                                                                 at<float>(o, O_Z) + sockets[i].dz);
                    reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(guns[i], nullptr, direction);
                }
            arrange_pieces(o, pieces);   // a crusher on a track of another way takes its form
            commit({"OpMove", "move"}, g_drag.objects, g_drag.before);
            MESSAGE("MsgMovedTrack", "moved VID %d to %.0f,%.0f direction %d", nvid_of(o), x, y, direction);
        }
        g_drag = Drag();
        if (!g_test && GetCapture()) ReleaseCapture();
        return;
    }
    if (g_drag.active && g_drag.moved && g_drag.objects.size() == 1 && on_track_vid(nvid_of(g_drag.objects[0]))) {
        // on the track: to the place there nearest to where it was dropped, with its line and posts
        uint8_t* o = g_drag.objects[0];
        const float x = at<float>(o, O_X), y = at<float>(o, O_Y);
        const int direction = at<int>(o, O_DIRECTION);
        apply(o, g_drag.before[0]);   // its old place first: the old line is found there
        resnap_on_track(o, x, y, direction, {"OpMove", "move"}, true);
        g_drag = Drag();
        if (!g_test && GetCapture()) ReleaseCapture();
        return;
    }
    if (g_drag.active && g_drag.moved && factory_door(vid_of(g_drag.objects[0]), at<float>(g_drag.objects[0], O_X),
                                                      at<float>(g_drag.objects[0], O_Y), g_drag.objects[0])) {
        for (size_t i = 0; i < g_drag.objects.size(); ++i) apply(g_drag.objects[i], g_drag.before[i]);
        MESSAGE("MsgDoorStays", "the factory's door - the factory deletes what stands there when it builds a unit; it stays where it was");
    } else if (g_drag.active && g_drag.moved) {
        uint8_t* o = g_drag.objects[0];
        // a region's fog lies between two absolute levels, set from the ground where the region was made:
        // dragged onto lower ground it stayed up there, the ground all under its full fog - nothing seen
        // of a fog that rises or pulses -, and onto higher ground it was gone. The fog over the region goes
        // with the region's height, as a sheet's does (a fog over the whole view keeps its levels)
        for (size_t i = 0; i < g_drag.objects.size(); ++i) {
            uint8_t* r = g_drag.objects[i];
            const State& s = g_drag.before[i];
            if (!is_region(r) || !s.region || s.fog_high <= s.fog_low || (s.region_flags & 8)) continue;
            const int dz = static_cast<int>(std::lround(at<float>(r, O_Z) - s.z));
            if (dz) {
                set_region_fog(r, s.fog_low + dz, s.fog_high + dz, s.fog_colour);
                patch::log("edit: region moved %d levels - its fog now %d-%d", dz, s.fog_low + dz, s.fog_high + dz);
            }
        }
        commit({"OpMove", "move"}, g_drag.objects, g_drag.before);
        MESSAGE("MsgMoved", "moved VID %d to %.0f,%.0f,%.0f", nvid_of(o), at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z));
    }
    g_drag = Drag();
    if (!g_test && GetCapture()) ReleaseCapture();
}

// An object of the track (a factory, a repair point, a post, a crate) to the place there nearest to
// (x, y), facing the way nearest to `direction`, its line and posts made anew - one step of the
// history (a drag, a repair point turned round). `free` (a drag): with no track near, or Shift held,
// it goes to (x, y) as it is, without a line of its own.
void resnap_on_track(uint8_t* o, float x, float y, int direction, const UiText& what, bool free) {
    UiText why;
    if (on_its_point(nvid_of(o))) free = false;   // a mine: onto a rail point or not at all
    const bool shift = free && shift_down();
    const bool snapped = !shift && snap(nvid_of(o), x, y, direction, why);
    if (!snapped && !free) {
        MESSAGE("MsgStays", "%s - it stays where it was", why.get());
        return;
    }
    if (free && factory_door(vid_of(o), x, y, o)) {
        MESSAGE("MsgDoorStays", "the factory's door - the factory deletes what stands there when it builds a unit; it stays where it was");
        return;
    }
    const std::vector<PushLine> lines_before = mission_push_lines();
    std::vector<uint8_t*> objects{o};
    const int own = own_line(o);   // a post's, found at its old place
    const bool lines_changed = take_building_lines(o, objects) || own >= 0;
    std::vector<State> before = states(objects);
    for (size_t i = 1; i < objects.size(); ++i) {
        State gone = before[i];
        gone.present = false;
        apply(objects[i], gone);
    }
    float z = ground_z(vid_of(o), x, y);
    if (snapped && nvid_of(o) == VID_CRATE) z = crate_height(x, y, z);   // above the rails, as the missions' crates
    reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, x, y, z);
    set_direction(o, direction);
    remake_own_line(o, own);
    commit(what, objects, before);
    if (lines_changed) {
        Operation& op = g_undo.back();
        op.lines = true;
        op.lines_before = lines_before;
        op.lines_after = mission_push_lines();
    }
    g_selection = group_of(o);
    if (!snapped)
        MESSAGE("MsgMovedFree", "moved VID %d to %.0f,%.0f - where it was dropped%s%s", nvid_of(o), x, y,
                shift ? ui_text("WordShiftSuffix", " (Shift)") : ": ", shift ? "" : why.get());
    else if (nvid_of(o) == VID_DEPOT || nvid_of(o) == VID_WORKSHOP) give_building_line(o);
    else MESSAGE("MsgMovedTrack", "moved VID %d to %.0f,%.0f direction %d", nvid_of(o), x, y, direction);
}

// ---- changes of the selection ----

// The directions of a VID's looks, as the engine turns them (Object_SetDirection): a direction shows
// the frame ((direction + 128 / nDir) & 255) * nDir >> 8 (frame_of), and look k is given the direction
// k * 256 / nDir, as the engine's own code turns a frame back into a direction (the rails' 0, 6, 13 ...
// of 37) - one more where that falls short (over 65 directions: the fonts' 255). to_step is the
// direction of the look `direction` shows, turn_step the look `steps` further on. Before (GitHub
// issue #20) to_step rounded to the nearest multiple of 256 / nDir and R / E added 256 / nDir: for an
// nDir that does not divide 256 (the pipeline 627 and the embankments: 37, the barrels 888: 13) that
// is not always the look the direction shows - the Decals tool's preview drew one look and the click
// placed the look before it (627 from direction 0: the 4th, 5th, 11th, 12th ... press of R), and a
// press of R now and then kept the same look.
int direction_of_frame(int frame, int dirs) {
    if (dirs <= 1) return 0;
    frame = (frame % dirs + dirs) % dirs;
    int direction = frame * 256 / dirs;
    while (direction < 255 && frame_of(dirs, direction) < frame) ++direction;
    return direction;
}

int to_step(int direction, int dirs) { return direction_of_frame(frame_of(dirs, direction), dirs); }

int turn_step(int direction, int steps, int dirs) { return direction_of_frame(frame_of(dirs, direction) + steps, dirs); }

void push_change(int key);   // push lines, below
bool turn_free(int nvid);    // placing helps, below
void roll_turn();
extern bool g_random_turn;
extern int g_random_direction;
bool bed_brush();
bool texture_turning();         // Paint tool: R / E turn the texture (texture_lay_groups, below)
void turn_texture(int steps);

// R, E, the wheel, Edit > Turn right / left and the panel's TURN, by what is turned (DEVELOPERS.md
// "Editing objects", help page 15) - the preview of the object to place, else the selected object:
//  - a step of its nDir directions (R right, E left), a host's guns going to their sockets' new
//    places; a decal's directions are its looks; an object of one direction stays,
//  - turned round, R and E alike: a train, a wreck on the track, a post beside a track (it goes
//    across to the trains of the other way), a car or a post to place; in the Push line tool the
//    selected line,
//  - a factory and a repair point are turned by their track (dragged along it), and so is a
//    factory, repair point or crate to place; rails are not turned (the Track tool lays them again),
//  - in the Paint tool's TEXTURE mode the chosen texture's laying, a quarter turn (R right, E left).
bool placed_along_track(int& direction);   // where the object to place goes, below

void turn(int steps) {
    if (texture_turning()) {
        turn_texture(steps);
        return;
    }
    if (tool() == Tool::PushLine) {
        push_change('R');
        return;
    }
    if (tool() == Tool::Track) {
        MESSAGE("MsgTurnTrack", "track: a rail goes the way of its line - R / E turn nothing here");
        return;
    }
    if ((tool() == Tool::Decals || (tool() == Tool::Place && !nothing_picked() && turn_free(place_nvid()))) && g_random_turn &&
        !bed_brush()) {   // TURN: RANDOM (Q): another turn drawn, the preview shows it
        roll_turn();
        MESSAGE("MsgTurnDrawn", "turn: %d, drawn at random (Q: as shown)", g_random_direction);
        return;
    }
    if (tool() == Tool::Decals) {   // the decal to place: a step of its looks, as the Place tool's preview
        uint8_t* v = vid_by_number(decal_nvid());
        const int dirs = v ? (std::max)(1, at<int>(v, V_ND_DIR)) : 1;
        if (dirs <= 1) {
            MESSAGE("MsgOneDirection", "VID %d has one direction only", decal_nvid());
            return;
        }
        g_place_direction = turn_step(g_place_direction, steps, dirs);
        MESSAGE("MsgDirection", "direction %d", g_place_direction);
        return;
    }
    if (tool() == Tool::Place && nothing_picked()) {
        MESSAGE("MsgNothingPicked", "nothing picked - a click opens the palette");
        return;
    }
    if (tool() == Tool::Place) {
        float sx, sy, wx, wy, wz;
        int wd;
        mouse_on_map(sx, sy);
        uint8_t* v = vid_by_number(place_nvid());
        if (place_nvid() == VID_SEMAPHORE) {   // a post: the other side of the track, for the trains of the other way
            g_post_flip = !g_post_flip;
            MESSAGE("MsgPostFlip", "semaphore to place: %s", g_post_flip ? ui_text("PostFlipOther", "on the other side of the track")
                                                                          : ui_text("PostFlipCursor", "on the cursor's side of the track"));
            return;
        }
        if ((v && at<int>(v, V_CLASS) == B_ENGINE) ||   // a car one way or the other on the rails
            wreck_spot(place_nvid(), sx, sy, g_place_direction, wx, wy, wz, wd)) {   // on the track: round
            g_place_direction = (g_place_direction + 128) & 255;
            MESSAGE("MsgDirection", "direction %d", g_place_direction);
            return;
        }
        if (v && place_nvid() == VID_WORKSHOP) {   // a repair point: round along its leg
            float x, y, z;
            map_point(g_mouse, v, x, y, z);
            int direction = g_place_direction;
            UiText why;
            g_place_direction = ((snap(VID_WORKSHOP, x, y, direction, why) ? direction : g_place_direction) + 128) & 255;
            MESSAGE("MsgRepairRound", "repair point: the line through it runs the other way (direction %d)", g_place_direction);
            return;
        }
        const int dirs = v ? (std::max)(1, at<int>(v, V_ND_DIR)) : 8;
        int along = 0;
        if (dirs > 1 && placed_along_track(along)) {   // turned by the track it goes onto (a fort, a mining plant, ONTO THE TRACK): round
            g_place_direction = (along + 128) & 255;
            MESSAGE("MsgDirection", "direction %d", g_place_direction);
            return;
        }
        if (on_track_vid(place_nvid()) && place_nvid() != VID_FORT && place_nvid() != VID_MINE_BUILDING &&
            dirs > 1) {   // turned as chosen where it stays free (Shift, no track near); a fort, a mining plant: any way

            g_place_direction = turn_step(g_place_direction, steps, dirs);
            MESSAGE("MsgPlaceByTrackFree", "%s: direction %d where it stays free - near the track its track turns it", place_label(),
                    g_place_direction);
            return;
        }
        if (dirs <= 1) {
            MESSAGE("MsgOneDirection", "VID %d has one direction only", place_nvid());
            return;
        }
        g_place_direction = turn_step(g_place_direction, steps, dirs);
        MESSAGE("MsgDirection", "direction %d", g_place_direction);
        return;
    }
    if (g_selection.empty() && g_push_selected >= 0) {   // a push line selected in the Select tool
        push_change('R');
        return;
    }
    if (g_selection.empty()) return;
    uint8_t* o = g_selection[0];
    if (class_of(o) == B_RAIL) {
        MESSAGE("MsgTurnRail", "a rail is not turned - lay it again with the Track tool");
        return;
    }
    if (is_car(o)) {   // R: the train turns round, E: the car alone in its place of the train
        if (steps < 0) turn_car(o);
        else reverse_train(o);
        return;
    }
    if (nvid_of(o) == VID_WORKSHOP) {   // round along its leg, its line and posts with it
        resnap_on_track(o, at<float>(o, O_X), at<float>(o, O_Y), (at<int>(o, O_DIRECTION) + 128) & 255, {"OpTurn", "turn"});
        return;
    }
    if (nvid_of(o) == VID_DEPOT || nvid_of(o) == VID_CRUSHER || nvid_of(o) == VID_SCYLLA) {
        MESSAGE("MsgTurnedByTrack", "VID %d is turned by its track (drag it to another place on the track)", nvid_of(o));
        return;
    }
    if (post_on_track(o)) {   // a post faces one way or the other along the track
        turn_post(o);
        return;
    }
    // a flag in a flagpole's slot (the pole has one direction) or, with Shift, in a station's: the flag
    // turns, a step of its own directions (770-773 eight, 774 four)
    if (nvid_of(o) == 769 || (nvid_of(o) == 170 && shift_down())) {
        for (uint8_t* f : pieces_on(o)) {
            if (!f || nvid_of(f) < 770 || nvid_of(f) > 774) continue;
            const int fdirs = (std::max)(1, at<int>(vid_of(f), V_ND_DIR));
            const std::vector<uint8_t*> one{f};
            const std::vector<State> before = states(one);
            const int direction = (at<int>(f, O_DIRECTION) + steps * (256 / fdirs) + 256) & 255;
            set_direction(f, direction);
            commit({"OpTurn", "turn"}, one, before);
            MESSAGE("MsgTurned", "turned VID %d to direction %d", nvid_of(f), direction);
            return;
        }
    }
    const bool turn_round = wreck_on_track(o);   // a wreck on the track: round, along the track as it stood
    const int dirs = (std::max)(1, at<int>(vid_of(o), V_ND_DIR));
    if (dirs <= 1) {
        MESSAGE("MsgOneDirection", "VID %d has one direction only", nvid_of(o));
        return;
    }
    const std::vector<State> before = states(g_selection);
    const std::vector<uint8_t*> guns = guns_on(o);   // in their sockets before the turn
    const std::vector<uint8_t*> pieces = pieces_on(o);
    const int direction = turn_round ? (at<int>(o, O_DIRECTION) + dirs / 2 * (256 / dirs)) & 255 : turn_step(at<int>(o, O_DIRECTION), steps, dirs);
    set_direction(o, direction);
    arrange_pieces(o, pieces);   // a station's flag to its ridge, a chimney's smoke to its top
    const std::vector<Socket> sockets = sockets_of(nvid_of(o), direction);
    for (size_t i = 0; i < guns.size() && i < sockets.size(); ++i) {   // each gun to its socket's new place
        if (!guns[i]) continue;
        const float x = at<float>(o, O_X) + sockets[i].dx, y = at<float>(o, O_Y) + sockets[i].dy;
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(guns[i], nullptr, x, y, at<float>(o, O_Z) + sockets[i].dz);
        set_direction(guns[i], direction);
    }
    commit({"OpTurn", "turn"}, g_selection, before);
    MESSAGE("MsgTurned", "turned VID %d to direction %d", nvid_of(o), direction);
}

bool armed(uint8_t* o);   // "the neutrals and the pirates in a fight", below

// A unit that becomes a neutral's or a pirate's fires on its own (BEH_AGGRESSIVE): on a map of the
// editor (FACTIONS) a neutral one only back at whoever attacks it, a pirate one at every side
// (factions.cpp); the panel's NEVER clears it for a neutral.
void faction_behave(uint8_t* o) {
    const int army = army_of(o);
    if (nvid_of(o) == VID_MINE) return;   // its behave is its being armed (mines, below)
    if ((army == 2 || army == 3) && is_unit_class(class_of(o)) && armed(o) && !(at<int>(o, O_BEHAVE) & 1))
        act(o, ACT_SET_BEHAVE, at<int>(o, O_BEHAVE) | 1);
}

// The army of the selection: the object's and its guns' (a whole's: its faction, its other pieces army 0).
void set_army(int army) {
    if (g_selection.empty() || class_of(g_selection[0]) == B_RAIL) return;
    const std::vector<State> before = states(g_selection);
    uint8_t* host = g_selection[0];
    const std::vector<Piece>& kinds = kinds_of(host);
    const std::vector<uint8_t*> pieces = pieces_on(host);
    for (uint8_t* o : g_selection) {
        const int was = army_of(o);
        const auto piece = std::find(pieces.begin(), pieces.end(), o);
        if (o != host && piece != pieces.end())   // a piece of a whole: the faction's or army 0
            act(o, ACT_SET_ARMY, piece_army(kinds[piece - pieces.begin()], army));
        else   // the host and its guns (a whole's army is its faction)
            act(o, ACT_SET_ARMY, army);
        if (army_of(o) != was) faction_behave(o);
    }
    commit({"OpArmy", "army"}, g_selection, before);
    MESSAGE("MsgArmy", "VID %d: army %d (%s)", nvid_of(host), army, army_name(army));
    if (is_marker(host)) message_by([] { return std::string(pirate_engine_note()); });
}

void next_army() {
    if (tool() == Tool::Place && army_row_of(entry()) >= 0) {   // what is placed next (the palette's row agrees)
        panel_set_palette_army(army_row_of(entry()), (place_army() + 1) & 3);
        MESSAGE("MsgPlaceArmy", "place: %s (VID %d), army %d (%s)", place_label(), place_nvid(), place_army(), army_name(place_army()));
        return;
    }
    if (!g_selection.empty()) set_army((army_of(g_selection[0]) + 1) & 3);
}

void toggle_semaphore() {
    if (g_selection.empty() || nvid_of(g_selection[0]) != VID_SEMAPHORE) {
        MESSAGE("MsgSemaphoreOnly", "T switches a semaphore (VID 152)");
        return;
    }
    uint8_t* o = g_selection[0];
    const std::vector<State> before = states(g_selection);
    const std::vector<PushLine> lines_before = mission_push_lines();
    const int own = own_line(o);
    set_red(o, !red(o));
    remake_own_line(o, own);   // a red post's line keeps its trains out, a green one's lets them in
    commit({"OpSemaphore", "semaphore"}, g_selection, before);
    if (own >= 0) lines_into_step(lines_before);
    MESSAGE("MsgSemaphore", "semaphore %s, %s", red(o) ? ui_text("WordRed", "red") : ui_text("WordGreen", "green"), post_line_text(o));
}

// ---- the height of an object ----
//
// An object stands at its own height above the ground (its z less the ground's under it), kept when
// it is dragged or the ground under it changes, and saved as its z (SPR). PgUp / PgDn raise and lower
// the selected object by 4 (Shift: 16; Shift+wheel by 4), Home puts it back on the ground; a fort's
// or a mining plant's guns go with it. Not for train cars (they stand on their rails), rails (the
// Track tool's ramps), regions (their height is the level of their water or fog) and the VIDs whose
// flag 0x200 makes Object_Construct put them on the ground whatever their z (some units and guns:
// 70, 72, 74, 77, 79, 401 ...) - the game would put them back when the map is loaded.
// How deep: the missions' maps have their liftable objects down to 448 below the ground (l17's VID 199; the Blue
// druse, VID 280, to 254 on l16; most maps' deepest 50-160) - saved, loaded and drawn so by the game - so the
// editor goes as deep as they do (issue #21; it stopped at 32).
constexpr int LIFT_STEP = 4, LIFT_BIG_STEP = 16, MIN_LIFT = -512, MAX_LIFT = 400;
constexpr uint32_t VID_FLAG_ON_GROUND = 0x200;

UiText why_not_liftable(uint8_t* o) {
    if (class_of(o) == B_RAIL) return {"MsgLiftRail", "a rail's height comes from the track (Track tool: PgUp / PgDn lay ramps)"};
    if (is_car(o)) return {"MsgLiftCar", "a train car stands on its rails"};
    if (is_region(o)) return {"MsgLiftRegion", "a region's height is the level of its water or fog"};
    if (at<uint32_t>(vid_of(o), V_FLAGS) & VID_FLAG_ON_GROUND) return {"MsgLiftOnGround", "the game always puts this object on the ground"};
    return {};
}

bool liftable(uint8_t* o) { return o && !removed(o) && !why_not_liftable(o).english[0]; }
float lift_of(uint8_t* o) { return at<float>(o, O_Z) - ground_z(vid_of(o), at<float>(o, O_X), at<float>(o, O_Y)); }

// The selected object `by` higher (lower when negative), or back on the ground.
void lift(int by, bool to_ground) {
    if (g_selection.empty()) return;
    uint8_t* o = g_selection[0];
    const UiText why = why_not_liftable(o);
    if (why.english[0]) {
        MESSAGE("MsgLiftNot", "VID %d: %s", nvid_of(o), why.get());
        return;
    }
    const float now = lift_of(o);
    const float want = to_ground ? 0.0f : static_cast<float>((std::max)(MIN_LIFT, (std::min)(MAX_LIFT, static_cast<int>(std::lround(now)) + by)));
    if (std::fabs(want - now) >= 0.5f) {
        const std::vector<State> before = states(g_selection);
        const float dz = want - now;
        for (uint8_t* s : g_selection)
            reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(s, nullptr, at<float>(s, O_X), at<float>(s, O_Y), at<float>(s, O_Z) + dz);
        commit({"OpLift", "object height"}, g_selection, before);
    }
    MESSAGE("MsgLift", "VID %d: %d above the ground", nvid_of(o), static_cast<int>(std::lround(lift_of(o))));
}

// Rails deleted take along what depends on their points (track_goes, below): the train cars standing
// on them, the money crates on their points, the editor's push lines they leave without a way (the
// script's own lines are only named) and the arrivals' points there (edit_arrivals_track_gone); the
// semaphores beside them stay. The other cars of the map are in the step too: a rail taken out or
// put back reorders the links of the points next to it, which a car's ends index (pos_relink).
std::vector<POINT> lines_ok();
unsigned remove_broken_lines(const std::vector<POINT>& before, unsigned& script);
void track_goes(std::vector<uint8_t*>& objects, unsigned& cars, std::vector<uint8_t*>& crates);
bool crate_left(uint8_t* crate);

void delete_objects(const std::vector<uint8_t*>& chosen) {
    if (chosen.empty()) return;
    std::vector<uint8_t*> objects = chosen;   // with the beds of the rails
    for (uint8_t* o : chosen)
        if (class_of(o) == B_RAIL)
            if (uint8_t* b = bed_of(o)) objects.push_back(b);
    const bool rails = std::any_of(chosen.begin(), chosen.end(), [](uint8_t* o) { return class_of(o) == B_RAIL; });
    unsigned cars = 0;
    std::vector<uint8_t*> crates;   // on the rails' points: they go if the point does
    if (rails) track_goes(objects, cars, crates);
    std::vector<uint8_t*> others;   // the cars that stay (their links are found again)
    if (rails)
        for (uint8_t* c : all_cars())
            if (std::find(objects.begin(), objects.end(), c) == objects.end()) others.push_back(c);
    const ArrivalsState arrivals_before = mission_arrivals();
    // a factory's or repair point's push line and its posts go with it
    const std::vector<PushLine> lines_before = mission_push_lines();
    bool lines_changed = false;
    std::vector<uint8_t*> posts;
    lines_changed |= take_buildings_lines(chosen, posts);
    const std::vector<int> own = lines_going_with(objects);   // the posts' own lines no other post owns
    for (int i : own) mission_push_lines().erase(mission_push_lines().begin() + i);
    lines_changed |= !own.empty();
    for (uint8_t* p : posts)
        if (std::find(objects.begin(), objects.end(), p) == objects.end()) objects.push_back(p);
    const std::vector<POINT> ok_before = rails ? lines_ok() : std::vector<POINT>();   // the lines' ends before the rails go
    const size_t going = objects.size();
    for (uint8_t* c : crates) objects.push_back(c);   // decided when the rails are out
    for (uint8_t* c : others) objects.push_back(c);
    const std::vector<State> before = states(objects);
    for (int cars_first = 1; cars_first >= 0; --cars_first)   // the cars before the rails under them
        for (size_t i = 0; i < going; ++i) {   // through apply: a rail leaves the rail network
            if ((class_of(objects[i]) == B_ENGINE) != (cars_first == 1)) continue;
            State gone = before[i];
            gone.present = false;
            apply(objects[i], gone);
        }
    unsigned crates_gone = 0;
    for (size_t i = going; i < going + crates.size(); ++i)
        if (crate_left(objects[i])) {
            State gone = before[i];
            gone.present = false;
            apply(objects[i], gone);
            ++crates_gone;
        }
    for (size_t i = going + crates.size(); i < objects.size(); ++i) {   // the cars that stay
        pos_relink(objects[i] + E_FRONT_DOT, before[i].front_to);
        pos_relink(objects[i] + E_REAR_DOT, before[i].rear_to);
    }
    unsigned script_lines = 0, lines_gone = 0;
    if (rails) {
        lines_gone = remove_broken_lines(ok_before, script_lines);
        lines_changed |= lines_gone > 0;
    }
    commit({"OpDelete", "delete"}, objects, before);
    Operation& op = g_undo.back();
    if (lines_changed) {
        op.lines = true;
        op.lines_before = lines_before;
        op.lines_after = mission_push_lines();
    }
    if (rails && edit_arrivals_track_gone(mission_arrivals())) {
        op.arrivals = true;
        op.arrivals_before = arrivals_before;
        op.arrivals_after = mission_arrivals();
    }
    if (rails && (cars || crates_gone || lines_gone || script_lines))
        MESSAGE("MsgDeletedTrack", "deleted %u rails with %u train cars, %u money crates and %u push lines on them%s",
                static_cast<unsigned>(std::count_if(chosen.begin(), chosen.end(), [](uint8_t* o) { return class_of(o) == B_RAIL; })),
                cars, crates_gone, lines_gone,
                script_lines ? ui_printf(ui_format("MsgScriptLinesBroken", " - %u lines of the script have no way now"), script_lines).c_str() : "");
    else
        MESSAGE("MsgDeleted", "deleted VID %d at %.0f,%.0f%s", nvid_of(objects[0]), before[0].x, before[0].y,
                going > 1 ? ui_printf(ui_format("MsgAndMore", " and %u more"), static_cast<unsigned>(going - 1)).c_str() : "");
    if (!g_selection.empty() && g_selection[0] == objects[0]) g_selection.clear();
}

// ---- placing ----

// The behave and the build list of an object of the same VID on the map (map_tool.py place
// copies them the same way); a depot without one gets the game's 14 depot units.
void copy_unit_state(uint8_t* o) {
    if (!is_unit_class(class_of(o))) return;
    // of the same VID: best of the same army, then one with a build list (the enemy's depot of
    // a mission has none - the AI builds by its script)
    uint8_t* source = nullptr;
    int best = -1;
    for_each_object([&](uint8_t* s) {
        if (s == o || vid_of(s) != vid_of(o)) return;
        const int score = (army_of(s) == army_of(o) ? 2 : 0) + (at<int>(s, O_ITEMS_COUNT) > 0 ? 1 : 0);
        if (score > best) {
            best = score;
            source = s;
        }
    });
    if (source) {
        act(o, ACT_SET_BEHAVE, at<int>(source, O_BEHAVE));
        act(o, ACT_DELETE_ALL_ITEM);
        const short* items = at<short*>(source, O_ITEMS);
        for (int i = 0; items && i < at<int>(source, O_ITEMS_COUNT); ++i) act(o, ACT_ADD_ITEM, items[i]);
    } else {   // none on this map: the state of one of the missions (the palette's table, editor_panel.cpp)
        int behave = 0;
        std::vector<short> items;
        if (palette_state(nvid_of(o), behave, items)) {
            act(o, ACT_SET_BEHAVE, behave);
            act(o, ACT_DELETE_ALL_ITEM);
            for (short n : items) act(o, ACT_ADD_ITEM, n);
        }
    }
    // the player's, and a neutral one (army 2): every mission's neutral factory has the list, so that once
    // the player captures it it builds; the enemy's AI ignores the list (MAP_RULES 6). Only when no factory
    // of its own army lent it a list: an empty list copied from one of its army is the map maker's choice
    // and stays empty (one of another army - the enemy's, which needs none - lends no choice). Changing a
    // factory's army later leaves its list as it is.
    const bool own_army_source = source && army_of(source) == army_of(o);
    if (nvid_of(o) == VID_DEPOT && !own_army_source && at<int>(o, O_ITEMS_COUNT) == 0 && (army_of(o) == 0 || army_of(o) == 2)) {
        act(o, ACT_DELETE_ALL_ITEM);
        for (short n : DEPOT_UNITS) act(o, ACT_ADD_ITEM, n);
    }
}

// ---- the polar rats ----
//
// The game's polar rats (517, "goes up the hill") are l16's three, and each lives by a command stack of
// its own that the map holds: a loop (ACT_CYCLE_STACK n, the bottom entry: the n entries above it run
// again; the stack runs from its top) of walks (ACT_MOVE x, y, z), ACT_STOP, pauses, the animation 9 and
// ACT_CHANGE_VID - it walks up the ice hill as 517, turns into 518 ("slides down the hill") or 519 ("on
// its belly") and slides down, plays 9, stands a second and is a 517 again. A 517 made without a stack
// stands (its STAND is one frame), so the palette's rat stood. A rat placed in the editor gets the stack
// of one of l16's rats (the three in turn) moved to where it stands, and before the map is saved (also
// for Run the level) the route of a rat with one of those stacks is put where the rat stands now, so a
// rat moved in the editor takes its route along; l16's own rats stand where their routes begin and keep
// them as they are. 518 and 519 are its looks while sliding (not in the palette); 511-514 are the bears
// of the generator 505, made and removed by its script (F505_0, `bear`).
constexpr int VID_POLAR_RAT = 517, VID_RAT_SLIDING = 518, VID_RAT_BELLY = 519;
constexpr int ACT_MOVE = 33;
struct RatCommand {
    int act, v1, v2, v3;
};
struct RatRoute {
    int x, y, z;   // where the rat stands on l16
    std::vector<RatCommand> commands;   // the map's order: the bottom of the stack first
};
const RatRoute& rat_route(int k) {
    static const RatRoute routes[] = {
        {2240, 907, 4, {{71, 12, 0, 0}, {33, 2240, 907, 4}, {62, 517, 0, 0}, {40, 1000, 0, 0}, {9, 0, 0, 0}, {39, 0, 0, 0},
                        {33, 2367, 812, 12}, {9, 0, 0, 0}, {62, 518, 0, 0}, {33, 2130, 616, 43}, {33, 2026, 523, 4},
                        {33, 1986, 577, 4}, {33, 2057, 757, 4}}},
        {2115, 501, 4, {{71, 14, 0, 0}, {33, 2115, 501, 0}, {33, 2183, 523, 4}, {33, 2319, 601, 4}, {33, 2399, 709, 4},
                        {62, 517, 0, 0}, {40, 1000, 0, 0}, {9, 0, 0, 0}, {39, 0, 0, 0}, {33, 2393, 827, 4}, {9, 0, 0, 0},
                        {62, 518, 0, 0}, {33, 2117, 602, 35}, {33, 2061, 583, 17}, {33, 2014, 546, 4}}},
        {2584, 748, 4, {{71, 24, 0, 0}, {33, 2584, 748, 4}, {33, 2578, 859, 4}, {62, 517, 0, 0}, {40, 1000, 0, 0},
                        {9, 0, 0, 0}, {39, 0, 0, 0}, {33, 2390, 794, 4}, {9, 0, 0, 0}, {62, 518, 0, 0},
                        {33, 2200, 619, 43}, {33, 1987, 539, 4}, {33, 1952, 632, 4}, {33, 2059, 780, 4},
                        {33, 2310, 919, 4}, {62, 517, 0, 0}, {40, 1000, 0, 0}, {9, 0, 0, 0}, {39, 0, 0, 0},
                        {33, 2364, 821, 5}, {9, 0, 0, 0}, {62, 519, 0, 0}, {33, 2151, 614, 44}, {33, 2011, 506, 4},
                        {33, 2205, 510, 4}, {40, 10000, 0, 0}}},
    };
    return routes[k % 3];
}

bool is_rat(uint8_t* o) {
    const int n = nvid_of(o);
    return n == VID_POLAR_RAT || n == VID_RAT_SLIDING || n == VID_RAT_BELLY;
}

// The rat's stack is route k's moved by (dx, dy, dz): true and the move, or false.
bool rat_route_of(uint8_t* o, int k, int& dx, int& dy, int& dz) {
    const RatRoute& r = rat_route(k);
    const int count = at<int>(o + O_COMMANDS, LIST_COMMANDS_COUNT);
    const int* items = at<int*>(o + O_COMMANDS, LIST_COMMANDS_ITEMS);
    if (!items || count != static_cast<int>(r.commands.size())) return false;
    bool first = true;
    for (int i = 0; i < count; ++i) {
        const RatCommand& c = r.commands[i];
        const int* e = items + 4 * i;
        if (e[0] != c.act) return false;
        if (c.act != ACT_MOVE) {
            if (e[1] != c.v1 || e[2] != c.v2 || e[3] != c.v3) return false;
            continue;
        }
        if (first) dx = e[1] - c.v1, dy = e[2] - c.v2, dz = e[3] - c.v3, first = false;
        else if (e[1] - c.v1 != dx || e[2] - c.v2 != dy || e[3] - c.v3 != dz) return false;
    }
    return !first;
}

// Gives a rat route k with its start where the rat stands.
void give_rat_route(uint8_t* o, int k) {
    const RatRoute& r = rat_route(k);
    const int dx = static_cast<int>(std::lround(at<float>(o, O_X))) - r.x;
    const int dy = static_cast<int>(std::lround(at<float>(o, O_Y))) - r.y;
    const int dz = static_cast<int>(std::lround(at<float>(o, O_Z))) - r.z;
    act(o, ACT_CLEAR_COMMANDS);
    for (const RatCommand& c : r.commands) {
        const bool move = c.act == ACT_MOVE;
        reinterpret_cast<Push_t>(COMMAND_PUSH)(o + O_COMMANDS, nullptr, c.act, c.v1 + (move ? dx : 0),
                                               c.v2 + (move ? dy : 0), c.v3 + (move ? dz : 0));
    }
}

// A rat placed: the next of the three routes (by how many rats the map has besides it).
void place_rat(uint8_t* o) {
    if (nvid_of(o) != VID_POLAR_RAT || at<int>(o + O_COMMANDS, LIST_COMMANDS_COUNT) > 0) return;
    int others = 0;
    for_each_object([&](uint8_t* s) { others += s != o && is_rat(s); });
    give_rat_route(o, others);
    patch::log("edit: polar rat at %.0f,%.0f - the route of l16's rat %d from there", at<float>(o, O_X), at<float>(o, O_Y),
               others % 3 + 1);
}

// The robots on parade (74 the miner's, 79 the engineer's) of the outro, its 85, salute on the spot
// for ever: a pause of up to 3 s (ACT_PAUSE 0 + Random(3000), run once at the start) and a loop of 33
// salutes (animation 9). One placed without it stood; it gets the outro's stack (no place in it, so a
// move leaves it as it is).
constexpr int VID_PARADE_MINER = 74, VID_PARADE_ENGINEER = 79;
void place_parade_robot(uint8_t* o) {
    const int n = nvid_of(o);
    if ((n != VID_PARADE_MINER && n != VID_PARADE_ENGINEER) || at<int>(o + O_COMMANDS, LIST_COMMANDS_COUNT) > 0) return;
    const auto push = reinterpret_cast<Push_t>(COMMAND_PUSH);
    push(o + O_COMMANDS, nullptr, 71, 33, 0, 0);
    for (int i = 0; i < 33; ++i) push(o + O_COMMANDS, nullptr, 9, 0, 0, 0);
    push(o + O_COMMANDS, nullptr, 40, 0, 3000, 0);
}

// Before a save: each rat with one of the routes has it begin where the rat stands.
void rats_before_save() {
    unsigned moved = 0;
    for_each_object([&](uint8_t* o) {
        if (!is_rat(o)) return;
        for (int k = 0; k < 3; ++k) {
            int dx = 0, dy = 0, dz = 0;
            if (!rat_route_of(o, k, dx, dy, dz)) continue;
            const RatRoute& r = rat_route(k);
            if (dx != static_cast<int>(std::lround(at<float>(o, O_X))) - r.x ||
                dy != static_cast<int>(std::lround(at<float>(o, O_Y))) - r.y ||
                dz != static_cast<int>(std::lround(at<float>(o, O_Z))) - r.z) {
                give_rat_route(o, k);
                ++moved;
            }
            return;
        }
    });
    if (moved) patch::log("edit: %u polar rats moved - their routes moved with them for the save", moved);
}

float track_distance(float x, float y) {
    float best = 1e9f;
    for_each_object([&](uint8_t* r) {
        if (class_of(r) == B_RAIL)
            best = std::fmin(best, std::hypot(at<float>(r, O_X) - x, at<float>(r, O_Y) - y));
    });
    return best;
}

uint8_t* create(int nvid, float x, float y, float z, int direction, int army) {
    uint8_t* v = vid_by_number(nvid);
    if (!v) return nullptr;
    auto create_fn = reinterpret_cast<Create_t>(at<void**>(world(), 0)[W_VTABLE_CREATE / 4]);
    uint8_t* o = create_fn(world(), nullptr, v, x, y, z, static_cast<unsigned>(direction), nullptr);
    if (!o) return nullptr;
    if (army != army_of(o)) act(o, ACT_SET_ARMY, army);   // a gun of army 0 is the enemy's as created
    copy_unit_state(o);
    faction_behave(o);
    if (nvid == VID_MINE) act(o, ACT_SET_BEHAVE, 0);   // unarmed: F086_0 arms it in play (mines, below)
    place_rat(o);   // a polar rat walks and slides as l16's (the polar rats, above)
    place_parade_robot(o);   // a robot on parade salutes as the outro's
    return o;
}

uint8_t* fit_gun(uint8_t* host, const Socket& s, int nvid, int army) {
    uint8_t* g = create(nvid, at<float>(host, O_X) + s.dx, at<float>(host, O_Y) + s.dy, at<float>(host, O_Z) + s.dz,
                        at<int>(host, O_DIRECTION), army);
    own_part(g, host);
    return g;
}

std::vector<GridChange> flatten_under(uint8_t* o);   // the ground, below
std::shared_ptr<PaintPatch> relief_for(const std::vector<GridChange>& changes);   // the ground's picture, below
void step_paint(std::shared_ptr<PaintPatch> patch);   // below
std::string g_place_status;   // why the object to place cannot go where the cursor is
void set_piece(uint8_t* host, size_t i, int nvid, int army = -1);   // wholes' panel rows, below

// ---- where the object to place goes ----
//
// An object goes where it is put - over other objects too: the engine's AskPlace (161), which refused
// a place that an object with a common moveMask bit took, is not asked any more (a tree in a wall, a
// flag on a roof, wagons standing in a crowd are the maps' own). The track is a help: an object of the
// track (a factory, repair point, post, money crate, mine, fort, citadel, Charybdis, crusher, Scylla,
// a wreck object) near a rail snaps onto it as the missions have it, within each one's reach (On the
// track, below); farther away, or with Shift held, it stays where the cursor is, turned as chosen, and
// the status line says which (a factory or a repair point there gets no push line, a post no line).
// A flag (770-774) flies on a flagpole of its own where the cursor is, as the missions' loose flags
// do - but 772, which has its pole (l04 and l09 stand it on the ground), goes as it is; with Shift it
// goes into the slot of a flagpole or a station near the cursor (FLAG_REACH), and without one near it
// still flies on a pole of its own. A bare flag (770, 771, 773, 774 without a host) is in no mission,
// so there is no way to place one. Refused stays only what the game would undo: a car off the rails (place_car) and an object in a factory's door - its
// middle, where Depo_ReleaseUnit deletes whatever stands in the way of a unit it has built (AskPlace
// with the unit's VID at the factory's place).
constexpr int VID_FLAGPOLE = 769, VID_STATION = 170, FLAG_WIND = 32, FLAG_REACH = 24;
bool is_flag(int nvid) { return nvid >= 770 && nvid <= 774; }

// ---- placing helps: the grid, the track, the height, the turn, scattering ----
//
// The suggestions of issue #5 (paulevsGitch, 2026-11): an object to place (the Place tool, a decal of
// the Decals tool, a paste) goes
//  - to the nearest point of a GRID of g_grid_size px (Ctrl+G or the row's GRID: OFF / ON, - n +),
//    off by default: bridge parts, street lamps and fences in a row;
//  - ONTO THE TRACK (N or the row): an object that is not one of the track's own (those snap anyway,
//    "On the track") within SNAP_REACH px of a rail link on the screen goes onto the link's line, at the
//    rails' level - the arched bridge 776 at its height under them as the missions have it (all 133 of
//    the missions: 91 below the rail points) -, turned as chosen (the missions' bridges follow no one rule of
//    direction against their rails, so R / E turn it); off by default, Shift places where the cursor is;
//  - at the HEIGHT set before it is placed (PgUp / PgDn by 4, Shift by 16, Home 0; the row's HEIGHT -
//    n +): the preview stands there, and the objects placed after it too until it is changed;
//  - turned at random (Q or the row's TURN: AS SHOWN / RANDOM): the next turn is drawn in advance, so
//    the preview shows it, and drawn again after each placing (R / E draw another);
//  - one by one or scattered by a drag (X or the row's PLACE: ONE / SCATTER, per object): the decals of
//    ground cover scatter by default, the other decals (wrecks, buildings, track and industry pieces) and
//    every object are placed one by one; a scattering drag lays 1 + the radius of them a step in its
//    circle (the wheel, + and -), none nearer than the spacing (< and >) to one of the same, Shift takes
//    them away - the objects that can scatter are the decals and the plain objects (not units,
//    buildings, the track's objects, wholes, hosts of guns, flags, wrecks, regions, cars).
bool g_grid_on = false;
int g_grid_size = 32;
constexpr int MIN_GRID = 4, MAX_GRID = 256, GRID_STEP = 4;
bool g_snap_track = false;
constexpr float SNAP_REACH = 30;
int g_place_lift = 0;
bool g_random_turn = false;
int g_random_direction = 0;      // the turn drawn for the next object
// RANDOM HEIGHT (GitHub issue #23 point 5: "a random height offset within small user defined bounds, when
// placing bushes with scatter"): what scatters gets its height above the ground (HEIGHT) plus a whole number
// drawn from -range to +range; the first one of a stroke, where the preview stands, the one drawn in
// advance (the preview shows it, as TURN: RANDOM's), each of the others its own. Off at first.
bool g_random_lift_on = false;
int g_random_lift_range = 8;
constexpr int MIN_RANDOM_LIFT = 1, MAX_RANDOM_LIFT = 64, RANDOM_LIFT_STEP = 1;
int g_random_lift = 0;           // drawn for the next object
constexpr char MUSIC_KEY[] = "SOFTWARE\\Gromada\\Locoland";   // LocoFix's settings (RegPath of Locoland.cfg)
// X: the choice made for a VID where it is not its class's default - kept between runs of the game
// (issue #6) as EditorScatter next to EditorHints: "<vid>:<0|1>" separated by spaces
std::map<int, bool> g_scatter;
bool g_scatter_loaded = false;
struct OnLine {
    int nvid;
    float below_points;   // its z under the rail points (the missions')
};
// the white arched bridge 776 as the missions have it; its brick twin 777 (the same size, 20 x 20 x 90, and the
// same four looks) and the truss span 191 (55 x 33 x 20), which no mission has, the same way: their top under
// the rail points, below them by their height + 1
constexpr OnLine ON_LINE[] = {{776, 91}, {777, 91}, {191, 21}};

int random_below(int n);           // decals in quantity, below
bool ground_cover(int nvid);       // ... a decal of the ground's cover
bool is_decal(int nvid);

void grid_snap(float& x, float& y) {
    if (!g_grid_on || g_grid_size < 2) return;
    x = std::round(x / g_grid_size) * g_grid_size;
    y = std::round(y / g_grid_size) * g_grid_size;
}

void roll_turn() { g_random_direction = random_below(256); }
int random_lift_draw() { return random_below(2 * g_random_lift_range + 1) - g_random_lift_range; }
void roll_lift() { g_random_lift = random_lift_draw(); }
bool scatter_on(int nvid);
// RANDOM HEIGHT applies to what is scattered (PLACE: SCATTER) and can be lifted
bool random_lift_for(int nvid) { return g_random_lift_on && scatter_on(nvid); }

// A VID whose height above the ground can be set (the height of an object, above).
bool vid_liftable(uint8_t* v) {
    if (!v) return false;
    const int c = at<int>(v, V_CLASS);
    return c != B_RAIL && c != B_ENGINE && c != B_REGION && !(at<uint32_t>(v, V_FLAGS) & VID_FLAG_ON_GROUND);
}

bool scatter_able(int nvid) {
    if (bed_kind_of(nvid) >= 0) return false;   // the beds are the swap of the track's bed
    if (is_decal(nvid)) return true;
    uint8_t* v = vid_by_number(nvid);
    if (!v) return false;
    const int c = at<int>(v, V_CLASS);
    return !is_unit_class(c) && c != B_RAIL && c != B_REGION && c != B_ENGINE && !on_track_vid(nvid) && !wreck_vid(nvid) &&
           !is_flag(nvid) && sockets_of(nvid, 0).empty() && pieces_of_kind(nvid, 0).empty();
}

void scatter_load() {
    if (g_scatter_loaded) return;
    g_scatter_loaded = true;
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, MUSIC_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return;
    char text[4096] = "";
    DWORD size = sizeof text - 1, type = 0;
    if (RegQueryValueExA(key, "EditorScatter", nullptr, &type, reinterpret_cast<BYTE*>(text), &size) == ERROR_SUCCESS && type == REG_SZ) {
        text[(std::min)(size, static_cast<DWORD>(sizeof text - 1))] = 0;
        for (const char* p = text; *p;) {
            int nvid = 0, on = 0, used = 0;
            if (std::sscanf(p, " %d:%d%n", &nvid, &on, &used) != 2) break;
            if (nvid > 0) g_scatter[nvid] = on != 0;
            p += used;
        }
        patch::log("edit: %u scatter choices of earlier runs (EditorScatter)", static_cast<unsigned>(g_scatter.size()));
    }
    RegCloseKey(key);
}

void scatter_save() {
    std::string text;
    for (const auto& [nvid, on] : g_scatter) text += (text.empty() ? "" : " ") + std::to_string(nvid) + (on ? ":1" : ":0");
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, MUSIC_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    if (text.empty()) RegDeleteValueA(key, "EditorScatter");
    else RegSetValueExA(key, "EditorScatter", 0, REG_SZ, reinterpret_cast<const BYTE*>(text.c_str()), static_cast<DWORD>(text.size() + 1));
    RegCloseKey(key);
}

bool scatter_on(int nvid) {
    if (!scatter_able(nvid)) return false;
    scatter_load();
    const auto it = g_scatter.find(nvid);
    return it != g_scatter.end() ? it->second : ground_cover(nvid);
}

// A turn of its own for the object to place (not one the track or a flag's wind gives).
bool turn_free(int nvid) { return !on_track_vid(nvid) && !is_flag(nvid); }

enum class Placed { As, Track, Shift, Far, Slot, Pole };

struct PlacePlan {
    bool ok = false;
    UiText why;                    // refused: the reason
    float x = 0, y = 0, z = 0;
    int direction = 0;
    Placed how = Placed::As;
    UiText missing;                    // Placed::Far: what the track rule found missing
    uint8_t* flag_host = nullptr;  // Placed::Slot: a flag into this host's slot
    size_t flag_slot = 0;
    bool flag_no_slot = false;     // Placed::Pole with Shift held: no flagpole or station near
};

// A factory whose door an object of VID v standing at x, y (not `self`) would be in: the boxes of the
// units a factory builds at its middle and of the object overlap and share a moveMask bit.
uint8_t* factory_door(uint8_t* v, float x, float y, uint8_t* self) {
    static uint32_t mask = 0;
    static float half_x = 0, half_y = 0;
    if (!mask)
        for (short n : DEPOT_UNITS)
            if (uint8_t* u = vid_by_number(n)) {
                mask |= at<uint32_t>(u, V_MOVE_MASK);
                half_x = (std::max)(half_x, at<float>(u, V_SIZE_X) / 2);
                half_y = (std::max)(half_y, at<float>(u, V_SIZE_Y) / 2);
            }
    if (!v || !(at<uint32_t>(v, V_MOVE_MASK) & mask)) return nullptr;
    const float hx = half_x + at<float>(v, V_SIZE_X) / 2, hy = half_y + at<float>(v, V_SIZE_Y) / 2;
    uint8_t* found = nullptr;
    for_each_object([&](uint8_t* d) {
        if (!found && d != self && !removed(d) && class_of(d) == B_DEPO && std::fabs(at<float>(d, O_X) - x) < hx &&
            std::fabs(at<float>(d, O_Y) - y) < hy)
            found = d;
    });
    return found;
}

// The flagpole or station whose flag slot is nearest to a flag placed at the map point x, y (the
// slot's foot within FLAG_REACH px) or at the cursor's point on the screen sx, sy (the slot itself).
bool flag_slot_near(int nvid, float x, float y, float sx, float sy, uint8_t*& host, size_t& slot) {
    float best = FLAG_REACH;
    host = nullptr;
    for_each_object([&](uint8_t* o) {
        if (removed(o) || (nvid_of(o) != VID_FLAGPOLE && nvid_of(o) != VID_STATION)) return;
        const std::vector<Piece>& kinds = kinds_of(o);
        for (size_t i = 0; i < kinds.size(); ++i)
            for (const PieceChoice& c : slot_vids(kinds[i])) {
                if (c.nvid != nvid) continue;
                const float px = at<float>(o, O_X) + kinds[i].dx, py = at<float>(o, O_Y) + kinds[i].dy;
                const float d = (std::min)(std::hypot(px - x, py - y), std::hypot(px - sx, py - at<float>(o, O_Z) - c.dz - sy));
                if (d < best) {
                    best = d;
                    host = o;
                    slot = i;
                }
            }
    });
    return host != nullptr;
}

int to_step(int direction, int dirs);   // changes of the selection, below
int exact_direction(float dx, float dy);   // gates on the track, below
int along_track(int along, int wanted, int dirs);
// The arched bridges under the rails, 776 and its brick twin 777 (four looks): the missions' 133 (l05, l09, l12, l13,
// l15) are not turned along or across their link by its angle but by its kind - every one on a horizontal link 0,
// on a diagonal falling to the right (links of 89-90 or 217) 64, on one rising (39 or 167) 192 -, so ONTO THE TRACK
// gives them that; on a vertical link (no mission has one) and for the truss span 191 (none lies on a link's line)
// the turn stays the one chosen.
bool bridge_vid(int nvid) { return nvid == 776 || nvid == 777 || nvid == 191; }
int bridge_direction(int nvid, int along) {
    if (nvid == 191) return -1;
    const int way = along & 127;
    return way >= 48 && way <= 80 ? 0 : way > 80 && way <= 112 ? 64 : way >= 16 && way < 48 ? 192 : -1;
}

PlacePlan plan_place(POINT p, int nvid, uint8_t* v) {
    PlacePlan pl;
    map_point(p, v, pl.x, pl.y, pl.z);
    if (g_grid_on) {   // the grid's nearest point (the track's objects snap from there)
        grid_snap(pl.x, pl.y);
        pl.z = ground_z(v, pl.x, pl.y);
    }
    const int dirs = (std::max)(1, at<int>(v, V_ND_DIR));
    pl.direction = to_step(g_random_turn && turn_free(nvid) ? g_random_direction : g_place_direction, dirs);
    float sx, sy;
    mouse_on_map(sx, sy);
    const bool free = shift_down();
    if (is_flag(nvid)) {
        if (free && flag_slot_near(nvid, pl.x, pl.y, sx, sy, pl.flag_host, pl.flag_slot)) {
            pl.how = Placed::Slot;
        } else if (nvid != 772) {
            pl.how = Placed::Pole;
            pl.flag_no_slot = free;
        }
    } else if (wreck_vid(nvid)) {
        if (free) pl.how = Placed::Shift;
        else if (wreck_spot(nvid, sx, sy, g_place_direction, pl.x, pl.y, pl.z, pl.direction)) pl.how = Placed::Track;
    } else if (on_track_vid(nvid)) {
        float x = pl.x, y = pl.y;
        int direction = nvid == VID_SEMAPHORE ? post_facing_for(x, y) : pl.direction;
        if (free && !on_its_point(nvid)) {
            pl.how = Placed::Shift;
        } else if (snap(nvid, x, y, direction, pl.missing)) {
            pl.how = Placed::Track;
            pl.x = x;
            pl.y = y;
            pl.direction = direction;
            pl.z = ground_z(v, x, y);
            if (nvid == VID_CRATE) pl.z = crate_height(x, y, pl.z);   // above the rails, as the missions' crates
        } else if (on_its_point(nvid)) {   // nowhere else
            pl.why = pl.missing;
            return pl;
        } else {
            pl.how = Placed::Far;
        }
        if (nvid == VID_CRUSHER) pl.direction = (pl.direction & ~63) + 8 * (army_has_tower(place_army()) ? CRUSHER_TOWERS : CRUSHER_NEVER);
    } else if (g_snap_track && !free) {   // ONTO THE TRACK (N): onto the line of the link near the cursor
        const TrackSpot spot = track_spot(sx, sy, SNAP_REACH);
        if (spot.found) {
            float below = static_cast<float>(rail::ALTITUDE);   // on the rails' level
            for (const OnLine& o : ON_LINE)
                if (o.nvid == nvid) below = o.below_points;
            pl.x = spot.x;
            pl.y = spot.y;
            pl.z = spot.z - below;
            pl.how = Placed::Track;
            // turned by the link under it, as the track's buildings: along it to the nearest of its own directions (R / E
            // the way), an arched bridge by the missions' table (bridge_direction)
            if (dirs > 1 && spot.to && spot.from) {
                const int along = exact_direction(static_cast<float>(at<int>(spot.to, DOT_X) - at<int>(spot.from, DOT_X)),
                                                  static_cast<float>(at<int>(spot.to, DOT_Y) - at<int>(spot.from, DOT_Y)));
                if (bridge_vid(nvid)) {
                    const int bridge = bridge_direction(nvid, along);
                    if (bridge >= 0) pl.direction = bridge;
                } else {
                    pl.direction = along_track(along, pl.direction, dirs);
                }
            }
        }
    }
    // the height set before placing (PgUp / PgDn / Home), not for what the track or a flag decides
    if (g_place_lift && vid_liftable(v) && turn_free(nvid) && !wreck_vid(nvid)) pl.z += g_place_lift;
    if (random_lift_for(nvid) && vid_liftable(v) && turn_free(nvid) && !wreck_vid(nvid)) pl.z += g_random_lift;   // RANDOM HEIGHT's next
    if (pl.how != Placed::Slot && factory_door(pl.how == Placed::Pole ? vid_by_number(VID_FLAGPOLE) : v, pl.x, pl.y, nullptr)) {
        pl.why = {"PlaceDoor", "the factory's door - the factory deletes what stands there when it builds a unit"};
        return pl;
    }
    pl.ok = true;
    return pl;
}

// Whether the object to place goes onto the track at the cursor turned along it (a fort, a mining plant, anything with
// ONTO THE TRACK), and its direction there: R / E turn it round along the track, as a repair point to place.
bool placed_along_track(int& direction) {
    uint8_t* v = vid_by_number(place_nvid());
    if (!v || shift_down() || bridge_vid(place_nvid()) ||
        (on_track_vid(place_nvid()) && place_nvid() != VID_FORT && place_nvid() != VID_MINE_BUILDING))
        return false;
    const PlacePlan pl = plan_place(g_mouse, place_nvid(), v);
    if (!pl.ok || pl.how != Placed::Track) return false;
    direction = pl.direction;
    return true;
}

// What the status line says of the plan (the cursor's place).
std::string plan_status(const PlacePlan& pl) {
    if (!pl.ok) return std::string(place_label()) + ": " + pl.why.get();
    switch (pl.how) {
    case Placed::Track: return ui_printf(ui_format("StatusSnapTrack", "%s: onto the track (Shift: where the cursor is)"), place_label());
    case Placed::Shift: return ui_printf(ui_format("StatusPlaceFree", "%s: where the cursor is (Shift)"), place_label());
    case Placed::Far: return ui_printf(ui_format("StatusPlaceFar", "%s: where the cursor is - %s"), place_label(), pl.missing.get());
    case Placed::Slot:
        return ui_printf(ui_format("StatusFlagSlot", "%s: onto the %s (Shift)"), place_label(),
                         nvid_of(pl.flag_host) == VID_STATION ? ui_text("WordStation", "station") : ui_text("WordFlagpole", "flagpole"));
    case Placed::Pole:
        if (pl.flag_no_slot)
            return ui_printf(ui_format("StatusFlagNoSlot", "%s: on a flagpole of its own - no flagpole or station near (Shift)"), place_label());
        return ui_printf(ui_format("StatusFlagPole", "%s: on a flagpole of its own (Shift: onto a flagpole or station near)"), place_label());
    default: return "";
    }
}

// The region of light water from the palette (VID 750). Its picture is drawn with the depth test - it
// shows where the ground's picture is lower than the region's z - and the missions' lie over a bed
// lower than them: l05's river is its 750 at level 40 over a bed at 0-27 (median 27, no water tiles in
// the map), l01's at 60 over a hollow down to 10. At the ground's own level (where a placed object
// goes) only its frame showed. Placed, it is lifted: over a light-water lake of the Water tool (a
// tile of VID 204 in its rectangle) to that water's level, the two one surface; elsewhere to
// WATER_SHEET levels above the highest ground under its rectangle, a flat sheet of water over the
// ground. Its rectangle stays where it was put (y goes up with z). The level it got, and the highest
// ground (-1 over a lake), for the status line.
constexpr int WATER_SHEET = 2;
constexpr float WATER_TILE = 128;   // the light water's tile (Region_Draw tiles its picture from the top-left)
std::pair<int, int> lift_water_region(uint8_t* o) {
    const float sx = at<float>(o, O_X), sy = at<float>(o, O_Y) - at<float>(o, O_Z);
    const float hw = at<float>(o, RG_WIDTH) / 2, hh = at<float>(o, RG_HEIGHT) / 2;
    int lake = -1;
    for_each_object([&](uint8_t* t) {
        if (lake >= 0 || removed(t) || nvid_of(t) != WATER_KINDS[0].nvid) return;   // a tile of light water: 128 px
        const float tx = at<float>(t, O_X), ty = at<float>(t, O_Y) - at<float>(t, O_Z);
        if (std::fabs(tx - sx) < hw + 64 && std::fabs(ty - sy) < hh + 64) lake = static_cast<int>(std::lround(at<float>(t, O_Z)));
    });
    int high = -1;
    if (lake < 0 && grid()) {
        // the cells whose ground shows in the rectangle (a cell's screen place is y - its level)
        const int x0 = (std::max)(0, static_cast<int>((sx - hw) / 8)), x1 = (std::min)(grid_width() - 1, static_cast<int>((sx + hw) / 8));
        const int y0 = (std::max)(0, static_cast<int>((sy - hh) / 8)), y1 = (std::min)(grid_height() - 1, static_cast<int>((sy + hh + 400) / 8));
        for (int cy = y0; cy <= y1; ++cy)
            for (int cx = x0; cx <= x1; ++cx) {
                const int g = ground_cell(cx, cy);
                if (std::fabs(cy * 8 + 4 - g - sy) <= hh) high = (std::max)(high, g);
            }
        if (high < 0) high = static_cast<int>(std::lround(at<float>(o, O_Z)));
    }
    const int level = lake >= 0 ? lake : high + WATER_SHEET;
    reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, sx, sy + level, static_cast<float>(level));
    patch::log("edit: light water region at %.0f,%.0f (%.0f x %.0f): level %d - %s %d", sx, sy, 2 * hw, 2 * hh, level,
               lake >= 0 ? "the light water lake's level, a tile in its rectangle" : "above the highest ground under it,", lake >= 0 ? lake : high);
    return {level, lake >= 0 ? -1 : high};
}

void place(POINT p) {
    const int nvid = place_nvid();
    if (nvid <= 0 && is_palette(entry())) {   // nothing picked yet
        panel_open_palette(entry().nvid == VEHICLES_NVID);
        return;
    }
    uint8_t* v = vid_by_number(nvid);
    if (!v) {
        MESSAGE("MsgNotLoaded", "VID %d is not loaded", nvid);
        return;
    }
    if (at<int>(v, V_CLASS) == B_ENGINE) {   // a car: on the track (trains, above)
        place_car(p);
        return;
    }
    const PlacePlan pl = plan_place(p, nvid, v);
    if (!pl.ok) {
        MESSAGE("MsgLabelReason", "%s: %s", place_label(), pl.why.get());
        return;
    }
    if (pl.how == Placed::Slot) {   // a flag into its host's slot, in the army chosen: one step of the history
        set_piece(pl.flag_host, pl.flag_slot, nvid, place_army());
        MESSAGE("MsgFlagSlot", "placed VID %d on VID %d at %.0f,%.0f army %d", nvid, nvid_of(pl.flag_host),
                at<float>(pl.flag_host, O_X), at<float>(pl.flag_host, O_Y), place_army());
        return;
    }
    const int made = pl.how == Placed::Pole ? VID_FLAGPOLE : nvid;   // a flag on a flagpole of its own
    const int direction = pl.how == Placed::Pole ? 0 : pl.direction;
    std::vector<uint8_t*> objects;
    uint8_t* o = create(made, pl.x, pl.y, pl.z, direction, place_army());
    if (!o) {
        MESSAGE("MsgNotCreated", "VID %d could not be created", made);
        return;
    }
    objects.push_back(o);
    if (entry().red) set_red(o, true);
    std::pair<int, int> water = {-1, -1};
    if (is_region(o)) {   // a region from the palette: a rectangle to start with, sized in its panel
        // the light water's picture is tiled in whole 128 px tiles from the rectangle's top-left corner
        // (Region_Draw), so a 192 px wide one drew 256 px of water, 64 past its frame: its size in tiles
        at<float>(o, RG_WIDTH) = made == VID_REGION_WATER ? 2.0f * WATER_TILE : 192;
        at<float>(o, RG_HEIGHT) = 128;
        if (made == VID_REGION_WATER) water = lift_water_region(o);   // its water over the ground
    }
    const std::vector<Socket> sockets = sockets_of(made, direction);   // a host with the missions' fit
    const std::vector<int> fit = default_fit(made);
    for (size_t i = 0; i < sockets.size() && i < fit.size(); ++i)
        if (fit[i])
            if (uint8_t* g = fit_gun(o, sockets[i], fit[i], army_of(o))) objects.push_back(g);
    for (const Piece& piece : pieces_of_kind(made, direction))   // a whole: its pieces (a flag's own pole: that flag)
        if (uint8_t* q = make_piece(o, piece, pl.how == Placed::Pole ? nvid : piece.nvid, army_of(o))) objects.push_back(q);
    std::vector<State> before = states(objects);
    for (State& s : before) s.present = false;
    commit({"OpPlace", "place"}, objects, before);
    if (g_random_turn) roll_turn();   // the next one turned anew (the preview shows it)
    g_selection = group_of(o);   // the new one is selected (L on a post, A, Del)
    // a building: the ground under it at its height, the ring around half way (map_tool.py place)
    if (class_of(o) == B_BUILDING || class_of(o) == B_DEPO) {
        g_undo.back().grid = flatten_under(o);
        step_paint(relief_for(g_undo.back().grid));
    }
    const bool on_track = pl.how == Placed::Track;
    if ((nvid == VID_DEPOT || nvid == VID_WORKSHOP) && on_track) {   // its push line and posts
        give_building_line(o);
        return;
    }
    if (nvid == VID_SEMAPHORE) {   // its own line (posts, below) - none away from the track
        give_post_line(o);
        MESSAGE("MsgPostPlaced", "placed a semaphore (%s) at %.0f,%.0f for the trains going %s, %s",
                red(o) ? ui_text("WordRed", "red") : ui_text("WordGreen", "green"), at<float>(o, O_X), at<float>(o, O_Y),
                way_name(at<int>(o, O_DIRECTION)), post_line_text(o));
        return;
    }
    if (nvid == VID_CRUSHER && crusher_end(o) == CRUSHER_NEVER) {
        MESSAGE("MsgCrusherNoTower", "no tower of its army - the crusher never stops; place a citadel or a tower");
        return;
    }
    if (water.first >= 0 && water.second < 0) {
        MESSAGE("MsgWaterRegionLake", "light water region at level %d, the level of the light water lake under it: one surface with it",
                water.first);
        return;
    }
    if (water.first >= 0) {
        MESSAGE("MsgWaterRegion", "light water region at level %d, %d above the highest ground under it (%d): a flat sheet of water over the ground - a lake with a shore is the Water and lava tool's",
                water.first, WATER_SHEET, water.second);
        return;
    }
    MESSAGE("MsgPlaced", "placed VID %d at %.0f,%.0f,%.0f direction %d army %d%s%s", made, at<float>(o, O_X), at<float>(o, O_Y),
            at<float>(o, O_Z), direction, army_of(o), entry().red ? ui_text("WordRedSuffix", " red") : "",
            on_track                  ? ui_text("MsgOnTrack", " - on the track")
            : pl.how == Placed::Far   ? ui_text("MsgPlacedFar", " - no track near it: where the cursor is")
            : pl.how == Placed::Shift ? ui_text("MsgPlacedFree", " - where the cursor is (Shift)")
            : pl.how == Placed::Pole  ? ui_text("MsgFlagOwnPole", " - a flagpole with the flag")
                                      : "");
}

// ---- copy, paste, duplicate ----
//
// Ctrl+C copies the selection - the object and what goes with it (a host's guns, a whole's pieces) -,
// Ctrl+V puts a copy where the cursor is (on the grid when it is on), Ctrl+D one beside the original
// (its width and 8 px to the right; whole steps of the grid when it is on), each one step of the history,
// the copy selected in the Select tool. A copy has the original's VID, turn, army, height above the
// ground, a post's red, a region's size and kind, a unit's behave and a factory's build list; not its
// links - a factory or repair point pasted gets no push line, a post no line of its own (the track's
// objects snap when they are dragged onto it). Not copied: rails (the Track tool lays them) and train
// cars (they stand on their rails).
//
// The copy goes onto the Windows clipboard as well (GitHub issue #21, idea 3), so Ctrl+V pastes it in
// another game's editor running beside this one: in a format of its own (`clip_bytes`, "OpenLocoland
// editor objects": a header with its version and every object as Clip holds it - its VID and class, its
// place from the first object, its height above the ground, turn, army, a post's red, a region's size and
// kind, a unit's behave, a factory's list, a frozen frame, the host of a gun or piece) and as text, a line
// an object, for a look at what was copied. Ctrl+V takes the clipboard's objects when it has them, else
// this game's last copy (something else copied since, in another program). A clipboard of another version
// of the format or not whole is refused with a message, and a VID this game does not have, or has as
// another class (a changed objects.res), is left out and named.
struct Clip {
    int nvid;
    float dx, dy, lift;   // from the first object; its height above the ground
    State state;
    int host = -1;        // a gun or piece of a host copied with it: that host's index in the clip
};
std::vector<Clip> g_clip;

UiText why_not_copied(uint8_t* o) {
    if (class_of(o) == B_RAIL) return {"MsgCopyRail", "a rail is not copied - the Track tool lays track"};
    if (is_car(o)) return {"MsgCopyCar", "a train car is not copied - it stands on its rails (Vehicles places one)"};
    return {};
}

bool clip_of(const std::vector<uint8_t*>& objects, std::vector<Clip>& clip) {
    clip.clear();
    if (objects.empty() || removed(objects[0])) {
        MESSAGE("MsgCopyNothing", "nothing selected to copy (Select: a click on an object)");
        return false;
    }
    const UiText why = why_not_copied(objects[0]);
    if (why.english[0]) {
        MESSAGE("MsgCopyNot", "VID %d: %s", nvid_of(objects[0]), why.get());
        return false;
    }
    const float bx = at<float>(objects[0], O_X), by = at<float>(objects[0], O_Y);
    std::vector<uint8_t*> kept;
    for (uint8_t* o : objects)
        if (!removed(o)) {
            clip.push_back({nvid_of(o), at<float>(o, O_X) - bx, at<float>(o, O_Y) - by, lift_of(o), state_of(o)});
            kept.push_back(o);
        }
    for (size_t i = 0; i < kept.size(); ++i)   // the copy's guns and pieces are the copied host's
        if (uint8_t* host = host_of(kept[i])) {
            const auto k = std::find(kept.begin(), kept.end(), host);
            if (k != kept.end()) clip[i].host = static_cast<int>(k - kept.begin());
        }
    return !clip.empty();
}

// The clipboard's format: "OLOB", its version, the copying game's process, the count, then per object
// the fields below (little-endian, ints and floats of 4 bytes) and its factory list.
constexpr uint32_t CLIP_MAGIC = 0x424f4c4f, CLIP_VERSION = 1;
constexpr uint32_t CLIP_MAX_OBJECTS = 4096, CLIP_MAX_ITEMS = 256;
UINT clip_format() {
    static const UINT format = RegisterClipboardFormatA("OpenLocoland editor objects");
    return format;
}

HWND game_window() { return world() ? at<HWND>(world(), 0x214) : nullptr; }   // World.hwnd

struct ClipWriter {
    std::string bytes;
    template <typename T> void put(T v) { bytes.append(reinterpret_cast<const char*>(&v), sizeof v); }
};
struct ClipReader {
    const std::string& bytes;
    size_t pos = 0;
    bool ok = true;
    template <typename T> T get() {
        T v{};
        if (pos + sizeof v > bytes.size()) ok = false;
        else std::memcpy(&v, bytes.data() + pos, sizeof v);
        pos += sizeof v;
        return v;
    }
};

std::string clip_bytes(const std::vector<Clip>& clip) {
    ClipWriter w;
    w.put(CLIP_MAGIC);
    w.put(CLIP_VERSION);
    w.put(static_cast<uint32_t>(GetCurrentProcessId()));
    w.put(static_cast<uint32_t>(clip.size()));
    for (const Clip& c : clip) {
        const State& st = c.state;
        uint8_t* v = vid_by_number(c.nvid);
        w.put(static_cast<int32_t>(c.nvid));
        w.put(static_cast<int32_t>(v ? at<int>(v, V_CLASS) : -1));
        w.put(c.dx);
        w.put(c.dy);
        w.put(c.lift);
        w.put(static_cast<int32_t>(c.host));
        w.put(st.z);
        w.put(static_cast<int32_t>(st.direction));
        w.put(static_cast<int32_t>(st.army));
        w.put(static_cast<uint8_t>(st.red));
        w.put(static_cast<uint8_t>(st.region));
        w.put(static_cast<uint8_t>(st.unit));
        w.put(static_cast<uint8_t>(st.factory));
        w.put(st.region_w);
        w.put(st.region_h);
        w.put(st.region_flags);
        w.put(st.fog_colour);
        w.put(static_cast<int32_t>(st.fog_low));
        w.put(static_cast<int32_t>(st.fog_high));
        w.put(static_cast<int32_t>(st.splash));
        w.put(static_cast<int32_t>(st.behave));
        w.put(static_cast<int32_t>(st.frozen));
        w.put(static_cast<uint32_t>(st.items.size()));
        for (short n : st.items) w.put(static_cast<int16_t>(n));
    }
    return w.bytes;
}

// The text form: what was copied, a line an object.
std::wstring clip_text(const std::vector<Clip>& clip) {
    std::wstring text = L"OpenLocoland editor objects\r\n";
    for (const Clip& c : clip) {
        wchar_t line[160];
        std::swprintf(line, 160, L"VID %d at %+.0f,%+.0f, %.0f above the ground, direction %d, army %d%ls%ls\r\n", c.nvid, c.dx, c.dy, c.lift,
                      c.state.direction, c.state.army, c.host >= 0 ? L", in its host" : L"", c.state.frozen >= 0 ? L", frozen" : L"");
        text += line;
    }
    return text;
}

// Puts the copy onto the clipboard; false when Windows would not take it.
bool clip_to_clipboard(const std::vector<Clip>& clip) {
    const std::string bytes = clip_bytes(clip);
    const std::wstring text = clip_text(clip);
    if (!clip_format() || !OpenClipboard(game_window())) return false;
    EmptyClipboard();
    bool ok = false;
    if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes.size())) {
        std::memcpy(GlobalLock(memory), bytes.data(), bytes.size());
        GlobalUnlock(memory);
        ok = SetClipboardData(clip_format(), memory) != nullptr;
        if (!ok) GlobalFree(memory);
    }
    if (HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, (text.size() + 1) * sizeof(wchar_t))) {
        std::memcpy(GlobalLock(memory), text.c_str(), (text.size() + 1) * sizeof(wchar_t));
        GlobalUnlock(memory);
        if (!SetClipboardData(CF_UNICODETEXT, memory)) GlobalFree(memory);
    }
    CloseClipboard();
    return ok;
}

// The clipboard's objects: 1 read into `clip` (`other`: copied in another game), 0 none there, -1 there
// but refused (the message said why).
int clip_from_clipboard(std::vector<Clip>& clip, bool& other) {
    if (!clip_format() || !IsClipboardFormatAvailable(clip_format()) || !OpenClipboard(game_window())) return 0;
    std::string bytes;
    if (HANDLE memory = GetClipboardData(clip_format())) {
        if (const void* data = GlobalLock(memory)) {
            bytes.assign(static_cast<const char*>(data), GlobalSize(memory));
            GlobalUnlock(memory);
        }
    }
    CloseClipboard();
    ClipReader r{bytes};
    const uint32_t magic = r.get<uint32_t>(), version = r.get<uint32_t>(), process = r.get<uint32_t>(), count = r.get<uint32_t>();
    if (!r.ok || magic != CLIP_MAGIC || version != CLIP_VERSION) {
        patch::log("edit: the clipboard's objects refused - format %08X version %u, this editor reads version %u", magic, version,
                   CLIP_VERSION);
        MESSAGE("MsgClipVersion", "the clipboard holds objects of another version of the editor (%u, this one reads %u) - nothing pasted",
                version, CLIP_VERSION);
        return -1;
    }
    other = process != GetCurrentProcessId();
    std::vector<Clip> read;
    std::string left_out;
    for (uint32_t i = 0; i < count && i < CLIP_MAX_OBJECTS && r.ok; ++i) {
        Clip c{};
        State& st = c.state;
        c.nvid = r.get<int32_t>();
        const int vid_class = r.get<int32_t>();
        c.dx = r.get<float>();
        c.dy = r.get<float>();
        c.lift = r.get<float>();
        c.host = r.get<int32_t>();
        st.z = r.get<float>();
        st.direction = r.get<int32_t>();
        st.army = r.get<int32_t>() & 3;
        st.red = r.get<uint8_t>() != 0;
        st.region = r.get<uint8_t>() != 0;
        st.unit = r.get<uint8_t>() != 0;
        st.factory = r.get<uint8_t>() != 0;
        st.region_w = r.get<float>();
        st.region_h = r.get<float>();
        st.region_flags = r.get<uint32_t>();
        st.fog_colour = r.get<uint32_t>();
        st.fog_low = r.get<int32_t>();
        st.fog_high = r.get<int32_t>();
        st.splash = r.get<int32_t>();
        st.behave = r.get<int32_t>();
        st.frozen = r.get<int32_t>();
        const uint32_t items = r.get<uint32_t>();
        if (items > CLIP_MAX_ITEMS) r.ok = false;
        for (uint32_t k = 0; k < items && r.ok; ++k) st.items.push_back(r.get<int16_t>());
        if (!r.ok) break;
        st.present = true;
        uint8_t* v = vid_by_number(c.nvid);
        if (!v || at<int>(v, V_CLASS) != vid_class || !std::isfinite(c.dx) || !std::isfinite(c.dy) || !std::isfinite(c.lift) ||
            !std::isfinite(st.z)) {   // not this game's VID
            left_out += (left_out.empty() ? "" : ", ") + std::to_string(c.nvid);
            c.nvid = -1;   // kept for the hosts' indices, not made
        }
        read.push_back(c);
    }
    if (!r.ok || read.size() != count || count == 0) {
        patch::log("edit: the clipboard's objects refused - %u objects announced, %u whole", count, static_cast<unsigned>(read.size()));
        MESSAGE("MsgClipBroken", "the clipboard's objects are not whole - nothing pasted");
        return -1;
    }
    for (Clip& c : read)
        if (c.host < -1 || c.host >= static_cast<int>(read.size())) c.host = -1;
    for (Clip& c : read)   // a gun or a piece goes with its host
        if (c.host >= 0 && read[c.host].nvid < 0) c.nvid = -1;
    if (!left_out.empty()) {
        patch::log("edit: the clipboard's VIDs %s are not this game's - left out", left_out.c_str());
        MESSAGE("MsgClipVids", "VID %s of the clipboard is not in this game - left out", left_out.c_str());
    }
    clip = read;
    return 1;
}

void copy_selection() {
    if (!clip_of(g_selection, g_clip)) return;
    const bool shared = clip_to_clipboard(g_clip);
    patch::log("edit: copy - %u objects%s", static_cast<unsigned>(g_clip.size()),
               shared ? ", on the clipboard too" : ", the clipboard would not take them");
    MESSAGE("MsgCopied", "copied VID %d%s - Ctrl+V puts it where the cursor is, in another editor too", g_clip[0].nvid,
            g_clip.size() > 1 ? ui_printf(ui_format("MsgAndMore", " and %u more"), static_cast<unsigned>(g_clip.size() - 1)).c_str() : "");
}

// The clip with its first object at the map point x, y.
void paste_at(const std::vector<Clip>& clip, float x, float y, const UiText& what) {
    std::vector<uint8_t*> made, made_of(clip.size(), nullptr);   // made_of: by the clip's index
    for (size_t ci = 0; ci < clip.size(); ++ci) {
        const Clip& c = clip[ci];
        uint8_t* v = c.nvid >= 0 ? vid_by_number(c.nvid) : nullptr;
        if (!v) continue;
        const float px = x + c.dx, py = y + c.dy;
        const float pz = c.state.region ? c.state.z : ground_z(v, px, py) + (vid_liftable(v) ? c.lift : 0.0f);
        uint8_t* o = create(c.nvid, px, py, pz, c.state.direction, c.state.army);
        if (!o) continue;
        State st = c.state;
        st.x = px, st.y = py, st.z = pz;
        st.present = true;
        st.car = false;
        apply(o, st);
        made.push_back(o);
        made_of[ci] = o;
    }
    for (size_t ci = 0; ci < clip.size(); ++ci)
        if (clip[ci].host >= 0 && made_of[ci] && made_of[clip[ci].host]) own_part(made_of[ci], made_of[clip[ci].host]);
    if (made.empty()) {
        MESSAGE("MsgNotCreated", "VID %d could not be created", clip[0].nvid);
        return;
    }
    std::vector<State> before = states(made);
    for (State& b : before) b.present = false;
    commit(what, made, before);
    if (class_of(made[0]) == B_BUILDING || class_of(made[0]) == B_DEPO) {   // as placed: the ground under it at its height
        g_undo.back().grid = flatten_under(made[0]);
        step_paint(relief_for(g_undo.back().grid));
    }
    choose_entry(0);   // Select: the copy can be dragged at once
    g_selection = group_of(made[0]);
    MESSAGE("MsgPasted", "pasted VID %d at %.0f,%.0f%s", nvid_of(made[0]), at<float>(made[0], O_X), at<float>(made[0], O_Y),
            made.size() > 1 ? ui_printf(ui_format("MsgAndMore", " and %u more"), static_cast<unsigned>(made.size() - 1)).c_str() : "");
}

void paste() {
    std::vector<Clip> clip;
    bool other = false;
    const int shared = clip_from_clipboard(clip, other);
    if (shared < 0) return;
    if (shared == 0) clip = g_clip;   // nothing of ours on the clipboard: this game's last copy
    if (clip.empty()) {
        MESSAGE("MsgPasteNothing", "nothing copied yet (Ctrl+C copies the selected object)");
        return;
    }
    if (shared && other) patch::log("edit: paste - %u objects from the clipboard, copied in another game", static_cast<unsigned>(clip.size()));
    // the first object made stands where the cursor is (the copy's first may have been left out)
    size_t first = 0;
    while (first < clip.size() && clip[first].nvid < 0) ++first;
    if (first == clip.size()) return;   // every VID left out (said)
    float x, y, z;
    map_point(g_mouse, vid_by_number(clip[first].nvid), x, y, z);
    grid_snap(x, y);
    paste_at(clip, x - clip[first].dx, y - clip[first].dy, {"OpPaste", "paste"});
}

void duplicate() {
    std::vector<Clip> clip;
    if (!clip_of(g_selection, clip)) return;
    uint8_t* v = vid_by_number(clip[0].nvid);
    float dx = (std::max)(16.0f, (v ? at<float>(v, V_SIZE_X) : 0) + 8);
    if (g_grid_on && g_grid_size > 1) dx = std::ceil(dx / g_grid_size) * g_grid_size;
    paste_at(clip, clip[0].state.x + dx, clip[0].state.y, {"OpDuplicate", "duplicate"});
}

// ---- the track ----
//
// The Track tool lays rails (VID 610) step by step along points of the rail lattice: the
// first click starts a line (at the end of a rail of the map, or a point of the lattice the
// map's rails are on), every next click lays the rail to the point of the lattice nearest to
// the cursor - one of the steps of the 12 shapes - when the rules of rail_rules.h (the same
// as map_tool.py's) let it; the preview shows that rail and its end (green where it joins the track), or red with the
// reason. The right button or Esc ends the line (and then the tool); a click of the middle button
// (which pans the map when dragged) deletes the rail under the cursor (delete_rail_at_cursor - a line
// being laid goes back with its last rail). A rail is created with World CreateObject:
// Rail_Construct runs ACT_CHANGE_DIRECTION, which puts its points and links them to the rails
// at its ends. The ground under it is flattened as map_tool.py track does (the cells it
// crosses to the track's level, the cells around half way), through World_SetGroundZ, and the
// step can be undone (the rail and the cells).
//
// The kinds of rail (V): the plain one (610), the swamp's (600: the missions lay it on the swamp's wooden
// supports, VID 602, 28 below it, over the swamp's ground - l06-l08 - which is left as it is; its points
// stand 7 above it, not 10; what goes under any rail is UNDER IT's, below), the ice rails (613: rails on light trestles, their points 18 above it - no mission has them,
// the engine treats them as any rail), and the destroyed ones of the three (611, 601, 614: the death
// VIDs of the others; Rail_Action marks their points broken - trains slow down there and the repair
// car mends them as it passes). A rail's points stand its VID's altitude above it (rail_altitude). A
// ramp (PgUp: the next rail climbs, PgDn: it descends) is the same shape in a frame of the groups 1
// or 2, which raise one of its points by sizeZ 11 (rail_rules.h): the line goes on 11 higher or
// lower and the ground under the ramp slopes with it; its bed is the bed VID in the same direction
// (the beds have the rail's 37 frames - the missions' 98 ramps of l11, l12 and l15 have them so).

std::vector<rail::Point> g_line;   // the points of the line being laid
std::vector<rail::Vec> g_line_ends;   // the end vector of each of its rails at its far end
int g_line_level = 0;              // its ground level (plain rails stand 4 below, their points 6 above)
bool g_line_level_known = false;   // false until the first rail of a new line is laid
// the line's ground so far: the cells its rails cross and every cell's height before the line,
// so a line laid in one go flattens exactly as map_tool.py track does for the whole track
std::set<rail::Cell> g_line_cells;
std::map<rail::Cell, short> g_line_original;
int g_line_nvid = VID_RAIL;

// The Track tool's row shows them in this order, each its icon: frames 0-5 of the palette's icons (VID 944,
// tools/patch_data.py RAIL_ICON_KINDS, the same order).
constexpr int RAIL_KINDS[] = {610, 600, 611, 601, 613, 614};
constexpr int RAIL_KIND_COUNT = static_cast<int>(sizeof RAIL_KINDS / sizeof RAIL_KINDS[0]);
const char* const RAIL_KIND_KEYS[] = {"RailPlain", "RailSwamp", "RailDestroyed", "RailSwampDestroyed", "RailIce", "RailIceDestroyed"};
const char* const RAIL_KIND_NAMES[] = {"plain", "swamp", "destroyed", "destroyed swamp", "ice", "destroyed ice"};
constexpr int VID_EMBANKMENT = 602;
constexpr int SWAMP_LIFT = 29;   // a new line on the supports: its level above the ground (a swamp rail 28 above it)
// A new line on the supports over water: its level above the water's. The missions' swamp rails stand 11 (l06), 17 (l08)
// and 25 (l07) over their swamp water, their supports 17, 11 and 2 under its surface: l08's, the middle and most of them.
constexpr int SUPPORTS_WATER_LIFT = 18;
int g_rail_kind = 0;
int g_ramp = 0;                  // the rails laid climb (1), descend (-1) or stay flat (0) - a mode, until changed
// A cell whose ground is more than this below a new rail's level has the rail above it (raised): the
// Track tool leaves it. Within it the rail lies on the ground (its level the ground's, the rails 4
// below the surface - l11: the GRID 6 above its rails), and the cell goes to the level.
constexpr int FLAT_SLACK = 4;
// The ground under rails above it (G in the Track tool, the row's GROUND UNDER RISING RAILS): left as it
// is (the default, the user's rule of 2026-11-05), or raised to the rails as a cutting is lowered to
// them - HARD: the cells the rail crosses to its level and the ring around half way (the cutting's
// rule the other way up), SOFT: and a wider slope round them, RAISE_RING cells, a smoothstep down to the
// ground (issue #5). Undone with the rail, the picture following as for the flattening.
enum class Raise { Off, Soft, Hard };
Raise g_raise_ground = Raise::Off;
constexpr int RAISE_RING = 3;

bool swamp_rail(int nvid) { return nvid == 600 || nvid == 601; }
bool destroyed_rail(int nvid) { return nvid == 611 || nvid == 601 || nvid == 614; }
constexpr size_t V_ALTITUDE = 0x60;
// The height of a rail's points over it: its VID's altitude (Rail_Action) - 10 plain, 7 swamp, 18 ice.
int rail_altitude(int nvid) {
    if (uint8_t* v = vid_by_number(nvid)) return static_cast<int>(at<float>(v, V_ALTITUDE));
    return swamp_rail(nvid) ? 7 : rail::ALTITUDE;
}
// A kind of rail's icon in VID 944 (its place in RAIL_KINDS), -1 when the atlas has none.
int rail_icon(int nvid) {
    for (int k = 0; k < RAIL_KIND_COUNT; ++k)
        if (RAIL_KINDS[k] == nvid) return k < palette_first_frame() ? k : -1;
    return -1;
}
const char* rail_kind_name(int nvid) {
    for (int k = 0; k < RAIL_KIND_COUNT; ++k)
        if (RAIL_KINDS[k] == nvid) return ui_text(RAIL_KIND_KEYS[k], RAIL_KIND_NAMES[k]);
    return "?";
}
// The Track tool's row as two free choices that combine (the maintainer's design of 2026-11-30, his notes after testing
// it the same day: "for each kind of track, a choice whether to lay a bed or supports"): RAIL - plain (610), swamp (600)
// or ice (613), whole or destroyed (611, 601, 614) - and UNDER IT - nothing, a gravel bed (g_bed's kind; B switches it
// on and off, the kind kept), the swamp's wooden supports (602, under any rails) or a rail bridge's pieces (776, 777,
// 191, the Bridges tool's chains under the line's straights). The ice rails' trestles are part of their own picture, so
// for them UNDER IT adds only what is chosen besides. Before, the swamp rails always had the supports and the ice rails
// nothing, and the supports went under nothing else.
enum class Under { Nothing, Bed, Supports, Bridge };
Under g_under = Under::Bed;
bool g_bed_on = true;              // the bed's switch as B and the row last left it (V's plain rails take it)
constexpr int RAIL_BRIDGES[] = {776, 777, 191};   // the bridges rails lie on (editor_bridges.cpp: `rails`)
constexpr int RAIL_BRIDGE_COUNT = static_cast<int>(sizeof RAIL_BRIDGES / sizeof RAIL_BRIDGES[0]);
int g_under_bridge = 0;            // UNDER IT: BRIDGE - which of RAIL_BRIDGES
bool ice_rail(int nvid) { return nvid == 613 || nvid == 614; }
int rail_family(int nvid) { return swamp_rail(nvid) ? 600 : ice_rail(nvid) ? 613 : 610; }   // the whole kind of its family
int rail_of_family(int family, bool destroyed) { return destroyed ? (family == 600 ? 601 : family == 613 ? 614 : 611) : family; }
Under under_rail() { return g_under; }
void set_bed_kind(int k);
int bed_kind_now();
const char* bed_kind_label(int k);
const char* bed_kind_name(int k);
void rail_kind_message();
void under_changed();   // below, after snap: a new line's level before its first rail follows the choice
void choose_rail(int nvid) {
    for (int k = 0; k < RAIL_KIND_COUNT; ++k)
        if (RAIL_KINDS[k] == nvid) g_rail_kind = k;
}
// RAIL: whole or destroyed of the kind chosen; the kind (plain, swamp, ice) whole or destroyed as chosen.
void set_rail(bool destroyed) {
    choose_rail(rail_of_family(rail_family(RAIL_KINDS[g_rail_kind]), destroyed));
    rail_kind_message();
}
// UNDER IT's usual choice for a kind, as the kinds were before the two choices (V): plain rails the bed as B left it,
// swamp rails the supports, ice rails nothing besides their trestles. A kind picked in the row leaves UNDER IT as it is.
Under usual_under(int nvid) { return swamp_rail(nvid) ? Under::Supports : ice_rail(nvid) ? Under::Nothing : g_bed_on ? Under::Bed : Under::Nothing; }
void set_rail_family(int family) {
    choose_rail(rail_of_family(family, destroyed_rail(RAIL_KINDS[g_rail_kind])));
    rail_kind_message();
}
// UNDER IT: a bed of kind `bed` (-1: the last one), nothing (the bed off, its kind kept), the supports, a bridge
// (`bridge`: its place in RAIL_BRIDGES, -1 the last one). The rails stay as they are.
void set_under(Under u, int bed = -1, int bridge = -1) {
    g_under = u;
    if (u == Under::Bed) set_bed_kind(bed >= 0 ? bed : bed_kind_now());
    if (u == Under::Bed || u == Under::Nothing) g_bed_on = u == Under::Bed;
    if (u == Under::Bridge && bridge >= 0) g_under_bridge = bridge % RAIL_BRIDGE_COUNT;
    rail_kind_message();
}
// V: the six kinds as they were before the two choices - plain and destroyed with the bed as B left it, swamp on the
// supports, ice on nothing besides its trestles.
void next_rail_kind() {
    g_rail_kind = (g_rail_kind + 1) % RAIL_KIND_COUNT;
    g_under = usual_under(RAIL_KINDS[g_rail_kind]);
    rail_kind_message();
}

// What UNDER IT lays, in words (the bridge's: under_bridge_name, after the Bridges tool).
std::string under_bridge_name();
std::string under_name() {
    switch (g_under) {
    case Under::Bed: return bed_kind_name(bed_kind_of(g_bed));
    case Under::Supports: return ui_text("WordSwampSupports", "the swamp's wooden supports (602)");
    case Under::Bridge: return under_bridge_name();
    default: return ui_text("WordNone", "none");
    }
}

// What new rails are now: their kind and VID and what goes under them.
void rail_kind_message() {
    under_changed();
    const int nvid = RAIL_KINDS[g_rail_kind];
    MESSAGE("MsgRailUnder", "track: %s rails (VID %d), under them: %s", rail_kind_name(nvid), nvid,
            (under_name() + (ice_rail(nvid) ? ui_text("WordIceTrestlesToo", " (and the ice rails' own trestles)") : "")).c_str());
}

// UNDER IT's pictures in VID 944, after the kinds of rail and of water (tools/patch_data.py UNDER_ICON_KINDS): the four
// beds, then the supports - each with a short piece of plain rail lying on it. -1 when the atlas has none.
int under_icon(int k) {
    const int frame = RAIL_KIND_COUNT + WATER_KIND_COUNT + k;
    return k >= 0 && k <= BED_KINDS && frame < palette_first_frame() ? frame : -1;
}

// The z of a rail of the line (its points stand at the line's level + 6, whatever the VID's altitude).
float line_rail_z(int nvid) { return g_line_level + 6.0f - rail_altitude(nvid); }

// The direction of a step's rail: its flat shape, or as a ramp - climbing raises the far end,
// descending the near one (the rail itself then stands RAMP lower).
int step_direction(const rail::Segment& s, rail::Point from, int ramp) {
    if (!ramp) return rail::DIRECTION[s.shape];
    const bool from_end0 = rail::close(s.end0.x, from.x) && rail::close(s.end0.y, from.y);
    const bool raise_end0 = ramp > 0 ? !from_end0 : from_end0;
    return (s.shape + (raise_end0 ? 12 : 24)) * 256 / rail::FRAMES;
}

struct RailObject {
    uint8_t* object;
    rail::Rail rail;
};

// The rails of the level, from the layer lists: a rail deleted or undone (ACT_UNDO_REMOVE) has left them, the
// rail network (rail_take_out) and the save, so none of the Track tool's answers - the 6-link limit, the start's
// direction, the marks, the dot, the snap, Check the track - sees it (checked in the game, the review of
// 2026-11-12, finding 4: a rail refused at a 6-link point is laid once one of the six is deleted or undone).
std::vector<RailObject> map_rails() {
    std::vector<RailObject> out;
    for_each_object([&](uint8_t* o) {
        if (class_of(o) != B_RAIL) return;
        // rail_of counts the plain rail's altitude: a swamp rail's points stand 3 lower
        const float z = at<float>(o, O_Z) + rail_altitude(nvid_of(o)) - rail::ALTITUDE;
        out.push_back({o, rail::rail_of(at<float>(o, O_X), at<float>(o, O_Y), z, at<int>(o, O_DIRECTION))});
    });
    return out;
}

std::vector<rail::Rail> rails_of(const std::vector<RailObject>& objects) {
    std::vector<rail::Rail> out;
    for (const RailObject& r : objects) out.push_back(r.rail);
    return out;
}

// ---- the track's joints (issue #7: "looks connected but is not") ----
//
// Two rails link only where the engine's rule links them (rail_rules.h end_state: their ends opposite
// at the same height, or their points within 2 px), and a joint can be linked yet only a place to turn
// round (a V). The Track tool shows every end of track: a small yellow mark at a rail end that is the
// end of a track (rail::End::Loose - a siding, the main line beyond the map's edge: the missions have 2
// to 40 each) and a bigger red one where the track looks joined and is not, or turns the trains round -
// a near miss (an end within 8 px of another rail), rails meeting at two heights, at an angle the engine
// does not link (a dead end), a V, a point of more than 6 links; the status line counts them, and Check
// the track (the Menu) goes through them one by one. Rails laid twice are listed by the check only (the
// engine just shares their points). The same report as map_tool.py check-track (rail::network_report);
// it is a view: it adds nothing to the history and changes nothing of the map. Kept while the rails
// are the same (a hash of every rail's place, height, direction and VID in the map's order, taken once a
// frame), so a frame costs a walk over the rails; a change of the track computes it again (The Factory: see
// the log's "track joints" line for the time).
//
// Whether an end joins is the rail network's answer (issue #24, rail_net.h), not the look of the track:
// the rails laid one by one in the map's order, as loading builds the network for Run the level and a
// played map, and at each end whether a train going toward it finds a link on within 0x20 of its way. The
// look of the track (rail::track_report) only names what is wrong where the network has no way on - before,
// an end whose look-out landed near another rail's point counted as joined, and a diagonal ending in the
// middle of a curve laid after it, or two diagonals whose tips were a step apart, showed no mark while the
// trains found no way on there.
struct TrackJoints {
    bool valid = false;
    uint64_t signature = 0;
    std::vector<rail::Problem> report;   // with the loose ends
    std::vector<float> draw_z;           // the height each is drawn at (its rail's z at that end)
    int loose = 0, look = 0, twice = 0;  // the ends of track; the places to look at (not the rails laid twice); those
    int counts[7] = {};                  // by rail::Joint
    rail::Network net;                   // the map's rails laid in its order (the preview lays its run on it)
    int live_differs = -1;               // rail ends where g_railMap answers otherwise (the order of laying in this session)
} g_joints;

// ---- the rail network as loading builds it (rail_net.h) ----
constexpr uintptr_t RAIL_LIFT_SET = 0x4a9d80, RAIL_LIFT0 = 0x4a9d84, RAIL_LIFT1 = 0x4a9d94;   // Rail_Action's ramp tables

// What Rail_Action reads of a rail VID; the ramp tables as the engine's first rail filled them (or will).
rail::RailVid rail_vid(uint8_t* v) {
    rail::RailVid r;
    if (!v) return r;
    r.size_x = at<float>(v, V_SIZE_X);
    r.size_y = at<float>(v, V_SIZE_Y);
    r.altitude = at<float>(v, V_ALTITUDE);
    r.dir_half_step = at<int>(v, V_DIR_HALF_STEP);
    r.frames = at<int>(v, V_ND_DIR);
    const uint8_t set = *reinterpret_cast<const uint8_t*>(RAIL_LIFT_SET);
    const float size_z = at<float>(v, V_SIZE_Z);
    for (int g = 0; g < 4; ++g) {
        r.lift0[g] = set & 1 ? reinterpret_cast<const float*>(RAIL_LIFT0)[g] : g == 1 ? size_z : 0.0f;
        r.lift1[g] = set & 2 ? reinterpret_cast<const float*>(RAIL_LIFT1)[g] : g == 2 ? size_z : 0.0f;
    }
    return r;
}

// The same question asked of g_railMap itself (a check of the network above, logged when they differ).
rail::Way live_way(uint8_t* d, uint8_t* f) {
    if (!d || !f || d == f) return rail::Way::None;
    auto link_dot = [](uint8_t* p, int k) { return at<uint8_t*>(p, DOT_LINKS + k * DOT_LINK_SIZE + LINK_DOT); };
    auto link_dir = [](uint8_t* p, int k) { return static_cast<int>(at<uint8_t>(p, DOT_LINKS + k * DOT_LINK_SIZE + LINK_DIRECTION)); };
    int arrival = -1;
    for (int k = 0; k < at<int>(f, DOT_LINK_COUNT) && k < rail::MAX_LINKS; ++k)
        if (link_dot(f, k) == d) arrival = link_dir(f, k);
    if (arrival < 0) arrival = rail::direction_of(at<int>(d, DOT_X) - at<int>(f, DOT_X), at<int>(d, DOT_Y) - at<int>(f, DOT_Y));
    bool other = false;
    for (int k = 0; k < at<int>(d, DOT_LINK_COUNT) && k < rail::MAX_LINKS; ++k) {
        if (link_dot(d, k) == f) continue;
        other = true;
        const int a = (arrival - link_dir(d, k)) & 0xff, b = (link_dir(d, k) - arrival) & 0xff;
        if ((std::min)(a, b) < 0x20) return rail::Way::Pass;
    }
    return other ? rail::Way::Turn : rail::Way::None;
}

// draw_overlay's frames: while it draws, track_joints walks the rails once a frame (the marks, the status
// line and the preview's snap ask for it); a click, a key or an undo between frames walks them again
unsigned g_overlay_frame = 0;
bool g_overlay_drawing = false;

const TrackJoints& track_joints() {
    static unsigned walked = ~0u;
    if (g_joints.valid && g_overlay_drawing && walked == g_overlay_frame) return g_joints;   // walked this frame already
    walked = g_overlay_drawing ? g_overlay_frame : ~0u;
    const std::vector<RailObject> objects = map_rails();
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    mix(objects.size());
    for (const RailObject& r : objects) {
        float f[3] = {at<float>(r.object, O_X), at<float>(r.object, O_Y), at<float>(r.object, O_Z)};
        uint32_t bits[3];
        std::memcpy(bits, f, sizeof bits);
        for (uint32_t b : bits) mix(b);
        mix(static_cast<uint32_t>(at<int>(r.object, O_DIRECTION)));
        mix(static_cast<uint32_t>(nvid_of(r.object)));
    }
    if (g_joints.valid && h == g_joints.signature) return g_joints;
    LARGE_INTEGER t0, t1, hz;
    QueryPerformanceCounter(&t0);
    TrackJoints j;
    j.valid = true;
    j.signature = h;
    std::vector<std::pair<int, int>> nodes;   // each rail's points in j.net
    {
        std::map<uint8_t*, rail::RailVid> vids;
        for (const RailObject& r : objects) {
            uint8_t* v = vid_of(r.object);
            auto found = vids.find(v);
            if (found == vids.end()) found = vids.emplace(v, rail_vid(v)).first;
            nodes.push_back(j.net.lay(at<float>(r.object, O_X), at<float>(r.object, O_Y), at<float>(r.object, O_Z), at<int>(r.object, O_DIRECTION),
                                      found->second));
        }
    }
    j.report = rail::network_report(rails_of(objects), j.net, nodes);
    // g_railMap asked the same: it answers otherwise only where rails were laid in this session in another order than
    // the map's (a rail put back by an undo links again then) - the next load builds it in the map's order
    j.live_differs = 0;
    std::string differ;
    for (size_t n = 0; n < objects.size(); ++n)
        for (int i = 0; i < 2; ++i) {
            const rail::Way live = live_way(rail_node(objects[n].object, i), rail_node(objects[n].object, 1 - i));
            const rail::Way built = j.net.way(i ? nodes[n].second : nodes[n].first, i ? nodes[n].first : nodes[n].second);
            if (live == built) continue;
            if (++j.live_differs <= 4) {
                const rail::Point e = rail::end_of(objects[n].rail, i);
                differ += ui_printf(" %.1f,%.1f (here %s, in the map's order %s)", e.x, e.y, rail::way_code(live), rail::way_code(built));
            }
        }
    if (j.live_differs && (j.live_differs != g_joints.live_differs || g_test))
        patch::log("edit: track joints: the network laid in this session differs from the map's order at %d rail ends:%s", j.live_differs, differ.c_str());
    for (const rail::Problem& p : j.report) {
        ++j.counts[static_cast<int>(p.kind)];
        if (p.kind == rail::Joint::Loose) ++j.loose;
        else if (p.kind == rail::Joint::Twice) ++j.twice;
        else ++j.look;
        const int nvid = p.rail >= 0 ? nvid_of(objects[static_cast<size_t>(p.rail)].object) : VID_RAIL;
        j.draw_z.push_back(static_cast<float>(p.z - rail_altitude(nvid)));   // map_rails' height of a swamp rail's point is its own
    }
    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&hz);
    if (j.loose != g_joints.loose || j.look != g_joints.look || j.twice != g_joints.twice || !g_joints.valid)
        patch::log("edit: track joints: %u rails, %d ends of track, %d to look at (%d near, %d at two heights, %d dead ends, %d V, %d over 6 links), "
                   "%d laid twice (%.2f ms)", static_cast<unsigned>(objects.size()), j.loose, j.look, j.counts[static_cast<int>(rail::Joint::Near)],
                   j.counts[static_cast<int>(rail::Joint::Heights)], j.counts[static_cast<int>(rail::Joint::DeadEnd)],
                   j.counts[static_cast<int>(rail::Joint::Sharp)], j.counts[static_cast<int>(rail::Joint::Links)], j.twice,
                   (t1.QuadPart - t0.QuadPart) * 1000.0 / static_cast<double>(hz.QuadPart));
    g_joints = std::move(j);
    return g_joints;
}

// The steps of the lattice: one rail of each shape, both ways.
const std::vector<rail::Point>& lattice_steps() {
    static std::vector<rail::Point> steps;
    if (steps.empty())
        for (const auto& e : rail::ENDS)
            for (int s = 0; s < 2; ++s)
                steps.push_back({(e[1 - s].x - e[s].x) * rail::HALF_X, (e[1 - s].y - e[s].y) * rail::HALF_Y});
    return steps;
}

double distance(rail::Point a, rail::Point b) { return std::hypot(a.x - b.x, a.y - b.y); }

// The rail of the map ending at a point (to continue at its height and VID), or null; `level` gets
// the ground level of a line that continues it - from the height of its rail point there, which
// a ramp raises.
uint8_t* rail_ending_at(const std::vector<RailObject>& rails, rail::Point p, int* level = nullptr) {
    for (const RailObject& r : rails)
        for (int i = 0; i < 2; ++i) {
            const rail::Point e = rail::end_of(r.rail, i);
            if (rail::close(e.x, p.x) && rail::close(e.y, p.y)) {
                if (level) *level = rail::height_of(r.rail, i) - rail::ALTITUDE + 4;
                return r.object;
            }
        }
    return nullptr;
}

// The screen point of the map under the mouse: the camera plus the mouse. The camera of a held
// level goes past the edges of the map (camera.cpp), so the Track tool can lay the main line on
// out of sight (MAP_RULES.md 4) and the Push line tool can pick its points there.
void mouse_on_map(float& x, float& y) {
    uint8_t* w = world();
    x = at<float>(w, W_CAMERA_X) + g_mouse.x;
    y = at<float>(w, W_CAMERA_Y) + g_mouse.y;
}

// The map point of the mouse at a ground level (the rails' drawing is y - z).
rail::Point mouse_on_level(int level) {
    float x, y;
    mouse_on_map(x, y);
    return {x, y + (level - 4.0)};
}

// Where a line would start: the end of a rail of the map near the cursor, or the point of the
// lattice of the nearest rail end (0, 0 without rails).
rail::Point line_start(const std::vector<RailObject>& rails) {
    uint8_t* w = world();
    const float x = at<float>(w, W_CAMERA_X) + g_mouse.x, screen_y = at<float>(w, W_CAMERA_Y) + g_mouse.y;
    rail::Point best = {0, 0};
    double best_distance = 1e9;
    for (const RailObject& r : rails)
        for (int i = 0; i < 2; ++i) {
            const rail::Point e = rail::end_of(r.rail, i);
            // the end where it is drawn: a ramp's raised end 11 higher than the rail (its point's height)
            const rail::Rail q = rail::rail_of(at<float>(r.object, O_X), at<float>(r.object, O_Y), at<float>(r.object, O_Z),
                                               at<int>(r.object, O_DIRECTION));
            const float lift = static_cast<float>(rail::height_of(q, i) - static_cast<int>(at<float>(r.object, O_Z)) - rail::ALTITUDE);
            const double d = std::hypot(e.x - x, e.y - at<float>(r.object, O_Z) - lift - screen_y);
            if (d < best_distance) {
                best_distance = d;
                best = {rail::round3(e.x), rail::round3(e.y)};
            }
        }
    if (best_distance < 20) return best;
    float mx, my, mz;   // the map point under the cursor, on the ground (as placing finds it)
    map_point(g_mouse, vid_by_number(VID_RAIL), mx, my, mz);
    const double y = my - 4;   // a rail stands 4 below the ground
    return {best.x + std::round((mx - best.x) / rail::HALF_X) * rail::HALF_X,
            best.y + std::round((y - best.y) / rail::HALF_Y) * rail::HALF_Y};
}

struct TrackStep {
    bool valid = false;
    UiText reason;
    rail::Point to = {};                  // where the click takes the line
    std::vector<rail::Point> points;      // the line's end, then the end of each rail laid
    std::vector<rail::Segment> segments;  // the rails (one, or a run toward a far cursor)
    bool snapped = false;                 // SNAP: its end re-aimed to meet a rail end (snap_run)
    rail::Point unsnapped = {};           // where it would have ended
    bool shifted = false;                 // the snap moved a new line's start a few px (off the lattice)
    int level = 0;                        // the ground level its rails are laid at (plan_laid)
    bool bridge = false;                  // ONTO BRIDGES: aimed at a bridge's deck, at its level (BridgeRun)
};

bool water_over(float x, float y, float& level);      // the Bridges tool, below: the water's level over a point
int under_line_level(float x, float y, int ground);   // the Bridges tool, below: a new line with a bridge under it

// The level of a new line whose first rail's centre is (x, y): the ground's (map_tool.py track), or what UNDER IT puts
// the rails on - the supports SWAMP_LIFT over the ground, over water SUPPORTS_WATER_LIFT over the water's level (as
// l08's swamp lines; before, ground + 29 put them under the water where it is deeper than that); a bridge as the
// Bridges tool's HEIGHT puts its deck (under_line_level).
int line_level_at(double x, double y) {
    const int ground = ground_cell((std::max)(0, (std::min)(grid_width() - 1, static_cast<int>(x) / 8)),
                                   (std::max)(0, (std::min)(grid_height() - 1, static_cast<int>(y) / 8)));
    float water = 0;
    if (g_under == Under::Supports)
        return water_over(static_cast<float>(x), static_cast<float>(y), water) ? static_cast<int>(std::lround(water)) + SUPPORTS_WATER_LIFT
                                                                                : ground + SWAMP_LIFT;
    if (g_under == Under::Bridge) return under_line_level(static_cast<float>(x), static_cast<float>(y), ground);
    return ground;
}

// The level a new line's rails are laid at: line_level_at its first rail's centre - lay_step takes it from the step,
// so what the preview shows is laid.
int new_line_level(const rail::Segment& first) { return line_level_at(first.x, first.y); }

// The plan of a run at the height its rails will be laid at (the review of 2026-11-12, finding 1): a line that
// goes on from a rail keeps its level; a new one takes new_line_level of its first rail - before, the preview,
// the dot and the snap planned with the ground at the start point and the rails were laid at the ground under
// the first rail, so on uneven ground a green "joins" could be laid at two heights. A free start has no rail
// ending there, so the second plan makes the same rails at the other height.
rail::Plan plan_laid(const std::vector<rail::Rail>& there, const std::vector<rail::Point>& points, int& level) {
    level = g_line_level;
    rail::Plan p = rail::plan(there, points, {}, level - 4 + rail::ALTITUDE, true, true, g_ramp);
    if (!g_line_level_known && p.error == rail::Error::None && !p.segments.empty()) {
        const int l = new_line_level(p.segments[0]);
        if (l != level) {
            level = l;
            p = rail::plan(there, points, {}, level - 4 + rail::ALTITUDE, true, true, g_ramp);
        }
    }
    return p;
}

UiText reason_of(rail::Error e) {
    // the Track tool lays what is clicked: only the engine's limit of links keeps a rail out
    return e == rail::Error::Links ? UiText{"RailLinks", "this point already has 6 rails"} : UiText{};
}

// The points of the rails a click lays from the line's end toward the cursor. A cursor within a
// step of the end (the longest, 71 x 50): the step of the lattice whose end is nearest to it, any of
// them - a sharp turn or a dead end as the click says. Farther: a run toward the lattice point nearest
// to the cursor - each rail the one of the three that go on from the last (straight, a curve to either
// side; any step for a line's first rail with nothing to go on from) whose end comes nearest to it,
// while that brings it nearer, at most RUN_MAX rails - so a long straight or a curve round is one click
// (map_tool.py track lays such a line in one go). A ramp (PgUp / PgDn) is one rail.
constexpr int RUN_MAX = 40;

std::vector<rail::Point> run_to_cursor(const std::vector<rail::Rail>& rails, rail::Point from, rail::Point mouse, int z) {
    std::vector<rail::Point> points{from};
    auto nearest_step = [&](rail::Point at) {
        rail::Point best_to = at;
        double best = 1e9;
        for (const rail::Point& d : lattice_steps()) {
            const rail::Point to = {rail::round3(at.x + d.x), rail::round3(at.y + d.y)};
            if (distance(to, mouse) < best) {
                best = distance(to, mouse);
                best_to = to;
            }
        }
        return best_to;
    };
    if (distance(from, mouse) <= std::hypot(2 * rail::HALF_X, 2 * rail::HALF_Y)) {
        points.push_back(nearest_step(from));
        return points;
    }
    // the lattice point nearest to the cursor, the line's end on the lattice
    const rail::Point target = {rail::round3(from.x + std::round((mouse.x - from.x) / rail::HALF_X) * rail::HALF_X),
                                rail::round3(from.y + std::round((mouse.y - from.y) / rail::HALF_Y) * rail::HALF_Y)};
    std::vector<rail::Vec> entry;   // the end vectors a rail from the point may have to go on
    if (g_line.size() >= 2 && !g_line_ends.empty()) entry = {g_line_ends.back().opposite()};
    else
        for (const rail::Vec& e : rail::ends_at(rails, from, z)) entry.push_back(e.opposite());
    rail::Point at = from;
    for (int n = 0; n < RUN_MAX && !(rail::close(at.x, target.x) && rail::close(at.y, target.y)); ++n) {
        double best = distance(at, target);
        rail::Point next = at;
        rail::Vec next_end = {0, 0};
        for (const rail::Point& d : lattice_steps()) {
            const rail::Point to = {rail::round3(at.x + d.x), rail::round3(at.y + d.y)};
            for (const rail::Candidate& c : rail::candidates(at, to))
                if ((entry.empty() || rail::contains(entry, c.first)) && distance(to, target) < best - 0.01) {
                    best = distance(to, target);
                    next = to;
                    next_end = c.second;
                }
        }
        if (rail::close(next.x, at.x) && rail::close(next.y, at.y)) break;   // no rail brings it nearer
        points.push_back(next);
        entry = {next_end.opposite()};
        at = next;
    }
    if (points.size() < 2) points.push_back(nearest_step(from));
    return points;
}

// ---- the Bridges tool (editor_bridges.h) ----
//
// The bar's BRIDGES (the upper row's cell after Vehicles; the maintainer's wish of 2026-11-30) lays a bridge as
// the missions build theirs: a row of pieces of one VID, one look, one height, each the piece's own step along
// its line after the one before (editor_bridges.cpp: the arched bridge 776 and its brick twin 777, the bridge
// span 191, the lattice bridge 907, the paved bridge 906, the swamp's footbridge 184). Its row above the bar
// picks the bridge (B steps through them), its look - only the four the bridge has to chain, as pictures (R / E)
// - and its height (N steps through them, BridgeHeight below): AT THE TRACK (the default), ABOVE GROUND, ON THE
// GROUND, and - n + more on top of it (PgUp / PgDn by 4, Shift by 16, Home: none). A press starts the chain and a
// drag along the look's line lays one piece more for every step of it (either way; the preview shows them as
// they will lie); letting go lays them as one step of the history, a click alone lays one. The footbridge is
// laid as a path instead ("the footbridge's path" below). Where the press is:
//  - near the free end of a chain of the same bridge (BRIDGE_JOIN px on the screen from where its next piece
//    would stand, nothing standing there): the chain goes on from there, in its look and at its height - a
//    missions' bridge or an earlier drag;
//  - with AT THE TRACK, near a rail link (SNAP_REACH, as ONTO TRACK): on the link's line, its deck under the
//    rails at their level (776: the missions' 91 below the rail points), in the look along the link when the
//    bridge has one (a curve's link: the look chosen);
//  - else where the cursor is, at the height chosen (ABOVE GROUND for AT THE TRACK away from a track).
// Shift leaves the chain and the track out. Nothing is refused but a piece in a factory's door (as Place:
// the factory deletes what stands there when it builds a unit) - the rest are laid and the status line says how
// many were left out; a drag of more than MAX_PIECES lays that many.
//
// ONTO BRIDGES (the Track tool's row, on by default): a line started on a rail bridge's deck (776, 777, 191 - the
// flat ones) starts on the deck's line at the deck's level, and a run aimed at a deck goes there at the deck's
// level along its line, so the rails lie on the bridge (bridge_line_start, bridge_run: hooks in start_line,
// next_step, lay_step and draw_track).
constexpr int VID_EDITOR_BRIDGES = 958;   // the tool's icon, the bridges' and their looks' pictures (make_editor_bridges)
constexpr int BRIDGE_ICON_KINDS = 1, BRIDGE_ICON_LOOKS = 7;   // frames: 1 + kind, 7 + kind * 4 + look
constexpr float BRIDGE_JOIN = 24;   // px on the screen: a press this near a chain's free end goes on from it
constexpr float DECK_REACH = 14;    // px on the screen: the cursor this near a deck's line is on the bridge
constexpr float LOOK_ALONG = 8;     // degrees: a track's link along a look's line
int g_bridge_kind = 0;
int g_bridge_look[8] = {};          // each bridge's look chosen
// HEIGHT (N steps through them): AT THE TRACK - near a track on its line at the rails' level, elsewhere as ABOVE
// GROUND; ABOVE GROUND - the pillars on the ground (a bridge's chain at the lowest ground under its pieces' feet,
// so none of them hangs in the air; a footbridge's pieces each on its own ground, over water floating on it);
// ON THE GROUND - the chain at one height, the ground (a footbridge: the water) where the press is. The pictures'
// feet are at the piece's z (their depth pictures: 0-1.5 px above it), so a piece at the ground's z stands on it.
enum class BridgeHeight { Track, Above, Ground };
BridgeHeight g_bridge_height = BridgeHeight::Track;
int g_bridge_lift = 0;              // - n +: more on top of the height chosen
bool g_track_bridges = true;        // the Track tool's ONTO BRIDGES
std::string g_bridge_status;
constexpr int VID_FOOTBRIDGE = 184;
// l06: its 74 footbridges stand at z 30 over its swamp water's tiles at 17 - 13 above the water's level
constexpr float FOOTBRIDGE_FLOAT = 13;

void draw_vid(uint8_t* v, int frame, float x, float y, float z);   // below
void fill_diamond(float x, float y, float r, uint32_t argb);
int frame_for(uint8_t* v, int direction);
const bridges::Kind& bridge_kind() { return bridges::kinds()[g_bridge_kind]; }
bool footbridge() { return bridge_kind().nvid == VID_FOOTBRIDGE; }
int bridge_dirs(const bridges::Kind& k) {
    uint8_t* v = vid_by_number(k.nvid);
    return v ? (std::max)(1, at<int>(v, V_ND_DIR)) : 4;
}
int bridge_direction(const bridges::Kind& k, int look) { return direction_of_frame(k.looks[look].frame, bridge_dirs(k)); }
// The look of a bridge piece of the map, -1 one the tool does not chain (a footbridge's curve or ramp).
int piece_look(uint8_t* o, const bridges::Kind& k) { return bridges::look_of_frame(k, frame_of(bridge_dirs(k), at<int>(o, O_DIRECTION))); }
const char* bridge_name(const bridges::Kind& k) {   // the palette's name (ObjNNN)
    const char* name = object_name(k.nvid);
    return name && *name ? name : k.english;
}
const char* look_name(bridges::Axis a) {
    switch (a) {
    case bridges::Axis::Across: return ui_text("LookAcross", "left and right");
    case bridges::Axis::Down: return ui_text("LookDown", "up and down");
    case bridges::Axis::DownRight: return ui_text("LookDownRight", "down to the right");
    default: return ui_text("LookUpRight", "up to the right");
    }
}
const char* height_name(BridgeHeight h) {
    switch (h) {
    case BridgeHeight::Track: return ui_text("WordBridgeAtTrack", "at the track");
    case BridgeHeight::Above: return ui_text("WordBridgeAbove", "above the ground");
    default: return ui_text("WordBridgeOnGround", "on the ground");
    }
}

bool bridge_piece_at(int nvid, float x, float y) {
    bool found = false;
    for_each_object([&](uint8_t* o) {
        if (!found && nvid_of(o) == nvid && std::fabs(at<float>(o, O_X) - x) < 3 && std::fabs(at<float>(o, O_Y) - y) < 3) found = true;
    });
    return found;
}

// The water's tiles of the map (WATER_KINDS: 128 px squares on the 128 grid, each at its kind's level).
struct WaterTile {
    float x, y, z;
};
std::vector<WaterTile> water_tiles() {
    std::vector<WaterTile> out;
    for_each_object([&](uint8_t* o) {
        if (is_water_tile(nvid_of(o))) out.push_back({at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z)});
    });
    return out;
}

// The missions' bridges over rivers have their decks 30 (l09: its 29 pieces of 776 over light water at 40) and 38 (l15:
// 12 over light water at 21) over the water's level - over lava higher (l12 56, l13 65). A bridge over water has its deck
// BRIDGE_WATER_DECK over the water's level, the middle of the rivers' (2026-11-30; before, its pillars stood on the bed
// and a low bridge's deck could be under the water). Its pillars go down into the bed as the missions' do.
constexpr float BRIDGE_WATER_DECK = 34;

// The level of the water over a map point: a water tile there (any of WATER_KINDS) whose level is above the ground.
bool water_level_at(float x, float y, float ground, const std::vector<WaterTile>& water, float& level) {
    for (const WaterTile& t : water)
        if (std::fabs(t.x - x) < 64 && std::fabs(t.y - y) < 64 && t.z > ground) {
            level = t.z;
            return true;
        }
    return false;
}
bool water_over(float x, float y, float& level) { return water_level_at(x, y, ground_z(vid_by_number(VID_RAIL), x, y), water_tiles(), level); }

// What a piece stands on at a map point: a footbridge over water floats FOOTBRIDGE_FLOAT above the water's level, a
// bridge over water has its deck BRIDGE_WATER_DECK above it; elsewhere a piece stands on the ground - a bridge's the
// lowest under its feet (its middle and its two ends, half a step each way).
float piece_base(const bridges::Kind& k, int look, float x, float y, const std::vector<WaterTile>& water) {
    uint8_t* v = vid_by_number(k.nvid);
    const float ground = ground_z(v, x, y);
    float level = 0;
    if (water_level_at(x, y, ground, water, level)) return k.nvid == VID_FOOTBRIDGE ? level + FOOTBRIDGE_FLOAT : level + BRIDGE_WATER_DECK - k.deck;
    if (k.nvid == VID_FOOTBRIDGE) return ground;
    const bridges::Look& l = k.looks[look];
    return (std::min)({ground, ground_z(v, x - l.dx / 2, y - l.dy / 2), ground_z(v, x + l.dx / 2, y + l.dy / 2)});
}

enum class BridgeHow { Above, Ground, Track, Chain };
struct BridgeStart {
    float x = 0, y = 0, z = 0;   // the first piece
    int look = 0;
    BridgeHow how = BridgeHow::Above;
    bool along = true;           // on the track: the look runs along its link
    bool shift = false;          // Shift held: the chain and the track left out
    std::vector<rail::Rail> before;   // a footbridge's path: the piece it goes on from (in the rails' plane), or none
};

// The footbridge's path (the maintainer's wish of 2026-11-30: "a mode like the track"): the footbridge 184 has the
// rails' 37 frames at a smaller size - its 12 flat ones the rails' 12 shapes, each piece on the rails' lattice of 25
// x 17 (l06 lays its 74 so, curves too). A press and a drag lay a path as the Track tool lays a line: in the rails'
// plane (the map stretched by FOOT_SX, FOOT_SY to the rails' 71 x 50) its steps are the Track tool's own
// (run_to_cursor, rail::plan: a straight or a curve from the step before), each piece the frame of the rail the
// track would lay there. The pieces are objects, not rails: no joints, no network, no beds.
constexpr double FOOT_SX = rail::HALF_X / 12.5, FOOT_SY = rail::HALF_Y / 8.5;
rail::Point foot_plane(float x, float y) { return {rail::round3(x * FOOT_SX), rail::round3(y * FOOT_SY)}; }

// The Track tool's line, for the footbridge's run: run_to_cursor takes the way on from the line's last step.
struct LineAs {
    std::vector<rail::Point> line;
    std::vector<rail::Vec> ends;
    LineAs(const std::vector<rail::Point>& p, const std::vector<rail::Vec>& e) : line(g_line), ends(g_line_ends) {
        g_line = p;
        g_line_ends = e;
    }
    ~LineAs() {
        g_line = line;
        g_line_ends = ends;
    }
    LineAs(const LineAs&) = delete;
    LineAs& operator=(const LineAs&) = delete;
};

rail::Plan foot_plan(const std::vector<rail::Rail>& before, const std::vector<rail::Point>& points, bool lay) {
    return rail::plan(before, points, {}, rail::ANY_Z, true, lay, 0);
}

// The steps from the path's end toward the cursor (in the plane), as the Track tool's click would lay them; a cursor
// within a step: that one step, when it goes on from the step before (no reversing, no sharp turn).
std::vector<rail::Point> foot_run(const std::vector<rail::Rail>& before, const std::vector<rail::Point>& points, rail::Point mouse) {
    std::vector<rail::Vec> ends;
    const rail::Plan p = foot_plan(before, points, true);
    for (size_t k = 0; k < p.segments.size(); ++k) {
        const rail::Segment& s = p.segments[k];
        const rail::Point to = points[k + 1];
        ends.push_back(rail::close(s.end0.x, to.x) && rail::close(s.end0.y, to.y) ? rail::ENDS[s.shape][0] : rail::ENDS[s.shape][1]);
    }
    // a cursor near the straight line the path is heading along is taken onto it: the run goes on straight instead
    // of weaving between the lattice's lines a half step apart (the lattice point nearest to a cursor moved along a
    // line is now on one side of it, now on the other)
    if (!ends.empty()) {
        const double ux = ends.back().x * rail::HALF_X, uy = ends.back().y * rail::HALF_Y, len = std::hypot(ux, uy);
        const double rx = mouse.x - points.back().x, ry = mouse.y - points.back().y;
        const double along = (rx * ux + ry * uy) / len, across = std::fabs(rx * uy - ry * ux) / len;
        if (along > 0 && across < 1.5 * rail::HALF_Y) mouse = {points.back().x + ux / len * along, points.back().y + uy / len * along};
    }
    std::vector<rail::Point> run;
    {
        const LineAs as(points, ends);
        run = run_to_cursor(before, points.back(), mouse, rail::ANY_Z);
    }
    if (run.size() == 2) {   // the near case: any step of the lattice - kept only when it goes on
        std::vector<rail::Point> all = points;
        all.push_back(run[1]);
        if (foot_plan(before, all, false).error != rail::Error::None) run.resize(1);
    }
    return run;
}

// Where a press would start a chain (above): a chain's free end, the track, or the cursor.
BridgeStart bridge_start() {
    const bridges::Kind& k = bridge_kind();
    BridgeStart s;
    s.look = g_bridge_look[g_bridge_kind];
    s.shift = shift_down();
    float sx, sy;
    mouse_on_map(sx, sy);
    if (!s.shift) {
        float best = BRIDGE_JOIN;
        for_each_object([&](uint8_t* o) {
            if (nvid_of(o) != k.nvid) return;
            const float ox = at<float>(o, O_X), oy = at<float>(o, O_Y), oz = at<float>(o, O_Z);
            if (k.nvid == VID_FOOTBRIDGE) {   // a footbridge's path goes on from a piece's free end, along it
                const int frame = frame_of(bridge_dirs(k), at<int>(o, O_DIRECTION));
                if (frame < 0 || frame >= rail::SHAPES) return;
                const rail::Point c = foot_plane(ox, oy);
                const rail::Rail r = {c.x, c.y, frame};
                for (int i = 0; i < 2; ++i) {
                    const rail::Point e = rail::end_of(r, i);
                    const float ex = static_cast<float>(e.x / FOOT_SX), ey = static_cast<float>(e.y / FOOT_SY);
                    const float d = std::hypot(ex - sx, ey - oz - sy);
                    if (d >= best) continue;
                    bool taken = false;   // another piece ends there: not a free end
                    for_each_object([&](uint8_t* q) {
                        if (taken || q == o || nvid_of(q) != VID_FOOTBRIDGE) return;
                        const int f = frame_of(bridge_dirs(k), at<int>(q, O_DIRECTION));
                        if (f < 0 || f >= rail::SHAPES) return;
                        const rail::Point qc = foot_plane(at<float>(q, O_X), at<float>(q, O_Y));
                        for (int j = 0; j < 2; ++j) {
                            const rail::Point qe = rail::end_of({qc.x, qc.y, f}, j);
                            if (std::fabs(qe.x - e.x) < 1 && std::fabs(qe.y - e.y) < 1) taken = true;
                        }
                    });
                    if (taken) continue;
                    best = d;
                    s.x = ex, s.y = ey, s.z = oz, s.how = BridgeHow::Chain;
                    s.before = {r};
                }
                return;
            }
            const int look = piece_look(o, k);
            if (look < 0) return;
            const bridges::Look& l = k.looks[look];
            for (int side = -1; side <= 1; side += 2) {
                const float cx = ox + side * l.dx, cy = oy + side * l.dy;
                const float d = std::hypot(cx - sx, cy - oz - sy);
                if (d >= best || bridge_piece_at(k.nvid, cx, cy)) continue;
                best = d;
                s.x = cx, s.y = cy, s.z = oz, s.look = look, s.how = BridgeHow::Chain;
            }
        });
        if (s.how == BridgeHow::Chain) return s;
        if (g_bridge_height == BridgeHeight::Track) {
            const TrackSpot spot = track_spot(sx, sy, SNAP_REACH);
            if (spot.found) {
                // the deck's top at the rails' level: the points' height - 10 + 4
                s.x = spot.x, s.y = spot.y, s.z = spot.z - rail::ALTITUDE + 4 - k.deck + g_bridge_lift;
                s.how = BridgeHow::Track;
                if (spot.from && spot.to) {
                    const int along = bridges::look_along(k, static_cast<float>(at<int>(spot.to, DOT_X) - at<int>(spot.from, DOT_X)),
                                                          static_cast<float>(at<int>(spot.to, DOT_Y) - at<int>(spot.from, DOT_Y)), LOOK_ALONG);
                    if (along >= 0) s.look = along;
                    s.along = along >= 0;
                }
                return s;
            }
        }
    }
    // the cursor: what it stands on there under the cursor's screen point
    float ground = 0;
    map_point(g_mouse, vid_by_number(k.nvid), s.x, s.y, ground);
    const float base = piece_base(k, s.look, s.x, s.y, water_tiles());
    s.y += base - ground;   // its foot under the cursor (a footbridge over water: its level, not the bottom's)
    s.z = base + g_bridge_lift;
    s.how = g_bridge_height == BridgeHeight::Ground ? BridgeHow::Ground : BridgeHow::Above;
    return s;
}

struct BridgeDrag {
    bool active = false;
    BridgeStart start;
    float bx = 0, by = 0;              // the cursor's map point on the screen
    std::vector<rail::Point> path;     // a footbridge's path: its points (the rails' plane), the start first
} g_bridge_drag;

bool bridge_drag_on() { return g_bridge_drag.active; }

// A footbridge's path: the cursor in the plane at the path's height.
rail::Point foot_mouse(const BridgeDrag& d) { return foot_plane(d.bx, d.by + d.start.z); }

void move_bridge_drag() {
    mouse_on_map(g_bridge_drag.bx, g_bridge_drag.by);
    if (!footbridge() || g_bridge_drag.path.empty()) return;
    // the steps toward the cursor kept as it goes on, all but the last (which follows the cursor)
    const rail::Point m = foot_mouse(g_bridge_drag);
    if (distance(g_bridge_drag.path.back(), m) <= std::hypot(2 * rail::HALF_X, 2 * rail::HALF_Y)) return;
    const std::vector<rail::Point> run = foot_run(g_bridge_drag.start.before, g_bridge_drag.path, m);
    for (size_t i = 1; i + 1 < run.size() && g_bridge_drag.path.size() <= static_cast<size_t>(bridges::MAX_PIECES); ++i)
        g_bridge_drag.path.push_back(run[i]);
}

void start_bridge_drag() {
    g_bridge_drag = BridgeDrag();
    g_bridge_drag.active = true;
    g_bridge_drag.start = bridge_start();
    mouse_on_map(g_bridge_drag.bx, g_bridge_drag.by);
    if (footbridge()) g_bridge_drag.path = {foot_plane(g_bridge_drag.start.x, g_bridge_drag.start.y)};
}

// The drag under way, or the one a press would begin (its one piece).
BridgeDrag bridge_shown() {
    if (g_bridge_drag.active) return g_bridge_drag;
    BridgeDrag d;
    d.start = bridge_start();
    d.bx = d.start.x;
    d.by = d.start.y - d.start.z;
    if (footbridge()) d.path = {foot_plane(d.start.x, d.start.y)};   // at a free end: the piece a click lays there
    return d;
}

// A piece to lay: its place, its direction, its height.
struct BridgePiece {
    float x, y, z;
    int direction;
};

// The pieces of a drag: a chain along the look's line to the cursor's screen point at the chain's height, or a
// footbridge's path - its steps and the run toward the cursor (none of a click: the one piece of the look). Their
// heights: one for the chain (the track's, a chain's it goes on from, ON THE GROUND's), or ABOVE GROUND's - a
// bridge's chain at the lowest ground under its pieces, a footbridge's pieces each on what it stands on.
std::vector<BridgePiece> bridge_pieces(const BridgeDrag& d, bool* cut = nullptr) {
    const bridges::Kind& k = bridge_kind();
    std::vector<BridgePiece> out;
    std::vector<rail::Point> path = d.path;
    if (!path.empty()) {
        if (path.size() > 1 || distance(path.back(), foot_mouse(d)) > rail::HALF_X) {
            const std::vector<rail::Point> run = foot_run(d.start.before, path, foot_mouse(d));
            path.insert(path.end(), run.begin() + 1, run.end());
        } else if (!d.start.before.empty()) {   // a click at a footbridge's free end: the straight piece going on
            const std::vector<rail::Vec> e = rail::ends_at(d.start.before, path[0], rail::ANY_Z);
            if (!e.empty())
                path.push_back({rail::round3(path[0].x + 2 * e[0].x * rail::HALF_X), rail::round3(path[0].y + 2 * e[0].y * rail::HALF_Y)});
        }
    }
    if (path.size() >= 2) {
        const rail::Plan p = foot_plan(d.start.before, path, true);
        for (const rail::Segment& s : p.segments)
            out.push_back({static_cast<float>(s.x / FOOT_SX), static_cast<float>(s.y / FOOT_SY), d.start.z, rail::DIRECTION[s.shape]});
        if (cut) *cut = out.size() >= static_cast<size_t>(bridges::MAX_PIECES);
        if (out.size() > static_cast<size_t>(bridges::MAX_PIECES)) out.resize(bridges::MAX_PIECES);
    } else if (d.start.before.empty()) {   // a click elsewhere: the look's one piece (a path going nowhere from a free end: none)
        const int direction = bridge_direction(k, d.start.look);
        for (const bridges::Piece& p : bridges::chain(k.looks[d.start.look], d.start.x, d.start.y, d.bx, d.by + d.start.z,
                                                      bridges::MAX_PIECES, cut))
            out.push_back({p.x, p.y, d.start.z, direction});
    }
    if (d.start.how == BridgeHow::Above) {
        const std::vector<WaterTile> water = water_tiles();
        float low = 1e9f;
        for (BridgePiece& p : out) {
            p.z = piece_base(k, d.start.look, p.x, p.y, water) + g_bridge_lift;
            low = (std::min)(low, p.z);
        }
        if (k.nvid != VID_FOOTBRIDGE)
            for (BridgePiece& p : out) p.z = low;   // a bridge's deck stays one: its pillars on the lowest ground
    }
    return out;
}

// Let go: the pieces laid, one step of the history; any other end (a tool, a panel, Alt+Tab) lays nothing.
void end_bridge_drag(bool lay) {
    if (!g_bridge_drag.active) return;
    if (lay) move_bridge_drag();   // where it is let go
    const BridgeDrag d = g_bridge_drag;
    g_bridge_drag = BridgeDrag();
    if (!lay) {
        patch::log("edit: bridges: the drag cancelled - nothing laid");
        return;
    }
    const bridges::Kind& k = bridge_kind();
    uint8_t* v = vid_by_number(k.nvid);
    if (!v) {
        MESSAGE("MsgBridgeNoVid", "bridges: this game's objects.res has no VID %d", k.nvid);
        return;
    }
    bool cut = false;
    const std::vector<BridgePiece> pieces = bridge_pieces(d, &cut);
    std::vector<uint8_t*> made;
    unsigned door = 0;
    float low = 1e9f, high = -1e9f;
    for (const BridgePiece& p : pieces) {
        if (factory_door(v, p.x, p.y, nullptr)) {
            ++door;
            continue;
        }
        if (uint8_t* o = create(k.nvid, p.x, p.y, p.z, p.direction, 0)) {
            made.push_back(o);
            low = (std::min)(low, p.z);
            high = (std::max)(high, p.z);
        }
    }
    if (!made.empty()) {
        std::vector<State> before = states(made);
        for (State& b : before) b.present = false;
        commit({"OpBridges", "bridges"}, made, before);
    }
    const bridges::Look& l = k.looks[d.start.look];
    const bool path = k.nvid == VID_FOOTBRIDGE && !d.path.empty() && (d.path.size() >= 2 || !d.start.before.empty() || pieces.size() > 1);
    MESSAGE("MsgBridges", "bridges: %s, %u pieces laid (VID %d, %s) at z %s%s%s", bridge_name(k), static_cast<unsigned>(made.size()), k.nvid,
            path ? ui_text("WordFootPath", "a path on the rails' lattice") : ui_printf(ui_format("WordBridgeLook", "%s, %.2f,%.2f apart"), look_name(l.axis), l.dx, l.dy).c_str(),
            made.empty() ? "-" : low == high ? ui_printf("%.0f", low).c_str() : ui_printf("%.0f-%.0f", low, high).c_str(),
            door ? ui_printf(ui_format("MsgBridgesDoor", " - %u left out: a factory's door (the factory deletes what stands there)"), door).c_str() : "",
            cut ? ui_printf(ui_format("MsgBridgesCut", " - at most %d at once"), bridges::MAX_PIECES).c_str() : "");
    if (!pieces.empty())
        patch::log("edit: bridges: from %.2f,%.2f to %.2f,%.2f, %s, %s, height %s", pieces.front().x, pieces.front().y, pieces.back().x,
                   pieces.back().y, path ? "a footbridge path" : "a chain",
                   d.start.how == BridgeHow::Chain ? "going on from a chain" : d.start.how == BridgeHow::Track ? "at the track" : "where the cursor is",
                   d.start.how == BridgeHow::Above ? "above the ground" : d.start.how == BridgeHow::Ground ? "on the ground" : "the chain's");
    for (size_t i = 0; g_test && i < pieces.size(); ++i)
        patch::log("edit: bridges: piece %u at %.2f,%.2f z %.1f direction %d", static_cast<unsigned>(i), pieces[i].x, pieces[i].y, pieces[i].z,
                   pieces[i].direction);
}

void set_bridge_kind(int k) {
    g_bridge_kind = (k % static_cast<int>(bridges::kinds().size()) + static_cast<int>(bridges::kinds().size())) %
                    static_cast<int>(bridges::kinds().size());
    MESSAGE("MsgBridgeKind", "bridges: %s (VID %d)", bridge_name(bridge_kind()), bridge_kind().nvid);
}

void set_bridge_look(int look) {
    g_bridge_look[g_bridge_kind] = (look % bridges::LOOKS + bridges::LOOKS) % bridges::LOOKS;
    const bridges::Look& l = bridge_kind().looks[g_bridge_look[g_bridge_kind]];
    MESSAGE("MsgBridgeLook", "bridges: %s - a piece every %.2f,%.2f px", look_name(l.axis), l.dx, l.dy);
}

void set_bridge_height(BridgeHeight h) {
    g_bridge_height = h;
    under_changed();   // the Track tool's line with a bridge under it
    MESSAGE("MsgBridgeHeight", "bridges: height %s (N)%s", height_name(h),
            h == BridgeHeight::Track   ? ui_text("WordBridgeTrackMeans", " - near a track on its line at the rails' level, elsewhere above the ground")
            : h == BridgeHeight::Above ? ui_text("WordBridgeAboveMeans", " - the pillars on the ground; over water the deck stands above it")
                                       : ui_text("WordBridgeGroundMeans", " - one height, the ground where the press is"));
}

void set_bridge_lift(int lift) {
    g_bridge_lift = (std::max)(-512, (std::min)(400, lift));
    under_changed();
    MESSAGE("MsgBridgeLift", "bridges: %d more on top of the height chosen (PgUp / PgDn, Home: none)", g_bridge_lift);
}

void set_track_bridges(bool on) {
    g_track_bridges = on;
    MESSAGE("MsgTrackBridges", "track onto bridges: %s", on ? ui_text("WordTrackBridgesOn", "on - over a bridge's deck the rails go onto it")
                                                           : ui_text("WordTrackBridgesOff", "off - the rails keep the line's level"));
}

// The keys of the tool: true when the key was its own.
bool bridge_key(WPARAM w) {
    const int step = shift_down() ? 16 : 4;
    if (w == 'R' || w == 'E') set_bridge_look(g_bridge_look[g_bridge_kind] + (w == 'R' ? 1 : -1));
    else if (w == 'B') set_bridge_kind(g_bridge_kind + (shift_down() ? -1 : 1));
    else if (w == 'N') set_bridge_height(static_cast<BridgeHeight>((static_cast<int>(g_bridge_height) + 1) % 3));
    else if (w == VK_PRIOR || w == VK_NEXT) set_bridge_lift(g_bridge_lift + (w == VK_PRIOR ? step : -step));
    else if (w == VK_HOME) set_bridge_lift(0);
    else return false;
    return true;
}

// The preview: the pieces as they will lie, a diamond where the chain begins (green: going on from a chain,
// yellow: on the track); the status line says what a press and a drag do, and the height chosen.
void draw_bridge_tool() {
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const bridges::Kind& k = bridge_kind();
    uint8_t* v = vid_by_number(k.nvid);
    if (!v) {
        g_bridge_status = ui_printf(ui_format("StatusBridgeNoVid", "Bridges: this game's objects.res has no VID %d"), k.nvid);
        return;
    }
    const BridgeDrag d = bridge_shown();
    bool cut = false;
    const std::vector<BridgePiece> pieces = bridge_pieces(d, &cut);
    for (const BridgePiece& p : pieces) draw_vid(v, frame_for(v, p.direction), p.x - cam_x, p.y - cam_y, p.z);
    if (d.start.how == BridgeHow::Chain || d.start.how == BridgeHow::Track) {
        const float x = d.start.x - cam_x, y = d.start.y - d.start.z - k.deck - cam_y;
        fill_diamond(x, y, 7, 0xd0000000);
        fill_diamond(x, y, 5, d.start.how == BridgeHow::Chain ? 0xf020e020 : 0xf0f0d020);
    }
    const bridges::Look& l = k.looks[d.start.look];
    const std::string height = ui_printf(ui_format("BridgeHeightIs", "height %s (N)%s"), height_name(g_bridge_height),
                                         g_bridge_lift ? ui_printf(ui_format("BridgeLiftIs", " + %d (PgUp / PgDn)"), g_bridge_lift).c_str() : "");
    const std::string where =
        d.start.how == BridgeHow::Chain ? ui_text("BridgeWhereChain", "goes on from the bridge's end, at its height")
        : d.start.how == BridgeHow::Track
            ? std::string(ui_text("BridgeWhereTrack", "on the track's line, its deck at the rails' level")) +
                  (d.start.along ? "" : ui_text("BridgeWhereCurve", " (the track turns here: the turn chosen)"))
        : d.start.how == BridgeHow::Ground
            ? ui_text("BridgeWhereGround", "where the cursor is, one height: the ground there")
            : k.nvid == VID_FOOTBRIDGE ? ui_text("BridgeWhereFoot", "where the cursor is, each piece on the ground, over water on it")
                                       : ui_text("BridgeWhereAbove", "where the cursor is, its pillars on the lowest ground under it");
    const std::string shift = d.start.shift ? ui_text("BridgeWhereShiftNote", " (Shift)") : "";
    if (g_bridge_drag.active)
        g_bridge_status = ui_printf(ui_format("StatusBridgeDrag", "Bridges: %s, %u pieces, %s, %s - let go to lay them%s"), bridge_name(k),
                                    static_cast<unsigned>(pieces.size()),
                                    k.nvid == VID_FOOTBRIDGE ? ui_text("WordFootPath", "a path on the rails' lattice")
                                                             : ui_printf(ui_format("WordBridgeLook", "%s, %.2f,%.2f apart"), look_name(l.axis), l.dx, l.dy).c_str(),
                                    height.c_str(), cut ? ui_printf(ui_format("StatusBridgeCut", " (at most %d at once)"), bridges::MAX_PIECES).c_str() : "");
    else
        g_bridge_status = ui_printf(ui_format("StatusBridge", "Bridges: %s, %s, %s - %s%s - %s"), bridge_name(k),
                                    k.nvid == VID_FOOTBRIDGE ? ui_text("WordFootDraw", "draw its path as a track")
                                                             : ui_printf(ui_format("WordBridgeTurn", "%s (R / E)"), look_name(l.axis)).c_str(),
                                    height.c_str(), where.c_str(), shift.c_str(),
                                    k.nvid == VID_FOOTBRIDGE ? ui_text("WordFootHow", "drag: a path, a click lays one")
                                                             : ui_text("WordBridgeHow", "drag along its line for a chain, a click lays one"));
}

// ONTO BRIDGES: the deck of a rail bridge under a screen point of the map (the camera plus the mouse) - the
// nearest within DECK_REACH of a piece's deck, half a step to each side of its middle, drawn at its top.
struct DeckHit {
    bool found = false;
    float x = 0, y = 0;   // the piece
    int level = 0;        // the deck's top: the level of the rails on it
    const bridges::Look* look = nullptr;
    int nvid = 0;
};

DeckHit deck_under(float sx, float sy) {
    DeckHit best;
    float best_d = DECK_REACH;
    for_each_object([&](uint8_t* o) {
        const bridges::Kind* k = bridges::kind_of(nvid_of(o));
        if (!k || !k->rails) return;
        const int look = piece_look(o, *k);
        if (look < 0) return;
        const float ox = at<float>(o, O_X), oy = at<float>(o, O_Y), top = at<float>(o, O_Z) + k->deck;
        const float d = bridges::from_deck(k->looks[look], ox, oy - top, sx, sy);
        if (d >= best_d) return;
        best_d = d;
        best.found = true;
        best.x = ox, best.y = oy;
        best.level = static_cast<int>(std::lround(top));
        best.look = &k->looks[look];
        best.nvid = k->nvid;
    });
    return best;
}

// The cursor over a deck: its point on the deck's line, at the deck's level (a rail stands 4 below it).
bool bridge_aim(rail::Point& p, int& level) {
    if (!g_track_bridges) return false;
    float sx, sy;
    mouse_on_map(sx, sy);
    const DeckHit h = deck_under(sx, sy);
    if (!h.found) return false;
    level = h.level;
    float x = sx, y = sy + (level - 4.0f);
    bridges::onto_line(*h.look, h.x, h.y, x, y);
    p = {rail::round3(x), rail::round3(y)};
    return true;
}

// A new line started on a deck (start_line, draw_track's start): its point and level.
bool bridge_line_start(rail::Point& p, int& level) { return bridge_aim(p, level); }

// A rail laid on a bridge's deck (its z 4 below the deck's top, its middle over the deck's stretch): it gets no
// gravel bed (lay_step) - the deck is its bed; a bed's decal showed as a band of gravel along the deck.
bool on_bridge_deck(float x, float y, float rail_z) {
    bool on = false;
    for_each_object([&](uint8_t* o) {
        if (on) return;
        const bridges::Kind* k = bridges::kind_of(nvid_of(o));
        if (!k || !k->rails) return;
        const int look = piece_look(o, *k);
        if (look < 0 || std::fabs(at<float>(o, O_Z) + k->deck - 4 - rail_z) > 2) return;
        on = bridges::from_deck(k->looks[look], at<float>(o, O_X), at<float>(o, O_Y), x, y) < DECK_REACH;
    });
    return on;
}

// A run aimed at a deck (next_step): the line's level for its planning is the deck's while it lasts, and the
// run's target the deck's line under the cursor.
struct BridgeRun {
    int level;
    bool known, on = false;
    explicit BridgeRun(rail::Point& mouse) : level(g_line_level), known(g_line_level_known) {
        int deck = g_line_level;
        // a ramp (RAILS GO: UP / DOWN) climbs by its own steps: the last one up to a deck ends at its edge, and
        // taking the deck's level there broke the climb in two (a run of 2026-11-30 stopped the train there)
        if (g_ramp || !bridge_aim(mouse, deck)) return;
        on = true;
        g_line_level = deck;
        g_line_level_known = true;
    }
    ~BridgeRun() {
        g_line_level = level;
        g_line_level_known = known;
    }
    BridgeRun(const BridgeRun&) = delete;
    BridgeRun& operator=(const BridgeRun&) = delete;
};

// ---- a bridge under the track (the Track tool's UNDER IT: BRIDGE; the maintainer's wish of 2026-11-30) ----
//
// A line laid with a rail bridge under it (776, 777, 191) gets the bridge's pieces under its straights, chained as the
// Bridges tool chains them - one step of the look apart along its line, the deck's top at the rails' level (as AT THE
// TRACK and ONTO BRIDGES: a rail stands 4 under it). A bridge has four looks only, so a curve or a ramp gets nothing
// under it (the status line counts them). The first piece of a straight goes on from a chain under the line before (the
// last click's, or a bridge of the map ending there in the same look at the same height), else its back end at the
// straight's start; the pieces go on while their back end is short of the straight's end, so the last may reach past it
// and the next straight on the same line goes on from it. A new line's level: the Bridges tool's HEIGHT - AT THE TRACK
// the ground's, ABOVE GROUND the deck over the lowest ground under the first rail, ON THE GROUND the deck over the ground
// there, over water BRIDGE_WATER_DECK over the water's level - and its - n + on top.
const bridges::Kind& under_bridge_kind() { return *bridges::kind_of(RAIL_BRIDGES[g_under_bridge]); }
std::string under_bridge_name() {
    const bridges::Kind& k = under_bridge_kind();
    return ui_printf(ui_format("WordUnderBridge", "the pieces of %s (VID %d) under the straights"), bridge_name(k), k.nvid);
}

int under_line_level(float x, float y, int ground) {
    const bridges::Kind& k = under_bridge_kind();
    float water = 0;
    if (water_over(x, y, water)) return static_cast<int>(std::lround(water + BRIDGE_WATER_DECK)) + g_bridge_lift;
    switch (g_bridge_height) {
    case BridgeHeight::Above: {
        uint8_t* v = vid_by_number(VID_RAIL);
        const float low = (std::min)({static_cast<float>(ground), ground_z(v, x - static_cast<float>(rail::HALF_X), y),
                                      ground_z(v, x + static_cast<float>(rail::HALF_X), y), ground_z(v, x, y - static_cast<float>(rail::HALF_Y)),
                                      ground_z(v, x, y + static_cast<float>(rail::HALF_Y))});
        return static_cast<int>(std::lround(low + k.deck)) + g_bridge_lift;
    }
    case BridgeHeight::Ground: return ground + static_cast<int>(std::lround(k.deck)) + g_bridge_lift;
    default: return ground + g_bridge_lift;
    }
}

// The chain under the line being laid: where its next piece would stand.
struct UnderChain {
    bool on = false;
    int nvid = 0, look = -1, level = 0;
    float x = 0, y = 0;     // the next piece
    float sx = 0, sy = 0;   // the step, along the line's way
};
UnderChain g_under_chain;

struct UnderPieces {
    std::vector<BridgePiece> pieces;
    int bare = 0;   // rails with no bridge under them: curves and ramps
};

// The pieces under a run of rails (`segs` from `points`, the first at `level`, every next one `ramp` steps higher):
// `chain` is where the line's chain stands and is moved on.
UnderPieces bridge_under_run(const std::vector<rail::Segment>& segs, const std::vector<rail::Point>& points, int level, int ramp,
                             UnderChain& chain) {
    UnderPieces out;
    const bridges::Kind& k = under_bridge_kind();
    uint8_t* v = vid_by_number(k.nvid);
    if (!v) {
        out.bare = static_cast<int>(segs.size());
        return out;
    }
    for (size_t n = 0; n < segs.size() && n + 1 < points.size(); ++n) {
        const int lvl = level + static_cast<int>(n) * ramp * rail::RAMP;
        const float ax = static_cast<float>(points[n].x), ay = static_cast<float>(points[n].y);
        const float bx = static_cast<float>(points[n + 1].x), by = static_cast<float>(points[n + 1].y);
        const int look = ramp || segs[n].shape >= 4 ? -1 : bridges::look_along(k, bx - ax, by - ay, LOOK_ALONG);
        if (look < 0) {
            ++out.bare;
            chain.on = false;
            continue;
        }
        const bridges::Look& l = k.looks[look];
        float sx = l.dx, sy = l.dy;
        if ((bx - ax) * sx + (by - ay) * sy < 0) sx = -sx, sy = -sy;
        const float step = std::hypot(sx, sy), ux = sx / step, uy = sy / step, len = std::hypot(bx - ax, by - ay);
        const float z = static_cast<float>(lvl) - k.deck;
        // where the next piece's middle is along this rail from its start (its back end half a step before), and how
        // far from the rail's line: a chain goes on when that end is between half a step before the start and a step on
        auto fits = [&](float px, float py) {
            const float t = (px - ax) * ux + (py - ay) * uy, off = std::fabs((px - ax) * uy - (py - ay) * ux);
            return off < 3 && t - step / 2 >= -step / 2 && t - step / 2 < step;
        };
        float cx = ax + sx / 2, cy = ay + sy / 2;
        if (chain.on && chain.nvid == k.nvid && chain.look == look && chain.level == lvl && chain.sx * sx + chain.sy * sy > 0 && fits(chain.x, chain.y)) {
            cx = chain.x, cy = chain.y;
        } else {   // a bridge of the map ending here in this look at this height: its next piece
            float best = 1e9f;
            for_each_object([&](uint8_t* o) {
                if (removed(o) || nvid_of(o) != k.nvid || piece_look(o, k) != look || std::fabs(at<float>(o, O_Z) - z) > 2) return;
                const float px = at<float>(o, O_X) + sx, py = at<float>(o, O_Y) + sy;
                if (!fits(px, py) || bridge_piece_at(k.nvid, px, py)) return;
                const float t = (px - ax) * ux + (py - ay) * uy;
                if (t < best) best = t, cx = px, cy = py;
            });
        }
        float t = (cx - ax) * ux + (cy - ay) * uy;
        for (; t - step / 2 < len - 1 && out.pieces.size() < static_cast<size_t>(bridges::MAX_PIECES); t += step, cx += sx, cy += sy)
            if (!bridge_piece_at(k.nvid, cx, cy)) out.pieces.push_back({cx, cy, z, bridge_direction(k, look)});
        chain = {true, k.nvid, look, lvl, cx, cy, sx, sy};
    }
    return out;
}

// The rail bridge whose deck a rail lies on (its z 4 under the deck's top), 0 none.
int deck_bridge_under(uint8_t* r) {
    int found = 0;
    for_each_object([&](uint8_t* o) {
        const bridges::Kind* k = bridges::kind_of(nvid_of(o));
        if (found || !k || !k->rails || removed(o)) return;
        const int look = piece_look(o, *k);
        if (look < 0 || std::fabs(at<float>(o, O_Z) + k->deck - 4 - (at<float>(r, O_Z) + rail_altitude(nvid_of(r)) - rail::ALTITUDE)) > 2) return;
        if (bridges::from_deck(k->looks[look], at<float>(o, O_X), at<float>(o, O_Y), at<float>(r, O_X), at<float>(r, O_Y)) < DECK_REACH) found = k->nvid;
    });
    return found;
}

// A line going on from a rail goes on as the rail is (start_line): RAIL its kind, UNDER IT what lies under it - its bed,
// the supports, the bridge whose deck it is on, or nothing.
void go_on_as(uint8_t* r) {
    choose_rail(nvid_of(r));
    uint8_t* b = bed_of(r);
    if (b && nvid_of(b) == VID_EMBANKMENT) g_under = Under::Supports;
    else if (b && bed_kind_of(nvid_of(b)) >= 0) {
        g_under = Under::Bed;
        g_bed_on = true;
        set_bed_kind(bed_kind_of(nvid_of(b)));
    } else if (const int deck = deck_bridge_under(r)) {
        g_under = Under::Bridge;
        for (int k = 0; k < RAIL_BRIDGE_COUNT; ++k)
            if (RAIL_BRIDGES[k] == deck) g_under_bridge = k;
    } else
        g_under = Under::Nothing;
    rail_kind_message();
}

// ---- snap (issue #7) ----
//
// SNAP: ON (the Track tool's row; on by default, kept while the editor runs like the row's other
// choices): when the rails of a click would end at a rail without joining it - within 8 px of its way
// (a near miss), at a joint at an angle the engine does not link, or as a V (rail::end_state) - the run's
// end is re-aimed to a rail end within RAIL_SNAP_REACH px of where it would end, where its last rail links:
// the last one to three rails of the run are laid again by up to one rail more, along the lattice, so that
// they reach that end pointing the opposite way at the height of its point; the nearest such end wins,
// then the fewest rails. Off the lattice (a rail end a few px from the lattice of a new line, rails moved
// by hand) a new line's first run is moved by those px instead, its start with it. Nothing already laid
// moves, a run that ends at two heights is left (that would take a ramp), and with SNAP: OFF the run is
// laid exactly as clicked. The preview shows the snapped run and the status line says so; the click lays
// it as one step of the history, as any run. Kept for the frame while the run and the rails are the same.
bool g_snap = true;
constexpr double RAIL_SNAP_REACH = 44;   // px from where the run would end: half a diagonal rail (43.4)

struct SnapMemo {
    bool valid = false;
    std::vector<rail::Point> points;
    uint64_t rails = 0;
    int z = 0, ramp = 0;
    TrackStep result;
} g_snap_memo;

void under_changed() {
    g_snap_memo.valid = false;
    if (!g_line.empty() && !g_line_level_known) g_line_level = line_level_at(g_line[0].x, g_line[0].y);
}

const TrackJoints& track_joints();

// The end vectors a rail from the k-th point of the run may start with to go on: the opposite of the
// run's rail before it, of the line's last rail, or of the rails of the map ending there at the line's
// height; none - any rail - at a free point.
std::vector<rail::Vec> entry_at(const std::vector<rail::Rail>& rails, const std::vector<rail::Point>& points,
                                const std::vector<rail::Segment>& segments, size_t k, int z) {
    if (k > 0) {
        const rail::Segment& before = segments[k - 1];
        const bool at0 = rail::close(before.end0.x, points[k].x) && rail::close(before.end0.y, points[k].y);
        return {rail::ENDS[before.shape][at0 ? 0 : 1].opposite()};
    }
    if (g_line.size() >= 2 && !g_line_ends.empty()) return {g_line_ends.back().opposite()};
    std::vector<rail::Vec> out;
    for (const rail::Vec& e : rail::ends_at(rails, points[0], z)) out.push_back(e.opposite());
    return out;
}

// A rail of the plan that lies there already, the same shape at the same place and heights (the review of
// 2026-11-12, finding 2): a snap that re-lays a run along an existing rail - reaching its far end through it - would
// lay a second copy, harmless for the trains but listed by Check the track; such a way is not a snap.
bool doubles_a_rail(const std::vector<rail::Rail>& there, const rail::Plan& plan) {
    for (const rail::Segment& g : plan.segments)
        for (const rail::Rail& r : there)
            if (r.shape == g.shape && rail::close(r.x, g.x) && rail::close(r.y, g.y) && r.z0 == g.z0 && r.z1 == g.z1) return true;
    return false;
}

// What the rails of a run will be at its end `to` (issue #24): the network's answer - the run laid on the
// map's network (track_joints, rail_net.h) as lay_step lays it, each rail's place, direction, height and VID,
// and whether a train coming along it finds a way on there - with the look of the track (rail::end_state of
// the run's last end among `there` and the run's rails before it) naming what is wrong where it does not
// (rail::truthful). Before, the look alone answered: green where the run's end only came near another rail's
// point. `level`: the ground level the run's first rail is laid at (plan_laid). The network is left as it was.
rail::End run_end_state(const std::vector<rail::Rail>& there, const std::vector<rail::Segment>& segs, const std::vector<rail::Point>& points,
                        int level, rail::Point to) {
    if (segs.empty()) return rail::End::Loose;
    std::vector<rail::Rail> with = there;
    for (size_t k = 0; k + 1 < segs.size(); ++k) with.push_back({segs[k].x, segs[k].y, segs[k].shape, segs[k].z0, segs[k].z1});
    const rail::Segment& last = segs.back();
    const bool at0 = rail::close(last.end0.x, to.x) && rail::close(last.end0.y, to.y);
    const rail::Vec end = rail::ENDS[last.shape][at0 ? 0 : 1];
    const int z = at0 ? last.z0 : last.z1;
    const rail::End look = rail::end_state(with, to, end, z, -1);
    bool others = false;   // another rail ends there (not the same way at the same height)
    for (const rail::Rail& r : with)
        for (int i = 0; i < 2; ++i) {
            const rail::Point e = rail::end_of(r, i);
            if (rail::close(e.x, to.x) && rail::close(e.y, to.y) && !(rail::ENDS[r.shape][i] == end && rail::height_of(r, i) == z)) others = true;
        }
    track_joints();
    rail::Network& net = g_joints.net;
    const size_t mark = net.mark();
    const int nvid = RAIL_KINDS[g_rail_kind];
    const rail::RailVid v = rail_vid(vid_by_number(nvid));
    std::pair<int, int> laid = {-1, -1};
    for (size_t k = 0; k < segs.size() && k < points.size(); ++k) {
        const float rail_z = static_cast<float>(level + static_cast<int>(k) * g_ramp * rail::RAMP) + 6.0f - rail_altitude(nvid) -
                             (g_ramp < 0 ? rail::RAMP : 0);
        laid = net.lay(static_cast<float>(segs[k].x), static_cast<float>(segs[k].y), rail_z, step_direction(segs[k], points[k], g_ramp), v);
    }
    const rail::Way way = at0 ? net.way(laid.first, laid.second) : net.way(laid.second, laid.first);
    net.back_to(mark);
    const bool reached = (look == rail::End::Linked || look == rail::End::Sharp) && way == rail::Way::None && rail::reaches(with, to, end, z, -1);
    return rail::truthful(look, way, others, reached);
}

TrackStep snap_run(const std::vector<rail::Rail>& there, const TrackStep& s, int z) {
    if (!s.valid || s.segments.empty()) return s;
    auto state_of = [&](const std::vector<rail::Segment>& segs, const std::vector<rail::Point>& points, int level, rail::Point to) {
        return run_end_state(there, segs, points, level, to);
    };
    const rail::Point e = s.to;
    const rail::End now = state_of(s.segments, s.points, s.level, e);
    if (now != rail::End::Near && now != rail::End::DeadEnd && now != rail::End::Sharp) return s;
    // the rail ends within reach of where it would end (each end vector: what an arrival must oppose)
    struct Target {
        rail::Point at;
        rail::Vec end;
        double d;
    };
    std::vector<Target> ends;
    for (const rail::Rail& r : there)
        for (int i = 0; i < 2; ++i) {
            const rail::Point j = rail::end_of(r, i), p = {rail::round3(j.x), rail::round3(j.y)};
            const double d = distance(p, e);
            if (d <= RAIL_SNAP_REACH) ends.push_back({p, rail::ENDS[r.shape][i], d});
        }
    TrackStep best = s;
    double best_d = 1e9;
    size_t best_rails = 0;
    const size_t n = s.points.size() - 1;   // rails of the run
    for (size_t back = 1; back <= 3 && back <= n && !ends.empty(); ++back) {   // lay again its last `back` rails, up to one more
        const size_t k = n - back;
        std::vector<rail::Point> path(s.points.begin(), s.points.begin() + static_cast<long>(k) + 1);
        std::vector<std::pair<std::vector<rail::Point>, double>> found;
        std::function<void(rail::Point, std::vector<rail::Vec>, size_t)> walk = [&](rail::Point at, std::vector<rail::Vec> entry, size_t depth) {
            for (const rail::Point& d : lattice_steps()) {
                const rail::Point to = {rail::round3(at.x + d.x), rail::round3(at.y + d.y)};
                double nearest = 1e9;
                for (const Target& t : ends) nearest = (std::min)(nearest, distance(to, t.at));
                if (nearest > (depth - 1) * 87.0 + 2) continue;   // too far to come to one of them
                for (const rail::Candidate& c : rail::candidates(at, to)) {
                    if (!entry.empty() && !rail::contains(entry, c.first)) continue;
                    path.push_back(to);
                    // at a rail end (or within the engine's 2 px of it), arriving the opposite way: a way to try
                    for (const Target& t : ends)
                        if (distance(to, t.at) < 2.0 && c.second == t.end.opposite()) {
                            found.push_back({path, t.d});
                            break;
                        }
                    if (depth > 1) walk(to, {c.second.opposite()}, depth - 1);
                    path.pop_back();
                    break;   // one rail a step: the one plan() takes (the first that joins)
                }
            }
        };
        walk(s.points[k], entry_at(there, s.points, s.segments, k, z), back + 1);
        for (const auto& f : found) {
            const std::vector<rail::Point>& points = f.first;
            const size_t rails = (points.size() - 1) * 4 + back;   // the fewest rails, then the fewest laid again
            if (f.second > best_d + 0.01 || (f.second > best_d - 0.01 && rails >= best_rails)) continue;
            int level = 0;
            const rail::Plan plan = plan_laid(there, points, level);
            if (plan.error != rail::Error::None || state_of(plan.segments, points, level, points.back()) != rail::End::Linked) continue;
            if (doubles_a_rail(there, plan)) continue;   // a rail that is there already: not this way
            best = s;
            best.level = level;
            best.points = points;
            best.segments = plan.segments;
            best.to = points.back();
            best.snapped = true;
            best.unsnapped = e;
            best_d = f.second;
            best_rails = rails;
        }
    }
    if (best.snapped) return best;
    // off the lattice: a new line's first run moved by a few px onto a rail end it then joins
    bool free_start = g_line.size() == 1;
    for (const rail::Rail& r : there)
        for (int i = 0; i < 2 && free_start; ++i) {
            const rail::Point q = rail::end_of(r, i);
            if (rail::close(q.x, g_line[0].x) && rail::close(q.y, g_line[0].y)) free_start = false;
        }
    std::sort(ends.begin(), ends.end(), [](const Target& x, const Target& y) { return x.d < y.d; });
    if (free_start)
        for (const Target& target : ends) {
            if (target.d > rail::NEAR_MISS) break;
            if (target.d < 0.01) continue;
            const double dx = target.at.x - e.x, dy = target.at.y - e.y;
            std::vector<rail::Point> points;
            for (const rail::Point& p : s.points) points.push_back({rail::round3(p.x + dx), rail::round3(p.y + dy)});
            int level = 0;
            const rail::Plan plan = plan_laid(there, points, level);
            if (plan.error != rail::Error::None || state_of(plan.segments, points, level, points.back()) != rail::End::Linked) continue;
            if (doubles_a_rail(there, plan)) continue;
            TrackStep moved = s;
            moved.level = level;
            moved.points = points;
            moved.segments = plan.segments;
            moved.to = points.back();
            moved.snapped = moved.shifted = true;
            moved.unsnapped = e;
            return moved;
        }
    return s;
}

// The rails the click lays toward the cursor (run_to_cursor), laid as the Track tool lays what is
// clicked (rail::plan's `lay`: over other rails, across their joints, as a dead end, turning sharply,
// at another height, where the same rail lies - the engine takes them all); only a point of more than
// 6 links, which the engine cannot take, keeps them out - the preview still shows them, in red.
TrackStep next_step(const std::vector<RailObject>& rails) {
    TrackStep s;
    rail::Point mouse = mouse_on_level(g_line_level);
    const BridgeRun bridge(mouse);   // ONTO BRIDGES: over a bridge's deck, its level and line (the Bridges tool)
    s.bridge = bridge.on;
    const int z = g_line_level - 4 + rail::ALTITUDE;
    const std::vector<rail::Rail> there = rails_of(rails);
    s.points = run_to_cursor(there, g_line.back(), mouse, z);
    s.to = s.points.back();
    rail::Plan plan = plan_laid(there, s.points, s.level);
    if (plan.error == rail::Error::Links) {   // the rails up to the one that would give a point a 7th
        s.reason = reason_of(plan.error);
        for (size_t n = s.points.size() - 1; n > 1 && plan.error != rail::Error::None; --n) {
            const std::vector<rail::Point> shorter(s.points.begin(), s.points.begin() + static_cast<long>(n));
            int level = 0;
            const rail::Plan p = plan_laid(there, shorter, level);
            if (p.error == rail::Error::None) {
                s.points = shorter;
                s.level = level;
                plan = p;
            }
        }
        if (plan.error != rail::Error::None) {   // even the first: nothing is laid, the preview shows it in red
            const rail::Plan one = rail::plan({}, {s.points[0], s.points[1]}, {}, z, true, true, g_ramp);
            s.segments = one.segments;
            s.points.resize(2);
            s.to = s.points.back();
            return s;
        }
        s.to = s.points.back();
    }
    s.valid = true;
    s.segments = plan.segments;
    if (!g_snap) return s;
    // snap (above), kept while the run and the rails are the same
    const uint64_t signature = track_joints().signature;
    if (g_snap_memo.valid && g_snap_memo.rails == signature && g_snap_memo.z == z && g_snap_memo.ramp == g_ramp &&
        g_snap_memo.points.size() == s.points.size() &&
        std::equal(s.points.begin(), s.points.end(), g_snap_memo.points.begin(),
                   [](const rail::Point& a, const rail::Point& b) { return rail::close(a.x, b.x) && rail::close(a.y, b.y); }))
        return g_snap_memo.result;
    g_snap_memo.valid = true;
    g_snap_memo.points = s.points;
    g_snap_memo.rails = signature;
    g_snap_memo.z = z;
    g_snap_memo.ramp = g_ramp;
    const std::vector<rail::Rail> live = rails_of(rails);
    LARGE_INTEGER t0, t1, hz;
    QueryPerformanceCounter(&t0);
    g_snap_memo.result = snap_run(live, s, z);
    QueryPerformanceCounter(&t1);
    QueryPerformanceFrequency(&hz);
    const double ms = (t1.QuadPart - t0.QuadPart) * 1000.0 / static_cast<double>(hz.QuadPart);
    if (ms > 2 || g_test) patch::log("edit: track: snap looked at a run of %u rails in %.2f ms%s", static_cast<unsigned>(s.segments.size()), ms,
                                     g_snap_memo.result.snapped ? " - snapped" : "");
    return g_snap_memo.result;
}

void end_line() {
    if (!g_line.empty()) MESSAGE("MsgTrackEnds", "track: the line ends (%u rails)", static_cast<unsigned>(g_line.size() - 1));
    g_line_ends.clear();
    g_line.clear();
    g_line_cells.clear();
    g_line_original.clear();
    g_under_chain = UnderChain();
}

void set_snap(bool on) {
    g_snap = on;
    g_snap_memo.valid = false;
    MESSAGE("MsgSnapRails", "track: snap %s", on ? ui_text("WordSnapOn", "on - an end near a rail's end is laid to meet it and join")
                                                : ui_text("WordSnapOff", "off - the rails are laid as clicked"));
}

// The ramp mode (the row, the wheel, PgUp / PgDn): 1 every rail laid climbs a step (11) after the one
// before, -1 every one descends, 0 every one keeps the height reached - until it is changed.
void set_ramp(int ramp) {
    g_ramp = ramp;
    MESSAGE("MsgRamp", "track: every rail %s", g_ramp > 0 ? ui_text("WordClimbs", "climbs")
                                                  : g_ramp < 0 ? ui_text("WordDescends", "descends")
                                                               : ui_text("WordFlat", "flat"));
}

// The ground level the next rail stands at: the line's, or - before a click starts one - the level of
// the rail end or the ground where it would start.
int g_preview_level = 0;   // draw_track: the level the next rails are laid at (a new line's: plan_laid)

int track_level() {
    if (!g_line.empty()) return g_line_level_known ? g_line_level : g_preview_level;
    const std::vector<RailObject> rails = map_rails();
    const rail::Point p = line_start(rails);
    int level = 0;
    if (rail_ending_at(rails, p, &level)) return level;
    return line_level_at(p.x, p.y);
}

void start_line() {
    const std::vector<RailObject> rails = map_rails();
    rail::Point p = line_start(rails);
    int deck = 0;
    const bool on_deck = !rail_ending_at(rails, p) && bridge_line_start(p, deck);   // ONTO BRIDGES: on a bridge's deck
    end_line();
    g_line = {p};
    if (on_deck) {
        g_line_level = deck;
        g_line_level_known = true;
    } else if (uint8_t* r = rail_ending_at(rails, p, &g_line_level)) {
        g_line_level_known = true;
        go_on_as(r);   // the line goes on as the rail is: its kind and what lies under it
    } else {
        // the ground under the line's first rail decides its level (map_tool.py track); until
        // it is laid, the ground at the point stands in for the preview
        g_line_level_known = false;
        g_line_level = line_level_at(p.x, p.y);
    }
    g_line_nvid = RAIL_KINDS[g_rail_kind];
    MESSAGE("MsgTrackFrom", "track: a line from %.1f,%.1f", p.x, p.y);
}

void lay_step() {
    const std::vector<RailObject> rails = map_rails();
    const TrackStep s = next_step(rails);
    if (!s.valid) {
        MESSAGE("MsgTrackStep", "track: %.1f,%.1f -> %.1f,%.1f %s", g_line.back().x, g_line.back().y, s.to.x, s.to.y,
                s.reason.get());
        return;
    }
    if (s.shifted && !g_line.empty()) g_line.back() = s.points[0];   // a new line moved onto the lattice of the rail it meets
    if (s.snapped)
        MESSAGE("MsgTrackSnapped", "track: snapped - the end meets the rail end at %.1f,%.1f (it would end at %.1f,%.1f)", s.to.x, s.to.y,
                s.unsnapped.x, s.unsnapped.y);
    g_line_nvid = RAIL_KINDS[g_rail_kind];
    const bool supports = g_under == Under::Supports;
    if (s.bridge) g_line_level = s.level, g_line_level_known = true;   // ONTO BRIDGES: the deck's level from here on
    if (!g_line_level_known && !s.segments.empty()) {   // the first rail of a new line: the ground under its centre
        g_line_level = s.level;   // new_line_level, as next_step planned it (plan_laid)
        g_line_level_known = true;
    }
    // UNDER IT: BRIDGE - the pieces under the run's straights, laid with its rails
    UnderPieces bridge;
    if (g_under == Under::Bridge) bridge = bridge_under_run(s.segments, s.points, g_line_level, g_ramp, g_under_chain);
    std::vector<GridChange> changes;   // all the run's, one step of the history
    std::vector<uint8_t*> made;
    for (size_t k = 0; k < s.segments.size(); ++k) {
        const rail::Segment& seg = s.segments[k];
        const rail::Point from = s.points[k], to = s.points[k + 1];
        const int ramp = g_ramp;
        // the ground (not under rails on the swamp's supports: they stand on it as it is): only where the rail
        // lies on it or under it - the cells it crosses whose ground was at most FLAT_SLACK below its
        // level, or above it (a cutting), go to the level (along a ramp sloping with it), the cells
        // around them half way. A rail above the ground (a ramp's climb, a raised line, a dip under a
        // line) leaves the ground as it was: the authors' pictures have the embankment painted in, and
        // here the bed (its decal, or the Paint tool's GRAVEL BED band, which follows the rail's height)
        // gives it - raising the GRID made a ridge in the picture's relief with ragged edges (the
        // user's rule of 2026-11-05).
        auto level_at = [&](const rail::Cell& c) {
            const double ux = to.x - from.x, uy = to.y - from.y, len2 = ux * ux + uy * uy;
            double t = len2 > 0 ? ((c.first * 8 + 4 - from.x) * ux + (c.second * 8 + 4 - from.y) * uy) / len2 : 0;
            t = (std::max)(0.0, (std::min)(1.0, t));
            return static_cast<short>(g_line_level + std::lround(ramp * rail::RAMP * t));
        };
        std::set<rail::Cell> cells, buffer;
        rail::cells({seg}, grid_width(), grid_height(), cells, buffer);
        auto original = [&](const rail::Cell& c) {
            auto it = g_line_original.find(c);
            if (it == g_line_original.end()) it = g_line_original.emplace(c, ground_cell(c.first, c.second)).first;
            return it->second;
        };
        auto on_ground = [&](const rail::Cell& c) { return original(c) >= level_at(c) - FLAT_SLACK; };
        const bool raise = g_raise_ground != Raise::Off;
        std::vector<GridChange> here;
        if (!supports) {
            std::vector<rail::Cell> raised;   // crossed cells under the rail lifted to it (G)
            for (const rail::Cell& c : cells) {
                original(c);
                g_line_cells.insert(c);
                if (!on_ground(c) && !raise) continue;   // the rail above the ground: it stays
                if (!on_ground(c)) raised.push_back(c);
                const short before = ground_cell(c.first, c.second);
                if (before != level_at(c)) here.push_back({c.first, c.second, before, level_at(c)});
            }
            for (const rail::Cell& c : buffer) {
                if (g_line_cells.count(c)) continue;   // a cell of the track stays at its level
                if (!on_ground(c) && !raise) continue;
                const short before = ground_cell(c.first, c.second);
                const short after = static_cast<short>(rail::ramp(original(c), level_at(c)));
                if (before != after && (on_ground(c) || after > before)) here.push_back({c.first, c.second, before, after});
            }
            if (g_raise_ground == Raise::Soft) {   // the slope round the raised cells
                std::map<rail::Cell, short> slope;
                for (const rail::Cell& c : raised)
                    for (int dy = -RAISE_RING; dy <= RAISE_RING; ++dy)
                        for (int dx = -RAISE_RING; dx <= RAISE_RING; ++dx) {
                            const rail::Cell n{c.first + dx, c.second + dy};
                            if (n.first < 0 || n.second < 0 || n.first >= grid_width() || n.second >= grid_height() || g_line_cells.count(n) ||
                                buffer.count(n))
                                continue;
                            const float d = std::hypot(static_cast<float>(dx), static_cast<float>(dy));
                            if (d > RAISE_RING + 0.5f) continue;
                            const float t = 1 - d / (RAISE_RING + 1.5f), w = t * t * (3 - 2 * t);
                            const short base = original(n);
                            const short want = static_cast<short>(std::lround(base + (level_at(c) - base) * w));
                            if (want > base && want > (slope.count(n) ? slope[n] : base)) slope[n] = want;
                        }
                for (const auto& n : slope) {
                    const short before = ground_cell(n.first.first, n.first.second);
                    if (n.second > before) here.push_back({n.first.first, n.first.second, before, n.second});
                }
            }
        }
        for (const GridChange& g : here) set_ground_cell(g.cx, g.cy, g.after);
        const float z = line_rail_z(g_line_nvid) - (ramp < 0 ? rail::RAMP : 0);
        uint8_t* r = create(g_line_nvid, static_cast<float>(seg.x), static_cast<float>(seg.y), z, step_direction(seg, from, ramp), 0);
        if (!r) {
            for (const GridChange& g : here) set_ground_cell(g.cx, g.cy, g.before);
            MESSAGE("MsgTrackNotCreated", "track: VID %d could not be created", g_line_nvid);
            break;
        }
        // a grid change of a cell an earlier rail of the run changed keeps that one's "before"
        for (const GridChange& g : here) {
            auto it = std::find_if(changes.begin(), changes.end(), [&](const GridChange& o) { return o.cx == g.cx && o.cy == g.cy; });
            if (it == changes.end()) changes.push_back(g);
            else it->after = g.after;
        }
        made.push_back(r);
        // UNDER IT: its gravel bed or the swamp's wooden supports (a bridge's pieces: after the rails)
        const int bed = supports ? VID_EMBANKMENT : g_under == Under::Bed ? g_bed : 0;
        if (bed && !on_bridge_deck(at<float>(r, O_X), at<float>(r, O_Y), at<float>(r, O_Z)))   // none on a bridge's deck
            if (uint8_t* b = create(bed, at<float>(r, O_X), at<float>(r, O_Y), at<float>(r, O_Z) - (supports ? supports_depth(g_line_nvid) : bed_depth(r)),
                                    at<int>(r, O_DIRECTION), 0))
                made.push_back(b);
        g_line.push_back(to);
        const rail::Rail laid = {seg.x, seg.y, seg.shape};
        g_line_ends.push_back(rail::close(rail::end_of(laid, 0).x, to.x) && rail::close(rail::end_of(laid, 0).y, to.y)
                                  ? rail::ENDS[seg.shape][0] : rail::ENDS[seg.shape][1]);
        g_line_level += ramp * rail::RAMP;   // the next rail of the run goes on from there (the mode stays)
        MESSAGE("MsgTrackRail", "track: rail of shape %d at %.1f,%.1f z %d (%u cells of ground)", seg.shape, seg.x, seg.y,
                static_cast<int>(z), static_cast<unsigned>(here.size()));
    }
    if (made.empty()) return;
    if (g_under == Under::Bridge) {   // the bridge's pieces under the straights, in the same step of the history
        unsigned laid = 0;
        for (const BridgePiece& p : bridge.pieces)
            if (uint8_t* o = create(under_bridge_kind().nvid, p.x, p.y, p.z, p.direction, 0)) {
                made.push_back(o);
                ++laid;
            }
        MESSAGE("MsgTrackBridge", "track: %u pieces of %s under the rails at z %.0f%s", laid, bridge_name(under_bridge_kind()),
                bridge.pieces.empty() ? 0.0f : bridge.pieces.front().z,
                bridge.bare ? ui_printf(ui_format("MsgTrackBridgeBare", " - %d rails without a bridge (a bridge has no curves or ramps)"), bridge.bare).c_str() : "");
        for (size_t i = 0; g_test && i < bridge.pieces.size(); ++i)
            patch::log("edit: track: bridge piece %u at %.2f,%.2f z %.1f direction %d", static_cast<unsigned>(i), bridge.pieces[i].x,
                       bridge.pieces[i].y, bridge.pieces[i].z, bridge.pieces[i].direction);
    }
    std::vector<State> before = states(made);
    for (State& b : before) b.present = false;
    commit({"OpTrack", "track"}, made, before);
    g_undo.back().grid = changes;
    step_paint(relief_for(changes));
}

// The rail under a point of the map (screen coordinates plus the camera): the one whose way - the
// line between its two ends, on the screen - passes nearest, within 20 px (at a junction several rails
// share their box: a straight and the curves leaving its points). Within 3 px of each other the higher
// one wins, the one drawn on top: a rail laid over a junction 11 higher passes as near as the junction's
// curve under it, and a click on it took the curve - a gap in the junction.
uint8_t* rail_at(float x, float y) {
    uint8_t* best = nullptr;
    float best_d = 20, best_z = 0;
    for (const RailObject& r : map_rails()) {
        if (!pickable(r.object)) continue;
        const rail::Point a = rail::end_of(r.rail, 0), b = rail::end_of(r.rail, 1);
        const float z = at<float>(r.object, O_Z);
        const float ax = static_cast<float>(a.x), ay = static_cast<float>(a.y) - z, ux = static_cast<float>(b.x - a.x),
                    uy = static_cast<float>(b.y - a.y);
        const float len2 = ux * ux + uy * uy;
        const float t = len2 > 0 ? (std::max)(0.0f, (std::min)(1.0f, ((x - ax) * ux + (y - ay) * uy) / len2)) : 0;
        const float d = std::hypot(x - (ax + ux * t), y - (ay + uy * t));
        if (d < 20 && (!best || d < best_d - 3 || (d < best_d + 3 && (z > best_z || (z == best_z && d < best_d))))) {
            best_d = d;
            best_z = z;
            best = r.object;
        }
    }
    return best;
}

// A click of the middle button in the Track tool: the rail under the cursor goes (with its bed, one step of the
// history; not one a train car stands on or next to - delete_objects refuses it). When it was the
// last rail of the line being laid, the line goes on from the point before, at that point's height.
void delete_rail_at_cursor() {
    float x, y;
    mouse_on_map(x, y);
    uint8_t* r = rail_at(x, y);
    if (!r) {
        MESSAGE("MsgTrackNoRail", "track: no rail under the cursor (a middle click deletes one)");
        return;
    }
    bool last = false;   // the line's last rail
    int level = g_line_level;
    if (g_line.size() >= 2)
        for (const RailObject& o : map_rails())
            if (o.object == r) {
                const std::vector<RailObject> one{o};
                int at_back = 0;
                last = rail_ending_at(one, g_line.back(), &at_back) && rail_ending_at(one, g_line[g_line.size() - 2], &level);
            }
    const size_t steps = g_undo.size();
    delete_objects({r});
    if (g_undo.size() == steps) return;   // refused (a train car)
    if (last) {
        g_line.pop_back();
        if (!g_line_ends.empty()) g_line_ends.pop_back();
        g_line_level = level;
    }
    MESSAGE("MsgTrackRailDeleted", "track: the rail at %.0f,%.0f deleted (Ctrl+Z puts it back)", at<float>(r, O_X), at<float>(r, O_Y));
}

// The rails of a section: from a rail along the track as long as one other rail continues it,
// up to a junction or an end.
std::vector<uint8_t*> section_of(uint8_t* start) {
    const std::vector<RailObject> rails = map_rails();
    std::vector<uint8_t*> section{start};
    for (size_t i = 0; i < section.size() && section.size() < 200; ++i) {
        const RailObject* current = nullptr;
        for (const RailObject& r : rails)
            if (r.object == section[i]) current = &r;
        if (!current) continue;
        for (int e = 0; e < 2; ++e) {
            const rail::Point p = rail::end_of(current->rail, e);
            std::vector<uint8_t*> others;
            for (const RailObject& r : rails)
                if (r.object != current->object)
                    for (int k = 0; k < 2; ++k) {
                        const rail::Point q = rail::end_of(r.rail, k);
                        if (rail::close(q.x, p.x) && rail::close(q.y, p.y)) others.push_back(r.object);
                    }
            if (others.size() == 1 && std::find(section.begin(), section.end(), others[0]) == section.end())
                section.push_back(others[0]);
        }
    }
    return section;
}
// ---- the ground ----
//
// The heights of the ground are a short per 8 x 8 px cell (World.grid, saved as GRID): what objects
// stand on and what the trains climb. The ground's picture is drawn again for them as they change
// (the relief, editor_ground.h: raised ground shows higher, shaded by its slope, its height texture
// with it) - always for the Ground height tool, for the track's and the buildings' flattening when
// the picture is the map's own (not a campaign terrain's lNN.vid as it came). The Ground height tool
// works on the cells in a circle around the cursor while the button is held (held still it goes on
// every 150 ms), in the mode chosen in its row above the bar (or with M):
//  - Raise: the left button raises, the right one lowers - strength levels a step in the middle of
//    the brush, out to its edge less and less (a soft edge) or as much (a hard one: cliffs, plateaus),
//  - Flatten: toward the level where the stroke begins (begun on the track, the track's level) or the
//    level taken with Alt+click (the pipette),
//  - Smooth: toward the mean of the 3 x 3 cells,
//  - Ramp: a drag from one point to another lays an even slope between their levels along the line,
//    as wide as the brush (a driveway up to a plateau),
//  - Rough: a slight random unevenness (seeded by the stroke: undo and redo keep its result).
// Shift flattens and Ctrl smooths for a stroke without changing the mode. The contours (H, and always
// with the tool) show the heights over the whole view. The cells of the track and the
// ring around them are left as the Track tool made them (MAP_RULES.md 3: flat at the track's
// height, a half ramp around). When the button is let go the objects stand on the new ground
// again (their height above it is kept: a fort's guns on its wall) and the stroke is one step
// of the history. Every height goes through World_SetGroundZ.

enum class Brush { Raise, Lower, Flatten, Smooth, Ramp, Rough };
const char* const BRUSH_NAMES[] = {"raise", "lower", "flatten", "smooth", "ramp", "rough"};
const char* const BRUSH_KEYS[] = {"BrushRaise", "BrushLower", "BrushFlatten", "BrushSmooth", "BrushRamp", "BrushRough"};
Brush g_brush = Brush::Raise;   // the mode (Lower is Raise's right button)
const char* brush_name(Brush b) { return ui_text(BRUSH_KEYS[static_cast<int>(b)], BRUSH_NAMES[static_cast<int>(b)]); }
const char* brush_name() { return brush_name(g_brush); }
int g_radius = 2;   // cells of the brush (the Height tool) / 8 px of the scatter (Decals)
constexpr int MAX_RADIUS = 12, MIN_Z = 0, MAX_Z = 400;
int g_strength = 2;          // the Height tool's strength: levels a step in the middle of the brush (1-5)
bool g_hard_edge = false;    // its edge: soft or hard
int g_flatten_level = -1;    // the level taken with Alt+click for Flatten (-1: where the stroke begins)
constexpr int MIN_STRENGTH = 1, MAX_STRENGTH = 5;
constexpr DWORD HEIGHT_REPEAT = 150;        // ms: the brush held still works again (a window timer)
constexpr UINT_PTR HEIGHT_TIMER = 0x4c48;

// The frames since a stroke began and what they spent (ms): the game's own scene, and of the
// overlay the contours, the brush, the bar and the rows - for the stroke's log line.
struct FrameTimes {
    int frames = 0;
    double began = 0, scene = 0, contours = 0, tool = 0, bar = 0, options = 0;
} g_frame_times;

void stroke_timing_begin() {
    g_frame_times = FrameTimes();
    g_frame_times.began = ground_clock();
    ground_times(true);
}

// A stroke's log line (a test, or a stroke whose frames were slow - over 20 ms a frame).
void stroke_timing_end(const char* what, int steps) {
    const double ms = ground_clock() - g_frame_times.began;
    const FrameTimes& f = g_frame_times;
    const GroundTimes t = ground_times(true);
    if (!g_test && (f.frames == 0 || ms / f.frames <= 20)) return;
    const double per = f.frames ? 1.0 / f.frames : 0;
    patch::log("editor: %s stroke: %d steps, %d frames in %.0f ms (%.0f fps); relief %.0f ms (%d), textures %.0f ms (%d writes, %d locks), "
               "brush %.0f ms (%d); a frame: scene %.1f, contours %.1f, tool %.1f, bar %.1f, rows %.1f ms",
               what, steps, f.frames, ms, f.frames * 1000 / (std::max)(1.0, ms), t.relief, t.reliefs, t.upload, t.uploads, t.locks,
               t.paint, t.paints, f.scene * per, f.contours * per, f.tool * per, f.bar * per, f.options * per);
}
int g_spacing = 16;   // Decals: the least distance between two decals, px (< and >)
constexpr int MIN_SPACING = 4, MAX_SPACING = 64, SPACING_STEP = 4;

struct Stroke {
    bool active = false;
    int level = 0;                         // Flatten: the height where it began
    rail::Cell last = {-1, -1};            // the cell of the last step (one step a cell)
    bool gap = false;                      // the cursor went over the bar or the rows: no steps from there
    std::map<rail::Cell, short> before;    // the cells changed, as they were
    std::map<rail::Cell, float> parts;     // Height: the parts of a level each cell has had so far
    std::set<rail::Cell> track;            // the track's cells and their ring: not touched
    std::vector<uint8_t*> objects;         // the objects that may stand on changed ground
    std::vector<float> lift;               // their height above the ground at the start
    std::vector<State> object_before;
    int nvid = 0, army = 0;                // Decals, a scattering Place: what it places, in which army
    std::vector<uint8_t*> made;            // Decals: the ones placed
    std::vector<uint8_t*> erased;          // Decals: the ones taken away
    std::vector<State> erased_before;
    float last_x = -1e9f, last_y = -1e9f;  // Decals: where the last ones went
    DWORD time = 0;                        // Height: the last step (held still, the brush goes on: HEIGHT_TIMER)
    bool relief = false;                   // the picture follows (editor_ground.h)
    std::vector<short> grid_from;          // the GRID when it began
    Brush brush = Brush::Raise;            // Height: what this stroke does (the mode, or Lower, Shift, Ctrl)
    bool right = false;                    // Height: begun with the right button
    rail::Cell ramp_from = {-1, -1};       // Ramp: where the drag began and its level
    int ramp_level = 0;
    rail::Cell ramp_to = {-1, -1};         // ... and the last cell the cursor had on the map (not under the
                                           // bar, the rows, a panel or out of the window: let go there, the
                                           // ramp ends here - the stroke closes whole)
    uint32_t seed = 0;                     // Rough: its randomness
    int steps = 0;
    // Height: the cells changed since the picture last followed (drawn once a frame, relief_flush)
    bool dirty = false;
    int dx0 = 0, dy0 = 0, dx1 = -1, dy1 = -1, dz_lo = 1 << 20, dz_hi = -(1 << 20);
} g_stroke;

bool ground_paintable(bool quiet);   // the ground's picture, below

// Whether the ground's picture follows a change of the heights: always for the Ground height tool (a
// campaign terrain's picture then becomes the map's own, saved with it as a painted one is), for the
// track's and the buildings' flattening only when the picture is the map's own already.
bool relief_on(bool height_tool) {
    if (!height_tool) {
        if (ground_ready()) {
            if (!ground_own()) return false;
        } else {
            const char* map = at<const char*>(world(), W_LEVEL_FILE);
            if (!map || campaign_ground_image(map_ground_image(map))) return false;
        }
    }
    return ground_paintable(true);
}

// The picture drawn again for changes of the GRID already made (the track's, a building's
// footprint): the patch for the step's history, or null.
std::shared_ptr<PaintPatch> relief_for(const std::vector<GridChange>& changes) {
    ground_stroke_lost();   // an answer of a stroke before is not this one's
    if (changes.empty() || !grid() || !relief_on(false)) return nullptr;
    const int w = grid_width(), h = grid_height();
    std::vector<short> to(grid(), grid() + w * h), from = to;
    int cx0 = w, cy0 = h, cx1 = -1, cy1 = -1;
    for (const GridChange& c : changes) {
        from[c.cy * w + c.cx] = c.before;
        cx0 = (std::min)(cx0, c.cx);
        cy0 = (std::min)(cy0, c.cy);
        cx1 = (std::max)(cx1, c.cx);
        cy1 = (std::max)(cy1, c.cy);
    }
    ground_stroke_begin();
    ground_relief(from.data(), to.data(), w, h, cx0, cy0, cx1, cy1, 1 << 20, -(1 << 20));
    return ground_stroke_end();
}

// The cell under the cursor (on the ground) and its world point.
rail::Cell cursor_cell(float& x, float& y) {
    float z;
    map_point(g_mouse, vid_by_number(VID_SEMAPHORE), x, y, z);
    return {static_cast<int>(std::floor(x / 8)), static_cast<int>(std::floor(y / 8))};
}

// The Ground height tool and the track (its row's TRACK: NOT COVERED / COVERED): by default the cells
// under the rails and their ring keep their height (the rails stay in sight in a cutting, a raised
// line keeps the ground under it), COVERED lets the brush change them too - the terrain goes over
// the track freely (the rails may sink under it; the Track tool's own flattening is not undone).
bool g_track_covered = false;

// The Ground height tool colours its brush's cells by it every frame, so the answer is kept for the
// same input (rail::cells reads only the rails' ends and the grid's size): on The Factory (368 rails)
// it was 2.6 ms of every frame of that tool (2026-11-06).
std::set<rail::Cell> track_cells() {
    std::vector<rail::Segment> segments;
    for (const RailObject& r : map_rails()) {
        const rail::Point a = rail::end_of(r.rail, 0), b = rail::end_of(r.rail, 1);
        segments.push_back({a, b, r.rail.x, r.rail.y, r.rail.shape, a, b});
    }
    uint64_t key = 1469598103934665603ull;
    auto mix = [&](const void* p, size_t n) {
        for (size_t i = 0; i < n; ++i) key = (key ^ static_cast<const uint8_t*>(p)[i]) * 1099511628211ull;
    };
    const int size[2] = {grid_width(), grid_height()};
    mix(size, sizeof size);
    for (const rail::Segment& g : segments) {
        const double ends[4] = {g.a.x, g.a.y, g.b.x, g.b.y};
        mix(ends, sizeof ends);
    }
    static uint64_t kept_key = 0;
    static bool kept = false;
    static std::set<rail::Cell> kept_cells;
    if (kept && key == kept_key) return kept_cells;
    std::set<rail::Cell> cells, ring;
    rail::cells(segments, size[0], size[1], cells, ring);
    cells.insert(ring.begin(), ring.end());
    kept = true;
    kept_key = key;
    kept_cells = cells;
    return cells;
}

// Objects that stand on the ground: not rails, cars, screen objects - nor regions, whose z is their
// water's or fog's level (a sheet's splash region went down with the ground of a pit dug under it,
// 30 levels below its lava, until 2026-11-06).
bool follows_ground(uint8_t* o) {
    return pickable(o) && class_of(o) != B_RAIL && class_of(o) != B_ENGINE && !is_region(o);
}

bool in_grid(const rail::Cell& c) { return c.first >= 0 && c.first < grid_width() && c.second >= 0 && c.second < grid_height(); }

// The Ground height tool raises the GRID and redraws the picture with it (the relief); on a map whose
// picture is too big to paint, or when it does not fit in memory, the tool refuses the stroke with
// the message (the GRID alone would leave the picture's relief behind). False then.
bool start_height_stroke(bool right) {
    if (grid() && !ground_ready()) {
        const char* map = at<const char*>(world(), W_LEVEL_FILE);
        int pw = 0, ph = 0;
        if (map && ground_too_big(map, pw, ph)) {
            ground_paintable(false);   // says MsgGroundTooBig
            return false;
        }
        if (!ground_paintable(true) && ground_prepare_failed()) return false;   // it said MsgGroundNoMemory
    }
    g_stroke = Stroke();
    g_stroke.active = true;
    stroke_timing_begin();
    g_stroke.right = right;
    g_stroke.brush = right ? Brush::Lower : g_brush;
    if (shift_down()) g_stroke.brush = Brush::Flatten;   // for the stroke, the mode stays
    else if (g_ctrl || GetKeyState(VK_CONTROL) < 0) g_stroke.brush = Brush::Smooth;
    if (!g_track_covered) g_stroke.track = track_cells();   // the track's cells and their ring stay as they are
    float x, y;
    const rail::Cell c = cursor_cell(x, y);
    const int here = in_grid(c) ? ground_cell(c.first, c.second) : 0;
    g_stroke.level = g_flatten_level >= 0 ? g_flatten_level : here;
    g_stroke.seed = GetTickCount() ^ (static_cast<uint32_t>(c.first) * 73856093u) ^ (static_cast<uint32_t>(c.second) * 19349663u);
    if (g_stroke.brush == Brush::Flatten) {
        if (g_flatten_level >= 0) MESSAGE("MsgFlattenPicked", "ground: flatten to level %d (taken with Alt+click)", g_stroke.level);
        else MESSAGE("MsgFlattenTo", "ground: flatten to level %d (where the stroke began)", g_stroke.level);
    }
    if (g_stroke.brush == Brush::Ramp) {
        g_stroke.ramp_from = c;
        g_stroke.ramp_to = c;
        g_stroke.ramp_level = here;
        MESSAGE("MsgRampFrom", "ramp: from level %d - drag to its other end", here);
    }
    if (grid() && relief_on(true)) {
        g_stroke.relief = true;
        g_stroke.grid_from.assign(grid(), grid() + grid_width() * grid_height());
        ground_stroke_begin();
    }
    for_each_object([&](uint8_t* o) {
        if (!follows_ground(o)) return;
        g_stroke.objects.push_back(o);
        g_stroke.lift.push_back(at<float>(o, O_Z) - ground_z(vid_of(o), at<float>(o, O_X), at<float>(o, O_Y)));
        g_stroke.object_before.push_back(state_of(o));
    });
    return true;
}

uint32_t mix(uint32_t h) {
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    return h ^ (h >> 16);
}

// The cells changed by a step (`heights`: the new levels), with the relief of the picture.
void apply_heights(const std::vector<std::pair<rail::Cell, short>>& heights) {
    const int w = grid_width(), h = grid_height();
    int cx0 = w, cy0 = h, cx1 = -1, cy1 = -1, z_lo = 1 << 20, z_hi = -(1 << 20);
    for (const auto& ch : heights) {   // all from the heights before this step (the smoothing)
        const short was = ground_cell(ch.first.first, ch.first.second);
        g_stroke.before.emplace(ch.first, was);
        set_ground_cell(ch.first.first, ch.first.second, ch.second);
        cx0 = (std::min)(cx0, ch.first.first);
        cy0 = (std::min)(cy0, ch.first.second);
        cx1 = (std::max)(cx1, ch.first.first);
        cy1 = (std::max)(cy1, ch.first.second);
        z_lo = (std::min)(z_lo, static_cast<int>(was));
        z_hi = (std::max)(z_hi, static_cast<int>(was));
    }
    // the picture as it shows the new heights, from the stroke's start (no loss step by step), drawn
    // once a frame for all the steps since the last one (a quick drag has several steps a frame)
    if (g_stroke.relief && !heights.empty()) {
        if (g_stroke.dirty) {
            cx0 = (std::min)(cx0, g_stroke.dx0);
            cy0 = (std::min)(cy0, g_stroke.dy0);
            cx1 = (std::max)(cx1, g_stroke.dx1);
            cy1 = (std::max)(cy1, g_stroke.dy1);
            z_lo = (std::min)(z_lo, g_stroke.dz_lo);
            z_hi = (std::max)(z_hi, g_stroke.dz_hi);
        }
        g_stroke.dx0 = cx0;
        g_stroke.dy0 = cy0;
        g_stroke.dx1 = cx1;
        g_stroke.dy1 = cy1;
        g_stroke.dz_lo = z_lo;
        g_stroke.dz_hi = z_hi;
        g_stroke.dirty = true;
    }
}

// The picture drawn for the steps since the last frame (before the frame, and when the stroke ends).
void relief_flush() {
    if (!g_stroke.active || !g_stroke.relief || !g_stroke.dirty || !grid()) return;
    g_stroke.dirty = false;
    ground_relief(g_stroke.grid_from.data(), grid(), grid_width(), grid_height(), g_stroke.dx0, g_stroke.dy0, g_stroke.dx1,
                  g_stroke.dy1, g_stroke.dz_lo, g_stroke.dz_hi);
}

// The weight of the brush at a distance d (0 in the middle, 1 at its edge).
float brush_weight(float d) {
    if (d >= 1) return 0;
    if (g_hard_edge) return 1;
    const float t = 1 - d;
    return t * t * (3 - 2 * t);
}

// Ramp, when the drag ends: the cells within the brush of the line from where it began to where it
// ends get the level along it - the begin's level to the end's -, the edge as the brush's.
void ramp_apply() {
    float x, y;
    const rail::Cell a = g_stroke.ramp_from, b = in_grid(g_stroke.ramp_to) ? g_stroke.ramp_to : cursor_cell(x, y);
    if (!in_grid(a) || !in_grid(b)) return;
    patch::log("edit: ramp from cell %d,%d to cell %d,%d", a.first, a.second, b.first, b.second);
    const int la = g_stroke.ramp_level, lb = ground_cell(b.first, b.second);
    const float ux = static_cast<float>(b.first - a.first), uy = static_cast<float>(b.second - a.second), len2 = ux * ux + uy * uy;
    const int r = g_radius;
    std::vector<std::pair<rail::Cell, short>> heights;
    for (int cy = (std::min)(a.second, b.second) - r; cy <= (std::max)(a.second, b.second) + r; ++cy)
        for (int cx = (std::min)(a.first, b.first) - r; cx <= (std::max)(a.first, b.first) + r; ++cx) {
            const rail::Cell c{cx, cy};
            if (!in_grid(c) || g_stroke.track.count(c)) continue;
            float t = len2 > 0 ? ((cx - a.first) * ux + (cy - a.second) * uy) / len2 : 0;
            t = (std::max)(0.0f, (std::min)(1.0f, t));
            const float d = std::hypot(cx - (a.first + ux * t), cy - (a.second + uy * t)) / (r + 0.5f);
            const float weight = brush_weight(d);
            if (weight <= 0) continue;
            const int z = ground_cell(cx, cy);
            const int to = (std::max)(MIN_Z, (std::min)(MAX_Z, static_cast<int>(std::lround(z + (la + (lb - la) * t - z) * weight))));
            if (to != z) heights.push_back({c, static_cast<short>(to)});
        }
    apply_heights(heights);
    MESSAGE("MsgRampDone", "ramp: from level %d to %d", la, lb);
}

// One step of the brush with its middle in the cell `centre`.
void height_dab(const rail::Cell& centre) {
    ++g_stroke.steps;
    const int w = grid_width(), h = grid_height();
    const Brush brush = g_stroke.brush;
    const float blend = (std::min)(1.0f, g_strength * 0.4f);   // Flatten and Smooth: how far toward the aim a step goes
    std::vector<std::pair<rail::Cell, short>> heights;
    for (int dy = -g_radius; dy <= g_radius; ++dy)
        for (int dx = -g_radius; dx <= g_radius; ++dx) {
            if (dx * dx + dy * dy > g_radius * g_radius) continue;
            const rail::Cell c = {centre.first + dx, centre.second + dy};
            if (c.first < 0 || c.first >= w || c.second < 0 || c.second >= h || g_stroke.track.count(c)) continue;
            const int z = ground_cell(c.first, c.second);
            int to = z;
            const float weight = brush_weight(std::sqrt(static_cast<float>(dx * dx + dy * dy)) / (g_radius + 0.5f));
            if (brush == Brush::Raise || brush == Brush::Lower) {
                // the step's parts of a level kept for the cell's next step - so hills come out round
                float& part = g_stroke.parts[c];
                part += g_strength * weight;
                const int n = static_cast<int>(part);
                part -= n;
                to = brush == Brush::Raise ? z + n : z - n;
            } else if (brush == Brush::Flatten) {
                to = static_cast<int>(std::lround(z + (g_stroke.level - z) * (std::min)(1.0f, 2 * weight * blend)));
            } else if (brush == Brush::Rough) {
                const uint32_t r = mix(g_stroke.seed + static_cast<uint32_t>(g_stroke.steps) * 2654435761u +
                                       static_cast<uint32_t>(c.first) * 40503u + static_cast<uint32_t>(c.second) * 9973u);
                to = z + static_cast<int>(std::lround(((r & 1023) / 511.5f - 1) * g_strength * 0.5f * weight));
            } else {
                int sum = 0, n = 0;
                for (int ny = -1; ny <= 1; ++ny)
                    for (int nx = -1; nx <= 1; ++nx) {
                        const int px = c.first + nx, py = c.second + ny;
                        if (px < 0 || px >= w || py < 0 || py >= h) continue;
                        sum += ground_cell(px, py);
                        ++n;
                    }
                to = static_cast<int>(std::lround(z + (static_cast<double>(sum) / n - z) * (std::min)(1.0f, weight * blend * 2)));
            }
            to = (std::max)(MIN_Z, (std::min)(MAX_Z, to));
            if (to != z) heights.push_back({c, static_cast<short>(to)});
        }
    apply_heights(heights);
}

// A step of the stroke at the cursor's cell - and at every cell between it and the last step's: the
// mouse moves come a frame or more apart, and a quick drag took the brush only to the cells they
// fell in, so the stroke was a row of dots 50-80 px apart (an 800 px drag of a brush of radius 0
// raised 11 cells) and a ring drawn quickly did not close; now every cell of the way gets its step,
// as a slow drag gives them. Held still, the repeat timer steps again where it is (`again`).
void height_step(bool again = false) {
    if (g_stroke.brush == Brush::Ramp) {   // laid when the drag ends, to the last cell on the map
        float rx, ry;
        g_stroke.ramp_to = cursor_cell(rx, ry);
        g_stroke.gap = false;
        return;
    }
    float x, y;
    const rail::Cell centre = cursor_cell(x, y);
    if (centre == g_stroke.last && !again) return;
    const rail::Cell from = g_stroke.last;
    g_stroke.last = centre;
    g_stroke.time = GetTickCount();
    if (!again && g_stroke.steps > 0 && !g_stroke.gap) {
        const int dx = centre.first - from.first, dy = centre.second - from.second;
        const int n = (std::max)(std::abs(dx), std::abs(dy));
        for (int i = 1; i < n; ++i)
            height_dab({from.first + static_cast<int>(std::lround(static_cast<double>(dx) * i / n)),
                        from.second + static_cast<int>(std::lround(static_cast<double>(dy) * i / n))});
    }
    g_stroke.gap = false;
    height_dab(centre);
}

void end_height_stroke() {
    if (!g_stroke.active) return;
    relief_flush();
    g_stroke.active = false;
    std::vector<GridChange> changes;
    for (const auto& c : g_stroke.before) {
        const short now = ground_cell(c.first.first, c.first.second);
        if (now != c.second) changes.push_back({c.first.first, c.first.second, c.second, now});
    }
    const std::shared_ptr<PaintPatch> relief = g_stroke.relief ? ground_stroke_end() : nullptr;
    stroke_timing_end("height", g_stroke.steps);
    if (changes.empty()) {
        if (relief) ground_apply(*relief, false);   // back as it was (a stroke that changed nothing in the end)
        return;
    }
    std::vector<uint8_t*> moved;
    std::vector<State> moved_before;
    // The objects stand on the new ground, but a gun in its host's socket and a piece of a whole go by
    // their host - up or down as far as it went, or not at all when the host stayed (issue #14: the
    // ground raised under a mining plant's gun lifted the gun alone, a gap above its tower)
    std::set<uint8_t*> riders;
    for (uint8_t* o : g_stroke.objects)
        if (is_gun(nvid_of(o)) || is_piece(nvid_of(o)))
            if (host_of(o)) riders.insert(o);
    for (size_t i = 0; i < g_stroke.objects.size(); ++i) {
        uint8_t* o = g_stroke.objects[i];
        if (riders.count(o)) continue;
        const std::vector<uint8_t*> group = group_of(o);   // found before the host moves (pieces by their height)
        const float z = ground_z(vid_of(o), at<float>(o, O_X), at<float>(o, O_Y)) + g_stroke.lift[i];
        const float dz = z - at<float>(o, O_Z);
        if (std::fabs(dz) < 0.5f) continue;
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, at<float>(o, O_X), at<float>(o, O_Y), z);
        moved.push_back(o);
        moved_before.push_back(g_stroke.object_before[i]);
        for (size_t k = 1; k < group.size(); ++k) {
            uint8_t* r = group[k];
            if (is_car(o) || std::find(moved.begin(), moved.end(), r) != moved.end()) continue;
            const auto at_i = std::find(g_stroke.objects.begin(), g_stroke.objects.end(), r);
            moved_before.push_back(at_i != g_stroke.objects.end() ? g_stroke.object_before[at_i - g_stroke.objects.begin()] : state_of(r));
            reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(r, nullptr, at<float>(r, O_X), at<float>(r, O_Y), at<float>(r, O_Z) + dz);
            moved.push_back(r);
        }
    }
    commit({"OpHeight", "ground height"}, moved, moved_before);
    g_undo.back().grid = changes;
    step_paint(relief);
    MESSAGE("MsgGround", "ground: %s - %u cells, %u objects on them", brush_name(g_stroke.brush),
            static_cast<unsigned>(changes.size()), static_cast<unsigned>(moved.size()));
}

// The picture's patch of the step just recorded. When there was no memory to keep it (ground_stroke_end
// said so in the status line) the step goes: undoing its other half - the GRID, the objects - would leave
// the picture and the ground apart. The change stays; it cannot be undone.
void step_paint(std::shared_ptr<PaintPatch> patch) {
    if (g_undo.empty()) return;
    if (ground_stroke_lost()) {
        g_undo.pop_back();
        patch::log("edit: the step is not kept - no memory for its picture");
        return;
    }
    g_undo.back().paint = std::move(patch);
}

// A building's footprint flattened at the height under its middle (ground.h), as grid changes.
std::vector<GridChange> flatten_under(uint8_t* o) {
    std::vector<GridChange> changes;
    const int w = grid_width(), h = grid_height();
    const int cx = static_cast<int>(at<float>(o, O_X)) / 8, cy = static_cast<int>(at<float>(o, O_Y)) / 8;
    if (!grid() || cx < 0 || cx >= w || cy < 0 || cy >= h) return changes;
    for (const ground::Height& c : ground::footprint(grid(), w, h, at<float>(o, O_X), at<float>(o, O_Y),
                                                     at<float>(vid_of(o), V_SIZE_X), at<float>(vid_of(o), V_SIZE_Y),
                                                     ground_cell(cx, cy))) {
        const short before = ground_cell(c.cx, c.cy);
        if (before == c.z) continue;
        changes.push_back({c.cx, c.cy, before, c.z});
        set_ground_cell(c.cx, c.cy, c.z);
    }
    return changes;
}

// ---- decals in quantity ----
//
// The Decals tool places the decal chosen with [ and ] (or picked in the palette: a click on the
// chosen Decals entry opens it). A click puts one at the cursor; dragging scatters them around it -
// 1 + the radius of them a step, in a circle of 8 px x the radius (+ and -), radius 0 one a step.
// Each is turned at random (a decal's directions are its variants) and none goes nearer than the
// spacing (< and >) to a decal already there, so they do not stack. With Shift it takes away every
// decal in the circle (the 61 VIDs of class 8, the beds as well). A stroke is one step of the history.
//
// A map's first decal is the plant it has most of (its terrain's), else the round bush (936).

constexpr int DEFAULT_DECAL = 936;
// decals that are not ground cover: beds (BEDS), wrecks, buildings, track and industry pieces
constexpr int NOT_COVER[] = {93, 96, 98, 177, 266, 530, 627, 804, 842, 849, 869, 871, 888, 929, 937};

bool is_decal(int nvid) { return std::find(g_decals.begin(), g_decals.end(), nvid) != g_decals.end(); }

// A decal of the ground's cover (grass, bushes, stones ...): it scatters by default (placing helps).
bool ground_cover(int nvid) {
    return is_decal(nvid) && bed_kind_of(nvid) < 0 && std::find(std::begin(NOT_COVER), std::end(NOT_COVER), nvid) == std::end(NOT_COVER);
}

void choose_default_decal() {
    std::map<int, int> count;
    for_each_object([&](uint8_t* o) {
        const int n = nvid_of(o);
        if (!removed(o) && is_decal(n) && !is_bed(n) && std::find(std::begin(NOT_COVER), std::end(NOT_COVER), n) == std::end(NOT_COVER))
            ++count[n];
    });
    int best = DEFAULT_DECAL;
    for (const auto& c : count)
        if (c.second > (count.count(best) ? count[best] : 0)) best = c.first;
    const auto it = std::find(g_decals.begin(), g_decals.end(), best);
    if (it != g_decals.end()) g_decal = static_cast<int>(it - g_decals.begin());
}

uint32_t g_random = 12345;
int random_below(int n) {
    g_random = g_random * 1103515245u + 12345u;
    return n > 0 ? static_cast<int>((g_random >> 8) % static_cast<uint32_t>(n)) : 0;
}

// A decal (not a bed) nearer than d to (x, y) - for an object scattered, one of its own VID.
bool decal_near(float x, float y, float d, int nvid) {
    const bool decal = is_decal(nvid);
    bool found = false;
    for_each_object([&](uint8_t* o) {
        if (found || removed(o) || (decal ? is_bed(nvid_of(o)) || !is_decal(nvid_of(o)) : nvid_of(o) != nvid)) return;
        if (std::hypot(at<float>(o, O_X) - x, at<float>(o, O_Y) - y) < d) found = true;
    });
    return found;
}

PlacePlan plan_place(POINT p, int nvid, uint8_t* v);

// A step of the Decals tool's stroke, or of a scattering Place (g_stroke.nvid: what it places).
bool pipe_line_on();   // the pipeline's line, below
void move_pipe_line();

void decal_step(bool first) {
    if (!first && pipe_line_on()) {   // the pipeline's line: its end follows the cursor
        move_pipe_line();
        return;
    }
    const int nvid = g_stroke.nvid ? g_stroke.nvid : decal_nvid();
    const bool decal = is_decal(nvid);
    float x, y;
    cursor_cell(x, y);
    const float r = 8.0f * g_radius, gap = static_cast<float>(g_spacing);
    // one by one (X): a click places one, a drag nothing more - but Shift takes away along the drag
    if (!first && !shift_down() && !scatter_on(nvid)) return;
    if (!first && std::hypot(x - g_stroke.last_x, y - g_stroke.last_y) < (std::max)(gap, r))
        return;
    g_stroke.last_x = x;
    g_stroke.last_y = y;
    if (shift_down()) {
        for_each_object([&](uint8_t* o) {
            if (removed(o) || (decal ? !is_decal(nvid_of(o)) : nvid_of(o) != nvid)) return;
            if (std::hypot(at<float>(o, O_X) - x, at<float>(o, O_Y) - y) > (std::max)(r, 12.0f)) return;
            g_stroke.erased.push_back(o);
            g_stroke.erased_before.push_back(state_of(o));
        });
        for (size_t i = 0; i < g_stroke.erased.size(); ++i)
            if (!removed(g_stroke.erased[i])) {
                State gone = g_stroke.erased_before[i];
                gone.present = false;
                apply(g_stroke.erased[i], gone);
            }
        return;
    }
    uint8_t* v = vid_by_number(nvid);
    if (!v) return;
    const int dirs = (std::max)(1, at<int>(v, V_ND_DIR));
    const bool scatter = !first && g_radius > 0;   // a click: one at the cursor
    const bool one_by_one = !scatter_on(nvid);    // placed as shown, wherever the others are
    const int count = scatter ? 1 + g_radius : 1;
    const bool lift_ok = vid_liftable(v);
    const float lift = lift_ok ? static_cast<float>(g_place_lift) : 0.0f;
    int placed = 0;
    for (int tries = 0; placed < count && tries < count * 4; ++tries) {
        float px = x, py = y;
        if (scatter) {   // a point of the circle
            do {
                px = x + (random_below(2001) - 1000) / 1000.0f * r;
                py = y + (random_below(2001) - 1000) / 1000.0f * r;
            } while (std::hypot(px - x, py - y) > r);
        } else if (g_grid_on) {
            grid_snap(px, py);
        }
        if (!one_by_one && decal_near(px, py, gap, nvid)) {
            if (!scatter) break;
            continue;
        }
        // the look shown (R / E) or drawn (Q), or - scattered - one of its looks at random
        int direction = dirs <= 1 ? 0 : scatter ? random_below(dirs) * 256 / dirs
                                                : to_step(g_random_turn ? g_random_direction : g_place_direction, dirs);
        // RANDOM HEIGHT: the first one where the preview shows it, the others drawn each
        const float spread = random_lift_for(nvid) && lift_ok ? static_cast<float>(scatter ? random_lift_draw() : g_random_lift) : 0.0f;
        float pz = (std::max)(static_cast<float>(MIN_LIFT), (std::min)(static_cast<float>(MAX_LIFT), lift + spread)) + ground_z(v, px, py);
        if (!decal && !scatter) {   // an object's first one: where the preview shows it (the grid, the track)
            const PlacePlan pl = plan_place(g_mouse, nvid, v);
            px = pl.x, py = pl.y, pz = pl.z, direction = pl.direction;
        }
        if (uint8_t* o = create(nvid, px, py, pz, direction, g_stroke.army)) {
            g_stroke.made.push_back(o);
            ++placed;
        }
    }
    if (!scatter && placed && g_random_turn) roll_turn();
    if (!scatter && placed && g_random_lift_on) roll_lift();   // the next first one: another height, shown
    if (first && placed == 0)
        MESSAGE("MsgDecalTaken", "a decal is nearer than %d px here - the spacing (< >) keeps them apart", g_spacing);
}

// ---- the pipeline's line (VID 627) ----
//
// The pipeline (трубопровод, VID 627, a decal of DECORATIONS) is 37 looks of a short pipe - the rails'
// 37 shapes at a smaller size: frames 0-3 the four straight pieces, 4-11 the eight curves, 12-35 the
// same raised at one end (MAP_RULES.md 3, rail_rules.h). No mission lays it. Dragged in the Decals
// tool it is laid as a line from where the drag began to where it is let go (the maintainer's choice,
// 2026-11-29): a piece every PipeLook.length px along it in the look nearest the line's angle - a
// straight piece, or for the angles between them the two curves that make an S of it one after the
// other, as a rail line between a straight and a diagonal is made of curves -, each piece put so that
// its drawn middle is on the line; the preview shows the pieces while the drag goes on, the whole line
// is one step of the history. A line begun within PIPE_JOIN px of the end of the last one starts there,
// so a bend is made of lines one after another. A click puts one piece in the look shown, as before;
// Shift and a drag still take decals away.
constexpr int VID_PIPE = 627;
constexpr float PIPE_JOIN = 12;
struct PipeLook {
    int frame;
    float angle;    // its long axis on the screen, degrees from +x, y down
    float length;   // its length along that axis, px
    float dx, dy;   // its drawn middle against the object's point (the 35 x 35 frame's middle)
};
// measured from vid\627.vid (the principal axis of each frame's drawn pixels)
constexpr PipeLook PIPE_LOOKS[] = {
    {0, 90.0f, 16.0f, 0.0f, -3.8f},   {1, -1.9f, 16.2f, 0.1f, -3.9f},   {2, -35.2f, 23.6f, -0.3f, -3.5f}, {3, 35.0f, 23.6f, 0.4f, -3.5f},
    {4, -54.6f, 18.8f, 2.9f, -4.0f},  {5, 55.5f, 18.8f, -3.0f, -4.1f},  {6, 55.3f, 19.1f, 2.8f, -3.8f},  {7, -55.7f, 18.9f, -2.9f, -3.8f},
    {8, 21.4f, 20.0f, 0.8f, -1.7f},   {9, -20.7f, 20.4f, 0.9f, -5.9f},  {10, 20.7f, 20.4f, -0.9f, -5.9f}, {11, -21.0f, 20.0f, -0.8f, -1.8f}};
// the looks a line takes: a straight one, or two curves one after the other
struct PipeRun {
    int first, second;
};
constexpr PipeRun PIPE_RUNS[] = {{0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 7}, {5, 6}, {8, 10}, {9, 11}};

struct PipeLine {
    bool active = false;
    float ax = 0, ay = 0, bx = 0, by = 0;   // where the drag began, where it is (map points on the ground)
} g_pipe;
bool g_pipe_end_known = false;
float g_pipe_end_x = 0, g_pipe_end_y = 0;   // the end of the last line laid

struct PipePiece {
    float x, y;
    int frame;
};

// The pieces of the line from (ax, ay) to (bx, by): none for a line shorter than a piece's half.
std::vector<PipePiece> pipe_pieces(float ax, float ay, float bx, float by) {
    std::vector<PipePiece> out;
    const float dx = bx - ax, dy = by - ay, d = std::hypot(dx, dy);
    if (d < 4) return out;
    const float angle = std::atan2(dy, dx) * 57.29578f;
    auto off = [](float a, float b) {   // the angle between two axes, 0-90
        float t = std::fmod(std::fabs(a - b), 180.0f);
        return t > 90 ? 180 - t : t;
    };
    const PipeRun* best = &PIPE_RUNS[0];
    float best_off = 1e9f;
    for (const PipeRun& r : PIPE_RUNS) {
        const float o = off(angle, (PIPE_LOOKS[r.first].angle + PIPE_LOOKS[r.second].angle) / 2);
        if (o < best_off) best_off = o, best = &r;
    }
    const float step = (PIPE_LOOKS[best->first].length + PIPE_LOOKS[best->second].length) / 2;
    const int n = (std::max)(1, static_cast<int>(std::lround(d / step)));
    const float ux = dx / d, uy = dy / d;
    for (int k = 0; k < n; ++k) {
        const PipeLook& l = PIPE_LOOKS[k % 2 ? best->second : best->first];
        const float t = (k + 0.5f) * step;   // the piece's middle on the line
        out.push_back({ax + ux * t - l.dx, ay + uy * t - l.dy, l.frame});
    }
    return out;
}

bool pipe_line_on() { return g_pipe.active; }

// The Decals tool's press with the pipeline chosen (no Shift): the line begins - at the last line's end
// when that is near.
bool start_pipe_line() {
    if (decal_nvid() != VID_PIPE || shift_down()) return false;
    float x, y;
    cursor_cell(x, y);
    grid_snap(x, y);
    if (g_pipe_end_known && std::hypot(x - g_pipe_end_x, y - g_pipe_end_y) <= PIPE_JOIN) x = g_pipe_end_x, y = g_pipe_end_y;
    g_pipe = PipeLine();
    g_pipe.active = true;
    g_pipe.ax = g_pipe.bx = x;
    g_pipe.ay = g_pipe.by = y;
    return true;
}

void move_pipe_line() {
    float x, y;
    cursor_cell(x, y);
    grid_snap(x, y);
    g_pipe.bx = x;
    g_pipe.by = y;
}

// Let go: the pieces made into the stroke (end_decal_stroke commits them as one step); a click without a
// drag puts one piece at the cursor in the look shown.
void lay_pipe_line() {
    g_pipe.active = false;
    uint8_t* v = vid_by_number(VID_PIPE);
    if (!v) return;
    const float lift = vid_liftable(v) ? static_cast<float>(g_place_lift) : 0.0f;
    const std::vector<PipePiece> pieces = pipe_pieces(g_pipe.ax, g_pipe.ay, g_pipe.bx, g_pipe.by);
    if (pieces.empty()) {
        g_stroke.nvid = VID_PIPE;
        decal_step(true);
        return;
    }
    for (const PipePiece& p : pieces)
        if (uint8_t* o = create(VID_PIPE, p.x, p.y, ground_z(v, p.x, p.y) + lift, direction_of_frame(p.frame, at<int>(v, V_ND_DIR)), 0))
            g_stroke.made.push_back(o);
    g_pipe_end_known = true;
    g_pipe_end_x = g_pipe.bx;
    g_pipe_end_y = g_pipe.by;
    patch::log("edit: pipeline from %.0f,%.0f to %.0f,%.0f: %u pieces of frame %d", g_pipe.ax, g_pipe.ay, g_pipe.bx, g_pipe.by,
               static_cast<unsigned>(g_stroke.made.size()), pieces[0].frame);
}

void draw_vid(uint8_t* v, int frame, float x, float y, float z);   // below
void draw_vid_in(uint8_t* v, int frame, float x, float y, float z, int army);   // below

// The preview of the line being dragged: its pieces as they will lie (in army 0, as lay_pipe_line makes them).
void draw_pipe_line() {
    uint8_t* v = vid_by_number(VID_PIPE);
    if (!v) return;
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const float lift = vid_liftable(v) ? static_cast<float>(g_place_lift) : 0.0f;
    for (const PipePiece& p : pipe_pieces(g_pipe.ax, g_pipe.ay, g_pipe.bx, g_pipe.by))
        draw_vid_in(v, p.frame, p.x - cam_x, p.y - cam_y, ground_z(v, p.x, p.y) + lift, 0);
}

void end_decal_stroke() {
    if (!g_stroke.active) return;
    if (g_pipe.active) lay_pipe_line();   // the pipeline's line: its pieces, one step with the rest
    g_stroke.active = false;
    std::vector<uint8_t*> objects = g_stroke.made;
    std::vector<State> before = states(objects);
    for (State& s : before) s.present = false;
    objects.insert(objects.end(), g_stroke.erased.begin(), g_stroke.erased.end());
    before.insert(before.end(), g_stroke.erased_before.begin(), g_stroke.erased_before.end());
    if (objects.empty()) return;
    const int nvid = g_stroke.nvid ? g_stroke.nvid : decal_nvid();
    commit(g_stroke.erased.empty() ? UiText{"OpDecals", "decals"} : UiText{"OpDecalsAway", "decals away"}, objects, before);
    if (!g_stroke.made.empty() && !is_decal(nvid)) g_selection = {g_stroke.made.back()};
    MESSAGE("MsgDecals", "decals: %u placed (VID %d), %u taken away", static_cast<unsigned>(g_stroke.made.size()), nvid,
            static_cast<unsigned>(g_stroke.erased.size()));
    if (random_lift_for(nvid) && !g_stroke.made.empty()) {   // RANDOM HEIGHT: the heights they got, for the log
        std::string lifts;
        for (uint8_t* o : g_stroke.made)
            lifts += " " + std::to_string(static_cast<int>(std::lround(at<float>(o, O_Z) - ground_z(vid_of(o), at<float>(o, O_X), at<float>(o, O_Y)))));
        patch::log("edit: random height +-%d over %d: above the ground%s", g_random_lift_range, g_place_lift, lifts.c_str());
    }
}

// ---- the ground's picture: Paint, Water, Region ----
//
// The Paint tool paints the ground's picture with a texture sampled from the campaign grounds
// ([ and ] pick it, + and - the brush, Shift puts the original picture back); the Water tool lays
// water or lava the way the missions have it (MAP_RULES.md 2; W picks the kind): the picture is
// lowered under the brush to the bed - the water's level - 25, with a sloping shore, and painted
// with the bed's texture; the GRID cells there go down to the bed (half way in a ring, the track's
// cells left alone); the water tiles of the kind come where they are missing, at the map's level
// of that water (a new one: 20 below the ground where the first stroke begins, swamp water 16,
// lava 12, so their beds stay above a lower kind's level and its tiles do not show); when the stroke
// ends its generators are scattered over the water as far apart as the missions have them, and
// one region of the kind covers the painted water, turning explosions there into splashes. Shift
// takes the water away again (the original picture and GRID - where that original is itself under a
// liquid, the land around, start_land -, the tiles and generators no longer over water). The Region tool draws a region's rectangle with the mouse; its panel sets the rest.
// A stroke is one step of the history (the picture's rectangle, the cells, the objects).

const char* ground_texture_name(int i);
void open_context(uint8_t* o);
int g_texture = 0;              // Paint: the texture ([ and ], editor\textures.tsv's order)
int g_water_kind = 0;           // Water: WATER_KINDS (W)
int g_paint_radius = 40;        // px, + and -
int g_paint_strength = 5;       // Paint: how much of the texture a pass lays (1-5: a fifth to all of it)
bool g_paint_hard = false;      // Paint: the brush's edge soft or hard
bool g_track_bed = false;       // Track: PAINT BED - the gravel bed painted along the track instead of rails laid
bool g_paint_objects = true;    // PAINT BED: LAYS: OBJECTS - the game's bed objects swapped under the rails (true) - or BAND, painted into the picture
// The Track tool's second mode (until 2026-11-30 the Paint tool's GRAVEL BED mode, moved as it was: the same
// brush, strokes and history steps): the gravel bed painted along the rails the brush goes over.
bool bed_painting() { return tool() == Tool::Track && g_track_bed; }
int g_bed_kind = 0;             // its kind (BEDS' order) - the same as the bed of new track (B)
int bed_kind_now() { return g_bed_kind; }
int g_bed_width = BED_WIDTH;    // the band's width (px)
constexpr int MIN_PAINT_RADIUS = 8, MAX_PAINT_RADIUS = 200, PAINT_STEP = 8, WATER_BED = 25;
constexpr int MIN_BED_WIDTH = 8, MAX_BED_WIDTH = 64, BED_WIDTH_STEP = 4;
std::map<rail::Cell, short> g_grid_original;   // the cells the Water tool changed, as the level had them

struct GroundStroke {
    bool active = false, water = false, erase = false;
    bool gap = false;                        // the cursor went over the bar or the rows: no dabs from there
    int level = 0, bed = 0;                  // Water: the water's level, its bed (GRID levels)
    int kind = 0;                            // Water: its kind (W during the stroke is for the next one)
    std::map<rail::Cell, short> grid_before;
    std::set<std::pair<int, int>> tiles;     // Water: the 128 squares with a tile of the kind
    std::set<std::pair<int, int>> others;    // ... and with a tile of another kind (replaced by this one where the brush goes)
    std::map<int, int> levels;               // Water: each kind's level on the map at the start (its tiles' VID -> level, -1 none)
    std::vector<uint8_t*> made;              // Water: the tiles made; the bed: the decals laid
    bool gravel = false, decals = false;     // the gravel bed's band; laid as decals (a campaign terrain)
    float reach = 0;                         // the Decals strip's bed brush: its circle (0: the Paint tool's brush)
    std::vector<uint8_t*> rails;             // the bed: the map's plain rails
    std::set<uint8_t*> bedded;               // ... those the stroke went over
    std::vector<std::pair<uint8_t*, State>> taken;   // ... the decals taken away (as they were)
    std::vector<std::pair<float, float>> dabs;   // the brush's places (in the water: the generators' first places)
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;   // the screen rectangle it went over
    float last_x = -1e9f, last_y = -1e9f;
    // Water taken away: the liquids' tiles at the start and the land given back where the original
    // ground is under them (start_land)
    std::set<std::pair<int, std::pair<int, int>>> liquid;   // (VID, square)
    LandBack land;
} g_gstroke;
std::set<rail::Cell> track_cells();   // the ground, above

bool ground_paintable(bool quiet) {
    if (ground_ready()) return true;
    uint8_t* ground = nullptr;
    for_each_object([&](uint8_t* o) {
        if (!ground && nvid_of(o) == VID_GROUND) ground = o;
    });
    const char* map = at<const char*>(world(), W_LEVEL_FILE);
    // a picture too big as a whole is not read at all (its copies would not fit in the 2 GB): the
    // ground tools stay off, the rest of the editor works (DEVELOPERS.md "How big a map can be")
    int pw = 0, ph = 0;
    if (map && ground_too_big(map, pw, ph)) {
        int lw, lh;
        map_area_limit(lw, lh);
        if (quiet) return false;
        MESSAGE("MsgGroundTooBig", "the ground of a map this big cannot be painted (at most %d x %d px as a whole)", lw, lh);
        return false;
    }
    std::string why;
    bool no_memory = false;
    if (!ground || !map ||
        !ground_prepare(map, at<float>(ground, O_X), at<float>(ground, O_Y), vid_of(ground), grid(), grid_width(), grid_height(), why,
                        no_memory)) {
        if (no_memory) {   // said also for the quiet calls: each one is an action of the player
            MESSAGE("MsgGroundNoMemory", "not enough memory to paint the ground of this map (%s): the ground tools are off, track and "
                                         "objects work and save", why.c_str());
            return false;
        }
        if (quiet) {
            patch::log("edit: the ground's picture cannot be read (%s) - no relief", why.empty() ? "no ground object" : why.c_str());
            return false;
        }
        MESSAGE("MsgGroundNot", "the ground's picture cannot be read (%s)", why.empty() ? "no ground object" : why.c_str());
        return false;
    }
    return true;
}

// ---- the gravel bed in the Track tool ----
//
// The Track tool's PAINT BED mode (the Paint tool's GRAVEL BED mode until 2026-11-30) lays the bed of the track
// under the rails the brush goes over (their line within the brush; the plain and ice rails and their destroyed -
// a swamp rail has its embankment): on
// a picture of the map's own the band of the kind is painted into it (ground_bed: centred on each
// rail's line, along its curve or ramp, joined to the rails beside it) and the decal beds of those
// rails go - the band is their bed now, so it is not there twice; on a campaign terrain (its lNN.vid
// not yet the map's own) the decal of the kind is laid under each instead, as the Track tool lays it
// (a decal of another kind replaced). The right button puts the original picture back in the band,
// or takes the decals away. UNDER THE WHOLE TRACK does the same for every rail of the map. A stroke
// or the button is one step of the history.

// the rails with a gravel bed: the plain and the ice ones and their destroyed (a swamp rail has its embankment)
bool plain_rail(uint8_t* o) {
    const int n = nvid_of(o);
    return !removed(o) && class_of(o) == B_RAIL && (n == 610 || n == 611 || n == 613 || n == 614);
}

// a rail as the bed sees it: at the height a plain rail of the same line has (an ice rail stands 8 lower)
BedRail bed_rail(uint8_t* o) {
    return {at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z) + static_cast<float>(rail_altitude(nvid_of(o)) - rail::ALTITUDE),
            at<int>(o, O_DIRECTION)};
}

int bed_kind_of(int nvid) {
    const int* b = std::find(std::begin(BEDS), std::end(BEDS), nvid);
    return b == std::end(BEDS) ? -1 : static_cast<int>(b - std::begin(BEDS));
}

const char* bed_kind_name(int k) {
    const BedKind& b = ground_bed_kinds()[(std::max)(0, (std::min)(BED_KINDS - 1, k))];
    return ui_text(b.key, b.english);
}

// The kind's name as the rows write it (MEADOW, ICE ...).
const char* bed_kind_label(int k) {
    static const UiText NAMES[BED_KINDS] = {{"OptBedMeadow", "MEADOW"}, {"OptBedIce", "ICE"}, {"OptBedVolcanic", "VOLCANIC"},
                                            {"OptBedDesert", "DESERT"}};
    return NAMES[(std::max)(0, (std::min)(BED_KINDS - 1, k))].get();
}

// One kind for the three ways of bedding the track: the Paint tool's KIND, the Track tool's B and the
// bed picked in the Decals strip (its brush is the swap of the kind, below).
void set_bed_kind(int k) {
    g_bed_kind = k;
    g_bed = BEDS[k];   // the bed of new track the same
    if (bed_kind_of(g_picked_nvid[0]) >= 0) g_picked_nvid[0] = BEDS[k];   // the strip's framed bed the same
    if (!g_decals.empty() && bed_kind_of(g_decals[g_decal % g_decals.size()]) >= 0) {
        const auto it = std::find(g_decals.begin(), g_decals.end(), BEDS[k]);
        if (it != g_decals.end()) g_decal = static_cast<int>(it - g_decals.begin());
    }
}

// The Decals strip's four beds are not dropped as loose decals: picked, they are the swap of the
// track's bed - a click or a drag gives the rails within the brush's circle the decal bed of the kind
// (lay_bed per rail, on any map; the painted band is the Paint tool's own business), Shift takes their
// beds away. Before (until 2026-11-06) a click dropped a loose bed at the cursor beside the rail's own,
// which stayed.
bool bed_brush() { return tool() == Tool::Decals && bed_kind_of(decal_nvid()) >= 0; }
float bed_brush_reach() { return (std::max)(8.0f * g_radius, 12.0f); }   // the Decals brush's circle

// The Track tool in its PAINT BED mode (a bed picked in the palette or the strip, the pipette on a bed).
void choose_entry(int i);
void enter_bed_painting() {
    if (tool() != Tool::Track)
        for (int i = 0; i < ENTRY_COUNT; ++i)
            if (ENTRIES[i].tool == Tool::Track) choose_entry(i);
    end_line();
    g_track_bed = true;
}

// A bed picked in the palette or the Decals strip: the Track tool's PAINT BED with the bed objects of its kind (before
// 2026-11-30 the Decals strip's own bed brush, the same swap); the All objects entry keeps no bed picked.
void bed_picked(int nvid) {
    g_picked_nvid[0] = 0;
    enter_bed_painting();
    g_paint_objects = true;
    set_bed_kind(bed_kind_of(nvid));
    MESSAGE("MsgBedPicked", "Track - PAINT BED: %s - drag along the rails: their beds, Shift: away",
            bed_kind_label(g_bed_kind));
}

// A rail's decal bed taken away (kept in the stroke for the history).
void take_bed(uint8_t* r) {
    uint8_t* b = bed_of(r);
    if (!b || bed_kind_of(nvid_of(b)) < 0) return;
    State s = state_of(b);
    g_gstroke.taken.push_back({b, s});
    s.present = false;
    apply(b, s);
}

// A rail's decal bed of the kind laid (one of another kind replaced).
void lay_bed(uint8_t* r) {
    if (uint8_t* b = bed_of(r)) {
        if (nvid_of(b) == BEDS[g_bed_kind] || bed_kind_of(nvid_of(b)) < 0) return;
        take_bed(r);
    }
    if (uint8_t* b = create(BEDS[g_bed_kind], at<float>(r, O_X), at<float>(r, O_Y), at<float>(r, O_Z) - bed_depth(r), at<int>(r, O_DIRECTION), 0))
        g_gstroke.made.push_back(b);
}

// The rails within `reach` of a screen point not yet in the stroke get their bed.
void bed_dab(float sx, float sy, float reach) {
    std::vector<BedRail> fresh, beside;
    for (uint8_t* o : g_gstroke.rails) {
        const float d = ground_bed_distance(bed_rail(o), sx, sy);
        if (g_gstroke.bedded.count(o) || d > reach) {
            if (d < reach + 100) beside.push_back(bed_rail(o));
            continue;
        }
        g_gstroke.bedded.insert(o);
        if (g_gstroke.decals) {
            if (g_gstroke.erase) take_bed(o);
            else lay_bed(o);
            continue;
        }
        fresh.push_back(bed_rail(o));
    }
    if (fresh.empty() || g_gstroke.decals) return;
    const size_t paint = fresh.size();
    fresh.insert(fresh.end(), beside.begin(), beside.end());
    ground_bed(fresh, paint, g_bed_kind, static_cast<float>(g_bed_width), g_paint_strength / static_cast<float>(MAX_STRENGTH),
               g_paint_hard, g_gstroke.erase);
}

// The Paint tool's GRAVEL BED paints the band into the picture (`decals` false; on a campaign terrain
// the picture becomes the map's own, as the Ground height tool makes it) and leaves the rails' decal
// beds alone; the Decals strip's beds lay the decals (true) and never touch the picture - the two are
// separate, as the missions have them (l10, l14, l16 painted their bed, the others laid decals).
void start_bed(bool erase, bool decals) {
    g_gstroke.gravel = true;
    g_gstroke.erase = erase;
    g_gstroke.decals = decals;
    for_each_object([&](uint8_t* o) {
        if (plain_rail(o)) g_gstroke.rails.push_back(o);
    });
}

// The Shift of the Decals strip's bed brush: the beds lying in the circle, a rail's or loose ones - an
// older build dropped loose beds from the strip, and a map saved then still has them.
void take_beds_near(float sx, float sy, float r) {
    for_each_object([&](uint8_t* o) {
        if (removed(o) || bed_kind_of(nvid_of(o)) < 0 ||
            std::hypot(at<float>(o, O_X) - sx, at<float>(o, O_Y) - at<float>(o, O_Z) - sy) > r)
            return;
        State s = state_of(o);
        g_gstroke.taken.push_back({o, s});
        s.present = false;
        apply(o, s);
    });
}

// The Decals strip's bed brush (bed_brush, above): the decal beds swapped under the rails within the
// circle of the Decals brush (lay_bed / take_bed); the picture is not read or painted.
void start_bed_brush(bool erase) {
    g_gstroke = GroundStroke();
    g_gstroke.active = true;
    g_gstroke.reach = bed_brush_reach();
    stroke_timing_begin();
    start_bed(erase, true);
}

// The level of the map's water of a VID (its tiles'), or -1.
int water_level_of(int nvid) {
    int level = -1;
    for_each_object([&](uint8_t* o) {
        if (level < 0 && !removed(o) && nvid_of(o) == nvid) level = static_cast<int>(std::lround(at<float>(o, O_Z)));
    });
    return level;
}

// The level the missions' drowning rule takes (WATER_Z, gametact.lgc: a unit below it takes damage every second, as
// in l11, l16, l17): the highest level of the map's water - its light, dark and swamp water, not the lava, whose
// robots die at once (lava_robots.cpp) -, or -1 when the map has none. editor_mission.cpp writes it.
}  // namespace

int map_water_z() {
    int z = -1;
    for (const WaterKind& k : WATER_KINDS)
        if (k.splash == 1) z = (std::max)(z, water_level_of(k.nvid));
    return z;
}

namespace {

bool under_water(float sx, float sy, int level, int margin);   // below

std::pair<int, int> tile_square(float sx, float sy, int level) {   // the tile over a screen point
    return {static_cast<int>(std::floor(sx / 128)), static_cast<int>(std::floor((sy + level) / 128))};
}

// The map's water by 128 px square, in one pass over the objects: each kind's level (its tiles' VID
// -> the level of the first tile, as water_level_of finds it; a kind not on the map is missing) and
// the kinds with a tile in each square.
struct WaterSquares {
    std::map<int, int> levels;
    std::map<std::pair<int, int>, std::vector<int>> kinds;
    int level(int nvid) const {
        const auto it = levels.find(nvid);
        return it == levels.end() ? -1 : it->second;
    }
};

WaterSquares water_squares() {
    WaterSquares m;
    for_each_object([&](uint8_t* o) {
        if (removed(o) || !is_water_tile(nvid_of(o))) return;
        const int n = nvid_of(o);
        m.levels.emplace(n, static_cast<int>(std::lround(at<float>(o, O_Z))));
        m.kinds[{static_cast<int>(std::floor(at<float>(o, O_X) / 128)), static_cast<int>(std::floor(at<float>(o, O_Y) / 128))}].push_back(n);
    });
    return m;
}

// The level of a stroke of the kind k begun at the mouse: the map's level of the kind; a kind new on
// the map begun in another kind's water takes that water's level - its tiles then cover all of the
// other's water in the squares it takes over; measured from the ground there (the other's bed) it
// came out below that bed, and around the brush the replaced squares showed their bed bare -,
// elsewhere it lies k.below under the ground there. start_ground_stroke and the tool's preview.
int water_stroke_level(const WaterKind& k, const WaterSquares& m) {
    if (m.level(k.nvid) >= 0) return m.level(k.nvid);
    float x, y, z;
    map_point(g_mouse, vid_by_number(VID_SEMAPHORE), x, y, z);
    const int cx = (std::max)(0, (std::min)(grid_width() - 1, static_cast<int>(x) / 8));
    const int cy = (std::max)(0, (std::min)(grid_height() - 1, static_cast<int>(y) / 8));
    float sx, sy;
    mouse_on_map(sx, sy);
    int over = -1;
    for (const WaterKind& other : WATER_KINDS) {
        const int l = other.nvid == k.nvid ? -1 : m.level(other.nvid);
        if (l > over && under_water(sx, sy, l, 0)) over = l;
    }
    return over >= 0 ? over : (std::max)(3, ground_cell(cx, cy) - k.below);
}

// The squares a dab of the Water tool at the screen point sx, sy (brush r) of a stroke at `level`
// lays its kind's tile in: those of the brush's box on the 128 grid at that level, on the map, without
// a tile of the kind (`tiles`); f(i, j, taken) for each, `taken` when the square has another kind's
// tile (`others`) - two kinds in one square would show each other (a tile shows wherever the picture
// is below its level), so the dab replaces that square's water. The one rule for both: ground_dab lays
// and replaces by it, the tool's preview outlines the taken squares by it.
template <typename F>
void water_dab_squares(float sx, float sy, float r, int level, const std::set<std::pair<int, int>>& tiles,
                       const std::set<std::pair<int, int>>& others, F f) {
    const auto a = tile_square(sx - r, sy - r, level), b = tile_square(sx + r, sy + r, level);
    for (int j = a.second; j <= b.second; ++j)
        for (int i = a.first; i <= b.first; ++i) {
            if (i < 0 || j < 0 || i * 128 >= grid_width() * 8 || j * 128 >= grid_height() * 8 || tiles.count({i, j})) continue;
            f(i, j, others.count({i, j}) > 0);
        }
}

// The squares of the map with a tile of the kind `nvid` (tiles) and with another kind's (others).
void split_water_squares(const WaterSquares& m, int nvid, std::set<std::pair<int, int>>& tiles, std::set<std::pair<int, int>>& others) {
    for (const auto& s : m.kinds)
        for (int n : s.second) (n == nvid ? tiles : others).insert(s.first);
}

// The highest liquid over a screen point of the map as the stroke began: the level of each kind whose
// tile covers the point (its 128 px square at the kind's level), -1 under none.
int liquid_over(float sx, float sy) {
    int top = -1;
    for (const auto& k : g_gstroke.levels)
        if (k.second > top && g_gstroke.liquid.count({k.first, tile_square(sx, sy, k.second)})) top = k.second;
    return top;
}

// The land the Water tool's right button or Shift gives back where the original ground is itself under a
// liquid - the picture and the GRID of a map loaded again hold the bed, a mission's lake its own bottom, and
// nothing else of what was there (the editor keeps the ground before its strokes only while the level is
// open): as high as the dry ground around the brush (the middle of its GRID cells' levels, the reach
// doubled until there are enough of them), 5 levels over the liquid at least (a sheet fewer levels under
// the ground shows through now and then, "Sheets of water and lava"), its colours from a 128 px window
// of that dry ground in the picture near the brush (ground_land_window), laid as a texture is.
void start_land(float sx, float sy) {
    const ULONGLONG began = GetTickCount64();
    LandBack& land = g_gstroke.land;
    land = LandBack();
    for (const auto& t : g_gstroke.liquid) land.top = (std::max)(land.top, g_gstroke.levels[t.first]);
    if (land.top < 0) return;
    land.water = liquid_over;
    int here = liquid_over(sx, sy);
    if (here < 0) here = land.top;
    int level = -1, count = 0;
    for (float reach = g_paint_radius + 64.0f; reach <= 2048 && level < 0; reach *= 2) {
        std::vector<short> dry;
        const int cx0 = (std::max)(0, static_cast<int>((sx - reach) / 8)), cx1 = (std::min)(grid_width() - 1, static_cast<int>((sx + reach) / 8));
        const int cy0 = (std::max)(0, static_cast<int>((sy - reach) / 8)), cy1 = (std::min)(grid_height() - 1, static_cast<int>((sy + reach + 400) / 8));
        for (int cy = cy0; cy <= cy1; ++cy)
            for (int cx = cx0; cx <= cx1; ++cx) {
                const short z = ground_cell(cx, cy);
                const float x = cx * 8 + 4.0f, y = cy * 8 + 4.0f - z;
                if (std::hypot(x - sx, y - sy) > reach) continue;
                const int l = liquid_over(x, y);
                if (l < 0 || z >= l) dry.push_back(z);
            }
        if (dry.size() >= 32) {
            std::nth_element(dry.begin(), dry.begin() + dry.size() / 2, dry.end());
            level = dry[dry.size() / 2];
            count = static_cast<int>(dry.size());
        }
    }
    if (level < 0) level = here + 20;
    land.level = (std::max)(level, here + 5);
    const bool window = ground_land_window(sx, sy, 768, land.level, 3, liquid_over, land.wx, land.wy) ||
                        ground_land_window(sx, sy, 768, land.level, -1, liquid_over, land.wx, land.wy);
    if (!window) land.wx = land.wy = -1;
    patch::log("water away: where the original ground is under a liquid (at %d here) the land comes back at %d (the middle of %d dry "
               "cells around), its colours %s%d, %d (%u ms)",
               here, land.level, count, window ? "from the picture's window at " : "kept - no dry window near - ", land.wx, land.wy,
               static_cast<unsigned>(GetTickCount64() - began));
}

void start_ground_stroke(bool water, bool erase = false) {
    if (!water && bed_painting() && g_paint_objects) {   // LAYS: OBJECTS - the bed objects swapped, the picture untouched
        g_gstroke = GroundStroke();
        g_gstroke.active = true;
        stroke_timing_begin();
        g_gstroke.erase = erase || shift_down();
        start_bed(g_gstroke.erase, true);
        return;
    }
    if (!ground_paintable(false)) return;
    g_gstroke = GroundStroke();
    g_gstroke.active = true;
    stroke_timing_begin();
    g_gstroke.water = water;
    g_gstroke.erase = erase || shift_down();
    if (!water && bed_painting()) start_bed(g_gstroke.erase, false);
    if (water) {
        g_gstroke.kind = g_water_kind;
        const WaterKind& k = WATER_KINDS[g_water_kind];
        const WaterSquares m = water_squares();
        g_gstroke.level = water_stroke_level(k, m);
        g_gstroke.bed = (std::max)(0, g_gstroke.level - WATER_BED);
        // a water of another kind lower than this one would show through where its tiles reach:
        // the bed stays above its level (a tile is drawn wherever the picture is below its level)
        for (const WaterKind& other : WATER_KINDS) {
            const int l = other.nvid == k.nvid ? -1 : m.level(other.nvid);
            if (l >= 0 && l < g_gstroke.level) g_gstroke.bed = (std::max)(g_gstroke.bed, (std::min)(l + 2, g_gstroke.level - 2));
        }
        split_water_squares(m, k.nvid, g_gstroke.tiles, g_gstroke.others);
        for (const WaterKind& other : WATER_KINDS) g_gstroke.levels[other.nvid] = other.nvid == k.nvid ? g_gstroke.level : m.level(other.nvid);
        for (const auto& s : m.kinds)
            for (int n : s.second) g_gstroke.liquid.insert({n, s.first});
    }
    ground_stroke_begin();
    if (water && g_gstroke.erase) {
        float sx, sy;
        mouse_on_map(sx, sy);
        start_land(sx, sy);
    }
}

// The water of a 128 px square: the tiles of the kinds `kinds` picks and the generators standing over
// them (a kind's effect VIDs a level above its water; light and dark water share theirs, so the level
// tells whose).
template <typename Kinds> std::vector<uint8_t*> water_in_square(int i, int j, Kinds kinds) {
    std::vector<uint8_t*> out;
    for_each_object([&](uint8_t* o) {
        if (removed(o)) return;
        const int n = nvid_of(o);
        if (static_cast<int>(std::floor(at<float>(o, O_X) / 128)) != i || static_cast<int>(std::floor(at<float>(o, O_Y) / 128)) != j) return;
        bool goes = false;
        for (const WaterKind& w : WATER_KINDS) {
            if (!kinds(w)) continue;
            const int l = g_gstroke.levels.count(w.nvid) ? g_gstroke.levels[w.nvid] : -1;
            if (n == w.nvid || (l >= 0 && (n == w.effect || (w.second && n == w.second)) && std::fabs(at<float>(o, O_Z) - l - 1) < 3))
                goes = true;
        }
        if (goes) out.push_back(o);
    });
    return out;
}

// The water of every kind but `keep` in a square taken away (kept in the stroke for the history):
// painting one water over another replaces it this way.
void take_water_in_square(int i, int j, const WaterKind* keep) {
    for (uint8_t* o : water_in_square(i, j, [&](const WaterKind& w) { return !keep || w.nvid != keep->nvid; })) {
        State s = state_of(o);
        g_gstroke.taken.push_back({o, s});
        s.present = false;
        apply(o, s);
    }
}

void ground_dab(float sx, float sy, bool first);

// A step of the stroke: dabs along the way from the last one, a third of the brush apart, so a fast
// drag paints a line and not a row of circles.
void ground_step(bool first) {
    if (!g_gstroke.active) return;
    float sx, sy;
    mouse_on_map(sx, sy);
    const float spacing = (g_gstroke.reach > 0 ? g_gstroke.reach : g_paint_radius) * 0.3f;
    if (first || g_gstroke.gap) {   // back from over the bar: from here on, nothing painted under it
        ground_dab(sx, sy, first);
        g_gstroke.gap = false;
        return;
    }
    const float d = std::hypot(sx - g_gstroke.last_x, sy - g_gstroke.last_y);
    if (d < spacing) return;
    const float x0 = g_gstroke.last_x, y0 = g_gstroke.last_y;
    const int n = static_cast<int>(d / spacing);
    for (int i = 1; i <= n; ++i) ground_dab(x0 + (sx - x0) * i / n, y0 + (sy - y0) * i / n, false);
}

void ground_dab(float sx, float sy, bool first) {
    const float r = g_gstroke.reach > 0 ? g_gstroke.reach : static_cast<float>(g_paint_radius);
    g_gstroke.last_x = sx;
    g_gstroke.last_y = sy;
    g_gstroke.dabs.push_back({sx, sy});
    g_gstroke.x0 = (std::min)(g_gstroke.x0, sx - r);
    g_gstroke.y0 = (std::min)(g_gstroke.y0, sy - r);
    g_gstroke.x1 = (std::max)(g_gstroke.x1, sx + r);
    g_gstroke.y1 = (std::max)(g_gstroke.y1, sy + r);
    if (g_gstroke.gravel) {
        bed_dab(sx, sy, r);
        if (g_gstroke.erase && g_gstroke.decals) take_beds_near(sx, sy, r);   // loose beds too
        return;
    }
    if (!g_gstroke.water) {
        ground_paint(sx, sy, r, g_texture, g_gstroke.erase, g_paint_strength / static_cast<float>(MAX_STRENGTH), g_paint_hard, grid(),
                     grid_width(), grid_height());
        return;
    }
    const WaterKind& k = WATER_KINDS[g_gstroke.kind];
    ground_lower(sx, sy, r, g_gstroke.bed, g_gstroke.erase ? -1 : k.bed_texture, g_gstroke.erase, g_gstroke.erase ? &g_gstroke.land : nullptr);
    // the GRID cells whose ground shows in the brush (their screen place: y - z)
    static std::set<rail::Cell> track;
    if (first) track = track_cells();
    const int cx0 = (std::max)(0, static_cast<int>((sx - r) / 8)), cx1 = (std::min)(grid_width() - 1, static_cast<int>((sx + r) / 8));
    const int cy0 = (std::max)(0, static_cast<int>((sy - r) / 8)), cy1 = (std::min)(grid_height() - 1, static_cast<int>((sy + r + 240) / 8));
    for (int cy = cy0; cy <= cy1; ++cy)
        for (int cx = cx0; cx <= cx1; ++cx) {
            const rail::Cell c{cx, cy};
            if (track.count(c)) continue;
            const short now = ground_cell(cx, cy);
            const short original = g_grid_original.count(c) ? g_grid_original[c] : now;
            // the original under a liquid: the land comes back (start_land), on the cells whose ground
            // shows in the brush once raised - the picture's pixels there are given the land's height
            bool land = false;
            if (g_gstroke.erase && g_gstroke.land.top >= 0 && original < g_gstroke.land.top) {
                const int over = liquid_over(cx * 8 + 4.0f, cy * 8 + 4.0f - original);
                land = over >= 0 && original < over;
            }
            const float d = std::hypot(cx * 8 + 4 - sx, cy * 8 + 4 - (land ? g_gstroke.land.level : original) - sy) / r;
            if (d >= 1) continue;
            short want = now;
            if (land) want = static_cast<short>((std::max)(static_cast<int>(now), g_gstroke.land.level));
            else if (g_gstroke.erase) want = original;
            else want = static_cast<short>((std::min)(static_cast<int>(now), d < 0.55f ? g_gstroke.bed : rail::ramp(original, g_gstroke.bed)));
            if (want == now) continue;
            g_grid_original.emplace(c, now);
            if (land) {
                g_grid_original[c] = want;   // the land given back is the ground the next water slopes from
                ground_shade_follow(cx, cy, want);   // and its picture is flat ground there, lit as such
            }
            g_gstroke.grid_before.emplace(c, now);
            set_ground_cell(cx, cy, want);
        }
    // the right button or Shift: the tiles of the squares left dry go when the stroke ends
    if (g_gstroke.erase) return;
    // the tiles of the kind over the brush, where missing; a square with another kind's tile loses it
    // (water_dab_squares), so painting one water over another replaces it
    water_dab_squares(sx, sy, r, g_gstroke.level, g_gstroke.tiles, g_gstroke.others, [&](int i, int j, bool taken) {
        if (taken) {
            take_water_in_square(i, j, &k);
            g_gstroke.others.erase({i, j});
        }
        if (uint8_t* t = create(k.nvid, 64.0f + 128 * i, 64.0f + 128 * j, static_cast<float>(g_gstroke.level), 0, 0)) {
            g_gstroke.made.push_back(t);
            g_gstroke.tiles.insert({i, j});
        }
    });
}

// Water at a screen point: the picture lower than the level there.
bool under_water(float sx, float sy, int level, int margin = 0) { return ground_level_at(sx, sy) < level - margin; }

// A tile's square still has water somewhere.
bool square_wet(int i, int j, int level) {
    for (int y = 0; y < 128; y += 8)
        for (int x = 0; x < 128; x += 8)
            if (under_water(i * 128.0f + x, j * 128.0f - level + y, level)) return true;
    return false;
}

void end_ground_stroke() {
    if (!g_gstroke.active) return;
    g_gstroke.active = false;
    const std::shared_ptr<PaintPatch> paint = ground_stroke_end();
    stroke_timing_end(g_gstroke.water ? "water" : g_gstroke.gravel ? "bed" : "paint", static_cast<int>(g_gstroke.dabs.size()));
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    for (uint8_t* o : g_gstroke.made) {   // the tiles made: there was none
        objects.push_back(o);
        State none = state_of(o);
        none.present = false;
        before.push_back(none);
    }
    for (const auto& t : g_gstroke.taken) {   // the beds taken away: they were there
        objects.push_back(t.first);
        before.push_back(t.second);
    }
    unsigned effects = 0, gone = g_gstroke.water ? static_cast<unsigned>(g_gstroke.taken.size()) : 0;   // the tiles and generators the dabs took
    if (g_gstroke.water) {
        const WaterKind& k = WATER_KINDS[g_gstroke.kind];
        const int level = g_gstroke.level;
        auto add = [&](uint8_t* o) {
            if (!o) return;
            objects.push_back(o);
            State none = state_of(o);
            none.present = false;
            before.push_back(none);
        };
        auto take = [&](uint8_t* o) {
            objects.push_back(o);
            before.push_back(state_of(o));
            State s = before.back();
            s.present = false;
            apply(o, s);
            ++gone;
        };
        if (!g_gstroke.erase) {
            // its generators over the water, as far apart as the missions have them
            for (const auto& e : {std::make_pair(k.effect, k.effect_spacing), std::make_pair(k.second, k.second_spacing)}) {
                if (!e.first) continue;
                const float s = static_cast<float>(e.second);
                // the places to try: the brush's own (in the water whatever its width), then a grid
                std::vector<std::pair<float, float>> places = g_gstroke.dabs;
                for (float y = g_gstroke.y0 + s / 2; y < g_gstroke.y1; y += s)
                    for (float x = g_gstroke.x0 + s / 2; x < g_gstroke.x1; x += s)
                        places.push_back({x + (random_below(1001) - 500) / 1000.0f * s * 0.6f, y + (random_below(1001) - 500) / 1000.0f * s * 0.6f});
                for (const auto& place : places) {
                    const float px = place.first, py = place.second;
                    if (!under_water(px, py, level, 3)) continue;
                    bool close_by = false;
                    for_each_object([&](uint8_t* o) {
                        if (!close_by && !removed(o) && nvid_of(o) == e.first &&
                            std::hypot(at<float>(o, O_X) - px, at<float>(o, O_Y) - at<float>(o, O_Z) - py) < s * 0.8f)
                            close_by = true;
                    });
                    if (close_by) continue;
                    if (uint8_t* o = create(e.first, px, py + level + 1, static_cast<float>(level + 1), 0, 0)) {
                        add(o);
                        ++effects;
                    }
                }
            }
            // one region of the kind over the painted water: explosions there splash
            uint8_t* region = nullptr;
            for_each_object([&](uint8_t* o) {
                if (!region && !removed(o) && is_region(o) && nvid_of(o) == VID_REGION && region_splash(o) == k.splash &&
                    std::fabs(at<float>(o, O_Z) - level) < 2)
                    region = o;
            });
            float l = g_gstroke.x0, t = g_gstroke.y0, r = g_gstroke.x1, b = g_gstroke.y1;
            if (region) {
                objects.push_back(region);
                before.push_back(state_of(region));
                const float rx = at<float>(region, O_X), ry = at<float>(region, O_Y) - at<float>(region, O_Z);
                const float hw = at<float>(region, RG_WIDTH) / 2, hh = at<float>(region, RG_HEIGHT) / 2;
                l = (std::min)(l, rx - hw);
                t = (std::min)(t, ry - hh);
                r = (std::max)(r, rx + hw);
                b = (std::max)(b, ry + hh);
                reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(region, nullptr, (l + r) / 2, (t + b) / 2 + level, static_cast<float>(level));
            } else if ((region = create(VID_REGION, (l + r) / 2, (t + b) / 2 + level, static_cast<float>(level), 0, 0)) != nullptr) {
                add(region);
                set_region_splash(region, k.splash);
            }
            if (region) {
                at<float>(region, RG_WIDTH) = r - l;
                at<float>(region, RG_HEIGHT) = b - t;
            }
        } else {
            // the right button or Shift takes the water of every kind: a square the stroke went over loses
            // a kind's tiles (and its generators there) when no water of the kind is left in it - the
            // ground is restored inside the brush's circle only, so a square the circle crossed keeps its
            // tile while the bed beside the circle is still below the level (v0.2.9 took the tiles of every
            // square the brush's box touched, and their lake bed showed as a bare 128 px square, issue #9)
            std::set<std::pair<int, std::pair<int, int>>> wet;   // a kind's tiles by square: (VID, square)
            for_each_object([&](uint8_t* o) {
                if (!removed(o) && is_water_tile(nvid_of(o)))
                    wet.insert({nvid_of(o), {static_cast<int>(std::floor(at<float>(o, O_X) / 128)), static_cast<int>(std::floor(at<float>(o, O_Y) / 128))}});
            });
            for (const WaterKind& w : WATER_KINDS) {
                const int l = g_gstroke.levels.count(w.nvid) ? g_gstroke.levels[w.nvid] : -1;
                if (l < 0) continue;
                const auto a = tile_square(g_gstroke.x0, g_gstroke.y0, l), b = tile_square(g_gstroke.x1, g_gstroke.y1, l);
                for (int j = (std::max)(0, a.second); j <= b.second && j * 128 < grid_height() * 8; ++j)
                    for (int i = (std::max)(0, a.first); i <= b.first && i * 128 < grid_width() * 8; ++i) {
                        if (!wet.count({w.nvid, {i, j}}) || square_wet(i, j, l)) continue;
                        for (uint8_t* o : water_in_square(i, j, [&](const WaterKind& v) { return v.nvid == w.nvid; }))
                            if (!removed(o)) take(o);
                    }
            }
            // the generators no longer over their water go
            std::vector<uint8_t*> dry;
            for_each_object([&](uint8_t* o) {
                if (removed(o)) return;
                const int n = nvid_of(o);
                const float sx = at<float>(o, O_X), sy = at<float>(o, O_Y) - at<float>(o, O_Z);
                if (sx < g_gstroke.x0 - 128 || sx > g_gstroke.x1 + 128 || sy < g_gstroke.y0 - 128 || sy > g_gstroke.y1 + 128) return;
                for (const WaterKind& w : WATER_KINDS) {
                    const int l = g_gstroke.levels.count(w.nvid) ? g_gstroke.levels[w.nvid] : -1;
                    if (l >= 0 && (n == w.effect || (w.second && n == w.second)) && std::fabs(at<float>(o, O_Z) - l - 1) < 3 && !under_water(sx, sy, l)) {
                        dry.push_back(o);
                        return;
                    }
                }
            });
            for (uint8_t* o : dry) take(o);
        }
        // a kind with no tile left on the map loses its splash region (the one the tool made at its level)
        for (const WaterKind& w : WATER_KINDS) {
            const int l = g_gstroke.levels.count(w.nvid) ? g_gstroke.levels[w.nvid] : -1;
            if (l < 0) continue;
            bool left = false;
            for_each_object([&](uint8_t* o) {
                if (!left && !removed(o) && nvid_of(o) == w.nvid) left = true;
            });
            if (left) continue;
            std::vector<uint8_t*> regions;
            for_each_object([&](uint8_t* o) {
                if (!removed(o) && is_region(o) && (nvid_of(o) == VID_REGION || nvid_of(o) == VID_REGION_RAIN) && region_splash(o) == w.splash &&
                    std::fabs(at<float>(o, O_Z) - l) < 2)
                    regions.push_back(o);
            });
            for (uint8_t* o : regions) take(o);
        }
    }
    if (!paint && objects.empty() && g_gstroke.grid_before.empty()) return;
    commit(g_gstroke.water ? (g_gstroke.erase ? UiText{"OpWaterAway", "water away"} : UiText{"OpWater", "water"})
           : g_gstroke.gravel ? UiText{"OpBed", "gravel bed"}
                           : UiText{"OpPaint", "paint"},
           objects, before);
    Operation& op = g_undo.back();
    op.paint = paint;
    for (const auto& c : g_gstroke.grid_before)
        op.grid.push_back({c.first.first, c.first.second, c.second, ground_cell(c.first.first, c.first.second)});
    if (ground_stroke_lost()) {   // no memory for the picture's half of the step: none of it is kept
        g_undo.pop_back();
        patch::log("edit: the step is not kept - no memory for its picture");
    }
    if (g_gstroke.water)
        MESSAGE("MsgWater", "%s: level %d, %u tiles, %u effects, %u cells of ground, %u taken away", ui_text(WATER_KINDS[g_gstroke.kind].key, WATER_KINDS[g_gstroke.kind].english),
                g_gstroke.level, static_cast<unsigned>(g_gstroke.made.size()), effects, static_cast<unsigned>(g_gstroke.grid_before.size()), gone);
    else if (g_gstroke.gravel)
        MESSAGE("MsgBedLaid", "gravel bed (%s): %u rails, %s, %u decals laid, %u taken away",
                g_gstroke.erase ? ui_text("WordOriginal", "the original") : bed_kind_name(g_bed_kind),
                static_cast<unsigned>(g_gstroke.bedded.size()),
                g_gstroke.decals ? ui_text("WordBedDecals", "decals under the rails") : ui_text("WordBedPainted", "painted into the picture"),
                static_cast<unsigned>(g_gstroke.made.size()), static_cast<unsigned>(g_gstroke.taken.size()));
    else
        MESSAGE("MsgPainted", "ground painted: %s, %dx%d px", g_gstroke.erase ? ui_text("WordOriginal", "the original") : ground_texture_name(g_texture),
                paint ? paint->w : 0, paint ? paint->h : 0);
}

// The pipette of the GRAVEL BED mode: the kind of the band painted at the point (in this session, or
// recognized by its colour near a rail), else of the decal bed of the nearest rail.
void bed_pipette(float x, float y, int texture) {
    int kind = texture >= BED_TEXTURE && texture < BED_TEXTURE + BED_KINDS ? texture - BED_TEXTURE : -1;
    bool decal = false;
    if (kind < 0) {
        uint8_t* nearest = nullptr;
        float best = 40;
        for_each_object([&](uint8_t* o) {
            if (!plain_rail(o)) return;
            const float d = ground_bed_distance(bed_rail(o), x, y);
            if (d < best) {
                best = d;
                nearest = o;
            }
        });
        if (nearest) {
            if (uint8_t* b = bed_of(nearest)) {
                kind = bed_kind_of(nvid_of(b));
                decal = kind >= 0;
            }
            if (kind < 0 && best <= g_bed_width / 2.0f + 4 && ground_ready()) kind = ground_bed_at(x, y);
        }
    }
    if (kind < 0) {
        message_by([] { return std::string(ui_text("MsgBedNoneHere", "no gravel bed here")); });
        return;
    }
    enter_bed_painting();
    set_bed_kind(kind);
    MESSAGE("MsgBedTaken", "gravel bed: %s (taken from %s)", bed_kind_name(kind),
            decal ? ui_text("WordBedDecal", "the decal") : ui_text("WordBedPicture", "the picture"));
}

// A screen point of the map within the band of a plain rail (the width of the GRAVEL BED mode).
bool on_bed_band(float x, float y) {
    bool on = false;
    for_each_object([&](uint8_t* o) {
        if (!on && plain_rail(o) && ground_bed_distance(bed_rail(o), x, y) <= g_bed_width / 2.0f) on = true;
    });
    return on;
}

// UNDER THE WHOLE TRACK: the bed under every plain rail of the map, one step of the history.
void bed_whole_track() {
    if (g_paint_objects) {   // the bed object of the kind under every plain rail
        g_gstroke = GroundStroke();
        g_gstroke.active = true;
        stroke_timing_begin();
        start_bed(false, true);
        for (uint8_t* o : g_gstroke.rails) {
            g_gstroke.bedded.insert(o);
            lay_bed(o);
        }
        end_ground_stroke();
        return;
    }
    if (!ground_paintable(false)) return;
    g_gstroke = GroundStroke();
    g_gstroke.active = true;
    stroke_timing_begin();
    start_bed(false, false);
    ground_stroke_begin();
    std::vector<BedRail> all;
    for (uint8_t* o : g_gstroke.rails) {
        g_gstroke.bedded.insert(o);
        all.push_back(bed_rail(o));
    }
    if (!all.empty())
        ground_bed(all, all.size(), g_bed_kind, static_cast<float>(g_bed_width), g_paint_strength / static_cast<float>(MAX_STRENGTH),
                   g_paint_hard, false);
    end_ground_stroke();
}

const char* ground_texture_name(int i) {
    if (i >= BED_TEXTURE && i < BED_TEXTURE + BED_KINDS) {
        static std::string bed;
        bed = ui_printf(ui_format("TexBed", "gravel bed: %s"), bed_kind_name(i - BED_TEXTURE));
        return bed.c_str();
    }
    const std::vector<GroundTexture>& t = ground_textures();
    if (i < 0 || i >= static_cast<int>(t.size())) return "?";
    if (t[i].own) return t[i].english.c_str();   // the player's picture: its file's name
    return ui_text(t[i].key.c_str(), t[i].english.c_str());
}

// ---- regions: the tool and the panel ----

POINT g_region_start = {-1, -1};   // the Region tool's drag (screen coordinates of the map)
bool g_region_drag = false;
// The Region tool's MAKES (its row): 0 a region as before, 1 ... a sheet of WATER_KINDS[k - 1] (sheets, below).
int g_region_kind = 0;

void lay_sheet(float l, float t, float r, float b, bool away);   // below

void finish_region(float sx, float sy) {
    g_region_drag = false;
    const float l = (std::min)(sx, static_cast<float>(g_region_start.x)), r = (std::max)(sx, static_cast<float>(g_region_start.x));
    const float t = (std::min)(sy, static_cast<float>(g_region_start.y)), b = (std::max)(sy, static_cast<float>(g_region_start.y));
    if (g_region_kind > 0) {   // a sheet of water or lava over the rectangle (the missions' way)
        lay_sheet(l, t, r, b, shift_down());
        return;
    }
    if (r - l < 16 || b - t < 16) {
        MESSAGE("MsgRegionSmall", "a region: drag its rectangle (16 px at least)");
        return;
    }
    // its height: the ground's level under its middle
    const int cx = (std::max)(0, (std::min)(grid_width() - 1, static_cast<int>((l + r) / 16)));
    const int level = ground_cell(cx, (std::max)(0, (std::min)(grid_height() - 1, static_cast<int>((t + b) / 16))));
    uint8_t* o = create(VID_REGION, (l + r) / 2, (t + b) / 2 + level, static_cast<float>(level), 0, 0);
    if (!o) return;
    at<float>(o, RG_WIDTH) = r - l;
    at<float>(o, RG_HEIGHT) = b - t;
    State none = state_of(o);
    none.present = false;
    commit({"OpRegion", "region"}, {o}, {none});
    g_selection = {o};
    open_context(o);
    MESSAGE("MsgRegion", "region %.0f x %.0f at %.0f,%.0f, level %d", r - l, b - t, at<float>(o, O_X), at<float>(o, O_Y), level);
}

// ---- sheets of water and lava (the Region tool's MAKES) ----
//
// The missions' water and lava are not regions: they are sheets of the kind's 128 px tiles (199 dark
// water, 204 light, 205 and 229 swamp, 293 lava - SPRITE objects on the 128 grid, at 64 + 128 i, 64 + 128
// j, all at one level) drawn with the depth test, so the water shows wherever the ground's picture is
// lower than the level - l13's 432 lava tiles at 5 cover the whole map, l15's 430 light-water tiles at
// 21, l06's 208 swamp tiles at 17, l12's 44 lava tiles only round its pits -, and with them one small
// region flagged THE WHOLE MAP 1-7 levels above the sheet with the kind's splash pairs (308 / 309 ->
// 338 on water, 528 on lava): a 752 (rain circles) over light water and swamp (l06, l09, l15), a 751
// over lava and dark water (l12, l13, l11, l17); l13 has the lava's glow fog over the whole view too
// (7-20 over lava at 5), which is not laid here: it tints all ground below its low level, and l13's
// ground stands above it - over a sheet laid on flat ground it turned the whole view orange (the
// region's panel has it: FOG: GLOW). A sheet is raised and lowered whole: l15's flood moves its tiles and its 752
// with ChangeZUnit(204, z) and ChangeZUnit(752, z + 1) over 80 s. The Region tool lays such sheets:
// MAKES: a kind, then a drag lays the kind's tiles over the squares of the rectangle (not where a tile
// of another kind is: a tile shows wherever the picture is below its level, so two kinds in one
// square would show each other), at the map's level of that kind, else WATER_SHEET above the highest
// ground in the rectangle (a flat sheet over the ground, as the palette's light water region) - and the
// splash region of the kind where the map has none; THE WHOLE MAP lays it over every square (a new
// kind 5 below the map's lowest ground: it shows where the ground is lowered under it); LEVEL - and +
// move the kind's tiles and its region a level, as the flood does (one step of the history each);
// Shift+drag takes the kind's tiles in the rectangle away (and its region with the last of them). Unlike
// the Water and lava tool it lowers no ground and paints no bed: a lake is the sheet over ground lowered
// with the Ground height tool, or the sheet raised over the ground.
void merge_steps(unsigned n, const UiText& what);   // the Delete tool's sweep, below

const WaterKind* sheet_kind() { return g_region_kind > 0 && g_region_kind <= WATER_KIND_COUNT ? &WATER_KINDS[g_region_kind - 1] : nullptr; }
int sheet_region_vid(const WaterKind& k) { return k.nvid == 204 || k.nvid == 205 || k.nvid == 229 ? VID_REGION_RAIN : VID_REGION; }

// The kind's splash region (its VID, its pairs, over the whole map), or nullptr.
uint8_t* sheet_region(const WaterKind& k) {
    uint8_t* found = nullptr;
    for_each_object([&](uint8_t* o) {
        if (!found && !removed(o) && is_region(o) && nvid_of(o) == sheet_region_vid(k) && region_splash(o) == k.splash &&
            (at<uint32_t>(o, RG_FLAGS) & 8u))
            found = o;
    });
    return found;
}

std::vector<uint8_t*> sheet_tiles(int nvid) {
    std::vector<uint8_t*> out;
    for_each_object([&](uint8_t* o) {
        if (!removed(o) && nvid_of(o) == nvid) out.push_back(o);
    });
    return out;
}

void lay_sheet(float l, float t, float r, float b, bool away) {
    const WaterKind* k = sheet_kind();
    if (!k || !grid()) return;
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    int level = water_level_of(k->nvid);
    const bool fresh = level < 0;
    if (fresh && away) return;
    if (fresh) {   // a flat sheet over the highest ground under the rectangle
        int high = 0;
        const int x0 = (std::max)(0, static_cast<int>(l / 8)), x1 = (std::min)(grid_width() - 1, static_cast<int>(r / 8));
        const int y0 = (std::max)(0, static_cast<int>(t / 8)), y1 = (std::min)(grid_height() - 1, static_cast<int>((b + 400) / 8));
        for (int cy = y0; cy <= y1; ++cy)
            for (int cx = x0; cx <= x1; ++cx) {
                const int g = ground_cell(cx, cy);
                if (cy * 8 + 4 - g >= t && cy * 8 + 4 - g <= b) high = (std::max)(high, g);
            }
        level = high + WATER_SHEET;
    }
    const auto a = tile_square(l, t, level), z = tile_square(r, b, level);
    std::set<std::pair<int, int>> mine, others;
    std::map<std::pair<int, int>, uint8_t*> mine_at;
    for_each_object([&](uint8_t* o) {
        if (removed(o) || !is_water_tile(nvid_of(o))) return;
        const std::pair<int, int> q{static_cast<int>(std::floor(at<float>(o, O_X) / 128)), static_cast<int>(std::floor(at<float>(o, O_Y) / 128))};
        if (nvid_of(o) == k->nvid) mine_at[q] = o;
        (nvid_of(o) == k->nvid ? mine : others).insert(q);
    });
    const int qw = (grid_width() * 8 + 127) / 128, qh = (grid_height() * 8 + 127) / 128;
    unsigned made = 0, gone = 0;
    for (int j = (std::max)(0, a.second); j <= (std::min)(qh - 1, z.second); ++j)
        for (int i = (std::max)(0, a.first); i <= (std::min)(qw - 1, z.first); ++i) {
            if (away) {
                const auto it = mine_at.find({i, j});
                if (it == mine_at.end()) continue;
                objects.push_back(it->second);
                before.push_back(state_of(it->second));
                State st = before.back();
                st.present = false;
                apply(it->second, st);
                ++gone;
                continue;
            }
            if (mine.count({i, j}) || others.count({i, j})) continue;
            if (uint8_t* o = create(k->nvid, 64.0f + 128 * i, 64.0f + 128 * j, static_cast<float>(level), 0, 0)) {
                objects.push_back(o);
                State none = state_of(o);
                none.present = false;
                before.push_back(none);
                ++made;
            }
        }
    uint8_t* region = sheet_region(*k);
    if (!away && made && !region) {   // the kind's splash region, as the missions have it
        const float cx = (l + r) / 2, cy = (t + b) / 2;
        if ((region = create(sheet_region_vid(*k), cx, cy + level + 1, static_cast<float>(level + 1), 0, 0)) != nullptr) {
            at<float>(region, RG_WIDTH) = 32;
            at<float>(region, RG_HEIGHT) = 32;
            at<uint32_t>(region, RG_FLAGS) |= 8u;
            set_region_splash(region, k->splash);
            objects.push_back(region);
            State none = state_of(region);
            none.present = false;
            before.push_back(none);
        }
    }
    if (away && region && sheet_tiles(k->nvid).empty()) {   // the last tiles gone: the region with them
        objects.push_back(region);
        before.push_back(state_of(region));
        State st = before.back();
        st.present = false;
        apply(region, st);
    }
    if (objects.empty()) {
        MESSAGE("MsgSheetNothing", "%s: nothing to %s in the rectangle", ui_text(k->key, k->english), away ? ui_text("WordTakeAway", "take away") : ui_text("WordLay", "lay"));
        return;
    }
    commit(away ? UiText{"OpSheetAway", "water away"} : UiText{"OpSheet", "sheet of water"}, objects, before);
    if (away)
        MESSAGE("MsgSheetAway", "%s: %u tiles taken away", ui_text(k->key, k->english), gone);
    else
        MESSAGE("MsgSheet", "%s: %u tiles at level %d%s - it shows where the ground is lower than %d (LEVEL - + in the row)",
                ui_text(k->key, k->english), made, level, fresh ? ui_text("MsgSheetNew", ", a new sheet over the ground") : "", level);
}

// THE WHOLE MAP: the sheet over every square of the map.
void sheet_whole_map() {
    const WaterKind* k = sheet_kind();
    if (!k || !grid()) return;
    const size_t steps = g_undo.size();
    if (water_level_of(k->nvid) < 0) {   // a new one 5 below the lowest ground: it shows where the ground is lowered
        int low = 1 << 20;
        for (int cy = 0; cy < grid_height(); ++cy)
            for (int cx = 0; cx < grid_width(); ++cx) low = (std::min)(low, static_cast<int>(ground_cell(cx, cy)));
        // 5 below: within ~4 levels under the ground the held editor shows the tiles now and then (their
        // picture's own depth against the ground's; in a run they stay hidden - a sheet 2 under the ground
        // flickered in the editor and not in Run the level)
        const int level = (std::max)(0, low - 5);
        if (uint8_t* first = create(k->nvid, 64, 64, static_cast<float>(level), 0, 0)) {   // the level for lay_sheet
            State none = state_of(first);
            none.present = false;
            commit({"OpSheet", "sheet of water"}, {first}, {none});
        }
    }
    const int level = water_level_of(k->nvid);
    lay_sheet(0, -static_cast<float>(level), grid_width() * 8.0f - 1, grid_height() * 8.0f - level - 1, false);
    if (g_undo.size() == steps + 2) merge_steps(2, {"OpSheet", "sheet of water"});   // the first tile and the rest: one step
}

// LEVEL - / +: the kind's sheet a level higher or lower, as l15's flood moves it (ChangeZUnit). Its tiles
// are laid again at the new level rather than moved: a tile moved with Object_MoveTo on the held level
// was drawn at its old level now and then for some seconds (the whole sheet showing over the ground
// after it was lowered under it), which tiles made at their level never were. Its region is moved.
void sheet_level(int by) {
    const WaterKind* k = sheet_kind();
    if (!k) return;
    const std::vector<uint8_t*> tiles = sheet_tiles(k->nvid);
    if (tiles.empty()) {
        MESSAGE("MsgSheetNone", "%s: the map has none yet - drag a rectangle, or THE WHOLE MAP", ui_text(k->key, k->english));
        return;
    }
    const int level = water_level_of(k->nvid);
    if (level + by < 0 || level + by > MAX_Z) return;
    uint8_t* region = sheet_region(*k);
    std::vector<uint8_t*> objects = tiles;
    std::vector<State> before = states(tiles);
    for (size_t i = 0; i < tiles.size(); ++i) {
        State gone = before[i];
        gone.present = false;
        apply(tiles[i], gone);
    }
    for (size_t i = 0; i < tiles.size(); ++i)
        if (uint8_t* o = create(k->nvid, before[i].x, before[i].y, before[i].z + by, before[i].direction, 0)) {
            objects.push_back(o);
            State none = state_of(o);
            none.present = false;
            before.push_back(none);
        }
    if (region) {
        objects.push_back(region);
        before.push_back(state_of(region));
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(region, nullptr, at<float>(region, O_X), at<float>(region, O_Y) + by, at<float>(region, O_Z) + by);
        if (at<int>(region, RG_HIGH) > at<int>(region, RG_LOW))   // its fog with it
            set_region_fog(region, at<int>(region, RG_LOW) + by, at<int>(region, RG_HIGH) + by, at<uint32_t>(region, RG_COLOUR));
    }
    commit({"OpSheetLevel", "level of the water"}, objects, before);
    MESSAGE("MsgSheetLevel", "%s: level %d (%u tiles%s)", ui_text(k->key, k->english), level + by, static_cast<unsigned>(tiles.size()),
            region ? ui_text("MsgSheetWithRegion", " and its region") : "");
}

// ---- the rising water (Mission settings; editor-mission.md "Rising water") ----
//
// The water of mission 15's flood is its sheet: l15's 430 light-water tiles cover the whole map, and its script
// moves them all with ChangeZUnit, so the water comes up wherever the ground's picture is lower than the level. An
// editor map's flood (editor_mission.cpp flood_tact) moves the sheet of the kind it names the same way, so the
// sheet must be there and cover the map: OK in Mission settings puts the kind's sheet at the start level (laid
// again there, as LEVEL - + does) and lays the kind's tiles over every square that has no water tile yet - and
// over the rows past the map's bottom edge that the risen sheet is drawn over (a tile at level z is drawn z px
// higher: a sheet laid square by square over the map alone leaves the bottom `to` px of the picture uncovered at
// the end level) -, with the kind's splash region where the map has none. One step of the history. Squares of
// another kind stay as they are (two kinds in a square show each other), so that water does not rise.
const WaterKind* water_kind(int nvid) {
    for (const WaterKind& k : WATER_KINDS)
        if (k.nvid == nvid) return &k;
    return nullptr;
}

// The squares of the 128 grid the sheet of a flood rising to `to` must cover: the map's and the rows below it.
int flood_rows(int to) { return (grid_height() * 8 - 1 + (std::max)(0, to)) / 128 + 1; }

}  // namespace

void edit_flood_sheet(bool changed) {
    const Flood& f = mission_flood();
    const WaterKind* k = f.on ? water_kind(f.nvid) : nullptr;
    if (!k || !grid()) return;
    const size_t steps = g_undo.size();
    const int was = water_level_of(k->nvid);
    if (was >= 0 && was != f.from) {   // the sheet to the start level, as LEVEL - + moves it
        const int keep = g_region_kind;
        g_region_kind = static_cast<int>(k - WATER_KINDS) + 1;
        sheet_level(f.from - was);
        g_region_kind = keep;
    }
    std::set<std::pair<int, int>> taken;
    for_each_object([&](uint8_t* o) {
        if (!removed(o) && is_water_tile(nvid_of(o)))
            taken.insert({static_cast<int>(std::floor(at<float>(o, O_X) / 128)), static_cast<int>(std::floor(at<float>(o, O_Y) / 128))});
    });
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    const int qw = (grid_width() * 8 + 127) / 128, qh = flood_rows(f.to);
    for (int j = 0; j < qh; ++j)
        for (int i = 0; i < qw; ++i)
            if (!taken.count({i, j}))
                if (uint8_t* o = create(k->nvid, 64.0f + 128 * i, 64.0f + 128 * j, static_cast<float>(f.from), 0, 0)) {
                    objects.push_back(o);
                    State none = state_of(o);
                    none.present = false;
                    before.push_back(none);
                }
    const size_t made = objects.size();
    if (made && !sheet_region(*k)) {   // the kind's splash region, as the missions have it (lay_sheet)
        if (uint8_t* region = create(sheet_region_vid(*k), 64, 64.0f + f.from + 1, static_cast<float>(f.from + 1), 0, 0)) {
            at<float>(region, RG_WIDTH) = 32;
            at<float>(region, RG_HEIGHT) = 32;
            at<uint32_t>(region, RG_FLAGS) |= 8u;
            set_region_splash(region, k->splash);
            objects.push_back(region);
            State none = state_of(region);
            none.present = false;
            before.push_back(none);
        }
    }
    if (!objects.empty()) commit({"OpFloodSheet", "sheet of the rising water"}, objects, before);
    if (g_undo.size() > steps + 1) merge_steps(static_cast<unsigned>(g_undo.size() - steps), {"OpFloodSheet", "sheet of the rising water"});
    // the preview's key first in both: the status line's end is cut on a narrow screen, and it is the one thing to know
    if (g_undo.size() > steps)
        MESSAGE("MsgFloodSheet", "F: the rising water's preview (on / off) - the sheet of %s at level %d over the whole map (%u tiles laid%s), it rises to level %d",
                ui_text(k->key, k->english), f.from, static_cast<unsigned>(made),
                was >= 0 && was != f.from ? ui_text("MsgFloodSheetMoved", ", the sheet moved to the start level") : "", f.to);
    else if (changed)
        MESSAGE("MsgFloodSet", "F: the rising water's preview (on / off) - the water rises from level %d to %d", f.from, f.to);
}

int map_water_level(int nvid) { return water_level_of(nvid); }
int map_flood_region(int nvid) {
    const WaterKind* k = water_kind(nvid);
    return k ? sheet_region_vid(*k) : VID_REGION;
}

// Where the enemy's trains go from the rising water (FLOOD_SAVE_X/Y: trainstact.lgc drives an AI train that is below
// the water there, within 100 px at random): a rail the end level does not reach - the one nearest to the enemy's
// factory (l15's refuge lies by the enemy's base), else the highest -, or the highest rail of all when the water
// covers every one. False when the map has no rail.
bool map_flood_refuge(int& x, int& y) {
    const Flood& f = mission_flood();
    uint8_t* factory = nullptr;
    std::vector<uint8_t*> rails;
    for_each_object([&](uint8_t* o) {
        if (removed(o)) return;
        if (class_of(o) == B_RAIL) rails.push_back(o);
        else if (!factory && nvid_of(o) == VID_DEPOT && army_of(o) == 1) factory = o;
    });
    if (rails.empty()) return false;
    float top = -1e9f;
    for (uint8_t* r : rails) top = (std::max)(top, at<float>(r, O_Z));
    const bool dry = top >= f.to;
    uint8_t* best = nullptr;
    float score = 1e30f;
    for (uint8_t* r : rails) {   // the same rail whatever the objects' order (a save and a load change it): ties by place
        const float z = at<float>(r, O_Z);
        if (dry ? z < f.to : z < top) continue;
        const float s = factory && dry ? std::hypot(at<float>(r, O_X) - at<float>(factory, O_X), at<float>(r, O_Y) - at<float>(factory, O_Y))
                                       : -z;
        const bool before = best && s == score &&
                            (at<float>(r, O_Y) < at<float>(best, O_Y) || (at<float>(r, O_Y) == at<float>(best, O_Y) && at<float>(r, O_X) < at<float>(best, O_X)));
        if (!best || s < score || before) {
            best = r;
            score = s;
        }
    }
    x = static_cast<int>(std::lround(at<float>(best, O_X)));
    y = static_cast<int>(std::lround(at<float>(best, O_Y)));
    return true;
}

namespace {

// A change of a region as one step of the history.
template <typename F> void region_change(uint8_t* o, F f) {
    const std::vector<State> before = states({o});
    f();
    commit({"OpRegion", "region"}, {o}, before);
}

// A fog covers the ground of the region whose level is below low fully and fades out up to
// high (Graphics_DrawFog compares the depth buffer - 1024, 8 a level, with them), so the missions'
// values are levels of their maps' ground. The presets keep the missions' colours and depths and are
// set around the region's own level: from `below` under it to `above` over it, with the look (FOG LOOK,
// flag 2) the mission has: l01's dust and l07's haze darken (flags 2 and 10), l05's mist and l13's glow
// lighten (0 and 8) - the dust and the haze chosen with the lightening look were a pale wash that hardly
// showed (the to-do list of 2026-11-10); the row can change it afterwards.
struct FogPreset {
    UiText name;
    int below, above;
    uint32_t colour;
    bool darkens;
};
// the missions' fogs: l05's blue mist (5-35), l01's dust (20-60), l07's red haze (30-45), l13's
// lava glow (7-20)
const FogPreset FOGS[] = {{{"CtxFogNone", "NONE"}, 0, 0, 0xff000000, false},
                          {{"CtxFogMist", "MIST"}, 20, 10, 0xff006478, false},
                          {{"CtxFogDust", "DUST"}, 25, 15, 0xff966400, true},
                          {{"CtxFogHaze", "HAZE"}, 5, 10, 0xffff3296, true},
                          {{"CtxFogGlow", "GLOW"}, 5, 8, 0xffff6400, false}};

void draw_vid(uint8_t* v, int frame, float x, float y, float z);   // below

void draw_vid(uint8_t* v, int frame, float x, float y, float z);   // below

void draw_vid(uint8_t* v, int frame, float x, float y, float z);   // below

void draw_regions();   // the regions' frames and handles, the effects' marks: below, with the batched rectangles

// ---- push lines ----
//
// A push line (script SetPushLine, MAP_RULES.md 4-5) runs from the rail point nearest to its
// begin to the one nearest to its end, both in screen coordinates (the point's y - z). The tool
// picks two points of the rail network, checks the line the way SetPushLine (0x4346b0) builds
// it - RailMap_FindNearestDot of both ends (points with links), the begin with a link ("Can't
// SetPushLine" otherwise), the end moved to the begin's neighbour nearest to it when both ends
// are the same point, and a way between them (RailDot_Flood, "Can't PushLineFindDot" otherwise),
// whose shortest form is found here breadth first - and keeps it in the mission's list
// (editor_mission.cpp writes them into the script). The semaphores of a line can be put at its
// ends the way the missions have them (MAP_RULES.md 7).

std::vector<uint8_t*> rail_dots() {
    const int count = at<int>(reinterpret_cast<void*>(G_RAIL_MAP), RAIL_MAP_COUNT);
    uint8_t** items = at<uint8_t**>(reinterpret_cast<void*>(G_RAIL_MAP), RAIL_MAP_ITEMS);
    std::vector<uint8_t*> out;
    for (int i = 0; i < count && items; ++i)
        if (items[i]) out.push_back(items[i]);
    return out;
}

int dot_links(uint8_t* d) { return (std::min)(6, at<int>(d, DOT_LINK_COUNT)); }
uint8_t* dot_link(uint8_t* d, int k) { return at<uint8_t*>(d, DOT_LINKS + k * DOT_LINK_SIZE); }
int screen_y(uint8_t* d) { return at<int>(d, DOT_Y) - at<int>(d, DOT_Z); }

// RailMap_FindNearestDot: the point with links whose screen position is nearest.
uint8_t* nearest_dot(int x, int y) {
    uint8_t* best = nullptr;
    int best_d = 0xfffffff;
    for (uint8_t* d : rail_dots()) {
        if (at<int>(d, DOT_LINK_COUNT) < 1) continue;
        const int dx = at<int>(d, DOT_X) - x, dy = screen_y(d) - y;
        if (dx * dx + dy * dy < best_d) {
            best_d = dx * dx + dy * dy;
            best = d;
        }
    }
    return best;
}

// ---- the rising water's gates (editor_mission.h FloodGate) ----
//
// The engine's own way to keep a side's trains off a stretch of track is the rail point's semaphore: a value 4 +
// army on both ends of a link closes it to that army's route search (RailDot_CanPass), and a train of the army
// stops before a point with it (Train_Update) - the AI scripts hold trains so, a mine marks its point so for its
// own side (ai_default_event.lgc), and l15's flood had SetSemaphore(x, y, 5, 0) calls, commented out, for five
// points of the enemy's. The script sets it with SetSemaphore(x, y, value, army) (0x434840), which takes the point
// with links nearest to (x, y) by its screen position (RailMap_FindNearestDot: squared ints, the first of equals)
// and that point's linked point nearest to (x, y) by its map position (doubles, under 10000), and sets both. So a
// link is closed by one call at a place where those two lookups find exactly its two points: tried along the link
// (its middle first), each answer unique (a nearer-or-equal second point, a bridge over the track, is not taken,
// so the network's order does not matter). A link the lookups never give is left out and counted.
std::pair<uint8_t*, uint8_t*> semaphore_points(const std::vector<uint8_t*>& dots, int x, int y) {
    uint8_t* a = nullptr;
    int best = 0xfffffff, second = 0xfffffff;
    for (uint8_t* d : dots) {
        if (at<int>(d, DOT_LINK_COUNT) < 1) continue;
        const int dx = at<int>(d, DOT_X) - x, dy = screen_y(d) - y, d2 = dx * dx + dy * dy;
        if (d2 < best) {
            second = best;
            best = d2;
            a = d;
        } else if (d2 < second) {
            second = d2;
        }
    }
    if (!a || second <= best) return {nullptr, nullptr};
    uint8_t* b = nullptr;
    double least = 10000.0, runner_up = 10000.0;
    for (int k = 0; k < dot_links(a); ++k) {
        uint8_t* o = dot_link(a, k);
        if (!o) continue;
        const double dx = x - at<int>(o, DOT_X), dy = y - at<int>(o, DOT_Y), d = std::sqrt(dy * dy + dx * dx);
        if (d < least) {
            runner_up = least;
            least = d;
            b = o;
        } else if (d < runner_up) {
            runner_up = d;
        }
    }
    if (!b || runner_up <= least) return {nullptr, nullptr};
    return {a, b};
}

}  // namespace

std::vector<FloodGate> map_flood_gates(int to, int shut, int& missed) {
    std::vector<FloodGate> gates;
    missed = 0;
    const std::vector<uint8_t*> dots = rail_dots();
    for (uint8_t* d : dots)
        for (int k = 0; k < dot_links(d); ++k) {
            uint8_t* o = dot_link(d, k);
            if (!o || o < d) continue;   // each link once
            const int level = (std::max)(at<int>(d, DOT_Z), at<int>(o, DOT_Z));   // a car on it stands at its points' z
            if (level + shut > to) continue;   // the water never stands that far over it
            bool found = false;
            for (const float t : {0.5f, 0.4f, 0.6f, 0.25f, 0.75f, 0.1f, 0.9f, 0.0f, 1.0f}) {
                const int x = static_cast<int>(std::lround(at<int>(d, DOT_X) + (at<int>(o, DOT_X) - at<int>(d, DOT_X)) * t));
                const int y = static_cast<int>(std::lround(screen_y(d) + (screen_y(o) - screen_y(d)) * t));
                const auto p = semaphore_points(dots, x, y);
                if ((p.first == d && p.second == o) || (p.first == o && p.second == d)) {
                    gates.push_back({x, y, level});
                    found = true;
                    break;
                }
            }
            missed += !found;
        }
    return gates;
}

namespace {

struct Trace {
    const char* error = nullptr;     // the log line of SetPushLine that would come
    std::vector<uint8_t*> path;      // from the begin to the end
};

// The rail network's searches kept while it stays the same. The overlay asks for the same ways
// every frame - each push line's (trace), each post's rail point against each line (owns ->
// post_dot -> point_near), the enemy trains' patrols - and on a map with 17 lines and 23 posts that
// was 8.8 ms of every frame (2026-11-06, The Factory), all of it the same answers. While the push
// lines, the enemy trains and the arrivals are drawn (RailMemo, a scope) the answers are kept; they stay for the next frames as long as the
// network has the same points at the same places with the same links (rail_signature, a hash of
// all of them, computed once a frame), else they are dropped. Outside the scope nothing is kept, so
// an edit (a rail laid, deleted, undone) is always searched afresh.
struct RailMemoData {
    bool on = false;
    uint64_t signature = 0;
    std::map<std::tuple<int, int, int, int>, Trace> traces;
    std::map<std::tuple<uint32_t, uint32_t, int, uint32_t>, uint8_t*> points;
} g_rail_memo;

uint64_t rail_signature() {
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    const int count = at<int>(reinterpret_cast<void*>(G_RAIL_MAP), RAIL_MAP_COUNT);
    uint8_t** items = at<uint8_t**>(reinterpret_cast<void*>(G_RAIL_MAP), RAIL_MAP_ITEMS);
    mix(static_cast<uint32_t>(count));
    mix(reinterpret_cast<uintptr_t>(items));
    for (int i = 0; i < count && items; ++i) {
        uint8_t* d = items[i];
        mix(reinterpret_cast<uintptr_t>(d));
        if (!d) continue;
        mix(static_cast<uint32_t>(at<int>(d, DOT_X)));
        mix(static_cast<uint32_t>(at<int>(d, DOT_Y)));
        mix(static_cast<uint32_t>(at<int>(d, DOT_Z)));
        const int links = at<int>(d, DOT_LINK_COUNT);
        mix(static_cast<uint32_t>(links));
        for (int k = 0; k < (std::min)(6, links); ++k) mix(reinterpret_cast<uintptr_t>(dot_link(d, k)));
    }
    return h;
}

struct RailMemo {
    bool outer = !g_rail_memo.on;
    RailMemo() {
        if (!outer) return;
        const uint64_t s = rail_signature();
        if (s != g_rail_memo.signature) {
            g_rail_memo.traces.clear();
            g_rail_memo.points.clear();
            g_rail_memo.signature = s;
        }
        g_rail_memo.on = true;
    }
    ~RailMemo() {
        if (outer) g_rail_memo.on = false;
    }
};

Trace trace_now(const PushLine& l);

Trace trace(const PushLine& l) {
    if (!g_rail_memo.on) return trace_now(l);
    const auto key = std::make_tuple(l.bx, l.by, l.ex, l.ey);
    const auto found = g_rail_memo.traces.find(key);
    if (found != g_rail_memo.traces.end()) return found->second;
    return g_rail_memo.traces[key] = trace_now(l);
}

Trace trace_now(const PushLine& l) {
    Trace t;
    uint8_t* begin = nearest_dot(l.bx, l.by);
    uint8_t* end = nearest_dot(l.ex, l.ey);
    if (!begin || !end) {
        t.error = "Can't found dot";
        return t;
    }
    if (end == begin) {   // the begin's neighbour nearest to the end
        int best_d = 999999;
        for (int k = 0; k < dot_links(begin); ++k) {
            uint8_t* o = dot_link(begin, k);
            const int dx = at<int>(o, DOT_X) - l.ex, dy = screen_y(o) - l.ey;
            if (dx * dx + dy * dy < best_d) {
                best_d = dx * dx + dy * dy;
                end = o;
            }
        }
    }
    std::map<uint8_t*, uint8_t*> from{{begin, nullptr}};
    std::vector<uint8_t*> queue{begin};
    for (size_t i = 0; i < queue.size() && !from.count(end); ++i)
        for (int k = 0; k < dot_links(queue[i]); ++k) {
            uint8_t* o = dot_link(queue[i], k);
            if (o && !from.count(o)) {
                from[o] = queue[i];
                queue.push_back(o);
            }
        }
    if (!from.count(end)) {
        t.error = "Can't PushLineFindDot";
        return t;
    }
    for (uint8_t* d = end; d; d = from[d]) t.path.insert(t.path.begin(), d);
    return t;
}

POINT dot_screen(uint8_t* d) { return {at<int>(d, DOT_X), screen_y(d)}; }

// A trace's error (the log line of SetPushLine) as the status line shows it.
const char* push_error(const char* error) {
    if (!error) return "";
    if (std::strcmp(error, "Can't found dot") == 0) return ui_text("PushNoDot", error);
    if (std::strcmp(error, "Can't PushLineFindDot") == 0) return ui_text("PushNoPath", error);
    return error;
}


void log_push_lines() {
    const std::vector<PushLine>* lists[] = {&mission_push_lines(), &mission_script_push_lines()};
    for (const auto* list : lists)
        for (const PushLine& l : *list) {
            const Trace t = trace(l);
            patch::log("push line %d,%d -> %d,%d flag %d (%s): %s, %u points%s", l.bx, l.by, l.ex, l.ey, l.flag,
                       list == &mission_push_lines() ? "editor" : "script", t.error ? t.error : "ok",
                       static_cast<unsigned>(t.path.size()), l.no_building ? ", no building's" : "");
        }
}

// ---- the trains' orders and the one-way lines ----
//
// What the engine will do with a train of the map and its order (the runner's OrdersFind /
// OrdersTact, Train_Update, RailDot_CanPass): a train standing on a line that pushes (push_flag 1) is
// pushed along it to its end as the level starts - so its order begins there (`from_line`) - and no
// train enters a line against its way (RailDot_CanPass: the far point's pushLink leads back), unless
// its army passes the red lights (red_lights.cpp). The route the engine looks for ends at the point
// nearest to the goal it can reach, so an order past such a line looks like a train that does nothing
// but drive to the line and stop. The editor walks the rail network the way the lines allow - every
// link both ways but against a line - to say so before the map is played. It does not count the room
// a train needs to reverse at a switch: what it calls reachable may still need a dead end to turn in.

struct LineWay {
    PushLine line;
    std::vector<uint8_t*> path;   // from the begin to the end
};
// The lines of the map as SetPushLine builds them: the editor's, then the script's.
std::vector<LineWay> line_ways() {
    std::vector<LineWay> out;
    const std::vector<PushLine>* lists[] = {&mission_push_lines(), &mission_script_push_lines()};
    for (const auto* list : lists)
        for (const PushLine& l : *list) {
            const Trace t = trace(l);
            if (!t.error && t.path.size() > 1) out.push_back({l, t.path});
        }
    return out;
}

// The pushing line a car stands on (its front or rear rail point on the line's way, but its end):
// the line's end, else nullptr.
uint8_t* pushed_to_end(uint8_t* car, const std::vector<LineWay>& ways, PushLine* which = nullptr) {
    uint8_t* dots[] = {at<uint8_t*>(car, E_FRONT_DOT), at<uint8_t*>(car, E_REAR_DOT)};
    for (const LineWay& w : ways) {
        if (!w.line.flag) continue;
        for (uint8_t* d : dots)
            if (d && d != w.path.back() && std::find(w.path.begin(), w.path.end(), d) != w.path.end()) {
                if (which) *which = w.line;
                return w.path.back();
            }
    }
    return nullptr;
}

// Whether a train of `army` can drive from the rail point `from` to `goal`: a breadth-first walk over
// the links, refusing a step against a line's way (from its point i + 1 back to i) - but the line
// `skip`. `met` gets the lines that refused a step.
bool reach_walk(uint8_t* from, uint8_t* goal, bool free, const std::vector<LineWay>& ways, size_t skip, std::set<size_t>* met) {
    if (from == goal) return true;
    std::map<std::pair<uint8_t*, uint8_t*>, size_t> against;   // (from, to) -> the line it goes against
    if (!free)
        for (size_t w = 0; w < ways.size(); ++w)
            if (w != skip)
                for (size_t i = 0; i + 1 < ways[w].path.size(); ++i) against[{ways[w].path[i + 1], ways[w].path[i]}] = w;
    std::set<uint8_t*> seen{from};
    std::vector<uint8_t*> queue{from};
    for (size_t i = 0; i < queue.size(); ++i)
        for (int k = 0; k < dot_links(queue[i]); ++k) {
            uint8_t* o = dot_link(queue[i], k);
            if (!o || seen.count(o)) continue;
            const auto a = against.find({queue[i], o});
            if (a != against.end()) {
                if (met) met->insert(a->second);
                continue;
            }
            if (o == goal) return true;
            seen.insert(o);
            queue.push_back(o);
        }
    return false;
}

// The same for a train of `army` (one that passes the red lights is refused nothing); when the goal is
// not reached, `blocker` gets the line without which it would be (none: no track leads there, or
// several lines together are in the way - then the first one met).
bool reachable(uint8_t* from, uint8_t* goal, int army, const std::vector<LineWay>& ways, PushLine* blocker) {
    if (!from || !goal) return false;
    const bool free = army >= 0 && (mission_factories().ai.red_lights >> army) & 1;
    std::set<size_t> met;
    if (reach_walk(from, goal, free, ways, SIZE_MAX, &met)) return true;
    if (blocker && !met.empty()) {
        *blocker = ways[*met.begin()].line;
        for (size_t w : met)
            if (reach_walk(from, goal, free, ways, w, nullptr)) {
                *blocker = ways[w].line;
                break;
            }
    }
    return false;
}

// The rail point a car stands nearest to (its front's), or the nearest point of the network.
uint8_t* car_dot(uint8_t* car) {
    if (uint8_t* d = at<uint8_t*>(car, E_FRONT_DOT)) return d;
    return nearest_dot(static_cast<int>(std::lround(at<float>(car, O_X))),
                       static_cast<int>(std::lround(at<float>(car, O_Y) - at<float>(car, O_Z))));
}

// What stands in the way of a train's order, in words for the status line ("" none): pushed along a
// line first (the order starts at its end), a point it cannot reach past a one-way line.
std::string order_problem(uint8_t* car, int task, int x, int y) {
    const std::vector<LineWay> ways = line_ways();
    std::string out;
    uint8_t* start = car_dot(car);
    PushLine on{};
    for (uint8_t* k : train_of(car))
        if (uint8_t* end = pushed_to_end(k, ways, &on)) {
            start = end;
            out = ui_printf(ui_format("MsgOrderPushed", "it stands on the line %d,%d -> %d,%d, which pushes it to %d,%d first - its order starts there"),
                            on.bx, on.by, on.ex, on.ey, at<int>(end, DOT_X), screen_y(end));
            break;
        }
    if (task && task != TASK_ATTACK && task != TASK_TARGET) {
        uint8_t* goal = nearest_dot(x, y);
        PushLine block{};
        bool blocked = false;
        if (goal && !reachable(start, goal, army_of(car), ways, &block)) blocked = true;
        // a patrol comes back too
        if (goal && !blocked && task == TASK_PATROL && !reachable(goal, start, army_of(car), ways, &block)) blocked = true;
        if (blocked) {
            if (!out.empty()) out += "; ";
            out += block.bx || block.by || block.ex || block.ey
                       ? ui_printf(ui_format("MsgOrderBlocked", "%d,%d cannot be reached: the one-way line %d,%d -> %d,%d is in the way - the train stops at it"),
                                   x, y, block.bx, block.by, block.ex, block.ey)
                       : ui_printf(ui_format("MsgOrderNoWay", "%d,%d cannot be reached: no track leads there from the train"), x, y);
        }
    }
    return out;
}

bool push_lines_editable() {
    if (mission_managed()) return true;
    if (mission_own_script()) {
        MESSAGE("MsgOwnScript", "this map's script is the author's own: the editor does not write it (Mission settings)");
        return false;
    }
    MESSAGE("MsgNoEditorBlocks", "this map's script has no editor blocks: save the map under a new name to edit its push lines");
    return false;
}

std::string line_effect(const PushLine& l, bool script);   // what a line does, for the status line (drawing, below)
std::string line_owner(int index);
bool outside_map(int x, int y);   // arrivals on the map, below

// The editor's line with its begin or end within 10 px of a screen point of the map (-1: none).
int line_at(int x, int y) {
    const std::vector<PushLine>& lines = mission_push_lines();
    int best = -1;
    float best_d = 10;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i)
        for (const POINT e : {POINT{lines[i].bx, lines[i].by}, POINT{lines[i].ex, lines[i].ey}}) {
            const float d = std::hypot(static_cast<float>(e.x - x), static_cast<float>(e.y - y));
            if (d < best_d) {
                best_d = d;
                best = i;
            }
        }
    return best;
}

// A line selected - in the Push line tool, or in the Select tool like an object (its bar or arrow
// clicked): drawn white, named in the status line; Del, T, R / E / the wheel and its panel act on it.
void select_line(int i) {
    g_push_selected = i;
    MESSAGE("MsgPushSelected", "push line selected: Del deletes it, T switches the flag, R / E turn it round, B its building, drag an end to move it, the right button: its panel");
}

// A click of the Push line tool at a point of the map (screen coordinates plus the camera).
void push_click(int x, int y) {
    if (!push_lines_editable()) return;
    uint8_t* d = nearest_dot(x, y);
    if (!d) {
        MESSAGE("MsgPushNoTrack", "push line: the map has no track");
        return;
    }
    const POINT p = dot_screen(d);
    if (!g_push_started) {
        // a click on an end of a line selects it
        if (const int i = line_at(x, y); i >= 0) {
            select_line(i);
            return;
        }
        g_push_started = true;
        g_push_begin = p;
        g_push_selected = -1;
        MESSAGE("MsgPushFrom", "push line from %d,%d: click its end", p.x, p.y);
        return;
    }
    const PushLine line{g_push_begin.x, g_push_begin.y, p.x, p.y, 1};
    const Trace t = trace(line);
    if (t.error || t.path.size() < 2) {
        MESSAGE("MsgPushBad", "push line %d,%d -> %d,%d: %s", line.bx, line.by, line.ex, line.ey,
                t.error ? push_error(t.error) : ui_text("WordSamePoint", "the same point"));
        return;
    }
    const std::vector<PushLine> before = mission_push_lines();
    mission_push_lines().push_back(line);
    commit_lines({"OpPushLine", "push line"}, before);
    g_push_started = false;
    g_push_selected = static_cast<int>(mission_push_lines().size()) - 1;
    MESSAGE("MsgPushMade", "%s, over %u rail points (T switches the flag, S puts its semaphores)", line_effect(line, false).c_str(),
            static_cast<unsigned>(t.path.size()));
}

// Del, T and R of the tool on the selected line.
void push_change(int key) {
    std::vector<PushLine>& lines = mission_push_lines();
    if (g_push_selected < 0 || g_push_selected >= static_cast<int>(lines.size())) {
        MESSAGE("MsgPushClickEnd", "push line: click an end of a line first");
        return;
    }
    if (!push_lines_editable()) return;
    const std::vector<PushLine> before = lines;
    PushLine& l = lines[g_push_selected];
    if (key == VK_DELETE) {
        lines.erase(lines.begin() + g_push_selected);
        g_push_selected = -1;
        commit_lines({"OpPushDelete", "delete push line"}, before);
        MESSAGE("MsgPushDeleted", "push line deleted");
        return;
    }
    if (key == 'T') l.flag = l.flag ? 0 : 1;
    if (key == 'R') l = {l.ex, l.ey, l.bx, l.by, l.flag, l.no_building};
    commit_lines(key == 'T' ? UiText{"OpPushFlag", "push flag"} : UiText{"OpPushTurn", "turn push line"}, before);
    MESSAGE("MsgPushLine", "now: %s", line_effect(l, false).c_str());
}

// The direction (0 north, 64 east, 128 south, 192 west) of a vector, in the 8 of a semaphore.
int direction_of(float dx, float dy) {
    const float a = std::atan2(dx, -dy) * 128.0f / 3.14159265f;
    return ((static_cast<int>(std::lround(a / 32.0f)) * 32) % 256 + 256) % 256;
}

// S: the semaphores of the selected line (MAP_RULES.md 7): a post faces the trains it is for and
// stands 24 px to their right - a red one at the end for the trains that would enter the line
// there, a green one at the begin for those it lets in (none at a dead end, a depot's); a line
// that begins past the edge of the map (the level's entry or exit) has both at its end, which
// moves 33 px into the map when it is nearer the edge than 40 px. A post already standing
// within 30 px of such a place is moved, turned and coloured instead of a new one.
// The posts of a line by the rule above (the places where they belong).
struct Post {
    float x, y;
    int direction;
    bool red;
};

std::vector<Post> line_posts(const Trace& t) {
    std::vector<Post> posts;
    if (t.error || t.path.size() < 2) return posts;
    auto pos = [](uint8_t* d, float& x, float& y) {
        x = static_cast<float>(at<int>(d, DOT_X));
        y = static_cast<float>(at<int>(d, DOT_Y));
    };
    const size_t n = t.path.size() - 1;
    float bx, by, b1x, b1y, ex, ey, e1x, e1y;
    pos(t.path[0], bx, by);
    pos(t.path[1], b1x, b1y);
    pos(t.path[n], ex, ey);
    pos(t.path[n - 1], e1x, e1y);
    const float width = static_cast<float>(grid_width() * 8), height = static_cast<float>(grid_height() * 8);
    auto outside = [&](float x, float y) { return x < 0 || y < 0 || x >= width || y >= height; };
    auto near_edge = [&](float x, float y) { return x < 40 || y < 40 || x > width - 40 || y > height - 40; };
    float ax = ex, ay = ey;   // the anchor of the end's posts
    if (near_edge(ex, ey)) {
        const float len = std::hypot(ex - e1x, ey - e1y);
        if (len > 0) {
            ax += (ex - e1x) / len * 33;
            ay += (ey - e1y) / len * 33;
        }
    }
    auto post = [&](float x, float y, float mx, float my, bool is_red) {   // m: the trains' way
        const float len = std::hypot(mx, my);
        if (len <= 0) return;
        posts.push_back({x - my / len * 24, y + mx / len * 24, direction_of(-mx, -my), is_red});
    };
    post(ax, ay, e1x - ex, e1y - ey, true);   // trains entering at the end, against the line
    if (outside(bx, by)) post(ax, ay, ex - e1x, ey - e1y, false);
    else if (dot_links(t.path[0]) > 1) post(bx, by, b1x - bx, b1y - by, false);
    return posts;
}

// Puts the posts: one standing near a place is moved, turned and coloured, the others are made;
// what they were goes into `objects` / `before` (a made one was not there).
int direction_gap(int a, int b);   // below
std::set<uint8_t*> not_reusable(const PushLine* for_line);   // the posts S may not move (post_owners, below)
int find_line(const PushLine& l);   // below

// `as_light` (a building's line): only a post that stands as that light already - its colour, facing
// its trains within a step - is reused; another one near the place is the player's and stays. Without it
// (S, an entry's line) the nearest post within 30 px that has no line of its own and is no building's
// light is moved, turned and coloured (ties: its coordinates); before 2026-11-14 the first within 30 px
// in the objects' order, of any owner, was - a building's light or a post with its own line could go.
void put_posts(const std::vector<Post>& posts, std::vector<uint8_t*>& objects, std::vector<State>& before,
               const std::vector<uint8_t*>& not_these = {}, bool as_light = false, const PushLine* for_line = nullptr) {
    uint8_t* v = vid_by_number(VID_SEMAPHORE);
    if (!v) return;
    std::set<uint8_t*> lights;   // the buildings' lights, asked once when needed
    bool lights_known = false;
    for (const Post& p : posts) {
        std::vector<uint8_t*> taken = objects;   // a post near the place is reused - not one of `not_these`
        taken.insert(taken.end(), not_these.begin(), not_these.end());
        uint8_t* found = nullptr;
        if (as_light) {   // the nearest post within 30 px that stands as this light, if any (ties: the coordinates)
            float best = 30;
            for_each_object([&](uint8_t* q) {
                if (removed(q) || nvid_of(q) != VID_SEMAPHORE || std::find(taken.begin(), taken.end(), q) != taken.end()) return;
                const float d = std::hypot(at<float>(q, O_X) - p.x, at<float>(q, O_Y) - p.y);
                const bool tie = found && d == best &&
                                 (at<float>(q, O_X) != at<float>(found, O_X) ? at<float>(q, O_X) < at<float>(found, O_X) : at<float>(q, O_Y) < at<float>(found, O_Y));
                if ((d < best || tie) && red(q) == p.red && direction_gap(at<int>(q, O_DIRECTION), p.direction) <= 32 && own_line(q) < 0)
                    best = d, found = q;
            });
        } else {
            if (!lights_known) lights = not_reusable(for_line), lights_known = true;
            float best = 30;
            for_each_object([&](uint8_t* q) {
                if (removed(q) || nvid_of(q) != VID_SEMAPHORE || std::find(taken.begin(), taken.end(), q) != taken.end() || lights.count(q))
                    return;
                const float d = std::hypot(at<float>(q, O_X) - p.x, at<float>(q, O_Y) - p.y);
                const bool tie = found && d == best &&
                                 (at<float>(q, O_X) != at<float>(found, O_X) ? at<float>(q, O_X) < at<float>(found, O_X) : at<float>(q, O_Y) < at<float>(found, O_Y));
                if ((d < best || tie) && (own_line(q) < 0 || (for_line && own_line(q) == find_line(*for_line)))) best = d, found = q;
            });
        }
        const float z = ground_z(v, p.x, p.y);
        if (found) {
            objects.push_back(found);
            before.push_back(state_of(found));
            reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(found, nullptr, p.x, p.y, z);
            set_direction(found, p.direction);
        } else {
            found = create(VID_SEMAPHORE, p.x, p.y, z, p.direction, 0);
            if (!found) continue;
            objects.push_back(found);
            State gone = state_of(found);
            gone.present = false;
            before.push_back(gone);
        }
        if (red(found) != p.red) set_red(found, p.red);
    }
}

void push_semaphores() {
    const std::vector<PushLine>& lines = mission_push_lines();
    if (g_push_selected < 0 || g_push_selected >= static_cast<int>(lines.size())) {
        MESSAGE("MsgSemClickEnd", "semaphores: click an end of a push line first");
        return;
    }
    const Trace t = trace(lines[g_push_selected]);
    if (t.error || t.path.size() < 2) {
        MESSAGE("MsgSemNotOnTrack", "semaphores: the line is not on the track (%s)",
                t.error ? push_error(t.error) : ui_text("WordOnePoint", "one point"));
        return;
    }
    const std::vector<Post> posts = line_posts(t);
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    put_posts(posts, objects, before, {}, false, &lines[g_push_selected]);
    if (objects.empty()) return;
    commit({"OpSemaphores", "semaphores"}, objects, before);
    MESSAGE("MsgSemaphores", "%u semaphores at the push line: %s", static_cast<unsigned>(objects.size()),
            posts.size() > 1 ? ui_text("SemBoth", "red at its end, green at its begin") : ui_text("SemEnd", "red at its end"));
}

// ---- on the track: the factory, the repair point, posts, money crates ----
//
// The authors put these on the track (measured over the 20 missions): every factory (VID 102) at the
// dead end of a straight spur, turned the way out along it (the nearest rail 1-38 px away), every
// repair point (104) on a straight leg, turned along it like a gate; a post (152) 15-58 px beside the
// track (median 31), facing the trains it is for; a money crate (169, army 3) on the track (1-46 px
// from a rail, median 17), standing above the rails: 23 of the 42 crates on track are 5 px above their
// rail point's height (the others 4, 7 or 9; l04's four off the track lie 3-4 below it), so a crate
// snapped to a rail point goes 5 above it (CRATE_ABOVE_POINT) - at the ground's height it sank into the
// rails, which stand 6-10 above the ground under them. Placing them snaps there - elsewhere they are refused with the reason. (A
// buffer stop, 150 "Blocker", stands at a dead end in the missions but is placed and turned freely: it
// snapped there once, facing one way only and drawn over the rail - issue #3.) A
// factory gets its exit push line as the missions have them - from inside the building along the
// spur, 140 px (they are 100-175), push_flag 1: built cars appear in the factory and are pushed out -
// and a repair point the line through its leg, 240 px (139-304), flag 1, one way in the direction it
// faces; both with their posts (MAP_RULES.md 7). Deleting or moving the building takes its line and
// posts with it; all of it is one step of the history.

constexpr float FACTORY_INSIDE = 22;     // the factory's middle from the dead end (sandbox, l05)
constexpr float FACTORY_LINE = 140, REPAIR_LINE_HALF = 120, POST_SIDE = 24, POST_REACH = 70, POST_LINE = 70;

struct Snap {
    bool ok = false;
    UiText reason;
    float x = 0, y = 0;
    int direction = 0;
};

float dot_wx(uint8_t* d) { return static_cast<float>(at<int>(d, DOT_X)); }
float dot_wy(uint8_t* d) { return static_cast<float>(at<int>(d, DOT_Y)); }

// The unit vector from a point along a link.
void link_vector(uint8_t* d, int k, float& vx, float& vy) {
    uint8_t* o = dot_link(d, k);
    vx = dot_wx(o) - dot_wx(d);
    vy = dot_wy(o) - dot_wy(d);
    const float len = std::hypot(vx, vy);
    if (len > 0) {
        vx /= len;
        vy /= len;
    }
}

int round32(int direction) { return ((direction + 16) & 255) / 32 * 32; }

// The rail point nearest to a map point (world), with at least `links` links, within `reach`.
uint8_t* point_near_now(float x, float y, int links, float reach);

uint8_t* point_near(float x, float y, int links, float reach) {
    if (!g_rail_memo.on) return point_near_now(x, y, links, reach);
    uint32_t bits[3];
    std::memcpy(&bits[0], &x, 4);
    std::memcpy(&bits[1], &y, 4);
    std::memcpy(&bits[2], &reach, 4);
    const auto key = std::make_tuple(bits[0], bits[1], links, bits[2]);
    const auto found = g_rail_memo.points.find(key);
    if (found != g_rail_memo.points.end()) return found->second;
    return g_rail_memo.points[key] = point_near_now(x, y, links, reach);
}

uint8_t* point_near_now(float x, float y, int links, float reach) {
    uint8_t* best = nullptr;
    float best_d = reach;
    for (uint8_t* d : rail_dots()) {
        if (dot_links(d) < links) continue;
        const float dist = std::hypot(dot_wx(d) - x, dot_wy(d) - y);
        if (dist < best_d) {
            best_d = dist;
            best = d;
        }
    }
    return best;
}

// From a point along the track the way (vx, vy) goes, as far as `length` px (screen: x and y - z,
// as the missions' lines are measured) or the end of the track; the point reached.
uint8_t* walk(uint8_t* d, float vx, float vy, float length) {
    float done = 0;
    while (done < length) {
        int best = -1;
        float best_dot = 0.5f;
        for (int k = 0; k < dot_links(d); ++k) {
            float lx, ly;
            link_vector(d, k, lx, ly);
            if (lx * vx + ly * vy > best_dot) {
                best_dot = lx * vx + ly * vy;
                best = k;
            }
        }
        if (best < 0) break;
        uint8_t* next = dot_link(d, best);
        link_vector(d, best, vx, vy);
        done += std::hypot(dot_wx(next) - dot_wx(d), static_cast<float>(screen_y(next) - screen_y(d)));
        d = next;
    }
    return d;
}

Snap snap_factory(float x, float y) {
    Snap s;
    uint8_t* end = nullptr;
    float best = 150;
    for (uint8_t* d : rail_dots()) {
        if (dot_links(d) != 1) continue;
        const float dist = std::hypot(dot_wx(d) - x, dot_wy(d) - y);
        if (dist < best) {
            best = dist;
            end = d;
        }
    }
    if (!end) {
        s.reason = {"SnapFactory", "a factory stands at the dead end of a spur - no end of track near"};
        return s;
    }
    float vx, vy;
    link_vector(end, 0, vx, vy);
    s.ok = true;
    s.x = dot_wx(end) + vx * FACTORY_INSIDE;
    s.y = dot_wy(end) + vy * FACTORY_INSIDE;
    s.direction = round32(direction_of(vx, vy));
    return s;
}

// A straight piece: a point with two links going opposite ways.
bool straight(uint8_t* d) {
    if (dot_links(d) != 2) return false;
    float ax, ay, bx, by;
    link_vector(d, 0, ax, ay);
    link_vector(d, 1, bx, by);
    return ax * bx + ay * by < -0.95f;
}

int direction_gap(int a, int b) { return (std::min)((a - b) & 255, (b - a) & 255); }

// It faces one of the two ways of its leg: the one nearest to `wanted` (a tie - the direction chosen
// is across the leg - the way of the link with the smaller direction, north on a vertical leg as in
// l05). R / E turn it round: the line through it runs the other way.
Snap snap_repair(float x, float y, int wanted) {
    Snap s;
    uint8_t* best = nullptr;
    float best_d = 100;
    for (uint8_t* d : rail_dots()) {
        if (!straight(d)) continue;
        const float dist = std::hypot(dot_wx(d) - x, dot_wy(d) - y);
        if (dist < best_d) {
            best_d = dist;
            best = d;
        }
    }
    if (!best) {
        s.reason = {"SnapRepair", "a repair point stands on a straight piece of track - none near"};
        return s;
    }
    float ax, ay, bx, by;
    link_vector(best, 0, ax, ay);
    link_vector(best, 1, bx, by);
    const int da = round32(direction_of(ax, ay)), db = round32(direction_of(bx, by));
    const int ga = direction_gap(da, wanted), gb = direction_gap(db, wanted);
    s.ok = true;
    s.x = dot_wx(best);
    s.y = dot_wy(best);
    s.direction = ga < gb ? da : gb < ga ? db : (std::min)(da, db);
    return s;
}

// The way a direction points (0 up the screen, 64 right), a unit vector.
void facing_of(int direction, float& fx, float& fy) {
    const float a = direction * 6.2831853f / 256;
    fx = std::sin(a);
    fy = -std::cos(a);
}

// The link of a point that runs nearest to a way, one way or the other; its unit vector turned to
// that way.
void track_way(uint8_t* d, float fx, float fy, float& tx, float& ty) {
    float best = -1;
    tx = fx, ty = fy;
    for (int k = 0; k < dot_links(d); ++k) {
        float lx, ly;
        link_vector(d, k, lx, ly);
        const float dot = lx * fx + ly * fy;
        if (std::fabs(dot) > best) {
            best = std::fabs(dot);
            tx = dot < 0 ? -lx : lx;
            ty = dot < 0 ? -ly : ly;
        }
    }
}

// The direction a post placed at the cursor's map point faces: it stands on the cursor's side of the
// nearest track (the other side after R / E), to the right of the trains it is for, so it faces
// along the track the way that puts that side on their right.
int post_facing_for(float x, float y) {
    uint8_t* d = point_near(x, y, 1, 100);
    if (!d || dot_links(d) < 1) return g_place_direction;
    float tx, ty;
    link_vector(d, 0, tx, ty);
    float nx = -ty, ny = tx;   // a normal of the track
    if ((x - dot_wx(d)) * nx + (y - dot_wy(d)) * ny < 0) nx = -nx, ny = -ny;
    if (g_post_flip) nx = -nx, ny = -ny;
    return direction_of(-ny, nx);   // the way whose trains have that side on their right
}

// A post (MAP_RULES.md 7) faces the trains it is for - its direction points at them - and stands
// to their right, beside the track: 184 of the missions' 188 posts, 12-40 px from the track (median
// 23; 24 here, as S puts them). So the way it faces decides its side: placed, it goes beside the
// track point nearest to the cursor, facing along the track the way nearest to `wanted` (R / E
// turn the preview round), to the right of its trains.
Snap snap_post(float x, float y, int wanted) {
    Snap s;
    uint8_t* d = point_near(x, y, 1, 100);
    if (!d) {
        s.reason = {"SnapSemaphore", "a semaphore stands beside the track - no track near"};
        return s;
    }
    float wx, wy, fx, fy;
    facing_of(wanted, wx, wy);
    track_way(d, wx, wy, fx, fy);
    s.ok = true;
    s.x = dot_wx(d) + fy * POST_SIDE;   // the right of the trains going (-fx, -fy)
    s.y = dot_wy(d) - fx * POST_SIDE;
    s.direction = round32(direction_of(fx, fy));
    return s;
}

// A mine (or the authors' marker of one) on the rail point nearest within 40 px.
Snap snap_mine(float x, float y) {
    Snap s;
    uint8_t* d = point_near(x, y, 1, 40);
    if (!d) {
        s.reason = {"SnapMine", "a mine lies on the track - no track near"};
        return s;
    }
    s.ok = true;
    s.x = dot_wx(d);
    s.y = dot_wy(d);
    return s;
}

// ---- gates on the track: the fort, the citadel, Charybdis, the crusher, Scylla ----
//
// The missions stand these on the line of a straight track (measured): all 20 forts 0-6 px from it,
// turned along it (rails of direction 0 - north-south - forts of 0 / 128, 6 of 64 / 192, the
// diagonals 13 and 20 of 32 / 160 and 96 / 224); the three citadels (l04, l18) over the crossing of
// two diagonal tracks, which cross 8 px north of the citadel's middle - each grate on one of their
// southern arms; l06's Charybdis with the diagonal track straight through its middle (1 px), its
// teeth on it. Placing or dragging one puts it on the line of the straight rail nearest to the
// cursor (a citadel: a diagonal one), where the cursor's point falls on it; elsewhere it is refused.

// The point of a straight rail's line (shapes 0-3; `diagonal`: 2 and 3 only) nearest to (x, y) within
// `reach`, and the direction along the rail.
bool rail_line_spot(float x, float y, float reach, bool diagonal, float& sx, float& sy, int& along) {
    float best = reach;
    bool found = false;
    for_each_object([&](uint8_t* o) {
        if (class_of(o) != B_RAIL || removed(o)) return;
        const rail::Rail r = rail::rail_of(at<float>(o, O_X), at<float>(o, O_Y), 0, at<int>(o, O_DIRECTION));
        if (r.shape > 3 || (diagonal && r.shape < 2)) return;
        const rail::Point a = rail::end_of(r, 0), b = rail::end_of(r, 1);
        const float vx = static_cast<float>(b.x - a.x), vy = static_cast<float>(b.y - a.y);
        const float t = (std::max)(0.0f, (std::min)(1.0f, ((x - static_cast<float>(a.x)) * vx + (y - static_cast<float>(a.y)) * vy) /
                                                             (vx * vx + vy * vy)));
        const float px = static_cast<float>(a.x) + t * vx, py = static_cast<float>(a.y) + t * vy;
        const float d = std::hypot(px - x, py - y);
        if (d < best) {
            best = d;
            found = true;
            sx = px;
            sy = py;
            along = round32(direction_of(vx, vy));
        }
    });
    return found;
}

// The way a map vector points (0 up the screen, 64 right), 0-255 to the unit - direction_of rounds to 32.
int exact_direction(float dx, float dy) {
    const float a = std::atan2(dx, -dy) * 128.0f / 3.14159265f;
    return (static_cast<int>(std::lround(a)) % 256 + 256) % 256;
}

// The point of a rail link (any: a straight's, a diagonal's, a curve's chord between its points) nearest to the
// map point (x, y) within `reach`, and the way the link runs there (one of its two ways).
bool link_spot(float x, float y, float reach, float& sx, float& sy, int& along) {
    float best = reach;
    bool found = false;
    for (uint8_t* d : rail_dots())
        for (int k = 0; k < dot_links(d); ++k) {
            uint8_t* o = dot_link(d, k);
            if (!o || o < d) continue;   // each link once
            const float ax = dot_wx(d), ay = dot_wy(d), vx = dot_wx(o) - ax, vy = dot_wy(o) - ay;
            const float len2 = vx * vx + vy * vy;
            if (len2 <= 0) continue;
            const float t = (std::max)(0.0f, (std::min)(1.0f, ((x - ax) * vx + (y - ay) * vy) / len2));
            const float px = ax + t * vx, py = ay + t * vy;
            const float dist = std::hypot(px - x, py - y);
            if (dist < best) {
                best = dist;
                found = true;
                sx = px;
                sy = py;
                along = exact_direction(vx, vy);
            }
        }
    return found;
}

// An object turned along the track: the link's way `along` or the other, whichever is nearer to `wanted` (R / E;
// a tie - `wanted` across the track - the smaller), as the nearest of the VID's `dirs` directions.
int along_track(int along, int wanted, int dirs) {
    const int a = along & 255, b = (along + 128) & 255;
    const int ga = direction_gap(a, wanted), gb = direction_gap(b, wanted);
    return to_step(ga < gb ? a : gb < ga ? b : (std::min)(a, b), (std::max)(1, dirs));
}

// A fort (162) on the track's line, turned along the link under it; a mining plant (165) the same way. Measured
// over the 20 missions: all 20 forts and 29 of the 30 mining plants stand 0-6 px from a rail link's line (l18's nine
// plants with its track through them, l14's sixteen in rows), each turned along that link to the nearest of its
// eight directions - one way or the other (forts of 0 and 128 on north-south links, 32 / 160 and 96 / 224 on the
// diagonals, whose links run at 39 and 90) - and F165_0 / F162_0 let a train of another army take it from within
// 75 px. So the track turns it (the maintainer's decision of 2026-11-30, "as the repair point"): along the nearest
// link of any kind - straight, diagonal, a curve's chord where the point falls - to the nearest of the VID's own
// directions (nDir: eight for both); `wanted` (R / E) only picks the way. Before, it went onto a straight rail's line
// only and kept the direction chosen by hand (2026-11-26), so over a diagonal track the gate stood across the rails.
Snap snap_fort(float x, float y, int wanted, int nvid) {
    Snap s;
    int along;
    if (!link_spot(x, y, 60, s.x, s.y, along)) {
        s.reason = nvid == VID_MINE_BUILDING
                       ? UiText{"SnapMinePlant", "a mining plant stands on the track as the forts - no track near"}
                       : UiText{"SnapFort", "a fort stands on the track, a gate the trains drive through - no track near"};
        return s;
    }
    uint8_t* v = vid_by_number(nvid);
    s.ok = true;
    s.direction = along_track(along, wanted, v ? at<int>(v, V_ND_DIR) : 8);
    return s;
}

// A citadel over a diagonal track, the track crossing 8 px north of its middle as in l04 and l18.
Snap snap_citadel(float x, float y) {
    Snap s;
    int along;
    if (!rail_line_spot(x, y - 8, 80, true, s.x, s.y, along)) {
        s.reason = {"SnapCitadel", "a citadel stands over a diagonal track (two cross under it in the missions) - none near"};
        return s;
    }
    s.ok = true;
    s.y += 8;
    return s;
}

// Charybdis with a straight track through its middle, as in l06.
Snap snap_charybdis(float x, float y) {
    Snap s;
    int along;
    if (!rail_line_spot(x, y, 100, false, s.x, s.y, along)) {
        s.reason = {"SnapCharybdis", "the track runs through Charybdis's mouth - no straight track near"};
        return s;
    }
    s.ok = true;
    return s;
}

// A crusher across a straight track as l04 and l18's script puts them (Pirate_Crasher): its middle on
// the track's line (on a rail point there: 0-20 px), the drums on both sides - its form by the track's
// way (l04 and l18 have the diagonal ones only: 1 on the tracks falling to the right, 3 on the rising
// ones). Its host is the first stand.
Snap snap_crusher(float x, float y) {
    Snap s;
    int along;
    if (!rail_line_spot(x, y, 60, false, s.x, s.y, along)) {
        s.reason = {"SnapCrusher", "a crusher closes its drums across a track - no straight track near"};
        return s;
    }
    const int way = along % 128, form = way == 0 ? 2 : way == 32 ? 3 : way == 64 ? 0 : 1;
    s.ok = true;
    s.x += CRUSHER_STAND[form][0];
    s.y += CRUSHER_STAND[form][1];
    s.direction = 64 * form;
    return s;
}

// Scylla on a diagonal track as l06's two (scillas.lgc): its stand on the track's line, the jaws on
// both sides - its stand's direction 0 on a track rising to the right, 128 on one falling.
Snap snap_scylla(float x, float y) {
    Snap s;
    int along;
    if (!rail_line_spot(x, y, 60, true, s.x, s.y, along)) {
        s.reason = {"SnapScylla", "Scylla closes its jaws across a diagonal track - none near"};
        return s;
    }
    s.ok = true;
    s.direction = along % 128 == 32 ? 0 : 128;
    return s;
}

constexpr float CRATE_ABOVE_POINT = 5;   // a money crate on a rail point: this much above it (the missions)

// The height of a crate snapped to the rail point at (x, y), or `ground` when there is none.
float crate_height(float x, float y, float ground) {
    uint8_t* d = point_near(x, y, 1, 1);
    return d ? static_cast<float>(at<int>(d, DOT_Z)) + CRATE_ABOVE_POINT : ground;
}

Snap snap_crate(float x, float y) {
    Snap s;
    uint8_t* d = point_near(x, y, 1, 80);
    if (!d) {
        s.reason = {"SnapCrate", "a money crate lies on the track - no track near"};
        return s;
    }
    s.ok = true;
    s.x = dot_wx(d);
    s.y = dot_wy(d);
    return s;
}

bool on_track_vid(int nvid) {
    return nvid == VID_DEPOT || nvid == VID_WORKSHOP || nvid == VID_SEMAPHORE || nvid == VID_CRATE ||
           nvid == VID_MINE || nvid == VID_MINE_MARKER || nvid == VID_CHARYBDIS || nvid == VID_FORT || nvid == VID_MINE_BUILDING ||
           nvid == VID_CITADEL ||
           nvid == VID_CRUSHER || nvid == VID_SCYLLA;
}

// Where a VID of these goes for the cursor's map point; the others stay where they are.
bool snap(int nvid, float& x, float& y, int& direction, UiText& reason) {
    Snap s;
    if (nvid == VID_DEPOT) s = snap_factory(x, y);
    else if (nvid == VID_WORKSHOP) s = snap_repair(x, y, direction);
    else if (nvid == VID_SEMAPHORE) s = snap_post(x, y, direction);
    else if (nvid == VID_CRATE) s = snap_crate(x, y);
    else if (nvid == VID_MINE || nvid == VID_MINE_MARKER) s = snap_mine(x, y);
    else if (nvid == VID_CHARYBDIS) s = snap_charybdis(x, y);
    else if (nvid == VID_FORT || nvid == VID_MINE_BUILDING) s = snap_fort(x, y, direction, nvid);
    else if (nvid == VID_CITADEL) s = snap_citadel(x, y);
    else if (nvid == VID_CRUSHER) s = snap_crusher(x, y);
    else if (nvid == VID_SCYLLA) s = snap_scylla(x, y);
    else return true;
    if (!s.ok) {
        reason = s.reason;
        return false;
    }
    x = s.x;
    y = s.y;
    if (nvid == VID_DEPOT || nvid == VID_WORKSHOP || nvid == VID_SEMAPHORE || nvid == VID_FORT || nvid == VID_MINE_BUILDING ||
        nvid == VID_CRUSHER || nvid == VID_SCYLLA)
        direction = s.direction;
    return true;
}

// The push line a factory or a repair point standing at its place gets.
bool building_line(uint8_t* o, PushLine& line) {
    const float x = at<float>(o, O_X), y = at<float>(o, O_Y);
    const float a = at<int>(o, O_DIRECTION) * 6.2831853f / 256;
    const float vx = std::sin(a), vy = -std::cos(a);   // the way it faces
    if (nvid_of(o) == VID_DEPOT) {
        uint8_t* end = point_near(x - vx * FACTORY_INSIDE, y - vy * FACTORY_INSIDE, 1, 40);
        if (!end || dot_links(end) != 1) return false;
        uint8_t* out = walk(end, vx, vy, FACTORY_LINE);
        if (out == end) return false;
        const POINT b = dot_screen(end), e = dot_screen(out);
        line = {b.x, b.y, e.x, e.y, 1};
        return true;
    }
    if (nvid_of(o) == VID_WORKSHOP) {
        uint8_t* mid = point_near(x, y, 2, 40);
        if (!mid) return false;
        uint8_t* from = walk(mid, -vx, -vy, REPAIR_LINE_HALF);
        uint8_t* to = walk(mid, vx, vy, REPAIR_LINE_HALF);
        if (from == to) return false;
        const POINT b = dot_screen(from), e = dot_screen(to);
        line = {b.x, b.y, e.x, e.y, 1};
        return true;
    }
    return false;
}

// A building's line is the one the editor makes for it where it stands, and nothing else: an editor
// line equal to what building_line gives for it now (same_line, 2 px for the rail points' rounding).
// When the editor is not sure a line is the building's it leaves it alone - a leftover line the map maker
// deletes with a click is the mild failure; a line drawn by hand and erased by a building's move is the
// one that must not happen (the editor's tools are permissive). So a line with other ends - drawn with
// the Push line tool, a post's own (L), a mission's of the authors' length, the building's own line after
// the player turned it with R or laid track on past the factory's dead end - is the map maker's: no move,
// turn or deletion of the building takes or erases it, and the building, having no line, makes a new one
// at its next move and takes nothing. One line is at most one building's: when it is the rule line of two
// (one standing on the other's place), it is neither's. Until 2026-11-14 the line was guessed from its
// shape (through the middle, so far out) and how well it fitted (nearest the dead end, longest): each
// guess gave some building a line the map maker had drawn, and the move erased it (the three reviews of
// this fix: a 350 px hand line through a repair point, a pasted copy taking its neighbour's line, a line
// from behind a factory on track laid past its dead end, a post's L line of a factory whose own line was
// deleted).
bool same_line(const PushLine& a, const PushLine& b);   // posts, below

// The index of the line among `lines` (the editor's) that is `o`'s rule line (building_line), -1 for none.
int rule_line_index(uint8_t* o, const std::vector<PushLine>& lines) {
    if (nvid_of(o) != VID_DEPOT && nvid_of(o) != VID_WORKSHOP) return -1;
    PushLine rule;
    if (!building_line(o, rule)) return -1;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i)
        if (same_line(lines[i], rule)) return i;
    return -1;
}
int rule_line_index(uint8_t* o) { return rule_line_index(o, mission_push_lines()); }

// A building's line (the maintainer's request and decision of 2026-11-17). Since v0.2.12 a factory's
// exit line went the way building_line's walk chose at a switch - the branch nearest to the spur's way
// - and nothing could change it: a line drawn by hand to the other branch was the map maker's, not the
// factory's (no lights of its own, no capture at its end, the plan not waiting for a train on it). Now a
// line's end is dragged onto the track the map maker wants (line_drag, below), and a line is a building's
// own line when it is
//  - the line the editor makes for it where it stands (its rule line, as before 2026-11-17), or else
//  - a line through it: one that leaves a factory from the dead end it stands at (that rail point is the
//    line's begin - a line ending there pushes trains into the factory, which is no exit) or that runs
//    over a repair point's rail point (building_dot) anywhere on its way - a line drawn by hand or one
//    whose end was moved; on a line through several buildings the first one met from its begin,
// unless its panel says BUILDING'S: NO (PushLine::no_building, kept in the script). A building has one line:
// its rule line first, else the first line through it (the editor's order, which a save keeps). A line of
// two buildings' rule (one standing on the other's place) is neither's, as before. A line through a building
// is the building's even when a post stands at its end as if it owned it (owns): a factory's exit with its
// red light at the end has that shape - POLIGON's own, and every exit whose end was dragged with its light -,
// so the building comes first, as for a rule line, and the post has no line of its own (own_line leaves the
// buildings' lines out). What a line through a building does not change: the
// building's move, turn or deletion takes only its rule line (and the lights of it) - a line drawn or
// changed by the map maker is never erased by a building (the rule of 2026-11-14), its lights stay with
// it - and a building moved or placed where a line runs through it keeps that line and gets no second one.
// The runner gets the answer as push_of_x/y[] (edit_line_buildings): its OwnLine is the line of a
// factory's plan exit (PlanExit) and of the capture (CaptureTact).

// The rail point a building stands at: a factory's dead end (the begin of its rule line), a repair point's
// point of its leg (the middle of its rule line); null for none.
uint8_t* building_dot(uint8_t* o) {
    const float x = at<float>(o, O_X), y = at<float>(o, O_Y);
    if (nvid_of(o) == VID_DEPOT) {
        const float a = at<int>(o, O_DIRECTION) * 6.2831853f / 256;
        const float vx = std::sin(a), vy = -std::cos(a);
        uint8_t* end = point_near(x - vx * FACTORY_INSIDE, y - vy * FACTORY_INSIDE, 1, 40);
        return end && dot_links(end) == 1 ? end : nullptr;
    }
    if (nvid_of(o) == VID_WORKSHOP) return point_near(x, y, 2, 40);
    return nullptr;
}

bool owns(uint8_t* o, const PushLine& l);   // posts, below

// The building each of `lines` (the editor's, or a copy of them) is the own line of, null for none, as above.
std::vector<uint8_t*> line_buildings_now(const std::vector<PushLine>& lines) {
    std::vector<uint8_t*> out(lines.size(), nullptr);
    std::vector<uint8_t*> buildings;
    for_each_object([&](uint8_t* o) {
        if (removed(o)) return;
        if (nvid_of(o) == VID_DEPOT || nvid_of(o) == VID_WORKSHOP) buildings.push_back(o);
    });
    std::sort(buildings.begin(), buildings.end(), [](uint8_t* a, uint8_t* b) {   // ties by place, not the objects' order
        return at<float>(a, O_X) != at<float>(b, O_X) ? at<float>(a, O_X) < at<float>(b, O_X) : at<float>(a, O_Y) < at<float>(b, O_Y);
    });
    std::map<int, std::vector<uint8_t*>> rules;
    for (uint8_t* b : buildings)
        if (const int r = rule_line_index(b, lines); r >= 0) rules[r].push_back(b);
    std::set<uint8_t*> has_line;
    for (const auto& [r, of] : rules)
        if (of.size() == 1 && !lines[r].no_building) {
            out[r] = of[0];
            has_line.insert(of[0]);
        }
    std::vector<uint8_t*> dots;
    for (uint8_t* b : buildings) dots.push_back(building_dot(b));
    for (size_t i = 0; i < lines.size(); ++i) {
        if (out[i] || lines[i].no_building || rules.count(static_cast<int>(i))) continue;
        const Trace t = trace(lines[i]);
        if (t.error || t.path.size() < 2) continue;
        size_t best = SIZE_MAX;
        uint8_t* found = nullptr;
        for (size_t k = 0; k < buildings.size(); ++k) {
            if (!dots[k] || has_line.count(buildings[k])) continue;
            size_t at_point = SIZE_MAX;
            if (nvid_of(buildings[k]) == VID_DEPOT) {
                if (t.path.front() == dots[k]) at_point = 0;
            } else {
                const auto it = std::find(t.path.begin(), t.path.end(), dots[k]);
                if (it != t.path.end()) at_point = static_cast<size_t>(it - t.path.begin());
            }
            if (at_point < best) best = at_point, found = buildings[k];
        }
        if (found) {
            out[i] = found;
            has_line.insert(found);
        }
    }
    return out;
}

// The same, kept while the rail network, the lines and the buildings stay as they are: the overlay asks it
// for every line and post every frame, and an edit asks it for every post (own_line) - each answer a search
// of every line's way. A scope of RailMemo of its own keeps those searches; the answer is kept by the
// network's signature and a hash of the lines and of the buildings' places and directions, so any change of
// them is answered afresh.
std::vector<uint8_t*> line_buildings(const std::vector<PushLine>& lines) {
    const RailMemo memo;
    uint64_t h = 1469598103934665603ull;
    auto mix = [&](uint64_t v) { h = (h ^ v) * 1099511628211ull; };
    for (const PushLine& l : lines)
        for (int v : {l.bx, l.by, l.ex, l.ey, l.flag, l.no_building}) mix(static_cast<uint32_t>(v));
    for_each_object([&](uint8_t* o) {
        if (removed(o) || (nvid_of(o) != VID_DEPOT && nvid_of(o) != VID_WORKSHOP)) return;
        mix(reinterpret_cast<uintptr_t>(o));
        uint32_t bits[2];
        std::memcpy(&bits[0], o + O_X, 4);
        std::memcpy(&bits[1], o + O_Y, 4);
        mix(bits[0]);
        mix(bits[1]);
        mix(static_cast<uint32_t>(at<int>(o, O_DIRECTION)));
    });
    static std::map<std::pair<uint64_t, uint64_t>, std::vector<uint8_t*>> kept;   // (rails, lines and objects) -> answer
    const auto key = std::make_pair(g_rail_memo.signature, h);
    const auto found = kept.find(key);
    if (found != kept.end()) return found->second;
    if (kept.size() > 8) kept.clear();
    return kept[key] = line_buildings_now(lines);
}
std::vector<uint8_t*> line_buildings() { return line_buildings(mission_push_lines()); }

// The line of a factory or repair point (its index; none, or one), as above.
std::vector<int> lines_of(uint8_t* o) {
    std::vector<int> out;
    const std::vector<uint8_t*> of = line_buildings();
    for (size_t i = 0; i < of.size(); ++i)
        if (of[i] == o) out.push_back(static_cast<int>(i));
    return out;
}

// Its line when that is its rule line - the one its move, turn or deletion takes with its lights.
std::vector<int> rule_lines_of(uint8_t* o) {
    std::vector<int> out = lines_of(o);
    const int rule = out.empty() ? -1 : rule_line_index(o);
    out.erase(std::remove_if(out.begin(), out.end(), [&](int i) { return i != rule; }), out.end());
    return out;
}

// The building a line of the editor would be the own line of with its panel's BUILDING'S: YES (null: it runs
// through none, or it is a post's or another building's line) - the panel shows its row then.
uint8_t* line_building_candidate(int index) {
    std::vector<PushLine> lines = mission_push_lines();
    if (index < 0 || index >= static_cast<int>(lines.size())) return nullptr;
    lines[index].no_building = 0;
    return line_buildings(lines)[index];
}

// The posts of a factory or repair point (issue #14). The map keeps no tie between a post and a
// building - nothing in the engine has one (MAP_RULES 7) -, so the editor finds them the way the
// authors' maps place them: a line needs a post at each place its rule gives one (line_posts: red at
// its end for the trains that would enter against it, green at a begin that is joined on), and the
// post that stands as that light - the same colour, facing the same trains (its direction within one
// step of the place's), beside that line's track (its rail point on the line or within 90 px along the
// track past its ends), within 90 px of the place (192 of the missions' 196 posts are within 90 px of a
// line's end) and with no line of its own - is that line's. Each place has at most one post, the
// nearest; the places of every line take part, the editor's and the script's, and a post is a
// building's when the place it stands at is a place of that building's line (its editor line,
// building_traces - a line of the script is never a building's). So a post the player moved along its
// line toward the building and saved is known after a load without anything stored with the map, while a post that does not stand as a light the line needs - another colour, the other way,
// a second post at the same end, one placed or moved by the player elsewhere - is no building's and
// is never taken. Ties go by distance, then to the line that is no building's, then by the places'
// and posts' coordinates - never by the order of the objects, which a save and load can change.
// The map alone answers, in a session as after a save and load: nothing is remembered of whose a post
// was. (Until 2026-11-14 the editor also remembered the posts a building's line got and a building's
// post dragged or turned away, and a remembered post was its building's wherever it stood - but the
// history did not undo that memory, so after an undo a post could stay another building's, and a post
// recoloured, given a line of its own or dragged far away was still taken by the building's next move
// while the same map saved and loaded kept it: the second review of this fix.) Before 2026-11-12,
// after a load only a post within 30 px of the editor's own rule's place on the editor's own lines was
// the building's, so a mission's posts and posts moved and saved stayed when the building was moved or
// turned, and it got new ones: its lights twice.

constexpr float POST_OWN_REACH = 90;   // MAP_RULES 7: a post within 90 px of an end of its line

uint8_t* post_dot(uint8_t* o);   // posts, below
int own_line(uint8_t* o);
bool owns(uint8_t* o, const PushLine& l);

// The way of a building's line: the editor's (lines_of). A line of the script - a map without editor
// blocks, as the missions are when opened as they are - is never a building's: the editor cannot move or
// delete it, so it stays where it is with its posts, which still tell the trains it is there (the line
// acts in play whatever stands beside it, MAP_RULES 7), and the building gets a line and posts of its
// own. Until 2026-11-14 such a line was the building's, so the building's move or deletion took its
// posts and left the line bare - a one-way section nobody sees -, and after a short move the building had
// two lines' places (the second review). Saved under a new name a mission's lines become the editor's.
std::vector<Trace> building_traces(uint8_t* o) {
    std::vector<Trace> out;
    for (int i : lines_of(o)) out.push_back(trace(mission_push_lines()[i]));
    return out;
}

// The rail points a post of a line may stand beside: the line's own and those up to POST_OWN_REACH
// along the track past either end.
std::set<uint8_t*> line_reach(const Trace& t) {
    std::set<uint8_t*> out(t.path.begin(), t.path.end());
    if (t.error || t.path.empty()) return out;
    for (uint8_t* end : {t.path.front(), t.path.back()}) {
        std::vector<std::pair<uint8_t*, float>> open{{end, 0.0f}};
        std::map<uint8_t*, float> seen{{end, 0.0f}};
        while (!open.empty()) {
            const auto [d, gone] = open.back();
            open.pop_back();
            for (int k = 0; k < dot_links(d) && k < 6; ++k) {
                uint8_t* n = at<uint8_t*>(d, DOT_LINKS + k * DOT_LINK_SIZE);
                if (!n) continue;
                const float to = gone + std::hypot(dot_wx(n) - dot_wx(d), dot_wy(n) - dot_wy(d));
                if (to > POST_OWN_REACH) continue;
                const auto it = seen.find(n);
                if (it != seen.end() && it->second <= to) continue;
                seen[n] = to;
                out.insert(n);
                open.push_back({n, to});
            }
        }
    }
    return out;
}

// One answer of whose every post is (post_owners): `building` - the posts of a factory or repair
// point; `line` - the posts standing as a light another line needs (an entry's pair, any one-way
// section's). A post in neither is the player's own and is never taken by a building.
struct PostOwners {
    std::map<uint8_t*, uint8_t*> building;
    std::set<uint8_t*> line;
    std::map<uint8_t*, PushLine> line_of;   // the line of each post of `line`
    uint8_t* of(uint8_t* post) const {
        const auto it = building.find(post);
        return it != building.end() ? it->second : nullptr;
    }
};

// Whose every post is, as above.
PostOwners post_owners() {
    LARGE_INTEGER t0;
    QueryPerformanceCounter(&t0);
    RailMemo memo;   // one answer: every line's way and every post's rail point searched once (outside a scope nothing is kept)
    PostOwners out;
    struct Live {
        uint8_t* post;
        uint8_t* dot;
        float x, y;
    };
    std::vector<Live> posts;
    std::vector<uint8_t*> buildings;
    for_each_object([&](uint8_t* o) {
        if (removed(o)) return;
        if (nvid_of(o) == VID_DEPOT || nvid_of(o) == VID_WORKSHOP) buildings.push_back(o);
        else if (nvid_of(o) == VID_SEMAPHORE) posts.push_back({o, nullptr, at<float>(o, O_X), at<float>(o, O_Y)});   // its rail point when near a place
    });
    if (posts.empty()) return out;
    auto by_place = [](float ax, float ay, float bx, float by) { return ax != bx ? ax < bx : ay < by; };
    std::sort(buildings.begin(), buildings.end(), [&](uint8_t* a, uint8_t* b) {
        return by_place(at<float>(a, O_X), at<float>(a, O_Y), at<float>(b, O_X), at<float>(b, O_Y));
    });
    // every line once: its building (nullptr: none), its places and the rail points its posts may stand by
    struct Line {
        uint8_t* building;
        std::vector<Post> places;
        std::set<uint8_t*> reach;
        PushLine line;
    };
    std::vector<Line> lines;
    std::set<int> theirs;
    for (uint8_t* b : buildings) {   // a line through a building (not its rule line) has its lights as any line: they stay with it
        for (int i : rule_lines_of(b)) theirs.insert(i);
        for (int i : rule_lines_of(b)) {
            const Trace t = trace(mission_push_lines()[i]);
            lines.push_back({b, line_posts(t), line_reach(t), mission_push_lines()[i]});
        }
    }
    // the other lines; a line a post owns (its own, a pair's) has its lights already - those posts - and
    // no places for others: a post's line has a green place at its begin by the rule, which could
    // otherwise take a building's post moved near it away from the building
    std::set<uint8_t*> owners_of_lines;
    // Both lights of such a line are its: the post that owns it and any post standing at one of its places
    // (within 30 px, its colour, facing its trains) - the green at the begin of a red post's line (S's, the
    // authors' on a mission saved under a new name, a building's old line that is not its rule line) owns
    // nothing itself and was otherwise free for a building to claim or reuse, or for S to move.
    auto owned = [&](const PushLine& l, const Trace& t) {
        if (t.error || t.path.size() < 2) return false;
        bool any = false;
        for (const Live& p : posts)
            if (std::hypot(p.x - dot_wx(t.path.back()), p.y - dot_wy(t.path.back())) < POST_REACH + 10 && owns(p.post, l)) {
                owners_of_lines.insert(p.post);
                out.line_of[p.post] = l;
                any = true;
            }
        if (!any) return false;
        for (const Post& place : line_posts(t))
            for (const Live& p : posts)
                if (std::hypot(p.x - place.x, p.y - place.y) < 30 && red(p.post) == place.red &&
                    direction_gap(at<int>(p.post, O_DIRECTION), place.direction) <= 32 && !owners_of_lines.count(p.post)) {
                    owners_of_lines.insert(p.post);
                    out.line_of[p.post] = l;
                }
        return true;
    };
    for (int i = 0; i < static_cast<int>(mission_push_lines().size()); ++i)
        if (!theirs.count(i)) {
            const Trace t = trace(mission_push_lines()[i]);
            if (!owned(mission_push_lines()[i], t)) lines.push_back({nullptr, line_posts(t), line_reach(t), mission_push_lines()[i]});
        }
    for (const PushLine& l : mission_script_push_lines()) {
        const Trace t = trace(l);
        if (!owned(l, t)) lines.push_back({nullptr, line_posts(t), line_reach(t), l});   // the script's: never a building's
    }
    for (uint8_t* p : owners_of_lines) out.line.insert(p);   // another line's lights: never a building's
    struct Place {
        size_t line;
        Post post;
        bool filled;
    };
    std::vector<Place> places;
    for (size_t i = 0; i < lines.size(); ++i)
        for (const Post& p : lines[i].places) places.push_back({i, p, false});
    std::set<uint8_t*> done(owners_of_lines.begin(), owners_of_lines.end());
    // every post that stands as a light a line needs, the nearest first
    struct Pair {
        float d;
        size_t place;
        size_t post;
    };
    std::vector<Pair> pairs;
    for (size_t k = 0; k < posts.size(); ++k) {
        Live& p = posts[k];
        if (done.count(p.post)) continue;
        const bool is_red = red(p.post);
        const int dir = at<int>(p.post, O_DIRECTION);
        bool own_checked = false, has_own = false, dot_checked = false;
        for (size_t i = 0; i < places.size(); ++i) {
            const Place& place = places[i];
            if (place.filled || place.post.red != is_red || direction_gap(dir, place.post.direction) > 32) continue;
            const float d = std::hypot(p.x - place.post.x, p.y - place.post.y);
            if (d >= POST_OWN_REACH) continue;
            if (!dot_checked) p.dot = post_dot(p.post), dot_checked = true;   // asked only of a post near a place: it is a search
            if (!p.dot || !lines[place.line].reach.count(p.dot)) continue;
            if (!own_checked) has_own = own_line(p.post) >= 0, own_checked = true;   // a post with a line of its own: the player's signal
            if (has_own) break;
            pairs.push_back({d, i, k});
        }
    }
    std::sort(pairs.begin(), pairs.end(), [&](const Pair& a, const Pair& b) {
        if (a.d != b.d) return a.d < b.d;
        const bool an = lines[places[a.place].line].building == nullptr, bn = lines[places[b.place].line].building == nullptr;
        if (an != bn) return an;   // a tie: the line that is no building's
        const Post& pa = places[a.place].post;
        const Post& pb = places[b.place].post;
        if (pa.x != pb.x || pa.y != pb.y) return by_place(pa.x, pa.y, pb.x, pb.y);
        uint8_t* ba = lines[places[a.place].line].building;   // one line, two buildings' (a copy set on along the spur)
        uint8_t* bb = lines[places[b.place].line].building;
        if (ba && bb && ba != bb && (at<float>(ba, O_X) != at<float>(bb, O_X) || at<float>(ba, O_Y) != at<float>(bb, O_Y)))
            return by_place(at<float>(ba, O_X), at<float>(ba, O_Y), at<float>(bb, O_X), at<float>(bb, O_Y));
        return by_place(posts[a.post].x, posts[a.post].y, posts[b.post].x, posts[b.post].y);
    });
    for (const Pair& pair : pairs) {
        Place& place = places[pair.place];
        uint8_t* post = posts[pair.post].post;
        if (place.filled || done.count(post)) continue;
        place.filled = true;
        done.insert(post);
        if (uint8_t* b = lines[place.line].building) out.building[post] = b;
        else out.line.insert(post), out.line_of[post] = lines[place.line].line;
    }
    if (g_test) {
        LARGE_INTEGER t1, f;
        QueryPerformanceCounter(&t1);
        QueryPerformanceFrequency(&f);
        patch::log("edit test: post owners - %u posts, %u lines, %u places in %.2f ms", static_cast<unsigned>(posts.size()),
                   static_cast<unsigned>(lines.size()), static_cast<unsigned>(places.size()),
                   1000.0 * static_cast<double>(t1.QuadPart - t0.QuadPart) / static_cast<double>(f.QuadPart));
    }
    return out;
}

// The posts S or an entry's line (put_posts without as_light) may not move: a building's light, and a
// light of another line than `for_line` (the line being given its posts: its own lights are reused).
std::set<uint8_t*> not_reusable(const PushLine* for_line) {
    std::set<uint8_t*> out;
    const PostOwners owners = post_owners();
    for (const auto& [post, b] : owners.building) out.insert(post);
    for (const auto& [post, l] : owners.line_of)
        if (!for_line || !same_line(l, *for_line)) out.insert(post);
    return out;
}

// The building of a post, when it still stands.
uint8_t* post_owner(uint8_t* post) {
    if (!post || removed(post) || nvid_of(post) != VID_SEMAPHORE) return nullptr;
    return post_owners().of(post);
}

// The posts that a building other than `o` or another line has (live ones): a building neither takes
// nor reuses them.
std::vector<uint8_t*> posts_of_others(uint8_t* o, const PostOwners& owners) {
    std::vector<uint8_t*> out(owners.line.begin(), owners.line.end());
    for (const auto& [post, b] : owners.building)
        if (b != o) out.push_back(post);
    return out;
}

// Takes a building's posts into `posts` (to delete) and its lines of the editor away; true when lines
// went. Its posts are those post_owners gives it (`owners`: one answer for a step that takes several
// buildings), never more than its lines need. A line of the script (a map without editor blocks) is
// not the editor's to take: it stays.
bool take_building_lines(uint8_t* o, std::vector<uint8_t*>& posts, const PostOwners* owners) {
    if (!o || (nvid_of(o) != VID_DEPOT && nvid_of(o) != VID_WORKSHOP)) return false;
    if (!mission_managed()) return false;   // lines the editor does not save: none is taken, nor a post (give_building_line)
    std::vector<int> own = rule_lines_of(o);   // a line through it (not its rule line) stays, with its lights
    const PostOwners mine = owners ? PostOwners() : post_owners();
    const PostOwners& all = owners ? *owners : mine;
    const size_t first = posts.size();
    for (const auto& [post, b] : all.building)
        if (b == o && std::find(posts.begin(), posts.end(), post) == posts.end()) posts.push_back(post);
    if (posts.size() > first)
        patch::log("edit: VID %d at %.0f,%.0f takes %u semaphores with it", nvid_of(o), at<float>(o, O_X), at<float>(o, O_Y),
                   static_cast<unsigned>(posts.size() - first));
    if (own.empty()) return false;
    std::vector<PushLine>& lines = mission_push_lines();
    for (auto it = own.rbegin(); it != own.rend(); ++it) lines.erase(lines.begin() + *it);
    g_push_selected = -1;
    return true;
}

// The buildings among `chosen` (a deletion) take their lines and posts, from one answer of whose the
// posts are - asked once, not once a building (that was a step's cost growing with the square of the
// buildings deleted at once).
bool take_buildings_lines(const std::vector<uint8_t*>& chosen, std::vector<uint8_t*>& posts) {
    const bool any = std::any_of(chosen.begin(), chosen.end(), [](uint8_t* o) { return nvid_of(o) == VID_DEPOT || nvid_of(o) == VID_WORKSHOP; });
    if (!any) return false;
    const PostOwners owners = post_owners();
    bool changed = false;
    for (uint8_t* o : chosen) changed |= take_building_lines(o, posts, &owners);
    return changed;
}

// ---- what goes with deleted rails (delete_objects) ----

// Every line, the editor's then the script's, as it is now: the screen points of the rail points its
// two ends take (SetPushLine: the nearest ones), or none when it has no way (-1).
std::vector<POINT> lines_ok() {
    std::vector<POINT> out;
    auto add = [&](const PushLine& l) {
        const Trace t = trace(l);
        out.push_back(t.error || t.path.empty() ? POINT{-1, -1} : dot_screen(t.path.front()));
        out.push_back(t.error || t.path.empty() ? POINT{-1, -1} : dot_screen(t.path.back()));
    };
    for (const PushLine& l : mission_push_lines()) add(l);
    for (const PushLine& l : mission_script_push_lines()) add(l);
    return out;
}

// After the rails went: the editor's lines that had a way and now have none, or an end whose rail
// point went (the nearest point now is another - the line would jump onto other track), are deleted;
// the script's are counted in `script` (it is not the editor's to change).
unsigned remove_broken_lines(const std::vector<POINT>& before, unsigned& script) {
    const std::vector<POINT> now = lines_ok();
    auto broken = [&](size_t i) {
        if (2 * i + 1 >= before.size() || before[2 * i].x == -1) return false;
        for (size_t k = 2 * i; k <= 2 * i + 1; ++k)
            if (now[k].x == -1 || std::abs(now[k].x - before[k].x) > 4 || std::abs(now[k].y - before[k].y) > 4) return true;
        return false;
    };
    std::vector<PushLine>& lines = mission_push_lines();
    const size_t n = lines.size();
    unsigned gone = 0;
    for (size_t i = n; i-- > 0;)
        if (broken(i)) {
            lines.erase(lines.begin() + i);
            ++gone;
        }
    for (size_t i = 0; i < mission_script_push_lines().size(); ++i)
        if (broken(n + i)) ++script;
    if (gone) g_push_selected = -1;
    return gone;
}

// What stands on the rails of `objects`: the train cars with an end on one of their links join them
// (counted in `cars`), the money crates on one of their points are candidates (crate_left).
void track_goes(std::vector<uint8_t*>& objects, unsigned& cars, std::vector<uint8_t*>& crates) {
    std::vector<std::pair<uint8_t*, uint8_t*>> links;   // the rails' own links
    std::vector<uint8_t*> points;
    for (uint8_t* o : objects)
        if (class_of(o) == B_RAIL && rail_node(o, 0) && rail_node(o, 1)) {
            links.push_back({rail_node(o, 0), rail_node(o, 1)});
            points.push_back(rail_node(o, 0));
            points.push_back(rail_node(o, 1));
        }
    auto on = [&](uint8_t* pos) {
        uint8_t* a = at<uint8_t*>(pos, POS_DOT);
        uint8_t* b = pos_target(pos);
        for (const auto& l : links)
            if ((a == l.first && b == l.second) || (a == l.second && b == l.first)) return true;
        return false;
    };
    for (uint8_t* c : all_cars())
        if ((on(c + E_FRONT_DOT) || on(c + E_REAR_DOT)) && std::find(objects.begin(), objects.end(), c) == objects.end()) {
            objects.push_back(c);
            ++cars;
        }
    for_each_object([&](uint8_t* o) {
        if (nvid_of(o) != VID_CRATE || removed(o)) return;
        for (uint8_t* d : points)
            if (std::hypot(dot_wx(d) - at<float>(o, O_X), dot_wy(d) - at<float>(o, O_Y)) < 6) {
                crates.push_back(o);
                return;
            }
    });
}

// A crate whose rail point went with the rails.
bool crate_left(uint8_t* crate) { return !point_near(at<float>(crate, O_X), at<float>(crate, O_Y), 1, 6); }

// ---- posts: the way they face and their own line ----
//
// A post beside a track is for the trains of one way along it. The trains of the other way get a
// post turned round: R, E, the wheel and the panel's other way turn it round and put it across the
// track, as far from it as it stood, so it stays to the right of its trains. A post with no track
// within 70 px turns as any object, a step of its eight directions.
//
// Its own line is a push line ending at its rail point, as the missions' posts have theirs
// (MAP_RULES.md 7, measured on the 188 posts of the 20 missions and their scripts' lines): a red post
// at the end of a line coming from behind it - the trains it faces would enter there against it, so
// they stop at the post (107 of the 124 red posts); a green one at the end of a line coming from
// the trains it faces - they run along it, pushed, and leave it at the post (29 of the 61 green; 26
// more at the begin of a line going on). Both lines have push_flag 1 (85 of the red posts' lines). So a pair at a level entry -
// green facing the edge for the trains coming in, red facing in for those going out - owns ONE line,
// the missions' entry: from past the edge to the pair, trains pushed in, none out. A line is a post's
// own by that shape alone (owns), of any length, so the script needs no mark for it and a pair shares
// one; the line of a factory or a repair point is never a post's. A post placed by hand gets its line
// at once (70 px), unless it owns one already or stands within 40 px of an end of a line no post
// owns (S's, a building's, the script's); turning it round, recolouring it (T) or moving it makes it
// again - a line another post owns too stays, the post gets a line of its own beside it -, deleting
// it deletes it unless another post owns it, each in the post's step of the history. L / Shift+L
// give the selected post its line green / red, the panel's LINE row takes it away.

// The ways of the screen, as the trains a post is for go: a post points at them, so they go the
// other way. 0 is up the screen, then clockwise.
const char* const WAY_KEYS[8] = {"WayUp", "WayUpRight", "WayRight", "WayDownRight", "WayDown", "WayDownLeft", "WayLeft", "WayUpLeft"};
const char* const WAY_NAMES[8] = {"up", "up and right", "right", "down and right", "down", "down and left", "left", "up and left"};
const char* const WAY_CAPS_KEYS[8] = {"CtxWayUp", "CtxWayUpRight", "CtxWayRight", "CtxWayDownRight",
                                      "CtxWayDown", "CtxWayDownLeft", "CtxWayLeft", "CtxWayUpLeft"};
const char* const WAY_CAPS[8] = {"GOING UP", "UP AND RIGHT", "GOING RIGHT", "DOWN AND RIGHT",
                                 "GOING DOWN", "DOWN AND LEFT", "GOING LEFT", "UP AND LEFT"};
int trains_way(int direction) { return ((direction + 128 + 16) & 255) / 32; }   // of the trains a post faces
const char* way_name(int direction) { return ui_text(WAY_KEYS[trains_way(direction)], WAY_NAMES[trains_way(direction)]); }

// The rail point of the track a post standing at (x, y) facing `direction` is beside: its trains pass
// it on their right, so that track is on the post's other side - the point nearest to where it would
// be 24 px away (a junction has other track as near), within 50 px of it and 70 of the post.
uint8_t* post_dot_at(float x, float y, int direction) {
    float fx, fy;
    facing_of(direction, fx, fy);
    uint8_t* d = point_near(x - fy * POST_SIDE, y + fx * POST_SIDE, 1, 50);
    return d && std::hypot(dot_wx(d) - x, dot_wy(d) - y) < POST_REACH ? d : nullptr;
}

uint8_t* post_dot(uint8_t* o) { return post_dot_at(at<float>(o, O_X), at<float>(o, O_Y), at<int>(o, O_DIRECTION)); }
bool post_on_track(uint8_t* o) { return o && nvid_of(o) == VID_SEMAPHORE && post_dot(o); }

// The line of a post standing at (x, y) facing `direction`, green or red: 70 px along the track
// to its rail point - from the trains it faces (green), from behind it (red); false without track.
bool post_line_at(float x, float y, int direction, bool is_red, PushLine& line) {
    uint8_t* d = post_dot_at(x, y, direction);
    if (!d) return false;
    float fx, fy;
    facing_of(direction, fx, fy);
    uint8_t* from = is_red ? walk(d, -fx, -fy, POST_LINE) : walk(d, fx, fy, POST_LINE);
    if (from == d) return false;
    const POINT p = dot_screen(d), q = dot_screen(from);
    line = PushLine{q.x, q.y, p.x, p.y, 1};
    return !trace(line).error;
}

bool post_line_for(uint8_t* o, bool is_red, PushLine& line) {
    return post_line_at(at<float>(o, O_X), at<float>(o, O_Y), at<int>(o, O_DIRECTION), is_red, line);
}

bool same_line(const PushLine& a, const PushLine& b) {
    return a.flag == b.flag && std::abs(a.bx - b.bx) <= 2 && std::abs(a.by - b.by) <= 2 && std::abs(a.ex - b.ex) <= 2 &&
           std::abs(a.ey - b.ey) <= 2;
}

// The lines of the factories and repair points of the map (never a post's own).
std::set<int> building_lines() {
    std::set<int> out;
    const std::vector<uint8_t*> of = line_buildings();
    for (size_t i = 0; i < of.size(); ++i)
        if (of[i]) out.insert(static_cast<int>(i));
    return out;
}

// A line is a post's own when it ends at the post's rail point coming from the side its colour
// says: from behind a red post, from the trains a green one faces.
bool owns(uint8_t* o, const PushLine& l) {
    if (!o || removed(o) || nvid_of(o) != VID_SEMAPHORE) return false;
    uint8_t* d = post_dot(o);
    if (!d) return false;
    const POINT p = dot_screen(d);
    if (std::abs(l.ex - p.x) > 3 || std::abs(l.ey - p.y) > 3) return false;
    const Trace t = trace(l);
    if (t.error || t.path.size() < 2 || t.path.back() != d) return false;
    uint8_t* prev = t.path[t.path.size() - 2];
    float fx, fy;
    facing_of(at<int>(o, O_DIRECTION), fx, fy);
    const float along = (dot_wx(d) - dot_wx(prev)) * fx + (dot_wy(d) - dot_wy(prev)) * fy;   // its last link, the way it runs
    return red(o) ? along > 0 : along < 0;
}

// The post's own line among the editor's (its index), -1 for none.
int own_line(uint8_t* o) {
    if (!o || nvid_of(o) != VID_SEMAPHORE || !post_dot(o)) return -1;
    const std::vector<PushLine>& lines = mission_push_lines();
    std::set<int> buildings;
    bool known = false;
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        if (!owns(o, lines[i])) continue;
        if (!known) buildings = building_lines(), known = true;
        if (!buildings.count(i)) return i;
    }
    return -1;
}

// Another post than `o` (and those of `but`) that owns line `index`.
bool owned_by_other(int index, uint8_t* o, const std::vector<uint8_t*>& but = {}) {
    const std::vector<PushLine>& lines = mission_push_lines();
    if (index < 0 || index >= static_cast<int>(lines.size())) return false;
    bool found = false;
    for_each_object([&](uint8_t* p) {
        if (!found && p != o && std::find(but.begin(), but.end(), p) == but.end() && owns(p, lines[index])) found = true;
    });
    return found;
}

// The index of a line of the editor's equal to `l`, -1 for none.
int find_line(const PushLine& l) {
    const std::vector<PushLine>& lines = mission_push_lines();
    for (int i = 0; i < static_cast<int>(lines.size()); ++i)
        if (same_line(lines[i], l)) return i;
    return -1;
}

// A post at (x, y) facing `direction` within 40 px of an end of a line no post owns - the script's,
// or one of the editor's (S, a factory's, a repair point's).
bool at_line_end(float x, float y, int direction) {
    uint8_t* d = post_dot_at(x, y, direction);
    if (!d) return false;
    const POINT p = dot_screen(d);
    auto near_end = [&](const PushLine& l) {
        return std::hypot(static_cast<float>(l.bx - p.x), static_cast<float>(l.by - p.y)) < 40 ||
               std::hypot(static_cast<float>(l.ex - p.x), static_cast<float>(l.ey - p.y)) < 40;
    };
    const std::vector<PushLine>& lines = mission_push_lines();
    for (int i = 0; i < static_cast<int>(lines.size()); ++i)
        if (near_end(lines[i]) && !owned_by_other(i, nullptr)) return true;
    for (const PushLine& l : mission_script_push_lines())
        if (near_end(l)) return true;
    return false;
}

// After a change of a post: its own line - `index` before the change, -1 for none - made again for
// the post as it is now. A line another post owns too stays as it is (and the post gets a line of its
// own beside it, unless that is there already); otherwise it is replaced, or goes with the post or
// when there is no way for it now.
void remake_own_line(uint8_t* o, int index) {
    std::vector<PushLine>& lines = mission_push_lines();
    if (index < 0 || index >= static_cast<int>(lines.size())) return;
    PushLine l;
    const bool now = !removed(o) && post_line_for(o, red(o), l);
    const bool shared = owned_by_other(index, o);
    if (now && own_line(o) >= 0) {   // it owns a line where it is now (a pair's)
        if (!shared && own_line(o) != index) lines.erase(lines.begin() + index);
    } else if (shared) {
        if (now && find_line(l) < 0) lines.push_back(l);
    } else if (now && find_line(l) < 0) {
        lines[index] = l;
    } else {
        lines.erase(lines.begin() + index);
    }
    g_push_selected = -1;
}

// The push lines into the last step of the history: they were `before`.
void lines_into_step(const std::vector<PushLine>& before) {
    Operation& op = g_undo.back();
    if (!op.lines) {
        op.lines = true;
        op.lines_before = before;
    }
    op.lines_after = mission_push_lines();
}

// What a red post shows on the map for its line: the line itself lies behind it (the engine's way, as
// the missions have it), but its trains stop at the post coming from in front of it - so it is drawn
// there, from 35 px toward them to the post, red, with a stop bar at the post.
bool red_indicator_at(float x, float y, int direction, PushLine& out) {
    uint8_t* d = post_dot_at(x, y, direction);
    if (!d) return false;
    float fx, fy;
    facing_of(direction, fx, fy);
    uint8_t* from = walk(d, fx, fy, POST_LINE / 2);
    if (from == d) return false;
    const POINT p = dot_screen(d), q = dot_screen(from);
    out = PushLine{q.x, q.y, p.x, p.y, 1};
    return true;
}

bool red_indicator(uint8_t* o, PushLine& out) {
    return red_indicator_at(at<float>(o, O_X), at<float>(o, O_Y), at<int>(o, O_DIRECTION), out);
}

// What a post's line does, for the messages: lets its trains in, keeps them out, or none.
const char* post_line_text(uint8_t* o) {
    if (own_line(o) < 0) return ui_text("PostNoLine", "no line of its own");
    return red(o) ? ui_text("PostKeepsOut", "its line keeps them out") : ui_text("PostLetsIn", "its line lets them in");
}

// A post just placed (the last step of the history is its placing): its own line into that step,
// unless it owns one already (the other post of a pair has made it), stands at an end of a line no
// post owns or the map's script has no editor blocks.
void give_post_line(uint8_t* o) {
    PushLine l;
    if (!mission_managed() || own_line(o) >= 0 || at_line_end(at<float>(o, O_X), at<float>(o, O_Y), at<int>(o, O_DIRECTION)) ||
        !post_line_for(o, red(o), l) || find_line(l) >= 0)
        return;
    const std::vector<PushLine> before = mission_push_lines();
    mission_push_lines().push_back(l);
    lines_into_step(before);
}

// The posts' own lines among `objects` (being deleted) that no other post owns, from the last.
std::vector<int> lines_going_with(const std::vector<uint8_t*>& objects) {
    std::vector<int> out;
    for (uint8_t* o : objects) {
        const int i = own_line(o);
        if (i >= 0 && std::find(out.begin(), out.end(), i) == out.end() && !owned_by_other(i, o, objects)) out.push_back(i);
    }
    std::sort(out.rbegin(), out.rend());
    return out;
}

// L / Shift+L, the panel's LINE: the selected post's own line, green (it lets its trains in) or red
// (it keeps them out) - the post takes that colour -, or none.
void post_line(bool against, bool none = false) {
    if (g_selection.empty() || nvid_of(g_selection[0]) != VID_SEMAPHORE) {
        MESSAGE("MsgLSelect", "L: select a semaphore first");
        return;
    }
    if (!push_lines_editable()) return;
    uint8_t* o = g_selection[0];
    if (!post_dot(o)) {
        MESSAGE("MsgLNoTrack", "L: the semaphore has no track beside it");
        return;
    }
    PushLine line{};
    if (!none && !post_line_at(at<float>(o, O_X), at<float>(o, O_Y), at<int>(o, O_DIRECTION), against, line)) {
        MESSAGE("MsgLNoWay", "L: no track the way its trains go");
        return;
    }
    const int own = own_line(o);
    if (none && own < 0) return;
    const std::vector<PushLine> lines_before = mission_push_lines();
    const std::vector<State> before = states({o});
    std::vector<PushLine>& lines = mission_push_lines();
    if (none) lines.erase(lines.begin() + own);
    else if (own >= 0 && !owned_by_other(own, o)) lines[own] = line;
    else if (find_line(line) < 0) lines.push_back(line);
    if (!none && red(o) != against) set_red(o, against);
    commit({"OpSemaphoreLine", "semaphore line"}, {o}, before);
    lines_into_step(lines_before);
    if (none) MESSAGE("MsgLNone", "the semaphore has no line of its own now");
    else MESSAGE("MsgLLine", "%s at the semaphore, which is %s", line_effect(line, false).c_str(),
                 against ? ui_text("WordRed", "red") : ui_text("WordGreen", "green"));
}

void turn_post(uint8_t* o) {
    uint8_t* d = post_dot(o);
    float fx, fy, tx, ty;
    facing_of(at<int>(o, O_DIRECTION), fx, fy);
    track_way(d, fx, fy, tx, ty);
    // to the right of the trains of the other way (going (tx, ty)), as far from the track as it stood
    const float x = at<float>(o, O_X), y = at<float>(o, O_Y);
    const float away = (std::max)(16.0f, (std::min)(40.0f, std::hypot(x - dot_wx(d), y - dot_wy(d))));
    const float nx = dot_wx(d) - ty * away, ny = dot_wy(d) + tx * away;
    const std::vector<State> before = states({o});
    const std::vector<PushLine> lines_before = mission_push_lines();
    const int own = own_line(o);
    const float lift = at<float>(o, O_Z) - ground_z(vid_of(o), x, y);
    reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, nx, ny, ground_z(vid_of(o), nx, ny) + lift);
    set_direction(o, (at<int>(o, O_DIRECTION) + 128) & 255);
    remake_own_line(o, own);
    commit({"OpTurn", "turn"}, {o}, before);
    if (own >= 0) lines_into_step(lines_before);
    MESSAGE("MsgPostTurned", "semaphore turned round: now for the trains going %s, %s", way_name(at<int>(o, O_DIRECTION)),
            post_line_text(o));
}

// After a factory or repair point is placed or moved (the last step of the history is its change):
// its line and posts, into that step.
// On a map whose lines the editor does not save - a mission opened as it is, a script without editor blocks
// - a building gets no line and no posts, as a post gets no line there (give_post_line): a save under the same
// name would drop the line and keep the posts, so in play the building would have no push line and stray
// lights beside its old ones; the building's move, turn or deletion takes nothing either (take_building_lines).
// Saved under a new name the mission's lines become the editor's. Until 2026-11-14 every move or turn of a
// building there made a new line and posts beside the script's (the third review).
void give_building_line(uint8_t* o) {
    if (!mission_managed()) return;
    // a line runs through it where it stands now (a factory's exit drawn to another branch, a hand line over
    // a repair point's track): that is its line ("A building's line"), it gets no second one
    if (const std::vector<int> through = lines_of(o); !through.empty() && through[0] != rule_line_index(o)) {
        const PushLine& l = mission_push_lines()[through[0]];
        MESSAGE("MsgBuildingLineThrough", "%s at %.0f,%.0f direction %d keeps the push line %d,%d -> %d,%d that runs through it as its own",
                nvid_of(o) == VID_DEPOT ? ui_text("WordFactory", "factory") : ui_text("WordRepairPoint", "repair point"),
                at<float>(o, O_X), at<float>(o, O_Y), at<int>(o, O_DIRECTION), l.bx, l.by, l.ex, l.ey);
        return;
    }
    PushLine line;
    if (!building_line(o, line)) return;
    const Trace t = trace(line);
    if (t.error) return;
    Operation& op = g_undo.back();
    if (!op.lines) {
        op.lines = true;
        op.lines_before = mission_push_lines();
    }
    // the posts another building or another line has, found before the new line is there - the same
    // answer as take_building_lines'; a post near a place is reused only when it stands as that light
    const std::vector<uint8_t*> others = posts_of_others(o, post_owners());
    if (find_line(line) < 0) mission_push_lines().push_back(line);   // an equal line there (drawn by hand, or turned to match) is its line - not a copy beside it
    op.lines_after = mission_push_lines();
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    put_posts(line_posts(t), objects, before, others, true);
    for (size_t i = 0; i < objects.size(); ++i) op.changes.push_back({objects[i], before[i], state_of(objects[i])});
    MESSAGE("MsgBuildingLine", "%s at %.0f,%.0f direction %d with its push line %d,%d -> %d,%d and %u semaphores",
            nvid_of(o) == VID_DEPOT ? ui_text("WordFactory", "factory") : ui_text("WordRepairPoint", "repair point"),
            at<float>(o, O_X), at<float>(o, O_Y),
            at<int>(o, O_DIRECTION), line.bx, line.by, line.ex, line.ey, static_cast<unsigned>(objects.size()));
}
// Every stroke and drag ends - the button let go, the window or the capture lost, the tool changed:
// each is one step of the history as it stands; the brush's repeat timer stops.
HWND g_window = nullptr;   // the window of the timer

// ---- the Delete tool's sweep ----
//
// While the left button is held in the Delete tool every object the cursor passes over goes, as the
// click takes one: the object under the cursor (pick: the smallest, rails only when nothing else is
// there), with its group (a fort's guns), Shift on a rail its section, a car alone. The path between
// two mouse messages is walked in steps of a few px, so a quick move leaves nothing out; under the bar,
// a panel or the rows nothing goes, and the sweep goes on where the cursor comes out. Each deletion is a
// step of delete_objects (the beds, the cars and crates on the track, the push lines, the arrivals with
// it); when the button is let go the steps of the sweep become one step of the history (merge_steps).

struct Sweep {
    bool active = false;
    POINT last = {};     // the cursor's last point (logical px)
    bool gap = false;    // over the bar or the rows: the next point starts anew
    unsigned steps = 0;  // the steps of the history it made
    unsigned objects = 0;
};
Sweep g_sweep;

// The last `n` steps of the history as one (`what`): each object its first state before and its last
// after, the push lines, arrivals, factories and start trains from the first step that changed them to
// the last.
void merge_steps(unsigned n, const UiText& what) {
    if (n < 2 || g_undo.size() < n) return;
    Operation merged{what, {}, {}, false, {}, {}};
    std::map<uint8_t*, size_t> index;
    for (size_t k = g_undo.size() - n; k < g_undo.size(); ++k) {
        const Operation& op = g_undo[k];
        for (const Change& c : op.changes) {
            const auto it = index.find(c.object);
            if (it == index.end()) {
                index[c.object] = merged.changes.size();
                merged.changes.push_back(c);
            } else {
                merged.changes[it->second].after = c.after;
            }
        }
        for (const GridChange& g : op.grid) merged.grid.push_back(g);
        if (op.lines) {
            if (!merged.lines) merged.lines_before = op.lines_before;
            merged.lines = true;
            merged.lines_after = op.lines_after;
        }
        if (op.arrivals) {
            if (!merged.arrivals) merged.arrivals_before = op.arrivals_before;
            merged.arrivals = true;
            merged.arrivals_after = op.arrivals_after;
        }
        if (op.factories) {
            if (!merged.factories) merged.factories_before = op.factories_before;
            merged.factories = true;
            merged.factories_after = op.factories_after;
        }
        if (op.start) {
            if (!merged.start) merged.start_before = op.start_before;
            merged.start = true;
            merged.start_after = op.start_after;
        }
        if (op.settings_before) {
            if (!merged.settings_before) merged.settings_before = op.settings_before;
            merged.settings_after = op.settings_after;
        }
    }
    g_undo.resize(g_undo.size() - n);
    g_undo.push_back(merged);
}

// ---- the Delete tool's filter ----
//
// A suggestion of paulevs on the Discord (2026-11): "with a filter you will be able to remove specific VID
// types (rails, bushes, enemies, etc)". The Delete tool's row: TAKES: ALL (as before) / THIS KIND (one VID:
// Alt+click on an object takes its kind, as a pipette; chosen with no kind yet, the first object clicked
// gives it) / RAILS / PLANTS, DECOR / BUILDINGS / UNITS, TRAINS / EFFECTS, and ARMY: ALL / OURS / ENEMY /
// NEUTRAL / PIRATES - the two together (the enemy's units). The click, the sweep and the circle under the
// cursor take only what the filter lets through (pick's `accept`): what it leaves out is passed over as if
// it were not there. A gun or a piece is judged by its host, which it goes with. The kinds:
//  - RAILS: the rails (their beds go with them); Shift+click a section, as before;
//  - UNITS, TRAINS: the cars of the trains, the units, robots, creatures, flyers, the balloon, the mines
//    and money crates (the game's units), the guns;
//  - BUILDINGS: the game's buildings (the factory, the repair point, the fort, the mining plant) and the
//    other hosts of guns or pieces (the citadel, Charybdis, the crusher, Scylla);
//  - EFFECTS: the palette's group EFFECTS (generators, fire, smoke, the regions), every region and the flat
//    light spots;
//  - PLANTS, DECOR: all the rest - plants, trees, stones, the lands' decorations, the decals, the posts.
// An army is asked only of what has one in play (the units, the cars, the buildings and hosts, the guns):
// with an army chosen the rails, plants and effects are left alone.
enum class DelKind { All, ThisKind, Rails, Decor, Buildings, Units, Effects };
DelKind g_del_kind = DelKind::All;
int g_del_vid = 0;     // THIS KIND's VID, 0 none yet
int g_del_army = -1;   // -1 any army

bool effect_vid(int nvid) {
    static std::vector<int> effects;
    static bool loaded = false;
    if (!loaded) {
        loaded = true;
        effects = panel_group_nvids("GroupEffects");
    }
    return std::find(effects.begin(), effects.end(), nvid) != effects.end();
}

bool has_army(uint8_t* o) {
    const int c = class_of(o), nvid = nvid_of(o);
    return is_car(o) || is_unit_class(c) || is_gun(nvid) || !sockets_of(nvid, 0).empty() || !pieces_of_kind(nvid, 0).empty();
}

DelKind kind_of(uint8_t* o) {
    const int c = class_of(o), nvid = nvid_of(o);
    if (c == B_RAIL) return DelKind::Rails;
    if (c == B_BUILDING || c == B_DEPO || !sockets_of(nvid, 0).empty() || !pieces_of_kind(nvid, 0).empty()) return DelKind::Buildings;
    if (is_car(o) || is_unit_class(c) || is_gun(nvid)) return DelKind::Units;
    uint8_t* v = vid_of(o);
    const bool glow = (at<uint32_t>(v, V_FLAGS) & VID_SCREEN) && at<float>(v, V_SIZE_Z) <= 1;
    if (is_region(o) || glow || effect_vid(nvid)) return DelKind::Effects;
    return DelKind::Decor;
}

// What the filter lets the Delete tool take (pick's accept).
bool delete_takes(uint8_t* o) {
    if (g_del_army >= 0 && (!has_army(o) || army_of(o) != g_del_army)) return false;
    switch (g_del_kind) {
    case DelKind::All: return true;
    case DelKind::ThisKind: return !g_del_vid || nvid_of(o) == g_del_vid;   // none yet: the first click gives it
    default: return kind_of(o) == g_del_kind;
    }
}

bool delete_filtered() { return g_del_kind != DelKind::All || g_del_army >= 0; }
PickFilter delete_filter() { return delete_filtered() ? delete_takes : nullptr; }

UiText del_kind_word(DelKind k) {
    switch (k) {
    case DelKind::Rails: return {"WordDelRails", "rails"};
    case DelKind::Decor: return {"WordDelDecor", "plants and decorations"};
    case DelKind::Buildings: return {"WordDelBuildings", "buildings"};
    case DelKind::Units: return {"WordDelUnits", "units and trains"};
    case DelKind::Effects: return {"WordDelEffects", "effects"};
    default: return {"WordDelAll", "everything"};
    }
}

// The filter in words, for the status line and the messages: "rails", "VID 936 (Round bush)", "units and trains of the enemy".
std::string delete_filter_text() {
    std::string kind;
    if (g_del_kind == DelKind::ThisKind && g_del_vid) {
        const char* name = object_name(g_del_vid);
        kind = name ? ui_printf(ui_format("WordDelVid", "VID %d (%s)"), g_del_vid, name) : ui_printf("VID %d", g_del_vid);
    } else if (g_del_kind == DelKind::ThisKind) {
        kind = ui_text("WordDelNoKind", "this kind - Alt+click an object to choose it, or the first click gives it");
    } else {
        kind = del_kind_word(g_del_kind).get();
    }
    if (g_del_army >= 0) kind += ui_printf(ui_format("WordDelOfArmy", " of army %d (%s)"), g_del_army, army_name(g_del_army));
    return kind;
}

void set_delete_kind(DelKind k) {
    g_del_kind = k;
    MESSAGE("MsgDeleteFilter", "Delete takes: %s", delete_filter_text().c_str());
}

void set_delete_army(int army) {
    g_del_army = army;
    MESSAGE("MsgDeleteFilter", "Delete takes: %s", delete_filter_text().c_str());
}

// Alt+click in the Delete tool: the kind of the object under the cursor (whatever the filter), THIS KIND.
void delete_pipette(float x, float y) {
    uint8_t* o = pick(x, y);
    if (!o) {
        MESSAGE("MsgDeleteNoKind", "Delete: no object here to take its kind from");
        return;
    }
    g_del_vid = nvid_of(o);
    set_delete_kind(DelKind::ThisKind);
}

// What a click of the Delete tool at the map point takes, and its deletion (one step of the history).
bool delete_at(float x, float y) {
    uint8_t* o = pick(x, y, delete_filter());
    if (!o) return false;
    if (g_del_kind == DelKind::ThisKind && !g_del_vid) {   // THIS KIND chosen with none yet: the first one clicked gives it
        g_del_vid = nvid_of(o);
        MESSAGE("MsgDeleteFilter", "Delete takes: %s", delete_filter_text().c_str());
    }
    const std::vector<uint8_t*> chosen = shift_down() && class_of(o) == B_RAIL ? section_of(o)
                                         : is_car(o) && !shift_down()          ? std::vector<uint8_t*>{o}
                                                                               : group_of(o);
    delete_objects(chosen);
    if (g_sweep.active) {
        ++g_sweep.steps;
        g_sweep.objects += static_cast<unsigned>(chosen.size());
    }
    return true;
}

void start_sweep(POINT p) {
    g_sweep = Sweep();
    g_sweep.active = true;
    g_sweep.last = p;
    uint8_t* w0 = world();
    delete_at(at<float>(w0, W_CAMERA_X) + p.x, at<float>(w0, W_CAMERA_Y) + p.y);
}

// The cursor moved with the button held: what lies along the way from the last point goes.
void sweep_to(POINT p) {
    if (!g_sweep.active) return;
    if (g_sweep.gap) {
        g_sweep.gap = false;
        g_sweep.last = p;
    }
    uint8_t* w0 = world();
    const float cx = at<float>(w0, W_CAMERA_X), cy = at<float>(w0, W_CAMERA_Y);
    const float dx = static_cast<float>(p.x - g_sweep.last.x), dy = static_cast<float>(p.y - g_sweep.last.y);
    const int n = (std::max)(1, static_cast<int>(std::ceil(std::sqrt(dx * dx + dy * dy) / 4)));
    for (int i = 1; i <= n; ++i)
        delete_at(cx + g_sweep.last.x + dx * i / n, cy + g_sweep.last.y + dy * i / n);
    g_sweep.last = p;
}

void end_sweep() {
    if (!g_sweep.active) return;
    const Sweep s = g_sweep;
    g_sweep = Sweep();
    if (s.steps < 2) return;   // a click: its own step and message
    merge_steps(s.steps, {"OpDeleteSweep", "delete (a sweep)"});
    MESSAGE("MsgDeletedSweep", "deleted %u objects in one sweep (one step of the history)", s.objects);
}

// ---- a nudge: Shift+arrows ----
//
// GitHub issue #23 point 4: "Shift+Arrow keys to move the selected object on the X / Y axes - objects that should
// look like on a grid, in case the grid is not optimal for that". Shift+an arrow moves the selection one pixel of
// the map that way (Ctrl+Shift: 8, a cell of the ground), the way a drag dropped with Shift does - where it is put,
// at its height above the ground, a host's guns and pieces with it, a region's fog with its height. Each press is
// a step of the history; a key held down (its repeats) adds to the step of its first press, so a long nudge is
// undone at once. Not nudged: the cars (a train moves along its track: drag it), the rails (laid again), the
// mines (on a rail point) and the track's objects with lines of their own - the factory, the repair point and
// the semaphores, whose push lines would no longer meet them (dragged, they find their place on the track).
size_t g_nudge_mark = 0;                 // g_undo's size after the last nudge's step
std::vector<uint8_t*> g_nudge_objects;   // what it moved

// The arrow `key` with Shift held, the selection to move; `repeat` the key held down.
void nudge(WPARAM key, bool repeat, bool big) {
    if (g_selection.empty()) return;
    uint8_t* o = g_selection[0];
    const int nvid = nvid_of(o);
    if (is_car(o) || !movable(o) || on_its_point(nvid) || nvid == VID_DEPOT || nvid == VID_WORKSHOP || nvid == VID_SEMAPHORE) {
        MESSAGE("MsgNudgeNot", "VID %d is not nudged with Shift+arrows (a car, a rail, a mine, or a factory, repair point or semaphore keeps to its track) - drag it", nvid);
        return;
    }
    const float step = big ? 8.0f : 1.0f;
    const float dx = key == VK_LEFT ? -step : key == VK_RIGHT ? step : 0, dy = key == VK_UP ? -step : key == VK_DOWN ? step : 0;
    const std::vector<uint8_t*> objects = g_selection;
    const std::vector<State> before = states(objects);
    std::vector<float> lift;
    for (uint8_t* m : objects) lift.push_back(at<float>(m, O_Z) - ground_z(vid_of(m), at<float>(m, O_X), at<float>(m, O_Y)));
    for (size_t i = 0; i < objects.size(); ++i) {
        uint8_t* m = objects[i];
        const float x = before[i].x + dx, y = before[i].y + dy;
        // a gun in its socket or a piece rides on its host (as continue_drag)
        const bool rider = i > 0 && (is_gun(nvid_of(m)) || is_piece(nvid_of(m)));
        const float z = rider ? at<float>(objects[0], O_Z) + (before[i].z - before[0].z) : ground_z(vid_of(m), x, y) + lift[i];
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(m, nullptr, x, y, z);
        if (is_region(m) && before[i].region && before[i].fog_high > before[i].fog_low && !(before[i].region_flags & 8)) {
            const int dz = static_cast<int>(std::lround(at<float>(m, O_Z) - before[i].z));   // its fog with its height (end_drag)
            if (dz) set_region_fog(m, before[i].fog_low + dz, before[i].fog_high + dz, before[i].fog_colour);
        }
    }
    const bool join = repeat && !g_undo.empty() && g_undo.size() == g_nudge_mark && g_redo.empty() && g_nudge_objects == objects &&
                      g_undo.back().what.key && std::strcmp(g_undo.back().what.key, "OpNudge") == 0;
    commit({"OpNudge", "nudge"}, objects, before);
    if (join) merge_steps(2, {"OpNudge", "nudge"});
    g_nudge_mark = g_undo.size();
    g_nudge_objects = objects;
    MESSAGE("MsgNudged", "moved VID %d to %.0f,%.0f,%.0f (Shift+arrows; a key held down is one undo)",
            nvid, at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z));
}

// The button that holds the stroke, the drag or the sweep under way (VK_LBUTTON / VK_RBUTTON, 0 none):
// the other one does nothing until it is let go - a right click in a left stroke began a new stroke
// over it, and the first one's changes stayed on the map without a step of the history.
int g_held_button = 0;

// ---- a line's end dragged, a line's building ----
//
// The button pressed on an end of a push line (within 10 px of its bar or arrow, line_at) in the Select or
// the Push line tool selects the line and begins a drag of that end (the nearer one): the end follows the
// rail point under the cursor (drawn, draw_push_lines) and let go there the line runs to it - one step of
// the history, the line keeping its flag, its direction's sense and its panel's BUILDING'S. So a factory's
// exit line is dragged from the branch the editor chose at a switch onto the other one, and the factory's
// trains leave by it (the engine pushes the cars along the line's way, the shortest from begin to end); its
// line stays the factory's own (it leaves the factory's dead end: "A building's line"). Laid as asked: the
// only refusal is the engine's - no way between the two points ("Can't PushLineFindDot"), then the end
// stays. The line's lights go with it: the posts standing as its lights before (post_owners: its building's,
// when it was the building's rule line, or the line's own) are moved to the places its new way gives
// (line_posts: the red one at its end, a green one at a begin joined on), a missing one made, one too many
// deleted; a line without lights gets none, and a line a post owns (a light's L line) leaves its post as
// it is. Let go where it began - a click - it is only selected, as before; any other end of the drag (a
// tool, a panel, the window left) leaves the line as it was.
struct LineDrag {
    bool active = false, moved = false;
    int line = -1;      // its index among the editor's lines
    bool end = true;    // the end dragged (false: the begin)
    POINT from{};       // where the button went down (the view's point)
    PushLine was{};     // the line as it was
};
LineDrag g_line_drag;

// The button down at a map point: on an end of a line it is selected and the drag begins; false: no line there.
bool start_line_drag(float x, float y, POINT m) {
    const int i = line_at(static_cast<int>(x), static_cast<int>(y));
    if (i < 0) return false;
    select_line(i);
    if (!mission_managed()) return true;   // the script's lines: selected, not moved (push_lines_editable says so)
    const PushLine& l = mission_push_lines()[i];
    g_line_drag = LineDrag();
    g_line_drag.active = true;
    g_line_drag.line = i;
    g_line_drag.end = std::hypot(static_cast<float>(l.ex) - x, static_cast<float>(l.ey) - y) <=
                      std::hypot(static_cast<float>(l.bx) - x, static_cast<float>(l.by) - y);
    g_line_drag.from = m;
    g_line_drag.was = l;
    return true;
}

void continue_line_drag(POINT m) {
    if (g_line_drag.active && !g_line_drag.moved && (std::abs(m.x - g_line_drag.from.x) > 3 || std::abs(m.y - g_line_drag.from.y) > 3))
        g_line_drag.moved = true;
}

// The line the drag gives with the end at the rail point nearest to a map point (screen coordinates).
PushLine dragged_line(float x, float y, uint8_t** dot = nullptr) {
    PushLine l = g_line_drag.was;
    uint8_t* d = nearest_dot(static_cast<int>(x), static_cast<int>(y));
    if (dot) *dot = d;
    if (!d) return l;
    const POINT p = dot_screen(d);
    (g_line_drag.end ? l.ex : l.bx) = p.x;
    (g_line_drag.end ? l.ey : l.by) = p.y;
    return l;
}

std::string line_owner(int index);

// Line `index` runs as `now` (it was `was`): its lights moved with it as above, all of it into one step.
void move_line(int index, const PushLine& was, const PushLine& now, const UiText& what) {
    std::vector<PushLine>& lines = mission_push_lines();
    const std::vector<PushLine> lines_before = lines;
    const PostOwners owners = post_owners();
    std::vector<uint8_t*> lights;
    bool post_line = false;   // a post's own line (not a building's, whose red light at its end has that shape too)
    if (!building_lines().count(index))
        for_each_object([&](uint8_t* p) {
        if (!post_line && !removed(p) && nvid_of(p) == VID_SEMAPHORE && owns(p, was)) post_line = true;
    });
    if (!post_line) {
        for (const auto& [post, b] : owners.building) {
            const std::vector<int> rule = rule_lines_of(b);
            if (!rule.empty() && rule[0] == index) lights.push_back(post);
        }
        for (const auto& [post, l] : owners.line_of)
            if (same_line(l, was) && std::find(lights.begin(), lights.end(), post) == lights.end()) lights.push_back(post);
    }
    lines[index] = now;
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    if (!lights.empty()) {
        std::vector<char> used(lights.size(), 0);
        for (const Post& place : line_posts(trace(now))) {
            int best = -1;   // the nearest unused light, its colour first
            float best_d = 1e9f;
            for (int pass = 0; pass < 2 && best < 0; ++pass)
                for (size_t k = 0; k < lights.size(); ++k) {
                    if (used[k] || (pass == 0 && red(lights[k]) != place.red)) continue;
                    const float d = std::hypot(at<float>(lights[k], O_X) - place.x, at<float>(lights[k], O_Y) - place.y);
                    if (d < best_d) best_d = d, best = static_cast<int>(k);
                }
            uint8_t* v = vid_by_number(VID_SEMAPHORE);
            const float z = v ? ground_z(v, place.x, place.y) : 0;
            uint8_t* p = nullptr;
            if (best >= 0) {
                used[best] = 1;
                p = lights[best];
                objects.push_back(p);
                before.push_back(state_of(p));
                reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(p, nullptr, place.x, place.y, z);
                set_direction(p, place.direction);
            } else if (v && (p = create(VID_SEMAPHORE, place.x, place.y, z, place.direction, 0)) != nullptr) {
                objects.push_back(p);
                State gone = state_of(p);
                gone.present = false;
                before.push_back(gone);
            }
            if (p && red(p) != place.red) set_red(p, place.red);
        }
        for (size_t k = 0; k < lights.size(); ++k)
            if (!used[k]) {   // a light the new way has no place for
                objects.push_back(lights[k]);
                before.push_back(state_of(lights[k]));
                State gone = before.back();
                gone.present = false;
                apply(lights[k], gone);
            }
    }
    commit(what, objects, before);
    lines_into_step(lines_before);
    g_push_selected = index;
}

// The button let go: the end goes to the rail point under the cursor, as above.
void finish_line_drag() {
    if (!g_line_drag.active) return;
    const LineDrag d = g_line_drag;
    g_line_drag = LineDrag();
    std::vector<PushLine>& lines = mission_push_lines();
    if (!d.moved || d.line < 0 || d.line >= static_cast<int>(lines.size()) || !(lines[d.line] == d.was)) return;   // a click: selected
    if (!view().contains(static_cast<float>(g_mouse.x), static_cast<float>(g_mouse.y))) return;
    float x, y;
    mouse_on_map(x, y);
    g_line_drag = d;   // dragged_line reads it
    const PushLine now = dragged_line(x, y);
    g_line_drag = LineDrag();
    if (now == d.was) {
        MESSAGE("MsgLineEndStays", "the push line's %s stays at %d,%d", d.end ? ui_text("WordLineEnd", "end") : ui_text("WordLineBegin", "begin"),
                d.end ? d.was.ex : d.was.bx, d.end ? d.was.ey : d.was.by);
        return;
    }
    const Trace t = trace(now);
    if (t.error || t.path.size() < 2) {
        MESSAGE("MsgLineEndNoWay", "push line %d,%d -> %d,%d: %s - it stays as it was", now.bx, now.by, now.ex, now.ey,
                t.error ? push_error(t.error) : ui_text("WordSamePoint", "the same point"));
        return;
    }
    move_line(d.line, d.was, now, d.end ? UiText{"OpLineEnd", "move a line's end"} : UiText{"OpLineBegin", "move a line's begin"});
    MESSAGE("MsgLineEndMoved", "%s, over %u rail points%s", line_effect(now, false).c_str(), static_cast<unsigned>(t.path.size()),
            line_owner(d.line).c_str());
}

// The panel's BUILDING'S (B): line `index` a building's own line again (`no` false) or no building's (true).
void set_line_building(int index, bool no) {
    std::vector<PushLine>& lines = mission_push_lines();
    if (index < 0 || index >= static_cast<int>(lines.size()) || !push_lines_editable()) return;
    if ((lines[index].no_building != 0) == no) return;
    const std::vector<PushLine> before = lines;
    lines[index].no_building = no ? 1 : 0;
    commit_lines({"OpLineBuilding", "a line's building"}, before);
    g_push_selected = index;
    const std::vector<uint8_t*> of = line_buildings();
    uint8_t* b = index < static_cast<int>(of.size()) ? of[index] : nullptr;
    if (no)
        MESSAGE("MsgLineNoBuilding", "the push line is no building's now: a building's move or deletion leaves it, and in play it is no "
                                     "factory's exit and no building's capture line");
    else if (b)
        MESSAGE("MsgLineOfBuilding", "the push line is the own line of the %s at %.0f,%.0f now",
                nvid_of(b) == VID_DEPOT ? ui_text("WordFactory", "factory") : ui_text("WordRepairPoint", "repair point"), at<float>(b, O_X),
                at<float>(b, O_Y));
    else
        MESSAGE("MsgLineNoBuildingThrough", "the push line may be a building's again, but it is none's: it leaves no factory's dead end "
                                            "and runs over no repair point's track, or that building has another line");
}

// Dragging an entry's mark (the Select tool; GitHub issue #9): the button pressed on an entry's square
// or its "ENTRY n" begins it (start_entry_drag), the mark follows the rail point under the cursor, and
// let go there every arrival from that entry comes from it (finish_entry_drag: one step of the history,
// as the panel's ENTRY pick); let go where it began - a click - it chooses the arrival as before. Any
// other end of it (end_strokes' other reasons) cancels it: the mark stays, no step, no panel.
struct EntryDrag {
    bool active = false, moved = false;
    int x = 0, y = 0;   // the entry as it was
    int arrival = -1;   // the arrival a click chooses
    POINT from{};       // where the button went down (the view's point)
};
EntryDrag g_entry_drag;
void finish_entry_drag();   // below, by the arrivals' marks

bool stroke_under_way() {
    return g_stroke.active || g_gstroke.active || g_drag.active || g_sweep.active || g_region_drag || g_entry_drag.active ||
           g_line_drag.active || bridge_drag_on();
}

const char* stroke_kind() {
    return g_stroke.active && tool() == Tool::Height ? "ground height" : g_stroke.active && tool() == Tool::Place ? "scatter"
         : g_stroke.active ? "decals"
         : g_gstroke.active ? (g_gstroke.water ? "water" : g_gstroke.gravel ? "gravel bed" : "paint")
         : g_drag.active ? "drag" : g_sweep.active ? "delete sweep" : g_entry_drag.active ? "entry drag"
         : g_line_drag.active ? "line end drag" : bridge_drag_on() ? "bridges" : "region";
}

// The cursor is over the game's view (always in test mode, whose mouse is the messages' own).
bool cursor_in_window(HWND window) {
    if (g_test) return true;
    POINT p;
    RECT r;
    if (!window || !GetCursorPos(&p) || !ScreenToClient(window, &p) || !GetClientRect(window, &r)) return true;
    return GetForegroundWindow() == window && PtInRect(&r, p);
}

HWND g_view_window = nullptr;   // the window the mouse's messages come to

void end_strokes(const char* why) {
    // ReleaseCapture (end_drag, below) sends WM_CAPTURECHANGED at once, which ends the strokes too:
    // the stroke under way is closed by this call alone
    static bool ending = false;
    if (ending) return;
    ending = true;
    if (stroke_under_way())
        patch::log("edit: stroke: %s ended - %s", stroke_kind(), why ? why : "ended by the editor");
    g_held_button = 0;
    if (g_window) KillTimer(g_window, HEIGHT_TIMER);
    end_drag();
    end_sweep();
    if (g_stroke.active && tool() == Tool::Height) {
        if (g_stroke.brush == Brush::Ramp) ramp_apply();
        end_height_stroke();
    }
    if (g_stroke.active && (tool() == Tool::Decals || tool() == Tool::Place)) end_decal_stroke();
    end_ground_stroke();
    if (g_region_drag) {
        float sx, sy;
        mouse_on_map(sx, sy);
        finish_region(sx, sy);
    }
    // the entry's mark: only the button let go in the window puts it there; any other end (a tool, a
    // panel, undo, a save, the menu, Alt+Tab, the capture lost) leaves it where it was - no step, no panel
    if (g_entry_drag.active) {
        if (why && std::strcmp(why, "the button let go") == 0) {
            finish_entry_drag();
        } else {
            patch::log("edit: entry drag cancelled - %s; the entry stays at %d,%d", why ? why : "ended by the editor", g_entry_drag.x,
                       g_entry_drag.y);
            g_entry_drag = EntryDrag();
        }
    }
    if (bridge_drag_on()) end_bridge_drag(why && std::strcmp(why, "the button let go") == 0);   // the Bridges tool: the same
    if (g_line_drag.active) {   // a line's end: the same - only the button let go moves it
        if (why && std::strcmp(why, "the button let go") == 0) {
            finish_line_drag();
        } else {
            if (g_line_drag.moved)
                patch::log("edit: line end drag cancelled - %s; the line stays %d,%d -> %d,%d", why ? why : "ended by the editor",
                           g_line_drag.was.bx, g_line_drag.was.by, g_line_drag.was.ex, g_line_drag.was.ey);
            g_line_drag = LineDrag();
        }
    }
    if (!g_test && GetCapture()) ReleaseCapture();
    // let go outside the window: the brush's outline does not stay where the cursor left it
    if (g_view_window && !cursor_in_window(g_view_window)) no_mouse();
    ending = false;
}

// ---- the size of the brushes ----
//
// The Ground height and Decals tools' radius (cells, 8 px of the scatter) and the Paint and Water
// tools' brush (px) - + and - or the mouse wheel (up: bigger). The wheel turns nothing in these
// tools (the decals turn at random, the ground has no direction) and Shift+wheel, the selected
// object's height, is for the Select tool.
bool brush_tool() {
    const Tool t = tool();
    return t == Tool::Height || t == Tool::Decals || t == Tool::Paint || t == Tool::Water || scatter_place() || bed_painting();
}

void brush_size(int steps) {
    if (tool() == Tool::Paint || tool() == Tool::Water || bed_painting()) {
        g_paint_radius = (std::max)(MIN_PAINT_RADIUS, (std::min)(MAX_PAINT_RADIUS, g_paint_radius + steps * PAINT_STEP));
        MESSAGE("MsgBrushSize", "brush %d px", g_paint_radius);
    } else {
        g_radius = (std::max)(0, (std::min)(MAX_RADIUS, g_radius + steps));
        MESSAGE("MsgRadius", "radius %d", g_radius);
    }
}

// ---- drawing ----

// ---- the overlay's software pictures without a lock of the picture (fix 61) ----
//
// The overlay's texts and software pictures (layers 2-4: the bar's pieces and keys, the status lines, the rows'
// and the panels' texts, the mines' labels) are drawn into the locked back buffer by the engine's SpriteVid_Draw,
// a lock of their own (SoftwareLock) after Direct3D drawing - with dgVoodoo each a wait for the GPU and a copy of
// the picture: 6 a frame in the test rig on mission 13 at 1920 x 1080, 5 ms. Within the overlay's part of a frame
// such a picture is drawn twice into memory of ours (soft_overlay.h: two passes, against the real depth buffer)
// instead, and what it drew put on the picture as dgVoodoo's unlock would, at the very moment the engine's code
// unlocked: a picture of its own at once; inside a SoftwareLock at its end, or before what unlocks the picture in
// it - a Direct3D picture (draw_vid), a rectangle (the engine's Graphics_FillRect and draw_fill_vertices unlock
// through the surface, which lost_surfaces.cpp's guard hands to edit_soft_unlock), a software picture that cannot
// be drawn twice.
// Drawn twice the same: SpriteVid_Draw's kinds with one depth for the picture and plain writes (16-bit or 8-bit
// pixels, the depth test "<=" - the second pass writes where the first did); not those with a depth per pixel (its
// test "<": the second pass would write nothing) or blending (they read the picture): for those the engine's lock,
// as before - inside a SoftwareLock kept to its end. A 32-bit picture, a surface of ours that cannot be made and
// perf::off(61) (test commands 40053, 40056, 40057) keep the engine's way; a Blt that fails puts the pixels into a
// lock of the picture. The same rare case as fix 59: a pixel drawn in the 16-bit colour it already had is no change
// to dgVoodoo, here its block is cut to 16 bits.
namespace soft {

constexpr uintptr_t SURFACE_LOCK_FN = 0x4123c0;     // Surface_Lock(surface, &pitch, flags)
constexpr uintptr_t SPRITE_VID_VTABLE = 0x4755c8;   // SpriteVid: DrawObject = SpriteVid_Draw
constexpr size_t BACK_BITS = 0x208, BACK_PITCH = 0x214, DEPTH_BITS = 0x218, DEPTH_PITCH = 0x21c;
constexpr size_t BACK_BUFFER = 0xc04, DEPTH_BUFFER = 0xbf8;
constexpr size_t VID_LAYER = 0x33c, VID_IMAGE_FLAGS = 0x2a0;
using Lock_t = void*(__stdcall*)(void* surface, int* pitch, unsigned flags);

soft_overlay::Overlay g_overlays[2] = {soft_overlay::Overlay("the editor's overlay"), soft_overlay::Overlay("the editor's overlay")};
soft_overlay::Overlay* g_current = nullptr;   // installed: backBufferBits is its first pass
int g_last = 0;                               // the overlay used last (a zoom draws at two sizes a frame)
bool g_window = false;       // the overlay's part of the frame
int g_scopes = 0;            // SoftwareLocks open on ours
bool g_real_ours = false;    // the back buffer locked by the engine's way inside such a SoftwareLock, to its end
bool g_depth_ours = false;   // the depth buffer locked for ours
int g_kept_pitch = 0;

void unlock(void* s) {   // IDirectDrawSurface7::Unlock, vtable slot 0x80
    reinterpret_cast<HRESULT(__stdcall*)(void*, void*)>((*reinterpret_cast<void***>(s))[0x80 / 4])(s, nullptr);
}

bool software(const uint8_t* v) {
    const int layer = at<int>(const_cast<uint8_t*>(v), VID_LAYER);
    return layer >= 2 && layer <= 4;
}

// SpriteVid_Draw's kinds that write the same pixels when drawn again (see the top).
bool twice(const uint8_t* v) {
    if (at<uintptr_t>(const_cast<uint8_t*>(v), 0) != SPRITE_VID_VTABLE) return false;
    const uint16_t f = at<uint16_t>(const_cast<uint8_t*>(v), VID_IMAGE_FLAGS);
    return (f & 1) && ((f & 8) == 0 || (f & 6) == 0);
}

void lock_depth(uint8_t* g) {
    if (at<void*>(g, DEPTH_BITS)) return;
    int pitch = 0;
    at<void*>(g, DEPTH_BITS) = reinterpret_cast<Lock_t>(SURFACE_LOCK_FN)(at<void*>(g, DEPTH_BUFFER), &pitch, 0);
    at<int>(g, DEPTH_PITCH) = pitch / 2;
    g_depth_ours = at<void*>(g, DEPTH_BITS) != nullptr;
}

void unlock_depth(uint8_t* g) {
    if (!g_depth_ours) return;
    g_depth_ours = false;
    if (at<void*>(g, DEPTH_BITS)) {
        unlock(at<void*>(g, DEPTH_BUFFER));
        at<void*>(g, DEPTH_BITS) = nullptr;
    }
}

// Ours in place of the back buffer's lock; false: the engine's way (also when the back buffer is locked already).
bool install(uint8_t* g) {
    if (g_current) return true;
    if (!g_window || !g || perf::off(61) || at<void*>(g, BACK_BITS) || (at<uint32_t>(g, 0) & 2)) return false;
    auto* back = at<IDirectDrawSurface7*>(g, BACK_BUFFER);
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    if (!back || FAILED(back->GetSurfaceDesc(&d)) || d.ddpfPixelFormat.dwRGBBitCount != 16) return false;
    const int w = static_cast<int>(d.dwWidth), h = static_cast<int>(d.dwHeight);
    int k = g_overlays[g_last].width() == w ? g_last : g_overlays[1 - g_last].width() == w ? 1 - g_last : 1 - g_last;
    if (!g_overlays[k].make(w, h)) return false;
    g_last = k;
    g_current = &g_overlays[k];
    lock_depth(g);
    g_kept_pitch = at<int>(g, BACK_PITCH);
    at<void*>(g, BACK_BITS) = g_current->pass(0);
    at<int>(g, BACK_PITCH) = w;
    return true;
}

// What ours drew put on the picture (where the engine would unlock).
void flush() {
    if (!g_current) return;
    uint8_t* g = static_cast<uint8_t*>(graphics());
    soft_overlay::Overlay& o = *g_current;
    g_current = nullptr;
    at<void*>(g, BACK_BITS) = nullptr;
    at<int>(g, BACK_PITCH) = g_kept_pitch;
    auto* back = at<IDirectDrawSurface7*>(g, BACK_BUFFER);
    if (o.collect() && !o.put(g, back)) {   // the engine's way: the pixels into a lock of the picture
        int pitch = 0;
        if (auto* bits = static_cast<uint16_t*>(reinterpret_cast<Lock_t>(SURFACE_LOCK_FN)(back, &pitch, 0))) {
            o.write_into(bits, pitch / 2);
            unlock(back);
        }
    }
    o.clear();
    unlock_depth(g);
}

// The end of a SoftwareLock on ours (scope: the back buffer was not locked at its start, so whatever locks it now
// was taken inside it and ends with it, as the SoftwareLock's own lock would), or of the overlay's part.
void release(uint8_t* g, bool scope) {
    flush();
    if (g_real_ours || (scope && g && at<void*>(g, BACK_BITS))) {
        g_real_ours = false;
        if (g && at<void*>(g, BACK_BITS)) {
            unlock(at<void*>(g, BACK_BUFFER));
            at<void*>(g, BACK_BITS) = nullptr;
        }
        unlock_depth(g);
    }
}

// A picture through Graphics_DrawVid; true: drawn here.
bool draw(uint8_t* v, int frame, float x, float y, float z) {
    uint8_t* g = static_cast<uint8_t*>(graphics());
    if (!g_window || !g) return false;
    const bool sw = software(v);
    if (sw && twice(v) && install(g)) {
        soft_overlay::Overlay& o = *g_current;
        for (int k = 0; k < 2; ++k) {
            at<void*>(g, BACK_BITS) = o.pass(k);
            reinterpret_cast<DrawVid_t>(DRAW_VID)(g, nullptr, v, frame, x, y, z);
        }
        at<void*>(g, BACK_BITS) = o.pass(0);
        if (g_scopes == 0) flush();   // a picture of its own: the engine locked and unlocked around it
        return true;
    }
    if (!g_current) return false;   // not ours: the engine's way, into its lock if it has one
    flush();
    if (sw && g_scopes > 0) {   // inside a SoftwareLock: the engine's lock to its end, as SoftwareLock had it
        int pitch = 0;
        at<void*>(g, BACK_BITS) = reinterpret_cast<Lock_t>(SURFACE_LOCK_FN)(at<void*>(g, BACK_BUFFER), &pitch, 0);
        at<int>(g, BACK_PITCH) = pitch / 2;
        g_real_ours = at<void*>(g, BACK_BITS) != nullptr;
        lock_depth(g);
    }
    return false;
}

struct Window {   // the overlay's part of a frame
    Window() { g_window = true; }
    ~Window() {
        release(static_cast<uint8_t*>(graphics()), false);
        g_window = false;
    }
};

}  // namespace soft

// A picture drawn with a gamma that brightens - a lit icon of the bar (set_army_gammas), a light (a
// colour-box VID, layer 8: Graphics_DrawLight tints its texture with its colour) such as the glows of
// the oil derrick (631) and the wide chimneys (881) in the Place tool's preview - goes to Texture_Draw
// or Texture_DrawZ, which add the brightening as specular light and turn SPECULARENABLE (29) on for it
// and leave it on. Graphics_FillRect and our filled shapes (draw_fill_vertices) are untextured quads
// whose vertices' specular is white, so everything filled after such a picture came out white: the
// rows' swatches after the bar's icons, every push line after a derrick's or wide chimneys' preview
// (Danetry, 2026-11-16). In play the scene turns it off before the effects (Graphics_DrawScene); the
// editor's pictures turn it off after them, through the engine's Graphics_SetRenderState, which caches
// that state (flag 0x2000: no call to the device when it is off already).
constexpr uintptr_t GRAPHICS_SET_RENDER_STATE = 0x40f050;
using SetRenderState_t = void(__fastcall*)(void* graphics, void* edx, int state, unsigned value);
void specular_off() {
    if (void* g = graphics()) reinterpret_cast<SetRenderState_t>(GRAPHICS_SET_RENDER_STATE)(g, nullptr, 29, 0);
}

// Graphics_DrawVid draws at (x, y - z) of the view with the depth z.
void draw_vid(uint8_t* v, int frame, float x, float y, float z) {
    if (v && !soft::draw(v, frame, x, y, z)) {
        reinterpret_cast<DrawVid_t>(DRAW_VID)(graphics(), nullptr, v, frame, x, y, z);
        specular_off();
    }
}

// The same in the colours of army `army` (0-3): Graphics_DrawVid's stand-in object carries that army while the engine
// draws it, so the picture takes the palette an object of that army has on this map (army_colours.cpp, engine.md
// "Shared pictures and the armies' colours"). draw_vid alone draws the VID's default army's colours.
void draw_vid_in(uint8_t* v, int frame, float x, float y, float z, int army) {
    const int before = draw_vid_army(army);
    draw_vid(v, frame, x, y, z);
    draw_vid_army(before);
}

int frame_for(uint8_t* v, int direction);   // below

// An object's picture turned to `direction` with what the engine links to it, each in army `army`: Object_CreateLinked
// (0x44aaf0) makes the VID's link (Vid+0x5c, unless it has VID_NOT_CREATE_AS_CHILD, +0x418) at the link offset
// (+0x4c, +0x50, +0x54) turned by the direction's tables, facing the same way and in its parent's army, and that one its
// own link the same way - a building's flag (175: the fort's, the mining plant's; the factory's and the repair point's
// on the light they link). Graphics_DrawVid draws only the picture of its stand-in, so a preview drew those buildings
// with a bare flagpole. Coordinates as draw_vid's (the view's, z the depth).
constexpr size_t V_LINK_OFFSET = 0x4c, V_LINK = 0x5c, V_NOT_CREATE_AS_CHILD = 0x418;
constexpr uintptr_t TURN_SIN = 0x47c894, TURN_COS = 0x47cc94, TURN_Y_OF_X = 0x47d094, TURN_Y_OF_Y = 0x47d494;   // 256 floats each
void draw_linked_in(uint8_t* v, int direction, float x, float y, float z, int army) {
    for (int depth = 0; v && depth < 4; ++depth) {
        draw_vid_in(v, frame_for(v, direction), x, y, z, army);
        uint8_t* link = at<uint8_t*>(v, V_LINK);
        if (!link || at<int>(link, V_NOT_CREATE_AS_CHILD)) break;
        const int b = direction & 0xff;
        const float ox = at<float>(v, V_LINK_OFFSET), oy = at<float>(v, V_LINK_OFFSET + 4);
        const auto table = [b](uintptr_t t) { return reinterpret_cast<const float*>(t)[b]; };
        x += table(TURN_COS) * ox + table(TURN_SIN) * oy;
        y += table(TURN_Y_OF_X) * ox - table(TURN_Y_OF_Y) * oy;
        z += at<float>(v, V_LINK_OFFSET + 8);
        v = link;
    }
}

// In front of the scene, as Unit_Draw draws the health bars (depth about 1900).
constexpr float FRONT = 1900;
void draw_front(uint8_t* v, int frame, float x, float y) { draw_vid(v, frame, x, y + FRONT, FRONT); }

// An object's look at a direction: animation 0 (ANI_STAND), the frame of that direction.
// The frame index as the engine computes it (Vid.dirHalfStep, 128 / nDir for most VIDs, 170
// for the rails: Rail_Action).
int frame_for(uint8_t* v, int direction) {
    const int dirs = (std::max)(1, at<int>(v, V_ND_DIR));
    const int index = ((direction + at<int>(v, V_DIR_HALF_STEP)) & 255) * dirs / 256;
    return index * (std::max)(1, at<int>(v, V_ANIM_FRAMES));
}

// Untextured pre-transformed vertices drawn the way Graphics_FillRect (0x412cd0) draws its rectangle:
// the back buffer unlocked if a software picture left it locked, no texture, opaque or blended with
// the source alpha, no z writes, x, y, z 0.99999988, rhw 1, the colour and specular white.
//
// Graphics_FillRect's rectangles gathered and drawn as one list of triangles (FillBatch, a scope;
// fill_rect outside one is the engine's FillRect). Each rectangle is the two triangles of FillRect's
// fan - the same vertices, in the order they were filled - so the pixels and the blending are the
// same; only the calls are fewer: the heights' contours are hundreds of small rectangles a frame
// (2.2 ms at 1920 x 1080, 2026-11-06). The batch is blended with the source alpha when any of its
// rectangles is not opaque (an opaque one blends to itself: alpha 0xff).
struct FillVertex {
    float x, y, z, rhw;
    uint32_t diffuse, specular;
};

void draw_fill_vertices(const FillVertex* v, int count, int type, bool opaque) {
    uint8_t* g = static_cast<uint8_t*>(graphics());
    if (!g || count < 3) return;
    constexpr size_t BACK_BITS = 0x208, BACK_BUFFER = 0xc04, DEVICE = 0xbf4;
    if (void*& bits = *reinterpret_cast<void**>(g + BACK_BITS)) {   // IDirectDrawSurface7::Unlock
        void* back = *reinterpret_cast<void**>(g + BACK_BUFFER);
        reinterpret_cast<HRESULT(__stdcall*)(void*, void*)>((*reinterpret_cast<void***>(back))[0x80 / 4])(back, nullptr);
        bits = nullptr;
    }
    void* device = *reinterpret_cast<void**>(g + DEVICE);   // IDirect3DDevice7::SetTexture(0, nullptr)
    reinterpret_cast<HRESULT(__stdcall*)(void*, DWORD, void*)>((*reinterpret_cast<void***>(device))[0x8c / 4])(device, 0, nullptr);
    using State_t = void(__fastcall*)(void*, void*, int, unsigned);
    using Blend_t = void(__fastcall*)(void*, void*, int, int);
    using Primitive_t = void(__fastcall*)(void*, void*, int, unsigned, const void*, int, int);
    if (opaque) reinterpret_cast<State_t>(0x40f050)(g, nullptr, 0x1b, 0);   // ALPHABLENDENABLE off
    else reinterpret_cast<Blend_t>(0x40f000)(g, nullptr, 5, 6);   // Graphics_SetBlend: SRCALPHA, INVSRCALPHA
    reinterpret_cast<State_t>(0x40f050)(g, nullptr, 0xe, 0);   // ZWRITEENABLE off
    reinterpret_cast<Primitive_t>(0x415e40)(g, nullptr, type, 0xc4, v, sizeof(FillVertex), count);   // XYZRHW | DIFFUSE | SPECULAR
    reinterpret_cast<State_t>(0x40f050)(g, nullptr, 0xe, 1);
}

// A filled triangle on the screen, drawn the way Graphics_FillRect (0x412cd0) draws its rectangle
// (draw_fill_vertices) with three vertices instead of four. Before (until 2026-11-06) it was a
// FillRect a row of pixels, and the push lines' arrows of The Factory took ~3000 of them a frame
// (2.4 ms); the pixels covered are the same (the row's middle inside the triangle). The vertices go
// clockwise on the screen like FillRect's, so the device's culling cannot drop the triangle.
void fill_triangle(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t argb) {
    const float cross = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (cross == 0) return;   // no area
    if (cross < 0) {
        std::swap(x1, x2);
        std::swap(y1, y2);
    }
    constexpr float Z = 0.99999988f;
    const FillVertex v[3] = {{x0, y0, Z, 1, argb, 0xffffffff}, {x1, y1, Z, 1, argb, 0xffffffff}, {x2, y2, Z, 1, argb, 0xffffffff}};
    draw_fill_vertices(v, 3, 6, (argb & 0xff000000) == 0xff000000);   // a fan
}

struct FillBatch;
FillBatch* g_fill_batch = nullptr;

struct FillBatch {
    std::vector<FillVertex> v;
    bool opaque = true;
    FillBatch* outer = g_fill_batch;
    FillBatch() { g_fill_batch = this; }
    ~FillBatch() {
        flush();
        g_fill_batch = outer;
    }
    void flush() {
        for (size_t at = 0; at < v.size(); at += 6 * 1024)   // a list of up to 1024 rectangles a call
            draw_fill_vertices(v.data() + at, static_cast<int>((std::min)(v.size() - at, static_cast<size_t>(6 * 1024))), 4, opaque);
        v.clear();
        opaque = true;
    }
};

void fill_rect(float l, float t, float r, float b, uint32_t argb) {
    if (!g_fill_batch) {
        reinterpret_cast<FillRect_t>(FILL_RECT)(graphics(), nullptr, l, t, r, b, argb);
        return;
    }
    constexpr float Z = 0.99999988f;
    const FillVertex lt{l, t, Z, 1, argb, 0xffffffff}, rt{r, t, Z, 1, argb, 0xffffffff}, rb{r, b, Z, 1, argb, 0xffffffff},
        lb{l, b, Z, 1, argb, 0xffffffff};
    for (const FillVertex& x : {lt, rt, rb, lt, rb, lb}) g_fill_batch->v.push_back(x);   // FillRect's fan as two triangles
    if ((argb & 0xff000000) != 0xff000000) g_fill_batch->opaque = false;
}

// A triangle into the batch (FillBatch: its list takes three vertices as well as a rectangle's six; a
// call of the list is 6 * 1024 vertices, a whole number of triangles), clockwise as fill_triangle puts
// it; outside a batch fill_triangle.
void fill_triangle_batched(float x0, float y0, float x1, float y1, float x2, float y2, uint32_t argb) {
    if (!g_fill_batch) {
        fill_triangle(x0, y0, x1, y1, x2, y2, argb);
        return;
    }
    const float cross = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
    if (cross == 0) return;
    if (cross < 0) {
        std::swap(x1, x2);
        std::swap(y1, y2);
    }
    constexpr float Z = 0.99999988f;
    for (const FillVertex& x : {FillVertex{x0, y0, Z, 1, argb, 0xffffffff}, FillVertex{x1, y1, Z, 1, argb, 0xffffffff},
                                FillVertex{x2, y2, Z, 1, argb, 0xffffffff}})
        g_fill_batch->v.push_back(x);
    if ((argb & 0xff000000) != 0xff000000) g_fill_batch->opaque = false;
}

void fill_diamond(float x, float y, float r, uint32_t argb) {
    fill_triangle_batched(x - r, y, x, y - r, x + r, y, argb);
    fill_triangle_batched(x - r, y, x + r, y, x, y + r, argb);
}

// A small square at a map point at a height (the rail ends of the track preview).
void mark(float x, float y, float z, uint32_t argb) {
    uint8_t* w = world();
    const float sx = x - at<float>(w, W_CAMERA_X), sy = y - z - at<float>(w, W_CAMERA_Y);
    fill_rect(sx - 4, sy - 4, sx + 4, sy + 4, argb);
}

std::string g_track_status;   // the status line's part for the Track tool

void fill_diamond(float x, float y, float r, uint32_t argb);

// What the end of the rails a click lays will be (issue #7: the dot while laying; issue #24: the network's
// answer, run_end_state) - Linked: green, a train coming along the run goes on there; Near / Heights /
// DeadEnd / Sharp: orange, it ends at a rail without a way on; Loose: a new end of track. `px` gets how far
// the nearest rail's way is (Near).
struct RunEnd {
    rail::End state = rail::End::Loose;
    rail::Point at = {};
    int z = 0;
    double px = 0;
};

RunEnd run_end_now(const std::vector<RailObject>& rails, const TrackStep& s);

// Kept while the run and the rails are the same (0.19 ms a frame on The Factory when taken afresh).
RunEnd run_end(const std::vector<RailObject>& rails, const TrackStep& s) {
    static struct {
        bool valid = false;
        uint64_t rails = 0;
        int level = 0, ramp = 0, kind = 0;
        std::vector<rail::Point> points;
        RunEnd end;
    } memo;
    const uint64_t signature = track_joints().signature;
    if (memo.valid && memo.rails == signature && memo.level == s.level && memo.ramp == g_ramp && memo.kind == g_rail_kind &&
        memo.points.size() == s.points.size() &&
        std::equal(s.points.begin(), s.points.end(), memo.points.begin(),
                   [](const rail::Point& a, const rail::Point& b) { return rail::close(a.x, b.x) && rail::close(a.y, b.y); }))
        return memo.end;
    memo.valid = true;
    memo.rails = signature;
    memo.level = s.level;
    memo.ramp = g_ramp;
    memo.kind = g_rail_kind;
    memo.points = s.points;
    memo.end = run_end_now(rails, s);
    return memo.end;
}

RunEnd run_end_now(const std::vector<RailObject>& rails, const TrackStep& s) {
    RunEnd out;
    if (s.segments.empty()) return out;
    const rail::Segment& last = s.segments.back();
    const bool at0 = rail::close(last.end0.x, s.to.x) && rail::close(last.end0.y, s.to.y);
    out.at = s.to;
    out.z = at0 ? last.z0 : last.z1;
    std::vector<rail::Rail> there = rails_of(rails);
    out.state = run_end_state(there, s.segments, s.points, s.level, s.to);
    for (size_t k = 0; k + 1 < s.segments.size(); ++k)
        there.push_back({s.segments[k].x, s.segments[k].y, s.segments[k].shape, s.segments[k].z0, s.segments[k].z1});
    out.px = 1e9;
    for (const rail::Rail& r : there) out.px = (std::min)(out.px, rail::way_distance(s.to, r));
    return out;
}

// The words of the run's end for the status line (after "Track: a -> b").
std::string run_end_words(const RunEnd& e) {
    switch (e.state) {
    case rail::End::Linked: return ui_text("RunEndJoins", "ok, the end joins the track there (green)");
    case rail::End::Near:
        return ui_printf(ui_format("RunEndNear", "ok, but the end stops %d px from a rail without joining it (orange)"),
                         static_cast<int>(std::lround(e.px)));
    case rail::End::Heights: return ui_text("RunEndHeights", "ok, but the end meets a rail at another height - not joined (orange)");
    case rail::End::DeadEnd: return ui_text("RunEndAngle", "ok, but the end meets rails at an angle - not joined (orange)");
    case rail::End::Sharp: return ui_text("RunEndSharp", "ok, but the end links only at a sharp angle - trains could only turn round there (orange)");
    case rail::End::Loose: break;
    }
    return ui_text("WordOk", "ok");
}

void draw_track() {
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const std::vector<RailObject> rails = map_rails();
    char text[600];
    if (g_line.empty()) {
        rail::Point p = line_start(rails);
        int level = 0;
        uint8_t* r = rail_ending_at(rails, p, &level);
        const bool deck = !r && bridge_line_start(p, level);   // ONTO BRIDGES: on a bridge's deck
        int cx = (std::max)(0, (std::min)(grid_width() - 1, static_cast<int>(p.x) / 8));
        int cy = (std::max)(0, (std::min)(grid_height() - 1, static_cast<int>(p.y) / 8));
        const float z = (r || deck ? level : ground_cell(cx, cy)) - 4.0f;
        mark(static_cast<float>(p.x), static_cast<float>(p.y), z, 0xc0ffff00);
        std::snprintf(text, sizeof text, ui_format("StatusTrackStart", "Track: click a start point (%.1f,%.1f%s)"), p.x, p.y,
                      r ? ui_text("StatusRailEnd", ", the end of a rail") : deck ? ui_text("StatusRailDeck", ", on a bridge's deck") : "");
        g_track_status = std::string(text) + ui_text("StatusTrackKeys", " - the right button cancels, a middle click deletes the rail under the cursor");
        return;
    }
    // the rails the click lays, always drawn - wherever the cursor is, also over the bar - the end
    // its dot (run_end), all red only for a rail the engine's limit of links keeps out
    const TrackStep s = next_step(rails);
    g_preview_level = s.level;   // the status line's level (track_level)
    const int nvid = RAIL_KINDS[g_rail_kind];
    // every rail of the run a step higher or lower than the one before (the ramp mode), as lay_step lays them,
    // at the level they are laid at (plan_laid: a new line's, the ground under its first rail)
    const float z = s.level + 6.0f - rail_altitude(nvid);
    const float step = static_cast<float>(g_ramp * rail::RAMP);
    // what goes under them first, as lay_step lays it: the bed, the supports (notes of 2026-11-30: the preview showed the
    // rails alone), the bridge's pieces under the straights
    UnderPieces bridge;
    if (g_under == Under::Bridge) {
        UnderChain chain = g_under_chain;
        bridge = bridge_under_run(s.segments, s.points, s.level, g_ramp, chain);
        if (uint8_t* bv = vid_by_number(under_bridge_kind().nvid))
            for (const BridgePiece& p : bridge.pieces) draw_vid(bv, frame_for(bv, p.direction), p.x - cam_x, p.y - cam_y, p.z);
    } else if (g_under == Under::Supports || g_under == Under::Bed) {
        const int under = g_under == Under::Supports ? VID_EMBANKMENT : g_bed;
        const float depth = g_under == Under::Supports ? supports_depth(nvid) : BED_DEPTH - static_cast<float>(rail_altitude(nvid) - rail::ALTITUDE);
        if (uint8_t* uv = vid_by_number(under))
            for (size_t k = 0; k < s.segments.size() && k + 1 < s.points.size(); ++k) {
                const float rz = z + step * k - (g_ramp < 0 ? rail::RAMP : 0);
                if (g_under == Under::Bed && on_bridge_deck(static_cast<float>(s.segments[k].x), static_cast<float>(s.segments[k].y), rz)) continue;
                draw_vid(uv, frame_for(uv, step_direction(s.segments[k], s.points[k], g_ramp)), static_cast<float>(s.segments[k].x) - cam_x,
                         static_cast<float>(s.segments[k].y) - cam_y, rz - depth);
            }
    }
    if (uint8_t* v = vid_by_number(nvid))
        for (size_t k = 0; k < s.segments.size() && k + 1 < s.points.size(); ++k)
            draw_vid(v, frame_for(v, step_direction(s.segments[k], s.points[k], g_ramp)), static_cast<float>(s.segments[k].x) - cam_x,
                     static_cast<float>(s.segments[k].y) - cam_y, z + step * k - (g_ramp < 0 ? rail::RAMP : 0));
    // the points of the run small and light, its end the dot: green where it joins the track, orange where it
    // stops at a rail without joining it, light where it is a new end of track; all red when refused
    const RunEnd end = s.valid ? run_end(rails, s) : RunEnd();
    FillBatch batch;   // the points and the dot: one list of triangles
    for (size_t k = 0; k + 1 < s.points.size(); ++k)
        mark(static_cast<float>(s.points[k].x), static_cast<float>(s.points[k].y), z + step * k, s.valid ? 0xa0f0f0f0 : 0xc0ff2020);
    {
        const size_t k = s.points.size() - 1;
        const float ex = static_cast<float>(s.points[k].x) - cam_x, ey = static_cast<float>(s.points[k].y) - (z + step * k) - cam_y;
        const uint32_t dot = !s.valid ? 0xf0ff2020 : end.state == rail::End::Linked ? 0xf020e020 : end.state == rail::End::Loose ? 0xe0f0f0f0 : 0xf0ff9010;
        fill_diamond(ex, ey, 10, 0xd0000000);
        fill_diamond(ex, ey, 7, dot);
    }
    const std::string words = !s.valid ? std::string(s.reason.get())
                              : s.snapped ? ui_printf(ui_format("RunEndSnapped", "ok, snapped: the end meets the rail end at %.1f,%.1f and joins it (green)"),
                                                      s.to.x, s.to.y)
                                          : run_end_words(end);
    std::snprintf(text, sizeof text, ui_format("StatusTrackSection", "Track: %.1f,%.1f -> %.1f,%.1f %s"),
                  g_line.back().x, g_line.back().y, s.to.x, s.to.y, words.c_str());
    if (s.bridge) std::snprintf(text + std::strlen(text), sizeof text - std::strlen(text), "%s", ui_text("StatusRunDeck", " - onto the bridge's deck, at its level"));
    if (bridge.bare)
        std::snprintf(text + std::strlen(text), sizeof text - std::strlen(text), "%s",
                      ui_printf(ui_format("StatusRunBare", " - %d rails without a bridge (a bridge has no curves or ramps)"), bridge.bare).c_str());
    g_track_status = std::string(text) +
                     (s.valid && s.segments.size() > 1 ? ui_printf(ui_format("StatusTrackRun", " - a click lays %u rails"),
                                                                   static_cast<unsigned>(s.segments.size()))
                                                       : std::string(ui_text("StatusTrackOne", " - a click lays this rail"))) +
                     ui_text("StatusTrackKeys", " - the right button cancels, a middle click deletes the rail under the cursor");
}


// The marks of the track's joints (track_joints) in the Track tool: a small yellow square at an end of
// track, a red diamond with a dark rim where it looks joined and is not or turns the trains round.
// Direct3D triangles in one list (FillBatch), drawn after the regions' frames - no lock of the back
// buffer, so no wait for the GPU.
bool g_check_on = false;           // Check the track: going through its list (J)
rail::Point g_check_at = {0, 0};   // the place it stands at, and the height it is drawn at
float g_check_z = 0;

void draw_track_marks() {
    const bool marks = tool() == Tool::Track;
    if (!marks && !g_check_on) return;
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const Box v = view();
    FillBatch batch;
    if (g_check_on) {   // the place the check stands at: a yellow ring with a dark rim that breathes, in any tool
        const float x = static_cast<float>(g_check_at.x) - cam_x, y = static_cast<float>(g_check_at.y) - g_check_z - cam_y;
        const DWORD t = GetTickCount() % 1000;
        const float r = 22 + (t < 500 ? t : 1000 - t) * 0.016f;
        auto band = [&](float inner, float outer, uint32_t argb) {
            constexpr int SEGMENTS = 32;
            for (int k = 0; k < SEGMENTS; ++k) {
                const float a0 = k * 6.2831853f / SEGMENTS, a1 = (k + 1) * 6.2831853f / SEGMENTS;
                const float c0 = std::cos(a0), s0 = std::sin(a0) * 0.7f, c1 = std::cos(a1), s1 = std::sin(a1) * 0.7f;
                fill_triangle_batched(x + c0 * inner, y + s0 * inner, x + c0 * outer, y + s0 * outer, x + c1 * outer, y + s1 * outer, argb);
                fill_triangle_batched(x + c0 * inner, y + s0 * inner, x + c1 * outer, y + s1 * outer, x + c1 * inner, y + s1 * inner, argb);
            }
        };
        band(r - 2, r + 7, 0xc0000000);
        band(r, r + 5, 0xf0ffe040);
    }
    if (marks) {
        const TrackJoints& j = track_joints();
        for (size_t n = 0; n < j.report.size(); ++n) {
            const rail::Problem& p = j.report[n];
            if (p.kind == rail::Joint::Twice) continue;
            const float x = static_cast<float>(p.at.x) - cam_x, y = static_cast<float>(p.at.y) - j.draw_z[n] - cam_y;
            if (x < v.l - 12 || x > v.r + 12 || y < v.t - 12 || y > v.b + 12) continue;
            if (p.kind == rail::Joint::Loose) {
                fill_rect(x - 4, y - 4, x + 4, y + 4, 0xb0000000);
                fill_rect(x - 2.5f, y - 2.5f, x + 2.5f, y + 2.5f, 0xe0f0d030);
            } else {
                fill_diamond(x, y, 10, 0xd0000000);
                fill_diamond(x, y, 7, 0xf0ff3020);
            }
        }
    }
}

// The Track tool's line of the marks: how many ends of track (yellow) and places to look at (red), by kind.
std::string joints_status() {
    const TrackJoints& j = track_joints();
    std::string text = ui_printf(ui_format("StatusJoints", "track ends: %d (yellow)"), j.loose);
    const std::string twice = j.twice ? ui_printf(ui_format("StatusJointsTwice", " - rails laid twice: %d"), j.twice) : std::string();
    const std::string check = j.look || j.twice ? ui_text("StatusJointsCheck", " - Menu, CHECK THE TRACK: one by one") : "";
    if (!j.look) return text + ui_text("StatusJointsFine", " - nothing to look at") + twice + check;
    struct Kind {
        rail::Joint kind;
        const char* key;
        const char* english;
    };
    static const Kind KINDS[] = {{rail::Joint::Near, "JointNear", "near miss %d"},
                                 {rail::Joint::Heights, "JointHeights", "two heights %d"},
                                 {rail::Joint::DeadEnd, "JointDeadEnd", "not joined %d"},
                                 {rail::Joint::Sharp, "JointSharp", "trains turn round %d"},
                                 {rail::Joint::Links, "JointLinks", "over 6 rails %d"}};
    std::string kinds;
    for (const Kind& k : KINDS)
        if (const int n = j.counts[static_cast<int>(k.kind)]) kinds += (kinds.empty() ? "" : ", ") + ui_printf(ui_format(k.key, k.english), n);
    return text + ui_printf(ui_format("StatusJointsLook", " - to look at: %d (red: %s)"), j.look, kinds.c_str()) + twice + check;
}

// ---- Check the track (issue #7; the Menu's CHECK THE TRACK) ----
//
// What `map_tool.py check-track` lists (track_report without the ends of track: rails laid twice, points of
// more than 6 links, joints at two heights, V's, rails meeting at an angle, near misses), in its order, one
// at a time: the camera centred on the place, a ring round it (draw_track_marks, in any tool) and a status
// line saying what is wrong there in plain words; J the next, Shift+J the one before (N is not free: it
// turns "onto the track" on and off in every tool but Track and Push line), also while a panel is open,
// and Esc ends it (before it would end the tool). A view: no step of the history. The list is taken again
// at every J, so a place mended meanwhile is gone and J goes on from where it was. A map with nothing to
// report says so and starts nothing.
constexpr uintptr_t SET_POSITION = 0x41c680;   // World SetPosition: the centre of the view, clamped
using SetPosition_t = void(__fastcall*)(void* world, void* edx, float x, float y, int mode);

int g_check_index = 0;                         // in the list of the last step
rail::Problem g_check_problem{rail::Joint::Loose, {0, 0}};
std::string g_check_status;

std::vector<size_t> check_list(const TrackJoints& j) {
    std::vector<size_t> out;
    for (size_t n = 0; n < j.report.size(); ++n)
        if (j.report[n].kind != rail::Joint::Loose) out.push_back(n);
    return out;
}

bool same_problem(const rail::Problem& a, const rail::Problem& b) {
    return a.kind == b.kind && rail::close(a.at.x, b.at.x) && rail::close(a.at.y, b.at.y) && a.end == b.end && a.z == b.z;
}

std::string problem_words(const rail::Problem& p) {
    switch (p.kind) {
    case rail::Joint::Twice: return ui_text("CheckTwice", "the same rail is laid twice here - trains do not mind, but deleting one leaves the other");
    case rail::Joint::Links: return ui_printf(ui_format("CheckLinks", "%d rails meet at one point - the game takes 6, the others do not join"), p.value);
    case rail::Joint::Heights: return ui_printf(ui_format("CheckHeights", "rails meet at two heights (%d and %d) - they do not join"), p.z, p.value);
    case rail::Joint::Sharp: return ui_text("CheckSharp", "the rails link here only at a sharp angle (a V, or an end linked into a rail's side) - trains can only turn round here");
    case rail::Joint::DeadEnd: return ui_text("CheckDeadEnd", "rails meet at an angle the game does not join - trains stop here");
    case rail::Joint::Near: return ui_text("CheckNear", "a rail end stops a few px from another rail and does not join it");
    case rail::Joint::Loose: break;
    }
    return "";
}

void check_show(const TrackJoints& j, const std::vector<size_t>& list, int index) {
    g_check_index = index;
    const size_t n = list[static_cast<size_t>(index)];
    g_check_problem = j.report[n];
    g_check_at = g_check_problem.at;
    g_check_z = j.draw_z[n];
    if (uint8_t* w = world())
        reinterpret_cast<SetPosition_t>(SET_POSITION)(w, nullptr, static_cast<float>(g_check_at.x), static_cast<float>(g_check_at.y) - g_check_z, 0);
    g_check_status = ui_printf(ui_format("StatusCheck", "CHECK THE TRACK %d of %d - %.1f,%.1f: %s - J: the next, Shift+J: the one before, Esc: done"),
                               index + 1, static_cast<int>(list.size()), g_check_at.x, g_check_at.y, problem_words(g_check_problem).c_str());
    patch::log("edit: check the track %d of %d: %s at %.1f,%.1f", index + 1, static_cast<int>(list.size()), rail::joint_code(g_check_problem.kind),
               g_check_at.x, g_check_at.y);
}

void check_end() {
    if (g_check_on) MESSAGE("MsgCheckDone", "check the track: done");
    g_check_on = false;
    g_check_status.clear();
}

void check_track_start() {
    const TrackJoints& j = track_joints();
    const std::vector<size_t> list = check_list(j);
    if (list.empty()) {
        g_check_on = false;
        g_check_status.clear();
        MESSAGE("MsgCheckNothing", "check the track: nothing to report - every rail end joins the track or ends it, no rail is laid twice");
        return;
    }
    g_check_on = true;
    MESSAGE("MsgCheckStart", "check the track: %d places to look at (J: the next)", static_cast<int>(list.size()));
    check_show(j, list, 0);
}

// J / Shift+J: the list again (a place mended is gone), from where it stood
void check_step(int by) {
    if (!g_check_on) return;
    const TrackJoints& j = track_joints();
    const std::vector<size_t> list = check_list(j);
    if (list.empty()) {
        g_check_on = false;
        g_check_status.clear();
        MESSAGE("MsgCheckNothingLeft", "check the track: nothing left to report");
        return;
    }
    const int count = static_cast<int>(list.size());
    int at = -1;
    for (int k = 0; k < count; ++k)
        if (same_problem(j.report[list[static_cast<size_t>(k)]], g_check_problem)) at = k;
    const int next = at >= 0 ? at + by : by > 0 ? g_check_index : g_check_index - 1;   // gone: the one that took its place
    check_show(j, list, ((next % count) + count) % count);
}

// The effects that draw nothing on a held level: the generators (their picture is vid\generator.vid,
// empty), which make their bubbles, circles, smoke, sparks, fire, bears only while the level runs - the
// palette's Effects but the lights, and the Water tool's circles; and of the ones no mission places the
// generators of empty pictures (sparks 101, meteor rings 432, the volcano's eruption 532, the fireworks
// 550/552/554, acid smoke 560/561) and the tornado (421, its parts are made while it runs). In the editor
// (never in play) each has a mark where it stands, so it is seen, picked and deleted (issue #13: "no
// confirmation that the object has been placed or where").
constexpr int NO_PICTURE[] = {206, 291, 305, 337, 392, 401, 402, 414, 441, 446, 504, 505, 506, 510, 520, 522,
                              101, 421, 432, 532, 550, 552, 554, 560, 561};
bool no_picture(int nvid) { return std::find(std::begin(NO_PICTURE), std::end(NO_PICTURE), nvid) != std::end(NO_PICTURE); }

// The rectangles of the regions, dashed, the selected one brighter: blue a splash region over water,
// orange over lava, grey a fog, white a marker. In the tools that take a region (Select, Delete, Region)
// every frame has a dark edge under its dashes, so it shows on light ground too (a white frame on l01's
// paving was not seen), and a handle in its middle: a click there takes the region before anything
// under it (`pick_class`), so it is selected, dragged and given its panel (the right button) in Select
// too, also where objects fill it (a lake's generators). Elsewhere the frames stay faint, as before.
void draw_regions() {
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const bool taken = tool() == Tool::Select || tool() == Tool::Delete || tool() == Tool::Region;
    const Box v = view();
    FillBatch batch;   // a mission's regions are thousands of dashes: one list of triangles
    for_each_object([&](uint8_t* o) {
        if (removed(o)) return;
        if (!is_region(o)) {
            if (!no_picture(nvid_of(o)) || !pickable(o)) return;
            const float x = at<float>(o, O_X) - cam_x, y = at<float>(o, O_Y) - at<float>(o, O_Z) - cam_y;
            if (x < v.l - 8 || x > v.r + 8 || y < v.t - 8 || y > v.b + 8) return;
            const bool selected = !g_selection.empty() && g_selection[0] == o;
            fill_rect(x - 4, y - 4, x + 4, y + 4, 0xc0000000);   // a small diamond-ish dot: dark rim, cyan, a dark middle
            fill_rect(x - 3, y - 3, x + 3, y + 3, selected ? 0xffffffff : 0xf040d8ff);
            fill_rect(x - 1, y - 1, x + 1, y + 1, 0xff002030);
            return;
        }
        const float x = at<float>(o, O_X) - cam_x, y = at<float>(o, O_Y) - at<float>(o, O_Z) - cam_y;
        const float hw = at<float>(o, RG_WIDTH) / 2, hh = at<float>(o, RG_HEIGHT) / 2;
        if (x + hw < v.l - 8 || x - hw > v.r + 8 || y + hh < v.t - 8 || y - hh > v.b + 8) return;
        const bool selected = !g_selection.empty() && g_selection[0] == o;
        const int splash = region_splash(o);
        uint32_t c = splash == 1 ? 0x4080c0 : splash == 2 ? 0xf08020 : at<int>(o, RG_HIGH) > at<int>(o, RG_LOW) ? 0xa0a0a0 : 0xffffff;
        c |= selected ? 0xf0000000 : taken ? 0xd0000000 : 0x90000000;
        const uint32_t edge = 0xa0000000;
        auto dash = [&](float l, float t, float r, float b) {
            if (taken) fill_rect(l + 1, t + 1, r + 1, b + 1, edge);
            fill_rect(l, t, r, b, c);
        };
        for (float u = -hw; u < hw; u += 8) {
            dash(x + u, y - hh, x + (std::min)(u + 4, hw), y - hh + 1);
            dash(x + u, y + hh - 1, x + (std::min)(u + 4, hw), y + hh);
        }
        for (float d = -hh; d < hh; d += 8) {
            dash(x - hw, y + d, x - hw + 1, y + (std::min)(d + 4, hh));
            dash(x + hw - 1, y + d, x + hw, y + (std::min)(d + 4, hh));
        }
        if (taken) {   // the handle
            const float r = REGION_HANDLE;
            fill_rect(x - r - 1, y - r - 1, x + r + 1, y + r + 1, 0xd0000000);
            fill_rect(x - r, y - r, x + r, y + r, c | 0xff000000);
            fill_rect(x - r + 2, y - r + 2, x + r - 2, y + r - 2, selected ? 0xffffffff : 0xff303030);
        }
    });
    if (g_region_drag) {   // the rectangle being drawn
        float sx, sy;
        mouse_on_map(sx, sy);
        const float l = (std::min)(sx, static_cast<float>(g_region_start.x)) - cam_x, r = (std::max)(sx, static_cast<float>(g_region_start.x)) - cam_x;
        const float t = (std::min)(sy, static_cast<float>(g_region_start.y)) - cam_y, b = (std::max)(sy, static_cast<float>(g_region_start.y)) - cam_y;
        const WaterKind* k = sheet_kind();
        const uint32_t c = !k ? 0xf0ffffff : shift_down() ? 0xf0ff4040 : k->splash == 2 ? 0xf0f08020 : 0xf04080c0;
        fill_rect(l, t, r, t + 1, c);
        fill_rect(l, b - 1, r, b, c);
        fill_rect(l, t, l + 1, b, c);
        fill_rect(r - 1, t, r, b, c);
    }
}

// The rising water's preview (F; Mission settings' RISING WATER): what the end level floods, drawn over the held
// level - blue where the sheet at the end level shows over ground it does not cover at the start level (the
// engine's own test: the ground's picture lower than the level, ground_level_at, in the squares the kind's tiles
// cover once risen - a tile at level z is drawn z px higher), a red mark on every rail and every unit or building
// that will stand under the water (its z below the end level: the drowning of gametact.lgc takes it, a train on
// such a rail too), and a green one where the enemy's trains run to (map_flood_refuge). Only in the editor's
// overlay, never in play.
bool g_flood_preview = false;

struct FloodCount {
    unsigned rails = 0, units = 0;
};

// The rails and units the end level covers (the marks, and the status line's numbers).
template <typename F> FloodCount each_flooded(int to, F f) {
    FloodCount n;
    for_each_object([&](uint8_t* o) {
        if (removed(o) || is_region(o) || is_water_tile(nvid_of(o))) return;
        const int nvid = nvid_of(o);
        // a train stands at the rail's points, its altitude over the rail (rail::ALTITUDE, a swamp rail's 7)
        if (at<float>(o, O_Z) + (class_of(o) == B_RAIL ? rail_altitude(nvid) : 0) >= to) return;
        if (class_of(o) == B_RAIL) {
            ++n.rails;
            f(o, true);
        } else if (at<int>(vid_of(o), V_MAX_HP) > 0 && nvid != VID_MINE && nvid != 250 && nvid != 418) {   // gametact.lgc's WATER_Z_ARRAY, l15's mine
            ++n.units;
            f(o, false);
        }
    });
    return n;
}

float draw_text(int font, float x, float y, const char* text, bool right, int step);   // below

void draw_flood_preview() {
    const Flood& f = mission_flood();
    if (!g_flood_preview || !f.on) return;
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const Box v = view();
    // the squares the kind's tiles cover (none on the map yet: all of them, as OK lays them)
    const int qw = (grid_width() * 8 + 127) / 128, qh = flood_rows(f.to);
    std::vector<char> cover(static_cast<size_t>(qw) * qh, 0);
    bool any = false;
    for_each_object([&](uint8_t* o) {
        if (removed(o) || nvid_of(o) != f.nvid) return;
        const int i = static_cast<int>(std::floor(at<float>(o, O_X) / 128)), j = static_cast<int>(std::floor(at<float>(o, O_Y) / 128));
        if (i >= 0 && i < qw && j >= 0 && j < qh) cover[static_cast<size_t>(j) * qw + i] = 1;
        any = true;
    });
    auto covered = [&](float px, float py, int level) {
        if (!any) return true;
        const int i = static_cast<int>(std::floor(px / 128)), j = static_cast<int>(std::floor((py + level) / 128));
        return i >= 0 && i < qw && j >= 0 && j < qh && cover[static_cast<size_t>(j) * qw + i] != 0;
    };
    FillBatch batch;
    constexpr int STEP = 4;
    for (float y = v.t; ground_ready() && y < v.b; y += STEP) {
        float run = -1;   // the run of flooded cells of this row, from its left
        for (float x = v.l; x <= v.r; x += STEP) {
            const float px = x + cam_x + STEP / 2, py = y + cam_y + STEP / 2;
            const int g = ground_level_at(px, py);
            const bool flooded = x < v.r && g < f.to && covered(px, py, f.to) && !(g < f.from && covered(px, py, f.from));
            if (flooded && run < 0) run = x;
            if (!flooded && run >= 0) {
                fill_rect(run, y, x, (std::min)(y + STEP, v.b), 0x702060ff);
                run = -1;
            }
        }
    }
    each_flooded(f.to, [&](uint8_t* o, bool rail) {
        const float x = at<float>(o, O_X) - cam_x, y = at<float>(o, O_Y) - at<float>(o, O_Z) - cam_y;
        if (x < v.l - 12 || x > v.r + 12 || y < v.t - 12 || y > v.b + 12) return;
        if (rail) {
            fill_diamond(x, y, 5, 0xe0000000);
            fill_diamond(x, y, 3.5f, 0xf0ff3030);
        } else {   // a frame round the unit's place
            fill_rect(x - 9, y - 9, x + 9, y + 9, 0xd0000000);
            fill_rect(x - 8, y - 8, x + 8, y + 8, 0xf0ff3030);
            fill_rect(x - 6, y - 6, x + 6, y + 6, 0x60000000);
        }
    });
    int rx = 0, ry = 0;
    if (map_flood_refuge(rx, ry)) {
        float z = 0;
        for_each_object([&](uint8_t* o) {
            if (!removed(o) && class_of(o) == B_RAIL && std::lround(at<float>(o, O_X)) == rx && std::lround(at<float>(o, O_Y)) == ry) z = at<float>(o, O_Z);
        });
        const float x = rx - cam_x, y = ry - z - cam_y;
        fill_diamond(x, y, 8, 0xe0000000);
        fill_diamond(x, y, 6, 0xf030e030);
        batch.flush();
        draw_text(FONT_TIPS, x + 10, y - 6, ui_text("WordFloodRefuge", "the enemy's refuge"), false, 3);
    }
}

void flood_preview_toggle() {
    const Flood& f = mission_flood();
    if (!f.on) {
        g_flood_preview = false;
        MESSAGE("MsgFloodNone", "rising water's preview (F): the map has no rising water - Mission settings");
        return;
    }
    g_flood_preview = !g_flood_preview;
    // the blue needs the ground's picture as it is drawn (its depths), read as a ground tool reads it; without
    // it (a picture too big to read) only the marks are drawn
    if (g_flood_preview && !ground_paintable(true)) patch::log("edit: rising water's preview without the ground's picture - only the marks");
    const FloodCount n = each_flooded(f.to, [](uint8_t*, bool) {});
    int missed = 0;
    const size_t gates = g_flood_preview ? map_flood_gates(f.to, FLOOD_SHUT, missed).size() : 0;
    if (g_flood_preview)
        MESSAGE("MsgFloodPreview", "rising water's preview (F): on - blue: what level %d floods (from %d), red: %u rails and %u units under it (%u links closed to the enemy's trains), green: the enemy's refuge",
                f.to, f.from, n.rails, n.units, static_cast<unsigned>(gates));
    else
        MESSAGE("MsgFloodPreviewOff", "rising water's preview (F): off");
}

// An arrowhead with its tip at (x, y) pointing the way (ux, uy) (a unit vector), on a dark outline.
void arrowhead(float x, float y, float ux, float uy, float length, float half, uint32_t argb) {
    auto head = [&](float tx, float ty, float len, float w, uint32_t colour) {
        const float bx = tx - ux * len, by = ty - uy * len;
        fill_triangle(tx, ty, bx - uy * w, by + ux * w, bx + uy * w, by - ux * w, colour);
    };
    head(x + ux * 2, y + uy * 2, length + 4, half + 2.5f, 0xe0000000);
    head(x, y, length, half, argb);
}

// A bar across the way (ux, uy) at (x, y): the begin of a line, its tail.
void tail_bar(float x, float y, float ux, float uy, float half, uint32_t argb) {
    auto bar = [&](float w, float t, uint32_t colour) {
        const float ax = x - uy * w, ay = y + ux * w, bx = x + uy * w, by = y - ux * w;   // its two ends
        fill_triangle(ax - ux * t, ay - uy * t, ax + ux * t, ay + uy * t, bx + ux * t, by + uy * t, colour);
        fill_triangle(ax - ux * t, ay - uy * t, bx + ux * t, by + uy * t, bx - ux * t, by - uy * t, colour);
    };
    bar(half + 2, 4.5f, 0xe0000000);
    bar(half, 2.5f, argb);
}

// What a line does, for the status line: the push (flag 1) or one-way (flag 0) line from its begin
// (the bar) to its end (the arrow).
std::string line_effect(const PushLine& l, bool script) {
    std::string text = l.flag ? ui_printf(ui_format("StatusLinePush", "push line %d,%d (bar) -> %d,%d (arrow), flag 1: pushes "
                                                                     "trains the arrows' way, none may go against"),
                                          l.bx, l.by, l.ex, l.ey)
                              : ui_printf(ui_format("StatusLineOneWay", "push line %d,%d (bar) -> %d,%d (arrow), flag 0: no train may "
                                                                        "go against the arrows"),
                                          l.bx, l.by, l.ex, l.ey);
    if (script) text += ui_text("StatusLineScript", " - the script's own (read only)");
    return text;
}

// Whose an editor line is, for the status line: a semaphore's own (the first owner), a factory's or
// repair point's, the level entry (beginning past the map's edge); "" for none of them.
std::string line_owner(int index) {
    const std::vector<PushLine>& lines = mission_push_lines();
    if (index < 0 || index >= static_cast<int>(lines.size())) return "";
    std::string out;
    uint8_t* green = nullptr;
    uint8_t* red_one = nullptr;
    if (!building_lines().count(index))
        for_each_object([&](uint8_t* o) {
            if (owns(o, lines[index])) (red(o) ? red_one : green) = o;
        });
    if (green && red_one)   // a pair: the way in
        out = ui_printf(ui_format("LineOfPair", " - the semaphores' at %.0f,%.0f: the trains going %s come in, none goes back out"),
                        at<float>(green, O_X), at<float>(green, O_Y), way_name(at<int>(green, O_DIRECTION)));
    else if (red_one)
        out = ui_printf(ui_format("LineOfRedPost", " - the red semaphore's at %.0f,%.0f: the trains going %s stop there"),
                        at<float>(red_one, O_X), at<float>(red_one, O_Y), way_name(at<int>(red_one, O_DIRECTION)));
    else if (green)
        out = ui_printf(ui_format("LineOfGreenPost", " - the green semaphore's at %.0f,%.0f: it lets the trains going %s in"),
                        at<float>(green, O_X), at<float>(green, O_Y), way_name(at<int>(green, O_DIRECTION)));
    if (out.empty() && building_lines().count(index)) out = ui_text("LineOfBuilding", " - a factory's or repair point's");
    if (out.empty() && lines[index].no_building) out = ui_text("LineNoBuilding", " - no building's (its panel)");
    if (out.empty() && outside_map(lines[index].bx, lines[index].by)) out = ui_text("LineEntry", " - the level's entry or exit");
    return out;
}

// A line for the status line: a semaphore's by what it does for its trains (and its two points), the
// others by what they do and whose they are.
std::string line_status(const PushLine& shown, bool script, int index) {
    const bool editor = index >= 0 && index < static_cast<int>(mission_push_lines().size());
    const PushLine& l = editor ? mission_push_lines()[index] : shown;   // a red post's indicator names its line
    const std::string owner = line_owner(index);
    if (index >= 0 && !owner.empty() && !building_lines().count(index) && !outside_map(l.bx, l.by) && !(editor && l.no_building))
        return owner.substr(3) + ui_printf(" (%d,%d -> %d,%d)", l.bx, l.by, l.ex, l.ey);   // " - " left out
    return line_effect(l, script) + owner;
}

// The push lines over the track, each in its colour (green for push_flag 1, yellow for 0, light
// blue for the script's own lines the editor does not write; the selected one white): a bar across
// the track at its begin, a small arrow on every link of its way pointing the way it runs and a big
// arrowhead at its end; a line without a way red at its two ends. The line under the cursor is
// described in a status line (g_line_status), the selected one with the tool. With the tool, the
// rail point under the cursor in cyan with its screen coordinates.
std::string g_push_status, g_line_status;
constexpr uint32_t POST_GREEN = 0xd000ff00, POST_RED = 0xe0ff3030;   // the lines of the green and the red posts
float g_line_hover = 0;   // the cursor's distance to the line described in g_line_status

// One line; the cursor near it (within g_line_hover) describes it in g_line_status when `hover`.
void draw_line(const PushLine& l, uint32_t colour, bool script, bool hover, int index = -1, bool stop = false) {
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    float mx, my;
    mouse_on_map(mx, my);
    auto dot_mark = [&](uint8_t* d, float size, uint32_t argb) {
        const float sx = at<int>(d, DOT_X) - cam_x, sy = screen_y(d) - cam_y;
        reinterpret_cast<FillRect_t>(FILL_RECT)(graphics(), nullptr, sx - size, sy - size, sx + size, sy + size, argb);
    };
    const Trace t = trace(l);
    if (t.error || t.path.size() < 2) {
        for (const POINT p : {POINT{l.bx, l.by}, POINT{l.ex, l.ey}}) {
            const float sx = p.x - cam_x, sy = p.y - cam_y;
            reinterpret_cast<FillRect_t>(FILL_RECT)(graphics(), nullptr, sx - 6, sy - 6, sx + 6, sy + 6, 0xe0ff2020);
        }
        return;
    }
    auto point = [&](size_t i, float& x, float& y) {
        x = static_cast<float>(at<int>(t.path[i], DOT_X));
        y = static_cast<float>(screen_y(t.path[i]));
    };
    for (size_t i = 0; i + 1 < t.path.size(); ++i) {
        float ax, ay, bx, by;
        point(i, ax, ay);
        point(i + 1, bx, by);
        const float len = std::hypot(bx - ax, by - ay);
        if (len < 1) continue;
        const float ux = (bx - ax) / len, uy = (by - ay) / len;
        // the cursor's distance to this link (on the screen)
        const float along = (std::max)(0.0f, (std::min)(len, (mx - ax) * ux + (my - ay) * uy));
        const float d = std::hypot(mx - (ax + ux * along), my - (ay + uy * along));
        if (hover && d < g_line_hover) {
            g_line_hover = d;
            g_line_status = line_status(l, script, index);
        }
        if (i + 2 < t.path.size() && len > 14)   // the last link has the big arrowhead
            arrowhead((ax + bx) / 2 - cam_x + ux * 4, (ay + by) / 2 - cam_y + uy * 4, ux, uy, 8, 5, colour);
    }
    for (uint8_t* d : t.path) dot_mark(d, 2, colour);
    float x0, y0, x1, y1;
    point(0, x0, y0);
    point(1, x1, y1);
    float len = (std::max)(1.0f, std::hypot(x1 - x0, y1 - y0));
    tail_bar(x0 - cam_x, y0 - cam_y, (x1 - x0) / len, (y1 - y0) / len, 10, colour);
    point(t.path.size() - 2, x0, y0);
    point(t.path.size() - 1, x1, y1);
    len = (std::max)(1.0f, std::hypot(x1 - x0, y1 - y0));
    arrowhead(x1 - cam_x, y1 - cam_y, (x1 - x0) / len, (y1 - y0) / len, 18, 10, colour);
    if (stop) tail_bar(x1 - cam_x, y1 - cam_y, (x1 - x0) / len, (y1 - y0) / len, 16, POST_RED);   // a red post stops its trains here
}

uint32_t line_colour(const PushLine& l) { return l.flag ? 0xd000ff00 : 0xd0ffff00; }

void draw_push_lines(bool tool) {
    uint8_t* w = world();
    float mx, my;
    mouse_on_map(mx, my);
    g_line_hover = 9;   // the line nearest to the cursor within this
    g_line_status.clear();
    for (const PushLine& l : mission_script_push_lines()) draw_line(l, 0xd0b0b0ff, true, true);
    const std::vector<PushLine>& lines = mission_push_lines();
    // a post's line in its colour: green where a green post lets its trains in, red where only a red one
    // owns it (the way its trains may not go); a red post's stop bar across the line's end
    std::vector<char> green(lines.size(), 0);
    std::vector<uint8_t*> red_post(lines.size(), nullptr);
    const std::set<int> buildings = building_lines();   // never a post's
    for_each_object([&](uint8_t* o) {
        if (removed(o) || nvid_of(o) != VID_SEMAPHORE) return;
        for (size_t i = 0; i < lines.size(); ++i)
            if (!buildings.count(static_cast<int>(i)) && owns(o, lines[i])) {
                if (red(o)) red_post[i] = o;
                else green[i] = 1;
            }
    });
    for (int i = 0; i < static_cast<int>(lines.size()); ++i) {
        const uint32_t selected = i == g_push_selected ? 0xf0ffffff : 0;
        PushLine stop;
        if (red_post[i] && red_indicator(red_post[i], stop))   // a red post: where its trains stop, in front of it
            draw_line(stop, selected ? selected : POST_RED, false, true, i, true);
        if (!red_post[i] || green[i])   // the line itself: a green post's way in, a line of no post
            draw_line(lines[i], selected ? selected : green[i] ? POST_GREEN : line_colour(lines[i]), false, true, i);
    }
    if (g_line_drag.active && g_line_drag.moved) {   // a line's end dragged: the line it would be, in cyan, to the rail point under the cursor
        uint8_t* d = nullptr;
        const PushLine l = dragged_line(mx, my, &d);
        draw_line(l, 0xf000ffff, false, false);
        if (d) {
            const float sx = at<int>(d, DOT_X) - at<float>(w, W_CAMERA_X), sy = screen_y(d) - at<float>(w, W_CAMERA_Y);
            reinterpret_cast<FillRect_t>(FILL_RECT)(graphics(), nullptr, sx - 5, sy - 5, sx + 5, sy + 5, 0xe000ffff);
        }
        const Trace t = trace(l);
        g_line_status = t.error || t.path.size() < 2
                            ? ui_printf(ui_format("StatusLineDragBad", "push line %d,%d -> %d,%d: %s - let go here and it stays as it was"), l.bx,
                                        l.by, l.ex, l.ey, t.error ? push_error(t.error) : ui_text("WordSamePoint", "the same point"))
                            : ui_printf(ui_format("StatusLineDrag", "let go: %s"), line_effect(l, false).c_str());
    }
    if (g_line_status.empty() && g_push_selected >= 0 && g_push_selected < static_cast<int>(lines.size()))
        g_line_status = ui_printf(ui_format("StatusLineSelected", "selected: %s"),
                                  line_status(lines[g_push_selected], false, g_push_selected).c_str());
    if (!tool) return;
    auto dot_mark = [&](uint8_t* d, float size, uint32_t argb) {
        const float sx = at<int>(d, DOT_X) - at<float>(w, W_CAMERA_X), sy = screen_y(d) - at<float>(w, W_CAMERA_Y);
        reinterpret_cast<FillRect_t>(FILL_RECT)(graphics(), nullptr, sx - size, sy - size, sx + size, sy + size, argb);
    };
    char text[160];
    if (uint8_t* d = nearest_dot(static_cast<int>(mx), static_cast<int>(my))) {
        dot_mark(d, 5, 0xe000ffff);
        const POINT p = dot_screen(d);
        std::snprintf(text, sizeof text, ui_format("StatusPush", "Push line: rail point %d,%d%s"), p.x, p.y,
                      g_push_started ? ui_text("StatusPushEnd", " - click the end of the line")
                                     : ui_text("StatusPushBegin", " - click its begin, or an end of a line to select it"));
    } else {
        std::snprintf(text, sizeof text, "%s", ui_text("StatusPushNoTrack", "Push line: no track on the map"));
    }
    if (g_push_started) {
        const float sx = g_push_begin.x - at<float>(w, W_CAMERA_X), sy = g_push_begin.y - at<float>(w, W_CAMERA_Y);
        reinterpret_cast<FillRect_t>(FILL_RECT)(graphics(), nullptr, sx - 6, sy - 6, sx + 6, sy + 6, 0xe000ffff);
    }
    g_push_status = text;
}

// The enemy's trains of the script (start_trains, level_queue: the AI makes them while the level
// runs, so the map has no object for them): the reinforcement point's icon in a red frame where
// a start train starts, a patrol's way along the track in red to a ringed far end, and the frame
// on the enemy's factory (VID 102, army 1) for the trains it builds that attack. The one under
// the cursor goes to the status line.
std::string g_enemy_status;
void draw_screen(int nvid, int frame, float x, float y, int step);   // the bar's pictures, below

// A start train's mark of the script (its icon at the start, the far end of its patrol) under the
// map point x, y: a click there opens CONVERT, not the rail under it.
bool start_mark_at(float x, float y) {
    for (const EnemyTrainMark& t : mission_enemy_trains()) {
        if (t.time) continue;   // the factory's queue: no mark of its own on the track
        if (std::fabs(x - t.x1) < 20 && std::fabs(y - t.y1) < 20) return true;
        if (t.patrol && std::fabs(x - t.x2) < 20 && std::fabs(y - t.y2) < 20) return true;
    }
    return false;
}

void draw_enemy_trains() {
    g_enemy_status.clear();
    const std::vector<EnemyTrainMark> trains = mission_enemy_trains();
    if (trains.empty()) return;
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    float mx, my;
    mouse_on_map(mx, my);
    auto square = [&](float x, float y, float size, uint32_t argb) {
        reinterpret_cast<FillRect_t>(FILL_RECT)(graphics(), nullptr, x - cam_x - size, y - cam_y - size, x - cam_x + size,
                                                y - cam_y + size, argb);
    };
    auto icon = [&](float x, float y) {
        square(x, y, 22, 0xe0ff2020);   // around the icon (36 px)
        square(x, y, 20, 0xc0000000);
        draw_screen(VID_ICONS, 11, x - cam_x, y - cam_y, 2);
    };
    auto hovered = [&](float x, float y) { return std::fabs(mx - x) < 20 && std::fabs(my - y) < 20; };
    auto describe = [](const EnemyTrainMark& t) {
        std::string type = t.type;
        std::replace(type.begin(), type.end(), '_', ' ');
        const std::string what = t.patrol ? ui_printf(ui_format("EnemyPatrol", "patrol %d,%d - %d,%d"), t.x1, t.y1, t.x2, t.y2)
                                          : std::string(ui_text("EnemyAttack", "attack"));
        return t.time ? ui_printf(ui_format("StatusEnemyQueue", "enemy train from its factory after %d s: %s, %s (the script, "
                                                                "File > Mission settings...)"),
                                  t.time, type.c_str(), what.c_str())
                      : ui_printf(ui_format("StatusStartTrain", "enemy start train of the script: %s, %s - a click: CONVERT in "
                                                                "the Arrivals panel makes it a train of the map"),
                                  type.c_str(), what.c_str());
    };
    std::vector<POINT> factories;   // the enemy's, as the screen shows them
    for_each_object([&](uint8_t* o) {
        if (nvid_of(o) == VID_DEPOT && army_of(o) == 1 && !removed(o))
            factories.push_back({static_cast<LONG>(at<float>(o, O_X)), static_cast<LONG>(at<float>(o, O_Y) - at<float>(o, O_Z))});
    });
    std::string built;   // the factory's trains that attack
    for (const EnemyTrainMark& t : trains) {
        if (t.time && !t.patrol) {   // from the factory, wherever it attacks
            built += (built.empty() ? "" : "; ") + describe(t);
            continue;
        }
        if (t.patrol) {
            const Trace way = trace(PushLine{t.x1, t.y1, t.x2, t.y2, 0});
            for (uint8_t* d : way.path)
                square(static_cast<float>(at<int>(d, DOT_X)), static_cast<float>(screen_y(d)), 2, 0xd0ff2020);
            square(static_cast<float>(t.x2), static_cast<float>(t.y2), 8, 0xe0ff2020);
            square(static_cast<float>(t.x2), static_cast<float>(t.y2), 4, 0xe0000000);
            if (hovered(static_cast<float>(t.x2), static_cast<float>(t.y2))) g_enemy_status = describe(t);
        }
        icon(static_cast<float>(t.x1), static_cast<float>(t.y1));   // a start train, or a queue's patrol from its start
        if (hovered(static_cast<float>(t.x1), static_cast<float>(t.y1))) g_enemy_status = describe(t);
    }
    if (built.empty()) return;
    for (const POINT f : factories) {
        icon(static_cast<float>(f.x), static_cast<float>(f.y));
        if (hovered(static_cast<float>(f.x), static_cast<float>(f.y))) g_enemy_status = built;
    }
}

// The Ground height tool: the brush's cells as squares at their height, coloured by it (blue low,
// green 60-80, red high; the track's cells, which it leaves alone, grey). The
// Decals tool: the circle it scatters in, and the decal to place at the cursor.
std::string g_ground_status;
// A tool or a mode chosen: the last one's line goes (it stayed while the mouse was on the bar, which draws no brush).
void clear_ground_status() { g_ground_status.clear(); }

// The colour of a ground level: blue below 65, green about 70 (the new maps' level), red above 75.
uint32_t level_colour(int z) {
    const int r = (std::max)(0, (std::min)(255, (z - 75) * 6)), b = (std::max)(0, (std::min)(255, (65 - z) * 6));
    const int g = (std::max)(60, 255 - (std::max)(r, b));
    return (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | static_cast<uint32_t>(b);
}

// The heights over the whole view (H, and always with the Ground height tool): contour lines every
// 4 levels where the ground crosses one between two cells, drawn at their height in the level's
// colour, every 20 levels brighter and thicker - a hill shows as rings, a slope as close lines.
bool g_show_heights = false;
constexpr int CONTOUR = 4, CONTOUR_MAJOR = 20;

void draw_contours() {
    uint8_t* w = world();
    if (!grid()) return;
    const Box v = view();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    FillBatch batch;   // hundreds of small rectangles: one list of triangles (FillBatch)
    const auto fill = [](void*, void*, float l, float t, float r, float b, uint32_t argb) { fill_rect(l, t, r, b, argb); };
    const int gw = grid_width(), gh = grid_height();
    // the cells below the view may show in it raised: up to the highest ground
    const int cx0 = (std::max)(0, static_cast<int>(std::floor((v.l + cam_x) / 8)) - 1);
    const int cx1 = (std::min)(gw - 2, static_cast<int>((v.r + cam_x) / 8) + 1);
    const int cy0 = (std::max)(0, static_cast<int>(std::floor((v.t + cam_y) / 8)) - 1);
    const int cy1 = (std::min)(gh - 2, static_cast<int>((v.b + cam_y + MAX_Z) / 8) + 1);
    auto band = [](int z) { return z >= 0 ? z / CONTOUR : -((-z + CONTOUR - 1) / CONTOUR); };
    auto line = [&](int a, int b, float sx, float sy, bool vertical) {
        if (band(a) == band(b)) return;
        if (sx < v.l || sx > v.r || sy < v.t || sy > v.b) return;
        const int top = (std::max)(a, b);
        const bool major = band(top) * CONTOUR % CONTOUR_MAJOR == 0;
        const float along = 4.5f, across = major ? 1.0f : 0.75f;
        const uint32_t argb = (major ? 0xd0000000u : 0x90000000u) | (major ? 0xfff0c0 : level_colour(top));
        if (vertical) fill(graphics(), nullptr, sx - across, sy - along, sx + across, sy + along, argb);
        else fill(graphics(), nullptr, sx - along, sy - across, sx + along, sy + across, argb);
    };
    for (int cy = cy0; cy <= cy1; ++cy)
        for (int cx = cx0; cx <= cx1; ++cx) {
            const int z = ground_cell(cx, cy), zr = ground_cell(cx + 1, cy), zd = ground_cell(cx, cy + 1);
            // between this cell and the one to the right: a line across x; below: a line across y
            line(z, zr, cx * 8 + 8 - cam_x, cy * 8 + 4 - (z + zr) / 2.0f - cam_y, true);
            line(z, zd, cx * 8 + 4 - cam_x, cy * 8 + 8 - (z + zd) / 2.0f - cam_y, false);
        }
}

void draw_bed_reach(float mx, float my, float r, bool erase);   // below

// The grid's points around the map point x, y (GRID: ON), on the ground; and a brush's circle there.
void draw_grid_near(float x, float y) {
    if (!g_grid_on || g_grid_size < 2) return;
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    uint8_t* post = vid_by_number(VID_SEMAPHORE);
    const int n = g_grid_size >= 64 ? 2 : 3;
    const float gx = std::round(x / g_grid_size) * g_grid_size, gy = std::round(y / g_grid_size) * g_grid_size;
    for (int j = -n; j <= n; ++j)
        for (int i = -n; i <= n; ++i) {
            const float px = gx + i * g_grid_size, py = gy + j * g_grid_size, pz = ground_z(post, px, py);
            const bool here = i == 0 && j == 0;
            fill(graphics(), nullptr, px - cam_x - (here ? 2.0f : 1.0f), py - pz - cam_y - (here ? 2.0f : 1.0f),
                 px - cam_x + (here ? 2.0f : 1.0f), py - pz - cam_y + (here ? 2.0f : 1.0f), here ? 0xf0ffd040 : 0xa0ffffff);
        }
}

void draw_brush_circle(float x, float y, float r) {
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    for (int k = 0; k < 24; ++k) {
        const float a = k * 6.2831853f / 24, px = x + r * std::cos(a), py = y + r * std::sin(a);
        const float sz = ground_z(vid_by_number(VID_SEMAPHORE), px, py);
        fill(graphics(), nullptr, px - cam_x - 1.5f, py - sz - cam_y - 1.5f, px - cam_x + 1.5f, py - sz - cam_y + 1.5f,
             shift_down() ? 0xe0ff4040 : 0xe0ffffff);
    }
}

void draw_ground_tool(bool heights) {
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    float x, y;
    const rail::Cell c = cursor_cell(x, y);
    char text[320];
    if (heights) {
        const std::set<rail::Cell> track = g_stroke.active ? g_stroke.track : g_track_covered ? std::set<rail::Cell>() : track_cells();
        const int reach = g_radius;   // the brush's cells (the contours show the rest)
        for (int dy = -reach; dy <= reach; ++dy)
            for (int dx = -reach; dx <= reach; ++dx) {
                const int cx = c.first + dx, cy = c.second + dy;
                if (cx < 0 || cx >= grid_width() || cy < 0 || cy >= grid_height()) continue;
                const int z = ground_cell(cx, cy);
                const bool in = dx * dx + dy * dy <= g_radius * g_radius;
                const uint32_t rgb = track.count({cx, cy}) ? 0x808080 : level_colour(z);
                if (!in) continue;
                const float sx = cx * 8 + 4 - cam_x, sy = cy * 8 + 4 - z - cam_y;
                fill(graphics(), nullptr, sx - 2, sy - 2, sx + 2, sy + 2, 0xc0000000u | rgb);
            }
        const rail::Cell ramp_end = g_stroke.gap && in_grid(g_stroke.ramp_to) ? g_stroke.ramp_to : c;
        if (g_stroke.active && g_stroke.brush == Brush::Ramp && in_grid(g_stroke.ramp_from) && in_grid(ramp_end)) {
            // the ramp being dragged: its line at the levels it will give, from its begin to the cursor (over
            // the bar or the rows: to the last cell on the map, where it ends if let go there)
            const rail::Cell a = g_stroke.ramp_from, c = ramp_end;
            const int la = g_stroke.ramp_level, lb = ground_cell(c.first, c.second);
            const int n = (std::max)(1, static_cast<int>(std::hypot(c.first - a.first, c.second - a.second)));
            for (int k = 0; k <= n; ++k) {
                const float t = static_cast<float>(k) / n;
                const float px = (a.first + (c.first - a.first) * t) * 8 + 4, py = (a.second + (c.second - a.second) * t) * 8 + 4;
                const float sz = la + (lb - la) * t;
                fill(graphics(), nullptr, px - cam_x - 2, py - sz - cam_y - 2, px - cam_x + 2, py - sz - cam_y + 2, 0xf0ffd040);
            }
        }
        const bool inside = c.first >= 0 && c.first < grid_width() && c.second >= 0 && c.second < grid_height();
        std::snprintf(text, sizeof text,
                      ui_format("StatusHeight", "Ground height: %s (M), radius %d (Ctrl+wheel), strength %d, edge %s - the ground here %d%s"),
                      brush_name(), g_radius, g_strength, g_hard_edge ? ui_text("WordHard", "hard") : ui_text("WordSoft", "soft"),
                      inside ? ground_cell(c.first, c.second) : 0,
                      g_flatten_level >= 0 ? ui_printf(ui_format("StatusLevelTaken", " - Flatten to %d (Alt+click)"), g_flatten_level).c_str() : "");
    } else if (bed_brush()) {   // the swap of the rails' bed: the circle on the screen, the rails it reaches
        const float mx = static_cast<float>(g_mouse.x), my = static_cast<float>(g_mouse.y), r = bed_brush_reach();
        for (int k = 0; k < 24; ++k) {
            const float a = k * 6.2831853f / 24;
            fill(graphics(), nullptr, mx + r * std::cos(a) - 1.5f, my + r * std::sin(a) - 1.5f, mx + r * std::cos(a) + 1.5f,
                 my + r * std::sin(a) + 1.5f, shift_down() ? 0xe0ff4040 : 0xe0ffffff);
        }
        draw_bed_reach(mx, my, r, shift_down());
        std::snprintf(text, sizeof text,
                      ui_format("StatusBedBrush", "gravel bed: %s - click / drag on the track (dotted: the rails it re-beds), radius %d (Ctrl+wheel, + -) - Shift takes the beds away; %s"),
                      bed_kind_label(g_bed_kind), g_radius,
                      ui_text("WordBedPainted", "painted into the picture"));
    } else {
        const bool scatter = scatter_on(decal_nvid());
        if (scatter || shift_down()) draw_brush_circle(x, y, (std::max)(8.0f * g_radius, 12.0f));
        uint8_t* v = vid_by_number(decal_nvid());
        // where a click puts it: on the grid (one by one), at the height set, turned as shown or as drawn
        float px = x, py = y;
        if (!scatter) grid_snap(px, py);
        draw_grid_near(x, y);
        if (pipe_line_on()) draw_pipe_line();   // the pipeline's line being dragged: its pieces
        else if (v && !shift_down())   // in army 0, the decals' (Stroke.army)
            draw_vid_in(v, frame_for(v, to_step(g_random_turn ? g_random_direction : g_place_direction, at<int>(v, V_ND_DIR))), px - cam_x, py - cam_y,
                        ground_z(v, px, py) + (vid_liftable(v) ? g_place_lift + (random_lift_for(decal_nvid()) ? g_random_lift : 0) : 0), 0);
        const char* name = object_name(decal_nvid());
        std::snprintf(text, sizeof text,
                      ui_format("StatusDecals", "Decals: %s, VID %d ([ ]), direction %d (R / E), radius %d (Ctrl+wheel, + -), spacing %d px (< >) - Shift takes away"),
                      name ? name : "?", decal_nvid(), v ? to_step(g_place_direction, at<int>(v, V_ND_DIR)) : 0, g_radius, g_spacing);
    }
    g_ground_status = text;
}

// Where a gravel bed stroke lands (the Paint tool's GRAVEL BED, the Decals strip's beds): the band's two
// edges along each rail whose line the brush of radius r at the mouse (mx, my) reaches (bed_dab beds
// those), BED_RISE up the screen as ground_bed lays it, and the kind's colour beside the brush.
void draw_bed_reach(float mx, float my, float r, bool erase) {
    const auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y), sx = mx + cam_x, sy = my + cam_y;
    const float half = g_bed_width / 2.0f;
    for_each_object([&](uint8_t* o) {
        if (!plain_rail(o) || std::fabs(at<float>(o, O_X) - sx) > r + 60 || std::fabs(at<float>(o, O_Y) - at<float>(o, O_Z) - sy) > r + 60)
            return;
        const BedRail rail = bed_rail(o);
        if (ground_bed_distance(rail, sx, sy) > r) return;
        float px[24], py[24];
        const int n = ground_bed_path(rail, px, py, 24);
        for (int i = 0; i + 1 < n; ++i) {
            const float ux = px[i + 1] - px[i], uy = py[i + 1] - py[i], len = std::hypot(ux, uy);
            if (len < 0.5f) continue;
            const float nx = -uy / len, ny = ux / len;
            for (float t = 0; t < len; t += 5) {
                const float x = px[i] + ux * t / len - cam_x, y = py[i] + uy * t / len - cam_y;
                for (int side = -1; side <= 1; side += 2)
                    fill(graphics(), nullptr, x + side * nx * half - 1, y + side * ny * half - 1, x + side * nx * half + 1,
                         y + side * ny * half + 1, erase ? 0xe0ff4040 : 0xe0ffd040);
            }
        }
    });
    const uint16_t c = ground_bed_kinds()[g_bed_kind].mean;
    const uint32_t rgb = ((c >> 11) << 19) | (((c >> 5) & 63) << 10) | ((c & 31) << 3);
    fill(graphics(), nullptr, mx + r + 4, my - 8, mx + r + 20, my + 8, 0xff000000);
    fill(graphics(), nullptr, mx + r + 5, my - 7, mx + r + 19, my + 7, 0xff000000 | rgb);
}

// The Paint and Water tools: the brush's circle on the screen (the picture is the screen), the
// texture's colour in a square beside it; the status line.
void draw_paint_tool() {
    const auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    const float mx = static_cast<float>(g_mouse.x), my = static_cast<float>(g_mouse.y), r = static_cast<float>(g_paint_radius);
    const bool erase = shift_down();
    // Water: the squares a dab at the cursor would take from another kind (water_dab_squares, the rule
    // ground_dab replaces by; in a stroke its own squares, level and kind), each outlined where that
    // kind's tile lies - on the 128 grid at its level, on its water -, before and during a stroke; none
    // while the water is taken away (Shift, a stroke of the right button)
    WaterSquares water;
    int replaced = 0;
    if (tool() == Tool::Water) {
        water = water_squares();
        if (!erase && !(g_gstroke.active && g_gstroke.erase)) {
            const bool stroke = g_gstroke.active && g_gstroke.water;
            const WaterKind& k = WATER_KINDS[stroke ? g_gstroke.kind : g_water_kind];
            std::set<std::pair<int, int>> tiles, others;
            if (!stroke) split_water_squares(water, k.nvid, tiles, others);
            float sx, sy;
            mouse_on_map(sx, sy);
            uint8_t* w = world();
            const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
            FillBatch batch;
            auto frame = [&](float l, float t, float rr, float b, float width, uint32_t argb) {
                fill_rect(l, t, rr, t + width, argb);
                fill_rect(l, b - width, rr, b, argb);
                fill_rect(l, t + width, l + width, b - width, argb);
                fill_rect(rr - width, t + width, rr, b - width, argb);
            };
            water_dab_squares(sx, sy, r, stroke ? g_gstroke.level : water_stroke_level(k, water), stroke ? g_gstroke.tiles : tiles,
                              stroke ? g_gstroke.others : others, [&](int i, int j, bool taken) {
                                  if (!taken) return;
                                  ++replaced;
                                  const auto in = water.kinds.find({i, j});
                                  if (in == water.kinds.end()) return;
                                  for (int n : in->second) {
                                      if (n == k.nvid) continue;
                                      const int l = water.level(n);
                                      const float x0 = 128.0f * i - cam_x, y0 = 128.0f * j - l - cam_y;
                                      frame(x0 + 1, y0 + 1, x0 + 127, y0 + 127, 5, 0xd0000000);   // a dark edge: it reads on water, swamp and lava
                                      frame(x0 + 2, y0 + 2, x0 + 126, y0 + 126, 3, 0xffff40ff);
                                  }
                              });
        }
    }
    for (int k = 0; k < 32; ++k) {
        const float a = k * 6.2831853f / 32;
        fill(graphics(), nullptr, mx + r * std::cos(a) - 1.5f, my + r * std::sin(a) - 1.5f, mx + r * std::cos(a) + 1.5f,
             my + r * std::sin(a) + 1.5f, erase ? 0xe0ff4040 : 0xe0ffffff);
    }
    char text[400];
    if (bed_painting()) {
        draw_bed_reach(mx, my, r, erase);
        std::snprintf(text, sizeof text,
                      ui_format("StatusBed", "Track - PAINT BED (dotted: where it goes): %s ([ ]), width %d px, brush %d px (Ctrl+wheel), strength %d, edge %s - %s; the right button puts the original back"),
                      bed_kind_name(g_bed_kind), g_bed_width, g_paint_radius, g_paint_strength,
                      g_paint_hard ? ui_text("WordHard", "hard") : ui_text("WordSoft", "soft"),
                      g_paint_objects ? ui_text("WordBedDecals", "decals under the rails") : ui_text("WordBedPainted", "painted into the picture"));
    } else if (tool() == Tool::Paint) {
        const std::vector<GroundTexture>& t = ground_textures();
        if (g_texture < static_cast<int>(t.size())) {
            const uint16_t c = t[g_texture].mean;
            const uint32_t rgb = ((c >> 11) << 19) | (((c >> 5) & 63) << 10) | ((c & 31) << 3);
            fill(graphics(), nullptr, mx + r + 4, my - 8, mx + r + 20, my + 8, 0xff000000);
            fill(graphics(), nullptr, mx + r + 5, my - 7, mx + r + 19, my + 7, 0xff000000 | rgb);
        }
        std::snprintf(text, sizeof text,
                      ui_format("StatusPaint", "Paint - TEXTURE: %s ([ ]), brush %d px (Ctrl+wheel), strength %d, edge %s - the right button puts the original back"),
                      ground_texture_name(g_texture), g_paint_radius, g_paint_strength,
                      g_paint_hard ? ui_text("WordHard", "hard") : ui_text("WordSoft", "soft"));
        // pictures of mods\textures that could not be taken (also LEFT OUT in the row, which a narrow
        // window shows when this line is cut). No "\t" in the packs' texts: their reader makes it a tab.
        if (const int skipped = ground_own_skipped()) {
            const size_t used = std::strlen(text);
            std::snprintf(text + used, sizeof text - used, ui_format("StatusOwnSkipped", " - own pictures left out: %d (logs\\LocoFix.log)"),
                          skipped);
        }
    } else {
        const WaterKind& k = WATER_KINDS[g_water_kind];
        const int level = water.level(k.nvid);
        std::snprintf(text, sizeof text, ui_format("StatusWater", "Water: %s (W), level %s, brush %d px (Ctrl+wheel, + -) - Shift takes it away"),
                      ui_text(k.key, k.english), level >= 0 ? std::to_string(level).c_str() : ui_text("WordNew", "new"), g_paint_radius);
        if (replaced) {
            const size_t used = std::strlen(text);
            std::snprintf(text + used, sizeof text - used, "%s", ui_text("StatusWaterReplaces", " - replaces the other water in the outlined squares"));
        }
    }
    g_ground_status = text;
}

void circle(uint8_t* o, int frame) {
    uint8_t* w = world();
    draw_vid(vid_by_number(VID_CIRCLE), frame, at<float>(o, O_X) - at<float>(w, W_CAMERA_X),
             at<float>(o, O_Y) - at<float>(w, W_CAMERA_Y), at<float>(o, O_Z));
}

void set_cursor(int type) {
    if (void* c = *reinterpret_cast<void**>(G_CURSOR)) reinterpret_cast<SetInt_t>(CURSOR_SET)(c, nullptr, type);
}

// ---- the bar, in the state bar's look ----

// Graphics_DrawVid locks the back and the depth buffer around every layer 2-4 picture (the
// software sprites) and unlocks them right after it - unless they were already locked when it
// was called, in which case it leaves them locked for the caller. A lock of those surfaces costs
// about a third of a millisecond at 2560x1440, so the bar - some seventy small pictures: the
// icons, the keys' characters - spends most of its frame in locks (19.8 ms of its 28 ms). Locked
// once around the whole bar, they stay locked and every picture after the first costs its pixels
// only. The unlock is the engine's own (EndScene does it the same way before presenting).
// The same goes for text: every character is such a picture, so draw_text locks once for its whole
// text, the status lines once for all of them and the mines' labels once for all; with dgVoodoo a
// lock after Direct3D drawing reads the back buffer back, 30-60 us at 1024x768 ... 1920x1080, and
// a frame of the editor on The Factory took 190-310 of them (12-25 ms in full screen, 2026-11-06).
constexpr uintptr_t SURFACE_LOCK = 0x4123c0;
// Graphics: the software buffers and their pitches (backBufferBits, depthBits, types.txt)
constexpr size_t G_BACK_BUFFER = 0xc04, G_DEPTH_BUFFER = 0xbf8;
constexpr size_t G_BACK_BITS = 0x208, G_BACK_PITCH = 0x214, G_DEPTH_BITS = 0x218, G_DEPTH_PITCH = 0x21c;

using SurfaceLock_t = void*(__stdcall*)(void* surface, int* pitch, unsigned flags);

void unlock_surface(void* s) {   // IDirectDrawSurface7::Unlock, vtable slot 0x80
    if (s) reinterpret_cast<HRESULT(__stdcall*)(void*, void*)>((*reinterpret_cast<void***>(s))[0x80 / 4])(s, nullptr);
}

// In the overlay's part of a frame the lock is ours (fix 61, soft:: above): no lock of the picture, its end puts
// what was drawn on it.
struct SoftwareLock {
    uint8_t* g = static_cast<uint8_t*>(graphics());
    bool back = false, depth = false, soft = false;
    explicit SoftwareLock(bool when = true) {
        if (!g || !when) return;
        back = *reinterpret_cast<void**>(g + G_BACK_BITS) == nullptr;
        depth = *reinterpret_cast<void**>(g + G_DEPTH_BITS) == nullptr;
        if (back && soft::install(g)) {
            soft = true;
            back = depth = false;
            ++soft::g_scopes;
            return;
        }
        lock();
    }
    void lock() {
        if (!g) return;
        const bool color32 = (*reinterpret_cast<uint32_t*>(g) & 2) != 0;   // Graphics.flags COLOR32
        if (back && *reinterpret_cast<void**>(g + G_BACK_BITS) == nullptr) {
            int pitch = 0;
            void* bits = reinterpret_cast<SurfaceLock_t>(SURFACE_LOCK)(
                *reinterpret_cast<void**>(g + G_BACK_BUFFER), &pitch, 0);
            *reinterpret_cast<void**>(g + G_BACK_BITS) = bits;
            *reinterpret_cast<int*>(g + G_BACK_PITCH) = pitch / (color32 ? 4 : 2);
        }
        if (depth && *reinterpret_cast<void**>(g + G_DEPTH_BITS) == nullptr) {
            int pitch = 0;
            void* bits = reinterpret_cast<SurfaceLock_t>(SURFACE_LOCK)(
                *reinterpret_cast<void**>(g + G_DEPTH_BUFFER), &pitch, 0);
            *reinterpret_cast<void**>(g + G_DEPTH_BITS) = bits;
            *reinterpret_cast<int*>(g + G_DEPTH_PITCH) = pitch / 2;
        }
    }
    void unlock() {
        if (!g) return;
        if (soft) {
            soft = false;
            if (--soft::g_scopes == 0) soft::release(g, true);
            else soft::flush();
        }
        if (back && *reinterpret_cast<void**>(g + G_BACK_BITS)) {
            unlock_surface(*reinterpret_cast<void**>(g + G_BACK_BUFFER));
            *reinterpret_cast<void**>(g + G_BACK_BITS) = nullptr;
        }
        if (depth && *reinterpret_cast<void**>(g + G_DEPTH_BITS)) {
            unlock_surface(*reinterpret_cast<void**>(g + G_DEPTH_BUFFER));
            *reinterpret_cast<void**>(g + G_DEPTH_BITS) = nullptr;
        }
    }
    ~SoftwareLock() { unlock(); }
};

// A picture of the bar at a screen point, in front of the scene; each part a step further in
// front than the one under it (Graphics_DrawVid: the depth is z).
// The VID may be hidden (VID flag 0x400: Player_HideStateBar hides the side tiles with the bar,
// status_bar.cpp), which the drawing skips, so it is shown for the call.
void draw_screen_vid(uint8_t* v, int frame, float x, float y, int step);   // below

void draw_screen(int nvid, int frame, float x, float y, int step) {
    const int s = drawn_scale();   // the interface at its scale: the bigger copy, the place times the scale
    draw_screen_vid(s > 1 ? interface_vid(nvid, s) : vid_by_number(nvid), frame, x, y, step);
}

// The same with the VID already the one of the interface's scale (a text's shadow, below).
void draw_screen_vid(uint8_t* v, int frame, float x, float y, int step) {
    const int s = drawn_scale();
    if (!v) return;
    x *= static_cast<float>(s);
    y *= static_cast<float>(s);
    const float z = FRONT + static_cast<float>(step);
    const uint32_t flags = at<uint32_t>(v, V_FLAGS);
    at<uint32_t>(v, V_FLAGS) = flags & ~VID_HIDDEN;
    draw_vid(v, frame, x, y + z, z);
    at<uint32_t>(v, V_FLAGS) = flags;
}

// A text in a font VID, the way Text_Draw writes one: a frame per character (its code), sizeX
// apart, the first character's middle half a character from x; right-aligned with `right`.
float draw_text(int font, float x, float y, const char* text, bool right = false, int step = 5) {
    uint8_t* v = vid_by_number(font);
    if (!v) return x;
    const float w = at<float>(v, V_SIZE_X), h = at<float>(v, V_SIZE_Y);
    const float frames = static_cast<float>(at<short>(v, V_FRAME_COUNT));
    if (right) x -= w * static_cast<float>(std::strlen(text));
    SoftwareLock locked;   // one lock for the whole text, not one a character (a no-op when locked already)
    for (const unsigned char* c = reinterpret_cast<const unsigned char*>(text); *c; ++c, x += w)
        if (*c >= 0x20 && *c < frames) draw_screen(font, *c, x + w / 2, y + h / 2, step);
    return x;
}

// A text on the rows' see-through plate (draw_options, draw_context) with a shadow under it, so it reads over any
// ground the map shows through (paulevs's suggestion on the project's Discord, taken 2026-12-01): the same text
// in a near-black copy of its font one pixel right and one down - one pixel of the font, so s screen pixels at
// the interface's size s, as crisp as the letters. The copy is made when the game is assembled, as the price
// font's for the factory list's counters (tools/patch_data.py SHADOW_FONTS: VIDs 1203-1205, the menu font's
// characters at x1, x2, x3 in a dark grey that is not the fonts' transparent black, every language pack's font
// too); the lit font (VID 7) has the menu font's characters in another colour, so one copy serves both. Not the
// engine's colour shift (the armies' gamma: it would give the fonts per-army palettes the game's own texts are
// drawn with too) nor the characters' masks filled by hand (the frames decoded again): a copy is a second text
// drawn under the same lock. A build without the copy (or another font) draws the text alone, as draw_text.
constexpr int SHADOW_MENU_FONT = 1203;
float draw_text_shadowed(int font, float x, float y, const char* text, int step) {
    uint8_t* v = vid_by_number(font);
    uint8_t* shadow = font == 2 || font == 7 ? vid_by_number(SHADOW_MENU_FONT + drawn_scale() - 1) : nullptr;
    if (!v || !shadow) return draw_text(font, x, y, text, false, step);
    const float w = at<float>(v, V_SIZE_X), h = at<float>(v, V_SIZE_Y);
    const short frames = at<short>(v, V_FRAME_COUNT), shadows = at<short>(shadow, V_FRAME_COUNT);
    SoftwareLock locked;   // the shadow and the text under one lock
    // A space is skipped, the text's as its shadow's: the menu fonts' space is empty (every language pack's), and each
    // character is a picture's call - the rows' texts are a fifth spaces, so the shadow costs that much less.
    const unsigned char* const chars = reinterpret_cast<const unsigned char*>(text);
    float sx = x + 1;
    for (const unsigned char* c = chars; *c; ++c, sx += w)
        if (*c > 0x20 && *c < shadows) draw_screen_vid(shadow, *c, sx + w / 2, y + 1 + h / 2, step);
    for (const unsigned char* c = chars; *c; ++c, x += w)
        if (*c > 0x20 && *c < frames) draw_screen(font, *c, x + w / 2, y + h / 2, step);
    return x;
}

constexpr float LINE_HEIGHT = 14;

// A line of the status in the mouse tips' font, which has its own box behind every
// character - the look of the game's tips.
std::vector<std::pair<float, float>> g_status_ends;   // this frame's status lines: their top, how far right they reach

void status_line(float x, float y, const char* text, int step = 5) {   // step: in front of what (draw_screen)
    UiDrawing ui;
    float cw = 6;
    if (uint8_t* v = vid_by_number(FONT_TIPS)) cw = at<float>(v, V_SIZE_X);
    g_status_ends.push_back({y, x + 2 + cw * (std::strlen(text) + 2)});
    if (vid_by_number(FONT_TIPS)) draw_text(FONT_TIPS, x + 2, y + 1, (std::string(" ") + text + " ").c_str(), false, step);
    else reinterpret_cast<Printf_t>(PRINTF)(graphics(), (x + 6) * drawn_scale(), (y + 2) * drawn_scale(), "%s", text);
}


// The colour an army shows on this map (0 the game's green, 1 red, 2 yellow, 3 black): its own, but with the
// player's side taken (Mission settings) army 0 in that side's colour and that side's army in the green - as
// set_army_gammas colours the units, and as the windows' army socket shows it (editor_panel.cpp). The bar's
// markers show it; the icons of the bar stay the bar's green whatever army they place (the maintainer's choice,
// 2026-11-30: the colour on the markers only).
int army_colour(int army) {
    const int side = mission_player_side() & 3;
    army &= 3;
    return side && army == 0 ? side : side && army == side ? 0 : army;
}
// ---- the bar's upper row: its housing and the two markers ----
//
// The strip of entries 10-19 stands a slot above the base's slots. Its housing is the bar's own: the base's
// picture (VID 450) drawn again a slot higher - its slots under the strip's entries, its brass round them and
// its two round sockets above the knobs - cut to the shape of the base's raised part (the knobs' housing and the
// slots' housing with its rounded cap), so the row ends as the bar's own pieces end, not in a straight cut, and
// runs into the base's top edge. The cut is the engine's clip of software drawing (g_drawClip*): the picture is
// drawn in bands of rows, each clipped to the shape's span on those rows (housing_spans); the bigger copies of
// the picture are the same one enlarged pixel by pixel, so the same spans times the interface's scale.
// In the sockets, two markers: the army chosen for placing (the All objects palette's army row - the Vehicles
// palette's while the Vehicles entry is chosen -, which the bar's side buildings follow too; a click steps it as
// the windows' army socket does) and, of another kind, the player's side of this map (Mission settings'
// "Player's side"; a click opens Mission settings): the army as the windows' army socket (VID 948: the main
// menu's flag in that army's colour on this map, the plain flag as in the missions, lit under the mouse) in the
// big socket, the side as a lamp of its colour in the small one (the maintainer's choice of 2026-11-30).

// The places, from the base's left and top (the interface's screen): the knobs' sockets of the base's picture
// (Player_ShowStateBar's 498 and 499 at the middle - 274 and - 236, the bottom - 19 and - 24) a slot higher
constexpr float BASE_KNOB_SMALL_X = 238, BASE_KNOB_BIG_X = 276;
constexpr float MARK_SMALL_Y = BASE_HEIGHT - 19 - SLOT, MARK_BIG_Y = BASE_HEIGHT - 24 - SLOT;
constexpr float SMALL_R = 9, BIG_R = 17.5f;
// each colour's lamp (ARGB): its light, its middle, its dark
const uint32_t SIDE_LIGHT[4] = {0xffa8f080, 0xffff9080, 0xfffff090, 0xffb0b0b0};
const uint32_t SIDE_MIDDLE[4] = {0xff30b030, 0xffd83020, 0xffe0c020, 0xff303030};
const uint32_t SIDE_DARK[4] = {0xff104010, 0xff501008, 0xff504008, 0xff101010};

// The shape of the base's raised part in its picture (VID 450, 1024 x 50; read off the picture): on each row of
// the copy (0 = its top, a slot above the base's top) the columns from the knobs' housing to the slots' cap.
// Left: the big knob's shoulder (rows 2-8, from x 263 down to 254), the pipe between the knobs (rows 9-16, from
// 236-240) and the small knob's ring (from row 17: a circle round (238.5, 32), 15 px); right: the slots' cap,
// rounded at its top (x 727 to 730). Rows 0-1 of the picture are empty beside the raised part. The copy's rows
// 41 and 42 go on over the base's empty top rows beside the raised part (x < 265 and 727-730), so the ring and
// the cap meet the base's flat top with no gap; over the raised part the copy ends at the base's top.
constexpr int HOUSING_ROWS = 43, RAISED_LEFT = 265, RAISED_RIGHT = 727, CAP_RIGHT = 730;
int housing_left_at(int y) {
    if (y <= 8) return static_cast<int>(std::lround(264 - ((std::max)(y, 2) - 1) * 1.4));
    if (y <= 16) return y == 9 ? 240 : y == 14 ? 238 : y >= 15 ? 237 : 236;
    return static_cast<int>(std::floor(238.5 - std::sqrt((std::max)(0.0, 225.0 - (y - 32) * (y - 32)))));
}
int housing_right_at(int y) { return y <= 1 ? RAISED_RIGHT : y == 2 ? 728 : y <= 4 ? 729 : CAP_RIGHT; }
struct Span {
    int top, bottom, left, right;   // rows [top, bottom) and columns [left, right) of the picture
};
// The bands to draw: the left end, the middle and the right end, rows of the same span joined.
const std::vector<Span>& housing_spans() {
    static std::vector<Span> spans;
    if (!spans.empty()) return spans;
    std::vector<Span> parts[3];
    auto add = [](std::vector<Span>& v, int y, int l, int r) {
        if (!v.empty() && v.back().bottom == y && v.back().left == l && v.back().right == r) ++v.back().bottom;
        else v.push_back({y, y + 1, l, r});
    };
    for (int y = 0; y < HOUSING_ROWS; ++y) {
        add(parts[0], y, housing_left_at(y), RAISED_LEFT);
        if (y < HOUSING_ROWS - 2) add(parts[1], y, RAISED_LEFT, RAISED_RIGHT);   // not over the base's raised part
        add(parts[2], y, RAISED_RIGHT, housing_right_at(y));
    }
    // the small knob's ring whole, its lower rows over the base's top edge too: the player's side lamp sits in it
    // and the ring is drawn on top of the base, not under it (the maintainer's choice of 2026-11-30)
    for (int y = HOUSING_ROWS; y < 32 + 15; ++y) {
        const double half = std::sqrt((std::max)(0.0, 225.0 - (y - 32) * (y - 32)));
        add(parts[0], y, static_cast<int>(std::floor(238.5 - half)), static_cast<int>(std::ceil(238.5 + half)));
    }
    for (const std::vector<Span>& v : parts) spans.insert(spans.end(), v.begin(), v.end());
    return spans;
}

// A disc of filled rows (the interface's screen).
void fill_disc(float cx, float cy, float r, uint32_t argb) {
    for (float y = -r; y < r; y += 1) {
        const float half = std::sqrt((std::max)(0.0f, r * r - (y + 0.5f) * (y + 0.5f)));
        ui_fill(graphics(), nullptr, std::round(cx - half), cy + y, std::round(cx + half), cy + y + 1, argb);
    }
}

// The engine's clip of software drawing (int pixels of the view).
constexpr uintptr_t DRAW_CLIP_LEFT = 0x5d3a64, DRAW_CLIP_TOP = 0x5d3a68, DRAW_CLIP_RIGHT = 0x47f810, DRAW_CLIP_BOTTOM = 0x47f814;
int& clip(uintptr_t at) { return *reinterpret_cast<int*>(at); }

// The housing, under the strip's entries (in draw_bar's lock): true when drawn (else the depot panel's strip,
// VID 497, as before - an objects.res without the bar's picture).
bool draw_upper_housing(const Box& b) {
    if (!vid_by_number(VID_BAR)) return false;
    const int s = drawn_scale();
    const int kept[4] = {clip(DRAW_CLIP_LEFT), clip(DRAW_CLIP_TOP), clip(DRAW_CLIP_RIGHT), clip(DRAW_CLIP_BOTTOM)};
    const float top = b.t - SLOT;   // the copy's top row
    for (const Span& p : housing_spans()) {
        clip(DRAW_CLIP_LEFT) = (std::max)(kept[0], static_cast<int>((b.l + p.left) * s));
        clip(DRAW_CLIP_RIGHT) = (std::min)(kept[2], static_cast<int>((b.l + p.right) * s));
        clip(DRAW_CLIP_TOP) = (std::max)(kept[1], static_cast<int>((top + p.top) * s));
        clip(DRAW_CLIP_BOTTOM) = (std::min)(kept[3], static_cast<int>((top + p.bottom) * s));
        if (clip(DRAW_CLIP_LEFT) < clip(DRAW_CLIP_RIGHT) && clip(DRAW_CLIP_TOP) < clip(DRAW_CLIP_BOTTOM))
            draw_screen(VID_BAR, 0, (b.l + b.r) / 2, (b.t + b.b) / 2 - SLOT, 0);
    }
    clip(DRAW_CLIP_LEFT) = kept[0];
    clip(DRAW_CLIP_TOP) = kept[1];
    clip(DRAW_CLIP_RIGHT) = kept[2];
    clip(DRAW_CLIP_BOTTOM) = kept[3];
    return true;
}

// The army of the marker: the row the chosen entry follows (the Vehicles palette's for its entry, else All
// objects'); -1 as in the missions.
int marker_row() { return army_row_of(entry()) == 1 ? 1 : 0; }
int marker_army() { return panel_palette_army(marker_row()); }

int marker_at(float x, float y);   // below
void draw_markers(const Box& b) {
    if (!vid_by_number(VID_BAR)) return;   // no housing, no sockets
    const float bx = b.l + BASE_KNOB_BIG_X, by = b.t + MARK_BIG_Y;
    const float lx = b.l + BASE_KNOB_SMALL_X, ly = b.t + MARK_SMALL_Y;
    const int army = marker_army(), side = mission_player_side() & 3;
    // the army placed: the windows' army socket (VID 948, editor_panel.cpp): the flag, picture 6 + colour, look 1
    // (lit, chosen), 2 under the mouse - as in the missions the green flag unlit (look 0)
    const POINT m = ui_mouse();
    const bool over = !panel_open() && marker_at(static_cast<float>(m.x), static_cast<float>(m.y)) == 1;
    if (vid_by_number(948))
        draw_screen(948, (6 + (army >= 0 ? army_colour(army) : 0)) * 4 + (over ? 2 : army >= 0 ? 1 : 0), bx, by, 4);
    // the player's side: a lamp of its colour
    fill_disc(lx, ly, SMALL_R + 1, 0xff080808);
    fill_disc(lx, ly, SMALL_R, side == 3 ? 0xff8a8a8a : SIDE_DARK[side]);
    fill_disc(lx, ly, SMALL_R - 1.5f, SIDE_MIDDLE[side]);
    fill_disc(lx - 2.5f, ly - 2.5f, 2.5f, SIDE_LIGHT[side]);
}

// The marker under the point (the interface's screen): 1 the army placed, 2 the player's side, 0 none.
int marker_at(float x, float y) {
    if (!vid_by_number(VID_BAR)) return 0;
    const Box b = bar();
    const float bx = b.l + BASE_KNOB_BIG_X, by = b.t + MARK_BIG_Y, lx = b.l + BASE_KNOB_SMALL_X, ly = b.t + MARK_SMALL_Y;
    if ((x - bx) * (x - bx) + (y - by) * (y - by) <= BIG_R * BIG_R) return 1;
    return (x - lx) * (x - lx) + (y - ly) * (y - ly) <= (SMALL_R + 3) * (SMALL_R + 3) ? 2 : 0;
}

// The upper row's housing (the markers' sockets included), the interface's screen: its shape, row by row.
bool on_upper_row(float x, float y) {
    if (!vid_by_number(VID_BAR)) return false;
    const Box b = bar();
    const int row = static_cast<int>(std::floor(y - (b.t - SLOT)));
    if (row < 0 || row >= HOUSING_ROWS) return false;
    const float px = x - b.l;
    return px >= housing_left_at(row) && px < housing_right_at(row);
}

// The status line's words for a marker under the mouse (the hint beside a control later, windows-ux), nullptr none.
const char* marker_tip(POINT m) {
    static std::string text;
    switch (marker_at(static_cast<float>(m.x), static_cast<float>(m.y))) {
    case 1: {
        const int army = marker_army();
        const char* name = army < 0 ? ui_text("PaletteArmyMissions", "AS IN THE MISSIONS") : ui_text(ARMY_CHOICE_KEYS[army & 3], ARMY_CHOICES[army & 3]);
        text = ui_printf(ui_format("SocketArmy", "Army of what is placed next: %s - a click: the next army"), name);
        return text.c_str();
    }
    case 2: {
        static const char* const KEYS[] = {"SideGreen", "SideRed", "SideYellow", "SideBlack"};
        static const char* const WORDS[] = {"green (the game's)", "red (the enemy's colour)", "yellow (the neutrals' colour)",
                                            "black (the pirates' colour)"};
        const int side = mission_player_side() & 3;
        text = ui_printf(ui_format("MarkerSide", "Player's side on this map: %s - a click: Mission settings"), ui_text(KEYS[side], WORDS[side]));
        return text.c_str();
    }
    default: return nullptr;
    }
}

// A click on a marker: true when it was one. The army placed steps as the windows' socket does (as in the
// missions - All objects only -, ours, the enemy's, the neutrals', the pirates'); the side opens Mission settings.
bool marker_click(POINT m) {
    switch (marker_at(static_cast<float>(m.x), static_cast<float>(m.y))) {
    case 1: {
        const int row = marker_row(), army = panel_palette_army(row);
        const int next = army >= 3 ? (row == 1 ? 0 : -1) : army + 1;
        panel_set_palette_army(row, next);
        patch::log("edit: the army placed %d (the bar's marker)", next);
        return true;
    }
    case 2:   // the player's side: Mission settings on its PLAYER page, where the side is set
        mission_panel_next_player();
        editor_mission_settings();
        return true;
    default: return false;
    }
}

void draw_bar() {
    UiDrawing ui;
    const Box v = ui_view(), b = bar();
    const float y = (b.t + b.b) / 2;
    SoftwareLock locked;   // one lock for every picture of the bar (see above)
    // the base, and its side tiles out to the edges of the view (status_bar.cpp lines them up
    // the same way): the ones next to the base (frames 1 and 2), then the repeated ones (0, 3)
    draw_screen(VID_BAR, 0, (b.l + b.r) / 2, y, 0);
    if (vid_by_number(VID_BAR_SIDE)) {
        for (float x = b.l - SIDE_WIDTH / 2, k = 0; x + SIDE_WIDTH / 2 > v.l; x -= SIDE_WIDTH, ++k)
            draw_screen(VID_BAR_SIDE, k == 0 ? 1 : 0, x, y, 0);
        for (float x = b.r + SIDE_WIDTH / 2, k = 0; x - SIDE_WIDTH / 2 < v.r; x += SIDE_WIDTH, ++k)
            draw_screen(VID_BAR_SIDE, k == 0 ? 2 : 3, x, y, 0);
    }
    // the strip of the entries past the slots, starting over the first slot - in its housing (below)
    float sx, sy;
    entry_cell(SLOTS, sx, sy);
    if (!draw_upper_housing(b)) draw_screen(VID_STRIP, 0, sx - SLOT / 2 + STRIP_WIDTH / 2, sy, 1);
    // the keys and the chosen one framed, in the plates' lock (text is a software picture per
    // character: 60 locks a frame without it)
    for (int i = 0; i < ENTRY_COUNT; ++i) {
        const Entry& e = ENTRIES[i];
        if (e.icon < 0) continue;   // an empty slot
        float x, ey;
        entry_cell(i, x, ey);
        draw_text(FONT_KEYS, x + 18, ey + 9, e.key, true, 4);
    }
    float cx, cy;
    entry_cell(g_entry, cx, cy);
    draw_screen(VID_SLOT_FRAME, 0, cx, cy, 3);
    // the icons last: they are hardware pictures (the atlases are layer 5) and Graphics_DrawVid
    // unlocks the software pair for anything above layer 4 - drawing them between the plates and
    // the keys would unlock the pair that the keys then have to lock again, 60 times over
    locked.unlock();
    for (int i = 0; i < ENTRY_COUNT; ++i) {
        const Entry& e = ENTRIES[i];
        if (e.icon < 0) continue;   // an empty slot
        float x, ey;
        entry_cell(i, x, ey);
        if (vid_by_number(e.atlas)) {
            draw_screen(e.atlas, e.icon, x, ey, 2);
        } else {   // objects.res without the editor's icons: the name
            char label[5];
            std::snprintf(label, sizeof label, "%.4s", label_of(e));
            draw_text(FONT_TIPS, x - 18, ey - 6, label, false, 3);
        }
    }
    // the icons are lit green as the game's (set_army_gammas), which the slot frame does not stand out
    // against: the chosen entry gets a gold frame over its icon's edge, the one under the mouse a thin light one
    const auto frame = [](int i, float t, uint32_t color) {
        float hx, hy;
        entry_cell(i, hx, hy);
        const auto fill = ui_fill;
        const float h = 20;   // on the icon's edge (40 px)
        fill(graphics(), nullptr, hx - h, hy - h, hx + h, hy - h + t, color);
        fill(graphics(), nullptr, hx - h, hy + h - t, hx + h, hy + h, color);
        fill(graphics(), nullptr, hx - h, hy - h, hx - h + t, hy + h, color);
        fill(graphics(), nullptr, hx + h - t, hy - h, hx + h, hy + h, color);
    };
    frame(g_entry, 3, 0xffffd040);
    const int hover = panel_open() ? -1 : mouse_entry();
    if (hover >= 0 && hover != g_entry) frame(hover, 2, 0xd0f0f0e0);
    draw_markers(b);
}

// ---- the minimap ----
//
// The game's minimap in the held editor's bar, at the same place and size as in play (engine.md "The minimap"):
// the frame's picture (VID 464, at the editor's interface size its bigger copies 950 / 951 as far as the screen
// keeps it clear of the bar's controls) in the view's bottom right corner, where Player_ShowStateBar puts it,
// and in it the engine's own Minimap_Draw (minimap.cpp: the rail network's points, the units, buildings and
// factories by army in the colours they show on this map, the view's part brightened). A left click in it puts
// the view's middle there, as Minimap_Click does in play (SetPosition, here at once - the held level runs no
// scroll effect); the right button, an order in play, does nothing here. Over it no tool acts (on_bar).
struct MinimapPlace {
    uint8_t* frame = nullptr;
    int size = 1;
    float left = 0, top = 0, w = 0, h = 0;   // the frame's picture, in the view's pixels
    float ml = 0, mt = 0, mw = 0, mh = 0;    // the map's rectangle in it
};
MinimapPlace minimap_place() {
    MinimapPlace p;
    const Box u = ui_view();
    const float s = static_cast<float>(g_ui);
    const Box v{u.l * s, u.t * s, u.r * s, u.b * s};
    p.size = g_ui;
    p.frame = minimap_editor_frame(p.size, static_cast<int>(v.r - v.l));
    if (!p.frame) return p;
    const short w = at<short>(p.frame, 0x2a6), h = at<short>(p.frame, 0x2a8);
    p.w = w;
    p.h = h;
    p.left = std::floor(v.r - w / 2) - static_cast<float>(w / 2);   // the engine's: its middle at right - width / 2
    p.top = std::floor(v.b - h / 2) - static_cast<float>(h / 2);
    minimap_editor_rect(p.left, p.top, p.size, p.frame, p.ml, p.mt, p.mw, p.mh);
    return p;
}

// Over the frame (the interface's screen).
bool on_minimap(float x, float y) {
    const MinimapPlace p = minimap_place();
    const float s = static_cast<float>(g_ui);
    return p.frame && x * s >= p.left && x * s < p.left + p.w && y * s >= p.top && y * s < p.top + p.h;
}

void draw_minimap() {
    const MinimapPlace p = minimap_place();
    if (!p.frame) return;
    const float z = FRONT + 4;
    draw_vid(p.frame, 0, p.left + p.w / 2, p.top + p.h / 2 + z, z);
    minimap_editor_draw(p.ml, p.mt, p.mw, p.mh, p.size);
}

// A left click on the frame: true when it was there (inside the map's rectangle the view moves there).
bool minimap_click(POINT m) {
    const MinimapPlace p = minimap_place();
    const float s = static_cast<float>(g_ui), x = m.x * s, y = m.y * s;
    if (!p.frame || x < p.left || x >= p.left + p.w || y < p.top || y >= p.top + p.h) return false;
    if (x >= p.ml && x < p.ml + p.mw && y >= p.mt && y < p.mt + p.mh) {
        uint8_t* w = world();
        const float mx = (x - p.ml) * at<float>(w, W_MAP_WIDTH) / p.mw, my = (y - p.mt) * at<float>(w, W_MAP_HEIGHT) / p.mh;
        using SetPosition_t = void(__fastcall*)(void* world, void* edx, float x, float y, int mode);
        reinterpret_cast<SetPosition_t>(0x41c680)(w, nullptr, mx, my, 0);   // SetPosition: the view's middle there
        patch::log("edit: minimap click, the view's middle at %d, %d", static_cast<int>(mx), static_cast<int>(my));
    }
    return true;
}

// ---- the editor's music ----
//
// A held level plays nothing (its script does not run, and the way back from Run the level stops the
// music). A small player in the top right corner of the view plays the files of music\ while the map is
// made (mission_music_files: mus00 ... mus11, not the menu's): the file's name, |< the one before, > to
// play it or || to stop it, >| the next - in the status line's font, the one under the mouse underlined
// and said in the status line. The engine's PlayMusicFile(g_sound, file, loop) (script function 136)
// only names the file (g_sound +0x3d8) and the sound's update starts it, and starts it again when it
// ends, so a file plays on until another is chosen; a stopped one starts from its beginning again
// (StopMusic and the name taken away, editor.cpp's stop_music). Off by default; on or off and the file
// are kept in the registry (EditorMusic, EditorMusicFile, next to FrameLimit), so the editor comes back
// silent unless it was playing. Only the held level has it: a level that runs (Run the level) starts its
// own music (initdefault.lgc's PlayMusicFile(music0) names its file), Play the map is a game of its own,
// and the way back stops the run's music as before; the player then starts its file again. It stands
// on the first line of the top whose status text does not reach it, so it never covers that text.

constexpr uintptr_t G_SOUND_OBJECT = 0x5d3a54, PLAY_MUSIC_FILE = 0x445090;
constexpr size_t SOUND_MUSIC_NAME = 0x3d8;   // g_sound: the music file's name (a String)
using PlayMusicFile_t = int(__fastcall*)(void* sound, void* edx, char** file, int loop);

struct MusicPlayer {
    bool loaded = false, on = false;
    std::string file;   // mus08.ogg
};
MusicPlayer g_music;
struct MusicHit {
    float l, t, r, b;
    int what;   // 0 the name, -1 before, 1 next, 2 play / stop
};
std::vector<MusicHit> g_music_hits;
Box g_music_box{0, 0, 0, 0};

void music_save() {
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, MUSIC_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    const DWORD on = g_music.on;
    RegSetValueExA(key, "EditorMusic", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&on), sizeof on);
    RegSetValueExA(key, "EditorMusicFile", 0, REG_SZ, reinterpret_cast<const BYTE*>(g_music.file.c_str()),
                   static_cast<DWORD>(g_music.file.size() + 1));
    RegCloseKey(key);
}

void music_load() {
    if (g_music.loaded) return;
    g_music.loaded = true;
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, MUSIC_KEY, 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
        DWORD on = 0, size = sizeof on, type = 0;
        if (RegQueryValueExA(key, "EditorMusic", nullptr, &type, reinterpret_cast<BYTE*>(&on), &size) == ERROR_SUCCESS && type == REG_DWORD)
            g_music.on = on != 0;
        char name[64] = "";
        size = sizeof name - 1;
        if (RegQueryValueExA(key, "EditorMusicFile", nullptr, &type, reinterpret_cast<BYTE*>(name), &size) == ERROR_SUCCESS && type == REG_SZ)
            g_music.file = name;
        RegCloseKey(key);
    }
    const std::vector<std::string> files = mission_music_files();
    if (std::find(files.begin(), files.end(), g_music.file) == files.end())   // the first level music (mus00 is the victory's)
        g_music.file = files.empty() ? "" : files.size() > 1 && _stricmp(files[0].c_str(), "mus00.ogg") == 0 ? files[1] : files[0];
    if (g_music.file.empty()) g_music.on = false;
    patch::log("editor music: %s, %s", g_music.file.c_str(), g_music.on ? "on" : "off");
}

const char* music_playing() {   // the file the sound plays now ("" none)
    auto* sound = *reinterpret_cast<uint8_t**>(G_SOUND_OBJECT);
    const char* name = sound ? *reinterpret_cast<const char**>(sound + SOUND_MUSIC_NAME) : nullptr;
    return name ? name : "";
}

// Every frame of the held level: the chosen file playing while the player is on - and nothing playing while it
// is off. A lost run's script plays its music (Loose, menuend.lgc: PlayWAV, which is PlayMusicFile, of mus00) as
// the level ends, and the way back's StopMusic could come before it: the defeat's music went on in the editor
// (#26 point 3). A held level plays only the player's file, so any other is stopped here.
void music_tick() {
    music_load();
    auto* sound = *reinterpret_cast<uint8_t**>(G_SOUND_OBJECT);
    if (!sound) return;
    if (!g_music.on || g_music.file.empty()) {
        if (*music_playing()) {
            patch::log("editor music: %s was playing in the held level (the run's) - stopped", music_playing());
            editor_stop_music();
        }
        return;
    }
    std::string want = "music\\" + g_music.file;
    if (_stricmp(music_playing(), want.c_str()) == 0) return;
    char* name = &want[0];
    reinterpret_cast<PlayMusicFile_t>(PLAY_MUSIC_FILE)(sound, nullptr, &name, 1);
    patch::log("editor music: playing %s (the sound's file now %s)", want.c_str(), music_playing());
}

void music_choose(int step) {
    const std::vector<std::string> files = mission_music_files();
    if (files.empty()) return;
    auto it = std::find(files.begin(), files.end(), g_music.file);
    int i = it == files.end() ? 0 : static_cast<int>(it - files.begin());
    i = (i + step + static_cast<int>(files.size())) % static_cast<int>(files.size());
    g_music.file = files[i];
    music_save();
    MESSAGE("MsgMusicFile", "music: %s%s", g_music.file.c_str(), g_music.on ? "" : ui_text("WordMusicStopped", " (stopped)"));
}

void music_toggle() {
    if (g_music.file.empty()) return;
    g_music.on = !g_music.on;
    music_save();
    if (!g_music.on) editor_stop_music();
    patch::log("editor music: %s %s", g_music.file.c_str(), g_music.on ? "on" : "stopped");
    MESSAGE("MsgMusicOn", "music: %s %s", g_music.file.c_str(), g_music.on ? ui_text("WordMusicPlays", "plays") : ui_text("WordMusicStops", "stopped"));
}

// The player, right-aligned at the top, on the first line its status text leaves free.
void music_draw() {
    UiDrawing ui;
    g_music_hits.clear();
    g_music_box = {0, 0, 0, 0};
    music_load();
    uint8_t* font = vid_by_number(FONT_TIPS);
    if (!font || g_music.file.empty()) return;
    const float cw = at<float>(font, V_SIZE_X), ch = at<float>(font, V_SIZE_Y);
    std::string name = g_music.file;
    if (name.size() > 4 && _stricmp(name.c_str() + name.size() - 4, ".ogg") == 0) name.resize(name.size() - 4);
    const struct {
        std::string text;
        int what;
    } parts[] = {{" " + name + " ", 0}, {" |< ", -1}, {g_music.on ? " || " : " > ", 2}, {" >| ", 1}};
    float width = 0;
    for (const auto& p : parts) width += cw * p.text.size();
    const Box v = ui_view();
    const float right = v.r - 4, left = right - width;
    float top = v.t;
    for (int row = 0; row < 8; ++row, top += LINE_HEIGHT) {
        bool free = true;
        for (const auto& e : g_status_ends)
            if (std::fabs(e.first - top) < 1 && e.second + 8 > left) free = false;
        if (free) break;
    }
    g_music_box = {left - 2, top, right + 2, top + LINE_HEIGHT};
    const auto fill = ui_fill;
    const POINT m = ui_mouse();
    float x = left;
    for (const auto& p : parts) {
        const float w = cw * p.text.size();
        const bool hover = p.what && m.x >= x && m.x < x + w && m.y >= top && m.y < top + LINE_HEIGHT;
        draw_text(FONT_TIPS, x, top + 1, p.text.c_str());
        if (hover) fill(graphics(), nullptr, x + cw, top + ch + 1, x + w - cw, top + ch + 3, 0xfff0e080);
        if (p.what) g_music_hits.push_back({x, top, x + w, top + LINE_HEIGHT, p.what});
        x += w;
    }
}

bool on_music(float x, float y) { return x >= g_music_box.l && x < g_music_box.r && y >= g_music_box.t && y < g_music_box.b; }

// What the button under the mouse does, for the status line, or nullptr.
const char* music_tip(POINT m) {
    static std::string tip;
    for (const MusicHit& h : g_music_hits)
        if (m.x >= h.l && m.x < h.r && m.y >= h.t && m.y < h.b) {
            if (h.what == 2)
                tip = ui_printf(g_music.on ? ui_format("TipMusicStop", "Music: %s plays - a click stops it")
                                           : ui_format("TipMusicPlay", "Music: %s - a click plays it while you edit (the map's own music: Mission settings)"),
                                g_music.file.c_str());
            else
                tip = ui_text(h.what < 0 ? "TipMusicPrevious" : "TipMusicNext", h.what < 0 ? "Music: the file before" : "Music: the next file");
            return tip.c_str();
        }
    return on_music(static_cast<float>(m.x), static_cast<float>(m.y)) ? ui_text("TipMusic", "Music while you edit") : nullptr;
}

// The hint of the player's part under the mouse (shorter than its status line), or nullptr.
const char* music_hint(POINT m) {
    for (const MusicHit& h : g_music_hits)
        if (m.x >= h.l && m.x < h.r && m.y >= h.t && m.y < h.b)
            return h.what < 0 ? ui_text("HintMusicPrevious", "the music file before")
                 : h.what == 1 ? ui_text("HintMusicNext", "the next music file")
                 : g_music.on ? ui_text("HintMusicStop", "stop the music")
                              : ui_text("HintMusicPlay", "play the music while you edit");
    return on_music(static_cast<float>(m.x), static_cast<float>(m.y))
               ? ui_text("HintMusicName", "music while you edit (the map's own: Mission settings)") : nullptr;
}

// A click on the player: true when it was its.
bool music_click(POINT m) {
    if (!on_music(static_cast<float>(m.x), static_cast<float>(m.y))) return false;
    for (const MusicHit& h : g_music_hits)
        if (m.x >= h.l && m.x < h.r && m.y >= h.t && m.y < h.b) {
            if (h.what == 2) music_toggle();
            else music_choose(h.what);
            break;
        }
    return true;
}

// ---- the hint under the cursor ----
//
// The status line explains the tool; a hint is a few words beside the cursor - the keys of the tool
// on the map (or of the bar's entry under the cursor) - in the mouse tips' font as the game's tips,
// shown when the cursor has rested for HINT_DELAY and gone with its next move, never while a button
// is held, a stroke or a drag is under way or a panel is open. The Menu panel's top line turns them
// off and on (EditorHints in the registry next to FrameLimit; on by default).

bool on_options(float x, float y);   // the rows, below
float rows_top();                    // the top of the highest row above the bar (the view's bottom with none)
// ms the cursor rests before the hint: 700 until 2026-11-06, which a tester found too long; any move
// takes it away and starts the rest anew, so it never shows while the cursor goes across a row
constexpr DWORD HINT_DELAY = 350;
bool g_hints_loaded = false, g_hints = true;
POINT g_hint_mouse = {-1, -1};
DWORD g_hint_rest = 0;   // when the cursor came to rest

bool hints_on() {
    if (!g_hints_loaded) {
        g_hints_loaded = true;
        HKEY key;
        if (RegOpenKeyExA(HKEY_CURRENT_USER, MUSIC_KEY, 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
            DWORD on = 1, size = sizeof on, type = 0;
            if (RegQueryValueExA(key, "EditorHints", nullptr, &type, reinterpret_cast<BYTE*>(&on), &size) == ERROR_SUCCESS && type == REG_DWORD)
                g_hints = on != 0;
            RegCloseKey(key);
        }
    }
    return g_hints;
}

void set_hints(bool on) {
    g_hints = on;
    g_hints_loaded = true;
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, MUSIC_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    const DWORD value = on;
    RegSetValueExA(key, "EditorHints", 0, REG_DWORD, reinterpret_cast<const BYTE*>(&value), sizeof value);
    RegCloseKey(key);
}

// The few words of a tool (its key tips).
const char* hint_of(Tool t) {
    switch (t) {
    case Tool::Select: return ui_text("HintSelect", "click: select, drag: move, right: its panel, R / E: turn");
    case Tool::Delete: return ui_text("HintDelete", "click / drag: delete, Shift+click on a rail: its section, Alt+click: its kind");
    case Tool::Track:
        return g_track_bed ? ui_text("HintBed", "drag along the rails: gravel bed, right: original back")
                           : ui_text("HintTrack", "click: start / end, Ctrl+wheel: ramp, V: kind, middle: delete a rail");
    case Tool::Place: return ui_text("HintPlace", "click: place, R / E: turn, Shift: where the cursor is");
    case Tool::Decals:
        return bed_brush() ? ui_text("HintBedBrush", "click / drag on the track: this gravel bed, Shift: beds away")
                           : ui_text("HintDecals", "click / drag: scatter, R / E: turn, [ ]: decal, Shift: take away");
    case Tool::PushLine: return ui_text("HintPushLine", "click: begin, click: end; on a line: Del, T, R, B, drag an end");
    case Tool::Height: return ui_text("HintHeight", "drag: the mode, right: lower, M: mode, Alt+click: level");
    case Tool::Paint: return ui_text("HintPaint", "drag: paint, right: original back, Alt+click: pipette");
    case Tool::Water: return ui_text("HintWater", "drag: water, Shift: take away, W: kind");
    case Tool::Bridges: return ui_text("HintBridges", "drag along its line: a chain, R / E: turn, B: bridge, N: at the track");
    case Tool::Region:
        return g_region_kind ? ui_text("HintSheet", "drag: the sheet's tiles there, Shift+drag: away, LEVEL - +")
                             : ui_text("HintRegion", "drag: its rectangle, right on it: its panel");
    // the strip's two panels (the tester found no hint on them, the last two of its upper row)
    case Tool::Arrivals: return ui_text("HintArrivals", "click: the trains that come during the mission (a panel)");
    case Tool::Settings: return ui_text("HintSettings", "click: the mission's settings - texts, money, weather, music");
    default: return nullptr;
    }
}

bool context_rect(Box& b);   // the object's panel where it stands, below

void draw_hint() {
    const DWORD now = GetTickCount();
    if (g_mouse.x != g_hint_mouse.x || g_mouse.y != g_hint_mouse.y) {   // it moved: gone, the rest starts anew
        g_hint_mouse = g_mouse;
        g_hint_rest = now;
        return;
    }
    if (!hints_on() || now - g_hint_rest < HINT_DELAY || g_mouse.x < 0 || panel_open() || g_drag.active || g_stroke.active ||
        g_gstroke.active || g_sweep.active || GetKeyState(VK_LBUTTON) < 0 || GetKeyState(VK_RBUTTON) < 0)
        return;
    UiDrawing ui;
    const POINT m = ui_mouse();   // in the interface's screen: the hint stands 14 / 22 of it from the cursor, which has the scale too
    const float mx = static_cast<float>(m.x), my = static_cast<float>(m.y);
    // the bar's entries, its Help and Menu buttons and the music player have their hints beside them
    // (draw_control_hint); the plates and the rows none
    if (music_hint(m) || panel_on_help(m) || panel_on_menu(m) || on_bar(mx, my) || on_options(mx, my)) return;
    const char* text = nothing_picked() && tool() == Tool::Place ? ui_text("HintChoose", "click: choose an object in the palette")
                                                                  : hint_of(tool());
    uint8_t* font = vid_by_number(FONT_TIPS);
    if (!text || !*text || !font) return;
    // An object's panel is drawn by Direct3D, which comes out over the software text of a hint drawn
    // after it (issue #9: the panel opened beside the object hid the hint of the cursor on the object).
    // On the panel the map's hint has nothing to say (its rows have their tips in the status line); off
    // it the hint goes to a side of the cursor where the panel is not.
    Box panel{};
    const bool has_panel = context_rect(panel);
    if (has_panel && panel.contains(mx, my)) return;
    const std::string shown = std::string(" ") + text + " ";
    const float cw = at<float>(font, V_SIZE_X), w = cw * shown.size();
    const Box v = ui_view();
    auto place = [&](bool left, bool above, float& x, float& y) {
        x = left ? mx - 14 - w : mx + 14;
        y = above ? my - 22 - LINE_HEIGHT : my + 22;   // below right of the arrow, as the game's tips
        if (x + w > v.r - 2) x = (std::max)(v.l + 2, v.r - 2 - w);
        if (x < v.l + 2) x = v.l + 2;
        if (y + LINE_HEIGHT > v.b - 2) y = my - 22 - LINE_HEIGHT;   // above the bar
        if (y + LINE_HEIGHT > rows_top() - 2) y = rows_top() - 2 - LINE_HEIGHT;   // and above the rows standing on it
        return !has_panel || x + w < panel.l || x > panel.r || y + LINE_HEIGHT < panel.t || y > panel.b;
    };
    float x = 0, y = 0;
    if (!place(false, false, x, y) && !place(true, false, x, y) && !place(false, true, x, y) && !place(true, true, x, y))
        return;   // no side of the cursor is free of the panel
    draw_text(FONT_TIPS, x, y, shown.c_str());
}

// The placing helps' names and the X of the object to place.
const char* raise_name() {
    return g_raise_ground == Raise::Off ? ui_text("WordRaiseOff", "left as it is")
         : g_raise_ground == Raise::Soft ? ui_text("WordRaiseSoft", "raised to them, soft")
                                         : ui_text("WordRaiseHard", "raised to them, hard");
}

int helps_nvid() { return tool() == Tool::Decals ? decal_nvid() : place_nvid(); }

void toggle_scatter() {
    const int nvid = helps_nvid();
    if (!scatter_able(nvid)) {
        MESSAGE("MsgScatterNot", "VID %d is placed one by one (it is not scattered: a unit, building, the track's object, a whole ...)", nvid);
        return;
    }
    const bool on = !scatter_on(nvid);
    if (on == ground_cover(nvid)) g_scatter.erase(nvid);   // back to its default: nothing to keep
    else g_scatter[nvid] = on;
    scatter_save();
    const char* name = object_name(nvid);
    MESSAGE("MsgScatter", "%s (VID %d): %s", name ? name : "?", nvid,
            scatter_on(nvid) ? ui_text("WordScatter", "a drag scatters it (radius: Ctrl+wheel, + -; spacing < >)") : ui_text("WordOneByOne", "placed one by one"));
}

// The status line of the placing helps (the Place tool, the Decals tool's decals).
std::string helps_status() {
    const int nvid = helps_nvid();
    std::string t = ui_printf(ui_format("StatusHelps", "grid (Ctrl+G): %s, onto track (N): %s, height %d (PgUp / PgDn, Home), turn (Q): %s"),
                              g_grid_on ? ui_printf("%d px", g_grid_size).c_str() : ui_text("WordOff", "off"),
                              g_snap_track ? ui_text("WordOn", "on") : ui_text("WordOff", "off"), g_place_lift,
                              g_random_turn ? ui_text("WordRandom", "at random") : ui_text("WordAsShown", "as shown (R / E)"));
    if (scatter_able(nvid))
        t += ui_printf(ui_format("StatusScatter", ", X: %s"), scatter_on(nvid) ? ui_printf(ui_format("WordScatterRadius", "scatter, radius %d, spacing %d px"), g_radius, g_spacing).c_str()
                                                                             : ui_text("WordOneByOneShort", "one by one"));
    return t;
}

// ---- the rows of the ground's tools ----
//
// While the Ground height or the Paint tool is chosen, its options stand in a row of buttons above the
// bar's strip - a dark plate the map shows through, with a thin brass edge (the rows' look), as long as the row, the menu font (VID 2, the lit
// one VID 7 for what is set and what is under the mouse): the Ground height tool's modes, size,
// strength and edge, the Paint tool's textures (their colours; the chosen one framed), size, strength
// and edge. A group that does not fit beside the others goes into a row above. A click on a button
// sets it; the rows are not the map (nothing under them is painted or picked). While an object of the
// palette is to be placed (the All objects and Vehicles entries, the Decals entry) the row is the quick
// strip of the palette's chosen group - for decals after [ ] the Decals tool's list, DECORATIONS -: GROUP n / m:, each object
// its palette icon (VID 944: its own picture fitted into a 40 px cell; the chosen one framed, the one
// under the mouse named right above it), as many as the view's width takes, the rest on pages behind <
// and > (the page follows [ and ], which step through the strip); a click picks the object.

struct OptionItem {
    UiText text;            // a button or a label
    std::string value;      // or a number shown as it is
    int swatch = -1;        // or the colour of a texture (Paint)
    int rail = 0;           // or a kind of rail, its icon (the Track tool)
    int object = 0;         // or an object of the strip, its palette icon (-1 an empty cell)
    int icon = -1;          // a text button's picture before its words: a frame of VID 944 (a kind of water)
    int atlas = 0, frame = 0;   // or a frame of an atlas of 40 px cells (the Bridges tool's pictures)
    bool lit = false, button = false;
    std::function<void()> act;
    const char* tip = nullptr;   // a text button's tip above it (draw_row_tip), as the pictures have their names
};
using OptionGroup = std::vector<OptionItem>;

struct OptionHit {
    float l, t, r, b;
    std::function<void()> act;
    int object = 0;   // the object of a strip's icon
    int rail = 0;     // or a kind of rail of the Track tool's row
    const char* tip = nullptr;   // or a text button's tip
};
std::vector<OptionHit> g_option_hits;    // the buttons where the last frame drew them
std::vector<Box> g_option_rows;          // the rows' boxes
constexpr int OPTION_STEP = 3, CONTEXT_FONT_VID = 2, CONTEXT_FONT_LIT = 7;   // the menu font and its lit one
constexpr float SWATCH = 15;

bool strip_tool() { return tool() == Tool::Decals || (tool() == Tool::Place && is_palette(entry())); }
bool options_tool() { return tool() == Tool::Delete || tool() == Tool::Height || tool() == Tool::Paint || tool() == Tool::Water || tool() == Tool::Track || tool() == Tool::Region || tool() == Tool::Bridges || strip_tool(); }
constexpr float DECAL_ICON = 40;  // a palette icon (VID 944), also a kind of rail's
int g_strip_page = 0;             // the page of the strip above the bar
int g_strip_shown = -1;           // the object the page was last set for
std::string g_strip_name;         // the group the page was last set for

OptionItem option_button(UiText text, bool lit, std::function<void()> act) {
    OptionItem i;
    i.text = text;
    i.lit = lit;
    i.button = true;
    i.act = std::move(act);
    return i;
}

// A text button with a picture of what it chooses before its words (VID 944's frame `icon`, -1: none).
OptionItem option_icon(int icon, UiText text, bool lit, std::function<void()> act) {
    OptionItem i = option_button(text, lit, std::move(act));
    i.icon = icon;
    return i;
}

// A kind of water's icon in VID 944 (after the kinds of rail: tools/patch_data.py WATER_ICON_KINDS, the order of
// WATER_KINDS), -1 when the atlas has none.
int water_icon(int k) {
    const int frame = RAIL_KIND_COUNT + k;
    return k >= 0 && k < WATER_KIND_COUNT && frame < palette_first_frame() ? frame : -1;
}

}  // namespace

// The icon of a water tile's VID (Mission settings' rising liquid, editor_mission_panel.cpp), -1 when none.
int water_tile_icon(int nvid) {
    for (int k = 0; k < WATER_KIND_COUNT; ++k)
        if (WATER_KINDS[k].nvid == nvid) return water_icon(k);
    return -1;
}

namespace {

OptionItem option_label(UiText text) {
    OptionItem i;
    i.text = text;
    return i;
}

OptionItem option_value(int v) {
    OptionItem i;
    i.value = std::to_string(v);
    return i;
}

// - value + (a click on - or +, `step` a click, within the limits)
OptionGroup option_number(UiText label, int& value, int low, int high, int step, const char* key, const char* english) {
    OptionGroup g{option_label(label)};
    int* v = &value;
    g.push_back(option_button({nullptr, "-"}, false, [=] {
        *v = (std::max)(low, *v - step);
        message_by([&] { return ui_printf(ui_format(key, english), *v); });
    }));
    g.push_back(option_value(value));
    g.push_back(option_button({nullptr, "+"}, false, [=] {
        *v = (std::min)(high, *v + step);
        message_by([&] { return ui_printf(ui_format(key, english), *v); });
    }));
    return g;
}

OptionGroup option_edge(bool& hard) {
    bool* h = &hard;
    return {option_label({"OptEdge", "EDGE:"}),
            option_button({"OptSoft", "SOFT"}, !hard, [h] {
                *h = false;
                MESSAGE("MsgEdge", "edge: %s", ui_text("WordSoft", "soft"));
            }),
            option_button({"OptHard", "HARD"}, hard, [h] {
                *h = true;
                MESSAGE("MsgEdge", "edge: %s", ui_text("WordHard", "hard"));
            })};
}

void choose_decal(int k);   // the Decals tool's decal, below

// The strip's list: the group chosen in the All objects palette (after [ ]: the decals, DECORATIONS), or for
// the Vehicles entry every vehicle, group after group.
struct Strip {
    std::vector<int> nvids, armies;
    std::string name;                  // the group's (VEHICLES for the vehicles)
    std::vector<std::string> groups;   // each object's group, for the label
    int chosen = 0;                    // the nvid framed
};

Strip strip() {
    Strip s;
    panel_strip(palette_of(entry()), s.nvids, s.armies, s.name, s.groups);
    s.chosen = g_picked_nvid[palette_of(entry())];
    return s;
}

int strip_index(const Strip& s) {   // the chosen object's place in the strip, -1 when it is not there
    const auto found = std::find(s.nvids.begin(), s.nvids.end(), s.chosen);
    return found == s.nvids.end() ? -1 : static_cast<int>(found - s.nvids.begin());
}

void strip_pick(const Strip& s, int k) {   // the strip's object k picked, as the palette picks it
    if (k < 0 || k >= static_cast<int>(s.nvids.size())) return;
    edit_pick_object(s.nvids[k], s.armies[k]);
}

// The strip above the bar: GROUP n / m: (the chosen object's group and its place in the strip - for the
// vehicles among all of them), < the icons of a page >.
OptionGroup strip_group() {
    OptionGroup g;
    const Strip s = strip();
    const int n = static_cast<int>(s.nvids.size());
    if (!n) return g;
    const int chosen = strip_index(s);
    float cw = 8;
    if (uint8_t* font = vid_by_number(CONTEXT_FONT_VID)) cw = at<float>(font, V_SIZE_X);
    const Box v = ui_view();
    OptionItem label;
    const char* format = ui_format("OptStrip", "%s %d / %d:");
    label.value = chosen >= 0 ? ui_printf(format, s.groups[chosen].c_str(), chosen + 1, n) : s.name + ":";
    if (std::find_if(s.groups.begin(), s.groups.end(), [&](const std::string& o) { return o != s.groups[0]; }) != s.groups.end()) {
        // several groups (the vehicles): as wide as the widest label, so the icons and the arrows stay
        // where they are when the chosen object's group changes
        size_t widest = s.name.size() + 1;
        for (const std::string& group : s.groups) widest = (std::max)(widest, ui_printf(format, group.c_str(), n, n).size());
        label.value.resize((std::max)(widest, label.value.size()), ' ');
    }
    const float room = (v.r - v.l) - 40 - 24 - 2 * (2 * cw) - (label.value.size() + 1) * cw;   // the strip's ends, the arrows, the label
    const int per = (std::max)(1, (std::min)(n, static_cast<int>(room / (DECAL_ICON + 4))));
    const int pages = (n + per - 1) / per;
    if (s.chosen != g_strip_shown || s.name != g_strip_name) {   // another object or group: its page
        g_strip_page = chosen >= 0 ? chosen / per : 0;
        g_strip_shown = s.chosen;
        g_strip_name = s.name;
    }
    g_strip_page = (std::max)(0, (std::min)(pages - 1, g_strip_page));
    g.push_back(label);
    auto page = [pages](int step) {
        return [pages, step] { g_strip_page = (g_strip_page + step + pages) % pages; };
    };
    if (pages > 1) g.push_back(option_button({nullptr, "<"}, false, page(-1)));
    for (int k = g_strip_page * per; k < (std::min)(n, (g_strip_page + 1) * per); ++k) {
        OptionItem i;
        i.object = s.nvids[k];
        i.lit = k == chosen;
        i.button = true;
        i.act = [s, k] { strip_pick(s, k); };
        g.push_back(i);
    }
    if (pages > 1)   // the last page as wide as the others, so the arrows stay where they are
        for (int k = n; k < pages * per && g_strip_page == pages - 1; ++k) {
            OptionItem empty;
            empty.object = -1;
            g.push_back(empty);
        }
    if (pages > 1) g.push_back(option_button({nullptr, ">"}, false, page(1)));
    return g;
}

// The Paint tool's textures: a swatch each (its mean colour, the chosen one framed, its name right above
// it under the mouse as the strip's icons have theirs), cut into groups no wider than the view takes,
// as even as they can be, so the layout puts each on a row of its own when they do not fit beside the
// others, and no row runs off the view (the game's 25 are 500 px: one row even at 640 x 480 or at three
// times on 2560 x 1440; up to 32 own pictures after them can take two). The player's own pictures
// (mods\textures) follow in groups of their own, the first labelled OWN:, then LEFT OUT: n when any
// picture there could not be taken.
std::vector<OptionGroup> texture_groups() {
    std::vector<OptionGroup> groups;
    const std::vector<GroundTexture>& t = ground_textures();
    std::vector<int> game, own;
    for (int k = 0; k < static_cast<int>(t.size()); ++k)
        if (t[k].available) (t[k].own ? own : game).push_back(k);
    float cw = 8;
    if (uint8_t* font = vid_by_number(CONTEXT_FONT_VID)) cw = at<float>(font, V_SIZE_X);
    const Box v = ui_view();
    const float room = (v.r - v.l) - 40 - 24;   // layout_options' room, less the strip's ends
    auto add = [&](const std::vector<int>& shown, const OptionItem* label) {
        if (shown.empty()) return;
        const float label_w = label ? std::strlen(label->text.get()) * cw + cw : 0;   // option_width's
        const int n = static_cast<int>(shown.size());
        const int fit = (std::max)(1, static_cast<int>((room - label_w) / (SWATCH + 5)));
        const int rows = (n + fit - 1) / fit, per = (n + rows - 1) / rows;
        for (int r = 0; r < rows; ++r) {
            OptionGroup g;
            if (label && r == 0) g.push_back(*label);
            for (int j = r * per; j < (std::min)(n, (r + 1) * per); ++j) {
                const int k = shown[j];
                OptionItem i;
                i.swatch = k;
                i.lit = g_texture == k;
                i.button = true;
                i.tip = ground_texture_name(k);
                i.act = [k] {
                    g_texture = k;
                    MESSAGE("MsgTexture", "texture: %s", ground_texture_name(g_texture));
                };
                g.push_back(i);
            }
            groups.push_back(g);
        }
    };
    add(game, nullptr);
    const OptionItem label = option_label({"OptOwnTextures", "OWN:"});
    add(own, &label);
    if (const int skipped = ground_own_skipped()) {   // pictures of mods\textures that could not be taken
        OptionItem i = option_button({nullptr, ""}, false, [skipped] {
            MESSAGE("MsgOwnSkipped", "own pictures left out: %d - logs\\LocoFix.log says which and why", skipped);
        });
        i.value = ui_printf(ui_format("OptOwnSkipped", "LEFT OUT: %d"), skipped);
        i.tip = ui_text("TipOwnSkipped", "own pictures that could not be taken - logs\\LocoFix.log says which and why");
        if (own.empty()) groups.push_back({label, i});
        else groups.push_back({i});
    }
    return groups;
}

// How the chosen texture is laid (ground_texture_lay: each texture its own, kept while the game runs, not
// in the map): TURN 0 / 90 / 180 / 270 degrees clockwise (R / E) and LAYING side by side or mirrored - a
// game texture starts at 0 and mirrored (as the game lays it), an own picture at 0 and side by side.
bool texture_turning() {
    if (tool() != Tool::Paint) return false;
    const std::vector<GroundTexture>& t = ground_textures();
    return g_texture >= 0 && g_texture < static_cast<int>(t.size()) && t[g_texture].available;
}

void texture_lay_message() {
    const TextureLay lay = ground_texture_lay(g_texture);
    MESSAGE("MsgTextureLay", "texture %s: turned %d degrees (R / E), laid %s", ground_texture_name(g_texture), lay.turn * 90,
            lay.mirrored ? ui_text("WordMirrored", "mirrored") : ui_text("WordSideBySide", "side by side"));
}

void turn_texture(int steps) {
    if (ground_textures()[g_texture].meadow) return;   // not turned (R / E turn nothing else either)
    TextureLay lay = ground_texture_lay(g_texture);
    lay.turn = (lay.turn + steps % 4 + 4) & 3;
    ground_set_texture_lay(g_texture, lay);
    texture_lay_message();
}

std::vector<OptionGroup> texture_lay_groups() {
    if (!texture_turning() || ground_textures()[g_texture].meadow) return {};   // the meadow: drawn where it lies
    const TextureLay lay = ground_texture_lay(g_texture);
    static const char* const DEGREES[] = {"0", "90", "180", "270"};
    OptionGroup turn{option_label({"OptTurn", "TURN:"})};
    for (int q = 0; q < 4; ++q)
        turn.push_back(option_button({nullptr, DEGREES[q]}, lay.turn == q, [q] {
            TextureLay l = ground_texture_lay(g_texture);
            l.turn = q;
            ground_set_texture_lay(g_texture, l);
            texture_lay_message();
        }));
    auto laying = [](bool mirrored) {
        return [mirrored] {
            TextureLay l = ground_texture_lay(g_texture);
            l.mirrored = mirrored;
            ground_set_texture_lay(g_texture, l);
            texture_lay_message();
        };
    };
    return {turn, {option_label({"OptLaying", "LAYING:"}), option_button({"OptSideBySide", "SIDE BY SIDE"}, !lay.mirrored, laying(false)),
                   option_button({"OptMirrored", "MIRRORED"}, lay.mirrored, laying(true))}};
}

// The Track tool's PAINT BED (until 2026-11-30 the Paint tool's GRAVEL BED mode, its rows as they were there): the
// game's bed objects (the four beds as their pictures, the chosen one framed - the same kind LAY TRACK's row and B
// give new track) or the band painted into the picture, its kind, the brush's size (the band: its strength and
// edge), UNDER THE WHOLE TRACK.
void bed_groups(std::vector<OptionGroup>& groups) {
    groups.push_back({option_label({"OptBedLays", "LAYS:"}),
                      option_button({"OptBedObjects", "OBJECTS"}, g_paint_objects, [] {
                          g_paint_objects = true;
                          MESSAGE("MsgBedObjects", "paint: the bed objects of the game (%s) swapped under the rails the brush goes over", bed_kind_name(g_bed_kind));
                      }),
                      option_button({"OptBedBand", "BAND"}, !g_paint_objects, [] {
                          g_paint_objects = false;
                          MESSAGE("MsgBedBand", "paint: a band of gravel (%s) painted into the picture under the rails the brush goes over", bed_kind_name(g_bed_kind));
                      })});
    OptionGroup kinds{option_label({"OptBedKind", "KIND:"})};
    const UiText NAMES[BED_KINDS] = {{"OptBedMeadow", "MEADOW"}, {"OptBedIce", "ICE"}, {"OptBedVolcanic", "VOLCANIC"},
                                     {"OptBedDesert", "DESERT"}};
    for (int k = 0; k < BED_KINDS; ++k) {
        if (!g_paint_objects && !ground_bed_kinds()[k].available) continue;
        OptionItem i = option_button(NAMES[k], g_bed_kind == k, [k] {
            set_bed_kind(k);
            MESSAGE("MsgBedKind", "gravel bed: %s (VID %d, also under new track)", bed_kind_name(k), BEDS[k]);
        });
        if (g_paint_objects) {   // its own picture instead of the name
            i.text = UiText{nullptr, ""};
            i.object = BEDS[k];
        }
        kinds.push_back(i);
    }
    groups.push_back(kinds);
    if (!g_paint_objects)
        groups.push_back(option_number({"OptBedWidth", "WIDTH:"}, g_bed_width, MIN_BED_WIDTH, MAX_BED_WIDTH, BED_WIDTH_STEP,
                                       "MsgBedWidth", "gravel bed: %d px wide"));
    groups.push_back(option_number({"OptSize", "SIZE:"}, g_paint_radius, MIN_PAINT_RADIUS, MAX_PAINT_RADIUS, PAINT_STEP,
                                   "MsgBrushSize", "brush %d px"));
    if (!g_paint_objects) {   // the objects have no strength or edge
        groups.push_back(option_number({"OptStrength", "STRENGTH:"}, g_paint_strength, MIN_STRENGTH, MAX_STRENGTH, 1, "MsgStrength",
                                       "strength %d"));
        groups.push_back(option_edge(g_paint_hard));
    }
    groups.push_back({option_button({"OptBedWhole", "UNDER THE WHOLE TRACK"}, false, [] { bed_whole_track(); })});
}

// The Bridges tool's row: BRIDGE: its pictures (a click picks one, B), TURN: the chosen one's four looks as
// pictures (R / E), HEIGHT: AT THE TRACK (N) and the height set - n + (PgUp / PgDn); the Track tool's ONTO
// BRIDGES: ON / OFF.
OptionGroup bridge_height_group();
std::vector<OptionGroup> bridge_groups() {
    std::vector<OptionGroup> groups;
    OptionGroup kinds{option_label({"OptBridge", "BRIDGE:"})};
    for (int k = 0; k < static_cast<int>(bridges::kinds().size()); ++k) {
        OptionItem i;
        i.atlas = VID_EDITOR_BRIDGES;
        i.frame = BRIDGE_ICON_KINDS + k;
        i.lit = g_bridge_kind == k;
        i.button = true;
        i.tip = bridge_name(bridges::kinds()[k]);
        i.act = [k] { set_bridge_kind(k); };
        kinds.push_back(i);
    }
    groups.push_back(kinds);
    OptionGroup looks{option_label({"OptTurn", "TURN:"})};
    for (int l = 0; l < bridges::LOOKS; ++l) {
        OptionItem i;
        i.atlas = VID_EDITOR_BRIDGES;
        i.frame = BRIDGE_ICON_LOOKS + g_bridge_kind * bridges::LOOKS + l;
        i.lit = g_bridge_look[g_bridge_kind] == l;
        i.button = true;
        i.tip = look_name(bridge_kind().looks[l].axis);
        i.act = [l] { set_bridge_look(l); };
        looks.push_back(i);
    }
    groups.push_back(looks);
    groups.push_back(bridge_height_group());
    return groups;
}

// HEIGHT: the three ways and - n + (the Bridges tool's, and the Track tool's with a bridge under the rails).
OptionGroup bridge_height_group() {
    OptionGroup height{option_label({"OptBridgeHeight", "HEIGHT:"}),
                       option_button({"OptBridgeAtTrack", "AT THE TRACK"}, g_bridge_height == BridgeHeight::Track, [] { set_bridge_height(BridgeHeight::Track); }),
                       option_button({"OptBridgeAbove", "ABOVE GROUND"}, g_bridge_height == BridgeHeight::Above, [] { set_bridge_height(BridgeHeight::Above); }),
                       option_button({"OptBridgeOnGround", "ON THE GROUND"}, g_bridge_height == BridgeHeight::Ground, [] { set_bridge_height(BridgeHeight::Ground); }),
                       option_button({nullptr, "-"}, false, [] { set_bridge_lift(g_bridge_lift - 4); }), option_value(g_bridge_lift),
                       option_button({nullptr, "+"}, false, [] { set_bridge_lift(g_bridge_lift + 4); })};
    height[1].tip = ui_text("TipBridgeAtTrack", "near a track: on its line, the deck at the rails' level (N)");
    height[2].tip = ui_text("TipBridgeAbove", "the pillars on the ground under the chain; over water the deck stands above it (N)");
    height[3].tip = ui_text("TipBridgeOnGround", "one height for the chain: the ground where the press is (N)");
    return height;
}

OptionGroup track_bridges_group() {
    OptionGroup g{option_label({"OptTrackBridges", "ONTO BRIDGES:"}), option_button({"OptOn", "ON"}, g_track_bridges, [] { set_track_bridges(true); }),
                  option_button({"OptOff", "OFF"}, !g_track_bridges, [] { set_track_bridges(false); })};
    g[1].tip = ui_text("TipTrackBridgesOn", "over a bridge's deck the rails go onto it, at its level and along it");
    g[2].tip = ui_text("TipTrackBridgesOff", "the rails keep the line's level over bridges");
    return g;
}

// The Delete tool's row: TAKES: ALL / THIS KIND / RAILS / PLANTS, DECOR / BUILDINGS / UNITS, TRAINS / EFFECTS
// and ARMY: ALL / OURS / ENEMY / NEUTRAL / PIRATES (the Delete tool's filter, above).
std::vector<OptionGroup> delete_groups() {
    OptionGroup kinds{option_label({"OptDelTakes", "TAKES:"})};
    const struct {
        DelKind kind;
        const char* key;
        const char* english;
        const char* tip_key;
        const char* tip;
    } KINDS[] = {
        {DelKind::All, "OptDelAll", "ALL", "TipDelAll", "everything under the cursor, as before"},
        {DelKind::ThisKind, "OptDelThisKind", "THIS KIND", "TipDelThisKind", "one kind of object only: Alt+click an object to choose it"},
        {DelKind::Rails, "OptDelRails", "RAILS", "TipDelRails", "rails only (Shift+click: a whole section)"},
        {DelKind::Decor, "OptDelDecor", "PLANTS, DECOR", "TipDelDecor", "plants, trees, stones, decorations and decals"},
        {DelKind::Buildings, "OptDelBuildings", "BUILDINGS", "TipDelBuildings", "factories, repair points, forts, mining plants, citadels"},
        {DelKind::Units, "OptDelUnits", "UNITS, TRAINS", "TipDelUnits", "units, robots, creatures and the cars of the trains"},
        {DelKind::Effects, "OptDelEffects", "EFFECTS", "TipDelEffects", "fire, smoke, generators, regions and light spots"},
    };
    for (const auto& k : KINDS) {
        const DelKind kind = k.kind;
        OptionItem i = option_button({k.key, k.english}, g_del_kind == kind, [kind] { set_delete_kind(kind); });
        if (kind == DelKind::ThisKind && g_del_vid) {   // the kind chosen, its picture
            static std::string named;
            const char* name = object_name(g_del_vid);
            named = ui_printf(ui_format("TipDelVid", "VID %d (%s) - Alt+click another object to change it"), g_del_vid,
                              name ? name : ui_printf("VID %d", g_del_vid).c_str());
            i.tip = named.c_str();
        } else {
            i.tip = ui_text(k.tip_key, k.tip);
        }
        kinds.push_back(i);
        if (kind == DelKind::ThisKind && g_del_vid && palette_icon(g_del_vid) >= 0) {
            OptionItem icon;
            icon.object = g_del_vid;
            icon.lit = g_del_kind == DelKind::ThisKind;
            icon.button = true;
            icon.act = [] { set_delete_kind(DelKind::ThisKind); };
            kinds.push_back(icon);
        }
    }
    OptionGroup armies{option_label({"OptDelArmy", "ARMY:"}),
                       option_button({"OptDelAnyArmy", "ALL"}, g_del_army < 0, [] { set_delete_army(-1); })};
    armies.back().tip = ui_text("TipDelAnyArmy", "any army, and what has none");
    const UiText ARMIES[] = {{"CtxOurs", "OURS"}, {"CtxEnemy", "ENEMY"}, {"CtxNeutral", "NEUTRAL"}, {"CtxPirates", "PIRATES"}};
    for (int a = 0; a < 4; ++a) {
        armies.push_back(option_button(ARMIES[a], g_del_army == a, [a] { set_delete_army(a); }));
        armies.back().tip = ui_text("TipDelArmy", "only what belongs to this army: units, trains, buildings and their guns");
    }
    return {kinds, armies};
}

std::vector<OptionGroup> option_groups() {
    std::vector<OptionGroup> groups;
    if (strip_tool()) {
        groups.push_back(strip_group());
        if (bed_brush() || nothing_picked()) return groups;
        // the placing helps (above the strip: the strip takes the row's width)
        const int nvid = helps_nvid();
        OptionGroup grid{option_label({"OptGrid", "GRID:"}),
                         option_button({"OptOff", "OFF"}, !g_grid_on, [] { g_grid_on = false; MESSAGE("MsgGrid", "placing on a grid of %d px (Ctrl+G): %s", g_grid_size, ui_text("WordOff", "off")); }),
                         option_button({"OptOn", "ON"}, g_grid_on, [] { g_grid_on = true; MESSAGE("MsgGrid", "placing on a grid of %d px (Ctrl+G): %s", g_grid_size, ui_text("WordOn", "on")); })};
        for (OptionItem& i : option_number({nullptr, ""}, g_grid_size, MIN_GRID, MAX_GRID, GRID_STEP, "MsgGridSize", "grid %d px"))
            if (i.button || !i.value.empty()) grid.push_back(i);
        groups.push_back(grid);
        if (tool() == Tool::Place)
            groups.push_back({option_label({"OptSnapTrack", "ONTO TRACK:"}),
                              option_button({"OptOff", "OFF"}, !g_snap_track, [] { g_snap_track = false; MESSAGE("MsgSnapTrack", "objects onto a nearby track's line (N): %s", ui_text("WordOff", "off")); }),
                              option_button({"OptOn", "ON"}, g_snap_track, [] { g_snap_track = true; MESSAGE("MsgSnapTrack", "objects onto a nearby track's line (N): %s", ui_text("WordOn", "on")); })});
        if (scatter_able(nvid)) {
            const bool on = scatter_on(nvid);
            groups.push_back({option_label({"OptPlaceHow", "PLACE:"}),
                              option_button({"OptOne", "ONE"}, !on, [on] { if (on) toggle_scatter(); }),
                              option_button({"OptScatter", "SCATTER"}, on, [on] { if (!on) toggle_scatter(); })});
            if (on) {
                groups.push_back(option_number({"OptSize", "SIZE:"}, g_radius, 0, MAX_RADIUS, 1, "MsgRadius", "radius %d"));
                groups.push_back(option_number({"OptSpacing", "SPACING:"}, g_spacing, MIN_SPACING, MAX_SPACING, SPACING_STEP, "MsgSpacing", "spacing %d px"));
            }
        }
        uint8_t* v = vid_by_number(nvid);
        if (v && at<int>(v, V_ND_DIR) > 1 && turn_free(nvid))
            groups.push_back({option_label({"OptTurn", "TURN:"}),
                              option_button({"OptAsShown", "AS SHOWN"}, !g_random_turn, [] { g_random_turn = false; MESSAGE("MsgRandomTurn", "turn of the objects placed (Q): %s", ui_text("WordAsShown", "as shown (R / E)")); }),
                              option_button({"OptRandom", "RANDOM"}, g_random_turn, [] { g_random_turn = true; roll_turn(); MESSAGE("MsgRandomTurn", "turn of the objects placed (Q): %s", ui_text("WordRandom", "at random")); })});
        if (vid_liftable(v))
            groups.push_back(option_number({"OptHeight", "HEIGHT:"}, g_place_lift, MIN_LIFT, MAX_LIFT, LIFT_STEP, "MsgPlaceLift",
                                           "the object to place: %d above the ground (PgUp / PgDn, Home: on the ground)"));
        if (vid_liftable(v) && scatter_on(nvid) && turn_free(nvid) && !wreck_vid(nvid)) {   // RANDOM HEIGHT: OFF / ON - n +
            auto said = [] {
                if (g_random_lift_on)
                    MESSAGE("MsgRandomLift", "random height of what is scattered: up to %d above or below HEIGHT", g_random_lift_range);
                else
                    MESSAGE("MsgRandomLiftOff", "random height of what is scattered: %s", ui_text("WordOff", "off"));
            };
            OptionGroup random{option_label({"OptRandomLift", "RANDOM HEIGHT:"}),
                               option_button({"OptOff", "OFF"}, !g_random_lift_on, [said] { g_random_lift_on = false; g_random_lift = 0; said(); }),
                               option_button({"OptOn", "ON"}, g_random_lift_on, [said] { g_random_lift_on = true; roll_lift(); said(); })};
            random[1].tip = ui_text("TipRandomLiftOff", "every object scattered stands at HEIGHT");
            random[2].tip = ui_text("TipRandomLiftOn", "every object scattered a little higher or lower, at random, up to the number beside it");
            OptionItem value;
            value.value = ui_printf("+-%d", g_random_lift_range);
            random.push_back(option_button({nullptr, "-"}, false, [said] {
                g_random_lift_range = (std::max)(MIN_RANDOM_LIFT, g_random_lift_range - RANDOM_LIFT_STEP);
                g_random_lift_on = true;
                roll_lift();
                said();
            }));
            random.push_back(value);
            random.push_back(option_button({nullptr, "+"}, false, [said] {
                g_random_lift_range = (std::min)(MAX_RANDOM_LIFT, g_random_lift_range + RANDOM_LIFT_STEP);
                g_random_lift_on = true;
                roll_lift();
                said();
            }));
            groups.push_back(random);
        }
        return groups;
    }
    if (tool() == Tool::Track) {   // its mode, then LAY TRACK's or PAINT BED's rows
        groups.push_back({option_label({"OptTrackMode", "MODE:"}),
                          option_button({"OptLayTrack", "LAY TRACK"}, !g_track_bed, [] {
                              end_strokes("the mode changed");
                              clear_ground_status();
                              g_track_bed = false;
                              MESSAGE("MsgLayTrack", "Track - LAY TRACK: %s rails", rail_kind_name(RAIL_KINDS[g_rail_kind]));
                          }),
                          option_button({"OptPaintBed", "PAINT BED"}, g_track_bed, [] {
                              end_line();
                              g_track_bed = true;
                              MESSAGE("MsgBedMode", "Track - PAINT BED: the gravel bed (%s) under the rails the brush goes over", bed_kind_name(g_bed_kind));
                          })});
        if (g_track_bed) {
            bed_groups(groups);
            return groups;
        }
        // LAY TRACK (the maintainer's design of 2026-11-30, "track should be just track", and his notes after testing it:
        // "for each kind of track, a choice whether to lay a bed or supports"): RAIL - plain, swamp or ice, each a picture
        // of the rails alone, and WHOLE / DESTROYED - and UNDER IT - nothing, a gravel bed, the swamp's wooden supports or
        // a rail bridge -, two free choices (V steps through the six kinds as they were); then the next rail's ramp (the
        // wheel, PgUp / PgDn)
        const bool destroyed_now = destroyed_rail(RAIL_KINDS[g_rail_kind]);
        OptionGroup kinds{option_label({"OptRailKind", "RAIL:"})};
        for (int family : {610, 600, 613}) {
            OptionItem i;
            i.rail = rail_of_family(family, destroyed_now);
            i.lit = rail_family(RAIL_KINDS[g_rail_kind]) == family;
            i.button = true;
            i.act = [family] { set_rail_family(family); };
            kinds.push_back(i);
        }
        kinds.push_back(option_button({"OptRailWhole", "WHOLE"}, !destroyed_now, [] { set_rail(false); }));
        kinds.push_back(option_button({"OptRailDestroyed", "DESTROYED"}, destroyed_now, [] { set_rail(true); }));
        kinds[kinds.size() - 2].tip = ui_text("TipRailWhole", "whole rails, as the trains find them");
        kinds[kinds.size() - 1].tip = ui_text("TipRailBroken", "destroyed rails: trains go slowly there until the repair car mends them");
        groups.push_back(kinds);
        const Under under = under_rail();
        OptionGroup beds{option_label({"OptUnderRail", "UNDER IT:"})};
        beds.push_back(option_button({"OptBedNone", "NONE"}, under == Under::Nothing, [] { set_under(Under::Nothing); }));
        beds.back().tip = ui_text("TipUnderNone", "nothing under the rails (the ice rails keep their trestles)");
        // the beds and the supports: pictures of each with a short piece of plain rail on it (VID 944), else the decal's own
        for (int k = 0; k <= BED_KINDS; ++k) {
            OptionItem i;
            const int icon = under_icon(k);
            if (icon >= 0) i.atlas = VID_PALETTE_ICONS, i.frame = icon;
            else i.object = k < BED_KINDS ? BEDS[k] : VID_EMBANKMENT;
            i.lit = k < BED_KINDS ? under == Under::Bed && g_bed == BEDS[k] : under == Under::Supports;
            i.button = true;
            i.act = k < BED_KINDS ? std::function<void()>([k] { set_under(Under::Bed, k); }) : [] { set_under(Under::Supports); };
            static std::string bed_tips[BED_KINDS];
            if (k < BED_KINDS) bed_tips[k] = ui_printf(ui_format("TipUnderBed", "gravel bed: %s"), bed_kind_name(k));
            i.tip = k < BED_KINDS ? bed_tips[k].c_str()
                                  : ui_text("TipUnderSupports", "the swamp's wooden supports, under any rails; over water the rails stand above it");
            beds.push_back(i);
        }
        for (int b = 0; b < RAIL_BRIDGE_COUNT; ++b) {   // a rail bridge: its picture of the Bridges tool
            const int index = bridges::kind_index(RAIL_BRIDGES[b]);
            OptionItem i;
            i.atlas = VID_EDITOR_BRIDGES;
            i.frame = BRIDGE_ICON_KINDS + index;
            i.lit = under == Under::Bridge && g_under_bridge == b;
            i.button = true;
            i.act = [b] { set_under(Under::Bridge, -1, b); };
            i.tip = bridge_name(bridges::kinds()[index]);
            beds.push_back(i);
        }
        groups.push_back(beds);
        if (under == Under::Bridge) groups.push_back(bridge_height_group());   // the bridge's HEIGHT, as the Bridges tool's
        groups.push_back({option_label({"OptNextRail", "RAILS GO:"}), option_button({"OptRailUp", "UP"}, g_ramp > 0, [] { set_ramp(1); }),
                          option_button({"OptRailFlat", "FLAT"}, g_ramp == 0, [] { set_ramp(0); }),
                          option_button({"OptRailDown", "DOWN"}, g_ramp < 0, [] { set_ramp(-1); })});
        auto raise = [](Raise r) {
            return [r] {
                g_raise_ground = r;
                MESSAGE("MsgRaiseGround", "track: the ground under rising rails %s", raise_name());
            };
        };
        OptionGroup snap{option_label({"OptSnapRails", "SNAP:"}), option_button({"OptOn", "ON"}, g_snap, [] { set_snap(true); }),
                         option_button({"OptOff", "OFF"}, !g_snap, [] { set_snap(false); })};
        snap[1].tip = ui_text("TipSnapOn", "a run that would stop at a rail without joining it is laid to meet a rail end there");
        snap[2].tip = ui_text("TipSnapOff", "the rails are laid as clicked - for tracks meant to stay apart");
        groups.push_back(snap);
        groups.push_back(track_bridges_group());   // ONTO BRIDGES (the Bridges tool's)
        groups.push_back({option_label({"OptRaiseGround", "GROUND UNDER RISING RAILS:"}),
                          option_button({"OptRaiseOff", "AS IT IS"}, g_raise_ground == Raise::Off, raise(Raise::Off)),
                          option_button({"OptRaiseSoft", "SOFT"}, g_raise_ground == Raise::Soft, raise(Raise::Soft)),
                          option_button({"OptRaiseHard", "HARD"}, g_raise_ground == Raise::Hard, raise(Raise::Hard))});
        return groups;
    }
    if (tool() == Tool::Bridges) return bridge_groups();
    if (tool() == Tool::Delete) return delete_groups();
    if (tool() == Tool::Water) {   // the kind of water (W cycles it) and the brush's size
        const UiText KINDS[] = {{"OptSheetLight", "LIGHT WATER"}, {"OptSheetDark", "DARK WATER"}, {"OptSheetSwamp", "SWAMP"},
                                {"OptSheetSwamp2", "SWAMP 2"}, {"OptSheetLava", "LAVA"}};
        OptionGroup kinds{option_label({"OptWaterKind", "KIND:"})};
        for (int k = 0; k < WATER_KIND_COUNT; ++k)
            kinds.push_back(option_icon(water_icon(k), KINDS[k], g_water_kind == k, [k] {
                g_water_kind = k;
                MESSAGE("MsgWaterKind", "water: %s (VID %d)", ui_text(WATER_KINDS[k].key, WATER_KINDS[k].english), WATER_KINDS[k].nvid);
            }));
        groups.push_back(kinds);
        groups.push_back(option_number({"OptSize", "SIZE:"}, g_paint_radius, MIN_PAINT_RADIUS, MAX_PAINT_RADIUS, PAINT_STEP,
                                       "MsgBrushSize", "brush %d px"));
        return groups;
    }
    if (tool() == Tool::Region) {   // MAKES: a region, or a sheet of water or lava (sheets, above)
        OptionGroup makes{option_label({"OptMakes", "MAKES:"}),
                          option_button({"OptMakesRegion", "REGION"}, g_region_kind == 0, [] {
                              g_region_kind = 0;
                              MESSAGE("MsgMakesRegion", "Region tool: a region (its panel sets the rest)");
                          })};
        const UiText KINDS[] = {{"OptSheetLight", "LIGHT WATER"}, {"OptSheetDark", "DARK WATER"}, {"OptSheetSwamp", "SWAMP"},
                                {"OptSheetSwamp2", "SWAMP 2"}, {"OptSheetLava", "LAVA"}};
        for (int k = 1; k <= WATER_KIND_COUNT; ++k)
            makes.push_back(option_icon(water_icon(k - 1), KINDS[k - 1], g_region_kind == k, [k] {
                g_region_kind = k;
                const int level = water_level_of(WATER_KINDS[k - 1].nvid);
                MESSAGE("MsgMakesSheet", "Region tool: a sheet of %s (VID %d)%s", ui_text(WATER_KINDS[k - 1].key, WATER_KINDS[k - 1].english),
                        WATER_KINDS[k - 1].nvid, level >= 0 ? ui_printf(ui_format("MsgSheetAt", ", the map's at level %d"), level).c_str() : "");
            }));
        groups.push_back(makes);
        if (const WaterKind* k = sheet_kind()) {
            const int level = water_level_of(k->nvid);
            OptionGroup lv{option_label({"OptLevel", "LEVEL:"}), option_button({nullptr, "-"}, false, [] { sheet_level(-1); })};
            OptionItem value;
            value.value = level >= 0 ? std::to_string(level) : ui_text("WordNewSheet", "NEW");
            lv.push_back(value);
            lv.push_back(option_button({nullptr, "+"}, false, [] { sheet_level(1); }));
            groups.push_back(lv);
            groups.push_back({option_button({"OptSheetWhole", "THE WHOLE MAP"}, false, [] { sheet_whole_map(); })});
        }
        return groups;
    }
    if (tool() == Tool::Height) {
        OptionGroup modes;
        const struct {
            Brush brush;
            const char* key;
            const char* english;
        } MODES[] = {{Brush::Raise, "OptRaise", "RAISE/LOWER"},
                     {Brush::Flatten, "OptFlatten", "FLATTEN"},
                     {Brush::Smooth, "OptSmooth", "SMOOTH"},
                     {Brush::Ramp, "OptRamp", "RAMP"},
                     {Brush::Rough, "OptRough", "ROUGH"}};
        for (const auto& m : MODES) {
            const Brush b = m.brush;
            modes.push_back(option_button({m.key, m.english}, g_brush == b, [b] {
                g_brush = b;
                MESSAGE("MsgBrush", "ground: %s", brush_name());
            }));
        }
        groups.push_back(modes);
        groups.push_back(option_number({"OptSize", "SIZE:"}, g_radius, 0, MAX_RADIUS, 1, "MsgRadius", "radius %d"));
        groups.push_back(option_number({"OptStrength", "STRENGTH:"}, g_strength, MIN_STRENGTH, MAX_STRENGTH, 1, "MsgStrength", "strength %d"));
        groups.push_back(option_edge(g_hard_edge));
        groups.push_back({option_label({"OptTrackCover", "TRACK:"}),
                          option_button({"OptTrackKept", "NOT COVERED"}, !g_track_covered, [] {
                              g_track_covered = false;
                              MESSAGE("MsgTrackKept", "ground: the track's cells keep their height (the rails stay in sight)");
                          }),
                          option_button({"OptTrackCovered", "COVERED"}, g_track_covered, [] {
                              g_track_covered = true;
                              MESSAGE("MsgTrackCovered", "ground: the brush changes the track's cells too (the terrain may cover the rails)");
                          })});
    } else {   // Paint: the textures (the gravel bed is the Track tool's PAINT BED)
        for (OptionGroup& g : texture_groups()) groups.push_back(std::move(g));
        for (OptionGroup& g : texture_lay_groups()) groups.push_back(std::move(g));
        groups.push_back(option_number({"OptSize", "SIZE:"}, g_paint_radius, MIN_PAINT_RADIUS, MAX_PAINT_RADIUS, PAINT_STEP,
                                       "MsgBrushSize", "brush %d px"));
        groups.push_back(option_number({"OptStrength", "STRENGTH:"}, g_paint_strength, MIN_STRENGTH, MAX_STRENGTH, 1, "MsgStrength",
                                       "strength %d"));
        groups.push_back(option_edge(g_paint_hard));
    }
    return groups;
}

// A text cell's text: a button's in brackets (ui_clickable), a label or a value as it is.
std::string option_text(const OptionItem& i) {
    const std::string text = i.value.empty() ? i.text.get() : i.value;
    return i.button ? ui_clickable(text) : text;
}

float option_width(const OptionItem& i, float cw) {
    if (i.swatch >= 0) return SWATCH + 5;
    if (i.icon >= 0) return DECAL_ICON + 4 + option_text(i).size() * cw + cw;
    if (i.rail || i.object || i.atlas) return DECAL_ICON + 4;
    return option_text(i).size() * cw + cw;
}

float group_width(const OptionGroup& g, float cw) {
    float w = 0;
    for (const OptionItem& i : g) w += option_width(i, cw);
    return w;
}

// Lays the groups out in rows from the strip up and calls `f` for each item at its place.
template <typename F> void layout_options(F f) {
    g_option_rows.clear();
    if (!options_tool() || panel_open()) return;
    float cw = 8, ch = 13;
    if (uint8_t* font = vid_by_number(CONTEXT_FONT_VID)) {
        cw = at<float>(font, V_SIZE_X);
        ch = at<float>(font, V_SIZE_Y);
    }
    const Box v = ui_view();
    const std::vector<OptionGroup> groups = option_groups();
    const float gap = 2 * cw, room = (v.r - v.l) - 40;
    std::vector<std::vector<size_t>> rows(1);
    float width = 0;
    for (size_t k = 0; k < groups.size(); ++k) {
        const float gw = group_width(groups[k], cw);
        if (!rows.back().empty() && width + gap + gw > room) {
            rows.emplace_back();
            width = 0;
        }
        width += (rows.back().empty() ? 0 : gap) + gw;
        rows.back().push_back(k);
    }
    float sx, sy;
    entry_cell(SLOTS, sx, sy);   // the strip; the rows go above it
    for (size_t r = 0; r < rows.size(); ++r) {
        float w = 0;
        for (size_t k : rows[r]) w += group_width(groups[k], cw) + (w > 0 ? gap : 0);
        const float cy = sy - SLOT * (r + 1), mid = (v.l + v.r) / 2;
        const float strips = std::ceil((w + 24) / STRIP_WIDTH);
        const Box box{mid - strips * STRIP_WIDTH / 2, cy - SLOT / 2, mid + strips * STRIP_WIDTH / 2, cy + SLOT / 2};
        g_option_rows.push_back(box);
        float x = mid - w / 2;
        for (size_t n = 0; n < rows[r].size(); ++n) {
            if (n) x += gap;
            for (const OptionItem& i : groups[rows[r][n]]) {
                const float iw = option_width(i, cw);
                f(i, x, cy, iw, ch, box);
                x += iw;
            }
        }
    }
}

float rows_top() {
    float top = ui_view().b;
    for (const Box& b : g_option_rows) top = (std::min)(top, b.t);
    return top;
}

bool on_options(float x, float y) {
    if (on_music(x, y)) return true;   // the music player too (above)
    for (const Box& b : g_option_rows)
        if (b.contains(x, y)) return true;
    return false;
}

// A VID that Graphics_DrawVid draws in software (layers 2-4: it locks the back and the depth buffer
// for it) rather than with Direct3D (Vid.layer, types.txt).
constexpr size_t V_LAYER = 0x33c;
bool software_vid(int nvid) {
    uint8_t* v = vid_by_number(nvid);
    const int layer = v ? at<int>(v, V_LAYER) : -1;
    return layer >= 2 && layer <= 4;
}

// The rows' look (the maintainer's choice of 2026-11-30, voted for on the project's Discord: of the green glass,
// the bar's brass and a dark plate, the dark plate): a dark plate the map shows through, with a thin brass edge -
// the rows above the bar and an object's panel, where the depot panel's strip (VID 497) was before.
constexpr uint32_t ROWS_PLATE = 0xb4000000, ROWS_EDGE = 0xc0a08c5c;
// The plate over a box (a Direct3D fill).
void rows_plate(const Box& box) { ui_fill(graphics(), nullptr, box.l, box.t, box.r, box.b, ROWS_PLATE); }
// The thin edge round a box, in a Direct3D pass.
void rows_edge(const Box& box) {
    ui_fill(graphics(), nullptr, box.l, box.t, box.r, box.t + 1, ROWS_EDGE);
    ui_fill(graphics(), nullptr, box.l, box.b - 1, box.r, box.b, ROWS_EDGE);
    ui_fill(graphics(), nullptr, box.l, box.t + 1, box.l + 1, box.b - 1, ROWS_EDGE);
    ui_fill(graphics(), nullptr, box.r - 1, box.t + 1, box.r, box.b - 1, ROWS_EDGE);
}

// The rows, in three passes over the same layout: the strips under them, then what Direct3D draws
// (the frames, the swatches, the hardware icons, a lit text's underline), then the software pictures
// and the texts under one lock (SoftwareLock). Cell by cell, as it was until 2026-11-06, every text
// came after a frame or a swatch and took a lock of its own - 34-46 a frame with the Paint tool's rows.
// Nothing of one pass covers anything of an earlier one that it did not cover before: in a cell the
// frame is under its icon, the underline beside its text, and the strips under everything.
void draw_options() {
    UiDrawing ui;
    g_option_hits.clear();
    const auto fill = ui_fill;
    const POINT m = ui_mouse();
    int items = 0;   // none (a tool without rows, a panel open): no pass, no lock - a lock is a GPU sync
    layout_options([&](const OptionItem&, float, float, float, float, const Box&) { ++items; });
    if (!items) return;
    for (int pass = 0; pass < 3; ++pass) {
        SoftwareLock locked(pass == 2);
        std::vector<Box> drawn;
        layout_options([&](const OptionItem& i, float x, float cy, float iw, float ch, const Box& box) {
            const bool first = std::find_if(drawn.begin(), drawn.end(), [&](const Box& b) { return b.t == box.t; }) == drawn.end();
            if (first) drawn.push_back(box);
            if (pass == 0) {
                if (first) rows_plate(box);   // the row's plate (the rows' look, above)
                return;
            }
            if (pass == 1 && first) rows_edge(box);   // its edge, under what is drawn on it
            // a picture of this cell, in its pass
            auto picture = [&](int nvid, int frame, float px, float py) {
                if ((pass == 2) == software_vid(nvid)) draw_screen(nvid, frame, px, py, OPTION_STEP + 1);
            };
            const bool hover = i.button && m.x >= x && m.x < x + iw && m.y >= cy - SLOT / 2 && m.y < cy + SLOT / 2;
            if (i.atlas) {   // a picture of an atlas (the Bridges tool's); the chosen one framed
                const float mx = x + iw / 2, h = DECAL_ICON / 2 + 2;
                if (pass == 1 && (i.lit || hover)) {
                    const uint32_t c = i.lit ? 0xfff0e080 : 0xc0f0e080;
                    fill(graphics(), nullptr, mx - h, cy - h, mx + h, cy - h + 2, c);
                    fill(graphics(), nullptr, mx - h, cy + h - 2, mx + h, cy + h, c);
                    fill(graphics(), nullptr, mx - h, cy - h, mx - h + 2, cy + h, c);
                    fill(graphics(), nullptr, mx + h - 2, cy - h, mx + h, cy + h, c);
                }
                if (vid_by_number(i.atlas)) picture(i.atlas, i.frame, mx, cy);
            } else if (i.rail || i.object > 0) {   // its icon (its own picture fitted into the cell); the chosen one framed
                const float mx = x + iw / 2, h = DECAL_ICON / 2 + 2;
                if (pass == 1 && (i.lit || hover)) {
                    const uint32_t c = i.lit ? 0xfff0e080 : 0xc0f0e080;
                    fill(graphics(), nullptr, mx - h, cy - h, mx + h, cy - h + 2, c);
                    fill(graphics(), nullptr, mx - h, cy + h - 2, mx + h, cy + h, c);
                    fill(graphics(), nullptr, mx - h, cy - h, mx - h + 2, cy + h, c);
                    fill(graphics(), nullptr, mx + h - 2, cy - h, mx + h, cy + h, c);
                }
                const int icon = i.rail ? rail_icon(i.rail) : palette_icon(i.object);
                if (icon >= 0 && vid_by_number(VID_PALETTE_ICONS)) picture(VID_PALETTE_ICONS, icon, mx, cy);
                else if (uint8_t* dv = vid_by_number(i.rail ? i.rail : i.object)) picture(i.rail ? i.rail : i.object, frame_for(dv, 0), mx, cy + DECAL_ICON / 4);
            } else if (i.object < 0) {   // an empty cell of the last page
            } else if (i.swatch >= 0) {   // its mean colour (pass 1); its click box below, in pass 2 like every button's
                if (pass == 1) {
                    const std::vector<GroundTexture>& t = ground_textures();
                    const uint16_t c = t[i.swatch].mean;
                    const uint32_t rgb = ((c >> 11) << 19) | (((c >> 5) & 63) << 10) | ((c & 31) << 3);
                    const float l = x + 2, t0 = cy - SWATCH / 2;
                    if (i.lit || hover) fill(graphics(), nullptr, l - 2, t0 - 2, l + SWATCH + 2, t0 + SWATCH + 2, i.lit ? 0xfff0e080 : 0xc0f0e080);
                    fill(graphics(), nullptr, l, t0, l + SWATCH, t0 + SWATCH, 0xff000000 | rgb);
                }
            } else {
                float tx = x;   // the words; after the picture of a button that has one, framed with them
                if (i.icon >= 0) {
                    const float mx = x + 2 + DECAL_ICON / 2, h = DECAL_ICON / 2 + 2;
                    if (pass == 1 && (i.lit || hover)) {
                        const uint32_t c = i.lit ? 0xfff0e080 : 0xc0f0e080;
                        fill(graphics(), nullptr, mx - h, cy - h, mx + h, cy - h + 2, c);
                        fill(graphics(), nullptr, mx - h, cy + h - 2, mx + h, cy + h, c);
                        fill(graphics(), nullptr, mx - h, cy - h, mx - h + 2, cy + h, c);
                        fill(graphics(), nullptr, mx + h - 2, cy - h, mx + h, cy + h, c);
                    }
                    if (vid_by_number(VID_PALETTE_ICONS)) picture(VID_PALETTE_ICONS, i.icon, mx, cy);
                    tx = x + DECAL_ICON + 4;
                }
                const float tw = iw - (tx - x);
                const std::string text = option_text(i);
                if (pass == 2) draw_text_shadowed(i.lit || hover ? CONTEXT_FONT_LIT : CONTEXT_FONT_VID, tx, cy - ch / 2, text.c_str(), OPTION_STEP);
                // what is set: underlined - a button's words, not its brackets (iw: the text and a character)
                const float inner = i.button ? tw / (text.size() + 1) : 0;
                if (pass == 1 && i.lit) fill(graphics(), nullptr, tx + inner, cy + ch / 2 + 1, tx + tw - 8 - inner, cy + ch / 2 + 3, 0xe0f0e080);
            }
            if (pass == 2 && i.button) g_option_hits.push_back({x - 2, cy - SLOT / 2, x + iw, cy + SLOT / 2, i.act, i.object, i.rail, i.tip});
        });
    }
}

// The object of the strip under the mouse, 0 when none.
int strip_under_mouse() {
    const POINT m = ui_mouse();
    for (const OptionHit& h : g_option_hits)
        if (h.object > 0 && m.x >= h.l && m.x < h.r && m.y >= h.t && m.y < h.b) return h.object;
    return 0;
}

// The name of the strip's object under the mouse, in the mouse tips' font right above its icon (the
// status line at the top is far from the row in a wide window), shown at once - not after a rest, as
// the cursor hints are, and whether they are on or not: it is the icon's label.
// The Track tool's kinds of rail are pictures too (issue #9: they had no tip, the beds beside them had).
const char* rail_kind_tip(int nvid) {
    switch (nvid) {
    case 610: return ui_text("TipRailPlain", "plain rails, on the ground");
    case 600: return ui_text("TipRailSwamp", "swamp rails: thin rails without sleepers");
    case 611: return ui_text("TipRailDestroyed", "destroyed rails: trains go slowly there until the repair car mends them");
    case 601: return ui_text("TipRailSwampDestroyed", "destroyed swamp rails: trains go slowly there until the repair car mends them");
    case 613: return ui_text("TipRailIce", "ice rails, on light trestles");
    case 614: return ui_text("TipRailIceDestroyed", "destroyed ice rails: trains go slowly there until the repair car mends them");
    default: return nullptr;
    }
}

void draw_row_tip() {
    if (panel_open()) return;
    UiDrawing ui;
    const POINT m = ui_mouse();
    for (const OptionHit& h : g_option_hits) {
        if ((h.object <= 0 && h.rail <= 0 && !h.tip) || m.x < h.l || m.x >= h.r || m.y < h.t || m.y >= h.b) continue;
        const char* name = h.tip ? h.tip : h.rail > 0 ? rail_kind_tip(h.rail) : object_name(h.object);
        uint8_t* font = vid_by_number(FONT_TIPS);
        if (!name || !*name || !font) return;
        // a bed is the swap of the track's bed, not a decal to drop: the tip says what its brush does
        const int bed = h.rail > 0 || h.tip ? -1 : bed_kind_of(h.object);
        const std::string shown = std::string(" ") +
                                  (bed >= 0 ? ui_printf(ui_format("TipBedBrush", "gravel bed: %s - click / drag on the track"), bed_kind_label(bed))
                                            : std::string(name)) + " ";
        const float cw = at<float>(font, V_SIZE_X), w = cw * shown.size();
        const Box v = ui_view();
        float x = (h.l + h.r) / 2 - w / 2;
        x = (std::max)(v.l + 2, (std::min)(x, v.r - 2 - w));
        draw_text(FONT_TIPS, x, h.t - LINE_HEIGHT - 2, shown.c_str());
        return;
    }
}

// A click on the rows: true when it was theirs (a button set, or nothing under the click).
bool options_click(POINT m) {
    if (!on_options(static_cast<float>(m.x), static_cast<float>(m.y))) return false;
    for (const OptionHit& h : g_option_hits)
        if (m.x >= h.l && m.x < h.r && m.y >= h.t && m.y < h.b) {
            h.act();
            break;
        }
    return true;
}

// ---- arrivals on the map ----
//
// The Arrivals panel's points are picked here: its PICK buttons close the panel and the next click
// on the map takes the rail point nearest to the cursor - shown in cyan with its screen coordinates,
// as the Push line tool shows it - as the chosen arrival's entry, its task's point or, for a patrol,
// its two ends one after the other; the right button or Esc go back to the panel without one. The
// entries are drawn over the map (a square and "ENTRY n"), the chosen arrival's task points too,
// joined to its entry by a dashed line. "+ ENTRY LINE" lays the entry's push line - from the entry
// along the track to the first rail point 50 px inside the map, push_flag 1 - with its semaphores
// as S of the Push line tool puts them (MAP_RULES.md 5 and 7).

enum class ArrivalPick { None, Entry, Point, Second };
ArrivalPick g_arrival_pick = ArrivalPick::None;
int g_pick_queue = -1;            // the pick is for this train of the enemy's factory queue
bool g_pick_mission = false;      // ... for a start train of the Mission settings window (mission_panel_point)
uint8_t* g_pick_factory = nullptr;   // whose panel comes back after it
std::string g_arrival_status;
constexpr float ENTRY_INSIDE = 50;   // the entry line ends this far inside the map

bool outside_map(int x, int y) { return x < 0 || y < 0 || x >= grid_width() * 8 || y >= grid_height() * 8; }

float inside_by(int x, int y) {   // how far inside the map a point is (< 0 outside)
    return static_cast<float>((std::min)((std::min)(x, grid_width() * 8 - 1 - x), (std::min)(y, grid_height() * 8 - 1 - y)));
}

uint8_t* cursor_dot() {
    float x, y;
    mouse_on_map(x, y);
    return nearest_dot(static_cast<int>(x), static_cast<int>(y));
}

// Back to the panel the pick was made for.
void back_to_panel() {
    if (g_pick_mission) {
        g_pick_mission = false;
        panel_open_mission();
        return;
    }
    if (g_pick_queue >= 0 && g_pick_factory && !removed(g_pick_factory)) panel_open_factory(g_pick_factory);
    else panel_open_arrivals();
    g_pick_queue = -1;
}

// The point of a train of the enemy's factory queue: a post, or a patrol's two ends.
void pick_queue_at(uint8_t* d) {
    const ArrivalPick what = g_arrival_pick;
    g_arrival_pick = ArrivalPick::None;
    FactoryState& f = mission_factories();
    const int i = g_pick_queue;
    if (!d || i < 0 || i >= static_cast<int>(f.queue.size())) {
        back_to_panel();
        return;
    }
    const FactoryState before = f;
    FactoryTrain& t = f.queue[i];
    const POINT p = dot_screen(d);
    if (what == ArrivalPick::Second) t.tx2 = p.x, t.ty2 = p.y;
    else t.tx = p.x, t.ty = p.y, t.tz = at<int>(d, DOT_Z);   // the height: a drive of ours, the neutrals' or the pirates'
    edit_commit_factories({"OpQueuePoint", "factory queue point"}, before);
    if (what == ArrivalPick::Point && t.task == TASK_PATROL) {
        g_arrival_pick = ArrivalPick::Second;
        MESSAGE("MsgQueueSecond", "factory train %d: its patrol from %d,%d - click the other end", i + 1, p.x, p.y);
        return;
    }
    back_to_panel();
}

// A start train's point for the Mission settings window: its file takes it, and says whether a patrol's other end
// comes next.
void pick_mission_at(uint8_t* d) {
    const ArrivalPick what = g_arrival_pick;
    g_arrival_pick = ArrivalPick::None;
    if (d) {
        const POINT p = dot_screen(d);
        if (mission_panel_point(p.x, p.y, at<int>(d, DOT_Z), what == ArrivalPick::Second)) {
            g_arrival_pick = ArrivalPick::Second;
            return;
        }
    } else {
        MESSAGE("MsgPushNoTrack", "push line: the map has no track");
    }
    back_to_panel();
}

void pick_arrival_at(uint8_t* d) {
    if (g_pick_mission) {
        pick_mission_at(d);
        return;
    }
    if (g_pick_queue >= 0) {
        pick_queue_at(d);
        return;
    }
    const ArrivalPick what = g_arrival_pick;
    g_arrival_pick = ArrivalPick::None;
    ArrivalsState& s = mission_arrivals();
    const int i = arrivals_selected();
    if (!d || i < 0 || i >= static_cast<int>(s.list.size())) {
        if (!d) MESSAGE("MsgPushNoTrack", "push line: the map has no track");
        panel_open_arrivals();
        return;
    }
    const ArrivalsState before = s;
    Arrival& a = s.list[i];
    const POINT p = dot_screen(d);
    if (what == ArrivalPick::Entry) {
        a.x = p.x, a.y = p.y, a.z = at<int>(d, DOT_Z), a.entry = true;
    } else if (what == ArrivalPick::Point) {
        a.tx = p.x, a.ty = p.y, a.tz = at<int>(d, DOT_Z);
    } else {
        a.tx2 = p.x, a.ty2 = p.y;
    }
    const bool second = what == ArrivalPick::Point && a.task == TASK_PATROL;
    edit_commit_arrivals(what == ArrivalPick::Entry ? UiText{"OpArrivalEntry", "arrival entry"} : UiText{"OpArrivalPoint", "arrival point"},
                         before);
    if (second) {   // the patrol's other end next
        g_arrival_pick = ArrivalPick::Second;
        MESSAGE("MsgArrivalSecond", "arrival %d: its patrol from %d,%d - click the other end", i + 1, p.x, p.y);
        return;
    }
    MESSAGE("MsgArrivalPicked", "arrival %d: %s %d,%d", i + 1,
            what == ArrivalPick::Entry ? ui_text("WordEntry", "entry") : ui_text("WordPoint", "point"), p.x, p.y);
    panel_open_arrivals();
}

// The entry's push line: a line with push_flag 1 (the editor's or the script's) that begins at the
// entry's rail point or runs through it.
bool has_entry_line(uint8_t* entry) {
    const std::vector<PushLine>* lists[] = {&mission_push_lines(), &mission_script_push_lines()};
    for (const auto* lines : lists)
        for (const PushLine& l : *lines) {
            if (!l.flag) continue;
            const Trace t = trace(l);
            if (!t.error && std::find(t.path.begin(), t.path.end(), entry) != t.path.end() && t.path.back() != entry) return true;
        }
    return false;
}

// The way from the entry into the map: from its rail point along the track (the fewest points)
// to the first one ENTRY_INSIDE inside.
Trace entry_way(uint8_t* begin) {
    Trace t;
    std::map<uint8_t*, uint8_t*> from{{begin, nullptr}};
    std::vector<uint8_t*> queue{begin};
    uint8_t* end = nullptr;
    for (size_t i = 0; i < queue.size() && !end; ++i)
        for (int k = 0; k < dot_links(queue[i]) && !end; ++k) {
            uint8_t* o = dot_link(queue[i], k);
            if (!o || from.count(o)) continue;
            from[o] = queue[i];
            queue.push_back(o);
            const POINT p = dot_screen(o);
            if (inside_by(p.x, p.y) >= ENTRY_INSIDE) end = o;
        }
    if (!end) {
        t.error = "Can't PushLineFindDot";
        return t;
    }
    for (uint8_t* d = end; d; d = from[d]) t.path.insert(t.path.begin(), d);
    return t;
}

void draw_arrivals() {
    const ArrivalsState& s = mission_arrivals();
    uint8_t* w = world();
    const float cx = at<float>(w, W_CAMERA_X), cy = at<float>(w, W_CAMERA_Y);
    auto square = [&](int x, int y, float size, uint32_t argb) {
        reinterpret_cast<FillRect_t>(FILL_RECT)(graphics(), nullptr, x - cx - size, y - cy - size, x - cx + size, y - cy + size, argb);
    };
    auto dashes = [&](int x0, int y0, int x1, int y1, uint32_t argb) {
        const float len = std::hypot(static_cast<float>(x1 - x0), static_cast<float>(y1 - y0));
        for (float d = 12; d < len - 8; d += 16)
            square(static_cast<int>(x0 + (x1 - x0) * d / len), static_cast<int>(y0 + (y1 - y0) * d / len), 2, argb);
    };
    const int i = arrivals_selected();
    if (g_arrival_pick != ArrivalPick::None) {   // the rail point a click takes
        if (uint8_t* d = cursor_dot()) {
            const POINT p = dot_screen(d);
            square(p.x, p.y, 5, 0xe000ffff);
            g_arrival_status = g_pick_mission ? mission_panel_pick_status(p.x, p.y)
                               : g_pick_queue >= 0
                                   ? ui_printf(ui_format("StatusQueuePick", "Factory train %d: rail point %d,%d - click it; the right "
                                                                            "button or Esc go back to the panel"),
                                               g_pick_queue + 1, p.x, p.y)
                                   : ui_printf(ui_format("StatusArrivalPick", "Arrival %d: rail point %d,%d (height %d) - click it; "
                                                                              "the right button or Esc go back to the panel"),
                                               i + 1, p.x, p.y, at<int>(d, DOT_Z));
        } else {
            g_arrival_status = ui_text("StatusPushNoTrack", "Push line: no track on the map");
        }
    }
    if (!s.on) return;
    POINT dragged{g_entry_drag.x, g_entry_drag.y};   // an entry being dragged: drawn on the rail point under the cursor
    if (g_entry_drag.active && g_entry_drag.moved)
        if (uint8_t* d = cursor_dot()) dragged = dot_screen(d);
    std::vector<POINT> entries;
    for (const Arrival& a : s.list)
        if (a.entry && std::none_of(entries.begin(), entries.end(), [&](const POINT& e) { return e.x == a.x && e.y == a.y; })) {
            entries.push_back({a.x, a.y});
            const bool moving = g_entry_drag.active && a.x == g_entry_drag.x && a.y == g_entry_drag.y;
            const int x = moving ? dragged.x : a.x, y = moving ? dragged.y : a.y;
            square(x, y, 7, moving && g_entry_drag.moved ? 0xe000ffff : 0xe0ff9020);
            square(x, y, 3, 0xe0000000);
            draw_text(FONT_TIPS, x - cx + 10, y - cy - 7,
                      ui_printf(ui_format("MapEntry", "ENTRY %d"), static_cast<int>(entries.size())).c_str(), false, 3);
        }
    if (i >= 0 && i < static_cast<int>(s.list.size())) {
        const Arrival& a = s.list[i];
        if ((a.task == TASK_GUARD || a.task == TASK_PATROL || a.task == TASK_DRIVE) && (a.tx || a.ty)) {
            square(a.tx, a.ty, 6, 0xe020e0ff);
            if (a.entry) dashes(a.x, a.y, a.tx, a.ty, 0xc0ff9020);
            draw_text(FONT_TIPS, a.tx - cx + 9, a.ty - cy - 7, ui_printf(ui_format("MapArrivalPoint", "ARRIVAL %d"), i + 1).c_str(),
                      false, 3);
            if (a.task == TASK_PATROL && (a.tx2 || a.ty2)) {
                square(a.tx2, a.ty2, 6, 0xe020e0ff);
                dashes(a.tx, a.ty, a.tx2, a.ty2, 0xc020e0ff);
            }
        }
    }
}

// The arrival whose marker is under the mouse (the view's point m), -1 none: an entry's square or its
// "ENTRY n" - the chosen arrival when it comes from there, then the next one from there at each
// click -, the chosen arrival's points and their "ARRIVAL n".
int arrival_marker_at(POINT m) {
    const ArrivalsState& s = mission_arrivals();
    if (!s.on || s.list.empty()) return -1;
    uint8_t* w = world();
    const float mx = at<float>(w, W_CAMERA_X) + m.x, my = at<float>(w, W_CAMERA_Y) + m.y;
    auto on = [&](int x, int y, float label) {   // the square, or the label right of it
        const float dx = mx - x, dy = my - y;
        return (std::fabs(dx) <= 9 && std::fabs(dy) <= 9) || (dx > 8 && dx < 8 + label && dy > -9 && dy < 9);
    };
    const int n = static_cast<int>(s.list.size()), chosen = arrivals_selected();
    if (chosen >= 0 && chosen < n) {
        const Arrival& a = s.list[chosen];
        if ((a.tx || a.ty) && on(a.tx, a.ty, 80)) return chosen;
        if (a.task == TASK_PATROL && (a.tx2 || a.ty2) && on(a.tx2, a.ty2, 0)) return chosen;
    }
    for (int i = 0; i < n; ++i) {
        const Arrival& a = s.list[i];
        if (!a.entry || !on(a.x, a.y, 70)) continue;
        // from this entry: after the chosen one, the next (round), else the first
        for (int k = 1; k <= n; ++k) {
            const int j = ((chosen >= 0 ? chosen : -1) + k) % n;
            if (s.list[j].entry && s.list[j].x == a.x && s.list[j].y == a.y) return j;
        }
        return i;
    }
    return -1;
}

// A click on a start train's mark of the script (as the last frame drew it under the mouse): the Arrivals
// panel, which offers CONVERT - the mark is no object of the map, so the rail under it is not picked.
bool start_mark_click() {
    float x, y;
    mouse_on_map(x, y);
    if (!start_mark_at(x, y)) {
        if (!mission_enemy_trains().empty()) patch::log("edit: click at %.0f,%.0f - no start train's mark there", x, y);
        return false;
    }
    panel_open_arrivals();
    MESSAGE("MsgStartMark", "an enemy start train of the script: CONVERT in the Arrivals panel makes it a train of the map");
    return true;
}

// A click on an arrival's marker: that arrival in the Arrivals panel.
bool arrival_marker_click(POINT m) {
    const int i = arrival_marker_at(m);
    if (i < 0) return false;
    arrivals_select(i);
    panel_open_arrivals();
    patch::log("edit: arrival %d chosen on the map", i + 1);
    return true;
}

// The button down on an arrival's marker (the Select tool): on an entry's mark the drag begins
// (g_entry_drag, above), on the chosen arrival's point it is chosen as before.
bool start_entry_drag(POINT m) {
    const int i = arrival_marker_at(m);
    if (i < 0) return false;
    const Arrival& a = mission_arrivals().list[i];
    uint8_t* w = world();
    const float dx = at<float>(w, W_CAMERA_X) + m.x - a.x, dy = at<float>(w, W_CAMERA_Y) + m.y - a.y;
    const bool on_entry = a.entry && ((std::fabs(dx) <= 9 && std::fabs(dy) <= 9) || (dx > 8 && dx < 78 && dy > -9 && dy < 9));
    if (!on_entry) return arrival_marker_click(m);
    g_entry_drag = EntryDrag();
    g_entry_drag.active = true;
    g_entry_drag.x = a.x;
    g_entry_drag.y = a.y;
    g_entry_drag.arrival = i;
    g_entry_drag.from = m;
    return true;
}

void continue_entry_drag(POINT m) {
    if (g_entry_drag.active && !g_entry_drag.moved && (std::abs(m.x - g_entry_drag.from.x) > 3 || std::abs(m.y - g_entry_drag.from.y) > 3))
        g_entry_drag.moved = true;
}

void finish_entry_drag() {
    if (!g_entry_drag.active) return;
    const EntryDrag d = g_entry_drag;
    g_entry_drag = EntryDrag();
    if (!d.moved) {   // a click: the arrival in its panel, as before
        arrivals_select(d.arrival);
        panel_open_arrivals();
        patch::log("edit: arrival %d chosen on the map", d.arrival + 1);
        return;
    }
    uint8_t* dot = view().contains(static_cast<float>(g_mouse.x), static_cast<float>(g_mouse.y)) ? cursor_dot() : nullptr;
    const POINT p = dot ? dot_screen(dot) : POINT{d.x, d.y};
    if (!dot || (p.x == d.x && p.y == d.y)) {
        MESSAGE("MsgEntryStays", "the entry stays at %d,%d", d.x, d.y);
        return;
    }
    ArrivalsState& s = mission_arrivals();
    const ArrivalsState before = s;
    int n = 0;
    for (Arrival& a : s.list)
        if (a.entry && a.x == d.x && a.y == d.y) {
            a.x = p.x, a.y = p.y, a.z = at<int>(dot, DOT_Z);
            ++n;
        }
    edit_commit_arrivals({"OpArrivalEntry", "arrival entry"}, before);
    MESSAGE("MsgEntryMoved", "the entry moved from %d,%d to %d,%d - %d arrivals come from there", d.x, d.y, p.x, p.y, n);
}

// ---- the context panel ----
//
// A right click on an object with the Select tool selects it and opens its panel, drawn in the
// game's style: rows on the rows' dark plate (see draw_options) beside the object, the menu font (VID 2,
// the lit one VID 7 for what is set and what is under the mouse), with the object's name (the
// game's [Units] name, else the editor's) and per row a label and its choices - the army (the
// script's order: ours, enemy, neutral, pirates), turning, a semaphore's colour and line, a host's
// sockets (empty / tower with a cannon / missile tower; the citadel's pirate tower) and delete. A
// click on a choice does it (one step of the history, as the keys A, R, E, T, L, Del do), a click
// elsewhere, the right button or Esc close the panel.



struct Choice {
    UiText text;
    bool current = false;
    std::function<void()> act;
};

struct ContextRow {
    UiText label;
    std::vector<Choice> choices;
    UiText tip;   // what the row does, in the status line while the mouse is over it (none: nothing)
};

uint8_t* g_context = nullptr;   // the object of the open panel
int g_context_line = -1;        // or the push line (an index of the editor's lines)

// The point locomotive of the authors' reinforcement (reinforcement.lgc): the VID 5 in army 3 that
// ReinforcementInit takes away at the start, keeping its place and its commands for the waves - on a
// custom map without them only one beyond the map's edge (game/maps/script/reinforcement.lgc.patch,
// BUGS.md F12) -, and only the first one FirstUnit finds.
// That one walks the unit list of g_objectMap from its end, which a loaded level fills in the map
// file's order; Level_Save writes each layer's list from its end (0x41e486) - so in a map as the editor
// saves it the one taken is the first one met in its layer's list, the first for_each_object meets
// (every VID 5 is on the same layer). Any other VID 5 in army 3 stays, on any map.
// On a custom map without waves (mission_keeps_pirate_engines) the patch keeps the ones that stand on the
// map - their x and y, the ground under them, within the map (MapSizeX/Y of the script = the grid * 8) -
// and takes the first one beyond the edge, where the authors' marks stand (the 20 missions: 100-400 px out).
bool on_map_xy(float x, float y) {
    return x >= 0 && x < grid_width() * 8.0f && y >= 0 && y < grid_height() * 8.0f;
}
uint8_t* reinforcement_marker() {
    const bool outside_only = mission_keeps_pirate_engines();
    uint8_t* found = nullptr;
    for_each_object([&](uint8_t* o) {
        if (!found && is_car(o) && nvid_of(o) == VID_LOCOMOTIVE && army_of(o) == 3 &&
            (!outside_only || !on_map_xy(at<float>(o, O_X), at<float>(o, O_Y))))
            found = o;
    });
    return found;
}
bool is_marker(uint8_t* o) { return o && o == reinforcement_marker(); }
struct Hit {
    float l, t, r, b;
    int row, choice;
};
std::vector<Hit> g_context_hits;   // the choices where the last frame drew them
struct RowTip {
    float l, t, r, b;
    std::string tip;
};
std::vector<RowTip> g_context_tips;   // the rows with a tip where the last frame drew them

// The tip of the open panel's row under the mouse, for the status line.
const char* context_tip(POINT m) {
    for (const RowTip& t : g_context_tips)
        if (m.x >= t.l && m.x < t.r && m.y >= t.t && m.y < t.b) return t.tip.c_str();
    return nullptr;
}
constexpr int CONTEXT_FONT = 2, CONTEXT_LIT = 7, CONTEXT_STEP = 6;
constexpr float CONTEXT_ROW = 41, CONTEXT_WIDTH = 489, CONTEXT_LABEL = 15;   // the label's characters; wide enough for a row of four bracketed choices in every language

// ---- the neutrals and the pirates in a fight ----
//
// What Object_FindTarget (0x449ea0) lets a unit firing on its own (BEH_AGGRESSIVE, behave bit 1)
// aim at: anything of another army - except army 2, which no one fires at on its own (a weapon with
// flag 0x80 aside; the enemy at neutral trains after script SetEnemyCanAttackNeutralTrains, which no
// map of the editor calls) -, so on a campaign map a neutral unit with the bit fires at the player,
// the enemy and the pirates alike, and the pirates leave the neutrals alone; the missions' neutrals
// (civil trains and robots) have the bit clear and never fire. A map of the editor (FACTIONS in its
// settings) has the editor's rules instead (factions.cpp, MAP_RULES.md 6c): a neutral fires only
// back - at an army that hit it, or hit a neutral it sees -, and that army's units may fire at it
// then; the pirates fire at every side and every side at them. A unit that becomes a neutral's or a
// pirate's gets the bit (faction_behave); a neutral's panel can clear it (NEVER).

// An object that has a weapon, or whose linked turret has one (a combat car).
bool armed(uint8_t* o) {
    uint8_t* w = world();
    auto weapon_of = [&](uint8_t* v) {
        if (!v) return false;
        const int index = at<int>(v, 0x40), count = at<int>(w, 0x288);
        uint8_t* weapons = at<uint8_t*>(w, 0x28c);
        if (index <= 0 || index >= count || !weapons) return false;
        uint8_t* wp = weapons + index * 0x44;
        return at<uint32_t>(wp, 0x00) != 0 && at<float>(wp, 0x14) != 0;
    };
    uint8_t* v = vid_of(o);
    return weapon_of(v) || (v && at<int>(v, 0x58) > 0 && weapon_of(vid_by_number(at<int>(v, 0x58))));
}

// The armed members of an object's group (a fort's guns, a train's cars).
std::vector<uint8_t*> armed_of(uint8_t* o) {
    std::vector<uint8_t*> out;
    for (uint8_t* m : group_of(o))
        if (is_unit_class(class_of(m)) && armed(m)) out.push_back(m);
    return out;
}

void set_fires(uint8_t* o, bool on, const UiText& what) {
    const std::vector<uint8_t*> members = armed_of(o);
    if (members.empty()) return;
    const std::vector<State> before = states(members);
    for (uint8_t* m : members) act(m, ACT_SET_BEHAVE, on ? (at<int>(m, O_BEHAVE) | 1) : (at<int>(m, O_BEHAVE) & ~1));
    commit({"OpFires", "fires on its own"}, members, before);
    MESSAGE("MsgFires", "%u armed units of VID %d fire: %s", static_cast<unsigned>(members.size()), nvid_of(o), what.get());
}

// A neutral's or a pirate's rows: what it does in a fight; armed, whether it fires on its own.
void faction_rows(uint8_t* o, std::vector<ContextRow>& rows) {
    const int army = army_of(o);
    const std::vector<uint8_t*> members = armed_of(o);
    const bool on = std::any_of(members.begin(), members.end(), [](uint8_t* m) { return (at<int>(m, O_BEHAVE) & 1) != 0; });
    if (!mission_managed()) {   // a campaign map: the engine's rules
        if (army != 2) return;
        rows.push_back({{"CtxNeutralFight", "IN A FIGHT:"}, {{{"CtxNobodyFires", "NO ONE FIRES AT IT"}, true, nullptr}}});
        if (members.empty()) return;
        const UiText yes{"CtxFiresYes", "AT ALL IN RANGE"}, no{"CtxFiresNo", "NO"};
        rows.push_back({{"CtxFires", "IT FIRES:"},
                        {{yes, on, [o, yes] { set_fires(o, true, yes); }}, {no, !on, [o, no] { set_fires(o, false, no); }}}});
        return;
    }
    // an editor map: the neutrals and the pirates each answer only whoever attacks them, or fight all
    // sides - one rule per army (FACTIONS_PEACEFUL); ours and the enemy fight each other
    const bool calm = (army == 2 || army == 3) && ((mission_factories().ai.peaceful >> army) & 1);
    if (army == 2 || army == 3) {
        const int bit = 1 << army;
        auto set = [bit, army](bool peaceful) {
            const FactoryState before = mission_factories();
            AiKnobs& ai = mission_factories().ai;
            ai.peaceful = peaceful ? (ai.peaceful | bit) : (ai.peaceful & ~bit);
            if (mission_factories() == before) return;
            edit_commit_factories({"OpFight", "fight rule"}, before);
            if (peaceful) MESSAGE("MsgFightAnswers", "in a fight: army %d (%s) answers only whoever attacks it", army, army_name(army));
            else MESSAGE("MsgFightAll", "in a fight: army %d (%s) fights all sides, and all sides fight it", army, army_name(army));
        };
        rows.push_back({{"CtxNeutralFight", "IN A FIGHT:"},
                        {{{"CtxFightAnswers", "ANSWERS ATTACKERS"}, calm, [set] { set(true); }},
                         {{"CtxFightAll", "ALL SIDES"}, !calm, [set] { set(false); }}},
                        {army == 2 ? "TipFightNeutral" : "TipFightPirates",
                         army == 2 ? "In a fight: the neutrals answer only whoever attacks them (the default), or fight all sides and are fought "
                                     "by all - one rule for every neutral of the map"
                                   : "In a fight: the pirates fight all sides (the default), or answer only whoever attacks them - one rule for "
                                     "every pirate of the map"}});
    }
    if (members.empty()) return;
    if (calm) {
        const UiText back{"CtxFiresBack", "WHEN ATTACKED"}, never{"CtxFiresNever", "NEVER"};
        rows.push_back({{"CtxFires", "IT FIRES:"},
                        {{back, on, [o, back] { set_fires(o, true, back); }}, {never, !on, [o, never] { set_fires(o, false, never); }}}});
    } else {
        const UiText own{"CtxFiresOwn", "ON ITS OWN"}, told{"CtxFiresTold", "ONLY WHEN TOLD"};
        rows.push_back({{"CtxFires", "IT FIRES:"},
                        {{own, on, [o, own] { set_fires(o, true, own); }}, {told, !on, [o, told] { set_fires(o, false, told); }}},
                        {"TipFiresOwn", "It fires: on its own at what comes in range (behave bit 1), or only at what it is told to attack"}});
    }
}

// The factory a train of the neutrals or the pirates is built again in: the nearest factory of its
// army (the enemy's: the AI's first free one, no factory named), else nullptr.
uint8_t* rebuild_factory(uint8_t* car) {
    uint8_t* best = nullptr;
    float best_d = 0;
    const int army = army_of(car);
    for_each_object([&](uint8_t* o) {
        if (removed(o) || nvid_of(o) != VID_DEPOT || army_of(o) != army) return;
        const float d = std::hypot(at<float>(o, O_X) - at<float>(car, O_X), at<float>(o, O_Y) - at<float>(car, O_Y));
        if (!best || d < best_d) {
            best = o;
            best_d = d;
        }
    });
    return best;
}

// A train watching an area from where it stands: its radius (steps of 50 px) and whether it comes back to its own place
// once the target is out of the area or chases it.
void area_row(uint8_t* o, const Order& order, std::vector<ContextRow>& rows) {
    auto set = [o](int radius, int chase) {
        const std::vector<uint8_t*> cars = all_cars();
        const std::vector<State> before = states(cars);
        for (uint8_t* k : train_of(o)) {
            Order now;
            if (!order_of(k, now)) continue;
            now.radius = (std::max)(50, (std::min)(2000, radius));
            now.chase = chase;
            set_order(k, true, now);
        }
        commit_cars({"OpOrderArea", "order area"}, cars, before);
    };
    static std::string radius_text;
    const int r = order.radius, c = order.chase;
    radius_text = ui_printf(ui_format("CtxAreaRadius", "%d PX"), r);
    rows.push_back({{"CtxArea", "AREA:"},
                    {{{nullptr, "-"}, false, [set, r, c] { set(r - 50, c); }},
                     {{nullptr, radius_text.c_str()}, true, nullptr},
                     {{nullptr, "+"}, false, [set, r, c] { set(r + 50, c); }},
                     {{"CtxAreaReturns", "RETURNS"}, c == 0, [set, r] { set(r, 0); }},
                     {{"CtxAreaChases", "CHASES"}, c != 0, [set, r] { set(r, 1); }}},
                    {"TipArea", "Area: the area the train watches from where it stands (radius in steps of 50 px); RETURNS - back to its own "
                                "place once the target is gone or 240 px out of the area, CHASES - after its target wherever it goes, back to "
                                "its place when it is gone"}});
}

// A train's TARGET (any army, a map that runs arrivals): an object it attacks when the level starts (the
// runner's ACT_ATTACK; the enemy's train goes to its AI once the target is gone) - it replaces the
// train's other order; and its START: at once or n s after the level starts (order_wait).
void target_rows(uint8_t* o, std::vector<ContextRow>& rows) {
    Order order;
    const bool has = train_order(o, order);
    static std::string target_text;
    target_text.clear();
    if (has && order.task == TASK_TARGET)
        target_text = ui_printf(ui_format("CtxTargetIs", "VID %d AT %d,%d"), order.target, order.x, order.y);
    ContextRow target{{"CtxTarget", "TARGET:"},
                      {{{"CtxTargetPick", "PICK..."}, g_patrol_train == o && g_order_task == TASK_TARGET, [o] {
                            g_patrol_train = o;
                            g_order_task = TASK_TARGET;
                            g_context = nullptr;
                            MESSAGE("MsgTargetPick", "target: click the unit or building the train attacks");
                        }}},
                      {"TipTarget", "Target: a unit or building the train attacks when the level starts, in place of its other order (the "
                                    "enemy's train goes to its AI to attack once the target is gone; the others' stay)"}};
    if (!target_text.empty()) target.choices.insert(target.choices.begin(), {{nullptr, target_text.c_str()}, true, nullptr});
    rows.push_back(target);
    if (!has) return;
    auto set_wait = [o](int wait) {
        const std::vector<uint8_t*> cars = all_cars();
        const std::vector<State> before = states(cars);
        for (uint8_t* k : train_of(o)) {
            Order now;
            if (!order_of(k, now)) continue;
            now.wait = (std::max)(0, wait);
            set_order(k, true, now);
        }
        commit_cars({"OpOrderStart", "order start"}, cars, before);
    };
    static std::string wait_text;
    const int w = order.wait;
    wait_text = ui_printf(ui_format("CtxStartAfter", "AFTER %d S"), w ? w : 10);
    // - + by 10 s, with Shift by 1 s (issue #13: to the second, so trains with orders can be kept apart)
    rows.push_back({{"CtxStart", "STARTS:"},
                    {{{"CtxStartNow", "AT ONCE"}, w == 0, [set_wait] { set_wait(0); }},
                     {{nullptr, "-"}, false, [set_wait, w] { set_wait(w > edit_time_step() ? w - edit_time_step() : 0); }},
                     {{nullptr, wait_text.c_str()}, w > 0, [set_wait, w] { set_wait(w ? w : 10); }},
                     {{nullptr, "+"}, false, [set_wait, w] { set_wait(w + edit_time_step()); }}},
                    {"TipStart", "Starts: the order begins at once or so many seconds after the level starts (- +: 10 s, with Shift 1 s); "
                                 "until then the train stands"}});
}

// A train of the enemy, the neutrals or the pirates with an order, in a map that runs arrivals: REBUILT
// WHEN LOST - NO, ONCE, 3 TIMES, ALWAYS - and the wait after the loss (the runner's plan entry of
// plan_when 3, editor_mission.cpp). The player's trains are the player's to build.
void rebuild_row(uint8_t* o, std::vector<ContextRow>& rows) {
    const int army = army_of(o);
    Order order;
    if (!mission_arrivals().on || !train_order(o, order)) return;
    auto set = [o](int rebuild, int wait) {
        const std::vector<uint8_t*> cars = all_cars();
        const std::vector<State> before = states(cars);
        for (uint8_t* k : train_of(o)) {
            Order now;
            if (!order_of(k, now)) continue;
            now.rebuild = rebuild;
            now.rebuild_wait = (std::max)(10, wait);
            set_order(k, true, now);
        }
        commit_cars({"OpRebuild", "rebuilt when lost"}, cars, before);
    };
    const int r = order.rebuild, w = order.rebuild_wait;
    uint8_t* factory = army == 1 ? nullptr : rebuild_factory(o);   // ours: the player's factory builds it too
    rows.push_back({{"CtxRebuild", "REBUILT:"},
                    {{{"CtxRebuildNo", "NO"}, r == 0, [set, w] { set(0, w); }},
                     {{"CtxRebuildOnce", "ONCE"}, r == 1, [set, w] { set(1, w); }},
                     {{"CtxRebuild3", "3 TIMES"}, r == 3, [set, w] { set(3, w); }},
                     {{"CtxRebuildAlways", "ALWAYS"}, r < 0, [set, w] { set(-1, w); }}},
                    army == 1 ? UiText{"TipRebuildEnemy", "Rebuilt when lost: when its locomotive is destroyed or taken, the enemy's AI builds the same "
                                                          "train in its first free factory and gives it the same order"}
                    : factory ? UiText{"TipRebuildOwn", "Rebuilt when lost: when its locomotive is destroyed or taken, the nearest factory of its "
                                                        "army builds the same train, car by car, paid by its army, and sends it to the same order"}
                              : UiText{"TipRebuildNoFactory", "Rebuilt when lost: its army has no factory on the map - nothing would build it"}});
    if (r != 0) {
        static std::string wait_text;
        wait_text = ui_printf(ui_format("CtxRebuildWait", "%d S AFTER THE LOSS"), w);
        rows.push_back({{"CtxRebuildAfter", "REBUILT IN:"},
                        {{{nullptr, "-"}, false, [set, r, w] { set(r, w - edit_time_step()); }},
                         {{nullptr, wait_text.c_str()}, true, nullptr},
                         {{nullptr, "+"}, false, [set, r, w] { set(r, w + edit_time_step()); }}},
                        {"TipRebuildWait", "Rebuilt in: how long after the loss the factory starts the new train (- +: 10 s, with Shift 1 s)"}});
    }
}

const char* const RED_PASS_KEYS[] = {"CtxRedPassOurs", "CtxRedPassEnemy", "CtxRedPassNeutral", "CtxRedPassPirates"};
const char* const RED_PASS[] = {"DRIVES ON (ALL OURS)", "DRIVES ON (ALL ENEMY)", "DRIVES ON (ALL NEUTRALS)", "DRIVES ON (ALL PIRATES)"};
// A train on an editor map, any army: whether the trains of its army stop at the red
// lights - a one-way line against their way - or drive through (red_lights.cpp, PASS_RED_LIGHTS in the
// settings' block). One rule for the whole army: the engine tests the army bits of the car.
void red_light_row(uint8_t* o, std::vector<ContextRow>& rows) {
    const int army = army_of(o);
    if (!mission_managed()) return;
    const int bit = 1 << army;
    const bool on = (mission_factories().ai.red_lights & bit) != 0;
    auto set = [bit, army](bool pass) {
        const FactoryState before = mission_factories();
        AiKnobs& ai = mission_factories().ai;
        ai.red_lights = pass ? (ai.red_lights | bit) : (ai.red_lights & ~bit);
        if (mission_factories() == before) return;
        edit_commit_factories({"OpRedLights", "red lights"}, before);
        if (pass)
            MESSAGE("MsgRedPass", "red lights: the trains of army %d (%s) drive on along the one-way lines; the other armies' stop", army,
                    army_name(army));
        else
            MESSAGE("MsgRedStop", "red lights: the trains of army %d (%s) stop at them, as every train does", army, army_name(army));
    };
    rows.push_back({{"CtxRedLights", "AT RED LIGHTS:"},
                    {{{"CtxRedStops", "STOPS"}, !on, [set] { set(false); }},
                     {{RED_PASS_KEYS[army & 3], RED_PASS[army & 3]}, on, [set] { set(true); }}},
                    {army == 2 ? "TipRedNeutral" : army == 3 ? "TipRedPirates" : "TipRedArmy",
                     army == 2   ? "Red lights: whether the neutrals' trains stop at a one-way line against their way, as every train does, or "
                                   "drive on along it - one rule for every neutral train of the map"
                     : army == 3 ? "Red lights: whether the pirates' trains stop at a one-way line against their way, as every train does, or "
                                   "drive on along it - one rule for every pirate train of the map"
                                 : "Red lights: whether the trains of this army stop at a one-way line against their way, as every train does, "
                                   "or drive on along it - one rule for every train of the army"}});
}

// The gun `nvid` (0: none) into socket `i` of the host: the old one goes, the new one comes.
void set_socket(uint8_t* host, size_t i, int nvid) {
    const std::vector<Socket> sockets = sockets_of(nvid_of(host), at<int>(host, O_DIRECTION));
    const std::vector<uint8_t*> guns = guns_on(host);
    const int army = faction_of(host);   // before the old gun goes
    if (i >= sockets.size()) return;
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    if (guns[i]) {
        if (nvid_of(guns[i]) == nvid) return;
        objects.push_back(guns[i]);
        before.push_back(state_of(guns[i]));
        State gone = before.back();
        gone.present = false;
        apply(guns[i], gone);
    }
    if (nvid)
        if (uint8_t* g = fit_gun(host, sockets[i], nvid, army)) {
            objects.push_back(g);
            State none = state_of(g);
            none.present = false;
            before.push_back(none);
        }
    if (objects.empty()) return;
    commit({"OpSocket", "socket"}, objects, before);
    g_selection = group_of(host);
    MESSAGE("MsgSocket", "socket %d of VID %d: %s", static_cast<int>(i + 1), nvid_of(host),
            nvid ? (ui_unit_name(nvid) ? ui_unit_name(nvid) : std::to_string(nvid).c_str()) : ui_text("WordEmpty", "empty"));
}

// The VID `nvid` (0: none) into slot `i` of a whole: the old piece goes, the new one comes.
void set_piece(uint8_t* host, size_t i, int nvid, int army) {
    const std::vector<Piece>& kinds = kinds_of(host);
    const std::vector<uint8_t*> pieces = pieces_on(host);
    if (army < 0) army = faction_of(host);   // before the old piece goes
    if (i >= kinds.size()) return;
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    if (pieces[i]) {
        if (nvid_of(pieces[i]) == nvid && army_of(pieces[i]) == piece_army(kinds[i], army)) return;
        objects.push_back(pieces[i]);
        before.push_back(state_of(pieces[i]));
        State gone = before.back();
        gone.present = false;
        apply(pieces[i], gone);
    }
    if (nvid)
        if (uint8_t* q = make_piece(host, kinds[i], nvid, army)) {
            objects.push_back(q);
            State none = state_of(q);
            none.present = false;
            before.push_back(none);
        }
    if (objects.empty()) return;
    commit({"OpPiece", "piece"}, objects, before);
    g_selection = group_of(host);
    MESSAGE("MsgPiece", "VID %d: piece %d is VID %d now (0: none)", nvid_of(host), static_cast<int>(i + 1), nvid);
}

// The pieces a whole is missing (a map made before, a piece deleted elsewhere) put at their places.
void complete_whole(uint8_t* host) {
    const std::vector<Piece>& kinds = kinds_of(host);
    const std::vector<uint8_t*> pieces = pieces_on(host);
    std::vector<uint8_t*> objects;
    for (size_t i = 0; i < kinds.size(); ++i)
        if (!pieces[i] && !kinds[i].optional)
            if (uint8_t* q = make_piece(host, kinds[i], kinds[i].nvid, faction_of(host))) objects.push_back(q);
    if (objects.empty()) return;
    std::vector<State> before = states(objects);
    for (State& s : before) s.present = false;
    commit({"OpComplete", "complete"}, objects, before);
    g_selection = group_of(host);
    MESSAGE("MsgCompleted", "VID %d: %u pieces put back", nvid_of(host), static_cast<unsigned>(objects.size()));
}

// ---- the fly nest ----
//
// l06 has two nests (265) and spawns their flies in its script: the eastern one waves of green flies
// (263) - 2 for every AA gun on the map, less up to as many, 2 to 4 -, 25 s after the last wave of
// them was gone; the western one grey flies (262) on guard - 1 or 2 while a unit of the player's
// (not a factory or repair point) is within 400 px and none of its flies is left, 3 s after, and 6
// to 9 when it is destroyed. The flies are of the nest's army and find their targets themselves (the
// AVIA weapon: 2000 px). The editor's nest is one of the two kinds - its direction, which a nest of one
// direction (nDir 1) does not show: 0 waves, 64 on guard - and the runner's NestTact spawns them.
constexpr int VID_NEST = 265, NEST_GUARD = 64;

bool nest_guards(uint8_t* o) { return at<int>(o, O_DIRECTION) >= NEST_GUARD; }

void set_nest_kind(uint8_t* o, bool guard) {
    if (nest_guards(o) == guard) return;
    const std::vector<State> before = states({o});
    reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(o, nullptr, guard ? NEST_GUARD : 0);
    commit({"OpNest", "fly nest"}, {o}, before);
    MESSAGE("MsgNest", "fly nest: %s", guard ? ui_text("CtxNestGuard", "GREY, ON GUARD") : ui_text("CtxNestWaves", "GREEN, IN WAVES"));
}

// ---- mines ----
//
// The explosive mine (86) is what the repair car lays: a unit of the car's army that the engine
// hides from the other armies (VID flag 0x20000: Object_Construct and Object_SetArmy hide one whose
// army is not the player's) and that ai_default_event.lgc runs - F086_0 arms it once its car has
// gone and closes its rail point to its own army (SetSemaphore 4 + army), any other train within
// 30 px sets it off (1000 damage in 100 px, VID flag 0x4000000), a repair car of another army takes
// it. The mine marker (89) is the authors' placeholder: TrainsTact makes the first five of a map an
// enemy mine one time in three and deletes them all. The editor places the mine itself, in the army
// chosen (the palette's row), on the rail point nearest within 40 px - a mine works on the track -
// and marks every mine and marker with its army, since the engine hides a mine of another army than
// the player's in the editor too; a marker's panel makes it a mine.
void mine_from_marker(uint8_t* marker) {
    std::vector<uint8_t*> objects{marker};
    std::vector<State> before = states(objects);
    State gone = before[0];
    gone.present = false;
    apply(marker, gone);
    if (uint8_t* m = create(VID_MINE, at<float>(marker, O_X), at<float>(marker, O_Y), at<float>(marker, O_Z), 0, 1)) {
        objects.push_back(m);
        State none = state_of(m);
        none.present = false;
        before.push_back(none);
        g_selection = {m};
    }
    commit({"OpMine", "mine"}, objects, before);
    g_context = nullptr;
    MESSAGE("MsgMineMade", "the marker is now a mine of army 1 (%s)", army_name(1));
}

// ---- frozen animations ----
//
// FROZEN: NO / YES in the panel of an object whose picture moves (GitHub issue #21, idea 4): its animation
// held on one frame - a mill that does not turn, a broken pump -, chosen with FRAME: - +, in the editor,
// in Run the level and in the played map (frozen.cpp: a command of its own stack, saved with the map).
// For the objects that stand - not units, buildings, cars, rails or regions, not a VID that moves - whose
// animation has more than one frame and whose stack has no other command (a red semaphore's is its colour).
constexpr size_t V_CAN_MOVE = 0x410;
bool can_freeze(uint8_t* o) {
    if (!o || removed(o) || is_unit_class(class_of(o)) || class_of(o) == B_RAIL || is_region(o) || at<int>(vid_of(o), V_CAN_MOVE))
        return false;
    const int commands = at<int>(o + O_COMMANDS, LIST_COMMANDS_COUNT);
    return frozen::frames(o) > 1 && commands == (frozen::held(o) >= 0 ? 1 : 0);
}

// Holds the object on `frame` of its animation (-1 lets it go), one step of the history.
void set_frozen(uint8_t* o, int frame) {
    if (frozen::held(o) == frame) return;
    const std::vector<State> before = states({o});
    frozen::hold(o, frame);
    commit({"OpFrozen", "frozen animation"}, {o}, before);
    if (frame >= 0)
        MESSAGE("MsgFrozen", "VID %d stands still on frame %d of %d, in the game too", nvid_of(o), frame + 1, frozen::frames(o));
    else
        MESSAGE("MsgUnfrozen", "VID %d moves again", nvid_of(o));
}

// FRAME's - and +: the frame before or after, round.
void step_frozen(uint8_t* o, int by) {
    const int n = frozen::frames(o), now = frozen::held(o);
    if (n > 0 && now >= 0) set_frozen(o, ((now + by) % n + n) % n);
}

std::vector<ContextRow> context_rows(uint8_t* o) {
    std::vector<ContextRow> rows;
    const int nvid = nvid_of(o);
    if (is_marker(o)) {
        // the authors' reinforcement point (a map with waves): the army it gets in play (never its
        // parking army 3, which ReinforcementInit takes it away by), and the panel that makes such trains now
        rows.push_back({{"CtxInPlay", "IN PLAY:"}, {{marker_in_play(), true, nullptr}}});
        rows.push_back({{"CtxArrivals", "ARRIVALS:"},
                        {{{"CtxOpenArrivals", "OPEN THE PANEL (0)"}, false, [] {
                              g_context = nullptr;
                              panel_open_arrivals();
                          }}}});
    } else if (class_of(o) != B_RAIL) {
        ContextRow army{{"CtxArmy", "ARMY:"}, {}};
        for (int a = 0; a < 4; ++a)
            army.choices.push_back({{ARMY_CHOICE_KEYS[a], ARMY_CHOICES[a]}, faction_of(o) == a, [a] { set_army(a); }});
        rows.push_back(army);
    }
    if (is_region(o)) {   // its size, splashes and fog
        rows.clear();
        // the light water's region by whole tiles of its picture (its frame is then where its water ends)
        const float step = nvid_of(o) == VID_REGION_WATER ? WATER_TILE : 32, least = nvid_of(o) == VID_REGION_WATER ? WATER_TILE : 16;
        rows.push_back({{"CtxSize", "SIZE:"},
                        {{{"CtxWider", "WIDER"}, false, [o, step] { region_change(o, [o, step] { at<float>(o, RG_WIDTH) += step; }); }},
                         {{"CtxNarrower", "NARROWER"}, false, [o, step, least] {
                              region_change(o, [o, step, least] { at<float>(o, RG_WIDTH) = (std::max)(least, at<float>(o, RG_WIDTH) - step); });
                          }},
                         {{"CtxTaller", "TALLER"}, false, [o, step] { region_change(o, [o, step] { at<float>(o, RG_HEIGHT) += step; }); }},
                         {{"CtxLower", "LOWER"}, false, [o, step, least] {
                              region_change(o, [o, step, least] { at<float>(o, RG_HEIGHT) = (std::max)(least, at<float>(o, RG_HEIGHT) - step); });
                          }}}});
        ContextRow splash{{"CtxSplash", "EXPLOSIONS:"}, {}};
        const UiText SPLASH_NAMES[] = {{"CtxSplashNone", "AS THEY ARE"}, {"CtxSplashWater", "ON WATER"}, {"CtxSplashLava", "ON LAVA"}};
        for (int s = 0; s < 3; ++s)
            splash.choices.push_back({SPLASH_NAMES[s], region_splash(o) == s, [o, s] { region_change(o, [o, s] { set_region_splash(o, s); }); }});
        rows.push_back(splash);
        ContextRow fog{{"CtxFog", "FOG:"}, {}};
        const int level = static_cast<int>(std::lround(at<float>(o, O_Z)));
        for (const FogPreset& f : FOGS) {
            const int low = f.above ? level - f.below : 0, high = f.above ? level + f.above : 0;
            const bool current = !f.above ? at<int>(o, RG_HIGH) <= at<int>(o, RG_LOW)
                                          : at<int>(o, RG_HIGH) == high && at<int>(o, RG_LOW) == low && at<uint32_t>(o, RG_COLOUR) == f.colour;
            const uint32_t colour = f.colour;
            const bool preset = f.above != 0, darkens = f.darkens;
            fog.choices.push_back({f.name, current, [o, low, high, colour, preset, darkens] {
                                       region_change(o, [o, low, high, colour, preset, darkens] {
                                           set_region_fog(o, low, high, colour);
                                           if (preset) at<uint32_t>(o, RG_FLAGS) = darkens ? at<uint32_t>(o, RG_FLAGS) | 2u : at<uint32_t>(o, RG_FLAGS) & ~2u;
                                       });
                                   }});
        }
        rows.push_back(fog);
        const uint32_t flags = at<uint32_t>(o, RG_FLAGS);
        // flag 2: Graphics_DrawFog's source blend ZERO in place of ONE - the fog takes light away instead of
        // adding its colour, as mission 1's and mission 7's do. Added light shows nothing on bright ground
        // (a mist over snow), a darkening fog nothing on dark ground: the player chooses
        rows.push_back({{"CtxFogLook", "FOG LOOK:"},
                        {{{"CtxFogLightens", "LIGHTENS"}, !(flags & 2), [o] { region_change(o, [o] { at<uint32_t>(o, RG_FLAGS) &= ~2u; }); }},
                         {{"CtxFogDarkens", "DARKENS"}, (flags & 2) != 0, [o] { region_change(o, [o] { at<uint32_t>(o, RG_FLAGS) |= 2u; }); }}},
                        {"TipFogLook", "Fog look: LIGHTENS adds its colour (for dark ground); DARKENS takes light away (for snow and sand)"}});
        // flag 8: the fog over the whole view and the pairs anywhere on the map (Vid_GetTerrainVariant skips
        // the rectangle with it) - so OVER, not FOG OVER
        rows.push_back({{"CtxFogOver", "OVER:"},
                        {{{"CtxFogRegion", "THE REGION"}, !(flags & 8), [o] { region_change(o, [o] { at<uint32_t>(o, RG_FLAGS) &= ~8u; }); }},
                         {{"CtxFogView", "THE WHOLE MAP"}, (flags & 8) != 0, [o] {
                              region_change(o, [o] { at<uint32_t>(o, RG_FLAGS) |= 8u; });
                              if (region_splash(o))   // flag 8 widens the pairs too (Vid_GetTerrainVariant)
                                  MESSAGE("MsgFogWholePairs", "region: over the whole map its explosions become splashes everywhere too");
                          }}}});
        // the fog's top: steady at its level; flag 1 - Region_Draw raises it once from 0 to its level and
        // leaves it there (the row said PULSING); flags 1 + 0x10 - region_pulse.cpp swings it between
        // the low and the high level, at one of three speeds
        const int motion = !(flags & RG_RISES) ? 0 : flags & RG_PULSES ? 2 : 1;
        auto set_motion = [o](uint32_t bits) {
            region_change(o, [o, bits] { at<uint32_t>(o, RG_FLAGS) = (at<uint32_t>(o, RG_FLAGS) & ~RG_MOTION) | bits; });
        };
        const uint32_t speed = flags & (RG_SLOW | RG_FAST);
        rows.push_back({{"CtxFogMotion", "FOG MOTION:"},
                        {{{"CtxFogSteady", "STEADY"}, motion == 0, [set_motion] { set_motion(0); }},
                         {{"CtxFogRises", "RISES AT THE START"}, motion == 1, [o, set_motion] {
                              set_motion(RG_RISES);
                              // in play it rises once after the map is loaded; here from now, to be seen
                              at<int>(o, RG_TOP) = 0;
                              MESSAGE("MsgFogRises", "region: the fog rises once from the bottom to its level - in play after the map is loaded");
                          }},
                         {{"CtxPulse", "PULSES"}, motion == 2, [set_motion, speed] { set_motion(RG_RISES | RG_PULSES | speed); }}},
                        {"TipFogMotion", "Fog motion: STEADY stays; RISES AT THE START comes up once after the map loads; PULSES rises and sinks"}});
        if (motion == 2)
            rows.push_back({{"CtxPulseSpeed", "PULSE:"},
                            {{{"CtxPulseSlow", "SLOW"}, speed == RG_SLOW, [set_motion] { set_motion(RG_RISES | RG_PULSES | RG_SLOW); }},
                             {{"CtxPulseNormal", "NORMAL"}, speed == 0, [set_motion] { set_motion(RG_RISES | RG_PULSES); }},
                             {{"CtxPulseFast", "FAST"}, speed == RG_FAST, [set_motion] { set_motion(RG_RISES | RG_PULSES | RG_FAST); }}}});
        rows.push_back({{"CtxDelete", "DELETE (DEL):"},
                        {{{"CtxDeleteIt", "DELETE"}, false, [o] {
                              delete_objects({o});
                              g_context = nullptr;
                          }}}});
        return rows;
    }
    faction_rows(o, rows);
    if (is_car(o)) {   // its train: the army's rules (above, and the red lights), the train, its orders, delete
        red_light_row(o, rows);
        ContextRow train{{"CtxTrain", "TRAIN:"}, {{{"CtxReverse", "TURN ROUND (R)"}, false, [o] { reverse_train(o); }}}};
        if (car_prev(o) || car_next(o)) train.choices.push_back({{"CtxTurnCar", "TURN CAR (E)"}, false, [o] { turn_car(o); }});
        if (coupling_partner(o)) train.choices.push_back({{"CtxCouple", "COUPLE (C)"}, false, [o] { couple(o); }});
        rows.push_back(train);
        ContextRow apart{{"CtxUncoupleRow", "UNCOUPLE:"}, {}};
        if (car_prev(o)) apart.choices.push_back({{"CtxUncoupleFront", "IN FRONT OF IT (U)"}, false, [o] { uncouple(o, false); }});
        if (car_next(o)) apart.choices.push_back({{"CtxUncoupleBehind", "BEHIND IT (SHIFT+U)"}, false, [o] { uncouple(o, true); }});
        if (!apart.choices.empty()) rows.push_back(apart);
        Order order;
        const bool has = train_order(o, order);
        auto pick = [o](int task) {
            return [o, task] {
                g_patrol_train = o;
                g_order_task = task;
                g_context = nullptr;
                if (task == TASK_AREA)
                    MESSAGE("MsgAreaPick", "area: click the middle of the area the train watches - anywhere on the map");
                else
                    MESSAGE("MsgPatrolPick", "patrol: click the point of the track the train goes to and fro to");
            };
        };
        auto current = [&](int task) { return (has && order.task == task) || (g_patrol_train == o && g_order_task == task); };
        ContextRow orders{{"CtxPatrol", "PATROL:"},
                          {{{"CtxPatrolNone", "NONE"}, !has && g_patrol_train != o, [o] {
                                g_patrol_train = nullptr;
                                set_train_order(o, 0, 0, 0);
                            }}}};
        ContextRow fights{{"CtxFights", "FIGHTS:"}, {}, {"TipFights", ""}};
        if (!mission_arrivals().on) {   // the script's PatrolEngine alone
            orders.choices.push_back({{"CtxPatrolTo", "TO A POINT..."}, current(TASK_PATROL), pick(TASK_PATROL)});
        } else {   // the runner's orders, every army the same kinds (the enemy's attack, guard, patrol: its AI's)
            orders.label = {"CtxOrders", "ORDERS:"};
            orders.choices.push_back({{"CtxOrderDrive", "DRIVE TO..."}, current(TASK_DRIVE), pick(TASK_DRIVE)});
            orders.choices.push_back({{"CtxOrderPatrol", "PATROL..."}, current(TASK_PATROL), pick(TASK_PATROL)});
            fights.choices.push_back({{"CtxOrderAttack", "ATTACK"}, current(TASK_ATTACK), [o] { set_train_order(o, TASK_ATTACK, 0, 0); }});
            fights.choices.push_back({{"CtxOrderGuard", "GUARD..."}, current(TASK_GUARD), pick(TASK_GUARD)});
            fights.choices.push_back({{"CtxOrderArea", "AREA..."}, current(TASK_AREA), pick(TASK_AREA)});
            fights.tip = army_of(o) == 1
                             ? UiText{"TipFightsEnemy", "Fights: ATTACK and GUARD give the train to the enemy's AI (it attacks the player / keeps the "
                                                        "point); AREA: it stays put, takes a hostile train in or near the area and comes back to its place"}
                             : UiText{"TipFightsOwn", "Fights: ATTACK hunts the nearest hostile train, one after another; GUARD goes to the point "
                                                      "and holds it (150 px); AREA: stays put and defends an area of your own, anywhere"};
        }
        static std::string order_tip;   // what stands in its way, else what the row does
        order_tip = has ? order_problem(o, order.task, order.x, order.y) : std::string();
        if (order_tip.empty())
            order_tip = ui_text("TipOrders", "Orders: what the train does when the level starts - a click on a choice that needs a point, then "
                                             "a click on the track");
        else
            order_tip = ui_printf(ui_format("TipOrderProblem", "Orders: %s"), order_tip.c_str());
        orders.tip = {nullptr, order_tip.c_str()};
        rows.push_back(orders);
        if (!fights.choices.empty()) rows.push_back(fights);
        if (has && order.task == TASK_AREA) area_row(o, order, rows);
        if (mission_arrivals().on) target_rows(o, rows);
        rebuild_row(o, rows);
        rows.push_back({{"CtxDelete", "DELETE (DEL):"},
                        {{{"CtxDeleteCar", "CAR"}, false, [o] {
                              delete_objects({o});
                              g_context = nullptr;
                          }},
                         {{"CtxDeleteTrain", "TRAIN (SHIFT+DEL)"}, false, [o] {
                              delete_objects(group_of(o));
                              g_context = nullptr;
                          }}}});
        return rows;
    }
    if (post_on_track(o)) {   // the trains of one way or the other along its track
        const int way = trains_way(at<int>(o, O_DIRECTION)), other = (way + 4) & 7;
        rows.push_back({{"CtxPostFor", "FOR TRAINS:"},
                        {{{WAY_CAPS_KEYS[way], WAY_CAPS[way]}, true, nullptr},
                         {{WAY_CAPS_KEYS[other], WAY_CAPS[other]}, false, [o] { turn_post(o); }}}});
    } else if (nvid == VID_WORKSHOP) {   // turned round on its leg
        rows.push_back({{"CtxTurn", "TURN:"}, {{{"CtxTurnRound", "ROUND (R / E)"}, false, [] { turn(1); }}}});
    } else if (nvid == VID_DEPOT || nvid == VID_CRUSHER || nvid == VID_SCYLLA) {
        rows.push_back({{"CtxTurn", "TURN:"}, {{{"CtxTurnByTrack", "BY ITS TRACK (DRAG IT)"}, true, nullptr}}});
    } else if (wreck_on_track(o)) {
        rows.push_back({{"CtxTurn", "TURN:"}, {{{"CtxTurnRound", "ROUND (R / E)"}, false, [] { turn(1); }}}});
    } else if (movable(o) && at<int>(vid_of(o), V_ND_DIR) > 1)
        rows.push_back({{"CtxTurn", "TURN:"},
                        {{{"CtxTurnLeft", "LEFT (E)"}, false, [] { turn(-1); }},
                         {{"CtxTurnRight", "RIGHT (R)"}, false, [] { turn(1); }}}});
    if (liftable(o))
        rows.push_back({{"CtxHeight", "HEIGHT:"},
                        {{{"CtxLiftDown", "LOWER"}, false, [] { lift(-LIFT_STEP, false); }},
                         {{"CtxLiftUp", "RAISE"}, false, [] { lift(LIFT_STEP, false); }},
                         {{"CtxOnGround", "ON THE GROUND"}, std::lround(lift_of(o)) == 0, [] { lift(0, true); }}}});
    if (can_freeze(o)) {
        const int held = frozen::held(o);
        rows.push_back({{"CtxFrozen", "FROZEN:"},
                        {{{"CtxFrozenNo", "NO"}, held < 0, [o] { set_frozen(o, -1); }},
                         {{"CtxFrozenYes", "YES"}, held >= 0, [o] { if (frozen::held(o) < 0) set_frozen(o, frozen::shown(o)); }}},
                        {"TipFrozen", "Frozen: the object's picture stops on one frame (FRAME: - + picks it), in the editor and in the "
                                      "game - a mill that does not turn, a broken pump. It can still be shot to pieces"}});
        if (held >= 0) {
            static std::string frame_text;   // the panel's rows are built again for every frame drawn
            frame_text = ui_printf(ui_format("CtxFrameOf", "%d OF %d"), held + 1, frozen::frames(o));
            rows.push_back({{"CtxFrame", "FRAME:"},
                            {{{nullptr, "-"}, false, [o] { step_frozen(o, -1); }},
                             {{nullptr, frame_text.c_str()}, true, nullptr},
                             {{nullptr, "+"}, false, [o] { step_frozen(o, 1); }}},
                            {"TipFrame", "Frame: which picture of its animation the frozen object shows"}});
        }
    }
    if (nvid == VID_SEMAPHORE) {
        const bool is_red = red(o);
        rows.push_back({{"CtxColour", "COLOUR (T):"},
                        {{{"CtxGreen", "GREEN"}, !is_red, [o] { if (red(o)) toggle_semaphore(); }},
                         {{"CtxRed", "RED"}, is_red, [o] { if (!red(o)) toggle_semaphore(); }}}});
        const bool own = own_line(o) >= 0;
        rows.push_back({{"CtxLine", "LINE (L):"},
                        {{is_red ? UiText{"CtxLineStops", "STOPS THEM"} : UiText{"CtxLineLetsIn", "LETS THEM IN"}, own,
                          [o] { post_line(red(o)); }},
                         {{"CtxLineNone", "NONE"}, !own, [] { post_line(false, true); }}}});
    }
    if (nvid == VID_CITADEL)
        rows.push_back({{"CtxInPlay", "IN PLAY:"}, {{{"CtxCitadelPlay", "KILLS ALL BUT ITS TOWER'S ARMY"}, true, nullptr}}});
    if (nvid == VID_CHARYBDIS)
        rows.push_back({{"CtxInPlay", "IN PLAY:"}, {{{"CtxCharybdisPlay", "PULLS IN OTHERS, EATS YOURS"}, true, nullptr}}});
    if (nvid == VID_CRUSHER) {
        rows.push_back({{"CtxInPlay", "IN PLAY:"}, {{{"CtxCrusherPlay", "BITES ALL BUT ITS ARMY EVERY 25 S"}, true, nullptr}}});
        ContextRow stops{{"CtxCrusherStops", "STOPS WHEN:"}, {}};
        for (int end = 0; end < 2; ++end)
            stops.choices.push_back({CRUSHER_ENDS[end], crusher_end(o) == end, [o, end] { set_crusher_end(o, end); }});
        rows.push_back(stops);
    }
    if (nvid == VID_SCYLLA)   // l06's are neutral and bite every army, one of an army spares it
        rows.push_back({{"CtxInPlay", "IN PLAY:"},
                        {{faction_of(o) == 2 ? UiText{"CtxScyllaPlay", "BITES EVERYONE EVERY 15 S"}
                                             : UiText{"CtxScyllaPlayArmy", "BITES ALL BUT ITS ARMY EVERY 15 S"},
                          true, nullptr}}});
    if (!pieces_of_kind(nvid).empty()) {   // a row for each slot of several VIDs, the missing put back
        const std::vector<Piece>& kinds = kinds_of(o);
        const std::vector<uint8_t*> pieces = pieces_on(o);
        bool missing = false;
        for (size_t i = 0; i < kinds.size(); ++i) {
            if (!kinds[i].optional) missing = missing || !pieces[i];
            if (kinds[i].choices.empty()) continue;
            ContextRow row{kinds[i].row, {}};
            for (const PieceChoice& c : kinds[i].choices) {
                const int n = c.nvid;
                row.choices.push_back({c.name, pieces[i] && nvid_of(pieces[i]) == n, [o, i, n] { set_piece(o, i, n); }});
            }
            if (kinds[i].optional) row.choices.push_back({kinds[i].none, !pieces[i], [o, i] { set_piece(o, i, 0); }});
            rows.push_back(row);
        }
        if (missing)
            rows.push_back({{"CtxPieces", "PIECES:"},
                            {{{"CtxComplete", "PUT THE MISSING BACK"}, false, [o] { complete_whole(o); }}}});
    }
    if (nvid == VID_NEST)
        rows.push_back({{"CtxFlies", "FLIES:"},
                        {{{"CtxNestWaves", "GREEN, IN WAVES"}, !nest_guards(o), [o] { set_nest_kind(o, false); }},
                         {{"CtxNestGuard", "GREY, ON GUARD"}, nest_guards(o), [o] { set_nest_kind(o, true); }}}});
    if (nvid == VID_MINE)
        rows.push_back({{"CtxInPlay", "IN PLAY:"}, {{{"CtxMinePlay", "SEEN BY ITS ARMY ONLY"}, true, nullptr}}});
    if (nvid == VID_MINE_MARKER) {
        rows.push_back({{"CtxInPlay", "IN PLAY:"}, {{{"CtxMarkerPlay", "AN ENEMY MINE ONE TIME IN THREE"}, true, nullptr}}});
        rows.push_back({{"CtxMakeIt", "MAKE IT:"}, {{{"CtxMakeMine", "A MINE"}, false, [o] { mine_from_marker(o); }}}});
    }
    if (nvid == VID_DEPOT)
        rows.push_back({{"CtxFactory", "FACTORY:"},
                        {{{"CtxFactoryOpen", "WHAT IT BUILDS..."}, false, [o] {
                              g_context = nullptr;
                              panel_open_factory(o);
                          }}}});
    const std::vector<Socket> sockets = sockets_of(nvid, at<int>(o, O_DIRECTION));
    const std::vector<uint8_t*> guns = guns_on(o);
    for (size_t i = 0; i < sockets.size(); ++i) {
        ContextRow row{{sockets.size() > 1 ? (i ? "CtxSocket2" : "CtxSocket1") : "CtxSocket",
                        sockets.size() > 1 ? (i ? "SOCKET 2:" : "SOCKET 1:") : "SOCKET:"},
                       {}};
        for (int gun : gun_choices(nvid)) {
            const UiText text = gun == 0 ? UiText{"CtxEmpty", "EMPTY"}
                                : gun == GUN_CANNON ? UiText{"CtxCannon", "CANNON"}
                                : gun == GUN_MISSILE ? UiText{"CtxMissile", "MISSILES"}
                                                     : UiText{"CtxPirateTower", "PIRATE TOWER"};
            const bool current = guns[i] ? nvid_of(guns[i]) == gun : gun == 0;
            row.choices.push_back({text, current, [o, i, gun] { set_socket(o, i, gun); }});
        }
        rows.push_back(row);
    }
    rows.push_back({{"CtxDelete", "DELETE (DEL):"},
                    {{{"CtxDeleteIt", "DELETE"}, false, [o] {
                          delete_objects(group_of(o));
                          g_context = nullptr;
                      }}}});
    return rows;
}

// Where the panel goes: beside the object and what goes with it (a fort's guns stay in sight), inside
// the view.
void context_box(uint8_t* o, int rows, float& x, float& y);
std::vector<ContextRow> open_rows();   // below

// The object's (or push line's) panel on the screen, false when none is open.
bool context_rect(Box& b) {
    if (g_context && removed(g_context)) return false;
    if (!g_context && (g_context_line < 0 || g_context_line >= static_cast<int>(mission_push_lines().size()))) return false;
    float x, y;
    const size_t n = open_rows().size();
    context_box(g_context, static_cast<int>(n), x, y);
    b = {x, y, x + CONTEXT_WIDTH, y + (n + 1) * CONTEXT_ROW};
    return true;
}

void context_box(uint8_t* o, int rows, float& x, float& y) {
    uint8_t* w = world();
    const Box v = ui_view();
    float sx, sy;
    if (!o && g_context_line >= 0 && g_context_line < static_cast<int>(mission_push_lines().size())) {   // a line: by its end
        sx = mission_push_lines()[g_context_line].ex - at<float>(w, W_CAMERA_X);
        sy = mission_push_lines()[g_context_line].ey - at<float>(w, W_CAMERA_Y);
    } else {
        sx = at<float>(o, O_X) - at<float>(w, W_CAMERA_X);
        sy = at<float>(o, O_Y) - at<float>(o, O_Z) - at<float>(w, W_CAMERA_Y);
    }
    float left = sx - 50, right = sx + 50;
    if (o)   // and what goes with it: a fort's guns stay in sight
        for (uint8_t* m : group_of(o))
            if (!is_car(m)) {
                const Box b = box_of(m);
                left = (std::min)(left, b.l - at<float>(w, W_CAMERA_X) - 12);
                right = (std::max)(right, b.r - at<float>(w, W_CAMERA_X) + 12);
            }
    float right_y = sy;   // the map's screen pixels in the interface's
    map_to_ui(left, sy);
    map_to_ui(right, right_y);
    const float height = (rows + 1) * CONTEXT_ROW;
    x = right;
    if (x + CONTEXT_WIDTH > v.r) x = left - CONTEXT_WIDTH;
    x = (std::max)(v.l, (std::min)(x, v.r - CONTEXT_WIDTH));
    y = (std::max)(v.t + 2 * LINE_HEIGHT, (std::min)(sy - height / 2, v.b - BASE_HEIGHT - SLOT - height));
}

// A push line's panel: its way, what it does, delete.
std::vector<ContextRow> line_rows(int i) {
    std::vector<ContextRow> rows;
    const PushLine& l = mission_push_lines()[i];
    rows.push_back({{"CtxLineWay", "DIRECTION:"}, {{{"CtxLineTurn", "TURN ROUND (R)"}, false, [i] {
                                                         g_push_selected = i;
                                                         push_change('R');
                                                     }}}});
    rows.push_back({{"CtxLineAction", "ACTION (T):"},
                    {{{"CtxLinePushes", "PUSHES TRAINS"}, l.flag != 0, [i] {
                          g_push_selected = i;
                          if (!mission_push_lines()[i].flag) push_change('T');
                      }},
                     {{"CtxLineOneWay", "ONE WAY ONLY"}, l.flag == 0, [i] {
                          g_push_selected = i;
                          if (mission_push_lines()[i].flag) push_change('T');
                      }}}});
    // whether it is the own line of the building it leaves or runs over ("A building's line"): shown when it
    // runs through one, or when it was set to no building's
    if (line_building_candidate(i) || l.no_building)
        rows.push_back({{"CtxLineBuilding", "BUILDING'S (B):"},
                        {{{"CtxYes", "YES"}, !l.no_building, [i] { set_line_building(i, false); }},
                         {{"CtxNo", "NO"}, l.no_building != 0, [i] { set_line_building(i, true); }}}});
    rows.push_back({{"CtxDelete", "DELETE (DEL):"}, {{{"CtxDeleteIt", "DELETE"}, false, [i] {
                                                         g_push_selected = i;
                                                         push_change(VK_DELETE);
                                                         g_context_line = -1;
                                                     }}}});
    return rows;
}

// The tips of the rows that give none themselves, by the row's label (the status line, context_tip).
struct LabelTip {
    const char *label, *key, *english;
};
const LabelTip LABEL_TIPS[] = {
    {"CtxArmy", "TipCtxArmy", "Army: whose it is - ours, the enemy's, the neutrals' or the pirates' (A)"},
    {"CtxNeutralFight", "TipCtxFight", "In a fight: whom it fights by the rules of the map"},
    {"CtxFires", "TipCtxFires", "It fires: whether its guns fire on their own"},
    {"CtxTrain", "TipCtxTrain", "Train: turn it round (R), turn this car alone (E), couple to the train along the track (C)"},
    {"CtxUncoupleRow", "TipCtxUncouple", "Uncouple: in front of this car (U - it and the cars behind it are a new train) or behind it (Shift+U - the cars behind it); nothing moves"},
    {"CtxDelete", "TipCtxDelete", "Delete: this object (Del) - a car, or its whole train (Shift+Del)"},
    {"CtxTurn", "TipCtxTurn", "Turn: R / E or Ctrl+wheel"},
    {"CtxPostFor", "TipCtxPostFor", "For trains: the way the trains this post is for go - the other way turns it round"},
    {"CtxColour", "TipCtxColour", "Colour: red stops its trains, green lets them in (T)"},
    {"CtxLine", "TipCtxLine", "Line: the post's own one-way line - what it does to its trains (L / Shift+L)"},
    {"CtxLineAction", "TipCtxLineAction", "Action: pushes the trains along it, or only forbids the way against it (T)"},
    {"CtxLineWay", "TipCtxLineWay", "Direction: the way the line runs - R turns it round"},
    {"CtxLineBuilding", "TipCtxLineBuilding", "Building's: the own line of the factory it leaves or the repair point it runs over - "
                                              "the factory's trains leave by it, a train at it captures the building; NO: the map maker's alone (B)"},
    {"CtxHeight", "TipCtxHeight", "Height: above the ground (PgUp / PgDn, Home: on the ground)"},
};

std::vector<ContextRow> open_rows() {
    std::vector<ContextRow> rows;
    if (g_context) rows = context_rows(g_context);
    else if (g_context_line >= 0 && g_context_line < static_cast<int>(mission_push_lines().size())) rows = line_rows(g_context_line);
    for (ContextRow& r : rows)
        if (!r.tip.key && !*r.tip.english && r.label.key)
            for (const LabelTip& t : LABEL_TIPS)
                if (std::strcmp(t.label, r.label.key) == 0) r.tip = {t.key, t.english};
    return rows;
}

// A row's texts as the panel lays them out: each choice in brackets (ui_clickable), a statement that is
// no choice (IN PLAY: ..., the value between - and +) as it is. They go on from `first` (the value column)
// a character apart; one that does not fit before `right` goes to the next line, which starts at `next`
// (under the label) - a choice whole, a statement broken at its spaces.
struct ContextPiece {
    size_t choice;
    std::string text;
    int line;
    float x;
};

std::vector<ContextPiece> context_pieces(const ContextRow& row, float first, float next, float right, float cw) {
    std::vector<ContextPiece> out;
    int line = 0;
    float cx = first;
    auto start = [&](int l) { return l == 0 ? first : next; };
    for (size_t c = 0; c < row.choices.size(); ++c) {
        const std::string text = row.choices[c].text.get();
        if (row.choices[c].act) {
            const std::string shown = ui_clickable(text);
            if (cx > start(line) && cx + shown.size() * cw > right) cx = start(++line);
            out.push_back({c, shown, line, cx});
            cx += (shown.size() + 1) * cw;
            continue;
        }
        std::string part;   // the statement's words on this line
        for (size_t p = 0; p <= text.size();) {
            size_t e = text.find(' ', p);
            if (e == std::string::npos) e = text.size();
            const std::string word = text.substr(p, e - p);
            p = e + 1;
            const std::string joined = part.empty() ? word : part + " " + word;
            if (cx + joined.size() * cw <= right || (part.empty() && cx == start(line))) {
                part = joined;
            } else {
                if (!part.empty()) out.push_back({c, part, line, cx});
                cx = start(++line);
                part = word;
            }
        }
        if (!part.empty()) {
            out.push_back({c, part, line, cx});
            cx += (part.size() + 1) * cw;
        }
    }
    return out;
}

void draw_context() {
    UiDrawing ui;
    g_context_hits.clear();
    g_context_tips.clear();
    if (g_context && removed(g_context)) g_context = nullptr;
    if (g_context_line >= static_cast<int>(mission_push_lines().size())) g_context_line = -1;
    if (!g_context && g_context_line < 0) return;
    const std::vector<ContextRow> rows = open_rows();
    float x, y;
    context_box(g_context, static_cast<int>(rows.size()), x, y);
    float cw = 8, ch = 13;
    if (uint8_t* font = vid_by_number(CONTEXT_FONT)) {
        cw = at<float>(font, V_SIZE_X);
        ch = at<float>(font, V_SIZE_Y);
    }
    char title[128];
    if (g_context) {
        const int nvid = nvid_of(g_context);
        const char* name = ui_unit_name(nvid) ? ui_unit_name(nvid) : object_name(nvid);
        std::string rail;   // a rail has no name of its own: the Track row's word and its kind
        if (!name && class_of(g_context) == B_RAIL) name = (rail = std::string(ui_text("OptRailKind", "RAIL:")) + " " + rail_kind_name(nvid)).c_str();
        std::snprintf(title, sizeof title, "%s (VID %d)", name ? name : "", nvid);
    } else {
        std::snprintf(title, sizeof title, "%s", ui_text("CtxLineTitle", "PUSH LINE"));
    }
    // the title in capitals, in the pack's code page (Czech "Lávový štěrk" -> "LÁVOVÝ ŠTĚRK")
    std::snprintf(title, sizeof title, "%s", ui_upper(title).c_str());
    const float right = x + CONTEXT_WIDTH - 8;   // where a row's texts end
    const POINT m = ui_mouse();
    for (size_t r = 0; r <= rows.size(); ++r) {   // the title's row, then the rows
        const float ry = y + r * CONTEXT_ROW;
        rows_plate({x, ry, x + CONTEXT_WIDTH, ry + CONTEXT_ROW});   // the rows' dark plate (the rows' look)
        if (r == 0) {
            draw_text_shadowed(CONTEXT_LIT, x + 10, ry + (CONTEXT_ROW - ch) / 2, title, CONTEXT_STEP + 1);
            continue;
        }
        const ContextRow& row = rows[r - 1];
        if (row.tip.key || *row.tip.english) g_context_tips.push_back({x, ry, x + CONTEXT_WIDTH, ry + CONTEXT_ROW, row.tip.get()});
        const std::vector<ContextPiece> pieces = context_pieces(row, x + 10 + CONTEXT_LABEL * cw, x + 10 + CONTEXT_LABEL * cw, right, cw);
        const int lines = pieces.empty() ? 1 : pieces.back().line + 1;
        // one line in the row's middle as always; a row of two lines (a long one in German or Hungarian) has
        // them 4 px apart, room for the underline under the first
        const float gap = ch + 4, top = ry + (CONTEXT_ROW - (lines * gap - 4)) / 2;
        auto line_top = [&](int l) { return top + l * gap; };
        auto box_top = [&](int l) { return lines == 1 || l == 0 ? ry : line_top(l) - 2; };
        auto box_bottom = [&](int l) { return lines == 1 || l == lines - 1 ? ry + CONTEXT_ROW : line_top(l) + ch + 2; };
        draw_text_shadowed(CONTEXT_FONT, x + 10, line_top(0), row.label.get(), CONTEXT_STEP + 1);
        for (const ContextPiece& p : pieces) {
            const Choice& choice = row.choices[p.choice];
            const float ty = line_top(p.line), width = p.text.size() * cw;
            const float t = box_top(p.line), b = box_bottom(p.line);
            const bool hover = choice.act && m.x >= p.x - 3 && m.x < p.x + width + 3 && m.y >= t && m.y < b;
            draw_text_shadowed(choice.current || hover ? CONTEXT_LIT : CONTEXT_FONT, p.x, ty, p.text.c_str(), CONTEXT_STEP + 1);
            if (choice.current) {   // what is set: underlined - a choice's words, not its brackets
                const float inner = choice.act ? cw : 0;
                ui_fill(graphics(), nullptr, p.x + inner, ty + ch + 1, p.x + width - inner, ty + ch + 3, 0xe0f0e080);
            }
            if (choice.act) g_context_hits.push_back({p.x - 3, t, p.x + width + 3, b, static_cast<int>(r - 1), static_cast<int>(p.choice)});
        }
        const bool past = std::any_of(pieces.begin(), pieces.end(), [&](const ContextPiece& p) { return p.x + p.text.size() * cw > right + 0.5f; });
        if (g_test && (lines > 2 || past)) {
            static std::vector<std::string> said;   // a test's log line once a row: it does not fit the panel
            const std::string what = std::string(title) + " / " + row.label.get();
            if (std::find(said.begin(), said.end(), what) == said.end()) {
                said.push_back(what);
                patch::log("edit: context panel %s: the row runs past the panel (%d lines)", what.c_str(), lines);
            }
        }
    }
    rows_edge({x, y, x + CONTEXT_WIDTH, y + (rows.size() + 1) * CONTEXT_ROW});   // the panel's thin edge, as the rows'
}

// Every mine and mine marker with its army: a square in the army's colour (ours green, the enemy
// red, the neutrals yellow, the pirates grey) and "MINE: ENEMY" / "MINE 1 IN 3: ENEMY" beside it -
// drawn by the editor only. A mine the engine hides (another army than the player's) is drawn too.
std::vector<uint8_t*> g_mine_labels;   // this frame's mines, for their labels (draw_mine_labels)

void draw_mines() {
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    static const uint32_t COLOURS[4] = {0xf030c030, 0xf0e03020, 0xf0e0d020, 0xf0909090};
    auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    std::vector<uint8_t*> mines;
    for_each_object([&](uint8_t* o) {
        if (!removed(o) && (nvid_of(o) == VID_MINE || nvid_of(o) == VID_MINE_MARKER)) mines.push_back(o);
    });
    g_mine_labels = mines;
    if (mines.empty()) return;
    // the squares now (Direct3D); the pictures and the labels (software) later, in the status lines'
    // lock (draw_mine_labels): a lock of their own here, after Direct3D drawing, was a sync with the GPU
    // of its own - 2.9 ms a frame on The Factory at 1920 x 1080 (issue #9's frame rate, 2026-11-11);
    // before that, mine by mine each label had its own lock after a square
    for (uint8_t* o : mines) {
        const float sx = at<float>(o, O_X) - cam_x, sy = at<float>(o, O_Y) - at<float>(o, O_Z) - cam_y;
        const int army = nvid_of(o) == VID_MINE_MARKER ? 1 : army_of(o);   // a marker becomes an enemy mine or nothing
        fill(graphics(), nullptr, sx - 12, sy - 12, sx + 12, sy - 10, COLOURS[army]);
        fill(graphics(), nullptr, sx - 12, sy + 10, sx + 12, sy + 12, COLOURS[army]);
        fill(graphics(), nullptr, sx - 12, sy - 12, sx - 10, sy + 12, COLOURS[army]);
        fill(graphics(), nullptr, sx + 10, sy - 12, sx + 12, sy + 12, COLOURS[army]);
    }
}

// The mines' hidden pictures and labels of draw_mines, in a lock taken already (the status lines').
void draw_mine_labels() {
    uint8_t* w = world();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    for (uint8_t* o : g_mine_labels) {
        if (removed(o)) continue;
        const float sx = at<float>(o, O_X) - cam_x, sy = at<float>(o, O_Y) - at<float>(o, O_Z) - cam_y;
        // hidden from the player: drawn where the engine would (draw_vid takes the map's y and lifts it by z
        // itself - given sy, which is lifted already, the flag stood its height above the mine)
        // drawn after the bar and the rows now (in their lock), so what of it falls on them is left out - the
        // bar covered it when the labels came before it
        auto covered = [](float x, float y) {
            map_to_ui(x, y);
            return on_bar(x, y) || on_options(x, y);
        };
        if ((at<uint32_t>(o, O_FLAGS) & 0x8000) && !covered(sx, sy) && !covered(sx, sy - 12) && !covered(sx, sy + 12))
            draw_vid_in(vid_of(o), 0, sx, at<float>(o, O_Y) - cam_y, at<float>(o, O_Z), army_of(o));
        const bool marker = nvid_of(o) == VID_MINE_MARKER;
        const int army = marker ? 1 : army_of(o);
        const std::string label = ui_printf(marker ? ui_format("MapMineMarker", "MINE 1 IN 3: %s") : ui_format("MapMine", "MINE: %s"),
                                            ui_text(ARMY_CHOICE_KEYS[army], ARMY_CHOICES[army]));
        uint8_t* font = vid_by_number(FONT_TIPS);
        const float cw = font ? at<float>(font, V_SIZE_X) : 6, ch = font ? at<float>(font, V_SIZE_Y) : 12;
        const float lx = sx + 15, ty = sy - 6;
        for (size_t c = 0; c < label.size(); ++c) {   // character by character: those on the bar or the rows stay out
            const float l = lx + cw * c;
            if (covered(l, ty) || covered(l + cw, ty) || covered(l, ty + ch) || covered(l + cw, ty + ch)) continue;
            const char one[2] = {label[c], 0};
            draw_text(FONT_TIPS, l, ty, one, false, 3);
        }
    }
    g_mine_labels.clear();
}

// While a host's panel is open: each socket's number at its place on the wall (the panel's rows
// SOCKET 1, SOCKET 2), an empty one framed.
void draw_sockets() {
    if (!g_context || removed(g_context)) return;
    const std::vector<Socket> sockets = sockets_of(nvid_of(g_context), at<int>(g_context, O_DIRECTION));
    if (sockets.empty()) return;
    uint8_t* w = world();
    const std::vector<uint8_t*> guns = guns_on(g_context);
    for (size_t i = 0; i < sockets.size(); ++i) {
        const float sx = at<float>(g_context, O_X) + sockets[i].dx - at<float>(w, W_CAMERA_X);
        const float sy = at<float>(g_context, O_Y) + sockets[i].dy - at<float>(g_context, O_Z) - sockets[i].dz - at<float>(w, W_CAMERA_Y);
        if (!guns[i]) {
            const uint32_t c = 0xe0f0e080;
            auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
            fill(graphics(), nullptr, sx - 9, sy - 9, sx + 9, sy - 7, c);
            fill(graphics(), nullptr, sx - 9, sy + 7, sx + 9, sy + 9, c);
            fill(graphics(), nullptr, sx - 9, sy - 9, sx - 7, sy + 9, c);
            fill(graphics(), nullptr, sx + 7, sy - 9, sx + 9, sy + 9, c);
        }
        if (sockets.size() > 1)   // above the gun, in front of the scene
            draw_text(FONT_TIPS, sx - 4, sy - 44, (" " + std::to_string(i + 1) + " ").c_str(), false, CONTEXT_STEP);
    }
}

void close_context() {
    g_context = nullptr;
    g_context_line = -1;
}

void open_context(uint8_t* o) {
    g_context = o;
    g_context_line = -1;
    if (o) {
        g_selection = group_of(o);
        patch::log("edit: context panel of VID %d", nvid_of(o));
    }
}

// A click while the panel is open: true when it was the panel's.
bool context_click(POINT m) {
    if (!g_context && g_context_line < 0) return false;
    for (const Hit& h : g_context_hits)
        if (m.x >= h.l && m.x < h.r && m.y >= h.t && m.y < h.b) {
            const std::vector<ContextRow> rows = open_rows();
            if (h.row < static_cast<int>(rows.size()) && h.choice < static_cast<int>(rows[h.row].choices.size())) {
                patch::log("edit: context %s %s", rows[h.row].label.english, rows[h.row].choices[h.choice].text.english);
                if (g_context) g_selection = group_of(g_context);
                rows[h.row].choices[h.choice].act();
                if (g_context && !removed(g_context)) g_selection = group_of(g_context);
            }
            return true;
        }
    float x, y;
    const size_t n = open_rows().size();
    context_box(g_context, static_cast<int>(n), x, y);
    const bool inside = m.x >= x && m.x < x + CONTEXT_WIDTH && m.y >= y && m.y < y + (n + 1) * CONTEXT_ROW;
    if (!inside) close_context();   // a click elsewhere closes it
    return true;
}

struct OverlayDrawing {   // the overlay of this frame being drawn (track_joints walks the rails once a frame)
    OverlayDrawing() { g_overlay_drawing = true; }
    ~OverlayDrawing() { g_overlay_drawing = false; }
};

void draw_overlay() {
    uint8_t* w = world();
    void* g = graphics();
    if (!w || !g) return;
    ++g_overlay_frame;
    const OverlayDrawing drawing;
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    g_ui = interface_editor_scale();   // the editor's interface this frame, the cursor with it
    interface_cursor_scale(g_ui);
    // over the bar or the rows: no tool's preview - unless a stroke begun on the map goes on under them
    const bool over_bar = !stroke_under_way() && (mouse_on_bar() || mouse_on_options());
    const float mx = cam_x + g_mouse.x, my = cam_y + g_mouse.y;

    prof::Lap lap;
    double began = ground_clock();
    if (g_show_heights || tool() == Tool::Height) draw_contours();
    draw_flood_preview();
    g_frame_times.contours += ground_clock() - began;
    lap.to(prof::ED_HEIGHTS);
    for (uint8_t* o : g_selection) circle(o, 1);
    // a selected train's patrol: its far point, marked like the route markers' squares
    int px = 0, py = 0;
    if (!g_selection.empty() && is_car(g_selection[0]) && train_patrol(g_selection[0], px, py)) {
        const float sx = px - cam_x, sy = py - cam_y;
        reinterpret_cast<FillRect_t>(FILL_RECT)(g, nullptr, sx - 5, sy - 5, sx + 5, sy + 5, 0xe0f0d020);
        Order o;
        train_order(g_selection[0], o);
        draw_text(FONT_TIPS, sx + 8, sy - 6,
                  o.task == TASK_DRIVE    ? ui_text("WordDrive", "drive")
                  : o.task == TASK_GUARD  ? ui_text("WordGuard", "guard")
                  : o.task == TASK_TARGET ? ui_text("WordTarget", "target")
                  : o.task == TASK_AREA   ? ui_text("WordArea", "area")
                                          : ui_text("WordPatrol", "patrol"),
                  false, 3);
        // an area watched (its radius) or a point guarded (a guard of ours, the neutrals' or the pirates': 150 px): a ring of dots in the army's colour
        const int army = army_of(g_selection[0]);
        const int radius = o.task == TASK_AREA ? o.radius : o.task == TASK_GUARD && army != 1 ? 150 : 0;
        static const uint32_t RING[4] = {0xf030c030, 0xf0e03020, 0xf0e0d020, 0xf0909090};
        for (int k = 0; radius > 0 && k < 120; ++k) {
            const float a = k * 6.2831853f / 120;
            const float dx = std::cos(a) * radius, dy = std::sin(a) * radius;
            reinterpret_cast<FillRect_t>(FILL_RECT)(g, nullptr, sx + dx - 1.5f, sy + dy - 1.5f, sx + dx + 1.5f, sy + dy + 1.5f, RING[army & 3]);
        }
        // the area watched from where the train stands: a line of small dots from its first car to the area's middle
        if (o.task == TASK_AREA) {
            uint8_t* front = train_of(g_selection[0]).front();
            const float fx = at<float>(front, O_X) - cam_x, fy = at<float>(front, O_Y) - at<float>(front, O_Z) - cam_y;
            const float length = std::sqrt((sx - fx) * (sx - fx) + (sy - fy) * (sy - fy));
            const int dots = static_cast<int>(length / 12);
            for (int k = 1; k < dots; ++k) {
                const float lx = fx + (sx - fx) * k / dots, ly = fy + (sy - fy) * k / dots;
                reinterpret_cast<FillRect_t>(FILL_RECT)(g, nullptr, lx - 1, ly - 1, lx + 1, ly + 1, RING[army & 3]);
            }
        }
    }
    if (g_patrol_train && !removed(g_patrol_train)) {   // picking it: the rail point under the cursor
        const TrackSpot spot = track_spot(mx, my, CAR_REACH);
        if (spot.found && spot.dot) {
            const float sx = at<int>(spot.dot, DOT_X) - cam_x, sy = at<int>(spot.dot, DOT_Y) - at<int>(spot.dot, DOT_Z) - cam_y;
            reinterpret_cast<FillRect_t>(FILL_RECT)(g, nullptr, sx - 5, sy - 5, sx + 5, sy + 5, 0xe020f020);
        }
    }
    lap.to(prof::ED_MARKS);
    int cursor = CURSOR_ARROW;
    if (over_bar && g_mouse.x >= 0 && !panel_open() && tool() == Tool::Track && !g_line.empty())
        draw_track();   // the line's next rails stay in sight with the cursor over the bar too
    if (!over_bar && g_mouse.x >= 0 && !panel_open()) {
        if (tool() == Tool::Delete) {
            if (uint8_t* o = pick(mx, my, delete_filter())) {
                const bool section = shift_down() && class_of(o) == B_RAIL;
                for (uint8_t* d : section ? section_of(o) : is_car(o) && !shift_down() ? std::vector<uint8_t*>{o} : group_of(o))
                    circle(d, 0);
            }
            cursor = CURSOR_DELETE;
        } else if (tool() == Tool::Place && nothing_picked()) {   // a palette's entry, nothing picked: no preview
            g_place_status = ui_text("StatusNothingPicked", "nothing picked - a click opens the palette to choose an object");
        } else if (tool() == Tool::Place && vid_by_number(place_nvid()) &&
                   at<int>(vid_by_number(place_nvid()), V_CLASS) == B_ENGINE) {   // a car: on the track
            uint8_t* v = vid_by_number(place_nvid());
            const CarPlan p = plan_car(g_mouse);
            g_place_status.clear();
            if (p.ok) {   // in the army it takes: the train's it couples to, else the one chosen (place_car)
                draw_linked_in(v, p.direction, p.spot.x - cam_x, p.spot.y - cam_y, p.spot.z,
                               p.couple_to ? army_of(p.couple_to) : place_army());
                if (p.couple_to) {
                    circle(p.couple_to, 1);
                    g_place_status = ui_printf(ui_format("StatusCarCouples", "%s: coupled to the train of VID %d"), place_label(),
                                               nvid_of(p.couple_to));
                }
                if (place_nvid() == VID_LOCOMOTIVE && (p.couple_to ? army_of(p.couple_to) : place_army()) == 3 && !reinforcement_marker() &&
                    (!mission_keeps_pirate_engines() || !on_map_xy(p.spot.x, p.spot.y)))
                    g_place_status = pirate_engine_note();   // the only one: the one taken away (is_marker)
            } else {
                g_place_status = std::string(place_label()) + ": " + p.why.get();
            }
        } else if (tool() == Tool::Place) {
            uint8_t* v = vid_by_number(place_nvid());
            g_place_status.clear();
            if (v) {
                const int nvid = place_nvid();
                const PlacePlan pl = plan_place(g_mouse, nvid, v);
                g_place_status = plan_status(pl);
                const float x = pl.x, y = pl.y, z = pl.z;
                const int direction = pl.direction;
                if (pl.ok && pl.how == Placed::Track && nvid == VID_SEMAPHORE) {
                    PushLine line;
                    const bool own = mission_managed() && !at_line_end(x, y, direction) && post_line_at(x, y, direction, entry().red, line);
                    PushLine stop;
                    if (own && entry().red && red_indicator_at(x, y, direction, stop)) draw_line(stop, POST_RED, false, false, -1, true);
                    else if (own) draw_line(line, POST_GREEN, false, false);
                    g_place_status = ui_printf(ui_format("StatusPostFor", "%s: for the trains going %s (R / E: the other side) - %s"),
                                               place_label(), way_name(direction),
                                               !own ? ui_text("PostNoLine", "no line of its own")
                                               : entry().red ? ui_text("PostKeepsOut", "its line keeps them out")
                                                             : ui_text("PostLetsIn", "its line lets them in"));
                }
                if (pl.ok && pl.how == Placed::Slot) {   // a flag: into the slot, at its height there
                    const Piece& slot = kinds_of(pl.flag_host)[pl.flag_slot];
                    float dz = slot.dz;
                    for (const PieceChoice& c : slot_vids(slot))
                        if (c.nvid == nvid) dz = c.dz;
                    const float fx = at<float>(pl.flag_host, O_X) + slot.dx, fy = at<float>(pl.flag_host, O_Y) + slot.dy;
                    draw_linked_in(v, slot.direction, fx - cam_x, fy - cam_y, at<float>(pl.flag_host, O_Z) + dz,
                                   piece_army(slot, place_army()));   // as set_piece makes it
                    circle(pl.flag_host, 1);
                } else if (pl.ok) {
                    float gx, gy;
                    cursor_cell(gx, gy);
                    draw_grid_near(gx, gy);
                    if (scatter_place()) draw_brush_circle(gx, gy, (std::max)(8.0f * g_radius, 12.0f));
                    const int made = pl.how == Placed::Pole ? VID_FLAGPOLE : nvid;
                    uint8_t* mv = vid_by_number(made);
                    const int md = pl.how == Placed::Pole ? 0 : direction;
                    // each part in the army place() gives it: the object and its guns the one placed, the pieces theirs
                    const int army = place_army();
                    if (mv) draw_linked_in(mv, md, x - cam_x, y - cam_y, z, army);
                    const std::vector<Socket> sockets = sockets_of(made, md);
                    const std::vector<int> fit = default_fit(made);
                    for (size_t i = 0; i < sockets.size() && i < fit.size(); ++i)
                        if (uint8_t* gun = vid_by_number(fit[i]))
                            draw_linked_in(gun, md, x + sockets[i].dx - cam_x, y + sockets[i].dy - cam_y, z + sockets[i].dz, army);
                    for (const Piece& piece : pieces_of_kind(made, md)) {
                        const int pn = pl.how == Placed::Pole ? nvid : piece.nvid;
                        float dz = piece.dz;
                        for (const PieceChoice& c : slot_vids(piece))
                            if (c.nvid == pn) dz = c.dz;
                        if (uint8_t* pv = vid_by_number(pn))
                            draw_linked_in(pv, piece.direction, x + piece.dx - cam_x, y + piece.dy - cam_y, z + dz,
                                           piece_army(piece, army));
                    }
                }
            }
        } else if (bed_painting()) {
            began = ground_clock();
            draw_paint_tool();
            g_frame_times.tool += ground_clock() - began;
        } else if (tool() == Tool::Track) {
            draw_track();
        } else if (tool() == Tool::Bridges) {
            draw_bridge_tool();
        } else if (tool() == Tool::PushLine) {
            // drawn below with the lines
        } else if (tool() == Tool::Height || tool() == Tool::Decals) {
            began = ground_clock();
            draw_ground_tool(tool() == Tool::Height);
            g_frame_times.tool += ground_clock() - began;
        } else if (tool() == Tool::Paint || tool() == Tool::Water) {
            began = ground_clock();
            draw_paint_tool();
            g_frame_times.tool += ground_clock() - began;
        } else if (g_drag.active && g_drag.moved) {
            cursor = CURSOR_MOVE;
            if (!g_drag.objects.empty()) draw_grid_near(at<float>(g_drag.objects[0], O_X), at<float>(g_drag.objects[0], O_Y));
        } else if (pick(mx, my)) {
            cursor = CURSOR_SELECT;
        }
    }
    set_cursor(cursor);
    lap.to(prof::ED_TOOL);
    draw_regions();
    lap.to(prof::ED_REGIONS);
    draw_track_marks();   // the Track tool's marks of the joints (Direct3D, no lock)
    draw_mines();
    if (ui_in_window()) {   // under a zoom the labels are the map's (the status lines' lock is the second pass's)
        SoftwareLock locked(vid_by_number(FONT_TIPS) != nullptr);
        draw_mine_labels();
        draw_sockets();   // an object's panel's socket numbers: on the map too
    }
    lap.to(prof::ED_MARKS);
    {
        const RailMemo memo;   // these three only read the rail network (RailMemo)
        draw_push_lines(tool() == Tool::PushLine);
        lap.to(prof::ED_LINES);
        draw_enemy_trains();
        lap.to(prof::ED_TRAINS);
        draw_arrivals();
        lap.to(prof::ED_ARRIVALS);
    }
}


// ---- the hint beside a control ----
//
// What a control does is said in the status line at the view's top left; the same words stand beside the control too
// once the cursor has rested on it HINT_DELAY (the maintainer's wish of 2026-11-30: "next to it, as a context hint,
// not in the corner of the screen"), in the hint's look - the mouse tips' font - and in front of a window: the frame's
// seven sockets, the palette's magnifier, search field, tube, list arrows, groups and army row, the pages' arrows, the
// help's contents, the Menu panel's rows, the Arrivals and factory panels' rows and their trains' cars (editor_panel.cpp
// panel_hint), an object's panel's rows, the bar's entries (their name, key and keys), its Help and Menu buttons and
// the music player. The hint takes the first side of the control in its order (right, left, below, above) where it
// fits whole inside the view - never over the control -, in lines of at most HINT_CHARS characters; on an object's
// panel only its right or left (the panel is drawn by Direct3D over a software text: the issue #9 above). Moving on
// the same control keeps it; another control, a button held or the Menu panel's HINTS UNDER THE CURSOR: OFF
// (EditorHints) - none. The status line keeps its words as well (at three times the size it is the one over the panel).
constexpr size_t HINT_CHARS = 58, HINT_MIN = 24;   // a line's characters at most; beside a control at least
constexpr int HINT_STEP = 25;   // in front of a window (its steps 10-13), as the status line drawn over it
struct ControlHint {
    Box box{};
    std::string text;
    const char* sides = "rlba";
};

// The control under the mouse with words to say, false none.
bool control_at(POINT m, ControlHint& h) {
    const float mx = static_cast<float>(m.x), my = static_cast<float>(m.y);
    float b[4] = {};
    if (const char* t = panel_hint(m, b, &h.sides)) {
        h.box = {b[0], b[1], b[2], b[3]};
        h.text = t;
        if (!panel_open()) h.box.t = (std::min)(h.box.t, rows_top());   // the bar's Help and Menu: above the rows on the bar too
        return true;
    }
    if (panel_open()) return false;
    for (const RowTip& t : g_context_tips)   // an object's panel: beside it, at the row's height
        if (mx >= t.l && mx < t.r && my >= t.t && my < t.b) {
            h.box = {t.l, t.t, t.r, t.b};
            h.text = t.tip;
            h.sides = "rl";
            return true;
        }
    if (const char* t = music_hint(m)) {   // the player at the top right: under it
        h.box = g_music_box;
        for (const MusicHit& hit : g_music_hits)
            if (mx >= hit.l && mx < hit.r && my >= hit.t && my < hit.b) h.box = {hit.l, hit.t, hit.r, hit.b};
        h.text = t;
        h.sides = "blra";
        return true;
    }
    if (const char* t = marker_tip(m)) {   // a marker above the bar's knobs: above it, else beside
        const Box bb = bar();
        const bool big = marker_at(mx, my) == 1;
        const float cx = bb.l + (big ? BASE_KNOB_BIG_X : BASE_KNOB_SMALL_X), cy = bb.t + (big ? MARK_BIG_Y : MARK_SMALL_Y);
        const float r = big ? BIG_R : SMALL_R + 3;
        h.box = {cx - r, cy - r, cx + r, cy + r};
        h.text = t;
        h.sides = "arl";
        return true;
    }
    const int i = bar_entry_at(mx, my);
    if (i < 0) return false;
    const Entry& e = ENTRIES[i];
    float cx, cy;
    entry_cell(i, cx, cy);
    h.box = {cx - SLOT / 2, (std::min)(cy - SLOT / 2, rows_top()), cx + SLOT / 2, cy + SLOT / 2};   // above the rows on the bar too
    const char* keys = nothing_picked(e) ? ui_text("HintChoose", "click: choose an object in the palette") : hint_of(e.tool);
    h.text = std::string(label_of(e)) + (*e.key ? std::string(" (") + e.key + ")" : std::string()) + (keys && *keys ? std::string(": ") + keys : "");
    h.sides = "arlb";   // above the bar
    return true;
}

// The words in lines of at most `chars` characters, broken at spaces (a longer word cut).
std::vector<std::string> hint_lines(const std::string& text, size_t chars) {
    std::vector<std::string> lines;
    std::string line;
    for (size_t p = 0; p < text.size();) {
        size_t e = text.find(' ', p);
        if (e == std::string::npos) e = text.size();
        std::string word = text.substr(p, e - p);
        p = e + 1;
        if (!line.empty() && line.size() + 1 + word.size() > chars) {
            lines.push_back(line);
            line.clear();
        }
        while (word.size() > chars) {
            lines.push_back(word.substr(0, chars));
            word = word.substr(chars);
        }
        line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

void draw_control_hint() {
    static ControlHint shown;   // the control the cursor rests on, since when
    static DWORD since = 0;
    ControlHint h;
    if (!hints_on() || g_mouse.x < 0 || g_drag.active || g_stroke.active || g_gstroke.active || g_sweep.active ||
        GetKeyState(VK_LBUTTON) < 0 || GetKeyState(VK_RBUTTON) < 0 || !control_at(ui_mouse(), h)) {
        shown.text.clear();
        return;
    }
    const DWORD now = GetTickCount();
    if (h.text != shown.text || h.box.l != shown.box.l || h.box.t != shown.box.t) {   // another control: the rest starts
        shown = h;
        since = now;
        return;
    }
    uint8_t* font = vid_by_number(FONT_TIPS);
    if (now - since < HINT_DELAY || !font) return;
    UiDrawing ui;
    const Box v = ui_view();
    const float cw = at<float>(font, V_SIZE_X), gap = 6;
    const Box& b = h.box;
    const float mid_x = (b.l + b.r) / 2, mid_y = (b.t + b.b) / 2;
    // beside it (right, left) the lines are as wide as the room there, down to HINT_MIN; below or above as wide as
    // HINT_CHARS (or the view)
    std::vector<std::string> lines;
    size_t longest = 0;
    float w = 0, hh = 0;
    auto lay = [&](float room) {
        const float chars = room / cw - 2;
        if (chars < HINT_MIN) return false;
        lines = hint_lines(h.text, (std::min)(HINT_CHARS, static_cast<size_t>(chars)));
        longest = 0;
        for (const std::string& l : lines) longest = (std::max)(longest, l.size());
        w = cw * (longest + 2), hh = LINE_HEIGHT * lines.size();
        return hh <= v.b - v.t - 4;
    };
    auto clamp_x = [&](float x) { return (std::max)(v.l + 2, (std::min)(x, v.r - 2 - w)); };
    auto clamp_y = [&](float y) { return (std::max)(v.t + 2, (std::min)(y, v.b - 2 - hh)); };
    float x = 0, y = 0;
    bool placed = false;
    for (const char* side = h.sides; *side && !placed; ++side) {
        switch (*side) {
        case 'r':
            if (lay(v.r - 2 - b.r - gap)) x = b.r + gap, y = clamp_y(mid_y - hh / 2), placed = x + w <= v.r - 2;
            break;
        case 'l':
            if (lay(b.l - gap - v.l - 2)) x = b.l - gap - w, y = clamp_y(mid_y - hh / 2), placed = x >= v.l + 2;
            break;
        case 'b':
            if (lay(v.r - v.l - 4)) x = clamp_x(mid_x - w / 2), y = b.b + gap, placed = y + hh <= v.b - 2;
            break;
        case 'a':
            if (lay(v.r - v.l - 4)) x = clamp_x(mid_x - w / 2), y = b.t - gap - hh, placed = y >= v.t + 2;
            break;
        }
    }
    if (!placed) return;   // no side has room: the status line says it
    for (size_t k = 0; k < lines.size(); ++k)
        draw_text(FONT_TIPS, x, y + k * LINE_HEIGHT, (" " + lines[k] + std::string(longest - lines[k].size(), ' ') + " ").c_str(), false, HINT_STEP);
}

// The editor's interface: the bar, the rows, the status lines, the music player, an object's panel, the tips, the
// hints and the panels - after the map's overlay at the level's own zoom, in the second pass under a zoom.
void draw_interface() {
    const OverlayDrawing drawing;   // the same frame as draw_overlay's
    prof::Lap lap;
    double began = ground_clock();
    draw_bar();
    draw_minimap();
    g_frame_times.bar += ground_clock() - began;
    lap.to(prof::ED_BAR);
    began = ground_clock();
    draw_options();
    g_frame_times.options += ground_clock() - began;
    lap.to(prof::ED_ROWS);

    // the status line, in the mouse tips' font on a dark band: the tool_text (or the entry under
    // the cursor), the undo and redo counts, "not saved" and the last message
    const Box v = ui_view();
    const POINT um = ui_mouse();
    g_status_ends.clear();
    music_tick();
    char status[400];
    char tool_text[160];
    const int hover = mouse_entry();
    const Entry& shown = hover >= 0 ? ENTRIES[hover] : entry();
    const bool palette = is_palette(shown);
    const int shown_nvid = palette ? g_picked_nvid[palette_of(shown)] : shown.nvid != 0 ? shown.nvid : decal_nvid();
    if (shown.tool == Tool::Place && shown_nvid > 0)
        std::snprintf(tool_text, sizeof tool_text, ui_format("StatusToolVid", "%s: VID %d, direction %d"),
                      palette && object_name(shown_nvid) ? object_name(shown_nvid) : label_of(shown), shown_nvid,
                      vid_by_number(shown_nvid) ? to_step(g_place_direction, at<int>(vid_by_number(shown_nvid), V_ND_DIR))
                                                : g_place_direction);
    else if (nothing_picked(shown))
        std::snprintf(tool_text, sizeof tool_text, ui_format("StatusToolNothing", "%s: nothing picked"), label_of(shown));
    else
        std::snprintf(tool_text, sizeof tool_text, "%s", label_of(shown));
    if (shown.tool == Tool::Place && shown_nvid > 0 && ((palette && &shown == &entry()) || side_entry(shown))) {   // the army placed
        const size_t n = std::strlen(tool_text);
        std::snprintf(tool_text + n, sizeof tool_text - n, ui_format("StatusToolArmy", ", army %d (%s)"), entry_army(shown),
                      army_name(entry_army(shown)));
    }
    if (hover >= 0 && *shown.key) std::snprintf(tool_text + std::strlen(tool_text), sizeof tool_text - std::strlen(tool_text), " (%s)", shown.key);
    if (const char* tip = panel_tip(um)) std::snprintf(tool_text, sizeof tool_text, "%s", tip);   // the Help or Menu button
    if (const char* tip = music_tip(um)) std::snprintf(tool_text, sizeof tool_text, "%s", tip);   // the music player
    if (const char* tip = marker_tip(um)) std::snprintf(tool_text, sizeof tool_text, "%s", tip);   // a marker of the bar
    if (const char* tip = context_tip(um)) std::snprintf(tool_text, sizeof tool_text, "%s", tip);   // a row of an object's panel
    if (const char* tip = arrivals_tip(um)) std::snprintf(tool_text, sizeof tool_text, "%s", tip);   // a row of the Arrivals panel
    if (const char* tip = factory_tip(um)) std::snprintf(tool_text, sizeof tool_text, "%s", tip);    // a row of a factory's panel
    // zoomed (Ctrl+wheel): how far and the key back, after "not saved"; at the level's own zoom nothing
    const int zoom = static_cast<int>(std::lround(zoom_relative() * 100));
    const std::string saved_zoom = std::string(g_dirty ? ui_text("StatusNotSaved", " - not saved") : "") +
                                   (zoom != 100 ? ui_printf(ui_format("StatusZoom", " - zoom %d%% (Ctrl+0: 100%%)"), zoom) : "");
    std::snprintf(status, sizeof status, ui_format("StatusLine", "EDITOR - %s - undo %u, redo %u%s   %s"), tool_text,
                  static_cast<unsigned>(g_undo.size()), static_cast<unsigned>(g_redo.size()),
                  saved_zoom.c_str(),
                  GetTickCount() - g_message_time < 6000 ? g_message.c_str() : "");
    SoftwareLock locked(vid_by_number(FONT_TIPS) != nullptr);   // the status lines are text only: one lock for all of them (above); not for the GDI text without the font
    if (!ui_in_window()) draw_mine_labels();   // the mines' labels in the same lock (draw_mines)
    status_line(v.l, v.t, status);
    if (tool() == Tool::Track && !g_track_bed) status_line(v.l, v.t + LINE_HEIGHT, g_track_status.c_str());
    if (tool() == Tool::PushLine) status_line(v.l, v.t + LINE_HEIGHT, g_push_status.c_str());
    if (tool() == Tool::Bridges) status_line(v.l, v.t + LINE_HEIGHT, g_bridge_status.c_str());
    if (g_arrival_pick != ArrivalPick::None) status_line(v.l, v.t + LINE_HEIGHT, g_arrival_status.c_str());
    const int under = strip_under_mouse();   // an object of the strip under the mouse
    if (under) {
        const char* name = object_name(under);
        if (bed_kind_of(under) >= 0)
            status_line(v.l, v.t + LINE_HEIGHT,
                        ui_printf(ui_format("StatusStripBed", "%s: %s, VID %d - a click picks the gravel bed %s: click / drag on the track gives the rails this bed"),
                                  strip().name.c_str(), name ? name : "?", under, bed_kind_label(bed_kind_of(under))).c_str());
        else
            status_line(v.l, v.t + LINE_HEIGHT,
                        ui_printf(ui_format("StatusStripHover", "%s: %s, VID %d - a click picks it"), strip().name.c_str(), name ? name : "?", under).c_str());
    } else if (tool() == Tool::Height || tool() == Tool::Decals || tool() == Tool::Paint || tool() == Tool::Water || bed_painting()) {
        status_line(v.l, v.t + LINE_HEIGHT, g_ground_status.c_str());
    }
    if (tool() == Tool::Region && !sheet_kind())
        status_line(v.l, v.t + LINE_HEIGHT,
                    ui_text("StatusRegion", "Region: drag its rectangle on the map; the right button on a region opens its panel (Select and Delete take one by a click inside)"));
    if (const WaterKind* k = tool() == Tool::Region ? sheet_kind() : nullptr) {
        const int level = water_level_of(k->nvid);
        status_line(v.l, v.t + LINE_HEIGHT,
                    ui_printf(ui_format("StatusSheet", "Region - a sheet of %s: drag lays its tiles there (Shift+drag: away), level %s (LEVEL - +); it shows where the ground is lower than its level"),
                              ui_text(k->key, k->english), level >= 0 ? std::to_string(level).c_str() : ui_text("WordNewSheetLong", "new: just over the ground under it")).c_str());
    }
    if (tool() == Tool::Delete && !delete_filtered())
        status_line(v.l, v.t + LINE_HEIGHT,
                    ui_text("StatusDelete", "Delete: a click or a drag deletes the objects under the cursor; Shift+click on a rail deletes its section, up to a junction or an end"));
    else if (tool() == Tool::Delete)   // the filter (TAKES, ARMY) set: what it takes
        status_line(v.l, v.t + LINE_HEIGHT,
                    ui_printf(ui_format("StatusDeleteFilter", "Delete takes only: %s - the rest under the cursor stays (TAKES: ALL takes everything again)"),
                              delete_filter_text().c_str()).c_str());
    if (tool() == Tool::Place && !g_place_status.empty() && !under)
        status_line(v.l, v.t + LINE_HEIGHT, g_place_status.c_str());
    const bool helps = (tool() == Tool::Place && !nothing_picked() && place_nvid() > 0 &&
                        at<int>(vid_by_number(place_nvid()) ? vid_by_number(place_nvid()) : vid_by_number(VID_GROUND), V_CLASS) != B_ENGINE) ||
                       (tool() == Tool::Decals && !bed_brush());
    if (helps) status_line(v.l, v.t + 2 * LINE_HEIGHT, helps_status().c_str());
    if (tool() == Tool::Select && !g_selection.empty() && liftable(g_selection[0]))   // the selected object's height
        status_line(v.l, v.t + LINE_HEIGHT,
                    ui_printf(ui_format("StatusLift", "height above the ground: %d (PgUp / PgDn, Shift by 16; Home: on the ground)"),
                              static_cast<int>(std::lround(lift_of(g_selection[0])))).c_str());
    if (tool() == Tool::Track && !g_track_bed) {
        char bed[400];
        std::snprintf(bed, sizeof bed, ui_format("StatusRailLevel", "rail (V): %s, level %d, every rail %s (Ctrl+wheel, PgUp / PgDn), under it (B: the bed): %s"),
                      rail_kind_name(RAIL_KINDS[g_rail_kind]), track_level(),
                      g_ramp > 0 ? ui_text("WordClimbs", "climbs") : g_ramp < 0 ? ui_text("WordDescends", "descends")
                                                                     : ui_text("WordFlat", "flat"),
                      under_name().c_str());
        const std::string ground = std::string(bed) + ui_printf(ui_format("StatusRaiseGround", ", the ground under rising rails (G): %s"), raise_name());
        status_line(v.l, v.t + 2 * LINE_HEIGHT, ground.c_str());
        status_line(v.l, v.t + 3 * LINE_HEIGHT, joints_status().c_str());   // the marks counted
    }
    int below = tool() == Tool::Track ? 4 : helps ? 3 : 2;   // below the tool's lines (the Track tool has three, the placing helps two)
    if (g_check_on) status_line(v.l, v.t + below++ * LINE_HEIGHT, g_check_status.c_str());   // Check the track
    if (!g_line_status.empty()) status_line(v.l, v.t + below++ * LINE_HEIGHT, g_line_status.c_str());   // the push line under the cursor
    if (!g_enemy_status.empty()) status_line(v.l, v.t + below * LINE_HEIGHT, g_enemy_status.c_str());
    locked.unlock();
    lap.to(prof::ED_STATUS);
    music_draw();
    if (!ui_in_window()) draw_sockets();   // under a zoom they are the map's (draw_overlay)
    draw_context();
    draw_row_tip();
    draw_hint();
    {
        UiDrawing ui;
        panel_draw(um);   // the Help and Menu buttons, an open panel in front of everything
    }
    draw_control_hint();   // in front of the panel
    // at three times on 2560 x 1440 a panel's device reaches the top of the screen: the first status line, which
    // says what the panel's row under the mouse does, again over it (at the normal size the device is clear of it)
    if (panel_open() && g_ui > 1) status_line(v.l, v.t, status, 25);   // in front of the panel (its steps 10-13)
    lap.to(prof::ED_PANELS);
}

// The map against the void: the camera of a held level goes 300 px past the map (camera.cpp), where
// nothing is drawn. The outside gets a dim grid (32 px) and the map's edge a frame, so an empty map
// stands out; the track out there stays visible between the lines.
void draw_map_frame() {
    uint8_t* w = world();
    const Box v = view();
    const float cam_x = at<float>(w, W_CAMERA_X), cam_y = at<float>(w, W_CAMERA_Y);
    const float l = -cam_x, t = -cam_y, r = grid_width() * 8.0f - cam_x, b = grid_height() * 8.0f - cam_y;
    const auto fill = reinterpret_cast<FillRect_t>(FILL_RECT);
    auto outside = [&](float x0, float y0, float x1, float y1) {   // a part of the view off the map
        x0 = (std::max)(x0, v.l);
        y0 = (std::max)(y0, v.t);
        x1 = (std::min)(x1, v.r);
        y1 = (std::min)(y1, v.b);
        if (x0 >= x1 || y0 >= y1) return;
        for (float x = std::ceil((x0 + cam_x) / 32) * 32 - cam_x; x < x1; x += 32) fill(graphics(), nullptr, x, y0, x + 1, y1, 0x50607080);
        for (float y = std::ceil((y0 + cam_y) / 32) * 32 - cam_y; y < y1; y += 32) fill(graphics(), nullptr, x0, y, x1, y + 1, 0x50607080);
    };
    outside(v.l, v.t, v.r, t);   // above the map
    outside(v.l, b, v.r, v.b);   // below
    outside(v.l, t, l, b);       // left
    outside(r, t, v.r, b);       // right
    const uint32_t edge = 0xd0e0c060;
    fill(graphics(), nullptr, l - 2, t - 2, r + 2, t, edge);
    fill(graphics(), nullptr, l - 2, b, r + 2, b + 2, edge);
    fill(graphics(), nullptr, l - 2, t, l, b, edge);
    fill(graphics(), nullptr, r, t, r + 2, b, edge);
}

void __fastcall DrawScene_editor(void* g, void* edx, int draw) {
    const bool held = editor_level_held() && draw;
    prof::Lap lap;
    relief_flush();   // the strokes' changes since the last frame: into the picture and its textures
    ground_flush();
    lap.to(prof::ED_FLUSH);
    const double began = ground_clock();
    g_draw_scene(g, edx, draw);
    g_frame_times.scene += ground_clock() - began;
    const soft::Window soft_window;   // the overlay's software pictures without a lock (fix 61)
    if (held) {
        ++g_frame_times.frames;
        prof::Lap frame;
        draw_map_frame();
        frame.to(prof::ED_FRAME);
        draw_overlay();
        if (!ui_in_window()) draw_interface();   // under a zoom: after the stretch (edit_interface_pass)
    }
    prof::Lap saved;
    if (draw && !(held && ui_in_window())) {   // the SAVED notice, also over the level Run the level runs - at the editor's size
        UiDrawing ui;
        panel_draw_saved();
    }
    saved.to(prof::ED_PANELS);
}

}  // namespace

// The cursor over the editor's own interface (the bar, the rows, an object's panel, the music player): the wheel
// there zooms nothing - as in play over the bar.
bool mouse_on_interface() {
    if (mouse_on_bar() || mouse_on_options()) return true;
    const POINT m = ui_mouse();
    Box b;
    if (context_rect(b) && b.contains(static_cast<float>(m.x), static_cast<float>(m.y))) return true;
    return on_music(static_cast<float>(m.x), static_cast<float>(m.y));
}

// ---- editor.cpp's side ----

// Ctrl, Shift and Alt as the keyboard has them (above g_ctrl): the level held again, a dialog closed, the
// game back from another window.
void edit_keys_forget() { g_alt = g_ctrl = g_shift = false; }

// A message of the editor window while the level is held; true when it was handled here.
bool edit_message(HWND window, UINT m, WPARAM w, LPARAM l) {
    g_view_window = window;
    // a press may begin a drag or a stroke (or a middle-button pan): a zoom's glide under way ends at its step first,
    // so what the press begins is in one view - else each glide frame moved the camera under a drag (the object
    // jumped away from the cursor) and a Delete sweep's last point (a stretch never swept)
    if (m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN || m == WM_MBUTTONDOWN) zoom_editor_settle();
    if (m >= WM_MOUSEFIRST && m <= WM_MOUSELAST && m != WM_MOUSEWHEEL) take_mouse(l);
    // a panel open (F1, the Help or Menu button during a right-button stroke) ends a stroke: the
    // Ground height's repeat timer went on raising the ground unseen under it, and a Paint stroke
    // painted after it with no button held until the next click
    if (panel_open() && stroke_under_way()) end_strokes("a panel opened");
    if (m == WM_LBUTTONDOWN && music_click(ui_of(l))) return true;   // the music player, also over an open panel
    if ((m == WM_KEYDOWN || m == WM_KEYUP) && w == VK_SHIFT) g_shift = m == WM_KEYDOWN;   // also while a panel takes the keys (Shift+- +)
    if (panel_message(window, m, w, ui_mouse())) {   // the Help and Menu buttons, an open panel
        if (panel_open() && stroke_under_way()) end_strokes("a panel opened");
        return true;
    }
    // the other button during a stroke does nothing (the stroke goes on to its own button's release);
    // a stroke whose button is no longer down (its release lost) ends first
    if ((m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN) && stroke_under_way()) {
        const int pressed = m == WM_LBUTTONDOWN ? VK_LBUTTON : VK_RBUTTON;
        if (g_held_button && g_held_button != pressed && (g_test || GetKeyState(g_held_button) < 0)) {
            patch::log("edit: stroke: %s goes on - the %s button ignored", stroke_kind(), pressed == VK_LBUTTON ? "left" : "right");
            return true;
        }
        end_strokes("its button was no longer held");
    }
    switch (m) {
    case WM_MOUSELEAVE:   // the cursor out of the window: no brush's outline left at its edge
        g_tracking_leave = false;
        if (!stroke_under_way()) no_mouse();
        return false;
    case WM_MOUSEMOVE:
        take_mouse(l);
        if (!g_test && !g_tracking_leave) {
            TRACKMOUSEEVENT t = {sizeof(t), TME_LEAVE, window, 0};
            g_tracking_leave = TrackMouseEvent(&t) != FALSE;
        }
        if (g_drag.active) continue_drag(g_mouse);
        continue_entry_drag(g_mouse);
        continue_line_drag(g_mouse);
        if (bridge_drag_on()) move_bridge_drag();
        if (panel_open() || !view().contains(static_cast<float>(g_mouse.x), static_cast<float>(g_mouse.y))) {
            // nothing is painted or raised under a panel (opening one ends the stroke) nor out of the window
            // (the mouse captured: a drag out of it painted and raised the map beyond the view along the way);
            // the stroke goes on where the cursor comes back (not along the way). A stroke begun on the map goes
            // on under the bar and the rows until its button is let go (issue #20: it stopped there); a press
            // on them stays theirs (WM_LBUTTONDOWN), and nothing of them is clicked by a stroke passing over
            g_stroke.gap = g_gstroke.gap = g_sweep.gap = true;
            return false;
        }
        if (g_sweep.active) sweep_to(g_mouse);
        if (g_stroke.active && tool() == Tool::Height) height_step();
        if (g_stroke.active && (tool() == Tool::Decals || tool() == Tool::Place)) decal_step(false);
        if (g_gstroke.active) ground_step(false);
        return false;   // the game scrolls by it
    case WM_LBUTTONDOWN: {
        take_mouse(l);
        if (context_click(ui_mouse())) return true;   // the open context panel
        if (marker_click(ui_mouse()) || minimap_click(ui_mouse())) return true;   // the bar's markers, the minimap
        const int i = mouse_entry();
        if (i >= 0) {
            if (ENTRIES[i].tool == Tool::Settings) editor_mission_settings();
            else choose_entry(i);
            return true;
        }
        if (options_click(ui_mouse())) return true;   // the rows of the ground's tools
        if (mouse_on_bar())
            return true;   // the plates of the bar: nothing under them is picked or placed
        if (g_arrival_pick != ArrivalPick::None) {   // a point for the Arrivals panel
            pick_arrival_at(cursor_dot());
            return true;
        }
        if (tool() == Tool::Select && start_entry_drag(g_mouse)) {
            if (g_entry_drag.active) {
                g_held_button = VK_LBUTTON;
                if (!g_test) SetCapture(window);
            }
            return true;
        }
        if (tool() == Tool::Select && start_mark_click()) return true;
        uint8_t* w0 = world();
        const float x = at<float>(w0, W_CAMERA_X) + g_mouse.x, y = at<float>(w0, W_CAMERA_Y) + g_mouse.y;
        if (tool() == Tool::Place && scatter_place()) {   // PLACE: SCATTER (X): a stroke, as the Decals tool's
            g_stroke = Stroke();
            g_stroke.active = true;
            g_stroke.nvid = place_nvid();
            g_stroke.army = place_army();
            decal_step(true);
            if (!g_test) SetCapture(window);
            patch::log("edit: stroke: scatter VID %d begun at %ld,%ld", g_stroke.nvid, g_mouse.x, g_mouse.y);
        } else if (tool() == Tool::Place) {
            place(g_mouse);
        } else if (bed_painting() && alt_down()) {   // the pipette: the bed there
            float px, py;
            mouse_on_map(px, py);
            bed_pipette(px, py, ground_paintable(true) ? ground_texture_at(px, py) : -1);
        } else if (bed_painting()) {   // PAINT BED: the Paint tool's stroke, as it was there
            start_ground_stroke(false);
            ground_step(true);
            if (!g_test) SetCapture(window);
            if (g_gstroke.active) patch::log("edit: stroke: %s begun at %ld,%ld", stroke_kind(), g_mouse.x, g_mouse.y);
        } else if (tool() == Tool::Bridges) {   // a chain from the press to the release
            start_bridge_drag();
            if (!g_test) SetCapture(window);
        } else if (tool() == Tool::Track) {   // a click starts a section, the next lays it and ends it
            if (g_line.empty()) start_line();
            else {
                const size_t steps = g_undo.size();
                lay_step();
                if (g_undo.size() != steps) end_line();   // laid: the next click starts anew (a rail's end within 20 px)
            }
        } else if (tool() == Tool::Height && alt_down()) {   // the pipette: the level for Flatten
            float cx, cy;
            const rail::Cell c = cursor_cell(cx, cy);
            if (in_grid(c)) {
                g_flatten_level = ground_cell(c.first, c.second);
                MESSAGE("MsgLevelTaken", "ground: level %d taken - Flatten goes to it", g_flatten_level);
            }
        } else if (tool() == Tool::Paint && alt_down()) {   // the pipette: the texture painted there
            float px, py;
            mouse_on_map(px, py);
            const int t = ground_paintable(true) ? ground_texture_at(px, py) : -1;
            if (t >= BED_TEXTURE || (t < 0 && on_bed_band(px, py))) {   // a bed: the Track tool's PAINT BED takes it
                bed_pipette(px, py, t);
            } else if (t >= 0) {
                g_texture = t;
                MESSAGE("MsgTextureTaken", "texture: %s (taken from the picture)", ground_texture_name(g_texture));
            } else {
                MESSAGE("MsgTextureOriginal", "the picture here is the original (or painted before this session)");
            }
        } else if (tool() == Tool::Height) {
            if (start_height_stroke(false)) {
                height_step();
                g_window = window;
                SetTimer(window, HEIGHT_TIMER, HEIGHT_REPEAT, nullptr);
                patch::log("edit: stroke: ground height (%s) begun at %ld,%ld", BRUSH_NAMES[static_cast<int>(g_stroke.brush)], g_mouse.x, g_mouse.y);
            }
            if (!g_test) SetCapture(window);
        } else if (tool() == Tool::Decals && bed_brush()) {   // a bed picked: the swap of the rails' bed
            start_bed_brush(shift_down());
            ground_step(true);
            if (!g_test) SetCapture(window);
            patch::log("edit: stroke: %s (the Decals strip, %s) begun at %ld,%ld", stroke_kind(), g_gstroke.erase ? "Shift: away" : bed_kind_name(g_bed_kind),
                       g_mouse.x, g_mouse.y);
        } else if (tool() == Tool::Decals) {
            g_stroke = Stroke();
            g_stroke.active = true;
            g_stroke.nvid = decal_nvid();
            if (!start_pipe_line()) decal_step(true);   // the pipeline: a line to its release
            if (!g_test) SetCapture(window);
        } else if (tool() == Tool::Paint || tool() == Tool::Water) {
            start_ground_stroke(tool() == Tool::Water);
            ground_step(true);
            if (!g_test) SetCapture(window);
            if (g_gstroke.active) patch::log("edit: stroke: %s begun at %ld,%ld", stroke_kind(), g_mouse.x, g_mouse.y);
        } else if (tool() == Tool::Region) {
            float sx, sy;
            mouse_on_map(sx, sy);
            g_region_start = {static_cast<LONG>(sx), static_cast<LONG>(sy)};
            g_region_drag = true;
            if (!g_test) SetCapture(window);
        } else if (tool() == Tool::PushLine) {
            float px, py;
            mouse_on_map(px, py);
            if (!g_push_started && mission_managed() && start_line_drag(px, py, g_mouse)) {   // an end of a line: selected, its drag begun
                if (g_line_drag.active && !g_test) SetCapture(window);
            } else {
                push_click(static_cast<int>(px), static_cast<int>(py));
            }
        } else if (tool() == Tool::Delete && alt_down()) {   // the pipette: THIS KIND, the kind of the object there
            delete_pipette(x, y);
        } else if (tool() == Tool::Delete) {   // a click, and a sweep while the button is held
            start_sweep(g_mouse);
            if (!g_test) SetCapture(window);
        } else if (g_patrol_train && !removed(g_patrol_train)) {   // the patrol's point
            uint8_t* c = g_patrol_train;
            g_patrol_train = nullptr;
            set_train_patrol(c, true, x, y);
        } else if (const int li = tool() == Tool::Select ? line_at(static_cast<int>(x), static_cast<int>(y)) : -1; li >= 0) {
            select(nullptr);   // a push line, by its bar or its arrow: selected, and the drag of that end begun
            start_line_drag(x, y, g_mouse);
            if (g_line_drag.active && !g_test) SetCapture(window);
        } else {
            uint8_t* o = pick(x, y);
            select(o);
            if (o) {
                start_drag(g_mouse);
                if (g_drag.active && !g_test) SetCapture(window);
            }
        }
        if (stroke_under_way()) g_held_button = VK_LBUTTON;
        return true;
    }
    case WM_TIMER:
        if (w != HEIGHT_TIMER) return false;
        // the button let go where its message did not come (outside the window, the capture lost):
        // the stroke ends as with the button up
        if (!g_test && GetKeyState(g_stroke.right ? VK_RBUTTON : VK_LBUTTON) >= 0) end_strokes("the button let go out of sight (the repeat timer)");
        else if (g_stroke.active && tool() == Tool::Height && GetTickCount() - g_stroke.time >= HEIGHT_REPEAT && !g_stroke.gap)
            height_step(true);   // held still - not under a panel or out of the window (gap)
        else if (!g_stroke.active) KillTimer(window, HEIGHT_TIMER);
        return true;
    case WM_LBUTTONUP:
        if (g_held_button != VK_RBUTTON) end_strokes("the button let go");
        return true;
    case WM_CAPTURECHANGED:   // the mouse taken by another window (a message box, Alt+Tab)
        if (!g_test && reinterpret_cast<HWND>(l) != window) end_strokes("the mouse taken by another window");
        return false;
    case WM_ENTERMENULOOP:   // the window's menu (Alt, F10): the mouse is its own until it closes
        end_strokes("the menu opened");
        return false;
    case WM_ACTIVATE:
        if (LOWORD(w) == WA_INACTIVE) {
            end_strokes("the game left (Alt+Tab)");
            no_mouse();
            g_middle_held = false;
        }
        // the keys held when the game was left or came back were let go in another window: Alt stayed
        // down for the editor after Alt+Tab, and the next click in Ground height or Paint was the
        // pipette instead of a stroke (the keys still held are read from the keyboard)
        edit_keys_forget();
        return false;
    case WM_RBUTTONDOWN:
        if (g_arrival_pick != ArrivalPick::None) {   // no point for the panel after all
            g_arrival_pick = ArrivalPick::None;
            back_to_panel();
            return true;
        }
        if (g_patrol_train) {   // no patrol point after all
            g_patrol_train = nullptr;
            return true;
        }
        if (tool() == Tool::Track && !g_line.empty()) {
            end_line();   // the right button ends the line first, then the tool
            return true;
        }
        if (tool() == Tool::PushLine && g_push_started) {
            g_push_started = false;   // the begin is dropped first
            return true;
        }
        if ((tool() == Tool::Height || tool() == Tool::Paint || tool() == Tool::Water || bed_painting()) &&
            !mouse_on_bar() && !mouse_on_options()) {
            // the right button stays with these tools (Esc leaves them): Raise lowers, the brushes of
            // the picture put the original back
            if (tool() == Tool::Height && g_brush == Brush::Raise) {
                if (start_height_stroke(true)) {
                    height_step();
                    g_window = window;
                    SetTimer(window, HEIGHT_TIMER, HEIGHT_REPEAT, nullptr);
                    patch::log("edit: stroke: ground height (%s, the right button) begun at %ld,%ld", BRUSH_NAMES[static_cast<int>(g_stroke.brush)],
                               g_mouse.x, g_mouse.y);
                }
                if (!g_test) SetCapture(window);
            } else if (tool() != Tool::Height) {
                start_ground_stroke(tool() == Tool::Water, true);
                ground_step(true);
                if (!g_test) SetCapture(window);
                if (g_gstroke.active) patch::log("edit: stroke: %s (the right button: the original) begun at %ld,%ld", stroke_kind(), g_mouse.x, g_mouse.y);
            }
            if (stroke_under_way()) g_held_button = VK_RBUTTON;
            return true;
        }
        if (tool() == Tool::Region && !mouse_on_bar() && !mouse_on_options()) {   // a region's panel: the right button on it
            uint8_t* w0 = world();
            uint8_t* o = pick(at<float>(w0, W_CAMERA_X) + g_mouse.x, at<float>(w0, W_CAMERA_Y) + g_mouse.y);
            if (o && is_region(o)) {
                select(o);
                open_context(o);
                return true;
            }
        }
        if (tool() == Tool::Select && !mouse_on_bar()) {
            if (arrival_marker_click(g_mouse) || start_mark_click()) {
                g_context = nullptr;
                return true;
            }
            uint8_t* w0 = world();
            const int li = line_at(static_cast<int>(at<float>(w0, W_CAMERA_X) + g_mouse.x), static_cast<int>(at<float>(w0, W_CAMERA_Y) + g_mouse.y));
            if (li >= 0 && li != g_context_line) {   // a push line's panel
                select(nullptr);
                select_line(li);
                g_context = nullptr;
                g_context_line = li;
                return true;
            }
            uint8_t* o = pick(at<float>(w0, W_CAMERA_X) + g_mouse.x, at<float>(w0, W_CAMERA_Y) + g_mouse.y);
            if (o && o != g_context) {   // its context panel (another right click closes it)
                open_context(o);
                return true;
            }
        }
        g_context = nullptr;
        g_context_line = -1;
        choose_entry(0);
        select(nullptr);
        return true;
    case WM_RBUTTONUP:
        if (g_held_button != VK_LBUTTON) end_strokes("the button let go");
        return true;
    case WM_MBUTTONDOWN:   // the middle button pans the map (mouse_pan.cpp); a click of it in the Track tool
        g_middle_down = g_mouse;   // deletes the rail under the cursor
        g_middle_held = true;      // no zoom while it pans (edit_busy)
        return false;
    case WM_MBUTTONUP:
        g_middle_held = false;
        if (tool() == Tool::Track && std::abs(g_mouse.x - g_middle_down.x) + std::abs(g_mouse.y - g_middle_down.y) < 4 &&
            !mouse_on_bar())
            delete_rail_at_cursor();
        return false;
    case WM_MOUSEWHEEL: {
        // the wheel's two meanings (WHEEL_ZOOM_KEYS, WHEEL_TOOL_KEYS above); Shift+wheel is always the tool's
        // (the selected object's height, or the tool's own use with Shift as before)
        const int keys = (g_ctrl || GetKeyState(VK_CONTROL) < 0 || (GET_KEYSTATE_WPARAM(w) & MK_CONTROL)) ? MK_CONTROL : 0;
        if (!shift_down() && keys == WHEEL_ZOOM_KEYS) {   // the zoom (zoom.cpp) over the map; nothing over the interface
            if (!mouse_on_interface()) zoom_editor_wheel(GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA);
            return true;
        }
        if (!shift_down() && keys != WHEEL_TOOL_KEYS) return true;
        if (g_test) patch::log("edit: wheel %d: the tool's (%s held)", GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA, shift_down() ? "Shift" : "Ctrl");
        if (brush_tool())   // the brushes: the wheel sizes the brush, as + and - do
            brush_size(GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1 : -1);
        else if (tool() == Tool::Track)   // the next rail climbs / falls a step, as PgUp / PgDn; nothing turns
            set_ramp(GET_WHEEL_DELTA_WPARAM(w) > 0 ? (std::min)(1, g_ramp + 1) : (std::max)(-1, g_ramp - 1));
        else if (shift_down() && !g_selection.empty() && tool() != Tool::Place && tool() != Tool::Track)
            lift(GET_WHEEL_DELTA_WPARAM(w) > 0 ? LIFT_STEP : -LIFT_STEP, false);   // Shift: the object's height
        else if (tool() != Tool::Place && !g_selection.empty() && is_car(g_selection[0]))
            turn(1);   // a car: the wheel turns its train round either way (E alone turns the one car)
        else
            turn(GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1 : -1);
        return true;
    }
    case WM_SYSKEYDOWN:
    case WM_SYSKEYUP:
        if (w != VK_MENU) return false;   // Alt+F4 and the accelerators as before
        g_alt = m == WM_SYSKEYDOWN;
        return true;   // Alt alone: no system menu (Alt+click is the pipette)
    case WM_KEYDOWN:
    case WM_KEYUP: {
        if (w == VK_MENU) g_alt = m == WM_KEYDOWN;
        if (w == VK_CONTROL) g_ctrl = m == WM_KEYDOWN;
        if (w == VK_SHIFT) g_shift = m == WM_KEYDOWN;
        if (m == WM_KEYUP) return w != VK_CONTROL && w != VK_SHIFT && (w < VK_LEFT || w > VK_DOWN);
        const bool ctrl = g_ctrl || GetKeyState(VK_CONTROL) < 0;
        const bool placing = (tool() == Tool::Place && !nothing_picked()) || (tool() == Tool::Decals && !bed_brush());
        if (shift_down() && w >= VK_LEFT && w <= VK_DOWN) {   // Shift+arrows: a nudge of the selection
            if (g_selection.empty() || tool() == Tool::Track || tool() == Tool::PushLine || g_drag.active) return false;   // the arrows scroll
            nudge(w, (l & (1 << 30)) != 0, ctrl);
        } else if (ctrl && w == '0') zoom_editor_reset();   // the level's own zoom again (zoom.cpp)
        else if (ctrl && w == 'Z') undo(false);
        else if (ctrl && w == 'Y') undo(true);
        else if (ctrl && w == 'C') copy_selection();
        else if (ctrl && w == 'V') paste();
        else if (ctrl && w == 'D') duplicate();
        else if (ctrl && w == 'G') {
            g_grid_on = !g_grid_on;
            MESSAGE("MsgGrid", "placing on a grid of %d px (Ctrl+G): %s", g_grid_size, g_grid_on ? ui_text("WordOn", "on") : ui_text("WordOff", "off"));
        } else if (!ctrl && tool() == Tool::Bridges && bridge_key(w)) {   // its keys: R / E, B, N, PgUp / PgDn / Home
        } else if (!ctrl && w == 'J' && g_check_on) {   // Check the track: the next place (Shift: the one before)
            check_step(shift_down() ? -1 : 1);
        } else if (!ctrl && w == 'N' && tool() != Tool::Track && tool() != Tool::PushLine) {
            g_snap_track = !g_snap_track;
            MESSAGE("MsgSnapTrack", "objects onto a nearby track's line (N): %s", g_snap_track ? ui_text("WordOn", "on") : ui_text("WordOff", "off"));
        } else if (!ctrl && w == 'Q' && tool() != Tool::Track && tool() != Tool::PushLine) {
            g_random_turn = !g_random_turn;
            roll_turn();
            MESSAGE("MsgRandomTurn", "turn of the objects placed (Q): %s", g_random_turn ? ui_text("WordRandom", "at random") : ui_text("WordAsShown", "as shown (R / E)"));
        } else if (!ctrl && w == 'X' && placing) {
            toggle_scatter();
        } else if (!ctrl && tool() == Tool::Track && w == 'G') {
            g_raise_ground = g_raise_ground == Raise::Off ? Raise::Soft : g_raise_ground == Raise::Soft ? Raise::Hard : Raise::Off;
            MESSAGE("MsgRaiseGround", "track: the ground under rising rails %s", raise_name());
        } else if (placing && (w == VK_PRIOR || w == VK_NEXT || w == VK_HOME)) {   // the height of the object to place
            const int step = shift_down() ? LIFT_BIG_STEP : LIFT_STEP;
            g_place_lift = w == VK_HOME ? 0 : (std::max)(MIN_LIFT, (std::min)(MAX_LIFT, g_place_lift + (w == VK_PRIOR ? step : -step)));
            MESSAGE("MsgPlaceLift", "the object to place: %d above the ground (PgUp / PgDn, Home: on the ground)", g_place_lift);
        }
        else if (tool() == Tool::PushLine && (w == VK_DELETE || w == 'T' || w == 'R')) push_change(static_cast<int>(w));
        else if (tool() == Tool::PushLine && w == 'S') push_semaphores();
        else if (w == 'B' && tool() != Tool::Track && g_push_selected >= 0 && g_push_selected < static_cast<int>(mission_push_lines().size()) &&
                 (tool() == Tool::PushLine || g_selection.empty()))   // the selected line's BUILDING'S: YES / NO
            set_line_building(g_push_selected, !mission_push_lines()[g_push_selected].no_building);
        else if (tool() == Tool::Height && w == 'M') {
            g_brush = g_brush == Brush::Raise ? Brush::Flatten : g_brush == Brush::Flatten ? Brush::Smooth
                    : g_brush == Brush::Smooth ? Brush::Ramp : g_brush == Brush::Ramp ? Brush::Rough : Brush::Raise;
            MESSAGE("MsgBrush", "ground: %s", brush_name());
        } else if (brush_tool() && (w == VK_OEM_PLUS || w == VK_ADD || w == VK_OEM_MINUS || w == VK_SUBTRACT)) {
            brush_size(w == VK_OEM_PLUS || w == VK_ADD ? 1 : -1);
        } else if (bed_painting() && (w == VK_OEM_4 || w == VK_OEM_6)) {
            set_bed_kind((g_bed_kind + (w == VK_OEM_6 ? 1 : BED_KINDS - 1)) % BED_KINDS);
            MESSAGE("MsgBedKind", "gravel bed: %s (VID %d, also under new track)", bed_kind_name(g_bed_kind), BEDS[g_bed_kind]);
        } else if (tool() == Tool::Paint && (w == VK_OEM_4 || w == VK_OEM_6)) {
            const std::vector<GroundTexture>& t = ground_textures();   // the row's order, past those not available
            const int n = static_cast<int>(t.size());
            for (int k = 0; k < n; ++k) {
                g_texture = (g_texture + (w == VK_OEM_6 ? 1 : n - 1)) % n;
                if (t[g_texture].available) break;
            }
            MESSAGE("MsgTexture", "texture: %s", ground_texture_name(g_texture));
        } else if (tool() == Tool::Water && w == 'W') {
            g_water_kind = (g_water_kind + 1) % WATER_KIND_COUNT;
            MESSAGE("MsgWaterKind", "water: %s (VID %d)", ui_text(WATER_KINDS[g_water_kind].key, WATER_KINDS[g_water_kind].english),
                    WATER_KINDS[g_water_kind].nvid);
        } else if ((tool() == Tool::Decals || scatter_place()) && (w == VK_OEM_COMMA || w == VK_OEM_PERIOD)) {
            g_spacing = (std::max)(MIN_SPACING, (std::min)(MAX_SPACING, g_spacing + (w == VK_OEM_PERIOD ? SPACING_STEP : -SPACING_STEP)));
            MESSAGE("MsgSpacing", "spacing %d px", g_spacing);
        } else if (tool() == Tool::Track && w == 'V') {
            next_rail_kind();
        } else if (tool() == Tool::Track && (w == VK_PRIOR || w == VK_NEXT)) {
            const int want = w == VK_PRIOR ? 1 : -1;
            set_ramp(g_ramp == want ? 0 : want);
        } else if (tool() != Tool::Track && tool() != Tool::PushLine && !g_selection.empty() &&
                   (w == VK_PRIOR || w == VK_NEXT || w == VK_HOME)) {   // the selected object's height
            const int step = shift_down() ? LIFT_BIG_STEP : LIFT_STEP;
            lift(w == VK_PRIOR ? step : -step, w == VK_HOME);
        } else if (w == 'F' && !ctrl) {   // the rising water's preview
            flood_preview_toggle();
        } else if (w == 'H' && !ctrl) {
            g_show_heights = !g_show_heights;
            MESSAGE("MsgHeights", "ground heights everywhere (H): %s", g_show_heights ? ui_text("WordOn", "on") : ui_text("WordOff", "off"));
        } else if (tool() == Tool::Track && w == 'B') {
            // the bed's switch: on (the kind last chosen, also in place of the supports or a bridge) or off; the rails stay
            set_under(under_rail() == Under::Bed ? Under::Nothing : Under::Bed);
        }
        else if ((w == VK_DELETE || w == 'T') && g_selection.empty() && g_push_selected >= 0) {   // a push line selected
            push_change(static_cast<int>(w));
            if (w == VK_DELETE) g_context_line = -1;
        } else if (w == VK_DELETE && !g_selection.empty() && is_car(g_selection[0]))   // the car; with Shift its train
            delete_objects(shift_down() ? g_selection : std::vector<uint8_t*>{g_selection[0]});
        else if (w == VK_DELETE)
            delete_objects(shift_down() && !g_selection.empty() && class_of(g_selection[0]) == B_RAIL
                               ? section_of(g_selection[0]) : g_selection);
        else if (w == 'U' && !g_selection.empty() && is_car(g_selection[0])) uncouple(g_selection[0], shift_down());   // Shift: behind it
        else if (w == 'C' && !g_selection.empty() && is_car(g_selection[0])) couple(g_selection[0]);
        else if (w == 'L' && tool() != Tool::PushLine && tool() != Tool::Track) post_line(shift_down());
        else if (w == 'R') turn(1);
        else if (w == 'E') turn(-1);
        else if (w == 'A') next_army();
        else if (w == 'T') toggle_semaphore();
        else if (w == VK_ESCAPE) {
            if (g_arrival_pick != ArrivalPick::None) {
                g_arrival_pick = ArrivalPick::None;
                back_to_panel();
            } else if (g_patrol_train) {
                g_patrol_train = nullptr;
            } else if (tool() == Tool::Track && !g_line.empty()) {
                end_line();
            } else if (tool() == Tool::PushLine && g_push_started) {
                g_push_started = false;
            } else if (g_check_on) {
                check_end();
            } else {
                choose_entry(0);
                select(nullptr);
            }
        } else if (w == VK_OEM_4 || w == VK_OEM_6) {   // the next / previous object of the strip above the bar
            const Strip s = strip();
            const int n = static_cast<int>(s.nvids.size());
            // past the beds: a bed picked is the Track tool's PAINT BED (bed_picked), a click on its icon, not a step
            if (is_palette(entry()) && n) {   // the palette's group
                int k = strip_index(s);
                for (int tries = 0; tries < n; ++tries) {
                    k = k < 0 ? 0 : (k + (w == VK_OEM_6 ? 1 : n - 1)) % n;
                    if (bed_kind_of(s.nvids[k]) < 0) break;
                }
                if (bed_kind_of(s.nvids[k]) < 0) strip_pick(s, k);
            } else if (!g_decals.empty()) {   // the decals
                const int m = static_cast<int>(g_decals.size());
                int k = g_decal;
                for (int tries = 0; tries < m; ++tries) {
                    k = (k + (w == VK_OEM_6 ? 1 : m - 1)) % m;
                    if (bed_kind_of(g_decals[k]) < 0) break;
                }
                if (bed_kind_of(g_decals[k]) < 0) choose_decal(k);
            }
        } else if (w >= '0' && w <= '9') {
            choose_entry((static_cast<int>(w - '0') + 9) % 10);
        } else {
            return false;   // the arrows scroll, the rest is the game's
        }
        return true;
    }
    case WM_CHAR:   // the debug keys of the game are characters (DebugMode): ours are not for it
        return std::strchr("rReEaAtTlLuUcChHfF[]0123456789\x1b\x1a\x19", static_cast<int>(w)) != nullptr ||
               (tool() == Tool::PushLine && (w == 's' || w == 'S')) ||
               ((tool() == Tool::Height || tool() == Tool::Decals) && std::strchr("+-=mM", static_cast<int>(w))) ||
               ((tool() == Tool::Decals || scatter_place()) && std::strchr("+-=,.<>", static_cast<int>(w))) ||
               (tool() != Tool::Track && tool() != Tool::PushLine && std::strchr("nNqQ", static_cast<int>(w))) ||
               (tool() == Tool::Track && (w == 'g' || w == 'G')) ||
               ((tool() == Tool::Place || tool() == Tool::Decals) && (w == 'x' || w == 'X')) ||
               ((tool() == Tool::Paint || tool() == Tool::Water || bed_painting()) && std::strchr("+-=", static_cast<int>(w))) ||
               (tool() == Tool::Water && (w == 'w' || w == 'W')) ||
               (tool() == Tool::Track && std::strchr("bBvV", static_cast<int>(w))) ||
               (tool() == Tool::Bridges && std::strchr("bBnN", static_cast<int>(w)));
    }
    return false;
}

// editor_panel.cpp's undo socket: drawn off while the history has nothing to undo.
bool edit_can_undo() { return !g_undo.empty(); }

void edit_command(int id) {
    if (id == ID_UNDO) undo(false);
    else if (id == ID_REDO) undo(true);
    else if (id == ID_DELETE && g_selection.empty() && g_push_selected >= 0) push_change(VK_DELETE);
    else if (id == ID_DELETE) delete_objects(g_selection);
    else if (id == ID_ROTATE_RIGHT) turn(1);
    else if (id == ID_ROTATE_LEFT) turn(-1);
    else if (id == ID_ARMY) next_army();
    else if (id == ID_SEMAPHORE) toggle_semaphore();
    else if (id == ID_CHECK_TRACK) check_track_start();
}

// A level goes away (or comes): its objects with it, and everything the editor kept of it - the
// history, the selection, a stroke or a line under way (and the stroke's repeat timer), the panels,
// the picks, the status line's texts and message, the hit boxes of the last frame, the heights'
// view; the tool goes back to Select. Only the brushes' settings and the palette (objects.res) stay.
void edit_reset() {
    if (g_window) KillTimer(g_window, HEIGHT_TIMER);
    g_stroke = Stroke();
    g_entry = 0;
    g_place_direction = 0;
    g_post_flip = false;
    g_push_begin = {};
    g_line_level_known = false;
    g_line_nvid = VID_RAIL;
    g_check_on = false;
    g_check_status.clear();
    g_snap_memo.valid = false;
    g_order_task = TASK_PATROL;
    g_show_heights = false;
    g_flood_preview = false;
    g_region_start = {-1, -1};
    g_message.clear();
    g_message_time = 0;
    for (std::string* s : {&g_place_status, &g_track_status, &g_push_status, &g_line_status, &g_enemy_status,
                           &g_ground_status, &g_arrival_status})
        s->clear();
    g_line_hover = 0;
    g_option_hits.clear();
    g_option_rows.clear();
    g_context_hits.clear();
    panel_reset();
    arrivals_reset();
    factory_reset();
    g_undo.clear();
    g_redo.clear();
    g_part_host.clear();   // the level's objects are new
    g_history_full = false;
    g_selection.clear();
    g_drag = Drag();
    g_dirty = false;
    g_line.clear();
    g_line_cells.clear();
    g_line_original.clear();
    g_push_started = false;
    g_push_selected = -1;
    g_patrols.clear();
    g_patrol_train = nullptr;
    g_context = nullptr;
    g_arrival_pick = ArrivalPick::None;
    g_pick_queue = -1;
    g_pick_mission = false;
    g_pick_factory = nullptr;
    ground_reset();
    g_grid_original.clear();
    g_gstroke = GroundStroke();
    g_region_drag = false;
    g_entry_drag = EntryDrag();
    g_mine_labels.clear();
}

// editor_mission.cpp, writing main()'s block: every train's patrol with its first car as it stands.
std::vector<TrainPatrol> edit_train_patrols() {
    std::vector<TrainPatrol> out;
    std::set<uint8_t*> done;
    const std::vector<LineWay> ways = line_ways();
    for (const auto& p : g_patrols) {
        if (removed(p.first)) continue;
        uint8_t* first = train_of(p.first).front();
        if (!done.insert(first).second) continue;
        TrainPatrol t{nvid_of(first), static_cast<int>(std::lround(at<float>(first, O_X))),
                      static_cast<int>(std::lround(at<float>(first, O_Y))), p.second.x, p.second.y};
        t.task = p.second.task;
        t.to_z = p.second.z;
        t.army = army_of(first);
        // the rail point it stands on (screen), the other end of the enemy's patrol
        uint8_t* dot = nearest_dot(t.x, static_cast<int>(std::lround(at<float>(first, O_Y) - at<float>(first, O_Z))));
        t.from_x = dot ? at<int>(dot, DOT_X) : t.x;
        t.from_y = dot ? screen_y(dot) : static_cast<int>(std::lround(at<float>(first, O_Y) - at<float>(first, O_Z)));
        t.from_z_dot = dot ? at<int>(dot, DOT_Z) : 76;
        t.rebuild = p.second.rebuild;
        t.rebuild_wait = p.second.rebuild_wait;
        t.target = p.second.target;
        t.wait = p.second.wait;
        t.radius = p.second.radius;
        t.chase = p.second.chase;
        if (t.rebuild && t.army != 1)
            if (uint8_t* f = rebuild_factory(first)) {
                t.fx = static_cast<int>(std::lround(at<float>(f, O_X)));
                t.fy = static_cast<int>(std::lround(at<float>(f, O_Y)));
            }
        // standing on a line that pushes: the line takes it to its end at the start, the order starts there
        for (uint8_t* k : train_of(first))
            if (uint8_t* end = pushed_to_end(k, ways)) {
                t.from_line = true;
                t.from_x = at<int>(end, DOT_X);
                t.from_y = screen_y(end);
                t.from_z = at<int>(end, DOT_Z);
                break;
            }
        for (uint8_t* k : train_of(first)) t.cars.push_back(nvid_of(k));
        out.push_back(t);
    }
    return out;
}

// Test mode (editor.cpp's WM_COPYDATA "D"): the rail points of g_railMap near a map point, with
// their links, into LocoFix.log - to see that a deleted rail's points leave the network.
void edit_log_rail_points(float x, float y) {
    const int count = at<int>(reinterpret_cast<void*>(G_RAIL_MAP), RAIL_MAP_COUNT);
    uint8_t** dots = at<uint8_t**>(reinterpret_cast<void*>(G_RAIL_MAP), RAIL_MAP_ITEMS);
    std::string text;
    int near_dots = 0;
    for (int i = 0; i < count && dots; ++i) {
        uint8_t* d = dots[i];
        const int dx = at<int>(d, DOT_X), dy = at<int>(d, DOT_Y);
        if (std::fabs(dx - x) > 60 || std::fabs(dy - y) > 60) continue;
        ++near_dots;
        char item[96];
        std::snprintf(item, sizeof item, " (%d,%d,%d refs %d links %d:", dx, dy, at<int>(d, DOT_Z), at<int>(d, 0),
                      at<int>(d, DOT_LINK_COUNT));
        text += item;
        if (at<int>(d, DOT_SEMAPHORE)) {   // SetSemaphore's value (4 + army: closed for that army, an armed mine's)
            std::snprintf(item, sizeof item, " sem %d", at<int>(d, DOT_SEMAPHORE));
            text += item;
        }
        for (int k = 0; k < at<int>(d, DOT_LINK_COUNT) && k < 6; ++k) {
            uint8_t* o = at<uint8_t*>(d, DOT_LINKS + k * DOT_LINK_SIZE);
            std::snprintf(item, sizeof item, " %d,%d", at<int>(o, DOT_X), at<int>(o, DOT_Y));
            text += item;
        }
        text += ")";
    }
    patch::log("edit test: %d rail points of %d near %.0f,%.0f:%s", near_dots, count, x, y, text.c_str());
    // and the trains with a car near it: each car's VID, place, direction, "stands backwards" bit and points
    std::vector<uint8_t*> firsts;
    for (uint8_t* c : all_cars())
        if ((x == 0 && y == 0) || (std::fabs(at<float>(c, O_X) - x) <= 120 && std::fabs(at<float>(c, O_Y) - y) <= 120)) {   // 0,0: all
            uint8_t* f = train_of(c).front();
            if (std::find(firsts.begin(), firsts.end(), f) == firsts.end()) firsts.push_back(f);
        }
    for (uint8_t* f : firsts) {
        std::string cars;
        for (uint8_t* k : train_of(f)) {
            uint8_t* g = at<uint8_t*>(k, O_LINK);
            cars += ui_printf(" [%d at %.0f,%.0f dir %d back %u%s: %s]", nvid_of(k), at<float>(k, O_X), at<float>(k, O_Y),
                              at<int>(k, O_DIRECTION), at<uint32_t>(k, E_FLAGS) & 1,
                              g && !removed(g) ? ui_printf(" gun %d", at<int>(g, O_DIRECTION)).c_str() : "", car_dots_text(k).c_str());
        }
        patch::log("edit test: train of %u near %.0f,%.0f:%s", static_cast<unsigned>(train_of(f).size()), x, y, cars.c_str());
    }
}

// Test mode (editor.cpp's WM_COPYDATA "Y"): the ground and the rails within `r` px of a map point into
// LocoFix.log - the GRID's cells there, whether the picture's height (its D16 texel at the screen point
// where a cell's middle shows) agrees with the cell, and each rail's line level against the picture's
// height along its sleepers (the picture standing higher than the rail's own depth hides it). The
// picture is read for it when no ground tool has read it yet: before, a map loaded and checked at once
// said "the picture not read" and compared nothing (0 of 0 samples), so the depth over rails went
// unchecked there.
void edit_log_heights(float x, float y, float r) {
    if (!grid()) return;
    if (!ground_ready()) ground_paintable(true);
    const int cx0 = (std::max)(0, static_cast<int>((x - r) / 8)), cx1 = (std::min)(grid_width() - 1, static_cast<int>((x + r) / 8));
    const int cy0 = (std::max)(0, static_cast<int>((y - r) / 8)), cy1 = (std::min)(grid_height() - 1, static_cast<int>((y + r) / 8));
    patch::log("edit test: heights near %.0f,%.0f r %.0f: cells %d..%d x %d..%d (the picture %s)", x, y, r, cx0, cx1, cy0, cy1,
               ground_ready() ? "read" : "not read");
    int off = 0, worst = 0, wx = 0, wy = 0;
    for (int cy = cy0; cy <= cy1; ++cy) {
        std::string row, pic;
        for (int cx = cx0; cx <= cx1; ++cx) {
            const int g = ground_cell(cx, cy);
            row += ui_printf(" %d", g);
            const int h = ground_height_at(cx * 8 + 4.0f, cy * 8 + 4.0f - g);
            if (h < 0) continue;
            const int d = static_cast<int>(std::lround((h - picture_height(g)) / 8.0));
            pic += ui_printf(" %d", d);
            if (d != 0) ++off;
            if (std::abs(d) > std::abs(worst)) worst = d, wx = cx, wy = cy;
        }
        patch::log("edit test: grid row %d:%s", cy, row.c_str());
        if (ground_ready()) patch::log("edit test: picture - grid row %d:%s", cy, pic.c_str());
    }
    patch::log("edit test: %d cells whose picture is not at their level, the worst %+d at cell %d,%d", off, worst, wx, wy);
    int pixels = 0, sx = 0, sy = 0;
    float most = 0;
    const int wrong = ground_depth_check(grid(), grid_width(), grid_height(), cx0, cy0, cx1, cy1, pixels, most, sx, sy);
    if (wrong >= 0)
        patch::log("edit test: the picture's depth where these cells show: %d of %d pixels more than 1.5 levels off the GRID's "
                   "ground seen there, the worst %+.1f at screen %d,%d", wrong, pixels, most, sx, sy);
    for (const RailObject& o : map_rails()) {
        const float ox = at<float>(o.object, O_X), oy = at<float>(o.object, O_Y), oz = at<float>(o.object, O_Z);
        if (std::fabs(ox - x) > r || std::fabs(oy - y) > r) continue;
        const int level = o.rail.z0 - 6;   // the line's level: its points stand at level + 6
        const rail::Point a = rail::end_of(o.rail, 0), b = rail::end_of(o.rail, 1);
        float lo = 1e9f, hi = -1e9f;
        int above = 0, samples = 0;
        for (int k = 0; k <= 16; ++k) {   // along the rail, the rows of its sleepers (7 px above its place) and round them
            const float t = k / 16.0f, px = static_cast<float>(a.x + (b.x - a.x) * t), py = static_cast<float>(a.y + (b.y - a.y) * t);
            const float pz = o.rail.z0 + (o.rail.z1 - o.rail.z0) * t - 6;
            for (int dy = -10; dy <= -4; dy += 3) {
                const int h = ground_height_at(px, py - pz + dy);
                if (h < 0) continue;
                const float l = (h - 1026) / 8.0f - (pz - level) - level;
                lo = (std::min)(lo, l);
                hi = (std::max)(hi, l);
                ++samples;
                if (l > 0.5f) ++above;
            }
        }
        const int cx = static_cast<int>(ox / 8), cy = static_cast<int>(oy / 8);
        patch::log("edit test: rail %.1f,%.1f z %.0f shape %d points %d/%d level %d cell %d,%d grid %d; the picture under its sleepers "
                   "%+.1f..%+.1f levels from the line's, %d of %d samples above it",
                   ox, oy, oz, o.rail.shape, o.rail.z0, o.rail.z1, level, cx, cy,
                   cx >= 0 && cy >= 0 && cx < grid_width() && cy < grid_height() ? ground_cell(cx, cy) : -1, samples ? lo : 0,
                   samples ? hi : 0, above, samples);
    }
}

bool edit_dirty() { return g_dirty; }
int edit_interface_scale() { return g_ui; }

// zoom.cpp, after a zoom step: the mouse's logical point at the new view (the tools' previews where the cursor is
// before it moves), and whether a drag or a stroke is under way (no zoom then: they go on in the view's pixels).
void edit_zoom_changed() {
    if (g_win_mouse.x < 0) return;
    POINT p = g_win_mouse;
    window_to_logical(p);
    g_mouse = p;
}
bool edit_busy() {   // also the middle button's pan: it holds its own map point
    return stroke_under_way() || (g_middle_held && (g_test || GetKeyState(VK_MBUTTON) < 0));
}

// lost_surfaces.cpp's guard: an Unlock of the back buffer while the editor's overlay draws into memory of ours in
// its place (fix 61) - what was drawn put on the picture where the engine's unlock would have put it. True: it was
// ours (nothing is locked to unlock). A Lock of it then (nothing should: its pointer is set) puts it on first too.
bool edit_soft_unlock(void* surface) {
    uint8_t* g = static_cast<uint8_t*>(graphics());
    if (!soft::g_current || !g || surface != at<void*>(g, soft::BACK_BUFFER)) return false;
    soft::flush();
    return true;
}

// zoom_view.cpp's second pass under a zoom: the interface over the stretched map, at the window's size (the
// screen and the view are the window's now).
void edit_interface_pass() {
    if (!world() || !graphics()) return;
    const soft::Window soft_window;   // the software pictures without a lock (fix 61)
    draw_interface();
    UiDrawing ui;
    panel_draw_saved();
}   // the editor's interface size now (the test mode's panel clicks)

// editor_panel.cpp's drawing: pictures and texts in front of the scene as the bar's, the view and the bar.
void edit_draw_picture(int nvid, int frame, float x, float y, int step);   // below, with the panels' queue
// editor_panel.cpp's Menu panel: the hints under the cursor on or off (kept in the registry).
bool edit_hints_on() { return hints_on(); }
void edit_set_hints(bool on) { set_hints(on); }
// The panels' texts (editor_panel.cpp, the rows of editor_rows.cpp): written by the software, each locking
// the back and the depth buffer - with dgVoodoo a lock after Direct3D drawing reads the picture back, a
// sync with the GPU each time. The Menu panel's fifteen lines took 10 ms a frame at 1024 x 768 (issue #9:
// "FPS drops from 70 to 22 upon opening ESC menu"); while a panel is drawn its texts are queued and
// written after its pictures under one lock (`edit_texts_begin` / `edit_texts_flush` / `edit_texts_end`).
// The pictures are under the texts anyway; what must come over texts (the click-and-hold strip of
// the Arrivals and factory panels) flushes the queue first.
// The panels' software pictures go into the same queue, in the order they were called (a picture under
// a text before it): the Menu panel at 1920 x 1080 still took 16 locks a frame - the device (466), the
// picture (484) and the start button (477) are software sprites (layers 2-4), each locking for itself
// after the lamps' and the panel's Direct3D drawing, a sync each. A panel flushes once its background
// pictures are queued (draw_frame), so what Direct3D draws over them - the lamps, the icons - still comes
// after them, and once at its end.
struct QueuedText {
    int font;   // or the picture's VID (frame >= 0)
    float x, y;
    std::string text;
    int step;
    int frame = -1;
};
std::vector<QueuedText> g_text_queue;
bool g_text_queued = false;

void edit_texts_begin() { g_text_queued = true; }
void edit_texts_flush() {
    if (g_text_queue.empty()) return;
    SoftwareLock locked;   // one lock for all of them
    for (const QueuedText& t : g_text_queue)
        if (t.frame >= 0) draw_screen(t.font, t.frame, t.x, t.y, t.step);
        else draw_text(t.font, t.x, t.y, t.text.c_str(), false, t.step);
    g_text_queue.clear();
}
void edit_texts_end() {
    edit_texts_flush();
    g_text_queued = false;
}
void edit_draw_picture(int nvid, int frame, float x, float y, int step) {
    if (g_text_queued && software_vid(nvid)) {
        static bool told = false;
        if (!told) {
            told = true;
            patch::log("panel: software pictures queued with the texts (466 %d, 484 %d, 486 %d, 477 %d, 472 %d, 475 %d)", software_vid(466),
                       software_vid(484), software_vid(486), software_vid(477), software_vid(472), software_vid(475));
        }
        g_text_queue.push_back({nvid, x, y, std::string(), step, (std::max)(0, frame)});
        return;
    }
    draw_screen(nvid, frame, x, y, step);
}
float edit_draw_text(int font, float x, float y, const char* text, int step) {
    if (!g_text_queued) return draw_text(font, x, y, text, false, step);
    uint8_t* v = vid_by_number(font);
    if (!v) return x;
    g_text_queue.push_back({font, x, y, text, step, -1});
    return x + at<float>(v, V_SIZE_X) * static_cast<float>(std::strlen(text));   // where draw_text would end
}
bool edit_font_size(int font, float& w, float& h) {
    uint8_t* v = vid_by_number(font);
    w = v ? at<float>(v, V_SIZE_X) : 8;
    h = v ? at<float>(v, V_SIZE_Y) : 13;
    return v != nullptr;
}
// The state bar's icon of a unit or a car (a frame of VID 455), as the build takes it for the palette's icons:
// the iconFrame of its turret's weapon (the linked VID's, when it has a weapon), else of its own; -1 for a type
// of another class or without a weapon (editor_panel.cpp: a mod's types, which have no icon in VID 944).
int edit_unit_icon(int nvid) {
    constexpr size_t V_WEAPON_INDEX = 0x40, V_WEAPON = 0x404, W_ICON_FRAME = 0x38;
    uint8_t* v = vid_by_number(nvid);
    if (!v || (at<int>(v, V_CLASS) != B_UNIT && at<int>(v, V_CLASS) != B_ENGINE)) return -1;
    uint8_t* link = at<uint8_t*>(v, V_LINK);
    for (uint8_t* t : {link, v})
        if (t && at<int>(t, V_WEAPON_INDEX) != 0 && at<uint8_t*>(t, V_WEAPON)) return at<int>(at<uint8_t*>(t, V_WEAPON), W_ICON_FRAME);
    return -1;
}
void edit_view_box(float& l, float& t, float& r, float& b) {   // the interface's screen
    const Box v = ui_view();
    l = v.l, t = v.t, r = v.r, b = v.b;
}
void edit_bar_box(float& l, float& t, float& r, float& b) {
    const Box v = bar();
    l = v.l, t = v.t, r = v.r, b = v.b;
}
void edit_saved() { g_dirty = false; }

// Before Level_Save: a car that stands backwards in its train (engineFlags bit 0 - E turned it, or a
// train coupled facing the other way) gets the direction exactly opposite its front end's link. The map
// keeps no bit: the load sets it again only for a car whose direction is exactly that (Engine
// ACT_RESTORE and Engine_AttachToTrain: the smaller of the two differences over 127), and the direction
// Engine_UpdatePosition gives a car is a step or two off its link's (a car at 193 on a link of 192) - so
// a turned car came back from a save looking the other way. The look does not change (a step of 256).
void edit_end_strokes(const char* why) { end_strokes(why); }

void edit_before_save() {
    end_strokes("the map saved");   // the saved map has no half of a stroke
    rats_before_save();
    unsigned kept = 0;
    for (uint8_t* c : all_cars()) {
        if (!(at<uint32_t>(c, E_FLAGS) & 1)) continue;
        uint8_t* d = at<uint8_t*>(c, E_FRONT_DOT);
        const int k = at<int>(c, E_FRONT_DOT + POS_LINK);
        if (!link_dot(d, k)) continue;
        const int direction = (at<uint8_t>(link_at(d, k), LINK_DIRECTION) + 128) & 255;
        if (at<int>(c, O_DIRECTION) != direction) set_direction(c, direction);
        ++kept;
    }
    if (kept) patch::log("edit: %u cars standing backwards in their trains - each one's direction set opposite its front link for the save", kept);
}

// editor.cpp's Run the level: the chosen object, found again by its VID and place once the level is
// loaded again (held); the tool stays as it is.
std::vector<std::pair<int, std::pair<float, float>>> g_remembered;
int g_remembered_entry = -1;   // the bar's entry (the tool) before the run
void edit_remember_selection() {
    g_remembered.clear();
    g_remembered_entry = g_entry;
    if (!g_selection.empty())
        g_remembered.push_back({nvid_of(g_selection.front()), {at<float>(g_selection.front(), O_X), at<float>(g_selection.front(), O_Y)}});
}
// ... and the undo history over the load: before the run every object of the level (in the order the
// world lists them, which the save keeps) and the rail points the history's cars stand on (by their
// place and the place of the link's other point); after the load held again, the new objects are
// matched by that order, VID and place, a deleted one the history can bring back is made again and
// hidden, and the history's pointers - its objects, the cars' couplings and rail positions, the
// factories of the later units - point at the new ones.
struct KeptObject {
    uint8_t* old;
    int nvid;
    float x, y, z;
    int direction, army;
    bool removed;
};
struct DotKey {
    int x, y, z, ox, oy, oz;   // the point, and the link's other point (-1000000: none)
    bool operator<(const DotKey& k) const {
        return std::tie(x, y, z, ox, oy, oz) < std::tie(k.x, k.y, k.z, k.ox, k.oy, k.oz);
    }
};
std::vector<KeptObject> g_kept;
std::map<std::pair<uint8_t*, int>, DotKey> g_kept_dots;   // (dot, link) -> places
std::vector<Operation> g_kept_undo, g_kept_redo;
bool g_kept_valid = false;
std::map<rail::Cell, short> g_kept_grid_original;   // the Water tool's cells as the level had them

uint8_t* pos_dot(const int* pos) { return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(pos[0]))); }

DotKey dot_key(uint8_t* dot, int link) {
    DotKey k{at<int>(dot, DOT_X), at<int>(dot, DOT_Y), at<int>(dot, DOT_Z), -1000000, -1000000, -1000000};
    if (link >= 0 && link < at<int>(dot, DOT_LINK_COUNT))
        if (uint8_t* other = at<uint8_t*>(dot + DOT_LINKS + link * DOT_LINK_SIZE, LINK_DOT))
            k.ox = at<int>(other, DOT_X), k.oy = at<int>(other, DOT_Y), k.oz = at<int>(other, DOT_Z);
    return k;
}

void keep_position(const int* pos, const std::set<uint8_t*>& dots) {
    uint8_t* dot = pos_dot(pos);
    if (dot && dots.count(dot) && !g_kept_dots.count({dot, pos[3]})) g_kept_dots[{dot, pos[3]}] = dot_key(dot, pos[3]);
}

// editor.cpp's Save out of memory: how many steps the history holds, and all of them dropped when the
// player says so (a stroke's step keeps its rectangle before and after, 10 bytes a pixel).
unsigned edit_history_steps() { return static_cast<unsigned>(g_undo.size() + g_redo.size()); }
void edit_drop_history() {
    const unsigned steps = edit_history_steps();
    std::vector<Operation>().swap(g_undo);
    std::vector<Operation>().swap(g_redo);
    patch::log("edit: the history dropped (%u steps) to free memory", steps);
}

void edit_keep_history() {
    g_kept.clear();
    g_kept_dots.clear();
    for_each_object([](uint8_t* o) {
        g_kept.push_back({o, nvid_of(o), at<float>(o, O_X), at<float>(o, O_Y), at<float>(o, O_Z), at<int>(o, O_DIRECTION), army_of(o),
                          removed(o)});
    });
    // an object taken away is out of the layer lists (ACT_UNDO_REMOVE), so the walk above never meets
    // it: the ones the history can bring back are kept from the history's own changes (they stay
    // allocated while a step refers to them), to be made again, hidden, after the load. Without them an
    // undo after the run lost every change of such an object - one water painted over another came back
    // as a hole, a deleted object did not come back
    std::set<uint8_t*> listed;
    for (const KeptObject& o : g_kept) listed.insert(o.old);
    for (auto* ops : {&g_undo, &g_redo})
        for (const Operation& op : *ops)
            for (const Change& c : op.changes)
                if (c.object && listed.insert(c.object).second)
                    g_kept.push_back({c.object, nvid_of(c.object), at<float>(c.object, O_X), at<float>(c.object, O_Y),
                                      at<float>(c.object, O_Z), at<int>(c.object, O_DIRECTION), army_of(c.object), true});
    const std::vector<uint8_t*> all = rail_dots();
    const std::set<uint8_t*> dots(all.begin(), all.end());
    for (auto* ops : {&g_undo, &g_redo})
        for (const Operation& op : *ops)
            for (const Change& c : op.changes)
                for (const State* st : {&c.before, &c.after})
                    if (st->car) {
                        keep_position(st->front, dots);
                        keep_position(st->rear, dots);
                    }
    g_kept_undo = g_undo;
    g_kept_redo = g_redo;
    g_kept_grid_original = g_grid_original;
    ground_keep();   // the picture's original: the copy's picture is all the load reads again
    g_kept_valid = true;
    patch::log("edit: run - %u objects and %u steps of the history kept", static_cast<unsigned>(g_kept.size()),
               static_cast<unsigned>(g_undo.size() + g_redo.size()));
}

void edit_drop_kept() {
    g_kept.clear();
    g_kept_dots.clear();
    std::vector<Operation>().swap(g_kept_undo);
    std::vector<Operation>().swap(g_kept_redo);
    g_kept_grid_original.clear();
    g_kept_valid = false;
}

void edit_restore_history() {
    if (!g_kept_valid) return;
    g_kept_valid = false;
    // the objects of the load, in the world's order: the old live ones matched in order, else by VID and place
    std::vector<uint8_t*> now;
    for_each_object([&](uint8_t* o) {
        if (!removed(o)) now.push_back(o);
    });
    std::map<uint8_t*, uint8_t*> to;
    std::set<uint8_t*> taken;
    size_t k = 0;
    std::vector<const KeptObject*> unmatched;
    for (const KeptObject& o : g_kept) {
        if (o.removed) continue;
        if (k < now.size() && nvid_of(now[k]) == o.nvid && std::fabs(at<float>(now[k], O_X) - o.x) < 1 &&
            std::fabs(at<float>(now[k], O_Y) - o.y) < 1) {
            to[o.old] = now[k];
            taken.insert(now[k++]);
        } else {
            unmatched.push_back(&o);
        }
    }
    for (const KeptObject* o : unmatched) {
        uint8_t* best = nullptr;
        float best_d = 3;
        for (uint8_t* n : now) {
            if (taken.count(n) || nvid_of(n) != o->nvid) continue;
            const float d = std::hypot(at<float>(n, O_X) - o->x, at<float>(n, O_Y) - o->y);
            if (d < best_d) best_d = d, best = n;
        }
        if (best) {
            to[o->old] = best;
            taken.insert(best);
        }
    }
    // the deleted ones the history refers to: made again, hidden
    std::set<uint8_t*> referred;
    for (auto* ops : {&g_kept_undo, &g_kept_redo})
        for (const Operation& op : *ops)
            for (const Change& c : op.changes) referred.insert(c.object);
    int made = 0;
    for (const KeptObject& o : g_kept) {
        if (!o.removed || !referred.count(o.old) || to.count(o.old)) continue;
        if (uint8_t* n = create(o.nvid, o.x, o.y, o.z, o.direction, o.army)) {
            to[o.old] = n;
            if (class_of(n) == B_RAIL) rail_take_out(n);
            act(n, ACT_UNDO_REMOVE);
            ++made;
        }
    }
    // the rail points of the load by their places
    std::map<DotKey, std::pair<uint8_t*, int>> dots;
    for (uint8_t* d : rail_dots())
        for (int l = -1; l < at<int>(d, DOT_LINK_COUNT); ++l) dots[dot_key(d, l)] = {d, l};
    auto object = [&](uint8_t* o) -> uint8_t* {
        auto it = o ? to.find(o) : to.end();
        return it == to.end() ? nullptr : it->second;
    };
    auto position = [&](int* pos) {
        auto it = g_kept_dots.find({pos_dot(pos), pos[3]});
        auto d = it == g_kept_dots.end() ? dots.end() : dots.find(it->second);
        if (d == dots.end()) {   // a point that is gone: no position (the car is put back by its place)
            pos[0] = 0;
            return;
        }
        pos[0] = static_cast<int>(reinterpret_cast<uintptr_t>(d->second.first));
        pos[3] = d->second.second;
    };
    auto factories = [&](FactoryState& f) {
        for (UnitUnlock& u : f.unlocks) u.factory = object(static_cast<uint8_t*>(u.factory));
    };
    int lost = 0;
    for (auto* ops : {&g_kept_undo, &g_kept_redo}) {
        for (Operation& op : *ops) {
            std::vector<Change> changes;
            for (Change& c : op.changes) {
                uint8_t* n = object(c.object);
                if (!n) {
                    ++lost;
                    continue;
                }
                c.object = n;
                for (State* st : {&c.before, &c.after})
                    if (st->car) {
                        st->prev = object(st->prev);
                        st->next = object(st->next);
                        position(st->front);
                        position(st->rear);
                    }
                changes.push_back(c);
            }
            op.changes = changes;
            if (op.factories) {
                factories(op.factories_before);
                factories(op.factories_after);
            }
        }
    }
    g_undo = std::move(g_kept_undo);
    g_redo = std::move(g_kept_redo);
    g_grid_original = std::move(g_kept_grid_original);
    g_kept_grid_original.clear();
    // the picture read again now (from the copy, which has every stroke), with the original of before
    // the run: an undo or redo of a stroke straight away has a picture to put its patch into, and the
    // right button or Shift restores the map's original and not the copy's picture
    if (ground_kept() && ground_paintable(true)) ground_take_kept();
    g_kept.clear();
    g_kept_dots.clear();
    patch::log("edit: back from the run - %u steps of the history, %d objects made again, %d changes lost",
               static_cast<unsigned>(g_undo.size() + g_redo.size()), made, lost);
}

void edit_restore_selection() {
    for (const auto& r : g_remembered) {
        uint8_t* best = nullptr;
        float best_d = 4;
        for_each_object([&](uint8_t* o) {
            if (removed(o) || nvid_of(o) != r.first) return;
            const float d = std::hypot(at<float>(o, O_X) - r.second.first, at<float>(o, O_Y) - r.second.second);
            if (d < best_d) {
                best_d = d;
                best = o;
            }
        });
        if (best) select(best);
    }
    g_remembered.clear();
    // the tool as it was (edit_reset put Select back for the load): a tool, not a panel's entry, chosen as a
    // click chooses it - its setup with it (the Place and Decals tools drop the selection found above) -, the
    // palette's two entries without opening the palette (what they place is kept)
    if (g_remembered_entry > 0 && g_remembered_entry < ENTRY_COUNT && ENTRIES[g_remembered_entry].icon >= 0 &&
        ENTRIES[g_remembered_entry].tool != Tool::Arrivals && ENTRIES[g_remembered_entry].tool != Tool::Settings) {
        if (is_palette(ENTRIES[g_remembered_entry])) take_palette_entry(ENTRIES[g_remembered_entry].nvid == VEHICLES_NVID ? 1 : 0);
        else choose_entry(g_remembered_entry);
        patch::log("edit: tool: %s (as before the run)", ENTRIES[g_entry].label);
    }
    g_remembered_entry = -1;
}

// editor_mission.cpp: a message of the status line (a save that could not write everything).
void edit_message_text(const char* key, const char* english) { message_by([&] { return ui_text(key, english); }); }
// editor.cpp: the map was saved as `map`.
void edit_message_saved(const std::string& map) { MESSAGE("MsgSaved", "saved as %s", map.c_str()); }
void edit_message_line(const std::string& text) { message_by([&] { return text; }); }
// A message made twice, in the pack's language for the status line and in English for LocoFix.log.
void edit_message_built(const std::function<std::string()>& build) { message_by(build); }
// editor.cpp: a message with a size in it (a map loaded that is big, or too big to paint).
void edit_message_size(const char* key, const char* english, int w, int h) { MESSAGE(key, english, w, h); }

void install_editor_edit() {
    char value[8] = {};
    g_test = GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1';
    // sub esp,0x10 / push ebx / push ebp / push esi / mov esi,ecx
    const uint8_t draw_scene[] = {0x83, 0xEC, 0x10, 0x53, 0x55, 0x56, 0x8B, 0xF1};
    g_draw_scene = reinterpret_cast<DrawScene_t>(patch::hook(DRAW_SCENE, draw_scene, sizeof draw_scene,
                                                             reinterpret_cast<void*>(&DrawScene_editor),
                                                             "Graphics_DrawScene"));
}

// The units the factories get later: each to the factory standing at its place (editor_mission.cpp
// reads them with the place only).
static void find_unlock_factory(UnitUnlock& u) {
    float best = 30;
    for_each_object([&](uint8_t* o) {
        const float d = std::hypot(at<float>(o, O_X) - u.x, at<float>(o, O_Y) - u.y);
        if (nvid_of(o) == VID_DEPOT && d <= best) {
            best = d;
            u.factory = o;
        }
    });
    if (!u.factory) patch::log("edit: no factory at %d,%d for its unit %d after %d s", u.x, u.y, u.nvid, u.time);
}

// editor_mission.cpp, writing the settings: the factories' places as they stand now, and the units
// to write - a deleted factory's are not written, but they stay in the list (an undo brings the
// factory back with them).
std::vector<UnitUnlock> edit_place_unlocks(std::vector<UnitUnlock>& unlocks) {
    std::vector<UnitUnlock> placed;
    for (UnitUnlock& u : unlocks) {
        if (!u.factory) find_unlock_factory(u);
        if (!u.factory || removed(static_cast<uint8_t*>(u.factory))) continue;
        u.x = static_cast<int>(std::lround(at<float>(u.factory, O_X)));
        u.y = static_cast<int>(std::lround(at<float>(u.factory, O_Y)));
        placed.push_back(u);
    }
    return placed;
}

// A plan entry of ours, the neutrals' or the pirates' factory read from the script: its factory by its place.
static void find_plan_factory(FactoryTrain& t) {
    float best = 30;
    for_each_object([&](uint8_t* o) {
        const float d = std::hypot(at<float>(o, O_X) - t.fx, at<float>(o, O_Y) - t.fy);
        if (nvid_of(o) == VID_DEPOT && d <= best) {
            best = d;
            t.factory = o;
        }
    });
    if (!t.factory) patch::log("edit: no factory at %d,%d for its plan", t.fx, t.fy);
}

// editor_mission.cpp, writing the settings: each plan entry's army - the enemy's 1; one of a factory
// 0, 2 or 3 with the factory's place as it stands now; -1 for one not to write: its factory is gone
// (an undo brings it back) or is the enemy's now (whose AI builds the enemy's plan only).
std::vector<int> edit_place_plans(std::vector<FactoryTrain>& plans) {
    std::vector<int> armies;
    for (FactoryTrain& t : plans) {
        if (!t.factory && !(t.fx || t.fy)) {
            armies.push_back(1);
            continue;
        }
        if (!t.factory) find_plan_factory(t);
        uint8_t* f = static_cast<uint8_t*>(t.factory);
        if (!f || removed(f) || army_of(f) == 1) {
            armies.push_back(-1);
            continue;
        }
        t.fx = static_cast<int>(std::lround(at<float>(f, O_X)));
        t.fy = static_cast<int>(std::lround(at<float>(f, O_Y)));
        armies.push_back(army_of(f));
    }
    return armies;
}

// The trains' orders of the mission's script (and of a test file): each to the car of that VID
// standing at its place.
void edit_assign_orders() {
    g_patrols.clear();
    for (const TrainPatrol& p : mission_patrols()) {
        uint8_t* best = nullptr;
        float best_d = 20;
        for (uint8_t* c : all_cars()) {
            const float d = std::hypot(at<float>(c, O_X) - p.x, at<float>(c, O_Y) - p.y);
            if (nvid_of(c) == p.nvid && d <= best_d) {
                best_d = d;
                best = c;
            }
        }
        if (best) g_patrols[best] = {p.task, p.to_x, p.to_y, p.to_z, p.rebuild, p.rebuild_wait, p.target, p.wait, p.radius, p.chase};
        else patch::log("edit: no train of VID %d at %d,%d for its patrol", p.nvid, p.x, p.y);
    }
}

// editor.cpp after a level is held: the decals it has, for the bar.
// editor.cpp, a map loaded (not the way back from Run the level): the depth an older version's relief
// left standing over the ground (ground_depth_repair) put down to the ground seen there, its colours
// untouched - rails and objects there were drawn behind grass that looks flat. One step of the
// history (Ctrl+Z puts it back), said in the status line, saved with the map. Decided by place: the
// 128 px squares of a picture of the map's own whose depth agrees with its ground almost everywhere
// (the editor's relief made them), and under every rail in any square - until 2026-11-29 a picture
// that agreed below 95 % as a whole (a corner of its own relief made by other means) was left as it was
// everywhere, and every square with water or beside it was skipped, so a map like SHEN-KA-DOO kept a
// track buried in a band of ground beside its lake. Water is asked a pixel at a time: no pixel goes
// below the surface of a liquid whose tile covers it.
void edit_repair_depth() {
    const char* map = at<const char*>(world(), W_LEVEL_FILE);
    if (!map || !grid()) return;
    const std::string image = map_ground_image(map);
    int pw = 0, ph = 0;
    if (image.empty() || campaign_ground_image(image) || ground_too_big(map, pw, ph)) return;
    uint8_t* ground = nullptr;
    for_each_object([&](uint8_t* o) {
        if (!ground && nvid_of(o) == VID_GROUND) ground = o;
    });
    if (!ground) return;
    // the liquids' tiles: the highest level over a screen point whose tile covers it
    const WaterSquares m = water_squares();
    const auto liquid = [&](float sx, float sy) {
        int top = -1;
        for (const auto& s : m.kinds)
            for (int n : s.second) {
                const int l = m.level(n);
                if (l > top && s.first == tile_square(sx, sy, l)) top = l;
            }
        return top;
    };
    std::vector<DepthRail> rails;
    for (const RailObject& o : map_rails()) {
        const rail::Point a = rail::end_of(o.rail, 0), b = rail::end_of(o.rail, 1);
        rails.push_back({{static_cast<float>(a.x), static_cast<float>(o.rail.x), static_cast<float>(b.x)},
                         {static_cast<float>(a.y), static_cast<float>(o.rail.y), static_cast<float>(b.y)},
                         {o.rail.z0 - 6.0f, (o.rail.z0 + o.rail.z1) / 2.0f - 6, o.rail.z1 - 6.0f}});
    }
    const float gx = at<float>(ground, O_X), gy = at<float>(ground, O_Y);
    const double began = ground_clock();
    const DepthRepair d = ground_depth_repair(image, gx, gy, grid(), grid_width(), grid_height(), rails, liquid, false);
    patch::log("edit: the ground's depth against its ground: %d px seen, %d agree, %d above it; to put down: %d px in %d squares that "
               "agree with their ground, %d px under rails (%d of %d rails hidden by it), %d px kept over a "
               "liquid; left: %d px in %d squares that do not agree (%.0f ms)",
               d.seen, d.agree, d.above, d.in_squares, d.squares, d.under_rails, d.rails_over, static_cast<int>(rails.size()),
               d.by_liquid, d.left, d.left_squares, ground_clock() - began);
    if (!d.in_squares && !d.under_rails) return;
    if (!ground_paintable(true)) return;
    ground_stroke_begin();
    ground_depth_repair(image, gx, gy, grid(), grid_width(), grid_height(), rails, liquid, true);
    if (std::shared_ptr<PaintPatch> p = ground_stroke_end()) {
        Operation op{{"OpDepthRepaired", "the ground's depth repaired"}, {}, {}, false, {}, {}};
        op.paint = p;
        g_undo.push_back(op);
        trim_history();
    }
    g_dirty = true;
    MESSAGE("MsgDepthRepaired",
            "the ground's depth put down to the ground at %d px, where an older version's levelling left it over rails and objects "
            "(Ctrl+Z puts it back; saved with the map)",
            d.in_squares + d.under_rails);
}

// After the mission's settings changed (its dialog, a test file): the held level in the colours of the
// player's side.
void edit_army_colours() {
    set_army_gammas();
    interface_copy_colours(2);
    interface_copy_colours(3);
}

void edit_level_held() {
    for (UnitUnlock& u : mission_factories().unlocks) find_unlock_factory(u);
    for (FactoryTrain& t : mission_factories().queue)
        if (!t.factory && (t.fx || t.fy)) find_plan_factory(t);
    set_army_gammas();
    interface_copy_colours(2);   // the icons' bigger copies lit the same (the editor's interface size)
    interface_copy_colours(3);
    // Reset palette cache so editor icons use correct frames after run mode
    reset_palette_cache();
    find_decals();
    choose_default_decal();
    log_push_lines();
    edit_assign_orders();   // the trains' orders of the mission's script
    if (uint8_t* m = reinforcement_marker())   // the pirates' small engine the script takes at the start (often off the map)
        patch::log("edit: the reinforcement's point locomotive (VID 5, army 3) at %.0f,%.0f - in play: %s", at<float>(m, O_X),
                   at<float>(m, O_Y), marker_in_play().english);
    // the gravel bed of new track and of the Paint tool: the one the map has most of (not the swamp
    // rails' embankment), else the usual one
    std::map<int, int> beds;
    for_each_object([&](uint8_t* o) {
        if (!removed(o) && bed_kind_of(nvid_of(o)) >= 0) ++beds[nvid_of(o)];
    });
    g_bed = BEDS[0];
    for (const auto& b : beds)
        if (b.second > beds[g_bed]) g_bed = b.first;
    g_bed_kind = bed_kind_of(g_bed);
    // A red post's colour is its first command (10,0,0,0: ANI_STAND_OPEN), which runs only once the
    // objects are updated - never on a held level - so it is shown here; the command stays as it is.
    int shown = 0;
    for_each_object([&](uint8_t* o) {
        if (nvid_of(o) == VID_SEMAPHORE && red(o)) {
            reinterpret_cast<SetInt_t>(OBJECT_SET_ANIMATION)(o, nullptr, ANI_STAND_OPEN);
            ++shown;
        }
    });
    if (shown) patch::log("edit: %d red semaphores shown red", shown);
    // The map's mines unarmed (behave 0), as F086_14 makes a mine born in play: F086_0 then arms one and
    // closes its rail point for its army once the level runs. One saved armed (l12's, or a mine placed
    // before) never closed it in Run the level - no birth handler runs in editor mode - and its own
    // trains drove onto it.
    int unarmed = 0;
    for_each_object([&](uint8_t* o) {
        if (nvid_of(o) == VID_MINE && !removed(o) && at<int>(o, O_BEHAVE)) {
            act(o, ACT_SET_BEHAVE, 0);
            ++unarmed;
        }
    });
    if (unarmed) patch::log("edit: %d mines unarmed until the level runs", unarmed);
}

// editor.cpp after the mission settings changed.
void edit_touch() { g_dirty = true; }

// editor.cpp's File > Map size: the size of the held map, and the objects that a size w x h leaves
// outside - counted, or deleted (one step of the history), the Water tool's tiles too. The track goes on
// out of sight at the ends of the main line, so rails, their beds and the cars on them up to 300 px past
// the new edge stay.
void edit_map_size(int& w, int& h) {
    w = grid_width() * 8;
    h = grid_height() * 8;
}

int edit_outside(int w, int h, bool remove) {
    std::vector<uint8_t*> out;
    for_each_object([&](uint8_t* o) {
        if (!pickable(o) && !is_bed(nvid_of(o)) && !(is_water_tile(nvid_of(o)) && !removed(o))) return;
        const float x = at<float>(o, O_X), y = at<float>(o, O_Y);
        if (x >= 0 && y >= 0 && x < w && y < h) return;
        const bool track = class_of(o) == B_RAIL || class_of(o) == B_ENGINE || is_bed(nvid_of(o));
        const float beyond = (std::max)((std::max)(-x, x - w), (std::max)(-y, y - h));
        if (track && beyond <= 300) return;
        out.push_back(o);
    });
    if (remove && !out.empty()) {
        // the cars first: a rail is not deleted while a car stands on it
        std::vector<uint8_t*> cars, rest;
        for (uint8_t* o : out) (class_of(o) == B_ENGINE ? cars : rest).push_back(o);
        delete_objects(cars);
        delete_objects(rest);
    }
    return static_cast<int>(out.size());
}

// ---- a factory's panel's side (editor_factory.cpp) ----

void edit_commit_factories(const UiText& what, const FactoryState& before) {
    Operation op{what, {}, {}, false, {}, {}};
    op.factories = true;
    op.factories_before = before;
    op.factories_after = mission_factories();
    g_undo.push_back(op);
    g_redo.clear();
    trim_history();
    g_dirty = true;
    MESSAGE("MsgFactories", "factory: %s", what.get());
}

// Mission settings (the dialog, a test file) changed the arrivals or the factories' queue, later units
// or limits, which the panels keep in the history too: one step of it, so an undo after it does not
// bring an older state back.
void edit_commit_mission(const ArrivalsState& arrivals_before, const FactoryState& factories_before) {
    const bool arrivals = !(mission_arrivals() == arrivals_before), factories = !(mission_factories() == factories_before);
    if (!arrivals && !factories) return;
    Operation op{{"OpMissionSettings", "mission settings"}, {}, {}, false, {}, {}};
    op.arrivals = arrivals;
    op.arrivals_before = arrivals_before;
    op.arrivals_after = mission_arrivals();
    op.factories = factories;
    op.factories_before = factories_before;
    op.factories_after = mission_factories();
    g_undo.push_back(op);
    g_redo.clear();
    trim_history();
    g_dirty = true;
}

int edit_object_army(void* o) { return army_of(static_cast<uint8_t*>(o)); }
// The step of a time's - and + in the panels: 10 s, with Shift held 1 s (issue #13).
int edit_time_step() { return shift_down() ? 1 : 10; }
// Shift held (also as the test steps press it): the Mission settings window's big steps of - +.
bool edit_shift_down() { return shift_down(); }
bool edit_object_gone(void* o) { return !o || removed(static_cast<uint8_t*>(o)); }
void edit_object_place(void* o, int& x, int& y) {
    x = static_cast<int>(std::lround(at<float>(o, O_X)));
    y = static_cast<int>(std::lround(at<float>(o, O_Y)));
}

// The building each line of the editor is the own line of ("A building's line"), its map point ({0, 0}
// none), for the runner's push_of_x/y[] (editor_mission.cpp).
std::vector<POINT> edit_line_buildings() {
    std::vector<POINT> out;
    for (uint8_t* b : line_buildings())
        out.push_back(b ? POINT{std::lround(at<float>(b, O_X)), std::lround(at<float>(b, O_Y))} : POINT{0, 0});
    return out;
}

// The runner's PlanExit on the held level (editor_mission.cpp, the factories' plans; the same numbers):
// a car standing on the exit of `factory` that a train of `cars` cars comes out of, null for none. The
// exit is the factory's own push line (lines_of, "A building's line": what the runner's OwnLine reads
// from push_of_x/y[]) from its begin, behind the factory's place, to `cars` x 48 px past its end, 20 px
// to either side; without such a line the factory's place, 48 px round it. The panel says so: the plan
// waits while a car stands there.
void* edit_factory_exit_car(void* factory, int cars) {
    uint8_t* f = static_cast<uint8_t*>(factory);
    if (!f || removed(f)) return nullptr;
    constexpr int WIDE = 20, CAR = 48;
    const std::vector<PushLine>& lines = mission_push_lines();
    const std::vector<int> own = lines_of(f);
    const int line = own.empty() ? -1 : own[0];
    for (uint8_t* c : all_cars()) {
        const int cx = static_cast<int>(at<float>(c, O_X)), cy = static_cast<int>(at<float>(c, O_Y));
        if (line < 0) {
            if (std::hypot(static_cast<float>(cx) - at<float>(f, O_X), static_cast<float>(cy) - at<float>(f, O_Y)) <= CAR) return c;
            continue;
        }
        const PushLine& l = lines[line];
        const int vx = l.ex - l.bx, vy = l.ey - l.by;
        const int len = (std::max)(1, static_cast<int>(std::sqrt(static_cast<double>(vx * vx + vy * vy))));
        const int reach = len + CAR * cars, dx = cx - l.bx, dy = cy - static_cast<int>(at<float>(c, O_Z)) - l.by;
        const int a = (dx * vx + dy * vy) / len, s = (dx * vy - dy * vx) / len;
        if (a >= -WIDE && a <= reach && s >= -WIDE && s <= WIDE) return c;
    }
    return nullptr;
}

std::vector<int> edit_factory_items(void* o) {
    std::vector<int> out;
    for (short n : state_of(static_cast<uint8_t*>(o)).items) out.push_back(n);
    return out;
}

// A factory's build list `items` and the factories' state as they are now (they were `before`), one
// step of the history.
void edit_factory_change(void* factory, const std::vector<int>& items, const FactoryState& before, const UiText& what) {
    uint8_t* o = static_cast<uint8_t*>(factory);
    const State was = state_of(o);
    State now = was;
    now.items.assign(items.begin(), items.end());
    apply(o, now);
    if (state_of(o).items == was.items && mission_factories() == before) return;
    commit(what, {o}, {was});
    Operation& op = g_undo.back();
    op.factories = true;
    op.factories_before = before;
    op.factories_after = mission_factories();
    MESSAGE("MsgFactories", "factory: %s", what.get());
}

// Mission settings' Plan... button: the panel of the map's first enemy factory, where its plan is.
void edit_open_enemy_factory() {
    uint8_t* found = nullptr;
    for_each_object([&](uint8_t* o) {
        if (!found && nvid_of(o) == VID_DEPOT && army_of(o) == 1 && !removed(o)) found = o;
    });
    if (found) panel_open_factory(found);
    else MESSAGE("MsgNoEnemyFactory", "the map has no enemy factory: its plan is built by one");
}

// Test mode: the panel of the factory within 60 px of a map point; false when there is none.
bool edit_open_factory_at(float x, float y) {
    uint8_t* found = nullptr;
    for_each_object([&](uint8_t* o) {
        if (!found && nvid_of(o) == VID_DEPOT && !removed(o) && std::hypot(at<float>(o, O_X) - x, at<float>(o, O_Y) - y) <= 60) found = o;
    });
    if (found) panel_open_factory(found);
    return found != nullptr;
}

// A point of a train of the enemy's factory queue picked on the map, then the factory's panel again.
void edit_pick_queue_point(void* factory, int train) {
    panel_reset();
    g_context = nullptr;
    g_pick_queue = train;
    g_pick_mission = false;
    g_pick_factory = static_cast<uint8_t*>(factory);
    g_arrival_pick = ArrivalPick::Point;
    MESSAGE("MsgQueuePick", "factory train %d: click the rail point of its task", train + 1);
}

// ---- the Arrivals panel's side (editor_arrivals.cpp) ----

void edit_fill(float l, float t, float r, float b, uint32_t argb) { ui_fill(graphics(), nullptr, l, t, r, b, argb); }

// A change of the arrivals as one step of the history (they were `before`).
void edit_commit_arrivals(const UiText& what, const ArrivalsState& before) {
    Operation op{what, {}, {}, false, {}, {}};
    op.arrivals = true;
    op.arrivals_before = before;
    op.arrivals_after = mission_arrivals();
    g_undo.push_back(op);
    g_redo.clear();
    trim_history();
    g_dirty = true;
    MESSAGE("MsgArrivals", "arrivals: %s", what.get());
}

// The panel's PICK buttons: the next click on the map takes the point (1 the entry, 2 the task's).
void edit_pick_arrival(int what) {
    panel_reset();
    g_context = nullptr;
    g_pick_queue = -1;
    g_pick_mission = false;
    g_arrival_pick = what == 1 ? ArrivalPick::Entry : ArrivalPick::Point;
    MESSAGE("MsgArrivalPick", "arrival %d: click the rail point of its %s", arrivals_selected() + 1,
            what == 1 ? ui_text("WordEntry", "entry") : ui_text("WordPoint", "point"));
}

bool edit_arrival_picking() { return g_arrival_pick != ArrivalPick::None; }

// The Mission settings window's PICK (editor_mission_panel.cpp): the next click on the map takes a rail point for a
// start train - `second` its patrol's other end -, the window steps aside until then; the right button or Esc go
// back to it without one.
void edit_pick_mission(bool second) {
    panel_reset();
    g_context = nullptr;
    g_pick_queue = -1;
    g_pick_mission = true;
    g_arrival_pick = second ? ArrivalPick::Second : ArrivalPick::Point;
}

// A change of Mission settings (the window) as one step of the history: they were `before`.
void edit_commit_settings(const UiText& what, const std::shared_ptr<const void>& before) {
    Operation op{what, {}, {}, false, {}, {}};
    op.settings_before = before;
    op.settings_after = mission_settings_state();
    g_undo.push_back(op);
    g_redo.clear();
    trim_history();
    g_dirty = true;
    edit_army_colours();   // the player's side
    MESSAGE("MsgMissionSetting", "mission settings: %s", what.get());
}

// Esc in the editor, before the Menu panel would open: it ends what is under way - an object's or a
// line's panel, a line of track being laid, a push line's begin picked, a train's point being picked
// -, else it leaves a tool for Select; true when it did one of them (the Menu opens otherwise).
// editor_panel.cpp: Check the track's J also while a panel is open
bool edit_check_on() { return g_check_on; }
void edit_check_step(int by) { check_step(by); }

bool edit_escape() {
    if (g_context || g_context_line >= 0) close_context();
    else if (g_patrol_train) g_patrol_train = nullptr;
    else if (tool() == Tool::Track && !g_line.empty()) end_line();
    else if (tool() == Tool::PushLine && g_push_started) g_push_started = false;
    else if (g_check_on) check_end();
    else if (tool() != Tool::Select) choose_entry(0);
    else return false;
    return true;
}

// The entry of an arrival: 0 on the map (no line needed), 1 its entry line is there, 2 none yet,
// -1 no track there.
int edit_entry_state(int i) {
    const ArrivalsState& s = mission_arrivals();
    if (i < 0 || i >= static_cast<int>(s.list.size()) || !s.list[i].entry) return -1;
    const Arrival& a = s.list[i];
    uint8_t* d = nearest_dot(a.x, a.y);
    if (!d || std::abs(dot_screen(d).x - a.x) > 4 || std::abs(dot_screen(d).y - a.y) > 4) return -1;
    if (!outside_map(a.x, a.y)) return 0;
    return has_entry_line(d) ? 1 : 2;
}

// The lights on an entry's way into the map: the first pair of posts within ENTRY_LIGHTS px along the
// track (edit_posts_on_way, the posts' side of the signals); `at` their rail point.
constexpr int ENTRY_LIGHTS = 400;
bool edit_posts_on_way(int x, int y, int max_px, POINT& at);   // below: the posts' side
bool edit_place_entry_posts(int x, int y, PushLine& line);
bool edit_entry_lights(int i, POINT& at) {
    const ArrivalsState& s = mission_arrivals();
    if (i < 0 || i >= static_cast<int>(s.list.size()) || !s.list[i].entry) return false;
    return edit_posts_on_way(s.list[i].x, s.list[i].y, ENTRY_LIGHTS, at);
}

// "+ ENTRY LINE" - the entry's line and its lights are one thing, as in the missions (MAP_RULES.md 7):
// with a pair of posts on the way in the line ends at them, else the pair is put the first place
// inside the map with its line (edit_place_entry_posts). One step of the history.
void edit_add_entry_line(int i) {
    const ArrivalsState& s = mission_arrivals();
    if (edit_entry_state(i) != 2) return;
    const Arrival& a = s.list[i];
    POINT at;
    if (edit_entry_lights(i, at)) {
        uint8_t* begin = nearest_dot(a.x, a.y);
        const PushLine line{begin ? dot_screen(begin).x : a.x, begin ? dot_screen(begin).y : a.y, at.x, at.y, 1};
        const Trace t = trace(line);
        if (t.error || t.path.size() < 2) {
            MESSAGE("MsgPushBad", "push line %d,%d -> %d,%d: %s", line.bx, line.by, line.ex, line.ey,
                    t.error ? push_error(t.error) : ui_text("WordSamePoint", "the same point"));
            return;
        }
        const std::vector<PushLine> before = mission_push_lines();
        mission_push_lines().push_back(line);
        commit_lines({"OpEntryLine", "entry line"}, before);
        MESSAGE("MsgEntryLineLights", "arrival %d: entry line %d,%d -> the lights at %d,%d", i + 1, line.bx, line.by, at.x, at.y);
        return;
    }
    PushLine line;
    if (!edit_place_entry_posts(a.x, a.y, line)) {
        MESSAGE("MsgEntryNoWay", "arrival %d: no track from its entry into the map", i + 1);
        return;
    }
    MESSAGE("MsgEntryLine", "arrival %d: entry line %d,%d -> %d,%d with its lights", i + 1, line.bx, line.by, line.ex, line.ey);
}

// The rail point nearest to a map point (world x, y), as an entry or a task's point: its screen x
// and y and its height.
static bool dot_near_world(float x, float y, int& sx, int& sy, int& z) {
    uint8_t* best = nullptr;
    float best_d = 1e9f;
    for (uint8_t* d : rail_dots()) {
        if (at<int>(d, DOT_LINK_COUNT) < 1) continue;
        const float dd = std::hypot(at<int>(d, DOT_X) - x, at<int>(d, DOT_Y) - y);
        if (dd < best_d) {
            best_d = dd;
            best = d;
        }
    }
    if (!best) return false;
    sx = at<int>(best, DOT_X);
    sy = screen_y(best);
    z = at<int>(best, DOT_Z);
    return true;
}

// The authors' reinforcement point of the map (the first one, as ReinforcementInit takes it): the
// rail point under it.
bool edit_reinforcement_marker(int& x, int& y, int& z) {
    uint8_t* found = nullptr;
    for_each_object([&](uint8_t* o) {
        if (!found && is_marker(o)) found = o;
    });
    return found && dot_near_world(at<float>(found, O_X), at<float>(found, O_Y), x, y, z);
}

// The panel's CONVERT: the map's script runs arrivals from its next save; the authors' reinforcement
// becomes arrivals at its point - the first wave at the start, the others when the player has no
// train - driving where its point locomotive's order (33, ACT_MOVE) sends it, and the point
// locomotives go (they would stand on the entry). One step of the history.
// A start train of the script as a train of the map (CONVERT): its type's cars as the map's script has
// them, the enemy's, on the rail point of its start facing along the track, the first car first, and
// the order the AI gave it - a patrol to the far end of its patrol (ATA_PATROLn), else an attack
// (ATA_FIGHT). The AI's rebuilding of a lost start train (start_trains_renew) and its raids
// (start_trains_random_task) belong to the script's start trains only: they are not kept.
std::vector<uint8_t*> place_start_train(const EnemyTrain& t) {
    std::vector<uint8_t*> train;
    const std::vector<int> cars = mission_type_cars(t.type);
    const TrackSpot spot = track_spot(static_cast<float>(t.x1), static_cast<float>(t.y1), CAR_REACH);
    if (!spot.found || cars.empty()) {
        patch::log("edit: start train %s at %d,%d: no track there - not made", t.type.c_str(), t.x1, t.y1);
        return train;
    }
    for (uint8_t* c : all_cars()) car_call(ENGINE_LEAVE_DOTS, c);   // Engine_PutOnRails couples only where it is told
    for (int nvid : cars)
        if (uint8_t* o = create(nvid, spot.x, spot.y, spot.z, spot.direction, 1)) {
            unlink_car(o);
            if (army_of(o) != 1) act(o, ACT_SET_ARMY, 1);
            train.push_back(o);
        }
    // coupled in the planned order, then laid along the track from its start as a drag lays a train
    for (size_t i = 0; i < train.size(); ++i) {
        car_prev(train[i]) = i ? train[i - 1] : nullptr;
        car_next(train[i]) = i + 1 < train.size() ? train[i + 1] : nullptr;
    }
    if (!train.empty()) move_train(train.front(), static_cast<float>(t.x1), static_cast<float>(t.y1));
    // move_train keeps each car's way in the train (here: none stands backwards), and the engine's
    // chain - before 2026-11-05 such a car got its ends swapped here, the other way round in the chain
    occupy_all();
    if (train.empty()) return train;
    Order order{t.patrol ? TASK_PATROL : TASK_ATTACK, 0, 0, 0};
    if (t.patrol) {
        const TrackSpot end_spot = track_spot(static_cast<float>(t.x2), static_cast<float>(t.y2), CAR_REACH);
        if (end_spot.found && end_spot.dot) {
            order.x = at<int>(end_spot.dot, DOT_X);
            order.y = at<int>(end_spot.dot, DOT_Y) - at<int>(end_spot.dot, DOT_Z);
            order.z = at<int>(end_spot.dot, DOT_Z);
        } else {
            order.task = TASK_ATTACK;
        }
    }
    set_order(train_of(train.front()).front(), true, order);
    std::string vids;
    for (uint8_t* c : train_of(train.front())) vids += (vids.empty() ? "" : ",") + std::to_string(nvid_of(c));
    patch::log("edit: start train %s at %d,%d: cars %s (planned %u), %s to %d,%d", t.type.c_str(), t.x1, t.y1, vids.c_str(),
               static_cast<unsigned>(cars.size()), order.task == TASK_PATROL ? "patrol" : "attack", order.x, order.y);
    return train;
}

void edit_convert_arrivals() {
    const std::string refusal = mission_arrivals_refusal();
    if (!refusal.empty()) {
        MESSAGE("MsgArrivalsRefused", "arrivals: %s", refusal.c_str());
        return;
    }
    const ArrivalsState before = mission_arrivals();
    ArrivalsState& s = mission_arrivals();
    std::vector<uint8_t*> markers;   // every VID 5 of army 3 goes, as before v0.2.12 (the authors' point locomotives,
                                     // which the converted map would otherwise keep as pirate trains with no waves)
    for_each_object([&](uint8_t* o) {
        if (is_car(o) && nvid_of(o) == VID_LOCOMOTIVE && army_of(o) == 3)
            for (uint8_t* c : group_of(o))
                if (std::find(markers.begin(), markers.end(), c) == markers.end()) markers.push_back(c);
    });
    Arrival a;
    if (s.waves > 0 && edit_reinforcement_marker(a.x, a.y, a.z)) {
        a.entry = true;
        a.cars = mission_reinforcement_train();
        if (a.cars.empty()) a.cars = {VID_LOCOMOTIVE};
        uint8_t* m = nullptr;
        for (uint8_t* o : markers)
            if (!m && nvid_of(o) == VID_LOCOMOTIVE) m = o;
        const int count = m ? at<int>(m + O_COMMANDS, LIST_COMMANDS_COUNT) : 0;
        const int* items = m ? at<int*>(m + O_COMMANDS, LIST_COMMANDS_ITEMS) : nullptr;
        for (int i = 0; i < count && items; ++i)
            if (items[4 * i] == 33 && dot_near_world(static_cast<float>(items[4 * i + 1]), static_cast<float>(items[4 * i + 2]), a.tx, a.ty, a.tz))
                a.task = TASK_DRIVE;
        s.list.push_back(a);
        if (s.waves > 1) {
            a.cond = IF_OWN_FACTORY;   // as the old template and POLIGON: no locomotive and a factory of its own
            a.times = s.waves - 1;
            s.list.push_back(a);
        }
    }
    s.on = true;
    s.waves = 0;
    std::vector<uint8_t*> objects = markers;
    std::vector<State> was = states(markers);
    for (size_t i = 0; i < markers.size(); ++i) {
        State gone = was[i];
        gone.present = false;
        apply(markers[i], gone);
    }
    // the script's start trains: trains of the map where they start, with their order
    const std::vector<EnemyTrain> start_before = mission_start();
    const std::vector<uint8_t*> cars_before = all_cars();
    for (uint8_t* c : cars_before) {
        objects.push_back(c);
        was.push_back(state_of(c));
    }
    int made = 0, dropped = 0;
    for (const EnemyTrain& t : start_before) {
        const std::vector<uint8_t*> train = place_start_train(t);
        if (train.empty()) {
            ++dropped;
            continue;
        }
        for (uint8_t* c : train) {
            objects.push_back(c);
            State none = state_of(c);
            none.present = false;
            was.push_back(none);
        }
        ++made;
    }
    mission_start().clear();
    occupy_all();
    commit({"OpArrivalsConvert", "convert to arrivals"}, objects, was);
    Operation& op = g_undo.back();
    op.arrivals = true;
    op.arrivals_before = before;
    op.arrivals_after = s;
    op.start = !start_before.empty();
    op.start_before = start_before;
    op.start_after = mission_start();
    MESSAGE("MsgArrivalsConverted", "arrivals: converted - %u arrivals, %u point locomotive cars taken away, %d start trains on the map%s",
            static_cast<unsigned>(s.list.size()), static_cast<unsigned>(markers.size()), made,
            dropped ? ui_printf(ui_format("MsgStartNoTrack", " (%d with no track at their start)"), dropped).c_str() : "");
}

// editor_panel.cpp's palette: an object picked - the bar's "All objects" entry (a car: the
// "Vehicles" entry) places it, in the army the missions give it.
void edit_pick_object(int nvid, int army) {
    const auto decal = std::find(g_decals.begin(), g_decals.end(), nvid);
    if (decal != g_decals.end()) g_decal = static_cast<int>(decal - g_decals.begin());   // the brush's decal, wherever it is picked
    uint8_t* v = vid_by_number(nvid);
    const int which = v && at<int>(v, V_CLASS) == B_ENGINE ? 1 : 0;
    g_picked_nvid[which] = nvid;
    g_picked_army[which] = army;
    if (is_flag(nvid)) g_place_direction = FLAG_WIND;   // flying with the wind, as all the missions' flags
    // the raised ground's pillars (623 earth, 624 stone, 628 minerals; 50 x 50 x 80, five looks each): with the
    // grid off, its size becomes their 50 px, so Ctrl+G lays them side by side (Q: a look at random)
    if ((nvid == 623 || nvid == 624 || nvid == 628) && !g_grid_on) g_grid_size = 50;
    take_palette_entry(which);
    end_line();
    g_selection.clear();
    g_context = nullptr;
    if (decal != g_decals.end() && bed_kind_of(nvid) >= 0) bed_picked(nvid);   // a bed: the swap of its kind
    else if (decal != g_decals.end()) MESSAGE("MsgDecal", "decal: %s (VID %d)", object_name(nvid) ? object_name(nvid) : "?", nvid);   // the Decals tool now
    else MESSAGE("MsgPlaceArmy", "place: %s (VID %d), army %d (%s)", place_label(), nvid, place_army(), army_name(place_army()));
}

// Test mode (WM_COPYDATA "<tag>", test_game.ps1 B<tag>): every factory and repair point of the map with
// its lines (the editor's, the script's passing it), the places its lines' rule gives posts and the
// semaphores within 160 px of it - each with its place, direction, colour, its line's place within 30 px
// and the building it is known to belong to - and the map's count of semaphores, into LocoFix.log.
void edit_log_building_posts(const char* tag) {
    const PostOwners owners = post_owners();
    unsigned total = 0;
    for_each_object([&](uint8_t* o) {
        if (!removed(o) && nvid_of(o) == VID_SEMAPHORE) ++total;
    });
    patch::log("edit test posts [%s]: %u semaphores, %u lines of the editor, %u of the script", tag, total,
               static_cast<unsigned>(mission_push_lines().size()), static_cast<unsigned>(mission_script_push_lines().size()));
    for_each_object([&](uint8_t* b) {
        if (removed(b) || (nvid_of(b) != VID_DEPOT && nvid_of(b) != VID_WORKSHOP)) return;
        const float bx = at<float>(b, O_X), by = at<float>(b, O_Y);
        std::string lines, places, posts;
        for (int i : lines_of(b)) {   // its own line: its rule line, or a line through it ("A building's line")
            const PushLine& l = mission_push_lines()[i];
            lines += ui_printf(" e%d(%d,%d->%d,%d %s)", i, l.bx, l.by, l.ex, l.ey, rule_line_index(b) == i ? "rule" : "through");
            for (const Post& p : line_posts(trace(l))) places += ui_printf(" (%.0f,%.0f d%d %s)", p.x, p.y, p.direction, p.red ? "red" : "green");
        }
        for (const PushLine& l : mission_script_push_lines())
            for (uint8_t* d : trace(l).path)
                if (std::hypot(dot_wx(d) - bx, dot_wy(d) - by) < 30) {
                    lines += ui_printf(" s(%d,%d->%d,%d)", l.bx, l.by, l.ex, l.ey);
                    break;
                }
        std::string near_lines;   // every editor line passing within 60 px: its nearest point, its ends' distances, whether it is the rule line
        for (int i = 0; i < static_cast<int>(mission_push_lines().size()); ++i) {
            const Trace t = trace(mission_push_lines()[i]);
            if (t.path.empty()) continue;
            float nearest = 1e9f;
            for (uint8_t* d : t.path) nearest = (std::min)(nearest, std::hypot(dot_wx(d) - bx, dot_wy(d) - by));
            if (nearest >= 60) continue;
            near_lines += ui_printf(" e%d[near %.0f, ends %.0f/%.0f, %s]", i, nearest, std::hypot(dot_wx(t.path.front()) - bx, dot_wy(t.path.front()) - by),
                                    std::hypot(dot_wx(t.path.back()) - bx, dot_wy(t.path.back()) - by),
                                    rule_line_index(b) == i ? "its rule line" : mission_push_lines()[i].no_building ? "not its rule line, no building's" : "not its rule line");
        }
        if (!near_lines.empty()) lines += " near:" + near_lines;
        unsigned nearby = 0;
        for_each_object([&](uint8_t* p) {
            if (removed(p) || nvid_of(p) != VID_SEMAPHORE) return;
            const float px = at<float>(p, O_X), py = at<float>(p, O_Y);
            if (std::hypot(px - bx, py - by) > 160) return;
            ++nearby;
            uint8_t* owner = owners.of(p);
            posts += ui_printf(" (%.0f,%.0f d%d %s%s)", px, py, at<int>(p, O_DIRECTION), red(p) ? "red" : "green",
                               owner == b ? " own" : owner ? " other's" : "");
        });
        patch::log("edit test posts [%s]: VID %d at %.0f,%.0f d%d - lines:%s; places:%s; %u semaphores within 160:%s; army %d, %d units on its list", tag,
                   nvid_of(b), bx, by, at<int>(b, O_DIRECTION), lines.empty() ? " none" : lines.c_str(), places.empty() ? " none" : places.c_str(),
                   nearby, posts.c_str(), army_of(b), at<int>(b, O_ITEMS_COUNT));
    });
}

// Test mode (WM_COPYDATA "nvid army", test_game.ps1 P<nvid>:<army>): the palette's object to place,
// in that army (-1: the missions', the army row's first choice).
bool edit_test_pick(int nvid, int army) {
    if (!vid_by_number(nvid)) return false;
    const int own = palette_army(nvid);
    edit_pick_object(nvid, own >= 0 ? own : 0);
    panel_set_palette_army(palette_of(entry()), army);
    return true;
}

// ---- the posts' lines and the track, for the Arrivals panel (editor_arrivals.cpp) ----

// The line a post owns now (posts, above: a line ending at its rail point from the side its colour
// says; a pair at an entry shares one); false for none.
bool edit_post_line(void* post, PushLine& line) {
    const int i = own_line(static_cast<uint8_t*>(post));
    if (i < 0) return false;
    line = mission_push_lines()[i];
    return true;
}

// From the rail point nearest to the screen point (x, y) along the track into the map - each step to
// the neighbour farthest inside it -, at most max_px: the first rail point a post stands beside
// (`at`, its screen point).
bool edit_posts_on_way(int x, int y, int max_px, POINT& at) {
    uint8_t* d = nearest_dot(x, y);
    std::set<uint8_t*> beside;
    for_each_object([&](uint8_t* o) {
        if (!removed(o) && nvid_of(o) == VID_SEMAPHORE)
            if (uint8_t* p = post_dot(o)) beside.insert(p);
    });
    uint8_t* prev = nullptr;
    float done = 0;
    while (d && done <= max_px) {
        if (beside.count(d)) {
            at = dot_screen(d);
            return true;
        }
        uint8_t* next = nullptr;
        float best = -1e9f;
        for (int k = 0; k < dot_links(d); ++k) {
            uint8_t* o = dot_link(d, k);
            if (!o || o == prev) continue;
            const POINT q = dot_screen(o);
            if (inside_by(q.x, q.y) > best) {
                best = inside_by(q.x, q.y);
                next = o;
            }
        }
        if (!next) break;
        done += std::hypot(dot_wx(next) - dot_wx(d), static_cast<float>(screen_y(next) - screen_y(d)));
        prev = d;
        d = next;
    }
    return false;
}

// From the entry rail point at the screen point (x, y) along the track to the first rail point
// ENTRY_INSIDE inside the map: the line (x, y) -> there, push_flag 1, and the pair of posts at its
// end as S puts them (green facing the entry for the trains coming in, red facing in for those
// going out - both own the line). One step of the history; false (nothing done) without such a way.
bool edit_place_entry_posts(int x, int y, PushLine& line) {
    uint8_t* begin = nearest_dot(x, y);
    if (!begin || !mission_managed()) return false;
    const Trace way = entry_way(begin);
    if (way.error || way.path.size() < 2) return false;
    const POINT b = dot_screen(way.path.front()), e = dot_screen(way.path.back());
    line = PushLine{b.x, b.y, e.x, e.y, 1};
    const Trace t = trace(line);
    if (t.error || t.path.size() < 2) return false;
    const std::vector<PushLine> lines_before = mission_push_lines();
    if (find_line(line) < 0) mission_push_lines().push_back(line);
    std::vector<uint8_t*> objects;
    std::vector<State> before;
    put_posts(line_posts(t), objects, before, {}, false, &line);
    commit({"OpEntryLine", "entry line"}, objects, before);
    lines_into_step(lines_before);
    return true;
}

// After rails went: an arrival whose entry has no rail point within 4 px loses its entry, a task's
// point with none is cleared; true when anything changed (delete_objects keeps it in its step).
bool edit_arrivals_track_gone(ArrivalsState& s) {
    auto gone = [](int x, int y) {
        uint8_t* d = nearest_dot(x, y);
        return !d || std::abs(dot_screen(d).x - x) > 4 || std::abs(dot_screen(d).y - y) > 4;
    };
    bool changed = false;
    for (Arrival& a : s.list) {
        if (a.entry && gone(a.x, a.y)) {
            a.entry = false;
            changed = true;
        }
        if ((a.tx || a.ty) && gone(a.tx, a.ty)) {
            a.tx = a.ty = a.tz = 0;
            changed = true;
        }
        if ((a.tx2 || a.ty2) && gone(a.tx2, a.ty2)) {
            a.tx2 = a.ty2 = 0;
            changed = true;
        }
    }
    return changed;
}
