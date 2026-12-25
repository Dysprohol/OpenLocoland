// The rules of what a map's script may name (script_safety.cpp, docs/dev/engine.md "What a map's script may do"): a
// file to read or to write, a registry value, a web link. Pure functions of the text - no file is looked at here
// (script_safety.cpp adds the disk's own answer: the final path, links, junctions) - so tools/test_script_safety.cpp
// tests them on the host and in CI.
//
// Writing is allowed, not refused: only where the game's own scripts and the editor's maps write, only data files.
// Looked for on 2026-12-17 in the game's scripts of every edition at hand, LocoFix's script patches, the example mods,
// the players' maps in notes\ and in a player's copy: the one file a script writes is the high scores (FCreate of
// "maps\\hiscores", "maps\\lNN\\hiscores", "maps\\lNN\\hiscores.txt", an editor map's HISCORES_FILE
// "maps\\<map>\\hiscores" and HISCORES_FILE".txt"); FOpen ("r+t") is used only to read (the mission texts, the
// lists of the menus); Save and SaveDemo are called by no script; SetReg and DelReg write only the key
// SOFTWARE\Gromada\steam\Players (player_registry.cpp moves it to HKEY_CURRENT_USER) and the values below.
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace script_paths {

inline std::string lower(std::string s) {
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    return s;
}

inline bool slash(char c) { return c == '\\' || c == '/'; }

// A path that may reach another computer or a device: any slash at the start (\\server\share, \\?\UNC\..., \??\...,
// \\.\pipe, //server, a path from the drive's root - none of which a script or a map of the game names), or an
// address with a scheme (http:, mms:, file:, ... - two or more letters and a colon at the start, or "://" anywhere).
// A drive letter (C:\...) or a relative path is local.
inline bool network(const std::string& p) {
    size_t i = 0;
    while (i < p.size() && p[i] == ' ') ++i;
    if (i < p.size() && slash(p[i])) return true;
    if (p.find("://") != std::string::npos) return true;
    size_t letters = 0;
    while (i + letters < p.size() && ((p[i + letters] >= 'a' && p[i + letters] <= 'z') || (p[i + letters] >= 'A' && p[i + letters] <= 'Z') ||
                                      (letters > 0 && (p[i + letters] == '+' || p[i + letters] == '-' || p[i + letters] == '.'))))
        ++letters;
    return letters >= 2 && i + letters < p.size() && p[i + letters] == ':';
}

// A path inside the game's folder as the engine takes it: relative, no colon (no drive, no stream, no scheme), no
// leading slash, no ".." part, no control character. What a script may read with FOpen, and the start of every write.
inline bool inside(const std::string& path) {
    if (path.empty() || slash(path[0]) || path.find(':') != std::string::npos) return false;
    for (unsigned char c : path)
        if (c < 0x20) return false;
    size_t start = 0;
    while (start <= path.size()) {
        size_t end = start;
        while (end < path.size() && !slash(path[end])) ++end;
        if (path.compare(start, end - start, "..") == 0 && end - start == 2) return false;
        if (end >= path.size()) break;
        start = end + 1;
    }
    return true;
}

// A name Windows takes for a device whatever its extension or folder: CON, PRN, AUX, NUL, COM0-9, LPT0-9 (also with
// the superscript digits of code page 1252), CONIN$, CONOUT$, CLOCK$.
inline bool device_name(const std::string& part) {
    std::string base = lower(part.substr(0, part.find('.')));
    while (!base.empty() && base.back() == ' ') base.pop_back();
    if (base == "con" || base == "prn" || base == "aux" || base == "nul" || base == "conin$" || base == "conout$" || base == "clock$") return true;
    if (base.size() == 4 && (base.compare(0, 3, "com") == 0 || base.compare(0, 3, "lpt") == 0)) {
        const unsigned char d = static_cast<unsigned char>(base[3]);
        return (d >= '0' && d <= '9') || d == 0xB9 || d == 0xB2 || d == 0xB3;
    }
    return false;
}

// The extensions of a file a script may write: none, or one of data that neither Windows nor the game runs or
// loads as code or settings (.exe, .dll, .bat, .lnk, .lgc, .res, .ini, .map ... are none of them).
inline bool data_extension(const std::string& ext) {
    static const char* const DATA[] = {"", ".txt", ".dat", ".csv", ".log"};
    for (const char* d : DATA)
        if (ext == d) return true;
    return false;
}

struct Write {
    bool ok = false;
    std::string normal;   // the path as it is checked: lower case, '\' between its parts
    std::string given;    // the same with the script's own letters (the name a file is made with)
    std::string parent;   // its folder, the same way ("" none)
    std::string name;     // its file name, lower case
    std::string why;      // why not, in a few words ("" when ok)
};

// The parts of a relative path; false when one is empty, ".", "..", ends with a dot or a space (Windows drops them,
// so "x.exe." is "x.exe"), holds '~' and a digit after it (a short 8.3 name - LOCOLA~1.EXE - stands for another one; a
// '~' alone, as the editor allows in a map's name, is no short name), or is a device's name.
inline bool parts_of(const std::string& path, std::vector<std::string>& parts, std::string& why) {
    parts.clear();
    size_t start = 0;
    while (true) {
        size_t end = start;
        while (end < path.size() && !slash(path[end])) ++end;
        const std::string part = path.substr(start, end - start);
        if (part.empty() || part == "." || part == "..") {
            why = "an empty, \".\" or \"..\" part";
            return false;
        }
        if (part.back() == '.' || part.back() == ' ') {
            why = "a part ending with a dot or a space";
            return false;
        }
        for (size_t t = part.find('~'); t != std::string::npos; t = part.find('~', t + 1))
            if (t + 1 < part.size() && part[t + 1] >= '0' && part[t + 1] <= '9') {
                why = "a '~' and a digit (a short name)";
                return false;
            }
        if (device_name(part)) {
            why = "a device's name (" + part + ")";
            return false;
        }
        parts.push_back(lower(part));
        if (end >= path.size()) return true;
        start = end + 1;
    }
}

// Whether a script may write `path` (FCreate, or FOpen with its write access), the running map's own folder being
// `own` (relative to the game's folder, as its level file names it; "" when none): a data file in that folder or
// below it when the folder is one of maps\ (maps\<map>, maps\custom_story\<c>\<map>, the editor's maps\_run), or the
// high scores - "hiscores" or "hiscores.txt" - anywhere in maps\ (the campaign's maps\hiscores, maps\lNN\, an
// editor map's HISCORES_FILE, which names the folder the map was made in: a copy run by the quick test, a map renamed
// or imported writes its high scores there as before).
inline Write write_rule(const std::string& path, const std::string& own) {
    Write w;
    if (path.empty() || path.size() > 200) {
        w.why = path.empty() ? "an empty name" : "a name over 200 characters";
        return w;
    }
    for (unsigned char c : path)
        if (c < 0x20 || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') {
            w.why = c == ':' ? "a colon (a drive, a stream or an address)" : "a character a file name cannot hold";
            return w;
        }
    if (slash(path[0])) {
        w.why = "not a path inside the game's folder";
        return w;
    }
    std::vector<std::string> parts;
    if (!parts_of(path, parts, w.why)) return w;
    w.name = parts.back();
    w.given = path;
    for (char& c : w.given)
        if (c == '/') c = '\\';
    for (size_t i = 0; i < parts.size(); ++i) {
        w.normal += (i ? "\\" : "") + parts[i];
        if (i + 1 < parts.size()) w.parent += (i ? "\\" : "") + parts[i];
    }
    const size_t dot = w.name.find_last_of('.');
    const std::string ext = dot == std::string::npos ? std::string() : w.name.substr(dot);
    if (!data_extension(ext)) {
        w.why = "not a data file (" + ext + ")";
        return w;
    }
    // the running map's own folder: one of maps\, two parts or more
    std::vector<std::string> own_parts;
    std::string ignored;
    std::string own_normal;
    if (!own.empty() && !slash(own[0]) && own.find(':') == std::string::npos && parts_of(own, own_parts, ignored) &&
        own_parts.size() >= 2 && own_parts[0] == "maps") {
        for (size_t i = 0; i < own_parts.size(); ++i) own_normal += (i ? "\\" : "") + own_parts[i];
    }
    if (!own_normal.empty() && w.normal.size() > own_normal.size() + 1 && w.normal.compare(0, own_normal.size(), own_normal) == 0 &&
        w.normal[own_normal.size()] == '\\') {
        w.ok = true;
        return w;
    }
    if ((w.name == "hiscores" || w.name == "hiscores.txt") && parts.size() >= 2 && parts[0] == "maps") {
        w.ok = true;
        return w;
    }
    w.why = "not in the running map's own folder" + std::string(own_normal.empty() ? "" : " (" + own_normal + ")") +
            " nor the high scores of a map";
    return w;
}

// The running map's own folder for write_rule, from the level's file as the World names it ("maps\x\x.map", or a full
// path inside `game` - the game's folder with its '\' at the end): relative, "" when it is outside the game's folder.
inline std::string own_folder(const std::string& level, const std::string& game) {
    std::string l = level;
    for (char& c : l)
        if (c == '/') c = '\\';
    if (l.size() > 1 && (l[1] == ':' || (l[0] == '\\' && l[1] == '\\'))) {
        if (game.empty() || lower(l).compare(0, game.size(), lower(game)) != 0) return "";
        l = l.substr(game.size());
    }
    while (l.compare(0, 2, ".\\") == 0) l.erase(0, 2);
    const size_t s = l.find_last_of('\\');
    return s == std::string::npos ? std::string() : l.substr(0, s);
}

// The registry key a script may write: the game's Players key, exactly (no other key of SOFTWARE\Gromada - those go
// to HKEY_LOCAL_MACHINE, which a game run as administrator could change -, no key under it, no hive).
inline bool reg_key(const std::string& key) { return lower(key) == "software\\gromada\\steam\\players"; }

namespace detail {
inline bool digits(const std::string& s, size_t from, size_t to) {
    if (from >= to || to - from > 4) return false;
    for (size_t i = from; i < to; ++i)
        if (s[i] < '0' || s[i] > '9') return false;
    return true;
}
}  // namespace detail

// The values of the Players key a script may set or delete: those the game's scripts use - a player's name, rank,
// difficulty, progress and scores (p<n>, r<n>, d<n>, l<n>, s<n>l<level>, c<n>_<campaign>, pstatebar<n>, pd), the
// menus' return flag and the campaign being played, the sound settings, LocoFix's own settings of the settings page and
// the MULTIPLAYER page's fields it remembers (multi_..., never the password: menu.lgc.patch MultiRemember).
inline bool reg_value(const std::string& name) {
    const std::string n = lower(name);
    static const char* const NAMES[] = {"pd", "return", "campaign", "campaign_place", "sound", "music", "mouse_swap", "minimapsize",
                                        "interfacescale", "editorinterfacescale", "mergedshadows", "cores", "flashes", "multi_net",
                                        "multi_join", "multi_server", "multi_map", "multi_speed", "multi_money"};
    for (const char* x : NAMES)
        if (n == x) return true;
    if (n.size() >= 2 && (n[0] == 'p' || n[0] == 'r' || n[0] == 'd' || n[0] == 'l') && detail::digits(n, 1, n.size())) return true;
    if (n.compare(0, 9, "pstatebar") == 0 && detail::digits(n, 9, n.size())) return true;
    if (n[0] == 's') {
        const size_t l = n.find('l', 1);
        if (l != std::string::npos && detail::digits(n, 1, l) && detail::digits(n, l + 1, n.size())) return true;
    }
    if (n[0] == 'c') {
        const size_t u = n.find('_', 1);
        if (u != std::string::npos && detail::digits(n, 1, u) && n.size() > u + 1 && n.size() <= 120) {
            for (size_t i = u + 1; i < n.size(); ++i)
                if (static_cast<unsigned char>(n[i]) < 0x20) return false;
            return true;
        }
    }
    return false;
}

// A value's text a script may write there: at most 256 characters, no control character.
inline bool reg_data(const std::string& value) {
    if (value.size() > 256) return false;
    for (unsigned char c : value)
        if (c < 0x20) return false;
    return true;
}

// An http:// or https:// address with a host and nothing else: no spaces, quotes, control characters, backslashes or
// the characters a shell or a command line would read (^ | ` { } < >), at most 1000 long. What Exec may offer.
inline bool web_link(const std::string& text) {
    if (text.size() > 1000) return false;
    const std::string l = lower(text);
    size_t after = 0;
    if (l.compare(0, 7, "http://") == 0) after = 7;
    else if (l.compare(0, 8, "https://") == 0) after = 8;
    else return false;
    if (after >= text.size() || text[after] == '/') return false;   // a host first
    for (unsigned char c : text)
        if (c <= ' ' || c == '"' || c == '\'' || c == '<' || c == '>' || c == '`' || c == '\\' || c == '^' || c == '|' || c == '{' ||
            c == '}' || c == 127)
            return false;
    return true;
}

// ---- an object's acts (Action 79, AddCommand 82, MenuAction 106, SetCommands 97) ----
//
// The engine's act handlers (re\c *_Action) take the act as `act & 0xff` (Object_Action, Engine_Action; the others
// pass what they do not know on to them), so a script's act is first held to 0..255 (no script at hand gives another;
// 2026-12-17), and every rule below is of its low byte. A SetCommands text's act is its character less 0x3c
// (read_commands): GetCommands writes act + 0x3c as one character, so every act's low byte comes back as it was -
// ACT_NONE 255 too, whose character is ';' (the engine's own reading took that ';' for the command's end, 2026-12-18).
//
// The acts that take a pointer of the engine in var1 (ACT_SAVE / ACT_RESTORE 80 / 81 call through a stream object,
// ACT_SET_TEXT / ACT_SET_TEXT_COUNT / ACT_SET_FILE 120 / 122 / 123 read a text, act 200 restores a record) - a script
// can only give them a number, so a script's call with one of them is refused. No script of the game or of a map at
// hand names them.
inline bool pointer_act(long long act) { return act == 80 || act == 81 || act == 120 || act == 122 || act == 123 || act == 200; }

// Of those, the two the game's own scripts use: CreateText and CreateTextFromFile (export.lgc) give ACT_SET_TEXT /
// ACT_SET_FILE the address of a text variable (`&text`: the interpreter's opcode 0x25 pushes &stack[slot].text as a
// number). In Action and MenuAction, which act at once, they are let through when var1 is just that - a text value of the
// script's own (script_safety.cpp text_address); anywhere else, and with any other number, refused.
inline bool text_act(long long act) { return act == 120 || act == 123; }

// Whether `address` is &values[k].text of a script's values (`values` their start, `capacity` their count, each of
// 12 bytes, the text at +8): the slot k, or -1.
inline long long text_slot(unsigned long long address, unsigned long long values, long long capacity) {
    if (address < values + 8) return -1;
    const unsigned long long off = address - values - 8;
    if (off % 12 != 0 || off / 12 >= static_cast<unsigned long long>(capacity)) return -1;
    return static_cast<long long>(off / 12);
}

// The acts whose argument the engine takes as an object of the world (read through, called through): var1 of
// ACT_ATTACK 32, ACT_MOVE_TO 34, 74 (an order with its goal), ACT_LINK_ENGINE 150, ACT_CLASH_ENGINE 151,
// ACT_FORCELINK_ENGINE 152, ACT_IN_TRAIN 158; var2 of ACT_DAMAGE 85 (the unit that did it). 1 or 2, 0 none. Read in
// every act handler of the exe (Object, Unit, Building, Cannon, Creature, Depo, Engine, Frame, Text, Class7, Cursor,
// Avia, Rail, Region, CivRobot, Terrain _Action; 2026-12-17).
inline int object_arg(int act) {
    switch (act) {
    case 32: case 34: case 74: case 150: case 151: case 152: case 158: return 1;
    case 85: return 2;
    default: return 0;
    }
}

// The index of a slot of Class7's ammo[10]: var1 of ACT_GET_AMMO 92, var2 of ACT_ADD_AMMO 93 (the engine checks only
// "<= 9" for 93, nothing for 92). 1 or 2, 0 none.
inline int ammo_slot_arg(int act) { return act == 92 ? 1 : act == 93 ? 2 : 0; }

constexpr int ACT_CYCLE_STACK = 71;   // count = var1 + 1: the commands below var1 run again (or, past them, memory)

// One act a script gives: through which door, its numbers, and what the caller knows of them.
struct ActCall {
    enum Door { now, queued, text } door = now;   // Action / MenuAction; AddCommand; a command of a SetCommands text
    long long act = 0;
    long long var[3] = {0, 0, 0};
    bool object_ok[3] = {true, true, true};   // the var is 0 or a live object of the world (script_safety.cpp)
    bool text_ok = false;                     // var1 is the address of a script's own text (text_act)
    long long commands = -1;                  // now / queued: the object's commands; text: the text's; -1 unknown
    bool rail_ok[2] = {true, true};           // act 74 to an engine: var2, var3 0 or a point of the rail map (script_orders.cpp)
    bool vid_kind_ok = true;                  // act 62: var1 a VID of the object's own kind (spriteClass), or none at all
    bool rail_free_ok = true;                 // act 60 to a rail: none of its points goes from under a car (engine_acts.cpp)
};

constexpr int ACT_PAUSE = 40, ACT_CHANGE_DIRECTION = 60, ACT_CHANGE_VID = 62, ACT_UNDO_REMOVE = 132, ACT_UNDO_INSERT = 133;

// "" when the engine may take it, else why not.
inline std::string act_problem(const ActCall& c) {
    if (c.door != ActCall::text && (c.act < 0 || c.act > 255)) return "an act outside 0-255";
    const int a = static_cast<int>(c.act & 0xff);
    if (pointer_act(a) && !(text_act(a) && c.text_ok && c.door == ActCall::now)) return "an act of the engine's own pointers";
    if (const int o = object_arg(a))
        if (!c.object_ok[o - 1]) return "var" + std::to_string(o) + " is no live object of the world";
    if (a == 74 && (!c.rail_ok[0] || !c.rail_ok[1]))
        return std::string(!c.rail_ok[0] ? "var2" : "var3") + " is no point of the rail map (an engine's goal and patrol points)";
    if (const int s = ammo_slot_arg(a))
        if (c.var[s - 1] < 0 || c.var[s - 1] > 9) return "var" + std::to_string(s) + " is no weapon slot (0-9)";
    // the map editor's undo: the object out of the world's lists (132) and into them (133) - twice in a row, twice
    if (a == ACT_UNDO_REMOVE || a == ACT_UNDO_INSERT) return "an act of the map editor's undo (the world's lists)";
    // ACT_PAUSE: timer = rand() % (var2 + 1) + var1 - var2 -1 divides by zero
    if (a == ACT_PAUSE && static_cast<int32_t>(c.var[1]) == -1) return "var2 -1 (the pause's random part divides by var2 + 1)";
    if (a == ACT_CHANGE_VID && !c.vid_kind_ok) return "var1 is a VID of another kind than the object's (it would be read as that kind)";
    if (a == ACT_CHANGE_DIRECTION && !c.rail_free_ok) return "a rail with a car on its point (the point would go from under it)";
    if (a == ACT_CYCLE_STACK) {
        // the commands that are there: AddCommand's own comes in under them, so it may name all of them
        const long long last = c.door == ActCall::queued ? c.commands : c.commands - 1;
        if (c.var[0] < 0 || c.var[0] > last) return "var1 outside the object's commands";
    }
    return "";
}

// A SetCommands text: after the first "\x02" (the unit's items before it, Unit_SetItemsFromString's) the commands as
// GetCommands (Object_GetCommandsString 0x44ac70) writes each: "%c%i,%i,%i;" - the act + 0x3c as one character, var1,
// var2, var3 in decimal, ';'. Read by place: the act's character is the command's first, whatever it is (';' is ACT_NONE
// 255: the engine's own reading, Object_SetCommandsFromString 0x44ada0, looked for the next ';' from it and so read
// ACT_NONE as -1 and its numbers as a second command; LocoFix reads the text in its place - script_orders.cpp), the act
// that character less 0x3c (-60 .. 195, as the engine had it: its low byte is the act GetCommands wrote, ACT_NONE -1),
// after the numbers anything up to the next ';' passed over, as the engine did. `mark` false: the text is already past
// it. "" and `out` the commands, else why not (the commands before the fault in `out`).
struct TextCommand {
    int act;
    int32_t var[3];
};
inline std::string read_commands(const std::string& com, std::vector<TextCommand>& out, bool mark = true) {
    out.clear();
    size_t at = 0;
    if (mark) {
        const size_t m = com.find('\x02');
        if (m != std::string::npos) at = m + 1;
    }
    while (at < com.size()) {
        TextCommand c{static_cast<int>(static_cast<unsigned char>(com[at])) - 0x3c, {0, 0, 0}};
        ++at;
        for (int k = 0; k < 3; ++k) {
            if (k > 0) {
                if (at >= com.size() || com[at] != ',') return "a command without its three numbers";
                ++at;
            }
            while (at < com.size() && (com[at] == ' ' || com[at] == '\t')) ++at;
            const size_t start = at;
            if (at < com.size() && com[at] == '-') ++at;
            const size_t digits = at;
            while (at < com.size() && com[at] >= '0' && com[at] <= '9' && at - digits < 11) ++at;
            // decimal only, as GetCommands writes them: %i would read 0x.. as hex and a leading 0 as octal
            if (at == digits || at - digits > 10 || (at - digits > 1 && com[digits] == '0') ||
                (at < com.size() && (com[at] == 'x' || com[at] == 'X')))
                return "a command without its three numbers";
            const long long v = std::stoll(com.substr(start, at - start));
            if (v < -2147483648LL || v > 2147483647LL) return "a command's number out of range";
            c.var[k] = static_cast<int32_t>(v);
        }
        const size_t semi = com.find(';', at);
        at = semi == std::string::npos ? com.size() : semi + 1;
        out.push_back(c);
    }
    return "";
}

// `live(v)` tells whether v is 0 or a live object of the world, `kind_ok(act, var1)` whether act 62's VID is of the
// object's kind (and act 60 leaves no car without its point). "" when every command may be taken, else why not.
template <typename Live, typename Kind> std::string commands_problem(const std::string& com, Live live, Kind kind_ok) {
    std::vector<TextCommand> cmds;
    const std::string bad = read_commands(com, cmds);
    if (!bad.empty()) return bad;
    for (const TextCommand& c : cmds) {
        ActCall call;
        call.door = ActCall::text;
        call.act = c.act;
        for (int k = 0; k < 3; ++k) {
            call.var[k] = c.var[k];
            call.object_ok[k] = c.var[k] == 0 || live(c.var[k]);
        }
        call.commands = static_cast<long long>(cmds.size());
        if (c.act == ACT_CHANGE_VID) call.vid_kind_ok = kind_ok(c.act, c.var[0]);
        if (c.act == ACT_CHANGE_DIRECTION) call.rail_free_ok = kind_ok(c.act, c.var[0]);
        const std::string why = act_problem(call);
        if (!why.empty()) return "act " + std::to_string(c.act) + ": " + why;
    }
    return "";
}
template <typename Live> std::string commands_problem(const std::string& com, Live live) {
    return commands_problem(com, live, [](int, long long) { return true; });
}

// The compiled code read through once: "" when every instruction is whole, every jump's and call's target an
// instruction's start (or the code's end), every variable one of the script's `vars` slots; else what is not.
inline std::string code_problem(const uint8_t* code, int size, int vars) {
    if (!code || size <= 0) return "";
    std::vector<uint8_t> start(static_cast<size_t>(size) + 1, 0);
    std::vector<std::pair<int, int>> jumps;   // (instruction, target)
    for (int pc = 0; pc < size;) {
        start[pc] = 1;
        const int op = code[pc];
        int length = 1;
        // 1 push, 0x18 jz, 0x19 a statement's end (its line), 0x1c jmp, 0x1d iff, 0x1e call, 0x20-0x26 a variable: 4 bytes
        if (op == 1 || op == 0x18 || op == 0x19 || op == 0x1c || op == 0x1d || op == 0x1e || (op >= 0x20 && op <= 0x26)) length = 5;
        else if (op == 0x27) length = 6;
        else if (op == 2) {
            const void* end = std::memchr(code + pc + 1, 0, static_cast<size_t>(size - pc - 1));
            if (!end) return "a text at " + std::to_string(pc) + " runs past the code's end";
            length = static_cast<int>(static_cast<const uint8_t*>(end) - (code + pc)) + 1;
        }
        if (pc + length > size) return "the instruction at " + std::to_string(pc) + " runs past the code's end";
        int32_t operand = 0;
        if (length >= 5 && op != 2) std::memcpy(&operand, code + pc + 1, 4);
        if (op == 0x18 || op == 0x1c || op == 0x1d) jumps.push_back({pc, pc + 1 + operand});
        else if (op == 0x1e) jumps.push_back({pc, operand});
        else if (op >= 0x20 && op <= 0x27 && (operand < 0 || operand >= vars))
            return "the instruction at " + std::to_string(pc) + " names the value " + std::to_string(operand) + ", not one of the script's " +
                   std::to_string(vars);
        pc += length;
    }
    start[size] = 1;
    for (const auto& j : jumps)
        if (j.second < 0 || j.second > size || !start[j.second])
            return "the jump at " + std::to_string(j.first) + " goes to " + std::to_string(j.second) + ", no instruction's start";
    return "";
}


// An array's size N (int a[N], string s[N]) with `count` values the script's variables have so far: 1 to ARRAY_MAX,
// and VALUES_MAX values in all (script_bounds.cpp).
constexpr long long ARRAY_MAX = 65536, VALUES_MAX = 1048576;
inline std::string array_problem(long long n, long long count) {
    if (n < 1 || n > ARRAY_MAX) return "an array of " + std::to_string(n) + " values (1 to " + std::to_string(ARRAY_MAX) + ")";
    if (count > VALUES_MAX - n) return "more than " + std::to_string(VALUES_MAX) + " values in the script's variables";
    return "";
}

// AddUnitLimit (249, "AddUnitLimit(int army, int engine_nvid, int value)"): the engine takes its LAST argument as the
// army - maxUnitArmy[it] of the VID, 255 its maxUnit - with no bound (maxUnitArmy has 4). The VID comes through
// World_PopVid, which gives the empty VID for a number not loaded.
inline bool unit_limit_slot(long long last) { return (last >= 0 && last <= 3) || last == 255; }

// Cursor_SetCursor (0x4256b0; SetCursor 113 - a negative type goes to Cursor_Hide first - and act 61 on the cursor):
// the type indexes the 36 Windows cursors of Cursor_Show's table and stays for Cursor_Show to index again. The
// engine's own types are 0-30, the scripts' CURSOR_ defines 0-15 and -1.
inline bool cursor_type(long long type) { return type >= 0 && type < 36; }

// Printf (172, "Printf(string format, int int_or_string)"): String_Format (0x426930) runs the script's text as the
// format of vsprintf into 4 KB, with the one value. Taken: one conversion of d i u x X c s that fits the value's kind
// (s a text, the others a number), flags - + space # 0, a width and a precision of at most two digits, "%%" as a
// character; nothing else (no %n, no *, no size). The text then made by LocoFix within PRINTF_MAX characters.
constexpr size_t PRINTF_MAX = 1024;
inline std::string printf_problem(const std::string& format, bool value_is_text) {
    if (format.size() > 512) return "a format of over 512 characters";
    int conversions = 0;
    for (size_t i = 0; i < format.size(); ++i) {
        if (format[i] != '%') continue;
        ++i;
        if (i < format.size() && format[i] == '%') continue;
        while (i < format.size() && (format[i] == '-' || format[i] == '+' || format[i] == ' ' || format[i] == '#' || format[i] == '0')) ++i;
        size_t n = 0;
        while (i < format.size() && format[i] >= '0' && format[i] <= '9') ++i, ++n;
        if (n > 2) return "a width of over two digits";
        if (i < format.size() && format[i] == '.') {
            ++i;
            n = 0;
            while (i < format.size() && format[i] >= '0' && format[i] <= '9') ++i, ++n;
            if (n > 2) return "a precision of over two digits";
        }
        if (i >= format.size()) return "a '%' without its conversion";
        const char c = format[i];
        if (c == 's') {
            if (!value_is_text) return "%s for a number";
        } else if (c == 'd' || c == 'i' || c == 'u' || c == 'x' || c == 'X' || c == 'c') {
            if (value_is_text) return std::string("%") + c + " for a text";
        } else {
            return std::string("the conversion %") + c;
        }
        if (++conversions > 1) return "more than one conversion";
    }
    return "";
}

// LocoFix's own functions of the main menu's pages (lan.cpp: HOST GAME / JOIN GAME - their fields, state, texts (the
// join code), maps, start, report; custom_maps.cpp's import and delete; editor.cpp's start of the editor): the game's
// maps\menu.map calls them, no other script at hand (2026-12-17). 192 is also the engine's GetNetInfo of export.lgc,
// which lan.cpp answered on any level.
inline bool menu_only(int function) {
    switch (function) {
    case 78: case 91: case 92: case 93: case 94: case 149: case 151: case 186: case 187: case 189: case 190: case 191:
    case 192: case 200: case 216: case 217: case 219: return true;
    default: return false;
    }
}

// The registry key GetReg may read: one of the game's, under SOFTWARE\Gromada\ (no hive in front).
inline bool reg_read_key(const std::string& key) {
    const std::string l = lower(key);
    return l.size() > 17 && l.compare(0, 17, "software\\gromada\\") == 0;
}

// The map StartEditorMode (200) is given, which LocoFix puts on its own command line between quotes: no quote, no
// control character, no server or address, at most 260 characters.
inline bool command_line_text(const std::string& t) {
    if (t.size() > 260 || network(t)) return false;
    for (unsigned char c : t)
        if (c < 0x20 || c == '"') return false;
    return true;
}

// A script's file the engine's compiler would take in harm: "" when it is fine, else why. Script_Load takes a file
// whose first four bytes have a zero high byte as compiled bytecode (stack, values, code - run as it stands), and a
// file shorter than four bytes leaves part of that dword unread. (An #include's name is bounded where the compiler
// copies it and judged where it opens the file: script_bounds.cpp, include_name.)
inline std::string lgc_problem(const std::string& data) {
    if (data.size() < 4) return "shorter than 4 bytes (read as compiled code)";
    if (data[3] == '\0') return "compiled code, not a script's text";
    return "";
}

// The characters Script_ReadStringLiteral (0x439970) writes for the literal at `p` (its opening '"'), the closing 0 not
// counted, read by its rules: up to the next '"' or the source's end - over line ends too -, "\n" and "\r" one character
// each, '\' and a line end (\r\n or \n) nothing (the line goes on), '\' and any other character that character. A
// string variable's initial text is read so into about 4 KB of the compiler's own stack (script_bounds.cpp).
inline size_t string_literal_size(const char* p, const char* end) {
    if (p >= end || *p != '"') return 0;
    size_t n = 0;
    for (++p; p < end && *p != '"'; ++p) {
        if (*p == '\\' && p + 1 < end) {
            if (p[1] == '\r' && p + 2 < end && p[2] == '\n') {
                p += 2;
                continue;
            }
            if (p[1] == '\n') {
                ++p;
                continue;
            }
            ++p;
        }
        ++n;
    }
    return n;
}

// A file of the game's folder a script may have read: a path inside it as the game's own scripts name theirs
// ("maps\\script\\header.lgc", "maps\\l01\\intro.txt"), no part a device's name (CON, NUL, COM1 ... - a read of the
// console waits for ever), at most 260 characters. An #include (script_bounds.cpp, where the compiler opens it), FOpen,
// a text object's file (act 123, CreateTextFromFile: its text comes back to the script).
inline bool game_file(const std::string& name) {
    if (name.size() > 260 || !inside(name)) return false;
    size_t start = 0;
    while (start < name.size()) {
        size_t end = start;
        while (end < name.size() && !slash(name[end])) ++end;
        if (device_name(name.substr(start, end - start))) return false;
        start = end + 1;
    }
    return true;
}
inline bool include_name(const std::string& name) { return game_file(name); }
// What the game may open through its own CreateFileA (script_safety.cpp's outermost hook): any local path but a device's
// name, and a
// path of another computer or a device (network) only inside the game's own folder (`game`, its '\' at the end), which
// may itself be on a share.
inline bool open_allowed(const std::string& name, const std::string& game) {
    // a device by its name in any part (maps\\x\\CON.txt, C:\\x\\nul): the game opens none
    for (size_t start = 0; start < name.size();) {
        size_t end = start;
        while (end < name.size() && !slash(name[end])) ++end;
        if (device_name(name.substr(start, end - start))) return false;
        start = end + 1;
    }
    if (!network(name)) return true;
    std::string n = name, g = game;
    for (char& c : n)
        if (c == '/') c = '\\';
    for (char& c : g)
        if (c == '/') c = '\\';
    return !g.empty() && network(g) && n.size() > g.size() && lower(n).compare(0, g.size(), lower(g)) == 0 &&
           n.find("\\..\\") == std::string::npos;
}

// A movie PlayMovie may play: a file inside the game's folder (DirectShow's RenderFile also takes addresses and
// playlists, which reach the network) of the kinds the game's movies are.
inline bool movie_file(const std::string& path) {
    if (!inside(path) || network(path)) return false;
    const std::string l = lower(path);
    const size_t dot = l.find_last_of('.');
    const std::string ext = dot == std::string::npos ? std::string() : l.substr(dot);
    return ext == ".avi" || ext == ".wmv" || ext == ".mpg" || ext == ".mpeg";
}

}  // namespace script_paths
