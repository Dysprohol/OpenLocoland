// A mod's own scripts, read and made ready to be joined into a level's script (docs/dev/mods.md "A mod's script";
// res_tool.py prepare_scripts is the same rule, line for line, and tools/test_mods.py compares the two).
//
// A mod may carry scripts\*.lgc: ordinary script text - globals, #defines, functions -, with two entry functions of no
// parameters, MapInit() (once, at the level's first step of play) and MapLoop() (every step of play). All of a level's
// scripts are compiled as ONE text by the engine's compiler, which has one flat list of names: a name declared twice is
// the end of the compile, and a local variable may not have the name of any global declared before it. So every name a
// mod's files declare - its functions, their parameters, its globals, its locals, its labels, its #define names - is
// written as mod_<id>__<name> everywhere in its text (the id's '-' as '_'), outside strings and comments; a name it does
// not declare is the game's script API (export.lgc, basefunctions.lgc ...) or OpenLocoland's and stays. The renaming
// keeps every line where it was, so an error of the compiler's names the mod's file and line.
//
// Building on another mod: a mod that names another in its depends (requires= of a mod.ini) or its optional list may use
// that mod's top-level names - its functions, its globals, its #defines - written <id>::<name> (glow_lib::LightOn(x)),
// the id with a '-' written '_' as in the names (a '-' is the compiler's minus). Everything a mod's files declare at the
// top level is visible so; what is declared inside a function is not. A single ':' is the compiler's label, so the
// two-colon form cannot be mistaken for code. Naming a mod that is not in its depends, or a name that mod does not
// declare, leaves the script out with a line naming both mods.
//
// Refused, each leaving the mod's script out (its objects stay) with a line naming the file and the line:
// - #include of anything but the mod's own scripts\ files (those are joined once each, the included one first);
// - extern (the game's and OpenLocoland's functions are there already; a wrong parameter count is the interpreter's one
//   fatal error, and the numbers are not a mod's to take);
// - a call that reads what differs from one player's computer to another's - the keys, the mouse, the screen and the
//   view, the files, the registry, the language, music and films playing, real time, the mods list -, so a level plays
//   the same everywhere (multiplayer will be lockstep);
// - a declared name beginning with mod_ (the mods' prefix), and writing another mod's renamed name instead of <id>::<name>.
// A function named like an engine event (main, UnitCreated, F1305_0 ...) is said in a note: in a mod's script it is an
// ordinary function, renamed like any, which the engine never calls.
#pragma once

#include "mods_merge.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace mod_scripts {

using mods_merge::lower;

// The calls a mod's script may not make: what differs between players' computers (export.lgc's numbers; MouseScreenX/Y
// and ModCount/ModName/ModState are OpenLocoland's). Writing files, the registry, maps and demos, Exec and Exit are in
// it as well: a mod's script changes the level, nothing outside it.
const char* const REFUSED[] = {
    "GetKey", "GetInputX", "GetInputY", "GetInputState", "GetScreenInputX", "GetScreenInputY", "MouseScreenX",
    "MouseScreenY", "MenuNVidUnderCursor", "MenuNDirUnderCursor", "MenuLClick", "MenuRClick", "SetMouseClick",
    "GetScrollType", "ScreenX", "ScreenY", "ToScreenX", "ToScreenY", "IsPlayMusic", "IsPlayMovie", "GetEffectState",
    "GetString", "GetReg", "SetReg", "DelReg", "GetDefaultRegPath", "FOpen", "FCreate", "FRead", "FWrite", "FEof", "FClose",
    "Load", "Save", "SaveDemo", "MenuLoad", "Exec", "Exit", "GetNetInfo", "Send", "Receive", "SetNet", "GetNetKey",
    "GetNetInputState", "ModCount", "ModName", "ModState"};
// The engine's events by name (g_scriptEventNames, 0x47b470), and F<n>_<x> below.
const char* const EVENTS[] = {"main", "TrainNotAmmo", "TrainNotPower", "TrainDamage", "TrainCreated", "TrainSplit", "TrainDestroy",
                              "TrainDestroyPower", "TrainArrive", "TrainAttacked", "DepoDestroy", "DepoBirth", "DepoAttacked",
                              "DepoFree", "BuildingCapture", "MasterDestroy", "MineBlast", "MineRemove", "EnemyLinked",
                              "TrainClash", "UnitCreated", "UnitDestroy"};
const char* const KEYWORDS[] = {"int", "string", "if", "else", "iff", "while", "do", "for", "break", "continue", "goto",
                                "return", "sizeof", "extern", "static"};

inline bool word_start(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
inline bool word_char(char c) { return word_start(c) || (c >= '0' && c <= '9'); }

// The names' prefix of a mod: mod_<id>__, the id's '-' as '_'.
inline std::string prefix_of(const std::string& id) {
    std::string p = "mod_";
    for (char c : id) p += c == '-' ? '_' : c;
    return p + "__";
}
// The id as a script writes it before :: and in MOD_<id>: '-' as '_'.
inline std::string script_id(const std::string& id) {
    std::string s = id;
    for (char& c : s)
        if (c == '-') c = '_';
    return s;
}

struct Token {
    enum Kind { Space, Comment, String, Char, Number, Word, Punct } kind;
    size_t at, size;
    int line;   // 1-based
};

// The compiler's lexer rules, as the engine reads them (Script_SkipSpace 0x439040, Script_ReadStringLiteral 0x439970,
// Script_CompilePrimary's character): // to the line's end; /* to the first '/' after a '*' - the opener's own '*'
// counts, so "/*/" is a whole comment; "..." to the next '"' over line ends, '\' taking the next character (or the line
// end) with it; 'c' exactly one character between quotes, no escape ('\' is the backslash); names of letters, digits
// and _, numbers (0x...), :: as one token, any other character alone. A text the engine reads as code is code here too
// - else a call could hide in what only this reader took for a comment or a text.
inline std::vector<Token> lex(const std::string& t) {
    std::vector<Token> out;
    size_t i = 0;
    int line = 1;
    const size_t n = t.size();
    while (i < n) {
        const size_t start = i;
        const int start_line = line;
        Token::Kind kind;
        const char c = t[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            while (i < n && (t[i] == ' ' || t[i] == '\t' || t[i] == '\r' || t[i] == '\n')) line += t[i++] == '\n';
            kind = Token::Space;
        } else if (c == '/' && i + 1 < n && t[i + 1] == '/') {
            while (i < n && t[i] != '\n') ++i;
            kind = Token::Comment;
        } else if (c == '/' && i + 1 < n && t[i + 1] == '*') {
            i += 2;   // at the character after "/*"; the comment ends at a '/' whose previous character is '*'
            while (i < n && !(t[i] == '/' && t[i - 1] == '*')) line += t[i++] == '\n';
            i = i < n ? i + 1 : n;
            kind = Token::Comment;
        } else if (c == '"') {
            for (++i; i < n && t[i] != '"'; ++i) {
                if (t[i] == '\\' && i + 1 < n) ++i;   // the next character, a line end too, goes with it
                if (t[i] == '\n') ++line;
            }
            if (i < n) ++i;
            kind = Token::String;
        } else if (c == '\'' && i + 2 < n && t[i + 2] == '\'') {
            line += t[i + 1] == '\n';
            i += 3;
            kind = Token::Char;
        } else if (c >= '0' && c <= '9') {
            while (i < n && word_char(t[i])) ++i;
            kind = Token::Number;
        } else if (word_start(c)) {
            while (i < n && word_char(t[i])) ++i;
            kind = Token::Word;
        } else {
            i += c == ':' && i + 1 < n && t[i + 1] == ':' ? 2 : 1;
            kind = Token::Punct;
        }
        out.push_back({kind, start, i - start, start_line});
    }
    return out;
}

struct File {
    std::string name;   // as in the scripts folder (lights.lgc)
    std::string text;   // as read, then renamed
    std::vector<std::string> includes;   // the own files it includes, as named in it
};

// What a mod's scripts\ gave, before and after the renaming.
struct Prepared {
    std::string id, prefix;
    bool has_scripts = false;              // a scripts folder with .lgc files (or a "scripts" list)
    bool ok = false;                       // ready to be joined
    std::vector<File> files;               // in the order to join them (an included file before the one including it)
    std::vector<std::string> globals;      // the top-level names it declares (functions, variables, #defines): what others see
    std::vector<std::string> needs;        // the mods it names with <id>::, by id, in the order first named
    bool map_init = false, map_loop = false;
    std::vector<std::string> notes;        // lines for logs\mods.txt that leave nothing out
    std::string error;                     // why the script is left out ("" when ok): "scripts\a.lgc:12: ..."
};

inline bool listed(const char* const* list, size_t n, const std::string& s) {
    for (size_t i = 0; i < n; ++i)
        if (s == list[i]) return true;
    return false;
}
inline bool is_event_name(const std::string& s) {
    if (listed(EVENTS, sizeof EVENTS / sizeof *EVENTS, s)) return true;
    if (s.size() < 4 || s[0] != 'F') return false;   // F<3 or 4 digits>_<...>: an object type's handler
    size_t d = 1;
    while (d < s.size() && s[d] >= '0' && s[d] <= '9') ++d;
    return d >= 4 && d <= 5 && d < s.size() && s[d] == '_';
}

// The .lgc files of a scripts folder, by name (case ignored first), as mods_merge::json_names orders.
inline std::vector<std::string> lgc_names(const std::string& dir) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        const std::string f = fd.cFileName;
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && f.size() > 4 && lower(f.substr(f.size() - 4)) == ".lgc") out.push_back(f);
    } while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& x, const std::string& y) { return lower(x) != lower(y) ? lower(x) < lower(y) : x < y; });
    return out;
}

// The significant tokens' indices (no space, no comment).
inline std::vector<size_t> significant(const std::vector<Token>& toks) {
    std::vector<size_t> s;
    for (size_t i = 0; i < toks.size(); ++i)
        if (toks[i].kind != Token::Space && toks[i].kind != Token::Comment) s.push_back(i);
    return s;
}

struct Scan {
    std::vector<std::string> declared;      // every name the file declares
    std::vector<std::string> top;           // ... at the top level
    std::vector<std::pair<std::string, int>> events;   // functions named like engine events, with their line
    std::vector<std::pair<std::string, int>> includes; // #include texts, with their line
    bool map_init = false, map_loop = false;
    std::string error;                      // "<line>: ..."
};

// The names a file declares, and its #includes. `file`: as shown in the lines.
inline Scan scan(const std::string& text) {
    Scan sc;
    const std::vector<Token> toks = lex(text);
    const std::vector<size_t> sig = significant(toks);
    const auto str = [&](size_t k) { return k < sig.size() ? text.substr(toks[sig[k]].at, toks[sig[k]].size) : std::string(); };
    const auto kind = [&](size_t k) { return k < sig.size() ? toks[sig[k]].kind : Token::Space; };
    const auto line = [&](size_t k) { return k < sig.size() ? toks[sig[k]].line : 0; };
    const auto add = [&](const std::string& name, bool top) {
        if (std::find(sc.declared.begin(), sc.declared.end(), name) == sc.declared.end()) sc.declared.push_back(name);
        if (top && std::find(sc.top.begin(), sc.top.end(), name) == sc.top.end()) sc.top.push_back(name);
    };
    const auto fail = [&](size_t k, const std::string& why) {
        if (sc.error.empty()) sc.error = std::to_string(line(k)) + ": " + why;
    };
    // int a, *b, c[3] = {1, 2, 3}, d = F(1, 2); - the names after the type, a '*' or a ',' outside brackets
    const auto declaration = [&](size_t k, bool top) -> size_t {   // k: the token after int / string; returns the ';'
        bool expect = true;
        int nest = 0;
        for (; k < sig.size(); ++k) {
            const std::string s = str(k);
            if (nest == 0 && s == ";") return k;
            if (s == "(" || s == "[" || s == "{") ++nest;
            else if (s == ")" || s == "]" || s == "}") --nest;
            if (nest < 0) return k;
            if (nest == 0 && s == ",") expect = true;
            else if (expect && s == "*") continue;
            else if (expect && kind(k) == Token::Word) {
                add(s, top);
                expect = false;
            } else if (nest == 0) {
                expect = false;
            }
        }
        return k;
    };
    int depth = 0;
    for (size_t k = 0; k < sig.size(); ++k) {
        const std::string s = str(k);
        if (s == "#") {
            const std::string d = str(k + 1);
            if (d == "define" && kind(k + 2) == Token::Word) {
                add(str(k + 2), true);
                k += 2;
            } else if (d == "include") {
                if (kind(k + 2) == Token::String) sc.includes.emplace_back(str(k + 2), line(k));
                else fail(k, "#include: a file name in quotes is expected");
                k += 2;
            } else {
                ++k;   // #ifdef / #ifndef / #undef NAME: a use of the name, renamed when declared
            }
            continue;
        }
        if (s == "{") {
            ++depth;
            continue;
        }
        if (s == "}") {
            if (depth > 0) --depth;
            continue;
        }
        if (kind(k) != Token::Word) continue;
        if (s == "extern") {
            fail(k, "extern: a mod's script declares no engine functions - the game's and OpenLocoland's are there already");
            continue;
        }
        if (s == "static" && (str(k + 1) == "int" || str(k + 1) == "string")) continue;
        if (s == "int" || s == "string") {
            k = declaration(k + 1, depth == 0);
            continue;
        }
        if (listed(KEYWORDS, sizeof KEYWORDS / sizeof *KEYWORDS, s)) continue;
        if (depth == 0 && str(k + 1) == "(") {   // a function: Name(int a, string b = "x") { ... }
            add(s, true);
            if (is_event_name(s)) sc.events.emplace_back(s, line(k));
            size_t j = k + 2;
            int nest = 0, params = 0;
            bool expect = false;
            for (; j < sig.size(); ++j) {
                const std::string p = str(j);
                if (nest == 0 && p == ")") break;
                if (p == "(" || p == "[" || p == "{") ++nest;
                else if (p == ")" || p == "]" || p == "}") --nest;
                if (nest == 0 && (p == "int" || p == "string")) {
                    expect = true;
                    ++params;
                } else if (expect && p == "*") {
                    continue;
                } else if (expect && kind(j) == Token::Word) {
                    add(p, false);
                    expect = false;
                } else {
                    expect = false;
                }
            }
            if ((s == "MapInit" || s == "MapLoop") && params > 0)
                fail(k, s + "(): the entry functions take no parameters");
            if (s == "MapInit") sc.map_init = true;
            if (s == "MapLoop") sc.map_loop = true;
            k = j;
            continue;
        }
        // a label: a name with one ':' after it, where a statement starts
        if (depth > 0 && str(k + 1) == ":" && (k == 0 || str(k - 1) == ";" || str(k - 1) == "{" || str(k - 1) == "}")) add(s, false);
    }
    return sc;
}

// A mod's scripts, read: the files in the order to join them, each with its #includes of its own files; `error` the
// first mistake of the reading (a file named but missing, an include of a file not its own, a circle).
inline void read_files(const std::string& folder, const std::vector<std::string>& listed_order, bool has_list, Prepared& p) {
    const std::string dir = folder + "\\scripts";
    const std::vector<std::string> found = lgc_names(dir);
    std::vector<std::string> order;
    if (has_list) {
        for (const std::string& f : listed_order) {
            std::string real;
            for (const std::string& g : found)
                if (lower(g) == lower(f)) real = g;
            if (real.empty()) {
                p.error = "mod.json: scripts: '" + f + "' is not in its scripts folder";
                return;
            }
            if (std::find(order.begin(), order.end(), real) == order.end()) order.push_back(real);
        }
        for (const std::string& g : found)
            if (std::find(order.begin(), order.end(), g) == order.end())
                p.notes.push_back("scripts\\" + g + " is not in mod.json's scripts - it is not joined");
    } else {
        order = found;
    }
    p.has_scripts = has_list || !found.empty();
    std::map<std::string, File> files;   // lower(name) -> file
    for (const std::string& f : found) {
        File file;
        file.name = f;
        if (!mods_merge::read_file(dir + "\\" + f, file.text)) {
            p.error = "scripts\\" + f + ": it cannot be read";
            return;
        }
        if (file.text.compare(0, 3, "\xEF\xBB\xBF") == 0) file.text.replace(0, 3, "   ");   // a UTF-8 mark: spaces, the columns kept
        files[lower(f)] = file;
    }
    // each file after the files it includes, each once
    std::vector<std::string> placed, stack;
    std::string err;
    const auto place = [&](const auto& self, const std::string& name) -> void {
        if (!err.empty() || std::find(placed.begin(), placed.end(), lower(name)) != placed.end()) return;
        if (std::find(stack.begin(), stack.end(), lower(name)) != stack.end()) {
            std::string circle;
            for (const std::string& s : stack) circle += files[s].name + ", ";
            err = "#include goes round in a circle: " + circle + files[lower(name)].name;
            return;
        }
        stack.push_back(lower(name));
        File& file = files[lower(name)];
        const Scan sc = scan(file.text);
        for (const auto& [inc, line] : sc.includes) {
            std::string path = inc.substr(1, inc.size() - (inc.size() > 1 && inc.back() == '"' ? 2 : 1));
            std::string own = path;
            if (lower(own).compare(0, 8, "scripts\\") == 0 || lower(own).compare(0, 8, "scripts/") == 0) own = own.substr(8);
            const bool plain = !own.empty() && own.find_first_of("\\/:") == std::string::npos && files.count(lower(own));
            if (!plain) {
                err = "scripts\\" + file.name + ":" + std::to_string(line) + ": #include \"" + path +
                      "\": a mod's script includes only its own files of its scripts folder (the game's script functions are there already)";
                return;
            }
            file.includes.push_back(files[lower(own)].name);
            self(self, own);
        }
        stack.pop_back();
        placed.push_back(lower(name));
    };
    for (const std::string& f : order) place(place, f);
    if (!err.empty()) {
        p.error = err;
        return;
    }
    for (const std::string& f : placed) p.files.push_back(files[f]);
}

// Step 1 of 2: the files read and their names found (`p.globals`, the entries). `types`: the mod's own object types'
// names (for GetModVid("name")); the manifest gives the scripts list.
inline Prepared read_mod(const std::string& id, const std::string& folder, const std::vector<std::string>& scripts_list, bool has_list) {
    Prepared p;
    p.id = id;
    p.prefix = prefix_of(id);
    read_files(folder, scripts_list, has_list, p);
    if (!p.error.empty() || p.files.empty()) return p;
    for (const File& f : p.files) {
        const Scan sc = scan(f.text);
        if (!sc.error.empty() && p.error.empty()) p.error = "scripts\\" + f.name + ":" + sc.error;
        for (const std::string& g : sc.top)
            if (std::find(p.globals.begin(), p.globals.end(), g) == p.globals.end()) p.globals.push_back(g);
        p.map_init = p.map_init || sc.map_init;
        p.map_loop = p.map_loop || sc.map_loop;
        for (const auto& [name, line] : sc.events)
            p.notes.push_back("scripts\\" + f.name + ":" + std::to_string(line) + ": " + name +
                              "() is named like an engine event - in a mod's script it is an ordinary function, which the engine never calls");
    }
    return p;
}

// Step 2: the names renamed. `deps`: the mods it may name with <id>:: (its depends and its optional mods that are in
// use), already prepared (their globals known); `types` its own object types' names.
inline void rename_mod(Prepared& p, const std::vector<const Prepared*>& deps, const std::vector<std::string>& depends_ids,
                       const std::vector<std::string>& types) {
    if (!p.error.empty() || p.files.empty()) return;
    std::set<std::string> declared;
    for (const File& f : p.files)
        for (const std::string& d : scan(f.text).declared) declared.insert(d);
    for (const std::string& d : declared)
        if (d.compare(0, 4, "mod_") == 0 || d.compare(0, 4, "MOD_") == 0) {
            p.error = "it declares " + d + " - names beginning with mod_ or MOD_ are OpenLocoland's, for the mods' scripts";
            return;
        }
    for (File& f : p.files) {
        const std::vector<Token> toks = lex(f.text);
        std::string out;
        size_t done = 0;
        const auto put = [&](size_t from, size_t to, const std::string& with) {   // the text [from, to) replaced
            out += f.text.substr(done, from - done) + with;
            done = to;
        };
        const auto where = [&](const Token& t) { return "scripts\\" + f.name + ":" + std::to_string(t.line) + ": "; };
        const auto next_sig = [&](size_t i) {
            for (++i; i < toks.size(); ++i)
                if (toks[i].kind != Token::Space && toks[i].kind != Token::Comment) return i;
            return toks.size();
        };
        const auto text_of = [&](size_t i) { return i < toks.size() ? f.text.substr(toks[i].at, toks[i].size) : std::string(); };
        for (size_t i = 0; i < toks.size() && p.error.empty(); ++i) {
            const Token& t = toks[i];
            const std::string s = f.text.substr(t.at, t.size);
            if (t.kind == Token::Punct && s == "#" && text_of(i + 1) == "include") {   // joined by us: kept as a comment
                const size_t name = next_sig(i + 1);
                const size_t end = name < toks.size() ? name + 1 : i + 2;
                const std::string inc = f.text.substr(t.at, toks[end - 1].at + toks[end - 1].size - t.at);
                put(t.at, toks[end - 1].at + toks[end - 1].size, "/*" + inc + "*/");
                i = end - 1;
                continue;
            }
            if (t.kind == Token::Word && s == "GetModVid") {   // GetModVid("name") of its own type: "<id>:name"
                const size_t open = next_sig(i), arg = next_sig(open);
                if (text_of(open) == "(" && arg < toks.size() && toks[arg].kind == Token::String) {
                    const std::string a = text_of(arg), inner = a.substr(1, a.size() >= 2 ? a.size() - 2 : 0);
                    if (inner.find(':') == std::string::npos && std::find(types.begin(), types.end(), inner) != types.end())
                        put(toks[arg].at, toks[arg].at + toks[arg].size, "\"" + p.id + ":" + inner + "\"");
                }
                continue;
            }
            if (t.kind != Token::Word) continue;
            const size_t colons = next_sig(i);
            if (text_of(colons) == "::") {   // <id>::<name>
                const size_t name = next_sig(colons);
                if (name >= toks.size() || toks[name].kind != Token::Word) {
                    p.error = where(t) + s + ":: - a name is expected after it (" + s + "::Name)";
                    break;
                }
                const std::string n = text_of(name);
                const Prepared* dep = nullptr;
                bool listed_dep = false;
                for (const std::string& d : depends_ids) listed_dep = listed_dep || lower(script_id(d)) == lower(s);
                for (const Prepared* d : deps)
                    if (lower(script_id(d->id)) == lower(s)) dep = d;
                if (lower(s) == lower(script_id(p.id))) {   // its own name written in full
                    if (!declared.count(n)) {
                        p.error = where(t) + s + "::" + n + " - " + p.id + "'s scripts declare no " + n;
                        break;
                    }
                    put(t.at, toks[name].at + toks[name].size, p.prefix + n);
                } else if (!listed_dep) {
                    p.error = where(t) + s + "::" + n + " - the mod " + s + " is not in " + p.id + "'s depends (requires=) nor in its optional mods";
                    break;
                } else if (!dep) {
                    // an optional mod that is not there: written as its name would be; inside #ifdef MOD_<id> the compiler
                    // skips it, outside it the compiler says the name is declared nowhere
                    std::string id = s;
                    for (const std::string& d : depends_ids)
                        if (lower(script_id(d)) == lower(s)) id = d;
                    put(t.at, toks[name].at + toks[name].size, prefix_of(id) + n);
                } else if (dep->files.empty()) {
                    p.error = where(t) + s + "::" + n + " - the mod " + s + " has no script in use for " + p.id + " to build on";
                    break;
                } else if (!dep->ok) {
                    p.error = where(t) + s + "::" + n + " - the script of " + dep->id + " is left out, so " + p.id + " cannot build on it";
                    break;
                } else if (std::find(dep->globals.begin(), dep->globals.end(), n) == dep->globals.end()) {
                    p.error = where(t) + s + "::" + n + " - the scripts of " + dep->id + " declare no " + n + " at the top level";
                    break;
                } else {
                    put(t.at, toks[name].at + toks[name].size, dep->prefix + n);
                    if (std::find(p.needs.begin(), p.needs.end(), dep->id) == p.needs.end()) p.needs.push_back(dep->id);
                }
                i = name;
                continue;
            }
            if (declared.count(s)) {
                put(t.at, t.at + t.size, p.prefix + s);
            } else if (s.compare(0, 4, "mod_") == 0) {
                p.error = where(t) + s + " - another mod's names are written <id>::<name>, for a mod in its depends";
            } else if (listed(REFUSED, sizeof REFUSED / sizeof *REFUSED, s)) {
                p.error = where(t) + s + " - a mod's script may not use what differs from one player's computer to another's "
                                         "(keys, mouse, screen, files, registry, language, music, real time, the mods list)";
            }
        }
        out += f.text.substr(done);
        f.text = out;
    }
    p.ok = p.error.empty();
}

// A mod applied, as prepare_all takes it.
struct ModIn {
    std::string id, folder;
    std::vector<std::string> depends;     // requires= / "depends"
    std::vector<std::string> optional;    // optional= / "optional": mods it can work with
    std::vector<std::string> types;       // its own object types' names
    std::vector<std::string> scripts;     // mod.json's "scripts", when has_list
    bool has_list = false;
    bool every_map = false;               // mod.json's "everyMap": its script joins every level, not only maps using it
};

// A mod applied, its manifest read: depends, optional, the scripts list.
inline ModIn mod_in(const std::string& id, const std::string& folder, const std::vector<std::string>& types) {
    ModIn m;
    m.id = id;
    m.folder = folder;
    m.types = types;
    std::string ignored;
    const mods_merge::Manifest manifest = mods_merge::read_manifest(folder, ignored);
    const auto requires = manifest.keys.find("requires");
    if (requires != manifest.keys.end()) m.depends = mods_merge::split_list(requires->second);
    const auto optional = manifest.keys.find("optional");
    if (optional != manifest.keys.end()) m.optional = mods_merge::split_list(optional->second);
    m.scripts = manifest.scripts;
    m.has_list = manifest.has_scripts;
    const auto every = manifest.keys.find("everymap");
    m.every_map = every != manifest.keys.end() && every->second == "1";
    return m;
}

// Every mod's scripts read and renamed, in the order the mods were applied (a mod after those it depends on, so their
// names are known when it is renamed). Two mods whose ids differ only by '-' and '_' (or the letters' case) would get
// one prefix: the later one's script is left out.
inline std::vector<Prepared> prepare_all(const std::vector<ModIn>& mods) {
    std::vector<Prepared> out;
    out.reserve(mods.size());
    for (const ModIn& m : mods) {
        Prepared p = read_mod(m.id, m.folder, m.scripts, m.has_list);
        if (p.files.empty() && p.error.empty()) {
            out.push_back(p);
            continue;
        }
        for (const Prepared& q : out)
            if (p.error.empty() && !q.files.empty() && lower(q.prefix) == lower(p.prefix))
                p.error = "its names would be written " + p.prefix + "<name>, as those of " + q.id +
                          " are - the two mods' ids differ only by - and _ (or capitals): one of the folders must be renamed";
        std::vector<const Prepared*> deps;
        std::vector<std::string> ids = m.depends;
        ids.insert(ids.end(), m.optional.begin(), m.optional.end());
        for (const Prepared& q : out)
            for (const std::string& d : ids)
                if (lower(d) == lower(q.id) && std::find(deps.begin(), deps.end(), &q) == deps.end()) deps.push_back(&q);
        rename_mod(p, deps, ids, m.types);
        out.push_back(p);
    }
    return out;
}

// The mods a level joins, for a map that uses the mods `used` (map_mods' ids, any case): those of them in use, and the
// mods those depend on, may work with (optional) or build on, closed over - a library with scripts and no objects comes
// with the mod that needs it. `in` and `prepared` in the mods' order; `in_use` gets the ids of the level's mods in use
// (MOD_<id>), and the result is the indices of those whose script is ready, in the same order. `play`: a level of play
// (not the intro or the main menu) - the mods with "everyMap" join it as if the map used them.
inline std::vector<int> level_mods(const std::vector<ModIn>& in, const std::vector<Prepared>& prepared,
                                   const std::vector<std::string>& used, std::vector<std::string>& in_use, bool play = false) {
    const auto index = [&](const std::string& id) {
        for (size_t i = 0; i < prepared.size(); ++i)
            if (lower(prepared[i].id) == lower(id)) return static_cast<int>(i);
        return -1;
    };
    std::vector<bool> take(prepared.size(), false);
    for (const std::string& u : used)
        if (index(u) >= 0) take[index(u)] = true;
    if (play)
        for (size_t k = 0; k < prepared.size() && k < in.size(); ++k)
            if (in[k].every_map) take[k] = true;
    for (bool more = true; more;) {
        more = false;
        for (size_t k = 0; k < prepared.size(); ++k) {
            if (!take[k]) continue;
            std::vector<std::string> ids = in[k].depends;
            ids.insert(ids.end(), in[k].optional.begin(), in[k].optional.end());
            ids.insert(ids.end(), prepared[k].needs.begin(), prepared[k].needs.end());
            for (const std::string& id : ids) {
                const int d = index(id);
                if (d >= 0 && !take[d]) take[d] = more = true;
            }
        }
    }
    std::vector<int> joined;
    in_use.clear();
    for (size_t k = 0; k < prepared.size(); ++k) {
        if (!take[k]) continue;
        in_use.push_back(prepared[k].id);
        if (prepared[k].ok && !prepared[k].files.empty()) joined.push_back(static_cast<int>(k));
    }
    return joined;
}

// The file a level's compile opens in place of maps\script\mods.lgc: the mods' renamed files, each by its own include
// (its path in mods\.merged\scripts\<id>\, so the compiler's errors name it), and ModsTact(), which GameTact() calls
// every step of play: the mods' MapInit() once, at the first, then their MapLoop(), in the mods' order. `in_use`: the
// mods of the level for MOD_<id> (#ifdef MOD_glow_lib), `with`: those whose scripts are joined, in order.
inline std::string level_text(const std::string& map, const std::vector<std::string>& in_use, const std::vector<const Prepared*>& with,
                              int started_extern) {
    std::string t = "// The mods' scripts of " + map + " (written by OpenLocoland; docs/dev/mods.md \"A mod's script\")\r\n";
    t += "#define MODS_TACT 1\r\n";
    for (const std::string& id : in_use) t += "#define MOD_" + script_id(id) + " 1\r\n";
    for (const Prepared* p : with)
        for (const File& f : p->files) t += "#include \"mods\\.merged\\scripts\\" + p->id + "\\" + f.name + "\"\r\n";
    t += "extern ModScriptsStarted() " + std::to_string(started_extern) + ";\r\n";
    t += "ModsTact()\r\n{\r\n";   // each MapInit a statement of its own: one stopped (mods_scripts.cpp) leaves the next its turn
    for (const Prepared* p : with)
        if (p->map_init) t += "  iff(1) " + p->prefix + "MapInit();\r\n";
    t += "  iff(1) ModScriptsStarted();\r\n";
    for (const Prepared* p : with)
        if (p->map_loop) t += "  " + p->prefix + "MapLoop();\r\n";
    t += "}\r\n";
    return t;
}

}  // namespace mod_scripts
