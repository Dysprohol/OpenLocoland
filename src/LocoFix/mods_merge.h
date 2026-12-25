// The player's mods applied to objects.res (docs/dev/mods.md): the rule of tools/res_tool.py's `mods`
// command, in C++ for LocoFix (mods.cpp) and for tools/test_mods.cpp, which checks the two give the same
// bytes and the same report. Nothing of the game here - only the file's layout - so the test builds it
// alone.
//
// A mod is a folder of <game>\mods with a mod.ini or a mod.json (or of maps\<map>\mods, a mod the map brings along:
// mod_sources); its objects.tsv, animations.tsv, weapons.tsv,
// sounds.tsv and constants.tsv (UTF-8, res_tool's columns, only the rows and columns it changes) are
// applied in that order (with what RESTool's OBJ.ini, WEAP.ini, SFX.ini and CNST.ini give them, after each table's
// .tsv: read_restool, and then its JSON files, a thing each: read_json), the mods in the order of their folders' names, each after the mods its requires=
// names. A mod names what it adds (an object type, a weapon, a sound) and the merge numbers it: new object
// types get free numbers of POOL_FIRST..POOL_LAST, kept from one merge to the next in numbers.tsv, new
// weapons and sounds the next indices; a cell that refers to one takes a number (the game's), a name (the
// mod's own) or mod:name (a required mod's). imageFile and the sounds' files name a file of the mod's own
// folder when it has one there. A value another mod set differently is a conflict (unless that mod is in this one's
// requires=) - new things never are -;
// the later mod is not applied at all, nor is a mod with an error, nor a mod that needs one of those; the
// report says which and why.
#pragma once

#include <windows.h>

#include "mod_fields.h"
#include "maps_place.h"
#include "mod_json.h"
#include "update_version.h"
#include "vid_sizes.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mods_merge {

constexpr int POOL_FIRST = 1300, POOL_LAST = 2047;   // the numbers new object types get (World.vids ends at 0x7ff); as mods.h, res_tool.py
constexpr size_t OBJ_FIXED = 0x26c, OBJ_ANIMS = 0x74;
constexpr int SOUND_FILES = 8;

// The names of the engine's values and the tables' columns - CLASSES, SPRITE_TYPES, OBJECT_FLAGS, WEAPON_FLAGS, BEHAVES,
// ANIMATIONS, COLUMN_ALIASES, OBJECT_COLUMNS ..., REFERENCES - are mod_fields.h, made by tools/mod_fields.py from the one
// description res_tool.py reads too (docs/dev/mods.md "One description of the fields").
struct BitSet {
    char kind;
    const BitName* names;
    size_t count;
    const char* what;
};
const BitSet BIT_SETS[] = {{'u', SPRITE_TYPES, sizeof SPRITE_TYPES / sizeof *SPRITE_TYPES, "a sprite type"},
                           {'o', OBJECT_FLAGS, sizeof OBJECT_FLAGS / sizeof *OBJECT_FLAGS, "a flag"},
                           {'w', WEAPON_FLAGS, sizeof WEAPON_FLAGS / sizeof *WEAPON_FLAGS, "a flag"},
                           {'e', BEHAVES, sizeof BEHAVES / sizeof *BEHAVES, "a behaviour"},
                           {'r', CAR_ROLES, sizeof CAR_ROLES / sizeof *CAR_ROLES, "a role"},
                           {'d', BARS, sizeof BARS / sizeof *BARS, "a way to draw the bars"}};
inline const BitSet* bit_set(char kind) {
    for (const BitSet& b : BIT_SETS)
        if (b.kind == kind) return &b;
    return nullptr;
}

struct Object {
    int32_t nvid = 0;
    std::string name;    // CP1251
    std::string fixed;   // OBJ_FIXED bytes after the name
    std::string image;   // CP1251
    // the fields OpenLocoland keeps beside the record (OWN_FIELD columns: syncWithParent, price, carRole, nextGun ...), by column: the value's bytes,
    // only where a mod gave one; never written into objects.res (LocoFix reads them from the merge, mods.cpp)
    std::map<std::string, std::string> own;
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
    size_t apart = 0;   // the bytes of the pictures loaded apart for the mods' colours (591, 636, colour_lines), all mods
};

struct Failure {   // an error in a mod, or a conflict with another one (`other`)
    std::string text;
    std::string other;
};

// The kinds of a mod's mistakes that are only warnings: the mod is applied without the part the warning names, and its
// line in logs\mods.txt says so ("warning: ..."). Every other mistake leaves the whole mod out. The maintainer sorts
// them one kind at a time (2026-12-10: "an unknown column could give a warning; we will sort slowly what is a warning
// and what an error"): a kind moves by being put in or taken out of WARNINGS. res_tool.py WARNINGS is the same list.
enum class Slip {
    UnknownColumn,   // a table's column, a JSON thing's key, its animation's field or its palette block's key not known
};
constexpr Slip WARNINGS[] = {Slip::UnknownColumn};
inline bool warning_only(Slip slip) {
    for (Slip w : WARNINGS)
        if (w == slip) return true;
    return false;
}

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
        // by subtraction: a size near 4 GB would wrap a sum past the end on a 32-bit size_t (o + 20 <= data.size() above)
        if (flags != 0x80000000u || extra != 0 || size < 12 || size > data.size() - o - 8) {
            why = "unexpected chunks - a different version of objects.res?";
            return false;
        }
        const size_t end = o + 8 + size;
        std::vector<std::string> records;
        size_t r = o + 20;   // <= end, and stays so: each record is held to what is left
        for (uint32_t i = 0; i < count; ++i) {
            if (end - r < 4 || u32(data, r) > end - r - 4) {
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

// A type's colour (591, kind g; res_tool.py colour_bytes, the same words): one of COLOURS in any letters, or three levels
// of red, green and blue, -COLOUR_LEVEL to COLOUR_LEVEL; 4 bytes - the levels as signed bytes, then the colour's number
// from 1, 0 for the levels -, none for an empty cell. False and `why` when the text is neither.
inline bool colour_bytes(const std::string& text, std::string& out, std::string& why) {
    std::vector<std::string> words;
    std::string word;
    for (const char c : text + " ") {
        if (c == ' ' || c == '\t') {
            if (!word.empty()) words.push_back(word);
            word.clear();
        } else {
            word += c;
        }
    }
    out.clear();
    if (words.empty()) return true;
    std::string named;
    for (const std::string& w : words) named += (named.empty() ? "" : " ") + lower(w);
    for (size_t i = 0; i < std::size(COLOURS); ++i)
        if (named == COLOURS[i]) {
            out = std::string(3, '\0') + static_cast<char>(i + 1);
            return true;
        }
    long long level[3] = {};
    bool numbers = words.size() == 3;
    for (size_t i = 0; numbers && i < 3; ++i) numbers = parse_int(words[i], level[i]);
    if (!numbers) {
        std::string list;
        for (const char* c : COLOURS) list += (list.empty() ? "" : ", ") + std::string(c);
        why = "not a colour (" + list + ") nor three levels of red, green and blue (-40 -40 -40)";
        return false;
    }
    for (const long long v : level)
        if (v < -COLOUR_LEVEL || v > COLOUR_LEVEL) {
            why = "a level is -" + std::to_string(COLOUR_LEVEL) + " to " + std::to_string(COLOUR_LEVEL) + " (-40 -40 -40)";
            return false;
        }
    for (const long long v : level) out += static_cast<char>(v & 0xff);
    out += '\0';
    return true;
}

// The text colour_bytes reads back to `raw`: the colour's name, or the three levels.
inline std::string colour_text(const std::string& raw) {
    if (raw.size() != 4) return "";
    const unsigned char named = static_cast<unsigned char>(raw[3]);
    if (named) return named <= std::size(COLOURS) ? COLOURS[named - 1] : std::to_string(named);
    std::string out;
    for (size_t i = 0; i < 3; ++i) out += (i ? " " : "") + std::to_string(static_cast<int>(static_cast<signed char>(raw[i])));
    return out;
}

// A name of Windows' devices (con, nul, com1 ...), whatever follows its first dot: one part of a path that opens no
// file but a device. mods_zips.h name_part takes it too.
inline bool device_name(const std::string& part) {
    std::string stem = lower(part.substr(0, part.find('.')));
    while (!stem.empty() && stem.back() == ' ') stem.pop_back();
    static const char* const devices[] = {"con",  "prn",  "aux",  "nul",  "com0", "com1", "com2", "com3", "com4", "com5", "com6", "com7",
                                          "com8", "com9", "lpt0", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9",
                                          "conin$", "conout$", "clock$"};
    for (const char* d : devices)
        if (stem == d) return true;
    return false;
}

// A file a mod's cell names (621; res_tool.py file_path_problem, the same words): its path, read in the mod's folder
// (else the game's), may not leave them - nor name a drive, a stream or a device, nor a name Windows would change. Every
// part of it (between \ and /) is refused when it is empty (a \ or / at the start, or two together), only dots and
// spaces (. and ..), holds a ':', ends in a dot or a space, or is a device's name. Empty when it is a plain path.
inline std::string file_path_problem(const std::string& rel) {
    size_t a = 0;
    while (a <= rel.size()) {
        size_t b = rel.find_first_of("\\/", a);
        if (b == std::string::npos) b = rel.size();
        const std::string part = rel.substr(a, b - a);
        if (part.empty() || part.find_first_not_of(". ") == std::string::npos || part.find(':') != std::string::npos ||
            part.back() == '.' || part.back() == ' ' || device_name(part))
            return "a file's path stays in the mod's folder or the game's - no .. part, no :, no \\ or / at its start, no part ending in a dot or a space, no device name (CON, NUL, COM1 ...)";
        a = b + 1;
    }
    return "";
}

// The bytes of a cell (`size` of them: 4, or 28 for kind b, 1 for p; any for t); false and `why` when the
// text is not a value of that kind.
inline bool cell_bytes(char kind, int size, const std::string& text, std::string& out, std::string& why) {
    long long v = 0;
    switch (kind) {
    case 'g':
        return colour_bytes(text, out, why);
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
        const std::string t = upper(trim(text));
        bool named = false;
        for (const ClassName& c : CLASSES)
            if (t == upper(c.name)) {
                v = c.value;
                named = true;
            }
        if (!named && !parse_int(text, v)) {
            why = "not a class (";
            bool first = true;
            for (const ClassName& c : CLASSES)
                if (c.written) {
                    why += std::string(first ? "" : ", ") + c.name;
                    first = false;
                }
            why += ") nor a number";
            return false;
        }
        break;
    }
    case 'u':
    case 'o':
    case 'w':
    case 'e':
    case 'r':
    case 'd': {
        const BitSet& set = *bit_set(kind);
        if (parse_int(trim(text), v)) break;   // a number alone, as it is
        std::vector<std::string> parts;
        for (size_t a = 0;;) {
            const size_t bar = text.find_first_of("|+", a);   // RESTool joins with +
            parts.push_back(text.substr(a, bar == std::string::npos ? std::string::npos : bar - a));
            if (bar == std::string::npos) break;
            a = bar + 1;
        }
        unsigned long long bits = 0;
        bool alone = false;
        for (const std::string& part : parts) {
            const std::string p = trim(part);
            const std::string u = upper(p);
            bool named = false;
            for (size_t i = 0; i < set.count; ++i)
                if (u == upper(set.names[i].name)) {
                    bits |= set.names[i].bit;
                    named = true;
                }
            if (named) continue;
            long long n = 0;
            if (!parse_int(p, n)) {
                why = "'" + p + "' is not " + set.what + " (";
                bool first = true;
                for (size_t i = 0; i < set.count; ++i)
                    if (set.names[i].written) {
                        why += std::string(first ? "" : ", ") + set.names[i].name;
                        first = false;
                    }
                why += ") nor a number";
                return false;
            }
            if (parts.size() == 1) {
                v = n;
                alone = true;
                break;
            }
            if (n < -0x80000000LL || n > 0xffffffffLL) {
                why = "does not fit in 32 bits";
                return false;
            }
            bits |= static_cast<uint32_t>(n);
        }
        if (!alone) v = static_cast<long long>(bits);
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
    for (const AnimationAlias& a : ANIMATION_ALIASES)   // export.lgc's other names of the same animations
        if (t == a.name) {
            out = a.value;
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
// A file's size without reading it; false when it is no file.
inline bool file_size(const std::string& path, size_t& size) {
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &d) || (d.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) return false;
    size = static_cast<size_t>((static_cast<unsigned long long>(d.nFileSizeHigh) << 32) | d.nFileSizeLow);
    return true;
}

// A TSV of res_tool: the header's columns, then (line number, cells) - comments (#) and blank lines skipped.
struct Tsv {
    std::vector<std::string> columns;
    std::vector<std::pair<int, std::vector<std::string>>> rows;
    // What one of RESTool's files gives a table (read_restool): the file's name, and for each row each cell's line and
    // field in that file (0 and "" for a cell the record does not give). Both empty for a .tsv.
    std::string file;
    std::vector<std::vector<std::pair<int, std::string>>> given;
    // What a JSON file gives a table (read_json): for each row each cell's path in the file ("linkNvid.maxHp"; "" for a
    // cell it does not give), the key's the thing's own path ("" for the file's thing). Empty for a .tsv; the rows'
    // lines are 0.
    std::vector<std::vector<std::string>> labels;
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

inline bool good_id(const std::string& n);   // below
constexpr int JSON_FORMAT = 1;                // the JSON files' format this reader knows (res_tool.py JSON_FORMAT)

// A JSON number that is a whole number (res_tool.py json_count).
inline bool json_count(const mod_json::Value& v, long long& out) {
    return v.kind == mod_json::Value::Number && v.text.find_first_of("xX") == std::string::npos && parse_int(v.text, out);
}

// A file's "format": 1 (res_tool.py check_format); false and `why` for none, one that is not a whole number, or one this
// reader does not know.
inline bool check_format(const mod_json::Value& top, const std::string& shown, std::string& why) {
    const mod_json::Value* v = top.get("format");
    long long n = 0;
    if (!v) why = shown + ": format: missing - every file says \"format\": " + std::to_string(JSON_FORMAT);
    else if (!json_count(*v, n)) why = shown + ": format: " + mod_json::what(*v) + " where a whole number is expected";
    else if (n > JSON_FORMAT)
        why = shown + ": format " + std::to_string(n) + ": this OpenLocoland reads format " + std::to_string(JSON_FORMAT) +
              " - the mod needs a newer one";
    else if (n < 1) why = shown + ": format " + std::to_string(n) + ": not a format (the first is 1)";
    return why.empty();
}

// A mod's manifest: mod.json, or mod.ini (res_tool.py manifest_of). `keys` as read_mod_ini gives them (name, version,
// author, description, requires - a comma list of ids -, optional and incompatible - the same -, enabled - "0" for a mod
// switched off -, openlocoland); `why` the mistake of a mod.json (or of having both, or of a version asked for that is
// not one), which leaves the mod out.
struct Manifest {
    std::map<std::string, std::string> keys;
    std::string file = "mod.ini";
    std::vector<std::string> order;   // mod.json's "order": the objects\ files read first, in that order
    std::vector<std::string> notes;   // what it keeps for later (categories), for the report
    std::vector<std::string> scripts; // mod.json's "scripts": its scripts\ files in the order to join them (mod_scripts.h)
    bool has_scripts = false;         // ... given
    std::map<std::string, std::string> minimum;   // a mod of requires= / depends -> the oldest version it takes ("1.2")
};

// The first OpenLocoland that reads mod.json's "everyMap" (a mod whose script runs on every map, mods_scripts.cpp): an
// older one refuses a mod.json with a key it does not know, saying only "no such key" - whatever "openlocoland" asks:
// v0.2.15-beta.4 reads every key before it looks at the version asked for (checked on the released beta.4, 2026-12-22).
// A mod that has it should still ask for this one ("openlocoland"), so that it says what it needs, and the report warns
// when it does not. The next tag after the version that brought the key
// (written by hand: a build calls itself by the tag before it, git describe).
constexpr const char* EVERY_MAP_SINCE = "0.2.15-beta.5";
inline update_version::Version asked_release(const std::string& asked);   // below: a version mod.json's "openlocoland" asks for

// One mod of a list as depends / requires= writes it: "glow-lib" or "glow-lib >= 1.2" (that version or newer). False
// with `why` when it is neither.
inline bool mod_entry(const std::string& entry, std::string& id, std::string& version, std::string& why) {
    const size_t at = entry.find(">=");
    id = trim(entry.substr(0, at));
    version = at == std::string::npos ? std::string() : trim(entry.substr(at + 2));
    if (!good_folder_name(id)) {
        why = "'" + entry + "' is not a mod's id (letters a-z, digits, - and _), with \">= 1.2\" after it for the oldest version it takes";
        return false;
    }
    bool digits = at == std::string::npos || (!version.empty() && std::isdigit(static_cast<unsigned char>(version[0])));
    for (char c : version) digits = digits && (std::isdigit(static_cast<unsigned char>(c)) || c == '.');
    if (!digits) {
        why = "'" + entry + "': a version is numbers with dots (1.2)";
        return false;
    }
    return true;
}

// requires= as mod_entry reads each: the ids into keys["requires"], the versions into minimum.
inline bool read_requires(Manifest& m, const std::string& shown, std::string& why) {
    const auto r = m.keys.find("requires");
    if (r == m.keys.end()) return true;
    std::string joined;
    size_t a = 0;
    while (a <= r->second.size()) {
        size_t b = r->second.find(',', a);
        if (b == std::string::npos) b = r->second.size();
        const std::string entry = trim(r->second.substr(a, b - a));
        a = b + 1;
        if (entry.empty()) continue;
        std::string id, version;
        if (entry.find(">=") != std::string::npos && !mod_entry(entry, id, version, why)) {
            why = shown + ": " + why;
            return false;
        }
        if (entry.find(">=") == std::string::npos) id = entry;   // a plain name as before: a missing mod says the rest
        if (!version.empty()) m.minimum[id] = version;
        joined += (joined.empty() ? "" : ", ") + id;
    }
    r->second = joined;
    return true;
}

inline Manifest read_manifest(const std::string& folder, std::string& why) {
    Manifest m;
    why.clear();
    const std::string json_path = folder + "\\mod.json", ini_path = folder + "\\mod.ini";
    if (!is_file(json_path)) {
        if (is_file(ini_path)) {
            m.keys = read_mod_ini(ini_path);
            read_requires(m, "mod.ini: requires", why);
        }
        return m;
    }
    m.file = "mod.json";
    if (is_file(ini_path)) {
        why = "mod.ini and mod.json both - a mod has one or the other";
        return m;
    }
    std::string data;
    mod_json::Value top;
    if (!read_file(json_path, data)) data.clear();
    if (!mod_json::read(data, "mod.json", top, why)) return m;
    if (top.kind != mod_json::Value::Object) {
        why = "mod.json: the file holds " + mod_json::what(top) + ", not an object { }";
        return m;
    }
    if (!check_format(top, "mod.json", why)) return m;
    const size_t slash = folder.find_last_of("\\/");
    const std::string id = slash == std::string::npos ? folder : folder.substr(slash + 1);
    std::vector<std::string> seen;
    for (const auto& [key, value] : top.members) {
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
            why = "mod.json: " + key + ": given twice";
            return m;
        }
        seen.push_back(key);
        if (key == "format" || key == "$schema" || key == "note" || key.compare(0, 2, "x-") == 0) continue;
        if (key == "id" || key == "name" || key == "version" || key == "author" || key == "description" || key == "openlocoland") {
            if (value.kind != mod_json::Value::String) {
                why = "mod.json: " + key + ": " + mod_json::what(value) + " where a text is expected";
                return m;
            }
            if (key == "id" && value.text != id) {
                why = "mod.json: id '" + value.text + "': a mod's id is its folder's name (" + id + ")";
                return m;
            }
            if (key != "id") m.keys[key] = trim(value.text);
        } else if (key == "depends" || key == "order" || key == "optional" || key == "incompatible") {
            bool list = value.kind == mod_json::Value::Array;
            for (const mod_json::Value& v : value.items) list = list && v.kind == mod_json::Value::String;
            if (!list) {
                why = "mod.json: " + key + ": a list of texts is expected ([\"a\", \"b\"])";
                return m;
            }
            std::string joined;
            for (const mod_json::Value& v : value.items) {
                std::string entry = v.text;
                if (key == "depends") {
                    std::string version;
                    if (!mod_entry(v.text, entry, version, why)) {
                        why = "mod.json: depends: " + why;
                        return m;
                    }
                    if (!version.empty()) m.minimum[entry] = version;
                } else if (key == "order" ? !good_id(v.text) : !good_folder_name(v.text)) {
                    why = "mod.json: " + key + ": '" + v.text + "' is not " +
                          (key == "order" ? "a thing's name" : "a mod's id (letters a-z, digits, - and _)");
                    return m;
                }
                joined += (joined.empty() ? "" : ", ") + entry;
                if (key == "order") m.order.push_back(v.text);
            }
            if (key == "depends") m.keys["requires"] = joined;
            if (key == "optional" || key == "incompatible") m.keys[key] = joined;
        } else if (key == "enabled") {
            if (value.kind != mod_json::Value::True && value.kind != mod_json::Value::False) {
                why = "mod.json: enabled: " + mod_json::what(value) + " where true or false is expected";
                return m;
            }
            m.keys["enabled"] = value.kind == mod_json::Value::True ? "1" : "0";
        } else if (key == "everyMap") {   // its script runs on every map, not only on those that use the mod
            if (value.kind != mod_json::Value::True && value.kind != mod_json::Value::False) {
                why = "mod.json: everyMap: " + mod_json::what(value) + " where true or false is expected";
                return m;
            }
            m.keys["everymap"] = value.kind == mod_json::Value::True ? "1" : "0";
        } else if (key == "scripts") {
            bool list = value.kind == mod_json::Value::Array;
            for (const mod_json::Value& v : value.items) list = list && v.kind == mod_json::Value::String;
            if (!list) {
                why = "mod.json: scripts: a list of texts is expected ([\"helpers.lgc\", \"lights.lgc\"])";
                return m;
            }
            for (const mod_json::Value& v : value.items) {
                if (v.text.size() < 5 || lower(v.text.substr(v.text.size() - 4)) != ".lgc" || v.text.find_first_of("\\/:") != std::string::npos ||
                    !file_path_problem(v.text).empty()) {   // a device's name (con.lgc) is no file either (621)
                    why = "mod.json: scripts: '" + v.text + "' is not the name of a file of its scripts folder (name.lgc)";
                    return m;
                }
                m.scripts.push_back(v.text);
            }
            m.has_scripts = true;
        } else if (key == "categories") {
            m.notes.push_back("mod.json: categories: the palette's categories are not supported yet - the rest of the mod loads");
        } else {
            why = "mod.json: " + key + ": no such key in a mod.json (format, id, name, version, author, description, openlocoland, "
                  "depends, optional, incompatible, enabled, order, scripts, everyMap, note)";
            return m;
        }
    }
    return m;
}

// The subfolders of a folder, not those starting with . or _, by name (case ignored first).
inline std::vector<std::string> mod_folders_any(const std::string& dir) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::string n = fd.cFileName;
        if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && !n.empty() && n[0] != '.' && n[0] != '_') out.push_back(n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        const std::string la = lower(a), lb = lower(b);
        return la != lb ? la < lb : a < b;
    });
    return out;
}

// The mods of a mods folder: its subfolders with a mod.ini or a mod.json, not those starting with . or _, by name.
inline std::vector<std::string> mod_folders(const std::string& mods_dir) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((mods_dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::string n = fd.cFileName;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || n.empty() || n[0] == '.' || n[0] == '_') continue;
        if (is_file(mods_dir + "\\" + n + "\\mod.ini") || is_file(mods_dir + "\\" + n + "\\mod.json")) out.push_back(n);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        const std::string la = lower(a), lb = lower(b);
        return la != lb ? la < lb : a < b;
    });
    return out;
}

// A mod to apply: its id (the folder's name), its folder, the folder as a game path (what a picture of its own is
// named by in objects.res: mods\<id>, maps\<map>\mods\<id>), and the map it came with ("" for one of mods\).
struct ModSource {
    std::string id, path, rel, map;
};

// mod.ini's version= as numbers: "1.10" -> {1, 10}; a part's leading digits, 0 without.
inline std::vector<long long> version_of(const std::string& v) {
    std::vector<long long> out;
    size_t a = 0;
    while (a <= v.size()) {
        size_t b = v.find('.', a);
        if (b == std::string::npos) b = v.size();
        long long n = 0;
        for (size_t i = a; i < b && i - a < 9 && std::isdigit(static_cast<unsigned char>(v[i])); ++i) n = n * 10 + (v[i] - '0');
        out.push_back(n);
        a = b + 1;
    }
    while (out.size() > 1 && out.back() == 0) out.pop_back();
    return out;
}

// The map folders of a maps folder, relative to it: every <map> that holds <map>.map, then the maps of the players'
// campaigns - custom_story\<campaign>\<map>, and <campaign>\<map> of a campaign at the old place (a folder with a
// campaign.ini; docs/dev/formats.md "Campaigns") - each holding <map>.map. In that order, each part by name.
// The players' maps' own folder custom_maps\<map> (docs/dev/maps-folders.md) first, by each map's name - the name is
// its address (maps_place.h); a map of the same name at the old place is not listed again.
inline std::vector<std::string> map_folders(const std::string& maps_dir) {
    std::vector<std::string> out, campaigns;
    const std::string custom = maps_dir + "\\" + maps_place::CUSTOM;
    for (const std::string& map : mod_folders_any(custom))
        if (!maps_place::game_name(map) && is_file(custom + "\\" + map + "\\" + map + ".map")) out.push_back(map);
    const size_t moved = out.size();
    for (const std::string& map : mod_folders_any(maps_dir)) {
        bool listed = maps_place::reserved(map) && lower(map) != "custom_story";
        for (size_t i = 0; i < moved && !listed; ++i) listed = lower(out[i]) == lower(map);
        if (listed) continue;
        if (is_file(maps_dir + "\\" + map + "\\" + map + ".map")) {
            out.push_back(map);
        } else if (lower(map) == "custom_story") {
            for (const std::string& c : mod_folders_any(maps_dir + "\\" + map))
                if (is_file(maps_dir + "\\" + map + "\\" + c + "\\campaign.ini")) campaigns.push_back(map + "\\" + c);
        } else if (is_file(maps_dir + "\\" + map + "\\campaign.ini")) {
            campaigns.push_back(map);
        }
    }
    std::sort(campaigns.begin(), campaigns.end(), [](const std::string& a, const std::string& b) {
        const bool na = lower(a).compare(0, 13, "custom_story\\") == 0, nb = lower(b).compare(0, 13, "custom_story\\") == 0;
        return na != nb ? na : lower(a) != lower(b) ? lower(a) < lower(b) : a < b;
    });
    for (const std::string& c : campaigns)
        for (const std::string& map : mod_folders_any(maps_dir + "\\" + c))
            if (is_file(maps_dir + "\\" + c + "\\" + map + "\\" + map + ".map")) out.push_back(c + "\\" + map);
    return out;
}

// The folder on disk of a map of map_folders: maps_dir\custom_maps\<map> when it lies there, else maps_dir\<map>.
inline std::string map_disk_folder(const std::string& maps_dir, const std::string& map) {
    const std::string custom = maps_dir + "\\" + maps_place::CUSTOM + "\\" + map;
    if (map.find('\\') == std::string::npos && !maps_place::game_name(map) && is_file(custom + "\\" + map + ".map"))
        return custom;
    return maps_dir + "\\" + map;
}

// The mods to apply: those of `mods_dir` and those that maps bring along - maps_dir\<map>\mods\<id>\, the same layout,
// for every map folder of map_folders (none when maps_dir is empty; with mods_dir empty, only the maps'). One copy of each id: the newest version=,
// the one of mods\ when they are as new, else the first map's; `notes` says which copies were left and why. In the
// order of their ids, as mod_folders orders them.
inline std::vector<ModSource> mod_sources(const std::string& mods_dir, const std::string& maps_dir, std::vector<std::string>& notes) {
    std::vector<ModSource> all;
    if (!mods_dir.empty())   // none of the mods folder: only the maps' (the launcher's box Mods not ticked)
        for (const std::string& id : mod_folders(mods_dir)) all.push_back({id, mods_dir + "\\" + id, "mods\\" + id, ""});
    if (!maps_dir.empty())
        for (const std::string& map : map_folders(maps_dir))
            for (const std::string& id : mod_folders(map_disk_folder(maps_dir, map) + "\\mods"))
                all.push_back({id, map_disk_folder(maps_dir, map) + "\\mods\\" + id, "maps\\" + map + "\\mods\\" + id, map});
    std::vector<ModSource> out;
    for (const ModSource& m : all) {
        size_t k = 0;
        while (k < out.size() && lower(out[k].id) != lower(m.id)) ++k;
        if (k == out.size()) {
            out.push_back(m);
            continue;
        }
        std::string ignored;
        const auto ini_a = read_manifest(out[k].path, ignored).keys, ini_b = read_manifest(m.path, ignored).keys;
        const auto va = ini_a.find("version"), vb = ini_b.find("version");
        const std::string a = va != ini_a.end() ? trim(va->second) : "", b = vb != ini_b.end() ? trim(vb->second) : "";
        const auto where = [](const ModSource& s) { return s.map.empty() ? std::string("the one of mods\\") : "the one with the map " + s.map; };
        const auto copy = [](const ModSource& s) { return s.map.empty() ? std::string("its copy in mods\\") : "its copy with the map " + s.map; };
        const bool newer = version_of(b) > version_of(a);
        const ModSource& kept = newer ? m : out[k];
        const ModSource& left = newer ? out[k] : m;
        notes.push_back(kept.id + ": " + copy(left) + " is not used - " + where(kept) + " is" +
                        (a == b ? " (the same version" + (a.empty() ? std::string("") : " " + a) + ")"
                                : " (version " + (newer ? b : a) + ", that one " + (newer ? a : b) + ")"));
        if (newer) out[k] = m;
    }
    std::sort(out.begin(), out.end(), [](const ModSource& x, const ModSource& y) {
        const std::string lx = lower(x.id), ly = lower(y.id);
        return lx != ly ? lx < ly : x.id < y.id;
    });
    return out;
}

// ---- RESTool's text files ----
// RESTool, another modding tool for these files, writes objects.res as OBJ.ini, WEAP.ini, SFX.ini and CNST.ini in its
// "gen0" layout, which is Locoland's (code page 1251; a record's Field=value lines after a ;------------------------- line,
// in WEAP.ini and SFX.ini with the record's number after the dashes). A mod may hold those files instead of its tables,
// or beside them: read_restool turns them into rows of our tables, as res_tool.py's rt_records and rt_tables do, rule
// for rule (docs/dev/mods.md "RESTool's files").

struct RtField {
    const char* name;
    int count;                // its values: 1-4, or 17 (one per animation, in the animations' column)
    const char* columns[4];   // ours; none for ForMoveUpDownZ, LifeTime and Reserved, the parts of unknown_54
};
const RtField RT_OBJ[] = {{"NVid", 1, {"nvid"}}, {"Name", 1, {"name"}}, {"SpriteType", 1, {"spriteType"}},
                          {"SpriteClass", 1, {"spriteClass"}}, {"Property", 1, {"flags"}}, {"MoveMask", 1, {"moveMask"}},
                          {"SizeXYZ", 3, {"sizeX", "sizeY", "sizeZ"}}, {"MaxHP", 1, {"maxHp"}}, {"MaxSpeed", 1, {"speed"}},
                          {"MaxZSpeed", 1, {"speedZ"}}, {"Acceleration", 2, {"acceleration", "deceleration"}},
                          {"RotationPeriod", 1, {"rotateTime"}}, {"NWeapon", 1, {"weaponIndex"}}, {"DeathRange", 1, {"damageRadius"}},
                          {"DeathDamage", 1, {"damage"}}, {"LinkCoor", 3, {"linkOffsetX", "linkOffsetY", "linkOffsetZ"}},
                          {"LinkVid", 1, {"linkNvid"}}, {"TopZ", 1, {"altitude"}}, {"ForMoveUpDownZ", 2, {}}, {"LifeTime", 1, {}},
                          {"Reserved", 1, {}}, {"NoDir", 1, {"nDir"}}, {"NoFrame", 17, {"frames"}}, {"SFX", 17, {"sfx"}},
                          {"ChildX", 17, {"childForward"}}, {"ChildY", 17, {"childSide"}}, {"ChildZ", 17, {"childZ"}},
                          {"ChildVid", 17, {"childNvid"}}, {"NoChild", 17, {"childCount"}},
                          {"GammaRGBA", 4, {"gammaR", "gammaG", "gammaB", "gammaA"}}, {"ScaleXYZ", 3, {"scaleX", "scaleY", "scaleZ"}},
                          {"VidName", 1, {"imageFile"}}};
// unknown_54's parts: where in it, the kind, how many values
struct RtPart {
    const char* name;
    int at;
    char kind;
    int size;
    int count;
};
const RtPart RT_UNKNOWN_54[] = {{"ForMoveUpDownZ", 0, 'f', 4, 2}, {"LifeTime", 8, 'i', 4, 1}, {"Reserved", 12, 'b', 16, 1}};
// WEAP.ini's fields by PLACE: from MaxAmmo on, RESTool's names sit one place off for Locoland (docs/MODDING-constants.md),
// so its MaxAmmo is our lifeTime ... and its Period our unknown_40, a float RESTool shows as the whole number of its bits.
const RtField RT_WEAP[] = {{"SpriteType", 1, {"kind"}}, {"Property", 1, {"flags"}}, {"Length", 1, {"length"}}, {"Weight", 1, {"mass"}},
                           {"Power", 1, {"power"}}, {"DetectRange", 1, {"detectRange"}}, {"BattleRange", 1, {"battleRange"}},
                           {"WeaponAim", 1, {"aim"}}, {"ReloadTime", 1, {"reloadTime"}}, {"BuildTime", 1, {"buildTime"}},
                           {"MaxAmmo", 1, {"lifeTime"}}, {"Icon", 1, {"ammo"}}, {"DefaultArmy", 1, {"army"}},
                           {"DefaultBehave", 1, {"behave"}}, {"EnemyRating", 1, {"iconFrame"}}, {"DeadZone", 1, {"priority"}},
                           {"Period", 1, {"unknown_40"}}};
const char* const RT_CONSTANTS[] = {"MaxScrollSpeedX", "MaxScrollSpeedY", "Gravitation", "Gravitation2", "RepairSpeed", "AmmoReloadTime",
                                    "RailRepairSpeed", "MasterRepairSpeed", "PatrolRadius", "DepoMillisecondsInSecond", "DebugMode",
                                    "DepoAutoRepairTimeInSeconds", "MasterAutoRepairTimeInSeconds", "MouseTipsTime",
                                    "DepoAutoAddHpPerSecond", "MasterAutoAddHpPerSecond", "FortCannonsAutoAddHpPerSecond",
                                    "RepairSettingMineTime", "RepairDestroyingMineTime", "DirijbanAmmoReloadTime", "SelectUnitGamma",
                                    "AttackUnitGamma", "LightedUnitGamma", "NukeForBirth", "SafeClashSpeed", "MessageStartDelay"};
constexpr const char* RT_DASHES = ";-------------------------";

// A cp1251 text in UTF-8, as the tables' cells are.
inline std::string from_cp1251(const std::string& s) {
    if (s.empty()) return {};
    const int n = MultiByteToWideChar(1251, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(n, L'\0');
    MultiByteToWideChar(1251, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    const int m = WideCharToMultiByte(CP_UTF8, 0, w.data(), n, nullptr, 0, nullptr, nullptr);
    std::string out(m > 0 ? m : 0, '\0');
    if (m > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), n, &out[0], m, nullptr, nullptr);
    return out;
}

// The values of an array: the parts between spaces and tabs.
inline std::vector<std::string> rt_split(const std::string& text) {
    std::vector<std::string> out;
    std::string part;
    for (char ch : text) {
        if (std::strchr(" \t\r\n\v\f", ch) && ch) {
            if (!part.empty()) out.push_back(part);
            part.clear();
        } else {
            part += ch;
        }
    }
    if (!part.empty()) out.push_back(part);
    return out;
}

struct RtValue {
    std::string field;
    int line;
    std::string value;
};
struct RtRecord {
    int line;           // its ;------------------------- line
    std::string key;    // the text after the dashes
    std::vector<RtValue> values;
};

// The records of one of RESTool's files (res_tool.py's rt_records): blank lines, comments (;), the section line ([)
// and the layout's lines (const, DWORD ...) skipped, any other line a Field=value of a field of that file, once a
// record; CNST.ini one record of all its lines. Code page 1251, or UTF-8 after its BOM. False and `why` naming the
// file and the line.
inline bool rt_records(const std::string& file, const std::string& data, std::vector<RtRecord>& records, std::string& why) {
    std::string text;
    if (data.compare(0, 3, "\xEF\xBB\xBF") == 0) {
        text = data.substr(3);
    } else {
        const size_t bad = data.find('\x98');
        if (bad != std::string::npos) {
            why = file + ":" + std::to_string(std::count(data.begin(), data.begin() + static_cast<long>(bad), '\n') + 1) +
                  ": a byte (0x98) that code page 1251 does not have";
            return false;
        }
        text = from_cp1251(data);
    }
    std::vector<std::string> fields;
    if (file == "OBJ.ini")
        for (const RtField& f : RT_OBJ) fields.push_back(f.name);
    else if (file == "WEAP.ini")
        for (const RtField& f : RT_WEAP) fields.push_back(f.name);
    else if (file == "SFX.ini")
        fields = {"Priority", "Wave"};
    else
        fields.assign(std::begin(RT_CONSTANTS), std::end(RT_CONSTANTS));
    const bool constants = file == "CNST.ini";
    bool current = false;
    int number = 0;
    for (size_t a = 0; a <= text.size();) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        a = b + 1;
        ++number;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string t = trim(line);
        const std::string word = t.substr(0, t.find_first_of(" \t\r\n\v\f"));
        if (t.empty() || (t.compare(0, 2, ";-") == 0 && constants)) {
        } else if (t.compare(0, 2, ";-") == 0) {
            std::string key = t.substr(1);
            key.erase(0, key.find_first_not_of('-'));
            records.push_back({number, trim(key), {}});
            current = true;
        } else if (t[0] == ';' || t[0] == '[' || word == "const" || word == "DWORD" || word == "FLOAT" || word == "STRING" ||
                   word == "CHAR" || word == "BYTE") {
        } else {
            const size_t eq = line.find('=');
            if (eq == std::string::npos) {
                why = file + ":" + std::to_string(number) + ": not a Field=value line";
                return false;
            }
            const std::string field = trim(line.substr(0, eq));
            if (std::find(fields.begin(), fields.end(), field) == fields.end()) {
                why = file + ":" + std::to_string(number) + ": " + field + " is not a field of " + file;
                return false;
            }
            if (!current) {
                if (!constants) {
                    why = file + ":" + std::to_string(number) + ": " + field + "= before the first record's " + RT_DASHES + " line";
                    return false;
                }
                records.push_back({number, "", {}});
                current = true;
            }
            for (const RtValue& v : records.back().values)
                if (v.field == field) {
                    why = file + ":" + std::to_string(number) + ": " + field + " twice in one record";
                    return false;
                }
            records.back().values.push_back({field, number, line.substr(eq + 1)});
        }
        if (b == text.size()) break;
    }
    return true;
}

// A table's columns in res_tool.py's order (its COLUMNS), which a RESTool row's cells follow.
inline std::vector<std::string> rt_columns(const std::string& table) {
    std::vector<std::string> out;
    if (table == "objects") {
        out = {"nvid", "name"};
        for (const Column& c : OBJECT_COLUMNS)
            if (c.offset >= 0) out.push_back(c.name);
        out.push_back("imageFile");
        for (const Column& c : OBJECT_COLUMNS)
            if (c.offset == OWN_FIELD) out.push_back(c.name);
    } else if (table == "animations") {
        out = {"nvid", "anim"};
        for (const Column& c : ANIM_COLUMNS) out.push_back(c.name);
    } else if (table == "weapons") {
        out = {"index"};
        for (const Column& c : WEAPON_COLUMNS) out.push_back(c.name);
    } else if (table == "sounds") {
        out = {"index"};
        for (const Column& c : SOUND_COLUMNS) out.push_back(c.name);
    } else {
        out = {"index", "value"};
    }
    return out;
}

// What RESTool's files in a mod's folder give our tables (res_tool.py's rt_tables): a table each, in the order OBJ.ini
// (objects, then animations), WEAP.ini, SFX.ini, CNST.ini - a row per record (and an animations row for each animation
// its 17-value fields give), the cells in our columns' text, `given` naming the line and field of each cell the record
// gives (an empty value gives none: it leaves the value as it is). False and `why` naming the file, line and field.
inline bool read_restool(const std::string& folder, std::vector<std::pair<std::string, Tsv>>& out, std::string& why) {
    const char* const files[][2] = {{"objects", "OBJ.ini"}, {"weapons", "WEAP.ini"}, {"sounds", "SFX.ini"}, {"constants", "CNST.ini"}};
    for (const auto& ft : files) {
        const std::string table = ft[0], file = ft[1], path = folder + "\\" + file;
        if (!is_file(path)) continue;
        std::string data;
        if (!read_file(path, data)) {
            why = file + ": cannot be read";
            return false;
        }
        std::vector<RtRecord> records;
        if (!rt_records(file, data, records, why)) return false;
        Tsv tsv, anims;
        tsv.file = anims.file = file;
        tsv.columns = rt_columns(table);
        anims.columns = rt_columns("animations");
        const auto col = [](const Tsv& t, const std::string& c) {
            return static_cast<size_t>(std::find(t.columns.begin(), t.columns.end(), c) - t.columns.begin());
        };
        const auto add_row = [](Tsv& t, int line) {
            t.rows.emplace_back(line, std::vector<std::string>(t.columns.size()));
            t.given.emplace_back(t.columns.size(), std::make_pair(0, std::string()));
        };
        const auto set = [&col](Tsv& t, const std::string& c, const std::string& text, int line, const std::string& field) {
            const size_t i = col(t, c);
            t.rows.back().second[i] = text;
            t.given.back()[i] = {line, field};
        };
        for (const RtRecord& r : records) {
            const auto got = [&r](const std::string& field) -> const RtValue* {
                for (const RtValue& v : r.values)
                    if (v.field == field) return &v;
                return nullptr;
            };
            if (table == "objects") {
                if (r.values.empty()) continue;
                const RtValue* nvid = got("NVid");
                if (!nvid) {
                    why = file + ":" + std::to_string(r.line) + ": a record without NVid=";
                    return false;
                }
                add_row(tsv, nvid->line);
                tsv.rows.back().second[col(tsv, "nvid")] = nvid->value;
                std::map<int, size_t> anim_rows;   // animation -> its row in `anims`
                for (const RtField& f : RT_OBJ) {
                    const RtValue* v = got(f.name);
                    if (!v || f.columns[0] == nullptr || std::string(f.name) == "NVid") continue;
                    if (f.count == 1) {
                        if (!v->value.empty()) set(tsv, f.columns[0], v->value, v->line, f.name);
                        continue;
                    }
                    const std::vector<std::string> parts = rt_split(v->value);
                    if (parts.empty()) continue;
                    if (static_cast<int>(parts.size()) != f.count) {
                        why = file + ":" + std::to_string(v->line) + ": " + f.name + " needs " + std::to_string(f.count) + " values, not " +
                              std::to_string(parts.size());
                        return false;
                    }
                    for (int i = 0; i < f.count; ++i) {
                        if (f.count != 17) {
                            set(tsv, f.columns[i], parts[i], v->line, f.name);
                            continue;
                        }
                        if (!anim_rows.count(i)) {
                            add_row(anims, nvid->line);
                            anims.rows.back().second[col(anims, "nvid")] = nvid->value;
                            anims.rows.back().second[col(anims, "anim")] = ANIMATIONS[i];
                            anim_rows[i] = anims.rows.size() - 1;
                        }
                        const size_t k = col(anims, f.columns[0]);
                        anims.rows[anim_rows[i]].second[k] = parts[i];
                        anims.given[anim_rows[i]][k] = {v->line, f.name};
                    }
                }
                // ForMoveUpDownZ, LifeTime and Reserved: unknown_54 when one of them is given, the parts not given 0
                std::string raw(28, '\0');
                const RtValue* first = nullptr;
                for (const RtPart& p : RT_UNKNOWN_54) {
                    const RtValue* v = got(p.name);
                    if (!v || trim(v->value).empty()) continue;
                    if (!first) first = v;
                    const std::vector<std::string> parts = p.kind == 'b' ? std::vector<std::string>{v->value} : rt_split(v->value);
                    if (static_cast<int>(parts.size()) != p.count) {
                        why = file + ":" + std::to_string(v->line) + ": " + p.name + " needs " + std::to_string(p.count) + " values, not " +
                              std::to_string(parts.size());
                        return false;
                    }
                    for (int i = 0; i < p.count; ++i) {
                        std::string bytes, bad;
                        if (!cell_bytes(p.kind, p.size, parts[i], bytes, bad)) {
                            why = file + ":" + std::to_string(v->line) + ": " + p.name + " '" + parts[i] + "': " + bad;
                            return false;
                        }
                        raw.replace(static_cast<size_t>(p.at + 4 * i), bytes.size(), bytes);
                    }
                }
                if (first) {
                    static const char* const hex = "0123456789abcdef";
                    std::string text;
                    for (char ch : raw) text += std::string(1, hex[(static_cast<unsigned char>(ch) >> 4) & 15]) + hex[ch & 15];
                    set(tsv, "unknown_54", text, first->line, first->field);
                }
                continue;
            }
            if (table == "constants") {
                for (const RtValue& v : r.values) {
                    if (v.value.empty()) continue;
                    const size_t i = static_cast<size_t>(std::find(std::begin(RT_CONSTANTS), std::end(RT_CONSTANTS), v.field) - std::begin(RT_CONSTANTS));
                    add_row(tsv, v.line);
                    tsv.rows.back().second[col(tsv, "index")] = std::to_string(i);
                    set(tsv, "value", v.value, v.line, v.field);
                }
                continue;
            }
            if (r.key.empty()) {
                why = file + ":" + std::to_string(r.line) + ": a record needs its " + (table == "weapons" ? "weapon" : "sound") +
                      "'s number or a name after the dashes";
                return false;
            }
            add_row(tsv, r.line);
            tsv.rows.back().second[col(tsv, "index")] = r.key;
            if (table == "weapons") {
                for (const RtField& f : RT_WEAP) {
                    const RtValue* v = got(f.name);
                    if (!v || v->value.empty()) continue;
                    std::string text = v->value;
                    if (std::string(f.name) == "Period") {   // the float's bits as a whole number
                        long long n = 0;
                        const bool number = parse_int(text, n);
                        if (!number || n < -0x80000000LL || n > 0xffffffffLL) {
                            why = file + ":" + std::to_string(v->line) + ": Period '" + text + "': " +
                                  (number ? "does not fit in 32 bits" : "not a whole number (a float's bits)");
                            return false;
                        }
                        char bits[16];
                        std::snprintf(bits, sizeof bits, "0x%08x", static_cast<unsigned>(n & 0xffffffffLL));
                        text = bits;
                    }
                    set(tsv, f.columns[0], text, v->line, f.name);
                }
            } else {
                const RtValue* priority = got("Priority");
                if (priority && !priority->value.empty()) set(tsv, "param", priority->value, priority->line, "Priority");
                const RtValue* wave = got("Wave");
                if (wave && wave->value.find_first_not_of(' ') != std::string::npos) {
                    std::vector<std::string> parts, waves;
                    for (size_t a = 0;;) {
                        const size_t s = wave->value.find(' ', a);
                        parts.push_back(wave->value.substr(a, s == std::string::npos ? std::string::npos : s - a));
                        if (s == std::string::npos) break;
                        a = s + 1;
                    }
                    if (parts.size() == 9 && parts[8].empty()) {
                        waves.assign(parts.begin(), parts.begin() + 8);
                    } else {
                        for (const std::string& p : parts)
                            if (!p.empty()) waves.push_back(p);
                    }
                    if (waves.size() > SOUND_FILES) {
                        why = file + ":" + std::to_string(wave->line) + ": Wave has at most " + std::to_string(SOUND_FILES) + " files, not " +
                              std::to_string(waves.size());
                        return false;
                    }
                    for (int i = 0; i < SOUND_FILES; ++i)
                        set(tsv, "file" + std::to_string(i + 1), i < static_cast<int>(waves.size()) ? waves[i] : "", wave->line, "Wave");
                }
            }
        }
        out.emplace_back(table, std::move(tsv));
        if (table == "objects") out.emplace_back("animations", std::move(anims));
    }
    return true;
}

// ---- applying ----

// A name of a mod's object, weapon or sound: a letter or _ first, then letters, digits, _ - .
inline bool good_id(const std::string& n) {
    if (n.empty() || !((n[0] >= 'a' && n[0] <= 'z') || (n[0] >= 'A' && n[0] <= 'Z') || n[0] == '_')) return false;
    for (char c : n)
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return false;
    return true;
}

// numbers.tsv: mod:name, number - in its order (lines starting with # and other numbers left out).
inline std::vector<std::pair<std::string, int>> read_numbers(const std::string& path) {
    std::vector<std::pair<std::string, int>> out;
    std::string text;
    if (!read_file(path, text)) return out;
    if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        a = b + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t tab = line.find('\t');
        if (tab == std::string::npos || line[0] == '#') continue;
        const std::string name = line.substr(0, tab);
        std::string rest = line.substr(tab + 1);
        const size_t tab2 = rest.find('\t');
        if (tab2 != std::string::npos) rest = rest.substr(0, tab2);
        long long n = 0;
        if (name.find(':') != std::string::npos && parse_int(rest, n) && n >= POOL_FIRST && n <= POOL_LAST)
            out.emplace_back(name, static_cast<int>(n));
    }
    return out;
}

inline std::string numbers_text(const std::vector<std::pair<std::string, int>>& numbers) {
    std::string out = "# The numbers the mods' object types got (mods.md): mod:name, number. Kept, so a map saved here\n"
                      "# finds its objects again; a number is never given to another name.\n";
    for (const auto& [name, n] : numbers) out += name + "\t" + std::to_string(n) + "\n";
    return out;
}

// ---- the mods a map uses (docs/dev/mods.md "The mods a map uses"; res_tool.py map_mods, the same rule) ----

// The mods' types a script names by name: a number (or -1) with "/*mod:name*/" right after it, as the editor writes
// them and mods.cpp's renumber_script puts them right - "mod:name" each, in the order written.
inline std::vector<std::string> script_tags(const std::string& text) {
    std::vector<std::string> out;
    const auto word = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; };
    for (size_t c = text.find("/*"); c != std::string::npos; c = text.find("/*", c + 2)) {
        size_t d = c;
        while (d > 0 && text[d - 1] >= '0' && text[d - 1] <= '9') --d;
        if (d == c) continue;
        if (d > 0 && text[d - 1] == '-') --d;
        if (d > 0 && word(text[d - 1])) continue;
        const size_t e = text.find("*/", c + 2);
        if (e == std::string::npos) break;
        const std::string id = text.substr(c + 2, e - c - 2);
        const size_t colon = id.find(':');
        if (colon != std::string::npos && good_folder_name(id.substr(0, colon)) && good_id(id.substr(colon + 1))) out.push_back(id);
    }
    // ... and GetModVid("mod:name") (LocoFix's extern 228: the number asked for by the name), after those
    for (size_t c = text.find("GetModVid"); c != std::string::npos; c = text.find("GetModVid", c + 9)) {
        if (c > 0 && word(text[c - 1])) continue;
        size_t d = c + 9;
        while (d < text.size() && (text[d] == ' ' || text[d] == '\t')) ++d;
        if (d >= text.size() || text[d] != '(') continue;
        ++d;
        while (d < text.size() && (text[d] == ' ' || text[d] == '\t')) ++d;
        if (d >= text.size() || text[d] != '"') continue;
        const size_t e = text.find('"', d + 1);
        if (e == std::string::npos) break;
        const std::string id = text.substr(d + 1, e - d - 1);
        const size_t colon = id.find(':');
        if (colon != std::string::npos && good_folder_name(id.substr(0, colon)) && good_id(id.substr(colon + 1))) out.push_back(id);
    }
    return out;
}

// The .json files of a folder (not its subfolders), by name - case ignored first.
inline std::vector<std::string> json_names(const std::string& dir) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::string f = fd.cFileName;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.size() >= 5 && lower(f.substr(f.size() - 5)) == ".json") out.push_back(f);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& x, const std::string& y) {
        return lower(x) != lower(y) ? lower(x) < lower(y) : x < y;
    });
    return out;
}

// Whether a mod adds object types of its own: a name (not a number of the game's, not another mod's mod:name) in the
// key column of its objects.tsv, as the NVid of a record of its OBJ.ini (RESTool's layout), or in an objects\*.json
// file (its own type, or one written in place). A mod without one only changes values, and nothing on a map can show it
// is used. A file that cannot be read as what it is counts for nothing.
inline bool adds_objects(const std::string& folder) {
    const auto own = [](const std::string& cell) {
        const std::string id = trim(cell);
        long long n = 0;
        return !parse_int(id, n) && id.find(':') == std::string::npos && good_id(id);
    };
    Tsv tsv;
    std::string why;
    if (is_file(folder + "\\objects.tsv") && read_tsv(folder + "\\objects.tsv", "objects.tsv", tsv, why)) {
        size_t key = tsv.columns.size();
        for (size_t i = 0; i < tsv.columns.size(); ++i)
            if (tsv.columns[i] == "nvid" || tsv.columns[i] == "NVid") key = i;
        if (key != tsv.columns.size())
            for (const auto& row : tsv.rows)
                if (own(row.second[key])) return true;
    }
    std::string data;
    std::vector<RtRecord> records;
    if (is_file(folder + "\\OBJ.ini") && read_file(folder + "\\OBJ.ini", data) && rt_records("OBJ.ini", data, records, why))
        for (const RtRecord& r : records)
            for (const RtValue& v : r.values)
                if (v.field == "NVid" && own(v.value)) return true;
    // objects\*.json: a file's own type, unless it changes one that exists - and a type written in place in it
    for (const std::string& f : json_names(folder + "\\objects")) {
        mod_json::Value top;
        if (!read_file(folder + "\\objects\\" + f, data) || !mod_json::read(data, f, top, why) || top.kind != mod_json::Value::Object) continue;
        if (!top.has("changes")) return true;
        for (const char* part : {"linkNvid", "nextGun", "damagedPicture"})
            if (const mod_json::Value* link = top.get(part); link && link->kind == mod_json::Value::Object) return true;
        if (const mod_json::Value* anims = top.get("animations"); anims && anims->kind == mod_json::Value::Object)
            for (const auto& [a, anim] : anims->members)
                if (const mod_json::Value* child = anim.get("childNvid"); anim.kind == mod_json::Value::Object && child &&
                                                                         child->kind == mod_json::Value::Object)
                    return true;
    }
    return false;
}

struct MapMod {
    std::string id;      // the mod's folder name
    std::string why;     // what of the map uses it
    bool found = false;  // whether `source` is one: the mod is somewhere as files
    ModSource source;    // the copy the game takes (mod_sources: the newest version=, mods\ on a tie)
};
struct MapMods {
    std::vector<MapMod> used;         // the mods the map uses, in the order of their ids
    std::vector<std::string> left;    // the mods of the map's own mods folder that nothing uses
};

// The mods the map `name` of the folder `map_dir` uses (its <name>.map's folder): the mods of its objects (<name>.mods,
// the table every save writes: "1300<tab>gear-car:platform"), the mods its scripts name (every .lgc of the folder:
// script_tags - what Mission settings writes, an author's own code), and what those need (requires= of their mod.ini,
// closed over). A mod of the map's own mods folder that nothing of that uses is `left` - unless it adds no object type of
// its own (adds_objects): such a mod only changes values, nothing can show it used, and the author put it there, so it
// is kept, with what it requires. `sources`: mod_sources of the game's mods and maps folders.
inline MapMods map_mods(const std::string& map_dir, const std::string& name, const std::vector<ModSource>& sources) {
    struct Use {
        std::string id;
        std::vector<std::string> objects, script, needed_by;
        bool kept = false;
    };
    std::vector<Use> uses;
    std::vector<std::string> todo;   // ids whose requires= are still to be read
    const auto use = [&](const std::string& written) -> Use& {
        std::string id = written;
        for (const ModSource& s : sources)
            if (lower(s.id) == lower(written)) id = s.id;
        for (Use& u : uses)
            if (lower(u.id) == lower(id)) return u;
        uses.push_back({id, {}, {}, {}, false});
        todo.push_back(id);
        return uses.back();
    };
    const auto add = [](std::vector<std::string>& list, const std::string& item) {
        if (std::find(list.begin(), list.end(), item) == list.end()) list.push_back(item);
    };
    std::string text;
    if (read_file(map_dir + "\\" + name + ".mods", text)) {
        size_t a = 0;
        while (a < text.size()) {
            size_t b = text.find('\n', a);
            if (b == std::string::npos) b = text.size();
            std::string line = text.substr(a, b - a);
            a = b + 1;
            while (!line.empty() && line.back() == '\r') line.pop_back();
            const size_t tab = line.find('\t');
            if (line.empty() || line[0] == '#' || tab == std::string::npos) continue;
            const std::string id = trim(line.substr(tab + 1));
            const size_t colon = id.find(':');
            if (colon == std::string::npos || colon == 0) continue;
            add(use(id.substr(0, colon)).objects, id.substr(colon + 1));
        }
    }
    std::vector<std::string> scripts;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((map_dir + "\\*.lgc").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {   // the name's own end (the pattern also takes a short name's: x.lgcx is X~1.LGC)
            const std::string f = fd.cFileName;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.size() > 4 && lower(f.substr(f.size() - 4)) == ".lgc") scripts.push_back(f);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(scripts.begin(), scripts.end(), [](const std::string& x, const std::string& y) {
        return lower(x) != lower(y) ? lower(x) < lower(y) : x < y;
    });
    for (const std::string& s : scripts)
        if (read_file(map_dir + "\\" + s, text))
            for (const std::string& tag : script_tags(text)) add(use(tag.substr(0, tag.find(':'))).script, tag.substr(tag.find(':') + 1));
    const auto source_of = [&](const std::string& id) -> const ModSource* {
        for (const ModSource& s : sources)
            if (lower(s.id) == lower(id)) return &s;
        return nullptr;
    };
    const auto close = [&]() {   // requires= of every mod taken, and of what they require
        while (!todo.empty()) {
            const std::string id = todo.front();
            todo.erase(todo.begin());
            const ModSource* s = source_of(id);
            if (!s) continue;
            std::string ignored;
            const auto ini = read_manifest(s->path, ignored).keys;
            const auto requires = ini.find("requires");
            if (requires == ini.end()) continue;
            size_t a = 0;   // split_list's commas
            while (a <= requires->second.size()) {
                size_t b = requires->second.find(',', a);
                if (b == std::string::npos) b = requires->second.size();
                const std::string r = trim(requires->second.substr(a, b - a));
                if (!r.empty()) add(use(r).needed_by, s->id);
                a = b + 1;
            }
        }
    };
    close();
    MapMods out;
    for (const std::string& id : mod_folders(map_dir + "\\mods")) {
        bool taken = false;
        for (const Use& u : uses) taken = taken || lower(u.id) == lower(id);
        if (taken) continue;
        if (adds_objects(map_dir + "\\mods\\" + id)) {
            out.left.push_back(id);
        } else {
            use(id).kept = true;
            close();
        }
    }
    std::sort(uses.begin(), uses.end(), [](const Use& x, const Use& y) { return lower(x.id) != lower(y.id) ? lower(x.id) < lower(y.id) : x.id < y.id; });
    const auto joined = [](const std::vector<std::string>& list) {
        std::string t;
        for (const std::string& s : list) t += (t.empty() ? "" : ", ") + s;
        return t;
    };
    for (const Use& u : uses) {
        MapMod m;
        m.id = u.id;
        std::vector<std::string> why;
        if (!u.objects.empty()) why.push_back("its objects: " + joined(u.objects));
        if (!u.script.empty()) why.push_back("its script: " + joined(u.script));
        if (!u.needed_by.empty()) why.push_back("needed by " + joined(u.needed_by));
        if (u.kept) why.push_back("kept - in the map's mods folder, it adds no object type");
        for (const std::string& w : why) m.why += (m.why.empty() ? "" : "; ") + w;
        if (const ModSource* s = source_of(u.id)) {
            m.found = true;
            m.source = *s;
        }
        out.used.push_back(m);
    }
    return out;
}

struct Owner {
    std::string mod;
    std::string bytes;
};
// What a JSON thing says beside its values: its place in the editor's palette (a palette.tsv row: the group, "-" for none,
// "" for MODS, and the army) and its names for the player (a [Units] key of a strings.ini).
struct ThingPalette {
    std::string id, group;
    int army = 0;
    std::string where;   // its JSON file and the path there ("" for a part's own "-")
};
struct ThingName {
    std::string id, lang, text;
    std::string where;
};

struct State {
    Res res;
    std::vector<int> game_objects;              // the numbers of objects.res's own types
    size_t game_weapons = 0, game_sounds = 0;
    std::map<std::string, Owner> owners;        // "table|key|column" -> the mod that set it, with the value
    std::map<std::string, int> ids[3];          // objects, weapons, sounds: "mod:name" -> number, of the mods applied
    std::vector<std::pair<std::string, int>> numbers;   // the table: mod:name -> number, kept and added to
    std::vector<std::string> standing;          // the last mod's new types given STAND 1 (apply_mod), for its report line
    std::vector<std::string> notes;             // the last mod's lines of its types' sizes taken from their pictures (apply_mod)
    std::string game_folder;                    // where the game's own pictures are ("" - not looked at)
    std::map<std::string, int> frame_speeds;    // a picture's frameSpeed, its head read once a merge (fire_lines)
    std::map<std::pair<std::string, std::string>, std::pair<std::string, std::string>> apart_copies;   // (picture in small letters, colour's bytes) -> (the type it was loaded for, its spelling)
    std::map<std::string, std::pair<std::string, std::string>> own_pictures;   // a mod's own picture as its cells spell it, in small letters -> its file, the mod (636)
    std::vector<ThingPalette> palette;          // the last mod's JSON things' palette rows (apply_mod)
    std::vector<ThingName> names;               // ... and their names
    int same_names = 0;                         // the last mod's warnings of names another mod's things have (apply_mod)
};

struct ModResult {
    std::string folder;
    std::string map;    // the map it came with ("" for one of the mods folder)
    std::string line;   // the report's line, after "<folder>: "
    std::vector<std::string> notes;   // the report's lines after it: "<mod>:<type>: sizes ... from its picture ..."
    bool applied = false;
    std::vector<std::pair<std::string, int>> objects;   // the object types it added: name, number
    std::vector<ThingPalette> palette;   // its JSON things' palette rows: (mods.cpp read_palette takes them after palette.tsv's)
    std::vector<ThingName> names;        // its JSON things' names (mods.cpp, after the lang\<code>\strings.ini's)
    int same_names = 0;                  // how many mods applied before have things of the same names (its warnings)
};

inline const Column* find_column(const Column* columns, size_t n, const std::string& name) {
    for (size_t i = 0; i < n; ++i)
        if (name == columns[i].name) return &columns[i];
    return nullptr;
}

inline int table_of(const std::string& t) { return t == "objects" ? 0 : t == "weapons" ? 1 : 2; }

// The number a new object type gets: its own from the table, else the lowest free one of the pool.
inline bool number_of(State& st, const std::string& full, int& out, std::string& why) {
    for (const auto& [name, n] : st.numbers)
        if (name == full) {
            out = n;
            return true;
        }
    for (int n = POOL_FIRST; n <= POOL_LAST; ++n) {
        bool used = std::find(st.game_objects.begin(), st.game_objects.end(), n) != st.game_objects.end();
        for (const auto& e : st.numbers) used = used || e.second == n;
        if (!used) {
            st.numbers.emplace_back(full, n);
            out = n;
            return true;
        }
    }
    why = "no free object number for " + full + " (the numbers " + std::to_string(POOL_FIRST) + "-" + std::to_string(POOL_LAST) +
          " are all taken)";
    return false;
}

// A key as the report says it: mod:name for a mod's object, weapon or sound, else the number.
inline std::string shown_of(const State& st, int table, long long number) {
    for (const auto& [name, n] : st.ids[table])
        if (n == number) return name;
    return std::to_string(number);
}

// A number a reference cell gives (619): 0 to 2147483647, the int32 the engine reads it as an index of - below 0 a VID's
// damaged look read the world's VID count as a picture, a weapon pointed before the table; 4294967295 is -1 there.
// childNvid alone keeps its numbers below 0: the game's own (an animation's child made at a spread, Object_Animate).
inline bool reference_number_ok(const std::string& column, long long n) {
    return column == "childNvid" || (n >= 0 && n <= 0x7fffffffLL);
}
inline std::string reference_number_why(int table, long long n) {
    return std::to_string(n) + " names no " + (table == 0 ? "object" : table == 1 ? "weapon" : "sound") + " (a number is 0 to 2147483647)";
}

// The number a cell names: a number as it is; a name - this mod's own (`own`, its new ones of that table);
// mod:name - one of a required mod's. False and `why` when it names nothing.
inline bool resolve(const State& st, int table, const std::string& text, const std::string& name, const std::vector<std::string>& requires,
                    const std::map<std::string, int>& own, long long& out, std::string& why) {
    std::string t = trim(text);
    if (parse_int(t, out)) return true;
    const std::string what = table == 0 ? "object" : table == 1 ? "weapon" : "sound";
    const size_t colon = t.find(':');
    if (colon != std::string::npos) {
        const std::string mod = t.substr(0, colon), id = t.substr(colon + 1);
        if (mod == name) {
            t = id;
        } else {
            if (std::find(requires.begin(), requires.end(), mod) == requires.end()) {
                why = "names " + t + ", but " + mod + " is not in requires= of its mod.ini";
                return false;
            }
            const auto it = st.ids[table].find(t);
            if (it == st.ids[table].end()) {
                why = "no " + what + " " + id + " in " + mod;
                return false;
            }
            out = it->second;
            return true;
        }
    }
    if (!good_id(t)) {
        why = "not a number nor a name";
        return false;
    }
    const auto it = own.find(t);
    if (it == own.end()) {
        why = "no " + what + " " + t + " in this mod";
        return false;
    }
    out = it->second;
    return true;
}

// damageVs (587): on what explodes, its damage times a number for some targets. Its bytes are pairs of int32 - the target
// (a type's number, 0 or more; a class c as DAMAGE_VS_CLASS - c) and the multiplier in per mille, 0 to 100000 - in the
// order written. res_tool.py's damage_vs_bytes / damage_vs_text are the same rule, word for word in the errors.
constexpr int DAMAGE_VS_MOST = 32;
constexpr int DAMAGE_VS_CLASS = -1000;
inline const char* damage_vs_example() { return "class:B_Unit x1.5, game:85 x2, tank x0.5"; }

// The bytes of a damageVs cell; `resolve_type` gives a type's number (a number as it is, a name of the mod, mod:name).
// False and `why` when the text is not one.
template <class Resolve>
inline bool damage_vs_bytes(const std::string& text, Resolve resolve_type, std::string& out, std::string& why) {
    out.clear();
    std::vector<long long> seen;
    size_t from = 0;
    while (from <= text.size()) {
        size_t comma = text.find(',', from);
        if (comma == std::string::npos) comma = text.size();
        const std::string item = trim(text.substr(from, comma - from));
        from = comma + 1;
        if (item.empty()) continue;
        const size_t cut = item.find_last_of(" \t");
        const std::string factor = cut == std::string::npos ? "" : item.substr(cut + 1);
        const std::string target = cut == std::string::npos ? "" : trim(item.substr(0, cut));
        if (target.empty() || factor.empty() || (factor[0] != 'x' && factor[0] != 'X')) {
            why = "'" + item + "': a target and its multiplier (" + damage_vs_example() + ")";
            return false;
        }
        const std::string number = factor.substr(1);
        const size_t dot = number.find('.');
        const std::string whole = number.substr(0, dot), part = dot == std::string::npos ? "" : number.substr(dot + 1);
        bool digits = !(whole + part).empty();
        for (char ch : whole + part) digits = digits && ch >= '0' && ch <= '9';
        long long per_mille = 0;
        if (digits && !(dot != std::string::npos && part.empty()) && part.size() <= 3 && whole.size() <= 3)
            per_mille = (whole.empty() ? 0 : std::stoll(whole)) * 1000 + std::stoll((part + "000").substr(0, 3));
        if (!digits || (dot != std::string::npos && part.empty()) || part.size() > 3 || whole.size() > 3 || per_mille > 100000) {
            why = "'" + item + "': the multiplier is a number 0 to 100, three decimals at most (x1.5)";
            return false;
        }
        const std::string lower_target = [&] {
            std::string l = target.substr(0, 6);
            for (char& ch : l) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            return l;
        }();
        long long key = 0;
        if (lower_target == "class:") {
            std::string raw, words;
            if (!cell_bytes('c', 4, target.substr(6), raw, words) || static_cast<int32_t>(u32(raw, 0)) < 0 ||
                static_cast<int32_t>(u32(raw, 0)) >= 1000) {
                std::string list;
                for (const ClassName& c : CLASSES)
                    if (c.written) list += (list.empty() ? "" : ", ") + std::string(c.name);
                why = "'" + item + "': not a class (" + list + ") nor a number";
                return false;
            }
            key = DAMAGE_VS_CLASS - static_cast<int32_t>(u32(raw, 0));
        } else {
            const bool game = lower_target.compare(0, 5, "game:") == 0;
            const std::string t = game ? target.substr(5) : target;
            long long ignored = 0;
            if (game && !parse_int(t, ignored)) {
                why = "'" + item + "': the game's things are numbers (game:85)";
                return false;
            }
            std::string words;
            if (!resolve_type(t, key, words)) {
                why = "'" + item + "': " + words;
                return false;
            }
            if (key < 0 || key > POOL_LAST) {   // above the types' numbers: no type (it was cut to 32 bits; 623)
                why = "'" + item + "': no type " + std::to_string(key);
                return false;
            }
        }
        if (std::find(seen.begin(), seen.end(), key) != seen.end()) {
            why = "'" + target + "' twice";
            return false;
        }
        seen.push_back(key);
        if (seen.size() > static_cast<size_t>(DAMAGE_VS_MOST)) {
            why = "more than " + std::to_string(DAMAGE_VS_MOST) + " targets";
            return false;
        }
        std::string pair(8, '\0');
        put32(pair, 0, static_cast<uint32_t>(static_cast<int32_t>(key)));
        put32(pair, 4, static_cast<uint32_t>(per_mille));
        out += pair;
    }
    return true;
}

// The text damage_vs_bytes reads back to `raw`: a type by its number, a class by its written name.
inline std::string damage_vs_text(const std::string& raw) {
    std::string out;
    for (size_t i = 0; i + 8 <= raw.size(); i += 8) {
        const int32_t key = static_cast<int32_t>(u32(raw, i)), per_mille = static_cast<int32_t>(u32(raw, i + 4));
        std::string target;
        if (key <= DAMAGE_VS_CLASS) {
            const int c = DAMAGE_VS_CLASS - key;
            target = "class:" + std::to_string(c);
            for (const ClassName& cn : CLASSES)
                if (cn.value == c && cn.written) target = std::string("class:") + cn.name;
        } else {
            target = std::to_string(key);
        }
        std::string factor = std::to_string(per_mille / 1000);
        if (per_mille % 1000) {
            char b[8];
            std::snprintf(b, sizeof b, "%03d", per_mille % 1000);
            std::string frac = b;
            while (!frac.empty() && frac.back() == '0') frac.pop_back();
            factor += "." + frac;
        }
        out += (out.empty() ? "" : ", ") + target + " x" + factor;
    }
    return out;
}

// How much of a file the report's checks read (587): a WAV's first 64 KB, where its fmt chunk is (a fmt chunk beyond that
// is not looked at: no line), and a picture's first 4 KB, where its HEAD is (the first chunk of every picture of the
// game) - not the whole file at every start.
constexpr size_t WAV_HEAD_READ = 65536, VID_HEAD_READ = 4096;

// The first `most` bytes of a file (all of a smaller one); false when it cannot be opened.
inline bool read_head(const std::string& path, size_t most, std::string& out) {
    FILE* f = nullptr;
    if (fopen_s(&f, path.c_str(), "rb") != 0 || !f) return false;
    out.assign(most, '\0');
    out.resize(std::fread(&out[0], 1, most, f));
    std::fclose(f);
    return true;
}

// What a mod's WAV file is, when it is not the kind the game's own sounds are (22050 Hz, 16 bit, mono PCM): "" when it is,
// or when `cut` (only the file's head was read) and its fmt chunk is not in it (res_tool.py wav_problem, the same words;
// 587). A chunk's size is checked against what is left before stepping over it: a size from a broken file can neither
// step back nor stand still (size_t is 32 bits in LocoFix: 0xFFFFFFF8 would make the step 0).
const char WAV_NOT_WAV[] = "not a WAV file (RIFF WAVE)";   // wav_problem's answer that is a warning (res_tool.py the same)
inline std::string wav_problem(const std::string& data, bool cut = false) {
    const std::string bad = WAV_NOT_WAV;
    if (data.size() < 12 || data.compare(0, 4, "RIFF") != 0 || data.compare(8, 4, "WAVE") != 0) return bad;
    for (size_t at = 12; at + 8 <= data.size();) {
        const uint32_t size = u32(data, at + 4);
        if (size > data.size() - at - 8) return cut ? "" : bad;
        if (data.compare(at, 4, "fmt ") == 0) {
            if (size < 16) return bad;
            const unsigned format = static_cast<uint8_t>(data[at + 8]) | static_cast<uint8_t>(data[at + 9]) << 8;
            const unsigned channels = static_cast<uint8_t>(data[at + 10]) | static_cast<uint8_t>(data[at + 11]) << 8;
            const uint32_t rate = u32(data, at + 12);
            const unsigned bits = static_cast<uint8_t>(data[at + 22]) | static_cast<uint8_t>(data[at + 23]) << 8;
            if (format == 1 && channels == 1 && rate == 22050 && bits == 16) return "";
            return (format != 1 ? "not plain PCM (format " + std::to_string(format) + "), " : std::string()) + std::to_string(rate) + " Hz, " +
                   std::to_string(bits) + " bit, " + (channels == 1 ? "mono" : channels == 2 ? "stereo" : std::to_string(channels) + " channels") +
                   " - the game's own sounds are 22050 Hz, 16 bit, mono; another kind is not tried (it may play at another pitch or not at all)";
        }
        at += 8 + static_cast<size_t>(size) + (size & 1);
    }
    return cut ? "" : bad;
}

// The name a mistaken field or column most likely meant: one of `keys` in other capitals, else the one nearest by letters
// changed, added, left out or swapped side by side - one for a key under 6 letters, two from 6 up, none for a key under 3
// - and only when no other name is as near (a tie gives no hint: a wrong hint is worse than none); "" none. res_tool.py's
// like_name.
inline std::string like_name(const std::string& key, const std::vector<std::string>& keys) {
    for (const std::string& k : keys)
        if (lower(k) == lower(key)) return k;
    const std::string a = lower(key);
    if (a.size() < 3) return "";
    const size_t reach = a.size() < 6 ? 1 : 2;
    std::string best;
    size_t best_d = reach + 1;
    bool tie = false;
    for (const std::string& k : keys) {
        const std::string b = lower(k);
        if ((a.size() > b.size() ? a.size() - b.size() : b.size() - a.size()) > reach) continue;
        std::vector<std::vector<size_t>> d(a.size() + 1, std::vector<size_t>(b.size() + 1));
        for (size_t i = 0; i <= a.size(); ++i) d[i][0] = i;
        for (size_t j = 0; j <= b.size(); ++j) d[0][j] = j;
        for (size_t i = 1; i <= a.size(); ++i)
            for (size_t j = 1; j <= b.size(); ++j) {
                d[i][j] = (std::min)({d[i - 1][j] + 1, d[i][j - 1] + 1, d[i - 1][j - 1] + (a[i - 1] == b[j - 1] ? 0 : 1)});
                if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) d[i][j] = (std::min)(d[i][j], d[i - 2][j - 2] + 1);
            }
        const size_t dist = d[a.size()][b.size()];
        if (dist < best_d) {
            best_d = dist;
            best = k;
            tie = false;
        } else if (dist == best_d && b != lower(best)) {
            tie = true;
        }
    }
    return tie ? "" : best;
}

// ---- one file per thing (JSON) ----
// A mod may write its things as JSON files, one per thing: objects\<name>.json (an object type: its fields by the tables'
// column names, its animations, palette and names, and the parts it names written in place - the type linked on it, its
// weapon, what an animation throws, the sound it plays), weapons\<name>.json and sounds\<name>.json for one that stands
// alone; mod.json is the manifest instead of mod.ini (read_manifest). Each file becomes rows of the tables, as RESTool's
// files do (read_restool), so everything after is the tables' rule. res_tool.py's json_parts is the same rule, word for
// word in its errors (docs/dev/mods.md "One file per thing").

// The text of a cell that cell_bytes reads back to the same bytes (a float by its bits, 0x...): a base's values.
inline std::string cell_text(char kind, const std::string& raw) {
    char b[24];
    switch (kind) {
    case 't': return from_cp1251(raw);
    case 'm': return damage_vs_text(raw);
    case 'g': return colour_text(raw);
    case 'b': {
        static const char* const hex = "0123456789abcdef";
        std::string t;
        for (char ch : raw) t += std::string(1, hex[(static_cast<unsigned char>(ch) >> 4) & 15]) + hex[ch & 15];
        return t;
    }
    case 'p': return std::to_string(static_cast<unsigned char>(raw[0]));
    case 'f': std::snprintf(b, sizeof b, "0x%08x", u32(raw, 0)); return b;
    case 'h': std::snprintf(b, sizeof b, "0x%x", u32(raw, 0)); return b;
    case 'i': case 'c': return std::to_string(static_cast<int32_t>(u32(raw, 0)));
    default: return std::to_string(u32(raw, 0));
    }
}
// A picture's file name without the parts . that load it apart, each ending in \ or / (vid\.\./015wheel.vid ->
// vid\015wheel.vid; 640's spelling and 636's .\ .\ ... alike - a mod's cell has no . part, 621).
inline std::string picture_plain(const std::string& image) {
    std::string out;
    for (size_t i = 0; i < image.size();) {
        const bool part = i == 0 || image[i - 1] == '\\' || image[i - 1] == '/';
        if (part && image[i] == '.' && i + 1 < image.size() && (image[i + 1] == '\\' || image[i + 1] == '/')) {
            i += 2;
            continue;
        }
        out += image[i++];
    }
    return out;
}
inline std::string zero_text(char kind) { return kind == 't' || kind == 'm' || kind == 'g' || kind == 'b' ? "" : "0"; }   // what null sets a field to

struct JsonFail {   // a mistake in a JSON file: its line of the report
    std::string text;
};

// What a mod's JSON files give the tables (res_tool.py json_parts): a Tsv per file and table, `labels` naming each cell
// given by its path in the file; the palette's rows and the names of its things.
struct JsonThings {
    const State& st;
    std::string name;   // the mod's
    const std::vector<std::string>& requires;
    std::vector<std::pair<std::string, const Tsv*>> tables;   // the mod's other files' rows, whose things a base may name
    std::vector<std::vector<std::pair<std::string, Tsv>>> outs;   // each file's (table, rows), in the order read
    std::vector<std::string> shown_of;                            // ... and its name as the report names it
    size_t cur = 0;                                               // the file being read (or a base being taken in)
    std::vector<ThingPalette> palette;
    std::vector<ThingName> names;
    std::map<std::pair<std::string, std::string>, std::pair<std::string, std::string>> defined;   // (table, name) -> (file, path)
    std::string shown;   // the file being read, as the report names it
    // Every thing read (its row in its file's table, its animations' rows), those defined here by (table, name), and those
    // that start from a base, which is taken in once every file is read (bases): it may be a thing of any of them.
    struct Thing {
        std::string table, ident, shown, path;
        size_t file = 0, row = 0;
        std::map<int, size_t> anims;   // animation -> its row in the file's animations
    };
    struct Base {
        size_t thing = 0;
        mod_json::Value value;
        std::string where;   // "base", "linkNvid.base" ...
    };
    std::vector<Thing> things;
    std::map<std::pair<std::string, std::string>, size_t> at;
    std::vector<Base> bases;
    using Cells = std::map<std::string, std::string>;
    std::map<std::pair<std::string, std::string>, std::pair<Cells, std::map<int, Cells>>> done;   // a thing's values, its base's in
    std::vector<std::pair<std::string, std::string>> going;   // the things whose bases are being taken in: a circle's way
    std::set<std::pair<std::string, std::string>> based;      // this mod's things a base names

    JsonThings(const State& s, const std::string& n, const std::vector<std::string>& r) : st(s), name(n), requires(r) {}
    mutable std::vector<std::string> warnings;   // the lines of what was left out as a warning (unknown)

    [[noreturn]] void fail(const std::string& where, const std::string& text) const {
        throw JsonFail{shown + ": " + where + (where.empty() ? "" : ": ") + text};
    }
    static const Column* columns_of(const std::string& table, size_t& n) {
        if (table == "objects") return n = std::size(OBJECT_COLUMNS), OBJECT_COLUMNS;
        if (table == "animations") return n = std::size(ANIM_COLUMNS), ANIM_COLUMNS;
        if (table == "weapons") return n = std::size(WEAPON_COLUMNS), WEAPON_COLUMNS;
        return n = std::size(SOUND_COLUMNS), SOUND_COLUMNS;
    }
    static std::string alias(const std::string& table, const std::string& key) {
        for (const ColumnAlias& a : COLUMN_ALIASES)
            if (table == a.table && key == a.restool) return a.ours;
        return key;
    }
    Tsv& table(const std::string& t) {
        auto& out = outs[cur];
        for (auto& [name_, tsv] : out)
            if (name_ == t) return tsv;
        out.emplace_back(t, Tsv());
        Tsv& tsv = out.back().second;
        tsv.file = shown_of[cur];
        tsv.columns = rt_columns(t);
        return tsv;
    }
    // A thing's row of an animation, made when it has none (in the thing's file)
    size_t anim_row(size_t ti, int a) {
        const size_t keep = cur;
        cur = things[ti].file;
        if (!things[ti].anims.count(a)) {
            const size_t r = add_row("animations");
            things[ti].anims[a] = r;
            set("animations", r, "nvid", table(things[ti].table).rows[things[ti].row].second[0], "");
            set("animations", r, "anim", ANIMATIONS[a], "");
        }
        cur = keep;
        return things[ti].anims[a];
    }
    static size_t col(const Tsv& t, const std::string& c) {
        return static_cast<size_t>(std::find(t.columns.begin(), t.columns.end(), c) - t.columns.begin());
    }
    size_t add_row(const std::string& t) {
        Tsv& tsv = table(t);
        tsv.rows.emplace_back(0, std::vector<std::string>(tsv.columns.size()));
        tsv.labels.emplace_back(tsv.columns.size());
        return tsv.rows.size() - 1;
    }
    void set(const std::string& t, size_t row, const std::string& c, const std::string& text, const std::string& label) {
        Tsv& tsv = table(t);
        const size_t i = col(tsv, c);
        tsv.rows[row].second[i] = text;
        tsv.labels[row][i] = label;
    }
    // An unknown key: a warning (warnings, the key left out; returns) or the mod's error (throws) - Slip::UnknownColumn.
    void unknown(const std::string& where, const std::string& key, const std::vector<std::string>& keys, const std::string& of) const {
        const std::string like = like_name(key, keys);
        const std::string text = "no field " + key + " in " + of + (like.empty() ? "" : " - " + like + "?");
        if (!warning_only(Slip::UnknownColumn)) fail(where, text);
        warnings.push_back(shown + ": " + where + ": " + text + " - left out");
    }
    static bool game_number(const std::string& t) {
        long long n = 0;
        return t.find_first_of("xX") == std::string::npos && parse_int(t, n);
    }

    // One thing (and those written in place in it) into `out`; returns its name.
    std::string thing(const std::string& tbl, const mod_json::Value& obj, std::string ident, const std::string& path, bool top_level) {
        using mod_json::Value;
        const std::string prefix = path.empty() ? "" : path + ".";
        const std::string what = tbl == "objects" ? "an object type" : tbl == "weapons" ? "a weapon" : "a sound";
        const std::string what_bare = what.substr(what.find(' ') + 1);
        std::vector<std::string> seen;
        for (const auto& [key, v] : obj.members) {
            if (std::find(seen.begin(), seen.end(), key) != seen.end()) fail(prefix + key, "given twice");
            seen.push_back(key);
        }
        std::string changes;
        bool changing = false;
        if (const Value* c = obj.get("changes")) {
            if (!top_level) fail(prefix + "changes", "only a file's own thing changes one that exists - a thing written in place is new");
            if (obj.has("base")) fail("changes", "a thing changes one that exists or starts from a base, not both");
            const bool text = c->kind == Value::String;
            const size_t colon = text ? c->text.find(':') : std::string::npos;
            const std::string mod = colon == std::string::npos ? "" : c->text.substr(0, colon);
            const std::string rest = colon == std::string::npos ? "" : c->text.substr(colon + 1);
            if (!text || colon == std::string::npos ||
                !((mod == "game" && game_number(rest)) || (good_folder_name(mod) && good_id(rest) && mod != name)))
                fail("changes", "'" + (text ? c->text : mod_json::what(*c)) + "': game:<number> (game:258) or <mod>:<name> of a mod in depends");
            changes = mod == "game" ? rest : c->text;
            changing = true;
        }
        if (const Value* id = obj.get("id")) {
            const bool text = id->kind == Value::String;
            if (top_level && (!text || id->text != ident))
                fail("id", "'" + (text ? id->text : mod_json::what(*id)) + "': a file's thing is named by the file (" + shown + " is " + ident + ")");
            if (!top_level) {
                if (!text || !good_id(id->text))
                    fail(prefix + "id", "'" + (text ? id->text : mod_json::what(*id)) + "': not a name (a letter or _ first, then letters, digits, _ - .)");
                ident = id->text;
            }
        }
        if (!changing) {
            const auto first = defined.emplace(std::make_pair(tbl, ident), std::make_pair(shown, path)).first->second;
            if (first != std::make_pair(shown, path))
                fail(path, ident + " is defined twice - also in " + first.first + (first.second.empty() ? "" : " (" + first.second + ")"));
        }
        const std::string key_col = tbl == "objects" ? "nvid" : "index";
        const std::string key = changing ? changes : ident;
        const size_t row = add_row(tbl);
        set(tbl, row, key_col, key, path);
        const size_t ti = things.size();
        things.push_back({tbl, ident, shown, path, cur, row, {}});
        if (!changing) at[{tbl, ident}] = ti;
        if (const Value* b = obj.get("base")) bases.push_back({ti, *b, prefix + "base"});   // taken in once every file is read
        size_t ncol = 0;
        const Column* cols = columns_of(tbl, ncol);
        // a field's value as a cell's text; a thing written in place is read and named
        const auto value_of = [&](const std::string& t, const std::string& c, const Value& v, const std::string& where, const std::string& anim) {
            size_t n = 0;
            const Column* list = columns_of(t, n);
            const Column* column = find_column(list, n, c);
            const Reference* ref = nullptr;
            for (const Reference& r : REFERENCES)
                if (t == r.table && c == r.column) ref = &r;
            if (ref) {
                const std::string target = ref->names, suffix = ref->in_place;
                if (v.kind == Value::Object) return thing(target, v, anim.empty() ? ident + "." + suffix : ident + "." + anim + "." + suffix, where, false);
                if (v.kind == Value::String && v.text.compare(0, 5, "game:") == 0) {
                    if (!game_number(v.text.substr(5))) fail(where, "'" + v.text + "': the game's things are numbers (game:342)");
                    return v.text.substr(5);
                }
            }
            if (v.kind == Value::Null) return zero_text(column->kind);
            if (v.kind == Value::Object && column->kind == 'm') {   // damageVs: {"class:B_Unit": 1.5} - the cell's text
                std::string items;
                for (const auto& [target, factor] : v.members) {
                    if (target == "note" || target.compare(0, 2, "x-") == 0) continue;
                    if (factor.kind != Value::Number) fail(where + "." + target, mod_json::what(factor) + " where a multiplier is expected (1.5)");
                    items += (items.empty() ? "" : ", ") + target + " x" + factor.text;
                }
                return items;
            }
            if (v.kind == Value::Object && column->kind == 'g') {   // colour: {"red": -40, "green": -40, "blue": -40}
                std::string level[3] = {"0", "0", "0"};
                static const char* const channels[3] = {"red", "green", "blue"};
                for (const auto& [channel, value] : v.members) {
                    if (channel == "note" || channel.compare(0, 2, "x-") == 0) continue;
                    const auto at = std::find_if(std::begin(channels), std::end(channels), [&](const char* ch) { return channel == ch; });
                    if (at == std::end(channels)) fail(where + "." + channel, "not a level of a colour (red, green, blue)");
                    if (value.kind != Value::Number) fail(where + "." + channel, mod_json::what(value) + " where a level is expected (-40)");
                    level[at - std::begin(channels)] = value.text;
                }
                return level[0] + " " + level[1] + " " + level[2];
            }
            if ((v.kind == Value::True || v.kind == Value::False) && t == "objects" &&
                std::find_if(std::begin(SWITCHES), std::end(SWITCHES), [&](const char* s) { return c == s; }) != std::end(SWITCHES))
                return std::string(v.kind == Value::True ? "1" : "0");   // a switch's true and false: the same cell as 1 and 0
            if (v.kind != Value::String && v.kind != Value::Number) fail(where, mod_json::what(v) + " where a value is expected");
            std::string text = v.text;
            if (column->kind == 't' && c != "name")
                for (char& ch : text)
                    if (ch == '/') ch = '\\';
            return text;
        };
        std::vector<std::string> given;
        for (const auto& [k, v] : obj.members) {
            const std::string where = prefix + k;
            if (k == "note" || k == "id" || k == "base" || k == "changes" || k.compare(0, 2, "x-") == 0 || (top_level && (k == "format" || k == "$schema")))
                continue;
            if (tbl == "objects" && k == "animations") {
                if (v.kind != Value::Object)
                    fail(where, mod_json::what(v) + " where an object of animations is expected (\"animations\": {\"STAND\": {\"frames\": 1}})");
                std::map<int, std::string> done;
                for (const auto& [akey, avalue] : v.members) {
                    int a = 0;
                    if (!anim_index(akey, a)) {
                        std::string list;
                        for (const char* an : ANIMATIONS) list += (list.empty() ? "" : ", ") + std::string(an);
                        fail(where + "." + akey, "not an animation (" + list + ")");
                    }
                    if (done.count(a)) fail(where + "." + akey, std::string("the animation ") + ANIMATIONS[a] + " twice" + (done[a] != akey ? " (also as " + done[a] + ")" : ""));
                    done[a] = akey;
                    const size_t r = anim_row(ti, a);
                    if (avalue.kind == Value::Null) {
                        for (const Column& c : ANIM_COLUMNS) set("animations", r, c.name, zero_text(c.kind), where + "." + akey);
                        continue;
                    }
                    if (avalue.kind != Value::Object) fail(where + "." + akey, mod_json::what(avalue) + " where an object of the animation's fields is expected");
                    std::vector<std::string> aseen;
                    for (const auto& [fkey, fvalue] : avalue.members) {
                        const std::string fwhere = where + "." + akey + "." + fkey;
                        if (fkey == "note" || fkey.compare(0, 2, "x-") == 0) continue;
                        const std::string c = alias("animations", fkey);
                        if (!find_column(ANIM_COLUMNS, std::size(ANIM_COLUMNS), c)) {
                            std::vector<std::string> keys;
                            for (const Column& col_ : ANIM_COLUMNS) keys.push_back(col_.name);
                            for (const ColumnAlias& al : COLUMN_ALIASES)
                                if (std::string(al.table) == "animations" && std::string(al.restool) != "NVid") keys.push_back(al.restool);
                            unknown(fwhere, fkey, keys, "an animation");
                            continue;   // a warning: the field left out
                        }
                        if (std::find(aseen.begin(), aseen.end(), c) != aseen.end()) fail(fwhere, "the field " + c + " twice");
                        aseen.push_back(c);
                        const std::string text = value_of("animations", c, fvalue, fwhere, ANIMATIONS[a]);
                        set("animations", r, c, text, fwhere);
                    }
                }
            } else if (tbl == "objects" && k == "palette") {
                if (changing) fail(where, "only for a new type (the game's types keep their place)");
                if (v.kind == Value::True || v.kind == Value::False) {
                    palette.push_back({ident, v.kind == Value::False ? "-" : "", 0, shown + " (" + where + ")"});
                    continue;
                }
                if (v.kind != Value::Object) fail(where, mod_json::what(v) + " where false, true or {\"group\": ..., \"army\": ...} is expected");
                std::string group;
                long long army = 0;
                std::vector<std::string> pseen;
                for (const auto& [pkey, pvalue] : v.members) {
                    if (std::find(pseen.begin(), pseen.end(), pkey) != pseen.end()) fail(where + "." + pkey, "given twice");
                    pseen.push_back(pkey);
                    if (pkey == "note" || pkey.compare(0, 2, "x-") == 0) continue;
                    if (pkey == "group") {
                        if (pvalue.kind != Value::String || trim(pvalue.text).empty() || trim(pvalue.text) == "-")
                            fail(where + ".group", (pvalue.kind != Value::String ? mod_json::what(pvalue) : "'" + pvalue.text + "'") +
                                                       ": a group of the editor's palette (GroupTrainCombat ...); \"palette\": false leaves it out");
                        group = trim(pvalue.text);
                    } else if (pkey == "army") {
                        const bool count = json_count(pvalue, army);
                        if (!count || army < 0 || army > 3)
                            fail(where + ".army", (count ? std::to_string(army) : mod_json::what(pvalue)) + ": 0 ours, 1 the enemy's, 2 neutral, 3 pirates");
                    } else {
                        unknown(where + "." + pkey, pkey, {"group", "army"}, "a palette block");
                    }
                }
                palette.push_back({ident, group, static_cast<int>(army), shown + " (" + where + ")"});
            } else if (tbl == "objects" && k == "names") {
                if (changing) fail(where, "only for a new type (the game's types keep their names)");
                if (v.kind != Value::Object) fail(where, mod_json::what(v) + " where {\"en\": \"...\", \"pl\": \"...\"} is expected");
                std::vector<std::string> nseen;
                for (const auto& [code, text] : v.members) {
                    if (code == "note" || code.compare(0, 2, "x-") == 0) continue;
                    bool ok = code.size() >= 2 && code.size() <= 3;
                    for (char ch : code) ok = ok && ch >= 'a' && ch <= 'z';
                    if (!ok) fail(where + "." + code, "a language is its code: en, pl, de, cs, hu, ru");
                    if (std::find(nseen.begin(), nseen.end(), code) != nseen.end()) fail(where + "." + code, "given twice");
                    nseen.push_back(code);
                    if (text.kind != Value::String) fail(where + "." + code, mod_json::what(text) + " where a text is expected");
                    names.push_back({ident, code, text.text, shown + " (" + where + "." + code + ")"});
                }
            } else {
                const std::string c = alias(tbl, k);
                if (!find_column(cols, ncol, c)) {
                    std::vector<std::string> keys;
                    std::vector<std::string> ordered = rt_columns(tbl);   // the columns in res_tool's order, then the aliases
                    for (const std::string& o : ordered)
                        if (find_column(cols, ncol, o)) keys.push_back(o);
                    for (const ColumnAlias& al : COLUMN_ALIASES)
                        if (tbl == al.table && find_column(cols, ncol, al.ours)) keys.push_back(al.restool);
                    for (const char* extra : {"base", "id", "note"}) keys.push_back(extra);
                    if (tbl == "objects")
                        for (const char* extra : {"animations", "palette", "names"}) keys.push_back(extra);
                    unknown(where, k, keys, what);
                    continue;   // a warning: the key left out
                }
                if (std::find(given.begin(), given.end(), c) != given.end()) fail(where, "the field " + c + " twice");
                given.push_back(c);
                const std::string text = value_of(tbl, c, v, where, "");
                set(tbl, row, c, text, where);
            }
        }
        if (tbl == "objects" && !changing && !top_level && !obj.has("palette")) palette.push_back({ident, "-", 0, ""});   // a part: not offered
        return ident;
    }

    // ---- the bases (res_tool.py json_bases), once every file is read ----

    // A thing's cells as its row gives them (the cells of its file named by a path; not its key)
    std::pair<Cells, std::map<int, Cells>> own_cells(size_t ti) {
        const size_t keep = cur;
        cur = things[ti].file;
        std::pair<Cells, std::map<int, Cells>> out;
        const Tsv& t = table(things[ti].table);
        for (size_t i = 1; i < t.columns.size(); ++i)
            if (!t.labels[things[ti].row][i].empty()) out.first[t.columns[i]] = t.rows[things[ti].row].second[i];
        for (const auto& [a, r] : things[ti].anims) {
            const Tsv& an = table("animations");
            Cells& c = out.second[a];
            for (size_t i = 2; i < an.columns.size(); ++i)
                if (!an.labels[r][i].empty()) c[an.columns[i]] = an.rows[r].second[i];
        }
        cur = keep;
        return out;
    }
    // A thing of this mod's tables (or RESTool's files): its cells and its animations' cells, as its rows give them
    std::pair<Cells, std::map<int, Cells>> of_tables(const std::string& tbl, const std::string& ident) const {
        std::pair<Cells, std::map<int, Cells>> out;
        for (const auto& [t, tsv] : tables) {
            if (t != tbl && !(t == "animations" && tbl == "objects")) continue;
            const size_t key = col(*tsv, t == "objects" || t == "animations" ? "nvid" : "index");
            for (size_t ri = 0; ri < tsv->rows.size(); ++ri) {
                const auto& cells = tsv->rows[ri].second;
                if (trim(cells[key]) != ident) continue;
                Cells got;
                for (size_t ci = 0; ci < tsv->columns.size(); ++ci) {
                    const std::string& c = tsv->columns[ci];
                    if (c == "nvid" || c == "anim" || c == "index") continue;
                    const bool given = !tsv->given.empty() && tsv->given[ri][ci].first;
                    if (!cells[ci].empty() || given) got[c] = cells[ci];
                }
                if (t == "animations") {
                    int a = 0;
                    if (anim_index(cells[col(*tsv, "anim")], a))
                        for (const auto& [c, v] : got) out.second[a][c] = v;
                } else {
                    for (const auto& [c, v] : got) out.first[c] = v;
                }
            }
        }
        return out;
    }
    bool in_tables(const std::string& tbl, const std::string& ident) const {
        for (const auto& [t, tsv] : tables) {
            if (t != tbl) continue;
            const size_t key = col(*tsv, t == "objects" ? "nvid" : "index");
            for (const auto& row : tsv->rows)
                if (trim(row.second[key]) == ident) return true;
        }
        return false;
    }
    // The values of a thing applied (the game's, or an earlier mod's): every field of its record, every animation that is
    // not all zeros
    std::pair<Cells, std::map<int, Cells>> record_cells(const std::string& tbl, long long n) const {
        std::pair<Cells, std::map<int, Cells>> out;
        if (tbl == "objects") {
            const Object* ob = nullptr;
            for (const Object& o : st.res.objects)
                if (o.nvid == n) ob = &o;
            for (const Column& c : OBJECT_COLUMNS) {
                if (c.offset == OWN_FIELD) {   // kept beside the record: only where a mod gave it (the game's types have none)
                    const auto v = ob->own.find(c.name);
                    if (v != ob->own.end()) out.first[c.name] = cell_text(c.kind, v->second);
                    continue;
                }
                // a coloured type's picture is spelled apart (vid\\.\\.\\x.vid): its copy names the file plainly, which the
                // 621 rule takes - the copy gets a spelling of its own when it has a colour
                out.first[c.name] = cell_text(c.kind, c.offset == -1 ? ob->name : c.offset == -2 ? picture_plain(ob->image)
                                                                     : ob->fixed.substr(static_cast<size_t>(c.offset), static_cast<size_t>(c.size)));
            }
            for (int a = 0; a < 17; ++a) {
                bool any = false;
                for (size_t f = 0; f < std::size(ANIM_COLUMNS); ++f) any = any || u32(ob->fixed, OBJ_ANIMS + (f * 17 + a) * 4) != 0;
                if (!any) continue;
                for (const Column& c : ANIM_COLUMNS)
                    out.second[a][c.name] = cell_text(c.kind, ob->fixed.substr(OBJ_ANIMS + (static_cast<size_t>(c.offset) * 17 + a) * 4, 4));
            }
        } else if (tbl == "weapons") {
            for (const Column& c : WEAPON_COLUMNS)
                out.first[c.name] = cell_text(c.kind, st.res.weapons[static_cast<size_t>(n)].substr(static_cast<size_t>(c.offset), 4));
        } else {
            const Sound& s = st.res.sounds[static_cast<size_t>(n)];
            out.first["param"] = std::to_string(s.param);
            for (int i = 0; i < SOUND_FILES; ++i) out.first["file" + std::to_string(i + 1)] = from_cp1251(s.files[i]);
        }
        return out;
    }
    std::string where_of(size_t ti) const { return things[ti].shown + (things[ti].path.empty() ? "" : " (" + things[ti].path + ")"); }
    // This mod's thing's values with its base's taken in
    std::pair<Cells, std::map<int, Cells>> final_of(const std::string& tbl, const std::string& ident) {
        const auto key = std::make_pair(tbl, ident);
        if (done.count(key)) return done[key];
        const auto it = at.find(key);
        if (it == at.end()) return of_tables(tbl, ident);
        const auto loop = std::find(going.begin(), going.end(), key);
        if (loop != going.end()) {
            const Base* b = nullptr;
            for (const Base& x : bases)
                if (things[x.thing].table == going.back().first && things[x.thing].ident == going.back().second) b = &x;
            std::string chain;
            for (auto k = loop; k != going.end(); ++k) chain += (chain.empty() ? "" : ", ") + where_of(at[*k]);
            throw JsonFail{things[b->thing].shown + ": " + b->where + ": '" + b->value.text + "': the bases go round in a circle - " + chain};
        }
        going.push_back(key);
        for (const Base& x : bases)
            if (x.thing == it->second) take(x);
        going.pop_back();
        done[key] = own_cells(it->second);
        return done[key];
    }
    void take(const Base& b) {
        using mod_json::Value;
        const Thing& th = things[b.thing];
        const std::string what = th.table == "objects" ? "object type" : th.table == "weapons" ? "weapon" : "sound";
        const auto fail_b = [&](const std::string& words) { throw JsonFail{th.shown + ": " + b.where + ": " + words}; };
        const bool text = b.value.kind == Value::String;
        const std::string t = text ? b.value.text : "";
        const size_t colon = t.find(':');
        const std::string mod = colon == std::string::npos ? "" : t.substr(0, colon);
        const std::string rest = colon == std::string::npos ? "" : t.substr(colon + 1);
        std::pair<Cells, std::map<int, Cells>> base;
        if (text && colon != std::string::npos && mod == "game" && game_number(rest)) {
            long long n = 0;
            parse_int(rest, n);
            const bool ok = th.table == "objects" ? std::find(st.game_objects.begin(), st.game_objects.end(), n) != st.game_objects.end()
                                                  : n >= 0 && n < static_cast<long long>(th.table == "weapons" ? st.game_weapons : st.game_sounds);
            if (!ok) fail_b("'" + t + "': no " + what + " " + std::to_string(n) + " in the game");
            base = record_cells(th.table, n);
            if (th.table == "objects") base.first["countsAs"] = std::to_string(n);   // the game's type it counts as (578)
        } else if (text && colon != std::string::npos && mod != name && good_folder_name(mod) && good_id(rest)) {
            if (std::find(requires.begin(), requires.end(), mod) == requires.end())
                fail_b("'" + t + "': " + mod + " is not in depends (requires=) of this mod");
            const auto& ids = st.ids[table_of(th.table)];
            const auto it = ids.find(t);
            if (it == ids.end()) fail_b("'" + t + "': no " + what + " " + rest + " in " + mod);
            base = record_cells(th.table, it->second);
        } else if (text && (colon == std::string::npos || mod == name) && good_id(colon == std::string::npos ? t : rest)) {
            const std::string own = colon == std::string::npos ? t : rest;
            if (!at.count({th.table, own}) && !in_tables(th.table, own)) fail_b("'" + t + "': no " + what + " " + own + " in this mod");
            base = final_of(th.table, own);
            based.insert({th.table, own});   // a base is a use: its values reach the thing made from it
        } else {
            fail_b("'" + (text ? t : mod_json::what(b.value)) +
                   "': game:<number> (game:25), the name of a thing of this mod or <mod>:<name> of a mod in depends");
        }
        const size_t keep = cur;
        cur = th.file;
        {
            Tsv& tsv = table(th.table);
            for (const auto& [c, v] : base.first) {
                const size_t i = col(tsv, c);
                if (i < tsv.columns.size() && tsv.labels[th.row][i].empty()) {
                    tsv.rows[th.row].second[i] = v;
                    tsv.labels[th.row][i] = b.where;
                }
            }
        }
        for (const auto& [a, cells] : base.second) {
            const size_t r = anim_row(b.thing, a);
            Tsv& an = table("animations");
            for (const auto& [c, v] : cells) {
                const size_t i = col(an, c);
                if (an.labels[r][i].empty()) {
                    an.rows[r].second[i] = v;
                    an.labels[r][i] = b.where;
                }
            }
        }
        cur = keep;
    }
    void take_bases() {
        for (const Base& b : bases) final_of(things[b.thing].table, things[b.thing].ident);
    }
};

// The JSON files of a mod's things (res_tool.py json_files): objects\ first - those mod.json's "order" names first, in its
// order -, then weapons\ and sounds\, each by name; and the rows they give the tables, in that order (a Tsv per file and
// table), with the palette's rows and the names. False and `why` naming the file and the path in it.
inline bool read_json(const std::string& folder, const std::string& name, const std::vector<std::string>& requires, const State& st,
                      const std::vector<std::string>& order, std::vector<std::pair<std::string, Tsv>>& parts,
                      std::vector<ThingPalette>& palette, std::vector<ThingName>& names, std::string& why,
                      const std::vector<std::pair<std::string, const Tsv*>>& tables = {},
                      std::set<std::pair<std::string, std::string>>* based = nullptr,
                      std::vector<std::string>* warnings = nullptr) {
    JsonThings reader(st, name, requires);
    reader.tables = tables;
    std::vector<std::pair<std::string, std::string>> all;   // (kind, file name), every name checked first
    for (const char* sub : {"objects", "weapons", "sounds"}) {
        std::vector<std::string> files = json_names(folder + "\\" + sub);
        if (std::string(sub) == "objects") {
            std::vector<std::string> listed;
            for (const std::string& id : order) {
                const auto f = std::find_if(files.begin(), files.end(), [&id](const std::string& x) { return x.substr(0, x.size() - 5) == id; });
                if (f == files.end()) {
                    why = "mod.json: order: no objects\\" + id + ".json";
                    return false;
                }
                listed.push_back(*f);
            }
            for (const std::string& f : files)
                if (std::find(listed.begin(), listed.end(), f) == listed.end()) listed.push_back(f);
            files = listed;
        }
        for (const std::string& f : files) {
            if (!good_id(f.substr(0, f.size() - 5))) {
                why = std::string(sub) + "\\" + f + ": '" + f.substr(0, f.size() - 5) + "' is not a name (a letter or _ first, then letters, digits, _ - .)";
                return false;
            }
            all.emplace_back(sub, f);
        }
    }
    {
        for (const auto& [sub, f] : all) {
            const std::string stem = f.substr(0, f.size() - 5), shown = sub + "\\" + f;
            std::string data;
            mod_json::Value top;
            if (!read_file(folder + "\\" + shown, data)) {
                why = shown + ": cannot be read";
                return false;
            }
            if (!mod_json::read(data, shown, top, why)) return false;
            if (top.kind != mod_json::Value::Object) {
                why = shown + ": the file holds " + mod_json::what(top) + ", not an object { }";
                return false;
            }
            if (!check_format(top, shown, why)) return false;
            reader.shown = shown;
            reader.cur = reader.outs.size();
            reader.outs.emplace_back();
            reader.shown_of.push_back(shown);
            try {
                reader.thing(sub, top, stem, "", true);
            } catch (const JsonFail& e) {
                why = e.text;
                return false;
            }
        }
    }
    try {   // the bases, once every file is read: a thing of any of them may be one
        reader.take_bases();
    } catch (const JsonFail& e) {
        why = e.text;
        return false;
    }
    for (const auto& out : reader.outs)
        for (const char* t : {"objects", "animations", "weapons", "sounds"})
            for (const auto& [table, tsv] : out)
                if (table == t && !tsv.rows.empty()) parts.emplace_back(table, tsv);
    palette = reader.palette;
    names = reader.names;
    if (based) *based = reader.based;
    if (warnings) warnings->insert(warnings->end(), reader.warnings.begin(), reader.warnings.end());
    return true;
}

// The mod's new types whose names are most like `id` (the longest same start, at least 3 letters and half the longer
// name): those a mistyped name probably meant. In the order the mod adds them.
inline std::vector<std::string> named_like(const std::string& id, const std::vector<std::pair<std::string, int>>& types) {
    std::vector<std::string> out;
    size_t best = 0;
    for (const auto& [type, n] : types) {
        size_t k = 0;
        while (k < id.size() && k < type.size() && id[k] == type[k]) ++k;
        if (k < 3 || 2 * k < (std::max)(id.size(), type.size()) || k < best) continue;
        if (k > best) out.clear();
        best = k;
        out.push_back(type);
    }
    return out;
}

// The rows of a mod's palette.tsv, colours.tsv or events.tsv, the [Units] keys of its lang\<code>\strings.ini and its
// icons\*.png name its types; a name that is none of the types it adds does nothing (mods.cpp reads them for the mod's
// own types only). The report's warnings for those, after the mod's other lines ("<mod>:<name>: <file>:<line>: ...").
inline void side_file_warnings(const std::string& folder, const std::string& name, const std::vector<std::pair<std::string, int>>& types,
                               std::vector<std::string>& out) {
    const auto known = [&types](const std::string& id) {
        for (const auto& [type, n] : types)
            if (type == id) return true;
        return false;
    };
    const auto like = [&types](const std::string& id) {
        std::string list;
        for (const std::string& t : named_like(id, types)) list += (list.empty() ? "; named like it: " : ", ") + t;
        return list;
    };
    for (const char* table : {"palette", "colours", "events"}) {
        const std::string file = std::string(table) + ".tsv";
        Tsv tsv;
        std::string why;
        if (!is_file(folder + "\\" + file) || !read_tsv(folder + "\\" + file, file, tsv, why)) continue;
        const size_t key = static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), "nvid") - tsv.columns.begin());
        if (key == tsv.columns.size()) continue;
        std::map<std::string, int> first;
        for (const auto& [line, cells] : tsv.rows) {
            const std::string id = trim(cells[key]);
            if (!id.empty() && !known(id))
                out.push_back(name + ":" + id + ": " + file + ":" + std::to_string(line) + ": no type " + id + " in this mod - the row does nothing" + like(id));
            else if (!id.empty() && first.count(id))   // a thing said twice in one table: the later row is taken, as before
                out.push_back(name + ":" + id + ": " + file + ":" + std::to_string(line) + ": a row of " + id + " again (also " + file + ":" +
                              std::to_string(first[id]) + ") - the later is taken; a thing is said once");
            first.emplace(id, line);
        }
    }
    for (const std::string& code : mod_folders_any(folder + "\\lang")) {
        const std::string shown = "lang\\" + code + "\\strings.ini";
        std::string text, section;
        if (!read_file(folder + "\\" + shown, text)) continue;
        if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
        int number = 0;
        std::map<std::string, int> first;
        for (size_t a = 0; a < text.size();) {   // as mods.cpp's read_units
            size_t b = text.find('\n', a);
            if (b == std::string::npos) b = text.size();
            const std::string line = trim(text.substr(a, b - a));
            a = b + 1;
            ++number;
            if (line.empty() || line[0] == ';') continue;
            if (line[0] == '[') {
                section = lower(line);
                continue;
            }
            const size_t eq = line.find('=');
            if (section != "[units]" || eq == std::string::npos) continue;
            const std::string id = trim(line.substr(0, eq));
            if (!id.empty() && !known(id))
                out.push_back(name + ":" + id + ": " + shown + ":" + std::to_string(number) + ": no type " + id +
                              " in this mod - the name is never shown" + like(id));
            else if (!id.empty() && first.count(id))
                out.push_back(name + ":" + id + ": " + shown + ":" + std::to_string(number) + ": a name of " + id + " again (also " + shown +
                              ":" + std::to_string(first[id]) + ") - the later is taken; a thing is said once");
            first.emplace(id, number);
        }
    }
    std::vector<std::string> icons;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((folder + "\\icons\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {   // the name's own end (the pattern also takes a short name's)
            const std::string f = fd.cFileName;
            if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.size() > 4 && lower(f.substr(f.size() - 4)) == ".png") icons.push_back(f);
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    std::sort(icons.begin(), icons.end(), [](const std::string& x, const std::string& y) {
        return lower(x) != lower(y) ? lower(x) < lower(y) : x < y;
    });
    for (const std::string& f : icons) {
        const std::string id = f.substr(0, f.size() - 4);
        bool used = false;   // the game opens icons\<name>.png: Windows' names, case ignored
        for (const auto& [type, n] : types) used = used || lower(type) == lower(id);
        if (!used) out.push_back(name + ":" + id + ": icons\\" + f + ": no type " + id + " in this mod - the picture is never shown" + like(id));
    }
}

// A thing's palette or name in a language given both by a JSON file and by palette.tsv or a lang\<code>\strings.ini: a
// mistake naming both places (res_tool.py json_doubles) - inside one mod a thing is said once. A part's own "-" (no
// "palette" of its own) is no palette given: palette.tsv may offer the part.
inline bool json_doubles(const std::string& folder, const std::vector<ThingPalette>& palette, const std::vector<ThingName>& names, std::string& why) {
    Tsv tsv;
    std::string ignored;
    if (is_file(folder + "\\palette.tsv") && read_tsv(folder + "\\palette.tsv", "palette.tsv", tsv, ignored)) {
        const size_t key = static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), "nvid") - tsv.columns.begin());
        if (key != tsv.columns.size())
            for (const auto& [line, cells] : tsv.rows)
                for (const ThingPalette& p : palette)
                    if (!p.where.empty() && p.id == trim(cells[key])) {
                        why = p.where + ": " + p.id + " has a row in palette.tsv:" + std::to_string(line) +
                              " too - a thing's place in the palette is given once, in palette.tsv or in its JSON file";
                        return false;
                    }
    }
    for (const std::string& code : mod_folders_any(folder + "\\lang")) {
        std::string text, section;
        if (!read_file(folder + "\\lang\\" + code + "\\strings.ini", text)) continue;
        if (text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);
        int number = 0;
        for (size_t a = 0; a < text.size();) {   // as mods.cpp's read_units
            size_t b = text.find('\n', a);
            if (b == std::string::npos) b = text.size();
            const std::string line = trim(text.substr(a, b - a));
            a = b + 1;
            ++number;
            if (line.empty() || line[0] == ';') continue;
            if (line[0] == '[') {
                section = lower(line);
                continue;
            }
            const size_t eq = line.find('=');
            if (section != "[units]" || eq == std::string::npos) continue;
            for (const ThingName& n : names)
                if (n.lang == code && n.id == trim(line.substr(0, eq))) {
                    why = n.where + ": " + n.id + " has a name in lang\\" + code + "\\strings.ini:" + std::to_string(number) +
                          " too - a thing's name in a language is given once, in strings.ini or in its JSON file";
                    return false;
                }
        }
    }
    return true;
}

// The game's car a type a mod gave carRole works as (car_roles.cpp): 45, the ammunition car, 85, the repair car, 0 none -
// only a car on the rails (B_Engine) is one.
inline int car_role_of(const Object& ob) {
    const auto v = ob.own.find("carRole");
    if (v == ob.own.end() || v->second.size() != 4 || u32(ob.fixed, 4) != 21) return 0;
    const uint32_t role = u32(v->second, 0);
    return role == 1 ? 45 : role == 2 ? 85 : 0;
}

// The game's type a new type counts as in the scripts' lists (countsAs, car_roles.cpp VID_BASE; 578): the number its
// base ends in, or written; 0 none - also a number that is no type of the game's (not below POOL_FIRST).
inline int counts_as_of(const Object& ob) {
    const auto v = ob.own.find("countsAs");
    if (v == ob.own.end() || v->second.size() != 4) return 0;
    const int n = static_cast<int>(u32(v->second, 0));
    return n > 0 && n < POOL_FIRST ? n : 0;
}

// A picture's time a frame (its HEAD's frameSpeed, ms; docs/dev/formats.md) from the file's first bytes: 0 when its HEAD
// is not in them or cannot be read (res_tool.py vid_frame_speed).
inline int vid_frame_speed(const std::string& data) {
    if (data.size() < 12 || data.compare(0, 4, "RES ") != 0 || data.compare(8, 4, "VID ") != 0) return 0;
    for (uint64_t o = 12; o + 12 <= data.size();) {
        const uint32_t size = u32(data, static_cast<size_t>(o + 4)), flags = u32(data, static_cast<size_t>(o + 8));
        if (data.compare(static_cast<size_t>(o), 4, "HEAD") == 0) {
            const uint64_t r = o + ((flags & 0x80000000u) ? 20 : 12);
            if (r + 8 > data.size() || u32(data, static_cast<size_t>(r)) < 4) return 0;
            return static_cast<uint8_t>(data[static_cast<size_t>(r + 6)]) | static_cast<uint8_t>(data[static_cast<size_t>(r + 7)]) << 8;
        }
        o += 8 + static_cast<uint64_t>(size) + (size & 1);
    }
    return 0;
}

// The report's lines of how often the guns of a mod's new car fire (587 step 2; res_tool.py fire_lines, the same rule;
// docs/dev/mods.md "How often a car's gun fires"). The gun counts its reloadTime down only on its own picture's steps
// (Object_Update 0x446700: on each frameSpeed tick of its VID, by the time since its last) and is busy while its FIGHT
// plays; it fires only when its car asks, on the car's own picture's steps (Engine_UpdateAttack 0x408040 ->
// Object_UpdateAttack 0x44b4f0). So a shot comes every max(reloadTime rounded up to the gun's step, FIGHT's frames x the
// gun's step), rounded up to the car's step - said when that is more than a tenth slower than reloadTime (a quick gun's;
// a reloadTime of 0 is no gun's). `picture_of(n)`: the file of a type's picture to read, "" none.
template <class PictureOf>
inline void fire_lines(State& st, const std::string& name, const std::map<std::string, int>& own_objects,
                       const PictureOf& picture_of, std::vector<std::string>& out) {
    const size_t weapon_at = static_cast<size_t>(find_column(OBJECT_COLUMNS, std::size(OBJECT_COLUMNS), "weaponIndex")->offset);
    std::map<int, const Object*> types;
    for (const Object& ob : st.res.objects) types[ob.nvid] = &ob;
    std::map<int, std::string> mine;
    for (const auto& [id, n] : own_objects) mine[n] = id;
    const auto weapon_of = [&](int n) {
        const auto t = types.find(n);
        if (t == types.end()) return -1;
        const int w = static_cast<int32_t>(u32(t->second->fixed, weapon_at));
        return w > 0 && static_cast<size_t>(w) < st.res.weapons.size() ? w : -1;
    };
    std::map<std::string, int>& speeds = st.frame_speeds;   // a picture read once a merge, its head only
    const auto speed = [&](int n) {
        const std::string p = picture_of(n);
        if (p.empty()) return 0;
        const auto known = speeds.find(p);
        if (known != speeds.end()) return known->second;
        std::string data;
        return speeds[p] = read_head(p, VID_HEAD_READ, data) ? vid_frame_speed(data) : 0;
    };
    std::map<int, std::string> lines;
    for (const auto& [id, n] : own_objects) {
        const auto car = types.find(n);
        if (car == types.end() || u32(car->second->fixed, 4) != 21) continue;
        std::vector<int> guns;
        const int link = static_cast<int32_t>(u32(car->second->fixed, 0x4c));
        if (link > 0 && weapon_of(link) > 0) guns.push_back(link);
        else if (weapon_of(n) > 0) guns.push_back(n);
        int again = 0, whole = 0;
        for (const int g : gun_chain(types, n, again, whole))
            if (weapon_of(g) > 0) guns.push_back(g);
        std::string line;
        for (const int g : guns) {
            const int reload = (std::max)(0, static_cast<int32_t>(u32(st.res.weapons[static_cast<size_t>(weapon_of(g))], 0x20)));
            if (reload <= 0) continue;   // no gun's
            const int step = speed(n), own_step = speed(g);
            if (step <= 0 || own_step <= 0) continue;
            const int frames = (std::max)(0, static_cast<int32_t>(u32(types[g]->fixed, OBJ_ANIMS + 8 * 4)));
            // in 64 bits: a mod's reloadTime or FIGHT frames may be as large as an int holds (623; Python does not overflow)
            const long long ready = (std::max)((static_cast<long long>(reload) + own_step - 1) / own_step * own_step,
                                               static_cast<long long>(frames) * own_step);
            const long long every = (std::max)(1LL, (ready + step - 1) / step) * step;
            if (every * 10 <= static_cast<long long>(reload) * 11) continue;   // as the tables say, or near it: no line
            line += std::string(line.empty() ? "" : "; ") + (g == n ? "it" : "its gun " + (mine.count(g) ? mine[g] : shown_of(st, 0, g))) +
                    " fires about every " + std::to_string(every) + " ms - ready after " + std::to_string(ready) + " ms (reloadTime " +
                    std::to_string(reload) + ", FIGHT " + std::to_string(frames) + " frames, its picture's step " +
                    std::to_string(own_step) + " ms), then on the car's next picture step (every " + std::to_string(step) + " ms)";
        }
        if (!line.empty()) lines[n] = name + ":" + id + ": " + line;
    }
    for (const auto& [n, line] : lines) out.push_back(line);
}

// The report's lines of a mod's new types that the missions' lists do not take as any of the game's (res_tool.py
// counts_lines, the same rule; 587): a thing that can be hit - a unit, a car, a plane, a balloon, a building, a factory -
// with no countsAs and no role, and not a part of another type (linked on it, a gun of nextGun, thrown by an animation).
inline void counts_lines(const State& st, const std::string& name, const std::map<std::string, int>& own_objects,
                         std::vector<std::string>& out) {
    std::set<int> mine, parts;   // this mod's new types, and those of them another type makes as its part
    for (const auto& [id, n] : own_objects) mine.insert(n);
    if (mine.empty()) return;
    const auto part = [&](uint32_t v) {
        if (mine.count(static_cast<int32_t>(v))) parts.insert(static_cast<int32_t>(v));
    };
    for (const Object& ob : st.res.objects) {
        part(u32(ob.fixed, 0x4c));
        for (int a = 0; a < 17; ++a) part(u32(ob.fixed, OBJ_ANIMS + (5 * 17 + a) * 4));
        const auto next = ob.own.find("nextGun");
        if (next != ob.own.end() && next->second.size() == 4) part(u32(next->second, 0));
    }
    std::map<int, std::string> lines;
    for (const auto& [id, n] : own_objects)
        for (const Object& ob : st.res.objects) {
            if (ob.nvid != n || parts.count(n)) continue;
            const int cls = static_cast<int32_t>(u32(ob.fixed, 4));
            const bool hit = static_cast<int32_t>(u32(ob.fixed, 0x1c)) > 0 && (cls == 2 || cls == 3 || cls == 4 || cls == 21 || cls == 24 || cls == 26);
            if (!hit || counts_as_of(ob) || car_role_of(ob)) continue;
            lines[n] = name + ":" + id + ": " + (cls == 21 ? "counts as a unit of either side in the missions' lists, with no points and no hit points by difficulty - write countsAs (the game's type it stands for: 5 a locomotive, 20 a gun car ...) or make it from one (base)" : "counts as nothing in the missions' lists (who has won or lost, the points, the hit points by difficulty) - write countsAs (the game's type it stands for) or make it from one (base)");
        }
    for (const auto& [n, line] : lines) out.push_back(line);
}

// The report's lines of the types a mod gives carRole (res_tool.py car_role_lines, the same rule), by their numbers.
inline void car_role_lines(const State& st, const std::string& name, const std::map<std::string, int>& own_objects,
                           std::vector<std::string>& out) {
    std::map<int, std::string> mine, lines;
    for (const auto& [id, n] : own_objects) mine[n] = id;
    for (const Object& ob : st.res.objects) {
        const auto v = ob.own.find("carRole");
        const auto owner = st.owners.find("objects|" + std::to_string(ob.nvid) + "|carRole");
        if (v == ob.own.end() || owner == st.owners.end() || owner->second.mod != name || !u32(v->second, 0)) continue;
        const int as = car_role_of(ob);
        lines[ob.nvid] = name + ":" + (mine.count(ob.nvid) ? mine[ob.nvid] : shown_of(st, 0, ob.nvid)) + ": carRole: " +
                         (as == 45   ? "works as the ammunition car (VID 45)"
                          : as == 85 ? "works as the repair car (VID 85)"
                                     : "not a car on the rails (spriteClass B_Engine), so the value does nothing");
    }
    for (const auto& [n, line] : lines) out.push_back(line);
}

// A value OpenLocoland keeps beside a type's record, as a whole number or as a float; 0 where no mod gave one.
inline uint32_t own_u32(const Object& ob, const char* column) {
    const auto v = ob.own.find(column);
    return v != ob.own.end() && v->second.size() == 4 ? u32(v->second, 0) : 0;
}
inline float own_float(const Object& ob, const char* column) {
    const uint32_t bits = own_u32(ob, column);
    float f;
    std::memcpy(&f, &bits, 4);
    return f;
}

// The extra guns a car's type leads to by nextGun (car_guns.cpp), in their order, eight at most; `again` the type that is
// named a second time, where the list ends (0 none), `whole` a car (B_Engine) named as a gun, where it ends as well: it
// would be made with guns of its own, and two cars that name each other would make one another without an end.
inline std::vector<int> gun_chain(const std::map<int, const Object*>& types, int car, int& again, int& whole) {
    std::vector<int> out;
    again = whole = 0;
    for (auto at = types.find(car); at != types.end() && out.size() < 8;) {
        const int next = static_cast<int32_t>(own_u32(*at->second, "nextGun"));
        at = types.find(next);
        if (next <= 0 || at == types.end()) break;
        if (next == car || std::find(out.begin(), out.end(), next) != out.end()) {
            again = next;
            break;
        }
        if (u32(at->second->fixed, 4) == 21) {
            whole = next;
            break;
        }
        out.push_back(next);
    }
    return out;
}

// What minTargetHeight does on a type (res_tool.py min_target_height_words, the same words): it is asked of the type that
// fires - a weapon that aims at something (its kind) -, a value of 0 or less (or not a number) is none, above 1000 is 1000.
inline std::string min_target_height_words(const Res& res, const Object& ob) {
    const float h = own_float(ob, "minTargetHeight");
    if (!(h > 0) || !std::isfinite(h)) return "0 or less, or not a number, so the value does nothing";
    const uint32_t w = u32(ob.fixed, 0x34);
    if (w == 0 || w >= res.weapons.size() || u32(res.weapons[w], 0x00) == 0)
        return "it does not fire itself (its weapon aims at nothing), so the value does nothing - give it to the type that fires";
    // the number as the gun takes it, to a tenth (whole: no decimals) - counted in tenths, so both readers round alike
    const long tenths = static_cast<long>(std::floor(static_cast<double>(h < 1000 ? h : 1000) * 10 + 0.5));
    char px[32];
    if (tenths % 10) std::snprintf(px, sizeof px, "%ld.%ld", tenths / 10, tenths % 10);
    else std::snprintf(px, sizeof px, "%ld", tenths / 10);
    return std::string("it takes a target that is no flier only ") + px +
           " px or more above the ground under it, and never a train's car or what rides on one" + (h > 1000 ? " (above 1000 is taken as 1000)" : "");
}

// The guns a car's list names past the eight gun_chain takes (`chain` its eight), in their order - left out: the
// game makes eight extra guns at most. Ends where gun_chain would (a type named again, a car, no such type).
inline std::vector<int> guns_past_eight(const std::map<int, const Object*>& types, int car, const std::vector<int>& chain) {
    std::vector<int> out;
    if (chain.size() < 8) return out;
    for (auto at = types.find(chain.back()); at != types.end() && out.size() < 256;) {
        const int next = static_cast<int32_t>(own_u32(*at->second, "nextGun"));
        at = types.find(next);
        if (next <= 0 || at == types.end() || next == car || u32(at->second->fixed, 4) == 21 ||
            std::find(chain.begin(), chain.end(), next) != chain.end() || std::find(out.begin(), out.end(), next) != out.end())
            break;
        out.push_back(next);
    }
    return out;
}

// The report's lines of the types a mod gives a colour (591; res_tool.py colour_lines, the same rule), by their numbers:
// left out on a type the mod does not add, and on a unit (a class the game colours by army, or linked on one: mods.cpp
// plan_colours) unless colours.tsv says own for it - warnings, what the modder wrote and the game will not do; its picture
// is loaded apart for it, one copy for each picture and colour, COLOURS_MOST colours of one picture for all mods together
// (640: the most picture_apart spells; until 640 16, each copy's spelling two letters longer than the last and past
// MAX_PATH the game could not open it - in the rig the 104th of vid\151.vid, 636), and APART_MOST bytes of copies for all mods together: every copy of a game's picture, and of a mod's own
// picture every copy after its first (636) - past either a warning, the type keeps its picture's colours, the mod stays
// loaded. A type colours.tsv gives a game VID's number wears that VID's army colours in play (mods.cpp plan_colours): a
// warning, the colour kept (636).
constexpr size_t APART_MOST = size_t{32} << 20;
constexpr size_t COLOURS_MOST = 256;
inline bool coloured_class(uint32_t c) { return c == 2 || c == 4 || c == 5 || c == 21 || c == 26; }   // UNIT AVIA CANNON ENGINE BALLOON

// The spelling that loads a picture apart as its copy `copy` (0 .. COLOURS_MOST - 1): eight parts . before its file's name,
// part i ending in / when bit i of `copy` is set, else in \ (640). The engine keeps a picture by its name's bytes
// (World_LoadVid 0x4219eb, a strcmp: no case or separator folded), so each is a copy of its own, every one 16 letters
// longer than the plain name; Windows opens them all; none is colours.tsv's own single .\ (mods.cpp plan_colours), and a
// mod's cell never has a . part (621). Until 640 copy + 2 times .\, which passed MAX_PATH at about the 104th (636).
inline std::string picture_apart(const std::string& image, size_t copy) {
    const size_t slash = image.find_last_of("\\/");
    const size_t at = slash == std::string::npos ? 0 : slash + 1;
    std::string dots;
    for (size_t i = 0; i < 8; ++i) dots += (copy >> i & 1) ? "./" : ".\\";
    return image.substr(0, at) + dots + image.substr(at);
}

inline void colour_lines(State& st, const std::string& name, const std::string& folder, const std::map<std::string, int>& own_objects,
                         std::vector<std::string>& out) {
    std::map<int, std::string> mine;
    for (const auto& [id, n] : own_objects) mine[n] = id;
    std::map<int, Object*> types;
    for (Object& ob : st.res.objects) types[ob.nvid] = &ob;
    std::vector<int> given;
    for (const auto& [n, ob] : types) {
        const auto v = ob->own.find("colour");
        const auto owner = st.owners.find("objects|" + std::to_string(n) + "|colour");
        if (v != ob->own.end() && !v->second.empty() && owner != st.owners.end() && owner->second.mod == name) given.push_back(n);
    }
    if (given.empty()) return;
    std::set<int> parts;   // linked on a unit: a car's gun
    {
        std::map<int, const Object*> all(types.begin(), types.end());
        for (const auto& [n, ob] : types) {
            if (coloured_class(u32(ob->fixed, 4)) && static_cast<int32_t>(u32(ob->fixed, 0x4c)) > 0) parts.insert(static_cast<int32_t>(u32(ob->fixed, 0x4c)));
            int again = 0, whole = 0;
            if (u32(ob->fixed, 4) == 21)
                for (const int g : gun_chain(all, n, again, whole)) parts.insert(g);
        }
    }
    std::map<std::string, std::string> own_rows;   // colours.tsv: a type's choice, the later row taken (as mods.cpp)
    Tsv tsv;
    std::string why;
    if (is_file(folder + "\\colours.tsv") && read_tsv(folder + "\\colours.tsv", "colours.tsv", tsv, why)) {
        const size_t key = static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), "nvid") - tsv.columns.begin());
        const size_t value = static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), "colours") - tsv.columns.begin());
        if (key < tsv.columns.size())
            for (const auto& [line, cells] : tsv.rows) own_rows[trim(cells[key])] = value < cells.size() ? trim(cells[value]) : "";
    }
    for (const int n : given) {
        Object& ob = *types[n];
        const std::string value = ob.own.at("colour");
        const std::string called = mine.count(n) ? mine[n] : shown_of(st, 0, n);
        const std::string line = name + ":" + called + ": colour " + colour_text(value);
        const std::string left = "warning: " + name + ": " + called + ": colour " + colour_text(value) + " - left out";
        if (!mine.count(n)) {
            out.push_back(left + ": only a type a mod adds takes a colour - make one from it (\"base\": \"game:" + std::to_string(n) + "\")");
            ob.own.erase("colour");
            continue;
        }
        const auto row = own_rows.find(mine[n]);
        if ((coloured_class(u32(ob.fixed, 4)) || parts.count(n)) && (row == own_rows.end() || lower(row->second) != "own")) {
            out.push_back(left + ": a unit wears the armies' colours; write own for it in colours.tsv to give it one colour in every army");
            ob.own.erase("colour");
            continue;
        }
        const std::string plain = picture_plain(ob.image);
        if (plain.empty()) {
            out.push_back(line);
            continue;
        }
        const std::string image = from_cp1251(plain);
        const auto own_picture = st.own_pictures.find(lower(plain));
        long long source = 0;
        if (row != own_rows.end() && own_picture != st.own_pictures.end() && own_picture->second.second == name &&
            parse_int(row->second, source) && source > 0 && source < 1300)
            out.push_back("warning: " + name + ": " + called + ": colour " + colour_text(value) + " - colours.tsv gives it the army "
                          "colours of the game's " + std::to_string(source) + ": in play it wears them, not this colour (the editor "
                          "shows this one); write own for it, or no row");
        std::vector<int> shared;
        for (const int g : st.game_objects)
            if (g != n && types.count(g) && lower(picture_plain(types[g]->image)) == lower(plain)) shared.push_back(g);
        std::sort(shared.begin(), shared.end());
        shared.erase(std::unique(shared.begin(), shared.end()), shared.end());
        std::string listed;
        for (size_t i = 0; i < shared.size() && i < 6; ++i) listed += (i ? ", " : "") + std::to_string(shared[i]);
        if (shared.size() > 6) listed += " and " + std::to_string(shared.size() - 6) + " more";
        const auto copy = std::make_pair(lower(plain), value);
        if (const auto had = st.apart_copies.find(copy); had != st.apart_copies.end()) {   // the same picture in the same colour: one copy
            ob.image = had->second.second;
            out.push_back(shared.empty() ? line : line + " - its picture " + image + " is the game's " + listed + " too: the copy loaded apart for " + had->second.first);
            continue;
        }
        size_t copies = 0;   // its colours so far, all mods
        for (const auto& [k, v] : st.apart_copies) copies += k.first == lower(plain);
        if (copies >= COLOURS_MOST) {
            out.push_back(left + ": its picture " + image + " is loaded apart in " + std::to_string(COLOURS_MOST) + " colours already "
                          "(all mods), the most one picture takes - it keeps its picture's colours");
            ob.own.erase("colour");
            continue;
        }
        size_t bytes = 0;   // its size only: the picture is not read
        const std::string& g = st.game_folder;
        // by where the file is (636): a mod's own picture every copy after its first, from the mod's folder; else the game's
        // folder, every copy - shown by a game's type or not; a file found in neither stays unsized
        const bool own = own_picture != st.own_pictures.end();
        const bool sized = own ? copies > 0 && file_size(own_picture->second.first, bytes)
                               : !g.empty() && file_size(g + (g.back() == '\\' || g.back() == '/' ? "" : "\\") + plain, bytes);
        const std::string kb = std::to_string((bytes + 1023) / 1024) + " KB";
        const char* whose = !shared.empty() ? " is the game's too, and " : own ? " is loaded apart once more for it, and " : " is a file of the game's, and ";
        if (sized && st.res.apart + bytes > APART_MOST) {
            out.push_back(left + ": its picture " + image + " (" + kb + ")" + whose +
                          "the pictures loaded apart for the mods' colours would pass " + std::to_string(APART_MOST >> 20) + " MB (" +
                          std::to_string((st.res.apart + 1023) / 1024) + " KB taken, all mods) - it keeps its picture's colours");
            ob.own.erase("colour");
            continue;
        }
        if (sized) st.res.apart += bytes;   // the one sum: mods.cpp's limit line prints it (Res::apart)
        const std::string spelled = picture_apart(plain, copies);
        st.apart_copies[copy] = {name + ":" + called, spelled};
        ob.image = spelled;
        out.push_back(!shared.empty() ? line + " - its picture " + image + " is the game's " + listed + " too: loaded apart for it" + (sized ? " (" + kb + ")" : "")
                      : !sized ? line
                      : own ? line + " - its picture " + image + " loaded apart once more for it (" + kb + ")"
                            : line + " - its picture " + image + " is a file of the game's: loaded apart for it (" + kb + ")");
    }
}

// The report's lines of the types a mod gives nextGun, a gun's place, shotsPerShell, freeShots, ramHoldFire, spreadFire, nightLight
// (and which value: one that is neither 1 nor 2 is said to be drawn as without it), damagedPicture, minTargetHeight or bars
// (res_tool.py car_gun_lines, the same rule), by their numbers.
inline void car_gun_lines(const State& st, const std::string& name, const std::map<std::string, int>& own_objects,
                          std::vector<std::string>& out) {
    std::map<int, std::string> mine;
    for (const auto& [id, n] : own_objects) mine[n] = id;
    std::map<int, const Object*> types;
    for (const Object& ob : st.res.objects) types[ob.nvid] = &ob;
    const auto theirs = [&](int n, const char* column) {
        const auto owner = st.owners.find("objects|" + std::to_string(n) + "|" + column);
        return owner != st.owners.end() && owner->second.mod == name && own_u32(*types[n], column);
    };
    const auto called = [&](int n) { return mine.count(n) ? name + ":" + mine[n] : shown_of(st, 0, n); };
    std::set<int> led_to;   // the types some car's list has
    int again = 0, whole = 0;
    for (const auto& [n, ob] : types)
        if (u32(ob->fixed, 4) == 21)
            for (const int g : gun_chain(types, n, again, whole)) led_to.insert(g);
    for (const auto& [n, ob] : types) {
        const std::string shown = name + ":" + (mine.count(n) ? mine[n] : shown_of(st, 0, n));
        const bool car = u32(ob->fixed, 4) == 21;
        if (theirs(n, "nextGun")) {
            if (car) {
                std::string names, past;
                const std::vector<int> chain = gun_chain(types, n, again, whole);
                for (const int g : chain) names += (names.empty() ? "" : ", ") + called(g);
                const std::vector<int> cut = guns_past_eight(types, n, chain);
                for (const int g : cut) past += (past.empty() ? "" : ", ") + called(g);
                out.push_back(shown + ": nextGun: more guns on the car: " + (names.empty() ? "none" : names) +
                              (again ? "; " + called(again) + " is named again, so the list ends there" : "") +
                              (whole ? "; " + called(whole) + " is a car itself (spriteClass B_Engine), so the list ends there" : "") +
                              (cut.empty() ? "" : "; the list ends at eight - " + past + (cut.size() > 1 ? " are" : " is") + " left out"));
            } else if (!led_to.count(n)) {
                out.push_back(shown + ": nextGun: no car's list of guns leads to it, so the value does nothing");
            }
        }
        const std::string nowhere = "no car's list of guns leads to it, so the value does nothing";
        std::string place;
        for (const char* c : {"gunAhead", "gunRight", "gunUp", "gunFacing", "gunArc"})
            if (theirs(n, c)) place += (place.empty() ? "" : ", ") + std::string(c);
        if (!place.empty())
            out.push_back(shown + ": " + place + ": " + (led_to.count(n) ? "its place on the car whose list of guns names it" : nowhere));
        if (theirs(n, "shotsPerShell")) {
            const int belt = static_cast<int32_t>(own_u32(*ob, "shotsPerShell"));
            out.push_back(shown + ": shotsPerShell: " +
                          (led_to.count(n) ? std::to_string(belt < 1 ? 1 : belt > 64 ? 64 : belt) + " of its shots take one shell of its car's store"
                                           : nowhere));
        }
        if (theirs(n, "freeShots"))
            out.push_back(shown + ": freeShots: " + (led_to.count(n) ? "it takes no shells from its car's store" : nowhere));
        if (theirs(n, "ramHoldFire"))
            out.push_back(shown + ": ramHoldFire: " +
                          (car ? "the guns of its train leave the train it is to ram alone"
                               : "not a car on the rails (spriteClass B_Engine), so the value does nothing"));
        if (theirs(n, "spreadFire")) out.push_back(shown + ": spreadFire: on a train it leaves the targets of the train's other guns alone while it has another");
        if (theirs(n, "minTargetHeight")) out.push_back(shown + ": minTargetHeight: " + min_target_height_words(st.res, *ob));
        if (theirs(n, "nightLight")) {
            const int32_t night = static_cast<int32_t>(own_u32(*ob, "nightLight"));
            if (night == 1)
                out.push_back(shown + ": nightLight: 1: it belongs to the dark (a light gives back what the night took, a picture is seen " +
                              "while the street lamps are lit)");
            else if (night == 2)
                out.push_back(shown + ": nightLight: 2: an ordinary light by day that gives back what the night took (a picture: always seen)");
            else
                out.push_back(shown + ": nightLight: " + std::to_string(night) + " is neither 1 (by night only) nor 2 (an ordinary light by day, " +
                              "more by night), so it is drawn as without the field");
        }
        if (theirs(n, "damagedPicture"))
            out.push_back(shown + ": damagedPicture: drawn as " + called(static_cast<int32_t>(own_u32(*ob, "damagedPicture"))) +
                          " while it has half its life or less");
        if (theirs(n, "bars")) {
            const uint32_t bars = own_u32(*ob, "bars");
            out.push_back(shown + ": bars: " + (bars == 1 ? "always - with the key I and under the cursor"
                                                : bars == 2 ? "cursor - only under the cursor, not with the key I"
                                                            : "never - no bars"));
        }
    }
}

// One mod applied to `st` (in place); false with `fail` set when it has an error or a conflict.
// The report's lines of the types a mod gives syncWithParent (res_tool.py in_step_lines, the same rule): a part of a type
// that links it (linkNvid) starts on that type's frame, so the two animate in step (linked_phase.cpp); a type no type
// links is nobody's part, and the value does nothing there. In the order of the types' numbers; a parent of this mod
// named by its name, another as the report names it (shown_of).
inline void in_step_lines(const State& st, const std::string& name, const std::map<std::string, int>& own_objects,
                          std::vector<std::string>& out) {
    std::map<int, std::string> mine;
    for (const auto& [id, n] : own_objects) mine[n] = id;
    std::map<int, const Object*> asked;
    for (const Object& ob : st.res.objects) {
        const auto v = ob.own.find("syncWithParent");
        const auto owner = st.owners.find("objects|" + std::to_string(ob.nvid) + "|syncWithParent");
        if (v != ob.own.end() && owner != st.owners.end() && owner->second.mod == name) asked[ob.nvid] = &ob;
    }
    for (const auto& [n, ob] : asked) {
        if (!static_cast<int32_t>(u32(ob->own.at("syncWithParent"), 0))) continue;
        const std::string shown = name + ":" + (mine.count(n) ? mine[n] : shown_of(st, 0, n));
        std::set<int> parents;
        for (const Object& o : st.res.objects)
            if (static_cast<int32_t>(u32(o.fixed, 0x4c)) == n) parents.insert(o.nvid);
        if (parents.empty()) {
            out.push_back(shown + ": syncWithParent: no type links it (linkNvid) - it is nobody's part, so the value does nothing");
            continue;
        }
        std::string names;
        for (const int p : parents) names += (names.empty() ? "" : ", ") + (mine.count(p) ? name + ":" + mine[p] : shown_of(st, 0, p));
        out.push_back(shown + ": syncWithParent: starts on the frame of the type it is linked on (" + names + "); the two stay in step when their pictures change frame at the same pace (LocoFix.log says it for each pair)");
    }
}

// What a factory takes for a type, its `price` (a value OpenLocoland keeps beside the record): -1 when no mod gave one, or
// one below 0 - its build time in seconds is its price then, as the engine has it.
inline int own_price(const Object& ob) {
    const auto v = ob.own.find("price");
    if (v == ob.own.end() || v->second.size() != 4) return -1;
    const int price = static_cast<int32_t>(u32(v->second, 0));
    return price < 0 ? -1 : price;
}

// The report's lines of the types a mod gives a price of their own (res_tool.py price_lines, the same rule), in the order
// of their numbers.
inline void price_lines(const State& st, const std::string& name, const std::map<std::string, int>& own_objects,
                        std::vector<std::string>& out) {
    std::map<int, std::string> mine, lines;
    for (const auto& [id, n] : own_objects) mine[n] = id;
    for (const Object& ob : st.res.objects) {
        const auto v = ob.own.find("price");
        const auto owner = st.owners.find("objects|" + std::to_string(ob.nvid) + "|price");
        if (v == ob.own.end() || owner == st.owners.end() || owner->second.mod != name) continue;
        const std::string value = std::to_string(static_cast<int32_t>(u32(v->second, 0)));
        lines[ob.nvid] = name + ":" + (mine.count(ob.nvid) ? mine[ob.nvid] : shown_of(st, 0, ob.nvid)) + ": price: " +
                         (own_price(ob) < 0 ? value + " is below 0 - it costs its build time in seconds"
                                            : "it costs " + value + " in a factory, however long it takes to build");
    }
    for (const auto& [n, line] : lines) out.push_back(line);
}

inline bool apply_mod(State& st, const std::string& folder, const std::string& name, const std::vector<std::string>& requires,
                      int counts[4], Failure& fail, std::vector<std::pair<std::string, int>>& new_objects, const std::string& rel_folder = "") {
    const char* const TABLES[] = {"objects", "animations", "weapons", "sounds", "constants"};
    std::vector<std::string> slips;   // the mistakes that are only warnings (WARNINGS), for the report's lines
    struct File {
        std::string table;
        Tsv tsv;
        const Column* columns;
        size_t ncol;
        std::vector<std::string> keys;
        std::string file;   // objects.tsv ..., or the RESTool file the rows come from (tsv.given then names each cell)
    };
    const auto setup = [](File& f, const std::string& t) {
        f.table = t;
        f.columns = t == "objects" ? OBJECT_COLUMNS : t == "animations" ? ANIM_COLUMNS : t == "weapons" ? WEAPON_COLUMNS
                  : t == "sounds" ? SOUND_COLUMNS : CONSTANT_COLUMNS;
        f.ncol = t == "objects" ? std::size(OBJECT_COLUMNS) : t == "animations" ? std::size(ANIM_COLUMNS)
               : t == "weapons" ? std::size(WEAPON_COLUMNS) : t == "sounds" ? std::size(SOUND_COLUMNS) : 1;
        f.keys = t == "objects" ? std::vector<std::string>{"nvid"} : t == "animations" ? std::vector<std::string>{"nvid", "anim"}
                                                                   : std::vector<std::string>{"index"};
        f.file = f.tsv.file.empty() ? t + ".tsv" : f.tsv.file;
    };
    std::vector<File> files;
    for (const char* table : TABLES) {
        const std::string t = table, file = t + ".tsv", path = folder + "\\" + file;
        if (!is_file(path)) continue;
        File f;
        if (!read_tsv(path, file, f.tsv, fail.text)) return false;
        setup(f, t);
        for (std::string& c : f.tsv.columns)
            for (const ColumnAlias& a : COLUMN_ALIASES)
                if (t == a.table && c == a.restool) c = a.ours;
        for (size_t i = 0; i < f.tsv.columns.size(); ++i)
            if (std::find(f.tsv.columns.begin(), f.tsv.columns.begin() + i, f.tsv.columns[i]) != f.tsv.columns.begin() + i) {
                fail.text = file + ": the column " + f.tsv.columns[i] + " twice";
                return false;
            }
        for (size_t i = 0; i < f.tsv.columns.size();) {
            const std::string c = f.tsv.columns[i];
            if (std::find(f.keys.begin(), f.keys.end(), c) != f.keys.end() || find_column(f.columns, f.ncol, c)) {
                ++i;
                continue;
            }
            std::vector<std::string> names(f.keys.begin(), f.keys.end());
            for (size_t k = 0; k < f.ncol; ++k) names.push_back(f.columns[k].name);
            const std::string like = like_name(c, names);
            const std::string text = file + ": no column " + c + " in " + t + (like.empty() ? "" : " - " + like + "?");
            if (!warning_only(Slip::UnknownColumn)) {
                fail.text = text;
                return false;
            }
            slips.push_back(text + " - left out");   // the column dropped
            f.tsv.columns.erase(f.tsv.columns.begin() + static_cast<long>(i));
            for (auto& row : f.tsv.rows)
                if (i < row.second.size()) row.second.erase(row.second.begin() + static_cast<long>(i));
        }
        for (const std::string& k : f.keys)
            if (std::find(f.tsv.columns.begin(), f.tsv.columns.end(), k) == f.tsv.columns.end()) {
                fail.text = file + ": the key column " + k + " is missing";
                return false;
            }
        files.push_back(std::move(f));
    }
    // RESTool's files, instead of the tables or beside them: after a table's .tsv, what they give it
    std::vector<std::pair<std::string, Tsv>> restool;
    if (!read_restool(folder, restool, fail.text)) return false;
    for (auto& [t, tsv] : restool) {
        File f;
        f.tsv = std::move(tsv);
        setup(f, t);
        files.push_back(std::move(f));
    }
    // its JSON files after those (read_json): a part each of a file and a table, its cells named by their paths
    std::string ignored;
    const Manifest manifest = read_manifest(folder, ignored);
    std::vector<std::pair<std::string, Tsv>> json;
    std::vector<std::pair<std::string, const Tsv*>> others;   // the tables' and RESTool's rows, whose things a base may name
    for (const File& f : files) others.emplace_back(f.table, &f.tsv);
    std::set<std::pair<std::string, std::string>> based;   // the mod's things a base names (they are used)
    if (!read_json(folder, name, requires, st, manifest.order, json, st.palette, st.names, fail.text, others, &based, &slips)) return false;
    if (!json_doubles(folder, st.palette, st.names, fail.text)) return false;
    for (auto& [t, tsv] : json) {
        File f;
        f.tsv = std::move(tsv);
        setup(f, t);
        files.push_back(std::move(f));
    }
    const auto order = [&TABLES](const File& f) {
        return std::find_if(std::begin(TABLES), std::end(TABLES), [&f](const char* t) { return f.table == t; }) - std::begin(TABLES);
    };
    std::stable_sort(files.begin(), files.end(), [&order](const File& a, const File& b) { return order(a) < order(b); });
    const auto col_of = [](const Tsv& tsv, const std::string& c) {
        return static_cast<size_t>(std::find(tsv.columns.begin(), tsv.columns.end(), c) - tsv.columns.begin());
    };
    // the mod's own new objects, weapons and sounds: the names in their key column, numbered first, so any row can
    // name any of them
    std::map<std::string, int> own[3];
    std::vector<std::pair<std::string, std::string>> defined[3];   // the new names in the order added, each with its first row
    std::set<std::pair<int, std::string>> from_json;              // (table, name) defined in a JSON file
    for (const char* table : {"objects", "weapons", "sounds"}) {
        const std::string t = table;
        for (const File& f : files) {
            if (f.table != t) continue;
            const size_t k = col_of(f.tsv, f.keys[0]);
            for (size_t ri = 0; ri < f.tsv.rows.size(); ++ri) {
                const auto& [line, cells] = f.tsv.rows[ri];
                const std::string id = trim(cells[k]);
                long long n = 0;
                if (parse_int(id, n) || id.find(':') != std::string::npos) continue;
                if (!good_id(id)) {
                    const std::string label = f.tsv.given.empty() && f.tsv.labels.empty() ? f.keys[0] : t == "objects" ? "NVid" : t == "weapons" ? "weapon" : "sound";
                    fail.text = f.file + ":" + std::to_string(line) + ": " + label + " '" + id + "' is not a number nor a name";
                    return false;
                }
                auto& names = own[table_of(t)];
                const bool json_row = !f.tsv.labels.empty();
                const std::string place = !json_row ? f.file + ":" + std::to_string(line)
                                                    : f.file + (f.tsv.labels[ri][k].empty() ? "" : " (" + f.tsv.labels[ri][k] + ")");
                if (names.count(id)) {
                    if (json_row && !from_json.count({table_of(t), id})) {   // a name defined once: in a table or in a JSON file
                        std::string first;
                        for (const auto& [d, p] : defined[table_of(t)])
                            if (d == id) first = p;
                        fail.text = place + ": " + id + " is defined in " + first + " too - a name is defined once, in a table or in a JSON file";
                        return false;
                    }
                    continue;
                }
                defined[table_of(t)].emplace_back(id, place);
                if (json_row) from_json.insert({table_of(t), id});
                if (t == "objects") {
                    int number = 0;
                    if (!number_of(st, name + ":" + id, number, fail.text)) return false;
                    names[id] = number;
                    Object ob;
                    ob.nvid = number;
                    ob.fixed.assign(OBJ_FIXED, '\0');
                    st.res.objects.push_back(ob);
                    new_objects.emplace_back(id, number);
                } else if (t == "weapons") {
                    names[id] = static_cast<int>(st.res.weapons.size());
                    st.res.weapons.push_back(std::string(0x44, '\0'));
                } else {
                    names[id] = static_cast<int>(st.res.sounds.size());
                    st.res.sounds.push_back(Sound());
                }
            }
        }
    }
    // the report's lines after the mod's: what its manifest and folders keep for later, nDir below 1, the sizes taken
    // from pictures, then the warnings
    st.notes.clear();
    for (const std::string& slip : slips) st.notes.push_back("warning: " + name + ": " + slip);
    for (const std::string& note : manifest.notes) st.notes.push_back(name + ":" + note);
    {
        const auto every = manifest.keys.find("everymap");
        const auto asked = manifest.keys.find("openlocoland");
        if (every != manifest.keys.end() && every->second == "1" &&
            (asked == manifest.keys.end() || asked->second.empty() ||
             update_version::compare(asked_release(asked->second), asked_release(EVERY_MAP_SINCE)) < 0))
            st.notes.push_back("warning: " + name + ": mod.json: everyMap: OpenLocoland reads it since " + EVERY_MAP_SINCE +
                               " - v0.2.15-beta.4 and older do not load the mod (\"everyMap: no such key in a mod.json\"), with \"openlocoland\" or "
                               "without it, as they read every key before the version asked for; write \"openlocoland\": \"" +
                               EVERY_MAP_SINCE + "\" so that the mod says which version it needs");
    }
    int values = 0;
    // What the game takes in silence but nothing uses, for the report's lines after those (docs/dev/mods.md "Links the
    // report checks"): numbers that point at nothing, the mod's weapons and sounds no row names, the side files' names.
    std::vector<std::string> warnings;
    std::set<long long> used[3];   // the objects, weapons and sounds the mod's cells name
    // the mod's new types: which of sizeX, sizeY, sizeZ the mod gives (bits 1, 2, 4) and the picture each names, for
    // the sizes it leaves out (an empty cell, or a number below 0 such as -1), measured from that picture below
    struct Picture {
        std::string path;    // to read ("" when there is none to look at)
        std::string shown;   // as the report names it
        bool own = false;    // in the mod's folder (else the game's)
    };
    std::map<long long, int> sizes_given;
    std::map<long long, Picture> pictures;
    for (const File& f : files) {
        const std::string& t = f.table;
        const std::string& file = f.file;
        const int ref = t == "animations" ? 0 : table_of(t);
        for (size_t ri = 0; ri < f.tsv.rows.size(); ++ri) {
            const auto& [line, cells] = f.tsv.rows[ri];
            const std::string at = line ? file + ":" + std::to_string(line) : file;   // a JSON file's row: the file
            long long key = 0;
            int anim = 0;
            std::string why;
            const std::string& key_cell = cells[col_of(f.tsv, f.keys[0])];
            if (t != "constants") {
                if (!resolve(st, ref, key_cell, name, requires, own[ref], key, why)) {
                    fail.text = at + ": " + why;
                    return false;
                }
                if (t == "animations" && !anim_index(cells[col_of(f.tsv, "anim")], anim)) {
                    fail.text = at + ": animation is 0-16 or one of STAND, STOP_MOVE, GO, START_MOVE, L_ROTATE, R_ROTATE, "
                                     "OPEN, CLOSE, FIGHT, SALUT, STAND_OPEN, LOAD, UNLOAD, WOUND, BIRTH, DEATH, DEATH2, "
                                     "BUILD, HIT, LINK, LAZY, CLASH";
                    return false;
                }
            } else {
                const size_t n = st.res.constants.size() / 4;
                if (!parse_int(key_cell, key) || key < 0 || key >= static_cast<long long>(n)) {
                    fail.text = at + ": no constant " + trim(key_cell) + " (0-" + std::to_string(n - 1) + ")";
                    return false;
                }
            }
            long long ignored = 0;
            const bool numeric = parse_int(key_cell, ignored);
            Object* object = nullptr;
            std::string* weapon = nullptr;
            Sound* sound = nullptr;
            if (t == "objects" || t == "animations") {
                for (Object& ob : st.res.objects)
                    if (ob.nvid == key) object = &ob;
                if (!object || (numeric && std::find(st.game_objects.begin(), st.game_objects.end(), key) == st.game_objects.end())) {
                    fail.text = at + ": no object " + std::to_string(key) + " in the game (a mod's object is named, not numbered)";
                    return false;
                }
            } else if (t == "weapons" || t == "sounds") {
                const size_t count = t == "weapons" ? st.res.weapons.size() : st.res.sounds.size();
                const size_t game = t == "weapons" ? st.game_weapons : st.game_sounds;
                if (key < 0 || key >= static_cast<long long>(count) || (numeric && key >= static_cast<long long>(game))) {
                    fail.text = at + ": no " + t.substr(0, t.size() - 1) + " " + std::to_string(key) +
                                " in the game (a mod's is named, not numbered)";
                    return false;
                }
                if (t == "weapons") weapon = &st.res.weapons[static_cast<size_t>(key)];
                else sound = &st.res.sounds[static_cast<size_t>(key)];
            }
            std::string shown = std::to_string(key);
            bool mine = false;   // one of this mod's new things
            if (t != "constants") {
                for (const auto& [id, n] : own[ref])
                    if (n == key && !mine) {
                        shown = name + ":" + id;
                        mine = true;
                    }
                if (!mine) shown = shown_of(st, ref, key);
            }
            const std::string key_text = std::to_string(key) + (t == "animations" ? std::string("|") + ANIMATIONS[anim] : "");
            for (size_t ci = 0; ci < f.tsv.columns.size(); ++ci) {
                const std::string& c = f.tsv.columns[ci];
                // a RESTool row's cell: the line and field that give it
                // a RESTool or JSON row's cell: the line and field, or the path in the file, that give it
                const std::pair<int, std::string> given = f.tsv.given.empty() ? std::make_pair(0, std::string()) : f.tsv.given[ri][ci];
                const std::string path = f.tsv.labels.empty() ? std::string() : f.tsv.labels[ri][ci];
                const bool said = given.first || !path.empty();
                if (std::find(f.keys.begin(), f.keys.end(), c) != f.keys.end() || (cells[ci].empty() && !said)) continue;
                const std::string cat = given.first ? file + ":" + std::to_string(given.first) : at;
                const std::string label = given.first ? given.second : !path.empty() ? path : c;
                const Column* column = find_column(f.columns, f.ncol, c);
                std::string text = cells[ci];
                // a cell that names an object, a weapon or a sound
                int names_table = -1;
                for (const Reference& r : REFERENCES)
                    if (t == r.table && c == r.column) names_table = table_of(r.names);
                if (names_table >= 0) {
                    long long n = 0;
                    if (!resolve(st, names_table, text, name, requires, own[names_table], n, why)) {
                        fail.text = cat + ": " + label + " '" + cells[ci] + "': " + why;
                        return false;
                    }
                    if (!reference_number_ok(c, n)) {   // the engine and the drawing read it as an index (619)
                        fail.text = cat + ": " + label + " '" + cells[ci] + "': " + reference_number_why(names_table, n);
                        return false;
                    }
                    used[names_table].insert(n);
                    // a number is taken as it is (the game's); one the game does not have points at nothing
                    long long ignored_n = 0;
                    const std::string who = (mine ? shown : name + ":" + shown) + (t == "animations" ? std::string(" ") + ANIMATIONS[anim] : "");
                    const size_t dot = label.find_last_of('.');
                    if (parse_int(text, ignored_n) && label.substr(dot == std::string::npos ? 0 : dot + 1) != "base") {   // a base's numbers: what it names
                        if (names_table == 0 && n > 0 && std::find(st.game_objects.begin(), st.game_objects.end(), n) == st.game_objects.end())
                            warnings.push_back(who + ": " + cat + ": " + label + " " + std::to_string(n) + ": no object " + std::to_string(n) +
                                               " in the game - " + (c == "linkNvid" || c == "nextGun" ? "nothing is linked" : c == "damagedPicture" ? "it has no damaged look" : "nothing is thrown") +
                                               " (a mod's type is named, not numbered)");
                        else if (names_table == 1 && (n < 0 || n >= static_cast<long long>(st.game_weapons)))
                            warnings.push_back(who + ": " + cat + ": " + label + " " + std::to_string(n) + ": no weapon " + std::to_string(n) +
                                               " in the game (0-" + std::to_string(st.game_weapons - 1) + "; a mod's weapon is named)");
                        else if (names_table == 2 && (n < 0 || n >= static_cast<long long>(st.game_sounds)))
                            warnings.push_back(who + ": " + cat + ": " + label + " " + std::to_string(n) + ": no sound " + std::to_string(n) +
                                               " in the game (0-" + std::to_string(st.game_sounds - 1) + "; a mod's sound is named) - nothing is heard");
                    }
                    text = std::to_string(n);
                }
                // a size of one of the mod's new types: below 0 (-1) is not a size but "measure it", as an empty cell
                const int axis = t != "objects" || !mine ? -1 : c == "sizeX" ? 0 : c == "sizeY" ? 1 : c == "sizeZ" ? 2 : -1;
                if (axis >= 0) {
                    std::string probe, ignored;
                    float v = 0;
                    if (cell_bytes('f', 4, text, probe, ignored)) std::memcpy(&v, probe.data(), 4);
                    if (v < 0) continue;
                    sizes_given[key] |= 1 << axis;
                }
                if (column->kind == 't' && c != "name" && !text.empty()) {   // a file of the mod's own folder
                    if (const std::string bad = file_path_problem(text); !bad.empty()) {   // never outside it (621)
                        fail.text = cat + ": " + label + " '" + cells[ci] + "': " + bad;
                        return false;
                    }
                    std::string rel = text;
                    for (char& ch : rel)
                        if (ch == '/') ch = '\\';
                    const bool picture = t == "objects" && mine && c == "imageFile";
                    if (is_file(folder + "\\" + rel)) {
                        if (picture) pictures[key] = {folder + "\\" + rel, rel, true};
                        std::string wav;
                        if (t == "sounds" && read_head(folder + "\\" + rel, WAV_HEAD_READ, wav))
                            if (const std::string why_wav = wav_problem(wav, wav.size() == WAV_HEAD_READ); !why_wav.empty()) {
                                // a file that is no WAV is never heard: a warning (counted in the launcher's window of
                                // the mods, mods.cpp); another kind of WAV may still play - a line only
                                if (why_wav == WAV_NOT_WAV)
                                    warnings.push_back("warning: " + name + ": " + cat + ": " + label + " " + text + ": " + why_wav);
                                else
                                    warnings.push_back((mine ? shown : name + ":" + shown) + ": " + cat + ": " + label + " " + text + ": " + why_wav);
                            }
                        const size_t slash = folder.find_last_of('\\');
                        text = (rel_folder.empty() ? "mods\\" + folder.substr(slash == std::string::npos ? 0 : slash + 1) : rel_folder) +
                               "\\" + rel;
                        if (picture) st.own_pictures[lower(text)] = {folder + "\\" + rel, name};
                    } else {
                        if (picture) {
                            const std::string& g = st.game_folder;
                            pictures[key] = {g.empty() ? "" : g + (g.back() == '\\' || g.back() == '/' ? "" : "\\") + rel, rel, false};
                        }
                        text = rel;   // the game's file (or none) spelled with \ as the game's types and a JSON file's cell spell it (636)
                    }
                }
                std::string raw;
                if (column->kind == 'm') {   // damageVs: its targets named as a cell that names an object is
                    const auto type_of = [&](const std::string& t, long long& n, std::string& words) {
                        return resolve(st, 0, t, name, requires, own[0], n, words);
                    };
                    if (!damage_vs_bytes(text, type_of, raw, why)) {
                        fail.text = cat + ": " + label + " '" + cells[ci] + "': " + why;
                        return false;
                    }
                    for (size_t i = 0; i + 8 <= raw.size(); i += 8)
                        if (static_cast<int32_t>(u32(raw, i)) >= 0) used[0].insert(static_cast<int32_t>(u32(raw, i)));
                } else if (!cell_bytes(column->kind, column->size, text, raw, why)) {
                    fail.text = cat + ": " + label + " '" + cells[ci] + "': " + why;
                    return false;
                }
                // nDir below 1: the engine divided by it as the game started (BUGS.md F44). A new type of the mod's own
                // takes 1 - its picture read as one look; a type it does not add keeps its value. A line each in the report.
                if (t == "objects" && c == "nDir") {
                    const int32_t n_dir = static_cast<int32_t>(u32(raw, 0));
                    if (n_dir < 1) {
                        if (!mine) {
                            st.notes.push_back(name + ":" + shown + ": nDir " + std::to_string(n_dir) + " in " + cat + " is below 1 - its nDir " +
                                               std::to_string(static_cast<int32_t>(u32(object->fixed, 0x70))) + " kept");
                            continue;
                        }
                        put32(raw, 0, 1);
                        st.notes.push_back(shown + ": nDir " + std::to_string(n_dir) + ": one direction taken");
                    }
                }
                if (t == "objects" && c == "carRole" && u32(raw, 0) > 2) {   // ammo 1, repair 2: one of them
                    fail.text = cat + ": " + label + " '" + cells[ci] + "': one role, ammo or repair (0: none)";
                    return false;
                }
                if (t == "objects" && c == "bars" && u32(raw, 0) != 0 && u32(raw, 0) != 1 && u32(raw, 0) != 2 &&
                    u32(raw, 0) != 4) {   // always 1, cursor 2, never 4: one of them
                    fail.text = cat + ": " + label + " '" + cells[ci] + "': one of always, cursor or never (0: as the game decides)";
                    return false;
                }
                const std::string okey = t + "|" + key_text + "|" + c;
                const auto owner = st.owners.find(okey);
                const std::string what = shown + (t == "animations" ? std::string(" ") + ANIMATIONS[anim] : "");
                if (owner != st.owners.end() && owner->second.mod != name &&
                    std::find(requires.begin(), requires.end(), owner->second.mod) == requires.end()) {   // a mod may change what it requires
                    if (owner->second.bytes != raw) {
                        fail.other = owner->second.mod;
                        fail.text = t + " " + what + " " + c;
                        return false;
                    }
                } else {
                    if (said && owner != st.owners.end() && owner->second.mod == name && owner->second.bytes != raw) {   // RESTool's or a JSON file says it again
                        fail.text = cat + ": " + label + " '" + cells[ci] + "': this mod gives " + t + " " + what + " " + c + " another value already";
                        return false;
                    }
                    st.owners[okey] = {name, raw};
                }
                // into the record
                if (t == "objects") {
                    if (column->offset == -1) object->name = raw;
                    else if (column->offset == -2) object->image = raw;
                    else if (column->offset == OWN_FIELD) object->own[c] = raw;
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
                if (!(t == "objects" && c == "countsAs")) ++values;   // a base gives it to every copy: not one of the report's values
            }
        }
    }
    // A new type with no frames in any of its 17 animations - a type made only in objects.tsv, without an animation row -
    // stands in STAND 1, one frame a direction: the engine shows a type with none in its frame 0 whichever way it is
    // turned (Vid_Read leaves every animation 0 frames a direction, Object_SetDirection adds the direction times that),
    // while its picture holds a look for each of its nDir directions (docs/dev/mods.md "Turning, shadow and where the
    // object stands"; a modder's tree of nDir 5 on Discord, 2026-12-03, kept frame 0 once placed). Of nDir 1 it is the
    // same frame 0 as before. Not an owner's value: a mod that requires this one may give the type its animations.
    st.standing.clear();
    for (const auto& [id, n] : own[0])
        for (Object& ob : st.res.objects) {
            if (ob.nvid != n) continue;
            if (static_cast<int32_t>(u32(ob.fixed, 0x70)) < 1) {   // no nDir given: 0, which the engine divided by (F44)
                put32(ob.fixed, 0x70, 1);
                st.notes.push_back(name + ":" + id + ": no nDir: one direction taken");
            }
            bool frames = false;
            for (size_t a = 0; a < 17; ++a) frames = frames || u32(ob.fixed, OBJ_ANIMS + a * 4) != 0;
            if (!frames) {
                put32(ob.fixed, OBJ_ANIMS, 1);
                st.standing.push_back(id);
            }
        }
    // A new type's sizes the mod leaves out are measured from its picture (vid_sizes.h; docs/dev/mods.md "Sizes from the
    // picture"), each of the three on its own, in the looks it stands in: its nDir directions, the frames a direction of
    // its first animation with frames apart. A picture that cannot be measured leaves the game's bush's 30 20 30. Not
    // an owner's value, as STAND 1: a mod that requires this one may give the sizes. A line each in the report.
    const size_t ndir_at = static_cast<size_t>(find_column(OBJECT_COLUMNS, std::size(OBJECT_COLUMNS), "nDir")->offset);
    for (const auto& [id, n] : own[0]) {
        const int given = sizes_given.count(n) ? sizes_given[n] : 0;
        if (given == 7) continue;
        Object* ob = nullptr;
        for (Object& o : st.res.objects)
            if (o.nvid == n) ob = &o;
        int step = 0;
        for (size_t a = 0; a < 17 && !step; ++a) step = static_cast<int>(u32(ob->fixed, OBJ_ANIMS + a * 4));
        vid_sizes::Sizes s;
        std::string why, data;
        bool measured = false;
        const auto p = pictures.find(n);
        if (p == pictures.end()) why = "it names no picture (imageFile)";
        else if (p->second.path.empty() || !read_file(p->second.path, data)) why = "no such file";
        else measured = vid_sizes::measure(data, static_cast<int>(u32(ob->fixed, ndir_at)), step, s, why);
        const int value[3] = {s.x, s.y, s.z};
        const char* const names[3] = {"sizeX", "sizeY", "sizeZ"};
        std::string list;
        for (int a = 0; a < 3; ++a) {
            if (given & (1 << a)) continue;
            const float v = static_cast<float>(value[a]);
            std::memcpy(&ob->fixed[0x10 + 4 * static_cast<size_t>(a)], &v, 4);
            list += (list.empty() ? "" : ", ") + std::string(names[a]) + " " + std::to_string(value[a]);
        }
        if (!given) list = "sizes " + std::to_string(s.x) + " " + std::to_string(s.y) + " " + std::to_string(s.z);
        std::string note = name + ":" + id + ": " + list;
        if (measured) {
            note += std::string(" from ") + (p->second.own ? "its picture " : "the game's picture ") + p->second.shown;
            if (!s.heights && !(given & 4)) note += " (no heights of its pixels: sizeZ is how far it reaches above its middle)";
        } else {
            note += " (a bush's) - " + (p == pictures.end() ? why : "its picture " + p->second.shown + " cannot be measured: " + why);
        }
        st.notes.push_back(note);
    }
    // A new type with no picture, from itself or its base, that links another: the game makes no object of it (no VID for
    // its number), so its part is never made either - a modder's tree, 2026-12-22, whose part written in place had only
    // flags lost its light by day as well. A warning, as res_tool.py.
    const size_t link_at = static_cast<size_t>(find_column(OBJECT_COLUMNS, std::size(OBJECT_COLUMNS), "linkNvid")->offset);
    for (const auto& [id, n] : own[0]) {
        if (pictures.count(n)) continue;
        int32_t link = 0;
        for (const Object& o : st.res.objects)
            if (o.nvid == n) link = static_cast<int32_t>(u32(o.fixed, link_at));
        if (!link) continue;
        std::string linked = std::to_string(link);
        for (const auto& [lid, ln] : own[0])
            if (static_cast<int32_t>(ln) == link) {
                linked = lid;
                break;
            }
        warnings.push_back(name + ":" + id + ": it has no picture (imageFile) - the game makes no object of it, so what it "
                           "links (" + linked + ") is never made either; give it a picture or a base that has one "
                           "(\"base\": \"game:583\")");
    }
    // A weapon or a sound the mod names and no row of it uses is taken in silence and does nothing: a type takes a
    // weapon by its weaponIndex (its lifeTime too), an animation a sound by its sfx. A type named like it is likely the
    // one meant (a modder's weapon glowing_flowers_light_begin for the type glowing_flowers_light_start, To_do 6.12).
    for (const auto& [id, where] : defined[1]) {
        if (used[1].count(own[1][id]) || based.count({"weapons", id})) continue;
        std::string line = name + ":" + id + ": " + where + ": no type of this mod takes this weapon (a type takes a weapon by its "
                           "weaponIndex) - its values do nothing";
        for (const std::string& t : named_like(id, new_objects)) {
            int weapon = 0;
            for (const Object& ob : st.res.objects)
                if (ob.nvid == own[0][t]) weapon = static_cast<int32_t>(u32(ob.fixed, 0x34));
            std::string w = std::to_string(weapon);
            for (const auto& [wid, wn] : own[1])
                if (wn == weapon) w = wid;
            line += (line.find("; named like it: ") == std::string::npos ? "; named like it: " : ", ") + t + " (weaponIndex " + w + ")";
        }
        warnings.push_back(line);
    }
    for (const auto& [id, where] : defined[2]) {
        if (used[2].count(own[2][id]) || based.count({"sounds", id})) continue;
        std::string line = name + ":" + id + ": " + where + ": no animation of this mod plays this sound (an animation takes a sound "
                           "by its sfx) - it is never heard";
        for (const std::string& t : named_like(id, new_objects)) line += (line.find("; named like it: ") == std::string::npos ? "; named like it: " : ", ") + t;
        warnings.push_back(line);
    }
    in_step_lines(st, name, own[0], warnings);
    price_lines(st, name, own[0], warnings);
    car_role_lines(st, name, own[0], warnings);
    counts_lines(st, name, own[0], warnings);
    // a type's picture: this mod's own as it named it, else the game's (or an earlier mod's) under the game folder
    fire_lines(st, name, own[0], [&](int n) -> std::string {
        const auto p = pictures.find(n);
        if (p != pictures.end()) return p->second.path;
        for (const Object& o : st.res.objects)
            if (o.nvid == n && !o.image.empty() && !st.game_folder.empty())
                return st.game_folder + (st.game_folder.back() == '\\' || st.game_folder.back() == '/' ? "" : "\\") + o.image;
        return std::string();
    }, warnings);
    car_gun_lines(st, name, own[0], warnings);
    colour_lines(st, name, folder, own[0], warnings);
    side_file_warnings(folder, name, new_objects, warnings);
    // New things of the same names as those of a mod applied before: no conflict - each mod's stay its own, a:car and
    // b:car, both in the game, and a mod's own script's GetModVid("car") is its own -, but a map's script's
    // GetModVid("car") without the mod's name finds neither (0, mods.cpp).
    // A warning for each such mod, naming both and the names (docs/dev/mods.md "Several mods together").
    st.same_names = 0;
    {
        static const char* const kinds[3] = {" (an object type)", " (a weapon)", " (a sound)"};
        std::map<std::string, std::vector<std::pair<int, std::string>>> same;   // the other mod -> its tables and names
        for (int i = 0; i < 3; ++i)
            for (const auto& [full, n] : st.ids[i]) {
                const size_t c = full.find(':');
                if (c != std::string::npos && full.compare(0, c, name) != 0 && own[i].count(full.substr(c + 1)))
                    same[full.substr(0, c)].push_back({i, full.substr(c + 1)});
            }
        for (auto& [other, things] : same) {
            std::sort(things.begin(), things.end());
            std::string list, object;
            for (const auto& [i, id] : things) {
                list += (list.empty() ? "" : ", ") + id + kinds[i];
                if (i == 0 && object.empty()) object = id;
            }
            const std::string first = things[0].second;
            std::string line = "warning: " + name + ": " + list + " - the mod " + other + " has the same name" +
                               (things.size() > 1 ? "s" : "") + ": both mods' things are in the game, each named by its mod (" +
                               other + ":" + first + " and " + name + ":" + first + ")";
            if (!object.empty())
                line += "; a map's script's GetModVid(\"" + object + "\") without the mod's name finds neither (0) - write GetModVid(\"" +
                        other + ":" + object + "\") or GetModVid(\"" + name + ":" + object + "\")";
            warnings.push_back(line);
            ++st.same_names;
        }
    }
    st.notes.insert(st.notes.end(), warnings.begin(), warnings.end());
    for (int i = 0; i < 3; ++i)
        for (const auto& [id, n] : own[i]) st.ids[i][name + ":" + id] = n;
    counts[0] = static_cast<int>(own[0].size());
    counts[1] = static_cast<int>(own[1].size());
    counts[2] = static_cast<int>(own[2].size());
    counts[3] = values;
    return true;
}

inline std::vector<std::string> split_list(const std::string& s) {
    std::vector<std::string> out;
    size_t a = 0;
    while (a <= s.size()) {
        size_t b = s.find(',', a);
        if (b == std::string::npos) b = s.size();
        const std::string item = trim(s.substr(a, b - a));
        if (!item.empty()) out.push_back(item);
        a = b + 1;
    }
    return out;
}

// Every mod of `mods_dir` on top of `res`, each after the mods its requires= names: the report's results, one per
// mod folder in the folders' order, and `applied` the mods applied in the order they were; `res` holds the mods that
// applied and `numbers` (the table of an earlier merge, whose numbers stay) the numbers of every name now.
// An OpenLocoland version read as the launcher's update check reads the game's own (update_version.h; res_tool.py
// release_of): "v0.2.15-beta.3-2-gabc" and the shown "v0.2.15-beta.3 (2-gabc)" (version_text.h) are 0.2.15-beta.3, a
// pre-release below the release it leads to (0.2.15-beta.2 < 0.2.15-beta.3 < 0.2.15). Not valid for a build without
// a version ("dev", a commit), which takes every mod.
inline update_version::Version release_of(const std::string& version) {
    const std::string v = trim(version);
    return update_version::parse(v.substr(0, v.find(' ')));
}

// The commits a build is after its tag: "v0.2.15-beta.4-128-gabc" and the shown "v0.2.15-beta.4 (128-gabc)" 128; a
// tag itself (or "-0-g...") 0.
inline int commits_after(const std::string& version) {
    const std::string v = trim(version);
    for (size_t i = 0; i < v.size(); ++i) {
        if (v[i] != '-' && v[i] != '(') continue;
        size_t j = i + 1;
        long long n = 0;
        while (j < v.size() && update_version::digit(v[j]) && j - i <= 9) n = n * 10 + (v[j++] - '0');
        if (j > i + 1 && j + 1 < v.size() && v[j] == '-' && v[j + 1] == 'g') return static_cast<int>(n);
    }
    return 0;
}

// The game's own version as a mod's "openlocoland" is compared with it (changes.md 560): release_of, except that a
// build between tags of test versions counts as the next one - v0.2.15-beta.4-128-g... holds what beta.5 will, and is
// what is tested before it - while a build after a full release counts as that release (what comes next is not
// known). "dev" stays no version (it takes every mod).
inline update_version::Version game_release(const std::string& version) {
    update_version::Version r = release_of(version);
    if (r.valid && !r.pre.empty() && commits_after(version) > 0) ++r.pre_number;
    return r;
}

// The version a mod.json's "openlocoland" asks for: as release_of, or - for one that is not such a version ("1",
// "0.3x") - its numbers as version= is read (version_of), a release.
inline update_version::Version asked_release(const std::string& asked) {
    update_version::Version r = release_of(asked);
    if (r.valid) return r;
    r.valid = true;
    for (long long n : version_of(trim(asked))) r.numbers.push_back(static_cast<int>(n));
    return r;
}

// "0.2.15-beta.3": a version as the report names it.
inline std::string release_text(const update_version::Version& r) {
    std::string out;
    for (int n : r.numbers) out += (out.empty() ? "" : ".") + std::to_string(n);
    if (!r.pre.empty()) out += "-" + r.pre + (r.pre_number ? "." + std::to_string(r.pre_number) : std::string());
    return out;
}

inline std::vector<ModResult> apply_mods(Res& res, const std::vector<ModSource>& sources, std::vector<std::pair<std::string, int>>& numbers,
                                         std::vector<std::string>* applied_order = nullptr, const std::string& game_folder = "",
                                         const std::string& game_version = "") {
    State st;
    st.res = res;
    st.game_folder = game_folder;
    for (const Object& ob : res.objects) st.game_objects.push_back(ob.nvid);
    st.game_weapons = res.weapons.size();
    st.game_sounds = res.sounds.size();
    st.numbers = numbers;
    std::vector<std::string> folders;
    std::map<std::string, const ModSource*> source;
    for (const ModSource& m : sources) {
        folders.push_back(m.id);
        source[m.id] = &m;
    }
    std::map<std::string, ModResult> results;
    std::vector<std::pair<std::string, std::vector<std::string>>> pending;
    std::vector<std::string> failed, applied;
    // a mod's optional mods (it comes after them when they are there), the mods it does not work with, the oldest
    // versions of its requires= it takes, and each mod's version= - docs/dev/mods.md "Several mods together"
    std::map<std::string, std::vector<std::string>> optional, incompatible;
    std::map<std::string, std::map<std::string, std::string>> minimum;
    std::map<std::string, std::string> version;
    for (const std::string& folder : folders) {
        ModResult& r = results[folder];
        r.folder = folder;
        r.map = source[folder]->map;
        std::string bad;
        const Manifest manifest = read_manifest(source[folder]->path, bad);
        const auto& ini = manifest.keys;
        const auto enabled = ini.find("enabled");
        const auto requires = ini.find("requires");
        const auto needed = ini.find("openlocoland");
        const update_version::Version have = game_release(game_version);
        if (!good_folder_name(folder)) {
            r.line = "not loaded - the folder's name may have only letters a-z, digits, - and _";
            failed.push_back(folder);
        } else if (!bad.empty()) {
            r.line = "not loaded - " + bad;
            failed.push_back(folder);
        } else if (enabled != ini.end() && trim(enabled->second) == "0") {
            r.line = manifest.file == "mod.ini" ? "off (enabled=0 in its mod.ini)" : "off (\"enabled\": false in its mod.json)";
            failed.push_back(folder);
        } else if (needed != ini.end() && !trim(needed->second).empty() && have.valid &&
                   update_version::compare(asked_release(needed->second), have) > 0) {
            r.line = "not loaded - mod.json: it needs OpenLocoland " + trim(needed->second) + " or newer, this is " + release_text(have) +
                     (commits_after(game_version) > 0 && !have.pre.empty() ? " (a test build after " + release_text(release_of(game_version)) + ")" : "");
            failed.push_back(folder);
        } else {
            pending.emplace_back(folder, requires != ini.end() ? split_list(requires->second) : std::vector<std::string>());
            const auto o = ini.find("optional"), x = ini.find("incompatible");
            if (o != ini.end()) optional[folder] = split_list(o->second);
            if (x != ini.end()) incompatible[folder] = split_list(x->second);
            minimum[folder] = manifest.minimum;
        }
        const auto v = ini.find("version");
        version[folder] = v != ini.end() ? trim(v->second) : "";
    }
    const auto has = [](const std::vector<std::string>& v, const std::string& s) { return std::find(v.begin(), v.end(), s) != v.end(); };
    // a pass that finds no mod ready lets a mod wait no longer for its optional mods: a circle of "use it if it is there"
    // is no reason to load nothing
    bool wait_optional = true;
    while (!pending.empty()) {
        bool progress = false;
        for (size_t i = 0; i < pending.size() && !progress; ++i) {
            const auto [folder, requires] = pending[i];
            ModResult& r = results[folder];
            std::string missing, down, old, refuses;
            for (const std::string& q : requires) {
                if (missing.empty() && !has(folders, q)) missing = q;
                if (down.empty() && has(failed, q)) down = q;
            }
            bool ready = true;
            for (const std::string& q : requires) ready = ready && has(applied, q);
            if (wait_optional)
                for (const std::string& q : optional[folder])
                    ready = ready && (!has(folders, q) || has(failed, q) || has(applied, q) || q == folder);
            if (ready && missing.empty() && down.empty()) {
                for (const auto& [q, at_least] : minimum[folder])
                    if (old.empty() && has(applied, q) && version_of(version[q]) < version_of(at_least))
                        old = "needs the mod " + q + " " + at_least + " or newer, and its copy is " +
                              (version[q].empty() ? std::string("of no version") : version[q]);
                for (const std::string& q : incompatible[folder])
                    if (refuses.empty() && has(applied, q)) refuses = "it does not work with " + q + ", which is loaded (its incompatible list)";
                for (const std::string& a : applied)
                    if (refuses.empty() && has(incompatible[a], folder)) refuses = a + ", which is loaded, does not work with it (" + a + "'s incompatible list)";
            }
            if (!missing.empty() || !down.empty()) {
                r.line = !missing.empty() ? "not loaded - needs the mod " + missing + ", which is not in the mods folder"
                                          : "not loaded - needs the mod " + down + ", which is not loaded";
                failed.push_back(folder);
            } else if (ready && (!old.empty() || !refuses.empty())) {
                r.line = "not loaded - " + (!old.empty() ? old : refuses);
                failed.push_back(folder);
            } else if (ready) {
                State trial = st;
                Failure fail;
                int counts[4];
                std::vector<std::pair<std::string, int>> added;
                if (!apply_mod(trial, source[folder]->path, folder, requires, counts, fail, added, source[folder]->rel)) {
                    r.line = fail.other.empty() ? "not loaded - " + fail.text : "not loaded - conflict with " + fail.other + ": " + fail.text;
                    failed.push_back(folder);
                } else {
                    st = std::move(trial);
                    r.applied = true;
                    r.objects = added;
                    applied.push_back(folder);
                    r.line = "on - " + std::to_string(counts[0]) + " new objects, " + std::to_string(counts[1]) + " new weapons, " +
                             std::to_string(counts[2]) + " new sounds, " + std::to_string(counts[3]) + " values";
                    for (size_t k = 0; k < st.standing.size(); ++k)
                        r.line += (k ? ", " : " - no animation rows, so STAND 1 (a frame a direction): ") + st.standing[k];
                    st.standing.clear();
                    r.notes = st.notes;
                    st.notes.clear();
                    r.palette = st.palette;
                    r.names = st.names;
                    r.same_names = st.same_names;
                }
            } else {
                continue;
            }
            pending.erase(pending.begin() + static_cast<long>(i));
            progress = true;
            wait_optional = true;
        }
        if (!progress && wait_optional) {
            wait_optional = false;
        } else if (!progress) {
            for (const auto& [folder, requires] : pending) {
                std::string list;
                for (const std::string& q : requires) list += (list.empty() ? "" : ", ") + q;
                results[folder].line = "not loaded - its requires= go round in a circle (" + list + ")";
                failed.push_back(folder);
            }
            pending.clear();
        }
    }
    std::vector<ModResult> out;
    for (const std::string& folder : folders) {
        ModResult r = results[folder];
        if (!r.map.empty()) r.line += " - with the map " + r.map;
        out.push_back(r);
    }
    res = std::move(st.res);
    numbers = st.numbers;
    if (applied_order) *applied_order = applied;
    return out;
}

// ---- the plain numbering (606) ----
//
// Whether the numbers the mods in use got are the ones a fresh merge of the same mods gives (an empty numbers.tsv): the
// merge meets their new names in a fixed order - the mods as applied (`applied`: by folder name, after their requires=),
// inside a mod the order it reads its tables and files (ModResult::objects) - and a fresh one gives each the lowest free
// number of the pool, the game's own types (`game_objects`) left out, so the k-th name met gets the k-th such number.
// The order does not depend on the numbers already given, and a mod refused part way gives its names no number
// (apply_mods tries it on a copy of the state). Only the mods in use count: a mod switched off or taken out still holds
// its numbers in numbers.tsv, and when those push the mods in use off the fresh numbers the game is not plain - its
// numbers.tsv deleted, it would number them as every fresh copy does. `first_off`: the first name that is not where a
// fresh merge puts it ("mod:name n, fresh m").
inline bool plain_numbering(const std::vector<ModResult>& results, const std::vector<std::string>& applied,
                            const std::vector<int>& game_objects, std::string* first_off = nullptr) {
    std::map<std::string, const ModResult*> by_folder;
    for (const ModResult& r : results) by_folder[r.folder] = &r;
    int next = POOL_FIRST;
    for (const std::string& folder : applied) {
        const auto it = by_folder.find(folder);
        if (it == by_folder.end()) continue;
        for (const auto& [name, number] : it->second->objects) {
            while (next <= POOL_LAST && std::find(game_objects.begin(), game_objects.end(), next) != game_objects.end()) ++next;
            if (number != next) {
                if (first_off) *first_off = folder + ":" + name + " " + std::to_string(number) + ", fresh " + std::to_string(next);
                return false;
            }
            ++next;
        }
    }
    return true;
}


// The mods of `mods_dir` alone (no maps' own).
inline std::vector<ModResult> apply_mods(Res& res, const std::string& mods_dir, std::vector<std::pair<std::string, int>>& numbers,
                                         std::vector<std::string>* applied_order = nullptr, const std::string& game_folder = "") {
    std::vector<std::string> notes;
    return apply_mods(res, mod_sources(mods_dir, "", notes), numbers, applied_order, game_folder);
}

// ---- a plain mod's number in a map's script ----
//
// A map's script that names a mod's type by its number - `int tile_vid = 1306;`, `CreateSprite(1306, x, y, z)` - works
// only in the game it was written in: every game gives the mods' types their numbers as it starts (the pool, numbers.tsv),
// and the game puts right only the objects placed on the map (its .mods) and a number written with its name,
// "1306/*mod:name*/" (mods.cpp script_copy). plain_type_numbers finds the plain numbers of the pool (POOL_FIRST..POOL_LAST)
// that stand where a type's number goes, for a line in logs\mods.txt; nothing is changed. "Where a type's number goes",
// so that a map's coordinates, times and ratios of the same size are not taken (none of 1234 scripts at hand, the game's
// missions and their includes among them, has one there; a map maker's `edge_side_x * 1000 / 1333` is not either):
// - the whole value of an argument the engine takes as a type's number: CreateSprite's, ChangeZUnit's, GetVidData's,
//   SetVidData's, Genocide's, AskPlace's, MenuFind's, MenuAction's and MenuCreate's first, both of ReplaceUnit;
// - the value after ACT_CHANGE_VID (`Action(u, ACT_CHANGE_VID, 1323)`);
// - the whole value given to a name with "vid" in it: `int edge_vid = 1334;`, `wave_vid = 1332;`,
//   `#define GLOWING_FLOWER_VID 1307`.
// Comments, texts in quotes and the editor's blocks ("// <editor ..." to "// </editor ...") are skipped; a number with a
// comment straight after it is the named form and is not taken.
struct PlainNumber {
    int line;            // 1 = the file's first
    int number;
    std::string source;  // the line, trimmed, at most 80 characters
    size_t at = 0;       // where its digits begin in the script, and how many they are (name_plain_numbers, 605)
    size_t length = 0;
};

inline std::vector<PlainNumber> plain_type_numbers(const std::string& s) {
    struct Tok {
        int line;
        size_t at;
        char kind;   // 'n' a plain number, 'm' a number named by the comment after it, 'w' a word, 'd' #define, 'p' a sign
        std::string text;
    };
    const auto word_char = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; };
    const auto digit = [](char c) { return c >= '0' && c <= '9'; };
    std::vector<Tok> t;
    const size_t n = s.size();
    size_t i = 0;
    int line = 1;
    bool editor = false, line_start = true;
    while (i < n) {
        const char c = s[i];
        if (c == '\n') { ++line; ++i; line_start = true; continue; }
        if (c == ' ' || c == '\t' || c == '\r') { ++i; continue; }
        if (s.compare(i, 2, "//") == 0) {
            size_t e = s.find('\n', i);
            if (e == std::string::npos) e = n;
            const std::string comment = s.substr(i, e - i);
            if (comment.find("// </editor") != std::string::npos) editor = false;
            else if (comment.find("// <editor") != std::string::npos) editor = true;
            i = e;
            continue;
        }
        if (s.compare(i, 2, "/*") == 0) {
            size_t e = s.find("*/", i + 2);
            e = e == std::string::npos ? n : e + 2;
            line += static_cast<int>(std::count(s.begin() + i, s.begin() + e, '\n'));
            i = e;
            continue;
        }
        if (c == '"' || c == '\'') {
            size_t e = i + 1;
            while (e < n && s[e] != c && s[e] != '\n') e += s[e] == '\\' ? 2 : 1;
            i = e + 1;
            line_start = false;
            continue;
        }
        Tok k{line, i, 'p', std::string(1, c)};
        size_t e = i + 1;
        if (c == '#' && line_start) {
            while (e < n && word_char(s[e])) ++e;
            k.kind = 'd';
        } else if (digit(c)) {
            while (e < n && (word_char(s[e]) || s[e] == '.')) ++e;
            const bool plain = std::all_of(s.begin() + i, s.begin() + e, digit);
            k.kind = s.compare(e, 2, "/*") == 0 ? 'm' : plain ? 'n' : 'w';
        } else if (word_char(c)) {
            while (e < n && word_char(s[e])) ++e;
            k.kind = 'w';
        } else if (e < n && (s[e] == '=' && std::strchr("=!<>+-*/", c))) {
            ++e;
        }
        k.text = s.substr(i, e - i);
        line_start = false;
        if (!editor) t.push_back(k);
        i = e;
    }
    const auto lower = [](std::string w) {
        for (char& ch : w) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return w;
    };
    const auto has_vid = [&](const std::string& w) { return lower(w).find("vid") != std::string::npos; };
    const auto type_argument = [&](const std::string& f, int arg) {
        static const char* const first[] = {"createsprite", "changezunit", "getviddata", "setviddata", "genocide",
                                            "askplace", "menufind", "menuaction", "menucreate"};
        const std::string w = lower(f);
        if (w == "replaceunit") return arg <= 1;
        if (arg != 0) return false;
        for (const char* name : first)
            if (w == name) return true;
        return false;
    };
    std::vector<PlainNumber> out;
    for (size_t k = 0; k < t.size(); ++k) {
        if (t[k].kind != 'n' || t[k].text.size() > 4) continue;
        const int number = std::atoi(t[k].text.c_str());
        if (number < POOL_FIRST || number > POOL_LAST || k == 0) continue;
        const Tok& prev = t[k - 1];
        const Tok* next = k + 1 < t.size() ? &t[k + 1] : nullptr;
        bool found = false;
        if (k >= 2 && t[k - 2].kind == 'd' && t[k - 2].text == "#define" && prev.kind == 'w') {
            // #define NAME <number>, alone to the line's end
            found = has_vid(prev.text) && (!next || next->line != t[k].line);
        } else if (next && next->kind == 'p' && (next->text == ")" || next->text == "," || next->text == ";" || next->text == "}")) {
            if (prev.text == "=" && k >= 2 && t[k - 2].kind == 'w') {
                found = has_vid(t[k - 2].text);
            } else if (prev.text == "," && k >= 2 && lower(t[k - 2].text) == "act_change_vid") {
                found = true;
            } else if (prev.text == "(" || prev.text == ",") {
                // which argument of which call: back to the call's "(" at this depth
                int depth = 0, arg = 0;
                for (size_t j = k; j-- > 0;) {
                    const std::string& x = t[j].text;
                    if (t[j].kind != 'p') continue;
                    if (x == ")") ++depth;
                    else if (x == "(" && depth > 0) --depth;
                    else if (x == "(") {
                        found = j > 0 && t[j - 1].kind == 'w' && type_argument(t[j - 1].text, arg);
                        break;
                    } else if (x == "," && depth == 0) ++arg;
                    else if (x == ";" || x == "{" || x == "}") break;
                }
            }
        }
        if (!found) continue;
        size_t a = 0;
        for (int l = 1; l < t[k].line && a != std::string::npos; ++l) {
            a = s.find('\n', a);
            if (a != std::string::npos) ++a;
        }
        std::string src = a == std::string::npos ? "" : s.substr(a, s.find('\n', a) == std::string::npos ? std::string::npos : s.find('\n', a) - a);
        src = trim(src);
        if (src.size() > 80) src = src.substr(0, 77) + "...";
        out.push_back({t[k].line, number, src, t[k].at, t[k].text.size()});
    }
    return out;
}

// A map's <map>.mods (mods.cpp mods_map_saved): number -> "mod:name", the numbers of its mods' objects when it was saved.
inline std::map<int, std::string> map_table(const std::string& table) {
    std::map<int, std::string> out;
    size_t a = 0;
    while (a < table.size()) {
        size_t b = table.find('\n', a);
        if (b == std::string::npos) b = table.size();
        std::string line = table.substr(a, b - a);
        a = b + 1;
        while (!line.empty() && line.back() == '\r') line.pop_back();
        const size_t tab = line.find('\t');
        long long number = 0;
        if (line.empty() || line[0] == '#' || tab == std::string::npos || !parse_int(line.substr(0, tab), number)) continue;
        out[static_cast<int>(number)] = trim(line.substr(tab + 1));
    }
    return out;
}

// `path` given `data` whole or not at all, as level_save.cpp writes a map: a file beside it (<path>.new) written and
// flushed, then put in its place (MoveFileEx, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH). On any failure the file
// is as it was and the one beside it is gone; `error` the system's error.
inline bool replace_file(const std::string& path, const std::string& data, unsigned long& error) {
    const std::string temp = path + ".new";
    error = 0;
    HANDLE f = CreateFileA(temp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) {
        error = GetLastError();
        return false;
    }
    DWORD written = 0;
    bool ok = data.empty() || (WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) && written == data.size());
    ok = ok && FlushFileBuffers(f);
    if (!ok) error = GetLastError();
    CloseHandle(f);
    if (ok && !MoveFileExA(temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        error = GetLastError();
        ok = false;
    }
    if (!ok) DeleteFileA(temp.c_str());
    return ok;
}

// ---- a plain number written by name (605) ----
//
// The editor's save, when the map maker says yes: each plain number of plain_type_numbers that the map's .mods names
// (`saved`: the .mods as it was before this save rewrites it) is written "<number now>/*mod:name*/" - the form the game
// puts right as the script opens (mods.cpp renumber_script) -, `now` giving that name's number in this game (-1 when
// its mod is not in use: the number stays as it was, with the name after it). Nothing is guessed: a plain number the .mods does not name (a type only the script makes)
// stays as it is and comes back in `left`. What plain_type_numbers skips stays too: the editor's blocks, comments,
// texts in quotes, numbers outside a type's place, numbers already named. Only the text given - the map's own script,
// never a file it includes.
struct NamedPlain {
    int line;
    int number;   // as it stood
    std::string id;
    int now;      // as it is written
};
inline std::string name_plain_numbers(const std::string& s, const std::map<int, std::string>& saved,
                                      const std::function<int(const std::string&)>& now, std::vector<NamedPlain>* named = nullptr,
                                      std::vector<PlainNumber>* left = nullptr) {
    std::vector<PlainNumber> found = plain_type_numbers(s);
    std::string out = s;
    // from the end, so each number's place stays where plain_type_numbers found it
    std::sort(found.begin(), found.end(), [](const PlainNumber& a, const PlainNumber& b) { return a.at > b.at; });
    std::vector<NamedPlain> done;
    std::vector<PlainNumber> kept;
    for (const PlainNumber& p : found) {
        const auto it = saved.find(p.number);
        if (it == saved.end() || p.length == 0 || p.at + p.length > out.size()) {
            kept.push_back(p);
            continue;
        }
        // a mod not in use here: the number it had stays before its name (the game puts it right where the mod is)
        const int n = now(it->second) >= 0 ? now(it->second) : p.number;
        out.replace(p.at, p.length, std::to_string(n) + "/*" + it->second + "*/");
        done.push_back({p.line, p.number, it->second, n});
    }
    std::reverse(done.begin(), done.end());
    std::reverse(kept.begin(), kept.end());
    if (named) *named = done;
    if (left) *left = kept;
    return out;
}

}  // namespace mods_merge
