// start_time.h: the start's line in LocoFix.log (changes.md 593).
#include "start_time.h"

#include <windows.h>

#include <cstring>

#include "patch.h"

namespace start_time {
namespace {

double g_part[PARTS] = {};
enum class Wait { None, Menu, Editor };
Wait g_wait = Wait::None;   // a level is loaded: its first frame drawn gives the line
bool g_menu_told = false, g_editor_told = false;

// Milliseconds since the process was made (its creation time, as Windows keeps it).
double since_process_start() {
    FILETIME made, ended, kernel, user, now;
    if (!GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user)) return 0;
    GetSystemTimeAsFileTime(&now);
    ULARGE_INTEGER a, b;
    a.LowPart = made.dwLowDateTime;
    a.HighPart = made.dwHighDateTime;
    b.LowPart = now.dwLowDateTime;
    b.HighPart = now.dwHighDateTime;
    return b.QuadPart > a.QuadPart ? static_cast<double>(b.QuadPart - a.QuadPart) / 10000.0 : 0;
}

bool is_menu(const char* map) {
    if (!map) return false;
    const size_t n = std::strlen(map);
    return n >= 8 && _stricmp(map + n - 8, "menu.map") == 0;
}

void tell(const char* where) {
    const double total = since_process_start();
    double counted = 0;
    for (int p = 0; p < LAUNCHER; ++p) counted += g_part[p];
    const double engine = total - counted - g_part[LAUNCHER] - g_part[OLD_GAME];
    patch::log("start: %.0f ms to %s (mods %.0f, merge %.0f, icons %.0f, palettes %.0f, shadows %.0f, key %.0f, scripts %.0f, "
               "engine %.0f; not counted: the launcher open %.0f ms, the old game's end %.0f ms)",
               total - g_part[LAUNCHER] - g_part[OLD_GAME], where, g_part[MODS], g_part[MERGE], g_part[ICONS],
               g_part[PALETTES], g_part[SHADOWS], g_part[KEY], g_part[SCRIPTS], engine > 0 ? engine : 0, g_part[LAUNCHER],
               g_part[OLD_GAME]);
}

}  // namespace

double now_ms() {
    static LARGE_INTEGER f = [] {
        LARGE_INTEGER q;
        QueryPerformanceFrequency(&q);
        return q;
    }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return static_cast<double>(t.QuadPart) * 1000.0 / static_cast<double>(f.QuadPart);
}

void add(Part part, double ms) {
    if (part >= 0 && part < PARTS) g_part[part] += ms;
}

void level_loaded(const char* map, bool editor) {
    if (editor && !g_editor_told) g_wait = Wait::Editor;
    else if (!editor && is_menu(map) && !g_menu_told) g_wait = Wait::Menu;
    else g_wait = Wait::None;
}

void frame_drawn() {
    if (g_wait == Wait::None) return;
    if (g_wait == Wait::Menu) {
        g_menu_told = true;
        tell("the menu");
    } else {
        g_editor_told = true;
        tell("the editor");
    }
    g_wait = Wait::None;
}

}  // namespace start_time
