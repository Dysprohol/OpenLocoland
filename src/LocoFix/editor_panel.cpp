// The editor's Help and Menu buttons and their panels (editor mode, editor_edit.cpp draws the bar).
//
// The two round sockets at the left end of the bar, where the game puts its pause button (VID 498,
// 25 px) and its "up to the menu" button (VID 499, 38 px) - at x = the bar's middle - 274 and - 236,
// y = the view's bottom - 19 and - 24, as Player_ShowStateBar puts them - hold the editor's buttons:
// VID 942, "?" (help), and VID 943, three bars (menu), made from those two by build.py
// (patch_data.make_editor_buttons; frame 0 dark, 1 lit - lit under the mouse and while its panel
// is open). F1 opens the help too.
//
// A panel looks like the game's own menu pages and is drawn with their pictures over the held
// level (the scripts are off there): the in-game menu device (VID 466, 1024 x 768) in the middle of
// the view, in it the picture with the button bar (VID 486 for Help, 484 for Menu) where the menu
// script puts its pictures (22 px right of the device's middle, 18 up), the title in the menu
// titles' font (VID 3), the text in the menu font (VID 2, ESC 7 / ESC 2 switch to the lit one, VID
// 7, and back, as in maps\menu41.txt), the page arrows (VIDs 475 / 476) and the start button (VID
// 477) with "back to the map". Help shows the pages of maps\editor_help\edithelp.lst (edithelp1.txt ... - the
// chosen language pack's copies: the files are opened through the game's own CreateFileA import,
// which language.cpp redirects). It opens on its contents: the categories of the list's second
// column down the left, the pages of the one under the mouse on the right (a lamp and the page's
// first line), a click opens a page; a page has its category for the title, CONTENTS and its number
// above it, and Esc, the right button or CONTENTS go back to the contents. Typing searches the pages
// (the help's search below: the same field and magnifier as the palette's). Menu has a row per command - the lamp of the custom maps page (VID
// 472) and the text - and a click sends the command of the window's menu (WM_COMMAND), so it does
// what File, Edit and Options do: New, Load, Save, Mission settings, Map size, Play the map, Undo,
// Redo, Run the level, Back to the menu, Exit. The panel is modal: Esc, the right button or "back
// to the map" close it; Left / Right, Page Up / Down, the wheel and the arrows turn the help's pages
// (the contents before the first).
//
// The palette (the bar's "All objects", key 7) is a panel of the same kind with every object kind
// the missions use (game/editor/palette.tsv, the game's copy editor\palette.tsv with each one's
// icon in VID 944 and a unit's state from the missions - patch_data.make_editor_palette): the
// groups down the left (meadow, forest, desert, ice, volcanic, swamp, park, pirates, city, industry,
// railway, flags and crates, wrecks, units and creatures, effects, others; each object in one of them -
// the Decals tool's list of every decal, GroupDecals, is not shown as a group) in a list that scrolls,
// the frame's green tube its gauge, a page of 12 icons on the right, the name of the one under the mouse
// below them, the army row across the bottom, the page arrows when a group has more; typing searches the
// palette by VID or name (the palette's search: its field under the window, the magnifier in the frame's
// round socket - DEVELOPERS.md "The palette's window"). A click on an icon
// picks the object - the bar's entry places it, in the army the palette gives it - and closes the
// panel. Opened for the Arrivals panel's train (panel_open_vehicles_for_train), the Vehicles
// palette adds the car picked to it and goes back there.
//
// The Arrivals panel (the bar's entry 0) and a factory's panel are drawn and clicked by
// editor_arrivals.cpp and editor_factory.cpp in this frame; Ctrl+Z / Ctrl+Y reach the editor's
// history while one is open.
//
// Every panel has the same seven buttons in the round sockets down the device's left side, where the
// game's pause menu has its own: Mission settings, Undo, Options (off), Help, the army, Back to the menu,
// Back to the map ("the frame's sockets" below; DEVELOPERS.md "The frame's sockets").
#include "patch.h"
#include "editor_kinds.h"
#include "editor_text.h"
#include "mods.h"
#include "type_list.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>

// below: an object's icon, a mod's too, and its frame of VID 944
bool palette_draw_icon(int nvid, float x, float y, int step);
int palette_icon(int nvid);
// editor_edit.cpp: drawing in front of the scene, the view and the bar
void edit_draw_picture(int nvid, int frame, float x, float y, int step);
float edit_draw_text(int font, float x, float y, const char* text, int step);
void edit_texts_flush();   // the queued pictures and texts of the panel under one lock
bool edit_font_size(int font, float& w, float& h);
void edit_view_box(float& l, float& t, float& r, float& b);
void edit_bar_box(float& l, float& t, float& r, float& b);
void edit_pick_object(int nvid, int army, int look = -1);   // look: a kind's first (editor_kinds.h), -1 none
int edit_vid_looks(int nvid);   // editor_edit.cpp: a VID's number of looks (nDir), 0 when it has none
// editor_arrivals.cpp: the Arrivals panel
void arrivals_draw(POINT mouse);
bool arrivals_click(POINT mouse);
bool arrivals_release(POINT mouse);
bool arrivals_wheel(POINT mouse, int by);   // the held [+ CAR]'s strip (582)
void arrivals_add_car(int nvid);
bool arrivals_back();   // a step back inside the panel (an arrival -> the list); false at the list
bool arrivals_has_back();
int arrivals_army();   // the chosen arrival's WHO on its screen, -2 elsewhere (the frame's army socket)
void arrivals_step_army();
// editor_factory.cpp: a factory's panel
void factory_draw(POINT mouse);
void factory_draw_after();   // its Direct3D line, after the panel's texts are written
bool factory_click(POINT mouse);
bool factory_release(POINT mouse);
void factory_add_car(int nvid);
bool factory_back();   // the templates -> the queue; false at the queue
bool factory_has_back();
void factory_open(void* factory);
void factory_list_arrows(bool& previous, bool& next);   // the build list's pages (582): which arrows it has now
std::string factory_list_mark();                        // ... and its mark, "" while it fits (639)
void factory_list_turn(int by);
bool factory_wheel(POINT mouse, int by);                // the wheel over the build list's cells
// editor_mission_panel.cpp: the Mission settings window
void mission_panel_open();
void edit_put_tool_down();   // editor_edit.cpp: the placing tool put down (Select)
void mission_panel_draw(POINT mouse);
bool mission_panel_message(UINT m, WPARAM w, POINT mouse);   // true when the window took it
bool mission_panel_typing();   // a line typed or the search in use
bool edit_ctrl_down();   // editor_edit.cpp: Ctrl held, as the editor knows it
void mission_panel_closed();   // the window closed (not stepped aside for a pick)
void mission_panel_reset();
const char* mission_panel_tip(POINT mouse);
const char* mission_panel_help_file();   // the help page of the window's page (WIN CONDITIONS: 45)
bool edit_arrival_picking();   // editor_edit.cpp: a point for the Arrivals panel is being picked
void edit_fill(float l, float t, float r, float b, uint32_t argb);
bool edit_escape();            // editor_edit.cpp: Esc ends what is under way there (true when it did)
bool editor_level_held();      // editor.cpp
bool edit_hints_on();           // editor_edit.cpp: the hints under the cursor (the Menu panel turns them off and on)
bool edit_check_on();           // editor_edit.cpp: Check the track goes through its list - J, also over a panel
void edit_check_step(int by);
void edit_set_hints(bool on);
bool edit_wheel_swapped();      // editor_edit.cpp: the wheel over the map the other way round (the Menu panel's WHEEL line)
void edit_set_wheel_swapped(bool on);
bool edit_can_undo();           // editor_edit.cpp: the history has a step to undo
int mission_player_side();      // editor_mission.cpp: the colour the player took (0 the game's, 1-3)
std::string language_code();    // language.cpp: the chosen pack's code ("en" without packs)
unsigned language_codepage();   // and its code page
void edit_message_line(const std::string& text);   // editor_edit.cpp: the status line's message

namespace {

constexpr uintptr_t IAT_CreateFileA = 0x4750f8;   // language.cpp redirects it to the chosen pack
constexpr int VID_HELP_BUTTON = 942, VID_MENU_BUTTON = 943;
constexpr int VID_DEVICE = 466, VID_HELP_PICTURE = 486, VID_MENU_PICTURE = 484;
constexpr int VID_PREVIOUS = 475, VID_NEXT = 476, VID_START = 477, VID_LAMP = 472;
constexpr int FONT_TITLE = 3, FONT_TEXT = 2, FONT_LIT = 7;
constexpr float HELP_X = -274, HELP_Y = -19, HELP_R = 12;    // from the bar's middle and the view's bottom
constexpr float MENU_X = -236, MENU_Y = -24, MENU_R = 19;
constexpr float PICTURE_DX = 22, PICTURE_DY = -18;           // the picture from the device's middle
constexpr float TITLE_X = -182, TITLE_Y = -101, TEXT_X = -175, TEXT_Y = -70;   // from the picture's middle
constexpr float BUTTONS_Y = 131, PREVIOUS_X = -151, NEXT_X = 152;
constexpr float ARROW_W = 63, START_W = 234, BUTTON_H = 22;
constexpr float ROW_Y = -57, ROW_DY = 20, LEFT_X = -168, RIGHT_X = 10, LAMP_TEXT = 16;
constexpr float MENU_GAP = 10, MENU_RIGHT = 182;   // the Menu panel: from a left text to a right lamp; its texts' right end
// the help's contents (rows of two lines, a category's name GROUP_W wide), the strip above the title
// (a page's CONTENTS and its number), the text's right end
constexpr float CONTENTS_Y = -57, CONTENTS_DY = 30, GROUP_W = 125, PAGE_LAMP_X = -32, TEXT_RIGHT = 177;
constexpr float STRIP_X = -168, STRIP_Y = -132;
constexpr float BAND_RIGHT = 186;   // a list's band in the strip ends where the factory's rows end (639)
constexpr int STEP = 10;   // in front of the bar (its parts are steps 0-4)

// the window menu's commands (editor.cpp)
constexpr int ID_LOAD = 40001, ID_SAVE = 40002, ID_EXIT = 40004, ID_RUN = 40010, ID_BACK = 40011, ID_PLAY = 40012,
              ID_MISSION = 40013, ID_NEW = 40014, ID_RESIZE = 40015, ID_EXPORT = 40016, ID_IMPORT = 40017, ID_FILES = 40018, ID_UNDO = 40030,
              ID_REDO = 40031, ID_CHECK_TRACK = 40037, ID_MIRROR = 40038, ID_MAP_PICTURE = 40081, ID_GROUND_PICTURES = 40019;

using CreateFileA_t = HANDLE(WINAPI*)(LPCSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);

struct Command {
    const char* key;
    const char* english;
    int id;
};
// two columns: nine of the file (the ground's pictures, changes.md 506: its import and export), then nine of playing,
// editing (Check the track, issue #7; the mirror; the map's picture, 2026-12-19: the ninth row brought the rows 20 px
// apart, from 23) and leaving
const Command COMMANDS[] = {
    {"PanelNew", "NEW MAP", ID_NEW},          {"PanelLoad", "LOAD MAP", ID_LOAD},
    {"PanelSave", "SAVE MAP", ID_SAVE},       {"PanelExport", "EXPORT MAP", ID_EXPORT},
    {"PanelImport", "IMPORT MAP", ID_IMPORT}, {"PanelFiles", "RENAME OR DELETE", ID_FILES},
    {"PanelMission", "MISSION SETTINGS", ID_MISSION}, {"PanelMapSize", "MAP SIZE", ID_RESIZE},
    {"PanelGroundPictures", "GROUND PICTURES", ID_GROUND_PICTURES},
    {"PanelPlay", "PLAY THE SAVED MAP", ID_PLAY}, {"PanelUndo", "UNDO", ID_UNDO},
    {"PanelRedo", "REDO", ID_REDO},           {"PanelCheckTrack", "CHECK THE TRACK", ID_CHECK_TRACK},
    {"PanelMirror", "MIRROR THE SELECTED", ID_MIRROR}, {"PanelMapPicture", "SAVE A MAP PICTURE", ID_MAP_PICTURE},
    {"PanelRun", "QUICK TEST, NO SAVE", ID_RUN},
    {"PanelBack", "BACK TO THE MENU", ID_BACK}, {"PanelExit", "EXIT THE GAME", ID_EXIT},
};
constexpr int COMMAND_COUNT = sizeof COMMANDS / sizeof COMMANDS[0];
constexpr int ROWS = 9;   // the left column's; the right one has the rest (row_place)

enum class Panel { None, Help, Menu, Palette, Arrivals, Factory, Mission };
Panel g_panel = Panel::None;
// the Vehicles palette adds a car to the train of this panel (Arrivals, Factory) and goes back there
Panel g_for_train = Panel::None;
int g_page = -1;                                 // -1: the contents
std::vector<std::vector<std::string>> g_pages;   // the help's pages, their lines (CP1250)
struct HelpGroup {
    std::string key, english;   // its [Editor] key and the English name
};
std::vector<HelpGroup> g_help_groups;   // in the order of their first pages
std::vector<int> g_page_group;          // each page's
std::vector<std::string> g_page_files;  // each page's file as the list names it (maps\editor_help\edithelp8.txt)
std::vector<std::vector<std::string>> g_pages_en;   // each page in English where the pack's differs (the search), else empty
int g_help_group = 0;                   // the one whose pages the contents shows

// ---- the help's pages ----

// A game file as the game reads it - the chosen pack's copy where it has one -, or with `pack` false the game
// folder's own (the English that every pack falls back to: LocoFix's own CreateFileA is not redirected).
std::string read_text(const std::string& path, bool pack = true) {
    const auto open = pack ? *reinterpret_cast<CreateFileA_t*>(IAT_CreateFileA) : &CreateFileA;
    HANDLE f = open(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return "";
    std::string data(GetFileSize(f, nullptr), '\0');
    DWORD got = 0;
    if (data.empty() || !ReadFile(f, &data[0], static_cast<DWORD>(data.size()), &got, nullptr)) got = 0;
    CloseHandle(f);
    data.resize(got);
    return data;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    size_t a = 0;
    while (a <= text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
        a = b + 1;
    }
    return lines;
}

std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> out;
    size_t a = 0;
    while (true) {
        const size_t b = line.find('\t', a);
        out.push_back(line.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (b == std::string::npos) break;
        a = b + 1;
    }
    return out;
}

// maps\editor_help\edithelp.lst (the help pages' own folder since 501; loose in maps\ before): a line per page - its file, the [Editor] key of its category and the category's
// English name, tab-separated; a page without them is in the category of the page before.
void load_pages() {
    if (!g_pages.empty()) return;
    for (const std::string& line : lines_of(read_text("maps\\editor_help\\edithelp.lst"))) {
        const std::vector<std::string> f = fields(line);
        if (f[0].empty()) continue;
        g_pages.push_back(lines_of(read_text(f[0])));
        g_page_files.push_back(f[0]);
        if (f.size() > 1 && !f[1].empty()) {
            const auto same = [&](const HelpGroup& g) { return g.key == f[1]; };
            const auto at = std::find_if(g_help_groups.begin(), g_help_groups.end(), same);
            if (at == g_help_groups.end()) g_help_groups.push_back({f[1], f.size() > 2 ? f[2] : f[1]});
            g_page_group.push_back(static_cast<int>(std::find_if(g_help_groups.begin(), g_help_groups.end(), same) -
                                                    g_help_groups.begin()));
        } else {
            g_page_group.push_back(g_page_group.empty() ? -1 : g_page_group.back());
        }
    }
    if (g_pages.empty()) {
        g_pages.push_back({ui_text("HelpMissing", "NO HELP PAGES (MAPS\\EDITOR_HELP)")});
        g_page_group.push_back(-1);
        g_page_files.push_back("");
    }
    if (std::find(g_page_group.begin(), g_page_group.end(), -1) != g_page_group.end()) {   // the first pages had none
        g_help_groups.insert(g_help_groups.begin(), {"HelpHeader", "EDITOR HELP"});
        for (int& g : g_page_group) ++g;
    }
    for (size_t i = 0; i < g_pages.size(); ++i) {   // the English pages too, for the search (none in English itself)
        std::vector<std::string> en;
        if (language_code() != "en" && !g_page_files[i].empty()) en = lines_of(read_text(g_page_files[i], false));
        g_pages_en.push_back(en == g_pages[i] || (en.size() == 1 && en[0].empty()) ? std::vector<std::string>() : en);
    }
    patch::log("panel: %u help pages in %u categories", static_cast<unsigned>(g_pages.size()),
               static_cast<unsigned>(g_help_groups.size()));
}

const char* group_name(int group) {
    if (group < 0 || group >= static_cast<int>(g_help_groups.size())) return "";
    return ui_text(g_help_groups[group].key.c_str(), g_help_groups[group].english.c_str());
}

std::vector<int> group_pages(int group) {
    std::vector<int> out;
    for (int i = 0; i < static_cast<int>(g_page_group.size()); ++i)
        if (g_page_group[i] == group) out.push_back(i);
    return out;
}

// A line of a page without its font switches (ESC and the font's number).
std::string plain(const std::string& line) {
    std::string out;
    for (size_t i = 0; i < line.size(); ++i)
        if (line[i] == 0x1b) ++i;
        else out += line[i];
    return out;
}

// A page's title for the contents: its first line without the font switches.
std::string page_title(int page) { return g_pages[page].empty() ? std::string() : plain(g_pages[page][0]); }

// ---- the help's search ----
//
// Typed while the help is open, as in the palette (letters, digits, a space; Backspace takes one back; the
// same field under the window and the magnifier in the frame's socket): the pages that have every word typed -
// in their title or their text, any case, a letter with or without its accent - in the language shown or in
// English (the game folder's pages, which every pack falls back to), listed by their titles in place of the
// contents, the best first, each with the line that matched (its words lit). A title that has the words counts
// most, then the words together as typed, then how often they come. Enter (the first, or the one chosen with
// Up / Down) or a click opens the page with the words found lit and underlined; Esc or the right button there
// go back to the list, Esc on the list clears the search, CONTENTS goes to the contents.
constexpr size_t HELP_SEARCH_MAX = 24;
std::string g_help_search;
bool g_help_search_on = false;   // the magnifier or the field clicked: the field waits for a key
int g_found_page = 0;            // the list's page (FOUND_ROWS a page)
int g_found_pick = 0;            // the result Enter opens (Up / Down)
constexpr int FOUND_ROWS = 6;

struct HelpFound {
    int page;
    int score;
    std::string line;   // the line that matched, without its font switches
};

// Code page `cp`'s bytes as the search compares them: lower case, without their accents (FoldStringW's
// composite form: a with ogonek is a, c with caron c, Cyrillic yo ye), the Polish l with stroke as l.
const wchar_t* fold_table(unsigned cp) {
    static std::map<unsigned, std::wstring> tables;
    std::wstring& t = tables[cp];
    if (t.empty()) {
        t.resize(256);
        for (int b = 0; b < 256; ++b) {
            const char c = static_cast<char>(b);
            wchar_t w = 0;
            if (MultiByteToWideChar(cp, 0, &c, 1, &w, 1) != 1) w = static_cast<wchar_t>(b);
            CharLowerBuffW(&w, 1);
            wchar_t base[4] = {};
            if (FoldStringW(MAP_COMPOSITE, &w, 1, base, 4) > 0) w = base[0];
            if (w == 0x142) w = L'l';
            t[b] = w;
        }
    }
    return t.c_str();
}

// `s` (bytes of code page `cp`) folded, a character for a byte.
std::wstring folded(const std::string& s, unsigned cp) {
    const wchar_t* t = fold_table(cp);
    std::wstring out(s.size(), L' ');
    for (size_t i = 0; i < s.size(); ++i) out[i] = t[static_cast<unsigned char>(s[i])];
    return out;
}

// The words typed, folded: the keys type in the system's code page (an ANSI window's WM_CHAR).
std::vector<std::wstring> help_search_words() {
    std::vector<std::wstring> words;
    const std::wstring q = folded(g_help_search, GetACP());
    for (size_t a = 0; a < q.size();) {
        size_t b = q.find(L' ', a);
        if (b == std::wstring::npos) b = q.size();
        if (b > a) words.push_back(q.substr(a, b - a));
        a = b + 1;
    }
    return words;
}

int count_in(const std::wstring& text, const std::wstring& what) {
    int n = 0;
    for (size_t at = text.find(what); at != std::wstring::npos; at = text.find(what, at + what.size())) ++n;
    return n;
}

// How well a page (its lines, the title first, bytes of code page `cp`) holds `words`: 0 when a word is
// missing; `best` gets its line that holds the most of them (the words together first).
int page_score(const std::vector<std::string>& lines, unsigned cp, const std::vector<std::wstring>& words, std::string& best) {
    if (lines.empty() || words.empty()) return 0;
    std::wstring phrase;
    for (const std::wstring& w : words) phrase += (phrase.empty() ? L"" : L" ") + w;
    const std::wstring title = folded(plain(lines[0]), cp);
    std::vector<std::wstring> text_lines;
    std::wstring text;   // the lines joined: words broken over two lines are found together
    for (size_t i = 1; i < lines.size(); ++i) {
        text_lines.push_back(folded(plain(lines[i]), cp));
        text += text_lines.back() + L' ';
    }
    int score = 0;
    for (const std::wstring& w : words) {
        const int in_title = count_in(title, w), in_text = count_in(text, w);
        if (!in_title && !in_text) return 0;
        score += (in_title ? 200 : 0) + 10 * (std::min)(in_text, 6);
    }
    if (words.size() > 1) score += (title.find(phrase) != std::wstring::npos ? 1000 : 0) + 60 * (std::min)(count_in(text, phrase), 3);
    int most = 0;
    best.clear();
    for (size_t i = 0; i < text_lines.size(); ++i) {
        int s = words.size() > 1 && text_lines[i].find(phrase) != std::wstring::npos ? 100 : 0;
        for (const std::wstring& w : words) s += text_lines[i].find(w) != std::wstring::npos ? 10 : 0;
        if (s > most) {
            most = s;
            best = plain(lines[i + 1]);
        }
    }
    for (size_t i = 1; best.empty() && i < lines.size(); ++i) best = plain(lines[i]);   // the title alone matched
    return score;
}

// What the search finds, the best first (a page's own language before its English).
const std::vector<HelpFound>& help_found() {
    static std::string searched;
    static std::vector<HelpFound> found;
    static size_t pages = 0;
    if (searched == g_help_search && pages == g_pages.size()) return found;
    searched = g_help_search;
    pages = g_pages.size();
    found.clear();
    const std::vector<std::wstring> words = help_search_words();
    for (int p = 0; p < static_cast<int>(g_pages.size()) && !words.empty(); ++p) {
        std::string line;
        int score = page_score(g_pages[p], language_codepage(), words, line);
        if (!score && p < static_cast<int>(g_pages_en.size())) score = (page_score(g_pages_en[p], 1252, words, line) + 1) / 2;
        if (score > 0) found.push_back({p, score, line});
    }
    std::stable_sort(found.begin(), found.end(), [](const HelpFound& a, const HelpFound& b) { return a.score > b.score; });
    return found;
}

int found_pages() { return (std::max)(1, (static_cast<int>(help_found().size()) + FOUND_ROWS - 1) / FOUND_ROWS); }
bool help_searching() { return !g_help_search.empty(); }

// `text` in lines of at most `width` characters, broken at spaces.
std::vector<std::string> wrap(const std::string& text, size_t width) {
    std::vector<std::string> out;
    std::string line;
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find(' ', a);
        if (b == std::string::npos) b = text.size();
        std::string word = text.substr(a, b - a);
        a = b + 1;
        if (word.empty()) continue;
        if (!line.empty() && line.size() + 1 + word.size() > width) {
            out.push_back(line);
            line.clear();
        }
        while (word.size() > width) {   // a word longer than a line: cut
            out.push_back(word.substr(0, width));
            word.erase(0, width);
        }
        line += (line.empty() ? "" : " ") + word;
    }
    if (!line.empty() || out.empty()) out.push_back(line);
    return out;
}

// `text` in at most `lines` lines of `width` (wrap); a text that needs more ends its last line in "..." after its
// last whole word that leaves room for it (a comma or colon before the cut dropped), so a cut title never reads as
// a whole one ("TURNING: R, E AND" was the title "TURNING: R, E AND T" cut at a word).
std::vector<std::string> wrap_cut(const std::string& text, size_t width, int lines) {
    std::vector<std::string> out = wrap(text, width);
    if (lines < 1 || static_cast<int>(out.size()) <= lines || width < 4) return out;
    std::string rest;
    for (size_t i = lines - 1; i < out.size(); ++i) rest += (rest.empty() ? "" : " ") + out[i];
    out.resize(lines - 1);
    std::string last = wrap(rest, width - 3)[0];
    while (!last.empty() && (last.back() == ',' || last.back() == ':' || last.back() == ';' || last.back() == ' ' ||
                             last.back() == '-'))
        last.pop_back();
    out.push_back(last + "...");
    return out;
}

// ---- the palette's objects ----

struct PaletteObject {
    std::string group, key, english, items;
    int nvid = 0, army = 0, frame = -1, behave = 0;
    bool has_state = false;
    // one kind of a VID whose looks are two different things (editor_kinds.h): its looks in turning order, the VID's
    // number of looks they are of, whether they cover half a turn; empty: every look is the object
    std::vector<int> looks;
    int looks_of = 0;
    bool half_turn = false;
};
std::vector<PaletteObject> g_palette;
std::vector<std::string> g_all_groups;   // their keys, in the list's order
std::vector<std::string> g_groups;       // the ones shown: all but the vehicles' (GroupTrain...), or those
bool g_vehicles = false;                 // the palette of the Vehicles entry
const char VEHICLE_GROUP[] = "GroupTrain";
const char DECALS_GROUP[] = "GroupDecals";   // the Decals tool's list (editor_edit.cpp find_decals), no group of its own
bool g_strip_decals = false;                 // the strip above the bar shows that list ([ and ], choose_decal)

bool vehicle_group(const std::string& g) { return g.compare(0, sizeof VEHICLE_GROUP - 1, VEHICLE_GROUP) == 0; }
// the group chosen in each palette (0 All objects, 1 Vehicles): at first the one after FAVOURITES, as before them
int g_group_of[2] = {1, 1}, g_palette_page = 0;
const char FAVOURITES_GROUP[] = "GroupFavourites";   // the favourites' place in the lists (changes.md 492)
int& group_index() { return g_group_of[g_vehicles ? 1 : 0]; }
constexpr int VID_PALETTE_ICONS = 944, VID_FRAME = 456, PALETTE_COLUMNS = 4, PALETTE_ROWS = 3;
// The palette's window (from the picture's middle; its light inner field is about -182..186 by -84..114):
// the groups down the left, LIST_ROWS rows LIST_DY apart that scroll (the frame's green tube is their gauge),
// the icons on the right, under them the name of the one under the mouse (or the search's Enter), and across
// the bottom the army row. (Until 2026-11-30 the groups' rows came closer to fit, the long ones reached the
// army row's column and the search's Enter line was squeezed under the armies, against the button bar.)
constexpr float LIST_X = -179, LIST_Y = -80, LIST_DY = 13, LIST_RIGHT = -23;   // 19 characters (the Czech units' group)
constexpr int LIST_ROWS = 12;
constexpr float LIST_ARROW_X = -18;   // the middle of the list's small arrows, between it and the icons
constexpr float GRID_X = -12, GRID_Y = -80, CELL = 41;
constexpr float NAME_Y = GRID_Y + PALETTE_ROWS * CELL + 3, NAME_DY = 13, NAME_RIGHT = 182;   // 24 characters
// the army of what is placed next, across the bottom: ARMY: (and AS IN THE MISSIONS for All objects), then
// the four armies, on as many lines as the language needs (two at most: ARMY_RIGHT is 45 characters out)
constexpr float ARMY_X = LIST_X, ARMY_Y = 84, ARMY_DY = 14, ARMY_RIGHT = 182;
// On the device (from its middle): the green glass tube on the right, the group list's gauge - its inside;
// the round socket at the window's bottom right, the search's magnifier (VID 947); the search field under
// the window, a brass plate with a read-out (VID 946), its right end beside the socket.
constexpr float TUBE_L = 268, TUBE_R = 286, TUBE_T = -158, TUBE_B = 57;
constexpr float LENS_X = 257, LENS_Y = 136, LENS_R = 15;
constexpr float FIELD_X = 112, FIELD_Y = 162, FIELD_W = 252, FIELD_H = 25, FIELD_TEXT = 12;
constexpr int VID_SEARCH_FIELD = 946, VID_SEARCH_LENS = 947;
// the army chosen in each palette (0 All objects, 1 Vehicles); -1: the one the missions give it
// The army placed: ONE choice for everything the editor places with an army - both palettes, the bar's
// buildings, the bar's marker, A - so it never changes by itself when another tool is taken (the maintainer,
// 2026-12-03; until then the Vehicles palette kept a row of its own, OURS at the start, beside All objects').
// -1: as in the missions (each object the army the missions give it; the vehicles ours).
int g_palette_army = -1;
const char* const ARMY_KEYS[] = {"CtxOurs", "CtxEnemy", "CtxNeutral", "CtxPirates"};
const char* const ARMY_WORDS[] = {"OURS", "ENEMY", "NEUTRAL", "PIRATES"};

void load_palette() {
    if (!g_palette.empty()) return;
    bool header = true;
    for (const std::string& line : lines_of(read_text("editor\\palette.tsv"))) {
        if (line.empty() || line[0] == '#') continue;
        if (header) {   // group nvid army key english frame behave items
            header = false;
            continue;
        }
        const std::vector<std::string> f = fields(line);
        if (f.size() < 6) continue;
        PaletteObject o;
        o.group = f[0];
        o.nvid = std::atoi(f[1].c_str());
        o.army = std::atoi(f[2].c_str());
        o.key = f[3];
        o.english = f[4];
        o.frame = std::atoi(f[5].c_str());
        if (f.size() > 6 && !f[6].empty()) {
            o.behave = std::atoi(f[6].c_str());
            o.items = f.size() > 7 ? f[7] : "";
            o.has_state = true;
        }
        if (f.size() > 8 && !f[8].empty()) {   // "0,1,2,3/8h": a kind's looks (patch_data.py palette_looks)
            const size_t slash = f[8].find('/');
            for (size_t a = 0; slash != std::string::npos && a < slash;) {
                const size_t c = f[8].find(',', a);
                const size_t end = c == std::string::npos || c > slash ? slash : c;
                o.looks.push_back(std::atoi(f[8].substr(a, end - a).c_str()));
                a = end == slash ? slash : end + 1;
            }
            if (slash != std::string::npos) {
                o.looks_of = std::atoi(f[8].c_str() + slash + 1);
                o.half_turn = f[8].back() == 'h';
            }
            if (!o.looks_of) o.looks.clear();
        }
        if (std::find(g_all_groups.begin(), g_all_groups.end(), o.group) == g_all_groups.end())
            g_all_groups.push_back(o.group);
        g_palette.push_back(o);
    }
    // the object types of the mods in use (mods.cpp): their palette.tsv's group, else MODS, after the game's groups
    unsigned modded = 0;
    for (const ModPaletteObject& m : mods_palette()) {
        PaletteObject o;
        o.group = m.group;
        o.nvid = m.nvid;
        o.army = m.army;
        o.english = m.english;
        o.frame = -1;   // its icon is added to VID 944 as the game opens objects.res (palette_icon asks mods.cpp)
        if (std::find(g_all_groups.begin(), g_all_groups.end(), o.group) == g_all_groups.end()) g_all_groups.push_back(o.group);
        g_palette.push_back(o);
        ++modded;
    }
    patch::log("panel: palette of %u objects in %u groups (%u of mods)", static_cast<unsigned>(g_palette.size()),
               static_cast<unsigned>(g_all_groups.size()), modded);
}

extern "C" void reset_palette_cache() {
    g_palette.clear();
    g_all_groups.clear();
    g_groups.clear();
    load_palette();
}

// A kind's row in use: its VID has the number of looks the row is for (a mod's type of that VID with other looks is one
// object again: its first row stands for it, the others are not shown).
bool kinds_apply(const PaletteObject& o) { return !o.looks.empty() && edit_vid_looks(o.nvid) == o.looks_of; }
bool entry_shown(const PaletteObject& o) {
    if (o.looks.empty() || kinds_apply(o)) return true;
    for (const PaletteObject& p : g_palette)
        if (p.nvid == o.nvid) return &p == &o;   // the VID's first row
    return true;
}
// The first look of a row's kind, -1 for a whole VID.
int first_look(const PaletteObject& o) { return kinds_apply(o) ? o.looks[0] : -1; }

// The groups of one palette: all but the vehicles', or those. GroupDecals is the Decals tool's list (every
// decal, each also in the group of its land), not a group of All objects: a decal stands in one group there.
std::vector<std::string> groups_of(bool vehicles) {
    std::vector<std::string> out{FAVOURITES_GROUP};   // the nine favourites at the head of both lists (below)
    for (const std::string& g : g_all_groups)
        if (vehicle_group(g) == vehicles && g != DECALS_GROUP) out.push_back(g);
    return out;
}

void show_groups(bool vehicles) {
    if (!vehicles) g_strip_decals = false;   // the strip shows the palette's group again
    if (vehicles != g_vehicles || g_groups.empty()) g_palette_page = 0;   // each palette keeps its group
    g_vehicles = vehicles;
    g_groups = groups_of(vehicles);
}

const PaletteObject* favourite_object(int i);   // below: a favourite's row
constexpr int FAVOURITES = 9;

std::vector<const PaletteObject*> group_objects(int group) {
    std::vector<const PaletteObject*> out;
    if (group < 0 || group >= static_cast<int>(g_groups.size())) return out;
    if (g_groups[group] == FAVOURITES_GROUP) {   // the favourites that find their object, in their places' order
        for (int i = 0; i < FAVOURITES; ++i)
            if (const PaletteObject* o = favourite_object(i)) out.push_back(o);
        return out;
    }
    for (const PaletteObject& o : g_palette)
        if (o.group == g_groups[group] && entry_shown(o)) out.push_back(&o);
    return out;
}

const char* name_of(const PaletteObject& o) {
    if (const char* game = ui_unit_name(o.nvid)) return game;
    return o.key.empty() ? "" : ui_text(o.key.c_str(), o.english.c_str());
}

// ---- the palette's search (GitHub issue #26, point 8) ----
//
// Typed while the palette is open (letters, digits, a space; Backspace takes one back): the page shows
// the objects of this palette (All objects or Vehicles, every group) whose VID is the number typed or
// begins with it, then those whose name has the text in it (the name shown or its English one, any
// case), each once; Enter picks the first, Esc or a group clears the search.
constexpr size_t SEARCH_MAX = 20;
std::string g_search;
bool g_search_key = false;   // a key went down in the palette: the character it makes is the search's
bool g_search_on = false;    // the magnifier or the field clicked: the field lit with its cursor, waiting for a key

std::string lowered(std::string s) {
    if (!s.empty()) CharLowerBuffA(&s[0], static_cast<DWORD>(s.size()));
    return s;
}

std::vector<const PaletteObject*> search_objects() {
    std::vector<const PaletteObject*> exact, number, named;
    const std::string text = lowered(g_search);
    const bool digits = text.find_first_not_of("0123456789") == std::string::npos;
    std::vector<std::pair<int, int>> seen;   // the VID and its kind's first look: each kind once
    for (const std::string& group : g_groups)
        for (const PaletteObject& o : g_palette) {
            const std::pair<int, int> id(o.nvid, first_look(o));
            if (o.group != group || !entry_shown(o) || std::find(seen.begin(), seen.end(), id) != seen.end()) continue;
            const std::string vid = std::to_string(o.nvid);
            std::vector<const PaletteObject*>* into = nullptr;
            if (digits && vid == text) into = &exact;
            else if (digits && vid.compare(0, text.size(), text) == 0) into = &number;
            else if (lowered(name_of(o)).find(text) != std::string::npos || lowered(o.english).find(text) != std::string::npos)
                into = &named;
            if (!into) continue;
            into->push_back(&o);
            seen.push_back(id);
        }
    exact.insert(exact.end(), number.begin(), number.end());
    exact.insert(exact.end(), named.begin(), named.end());
    return exact;
}

// What the page shows: the chosen group's objects, or what the search found.
std::vector<const PaletteObject*> shown_objects() {
    return g_search.empty() ? group_objects(group_index()) : search_objects();
}

// ---- the palette's favourites (changes.md 492, GitHub issue #9) ----
//
// Nine places the map maker fills (a right click on an object of the palette, Alt+Shift+digit) and picks with
// Alt+1 ... Alt+9 from any tool; FAVOURITES at the head of All objects' list shows them in their places, as the strip
// above the bar does while it is chosen. Kept for the game folder, not the map, in editor_favourites.txt in its root
// (docs/dev/editor-ground.md "The palette's favourites"): a line a place, "<place>\t<key>\t<army>". The key:
// vid:<n> a game's object, mod:<folder>:<name> a mod's type (its number changes between merges, its name stays),
// with :kind:<look> after it for a kind of one VID (editor_kinds.h, its first look). A place whose key finds no
// object - its mod not in use, a key of a later version - is shown greyed, picks nothing and stays in the file.
const char FAVOURITES_FILE[] = "editor_favourites.txt";
const char FAVOURITES_HEAD[] = "# OpenLocoland editor favourites 1";
struct Favourite {
    std::string key;           // empty: an empty place
    std::string army = "-";    // kept for later (-: the palette's ARMY choice decides, as for every pick)
};
Favourite g_favourites[FAVOURITES];
bool g_favourites_read = false;

void read_favourites() {
    if (g_favourites_read) return;
    g_favourites_read = true;
    std::ifstream in(patch::game_folder() + FAVOURITES_FILE, std::ios::binary);
    std::string line;
    unsigned n = 0;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        const std::vector<std::string> f = fields(line);
        const int place = f.empty() ? 0 : std::atoi(f[0].c_str());
        if (place < 1 || place > FAVOURITES || f.size() < 2 || f[1].empty()) continue;
        g_favourites[place - 1].key = f[1];
        g_favourites[place - 1].army = f.size() > 2 && !f[2].empty() ? f[2] : "-";
        ++n;
    }
    if (n) patch::log("panel: %u favourites of %s", n, FAVOURITES_FILE);
}

// False when the file could not be written (the folder read-only, the disk full): the log says why, the caller tells
// the player - the change holds until the game closes, the file keeps what it had.
bool write_favourites() {
    std::string text = std::string(FAVOURITES_HEAD) + "\r\n# the map editor's favourites in this game folder: place (Alt+1 ... Alt+9), "
                                                     "object, army (- the palette's)\r\n";
    for (int i = 0; i < FAVOURITES; ++i)
        if (!g_favourites[i].key.empty()) text += std::to_string(i + 1) + "\t" + g_favourites[i].key + "\t" + g_favourites[i].army + "\r\n";
    const std::string path = patch::game_folder() + FAVOURITES_FILE, part = path + ".part";
    {
        std::ofstream out(part, std::ios::binary | std::ios::trunc);
        out << text;
        if (!out) {
            patch::log("panel: favourites not written - %s could not be made", part.c_str());
            return false;
        }
        // the text is written at the close (it fits the stream's buffer): a full disk fails there - the file beside
        // kept the old one's place empty or cut before (changes.md 613)
        out.close();
        if (out.fail()) {
            patch::log("panel: favourites not written - %s could not be written (the disk full?), %s kept as it was",
                       part.c_str(), FAVOURITES_FILE);
            DeleteFileA(part.c_str());
            return false;
        }
    }
    if (!MoveFileExA(part.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
        patch::log("panel: favourites not written - %s (error %lu)", path.c_str(), GetLastError());
        DeleteFileA(part.c_str());
        return false;
    }
    return true;
}

// A favourite's key for an object of the palette (a kind: its first look).
std::string favourite_key(int nvid, int look) {
    const std::string id = mods_id(nvid);
    return (id.empty() ? "vid:" + std::to_string(nvid) : "mod:" + id) + (look >= 0 ? ":kind:" + std::to_string(look) : "");
}

// The palette's row of an object (a kind: its first look; -1 the whole VID), nullptr when it has none. A kind whose
// looks no longer apply (a mod gave the VID another number of them): the VID's row.
const PaletteObject* palette_row(int nvid, int look) {
    if (nvid <= 0) return nullptr;
    for (const PaletteObject& o : g_palette)
        if (o.nvid == nvid && entry_shown(o) && first_look(o) == look) return &o;
    for (const PaletteObject& o : g_palette)
        if (o.nvid == nvid && entry_shown(o)) return &o;
    return nullptr;
}

// The palette's row a place stands for, nullptr for an empty place or a key that finds none (its mod not in use).
const PaletteObject* favourite_object(int i) {
    read_favourites();
    const std::string& key = g_favourites[i].key;
    if (key.empty()) return nullptr;
    std::string base = key;
    int look = -1;
    if (const size_t k = key.rfind(":kind:"); k != std::string::npos) {
        look = std::atoi(key.c_str() + k + 6);
        base = key.substr(0, k);
    }
    int nvid = -1;
    if (base.compare(0, 4, "vid:") == 0 && base.size() > 4 && base.find_first_not_of("0123456789", 4) == std::string::npos)
        nvid = std::atoi(base.c_str() + 4);
    else if (base.compare(0, 4, "mod:") == 0)
        nvid = mods_number(base.substr(4));
    return palette_row(nvid, look);
}

// The place (0-8) an object of the palette has, -1 when it is none.
int favourite_place(const PaletteObject& o) {
    read_favourites();
    const std::string key = favourite_key(o.nvid, first_look(o));
    for (int i = 0; i < FAVOURITES; ++i)
        if (g_favourites[i].key == key) return i;
    return -1;
}

// What a place that finds no object holds, for its tip: the mod's type (folder:name), else the key itself.
std::string favourite_missing(int i) {
    const std::string& key = g_favourites[i].key;
    return key.compare(0, 4, "mod:") == 0 ? key.substr(4) : key;
}

// The change written; false (the status line has said so) when the file could not be.
bool favourites_changed(const char* what, int i) {
    patch::log("panel: favourite %d %s - %s", i + 1, what, g_favourites[i].key.empty() ? "empty" : g_favourites[i].key.c_str());
    if (write_favourites()) return true;
    edit_message_line(ui_printf(ui_format("MsgFavouritesNotSaved", "favourite %d changed for now only - %s could not be written "
                                                                   "in the game folder (logs\\LocoFix.log says why)"),
                                i + 1, FAVOURITES_FILE));
    return false;
}

// An object of the palette into place i (another place holding it is emptied: an object stands in one place).
void favourite_set(int i, const PaletteObject& o) {
    read_favourites();
    const std::string key = favourite_key(o.nvid, first_look(o));
    for (Favourite& f : g_favourites)
        if (f.key == key) f.key.clear();
    g_favourites[i].key = key;
    g_favourites[i].army = "-";
    if (favourites_changed("set", i))
        edit_message_line(ui_printf(ui_format("MsgFavouriteSet", "favourite %d (Alt+%d): %s"), i + 1, i + 1, name_of(o)));
}

void favourite_clear(int i) {
    read_favourites();
    if (g_favourites[i].key.empty()) return;
    g_favourites[i].key.clear();
    if (favourites_changed("taken out", i))
        edit_message_line(ui_printf(ui_format("MsgFavouriteOut", "favourite %d taken out - the place is empty"), i + 1));
}

// A right click on an object of the palette: out of the favourites when it is one, else into the first empty place.
void favourite_toggle(const PaletteObject& o) {
    const int had = favourite_place(o);
    if (had >= 0) {
        favourite_clear(had);
        return;
    }
    for (int i = 0; i < FAVOURITES; ++i)
        if (g_favourites[i].key.empty()) {
            favourite_set(i, o);
            return;
        }
    edit_message_line(ui_text("MsgFavouritesFull", "favourites: all nine places are taken - Alt+Shift+digit over an object puts it "
                                                   "in that place, a right click on a favourite takes it out"));
}

// The palette shows FAVOURITES (its group chosen, no search): its cells are the nine places, each where it is.
bool favourites_page() {
    const int g = group_index();
    return g_search.empty() && g >= 0 && g < static_cast<int>(g_groups.size()) && g_groups[g] == FAVOURITES_GROUP;
}

// ---- where things are ----

struct Place {
    float x, y;
};

Place help_button() {
    float l, t, r, b, vl, vt, vr, vb;
    edit_bar_box(l, t, r, b);
    edit_view_box(vl, vt, vr, vb);
    return {(l + r) / 2 + HELP_X, vb + HELP_Y};
}

Place menu_button() {
    float l, t, r, b, vl, vt, vr, vb;
    edit_bar_box(l, t, r, b);
    edit_view_box(vl, vt, vr, vb);
    return {(l + r) / 2 + MENU_X, vb + MENU_Y};
}

// The device's visible part round its middle (the rest of its 1024 x 768 is empty).
constexpr float DEVICE_LEFT = -287, DEVICE_TOP = -213, DEVICE_RIGHT = 292, DEVICE_BOTTOM = 266;

// The device in the middle of the view - of the interface's screen (editor_edit.cpp: the view divided by
// the editor's interface size) -, moved in where that screen is too small for it there (three times on
// 2560 x 1440: 480 high, the visible part 479).
Place device() {
    float l, t, r, b;
    edit_view_box(l, t, r, b);
    Place d{(l + r) / 2, (t + b) / 2};
    if (d.y + DEVICE_BOTTOM > b) d.y = (std::max)(b - DEVICE_BOTTOM, t - DEVICE_TOP);
    if (d.x + DEVICE_RIGHT > r) d.x = (std::max)(r - DEVICE_RIGHT, l - DEVICE_LEFT);
    return d;
}

Place picture() {
    const Place d = device();
    return {d.x + PICTURE_DX, d.y + PICTURE_DY};
}

bool inside(POINT m, float x, float y, float w, float h) {
    return std::fabs(m.x - x) < w / 2 && std::fabs(m.y - y) < h / 2;
}

bool on_circle(POINT m, Place c, float r) {
    const float dx = m.x - c.x, dy = m.y - c.y;
    return dx * dx + dy * dy <= r * r;
}

float text_width(int font, const char* text);   // below

// The Menu panel's right column (its lamps' x from the picture's middle): after the left column's widest text,
// and no further right than RIGHT_X or than leaves its own widest text inside the field (MENU_RIGHT). Until
// 2026-11-30 it stood at RIGHT_X in every language: German's MISSIONSEINSTELLUNGEN (21 letters) ran into its
// lamps and Hungarian's PLAY THE SAVED MAP (20) to the field's edge.
float menu_right_x() {
    float left = 0, right = 0;
    for (int i = 0; i < COMMAND_COUNT; ++i)
        (i < ROWS ? left : right) = (std::max)(i < ROWS ? left : right, text_width(FONT_TEXT, ui_text(COMMANDS[i].key, COMMANDS[i].english)));
    const float from_left = LEFT_X + LAMP_TEXT + left + MENU_GAP, from_right = MENU_RIGHT - LAMP_TEXT - right;
    static bool said = false;
    if (!said && from_left > from_right) {
        said = true;
        patch::log("panel: the Menu panel's two columns are %.0f px wider than the field", from_left - from_right);
    }
    return (std::max)(from_left, (std::min)(RIGHT_X, from_right));
}

Place row_place(int i) {
    const Place p = picture();
    return {p.x + (i < ROWS ? LEFT_X : menu_right_x()), p.y + ROW_Y + (i < ROWS ? i : i - ROWS) * ROW_DY};
}

int row_at(POINT m) {
    const Place p = picture();
    const float right = menu_right_x();
    for (int i = 0; i < COMMAND_COUNT; ++i) {
        const Place r = row_place(i);
        const float end = i < ROWS ? p.x + right - 10 : p.x + MENU_RIGHT;
        if (m.x >= r.x - 12 && m.x < end && std::fabs(m.y - r.y) < ROW_DY / 2) return i;
    }
    return -1;
}

bool on_close(POINT m) {
    const Place p = picture();
    return inside(m, p.x, p.y + BUTTONS_Y, START_W, BUTTON_H);
}

// The help shows what its search found: a search typed and no page open.
bool found_shown() { return g_panel == Panel::Help && g_page < 0 && help_searching(); }

// The help's arrows: its pages (the contents before the first), or the search's list's pages.
bool help_has_previous() { return found_shown() ? g_found_page > 0 : g_page >= 0; }
bool help_has_next() { return found_shown() ? g_found_page + 1 < found_pages() : g_page + 1 < static_cast<int>(g_pages.size()); }

bool on_previous(POINT m) {
    const Place p = picture();
    const bool shown = (g_panel == Panel::Help && help_has_previous()) ||(g_panel == Panel::Arrivals && arrivals_has_back()) ||
                       (g_panel == Panel::Factory && factory_has_back());
    return shown && inside(m, p.x + PREVIOUS_X, p.y + BUTTONS_Y, ARROW_W, BUTTON_H);
}

bool on_next(POINT m) {
    const Place p = picture();
    return g_panel == Panel::Help && help_has_next() && inside(m, p.x + NEXT_X, p.y + BUTTONS_Y, ARROW_W, BUTTON_H);
}

// The help's contents: the categories down the left, the pages of the chosen one on the right - the
// lamp and the title -, a row each. CONTENTS_ROWS rows CONTENTS_DY apart, two lines of a title each, fill
// the height above the bottom strip; a column of more rows (a seventh page of a category, a seventh
// category) has them closer in that height, one line each (a title cut to it), at least a line and 2 px
// apart: up to 12 at the normal font. What even that cannot hold is left out and LocoFix.log says so.
// (Until 2026-11-25 a row a page with no limit: a seventh ran over the bottom strip and out of the panel.)
constexpr int CONTENTS_ROWS = 6;

struct ContentsLayout {
    float dy;    // from a row's middle to the next one's
    int lines;   // of a title
    int shown;   // rows
};

ContentsLayout contents_layout(int count) {
    float w = 8, h = 13;
    edit_font_size(FONT_TEXT, w, h);
    const float span = CONTENTS_ROWS * CONTENTS_DY;
    const int shown = (std::min)(count, static_cast<int>(span / (h + 2)));
    const float dy = shown <= CONTENTS_ROWS ? CONTENTS_DY : span / shown;
    return {dy, dy >= 2 * h + 2 ? 2 : 1, shown};
}

// Row i of a column of `count`: its middle (the first row's top where it always was).
Place contents_row(int i, bool page, int count) {
    const Place p = picture();
    const float dy = contents_layout(count).dy;
    return {p.x + (page ? PAGE_LAMP_X : TEXT_X), p.y + CONTENTS_Y - CONTENTS_DY / 2 + dy / 2 + i * dy};
}

int help_group_at(POINT m) {
    const int count = static_cast<int>(g_help_groups.size());
    const ContentsLayout l = contents_layout(count);
    for (int i = 0; i < l.shown; ++i) {
        const Place r = contents_row(i, false, count);
        if (m.x >= r.x - 6 && m.x < r.x + GROUP_W && std::fabs(m.y - r.y) < l.dy / 2) return i;
    }
    return -1;
}

int help_page_at(POINT m) {
    const std::vector<int> pages = group_pages(g_help_group);
    const int count = static_cast<int>(pages.size());
    const ContentsLayout l = contents_layout(count);
    const Place p = picture();
    for (int i = 0; i < l.shown; ++i) {
        const Place r = contents_row(i, true, count);
        if (m.x >= r.x - 12 && m.x < p.x + TEXT_RIGHT && std::fabs(m.y - r.y) < l.dy / 2) return pages[i];
    }
    return -1;
}

// Row i of the search's list: its lamp's middle (two lines a row: the page's title, the line that matched),
// across the whole field, the contents' rows' height apart.
Place found_row(int i) {
    const Place p = picture();
    return {p.x + STRIP_X, p.y + CONTENTS_Y + i * CONTENTS_DY};
}

// The index in help_found() of the result under the mouse, or -1.
int found_at(POINT m) {
    if (!found_shown()) return -1;
    const Place p = picture();
    const int n = static_cast<int>(help_found().size());
    for (int i = 0; i < FOUND_ROWS && g_found_page * FOUND_ROWS + i < n; ++i) {
        const Place r = found_row(i);
        if (m.x >= r.x - 12 && m.x < p.x + TEXT_RIGHT && std::fabs(m.y - r.y) < CONTENTS_DY / 2) return g_found_page * FOUND_ROWS + i;
    }
    return -1;
}

float text_width(int font, const char* text) {
    float w, h;
    if (!edit_font_size(font, w, h)) return 0;
    float n = 0;
    for (const char* c = text; *c; ++c)
        if (*c == 0x1b && c[1]) ++c;   // ESC + font: no width
        else ++n;
    return n * w;
}

// the Menu panel's line in the strip above the title: the hints under the cursor on or off
const char* hints_text() {
    return edit_hints_on() ? ui_text("PanelHintsOn", "HINTS UNDER THE CURSOR: ON") : ui_text("PanelHintsOff", "HINTS UNDER THE CURSOR: OFF");
}

bool on_hints(POINT m) {
    const Place p = picture();
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    const float x = p.x + STRIP_X, y = p.y + STRIP_Y + h / 2;
    return g_panel == Panel::Menu && m.x >= x - 12 && m.x < x + LAMP_TEXT + text_width(FONT_TEXT, hints_text()) + 4 &&
           std::fabs(m.y - y) < 10;
}

// The Menu panel's line on its title's line, at the right: what the plain wheel does over the map - WHEEL: ZOOM (as in
// play; Ctrl+wheel the tools') or WHEEL: TOOL (the plain wheel turns, sizes the brush, sets the ramp; Ctrl+wheel zooms).
// A click swaps them (editor_edit.cpp "the mouse wheel in the editor"); its lamp is lit while it is TOOL, the setting
// that is not the default. The title's line, not a ninth row nor the strip above the title: the strip has the hints'
// line, which fills it in Polish, and a ninth row would move the eight rows closer (the two mock-ups of 2026-12-10;
// this one, A, nothing else moves).
const char* wheel_text() {
    return edit_wheel_swapped() ? ui_text("PanelWheelTool", "WHEEL: TOOL") : ui_text("PanelWheelZoom", "WHEEL: ZOOM");
}

// the line's text: its left end (the wider of its two texts ends at the rows' right end, so the lamp stays where it
// is at a click) and its middle (the title's)
Place wheel_place() {
    const Place p = picture();
    float tw, th;
    edit_font_size(FONT_TITLE, tw, th);
    const float wide = (std::max)(text_width(FONT_TEXT, ui_text("PanelWheelZoom", "WHEEL: ZOOM")),
                                  text_width(FONT_TEXT, ui_text("PanelWheelTool", "WHEEL: TOOL")));
    const float x = p.x + MENU_RIGHT - wide;
    static bool said = false;
    const float title_end = p.x + TITLE_X + text_width(FONT_TITLE, ui_text("PanelMenuHeader", "EDITOR"));
    if (!said && th > 0 && title_end + MENU_GAP > x - LAMP_TEXT - 12) {
        said = true;
        patch::log("panel: the Menu panel's WHEEL line runs %.0f px into its title", title_end + MENU_GAP - (x - LAMP_TEXT - 12));
    }
    return {x, p.y + TITLE_Y + th / 2};
}

bool on_wheel(POINT m) {
    if (g_panel != Panel::Menu) return false;
    const Place t = wheel_place();
    return m.x >= t.x - LAMP_TEXT - 12 && m.x < picture().x + MENU_RIGHT + 4 && std::fabs(m.y - t.y) < 10;
}

// A help page's line as the wheel is now: with WHEEL: TOOL the pages' CTRL+WHEEL (turning, a brush's size, the ramp) is
// the plain wheel and the zoom's WHEEL, CTRL+0 (page 3) is CTRL+WHEEL, CTRL+0 - in the pack's word for the wheel as its
// pages write it (HelpWheel); the other wheels of the pages (a window's pages, the list, a click of the wheel) and every
// other line as they are.
std::string help_wheel(const std::string& line) {
    if (!edit_wheel_swapped()) return line;
    std::string out = line;
    // the pack's word, then the English page's (a page the pack has not translated)
    for (const std::string wheel : {std::string(ui_text("HelpWheel", "WHEEL")), std::string("WHEEL")}) {
        const std::string tool = "CTRL+" + wheel, zoom = wheel + ", CTRL+0", from = out;
        out.clear();
        for (size_t i = 0; i < from.size();) {
            if (from.compare(i, tool.size(), tool) == 0) {
                out += wheel;
                i += tool.size();
            } else if (from.compare(i, zoom.size(), zoom) == 0) {
                out += "CTRL+" + zoom;
                i += zoom.size();
            } else {
                out += from[i++];
            }
        }
        if (wheel == "WHEEL") break;
    }
    return out;
}

// a page's CONTENTS in the strip above the title (the search's list has it too)
bool on_contents(POINT m) {
    const Place p = picture();
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    const float x = p.x + STRIP_X, y = p.y + STRIP_Y + h / 2;
    return g_panel == Panel::Help && (g_page >= 0 || help_searching()) && m.x >= x - 12 &&
           m.x < x + LAMP_TEXT + text_width(FONT_TEXT, ui_text("HelpContents", "CONTENTS")) + 4 && std::fabs(m.y - y) < 10;
}

// ---- drawing ----

// A line of the menu font with its ESC 7 / ESC 2 switches (the lit font and back).
void draw_line(float x, float y, const std::string& line, int font) {
    std::string part;
    auto flush = [&] {
        if (!part.empty()) x = edit_draw_text(font, x, y, part.c_str(), STEP + 3);
        part.clear();
    };
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == 0x1b && i + 1 < line.size()) {
            flush();
            font = static_cast<unsigned char>(line[++i]);
        } else {
            part += line[i];
        }
    }
    flush();
}

// A line as draw_line draws it, with the help search's words in it lit and underlined.
void draw_marked(float x, float y, const std::string& line, const std::vector<std::wstring>& words) {
    std::string chars;
    std::vector<int> fonts;
    int font = FONT_TEXT;
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] == 0x1b && i + 1 < line.size()) {
            font = static_cast<unsigned char>(line[++i]);
        } else {
            chars += line[i];
            fonts.push_back(font);
        }
    }
    std::vector<char> marked(chars.size(), 0);
    const std::wstring f = folded(chars, language_codepage());
    for (const std::wstring& w : words)
        for (size_t at = f.find(w); at != std::wstring::npos; at = f.find(w, at + w.size()))
            std::fill(marked.begin() + at, marked.begin() + at + w.size(), 1);
    float cw, h;
    edit_font_size(FONT_TEXT, cw, h);
    for (size_t a = 0; a < chars.size();) {
        size_t b = a;
        while (b < chars.size() && fonts[b] == fonts[a] && marked[b] == marked[a]) ++b;
        const float end = edit_draw_text(marked[a] ? FONT_LIT : fonts[a], x, y, chars.substr(a, b - a).c_str(), STEP + 3);
        if (marked[a]) edit_fill(x, y + h, end, y + h + 2, 0xe0f0e080);   // drawn now, under the texts drawn later
        x = end;
        a = b;
    }
}

// `line` cut to `width` characters round its first word found (".." where it is cut).
std::string fit_around(const std::string& line, const std::vector<std::wstring>& words, size_t width) {
    if (line.size() <= width) return line;
    const std::wstring f = folded(line, language_codepage());
    size_t first = line.size();
    for (const std::wstring& w : words) first = (std::min)(first, f.find(w) == std::wstring::npos ? line.size() : f.find(w) + w.size());
    const size_t keep = width - 2;
    if (first <= keep) return line.substr(0, keep) + "..";
    const size_t from = (std::min)(line.size() - keep, first + 4 - keep);   // the word and a little after it
    return ".." + line.substr(from, keep);
}

void draw_centered(float x, float y, const char* text, int font) {
    float w, h;
    edit_font_size(font, w, h);
    edit_draw_text(font, x - text_width(font, text) / 2, y - h / 2, text, STEP + 3);
}

void draw_frame(int picture_vid, const char* title) {
    const Place d = device(), p = picture();
    edit_draw_picture(VID_DEVICE, 0, d.x, d.y, STEP);
    edit_draw_picture(picture_vid, 0, p.x, p.y, STEP + 1);
    edit_draw_text(FONT_TITLE, p.x + TITLE_X, p.y + TITLE_Y, title, STEP + 3);
    edit_texts_flush();   // the background now: what Direct3D draws on it (lamps, icons) comes after it
}

void draw_close(POINT m) {
    const Place p = picture();
    edit_draw_picture(VID_START, 0, p.x, p.y + BUTTONS_Y, STEP + 2);
    draw_centered(p.x, p.y + BUTTONS_Y, ui_text("PanelClose", "BACK TO THE MAP"), on_close(m) ? FONT_LIT : FONT_TEXT);
}

// The lamp of a row (VID 472), its glow (frames 1-4) pulsing under the mouse as on the in-game map.
void draw_lamp(float x, float y, bool lit) {
    edit_draw_picture(VID_LAMP, lit ? 1 + static_cast<int>(GetTickCount() / 120 % 4) : 1, x, y, STEP + 2);
}

// The contents: the categories (the chosen one lit and underlined; the mouse over one chooses it)
// and the chosen one's pages, a click opens one.
void draw_contents(POINT m) {
    draw_frame(VID_HELP_PICTURE, ui_text("HelpHeader", "EDITOR HELP"));
    const Place p = picture();
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    edit_draw_text(FONT_LIT, p.x + STRIP_X - 7, p.y + STRIP_Y, ui_text("HelpContents", "CONTENTS"), STEP + 3);
    if (help_group_at(m) >= 0) g_help_group = help_group_at(m);
    g_help_group = (std::max)(0, (std::min)(g_help_group, static_cast<int>(g_help_groups.size()) - 1));
    const int groups = static_cast<int>(g_help_groups.size());
    const ContentsLayout gl = contents_layout(groups);
    for (int i = 0; i < gl.shown; ++i) {   // a category: a choice, in brackets (the pages have their lamps)
        const Place r = contents_row(i, false, groups);
        const size_t width = static_cast<size_t>(GROUP_W / w);
        std::vector<std::string> lines = wrap(ui_clickable(group_name(i)), width);
        if (static_cast<int>(lines.size()) > gl.lines)   // one line: the name cut to it, in its brackets
            lines = {ui_clickable(wrap(group_name(i), width - UI_CLICKABLE_EXTRA)[0])};
        const float top = r.y - lines.size() * h / 2;
        for (size_t k = 0; k < lines.size(); ++k)
            edit_draw_text(i == g_help_group ? FONT_LIT : FONT_TEXT, r.x, top + k * h, lines[k].c_str(), STEP + 3);
        if (i == g_help_group) {   // underlined: its words, not the brackets
            float longest = 0;
            for (const std::string& l : lines) longest = (std::max)(longest, text_width(FONT_TEXT, l.c_str()));
            edit_fill(r.x + w, top + lines.size() * h + 1, r.x + longest - w, top + lines.size() * h + 3, 0xe0f0e080);
        }
    }
    const std::vector<int> pages = group_pages(g_help_group);
    const int count = static_cast<int>(pages.size());
    const ContentsLayout pl = contents_layout(count);
    static bool said = false;   // what the contents cannot hold, once
    if (!said && (gl.shown < groups || pl.shown < count)) {
        said = true;
        patch::log("panel: the help's contents lists %d of %d categories and %d of %d pages of \"%s\"", gl.shown, groups, pl.shown, count,
                   g_help_groups[g_help_group].english.c_str());
    }
    const int hover = help_page_at(m);
    for (int i = 0; i < pl.shown; ++i) {
        const Place r = contents_row(i, true, count);
        const std::vector<std::string> lines =
            wrap_cut(page_title(pages[i]), static_cast<size_t>((p.x + TEXT_RIGHT - r.x - LAMP_TEXT) / w), pl.lines);
        draw_lamp(r.x, r.y, pages[i] == hover);
        const float top = r.y - lines.size() * h / 2;
        for (size_t k = 0; k < lines.size(); ++k)
            edit_draw_text(pages[i] == hover ? FONT_LIT : FONT_TEXT, r.x + LAMP_TEXT, top + k * h, lines[k].c_str(), STEP + 3);
    }
}

// What the help's search found, in place of the contents: SEARCH for the title, CONTENTS and the list's page
// above it, a row a page - the lamp and its title, under it the line that matched with the words lit -, the
// one Enter opens lit (else the one under the mouse), NOTHING FOUND when nothing has the words.
void draw_found(POINT m) {
    draw_frame(VID_HELP_PICTURE, ui_text("PaletteSearchTitle", "SEARCH"));
    const Place p = picture();
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    draw_lamp(p.x + STRIP_X, p.y + STRIP_Y + h / 2, on_contents(m));
    edit_draw_text(on_contents(m) ? FONT_LIT : FONT_TEXT, p.x + STRIP_X + LAMP_TEXT, p.y + STRIP_Y, ui_text("HelpContents", "CONTENTS"),
                   STEP + 3);
    const std::vector<HelpFound>& found = help_found();
    const int n = static_cast<int>(found.size());
    g_found_page = (std::max)(0, (std::min)(g_found_page, found_pages() - 1));
    g_found_pick = (std::max)(0, (std::min)(g_found_pick, n - 1));
    if (found_pages() > 1) {
        const std::string number = ui_printf(ui_format("HelpPageNumber", "%d / %d"), g_found_page + 1, found_pages());
        edit_draw_text(FONT_TEXT, p.x + TEXT_RIGHT - text_width(FONT_TEXT, number.c_str()), p.y + STRIP_Y, number.c_str(), STEP + 3);
    }
    if (found.empty()) {
        const Place r = found_row(0);
        edit_draw_text(FONT_TEXT, r.x + LAMP_TEXT, r.y - h / 2, ui_text("PaletteNothingFound", "NOTHING FOUND"), STEP + 3);
        return;
    }
    const std::vector<std::wstring> words = help_search_words();
    const int hover = found_at(m);
    const size_t width = static_cast<size_t>((p.x + TEXT_RIGHT - (p.x + STRIP_X + LAMP_TEXT)) / w);
    for (int i = 0; i < FOUND_ROWS && g_found_page * FOUND_ROWS + i < n; ++i) {
        const int k = g_found_page * FOUND_ROWS + i;
        const Place r = found_row(i);
        const bool lit = hover >= 0 ? k == hover : k == g_found_pick;
        draw_lamp(r.x, r.y, lit);
        const std::string title = wrap_cut(page_title(found[k].page), width, 1)[0];
        draw_marked(r.x + LAMP_TEXT, r.y - h, (lit ? "\x1b\x07" : "") + title, words);
        draw_marked(r.x + LAMP_TEXT, r.y, fit_around(found[k].line, words, width), words);
    }
}

void draw_help(POINT m) {
    load_pages();
    g_page = (std::max)(-1, (std::min)(g_page, static_cast<int>(g_pages.size()) - 1));
    const Place p = picture();
    if (g_page < 0 && help_searching()) {
        draw_found(m);
    } else if (g_page < 0) {
        draw_contents(m);
    } else {
        // the page's category for the title; above it CONTENTS and the page's number
        draw_frame(VID_HELP_PICTURE, group_name(g_page_group[g_page]));
        float w, h;
        edit_font_size(FONT_TEXT, w, h);
        draw_lamp(p.x + STRIP_X, p.y + STRIP_Y + h / 2, on_contents(m));
        edit_draw_text(on_contents(m) ? FONT_LIT : FONT_TEXT, p.x + STRIP_X + LAMP_TEXT, p.y + STRIP_Y,
                       ui_text("HelpContents", "CONTENTS"), STEP + 3);
        const std::string number =
            ui_printf(ui_format("HelpPageNumber", "%d / %d"), g_page + 1, static_cast<int>(g_pages.size()));
        edit_draw_text(FONT_TEXT, p.x + TEXT_RIGHT - text_width(FONT_TEXT, number.c_str()), p.y + STRIP_Y, number.c_str(), STEP + 3);
        float y = p.y + TEXT_Y;
        const std::vector<std::wstring> words = help_search_words();   // a page opened from the search: its words marked
        for (const std::string& line : g_pages[g_page]) {
            if (words.empty()) draw_line(p.x + TEXT_X, y, help_wheel(line), FONT_TEXT);
            else draw_marked(p.x + TEXT_X, y, help_wheel(line), words);
            y += h;
        }
    }
    if (help_has_previous()) edit_draw_picture(VID_PREVIOUS, 0, p.x + PREVIOUS_X, p.y + BUTTONS_Y, STEP + 2);
    if (help_has_next()) edit_draw_picture(VID_NEXT, 0, p.x + NEXT_X, p.y + BUTTONS_Y, STEP + 2);
    draw_close(m);
}

void draw_menu(POINT m) {
    draw_frame(VID_MENU_PICTURE, ui_text("PanelMenuHeader", "EDITOR"));
    const int hover = row_at(m);
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    const Place p = picture();   // the hints' line in the strip above the title, lit while they are on
    draw_lamp(p.x + STRIP_X, p.y + STRIP_Y + h / 2, on_hints(m) || edit_hints_on());
    edit_draw_text(on_hints(m) ? FONT_LIT : FONT_TEXT, p.x + STRIP_X + LAMP_TEXT, p.y + STRIP_Y, hints_text(), STEP + 3);
    const Place wheel = wheel_place();   // the wheel's line on the title's line, at the right
    draw_lamp(wheel.x - LAMP_TEXT, wheel.y, on_wheel(m) || edit_wheel_swapped());
    edit_draw_text(on_wheel(m) ? FONT_LIT : FONT_TEXT, wheel.x, wheel.y - h / 2, wheel_text(), STEP + 3);
    for (int i = 0; i < COMMAND_COUNT; ++i) {
        const Place r = row_place(i);
        draw_lamp(r.x, r.y, i == hover);
        edit_draw_text(i == hover ? FONT_LIT : FONT_TEXT, r.x + LAMP_TEXT, r.y - h / 2, ui_text(COMMANDS[i].key, COMMANDS[i].english),
                       STEP + 3);
    }
    draw_close(m);
}

// ---- the group list, which scrolls ----
//
// LIST_ROWS rows show at a time from the palette's first shown group (each palette keeps its own); the
// wheel over the list or the tube, the small arrows beside it and the tube (a click, a drag) scroll it, and
// the group chosen (a click, Up / Down) is kept in view.
int g_list_top[2] = {0, 0};
bool g_tube_drag = false;   // the tube's liquid held by the mouse

int group_count() { return static_cast<int>(g_groups.size()); }
int list_rows() { return (std::min)(LIST_ROWS, group_count()); }
int& list_top() { return g_list_top[g_vehicles ? 1 : 0]; }

void list_scroll_to(int top) { list_top() = (std::max)(0, (std::min)(top, group_count() - list_rows())); }

void list_show_chosen() {
    const int g = group_index();
    if (g < list_top()) list_scroll_to(g);
    else if (g >= list_top() + list_rows()) list_scroll_to(g - list_rows() + 1);
    else list_scroll_to(list_top());
}

// Row i of the groups (its top left); a row out of view is above or below the list.
Place group_place(int i) {
    const Place p = picture();
    return {p.x + LIST_X, p.y + LIST_Y + (i - list_top()) * LIST_DY};
}

int group_at(POINT m) {
    const Place p = picture();
    for (int i = list_top(); i < list_top() + list_rows(); ++i) {
        const Place g = group_place(i);
        if (m.x >= g.x - 4 && m.x < p.x + LIST_RIGHT && m.y >= g.y && m.y < g.y + LIST_DY) return i;
    }
    return -1;
}

bool on_list(POINT m) {
    const Place p = picture();
    return m.x >= p.x + LIST_X - 4 && m.x < p.x + GRID_X && m.y >= p.y + LIST_Y && m.y < p.y + LIST_Y + list_rows() * LIST_DY;
}

// The small arrows beside the first and the last row, shown while the list does not fit: -1 up, 1 down.
int list_arrow_at(POINT m) {
    if (group_count() <= list_rows()) return 0;
    const Place p = picture();
    if (std::fabs(m.x - (p.x + LIST_ARROW_X)) > 5) return 0;
    if (m.y >= p.y + LIST_Y - 2 && m.y < p.y + LIST_Y + LIST_DY) return -1;
    const float last = p.y + LIST_Y + (list_rows() - 1) * LIST_DY;
    if (m.y >= last && m.y < last + LIST_DY + 2) return 1;
    return 0;
}

// The tube's inside on the screen.
struct Box2 {
    float l, t, r, b;
};
Box2 tube_box() {
    const Place d = device();
    return {d.x + TUBE_L, d.y + TUBE_T, d.x + TUBE_R, d.y + TUBE_B};
}

bool on_tube(POINT m) {
    const Box2 t = tube_box();
    return m.x >= t.l - 4 && m.x < t.r + 4 && m.y >= t.t - 4 && m.y < t.b + 4;
}

// The liquid's surface: the tube full at the list's start, sinking as the list goes down, TUBE_LEFT of it
// left at its end (the maintainer's choice, 2026-11-30: a level, not a scroll bar's marker).
constexpr float TUBE_LEFT = 0.08f;
float tube_drop() { return (TUBE_B - TUBE_T) * (1 - TUBE_LEFT); }
float tube_surface() {
    const Box2 t = tube_box();
    const int last = group_count() - list_rows();
    return t.t + (last > 0 ? tube_drop() * list_top() / last : 0);
}

// The mouse on the tube at y: the surface brought there, the list's first row by it.
void tube_follow(float y) {
    const Box2 t = tube_box();
    const int last = group_count() - list_rows();
    if (last > 0) list_scroll_to(static_cast<int>(std::floor((y - t.t) / tube_drop() * last + 0.5f)));
}

bool on_lens(POINT m) {
    const Place d = device();
    return on_circle(m, {d.x + LENS_X, d.y + LENS_Y}, LENS_R + 2);
}

bool on_field(POINT m) {
    const Place d = device();
    return inside(m, d.x + FIELD_X, d.y + FIELD_Y, FIELD_W, FIELD_H);
}

// The gauge: the tube's glass emptied above the liquid's surface (tube_surface), the liquid below it with its
// light edge on the left and a light line at the surface, the tube's ticks on the right - a tick for each
// group, the chosen one white across -, and a faint line on the left beside the rows in view.
void draw_tube() {
    const Box2 t = tube_box();
    const float surface = std::floor(tube_surface());
    edit_fill(t.l, t.t, t.r, surface, 0xf0182c12);
    edit_fill(t.l, surface, t.r, t.b, 0xff6fd833);
    edit_fill(t.l, surface, t.l + 3, t.b, 0xffaef56e);
    edit_fill(t.r - 3, surface, t.r, t.b, 0xff3f9a1c);
    edit_fill(t.l, surface, t.r, surface + 2, 0xffd8ffb0);
    const int n = (std::max)(1, group_count());
    for (int i = 0; i < group_count(); ++i) {
        const float y = std::floor(t.t + (t.b - t.t) * (i + 0.5f) / n);
        edit_fill(t.r - 7, y, t.r - 1, y + 1, y >= surface + 2 ? 0xff1d4a0c : 0xff4f7a34);
    }
    if (group_count() > list_rows()) {   // the rows in view
        const float a = std::floor(t.t + (t.b - t.t) * list_top() / n), b = std::floor(t.t + (t.b - t.t) * (list_top() + list_rows()) / n);
        edit_fill(t.l + 4, a + 1, t.l + 6, b - 1, 0x90ffffff);
    }
    if (g_search.empty()) {
        const float y = std::floor(t.t + (t.b - t.t) * (group_index() + 0.5f) / n);
        edit_fill(t.l + 2, y - 1, t.r - 1, y + 1, 0xffffffff);
    }
}

// A small arrow of the list, up or down, as a stack of lines (lit while it can scroll that way).
void draw_list_arrow(float x, float y, bool up, bool can) {
    const uint32_t c = can ? 0xfff0e080 : 0x60f0e080;
    for (int k = 0; k < 4; ++k) {
        const float row = up ? y - 2 + k : y + 1 - k;
        edit_fill(x - k, row, x + k + 1, row + 1, c);
    }
}

Place cell_place(int i) {   // the middle of the page's cell i
    const Place p = picture();
    return {p.x + GRID_X + (i % PALETTE_COLUMNS) * CELL + CELL / 2, p.y + GRID_Y + (i / PALETTE_COLUMNS) * CELL + CELL / 2};
}

int shown_pages() {
    const int n = static_cast<int>(shown_objects().size()), per = PALETTE_COLUMNS * PALETTE_ROWS;
    return (std::max)(1, (n + per - 1) / per);
}

// The favourites' place (0-8) under the mouse while FAVOURITES is shown, an empty one too; -1 none.
int favourite_cell_at(POINT m) {
    if (!favourites_page()) return -1;
    for (int i = 0; i < FAVOURITES; ++i) {
        const Place c = cell_place(i);
        if (inside(m, c.x, c.y, CELL, CELL)) return i;
    }
    return -1;
}

// The object of the page's cell under `m`; `objects` what the page shows (shown_objects()).
const PaletteObject* object_at(POINT m, const std::vector<const PaletteObject*>& objects) {
    if (favourites_page()) return favourite_cell_at(m) >= 0 ? favourite_object(favourite_cell_at(m)) : nullptr;
    const int per = PALETTE_COLUMNS * PALETTE_ROWS;
    for (int i = 0; i < per; ++i) {
        const int k = g_palette_page * per + i;
        if (k >= static_cast<int>(objects.size())) break;
        const Place c = cell_place(i);
        if (inside(m, c.x, c.y, CELL, CELL)) return objects[k];
    }
    return nullptr;
}
const PaletteObject* object_at(POINT m) {
    return object_at(m, favourites_page() ? std::vector<const PaletteObject*>() : shown_objects());
}

// The palette's army choices where they are drawn: -1 (as in the missions, All objects only), 0-3.
struct ArmyChoice {
    int army;
    std::string text;   // in brackets (ui_clickable)
    float x, y, w;
};

std::vector<ArmyChoice> army_choices() {
    std::vector<ArmyChoice> out;
    if (g_for_train != Panel::None) return out;   // a car for a train takes the train's army
    const Place p = picture();
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    // after the label, one after another a character apart; one that does not fit begins the next line
    const float first = p.x + ARMY_X + text_width(FONT_TEXT, ui_text("CtxArmy", "ARMY:")) + w;
    float x = first, y = p.y + ARMY_Y;
    const auto put = [&](int army, const std::string& text) {
        const float tw = text_width(FONT_TEXT, text.c_str());
        if (x > first && x + tw > p.x + ARMY_RIGHT) {
            x = first;
            y += ARMY_DY;
        }
        out.push_back({army, text, x, y, tw});
        x += tw + w;
    };
    put(-1, ui_clickable(ui_text("PaletteArmyMissions", "AS IN THE MISSIONS")));
    for (int a = 0; a < 4; ++a) put(a, ui_clickable(ui_text(ARMY_KEYS[a], ARMY_WORDS[a])));
    return out;
}

const ArmyChoice* army_at(POINT m, const std::vector<ArmyChoice>& choices) {
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    for (const ArmyChoice& c : choices)
        if (m.x >= c.x - 3 && m.x < c.x + c.w + 3 && m.y >= c.y - 1 && m.y < c.y + h + 1) return &c;
    return nullptr;
}

// A list of types in a window (the palette, a factory's BUILD LIST): its band "<<< 13-24 OF 40 >>>" in the strip above
// the title, at the strip's right end (type_list.h list_band, 639 - 582 had the arrows on the bottom bar, where the
// windows' own arrows stay: the help's pages, the way back). `mark` empty: no band.
ListBand window_band(const std::string& mark) {
    return list_band(picture().x + BAND_RIGHT, text_width(FONT_TEXT, mark.c_str()));
}
float band_y() {   // the band's middle: the strip's text's
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    return picture().y + STRIP_Y + h / 2;
}
void draw_band(const std::string& mark, bool previous, bool next) {
    if (mark.empty()) return;
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    const ListBand b = window_band(mark);
    const float y = band_y();
    if (previous) edit_draw_picture(VID_PREVIOUS, 0, b.previous, y, STEP + 2);
    if (next) edit_draw_picture(VID_NEXT, 0, b.next, y, STEP + 2);
    edit_draw_text(FONT_TEXT, b.mark, y - h / 2, mark.c_str(), STEP + 3);
}
// -1 the band's arrow back under `m`, 1 the one on, 0 none (only an arrow drawn)
int band_arrow(POINT m, const std::string& mark, bool previous, bool next) {
    if (mark.empty()) return 0;
    const ListBand b = window_band(mark);
    if (previous && inside(m, b.previous, band_y(), ARROW_W, BUTTON_H)) return -1;
    if (next && inside(m, b.next, band_y(), ARROW_W, BUTTON_H)) return 1;
    return 0;
}

// The palette's page as one reader takes it (643): what it shows, the mark ("" while its objects fit one page) and
// which arrows its band has. shown_objects() with a search typed is the whole search, so a frame's drawing and its
// tips each make one of these and read it, rather than asking for the objects again at every question.
struct PalettePage {
    std::vector<const PaletteObject*> objects;
    std::string mark;
    bool previous = false, next = false;
};
PalettePage palette_page() {
    PalettePage p;
    p.objects = shown_objects();
    const int n = static_cast<int>(p.objects.size()), per = PALETTE_COLUMNS * PALETTE_ROWS;
    if (n <= per) return p;
    TypePages part;
    part.page = g_palette_page;
    p.mark = type_list_mark(part, n, per);
    p.previous = g_palette_page > 0;
    p.next = g_palette_page + 1 < (n + per - 1) / per;
    return p;
}
int palette_arrow_at(POINT m, const PalettePage& p) { return band_arrow(m, p.mark, p.previous, p.next); }

// The palette's arrows in its band (639). Also what a caller outside the panel asks: is one of them under `m`.
bool on_palette_previous(POINT m) { return g_panel == Panel::Palette && palette_arrow_at(m, palette_page()) < 0; }
bool on_palette_next(POINT m) { return g_panel == Panel::Palette && palette_arrow_at(m, palette_page()) > 0; }

// A factory's build list longer than its cells (582): the arrows in its band as the palette's (639); -1 the one
// before, 1 the next, 0 none.
int factory_arrow_at(POINT m) {
    if (g_panel != Panel::Factory) return 0;
    bool previous, next;
    factory_list_arrows(previous, next);
    return band_arrow(m, factory_list_mark(), previous, next);
}

void draw_palette(POINT m) {
    load_palette();
    group_index() = (std::max)(0, (std::min)(group_index(), static_cast<int>(g_groups.size()) - 1));
    // the group's name as the title and ALL OBJECTS / VEHICLES in the strip above it, as the help's
    // pages have CONTENTS there: the two in one title ran past the frame (it holds about 20 letters)
    const std::string group = g_groups.empty() ? "" : g_groups[group_index()];
    const char* header = g_vehicles ? ui_text("VehiclesHeader", "VEHICLES") : ui_text("PaletteHeader", "ALL OBJECTS");
    // while a search is typed: SEARCH as the title, the text typed at the strip's right end (else what to
    // type there), no group chosen
    const bool searching = !g_search.empty();
    draw_frame(VID_MENU_PICTURE, searching ? ui_text("PaletteSearchTitle", "SEARCH")
                                 : group.empty() ? header : ui_text(group.c_str(), group.c_str() + 5));
    const Place p = picture();
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    // the pages' band at the strip's right end (639); ALL OBJECTS / VEHICLES at its left when the two fit side by side,
    // else the band alone - the title names the group (a long header beside a long mark: Hungarian, a search's
    // hundreds; tools/check_lang.py says which)
    const PalettePage page = palette_page();   // the search once for the whole frame's drawing (643)
    const std::string& mark = page.mark;
    const bool header_fits = mark.empty() || p.x + STRIP_X + text_width(FONT_TEXT, header) + LIST_BAND_GAP <= window_band(mark).left;
    if ((!group.empty() || searching) && header_fits) edit_draw_text(FONT_TEXT, p.x + STRIP_X, p.y + STRIP_Y, header, STEP + 3);
    draw_band(mark, page.previous, page.next);
    // (the search's field and magnifier: draw_search, as in the help)
    // the groups in view, the chosen one lit; the small arrows while the list does not fit; the tube as its gauge
    const int hover_group = group_at(m);
    for (int i = list_top(); i < list_top() + list_rows(); ++i) {
        const Place g = group_place(i);
        edit_draw_text((i == group_index() && !searching) || i == hover_group ? FONT_LIT : FONT_TEXT, g.x, g.y,
                       ui_clickable(ui_text(g_groups[i].c_str(), g_groups[i].c_str() + 5)).c_str(), STEP + 3);
    }
    if (group_count() > list_rows()) {
        draw_list_arrow(p.x + LIST_ARROW_X, p.y + LIST_Y + LIST_DY / 2, true, list_top() > 0);
        draw_list_arrow(p.x + LIST_ARROW_X, p.y + LIST_Y + (list_rows() - 0.5f) * LIST_DY, false, list_top() + list_rows() < group_count());
    }
    draw_tube();
    const std::vector<const PaletteObject*>& objects = page.objects;
    const int per = PALETTE_COLUMNS * PALETTE_ROWS;
    const PaletteObject* hover = object_at(m, objects);
    const bool favourites = favourites_page();
    const int hover_place = favourite_cell_at(m);
    // FAVOURITES: the nine places where they are, each with its digit at the top left - an object's icon, an empty
    // place's faint frame, a greyed square with a question mark for a key that finds no object (its mod not in use)
    for (int i = 0; favourites && i < FAVOURITES; ++i) {
        const Place c = cell_place(i);
        const float l = c.x - CELL / 2 + 3, t = c.y - CELL / 2 + 3, r = c.x + CELL / 2 - 3, b = c.y + CELL / 2 - 3;
        const PaletteObject* o = favourite_object(i);
        const bool missing = !o && !g_favourites[i].key.empty();
        if (o) {
            if (o->frame >= 0 && first_look(*o) >= 0) edit_draw_picture(VID_PALETTE_ICONS, o->frame, c.x, c.y, STEP + 2);
            else palette_draw_icon(o->nvid, c.x, c.y, STEP + 2);
            if (i == hover_place) edit_draw_picture(VID_FRAME, 0, c.x, c.y, STEP + 3);
        } else {
            if (missing) edit_fill(l, t, r, b, 0x90404040);
            const uint32_t edge = i == hover_place ? 0xc0f0e080 : 0x60f0e080;
            edit_fill(l, t, r, t + 1, edge);
            edit_fill(l, b - 1, r, b, edge);
            edit_fill(l, t, l + 1, b, edge);
            edit_fill(r - 1, t, r, b, edge);
            if (missing) edit_draw_text(FONT_TEXT, c.x - text_width(FONT_TEXT, "?") / 2, c.y - h / 2, "?", STEP + 3);
        }
    }
    for (int i = 0; i < per && !favourites; ++i) {
        const int k = g_palette_page * per + i;
        if (k >= static_cast<int>(objects.size())) break;
        const Place c = cell_place(i);
        if (objects[k]->frame >= 0 && first_look(*objects[k]) >= 0)   // a kind of a VID: its own icon
            edit_draw_picture(VID_PALETTE_ICONS, objects[k]->frame, c.x, c.y, STEP + 2);
        else
            palette_draw_icon(objects[k]->nvid, c.x, c.y, STEP + 2);
        if (objects[k] == hover) edit_draw_picture(VID_FRAME, 0, c.x, c.y, STEP + 3);
    }
    // under the icons, broken at spaces into lines of NAME_RIGHT: the name of the one under the mouse (and its
    // VID), else the search's: what Enter picks - its VID, then its name lit - or NOTHING FOUND
    std::vector<std::pair<std::string, int>> words;
    const auto add = [&](const std::string& text, int font, bool whole = false) {   // whole: not broken
        if (whole) {
            words.push_back({text, font});
            return;
        }
        size_t a = 0;
        while (a < text.size()) {
            size_t b = text.find(' ', a);
            if (b == std::string::npos) b = text.size();
            if (b > a) words.push_back({text.substr(a, b - a), font});
            a = b + 1;
        }
    };
    if (hover) {
        add(name_of(*hover), FONT_LIT);
        add("(VID " + std::to_string(hover->nvid) + ")", FONT_LIT, true);
        if (const int place = favourite_place(*hover); place >= 0) add("Alt+" + std::to_string(place + 1), FONT_TEXT, true);   // a favourite
        const std::string mod = mods_title_of(hover->nvid);   // a mod's type: which mod, on a line of its own
        if (!mod.empty()) {
            words.push_back({"\n", FONT_TEXT});
            add(ui_printf(ui_format("PaletteFromMod", "mod: %s"), mod.c_str()), FONT_TEXT);
        }
    } else if (hover_place >= 0 && g_favourites[hover_place].key.empty()) {   // (the name's room: 3 lines of 24)
        add(ui_printf(ui_format("PaletteFavouriteEmpty", "place %d: empty - right-click an object"), hover_place + 1), FONT_TEXT);
    } else if (hover_place >= 0) {   // a key that finds no object: what it holds, and why it is grey (2 lines)
        add(favourite_missing(hover_place), FONT_LIT, true);
        words.push_back({"\n", FONT_TEXT});
        add(ui_text("PaletteFavouriteMissing", "its mod is not in use"), FONT_TEXT);
    } else if (searching && objects.empty()) {
        add(ui_text("PaletteNothingFound", "NOTHING FOUND"), FONT_TEXT);
    } else if (searching) {
        add(ui_printf(ui_format("PaletteSearchEnter", "Enter: VID %d"), objects[0]->nvid), FONT_TEXT, true);
        add(name_of(*objects[0]), FONT_LIT);
    }
    float x = p.x + GRID_X, y = p.y + NAME_Y;
    for (const auto& word : words) {
        if (word.first == "\n") {   // the next line
            x = p.x + GRID_X;
            y += NAME_DY;
            continue;
        }
        const float ww = text_width(word.second, word.first.c_str());
        if (x > p.x + GRID_X && x + ww > p.x + NAME_RIGHT) {
            x = p.x + GRID_X;
            y += NAME_DY;
        }
        edit_draw_text(word.second, x, y, word.first.c_str(), STEP + 3);
        x += ww + w;
    }
    const std::vector<ArmyChoice> armies = army_choices();
    if (!armies.empty()) {   // the army of what is placed next, the chosen one underlined
        edit_draw_text(FONT_TEXT, p.x + ARMY_X, p.y + ARMY_Y, ui_text("CtxArmy", "ARMY:"), STEP + 3);
        const ArmyChoice* over = army_at(m, armies);
        for (const ArmyChoice& c : armies) {
            const bool chosen = g_palette_army == c.army;
            edit_draw_text(chosen || &c == over ? FONT_LIT : FONT_TEXT, c.x, c.y, c.text.c_str(), STEP + 3);
            if (chosen) edit_fill(c.x + w, c.y + h + 1, c.x + c.w - w, c.y + h + 3, 0xe0f0e080);   // its words, not the brackets
        }
    }
    // the favourites' digits at their cells' top left, last: an icon drawn after a text covered it - FAVOURITES' nine,
    // and in another group the objects that are favourites
    for (int i = 0; i < per; ++i) {
        int place = -1;
        if (favourites) place = i < FAVOURITES ? i : -1;
        else if (const int k = g_palette_page * per + i; k < static_cast<int>(objects.size())) place = favourite_place(*objects[k]);
        if (place < 0) continue;
        const Place c = cell_place(i);
        // on a dark square (Direct3D, drawn after the icons), so a digit reads over a light icon too
        const float dx = c.x - CELL / 2 + 4, dy = c.y - CELL / 2 + 3;
        if (favourites ? favourite_object(i) != nullptr : true) edit_fill(dx - 1, dy - 1, dx + w + 2, dy + h + 1, 0xc0000000);
        edit_draw_text(favourites && i == hover_place ? FONT_LIT : FONT_TEXT, dx + 1, dy + 1, std::to_string(place + 1).c_str(), STEP + 3);
    }
    draw_close(m);
}

// ---- the search's field and magnifier, in every window ----
//
// The palette (All objects, Vehicles) and the help search: the magnifier in the frame's round socket at the
// window's bottom right and the field under the window light up while a search is typed or the field waits for
// one (a click on either); the field shows the text typed and its cursor, else what to type. The other windows
// (Train arrivals, a factory's panel, Menu) have no search: the magnifier is there grey and dim, as a socket
// that does nothing, and no field (the maintainer's wish, 2026-11-30: the socket not empty but clearly off).
constexpr int LENS_DARK = 0, LENS_LIT = 1, LENS_OFF = 2;   // VID 947's frames

bool window_searches() { return g_panel == Panel::Palette || g_panel == Panel::Help; }
std::string& window_search() { return g_panel == Panel::Help ? g_help_search : g_search; }
bool& window_search_on() { return g_panel == Panel::Help ? g_help_search_on : g_search_on; }
const char* search_hint() {
    return g_panel == Panel::Help ? ui_text("HelpSearchHint", "TYPE A WORD TO FIND") : ui_text("PaletteSearchHint", "TYPE A VID OR A NAME");
}

void draw_search(POINT m) {
    if (g_panel == Panel::Mission) return;   // Mission settings draws its own search (editor_mission_panel.cpp)
    const Place d = device();
    if (!window_searches()) {
        edit_draw_picture(VID_SEARCH_LENS, LENS_OFF, d.x + LENS_X, d.y + LENS_Y, STEP + 2);
        return;
    }
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    const std::string& text = window_search();
    const bool on = window_search_on(), lit = !text.empty() || on;
    edit_draw_picture(VID_SEARCH_LENS, lit || on_lens(m) ? LENS_LIT : LENS_DARK, d.x + LENS_X, d.y + LENS_Y, STEP + 2);
    edit_draw_picture(VID_SEARCH_FIELD, lit ? 1 : 0, d.x + FIELD_X, d.y + FIELD_Y, STEP + 2);
    const float field_x = d.x + FIELD_X - FIELD_W / 2 + FIELD_TEXT, field_y = d.y + FIELD_Y - h / 2;
    const bool blink = GetTickCount() / 400 % 2 == 0;
    if (!text.empty()) {
        const float end = edit_draw_text(FONT_LIT, field_x, field_y, text.c_str(), STEP + 3);
        if (blink) edit_draw_text(FONT_LIT, end, field_y, "_", STEP + 3);
    } else {
        if (on && blink) edit_draw_text(FONT_LIT, field_x, field_y, "_", STEP + 3);
        edit_draw_text(FONT_TEXT, field_x + (on ? 2 * w : 0), field_y, search_hint(), STEP + 3);
    }
}

// ---- input ----

void open(Panel panel) {
    if (panel != Panel::None && panel != Panel::Palette) edit_put_tool_down();   // a window of another task: no placing
    if (g_panel == Panel::Mission && panel != Panel::Mission) mission_panel_closed();
    if (panel == Panel::Mission && g_panel != Panel::Mission) mission_panel_open();
    g_panel = panel;
    if (panel == Panel::Help) {   // on the contents, at the category of the page last read, no search
        load_pages();
        g_page = -1;
        g_help_search.clear();
        g_help_search_on = false;
        g_found_page = g_found_pick = 0;
        g_search_key = false;   // the key that opened it types nothing
    }
    if (panel != Panel::Palette) g_for_train = Panel::None;
    patch::log("panel: %s", panel == Panel::Help ? "help" : panel == Panel::Menu ? "menu" : panel == Panel::Palette ? "palette"
                            : panel == Panel::Arrivals ? "arrivals" : panel == Panel::Factory ? "factory"
                            : panel == Panel::Mission ? "mission settings" : "closed");
}

// The help's page (-1 the contents, before the first page).
void show_page(int page) {
    page = (std::max)(-1, (std::min)(page, static_cast<int>(g_pages.size()) - 1));
    if (page == g_page) return;
    g_page = page;
    if (g_page >= 0) {
        g_help_group = g_page_group[g_page];
        patch::log("panel: help page %d%s", g_page + 1, help_searching() ? " (the search's words marked)" : "");
    } else {
        patch::log(help_searching() ? "panel: help search's list" : "panel: help contents");
    }
}

// The contents, the search put away.
void show_contents() {
    g_help_search.clear();
    g_help_search_on = false;
    show_page(-1);
}

// The arrows, Left / Right, Page Up / Down, the wheel: the help's pages, or the search's list's pages.
void turn_page(int by) {
    if (!found_shown()) return show_page(g_page + by);
    g_found_page = (std::max)(0, (std::min)(g_found_page + by, found_pages() - 1));
    g_found_pick = g_found_page * FOUND_ROWS;
}

// The search's result k opened.
void open_found(int k) {
    const std::vector<HelpFound>& found = help_found();
    if (k < 0 || k >= static_cast<int>(found.size())) return;
    g_found_pick = k;
    show_page(found[k].page);
}

// A character typed in the help: the search's (as palette_char), the list of what it finds shown.
void help_char(WPARAM c) {
    if (c == VK_BACK && !g_help_search.empty()) g_help_search.pop_back();
    else if (c >= 32 && c != 127 && g_help_search.size() < HELP_SEARCH_MAX && !(g_help_search.empty() && c == ' ')) g_help_search += static_cast<char>(c);
    else return;
    g_help_search_on = true;
    g_found_page = g_found_pick = 0;
    g_page = -1;
    patch::log("panel: help search \"%s\" - %u found", g_help_search.c_str(), static_cast<unsigned>(help_found().size()));
    if (!help_found().empty()) patch::log("panel: help search's first: page %d", help_found()[0].page + 1);
}

// ---- the frame's sockets ----
//
// The seven round sockets down the device's left side - where the game's pause menu (menutact.lgc) puts its
// buttons, VID 471 at BTN_X 288, BTN_Y 223 and BTN_DY 47 of its 1024 x 768 screen with the device in its
// middle - hold the same seven in every window (the maintainer's choice of 2026-11-30, "option A"), from the
// top: Mission settings, Undo, Options, Help, the army, Back to the menu and Back to the map; the game's own
// pause menu keeps its own. A socket that means nothing in a window is drawn off. The pictures are VID 948
// (patch_data.make_editor_sockets): the pause menu's notes, restart arrow, options, ?, door and play arrow,
// and for the army the main menu's flag (VID 467) in the armies' colours - the pause menu's face is its
// credits, not an army.
constexpr int VID_SOCKETS = 948, SOCKET_LOOKS = 4, SOCKET_FLAG = 6;   // VID 948: picture * SOCKET_LOOKS + look
enum SocketLook { LOOK_NORMAL, LOOK_CHOSEN, LOOK_MOUSE, LOOK_OFF };   // STAND, STOP_MOVE, GO and OPEN of VID 471
enum Socket { SOCKET_MISSION, SOCKET_UNDO, SOCKET_OPTIONS, SOCKET_HELP, SOCKET_ARMY, SOCKET_BACK, SOCKET_CLOSE, SOCKET_COUNT };
constexpr int SOCKET_PICTURE[SOCKET_COUNT] = {0, 1, 2, 3, SOCKET_FLAG, 4, 5};
constexpr float SOCKET_X = -224, SOCKET_Y = -161, SOCKET_DY = 47, SOCKET_R = 17;   // from the device's middle
constexpr int NO_ARMY = -2;

Place socket_place(int i) {
    const Place d = device();
    return {d.x + SOCKET_X, d.y + SOCKET_Y + i * SOCKET_DY};
}

int socket_at(POINT m) {
    for (int i = 0; i < SOCKET_COUNT; ++i)
        if (on_circle(m, socket_place(i), SOCKET_R)) return i;
    return -1;
}

// The army the window's socket shows and steps: the palette's army row (-1 as in the missions), an
// arrival's WHO; NO_ARMY where the window has none (Help, Menu, a factory, the Arrivals list).
int window_army() {
    if (g_panel == Panel::Palette) return g_palette_army;
    if (g_panel == Panel::Arrivals) return arrivals_army() >= 0 ? arrivals_army() : NO_ARMY;
    return NO_ARMY;
}

// The next army: as in the missions (All objects only), ours, the enemy's, the neutrals', the pirates', and
// round again - the row's own choices in its order.
void step_army() {
    if (g_panel == Panel::Palette) {
        int& army = g_palette_army;
        army = army >= 3 ? -1 : army + 1;
        patch::log("panel: palette army %d (the socket)", army);
    } else if (g_panel == Panel::Arrivals) {
        arrivals_step_army();
        patch::log("panel: arrival army %d (the socket)", arrivals_army());
    }
}

// The colour army `army` shows on this map: its own, but with the player's side taken (Mission settings) army 0
// in that side's colour and that side's army in the game's green - as set_army_gammas colours the units.
int army_colour(int army) {
    const int side = mission_player_side() & 3;
    return side && army == 0 ? side : side && army == side ? 0 : army;
}

// The help page of the window (its file in maps\editor_help\edithelp.lst), -1 none: the contents.
int window_help_page() {
    const char* file = g_panel == Panel::Palette    ? "maps\\editor_help\\edithelp8.txt"    // ALL OBJECTS AND DECALS
                       : g_panel == Panel::Arrivals ? "maps\\editor_help\\edithelp13.txt"   // TRAIN ARRIVALS
                       : g_panel == Panel::Factory  ? "maps\\editor_help\\edithelp14.txt"   // WHAT A FACTORY BUILDS
                       : g_panel == Panel::Menu     ? "maps\\editor_help\\edithelp10.txt"   // SAVING AND PLAYING (the Menu panel's commands)
                       : g_panel == Panel::Mission  ? mission_panel_help_file()   // THE MISSION, WIN CONDITIONS 45
                                                    : nullptr;
    if (!file) return -1;
    load_pages();
    for (size_t i = 0; i < g_page_files.size(); ++i)
        if (_stricmp(g_page_files[i].c_str(), file) == 0) return static_cast<int>(i);
    return -1;
}

bool socket_on(int i) {
    switch (i) {
    case SOCKET_UNDO: return edit_can_undo();
    case SOCKET_OPTIONS: return false;   // the game's settings page cannot be opened over the held level
    case SOCKET_ARMY: return window_army() != NO_ARMY;
    default: return true;
    }
}

// The frame of VID 948 socket i shows: off, else lit under the mouse; the army's flag in the colour of the army
// chosen (lit as the pause menu's open page; as in the missions the flag as it is), and the help's ? in the
// help itself lit the same way.
int socket_frame(int i, POINT m) {
    int picture = SOCKET_PICTURE[i];
    if (!socket_on(i)) return picture * SOCKET_LOOKS + LOOK_OFF;
    const bool over = socket_at(m) == i;
    int look = over ? LOOK_MOUSE : LOOK_NORMAL;
    if (i == SOCKET_ARMY && window_army() >= 0) {
        picture = SOCKET_FLAG + army_colour(window_army());
        if (!over) look = LOOK_CHOSEN;
    }
    if (i == SOCKET_HELP && g_panel == Panel::Help) look = LOOK_CHOSEN;
    if (i == SOCKET_MISSION && g_panel == Panel::Mission && !over) look = LOOK_CHOSEN;   // its own window
    return picture * SOCKET_LOOKS + look;
}

void draw_sockets(POINT m) {
    for (int i = 0; i < SOCKET_COUNT; ++i) {
        const Place s = socket_place(i);
        edit_draw_picture(VID_SOCKETS, socket_frame(i, m), s.x, s.y, STEP + 2);
    }
}

// The window menu's command, as the Menu panel's rows send it.
void post_command(HWND window, int id) {
    patch::log("panel: command %d (a socket)", id);
    PostMessageA(window, WM_COMMAND, MAKEWPARAM(id, 0), 0);
}

// A click on socket i (one that is off does nothing).
void socket_click(HWND window, int i) {
    if (!socket_on(i)) return;
    patch::log("panel: socket %d", i + 1);
    switch (i) {
    case SOCKET_MISSION:   // the window of Mission settings (this window closes first, as the Menu panel's row closes it)
        if (g_panel == Panel::Mission) break;
        open(Panel::None);
        post_command(window, ID_MISSION);
        break;
    case SOCKET_UNDO:   // the window stays: the Arrivals and factory panels show the step undone
        post_command(window, ID_UNDO);
        break;
    case SOCKET_HELP:   // the help on the window's page; in the help, its contents
        if (g_panel == Panel::Help) {
            show_contents();
        } else {
            const int page = window_help_page();
            open(Panel::Help);
            if (page >= 0) show_page(page);
        }
        break;
    case SOCKET_ARMY:
        step_army();
        break;
    case SOCKET_BACK:   // the Menu panel's BACK TO THE MENU: it asks whether to save the changes first
        open(Panel::None);
        post_command(window, ID_BACK);
        break;
    case SOCKET_CLOSE:   // as BACK TO THE MAP: the Vehicles palette of a train goes back to the train's panel
        open(g_for_train);
        break;
    }
}

// The status line's words for the socket under the mouse.
const char* socket_tip(int i) {
    static std::string text;
    switch (i) {
    case SOCKET_MISSION: return ui_text("SocketMission", "Mission settings");
    case SOCKET_UNDO:
        return edit_can_undo() ? ui_text("SocketUndo", "Undo (Ctrl+Z)") : ui_text("SocketUndoNone", "Undo: nothing to undo");
    case SOCKET_OPTIONS:
        return ui_text("SocketOptions", "Options: the game's settings page - in the main menu, or Esc while the level runs (Ctrl+R)");
    case SOCKET_HELP:
        return g_panel == Panel::Help ? ui_text("SocketHelpContents", "Help: the contents") : ui_text("SocketHelp", "Help on this window (F1)");
    case SOCKET_ARMY: {
        const int army = window_army();
        if (army == NO_ARMY) return ui_text("SocketArmyNone", "Army: this window has none");
        const char* name = army < 0 ? ui_text("PaletteArmyMissions", "AS IN THE MISSIONS") : ui_text(ARMY_KEYS[army & 3], ARMY_WORDS[army & 3]);
        text = g_panel == Panel::Arrivals ? ui_printf(ui_format("SocketArmyArrival", "Whose train arrives: %s - a click: the next army"), name)
                                          : ui_printf(ui_format("SocketArmy", "Army of what is placed next: %s - a click: the next army"), name);
        return text.c_str();
    }
    case SOCKET_BACK: return ui_text("SocketBack", "Back to the menu (asks first - with changes, whether to save them)");
    case SOCKET_CLOSE: return ui_text("SocketClose", "Back to the map");
    }
    return nullptr;
}

// A click on the help: a category or a page of the contents, a result of the search, CONTENTS, the
// search's magnifier or field (the field waits for a key; again: not).
void help_click(POINT m) {
    if (found_shown() && found_at(m) >= 0) open_found(found_at(m));
    else if (on_contents(m)) show_contents();
    else if (on_lens(m) || on_field(m)) {
        g_help_search_on = help_searching() || !g_help_search_on;
        patch::log("panel: help search %s", g_help_search_on ? "on" : "off");
    }
    else if (g_page < 0 && !help_searching() && help_group_at(m) >= 0) g_help_group = help_group_at(m);
    else if (g_page < 0 && !help_searching() && help_page_at(m) >= 0) show_page(help_page_at(m));
}

void run(HWND window, int i) {
    open(Panel::None);
    patch::log("panel: command %s (%d)", COMMANDS[i].english, COMMANDS[i].id);
    PostMessageA(window, WM_COMMAND, MAKEWPARAM(COMMANDS[i].id, 0), 0);
}

}  // namespace

bool panel_open() { return g_panel != Panel::None; }
void panel_draw_open(POINT m);   // below

// editor_edit.cpp, after the bar: the two buttons and the open panel.
void edit_texts_begin();   // editor_edit.cpp: the panel's texts under one lock, after its pictures
void edit_texts_end();

void panel_draw(POINT m) {
    edit_texts_begin();
    panel_draw_open(m);
    edit_texts_end();
    if (g_panel == Panel::Factory) factory_draw_after();
}

void panel_draw_open(POINT m) {
    const Place h = help_button(), n = menu_button();
    edit_draw_picture(VID_HELP_BUTTON, g_panel == Panel::Help || on_circle(m, h, HELP_R) ? 1 : 0, h.x, h.y, 3);
    edit_draw_picture(VID_MENU_BUTTON, g_panel == Panel::Menu || on_circle(m, n, MENU_R) ? 1 : 0, n.x, n.y, 3);
    if (g_panel == Panel::Help) draw_help(m);
    else if (g_panel == Panel::Menu) draw_menu(m);
    else if (g_panel == Panel::Palette) draw_palette(m);
    else if (g_panel == Panel::Arrivals) {
        arrivals_draw(m);
        draw_close(m);
        if (arrivals_has_back()) {   // the arrow back to the list of arrivals
            const Place p = picture();
            edit_draw_picture(VID_PREVIOUS, 0, p.x + PREVIOUS_X, p.y + BUTTONS_Y, STEP + 2);
        }
    } else if (g_panel == Panel::Mission) {
        mission_panel_draw(m);
        draw_close(m);
    } else if (g_panel == Panel::Factory) {
        factory_draw(m);
        draw_close(m);
        const Place p = picture();
        bool previous, next;   // the build list's pages (582): their band in the strip (639)
        factory_list_arrows(previous, next);
        draw_band(factory_list_mark(), previous, next);
        if (factory_has_back())   // the arrow back to the queue, on the bottom bar as every window's way back
            edit_draw_picture(VID_PREVIOUS, 0, p.x + PREVIOUS_X, p.y + BUTTONS_Y, STEP + 2);
    }
    if (g_panel != Panel::None) {   // the frame's seven sockets and the search's magnifier, in every window
        draw_sockets(m);
        draw_search(m);
    }
}

namespace {
const char* window_tip(POINT m);   // the words of the windows' other controls (the hints beside them, below)
}

// The name of the button under the mouse for the status line, or nullptr; in the Menu panel, what the
// two ways of trying the map do (Options > Run the level and File > Play the map).
bool panel_on_help(POINT m) { return on_circle(m, help_button(), HELP_R); }
bool panel_on_menu(POINT m) { return on_circle(m, menu_button(), MENU_R); }

const char* panel_tip(POINT m) {
    if (on_circle(m, help_button(), HELP_R)) return ui_text("ButtonHelp", "Help (F1)");
    if (on_circle(m, menu_button(), MENU_R)) return ui_text("ButtonMenu", "Menu");
    if (g_panel != Panel::None && socket_at(m) >= 0) return socket_tip(socket_at(m));
    if (g_panel == Panel::Mission)
        if (const char* tip = mission_panel_tip(m)) return tip;
    if (window_searches() && (on_lens(m) || on_field(m))) return search_hint();
    if (g_panel != Panel::None && on_lens(m)) return ui_text("SearchNone", "Search: this window has none");
    if (g_panel == Panel::Menu) {
        const int row = row_at(m);
        if (row >= 0 && COMMANDS[row].id == ID_RUN)
            return ui_text("TipRun", "Quick test here (Ctrl+R): runs the map as it is now in this window and saves nothing; Ctrl+R comes "
                                     "back to the edits");
        if (row >= 0 && COMMANDS[row].id == ID_CHECK_TRACK)
            return ui_text("TipCheckTrack", "Check the track: the places where rails look joined but are not, one by one - J the next, Esc done");
        if (row >= 0 && COMMANDS[row].id == ID_MIRROR)
            return ui_text("TipMirror", "Mirror (Ctrl+M): what is selected, left-right - its rails, trains and lines with it; Ctrl+Shift+M "
                                        "top-bottom; with nothing selected, the copy for Ctrl+V");
        if (row >= 0 && COMMANDS[row].id == ID_MAP_PICTURE)
            return ui_text("TipMapPicture", "The whole map as one picture, a pixel of the map a pixel of the picture, as it is drawn now: "
                                            "Screens\\<map>-<date>.png in the game folder");
        if (row >= 0 && COMMANDS[row].id == ID_FILES)
            return ui_text("TipFiles", "Rename the map (its folder and files) or delete it");
        if (on_wheel(m))
            return ui_text("TipWheel", "The mouse wheel over the map. ZOOM: the wheel zooms, Ctrl+wheel turns, sizes the brush or sets "
                                       "the ramp. TOOL: the other way round. A click swaps them");
        if (on_hints(m))
            return ui_text("TipHints", "A few words beside the cursor when it rests: the keys of the tool; a click turns them off or on");
        if (row >= 0 && COMMANDS[row].id == ID_PLAY)
            return ui_text("TipPlay", "Play the saved map: the game starts again at the map's briefing, as a player sees it, and "
                                      "then the play (asks to save first); at the end you are back in the editor");
    }
    return window_tip(m);
}

namespace {
// The palette's object picked (a click on its icon, Enter on the search's first).
void palette_pick(const PaletteObject* o) {
    if (g_for_train != Panel::None && !vehicle_group(o->group)) {   // FAVOURITES' object that is no car: not for a train
        edit_message_line(ui_text("MsgFavouriteNotCar", "not a car - a train takes only the Vehicles' cars"));
        return;
    }
    patch::log("panel: palette picks VID %d%s%s", o->nvid,
               first_look(*o) >= 0 ? ui_printf(" (%s, look %d)", o->english.c_str(), first_look(*o)).c_str() : "",
               g_search.empty() ? "" : " (the search's)");
    g_search.clear();
    g_search_on = false;
    if (g_for_train != Panel::None) {   // a car for the train of the panel it came from
        const Panel back = g_for_train;
        open(back);
        if (back == Panel::Arrivals) arrivals_add_car(o->nvid);
        else factory_add_car(o->nvid);
    } else {
        open(Panel::None);
        edit_pick_object(o->nvid, o->army, first_look(*o));   // in the army of the row (palette_army); a kind: its first look
    }
}

// A character typed in the palette: the search's (a printable one or Backspace), when its key went down there.
void palette_char(WPARAM c) {
    if (!g_search_key) return;
    g_search_key = false;
    if (c == VK_BACK && !g_search.empty()) g_search.pop_back();
    else if (c >= 32 && c != 127 && g_search.size() < SEARCH_MAX && !(g_search.empty() && c == ' ')) g_search += static_cast<char>(c);
    else return;
    g_search_on = true;   // emptied by Backspace, the field still waits for a key
    g_palette_page = 0;
    patch::log("panel: palette search \"%s\" - %u found", g_search.c_str(), static_cast<unsigned>(search_objects().size()));
}
}  // namespace

// editor_edit.cpp's edit_message first: true when the message was the panel's. While a panel is
// open every click and key is.
bool panel_message(HWND window, UINT m, WPARAM w, POINT mouse) {
    if (g_panel == Panel::None) {
        if (m == WM_LBUTTONDOWN && on_circle(mouse, help_button(), HELP_R)) open(Panel::Help);
        else if (m == WM_LBUTTONDOWN && on_circle(mouse, menu_button(), MENU_R)) open(Panel::Menu);
        else if (m == WM_KEYDOWN && w == VK_F1) open(Panel::Help);
        else if (m == WM_KEYDOWN && w == VK_ESCAPE && !edit_arrival_picking()) {
            if (!edit_escape()) open(Panel::Menu);   // Esc opens Menu when no panel is open and nothing is under way
        }
        else return false;
        return true;
    }
    // Check the track: J (Shift+J) goes on to the next place also while a panel is open
    if (m == WM_KEYDOWN && w == 'J' && edit_check_on() && GetKeyState(VK_CONTROL) >= 0) {
        edit_check_step(GetKeyState(VK_SHIFT) < 0 ? -1 : 1);
        return true;
    }
    // the Arrivals panel's changes are steps of the editor's history: Ctrl+Z / Ctrl+Y go there - with Ctrl as the editor
    // knows it (the keyboard, or its own messages: a key sent to the window, as the tests send it, does not change the
    // keyboard's state), or the window took the Z and its character typed a "z" into Mission settings' search
    if ((g_panel == Panel::Arrivals || g_panel == Panel::Factory || g_panel == Panel::Mission) && (m == WM_KEYDOWN || m == WM_KEYUP) &&
        (w == VK_CONTROL || ((w == 'Z' || w == 'Y') && edit_ctrl_down())))
        return false;
    // the Mission settings window first (its rows, typing, its pages); the sockets, BACK TO THE MAP, Esc to close
    // and the right button below as in every window
    if (g_panel == Panel::Mission && !(m == WM_LBUTTONDOWN && (on_close(mouse) || socket_at(mouse) >= 0)) &&
        mission_panel_message(m, w, mouse))
        return true;
    switch (m) {
    case WM_LBUTTONDOWN:
        if (on_circle(mouse, help_button(), HELP_R)) open(g_panel == Panel::Help ? Panel::None : Panel::Help);
        else if (on_circle(mouse, menu_button(), MENU_R)) open(g_panel == Panel::Menu ? Panel::None : Panel::Menu);
        else if (on_close(mouse)) open(g_for_train);
        else if (socket_at(mouse) >= 0) socket_click(window, socket_at(mouse));
        else if (on_previous(mouse) && g_panel == Panel::Arrivals) arrivals_back();
        else if (factory_arrow_at(mouse)) factory_list_turn(factory_arrow_at(mouse));
        else if (on_previous(mouse) && g_panel == Panel::Factory) factory_back();
        else if (on_previous(mouse)) turn_page(-1);
        else if (on_next(mouse)) turn_page(1);
        else if (g_panel == Panel::Menu && on_hints(mouse)) {
            edit_set_hints(!edit_hints_on());
            patch::log("panel: hints under the cursor %s", edit_hints_on() ? "on" : "off");
        }
        else if (g_panel == Panel::Menu && on_wheel(mouse)) {
            edit_set_wheel_swapped(!edit_wheel_swapped());
            patch::log("panel: the wheel over the map: %s", edit_wheel_swapped() ? "the tools' - Ctrl+wheel zooms" : "the zoom - Ctrl+wheel the tools'");
        }
        else if (g_panel == Panel::Menu && row_at(mouse) >= 0) run(window, row_at(mouse));
        else if (g_panel == Panel::Help) help_click(mouse);
        else if (g_panel == Panel::Arrivals) arrivals_click(mouse);
        else if (g_panel == Panel::Factory) factory_click(mouse);
        else if (g_panel == Panel::Palette) {
            if (on_palette_previous(mouse)) --g_palette_page;
            else if (on_palette_next(mouse)) ++g_palette_page;
            else if (const ArmyChoice* a = army_at(mouse, army_choices())) {
                g_palette_army = a->army;
                patch::log("panel: palette army %d", a->army);
            } else if (group_at(mouse) >= 0) {
                group_index() = group_at(mouse);
                g_palette_page = 0;
                g_search.clear();
                g_search_on = false;
            } else if (list_arrow_at(mouse)) {
                list_scroll_to(list_top() + list_arrow_at(mouse));
            } else if (on_tube(mouse)) {   // the liquid's surface brought to the mouse, and dragged
                g_tube_drag = true;
                tube_follow(static_cast<float>(mouse.y));
            } else if (on_lens(mouse) || on_field(mouse)) {   // the search: the field waits for a key (again: not)
                g_search_on = !g_search.empty() || !g_search_on;
                patch::log("panel: palette search %s", g_search_on ? "on" : "off");
            } else if (const PaletteObject* o = object_at(mouse)) {
                palette_pick(o);
            } else if (favourite_cell_at(mouse) >= 0) {   // an empty or a greyed place picks nothing
                const int i = favourite_cell_at(mouse);
                if (g_favourites[i].key.empty())
                    edit_message_line(ui_printf(ui_format("MsgFavouriteEmpty", "favourite %d is empty"), i + 1));
                else
                    edit_message_line(ui_printf(ui_format("MsgFavouriteMissing", "favourite %d: %s - its mod is not in use"), i + 1,
                                                favourite_missing(i).c_str()));
            }
        }
        return true;
    case WM_MOUSEMOVE:   // the tube's liquid dragged; the view still scrolls at the edge as usual
        if (g_panel == Panel::Palette && g_tube_drag) tube_follow(static_cast<float>(mouse.y));
        return false;
    case WM_RBUTTONDOWN:
        // the palette's object: into the favourites' first empty place, or out of them; a greyed place: out
        if (g_panel == Panel::Palette && object_at(mouse)) favourite_toggle(*object_at(mouse));
        else if (g_panel == Panel::Palette && favourite_cell_at(mouse) >= 0) favourite_clear(favourite_cell_at(mouse));
        else if (g_panel == Panel::Help && g_page >= 0) show_page(-1);   // a help page: back to the contents (the search's list)
        else if (found_shown()) show_contents();                    // the search's list: the search put away
        else if (!(g_panel == Panel::Arrivals && arrivals_back()) && !(g_panel == Panel::Factory && factory_back())) open(g_for_train);
        return true;
    case WM_MOUSEWHEEL:
        if (g_panel == Panel::Help) turn_page(GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1);
        if (g_panel == Panel::Palette && (on_list(mouse) || on_tube(mouse)))   // the group list
            list_scroll_to(list_top() + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1));
        else if (g_panel == Panel::Palette)   // the icons' pages
            g_palette_page = (std::max)(0, (std::min)(g_palette_page + (GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1), shown_pages() - 1));
        else if (g_panel == Panel::Factory)   // the build list's pages, with the pointer over its cells (582)
            factory_wheel(mouse, GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1);
        else if (g_panel == Panel::Arrivals)   // the held [+ CAR]'s strip (582)
            arrivals_wheel(mouse, GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1);
        return true;
    case WM_KEYDOWN:
        if (window_searches()) g_search_key = true;   // the character of this key goes to the search (palette, help)
        if (g_panel == Panel::Palette && w == VK_ESCAPE && (!g_search.empty() || g_search_on)) {   // Esc: the search first
            g_search.clear();
            g_search_on = false;
        }
        else if (g_panel == Panel::Palette && w == VK_RETURN && !g_search.empty()) {
            const std::vector<const PaletteObject*> found = search_objects();
            if (!found.empty()) palette_pick(found[0]);
        } else if (g_panel == Panel::Help && g_page < 0 && w == VK_ESCAPE && (help_searching() || g_help_search_on)) {
            show_contents();   // the search's list (or the field waiting): the search put away first
        } else if (found_shown() && w == VK_RETURN) {
            open_found(g_found_pick);
        } else if (found_shown() && (w == VK_UP || w == VK_DOWN)) {   // the result Enter opens
            g_found_pick = (std::max)(0, (std::min)(g_found_pick + (w == VK_UP ? -1 : 1), static_cast<int>(help_found().size()) - 1));
            g_found_page = g_found_pick / FOUND_ROWS;
        } else if (w == VK_ESCAPE) {
            // Esc toggles the Menu panel: opens it when no panel is open, closes it when Menu is open,
            // closes Help/Palette without opening Menu (a help page goes back to the contents first)
            if (g_panel == Panel::None) open(Panel::Menu);
            else if (g_panel == Panel::Menu) open(Panel::None);
            else if (g_panel == Panel::Help && g_page >= 0) show_page(-1);   // the contents, or the search's list
            else if (!(g_panel == Panel::Arrivals && arrivals_back()) && !(g_panel == Panel::Factory && factory_back())) open(g_for_train);   // Help, Palette, Arrivals, Factory: close without opening Menu
        } else if (w == VK_F1) open(Panel::None);
        else if (g_panel == Panel::Help && g_page < 0 && (w == VK_UP || w == VK_DOWN))   // the contents' categories
            g_help_group = (std::max)(0, (std::min)(g_help_group + (w == VK_UP ? -1 : 1), static_cast<int>(g_help_groups.size()) - 1));
        else if (g_panel == Panel::Help && g_page < 0 && w == VK_RETURN && !group_pages(g_help_group).empty())
            show_page(group_pages(g_help_group)[0]);
        else if (g_panel == Panel::Help && (w == VK_LEFT || w == VK_PRIOR || w == VK_UP)) turn_page(-1);
        else if (g_panel == Panel::Help && (w == VK_RIGHT || w == VK_NEXT || w == VK_DOWN)) turn_page(1);
        else if (g_panel == Panel::Palette && (w == VK_UP || w == VK_DOWN)) {
            group_index() = (std::max)(0, (std::min)(group_index() + (w == VK_UP ? -1 : 1), static_cast<int>(g_groups.size()) - 1));
            g_palette_page = 0;
            g_search.clear();
            g_search_on = false;
            list_show_chosen();
        } else if (g_panel == Panel::Palette && (w == VK_LEFT || w == VK_PRIOR)) g_palette_page = (std::max)(0, g_palette_page - 1);
        else if (g_panel == Panel::Palette && (w == VK_RIGHT || w == VK_NEXT))
            g_palette_page = (std::min)(shown_pages() - 1, g_palette_page + 1);
        return true;
    case WM_LBUTTONUP:   // a car held down in the Arrivals or a factory's panel: its click, or the strip's unit
        g_tube_drag = false;
        if (g_panel == Panel::Arrivals) arrivals_release(mouse);
        else if (g_panel == Panel::Factory) factory_release(mouse);
        return true;
    case WM_CHAR:
        if (g_panel == Panel::Palette) palette_char(w);
        else if (g_panel == Panel::Help && g_search_key) {
            g_search_key = false;
            help_char(w);
        }
        return true;
    case WM_RBUTTONUP:
    case WM_KEYUP:
        return true;
    default:
        return false;   // the mouse moves (the view scrolls at the edge as usual)
    }
}

// ---- the notice of a save ----
//
// After every save (Ctrl+S, Save map, the write of Run the level into the map's own file and Play the
// map, a Yes to "Save the changes?") SAVED in the menu titles' font in the middle of the view, the map's file under it
// in the menu font when it was saved under a name, on a dark box that fades (over the held level
// only: a running level's lighting turns the box light); 1.5 s from the first frame drawn after the
// save (Run the level loads the level first), in front of everything and taking no input. The
// menus' click (SFX 24, PlaySFX(24) of menu.lgc) sounds with it. Play the map starts the game again
// right after its save, so only the click is heard there.
// The same box says other short news of the editor (`panel_notice`): CHECK THE TRACK with nothing to report
// ("THE TRACK IS FINE" and what was checked), for a little longer.

namespace {
constexpr uintptr_t G_SOUND = 0x5d3a54, PLAY_SFX = 0x4447e0;   // g_sound; PlaySFX(g_sound, nsfx, 0, 0)
using PlaySfx_t = void(__fastcall*)(void* sound, void* edx, int nsfx, int a, int b);
constexpr int SFX_CLICK = 24, SAVED_STEP = 20;
constexpr DWORD SAVED_TIME = 1500, SAVED_FADE = 400;
constexpr float SAVED_PAD_X = 28, SAVED_PAD_Y = 14, SAVED_GAP = 8;
bool g_saved_new = false;   // to be shown from the next frame drawn
DWORD g_saved_at = 0;       // the frame it was first drawn, 0 when not shown
DWORD g_saved_time = SAVED_TIME;
std::string g_saved_title;  // empty: SAVED
std::string g_saved_file;
std::vector<std::string> g_saved_more;   // the lines under the file: the mods the map uses, a mod found nowhere
constexpr DWORD SAVED_MODS_TIME = 2500, SAVED_WARNING_TIME = 4000;
constexpr size_t SAVED_LINE_CHARS = 72;   // a longer list of mods ends in "..." (the status line has it whole)
}  // namespace

// editor.cpp's save_map: the map was saved into `file` (not Run the level's copy in its scratch folder,
// which saves nothing for the user).
void panel_saved(const std::string& file) {
    g_saved_new = true;
    g_saved_title.clear();
    g_saved_time = SAVED_TIME;
    g_saved_file = file;
    g_saved_more.clear();
    if (void* sound = *reinterpret_cast<void**>(G_SOUND)) reinterpret_cast<PlaySfx_t>(PLAY_SFX)(sound, nullptr, SFX_CLICK, 0, 0);
}

// After panel_saved: the mods the saved map uses ("uses mods: ...") and the warning of a mod that is nowhere as files,
// under the file - the box stays longer, longer still with a warning to read. Empty: no line.
void panel_saved_lines(const std::string& mods, const std::string& warning) {
    const auto add = [](const std::string& line, DWORD time) {
        if (line.empty()) return;
        g_saved_more.push_back(line.size() > SAVED_LINE_CHARS ? line.substr(0, SAVED_LINE_CHARS - 3) + "..." : line);
        g_saved_time = (std::max)(g_saved_time, time);
    };
    add(mods, SAVED_MODS_TIME);
    add(warning, SAVED_WARNING_TIME);
}

// Another short news in the save's box: `title` in the menu titles' font, `line` under it, for `time` ms.
void panel_notice(const std::string& title, const std::string& line, DWORD time) {
    g_saved_new = true;
    g_saved_title = title;
    g_saved_time = time;
    g_saved_file = line;
    g_saved_more.clear();
    if (void* sound = *reinterpret_cast<void**>(G_SOUND)) reinterpret_cast<PlaySfx_t>(PLAY_SFX)(sound, nullptr, SFX_CLICK, 0, 0);
}

// editor_edit.cpp's DrawScene_editor: every frame drawn, the level held or running.
void panel_draw_saved() {
    if (g_saved_new) {
        g_saved_new = false;
        g_saved_at = GetTickCount();
    }
    if (!g_saved_at) return;
    const DWORD age = GetTickCount() - g_saved_at;
    if (age >= g_saved_time) {
        g_saved_at = 0;
        return;
    }
    const char* saved = g_saved_title.empty() ? ui_text("SavedNotice", "SAVED") : g_saved_title.c_str();
    float tw, th, w, h;
    edit_font_size(FONT_TITLE, tw, th);
    edit_font_size(FONT_TEXT, w, h);
    float widest = (std::max)(text_width(FONT_TITLE, saved), text_width(FONT_TEXT, g_saved_file.c_str()));
    for (const std::string& line : g_saved_more) widest = (std::max)(widest, text_width(FONT_TEXT, line.c_str()));
    const float width = widest + 2 * SAVED_PAD_X;
    const float height = th + (g_saved_file.empty() ? 0 : SAVED_GAP + h) + g_saved_more.size() * h + 2 * SAVED_PAD_Y;
    const Place d = device();
    const float l = d.x - width / 2, t = d.y - height / 2, r = d.x + width / 2, b = d.y + height / 2;
    const float fade = age + SAVED_FADE > g_saved_time ? static_cast<float>(g_saved_time - age) / SAVED_FADE : 1.0f;
    const uint32_t box = static_cast<uint32_t>(0xd0 * fade) << 24, edge = static_cast<uint32_t>(0xf0 * fade) << 24 | 0xf0e080;
    if (editor_level_held()) {
        edit_fill(l, t, r, b, box);
        edit_fill(l, t, r, t + 2, edge);
        edit_fill(l, b - 2, r, b, edge);
        edit_fill(l, t, l + 2, b, edge);
        edit_fill(r - 2, t, r, b, edge);
    }
    edit_draw_text(FONT_TITLE, d.x - text_width(FONT_TITLE, saved) / 2, t + SAVED_PAD_Y, saved, SAVED_STEP);
    if (!g_saved_file.empty())
        edit_draw_text(FONT_TEXT, d.x - text_width(FONT_TEXT, g_saved_file.c_str()) / 2, t + SAVED_PAD_Y + th + SAVED_GAP,
                       g_saved_file.c_str(), SAVED_STEP);
    for (size_t i = 0; i < g_saved_more.size(); ++i)   // the mods the map uses, under the file
        edit_draw_text(FONT_TEXT, d.x - text_width(FONT_TEXT, g_saved_more[i].c_str()) / 2,
                       t + SAVED_PAD_Y + th + (g_saved_file.empty() ? 0 : SAVED_GAP + h) + i * h, g_saved_more[i].c_str(), SAVED_STEP);
}

// The army the palette's row sets for what it places (0 All objects, 1 Vehicles; -1: the one the
// missions give the object), and A in the Place tool setting it.
int panel_palette_army(int) { return g_palette_army; }   // one for both palettes (`which` kept for the callers)
void panel_set_palette_army(int, int army) { g_palette_army = army; }

// A level goes (editor.cpp's edit_reset): no panel over the next one.
void panel_reset() {
    if (g_panel == Panel::Mission) mission_panel_reset();
    g_panel = Panel::None;
    g_for_train = Panel::None;
}

// The palette (the bar's "All objects", editor_edit.cpp), or with `vehicles` the cars' (the bar's
// "Vehicles": the groups GroupTrain...).
void panel_open_palette(bool vehicles) {
    g_for_train = Panel::None;
    g_search.clear();
    g_search_on = false;
    g_tube_drag = false;
    g_search_key = false;   // the key that opened it (the bar's 0) types nothing
    load_palette();
    show_groups(vehicles);
    group_index() = (std::max)(0, (std::min)(group_index(), static_cast<int>(g_groups.size()) - 1));
    list_show_chosen();
    open(Panel::Palette);
}

// The objects of a group of the list (its key), in the list's order; empty when there is no such
// group. editor_edit.cpp's decals are GroupDecals: the one list the Decals tool and the palette share.
std::vector<int> panel_group_nvids(const char* group) {
    load_palette();
    std::vector<int> out;
    for (const PaletteObject& o : g_palette)
        if (o.group == group) out.push_back(o.nvid);
    return out;
}

// The quick strip above the bar (editor_edit.cpp): the objects of the group chosen in the All objects
// palette (which 0), or every vehicle, group after group (which 1: 23 of them, so the palette window's
// group does not narrow it); the army the missions give each, the strip's name (the group's, VEHICLES
// for the vehicles) and each object's group name.
void panel_strip(int which, std::vector<int>& nvids, std::vector<int>& armies, std::string& name,
                 std::vector<std::string>& group_names, std::vector<int>& looks) {
    load_palette();
    nvids.clear();
    armies.clear();
    looks.clear();
    name.clear();
    group_names.clear();
    if (!(which & 1) && g_strip_decals) {   // [ and ]: the Decals tool's list, DECORATIONS
        name = ui_text(DECALS_GROUP, "DECORATIONS");
        for (const PaletteObject& o : g_palette)
            if (o.group == DECALS_GROUP) {
                // a decal whose VID has kinds (issue 513: the blue bush 121, the road posts 871) is its kinds here, at
                // its place in the list, as in its land's group - the whole VID's entry only where they do not apply
                bool kinds = false;
                for (const PaletteObject& k : g_palette)
                    if (k.nvid == o.nvid && kinds_apply(k)) {
                        nvids.push_back(o.nvid);
                        armies.push_back(o.army);
                        looks.push_back(k.looks[0]);
                        group_names.push_back(name);
                        kinds = true;
                    }
                if (kinds) continue;
                nvids.push_back(o.nvid);
                armies.push_back(o.army);
                looks.push_back(-1);
                group_names.push_back(name);
            }
        return;
    }
    const std::vector<std::string> groups = groups_of(which & 1);
    if (groups.empty()) return;
    const int g = (std::max)(0, (std::min)(g_group_of[which & 1], static_cast<int>(groups.size()) - 1));
    if (!(which & 1) && groups[g] == FAVOURITES_GROUP) {   // the nine places, each where it is: -1 an empty one, -2 a greyed one
        name = ui_text(FAVOURITES_GROUP, "FAVOURITES");
        for (int i = 0; i < FAVOURITES; ++i) {
            const PaletteObject* o = favourite_object(i);
            nvids.push_back(o ? o->nvid : g_favourites[i].key.empty() ? -1 : -2);
            armies.push_back(o ? o->army : 0);
            looks.push_back(o ? first_look(*o) : -1);
            group_names.push_back(name);
        }
        return;
    }
    for (const std::string& group : groups) {
        if (group == FAVOURITES_GROUP) continue;   // the vehicles' strip: every car once, in its own group
        if (!(which & 1) && group != groups[g]) continue;
        const std::string shown = ui_text(group.c_str(), group.c_str() + 5);
        for (const PaletteObject& o : g_palette)
            if (o.group == group && entry_shown(o)) {
                nvids.push_back(o.nvid);
                armies.push_back(o.army);
                looks.push_back(first_look(o));   // a kind of a VID: its first look (editor_kinds.h)
                group_names.push_back(shown);
            }
    }
    name = (which & 1) ? ui_text("VehiclesHeader", "VEHICLES") : ui_text(groups[g].c_str(), groups[g].c_str() + 5);
}

// A palette's chosen group (0 All objects, 1 Vehicles; the group's key), without opening it: [ and ]
// from another tool put the All objects entry's strip on GroupDecals, the Decals tool's list, which is
// not a group of the palette (groups_of) - the strip shows it until the All objects palette is opened.
void panel_choose_group(int which, const char* group) {
    load_palette();
    if (!(which & 1)) g_strip_decals = std::string(group) == DECALS_GROUP;
    const std::vector<std::string> groups = groups_of(which & 1);
    const auto found = std::find(groups.begin(), groups.end(), group);
    if (found == groups.end() || g_group_of[which & 1] == static_cast<int>(found - groups.begin())) return;
    g_group_of[which & 1] = static_cast<int>(found - groups.begin());
    if (g_vehicles == ((which & 1) != 0)) g_palette_page = 0;
}

// The favourites (changes.md 492) for editor_edit.cpp's keys and strip.
// Alt+digit: place i's object picked, as a click on it in the palette (an open palette closes); false when the place
// picks nothing (empty, its mod not in use) - the status line says so.
bool panel_favourite_pick(int i) {
    load_palette();
    if (i < 0 || i >= FAVOURITES) return false;
    if (const PaletteObject* o = favourite_object(i)) {
        if (g_panel != Panel::Palette) g_for_train = Panel::None;
        palette_pick(o);
        return true;
    }
    if (g_favourites[i].key.empty())
        edit_message_line(ui_printf(ui_format("MsgFavouriteEmpty", "favourite %d is empty"), i + 1));
    else
        edit_message_line(ui_printf(ui_format("MsgFavouriteMissing", "favourite %d: %s - its mod is not in use"), i + 1,
                                    favourite_missing(i).c_str()));
    return false;
}

// Alt+Shift+digit: into place i the palette's object under the mouse while it is open, else the object given (the
// strip's under the mouse, else the one placed now; 0 none - the status line says what to do).
void panel_favourite_fill(int i, POINT mouse, int nvid, int look) {
    load_palette();
    if (i < 0 || i >= FAVOURITES) return;
    const PaletteObject* o = g_panel == Panel::Palette ? object_at(mouse) : nullptr;
    if (!o && g_panel != Panel::Palette) o = palette_row(nvid, look);
    if (o) favourite_set(i, *o);
    else edit_message_line(ui_printf(ui_format("MsgFavouriteNone", "favourite %d: no object - pick one, or point at one in the palette"), i + 1));
}

// A text is being typed in a window: the Help's search, a line or the search of Mission settings - the favourites'
// keys wait (the palette's own search is no such text: Alt+digit picks there as a click would).
bool panel_takes_text() {
    if (g_panel == Panel::Help) return g_page < 0 && (g_help_search_on || help_searching());   // a page opened from it: no
    if (g_panel == Panel::Mission) return mission_panel_typing();
    return false;
}

// The strip's empty or greyed place i: its tip.
std::string panel_favourite_tip(int i) {
    if (i < 0 || i >= FAVOURITES) return std::string();
    if (g_favourites[i].key.empty())
        return ui_printf(ui_format("TipFavouriteEmpty", "favourite %d is empty: a right click in the palette or Alt+Shift+%d fills it"),
                         i + 1, i + 1);
    return ui_printf(ui_format("TipFavouriteMissing", "favourite %d: %s - its mod is not in use, so it picks nothing"), i + 1,
                     favourite_missing(i).c_str());
}

// The Vehicles palette for a car of the Arrivals panel's train: its pick goes there, and closing it
// goes back to that panel.
void panel_open_vehicles_for_train(bool factory) {
    panel_open_palette(true);
    g_for_train = factory ? Panel::Factory : Panel::Arrivals;
}

// The Arrivals panel (editor_arrivals.cpp): the bar's entry 0, a reinforcement's panel, Mission settings.
void panel_open_arrivals() { open(Panel::Arrivals); }

// The Mission settings window (editor_mission_panel.cpp): File > Mission settings, the bar's gear, the frame's socket.
void panel_open_mission() { open(Panel::Mission); }

// A factory's panel (editor_factory.cpp): the factory's object panel.
void panel_open_factory(void* factory) {
    factory_open(factory);
    open(Panel::Factory);
}

// The arrow back of the Arrivals and factory panels' sub-pages, under the mouse (for its tip).
bool panel_on_previous(POINT m) { return on_previous(m); }

// editor_arrivals.cpp's frame: the device and the picture with the title, the picture's middle.
void panel_frame(int picture_vid, const char* title) { draw_frame(picture_vid, title); }
void panel_picture(float& x, float& y) {
    const Place p = picture();
    x = p.x;
    y = p.y;
}

// The palette's name of an object (the game's [Units] name first), or nullptr when it has none.
const char* object_name(int nvid) {
    load_palette();
    for (const PaletteObject& o : g_palette)   // a whole VID's row first (the Decals tool's of a VID with kinds: 121, 871)
        if (o.nvid == nvid && o.looks.empty()) {
            const char* name = name_of(o);
            return *name ? name : nullptr;
        }
    for (const PaletteObject& o : g_palette)
        if (o.nvid == nvid) {
            const char* name = name_of(o);
            return *name ? name : nullptr;
        }
    return ui_unit_name(nvid);
}

// An object's icon centred at (x, y): its frame of VID 944 (palette_icon); a mod's type without one there - its icon
// not written, the atlas not read - its own first picture. False when nothing was drawn.
bool palette_draw_icon(int nvid, float x, float y, int step) {
    const int frame = palette_icon(nvid);
    if (frame >= 0) {
        edit_draw_picture(VID_PALETTE_ICONS, frame, x, y, step);
        return true;
    }
    if (!mods_object(nvid)) return false;
    edit_draw_picture(nvid, 0, x, y, step);
    return true;
}

// The one place the editor finds an object's icon, for every panel, row and strip that shows one: its frame of VID
// 944, the game's objects' made by the build (patch_data.py make_editor_palette: a car's is its state bar icon), a
// mod's type's added after them as the game opens objects.res (mods.cpp, from the same icon as its state bar's);
// -1 when it has none there.
int palette_icon(int nvid) {
    load_palette();
    for (const PaletteObject& o : g_palette)
        if (o.nvid == nvid && o.frame >= 0) return o.frame;
    return mods_palette_frame(nvid);
}

// The kinds of a VID (editor_kinds.h): the row whose looks hold `look`, while its VID has the looks it is for.
const PaletteObject* kind_row(int nvid, int look) {
    load_palette();
    for (const PaletteObject& o : g_palette)
        if (o.nvid == nvid && kinds_apply(o) && std::find(o.looks.begin(), o.looks.end(), look) != o.looks.end()) return &o;
    return nullptr;
}
bool palette_has_kinds(int nvid) {
    load_palette();
    for (const PaletteObject& o : g_palette)
        if (o.nvid == nvid && kinds_apply(o)) return true;
    return false;
}
bool palette_kind(int nvid, int look, LookKind& kind) {
    const PaletteObject* o = kind_row(nvid, look);
    if (!o) return false;
    kind.looks = o->looks;
    kind.half_turn = o->half_turn;
    return true;
}
const char* palette_kind_name(int nvid, int look) {
    if (const PaletteObject* o = kind_row(nvid, look)) {
        const char* name = name_of(*o);
        if (*name) return name;
    }
    return object_name(nvid);
}
int palette_kind_icon(int nvid, int look) {
    const PaletteObject* o = kind_row(nvid, look);
    return o && o->frame >= 0 ? o->frame : palette_icon(nvid);
}

// Whether the palette offers the VID (a mod's object too) - what an author can place.
bool palette_has(int nvid) {
    load_palette();
    for (const PaletteObject& o : g_palette)
        if (o.nvid == nvid) return true;
    return false;
}

// The first frame of VID 944 the objects' icons take: the frames before it are the Track tool's kinds of rail, the
// Water tool's kinds and the Track tool's UNDER IT (tools/patch_data.py RAIL_ICON_KINDS, WATER_ICON_KINDS,
// UNDER_ICON_KINDS); 0 for an atlas made before those (no rail icons in it).
int palette_first_frame() {
    load_palette();
    int first = -1;
    for (const PaletteObject& o : g_palette)
        if (o.frame >= 0 && (first < 0 || o.frame < first)) first = o.frame;
    return (std::max)(0, first);
}

// The army the palette gives an object (the missions'), -1 when it is not in the palette.
int palette_army(int nvid) {
    load_palette();
    for (const PaletteObject& o : g_palette)
        if (o.nvid == nvid) return o.army;
    return -1;
}

// The state of a unit the missions have (behave and build list), for one placed where the map has
// none of its kind (map_tool.py place's rule).
bool palette_state(int nvid, int& behave, std::vector<short>& items) {
    load_palette();
    for (const PaletteObject& o : g_palette)
        if (o.nvid == nvid && o.has_state) {
            behave = o.behave;
            items.clear();
            for (const std::string& n : lines_of(o.items))
                for (size_t a = 0; a < n.size();) {
                    const size_t b = n.find(' ', a);
                    const std::string v = n.substr(a, b == std::string::npos ? std::string::npos : b - a);
                    if (!v.empty()) items.push_back(static_cast<short>(std::atoi(v.c_str())));
                    if (b == std::string::npos) break;
                    a = b + 1;
                }
            return true;
        }
    return false;
}

// ---- the hints beside the windows' controls ----
//
// The status line says what the control under the mouse does (panel_tip, the Arrivals and factory panels' rows); the
// same words stand beside the control too once the cursor rests on it (editor_edit.cpp draw_control_hint; the
// maintainer's wish of 2026-11-30: "next to it, as a context hint, not in the corner of the screen"). Here are the
// words of the windows' controls that had none - the palette's tube, its list's arrows, groups and army row, the
// pages' arrows, the help's contents, every row of the Menu panel - and where each control is, with the sides of it
// the hint tries in turn (r right, l left, b below, a above), so it never covers the control.

namespace {

// The status line's words of a window's control that panel_tip has no words of (above), nullptr none.
const char* window_tip(POINT m) {
    static std::string text;
    if (factory_arrow_at(m)) return ui_text("TipListPages", "More of the list: the arrows, or the wheel over the list");
    if ((g_panel == Panel::Arrivals || g_panel == Panel::Factory) && on_previous(m))
        return ui_text("TipPanelBack", "Back one page (Esc and the right button too)");
    if (g_panel == Panel::Help || g_panel == Panel::Palette) {   // the palette's: its band, the page read once (643)
        const int arrow = g_panel == Panel::Help ? (on_previous(m) ? -1 : on_next(m) ? 1 : 0) : palette_arrow_at(m, palette_page());
        if (arrow < 0) return ui_text("TipPagePrevious", "The page before (Left, Page Up, the wheel)");
        if (arrow > 0) return ui_text("TipPageNext", "The next page (Right, Page Down, the wheel)");
    }
    if (g_panel == Panel::Palette) {
        if (list_arrow_at(m))
            return list_arrow_at(m) < 0 ? ui_text("TipListUp", "Scrolls the groups up (the wheel over the list too)")
                                        : ui_text("TipListDown", "Scrolls the groups down (the wheel over the list too)");
        if (on_tube(m)) return ui_text("TipTube", "How far down the list of groups is - a click or a drag scrolls it");
        if (group_at(m) >= 0) {
            const int g = group_at(m);
            if (g_groups[g] == FAVOURITES_GROUP)
                return ui_text("TipFavourites", "Your nine favourites, Alt+1 ... Alt+9 from any tool - a right click on an object "
                                                "puts it here or takes it out, Alt+Shift+digit over one puts it in that place");
            text = ui_printf(ui_format("TipGroup", "%s: %d objects - a click shows them"), ui_text(g_groups[g].c_str(), g_groups[g].c_str() + 5),
                             static_cast<int>(group_objects(g).size()));
            return text.c_str();
        }
        if (army_at(m, army_choices()))
            return ui_text("TipPaletteArmy", "The army of the object picked next - as in the missions, ours, the enemy's, the neutrals' or the pirates'");
    }
    if (g_panel == Panel::Help && g_page < 0) {
        if (help_group_at(m) >= 0) {
            const int g = help_group_at(m);
            text = ui_printf(ui_format("TipHelpGroup", "%s: %d pages - the mouse over it shows them"), group_name(g), static_cast<int>(group_pages(g).size()));
            return text.c_str();
        }
        if (help_page_at(m) >= 0) {
            const int page = help_page_at(m);
            text = ui_printf(ui_format("TipHelpPage", "Page %d: %s - a click opens it"), page + 1, page_title(page).c_str());
            return text.c_str();
        }
    }
    if (on_contents(m)) return ui_text("TipHelpContents", "Back to the contents (Esc, the right button)");
    if (g_panel == Panel::Menu && row_at(m) >= 0) {
        switch (COMMANDS[row_at(m)].id) {
        case ID_NEW: return ui_text("TipNew", "A new map: its size and ground first (asks whether to save the changes)");
        case ID_LOAD: return ui_text("TipLoad", "Loads a map (Alt+F3; asks whether to save the changes)");
        case ID_SAVE: return ui_text("TipSave", "Saves the map under a name you choose (Alt+F2; Ctrl+S saves it where it is)");
        case ID_EXPORT: return ui_text("TipExport", "The map, its script and texts in one .zip file, to pass it on");
        case ID_IMPORT: return ui_text("TipImport", "A map from a .zip file into this game's maps");
        case ID_MISSION: return ui_text("TipMission", "The mission's settings: its texts, money, weather, music and rules");
        case ID_RESIZE: return ui_text("TipMapSize", "The map's size: what lies outside the new size goes (asked first)");
        case ID_GROUND_PICTURES:
            return ui_text("TipGroundPictures", "The ground from a colour and a height picture (one step, Ctrl+Z), or this map's ground as the two pictures");
        case ID_UNDO: return ui_text("TipUndo", "Undoes the last change (Ctrl+Z)");
        case ID_REDO: return ui_text("TipRedo", "Does the undone change again (Ctrl+Y)");
        case ID_BACK: return ui_text("TipBack", "Back to the game's main menu (asks first)");
        case ID_EXIT: return ui_text("TipExit", "Closes the game (Alt+F4; asks whether to save the changes)");
        default: break;
        }
    }
    return nullptr;
}

// The box of the control under the mouse whose words panel_tip gives, and the sides the hint tries; false when
// it is none of those this file draws.
bool tip_box(POINT m, float* box, const char*& sides) {
    auto set = [box](float l, float t, float r, float b) {
        box[0] = l, box[1] = t, box[2] = r, box[3] = b;
        return true;
    };
    auto circle = [&](Place c, float r) { return set(c.x - r, c.y - r, c.x + r, c.y + r); };
    const Place p = picture(), d = device();
    float w, h;
    edit_font_size(FONT_TEXT, w, h);
    if (socket_at(m) >= 0) {   // the device's left side: the hint left of it, over the frame and the map
        sides = "lrba";
        return circle(socket_place(socket_at(m)), SOCKET_R + 5);   // with its brass ring
    }
    if (g_panel != Panel::None && on_lens(m)) {   // every window has the magnifier (grey where it does not search)
        sides = "rlab";
        return circle({d.x + LENS_X, d.y + LENS_Y}, LENS_R + 2);
    }
    if ((window_searches() || g_panel == Panel::Mission) && on_field(m)) {   // the field: the palette's and the help's
        sides = "barl";
        return set(d.x + FIELD_X - FIELD_W / 2, d.y + FIELD_Y - FIELD_H / 2, d.x + FIELD_X + FIELD_W / 2, d.y + FIELD_Y + FIELD_H / 2);
    }
    if (on_previous(m) || on_next(m)) {   // the window's own arrows on the bottom bar
        sides = "arl";
        const float x = p.x + (on_previous(m) ? PREVIOUS_X : NEXT_X);
        return set(x - ARROW_W / 2, p.y + BUTTONS_Y - BUTTON_H / 2, x + ARROW_W / 2, p.y + BUTTONS_Y + BUTTON_H / 2);
    }
    const PalettePage page = g_panel == Panel::Palette ? palette_page() : PalettePage();
    const int band = g_panel == Panel::Palette ? palette_arrow_at(m, page) : factory_arrow_at(m);
    if (band) {   // a list's arrow in its band (639): the hint below it
        sides = "brl";
        const ListBand b = window_band(g_panel == Panel::Palette ? page.mark : factory_list_mark());
        const float x = band < 0 ? b.previous : b.next, y = band_y();
        return set(x - ARROW_W / 2, y - BUTTON_H / 2, x + ARROW_W / 2, y + BUTTON_H / 2);
    }
    if (g_panel == Panel::Palette) {
        sides = "rlba";
        if (const int a = list_arrow_at(m)) {
            const float y = a < 0 ? p.y + LIST_Y + LIST_DY / 2 : p.y + LIST_Y + (list_rows() - 0.5f) * LIST_DY;
            return set(p.x + LIST_ARROW_X - 5, y - LIST_DY / 2, p.x + LIST_ARROW_X + 5, y + LIST_DY / 2);
        }
        if (on_tube(m)) {
            const Box2 t = tube_box();
            sides = "rlab";
            return set(t.l - 4, t.t - 4, t.r + 4, t.b + 4);
        }
        if (group_at(m) >= 0) {   // left of the list: the icons it shows stay in sight
            const Place g = group_place(group_at(m));
            sides = "lrba";
            return set(g.x - 4, g.y, p.x + LIST_RIGHT, g.y + LIST_DY);
        }
        const std::vector<ArmyChoice> armies = army_choices();
        if (const ArmyChoice* a = army_at(m, armies)) {
            sides = "abrl";
            return set(a->x - 3, a->y - 1, a->x + a->w + 3, a->y + h + 1);
        }
    }
    if (on_wheel(m)) {   // the wheel's line on the title's line
        sides = "abrl";
        const Place t = wheel_place();
        return set(t.x - LAMP_TEXT - 12, t.y - 10, p.x + MENU_RIGHT + 4, t.y + 10);
    }
    if (on_contents(m) || on_hints(m)) {   // the strip above the title
        sides = "abrl";
        const float x = p.x + STRIP_X, y = p.y + STRIP_Y + h / 2;
        const char* text = on_hints(m) ? hints_text() : ui_text("HelpContents", "CONTENTS");
        return set(x - 12, y - 10, x + LAMP_TEXT + text_width(FONT_TEXT, text) + 4, y + 10);
    }
    if (g_panel == Panel::Help && g_page < 0) {
        sides = "lrba";
        if (help_group_at(m) >= 0) {
            const int count = static_cast<int>(g_help_groups.size());
            const Place r = contents_row(help_group_at(m), false, count);
            const float dy = contents_layout(count).dy;
            return set(r.x - 6, r.y - dy / 2, r.x + GROUP_W, r.y + dy / 2);
        }
        const std::vector<int> pages = group_pages(g_help_group);
        const int count = static_cast<int>(pages.size());
        for (int i = 0; i < contents_layout(count).shown; ++i)
            if (pages[i] == help_page_at(m)) {
                const Place r = contents_row(i, true, count);
                const float dy = contents_layout(count).dy;
                sides = "rlba";
                return set(r.x - 12, r.y - dy / 2, p.x + TEXT_RIGHT, r.y + dy / 2);
            }
    }
    if (g_panel == Panel::Menu && row_at(m) >= 0) {   // the left column's hint on its left, the right one's on its right
        const int i = row_at(m);
        const Place r = row_place(i);
        sides = i < ROWS ? "lrba" : "rlba";
        return set(r.x - 12, r.y - ROW_DY / 2, i < ROWS ? p.x + menu_right_x() - 10 : p.x + MENU_RIGHT, r.y + ROW_DY / 2);
    }
    return false;
}

}  // namespace

// editor_arrivals.cpp, editor_factory.cpp: the rows' words with the band they belong to
const char* arrivals_hint(POINT mouse, float* box);
const char* factory_hint(POINT mouse, float* box);

// editor_edit.cpp's hint beside a control: the words the status line has of the control under the mouse - the bar's
// Help and Menu buttons, an open window's sockets, rows and buttons -, the control's box (l, t, r, b in the
// interface's screen) and the sides to try; nullptr none. A control whose box is not known here (words panel_tip got
// from elsewhere) has the cursor's place for its box.
const char* panel_hint(POINT m, float* box, const char** sides) {
    const auto circle = [box](Place c, float r) { box[0] = c.x - r, box[1] = c.y - r, box[2] = c.x + r, box[3] = c.y + r; };
    *sides = "arlb";   // the bar's two buttons: above them
    if (on_circle(m, help_button(), HELP_R)) {
        circle(help_button(), HELP_R);
        return ui_text("HintHelpButton", "the editor's help pages (F1)");
    }
    if (on_circle(m, menu_button(), MENU_R)) {
        circle(menu_button(), MENU_R);
        return ui_text("HintMenuButton", "new, load, save, export, quick test, exit");
    }
    if (g_panel == Panel::None) return nullptr;
    if (socket_at(m) < 0 && !on_previous(m)) {
        if (const char* t = g_panel == Panel::Arrivals ? arrivals_hint(m, box) : g_panel == Panel::Factory ? factory_hint(m, box) : nullptr) {
            // a row of the Arrivals or a factory's panel, a car's icon: under it; a choice of a row's few words on the
            // side of the panel it stands at - out of the panel, its neighbours in sight
            const bool narrow = box[2] - box[0] < 160 && box[3] - box[1] < 20;
            *sides = !narrow ? "barl" : (box[0] + box[2]) / 2 < picture().x ? "lbar" : "rbal";
            return t;
        }
    }
    const char* text = panel_tip(m);
    if (!text) return nullptr;
    if (!tip_box(m, box, *sides)) {
        *sides = "rlba";
        box[0] = m.x - 8.0f, box[1] = m.y - 8.0f, box[2] = m.x + 8.0f, box[3] = m.y + 16.0f;
    }
    return text;
}
