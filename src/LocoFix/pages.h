// The numbered page files of maps\ put together, one file a family (changes.md 667; tools/pages.py is the same rule in
// the build): maps\menu<n>.txt in maps\menu.txt, maps\menu<n>.lst in maps\menu.lst, maps\thanks.lst and
// maps\thanks<n>.txt in maps\thanks.txt, maps\editor_help\edithelp.lst and edithelp<n>.txt in maps\editor_help.txt -
// and the same in each language pack's lang\<code>\maps\. The game and LocoFix still open each page by its own name;
// maps_place.cpp hands them the page from the file. The pure part, without the game (tools/test_maps_place.cpp).
//
// The file: any lines first (a note for a person), then for each page a line [<name>] and the page's bytes as they
// are, then one line end before the next name's line. A page is what lies between the end of its name's line and the
// line end (CRLF or LF) before the next name's line or the file's end.
#pragma once

#include <cstddef>
#include <string>

namespace pages {

inline char low(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

inline bool digits(const std::string& s, size_t a, size_t b) {
    if (a >= b) return false;
    for (size_t i = a; i < b; ++i)
        if (s[i] < '0' || s[i] > '9') return false;
    return true;
}

// `name` (lower case) is <head><digits>.<ext>
inline bool numbered(const std::string& name, const char* head, const char* ext) {
    const std::string h = head, e = std::string(".") + ext;
    if (name.size() <= h.size() + e.size() || name.compare(0, h.size(), h) != 0 ||
        name.compare(name.size() - e.size(), e.size(), e) != 0)
        return false;
    return digits(name, h.size(), name.size() - e.size());
}

// For a path relative to the game folder (`\` or `/`, any case): true when it is a page of a family - maps\<page>, or
// maps\editor_help\<page> -, with the merged file's path in `merged` (maps\menu.txt ...) and the page's name in `page`
// (its own spelling). A pack's own pages are found by the caller under lang\<code>\ with the same `merged`.
inline bool family(const std::string& rel, std::string& merged, std::string& page) {
    std::string k;
    for (char c : rel) k += c == '/' ? '\\' : low(c);
    if (k.compare(0, 2, ".\\") == 0) k.erase(0, 2);
    if (k.compare(0, 5, "maps\\") != 0) return false;
    std::string rest = k.substr(5);
    size_t at = 5;
    const bool help = rest.compare(0, 12, "editor_help\\") == 0;
    if (help) {
        rest = rest.substr(12);
        at += 12;
    }
    if (rest.empty() || rest.find('\\') != std::string::npos) return false;
    const size_t offset = rel.compare(0, 2, ".\\") == 0 || rel.compare(0, 2, "./") == 0 ? 2 : 0;
    if (help) {
        if (rest != "edithelp.lst" && !numbered(rest, "edithelp", "txt")) return false;
        merged = "maps\\editor_help.txt";
    } else if (numbered(rest, "menu", "txt")) {
        merged = "maps\\menu.txt";
    } else if (numbered(rest, "menu", "lst")) {
        merged = "maps\\menu.lst";
    } else if (rest == "thanks.lst" || numbered(rest, "thanks", "txt")) {
        merged = "maps\\thanks.txt";
    } else {
        return false;
    }
    page = rel.substr(offset + at);
    return true;
}

// A name's line: [<letters, digits, _>.txt] or .lst, a CR before its LF allowed; its name in `name`.
inline bool mark(const std::string& line, std::string& name) {
    std::string l = line;
    if (!l.empty() && l.back() == '\r') l.pop_back();
    if (l.size() < 7 || l.front() != '[' || l.back() != ']') return false;
    const std::string n = l.substr(1, l.size() - 2);
    const size_t dot = n.rfind('.');
    if (dot == std::string::npos || dot == 0) return false;
    const std::string ext = n.substr(dot);
    std::string e;
    for (char c : ext) e += low(c);
    if (e != ".txt" && e != ".lst") return false;
    for (size_t i = 0; i < dot; ++i) {
        const char c = n[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_')) return false;
    }
    name = n;
    return true;
}

// The page `want` (any case) of the merged file `data`: true and its bytes in `out` when the file has it (the first
// of a name twice).
inline bool find(const std::string& data, const std::string& want, std::string& out) {
    std::string w;
    for (char c : want) w += low(c);
    size_t at = 0, start = std::string::npos;
    while (at <= data.size()) {
        const size_t end = data.find('\n', at);
        const size_t line_end = end == std::string::npos ? data.size() : end + 1;
        std::string name;
        if (mark(data.substr(at, (end == std::string::npos ? data.size() : end) - at), name)) {
            if (start != std::string::npos) {   // the page found ends before this name's line
                std::string page = data.substr(start, at - start);
                if (page.size() >= 2 && page.compare(page.size() - 2, 2, "\r\n") == 0) page.resize(page.size() - 2);
                else if (!page.empty() && page.back() == '\n') page.pop_back();
                out = page;
                return true;
            }
            std::string n;
            for (char c : name) n += low(c);
            if (n == w) start = line_end;
        }
        if (end == std::string::npos) break;
        at = line_end;
    }
    if (start == std::string::npos) return false;
    std::string page = start <= data.size() ? data.substr(start) : "";
    if (page.size() >= 2 && page.compare(page.size() - 2, 2, "\r\n") == 0) page.resize(page.size() - 2);
    else if (!page.empty() && page.back() == '\n') page.pop_back();
    out = page;
    return true;
}

}  // namespace pages
