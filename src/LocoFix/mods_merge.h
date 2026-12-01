// The player's mods applied to objects.res (docs/dev/mods.md): the rule of tools/res_tool.py's `mods`
// command, in C++ for LocoFix (mods.cpp) and for tools/test_mods.cpp, which checks the two give the same
// bytes and the same report. Nothing of the game here - only the file's layout - so the test builds it
// alone.
//
// A mod is a folder of <game>\mods with a mod.ini; its objects.tsv, animations.tsv, weapons.tsv,
// sounds.tsv and constants.tsv (UTF-8, res_tool's columns, only the rows and columns it changes) are
// applied in that order, the mods in the order of their folders' names. A new object type takes a number
// of MOD_FIRST..MOD_LAST; a new weapon or sound is written +1, +2 ... and weaponIndex / sfx may name it so;
// imageFile and the sounds' files name a file of the mod's own folder when it has one there. A value
// another mod set differently, or an object type another mod added, is a conflict: the later mod is not
// applied at all, nor is a mod with an error; the report says which and why.
#pragma once

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <vector>

namespace mods_merge {

constexpr int MOD_FIRST = 1600, MOD_LAST = 1999;   // as mods.h and tools/res_tool.py
constexpr size_t OBJ_FIXED = 0x26c, OBJ_ANIMS = 0x74;
constexpr int SOUND_FILES = 8;

const char* const ANIMATIONS[17] = {"STAND", "STOP_MOVE", "GO", "START_MOVE", "L_ROTATE", "R_ROTATE", "OPEN", "CLOSE", "FIGHT",
                                    "SALUT", "STAND_OPEN", "LOAD", "UNLOAD", "WOUND", "BIRTH", "DEATH", "DEATH2"};
struct ClassName {
    int value;
    const char* name;
};
const ClassName CLASSES[] = {{0, "TERRAIN"},  {1, "OBJECT"},  {2, "UNIT"},     {3, "BUILDING"}, {4, "AVIA"},   {5, "CANNON"},
                             {6, "PRIMITIVE"}, {9, "SPRITE"}, {10, "FRAME"},   {12, "LINKER"},  {19, "TEXT"},  {20, "CIV_ROBOT"},
                             {21, "ENGINE"},   {22, "RAIL"},  {23, "REGION"},  {24, "DEPO"},    {25, "CREATURE"}, {26, "BALLOON"},
                             {27, "MISSILE"}};

// A column: its kind (i int, h int in hex, f float, c class, b raw bytes in hex, t text, p byte, a animation)
// and where it is in the record (objects: in the part after the name; weapons: in the record).
struct Column {
    const char* name;
    char kind;
    int offset;
    int size;
};
const Column OBJECT_COLUMNS[] = {
    {"spriteType", 'h', 0x00, 4},  {"spriteClass", 'c', 0x04, 4}, {"flags", 'h', 0x08, 4},        {"moveMask", 'h', 0x0c, 4},
    {"sizeX", 'f', 0x10, 4},       {"sizeY", 'f', 0x14, 4},       {"sizeZ", 'f', 0x18, 4},        {"maxHp", 'i', 0x1c, 4},
    {"speed", 'f', 0x20, 4},       {"speedZ", 'f', 0x24, 4},      {"acceleration", 'f', 0x28, 4}, {"deceleration", 'f', 0x2c, 4},
    {"rotateTime", 'f', 0x30, 4},  {"weaponIndex", 'i', 0x34, 4}, {"damageRadius", 'f', 0x38, 4}, {"damage", 'i', 0x3c, 4},
    {"linkOffsetX", 'f', 0x40, 4}, {"linkOffsetY", 'f', 0x44, 4}, {"linkOffsetZ", 'f', 0x48, 4},  {"linkNvid", 'i', 0x4c, 4},
    {"altitude", 'f', 0x50, 4},    {"unknown_54", 'b', 0x54, 28}, {"nDir", 'i', 0x70, 4},         {"gammaR", 'i', 0x250, 4},
    {"gammaG", 'i', 0x254, 4},     {"gammaB", 'i', 0x258, 4},     {"gammaA", 'i', 0x25c, 4},      {"scaleX", 'f', 0x260, 4},
    {"scaleY", 'f', 0x264, 4},     {"scaleZ", 'f', 0x268, 4},     {"name", 't', -1, 0},           {"imageFile", 't', -2, 0}};
const Column ANIM_COLUMNS[] = {{"frames", 'i', 0, 4},      {"sfx", 'i', 1, 4},        {"childForward", 'f', 2, 4}, {"childSide", 'f', 3, 4},
                               {"childZ", 'f', 4, 4},      {"childNvid", 'i', 5, 4},  {"childCount", 'i', 6, 4}};
const Column WEAPON_COLUMNS[] = {
    {"kind", 'i', 0x00, 4},        {"flags", 'h', 0x04, 4},     {"length", 'f', 0x08, 4},     {"mass", 'f', 0x0c, 4},
    {"power", 'f', 0x10, 4},       {"detectRange", 'f', 0x14, 4}, {"battleRange", 'f', 0x18, 4}, {"aim", 'f', 0x1c, 4},
    {"reloadTime", 'i', 0x20, 4},  {"buildTime", 'i', 0x24, 4}, {"lifeTime", 'i', 0x28, 4},   {"ammo", 'i', 0x2c, 4},
    {"army", 'i', 0x30, 4},        {"behave", 'i', 0x34, 4},    {"iconFrame", 'i', 0x38, 4},  {"priority", 'i', 0x3c, 4},
    {"unknown_40", 'f', 0x40, 4}};
const Column SOUND_COLUMNS[] = {{"param", 'p', 0, 1},  {"file1", 't', 0, 0}, {"file2", 't', 1, 0}, {"file3", 't', 2, 0}, {"file4", 't', 3, 0},
                                {"file5", 't', 4, 0},  {"file6", 't', 5, 0}, {"file7", 't', 6, 0}, {"file8", 't', 7, 0}};
const Column CONSTANT_COLUMNS[] = {{"value", 'i', 0, 4}};

struct Object {
    int32_t nvid = 0;
    std::string name;    // CP1251
    std::string fixed;   // OBJ_FIXED bytes after the name
    std::string image;   // CP1251
};
struct Sound {
    uint8_t param = 0;
    std::string files[SOUND_FILES];
};
struct Res {
    std::vector<Object> objects;
    std::string constants;
    std::vector<std::string> weapons;   // 0x44 bytes each
    std::vector<Sound> sounds;
};

struct Failure {   // an error in a mod, or a conflict with another one (`other`)
    std::string text;
    std::string other;
};

// ---- the file ----

inline uint32_t u32(const std::string& s, size_t o) {
    uint32_t v;
    std::memcpy(&v, s.data() + o, 4);
    return v;
}
inline void put32(std::string& s, size_t o, uint32_t v) { std::memcpy(&s[o], &v, 4); }
inline std::string le32(uint32_t v) { return std::string(reinterpret_cast<const char*>(&v), 4); }

// objects.res's tables; false (and `why`) when it is not the file res_tool knows.
inline bool read_res(const std::string& data, Res& res, std::string& why) {
    const char* const ids[] = {"OBJ ", "CNST", "WEAP", "SFX "};
    if (data.size() < 12 || data.compare(0, 4, "RES ") != 0 || data.compare(8, 4, "DATA") != 0) {
        why = "not a RES file of type DATA";
        return false;
    }
    std::vector<std::vector<std::string>> chunks;
    size_t o = 12;
    while (o < data.size()) {
        if (o + 20 > data.size() || chunks.size() >= 4 || data.compare(o, 4, ids[chunks.size()]) != 0) {
            why = "unexpected chunks - a different version of objects.res?";
            return false;
        }
        const uint32_t size = u32(data, o + 4), flags = u32(data, o + 8), extra = u32(data, o + 12), count = u32(data, o + 16);
        const size_t end = o + 8 + size;
        if (flags != 0x80000000u || extra != 0 || end > data.size()) {
            why = "unexpected chunks - a different version of objects.res?";
            return false;
        }
        std::vector<std::string> records;
        size_t r = o + 20;
        for (uint32_t i = 0; i < count; ++i) {
            if (r + 4 > end || r + 4 + u32(data, r) > end) {
                why = "records do not fill a chunk";
                return false;
            }
            const uint32_t n = u32(data, r);
            records.push_back(data.substr(r + 4, n));
            r += 4 + n;
        }
        if (r != end) {
            why = "records do not fill a chunk";
            return false;
        }
        chunks.push_back(records);
        o = end + (size & 1);
    }
    if (chunks.size() != 4 || chunks[1].size() != 1) {
        why = "unexpected chunks - a different version of objects.res?";
        return false;
    }
    for (const std::string& rec : chunks[0]) {
        Object ob;
        if (rec.size() < 4) {
            why = "a short object record";
            return false;
        }
        ob.nvid = static_cast<int32_t>(u32(rec, 0));
        const size_t name_end = rec.find('\0', 4);
        if (name_end == std::string::npos || name_end + 1 + OBJ_FIXED > rec.size()) {
            why = "a short object record";
            return false;
        }
        ob.name = rec.substr(4, name_end - 4);
        ob.fixed = rec.substr(name_end + 1, OBJ_FIXED);
        const size_t image_at = name_end + 1 + OBJ_FIXED, image_end = rec.find('\0', image_at);
        if (image_end == std::string::npos || image_end + 1 != rec.size()) {
            why = "object " + std::to_string(ob.nvid) + ": bytes after the image file";
            return false;
        }
        ob.image = rec.substr(image_at, image_end - image_at);
        res.objects.push_back(ob);
    }
    res.constants = chunks[1][0];
    for (const std::string& rec : chunks[2]) {
        if (rec.size() != 0x44) {
            why = "a weapon record of another size";
            return false;
        }
        res.weapons.push_back(rec);
    }
    for (const std::string& rec : chunks[3]) {
        Sound s;
        if (rec.empty()) {
            why = "an empty sound record";
            return false;
        }
        s.param = static_cast<uint8_t>(rec[0]);
        size_t p = 1;
        for (int i = 0; i < SOUND_FILES; ++i) {
            const size_t e = rec.find('\0', p);
            if (e == std::string::npos) {
                why = "a short sound record";
                return false;
            }
            s.files[i] = rec.substr(p, e - p);
            p = e + 1;
        }
        if (p != rec.size()) {
            why = "bytes after a sound's files";
            return false;
        }
        res.sounds.push_back(s);
    }
    return true;
}

// The file of the tables, as res_tool's write_chunks: chunks padded to an even size but the last, the size
// in the header counting them without the pad.
inline std::string write_res(const Res& res) {
    std::vector<std::vector<std::string>> chunks(4);
    for (const Object& ob : res.objects)
        chunks[0].push_back(le32(static_cast<uint32_t>(ob.nvid)) + ob.name + '\0' + ob.fixed + ob.image + '\0');
    chunks[1].push_back(res.constants);
    chunks[2] = res.weapons;
    for (const Sound& s : res.sounds) {
        std::string rec(1, static_cast<char>(s.param));
        for (const std::string& f : s.files) rec += f + '\0';
        chunks[3].push_back(rec);
    }
    const char* const ids[] = {"OBJ ", "CNST", "WEAP", "SFX "};
    std::string body;
    uint32_t unpadded = 4;
    for (int i = 0; i < 4; ++i) {
        std::string payload = le32(0x80000000u) + le32(0) + le32(static_cast<uint32_t>(chunks[i].size()));
        for (const std::string& r : chunks[i]) payload += le32(static_cast<uint32_t>(r.size())) + r;
        body += std::string(ids[i], 4) + le32(static_cast<uint32_t>(payload.size())) + payload;
        unpadded += 8 + static_cast<uint32_t>(payload.size());
        if ((payload.size() & 1) && i < 3) body += '\0';
    }
    return std::string("RES ") + le32(unpadded) + "DATA" + body;
}

// ---- values ----

inline std::string trim(const std::string& s) {
    const size_t a = s.find_first_not_of(" \t\r\n\v\f");
    if (a == std::string::npos) return {};
    return s.substr(a, s.find_last_not_of(" \t\r\n\v\f") - a + 1);
}
inline std::string upper(std::string s) {
    for (char& c : s)
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    return s;
}
inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

// res_tool's parse_int: decimal or 0x hex, a minus in front; false when it is not one.
inline bool parse_int(const std::string& text, long long& out) {
    std::string t = lower(trim(text));
    bool neg = false;
    if (!t.empty() && t[0] == '-') {
        neg = true;
        t.erase(0, 1);
    }
    if (!t.empty() && t[0] == '+') t.erase(0, 1);
    int base = 10;
    if (t.size() > 2 && t[0] == '0' && t[1] == 'x') {
        base = 16;
        t.erase(0, 2);
    }
    if (t.empty()) return false;
    long long v = 0;
    for (char c : t) {
        int d = c >= '0' && c <= '9' ? c - '0' : base == 16 && c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (d < 0) return false;
        v = v * base + d;
        if (v > 0x1ffffffffLL) v = 0x1ffffffffLL;   // too big anyway
    }
    out = neg ? -v : v;
    return true;
}

inline bool to_cp1251(const std::string& utf8, std::string& out) {
    if (utf8.empty()) {
        out.clear();
        return true;
    }
    const int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (n <= 0) return false;
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), &w[0], n);
    BOOL lossy = FALSE;
    const int m = WideCharToMultiByte(1251, WC_NO_BEST_FIT_CHARS, w.data(), n, nullptr, 0, nullptr, &lossy);
    if (m <= 0 || lossy) return false;
    out.assign(m, '\0');
    WideCharToMultiByte(1251, WC_NO_BEST_FIT_CHARS, w.data(), n, &out[0], m, nullptr, nullptr);
    return true;
}

// The bytes of a cell (`size` of them: 4, or 28 for kind b, 1 for p; any for t); false and `why` when the
// text is not a value of that kind.
inline bool cell_bytes(char kind, int size, const std::string& text, std::string& out, std::string& why) {
    long long v = 0;
    switch (kind) {
    case 't':
        if (!to_cp1251(text, out)) {
            why = "a letter the game's code page (1251) does not have";
            return false;
        }
        return true;
    case 'p':
        if (!parse_int(text, v)) {
            why = "not a number";
            return false;
        }
        if (v < 0 || v > 255) {
            why = "is a byte, 0-255";
            return false;
        }
        out.assign(1, static_cast<char>(v));
        return true;
    case 'b': {
        std::string hex;
        for (char c : text)
            if (c != ' ') hex += c;
        out.clear();
        if (hex.empty()) {
            out.assign(size, '\0');
            return true;
        }
        if (hex.size() % 2) {
            why = "not hex bytes";
            return false;
        }
        for (size_t i = 0; i < hex.size(); i += 2) {
            long long b = 0;
            if (!parse_int("0x" + hex.substr(i, 2), b)) {
                why = "not hex bytes";
                return false;
            }
            out += static_cast<char>(b);
        }
        if (static_cast<int>(out.size()) != size) {
            why = "needs " + std::to_string(size) + " bytes in hex";
            return false;
        }
        return true;
    }
    case 'f': {
        const std::string t = trim(text);
        if (lower(t).compare(0, 2, "0x") == 0) {
            if (!parse_int(t, v) || v < -0x80000000LL || v > 0xffffffffLL) {
                why = "not a number";
                return false;
            }
            out = le32(static_cast<uint32_t>(v));
            return true;
        }
        char* end = nullptr;
        const double d = t.empty() ? 0 : std::strtod(t.c_str(), &end);
        if (t.empty() || *end) {
            why = "not a number";
            return false;
        }
        if (std::isfinite(d) && std::fabs(d) > 3.4028235677973366e38) {
            why = "too big for a float";
            return false;
        }
        const float f = static_cast<float>(d);
        out.assign(reinterpret_cast<const char*>(&f), 4);
        return true;
    }
    case 'c': {
        const std::string t = upper(text);
        bool named = false;
        for (const ClassName& c : CLASSES)
            if (t == c.name) {
                v = c.value;
                named = true;
            }
        if (!named && !parse_int(text, v)) {
            why = "not a class (UNIT, OBJECT ...) nor a number";
            return false;
        }
        break;
    }
    default:
        if (!parse_int(text, v)) {
            why = "not a number";
            return false;
        }
    }
    if (v < -0x80000000LL || v > 0xffffffffLL) {
        why = "does not fit in 32 bits";
        return false;
    }
    out = le32(static_cast<uint32_t>(v));
    return true;
}

// res_tool's anim_index: an ANI_ name (with or without ANI_) or 0-16.
inline bool anim_index(const std::string& text, int& out) {
    std::string t = upper(trim(text));
    if (t.compare(0, 4, "ANI_") == 0) t.erase(0, 4);
    for (int i = 0; i < 17; ++i)
        if (t == ANIMATIONS[i]) {
            out = i;
            return true;
        }
    long long v;
    if (!parse_int(t, v) || t.find('x') != std::string::npos || v < 0 || v > 16) return false;
    out = static_cast<int>(v);
    return true;
}

// ---- files ----

inline bool read_file(const std::string& path, std::string& out) {
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) return false;
    out.clear();
    char buffer[65536];
    for (size_t n; (n = std::fread(buffer, 1, sizeof buffer, f)) > 0;) out.append(buffer, n);
    std::fclose(f);
    return true;
}
inline bool is_file(const std::string& path) {
    const DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

// A TSV of res_tool: the header's columns, then (line number, cells) - comments (#) and blank lines skipped.
struct Tsv {
    std::vector<std::string> columns;
    std::vector<std::pair<int, std::vector<std::string>>> rows;
};
inline bool read_tsv(const std::string& path, const std::string& shown, Tsv& tsv, std::string& why) {
    std::string text;
    if (!read_file(path, text)) {
        why = shown + ": cannot be read";
        return false;
    }
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    size_t a = 0;
    int number = 0;
    bool header = true;
    while (a <= text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        a = b + 1;
        ++number;
        while (!line.empty() && (line.back() == '\r' || line.back() == '\n')) line.pop_back();
        if (trim(line).empty() || line[0] == '#') {
            if (b == text.size()) break;
            continue;
        }
        std::vector<std::string> cells;
        size_t c = 0;
        for (;;) {
            const size_t t = line.find('\t', c);
            cells.push_back(line.substr(c, t == std::string::npos ? std::string::npos : t - c));
            if (t == std::string::npos) break;
            c = t + 1;
        }
        if (header) {
            tsv.columns = cells;
            header = false;
        } else {
            if (cells.size() > tsv.columns.size()) {
                why = shown + ":" + std::to_string(number) + ": " + std::to_string(cells.size()) + " cells, " +
                      std::to_string(tsv.columns.size()) + " columns";
                return false;
            }
            cells.resize(tsv.columns.size());
            tsv.rows.emplace_back(number, cells);
        }
        if (b == text.size()) break;
    }
    return true;
}

// The [mod] section of a mod.ini (UTF-8): keys in lower case.
inline std::map<std::string, std::string> read_mod_ini(const std::string& path) {
    std::map<std::string, std::string> out;
    std::string text, section;
    if (!read_file(path, text)) return out;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        const std::string line = trim(text.substr(a, b - a));
        a = b + 1;
        if (line.empty() || line[0] == ';' || line[0] == '#') continue;
        if (line[0] == '[') {
            std::string s = line;
            while (!s.empty() && (s.front() == '[' || s.front() == ' ')) s.erase(0, 1);
            while (!s.empty() && (s.back() == ']' || s.back() == ' ')) s.pop_back();
            section = lower(s);
            continue;
        }
        const size_t eq = line.find('=');
        if (eq != std::string::npos && section == "mod") out[lower(trim(line.substr(0, eq)))] = trim(line.substr(eq + 1));
    }
    return out;
}

// A mod folder's name: letters a-z, digits, - and _ (it goes into the game's file names).
inline bool good_folder_name(const std::string& n) {
    if (n.empty()) return false;
    for (char c : n)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    return true;
}

// The mods of a mods folder: its subfolders with a mod.ini, not those starting with . or _, by name.
inline std::vector<std::string> mod_folders(const std::string& mods_dir) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((mods_dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::string n = fd.cFileName;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n.empty() || n[0] == '.' || n[0] == '_') continue;
        if (is_file(mods_dir + "\\" + n + "\\mod.ini")) out.push_back(n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        const std::string la = lower(a), lb = lower(b);
        return la != lb ? la < lb : a < b;
    });
    return out;
}

// ---- applying ----

struct Owner {
    std::string mod;
    std::string bytes;
};
struct State {
    Res res;
    std::map<std::string, Owner> owners;   // "table|key|column" -> the mod that set it, with the value
    std::map<int, std::string> added;      // object types the mods added -> the mod
};

struct ModResult {
    std::string folder;
    std::string line;   // the report's line, after "<folder>: "
    bool applied = false;
    std::vector<int> objects;   // the object types it added
};

inline const Column* find_column(const Column* columns, size_t n, const std::string& name) {
    for (size_t i = 0; i < n; ++i)
        if (name == columns[i].name) return &columns[i];
    return nullptr;
}

// One mod applied to `st` (in place); false with `fail` set when it has an error or a conflict.
inline bool apply_mod(State& st, const std::string& folder, const std::string& name, int counts[4], Failure& fail,
                      std::vector<int>& new_objects) {
    const char* const TABLES[] = {"objects", "animations", "weapons", "sounds", "constants"};
    const size_t base_w = st.res.weapons.size(), base_s = st.res.sounds.size();
    int new_w = 0, new_s = 0, plus_w = 0, plus_s = 0, values = 0;
    counts[0] = counts[1] = counts[2] = counts[3] = 0;
    for (const char* table : TABLES) {
        const std::string t = table, file = t + ".tsv", path = folder + "\\" + file;
        if (!is_file(path)) continue;
        Tsv tsv;
        if (!read_tsv(path, file, tsv, fail.text)) return false;
        const Column* columns = t == "objects" ? OBJECT_COLUMNS : t == "animations" ? ANIM_COLUMNS : t == "weapons" ? WEAPON_COLUMNS
                              : t == "sounds" ? SOUND_COLUMNS : CONSTANT_COLUMNS;
        const size_t ncol = t == "objects" ? std::size(OBJECT_COLUMNS) : t == "animations" ? std::size(ANIM_COLUMNS)
                          : t == "weapons" ? std::size(WEAPON_COLUMNS) : t == "sounds" ? std::size(SOUND_COLUMNS) : 1;
        std::vector<std::string> keys = t == "objects" ? std::vector<std::string>{"nvid"}
                                      : t == "animations" ? std::vector<std::string>{"nvid", "anim"} : std::vector<std::string>{"index"};
        for (const std::string& c : tsv.columns) {
            const bool key = std::find(keys.begin(), keys.end(), c) != keys.end();
            if (!key && !find_column(columns, ncol, c)) {
                fail.text = file + ": no column " + c + " in " + t;
                return false;
            }
        }
        for (const std::string& k : keys)
            if (std::find(tsv.columns.begin(), tsv.columns.end(), k) == tsv.columns.end()) {
                fail.text = file + ": the key column " + k + " is missing";
                return false;
            }
        const auto col = [&](const std::vector<std::string>& cells, const std::string& c) -> const std::string& {
            return cells[std::find(tsv.columns.begin(), tsv.columns.end(), c) - tsv.columns.begin()];
        };
        for (const auto& [line, cells] : tsv.rows) {
            const std::string at = file + ":" + std::to_string(line);
            long long key = 0;
            int anim = 0;
            // the row it changes, or a new one
            Object* object = nullptr;
            std::string* weapon = nullptr;
            Sound* sound = nullptr;
            std::string key_text;
            if (t == "objects" || t == "animations") {
                if (!parse_int(col(cells, "nvid"), key)) {
                    fail.text = at + ": nvid " + col(cells, "nvid") + " is not a number";
                    return false;
                }
                if (t == "animations" && !anim_index(col(cells, "anim"), anim)) {
                    fail.text = at + ": animation is 0-16 or an ANI_ name";
                    return false;
                }
                const auto other = st.added.find(static_cast<int>(key));
                if (other != st.added.end() && other->second != name) {
                    fail.other = other->second;
                    fail.text = t == "objects" ? "both add object " + std::to_string(key) : "object " + std::to_string(key) + " is that mod's";
                    return false;
                }
                for (Object& ob : st.res.objects)
                    if (ob.nvid == key) object = &ob;
                if (!object) {
                    if (t == "animations") {
                        fail.text = at + ": no object " + std::to_string(key);
                        return false;
                    }
                    if (key < MOD_FIRST || key > MOD_LAST) {
                        fail.text = at + ": a new object takes a number from " + std::to_string(MOD_FIRST) + " to " +
                                    std::to_string(MOD_LAST) + ", not " + std::to_string(key);
                        return false;
                    }
                    Object ob;
                    ob.nvid = static_cast<int32_t>(key);
                    ob.fixed.assign(OBJ_FIXED, '\0');
                    st.res.objects.push_back(ob);
                    object = &st.res.objects.back();
                    st.added[static_cast<int>(key)] = name;
                    new_objects.push_back(static_cast<int>(key));
                    ++counts[0];
                }
                key_text = std::to_string(key) + (t == "animations" ? std::string("|") + ANIMATIONS[anim] : "");
            } else if (t == "weapons" || t == "sounds") {
                const std::string k = trim(col(cells, "index"));
                const size_t count = t == "weapons" ? st.res.weapons.size() : st.res.sounds.size();
                const size_t base = t == "weapons" ? base_w : base_s;
                int& added = t == "weapons" ? new_w : new_s;
                if (k.size() > 1 && k[0] == '+' && k.find_first_not_of("0123456789", 1) == std::string::npos) {
                    if (std::atoi(k.c_str() + 1) != added + 1) {
                        fail.text = at + ": new " + t + " are +1, +2 ... in order, not " + k;
                        return false;
                    }
                    key = static_cast<long long>(count);
                    if (t == "weapons") st.res.weapons.push_back(std::string(0x44, '\0'));
                    else st.res.sounds.push_back(Sound());
                    ++added;
                } else if (!parse_int(k, key) || key < 0 || key >= static_cast<long long>(count) || key >= static_cast<long long>(base)) {
                    fail.text = at + ": no " + t.substr(0, t.size() - 1) + " " + k + " in the game (a new one is +1, +2 ...)";
                    return false;
                }
                if (t == "weapons") weapon = &st.res.weapons[static_cast<size_t>(key)];
                else sound = &st.res.sounds[static_cast<size_t>(key)];
                key_text = std::to_string(key);
            } else {
                const size_t n = st.res.constants.size() / 4;
                if (!parse_int(col(cells, "index"), key) || key < 0 || key >= static_cast<long long>(n)) {
                    fail.text = at + ": no constant " + trim(col(cells, "index")) + " (0-" + std::to_string(n - 1) + ")";
                    return false;
                }
                key_text = std::to_string(key);
            }
            for (size_t ci = 0; ci < tsv.columns.size(); ++ci) {
                const std::string& c = tsv.columns[ci];
                if (std::find(keys.begin(), keys.end(), c) != keys.end() || cells[ci].empty()) continue;
                const Column* column = find_column(columns, ncol, c);
                std::string text = cells[ci];
                // +N: the mod's new weapon / sound
                const bool plus_column = (t == "objects" && c == "weaponIndex") || (t == "animations" && c == "sfx");
                const std::string tt = trim(text);
                if (plus_column && tt.size() > 1 && tt[0] == '+' && tt.find_first_not_of("0123456789", 1) == std::string::npos) {
                    const int n = std::atoi(tt.c_str() + 1);
                    if (n < 1) {
                        fail.text = at + ": " + c + " '" + cells[ci] + "': +N counts from +1";
                        return false;
                    }
                    if (c == "weaponIndex") plus_w = (std::max)(plus_w, n);
                    else plus_s = (std::max)(plus_s, n);
                    text = std::to_string((c == "weaponIndex" ? base_w : base_s) + n - 1);
                }
                if (column->kind == 't' && c != "name" && !text.empty()) {   // a file of the mod's own folder
                    std::string rel = text;
                    for (char& ch : rel)
                        if (ch == '/') ch = '\\';
                    if (is_file(folder + "\\" + rel)) {
                        const size_t slash = folder.find_last_of('\\');
                        text = "mods\\" + folder.substr(slash == std::string::npos ? 0 : slash + 1) + "\\" + rel;
                    }
                }
                std::string raw, why;
                if (!cell_bytes(column->kind, column->size, text, raw, why)) {
                    fail.text = at + ": " + c + " '" + cells[ci] + "': " + why;
                    return false;
                }
                const std::string okey = t + "|" + key_text + "|" + c;
                const auto owner = st.owners.find(okey);
                if (owner != st.owners.end() && owner->second.mod != name) {
                    if (owner->second.bytes != raw) {
                        fail.other = owner->second.mod;
                        std::string what = key_text;
                        std::replace(what.begin(), what.end(), '|', ' ');
                        fail.text = t + " " + what + " " + c;
                        return false;
                    }
                } else {
                    st.owners[okey] = {name, raw};
                }
                // into the record
                if (t == "objects") {
                    if (column->offset == -1) object->name = raw;
                    else if (column->offset == -2) object->image = raw;
                    else object->fixed.replace(column->offset, raw.size(), raw);
                } else if (t == "animations") {
                    object->fixed.replace(OBJ_ANIMS + (column->offset * 17 + anim) * 4, 4, raw);
                } else if (t == "weapons") {
                    weapon->replace(column->offset, 4, raw);
                } else if (t == "sounds") {
                    if (column->kind == 'p') sound->param = static_cast<uint8_t>(raw[0]);
                    else sound->files[column->offset] = raw;
                } else {
                    st.res.constants.replace(static_cast<size_t>(key) * 4, 4, raw);
                }
                ++values;
            }
        }
    }
    if (plus_w > new_w || plus_s > new_s) {
        const bool w = plus_w > new_w;
        fail.text = "+" + std::to_string(w ? plus_w : plus_s) + " names a new " + (w ? "weapon" : "sound") + " the mod does not add (" +
                    (w ? "weapons" : "sounds") + ".tsv adds " + std::to_string(w ? new_w : new_s) + ")";
        return false;
    }
    counts[1] = new_w;
    counts[2] = new_s;
    counts[3] = values;
    return true;
}

// Every mod of `mods_dir` on top of `res`: the report's results, one per mod folder; `res` holds the mods
// that applied.
inline std::vector<ModResult> apply_mods(Res& res, const std::string& mods_dir) {
    std::vector<ModResult> out;
    State st;
    st.res = res;
    for (const std::string& folder : mod_folders(mods_dir)) {
        ModResult r;
        r.folder = folder;
        const std::string path = mods_dir + "\\" + folder;
        const auto ini = read_mod_ini(path + "\\mod.ini");
        const auto enabled = ini.find("enabled");
        if (!good_folder_name(folder)) {
            r.line = "not loaded - the folder's name may have only letters a-z, digits, - and _";
        } else if (enabled != ini.end() && trim(enabled->second) == "0") {
            r.line = "off (enabled=0 in its mod.ini)";
        } else {
            State trial = st;
            Failure fail;
            int counts[4];
            if (!apply_mod(trial, path, folder, counts, fail, r.objects)) {
                r.objects.clear();
                r.line = fail.other.empty() ? "not loaded - " + fail.text : "not loaded - conflict with " + fail.other + ": " + fail.text;
            } else {
                st = std::move(trial);
                r.applied = true;
                r.line = "on - " + std::to_string(counts[0]) + " new objects, " + std::to_string(counts[1]) + " new weapons, " +
                         std::to_string(counts[2]) + " new sounds, " + std::to_string(counts[3]) + " values";
            }
        }
        out.push_back(r);
    }
    res = std::move(st.res);
    return out;
}

}  // namespace mods_merge
