// The kinds a script swaps by the light, drawn in the held editor as play shows them at the time of day shown
// (changes.md 495; docs/dev/editor.md "The time of day's looks").
//
// In play the street lamps change with the light: maps\script\daynight.lgc's ChangeFonarState swaps every lamp 157 for
// the lit 158 when the light's strength (its GetGammaIntensive(GetGamma()): the squares of the light's three channels
// added, a darkening channel counted positive) reaches 10000, and back below it; at the start every lamp 151 becomes 157
// or 158 by the same test. The held level runs no script, so at night the editor showed the lamps unlit while play showed
// them lit (the maintainer: "it can be fixed, it makes sense"; and "the objects already standing must follow when the
// time of day changes - a standing rule for things like the lamp").
//
// One table, read from the scripts: every `if (GetGammaIntensive(GetGamma()) <op> N)` with its branch and its `else`, and
// in each branch every `ReplaceUnit(a, b)` - "a looks like b when the light's strength <op> N" (the else branch with the
// test turned round). The scripts read, at each level the editor holds: maps\script\daynight.lgc when the map's script
// includes it (header.lgc does: every map the editor writes, every mission), the map's own script, and every mod's
// scripts as the game prepared them (mods\.merged\scripts\<id>\*.lgc, where GetModVid("name") of its own reads
// "<id>:name"). A number is read as it stands, a name through `#define NAME number`, `NAME = number;` or
// `NAME = GetModVid("id:name");` of the same file; a ReplaceUnit in such a branch that is none of these - an
// expression, a name set elsewhere - is left out and named in LocoFix.log ("light looks: ... not read"). A swap by
// anything else (a time index, a trigger, the mission's events: l04's 142 -> 147) is not this table's: the editor shows
// those kinds as they stand.
//
// Drawn only: World_DrawLayer's call of each object's Draw (0x41fb34) is made here, the object's VID pointer set to the
// look's for that call alone and put back after it - the map, a save, the history, Run the level's copy, copy / paste,
// the panel and the status line see the object's own kind. The test is made at every draw from the light shown now
// (editor_vid_colour.cpp kind_light_value), nothing is kept per object, so a change of the time of day (the four
// plates, Mission settings, a map loaded, its undo) shows in the next frame. A look is taken only when its kind is
// drawn the same way (the same class and as many frames), else the object is drawn as it is. What the look links that
// the kind does not (158's light 583) is drawn with layer 8, the lights' layer, at the object's place (as the engine's
// Object_CreateLinked places it: edit_draw_links). The placing preview shows the same look (editor_edit.cpp). Not in play,
// nor while the level runs: there the script swaps the objects themselves.
#include "patch.h"

#include <algorithm>
#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>
#include <windows.h>

bool editor_mode_on();       // editor.cpp
bool editor_level_held();    // editor.cpp: the editor holds the level (not Run the level)
bool kind_light_value(uint32_t& value);   // editor_vid_colour.cpp: the light shown now, as SetGamma's value
int mods_number_of(const std::string& name);   // mods.cpp: a mod type's number by "<id>:name", -1 none
void edit_draw_links(uint8_t* v, int direction, float x, float y, float z, int army);   // editor_edit.cpp

namespace {

constexpr uintptr_t G_WORLD = 0x4a9d38;
constexpr uintptr_t LAYER_DRAW = 0x41fb34;        // World_DrawLayer: mov eax,[esi] / mov ecx,esi / call [eax+0x14]
constexpr uintptr_t LAYER_DRAW_AFTER = 0x41fb3b;  // mov edi,[esp+0x10]
constexpr uintptr_t SCENE_CALL_LAYER_8 = 0x40f57d;   // Graphics_DrawScene: call World_DrawLayer(g_world, 8), the lights
constexpr uintptr_t DRAW_LAYER = 0x41fa70;
constexpr size_t O_VID = 0x1c, O_FLAGS = 0x28, O_X = 0x30, O_Y = 0x34, O_Z = 0x38, O_DIRECTION = 0x4c;
constexpr size_t V_NVID = 0x04, V_CLASS = 0x10, V_LINK = 0x5c, V_FRAME_COUNT = 0x2a4;
constexpr size_t W_CAMERA_X = 0x44, W_CAMERA_Y = 0x48;

constexpr size_t W_VID_COUNT = 0x290, W_VIDS = 0x294;

template <typename T> T& at(void* p, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + offset); }

uint8_t* vid_by_number(int nvid) {
    uint8_t* w = *reinterpret_cast<uint8_t**>(G_WORLD);
    if (!w || nvid < 0 || nvid >= at<int>(w, W_VID_COUNT)) return nullptr;
    return reinterpret_cast<uint8_t**>(w + W_VIDS)[nvid];
}

using Draw_t = void(__fastcall*)(uint8_t* object, void* edx);
using DrawLayer_t = void(__fastcall*)(void* world, void* edx, int layer);

struct Look {
    int from, to;
    char op;   // '<' below, 'l' at most, '>' above, 'g' at least the strength `n`
    int n;
};
std::vector<Look> g_looks;

struct Light {   // a look's linked parts, drawn with layer 8
    uint8_t* look;
    int direction, army;
    float x, y, z;
};
std::vector<Light> g_lights;

// daynight.lgc's GetGammaIntensive: each channel byte below 0x80 darkens by twice it (added as its square), from 0x80 it
// brightens (its distance from 255, squared, taken away).
int strength(uint32_t gamma) {
    int s = 0;
    for (int shift = 0; shift <= 16; shift += 8) {
        const int c = static_cast<int>((gamma >> shift) & 255);
        s += (c & 128) ? -(255 - c) * (255 - c) : c * c;
    }
    return s;
}

bool holds(const Look& l, int s) {
    switch (l.op) {
        case '<': return s < l.n;
        case 'l': return s <= l.n;
        case '>': return s > l.n;
        default: return s >= l.n;
    }
}

char turned(char op) { return op == '<' ? 'g' : op == 'l' ? '>' : op == '>' ? 'l' : '<'; }

std::string read_text(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::ostringstream s;
    s << f.rdbuf();
    return s.str();
}

// The text without its comments (a string's "//" kept).
std::string without_comments(const std::string& t) {
    std::string out;
    out.reserve(t.size());
    for (size_t i = 0; i < t.size(); ++i) {
        if (t[i] == '"') {
            const size_t e = t.find('"', i + 1);
            const size_t end = e == std::string::npos ? t.size() : e + 1;
            out.append(t, i, end - i);
            i = end - 1;
        } else if (t.compare(i, 2, "//") == 0) {
            while (i < t.size() && t[i] != '\n') ++i;
            if (i < t.size()) out += '\n';
        } else if (t.compare(i, 2, "/*") == 0) {
            const size_t e = t.find("*/", i + 2);
            i = e == std::string::npos ? t.size() : e + 1;
            out += ' ';
        } else {
            out += t[i];
        }
    }
    return out;
}

// A branch's statement from `at`: a { } block, or up to its ';'. [begin, end) of it, `at` after it.
bool branch(const std::string& t, size_t& at, size_t& begin, size_t& end) {
    while (at < t.size() && std::isspace(static_cast<unsigned char>(t[at]))) ++at;
    if (at >= t.size()) return false;
    begin = at;
    if (t[at] == '{') {
        int depth = 0;
        for (; at < t.size(); ++at) {
            if (t[at] == '{') ++depth;
            else if (t[at] == '}' && --depth == 0) break;
        }
        end = (std::min)(at + 1, t.size());
        at = end;
        return true;
    }
    const size_t semi = t.find(';', at);
    end = semi == std::string::npos ? t.size() : semi + 1;
    at = end;
    return true;
}

// A ReplaceUnit's argument: a number, or a name the file sets to one.
int value_of(const std::string& t, const std::string& arg) {
    if (!arg.empty() && std::isdigit(static_cast<unsigned char>(arg[0]))) return std::atoi(arg.c_str());
    std::smatch m;
    if (std::regex_search(t, m, std::regex("#define\\s+" + arg + "\\s+(\\d+)\\b"))) return std::stoi(m[1].str());
    if (std::regex_search(t, m, std::regex("\\b" + arg + "\\s*=\\s*GetModVid\\s*\\(\\s*\"([^\"]+)\"\\s*\\)"))) {
        const int n = mods_number_of(m[1].str());
        return n > 0 ? n : -1;
    }
    if (std::regex_search(t, m, std::regex("\\b" + arg + "\\s*=\\s*(\\d+)\\s*;"))) return std::stoi(m[1].str());
    return -1;
}

void read_file(const std::string& path) {
    const std::string raw = read_text(path);
    if (raw.find("GetGammaIntensive") == std::string::npos) return;
    const std::string t = without_comments(raw);
    static const std::regex test("if\\s*\\(\\s*GetGammaIntensive\\s*\\(\\s*GetGamma\\s*\\(\\s*\\)\\s*\\)\\s*(<=|>=|<|>)\\s*(\\d+)\\s*\\)");
    static const std::regex replace("ReplaceUnit\\s*\\(([^()]*)\\)");
    static const std::regex pair("^\\s*([A-Za-z_]\\w*|\\d+)\\s*,\\s*([A-Za-z_]\\w*|\\d+)\\s*$");
    for (auto it = std::sregex_iterator(t.begin(), t.end(), test); it != std::sregex_iterator(); ++it) {
        const std::string o = (*it)[1].str();
        char op = o == "<" ? '<' : o == "<=" ? 'l' : o == ">" ? '>' : 'g';
        const int n = std::stoi((*it)[2].str());
        size_t at = static_cast<size_t>(it->position() + it->length()), begin = 0, end = 0;
        for (int side = 0; side < 2; ++side) {
            if (side == 1) {   // the else branch, with the test turned round
                size_t e = at;
                while (e < t.size() && std::isspace(static_cast<unsigned char>(t[e]))) ++e;
                if (t.compare(e, 4, "else") != 0 || (e + 4 < t.size() && (std::isalnum(static_cast<unsigned char>(t[e + 4])) || t[e + 4] == '_')))
                    break;
                at = e + 4;
                op = turned(op);
            }
            if (!branch(t, at, begin, end)) break;
            const std::string b = t.substr(begin, end - begin);
            for (auto r = std::sregex_iterator(b.begin(), b.end(), replace); r != std::sregex_iterator(); ++r) {
                std::smatch m;
                const std::string args = (*r)[1].str();
                const int from = std::regex_match(args, m, pair) ? value_of(t, m[1].str()) : -1;
                const int to = from > 0 ? value_of(t, m[2].str()) : -1;
                if (from <= 0 || to <= 0) {
                    patch::log("light looks: %s - ReplaceUnit(%s) not read (a number, or a name set to one in the file, is read)",
                               path.c_str(), args.c_str());
                    continue;
                }
                g_looks.push_back({from, to, op, n});
            }
        }
    }
}

// read_file, a file it cannot read left out whole: a number past an int's range (std::stoi) or a text too long for
// std::regex throws, and nothing above the editor's level load would catch it (changes.md 524).
void read_file_or_skip(const std::string& path) {
    const size_t before = g_looks.size();
    try {
        read_file(path);
    } catch (const std::exception& e) {
        g_looks.resize(before);
        patch::log("light looks: %s - not read (%s), its pairs are left out", path.c_str(), e.what());
    }
}

const char* op_text(char op) { return op == '<' ? "<" : op == 'l' ? "<=" : op == '>' ? ">" : ">="; }

// The table for the level `map` the editor holds.
void read_looks(const std::string& map) {
    g_looks.clear();
    const size_t dot = map.find_last_of('.');
    const std::string script = (dot == std::string::npos ? map : map.substr(0, dot)) + ".lgc";
    std::string own = read_text(script);
    std::transform(own.begin(), own.end(), own.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (own.find("maps\\\\script\\\\header.lgc") != std::string::npos || own.find("maps\\script\\header.lgc") != std::string::npos ||
        own.find("daynight.lgc") != std::string::npos)
        read_file_or_skip("maps\\script\\daynight.lgc");
    else
        patch::log("light looks: %s does not include the game's day and night (header.lgc) - its lamps are shown as they stand",
                   script.c_str());
    read_file_or_skip(script);
    WIN32_FIND_DATAA d;
    HANDLE f = FindFirstFileA("mods\\.merged\\scripts\\*", &d);
    for (BOOL more = f != INVALID_HANDLE_VALUE; more; more = FindNextFileA(f, &d)) {
        if (!(d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || d.cFileName[0] == '.') continue;
        const std::string dir = std::string("mods\\.merged\\scripts\\") + d.cFileName + "\\";
        WIN32_FIND_DATAA s;
        HANDLE g = FindFirstFileA((dir + "*.lgc").c_str(), &s);
        for (BOOL m = g != INVALID_HANDLE_VALUE; m; m = FindNextFileA(g, &s)) read_file_or_skip(dir + s.cFileName);
        if (g != INVALID_HANDLE_VALUE) FindClose(g);
    }
    if (f != INVALID_HANDLE_VALUE) FindClose(f);
    std::string list;
    for (const Look& l : g_looks) {
        char one[64];
        std::snprintf(one, sizeof one, "%s%d as %d when the light %s %d", list.empty() ? "" : ", ", l.from, l.to, op_text(l.op), l.n);
        list += one;
    }
    patch::log("light looks: %s - %u: %s", map.c_str(), static_cast<unsigned>(g_looks.size()), list.empty() ? "none" : list.c_str());
}

// The kind `v` is drawn as now (nullptr: as itself).
uint8_t* look_for(uint8_t* v) {
    if (!v || g_looks.empty() || !editor_mode_on() || !editor_level_held()) return nullptr;
    uint32_t light = 0;
    if (!kind_light_value(light)) return nullptr;
    const int nvid = at<int>(v, V_NVID), s = strength(light);
    for (const Look& l : g_looks) {
        if (l.from != nvid || !holds(l, s)) continue;
        uint8_t* look = vid_by_number(l.to);
        if (!look || look == v || at<int>(look, V_CLASS) != at<int>(v, V_CLASS) || at<int>(look, V_FRAME_COUNT) != at<int>(v, V_FRAME_COUNT))
            return nullptr;
        return look;
    }
    return nullptr;
}

void __cdecl draw_object(uint8_t* o) {
    uint8_t*& vid = at<uint8_t*>(o, O_VID);
    uint8_t* const own = vid;
    uint8_t* const look = look_for(own);
    if (look) vid = look;
    (*reinterpret_cast<Draw_t**>(o))[5](o, nullptr);
    if (!look) return;
    vid = own;
    if (at<uint8_t*>(look, V_LINK) && at<uint8_t*>(look, V_LINK) != at<uint8_t*>(own, V_LINK) && g_lights.size() < 4096)
        g_lights.push_back({look, at<int>(o, O_DIRECTION), static_cast<int>((at<uint32_t>(o, O_FLAGS) >> 10) & 3), at<float>(o, O_X),
                            at<float>(o, O_Y), at<float>(o, O_Z)});
}

uintptr_t g_after = LAYER_DRAW_AFTER;

__declspec(naked) void layer_draw() {
    __asm {
        pushad
        push esi
        call draw_object
        add esp, 4
        popad
        jmp dword ptr [g_after]
    }
}

// Graphics_DrawScene's call of layer 8 (the lights): the looks' linked parts with it.
void __fastcall draw_layer_8(void* w, void* edx, int layer) {
    reinterpret_cast<DrawLayer_t>(DRAW_LAYER)(w, edx, layer);
    if (g_lights.empty()) return;
    const float cx = at<float>(w, W_CAMERA_X), cy = at<float>(w, W_CAMERA_Y);
    for (const Light& l : g_lights) edit_draw_links(l.look, l.direction, l.x - cx, l.y - cy, l.z, l.army);
    g_lights.clear();
}

}  // namespace

// editor.cpp, at each level the editor holds: the table read for it (a mod's script changed meanwhile read anew).
void light_looks_level_held(const std::string& map) { read_looks(map); }

// editor_edit.cpp's placing preview: the kind as it is drawn now.
uint8_t* light_look(uint8_t* v) {
    uint8_t* look = look_for(v);
    return look ? look : v;
}

void install_light_looks() {
    const uint8_t draw[] = {0x8B, 0x06, 0x8B, 0xCE, 0xFF, 0x50, 0x14};   // mov eax,[esi] / mov ecx,esi / call [eax+0x14]
    const uint8_t call_layer[] = {0xE8, 0xEE, 0x04, 0x01, 0x00};         // call World_DrawLayer (layer 8)
    if (!patch::check(LAYER_DRAW, draw, sizeof draw) || !patch::check(SCENE_CALL_LAYER_8, call_layer, sizeof call_layer)) {
        patch::log("skipped the light looks: unexpected bytes");
        return;
    }
    patch::write_call(LAYER_DRAW, nullptr, 0, reinterpret_cast<void*>(&layer_draw), sizeof draw, true);
    patch::write_call(SCENE_CALL_LAYER_8, nullptr, 0, reinterpret_cast<void*>(&draw_layer_8), sizeof call_layer);
}
