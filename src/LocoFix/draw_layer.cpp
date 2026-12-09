// Our own drawing layer: the launcher's Graphics choice "OpenLocoland (test)" (GraphicsApi 3, options.cpp).
// Not written yet: the choice is stored and logged, and the game draws through dgVoodoo as before.
#include "patch.h"

#include <string>

namespace {

bool g_chosen = false;

}  // namespace

void install_draw_layer() {
    HKEY key;
    DWORD value = 0, size = sizeof value, type = 0;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "SOFTWARE\\Gromada\\Locoland", 0, KEY_QUERY_VALUE, &key) == ERROR_SUCCESS) {
        if (RegQueryValueExA(key, "GraphicsApi", nullptr, &type, reinterpret_cast<BYTE*>(&value), &size) != ERROR_SUCCESS ||
            type != REG_DWORD)
            value = 0;
        RegCloseKey(key);
    }
    g_chosen = value == 3;
    if (g_chosen) patch::log("draw layer: chosen, not ready yet - dgVoodoo draws");
}

void draw_layer_choose(bool on) {
    if (on != g_chosen) patch::log("draw layer: %s in the launcher", on ? "chosen" : "no longer chosen");
    g_chosen = on;
}

bool draw_layer_active(std::string*) { return false; }