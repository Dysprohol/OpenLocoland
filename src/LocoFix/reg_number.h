// A whole number the player's settings keep in the registry, read one way for the settings page and the game.
//
// The settings page (optfields.lgc) keeps its rows' values with SetReg as text ("2"), and reads them back with GetReg,
// whose text the script turns into a number as atoi does; the game's own readers (side_flash.cpp, minimap.cpp,
// interface_scale.cpp, shadow_stencil.cpp, thread_pool.cpp) read the same values. Each read them its own way - into a
// 16-byte buffer, atoi's - so a value edited by hand could be one thing on the page and another in the game: a text
// longer than 15 characters was the page's number and the game's default. Both now go through reg_number: the page's
// GetReg of these values is answered with its result (script_safety.cpp), the game's readers call it, and each keeps
// its own range and default.
//
// The rule: a REG_SZ (its whole length, however long) is a number when, without the spaces and tabs around it, it is
// an optional sign and digits only and fits an int - " 2 ", "+2", "-1" and "00000000000000002" are numbers; "2x",
// "abc", "", "1 2" and "99999999999" are not. A REG_DWORD is its value (as an int). No value is `missing`; any other
// type (a REG_BINARY, a REG_QWORD, a REG_EXPAND_SZ ...) is not a number. Header-only, so tools/test_reg_number.py
// builds it alone.
#pragma once

#include <windows.h>

#include <climits>
#include <cstring>
#include <string>
#include <vector>

enum class RegNumberKind { missing, not_number, number };

struct RegNumber {
    RegNumberKind kind = RegNumberKind::missing;
    int value = 0;
    bool is_number() const { return kind == RegNumberKind::number; }
    int or_default(int fallback) const { return is_number() ? value : fallback; }
};

// A text as the rule above has it (`n` characters; a NUL ends it earlier).
inline RegNumber reg_number_text(const char* text, size_t n) {
    RegNumber r;
    r.kind = RegNumberKind::not_number;
    size_t end = 0;
    while (end < n && text[end]) ++end;
    size_t i = 0;
    while (i < end && (text[i] == ' ' || text[i] == '\t')) ++i;
    while (end > i && (text[end - 1] == ' ' || text[end - 1] == '\t')) --end;
    bool negative = false;
    if (i < end && (text[i] == '+' || text[i] == '-')) negative = text[i++] == '-';
    if (i == end) return r;
    long long v = 0;
    for (; i < end; ++i) {
        if (text[i] < '0' || text[i] > '9') return r;
        v = v * 10 + (text[i] - '0');
        if (v > static_cast<long long>(INT_MAX) + 1) return r;
    }
    if (negative) v = -v;
    if (v < INT_MIN || v > INT_MAX) return r;
    r.kind = RegNumberKind::number;
    r.value = static_cast<int>(v);
    return r;
}

// The value `name` of an open key.
inline RegNumber reg_number(HKEY key, const char* name) {
    RegNumber r;
    DWORD type = 0, size = 0;
    LONG e = RegQueryValueExA(key, name, nullptr, &type, nullptr, &size);
    if (e == ERROR_FILE_NOT_FOUND) return r;
    r.kind = RegNumberKind::not_number;
    if (e != ERROR_SUCCESS && e != ERROR_MORE_DATA) return r;
    for (int tries = 0; tries < 3; ++tries) {   // the size asked first; once more if the value grew in between
        std::vector<char> data(static_cast<size_t>(size) + 2, 0);
        DWORD got = size;
        e = RegQueryValueExA(key, name, nullptr, &type, reinterpret_cast<BYTE*>(data.data()), &got);
        if (e == ERROR_MORE_DATA) {
            size = got;
            continue;
        }
        if (e == ERROR_FILE_NOT_FOUND) return RegNumber{};
        if (e != ERROR_SUCCESS) return r;
        if (type == REG_DWORD && got == 4) {
            int v = 0;
            std::memcpy(&v, data.data(), 4);
            r.kind = RegNumberKind::number;
            r.value = v;
            return r;
        }
        if (type == REG_SZ) return reg_number_text(data.data(), got);
        return r;
    }
    return r;
}

// The value `name` of HKEY_CURRENT_USER\<path> (no key: missing).
inline RegNumber reg_number(HKEY root, const char* path, const char* name) {
    HKEY key;
    if (RegOpenKeyExA(root, path, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return RegNumber{};
    const RegNumber r = reg_number(key, name);
    RegCloseKey(key);
    return r;
}

// The settings page's values that GetReg answers through reg_number (script_safety.cpp), with their game readers.
inline bool reg_number_page_value(const char* name) {
    static const char* const NAMES[] = {"Flashes", "MinimapSize", "InterfaceScale", "EditorInterfaceScale",
                                        "MergedShadows", "Cores"};
    for (const char* n : NAMES)
        if (_stricmp(n, name) == 0) return true;
    return false;
}
