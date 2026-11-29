// What a map's script may do on the player's computer.
//
// The script language (maps\script\export.lgc) has functions that reach outside the game: Exec (152) runs any
// command through ShellExecuteA - any program, file or address; FCreate (178) creates a file and FOpen (176)
// opens one for reading AND writing ("r+t"), FWrite (174) then writing into it; Save (99) and SaveDemo (100)
// write a map or a demo file; SetReg (183) and DelReg (184) set and delete values of the registry - each with
// any path the script gives. A map is a script too, and maps are shared (the custom maps of Discord, the
// editor's Import): a downloaded map could write a file anywhere on the disk and start it.
//
// The game's own scripts never call Exec, FCreate, Save, SaveDemo or DelReg, open files only by paths inside
// the game's folder (maps\hiscores, maps\custom.lst, the lists of the menus) and touch only the game's key of
// the registry (SOFTWARE\Gromada\..., player_registry.cpp keeps it in HKEY_CURRENT_USER). So, through the hook
// of Script_CallExtern (restart.cpp):
//  - Exec starts nothing (but a web link, asked first - below);
//  - FOpen, FCreate, Save and SaveDemo take only a path inside the game's folder: relative, no drive or other
//    colon, no leading slash, no ".." part - any other is refused (FOpen and FCreate give 0, as for a file
//    that cannot be opened; Save and SaveDemo write nothing);
//  - SetReg and DelReg take only a key under SOFTWARE\Gromada\.
// Each refusal goes into logs\LocoFix.log with the function and what it was given, once per call. Reading
// (Load, MenuLoad, FRead, GetReg, music, movies) stays as it is: it changes nothing, and the game has no network.
//
// One use of Exec is worth keeping: a web page (a map author's page, a guide). An Exec of an http:// or https://
// address - nothing else in the text: no spaces, quotes or control characters - asks the player first, as Steam
// does for a link: the address in a window over the game, "Open it in your browser?", No the default button
// (Enter and Esc say no). Yes opens it in the default browser. An address the player turned down is not asked for
// again while the game runs, and while a question is open no other is shown, so a map cannot pile them up.
#include "patch.h"

#include <windows.h>
#include <shellapi.h>

#include <cctype>
#include <cstring>
#include <set>
#include <string>

#include "editor_text.h"
#include "script_value.h"

namespace {

constexpr size_t WORLD_SCRIPT = 0x14c;          // the World's script machine (Script*)
constexpr size_t WORLD_SCRIPT_COUNT = 0x150;    // values on the script stack
constexpr size_t WORLD_SCRIPT_VALUES = 0x158;   // the stack (sv::Value[])
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700; // void __thiscall Script_PushInt(Script*, int)

constexpr int EXTERN_SAVE = 99, EXTERN_SAVE_DEMO = 100, EXTERN_EXEC = 152, EXTERN_FOPEN = 176, EXTERN_FCREATE = 178,
              EXTERN_SETREG = 183, EXTERN_DELREG = 184;

using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);

int& count_of(uint8_t* world) { return *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT); }

// The text of the argument `back` places under the top of the stack (0 = the last argument); "" when it is no
// text or not there.
std::string arg(uint8_t* world, int back) {
    const int count = count_of(world);
    if (back >= count) return "";
    const sv::Value& v = (*reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES))[count - 1 - back];
    return (v.flags & 1) && v.text ? v.text : "";
}

// The call's arguments off the stack, as the engine's case would take them.
void drop(uint8_t* world, int n) {
    int& count = count_of(world);
    count = count > n ? count - n : 0;
}

// A path inside the game's folder: relative, no drive (or other colon), no leading slash, no ".." part.
bool inside_game(const std::string& path) {
    if (path.empty() || path[0] == '\\' || path[0] == '/' || path.find(':') != std::string::npos) return false;
    size_t start = 0;
    while (start <= path.size()) {
        const size_t end = path.find_first_of("\\/", start);
        const std::string part = path.substr(start, end == std::string::npos ? std::string::npos : end - start);
        if (part == "..") return false;
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return true;
}

// A key of the game's own: under SOFTWARE\Gromada\ (any case), no ".." part.
bool game_key(const std::string& key) {
    static const char PREFIX[] = "SOFTWARE\\Gromada\\";
    const size_t n = sizeof PREFIX - 1;
    if (key.size() <= n) return false;
    for (size_t i = 0; i < n; ++i)
        if (std::tolower(static_cast<unsigned char>(key[i])) != std::tolower(static_cast<unsigned char>(PREFIX[i]))) return false;
    return key.find("..") == std::string::npos;
}

constexpr size_t WORLD_HWND = 0x214;   // the game's window

// An http:// or https:// address and nothing else (no spaces, quotes or control characters), at most 1000 long.
bool web_link(const std::string& text) {
    if (text.size() > 1000) return false;
    auto starts = [&](const char* p) { return _strnicmp(text.c_str(), p, std::strlen(p)) == 0 && text.size() > std::strlen(p); };
    if (!starts("http://") && !starts("https://")) return false;
    for (unsigned char c : text)
        if (c <= ' ' || c == '"' || c == '\'' || c == '<' || c == '>' || c == '`' || c == 127) return false;
    return true;
}

std::set<std::string> g_declined;   // links the player turned down while the game runs
bool g_asking = false;              // a question is open

// Asks the player whether to open the link; opens it on yes.
void offer_link(uint8_t* world, const std::string& link) {
    if (g_asking || g_declined.count(link)) {
        patch::log("script safety: Exec(\"%s\") - not asked again", link.c_str());
        return;
    }
    g_asking = true;
    const HWND window = *reinterpret_cast<HWND*>(world + WORLD_HWND);
    const std::wstring text = ui_wide(ui_printf(ui_format("LinkAsk", "This map wants to open a web page:\n\n%s\n\nOpen it in your browser?"), link.c_str()));
    const int answer = MessageBoxW(window, text.c_str(), ui_wtext("LinkTitle", "A link from the map").c_str(),
                                   MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_SETFOREGROUND);
    g_asking = false;
    if (answer == IDYES) {
        ShellExecuteA(window, "open", link.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        patch::log("script safety: Exec(\"%s\") - the player opened the link", link.c_str());
    } else {
        g_declined.insert(link);
        patch::log("script safety: Exec(\"%s\") - the player did not open the link", link.c_str());
    }
}

const char* name_of(int function) {
    switch (function) {
    case EXTERN_SAVE: return "Save";
    case EXTERN_SAVE_DEMO: return "SaveDemo";
    case EXTERN_EXEC: return "Exec";
    case EXTERN_FOPEN: return "FOpen";
    case EXTERN_FCREATE: return "FCreate";
    case EXTERN_SETREG: return "SetReg";
    case EXTERN_DELREG: return "DelReg";
    default: return "?";
    }
}

}  // namespace

// restart.cpp's Script_CallExtern hook: true when the call was refused here (its arguments taken, its result
// pushed); false - the engine runs it as before.
bool script_safety_extern(uint8_t* world, int function) {
    switch (function) {
    case EXTERN_EXEC: {
        const std::string command = arg(world, 0);
        drop(world, 1);
        if (web_link(command)) offer_link(world, command);
        else patch::log("script safety: Exec(\"%s\") refused - a map's script does not start programs", command.c_str());
        return true;
    }
    case EXTERN_FOPEN:
    case EXTERN_FCREATE:
    case EXTERN_SAVE:
    case EXTERN_SAVE_DEMO: {
        const std::string path = arg(world, 0);
        if (inside_game(path)) return false;
        drop(world, 1);
        if (function == EXTERN_FOPEN || function == EXTERN_FCREATE)
            reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, 0);   // as a file that cannot be opened
        patch::log("script safety: %s(\"%s\") refused - only a path inside the game's folder", name_of(function), path.c_str());
        return true;
    }
    case EXTERN_SETREG:
    case EXTERN_DELREG: {
        const int args = function == EXTERN_SETREG ? 3 : 2;   // (path, name, value) / (path, name), the path deepest
        const std::string key = arg(world, args - 1);
        if (game_key(key)) return false;
        const std::string value_name = arg(world, args - 2);
        drop(world, args);
        patch::log("script safety: %s(\"%s\", \"%s\") refused - only the game's key SOFTWARE\\Gromada\\",
                   name_of(function), key.c_str(), value_name.c_str());
        return true;
    }
    default: return false;
    }
}
