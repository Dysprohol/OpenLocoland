// The map editor's template put back (docs/dev/changes.md 669).
//
// File > New and the editor's start (EDYTOR MAP in the menu, the desktop shortcut) make a new map with the
// script and the texts of maps\template\ (editor_newmap.cpp): template.lgc and objectives.txt, win.txt,
// loose.txt, brief.txt (through the language pack when it has its own). Setup installs that folder, hidden
// (tools/build.py HIDDEN_MAPS); a player who deletes it got new maps with an empty script and no texts. So the
// files the project wrote - tools/build_locofix.py's TEMPLATE_FILES, compiled in as template_files.h byte for
// byte as Setup installs them - are put back when the game starts and again right before the editor makes a
// new map (the folder can go while the game runs). Only a file that is not there is written; one that is there
// stays as it is, ours or changed by the player. template.map is not compiled in: its ground and rails are
// mission 1's, made at install from the player's own game, and nothing reads it - its path is only the name the
// editor starts on - so Setup's update puts it back. A folder that cannot be written (read-only, no room) is
// said once in LocoFix.log, and the new map takes the copy compiled in (template_read). The two other readers of
// template.lgc: the editor's save of a map that has no script yet (editor_mission.cpp) reads it through template_read
// too, and the mods' script check (mods_scripts.cpp), whose compiler reads it from the disk, puts it back first.
#include "patch.h"

#include <windows.h>

#include <cctype>
#include <string>

#include "template_files.h"

namespace {

constexpr const char* FOLDER = "maps\\template\\";
bool g_failure_said = false;   // a file not written, said once a run
bool g_read_said = false;      // a file not read (the copy compiled in taken), said once a run

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool there(const std::string& path) {
    const DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// The file written whole or not at all: a .new beside it, renamed into place.
bool write_whole(const std::string& path, const TemplateFile& t) {
    const std::string part = path + ".new";
    HANDLE f = CreateFileA(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(f, t.data, t.size, &written, nullptr) && written == t.size;
    CloseHandle(f);
    if (ok && MoveFileExA(part.c_str(), path.c_str(), MOVEFILE_WRITE_THROUGH)) return true;
    DeleteFileA(part.c_str());
    return false;
}

}  // namespace

// Puts back every file of TEMPLATE_FILES that is not in maps\template\ (the folder made and hidden as Setup
// makes it); `when` says in the log when it was done. Nothing is written or said when they are all there.
void template_restore(const char* when) {
    const std::string folder = patch::game_folder() + FOLDER;
    std::string back, failed;
    for (const TemplateFile& t : TEMPLATE_FILES) {
        const std::string path = folder + t.name;
        if (there(path)) continue;
        const DWORD a = GetFileAttributesA(folder.c_str());
        if (a == INVALID_FILE_ATTRIBUTES) {
            if (CreateDirectoryA(folder.c_str(), nullptr)) SetFileAttributesA(folder.c_str(), FILE_ATTRIBUTE_HIDDEN);
        } else if ((a & FILE_ATTRIBUTE_DIRECTORY) && !(a & FILE_ATTRIBUTE_HIDDEN)) {
            SetFileAttributesA(folder.c_str(), a | FILE_ATTRIBUTE_HIDDEN);
        }
        if (!write_whole(path, t) && there(path)) continue;   // another copy of the game running put it back first
        std::string& list = there(path) ? back : failed;
        list += (list.empty() ? "" : ", ") + std::string(t.name);
    }
    if (!back.empty()) patch::log("map template: %s put back in %s (%s)", back.c_str(), FOLDER, when);
    if (!failed.empty() && !g_failure_said) {
        g_failure_said = true;
        patch::log("map template: %s could not be written in %s (%s) - new maps take the copy in LocoFix", failed.c_str(),
                   FOLDER, when);
    }
}

// The file at `path` (relative to the game folder, as editor_newmap.cpp reads it); when it cannot be read and
// it is one of the template's files (maps\template\<name>, or a language pack's copy of one), the copy
// compiled in.
std::string template_read(const std::string& path) {
    HANDLE f = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f != INVALID_HANDLE_VALUE) {
        std::string data(GetFileSize(f, nullptr), '\0');
        DWORD got = 0;
        const bool ok = data.empty() || (ReadFile(f, &data[0], static_cast<DWORD>(data.size()), &got, nullptr) &&
                                         got == data.size());
        CloseHandle(f);
        if (ok) return data;
    }
    const std::string low = lower(path);
    for (const TemplateFile& t : TEMPLATE_FILES) {
        const std::string tail = std::string(FOLDER) + t.name;
        if (low.size() >= tail.size() && low.compare(low.size() - tail.size(), tail.size(), tail) == 0 &&
            (low.size() == tail.size() || low[low.size() - tail.size() - 1] == '\\')) {
            if (!g_read_said) patch::log("map template: %s could not be read - the copy in LocoFix is used", path.c_str());
            g_read_said = true;
            return std::string(reinterpret_cast<const char*>(t.data), t.size);
        }
    }
    return "";
}

void install_template_restore() { template_restore("the game's start"); }
