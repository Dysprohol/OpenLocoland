// The mods' scripts: a mod's scripts\*.lgc joined into the script of a level whose map uses the mod.
//
// The game's common gametact.lgc includes maps\script\mods.lgc (shipped empty) and its GameTact() calls ModsTact()
// only #ifdef MODS_TACT, so a level without mods' scripts compiles to the same bytecode as before. When the level
// being loaded has some, the game's open of maps\script\mods.lgc opens the joined file instead (options.cpp's
// CreateFileA, as wholes.cpp does for its kinds).
#include "patch.h"

#include <string>

namespace {

std::string g_level_file;   // the joined scripts of the level being loaded, or "" (the shipped empty file)

std::string lower(std::string s) {
    for (char& c : s) {
        if (c == '/') c = '\\';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

}  // namespace

// options.cpp's CreateFileA: the file the game opens in place of maps\script\mods.lgc, else "".
std::string mods_scripts_file(const char* path) {
    if (!path || g_level_file.empty()) return {};
    static const std::string file = "maps\\script\\mods.lgc";
    const std::string p = lower(path);
    if (p.size() < file.size() || p.compare(p.size() - file.size(), file.size(), file) != 0) return {};
    if (p.size() > file.size() && p[p.size() - file.size() - 1] != '\\') return {};
    return g_level_file;
}
