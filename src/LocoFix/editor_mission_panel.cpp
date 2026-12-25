// Mission settings as an in-game window (editor mode; docs/dev/editor-mission.md "Mission settings and push lines",
// "The window's pages"): one of the panels of editor_panel.cpp - the game's menu device (VID 466) with its seven
// sockets, the menu page (VID 484), the menu font (VID 2), lit (VID 7) for what is set and what is under the mouse,
// the set choice underlined - as the Arrivals panel (editor_arrivals.cpp) is.
//
// Ten pages, chosen from a list down the left as the palette's groups (MISSION, BRIEFING, PLAYER, ENEMY, WORLD,
// WATER, GOALS, MUSIC, MULTIPLAYER, SCRIPT; "n / 10" on the strip above the title); on the right the chosen page's settings, one a row:
//   a choice       [DAY] [EVENING] [NIGHT] [MORNING] - a click sets it (the player's side with its colour's square)
//   a number       [-] n [+] - a click a step, with Shift a big one; held, again and again (one step of the history)
//   a line         [POLIGON] - a click, then typed in the game (as the palette's search field), Enter or a click
//                  elsewhere keeps it, Esc leaves it
//   a long text    its first line(s) and [EDIT...]: a small Windows box over the game in the green colours of the
//                  game's menus (text_box) - the objectives, the win, the loss and the briefing's pages
//   lists          the start trains ([+ NEW], [TEMPLATE...], [X], their points picked on the map with [PICK], as the
//                  Arrivals panel's), the music ([^] [V] [X], [+ ADD...] a page of the music folder's files), the
//                  reinforcement's train (its cars as icons)
// There is no OK: every change is one step of the editor's history (edit_commit_settings; Undo, Ctrl+Z and the Undo
// socket take it back) and BACK TO THE MAP closes the window; closing it lays the rising water's sheet when the water
// changed (as the old dialog's OK did). Every change is read and checked by editor_mission.cpp's mission_change - the
// old dialog's rules and messages (apply_fields, which the test file of test step M uses as well): a wrong value is
// refused, the message shown above the title on the page of the setting it is about and in the status line.
//
// Typing finds the settings (the search: the palette's field under the window and its magnifier in the round socket):
// every word typed in a setting's label or its choices' words, in the language shown or in English, any case, with or
// without accents; the settings found are listed with their page, and Enter or a click goes to that page with the
// setting lit; Esc clears the search.
#include "patch.h"
#include "dialog_template.h"
#include "editor_mission.h"
#include "editor_rows.h"
#include "editor_text.h"
#include "mods.h"
#include "target_mark.h"
#include "water_layers.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

// editor_edit.cpp
void edit_draw_picture(int nvid, int frame, float x, float y, int step);
float edit_draw_text(int font, float x, float y, const char* text, int step);
void edit_texts_flush();
void edit_fill(float l, float t, float r, float b, uint32_t argb);
void edit_commit_settings(const UiText& what, const std::shared_ptr<const void>& before);
void edit_pick_mission(bool second);
void edit_flood_sheet(bool changed);
void edit_message_built(const std::function<std::string()>& build);
std::vector<uint8_t*> edit_selected_objects();   // the objects selected now (WIN CONDITIONS' TAKE THE SELECTED)
void edit_open_enemy_factory();
void edit_commit_factories(const UiText& what, const FactoryState& before);
bool edit_shift_down();
bool edit_ctrl_down();   // Ctrl held, as the editor knows it (its messages too)
bool edit_view_middle(int& x, int& y);   // the middle of the view now, kept inside the map (START VIEW's HERE)
void edit_view_to(int x, int y);         // the view's middle there (START VIEW's point clicked)
int map_water_level(int nvid);
// editor_panel.cpp
void panel_frame(int picture_vid, const char* title);
void panel_picture(float& x, float& y);
void panel_open_arrivals();
int palette_icon(int nvid);
bool palette_draw_icon(int nvid, float x, float y, int step);   // editor_panel.cpp: its icon, a mod's too
int water_tile_icon(int nvid);   // editor_edit.cpp: a water kind's icon in VID 944
const char* object_name(int nvid);
// editor.cpp: a Windows dialog over the game (GDI mode, the cursor shown)
bool editor_dialog(const std::function<bool(HWND)>& show);
int editor_test_level_choice();          // editor.cpp: TEST AT (568), 0 the player's level
void editor_set_test_level(int level);
unsigned language_codepage();   // language.cpp

namespace {

constexpr int STEP = PanelRows::STEP, FONT = PanelRows::FONT, LIT = PanelRows::LIT;
constexpr int VID_PICTURE = 484, VID_ICONS = 944, VID_FRAME = 456, VID_FIELD = 946, VID_LENS = 947, VID_PREVIOUS = 475;
// from the picture's middle (editor_panel.cpp, editor_arrivals.cpp): the rows, the strip above the title, the arrow
constexpr float LEFT = -182, ROW = PanelRows::ROW, TOP = -70, BOTTOM = 98, ICON = 41;
constexpr float STRIP_X = -168, STRIP_Y = -132, TEXT_RIGHT = 177;
constexpr float BUTTONS_Y = 131, PREVIOUS_X = -151, ARROW_W = 63, BUTTON_H = 22;
// from the device's middle: the search's magnifier in the round socket and its field under the window (the palette's)
constexpr float PICTURE_DX = 22, PICTURE_DY = -18;
constexpr float LENS_X = 257, LENS_Y = 136, LENS_R = 15, FIELD_X = 112, FIELD_Y = 162, FIELD_W = 252, FIELD_H = 25, FIELD_TEXT = 12;
constexpr int WIDTH = 46;      // characters a row (the Arrivals panel's)
constexpr int LABEL = 14;      // the labels' column, characters
constexpr int MUSIC_MAX = 30, FLY_MAX = 50, FLOOD_MAX_Z = 400;
constexpr DWORD REPEAT_AFTER = 400, REPEAT_EVERY = 70;   // ms: a held [-] / [+] steps again
// the units the click-and-hold strip of [+ CAR] offers (the Arrivals panel's), then the mods' cars (mods.cpp)
const std::vector<int>& hold_units() {
    static const std::vector<int> units = [] {
        std::vector<int> u = {5, 10, 20, 25, 80, 85, 45, 30, 35, 82, 97, 90, 75, 62};
        for (int car : mods_cars()) u.push_back(car);
        return u;
    }();
    return units;
}

enum Page { PAGE_MISSION, PAGE_BRIEF, PAGE_PLAYER, PAGE_ENEMY, PAGE_WORLD, PAGE_WATER, PAGE_TRANSPORT, PAGE_MUSIC, PAGE_MULTIPLAYER, PAGE_SCRIPT, PAGES };
struct Word {
    const char* key;
    const char* english;
};
const Word PAGE_NAMES[PAGES] = {{"MissionPageMission", "MISSION"}, {"MissionPageBrief", "BRIEFING"}, {"MissionPagePlayer", "PLAYER"},
                                {"MissionPageEnemy", "ENEMY"},     {"MissionPageWorld", "WORLD"},    {"MissionPageWater", "WATER"},
                                {"MissionPageEnd", "GOALS"}, {"MissionPageMusic", "MUSIC"}, {"MissionPageMultiplayer", "MULTIPLAYER"}, {"MissionPageScript", "SCRIPT"}};

// Every setting of the window: its page, its label, the words of its choices and of the old dialog's label (for
// the search), and what the status line says while the mouse is over its row.
enum Row {
    R_TITLE, R_HEADER, R_OBJECTIVES, R_WIN, R_LOSE, R_BRIEF, R_SIDE, R_MONEY, R_ARRIVALS, R_WAVES, R_TRAIN, R_START, R_PLAN,
    R_ATTACKERS, R_NEUTRAL_TRAINS, R_TIME, R_WEATHER, R_RAIN, R_NUKE, R_FLIERS, R_FLY_COUNT, R_FLOOD, R_LIQUID, R_FROM, R_TO, R_AFTER, R_FOR,
    R_REPEAT, R_RAIN_WITH, R_WARNING, R_PREVIEW, R_MUSIC, R_SCRIPT, R_DELIVERY, R_DELIVERY_CAR, R_DELIVERY_PLACE, R_DELIVERY_RADIUS,
    R_DELIVERY_LOSE, R_PUMPKINS, R_PUMPKIN_LIMIT, R_DELIVERY_GOAL, R_DELIVERY_SHOW, R_DELIVERY_DROP, R_WIN_WHEN, R_COND_BEAT,
    R_WIN_ADD, R_LOSE_WHEN, R_COND_EVERYTHING, R_LOSE_ADD, R_GOALS_SHOWN, R_SELECTED, R_GOAL_TEXT, R_COND_SURVIVE, R_SURVIVE_MINUTES, R_COND_DESTROY_ALL, R_DESTROY_ALL_KIND,
    R_COND_TARGETS, R_COND_DEFEND, R_TARGETS_LIST, R_TARGETS_TAKE, R_TARGETS_HOW, R_COND_CAPTURE, R_CAPTURE_HOW,
    R_PVP, R_PVP_MONEY, R_PVP_UNITS, R_PVP_ATMOST, R_PVP_AFTER, R_VIEW, R_TEST_LEVEL, R_DAY_PART, R_DAY_FADE, ROWS
};
struct RowInfo {
    int row, page;
    Word label;
    std::vector<Word> words;
    Word tip;
};
const Word TIP_TEXT = {"MwTipText", "EDIT...: the text in a box over the game; a save writes it in capitals, 44 characters a line"};
const Word TIP_LEVEL = {"MwTipLevel2", "- +: by 1, held: again and again; a click on the number types one (0-400)"};
const Word TIP_SECONDS = {"MwTipSeconds2", "- +: by 1 s, held: again and again; a click on the number types one (0-3600 s)"};
const Word TIP_FLOOD = {"MwTipFlood", "Units under the water drown, the enemy's trains run to track it does not reach; closing this window lays "
                                      "the liquid's sheet over the map at the start level"};
const Word YES = {"WordYes", "YES"}, NO = {"WordNo", "NO"};
// the game's three levels, in the words of its main menu (strings.ini StrDiff1-3)
const Word LEVELS[3] = {{"LevelEasy", "EASY"}, {"LevelNormal", "NORMAL"}, {"LevelHard", "HARD"}};
const Word SIDES[4] = {{"MwSideGreen", "GREEN"}, {"MwSideRed", "RED"}, {"MwSideYellow", "YELLOW"}, {"MwSideBlack", "BLACK"}};
const uint32_t SIDE_COLOURS[4] = {0xff38b030, 0xffd02818, 0xffe8d020, 0xff181818};
const Word TIMES[4] = {{"TimeDay", "day"}, {"TimeEvening", "evening"}, {"TimeNight", "night"}, {"TimeMorning", "morning"}};
const Word WEATHERS[5] = {{"WeatherRain", "rain"}, {"WeatherSnow", "snow"}, {"WeatherClouds", "clouds"}, {"WeatherStorm", "storm clouds"},
                          {"WeatherMeteorites", "meteorites"}};
const Word RAINS[3] = {{"RainNever", "never"}, {"RainSometimes", "now and then"}, {"RainAlways", "all the time"}};
// The liquids that can rise: the kinds of water_layers.h's table, in its order.
struct Liquid {
    int nvid;
    Word name;
};
const std::vector<Liquid>& liquids() {
    static const std::vector<Liquid> list = [] {
        std::vector<Liquid> v;
        for (const water::Kind& k : water::KINDS) v.push_back({k.nvid, {k.key, k.english}});
        return v;
    }();
    return list;
}
std::vector<Word> liquid_words() {   // the row's label, then a word a kind
    std::vector<Word> v{{"MissionFloodKind", "Liquid:"}};
    for (const Liquid& k : liquids()) v.push_back(k.name);
    return v;
}
const int FLY_KINDS[] = {0, 268, 416, 422};

const std::vector<RowInfo>& rows() {
    static const std::vector<RowInfo> list = {
        {R_TITLE, PAGE_MISSION, {"MwTitle", "TITLE"}, {{"MissionMapTitle", "Title on the custom maps page:"}},
         {"MwTipTitle", "Title on the custom maps page: a click, then type, Enter (a custom map's is its name: Rename changes it)"}},
        {R_HEADER, PAGE_MISSION, {"MwHeader", "HEADER"}, {{"MissionHeader", "Briefing header:"}},
         {"MwTipHeader", "The briefing's header: a click, then type, Enter (a custom map's is its name)"}},
        {R_OBJECTIVES, PAGE_MISSION, {"MwObjectives", "OBJECTIVES"}, {{"MissionObjectives", "Objectives:"}}, TIP_TEXT},
        {R_WIN, PAGE_MISSION, {"MwWin", "WIN"}, {{"MissionWin", "Win:"}}, TIP_TEXT},
        {R_LOSE, PAGE_MISSION, {"MwLose", "LOSS"}, {{"MissionLose", "Lose:"}}, TIP_TEXT},
        {R_BRIEF, PAGE_BRIEF, {"MwBrief", "BRIEFING"}, {{"MissionBrief", "Briefing (a line --- starts the next page):"}},
         {"MwTipBrief", "EDIT...: the briefing's pages in a box over the game, a line --- starts the next page"}},
        {R_SIDE, PAGE_PLAYER, {"MwSide", "SIDE"}, {{"MissionSide", "Player's side:"}, SIDES[0], SIDES[1], SIDES[2], SIDES[3], {"SideGreen", "green (the game's)"},
          {"SideRed", "red (the enemy's colour)"}, {"SideYellow", "yellow (the neutrals' colour)"}, {"SideBlack", "black (the pirates' colour)"}},
         {"MwTipSide", "The player's side: the colours the player's army takes (it stays army 0, OURS)"}},
        {R_MONEY, PAGE_PLAYER, {"MwMoney", "MONEY"}, {{"MissionMoney", "Money at the start:"}},
         {"MwTipMoney2", "Money at the start: - + by 10 (Shift: 1), held: again and again; a click on the number types one (0-999999)"}},
        {R_ARRIVALS, PAGE_PLAYER, {"MwArrivals", "ARRIVALS"}, {{"MissionOpenArrivals", "Arrivals..."}},
         {"MwTipArrivals", "The trains that arrive: the Arrivals panel (also the row above the bar)"}},
        {R_WAVES, PAGE_PLAYER, {"MwWaves", "WAVES"}, {{"MissionWaves", "Player's reinforcement waves:"}},
         {"MwTipWaves2", "The authors' reinforcement: how many waves come (- + by 1; a click on the number types one, 0-99)"}},
        {R_TRAIN, PAGE_PLAYER, {"MwTrain", "THEIR TRAIN"}, {{"MissionTrain", "its train (VIDs, e.g. 5,20):"}},
         {"MwTipTrain", "The reinforcement's train: a click chooses a car (< > move it, X takes it away); + CAR adds one more "
                        "of the last, held: the units"}},
        {R_START, PAGE_ENEMY, {"MwStart", "START TRAINS"}, {{"MissionStartTrains", "Enemy trains at the start"}, {"MissionTypes", "Types"}},
         {"MwTipStart", "The enemy's trains at the start: each fights from its point or patrols between two - PICK, then a click on "
                        "the track"}},
        {R_PLAN, PAGE_ENEMY, {"MwPlan", "FACTORY PLAN"}, {{"MissionOpenPlan", "Plan..."}},
         {"MwTipPlan", "The enemy factory's plan: its panel, with the AI's settings"}},
        {R_ATTACKERS, PAGE_ENEMY, {"MwAttackers", "ATTACKERS"}, {{"MissionAttackers", "Enemy attackers at once:"}},
         {"MwTipAttackers2", "How many of the AI's trains attack at once: its factory builds while fewer do (- + by 1; a click on the number types one, 0-16)"}},
        {R_NEUTRAL_TRAINS, PAGE_ENEMY, {"MwNeutralTrains", "NEUTRAL TRAINS"},
         {{"AiNeutralHit", "FIRES"}, {"AiNeutralSpare", "ONLY WHEN HIT"}, {"CtxFiresNever", "NEVER"}},
         {"MwTipNeutralTrains", "The enemy at the neutrals' trains: its guns fire at them on their own, only once a fight between them "
                                "has begun (the default), or never - one rule for every neutral train of the map"}},
        {R_TIME, PAGE_WORLD, {"MwTime", "TIME OF DAY"}, {{"MissionStartAt", "Time of day at the start:"}, TIMES[0], TIMES[1], TIMES[2], TIMES[3]},
         {"MissionDayNote", "Then it goes on: day, evening, night, morning, 5 minutes each."}},
        {R_WEATHER, PAGE_WORLD, {"MwWeather", "WEATHER"},
         {{"MissionWeather", "Weather:"}, WEATHERS[0], WEATHERS[1], WEATHERS[2], WEATHERS[3], WEATHERS[4]},
         {"MissionWeatherNote", "Now and then: it comes and goes, about half a minute each. Clouds and storm clouds pass over the map."}},
        {R_RAIN, PAGE_WORLD, {"MwRain", "HOW OFTEN"}, {{"MissionRain", "How often:"}, RAINS[0], RAINS[1], RAINS[2]},
         {"MissionWeatherNote", "Now and then: it comes and goes, about half a minute each. Clouds and storm clouds pass over the map."}},
        {R_NUKE, PAGE_WORLD, {"MwLightning", "LIGHTNING"}, {{"MissionLightning", "Lightning"}},
         {"MissionLightningNote", "Flashes in a clear sky; with rain, only while it rains; none with snow, clouds or meteorites."}},
        {R_FLIERS, PAGE_WORLD, {"MwFliers", "FLIERS"}, {{"MissionFlies", "Fliers over the map:"}, {"FliesNone", "none"}},
         {"MwTipFliers", "Fliers over the map: while fewer are there, one more comes in from beyond an edge"}},
        {R_FLY_COUNT, PAGE_WORLD, {"MwFlyCount", "HOW MANY"}, {},
         {"MwTipFliers", "Fliers over the map: while fewer are there, one more comes in from beyond an edge"}},
        {R_FLOOD, PAGE_WATER, {"MwFlood", "RISING WATER"}, {{"MissionFlood", "Rising water, as in mission 15"}}, TIP_FLOOD},
        {R_LIQUID, PAGE_WATER, {"MwLiquid", "LIQUID"},
         liquid_words(),
         {"MwTipLiquid", "The liquid that rises: a kind the map has starts from its sheet's level"}},
        {R_FROM, PAGE_WATER, {"MwFloodFrom", "LEVEL FROM"}, {{"MissionFloodFrom", "Level from:"}}, TIP_LEVEL},
        {R_TO, PAGE_WATER, {"MwFloodTo", "LEVEL TO"}, {{"MissionFloodTo", "to:"}}, TIP_LEVEL},
        {R_AFTER, PAGE_WATER, {"MwFloodStart", "RISES AFTER"}, {{"MissionFloodStart", "Rises after (s):"}}, TIP_SECONDS},
        {R_FOR, PAGE_WATER, {"MwFloodTime", "RISES FOR"}, {{"MissionFloodTime", "for (s):"}}, TIP_SECONDS},
        {R_REPEAT, PAGE_WATER, {"MwFloodRepeat", "REPEATS"}, {{"MissionFloodRepeat", "Then falls and comes again"}}, TIP_FLOOD},
        {R_RAIN_WITH, PAGE_WATER, {"MwFloodRain", "RAIN WITH IT"}, {{"MissionFloodRain", "Rain with it"}}, TIP_FLOOD},
        {R_WARNING, PAGE_WATER, {"MwFloodText", "WARNING"}, {{"MissionFloodText", "Warning, 10 s before:"}},
         {"MwTipWarning", "The message 10 s before the water rises: a click, then type, Enter"}},
        {R_PREVIEW, PAGE_WATER, {"MwFloodKey", "F IN THE EDITOR: ITS PREVIEW"},
         {{"MissionFloodKey", "The preview of what the water floods: the F key in the editor (on / off)"}},
         {"MissionFloodKey", "The preview of what the water floods: the F key in the editor (on / off)"}},
        {R_MUSIC, PAGE_MUSIC, {"MwMusic", "PLAYED IN TURN"}, {{"MissionMusic", "Music, played in turn:"}, {"MwMusicAdd", "+ ADD..."}},
         {"MissionMusicNote", "From the first, again and again; one file plays on, an empty list means no music. mus00 is the victory's."}},
        {R_SCRIPT, PAGE_SCRIPT, {"MwWrites", "THE EDITOR WRITES THE SCRIPT"},
         {{"MissionWritesScript", "The editor writes the map's script (its marked blocks)"}},
         {"MwTipWrites", "No: the author's own script - a save writes nothing into it, also under a new name"}},
        // a car to bring (Delivery, editor_mission.h): the rows' order is the enum's
        {R_DELIVERY, PAGE_TRANSPORT, {"MwCondCar", "BRING A CAR"},
         {{"MwDelivery", "A CAR TO BRING"}, {"MissionDelivery", "Bring a car to a place: the mission is won"}},
         {"MwTipCondCar", "Won when a car of this kind of the player's reaches the place, or leaves the map through the exit"}},
        {R_DELIVERY_CAR, PAGE_TRANSPORT, {"MwDeliveryCar", "THE CAR"}, {{"MissionDeliveryCar", "The car to bring:"}},
         {"MwTipDeliveryCar", "< >: the kind of car, the golden gear car first; any of the player's of that kind will do"}},
        {R_DELIVERY_PLACE, PAGE_TRANSPORT, {"MwDeliveryPlace", "THE PLACE"}, {{"MissionDeliveryPlace", "Its place on the map:"}},
         {"MwTipDeliveryPlace", "PICK, then a click on the track where the car is to arrive; the right button or Esc come back"}},
        {R_DELIVERY_RADIUS, PAGE_TRANSPORT, {"MwDeliveryRadius", "WITHIN"}, {{"MissionDeliveryRadius", "Arrived within (px):"}},
         {"MwTipDeliveryRadius2", "- +: 5 px (Shift: 1 px); a click on the number types one (20-400); how near the place the car must come"}},
        {R_DELIVERY_LOSE, PAGE_TRANSPORT, {"MwCondCarLost", "THE CAR LOST"},
         {{"MwDeliveryLose", "LOST WITH IT"}, {"MwCondCargo", "CARGO TAKEN"},
          {"MissionDeliveryLose", "The mission is lost when the last such car is destroyed or taken"}},
         {"MwTipDeliveryLose", "Lost when no car of that kind of the player's is left - destroyed, or coupled into the enemy's train; "
                               "with IT LIES (the car's settings), when a train of another side takes its cargo"}},
        // the pumpkins (VID 545 of the palette, missions 4, 10 and 11): the rows' order is the enum's
        {R_PUMPKINS, PAGE_WORLD, {"MwPumpkins", "PUMPKINS"}, {{"MissionPumpkins", "Pumpkins spread over the map"}, {"Obj545", "Pumpkin"}},
         {"MwTipPumpkins", "YES: pumpkins grow on the map and seed themselves, up to AT MOST; put some down yourself (All objects > Pumpkin) to choose "
                        "where they start, otherwise a few start at random places. NO: placed ones burst once without seeds"}},
        {R_PUMPKIN_LIMIT, PAGE_WORLD, {"MwPumpkinLimit", "AT MOST"}, {{"MissionPumpkinLimit", "Pumpkins on the map at most:"}},
         {"MwTipPumpkinLimit2", "- +: 1; a click on the number types one (1-999); the seeds stop once this many pumpkins are on the map (the game's 20)"}},
        // the car to bring's goal and its mark (drawn on the TRANSPORT page between THE CAR and THE PLACE, and last)
        {R_DELIVERY_GOAL, PAGE_TRANSPORT, {"MwDeliveryGoal", "THE GOAL"},
         {{"MwDeliveryPoint", "A POINT"}, {"MwDeliveryExit", "AN EXIT"}, {"MissionDeliveryGoal", "The car is brought to a point or out of the map"}},
         {"MwTipDeliveryGoal", "A POINT: won when the car comes near the place; AN EXIT: won when it drives out of the map through the line "
                               "picked - the player's trains may pass it, one standing at its lights is driven out"}},
        {R_DELIVERY_SHOW, PAGE_TRANSPORT, {"MwDeliveryShow", "SHOW THE PLACE"}, {{"MissionDeliveryShow", "The place is shown to the player"}},
         {"MwTipDeliveryShow", "YES (a new rule's start): in the game a ring lies round the place and a dot blinks on the minimap; "
                               "NO for a puzzle. The objectives' text is still yours to write"}},
        // its cargo when it is destroyed (drawn before LOST WITH IT)
        {R_DELIVERY_DROP, PAGE_TRANSPORT, {"MwDeliveryDrop", "WHEN DESTROYED"},
         {{"MwDeliveryGone", "IS GONE"}, {"MwDeliveryLies", "IT LIES"}, {"MissionDeliveryDrop", "A destroyed car leaves its cargo on the track"}},
         {"MwTipDeliveryDrop", "IT LIES: a destroyed car leaves its cargo on the track - a train of any side with a repair car stops "
                               "at it and makes a new car with it for one mine; arrivals may come WHEN THE CARGO IS DROPPED to take it"}},
        // how the mission ends (EndRules): the WIN CONDITIONS page's two lists, the conditions in them, what is shown
        {R_WIN_WHEN, PAGE_TRANSPORT, {"MwWinWhen", "WIN WHEN"},
         {{"MwAny", "ANY"}, {"MwAll", "ALL"}, {"MissionWinWhen", "How the mission is won"}},
         {"MwTipWinWhen", "ANY: the first condition met wins; ALL: every one, each kept once met. A click on a condition: its settings below"}},
        {R_COND_BEAT, PAGE_TRANSPORT, {"MwCondBeat", "BEAT THE ENEMY"}, {{"MissionCondBeat", "The enemy has no units left"}},
         {"MwTipCondBeat", "The game's own rule: won when the enemy had units and has none left, and no more of its trains are to come"}},
        {R_WIN_ADD, PAGE_TRANSPORT, {"MwWinAdd", "ADD A WAY TO WIN"}, {{"MwCondAdd", "+ ADD"}},
         {"MwTipCondAdd", "+ ADD: a condition of a kind not in the list yet"}},
        {R_LOSE_WHEN, PAGE_TRANSPORT, {"MwLoseWhen", "LOSE WHEN"},
         {{"MwAny", "ANY"}, {"MwAll", "ALL"}, {"MissionLoseWhen", "How the mission is lost"}},
         {"MwTipLoseWhen", "ANY: the first way to lose ends the mission; ALL: every one. Lost and won at once is lost"}},
        {R_COND_EVERYTHING, PAGE_TRANSPORT, {"MwCondEverything", "LOSE EVERYTHING"}, {{"MissionCondEverything", "The player has nothing left"}},
         {"MwTipCondEverything", "The game's own rule: lost when the player had units and has none left, nor a factory, nor trains to come"}},
        {R_LOSE_ADD, PAGE_TRANSPORT, {"MwLoseAdd", "ADD A WAY TO LOSE"}, {{"MwCondAdd", "+ ADD"}},
         {"MwTipCondAdd", "+ ADD: a condition of a kind not in the list yet"}},
        {R_GOALS_SHOWN, PAGE_TRANSPORT, {"MwGoalsShown", "GOALS SHOWN"},
         {{"MwGoalsNo", "NO"}, {"MwGoalsStart", "AT START"}, {"MwGoalsAlways", "ALWAYS"}, {"MissionGoalsShown", "Objectives shown in the game"}},
         {"MwTipGoalsShown", "AT START: the objectives' text at the start and on O, as before; ALWAYS: the goals' lines at the top right too, "
                             "green once met, red once lost; NO: nothing is told"}},
        {R_SELECTED, PAGE_TRANSPORT, {"MwCondSelected", "THE CONDITION"}, {{"MwCondRemove", "REMOVE"}},
         {"MwTipCondSelected", "The settings of the condition picked in the lists; REMOVE takes it out"}},
        {R_GOAL_TEXT, PAGE_TRANSPORT, {"MwGoalText", "GOAL LINE"}, {{"MissionGoalText", "The goal's line at the top right"}},
         {"MwTipGoalText", "The condition's line in the goals' block (GOALS SHOWN ALWAYS); a click and typing, empty: the kind's own"}},
        {R_COND_SURVIVE, PAGE_TRANSPORT, {"MwCondSurvive", "SURVIVE"}, {{"MissionCondSurvive", "The player holds out so many minutes"}},
         {"MwTipCondSurvive", "Won when the mission has gone on so many minutes of the game's time (a pause stops it), whatever is "
                              "left - with LOSE WHEN the player may still lose before"}},
        {R_SURVIVE_MINUTES, PAGE_TRANSPORT, {"MwSurviveMinutes", "MINUTES"}, {{"MissionSurviveMinutes", "Minutes to hold out"}},
         {"MwTipSurviveMinutes2", "How long the player has to hold out: - and + a minute; a click on the number types one (1-240)"}},
        {R_COND_DESTROY_ALL, PAGE_TRANSPORT, {"MwCondDestroyAll", "DESTROY ALL"}, {{"MissionCondDestroyAll", "The enemy has none of a kind left"}},
         {"MwTipCondDestroyAll", "Won when the enemy (red) has nothing of the kind left - destroyed or taken; none on the map at the start "
                                 "is met at once"}},
        {R_DESTROY_ALL_KIND, PAGE_TRANSPORT, {"MwDestroyAllKind", "THE KIND"}, {{"MissionDestroyAllKind", "The kind to destroy"}},
         {"MwTipDestroyAllKind", "< > go through the kinds: the buildings, then the trains' cars and the mods' cars"}},
        {R_COND_TARGETS, PAGE_TRANSPORT, {"MwCondTargets", "DESTROY THE TARGETS"}, {{"MissionCondTargets", "Objects marked on the map to destroy"}},
         {"MwTipCondTargets", "Won when so many of the objects marked on the map (red crosshairs) are destroyed - one the player takes "
                              "counts as destroyed"}},
        {R_COND_DEFEND, PAGE_TRANSPORT, {"MwCondDefend", "THE TARGETS LOST"}, {{"MissionCondDefend", "Objects marked on the map to defend"}},
         {"MwTipCondDefend", "Lost when so many of the objects marked on the map (blue crosshairs) are destroyed - one the enemy takes "
                             "counts as lost"}},
        {R_TARGETS_LIST, PAGE_TRANSPORT, {"MwTargetsList", "THE TARGETS"}, {{"MissionTargetsList", "The targets marked on the map"}},
         {"MwTipTargetsList", "How many objects are marked; NEXT shows the next one on the map, CLEAR takes every mark away"}},
        {R_TARGETS_TAKE, PAGE_TRANSPORT, {"MwTargetsTake", "SELECTED"}, {{"MissionTargetsTake", "Take the selected objects as targets"}},
         {"MwTipTargetsTake", "TAKE marks the objects selected on the map (a click, Ctrl+click, a box) - only what can be destroyed, "
                              "16 at most; DROP takes the selected ones off the list"}},
        {R_TARGETS_HOW, PAGE_TRANSPORT, {"MwTargetsHow", "HOW MANY"}, {{"MissionTargetsHow", "How many targets must go"}},
         {"MwTipTargetsHow", "ANY: one is enough, ALL: every one; < > a number of them"}},
        {R_COND_CAPTURE, PAGE_TRANSPORT, {"MwCondCapture", "CAPTURE BUILDINGS"}, {{"MissionCondCapture", "Buildings to take from the others"}},
         {"MwTipCondCapture", "Won when the player has so many factories, repair points, forts and mines more than at the start - "
                              "taken from the enemy or the neutrals"}},
        {R_CAPTURE_HOW, PAGE_TRANSPORT, {"MwCaptureHow", "HOW MANY"}, {{"MissionCaptureHow", "How many buildings to capture"}},
         {"MwTipCaptureHow", "ALL: no such building left that is not the player's; < > a number, up to those on the map now"}},
        // a match map (Pvp, editor_mission.h): the rows' order is the enum's
        {R_PVP, PAGE_MULTIPLAYER, {"MwPvp", "MATCH MAP"}, {{"MissionPvp", "Match map (multiplayer)"}},
         {"MwTipPvp", "YES: this map is a match map: in a match both armies start with the money, the units and the limits below. NO: the map plays as it always did, also in a match"}},
        {R_PVP_MONEY, PAGE_MULTIPLAYER, {"MwPvpMoney", "START MONEY"}, {{"MissionPvpMoney", "Start money in a match"}},
         {"MwTipPvpMoney2", "- +: 10 (Shift: 1); a click on the number types one (0-999999); each army's money at the start of a match (the host's money in HOST GAME wins when given)"}},
        {R_PVP_UNITS, PAGE_MULTIPLAYER, {"MwPvpUnits", "UNITS"}, {{"MissionPvpUnits", "Units that can be built in a match"}},
         {"MwTipPvpUnits", "A click ticks a unit in or out: in a match every factory of armies 0 and 1 builds exactly the ticked units"}},
        {R_PVP_ATMOST, PAGE_MULTIPLAYER, {"MwPvpAtMost", "AT MOST"}, {{"MissionPvpAtMost", "At most of the unit clicked last"}},
         {"MwTipPvpAtMost2", "- +: 1; a click on the number types one (0-999); at most of the unit clicked last on the map, for both armies (0: no limit)"}},
        {R_PVP_AFTER, PAGE_MULTIPLAYER, {"MwPvpAfter", "AFTER"}, {{"MissionPvpAfter", "The unit after a time in a match"}},
         {"MwTipPvpAfter2", "- +: 10 s (Shift: 1 s); a click on the number types one (0-3600 s); in a match the unit can be built only after this time from the start (0: at the start); a click on its time at the icon types it too"}},
        // where the view starts (drawn on the PLAYER page after MONEY)
        {R_VIEW, PAGE_PLAYER, {"MwView", "START VIEW"},
         {{"MwViewSaved", "AS SAVED"}, {"MwViewHere", "HERE"}, {"MissionView", "Where the player's view starts"}},
         {"MwTipView", "HERE: the view starts with its middle where the middle of the view is now (the frame on the map and the "
                       "minimap); a click on the point shows it. AS SAVED: where the view stood at the save. The map's own script "
                       "may still move it"}},
        // the level Run the level plays at (568; drawn on the MISSION page last): this editor's, never saved
        {R_TEST_LEVEL, PAGE_MISSION, {"MwTestAt", "TEST AT"},
         {{"MwTestPlayers", "PLAYER'S"}, LEVELS[0], LEVELS[1], LEVELS[2], {"MissionTestAt", "The level Run the level plays at"}},
         {"MwTipTestAt", "The level Ctrl+R plays the map at, as the main menu's: the hit points, the enemy's attacks and the "
                         "map's ON LEVELS and WHEN THE LEVEL IS go by it. PLAYER'S: the main menu's own. Not saved in the map"}},
        // the day's parts and the light's change (565; drawn on the WORLD page under TIME OF DAY)
        {R_DAY_PART, PAGE_WORLD, {"MwDayPart", "EACH LASTS"}, {{"MissionDayPart", "Day, evening, night and morning each last:"}},
         {"MwTipDayPart", "- +: 30 s, with Shift 1 s; a click on the time types it (m:ss or seconds, 1:00-60:00); how long each "
                          "of day, evening, night and morning lasts (the game's own is 5:00)"}},
        {R_DAY_FADE, PAGE_WORLD, {"MwDayFade", "CHANGE OF LIGHT"}, {{"MissionDayFade", "The light changes over:"}},
         {"MwTipDayFade", "- +: 5 s, with Shift 1 s; a click on the time types it (m:ss or seconds, 0:05-1:00); how long the light "
                          "takes to change as each part begins (the game's own is 0:30, at most half a part)"}},
    };
    return list;
}

const RowInfo& row_info(int row) { return rows()[row]; }

// ---- the window's state ----

enum class Sub { None, MusicFiles, Templates };
int g_page = PAGE_MISSION;
Sub g_sub = Sub::None;
bool g_open = false;   // open (not stepped aside for a pick): closing it lays the water's sheet
Flood g_flood_at_open;
int g_music_sel = -1, g_music_first = 0, g_files_page = 0;
int g_train_first = 0, g_template_train = -1, g_template_page = 0;   // -1: a new train
int g_car = -1;   // the reinforcement's car chosen
int g_pvp_unit = 0;   // the match map's unit clicked last (its AT MOST)
std::string g_error;       // the last refusal, shown above the title (its page)
int g_lit_row = -1;        // the setting the search went to, lit until the next click
int g_part = 0;            // the part of the page shown (a page whose rows do not fit goes on to a next part)
int g_goto_row = -1;       // the search's setting: its part is shown next
float g_px = 0, g_py = 0, g_cw = 8, g_ch = 13;
PanelRows g_rows;
std::string g_hold_tip;

// a line typed in the window
int g_typing = 0;          // the setting typed (MS_...), 0 none
std::wstring g_typed;
size_t g_typed_max = 0;
bool g_key_down = false;   // a key went down in the window: its character is typed

// a step of the history under way (a [-] / [+] held is one step)
bool g_pending = false;
std::shared_ptr<const void> g_before;
MissionValues g_before_values;
bool g_before_own = false;
UiText g_what;

// [-] / [+]: steps again while held
struct Repeat {
    float l, t, r, b;
    std::function<void()> act;
};
std::vector<Repeat> g_repeats;
bool g_holding = false;
Repeat g_hold;
DWORD g_hold_since = 0, g_hold_last = 0;

// a start train's point picked on the map (or the car to bring's place: PICK_DELIVERY)
constexpr int PICK_DELIVERY = -2;
struct Pick {
    int train = -1;      // -1: a new train
    bool second = false; // the patrol's other end next
    bool patrol = false; // the pick was for PATROLS (the train becomes a patrol with its second point)
} g_pick;

// WIN CONDITIONS: the condition picked (GoalKind, -1 the first in the lists), + ADD open (1 the wins' list, 2 the losses')
int g_cond = -1;
int g_adding = 0;

// the search
std::string g_search;   // in the system's code page (an ANSI window's WM_CHAR)
bool g_search_on = false;
int g_found_pick = 0;

// ---- texts ----

std::string text(const Word& w) { return ui_text(w.key, w.english); }
std::string upper_text(const Word& w) { return ui_upper(ui_text(w.key, w.english)); }
std::string narrow_upper(const std::wstring& w) { return ui_upper(ui_narrow(w)); }

int to_int(const std::wstring& s, int fallback = 0) {
    wchar_t* end = nullptr;
    const long v = std::wcstol(s.c_str(), &end, 10);
    return end == s.c_str() ? fallback : static_cast<int>(v);
}

int value_of(int setting) { return to_int(mission_value(setting)); }
bool flag_of(int setting) { return mission_value(setting) == L"1"; }

std::vector<std::wstring> split(const std::wstring& s, const std::wstring& by) {
    std::vector<std::wstring> out;
    for (size_t a = 0;;) {
        const size_t b = s.find(by, a);
        out.push_back(s.substr(a, b == std::wstring::npos ? std::wstring::npos : b - a));
        if (b == std::wstring::npos) break;
        a = b + by.size();
    }
    return out;
}

std::vector<std::wstring> lines_of(const std::wstring& text) {
    std::vector<std::wstring> out = split(text, L"\n");
    for (std::wstring& l : out)
        if (!l.empty() && l.back() == L'\r') l.pop_back();
    return out;
}

std::vector<std::string> music_list() {
    std::vector<std::string> out;
    for (const std::wstring& name : split(mission_value(MS_MUSIC), L","))
        if (name.find_first_not_of(L' ') != std::wstring::npos) out.push_back(ui_narrow(name.substr(name.find_first_not_of(L' '))));
    return out;
}

std::wstring music_text(const std::vector<std::string>& list) {
    std::wstring out;
    for (const std::string& n : list) out += (out.empty() ? L"" : L", ") + ui_wide(n);
    return out;
}

// ---- a step of the history ----

void begin_step(const UiText& what) {
    g_what = what;
    if (g_pending) return;
    g_pending = true;
    g_before = mission_settings_state();
    g_before_values = mission_values();
    g_before_own = mission_own_script();
}

void end_step() {
    if (!g_pending) return;
    g_pending = false;
    if (!(mission_values() == g_before_values) || mission_own_script() != g_before_own) edit_commit_settings(g_what, g_before);
    g_before.reset();
}

int error_page(const std::string& error);   // below

// The values taken (true), or refused with the message on its page and in the status line.
bool apply(const MissionValues& values) {
    std::string english;
    const std::string error = mission_change(values, &english);
    if (error.empty()) {
        g_error.clear();
        return true;
    }
    g_error = error;
    const int page = error_page(english);
    if (page != g_page) {
        g_page = page;
        g_sub = Sub::None;
    }
    patch::log("mission window: refused - %s (page %d, %s)", english.c_str(), g_page + 1, PAGE_NAMES[g_page].english);
    edit_message_built([error, english] {
        const bool was = ui_english(false);
        ui_english(was);
        return was ? english : error;
    });
    return false;
}

// One change, one step.
void change(const UiText& what, const MissionValues& values) {
    begin_step(what);
    if (apply(values)) patch::log("mission window: %s", what.english);
    end_step();
}

void change_row(int row, const MissionValues& values) { change({row_info(row).label.key, row_info(row).label.english}, values); }

// The page of the setting an error is about, by its English text's start (up to its first number).
int error_page(const std::string& english) {
    struct ErrorPage {
        const char* start;
        int page;
    };
    static const ErrorPage LIST[] = {{"Money:", PAGE_PLAYER},           {"Reinforcement waves:", PAGE_PLAYER}, {"Fliers:", PAGE_WORLD},
                                     {"Music:", PAGE_MUSIC},            {"Rising water:", PAGE_WATER},         {"The title", PAGE_MISSION},
                                     {"A car to bring", PAGE_TRANSPORT},
                                     {"Enemy attackers", PAGE_ENEMY},   {"Enemy trains", PAGE_ENEMY},          {"At most ten", PAGE_ENEMY},
                                     {"Start money", PAGE_MULTIPLAYER}};
    for (const ErrorPage& e : LIST)
        if (english.compare(0, std::strlen(e.start), e.start) == 0) return e.page;
    return g_page;
}

// ---- the typed line ----

void typing_end(bool keep) {
    if (!g_typing) return;
    const int setting = g_typing;
    g_typing = 0;
    if (keep && g_typed != mission_value(setting)) {
        const int row = setting == MS_TITLE ? R_TITLE : setting == MS_HEADER ? R_HEADER : setting >= MS_GOAL_BEAT ? R_GOAL_TEXT : R_WARNING;
        change_row(row, {{setting, g_typed}});
    }
    g_typed.clear();
}

void typing_start(int setting, size_t max) {
    typing_end(true);
    g_typing = setting;
    g_typed = mission_value(setting);
    g_typed_max = max;
    g_key_down = false;
    patch::log("mission window: typing setting %d", setting);
}

// ---- the search ----
//
// Code page `cp`'s bytes as the search compares them: lower case, without their accents (FoldStringW's composite
// form), the Polish l with stroke as l - as the help's search compares them.
const wchar_t* fold_table(unsigned cp) {
    static std::map<unsigned, std::wstring> tables;
    std::wstring& t = tables[cp];
    if (t.empty()) {
        t.resize(256);
        for (int b = 0; b < 256; ++b) {
            const char c = static_cast<char>(b);
            wchar_t w = 0;
            if (MultiByteToWideChar(cp, 0, &c, 1, &w, 1) != 1) w = static_cast<wchar_t>(b);
            CharLowerBuffW(&w, 1);
            wchar_t base[4] = {};
            if (FoldStringW(MAP_COMPOSITE, &w, 1, base, 4) > 0) w = base[0];
            if (w == 0x142) w = L'l';
            t[b] = w;
        }
    }
    return t.c_str();
}

std::wstring folded(const std::string& s, unsigned cp) {
    const wchar_t* t = fold_table(cp);
    std::wstring out(s.size(), L' ');
    for (size_t i = 0; i < s.size(); ++i) out[i] = t[static_cast<unsigned char>(s[i])];
    return out;
}

std::vector<std::wstring> search_words() {
    std::vector<std::wstring> words;
    const std::wstring q = folded(g_search, GetACP());
    for (size_t a = 0; a < q.size();) {
        size_t b = q.find(L' ', a);
        if (b == std::wstring::npos) b = q.size();
        if (b > a) words.push_back(q.substr(a, b - a));
        a = b + 1;
    }
    return words;
}

// `w` at the start of a word of `text` (RAIN finds RAIN WITH IT, not TRAINS).
bool has_word(const std::wstring& text, const std::wstring& w) {
    for (size_t at = text.find(w); at != std::wstring::npos; at = text.find(w, at + 1))
        if (at == 0 || !IsCharAlphaNumericW(text[at - 1])) return true;
    return false;
}

// The settings that have every word typed (at a word's start), those whose label has them first, each in the
// pages' order.
std::vector<int> found_rows() {
    const std::vector<std::wstring> words = search_words();
    std::vector<int> labelled, worded;
    if (words.empty()) return labelled;
    const unsigned cp = language_codepage();
    for (const RowInfo& r : rows()) {
        if (r.row == R_ARRIVALS && !mission_arrivals().on) continue;   // only one of the two is shown
        if ((r.row == R_WAVES || r.row == R_TRAIN) && mission_arrivals().on) continue;
        const std::wstring label = folded(text(r.label), cp) + L" " + folded(r.label.english, 1252);
        std::wstring all = label;
        for (const Word& w : r.words) all += L" " + folded(text(w), cp) + L" " + folded(w.english, 1252);
        bool in_label = true, in_all = true;
        for (const std::wstring& w : words) {
            in_label = in_label && has_word(label, w);
            in_all = in_all && has_word(all, w);
        }
        if (in_label) labelled.push_back(r.row);
        else if (in_all) worded.push_back(r.row);
    }
    labelled.insert(labelled.end(), worded.begin(), worded.end());
    std::stable_sort(labelled.begin(), labelled.end(), [](int a, int b) { return row_info(a).page < row_info(b).page; });
    return labelled;
}

void search_clear() {
    g_search.clear();
    g_search_on = false;
    g_found_pick = 0;
}

void go_to_row(int row) {
    g_page = row_info(row).page;
    if (row == R_COND_BEAT) g_cond = GOAL_BEAT;   // WIN CONDITIONS: the row's condition picked
    else if (row == R_COND_EVERYTHING) g_cond = GOAL_EVERYTHING;
    else if (row == R_COND_SURVIVE || row == R_SURVIVE_MINUTES) g_cond = GOAL_SURVIVE;
    else if (row == R_COND_DESTROY_ALL || row == R_DESTROY_ALL_KIND) g_cond = GOAL_DESTROY_ALL;
    else if (row == R_COND_TARGETS) g_cond = GOAL_TARGETS;
    else if (row == R_COND_DEFEND) g_cond = GOAL_DEFEND;
    else if (row == R_COND_CAPTURE || row == R_CAPTURE_HOW) g_cond = GOAL_CAPTURE;
    else if ((row == R_TARGETS_LIST || row == R_TARGETS_TAKE || row == R_TARGETS_HOW) && g_cond != GOAL_DEFEND) g_cond = GOAL_TARGETS;
    else if (row == R_DELIVERY_LOSE) g_cond = GOAL_CAR_LOST;
    else if (row == R_DELIVERY || row == R_DELIVERY_CAR || row == R_DELIVERY_PLACE || row == R_DELIVERY_RADIUS || row == R_DELIVERY_GOAL ||
             row == R_DELIVERY_SHOW || row == R_DELIVERY_DROP)
        g_cond = GOAL_CAR;
    g_sub = Sub::None;
    g_lit_row = row;
    g_goto_row = row;   // the part that has it, once the page is measured
    g_error.clear();
    patch::log("mission window: the search goes to page %d (%s), the setting %s", g_page + 1, PAGE_NAMES[g_page].english,
               row_info(row).label.english);
    search_clear();
}

void search_char(WPARAM c) {
    if (c == VK_BACK && !g_search.empty()) g_search.pop_back();
    else if (c >= 32 && c != 127 && g_search.size() < 24 && !(g_search.empty() && c == ' ')) g_search += static_cast<char>(c);
    else return;
    g_search_on = true;
    g_found_pick = 0;
    g_error.clear();
    const std::vector<int> found = found_rows();
    std::string list;
    for (int r : found) list += std::string(list.empty() ? "" : ", ") + row_info(r).label.english + " (" + PAGE_NAMES[row_info(r).page].english + ")";
    patch::log("mission window: search \"%s\" - %u found%s%s", g_search.c_str(), static_cast<unsigned>(found.size()), found.empty() ? "" : ": ",
               list.c_str());
}

// ---- drawing a row ----
//
// Two columns on every page (the maintainer's wish of 2026-12-03): the labels on the left from col_x, and from
// value_x - one place a page, after its longest label - what each row offers, up to right_x (the frame's inside).
// A row's choices that do not fit go on in the next line at value_x again, never back under the labels; a choice
// wider than the whole values' column (a long word of a pack) gets a line of its own and ends at right_x, as far
// left as it needs (the label's line only when it leaves the label free); a text longer than the column (a name, a
// typed line, a note) is wrapped at its spaces into lines of the column. Lists (the start trains, the music, the
// search's finds, the sub-pages) are blocks of their own across both columns.

float col_x() {   // the settings' column: after the page list's widest name
    size_t widest = 8;
    for (const Word& p : PAGE_NAMES) widest = (std::max)(widest, std::strlen(ui_text(p.key, p.english)) + UI_CLICKABLE_EXTRA);
    return g_px + LEFT + (std::min<size_t>(widest, 16) + 1) * g_cw;
}
float right_x() { return g_px + LEFT + WIDTH * g_cw; }
int g_label = LABEL;   // the page's labels' column (label_column)
float value_x() { return col_x() + g_label * g_cw; }
float wrap_x() { return col_x() + 2 * g_cw; }   // a list's second line, indented under its first

// The labels' column of a page: after its longest label of up to LABEL_MAX characters (a longer one has its
// values on the next row), so the choices keep as much of the row as the page's language leaves them.
constexpr int LABEL_MAX = 16;
int label_column(int page) {
    size_t widest = 8;
    for (const RowInfo& r : rows())
        if (r.page == page && text(r.label).size() + 2 <= LABEL_MAX + 1) widest = (std::max)(widest, text(r.label).size() + 2);
    return static_cast<int>(widest);
}

// A text cut to the room left of the row from x (`reserve` characters kept: a choice's brackets) - only for a
// list's own lines (a start train's name, a found setting), never for a value.
std::string fit(const std::string& text, float x, int reserve = 0) {
    const int room = static_cast<int>((right_x() - x) / g_cw) - reserve;
    if (room <= 0) return "";
    return static_cast<int>(text.size()) <= room ? text : text.substr(0, (std::max)(0, room - 2)) + "..";
}

// ---- the page measured, then drawn: its rows (a label and what goes under it) and the parts it is shown in ----
//
// A page is first drawn quietly (PanelRows::quiet: nothing drawn or clickable) to learn where each row starts and
// ends; rows that do not fit between TOP and BOTTOM go on to the page's next part (its last line then holds
// [<] n / m [>]), a row never split. The strip counts the parts of every page ("6 / 11").
struct Unit {
    int row;
    float top, bottom;
};
std::vector<Unit>* g_measure = nullptr;   // measuring: the rows found
std::vector<Unit> g_units;                // the page drawn now, as measured this frame
int g_unit = -1;                          // the row being drawn
int g_draw_first = 0, g_draw_last = 1 << 30;   // the rows of the part shown (the others quiet)
float g_label_right = 0, g_label_y = 0;   // the label drawn last: where it ends, its line

// Drawing that stays quiet with the rows (fills, pictures, icons of the pages).
void fill(float l, float t, float r, float b, uint32_t argb) {
    if (!g_rows.quiet) edit_fill(l, t, r, b, argb);
}
void picture(int nvid, int frame, float x, float y, int step) {
    if (!g_rows.quiet) edit_draw_picture(nvid, frame, x, y, step);
}
bool icon(int nvid, float x, float y, int step) { return g_rows.quiet || palette_draw_icon(nvid, x, y, step); }

// The row's label (the search's one lit and underlined) and its tip over the row as measured (else `band` rows); the
// x of its values - on the next row when the label is longer than its column (y moves down; not for a row of no
// values).
// A row (a unit of the page's parts) starts at y: measured, or drawn only when the part shown has it.
void begin_unit(float y, int row) {
    ++g_unit;
    if (g_measure) g_measure->push_back({row, y - ROW / 2, y + ROW / 2});
    else g_rows.quiet = g_unit < g_draw_first || g_unit > g_draw_last;
    g_rows.kind = "list";
}

float label(float& y, int row, int band = 1, bool values = true) {
    begin_unit(y, row);
    const RowInfo& r = row_info(row);
    const std::string words = text(r.label) + (values ? ":" : "");
    const bool lit = row == g_lit_row;
    g_rows.kind = values ? "label" : "note";   // a row of no values: its words alone, across both columns
    if (!values && col_x() + words.size() * g_cw > right_x()) {   // a long note: its lines across both columns
        const size_t width = static_cast<size_t>((right_x() - col_x()) / g_cw);
        std::string line;
        for (size_t a = 0; a <= words.size();) {
            size_t b = words.find(' ', a);
            if (b == std::string::npos) b = words.size();
            const std::string word = words.substr(a, b - a);
            a = b + 1;
            if (!line.empty() && line.size() + 1 + word.size() > width) {
                g_rows.put(col_x(), y, line, lit);
                y += ROW;
                line.clear();
            }
            line += (line.empty() ? "" : " ") + word;
        }
        g_label_right = g_rows.put(col_x(), y, line, lit) - g_cw;
    } else {
        g_label_right = g_rows.put(col_x(), y, words, lit) - g_cw;
    }
    g_label_y = y;
    g_rows.kind = "value";
    if (lit) fill(col_x(), y - g_ch / 2 + g_ch, col_x() + words.size() * g_cw - g_cw, y - g_ch / 2 + g_ch + 2, 0xe0f0e080);
    float height = band * ROW;
    if (!g_measure && g_unit >= 0 && g_unit < static_cast<int>(g_units.size()))
        height = g_units[g_unit].bottom - g_units[g_unit].top;
    g_rows.tip(col_x() - 4, y - ROW / 2, right_x(), y - ROW / 2 + height, ui_text(r.tip.key, r.tip.english));
    if (values && static_cast<int>(words.size()) + 1 > g_label) y += ROW;
    return value_x();
}

// Where an item `width` px wide goes from x in the values' column (`edge` its left edge): on the line, on the next at
// the edge, or - wider than the column - on a line of its own ending at the right edge (its line or the next).
float place(float x, float& y, float width, float edge) {
    const float room = right_x() - edge;
    if (width > room + 0.5f) {   // wider than the column
        if (x > edge + 0.5f) y += ROW;   // not first on its line: the next
        x = right_x() - width;
        if (std::fabs(y - g_label_y) < 1 && x < g_label_right + g_cw) {   // it would cover the label: the next line
            y += ROW;
            x = right_x() - width;
        }
        return (std::max)(x, col_x());
    }
    if (x > edge + 0.5f && x + width > right_x() + 0.5f) {
        y += ROW;
        x = edge;
    }
    return x;
}

// A choice (with `act`) or a value's text from x; one that would run past the row goes on in the next row at the
// values' column (or at `edge` in a list).
float choice(float x, float& y, const std::string& words, bool set, std::function<void()> act, float edge = -1) {
    const float width = (words.size() + (act ? UI_CLICKABLE_EXTRA : 0)) * g_cw;
    const bool wide = width > right_x() - (edge < 0 ? value_x() : edge) + 0.5f;
    const float at = place(x, y, width, edge < 0 ? value_x() : edge);
    const std::string kind = g_rows.kind;
    if (wide) g_rows.kind = "wide";   // the test log's word for it
    const float next = g_rows.put(at, y, words, set, std::move(act));
    g_rows.kind = kind;
    return wide ? right_x() + g_cw : next;   // nothing after a wide one
}

// A text wrapped at its spaces into lines of the values' column from x (the first) and value_x (the others), each
// line one text - or, with `act`, clickable over it (a typed line). The y of its last line.
void wrapped(float x, float& y, const std::string& text, std::function<void()> act = nullptr, bool lit = false) {
    const size_t width = static_cast<size_t>((right_x() - value_x()) / g_cw);
    std::vector<std::string> lines(1);
    for (size_t a = 0; a <= text.size();) {
        size_t b = text.find(' ', a);
        if (b == std::string::npos) b = text.size();
        std::string word = text.substr(a, b - a);
        while (word.size() > width) {   // a word longer than the column: broken at the column
            if (!lines.back().empty()) lines.emplace_back();
            lines.back() = word.substr(0, width);
            lines.emplace_back();
            word = word.substr(width);
        }
        if (!lines.back().empty() && lines.back().size() + 1 + word.size() > width) lines.emplace_back();
        lines.back() += (lines.back().empty() ? "" : " ") + word;
        a = b + 1;
    }
    if (lines.size() > 1 && lines.back().empty()) lines.pop_back();
    if (x > value_x() + 0.5f && x + lines[0].size() * g_cw > right_x() + 0.5f) {
        y += ROW;
        x = value_x();
    }
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i) {
            y += ROW;
            x = value_x();
        }
        const float end = g_rows.put(x, y, lines[i], lit);
        if (act) g_rows.area(x - 2, y - ROW / 2, end - g_cw + 2, y + ROW / 2, act, lines[i].c_str());
    }
}

// [-] n [+]: a click a step of `step`, with Shift 1 - the smallest unit, Shift the finer step in every panel (changes.md
// 589) -, held again and again, within min..max; a click on n types it (NumberInput, changes.md 479: held to min..max,
// the status line says so). Each change one step of the history.
// The typed input of the row's number: its id among the inputs and what it sets (the PvP icons' corners open the
// AT MOST / AFTER rows' own).
std::string number_id(int row, int setting) { return "mission:" + std::to_string(row) + ":" + std::to_string(setting); }
// The row's value held to min..max: a step of the history begun (a held - / + goes on in it until the button is let go).
void set_number(int row, int setting, int min, int max, int value) {
    const int next = (std::max)(min, (std::min)(max, value));
    if (next == value_of(setting)) return;
    begin_step({row_info(row).label.key, row_info(row).label.english});
    if (!apply({{setting, std::to_wstring(next)}})) g_holding = false;
}
NumberInput number_input(int row, int setting, int min, int max, bool time = false) {
    NumberInput in;
    in.time = time;   // seconds typed as m:ss or plain (the day's length, 565)
    in.name = row_info(row).label.english;
    in.value = value_of(setting);
    in.min = min;
    in.max = max;
    in.set = [row, setting, min, max](int value) {   // a number typed: its own step, ended at once (Enter is no click)
        set_number(row, setting, min, max, value);
        end_step();
    };
    return in;
}

float number(float x, float& y, int row, int setting, const std::string& shown, int step, int min, int max, bool time = false) {
    const NumberInput in = number_input(row, setting, min, max, time);
    const auto set = [row, setting, min, max](int value) { set_number(row, setting, min, max, value); };
    auto by = [set, setting, step](int sign) {
        return [set, setting, step, sign] { set(value_of(setting) + sign * (edit_shift_down() ? 1 : step)); };
    };
    x = place(x, y, (2 * (1 + UI_CLICKABLE_EXTRA) + shown.size() + 2) * g_cw, value_x());   // the three together
    // each sign a choice of the rows (lit under the mouse, found by the test steps) and an area that repeats
    const auto sign = [&](float at, const char* t, std::function<void()> act) {
        if (!g_rows.quiet) g_repeats.push_back({at - 2, y - ROW / 2, at + (std::strlen(t) + UI_CLICKABLE_EXTRA) * g_cw + 2, y + ROW / 2, act});
        return g_rows.put(at, y, t, false, act);
    };
    x = sign(x, "-", by(-1));
    if (g_rows.quiet) {
        x = g_rows.put(x, y, shown);
    } else {   // the number: lit under the mouse and while its input is open, a click opens it
        const std::string id = number_id(row, setting);
        const bool open = number_field::here(id, in);
        const std::string text = open ? number_field::text(shown.size()) : shown;
        const float l = x - 2, t = y - ROW / 2, r = x + text.size() * g_cw + 2, b = y + ROW / 2;
        g_rows.area(l, t, r, b, [id, in] { number_field::start(id, in); }, shown.c_str());
        x = g_rows.put(x, y, text, open || g_rows.hover(l, t, r, b));
    }
    return sign(x, "+", by(1));
}

// A setting of two answers, YES and NO.
float yes_no(float x, float& y, int row, int setting) {
    const bool on = flag_of(setting);
    x = choice(x, y, text(YES), on, [row, setting] { change_row(row, {{setting, L"1"}}); });
    return choice(x, y, text(NO), !on, [row, setting] { change_row(row, {{setting, L"0"}}); });
}

// A line typed in the window: [ITS TEXT], a click and typing; lit with its cursor while typed. Not editable: shown.
// Longer than the values' column: its lines there, each clickable.
void typed_line(float x, float& y, int setting, size_t max, bool editable) {
    if (g_typing == setting) {
        wrapped(x, y, narrow_upper(g_typed) + (GetTickCount() / 400 % 2 ? " " : "_"), nullptr, true);
        return;
    }
    const std::string value = narrow_upper(mission_value(setting));
    if (!editable) {
        wrapped(x, y, value);
        return;
    }
    const std::string shown = value.empty() ? std::string("...") : value;
    auto act = [setting, max] { typing_start(setting, max); };
    if (x + (shown.size() + UI_CLICKABLE_EXTRA) * g_cw <= right_x() + 0.5f) g_rows.put(x, y, shown, false, act);
    else wrapped(x, y, shown, act);
}

// A long text: [EDIT...] after its label, its first `lines` lines under it in the values' column.
float long_text(float y, int row, int setting, int lines);   // below: needs text_box

// ---- the long texts' box: a Windows dialog over the game, in the green colours of the game's menus ----
//
// The colours where Win32 controls take them (WM_CTLCOLOR...): the dark green field, the menu font's green, the
// box darker with the lit text; the push buttons drawn here (a dark plate in a green frame, lit under a press).
// The text box is the Edit 1001 and OK / Cancel the ids 1 / 2 (the test step Q types into it and presses OK).
const COLORREF COL_BACK = RGB(24, 56, 22), COL_FIELD = RGB(10, 30, 10), COL_TEXT = RGB(150, 222, 126), COL_LIT = RGB(226, 255, 210),
               COL_OFF = RGB(84, 124, 74), COL_FRAME = RGB(120, 186, 98);
constexpr int ID_TEXT = 1001, ID_NOTE = 1002;
struct BoxLook {
    HBRUSH back = nullptr, field = nullptr;
};
BoxLook g_look;
struct BoxData {
    std::wstring text;
};

INT_PTR box_colour(UINT m, HDC dc, HWND control) {
    const bool box = GetDlgCtrlID(control) == ID_TEXT;
    SetBkColor(dc, box ? COL_FIELD : COL_BACK);
    SetTextColor(dc, box ? COL_LIT : GetDlgCtrlID(control) == ID_NOTE ? COL_OFF : COL_TEXT);
    (void)m;
    return reinterpret_cast<INT_PTR>(box ? g_look.field : g_look.back);
}

void box_button(const DRAWITEMSTRUCT& d) {
    const HDC dc = d.hDC;
    RECT r = d.rcItem;
    const bool pressed = (d.itemState & ODS_SELECTED) != 0;
    const HBRUSH plate = CreateSolidBrush(pressed ? RGB(52, 104, 44) : COL_FIELD);
    FillRect(dc, &r, plate);
    DeleteObject(plate);
    const HBRUSH frame = CreateSolidBrush((d.itemState & ODS_FOCUS) ? COL_LIT : COL_FRAME);
    FrameRect(dc, &r, frame);
    DeleteObject(frame);
    wchar_t t[64] = L"";
    GetWindowTextW(d.hwndItem, t, 64);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, COL_LIT);
    DrawTextW(dc, t, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

INT_PTR CALLBACK box_proc(HWND dialog, UINT m, WPARAM w, LPARAM l) {
    BoxData* data = reinterpret_cast<BoxData*>(GetWindowLongPtrW(dialog, DWLP_USER));
    switch (m) {
    case WM_INITDIALOG:
        SetWindowLongPtrW(dialog, DWLP_USER, l);
        data = reinterpret_cast<BoxData*>(l);
        g_look.back = CreateSolidBrush(COL_BACK);
        g_look.field = CreateSolidBrush(COL_FIELD);
        SetDlgItemTextW(dialog, ID_TEXT, data->text.c_str());
        SetFocus(GetDlgItem(dialog, ID_TEXT));
        SendDlgItemMessageW(dialog, ID_TEXT, EM_SETSEL, 0, 0);
        return FALSE;
    case WM_DESTROY:
        if (g_look.back) DeleteObject(g_look.back);
        if (g_look.field) DeleteObject(g_look.field);
        g_look = BoxLook();
        return FALSE;
    case WM_CTLCOLORDLG:
        return reinterpret_cast<INT_PTR>(g_look.back);
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORBTN:
        return g_look.back ? box_colour(m, reinterpret_cast<HDC>(w), reinterpret_cast<HWND>(l)) : FALSE;
    case WM_DRAWITEM:
        box_button(*reinterpret_cast<const DRAWITEMSTRUCT*>(l));
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(w) == IDOK && data) {
            HWND item = GetDlgItem(dialog, ID_TEXT);
            std::wstring t(GetWindowTextLengthW(item) + 1, L'\0');
            t.resize(GetWindowTextW(item, &t[0], static_cast<int>(t.size())));
            data->text = t;
            EndDialog(dialog, 1);
            return TRUE;
        }
        if (LOWORD(w) == IDCANCEL) {
            EndDialog(dialog, 0);
            return TRUE;
        }
        return FALSE;
    default:
        return FALSE;
    }
}

// The long text of `setting` in the box; OK writes it back as one step of the history, Cancel leaves it.
void text_box(int row, int setting) {
    typing_end(true);
    end_step();
    const RowInfo& r = row_info(row);
    BoxData data{mission_value(setting)};
    const std::wstring label = r.words.empty() ? ui_wide(text(r.label)) : ui_wtext(r.words[0].key, r.words[0].english);
    std::wstring title = ui_wtext(r.label.key, r.label.english);
    const std::wstring name = mission_value(MS_TITLE);
    if (!name.empty()) title += L" - " + name;
    patch::log("mission window: the box of %s opened", r.label.english);
    const bool ok = editor_dialog([&](HWND owner) {
        using namespace dialog;
        DialogTemplate t(title.c_str(), 300, 232);
        t.item(STATIC, label.c_str(), -1, SS_LEFT, 8, 6, 284, 10);
        t.item(EDIT, L"", ID_TEXT, MULTILINE, 8, 18, 284, 178);
        t.item(STATIC, ui_wtext("MissionManaged", "The texts are written in capitals, 44 characters a line, when the map is saved.").c_str(),
               ID_NOTE, SS_LEFT, 8, 198, 180, 26);
        t.item(BUTTON, ui_wtext("ButtonOk", "OK").c_str(), IDOK, BS_OWNERDRAW | WS_TABSTOP, 192, 210, 48, 14);
        t.item(BUTTON, ui_wtext("ButtonCancel", "Cancel").c_str(), IDCANCEL, BS_OWNERDRAW | WS_TABSTOP, 244, 210, 48, 14);
        return DialogBoxIndirectParamW(GetModuleHandleW(nullptr), t.get(), owner, box_proc, reinterpret_cast<LPARAM>(&data)) == 1;
    });
    if (!ok) {
        patch::log("mission window: the box of %s - Cancel", r.label.english);
        return;
    }
    patch::log("mission window: the box of %s - OK, %u characters", r.label.english, static_cast<unsigned>(data.text.size()));
    if (data.text != mission_value(setting)) change_row(row, {{setting, data.text}});
}

// A long text's first lines in the values' column from y on (the next line each): its own lines wrapped at their
// spaces to the column, at most `lines` of them (or down to `bottom`), the last with ".." when there is more - what
// EDIT... shows whole.
float excerpt(float y, const std::vector<std::wstring>& text, int lines, float bottom = 1e9f) {
    const size_t width = static_cast<size_t>((right_x() - value_x()) / g_cw);
    std::vector<std::string> out;
    for (const std::wstring& raw : text) {
        const std::string line = narrow_upper(raw);
        std::string cur;
        for (size_t a = 0; a <= line.size();) {
            size_t b = line.find(' ', a);
            if (b == std::string::npos) b = line.size();
            std::string word = line.substr(a, b - a);
            a = b + 1;
            if (word.empty()) continue;
            while (word.size() > width) {
                if (!cur.empty()) out.push_back(cur);
                out.push_back(word.substr(0, width));
                cur.clear();
                word = word.substr(width);
            }
            if (!cur.empty() && cur.size() + 1 + word.size() > width) {
                out.push_back(cur);
                cur.clear();
            }
            cur += (cur.empty() ? "" : " ") + word;
        }
        if (!cur.empty()) out.push_back(cur);
    }
    int shown = 0;
    for (size_t i = 0; i < out.size() && shown < lines && y + ROW <= bottom; ++i, ++shown) {
        y += ROW;
        std::string line = out[i];
        const bool more = i + 1 < out.size() && (shown + 1 == lines || y + 2 * ROW > bottom);
        if (more) line = (line.size() + 2 > width ? line.substr(0, width - 2) : line) + "..";
        g_rows.put(value_x(), y, line);
    }
    if (out.empty() && lines > 0) {
        y += ROW;
        g_rows.put(value_x(), y, ui_text("MwEmpty", "- NONE -"));
    }
    return y;
}

float long_text(float y, int row, int setting, int lines) {
    float x = label(y, row, 1 + lines);
    choice(x, y, ui_text("MwEdit", "EDIT..."), false, [row, setting] { text_box(row, setting); });
    std::vector<std::wstring> all = lines_of(mission_value(setting));
    while (!all.empty() && all.back().empty()) all.pop_back();
    return excerpt(y, all, lines) + ROW;
}

// ---- the pages ----

float draw_mission_page(float y) {
    const bool named = mission_titled_by_name();
    float x = label(y, R_TITLE);
    typed_line(x, y, MS_TITLE, 24, !named);
    y += ROW;
    x = label(y, R_HEADER);
    typed_line(x, y, MS_HEADER, 30, !named);
    y += ROW * 1.5f;
    y = long_text(y, R_OBJECTIVES, MS_OBJECTIVES, 2) + ROW / 2;
    y = long_text(y, R_WIN, MS_WIN, 1) + ROW / 2;
    y = long_text(y, R_LOSE, MS_LOSE, 1) + ROW / 2;
    // TEST AT (568): no setting of the map - this editor's choice for Run the level, no step of the history
    x = label(y, R_TEST_LEVEL);
    const int now = editor_test_level_choice();
    x = choice(x, y, upper_text(row_info(R_TEST_LEVEL).words[0]), now == 0, [] { editor_set_test_level(0); });
    for (int level = 1; level <= 3; ++level)
        x = choice(x, y, upper_text(LEVELS[level - 1]), now == level, [level] { editor_set_test_level(level); });
    return y + ROW;
}

float draw_brief_page(float y) {
    const std::vector<std::wstring> pages = split(mission_value(MS_BRIEF), L"\r\n---\r\n");
    float x = label(y, R_BRIEF, 12);
    const int count = mission_value(MS_BRIEF).empty() ? 0 : static_cast<int>(pages.size());
    x = choice(x, y, ui_printf(ui_format("MwBriefPages", "%d PAGES"), count), false, nullptr);
    choice(x, y, ui_text("MwEdit", "EDIT..."), false, [] { text_box(R_BRIEF, MS_BRIEF); });
    // the first page's lines under it, down to the window's last line
    return excerpt(y, count ? lines_of(pages[0]) : std::vector<std::wstring>(), 99, g_py + BOTTOM + ROW / 2) + ROW;
}
// The reinforcement's train (a map without arrivals): its cars as icons, a click chooses one - < > move it, X takes
// it away -, + CAR adds one more of the last, held the units' strip.
std::vector<int> train_cars() {
    std::vector<int> cars;
    for (const std::wstring& v : split(mission_value(MS_TRAIN), L","))
        if (to_int(v) > 0) cars.push_back(to_int(v));
    return cars;
}

void set_train(const std::vector<int>& cars) {
    std::wstring t;
    for (int c : cars) t += (t.empty() ? L"" : L",") + std::to_wstring(c);
    change_row(R_TRAIN, {{MS_TRAIN, t}});
}

float draw_train(float y) {
    float x = label(y, R_TRAIN, 3);
    const std::vector<int> cars = train_cars();
    const int n = static_cast<int>(cars.size());
    if (g_car >= n) g_car = -1;
    // what goes for the train (or the car chosen) on the label's line in the values' column, the icons under it
    if (g_car < 0) {
        x = place(x, y, (std::strlen(ui_text("ArrAddCar", "+ CAR")) + UI_CLICKABLE_EXTRA) * g_cw, value_x());
        if (!g_rows.quiet)
            g_rows.hold_text(x, y, ui_text("ArrAddCar", "+ CAR"),
                             [] {
                                 std::vector<int> c = train_cars();
                                 c.push_back(c.empty() ? 5 : c.back());
                                 set_train(c);
                             },
                             hold_units(), [](int v) {
                                 std::vector<int> c = train_cars();
                                 c.push_back(v);
                                 set_train(c);
                             });
    } else {
        auto move = [](int by) {
            return [by] {
                std::vector<int> c = train_cars();
                const int to = g_car + by;
                if (g_car < 0 || to < 0 || to >= static_cast<int>(c.size())) return;
                std::swap(c[g_car], c[to]);
                g_car = to;
                set_train(c);
            };
        };
        x = choice(x, y, "<", false, move(-1));
        x = choice(x, y, ">", false, move(1));
        if (n > 1)
            choice(x, y, "X", false, [] {
                std::vector<int> c = train_cars();
                if (g_car >= 0 && g_car < static_cast<int>(c.size()) && c.size() > 1) c.erase(c.begin() + g_car);
                g_car = -1;
                set_train(c);
            });
    }
    const float cy = y + ROW / 2 + ICON / 2;
    float ix = value_x();
    const int shown = (std::max)(1, static_cast<int>((right_x() - ix) / ICON));
    for (int i = 0; i < n && i < shown; ++i) {
        const float cx = ix + ICON / 2;
        if (!icon(cars[i], cx, cy, STEP - 1)) g_rows.put(ix + 4, cy, std::to_string(cars[i]));
        if (i == g_car || g_rows.hover(ix, cy - ICON / 2, ix + ICON, cy + ICON / 2)) picture(VID_FRAME, 0, cx, cy, STEP);
        g_rows.area(ix, cy - ICON / 2, ix + ICON, cy + ICON / 2, [i] { g_car = g_car == i ? -1 : i; }, ("car " + std::to_string(i + 1)).c_str());
        ix += ICON;
    }
    return y + ICON + ROW;
}

float draw_player_page(float y) {
    float x = label(y, R_SIDE, 2);
    const int side = value_of(MS_SIDE);
    for (int s = 0; s < 4; ++s) {   // each with its colour's square before it (clickable too)
        const std::string words = text(SIDES[s]);
        x = place(x, y, (words.size() + UI_CLICKABLE_EXTRA + 1) * g_cw, value_x());
        fill(x + 1, y - 4, x + g_cw - 1, y + 4, 0xff90a080);
        fill(x + 2, y - 3, x + g_cw - 2, y + 3, SIDE_COLOURS[s]);
        auto act = [s] { change_row(R_SIDE, {{MS_SIDE, std::to_wstring(s)}}); };
        g_rows.area(x, y - ROW / 2, x + g_cw - 2, y + ROW / 2, act, (words + " colour").c_str());
        x = g_rows.put(x + g_cw, y, words, side == s, act);
    }
    y += ROW * 1.5f;
    x = label(y, R_MONEY);
    number(x, y, R_MONEY, MS_MONEY, std::to_string(value_of(MS_MONEY)), 10, 0, 999999);
    y += ROW * 1.5f;
    // where the view starts: AS SAVED (the HEAD's camera), the map maker's point - a click shows it - and HERE, the middle
    // of the view now (the map behind the window); the frame on the map and the minimap while the window is open
    x = label(y, R_VIEW);
    {
        int vx = 0, vy = 0;
        const bool own = mission_start_view(vx, vy);
        x = choice(x, y, ui_text("MwViewSaved", "AS SAVED"), !own, [] { change_row(R_VIEW, {{MS_VIEW, L"0"}}); });
        x = choice(x, y, ui_text("MwViewHere", "HERE"), false, [] {
            int hx = 0, hy = 0;
            if (edit_view_middle(hx, hy))
                change_row(R_VIEW, {{MS_VIEW, L"1"}, {MS_VIEW_X, std::to_wstring(hx)}, {MS_VIEW_Y, std::to_wstring(hy)}});
        });
        if (own) choice(x, y, ui_printf("%d, %d", vx, vy), true, [vx, vy] { edit_view_to(vx, vy); });
    }
    y += ROW * 1.5f;
    if (mission_arrivals().on) {   // the trains that arrive: the Arrivals panel
        x = label(y, R_ARRIVALS);
        x = choice(x, y, std::to_string(mission_arrivals().list.size()), false, nullptr);
        choice(x, y, ui_text("MwOpenArrivals", "ARRIVALS..."), false, [] {
            end_step();
            panel_open_arrivals();
        });
        return y + ROW;
    }
    x = label(y, R_WAVES);
    number(x, y, R_WAVES, MS_WAVES, std::to_string(value_of(MS_WAVES)), 1, 0, 99);
    y += ROW * 1.5f;
    return draw_train(y);
}
std::string train_name(const EnemyTrain& t) {
    const int type = mission_type_number(t.type);
    for (const TrainTemplate& tpl : mission_train_templates())
        if (tpl.type == type) return ui_text(tpl.key, tpl.english);
    return ui_upper(mission_type_name(t.type));
}

void set_start(const std::vector<EnemyTrain>& list) { change_row(R_START, {{MS_START, mission_start_text(list)}}); }

void pick(int train, bool patrol) {
    typing_end(true);
    end_step();
    g_pick.train = train;
    g_pick.patrol = patrol;
    g_pick.second = patrol;
    if (g_open) {   // stepping aside: what closing does (the water's sheet), the window comes back after the pick
        if (!(mission_flood() == g_flood_at_open)) edit_flood_sheet(true);
        g_open = false;
    }
    if (train == PICK_DELIVERY) patch::log("mission window: pick the %s of the car to bring", flag_of(MS_DELIVERY_EXIT) ? "exit" : "place");
    else if (train < 0) patch::log("mission window: pick a point for a new start train");
    else patch::log("mission window: pick a point for start train %d%s", train + 1, patrol ? " (its patrol's other end)" : "");
    edit_pick_mission(patrol);
}

constexpr int TRAINS_SHOWN = 3;

float draw_enemy_page(float y) {
    const std::vector<EnemyTrain>& list = mission_start();
    const int n = static_cast<int>(list.size());
    float x = label(y, R_START);
    choice(x, y, ui_text("ArrNew", "+ NEW"), false, [] { pick(-1, false); });
    g_train_first = (std::max)(0, (std::min)(g_train_first, n - 1));
    g_train_first -= g_train_first % TRAINS_SHOWN;
    if (!n) {
        y += ROW;
        wrapped(value_x(), y, ui_text("MwNoTrains", "NONE: + NEW, THEN A CLICK ON THE TRACK"));
    }
    y += ROW;
    // the trains: a list across both columns, each train a row of the page's parts
    for (int i = g_train_first; i < n && i < g_train_first + TRAINS_SHOWN; ++i) {
        const EnemyTrain& t = list[i];
        const float ix = col_x() + g_cw, edge = ix + g_cw;   // its second and third lines a character in
        begin_unit(y, R_START);
        // its name and [X]; [TEMPLATE...] [FIGHTS] [PATROLS]; where, [PICK]
        g_rows.put(ix, y, fit(std::to_string(i + 1) + ". " + train_name(t), ix, 4));
        g_rows.put(right_x() - 3 * g_cw, y, "X", false, [i] {
            std::vector<EnemyTrain> l = mission_start();
            if (i < static_cast<int>(l.size())) l.erase(l.begin() + i);
            set_start(l);
        });
        y += ROW;
        float cx = choice(edge, y, ui_text("ArrTemplates", "TEMPLATE..."), false, [i] {
            g_sub = Sub::Templates;
            g_template_train = i;
            g_template_page = 0;
        }, edge);
        cx = choice(cx, y, ui_text("MwFights", "FIGHTS"), !t.patrol, [i] {
            std::vector<EnemyTrain> l = mission_start();
            if (i < static_cast<int>(l.size())) l[i].patrol = false;
            set_start(l);
        }, edge);
        choice(cx, y, ui_text("MwPatrols", "PATROLS"), t.patrol, [i] { pick(i, true); }, edge);
        y += ROW;
        const std::string where = t.patrol ? ui_printf("%d,%d - %d,%d", t.x1, t.y1, t.x2, t.y2)
                                           : ui_printf(ui_format("MwFightsFrom", "FROM %d,%d"), t.x1, t.y1);
        cx = choice(edge, y, where, false, nullptr, edge);
        choice(cx, y, ui_text("ArrPick", "PICK"), false, [i] { pick(i, false); }, edge);
        y += ROW;
        if (i + 1 == (std::min)(n, g_train_first + TRAINS_SHOWN) && n > TRAINS_SHOWN) {   // the list's own pages
            const int pages = (n + TRAINS_SHOWN - 1) / TRAINS_SHOWN;
            float px = g_rows.put(col_x() + g_cw, y, "<", false, [] { g_train_first = (std::max)(0, g_train_first - TRAINS_SHOWN); });
            px = g_rows.put(px, y, ui_printf("%d/%d", g_train_first / TRAINS_SHOWN + 1, pages));
            g_rows.put(px, y, ">", false, [] { g_train_first += TRAINS_SHOWN; });
            y += ROW;
        }
    }
    // the factory's plan and the attackers
    int plan = 0;
    for (const FactoryTrain& q : mission_factories().queue) plan += !q.factory && !(q.fx || q.fy);
    x = label(y, R_PLAN);
    x = choice(x, y, ui_printf(ui_format("MwPlanTrains", "%d TRAINS"), plan), false, nullptr);
    choice(x, y, ui_text("MwOpenPlan", "PLAN..."), false, [] {
        end_step();
        edit_open_enemy_factory();
    });
    y += ROW;
    x = label(y, R_ATTACKERS);
    number(x, y, R_ATTACKERS, MS_LIMIT, std::to_string(value_of(MS_LIMIT)), 1, 0, 16);
    y += ROW;
    // whether the enemy's guns take the neutrals' trains as targets on their own: the value of NEUTRAL TRAINS: on an
    // enemy factory's AI screen (AiKnobs.neutral_trains: FIRES `#define NEUTRAL_TRAINS 1`, which the runner turns into
    // SetEnemyCanAttackNeutralTrains(1); NEVER `#define NEUTRAL_TRAINS_NEVER 1`, read by factions.cpp) - one value, two
    // places to set it, this one on every map: a map without an enemy factory had none (a player's report, 2026-12-18)
    x = label(y, R_NEUTRAL_TRAINS);
    const int stance = mission_factories().ai.neutral_trains;   // 0 ONLY WHEN HIT, 1 FIRES, 2 NEVER
    const auto set = [](int on) {
        end_step();
        const FactoryState before = mission_factories();
        mission_factories().ai.neutral_trains = on;
        if (!(mission_factories() == before)) edit_commit_factories({"OpAiKnob", "AI setting"}, before);
    };
    x = choice(x, y, ui_text("AiNeutralHit", "FIRES"), stance == 1, [set] { set(1); });
    x = choice(x, y, ui_text("AiNeutralSpare", "ONLY WHEN HIT"), stance == 0, [set] { set(0); });
    choice(x, y, ui_text("CtxFiresNever", "NEVER"), stance == 2, [set] { set(2); });
    return y + ROW;
}
float draw_world_page(float y) {
    float x = label(y, R_TIME, 2);
    const int time = value_of(MS_TIME);
    for (int i = 0; i < 4; ++i)
        x = choice(x, y, ui_upper(text(TIMES[i])), time == i + 1, [i] { change_row(R_TIME, {{MS_TIME, std::to_wstring(i + 1)}}); });
    y += ROW;
    // how long each part of the day lasts, and the light's change as one begins (m:ss); Shift the finer step (589's rule)
    x = label(y, R_DAY_PART);
    number(x, y, R_DAY_PART, MS_DAY_PART, mission_day_parts_shown(), 30, DAY_PART_MIN, DAY_PART_MAX, true);
    y += ROW;
    x = label(y, R_DAY_FADE);
    const int fade = value_of(MS_DAY_FADE);
    number(x, y, R_DAY_FADE, MS_DAY_FADE, ui_printf("%d:%02d", fade / 60, fade % 60), 5, DAY_FADE_MIN, DAY_FADE_MAX, true);
    y += ROW;
    x = label(y, R_WEATHER, 3);
    const int weather = value_of(MS_WEATHER);
    for (int i = 0; i < 5; ++i)
        x = choice(x, y, ui_upper(text(WEATHERS[i])), weather == i, [i] { change_row(R_WEATHER, {{MS_WEATHER, std::to_wstring(i)}}); });
    y += ROW;
    x = label(y, R_RAIN, 2);
    const int rain = value_of(MS_RAIN);
    for (int i = 0; i < 3; ++i)
        x = choice(x, y, ui_upper(text(RAINS[i])), rain == i, [i] { change_row(R_RAIN, {{MS_RAIN, std::to_wstring(i)}}); });
    y += ROW;
    x = label(y, R_NUKE);
    yes_no(x, y, R_NUKE, MS_NUKE);
    y += ROW;
    x = label(y, R_FLIERS, 2);
    const int kind = value_of(MS_FLIES);
    std::vector<int> kinds(std::begin(FLY_KINDS), std::end(FLY_KINDS));
    if (std::find(kinds.begin(), kinds.end(), kind) == kinds.end()) kinds.push_back(kind);   // a kind of the script's own
    for (int v : kinds) {
        const char* name = v ? object_name(v) : nullptr;
        const std::string words = !v ? ui_upper(ui_text("FliesNone", "none")) : name ? ui_upper(name) : ui_printf("VID %d", v);
        x = choice(x, y, words, kind == v, [v] {
            const int count = value_of(MS_FLY_COUNT);
            change_row(R_FLIERS, {{MS_FLIES, std::to_wstring(v)}, {MS_FLY_COUNT, std::to_wstring(v && count <= 0 ? 5 : count)}});
        });
    }
    y += ROW;
    if (kind) {
        x = label(y, R_FLY_COUNT);
        number(x, y, R_FLY_COUNT, MS_FLY_COUNT, std::to_string(value_of(MS_FLY_COUNT)), 1, 1, FLY_MAX);
        y += ROW;
    }
    // the pumpkins: whether they spread, and up to how many (shown dim while they do not)
    x = label(y, R_PUMPKINS);
    yes_no(x, y, R_PUMPKINS, MS_PUMPKINS);
    y += ROW;
    x = label(y, R_PUMPKIN_LIMIT);
    const std::string limit = std::to_string(value_of(MS_PUMPKIN_LIMIT));
    if (flag_of(MS_PUMPKINS)) number(x, y, R_PUMPKIN_LIMIT, MS_PUMPKIN_LIMIT, limit, 1, 1, PUMPKINS_MAX);
    else choice(x, y, limit, false, nullptr);
    return y + ROW;
}

// The rising liquid chosen: a kind the map has starts from its sheet's level.
void choose_liquid(int nvid) {
    MissionValues v{{MS_FLOOD_KIND, std::to_wstring(nvid)}};
    const int level = map_water_level(nvid);
    if (level >= 0) {
        v[MS_FLOOD_FROM] = std::to_wstring(level);
        if (value_of(MS_FLOOD_TO) <= level) v[MS_FLOOD_TO] = std::to_wstring((std::min)(FLOOD_MAX_Z, level + 30));
    }
    change_row(R_LIQUID, v);
}

float draw_water_page(float y) {
    float x = label(y, R_FLOOD);
    yes_no(x, y, R_FLOOD, MS_FLOOD);
    y += ROW;
    const bool on = flag_of(MS_FLOOD);
    // its settings: chosen only while it is on (shown dim otherwise, as the old dialog's boxes were greyed)
    x = label(y, R_LIQUID, 2);
    const int nvid = value_of(MS_FLOOD_KIND);
    // the kinds as pictures of their tiles (VID 944, as the Water tool's row shows them): the chosen one's name on the
    // label's row, the pictures on a band under it (from wrap_x: five do not fit after the label), the chosen one
    // framed, each named over it under the mouse; as words when the atlas has no such pictures
    bool pictures = true;
    for (const Liquid& k : liquids()) pictures = pictures && water_tile_icon(k.nvid) >= 0;
    if (pictures) {
        for (const Liquid& k : liquids())
            if (k.nvid == nvid) choice(x, y, ui_upper(text(k.name)), false, nullptr);
        // the pictures in the values' column under the label's line, as many a line as fit
        float cy = y + ROW / 2 + ICON / 2;
        float ix = value_x();
        for (const Liquid& k : liquids()) {
            const bool set = k.nvid == nvid;
            if (!on && !set) continue;
            if (ix > value_x() + 0.5f && ix + ICON > right_x() + 0.5f) {
                ix = value_x();
                cy += ICON;
            }
            const float cx = ix + ICON / 2;
            picture(VID_ICONS, water_tile_icon(k.nvid), cx, cy, STEP - 1);
            if (set || (on && g_rows.hover(ix, cy - ICON / 2, ix + ICON, cy + ICON / 2))) picture(VID_FRAME, 0, cx, cy, STEP);
            if (on) {
                g_rows.area(ix, cy - ICON / 2, ix + ICON, cy + ICON / 2, [k] { choose_liquid(k.nvid); }, k.name.english);
                g_rows.tip(ix, cy - ICON / 2, ix + ICON, cy + ICON / 2, ui_upper(text(k.name)), true);
            }
            ix += ICON;
        }
        y = cy + ICON / 2 - ROW / 2;
    } else
        for (const Liquid& k : liquids()) {
            const std::string words = ui_upper(text(k.name));
            if (!on) {
                if (k.nvid == nvid) choice(x, y, words, false, nullptr);
                continue;
            }
            x = choice(x, y, words, k.nvid == nvid, [k] { choose_liquid(k.nvid); });
        }
    y += ROW;
    struct Num {
        int row, setting, step, min, max;
        bool seconds;
    };
    const Num nums[] = {{R_FROM, MS_FLOOD_FROM, 1, 0, FLOOD_MAX_Z, false},
                        {R_TO, MS_FLOOD_TO, 1, 0, FLOOD_MAX_Z, false},
                        {R_AFTER, MS_FLOOD_START, 1, 0, 3600, true},
                        {R_FOR, MS_FLOOD_TIME, 1, 1, 3600, true}};
    for (const Num& n : nums) {
        x = label(y, n.row);
        const int v = value_of(n.setting);
        const std::string shown = n.seconds ? ui_printf("%d S", v) : std::to_string(v);
        if (on) number(x, y, n.row, n.setting, shown, n.step, n.min, n.max);
        else choice(x, y, shown, false, nullptr);
        y += ROW;
    }
    for (const int row : {R_REPEAT, R_RAIN_WITH}) {
        x = label(y, row);
        const int setting = row == R_REPEAT ? MS_FLOOD_REPEAT : MS_FLOOD_RAIN;
        if (on) yes_no(x, y, row, setting);
        else choice(x, y, text(flag_of(setting) ? YES : NO), false, nullptr);
        y += ROW;
    }
    x = label(y, R_WARNING);
    typed_line(x, y, MS_FLOOD_TEXT, 44, on);
    y += ROW;
    label(y, R_PREVIEW, 1, false);
    return y + ROW;
}

// ---- WIN CONDITIONS (PAGE_TRANSPORT; EndRules, editor_mission.h) ----
//
// Two lists - WIN WHEN and LOSE WHEN, each ANY / ALL, its conditions one a row (a click picks one: its settings under the
// lists) and + ADD for a kind not in it yet - then GOALS SHOWN, then the picked condition's settings: its name and
// REMOVE, the car to bring's rows for BRING A CAR, and its line in the goals' block. The conditions are today's settings:
// BEAT THE ENEMY and LOSE EVERYTHING the template's rules (on unless switched off), BRING A CAR the car to bring
// (MS_DELIVERY), THE CAR LOST its LOST WITH IT (MS_DELIVERY_LOSE; CARGO TAKEN when its cargo lies).
const Word COND_NAMES[GOAL_KINDS] = {{"MwCondBeat", "BEAT THE ENEMY"}, {"MwCondCar", "BRING A CAR"},
                                     {"MwCondEverything", "LOSE EVERYTHING"}, {"MwCondCarLost", "THE CAR LOST"},
                                     {"MwCondSurvive", "SURVIVE"}, {"MwCondDestroyAll", "DESTROY ALL"},
                                     {"MwCondTargets", "DESTROY THE TARGETS"}, {"MwCondDefend", "THE TARGETS LOST"},
                                     {"MwCondCapture", "CAPTURE BUILDINGS"}};
const int COND_ROWS[GOAL_KINDS] = {R_COND_BEAT,    R_DELIVERY,         R_COND_EVERYTHING, R_DELIVERY_LOSE,
                                   R_COND_SURVIVE, R_COND_DESTROY_ALL, R_COND_TARGETS,    R_COND_DEFEND, R_COND_CAPTURE};
const int GOAL_SETTINGS[GOAL_KINDS] = {MS_GOAL_BEAT, MS_GOAL_CAR, MS_GOAL_EVERYTHING, MS_GOAL_CAR_LOST, MS_GOAL_SURVIVE,
                                       MS_GOAL_DESTROY_ALL, MS_GOAL_TARGETS, MS_GOAL_DEFEND, MS_GOAL_CAPTURE};
const std::vector<int> WIN_KINDS = {GOAL_BEAT, GOAL_CAR, GOAL_SURVIVE, GOAL_DESTROY_ALL, GOAL_TARGETS, GOAL_CAPTURE};   // WIN WHEN's, in its order
const std::vector<int> LOSE_KINDS = {GOAL_EVERYTHING, GOAL_CAR_LOST, GOAL_DEFEND};                       // LOSE WHEN's

bool cond_in(int kind) {
    switch (kind) {
    case GOAL_BEAT: return flag_of(MS_END_BEAT);
    case GOAL_CAR: return flag_of(MS_DELIVERY);
    case GOAL_EVERYTHING: return flag_of(MS_END_EVERYTHING);
    case GOAL_SURVIVE: return value_of(MS_END_SURVIVE) > 0;
    case GOAL_DESTROY_ALL: return value_of(MS_END_DESTROY_ALL) > 0;
    case GOAL_TARGETS: return value_of(MS_END_TARGETS) > 0;
    case GOAL_DEFEND: return value_of(MS_END_DEFEND) > 0;
    case GOAL_CAPTURE: return value_of(MS_END_CAPTURE) > 0;
    default: return flag_of(MS_DELIVERY) && flag_of(MS_DELIVERY_LOSE);
    }
}
bool cond_can_add(int kind) {
    if (std::find(WIN_KINDS.begin(), WIN_KINDS.end(), kind) != WIN_KINDS.end() &&
        std::count_if(WIN_KINDS.begin(), WIN_KINDS.end(), cond_in) >= 4)
        return false;   // the goals' block has four slots for the wins
    return !cond_in(kind) && (kind != GOAL_CAR_LOST || flag_of(MS_DELIVERY));
}

// DESTROY ALL's kinds: the buildings (the factory, the repair point, the fort, the mine), the trains' cars and the
// mods' cars (hold_units), and the map's own if it is another.
std::vector<int> destroy_kinds() {
    std::vector<int> list = {102, 104, 162, 165};
    for (int v : hold_units())
        if (std::find(list.begin(), list.end(), v) == list.end()) list.push_back(v);
    const int now = value_of(MS_END_DESTROY_ALL);
    if (now > 0 && std::find(list.begin(), list.end(), now) == list.end()) list.push_back(now);
    return list;
}
// DESTROY THE TARGETS / THE TARGETS LOST: the marks of the map (target_mark.h), the setting with HOW MANY (a number,
// TARGETS_ALL every one).
int targets_mark(int kind) { return kind == GOAL_DEFEND ? target_mark::DEFEND : target_mark::DESTROY; }
int targets_setting(int kind) { return kind == GOAL_DEFEND ? MS_END_DEFEND : MS_END_TARGETS; }
int targets_row(int kind) { return kind == GOAL_DEFEND ? R_COND_DEFEND : R_COND_TARGETS; }
// "ALL OF 5", "2 OF 5", "ANY OF 5"
std::string targets_what(int kind) {
    const int how = value_of(targets_setting(kind)), marked = static_cast<int>(target_mark::list(targets_mark(kind)).size());
    const std::string many = how >= TARGETS_ALL ? ui_text("MwAll", "ALL") : how == 1 ? ui_text("MwAny", "ANY") : std::to_string(how);
    return ui_printf(ui_format("MwTargetsOf", "%s OF %d"), many.c_str(), marked);
}
int g_next_target = 0;   // NEXT's place in the list

// TAKE: the selected objects that can be destroyed marked (16 a kind at most); the status line says what was taken
// and what was not, and why.
void targets_take(int kind) {
    const int mark = targets_mark(kind);
    const std::vector<uint8_t*> selected = edit_selected_objects();
    int taken = 0, skipped = 0, already = 0, over = 0;
    int count = static_cast<int>(target_mark::list(mark).size());
    for (uint8_t* o : selected) {
        if (!target_mark::can(o)) ++skipped;
        else if (target_mark::kind(o) == mark) ++already;
        else if (count >= target_mark::MAX) ++over;
        else {
            target_mark::set(o, mark);
            ++taken;
            ++count;
        }
    }
    target_mark::counted_now();
    patch::log("mission window: TAKE for %s - %u selected: %d taken, %d skipped (nothing can destroy them), %d already, %d over the "
               "limit; %d in the list",
               COND_NAMES[kind].english, static_cast<unsigned>(selected.size()), taken, skipped, already, over, count);
    if (selected.empty()) {
        edit_message_built([] { return ui_text("MsgTargetsNoneSelected", "select the objects on the map first: a click, Ctrl+click or a box"); });
        return;
    }
    const bool destroy = kind == GOAL_TARGETS;
    edit_message_built([=] {
        return ui_printf(ui_format(destroy ? "MsgTargetsTaken" : "MsgDefendTaken",
                                   destroy ? "targets to destroy: %d taken, %d skipped (nothing can destroy them: no hit points), %d "
                                             "already, %d over the limit of 16 - %d in all; one you take counts as destroyed"
                                           : "targets to defend: %d taken, %d skipped (nothing can destroy them: no hit points), %d "
                                             "already, %d over the limit of 16 - %d in all; one the enemy takes counts as lost"),
                         taken, skipped, already, over, count);
    });
}

// DROP: the selected ones off the list; CLEAR: every one.
void targets_drop(int kind, bool all) {
    const int mark = targets_mark(kind);
    std::vector<uint8_t*> objects;
    if (all)
        for (const target_mark::Target& t : target_mark::list(mark)) objects.push_back(t.o);
    else
        objects = edit_selected_objects();
    int dropped = 0;
    for (uint8_t* o : objects)
        if (target_mark::kind(o) == mark) {
            target_mark::set(o, 0);
            ++dropped;
        }
    target_mark::counted_now();
    const int left = static_cast<int>(target_mark::list(mark).size());
    patch::log("mission window: %s for %s - %d off the list, %d left", all ? "CLEAR" : "DROP", COND_NAMES[kind].english, dropped, left);
    edit_message_built([=] { return ui_printf(ui_format("MsgTargetsDropped", "targets: %d taken off the list, %d left"), dropped, left); });
}

// NEXT: the view to the next target, the status line says which.
void targets_next(int kind) {
    const std::vector<target_mark::Target> list = target_mark::list(targets_mark(kind));
    if (list.empty()) return;
    const int i = (g_next_target++ % static_cast<int>(list.size()) + static_cast<int>(list.size())) % static_cast<int>(list.size());
    const target_mark::Target& t = list[static_cast<size_t>(i)];
    using SetPosition_t = void(__fastcall*)(void* world, void* edx, float x, float y, int mode);
    if (void* w = *reinterpret_cast<void**>(0x4a9d38))   // the world: SetPosition (0x41c680), the view's middle there
        reinterpret_cast<SetPosition_t>(0x41c680)(w, nullptr, t.x, t.y - t.z, 0);
    const char* name = object_name(t.nvid);
    const std::string what = name ? ui_upper(name) : ui_printf("VID %d", t.nvid);
    const int n = static_cast<int>(list.size()), x = static_cast<int>(t.x), y = static_cast<int>(t.y);
    patch::log("mission window: NEXT target %d of %d - VID %d at %d,%d", i + 1, n, t.nvid, x, y);
    edit_message_built([=] { return ui_printf(ui_format("MsgTargetsNext", "target %d of %d: %s at %d,%d"), i + 1, n, what.c_str(), x, y); });
}

std::string cond_name(int kind) {
    if (kind == GOAL_CAR_LOST && flag_of(MS_DELIVERY_DROP)) return ui_text("MwCondCargo", "CARGO TAKEN");
    return text(COND_NAMES[kind]);
}

// The car to bring (Delivery): the kinds of car the row steps through - the mods' cars first (a car made to be carried
// is most likely one of them: the gear platform of examples/mods/gear-car), then the player's cars of the Vehicles
// palette (hold_units: the locomotives, the cars), and the map's own if it is another.
std::vector<int> delivery_cars() {
    std::vector<int> list = mods_cars();
    for (int v : hold_units())
        if (std::find(list.begin(), list.end(), v) == list.end()) list.push_back(v);
    const int now = value_of(MS_DELIVERY_VID);
    if (now > 0 && std::find(list.begin(), list.end(), now) == list.end()) list.push_back(now);
    return list;
}

void cond_add(int kind) {
    g_adding = 0;
    g_cond = kind;
    switch (kind) {
    case GOAL_BEAT: change_row(R_COND_BEAT, {{MS_END_BEAT, L"1"}}); break;
    case GOAL_EVERYTHING: change_row(R_COND_EVERYTHING, {{MS_END_EVERYTHING, L"1"}}); break;
    case GOAL_CAR_LOST: change_row(R_DELIVERY_LOSE, {{MS_DELIVERY_LOSE, L"1"}}); break;
    case GOAL_SURVIVE: change_row(R_COND_SURVIVE, {{MS_END_SURVIVE, std::to_wstring(SURVIVE_DEFAULT)}}); break;
    case GOAL_DESTROY_ALL: change_row(R_COND_DESTROY_ALL, {{MS_END_DESTROY_ALL, std::to_wstring(destroy_kinds().front())}}); break;
    case GOAL_TARGETS: change_row(R_COND_TARGETS, {{MS_END_TARGETS, std::to_wstring(TARGETS_ALL)}}); break;   // ALL, as at first
    case GOAL_DEFEND: change_row(R_COND_DEFEND, {{MS_END_DEFEND, L"1"}}); break;                              // ANY: one lost
    case GOAL_CAPTURE: change_row(R_COND_CAPTURE, {{MS_END_CAPTURE, std::to_wstring(TARGETS_ALL)}}); break;     // ALL, as at first
    default: {
        // no place yet - a map that had no such rule: the place starts shown (SHOW THE PLACE YES, which the author may
        // turn off, for a puzzle); a map saved with the rule keeps its own choice
        const bool fresh = !value_of(MS_DELIVERY_X) && !value_of(MS_DELIVERY_Y);
        MissionValues values = {{MS_DELIVERY, L"1"}};
        if (value_of(MS_DELIVERY_VID) <= 0) values[MS_DELIVERY_VID] = std::to_wstring(delivery_cars().front());   // no kind yet: the first offered
        if (fresh) values[MS_DELIVERY_SHOW] = L"1";
        change_row(R_DELIVERY, values);
        if (fresh) pick(PICK_DELIVERY, false);   // no place yet: pick it at once
    }
    }
}

void cond_remove(int kind) {
    g_cond = -1;
    switch (kind) {
    case GOAL_BEAT: change_row(R_COND_BEAT, {{MS_END_BEAT, L"0"}}); break;
    case GOAL_EVERYTHING: change_row(R_COND_EVERYTHING, {{MS_END_EVERYTHING, L"0"}}); break;
    case GOAL_CAR_LOST: change_row(R_DELIVERY_LOSE, {{MS_DELIVERY_LOSE, L"0"}}); break;
    case GOAL_SURVIVE: change_row(R_COND_SURVIVE, {{MS_END_SURVIVE, L"0"}}); break;
    case GOAL_DESTROY_ALL: change_row(R_COND_DESTROY_ALL, {{MS_END_DESTROY_ALL, L"0"}}); break;
    case GOAL_TARGETS: change_row(R_COND_TARGETS, {{MS_END_TARGETS, L"0"}}); break;   // the marks stay (CLEAR takes them away)
    case GOAL_DEFEND: change_row(R_COND_DEFEND, {{MS_END_DEFEND, L"0"}}); break;
    case GOAL_CAPTURE: change_row(R_COND_CAPTURE, {{MS_END_CAPTURE, L"0"}}); break;
    default: change_row(R_DELIVERY, {{MS_DELIVERY, L"0"}}); break;
    }
}

// A condition of a list: its name a choice (the picked one set), what it watches after it in the values' column.
void cond_row(float& y, int kind) {
    const int row = COND_ROWS[kind];
    begin_unit(y, row);
    const RowInfo& r = row_info(row);
    const bool lit = row == g_lit_row;
    g_rows.kind = "label";
    const std::string name = cond_name(kind);
    const float end = g_rows.put(col_x(), y, name, g_cond == kind, [kind] {
        g_cond = kind;
        g_adding = 0;
        patch::log("mission window: the condition %s picked", COND_NAMES[kind].english);
    });
    if (lit) fill(col_x(), y - g_ch / 2 + g_ch, end - g_cw, y - g_ch / 2 + g_ch + 2, 0xe0f0e080);
    g_rows.tip(col_x() - 4, y - ROW / 2, right_x(), y + ROW / 2, ui_text(r.tip.key, r.tip.english));
    g_rows.kind = "value";
    std::string what;
    switch (kind) {
    case GOAL_BEAT: what = ui_text("MwCondBeatWhat", "NO ENEMY LEFT"); break;
    case GOAL_EVERYTHING: what = ui_text("MwCondEverythingWhat", "NOTHING LEFT"); break;
    case GOAL_CAR_LOST: what = ui_printf("VID %d", value_of(MS_DELIVERY_VID)); break;
    case GOAL_SURVIVE: what = ui_printf(ui_format("MwSurviveMin", "%d MIN"), value_of(MS_END_SURVIVE)); break;
    case GOAL_DESTROY_ALL: what = ui_printf("VID %d", value_of(MS_END_DESTROY_ALL)); break;
    case GOAL_TARGETS:
    case GOAL_DEFEND: what = targets_what(kind); break;
    case GOAL_CAPTURE: {   // "ALL OF 6", "2 OF 6": of the buildings that are not the player's now
        const int how = value_of(MS_END_CAPTURE);
        const std::string many = how >= TARGETS_ALL ? ui_text("MwAll", "ALL") : std::to_string(how);
        what = ui_printf(ui_format("MwTargetsOf", "%s OF %d"), many.c_str(), target_mark::buildings_not_players());
        break;
    }
    default: {
        const int px = value_of(MS_DELIVERY_X), py = value_of(MS_DELIVERY_Y);
        const bool exit = flag_of(MS_DELIVERY_EXIT);
        const bool placed = (px || py) && (!exit || value_of(MS_DELIVERY_LX) || value_of(MS_DELIVERY_LY));
        what = !placed ? ui_text("MwDeliveryNoPlace", "NONE YET")
               : exit  ? ui_printf(ui_format("MwDeliveryExitAt", "EXIT %d, %d"), px, py)
                       : ui_printf("%d, %d", px, py);
    }
    }
    choice((std::max)(value_x(), end), y, what, false, nullptr);
    y += ROW;
}

// + ADD under a list (1 the wins', 2 the losses'), open: the kinds that may come in, and CANCEL; none: no row.
void add_row(float& y, int row, int list) {
    std::vector<int> kinds;
    for (int k : list == 1 ? WIN_KINDS : LOSE_KINDS)
        if (cond_can_add(k)) kinds.push_back(k);
    if (kinds.empty()) return;
    begin_unit(y, row);
    const RowInfo& r = row_info(row);
    g_rows.tip(col_x() - 4, y - ROW / 2, right_x(), y + ROW / 2, ui_text(r.tip.key, r.tip.english));
    if (g_adding != list) {
        g_rows.put(col_x(), y, ui_text("MwCondAdd", "+ ADD"), false, [list] { g_adding = list; });
    } else {
        float x = col_x();
        for (int k : kinds) x = choice(x, y, cond_name(k), false, [k] { cond_add(k); }, col_x());
        choice(x, y, ui_text("ArrCancel", "CANCEL"), false, [] { g_adding = 0; }, col_x());
    }
    y += ROW;
}

// ANY / ALL of a list.
float any_all(float& y, int row, int setting) {
    float x = label(y, row);
    const bool all = flag_of(setting);
    x = choice(x, y, ui_text("MwAny", "ANY"), !all, [row, setting] { change_row(row, {{setting, L"0"}}); });
    return choice(x, y, ui_text("MwAll", "ALL"), all, [row, setting] { change_row(row, {{setting, L"1"}}); });
}

// BRING A CAR's own rows: the car, the goal, the place, how near, what its destruction leaves, the place shown.
float draw_car_rows(float y) {
    // the car: < VID n > on the label's row, its name on the next (a name does not fit after the label)
    float x = label(y, R_DELIVERY_CAR, 2);
    const int vid = value_of(MS_DELIVERY_VID);
    const char* name = object_name(vid);
    const std::string vid_text = ui_printf("VID %d", vid);
    {
        const std::vector<int> cars = delivery_cars();
        const int at = static_cast<int>(std::find(cars.begin(), cars.end(), vid) - cars.begin());
        const int n = static_cast<int>(cars.size());
        auto to = [cars, at, n](int by) {
            return [cars, at, n, by] { change_row(R_DELIVERY_CAR, {{MS_DELIVERY_VID, std::to_wstring(cars[((at + by) % n + n) % n])}}); };
        };
        x = place(x, y, (2 * (1 + UI_CLICKABLE_EXTRA) + vid_text.size() + 2) * g_cw, value_x());   // the three together
        x = g_rows.put(x, y, "<", false, to(-1));
        x = g_rows.put(x, y, vid_text);
        g_rows.put(x, y, ">", false, to(1));
    }
    y += ROW;
    wrapped(value_x(), y, ui_upper(name ? name : "?"));   // its name under it, in the column
    y += ROW;
    // the goal: A POINT / AN EXIT (a goal changed takes its place again: the point's and the exit's are other picks)
    x = label(y, R_DELIVERY_GOAL);
    const bool exit = flag_of(MS_DELIVERY_EXIT);
    auto goal = [](bool to_exit) {
        return [to_exit] {
            if (flag_of(MS_DELIVERY_EXIT) == to_exit) return;
            change_row(R_DELIVERY_GOAL, {{MS_DELIVERY_EXIT, to_exit ? L"1" : L"0"}, {MS_DELIVERY_X, L"0"}, {MS_DELIVERY_Y, L"0"},
                                         {MS_DELIVERY_LX, L"0"}, {MS_DELIVERY_LY, L"0"}});
            pick(PICK_DELIVERY, false);
        };
    };
    x = choice(x, y, ui_text("MwDeliveryPoint", "A POINT"), !exit, goal(false));
    choice(x, y, ui_text("MwDeliveryExit", "AN EXIT"), exit, goal(true));
    y += ROW;
    // the place: x, y and PICK (an exit: its end on the map, where its lights stand)
    x = label(y, R_DELIVERY_PLACE);
    const int px = value_of(MS_DELIVERY_X), py = value_of(MS_DELIVERY_Y);
    const bool placed = (px || py) && (!exit || value_of(MS_DELIVERY_LX) || value_of(MS_DELIVERY_LY));
    const std::string place_text = !placed ? ui_text("MwDeliveryNoPlace", "NONE YET")
                                   : exit  ? ui_printf(ui_format("MwDeliveryExitAt", "EXIT %d, %d"), px, py)
                                           : ui_printf("%d, %d", px, py);
    x = choice(x, y, place_text, !placed, nullptr);
    choice(x, y, ui_text("ArrPick", "PICK"), false, [] { pick(PICK_DELIVERY, false); });
    y += ROW;
    if (exit && placed && map_exit_closed(px, py, value_of(MS_DELIVERY_LX), value_of(MS_DELIVERY_LY))) {
        // the lights decide: a red one facing the trains going out keeps the car in, and the rule is never met
        wrapped(value_x(), y, ui_text("MwDeliveryClosed", "! RED LIGHT CLOSES THE EXIT (T)"));
        y += ROW;
    }
    x = label(y, R_DELIVERY_RADIUS);
    const std::string radius = exit ? ui_text("MwDeliveryPast", "PAST THE LIGHTS") : ui_printf("%d PX", value_of(MS_DELIVERY_RADIUS));
    if (!exit) number(x, y, R_DELIVERY_RADIUS, MS_DELIVERY_RADIUS, radius, 5, DELIVERY_MIN_R, DELIVERY_MAX_R);
    else choice(x, y, radius, false, nullptr);
    y += ROW;
    x = label(y, R_DELIVERY_DROP);   // IS GONE first: the default, as the maps made before have it
    const bool lies = flag_of(MS_DELIVERY_DROP);
    x = choice(x, y, ui_text("MwDeliveryGone", "IS GONE"), !lies, [] { change_row(R_DELIVERY_DROP, {{MS_DELIVERY_DROP, L"0"}}); });
    choice(x, y, ui_text("MwDeliveryLies", "IT LIES"), lies, [] { change_row(R_DELIVERY_DROP, {{MS_DELIVERY_DROP, L"1"}}); });
    y += ROW;
    x = label(y, R_DELIVERY_SHOW);   // NO first: the default, as the maps made before have it
    const bool shown = flag_of(MS_DELIVERY_SHOW);
    x = choice(x, y, text(NO), !shown, [] { change_row(R_DELIVERY_SHOW, {{MS_DELIVERY_SHOW, L"0"}}); });
    choice(x, y, text(YES), shown, [] { change_row(R_DELIVERY_SHOW, {{MS_DELIVERY_SHOW, L"1"}}); });
    return y + ROW;
}

// The targets' own rows: how many are marked with NEXT and CLEAR, TAKE and DROP for the selection, HOW MANY.
float draw_targets_rows(float y, int kind) {
    const int setting = targets_setting(kind), row = targets_row(kind);
    const int marked = static_cast<int>(target_mark::list(targets_mark(kind)).size());
    float x = label(y, R_TARGETS_LIST);
    x = choice(x, y, marked ? std::to_string(marked) : ui_text("MwTargetsNone", "NONE - NEVER MET"), !marked, nullptr);
    if (marked) {
        x = choice(x, y, ui_text("MwTargetsNext", "NEXT"), false, [kind] { targets_next(kind); });
        choice(x, y, ui_text("MwTargetsClear", "CLEAR"), false, [kind] { targets_drop(kind, true); });
    }
    y += ROW;
    x = label(y, R_TARGETS_TAKE);
    x = choice(x, y, ui_text("MwTargetsTakeIt", "TAKE"), false, [kind] { targets_take(kind); });
    choice(x, y, ui_text("MwTargetsDrop", "DROP"), false, [kind] { targets_drop(kind, false); });
    y += ROW;
    // HOW MANY: ANY (1) / ALL (TARGETS_ALL, as many as are marked) / < n >
    x = label(y, R_TARGETS_HOW);
    const int how = value_of(setting), top = (std::max)(1, (std::min)(TARGETS_MAX, marked));
    const int shown = how >= TARGETS_ALL ? top : how;
    auto set = [setting, row](int to) { return [setting, row, to] { change_row(row, {{setting, std::to_wstring(to)}}); }; };
    x = choice(x, y, ui_text("MwAny", "ANY"), how == 1, set(1));
    x = choice(x, y, ui_text("MwAll", "ALL"), how >= TARGETS_ALL, set(TARGETS_ALL));
    const std::string n_text = std::to_string(shown);
    x = place(x, y, (2 * (1 + UI_CLICKABLE_EXTRA) + n_text.size() + 2) * g_cw, value_x());
    x = g_rows.put(x, y, "<", false, set((std::max)(1, shown - 1)));
    x = g_rows.put(x, y, n_text);
    g_rows.put(x, y, ">", false, set((std::min)(top, shown + 1)));
    return y + ROW;
}

float draw_transport_page(float y) {
    if (g_cond >= 0 && !cond_in(g_cond)) g_cond = -1;
    for (int k : WIN_KINDS)
        if (g_cond < 0 && cond_in(k)) g_cond = k;
    for (int k : LOSE_KINDS)
        if (g_cond < 0 && cond_in(k)) g_cond = k;
    any_all(y, R_WIN_WHEN, MS_END_WIN_ALL);
    y += ROW;
    for (int k : WIN_KINDS)
        if (cond_in(k)) cond_row(y, k);
    add_row(y, R_WIN_ADD, 1);
    any_all(y, R_LOSE_WHEN, MS_END_LOSE_ALL);
    y += ROW;
    for (int k : LOSE_KINDS)
        if (cond_in(k)) cond_row(y, k);
    add_row(y, R_LOSE_ADD, 2);
    // the goals shown: NO / AT START (as before) / ALWAYS
    float x = label(y, R_GOALS_SHOWN);
    const int shown = value_of(MS_GOALS_SHOWN);
    const Word modes[3] = {{"MwGoalsNo", "NO"}, {"MwGoalsStart", "AT START"}, {"MwGoalsAlways", "ALWAYS"}};
    for (int i = 0; i < 3; ++i)
        x = choice(x, y, text(modes[i]), shown == i, [i] { change_row(R_GOALS_SHOWN, {{MS_GOALS_SHOWN, std::to_wstring(i)}}); });
    y += ROW;
    if (g_cond < 0) return y;
    // the condition picked: its name and REMOVE, its own rows, its line in the goals' block
    const int kind = g_cond;
    begin_unit(y, R_SELECTED);
    g_rows.tip(col_x() - 4, y - ROW / 2, right_x(), y + ROW / 2, ui_text(row_info(R_SELECTED).tip.key, row_info(R_SELECTED).tip.english));
    g_rows.kind = "note";
    x = g_rows.put(col_x(), y, "-- " + cond_name(kind) + " --");
    g_rows.kind = "value";
    choice(x, y, ui_text("MwCondRemove", "REMOVE"), false, [kind] { cond_remove(kind); }, col_x());
    y += ROW;
    if (kind == GOAL_CAR) y = draw_car_rows(y);
    if (kind == GOAL_SURVIVE) {   // the minutes: - n + (with Shift 1)
        x = label(y, R_SURVIVE_MINUTES);
        const int minutes = value_of(MS_END_SURVIVE);
        number(x, y, R_SURVIVE_MINUTES, MS_END_SURVIVE, ui_printf(ui_format("MwSurviveMin", "%d MIN"), minutes), 1, 1, SURVIVE_MAX);
        y += ROW;
    }
    if (kind == GOAL_DESTROY_ALL) {   // the kind: < VID n >, its name under it (as the car to bring's)
        x = label(y, R_DESTROY_ALL_KIND, 2);
        const int vid = value_of(MS_END_DESTROY_ALL);
        const std::vector<int> kinds = destroy_kinds();
        const int at = static_cast<int>(std::find(kinds.begin(), kinds.end(), vid) - kinds.begin());
        const int n = static_cast<int>(kinds.size());
        auto to = [kinds, at, n](int by) {
            return [kinds, at, n, by] {
                change_row(R_DESTROY_ALL_KIND, {{MS_END_DESTROY_ALL, std::to_wstring(kinds[((at + by) % n + n) % n])}});
            };
        };
        const std::string vid_text = ui_printf("VID %d", vid);
        x = place(x, y, (2 * (1 + UI_CLICKABLE_EXTRA) + vid_text.size() + 2) * g_cw, value_x());
        x = g_rows.put(x, y, "<", false, to(-1));
        x = g_rows.put(x, y, vid_text);
        g_rows.put(x, y, ">", false, to(1));
        y += ROW;
        const char* name = object_name(vid);
        wrapped(value_x(), y, ui_upper(name ? name : "?"));
        y += ROW;
    }
    if (kind == GOAL_TARGETS || kind == GOAL_DEFEND) y = draw_targets_rows(y, kind);
    if (kind == GOAL_CAPTURE) {   // HOW MANY: ALL (TARGETS_ALL) / < n > up to the buildings not the player's now
        x = label(y, R_CAPTURE_HOW);
        const int how = value_of(MS_END_CAPTURE), top = (std::max)(1, (std::min)(CAPTURE_MAX, target_mark::buildings_not_players()));
        const int shown = how >= TARGETS_ALL ? top : (std::min)(how, top);
        auto set = [](int to) { return [to] { change_row(R_COND_CAPTURE, {{MS_END_CAPTURE, std::to_wstring(to)}}); }; };
        x = choice(x, y, ui_text("MwAll", "ALL"), how >= TARGETS_ALL, set(TARGETS_ALL));
        const std::string n_text = std::to_string(shown);
        x = place(x, y, (2 * (1 + UI_CLICKABLE_EXTRA) + n_text.size() + 2) * g_cw, value_x());
        x = g_rows.put(x, y, "<", false, set((std::max)(1, shown - 1)));
        x = g_rows.put(x, y, n_text);
        g_rows.put(x, y, ">", false, set((std::min)(top, shown + 1)));
        y += ROW;
    }
    x = label(y, R_GOAL_TEXT);
    const int setting = GOAL_SETTINGS[kind];
    if (g_typing != setting && mission_value(setting).empty()) {   // the kind's own, until the author types one
        const std::string own = mission_goal_sentence(kind);
        auto act = [setting] { typing_start(setting, 40); };
        if (x + (own.size() + UI_CLICKABLE_EXTRA) * g_cw <= right_x() + 0.5f) g_rows.put(x, y, own, false, act);
        else wrapped(x, y, own, act);
    } else {
        typed_line(x, y, setting, 40, true);
    }
    return y + ROW;
}

constexpr int MUSIC_SHOWN = 9, FILES_ROWS = 11;

float draw_music_page(float y) {
    const std::vector<std::string> list = music_list();
    const int n = static_cast<int>(list.size());
    const float top = y;
    label(y, R_MUSIC, MUSIC_SHOWN + 2);
    g_rows.kind = "list";   // the files: a list across both columns
    if (y == top) y += ROW;   // a short label: the list under it (a long one has moved y already)
    if (g_music_sel >= n) g_music_sel = n - 1;
    g_music_first = (std::max)(0, (std::min)(g_music_first, n - 1));
    if (g_music_sel >= 0 && g_music_sel < g_music_first) g_music_first = g_music_sel;
    if (g_music_sel >= g_music_first + MUSIC_SHOWN) g_music_first = g_music_sel - MUSIC_SHOWN + 1;
    if (!n) g_rows.put(col_x() + 2 * g_cw, y, ui_text("MwMusicNone", "NONE: THE LEVEL IS SILENT"));
    auto set = [](std::vector<std::string> l, int sel) {
        g_music_sel = sel;
        change_row(R_MUSIC, {{MS_MUSIC, music_text(l)}});
    };
    for (int i = g_music_first; i < n && i < g_music_first + MUSIC_SHOWN; ++i) {
        const float ix = col_x() + g_cw;
        g_rows.put(ix, y, ui_upper(std::to_string(i + 1) + ". " + list[i]), i == g_music_sel, [i] { g_music_sel = g_music_sel == i ? -1 : i; });
        float bx = right_x() - 11 * g_cw;
        bx = g_rows.put(bx, y, "^", false, [i, set] {
            std::vector<std::string> l = music_list();
            if (i > 0 && i < static_cast<int>(l.size())) {
                std::swap(l[i], l[i - 1]);
                set(l, i - 1);
            }
        });
        bx = g_rows.put(bx, y, "V", false, [i, set] {
            std::vector<std::string> l = music_list();
            if (i + 1 < static_cast<int>(l.size())) {
                std::swap(l[i], l[i + 1]);
                set(l, i + 1);
            }
        });
        g_rows.put(bx, y, "X", false, [i, set] {
            std::vector<std::string> l = music_list();
            if (i < static_cast<int>(l.size())) l.erase(l.begin() + i);
            set(l, (std::min)(i, static_cast<int>(l.size()) - 1));
        });
        y += ROW;
    }
    if (n > MUSIC_SHOWN) {
        float px = g_rows.put(col_x() + g_cw, y, "<", false, [] { g_music_first = (std::max)(0, g_music_first - MUSIC_SHOWN); });
        px = g_rows.put(px, y, ui_printf("%d-%d/%d", g_music_first + 1, (std::min)(n, g_music_first + MUSIC_SHOWN), n));
        g_rows.put(px, y, ">", false, [n] { g_music_first = (std::min)(n - 1, g_music_first + MUSIC_SHOWN); });
    }
    y = g_py + BOTTOM;
    g_rows.put(col_x(), y, ui_text("MwMusicAdd", "+ ADD..."), false, [] {
        g_sub = Sub::MusicFiles;
        g_files_page = 0;
    });
    return y + ROW;
}

// The music folder's files, a click adds one after the file chosen (or at the end).
float draw_music_files(float y) {
    g_rows.put(col_x(), y, ui_text("MwMusicFiles", "THE MUSIC FOLDER (A CLICK ADDS ONE):"));
    y += ROW;
    const std::vector<std::string> files = mission_music_files();
    const int per = 2 * FILES_ROWS, n = static_cast<int>(files.size()), pages = (std::max)(1, (n + per - 1) / per);
    g_files_page = (std::max)(0, (std::min)(g_files_page, pages - 1));
    const float column = (right_x() - col_x()) / 2;
    for (int k = 0; k < per && g_files_page * per + k < n; ++k) {
        const std::string name = files[g_files_page * per + k];
        g_rows.put(col_x() + g_cw + (k / FILES_ROWS) * column, y + (k % FILES_ROWS) * ROW, ui_upper(name), false, [name] {
            std::vector<std::string> l = music_list();
            const int at = g_music_sel >= 0 && g_music_sel < static_cast<int>(l.size()) ? g_music_sel + 1 : static_cast<int>(l.size());
            l.insert(l.begin() + at, name);
            g_music_sel = at;
            change_row(R_MUSIC, {{MS_MUSIC, music_text(l)}});
            if (g_error.empty()) g_sub = Sub::None;
        });
    }
    if (pages > 1) {
        const float py = g_py + BOTTOM;
        float px = g_rows.put(col_x(), py, "<", false, [] { --g_files_page; });
        px = g_rows.put(px, py, ui_printf("%d/%d", g_files_page + 1, pages));
        g_rows.put(px, py, ">", false, [] { ++g_files_page; });
    }
    return y;
}

// The authors' trains a start train takes its type from.
float draw_templates(float y) {
    g_rows.put(col_x(), y, ui_text("ArrTemplatesHead", "THE AUTHORS' TRAINS (A CLICK TAKES ONE):"));
    y += ROW;
    const std::vector<TrainTemplate>& t = mission_train_templates();
    const int per = 11, n = static_cast<int>(t.size()), pages = (std::max)(1, (n + per - 1) / per);
    g_template_page = (std::max)(0, (std::min)(g_template_page, pages - 1));
    for (int i = g_template_page * per; i < n && i < (g_template_page + 1) * per; ++i) {
        const float ix = col_x() + g_cw;
        g_rows.put(ix, y, fit(ui_text(t[i].key, t[i].english), ix, UI_CLICKABLE_EXTRA), false, [i] {
            std::vector<EnemyTrain> l = mission_start();
            if (g_template_train >= 0 && g_template_train < static_cast<int>(l.size())) {
                l[g_template_train].type = mission_type_token(mission_train_templates()[i].type);
                set_start(l);
            }
            g_sub = Sub::None;
        });
        y += ROW;
    }
    if (pages > 1) {
        const float py = g_py + BOTTOM;
        float px = g_rows.put(col_x(), py, "<", false, [] { --g_template_page; });
        px = g_rows.put(px, py, ui_printf("%d/%d", g_template_page + 1, pages));
        g_rows.put(px, py, ">", false, [] { ++g_template_page; });
    }
    return y;
}

// A match map (Pvp): MATCH MAP yes/no, the start money, the units a match builds (the game's factory
// units as icons; a click ticks one in or out and chooses it; at an icon its AT MOST limit at the top
// left - a click there +1, Shift+click -1 - and its AFTER time at the bottom right - a click there
// +30 s, Shift+click -30 s), and AT MOST for the unit clicked last (its AFTER stepper is on the UNITS row).
float draw_pvp_page(float y) {
    float x = label(y, R_PVP);
    yes_no(x, y, R_PVP, MS_PVP);
    y += ROW;
    const bool on = flag_of(MS_PVP);
    x = label(y, R_PVP_MONEY);
    if (on)
        number(x, y, R_PVP_MONEY, MS_PVP_MONEY, std::to_string(value_of(MS_PVP_MONEY)), 10, 0, PVP_MONEY_MAX);
    else
        choice(x, y, std::to_string(value_of(MS_PVP_MONEY)), false, nullptr);
    y += ROW;
    float ux = label(y, R_PVP_UNITS);
    if (g_pvp_unit < 0 || g_pvp_unit >= PVP_UNIT_COUNT) g_pvp_unit = 0;
    if (on) {   // the chosen unit's AFTER stepper, on the UNITS label's row (the page fits whole so)
        ux = choice(ux, y, ui_text("MwPvpAfter", "AFTER"), false, nullptr);
        number(ux, y, R_PVP_AFTER, MS_PVP_DELAY + g_pvp_unit, std::to_string(value_of(MS_PVP_DELAY + g_pvp_unit)), 10, 0,
               PVP_DELAY_MAX);
    } else
        choice(ux, y, std::string(ui_text("MwPvpAfter", "AFTER")) + " 0", false, nullptr);
    // the units as a block across the settings' columns (from col_x, as the lists are), seven a row so the
    // page fits whole at any font size: a ticked one bright, an unticked dimmed (the factory panel's way),
    // the one clicked last framed (named over it under the mouse, and on the AT MOST row below)
    auto delay_text = [](int s) {
        const int m = s / 60, r = s % 60;
        return std::to_string(m) + ":" + (r < 10 ? "0" : "") + std::to_string(r);
    };
    const int cols = 7;
    const float pitch = (right_x() - col_x()) / cols;
    const float first = y + ROW / 2 + ICON / 2;
    float cy = first;
    for (int i = 0; i < PVP_UNIT_COUNT; ++i) {
        cy = first + (i / cols) * ICON;
        const float cx = col_x() + (i % cols) * pitch + pitch / 2;
        const bool ticked = flag_of(MS_PVP_UNIT + i);
        if (!icon(PVP_UNIT_VIDS[i], cx, cy, STEP - 1)) g_rows.put(cx - pitch / 2 + 4, cy, std::to_string(PVP_UNIT_VIDS[i]));
        if (!ticked) fill(cx - 20, cy - 20, cx + 20, cy + 20, 0xa0000000);   // not built: dim
        if (on && (i == g_pvp_unit || g_rows.hover(cx - 20, cy - 20, cx + 20, cy + 20))) picture(VID_FRAME, 0, cx, cy, STEP);
        if (on) {
            if (ticked) {
                g_rows.put(cx - pitch / 2 + 2, cy - 13, std::to_string(value_of(MS_PVP_LIMIT + i)));
                g_rows.area(cx - pitch / 2, cy - 20, cx + 2, cy - 8,
                            [i] {   // the unit chosen and its AT MOST typed (changes.md 589: no direction on Shift)
                                g_pvp_unit = i;
                                number_field::start(number_id(R_PVP_ATMOST, MS_PVP_LIMIT + i),
                                                    number_input(R_PVP_ATMOST, MS_PVP_LIMIT + i, 0, PVP_LIMIT_MAX));
                            },
                            object_name(PVP_UNIT_VIDS[i]));
                g_rows.tip(cx - pitch / 2, cy - 20, cx + 2, cy - 8,
                           ui_text("MwTipPvpAtMostClick2", "click: type its AT MOST below (0-999, 0: no limit)"), true);
                const std::string shown = delay_text(value_of(MS_PVP_DELAY + i));
                g_rows.put(cx + pitch / 2 - 2 - static_cast<float>(shown.size()) * g_cw, cy + 13, shown);
                g_rows.area(cx + 2, cy + 8, cx + pitch / 2, cy + 20,
                            [i] {   // the unit chosen and its AFTER typed in seconds on the UNITS row
                                g_pvp_unit = i;
                                number_field::start(number_id(R_PVP_AFTER, MS_PVP_DELAY + i),
                                                    number_input(R_PVP_AFTER, MS_PVP_DELAY + i, 0, PVP_DELAY_MAX));
                            },
                            object_name(PVP_UNIT_VIDS[i]));
                g_rows.tip(cx + 2, cy + 8, cx + pitch / 2, cy + 20,
                           ui_text("MwTipPvpAfterClick2", "click: type its AFTER above, in seconds (0-3600, 0: at the start)"), true);
            }
            g_rows.area(cx - pitch / 2, cy - 20, cx + pitch / 2, cy + 20,
                        [i] {
                            g_pvp_unit = i;
                            change_row(R_PVP_UNITS, {{MS_PVP_UNIT + i, flag_of(MS_PVP_UNIT + i) ? L"0" : L"1"}});
                        },
                        object_name(PVP_UNIT_VIDS[i]));
            g_rows.tip(cx - pitch / 2, cy - 20, cx + pitch / 2, cy + 20, ui_upper(object_name(PVP_UNIT_VIDS[i])), false);
        }
    }
    y = cy + ICON / 2 + ROW / 2;
    x = label(y, R_PVP_ATMOST);
    if (on) {
        x = choice(x, y, ui_upper(object_name(PVP_UNIT_VIDS[g_pvp_unit])), false, nullptr);
        number(x, y, R_PVP_ATMOST, MS_PVP_LIMIT + g_pvp_unit, std::to_string(value_of(MS_PVP_LIMIT + g_pvp_unit)), 1, 0,
               PVP_LIMIT_MAX);
    } else
        choice(x, y, "0", false, nullptr);
    return y + ROW;
}

float draw_script_page(float y) {
    float x = label(y, R_SCRIPT, 2);
    const bool own = mission_own_script();
    auto set = [](bool to) {
        return [to] {
            begin_step({row_info(R_SCRIPT).label.key, row_info(R_SCRIPT).label.english});
            mission_set_own_script(to);
            end_step();
        };
    };
    x = choice(x, y, text(YES), !own, set(false));
    choice(x, y, text(NO), own, set(true));
    y += ROW * 1.5f;
    // what a save does, in the rows' words, in the values' column
    wrapped(value_x(), y, narrow_upper(mission_script_note(own)));
    return y + ROW;
}

// What the search found, in place of the page: each setting and its page, the one Enter takes lit.
void draw_found() {
    const std::vector<int> found = found_rows();
    float y = g_py + TOP;
    if (found.empty()) {
        g_rows.put(col_x(), y, ui_text("PaletteNothingFound", "NOTHING FOUND"));
        return;
    }
    g_found_pick = (std::max)(0, (std::min)(g_found_pick, static_cast<int>(found.size()) - 1));
    for (int k = 0; k < static_cast<int>(found.size()) && y <= g_py + BOTTOM; ++k) {
        const RowInfo& r = row_info(found[k]);
        const std::string page = ui_text(PAGE_NAMES[r.page].key, PAGE_NAMES[r.page].english);
        const float px = right_x() - page.size() * g_cw;
        g_rows.put(col_x(), y, fit(text(r.label), col_x(), UI_CLICKABLE_EXTRA + static_cast<int>(page.size()) + 1), k == g_found_pick,
                   [row = r.row] { go_to_row(row); });
        g_rows.put(px, y, page, k == g_found_pick);
        y += ROW;
    }
}

// ---- the page's parts ----

// The pages whose rows go on to a next part when they do not fit; BRIEFING shows its first page's lines down to the
// window's last line and MUSIC pages its list by itself.
bool pageable(int page) { return page != PAGE_BRIEF && page != PAGE_MUSIC; }

float draw_page(int page, float y) {
    switch (page) {
    case PAGE_MISSION: return draw_mission_page(y);
    case PAGE_BRIEF: return draw_brief_page(y);
    case PAGE_PLAYER: return draw_player_page(y);
    case PAGE_ENEMY: return draw_enemy_page(y);
    case PAGE_WORLD: return draw_world_page(y);
    case PAGE_WATER: return draw_water_page(y);
    case PAGE_TRANSPORT: return draw_transport_page(y);
    case PAGE_MUSIC: return draw_music_page(y);
    case PAGE_MULTIPLAYER: return draw_pvp_page(y);
    default: return draw_script_page(y);
    }
}

// A page's rows as drawn from TOP, and the first row of each of its parts.
struct Parts {
    std::vector<Unit> units;
    std::vector<int> first = {0};
};
void show_page(int page);   // below
int g_parts[PAGES] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1};   // every page's parts (the strip's count)
DWORD g_parts_when = 0;

Parts measure(int page) {
    Parts p;
    const int was_label = g_label;
    const std::string was_kind = g_rows.kind;
    g_label = label_column(page);
    g_measure = &p.units;
    g_unit = -1;
    g_rows.quiet = true;
    const float end = draw_page(page, g_py + TOP);
    g_rows.quiet = false;
    g_measure = nullptr;
    g_label = was_label;
    g_rows.kind = was_kind;
    const float area_top = g_py + TOP - ROW / 2;
    for (size_t k = 0; k < p.units.size(); ++k) p.units[k].bottom = k + 1 < p.units.size() ? p.units[k + 1].top : end - ROW / 2;
    if (!pageable(page) || p.units.empty() || end - ROW / 2 <= g_py + BOTTOM + ROW / 2 + 0.5f) return p;   // it fits
    // parts of whole rows above the last line, which holds the parts' [<] n / m [>]
    const float room = (g_py + BOTTOM - ROW / 2) - area_top;
    float start = area_top;
    for (size_t k = 1; k < p.units.size(); ++k)
        if (p.units[k].bottom - start > room + 0.5f) {
            p.first.push_back(static_cast<int>(k));
            start = p.units[k].top;
        }
    return p;
}

int parts_before(int page) {
    int n = 0;
    for (int p = 0; p < page; ++p) n += g_parts[p];
    return n;
}

// The next part (`by` 1) or the one before, on to the next page or the one before at the page's ends.
void step_part(int by) {
    const int next = g_part + by;
    if (pageable(g_page) && next >= 0 && next < g_parts[g_page]) {
        g_part = next;
        g_lit_row = -1;
        patch::log("mission window: page %d (%s), part %d / %d", g_page + 1, PAGE_NAMES[g_page].english, g_part + 1, g_parts[g_page]);
        return;
    }
    const int page = (std::max)(0, (std::min)(PAGES - 1, g_page + by));
    if (page == g_page) return;
    show_page(page);
    if (by < 0) g_part = g_parts[page] - 1;
}
// ---- the window ----

void draw_search_field(POINT m) {
    const float dx = g_px - PICTURE_DX, dy = g_py - PICTURE_DY;   // the device's middle
    const float lx = dx + LENS_X, ly = dy + LENS_Y;
    const bool over = (m.x - lx) * (m.x - lx) + (m.y - ly) * (m.y - ly) <= (LENS_R + 2) * (LENS_R + 2);
    const bool lit = !g_search.empty() || g_search_on;
    edit_draw_picture(VID_LENS, lit || over ? 1 : 0, lx, ly, STEP);
    edit_draw_picture(VID_FIELD, lit ? 1 : 0, dx + FIELD_X, dy + FIELD_Y, STEP);
    const float fx = dx + FIELD_X - FIELD_W / 2 + FIELD_TEXT, fy = dy + FIELD_Y - g_ch / 2;
    const bool blink = GetTickCount() / 400 % 2 == 0;
    if (!g_search.empty()) {
        const float end = edit_draw_text(LIT, fx, fy, g_search.c_str(), STEP + 1);
        if (blink) edit_draw_text(LIT, end, fy, "_", STEP + 1);
    } else {
        if (g_search_on && blink) edit_draw_text(LIT, fx, fy, "_", STEP + 1);
        edit_draw_text(FONT, fx + (g_search_on ? 2 * g_cw : 0), fy, ui_text("MwSearchHint", "TYPE A SETTING TO FIND"), STEP + 1);
    }
    g_rows.area(lx - LENS_R, ly - LENS_R, lx + LENS_R, ly + LENS_R, [] { g_search_on = !g_search.empty() || !g_search_on; }, "search");
    g_rows.area(dx + FIELD_X - FIELD_W / 2, dy + FIELD_Y - FIELD_H / 2, dx + FIELD_X + FIELD_W / 2, dy + FIELD_Y + FIELD_H / 2,
                [] { g_search_on = !g_search.empty() || !g_search_on; }, "search");
    g_rows.tip(lx - LENS_R, ly - LENS_R, lx + LENS_R, ly + LENS_R, ui_text("MwSearchHint", "TYPE A SETTING TO FIND"));
    g_rows.tip(dx + FIELD_X - FIELD_W / 2, dy + FIELD_Y - FIELD_H / 2, dx + FIELD_X + FIELD_W / 2, dy + FIELD_Y + FIELD_H / 2,
               ui_text("MwSearchHint", "TYPE A SETTING TO FIND"));
}

bool has_back() { return g_sub != Sub::None; }

void go_back() {
    g_sub = Sub::None;
    g_error.clear();
}

void show_page(int page) {
    typing_end(true);
    page = (std::max)(0, (std::min)(PAGES - 1, page));
    if (page == g_page && g_sub == Sub::None && g_search.empty()) return;
    g_page = page;
    g_part = 0;
    g_sub = Sub::None;
    g_error.clear();
    g_lit_row = -1;
    search_clear();
    patch::log("mission window: page %d (%s)", g_page + 1, PAGE_NAMES[g_page].english);
}

}  // namespace

// editor_panel.cpp draws the frame's sockets and BACK TO THE MAP after this.
void mission_panel_draw(POINT m) {
    g_rows.begin(m);
    g_repeats.clear();
    g_cw = g_rows.cw;
    g_ch = g_rows.ch;
    g_label = label_column(g_page);
    const bool searching = !g_search.empty();
    const char* title = searching                  ? ui_text("PaletteSearchTitle", "SEARCH")
                        : g_page == PAGE_TRANSPORT ? ui_text("MissionPageEndTitle", "WIN CONDITIONS")   // the list's GOALS
                                                   : ui_text(PAGE_NAMES[g_page].key, PAGE_NAMES[g_page].english);
    panel_frame(VID_PICTURE, title);
    panel_picture(g_px, g_py);
    // every page's parts for the strip's count (measured again now and then: the language, the settings)
    if (GetTickCount() - g_parts_when > 300) {
        for (int p = 0; p < PAGES; ++p) g_parts[p] = static_cast<int>(measure(p).first.size());
        g_parts_when = GetTickCount();
    }
    // the page shown, measured: its parts, the one shown (the search's setting's)
    Parts page;
    const bool rows_page = !searching && g_sub == Sub::None;
    if (rows_page) {
        page = measure(g_page);
        g_parts[g_page] = static_cast<int>(page.first.size());
        if (g_goto_row >= 0) {
            for (size_t k = 0; k < page.units.size(); ++k)
                if (page.units[k].row == g_goto_row)
                    for (size_t q = 0; q < page.first.size(); ++q)
                        if (static_cast<int>(k) >= page.first[q]) g_part = static_cast<int>(q);
            g_goto_row = -1;
        }
        g_part = (std::max)(0, (std::min)(g_part, g_parts[g_page] - 1));
    }
    // the strip: MISSION SETTINGS and n / N (every page's parts), or the refusal of the last change
    g_rows.kind = "strip";
    if (!g_error.empty()) {
        g_rows.put(g_px + STRIP_X, g_py + STRIP_Y + g_ch / 2, fit("! " + ui_upper(g_error), g_px + STRIP_X), true);
    } else {
        g_rows.put(g_px + STRIP_X, g_py + STRIP_Y + g_ch / 2, ui_text("PanelMission", "MISSION SETTINGS"));
        int total = 0;
        for (int p = 0; p < PAGES; ++p) total += g_parts[p];
        const std::string number = ui_printf(ui_format("HelpPageNumber", "%d / %d"), parts_before(g_page) + g_part + 1, total);
        g_rows.put(g_px + TEXT_RIGHT - number.size() * g_cw, g_py + STRIP_Y + g_ch / 2, number);
    }
    // the pages down the left, the chosen one lit and underlined
    g_rows.kind = "page";
    for (int p = 0; p < PAGES; ++p)
        g_rows.put(g_px + LEFT, g_py + TOP + p * ROW, ui_text(PAGE_NAMES[p].key, PAGE_NAMES[p].english), p == g_page && !searching,
                   [p] { show_page(p); });
    const float y = g_py + TOP;
    g_rows.kind = "list";
    if (searching) draw_found();
    else if (g_sub == Sub::MusicFiles) draw_music_files(y);
    else if (g_sub == Sub::Templates) draw_templates(y);
    else {
        // the part's rows only, its first at the top (what comes before the page's first row is the first part's)
        const int n = static_cast<int>(page.first.size());
        g_draw_first = page.first[g_part];
        g_draw_last = g_part + 1 < n ? page.first[g_part + 1] - 1 : 1 << 30;
        const float shift = g_part > 0 && g_draw_first < static_cast<int>(page.units.size())
                                ? page.units[g_draw_first].top - (g_py + TOP - ROW / 2) : 0;
        g_units = page.units;
        g_unit = -1;
        g_rows.quiet = g_draw_first > 0;
        draw_page(g_page, y - shift);
        g_rows.quiet = false;
        g_units.clear();
        g_draw_first = 0;
        g_draw_last = 1 << 30;
        if (n > 1) {   // the parts: [<] n / m [>] on the last line
            g_rows.kind = "pager";
            const float py = g_py + BOTTOM;
            float px = g_rows.put(col_x(), py, "<", false, [] { step_part(-1); });
            px = g_rows.put(px, py, ui_printf("%d / %d", g_part + 1, n));
            g_rows.put(px, py, ">", false, [] { step_part(1); });
        }
    }
    g_rows.kind.clear();
    if (has_back()) edit_draw_picture(VID_PREVIOUS, 0, g_px + PREVIOUS_X, g_py + BUTTONS_Y, STEP);
    g_rows.kind = "search";
    draw_search_field(m);
    g_rows.kind.clear();
    // a [-] / [+] held: again and again
    if (g_holding) {
        const DWORD now = GetTickCount();
        const bool over = m.x >= g_hold.l && m.x < g_hold.r && m.y >= g_hold.t && m.y < g_hold.b;
        if (now - g_hold_since >= REPEAT_AFTER && now - g_hold_last >= REPEAT_EVERY && over) {
            g_hold_last = now;
            g_hold.act();
        }
    }
    // the click-and-hold strip of [+ CAR] (the reinforcement's train), over everything of the window
    edit_texts_flush();
    const int under = g_rows.draw_hold(ICON, g_px + LEFT - 20, right_x() + 20, [](int vid, float cx, float cy, bool lit) {
        palette_draw_icon(vid, cx, cy, STEP - 1);
        if (lit) edit_draw_picture(VID_FRAME, 0, cx, cy, STEP);
    });
    g_hold_tip = under ? ui_printf(ui_format("TipHoldUnit", "%s (VID %d): let go to put it here"), (object_name(under) ? object_name(under) : "?"), under)
                       : std::string();
}

// editor_panel.cpp's panel_message, before its own: true when the window took the message.
bool mission_panel_message(UINT m, WPARAM w, POINT mouse) {
    switch (m) {
    case WM_LBUTTONDOWN: {
        const bool typing = g_typing != 0;
        if (typing) typing_end(true);   // a click elsewhere keeps the line typed
        end_step();
        g_lit_row = -1;
        if (has_back() && std::fabs(mouse.x - (g_px + PREVIOUS_X)) < ARROW_W / 2 && std::fabs(mouse.y - (g_py + BUTTONS_Y)) < BUTTON_H / 2) {
            go_back();
            return true;
        }
        for (const Repeat& r : g_repeats)   // a [-] / [+]: its step now, again while held
            if (mouse.x >= r.l && mouse.x < r.r && mouse.y >= r.t && mouse.y < r.b) {
                g_hold = r;
                g_holding = true;
                g_hold_since = g_hold_last = GetTickCount();
                r.act();
                if (!g_holding) end_step();   // refused at once
                return true;
            }
        if (g_rows.press(mouse) || g_rows.click(mouse)) return true;
        return typing;   // nothing of the window under it: the panel's own (BACK TO THE MAP is tested first)
    }
    case WM_LBUTTONUP:
        if (g_holding) {
            g_holding = false;
            end_step();
        }
        g_rows.release(mouse);
        end_step();
        return true;
    case WM_RBUTTONDOWN:   // a sub-page, the search, a typed line: back first; else the window closes
        if (g_typing) typing_end(false);
        else if (!g_search.empty() || g_search_on) search_clear();
        else if (has_back()) go_back();
        else return false;
        return true;
    case WM_MOUSEWHEEL: {
        const int by = GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1;
        if (g_rows.hold_wheel(mouse, by)) return true;   // over the held [+ CAR]'s strip: its pages (582)
        if (mouse.x < col_x() - g_cw) show_page(g_page + by);   // over the page list
        else if (g_sub == Sub::MusicFiles) g_files_page += by;
        else if (g_sub == Sub::Templates) g_template_page += by;
        else if (g_page == PAGE_MUSIC) g_music_first = (std::max)(0, g_music_first + by * MUSIC_SHOWN);
        else if (g_parts[g_page] > 1 && g_part + by >= 0 && g_part + by < g_parts[g_page]) step_part(by);   // the page's parts
        else if (g_page == PAGE_ENEMY) g_train_first = (std::max)(0, g_train_first + by * TRAINS_SHOWN);   // then its list
        return true;
    }
    case WM_KEYDOWN:
        g_key_down = true;   // its character is typed (a line, or the search)
        if (w == VK_ESCAPE) {
            if (g_typing) typing_end(false);
            else if (!g_search.empty() || g_search_on) search_clear();
            else if (has_back()) go_back();
            else return false;   // the window closes
            return true;
        }
        if (w == VK_RETURN) {
            if (g_typing) typing_end(true);
            else if (!g_search.empty()) {
                const std::vector<int> found = found_rows();
                if (!found.empty()) go_to_row(found[(std::max)(0, (std::min)(g_found_pick, static_cast<int>(found.size()) - 1))]);
            }
            return true;
        }
        if (g_typing) return true;
        if (w == VK_UP || w == VK_DOWN) {
            if (!g_search.empty()) g_found_pick = (std::max)(0, g_found_pick + (w == VK_UP ? -1 : 1));
            else if (g_sub == Sub::None) step_part(w == VK_UP ? -1 : 1);   // the parts, then the next page
            else show_page(g_page + (w == VK_UP ? -1 : 1));
            return true;
        }
        if (w == VK_PRIOR || w == VK_NEXT || w == VK_LEFT || w == VK_RIGHT) {
            const int by = w == VK_PRIOR || w == VK_LEFT ? -1 : 1;
            if (g_sub == Sub::MusicFiles) g_files_page = (std::max)(0, g_files_page + by);
            else if (g_sub == Sub::Templates) g_template_page = (std::max)(0, g_template_page + by);
            else if (g_page == PAGE_MUSIC) g_music_first = (std::max)(0, g_music_first + by * MUSIC_SHOWN);
            else if (g_parts[g_page] > 1 && g_part + by >= 0 && g_part + by < g_parts[g_page]) step_part(by);   // the page's parts
            else if (g_page == PAGE_ENEMY) g_train_first = (std::max)(0, g_train_first + by * TRAINS_SHOWN);   // then its list
            return true;
        }
        return w != VK_F1;   // F1: the panel's (it closes)
    case WM_CHAR: {
        if (!g_key_down) return true;   // the key went down elsewhere (the one that opened the window)
        g_key_down = false;
        if (edit_ctrl_down()) return true;   // Ctrl+Z and the like are the editor's, never typed
        if (w == VK_RETURN || w == VK_ESCAPE || w == '\t') return true;
        if (g_typing) {
            if (w == VK_BACK) {
                if (!g_typed.empty()) g_typed.pop_back();
            } else if (w >= 32 && g_typed.size() < g_typed_max) {
                const char c = static_cast<char>(w);
                wchar_t wc = 0;
                if (MultiByteToWideChar(CP_ACP, 0, &c, 1, &wc, 1) == 1) g_typed += wc;
            }
            return true;
        }
        search_char(w);
        return true;
    }
    default:
        return false;
    }
}

// The status line's words for the row under the mouse (or the strip's unit held).
const char* mission_panel_tip(POINT m) {
    if (!g_hold_tip.empty() && g_rows.held()) return g_hold_tip.c_str();
    return g_rows.tip_at(m);
}

// The window opens next on the PLAYER page (the bar's marker of the player's side: its click shows that setting).
void mission_panel_next_player() {
    g_page = PAGE_PLAYER;
    g_sub = Sub::None;
    g_search.clear();
}

// The help page of the window's page: WIN CONDITIONS has its own (help page 45), the rest the window's (page 9).
const char* mission_panel_help_file() {
    return g_page == PAGE_TRANSPORT && g_search.empty() ? "maps\\editor_help\\edithelp45.txt" : "maps\\editor_help\\edithelp9.txt";
}

void mission_panel_open() {
    g_open = true;
    g_flood_at_open = mission_flood();
    g_key_down = false;   // the key that opened it types nothing
    patch::log("mission window: open on page %d (%s)", g_page + 1, PAGE_NAMES[g_page].english);
}

// Closed (BACK TO THE MAP, Esc, the right button, another window): what is typed is kept, and the rising water's
// sheet is laid when the water changed while it was open - as the old dialog's OK laid it (a step of its own).
void mission_panel_closed() {
    typing_end(true);
    g_holding = false;
    end_step();
    if (g_open && !(mission_flood() == g_flood_at_open)) edit_flood_sheet(true);
    g_open = false;
    search_clear();
    g_sub = Sub::None;
    g_lit_row = -1;
}

// A level changes or the window steps aside for a pick (editor_edit.cpp's panel_reset).
void mission_panel_reset() {
    g_typing = 0;
    g_typed.clear();
    g_holding = false;
    g_pending = false;
    g_before.reset();
    g_open = false;
    search_clear();
    g_sub = Sub::None;
}

// editor_edit.cpp: the point picked on the map for a start train (screen coordinates and the rail point's height);
// true when the patrol's other end is to be picked next.
bool mission_panel_point(int x, int y, int z, bool second) {
    (void)z;
    if (g_pick.train == PICK_DELIVERY && flag_of(MS_DELIVERY_EXIT)) {   // the car to bring's exit: the one nearest the rail point
        const std::vector<MapExit> exits = map_exits();
        const MapExit* nearest = nullptr;
        long best = 0x7fffffff;
        for (const MapExit& e : exits) {
            const long dx = e.x - x, dy = e.y - y, ex = e.lx - x, ey = e.ly - y;
            const long d2 = (std::min)(dx * dx + dy * dy, ex * ex + ey * ey);
            if (d2 < best) best = d2, nearest = &e;
        }
        g_pick.train = -1;
        if (!nearest) {
            patch::log("mission window: the car to bring's exit - the map has no line out of it");
            return false;
        }
        change_row(R_DELIVERY_PLACE, {{MS_DELIVERY_X, std::to_wstring(nearest->x)}, {MS_DELIVERY_Y, std::to_wstring(nearest->y)},
                                      {MS_DELIVERY_LX, std::to_wstring(nearest->lx)}, {MS_DELIVERY_LY, std::to_wstring(nearest->ly)},
                                      {MS_DELIVERY, L"1"}});
        patch::log("mission window: the car to bring's exit %d,%d - %d,%d", nearest->x, nearest->y, nearest->lx, nearest->ly);
        return false;
    }
    if (g_pick.train == PICK_DELIVERY) {   // the car to bring's place
        change_row(R_DELIVERY_PLACE, {{MS_DELIVERY_X, std::to_wstring(x)}, {MS_DELIVERY_Y, std::to_wstring(y)}, {MS_DELIVERY, L"1"}});
        g_pick.train = -1;
        patch::log("mission window: the car to bring's place %d,%d", x, y);
        return false;
    }
    std::vector<EnemyTrain> list = mission_start();
    if (g_pick.train < 0) {   // + NEW: the train at its point (the authors' light gun train; TEMPLATE... another)
        EnemyTrain t;
        t.type = mission_type_token(0);
        t.x1 = x;
        t.y1 = y;
        list.push_back(t);
        g_pick.train = static_cast<int>(list.size()) - 1;
        g_train_first = g_pick.train;
        set_start(list);
        patch::log("mission window: start train %d new at %d,%d", g_pick.train + 1, x, y);
        return false;
    }
    if (g_pick.train >= static_cast<int>(list.size())) return false;
    EnemyTrain& t = list[g_pick.train];
    if (second) {
        t.x2 = x;
        t.y2 = y;
        t.patrol = true;
    } else {
        t.x1 = x;
        t.y1 = y;
    }
    const bool next = !second && t.patrol && !g_pick.patrol;   // a patrol's first end: its other end next
    set_start(list);
    patch::log("mission window: start train %d %s %d,%d", g_pick.train + 1, second ? "patrols to" : "at", x, y);
    if (next) g_pick.second = true;
    return next;
}

// The status line while a start train's point is picked.
// editor_edit.cpp: the pick is the car to bring's exit - the map's exits are drawn, and a click takes the nearest.
bool mission_panel_picking_exit() { return g_pick.train == PICK_DELIVERY && flag_of(MS_DELIVERY_EXIT); }

std::string mission_panel_pick_status(int x, int y) {
    if (mission_panel_picking_exit())
        return ui_printf(ui_format("MwPickDeliveryExit", "The car to bring: its exit, the line out of the map at %d,%d - click near it; "
                                                         "the right button or Esc go back"),
                         x, y);
    if (g_pick.train == PICK_DELIVERY)
        return ui_printf(ui_format("MwPickDelivery", "The car to bring: its place, rail point %d,%d - click it; the right button or Esc go back"), x, y);
    if (g_pick.train < 0)
        return ui_printf(ui_format("MwPickNew", "New start train: rail point %d,%d - click it; the right button or Esc go back to the window"), x, y);
    return ui_printf(ui_format(g_pick.second ? "MwPickSecond" : "MwPickFirst",
                               g_pick.second ? "Start train %d: the patrol's other end %d,%d - click it; the right button or Esc go back"
                                             : "Start train %d: rail point %d,%d - click it; the right button or Esc go back to the window"),
                     g_pick.train + 1, x, y);
}

// Test mode (editor.cpp's panel commands): what the window's last frame drew.
const PanelRows& mission_panel_rows() { return g_rows; }

// The window is open (not stepped aside for a pick): editor_edit.cpp shows the start view on the map and the minimap.
bool mission_panel_shown() { return g_open; }
// A line typed or the search in use: the palette's favourites' keys wait (changes.md 492).
bool mission_panel_typing() { return g_open && (g_typing != 0 || g_search_on || !g_search.empty()); }

// The buttons of the time of day at the top right (editor_edit.cpp): the WORLD page's TIME OF DAY row's own change -
// the same setting, the same step of the history, the same checks.
bool mission_set_daytime(int time) {
    if (time < 1 || time > 4) return false;
    begin_step({row_info(R_TIME).label.key, row_info(R_TIME).label.english});
    const bool taken = apply({{MS_TIME, std::to_wstring(time)}});
    if (taken) patch::log("mission window: %s %d (the buttons at the top right)", row_info(R_TIME).label.english, time);
    end_step();
    return taken;
}

// Test mode (the H step's dump): the window's columns and page as the last frame laid them out - the page list's left
// edge, the labels' and the values' columns, the right edge, the rows' top and bottom (the last line's bottom).
std::string mission_panel_layout() {
    int total = 0;
    for (int p = 0; p < PAGES; ++p) total += g_parts[p];
    return ui_printf("panel layout: page %d %s, part %d / %d, strip %d / %d, list %.0f, labels %.0f, values %.0f, right %.0f, top %.0f, "
                     "bottom %.0f, %s",
                     g_page + 1, PAGE_NAMES[g_page].english, g_part + 1, g_parts[g_page], parts_before(g_page) + g_part + 1, total,
                     g_px + LEFT, col_x(), value_x(), right_x(), g_py + TOP - ROW / 2, g_py + BOTTOM + ROW / 2,
                     !g_search.empty() ? "the search" : g_sub != Sub::None ? "a sub-page" : "the page");
}

// editor_edit.cpp, Check the track: DESTROY THE TARGETS or THE TARGETS LOST in the lists with no target marked - the
// status line's line, empty when all is well.
std::string mission_targets_problem() {
    const EndRules& e = mission_end_rules();
    if (e.targets && target_mark::list(target_mark::DESTROY).empty())
        return ui_text("MsgCheckTargetsNone", "check: DESTROY THE TARGETS has no target marked - it is never met (WIN CONDITIONS: TAKE)");
    if (e.defend && target_mark::list(target_mark::DEFEND).empty())
        return ui_text("MsgCheckDefendNone", "check: THE TARGETS LOST has no target marked - it never happens (WIN CONDITIONS: TAKE)");
    return {};
}
