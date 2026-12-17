// A small JSON reader for the mods' files (docs/dev/mods.md "One file per thing"): mod.json and objects\, weapons\,
// sounds\ *.json. Written for the mods, no outside code: read leniently - a UTF-8 BOM, // and /* */ comments, a comma
// before a } or ] - and otherwise as Python's json module reads, mistake for mistake at the same line and column, since
// tools/res_tool.py reads the same files with it and tools/test_mods.py compares the two reports word for word. Numbers
// are kept as they are written (a cell's text: 1e2 stays 1e2), an object's keys in their order and twice when written
// twice (the reader of the things says so). Nothing of the game here.
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace mod_json {

struct Value {
    enum Kind { Null, True, False, Number, Const, String, Array, Object } kind = Null;
    std::string text;   // a String's UTF-8; a Number or a Const (NaN, Infinity, -Infinity) as written
    std::vector<std::pair<std::string, Value>> members;   // an Object's, in order
    std::vector<Value> items;                              // an Array's
    const Value* get(const std::string& key) const {
        for (const auto& [k, v] : members)
            if (k == key) return &v;
        return nullptr;
    }
    bool has(const std::string& key) const { return get(key) != nullptr; }
};

// Python's json messages in our words (res_tool.py JSON_WORDS, the same)
inline std::string words(const std::string& msg) {
    static const char* const table[][2] = {
        {"Expecting value", "no value here (a text needs \"quotes\"; true, false and null are written small)"},
        {"Expecting property name enclosed in double quotes", "a key in \"quotes\" is expected here"},
        {"Expecting ':' delimiter", "a colon (:) is missing after the key"},
        {"Expecting ',' delimiter", "a comma is missing before this"},
        {"Unterminated string starting at", "a text starts here and is never closed with \""},
        {"Invalid control character at", "a line break or a tab inside a text (write \\n or \\t)"},
        {"Invalid \\uXXXX escape", "\\u needs four hex digits"},
        {"Invalid \\escape", "a backslash JSON does not know: write a path with / (vid/my.vid), or \\\\"},
        {"Extra data", "more after the end of the file's { }"},
        {"Too deeply nested", "more { and [ inside one another than a file of the game has"}};
    for (const auto& w : table)
        if (msg.compare(0, std::char_traits<char>::length(w[0]), w[0]) == 0) return w[1];
    return msg;
}

// Valid UTF-8 as Python's strict decoder takes it (no overlong forms, no surrogates, nothing past U+10FFFF).
inline bool utf8(const std::string& s) {
    for (size_t i = 0; i < s.size();) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        size_t n = 0;
        unsigned char lo = 0x80, hi = 0xbf;
        if (c < 0x80) n = 0;
        else if (c >= 0xc2 && c <= 0xdf) n = 1;
        else if (c == 0xe0) n = 2, lo = 0xa0;
        else if ((c >= 0xe1 && c <= 0xec) || c == 0xee || c == 0xef) n = 2;
        else if (c == 0xed) n = 2, hi = 0x9f;
        else if (c == 0xf0) n = 3, lo = 0x90;
        else if (c >= 0xf1 && c <= 0xf3) n = 3;
        else if (c == 0xf4) n = 3, hi = 0x8f;
        else return false;
        for (size_t k = 1; k <= n; ++k) {
            if (i + k >= s.size()) return false;
            const unsigned char d = static_cast<unsigned char>(s[i + k]);
            if (k == 1 ? (d < lo || d > hi) : (d < 0x80 || d > 0xbf)) return false;
        }
        i += n + 1;
    }
    return true;
}

// The line and the column (counted in letters, as Python counts) of a place in a text.
inline void place(const std::string& s, size_t pos, int& line, int& column) {
    line = 1;
    size_t start = 0;
    for (size_t i = 0; i < pos && i < s.size(); ++i)
        if (s[i] == '\n') {
            ++line;
            start = i + 1;
        }
    column = 1;
    for (size_t i = start; i < pos && i < s.size(); ++i)
        if ((static_cast<unsigned char>(s[i]) & 0xc0) != 0x80) ++column;
}

// The text with its comments and the commas before a } or ] made spaces - a letter of a comment one space, so every
// other letter keeps its line and column (res_tool.py json_clean). False and `open_at` (in `in`) for a /* never closed.
inline bool clean(const std::string& in, std::string& out, size_t& open_at) {
    std::string a;
    bool text = false;
    const size_t n = in.size();
    for (size_t i = 0; i < n;) {
        const char ch = in[i];
        if (text) {
            if (ch == '\\') {
                a += in.substr(i, 2);
                i += 2;
                continue;
            }
            text = ch != '"';
        } else if (ch == '"') {
            text = true;
        } else if (in.compare(i, 2, "//") == 0) {
            for (; i < n && in[i] != '\n'; ++i)
                if ((static_cast<unsigned char>(in[i]) & 0xc0) != 0x80) a += ' ';
            continue;
        } else if (in.compare(i, 2, "/*") == 0) {
            const size_t end = in.find("*/", i + 2);
            if (end == std::string::npos) {
                open_at = i;
                return false;
            }
            for (; i < end + 2; ++i)
                if (in[i] == '\n') a += '\n';
                else if ((static_cast<unsigned char>(in[i]) & 0xc0) != 0x80) a += ' ';
            continue;
        }
        a += ch;
        ++i;
    }
    text = false;
    for (size_t i = 0; i < a.size(); ++i) {
        const char ch = a[i];
        if (text) {
            if (ch == '\\') {
                ++i;
                continue;
            }
            text = ch != '"';
        } else if (ch == '"') {
            text = true;
        } else if (ch == ',') {
            size_t j = i + 1;
            while (j < a.size() && (a[j] == ' ' || a[j] == '\t' || a[j] == '\r' || a[j] == '\n')) ++j;
            if (j < a.size() && (a[j] == '}' || a[j] == ']')) a[i] = ' ';
        }
    }
    out = a;
    return true;
}

// The scanner of Python's json (Modules/_json.c): the same checks in the same order, so a mistake is found where Python
// finds it.
struct Scanner {
    const std::string& s;
    std::string msg;
    size_t at = 0;
    // The reader calls itself for every { and [ inside another: a text of nothing but brackets would run a thread
    // out of its stack (1 MB holds a few thousand). Some of what is read comes from the network (wormhole.cpp), from
    // one who has proved nothing yet. No file of the game's or a mod's is near this deep.
    static constexpr int MAX_DEPTH = 200;
    int depth = 0;
    explicit Scanner(const std::string& text) : s(text) {}
    bool fail(const char* m, size_t pos) {
        msg = m;
        at = pos;
        return false;
    }
    static bool ws(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
    static bool digit(char c) { return c >= '0' && c <= '9'; }
    size_t skip(size_t i) const {
        while (i < s.size() && ws(s[i])) ++i;
        return i;
    }
    static void put(std::string& out, uint32_t c) {   // UTF-8 (a lone surrogate as its three bytes, as Python keeps it)
        if (c < 0x80) {
            out += static_cast<char>(c);
        } else if (c < 0x800) {
            out += static_cast<char>(0xc0 | (c >> 6));
            out += static_cast<char>(0x80 | (c & 0x3f));
        } else if (c < 0x10000) {
            out += static_cast<char>(0xe0 | (c >> 12));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (c & 0x3f));
        } else {
            out += static_cast<char>(0xf0 | (c >> 18));
            out += static_cast<char>(0x80 | ((c >> 12) & 0x3f));
            out += static_cast<char>(0x80 | ((c >> 6) & 0x3f));
            out += static_cast<char>(0x80 | (c & 0x3f));
        }
    }
    bool hex4(size_t i, uint32_t& c) const {
        c = 0;
        for (size_t k = i; k < i + 4; ++k) {
            if (k >= s.size()) return false;
            const char h = s[k];
            const int d = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1;
            if (d < 0) return false;
            c = c * 16 + static_cast<uint32_t>(d);
        }
        return true;
    }
    bool string(size_t end, std::string& out, size_t& next) {   // `end`: after the opening quote
        const size_t begin = end - 1, n = s.size();
        out.clear();
        for (;;) {
            size_t i = end;
            char c = 0;
            bool stop = false;
            for (; i < n; ++i) {
                c = s[i];
                if (c == '"' || c == '\\') {
                    stop = true;
                    break;
                }
                if (static_cast<unsigned char>(c) <= 0x1f) return fail("Invalid control character at", i);
            }
            if (!stop) return fail("Unterminated string starting at", begin);
            out += s.substr(end, i - end);
            if (c == '"') {
                next = i + 1;
                return true;
            }
            ++i;   // the backslash
            if (i == n) return fail("Unterminated string starting at", begin);
            c = s[i];
            if (c != 'u') {
                end = i + 1;
                switch (c) {
                case '"': out += '"'; break;
                case '\\': out += '\\'; break;
                case '/': out += '/'; break;
                case 'b': out += '\b'; break;
                case 'f': out += '\f'; break;
                case 'n': out += '\n'; break;
                case 'r': out += '\r'; break;
                case 't': out += '\t'; break;
                default: return fail("Invalid \\escape", end - 2);
                }
                continue;
            }
            ++i;
            end = i + 4;
            if (end >= n) return fail("Invalid \\uXXXX escape", i - 1);
            uint32_t u = 0;
            if (!hex4(i, u)) return fail("Invalid \\uXXXX escape", end - 5);
            if (u >= 0xd800 && u <= 0xdbff && end + 6 < n && s[end] == '\\' && s[end + 1] == 'u') {
                uint32_t low = 0;
                if (!hex4(end + 2, low)) return fail("Invalid \\uXXXX escape", end + 1);
                if (low >= 0xdc00 && low <= 0xdfff) {
                    u = 0x10000 + ((u - 0xd800) << 10) + (low - 0xdc00);
                    end += 6;
                }
            }
            put(out, u);
        }
    }
    bool number(size_t start, Value& v, size_t& next) {
        const size_t n = s.size();
        if (n == 0) return fail("Expecting value", start);
        const size_t end_idx = n - 1;
        size_t i = start;
        if (s[i] == '-') {
            ++i;
            if (i > end_idx) return fail("Expecting value", start);
        }
        if (s[i] >= '1' && s[i] <= '9') {
            ++i;
            while (i <= end_idx && digit(s[i])) ++i;
        } else if (s[i] == '0') {
            ++i;
        } else {
            return fail("Expecting value", start);
        }
        if (i < end_idx && s[i] == '.' && digit(s[i + 1])) {
            i += 2;
            while (i <= end_idx && digit(s[i])) ++i;
        }
        if (i < end_idx && (s[i] == 'e' || s[i] == 'E')) {
            const size_t e_start = i;
            ++i;
            if (i < end_idx && (s[i] == '-' || s[i] == '+')) ++i;
            while (i <= end_idx && digit(s[i])) ++i;
            if (!digit(s[i - 1])) i = e_start;
        }
        v.kind = Value::Number;
        v.text = s.substr(start, i - start);
        next = i;
        return true;
    }
    bool value(size_t idx, Value& v, size_t& next) {
        const size_t n = s.size();
        if (idx >= n) return fail("Expecting value", idx);
        const char c = s[idx];
        if (c == '"') {
            v.kind = Value::String;
            return string(idx + 1, v.text, next);
        }
        if (c == '{' || c == '[') {
            if (depth >= MAX_DEPTH) return fail("Too deeply nested", idx);
            ++depth;
            const bool ok = c == '{' ? object(idx + 1, v, next) : array(idx + 1, v, next);
            --depth;
            return ok;
        }
        const auto word = [&](const char* w, Value::Kind k) {
            const size_t len = std::char_traits<char>::length(w);
            if (idx + len - 1 < n && s.compare(idx, len, w) == 0) {
                v.kind = k;
                if (k == Value::Const) v.text = w;
                next = idx + len;
                return true;
            }
            return false;
        };
        if ((c == 'n' && word("null", Value::Null)) || (c == 't' && word("true", Value::True)) ||
            (c == 'f' && word("false", Value::False)) || (c == 'N' && word("NaN", Value::Const)) ||
            (c == 'I' && word("Infinity", Value::Const)) || (c == '-' && word("-Infinity", Value::Const)))
            return true;
        return number(idx, v, next);
    }
    bool object(size_t idx, Value& v, size_t& next) {
        v.kind = Value::Object;
        const size_t n = s.size();
        idx = skip(idx);
        if (idx >= n || s[idx] != '}') {
            for (;;) {
                if (idx >= n || s[idx] != '"') return fail("Expecting property name enclosed in double quotes", idx);
                std::string key;
                size_t after = 0;
                if (!string(idx + 1, key, after)) return false;
                idx = skip(after);
                if (idx >= n || s[idx] != ':') return fail("Expecting ':' delimiter", idx);
                idx = skip(idx + 1);
                Value item;
                if (!value(idx, item, after)) return false;
                v.members.emplace_back(key, std::move(item));
                idx = skip(after);
                if (idx < n && s[idx] == '}') break;
                if (idx >= n || s[idx] != ',') return fail("Expecting ',' delimiter", idx);
                const size_t comma = idx;
                idx = skip(idx + 1);
                if (idx < n && s[idx] == '}') return fail("Illegal trailing comma before end of object", comma);
            }
        }
        next = idx + 1;
        return true;
    }
    bool array(size_t idx, Value& v, size_t& next) {
        v.kind = Value::Array;
        const size_t n = s.size();
        idx = skip(idx);
        if (idx >= n || s[idx] != ']') {
            for (;;) {
                Value item;
                size_t after = 0;
                if (!value(idx, item, after)) return false;
                v.items.push_back(std::move(item));
                idx = skip(after);
                if (idx < n && s[idx] == ']') break;
                if (idx >= n || s[idx] != ',') return fail("Expecting ',' delimiter", idx);
                const size_t comma = idx;
                idx = skip(idx + 1);
                if (idx < n && s[idx] == ']') return fail("Illegal trailing comma before end of array", comma);
            }
        }
        next = idx + 1;
        return true;
    }
};

// A JSON file's bytes read leniently; false and `why` "<shown>:<line>:<column>: <what is wrong>" for a mistake of the
// text (res_tool.py json_read, word for word).
inline bool read(const std::string& data, const std::string& shown, Value& out, std::string& why) {
    if (!utf8(data)) {
        why = shown + ": not UTF-8 text";
        return false;
    }
    const std::string text = data.compare(0, 3, "\xEF\xBB\xBF") == 0 ? data.substr(3) : data;
    std::string s;
    size_t open_at = 0;
    int line = 0, column = 0;
    if (!clean(text, s, open_at)) {
        place(text, open_at, line, column);
        why = shown + ":" + std::to_string(line) + ":" + std::to_string(column) + ": a /* comment is never closed";
        return false;
    }
    if (s.compare(0, 3, "\xEF\xBB\xBF") == 0) {   // a second one: Python's json refuses it
        why = shown + ":1:1: Unexpected UTF-8 BOM (decode using utf-8-sig)";
        return false;
    }
    Scanner sc(s);
    size_t next = 0;
    bool ok = sc.value(sc.skip(0), out, next);
    if (ok) {
        next = sc.skip(next);
        if (next != s.size()) ok = sc.fail("Extra data", next);
    }
    if (!ok) {
        place(s, sc.at, line, column);
        why = shown + ":" + std::to_string(line) + ":" + std::to_string(column) + ": " + words(sc.msg);
        return false;
    }
    return true;
}

// What a value is, in words, for an error (res_tool.py json_what).
inline std::string what(const Value& v) {
    switch (v.kind) {
    case Value::Object: return "an object { }";
    case Value::Array: return "a list [ ]";
    case Value::True: return "true";
    case Value::False: return "false";
    case Value::Null: return "null";
    case Value::Const: return v.text + " (not a number of JSON)";
    case Value::Number: return "a number";
    default: return "a text";
    }
}

}  // namespace mod_json
