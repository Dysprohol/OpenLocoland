// A second row of buildable units in the depot panel.
//
// The depot's build list (Unit.items, set in the map) may name more units than the panel
// shows: Player_SetPanel (0x42f210) gives the list ten slots in one row - the icons are
// bar objects 80-89 (VID 455), the build times the bar's texts 10-19, the hotkey labels
// objects 90-99 (VID 8) and the backing strip object 100 (VID 497, 409 px: ten icons of
// 41 px) - and a unit past the tenth has no icon. The game knows 14 depot units (the
// hotkeys F1-F12, [ and ] of Player_HandleInput), so a depot with all of them shows only
// ten.
//
// After Player_SetPanel has built the depot list (panel 2) we add a row 41 px above it
// for units 11-20: a strip, ten icons, their build times and hotkey labels, made the way
// the engine makes its own - the icon frame is the weapon's iconFrame (of the linked VID
// first), army 3 when Player_CanBuild allows the unit, 2 when it does not, 1 for an empty
// slot. They go at the end of the bar list, which Player_SetPanel trims back to 80 objects
// every time, so they live and die with the panel.
//
// Player_HandleInput turns a click on an icon into an entry of the panel: (x - first
// icon x) / 41 + 1 on the row of object 80, + 100 (a queue slot) on any other row. Our
// row would read as the queue, so Player_HandlePanelAction (0x430ff0) is hooked: a click
// on one of our icons becomes entry 11 + column. Entries over ten (our icons and the
// hotkeys F11, F12, [ and ], which pass the unit's place in the list) are refused when the
// icon says the depot cannot build the unit - the engine's own test reads bar object
// 79 + entry, which for them is a label.
//
// A list longer than the two rows (mods' cars, 582): the panel shows it 20 at a time (type_list.h, the editor's
// lists' way) - the page's first ten in the engine's row, each cell filled as Player_SetPanel fills it
// (StateBar_DrawUnitIcon, the army, the key), the next ten in ours; above them at their right end the band of every
// list of types (639): "<<< 21-32 OF 32 >>>", the mark in the objectives' font (it has every pack's capitals) between
// the palette's arrows (VIDs 475 / 476), each where there is a page that way;
// the wheel over the panel turns the page and is taken, the wheel elsewhere zooms as before. A click on a cell of a
// later page goes to the engine with the factory's list seen from the page's first unit for that call (ListShift), so
// the engine's own entry (cell + 1) names the cell's unit and the engine builds it as ever - in a match the command
// names the type (ACT_BUILD_UNIT), never the cell or the page. A key (F1-F12, [ and ]) builds its unit on any page:
// the engine's test of it reads the first row's icon, so on a later page (and for a unit past the tenth) the test is
// Player_CanBuild's, as the icon's army is. A list that fits shows and acts as before, to the pixel.
//
// At the interface's scale s (interface_scale.cpp) the list is the engine's, made with the bigger
// VIDs and spaced s times wider: while Player_SetPanel runs, World.vids[455], [497] and [8] name the
// scale's bigger copies (the engine makes the icons, the strip and the labels from them, so they are
// counted, drawn and hit-tested as theirs), and afterwards every object the panel added is moved
// from its place relative to the first slot's type icon (bar object 23, already at the scale) to s
// times that - the strip, which the engine centres on the screen, only up. Our second row is a row
// of the scale's height above.
//
// The limits and the units that come later (an editor map's factory build options, editor-mission.md
// "A factory's build options"). The engine's list shows a unit as buildable (army 3) or not (2) and
// nothing more: a limit of AddUnitLimit (Vid.maxUnitArmy[army], or the total Vid.maxUnit) greys the
// icon once reached, and a unit the runner adds later (ACT_ADD_ITEM at its time, FactoryTact) is not in
// the list until then. So, where the panel is made:
//  - a unit with a limit gets a counter "n/max" in the icon's free bottom-left corner (the price is
//    top left, the key bottom right), n counted as Player_CanBuild counts it: the army's units of that
//    VID on the map and the VID in the queues of the factories (the army's limit, else the total one;
//    with both the one closer to its end); a unit without a limit gets an empty text, which draws
//    nothing, so a list with no limit looks as before;
//  - a unit the runner will add to this factory (the script's unlock_x/y/vid/time[] of a factory
//    within 30 px, the runner's own FindNearestSprite radius, a time still to come) is shown after the
//    list's units, where ACT_ADD_ITEM appends it, in the order of the times: its icon and price as the
//    engine draws a unit, greyed (army 2 - a click and its key do nothing, as for a unit that cannot
//    be built), no key, and in the counter's corner the time left, m:ss, by the runner's own clock
//    ((GetTime() - time_game_total) / 1000 against unlock_time). A map without the runner (every
//    campaign mission) has no such variables and shows nothing of it;
//  - over such an icon the mouse tip, the unit's name, says it in words too ([Editor] PlayFactoryLimit /
//    PlayFactoryUnlock of the language pack).
//
// The panel kept up to date (issue #20 point 2). Player_SetPanel decides each icon's army once, and
// Player_UpdateStateBar, every frame, draws the queue but never looks at the list again - so a unit
// that became affordable (money came in), or whose limit freed up (a unit lost) stayed greyed while
// the panel was open, and its click and key were refused, since Player_HandlePanelAction reads the
// icon's army; one no longer affordable stayed lit. A unit added to the list (an unlock) did not show
// until the factory was selected again. Player_UpdateStateBar is hooked: after it, every icon of the
// list gets the army Player_SetPanel would give it now (Player_CanBuild, the same call), and the
// counters and times their texts now (set only when they change); before it, a list that is no longer
// the one the panel was made from (a unit unlocked, a script's ACT_ADD_ITEM or ACT_DELETE_ALL_ITEM)
// makes the panel again (Player_SetPanel(2), as a click does; LocoFix.log "factory menu: ...").
#include "patch.h"
#include "local_army.h"
#include "draw_random.h"

int interface_scale();                          // interface_scale.cpp
int interface_choose_scale();
void interface_copy_colours(int scale);
void match_bar_colours();                       // army_colours.cpp: a match's bar icons in the local army's colour
void match_bar_icons(uint8_t* const* items, int count);   // ...the pictures the bar's slots draw
uint8_t* interface_vid(int nvid, int scale);
void* zoom_view_layout_begin();                 // zoom_view.cpp: the window's layout under a zoom
void zoom_view_layout_end(void* token);
void factory_log_panel(int step);               // factory_log.cpp
void bar_order_restore(void* player);           // bar_order.cpp: the unit bar's factories drawn first
void bar_order_apply(void* player);

#include "editor_text.h"
#include "script_value.h"
#include "type_list.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

int vid_price(void* vid);   // factory_price.cpp: what a unit costs in a factory
bool mp_on();   // mp.cpp: the network mode (the local army is then World.army, +0x21c)

namespace {

constexpr uintptr_t SET_PANEL = 0x42f210;
constexpr uintptr_t HANDLE_PANEL_ACTION = 0x430ff0;
constexpr uintptr_t UPDATE_STATE_BAR = 0x4301e0;
constexpr uintptr_t RELEASE_LEVEL = 0x42e3b0;   // Player_ReleaseLevel
constexpr uintptr_t MOUSE_TIP_TEXT = 0x41f5c0;       // World_GetMouseTipText
constexpr uintptr_t DRAW_UNIT_ICON = 0x42f120;       // StateBar_DrawUnitIcon
constexpr uintptr_t STRING_ASSIGN = 0x4264c0;
constexpr uintptr_t G_OBJECT_MAP = 0x4a9c10;         // the map hash: +0x34 the unit list (count +0x38, items +0x40)
constexpr uintptr_t G_GAME_TIME = 0x4a9d64;          // ms, the scripts' GetTime()
constexpr uintptr_t OBJECTLIST_ADD = 0x44b970;
constexpr uintptr_t OBJECT_SET_DIRECTION = 0x448660;
constexpr uintptr_t OBJECT_SET_ARMY = 0x448550;
constexpr uintptr_t OBJECT_MOVE_TO = 0x446640;
constexpr uintptr_t PLAYER_CAN_BUILD = 0x432390;
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr int WORLD_CAMERA_X = 0x44;   // World: top-left of the view on the map (cameraY at +0x48)

constexpr int ACT_SET_BEHAVE = 95;
constexpr int ACT_SET_TEXT = 120;
constexpr int B_DEPO = 0x18;
constexpr int PANEL_DEPOT_LIST = 2;
constexpr int PANEL_DEPOT_QUEUE = 5;
constexpr int MARKER = 20;           // the marker under the flagman's slot (VID 456)
constexpr int FIRST_TYPE_ICON = 23;  // the bar's first slot's type icon: where the panel's rows start
constexpr int ROW = 10;              // slots in a row
constexpr float ROW_HEIGHT = 41.0f;  // the icon pitch of the panel

// bar objects of the depot list (Player_SetPanel)
constexpr int FIRST_ICON = 80;
constexpr int FIRST_PRICE = 10;
constexpr int FIRST_LABEL = 90;
constexpr int STRIP = 100;
constexpr int PANEL_OBJECTS = 101;            // the bar with the depot list
constexpr int EXTRA_FIRST_ICON = PANEL_OBJECTS + 1;  // our strip, then ten icons, prices, labels
constexpr int EXTRA_OBJECTS = 1 + 3 * ROW;
constexpr int SHADOW_FONT = 1200;   // the price font's dark copies at x1, x2, x3 (tools/patch_data.py SHADOW_FONTS)

using SetPanel_t = void(__fastcall*)(void* player, void* edx, int panel);
using HandlePanelAction_t = void(__fastcall*)(void* player, void* edx, int object, int* index);
using CreateObject_t = uint8_t*(__fastcall*)(void* world, void* edx, void* vid, float x, float y,
                                             float z, unsigned direction, void* parent);
using ObjectListAdd_t = void(__fastcall*)(void* list, void* edx, void* object);
using SetInt_t = void(__fastcall*)(void* object, void* edx, int value);
using MoveTo_t = void(__fastcall*)(void* object, void* edx, float x, float y, float z);
using CanBuild_t = int(__fastcall*)(void* player, void* edx, void* vid);
using Action_t = int(__fastcall*)(void* object, void* edx, int act, int var1, int var2, int var3);
using UpdateStateBar_t = void(__fastcall*)(void* player, void* edx, void* mouse);
using MouseTipText_t = char**(__fastcall*)(void* world, void* edx, char** out);
using DrawUnitIcon_t = int(__fastcall*)(void* player, void* edx, int slot, void* vid);
using StringAssign_t = char**(__fastcall*)(char** self, void* edx, char** source);

SetPanel_t g_set_panel = nullptr;
HandlePanelAction_t g_handle_panel_action = nullptr;
// The local player's panel at its last Player_HandleInput: a factory's build list, where the engine reads
// F1-F12 as builds (the same test as Player_HandleInput's, the panel without its 0x10 bit).
bool g_factory_list_open = false;
UpdateStateBar_t g_update_state_bar = nullptr;
MouseTipText_t g_mouse_tip_text = nullptr;

template <typename T>
T& at(void* base, int offset) {
    return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset);
}

uint8_t* world() { return *reinterpret_cast<uint8_t**>(G_WORLD); }
// The build checks and the limits counted in this file are the local player's own (local_army.h), whichever
// player's panel the engine is making: Player_UpdateStateBar runs for this machine's player alone (its one caller,
// Player_HandleInput, returns for a player whose type is not 1 or 3), Player_SetPanel also from Player_ObjectDeleted
// of any Player.
void* local_player(void* player) {
    if (!player) return player;
    void* lp = ::local_player();
    return lp ? lp : player;
}
int army_of(uint8_t* object);   // below
int bar_count(void* player);   // below
uint8_t** bar_items(void* player);   // below
int bar_count(void* player) { return at<int>(player, 0x18); }
uint8_t** bar_items(void* player) { return at<uint8_t**>(player, 0x20); }
int panel_of(void* player) { return at<int>(player, 0x2c) & ~0x10; }

uint8_t* vid_by_number(int nvid) {
    uint8_t* w = world();
    if (nvid < 0 || nvid >= at<int>(w, 0x290)) return nullptr;
    return reinterpret_cast<uint8_t**>(w + 0x294)[nvid];
}

void act(uint8_t* object, int action, int var1) {
    auto fn = reinterpret_cast<Action_t>(at<void**>(object, 0)[1]);
    fn(object, nullptr, action, var1, 0, 0);
}

void set_text(uint8_t* text, const char* value) {
    char* string = const_cast<char*>(value);   // ACT_SET_TEXT copies the String it is given
    act(text, ACT_SET_TEXT, static_cast<int>(reinterpret_cast<uintptr_t>(&string)));
}

// a copy of a bar object `rows_up` rows higher, added to the bar. The bar's objects are
// FRAME and TEXT objects: Frame_Construct takes a screen position and adds the camera (and
// SetPosition moves them with it), so the copy is given the source's position minus the camera.
uint8_t* copy_up(void* player, uint8_t* source, int rows_up) {
    auto create = reinterpret_cast<CreateObject_t>(at<void**>(world(), 0)[0x20 / 4]);
    const float x = at<float>(source, 0x30) - at<float>(world(), WORLD_CAMERA_X);
    const float y = at<float>(source, 0x34) - at<float>(world(), WORLD_CAMERA_X + 4);
    uint8_t* object = create(world(), nullptr, at<void*>(source, 0x1c), x, y - ROW_HEIGHT * interface_scale() * rows_up,
                             at<float>(source, 0x38), 0, nullptr);
    if (object)
        reinterpret_cast<ObjectListAdd_t>(OBJECTLIST_ADD)(static_cast<uint8_t*>(player) + 0x14, nullptr,
                                                          object);
    return object;
}

const char* hotkey_label(int nvid) {
    // Player_HandleInput: F1-F12, [ and ] build these units
    switch (nvid) {
        case 5: return "F1";
        case 10: return "F2";
        case 20: return "F3";
        case 25: return "F4";
        case 80: return "F5";
        case 85: return "F6";
        case 45: return "F7";
        case 30: return "F8";
        case 35: return "F9";
        case 82: return "F10";
        case 97: return "F11";
        case 90: return "F12";
        case 75: return "[";
        case 62: return "]";
        default: return "";
    }
}

// The units the list shows: the depot's list, then the units that come later (the first `listed` are
// the list's).
struct Shown {
    std::vector<int> units;
    int listed = 0;
};

// the icon frame of a unit in the list: the weapon's iconFrame of its link first (StateBar_DrawUnitIcon)
void set_unit_icon(uint8_t* icon, uint8_t* vid) {
    uint8_t* link = at<uint8_t*>(vid, 0x5c);
    int frame = link ? at<int>(at<uint8_t*>(link, 0x404), 0x38) : 0;
    if (frame == 0) frame = at<int>(at<uint8_t*>(vid, 0x404), 0x38);
    const int dirs = at<int>(at<uint8_t*>(icon, 0x1c), 0x64);
    reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(icon, nullptr,
                                                    static_cast<int>((unsigned(frame) << 8) / unsigned(dirs)));
}

// Units 11-20 of the page that starts at `offset`: a row above the engine's. Returns the bar index of its first icon,
// -1 when there is none.
int add_second_row(void* player, const Shown& shown, int offset) {
    const int count = static_cast<int>(shown.units.size());
    if (count <= ROW) return -1;
    const int first = bar_count(player) + 1;   // after the strip
    copy_up(player, bar_items(player)[STRIP], 1);
    for (int c = 0; c < ROW; ++c) {
        uint8_t* icon = copy_up(player, bar_items(player)[FIRST_ICON + c], 1);
        if (!icon) return -1;
        const int entry = offset + ROW + c;
        uint8_t* vid = entry < count ? vid_by_number(shown.units[entry]) : nullptr;
        int army = 1;   // not a role: the cell's look (3 lit, 2 greyed, 1 empty), as Player_SetPanel sets it
        if (vid && at<int>(vid, 4) != 0) {
            set_unit_icon(icon, vid);
            army = entry < shown.listed && reinterpret_cast<CanBuild_t>(PLAYER_CAN_BUILD)(local_player(player), nullptr, vid) ? 3 : 2;   // not a role: the cell's look, 3 lit or 2 greyed
        }
        reinterpret_cast<SetInt_t>(OBJECT_SET_ARMY)(icon, nullptr, army);
    }
    for (int c = 0; c < ROW; ++c) {
        uint8_t* source = bar_items(player)[FIRST_PRICE + c];
        uint8_t* text = copy_up(player, source, 1);
        if (!text) return -1;
        act(text, ACT_SET_BEHAVE, at<int>(source, 0x7c));
        const int entry = offset + ROW + c;
        uint8_t* vid = entry < count ? vid_by_number(shown.units[entry]) : nullptr;
        char price[16] = "";
        if (vid && at<int>(vid, 4) != 0)
            std::snprintf(price, sizeof price, "%d",
                          vid_price(vid));
        set_text(text, price);
    }
    for (int c = 0; c < ROW; ++c) {
        uint8_t* source = bar_items(player)[FIRST_LABEL + c];
        uint8_t* text = copy_up(player, source, 1);
        if (!text) return -1;
        act(text, ACT_SET_BEHAVE, at<int>(source, 0x7c));
        const int entry = offset + ROW + c;
        set_text(text, entry < shown.listed ? hotkey_label(shown.units[entry]) : "");
    }
    return first;
}

// The engine's own row (bar objects 80-89, its prices and keys) showing the page's units 1-10 from `offset` instead of
// the list's first ten: each cell as Player_SetPanel fills it - StateBar_DrawUnitIcon (the icon's frame, the price) and
// the army, 1 for a cell past the list's end - and the key of a unit of the list.
void fill_first_row(void* player, const Shown& shown, int offset) {
    const int count = static_cast<int>(shown.units.size());
    for (int c = 0; c < ROW; ++c) {
        uint8_t** items = bar_items(player);
        const int entry = offset + c;
        uint8_t* vid = entry < count ? vid_by_number(shown.units[entry]) : nullptr;
        int army = 1;
        if (vid && at<int>(vid, 4) != 0 && reinterpret_cast<DrawUnitIcon_t>(DRAW_UNIT_ICON)(player, nullptr, c, vid) == 0)
            army = entry < shown.listed && reinterpret_cast<CanBuild_t>(PLAYER_CAN_BUILD)(local_player(player), nullptr, vid) ? 3 : 2;
        else
            set_text(items[FIRST_PRICE + c], "");
        if (!vid)   // past the page's end: the empty slot (direction 0, which a click does not take), not page 1's unit
            reinterpret_cast<SetInt_t>(OBJECT_SET_DIRECTION)(items[FIRST_ICON + c], nullptr, 0);
        reinterpret_cast<SetInt_t>(OBJECT_SET_ARMY)(items[FIRST_ICON + c], nullptr, army);
        set_text(items[FIRST_LABEL + c], entry < shown.listed ? hotkey_label(shown.units[entry]) : "");
    }
}

// ---- the limits, the units that come later, the panel kept up to date ----

constexpr int UNLOCK_RADIUS = 30;   // the runner's FindNearestSprite(GETSPRITE_VID+102, x, y, 30)

uint32_t game_ms() { return *reinterpret_cast<uint32_t*>(G_GAME_TIME); }
int army_of(uint8_t* object) { return static_cast<int>((at<uint32_t>(object, 0x28) >> 10) & 3); }

// The script's own variable `name` (a symbol of kind 1, as script_refs.cpp reads them): its first value on
// the script's stack and how many there are; nullptr when the script has none. Its slots are looked up
// again only when the script's symbol table is another (a level loaded).
struct Variable {
    const char* name;
    const void* symbols = nullptr;
    int symbol_count = -1;
    int first = -1, count = 0;
};

const sv::Value* script_variable(Variable& v, int& count) {
    count = 0;
    uint8_t* script = world() + 0x14c;                  // World.script
    const uint8_t* symbols = at<uint8_t*>(script, 0x1c);
    const int symbol_count = at<int>(script, 0x14);
    if (symbols != v.symbols || symbol_count != v.symbol_count) {
        v.symbols = symbols;
        v.symbol_count = symbol_count;
        v.first = -1;
        v.count = 0;
        for (int i = 0; symbols && i < symbol_count; ++i) {
            const uint8_t* s = symbols + i * 0x18;
            if (s[4] != 1) continue;                      // a variable
            const char* name = *reinterpret_cast<const char* const*>(s);
            if (!name || std::strcmp(name, v.name) != 0) continue;
            v.first = *reinterpret_cast<const int*>(s + 0x0c);
            const int n = *reinterpret_cast<const int*>(s + 0x14);
            v.count = n > 0 ? n : 1;
            break;
        }
    }
    const sv::Value* stack = at<sv::Value*>(script, 0x0c);
    if (!stack || v.first < 0 || v.first + v.count > at<int>(script, 0x04)) return nullptr;
    count = v.count;
    return stack + v.first;
}

struct Later {
    int nvid;
    uint32_t at;   // the game time (GetTime()) the runner puts it into the list
};

// The units the editor's runner puts into this factory's list later (FactoryTact: unlock_vid[i] into the
// factory within 30 px of unlock_x/y[i] once (GetTime() - time_game_total) / 1000 >= unlock_time[i], which
// it then sets to -1), in the order they come; none on a map without the runner or before its start.
std::vector<Later> later_units(uint8_t* depot) {
    static Variable start{"time_game_total"}, xs{"unlock_x"}, ys{"unlock_y"}, vids{"unlock_vid"}, times{"unlock_time"};
    std::vector<Later> out;
    int n0 = 0, nx = 0, ny = 0, nv = 0, nt = 0;
    const sv::Value* t0 = script_variable(start, n0);
    const sv::Value* ux = script_variable(xs, nx);
    const sv::Value* uy = script_variable(ys, ny);
    const sv::Value* uv = script_variable(vids, nv);
    const sv::Value* ut = script_variable(times, nt);
    if (!t0 || !ux || !uy || !uv || !ut) return out;
    const int begin = sv::ToInt(*t0);
    if (begin == -1) return out;                        // InitDefault has not run yet
    const int count = at<int>(depot, 0x94);
    const short* list = at<short*>(depot, 0x9c);
    const float fx = at<float>(depot, 0x30), fy = at<float>(depot, 0x34);
    const int n = (std::min)({nx, ny, nv, nt});
    for (int i = 0; i < n; ++i) {
        const int nvid = sv::ToInt(uv[i]), time = sv::ToInt(ut[i]);
        if (nvid <= 0 || time < 0) continue;
        const float dx = fx - static_cast<float>(sv::ToInt(ux[i])), dy = fy - static_cast<float>(sv::ToInt(uy[i]));
        if (dx * dx + dy * dy > static_cast<float>(UNLOCK_RADIUS * UNLOCK_RADIUS)) continue;
        uint8_t* vid = vid_by_number(nvid);
        if (!vid || at<int>(vid, 4) == 0) continue;
        bool known = false;
        for (int k = 0; list && k < count && !known; ++k) known = list[k] == nvid;
        const uint32_t when = static_cast<uint32_t>(begin) + static_cast<uint32_t>(time) * 1000u;
        for (Later& l : out)
            if (l.nvid == nvid) {
                known = true;
                if (when < l.at) l.at = when;
            }
        if (!known) out.push_back({nvid, when});
    }
    std::stable_sort(out.begin(), out.end(), [](const Later& a, const Later& b) { return a.at < b.at; });
    return out;
}

// The unit's limit for the player's army as Player_CanBuild counts it: `used` the army's units of the VID
// on the map and the VID in the queues of the army's own factories (the engine counted army 0's for every
// army, unit_limit.cpp), against the army's limit (Vid.maxUnitArmy) or the total one (Vid.maxUnit, every
// army's units); with both, the one with fewer left. False when the VID has neither.
bool unit_limit(void* player, uint8_t* vid, int& used, int& max) {
    const int army = at<int>(player, 0x0c) & 3;
    const int per_army = at<int>(vid, 0x348 + 4 * army), total = at<int>(vid, 0x344);
    if (per_army < 0 && total < 0) return false;
    const int nvid = at<int>(vid, 4);
    int queued = 0;
    if (uint8_t* map = *reinterpret_cast<uint8_t**>(G_OBJECT_MAP)) {
        uint8_t** units = at<uint8_t**>(map, 0x40);
        for (int i = at<int>(map, 0x38) - 1; units && i >= 0; --i) {
            uint8_t* o = units[i];
            if (!o || at<int>(at<uint8_t*>(o, 0x1c), 0x10) != B_DEPO || static_cast<int>((at<uint32_t>(o, 0x28) >> 10) & 3) != army) continue;
            const int in_queue = at<int>(o, 0x494);
            const uint16_t* queue = reinterpret_cast<const uint16_t*>(o + 0xa4);
            for (int k = 0; k < 10 && k < in_queue; ++k) queued += queue[k] == nvid;
        }
    }
    const int mine = at<int>(vid, 0x358 + 4 * army) + queued;
    const int all = at<int>(vid, 0x358) + at<int>(vid, 0x35c) + at<int>(vid, 0x360) + at<int>(vid, 0x364) + queued;
    if (per_army >= 0 && (total < 0 || per_army - mine <= total - all)) {
        used = mine;
        max = per_army;
    } else {
        used = all;
        max = total;
    }
    return true;
}

// One unit of the panel: its icon and our text in the icon's bottom-left corner (the counter or the time).
struct Slot {
    int nvid = 0;
    bool later = false;     // not in the list yet
    uint32_t at = 0;        // later: when it comes
    uint8_t* icon = nullptr;
    uint8_t* note = nullptr;
    std::vector<uint8_t*> outline;   // the note's dark copies round it (none without the dark font)
    std::string text;       // the note's text now
    bool limited = false;   // a limit: `used` of `max`
    int used = 0, max = 0;
};

struct Menu {
    void* player = nullptr;
    uint8_t* depot = nullptr;
    std::vector<short> list;   // the depot's list the panel was made from
    std::vector<int> later;    // the later units it shows
    std::vector<Slot> slots;
    int bar = 0;               // the bar's objects with the panel
    uint8_t* first_icon = nullptr;
    // a list longer than the panel's 20 cells (582): the page's first unit, the units shown and of the list, the
    // icons of the page's cells (nullptr none: 0-9 the engine's row, 10-19 ours), the arrows (nullptr: no page that way)
    int offset = 0;
    int shown = 0, listed = 0;
    uint8_t* cells[2 * ROW] = {};
    uint8_t* arrows[2] = {};
    float band_width = 0;   // the band's, arrow to arrow (the mark between them): over_list_area's box of it
};

Menu g_menu;

// The page of the factory list shown (type_list.h): a view only, of the factory whose panel was made last - another
// factory, or a level ended, starts at the first page.
constexpr int PER_PAGE = 2 * ROW;
uint8_t* g_paged_depot = nullptr;
TypePages g_pages;

// The palette's page arrows (editor_panel.cpp VID_PREVIOUS / VID_NEXT, 63 x 22, bigger copies at the interface's
// scale) and the objectives' font, which has every pack's capitals (the price's font, VID 8, has figures only)
constexpr int VID_PREVIOUS = 475, VID_NEXT = 476, VID_MARK_FONT = 14;
constexpr size_t V_SIZE_X = 0x1c, V_SIZE_Y = 0x20;   // a VID's box (a font's: the box each letter advances by)
constexpr float BAND_ABOVE = 2.0f;                   // the band's arrows this far above the upper row

// An object of the bar made of `vid` at dx, dy (the view's) from `by`, with its depth; added to the bar's list.
uint8_t* add_near(void* player, uint8_t* by, uint8_t* vid, float dx, float dy) {
    if (!vid || !by) return nullptr;
    auto create = reinterpret_cast<CreateObject_t>(at<void**>(world(), 0)[0x20 / 4]);
    const float x = at<float>(by, 0x30) - at<float>(world(), WORLD_CAMERA_X);
    const float y = at<float>(by, 0x34) - at<float>(world(), WORLD_CAMERA_X + 4);
    uint8_t* object = create(world(), nullptr, vid, x + dx, y + dy, at<float>(by, 0x38), 0, nullptr);
    if (object)
        reinterpret_cast<ObjectListAdd_t>(OBJECTLIST_ADD)(static_cast<uint8_t*>(player) + 0x14, nullptr, object);
    return object;
}

// The band of the pages (type_list.h list_band, 639): "<<< 21-32 OF 32 >>>" above the upper row, ending at the rows'
// right end - on the map above the panel, where nothing of the interface is; each arrow only when there is a page
// that way. (582 had the arrows beside the rows and the mark above the first cell.)
void add_pages(void* player, Menu& m, int second) {
    const int s = interface_scale();
    uint8_t** items = bar_items(player);
    uint8_t* right = items[FIRST_ICON + ROW - 1];
    uint8_t* upper = second >= 0 ? items[second] : items[FIRST_ICON];
    if (!right || !upper) return;
    const float half = ROW_HEIGHT * s / 2.0f;
    const std::string mark = type_list_mark(g_pages, m.shown, PER_PAGE);
    // a text advances by its original font's box, s times as far at the interface's scale (docs/dev/editor-ui.md)
    uint8_t* font = vid_by_number(VID_MARK_FONT);
    const float box_w = font ? at<float>(font, V_SIZE_X) : 8.0f, box_h = font ? at<float>(font, V_SIZE_Y) : 13.0f;
    const ListBand band = list_band(half, static_cast<float>(mark.size()) * box_w * s, static_cast<float>(s));
    m.band_width = half - band.left;
    // from the right cell's middle: the upper row's top, the band's middle above it, the mark's top
    const float top = at<float>(upper, 0x34) - at<float>(right, 0x34) - half;
    const float middle = top - (BAND_ABOVE + LIST_ARROW_H / 2.0f) * s;
    if (g_pages.previous(m.shown, PER_PAGE))
        m.arrows[0] = add_near(player, right, interface_vid(VID_PREVIOUS, s), band.previous, middle);
    if (g_pages.next(m.shown, PER_PAGE))
        m.arrows[1] = add_near(player, right, interface_vid(VID_NEXT, s), band.next, middle);
    if (uint8_t* text = add_near(player, right, interface_vid(VID_MARK_FONT, s), band.mark, middle - box_h * s / 2.0f)) {
        act(text, ACT_SET_BEHAVE, at<int>(items[FIRST_PRICE], 0x7c));
        set_text(text, mark.c_str());
    }
}

// A text of the bar at x, y (the view's) in `font`, with the depth and behaviour of the price.
uint8_t* add_text(void* player, uint8_t* price, void* font, float x, float y) {
    auto create = reinterpret_cast<CreateObject_t>(at<void**>(world(), 0)[0x20 / 4]);
    uint8_t* text = create(world(), nullptr, font, x, y, at<float>(price, 0x38), 0, nullptr);
    if (!text) return nullptr;
    reinterpret_cast<ObjectListAdd_t>(OBJECTLIST_ADD)(static_cast<uint8_t*>(player) + 0x14, nullptr, text);
    act(text, ACT_SET_BEHAVE, at<int>(price, 0x7c));
    set_text(text, "");
    return text;
}

// The dark copy of the price's font (VID 8, or its bigger copy of the interface's scale - Player_SetPanel makes
// the list with it) and the scale it was made for; nullptr without one.
uint8_t* shadow_font(void* font, int& scale) {
    for (int s = 1; s <= 3; ++s)
        if (font == interface_vid(8, s)) {
            scale = s;
            return vid_by_number(SHADOW_FONT + s - 1);
        }
    return nullptr;
}

// Our text in an icon's bottom-left corner: the font, depth and alignment of its price (top left, at the
// icon's left edge) on the line of its key (bottom right), so it follows the interface's scale as they do.
// Round it a dark outline - eight dark copies one font pixel away in each direction, made after it, which the
// bar draws under it (a bar object added later is drawn earlier): the corner stands on the unit's picture,
// where the white text alone was hard to read on its light parts (the price and the key stand on the icon's
// dark ground and stay as the game draws them).
uint8_t* add_note(void* player, uint8_t* price, uint8_t* label, std::vector<uint8_t*>& outline) {
    const float x = at<float>(price, 0x30) - at<float>(world(), WORLD_CAMERA_X);
    const float y = at<float>(label, 0x34) - at<float>(label, 0x38) - at<float>(world(), WORLD_CAMERA_X + 4) +
                    at<float>(price, 0x38);
    void* font = at<void*>(price, 0x1c);
    uint8_t* note = add_text(player, price, font, x, y);
    int scale = 1;
    outline.clear();
    if (uint8_t* dark = note ? shadow_font(font, scale) : nullptr)
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (dx || dy)
                    if (uint8_t* o = add_text(player, price, dark, x + static_cast<float>(dx * scale), y + static_cast<float>(dy * scale)))
                        outline.push_back(o);
    return note;
}

bool menu_valid(void* player) {
    return player && g_menu.player == player && panel_of(player) == PANEL_DEPOT_LIST && bar_count(player) == g_menu.bar &&
           at<uint8_t*>(player, 0x10) == g_menu.depot && bar_items(player)[FIRST_ICON] == g_menu.first_icon;
}

// Every unit's army, counter or time as the panel would show them now (the army by Player_SetPanel's own
// test, Player_CanBuild).
void refresh_menu(void* player) {
    const uint32_t now = game_ms();
    for (Slot& s : g_menu.slots) {
        uint8_t* vid = vid_by_number(s.nvid);
        if (!vid || at<int>(vid, 4) == 0) continue;
        char text[32] = "";
        int army = 2;
        s.limited = false;
        if (s.later) {
            const int left = static_cast<int>(s.at - now);
            const int seconds = left > 0 ? (left + 999) / 1000 : 0;
            std::snprintf(text, sizeof text, "%d:%02d", seconds / 60, seconds % 60);
        } else {
            army = reinterpret_cast<CanBuild_t>(PLAYER_CAN_BUILD)(local_player(player), nullptr, vid) ? 3 : 2;
            s.limited = unit_limit(local_player(player), vid, s.used, s.max);
            if (s.limited) std::snprintf(text, sizeof text, "%d/%d", s.used, s.max);
        }
        if (s.icon && army_of(s.icon) != army) reinterpret_cast<SetInt_t>(OBJECT_SET_ARMY)(s.icon, nullptr, army);
        if (s.note && s.text != text) {
            set_text(s.note, text);
            for (uint8_t* o : s.outline) set_text(o, text);
            s.text = text;
        }
    }
}

// After Player_SetPanel made the factory's list: the later units in the engine's empty slots, the second
// row, the corners' texts.
void make_menu(void* player) {
    if (panel_of(player) != PANEL_DEPOT_LIST || bar_count(player) != PANEL_OBJECTS) return;
    uint8_t* depot = at<uint8_t*>(player, 0x10);
    if (!depot || at<int>(at<uint8_t*>(depot, 0x1c), 0x10) != B_DEPO) return;
    if (at<uint8_t*>(bar_items(player)[FIRST_ICON], 0x1c) != interface_vid(455, interface_scale()) ||
        at<uint8_t*>(bar_items(player)[STRIP], 0x1c) != interface_vid(497, interface_scale()))
        return;   // not the bar this code knows
    const int count = at<int>(depot, 0x94);             // Unit.items (ShortList)
    const short* list = at<short*>(depot, 0x9c);
    Shown shown;
    for (int i = 0; list && i < count; ++i) shown.units.push_back(list[i]);
    shown.listed = static_cast<int>(shown.units.size());
    const std::vector<Later> later = later_units(depot);
    for (const Later& l : later) shown.units.push_back(l.nvid);
    const int total = static_cast<int>(shown.units.size());

    // a list longer than the 20 cells: the page (582); one that fits shows from its first unit, as before
    if (depot != g_paged_depot) g_pages = TypePages();
    g_paged_depot = depot;
    g_pages.clamp(total, PER_PAGE);
    const int offset = g_pages.first(PER_PAGE);

    if (offset > 0) {
        fill_first_row(player, shown, offset);
    } else {
        // the later units of the first row in the engine's empty slots, drawn by the engine's own code (the
        // icon's frame, the price), greyed; no key
        for (int e = shown.listed; e < ROW && e < total; ++e) {
            uint8_t* vid = vid_by_number(shown.units[e]);
            if (reinterpret_cast<DrawUnitIcon_t>(DRAW_UNIT_ICON)(player, nullptr, e, vid) == 0)
                reinterpret_cast<SetInt_t>(OBJECT_SET_ARMY)(bar_items(player)[FIRST_ICON + e], nullptr, 2);
        }
    }
    const int second = add_second_row(player, shown, offset);
    if (total > ROW && second < 0) return;

    Menu m;
    m.player = player;
    m.depot = depot;
    m.offset = offset;
    m.shown = total;
    m.listed = shown.listed;
    if (list) m.list.assign(list, list + count);
    for (const Later& l : later) m.later.push_back(l.nvid);
    for (int cell = 0; cell < PER_PAGE && offset + cell < total; ++cell) {
        uint8_t** items = bar_items(player);
        const int e = offset + cell;
        const bool first_row = cell < ROW;
        Slot s;
        s.nvid = shown.units[e];
        s.later = e >= shown.listed;
        s.at = s.later ? later[e - shown.listed].at : 0;
        s.icon = first_row ? items[FIRST_ICON + cell] : items[second + cell - ROW];
        uint8_t* price = first_row ? items[FIRST_PRICE + cell] : items[second + ROW + cell - ROW];
        uint8_t* label = first_row ? items[FIRST_LABEL + cell] : items[second + 2 * ROW + cell - ROW];
        s.note = add_note(player, price, label, s.outline);
        m.cells[cell] = s.icon;
        m.slots.push_back(s);
    }
    if (total > PER_PAGE) add_pages(player, m, second);
    m.bar = bar_count(player);
    m.first_icon = bar_items(player)[FIRST_ICON];
    g_menu = m;
    refresh_menu(player);
}

// The panel no longer shows the factory's list: a unit put into it (an unlock) or taken out, or a later
// unit no longer to come.
bool menu_stale() {
    uint8_t* depot = g_menu.depot;
    const int count = at<int>(depot, 0x94);
    const short* list = at<short*>(depot, 0x9c);
    if (count != static_cast<int>(g_menu.list.size())) return true;
    for (int i = 0; list && i < count; ++i)
        if (list[i] != g_menu.list[i]) return true;
    const std::vector<Later> later = later_units(depot);
    if (later.size() != g_menu.later.size()) return true;
    for (size_t i = 0; i < later.size(); ++i)
        if (later[i].nvid != g_menu.later[i]) return true;
    return false;
}

// The panel's objects (bar objects from 80) s times as far from the first slot's type icon as the engine
// put them; the strip (VID 497, centred on the screen by the engine) only in height.
void scale_panel(void* player, int s) {
    const int count = bar_count(player);
    if (count <= FIRST_ICON) return;
    uint8_t** items = bar_items(player);
    uint8_t* anchor = items[FIRST_TYPE_ICON];
    const float ax = at<float>(anchor, 0x30), ay = at<float>(anchor, 0x34) - at<float>(anchor, 0x38);
    uint8_t* strip = interface_vid(497, s);
    for (int i = FIRST_ICON; i < count; ++i) {
        uint8_t* o = items[i];
        if (!o) continue;
        const float x = at<float>(o, 0x30), z = at<float>(o, 0x38), y = at<float>(o, 0x34) - z;
        const float nx = at<uint8_t*>(o, 0x1c) == strip ? x : ax + (x - ax) * s;
        const float ny = ay + (y - ay) * s;
        reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, nx, ny + z, z);
    }
}

// The marker under the flagman's slot (bar object 20, VID 456): Player_SetPanel hides it by moving it 1000 px
// left of where it stands, and Player_UpdateStateBar puts it under the flagman's slot (an absolute place) when
// there is one. A bar built afresh has it in the middle of the screen, so after one SetPanel it stands at
// width / 2 - 1000 - on a screen wider than about 1960 px that is on the screen: a white frame on the bar's left
// part (2560: x 280), shown or not by how many SetPanel calls came since the bar was built (BUGS.md F31). After
// every SetPanel a marker that is under no slot's type icon goes far off the screen.
void hide_marker(void* player) {
    if (bar_count(player) <= FIRST_TYPE_ICON + ROW - 1) return;
    uint8_t** items = bar_items(player);
    uint8_t* marker = items[MARKER];
    if (!marker) return;
    const float x = at<float>(marker, 0x30);
    for (int i = 0; i < ROW; ++i)
        if (items[FIRST_TYPE_ICON + i] && at<float>(items[FIRST_TYPE_ICON + i], 0x30) == x) return;
    const float off = at<float>(world(), WORLD_CAMERA_X) - 100000.0f;   // far left of the view, whatever the screen
    if (x > off) reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(marker, nullptr, off, at<float>(marker, 0x34), at<float>(marker, 0x38));
}

// The picked entry of a factory's queue (Player.queueEntry, +0x30, -1 none: the entry the panel's pause / up / down /
// remove act on, and which a unit of the list replaces while it is picked). In the original only a click on the
// queue (Player_HandlePanelAction) set it or put it back to none, so it outlived what it pointed at: a finished unit
// takes its entry out of the queue and moves the later ones up (Depo_ReleaseUnit) while the number stayed - the
// mark on the next unit, or past the queue; another factory selected kept it - its list then replaced that factory's
// entry of the number instead of adding, or (the number past its queue) played the click and did nothing; and
// Player_ReleaseLevel left it for the next level, the next mission, a restart, a saved game loaded. Now the mark
// follows its unit: when the factory finishes a unit before it, it moves up with it; when it finishes the picked
// unit itself, or the player is on another unit or none, or the number is past the queue, or the level ends,
// nothing is picked (and the queue's panel goes back to the list). The original's own rule stays: the same factory
// clicked again keeps its entry picked. Only this machine's interface: never a command, nothing of the
// simulation's state (a network match's hash has no Player+0x30).
constexpr int PLAYER_FLAGMAN = 0x10;
constexpr int PLAYER_QUEUE_ENTRY = 0x30;
constexpr int DEPO_COUNT = 0x494;   // Depo.queueCount
struct Picked {
    void* player = nullptr;
    uint8_t* factory = nullptr;   // the factory whose queue the entry is of
};
Picked g_picked[4];

int& queue_entry(void* player) { return at<int>(player, PLAYER_QUEUE_ENTRY); }
Picked* picked_of(void* player, bool make) {
    for (Picked& p : g_picked)
        if (p.player == player) return &p;
    if (make)
        for (Picked& p : g_picked)
            if (!p.player) { p.player = player; return &p; }
    return nullptr;
}
void drop_entry(void* player, const char* why) {
    int& entry = queue_entry(player);
    if (entry >= 0) patch::log("factory queue: the picked entry %d is no longer picked - %s", entry + 1, why);
    entry = -1;
    if (Picked* p = picked_of(player, false)) *p = Picked();
}
// before the panel acts on it: true when an entry was picked and no longer is
bool drop_stale_entry(void* player) {
    if (queue_entry(player) < 0) return false;
    uint8_t* flagman = at<uint8_t*>(player, PLAYER_FLAGMAN);
    const Picked* p = picked_of(player, false);
    if (!flagman || !p || p->factory != flagman) drop_entry(player, "another unit selected, or none");
    else if (queue_entry(player) >= at<int>(flagman, DEPO_COUNT)) drop_entry(player, "past the queue");
    else return false;
    return true;
}

// The factory's list seen from the page's first unit while the engine takes a click on a cell of the page (582): its
// count and items (Unit.items, +0x94 / +0x9c) moved on by `offset`, so that the cell's entry (cell + 1, the engine's
// own numbers) names the unit the cell shows - the engine then builds it (ACT_BUILD_UNIT with the unit's number: in a
// match the command names the type, mp.cpp) and makes the panel again (Player_SetPanel, which sees the whole list:
// set_panel puts it back meanwhile). Only for that call; nothing of it is in the map, a save or a match.
struct ListShift {
    uint8_t* depot = nullptr;
    int offset = 0;
    void move(int by) {
        at<int>(depot, 0x94) -= by;
        at<short*>(depot, 0x9c) += by;
    }
};
ListShift* g_shift = nullptr;

// Player_SetPanel while a click's list is moved on: the whole list meanwhile
struct WholeList {
    ListShift* shift = g_shift;
    WholeList() { if (shift) shift->move(-shift->offset); }
    ~WholeList() { if (shift) shift->move(shift->offset); }
    WholeList(const WholeList&) = delete;
    WholeList& operator=(const WholeList&) = delete;
};

void set_panel_laid_out(void* player, void* edx, int panel) {
    if (g_menu.player == player) g_menu = Menu();   // the engine takes the bar back to its 80 objects
    bar_order_restore(player);   // the slots' objects at their own places for any panel (bar_order.cpp)
    struct Order {   // and after it, in the unit bar, the factories drawn first
        void* p;
        ~Order() { bar_order_apply(p); }
    } order{player};
    const int wanted = panel & ~0x10;
    const bool list = wanted == PANEL_DEPOT_LIST || wanted == PANEL_DEPOT_QUEUE;
    match_bar_colours();   // a match's icons in the local army's colour, the picture made again for the panel
    // With no bar (hidden with TAB, a factory clicked) Player_SetPanel(2) builds the bar itself (Player vtable
    // slot 7, status_bar.cpp) and then the list in the same call: the scale is the one that bar will get.
    const int s = list && bar_count(player) == 0 ? interface_choose_scale() : interface_scale();
    if (s <= 1 || !list) {
        g_set_panel(player, edx, panel);
        if (s > 1) scale_panel(player, s);   // a panel that falls back to the unit bar adds nothing
        make_menu(player);
        hide_marker(player);
        return;
    }
    // the army colours onto the bigger copies first: when this call builds the bar (no bar yet, status_bar.cpp
    // show()), World.vids below names the copies and show() would read them as the originals
    interface_copy_colours(s);
    // the engine makes the list's objects from World.vids: the scale's bigger copies meanwhile
    uint8_t** vids = reinterpret_cast<uint8_t**>(world() + 0x294);
    constexpr int SWAPPED[] = {455, 497, 8};
    uint8_t* kept[3] = {};
    for (int i = 0; i < 3; ++i) {
        kept[i] = vids[SWAPPED[i]];
        if (uint8_t* big = interface_vid(SWAPPED[i], s)) vids[SWAPPED[i]] = big;
    }
    g_set_panel(player, edx, panel);
    for (int i = 0; i < 3; ++i) vids[SWAPPED[i]] = kept[i];
    scale_panel(player, s);
    make_menu(player);
    hide_marker(player);
}

// Player_SetPanel. Under a zoom the panel is laid out in the window's pixels, as the bar is (the engine centres
// the factory list's strip, VID 497, on the screen's width): zoom_view.cpp sets the screen to the window's for it.
void __fastcall set_panel(void* player, void* edx, int panel) {
    const DrawRandomScope presentation;   // the panel's objects take the drawing's random numbers (draw_random.h)
    const WholeList whole;                // a click's list moved on to its page: the whole list meanwhile
    void* token = zoom_view_layout_begin();
    set_panel_laid_out(player, edx, panel);
    zoom_view_layout_end(token);
}

// The panel made again at the page turned to, as a click makes it (update_state_bar: without the bit 0x10 meanwhile).
// The tests see the page and its clicks; a player's log stays quiet.
bool list_test() {
    static const bool test = [] {
        char value[8] = {};
        return GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1';
    }();
    return test;
}

void turn_page(void* player, int by) {
    if (!g_pages.turn(by, g_menu.shown, PER_PAGE)) return;
    if (list_test())
        patch::log("factory menu: page %d of %d (%s)", g_pages.page + 1, TypePages::count(g_menu.shown, PER_PAGE),
                   type_list_mark(g_pages, g_menu.shown, PER_PAGE).c_str());
    uint32_t& panel = at<uint32_t>(player, 0x2c);
    const uint32_t shown_for_panel = panel & 0x10;
    panel &= ~0x10u;
    reinterpret_cast<SetPanel_t>(SET_PANEL)(player, nullptr, PANEL_DEPOT_LIST);
    panel |= shown_for_panel;
}

// The object under the pointer is one of the factory panel's (bar objects from 80: its cells, strips, texts, arrows).
bool over_panel(void* player, uint8_t* hover) {
    uint8_t** items = bar_items(player);
    for (int i = FIRST_ICON; hover && i < bar_count(player); ++i)
        if (items[i] == hover) return true;
    return false;
}

// A box round some of the bar's objects as Menu_Update sees each (the VID's half sizes, its height above the ground).
struct ObjectsBox {
    float left = 1e9f, right = -1e9f, top = 1e9f, bottom = -1e9f;
    void take(uint8_t* o) {
        uint8_t* vid = o ? at<uint8_t*>(o, 0x1c) : nullptr;
        if (!vid) return;
        const float x = at<float>(o, 0x30), y = at<float>(o, 0x34) - at<float>(o, 0x38);
        left = (std::min)(left, x - at<float>(vid, 0x334));
        right = (std::max)(right, x + at<float>(vid, 0x334));
        top = (std::min)(top, y - at<float>(vid, 0x24) - at<float>(vid, 0x338));
        bottom = (std::max)(bottom, y + at<float>(vid, 0x338));
    }
    bool holds(float x, float y) const { return left < right && x >= left && x <= right && y > top && y < bottom; }
};

// The pointer (the mouse's map point) within the box round the page's cells - the seams between two cells and between
// the rows too, where the menu's hover is none: the wheel there is the list's as well - or within the band's box, its
// arrows and the mark between them (643: two boxes, not one round both - one would take the empty strip over the rows'
// whole width left of the band, where the wheel zooms the map).
bool over_list_area() {
    const float mx = at<float>(world(), 0x230 + 0x08), my = at<float>(world(), 0x230 + 0x0c);   // Mouse worldX / worldY
    ObjectsBox cells, band;
    for (uint8_t* c : g_menu.cells) cells.take(c);
    band.take(g_menu.arrows[0]);
    band.take(g_menu.arrows[1]);
    if (band.left < band.right) {   // from the arrow there is to the band's other end (each arrow only with a page that way)
        if (g_menu.arrows[1]) band.left = band.right - g_menu.band_width;
        else band.right = band.left + g_menu.band_width;
    }
    return cells.holds(mx, my) || band.holds(mx, my);
}

// The wheel over a longer list. The notches of a frame come in with its messages and the zoom reads them after the
// frame (zoom.cpp), when the menu's hover no longer names the panel; so the last Player_HandleInput says whether the
// pointer was over the panel of a longer list, the zoom gives such notches here (factory_list_wheel), and the next
// Player_HandleInput turns the page by them - in the game's step, as a click turns it.
bool g_input_over_list = false;
int g_wheel_pages = 0;   // pages to turn at the next input: > 0 on, < 0 back

void __fastcall handle_panel_action(void* player, void* edx, int object, int* index) {
    // the queue's panel of an entry that is gone (here, or its unit built - factory_queue_released): the list again,
    // and nothing of the old panel's click or key (its remove / pause / up / down would act on entry -1)
    const bool dropped = drop_stale_entry(player);
    if ((dropped || queue_entry(player) < 0) && panel_of(player) == PANEL_DEPOT_QUEUE) {
        reinterpret_cast<SetPanel_t>(SET_PANEL)(player, nullptr, PANEL_DEPOT_LIST);
        return;
    }
    g_factory_list_open = panel_of(player) == PANEL_DEPOT_LIST;   // the controls card's F1 (controls_card.cpp)
    ListShift shift;
    const int wheel_pages = g_wheel_pages;
    g_wheel_pages = 0;
    g_input_over_list = false;
    int turned = 0;   // the page turned by this input: -1 back, 1 on
    bool hovered_panel = false;   // the menu's hover an object of the panel (deleted when the page turns)
    if (index && panel_of(player) == PANEL_DEPOT_LIST && menu_valid(player)) {
        uint8_t** items = bar_items(player);
        uint8_t* hover = at<uint8_t*>(world(), 0x24c + 0x14);   // World.menu.hover
        const uint32_t click_flags = at<uint32_t>(world(), 0x24c + 0x10);
        const bool clicked = hover && (click_flags & 1);
        const bool paged = g_menu.shown > PER_PAGE;
        hovered_panel = over_panel(player, hover);
        g_input_over_list = paged && (hovered_panel || over_list_area());
        // a longer list: the wheel over the panel turns its page - towards the user on, away back - and the zoom takes
        // nothing of it; an arrow clicked turns it by one
        int& wheel = at<int>(world(), 0x230 + 0x04);   // Mouse+0x04, notches of this frame (when they came before)
        if (paged && (wheel_pages != 0 || (wheel != 0 && g_input_over_list))) {
            const int by = wheel_pages != 0 ? wheel_pages : -wheel;
            if (g_input_over_list) wheel = 0;
            turned = by < 0 ? -1 : 1;
            turn_page(player, by);
            *index = -1;   // the engine's call goes on with nothing to do (0 would be Esc's: the panel shut)
        } else if (paged && clicked && (hover == g_menu.arrows[0] || hover == g_menu.arrows[1])) {
            turned = hover == g_menu.arrows[0] ? -1 : 1;
            turn_page(player, turned);
            *index = -1;
        }
        int cell = -1;   // a click on a cell of the page: which
        for (int c = 0; clicked && !turned && menu_valid(player) && c < PER_PAGE && cell < 0; ++c)
            if (g_menu.cells[c] && g_menu.cells[c] == hover) cell = c;
        if (turned || *index == 0 || !menu_valid(player)) {
            // nothing more of the panel this frame
        } else if (paged && clicked && cell < 0 && *index > 0 && *index < 100) {
            // a click on a place of the row with no unit of this page (a later page shorter than 20): the engine counted
            // it as the list's place by the cell's x, which is no unit shown here - nothing is built
            *index = -1;
        } else if (cell >= 0) {
            // the unit the cell shows: refused when it is greyed (a later unit, a limit, the factory cannot build it),
            // and when the factory's list changed since the panel was made (a unit added or gone this step: the panel
            // is made again at the end of this frame, Player_UpdateStateBar) - the cell may show another unit than
            // the list's place it stands for
            if (army_of(g_menu.cells[cell]) != 3 || menu_stale()) return;   // not a role: the cell's look (3 lit, 2 greyed, 1 empty), as Player_SetPanel sets it
            if (g_menu.offset > 0) {   // the engine's numbers on the page's own list
                shift.depot = g_menu.depot;
                shift.offset = g_menu.offset;
            }
            *index = cell + 1;   // the second row's the engine read as queue slot 100 + c
        } else if (*index > 0 && *index < 100 && (*index > ROW || g_menu.offset > 0)) {
            // a key (F1-F12, [ and ]: the unit's place in the list + 1), where the engine reads the army of bar object
            // 79 + entry, which shows the unit only in the first row of the first page: Player_CanBuild's answer
            // instead, as the icon's army would be
            const int place = *index - 1;   // in the factory's list as it is now (UnitList_Find's answer)
            const short* list = at<short*>(g_menu.depot, 0x9c);
            uint8_t* vid = list && place < at<int>(g_menu.depot, 0x94) ? vid_by_number(list[place]) : nullptr;
            if (!vid || !reinterpret_cast<CanBuild_t>(PLAYER_CAN_BUILD)(local_player(player), nullptr, vid)) return;
            if (FIRST_ICON - 1 + *index >= bar_count(player)) return;
            uint8_t* read = items[FIRST_ICON - 1 + *index];
            if (army_of(read) == 2) reinterpret_cast<SetInt_t>(OBJECT_SET_ARMY)(read, nullptr, 3);   // refresh_menu sets it back
        }
    }
    if (shift.depot) {
        shift.move(shift.offset);
        g_shift = &shift;
    }
    factory_log_panel(1);   // a build asked for meanwhile is the panel's (factory_log.cpp)
    g_handle_panel_action(player, edx, object, index);
    factory_log_panel(-1);
    if (shift.depot) {
        g_shift = nullptr;
        shift.move(-shift.offset);
    }
    // a page turned: the panel made again deleted the object under the pointer, and Frame_Destruct left the menu's
    // hover empty - Player_HandleInput would take the arrow's click for a click on the map (and drop the factory);
    // the hover is the new panel's object at that place (the arrow of that side, or the first cell when that way
    // has no more pages) until Menu_Update finds it again next frame
    uint8_t*& hover_now = at<uint8_t*>(world(), 0x24c + 0x14);
    if (turned && list_test())
        patch::log("factory menu: turned %+d - hover %s, the panel's before %d, panel valid %d, buttons 0x%x", turned,
                   hover_now ? "an object" : "none", hovered_panel ? 1 : 0, menu_valid(player) ? 1 : 0,
                   at<uint32_t>(world(), 0x230));
    if (turned && !hover_now && menu_valid(player) && hovered_panel) {
        uint8_t* same = g_menu.arrows[turned < 0 ? 0 : 1];
        hover_now = same ? same : g_menu.cells[0];
        if (list_test()) patch::log("factory menu: the page's %s stays under the pointer (not a click on the map)",
                             same ? "arrow" : "first cell");
    }
    if (queue_entry(player) >= 0) {   // picked now: of the flagman's queue
        if (Picked* p = picked_of(player, true)) p->factory = at<uint8_t*>(player, PLAYER_FLAGMAN);
    } else if (Picked* p = picked_of(player, false)) {
        *p = Picked();
    }
}

// Player_ReleaseLevel (Level_Release for every player, and the editor when the level is held): nothing picked
using ReleaseLevel_t = void(__fastcall*)(void* player, void* edx);
ReleaseLevel_t g_release_level = nullptr;
void __fastcall release_level(void* player, void* edx) {
    drop_entry(player, "the level ends");
    g_paged_depot = nullptr;   // the next level's factories from their first page
    g_pages = TypePages();
    g_release_level(player, edx);
}

// Player_UpdateStateBar, every frame: the panel made again when the factory's list is another, and after
// the engine's update every unit's army and texts as they are now.
void __fastcall update_state_bar(void* player, void* edx, void* mouse) {
    if (menu_valid(player) && menu_stale()) {
        // Player_SetPanel(2) as a click calls it; without the bit "the bar shown for this panel" (0x10)
        // meanwhile, which only decides whether it plays the panel's click and hides such a bar
        uint32_t& panel = at<uint32_t>(player, 0x2c);
        const uint32_t shown_for_panel = panel & 0x10;
        panel &= ~0x10u;
        reinterpret_cast<SetPanel_t>(SET_PANEL)(player, nullptr, PANEL_DEPOT_LIST);
        panel |= shown_for_panel;
        patch::log("factory menu: the list of the factory at %.0f,%.0f changed while its panel was open - made again",
                   at<float>(at<uint8_t*>(player, 0x10), 0x30), at<float>(at<uint8_t*>(player, 0x10), 0x34));
    }
    g_update_state_bar(player, edx, mouse);
    bar_order_apply(player);   // the unit bar's factories drawn first (bar_order.cpp)
    if (menu_valid(player)) refresh_menu(player);
    match_bar_icons(bar_items(player), bar_count(player));   // the icons' own pictures (army_colours.cpp), where the scripts do not paint them
}

// World_GetMouseTipText: over a unit of the list with a limit or a time the tip, the unit's name
// ([MouseTips] MenuVid455Dir<frame>), says it too.
char** __fastcall mouse_tip_text(void* w, void* edx, char** out) {
    char** text = g_mouse_tip_text(w, edx, out);
    uint8_t* hover = at<uint8_t*>(world(), 0x24c + 0x14);   // World.menu.hover
    if (!text || !hover || !menu_valid(g_menu.player)) return text;
    if (hover == g_menu.arrows[0] || hover == g_menu.arrows[1]) {   // a page arrow of a longer list (582)
        char* value = const_cast<char*>(ui_text("TipListPages", "More of the list: the arrows, or the wheel over the list"));
        reinterpret_cast<StringAssign_t>(STRING_ASSIGN)(text, nullptr, &value);
        return text;
    }
    if (!*text) return text;
    for (const Slot& s : g_menu.slots) {
        if (s.icon != hover || (!s.later && !s.limited)) continue;
        const char* name = **text ? *text : ui_unit_name(s.nvid);
        const std::string tip =
            s.later ? ui_printf(ui_format("PlayFactoryUnlock", "%s - can be built in %s"), name ? name : "", s.text.c_str())
                    : ui_printf(ui_format("PlayFactoryLimit", "%s - at most %d on this map, %d built or queued"),
                                name ? name : "", s.max, s.used);
        char* value = const_cast<char*>(tip.c_str());
        reinterpret_cast<StringAssign_t>(STRING_ASSIGN)(text, nullptr, &value);
        break;
    }
    return text;
}

}  // namespace

// A unit's price in a factory - what the factory's panel shows under its icon: its build time in
// seconds or a mod's own price (factory_price.cpp), which the factory takes from the army's money (editor_mission.cpp:
// the runner's PlanPrice).
int unit_price(int nvid) {
    uint8_t* vid = vid_by_number(nvid);
    return vid_price(vid);
}

bool factory_list_open() { return g_factory_list_open; }

// zoom.cpp, after a frame: notches of a frame whose input had the pointer over the panel of a factory's longer list (582)
// turn its page at the next input (towards the user on) instead of zooming; true when taken.
bool factory_list_wheel(int notches) {
    if (!g_input_over_list || notches == 0) return false;
    g_wheel_pages -= notches;
    return true;
}

// factory_log.cpp: the factory finished the unit of its queue's entry `index` (0-based) and took it out - a picked
// entry after it moves up with its unit, the picked one itself is no longer picked
void factory_queue_released(uint8_t* factory, int index) {
    for (Picked& p : g_picked) {
        if (!p.player || p.factory != factory) continue;
        int& entry = queue_entry(p.player);
        if (entry == index) {
            drop_entry(p.player, "its unit is built");
        } else if (entry > index) {
            patch::log("factory queue: the picked entry %d moves up to %d with its unit (entry %d built)", entry + 1,
                       entry, index + 1);
            --entry;
        }
    }
}

void install_depot_rows() {
    // push -1 / push 0x473d38 / mov eax,fs:[0]
    const uint8_t set_panel_start[] = {0x6A, 0xFF, 0x68, 0x38, 0x3D, 0x47, 0x00,
                                       0x64, 0xA1, 0x00, 0x00, 0x00, 0x00};
    // push esi / mov esi,ecx / push edi / mov eax,[esi+0x2c]
    const uint8_t action_start[] = {0x56, 0x8B, 0xF1, 0x57, 0x8B, 0x46, 0x2C};
    // the clicks first: a second row whose clicks went to the queue would be worse than none
    g_handle_panel_action = reinterpret_cast<HandlePanelAction_t>(patch::hook(
        HANDLE_PANEL_ACTION, action_start, sizeof action_start,
        reinterpret_cast<void*>(&handle_panel_action), "Player_HandlePanelAction"));
    if (!g_handle_panel_action) return;
    g_set_panel = reinterpret_cast<SetPanel_t>(patch::hook(
        SET_PANEL, set_panel_start, sizeof set_panel_start, reinterpret_cast<void*>(&set_panel),
        "Player_SetPanel"));
    if (!g_set_panel) return;
    // mov eax,fs:[0] / push -1 / push 0x473d60
    const uint8_t update_start[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF, 0x68, 0x60, 0x3D, 0x47, 0x00};
    g_update_state_bar = reinterpret_cast<UpdateStateBar_t>(patch::hook(
        UPDATE_STATE_BAR, update_start, sizeof update_start, reinterpret_cast<void*>(&update_state_bar),
        "Player_UpdateStateBar"));
    // push ebx / push esi / push edi / mov edi,ecx
    const uint8_t release_level_start[] = {0x53, 0x56, 0x57, 0x8B, 0xF9};
    g_release_level = reinterpret_cast<ReleaseLevel_t>(patch::hook(
        RELEASE_LEVEL, release_level_start, sizeof release_level_start, reinterpret_cast<void*>(&release_level),
        "Player_ReleaseLevel"));
    // push -1 / push 0x473237 / mov eax,fs:[0]
    const uint8_t tip_start[] = {0x6A, 0xFF, 0x68, 0x37, 0x32, 0x47, 0x00, 0x64, 0xA1, 0x00, 0x00, 0x00, 0x00};
    g_mouse_tip_text = reinterpret_cast<MouseTipText_t>(patch::hook(
        MOUSE_TIP_TEXT, tip_start, sizeof tip_start, reinterpret_cast<void*>(&mouse_tip_text),
        "World_GetMouseTipText"));
}
