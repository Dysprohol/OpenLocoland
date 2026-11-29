// LocoFix.dll - game fixes loaded by Locoland.exe at the start of WinMain.
//
// The exe calls LoadLibraryA("LocoFix.dll") before WinMain (patch in tools/patch_exe.py),
// so everything here happens before the game reads its configuration and creates the
// window. Messages go to logs\LocoFix.log in the game folder.
#include "patch.h"
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <vector>

void install_crash_log();
void install_language();
void install_editor_text();
void install_window();
void install_test_mode();
void install_resolutions();
void install_mode_list();
void install_camera();
void install_view_culling();
void install_profile();
void install_birth_animation();
void install_adopt_command();
void install_lava_robots();
void install_train_fold();
void install_shadow_leak();
void install_unit_limit();
void install_factions();
void install_red_lights();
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
void install_mouse_pan();
void install_screen_scaling();
void install_zoom();
void install_lost_surfaces();
void install_fog_buffer();
void install_region_pulse();
void install_region_fog();
void install_frame_limit();
void install_test_map();
void frame_limit_exit();
void install_script_random();
void install_script_log();
void install_script_value();
void install_world_script();
void install_script_refs();
void install_script_check();
void install_player_registry();
void install_level_save();
void install_editor();
void restart_wait();
void install_options();
void install_restart();
void install_update_check();
void install_dpi_awareness();
void install_test_registry();
void install_dpi_launcher();

namespace {

// The game writes its log to "logs\error<date> <time>.log" and renames it to logs\error.log
// only on a normal exit (removing the previous one); without a logs folder it drops the prefix
// and writes next to the exe (Log_Construct), so the folder is made here when it is missing
// (build.py makes it too). After a crash or a killed process the dated file stays behind, so
// they pile up. We keep the newest few - they may be needed to look into a crash - and delete
// the rest. LocoFix.log starts afresh every run.
constexpr size_t KEPT_ORPHAN_LOGS = 3;

void clean_up_logs() {
    const std::string folder = patch::log_folder();
    CreateDirectoryA(folder.c_str(), nullptr);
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
    DeleteFileA((folder + "LocoFix.log").c_str());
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

void log(const char* format, ...) {
    FILE* f = std::fopen((log_folder() + "LocoFix.log").c_str(), "a");
    if (!f) return;
    va_list a;
    va_start(a, format);
    std::vfprintf(f, format, a);
    va_end(a);
    std::fputc('\n', f);
    std::fclose(f);
}

}  // namespace patch

BOOL WINAPI DllMain(HINSTANCE, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        restart_wait();   // a restarted game waits for the old one first (restart.cpp)
        clean_up_logs();
        patch::log("LocoFix %s", LOCOFIX_VERSION);
        install_crash_log();   // first: an exception anywhere after this is in LocoFix.log (crash_log.cpp)
        install_test_registry();   // test mode: every setting read or written is the test key's, any exe (test_registry.cpp)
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
        install_dpi_awareness();   // first fix: everything after it reads the screen in real pixels (dpi_aware.cpp)
        install_language();
        install_editor_text();   // after install_language: its lookups go to the chosen pack
        install_window();
        install_resolutions();
        install_mode_list();
        install_camera();
        install_view_culling();
        install_profile();
        install_birth_animation();
        install_adopt_command();
        install_lava_robots();
        install_train_fold();
        install_shadow_leak();
        install_unit_limit();
        install_factions();
        install_red_lights();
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
        install_rain();
        install_script_random();
        install_script_log();
        install_script_value();
        install_world_script();
        install_script_refs();
        install_script_check();   // the editor's check of a map's script before it runs (script_check.cpp)
        install_player_registry();
        install_mouse_pan();
        // Screen scaling hooks RegisterClassA after test mode and calls test mode's
        // hook in turn, so test mode supplies the virtual cursor and screen scaling maps it.
        install_test_mode();
        install_screen_scaling();
        install_zoom();   // after screen scaling: the zoom's view draws through it (zoom.cpp, zoom_view.cpp)
        install_lost_surfaces();
        install_fog_buffer();
        install_region_pulse();
        install_region_fog();
        install_editor();   // after screen scaling: its window procedure goes in front
        install_level_save();
        install_test_map();
        install_frame_limit();
        install_options();   // after language and frame_limit: takes their CreateFileA and DialogBoxParamA
        install_restart();   // after options: takes its DialogBoxParamA entry
        install_update_check();   // after restart: takes its DialogBoxParamA entry
        install_dpi_launcher();   // after update_check: the start window opens unaware (dpi_aware.cpp)
    } else if (reason == DLL_PROCESS_DETACH) {
        frame_limit_exit();
    }
    return TRUE;
}
