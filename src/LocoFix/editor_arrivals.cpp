// The Arrivals panel (editor mode): the trains that arrive on the map - the player's reinforcements,
// the enemy's waves, the neutrals' and the pirates' trains - from a rail point, usually on the
// hidden track past the edge of the map (DEVELOPERS.md "Editor mode", the arrivals; the data and
// the script: editor_mission.h / .cpp).
//
// The bar's entry 0, a click on an arrival's marker on the map, a reinforcement locomotive's panel
// and the Arrivals... button of Mission settings open it. It is one of the panels of
// editor_panel.cpp - the game's menu page (VID 484) in the menu device - and keeps the game's look:
// the menu font (VID 2), lit (VID 7) for what is set and what is under the mouse, the set choice
// underlined, the cars as the palette's icons (VID 944). Three screens:
//   the list    every arrival in plain words, two lines each (a click opens it); + NEW, COPY n,
//               DELETE n for the arrival opened last
//   an arrival  one thing a row: WHO, CARS (in the train's order; + CAR the Vehicles palette, TEMPLATE... the
//               authors' trains; a click picks a car: < > move it, + AFTER, REMOVE), ENTRY (PICK ON THE MAP), WHEN (at
//               the start, after n s, when the player has no train, when the player pays n - the last
//               two not before n s), REPEAT (once, n times, without end, every m s), THEN (every army: stays
//               - not the enemy -, drives to a point, patrols between two points, guards a point, attacks,
//               a target; the enemy's attack from the entry, guard and patrol are its AI's, the rest the
//               runner's), the row of its point (POINT(S), a guard's area, an attack's FROM, a target's
//               object), MESSAGE, and a line for a real problem with the button that mends it
//   templates   the authors' trains by name
// The arrow at the bottom left, Esc and the right button go a screen back (from the list they close
// the panel). Every change is one step of the editor's history (edit_commit_arrivals). A map whose
// script cannot run arrivals shows why; an older editor map is converted first (CONVERT: its
// authors' reinforcement becomes arrivals).
#include "patch.h"
#include "editor_mission.h"
#include "editor_rows.h"
#include "editor_text.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

// editor_edit.cpp
void edit_draw_picture(int nvid, int frame, float x, float y, int step);
void edit_texts_flush();   // the queued texts of the panel, under one lock
int edit_time_step();   // - + of a time: 10 s, with Shift 1 s
bool edit_shift_down();
void edit_commit_arrivals(const UiText& what, const ArrivalsState& before);
void edit_convert_arrivals();
bool edit_reinforcement_marker(int& x, int& y, int& z);
void edit_pick_arrival(int what);   // 1 the entry, 2 the task's point (a patrol's second next), 3 a target's object
void edit_pick_new_arrival();       // + NEW: the entry picked first, then arrivals_new_at
int edit_entry_state(int arrival);  // 0 on the map, 1 its entry line is there, 2 none yet, -1 no track there
void edit_add_entry_line(int arrival);
bool edit_entry_lights(int arrival, POINT& at);   // the pair of posts on the entry's way in
// editor_panel.cpp
void panel_frame(int picture_vid, const char* title);
void panel_picture(float& x, float& y);
void panel_open_vehicles_for_train(bool factory);
int palette_icon(int nvid);
bool palette_draw_icon(int nvid, float x, float y, int step);   // editor_panel.cpp: its icon, a mod's too
const char* object_name(int nvid);

namespace {

constexpr int STEP = PanelRows::STEP;
constexpr int VID_PICTURE = 484, VID_ICONS = 944, VID_FRAME = 456;
constexpr float LEFT = -182, LABEL = 88, ROW = PanelRows::ROW, ICON = 41;
constexpr float TOP = -70, BOTTOM = 98;    // the first and the last row under the title, clear of the button bar
constexpr float TITLE_ROW = -93, PROBLEM_ROW = -128;   // the title's line, the strip above it (an arrival's screen)
constexpr int WIDTH = 46;                  // characters a row
constexpr int MAX_CARS = 30;   // the scripts' train array (temp_array of TrainsTactDeclares.lgc, arr_cpp copies 30)
constexpr int LIST_PAGE = 5;   // arrivals a page of the list (two rows each), above the note and the buttons
constexpr int TEMPLATE_PAGE = 11;

enum class Screen { List, Arrival, Templates };
Screen g_screen = Screen::List;
int g_selected = 0, g_list_page = 0, g_template_page = 0;
int g_car = -1, g_first_car = 0;   // the train's chosen car (-1 none), the first one shown
int g_insert_at = -1;              // where the Vehicles palette's car goes in (-1: at the end)
bool g_new = false;                // the templates are the train of an arrival + NEW just made: a pick or a step
                                   // back goes to the list
float g_cw = 8, g_ch = 13;
float g_px = 0, g_py = 0;   // the picture's middle

PanelRows g_rows;   // the choices where the last frame drew them
// An arrival's screen with more rows than the panel holds (draw_arrival_screen): its rows of text closer together than
// ROW - g_row, their choices' and hints' bands with them -, and g_tight: EVERY on the row of WITHOUT END where it fits.
// ROW and false for every arrival that fits, so those look as before.
float g_row = ROW;
bool g_tight = false;

const char* const ARMY_KEYS[] = {"CtxOurs", "CtxEnemy", "CtxNeutral", "CtxPirates"};
const char* const ARMY_NAMES[] = {"OURS", "ENEMY", "NEUTRAL", "PIRATES"};

std::vector<Arrival>& list() { return mission_arrivals().list; }
bool valid() { return g_selected >= 0 && g_selected < static_cast<int>(list().size()); }

// ---- drawing a row ----

bool hover(float l, float t, float r, float b) { return g_rows.hover(l, t, r, b); }

float put(float x, float y, const std::string& text, bool current = false, std::function<void()> act = nullptr) {
    return g_rows.put(x, y, text, current, std::move(act));
}

std::string g_hold_tip;   // the strip's unit under the mouse, for the status line
// What each row does, for the status line (the row's label key, the tip's key and its English).
struct RowTip {
    const char *label, *key, *english;
};
const RowTip ROW_TIPS[] = {
    {"ArrWho", "TipArrWho", "Who: whose train arrives - ours, the enemy's, the neutrals' or the pirates'"},
    {"ArrEntryLabel", "TipArrEntry", "Entry: the rail point the train is made on - past the edge of the map, where a line that pushes brings it in"},
    {"ArrWhen", "TipArrWhen", "When: the first wave - at the start, after a time, when the player has no train or pays (- +: 10 s, with Shift 1 s)"},
    {"ArrRepeat", "TipArrRepeat", "Repeat: how many waves come and how long after the one before (- +: 10 s, with Shift 1 s)"},
    {"ArrThen", "TipArrThen", "Then: what the train does once it is made (the enemy's attack from the entry, guard and patrol are its AI's)"},
    {"ArrPoint", "TipArrPoint", "Point: the rail point of its task - PICK, then a click on the track"},
    {"ArrPoints", "TipArrPoints", "Points: the two ends of its patrol - PICK, then two clicks on the track"},
    {"ArrFromLabel", "TipArrFrom", "From: it attacks the nearest hostile train as soon as it is in, or once it has driven to a point"},
    {"CtxTarget", "TipArrTarget", "Target: the unit or building it attacks - PICK, then a click on it"},
    {"PlanTrain", "TipPlanTrain", "Train: what the factory builds, by its cars (ours, the neutrals' and the pirates' with the price)"},
};
void row_tip(float y, const char* key) {
    for (const RowTip& t : ROW_TIPS)
        if (std::strcmp(t.label, key) == 0) g_rows.tip(g_px + LEFT - 4, y - g_row / 2, g_px + LEFT + WIDTH * g_cw, y + g_row / 2, ui_text(t.key, t.english));
}

float label(float y, const char* key, const char* english) {
    row_tip(y, key);
    put(g_px + LEFT, y, ui_text(key, english));
    return g_px + LEFT + LABEL;
}

float number(float x, float y, const std::string& shown, std::function<void(int)> by, const NumberInput& in = {}) {
    return g_rows.number(x, y, shown, std::move(by), in);
}

std::string seconds(int s) { return ui_printf("%d:%02d", s / 60, s % 60); }

// A text cut to the characters left of a row from x (`reserve` of them kept: a choice's brackets).
std::string fit(const std::string& text, float x, int reserve = 0) {
    const int room = static_cast<int>((g_px + LEFT + WIDTH * g_cw - x) / g_cw) - reserve;
    return room <= 0 ? std::string() : static_cast<int>(text.size()) <= room ? text : text.substr(0, room);
}

// ---- changes ----

// One change of the chosen arrival, one step of the history.
void change(const UiText& what, const std::function<void(Arrival&)>& f) {
    if (!valid()) return;
    const ArrivalsState before = mission_arrivals();
    f(list()[g_selected]);
    if (!(mission_arrivals() == before)) edit_commit_arrivals(what, before);
}

void change_all(const UiText& what, const std::function<void(ArrivalsState&)>& f) {
    const ArrivalsState before = mission_arrivals();
    f(mission_arrivals());
    if (!(mission_arrivals() == before)) edit_commit_arrivals(what, before);
}

// The map's car to bring leaves its cargo when destroyed (TRANSPORT's WHEN DESTROYED: IT LIES): arrivals may come for it.
bool cargo_on() { return mission_delivery().on && mission_delivery().drop; }

// The tasks an army's train can get, the same list for every army (the enemy does not stay): drive, patrol, guard a point,
// attack (from the entry or a point), a target, and the dropped cargo when the map has one. The enemy's attack from the
// entry, guard and patrol are its AI's as before, its others the runner's (arrival_fight_task).
std::vector<int> tasks_of(int army) {
    std::vector<int> t{TASK_DRIVE, TASK_PATROL, TASK_GUARD, TASK_ATTACK, TASK_TARGET};
    if (army != 1) t.insert(t.begin(), TASK_NONE);
    if (cargo_on()) t.push_back(TASK_TAKE);
    return t;
}

void set_army(Arrival& a, int army) {
    a.army = army;
    const std::vector<int> tasks = tasks_of(army);
    if (std::find(tasks.begin(), tasks.end(), a.task) == tasks.end()) a.task = army == 1 ? TASK_ATTACK : TASK_DRIVE;   // the enemy attacks, the others drive
    if (army > 1) a.message = false;
}

bool locomotive(int nvid) { return nvid == 5 || nvid == 10 || nvid == 97; }
bool needs_point(const Arrival& a) {
    return a.task == TASK_GUARD || a.task == TASK_PATROL || a.task == TASK_DRIVE || (a.task == TASK_ATTACK && a.from_point);
}

// ---- WHEN and REPEAT: the arrival's time and condition as one choice ----

enum class When { AtStart, After, NoTrain, Pays, Dropped, Level, Other };

When when_of(const Arrival& a) {
    if (a.cond == IF_NONE) return a.first > 0 ? When::After : When::AtStart;
    if (a.cond == IF_NO_TRAIN && !a.earlier) return When::NoTrain;
    if (a.cond == IF_MONEY && !a.earlier) return When::Pays;
    if (a.cond == IF_CARGO_DROPPED && !a.earlier) return When::Dropped;
    if (a.cond == IF_LEVEL && !a.earlier) return When::Level;   // 570: only from a level of the game up
    return When::Other;   // another condition of an older map: shown as it is
}

void set_when(Arrival& a, When w) {
    if (w == When::AtStart || w == When::After) {
        a.cond = IF_NONE;
        a.earlier = false;
        if (w == When::AtStart) a.first = 0;
        else if (a.first <= 0) a.first = 30;
    } else if (w == When::Dropped) {   // a wave each time the cargo is dropped, from the start
        if (a.cond != IF_CARGO_DROPPED) {
            a.first = 0;
            a.every = 0;
            a.times = 0;
        }
        a.cond = IF_CARGO_DROPPED;
        a.earlier = false;
    } else if (w == When::Level) {   // NORMAL first: "at least EASY" is every level, AT THE START
        if (a.cond != IF_LEVEL) a.cond_n = 2;
        a.cond = IF_LEVEL;
        a.earlier = false;
    } else {
        if (w == When::Pays && a.cond != IF_MONEY) a.cond_n = 300;
        a.cond = w == When::NoTrain ? IF_NO_TRAIN : IF_MONEY;
        a.earlier = false;
    }
}

// The entries of the map: the arrivals' rail points, numbered as they first come.
struct Entry {
    int x, y, z;
};
std::vector<Entry> entries() {
    std::vector<Entry> out;
    for (const Arrival& a : list())
        if (a.entry && std::none_of(out.begin(), out.end(), [&](const Entry& e) { return e.x == a.x && e.y == a.y; }))
            out.push_back({a.x, a.y, a.z});
    return out;
}

int entry_number(const Arrival& a) {
    const std::vector<Entry> e = entries();
    for (size_t i = 0; i < e.size(); ++i)
        if (a.entry && e[i].x == a.x && e[i].y == a.y) return static_cast<int>(i) + 1;
    return 0;
}

// The words of an arrival for the list: who and the train, then the entry, when and how often.
std::string train_words(const Arrival& a) {
    if (a.cars.empty()) return "";
    const char* name = object_name(a.cars[0]);
    const std::string first = name ? name : std::to_string(a.cars[0]);
    if (a.cars.size() == 1) return first;
    return ui_printf(ui_format("ArrListCars", "%s + CARS: %d"), first.c_str(), static_cast<int>(a.cars.size()) - 1);
}

std::string when_words(const Arrival& a) {
    std::string w;
    switch (when_of(a)) {
    case When::AtStart: w = ui_text("ArrAtStart", "AT THE START"); break;
    case When::After: w = ui_printf(ui_format("ArrListAfter", "AFTER %s"), seconds(a.first).c_str()); break;
    case When::NoTrain: w = ui_text("ArrListNoTrain", "WHEN THE PLAYER HAS NO TRAIN"); break;
    case When::Pays: w = ui_printf(ui_format("ArrListPays", "WHEN THE PLAYER PAYS %d"), a.cond_n); break;
    case When::Dropped: w = ui_text("ArrWhenDropped", "WHEN THE CARGO IS DROPPED"); break;
    case When::Level: w = ui_printf(ui_format("ArrListLevel", "WHEN THE LEVEL IS AT LEAST %s"), level_word(a.cond_n).c_str()); break;
    case When::Other: w = ui_text(mission_condition(a.cond).key, mission_condition(a.cond).english); break;
    }
    if (a.times == 1) return w + ", " + ui_text("ArrOnce", "ONCE");
    if (a.times == 0 && when_of(a) == When::Dropped && a.every == 0) return w + ", " + ui_text("ArrEachTime", "EACH TIME");
    const std::string every = seconds(a.every);
    if (a.times == 0) return w + ", " + ui_printf(ui_format("ArrListEndless", "WITHOUT END EVERY %s"), every.c_str());
    return w + ", " + ui_printf(ui_format("ArrListTimes", "%d TIMES EVERY %s"), a.times, every.c_str());
}

// ---- the problem of an arrival, with the button that mends it ----

struct Problem {
    std::string text, button;
    std::function<void()> act;
};

bool problem_of(const Arrival& a, int i, Problem& p) {
    const int state = a.entry ? edit_entry_state(i) : -1;
    if (!a.entry) {
        p = {ui_text("ArrProbEntry", "! NO ENTRY YET"), ui_text("ArrFixPickEntry", "PICK THE ENTRY"), [] { edit_pick_arrival(1); }};
    } else if (state < 0) {
        p = {ui_text("ArrProbTrack", "! NO TRACK AT THE ENTRY"), ui_text("ArrFixPickEntry", "PICK THE ENTRY"),
             [] { edit_pick_arrival(1); }};
    } else if (state == 2) {
        POINT at;
        if (edit_entry_lights(i, at))   // lights on the way in: the line goes to them
            p = {ui_text("ArrProbLine", "! NO ENTRY LINE"), ui_text("ArrFixLineLights", "LINE TO THE LIGHTS"), [] { edit_add_entry_line(g_selected); }};
        else
            p = {ui_text("ArrProbLights", "! NO LIGHTS AT THE ENTRY"), ui_text("ArrFixLights", "PUT LIGHTS"), [] { edit_add_entry_line(g_selected); }};
    } else if (std::none_of(a.cars.begin(), a.cars.end(), locomotive)) {   // anywhere in the train: it drives
        p = {ui_text("ArrProbLoco", "! NO LOCOMOTIVE IN THE TRAIN"), ui_text("ArrFixLoco", "ADD ONE"), [] {
                 change({"OpArrivalCar", "arrival train"}, [](Arrival& r) {
                     if (r.cars.size() < MAX_CARS) r.cars.push_back(5);
                 });
             }};
    } else if (needs_point(a) && !a.tx && !a.ty) {
        p = {ui_text("ArrProbPoint", "! NO POINT YET"), ui_text("ArrFixPick", "PICK IT"), [] { edit_pick_arrival(2); }};
    } else if (a.task == TASK_TARGET && !a.target) {
        p = {ui_text("ArrProbTarget", "! NO TARGET YET"), ui_text("ArrFixPick", "PICK IT"), [] { edit_pick_arrival(3); }};
    } else if (a.task == TASK_PATROL && !a.tx2 && !a.ty2) {
        p = {ui_text("ArrProbSecond", "! NO OTHER END YET"), ui_text("ArrFixPick", "PICK IT"), [] { edit_pick_arrival(2); }};
    } else if (a.army == 1 && a.times == 0 && when_of(a) != When::NoTrain && when_of(a) != When::Pays && when_of(a) != When::Dropped) {
        p = {ui_text("ArrProbEndless", "! WITHOUT END: THE MAP IS NOT WON"), ui_text("ArrFixTen", "10 TIMES"),
             [] { change({"OpArrivalTimes", "arrival waves"}, [](Arrival& r) { r.times = 10; }); }};
    } else if (a.task == TASK_NONE &&
               (a.times != 1 || std::count_if(list().begin(), list().end(), [&](const Arrival& o) { return o.entry && o.x == a.x && o.y == a.y; }) > 1)) {
        p = {ui_text("ArrProbStays", "! IT STAYS: THE NEXT ONES WAIT"), ui_text("ArrFixDrive", "DRIVE ON"), [] {
                 change({"OpArrivalTask", "arrival task"}, [](Arrival& r) { r.task = TASK_DRIVE; });
                 edit_pick_arrival(2);
             }};
    } else {
        return false;
    }
    return true;
}

// The limits of the game's AI, said once one is reached (TrainsTact.lgc).
std::string ai_limit() {
    int patrols, posts, start, queue;
    mission_ai_use(patrols, posts, start, queue);
    int enemy = start + queue;
    bool endless = false;
    for (const Arrival& r : list())
        if (r.army == 1 && !arrival_fight_task(r)) {   // the runner's fights take no place of the AI
            enemy += r.times;
            endless = endless || r.times == 0;
        }
    if (patrols > 10 || posts > 10) return ui_text("ArrWarnAi", "! OVER 10 PATROLS OR POSTS: THE REST ATTACK");
    if (enemy > 16 || endless) return ui_text("ArrWarnAi16", "! THE AI LEADS 16 TRAINS AT ONCE: MORE WAIT");
    return "";
}

// ---- the list ----

void open_arrival(int i) {
    g_selected = i;
    g_car = -1;
    g_first_car = 0;
    g_screen = Screen::Arrival;
}

void draw_list_screen() {
    const int n = static_cast<int>(list().size());
    const int pages = (std::max)(1, (n + LIST_PAGE - 1) / LIST_PAGE);
    g_list_page = (std::max)(0, (std::min)(g_list_page, pages - 1));
    float y = g_py + TOP;
    if (n == 0) put(g_px + LEFT, y, ui_text("ArrListEmpty", "NO ARRIVALS YET: + NEW MAKES ONE"));
    for (int i = g_list_page * LIST_PAGE; i < n && i < (g_list_page + 1) * LIST_PAGE; ++i) {
        const Arrival& a = list()[i];
        const bool chosen = i == g_selected;
        const float x = g_px + LEFT;
        std::string head = std::to_string(i + 1) + ". " + ui_text(ARMY_KEYS[a.army & 3], ARMY_NAMES[a.army & 3]) + ", ";
        head += a.entry ? ui_printf(ui_format("ArrListEntry", "ENTRY %d"), entry_number(a)) : ui_text("ArrListNoEntry", "NO ENTRY");
        if (a.entry && edit_entry_state(i) < 0) head += std::string(" ") + ui_text("ArrListNoTrack", "(NO TRACK: LEFT OUT)");
        head += ": " + train_words(a);
        // the two rows are one choice: lit together under the mouse
        const bool over = hover(x - 2, y - ROW / 2, x + WIDTH * g_cw, y + ROW * 1.5f);
        put(x, y, ui_clickable(fit(head, x, UI_CLICKABLE_EXTRA)), chosen || over);   // the choice's head row
        put(x + 3 * g_cw, y + ROW, fit(when_words(a), x + 3 * g_cw), chosen || over);
        g_rows.area(x - 2, y - ROW / 2, x + WIDTH * g_cw, y + ROW * 1.5f, [i] { open_arrival(i); });
        y += 2 * ROW;
    }
    // the script's start trains and the authors' reinforcement go on beside the arrivals; the AI's limits
    if (!mission_start().empty()) {
        put(g_px + LEFT, g_py + BOTTOM - ROW,
            fit(ui_printf(ui_format("ArrStartConvert", "+ %d START TRAINS OF THE SCRIPT: CONVERT"), static_cast<int>(mission_start().size())),
                g_px + LEFT, UI_CLICKABLE_EXTRA),
            false, [] { edit_convert_arrivals(); });
    } else if (mission_arrivals().waves > 0) {
        int ex, ey, ez;
        if (edit_reinforcement_marker(ex, ey, ez))
            put(g_px + LEFT, g_py + BOTTOM - ROW,
                fit(ui_text("ArrLegacyConvert", "+ THE AUTHORS' REINFORCEMENT: CONVERT"), g_px + LEFT, UI_CLICKABLE_EXTRA), false,
                [] { edit_convert_arrivals(); });
    } else {
        const std::string limit = ai_limit();
        if (!limit.empty()) put(g_px + LEFT, g_py + BOTTOM - ROW, limit);
    }
    // + NEW (its entry picked on the map first, then its train: arrivals_new_at), COPY n, DELETE n (the arrival
    // opened last), the pages
    float x = put(g_px + LEFT, g_py + BOTTOM, ui_text("ArrNew", "+ NEW"), false, [] { edit_pick_new_arrival(); });
    if (valid()) {
        x = put(x + g_cw, g_py + BOTTOM, ui_printf(ui_format("ArrCopyN", "COPY %d"), g_selected + 1), false, [] {
            change_all({"OpArrivalCopy", "copy arrival"}, [](ArrivalsState& s) {
                s.list.insert(s.list.begin() + g_selected + 1, s.list[g_selected]);
                ++g_selected;
            });
        });
        x = put(x + g_cw, g_py + BOTTOM, ui_printf(ui_format("ArrDeleteN", "DELETE %d"), g_selected + 1), false, [] {
            change_all({"OpArrivalDelete", "delete arrival"}, [](ArrivalsState& s) {
                s.list.erase(s.list.begin() + g_selected);
                g_selected = (std::max)(0, (std::min)(g_selected, static_cast<int>(s.list.size()) - 1));
            });
        });
    }
    if (pages > 1) {
        x = put(x + g_cw, g_py + BOTTOM, "<", false, [] { --g_list_page; });
        x = put(x, g_py + BOTTOM, ui_printf("%d/%d", g_list_page + 1, pages));
        put(x, g_py + BOTTOM, ">", false, [pages] { g_list_page = (std::min)(pages - 1, g_list_page + 1); });
    }
}

// ---- an arrival ----

// The x for a clickable choice of `text` on row y: where it stands, or - when it would run past the panel's
// right edge (the brackets made the rows longer) - the value column of the next row, y moving down with it.
float wrap(float x, float& y, const std::string& text) {
    const float right = g_px + LEFT + WIDTH * g_cw;
    if (x + (text.size() + UI_CLICKABLE_EXTRA) * g_cw <= right) return x;
    y += g_row;
    return g_px + LEFT + LABEL;
}

float draw_who(const Arrival& a, float y) {
    float x = label(y, "ArrWho", "WHO:");
    // the four armies on one row: from the value column, or a character after the label where they do not fit there
    // (German WER: [UNSERE] [FEIND] [NEUTRAL] [PIRATEN] took a second row, and a driving arrival's POINT: row fell
    // into the button bar)
    size_t chars = 0;
    for (int army = 0; army < 4; ++army) chars += std::strlen(ui_text(ARMY_KEYS[army], ARMY_NAMES[army])) + UI_CLICKABLE_EXTRA + 1;
    const float right = g_px + LEFT + WIDTH * g_cw, tight = g_px + LEFT + (std::strlen(ui_text("ArrWho", "WHO:")) + 1) * g_cw;
    if (x + (chars - 1) * g_cw > right && tight + (chars - 1) * g_cw <= right) x = tight;
    for (int army = 0; army < 4; ++army) {
        const std::string name = ui_text(ARMY_KEYS[army], ARMY_NAMES[army]);
        x = wrap(x, y, name);
        x = put(x, y, name, a.army == army,
                [army] { change({"OpArrivalArmy", "arrival army"}, [army](Arrival& r) { set_army(r, army); }); });
    }
    return y + g_row;
}

// The cars over three rows (editor_rows.cpp draw_train_cars): the train's [+ CAR] and [TEMPLATE...] on the left, the
// icons, the picked car's [<] n [>], [+ AFTER] and [REMOVE] on the right - all at once.
float draw_cars(const Arrival& a, float y) {
    TrainCars t;
    t.cars = a.cars;
    t.max_cars = MAX_CARS;
    t.car = &g_car;
    t.first = &g_first_car;
    t.change = [](const std::function<void(std::vector<int>&)>& f) {
        change({"OpArrivalCar", "arrival train"}, [&f](Arrival& r) { f(r.cars); });
    };
    t.palette = [](int at) {
        g_insert_at = at;
        panel_open_vehicles_for_train(false);
    };
    t.templates = [] {
        g_screen = Screen::Templates;
        g_template_page = 0;
    };
    return draw_train_cars(g_rows, g_px + LEFT, LABEL, g_px + LEFT + WIDTH * g_cw, y, t);
}

float draw_entry(const Arrival& a, float y) {
    float x = label(y, "ArrEntryLabel", "ENTRY:");
    if (a.entry) x = put(x, y, ui_printf(ui_format("ArrEntry", "%d (%d,%d)"), entry_number(a), a.x, a.y));
    x = put(x, y, ui_text("ArrPick", "PICK"), false, [] { edit_pick_arrival(1); });
    // the entry's line and lights: where the lights stand (the problem row says when there are none)
    POINT at;
    if (a.entry && edit_entry_state(g_selected) == 1 && edit_entry_lights(g_selected, at)) {
        const std::string lights = ui_printf(ui_format("ArrLights", "LIGHTS %d,%d"), at.x, at.y);
        if (fit(lights, x) == lights) put(x, y, lights);
    }
    return y + g_row;
}

// A time of the chosen arrival typed in place of its m:ss (changes.md 479): `field` within min.., one step of the history.
NumberInput typed_time(const char* name, int value, int min, int Arrival::*field, bool after = false) {
    return {name, value, min, ROW_SECONDS_MAX, true, [field, after](int v) {   // a day at most (changes.md 626)
                change({"OpArrivalWhen", "arrival time"}, [field, after, v](Arrival& r) {
                    if (after) set_when(r, When::After);
                    r.*field = v;
                });
            }};
}

float draw_when(const Arrival& a, float y) {
    const When w = when_of(a);
    auto pick = [](When to) {
        return [to] { change({"OpArrivalWhen", "arrival time"}, [to](Arrival& r) { set_when(r, to); }); };
    };
    float x = label(y, "ArrWhen", "WHEN:");
    x = put(x, y, ui_text("ArrAtStart", "AT THE START"), w == When::AtStart, pick(When::AtStart));
    x = put(x + g_cw, y, ui_text("ArrAfter", "AFTER"), w == When::After, pick(When::After));
    if (w == When::After || w == When::AtStart)
        number(x, y, seconds(a.first), [](int by) {
            change({"OpArrivalWhen", "arrival time"}, [by](Arrival& r) {
                set_when(r, When::After);
                r.first = (std::max)(10, step_capped(r.first, by * edit_time_step(), ROW_SECONDS_MAX));   // (626)
            });
        }, typed_time("arrival after", a.first, 10, &Arrival::first, true));
    y += g_row;
    const float vx = g_px + LEFT + LABEL;
    put(vx, y, ui_text("ArrWhenNoTrain", "WHEN THE PLAYER HAS NO TRAIN"), w == When::NoTrain, pick(When::NoTrain));
    y += g_row;
    x = put(vx, y, ui_text("ArrWhenPays", "WHEN THE PLAYER PAYS"), w == When::Pays, pick(When::Pays));
    if (w == When::Pays)
        number(x, y, std::to_string(a.cond_n), [](int by) {
            change({"OpArrivalWhen", "arrival time"}, [by](Arrival& r) { r.cond_n = (std::max)(50, step_capped(r.cond_n, by * (edit_shift_down() ? 1 : 10), ROW_MONEY_MAX)); });   // 10, Shift 1 (589; 50)
        }, {"arrival pays", a.cond_n, 50, ROW_MONEY_MAX, false, [](int v) {
                change({"OpArrivalWhen", "arrival time"}, [v](Arrival& r) { r.cond_n = v; });
            }});
    y += g_row;
    if (cargo_on() || w == When::Dropped) {   // the car to bring's cargo dropped: a wave a drop
        put(vx, y, ui_text("ArrWhenDropped", "WHEN THE CARGO IS DROPPED"), w == When::Dropped, pick(When::Dropped));
        y += g_row;
    }
    // 570: only on the game's level from NORMAL or HARD up (the missions' way: more on a harder level, never fewer)
    put(vx, y, ui_text("ArrWhenLevel", "WHEN THE LEVEL IS AT LEAST"), w == When::Level, pick(When::Level));
    y += g_row;
    if (w == When::Level) {
        x = vx + 3 * g_cw;
        for (int level = 2; level <= 3; ++level)
            x = put(x, y, level_word(level), a.cond_n == level,
                    [level] { change({"OpArrivalWhen", "arrival time"}, [level](Arrival& r) { r.cond_n = level; }); }) + g_cw;
        y += g_row;
    }
    if (w == When::Other) {   // a condition of an older map, as it is
        const Condition& c = mission_condition(a.cond);   // the conditions' one list (editor_mission.h)
        std::string text = ui_text(c.key, c.english);
        if (c.number) text += " " + std::to_string(a.cond_n);
        put(vx, y, fit(text, vx), true);
        y += g_row;
    }
    if (w != When::AtStart && w != When::After) {
        x = put(vx, y, ui_text("ArrNotBefore", "NOT BEFORE"));
        number(x, y, seconds(a.first), [](int by) {
            change({"OpArrivalWhen", "arrival time"}, [by](Arrival& r) { r.first = (std::max)(0, step_capped(r.first, by * edit_time_step(), ROW_SECONDS_MAX)); });
        }, typed_time("arrival not before", a.first, 0, &Arrival::first));
        y += g_row;
    }
    return y;
}

float draw_repeat(const Arrival& a, float y) {
    float x = label(y, "ArrRepeat", "REPEAT:");
    x = put(x, y, ui_text("ArrOnce", "ONCE"), a.times == 1,
            [] { change({"OpArrivalTimes", "arrival waves"}, [](Arrival& r) { r.times = 1; }); });
    auto repeat = [](Arrival& r) {
        if (r.every <= 0) r.every = 60;
    };
    x = number(x + g_cw, y, std::to_string(a.times >= 2 ? a.times : 3), [repeat](int by) {
        change({"OpArrivalTimes", "arrival waves"}, [by, repeat](Arrival& r) {
            r.times = (std::max)(2, step_capped(r.times >= 2 ? r.times : 3, by, ROW_COUNT_MAX));
            repeat(r);
        });
    }, {"arrival times", a.times >= 2 ? a.times : 3, 2, ROW_COUNT_MAX, false, [repeat](int v) {
            change({"OpArrivalTimes", "arrival waves"}, [v, repeat](Arrival& r) {
                r.times = v;
                repeat(r);
            });
        }});
    x = put(x, y, ui_text("ArrTimesWord", "TIMES"), a.times >= 2, [repeat] {
        change({"OpArrivalTimes", "arrival waves"}, [repeat](Arrival& r) {
            if (r.times < 2) r.times = 3;
            repeat(r);
        });
    });
    const std::string endless = ui_text("ArrEndlessChoice", "WITHOUT END");
    const float ex = wrap(x + g_cw, y, endless);   // first: it may move y to the next row
    const float end = put(ex, y, endless, a.times == 0, [repeat] {
        change({"OpArrivalTimes", "arrival waves"}, [repeat](Arrival& r) {
            r.times = 0;
            repeat(r);
        });
    });
    auto every = [&a](float at, float row) {
        const float after = put(at, row, ui_text("ArrEveryWord", "EVERY"));
        number(after, row, seconds(a.every), [](int by) {
            change({"OpArrivalTime", "arrival time"}, [by](Arrival& r) { r.every = (std::max)(10, step_capped(r.every, by * edit_time_step(), ROW_SECONDS_MAX)); });
        }, typed_time("arrival every", a.every, 10, &Arrival::every));
    };
    // a screen with more rows than the panel holds: EVERY - m:ss + after WITHOUT END, where the row has its room
    const size_t every_chars = std::strlen(ui_text("ArrEveryWord", "EVERY")) + 1 + (1 + UI_CLICKABLE_EXTRA + 1) + seconds(a.every).size() + 1 +
                               (1 + UI_CLICKABLE_EXTRA);
    if (g_tight && a.times != 1 && end + every_chars * g_cw <= g_px + LEFT + WIDTH * g_cw) {
        every(end, y);
        return y + g_row;
    }
    y += g_row;
    if (a.times != 1) {
        x = put(g_px + LEFT + LABEL, y, ui_text("ArrEveryWord", "EVERY"));
        number(x, y, seconds(a.every), [](int by) {
            change({"OpArrivalTime", "arrival time"}, [by](Arrival& r) { r.every = (std::max)(10, step_capped(r.every, by * edit_time_step(), ROW_SECONDS_MAX)); });
        }, typed_time("arrival every", a.every, 10, &Arrival::every));
        y += g_row;
    }
    return y;
}

// The characters a row keeps for its [PICK] and the space before it.
int pick_room() { return static_cast<int>(std::strlen(ui_text("ArrPick", "PICK"))) + UI_CLICKABLE_EXTRA + 1; }

float draw_then(const Arrival& a, float y) {
    static const char* const KEYS[] = {"ArrTaskNone", "ArrTaskAttack", "ArrTaskForts", "ArrTaskGuard", "ArrTaskPatrol",
                                       "ArrTaskDrive", "ArrTaskTarget", "",          "ArrTaskTake"};
    static const char* const NAMES[] = {"STAYS", "ATTACKS", "THE FORTS", "GUARDS A POINT", "PATROLS", "DRIVES TO A POINT", "TARGET", "",
                                        "TAKES THE CARGO"};
    static_assert(sizeof(KEYS) / sizeof(KEYS[0]) == TASK_TAKE + 1, "a task's words by its number");
    float x = label(y, "ArrThen", "THEN:");
    // the choices from the value column, or from a character after the label when that takes fewer rows (as WHO): the
    // list of every army has six of them, which took a row more from the value column (a row the panel does not have)
    const std::vector<int> tasks = tasks_of(a.army);
    const float right = g_px + LEFT + WIDTH * g_cw, tight = g_px + LEFT + (std::strlen(ui_text("ArrThen", "THEN:")) + 1) * g_cw;
    auto rows_from = [&](float start) {
        int rows = 1;
        float cx = start;
        for (int t : tasks) {
            const float w = (std::strlen(ui_text(KEYS[t], NAMES[t])) + UI_CLICKABLE_EXTRA) * g_cw;
            if (cx + w > right && cx > start) {
                ++rows;
                cx = start;
            }
            cx += w + g_cw;
        }
        return rows;
    };
    const float start = tight < x && rows_from(tight) < rows_from(x) ? tight : x;
    x = start;
    for (int t : tasks) {
        const std::string name = ui_text(KEYS[t], NAMES[t]);
        if (x + (name.size() + UI_CLICKABLE_EXTRA) * g_cw > right && x > start) {
            y += g_row;
            x = start;
        }
        x = put(x, y, name, a.task == t, [t] {
            change({"OpArrivalTask", "arrival task"}, [t](Arrival& r) {
                if ((r.task == TASK_TARGET) != (t == TASK_TARGET)) {   // a target's place is no rail point, nor a point a target
                    r.tx = r.ty = r.tz = 0;
                    r.target = 0;
                }
                r.task = t;
            });
        });
    }
    y += g_row;
    // the row of the task's point, as the task has it: an attack's FROM, a guard's area, a target's object
    if (a.task == TASK_ATTACK) {
        x = label(y, "ArrFromLabel", "FROM:");
        x = put(x, y, ui_text("ArrFromEntry", "THE ENTRY"), !a.from_point,
                [] { change({"OpArrivalTask", "arrival task"}, [](Arrival& r) { r.from_point = false; }); });
        x = put(x, y, ui_text("ArrFromPoint", "A POINT"), a.from_point,
                [] { change({"OpArrivalTask", "arrival task"}, [](Arrival& r) { r.from_point = true; }); });
        if (a.from_point) {
            const std::string at = ui_printf("%d,%d", a.tx, a.ty);
            if ((a.tx || a.ty) && fit(at, x, pick_room()) == at) x = put(x, y, at);
            put(x, y, ui_text("ArrPick", "PICK"), false, [] { edit_pick_arrival(2); });
        }
        y += g_row;
    } else if (a.task == TASK_TARGET) {
        x = label(y, "CtxTarget", "TARGET:");
        if (a.target) {
            const char* name = object_name(a.target);
            const std::string what = (name ? std::string(name) + " " : std::string()) + ui_printf("%d,%d", a.tx, a.ty);
            const std::string shown = fit(what, x, pick_room());
            if (!shown.empty()) x = put(x, y, shown);
        }
        put(x, y, ui_text("ArrPick", "PICK"), false, [] { edit_pick_arrival(3); });
        y += g_row;
    } else if (needs_point(a)) {
        x = label(y, a.task == TASK_PATROL ? "ArrPoints" : "ArrPoint", a.task == TASK_PATROL ? "POINTS:" : "POINT:");
        const bool area = a.task == TASK_GUARD && a.army != 1;   // the runner's guard: the area round the point (the enemy's: its AI's post)
        const std::string radius = ui_printf(ui_format("CtxAreaRadius", "%d PX"), a.radius);
        if (a.tx || a.ty) {   // a guard's point only where the - n PX + after PICK still fits (the map shows it anyway)
            const std::string at = ui_printf("%d,%d", a.tx, a.ty);
            if (!area || fit(at, x, pick_room() + 1 + 4 + static_cast<int>(radius.size()) + 1 + 3) == at) x = put(x, y, at);
        }
        if (a.task == TASK_PATROL && (a.tx2 || a.ty2)) x = put(x, y, ui_printf("- %d,%d", a.tx2, a.ty2));
        x = put(x, y, ui_text("ArrPick", "PICK"), false, [] { edit_pick_arrival(2); });   // a patrol's two ends one after the other
        if (area)
            number(x + g_cw, y, radius, [](int by) {
                change({"OpArrivalTask", "arrival task"}, [by](Arrival& r) {
                    r.radius = (std::max)(ARRIVAL_RADIUS_MIN, (std::min)(ARRIVAL_RADIUS_MAX, r.radius + by * (edit_shift_down() ? 10 : 50)));   // as AREA
                });
            }, {"arrival radius", a.radius, ARRIVAL_RADIUS_MIN, ARRIVAL_RADIUS_MAX, false, [](int v) {
                    change({"OpArrivalTask", "arrival task"}, [v](Arrival& r) { r.radius = v; });
                }});
        y += g_row;
    }
    return y;
}

// The message's switch, right-aligned on the row y (the title's line).
void draw_message(const Arrival& a, float y) {
    if (a.army > 1) return;   // only ours and the enemy's have one
    const std::string head = ui_text("ArrMessage", "MESSAGE:"), yes = ui_text("WordYes", "YES"), no = ui_text("WordNo", "NO");
    float x = g_px + LEFT + WIDTH * g_cw - (head.size() + yes.size() + no.size() + 2 + 2 * UI_CLICKABLE_EXTRA) * g_cw;
    x = put(x, y, head);
    x = put(x, y, yes, a.message, [] { change({"OpArrivalMessage", "arrival message"}, [](Arrival& r) { r.message = true; }); });
    put(x, y, no, !a.message, [] { change({"OpArrivalMessage", "arrival message"}, [](Arrival& r) { r.message = false; }); });
}

void draw_arrival_screen() {
    if (!valid()) {
        g_screen = Screen::List;
        return;
    }
    const Arrival a = list()[g_selected];
    // The rows of text it takes (the cars' three apart), counted as it lays them out (the rows quiet: nothing drawn).
    auto text_rows = [&a] {
        const float row = g_row;
        g_row = 1;
        g_rows.quiet = true;
        float y = draw_who(a, 0);
        y = draw_entry(a, y);
        y = draw_when(a, y);
        y = draw_repeat(a, y);
        y = draw_then(a, y);
        g_rows.quiet = false;
        g_row = row;
        return static_cast<int>(y + 0.5f);
    };
    // 14 rows from TOP to LAST_ROW, the cars' three among them (2026-12-16, the maintainer: WHEN with a condition of an
    // older map, REPEAT with EVERY and a guard's THEN ran two rows into the bar's BACK TO THE MAP). More: EVERY on the row
    // of WITHOUT END where it fits; still more: the rows of text from ENTRY down closer together, so the last one stands
    // on LAST_ROW - WHO and the cars' icons keep their rows, a choice's click and hover band and a row's hint the pitch
    g_row = ROW;
    g_tight = false;
    float y = g_py + TOP;
    constexpr float LAST_ROW = BOTTOM + ROW;
    const int room = static_cast<int>((LAST_ROW - TOP) / ROW) + 1 - 3;
    if (text_rows() > room) {
        g_tight = true;
        const int rows = text_rows();   // WHO, then rows - 1 from ENTRY on
        if (rows > room) g_row = (LAST_ROW - TOP - 4 * ROW) / static_cast<float>(rows - 2);
    }
    const float pitch = g_row;
    g_row = ROW;
    y = draw_who(a, y);
    g_row = pitch;
    g_rows.band = ROW;   // the cars' rows as ever
    y = draw_cars(a, y);
    g_rows.band = g_row;
    y = draw_entry(a, y);
    y = draw_when(a, y);
    y = draw_repeat(a, y);
    y = draw_then(a, y);
    g_rows.band = ROW;
    // the message on the title's line, at its right; a problem in the strip above the title - so the
    // rows (14 at most, from TOP to LAST_ROW) stay clear of the button bar
    draw_message(a, g_py + TITLE_ROW);
    Problem p;
    if (problem_of(a, g_selected, p)) {
        const float x = put(g_px + LEFT, g_py + PROBLEM_ROW, p.text);
        put(x, g_py + PROBLEM_ROW, fit(p.button, x, UI_CLICKABLE_EXTRA), false, p.act);
    }
}

// ---- the templates ----

void draw_templates_screen() {
    const std::vector<AuthorTrain>& t = mission_author_trains();
    const int pages = (std::max)(1, (static_cast<int>(t.size()) + TEMPLATE_PAGE - 1) / TEMPLATE_PAGE);
    g_template_page = (std::max)(0, (std::min)(g_template_page, pages - 1));
    float y = g_py + TOP;
    put(g_px + LEFT, y, ui_text("ArrTemplatesHead", "THE AUTHORS' TRAINS (A CLICK TAKES ONE):"));
    y += ROW;
    for (int i = g_template_page * TEMPLATE_PAGE; i < static_cast<int>(t.size()) && i < (g_template_page + 1) * TEMPLATE_PAGE; ++i) {
        put(g_px + LEFT + 2 * g_cw, y, fit(mission_author_train_name(t[i]), g_px + LEFT + 2 * g_cw, UI_CLICKABLE_EXTRA), false, [i] {
            const std::vector<int> cars = mission_author_trains()[i].cars;
            change({"OpArrivalTemplate", "arrival template"}, [cars](Arrival& r) { r.cars = cars; });
            g_screen = g_new ? Screen::List : Screen::Arrival;
            g_new = false;
        });
        y += ROW;
    }
    float x = g_px + LEFT;
    if (pages > 1) {
        x = put(x, g_py + BOTTOM, "<", false, [] { --g_template_page; });
        x = put(x, g_py + BOTTOM, ui_printf("%d/%d", g_template_page + 1, pages));
        x = put(x, g_py + BOTTOM, ">", false, [pages] { g_template_page = (std::min)(pages - 1, g_template_page + 1); }) + g_cw;
    }
    if (g_new)   // a new arrival: its own cars instead, on its screen (+ CAR there)
        put(x, g_py + BOTTOM, ui_text("ArrNewOwnCars", "ITS OWN CARS..."), false, [] {
            g_new = false;
            open_arrival(g_selected);
        });
}

// A text over as many rows as it needs, wrapped at spaces within the panel's width (a word longer than a row is
// cut into it); the y after it. The panel's notes in every language (issue #20: the refusal broke mid-word and ran
// out of the panel).
float put_wrapped(float y, const std::string& text) {
    std::string line;
    auto flush = [&] {
        put(g_px + LEFT, y, line);
        y += ROW;
        line.clear();
    };
    for (size_t p = 0; p < text.size();) {
        size_t e = text.find(' ', p);
        if (e == std::string::npos) e = text.size();
        std::string word = text.substr(p, e - p);
        p = e + 1;
        if (!line.empty() && line.size() + 1 + word.size() > WIDTH) flush();
        while (word.size() > WIDTH) {   // no space in it to break at
            line = word.substr(0, WIDTH);
            word = word.substr(WIDTH);
            flush();
        }
        line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty()) flush();
    return y;
}

// A map whose script does not run arrivals: why, or the authors' reinforcement and CONVERT.
void draw_legacy() {
    const std::string refusal = mission_arrivals_refusal();
    if (!refusal.empty()) {
        put_wrapped(g_py + TOP, refusal);
        return;
    }
    float y = g_py + TOP;
    if (mission_reinforcement_waves() > 0) {
        y = put_wrapped(y, ui_text("ArrLegacy1", "THIS MAP HAS THE AUTHORS' REINFORCEMENT:"));
        std::string train;
        for (int c : mission_reinforcement_train()) train += (train.empty() ? "" : ",") + std::to_string(c);
        y = put_wrapped(y, ui_printf(ui_format("ArrLegacy2", "%d WAVES OF %s AT ITS POINT LOCOMOTIVE"), mission_reinforcement_waves(),
                                     train.c_str()));
        y += ROW;
    }
    if (!mission_start().empty()) {   // the AI makes them at the start: CONVERT makes trains of the map with their orders
        y = put_wrapped(y, ui_printf(ui_format("ArrLegacyStart1", "AND %d ENEMY START TRAINS OF THE SCRIPT:"),
                                     static_cast<int>(mission_start().size())));
        y = put_wrapped(y, ui_text("ArrLegacyStart2", "CONVERT PUTS THEM ON THE MAP WITH THEIR ORDERS"));
        y += ROW;
    }
    put(g_px + LEFT, y, ui_text("ArrConvert", "CONVERT TO ARRIVALS"), false, [] { edit_convert_arrivals(); });
}

}  // namespace

// editor_panel.cpp draws the panel's frame, then this.
void arrivals_draw(POINT m) {
    g_rows.begin(m);
    g_cw = g_rows.cw;
    g_ch = g_rows.ch;
    ArrivalsState& s = mission_arrivals();
    if (s.on && g_screen != Screen::List && !valid()) g_screen = Screen::List;
    const std::string title = s.on && g_screen == Screen::Arrival ? ui_printf(ui_format("ArrEditHeader", "ARRIVAL %d"), g_selected + 1)
                                                                  : std::string(ui_text("ArrHeader", "TRAIN ARRIVALS"));
    panel_frame(VID_PICTURE, title.c_str());
    panel_picture(g_px, g_py);
    if (!s.on) {
        draw_legacy();
        return;
    }
    if (g_screen == Screen::Arrival) draw_arrival_screen();
    else if (g_screen == Screen::Templates) draw_templates_screen();
    else draw_list_screen();
    // the click-and-hold strip of a car or + CAR held down: over everything of the panel
    edit_texts_flush();   // the strip comes over the rows' texts (they are queued: editor_edit.cpp)
    const int under = g_rows.draw_hold(ICON, g_px + LEFT - 20, g_px + LEFT + WIDTH * g_cw + 20, [](int vid, float cx, float cy, bool lit) {
        palette_draw_icon(vid, cx, cy, STEP - 1);
        if (lit) edit_draw_picture(VID_FRAME, 0, cx, cy, STEP);
    });
    g_hold_tip = under ? ui_printf(ui_format("TipHoldUnit", "%s (VID %d): let go to put it here"), (object_name(under) ? object_name(under) : "?"), under) : std::string();
}

// A click in the panel (not on its close button): true when it hit a choice.
bool arrivals_click(POINT m) { return g_rows.press(m) || g_rows.click(m); }
// The left button let go: a short click on a car or + CAR does what a click does, a long one takes the
// unit let go on from the strip.
bool arrivals_release(POINT m) { return g_rows.release(m); }
bool arrivals_wheel(POINT m, int by) { return g_rows.hold_wheel(m, by); }   // the held [+ CAR]'s strip's pages (582)
// The status line's text for the row under the mouse (or the strip's unit), nullptr none.
// The same for the hint beside the control (editor_panel.cpp panel_hint): the row's words and its band; nullptr none.
const char* arrivals_hint(POINT m, float* box) { return g_rows.held() ? nullptr : g_rows.tip_at(m, box); }
const char* arrivals_tip(POINT m) {
    if (!g_hold_tip.empty() && g_rows.held()) return g_hold_tip.c_str();
    return g_rows.tip_at(m);
}

// A screen back: an arrival or the templates -> the list / the arrival; false at the list.
bool arrivals_has_back() { return mission_arrivals().on && g_screen != Screen::List; }
bool arrivals_back() {
    if (!arrivals_has_back()) return false;
    g_screen = g_screen == Screen::Templates && !g_new ? Screen::Arrival : Screen::List;
    g_new = false;   // a new arrival keeps the train it was made with
    return true;
}

// + NEW's entry picked on the map (editor_edit.cpp): the arrival made there - ours, the engine and two gun cars (the
// authors' LIGHT GUN), at the start, once, driving to a point still to pick - as one step of the history, and the authors' trains shown to
// choose its train (a click takes one and goes back to the list; ITS OWN CARS... opens its screen; a step back keeps
// the train it has). The rest stays as made, to change in its row later.
void arrivals_new_at(int x, int y, int z) {
    change_all({"OpArrivalAdd", "add arrival"}, [x, y, z](ArrivalsState& s) {
        Arrival a;
        a.cars = {5, 20, 20};
        a.x = x, a.y = y, a.z = z, a.entry = true;
        s.list.push_back(a);
        g_selected = static_cast<int>(s.list.size()) - 1;
    });
    g_list_page = g_selected / LIST_PAGE;
    g_car = -1;
    g_first_car = 0;
    g_template_page = 0;
    g_screen = Screen::Templates;
    g_new = true;
    patch::log("arrivals: + NEW - arrival %d made at its entry %d,%d, its train next", g_selected + 1, x, y);
}

// The Vehicles palette picked a car for the chosen arrival's train: at its end, or after the car picked
// ([+ AFTER]), the new one picked then.
void arrivals_add_car(int nvid) {
    const int at = g_insert_at;
    g_insert_at = -1;
    change({"OpArrivalCar", "arrival train"}, [nvid, at](Arrival& r) {
        if (r.cars.size() >= MAX_CARS) return;
        if (at >= 0 && at <= static_cast<int>(r.cars.size())) {
            r.cars.insert(r.cars.begin() + at, nvid);
            g_car = at;
        } else {
            r.cars.push_back(nvid);
        }
    });
}

// The frame's army socket (editor_panel.cpp): the chosen arrival's WHO while its screen is open, -2 on the
// list, the templates and a map without arrivals; a click steps WHO to the next army (ours, the enemy's, the
// neutrals', the pirates', ours again), as a click on that choice of the row does - one step of the history.
int arrivals_army() { return mission_arrivals().on && g_screen == Screen::Arrival && valid() ? list()[g_selected].army & 3 : -2; }
void arrivals_step_army() {
    const int army = arrivals_army();
    if (army < 0) return;
    const int next = (army + 1) % 4;
    change({"OpArrivalArmy", "arrival army"}, [next](Arrival& r) { set_army(r, next); });
}

int arrivals_selected() { return g_selected; }
// Test mode (editor.cpp's panel commands): what the panel's last frame drew, as factory_rows.
const PanelRows& arrivals_rows() { return g_rows; }
// An arrival chosen on the map: the panel opens on it.
void arrivals_select(int i) {
    g_selected = i;
    g_car = -1;
    g_screen = Screen::Arrival;
}
void arrivals_reset() {
    g_screen = Screen::List;
    g_selected = 0;
    g_list_page = 0;
    g_new = false;
}
