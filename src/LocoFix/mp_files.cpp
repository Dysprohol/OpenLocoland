// The files a network match compares, as this game has them (docs/dev/lockstep-design.md "Which files differ"): the
// groups of mp_files.h made from the game folder, each file's state against the build's own list, the refusals'
// record and the problem report's page about them.
//
// - The scripts a level compiles (script_closure): the map's script and every file it includes, followed through
//   their own includes - the game folder's file and the language pack's copy of it (lang\<code>\, whose includes are
//   the same) -, with the file LocoFix may open in a name's place (<name>_on.lgc: pvp in a match, a whole's kind).
//   Until protocol 10 the handshake hashed every maps\script\*.lgc: a file no level includes - a player's leftover, a
//   mod's script copied there - refused the match although nothing read it. The set is made from the files
//   themselves, so the menu (lan.cpp) makes the same one before the match as the match's Hello (mp.cpp).
// - The map's own files: <map>.map, its script and its ground's picture (<map>.vid) - what the match's Hello
//   compares as the map, the map's script and (the picture) the pictures.
// - objects.res, as the game folder has it.
// - The mods merged in use (mods\.merged\'s files the game reads: objects.res, numbers.tsv, the icon atlases - not
//   the developer list's text pages shiftb_mods*.txt and, since 576, its placing boxes shiftb_place*.txt, which
//   LocoFix writes in the player's language when one is first opened: two games of the same mods differed by them), and the mods in use one by one (only named).
// - The language pack's copies of the scripts (lang\<code>\maps\script\): compared only through the script's logic;
//   listed when the logic differs, to say whose pack is changed.
//
// logs\installed.tsv, written by build.py (and so Setup) for every file of these kinds it put in, gives each file's
// state: as installed, changed since, not one of the install's (mp_files.h AS_INSTALLED, CHANGED, NOT_OURS); without
// that list (a game built before it) every state is UNKNOWN.
#include "patch.h"
#include "editor_text.h"
#include "mp_files.h"
#include "mods.h"
#include "mp_maps.h"
#include "sha256.h"
#include "version_text.h"

#include <cstdio>
#include <cstring>
#include <share.h>
#include <deque>
#include <mutex>
#include <set>

std::string language_code();   // language.cpp
bool mods_opened_merged();     // mods.cpp

namespace {

constexpr size_t MAX_READ = 64u << 20;        // a file read for its hash: more is hashed as its first 64 MB
constexpr size_t MAX_SCRIPTS = 400;           // the scripts of a level at most
constexpr size_t MAX_MOD_FILES = 4000;        // a mod's files hashed for the list
constexpr size_t REFUSALS_KEPT = 48u << 10;   // logs\mp-refusals.txt: its last 48 KB
constexpr char INSTALLED[] = "installed.tsv", REFUSALS[] = "mp-refusals.txt", LAST_REFUSAL[] = "mp-last-refusal.txt";

FILE* open_file(const std::string& path, const char* mode) { return _fsopen(path.c_str(), mode, _SH_DENYNO); }

std::string read_file(const std::string& path, size_t limit = MAX_READ, bool* found = nullptr) {
    std::string data;
    FILE* f = open_file(path.c_str(), "rb");
    if (found) *found = f != nullptr;
    if (!f) return data;
    char buf[65536];
    for (size_t n; data.size() < limit && (n = std::fread(buf, 1, sizeof buf, f)) > 0;) data.append(buf, (std::min)(n, limit - data.size()));
    std::fclose(f);
    return data;
}

uint32_t fnv(const std::string& data, uint32_t h = 2166136261u) {
    for (unsigned char c : data) { h ^= c; h *= 16777619u; }
    return h;
}

// mp.cpp's file_hash: FNV-1a 32 of the bytes, 0 for no file (and 1 for a file whose hash would be 0).
mp_files::Entry entry_of(const std::string& rel) {
    mp_files::Entry e;
    e.name = mp_files::lower(rel);
    bool found = false;
    const std::string data = read_file(patch::game_folder() + rel, MAX_READ, &found);
    if (found) {
        const uint32_t h = fnv(data);
        e.hash = h ? h : 1;
        e.size = static_cast<uint32_t>(data.size());
    }
    return e;
}

bool exists(const std::string& rel) {
    const DWORD a = GetFileAttributesA((patch::game_folder() + rel).c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// ---- the build's own list ----

struct Installed {
    bool read = false, have = false;
    std::map<std::string, std::pair<uint32_t, std::string>> files;   // lower path -> size, the first 16 hex of its SHA-256
};
std::mutex g_installed_mu;
Installed g_installed;

const Installed& installed() {
    std::lock_guard<std::mutex> l(g_installed_mu);
    if (g_installed.read) return g_installed;
    g_installed.read = true;
    bool found = false;
    const std::string text = read_file(patch::log_folder() + INSTALLED, 4u << 20, &found);
    g_installed.have = found;
    for (const std::string& line : mp_files::split(text, '\n')) {
        if (line.empty() || line[0] == '#') continue;
        const std::vector<std::string> f = mp_files::split(line.back() == '\r' ? line.substr(0, line.size() - 1) : line, '\t');
        if (f.size() != 3 || f[2].size() != 16) continue;
        g_installed.files[mp_files::lower(f[0])] = {static_cast<uint32_t>(std::strtoul(f[1].c_str(), nullptr, 10)), f[2]};
    }
    return g_installed;
}

std::string sha16(const std::string& data) {
    uint8_t d[32];
    sha256::digest(data.data(), data.size(), d);
    return sha256::hex(d, 8);
}

}  // namespace

// The state of a file of the game folder (`rel`, lower case) against the build's list.
char mp_file_state(const std::string& rel) {
    const Installed& list = installed();
    if (!list.have) return mp_files::UNKNOWN;
    const auto it = list.files.find(mp_files::lower(rel));
    if (it == list.files.end()) return mp_files::NOT_OURS;
    bool found = false;
    const std::string data = read_file(patch::game_folder() + rel, MAX_READ, &found);
    if (!found) return mp_files::CHANGED;
    return data.size() == it->second.first && sha16(data) == it->second.second ? mp_files::AS_INSTALLED : mp_files::CHANGED;
}

// The group's summed hash, as mp.cpp's files_hash sums a folder: each name and its file's hash, by name.
uint32_t mp_group_hash(const mp_files::Group& g) {
    std::vector<const mp_files::Entry*> sorted;
    for (const mp_files::Entry& e : g.files) sorted.push_back(&e);
    std::sort(sorted.begin(), sorted.end(), [](const mp_files::Entry* a, const mp_files::Entry* b) { return a->name < b->name; });
    uint32_t h = 2166136261u;
    for (const mp_files::Entry* e : sorted) {
        h = fnv(e->name, h);
        h = fnv(std::string(reinterpret_cast<const char*>(&e->hash), 4), h);
    }
    return h;
}

// The states of a group's files, for the list the other game gets (only then: a state reads the file again).
void mp_group_states(mp_files::Group& g) {
    for (mp_files::Entry& e : g.files) e.state = mp_file_state(e.name);
}

// The scripts the level of `map` (maps\<name>\<name>.map) compiles, but the map's own script (the "map" group's).
// MAX_SCRIPTS at most: past them the rest are not compared - `cut` (when given) says so, and LocoFix.log once a map
// (599: before, nothing said it).
mp_files::Group mp_script_group(const std::string& map, bool* cut = nullptr) {
    mp_files::Group g;
    g.id = "scripts";
    if (map.size() < 5) return g;
    std::string start = map.substr(0, map.size() - 4) + ".lgc";
    if (!mp_files::game_path(start)) return g;
    const std::string pack = "lang\\" + mp_files::lower(language_code()) + "\\";
    std::set<std::string> seen = {start};
    std::deque<std::string> queue = {start};
    while (!queue.empty() && seen.size() <= MAX_SCRIPTS) {
        const std::string rel = queue.front();
        queue.pop_front();
        std::vector<std::string> next;
        for (const std::string& from : {rel, pack + rel}) {
            const std::string text = read_file(patch::game_folder() + from, 4u << 20);
            for (std::string inc : mp_files::includes(text)) {
                const bool inside = mp_files::game_path(inc);
                if (!inside) {   // outside the game folder: its name alone is compared
                    inc = mp_files::lower(inc);
                    if (seen.insert(inc).second) {
                        mp_files::Entry e;
                        e.name = inc;
                        g.files.push_back(e);
                    }
                    continue;
                }
                next.push_back(inc);
                for (const std::string& v : mp_files::variants(inc))
                    if (exists(v)) next.push_back(v);
            }
        }
        for (const std::string& n : next)
            if (seen.insert(n).second) {
                queue.push_back(n);
                g.files.push_back(entry_of(n));
            }
    }
    g.total = g.files.size();
    if (cut) *cut = !queue.empty();
    if (!queue.empty()) {
        static std::mutex said_mu;
        static std::set<std::string> said;
        std::lock_guard<std::mutex> l(said_mu);
        if (said.insert(mp_files::lower(map)).second)
            patch::log("match files: the level of %s includes more than %u scripts - those past them are not compared with the other "
                       "game's, so a difference there is not seen", map.c_str(), static_cast<unsigned>(MAX_SCRIPTS));
    }
    return g;
}

// The map's own files: the map, its script, its ground's picture - those that are there.
mp_files::Group mp_map_group(const std::string& map) {
    mp_files::Group g;
    g.id = "map";
    std::string base = map.size() > 4 ? map.substr(0, map.size() - 4) : map;
    if (!mp_files::game_path(base)) return g;
    for (const char* ext : {".map", ".lgc", ".vid"})
        if (exists(base + ext)) g.files.push_back(entry_of(base + ext));
    g.total = g.files.size();
    return g;
}

mp_files::Group mp_objects_group() {
    mp_files::Group g;
    g.id = "objects";
    g.files.push_back(entry_of("objects.res"));
    g.total = 1;
    return g;
}

// The merged mods' files the game reads (mods\.merged\, its top folder; the build mode's pages - shiftb_mods*.txt, and
// since 576 the placing boxes shiftb_place*.txt - left out: written as a single game's Shift+B opens them, so one
// player has them and the other not; a file being written, *.new, left out too - mp_files::merged_compared), when
// the game opened the merged objects.res; empty when it plays without mods.
mp_files::Group mp_mods_group() {
    mp_files::Group g;
    g.id = "mods";
    if (!mods_opened_merged()) return g;
    WIN32_FIND_DATAA fd;
    HANDLE find = FindFirstFileA((patch::game_folder() + "mods\\.merged\\*").c_str(), &fd);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            if (!mp_files::merged_compared(fd.cFileName)) continue;
            if (g.files.size() < mp_files::MAX_ENTRIES) g.files.push_back(entry_of(std::string("mods\\.merged\\") + fd.cFileName));
        } while (FindNextFileA(find, &fd));
        FindClose(find);
    }
    if (g.files.empty()) g.files.push_back(entry_of("mods\\.merged\\objects.res"));
    g.total = g.files.size();
    return g;
}

namespace {
void tree_files(const std::string& rel, std::vector<std::string>& out) {
    WIN32_FIND_DATAA fd;
    HANDLE find = FindFirstFileA((patch::game_folder() + rel + "\\*").c_str(), &fd);
    if (find == INVALID_HANDLE_VALUE) return;
    do {
        if (fd.cFileName[0] == '.' || out.size() >= MAX_MOD_FILES) continue;
        const std::string sub = rel + "\\" + fd.cFileName;
        if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) tree_files(sub, out);
        else out.push_back(sub);
    } while (FindNextFileA(find, &fd));
    FindClose(find);
}
}  // namespace

// The mods' scripts joined for the level (mods\.merged\scripts\, mods_scripts.cpp) added to a "mods" group: the match's
// lists, when its Hellos' mods differ.
void mp_mods_scripts_add(mp_files::Group& g) {
    std::vector<std::string> files;
    tree_files("mods\\.merged\\scripts", files);
    for (const std::string& f : files)
        if (g.files.size() < mp_files::MAX_ENTRIES) g.files.push_back(entry_of(f));
    g.total = g.files.size();
}

// The mods in use, one by one: a mod's folder (mods\<id>, maps\<map>\mods\<id>) with the hash of all its files - two
// copies of one version agree, another version or a changed copy does not. Only for the words: the match compares
// the merged files.
mp_files::Group mp_modlist_group() {
    mp_files::Group g;
    g.id = "modlist";
    for (const ModFolder& m : mods_in_use()) {
        std::vector<std::string> files;
        tree_files(m.rel, files);
        std::sort(files.begin(), files.end(), [](const std::string& a, const std::string& b) { return mp_files::lower(a) < mp_files::lower(b); });
        uint32_t h = 2166136261u, size = 0;
        for (const std::string& f : files) {
            const std::string data = read_file(patch::game_folder() + f);
            h = fnv(mp_files::lower(f.substr(m.rel.size())), h);
            const uint32_t fh = fnv(data);
            h = fnv(std::string(reinterpret_cast<const char*>(&fh), 4), h);
            size += static_cast<uint32_t>(data.size());
        }
        mp_files::Entry e;
        e.name = mp_files::lower(m.rel);
        e.hash = h ? h : 1;
        e.size = size;
        e.state = mp_files::NOT_OURS;   // a mod is the player's, never Setup's
        if (g.files.size() < mp_files::MAX_ENTRIES) g.files.push_back(e);
    }
    g.total = g.files.size();
    return g;
}

// The language pack's copies of the scripts (lang\<code>\maps\script\*.lgc).
mp_files::Group mp_langscripts_group() {
    mp_files::Group g;
    g.id = "langscripts";
    const std::string folder = "lang\\" + mp_files::lower(language_code()) + "\\maps\\script\\";
    WIN32_FIND_DATAA fd;
    HANDLE find = FindFirstFileA((patch::game_folder() + folder + "*.lgc").c_str(), &fd);
    if (find != INVALID_HANDLE_VALUE) {
        do
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && g.files.size() < mp_files::MAX_ENTRIES) g.files.push_back(entry_of(folder + fd.cFileName));
        while (FindNextFileA(find, &fd));
        FindClose(find);
    }
    g.total = g.files.size();
    return g;
}

// This copy's edition as the build recognised it (logs\edition.txt's last line, "en-steam"), "?" when not recorded.
std::string mp_edition_code() {
    const std::string text = read_file(patch::log_folder() + "edition.txt", 4096);
    std::string code;
    for (const std::string& line : mp_files::split(text, '\n')) {
        std::string l = line;
        while (!l.empty() && (l.back() == '\r' || l.back() == ' ')) l.pop_back();
        if (!l.empty() && l.find(' ') == std::string::npos) code = l;
    }
    bool ok = !code.empty() && code.size() <= 16;
    for (char c : code) ok = ok && ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-');
    return ok ? code : "?";
}

// ---- the refusals ----

// A refusal, kept for the problem report: logs\mp-refusals.txt (its last REFUSALS_KEPT bytes - the refusals before
// too, not only the last run's) and, for the MULTIPLAYER page the game comes back to, logs\mp-last-refusal.txt with
// the page's words (in the pack's code page: the command line that brings the game back takes ASCII only). `detail`:
// what the log says - the groups, every file that differs with both sides' sizes, hashes and states, the editions and
// languages. No address, no password, no code, no key is ever in it.
void mp_record_refusal(const std::string& where, const std::string& detail, const std::string& page) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    char head[160];
    std::snprintf(head, sizeof head, "==== %04u-%02u-%02u %02u:%02u:%02u %s (OpenLocoland %s)\r\n", t.wYear, t.wMonth, t.wDay, t.wHour,
                  t.wMinute, t.wSecond, where.c_str(), LOCOFIX_VERSION);
    const std::string path = patch::log_folder() + REFUSALS;
    std::string text = read_file(path, 4u << 20) + head + detail;
    if (!text.empty() && text.back() != '\n') text += "\r\n";
    if (text.size() > REFUSALS_KEPT) {
        size_t cut = text.find("==== ", text.size() - REFUSALS_KEPT);
        text = text.substr(cut == std::string::npos ? text.size() - REFUSALS_KEPT : cut);
    }
    if (FILE* f = open_file(path.c_str(), "wb")) {
        std::fwrite(text.data(), 1, text.size(), f);
        std::fclose(f);
    }
    if (FILE* f = open_file((patch::log_folder() + LAST_REFUSAL).c_str(), "wb")) {
        std::fwrite(page.data(), 1, page.size(), f);
        std::fclose(f);
    }
}

// The page's words of the last refusal (mp_record_refusal), "" when there is none; `forget`: the file goes.
std::string mp_last_refusal(bool forget) {
    const std::string path = patch::log_folder() + LAST_REFUSAL;
    std::string page = read_file(path, 4096);
    if (forget) DeleteFileA(path.c_str());
    for (char& c : page)
        if (static_cast<unsigned char>(c) < 0x20) c = ' ';
    return page;
}

// The detail of one group's difference for the log: each file, both sides.
std::string mp_detail(const std::string& group, const std::vector<mp_files::Item>& items, mp_files::Whose w) {
    static const char* const whose[] = {"not known", "this copy", "the other copy", "both copies", "neither (both as installed)"};
    std::string out = "  " + group + ": " + std::to_string(items.size()) + " file(s) differ, changed: " + whose[w] + "\r\n";
    size_t n = 0;
    for (const mp_files::Item& i : items) {
        if (++n > 60) {
            out += "    ... and " + std::to_string(items.size() - 60) + " more\r\n";
            break;
        }
        char t[400];
        const char* kind = i.kind == mp_files::ONLY_MINE ? "only here " : i.kind == mp_files::ONLY_THEIRS ? "only there" : "different ";
        std::snprintf(t, sizeof t, "    %s %s  here %lu %08lx %c  there %lu %08lx %c\r\n", kind, i.name.c_str(),
                      static_cast<unsigned long>(i.mine.size), static_cast<unsigned long>(i.mine.hash), i.mine.name.empty() ? '-' : i.mine.state,
                      static_cast<unsigned long>(i.theirs.size), static_cast<unsigned long>(i.theirs.hash), i.theirs.name.empty() ? '-' : i.theirs.state);
        out += t;
    }
    return out;
}

// The words of a refusal: the page's (the first group that has something to say, in the order map, objects,
// scripts, mods, pictures, the language pack's scripts - what is likeliest the cause first) and the log's detail of
// every group. `mine`: this game's lists (with their states), `theirs`: the other game's, parsed (empty when they did
// not come). `width` x `lines`: the page's room (lan.cpp).
void mp_refusal_words(const std::vector<mp_files::Group>& mine, const std::vector<mp_files::Group>& theirs, size_t width, size_t lines,
                      std::string& page, std::string& detail) {
    const mp_files::Text text = [](const char* key, const char* english) { return std::string(ui_text(key, english)); };
    auto find = [](const std::vector<mp_files::Group>& list, const char* id) -> const mp_files::Group* {
        for (const mp_files::Group& g : list)
            if (g.id == id) return &g;
        return nullptr;
    };
    static const mp_files::Group none;
    std::vector<std::string> sentences;
    std::string first_group;
    for (const char* id : {"map", "objects", "scripts", "mods", "pictures", "langscripts"}) {
        const mp_files::Group* m = find(mine, id);
        if (!m) continue;
        if (first_group.empty()) first_group = id;
        const mp_files::Group* t = find(theirs, id);
        std::vector<mp_files::Item> items = mp_files::compare(*m, t ? *t : none);
        const bool pack = std::string(id) == "langscripts";
        const mp_files::Whose w = pack ? mp_files::whose_by_state(*m, t ? *t : none) : mp_files::whose(items);
        detail += mp_detail(id, items, w);
        if (pack)   // two languages have different names: only the files a side changed are named
            items.erase(std::remove_if(items.begin(), items.end(), [](const mp_files::Item& i) {
                return !mp_files::changed(i.mine.state) && !mp_files::changed(i.theirs.state);
            }), items.end());
        if (!sentences.empty()) continue;
        if (pack && items.empty()) {   // the logic alone differs: nothing of the files tells why
            sentences.push_back(text("MpLogicOnly", "The scripts as the two games compiled them differ, though their files agree - "
                                                    "please report it (MAKE A PROBLEM REPORT)."));
            continue;
        }
        if (std::string(id) == "mods") {
            const mp_files::Group* ml = find(mine, "modlist");
            const mp_files::Group* tl = find(theirs, "modlist");
            const std::vector<mp_files::Item> mods = ml ? mp_files::compare(*ml, tl ? *tl : none) : std::vector<mp_files::Item>();
            detail += mp_detail("modlist", mods, mp_files::NOT_KNOWN);
            // 606: the lists agree and the merged files differ - this game's own numbering says which words (nothing new is
            // sent: the other side's objects.res is in its list already)
            const mp_files::Numbering numbering =
                mods.empty() && !items.empty() ? mp_files::numbering_case(items, mods_numbering_plain()) : mp_files::NUMBERING_NOT_KNOWN;
            if (numbering != mp_files::NUMBERING_NOT_KNOWN)
                detail += std::string("  numbering: this game's is ") + (numbering == mp_files::NOT_PLAIN ? "not the plain one" : "the plain one") +
                          (numbering == mp_files::PLAIN_THEIRS_DIFFERS ? ", the other's objects.res differs" : numbering == mp_files::PLAIN ? ", objects.res agrees" : "") + "\r\n";
            if (!mods.empty() || !items.empty()) sentences = mp_files::words_for_mods(mods, text, numbering).all();
            continue;
        }
        if (!items.empty() || w != mp_files::NOT_KNOWN) sentences = mp_files::words_for(id, items, w, text).all();
    }
    if (sentences.empty())   // the lists did not come, or name nothing: the group alone
        sentences.push_back(mp_files::fill(text("MpFilesDifferNoList", "The two games differ in %1."),
                                           mp_files::group_words(first_group.empty() ? "scripts" : first_group, text)));
    page = mp_files::fit(sentences, width, lines);
    detail = "  the page said: " + page + "\r\n" + detail;
}

// ---- the problem report ----

// multiplayer.txt of a problem report (report.cpp): what a network match compares, as this copy has it - the
// edition, the language, the build's list against the files (changed, missing; the scripts of maps\script that
// are not the build's), the scripts of maps\script, the mods in use, the maps of maps\pvp.lst with their hashes. No
// address, no name of a person: game files only.
std::string mp_files_report() {
    std::string out = "What a network match compares, as this copy has it (docs/dev/lockstep-design.md)\r\n";
    out += "OpenLocoland " + std::string(LOCOFIX_VERSION) + ", edition " + mp_edition_code() + ", language " + language_code() + "\r\n";
    const Installed& list = installed();
    if (!list.have) {
        out += "the build's list of its files (logs\\installed.tsv): none - a game built before it, or a copy not built by Setup\r\n";
    } else {
        std::vector<std::string> changed, missing;
        for (const auto& [rel, v] : list.files) {
            bool found = false;
            const std::string data = read_file(patch::game_folder() + rel, MAX_READ, &found);
            if (!found) missing.push_back(rel);
            else if (data.size() != v.first || sha16(data) != v.second) changed.push_back(rel);
        }
        out += "the build's list: " + std::to_string(list.files.size()) + " files, " + std::to_string(changed.size()) + " changed since, " +
               std::to_string(missing.size()) + " missing\r\n";
        for (const std::string& r : changed) out += "  changed: " + r + "\r\n";
        for (const std::string& r : missing) out += "  missing: " + r + "\r\n";
    }
    out += "maps\\script:\r\n";
    WIN32_FIND_DATAA fd;
    HANDLE find = FindFirstFileA((patch::game_folder() + "maps\\script\\*").c_str(), &fd);
    if (find != INVALID_HANDLE_VALUE) {
        do {
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
            const mp_files::Entry e = entry_of(std::string("maps\\script\\") + fd.cFileName);
            char t[300];
            std::snprintf(t, sizeof t, "  %-40s %8lu %08lx %c\r\n", e.name.c_str(), static_cast<unsigned long>(e.size),
                          static_cast<unsigned long>(e.hash), mp_file_state(e.name));
            out += t;
        } while (FindNextFileA(find, &fd));
        FindClose(find);
    }
    const mp_files::Group mods = mp_modlist_group();
    out += "mods in use: " + std::string(mods.files.empty() ? "none" : "") + (mods_opened_merged() ? "" : " (the merged objects.res not opened)") + "\r\n";
    for (const mp_files::Entry& e : mods.files) {
        char t[300];
        std::snprintf(t, sizeof t, "  %s  %lu bytes, files %08lx\r\n", e.name.c_str(), static_cast<unsigned long>(e.size), static_cast<unsigned long>(e.hash));
        out += t;
    }
    out += "the maps of maps\\custom_maps\\pvp.lst (the map, its script, its picture; their scripts' summed hash):\r\n";
    for (const std::string& line : mp_files::split(read_file(patch::game_folder() + mp_maps::PVP_LIST, 65536), '\n')) {
        std::string map = line.substr(0, line.find('='));
        while (!map.empty() && (map.back() == ' ' || map.back() == '\r')) map.pop_back();
        while (!map.empty() && map.front() == ' ') map.erase(map.begin());
        if (map.empty() || map[0] == ';' || map[0] == '#' || !mp_files::game_path(map)) continue;
        const mp_files::Group g = mp_map_group(map);
        out += "  " + map + ":";
        for (const mp_files::Entry& e : g.files) {
            char t[300];
            std::snprintf(t, sizeof t, " %s %lu %08lx %c;", e.name.substr(e.name.find_last_of('\\') + 1).c_str(), static_cast<unsigned long>(e.size),
                          static_cast<unsigned long>(e.hash), mp_file_state(e.name));
            out += t;
        }
        char t[64];
        std::snprintf(t, sizeof t, " scripts %08lx\r\n", static_cast<unsigned long>(mp_group_hash(mp_script_group(map))));
        out += t;
    }
    out += "(states: i as installed, c changed since, x not the build's, ? no list)\r\n";
    return out;
}
