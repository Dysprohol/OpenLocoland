// The files two games of a network match compare, by name (docs/dev/lockstep-design.md "Which files differ"): the
// pure part - the lists' text on the wire and its parser, the comparison, whose copy is changed, the words for the
// player and their fit on the MULTIPLAYER page. No Windows, no files: tools/test_mp_files.cpp tests it as it is.
//
// When the summed hashes of a group differ (the menu's FILES line, lan.cpp; the match's Hello, mp.cpp), the two
// games send each other that group's list - every file with its size, its FNV-1a 32 (mp.cpp file_hash) and its state
// against the list the build itself wrote (logs\installed.tsv: as Setup installed it, changed since, or not one of
// the install's) - and each names the files that differ: only here, only there, different. A list is text of
// printable ASCII, tokens apart by one space:
//
//   G:<group>:<n>:<total>          a group, then n of its total entries (fewer when the sender's room ran out)
//   <name>:<size>:<hash>:<state>   an entry: the name escaped (%XX for '%', ':', the space and every byte outside
//                                  0x21-0x7e), lower case; the size in decimal; 8 hex digits; i, c, x or ?
//
// The other side's list is untrusted input: parse() takes nothing of it unless all of it is one - a known group once,
// counts within the limits, every field of its kind and length, no name twice in a group, no control byte in a name.
// Its names are only compared and shown, never opened, never a path of this machine.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mp_files {

// A file's state against the build's own list (logs\installed.tsv).
constexpr char AS_INSTALLED = 'i', CHANGED = 'c', NOT_OURS = 'x', UNKNOWN = '?';

// The groups, as the handshakes compare them: the scripts the level compiles (the map's script and every file it
// includes, mp_files.cpp script_closure), the map's own files, objects.res, the mods merged in use, the mods in use
// one by one (named in the message only), the language pack's copies of the scripts (the script's logic: told whose
// pack is changed), the pictures of the world's types (the match only).
constexpr const char* GROUPS[] = {"scripts", "map", "objects", "mods", "modlist", "langscripts", "pictures"};
constexpr size_t MAX_ENTRIES = 1024;   // of a group
constexpr size_t MAX_TOTAL = 2048;     // of all groups of one list
constexpr size_t MAX_NAME = 120;       // a name, its bytes after unescaping (a longer one is sent cut to it): an entry,
                                       // escaped, stays within a line of the menu's records (lan.cpp, 512 bytes)
constexpr size_t MAX_TEXT = 200000;    // a list's text
// The MULTIPLAYER page's message (game/maps/menu.lgc.patch MultiDraw, lan.cpp TEXT_LINE): lines of the menu font
constexpr size_t PAGE_WIDTH = 44, PAGE_LINES = 5;

struct Entry {
    std::string name;   // lower case, '\' between folders, relative to the game folder
    uint32_t size = 0;
    uint32_t hash = 0;  // FNV-1a 32, 0 for a file that is not there
    char state = UNKNOWN;
};
struct Group {
    std::string id;
    std::vector<Entry> files;
    size_t total = 0;   // the entries the sender has; files.size() < total: a part only
    bool whole() const { return files.size() >= total; }
};

inline bool known_group(const std::string& id) {
    for (const char* g : GROUPS)
        if (id == g) return true;
    return false;
}

inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

// Whether a file of mods\.merged's top folder (its name, any case) is one a match compares. Not: the build mode's pages
// (shiftb_mods*.txt, and since 576 the placing boxes shiftb_place*.txt), written as a single game's Shift+B opens them;
// and a file still being written (<file>.<process>.new, mods_key::temporary) - a game killed or ended between writing it
// and putting it in its place leaves it, and only that player has it (622).
inline bool merged_compared(const std::string& file) {
    const std::string name = lower(file);
    const auto ends = [&](const char* tail) {
        const size_t n = std::char_traits<char>::length(tail);
        return name.size() > n && name.compare(name.size() - n, n, tail) == 0;
    };
    if (ends(".new")) return false;
    const bool page = name.compare(0, 11, "shiftb_mods") == 0 || name.compare(0, 12, "shiftb_place") == 0;
    return !(page && ends(".txt"));
}

// 633: where the renumbered copies of maps' scripts are written (mods.cpp script_copy: a map's own script with mods'
// numbers by name put right for this game). Not in mods\.merged\scripts\, the folder of the mods' scripts joined for
// the level, which a match compares whole (mp.cpp tree_hash, mp_mods_scripts_add): a copy of any map once opened was
// then part of every later match. A folder of mods\.merged whose name starts with a dot: the "mods" group lists only
// the top folder's files, the scripts' tree and the light looks read mods\.merged\scripts\ only, and no mod's folder
// (so no joined script's folder) starts with a dot.
constexpr char SCRIPT_COPIES[] = "mods\\.merged\\.renumbered\\";

// Whether a file of mods\.merged\scripts\'s own top folder (its name, any case) is a renumbered copy left there by a
// build before 633: any .lgc but the joined scripts' level.lgc and check.lgc (mods_scripts.cpp). The mods' own
// folders below it are not looked into.
inline bool old_script_copy(const std::string& file) {
    const std::string name = lower(file);
    if (name == "level.lgc" || name == "check.lgc") return false;
    return name.size() > 4 && name.compare(name.size() - 4, 4, ".lgc") == 0;
}

inline std::string escape(const std::string& name) {
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : name) {
        if (c > 0x20 && c < 0x7f && c != '%' && c != ':') {
            out += static_cast<char>(c);
        } else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

inline int hex_digit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// An escaped name back to its bytes; false for one that is not (a lone '%', a control byte, empty, too long).
inline bool unescape(const std::string& text, std::string& out) {
    out.clear();
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(text[i]);
        if (c <= 0x20 || c >= 0x7f || c == ':') return false;
        if (c == '%') {
            if (i + 2 >= text.size()) return false;
            const int a = hex_digit(text[i + 1]), b = hex_digit(text[i + 2]);
            if (a < 0 || b < 0) return false;
            c = static_cast<unsigned char>(a * 16 + b);
            if (c < 0x20 || c == 0x7f) return false;   // no control byte in a name
            i += 2;
        }
        out += static_cast<char>(c);
        if (out.size() > MAX_NAME) return false;
    }
    return !out.empty();
}

inline std::string entry_text(const Entry& e) {
    char t[40];
    std::snprintf(t, sizeof t, ":%lu:%08lx:%c", static_cast<unsigned long>(e.size), static_cast<unsigned long>(e.hash), e.state);
    return escape(lower(e.name).substr(0, MAX_NAME)) + t;
}

// The groups as one text, at most `room` bytes: each group's header, then as many of its entries as the room
// holds (the header says how many of how many went).
inline std::string encode(const std::vector<Group>& groups, size_t room = MAX_TEXT) {
    std::string out;
    for (const Group& g : groups) {
        const size_t total = (std::min)(g.files.size(), MAX_ENTRIES);
        std::vector<std::string> parts;
        size_t used = out.size() + 40 + g.id.size();
        for (size_t i = 0; i < total; ++i) {
            std::string t = entry_text(g.files[i]);
            if (used + t.size() + 1 > room) break;
            used += t.size() + 1;
            parts.push_back(std::move(t));
        }
        if (out.size() + 40 + g.id.size() > room) break;
        out += (out.empty() ? "" : " ") + std::string("G:") + g.id + ":" + std::to_string(parts.size()) + ":" + std::to_string(total);
        for (const std::string& p : parts) out += " " + p;
    }
    return out;
}

// Splits a text into pieces of at most `width` bytes at its spaces (a token longer than that is cut); the pieces
// joined by spaces give it back. The menu's records carry a line of 512 bytes at most.
inline std::vector<std::string> pieces(const std::string& text, size_t width) {
    std::vector<std::string> out;
    std::string line;
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find(' ', at);
        if (end == std::string::npos) end = text.size();
        std::string token = text.substr(at, end - at);
        at = end + 1;
        if (token.size() > width) token.resize(width);
        if (!line.empty() && line.size() + 1 + token.size() > width) {
            out.push_back(line);
            line.clear();
        }
        line += (line.empty() ? "" : " ") + token;
    }
    if (!line.empty()) out.push_back(line);
    return out;
}

inline bool number(const std::string& s, size_t max_digits, unsigned long long max, unsigned long long& v) {
    if (s.empty() || s.size() > max_digits) return false;
    v = 0;
    for (char c : s) {
        if (c < '0' || c > '9') return false;
        v = v * 10 + static_cast<unsigned>(c - '0');
    }
    return v <= max;
}

inline std::vector<std::string> split(const std::string& s, char sep) {
    std::vector<std::string> out;
    size_t at = 0;
    for (;;) {
        const size_t end = s.find(sep, at);
        out.push_back(s.substr(at, end == std::string::npos ? std::string::npos : end - at));
        if (end == std::string::npos) return out;
        at = end + 1;
    }
}

// The other side's lists. False, with `why` and nothing in `out`, at the first thing that is not one.
inline bool parse(const std::string& text, std::vector<Group>& out, std::string* why = nullptr) {
    out.clear();
    auto no = [&](const char* what) {
        if (why) *why = what;
        out.clear();
        return false;
    };
    if (text.size() > MAX_TEXT) return no("too long");
    if (text.empty()) return true;
    const std::vector<std::string> tokens = split(text, ' ');
    std::set<std::string> groups;
    size_t all = 0;
    for (size_t i = 0; i < tokens.size();) {
        const std::vector<std::string> head = split(tokens[i++], ':');
        unsigned long long n = 0, total = 0;
        if (head.size() != 4 || head[0] != "G") return no("not a group's header");
        if (!known_group(head[1]) || !groups.insert(head[1]).second) return no("an unknown group, or one twice");
        if (!number(head[2], 4, MAX_ENTRIES, n) || !number(head[3], 6, 100000, total) || total < n) return no("a group's count");
        all += static_cast<size_t>(n);
        if (all > MAX_TOTAL) return no("too many entries");
        Group g;
        g.id = head[1];
        g.total = static_cast<size_t>(total);
        std::set<std::string> names;
        for (unsigned long long k = 0; k < n; ++k) {
            if (i >= tokens.size()) return no("fewer entries than the header says");
            const std::vector<std::string> f = split(tokens[i++], ':');
            Entry e;
            unsigned long long size = 0;
            if (f.size() != 4 || !unescape(f[0], e.name)) return no("an entry's name");
            if (!number(f[1], 10, 0xffffffffull, size)) return no("an entry's size");
            if (f[2].size() != 8) return no("an entry's hash");
            uint32_t h = 0;
            for (char c : f[2]) {
                const int d = hex_digit(c);
                if (d < 0) return no("an entry's hash");
                h = h << 4 | static_cast<uint32_t>(d);
            }
            if (f[3].size() != 1 || (f[3][0] != AS_INSTALLED && f[3][0] != CHANGED && f[3][0] != NOT_OURS && f[3][0] != UNKNOWN))
                return no("an entry's state");
            e.name = lower(e.name);
            if (!names.insert(e.name).second) return no("a name twice in a group");
            e.size = static_cast<uint32_t>(size);
            e.hash = h;
            e.state = f[3][0];
            g.files.push_back(std::move(e));
        }
        out.push_back(std::move(g));
    }
    return true;
}

// ---- the scripts a level compiles ----

// The files a script includes: the path of every `#include "<path>"` in it. Comments are not told apart (a line
// commented out still counts) and nor are #ifdef blocks: the set is never smaller than what the compiler reads, only
// larger - more compared, never less. A path of more than 260 bytes or over a line's end is no path.
inline std::vector<std::string> includes(const std::string& text) {
    std::vector<std::string> out;
    const std::string low = lower(text);
    for (size_t at = 0; (at = low.find("#include", at)) != std::string::npos;) {
        at += 8;
        while (at < low.size() && (low[at] == ' ' || low[at] == '\t')) ++at;
        if (at >= low.size() || low[at] != '"') continue;
        const size_t end = low.find('"', at + 1);
        if (end == std::string::npos) break;
        const std::string path = text.substr(at + 1, end - at - 1);
        at = end + 1;
        if (path.empty() || path.size() > 260 || path.find_first_of("\r\n") != std::string::npos) continue;
        out.push_back(path);
    }
    return out;
}

// A path of a script as the game folder holds it: lower case, '\' between folders, no ".\" in front. False for one
// that leaves the game folder (a drive, a leading '\', "..") or is none: such a file is compared by its name alone.
inline bool game_path(std::string& p) {
    p = lower(p);
    for (char& c : p)
        if (c == '/') c = '\\';
    while (p.compare(0, 2, ".\\") == 0) p.erase(0, 2);
    if (p.empty() || p.find(':') != std::string::npos || p[0] == '\\') return false;
    for (const std::string& part : split(p, '\\'))
        if (part.empty() || part == "..") return false;
    return true;
}

// The files LocoFix may open in place of `path` (options.cpp's CreateFileA: <name>_on.lgc - pvp in a match, a
// whole's kind of the level, the launcher's Cheats and All missions outside one; wholes.cpp's <name>_beside.lgc - the
// citadel beside the authors' own): compared too, those that are there.
inline std::vector<std::string> variants(const std::string& path) {
    if (path.size() < 5 || path.compare(path.size() - 4, 4, ".lgc") != 0) return {};
    const std::string base = path.substr(0, path.size() - 4);
    return {base + "_on.lgc", base + "_beside.lgc"};
}

// ---- the comparison ----

enum Kind { ONLY_MINE = 0, ONLY_THEIRS = 1, DIFFERENT = 2 };
struct Item {
    std::string name;
    Kind kind = DIFFERENT;
    Entry mine, theirs;   // the side's entry (empty name where it has none)
};

// The files of one group that differ, by name. A side's list that is only a part (the room ran out) names no file
// "only" on the other side: it may be among those not sent.
inline std::vector<Item> compare(const Group& mine, const Group& theirs) {
    std::map<std::string, const Entry*> a, b;
    for (const Entry& e : mine.files) a[lower(e.name)] = &e;
    for (const Entry& e : theirs.files) b[lower(e.name)] = &e;
    std::vector<Item> out;
    for (const auto& [name, e] : a) {
        const auto it = b.find(name);
        if (it == b.end()) {
            if (theirs.whole()) out.push_back({name, ONLY_MINE, *e, Entry()});
        } else if (it->second->hash != e->hash || it->second->size != e->size) {
            out.push_back({name, DIFFERENT, *e, *it->second});
        }
    }
    for (const auto& [name, e] : b)
        if (!a.count(name) && mine.whole()) out.push_back({name, ONLY_THEIRS, Entry(), *e});
    return out;
}

// Whose copy is changed, as both sides' states tell. A file changed since the install or not one of it makes that
// side's copy changed; a file of the install that one side has and the other lacks makes the other's (it lost it).
enum Whose { NOT_KNOWN = 0, MINE = 1, THEIRS = 2, BOTH = 3, NEITHER = 4 };
inline bool changed(char state) { return state == CHANGED || state == NOT_OURS; }
inline Whose whose(const std::vector<Item>& items) {
    bool mine = false, theirs = false, clean = !items.empty();
    for (const Item& i : items) {
        const bool m = (i.kind != ONLY_THEIRS && changed(i.mine.state)) || (i.kind == ONLY_THEIRS && i.theirs.state == AS_INSTALLED);
        const bool t = (i.kind != ONLY_MINE && changed(i.theirs.state)) || (i.kind == ONLY_MINE && i.mine.state == AS_INSTALLED);
        mine = mine || m;
        theirs = theirs || t;
        clean = clean && i.kind == DIFFERENT && i.mine.state == AS_INSTALLED && i.theirs.state == AS_INSTALLED;
    }
    if (mine && theirs) return BOTH;
    if (mine) return MINE;
    if (theirs) return THEIRS;
    return clean ? NEITHER : NOT_KNOWN;
}
// For the language packs' scripts, whose names differ with the language: a side is changed when one of its own
// entries is, whatever the other has.
inline Whose whose_by_state(const Group& mine, const Group& theirs) {
    bool m = false, t = false;
    for (const Entry& e : mine.files) m = m || changed(e.state);
    for (const Entry& e : theirs.files) t = t || changed(e.state);
    return m && t ? BOTH : m ? MINE : t ? THEIRS : NOT_KNOWN;
}

// ---- the words ----

// The pack's text of a key, the English one when the pack has none (lan.cpp: ui_text).
using Text = std::function<std::string(const char* key, const char* english)>;

// `text` with %1 (and %2) put in: a name from the other side is never a format.
inline std::string fill(std::string text, const std::string& one, const std::string& two = std::string()) {
    for (size_t at; (at = text.find("%1")) != std::string::npos;) text.replace(at, 2, std::string(1, '\x01'));
    for (size_t at; (at = text.find("%2")) != std::string::npos;) text.replace(at, 2, std::string(1, '\x02'));
    std::string out;
    for (char c : text) out += c == '\x01' ? one : c == '\x02' ? two : std::string(1, c);
    return out;
}

// "a, b, c and 4 more" - the first `shown` names.
inline std::string names(const std::vector<std::string>& list, const Text& t, size_t shown = 3) {
    std::string out;
    for (size_t i = 0; i < list.size() && i < shown; ++i) out += (i ? ", " : "") + list[i];
    if (list.size() > shown) out += " " + fill(t("MpFilesMore", "and %1 more"), std::to_string(list.size() - shown));
    return out;
}

inline std::string group_words(const std::string& id, const Text& t) {
    if (id == "scripts") return t("MpFilesScripts", "scripts");
    if (id == "map") return t("MpFilesMap", "files of the map");
    if (id == "objects") return t("MpFilesObjects", "the game's objects (objects.res)");
    if (id == "pictures") return t("MpFilesPictures", "pictures");
    if (id == "langscripts") return t("MpFilesLangScripts", "scripts of the language pack");
    return t("MpFilesMods", "mods");
}

// The sentence for a group whose files differ: what, whose, the first names; the likely cause; what to do. Each
// part a sentence of its own, so that fit() can leave out the last ones on a small page.
struct Words {
    std::string what, cause, todo;
    std::vector<std::string> all() const {
        std::vector<std::string> out;
        for (const std::string* s : {&what, &todo, &cause})
            if (!s->empty()) out.push_back(*s);
        return out;
    }
};
inline Words words_for(const std::string& id, const std::vector<Item>& items, Whose w, const Text& t) {
    Words out;
    std::vector<std::string> list;
    for (const Item& i : items) list.push_back(i.name);
    const std::string group = group_words(id, t), shown = names(list, t);
    switch (w) {
    case MINE: out.what = fill(t("MpFilesMine", "Your game has changed %1: %2."), group, shown); break;
    case THEIRS: out.what = fill(t("MpFilesTheirs", "The other player's game has changed %1: %2."), group, shown); break;
    case BOTH: out.what = fill(t("MpFilesBoth", "Both games have changed %1: %2."), group, shown); break;
    case NEITHER:
        out.what = fill(t("MpFilesClean", "The two games differ in %1, though both are as Setup installed them: %2."), group, shown);
        break;
    default: out.what = fill(t("MpFilesDiffer", "The two games differ in %1: %2."), group, shown); break;
    }
    if (w == NEITHER) {
        out.cause = t("MpCauseClean", "Not your doing: two clean copies of one version must agree - please report it (MAKE A PROBLEM REPORT).");
        return out;
    }
    if (id == "scripts") out.cause = t("MpCauseScripts", "Probably a mod or a map copied over the game's files.");
    else if (id == "map") out.cause = t("MpCauseMap", "Probably another copy of the map.");
    else if (id == "objects") out.cause = t("MpCauseObjects", "Probably a mod copied over the game's files.");
    else if (id == "pictures") out.cause = t("MpCausePictures", "Probably a mod or a map copied over the game's pictures.");
    else if (id == "langscripts") out.cause = t("MpCauseLangScripts", "Probably a changed language pack.");
    if (id == "map") out.todo = t("MpDoMap", "Both players need the same copy of the map.");
    else if (w == MINE) out.todo = t("MpDoMine", "Run Setup again on your computer: it puts the game's own files back; maps, scores and progress stay.");
    else if (w == THEIRS) out.todo = t("MpDoTheirs", "Run Setup again on the other player's computer: it puts the game's own files back; maps, scores and progress stay.");
    else out.todo = t("MpDoBoth", "Run Setup again on both computers: it puts the game's own files back; maps, scores and progress stay.");
    return out;
}

// When the mod lists agree and the merged files differ (606), what this game knows of the numbering, by itself - the
// other side sends nothing new: NOT_PLAIN, its own numbering is not the one a fresh copy of the same mods gives
// (mods.cpp mods_numbering_plain); PLAIN_THEIRS_DIFFERS, its own is, and the other side's merged objects.res differs
// (with the same mods, two plain numberings give the same objects.res, so likeliest the other's numbering is not
// plain - but not surely: an icon atlas one side could not read, mods.cpp plan_icons, changes objects.res too, so the
// words only point at the other page and say today's what to do beside it); PLAIN, its own is and objects.res agrees -
// numbering is not the cause. NUMBERING_NOT_KNOWN: today's words.
enum Numbering { NUMBERING_NOT_KNOWN, NOT_PLAIN, PLAIN_THEIRS_DIFFERS, PLAIN };

// The case of `items` (the "mods" group's files that differ) for a game whose own numbering is `plain` or not.
inline Numbering numbering_case(const std::vector<Item>& items, bool plain) {
    if (!plain) return NOT_PLAIN;
    for (const Item& i : items) {
        std::string n = i.name;
        for (char& c : n) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
        if (n == "mods\\.merged\\objects.res") return PLAIN_THEIRS_DIFFERS;
    }
    return PLAIN;
}

// The mods in use, one by one ("modlist": a mod's folder and the hash of its files): which only here, only there,
// in another version. Empty when the lists agree: the merged files then differ for another reason - the numbering
// when `numbering` says so (606: what this game's player is to do, or that the other one is told), else said so.
inline Words words_for_mods(const std::vector<Item>& items, const Text& t, Numbering numbering = NUMBERING_NOT_KNOWN) {
    Words out;
    std::vector<std::string> here, there, other;
    for (const Item& i : items) (i.kind == ONLY_MINE ? here : i.kind == ONLY_THEIRS ? there : other).push_back(i.name);
    std::string s;
    if (!here.empty()) s += fill(t("MpModsHere", "Mods only in your game: %1."), names(here, t));
    if (!there.empty()) s += (s.empty() ? "" : " ") + fill(t("MpModsThere", "Mods only in the other player's game: %1."), names(there, t));
    if (!other.empty()) s += (s.empty() ? "" : " ") + fill(t("MpModsOther", "Mods in another version: %1."), names(other, t));
    if (s.empty() && numbering == NOT_PLAIN) {
        // the one file a player is told to delete: numbers.tsv, which a fresh start writes again in the usual order (named
        // as "numbers.tsv in mods\.merged": in the packs' texts a backslash and n is a new line)
        out.what = t("MpModsNumbering", "Same mods, numbered here in an unusual order.");
        out.todo = t("MpDoNumbering", "Close the game, delete numbers.tsv in mods\\.merged, then join again.");
        out.cause = t("MpCauseNumbering", "Bare numbers in your maps' scripts then mean other objects; the editor offers a fix.");
        return out;
    }
    if (s.empty() && numbering == PLAIN_THEIRS_DIFFERS) {   // a hint, not a promise: the other page may not say it
        out.what = t("MpModsNumberedThere", "Same mods, merged differently. If the other player's page says to delete numbers.tsv, that is the cause.");
        out.todo = t("MpDoMods", "Use the same mods on both computers (the mods folder, the launcher's Mods box).");
        return out;
    }
    if (s.empty()) s = t("MpModsMerged", "The two games merged their mods differently.");
    out.what = s;
    out.todo = t("MpDoMods", "Use the same mods on both computers (the mods folder, the launcher's Mods box).");
    return out;
}

// ---- the page ----

// `text` in lines of at most `width` characters, cut at spaces (a word longer than a line is cut).
inline std::vector<std::string> wrap(const std::string& text, size_t width) {
    std::vector<std::string> lines;
    std::string rest = text;
    auto trim = [](std::string s) {
        while (!s.empty() && s.front() == ' ') s.erase(s.begin());
        while (!s.empty() && s.back() == ' ') s.pop_back();
        return s;
    };
    rest = trim(rest);
    while (!rest.empty()) {
        size_t cut = rest.size();
        if (cut > width) {
            cut = rest.rfind(' ', width);
            if (cut == std::string::npos || cut == 0) cut = width;
        }
        lines.push_back(trim(rest.substr(0, cut)));
        rest = trim(rest.substr(cut));
    }
    return lines;
}

// The sentences that fit `lines` lines of `width`: the first always (cut to the lines), then each next one while it
// fits whole - the cause and the rest go to the log only.
inline std::string fit(const std::vector<std::string>& sentences, size_t width, size_t lines) {
    std::string out;
    for (const std::string& s : sentences) {
        const std::string next = out.empty() ? s : out + " " + s;
        if (wrap(next, width).size() <= lines || out.empty()) out = next;
        else break;
    }
    std::vector<std::string> w = wrap(out, width);
    if (w.size() > lines) {
        w.resize(lines);
        std::string& last = w.back();
        if (last.size() + 3 > width) last.resize(width > 3 ? width - 3 : 0);
        last += "...";
        out.clear();
        for (const std::string& l : w) out += (out.empty() ? "" : " ") + l;
    }
    return out;
}

}  // namespace mp_files
