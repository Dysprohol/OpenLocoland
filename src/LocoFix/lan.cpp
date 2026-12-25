// The game's side of a LAN match (docs/dev/lockstep-design.md, sections 1-3): HOST GAME and JOIN GAME of the menu's MULTIPLAYER page.
// The host's game listens on a port of every interface of its machine; the other player's connects to it with the
// address (IP or name, :port or the default PORT) and the game's password. The two agree on a key from the password
// (CPace, as a match through the internet does from its code: lan_auth.h, cpace.h) - the password never goes over
// the network, nor anything a guess of it could be tested against - and the host hands over the match's settings:
//
//   - both games start again into the match: the host as
//     `Locoland.exe --test-map <map> --mp-army 0 --mp-host <port> --mp-seed <s> --mp-speed <v> --mp-money <m>`,
//     the joiner with `--mp-army 1 --mp-join <host>:<port>` instead, the match key in the environment it inherits
//     (LOCOFIX_MP_KEY, cleared by the new game at once) - mp.cpp connects again and checks the key;
//   - when the match ends - its result left for the main menu, the Esc menu's way out, the other player gone, a
//     desync - the game starts again at the main menu with `--mp-back <text>`: the MULTIPLAYER page shows how it ended.
//
// The menu's script (game/maps/menu.lgc.patch) works through these functions (Script_CallExtern, restart.cpp hands
// them here). Their numbers are ones the game's export.lgc never names, not even in a comment - 239-254 are the
// engine's own (BreakTrain, FirstTrain, SetMoney ...), and a number of ours takes the engine's function from every
// script (the 239 LanCopyCode had was the engine's BreakTrain; tools\test_script_externs.py found it):
//
//   extern LanState() 189;                          // LAN_* below
//   extern LanText(int what) 190;                   // TEXT_* below
//   extern LanHost(string password, string port, int map, int speed, int money) 191;   // map 1..n, speed in tenths,
//                                                   // money each army's at the start (0-20000, by 50); 1 when it starts
//   extern LanJoin(string address, string password) 186;   // 1 when it starts; 0: LanText(0) says why
//   extern LanCancel() 187;                         // the hosting or the joining stopped
//   extern LanMaps() 93;                            // the maps of maps\custom_maps\pvp.lst
//   extern LanMap(int n) 219;                       // 1..n: its title
//   extern LanStart() 94;                           // after LAN_MATCHED: into the match (the game starts again)
//   extern LanFocus(int field) 91;                  // typing goes into field 1 (the password), 2 (HOST GAME's port)
//                                                   // 3 (JOIN GAME's address) or 4 (its code, through the
//                                                   // internet); 0 nowhere; -1 .. -4 empty that field
//   extern LanField(int field) 92;                  // its text
//
//   extern LanHostNet(int map, int speed, int money, int server) 151;   // HOST GAME through the internet (below), on
//                                                   // the list's game server 1..n: 1 when it starts
//   extern LanJoinNet(string code, int server) 149; // JOIN GAME through the internet; 0: LanText(0) says why
//   extern LanCopyCode() 78;                        // the game server's name and the join code on the clipboard, a
//                                                   // line each, with a note to the player
//   extern LanReport() 192;                         // after a refusal of files (LanText(20) "1"): the problem
//                                                   // report's zip and question (report.cpp mp_problem_report)
//
// A match through the internet: neither game listens. The host's game takes a code
// from a magic-wormhole Mailbox server ("7/K3XM/9TQ4/H7WB": the server's number and twelve random signs of the game's,
// wormhole_key.h; LanText(5), as the LAN host's address) and waits
// there; the joiner types the code into a field of its own. The player chooses LAN or
// INTERNET first, so what is typed is never guessed to be one or the other. The two agree on a key from the code (wormhole.cpp),
// the host hands over the same settings, and both games start again with `--mp-relay-host <relay>` /
// `--mp-relay-join <relay>` in place of --mp-host / --mp-join: mp.cpp meets the other game at the Transit Relay.
//
// The fields are LocoFix's, not the script's: the engine turns keys into GetKey's codes with arrows and
// signs on the same numbers ('(' is VK_DOWN), and has no clipboard. While a field has the focus, the game
// window's key presses that make a character (ToAscii, printable ASCII) go into it and not to the game,
// Backspace takes one out, Ctrl+V pastes; Enter, Esc, Tab and the arrows still reach the script. A click on
// the waiting page's code puts the game server's name and the code on the clipboard, a line each; the code's
// field takes the code out of what is pasted (a line of its own, or a full phrase that has it), so the two lines
// go in as they are and nothing else (no server is chosen, no joining starts).
//
// LOCOFIX_LAN_TEST (tests, no menu needed): "host:<port>:<password>:<map>:<speed>[:<money>]",
// "nethost:<map>:<speed>[:<money>]" (through the internet: its code goes to LocoFix.log as "lan test: code ...") or
// "join:<address>:<password>" (the address host or host;port - ':' separates the fields) or "netjoin:<code>" - a
// thread of the test does what the menu would, then starts the match.
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

#include "editor_text.h"
#include "game_loop.h"
#include "lan_auth.h"
#include "mp_files.h"
#include "mp_maps.h"
#include "custom_maps.h"
#include "mods.h"
#include "patch.h"
#include "version_text.h"
#include "cpace.h"
#include "wormhole.h"
#include "wormhole_key.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")

std::string mp_game_version();                       // mp.cpp: this build (LocoFix.dll, Locoland.exe)
std::string mp_map_hash(const std::string& map);     // mp.cpp: the map and its script, as the handshake has them
bool restart_args(const std::string& args);          // restart.cpp: the game again with these switches
void mp_enable_dep();                                // mp.cpp: DEP for this process, before the first socket
std::string language_code();                         // language.cpp
// mp_files.cpp: the files the match compares, by name
uint32_t mp_group_hash(const mp_files::Group& g);
void mp_group_states(mp_files::Group& g);
mp_files::Group mp_script_group(const std::string& map, bool* cut = nullptr);
mp_files::Group mp_map_group(const std::string& map);
mp_files::Group mp_objects_group();
mp_files::Group mp_mods_group();
mp_files::Group mp_modlist_group();
std::string mp_edition_code();
void mp_record_refusal(const std::string& where, const std::string& detail, const std::string& page);
std::string mp_last_refusal(bool forget);
void mp_refusal_words(const std::vector<mp_files::Group>& mine, const std::vector<mp_files::Group>& theirs, size_t width, size_t lines,
                      std::string& page, std::string& detail);
void mp_problem_report();                            // report.cpp: the MULTIPLAYER page's MAKE A PROBLEM REPORT

namespace {

lan_auth::LogGate g_stranger_log;   // the host's lines about who came, a few a second (lan_auth.h)
// A refusal of files happened (in this menu, or the match the game came back from): the page offers the problem
// report (LanText(20), MAKE A PROBLEM REPORT) until a match starts.
std::atomic<bool> g_report_offer{false};
constexpr const char* PROTOCOL = "6";   // OL-LAN: 5 the key from CPace; 6 the version's name in HELLO and ERROR version,
                                        // the files' summary and lists before READY

// This game's version as a word of HELLO and of ERROR version: OpenLocoland's name for it (v0.2.15-beta.2), what the
// other player is told - letters, digits and . - + only.
std::string version_name() {
    std::string v;
    for (char c : std::string(LOCOFIX_VERSION))
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+') v += c;
    if (v.size() > 32) v.resize(32);
    return v.empty() ? "?" : v;
}
bool version_word(const std::string& v) {   // the other game's, checked before it is shown
    if (v.empty() || v.size() > 32) return false;
    for (char c : v)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+' || c == '?'))
            return false;
    return true;
}

// LanState()
enum State {
    LAN_OFF = 0,       // nothing under way
    LAN_BUSY = 1,      // joining (connecting, the key computed, the host asked) or the hosting starting
    LAN_HOSTING = 2,   // listening: waiting for the other player
    LAN_MATCHED = 3,   // both proved the password, the settings agreed: LanStart
    LAN_FAILED = 4,    // it ended; LanText(0) says why
};
// LanText(what)
enum Text {
    TEXT_MESSAGE = 0,     // the last error or note for the player ("" none)
    TEXT_ADDRESS = 5,     // the host's first address for the other player, "192.168.1.5:7790" (15, 16: the second, third)
    TEXT_MAP = 6,         // the game's map, its title
    TEXT_SPEED = 7,       // the game's speed, "1.3"
    TEXT_RESULT = 9,      // how the last match ended (--mp-back), "" when the game did not come from one
    TEXT_LINE = 10,       // 10-12 (and 21-22): the message (or the last match's end) in lines of the page, capitals
    TEXT_WHITE = 13,      // the menu font's switch to white (ESC 07, Text_Draw), to put before a text: the row chosen
    TEXT_MONEY = 14,      // the game's money at the start, "1000"
    TEXT_ADDRESS2 = 15,
    TEXT_ADDRESS3 = 16,
    TEXT_HIDDEN = 17,     // how many more addresses the page does not show ("" none): "+ 2 OTHER INTERFACES"
    TEXT_HIDDEN_FORM = 18,   // the form of the word after that number: "1", "2" (2-4, 22-24 ...) or "5" (the rest)
    TEXT_NET = 19,        // "1" when the game under way is one through the internet (TEXT_ADDRESS is then its code)
    TEXT_REPORT = 20,     // "1" when a refusal of files can be reported (the page's MAKE A PROBLEM REPORT, LanReport)
    TEXT_LINE4 = 21,      // the message's fourth and fifth lines (after TEXT_LINE's three)
    TEXT_LINE5 = 22,
    TEXT_HOST_LINE = 23,  // 23-27: HOST GAME's page (LAN and internet) - the five lines, and when they have nothing else, the
                          // note of the match maps not offered (a name with a space ...: not_offered_note); only there
    // The game servers of a match through the internet (wormhole.h server_list), 100 + 10 * place (from 0) + what:
    // 0 the name ("" no such place), 1 the meeting server's address (its mailbox: what the page remembers the chosen
    // server by - the name is shown in capitals and the place moves when the list is edited), 3 the relay's ping ("38 MS", "..." while it is measured, "---" when the relay
    // did not answer). Asking for a ping is what measures it (ping_text): the menu asks for the chosen server's only.
    TEXT_SERVER = 100,
    TEXT_SERVER_END = 100 + 10 * 16,
};
constexpr size_t SHOWN_ADDRESSES = 3;
constexpr size_t PAGE_WIDTH = 44;   // characters of the menu font in a line of the page

constexpr int MIN_PASSWORD = 10, MAX_PASSWORD = 32, MAX_ADDRESS = 64;
constexpr int MONEY_MIN = 0, MONEY_MAX = 20000, MONEY_STEP = 50;   // each army's money at the start
bool money_ok(int v) { return v >= MONEY_MIN && v <= MONEY_MAX && v % MONEY_STEP == 0; }
constexpr DWORD READ_MS = 15000;     // the joiner: a line of the host must come within this
constexpr DWORD WRONG_MS = 1000;     // the host's pause before it answers a wrong password: guessing is slow
// Wrong passwords a hosting takes; with the last it ends and the player hosts again (as a hosting through the
// internet ends after as many meetings that failed): one who guesses has three tries, not two a second for as long
// as the game is hosted.
constexpr int MAX_WRONG_PASSWORDS = 3;
constexpr size_t MAX_LINE = 512;
// The host's handshakes at once: all, and from one address. A full queue takes a newcomer still: a handshake without
// the password of the address that connected most often lately makes room (run_host), so strangers holding every
// place, also from many addresses and connecting again and again, keep no joiner out.
constexpr unsigned MAX_JOINERS = 32, MAX_JOINERS_FROM_ONE = 2;
// The joiner's HELLO, from the accept: its game sends it at once, so 2 s is plenty; an address that proved the
// password earlier in this hosting gets lan_auth::FIRST_MS (5 s). Strangers who send slowly hold a place no longer.
constexpr DWORD HELLO_MS = 2000;
constexpr DWORD RECENT_MS = 20000;   // the window of the count of an address's connections (Game::recent)
// After a HELLO of the game (the right version, a nonce) the host's PAKE goes and the joiner's PROOF is
// awaited: so long a handshake is not pushed out for a newcomer, whatever its address's count (a player who pressed
// JOIN twice has a count of 2 and would be pushed out by strangers of 1).
constexpr DWORD PROOF_MS = 8000;

struct Map {
    std::string path, title;
};

// A text that held a secret - the password, a code, the match key - set to zero once it is no longer needed
// (sha256::wipe): it does not stay in the process's memory for a later dump or another program to read.
void wipe(std::string& s) { sha256::wipe(s); }
struct WipeAtEnd {   // on every way out of a function
    std::string& s;
    ~WipeAtEnd() { wipe(s); }
};

// What the menu's script makes of a secret. The script shows the password and the code as they are, so it holds
// copies of them - the text of what the page shows that it builds every frame, the rows' text objects, the values
// on its stack - and the game's C runtime releases those without clearing them: they lay in the heap after the page
// was left (found with a search of the process's memory, changes 320). In the picture in which the script is handed
// a secret or forgets one, and the FREE_WIPE_PICTURES - 1 pictures after it (the page left: its rows deleted, its
// text replaced - in that picture or, when the hosting ended by itself, in the next), every block the game releases
// is set to zero first - the C runtime's free -> HeapFree through the exe's import, as in mp.cpp. Only then: the
// game has reads of released blocks that work by luck (mp.cpp, GameWorld_CreateObject), none met on the menu.
// Pictures, not time: a game that stands still (its window minimised) uses none of them up.
constexpr uintptr_t IAT_HEAP_FREE = 0x4750dc, GAME_WORLD_RUN = 0x423550;
constexpr int FREE_WIPE_PICTURES = 8;
BOOL(WINAPI* g_heap_free)(HANDLE, DWORD, LPVOID) = nullptr;
std::atomic<int> g_free_wipe{0};   // the pictures left in which what the game releases is cleared
BOOL WINAPI HeapFree_wipe(HANDLE heap, DWORD flags, LPVOID p) {
    if (p && g_free_wipe.load(std::memory_order_relaxed) > 0) {
        const SIZE_T n = HeapSize(heap, 0, p);
        if (n != static_cast<SIZE_T>(-1)) SecureZeroMemory(p, n);
    }
    return g_heap_free(heap, flags, p);
}
// The script is handed a secret now, or one it was handed is forgotten: what it releases from here on is cleared.
void secret_with_script() { g_free_wipe = FREE_WIPE_PICTURES; }
// A picture of the game is over (the Run chain, game_loop.h; the script ran inside it).
uintptr_t g_run_next = GAME_WORLD_RUN;
int __fastcall run_picture(void* world, void* edx) {
    using Run_t = int(__fastcall*)(void*, void*);
    const int r = reinterpret_cast<Run_t>(g_run_next)(world, edx);
    if (g_free_wipe.load(std::memory_order_relaxed) > 0) --g_free_wipe;
    return r;
}

std::string trim(const std::string& s) {
    size_t a = 0, b = s.size();
    while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) ++a;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) --b;
    return s.substr(a, b - a);
}
bool printable(const std::string& s) {
    for (unsigned char c : s)
        if (c < 0x20 || c > 0x7e) return false;
    return true;
}
bool valid_host(const std::string& h) {
    if (h.empty() || h.size() > 253) return false;
    for (char c : h)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-')) return false;
    return true;
}
bool valid_port(const std::string& p) {
    if (p.empty() || p.size() > 5) return false;
    for (char c : p) if (c < '0' || c > '9') return false;
    const int n = std::atoi(p.c_str());
    return n >= 1 && n <= 65535;
}
std::vector<std::string> words(const std::string& line, size_t max) {   // by spaces; the last takes the rest
    std::vector<std::string> w;
    size_t at = 0;
    while (at < line.size() && w.size() + 1 < max) {
        const size_t sp = line.find(' ', at);
        if (sp == std::string::npos) break;
        w.push_back(line.substr(at, sp - at));
        at = sp + 1;
    }
    if (at < line.size()) w.push_back(line.substr(at));
    return w;
}

// The maps of a match (docs/dev/lockstep-design.md section 2, "The maps"): the lines of maps\custom_maps\pvp.lst
// (mp_maps::PVP_LIST; maps\pvp.lst up to v0.2.15-beta.4) first - "<map> =
// <title>" a line (the title: the map's folder in capitals when there is none), only maps that are there -, then every
// installed map whose own script says it is a match map (mp_maps::marked: the editor's Mission settings > MULTIPLAYER >
// MATCH MAP), as the custom maps page finds and titles them (custom_maps_found: never the editor's scratch folders,
// the template, the campaign's missions or a players' campaign's, never a map that only pvp.lst names), sorted by
// their titles. A map twice (in pvp.lst and switched) once, pvp.lst's. A path that cannot go on the wire or into the
// menu's lines (mp_maps::path_problem: a space, not ASCII, over 64 characters) is not offered; such a switched map is
// named in `not_offered` (folder: why), and the page says it. A line of pvp.lst refused (its path over 64 characters,
// not ASCII, with ".." or a space - the same limits -, no such file, or not a map file: a folder) is named in
// `skipped` with its reason, said the same way. At most mp_maps::MAX_MAPS. Read from the disk each time: a map saved, switched on or off, added or removed
// counts from the next read.
struct Skipped {
    std::string path, why;   // the line's path as it may be shown (printable, cut); "long", "ascii", "path", "space", "gone",
                             // "notmap"
    bool operator==(const Skipped& o) const { return path == o.path && why == o.why; }
};
struct MapsRead {
    std::vector<std::string> not_offered;   // "<folder>" of a switched map whose name cannot be offered
    std::vector<Skipped> skipped;           // the lines of pvp.lst not offered
};
std::string shown_path(const std::string& path) {   // a path of pvp.lst as the log and the page may show it
    std::string shown;
    for (char c : path) {
        if (shown.size() >= 40) return shown + "...";
        shown += c >= 0x20 && c <= 0x7e ? c : '?';
    }
    return shown;
}
// A line's path names a map file: a file (not a folder - "maps\" was offered as a map titled "MAPS\") ending in .map.
bool map_file(const std::string& path) {
    const DWORD attributes = GetFileAttributesA(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY) && path.size() > 4 &&
           _stricmp(path.c_str() + path.size() - 4, ".map") == 0;
}
std::vector<Map> read_maps(MapsRead* extra = nullptr) {
    std::vector<Map> list;
    const std::string game = patch::game_folder();
    if (FILE* f = std::fopen((game + mp_maps::PVP_LIST).c_str(), "rb")) {
        char buf[512];
        while (std::fgets(buf, sizeof buf, f) && list.size() < mp_maps::MAX_MAPS) {
            const std::string line = trim(buf);
            if (line.empty() || line[0] == ';' || line[0] == '#') continue;
            const size_t eq = line.find('=');
            Map m;
            m.path = trim(line.substr(0, eq));
            m.title = eq == std::string::npos ? "" : trim(line.substr(eq + 1));
            const char* why = m.path.size() > 64                       ? "long"
                              : !printable(m.path)                     ? "ascii"
                              : m.path.find("..") != std::string::npos ? "path"
                              : m.path.find(' ') != std::string::npos  ? "space"
                              : GetFileAttributesA((game + m.path).c_str()) == INVALID_FILE_ATTRIBUTES ? "gone"
                              : !map_file(game + m.path)                                               ? "notmap"
                                                                                                        : "";
            if (*why) {
                if (extra) extra->skipped.push_back({shown_path(m.path), why});
                continue;
            }
            if (m.title.empty()) {
                const size_t a = m.path.find('\\'), b = m.path.rfind('\\');
                m.title = a != std::string::npos && b > a ? m.path.substr(a + 1, b - a - 1) : m.path;
                for (char& c : m.title) if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
            }
            list.push_back(m);
        }
        std::fclose(f);
    }
    // the switched maps, in the custom maps page's order (by title); the script's first part only, no engine call
    for (const auto& found : custom_maps_found()) {
        if (list.size() >= mp_maps::MAX_MAPS) break;
        const std::string& folder = found.first;
        const std::string path = "maps\\" + folder + "\\" + folder + ".map";
        std::string head;
        if (FILE* s = std::fopen((game + "maps\\" + folder + "\\" + folder + ".lgc").c_str(), "rb")) {
            head.resize(mp_maps::MARK_BYTES);
            head.resize(std::fread(&head[0], 1, head.size(), s));
            std::fclose(s);
        }
        if (!mp_maps::marked(head)) continue;
        if (mods_map_waits(folder)) {   // imported with mods after the start: a match on it would lack their objects
            patch::log("lan: maps\\%s left out of the match maps until the game starts again - its mods come then", folder.c_str());
            continue;
        }
        if (*mp_maps::path_problem(path)) {
            if (extra) extra->not_offered.push_back(folder);
            continue;
        }
        bool listed = false;
        for (const Map& m : list) listed |= lstrcmpiA(m.path.c_str(), path.c_str()) == 0;
        if (!listed) list.push_back({path, found.second});
    }
    return list;
}

// The list HOST GAME's MAP row shows (LanMaps reads it anew - when the page opens and at every step of the row -,
// LanMap and LanHost take from it), so the map hosted is the one the row showed. The joining side reads afresh.
std::mutex g_shown_mu;
std::vector<Map> g_shown;
std::vector<std::string> g_not_offered;
std::vector<Skipped> g_skipped;
std::vector<Map> shown_maps(bool fresh) {
    std::lock_guard<std::mutex> l(g_shown_mu);
    if (fresh || g_shown.empty()) {
        MapsRead extra;
        g_shown = read_maps(&extra);
        if (extra.not_offered != g_not_offered && !extra.not_offered.empty()) {
            std::string names;
            for (const std::string& f : extra.not_offered) names += (names.empty() ? "" : ", ") + f;
            patch::log("lan: switched as match maps but not offered - a name with a space, not ASCII or too long: %s", names.c_str());
        }
        g_not_offered = extra.not_offered;
        if (extra.skipped != g_skipped && !extra.skipped.empty()) {
            std::string names;
            for (const Skipped& s : extra.skipped) names += (names.empty() ? "" : ", ") + s.path + " (" + s.why + ")";
            patch::log("lan: lines of maps\\custom_maps\\pvp.lst not offered - long: over 64 characters, ascii: not ASCII, path: \"..\", "
                       "space: a space, gone: no such file, notmap: not a map file: %s", names.c_str());
        }
        g_skipped = extra.skipped;
    }
    return g_shown;
}
// A note for the page's lines while nothing else is said there: the first switched map HOST GAME cannot offer, else
// the first line of pvp.lst it does not offer, with the reason.
std::string not_offered_note() {
    std::lock_guard<std::mutex> l(g_shown_mu);
    if (!g_not_offered.empty())
        return ui_printf(ui_format("LanMapNotOffered", "The match map %s is not offered: its name has a space or a letter with "
                                                       "a mark, or is too long. Rename it in the editor."),
                         g_not_offered[0].c_str());
    if (g_skipped.empty()) return "";
    const std::string& why = g_skipped[0].why;
    const std::string reason =
        why == "long"    ? ui_text("LanPvpLong", "its path is over 64 characters")
        : why == "ascii" ? ui_text("LanPvpAscii", "its path has a letter with a mark")
        : why == "path"  ? ui_text("LanPvpPath", "its path has \"..\"")
        : why == "space" ? ui_text("LanPvpSpace", "its path has a space")
        : why == "gone"  ? ui_text("LanPvpGone", "there is no such file")
                         : ui_text("LanPvpNotMap", "it is not a map file");
    return ui_printf(ui_format("LanPvpNotOffered", "The map %s of maps\\custom_maps\\pvp.lst is not offered: %s."), g_skipped[0].path.c_str(),
                     reason.c_str());
}


std::vector<mp_maps::Map> lan_maps_of(const std::vector<Map>& maps) {
    std::vector<mp_maps::Map> out;
    for (const Map& m : maps) out.push_back({m.path, m.title});
    return out;
}

// The joining side has not the host's map in its list: the map named (the host's text only shown, cut and printable,
// never opened) and what to do. Whether a map of that path is installed here but not switched is told by this game's
// own maps (custom_maps_found), not by the disk at the given path.
std::string missing_map_words(const std::string& given) {
    std::string shown;
    for (char c : given) if (c >= 0x21 && c <= 0x7e && shown.size() < 64) shown += c;
    if (shown.empty()) shown = "?";
    bool here = false;
    for (const auto& found : custom_maps_found())
        here |= mp_maps::same_path("maps\\" + found.first + "\\" + found.first + ".map", shown);   // any case: one folder
    patch::log("lan: the host's map %s is not in this game's list of match maps - %s", shown.c_str(),
               here ? "installed here, not switched as a match map" : "not installed here");
    if (here)
        return ui_printf(ui_format("LanMapNotMatch", "You have the game's map %s, but it is not a match map here: open it in "
                                                     "the editor and switch MATCH MAP on (Mission settings, MULTIPLAYER), or "
                                                     "take the host's copy."),
                         shown.c_str());
    return ui_printf(ui_format("LanMapMissing", "You do not have the game's map %s: get it from the host and put its folder "
                                                "in maps\\ (or File > Import map in the editor), then join again."),
                     shown.c_str());
}

std::string speed_text(int tenths) { return std::to_string(tenths / 10) + "." + std::to_string(tenths % 10); }

void wsa_start() {
    static bool done = false;
    if (done) return;
    WSADATA d;
    WSAStartup(MAKEWORD(2, 2), &d);
    done = true;
}

// This machine's IPv4 addresses (adapters that are up, not the loopback), with the port: what the host tells the
// other player (the page shows SHOWN_ADDRESSES of them and the number of the others). LOCOFIX_LAN_TEST_ADDRESSES
// (tests): "a,b,c..." in their place.
std::vector<std::string> local_addresses(int port) {
    ULONG size = 16384;
    std::vector<uint8_t> buf(size);
    auto* list = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
    const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    std::vector<std::string> out;
    char test[256] = {};
    if (GetEnvironmentVariableA("LOCOFIX_LAN_TEST_ADDRESSES", test, sizeof test) && test[0]) {
        for (const char* p = test; *p;) {
            const char* e = std::strchr(p, ',');
            const std::string ip = e ? std::string(p, e) : std::string(p);
            out.push_back(ip + ":" + std::to_string(port));
            if (!e) break;
            p = e + 1;
        }
        return out;
    }
    if (GetAdaptersAddresses(AF_INET, flags, nullptr, list, &size) != NO_ERROR) return out;
    for (auto* a = list; a && out.size() < 64; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (auto* u = a->FirstUnicastAddress; u && out.size() < 64; u = u->Next) {
            char ip[INET_ADDRSTRLEN] = {};
            inet_ntop(AF_INET, &reinterpret_cast<sockaddr_in*>(u->Address.lpSockaddr)->sin_addr, ip, sizeof ip);
            if (!ip[0] || std::strncmp(ip, "127.", 4) == 0 || std::strncmp(ip, "169.254.", 8) == 0) continue;
            out.push_back(std::string(ip) + ":" + std::to_string(port));
        }
    }
    return out;
}

// ---- the connection ----

// A hosting or a joining: the thread's and the menu's, under its mutex. A new one is a new Game; a thread of an old
// one only ever touches its own.
struct Game {
    std::mutex mu;
    bool hosting = false;
    int state = LAN_BUSY;
    std::string message, map_title, speed, money;
    std::vector<std::string> addresses;
    // what the menu asked
    std::string password, host;
    int port = lan_auth::PORT, map = -1, a_speed = 10, a_money = 1000;
    // the match
    std::string match_map, key;
    bool claimed = false;   // the host's: a joiner is being told GO (lan.cpp host_one)
    std::string peer;   // the host's: the address of the joiner the match is with (its place in the match is kept)
    int match_speed = 10, match_money = 1000;
    uint32_t seed = 0;
    std::atomic<bool> closing{false};
    SOCKET sock = INVALID_SOCKET;     // the connection (or the listening socket): shut down by LanCancel
    struct Pending {
        SOCKET s;
        std::string ip;
        DWORD at;               // accepted (GetTickCount)
        bool proved = false;    // came to the password and gave the right one: never pushed out
        DWORD challenged = 0;   // the right HELLO came and the PAKE went (GetTickCount): not pushed out for PROOF_MS
        bool pushed = false;    // pushed out for a newcomer: shut down, its thread ends it
    };
    std::vector<Pending> conns;       // the host's joiners in their handshakes: shut down by LanCancel too
    std::set<std::string> proved;     // addresses that gave the right password in this hosting
    int wrong_passwords = 0;          // in this hosting (MAX_WRONG_PASSWORDS)
    // how often each address connected lately: this window's count and the one before (RECENT_MS each)
    std::map<std::string, std::pair<unsigned, unsigned>> recent;
    DWORD recent_at = GetTickCount();

    void challenge(SOCKET c) {
        std::lock_guard<std::mutex> l(mu);
        for (Pending& p : conns)
            if (p.s == c) p.challenged = GetTickCount() | 1;
    }

    void prove(SOCKET c, const std::string& ip) {
        std::lock_guard<std::mutex> l(mu);
        proved.insert(ip);
        for (Pending& p : conns)
            if (p.s == c) p.proved = true;
    }
    // a game through the internet
    bool internet = false;
    std::string code, relay;                    // the joiner's code as typed; the match's relay (the server's)
    wormhole::Server server;                    // the game server the player chose (wormhole.h)
    std::shared_ptr<wormhole::Meeting> meeting;   // the meeting of the moment: cancelled by LanCancel

    ~Game() {   // with the hosting or the joining: its secrets
        wipe(password);
        wipe(code);
        wipe(key);
        if (internet)
            for (std::string& a : addresses) wipe(a);   // the host's code as the page showed it
    }

    void set(int st, const std::string& msg) {
        std::lock_guard<std::mutex> l(mu);
        state = st;
        message = msg;
    }
    void note(const std::string& msg) {
        std::lock_guard<std::mutex> l(mu);
        message = msg;
    }
    void hold(SOCKET s) {
        std::lock_guard<std::mutex> l(mu);
        sock = s;
    }
};

// A line of text on a socket: at most MAX_LINE bytes, printable ASCII, all of it by the deadline. With start: false
// at the first byte that differs from it (a line that is not the one expected is not read to its end).
bool read_line(SOCKET s, std::string& line, const lan_auth::Deadline& by, const char* start = nullptr) {
    line.clear();
    const size_t n = start ? std::strlen(start) : 0;
    for (;;) {
        char ch;
        if (!by.readable(s) || recv(s, &ch, 1, 0) != 1) return false;
        if (ch == '\n') return line.size() >= n;
        if (line.size() >= MAX_LINE || ch < 0x20 || ch > 0x7e) return false;
        if (line.size() < n && ch != start[line.size()]) return false;
        line += ch;
    }
}
bool send_line(SOCKET s, const std::string& line) {
    const std::string t = line + "\n";
    return send(s, t.data(), static_cast<int>(t.size()), 0) == static_cast<int>(t.size());
}
// After the proofs, the settings go as records of the connection's Channel (lan_auth.h: AES-256-GCM): a line of
// printable ASCII each, at most MAX_LINE bytes. False: the connection failed, or the record is not one (its tag).
bool send_record(SOCKET s, lan_auth::Channel& ch, const std::string& line) {
    const std::string r = ch.seal(line.data(), line.size(), MAX_LINE);
    return !r.empty() && send(s, r.data(), static_cast<int>(r.size()), 0) == static_cast<int>(r.size());
}
bool recv_exact(SOCKET s, char* p, int n, const lan_auth::Deadline& by) {
    while (n > 0) {
        if (!by.readable(s)) return false;
        const int k = recv(s, p, n, 0);
        if (k <= 0) return false;
        p += k; n -= k;
    }
    return true;
}
bool read_record(SOCKET s, lan_auth::Channel& ch, std::string& line, const lan_auth::Deadline& by) {
    uint8_t len[2];
    if (!recv_exact(s, reinterpret_cast<char*>(len), 2, by)) return false;
    const unsigned n = len[0] | static_cast<unsigned>(len[1]) << 8;
    if (n == 0 || n > MAX_LINE) return false;
    line.assign(ch.body(n), '\0');
    if (!recv_exact(s, &line[0], static_cast<int>(line.size()), by) || !ch.open(len, line)) return false;
    for (char c : line) if (c < 0x20 || c > 0x7e) return false;
    return true;
}
void timeouts(SOCKET s) {
    DWORD ms = READ_MS;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>(&ms), sizeof ms);
    setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*>(&ms), sizeof ms);
    BOOL nodelay = TRUE;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&nodelay), sizeof nodelay);
}

// ---- the files, before the match (protocol 6; docs/dev/lockstep-design.md "Which files differ") ----
//
// The two games compare in the menu what the match's Hello will compare and the menu can read without the level:
// the scripts the map's level includes, the map's own files, objects.res, the mods merged in use. Each sends its
// summed hashes on a line (FILES <edition> <language> <scripts> <map> <objects> <mods>, the joiner's first); when
// they differ, each sends the lists of the groups that differ (mp_files.h; the joiner's first) and both name the
// files: the joiner's page says it, the host's notes it and goes on waiting. Only what agrees goes on to READY - the
// match's own check (its Hello) stays the last word: the pictures and the script's logic can only be known there.

struct MyFiles {
    std::string edition, language;
    std::vector<mp_files::Group> groups;   // scripts, map, objects, mods (the mods one by one only when listed: lists_of)
    bool scripts_cut = false;              // the level includes more scripts than are compared (mp_files.cpp MAX_SCRIPTS)
};
constexpr const char* DECIDING[] = {"scripts", "map", "objects", "mods"};   // the summary's order
constexpr size_t LIST_ROOM_LAN = 60000, LIST_ROOM_NET = 6000;   // the lists' text: records of the menu, a meeting's message
constexpr unsigned MAX_LIST_RECORDS = 160;

MyFiles my_files(const std::string& map) {
    MyFiles f;
    f.edition = mp_edition_code();
    f.language = mp_files::lower(language_code());
    f.groups = {mp_script_group(map, &f.scripts_cut), mp_map_group(map), mp_objects_group(), mp_mods_group()};
    return f;
}
// The page's note when the map's level includes more scripts than are compared (599): before, nothing said it. The
// page shows it only until the handshake's next words, so the match says it again in its chat (mp.cpp, g_scripts_cut).
const char* scripts_cut_note() {
    return ui_text("LanScriptsCut", "This map's level includes more than 400 scripts: those past them are not compared with the other "
                                    "game's, so a difference there is not seen.");
}
const mp_files::Group* group_of(const MyFiles& f, const std::string& id) {
    for (const mp_files::Group& g : f.groups)
        if (g.id == id) return &g;
    return nullptr;
}
std::string summary_line(const MyFiles& f) {
    std::string s = "FILES " + f.edition + " " + (f.language.empty() ? "?" : f.language);
    for (const char* id : DECIDING) {
        char t[16];
        std::snprintf(t, sizeof t, " %08x", static_cast<unsigned>(mp_group_hash(*group_of(f, id))));
        s += t;
    }
    return s;
}
struct Summary {
    std::string edition, language;
    std::vector<std::string> hashes;
};
bool token_ok(const std::string& t) {   // an edition's or a language's code as the other game tells it
    if (t.empty() || t.size() > 16) return false;
    for (char c : t)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '?')) return false;
    return true;
}
bool read_summary(const std::string& line, Summary& s) {
    const std::vector<std::string> w = words(line, 8);
    if (w.size() != 7 || w[0] != "FILES" || !token_ok(w[1]) || !token_ok(w[2])) return false;
    s.edition = w[1], s.language = w[2];
    s.hashes.assign(w.begin() + 3, w.end());
    for (const std::string& h : s.hashes) {
        uint8_t b[4];
        if (h.size() != 8 || !lan_auth::unhex(h, b, 4)) return false;
    }
    return true;
}
// The groups whose sums differ (with the mods one by one when the mods do, for the words).
std::vector<std::string> differing(const MyFiles& mine, const Summary& theirs) {
    const std::vector<std::string> w = words(summary_line(mine), 8);
    std::vector<std::string> out;
    for (size_t i = 0; i < 4; ++i)
        if (w[3 + i] != theirs.hashes[i]) out.push_back(DECIDING[i]);
    if (std::find(out.begin(), out.end(), "mods") != out.end()) out.push_back("modlist");
    return out;
}
// The lists of these groups, with their states (a state reads the file again: only now), as text of `room` bytes.
std::vector<mp_files::Group> lists_of(const MyFiles& f, const std::vector<std::string>& ids) {
    std::vector<mp_files::Group> out;
    for (const std::string& id : ids)
        if (id == "modlist") {   // each mod's files read: only now
            out.push_back(mp_modlist_group());
        } else if (const mp_files::Group* g = group_of(f, id)) {
            out.push_back(*g);
            mp_group_states(out.back());
        }
    return out;
}
// The words of a refusal for the page, the detail kept for the problem report (mp_record_refusal).
std::string refusal(const MyFiles& mine, const std::vector<mp_files::Group>& lists, const std::string& their_text, const Summary& theirs,
                    const char* where, const std::string& map) {
    std::vector<mp_files::Group> other;
    std::string why;
    if (!mp_files::parse(their_text, other, &why)) {
        patch::log("lan: the other game's lists of files are not ones (%s) - left out", why.c_str());
        other.clear();
    }
    std::string page, detail;
    mp_refusal_words(lists, other, PAGE_WIDTH, mp_files::PAGE_LINES, page, detail);
    const std::string head = std::string(where) + " the match on " + map + "\r\n  this game: edition " + mine.edition + ", language " +
                             mine.language + "; the other: edition " + theirs.edition + ", language " + theirs.language + "\r\n";
    mp_record_refusal("the menu", head + detail, page);
    patch::log("lan: the two games are not the same - %s\n%s", where, detail.c_str());
    g_report_offer = true;
    return page;
}
// The lists on the menu's connection: LIST <n>, then n records of the text.
bool send_lists(SOCKET s, lan_auth::Channel& ch, const std::string& text) {
    const std::vector<std::string> parts = mp_files::pieces(text, MAX_LINE - 16);
    if (!send_record(s, ch, "LIST " + std::to_string(parts.size()))) return false;
    for (const std::string& p : parts)
        if (!send_record(s, ch, p)) return false;
    return true;
}
bool read_lists(SOCKET s, lan_auth::Channel& ch, const lan_auth::Deadline& by, std::string& text) {
    std::string line;
    if (!read_record(s, ch, line, by)) return false;
    const std::vector<std::string> w = words(line, 3);
    if (w.size() != 2 || w[0] != "LIST" || w[1].empty() || w[1].size() > 3) return false;
    for (char c : w[1])
        if (c < '0' || c > '9') return false;
    const unsigned n = static_cast<unsigned>(std::atoi(w[1].c_str()));
    if (n > MAX_LIST_RECORDS) return false;
    text.clear();
    for (unsigned i = 0; i < n; ++i) {
        if (!read_record(s, ch, line, by)) return false;
        text += (text.empty() ? "" : " ") + line;
    }
    return true;
}

// ---- the host ----

// One joiner on c, the protocol of docs/dev/lockstep-design.md section 2. True: the match is agreed (g.key, g.seed set) -
// by the first joiner to finish, when several are in their handshakes (host_joiner below). The joiner's HELLO must
// come within HELLO_MS of the accept (lan_auth::FIRST_MS from an address that proved the password before), the whole
// handshake within HANDSHAKE_MS.
bool host_one(Game& g, SOCKET c, const std::string& password, const Map& map, const MyFiles& files, const std::string& from) {
    DWORD hello_ms;
    {
        std::lock_guard<std::mutex> l(g.mu);
        hello_ms = g.proved.count(from) ? lan_auth::FIRST_MS : HELLO_MS;
    }
    const lan_auth::Deadline first(hello_ms), whole(lan_auth::HANDSHAKE_MS);
    std::string line;
    if (!read_line(c, line, first, "HELLO OL-LAN ")) {
        g_stranger_log.say(patch::log, "lan: %s sent no HELLO of the game within %u s - disconnected", from.c_str(), hello_ms / 1000);
        return false;
    }
    std::vector<std::string> w = words(line, 6);
    if (w.size() < 4 || w[0] != "HELLO" || w[1] != "OL-LAN") return false;   // not our game: no word
    if (w[2] != PROTOCOL) {   // an older game reads this line as it always did: another version
        send_line(c, "ERROR protocol");
        g.note(std::string(ui_text("LanTheirProtocol", "A player came with another version of the game: ")) + from);
        return false;
    }
    if (w[3] != mp_game_version()) {   // this game's version's name after the word: the joiner's page says both
        send_line(c, "ERROR version " + version_name());
        const std::string theirs = w.size() == 6 && version_word(w[5]) ? w[5] : "?";
        g.note(std::string(ui_text("LanTheirVersion", "A player came with another version of the game: ")) + from + " (" + theirs + ")");
        return false;
    }
    // The key from the password: the session's id is the joiner's nonce and ours, our CPace message goes with our
    // nonce, the joiner's comes back with its proof that it has the same key - before the host says anything made
    // with it: one who guesses gets "ERROR password" and no more.
    uint8_t random[cpace::RANDOM], mine[cpace::MESSAGE], theirs[cpace::MESSAGE], nj[cpace::NONCE], nh[cpace::NONCE], key[32], pj[32], expect[32];
    struct Wipe {   // the key goes with this joiner
        uint8_t* a;
        ~Wipe() { SecureZeroMemory(a, 32); }
    } wipe{key};
    cpace::Side pake;
    if (w.size() != 6 || !version_word(w[5]) || !lan_auth::unhex(w[4], nj, sizeof nj) || !lan_auth::random(random, sizeof random) ||
        !lan_auth::random(nh, sizeof nh))
        return false;   // not a HELLO of the game's
    pake.start(password, lan_auth::PAKE_ID, lan_auth::bytes(nj, sizeof nj) + lan_auth::bytes(nh, sizeof nh), random, mine);
    SecureZeroMemory(random, sizeof random);
    g.challenge(c);   // a HELLO of the game: its place is kept for its proof (PROOF_MS)
    if (!send_line(c, "PAKE " + lan_auth::hex(nh, sizeof nh) + " " + lan_auth::hex(mine, sizeof mine)) || !read_line(c, line, whole)) {
        if (whole.over()) g_stranger_log.say(patch::log, "lan: %s did not finish the handshake within %u s - disconnected", from.c_str(), lan_auth::HANDSHAKE_MS / 1000);
        return false;
    }
    w = words(line, 3);
    if (w.size() != 3 || w[0] != "PROOF" || !lan_auth::unhex(w[1], theirs, sizeof theirs) || !lan_auth::unhex(w[2], pj, 32) ||
        !pake.finish(theirs, sizeof theirs, key))
        return false;   // not a message of the game's
    lan_auth::mac(key, lan_auth::JOIN, "", "", expect);
    if (!lan_auth::same(pj, expect, 32)) {
        Sleep(WRONG_MS);
        send_line(c, "ERROR password");
        g_stranger_log.say(patch::log, "lan: %s gave a wrong password", from.c_str());
        bool ended = false;
        {
            std::lock_guard<std::mutex> l(g.mu);
            if (g.state == LAN_HOSTING && !g.claimed && !g.closing) {   // not while a joiner is being told GO
                ended = ++g.wrong_passwords >= MAX_WRONG_PASSWORDS;
                if (ended) {   // run_host sees the state and stops: the port closed, the handshakes under way ended
                    g.state = LAN_FAILED;
                    g.message = ui_text("LanTooManyPasswords", "A wrong password was tried three times. Hosting has stopped - host again.");
                } else {
                    g.message = std::string(ui_text("LanTheirPassword", "A player tried a wrong password: ")) + from;
                }
            }
        }
        if (ended) patch::log("lan: %d wrong passwords - hosting ends", MAX_WRONG_PASSWORDS);
        return false;
    }
    g.prove(c, from);   // knows the password: its place is no longer given to a newcomer
    uint8_t ph[32], match[32], seed_b[4];
    struct WipeMatch {   // the match key, on every way out
        uint8_t* a;
        ~WipeMatch() { SecureZeroMemory(a, 32); }
    } wipe_match{match};
    lan_auth::mac(key, lan_auth::HOST, "", "", ph);
    if (!send_line(c, "WELCOME " + lan_auth::hex(ph, 32))) return false;
    lan_auth::Channel ch;   // from here on encrypted: the settings, the joiner's answer
    if (!ch.start(key, lan_auth::KEY_HOST, lan_auth::KEY_JOIN, "", true)) return false;
    lan_auth::mac(key, lan_auth::MATCH, "", "", match);
    if (!lan_auth::random(seed_b, 4)) return false;
    uint32_t seed = (static_cast<uint32_t>(seed_b[0]) << 24 | seed_b[1] << 16 | seed_b[2] << 8 | seed_b[3]) & 0x7fffffff;
    if (!seed) seed = 1;
    int speed, money;
    {
        std::lock_guard<std::mutex> l(g.mu);
        speed = g.a_speed, money = g.a_money;
    }
    if (!send_record(c, ch, "SETTINGS " + std::to_string(seed) + " " + std::to_string(speed) + " " + std::to_string(money) + " " +
                                mp_map_hash(map.path) + " " + map.path))
        return false;
    if (!read_record(c, ch, line, whole)) {
        if (whole.over()) g_stranger_log.say(patch::log, "lan: %s did not finish the handshake within %u s - disconnected", from.c_str(), lan_auth::HANDSHAKE_MS / 1000);
        return false;
    }
    if (line == "ERROR map") {
        g.note(std::string(ui_text("LanTheirMapMissing", "The player who came does not have this map: ")) + from);
        return false;
    }
    // the files (protocol 6): the joiner's summary, ours back; where they differ, its lists, then ours, and the words
    Summary their_files;
    if (!read_summary(line, their_files) || !send_record(c, ch, summary_line(files))) return false;
    const std::vector<std::string> ids = differing(files, their_files);
    if (!ids.empty()) {
        std::string their_text;
        const std::vector<mp_files::Group> lists = lists_of(files, ids);
        if (!read_lists(c, ch, whole, their_text) || !send_lists(c, ch, mp_files::encode(lists, LIST_ROOM_LAN))) their_text.clear();
        g.note(refusal(files, lists, their_text, their_files, "the menu, hosting:", map.path));
        return false;
    }
    if (!read_record(c, ch, line, whole) || line != "READY") return false;
    {   // the first to come this far is the match: it is told GO, a later one that another was quicker
        std::unique_lock<std::mutex> l(g.mu);
        if (g.closing || g.state == LAN_FAILED) return false;   // stopped, or ended by wrong passwords
        if (g.state == LAN_MATCHED || g.claimed) {
            l.unlock();
            send_record(c, ch, "ERROR taken");
            return false;
        }
        g.claimed = true;
    }
    if (!send_record(c, ch, "GO")) {
        std::lock_guard<std::mutex> l(g.mu);
        g.claimed = false;
        return false;
    }
    std::lock_guard<std::mutex> l(g.mu);
    if (g.closing) return false;   // the hosting stopped meanwhile
    g.key = lan_auth::hex(match, 32);
    SecureZeroMemory(match, sizeof match);
    g.seed = seed;
    g.match_map = map.path;
    g.match_speed = speed;
    g.match_money = money;
    g.peer = from;
    g.state = LAN_MATCHED;
    g.message.clear();
    patch::log("lan: %s joined - the match on %s, speed %s, money %d", from.c_str(), map.path.c_str(), speed_text(speed).c_str(), money);
    return true;
}

// The hosting's own: what every joiner's handshake needs (its thread may outlast run_host).
struct HostKeys {
    std::string password;   // every joiner's CPace is made with it
    Map map;
    MyFiles files;          // the hosting's files as the joiners' summaries are compared with (my_files, once)
    ~HostKeys() { if (!password.empty()) SecureZeroMemory(&password[0], password.size()); }
};

// A joiner's handshake, in a thread of its own: the host takes several at once (MAX_JOINERS, MAX_JOINERS_FROM_ONE
// from one address, the oldest without the password making room for a newcomer), so one who connects again and
// again, or sends slowly, keeps nobody else out.
void host_joiner(std::shared_ptr<Game> gp, std::shared_ptr<HostKeys> k, SOCKET c, std::string ip) {
    Game& g = *gp;
    if (!g.closing) host_one(g, c, k->password, k->map, k->files, ip);
    {
        std::lock_guard<std::mutex> l(g.mu);
        g.conns.erase(std::remove_if(g.conns.begin(), g.conns.end(), [c](const Game::Pending& p) { return p.s == c; }), g.conns.end());
    }
    closesocket(c);
}

void run_host(std::shared_ptr<Game> gp) {
    Game& g = *gp;
    std::string password;
    int port, mi;
    {
        std::lock_guard<std::mutex> l(g.mu);
        password = g.password, port = g.port, mi = g.map;
        wipe(g.password);   // this thread has it now, and from here the joiners' handshakes (HostKeys)
    }
    WipeAtEnd wipe_password{password};
    const std::vector<Map> maps = shown_maps(false);
    if (mi < 0 || mi >= static_cast<int>(maps.size())) { g.set(LAN_FAILED, ui_text("LanNoMap", "No such map.")); return; }
    int tries = 0;   // the port ours alone; a match just ended may still hold it a moment (lan_auth::listen_exclusive)
    const SOCKET ls = lan_auth::listen_exclusive(static_cast<unsigned short>(port), 8, 5000, &tries);
    if (tries > 1) patch::log("lan: port %d %s at bind %d", port, ls == INVALID_SOCKET ? "still in use" : "ours", tries);
    if (ls == INVALID_SOCKET) {
        g.set(LAN_FAILED, std::string(ui_text("LanNoPort", "The port could not be opened (another program uses it?): ")) + std::to_string(port));
        return;
    }
    g.hold(ls);
    {
        std::lock_guard<std::mutex> l(g.mu);
        g.addresses = local_addresses(port);
        if (g.closing) { closesocket(ls); return; }
        g.state = LAN_HOSTING;
    }
    std::string shown;
    for (const std::string& a : g.addresses) shown += (shown.empty() ? "" : ", ") + a;
    patch::log("lan: hosting on port %d (%s)", port, shown.c_str());
    auto keys = std::make_shared<HostKeys>();
    keys->password = password;
    wipe(password);
    keys->map = maps[mi];
    keys->files = my_files(maps[mi].path);
    if (keys->files.scripts_cut) g.note(scripts_cut_note());
    DWORD refused_said = GetTickCount() - 10000;
    while (!g.closing) {
        {
            std::lock_guard<std::mutex> l(g.mu);
            if (g.state != LAN_HOSTING) break;   // matched, or ended by wrong passwords (host_one)
        }
        fd_set set;
        timeval tv = {0, 200000};
        FD_ZERO(&set);
        FD_SET(ls, &set);
        if (select(0, &set, nullptr, nullptr, &tv) <= 0) continue;
        sockaddr_in from = {};
        int n = sizeof from;
        SOCKET c = accept(ls, reinterpret_cast<sockaddr*>(&from), &n);
        if (c == INVALID_SOCKET) continue;
        char ip[INET_ADDRSTRLEN] = {};
        inet_ntop(AF_INET, &from.sin_addr, ip, sizeof ip);
        bool take;
        std::string pushed;   // the address whose handshake made room
        unsigned pushed_n = 0, new_n = 0;
        {
            std::lock_guard<std::mutex> l(g.mu);
            const DWORD now = GetTickCount();
            if (now - g.recent_at >= RECENT_MS) {   // a new window: this one's counts become the one before's
                for (auto it = g.recent.begin(); it != g.recent.end();) {
                    it->second = {0, now - g.recent_at >= 2 * RECENT_MS ? 0 : it->second.first};
                    it = it->second.second ? std::next(it) : g.recent.erase(it);
                }
                g.recent_at = now;
            }
            auto& r = g.recent[ip];
            ++r.first;
            auto often = [&g](const std::string& a) { auto it = g.recent.find(a); return it == g.recent.end() ? 0u : it->second.first + it->second.second; };
            new_n = often(ip);
            unsigned live = 0, mine = 0, victim_n = 0;
            Game::Pending* victim = nullptr;   // without the password, of the address that connected most often, the oldest
            for (Game::Pending& p : g.conns) {
                if (p.pushed) continue;
                ++live;
                if (p.ip == ip) ++mine;
                if (p.proved || (p.challenged && now - p.challenged < PROOF_MS)) continue;
                const unsigned n = often(p.ip);
                if (!victim || n > victim_n || (n == victim_n && now - p.at > now - victim->at)) victim = &p, victim_n = n;
            }
            // full: a newcomer takes the place of one whose address connected more often than its own - the player
            // who connects once gets in, a stranger who connects again and again only waits for a free place
            take = g.state != LAN_MATCHED && mine < MAX_JOINERS_FROM_ONE && (live < MAX_JOINERS || (victim && victim_n > new_n));
            if (take && live >= MAX_JOINERS) {   // its thread ends at once
                victim->pushed = true;
                pushed = victim->ip;
                pushed_n = victim_n;
                shutdown(victim->s, SD_BOTH);
            }
            if (take) g.conns.push_back({c, ip, now});
        }
        if (!pushed.empty())
            g_stranger_log.say(patch::log, "lan: the queue full (%u) - a handshake of %s (%u connections lately) makes room for %s (%u)",
                               MAX_JOINERS, pushed.c_str(), pushed_n, ip, new_n);
        if (!take) {   // one address holds no more than its share, the others still get in
            if (GetTickCount() - refused_said >= 10000) {   // said once in a while: a flood does not fill the log
                patch::log("lan: %s refused - %u handshakes at once at most, %u from one address", ip, MAX_JOINERS, MAX_JOINERS_FROM_ONE);
                refused_said = GetTickCount();
            }
            closesocket(c);
            continue;
        }
        timeouts(c);
        std::thread(host_joiner, gp, keys, c, std::string(ip)).detach();
    }
    closesocket(ls);
    g.hold(INVALID_SOCKET);
    std::lock_guard<std::mutex> l(g.mu);   // matched or stopped: the handshakes still going end now
    for (const Game::Pending& p : g.conns) shutdown(p.s, SD_BOTH);
}

// ---- the joiner ----

void run_join(std::shared_ptr<Game> gp) {
    Game& g = *gp;
    std::string host, password;
    int port;
    {
        std::lock_guard<std::mutex> l(g.mu);
        host = g.host, password = g.password, port = g.port;
        wipe(g.password);
    }
    WipeAtEnd wipe_password{password};
    auto failed = [&g](const char* key, const char* english, const std::string& more = "") {
        if (!g.closing) g.set(LAN_FAILED, std::string(ui_text(key, english)) + more);
    };
    const std::string version = mp_game_version();   // before the connection: its HELLO goes at once (HELLO_MS)
    addrinfo hints = {}, *res = nullptr;
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host.c_str(), std::to_string(port).c_str(), &hints, &res) != 0 || !res) {
        failed("LanNoHost", "The host's address is not known: ", host);
        return;
    }
    SOCKET s = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    g.hold(s);
    const bool connected = !g.closing && connect(s, res->ai_addr, static_cast<int>(res->ai_addrlen)) == 0;
    const int connect_error = connected ? 0 : WSAGetLastError();
    freeaddrinfo(res);
    struct Close {
        Game& g; SOCKET s;
        ~Close() { g.hold(INVALID_SOCKET); closesocket(s); }
    } close_it{g, s};
    if (!connected) {   // why, as far as this side can tell: refused there, or nothing came back at all
        patch::log("lan: the connection to the host failed (error %d)", connect_error);
        if (connect_error == WSAECONNREFUSED)
            failed("LanRefused", "The host's computer refused the connection: the game is not hosted there, or on another port.");
        else if (connect_error == WSAETIMEDOUT || connect_error == WSAEHOSTUNREACH || connect_error == WSAENETUNREACH)
            failed("LanNoAnswerWhy", "No answer from that address. A firewall on the host's computer may block the game (allow "
                                     "Locoland.exe there), or the address is not reachable from here - with a VPN such as Radmin, use "
                                     "the host's VPN address.");
        else
            failed("LanNoAnswer", "Nobody answers there - is the game hosted, the address and the port right?");
        return;
    }
    timeouts(s);
    std::string line;
    uint8_t random[cpace::RANDOM], mine[cpace::MESSAGE], theirs[cpace::MESSAGE], nj[cpace::NONCE], nh[cpace::NONCE], key[32], pj[32], expect[32], ph[32];
    struct Wipe {
        uint8_t* a;
        ~Wipe() { SecureZeroMemory(a, 32); }
    } wipe{key};
    // the key from the password: our nonce goes with HELLO, the host's comes back with its CPace message, ours goes
    // with our proof (the session's id is both nonces, ours first)
    cpace::Side pake;
    if (!lan_auth::random(random, sizeof random) || !lan_auth::random(nj, sizeof nj)) { failed("LanNoRandom", "No random numbers from the system."); return; }
    // an older host took one joiner at a time and could be busy with another (lan_auth::HANDSHAKE_MS at most)
    if (!send_line(s, std::string("HELLO OL-LAN ") + PROTOCOL + " " + version + " " + lan_auth::hex(nj, sizeof nj) + " " + version_name()) ||
        !read_line(s, line, lan_auth::Deadline(lan_auth::HANDSHAKE_MS + READ_MS))) {
        failed("LanNotGame", "Something answers there, but not a hosted OpenLocoland game.");
        return;
    }
    if (line.compare(0, 14, "ERROR version ") == 0 && version_word(line.substr(14))) {   // the host said its version's name
        const std::string their_name = line.substr(14), my_name = version_name();
        if (!g.closing)
            g.set(LAN_FAILED, their_name == my_name ? mp_files::fill(ui_text("LanVersionSameName", "Both games are %1, but their LocoFix.dll or "
                                                                             "Locoland.exe differ: run Setup of %1 again on both computers."), my_name)
                                                    : mp_files::fill(ui_text("LanVersionNamed", "The host has OpenLocoland %1, this game %2: both "
                                                                             "players need the same version."), their_name, my_name));
        return;
    }
    if (line == "ERROR version" || line == "ERROR protocol") { failed("LanVersion", "The host has another version of the game."); return; }
    std::vector<std::string> w = words(line, 3);
    if (w.size() != 3 || w[0] != "PAKE" || !lan_auth::unhex(w[1], nh, sizeof nh) || !lan_auth::unhex(w[2], theirs, sizeof theirs)) {
        failed("LanNotGame", "Something answers there, but not a hosted OpenLocoland game.");
        return;
    }
    pake.start(password, lan_auth::PAKE_ID, lan_auth::bytes(nj, sizeof nj) + lan_auth::bytes(nh, sizeof nh), random, mine);
    SecureZeroMemory(random, sizeof random);
    sha256::wipe(password);   // it is in our message alone: the agreement keeps nothing of it (cpace::Side)
    if (!pake.finish(theirs, sizeof theirs, key)) {
        failed("LanNotGame", "Something answers there, but not a hosted OpenLocoland game.");
        return;
    }
    lan_auth::mac(key, lan_auth::JOIN, "", "", pj);
    if (!send_line(s, "PROOF " + lan_auth::hex(mine, sizeof mine) + " " + lan_auth::hex(pj, 32)) || !read_line(s, line, lan_auth::Deadline(READ_MS))) {
        failed("LanLost", "The host closed the connection.");
        return;
    }
    if (line == "ERROR password") { failed("LanWrongPassword", "Wrong password."); return; }
    w = words(line, 2);
    if (w.size() != 2 || w[0] != "WELCOME" || !lan_auth::unhex(w[1], ph, 32)) {
        failed("LanNotGame", "Something answers there, but not a hosted OpenLocoland game.");
        return;
    }
    lan_auth::mac(key, lan_auth::HOST, "", "", expect);
    if (!lan_auth::same(ph, expect, 32)) {   // it let us in without knowing the password: not the host we meant
        patch::log("lan: %s did not prove it knows the password", host.c_str());
        failed("LanHostNoPassword", "The host did not prove it knows the password - not the game you meant. Disconnected.");
        return;
    }
    lan_auth::Channel ch;   // from here on encrypted: the settings, our answer
    if (!ch.start(key, lan_auth::KEY_HOST, lan_auth::KEY_JOIN, "", false)) {
        failed("LanNotGame", "Something answers there, but not a hosted OpenLocoland game.");
        return;
    }
    if (!read_record(s, ch, line, lan_auth::Deadline(READ_MS))) { failed("LanLost", "The host closed the connection."); return; }
    w = words(line, 6);
    if (w.size() != 6 || w[0] != "SETTINGS") {
        failed("LanNotGame", "Something answers there, but not a hosted OpenLocoland game.");
        return;
    }
    const long long seed = std::atoll(w[1].c_str());
    const int speed = std::atoi(w[2].c_str()), money = std::atoi(w[3].c_str());
    const std::vector<Map> maps = read_maps();
    const int mi = mp_maps::find(lan_maps_of(maps), w[5]);   // only an entry of this game's own list (never the path as sent)
    if (seed < 1 || seed > 0x7fffffff || speed < 5 || speed > 20 || !money_ok(money) || w[2] != std::to_string(speed) ||
        w[3] != std::to_string(money)) {
        failed("LanNotGame", "Something answers there, but not a hosted OpenLocoland game.");
        return;
    }
    if (mi < 0) {
        send_record(s, ch, "ERROR map");
        if (!g.closing) g.set(LAN_FAILED, missing_map_words(w[5]));
        return;
    }
    // the files (protocol 6): our summary, the host's back; where they differ - another copy of the map too - our
    // lists, then the host's, and the words
    const MyFiles files = my_files(maps[mi].path);
    if (files.scripts_cut) g.note(scripts_cut_note());
    Summary their_files;
    if (!send_record(s, ch, summary_line(files)) || !read_record(s, ch, line, lan_auth::Deadline(READ_MS))) {
        failed("LanLost", "The host closed the connection.");
        return;
    }
    if (!read_summary(line, their_files)) { failed("LanNotGame", "Something answers there, but not a hosted OpenLocoland game."); return; }
    const std::vector<std::string> ids = differing(files, their_files);
    if (!ids.empty()) {
        std::string their_text;
        const std::vector<mp_files::Group> lists = lists_of(files, ids);
        if (!send_lists(s, ch, mp_files::encode(lists, LIST_ROOM_LAN)) || !read_lists(s, ch, lan_auth::Deadline(READ_MS), their_text))
            their_text.clear();
        const std::string page = refusal(files, lists, their_text, their_files, "the menu, joining:", maps[mi].path);
        if (!g.closing) g.set(LAN_FAILED, page);
        return;
    }
    if (mp_map_hash(maps[mi].path) != w[4]) {   // agreed above, unless the files changed since: as before
        failed("LanMapDiffers", "Your copy of the game's map is not the same as the host's: ", w[5].size() <= 64 ? w[5] : std::string("?"));
        return;
    }
    if (!send_record(s, ch, "READY")) { failed("LanLost", "The host closed the connection."); return; }
    if (!read_record(s, ch, line, lan_auth::Deadline(READ_MS)) || line != "GO") {   // the host's word that this is the match
        if (line == "ERROR taken") failed("LanTaken", "Another player joined this game first.");
        else failed("LanLost", "The host closed the connection.");
        return;
    }
    uint8_t match[32];
    lan_auth::mac(key, lan_auth::MATCH, "", "", match);
    std::lock_guard<std::mutex> l(g.mu);
    g.key = lan_auth::hex(match, 32);
    SecureZeroMemory(match, sizeof match);
    g.seed = static_cast<uint32_t>(seed);
    g.match_map = maps[mi].path;
    g.match_speed = speed;
    g.match_money = money;
    g.map_title = maps[mi].title;
    g.state = LAN_MATCHED;
    g.message.clear();
    patch::log("lan: joined %s:%d - the match on %s, speed %s, money %d", host.c_str(), port, g.match_map.c_str(),
               speed_text(speed).c_str(), money);
}

// ---- through the internet ----

constexpr const char* MATCH_KEY = "openlocoland/match-key";   // the match key: this subkey of the wormhole's key

// Why a meeting's step failed, for the page.
std::string meeting_text(const wormhole::Meeting& m, bool hosting) {
    switch (m.why()) {
    case wormhole::NO_SERVER: return ui_text("LanNetNoServer", "The meeting server does not answer - is there a connection to the internet?");
    case wormhole::SERVER_SAID: return std::string(ui_text("LanNetRefused", "The meeting server refused: ")) + m.said();
    case wormhole::PERMISSION: return ui_text("LanNetPermission", "The meeting server asks for a permission this game cannot give.");
    case wormhole::LOST: return ui_text("LanNetLost", "The connection to the meeting server ended.");
    case wormhole::NOBODY:
        return hosting ? ui_text("LanNetPlayerGone", "The player who came went silent.")
                       : ui_text("LanNetNoGame", "No game waits under this code - is it typed right, and is the host still waiting?");
    case wormhole::WRONG_CODE: return ui_text("LanNetWrongCode", "Wrong code.");
    case wormhole::CROWDED: return ui_text("LanNetCrowded", "Two players have already met under this code.");
    case wormhole::NOT_GAME: return ui_text("LanNotGame", "Something answers there, but not a hosted OpenLocoland game.");
    default: return "";
    }
}

// The secret part of a new code: each sign drawn from the system's random numbers (wormhole_key::sign_of). False: none.
bool code_signs(char* out) {
    for (size_t n = 0; n < wormhole_key::GROUP * wormhole_key::GROUPS;) {
        uint8_t random[16];
        if (!lan_auth::random(random, sizeof random)) return false;
        for (size_t i = 0; i < sizeof random && n < wormhole_key::GROUP * wormhole_key::GROUPS; ++i)
            if (const char c = wormhole_key::sign_of(random[i])) out[n++] = c;
        SecureZeroMemory(random, sizeof random);
    }
    return true;
}

// The meeting of the moment, for LanCancel; false when the game is being closed.
bool hold_meeting(Game& g, const std::shared_ptr<wormhole::Meeting>& m) {
    std::lock_guard<std::mutex> l(g.mu);
    g.meeting = m;
    return !g.closing;
}

void run_host_net(std::shared_ptr<Game> gp) {
    Game& g = *gp;
    int mi;
    {
        std::lock_guard<std::mutex> l(g.mu);
        mi = g.map;
    }
    const std::vector<Map> maps = shown_maps(false);
    if (mi < 0 || mi >= static_cast<int>(maps.size())) { g.set(LAN_FAILED, ui_text("LanNoMap", "No such map.")); return; }
    const Map& map = maps[mi];
    const MyFiles files = my_files(map.path);
    if (files.scripts_cut) g.note(scripts_cut_note());
    wormhole::Server servers;
    {
        std::lock_guard<std::mutex> l(g.mu);
        servers = g.server;
    }
    patch::log("lan: hosting through the internet on \"%s\" (the meeting server %s, the relay %s)", servers.name.c_str(), servers.mailbox.c_str(),
               servers.relay.c_str());
    // A code a meeting: one who comes with a wrong code, another version or another map spends it, and the host
    // gets a new one - from a new connection, the server gives a connection one nameplate. MAX_FAILED of them, then
    // hosting ends and the player hosts again: a host that took new codes for ever would give one who only knows the
    // nameplate as many guesses as it likes, nobody looking (a guess is right once in 31^12, wormhole_key.h).
    static constexpr int MAX_FAILED = 3;   // static: MSVC wants a local constant captured by a lambda otherwise
    int failed_meetings = 0;
    for (;;) {
        auto m = std::make_shared<wormhole::Meeting>();
        struct Leave {
            Game& g; std::shared_ptr<wormhole::Meeting> m; bool happy = false;
            ~Leave() { m->leave(happy); hold_meeting(g, nullptr); }
        } leave{g, m};
        if (!hold_meeting(g, m)) return;
        std::string nameplate, theirs, answer;
        char signs[wormhole_key::GROUP * wormhole_key::GROUPS];
        if (!m->connect(servers.mailbox) || !m->allocate(nameplate) || !m->claim(nameplate) || !code_signs(signs)) {
            if (!g.closing) {
                patch::log("lan: the meeting server: %s", m->said().c_str());
                g.set(LAN_FAILED, m->why() == wormhole::NONE ? ui_text("LanNoRandom", "No random numbers from the system.") : meeting_text(*m, true));
            }
            return;
        }
        std::string code = wormhole_key::code(nameplate, signs);
        WipeAtEnd wipe_code{code};   // with this meeting, whichever way it ends
        SecureZeroMemory(signs, sizeof signs);
        {
            std::lock_guard<std::mutex> l(g.mu);
            if (g.closing) return;
            g.addresses.assign(1, ui_upper(code));
            g.state = LAN_HOSTING;
        }
        patch::log("lan: waiting under a code (nameplate %s)", nameplate.c_str());   // the signs are the secret: not logged
        // this one did not become the match: a new code (true), or after MAX_FAILED of them the end of hosting
        auto again = [&g, &failed_meetings](const char* key, const char* english) {
            patch::log("lan: %s", english);   // what the page says, in the log's language
            if (++failed_meetings >= MAX_FAILED) {
                patch::log("lan: %d meetings in a row failed - hosting ends", failed_meetings);
                if (!g.closing)
                    g.set(LAN_FAILED, ui_text("LanNetTooMany", "Three players in a row came with a wrong code, another version or another map. "
                                                               "Hosting has stopped - host again for a new code."));
                return false;
            }
            std::lock_guard<std::mutex> l(g.mu);
            g.message = ui_text(key, english);
            for (std::string& a : g.addresses) wipe(a);   // the code that was spent
            g.addresses.assign(1, "...");
            return true;
        };
        if (!m->agree(code, mp_game_version(), 0, theirs)) {
            if (g.closing) return;
            patch::log("lan: a meeting failed: %s", m->said().c_str());
            if (m->why() == wormhole::WRONG_CODE || m->why() == wormhole::NOT_GAME || m->why() == wormhole::NOBODY) {
                if (!again("LanNetTheirCode", "A player tried a wrong code. The code is a new one now.")) return;
                continue;
            }
            g.set(LAN_FAILED, meeting_text(*m, true));
            return;
        }
        if (theirs != mp_game_version()) {
            patch::log("lan: the player who came has another version of the game");
            if (!again("LanNetTheirVersion", "A player came with another version of the game. The code is a new one now.")) return;
            continue;
        }
        uint8_t seed_b[4], match[32];
        if (!lan_auth::random(seed_b, 4)) { g.set(LAN_FAILED, ui_text("LanNoRandom", "No random numbers from the system.")); return; }
        uint32_t seed = (static_cast<uint32_t>(seed_b[0]) << 24 | seed_b[1] << 16 | seed_b[2] << 8 | seed_b[3]) & 0x7fffffff;
        if (!seed) seed = 1;
        int speed, money;
        {
            std::lock_guard<std::mutex> l(g.mu);
            speed = g.a_speed, money = g.a_money;
        }
        // as the local network's SETTINGS, with the relay before the map (the map's path is the line's last word); the
        // files' summary beside it (phase 1). The joiner answers READY, or its own summary and (phase 1) its lists of
        // what differs, and gets ours (phase 2).
        if (!m->send("SETTINGS " + std::to_string(seed) + " " + std::to_string(speed) + " " + std::to_string(money) + " " + mp_map_hash(map.path) +
                     " " + servers.relay + " " + map.path) ||
            !m->send(summary_line(files), 1) || !m->receive(answer, READ_MS)) {
            if (g.closing) return;
            patch::log("lan: a meeting failed: %s", m->said().c_str());
            if (m->why() == wormhole::LOST || m->why() == wormhole::SERVER_SAID) { g.set(LAN_FAILED, meeting_text(*m, true)); return; }
            if (!again("LanNetPlayerSilent", "The player who came went silent. The code is a new one now.")) return;
            continue;
        }
        Summary their_files;
        if (answer.compare(0, 6, "FILES ") == 0 && read_summary(answer, their_files)) {
            const std::vector<std::string> ids = differing(files, their_files);
            const std::vector<mp_files::Group> lists = lists_of(files, ids);
            std::string their_text;
            if (!m->receive(their_text, READ_MS, 1) || !m->send(mp_files::encode(lists, LIST_ROOM_NET), 2)) their_text.clear();
            const std::string page = refusal(files, lists, their_text, their_files, "the menu, hosting through the internet:", map.path);
            if (g.closing) return;
            if (++failed_meetings >= MAX_FAILED) {
                patch::log("lan: %d meetings in a row failed - hosting ends", failed_meetings);
                g.set(LAN_FAILED, page);
                return;
            }
            std::lock_guard<std::mutex> l(g.mu);
            g.message = page;
            for (std::string& a : g.addresses) wipe(a);   // the code that was spent
            g.addresses.assign(1, "...");
            continue;
        }
        if (answer != "READY") {
            if (!(answer == "ERROR relay"
                      ? again("LanNetTheirRelay", "The player who came chose another game server. The code is a new one now.")
                      : again("LanNetTheirMap", "The player who came does not have this map, or not the same. The code is a new one now.")))
                return;
            continue;
        }
        m->subkey(MATCH_KEY, match);
        leave.happy = true;
        std::lock_guard<std::mutex> l(g.mu);
        g.key = lan_auth::hex(match, 32);
        SecureZeroMemory(match, sizeof match);
        g.seed = seed;
        g.match_map = map.path;
        g.match_speed = speed;
        g.match_money = money;
        g.relay = servers.relay;
        g.state = LAN_MATCHED;
        g.message.clear();
        patch::log("lan: a player joined through the internet - the match on %s, speed %s, money %d", map.path.c_str(), speed_text(speed).c_str(), money);
        return;
    }
}

void run_join_net(std::shared_ptr<Game> gp) {
    Game& g = *gp;
    std::string code;
    {
        std::lock_guard<std::mutex> l(g.mu);
        code = g.code;
        wipe(g.code);
    }
    WipeAtEnd wipe_code{code};
    auto failed = [&g](const std::string& why) {
        if (!g.closing) g.set(LAN_FAILED, why);
    };
    wormhole::Server servers;
    {
        std::lock_guard<std::mutex> l(g.mu);
        servers = g.server;
    }
    auto m = std::make_shared<wormhole::Meeting>();
    struct Leave {
        Game& g; std::shared_ptr<wormhole::Meeting> m; bool happy = false;
        ~Leave() { m->leave(happy); hold_meeting(g, nullptr); }
    } leave{g, m};
    if (!hold_meeting(g, m)) return;
    std::string theirs, line;
    // the host's first message is already in the mailbox when the code is right: READ_MS for it is "nobody there"
    if (!m->connect(servers.mailbox) || !m->claim(wormhole_key::nameplate_of(code)) || !m->agree(code, mp_game_version(), READ_MS, theirs)) {
        patch::log("lan: the meeting failed: %s", m->said().c_str());
        failed(meeting_text(*m, false));
        return;
    }
    if (theirs != mp_game_version()) { failed(ui_text("LanVersion", "The host has another version of the game.")); return; }
    if (!m->receive(line, READ_MS)) {
        patch::log("lan: the meeting failed: %s", m->said().c_str());
        failed(m->why() == wormhole::NOBODY ? ui_text("LanLost", "The host closed the connection.") : meeting_text(*m, false));
        return;
    }
    const std::vector<std::string> w = words(line, 7);
    const char* const not_game = "Something answers there, but not a hosted OpenLocoland game.";
    if (w.size() != 7 || w[0] != "SETTINGS") { failed(ui_text("LanNotGame", not_game)); return; }
    const long long seed = std::atoll(w[1].c_str());
    const int speed = std::atoi(w[2].c_str()), money = std::atoi(w[3].c_str());
    const std::vector<Map> maps = read_maps();
    const int mi = mp_maps::find(lan_maps_of(maps), w[6]);   // only an entry of this game's own list (never the path as sent)
    if (seed < 1 || seed > 0x7fffffff || speed < 5 || speed > 20 || !money_ok(money) || w[2] != std::to_string(speed) ||
        w[3] != std::to_string(money) || !wormhole::valid_relay(w[5])) {
        failed(ui_text("LanNotGame", not_game));
        return;
    }
    // The relay is the one of the game server this player chose (the game's list, or OpenLocoland.json's), never one
    // the host names: the game connects to it, so a host free to name one could send the joiner to any machine and
    // port - its own, to learn the joiner's address, or one on the joiner's own network. Two servers of one mailbox
    // and two relays (the list may have such) are two servers: both players choose the same.
    if (lstrcmpiA(w[5].c_str(), servers.relay.c_str()) != 0) {
        patch::log("lan: the host's relay is not this game's (%s) - refused", servers.relay.c_str());
        m->send("ERROR relay");
        failed(ui_text("LanNetRelayDiffers", "The host chose another game server. Both players must choose the same one."));
        return;
    }
    if (mi < 0) {
        m->send("ERROR map");
        failed(missing_map_words(w[6]));
        return;
    }
    // the files: the host's summary (phase 1) against ours; where they differ, our summary and lists, its lists back
    const MyFiles files = my_files(maps[mi].path);
    if (files.scripts_cut) g.note(scripts_cut_note());
    std::string their_line;
    Summary their_files;
    if (!m->receive(their_line, READ_MS, 1) || !read_summary(their_line, their_files)) { failed(ui_text("LanNotGame", not_game)); return; }
    const std::vector<std::string> ids = differing(files, their_files);
    if (!ids.empty()) {
        const std::vector<mp_files::Group> lists = lists_of(files, ids);
        std::string their_text;
        if (!m->send(summary_line(files)) || !m->send(mp_files::encode(lists, LIST_ROOM_NET), 1) || !m->receive(their_text, READ_MS, 2))
            their_text.clear();
        failed(refusal(files, lists, their_text, their_files, "the menu, joining through the internet:", maps[mi].path));
        return;
    }
    if (mp_map_hash(maps[mi].path) != w[4]) {   // agreed above, unless the files changed since
        m->send("ERROR map");
        failed(std::string(ui_text("LanMapDiffers", "Your copy of the game's map is not the same as the host's: ")) + (w[6].size() <= 64 ? w[6] : std::string("?")));
        return;
    }
    if (!m->send("READY")) { failed(meeting_text(*m, false)); return; }
    uint8_t match[32];
    m->subkey(MATCH_KEY, match);
    leave.happy = true;
    std::lock_guard<std::mutex> l(g.mu);
    g.key = lan_auth::hex(match, 32);
    SecureZeroMemory(match, sizeof match);
    g.seed = static_cast<uint32_t>(seed);
    g.match_map = maps[mi].path;
    g.match_speed = speed;
    g.match_money = money;
    g.map_title = maps[mi].title;
    g.relay = servers.relay;
    g.state = LAN_MATCHED;
    g.message.clear();
    patch::log("lan: joined through the internet - the match on %s, speed %s, money %d", g.match_map.c_str(), speed_text(speed).c_str(), money);
}

// ---- the menu's side ----

std::mutex g_mu;   // g_game
std::shared_ptr<Game> g_game;
std::string g_field[5] = {"", "", "7790", "", ""};   // the menu's fields: 1 the password, 2 HOST GAME's port, 3 JOIN
                                                 // GAME's address (the menu's thread)
int g_focus = 0;
WNDPROC g_prev_wndproc = nullptr;
std::string g_result;   // --mp-back

// The last match's end in the pack's language: mp.cpp passes it in English (the command line keeps ASCII only,
// lan_back_args), the ends a match has are looked up by their [Editor] keys; any other reason stays English.
std::string result_text() {
    static const char* const ends[][2] = {
        {"You won the match.", "LanMatchWon"},
        {"You lost the match.", "LanMatchLost"},
        {"The match ended in a draw.", "LanMatchDraw"},
        {"You left the match.", "LanMatchLeft"},
        {"The other player left the match.", "LanOtherLeft"},
        {"The connection to the other player was lost.", "LanConnectionLost"},
    };
    for (const auto& e : ends)
        if (g_result == e[0]) return ui_text(e[1], e[0]);
    // the match's own check refused the files (mp.cpp files_differ): its words, kept by the match's game
    if (g_result == "The two games are not the same.") {
        static const std::string page = mp_last_refusal(false);
        return page.empty() ? ui_text("LanNotSame", "The two games are not the same.") : page;
    }
    if (g_result == "The other player has another version of OpenLocoland.")
        return ui_text("LanOtherVersion", "The other player has another version of OpenLocoland.");
    return g_result;
}

std::shared_ptr<Game> current() {
    std::lock_guard<std::mutex> l(g_mu);
    return g_game;
}
bool hosting_net() {   // a game hosted through the internet: its address is its code
    const auto g = current();
    return g && g->internet && g->hosting;
}

void cancel() {
    std::shared_ptr<Game> g;
    {
        std::lock_guard<std::mutex> l(g_mu);
        g.swap(g_game);
    }
    if (!g) return;
    g->closing = true;
    std::lock_guard<std::mutex> l(g->mu);
    if (g->sock != INVALID_SOCKET) shutdown(g->sock, SD_BOTH);   // wakes a connection's thread (it closes the socket)
    for (const Game::Pending& p : g->conns) shutdown(p.s, SD_BOTH);
    if (g->meeting) g->meeting->cancel();   // its thread leaves the server and ends
    if (g->internet)   // the code the page showed: not kept until that thread has ended
        for (std::string& a : g->addresses) wipe(a);
}

bool busy() {
    auto g = current();
    if (!g) return false;
    std::lock_guard<std::mutex> l(g->mu);
    return g->state == LAN_BUSY || g->state == LAN_HOSTING || g->state == LAN_MATCHED;
}

// A failure shown before any thread: a Game that is LAN_FAILED at once.
bool refuse(const std::string& why) {
    cancel();
    auto g = std::make_shared<Game>();
    g->state = LAN_FAILED;
    g->message = why;
    std::lock_guard<std::mutex> l(g_mu);
    g_game = g;
    return false;
}

std::string check_password(const std::string& password) {
    if (password.size() < MIN_PASSWORD || password.size() > MAX_PASSWORD || !printable(password))
        return ui_text("LanBadPassword", "The password: 10 to 32 letters, digits or signs.");
    return "";
}

// internet: through a Mailbox server and a relay (no password, no port: the server's code is both)
// The game server of the list's place n (from 0), for a game through the internet; false: no such place.
bool server_at(int n, wormhole::Server& out) {
    const std::vector<wormhole::Server> list = wormhole::server_list();
    if (n < 0 || n >= static_cast<int>(list.size())) return false;
    out = list[n];
    return true;
}

bool host(const std::string& password, const std::string& port_in, int map, int speed, int money, bool internet = false, int server = 0) {
    if (busy()) return false;
    g_result.clear();   // the last match's end: shown until the next try
    const std::string port = internet || trim(port_in).empty() ? std::to_string(lan_auth::PORT) : trim(port_in);
    std::string why = internet ? "" : check_password(password);
    if (why.empty() && !valid_port(port)) why = ui_text("LanBadPort", "The port: a number 1-65535.");
    const std::vector<Map> maps = shown_maps(false);
    if (why.empty() && (map < 0 || map >= static_cast<int>(maps.size()))) why = ui_text("LanNoMap", "No such map.");
    if (why.empty() && (speed < 5 || speed > 20 || !money_ok(money))) why = "speed 0.5-2.0, money 0-20000 by 50";
    wormhole::Server chosen;
    if (why.empty() && internet && !server_at(server, chosen)) why = ui_text("LanNetNoSuchServer", "No such game server.");
    if (!why.empty()) return refuse(why);
    cancel();
    mp_enable_dep();
    wsa_start();
    auto g = std::make_shared<Game>();
    g->hosting = true;
    g->server = chosen;
    g->password = password, g->port = std::atoi(port.c_str()), g->map = map, g->a_speed = speed, g->a_money = money;
    g->map_title = maps[map].title, g->speed = speed_text(speed), g->money = std::to_string(money);
    g->internet = internet;
    {
        std::lock_guard<std::mutex> l(g_mu);
        g_game = g;
    }
    std::thread(internet ? run_host_net : run_host, g).detach();
    return true;
}

// JOIN GAME through the internet: the host's code, which is the password too.
bool join_net(const std::string& typed, int server = 0) {
    if (busy()) return false;
    g_result.clear();
    std::string code = wormhole_key::code_of(typed);
    WipeAtEnd wipe_code{code};
    if (code.empty()) return refuse(ui_text("LanNetBadCode", "The code: a number and three times four signs, as 7/K3XM/9TQ4/H7WB."));
    wormhole::Server chosen;
    if (!server_at(server, chosen)) return refuse(ui_text("LanNetNoSuchServer", "No such game server."));
    cancel();
    wsa_start();
    auto g = std::make_shared<Game>();
    g->internet = true;
    g->server = chosen;
    g->code = code;
    {
        std::lock_guard<std::mutex> l(g_mu);
        g_game = g;
    }
    patch::log("lan: joining a code (nameplate %s) on \"%s\"", wormhole_key::nameplate_of(code).c_str(), chosen.name.c_str());
    std::thread(run_join_net, g).detach();
    return true;
}

// JOIN GAME's address is remembered between runs where the page keeps its other fields (the menu's script: the players'
// key, MultiRemember in menu.lgc.patch): the last one joined, read into its field as the game starts. Never the password.
constexpr char PLAYERS_KEY[] = "SOFTWARE\\Gromada\\Locoland\\Players";   // the scripts' settings (player_registry.cpp)
constexpr char ADDRESS_VALUE[] = "multi_address";
void remember_address(const std::string& address) {
    HKEY key;
    if (RegCreateKeyExA(HKEY_CURRENT_USER, PLAYERS_KEY, 0, nullptr, 0, KEY_SET_VALUE, nullptr, &key, nullptr) != ERROR_SUCCESS) return;
    RegSetValueExA(key, ADDRESS_VALUE, 0, REG_SZ, reinterpret_cast<const BYTE*>(address.c_str()), static_cast<DWORD>(address.size() + 1));
    RegCloseKey(key);
}
void recall_address() {
    char saved[MAX_ADDRESS + 1] = {};
    DWORD size = sizeof saved;
    if (RegGetValueA(HKEY_CURRENT_USER, PLAYERS_KEY, ADDRESS_VALUE, RRF_RT_REG_SZ, nullptr, saved, &size) != ERROR_SUCCESS) return;
    const std::string address = saved;
    if (!address.empty() && address.size() <= MAX_ADDRESS && printable(address)) g_field[3] = address;
}

bool join(const std::string& address_in, const std::string& password) {
    if (busy()) return false;
    g_result.clear();
    const std::string address = trim(address_in);
    const size_t colon = address.rfind(':');
    const std::string h = address.substr(0, colon);
    const std::string port = colon == std::string::npos ? std::to_string(lan_auth::PORT) : address.substr(colon + 1);
    if (!valid_host(h) || !valid_port(port))
        return refuse(ui_text("LanBadAddress", "The address: an IP or a name, and :port when it is not 7790."));
    remember_address(address);
    const std::string why = check_password(password);
    if (!why.empty()) return refuse(why);
    cancel();
    mp_enable_dep();
    wsa_start();
    auto g = std::make_shared<Game>();
    g->host = h, g->port = std::atoi(port.c_str()), g->password = password;
    {
        std::lock_guard<std::mutex> l(g_mu);
        g_game = g;
    }
    patch::log("lan: joining %s:%s", h.c_str(), port.c_str());
    std::thread(run_join, g).detach();
    return true;
}

// Into the match: the game starts again with the match's switches - once.
bool start_match() {
    static std::atomic<bool> started{false};
    auto g = current();
    if (!g) return false;
    std::string args, key, peer;
    {
        std::lock_guard<std::mutex> l(g->mu);
        if (g->state != LAN_MATCHED || started.exchange(true)) return false;
        args = " --test-map \"" + g->match_map + "\"";
        if (g->internet) args += std::string(g->hosting ? " --mp-army 0 --mp-relay-host " : " --mp-army 1 --mp-relay-join ") + g->relay;
        else if (g->hosting) args += " --mp-army 0 --mp-host " + std::to_string(g->port);
        else args += " --mp-army 1 --mp-join " + g->host + ":" + std::to_string(g->port);
        args += " --mp-seed " + std::to_string(g->seed) + " --mp-speed " + speed_text(g->match_speed) +
                " --mp-money " + std::to_string(g->match_money);
        key = g->key;
        wipe(g->key);
        peer = g->hosting ? g->peer : std::string();
    }
    wipe(g_field[1]);   // the password and the code as they were typed: the match needs neither
    wipe(g_field[4]);
    g_report_offer = false;
    patch::log("lan: into the match");
    // the match key goes in the environment the match's game inherits, which reads it and clears it at once
    // (mp.cpp install_mp), and this game clears it as soon as the new one has started. Not on the command line: a
    // command line is kept in the system's records of started processes and shown by the Task Manager and the like,
    // an environment is not. Programs of the same user can still read a process's environment as they can its
    // command line - for the short time the key is in it
    SetEnvironmentVariableA("LOCOFIX_MP_KEY", key.c_str());
    // the host's: the joiner's address, whose connection the match's game never refuses for strangers filling it
    if (!peer.empty()) SetEnvironmentVariableA("LOCOFIX_MP_PEER", peer.c_str());
    const bool ok = restart_args(args);
    SetEnvironmentVariableA("LOCOFIX_MP_KEY", nullptr);
    SetEnvironmentVariableA("LOCOFIX_MP_PEER", nullptr);
    wipe(key);
    return ok;
}

// ---- the menu's functions ----

constexpr uintptr_t SCRIPT_PUSH_INT = 0x442700;      // void __thiscall Script_PushInt(Script*, int)
constexpr uintptr_t SCRIPT_PUSH_STRING = 0x442550;   // void __thiscall Script_PushString(Script*, char** text): a copy
constexpr size_t WORLD_SCRIPT = 0x14c, WORLD_SCRIPT_COUNT = 0x150, WORLD_SCRIPT_VALUES = 0x158;
struct Value {
    uint8_t flags;   // 1 text, 2 int
    uint8_t pad[3];
    int32_t value;
    char* text;
};
static_assert(sizeof(Value) == 12 && offsetof(Value, value) == 4 && offsetof(Value, text) == 8, "the engine's script value");

struct Script {
    uint8_t* world;
    void push_int(int v) {
        using PushInt_t = void(__fastcall*)(uint8_t*, void*, int);
        reinterpret_cast<PushInt_t>(SCRIPT_PUSH_INT)(world + WORLD_SCRIPT, nullptr, v);
    }
    void push_string(const std::string& t) {   // the engine takes its own copy; none of ours is made here
        using PushString_t = void(__fastcall*)(uint8_t*, void*, char**);
        char* p = const_cast<char*>(t.c_str());
        reinterpret_cast<PushString_t>(SCRIPT_PUSH_STRING)(world + WORLD_SCRIPT, nullptr, &p);
    }
    // the arguments, the last on top
    int pop_int() {
        int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
        auto* values = *reinterpret_cast<Value**>(world + WORLD_SCRIPT_VALUES);
        if (count <= 0) return 0;
        const Value& v = values[--count];
        return (v.flags & 1) ? (v.text ? std::atoi(v.text) : 0) : v.value;
    }
    std::string pop_string() {
        int32_t& count = *reinterpret_cast<int32_t*>(world + WORLD_SCRIPT_COUNT);
        auto* values = *reinterpret_cast<Value**>(world + WORLD_SCRIPT_VALUES);
        if (count <= 0) return "";
        const Value& v = values[--count];
        if (v.flags & 1) return v.text ? std::string(v.text, strnlen(v.text, 256)) : "";
        return std::to_string(v.value);
    }
};

// Line n (0-4) of text cut into the page's lines at spaces, in capitals as the menu's other pages (mp_files::wrap:
// the refusals' words are fitted to the same lines, mp_files::fit).
std::string page_line(const std::string& text, int n) {
    const std::vector<std::string> lines = mp_files::wrap(text, PAGE_WIDTH);
    if (n < 0 || n >= static_cast<int>(lines.size()) || n >= static_cast<int>(mp_files::PAGE_LINES)) return "";
    return ui_upper(lines[n]);
}

// The ping of the relay of the game server the player has chosen (the page after the servers' list): the time a TCP
// connection to the relay takes to open (wormhole::ping_ms) - what every command of a match then waits for, there
// and back. Only the relay asked for is measured, and only when the menu asks: a connection shows the server the
// player's address, so none is made to a server the player has not chosen. Measured in a thread, again when the
// menu asks PING_EVERY_MS after the last time.
constexpr DWORD PING_EVERY_MS = 10000, PING_WAIT_MS = 4000;
struct Ping {
    int ms = 0;      // > 0 measured, -1 no answer, 0 not measured yet
    DWORD at = 0;    // the last measuring's start
};
struct Pings {
    std::mutex mu;
    std::map<std::string, Ping> of;   // by the relay's address
};
std::shared_ptr<Pings> g_pings = std::make_shared<Pings>();
std::string ping_text(const std::string& relay) {
    std::shared_ptr<Pings> p = g_pings;
    std::lock_guard<std::mutex> l(p->mu);
    const DWORD now = GetTickCount();
    const auto it = p->of.find(relay);
    if (it == p->of.end() || now - it->second.at >= PING_EVERY_MS) {
        p->of[relay].at = now;
        wsa_start();
        std::thread([p, relay] {
            const int ms = wormhole::ping_ms(relay, PING_WAIT_MS);
            std::lock_guard<std::mutex> l(p->mu);
            p->of[relay].ms = ms;
        }).detach();
    }
    const int ms = p->of[relay].ms;
    return ms == 0 ? "..." : ms > 0 ? std::to_string(ms) + " MS" : "---";
}
// The list for the page, which asks for a dozen texts a frame: read from the file once in 2 s.
std::vector<wormhole::Server> page_servers() {
    static std::mutex mu;
    static std::vector<wormhole::Server> list;
    static DWORD at = 0;
    std::lock_guard<std::mutex> l(mu);
    const DWORD now = GetTickCount();
    if (list.empty() || now - at >= 2000) {
        list = wormhole::server_list();
        at = now;
    }
    return list;
}
std::string server_text(int what) {
    const std::vector<wormhole::Server> list = page_servers();
    const size_t place = static_cast<size_t>(what - TEXT_SERVER) / 10;
    if (place >= list.size()) return "";
    switch ((what - TEXT_SERVER) % 10) {
    case 0: return ui_upper(list[place].name);
    case 1: return list[place].mailbox;
    case 3: return ping_text(list[place].relay);
    default: return "";
    }
}

std::string text_of(int what) {
    if (what == TEXT_RESULT) return result_text();
    if (what >= TEXT_SERVER && what < TEXT_SERVER_END) return server_text(what);
    if (what == TEXT_WHITE) return "\x1b\x07";
    if (what == TEXT_REPORT) return g_report_offer ? "1" : "";
    if ((what >= TEXT_LINE && what < TEXT_LINE + 3) || what == TEXT_LINE4 || what == TEXT_LINE5) {
        std::string m = text_of(TEXT_MESSAGE);
        if (m.empty()) m = result_text();
        return page_line(m, what == TEXT_LINE4 ? 3 : what == TEXT_LINE5 ? 4 : what - TEXT_LINE);
    }
    if (what >= TEXT_HOST_LINE && what < TEXT_HOST_LINE + 5) {
        std::string m = text_of(TEXT_MESSAGE);
        if (m.empty()) m = result_text();
        if (m.empty()) m = not_offered_note();
        return page_line(m, what - TEXT_HOST_LINE);
    }
    auto g = current();
    if (!g) return "";
    std::lock_guard<std::mutex> l(g->mu);
    switch (what) {
    case TEXT_MESSAGE: return g->message;
    case TEXT_ADDRESS:
    case TEXT_ADDRESS2:
    case TEXT_ADDRESS3: {
        const size_t i = what == TEXT_ADDRESS ? 0 : what - TEXT_ADDRESS2 + 1;
        return i < g->addresses.size() ? g->addresses[i] : "";
    }
    case TEXT_HIDDEN:
        return g->addresses.size() > SHOWN_ADDRESSES ? std::to_string(g->addresses.size() - SHOWN_ADDRESSES) : "";
    case TEXT_HIDDEN_FORM: {
        const size_t n = g->addresses.size() > SHOWN_ADDRESSES ? g->addresses.size() - SHOWN_ADDRESSES : 0;
        if (n == 1) return "1";
        return n % 10 >= 2 && n % 10 <= 4 && (n % 100 < 12 || n % 100 > 14) ? "2" : "5";
    }
    case TEXT_NET: return g->internet ? "1" : "";
    case TEXT_MAP: return g->map_title;
    case TEXT_SPEED: return g->speed;
    case TEXT_MONEY: return g->money;
    default: return "";
    }
}

void field_add(const std::string& t) {
    const size_t max = g_focus == 1 ? MAX_PASSWORD : g_focus == 2 ? 5 : MAX_ADDRESS;
    for (char c : t) {
        if (c < 0x20 || c > 0x7e || g_field[g_focus].size() >= max) continue;
        if (g_focus == 2 && (c < '0' || c > '9')) continue;
        if (g_focus == 4 && !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '/' || c == ' '))
            continue;
        if (g_focus == 3 && !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' || c == '-' || c == ':'))
            continue;
        g_field[g_focus] += c;
    }
}

// The code in a line of what was pasted: a line of its own, or a full phrase ("Destiny by Least Authority :
// 7/K3XM/9TQ4/H7WB") - the part wormhole_key::code_of reads as a code (digits, then three groups of four signs,
// '/', '-' or spaces between them).
std::string code_in_line(const std::string& line) {
    for (size_t i = 0; i < line.size(); ++i) {
        if (line[i] < '0' || line[i] > '9') continue;
        const size_t longest = (std::min)(line.size() - i, wormhole_key::MAX_CODE);
        for (size_t n = longest; n >= 13; --n) {   // the shortest code: 1 digit and 3 * 4 signs
            const std::string code = wormhole_key::code_of(line.substr(i, n));
            if (!code.empty()) return code;
        }
    }
    return "";
}

// The game window's keys for the fields (see LanFocus above).
LRESULT CALLBACK field_wndproc(HWND window, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_KEYDOWN && g_focus >= 1 && g_focus <= 4) {
        const bool ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
        if (ctrl && w == 'V') {
            std::string text;
            if (OpenClipboard(nullptr)) {
                if (HANDLE h = GetClipboardData(CF_TEXT))
                    if (const char* p = static_cast<const char*>(GlobalLock(h))) {
                        text.assign(p, strnlen(p, 1024));
                        GlobalUnlock(h);
                    }
                CloseClipboard();
            }
            const std::string first = trim(text.substr(0, text.find_first_of("\r\n")));
            if (g_focus == 4) {   // the join code's field: a pasted page (the server's name, then the code) gives the code
                for (size_t start = 0; start <= text.size();) {
                    const size_t end = text.find_first_of("\r\n", start);
                    const std::string line = trim(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
                    const std::string code = code_in_line(line);
                    if (!code.empty()) {
                        field_add(code);
                        return 0;
                    }
                    if (end == std::string::npos) break;
                    start = end + 1;
                }
            }
            field_add(first);
            return 0;
        }
        if (w == VK_BACK) {
            if (!g_field[g_focus].empty()) g_field[g_focus].pop_back();
            return 0;
        }
        if (!ctrl) {
            BYTE keys[256];
            WORD ch[2] = {};
            if (GetKeyboardState(keys) && ToAscii(static_cast<UINT>(w), (l >> 16) & 0xff, keys, ch, 0) == 1 &&
                ch[0] >= 0x20 && ch[0] <= 0x7e) {
                field_add(std::string(1, static_cast<char>(ch[0])));
                return 0;
            }
        }
    }
    return CallWindowProcA(g_prev_wndproc, window, m, w, l);
}

void focus(uint8_t* world, int field) {
    if (field < 0 && field >= -4) {   // a field forgotten: the page it was typed on is left
        if (!g_field[-field].empty()) secret_with_script();
        wipe(g_field[-field]);
        return;
    }
    g_focus = field >= 1 && field <= 4 ? field : 0;
    constexpr size_t WORLD_HWND = 0x214;
    HWND window = world ? *reinterpret_cast<HWND*>(world + WORLD_HWND) : nullptr;
    if (!g_prev_wndproc && window)
        g_prev_wndproc = reinterpret_cast<WNDPROC>(SetWindowLongPtrA(window, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(&field_wndproc)));
}

// ---- LOCOFIX_LAN_TEST ----

void test_thread(std::string spec) {
    std::vector<std::string> f;
    for (size_t at = 0;;) {
        const size_t c = spec.find(':', at);
        f.push_back(spec.substr(at, c == std::string::npos ? std::string::npos : c - at));
        if (c == std::string::npos) break;
        at = c + 1;
    }
    Sleep(4000);   // the menu up: restart needs the window
    // (603) and the mods' merged files written: the match's file lists (my_files) are made as it hosts or joins, and
    // before the game has opened the merged objects.res its mods group is empty (mp_mods_group) - the other side's
    // merged files all "only there", the match refused by chance. A player cannot get there before (the menu is a level,
    // and the game opens objects.res before its first level); this thread can. Ready when the game has opened
    // objects.res, its own or the merged one (mods.cpp writes the merged files as it opens it) - at most 120 s.
    const DWORD from = GetTickCount();
    if (!mods_objects_opened()) {
        patch::log("lan test: waits for the mods");
        while (!mods_objects_opened() && GetTickCount() - from < 120000) Sleep(100);
    }
    if (mods_objects_opened())
        patch::log("lan test: the mods' files ready (waited %lu ms; %s)", static_cast<unsigned long>(GetTickCount() - from),
                   mods_opened_merged() ? "the merged objects.res opened" : "the game's own objects.res opened, no mods");
    else
        patch::log("lan test: the mods' files not ready after 120 s - goes on");
    patch::log("lan test: %s", f[0].c_str());
    bool ok = false;
    char pick[8] = {};   // LOCOFIX_WORMHOLE_SERVER=<n> (tests): the list's n-th game server, the first without it
    const int server = GetEnvironmentVariableA("LOCOFIX_WORMHOLE_SERVER", pick, sizeof pick) && pick[0] ? std::atoi(pick) - 1 : 0;
    if (f[0] == "nethost" && f.size() >= 3)   // nethost:<map>:<speed>[:<money>] - the code goes to LocoFix.log (tests only)
        ok = host("", "", std::atoi(f[1].c_str()) - 1, std::atoi(f[2].c_str()), f.size() >= 4 ? std::atoi(f[3].c_str()) : 1000, true, server);
    if (f[0] == "host" && f.size() >= 5)
        ok = host(f[2], f[1], std::atoi(f[3].c_str()) - 1, std::atoi(f[4].c_str()), f.size() >= 6 ? std::atoi(f[5].c_str()) : 1000);
    if (f[0] == "netjoin" && f.size() >= 2) ok = join_net(f[1], server);
    if (f[0] == "join" && f.size() >= 3) {
        std::string address = f[1];
        for (char& c : address) if (c == ';') c = ':';
        ok = join(address, f[2]);
    }
    if (!ok) { patch::log("lan test: refused (%s)", text_of(TEXT_MESSAGE).c_str()); return; }
    for (DWORD t = GetTickCount(); GetTickCount() - t < 180000; Sleep(100)) {
        auto g = current();
        if (!g) return;
        int st;
        std::string msg;
        {
            std::lock_guard<std::mutex> l(g->mu);
            st = g->state;
            msg = g->message;
        }
        if (st == LAN_HOSTING && g->internet) {   // the test's joiner reads the code here; never logged otherwise
            static std::string told;
            std::lock_guard<std::mutex> l(g->mu);
            if (!g->addresses.empty() && g->addresses[0] != told && g->addresses[0] != "...") {
                told = g->addresses[0];
                patch::log("lan test: code %s", told.c_str());
            }
        }
        if (st == LAN_MATCHED) { start_match(); return; }   // the menu's MultiTick may have done it already
        if (st == LAN_FAILED) { patch::log("lan test: %s", msg.c_str()); return; }
    }
    patch::log("lan test: no match in 180 s");
}

}  // namespace

// restart.cpp's Script_CallExtern hook: the numbers above.
enum {
    EX_STATE = 189, EX_TEXT = 190, EX_HOST = 191, EX_JOIN = 186, EX_CANCEL = 187, EX_MAPS = 93, EX_MAP = 219, EX_START = 94,
    EX_FOCUS = 91, EX_FIELD = 92, EX_HOST_NET = 151, EX_JOIN_NET = 149, EX_COPY = 78, EX_REPORT = 192,
};
bool lan_extern(uint8_t* world, int function) {
    switch (function) {
    case EX_STATE: case EX_TEXT: case EX_HOST: case EX_JOIN: case EX_CANCEL: case EX_MAPS: case EX_MAP: case EX_START:
    case EX_FOCUS: case EX_FIELD: case EX_HOST_NET: case EX_JOIN_NET: case EX_COPY: case EX_REPORT:
        break;
    default:
        return false;   // not one of ours (the numbers are not one range: 204-217 are other LocoFix functions')
    }
    Script sc{world};
    switch (function) {
    case EX_STATE: {
        auto g = current();
        int st = LAN_OFF;
        if (g) {
            std::lock_guard<std::mutex> l(g->mu);
            st = g->state;
        }
        sc.push_int(st);
        break;
    }
    case EX_TEXT: {
        const int what = sc.pop_int();
        std::string t = text_of(what);
        if (what == TEXT_ADDRESS && !t.empty() && hosting_net()) secret_with_script();   // the host's code
        sc.push_string(t);
        if (what == TEXT_ADDRESS) wipe(t);
        break;
    }
    case EX_HOST: {
        const int money = sc.pop_int(), speed = sc.pop_int(), map = sc.pop_int();
        const std::string port = sc.pop_string();
        std::string password = sc.pop_string();
        sc.push_int(host(password, port, map - 1, speed, money) ? 1 : 0);
        wipe(password);
        break;
    }
    case EX_HOST_NET: {
        const int server = sc.pop_int(), money = sc.pop_int(), speed = sc.pop_int(), map = sc.pop_int();
        sc.push_int(host("", "", map - 1, speed, money, true, server - 1) ? 1 : 0);
        break;
    }
    case EX_JOIN_NET: {
        const int server = sc.pop_int();
        std::string code = sc.pop_string();
        sc.push_int(join_net(code, server - 1) ? 1 : 0);
        wipe(code);
        break;
    }
    case EX_JOIN: {
        std::string password = sc.pop_string();
        const std::string address = sc.pop_string();
        sc.push_int(join(address, password) ? 1 : 0);
        wipe(password);
        break;
    }
    case EX_CANCEL: cancel(); break;
    case EX_COPY: {   // the waiting page's code row clicked: the server's name and the code on the clipboard
        std::string code, server_name;
        if (hosting_net()) {
            const auto g = current();
            std::lock_guard<std::mutex> l(g->mu);
            if (g->state == LAN_HOSTING && !g->addresses.empty()) {
                code = g->addresses[0];
                server_name = g->server.name;
            }
        }
        // The name first, as the page shows it above the code: the other player sees where the code goes.
        const std::string text = server_name.empty() ? code : server_name + "\r\n" + code;
        bool copied = false;
        HWND window = *reinterpret_cast<HWND*>(world + 0x214);
        if (!code.empty() && OpenClipboard(window)) {
                EmptyClipboard();
                if (HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1)) {
                    char* p = static_cast<char*>(GlobalLock(mem));
                    std::memcpy(p, text.c_str(), text.size() + 1);
                    GlobalUnlock(mem);
                    if (SetClipboardData(CF_TEXT, mem))
                        copied = true;
                    else
                        GlobalFree(mem);
                }
                CloseClipboard();
        }
        if (copied) {
            patch::log("lan: the join code copied to the clipboard");
            MessageBoxW(window, ui_wtext("LanJoinCopied", "The join code is copied - paste it to the other player.").c_str(), L"OpenLocoland",
                        MB_OK | MB_ICONINFORMATION);
        }
        break;
    }
    case EX_MAPS: sc.push_int(static_cast<int>(shown_maps(true).size())); break;
    case EX_MAP: {
        const int n = sc.pop_int();
        const std::vector<Map> maps = shown_maps(false);
        sc.push_string(n >= 1 && n <= static_cast<int>(maps.size()) ? maps[n - 1].title : "");
        break;
    }
    case EX_START: start_match(); break;
    case EX_REPORT:   // the page's MAKE A PROBLEM REPORT, after a refusal of files: the zip, the question (report.cpp)
        patch::log("lan: the page's problem report");
        mp_problem_report();
        break;
    case EX_FOCUS: focus(world, sc.pop_int()); break;
    case EX_FIELD: {
        const int n = sc.pop_int();
        static const std::string none;
        const bool secret = n == 1 || n == 4;   // the password, the code
        if (secret && !g_field[n].empty()) secret_with_script();
        sc.push_string(n >= 1 && n <= 4 ? g_field[n] : none);
        break;
    }
    }
    return true;
}

// mp.cpp: the switches that bring the game back to the MULTIPLAYER page after a match, with how it ended.
// The editor, after a save (editor.cpp) and when MATCH MAP is switched on (editor_mission.cpp): where the map stands
// with HOST GAME - in its list, or not offered for its name - in the pack's words; "" when it is no switched map of
// its own (switched off, the game's folders, the scratch is never offered).
bool editor_unsaved_map(const std::string& map);   // editor.cpp
namespace {
std::string folder_of_map(const std::string& map) {   // "maps\<folder>\<folder>.map" (any case of "maps\") -> <folder>
    if (map.size() < 6 || lstrcmpiA(map.substr(0, 5).c_str(), "maps\\") != 0) return "";
    const size_t slash = map.find('\\', 5);
    return slash == std::string::npos ? "" : map.substr(5, slash - 5);
}
std::string cannot_offer(const std::string& map) {
    return ui_printf(ui_format("MatchMapNotOffered", "MATCH MAP: HOST GAME cannot offer %s - its name has a space or a letter "
                                                     "with a mark, or is too long. Rename the map (File > Rename or delete the "
                                                     "map) to English letters and digits without spaces."),
                     map.c_str());
}
}  // namespace

std::string match_map_save_note(const std::string& map) {
    const std::string folder = folder_of_map(map);
    if (folder.empty() || game_map_folder(folder)) return "";
    std::string head;
    if (FILE* s = std::fopen((patch::game_folder() + "maps\\" + folder + "\\" + folder + ".lgc").c_str(), "rb")) {
        head.resize(mp_maps::MARK_BYTES);
        head.resize(std::fread(&head[0], 1, head.size(), s));
        std::fclose(s);
    }
    if (!mp_maps::marked(head)) return "";
    if (*mp_maps::path_problem("maps\\" + folder + "\\" + folder + ".map")) return cannot_offer(folder);
    return ui_text("MatchMapListed", "in HOST GAME's list (MULTIPLAYER) - the other player needs the map too");
}

std::string match_map_switch_note(const std::string& map) {
    const std::string folder = folder_of_map(map);
    if (editor_unsaved_map(map) || folder.empty())
        return ui_text("MatchMapSaveFirst", "MATCH MAP: save the map under a name of English letters and digits without "
                                            "spaces - then it is in HOST GAME's list");
    if (game_map_folder(folder)) return "";
    if (*mp_maps::path_problem("maps\\" + folder + "\\" + folder + ".map")) return cannot_offer(folder);
    return ui_text("MatchMapOnSave", "MATCH MAP: once saved, the map is in HOST GAME's list (MULTIPLAYER)");
}
std::string lan_back_args(const std::string& result) {
    std::string clean;
    for (char c : result) if (c >= 0x20 && c <= 0x7e && c != '"' && clean.size() < 200) clean += c;
    return " --test-map maps\\menu.map --mp-back \"" + clean + "\"";
}

void install_lan() {
    // the fields never move in memory as they grow (none is longer than MAX_ADDRESS): a field emptied is wiped
    // where it is, with no earlier copy of the password or the code left behind by a reallocation
    for (std::string& f : g_field) f.reserve(MAX_ADDRESS + 1);
    recall_address();
    // (without the pictures' end nothing would switch the clearing off again: then it is not installed)
    if (game_run_hook(RUN_LAN_SECRETS, reinterpret_cast<void*>(&run_picture), &g_run_next, "the menu's secrets")) {
        g_heap_free = *reinterpret_cast<decltype(g_heap_free)*>(IAT_HEAP_FREE);
        void* heap_free = reinterpret_cast<void*>(&HeapFree_wipe);
        patch::write(IAT_HEAP_FREE, &heap_free, sizeof heap_free);
    } else patch::log("lan: what the menu's script releases of a password is not cleared: GameWorld's vtable is not the expected one");
    patch::take_switch("--mp-back", nullptr, &g_result);
    if (!g_result.empty()) patch::log("lan: back from a match: %s", g_result.c_str());
    if (g_result == "The two games are not the same.") g_report_offer = true;   // the match's check refused the files
    char spec[256] = {};
    if (GetEnvironmentVariableA("LOCOFIX_LAN_TEST", spec, sizeof spec) && spec[0]) {
        SetEnvironmentVariableA("LOCOFIX_LAN_TEST", nullptr);   // not for the match's game this one starts
        std::thread(test_thread, std::string(spec)).detach();
    }
}
