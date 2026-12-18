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
// maps\script\ aside) does not work that kind by the editor's runner (CitadelTact ...). As with the launcher's
// options (options.cpp), the game's CreateFileA of maps\script\wholes_<kind>.lgc then opens wholes_<kind>_on.lgc
// (or _beside.lgc, below), which defines WHOLES_<KIND>.
//
// Beside the authors' own code: l06's (Charybdis, its nests, Scylla) keeps every whole of its kind on the map -
// it takes the teeth and the eye by their VID, spawns flies at two fixed points and makes its Scyllas at points of
// its own, so a second runner would fight it -, which the editor says when it saves such a map
// (editor_mission.cpp). l04's and l18's are kept apart instead: the citadel kind runs from wholes_citadel_beside.lgc
// (CITADEL_BESIDE_AUTHORS), which leaves the citadels of the authors' records - army 0 with a tower of another army,
// which the editor never makes - to GratesTact and works the others, and only when the map file holds one of
// those; the crusher kind runs as anywhere, since the authors' crushers are not in the map: Pirate_Crasher makes
// them in play after GameTact() of the same frame, when wholes.lgc has found the map's own already (and l04's
// start, which removes every stand, Genocide(144), leaves their drums, from which the crusher is made again). A
// mission nobody edited holds no host this would work, so it compiles the runner empty and plays as before.
#include "patch.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace {

struct Kind {
    const char* name;         // maps\script\wholes_<name>.lgc
    int host;                 // the VID that makes the map hold one
    const char* what;         // for LocoFix.log
    const char* editor;       // the editor's runner's function of it
    const char* authors[2];   // the authors' own code of it (l04 / l18, l06)
    bool beside;              // runs beside the authors' code (their own wholes are told apart)
};

const Kind KINDS[] = {
    {"citadel", 149, "citadel", "CitadelTact", {"GratesTact", nullptr}, true},
    {"charybdis", 254, "Charybdis", "CharybdisTact", {"InitHaribda", nullptr}, false},
    {"nests", 265, "fly nest", "NestTact", {"HELI_X", "HELI2_X"}, false},
    {"crusher", 144, "crusher stand", "CrusherTact", {"Pirate_Crasher", nullptr}, true},
    {"scylla", 252, "Scylla", "ScyllaTact", {"Scilla", nullptr}, false},
};
constexpr int KIND_COUNT = sizeof KINDS / sizeof KINDS[0];
constexpr int VID_TOWER = 117;
const char* g_variant[KIND_COUNT] = {};   // "_on", "_beside" or nullptr (off) for the level being loaded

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

float f32(const std::string& d, size_t o) {
    const uint32_t v = u32(d, o);
    float f;
    std::memcpy(&f, &v, sizeof f);
    return f;
}

struct MapObject {
    int nvid, army;
    float x, y;
};

// The map file's objects (its SPR records: id, nvid, x, y, z (floats), direction, army - 28 bytes, until id -1).
std::vector<MapObject> map_objects(const std::string& map) {
    std::vector<MapObject> out;
    const std::string data = read_all(full_path(map));
    if (data.size() < 12 || data.compare(0, 4, "RES ") != 0 || data.compare(8, 4, "MAP ") != 0) return out;
    size_t o = 12;
    while (o + 12 <= data.size()) {
        const std::string id = data.substr(o, 4);
        const uint32_t size = u32(data, o + 4), flags = u32(data, o + 8);
        const size_t end = o + 8 + size;
        if (end > data.size()) return out;
        if (id == "SPR ") {
            const uint32_t count = flags & 0x80000000u ? u32(data, o + 16) : flags;
            const size_t r = o + (flags & 0x80000000u ? 20 : 12);
            if (count && r + 4 <= end) {
                const size_t at = r + 4, stop = at + u32(data, r);
                for (size_t e = at; e + 28 <= stop && stop <= end; e += 28) {
                    if (static_cast<int32_t>(u32(data, e)) == -1) break;
                    out.push_back({static_cast<int32_t>(u32(data, e + 4)), static_cast<int32_t>(u32(data, e + 24)), f32(data, e + 8),
                                   f32(data, e + 12)});
                }
            }
            return out;
        }
        o = end + (size & 1);
    }
    return out;
}

// A citadel of the authors' records (l04, l18): army 0, the tower in its socket (within 20 px, as the runner finds
// it) of another army. The editor places a citadel in its faction's army, the tower's, so it never makes one.
bool authors_citadel(const MapObject& c, const std::vector<MapObject>& all) {
    if (c.nvid != 149 || c.army != 0) return false;   // not a role: the shape of the authors' record
    for (const MapObject& t : all)
        if (t.nvid == VID_TOWER && std::hypot(t.x - c.x, t.y - c.y) < 20 && t.army != 0) return true;   // not a role: as above
    return false;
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
// A kind the authors' code keeps on its map whole (l06's), not one wholes.lgc runs beside it (the citadel, the crusher).
bool wholes_kind_left_to_authors(int kind) { return !KINDS[kind].beside; }

// frame_limit.cpp's Level_Load wrapper, before a level loads (its script is compiled in the load).
void wholes_level_loading(const char* map) {
    std::fill(g_variant, g_variant + KIND_COUNT, nullptr);
    const std::string script = script_of_map(map);
    if (script.empty()) return;
    const std::vector<MapObject> all = map_objects(map);
    int counts[KIND_COUNT] = {}, theirs = 0;
    for (const MapObject& o : all)
        for (int k = 0; k < KIND_COUNT; ++k)
            if (o.nvid == KINDS[k].host) {
                ++counts[k];
                if (o.nvid == 149 && authors_citadel(o, all)) ++theirs;
            }
    bool any = false;
    for (int c : counts) any |= c > 0;
    if (!any) return;
    unsigned editor = 0, authors = 0;
    wholes_script_kinds(script, editor, authors);
    for (int k = 0; k < KIND_COUNT; ++k) {
        if (!counts[k]) continue;
        const Kind& kind = KINDS[k];
        const bool by_editor = editor & 1u << k, by_authors = authors & 1u << k;
        const char* why;
        if (by_editor) {
            why = "the map's script works them itself (the editor's runner)";
        } else if (!by_authors) {
            g_variant[k] = "_on";
            why = "maps\\script\\wholes.lgc works them (the map's script does not)";
        } else if (!kind.beside) {
            why = "the map's script works them itself (the authors' code) - the common runner leaves them to it";
        } else if (k == 0 && counts[k] == theirs) {
            why = "all of them the authors' (army 0, a tower of another army) - their GratesTact works them";
        } else if (k == 0) {
            g_variant[k] = "_beside";
            why = "maps\\script\\wholes.lgc works those that are not the authors' (their GratesTact keeps theirs)";
        } else {
            g_variant[k] = "_on";
            why = "maps\\script\\wholes.lgc works them (the authors' Pirate_Crasher makes and works its own)";
        }
        patch::log("wholes: %s holds %d %s%s%s - %s", map, counts[k], kind.what, counts[k] > 1 ? "s" : "",
                   k == 0 && theirs ? (" (" + std::to_string(theirs) + " of the authors')").c_str() : "", why);
    }
}

// options.cpp's CreateFileA: the file of a kind switched on for this level (wholes_<kind>_on.lgc, the citadel
// beside the authors' wholes_citadel_beside.lgc), else "".
std::string wholes_file(const char* path) {
    if (!path) return {};
    const std::string p = lower(path);
    for (int k = 0; k < KIND_COUNT; ++k) {
        if (!g_variant[k]) continue;
        const std::string file = std::string("maps\\script\\wholes_") + KINDS[k].name + ".lgc";
        if (p.size() < file.size() || p.compare(p.size() - file.size(), file.size(), file) != 0) continue;
        if (p.size() > file.size() && p[p.size() - file.size() - 1] != '\\') continue;
        const std::string original = path;
        return original.substr(0, original.size() - 4) + g_variant[k] + original.substr(original.size() - 4);
    }
    return {};
}
