// A briefing's pages as the screen shows them.
//
// A briefing is a list of page files (brief.lst: brief.txt, brief2.txt ...; the high scores page last),
// and the menus print one file a page (PrintFile, maps\script\menutact.lgc and maps\menu.lgc). The engine
// does not wrap or cut a text (Text_Draw 0x40c660: a line end goes one line down), and the page's box holds
// 14 lines above the button bar (docs/dev/formats.md "The custom maps page"): a file longer than that ran
// down over the bar, and the Esc menu's BACK TO THE EDITOR row, which took the box's last line until it went under
// the bar (2026-12-06), had a 14-line page's last line under it (Shen-Ka-Doo, 2026-12-02).
//
// So the menus ask LocoFix for the pages of `lines` lines each (14): a file that fits is
// one page and is printed as before, from its file; a longer one goes on to the next page, as the game's own
// briefings are cut into files, its pieces printed as texts. Three script functions (game/maps/menu.lgc.patch,
// game/maps/script/menutact.lgc.patch; numbers the engine does not implement - tools/test_script_externs.py):
//   extern BriefingPages(string list,int lines) 215;            // how many pages
//   extern BriefingPageFile(string list,int page,int lines) 213; // the file of page `page` (0 the first) when it
//                                                                // is a whole file, else ""
//   extern BriefingPageText(string list,int page,int lines) 214; // its text otherwise (lines ended by "\n")
// The list and its files are read as the game reads them (a language pack's copy when it has one). The empty
// lines at a file's end take no line of the page.
#include "patch.h"

#include <cstdio>
#include <string>
#include <vector>

#include "script_value.h"

std::string language_file(const std::string& path);   // language.cpp
bool script_path_network(const std::string& path);    // script_safety.cpp: another computer's path or an address

namespace {

// BriefingPages was 212 from v0.2.14-beta.3 to beta.4: the engine's TrainProperty (export.lgc), which the hook then
// took over - every train's speed, health and ammunition read 0 to the scripts, and the enemy's trains of the
// missions went to ram or to repair at once (issue 27). 212 is the engine's again.
constexpr int EXTERN_PAGES = 215, EXTERN_PAGE_FILE = 213, EXTERN_PAGE_TEXT = 214;
constexpr int MIN_LINES = 1, MAX_LINES = 100;
constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;      // void __thiscall Script_PushInt(Script*, int)
constexpr uintptr_t SCRIPT_PUSH_STRING = 0x442550;   // void __thiscall Script_PushString(Script*, char** text): a copy
constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
using PushInt_t = void(__fastcall*)(uint8_t* script, void* edx, int value);
using PushString_t = void(__fastcall*)(uint8_t* script, void* edx, char** text);

struct Page {
    std::string file;                 // the page file
    size_t first = 0, count = 0;      // its lines shown on this page
    bool whole = false;               // the whole file: printed from it
};

// The lines of a text file, as FRead gives them (no line ends), without the empty lines at its end.
std::vector<std::string> read_lines(const std::string& path) {
    std::vector<std::string> lines;
    if (script_path_network(path)) {   // a list or a page a script names on a server (\\server\...): never opened
        patch::log("script safety: a briefing's page \"%s\" not read - no path of another computer", path.c_str());
        return lines;
    }
    std::string full = language_file(path);
    if (full.size() < 2 || (full[1] != ':' && full[0] != '\\')) full = patch::game_folder() + full;
    FILE* f = std::fopen(full.c_str(), "rb");
    if (!f) return lines;
    std::string data;
    char buffer[4096];
    for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;) data.append(buffer, n);
    std::fclose(f);
    size_t start = 0;
    while (start <= data.size()) {
        size_t end = data.find('\n', start);
        if (end == std::string::npos) end = data.size();
        std::string line = data.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        lines.push_back(line);
        start = end + 1;
    }
    while (!lines.empty() && lines.back().find_first_not_of(" \t\r") == std::string::npos) lines.pop_back();
    return lines;
}

// The pages of the list at `lines` lines each. BriefingPages reads them anew (the editor may have changed the
// texts since: Run the level runs in the same game), the other two take the last ones for the same list and size.
std::vector<Page> g_pages;
std::string g_list;
int g_lines = 0;

const std::vector<Page>& pages_of(const std::string& list, int lines, bool fresh) {
    if (!fresh && list == g_list && lines == g_lines) return g_pages;
    g_list = list;
    g_lines = lines;
    g_pages.clear();
    for (const std::string& file : read_lines(list)) {
        if (file.empty()) continue;
        const size_t n = read_lines(file).size();
        if (n <= static_cast<size_t>(lines)) {
            g_pages.push_back({file, 0, n, true});
            continue;
        }
        for (size_t first = 0; first < n; first += lines)
            g_pages.push_back({file, first, n - first < static_cast<size_t>(lines) ? n - first : lines, false});
        patch::log("briefing: %s has %u lines - %u pages of %d", file.c_str(), static_cast<unsigned>(n),
                   static_cast<unsigned>((n + lines - 1) / lines), lines);
    }
    return g_pages;
}

int pop_int(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return 0;
    return sv::ToInt(values[--count]);
}

std::string pop_string(uint8_t* world) {
    int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
    auto* values = *reinterpret_cast<sv::Value**>(world + WORLD_SCRIPT_VALUES);
    if (count <= 0) return "";
    const sv::Value& top = values[--count];
    return (top.flags & 1) && top.text ? top.text : "";
}

}  // namespace

// BriefingPages, BriefingPageFile, BriefingPageText (the hook of Script_CallExtern, restart.cpp). True when it
// was one of them.
bool briefing_pages_extern(uint8_t* world, int function) {
    if (function != EXTERN_PAGES && function != EXTERN_PAGE_FILE && function != EXTERN_PAGE_TEXT) return false;
    int lines = pop_int(world);   // the arguments: the last on top
    const int page = function == EXTERN_PAGES ? 0 : pop_int(world);
    const std::string list = pop_string(world);
    if (lines < MIN_LINES) lines = MIN_LINES;
    if (lines > MAX_LINES) lines = MAX_LINES;
    const std::vector<Page>& pages = pages_of(list, lines, function == EXTERN_PAGES);
    uint8_t* script = world + WORLD_SCRIPT;
    if (function == EXTERN_PAGES) {
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(script, nullptr, static_cast<int>(pages.size()));
        return true;
    }
    std::string text;
    if (page >= 0 && page < static_cast<int>(pages.size())) {
        const Page& p = pages[page];
        if (function == EXTERN_PAGE_FILE) {
            if (p.whole) text = p.file;
        } else {
            const std::vector<std::string> all = read_lines(p.file);
            for (size_t i = p.first; i < p.first + p.count && i < all.size(); ++i) text += all[i] + "\n";
        }
    }
    char* s = &text[0];
    if (text.empty()) s = const_cast<char*>("");
    reinterpret_cast<PushString_t>(SCRIPT_PUSH_STRING)(script, nullptr, &s);
    return true;
}
