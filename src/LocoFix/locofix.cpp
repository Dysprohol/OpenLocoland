// LocoFix.dll - game fixes loaded by Locoland.exe at the start of WinMain.
//
// The exe calls LoadLibraryA("LocoFix.dll") before WinMain (patch in tools/patch_exe.py),
// so everything here happens before the game reads its configuration and creates the
// window. Messages go to logs\LocoFix.log in the game folder.
#include "patch.h"
#include "thread_pool.h"
#include "wait_cursor.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <vector>

void install_crash_log();
void install_language();
void install_maps_place();
void install_editor_text();
void install_window();
void install_test_mode();
void install_maps_move();
void install_mp();
void install_resolutions();
void install_mode_list();
void install_camera();
void install_push_line_guard();
void install_view_culling();
void install_light_looks();
void install_profile();
void install_birth_animation();
void install_frozen();
void install_linked_phase();
void install_mirrored();
void install_adopt_command();
void install_split_stop();
void install_split_apart();
void install_repair_fire();
void install_repair_choice();
void install_level_types();
void install_side_flash();
void install_lava_robots();
void install_train_fold();
void install_shadow_leak();
void install_shadow_stencil();
void install_unit_limit();
void install_factions();
void install_own_army();      // own_army.cpp: the engine's tests of army 0 ask the player's army
void install_train_sides();   // unit_commander.cpp: the engine's rules of a train with several armies' cars ask the roles
void install_player_orders();
void install_build_mode_input();
void install_red_lights();
void install_view_walls();
void install_fast_ftol();
void install_layer10_lock();
void install_depth_blits();
void install_light_fill();
void install_mouse_coords();
void install_depot_rows();
void install_factory_log();
void install_status_bar();
void install_minimap();
void install_army_colours();
void install_rain();
void install_snow();
void install_draw_random();
void install_fpu_word();
void install_logic_side();
void install_point_attack();
void install_mouse_pan();
void install_screen_scaling();
void install_zoom();
void install_lost_surfaces();
void install_fog_buffer();
void install_region_pulse();
void install_region_fog();
void install_frame_limit();
void install_test_map();
void install_template_restore();
void frame_limit_exit();
void script_safety_report();   // script_safety.cpp: the guards' time
void install_script_random();
void install_horn_chance();
void install_factory_progress();
void install_factory_price();
void install_vid_record();
void install_sprite_runs();
void install_cannon_goal();
void install_script_log();
void install_script_value();
void install_world_script();
void install_script_refs();
void install_flame_end();
void install_live_objects();   // live_objects.cpp: the objects a script may name
void install_script_check();
void install_script_buffer();
void install_picture_buffer();
void install_mods_guard();
void install_player_registry();
void install_level_save();
void install_car_guard();   // car_guard.cpp
void install_editor();
void install_delivery_mark();
void install_target_mark();   // target_mark.cpp
void install_unit_info();     // unit_info.cpp
void install_water_regions();   // water_regions.cpp
void restart_wait();
void high_test_start();       // the high-memory test build only (high_test.cpp; empty otherwise)
void high_test_log_start();
void install_options();
void install_mods();
void install_restart();
void install_lan();
void install_update_check();
void install_dpi_awareness();
void install_test_registry();
void install_dpi_launcher();
void install_report();
void install_launcher_layout();
void log_summary();
void install_surface_log();
void install_draw_layer();
void install_draw_census();
void draw_census_exit();
void install_crash_marker();
void install_thread_pool();
void install_script_safety();

// crash_log.cpp's line for an exception nothing handled (the game ends)
extern const char CRASH_LINE[];

namespace {

// The game writes its log to "logs\error<date> <time>.log" and renames it to logs\error.log
// only on a normal exit (removing the previous one); without a logs folder it drops the prefix
// and writes next to the exe (Log_Construct), so the folder is made here when it is missing
// (build.py makes it too). After a crash or a killed process the dated file stays behind, so
// they pile up. We keep the newest few - they may be needed to look into a crash - and delete
// the rest. LocoFix.log starts afresh every run; the previous run's is kept as LocoFix-previous.log (a
// problem report made from the launcher - report.cpp - is usually about the run before), and when that run
// crashed (crash_log.cpp's line for an exception nothing handled) also as LocoFix-crash.log, kept until
// the next crash, and the launcher offers a report once. A second game of the same folder touches none of these
// (below).
constexpr size_t KEPT_ORPHAN_LOGS = 3;
bool g_crashed = false;   // the previous run ended with an exception nothing handled

// A second game started from the same folder while the first runs (a player's crash log of 2026-12-21: two starts
// moved the running game's LocoFix.log aside, and both games then wrote into one new LocoFix.log) takes a log of its
// own, LocoFix-2.log (-3 ... up to patch::MAX_COPIES), started afresh, and leaves every log of the first alone. Which
// copy a game is: the first free of the named mutexes of its game folder, held until the process ends.
using patch::MAX_COPIES;
char g_log_name[32] = "LocoFix.log";

int take_copy_number() {
    char path[MAX_PATH];
    const DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
    CharLowerBuffA(path, length);
    uint32_t hash = 2166136261u;   // FNV-1a of the exe's path in lower case: one set of mutexes a game folder
    for (DWORD i = 0; i < length; ++i) hash = (hash ^ static_cast<uint8_t>(path[i])) * 16777619u;
    for (int n = 1; n <= MAX_COPIES; ++n) {
        char name[64];
        std::snprintf(name, sizeof name, "Local\\OpenLocoland-LocoFix-%08X-%d", static_cast<unsigned>(hash), n);
        HANDLE mutex = CreateMutexA(nullptr, FALSE, name);
        if (mutex && GetLastError() != ERROR_ALREADY_EXISTS) return n;   // kept: the process's end gives it back
        if (mutex) CloseHandle(mutex);
    }
    return MAX_COPIES;   // all taken: the last copy's log is shared
}

void clean_up_logs() {
    const std::string folder = patch::log_folder();
    CreateDirectoryA(folder.c_str(), nullptr);
    const int copy = take_copy_number();
    if (copy > 1) {
        std::snprintf(g_log_name, sizeof g_log_name, "LocoFix-%d.log", copy);
        DeleteFileA((folder + g_log_name).c_str());
        return;
    }
    std::vector<std::string> orphans;
    WIN32_FIND_DATAA found;
    HANDLE h = FindFirstFileA((folder + "error????-??-?? ??h??m??.log").c_str(), &found);
    if (h != INVALID_HANDLE_VALUE) {
        do orphans.push_back(found.cFileName);
        while (FindNextFileA(h, &found));
        FindClose(h);
    }
    std::sort(orphans.begin(), orphans.end());   // the date in the name sorts oldest first
    for (size_t i = 0; i + KEPT_ORPHAN_LOGS < orphans.size(); ++i)
        DeleteFileA((folder + orphans[i]).c_str());
    const std::string log = folder + "LocoFix.log";
    if (FILE* f = std::fopen(log.c_str(), "rb")) {
        char buffer[8192];
        std::string text;
        for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;) text.append(buffer, n);
        std::fclose(f);
        g_crashed = text.find(CRASH_LINE) != std::string::npos;
        if (g_crashed) CopyFileA(log.c_str(), (folder + "LocoFix-crash.log").c_str(), FALSE);
    }
    if (!MoveFileExA(log.c_str(), (folder + "LocoFix-previous.log").c_str(), MOVEFILE_REPLACE_EXISTING)) DeleteFileA(log.c_str());
}

}  // namespace

namespace patch {

std::string game_folder() {
    char path[MAX_PATH];
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    char* slash = std::strrchr(path, '\\');
    if (slash) slash[1] = '\0';
    return slash ? path : "";
}

std::string log_folder() {
    return game_folder() + "logs\\";
}

const char* log_name() {
    return g_log_name;
}

// A line of LocoFix.log, the user's own folder written <user> (report.cpp).
void log(const char* format, ...) {
    if (pool::on_worker()) {   // a worker never writes the log (thread_pool.h: the rule)
        pool::violation("patch::log");
        return;
    }
    char first[1024];
    std::string text;
    va_list a;
    va_start(a, format);
    const int n = std::vsnprintf(first, sizeof first, format, a);
    va_end(a);
    if (n < 0) return;
    if (static_cast<size_t>(n) < sizeof first) {
        text.assign(first, n);
    } else {
        text.resize(static_cast<size_t>(n) + 1);
        va_start(a, format);
        std::vsnprintf(&text[0], text.size(), format, a);
        va_end(a);
        text.resize(static_cast<size_t>(n));
    }
    text = mask_user(text);
    FILE* f = std::fopen((log_folder() + g_log_name).c_str(), "a");
    if (!f) return;
    std::fwrite(text.data(), 1, text.size(), f);
    std::fputc('\n', f);
    std::fclose(f);
}

}  // namespace patch

// The previous run ended with an exception nothing handled (report.cpp offers a report once).
bool crashed_last_run() {
    return g_crashed;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        high_test_start();   // the high-memory test build: below 2 GB taken before anything else allocates
        restart_wait();   // a restarted game waits for the old one first (restart.cpp)
        // The game reads Locoland.cfg (StartDialogIsFull: the launcher's full screen box) and its data from the
        // working folder. Setup's Play button starts the game through Explorer (explorer.exe <game>\Locoland.exe),
        // which leaves Explorer's folder as the working folder: the .cfg was not found and the launcher had no full
        // screen box. The game's folder is set as a double click in Explorer sets it.
        char cwd[MAX_PATH] = "";
        GetCurrentDirectoryA(MAX_PATH, cwd);
        std::string here = cwd;
        if (!here.empty() && here.back() != '\\') here += '\\';
        const std::string folder = patch::game_folder();
        const bool moved = !folder.empty() && _stricmp(here.c_str(), folder.c_str()) != 0 && SetCurrentDirectoryA(folder.c_str());
        clean_up_logs();
        patch::log("LocoFix %s", LOCOFIX_VERSION);
        if (std::strcmp(g_log_name, "LocoFix.log") != 0)
            patch::log("log: another game of this folder is running - this one writes %s and leaves the logs of that one alone", g_log_name);
        high_test_log_start();
        if (moved) patch::log("working folder: %s was not the game's folder - set to the game's folder", cwd);
        install_crash_log();   // first: an exception anywhere after this is in LocoFix.log (crash_log.cpp)
        install_test_registry();   // test mode: every setting read or written is the test key's, any exe (test_registry.cpp)
        log_summary();   // what a problem report needs: the version, the copy, the system, the settings (report.cpp)
        // The patches fit one exe version only - we recognise it by the build date
        // in the PE header (2003-10-07, the Steam version; the same exe for all languages)
        // and its image size: the Italian CD's exe has the same date but is wrapped by a copy
        // protection (0x20d000), the English beta/demo's is another build (0x3F5345A5). On
        // any other exe nothing is patched and the game runs as the original.
        auto* dos = reinterpret_cast<IMAGE_DOS_HEADER*>(GetModuleHandleA(nullptr));
        auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(reinterpret_cast<uint8_t*>(dos) + dos->e_lfanew);
        if (nt->FileHeader.TimeDateStamp != 0x3F8275D4 || nt->OptionalHeader.SizeOfImage != 0x208000) {
            patch::log("unknown exe (built %08lX, image size %lX) - LocoFix inactive, no fixes applied",
                       static_cast<unsigned long>(nt->FileHeader.TimeDateStamp),
                       static_cast<unsigned long>(nt->OptionalHeader.SizeOfImage));
            return TRUE;
        }
        install_crash_marker();   // an exception nothing handles is said in LocoFix.log before the game ends (crash_log.cpp)
        install_thread_pool();   // the worker pool: the game thread's id, the cores, the test switches (thread_pool.cpp)
        install_wait_cursor();   // the hourglass through the start and the long steps, the window answering Windows (wait_cursor.cpp)
        install_dpi_awareness();   // first fix: everything after it reads the screen in real pixels (dpi_aware.cpp)
        install_language();
        // The exe's CreateFileA, innermost first (each hook calls the one installed before it): language.cpp's - it takes
        // the import ONLY while it is Windows' own, else "skipped CreateFileA ... unexpected import" and the language
        // pack's files (fonts, Strings.ini, the music) are not found - then this look at the input, then maps_place.cpp's
        // (with 667 its pages: a page it serves does not pass through this one - one open without a look), options, mods, script safety.
        // Keep this order in a merge: nothing between install_language and this line may take CreateFileA.
        install_wait_cursor_files();   // the exe's file opens look at the input through a step (wait_cursor.cpp)
        install_maps_place();   // after language, before options / mods / script safety: they see a map's name, the pack and Windows its folder (maps_place.cpp)
        install_maps_move();    // after maps_place and the test key (test_registry), before mods or any list reads maps\ (maps_move.cpp)
        install_editor_text();   // after install_language: its lookups go to the chosen pack
        install_window();
        install_resolutions();
        install_mode_list();
        install_camera();
        install_push_line_guard();   // a push line with no way between its ends is left out, not hung on (push_line_guard.cpp)
        install_view_culling();
        install_light_looks();   // the held editor draws the kinds a script swaps by the light as play shows them (light_looks.cpp)
        install_logic_side();   // before the profiler and the test record: they call on what it calls (logic_side.cpp)
        install_point_attack();   // a shot at a point aims at the ground shown there (point_attack.cpp)
        install_profile();
        install_birth_animation();
        install_frozen();   // objects held on a frame of their animation (frozen.cpp)
        install_linked_phase();   // a mod's part that starts in step with its parent (linked_phase.cpp)
        install_mirrored();   // objects drawn turned over left to right (mirrored.cpp)
        install_adopt_command();
        install_repair_fire();   // a car repaired above half hp keeps none of its fires (repair_fire.cpp)
        install_repair_choice();   // the key R and the enemy's AI: own repair points first, nearest by the route (repair_choice.cpp)
        install_side_flash();    // a side's capture flash tints the whole screen (side_flash.cpp)
        install_lava_robots();
        install_train_fold();
        install_split_stop();   // a train split while moving: the part behind stops without its order (split_stop.cpp)
        install_split_apart();   // the two parts of a split, held together in a curve: a step apart is no collision (split_apart.cpp)
        install_shadow_leak();
        install_unit_limit();
        install_factions();
        install_own_army();        // before install_mp, which needs every one of its tests
        install_train_sides();     // the same
        install_player_orders();   // a player's own order to an arrival's train the runner leads (player_orders.cpp), before mp's wrapper
        install_build_mode_input();   // the cheat build mode's clicks are its own, not the game's too (mods.cpp), before mp's wrapper
        install_red_lights();
        install_view_walls();     // view walls of a map's script (view_walls.cpp)
        install_fast_ftol();
        install_layer10_lock();
        install_depth_blits();
        install_light_fill();
        install_mouse_coords();
        install_depot_rows();
        install_factory_log();
        install_status_bar();
        install_minimap();
        install_army_colours();
        install_level_types();   // a level's changes to the object types end with the level (level_types.cpp)
        install_rain();
        install_snow();   // the falling snow over the whole view, kept on the map (snow.cpp)
        install_fpu_word();   // the game's logic on the x87 control word Direct3D 7 gave it (fpu_word.cpp)
        install_draw_random();   // the drawing's and the sound's own random numbers, not the simulation's (draw_random.cpp)
        install_script_random();
        install_horn_chance();   // the horn (SFX 153) seldom (horn_chance.cpp)
        install_flame_end();   // a flame that passes its target ends there (flame_end.cpp)
        install_factory_progress();
        install_factory_price();   // a mod's own price of a unit, apart from its build time (factory_price.cpp)
        install_vid_record();   // an object type's record of nDir below 1 or a weapon below 0 read safely (vid_record.cpp)
        install_sprite_runs();   // a sprite's run of 0 pixels draws nothing (sprite_runs.cpp)
        install_cannon_goal();   // a missile whose target changes sides flies on to its last place (cannon_goal.cpp)
        install_script_log();
        install_script_value();
        install_world_script();
        install_script_refs();
        install_live_objects();   // the world's objects now: what a script gives as one is looked up (live_objects.cpp)
        install_script_check();   // the editor's check of a map's script before it runs (script_check.cpp)
        install_script_buffer();   // after crash_log and script_check: a script's code of 1 MB, a larger one stopped (script_buffer.cpp)
        install_picture_buffer();   // a picture's pixels have 3 bytes after them: a 24-bit one's last pixel is read whole (picture_buffer.cpp)
        install_mods_guard();      // a mod's script that runs away is stopped (mods_scripts_guard.cpp)
        install_player_registry();
        install_mouse_pan();
        // Screen scaling hooks RegisterClassA after test mode and calls test mode's
        // hook in turn, so test mode supplies the virtual cursor and screen scaling maps it.
        install_test_mode();
        install_mp();   // the network mode, --mp-army (mp.cpp): after test mode, on the probe's machinery
        install_screen_scaling();
        install_shadow_stencil();   // overlapping shadows as one shade, the settings page's choice (shadow_stencil.cpp)
        install_zoom();   // after screen scaling: the zoom's view draws through it (zoom.cpp, zoom_view.cpp)
        install_lost_surfaces();
        install_fog_buffer();
        install_region_pulse();
        install_region_fog();
        install_editor();   // after screen scaling: its window procedure goes in front
        install_delivery_mark();   // after the editor: the scene's wrapper of its own out of editor mode (delivery_mark.cpp)
        install_target_mark();     // the WIN CONDITIONS' targets shown in play (target_mark.cpp)
        install_unit_info();       // the units' bars for every army, the marks for the viewing army (unit_info.cpp)
        install_water_regions();   // a water's region holds no walker (water_regions.cpp)
        install_level_save();
        install_car_guard();   // the cars a map gives: faults in LocoFix.log, a car on no rail point put on the rails, the save's belt (car_guard.cpp, 597)
        install_test_map();
        install_template_restore();   // the editor's template put back when its files are gone (template_restore.cpp)
        install_frame_limit();
        install_options();   // after language and frame_limit: takes their CreateFileA and DialogBoxParamA
        install_mods();   // after options: takes its CreateFileA and DialogBoxParamA, the mods' objects.res and launcher row (mods.cpp)
        install_restart();   // after mods: takes its DialogBoxParamA entry
        install_lan();       // the menu's HOST GAME / JOIN GAME (lan.cpp): --mp-back
        install_update_check();   // after restart: takes its DialogBoxParamA entry
        install_report();   // the launcher's Report a problem, the masked error.log header (report.cpp)
        install_draw_layer();    // the launcher's Graphics: OpenLocoland - our own DirectDraw on Direct3D 11 (draw_layer.cpp)
        install_draw_census();   // test mode, DrawCalls = 1: every drawing call counted (draw_census.cpp), after the layer
        install_surface_log();   // surfaces the game cannot make or lock, in LocoFix.log (surface_log.cpp)
        install_dpi_launcher();   // after update_check: the start window opens unaware (dpi_aware.cpp)
        install_launcher_layout();   // the launcher's layout: its rows moved into place, the last launcher hook (launcher_layout.cpp)
        install_script_safety();   // last: the outermost CreateFileA hook; a value no object, an index past the values, DEP (script_safety.cpp)
    } else if (reason == DLL_PROCESS_DETACH) {
        frame_limit_exit();
        script_safety_report();
        draw_census_exit();
    }
    return TRUE;
}
