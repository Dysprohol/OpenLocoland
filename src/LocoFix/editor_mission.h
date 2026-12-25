// The mission of the map in the editor (editor_mission.cpp): its settings and push lines, kept
// in the editor's blocks of the map's script.
#pragma once
#include <windows.h>
#include <map>
#include <memory>
#include <string>
#include <vector>

// The army whose trains the computer's full AI drives (trainstact.lgc's queue, written for one army): an arrival or
// an order of it is given to the AI with a task, any other army's is the runner's own. The one place that names
// it in the editor, until the AI itself plays by the roles (docs/dev/armies.md "Not yet").
constexpr int AI_ARMY = 1;
inline bool ai_army(int army) { return army == AI_ARMY; }

// SetPushLine(begin_x, begin_y, end_x, end_y, push_flag): screen coordinates (MAP_RULES.md 5).
// `no_building`: the line's panel says it belongs to no building (BUILDING'S LINE: NO), so it is never a
// factory's or repair point's own line, whatever it runs through (editor-mission.md "A building's line");
// kept in the script as a comment after its SetPushLine call.
struct PushLine {
    int bx, by, ex, ey, flag;
    int no_building = 0;
    bool operator==(const PushLine& o) const {
        return bx == o.bx && by == o.by && ex == o.ex && ey == o.ey && flag == o.flag && no_building == o.no_building;
    }
};

// The factory or repair point each line of mission_push_lines() is the own line of - its map point,
// {0, 0} for none (editor_edit.cpp, the held level): written with the lines for the runner (push_of_x[],
// push_of_y[]).
std::vector<POINT> edit_line_buildings();
// The units of the player's factories now (editor_edit.cpp, the held level): the union of the build
// lists of the map's factories of army 0, in the order seen. Empty when there is none.
std::vector<int> edit_player_factory_units();
// The given units as the build list of every factory of armies 0 and 1 now (editor_edit.cpp): a match
// map's own script takes both armies' lists as they stand in the map (the network mode unions them).
void edit_match_factory_units(const std::vector<int>& vids);

// View walls (editor-mission.md "View walls"): lines units do not see across, each its points in map pixels (x, y),
// kept in the editor's block as `#define VIEW_WALL<n> "x,y;x,y;..."` (view_walls.cpp reads them as a level loads).
// The editor's own (the View wall tool edits them) and the script's outside the block or in a script without the
// blocks (shown, not edited). A wall the editor writes has at most VIEW_WALL_POINTS points.
using WallPoints = std::vector<POINT>;
constexpr size_t VIEW_WALL_POINTS = 64;
std::vector<WallPoints>& mission_view_walls();
const std::vector<WallPoints>& mission_script_view_walls();
// The text of a wall's define value, quotes included ("x,y;x,y").
std::string view_wall_value(const WallPoints& wall);

// The push lines of the editor's block in main(): the Push line tool edits them.
std::vector<PushLine>& mission_push_lines();
// The SetPushLine calls of the script outside that block (shown, not edited).
const std::vector<PushLine>& mission_script_push_lines();
// A train's patrol: PatrolEngine(FindNearestSprite(GETSPRITE_VID + nvid, x, y, 20), to_x, to_y) in
// main()'s block - the train is found by its first car (VID and map position at the start), the
// far end is a rail point (screen coordinates, as Engine_CommandToPoint takes it).
// With the arrivals' runner (mission_arrivals().on) a train has an order of the Arrival's kinds
// instead (`task`: TASK_DRIVE / TASK_PATROL for any army; TASK_ATTACK / TASK_GUARD / TASK_PATROL the
// enemy's AI, editor_mission.cpp "orders"); without it only the patrol is written.
// A way point of a train's route (DRIVE TO / PATROL, the ROUTE row): a rail point, screen x, y (as Engine_CommandToPoint
// takes it) and its height; the train drives through them in order, then to the order's point (editor-mission.md "A
// train's route and plan - the design").
struct WayPoint {
    int x = 0, y = 0, z = 0;
    bool operator==(const WayPoint& o) const { return x == o.x && y == o.y && z == o.z; }
};
constexpr size_t ROUTE_POINTS = 8;   // at most this many a route
// A step of a train's plan (494; editor-mission.md "A train's route and plan - the design") after its first, which
// is the order itself: the kind (ArrivalTask, below: DRIVE TO, PATROL, ATTACK, GUARD, AREA, TARGET, WAIT; FIRES AT A
// POINT is read and written, not offered), its point (screen, and its height), what the order's fields of the same
// name are for that kind, its route, and `next`: NEXT AFTER s for a lasting kind (0: when done - never for them),
// WAIT's time.
struct PlanStep {
    int task = 5;                  // TASK_DRIVE
    int x = 0, y = 0, z = 0;
    int target = 0;
    int radius = 300, chase = 0;
    bool stays = false;
    std::vector<WayPoint> way;
    int next = 0;
    bool operator==(const PlanStep& o) const {
        return task == o.task && x == o.x && y == o.y && z == o.z && target == o.target && radius == o.radius && chase == o.chase &&
               stays == o.stays && way == o.way && next == o.next;
    }
};
constexpr size_t PLAN_STEPS = 10;   // at most this many steps a train, its order the first
enum PlanEnd : int { PLAN_KEEP = 0, PLAN_STOP = 1, PLAN_REPEAT = 2 };   // AT THE END: KEEP THE LAST, STOP, REPEAT FROM STEP 1
// A train's plan: its steps after the order (none: a train of one step, today's), the order's own NEXT AFTER and
// what the train does after the last step.
struct Plan {
    std::vector<PlanStep> steps;
    int next = 0;
    int end = PLAN_KEEP;
    bool operator==(const Plan& o) const { return steps == o.steps && next == o.next && end == o.end; }
    bool operator!=(const Plan& o) const { return !(*this == o); }
};
struct TrainPatrol {
    int nvid, x, y, to_x, to_y;
    int task = 4;                // TASK_PATROL (ArrivalTask, below)
    int to_z = 0;                // the point's height (a drive)
    int army = 0;
    int from_x = 0, from_y = 0;  // the first car's rail point, screen (the enemy's patrol's other end)
    // the train stands on a one-way line that pushes (push_flag 1): the line takes it to its end at the
    // start, and from_x, from_y (screen), from_z are that end - the runner gives the order there
    bool from_line = false;
    int from_z = 0;
    std::vector<int> cars;       // the train's cars, the first one first (the enemy's train type)
    int from_z_dot = 0;          // the height of the first car's rail point (from_x, from_y)
    // built again in a factory when lost (REBUILT WHEN LOST): 0 no, n times, -1 always; `rebuild_wait`
    // s after the loss; the factory of its army at fx, fy (the enemy's: the AI's)
    int rebuild = 0, rebuild_wait = 30;
    int fx = 0, fy = 0;
    int target = 0;   // TASK_TARGET: the VID of the object at to_x, to_y (screen) and to_z (its height)
    int wait = 0;     // the order starts `wait` s after the level starts
    int radius = 300, chase = 0;   // TASK_AREA: the watched area's radius (px); 0 back to its own place, 1 chases its target
                                   // TASK_PATROL: at a hostile train within `radius` of it 0 keeps its route (the enemy's: its
                                   // AI's patrol), 1 chases, 2 returns, 3 keeps its route (the enemy's too)
                                   // TASK_POINT: a salvo every `radius` s, `chase` times (0 without end)
    bool stays = false;            // TASK_POINT: out of range the train stays (its guns get the order), else it drives into range
    std::vector<WayPoint> way;     // TASK_DRIVE / TASK_PATROL: the route's points (none: straight to the point)
    Plan plan;                     // its plan's later steps (494; none: one step, the order)
};
// An enemy train of the script's start (start_trains*: the AI makes it when the level starts) or of
// Mission settings' queue as the dialog reads it.
struct EnemyTrain {
    int time = 0;          // the queue: seconds
    std::string type;      // ATT_... or a number
    bool patrol = false;
    int x1 = 0, y1 = 0, x2 = 0, y2 = 0;   // screen coordinates; a fighting train starts at x1, y1
    int renew = 1, raid = 0;              // start_trains_renew, start_trains_random_task as read (AiKnobs may set all)
    bool operator==(const EnemyTrain& o) const {
        return time == o.time && type == o.type && patrol == o.patrol && x1 == o.x1 && y1 == o.y1 && x2 == o.x2 && y2 == o.y2 &&
               renew == o.renew && raid == o.raid;
    }
};
// The script's start trains (CONVERT in the Arrivals panel makes trains of the map of them) and the
// cars of a train type as the map's script has them.
std::vector<EnemyTrain>& mission_start();
std::vector<int> mission_type_cars(const std::string& type);
// The patrols read from the block (editor_edit.cpp gives them to the trains of the held level).
const std::vector<TrainPatrol>& mission_patrols();
// An enemy train of the mission (start_trains*, level_queue_*): the script's AI makes it while
// the level runs, so the map has no object for it - the editor marks where it comes from.
struct EnemyTrainMark {
    std::string type;     // as the dialog shows it: light_gun, or a number
    int time;             // 0: at the start; from the factory's queue: the earliest second
    bool patrol;          // patrols between (x1, y1) and (x2, y2); otherwise it attacks
    int x1, y1, x2, y2;   // screen points; a start train starts at (x1, y1)
};
// The start trains, then the queue (read from the script, as File > Mission settings... has them).
std::vector<EnemyTrainMark> mission_enemy_trains();
// The script has the editor's blocks and is not the author's own, so the settings and push lines are
// written on a save.
bool mission_managed();
// The author's own script (Mission settings: "The editor writes the map's script" unticked, the line
// "// <editor off>" in the script): a save writes nothing into it, also under a new name.
bool mission_own_script();
// After a level is loaded in editor mode: reads the mission of the map's script.
void mission_load(const std::string& map);
// After the map was saved as `map`: its script (a new map gets one), the texts and its entry
// on the custom maps page. `from`: the map the editor stood on (the author's own script is copied
// from its script as it is).
void mission_save(const std::string& map, const std::string& from = "");
// What the last mission_save has to say on the save's message and SAVED box ("" nothing): the wholes the map's
// own script works itself (wholes.cpp).
std::string mission_save_note();
// Test mode: the settings of a file (editor_mission.cpp says how) instead of the dialog.
bool mission_settings_from_file(const std::string& path);
// The player's side the mission sets: 0 the game's green, 1 red, 2 yellow, 3 black - the colours of army 0 and
// of that army swapped (Mission settings, the script's PLAYER_SIDE; armyside.lgc). The player is army 0 either way.
int mission_player_side();
// The time of day the mission starts at (Mission settings' TIME OF DAY, the script's START_DAYNIGHT): 1 day,
// 2 evening, 3 night, 4 morning - the held level is shown in its light (editor_vid_colour.cpp kind_light_*).
int mission_daytime();

// A match map (Mission settings' MULTIPLAYER page): the map is a match map when `on` - in a match
// (LocoFix's network mode, the script's PVP) both armies start with `money` (PVP_MONEY, unless the
// host gave one), every factory of armies 0 and 1 builds exactly the ticked units of the game's
// factory list, and a ticked unit has at most `limits` of it on the map for either army (0: none).
// The ticks default to the union of the player's factories' lists, taken when the author first
// turns it on (`chosen`, editor_edit.cpp edit_player_factory_units).
constexpr int PVP_UNIT_COUNT = 14;
constexpr int PVP_UNIT_VIDS[PVP_UNIT_COUNT] = {5, 10, 20, 25, 80, 85, 45, 30, 35, 82, 97, 90, 75, 62};  // editor_factory.cpp UNITS
constexpr int PVP_MONEY_DEFAULT = 1000, PVP_MONEY_MAX = 999999, PVP_LIMIT_MAX = 999, PVP_DELAY_MAX = 3600;
struct Pvp {
    bool on = false;
    int money = PVP_MONEY_DEFAULT;
    bool units[PVP_UNIT_COUNT] = {};
    int limits[PVP_UNIT_COUNT] = {};   // 0: no limit
    int delays[PVP_UNIT_COUNT] = {};   // seconds from the match start when the unit can first be built (0: at the start)
    bool chosen = false;
    bool operator==(const Pvp& o) const {
        if (on != o.on || money != o.money || chosen != o.chosen) return false;
        for (int i = 0; i < PVP_UNIT_COUNT; ++i)
            if (units[i] != o.units[i] || limits[i] != o.limits[i] || delays[i] != o.delays[i]) return false;
        return true;
    }
};

// The rising water (Mission settings' RISING WATER; editor-mission.md "Rising water"): mission 15's flood for an
// editor map. `start` s after the level starts the map's sheet of the kind (its tiles, VID `nvid`, and the kind's
// splash region) rises from level `from` to `to` over `time` s - ChangeZUnit, as l15 moves its sheet -, the units
// below the water take the drowning damage of gametact.lgc (WATER_Z follows the water) and the enemy's trains
// react as trainstact.lgc's #ifdef FLOOD makes them; `repeat`: it falls again over `time` s and comes again, as in
// l15; `rain`: rain from 10 s before it rises until the top, as in l15; `text`: a message 10 s before it rises.
struct Flood {
    bool on = false;
    int nvid = 204;
    int from = 0, to = 30;
    int start = 60, time = 80;
    bool repeat = false, rain = true;
    std::wstring text;
    bool operator==(const Flood& o) const {
        return on == o.on && nvid == o.nvid && from == o.from && to == o.to && start == o.start && time == o.time &&
               repeat == o.repeat && rain == o.rain && text == o.text;
    }
};
const Flood& mission_flood();
std::string mission_script_names_750();   // the first "file:line" of the map's own scripts naming VID 750, empty none (546)

// A car to bring (Mission settings' TRANSPORT page; editor-mission.md "A car to bring"): the golden gear's
// transport of paulevs's test map as a rule of the mission, for any kind of car - a mod's too, named in the script
// by its mod (vid_ref), so the rule holds on another computer. Won when a car of VID `nvid` of the player's (army 0,
// whatever side's colours it shows) stands within `radius` px of the point x, y - a rail point picked on the map, in
// screen coordinates (y less the height), as the capture's points are -; with `lose`, lost when the player had such
// a car and has none left (destroyed, or coupled into another army's train). The map's own rules stay: destroying
// the enemy still wins, losing every unit still loses. Written into the block "// <editor tact>" (delivery_tact)
// only with a place picked.
// The goal may instead be AN EXIT (`exit`): one of the map's entry lines - a push line with one end past the map's
// edge -, x, y its end on the map (where its lights stand) and lx, ly its end past the edge. Won when such a car has
// gone out through it: seen on the map side, then its middle 24 px or more past x, y along the line (the whole car
// past the lights); the player's trains pass that line against its way (red_lights.cpp), and a train of the car that
// stands at the lights is driven out along the track. `show`: the place drawn for the player in the game (only drawn,
// delivery_mark.cpp).
struct Delivery {
    bool on = false;
    int nvid = 0;        // the kind of car: any, a mod's too (0: none yet - the panel takes the first it offers)
    int x = 0, y = 0;    // 0, 0: no place yet
    int radius = 60;
    bool lose = true;
    bool exit = false;   // the goal: a point (false) or an exit
    int lx = 0, ly = 0;  // the exit line's end past the edge
    bool show = false;   // the place shown in the game
    bool drop = false;   // destroyed, the car leaves its cargo on the track for any side's repair car (false: it is gone)
    bool operator==(const Delivery& o) const {
        return on == o.on && nvid == o.nvid && x == o.x && y == o.y && radius == o.radius && lose == o.lose && exit == o.exit &&
               lx == o.lx && ly == o.ly && show == o.show && drop == o.drop;
    }
};
const Delivery& mission_delivery();
// How the mission ends (Mission settings' WIN CONDITIONS, editor-mission.md "The ways to win and to lose"): the
// conditions to win - BEAT THE ENEMY, the template's own rule (the enemy had units and has none left, nor trains to
// come), and BRING A CAR (Delivery) - and to lose - LOSE EVERYTHING, the template's (no unit, factory nor train to
// come), and THE CAR LOST (Delivery::lose: the last such car gone, or with its cargo lying, the cargo taken). ANY: the
// first met ends it (the game as it always was); ALL: every one, each kept once met. A goal's sentence shown in the
// game (GOALS SHOWN ALWAYS: the goals' block, goals_block.cpp) is the kind's own of the pack unless the author typed
// one. A map that changes none of it is written as before, byte for byte (end_rules_written).
enum GoalKind { GOAL_BEAT, GOAL_CAR, GOAL_EVERYTHING, GOAL_CAR_LOST, GOAL_SURVIVE, GOAL_DESTROY_ALL, GOAL_TARGETS, GOAL_DEFEND, GOAL_CAPTURE, GOAL_KINDS };
struct EndRules {
    bool beat = true;          // WIN WHEN: BEAT THE ENEMY
    bool everything = true;    // LOSE WHEN: LOSE EVERYTHING
    bool win_all = false;      // WIN WHEN ALL (false: ANY)
    bool lose_all = false;     // LOSE WHEN ALL
    int shown = 1;             // GOALS SHOWN: 0 NO (no objectives at all), 1 AT START (the objectives' text, as before), 2 ALWAYS
    int survive = 0;           // WIN WHEN: SURVIVE so many minutes of the mission's time (0: not a condition)
    int destroy_all = 0;       // WIN WHEN: DESTROY ALL of this kind (its VID) of the enemy's (0: not a condition)
    // WIN WHEN: DESTROY THE TARGETS, LOSE WHEN: THE TARGETS LOST - how many of the marked objects (target_mark.h) must
    // go: 1..TARGETS_MAX, TARGETS_ALL every one; 0 not a condition
    int targets = 0, defend = 0;
    // WIN WHEN: CAPTURE BUILDINGS - how many factories, repair points, forts and mines the player must have more than at
    // the start: 1..n, TARGETS_ALL none left that is not the player's; 0 not a condition
    int capture = 0;
    std::wstring goal[GOAL_KINDS];   // the sentences the author typed (empty: the kind's own)
    bool operator==(const EndRules& o) const {
        for (int i = 0; i < GOAL_KINDS; ++i)
            if (goal[i] != o.goal[i]) return false;
        return beat == o.beat && everything == o.everything && win_all == o.win_all && lose_all == o.lose_all && shown == o.shown &&
               survive == o.survive && destroy_all == o.destroy_all && targets == o.targets &&
               defend == o.defend && capture == o.capture;
    }
};
const EndRules& mission_end_rules();
// A condition's line in the goals' block as a save writes it (the author's, else the kind's own of the pack), capitals.
std::string mission_goal_sentence(int kind);
// The script's runner of the conditions is needed (the block "// <editor goals>"): a rule of the template switched off,
// ALL, or the goals shown always. GOALS SHOWN NO alone only leaves the objectives' file out.
inline bool end_rules_written(const EndRules& e) {
    return !e.beat || !e.everything || e.win_all || e.lose_all || e.shown == 2 || e.survive || e.destroy_all || e.targets || e.defend || e.capture;
}
constexpr int TARGETS_MAX = 16, TARGETS_ALL = 99;   // the targets' HOW MANY: a number, or ALL (as many as there are)
constexpr int CAPTURE_MAX = 64;   // CAPTURE BUILDINGS' HOW MANY: a number up to it, or TARGETS_ALL
constexpr int SURVIVE_DEFAULT = 10, SURVIVE_MAX = 240;   // SURVIVE's minutes: when added, the most
// An entry line of the map seen as an exit (editor_edit.cpp, the held level): a push line of the editor's or of the
// script's with one end past the map's edge, its ends as their rail points' screen positions - x, y the end on the map,
// lx, ly the one past the edge.
struct MapExit {
    int x, y, lx, ly;
};
std::vector<MapExit> map_exits();
// The way out of an exit (editor_edit.cpp): from the line's end past the edge along the track away from the map to its
// end (tx, ty its screen point, tz its height) - where a train of the car to bring is sent -, and the line's way out
// as a unit vector times 256 (ux, uy, from x, y toward lx, ly). False when no rail point is near the ends.
struct ExitWay {
    int tx = 0, ty = 0, tz = 0, ux = 0, uy = 0;
};
bool map_exit_way(int x, int y, int lx, int ly, ExitWay& way);
// The exit closed to the player's trains going out (editor_edit.cpp): a red semaphore at its end on the map that faces
// them (MAP_RULES.md 7). The lights decide: green or none lets the car out, red keeps the rule from being met.
bool map_exit_closed(int x, int y, int lx, int ly);
constexpr int DELIVERY_MIN_R = 20, DELIVERY_MAX_R = 400;
constexpr int DELIVERY_NEAR = 400;   // an exit: a car of its kind this near the lights is watched (its train may be long)
constexpr int DELIVERY_CARGO = 835;  // the cargo a destroyed car leaves (DELIVERY_DROP): the campaign's golden gear, its halo linked
// a place picked: the point, or the exit's two ends
inline bool delivery_placed(const Delivery& d) { return d.on && (d.x || d.y) && (!d.exit || d.lx || d.ly); }
// A link of the rail network the rising water closes to the enemy's trains (editor-mission.md "Rising water"): the
// script's SetSemaphore(x, y, 5, 0) - x, y a screen point where the engine's lookup finds exactly the link's two
// points - once the water stands FLOOD_SHUT levels over `level`, the higher of the two points' z (where a car on it
// stands), and SetSemaphore(x, y, 0, 0) when it falls under that again. editor_edit.cpp finds them.
struct FloodGate {
    int x, y, level;
};
constexpr int FLOOD_SHUT = 10;
std::vector<FloodGate> map_flood_gates(int to, int shut, int& missed);

// ---- train arrivals (the Arrivals panel, editor_arrivals.cpp) ----
//
// A train that comes from a rail point - usually on the hidden track past the edge of the map,
// where an entry push line pushes it in - at a time, again every N s, K times or without end, when
// a condition holds; the enemy's is given to the AI (TrainsTact.lgc) with a task. Written into the
// script's blocks (editor_mission.cpp says how) and run by its ArrivalsTact().
enum ArrivalTask : int {
    TASK_NONE = 0,     // stays behind the entry (no order; read from a map, not offered: it holds the entry)
    TASK_ATTACK,       // the enemy: ATA_FIGHT; the others' and an attack from a point: the runner's hunt (-6, -9)
    TASK_FORTS,        // the enemy: ATA_FIGHT_FORT
    TASK_GUARD,        // the enemy: ATA_STANDn, the point; the others': the runner's guard of an area round it (-7)
    TASK_PATROL,       // the enemy: ATA_PATROLn, the point and the second point
    TASK_DRIVE,        // ours, the neutrals, the pirates: drive to the point (ACT_MOVE); an arrival of the enemy too
    TASK_TARGET,       // a train of the map or an arrival, any army: attack the object (VID `target`) at the point (ACT_ATTACK)
    TASK_AREA,         // a train of the map, any army: stays put and defends the area of `radius` round the point (the runner)
    TASK_TAKE,         // an arrival, any army: drives to the dropped cargo of the car to bring and takes it (the runner, -8)
    TASK_POINT,        // a train of the map, any army: fires at a point of the ground (ACT_COOR_ATTACK) - the runner, -10 / -11
    TASK_WAIT,         // a step of a train's plan (494): it stands for the step's time (ACT_STOP) - the runner, -12
};
enum ArrivalIf : int {
    IF_NONE = 0,
    IF_NO_TRAIN,         // the player has no locomotive (5, 10) nor brander (97)
    IF_FEW_TRAINS,       // the player has fewer than n of them
    IF_FEW_UNITS,        // the player has fewer than n units (NoArmyUnits)
    IF_NO_FACTORY,       // the player has no factory
    IF_NEUTRAL_FACTORY,  // a neutral factory still stands
    IF_ENEMY_FEW_TRAINS, // the enemy has fewer than n locomotives and branders
    IF_FEW_ATTACKERS,    // fewer than n of the AI's trains attack
    IF_MONEY,            // the player has n money - and pays it
    IF_CAMPAIGN,         // no train and a neutral factory stands (the campaign's reinforcements)
    IF_OWN_FACTORY,      // no locomotive and a factory of the player's (the old template's, POLIGON's second wave)
    IF_MANY_TRAINS,      // the player has more than n locomotives and branders (11: added after the others, the maps keep their codes)
    IF_CARGO_DROPPED,    // the car to bring dropped its cargo once more than the arrival has come (12: a wave a drop; not MissionIf's)
    IF_TRIGGER,          // trigger n has happened (13: a region a train entered, a crate taken - trigger_mark.h; MissionIf's
                         // only on a map with triggers, the panels do not offer it yet)
    IF_LEVEL,            // the game's level is at least n: 2 NORMAL, 3 HARD (14, 570: GetDifficulty() - NORMAL in a match;
                         // MissionIf's only on a map that asks it)
    IF_COUNT
};
// The conditions as one list - the WHEN of an arrival and of a factory's plan entry (later of the
// messages and objectives): the runner's MissionIf(code, n) tests them, the panels name them.
struct Condition {
    int code;               // ArrivalIf
    const char* key;        // [Editor] key of its words, and the words in English
    const char* english;
    bool number;            // it takes n
    int first, step;        // n when it is chosen, and the step of - n +
    bool enemy;             // offered for the enemy's factory (the player paying is not)
};
const std::vector<Condition>& mission_conditions();
// IF_LEVEL's n in the main menu's words: EASY, NORMAL, HARD (the editor's LevelEasy ... keys)
std::string level_word(int level);
const Condition& mission_condition(int code);
constexpr int ARRIVAL_GUARD_RADIUS = 300, ARRIVAL_RADIUS_MIN = 50, ARRIVAL_RADIUS_MAX = 2000;   // GUARDS A POINT's area, px
struct Arrival {
    int army = 0;                      // 0 ours, 1 enemy, 2 neutral, 3 pirates
    std::vector<int> cars{5};          // VIDs, the first one in front
    int x = 0, y = 0, z = 0;           // the entry: a rail point, screen x and y, its height
    bool entry = false;                // picked yet
    int first = 0, every = 0, times = 1;   // s from the start, s after the previous one, waves (0: no end)
    int cond = IF_NONE, cond_n = 0;
    bool earlier = false;              // the condition brings the wave earlier (otherwise: only then)
    int task = TASK_DRIVE;
    int tx = 0, ty = 0, tz = 0;        // the task's point (screen, the rail point's height)
    int tx2 = 0, ty2 = 0;              // the patrol's second point
    int raid = 0;                      // the enemy: a raid on the player every n s (0: none)
    bool message = true;               // "reinforcements arrived" / "enemy reinforcements arrived"
    // the runner's fights (editor-mission.md "Attacks, guards and targets of the arrivals"): GUARDS A POINT of ours, the
    // neutrals' and the pirates' defends `radius` px round its point (the enemy's guard is its AI's post); ATTACKS from
    // its point (tx, ty, tz: it drives there first) or, `from_point` false, from the entry; TARGET attacks the object of
    // VID `target` at tx, ty (screen), tz its height
    int radius = ARRIVAL_GUARD_RADIUS;
    bool from_point = false;
    int target = 0;
    bool operator==(const Arrival& o) const;
};
// The order an arrival's train gets from the runner's fights, its arrival_task: -2 the enemy's drive (outside its AI),
// -4 a target, -6 attacks from the entry, -7 guards a point, -9 attacks from a point; 0 none of them (the task is
// the AI's or the runner's older one). A map with none of them is written as before, byte for byte.
int arrival_fight_task(const Arrival& a);
// The arrivals of the map and whether its script runs them (its blocks "// <editor arrivals>" and
// "// <editor tact>"); an older editor map runs the authors' reinforcement instead
// (PLAYER_REINFORCEMENT, its point locomotive) until it is converted.
// The authors' reinforcement goes on in such a map as long as it has `waves` (PLAYER_REINFORCEMENT)
// and its point locomotive; the panel turns it into an arrival.
struct ArrivalsState {
    bool on = false;
    std::vector<Arrival> list;
    int waves = 0;
    bool operator==(const ArrivalsState& o) const { return on == o.on && list == o.list && waves == o.waves; }
};
ArrivalsState& mission_arrivals();

// ---- factories (a factory's panel, editor_factory.cpp) ----
//
// What the factories build is the map's: each factory's build list is its Unit.items (SPRD, the
// order of its F keys). The script adds what the map cannot hold: the enemy's plan - the AI of
// army 1 builds the authors' queue in its first free factory (level_queue_*, ai_events.lgc DepoFree;
// it ignores the build list, and the factories of the other armies build nothing by themselves), and
// in a map that runs arrivals the runner's PlanTact puts each entry of the plan into that queue when
// it is due (its time, the previous entry built, a condition; again and again) -, the units a factory
// gets later in play and the player's unit limits (FactoryTact of the runner, so these need a map
// that runs arrivals).
enum PlanWhen : int {
    WHEN_AT = 0,   // `time` s from the start
    WHEN_AFTER,    // `time` s after the previous entry's first train was built (the first entry: from the start)
    WHEN_IF,       // while the condition holds, not before `time` s
    WHEN_LOST_TRAIN,   // written only: a train of the map (its order) is the first wave, built again when lost
};
struct FactoryTrain {
    int time = 60;                    // s (WHEN_AT, WHEN_AFTER, WHEN_IF's earliest)
    int when = WHEN_AT;
    int cond = IF_NO_TRAIN, cond_n = 0;   // WHEN_IF: the condition (Condition)
    int times = 1, every = 120;       // waves: 1 once, n, 0 without end; the next one `every` s after the previous was built
    bool renew = false;               // ... or `every` s after the previous one was lost (its locomotive destroyed or taken)
    std::vector<int> cars{5, 20, 20}; // the train as it leaves the factory, its first car first
    int type = -1;                    // the type it was read with, -1 none (the writer makes a type of the cars)
    std::vector<int> type_cars;
    // the enemy's (factory nullptr): TASK_ATTACK, TASK_GUARD (tx, ty) or TASK_PATROL (tx ... ty2), the AI's;
    // the others': TASK_NONE (stays), TASK_DRIVE (tx, ty, tz) or TASK_PATROL (tx, ty, tz to tx2, ty2)
    int task = TASK_ATTACK;
    int tx = 0, ty = 0, tz = 0, tx2 = 0, ty2 = 0;
    // a train of ours, the neutrals' or the pirates' factory: the runner orders that factory (by its
    // place, fx, fy) to build it, car by car - the entry belongs to it; nullptr: the enemy's plan
    void* factory = nullptr;
    int fx = 0, fy = 0;
    bool operator==(const FactoryTrain& o) const {
        return time == o.time && when == o.when && cond == o.cond && cond_n == o.cond_n && times == o.times && every == o.every &&
               renew == o.renew && cars == o.cars && type == o.type && task == o.task && tx == o.tx && ty == o.ty && tz == o.tz && tx2 == o.tx2 &&
               ty2 == o.ty2 && factory == o.factory && fx == o.fx && fy == o.fy;
    }
};
// The authors' knobs of the enemy's AI (TrainsTact.lgc, ai_events.lgc) as the map sets them.
struct AiKnobs {
    int limit = 2;         // LIMIT_ATACKERS: the factory builds while fewer of the AI's trains attack
    int renew_wait = 45;   // RENEW_TIMEOUT: s before a lost start train is built again (+- half at random)
    int raid_length = 15;  // FIRSTCONTACTTIME: s a raid lasts before the train goes back to its task
    int raids_from = 30;   // FIRSTATTACKTIME: s from the start before raids (x2 on easy, x1.5 normal, x1 hard)
    int all_attack = 20;   // STG_DESTROY_TIME: min - only mission 2's own code reads it
    int renew = -1;        // start_trains_renew of every start train: -1 each its own, 0 no, 1 yes
    int raid = -1;         // start_trains_random_task: -1 each its own, 0 none, else every n s (+- 15)
    int clever = 1;        // SetCleverEnemyAttack: the engine's attack that counts with the weapons' range
    // PASS_RED_LIGHTS (red_lights.cpp): the armies whose trains pass the one-way lines (bit n: army n;
    // the editor sets 4, the neutrals, and 8, the pirates - a train's panel, one rule for the army)
    int red_lights = 0;
    // NEUTRAL TRAINS, how the enemy's guns stand to the neutrals' trains (army_roles.cpp army_target_rule): 0 ONLY WHEN
    // HIT - only once a neutral answers them (no line in the script); 1 FIRES - they take them as targets
    // (`#define NEUTRAL_TRAINS 1`: script SetEnemyCanAttackNeutralTrains, World flags 2); 2 NEVER - they never do
    // (`#define NEUTRAL_TRAINS_NEVER 1`, a name of its own: a game older than it reads the map as ONLY WHEN HIT,
    // where the runner's `#ifdef NEUTRAL_TRAINS` would have made it FIRES)
    int neutral_trains = 0;
    // FACTIONS_PEACEFUL (factions.cpp): the armies that answer only whoever attacks them (bit n: army n) -
    // the neutrals (4) by default, the pirates (8) fight all sides; a neutral's or a pirate's panel sets it
    int peaceful = 4;
    bool operator==(const AiKnobs& o) const {
        return limit == o.limit && renew_wait == o.renew_wait && raid_length == o.raid_length && raids_from == o.raids_from &&
               all_attack == o.all_attack && renew == o.renew && raid == o.raid && clever == o.clever && red_lights == o.red_lights &&
               neutral_trains == o.neutral_trains && peaceful == o.peaceful;
    }
};
struct UnitLimit {   // AddUnitLimit: the army has at most `max` of the VID on the map
    int army, nvid, max;
    bool operator==(const UnitLimit& o) const { return army == o.army && nvid == o.nvid && max == o.max; }
};
struct UnitUnlock {   // the factory at the map point x, y gets the VID into its list after `time` s
    int x, y, nvid, time;
    void* factory = nullptr;   // the held level's factory (editor_edit.cpp finds it; x, y follow it at a save)
    bool operator==(const UnitUnlock& o) const {
        return x == o.x && y == o.y && nvid == o.nvid && time == o.time && factory == o.factory;
    }
};
struct FactoryState {
    std::vector<FactoryTrain> queue;   // the enemy's plan
    std::vector<UnitLimit> limits;
    std::vector<UnitUnlock> unlocks;
    AiKnobs ai;
    bool operator==(const FactoryState& o) const {
        return queue == o.queue && limits == o.limits && unlocks == o.unlocks && ai == o.ai;
    }
};
FactoryState& mission_factories();
// The authors' reinforcement of the script as it was read: waves and their train.
int mission_reinforcement_waves();
// The waves the map's script gets as PLAYER_REINFORCEMENT (the arrivals' waves when it runs them).
int mission_waves_in_play();
// The map's script keeps a VID 5 of army 3 that stands on the map as a pirate train (CUSTOM_MAP and no
// waves); one beyond the map's edge goes all the same.
bool mission_keeps_pirate_engines();
std::vector<int> mission_reinforcement_train();
// Why the map's script cannot run arrivals (empty: it can) - a campaign map, the sandbox, a script
// without "TrainsTact();" in its main().
std::string mission_arrivals_refusal();
// The authors' templates of TrainsTactDeclares.lgc a train can start from (the cars by the
// normal difficulty), and the name of a template's key.
struct TrainTemplate {
    int type;   // ATT_... of TrainsTactDeclares.lgc
    const char* key;
    const char* english;
    std::vector<int> cars;
};
const std::vector<TrainTemplate>& mission_train_templates();
// The authors' trains as the game's scripts declare them (TrainsTactDeclares.lgc and the missions'
// own this_trainNN[]), the cars in their order, for the panels' TEMPLATE... lists, and a train's name.
struct AuthorTrain {
    int type;                // ATT_... number
    int mission;             // 0 TrainsTactDeclares.lgc, else the mission that declares it
    std::vector<int> cars;
    std::string att;         // its ATT_ name
};
const std::vector<AuthorTrain>& mission_author_trains();
std::string mission_author_train_name(const AuthorTrain& t);
// The AI's limits a map's arrivals and start trains share: patrols and posts (ATA_PATROL0-9,
// ATA_STAND0-9), and the enemy trains at the start and from its factory. The patrols and posts
// past ten are written as attacks (ATA_FIGHT); the panels warn of them. `order_posts` (637): the posts the enemy
// trains' orders and their plans' GUARD steps add (a point once, none already the queue's or an arrival's) - past the
// tenth such a guard is the runner's guard of its point, not an attack.
void mission_ai_use(int& patrols, int& posts, int& start_trains, int& queue_trains, int* order_posts = nullptr);
// The level's music the editor can choose (Mission settings, the editor's player): the files of the
// game's music\ folder but the menu's (musicmenu.ogg), by name - mus00.ogg ... mus11.ogg.
std::vector<std::string> mission_music_files();

// ---- Mission settings: the in-game window (editor_mission_panel.cpp) ----
//
// The settings as text values by these ids - the form the old dialog's boxes and the test file (M) have them in
// (editor_mission.cpp current_fields / apply_fields): a number, a choice's number, a line or a text with CRLF
// line ends; MS_START the start trains a line each ("light_gun x y" / "light_gun x1 y1 x2 y2"), MS_MUSIC the
// files separated by commas, MS_BRIEF the briefing's pages between "---" lines, MS_TRAIN the VIDs separated by
// commas. MS_WAVES and MS_TRAIN are there only on a map that does not run arrivals.
enum MissionSetting : int {
    MS_TITLE = 100, MS_HEADER, MS_MONEY, MS_TIME, MS_RAIN, MS_NUKE, MS_LIMIT, MS_WAVES, MS_TRAIN, MS_START,
    MS_QUEUE, MS_OBJECTIVES, MS_WIN, MS_LOSE, MS_BRIEF, MS_WEATHER = 116, MS_MUSIC = 118, MS_FLIES = 124, MS_FLY_COUNT,
    MS_SIDE = 128, MS_FLOOD, MS_FLOOD_KIND, MS_FLOOD_FROM, MS_FLOOD_TO, MS_FLOOD_START, MS_FLOOD_TIME, MS_FLOOD_REPEAT,
    MS_FLOOD_RAIN, MS_FLOOD_TEXT, MS_DELIVERY, MS_DELIVERY_VID, MS_DELIVERY_X, MS_DELIVERY_Y, MS_DELIVERY_RADIUS, MS_DELIVERY_LOSE,
    MS_PUMPKINS, MS_PUMPKIN_LIMIT, MS_DELIVERY_EXIT, MS_DELIVERY_LX, MS_DELIVERY_LY, MS_DELIVERY_SHOW,
    MS_DELIVERY_DROP, MS_END_BEAT, MS_END_EVERYTHING, MS_END_WIN_ALL, MS_END_LOSE_ALL, MS_GOALS_SHOWN, MS_GOAL_BEAT, MS_GOAL_CAR,
    MS_GOAL_EVERYTHING, MS_GOAL_CAR_LOST, MS_END_SURVIVE, MS_GOAL_SURVIVE, MS_END_DESTROY_ALL, MS_GOAL_DESTROY_ALL,
    MS_END_TARGETS, MS_GOAL_TARGETS, MS_END_DEFEND, MS_GOAL_DEFEND, MS_END_CAPTURE, MS_GOAL_CAPTURE,
    MS_PVP, MS_PVP_MONEY, MS_PVP_UNIT, MS_PVP_LIMIT = MS_PVP_UNIT + 14, MS_PVP_DELAY = MS_PVP_LIMIT + 14,  // MS_PVP_UNIT+i / MS_PVP_LIMIT+i / MS_PVP_DELAY+i: a match map's ticks / limits / delays, parallel to PVP_UNIT_VIDS
    MS_VIEW = MS_PVP_DELAY + 14, MS_VIEW_X, MS_VIEW_Y,   // START VIEW: "1" the map maker's own, and its middle (map pixels)
    MS_DAY_PART, MS_DAY_FADE   // EACH LASTS and CHANGE OF LIGHT: seconds (the day's parts, the light's change)
};
// The view at the start (Mission settings' START VIEW; editor-mission.md "Where the view starts"): the middle of the
// player's first view, chosen by the map maker - the script's SetPosition(START_VIEW_X, START_VIEW_Y) on its first
// frame. False: none chosen, the view starts where the map's HEAD has it (where the view stood at the save), as before.
bool mission_start_view(int& x, int& y);
// The pumpkins (VID 545, placed from the palette) as the missions 4, 10 and 11 have them: ai_default_event.lgc's F546_15
// sows seeds while fewer than TYKVA_COUNT of them are on the map (MS_PUMPKINS "1" and MS_PUMPKIN_LIMIT the number),
// none with TYKVA_COUNT 0 (MS_PUMPKINS "0", what an editor map has until its author turns them on; a script without
// the define has the file's own 20).
constexpr int PUMPKINS_DEFAULT = 20, PUMPKINS_MAX = 999;
// YES on a map whose author placed none: as many sown at the start as mission 4 starts with for its 20 - a fifth of the
// limit, at least 2 (never more than the limit)
constexpr int pumpkins_sown(int limit) { return limit < 2 ? limit : limit / 5 > 2 ? limit / 5 : 2; }
// The day's four parts - day, evening, night, morning, in turn - and the light's change at the start of each (Mission
// settings' WORLD > EACH LASTS and CHANGE OF LIGHT): maps\script\daynight.lgc's TIME1-TIME4 and TIME_CHANGE (ms), which
// a map's script sets by its own #define before header.lgc (561). Written only when not the game's 5 minutes and
// 30 s, so a map that keeps them saves as before. MS_DAY_PART sets all four parts; a script whose four differ keeps
// them until it is changed. The light's change is at most half a part.
constexpr int DAY_PART_MS = 300000, DAY_FADE_MS = 30000;
constexpr int DAY_PART_MIN = 60, DAY_PART_MAX = 3600, DAY_FADE_MIN = 5, DAY_FADE_MAX = 60;   // seconds
// EACH LASTS as shown: "5:00", or the four parts "5:00/2:00/5:00/2:00" when they differ ("?" one not a number)
std::string mission_day_parts_shown();
using MissionValues = std::map<int, std::wstring>;
// Every setting's value now.
MissionValues mission_values();
// An author's own match map's defaults (the held level is loaded): the match units of its factories
// of army 0, taken once (editor_mission.cpp).
void mission_pvp_defaults();
// Before the map is written (editor.cpp save_map): an author's own match map's factories of armies 0
// and 1 given the match units, so the map carries them itself (editor_mission.cpp).
void mission_pvp_bake();
std::wstring mission_value(int setting);
// Sets the values given, the others staying, by the same rules as the old dialog's OK and the test file: ""
// when they were taken, else the message why not (in the pack's language; `english` gets it in English for
// the log) and nothing changes.
std::string mission_change(const MissionValues& values, std::string* english = nullptr);
// The custom map's title and header are its name (Rename changes them): shown, not typed.
bool mission_titled_by_name();
// The author's own script ("The editor writes the map's script" off) and the note on what a save does.
void mission_set_own_script(bool own);
std::wstring mission_script_note(bool own);
// A start train's type as the test file and the window name it (ATT_LIGHT_GUN -> light_gun) and the ATT_
// name of a template's type; the start trains as MS_START's text.
std::string mission_type_name(const std::string& token);
std::string mission_type_token(int type);
int mission_type_number(const std::string& token);
std::wstring mission_start_text(const std::vector<EnemyTrain>& trains);
// TIME OF DAY set to `time` (1-4) as the window's row sets it - one step of the history, the map not saved - from the
// buttons at the top right (editor_edit.cpp "the time of day"); false when the settings refused it (the message
// said why).
bool mission_set_daytime(int time);
// The settings as they are now, for the editor's history (one step: before and after), and set back.
std::shared_ptr<const void> mission_settings_state();
void mission_settings_restore(const std::shared_ptr<const void>& state);
// The rising water as the window starts with it: the mission's, or - not on yet - over the map's own sheet.
Flood mission_flood_shown();
