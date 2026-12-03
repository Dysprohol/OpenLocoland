// The wholes the map editor places - the citadel (149), Charybdis (254), the fly nest (265), the crusher (its
// stand 144) and Scylla (252) - work on every map, not only on one whose script the editor writes. Nothing in the
// engine ties their pieces: what they do is script, the missions' own (l04 / l18 pirates.lgc GratesTact and
// Pirate_Crasher, l06's Charybdis and nests and scillas.lgc) and the editor's runner (PiecesTact of the
// template's "// <editor arrivals>" block). A map whose script has neither - a campaign mission opened in the
// editor (Run the level's copy, a save in place), a script of the author's own - got nothing: a citadel placed
// on l02 never closed its gate.
//
// So the runner is also a common script, maps\script\wholes.lgc (gametact.lgc includes it and GameTact() calls
// WholesTact() every frame of play), each kind compiled only when switched on here for the level being loaded:
// the map holds the kind's host and the map's script (with the files it includes, the common ones of
// maps\script\ aside) works that kind by neither the editor's runner (CitadelTact ...) nor the authors' code. As
// with the launcher's options (options.cpp), the game's CreateFileA of maps\script\wholes_<kind>.lgc then opens
// wholes_<kind>_on.lgc, which defines WHOLES_<KIND>. Where the script works a kind itself, every whole of the
// kind on the map is left to it - no second runner over the same pieces (l04's GratesTact moves every grate of
// the map, l06 takes the first teeth and eye it finds) -, which the editor says when it saves such a map
// (editor_mission.cpp). A mission nobody edited holds no host its script does not work, so it compiles the
// runner empty and plays as before.
#include "patch.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

namespace {

struct Kind {
    const char* name;         // maps\script\wholes_<name>.lgc
    int host;                 // the VID that makes the map hold one
    const char* what;         // for LocoFix.log
    const char* editor;       // the editor's runner's function of it
    const char* authors[2];   // the authors' own code of it (l04 / l18, l06)
};

const Kind KINDS[] = {
    {"citadel", 149, "citadel", "CitadelTact", {"GratesTact", nullptr}},
    {"charybdis", 254, "Charybdis", "CharybdisTact", {"InitHaribda", nullptr}},
    {"nests", 265, "fly nest", "NestTact", {"HELI_X", "HELI2_X"}},
    {"crusher", 144, "crusher stand", "CrusherTact", {"Pirate_Crasher", nullptr}},
    {"scylla", 252, "Scylla", "ScyllaTact", {"Scilla", nullptr}},
};
constexpr int KIND_COUNT = sizeof KINDS / sizeof KINDS[0];
bool g_on[KIND_COUNT] = {};

std::string read_all(const std::string& path) {
    std::string text;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return text;
    char buffer[8192];
    for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;) text.append(buffer, n);
    std::fclose(f);
    return text;
}

std::string lower(std::string s) {
    for (char& c : s) {
        if (c == '/') c = '\\';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

std::string full_path(const std::string& rel) {
    return rel.size() > 1 && (rel[1] == ':' || (rel[0] == '\\' && rel[1] == '\\')) ? rel : patch::game_folder() + rel;
}

bool word_char(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }

// The words of a script and of the files it includes (comments and strings aside), the common files of
// maps\script\ not followed - they are the game's own (and this runner's).
void scan(const std::string& rel, int depth, std::set<std::string>& words, std::set<std::string>& seen) {
    if (depth > 8 || !seen.insert(lower(rel)).second) return;
    const std::string text = read_all(full_path(rel));
    size_t i = 0;
    const size_t n = text.size();
    bool line_start = true;
    while (i < n) {
        const char c = text[i];
        if (c == '\n') {
            line_start = true;
            ++i;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\r') {
            ++i;
            continue;
        }
        if (line_start && c == '#' && text.compare(i, 8, "#include") == 0) {
            const size_t open = text.find('"', i), end = text.find('\n', i);
            const size_t close = open == std::string::npos ? open : text.find('"', open + 1);
            if (open != std::string::npos && close != std::string::npos && close < end) {
                std::string path = text.substr(open + 1, close - open - 1);
                std::string clean;
                for (char p : path)
                    if (!((p == '\\' || p == '/') && !clean.empty() && clean.back() == '\\')) clean += p == '/' ? '\\' : p;
                if (lower(clean).compare(0, 12, "maps\\script\\") != 0) scan(clean, depth + 1, words, seen);
            }
            i = end == std::string::npos ? n : end;
            continue;
        }
        line_start = false;
        if (c == '/' && i + 1 < n && text[i + 1] == '/') {
            const size_t end = text.find('\n', i);
            i = end == std::string::npos ? n : end;
        } else if (c == '/' && i + 1 < n && text[i + 1] == '*') {
            const size_t end = text.find("*/", i + 2);
            i = end == std::string::npos ? n : end + 2;
        } else if (c == '"') {
            for (++i; i < n && text[i] != '"' && text[i] != '\n'; ++i)
                if (text[i] == '\\') ++i;
            ++i;
        } else if (word_char(c)) {
            const size_t start = i;
            while (i < n && word_char(text[i])) ++i;
            words.insert(text.substr(start, i - start));
        } else {
            ++i;
        }
    }
}

uint32_t u32(const std::string& d, size_t o) {
    return static_cast<uint8_t>(d[o]) | static_cast<uint8_t>(d[o + 1]) << 8 | static_cast<uint8_t>(d[o + 2]) << 16 |
           static_cast<uint32_t>(static_cast<uint8_t>(d[o + 3])) << 24;
}

// How many objects of each kind's host the map file holds (its SPR records: id, nvid, ... 28 bytes, until id -1).
void count_hosts(const std::string& map, int counts[KIND_COUNT]) {
    const std::string data = read_all(full_path(map));
    if (data.size() < 12 || data.compare(0, 4, "RES ") != 0 || data.compare(8, 4, "MAP ") != 0) return;
    size_t o = 12;
    while (o + 12 <= data.size()) {
        const std::string id = data.substr(o, 4);
        const uint32_t size = u32(data, o + 4), flags = u32(data, o + 8);
        const size_t end = o + 8 + size;
        if (end > data.size()) return;
        if (id == "SPR ") {
            const uint32_t count = flags & 0x80000000u ? u32(data, o + 16) : flags;
            const size_t r = o + (flags & 0x80000000u ? 20 : 12);
            if (count && r + 4 <= end) {
                const size_t at = r + 4, stop = at + u32(data, r);
                for (size_t e = at; e + 28 <= stop && stop <= end; e += 28) {
                    if (static_cast<int32_t>(u32(data, e)) == -1) break;
                    const int nvid = static_cast<int32_t>(u32(data, e + 4));
                    for (int k = 0; k < KIND_COUNT; ++k)
                        if (nvid == KINDS[k].host) ++counts[k];
                }
            }
            return;
        }
        o = end + (size & 1);
    }
}

std::string script_of_map(const char* map) {
    std::string path = map ? map : "";
    const size_t dot = path.find_last_of('.');
    return dot == std::string::npos ? std::string() : path.substr(0, dot) + ".lgc";
}

}  // namespace

// Which kinds the script works itself: bit k of `editor` by the editor's runner's function, of `authors` by
// the authors' code.
void wholes_script_kinds(const std::string& script, unsigned& editor, unsigned& authors) {
    editor = authors = 0;
    std::set<std::string> words, seen;
    scan(script, 0, words, seen);
    for (int k = 0; k < KIND_COUNT; ++k) {
        if (words.count(KINDS[k].editor)) editor |= 1u << k;
        for (const char* a : KINDS[k].authors)
            if (a && words.count(a)) authors |= 1u << k;
    }
}

int wholes_kind_count() { return KIND_COUNT; }
int wholes_kind_host(int kind) { return KINDS[kind].host; }

// frame_limit.cpp's Level_Load wrapper, before a level loads (its script is compiled in the load).
void wholes_level_loading(const char* map) {
    int counts[KIND_COUNT] = {};
    std::fill(g_on, g_on + KIND_COUNT, false);
    const std::string script = script_of_map(map);
    if (script.empty()) return;
    count_hosts(map, counts);
    bool any = false;
    for (int c : counts) any |= c > 0;
    if (!any) return;
    unsigned editor = 0, authors = 0;
    wholes_script_kinds(script, editor, authors);
    for (int k = 0; k < KIND_COUNT; ++k) {
        if (!counts[k]) continue;
        const Kind& kind = KINDS[k];
        g_on[k] = !((editor | authors) & 1u << k);
        patch::log("wholes: %s holds %d %s%s - %s", map, counts[k], kind.what, counts[k] > 1 ? "s" : "",
                   g_on[k] ? "maps\\script\\wholes.lgc works them (the map's script does not)"
                   : editor & 1u << k ? "the map's script works them itself (the editor's runner)"
                                      : "the map's script works them itself (the authors' code) - the common runner leaves them to it");
    }
}

// options.cpp's CreateFileA: the "_on" file of a kind switched on for this level, else "".
std::string wholes_file(const char* path) {
    if (!path) return {};
    const std::string p = lower(path);
    for (int k = 0; k < KIND_COUNT; ++k) {
        if (!g_on[k]) continue;
        const std::string file = std::string("maps\\script\\wholes_") + KINDS[k].name + ".lgc";
        if (p.size() < file.size() || p.compare(p.size() - file.size(), file.size(), file) != 0) continue;
        if (p.size() > file.size() && p[p.size() - file.size() - 1] != '\\') continue;
        const std::string original = path;
        return original.substr(0, original.size() - 4) + "_on" + original.substr(original.size() - 4);
    }
    return {};
}
