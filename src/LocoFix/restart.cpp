// Restarting the game: into the editor mode from the menu and back from the editor.
//
// The editor mode is fixed for a run (editor.cpp: the window class gets its menu and the decals
// are converted while objects.res loads), so the menu's "EDYTOR MAP" cannot switch it on in a
// running game. A script function of ours restarts the game instead:
//
//   extern StartEditorMode(string map) 200;
//
// (200 is free in maps\script\export.lgc; the menu declares it in menu.lgc, game/maps/
// menu.lgc.patch). Script_CallExtern is hooked for that number: the game starts again as
// `Locoland.exe --editor --test-map <map> --no-launcher --after <pid>` and this one closes
// (WM_CLOSE, so it exits normally and saves its settings). In editor mode already, the map is
// just loaded. The editor's File > Play the map and Back to the menu (editor.cpp) restart the
// other way, without --editor.
//
// --after <pid>: the new game waits (at most 30 s) for the old one to end before anything else,
// so it reads the window position the old one saved and two games never share the folder's logs.
// --no-launcher: START_DIALOG is not shown - the game has read every setting from the registry
// before it would show it (World_Construct; the launcher only shows them and saves the changes),
// and the cfg's StartDialog=0 would do the same.
// --return-editor (File > Play the map): when the played map is left for the main menu (the end
// of the mission, "exit to the main menu" of the Esc menu), the game starts again in editor mode
// on that map instead (restart_level_loading, from frame_limit.cpp's Level_Load wrapper); the Esc
// menu's exit page also has BACK TO THE EDITOR (menutact.lgc.patch), which does it at once:
//
//   extern PlayedFromEditor() 202;   // 1 in a map played from the editor, 2 while the level runs
//                                    // inside the editor's own game (Run the level)
//   extern BackToEditor() 203;       // the game starts again in editor mode on it (2: the editor
//                                    // holds the level again)
//
// --briefing <map> with it (File > Play the map since 2026-12-01, GitHub issue #23 point 6): the game starts at the
// main menu (--test-map maps\menu.map) and the menu opens the map's briefing as the custom maps page does - its
// title, its pages and the start button -, so the author sees what a player will see before the play; the
// menu asks for it once:
//
//   extern EditorBriefing(int what=0) 210;    // the folder of the map to brief, "" when there is none; 1 its file
//   extern CustomMapTitle(string folder) 211;   // the title the custom maps page gives that map
//
// With it the menu's first load is not the way back: the editor comes back when the menu loads after a
// map was played (the briefing's own way back to the custom maps page stays in the menu).
// Either way the menu's `return` flag (Players key: 2 after a custom map, so the main menu opens on
// the custom maps page; the menu sets it back to 1 when it starts) gets the value it had before the
// map was played - the menu does not start on the way back, and the next start of the game would
// open the custom maps page.
// The switches are taken out of the command line (patch::take_switch).
#include "car_roles.h"
#include "patch.h"
#include "local_army.h"
#include "script_check.h"
#include "script_value.h"
#include "start_time.h"

#include <cstring>

void editor_load_map(const std::string& map);   // editor.cpp
std::string editor_start_map(const std::string& map);   // editor.cpp: the template -> a new empty map
bool editor_mode_on();                            // editor.cpp
bool editor_level_running();                      // editor.cpp: Run the level is on in the editor's game
void editor_hold_level();                         // editor.cpp: ... and the level is held again
void editor_main_menu_after_run();                // editor.cpp: ... and then the main menu
int recalc_grid_z_extern(uint8_t* world);         // ground.cpp
bool mods_extern(uint8_t* world, int function);   // mods.cpp: ModVehicle(n) 220, ModVehicles() 221, MouseScreenX/Y() 222-223, ModCount() 224, ModName(n) 225, ModState(n) 226, ModBoxWidth() 227
int mouse_wheel_extern(uint8_t* world);           // menu_input.cpp
int interface_max_for_window();                   // interface_scale.cpp
int interface_editor_max_for_window();            // interface_scale.cpp: the same for the editor's interface
bool custom_maps_extern(uint8_t* world, int function);   // custom_maps.cpp: 204-206, the custom maps page
bool script_safety_extern(uint8_t* world, int function);   // script_safety.cpp: Exec, files and registry of a map's script
void script_safety_after(uint8_t* world, int function, int count_before);   // script_safety.cpp
bool briefing_pages_extern(uint8_t* world, int function);   // briefing_pages.cpp: BriefingPages 215, BriefingPageFile 213, BriefingPageText 214
bool campaigns_extern(uint8_t* world, int function);   // campaigns.cpp: the players' campaigns, 232-236
bool repair_choice_extern(uint8_t* world, int function);   // repair_choice.cpp: RepairPointFor, 188
bool water_depth_extern(uint8_t* world, int function);     // water_depth.cpp: GetUnitWaterZ, 171
bool train_pushed_extern(uint8_t* world, int function);    // train_pushed.cpp: TrainPushed, 73
bool goals_extern(uint8_t* world, int function);   // goals_block.cpp: SetGoalsShown 95, SetGoal 129, the goals' block
bool triggers_extern(uint8_t* world, int function);   // trigger_mark.cpp: TriggerFire 181, the triggers' block
bool army_roles_extern(unsigned char* world, int function);   // army_roles.cpp: what each army is in the level
bool mods_scripts_extern(uint8_t* world, int function);   // mods_scripts.cpp: ModScriptsStarted() 229
bool arrival_entry_extern(uint8_t* world, int function);   // arrival_entry.cpp: EntryTrain() 150, PlayerOrder() 180, the arrivals' runner
bool restart_game(bool editor, const std::string& map, bool back_to_editor = false, const std::string& briefing = "");
bool restart_args(const std::string& args);
int mp_match_money();                               // mp.cpp: --mp-money, -1 when not given
bool lan_extern(uint8_t* world, int function);     // lan.cpp: the menu's HOST GAME / JOIN GAME, 91-94, 149, 186-191, 219
bool mp_leaving_match(const char* map);            // mp.cpp: a match of the menu left for the main menu

// ON LEVELS (trigger_mark.cpp) takes a car away as RemoveCar does (below)
bool remove_car_quietly(uint8_t* world, uint8_t* car);

namespace {

constexpr uintptr_t SCRIPT_CALL_EXTERN = 0x43e5c0;
constexpr uintptr_t IAT_DialogBoxParamA = 0x4751ac;
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr size_t WORLD_HWND = 0x214;
constexpr size_t WORLD_SCRIPT_COUNT = 0x150;
constexpr size_t WORLD_SCRIPT_VALUES = 0x158;
constexpr int EXTERN_START_EDITOR_MODE = 200;
constexpr int EXTERN_RECALC_GRID_Z = 81;      // ReCalcGridZ(int unit): declared in export.lgc, missing in the exe
constexpr int EXTERN_MOUSE_WHEEL = 201;       // GetMouseWheel(): the menu's custom maps page
constexpr int EXTERN_PLAYED_FROM_EDITOR = 202;   // PlayedFromEditor(): the Esc menu (menutact.lgc.patch)
constexpr int EXTERN_BACK_TO_EDITOR = 203;       // BackToEditor()
constexpr int EXTERN_MAIN_MENU_AFTER_RUN = 230;  // MainMenuAfterRun(): the ABORT GAME page's YES while the level
                                                 // runs in the editor's game - the main menu, not the editor
constexpr int EXTERN_INTERFACE_SIZE_MAX = 207;   // InterfaceSizeMax(): the settings page (optfields.lgc)
constexpr int EXTERN_EDITOR_INTERFACE_SIZE_MAX = 208;   // EditorInterfaceSizeMax(): the same page
constexpr int EXTERN_REMOVE_CAR = 218;           // RemoveCar(int unit): the arrivals' runner (editor_mission.cpp)
constexpr size_t WORLD_FLAGS = 0x004;
constexpr uint32_t SCRIPTS_OFF = 0x20000;        // World flags: World_CallScript does nothing
constexpr size_t O_VID = 0x1c, V_CLASS = 0x10;
constexpr int B_ENGINE = 21;
constexpr int EXTERN_MATCH_MONEY = 198;  // MatchMoney(): each army's money at the start of the match (--mp-money, HOST
                                         // GAME's; mp.cpp), -1 when not given (pvp_tact.lgc: the map's PVP_MONEY)
constexpr int EXTERN_LOCAL_ARMY = 199;   // LocalArmy(): the army of this machine's player (armies.lgc: only to show); 240, its
                                         // first number, is the engine's FirstTrain (export.lgc) - taken from every script
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;  // void __thiscall Script_PushInt(Script*, int)
constexpr size_t WORLD_SCRIPT = 0x14c;
// the scripts' Players key (player_registry.cpp moves it to HKEY_CURRENT_USER) and the menu's flag
constexpr char PLAYERS_KEY[] = "SOFTWARE\\Gromada\\Locoland\\Players";
constexpr char RETURN_VALUE[] = "return";
constexpr DWORD WAIT_FOR_OLD_GAME_MS = 30000;

using CallExtern_t = int(__fastcall*)(uint8_t* world, void* edx, int function);
using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);
using DialogBoxParamA_t = INT_PTR(WINAPI*)(HINSTANCE, LPCSTR, HWND, DLGPROC, LPARAM);
CallExtern_t g_call_extern = nullptr;
DialogBoxParamA_t g_dialog_box = nullptr;
bool g_no_launcher = false;
bool g_return_editor = false;   // --return-editor
std::string g_briefing;         // --briefing <map>: the map whose briefing the menu opens (asked once)
bool g_briefing_asked = false;
bool g_map_played = false;      // with --briefing: a map other than the menu has been loaded
std::string g_played;           // the map played, the first one loaded
std::string g_return_flag;      // the menu's `return` before the map was played ("" when there was none)
bool g_return_flag_known = false;

// The menu's `return` flag of the Players key: read before the played map sets it, put back on the
// way to the editor.
bool read_return_flag(std::string& value) {
    char data[32] = "";
    DWORD size = sizeof data - 1, type = 0;
    const bool there = RegGetValueA(HKEY_CURRENT_USER, PLAYERS_KEY, RETURN_VALUE, RRF_RT_REG_SZ, &type, data, &size) == ERROR_SUCCESS;
    value = there ? data : "";
    return there;
}

void restore_return_flag() {
    if (!g_return_flag_known) return;
    HKEY key = nullptr;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, PLAYERS_KEY, 0, KEY_SET_VALUE, &key) != ERROR_SUCCESS) return;
    if (g_return_flag.empty()) RegDeleteValueA(key, RETURN_VALUE);
    else RegSetValueExA(key, RETURN_VALUE, 0, REG_SZ, reinterpret_cast<const BYTE*>(g_return_flag.c_str()),
                        static_cast<DWORD>(g_return_flag.size() + 1));
    RegCloseKey(key);
    patch::log("restart: the menu's return flag back to '%s'", g_return_flag.c_str());
}

// The played map is left for the editor: the game starts again in editor mode on it.
void back_to_editor() {
    if (!g_return_editor || g_played.empty()) return;
    patch::log("restart: back to the editor on %s", g_played.c_str());
    g_return_editor = false;
    restore_return_flag();
    restart_game(true, g_played);
}
std::string g_waited;   // "<pid> (n ms)" when --after waited, logged once the log is fresh

INT_PTR WINAPI DialogBoxParamA_restart(HINSTANCE instance, LPCSTR name, HWND parent, DLGPROC proc, LPARAM param) {
    if (g_no_launcher && !IS_INTRESOURCE(name) && lstrcmpiA(name, "START_DIALOG") == 0) {
        patch::log("restart: the launcher is skipped, the settings of the registry are used");
        return 1;   // OK
    }
    return g_dialog_box(instance, name, parent, proc, param);
}

// StartEditorMode(string map): pops the map, pushes nothing.
int __fastcall CallExtern_inner(uint8_t* world, void* edx, int function);
int __fastcall CallExtern_restart(uint8_t* world, void* edx, int function) {
    const int before = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    const int result = CallExtern_inner(world, edx, function);
    script_safety_after(world, function, before);   // what an order's text named; the values the call took (script_safety.cpp)
    return result;
}
int __fastcall CallExtern_inner(uint8_t* world, void* edx, int function) {
    if (script_safety_extern(world, function)) return 0;   // refused: a map's script reaching outside the game
    if (function == EXTERN_RECALC_GRID_Z) return recalc_grid_z_extern(world);
    if (function == EXTERN_MOUSE_WHEEL) return mouse_wheel_extern(world);
    if (function == EXTERN_INTERFACE_SIZE_MAX) {   // the biggest interface the window takes (interface_scale.cpp)
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, interface_max_for_window());
        return 0;
    }
    if (function == EXTERN_EDITOR_INTERFACE_SIZE_MAX) {   // ... the editor's (its own pictures too)
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, interface_editor_max_for_window());
        return 0;
    }
    if (function == EXTERN_MATCH_MONEY) {
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, mp_match_money());
        return 0;
    }
    if (function == EXTERN_LOCAL_ARMY) {   // the army of this machine's player (local_army.h) - only to show
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, local_army());
        return 0;
    }
    if (custom_maps_extern(world, function)) return 0;
    if (mods_extern(world, function)) return 0;
    if (mods_scripts_extern(world, function)) return 0;
    if (car_roles_extern(world, function)) return 0;   // GetVid(nvid, VID_ROLE)
    if (briefing_pages_extern(world, function)) return 0;
    if (arrival_entry_extern(world, function)) return 0;
    if (campaigns_extern(world, function)) return 0;
    if (repair_choice_extern(world, function)) return 0;
    if (water_depth_extern(world, function)) return 0;   // GetUnitWaterZ, the drowning of gametact.lgc
    if (train_pushed_extern(world, function)) return 0;   // TrainPushed, the AI's split of its coupled trains
    if (goals_extern(world, function)) return 0;
    if (triggers_extern(world, function)) return 0;
    if (army_roles_extern(world, function)) return 0;   // ArmyRole, PlayerArmy, SaluteArmy (army_roles.cpp)
    if (function == EXTERN_REMOVE_CAR) {   // RemoveCar(unit): a car taken away with no script event, 1 when it was
        // The arrivals' runner takes away a car of a train being made that did not couple. Destroy (the object's
        // Delete(1)) runs the engine's destructor, which calls the script's UnitDestroy for every car and
        // TrainDestroy for a lone one - the game's "TRAIN DESTROYED!" - and TrainDestroyPower, TrainSplit, TrainCreated
        // (Engine_Destruct 0x406320). Here Delete(1) runs with the World's script events off (flags 0x20000, as the
        // editor holds a level), so nothing of the script hears of it; the rest is the same - the rails let go
        // (Engine_LeaveDots), the references cleared (World_ObjectDeleted). No sound, no count: the destructor plays
        // none and counts nothing. Only a car (B_ENGINE); anything else is left, 0.
        int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
        auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
        uint8_t* car = nullptr;
        if (count > 0) {
            const sv::Value& top = values[--count];
            if (top.flags & 0x10) car = reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(top.value)));
        }
        const bool engine = remove_car_quietly(world, car);
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, engine ? 1 : 0);
        return 0;
    }
    if (lan_extern(world, function)) return 0;
    if (function == EXTERN_PLAYED_FROM_EDITOR) {
        const int how = g_return_editor && !g_played.empty() ? 1 : editor_level_running() ? 2 : 0;
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, how);
        return 0;
    }
    if (function == EXTERN_BACK_TO_EDITOR) {
        if (editor_level_running()) editor_hold_level();   // the menu has gone (MenuUnloading)
        else back_to_editor();
        return 0;
    }
    if (function == EXTERN_MAIN_MENU_AFTER_RUN) {
        editor_main_menu_after_run();
        return 0;
    }
    if (function != EXTERN_START_EDITOR_MODE) return g_call_extern(world, edx, function);
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    std::string map;
    if (count > 0) {
        const sv::Value& top = values[--count];
        if ((top.flags & 1) && top.text) map = top.text;
    }
    if (editor_mode_on()) editor_load_map(editor_start_map(map));
    else restart_game(true, map);
    return 0;
}

}  // namespace

// RemoveCar's taking away (below), also ON LEVELS' (trigger_mark.cpp): a car's Delete(1) with the World's script events
// off; false when it is no car (B_ENGINE), which is left.
bool remove_car_quietly(uint8_t* world, uint8_t* car) {
    uint8_t* vid = car ? *reinterpret_cast<uint8_t**>(car + O_VID) : nullptr;
    if (!world || !vid || *reinterpret_cast<int*>(vid + V_CLASS) != B_ENGINE) return false;
    uint32_t& flags = *reinterpret_cast<uint32_t*>(world + WORLD_FLAGS);
    const uint32_t before = flags;
    flags |= SCRIPTS_OFF;
    using Delete_t = void*(__fastcall*)(uint8_t* object, void* edx, int flags);
    (*reinterpret_cast<Delete_t*>(*reinterpret_cast<uint8_t**>(car)))(car, nullptr, 1);
    flags = (flags & ~SCRIPTS_OFF) | (before & SCRIPTS_OFF);
    return true;
}

// Starts the game again - in editor mode or not, on a map or (empty) at the main menu - and
// closes this one. Returns false when the new game could not be started.
bool restart_game(bool editor, const std::string& map, bool back_to_editor, const std::string& briefing) {
    std::string args;
    if (editor) args += " --editor";
    if (!map.empty()) args += " --test-map \"" + map + "\"";
    if (back_to_editor) args += " --return-editor";
    if (!briefing.empty()) args += " --briefing \"" + briefing + "\"";
    return restart_args(args);
}

// The same with switches of the caller's (lan.cpp: into a match; mp.cpp: back to the MULTIPLAYER page).
// A command line for the log: the match key (--mp-key, lan.cpp) written <key> - LocoFix.log goes into problem reports.
std::string logged(std::string command) {
    const size_t at = command.find("--mp-key ");
    if (at != std::string::npos) {
        const size_t from = at + 9, to = command.find(' ', from);
        command.replace(from, (to == std::string::npos ? command.size() : to) - from, "<key>");
    }
    return command;
}

bool restart_args(const std::string& args) {
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    std::string command = std::string("\"") + exe + "\"" + args;
    command += script_error_switch();   // a map's script stopped this game: the next one says why
    command += " --no-launcher --after " + std::to_string(GetCurrentProcessId());
    STARTUPINFOA startup = {sizeof startup};
    PROCESS_INFORMATION process = {};
    std::string line = command;
    if (!CreateProcessA(nullptr, &line[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process)) {
        patch::log("restart: %s could not be started (error %lu)", logged(command).c_str(), GetLastError());
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    patch::log("restart: %s", logged(command).c_str());
    auto* world = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (HWND window = world ? *reinterpret_cast<HWND*>(world + WORLD_HWND) : nullptr)
        PostMessageA(window, WM_CLOSE, 0, 0);
    return true;
}

// A custom map's script stopped the interpreter (script_check.cpp, the hook of exit): the game
// starts again straight into the main menu (not through the intro, whose script sets the menu's
// `return` flag to 0, which opens the player list) - in the editor on the map when it was played
// from there (File > Play the map), as BACK TO THE EDITOR does it. This game then ends as it did.
void restart_after_script_error() {
    if (g_return_editor && !g_played.empty()) {
        g_return_editor = false;
        restore_return_flag();
        restart_game(true, g_played);
    } else {
        restart_game(false, "maps\\menu.map");
    }
}

// EditorBriefing(1): the file of --briefing's map once EditorBriefing() took it, "" before and without the switch -
// a campaign's map lies two folders deeper (maps\custom_story\<campaign>\<map>\<map>.map), so the menu cannot make
// its file from the folder as it does a custom map's.
std::string restart_briefing_map() { return g_briefing_asked ? g_briefing : ""; }

// EditorBriefing() (custom_maps.cpp, extern 210): the folder of --briefing's map under maps\ (a campaign's map:
// custom_story\<campaign>\<map>), the first time it is asked; "" after that and without the switch.
std::string restart_briefing_take() {
    if (g_briefing_asked || g_briefing.empty()) return "";
    g_briefing_asked = true;
    const size_t first = g_briefing.find('\\'), last = g_briefing.find_last_of('\\');
    const std::string folder = first != std::string::npos && last > first ? g_briefing.substr(first + 1, last - first - 1) : "";
    patch::log("restart: the menu opens the briefing of %s", g_briefing.c_str());
    return folder;
}

// The first thing DllMain does: with --after <pid>, wait for that game to end.
void restart_wait() {
    std::string pid;
    if (!patch::take_switch("--after", nullptr, &pid)) return;
    const DWORD id = std::strtoul(pid.c_str(), nullptr, 10);
    HANDLE old = id ? OpenProcess(SYNCHRONIZE, FALSE, id) : nullptr;
    const DWORD start = GetTickCount();
    if (old) {
        WaitForSingleObject(old, WAIT_FOR_OLD_GAME_MS);
        CloseHandle(old);
    }
    g_waited = pid + " (" + std::to_string(GetTickCount() - start) + " ms)";
    start_time::add(start_time::OLD_GAME, static_cast<double>(GetTickCount() - start));
}

// After options.cpp, which took the DialogBoxParamA entry before us.
void install_restart() {
    if (!g_waited.empty()) patch::log("restart: waited for the old game %s", g_waited.c_str());
    g_no_launcher = patch::take_switch("--no-launcher");
    g_return_editor = patch::take_switch("--return-editor");
    patch::take_switch("--briefing", nullptr, &g_briefing);
    if (g_return_editor && !g_briefing.empty()) g_played = g_briefing;   // the map played, not the menu loaded first
    if (g_return_editor) g_return_flag_known = true, read_return_flag(g_return_flag);   // before the map's script sets it
    g_dialog_box = *reinterpret_cast<DialogBoxParamA_t*>(IAT_DialogBoxParamA);
    void* dialog_box = reinterpret_cast<void*>(&DialogBoxParamA_restart);
    patch::write(IAT_DialogBoxParamA, &dialog_box, sizeof dialog_box);

    // mov eax,fs:[0] / push -1
    const uint8_t call_extern[] = {0x64, 0xA1, 0x00, 0x00, 0x00, 0x00, 0x6A, 0xFF};
    g_call_extern = reinterpret_cast<CallExtern_t>(patch::hook(
        SCRIPT_CALL_EXTERN, call_extern, sizeof call_extern, reinterpret_cast<void*>(&CallExtern_restart),
        "Script_CallExtern"));
}

// frame_limit.cpp's Level_Load wrapper, before a level loads: with --return-editor, the main
// menu after the played map restarts the game in editor mode on that map.
void log_graphics_backend();   // options.cpp: which Direct3D dgVoodoo draws with, once

void restart_level_loading(const char* map) {
    log_graphics_backend();
    if (mp_leaving_match(map)) return;
    if (!g_return_editor || !map) return;
    const size_t length = std::strlen(map);
    const bool menu = length >= 8 && lstrcmpiA(map + length - 8, "menu.map") == 0;
    if (!g_briefing.empty()) {   // started at the menu on the map's briefing: back once the menu loads after a play
        if (!menu) g_map_played = true;
        else if (g_map_played) back_to_editor();
        return;
    }
    if (g_played.empty()) {
        g_played = map;
        return;
    }
    const size_t n = std::strlen(map);
    if (n >= 8 && lstrcmpiA(map + n - 8, "menu.map") == 0) back_to_editor();
}