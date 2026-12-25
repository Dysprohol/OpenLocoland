// The maps a network match can be played on: the pure rules (docs/dev/lockstep-design.md section 2, "The maps"),
// without the game, so that tools/test_mp_maps.cpp can try them. lan.cpp lists the maps from maps\pvp.lst and from
// the installed maps whose own script says they are match maps, and the joining side looks the host's map up in the
// same local list - never a path as the network gave it, never a file from the network.
#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace mp_maps {

constexpr size_t MARK_BYTES = 65536;   // the part of a script read for the mark (the editor's settings block is at the top)
constexpr size_t PATH_MAX_LEN = 64;    // a map's path on the wire and in the menu's lines
constexpr size_t MAX_MAPS = 200;       // HOST GAME's MAP row at most
// The list of the match maps ("<map> = <title>" a line), in the players' maps' folder since changes.md 665
// (maps\pvp.lst up to v0.2.15-beta.4; Setup carries it over, build.py PVP_LIST is the same path).
constexpr const char* PVP_LIST = "maps\\custom_maps\\pvp.lst";

// The script text (its first MARK_BYTES at most, any line ends: CRLF, LF, CR) says it is a match map: a line
// `#define PVP_MAP <n>` with n not 0 (the editor's Mission settings > MULTIPLAYER > MATCH MAP, written only when on),
// outside comments - `//` to the line's end, `/* ... */` over lines. The first such define counts (the editor writes
// one). Spaces and tabs anywhere between the words; the name must end there (PVP_MAPS is another).
inline bool marked(const char* text, size_t n) {
    if (n > MARK_BYTES) n = MARK_BYTES;
    bool block = false;
    size_t i = 0;
    while (i < n) {
        // one line: [i, e)
        size_t e = i;
        while (e < n && text[e] != '\n' && text[e] != '\r') ++e;
        // the line without its comments
        std::string code;
        for (size_t k = i; k < e; ++k) {
            if (block) {
                if (text[k] == '*' && k + 1 < e && text[k + 1] == '/') { block = false; ++k; }
                continue;
            }
            if (text[k] == '/' && k + 1 < e && text[k + 1] == '/') break;
            if (text[k] == '/' && k + 1 < e && text[k + 1] == '*') { block = true; ++k; continue; }
            code += text[k];
        }
        size_t p = 0;
        auto blank = [&] { while (p < code.size() && (code[p] == ' ' || code[p] == '\t')) ++p; };
        auto word = [&](const char* w) {
            const size_t len = std::char_traits<char>::length(w);
            if (code.compare(p, len, w) != 0) return false;
            const size_t after = p + len;
            if (after < code.size() && code[after] != ' ' && code[after] != '\t') return false;
            p = after;
            return true;
        };
        blank();
        if (word("#define")) {
            blank();
            if (word("PVP_MAP")) {
                // the first define decides: a plain decimal number, 0 off; anything else (a word, a sign, a second
                // token) is not the editor's line and does not mark the map
                blank();
                bool digits = false, nonzero = false;
                while (p < code.size() && code[p] >= '0' && code[p] <= '9') {
                    digits = true;
                    nonzero |= code[p] != '0';
                    ++p;
                }
                blank();
                return digits && p == code.size() && nonzero;
            }
        }
        // the next line: past one line end (CRLF as one)
        i = e;
        if (i < n && text[i] == '\r') ++i;
        if (i < n && text[i] == '\n') ++i;
    }
    return false;
}
inline bool marked(const std::string& text) { return marked(text.data(), text.size()); }

// Why a map's path cannot go on the wire and into the menu's lines, or "" when it can: at most PATH_MAX_LEN
// characters, printable ASCII without a space (the lines are split at spaces), relative under maps\ (no drive, no
// leading backslash, no "..", no ':').
inline const char* path_problem(const std::string& path) {
    if (path.empty() || path.size() > PATH_MAX_LEN) return "long";
    for (char c : path) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (u < 0x21 || u > 0x7e) return u == ' ' ? "space" : "ascii";
    }
    if (path.find("..") != std::string::npos || path.find(':') != std::string::npos || path.find('/') != std::string::npos)
        return "path";
    auto lower = [](std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a'); return s; };
    const std::string l = lower(path);   // Windows' names: "maps\" and ".map" in any case
    if (l.compare(0, 5, "maps\\") != 0 || l.size() < 10 || l.compare(l.size() - 4, 4, ".map") != 0) return "path";
    return "";
}

struct Map {
    std::string path, title;
};

// Two paths the same but for the case of their ASCII letters (Windows' folders: MyMatch and mymatch are one).
inline bool same_path(const std::string& a, const std::string& b) {
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        char x = a[i], y = b[i];
        if (x >= 'A' && x <= 'Z') x = static_cast<char>(x - 'A' + 'a');
        if (y >= 'A' && y <= 'Z') y = static_cast<char>(y - 'A' + 'a');
        if (x != y) return false;
    }
    return true;
}

// The host's map in this game's own list: the entry whose path is the same but for the case of its ASCII letters
// (same_path); -1 when there is none. What is returned is this game's OWN entry - its own path, as its disk spells it,
// is what is opened, hashed and started - never the given text, which is only compared.
inline int find(const std::vector<Map>& maps, const std::string& given) {
    if (*path_problem(given)) return -1;
    for (size_t i = 0; i < maps.size(); ++i)
        if (same_path(maps[i].path, given)) return static_cast<int>(i);
    return -1;
}

}  // namespace mp_maps
