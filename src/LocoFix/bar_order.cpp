// The unit bar's factories on the left (changes.md 581, GitHub issue #23 point 7): drawing only.
//
// The bar's ten slots (Player.barUnits, +0x358) are filled by Player_AddBarUnit (0x4309a0, Player vtable slot 10): a
// factory goes to slot 0 when it is free, anything else - and a factory when slot 0 is taken - to the first free slot
// of 1-9. Its callers reach it through the vtable: Depo_Action (0x404720) when a factory is made or loaded (acts 0x51,
// 200) and when its army changes (act 0x61, a capture), Train_Update (0x40b4d0) for a new locomotive. So a factory
// captured during play gets the first free slot after the trains, and none on a full bar. The digit drawn on a slot is
// the slot's own number, and it is the key that selects it (Player_HandleHotkey: 0-9 make barUnits[digit] the flagman,
// Ctrl+1..9 puts the flagman there - Player_SetBarSlot, a command in a match).
//
// Here only where the slots are DRAWN changes, in the unit bar (panel 0): the factories (spriteClass B_DEPO, the
// stations too) first in the order of their slots, then the other units in theirs, then the empty slots. Each slot's
// seven objects move together by x alone - its digit (object i, whose frame Player_UpdateStateBar sets from i), its
// text (10 + i), its type icon (23 + i), its build, hp, ammo and behaviour lines (33, 43, 53, 63 + i) - so every drawn
// place keeps its own digit, and the key that selects it is the one it always was. Nothing of barUnits, Unit.slotNumber,
// the units or the random numbers is read or written but what is drawn; the objects are the interface's (World.menu),
// which the frame hash leaves out (recorder.cpp) and a level never saves.
//
// The other panels - the cars of the flagman train (1), a factory's list and queue (2, 5) - use the same objects in
// their own order, and the factory list is laid out from the first icon's place: before Player_SetPanel runs, every
// object goes back to its own place (bar_order_restore), and after it and after each Player_UpdateStateBar the unit
// bar's order is laid again (bar_order_apply; both in depot_rows.cpp's hooks). A bar built again (the Esc menu, TAB, a
// zoom, the interface's scale) has new objects at their own places: status_bar.cpp forgets the old ones
// (bar_order_forget). The move is the difference between two icons' own x, so any screen and scale move alike.
//
// A click on a slot (interface_scale.cpp slot_entry) takes the slot from the clicked icon itself in the unit bar
// (bar_order_slot_of), so the click selects what the drawn place shows - the engine divides only for a type icon (VID
// 455 under the cursor, Player_HandleInput), so a digit, a text or a line under the cursor gives no slot, as before. The marker
// under the flagman (item 20): Player_UpdateStateBar puts it at the x of the flagman slot's icon OBJECT (items[23 + i]),
// so after a move it follows the drawn place by itself; only the move itself puts it there at once.
#include "patch.h"
#include <cstdio>

namespace {

constexpr uintptr_t OBJECT_MOVE_TO = 0x446640;
constexpr int PLAYER_FLAGMAN = 0x10, BAR_COUNT = 0x18, BAR_ITEMS = 0x20, PLAYER_PANEL = 0x2c, BAR_UNITS = 0x358;
constexpr int O_VID = 0x1c, O_X = 0x30, O_Y = 0x34, O_Z = 0x38, V_CLASS = 0x10;
constexpr int B_DEPO = 0x18;
constexpr int SLOTS = 10;
constexpr int MARKER = 20, FIRST_ICON = 23;
constexpr int GROUP[] = {0, 10, 23, 33, 43, 53, 63};   // a slot's objects: + its number
constexpr int NEEDED = 73;                            // the bar's objects up to the behaviour lines

using MoveTo_t = void(__fastcall*)(void* object, void* edx, float x, float y, float z);

template <typename T> T& at(void* p, int offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

struct Laid {
    void* player = nullptr;
    void* icon = nullptr;      // the first slot's icon when they were moved: a bar built again has other objects
    float dx[SLOTS] = {};      // how far each slot's objects were moved
    int drawn[SLOTS] = {};     // the drawn place of each slot
    bool moved = false;
};
Laid g_laid[4];   // one per Player of the level: all forgotten as a level loads (bar_order_level_loading)
int g_logged = 0;  // the log's lines of this level

Laid* laid_of(void* player, bool make) {
    for (Laid& l : g_laid) if (l.player == player) return &l;
    if (!make) return nullptr;
    for (Laid& l : g_laid) if (!l.player) { l.player = player; return &l; }
    return nullptr;
}

void move_by(uint8_t* o, float dx) {
    if (!o || dx == 0.0f) return;
    reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(o, nullptr, at<float>(o, O_X) + dx, at<float>(o, O_Y), at<float>(o, O_Z));
}

bool usable(void* player) { return player && at<int>(player, BAR_COUNT) >= NEEDED && at<uint8_t**>(player, BAR_ITEMS); }

void* first_icon(void* player) { return at<uint8_t**>(player, BAR_ITEMS)[FIRST_ICON]; }

// the moved objects back by as much; objects that are not the moved ones (a bar built again) are left as they are
void put_back(void* player, Laid& l) {
    if (l.moved && usable(player) && first_icon(player) == l.icon) {
        uint8_t** items = at<uint8_t**>(player, BAR_ITEMS);
        for (int i = 0; i < SLOTS; ++i)
            for (int g : GROUP) move_by(items[g + i], -l.dx[i]);
    }
    l = Laid();
    l.player = player;
}

}  // namespace

// frame_limit.cpp, as a level loads (a restart, the next mission, the menu, the editor's Run the level): the old level's
// Players and their bar objects are freed with it, without a hide() for each - every record is forgotten, so none
// keeps a dead Player, a new Player made at an old address finds no record, and the four never run out
void bar_order_level_loading() {
    for (Laid& l : g_laid) l = Laid();
    g_logged = 0;
}

// status_bar.cpp: the bar's objects were made anew, or given up - nothing of theirs is moved any more
void bar_order_forget(void* player) {
    if (Laid* l = laid_of(player, false)) *l = Laid();
}

// depot_rows.cpp, before Player_SetPanel: every slot's objects at their own places
void bar_order_restore(void* player) {
    if (Laid* l = laid_of(player, false)) put_back(player, *l);
}

// depot_rows.cpp, after Player_SetPanel and after Player_UpdateStateBar: in the unit bar the factories drawn first
void bar_order_apply(void* player) {
    if (!usable(player)) return;
    if ((at<int>(player, PLAYER_PANEL) & ~0x10) != 0) {
        bar_order_restore(player);
        return;
    }
    uint8_t** units = reinterpret_cast<uint8_t**>(static_cast<uint8_t*>(player) + BAR_UNITS);
    int order[SLOTS], n = 0;
    auto factory = [&](int i) {
        uint8_t* v = units[i] ? at<uint8_t*>(units[i], O_VID) : nullptr;
        return v && at<int>(v, V_CLASS) == B_DEPO;
    };
    for (int i = 0; i < SLOTS; ++i) if (factory(i)) order[n++] = i;
    for (int i = 0; i < SLOTS; ++i) if (units[i] && !factory(i)) order[n++] = i;
    for (int i = 0; i < SLOTS; ++i) if (!units[i]) order[n++] = i;
    int drawn[SLOTS];
    bool identity = true;
    for (int p = 0; p < SLOTS; ++p) {
        drawn[order[p]] = p;
        if (order[p] != p) identity = false;
    }
    Laid* l = laid_of(player, !identity);
    if (!l) return;   // nothing moved and nothing to move
    if (l->moved && first_icon(player) != l->icon) {   // a bar built again: its objects are at their own places
        *l = Laid();
        l->player = player;
    }
    bool same = l->moved || identity;
    for (int i = 0; i < SLOTS && same; ++i) same = (l->moved ? l->drawn[i] : i) == drawn[i];
    if (same) return;
    put_back(player, *l);
    if (identity) return;
    uint8_t** items = at<uint8_t**>(player, BAR_ITEMS);
    float own[SLOTS];
    for (int i = 0; i < SLOTS; ++i) own[i] = items[FIRST_ICON + i] ? at<float>(items[FIRST_ICON + i], O_X) : 0.0f;
    for (int i = 0; i < SLOTS; ++i) {
        l->drawn[i] = drawn[i];
        l->dx[i] = own[drawn[i]] - own[i];
        for (int g : GROUP) move_by(items[g + i], l->dx[i]);
    }
    l->moved = true;
    l->icon = items[FIRST_ICON];
    // the marker under the flagman's slot: where its icon is drawn now (the engine put it at the icon's old place)
    uint8_t* flagman = at<uint8_t*>(player, PLAYER_FLAGMAN);
    uint8_t* marker = items[MARKER];
    for (int i = 0; i < SLOTS && flagman && marker; ++i)
        if (units[i] == flagman && items[FIRST_ICON + i])
            reinterpret_cast<MoveTo_t>(OBJECT_MOVE_TO)(marker, nullptr, at<float>(items[FIRST_ICON + i], O_X),
                                                       at<float>(marker, O_Y), at<float>(marker, O_Z));
    if (g_logged < 20) {
        ++g_logged;
        char text[64] = {};
        int k = 0;
        for (int p = 0; p < SLOTS; ++p) k += std::snprintf(text + k, sizeof text - k, p ? " %d" : "%d", order[p]);
        patch::log("state bar: the factories drawn first - slots drawn as %s", text);
    }
}

// interface_scale.cpp slot_entry: in the unit bar the slot of the clicked type icon itself, -1 when it is none of them
int bar_order_slot_of(void* player, void* hover) {
    if (!usable(player) || !hover || (at<int>(player, PLAYER_PANEL) & ~0x10) != 0) return -1;
    uint8_t** items = at<uint8_t**>(player, BAR_ITEMS);
    for (int i = 0; i < SLOTS; ++i)
        if (items[FIRST_ICON + i] == hover) return i;
    return -1;
}
