// Editor mode (--editor on the command line, with or without --test-map <map>): the mode the
// engine kept for the authors' own map editor (MapEdit.exe, which was not shipped).
//
// The mode is World.flags bit 0x1, which World_Construct copies from bit 0 of g_settings+0x220
// (0x47b410) - 0 in the exe, and nothing sets it. Set before WinMain, it gives:
//  - the window menu "AppMenu" (World_Construct registers the window class with it): File with
//    Load, Save, About and Exit, and an Options item with no popup (id 0xFFFF) - LocoFix leaves
//    it out of the class (RegisterClassA_editor below); the Menu panel of the bar has its commands,
//  - decals (spriteClass 8) loaded as ordinary sprites (Vid_Read), so they stay objects that
//    can be saved and moved instead of being baked into the ground and removed,
//  - objects with VID flag 8 (buildings) keep the authored ground height (Object_Construct
//    skips World_SetGroundZ), so a saved GRID is the one of the map file,
//  - no ANI_BIRTH handlers while a level loads (Level_Load) and no BIRTH scripts of new objects
//    (World_CreateObject),
//  - terrain objects on the minimap (Minimap_Draw),
//  - in full screen, presenting with Blt like a window (Graphics flag 0x400, the same settings
//    bit), so the menu bar is not flipped away.
// The game itself would run as usual - the mission script (its main creates reinforcements,
// changes the weather), the AI, trains driving, red semaphores taking their first command - and
// a save would write that running state. So a map in the current format (with GRPH - what
// Level_Save writes) is held once it is loaded: paused as script Pause(1) does (World_Pause: no
// object updates) and with script events off (World flags 0x20000: not even main runs). The
// camera still scrolls: the screen edge, the arrows (the scroll type the script would set is set
// here) and LocoFix's middle-button panning. The old-format scenes - logo.map with the intro,
// menu.map with the main menu and the strategic map - run as usual, so "--editor" alone starts
// at the main menu and a mission picked there opens held. Options > Run the level (the menu's
// Options item, which had no popup and no handler) lets the level run and holds it again
// (World_Resume puts the object timers back).
//
// The menu commands had no handlers left in the exe (GameWindow_WndProc handles only Exit,
// 40004, and the screenshot key, 40023; comdlg32 is not imported), so they are handled here, in
// a window procedure in front of the game's:
//  - Load (40001, Alt+F3): a Windows open dialog in the folder of the current map, then the
//    map is loaded the way script Load() does it (World.nextLevelFile and flags 0x40; Game_Step
//    loads it after the message),
//  - Save (40002, Alt+F2): a save dialog, then Level_Save with the name as a String of the
//    game's heap (level_save.cpp makes saving safe), then the map's mission (editor_mission.cpp:
//    the script's editor blocks - a new map gets a script -, the texts, the custom maps page),
//  - About (40003, Alt+F10): a small box,
//  - ours: File > New... (editor_newmap.cpp: a map on a campaign terrain or a generated ground),
//    File > Map size... (the same file: the saved map grown or cropped, then loaded again),
//    File > Export map... and Import map... (editor_exchange.cpp packs a map of the custom maps
//    page into a .zip and unpacks one into maps\<name>\ - below, "Export and Import"),
//    File > Mission settings... (editor_mission.cpp's dialog), File > Play the map and Back
//    to the menu (restart.cpp starts the game again in normal mode, on the current map - and back
//    in the editor when it is left for the menu - or at the main menu), the Edit menu (editor_edit.cpp: undo, redo,
//    delete, turn, army, semaphore) and Options > Run the level; edits not saved are offered to
//    be saved before the level goes (Load, Play, Back, Exit, closing the window).
// While the level is held, the mouse and the keys go to editor_edit.cpp first (object editing).
// The accelerators (AppAccel, always loaded) are Alt+F3, Alt+F2 and Alt+F10, while the menu
// says F3, F2 and F1 (those keys belong to the depot build list), so the labels are corrected.
// Dialogs and the menu run with the game in GDI mode (Graphics_EnterGdiMode: drawing stops,
// FlipToGDISurface in full screen), the Windows cursor shown (the game hides it for its own),
// and the game's current directory kept. Outside editor mode the accelerators do nothing, as
// before.
//
// The switch is removed from the process command line: World_Construct takes a command line
// without ".cfg" in it as the map to start with, and WinMain's lpCmdLine points into that
// buffer, so "--editor" alone would be opened as a map.
//
// Test mode (LOCOFIX_TEST=1) also takes WM_COPYDATA with dwData 40001 or 40002 and a file name:
// Load or Save without a dialog, so tools/test_game.ps1 can save and load maps.
#include "patch.h"
#include "custom_maps.h"
#include "dialog_template.h"
#include "editor_exchange.h"
#include "editor_ground.h"
#include "editor_ground_io.h"
#include "editor_mission.h"
#include "editor_rows.h"
#include "editor_text.h"
#include "mods.h"
#include "script_check.h"
#include "editor_vid_colour.h"
#include "water_layers.h"
#include <shobjidl.h>
#include <windowsx.h>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>

bool level_save_succeeded();   // level_save.cpp
#if LOCOFIX_SAVE_TEST
void vid_check_all();   // editor_newmap.cpp, the test build
#endif
void editor_feed_sound(bool on);   // below: the sound while a modal loop runs
bool restart_game(bool editor, const std::string& map, bool back_to_editor, const std::string& briefing = "");   // restart.cpp
// editor_edit.cpp: editing the objects of the held level
bool edit_message(HWND window, UINT m, WPARAM w, LPARAM l);
bool scaling_hit_in_client();   // screen_scaling.cpp: the last hit test's own point in the client area (638)
void edit_command(int id);
void edit_reset();
bool edit_dirty();
void edit_remember_selection();   // editor_edit.cpp: Run the level's way back
void edit_restore_selection();
void edit_keep_history(bool take = false);   // take: Save under a new name's move (taken over, not copied)
void edit_drop_kept();   // what edit_keep_history kept, forgotten (it ran out of memory)
void edit_restore_history();
void edit_saved();
unsigned edit_history_steps();   // the steps of undo and redo
void edit_drop_history();        // all of them gone (a save out of memory, asked)
void edit_before_save();   // the cars standing backwards keep it over the save
void edit_reverse_rails_for_save() noexcept;   // the rails in the file in the list's order (F77)
void edit_end_strokes(const char* why);   // editor_edit.cpp: a stroke of the brushes under way ends
void edit_keys_forget();                  // ... Ctrl, Shift, Alt as the keyboard has them
void edit_message_saved(const std::string& map);
void panel_saved(const std::string& file);   // editor_panel.cpp: the SAVED notice
void panel_saved_lines(const std::string& mods, const std::string& warning);   // and the mods the map uses under it
void edit_message_line(const std::string& text);
std::string match_map_save_note(const std::string& map);   // lan.cpp: a match map after its save - in HOST GAME's list, or why not
// A match map just saved: its script compiled as a network match compiles it (PVP: its match branch, compiled only
// there), only compiled - "" when it compiles, else the compiler's first error for the SAVED notice (and the log).
std::string match_script_note(const std::string& map) {
    if (map.size() < 4) return "";
    const std::string lgc = map.substr(0, map.size() - 4) + ".lgc";
    const ScriptCheck check = script_check_match(lgc);
    if (check.ok || check.missing) {
        patch::log("editor: %s - the script compiles as a network match compiles it%s", map.c_str(), check.missing ? " (no script)" : "");
        return "";
    }
    patch::log("editor: %s - the script does not compile in a network match: %s | %s", map.c_str(), check.line.c_str(),
               check.near_text.c_str());
    return ui_printf(ui_format("MatchMapNoCompile", "MATCH MAP: its script does not compile in a match (the match would "
                                                    "not start): %s"),
                     check.line.c_str());
}
const char* edit_wheel_words(const char* text);   // editor_edit.cpp: "Ctrl+wheel" as the Menu panel's WHEEL line has it
void edit_message_size(const char* key, const char* english, int w, int h);
void install_editor_edit();
void edit_level_held();
void edit_army_colours();
void edit_repair_depth();   // editor_edit.cpp: an older version's depth over the ground, repaired
void edit_depth_off_said();   // editor_edit.cpp: the picture off its ground by Check the track's count, said
void edit_lakes_read();     // editor_edit.cpp: the ground under the lakes, kept next to the map, put back
void edit_lakes_write(const std::string& map);   // ... and written after a save
void edit_band_read();   // editor_edit.cpp: the rows of ground past the GRID's last, kept next to the map (<map>.band), read
void edit_band_write(const std::string& map);   // ... and written after a save
void tidy_map_edges();      // editor_edit.cpp: liquids' marks and splash regions past the map's frame, tidied
void edit_repair_crates();  // editor_edit.cpp: money crates of another army or without their pick-up, put right
void edit_touch();
void edit_flood_sheet(bool changed);   // editor_edit.cpp: the rising water's sheet over the map at its start level; `changed`: its settings were
void edit_assign_orders();   // editor_edit.cpp
void edit_commit_mission(const ArrivalsState& arrivals_before, const FactoryState& factories_before);
void panel_open_mission();   // editor_panel.cpp: the Mission settings window (editor_mission_panel.cpp)
bool edit_open_factory_at(float x, float y);   // editor_edit.cpp: the panel of the factory at a map point
int edit_interface_scale();                     // editor_edit.cpp: the editor's interface size now
bool edit_option_middle(const std::string& what, float& x, float& y);   // editor_edit.cpp: a button of the tool's rows (test mode)
bool edit_test_damage(const std::string& kind);   // editor_edit.cpp: damage put into the picture's depth (test mode)
bool zoom_view_split();                         // zoom_view.cpp: a zoom's view in effect (the interface in the window)
bool zoom_editor_kept(double& z, float& x, float& y);   // zoom.cpp: the editor's zoom over Run the level
void zoom_editor_restore(double z, float x, float y);
void logical_to_window(POINT& p);                // screen_scaling.cpp
const PanelRows& factory_rows();                // editor_factory.cpp: what the panel's last frame drew (test mode)
const PanelRows& arrivals_rows();               // editor_arrivals.cpp: the same of the Arrivals panel
const PanelRows& mission_panel_rows();          // editor_mission_panel.cpp: the same of the Mission settings window
std::string mission_panel_layout();             // editor_mission_panel.cpp: its columns and page, for the test log
bool edit_test_pick(int nvid, int army, int look);   // editor_edit.cpp: test mode - the palette object to place
void new_map_dialog(HWND owner);                // editor_newmap.cpp
bool new_map_for_test(const std::string& text);  // editor_newmap.cpp
std::string make_start_map();                    // editor_newmap.cpp: maps\_new\, empty grass
std::string map_ground_image(const std::string& map);                          // editor_newmap.cpp
bool set_map_ground_image(const std::string& map, const std::string& image);  // editor_newmap.cpp
bool map_size_dialog(HWND owner, int& w, int& h);   // editor_newmap.cpp
bool resize_map(const std::string& map, int w, int h, std::string& error);   // editor_newmap.cpp
void edit_map_size(int& w, int& h);              // editor_edit.cpp
int edit_outside(int w, int h, bool remove);     // editor_edit.cpp
void edit_log_rail_points(float x, float y);
void edit_log_counts(const char* what);
void edit_log_heights(float x, float y, float r);   // editor_edit.cpp: test mode - the ground's and the rails' heights
void edit_log_building_posts(const char* tag);   // editor_edit.cpp: test mode - every building's posts
void test_cursor_to_middle(HWND window);   // test.cpp
std::string editor_new_map_title();   // below: the new map's title until it is saved

bool campaign_map_path(const std::string& map);   // campaigns.cpp: a file of a players' campaign (maps\custom_story\...)

namespace {

constexpr uintptr_t G_SETTINGS_FLAGS = 0x47b410;   // g_settings + 0x220
constexpr uintptr_t READ_SETTINGS_FLAGS = 0x419a0a;   // World_Construct: mov edx,[ecx+0x220]
constexpr uintptr_t MENU_NAME = 0x41a658;   // World_Construct: and eax,"AppMenu" (lpszMenuName)
constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr uintptr_t G_GRAPHICS = 0x4a9a14;
constexpr uintptr_t WORLD_PAUSE = 0x41fc20;
constexpr uintptr_t WORLD_RESUME = 0x41fc40;
constexpr uintptr_t ENTER_GDI_MODE = 0x411d40;
constexpr uintptr_t LEAVE_GDI_MODE = 0x411db0;
constexpr uintptr_t STRING_ASSIGN_CSTR = 0x426540;
constexpr uintptr_t CRT_NEW = 0x456b11;
constexpr uintptr_t CRT_DELETE = 0x456a00;
constexpr uintptr_t EMPTY_STRING = 0x4a9d6c;   // the shared empty String, never freed
constexpr uintptr_t IAT_RegisterClassA = 0x4751b8;
constexpr size_t WORLD_FLAGS = 0x004;
constexpr size_t WORLD_LEVEL_FILE = 0x014;
constexpr size_t WORLD_NEXT_LEVEL_FILE = 0x018;
constexpr size_t WORLD_SCROLL_TYPE = 0x030;
constexpr size_t WORLD_HWND = 0x214;
constexpr size_t WORLD_MOUSE_BUTTONS = 0x230;   // Mouse.buttons (Mouse_HandleMessage 0x417a10)
constexpr uint32_t BUTTONS_HELD = 0x20 | 0x40;  // the left / right button down: set by its press, cleared by its release
constexpr uint32_t SCROLL_FROM_BORDER = 0x1, SCROLL_WITH_ARROWS = 0x20;
constexpr size_t WORLD_VTABLE_SAVE_LEVEL = 0x1c;   // Level_Save
constexpr uint32_t PAUSED = 0x10, LEVEL_CHANGE = 0x40, SCRIPTS_OFF = 0x20000;
constexpr int ID_LOAD = 40001, ID_SAVE = 40002, ID_ABOUT = 40003, ID_EXIT = 40004;
constexpr int ID_RUN = 40010;         // ours: Options > Run the level
constexpr int ID_BACK = 40011;        // ours: File > Back to the menu
constexpr int ID_PLAY = 40012;        // ours: File > Play the map
constexpr int ID_MISSION = 40013;     // ours: File > Mission settings...
constexpr int ID_NEW = 40014;         // ours: File > New...
constexpr int ID_RESIZE = 40015;      // ours: File > Map size...
constexpr int ID_EXPORT = 40016;      // ours: File > Export map...
constexpr int ID_IMPORT = 40017;      // ours: File > Import map...
constexpr int ID_FILES = 40018;       // ours: Rename or delete the map (the Menu panel)
constexpr int ID_GROUND_PICTURES = 40019;   // ours: GROUND PICTURES - import or export the ground (the Menu panel; editor_ground_io.cpp)
constexpr int ID_UNDO = 40030, ID_REDO = 40031, ID_DELETE = 40032, ID_ROTATE_RIGHT = 40033,
              ID_ROTATE_LEFT = 40034, ID_ARMY = 40035, ID_SEMAPHORE = 40036;   // ours: the Edit menu
constexpr int ID_CHECK_TRACK = 40037;   // ours: Check the track (the Menu panel)
constexpr int ID_MIRROR = 40038, ID_MIRROR_DOWN = 40039;   // ours: the selection mirrored left-right (the Menu panel), top-bottom
constexpr int ID_MAP_PICTURE = 40081;   // ours: a picture of the whole map (the Menu panel; map_picture.cpp) - not 4006x, test.cpp's
constexpr int OPTIONS_POSITION = 1;   // the "Options" item (id 0xFFFF) on the menu bar
constexpr int TEST_VIEW = 40040;      // test mode: WM_COPYDATA "x y" puts the view there
constexpr int TEST_RAIL_POINTS = 40041;   // test mode: WM_COPYDATA "x y" logs the rail points there
constexpr int TEST_MISSION = 40042;   // test mode: WM_COPYDATA <file> - the mission settings of a file
constexpr int TEST_NEW_MAP = 40043;   // test mode: WM_COPYDATA "<name> <ground>" - File > New without the dialog
constexpr int TEST_RESIZE = 40044;    // test mode: WM_COPYDATA "<width> <height>" - File > Map size without the dialogs
constexpr int TEST_EXPORT = 40045;    // test mode: WM_COPYDATA <zip> - File > Export map without the dialogs
constexpr int TEST_IMPORT = 40046;    // test mode: WM_COPYDATA "<zip>|overwrite|rename|ask" - File > Import map
constexpr int TEST_RENAME = 40048;    // test mode: WM_COPYDATA <name> - the map renamed (Rename or delete)
constexpr int TEST_DELETE = 40049;    // test mode: WM_COPYDATA - the map deleted (Rename or delete)
constexpr int TEST_FACTORY = 40047;   // test mode: WM_COPYDATA "x y" - the panel of the factory there
constexpr int TEST_PICK = 40050;      // test mode: WM_COPYDATA "nvid army" - that object of the palette to place
constexpr int TEST_PANEL_ROW = 40051;   // test mode: WM_COPYDATA "n" or "=[k|]text" - the middle of the factory panel's n-th
                                        // text or choice, or of the k-th (1st) whose text begins so
constexpr int TEST_PANEL_ROWS = 40052;  // test mode: WM_COPYDATA - the factory panel's texts and choices into the log
constexpr int TEST_POSTS = 40053;     // test mode: WM_COPYDATA "<tag>" - the factories', repair points' posts into the log
constexpr int TEST_HEIGHTS = 40054;   // test mode: WM_COPYDATA "x y r" - the ground's and the rails' heights there into the log
constexpr int TEST_DAMAGE = 40056;    // test mode: WM_COPYDATA "<kind> <numbers>" - damage put into the picture's depth (REPAIR MAP's tests)
constexpr int TEST_WATER = 40055;     // test mode: WM_COPYDATA "<tag>" - the waters' model into the log (water_layers.h)
constexpr int TEST_IMPORT_GROUND = 40057;   // test mode: WM_COPYDATA "[new:<name>|]<colour>|<height>|<view>[|<zero>|<step>]" - import ground
constexpr int TEST_EXPORT_GROUND = 40058;   // test mode: WM_COPYDATA "<colour file>|<view>" - export ground (editor_ground_io.h)
constexpr int TEST_COUNTS = 40091;    // test mode: WM_COPYDATA "<tag>|n,n,..." - the objects of those VIDs into the log
#if LOCOFIX_SAVE_TEST
constexpr int TEST_VID_CHECK = 40090;   // the test build: c40090 reads and writes every ground image both ways (editor_newmap.cpp)
#endif
constexpr UINT WM_SAVE_AFTER_RUN = WM_APP + 0x52;   // Run the level's copy held again: save it (wParam 1: then end the game)
constexpr UINT WM_MAP_PICTURE_BOX = WM_APP + 0x53;   // SAVE A MAP PICTURE ended: its box (editor_map_picture_box)
constexpr UINT_PTR MAP_PICTURE_BOX_TIMER = 0x4D50;   // the box waits while another dialog is open
constexpr uintptr_t SET_POSITION = 0x41c680;   // SetPosition: the centre of the view, clamped
constexpr uintptr_t G_SOUND = 0x5d3a54;        // g_sound: the sound object
constexpr uintptr_t STOP_MUSIC = 0x444e50;     // StopMusic(g_sound)
constexpr uintptr_t SOUND_MUSIC_FILE = 0x3d8;  // g_sound: the music file (a char* of the game's heap, or the empty String)
constexpr uintptr_t SOUND_MUSIC_STREAM = 0x3d4;  // g_sound: the music stream object (its vtable slot 1: still playing)
constexpr uintptr_t SOUND_PROCESS = 0x444950;    // SoundBuffer_Process(g_sound): the per-frame sound update of GameWorld_Run

using GdiMode_t = void(__fastcall*)(void* graphics, void* edx);
using SetPosition_t = void(__fastcall*)(void* world, void* edx, float x, float y, int mode);
using PauseResume_t = void(__fastcall*)(uint8_t* world, void* edx);
using StopMusic_t = bool(__fastcall*)(void* sound, void* edx);
using AssignCStr_t = char**(__fastcall*)(char** string, void* edx, const char* text);
using SaveLevel_t = void(__fastcall*)(uint8_t* world, void* edx, char* name);
using New_t = char*(__cdecl*)(size_t size);
using Delete_t = void(__cdecl*)(const void* memory);
using RegisterClassA_t = ATOM(WINAPI*)(const WNDCLASSA*);

bool g_enabled = false;
bool g_test = false;
bool g_test_ask = false;   // LOCOFIX_TEST_ASK=1: the questions are asked in test mode too (their screenshots)
bool g_running = false;   // Options > Run the level
bool g_held = false;      // the current level is held
bool g_ctrl = false;      // Ctrl is down (its key messages; a test posts them, not in the keyboard's state)

// Ctrl, Shift and Alt as the keyboard has them, here and in the editor's tools (editor_edit.cpp, above its
// g_ctrl): a key let go while the level was not held (Ctrl of the Ctrl+R that started Run the level) stayed
// down for the tools - the plain wheel was Ctrl+wheel, the tools', and did not zoom after the run; a key let
// go in a dialog does not reach this window either. Forgotten when the level is held and a dialog closes.
void keys_forget() {
    g_ctrl = false;
    edit_keys_forget();
}
WNDPROC g_game_wndproc = nullptr;
RegisterClassA_t g_register_class = nullptr;
std::string g_current;   // the map last loaded or saved here (the dialogs start with it)

uint8_t* world() { return *reinterpret_cast<uint8_t**>(G_WORLD); }
void* graphics() { return *reinterpret_cast<void**>(G_GRAPHICS); }

const char* level_file() {
    uint8_t* w = world();
    return w ? *reinterpret_cast<const char**>(w + WORLD_LEVEL_FILE) : "";
}

std::string full_path(const std::string& path) {
    char full[MAX_PATH];
    const DWORD n = GetFullPathNameA(path.c_str(), MAX_PATH, full, nullptr);
    return n && n < MAX_PATH ? full : path;
}

bool same_file(const std::string& a, const std::string& b) {
    return lstrcmpiA(full_path(a).c_str(), full_path(b).c_str()) == 0;
}

// A path inside the game's current directory as the game writes its own ("maps\..."): a player's map by its name's
// path, maps\<name>\..., also when it lies in maps\custom_maps\ (maps_place).
std::string game_path(const std::string& path) {
    char dir[MAX_PATH];
    const DWORD n = GetCurrentDirectoryA(MAX_PATH, dir);
    std::string full = full_path(path);
    if (n && n < MAX_PATH && full.size() > n + 1 && full[n] == '\\' && lstrcmpiA(full.substr(0, n).c_str(), dir) == 0)
        return maps_place_name(full.substr(n + 1));
    return full;
}

std::string script_of(const std::string& map) {
    const size_t dot = map.find_last_of('.');
    return (dot == std::string::npos ? map : map.substr(0, dot)) + ".lgc";
}

uint32_t& world_flags(uint8_t* w) { return *reinterpret_cast<uint32_t*>(w + WORLD_FLAGS); }

// ---- holding the level ----

// A map in the current format - the one Level_Save writes, with a GRPH chunk - as opposed to
// the old-format scenes (logo.map, menu.map: the intro, the main menu and the strategic map).
bool current_format(const char* map) {
    HANDLE file = CreateFileA(map, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    bool found = false;
    uint32_t chunk[2];   // id, size
    DWORD read = 0;
    LONG position = 12;   // after "RES ", the size and "MAP "
    while (SetFilePointer(file, position, nullptr, FILE_BEGIN) != INVALID_SET_FILE_POINTER &&
           ReadFile(file, chunk, sizeof chunk, &read, nullptr) && read == sizeof chunk) {
        if (std::memcmp(&chunk[0], "GRPH", 4) == 0) found = true;
        if (found || std::memcmp(&chunk[0], "HEAD", 4) == 0) break;   // GRPH comes before HEAD
        position += 8 + ((chunk[1] + 1) & ~1u);
    }
    CloseHandle(file);
    return found;
}

}  // namespace

// zoom_view.cpp: a level of the game (a mission, a custom map) as opposed to the menus' scenes.
bool level_current_format(const char* map) { return map && current_format(map); }

namespace {

void hold_level(uint8_t* w, bool hold) {
    g_held = hold;
    if (hold) {
        keys_forget();   // let go while the level loaded or ran (Ctrl of Ctrl+R)
        reinterpret_cast<PauseResume_t>(WORLD_PAUSE)(w, nullptr);
        world_flags(w) |= SCRIPTS_OFF;
        // the scripts would set it (SetScrollType); a level starts with the screen edge only
        *reinterpret_cast<uint32_t*>(w + WORLD_SCROLL_TYPE) |= SCROLL_FROM_BORDER | SCROLL_WITH_ARROWS;
        // Hide the game's state bar (icons/units UI) when returning to editor mode
        // Use Player_ReleaseLevel instead of Player_HideStateBar - it also clears bar slots/messages
        if (void* player = *reinterpret_cast<void**>(w + 0x220))  // World.players[0] (human player)
            reinterpret_cast<void(__fastcall*)(void*, void*)>(0x42e3b0)(player, nullptr);  // Player_ReleaseLevel
        edit_level_held();
    } else {
        world_flags(w) &= ~SCRIPTS_OFF;
        reinterpret_cast<PauseResume_t>(WORLD_RESUME)(w, nullptr);
    }
}

// The game's music (the running level's script played it): StopMusic(g_sound), as script function 134.
// StopMusic leaves the music's file name (g_sound +0x3d8, PlayMusicFile's), and the sound's update
// (every frame) now and then finds the stream stopped and starts that file again: the victory's
// music of a won run came back a few seconds after the level was held. The name goes with it - the
// update then stops the music for good (its own StopMusic for an empty name).
const char* music_file_name() {   // the music file the sound plays ("" none)
    auto* sound = *reinterpret_cast<uint8_t**>(G_SOUND);
    const char* file = sound ? *reinterpret_cast<const char**>(sound + SOUND_MUSIC_FILE) : nullptr;
    return file ? file : "";
}

void stop_music() {
    auto* sound = *reinterpret_cast<uint8_t**>(G_SOUND);
    if (!sound) return;
    reinterpret_cast<StopMusic_t>(STOP_MUSIC)(sound, nullptr);
    char*& file = *reinterpret_cast<char**>(sound + SOUND_MUSIC_FILE);
    if (file && reinterpret_cast<uintptr_t>(file) != EMPTY_STRING) {
        reinterpret_cast<Delete_t>(CRT_DELETE)(file);
        file = reinterpret_cast<char*>(EMPTY_STRING);
    }
}

// Run the level: the level runs from its saved file - the mission's script with what the panels set
// (arrivals, orders, the factories' options) is compiled when the level loads, so the map is written
// first and loaded again, running. Back (Ctrl+R, BACK TO THE EDITOR in the Esc menu, or the level
// ending: won, lost, ABORT GAME) loads it again, held - the state of the run does not stay. A map
// that is not written in place - a campaign map, SANDBOX or the template, and the start's new map,
// which has no name yet - runs from a copy in a hidden scratch folder of this game's own, maps\_run\
// (_run2, _run3 ... while another game running from the same folder has that one; marked as the new
// map's, so it is never on the custom maps page and goes with the map); back, the copy is held again
// with the editor on the original map: its name, its edits not saved, the history.
std::string g_run_folder;   // maps\_run<n> of this game (empty until a run picks it)
std::string g_run_map;   // the map that runs (game path)
std::string g_run_origin;   // the map the copy in g_run_folder stands for (empty: the map runs from its own file)
bool g_run_dirty = false;   // the copy holds edits not saved
bool g_run_back = false;   // the next load is the way back: the view and the chosen object as they were
bool g_save_on_back = false, g_close_on_back = false;   // the edits of the copy to be saved once it is held again
// the Esc menu's ABORT GAME - YES, BACK TO THE MAIN MENU while the level runs: the level is held again (its
// edits, the history) and then File > Back to the menu goes on, which asks to save them (restart.cpp, 230)
bool g_menu_after_run = false;
float g_run_view_x = 0, g_run_view_y = 0;   // the view's top-left before the run
double g_run_zoom = 0;                       // the editor's zoom before the run (0: its own), the view's middle
float g_run_zoom_x = 0, g_run_zoom_y = 0;
// Save under a new name (issue 509): the map file the move loads - when it is held, the view, the zoom, the history,
// the selection and the tool come back as from Run the level (the view and zoom kept in g_run_view_*, g_run_zoom*)
std::string g_move_back;
unsigned g_input_dropped = 0;   // keys and clicks between a load asked and the level changed (not taken)
ULONGLONG g_move_asked = 0;     // when the move's load was asked (GetTickCount64), for the log

void load_map(const std::string& path);

bool music_stream_playing();

void stop_running() {
    g_running = false;
    // what the run played last (a level's music list, editor_mission.cpp: none - nothing plays)
    patch::log("editor: the run ends - its music %s, %s", *music_file_name() ? music_file_name() : "none",
               music_stream_playing() ? "playing" : "not playing");
    stop_music();
    patch::log("editor: the level is held again - %s loaded", g_run_map.c_str());
    load_map(g_run_map);
}

// ---- the sound while a dialog is open ----
//
// The game loop (GameWorld_Run) ends every frame with SoundBuffer_Process(g_sound), which feeds the
// music stream, starts it again when it ends and runs the fades. A modal loop - a dialog, a message
// box, the window's menu - runs instead of the game loop, so the DirectSound buffer played on with
// nothing new in it and looped its last fragment: with the music player on, Mission settings opened
// to a stutter. A timer of the thread (SetTimer without a window: DispatchMessage, which every modal
// loop calls, hands its WM_TIMER to the procedure) calls that same update every 30 ms while one is
// open - the game's own update, as its loop would. Nested (a message box over a dialog): one timer.
using SoundProcess_t = void(__fastcall*)(void* sound, void* edx);
using StreamSlot_t = int(__fastcall*)(void* stream, void* edx);
constexpr UINT SOUND_FEED_MS = 30;
UINT_PTR g_sound_timer = 0;
int g_sound_feed_depth = 0;
unsigned g_sound_fed = 0;

bool music_stream_playing() {   // what SoundBuffer_Process asks the stream: still playing
    auto* sound = *reinterpret_cast<uint8_t**>(G_SOUND);
    if (!sound) return false;
    auto* stream = *reinterpret_cast<uint8_t**>(sound + SOUND_MUSIC_STREAM);
    if (!stream) return false;
    return reinterpret_cast<StreamSlot_t>((*reinterpret_cast<uintptr_t**>(stream))[1])(stream, nullptr) != 0;
}

void CALLBACK sound_feed_proc(HWND, UINT, UINT_PTR, DWORD) {
    if (void* sound = *reinterpret_cast<void**>(G_SOUND)) {
        reinterpret_cast<SoundProcess_t>(SOUND_PROCESS)(sound, nullptr);
        ++g_sound_fed;
    }
}

}  // namespace

// A modal loop begins (true) or ends (false): the sound is fed meanwhile (editor_text.cpp's message
// boxes and level_save.cpp's call it too).
void editor_feed_sound(bool on) {
    if (on) {
        if (g_sound_feed_depth++ == 0) {
            g_sound_fed = 0;
            g_sound_timer = SetTimer(nullptr, 0, SOUND_FEED_MS, sound_feed_proc);
        }
    } else if (g_sound_feed_depth > 0 && --g_sound_feed_depth == 0) {
        if (g_sound_timer) KillTimer(nullptr, g_sound_timer);
        g_sound_timer = 0;
        patch::log("editor: the sound was fed %u times while a dialog, a message box or the menu was open (music %s, %s)",
                   g_sound_fed, *music_file_name() ? music_file_name() : "none", music_stream_playing() ? "playing" : "not playing");
    }
}

namespace {

// ---- the Windows cursor ----
//
// The game hides it (ShowCursor(FALSE) in World_Construct) and draws its own in the scene, so
// it is shown while a dialog or the menu is open and while the mouse is over the frame and the
// menu bar.

bool g_in_dialog = false, g_in_menu = false, g_over_frame = false, g_cursor_shown = false;
bool g_over_black = false;   // the cursor on the client area past the engine's view (the WM_NCHITTEST below, 638)

void update_cursor() {
    const bool show = g_in_dialog || g_in_menu || g_over_frame;
    if (show != g_cursor_shown) {
        ShowCursor(show);
        g_cursor_shown = show;
    }
}

// A modal dialog over the game: GDI mode as for the menu loop, the cursor shown, the current
// directory kept (the file dialogs may change it).
class DialogScope {
public:
    DialogScope() {
        if (g_held) edit_end_strokes("a dialog opened");   // the dialog takes the mouse
        editor_feed_sound(true);
        GetCurrentDirectoryA(MAX_PATH, dir_);
        if (graphics()) reinterpret_cast<GdiMode_t>(ENTER_GDI_MODE)(graphics(), nullptr);
        g_in_dialog = true;
        update_cursor();
    }
    ~DialogScope() {
        g_in_dialog = false;
        keys_forget();   // let go in the dialog
        // and the mouse: the release of the click that opened the dialog (a menu button acts on the press) went to the
        // dialog, so the game still had the button down and took the next click on the menu as no click (473: the
        // first click on a map after NO in "start the game again?" did nothing)
        if (uint8_t* w = world()) *reinterpret_cast<uint32_t*>(w + WORLD_MOUSE_BUTTONS) &= ~BUTTONS_HELD;
        update_cursor();
        if (graphics()) reinterpret_cast<GdiMode_t>(LEAVE_GDI_MODE)(graphics(), nullptr);
        SetCurrentDirectoryA(dir_);
        editor_feed_sound(false);
    }

private:
    char dir_[MAX_PATH] = "";
};

// SAVE A MAP PICTURE's box: where the picture went (its full path and size) or why it did not. The picture ends inside
// the scene's drawing, where no modal box may open, so editor_map_picture_box keeps the text and posts
// WM_MAP_PICTURE_BOX; the window procedure shows it between frames (with another dialog open, a timer tries again).
std::string g_picture_box;   // the box's text, empty: none waiting
void show_picture_box(HWND window) {
    if (g_picture_box.empty()) return;
    if (g_in_dialog) {
        SetTimer(window, MAP_PICTURE_BOX_TIMER, 300, nullptr);
        return;
    }
    const std::string text = std::move(g_picture_box);
    g_picture_box.clear();
    if (g_test && !g_test_ask) return;   // the test mode asks nothing (its status line says it)
    DialogScope scope;
    ui_message_box(window, text.c_str(), ui_text("MapPictureTitle", "Map picture"), MB_OK | MB_ICONINFORMATION);
}

// ---- the map the editor starts on ----
//
// The editor started from the menu (EDYTOR MAP: StartEditorMode("maps\\template\\template.map")) or
// by the desktop shortcut (--editor --test-map maps\template\template.map) does not open the template but
// a new empty map that has no name yet: 2048 x 1536 of grass, as File > New makes it
// (editor_newmap.cpp), titled NEW MAP (the pack's NewMapTitle). The engine loads a level only from
// its files, so the map is made in a hidden scratch folder, maps\_new\ (_new2 ... while an older one
// is still in use), marked with AUTO_MARK; it is never on the custom maps page, and the first save -
// File > Save, Ctrl+S, the "save the changes?" of Load, Play, Exit ... - asks for the name in maps\
// (choose_map), as File > Save does. A marked folder goes when the editor leaves its map - for
// another map, back to the menu, the end of the game -, so an untouched start leaves nothing in
// maps\. Play the map and Export ask for its name first, as a save does, so the played game and a
// package never take the scratch folder. A marked folder left behind (the game ended) is removed at
// the next start of the editor. The template
// itself stays, hidden (Setup marks its folder so, and File > Load chosen on it also gives a new empty map):
// new maps take their script and texts from it, and its own ground (mission 1's picture) is never shown.
constexpr const char* AUTO_MARK = "editor_new.txt";
bool g_playing = false;   // Play the map: the current map is kept for the game that plays it

std::string current_map();

std::string lower_path(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

std::string folder_of(const std::string& map) {
    const size_t slash = map.find_last_of('\\');
    return slash == std::string::npos ? "" : map.substr(0, slash);
}

std::string name_of(const std::string& map) {   // maps\<folder>\<name>.map -> <name>
    const size_t slash = map.find_last_of('\\'), dot = map.find_last_of('.');
    const size_t start = slash == std::string::npos ? 0 : slash + 1;
    return map.substr(start, dot == std::string::npos || dot < start ? std::string::npos : dot - start);
}

bool auto_folder(const std::string& folder) {
    return !folder.empty() && GetFileAttributesA((folder + "\\" + AUTO_MARK).c_str()) != INVALID_FILE_ATTRIBUTES;
}

// Several games can run from one folder at once (two windows of the editor), and they share maps\.
// So a scratch folder is one game's own: the game keeps its mark open - shared for reading only, so
// it cannot be deleted - for as long as the folder is its, and another game's sweep, run or new map
// leaves it alone (`held_elsewhere`). Windows closes the mark when the game ends, however it ends, so
// a folder left by a crash is free again. Before, the folders had fixed names and every game took
// them: a second game's start swept the first one's maps\_run\ away (its save after Run the level
// then failed: "the map file it was loaded from is missing"), and a second game's run wrote over the
// copy the first one held (its save took the other map's ground, its way back loaded the other map).
std::vector<std::pair<std::string, HANDLE>> g_owned;   // this game's scratch folders (lower case) and their open marks

bool run_folder_name(const std::string& folder) {   // maps\_run, maps\_run2 ... (a game path)
    const std::string lower = lower_path(folder);
    if (lower.compare(0, 9, "maps\\_run") != 0) return false;
    for (size_t i = 9; i < lower.size(); ++i)
        if (!std::isdigit(static_cast<unsigned char>(lower[i]))) return false;
    return true;
}

bool owned(const std::string& folder) {
    for (const auto& o : g_owned)
        if (o.first == lower_path(folder)) return true;
    return false;
}

void let_go(const std::string& folder) {
    for (size_t i = 0; i < g_owned.size(); ++i)
        if (g_owned[i].first == lower_path(folder)) {
            CloseHandle(g_owned[i].second);
            g_owned.erase(g_owned.begin() + static_cast<std::ptrdiff_t>(i));
            return;
        }
}

// The mark is held open by another game that runs (it does not share deleting).
bool held_elsewhere(const std::string& folder) {
    if (owned(folder)) return false;
    HANDLE probe = CreateFileA((folder + "\\" + AUTO_MARK).c_str(), DELETE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, 0, nullptr);
    if (probe != INVALID_HANDLE_VALUE) {
        CloseHandle(probe);
        return false;
    }
    return GetLastError() == ERROR_SHARING_VIOLATION;
}

// A scratch folder of maps\ made hidden and marked as this game's (`text` says what it is to whoever
// finds it; nullptr: the mark of a folder already marked is taken as it is). False when it could not
// be marked, or another game that runs has it.
bool mark_folder(const std::string& folder, const char* text) {
    if (owned(folder)) return true;
    CreateDirectoryA(folder.c_str(), nullptr);
    SetFileAttributesA(folder.c_str(), FILE_ATTRIBUTE_HIDDEN);
    HANDLE mark = CreateFileA((folder + "\\" + AUTO_MARK).c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                              text ? OPEN_ALWAYS : OPEN_EXISTING, 0, nullptr);
    if (mark == INVALID_HANDLE_VALUE) {
        if (GetLastError() == ERROR_SHARING_VIOLATION) patch::log("editor: %s is another game's (it runs)", folder.c_str());
        return false;
    }
    if (text) {
        DWORD written = 0;
        WriteFile(mark, text, static_cast<DWORD>(std::strlen(text)), &written, nullptr);
        SetEndOfFile(mark);
    }
    g_owned.push_back({lower_path(folder), mark});
    return true;
}

// A marked folder of maps\ with its files (the editor made them all; it has no subfolders) - not
// another running game's.
void remove_auto_folder(const std::string& folder) {
    if (!auto_folder(folder)) return;
    if (owned(folder)) {
        let_go(folder);
    } else if (held_elsewhere(folder)) {
        patch::log("editor: %s is another game's (it runs) - left as it is", folder.c_str());
        return;
    }
    WIN32_FIND_DATAA f;
    HANDLE find = FindFirstFileA((folder + "\\*").c_str(), &f);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileA((folder + "\\" + f.cFileName).c_str());
        } while (FindNextFileA(find, &f));
        FindClose(find);
    }
    const bool removed = RemoveDirectoryA(folder.c_str()) != 0;
    patch::log(run_folder_name(folder) ? "editor: the run's copy %s left - %s" : "editor: the new map %s left unsaved - %s",
               folder.c_str(), removed ? "removed" : "could not be removed");
}

// The marked folders of maps\ left behind (but `keep`, the folder of the map being opened, and the
// folders of other games that run).
void sweep_auto_folders(const std::string& keep) {
    WIN32_FIND_DATAA f;
    HANDLE find = FindFirstFileA("maps\\*", &f);
    if (find == INVALID_HANDLE_VALUE) return;
    std::vector<std::string> folders;
    do {
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.cFileName[0] != '.') folders.push_back(std::string("maps\\") + f.cFileName);
    } while (FindNextFileA(find, &f));
    FindClose(find);
    for (const std::string& folder : folders)
        if (lower_path(folder) != lower_path(keep)) remove_auto_folder(folder);
}

// The map to open when the editor is started on `requested`: for the template, a new empty map.
std::string start_map(const std::string& requested) {
    if (!g_enabled) return requested;
    const bool fresh = lower_path(game_path(requested)) == "maps\\template\\template.map";
    sweep_auto_folders(fresh ? "" : folder_of(game_path(requested)));
    if (!fresh) return requested;
    const std::string map = make_start_map();
    if (map.empty()) return requested;
    mark_folder(folder_of(map), "The editor's new map, not saved yet; removed with this folder when the editor leaves it.\r\n");
    patch::log("editor: starts on a new empty map %s", map.c_str());
    return map;
}

// The current map is left for `next` (empty: the game ends or goes back to the menu): a new map of
// the start that was never saved goes with its folder, and so does Run the level's copy.
// (the loaded level's folder, or the last saved map's: saved under another name, the level is still
// the start's map - or the copy of a run, which stands for the map of g_run_origin)
void leave_map(const std::string& next) {
    if (g_playing) return;
    const std::string to = next.empty() ? "" : lower_path(folder_of(game_path(next)));
    for (const std::string& map : {game_path(level_file()), game_path(current_map()), g_run_origin}) {
        if (!auto_folder(folder_of(map))) continue;
        if (!next.empty() && to == lower_path(folder_of(map))) continue;
        // the map stays while its copy runs or is held again
        if (!g_run_folder.empty() && to == lower_path(g_run_folder) && lower_path(map) == lower_path(game_path(current_map()))) continue;
        remove_auto_folder(folder_of(map));
    }
}

// ---- Load and Save ----

// A load asked and not done yet: the engine changes the level at its next frame.
bool level_changing() {
    uint8_t* w = world();
    return w && (*reinterpret_cast<uint32_t*>(w + WORLD_FLAGS) & LEVEL_CHANGE);
}

void load_map(const std::string& path) {
    uint8_t* w = world();
    if (!w) return;
    // while the level runs only its own copy loads (the way back): another map would remove the copy (leave_map) that
    // the load is then sent back to (editor_level_redirect) - the main menu came instead, under the map's name (525)
    if (g_running && lower_path(game_path(path)) != lower_path(g_run_map)) {
        patch::log("editor: load %s refused - the level runs (back to the editor first)", path.c_str());
        return;
    }
    leave_map(path);
    reinterpret_cast<AssignCStr_t>(STRING_ASSIGN_CSTR)(reinterpret_cast<char**>(w + WORLD_NEXT_LEVEL_FILE), nullptr,
                                                       path.c_str());
    *reinterpret_cast<uint32_t*>(w + WORLD_FLAGS) |= LEVEL_CHANGE;
    g_current = path;
    patch::log("editor: load %s", path.c_str());
}

bool asks();

// The ground image the loaded map names, when that file is missing (empty: it is there, or the map
// names none). The engine then holds a black ground of its own, which Level_Save does not write: the
// saved map has no ground at all - the user's POINT lost its picture that way (renamed by hand from
// map1, loaded without maps\map1\map1.vid and saved).
std::string missing_ground() {
    const std::string image = map_ground_image(game_path(level_file()));
    return !image.empty() && GetFileAttributesA(image.c_str()) == INVALID_FILE_ATTRIBUTES ? image : "";
}

bool ask_without_ground(HWND window, const std::string& image) {
    DialogScope scope;
    const std::string text = ui_printf(ui_format("SaveNoGround", "The ground image %s of this map is missing, so the ground is black and a "
                                                                 "save writes the map without any ground. Put the file back first.\n\n"
                                                                 "Save it without its ground anyway?"),
                                       image.c_str());
    return ui_message_box(window, text.c_str(), ui_text("FileSaveTitle", "Save map"), MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) == IDYES;
}

bool g_save_said = false;   // the last save_map failed and said so in a box (out of memory, a file not written)

// Temporary files of a save, deleted when it ends whichever way (the ones put in place are gone already).
struct TempFiles {
    std::vector<std::string> files;
    ~TempFiles() {
        for (const std::string& f : files) DeleteFileA(f.c_str());
    }
};

// The files of a save of the level as `target` (a game path), all-or-nothing: the painted picture
// first - the step that needs memory - as <image>.saving, then the map as <map>.saving (Level_Save
// writes it as <map>.saving.saving and renames it, level_save.cpp), the picture it is to point at
// set in it (the painted one, or another map's taken along as a copy of its own), and only then
// both put in place together (replace_map_files). Before, the map was written first and marked
// saved, and the picture after it: when the picture ran out of memory the game ended and the map
// was left pointing at its old picture. Any failure leaves the old map with its old picture and no
// temporary file. `no_memory` when an allocation failed; the image written (empty: the map points
// at the one it pointed at) in `image`, `along` when it is another map's picture taken along.
// `failed` names the file that could not be written or put in place (empty when Level_Save failed: it
// has said so itself).
bool write_map_files(uint8_t* w, const std::string& target, bool scratch, std::string& image, bool& along, std::string& failed) {
    TempFiles temps;
    const std::string map_temp = target + ".saving";
    temps.files = {map_temp, map_temp + ".saving"};
    image.clear();
    along = false;
    std::string image_temp;
    edit_before_save();   // a stroke under way ends first: the picture written is whole
    // the map's own light, not the time of day it is shown in, into its GRPH; the time's light again after the write,
    // whichever way it ends (editor_vid_colour.cpp "the held level's light")
    struct OwnLight {
        OwnLight() { kind_light_own(); }
        ~OwnLight() { kind_light_again(); }
        OwnLight(const OwnLight&) = delete;
        OwnLight& operator=(const OwnLight&) = delete;
    } own_light;
    if (ground_save_needed()) {
        image = ground_save_image(target);
        image_temp = image + ".saving";
        temps.files.push_back(image_temp);
        if (!ground_write(image_temp)) {
            patch::log("ground: %s could not be written - the map is not saved", image.c_str());
            failed = image;
            return false;
        }
    }
    memory_test_point("map");
    DeleteFileA(map_temp.c_str());
    char* name = reinterpret_cast<New_t>(CRT_NEW)(map_temp.size() + 1);
    if (!name) return false;
    std::memcpy(name, map_temp.c_str(), map_temp.size() + 1);
    const auto save = *reinterpret_cast<SaveLevel_t*>(*reinterpret_cast<uint8_t**>(w) + WORLD_VTABLE_SAVE_LEVEL);
    // the waters' tiles in the file in the list's order (Level_Save writes a list from its end): the higher water stays in
    // front after a load and in play (water_layers.h reverse_tiles_for_save; the random series with waters, seed 4, 2026-12-17)
    // and the rails in the list's order, so a load lays them as this session had them and a join one rail's look-out
    // makes is the same after any number of saves (editor_edit.cpp edit_reverse_rails_for_save, F77)
    // The turn back is a scope guard: Level_Save's hook (level_save.cpp) builds strings, and a bad_alloc there goes up
    // to the save's retry (save_map's catch) - without the guard the session's list would stay turned round and
    // the next save write the old order (the joins one rail's look-out makes flipped again). Neither turn allocates.
    {
        struct TurnBack {
            ~TurnBack() {
                edit_reverse_rails_for_save();
                water::reverse_tiles_for_save();
            }
        };
        water::reverse_tiles_for_save();
        edit_reverse_rails_for_save();
        const TurnBack turn_back;
        save(w, nullptr, name);   // Level_Save frees the name
    }
    if (!level_save_succeeded()) return false;
    // a map saved under a new name takes its ground image along when the picture lies in another
    // map's folder - the new map's scratch folder (it goes when the editor leaves it), SANDBOX's or
    // another custom map's (renamed or deleted, it would take the picture with it); a campaign
    // terrain stays the game's maps\lNN\lNN.vid. Run the level's copy (`scratch`) takes it along only from another
    // scratch folder that is not the current map's: the new map's maps\_new\ after its first save - the level held is
    // still the new map, but the editor's map is the saved one, so maps\_new\ goes as the copy loads (leave_map) and
    // the copy pointing there ran and came back on a black ground (a player's report, "Broken terrain")
    if (image.empty()) {
        const std::string pointed = map_ground_image(map_temp);
        const std::string image_folder = lower_path(folder_of(pointed));
        const bool campaign_ground = image_folder.size() == 8 && mission_path(image_folder + "\\");
        const bool goes = auto_folder(folder_of(pointed)) && image_folder != lower_path(folder_of(game_path(current_map())));
        if ((!scratch || goes) && !pointed.empty() && !campaign_ground && image_folder != lower_path(folder_of(target)) &&
            GetFileAttributesA(pointed.c_str()) != INVALID_FILE_ATTRIBUTES) {
            const std::string own = target.substr(0, target.find_last_of('.')) + ".vid";
            temps.files.push_back(own + ".saving");
            if (CopyFileA(pointed.c_str(), (own + ".saving").c_str(), FALSE)) {
                image = own;
                image_temp = own + ".saving";
                along = true;
            } else if (auto_folder(folder_of(pointed))) {
                // a scratch folder's picture goes with its folder: a map left pointing there would lose its ground at
                // the next load, so nothing is saved and the file is named
                patch::log("editor: %s could not take its ground %s along (error %lu) - the map is not saved, it would point into a "
                           "scratch folder", target.c_str(), pointed.c_str(), GetLastError());
                failed = own;
                return false;
            } else {
                patch::log("editor: %s could not take its ground %s along (error %lu) - it keeps pointing at it", target.c_str(),
                           pointed.c_str(), GetLastError());
            }
        }
    }
    if (!image.empty() && !set_map_ground_image(map_temp, image)) {
        patch::log("editor: %s could not be pointed at %s - the map is not saved", map_temp.c_str(), image.c_str());
        failed = target;
        return false;
    }
    if (replace_map_files(map_temp, target, image_temp, image)) return true;
    failed = target;
    return false;
}

// A save that ran out of memory: a box the player cannot miss (the strip's line is gone in 6 s).
// With steps in the undo history - they hold the strokes' rectangles - it offers to drop them and try
// again; true for that Yes. Tests (no questions asked) get the text in LocoFix.log only.
bool save_no_memory(HWND window, bool run) {
    auto text = [&]() -> std::string {
        return run ? ui_text("RunNoMemory", "Not enough memory to write the copy of the map that runs, so the level is not run. Nothing "
                                            "of your map was written; your changes are still in the editor.")
                   : ui_text("MsgSaveNoMemory", "Not enough memory to write the painted ground, so nothing was saved: the map and its "
                                                "picture on disk are as they were at the last save. Your changes are still in the editor.");
    };
    const bool was = ui_english(true);
    patch::log("editor: %s", text().c_str());
    ui_english(was);
    if (!asks() || !window) return false;
    const unsigned steps = edit_history_steps();
    DialogScope scope;
    if (!steps) {
        ui_message_box(window, text().c_str(), ui_text(run ? "RunTitle" : "FileSaveTitle", run ? "Quick test" : "Save map"),
                       MB_OK | MB_ICONERROR);
        return false;
    }
    const std::string ask = text() + "\n\n" +
                            ui_printf(ui_format("SaveDropHistory", "The undo history uses memory too (%u steps). Clear it - they can no "
                                                                   "longer be undone - and try again?"),
                                      steps);
    if (ui_message_box(window, ask.c_str(), ui_text(run ? "RunTitle" : "FileSaveTitle", run ? "Quick test" : "Save map"),
                       MB_YESNO | MB_ICONERROR) != IDYES)
        return false;
    edit_drop_history();
    return true;
}

// The mods a saved map uses (mods.cpp mods_map_use, docs/dev/mods.md "The mods a map uses"): their names, those found
// as files (`found`) or those found nowhere.
std::string map_mod_names(const MapModsUse& m, bool found) {
    std::string out;
    for (const MapModUse& u : m.used)
        if (u.rel.empty() != found) out += (out.empty() ? "" : ", ") + u.name;
    return out;
}

// What the export's message adds: the mods packed along, the map folder's mods left out, the mods found nowhere.
std::string export_mods_text(const MapModsUse& m) {
    std::string out, left;
    for (const std::string& id : m.left) left += (left.empty() ? "" : ", ") + id;
    if (!map_mod_names(m, true).empty())
        out += "\n\n" + ui_printf(ui_format("ExportModsPacked", "It takes along the mods it uses: %s."), map_mod_names(m, true).c_str());
    if (!left.empty())
        out += "\n\n" + ui_printf(ui_format("ExportModsLeft", "Left out, as nothing on the map uses them (they stay in the map's folder): %s."),
                                  left.c_str());
    if (!map_mod_names(m, false).empty())
        out += "\n\n" + ui_printf(ui_format("ExportModsNoFiles", "Not found as files anywhere, so not in the package: %s. The map needs them."),
                                  map_mod_names(m, false).c_str());
    return out;
}

// ---- a mod's type the map's script writes as a plain number (605) ----
//
// A number of the pool (1300-2047) the map's own script gives a mod's type (mods_merge.h plain_type_numbers) is that
// type only in a game with the same mods in the same order; the map's .mods names the types its objects were when it
// was saved. The editor says it when such a map opens renumbered (a number moved to another type here), and before a
// save asks whether to write the numbers the .mods names by name ("1400/*mod:name*/", which every game puts right).
// Nothing is guessed: a number the .mods does not name stays as it is (logs\mods.txt lists it).
std::string g_plain_saved;   // the last save's row of them ("" none; "!" first: not written), for save_moving
std::set<std::string> g_plain_no;   // the maps (lower case) whose map maker said No this session: not asked again
// a map opened renumbered (lower case) -> its .mods as read then: the numbers its script's plain numbers were written in.
// A save rewrites the .mods with this game's numbers, and a plain number it left (one the old .mods did not name) would
// then read as named by another type - so every save of the session asks by this table.
std::map<std::string, std::map<int, std::string>> g_plain_open;

// The .mods a save of `map` asks by: the one read when it opened renumbered, else the disk's.
std::map<int, std::string> plain_table_of(const std::string& map) {
    const auto it = g_plain_open.find(lower_path(map));
    return it != g_plain_open.end() ? it->second : mods_map_table(map);
}

// The first `most` plain numbers of `c` the .mods names, a line each ("line 12: 1559 meant zz-e:loco"), and
// "... and n more" after them; `named` how many it names.
std::string plain_first(const PlainCheck& c, int& named, int most = 1) {
    named = 0;
    std::string first;
    for (const PlainUse& u : c.uses) {
        if (u.id.empty()) continue;
        if (named++ < most)
            first += (first.empty() ? "" : "\n") + ui_printf(ui_format("PlainOne", "line %d: %d meant %s"), u.line, u.number, u.id.c_str());
    }
    if (named > most) first += "\n" + ui_printf(ui_format("PlainMore", "... and %d more"), named - most);
    return first;
}

// Once when a map opens: the plain numbers its .mods names that stand for another type here.
void plain_open_line(const std::string& map) {
    const std::map<int, std::string> table = mods_map_table(map);
    if (table.empty()) return;
    const PlainCheck c = mods_plain_check(map, table);
    if (!c.renumbered) return;
    g_plain_open[lower_path(map)] = table;
    PlainCheck moved;
    for (const PlainUse& u : c.uses)
        if (!u.id.empty() && u.now != u.number) moved.uses.push_back(u);
    int named = 0;
    std::string first = plain_first(moved, named);
    if (!named) return;
    first = first.substr(0, first.find('\n'));   // the status line: the first one, logs\mods.txt has them all
    for (const PlainUse& u : moved.uses)
        patch::log("editor: %s line %d: %d (a plain number) was %s when the map was saved - here %d", map.c_str(), u.line, u.number,
                   u.id.c_str(), u.now);
    edit_message_line(ui_printf(ui_format("MsgPlainOpen", "the map's script writes %d mods' types as plain numbers that are other "
                                                          "types here (%s; listed in logs\\mods.txt) - saving offers to write them by name"),
                                named, first.c_str()));
}

// Before a save of `map` (the map open): Yes to write by name the plain numbers `table` (its .mods) names.
bool ask_plain_names(HWND window, const std::string& map, const std::map<int, std::string>& table) {
    const PlainCheck c = mods_plain_check(map, table);
    int named = 0;
    const std::string first = plain_first(c, named, 5);
    if (!named) return false;
    const int left = static_cast<int>(c.uses.size()) - named;
    if (!asks() || !window) {
        patch::log("editor: %s - %d plain numbers of mods' types its .mods names, not asked (test mode): left as they are", map.c_str(), named);
        return false;
    }
    if (g_plain_no.count(lower_path(map))) return false;
    // Yes trusts the .mods as last saved: a number typed in after the map was renumbered here is listed by the type it
    // had then - the lines are shown so that the map maker can see it (all of them in logs\mods.txt)
    std::string text = ui_printf(ui_format("AskPlainNames", "The map's script writes %d mods' types as plain numbers. A game with "
                                                            "other mods numbers them differently, and the number then makes another "
                                                            "type. By the map's list of mods as it was last saved, they are:\n\n%s\n\n"
                                                            "A number typed in after that save may mean another type - check the "
                                                            "lines (logs\\mods.txt lists them).\n\nWrite them by name in the "
                                                            "script now, so that every game finds them?"),
                                 named, first.c_str());
    if (left)
        text += "\n\n" + ui_printf(ui_format("AskPlainLeft", "%d other plain numbers are not in the map's list of mods: they stay as "
                                                             "they are (logs\\mods.txt lists them)."),
                                   left);
    DialogScope scope;
    const bool yes = ui_message_box(window, text.c_str(), ui_text("FileSaveTitle", "Save map"), MB_YESNO | MB_ICONQUESTION) == IDYES;
    patch::log("editor: %s - %d plain numbers of mods' types: %s", map.c_str(), named, yes ? "Yes, written by name" : "No, left as they are");
    if (!yes) g_plain_no.insert(lower_path(map));
    return yes;
}

// `say`: the status line's "saved as" and the SAVED notice (not for the save before a move: save_moving says
// the new name itself)
bool save_map(const std::string& path, bool say = true) {
    uint8_t* w = world();
    if (!w) return false;
    g_plain_saved.clear();
    const HWND window = *reinterpret_cast<HWND*>(w + WORLD_HWND);
    // only a level the editor holds is saved: not the running level, nor the main menu's scene (old format, never held)
    // - a save there wrote that scene under the map's name, which then held no object (525)
    if (!g_held) {
        patch::log("editor: %s not saved - the level loaded (%s) is not held by the editor", path.c_str(), level_file());
        if (asks() && window) {
            DialogScope scope;
            ui_message_box(window,
                           ui_text("SaveNotHeld", "The map is not open in the editor now (it runs, or the main menu is loaded), so "
                                                  "nothing is saved."),
                           ui_text("FileSaveTitle", "Save map"), MB_OK | MB_ICONWARNING);
        }
        g_save_said = true;
        return false;
    }
    const std::string lost = missing_ground();
    if (!lost.empty() && !auto_folder(folder_of(game_path(path)))) {
        bool go = false;
        if (asks()) go = ask_without_ground(window, lost);
        if (!go) {
            patch::log("editor: not saved - the ground image %s is missing, the save would have no ground", lost.c_str());
            return false;
        }
    }
    // a new map's folder (maps\<name>\ for the custom maps page)
    const size_t slash = path.find_last_of('\\');
    if (slash != std::string::npos && slash > 0) CreateDirectoryA(path.substr(0, slash).c_str(), nullptr);
    const std::string target = game_path(path);
    // Run the level's copy in its scratch folder: nothing is saved for the user, and it stays off the
    // custom maps page
    const bool scratch = auto_folder(folder_of(target));
    mission_pvp_bake();   // an author's own match map: its factories' lists set to the match units, for this save
    // 605: the plain numbers of the map open that its .mods names - that .mods read now, before this save rewrites it
    std::map<int, std::string> plain_table;
    bool plain_yes = false;
    if (!scratch && !g_current.empty()) {
        plain_table = plain_table_of(game_path(g_current));
        if (!plain_table.empty()) plain_yes = ask_plain_names(window, game_path(g_current), plain_table);
    }
    std::string image;
    bool along = false;
    g_save_said = false;
    LARGE_INTEGER save_t0, save_t1, save_f;
    QueryPerformanceCounter(&save_t0);
    for (int attempt = 0;; ++attempt) {
        bool written = false, no_memory = false;
        std::string failed;
        try {
            written = write_map_files(w, target, scratch, image, along, failed);
        } catch (const std::bad_alloc&) {
            no_memory = true;
        }
        if (written) break;
        if (!no_memory) {
            // a file that could not be written or put in place (Level_Save says its own failures)
            if (!failed.empty() && asks() && window) {
                g_save_said = true;
                DialogScope scope;
                ui_message_box(window,
                               ui_printf(ui_format("SaveNotWritten", "The map could not be saved: %s could not be written or replaced (is it "
                                                                     "in use or read-only?). The files on disk are as they were."),
                                         failed.c_str())
                                   .c_str(),
                               ui_text("FileSaveTitle", "Save map"), MB_OK | MB_ICONWARNING);
            }
            return false;
        }
        g_save_said = true;
        patch::log("editor: %s not saved - out of memory; the files on disk are as they were", target.c_str());
        if (attempt || !save_no_memory(window, scratch)) return false;
    }
    const std::string from = g_current.empty() ? "" : game_path(g_current);   // the map the editor stands on
    g_current = path;
    QueryPerformanceCounter(&save_t1);
    if (!scratch) {
        edit_lakes_write(target);
        edit_band_write(target);
        edit_saved();
    }
    QueryPerformanceFrequency(&save_f);
    patch::log("editor: %s written in %.0f ms", target.c_str(),
               1000.0 * static_cast<double>(save_t1.QuadPart - save_t0.QuadPart) / static_cast<double>(save_f.QuadPart));
    if (!image.empty() && !along) patch::log("ground: the painted picture saved as %s", image.c_str());
    if (along) patch::log("editor: %s takes its ground along as %s", target.c_str(), image.c_str());
    // its mission: the script (a new map gets one), the texts, the custom maps page
    mission_save(target, from);
    if (scratch) return true;
    // 605: the map maker's Yes - its script (as mission_save left it) with those numbers written by name. Not a step of
    // the editor's history: Ctrl+Z after it takes back the map's last change as before, the script stays so.
    int plain_named = 0, plain_left = 0;
    if (plain_yes) plain_named = mods_name_plain(target, plain_table, plain_left);
    const std::string plain_line =
        plain_named < 0 ? ui_text("SavedPlainNotWritten", "script: numbers not written by name - the file could not be replaced")
        : !plain_named ? ""
        : plain_left ? ui_printf(ui_format("SavedPlainNamedLeft", "script: %d mods' numbers written by name, %d left as they were"),
                                 plain_named, plain_left)
                     : ui_printf(ui_format("SavedPlainNamed", "script: %d mods' numbers written by name"), plain_named);
    // the mods it uses now (its objects' table and its script are written): named, and one plain line for a mod that is
    // nowhere as files - nothing asked, nothing refused
    const MapModsUse mods = mods_map_use(target);
    std::string log;
    for (const MapModUse& u : mods.used) log += (log.empty() ? "" : "; ") + u.id + " (" + u.why + ", " + (u.rel.empty() ? "no files" : u.rel) + ")";
    for (const std::string& id : mods.left) log += (log.empty() ? "" : "; ") + id + " (in its folder, not used)";
    if (!log.empty()) patch::log("editor: %s - mods: %s", target.c_str(), log.c_str());
    g_plain_saved = plain_named < 0 ? "!" + plain_line : plain_line;   // save_moving's SAVED box says it ("!": a failure)
    if (!say) return true;
    std::string uses;
    for (const MapModUse& u : mods.used) {
        // a mod's script: it runs on this map, or it was left out (mods_scripts.cpp; logs\mods.txt says why)
        std::string script;
        if (mods_script_ready(u.id)) script = std::string(" ") + ui_text("ModScriptRuns", "(its script)");
        else if (!mods_script_left_out(u.id).empty()) script = std::string(" ") + ui_text("ModScriptLeftOut", "(its script left out - logs\\mods.txt)");
        uses += (uses.empty() ? "" : ", ") + u.name + script;
    }
    const std::string uses_line = uses.empty() ? "" : ui_printf(ui_format("ModsUsed", "uses mods: %s"), uses.c_str());
    const std::string missing_line = map_mod_names(mods, false).empty()
                                         ? ""
                                         : ui_printf(ui_format("ModsNoFiles", "not found as files anywhere: %s"), map_mod_names(mods, false).c_str());
    std::string note = uses_line.empty() ? "" : " - " + uses_line;
    if (!missing_line.empty()) note += " - " + missing_line;
    const std::string mission_note = mission_save_note();   // the wholes the map's own script works itself
    if (!mission_note.empty()) note += " - " + mission_note;
    if (!plain_line.empty()) note += " - " + plain_line;
    const std::string match_note = match_map_save_note(target);   // a match map: in HOST GAME's list, or why not (lan.cpp)
    // and its script as a match compiles it: an error said first
    const std::string compile_note = match_note.empty() ? std::string() : match_script_note(target);
    if (!match_note.empty()) {
        patch::log("editor: %s - %s", target.c_str(), match_note.c_str());   // the log says it too (tests)
        note += " - " + (compile_note.empty() ? match_note : compile_note + " - " + match_note);
    }
    if (mission_own_script())
        edit_message_line(ui_printf(ui_format("MsgSavedOwnScript", "saved as %s - its script as it was: the editor does not "
                                                                   "write it (Mission settings)"),
                                    target.c_str()) + note);
    else if (note.empty()) edit_message_saved(target);
    else edit_message_line(ui_printf(ui_format("MsgSaved", "saved as %s"), target.c_str()) + note);
    panel_saved(target);   // SAVED in the middle of the view
    panel_saved_lines(uses_line, missing_line);
    panel_saved_lines("", mission_note);
    if (!plain_line.empty()) panel_saved_lines(plain_named < 0 ? "" : plain_line, plain_named < 0 ? plain_line : "");   // a failure: longer
    if (!compile_note.empty()) panel_saved_lines("", compile_note);
    if (!match_note.empty()) panel_saved_lines("", match_note);
    return true;
}

std::wstring wide_acp(const std::string& s) {
    std::wstring w(static_cast<size_t>(MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, nullptr, 0)), L'\0');
    MultiByteToWideChar(CP_ACP, 0, s.c_str(), -1, &w[0], static_cast<int>(w.size()));
    if (!w.empty()) w.pop_back();
    return w;
}

// A Windows open or save dialog (IFileOpenDialog / IFileSaveDialog: its title and file types are the
// pack's texts, shown right in any system code page), opened in `folder` with `file` proposed (none
// when empty); the file chosen as a path in the system's code page, empty when cancelled. `kind`
// names the files of `pattern` ("*.map"), `ext` the default extension. SetFolder, not the folder the
// dialog remembers for the program (every Locoland.exe, another game folder's as well).
std::string file_dialog(HWND owner, bool save, const std::string& folder, const std::string& file, const char* title,
                        const char* kind, const wchar_t* pattern, const wchar_t* ext, bool ask_replace = true) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    std::string path;
    IFileDialog* dialog = nullptr;
    if (FAILED(CoCreateInstance(save ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&dialog)))) {
        patch::log("editor: the file dialog is not available");
    } else {
        const std::wstring kind_w = ui_wide(kind), all = ui_wide(ui_text("FileAll", "All files (*.*)"));
        const COMDLG_FILTERSPEC types[] = {{kind_w.c_str(), pattern}, {all.c_str(), L"*.*"}};
        dialog->SetFileTypes(2, types);
        dialog->SetTitle(ui_wide(title).c_str());
        dialog->SetDefaultExtension(ext);
        dialog->SetFileName(wide_acp(file).c_str());
        FILEOPENDIALOGOPTIONS options = 0;
        dialog->GetOptions(&options);
        if (save && !ask_replace) options &= ~FOS_OVERWRITEPROMPT;   // a save dialog asks by default: its caller asks instead
        dialog->SetOptions(options | FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR | FOS_PATHMUSTEXIST |
                           (save ? (ask_replace ? FOS_OVERWRITEPROMPT : 0) : FOS_FILEMUSTEXIST));
        IShellItem* start = nullptr;
        if (!folder.empty() && SUCCEEDED(SHCreateItemFromParsingName(wide_acp(folder).c_str(), nullptr, IID_PPV_ARGS(&start)))) {
            dialog->SetFolder(start);
            start->Release();
        }
        DialogScope scope;
        IShellItem* result = nullptr;
        if (SUCCEEDED(dialog->Show(owner)) && SUCCEEDED(dialog->GetResult(&result))) {
            wchar_t* name = nullptr;
            if (SUCCEEDED(result->GetDisplayName(SIGDN_FILESYSPATH, &name))) {
                char chosen[MAX_PATH * 2] = "";
                WideCharToMultiByte(CP_ACP, 0, name, -1, chosen, sizeof chosen, nullptr, nullptr);
                path = chosen;
                CoTaskMemFree(name);
            }
            result->Release();
        }
        dialog->Release();
    }
    if (SUCCEEDED(com)) CoUninitialize();
    return path;
}

// A map of the release that Setup writes again with every update - the try-out map SANDBOX (maps\SANDBOX\) and the
// template: the editor saves it only under a name of its own, as it does a campaign map.
// The folder of maps\ a game path lies in ("" outside maps\ or in maps\ itself).
std::string maps_folder_of(const std::string& map) {
    const std::string lower = lower_path(map);
    const size_t slash = lower.compare(0, 5, "maps\\") == 0 ? lower.find('\\', 5) : std::string::npos;
    return slash == std::string::npos ? "" : lower.substr(5, slash - 5);
}

// the template and the try-out map SANDBOX (custom_maps.cpp custom_map_release_folder: the one list)
bool release_map(const std::string& map) { return custom_map_release_folder(maps_folder_of(map)); }

// Why a map of the release is saved under another name (the status line, the save dialog's title).
std::string release_reason(const std::string& map) {
    const std::string folder = maps_folder_of(map);
    const std::string title = folder == "template" ? ui_text("ReleaseTemplate", "The template")
                                                   : custom_map_title(folder);   // SANDBOX: its title
    return ui_printf(ui_format("SaveRelease", "%s is a map of the release - save it under a name of its own, an update would overwrite it"),
                     title.c_str());
}

// A scratch folder of the editor (a game path): the start's new map, maps\_new\ (_new2 ...), or the
// copy of Run the level, maps\_run\ - they go when the editor leaves them, so no dialog proposes
// them and a map chosen in one is refused.
bool scratch_folder(const std::string& folder) {
    const std::string lower = lower_path(folder);
    return lower.compare(0, 9, "maps\\_new") == 0 || run_folder_name(folder) || auto_folder(folder);
}

bool game_folder_map(const std::string& map);

// A file chosen in a Windows dialog, as a game path; empty when cancelled. Load opens in maps\ with
// no name proposed; Save in the map's folder with its name. The editor's new map has no name yet:
// the dialog opens in maps\ with the first free name mapN; a map of the release opens it
// with the first free mapN and says why in its title and the status line, and
// is not saved over. A map saved straight into maps\ (where the game keeps only its menu and intro
// scenes) goes into a folder of its name, maps\<name>\<name>.map, so it is on the custom maps page; a
// map there already is overwritten only when the user says so.
std::string choose_map(HWND owner, bool save) {
    const std::string current = full_path(g_current.empty() ? level_file() : g_current);
    const size_t slash = current.find_last_of('\\');
    std::string folder = slash == std::string::npos ? "" : current.substr(0, slash);
    std::string file = slash == std::string::npos ? "" : current.substr(slash + 1);
    if (!save) folder.clear(), file.clear();
    const bool release = save && release_map(game_path(current));
    std::string title = save ? ui_text("FileSaveTitle", "Save map") : ui_text("FileLoadTitle", "Load map");
    if (save && (release || scratch_folder(folder_of(game_path(current))) || game_folder_map(game_path(current)))) {
        // a name of its own proposed: the first free maps\map<n> folder
        const std::string base = "map";
        folder.clear();
        int n = 1;
        while (n < 1000 && GetFileAttributesA(("maps\\" + base + std::to_string(n)).c_str()) != INVALID_FILE_ATTRIBUTES) ++n;
        file = base + std::to_string(n) + ".map";
    }
    if (release) {
        title = release_reason(game_path(current));
        edit_message_line(title);
    }
    folder = maps_place_path(folder);   // the folder where the map lies (a dialog is Windows' own: not placed)
    if (folder.empty() || GetFileAttributesA(folder.c_str()) == INVALID_FILE_ATTRIBUTES) {
        // the players' maps' folder (maps_place), made when missing; the game's maps are one level up
        CreateDirectoryA("maps\\custom_maps", nullptr);
        folder = patch::game_folder() + "maps\\custom_maps";
    }
    const std::string chosen = file_dialog(owner, save, folder, file, title.c_str(), ui_text("FileMaps", "Maps (*.map)"), L"*.map", L"map");
    if (chosen.empty()) return "";
    std::string map = game_path(chosen);
    if (scratch_folder(folder_of(map))) {
        DialogScope scope;
        ui_message_box(owner, ui_text("ScratchFolder", "This is the editor's scratch folder - choose a map in another folder."),
                       title.c_str(), MB_OK | MB_ICONINFORMATION);
        patch::log("editor: a map of a scratch folder refused: %s", map.c_str());
        return "";
    }
    if (save && map.find(':') != std::string::npos) {   // a map's script and texts are found by game paths
        DialogScope scope;
        ui_message_box(owner, ui_text("SaveOutside", "A map is saved in the maps folder of this game."),
                       ui_text("FileSaveTitle", "Save map"), MB_OK | MB_ICONINFORMATION);
        patch::log("editor: not saved outside the game folder: %s", map.c_str());
        return "";
    }
    const std::string name = name_of(map), own = "maps\\" + name + "\\" + name + ".map";
    if (save && !release_map(own)) {   // the name's rules (custom_maps.cpp); a map of the release is refused below
        const std::string problem = map_name_problem(name);
        if (!problem.empty()) {
            if (!g_test || g_test_ask) {
                DialogScope scope;
                ui_message_box(owner, (problem + "\n\n" + map_name_rule()).c_str(), ui_text("FileSaveTitle", "Save map"),
                               MB_OK | MB_ICONINFORMATION);
            }
            patch::log("editor: not saved, the name %s: %s", name.c_str(), problem.c_str());
            return "";
        }
    }
    if (save && lower_path(map) != lower_path(own)) {
        // a map is always maps\<name>\<name>.map, whatever folder the dialog was in: so it is on the
        // custom maps page and nothing is saved among another map's or the game's files
        map = own;
        if (GetFileAttributesA(map.c_str()) != INVALID_FILE_ATTRIBUTES && (!g_test || g_test_ask)) {
            DialogScope scope;
            const std::string text = ui_printf(ui_format("AskOverwrite", "There is a map %s already. Overwrite it?"), map.c_str());
            if (ui_message_box(owner, text.c_str(), ui_text("FileSaveTitle", "Save map"), MB_YESNO | MB_ICONQUESTION) != IDYES)
                return "";
        }
        patch::log("editor: saved into a folder of its own: %s", map.c_str());
    }
    if (save && release_map(map)) {   // chosen again: not saved where the next update writes
        const std::string why = release_reason(map);
        edit_message_line(why);
        if (!g_test || g_test_ask) {
            DialogScope scope;
            ui_message_box(owner, why.c_str(), ui_text("FileSaveTitle", "Save map"), MB_OK | MB_ICONINFORMATION);
        }
        patch::log("editor: not saved over a map of the release: %s", map.c_str());
        return "";
    }
    return map;
}

void about(HWND owner) {
    DialogScope scope;
    ui_message_box(owner,
                edit_wheel_words(ui_text("AboutText",
                        "OpenLocoland\n\n"
                        "Locoland (Gromada, 2003) with the LocoFix fixes.\n\n"
                        "Editor mode - the engine's mode for the authors' map editor:\n"
                        "Load (Alt+F3) loads a map, Save (Alt+F2) saves the\n"
                        "current state of the map as a .map file.\n\n"
                        "Click an object to select it, drag it to move it; R / E or\n"
                        "Ctrl+wheel turn it, K changes its army, T switches a semaphore, Del\n"
                        "removes it, Ctrl+Z / Ctrl+Y undo and redo. The bar at the bottom\n"
                        "places new objects ([ and ] pick the decal); Esc or the right\n"
                        "button go back to selecting. Track (3) lays rails, the Push line\n"
                        "tool (4) marks one-way lines (T flag, S semaphores),\n"
                        "Mission settings (the gear) edits the mission and its texts.\n\n"
                        "The ? and the menu button at the left end of the bar: the help\n"
                        "and every command of the editor; Ctrl+R runs or holds the level.")),
                ui_text("AboutTitle", "About"), MB_OK | MB_ICONINFORMATION);
}

std::string current_map() { return g_current.empty() ? std::string(level_file()) : g_current; }

bool game_folder_map(const std::string& map);

// The file Ctrl+S saves the map into without asking: the one it was loaded from or last saved as -
// not a map of the game's own folders (the campaign, SANDBOX, the template) nor the start's new map,
// which has no name yet; empty when the name is to be asked.
std::string own_file() {
    const std::string map = game_path(current_map());
    if (map.empty() || game_folder_map(map) || auto_folder(folder_of(map))) return "";
    return map;
}

// Ctrl+S (and a Yes to "Save the changes?"): into the map's own file, or the name asked as File > Save
// asks it. False when cancelled or the save failed.
bool save_current(HWND window) {
    std::string map = own_file();
    if (map.empty()) map = choose_map(window, true);
    return !map.empty() && save_map(map);
}

bool game_folder_map(const std::string& map);
bool asks();

// The file of Run the level's copy in this game's own folder, marked (empty when none could be had):
// maps\_run\_run.map, or maps\_run2\_run2.map ... while another game that runs has the first; a folder
// left by a game that ended is cleared and taken.
std::string run_copy_map() {
    if (g_run_folder.empty() || !owned(g_run_folder)) {
        g_run_folder.clear();
        for (int n = 1; n < 100 && g_run_folder.empty(); ++n) {
            const std::string folder = n == 1 ? "maps\\_run" : "maps\\_run" + std::to_string(n);
            if (GetFileAttributesA(folder.c_str()) != INVALID_FILE_ATTRIBUTES) {
                if (!auto_folder(folder) || held_elsewhere(folder)) continue;   // not the editor's, or another game's
                remove_auto_folder(folder);
            }
            if (mark_folder(folder, "Run the level's copy of the map the editor runs; written again for every run and removed "
                                    "with this folder when the editor leaves the map. While the game that made it runs, it is "
                                    "that game's.\r\n"))
                g_run_folder = folder;
        }
        if (g_run_folder.empty()) {
            patch::log("editor: no folder maps\\_run... for the run's copy could be had");
            return "";
        }
    }
    return g_run_folder + "\\" + g_run_folder.substr(5) + ".map";
}

// The map's script compiled before the level runs or the map is played (script_check.cpp): a script
// the engine's compiler gives up on ended the game at the level's load - the editor with it, and Run
// the level's edits not saved - and a missing one ran the level without its script. Such a map is not
// started: the editor stays on it, the status line and a message say the compiler's first error, as
// error.log has it. `copy_of` is the map's own script when `lgc` is Run the level's copy of it.
bool script_compiles(HWND window, const std::string& lgc, const std::string& copy_of) {
    const ScriptCheck check = script_check(lgc);
    if (check.ok) return true;
    const std::string what =
        check.missing ? ui_printf(ui_format("ScriptMissing", "the script %s is missing"), lgc.c_str()) : check.line;
    edit_message_line(ui_printf(ui_format("MsgScriptError", "The map's script does not compile, the map is not started: %s"),
                                what.c_str()));
    if (asks()) {
        std::string text =
            check.missing
                ? ui_printf(ui_format("ScriptMissingText", "The map's script %s is missing, so the map is not started."), lgc.c_str())
                : ui_printf(ui_format("ScriptErrorText", "The map's script does not compile, so the map is not started (the game "
                                                         "would close as the level loads):\n\n%s\n\nnear: %s\n\nThe game's error "
                                                         "log (the logs folder) has it too."),
                            check.line.c_str(), check.near_text.c_str());
        if (!copy_of.empty() && !check.missing)
            text += "\n\n" + ui_printf(ui_format("ScriptErrorCopy", "%s is the copy of %s that the quick test runs."), lgc.c_str(),
                                       copy_of.c_str());
        DialogScope scope;
        ui_message_box(window, text.c_str(), ui_text("ScriptErrorTitle", "Map script"), MB_OK | MB_ICONWARNING);
    }
    return false;
}

bool run_level(HWND window) {
    if (!g_held) return false;
    const std::string map = game_path(current_map());
    // the quick test saves nothing: a map runs from a copy, maps\_run\ - the player's own map too (it
    // was written in place before, although the button says NO SAVE), the start's new map, a game's
    // own map with edits or held again from its copy after a run; only a game's own map without edits
    // runs from its own file, which is not written either
    const bool copy = !game_folder_map(map) || edit_dirty() || lower_path(game_path(level_file())) != lower_path(map);
    const std::string run = copy ? run_copy_map() : map;
    // the copy written as a save writes it, without asking - also when nothing changed, so the script
    // has the runner and the panels' settings of this version (an older map's script is brought up to
    // date in the copy)
    if (copy) {
        // the copy's script is the map's own, its editor blocks written anew (a script without them
        // runs as it is); the high scores page stays in its briefing
        bool written = !run.empty();
        if (written) {
            DeleteFileA(script_of(run).c_str());
            CopyFileA(script_of(map).c_str(), script_of(run).c_str(), FALSE);
            const std::string scores = folder_of(map) + "\\hiscores.txt";
            if (GetFileAttributesA(scores.c_str()) != INVALID_FILE_ATTRIBUTES)
                CopyFileA(scores.c_str(), (g_run_folder + "\\hiscores.txt").c_str(), FALSE);
        }
        // 605: a map opened renumbered - the copy's plain numbers read by the .mods it was opened with (its own is written
        // with this game's numbers, which a number typed in the old game never meant)
        if (written) {
            const auto it = g_plain_open.find(lower_path(game_path(map)));
            mods_map_reads_by(game_path(run), it != g_plain_open.end() ? it->second : std::map<int, std::string>());
        }
        written = written && save_map(run);
        g_current = map;   // the editor stays on its map (save_map took the copy's name)
        if (!written) {
            if (asks() && !g_save_said) {   // the save has said why already
                DialogScope scope;
                ui_message_box(window, ui_printf(ui_format("RunFailed", "The map could not be written (%s): it is not run."), run.c_str()).c_str(),
                               ui_text("RunTitle", "Quick test"), MB_OK | MB_ICONWARNING);
            }
            return false;
        }
    }
    if (!script_compiles(window, script_of(run), copy ? script_of(map) : "")) return false;
    if (uint8_t* w = world()) {
        g_run_view_x = *reinterpret_cast<float*>(w + 0x44);
        g_run_view_y = *reinterpret_cast<float*>(w + 0x48);
    }
    if (!zoom_editor_kept(g_run_zoom, g_run_zoom_x, g_run_zoom_y)) g_run_zoom = 0;   // the run starts at its own zoom
    edit_remember_selection();
    try {
        memory_test_point("keep");
        edit_keep_history();
    } catch (const std::bad_alloc&) {
        // the history could not be kept over the run: the run goes on (the copy is written), the
        // history starts again when the editor is back
        edit_drop_kept();
        patch::log("editor: run - not enough memory to keep the history over the run; it starts again when the level is held again");
    }
    g_run_back = true;
    g_run_map = run;
    g_run_dirty = edit_dirty();
    g_running = true;
    patch::log("editor: run %s%s", run.c_str(), copy ? (" - a copy of " + map).c_str() : "");
    load_map(run);
    g_run_origin = copy ? map : "";
    g_current = map;
    return true;
}

// Before the level goes away: with edits not saved, asks whether to save them. False when the
// user cancels (or the save fails). Tests are never asked. While Run the level's copy runs, its
// edits are saved from the copy held again: Yes goes back to the editor and saves there, and the
// game ends after that when it was ending (`ending`).
bool nothing_to_save() { return g_running ? g_run_origin.empty() || !g_run_dirty : !edit_dirty(); }

bool ask_save(HWND window, bool ending = false) {
    if (g_test && !g_test_ask) return true;
    if (nothing_to_save()) return true;
    int answer;
    {
        DialogScope scope;
        // the new map has no name yet: its title instead of the scratch folder's file
        const std::string name = auto_folder(folder_of(game_path(current_map()))) ? editor_new_map_title() : current_map();
        const std::string text = ui_printf(ui_format("AskSave", "Save the changes to %s?"), name.c_str());
        answer = ui_message_box(window, text.c_str(), ui_text("AskSaveTitle", "Editor"), MB_YESNOCANCEL | MB_ICONQUESTION);
    }
    if (answer == IDNO) {
        edit_saved();   // the changes are dropped: not asked again on the way out
        g_run_dirty = false;
        return true;
    }
    if (answer != IDYES) return false;
    if (g_running) {
        g_save_on_back = true;
        g_close_on_back = ending;
        stop_running();
        return false;
    }
    return save_current(window);
}

// Back to the menu with nothing to save (the frame's door socket, the Menu panel's row, File > Back to the menu): a
// plain Yes / No first, in the same box as "Save the changes?" - the maintainer's wish of 2026-11-30, the door
// left the editor at once. Tests are never asked (LOCOFIX_TEST_ASK=1 asks them).
bool ask_back(HWND window) {
    if (!asks()) return true;
    DialogScope scope;
    return ui_message_box(window, ui_text("AskBack", "Back to the menu?"), ui_text("AskSaveTitle", "Editor"), MB_YESNO | MB_ICONQUESTION) ==
           IDYES;
}

}  // namespace

// The file dialog for editor_ground_io.cpp (the ground's pictures): its export asks about replacing files itself, once for
// both of them (ask_replace false).
std::string editor_file_dialog(HWND owner, bool save, const std::string& folder, const std::string& file, const char* title,
                               const char* kind, const wchar_t* pattern, const wchar_t* ext, bool ask_replace) {
    return file_dialog(owner, save, folder, file, title, kind, pattern, ext, ask_replace);
}

// The Select tool's SHADOWS buttons with nothing selected change every object of the map at one click: a plain Yes / No
// first, with the count, No the default so that Enter does not say yes (editor-ground.md "Baked shadows of the whole
// map"). Tests are never asked (LOCOFIX_TEST_ASK=1 asks them).
bool ask_whole_map(HWND window, const std::string& text) {
    if (!asks()) return true;
    DialogScope scope;
    return ui_message_box(window, text.c_str(), ui_text("AskSaveTitle", "Editor"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}

namespace {

// File > Map size: the objects outside the new size go (asked first), the map is saved and its file
// resized (editor_newmap.cpp), then loaded again. A campaign map or the template is not resized in
// place: it is saved under a name of its own first. The editor's new map gets its name first.
bool resize_current(HWND window, int w, int h) {
    std::string map = game_path(current_map());
    if (auto_folder(folder_of(map))) {   // the new map: its name first
        map = choose_map(window, true);
        if (map.empty()) return false;
    }
    const std::string lower = [&] {
        std::string s = map;
        for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return s;
    }();
    const bool campaign = mission_path(lower);
    if (campaign || release_map(map)) {
        DialogScope scope;
        if (window && !g_test)
            ui_message_box(window,
                        ui_text("ResizeCampaign", "Save the map under a name of its own first (File > Save): the "
                                                  "campaign's maps, SANDBOX and the template are not resized."),
                        ui_text("ResizeTitle", "Map size"), MB_OK | MB_ICONINFORMATION);
        patch::log("editor: map size: %s is not resized", map.c_str());
        return false;
    }
    int ow = 0, oh = 0;
    edit_map_size(ow, oh);
    if (!map_size_allowed(w, h, ow, oh)) {   // the dialog asks the same; the test step Z does not
        int lw, lh;
        map_area_limit(lw, lh);
        const bool english = ui_english(true);
        const std::string error = ui_printf(ui_format("SizeError", "a map is 512 to 4096 px wide and high, in steps of 256, and no bigger "
                                                                   "than %d x %d as a whole"),
                                            lw, lh);
        ui_english(english);
        patch::log("editor: map size: %d x %d refused - %s", w, h, error.c_str());
        return false;
    }
    const int outside = edit_outside(w, h, false);
    if (!g_test) {
        DialogScope scope;
        const std::string text = ui_printf(ui_format("ResizeAsk", "The map is saved and resized to %d x %d; %d objects "
                                                                  "outside it are deleted. This is not undone. Go on?"),
                                           w, h, outside);
        if (ui_message_box(window, text.c_str(), ui_text("ResizeTitle", "Map size"), MB_YESNO | MB_ICONQUESTION) != IDYES)
            return false;
    }
    edit_outside(w, h, true);
    if (!save_map(map)) return false;
    std::string error;
    if (!resize_map(map, w, h, error)) {
        patch::log("editor: map size: %s", error.c_str());
        if (!g_test) {
            DialogScope scope;
            ui_message_box(window, error.c_str(), ui_text("ResizeTitle", "Map size"), MB_OK | MB_ICONWARNING);
        }
        return false;
    }
    load_map(map);
    return true;
}

// ---- Export and Import (editor_exchange.cpp packs and unpacks) ----
//
// File > Export map packs the saved map of the custom maps page into a .zip (the Desktop by
// default); edits not saved are offered to be saved first, and a campaign map or the template is
// not exported (saved under a name of its own first). File > Import map unpacks a .zip into
// maps\<name>\: a folder of that name that is on the custom maps page is overwritten when the user
// says so, otherwise - or when the folder is the game's own (a campaign map, the template) - the
// map comes as <name>_2, _3 ...; it is added to the custom maps page and offered to be opened.

// A map of the game's own folders (the campaign's maps\lNN\, SANDBOX and the template, which an update
// writes again): not saved over by Ctrl+S or Run the level, not resized, not exported, not
// overwritten by an import. A map of a players' campaign (maps\custom_story\<campaign>\<map>\, campaigns.cpp) is
// treated the same: it opens and plays as a custom map, and is saved only under a name of its own.
bool game_folder_map(const std::string& map) {
    std::string lower = map;
    for (char& c : lower) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const bool campaign = mission_path(lower);
    return campaign || release_map(map) || lower.compare(0, 12, "maps\\script\\") == 0 || campaign_map_path(map);
}

bool asks() { return !g_test || g_test_ask; }

int ask(HWND window, const std::string& text, UINT buttons) {
    DialogScope scope;
    return ui_message_box(window, text.c_str(), ui_text("ExchangeTitle", "Map exchange"), buttons);
}

std::string desktop_folder() {
    char profile[MAX_PATH] = "";
    if (!GetEnvironmentVariableA("USERPROFILE", profile, MAX_PATH)) return patch::game_folder();
    const std::string desktop = std::string(profile) + "\\Desktop";
    return GetFileAttributesA(desktop.c_str()) == INVALID_FILE_ATTRIBUTES ? std::string(profile) : desktop;
}

// A .zip chosen in a Windows dialog (a full path); empty when cancelled.
std::string choose_package(HWND owner, bool save, const std::string& name) {
    return file_dialog(owner, save, desktop_folder(), save ? name + ".zip" : "",
                       save ? ui_text("ExportTitle", "Export map") : ui_text("ImportTitle", "Import map"),
                       ui_text("FilePackages", "Map packages (*.zip)"), L"*.zip", L"zip");
}

// File > Export map; `zip` given (test mode): no dialogs.
bool export_current(HWND window, const std::string& zip_given) {
    if (!g_held) return false;
    if (!ask_save(window)) return false;
    if (auto_folder(folder_of(game_path(current_map()))) && !save_current(window)) return false;   // the new map: named
    const std::string map = game_path(current_map());
    if (game_folder_map(map)) {
        patch::log("exchange: %s is a map of the game - not exported", map.c_str());
        if (asks())
            ask(window, ui_text("ExportGameMap", "Save the map under a name of its own first (File > Save): the campaign's maps, SANDBOX and "
                                                "the template are not exported."),
                MB_OK | MB_ICONINFORMATION);
        return false;
    }
    const size_t slash = map.find_last_of('\\'), dot = map.find_last_of('.');
    const std::string name = map.substr(slash + 1, dot - slash - 1);
    const std::string zip = !zip_given.empty() ? zip_given : choose_package(window, true, name);
    if (zip.empty()) return false;
    std::string error;
    int files = 0;
    MapModsUse mods;
    unsigned long long picture = 0;
    const bool done = exchange_export(map, zip, error, files, &mods, &picture);
    if (!done) patch::log("exchange: export failed: %s", error.c_str());
    // the map's own picture stays home (648): the message says so, and how large it is, so the author knows
    const std::string picture_text =
        done && picture ? "\n\n" + ui_printf(ui_format("ExportPictureLeft", "The map's picture %s.png (%.1f MB, SAVE A MAP PICTURE) is not in "
                                                                            "the package: it stays in the map's folder."),
                                             name.c_str(), picture / 1048576.0)
                        : std::string();
    if (!picture_text.empty()) patch::log("exchange: the message adds: %s", picture_text.c_str() + 2);
    if (done && !export_mods_text(mods).empty()) {   // what the message says of the mods, for a test without the box
        std::string said = export_mods_text(mods);
        for (char& c : said)
            if (c == '\n') c = ' ';
        patch::log("exchange: the message adds:%s", said.c_str());
    }
    if (asks())
        ask(window,
            done ? ui_printf(ui_format("ExportDone", "The map %s is packed into %s (%d files). Send the file; the other "
                                                     "player imports it with File > Import map."),
                             name.c_str(), zip.c_str(), files) + export_mods_text(mods) + picture_text
                 : ui_printf(ui_format("ExportFailed", "The map could not be exported: %s"), error.c_str()),
            MB_OK | (done ? MB_ICONINFORMATION : MB_ICONWARNING));
    return done;
}

enum class Import { Ask, Overwrite, Rename };
bool g_menu_import = false;   // import_package called by the main menu's IMPORT MAP (menu_import_map)

bool folder_exists(const std::string& name) { return GetFileAttributesA(("maps\\" + name).c_str()) != INVALID_FILE_ATTRIBUTES; }

// File > Import map; `zip` given (test mode): no file dialog, `mode` decides an existing folder.
bool import_package(HWND window, const std::string& zip_given, Import mode) {
    const std::string zip = !zip_given.empty() ? zip_given : choose_package(window, false, "");
    if (zip.empty()) return false;
    Package p;
    std::string error;
    if (!exchange_read(zip, p, error)) {
        patch::log("exchange: %s is not a map package: %s", zip.c_str(), error.c_str());
        if (asks()) ask(window, ui_printf(ui_format("ImportBad", "%s is not a map package: %s"), zip.c_str(), error.c_str()), MB_OK | MB_ICONWARNING);
        return false;
    }
    // the folder's name: the package's own, or what of it the rules allow (custom_maps.cpp)
    std::string name = exchange_import_name(p.name);
    bool overwrite = false;
    if (folder_exists(name)) {
        Import choice = mode;
        if (!custom_map_exists(name) || game_map_folder(name)) {
            choice = Import::Rename;   // the game's own folder, or one not of the custom maps page: never overwritten
        } else if (mode == Import::Ask) {
            const int answer = ask(window,
                                   ui_printf(ui_format("ImportExists", "There is a map %s (%s) already. Overwrite it?\n\n"
                                                                       "Yes: overwrite it.  No: import this one as a new map.  Cancel: "
                                                                       "do not import."),
                                             name.c_str(), custom_map_title(name).c_str()),
                                   MB_YESNOCANCEL | MB_ICONQUESTION);
            if (answer == IDCANCEL) return false;
            choice = answer == IDYES ? Import::Overwrite : Import::Rename;
        }
        if (choice == Import::Overwrite) {
            overwrite = true;
        } else {
            int k = 2;
            while (folder_exists(name + "_" + std::to_string(k))) ++k;
            name += "_" + std::to_string(k);   // the page tells two of the same title apart (" 2")
        }
    }
    const std::string map = exchange_install(p, name, overwrite, error);
    if (map.empty()) {
        patch::log("exchange: import failed: %s", error.c_str());
        if (asks()) ask(window, ui_printf(ui_format("ImportFailed", "The map could not be imported: %s"), error.c_str()), MB_OK | MB_ICONWARNING);
        return false;
    }
    custom_maps_list();   // on the page as a folder copied by hand would be
    const std::string title = custom_map_title(name);   // its name's (custom_maps.h: one name)
    patch::log("exchange: imported %s as %s (%s)%s", zip.c_str(), map.c_str(), title.c_str(),
               exchange_campaign_ground(p) ? ", on a campaign terrain" : ", with its own ground");
    // mods it brought that this run has not taken in (the game finds them as it starts): opened only after a new start,
    // or its objects of those mods would be left out of it - and lost at its next save
    const bool new_mods = mods_found_again_differ();
    if (new_mods) patch::log("exchange: %s brought mods along - they come with the next start of the game", map.c_str());
    // A map is a script: one short warning, in the import's own message and the status line - no box of its own
    // (the maintainer's wording of 2026-12-17; script_safety.cpp limits what a script may do, this says why it matters)
    std::string trust = ui_text("ImportTrust", "Maps contain scripts. Install only maps from people you trust.");
    bool brings_mods = false;   // a map that brings mods along: the mods' sentence too
    for (const PackageFile& f : p.files) brings_mods = brings_mods || _strnicmp(f.name.c_str(), "mods\\", 5) == 0;
    if (brings_mods) trust += std::string(" ") + ui_text("ImportTrustMods", "Mods can contain scripts. Install only mods from people you trust.");
    if (g_menu_import) {   // the main menu's custom maps page: on the page now, nothing to open
        patch::log("exchange: the import's message adds: %s", trust.c_str());
        if (asks() && new_mods) {   // its mods come with a new start: offered now, as the editor's import offers it
            const bool again = ask(window,
                                   ui_printf(ui_format("MenuImportAskMods", "The map is imported as %s (%s) and is on the custom maps "
                                                                            "page. It brings mods along, which the game takes in as it "
                                                                            "starts. Start the game again now?"),
                                             map.c_str(), title.c_str()) +
                                       "\n\n" + trust,
                                   MB_YESNO | MB_ICONQUESTION) == IDYES;
            patch::log("exchange: the game starts again for its mods: %s", again ? "yes" : "no - the page keeps the map shut until then");
            if (again) restart_game(false, "maps\\menu.map", false);
        } else if (asks()) {
            ask(window,
                ui_printf(ui_format("MenuImportDone", "The map is imported as %s (%s) and is on the custom maps page."), map.c_str(),
                          title.c_str()) +
                    "\n\n" + trust,
                MB_OK | MB_ICONINFORMATION);
        }
        return true;
    }
    edit_message_line(trust);
    bool open = !asks() && !new_mods;
    if (asks())
        open = ask(window,
                   (new_mods ? ui_printf(ui_format("ImportDoneMods", "The map is imported as %s (%s) and is on the custom maps page. "
                                                                     "It brings mods along, which the game takes in as it starts. "
                                                                     "Start the game again and open the map in the editor now?"),
                                         map.c_str(), title.c_str())
                             : ui_printf(ui_format("ImportDone", "The map is imported as %s (%s) and is on the custom maps page. Open it "
                                                                 "in the editor now?"),
                                         map.c_str(), title.c_str())) +
                       "\n\n" + trust,
                   MB_YESNO | MB_ICONQUESTION) == IDYES;
    if (open && ask_save(window)) {
        if (new_mods) restart_game(true, map, false);
        else load_map(map);
    }
    return true;
}

// ---- Rename and Delete (the Menu panel's RENAME OR DELETE; custom_maps.cpp moves the files) ----
//
// The map of the editor - a map of its own, maps\<name>\<name>.map - gets a new name: its folder is
// copied under it with every file renamed and its paths fixed, the editor opens the copy, and the old
// folder is deleted once the copy is loaded (the maintainer's word of 2026-12-03: thrown out
// completely, not kept in the Recycle Bin). Save under a new name does the same to a map of its own
// (save_moving). Delete moves its folder to the Recycle Bin (after a question) and the editor goes on
// with a new empty map.

enum : int { IDC_FILES_NAME = 1001, IDC_FILES_DELETE };   // 1001: test_game.ps1's Q step types the name there
struct FilesChoice {
    std::string folder, title, name;
    int action = 0;   // 1 rename, 2 delete
};

INT_PTR CALLBACK files_proc(HWND dialog, UINT m, WPARAM w, LPARAM l) {
    auto* c = reinterpret_cast<FilesChoice*>(GetWindowLongPtrW(dialog, DWLP_USER));
    if (m == WM_INITDIALOG) {
        SetWindowLongPtrW(dialog, DWLP_USER, l);
        c = reinterpret_cast<FilesChoice*>(l);
        SetDlgItemTextW(dialog, IDC_FILES_NAME, wide_acp(c->folder).c_str());
        SendDlgItemMessageW(dialog, IDC_FILES_NAME, EM_SETSEL, 0, -1);
        SetFocus(GetDlgItem(dialog, IDC_FILES_NAME));
        return FALSE;
    }
    if (m != WM_COMMAND || !c) return FALSE;
    const std::wstring title = ui_wtext("FilesTitle", "Rename or delete the map");
    if (LOWORD(w) == IDCANCEL) {
        EndDialog(dialog, 0);
        return TRUE;
    }
    if (LOWORD(w) == IDOK) {
        char name[MAX_PATH] = "";
        GetDlgItemTextA(dialog, IDC_FILES_NAME, name, sizeof name);
        std::string problem = lower_path(name) == lower_path(c->folder) ? ui_text("RenameSame", "That is its name already.")
                                                                          : map_name_problem(name);
        if (problem.empty() && GetFileAttributesA(("maps\\" + std::string(name)).c_str()) != INVALID_FILE_ATTRIBUTES)
            problem = ui_printf(ui_format("RenameTaken", "There is a folder maps\\%s already."), name);
        if (!problem.empty()) {
            MessageBoxW(dialog, ui_wide(problem).c_str(), title.c_str(), MB_OK | MB_ICONINFORMATION);
            return TRUE;
        }
        c->name = name;
        c->action = 1;
        EndDialog(dialog, 1);
        return TRUE;
    }
    if (LOWORD(w) == IDC_FILES_DELETE) {
        const std::string text = ui_printf(ui_format("DeleteAsk", "Delete the map %s - the folder maps\\%s with all its files? It goes "
                                                                  "to the Recycle Bin."),
                                           c->title.c_str(), c->folder.c_str());
        if (MessageBoxW(dialog, ui_wide(text).c_str(), title.c_str(), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES) {
            c->action = 2;
            EndDialog(dialog, 2);
        }
        return TRUE;
    }
    return FALSE;
}

std::string g_remove_after_load;   // the old folder of a renamed, moved or deleted map: removed once the next map is loaded
enum class Removal { Bin, Renamed, Moved };   // Delete the map: to the Recycle Bin; Rename, Save under a new name: deleted
Removal g_removal = Removal::Bin;

// The folder of the editor's map when it can be renamed or deleted (a map of its own); empty otherwise.
std::string own_folder() {
    const std::string map = game_path(current_map()), name = name_of(map);
    if (auto_folder(folder_of(map)) || game_folder_map(map) || game_map_folder(name) ||
        lower_path(folder_of(map)) != lower_path("maps\\" + name) || !custom_map_exists(name))
        return "";
    return folder_of(map).substr(5);
}

bool rename_current(HWND window, const std::string& to) {
    const std::string from = own_folder();
    if (from.empty() || !ask_save(window)) return false;   // the edits into the old folder first
    std::string error;
    if (!custom_map_rename(from, to, false, error)) {
        patch::log("editor: %s not renamed to %s: %s", from.c_str(), to.c_str(), error.c_str());
        if (asks()) {
            DialogScope scope;
            ui_message_box(window, error.c_str(), ui_text("FilesTitle", "Rename or delete the map"), MB_OK | MB_ICONWARNING);
        }
        return false;
    }
    edit_saved();
    g_remove_after_load = from;
    g_removal = Removal::Renamed;
    load_map("maps\\" + to + "\\" + to + ".map");
    return true;
}

// File > Save under a new name (`map`, maps\<name>\<name>.map as choose_map gives it) of a map of its own:
// the map MOVES there - saved into its own folder first (as Ctrl+S), that folder copied under the new
// name as Rename copies it (every file renamed, written and read back, its paths, title and high scores
// the new name's, its place on the custom maps page), the copy opened, and the old folder deleted once
// the copy is loaded, when nothing of it is in use (editor_level_loaded). Before, it was a copy: the
// old folder stayed with its ground picture and nothing said so (the maintainer fixed a typo in a name
// that way twice and had three folders). The copy is opened, not the level kept: the level held still
// reads the old folder (its OBJ comes from the map file it was loaded from, the ground's picture from
// its .vid - back from Run the level it was the old folder's picture again), so the old folder can
// go only once nothing refers to it. Anything else is a plain save, as before: a map of the game's
// (campaign, SANDBOX, the template), the new map and Run the level's copy, which make the player's copy
// and stay; the same name; and a name whose folder is there already (the overwrite the dialog asked
// about). False when nothing was saved, or the copy failed - the old folder then has the edits saved
// and stays, and the editor says what failed.
bool save_moving(HWND window, const std::string& map) {
    const std::string from = own_folder(), to = name_of(map);
    if (from.empty() || lower_path(game_path(map)) != lower_path("maps\\" + to + "\\" + to + ".map") ||
        lower_path(to) == lower_path(from) || GetFileAttributesA(("maps\\" + to).c_str()) != INVALID_FILE_ATTRIBUTES)
        return save_map(map);
    if (!save_map(game_path(current_map()), false)) return false;
    std::string error;
    if (!custom_map_rename(from, to, false, error)) {
        patch::log("editor: %s not moved to %s: %s - saved in its own folder", from.c_str(), to.c_str(), error.c_str());
        edit_message_line(error);
        if (asks()) {
            DialogScope scope;
            ui_message_box(window, error.c_str(), ui_text("FileSaveTitle", "Save map"), MB_OK | MB_ICONWARNING);
        }
        return false;
    }
    patch::log("editor: maps\\%s saved under the new name %s - the map moves there", from.c_str(), to.c_str());
    panel_saved(map);   // SAVED, with the new name
    if (!g_plain_saved.empty())   // the save before the move wrote the script's plain numbers by name, or could not
        panel_saved_lines(g_plain_saved[0] == '!' ? "" : g_plain_saved, g_plain_saved[0] == '!' ? g_plain_saved.substr(1) : "");
    // the table a renumbered map was opened with goes with it to its new name
    if (const auto it = g_plain_open.find(lower_path(game_path(current_map()))); it != g_plain_open.end())
        g_plain_open[lower_path(game_path(map))] = it->second;
    g_remove_after_load = from;
    g_removal = Removal::Moved;
    // the same map under its new name: what the editor holds of it goes over the load as over Run the level
    // (issue 509: the history, the selection and the tool were lost, Ctrl+Z had nothing to undo after the save)
    if (uint8_t* w = world()) {
        g_run_view_x = *reinterpret_cast<float*>(w + 0x44);
        g_run_view_y = *reinterpret_cast<float*>(w + 0x48);
    }
    if (!zoom_editor_kept(g_run_zoom, g_run_zoom_x, g_run_zoom_y)) g_run_zoom = 0;
    edit_remember_selection();
    try {
        edit_keep_history(true);
    } catch (const std::bad_alloc&) {
        edit_drop_kept();
        patch::log("editor: the move - not enough memory to keep the history; it starts again on the moved map");
    }
    g_move_back = "maps\\" + to + "\\" + to + ".map";
    g_move_asked = GetTickCount64();
    load_map(g_move_back);
    return true;
}

bool delete_current() {
    const std::string folder = own_folder();
    if (folder.empty()) return false;
    edit_saved();   // its edits go with it
    g_remove_after_load = folder;
    g_removal = Removal::Bin;
    load_map(start_map("maps\\template\\template.map"));
    return true;
}

void files_dialog(HWND window) {
    const std::string folder = own_folder();
    if (folder.empty()) {
        if (asks()) {
            DialogScope scope;
            ui_message_box(window,
                           ui_text("FilesGameMap", "Save the map under a name of its own first (File > Save): the campaign's maps, "
                                                   "SANDBOX, the template and a new map without a name are not renamed or deleted."),
                           ui_text("FilesTitle", "Rename or delete the map"), MB_OK | MB_ICONINFORMATION);
        }
        return;
    }
    using namespace dialog;
    FilesChoice c;
    c.folder = folder;
    c.title = custom_map_title(folder);
    const std::wstring map = ui_wide(ui_printf(ui_format("FilesMap", "The map %s, the folder maps\\%s\\"), c.title.c_str(), folder.c_str()));
    DialogTemplate t(ui_wtext("FilesTitle", "Rename or delete the map").c_str(), 300, 106);
    t.item(STATIC, map.c_str(), -1, SS_LEFT | SS_NOPREFIX, 8, 8, 284, 8);
    t.item(STATIC, ui_wtext("FilesName", "New name:").c_str(), -1, SS_LEFT, 8, 26, 60, 8);
    t.item(EDIT, L"", IDC_FILES_NAME, LINE, 70, 24, 222, 12);
    t.item(STATIC, ui_wide(map_name_rule()).c_str(), -1, SS_LEFT | SS_NOPREFIX, 8, 42, 284, 32);
    t.item(BUTTON, ui_wtext("FilesRename", "Rename").c_str(), IDOK, BS_DEFPUSHBUTTON | WS_TABSTOP, 8, 84, 70, 14);
    t.item(BUTTON, ui_wtext("FilesDelete", "Delete the map...").c_str(), IDC_FILES_DELETE, BS_PUSHBUTTON | WS_TABSTOP, 84, 84, 90, 14);
    t.item(BUTTON, ui_wtext("ButtonCancel", "Cancel").c_str(), IDCANCEL, BS_PUSHBUTTON | WS_TABSTOP, 242, 84, 50, 14);
    {
        DialogScope scope;
        DialogBoxIndirectParamW(GetModuleHandleW(nullptr), t.get(), window, files_proc, reinterpret_cast<LPARAM>(&c));
    }
    if (c.action == 1) rename_current(window, c.name);
    else if (c.action == 2) delete_current();
}

void handle_command(HWND window, int id) {
    if (g_in_dialog) return;   // a dialog's message loop dispatches to the game window too
    // while the level runs only Ctrl+R (the accelerators still post the rest): a load or a save would
    // take the running state, and a load would leave Run the level's copy that the way back holds
    if (g_running && id != ID_RUN && id != ID_ABOUT) return;
#if LOCOFIX_SAVE_TEST
    if (id == TEST_VID_CHECK) {
        vid_check_all();
        return;
    }
#endif
    if (id == ID_LOAD) {
        if (!ask_save(window)) return;
        const std::string map = choose_map(window, false);
        if (!map.empty()) load_map(start_map(map));   // the template chosen: a new empty map, as from the menu
    } else if (id == ID_SAVE) {
        const std::string map = choose_map(window, true);
        if (!map.empty()) save_moving(window, map);
    } else if (id == ID_NEW) {
        if (!ask_save(window)) return;
        DialogScope scope;
        new_map_dialog(window);
    } else if (id == ID_RESIZE) {
        if (!g_held) return;
        int w, h;
        edit_map_size(w, h);
        {
            DialogScope scope;
            if (!map_size_dialog(window, w, h)) return;
        }
        resize_current(window, w, h);
    } else if (id == ID_MISSION) {   // the in-game window (its changes are steps of the history)
        if (g_held) panel_open_mission();
    } else if (id == ID_EXPORT) {
        export_current(window, "");
    } else if (id == ID_IMPORT) {
        import_package(window, "", Import::Ask);
    } else if (id == ID_FILES) {
        if (g_held) files_dialog(window);
    } else if (id == ID_GROUND_PICTURES) {
        if (!g_held) return;
        DialogScope scope;
        const int which = ground_pictures_choice(window);
        if (which == 1) ground_import_dialog(window);
        else if (which == 2) ground_export_dialog(window);
    } else if (id == ID_ABOUT) {
        about(window);
    } else if (id == ID_RUN) {
        if (g_running) stop_running();
        else run_level(window);
    } else if (id == ID_PLAY) {
        // the new map gets its name first: the played game must not run from the scratch folder
        if (auto_folder(folder_of(game_path(current_map())))) {
            if (!save_current(window)) return;
        } else if (!ask_save(window)) {
            return;
        }
        if (!script_compiles(window, script_of(game_path(current_map())), "")) return;
        g_playing = true;   // the map stays for the game that plays it
        // at the main menu on the map's briefing, as a player starts it from the custom maps page (issue #23
        // point 6: the author sees the briefing's text as it will be shown); back here when it ends
        g_playing = restart_game(false, "maps\\menu.map", true, current_map());
    } else if (id == ID_BACK) {
        // from the Esc menu's YES, BACK TO THE MAIN MENU: that was the plain question already
        const bool asked = g_menu_after_run;
        g_menu_after_run = false;
        if (!(nothing_to_save() ? asked || ask_back(window) : ask_save(window))) return;
        leave_map("");
        restart_game(false, "", false);
    } else if ((id >= ID_UNDO && id <= ID_MIRROR_DOWN) || id == ID_MAP_PICTURE) {
        if (g_held) edit_command(id);
    }
}

LRESULT CALLBACK editor_wndproc(HWND window, UINT m, WPARAM w, LPARAM l) {
    // Ctrl+R runs the level or holds it again: the editor's bar and its menu button are not there
    // while it runs (Options > Run the level does the same)
    // (a test posts the Ctrl key's own messages, which GetKeyState does not see)
    if ((m == WM_KEYDOWN || m == WM_KEYUP) && w == VK_CONTROL) g_ctrl = m == WM_KEYDOWN;
    // a load asked and the level not changed yet (the engine changes it at its next frame - Save under a new name, Load,
    // New): what would start something meanwhile - a key or a button pressed, a double click, the wheel, a typed
    // character - is not taken: it would act on the level that goes away and be lost with it (issue 509). Every release
    // goes through as before, so nothing stays held on the new level (a button held would start a box or a drag at the
    // next move, a held arrow scroll on); the mouse's moves go on.
    if (g_held && level_changing() &&
        (m == WM_KEYDOWN || m == WM_SYSKEYDOWN || m == WM_CHAR || m == WM_SYSCHAR || m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN ||
         m == WM_MBUTTONDOWN || m == WM_XBUTTONDOWN || m == WM_LBUTTONDBLCLK || m == WM_RBUTTONDBLCLK || m == WM_MBUTTONDBLCLK ||
         m == WM_XBUTTONDBLCLK || m == WM_MOUSEWHEEL || m == WM_MOUSEHWHEEL)) {
        if (m != WM_CHAR && m != WM_SYSCHAR) ++g_input_dropped;   // (a key's character comes after its press, counted there)
        return 0;
    }
    if (m == WM_KEYDOWN && w == 'R' && !(l & 0x40000000) && (g_ctrl || GetKeyState(VK_CONTROL) < 0) && !g_in_dialog &&
        !g_in_menu) {
        handle_command(window, ID_RUN);
        return 0;
    }
    // Ctrl+S saves the map (save_current); File > Save (Alt+F2) always asks for the name
    if (m == WM_KEYDOWN && w == 'S' && !(l & 0x40000000) && (g_ctrl || GetKeyState(VK_CONTROL) < 0) && !g_in_dialog &&
        !g_in_menu) {
        if (g_held) save_current(window);
        return 0;
    }
    if (m == WM_MAP_PICTURE_BOX || (m == WM_TIMER && w == MAP_PICTURE_BOX_TIMER)) {
        if (m == WM_TIMER) KillTimer(window, MAP_PICTURE_BOX_TIMER);
        show_picture_box(window);
        return 0;
    }
    if (m == WM_SAVE_AFTER_RUN) {
        if (g_held && !g_in_dialog && save_current(window) && w) PostMessageA(window, WM_CLOSE, 0, 0);
        return 0;
    }
    if (g_held && !g_in_dialog && !g_in_menu && edit_message(window, m, w, l)) return 0;
    // What is under the cursor (issue 638). The engine answers HTCLIENT only for a point of its view and gives any other
    // to DefWindowProc as screen_scaling.cpp rewrote it - the logical point, which past the view lies outside the window
    // (HTNOWHERE) or over its title bar (HTCAPTION). Zoomed out on a map smaller than the window, all the black beside
    // the map lies past the view, and the editor's plates, status lines, the bar's ends and its panels stand there:
    // Windows sent no press and no move there, so none of them could be clicked (over the map the same plates could).
    // While a level is held a point of the client area is the game area's (HTCLIENT); the engine took it first as
    // before (its mouse and cursor move as they did), and the editor decides what a press there does (editor_edit.cpp
    // take_mouse). "Of the client area" is judged from Windows' own screen point: this procedure is inside screen
    // scaling's (RegisterClassA_editor hands its class to RegisterClassA_scaling), whose WM_NCHITTEST rewrote a point of
    // the client area before it came here - so its verdict on the unrewritten point (scaling_hit_in_client); a point it
    // did not rewrite (the title bar, the frame, no screen scaling) is judged here as it came. The title bar, the frame
    // and the window's buttons lie outside the client area and keep their answers; play and Run are as before. The
    // Windows cursor stays shown there, as over the frame: the game's own is drawn only over the map's picture.
    if (m == WM_NCHITTEST) {
        const LRESULT r = CallWindowProcA(g_game_wndproc, window, m, w, l);
        g_over_black = false;
        if (r != HTCLIENT && g_held && !g_in_dialog && !g_in_menu) {
            POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
            RECT client;
            g_over_black = scaling_hit_in_client() ||
                           (ScreenToClient(window, &p) && GetClientRect(window, &client) && PtInRect(&client, p));
        }
        return g_over_black ? HTCLIENT : r;
    }
    switch (m) {
    case WM_CLOSE:
        if (g_in_dialog) break;
        if (!ask_save(window, true)) return 0;
        leave_map("");
        break;
    case WM_COMMAND:
#if LOCOFIX_SAVE_TEST
        if (HIWORD(w) <= 1 && LOWORD(w) == TEST_VID_CHECK) {
            handle_command(window, TEST_VID_CHECK);
            return 0;
        }
#endif
        if (HIWORD(w) <= 1 && (LOWORD(w) == ID_LOAD || LOWORD(w) == ID_SAVE || LOWORD(w) == ID_ABOUT ||
                               (LOWORD(w) >= ID_RUN && LOWORD(w) <= ID_GROUND_PICTURES) ||
                               (LOWORD(w) >= ID_UNDO && LOWORD(w) <= ID_MIRROR_DOWN) || LOWORD(w) == ID_MAP_PICTURE)) {
            handle_command(window, LOWORD(w));
            return 0;
        }
        if (HIWORD(w) <= 1 && LOWORD(w) == ID_EXIT) {
            if (g_in_dialog || !ask_save(window, true)) return 0;
            leave_map("");
        }
        break;
    case WM_ENTERMENULOOP:
    case WM_EXITMENULOOP:
        g_in_menu = m == WM_ENTERMENULOOP;
        editor_feed_sound(g_in_menu);   // the music goes on while the menu is open
        update_cursor();
        break;
    case WM_SETCURSOR:
        g_over_frame = LOWORD(l) != HTCLIENT || g_over_black;
        update_cursor();
        if (g_over_black && LOWORD(l) == HTCLIENT) {   // the arrow, as over the black before (638)
            SetCursor(LoadCursor(nullptr, IDC_ARROW));
            return TRUE;
        }
        break;
    case WM_COPYDATA:
        if (g_test && !g_in_dialog) {
            const auto* data = reinterpret_cast<const COPYDATASTRUCT*>(l);
            const char* text = static_cast<const char*>(data->lpData);
            const std::string path(text, text ? strnlen(text, data->cbData) : 0);
            if (data->dwData == ID_SAVE) {
                const bool saved = save_moving(window, path);   // as File > Save: a map of its own under a new name moves
                patch::log("editor test: save %s %s", path.c_str(), saved ? "ok" : "failed");
                return saved;
            }
            if (data->dwData == ID_LOAD) {
                load_map(path);
                return TRUE;
            }
            if (data->dwData == TEST_NEW_MAP) return new_map_for_test(path) ? TRUE : FALSE;
            if (data->dwData == TEST_IMPORT_GROUND) return (g_held || path.compare(0, 4, "new:") == 0) && ground_import_for_test(path) ? TRUE : FALSE;
            if (data->dwData == TEST_EXPORT_GROUND) return g_held && ground_export_for_test(path) ? TRUE : FALSE;
            if (data->dwData == TEST_RESIZE) {   // "w h": File > Map size without the dialogs
                int w = 0, h = 0;
                if (std::sscanf(path.c_str(), "%d %d", &w, &h) != 2 || !g_held) return FALSE;
                const bool english = ui_english(true);   // LocoFix.log in English
                const bool resized = resize_current(window, w, h);
                ui_english(english);
                return resized ? TRUE : FALSE;
            }
            if (data->dwData == TEST_EXPORT) {
                const bool english = ui_english(true);
                const bool done = export_current(window, path);
                ui_english(english);
                return done ? TRUE : FALSE;
            }
            if (data->dwData == TEST_IMPORT) {   // "<zip>|overwrite|rename|ask"
                const size_t bar = path.find('|');
                const std::string mode = bar == std::string::npos ? "rename" : path.substr(bar + 1);
                const bool english = ui_english(mode != "ask");
                const bool done = import_package(window, path.substr(0, bar),
                                                 mode == "overwrite" ? Import::Overwrite : mode == "ask" ? Import::Ask : Import::Rename);
                ui_english(english);
                return done ? TRUE : FALSE;
            }
            if (data->dwData == TEST_RENAME) return g_held && rename_current(window, path) ? TRUE : FALSE;
            if (data->dwData == TEST_DELETE) return g_held && delete_current() ? TRUE : FALSE;
            if (data->dwData == TEST_MISSION) {
                const ArrivalsState arrivals_before = mission_arrivals();
                const FactoryState factories_before = mission_factories();
                const Flood flood_before = mission_flood();
                if (!mission_settings_from_file(path)) return FALSE;
                edit_touch();
                edit_army_colours();
                edit_commit_mission(arrivals_before, factories_before);
                edit_flood_sheet(!(mission_flood() == flood_before));
                edit_assign_orders();   // its order: lines
                return TRUE;
            }
            if (data->dwData == TEST_PANEL_ROW || data->dwData == TEST_PANEL_ROWS) {
                // the factory or the Arrivals panel's last frame, as PanelRows recorded it (recording is on
                // in test mode): every text and choice with its box - or the middle of the n-th one,
                // (y << 16) | x, for test_game.ps1 to click there as the mouse would (0: none)
                const PanelRows& panel = factory_rows().fresh()        ? factory_rows()
                                         : mission_panel_rows().fresh() ? mission_panel_rows()
                                                                        : arrivals_rows();
                float ox = 0, oy = 0;
                if (!panel.fresh() && data->dwData == TEST_PANEL_ROW && path.size() > 1 && path[0] == '=' &&
                    edit_option_middle(path.substr(1), ox, oy)) {   // no panel: a button of the tool's rows above the bar
                    const int scale = edit_interface_scale();
                    POINT at = {static_cast<LONG>(ox * scale), static_cast<LONG>(oy * scale)};
                    if (!zoom_view_split()) logical_to_window(at);
                    patch::log("option \"%s\" clicked at %ld,%ld", path.c_str() + 1, at.x, at.y);
                    return (at.y << 16) | at.x;
                }
                if (!panel.fresh()) {   // not drawn now: its boxes are an old frame's
                    patch::log("panel rows: neither the factory panel nor the Arrivals panel is open");
                    return 0;
                }
                const std::vector<PanelRows::Drawn>& rows = panel.drawn();
                const int scale = edit_interface_scale();   // the boxes are the interface's screen's (editor_edit.cpp)
                if (data->dwData == TEST_PANEL_ROWS) {
                    patch::log("panel rows: %d (the interface's screen, scale %d)", static_cast<int>(rows.size()), scale);
                    if (&panel == &mission_panel_rows()) patch::log("%s", mission_panel_layout().c_str());   // its columns
                    for (size_t i = 0; i < rows.size(); ++i)
                        patch::log("panel row %d %s %.0f,%.0f-%.0f,%.0f %s%s%s", static_cast<int>(i), rows[i].choice ? "choice" : "text",
                                   rows[i].l, rows[i].t, rows[i].r, rows[i].b, rows[i].text.c_str(), rows[i].kind.empty() ? "" : " | ",
                                   rows[i].kind.c_str());
                    return TRUE;
                }
                int n = std::atoi(path.c_str());
                if (!path.empty() && path[0] == '=') {   // by its text: the same steps for builds with other numbers
                    std::string text = path.substr(1);
                    int k = 1;
                    const size_t bar = text.find('|');
                    if (bar != std::string::npos && bar > 0 && bar <= 2 && std::isdigit(static_cast<unsigned char>(text[0]))) {
                        k = std::atoi(text.c_str());
                        text = text.substr(bar + 1);
                    }
                    n = -1;
                    for (size_t i = 0; i < rows.size() && n < 0; ++i)
                        if (rows[i].text.compare(0, text.size(), text) == 0 && !rows[i].text.empty() && --k == 0) n = static_cast<int>(i);
                    if (n < 0) patch::log("panel row \"%s\": none", path.c_str() + 1);
                }
                if (n < 0 || n >= static_cast<int>(rows.size())) return 0;
                const PanelRows::Drawn& d = rows[n];
                // the middle in the window's pixels: times the interface's size, then out of the logical screen
                // (a map narrower than the window has it centred: FPTest's 2048 in a 2560 window)
                // (under a zoom the interface is laid out in the window itself: zoom_view.cpp)
                POINT at = {static_cast<LONG>((d.l + d.r) / 2 * scale), static_cast<LONG>((d.t + d.b) / 2 * scale)};
                if (!zoom_view_split()) logical_to_window(at);
                patch::log("panel row %d clicked at %ld,%ld: %s %s", n, at.x, at.y, d.choice ? "choice" : "text", d.text.c_str());
                return (at.y << 16) | at.x;
            }
            if (data->dwData == TEST_DAMAGE) return edit_test_damage(path) ? TRUE : FALSE;
            if (data->dwData == TEST_FACTORY) {   // "x y": the panel of the factory there
                PanelRows::record = true;
                float x = 0, y = 0;
                return std::sscanf(path.c_str(), "%f %f", &x, &y) == 2 && edit_open_factory_at(x, y) ? TRUE : FALSE;
            }
            if (data->dwData == TEST_PICK) {   // "nvid army": the palette's object to place
                int nvid = 0, army = -1;
                int look = -1;   // a kind of a VID of two by its first look (editor_kinds.h)
                return std::sscanf(path.c_str(), "%d %d %d", &nvid, &army, &look) >= 1 && edit_test_pick(nvid, army, look) ? TRUE : FALSE;
            }
            if (data->dwData == TEST_POSTS) {   // "<tag>": every factory's and repair point's posts into the log
                if (!world()) return FALSE;
                edit_log_building_posts(path.c_str());
                return TRUE;
            }
            if (data->dwData == TEST_COUNTS) {   // "<tag>|n,n,...": the objects of those VIDs in the lists into the log
                if (!world() || !g_held) return FALSE;
                edit_log_counts(path.c_str());
                return TRUE;
            }
            if (data->dwData == TEST_RAIL_POINTS) {   // "x y": the rail points there into the log
                float x = 0, y = 0;
                if (std::sscanf(path.c_str(), "%f %f", &x, &y) != 2 || !world()) return FALSE;
                edit_log_rail_points(x, y);
                return TRUE;
            }
            if (data->dwData == TEST_HEIGHTS) {   // "x y r": the ground's and the rails' heights there into the log
                float x = 0, y = 0, r = 60;
                if (std::sscanf(path.c_str(), "%f %f %f", &x, &y, &r) < 2 || !world()) return FALSE;
                edit_log_heights(x, y, r);
                return TRUE;
            }
            if (data->dwData == TEST_WATER) {   // "<tag>": the waters' model, its invariants and timings into the log
                if (!world() || !g_held) return FALSE;
                water::dump_held(path.empty() ? "-" : path.c_str());
                return TRUE;
            }
            if (data->dwData == TEST_VIEW) {   // "x y": the top-left of the view
                float x = 0, y = 0;
                if (std::sscanf(path.c_str(), "%f %f", &x, &y) != 2 || !world() || !graphics()) return FALSE;
                const float* screen = reinterpret_cast<const float*>(static_cast<uint8_t*>(graphics()) + 0x20c);
                reinterpret_cast<SetPosition_t>(SET_POSITION)(world(), nullptr, x + screen[0] / 2, y + screen[1] / 2, 0);
                test_cursor_to_middle(window);   // or the edge scrolling moves the view on
                return TRUE;
            }
        }
        break;
    }
    return CallWindowProcA(g_game_wndproc, window, m, w, l);
}

// The window class without the exe's menu (AppMenu): the editor has no window menu. Its commands
// are in the Menu panel of the bar (editor_panel.cpp), which posts the same WM_COMMAND ids, and the
// game's accelerators (AppAccel: Alt+F2, Alt+F3, Alt+F10) post them too. The menu bar did not
// open in a window bigger than the map, and in full screen it pushed the game area below the
// picture, so every click landed under the cursor. Without it in the class the window is made
// at its size (window.cpp counts a class menu in), so the game area stays the resolution.
ATOM WINAPI RegisterClassA_editor(const WNDCLASSA* cls) {
    WNDCLASSA copy = *cls;
    g_game_wndproc = copy.lpfnWndProc;
    copy.lpfnWndProc = &editor_wndproc;
    copy.lpszMenuName = nullptr;
    return g_register_class(&copy);
}

}  // namespace

// The main menu's custom maps page (menu.lgc.patch; custom_maps.cpp's externs 216 and 217): IMPORT MAP in its button bar
// takes a map package the way the editor's IMPORT MAP does - a player who downloads a map to play it need not open the
// editor (amethyst on Discord, 2026-12-06) - and the delete icon of a map row sends the map to the Recycle Bin after two
// questions. Both return 1 when the maps changed.
int menu_import_map() {
    uint8_t* w = world();
    HWND window = w ? *reinterpret_cast<HWND*>(w + WORLD_HWND) : nullptr;
    g_menu_import = true;
    const bool done = import_package(window, "", Import::Ask);
    g_menu_import = false;
    return done ? 1 : 0;
}

// The custom maps page, a map row (play or edit) and its briefing's start (custom_maps.cpp, CustomMapProblem): a map that
// brings mods this run has not taken in (imported after the game started) is not opened - its objects of those mods would
// be left out, silently. The player is offered a new start (to the main menu); the page then says why, under the list.
// Asked once a click: the briefing's start asks CustomMapProblem twice in a row, right after the question closes; a
// later click on the map (after NO) asks again, as the first one did - it held only the line under the list for 3 s,
// so a second click looked like nothing.
std::string menu_map_waits(const std::string& folder) {
    if (!mods_map_waits(folder)) return "";
    static std::string asked;
    static DWORD asked_at = 0;
    const DWORD now = GetTickCount();
    patch::log("custom maps: maps\\%s brings mods the game takes in at its next start - not opened", folder.c_str());
    if (asks() && !(_stricmp(asked.c_str(), folder.c_str()) == 0 && now - asked_at < 500)) {
        asked = folder;
        uint8_t* w = world();
        HWND window = w ? *reinterpret_cast<HWND*>(w + WORLD_HWND) : nullptr;
        if (ask(window, ui_text("MapModsAsk", "This map brings mods that the game takes in at its next start. Start the game again now?"),
                MB_YESNO | MB_ICONQUESTION) == IDYES) {
            patch::log("custom maps: the game starts again for the mods of maps\\%s", folder.c_str());
            restart_game(false, "maps\\menu.map", false);
        }
        asked_at = GetTickCount();
    }
    return ui_text("MapModsNext", "This map brings mods that the game takes in at its next start. Start the game again.");
}

int menu_delete_map(const std::string& folder) {
    uint8_t* w = world();
    HWND window = w ? *reinterpret_cast<HWND*>(w + WORLD_HWND) : nullptr;
    if (folder.empty() || game_map_folder(folder) || custom_map_release_folder(folder) || !custom_map_exists(folder)) {
        patch::log("custom maps: delete of maps\\%s refused - not a map of the players'", folder.c_str());
        ask(window, ui_text("MenuDeleteGameMap", "This map is part of the game and cannot be deleted."), MB_OK | MB_ICONINFORMATION);
        return 0;
    }
    const std::string title = custom_map_title(folder);
    if (ask(window, ui_printf(ui_format("MenuDeleteAsk", "Delete the map %s (the folder maps\\%s with all its files)?"), title.c_str(),
                              folder.c_str()),
            MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES)
        return 0;
    if (ask(window, ui_printf(ui_format("MenuDeleteSure", "Are you sure? The map %s goes to the Recycle Bin and leaves the game."),
                              title.c_str()),
            MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
        return 0;
    std::string error;
    if (!custom_map_remove(folder, error)) {
        patch::log("custom maps: maps\\%s not removed: %s", folder.c_str(), error.c_str());
        ask(window, error, MB_OK | MB_ICONWARNING);
        return 0;
    }
    patch::log("custom maps: maps\\%s sent to the Recycle Bin from the menu", folder.c_str());
    custom_maps_list();
    return 1;
}

// editor_edit.cpp: the editor's music player stops (stop_music above).
void editor_stop_music() { stop_music(); }

// restart.cpp: script StartEditorMode in editor mode loads the map.
bool editor_mode_on() { return g_enabled; }
void editor_load_map(const std::string& map) { load_map(map); }
// restart.cpp's StartEditorMode and test_map.cpp's --test-map in editor mode: the template opens as a
// new empty map ("the map the editor starts on").
std::string editor_start_map(const std::string& map) { return start_map(map); }

// level_save.cpp: the map whose OBJ chunk (the level's own VIDs) stands in for the loaded level's
// file when that file is gone - Run the level's copy held again stands for the map it was written
// from, with that map's OBJ; empty for any other level.
std::string editor_obj_source(const std::string& level) {
    if (!g_enabled || g_running || g_run_origin.empty() || lower_path(game_path(level)) != lower_path(g_run_map)) return "";
    return g_run_origin;
}

// frame_limit.cpp's Level_Load wrapper: a held level is let go for the load (the flags would
// otherwise carry the old level's pause time over) and the new one is held once it is loaded.
void editor_level_loading(void* w) {
    if (g_enabled) edit_reset();   // the objects of the old level go away
    if (!g_held) return;
    world_flags(static_cast<uint8_t*>(w)) &= ~(PAUSED | SCRIPTS_OFF);
    g_held = false;
}

std::string recover_map_ground(const std::string& map, std::string& left, std::string& kept);   // editor_newmap.cpp
void light_looks_level_held(const std::string& map);                          // light_looks.cpp

std::string g_ground_back;   // the picture a map loaded without its ground points at again (said once it is loaded)
std::string g_ground_left;   // why a picture beside such a map was not taken
std::string g_ground_kept;   // the map file as it was before that, kept beside it

// frame_limit.cpp's Level_Load wrapper, before the engine reads the map: a map the editor opens that was saved without its
// ground, or points at a picture that is gone, while its own <name>.vid lies beside it with its size, points at that
// picture again (changes.md 456: Run the level after the first save of a new map ran on a black ground, and a save from
// there wrote the map without any). Not while the level runs, nor a scratch folder's map (the new map, Run's copy).
void editor_ground_recover(const char* map) {
    g_ground_back.clear();
    g_ground_left.clear();
    g_ground_kept.clear();
    if (!g_enabled || g_running || !map || !*map) return;
    const std::string path = game_path(map);
    if (auto_folder(folder_of(path))) return;
    g_ground_back = recover_map_ground(path, g_ground_left, g_ground_kept);
    if (!g_ground_back.empty())
        patch::log("editor: %s had no ground - it points at its own %s again (the map file written so; as it was: %s)", path.c_str(),
                   g_ground_back.c_str(), g_ground_kept.c_str());
    else if (!g_ground_left.empty())
        patch::log("editor: %s has no ground - its own picture is not taken: %s", path.c_str(), g_ground_left.c_str());
}

// frame_limit.cpp's Level_Load wrapper, before the load: while the level runs (Run the level), the
// same map again (RESTART) runs; any other - the menu after ABORT GAME, a won or lost level's next
// map - is the editor's map again, held. The map the run's copy was written from is that same map
// again: a script of its author's own (no editor blocks) restarts with Load() of its CUSTOM_MAP, the
// map's own file, which would have ended the test - the copy restarts instead.
const char* editor_level_redirect(const char* map) {
    if (!g_enabled || !g_running || !map) return map;
    const std::string asked = lower_path(game_path(map));
    if (asked == lower_path(g_run_map)) return map;
    const bool restart = !g_run_origin.empty() && asked == lower_path(game_path(g_run_origin));
    // the name is the game's string, which the load frees: the map's name in one of its own
    char* name = reinterpret_cast<New_t>(CRT_NEW)(g_run_map.size() + 1);
    if (!name) return map;
    std::memcpy(name, g_run_map.c_str(), g_run_map.size() + 1);
    if (restart) {
        patch::log("editor: the run restarts - %s is its copy %s", map, g_run_map.c_str());
        if (reinterpret_cast<uintptr_t>(map) != EMPTY_STRING) reinterpret_cast<Delete_t>(CRT_DELETE)(map);
        return name;
    }
    g_running = false;
    stop_music();
    patch::log("editor: the run left for %s - %s is held again", map, g_run_map.c_str());
    if (reinterpret_cast<uintptr_t>(map) != EMPTY_STRING) reinterpret_cast<Delete_t>(CRT_DELETE)(map);
    return name;
}

// The mods' scripts in the status line (mods_scripts.cpp; logs\mods.txt has the same in full). A held level runs no
// script, so a modder who opened a map and looked for his script's Log() lines found none, and a quick test of a map
// that uses none of the mod's objects ran no mod's script without a word: back from Run the level, what the run did
// with them; a map opened, the scripts it joins (they run when it runs) or the mods whose objects it holds without
// its <map>.mods (a map of a version before 0.2.14: they run once it is saved).
static void say_mod_scripts() {
    ModScriptsState s;
    mods_scripts_state(s);
    if (g_run_back) {
        if (!s.before.empty() && s.before_started)
            edit_message_line(ui_printf(ui_format("MsgModScriptsRan", "the quick test ran the mods' scripts: %s - their Log() lines are in "
                                                                      "the logs folder's newest error log (logs\\mods.txt names it)"),
                                        s.before.c_str()));
        else if (!s.before.empty())
            edit_message_line(ui_printf(ui_format("MsgModScriptsNotRun", "the quick test ended before its first step of play: the mods' "
                                                                         "scripts did not start (%s)"),
                                        s.before.c_str()));
        else if (!s.before_unused.empty())
            edit_message_line(ui_printf(ui_format("MsgModScriptsUnused", "the quick test ran no script of %s: the map uses none of "
                                                                         "their objects - place one on it"),
                                        s.before_unused.c_str()));
        return;
    }
    if (!s.no_table.empty())
        edit_message_line(ui_printf(ui_format("MsgModScriptsNoTable", "this map holds objects of %s, but was saved without its list "
                                                                      "of mods (a version before 0.2.14): their scripts run on it once "
                                                                      "it is saved"),
                                    s.no_table.c_str()));
    else if (!s.joined.empty())
        edit_message_line(ui_printf(ui_format("MsgModScriptsHeld", "mods' scripts on this map: %s - they run when the level runs "
                                                                   "(quick test, Ctrl+R), not while it is edited"),
                                    s.joined.c_str()));
}

void editor_level_loaded(void* w) {
    auto* world = static_cast<uint8_t*>(w);
    const char* map = *reinterpret_cast<const char**>(world + WORLD_LEVEL_FILE);
    if (g_enabled && !g_running && current_format(map)) {
        // the map Ctrl+S saves into is the one loaded, whichever way it came (File > Load, a mission
        // picked in the game's menus, StartEditorMode); the new map of the start keeps its scratch path,
        // Run the level's copy held again the map it stands for (below)
        g_current = game_path(map);
        // a level of a scratch folder is this game's from now on (a start on a new map left marked)
        if (auto_folder(folder_of(g_current))) mark_folder(folder_of(g_current), nullptr);
        mission_load(game_path(map));
        hold_level(world, true);
        light_looks_level_held(game_path(map));   // the kinds its scripts swap by the light, drawn so (light_looks.cpp)
        mission_pvp_defaults();   // an author's own match map's units (its factories of army 0, held now)
        say_mod_scripts();        // first: a message below that matters more follows it
        if (mission_own_script() && !g_run_back)   // once when it is loaded; a message below may follow it
            edit_message_line(ui_text("MsgOwnScript", "this map's script is the author's own: the editor does not write it "
                                                      "(Mission settings)"));
        if (!g_run_back) plain_open_line(game_path(map));   // 605: only a map opened renumbered
        if (!g_run_back) edit_band_read();   // first: the ground the tools, the depth's repair and the objects stand on
        const std::string lost = missing_ground();
        if (!g_ground_back.empty() && !g_run_back) {
            edit_message_line(ui_printf(ui_format("MsgGroundBack", "this map had lost its ground: it points at its own picture %s again "
                                                                   "(the map file is written so)"),
                                        g_ground_back.c_str()));
            edit_message_line(ui_printf(ui_format("MsgGroundKept", "the map file as it was is kept as %s"), g_ground_kept.c_str()));
        } else if (!g_ground_left.empty() && !g_run_back)
            edit_message_line(ui_printf(ui_format("MsgGroundNotBack", "this map has no ground, and its own picture is not taken: %s"),
                                        g_ground_left.c_str()));
        g_ground_back.clear();
        g_ground_left.clear();
        g_ground_kept.clear();
        if (!lost.empty()) {
            patch::log("editor: the ground image %s of %s is missing - the ground is black", lost.c_str(), map);
            edit_message_line(ui_printf(ui_format("MsgNoGround", "the ground image %s is missing - the ground is black; put the file back "
                                                                 "before saving"),
                                        lost.c_str()));
        } else if (!g_run_back) {
            // a big picture, once when it is loaded (not on the way back from Run the level): over the
            // bound the ground tools stay off (editor_edit.cpp ground_paintable)
            int pw = 0, ph = 0;
            if (ground_image_size(map_ground_image(game_path(map)), pw, ph)) {
                const int band = map_area_band(pw, ph);
                if (band == 2)
                    edit_message_size("MsgMapTooBig", "this map is too big to paint (%d x %d px): the ground tools are off, track and objects work",
                                      pw, ph);
                else if (band == 1)
                    edit_message_size("MsgMapLarge", "a big map (%d x %d px): when painting the ground, save often", pw, ph);
            }
            edit_lakes_read();   // first: the picture's hash is the one read
            edit_repair_depth();
            edit_depth_off_said();   // what is left off its ground after it: said, not changed
            edit_repair_crates();
            tidy_map_edges();   // what the tools left past the frame before its rule (the map's edges)
            ground_import_after_load(g_current);   // File > New's FROM PICTURES: its import, the new map held now
        }
        // a script that does not compile: the level is held without it (script_check.cpp), said last so
        // the status line keeps it
        ScriptCheck script;
        char stopped = 0;   // the game before, the map played from here, stopped on its script (script_check.cpp)
        std::string stopped_line;
        const bool stopped_before = script_error_take(stopped, stopped_line);
        if (script_check_held(script))
            edit_message_line(ui_printf(ui_format("MsgScriptHeld", "The map's script does not compile - the map is open without it, "
                                                                   "fix the script before running the map: %s"),
                                        script.line.c_str()));
        else if (stopped_before && stopped == 'r')
            edit_message_line(ui_printf(ui_format("MsgScriptStopped", "The map's script stopped on an error when it was played, the game "
                                                                      "started again: %s"),
                                        stopped_line.c_str()));
        // the old folder of a map renamed, moved or deleted (Rename or delete, Save under a new name): its files
        // are not in use now - deleted for good after a rename or a move (the map is whole in its new
        // folder), to the Recycle Bin after Delete the map
        if (!g_remove_after_load.empty() && lower_path(folder_of(game_path(map))) != lower_path("maps\\" + g_remove_after_load)) {
            const std::string folder = g_remove_after_load;
            g_remove_after_load.clear();
            std::string error;
            if (g_removal != Removal::Bin) {
                const std::string now = game_path(map);
                std::string left;
                if (custom_map_delete(folder, left)) {
                    std::string said =
                        g_removal == Removal::Moved
                            ? ui_printf(ui_format("MsgSavedMoved", "saved as %s, the old folder maps\\%s is removed"), now.c_str(), folder.c_str())
                            : ui_printf(ui_format("MsgRenamed", "renamed: %s, the old folder maps\\%s is removed"), now.c_str(), folder.c_str());
                    // a match map under its new name: in HOST GAME's list, or why not (a name with a space ...)
                    const std::string match_note = match_map_save_note(now);
                    if (!match_note.empty()) {
                        patch::log("editor: %s - %s", now.c_str(), match_note.c_str());
                        const std::string compile_note = match_script_note(now);   // said first
                        said += " - " + (compile_note.empty() ? match_note : compile_note + " - " + match_note);
                    }
                    edit_message_line(said);
                } else {
                    // the new map is whole and open; what is left of the old folder is said, where it is
                    error = ui_printf(ui_format("RemoveLeft", "The map is in %s now, but its old folder maps\\%s could not be removed "
                                                              "completely (is a file of it open?). Left there: %s"),
                                      folder_of(now).c_str(), folder.c_str(), left.c_str());
                    edit_message_line(error);
                    HWND window = asks() ? *reinterpret_cast<HWND*>(world + WORLD_HWND) : nullptr;
                    if (window) {
                        DialogScope scope;
                        ui_message_box(window, error.c_str(), ui_text("FilesTitle", "Rename or delete the map"), MB_OK | MB_ICONWARNING);
                    }
                }
            } else if (custom_map_remove(folder, error)) {
                edit_message_line(ui_printf(ui_format("MsgRemoved", "maps\\%s went to the Recycle Bin"), folder.c_str()));
            } else if (asks()) {
                if (HWND window = *reinterpret_cast<HWND*>(world + WORLD_HWND)) {
                    DialogScope scope;
                    ui_message_box(window, error.c_str(), ui_text("FilesTitle", "Rename or delete the map"), MB_OK | MB_ICONWARNING);
                }
            }
        }
        if (g_input_dropped) {
            patch::log("editor: %u keys and clicks while the level changed - not taken (they would have gone to the level left)",
                       g_input_dropped);
            g_input_dropped = 0;
        }
        if (!g_move_back.empty()) {   // Save under a new name: the moved map held - the view, history, selection as they were
            const bool moved = lower_path(game_path(map)) == lower_path(g_move_back);
            g_move_back.clear();
            patch::log("editor: the move - %s held %llu ms after its load was asked", moved ? "the moved map" : "another map",
                       static_cast<unsigned long long>(GetTickCount64() - g_move_asked));
            if (moved) {
                if (graphics()) {
                    const float* screen = reinterpret_cast<const float*>(static_cast<uint8_t*>(graphics()) + 0x20c);
                    reinterpret_cast<SetPosition_t>(SET_POSITION)(world, nullptr, g_run_view_x + screen[0] / 2, g_run_view_y + screen[1] / 2, 0);
                }
                if (g_run_zoom > 0) zoom_editor_restore(g_run_zoom, g_run_zoom_x, g_run_zoom_y);   // after the next frame
                g_run_zoom = 0;
                edit_restore_history();
                edit_restore_selection();
            } else {
                edit_drop_kept();
            }
        }
        if (g_run_back) {   // back from Run the level: the view and the chosen object as they were
            g_run_back = false;
            if (graphics()) {
                const float* screen = reinterpret_cast<const float*>(static_cast<uint8_t*>(graphics()) + 0x20c);
                reinterpret_cast<SetPosition_t>(SET_POSITION)(world, nullptr, g_run_view_x + screen[0] / 2, g_run_view_y + screen[1] / 2, 0);
            }
            if (g_run_zoom > 0) zoom_editor_restore(g_run_zoom, g_run_zoom_x, g_run_zoom_y);   // after the next frame
            g_run_zoom = 0;
            edit_restore_history();
            edit_restore_selection();
            if (!g_run_origin.empty()) {   // the copy held again: the editor on the original map, its edits not saved
                g_current = g_run_origin;
                if (g_run_dirty) edit_touch();
                patch::log("editor: %s held again for %s%s", g_run_map.c_str(), g_run_origin.c_str(), g_run_dirty ? " (not saved)" : "");
            }
            // the edits of the copy were to be saved while it ran (the game ending): saved now
            HWND window = *reinterpret_cast<HWND*>(world + WORLD_HWND);
            if (g_save_on_back && window) PostMessageA(window, WM_SAVE_AFTER_RUN, g_close_on_back, 0);
            g_save_on_back = false;
            // the run left by the Esc menu's way to the main menu: the editor goes there too, as File > Back to the menu
            if (g_menu_after_run && window) {
                patch::log("editor: the run left for the main menu - File > Back to the menu");
                PostMessageA(window, WM_COMMAND, ID_BACK, 0);
            } else {
                g_menu_after_run = false;
            }
        } else {
            g_run_origin.clear();
            // the start's new map fills the view from its top-left corner (a new map's first view
            // would show it 300 px into the void around it)
            if (auto_folder(folder_of(game_path(map))) && graphics()) {
                const float* screen = reinterpret_cast<const float*>(static_cast<uint8_t*>(graphics()) + 0x20c);
                reinterpret_cast<SetPosition_t>(SET_POSITION)(world, nullptr, screen[0] / 2, screen[1] / 2, 0);
                patch::log("editor: the view at %.0f,%.0f", *reinterpret_cast<float*>(world + 0x44), *reinterpret_cast<float*>(world + 0x48));
            }
        }
    } else if (g_enabled && !g_running && g_run_back) {
        // the way back loaded a level the editor does not hold (the run's copy gone: the main menu came instead): the run's
        // state goes, or the next map held would be taken for the copy held again - under the run's map's name (525)
        patch::log("editor: back from the run to %s, a level not held - the run's state dropped", map ? map : "(none)");
        g_run_back = false;
        g_run_origin.clear();
        g_save_on_back = g_close_on_back = g_menu_after_run = false;
    }
}

// editor_mission_panel.cpp: a Windows dialog over the game (the long texts' box of Mission settings), shown by
// `show` with the game's window as its owner, as File's dialogs are (GDI mode, the cursor shown).
bool editor_dialog(const std::function<bool(HWND)>& show) {
    uint8_t* w = world();
    HWND window = w ? *reinterpret_cast<HWND*>(w + WORLD_HWND) : nullptr;
    if (!window) return false;
    DialogScope scope;
    return show(window);
}

// editor_edit.cpp: the bar's Mission settings entry.
void editor_mission_settings() {
    uint8_t* w = world();
    if (HWND window = w ? *reinterpret_cast<HWND*>(w + WORLD_HWND) : nullptr) handle_command(window, ID_MISSION);
}

// editor_mission.cpp: the editor's new map, not saved yet (its folder is the scratch one), and the
// title it has until then (ASCII capitals: the custom maps page's and the script's).
bool editor_unsaved_map(const std::string& map) { return auto_folder(folder_of(game_path(map))); }
std::string editor_new_map_title() { return ui_text("NewMapTitle", "NEW MAP"); }

// mouse_pan.cpp pans a held level although it is paused.
bool editor_level_held() { return g_held; }
std::string editor_map_file() { return current_map(); }   // map_picture.cpp: the picture's name

// editor_edit.cpp, from inside the scene's drawing: SAVE A MAP PICTURE ended - its box shown after the frame (saved: ile
// the picture's full path, w x h its size; else ile why). A second picture before the box replaces its text.
void editor_map_picture_box(uint8_t* world, bool saved, const std::string& file, int w, int h) {
    g_picture_box = saved ? ui_printf(ui_format("MsgMapPictureBoxSaved", "The map's picture is saved:\n%s\n\n%d x %d px"), file.c_str(), w, h)
                          : ui_printf(ui_format("MsgMapPictureBoxFailed", "The map's picture is not saved:\n%s"), file.c_str());
    HWND window = world ? *reinterpret_cast<HWND*>(world + WORLD_HWND) : nullptr;
    if (window) PostMessageA(window, WM_MAP_PICTURE_BOX, 0, 0);
}

// script_safety.cpp: while the quick test runs a copy in maps\_run\, the map it is a copy of (a game path), whose folder
// is its own too (its high scores, its files); "" otherwise.
std::string editor_run_source() { return g_enabled && g_running ? g_run_origin : std::string(); }

// restart.cpp: the Esc menu's BACK TO THE EDITOR while the level runs inside the editor's own game
// (Run the level) holds the level again, as Ctrl+R does.
bool editor_level_running() { return g_enabled && g_running; }
// Mission settings' TEST AT (568): the level Run the level plays at - 0 the player's (the menu's, as the game reads it),
// 1 EASY, 2 NORMAL, 3 HARD. This editor's alone, for this session: never in the map, never in the registry.
int g_test_level = 0;
int editor_test_level_choice() { return g_test_level; }
void editor_set_test_level(int level) { g_test_level = level >= 1 && level <= 3 ? level : 0; }
// script_safety.cpp: the level GetDifficulty() gets while the level runs inside the editor (its GetReg of the player's
// d<n>), 0 when it reads the player's own
int editor_test_level() { return editor_level_running() ? g_test_level : 0; }
// ... and its ABORT GAME page's YES, BACK TO THE MAIN MENU (MainMenuAfterRun(), 230): the menu.map it loads holds
// the level again as before, then the editor goes to the main menu (editor_level_loaded)
void editor_main_menu_after_run() {
    if (!editor_level_running()) return;
    g_menu_after_run = true;
    patch::log("editor: the run leaves for the main menu (Esc menu)");
}
void editor_hold_level() {
    uint8_t* w = world();
    if (!editor_level_running() || !w) return;
    stop_running();
}

// Install after screen scaling: the RegisterClassA chain is editor -> screen scaling -> test
// mode -> the game, so the menu commands are seen first.
void install_editor() {
    if (!patch::take_switch("--editor", "-editor")) return;
    char value[8] = {};
    g_test = GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1';
    g_test_ask = GetEnvironmentVariableA("LOCOFIX_TEST_ASK", value, sizeof value) && value[0] == '1';
    if (g_test) PanelRows::record = true;   // the panels' rows for the H, G and T steps (test_game.ps1)
#if LOCOFIX_SAVE_TEST
    patch::log("editor: THE SAVE TEST BUILD (LOCOFIX_SAVE_TEST) - LOCOFIX_FAIL, LOCOFIX_NO_BOUND and LOCOFIX_VID_COMPARE are read");
#endif

    const uint8_t read_flags[] = {0x8B, 0x91, 0x20, 0x02, 0x00, 0x00};   // mov edx,[ecx+0x220]
    const uint8_t menu_name[] = {0x25, 0xE8, 0xB7, 0x47, 0x00};           // and eax,0x47b7e8
    if (!patch::check(READ_SETTINGS_FLAGS, read_flags, sizeof read_flags) ||
        !patch::check(MENU_NAME, menu_name, sizeof menu_name)) {
        patch::log("skipped editor mode: unexpected bytes");
        return;
    }
    const uint8_t pause[] = {0x8A, 0x51, 0x04, 0xB8, 0x10, 0x00, 0x00, 0x00};   // World_Pause: mov dl,[ecx+4] / mov eax,0x10
    const uint8_t resume[] = {0xF6, 0x41, 0x04, 0x10};                         // World_Resume: test byte [ecx+4],0x10
    if (!patch::check(WORLD_PAUSE, pause, sizeof pause) || !patch::check(WORLD_RESUME, resume, sizeof resume)) {
        patch::log("skipped editor mode: unexpected bytes");
        return;
    }
    g_enabled = true;
    const uint8_t flags = *reinterpret_cast<uint8_t*>(G_SETTINGS_FLAGS) | 1;
    patch::write(G_SETTINGS_FLAGS, &flags, 1);
    g_register_class = *reinterpret_cast<RegisterClassA_t*>(IAT_RegisterClassA);
    void* hook_fn = reinterpret_cast<void*>(&RegisterClassA_editor);
    patch::write(IAT_RegisterClassA, &hook_fn, sizeof hook_fn);
    install_editor_edit();
    patch::log("editor mode: on%s", g_test ? " (test commands by WM_COPYDATA)" : "");
}
