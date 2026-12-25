// What a map's script may do on the player's computer.
//
// The script language (maps\script\export.lgc) has functions that reach outside the game: Exec (152) runs any
// command through ShellExecuteA - any program, file or address; FCreate (178) creates a file and FOpen (176)
// opens one for reading AND writing ("r+t"), FWrite (174) then writing into it; Save (99) and SaveDemo (100)
// write a map or a demo file; SetReg (183) and DelReg (184) set and delete values of the registry - each with
// any path the script gives; Load (98), MenuLoad (102), PlayMusicFile (136) and PlayMovie (142) open any path,
// a server's (\\server\share) and, for a movie, an address (DirectShow's RenderFile) too. A map is a script too,
// and maps are shared (the custom maps of Discord, the editor's Import): a downloaded map could write a file
// beside the exe or anywhere, set what the game reads, and make Windows connect to another computer.
//
// The rules are script_paths.h's (what the game's own scripts and the editor's maps use, looked for in all of
// them); through the hook of Script_CallExtern (restart.cpp):
//  - Exec starts nothing (but a web link, asked first - below);
//  - FCreate writes only a data file (no extension, .txt .dat .csv .log) in the running map's own folder, or the
//    high scores (hiscores, hiscores.txt) of a map in maps\ - after the path's own rules (no drive, stream, device
//    name, short name, trailing dot or space, "..") the disk is asked too (script_disk.h): the folder's final path
//    (junctions, links and short names followed) must be the one named inside the game's folder, a file there
//    already a plain file of that name (no link; no second hard link where the file system counts them), and that
//    name is removed before the engine makes the file anew, so another name of the old file keeps its content.
//    Anything else gives 0, as a file that cannot be opened;
//  - FOpen keeps reading every file inside the game's folder, always read-only ("rt"; no script writes through it):
//    FRead works as before, FWrite writes nothing;
//  - Save and SaveDemo write nothing (no script calls them);
//  - SetReg and DelReg take only the Players key and the values the game's scripts keep there (player, progress,
//    scores, sound and the settings page's), a text of at most 256 characters;
//  - Load, MenuLoad and the briefing's pages (briefing_pages.cpp) open no server's path or address, PlayMusicFile
//    and PlayMovie only a file inside the game's folder (a movie of the game's kinds: .avi .wmv .mpg .mpeg).
// Each refusal goes into logs\LocoFix.log with the function and what it was given, once per call (FOpen's
// read-only opens once per file). GetReg and FRead stay as they are.
//
// One use of Exec is worth keeping: a web page (a map author's page, a guide). An Exec of an http:// or https://
// address - nothing else in the text: no spaces, quotes, backslashes or control characters - asks the player first, as
// Steam does for a link: the address in a window over the game, "Open it in your browser?", No the default button
// (Enter and Esc say no). Yes opens it in the default browser. An address the player turned down is not asked for
// again while the game runs, and while a question is open no other is shown, so a map cannot pile them up.
#include "patch.h"
#include "reg_number.h"

#include <windows.h>
#include <shellapi.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "custom_maps.h"
#include "editor_text.h"
#include "guard_time.h"
#include "script_disk.h"

std::string editor_run_source();   // editor.cpp: the map the quick test's copy stands for, "" none
int editor_test_level();           // editor.cpp: TEST AT's level while the level runs inside the editor, 0 none
void mp_enable_dep();              // mp.cpp: DEP for this process, once
#include "script_paths.h"
#include "script_externs_table.h"
#include "script_value.h"

bool live_object(uint32_t value);   // live_objects.cpp
void install_script_bounds();       // script_bounds.cpp
void script_bounds_say();
void script_bounds_report(double cycles_per_ms);   // script_bounds.cpp
void install_script_orders();                      // script_orders.cpp: the world's objects' orders
void install_engine_acts();                        // engine_acts.cpp: what the engine does with a script's numbers
void orders_report();
bool orders_rail_point(uint32_t value);
bool orders_is_engine(uint8_t* object);
bool object_vid_kind_same(uint8_t* object, long long nvid);   // engine_acts.cpp: act 62's VID of the object's kind
bool nvid_kind_same(long long own, long long nvid);
bool rail_under_car(uint8_t* rail);                            // engine_acts.cpp: a rail with a car on its points
void orders_given(uint8_t* unit, long long act, long long var1);
void orders_before_extern(int function);
void orders_after_extern(int function);

unsigned long long g_guard_cycles = 0;   // guard_time.h
unsigned long long g_guard_tsc0 = 0;
LARGE_INTEGER g_guard_qpc0 = {};

namespace {

constexpr size_t WORLD_FLAGS = 0x04;            // 0x200: a demo plays (FOpen and FCreate open nothing then)
constexpr size_t WORLD_LEVEL_FILE = 0x14;       // char*: the level being played
constexpr size_t WORLD_SCRIPT = 0x14c;          // the World's script machine (Script*)
constexpr size_t WORLD_SCRIPT_COUNT = 0x150;    // values on the script stack
constexpr size_t WORLD_SCRIPT_VALUES = 0x158;   // the stack (sv::Value[])
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700; // void __thiscall Script_PushInt(Script*, int)
constexpr uintptr_t CRT_FOPEN = 0x457a86;       // the exe's fopen(name, mode): its FILE* is what FRead and FClose take
constexpr uintptr_t WORLD_MAP_ERROR = 0x442be0; // World_MapError(code, text, value): FOpen's "7 file not found"

constexpr int EXTERN_LOAD = 98, EXTERN_SAVE = 99, EXTERN_SAVE_DEMO = 100, EXTERN_MENU_LOAD = 102, EXTERN_PLAY_MUSIC_FILE = 136,
              EXTERN_PLAY_MOVIE = 142, EXTERN_EXEC = 152, EXTERN_FOPEN = 176, EXTERN_FCREATE = 178, EXTERN_SETREG = 183,
              EXTERN_DELREG = 184;

using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);
using CrtFopen_t = void*(__cdecl*)(const char* name, const char* mode);
using MapError_t = void(__cdecl*)(int code, const char* text, int value);

int& count_of(uint8_t* world) { return *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT); }

const sv::Value* value_at(uint8_t* world, int back) {
    const int count = count_of(world);
    if (back < 0 || back >= count) return nullptr;
    return &(*reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES))[count - 1 - back];
}

// The text of the argument `back` places under the top of the stack (0 = the last argument), read as the engine's
// ScriptValue_ToString reads it - an int (flag 2) as its digits, any other value as its text, whatever else its flags
// say - so what is judged here is what the engine then uses; "" when it is not there.
std::string arg(uint8_t* world, int back) {
    const sv::Value* v = value_at(world, back);
    if (!v) return "";
    if (v->flags & 2) return std::to_string(v->value);
    return v->text ? v->text : "";
}

// The argument as the engine's ScriptValue_ToInt reads it (a text by String_ToInt's rule); 0 when it is not there.
long long arg_int(uint8_t* world, int back) {
    const sv::Value* v = value_at(world, back);
    return v ? sv::ToInt(*v) : 0;
}

// The call's arguments off the stack, as the engine's case would take them.
void drop(uint8_t* world, int n) {
    int& count = count_of(world);
    count = count > n ? count - n : 0;
}

// PlayMusicFile's and PlayMovie's file end in DirectShow, which opens it itself (not through the exe's CreateFileA):
// a player's map's music or movie named by its name's path (maps\<name>\...) is handed to the engine as the path of
// the folder where the map lies (maps_place, docs/dev/maps-folders.md) - the engine keeps it for the music's replays.
void place_arg(uint8_t* world, int back) {
    constexpr uintptr_t STRING_ASSIGN_CSTR = 0x426540;   // char** __thiscall String_AssignCStr(char** this, char* source)
    using AssignCStr_t = char**(__fastcall*)(char** string, void* edx, const char* text);
    auto* v = const_cast<sv::Value*>(value_at(world, back));
    if (!v || !(v->flags & 1) || !v->text) return;
    const std::string from = v->text, to = maps_place_path(from);
    if (to != from) reinterpret_cast<AssignCStr_t>(STRING_ASSIGN_CSTR)(&v->text, nullptr, to.c_str());
}

void push_int(uint8_t* world, int value) { reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, value); }

// ---- the disk's answer for a write (script_disk.h) ----

// The running map's own folder, relative to the game's folder ("" none).
std::string level_file(uint8_t* world) {
    const char* level = *reinterpret_cast<const char* const*>(world + WORLD_LEVEL_FILE);
    return level ? level : "";
}
std::string own_folder(uint8_t* world) { return script_paths::own_folder(level_file(world), patch::game_folder()); }

// Whether a script may write `path`, and the file made ready for it: script_paths.h's rule, then the disk's
// (script_disk.h: judged on handles held until the engine's open - the folder really that one, a file there a plain
// one of that name and removed, the file made anew). `why` says why not. The editor's quick test runs a copy in
// maps\_run\: the map it is a copy of has its own folder too (editor_run_source).
bool may_write(uint8_t* world, const std::string& path, script_disk::Hold& hold, std::string& why) {
    script_paths::Write w = script_paths::write_rule(path, own_folder(world));
    const std::string source = editor_run_source();
    if (!w.ok && !source.empty()) {
        const script_paths::Write from_source = script_paths::write_rule(path, script_paths::own_folder(source, patch::game_folder()));
        if (from_source.ok) w = from_source;
    }
    if (!w.ok) {
        why = w.why;
        return false;
    }
    const bool ok = script_disk::prepare_write(patch::game_folder(), w, hold, why);
    // the handles' numbers, for the test rig's proof (a write is rare: the end screen's high scores)
    patch::log("script safety: %s - %s", w.normal.c_str(), hold.said.c_str());
    return ok;
}

// ---- Exec's link ----

constexpr size_t WORLD_HWND = 0x214;   // the game's window

std::set<std::string> g_declined;   // links the player turned down while the game runs
bool g_asking = false;              // a question is open
std::set<std::string> g_read_only;  // the files FOpen opened read-only, said once each
std::set<std::string> g_media_said; // the music and movies let through, said once each (the rig's quiet runs play none)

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
    case EXTERN_LOAD: return "Load";
    case EXTERN_SAVE: return "Save";
    case EXTERN_SAVE_DEMO: return "SaveDemo";
    case EXTERN_MENU_LOAD: return "MenuLoad";
    case EXTERN_PLAY_MUSIC_FILE: return "PlayMusicFile";
    case EXTERN_PLAY_MOVIE: return "PlayMovie";
    case EXTERN_EXEC: return "Exec";
    case EXTERN_FOPEN: return "FOpen";
    case EXTERN_FCREATE: return "FCreate";
    case EXTERN_SETREG: return "SetReg";
    case EXTERN_DELREG: return "DelReg";
    default: return "?";
    }
}

bool demo_plays(uint8_t* world) { return (*reinterpret_cast<uint32_t*>(world + WORLD_FLAGS) & 0x200) != 0; }

// ---- the engine's pointers a script holds as numbers ----

constexpr int EXTERN_ACTION = 79, EXTERN_ADD_COMMAND = 82, EXTERN_SET_COMMANDS = 97, EXTERN_MENU_ACTION = 106, EXTERN_FWRITE = 174,
              EXTERN_FREAD = 175, EXTERN_FCLOSE = 177, EXTERN_FEOF = 179, EXTERN_GETREG = 182, EXTERN_START_EDITOR = 200,
              EXTERN_IMPORT_MAP = 216, EXTERN_DELETE_MAP = 217, EXTERN_LAN_JOIN = 186, EXTERN_LAN_HOST = 191, EXTERN_LAN_HOST_NET = 151,
              EXTERN_LAN_JOIN_NET = 149, EXTERN_CHARAT = 153, EXTERN_PRINTF = 172, EXTERN_ADD_UNIT_LIMIT = 249,
              EXTERN_GET_EFFECT_STATE = 148, EXTERN_GET_COMMANDS = 96;
constexpr size_t OBJ_COMMAND_COUNT = 0x5c;   // GameObject.commands (+0x58) .count
constexpr uintptr_t SCRIPT_PUSH_STRING = 0x442550;   // void __thiscall Script_PushString(Script*, char** text): a copy
using PushString_t = void(__fastcall*)(uint8_t* script, void* edx, char** text);

void push_string(uint8_t* world, const std::string& text) {
    std::string copy = text;
    char* s = copy.empty() ? const_cast<char*>("") : &copy[0];
    reinterpret_cast<PushString_t>(SCRIPT_PUSH_STRING)(world + WORLD_SCRIPT, nullptr, &s);
}

// TEST AT (568): the scripts' Players key (menu.lgc, basefunctions.lgc: "SOFTWARE\Gromada\steam\Players", any case) and a
// player's level in it, d0 ... d99 (GetDifficulty: d + the current player's number)
bool players_key(const std::string& key) { return _stricmp(key.c_str(), "SOFTWARE\\Gromada\\steam\\Players") == 0; }
bool player_level_value(const std::string& name) {
    return name.size() >= 2 && name.size() <= 3 && name[0] == 'd' &&
           std::all_of(name.begin() + 1, name.end(), [](char c) { return c >= '0' && c <= '9'; });
}
bool g_test_level_said = false;

// The files FOpen and FCreate gave the scripts (the engine's FILE*, a number to a script): FWrite, FRead, FClose and
// FEof take only one of them, so a number a script makes up never reaches the C runtime as a FILE* (fputs, fclose of
// any memory). A number either is one of them or not on both computers of a match alike: they compare equal values.
std::set<uintptr_t> g_files;

// The value `back` places under the top as an object the engine may call through (world_script.h object_value: marked
// as an object, no text, live), or null.
uint8_t* object_arg(uint8_t* world, int back) {
    const sv::Value* v = value_at(world, back);
    if (!v || !(v->flags & 0x10) || (v->flags & 1) || v->value == 0) return nullptr;
    if (!live_object(static_cast<uint32_t>(v->value))) return nullptr;
    return reinterpret_cast<uint8_t*>(static_cast<uintptr_t>(static_cast<uint32_t>(v->value)));
}

// A refusal said in LocoFix.log: each kind (its text) its first 5 times, then once that more are not said - a script's
// loop can make one every step.
std::map<std::string, int> g_refusals_said;
void say_refused(const std::string& text) {
    const int n = ++g_refusals_said[text];
    if (n <= 5) patch::log("script safety: %s", text.c_str());
    else if (n == 6) patch::log("script safety: %s - more of it not said", text.c_str());
}

// Whether the level being played is the game's own main menu (maps\menu.map: the game's file, which no map's import
// writes - exchange_install puts a map only in maps\<name>\).
bool menu_level(uint8_t* world) {
    std::string l = script_paths::lower(level_file(world));
    for (char& c : l)
        if (c == '/') c = '\\';
    const std::string game = script_paths::lower(patch::game_folder());
    if (!game.empty() && l.compare(0, game.size(), game) == 0) l = l.substr(game.size());
    while (l.compare(0, 2, ".\\") == 0) l.erase(0, 2);
    return l == "maps\\menu.map";
}

// Said from the next call of a script function (the counters are the stubs', install_script_safety, and charat's). A
// value that is no object where one is taken gives none in world_script.h's pops (the game's error.log says each).
long g_bad_chars = 0, g_bad_chars_said = 0;

// The interpreter's write of one character of a text variable, s[i] = c (opcode 0x26, at 0x43cc6a: the script's index on
// the text's own memory, no bound): only inside the text's characters - not its terminating 0, not past it, never in
// the shared empty text of the game (0x4a9d6c). Called by the stub with the text and the index; 1 lets the write be.
int __cdecl char_write_ok(const char* text, int index) {
    if (text && index >= 0 && index < static_cast<int>(std::strlen(text))) return 1;
    ++g_bad_chars;
    return 0;
}

// Whether `address` (var1 of ACT_SET_TEXT / ACT_SET_FILE) is the text of one of the script's own text values (`&text`).
bool text_address(uint8_t* world, long long address) {
    const uint8_t* script = world + WORLD_SCRIPT;
    const auto* values = *reinterpret_cast<const sv::Value* const*>(script + 0xc);
    const int32_t capacity = *reinterpret_cast<const int32_t*>(script + 8);
    const long long slot = script_paths::text_slot(static_cast<unsigned long long>(static_cast<uint32_t>(address)),
                                                   reinterpret_cast<uintptr_t>(values), capacity);
    return slot >= 0 && (values[slot].flags & 1) && values[slot].text;
}

// The text of the script's own text value whose address is `address` (text_address said yes), else "".
std::string text_at(uint8_t* world, long long address) {
    const uint8_t* script = world + WORLD_SCRIPT;
    const auto* values = *reinterpret_cast<const sv::Value* const*>(script + 0xc);
    const int32_t capacity = *reinterpret_cast<const int32_t*>(script + 8);
    const long long slot = script_paths::text_slot(static_cast<unsigned long long>(static_cast<uint32_t>(address)),
                                                   reinterpret_cast<uintptr_t>(values), capacity);
    return slot >= 0 && values[slot].text ? values[slot].text : "";
}

void say_counters() {
    static long char_lines = 0;   // 20 lines, then one a 10000 (a loop that meets the bound)
    if (g_bad_chars != g_bad_chars_said && (char_lines < 20 || g_bad_chars - g_bad_chars_said >= 10000)) {
        ++char_lines;
        patch::log("script safety: %ld reads or writes of a text's character past its end - not done (a read gives 0)", g_bad_chars - g_bad_chars_said);
        g_bad_chars_said = g_bad_chars;
    }
    script_bounds_say();
}

// The game's open of a file (the outermost hook of the exe's CreateFileA import: the language pack's, options',
// the mods' redirects are inside it). A path of another computer or a device - \\server\..., \\?\UNC\..., \??\...,
// \\.\... - is refused unless it is inside the game's own folder (which may be on a share): a map's #include, a text
// object's or a behaviour's file, a VID's picture named in a .map, anything a script or a map names. A script the
// compiler is about to read is looked at through the very handle it reads: compiled bytecode, an #include name longer
// than the compiler's buffer (script_paths::lgc_problem) - refused, the compile then fails as for a missing file.
using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
CreateFileA_t g_create_file = nullptr;
std::set<std::string> g_opens_said;   // under g_opens_lock: the script check's thread opens files too
std::mutex g_opens_lock;
bool first_said(const std::string& n) {
    std::lock_guard<std::mutex> l(g_opens_lock);
    return g_opens_said.insert(n).second;
}

std::string lgc_check(HANDLE h) {
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(h, &size)) return "its size could not be read";
    if (size.QuadPart > (16 << 20)) return "larger than 16 MB";
    std::string data(static_cast<size_t>(size.QuadPart), '\0');
    DWORD got = 0;
    const bool read = data.empty() || (ReadFile(h, &data[0], static_cast<DWORD>(data.size()), &got, nullptr) && got == data.size());
    LARGE_INTEGER zero{};
    SetFilePointerEx(h, zero, nullptr, FILE_BEGIN);
    if (!read) return "it could not be read";
    return script_paths::lgc_problem(data);
}

bool ends_with_lgc(const std::string& n) { return n.size() > 4 && script_paths::lower(n.substr(n.size() - 4)) == ".lgc"; }

HANDLE WINAPI CreateFileA_safety(LPCSTR name, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security, DWORD disposition, DWORD flags,
                                 HANDLE template_file) {
    const std::string n = name ? name : "";
    if (!script_paths::open_allowed(n, patch::game_folder())) {
        if (first_said(n)) patch::log("script safety: the game's open of \"%s\" refused - a path of another computer or a device", n.c_str());
        SetLastError(ERROR_ACCESS_DENIED);
        return INVALID_HANDLE_VALUE;
    }
    const HANDLE h = g_create_file(name, access, share, security, disposition, flags, template_file);
    if (h != INVALID_HANDLE_VALUE && disposition == OPEN_EXISTING && (access & GENERIC_READ) && ends_with_lgc(n)) {
        const std::string why = lgc_check(h);
        if (!why.empty()) {
            CloseHandle(h);
            if (first_said(n)) patch::log("script safety: the script \"%s\" not opened - %s", n.c_str(), why.c_str());
            SetLastError(ERROR_ACCESS_DENIED);
            return INVALID_HANDLE_VALUE;
        }
    }
    return h;
}

}  // namespace

// briefing_pages.cpp: a page list or file a script names that reaches another computer is not read.
bool script_path_network(const std::string& path) { return script_paths::network(path); }

// The engine's guards that are no script function (locofix.cpp, last of the CreateFileA hooks: it is the outermost).
//  - the compiler's and the interpreter's bounds (script_bounds.cpp): a function's call only as the game declares it,
//    #include and #define within their buffers, an indexed access within the script's own variables - the same
//    count on both computers of a match (the same script), so the same result;
//  - the exe's CreateFileA (CreateFileA_safety);
//  - DEP for the whole run (it was the network game's: mp.cpp mp_enable_dep): code is no longer run from the heap or
//    the stack, which an error of the engine's memory could have reached.
void install_script_safety() {
    install_script_bounds();   // the compiler's bounds and an index within the script's own variables (script_bounds.cpp)
    install_script_orders();   // the orders' objects, rail points, references, act 71, a dying object's delete (script_orders.cpp)
    install_engine_acts();     // animations 0-16, a car's ammo slots, the ground's cells, freed rail points, copied orders

    // s[i] = c on a text variable (opcode 0x26): mov edx,[esp+0x2c] (the index); mov ecx,[ecx] (the text);
    // mov [ecx+edx],al - only when char_write_ok says so
    constexpr uintptr_t CHAR_AT = 0x43cc64, CHAR_BACK = 0x43cc6d;
    static const uint8_t char_expected[] = {0x8B, 0x54, 0x24, 0x2C, 0x8B, 0x09, 0x88, 0x04, 0x11};
    if (!patch::check(CHAR_AT, char_expected, sizeof char_expected)) {
        patch::log("skipped script safety's character bound @ %08X: unexpected bytes", static_cast<unsigned>(CHAR_AT));
    } else if (auto* stub = static_cast<uint8_t*>(VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE))) {
        size_t n = 0;
        const auto put = [&](std::initializer_list<uint8_t> bytes) { for (uint8_t b : bytes) stub[n++] = b; };
        const auto rel_to = [&](uintptr_t target) {
            const uint32_t rel = static_cast<uint32_t>(target - (reinterpret_cast<uintptr_t>(stub) + n + 4));
            std::memcpy(stub + n, &rel, 4);
            n += 4;
        };
        put({0x8B, 0x54, 0x24, 0x2C});   // mov edx, [esp+0x2c]   (the index)
        put({0x8B, 0x09});               // mov ecx, [ecx]        (the text)
        put({0x50, 0x51, 0x52});         // push eax; push ecx; push edx   (kept)
        put({0x52, 0x51});               // push edx; push ecx    (char_write_ok(text, index))
        put({0xE8});                     // call char_write_ok
        rel_to(reinterpret_cast<uintptr_t>(&char_write_ok));
        put({0x83, 0xC4, 0x08});         // add esp, 8
        put({0x85, 0xC0});               // test eax, eax
        put({0x5A, 0x59, 0x58});         // pop edx; pop ecx; pop eax   (the flags stay)
        put({0x74, 0x03});               // jz over the write
        put({0x88, 0x04, 0x11});         // mov [ecx+edx], al
        put({0xE9});                     // jmp CHAR_BACK
        rel_to(CHAR_BACK);
        uint8_t jump[9] = {0xE9, 0, 0, 0, 0, 0x90, 0x90, 0x90, 0x90};
        const uint32_t rel = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stub) - (CHAR_AT + 5));
        std::memcpy(jump + 1, &rel, 4);
        patch::write(CHAR_AT, jump, sizeof jump);
        patch::log("script safety: a text's character written only inside it @ %08X", static_cast<unsigned>(CHAR_AT));
    }

    g_guard_tsc0 = __rdtsc();
    QueryPerformanceCounter(&g_guard_qpc0);

    constexpr uintptr_t IAT_CreateFileA = 0x4750f8;
    g_create_file = *reinterpret_cast<CreateFileA_t*>(IAT_CreateFileA);
    void* create_file = reinterpret_cast<void*>(&CreateFileA_safety);
    patch::write(IAT_CreateFileA, &create_file, sizeof create_file);

    char v[4] = {};
    if (GetEnvironmentVariableA("LOCOFIX_NODEP", v, sizeof v) && v[0] == '1') patch::log("script safety: DEP left as it is (LOCOFIX_NODEP)");
    else mp_enable_dep();
}

// restart.cpp's Script_CallExtern hook: true when the call was refused here (its arguments taken, its result
// pushed); false - the engine runs it as before.

// restart.cpp's Script_CallExtern hook, after the call (also one refused here): what an order's text named
// (script_orders.cpp), and the values the call took against the count its function takes (script_externs_table.h) - a
// check of that table, which the interpreter's check before every operation trusts.
void script_safety_after(uint8_t* world, int function, int count_before) {
    {
        GuardTimer timer;
        static long said = 0;
        const int after = *reinterpret_cast<const int32_t*>(world + WORLD_SCRIPT_COUNT);
        if (!script_externs::stack_change_ok(function, count_before, after) && ++said <= 10)
            patch::log("script safety: function %d: the value stack went from %d to %d - its table count is %d taken, 0 or 1 given",
                       function, count_before, after, script_externs::pops(function));
    }
    orders_after_extern(function);
}

// At the game's end (locofix.cpp, after frame_limit_exit): the guards' cycles against the run's.
void script_safety_report() {
    LARGE_INTEGER now = {}, frequency = {};
    QueryPerformanceCounter(&now);
    QueryPerformanceFrequency(&frequency);
    const double seconds = static_cast<double>(now.QuadPart - g_guard_qpc0.QuadPart) / static_cast<double>(frequency.QuadPart);
    const double cycles = static_cast<double>(__rdtsc() - g_guard_tsc0);
    if (seconds < 1.0 || cycles <= 0) return;
    const double guard_ms = static_cast<double>(g_guard_cycles) / (cycles / seconds) * 1000.0;
    patch::log("script safety: the guards took %.1f ms of the %.1f s the game ran (%.3f %%)", guard_ms, seconds, guard_ms / (seconds * 10.0));
    script_bounds_report(cycles / seconds / 1000.0);
    orders_report();
}

int g_function = 0;   // the script function being called (for LocoFix.log's lines of world_script.cpp)
int script_safety_function() { return g_function; }

bool script_safety_extern(uint8_t* world, int function) {
    GuardTimer timer;
    g_function = function;
    say_counters();
    if (script_paths::menu_only(function)) {
        // the main menu's own buttons (LocoFix's): a map's script starts no game, no match, no import, deletes no map,
        // reads no join code
        const bool text_ok = function != EXTERN_START_EDITOR || script_paths::command_line_text(arg(world, 0));
        if (menu_level(world) && text_ok) return false;
        int args = 0;
        char result = 0;   // 'i' a number, 's' a text, 0 none - as lan.cpp, custom_maps.cpp and editor.cpp give them
        switch (function) {
        case 78: case 94: case 187: case 192: break;
        case 91: args = 1; break;
        case 92: case 190: case 219: args = 1; result = 's'; break;
        case 93: case 189: case 216: result = 'i'; break;
        case 149: case 186: args = 2; result = 'i'; break;
        case 151: args = 4; result = 'i'; break;
        case 191: args = 5; result = 'i'; break;
        case 200: args = 1; break;
        case 217: args = 1; result = 'i'; break;
        }
        drop(world, args);
        if (result == 'i') push_int(world, 0);
        if (result == 's') push_string(world, "");
        say_refused("function " + std::to_string(function) + " refused - " +
                    (text_ok ? "only the main menu's own (maps\\menu.map)" : "a map's name with a quote, a control character or a server's path"));
        return true;
    }
    switch (function) {
    case EXTERN_FWRITE:   // (file, value): the file under the value
    case EXTERN_FREAD:
    case EXTERN_FCLOSE:
    case EXTERN_FEOF: {
        const int back = function == EXTERN_FWRITE ? 1 : 0;
        const long long file = arg_int(world, back);
        if (file == 0 || g_files.count(static_cast<uintptr_t>(file))) {
            if (function == EXTERN_FCLOSE) g_files.erase(static_cast<uintptr_t>(file));
            return false;   // the engine's own case: 0 does nothing, a file of FOpen / FCreate is used
        }
        if (function == EXTERN_FREAD && demo_plays(world)) return false;   // a demo's FRead reads the demo, not the file
        drop(world, back + 1);
        if (function == EXTERN_FREAD) push_string(world, "");
        if (function == EXTERN_FEOF) push_int(world, 1);   // as for no file
        patch::log("script safety: %s(%lld) refused - not a file FOpen or FCreate gave", function == EXTERN_FWRITE ? "FWrite"
                   : function == EXTERN_FREAD ? "FRead" : function == EXTERN_FCLOSE ? "FClose" : "FEof", file);
        return true;
    }
    case EXTERN_ACTION:        // (unit, act, var1, var2, var3)
    case EXTERN_ADD_COMMAND:   // the same
    case EXTERN_MENU_ACTION: { // (nvid, ndir, action, var1, var2, var3)
        script_paths::ActCall call;
        call.door = function == EXTERN_ADD_COMMAND ? script_paths::ActCall::queued : script_paths::ActCall::now;
        call.act = arg_int(world, 3);
        for (int k = 0; k < 3; ++k) {
            call.var[k] = arg_int(world, 2 - k);
            call.object_ok[k] = call.var[k] == 0 || object_arg(world, 2 - k);
        }
        uint8_t* unit = nullptr;
        if (function == EXTERN_MENU_ACTION) {
            call.commands = -1;   // a menu object's commands are not known here; no script gives it ACT_CYCLE_STACK
        } else {
            // the unit's commands; with no object the engine's pop gives none and it does nothing, so the cycle's
            // rule has nothing to hold (the others are the act's own)
            unit = object_arg(world, 4);
            call.commands = unit ? *reinterpret_cast<const int32_t*>(unit + OBJ_COMMAND_COUNT) : 0x7fffffffLL;
        }
        const long long low = call.act & 0xff;
        if (low == 74 && orders_is_engine(unit)) {   // an engine's goalDot and patrol point: points of the rail map
            call.rail_ok[0] = orders_rail_point(static_cast<uint32_t>(call.var[1]));
            call.rail_ok[1] = orders_rail_point(static_cast<uint32_t>(call.var[2]));
        }
        call.text_ok = script_paths::text_act(low) && call.door == script_paths::ActCall::now && text_address(world, call.var[0]);
        if (low == script_paths::ACT_CHANGE_VID)   // a VID of the object's own kind (engine_acts.cpp); a menu object's is its nvid's
            call.vid_kind_ok = function == EXTERN_MENU_ACTION ? nvid_kind_same(arg_int(world, 5), call.var[0])
                                                              : object_vid_kind_same(unit, call.var[0]);
        if (low == script_paths::ACT_CHANGE_DIRECTION && unit) call.rail_free_ok = !rail_under_car(unit);
        std::string why = script_paths::act_problem(call);
        if (why.empty() && low == 123 && call.text_ok) {   // ACT_SET_FILE: the text object reads the file, its text comes back
            const std::string file = text_at(world, call.var[0]);
            if (!script_paths::game_file(file)) why = "its file \"" + file.substr(0, 120) + "\" is not one of the game's folder";
        }
        if (why.empty() && low == 74 && function == EXTERN_MENU_ACTION) why = "an order with its goal is no menu object's";
        if (why.empty()) {
            orders_given(unit, call.act, call.var[0]);   // act 74: its goal's reference, as act 70 raises it (script_orders.cpp)
            return false;
        }
        drop(world, function == EXTERN_MENU_ACTION ? 6 : 5);
        if (function == EXTERN_ACTION) push_int(world, 0);
        say_refused(std::string(function == EXTERN_ACTION ? "Action" : function == EXTERN_ADD_COMMAND ? "AddCommand" : "MenuAction") +
                    " with act " + std::to_string(call.act) + " refused - " + why);
        return true;
    }
    case EXTERN_CHARAT: {   // (str, index): the engine read str[index] with no bound
        const long long index = arg_int(world, 0);
        const std::string text = arg(world, 1);
        if (index >= 0 && index <= static_cast<long long>(text.size())) return false;   // the terminator gives 0, as before
        drop(world, 2);
        push_int(world, 0);
        ++g_bad_chars;
        return true;
    }
    case EXTERN_GET_COMMANDS:   // (unit): its text kept with what it names (script_orders.cpp)
        orders_before_extern(function);
        return false;
    case EXTERN_SET_COMMANDS: {   // (unit, com): every command as the engine reads it (script_paths::commands_problem); what
        // each names is judged after the engine has pushed it (script_orders.cpp): a command that names what is no longer
        // there is left out alone
        uint8_t* unit = object_arg(world, 1);
        const std::string why = script_paths::commands_problem(arg(world, 0), [](long long) { return true; }, [unit](int act, long long var1) {
            return act == script_paths::ACT_CHANGE_VID ? object_vid_kind_same(unit, var1) : !unit || !rail_under_car(unit);
        });
        if (why.empty()) {
            orders_before_extern(function);
            return false;
        }
        drop(world, 2);
        say_refused("SetCommands refused - " + why);
        return true;
    }
    case EXTERN_GET_EFFECT_STATE: {   // (eff): the engine reads effectStart[eff] of 16 with no bound
        const long long eff = arg_int(world, 0);
        if (eff >= 0 && eff < 16) return false;
        drop(world, 1);
        push_int(world, -1);   // as an effect that is not running
        say_refused("GetEffectState(" + std::to_string(eff) + ") refused - an effect is 0-15 (-1 given)");
        return true;
    }
    case EXTERN_PRINTF: {   // (format, value): the engine's vsprintf of the script's format into 4 KB
        const sv::Value* v = value_at(world, 0);
        const bool text = v && (v->flags & 1);
        const std::string format = arg(world, 1);
        const std::string why = script_paths::printf_problem(format, text);
        std::string out;
        if (why.empty()) {
            // made here, within PRINTF_MAX, by the same C runtime rules (one conversion of d i u x X c s)
            std::vector<char> buffer(script_paths::PRINTF_MAX + 1);
            const int n = text ? std::snprintf(buffer.data(), buffer.size(), format.c_str(), arg(world, 0).c_str())
                               : std::snprintf(buffer.data(), buffer.size(), format.c_str(), static_cast<int>(arg_int(world, 0)));
            if (n > 0) out.assign(buffer.data(), (std::min)(static_cast<size_t>(n), script_paths::PRINTF_MAX));
        }
        drop(world, 2);
        push_string(world, out);
        if (!why.empty()) say_refused("Printf(\"" + format.substr(0, 80) + "\") refused - " + why + " (an empty text given)");
        return true;
    }
    case EXTERN_ADD_UNIT_LIMIT: {   // (army, nvid, value): the engine indexes maxUnitArmy[4] with the last
        const long long slot = arg_int(world, 0);
        if (script_paths::unit_limit_slot(slot)) return false;
        drop(world, 3);
        say_refused("AddUnitLimit(..., " + std::to_string(slot) + ") refused - its last number is the army: 0-3, or 255 for all");
        return true;
    }
    case EXTERN_GETREG: {   // (path, name, default): reading, only the game's keys
        const std::string key = arg(world, 2);
        // TEST AT (568): while the level runs inside the editor at a level of its own, a player's level - the value d<n> of
        // the Players key, which GetDifficulty() (basefunctions.lgc) reads - is that level; nothing is read or written
        const int level = editor_test_level();
        if (!level) g_test_level_said = false;   // said again in the next run
        if (level && players_key(key) && player_level_value(arg(world, 1))) {
            const std::string name = arg(world, 1);
            drop(world, 3);
            push_string(world, std::to_string(level));
            if (!g_test_level_said)
                patch::log("editor: TEST AT - the player's level (GetReg \"%s\") answered %d for this run", name.c_str(), level);
            g_test_level_said = true;
            return true;
        }
        if (script_paths::reg_read_key(key)) {
            // the settings page's own values, read as the game reads them (reg_number.h): their number as a text, or
            // the script's default when there is none or the value is no number
            const std::string name = arg(world, 1);
            const std::string l = script_paths::lower(key);
            if ((l == "software\\gromada\\steam\\players" || l == "software\\gromada\\locoland\\players") &&
                reg_number_page_value(name.c_str())) {
                const RegNumber n = reg_number(HKEY_CURRENT_USER, "SOFTWARE\\Gromada\\Locoland\\Players", name.c_str());
                const std::string fallback = arg(world, 0);
                drop(world, 3);
                push_string(world, n.is_number() ? std::to_string(n.value) : fallback);
                return true;
            }
            return false;
        }
        const std::string fallback = arg(world, 0);
        drop(world, 3);
        push_string(world, fallback);
        patch::log("script safety: GetReg(\"%s\") refused - only a key under SOFTWARE\\Gromada\\ (its default given)", key.c_str());
        return true;
    }
    case EXTERN_EXEC: {
        const std::string command = arg(world, 0);
        drop(world, 1);
        if (script_paths::web_link(command)) offer_link(world, command);
        else patch::log("script safety: Exec(\"%s\") refused - a map's script does not start programs", command.c_str());
        return true;
    }
    case EXTERN_FOPEN: {
        const std::string path = arg(world, 0);
        if (!script_paths::game_file(path)) {
            drop(world, 1);
            push_int(world, 0);   // as a file that cannot be opened
            patch::log("script safety: FOpen(\"%s\") refused - only a file inside the game's folder (no device)", path.c_str());
            return true;
        }
        if (demo_plays(world)) return false;   // the engine opens nothing then
        // always read-only ("rt", the engine's "r+t" also asked to write): every script of the game and every map at
        // hand only reads with FOpen; FRead as before, FWrite writes nothing - also through a second name of a file
        // (a hard link the file system does not count, script_disk.h)
        drop(world, 1);
        void* file = reinterpret_cast<CrtFopen_t>(CRT_FOPEN)(path.c_str(), "rt");
        if (!file) reinterpret_cast<MapError_t>(WORLD_MAP_ERROR)(7, path.c_str(), 0);
        push_int(world, static_cast<int>(reinterpret_cast<intptr_t>(file)));
        if (file) g_files.insert(reinterpret_cast<uintptr_t>(file));
        if (file && g_read_only.insert(script_paths::lower(path)).second)
            patch::log("script safety: FOpen(\"%s\") opened for reading only", path.c_str());
        return true;
    }
    case EXTERN_FCREATE: {
        const std::string path = arg(world, 0);
        std::string why = "only a path inside the game's folder";
        if (script_paths::inside(path) && demo_plays(world)) return false;   // the engine opens nothing then
        script_disk::Hold hold;
        if (script_paths::inside(path) && may_write(world, path, hold, why)) {
            // the engine's own fopen ("w+t", its FILE* is what FWrite and FClose take), of the absolute path checked,
            // while the folder and the new file are held: it opens that file and no other
            drop(world, 1);
            void* file = reinterpret_cast<CrtFopen_t>(CRT_FOPEN)(hold.path.c_str(), "w+t");
            push_int(world, static_cast<int>(reinterpret_cast<intptr_t>(file)));
            if (file) g_files.insert(reinterpret_cast<uintptr_t>(file));
            patch::log("script safety: FCreate(\"%s\") allowed%s", path.c_str(), file ? "" : " - but the file could not be opened");
            return true;
        }
        drop(world, 1);
        push_int(world, 0);   // as a file that cannot be made
        patch::log("script safety: FCreate(\"%s\") refused - %s", path.c_str(), why.c_str());
        return true;
    }
    case EXTERN_SAVE:
    case EXTERN_SAVE_DEMO: {
        const std::string path = arg(world, 0);
        drop(world, 1);
        patch::log("script safety: %s(\"%s\") refused - a map's script saves no map or demo", name_of(function), path.c_str());
        return true;
    }
    case EXTERN_SETREG:
    case EXTERN_DELREG: {
        const int args = function == EXTERN_SETREG ? 3 : 2;   // (path, name, value) / (path, name), the path deepest
        const std::string key = arg(world, args - 1);
        const std::string value_name = arg(world, args - 2);
        const bool data_ok = function == EXTERN_DELREG || script_paths::reg_data(arg(world, 0));
        if (script_paths::reg_key(key) && script_paths::reg_value(value_name) && data_ok) return false;
        drop(world, args);
        patch::log("script safety: %s(\"%s\", \"%s\") refused - %s", name_of(function), key.c_str(), value_name.c_str(),
                   !script_paths::reg_key(key) ? "only the game's key SOFTWARE\\Gromada\\steam\\Players"
                   : !script_paths::reg_value(value_name) ? "not one of the values the game keeps there"
                                                          : "a value of over 256 characters or with control characters");
        return true;
    }
    case EXTERN_LOAD:
    case EXTERN_MENU_LOAD: {   // the menu, the missions, custom maps and campaigns all load "maps\..." (their scripts too)
        const std::string path = arg(world, 0);
        if (script_paths::game_file(path)) return false;
        drop(world, 1);
        patch::log("script safety: %s(\"%s\") refused - only a file inside the game's folder (no device)", name_of(function), path.c_str());
        return true;
    }
    case EXTERN_PLAY_MUSIC_FILE: {   // (file, loop): the file under the loop
        const std::string path = arg(world, 1);
        if (script_paths::inside(path) && !script_paths::network(path)) {
            if (g_media_said.insert(script_paths::lower(path)).second) patch::log("script safety: PlayMusicFile(\"%s\") let through", path.c_str());
            place_arg(world, 1);
            return false;
        }
        drop(world, 2);
        patch::log("script safety: PlayMusicFile(\"%s\") refused - only a file inside the game's folder", path.c_str());
        return true;
    }
    case EXTERN_PLAY_MOVIE: {
        const std::string path = arg(world, 0);
        if (script_paths::movie_file(path)) {
            if (g_media_said.insert(script_paths::lower(path)).second) patch::log("script safety: PlayMovie(\"%s\") let through", path.c_str());
            place_arg(world, 0);
            return false;
        }
        drop(world, 1);
        patch::log("script safety: PlayMovie(\"%s\") refused - only a movie file (.avi .wmv .mpg .mpeg) inside the game's folder",
                   path.c_str());
        return true;
    }
    default: return false;
    }
}
