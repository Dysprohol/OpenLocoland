// The mods' scripts: a mod's scripts\*.lgc joined into the script of a level whose map uses the mod (docs/dev/mods.md
// "A mod's script"; the reading and the renaming are mod_scripts.h).
//
// The game's common gametact.lgc includes maps\script\mods.lgc (shipped empty: a comment) and its GameTact() calls
// ModsTact() only #ifdef MODS_TACT, so a level without mods' scripts compiles to the same bytecode as before - every
// original mission. When a level is loaded whose map uses mods with scripts (mods_merge.h map_mods: its objects, the
// mods its script names, what those depend on; here also the optional mods in use they name and the mods whose
// scripts they build on), the game's open of maps\script\mods.lgc opens mods\.merged\scripts\level.lgc instead
// (options.cpp's CreateFileA, as wholes.cpp does for its kinds): #define MODS_TACT, MOD_<id> of the mods in use there,
// an #include of each mod's renamed file (mods\.merged\scripts\<id>\<file>, the lines as in the mod's own file, so the
// compiler's errors name the mod's file and line), and ModsTact() - the mods' MapInit() once at the first step of play,
// then their MapLoop() every step, in the mods' order (a mod after those it depends on).
//
// No compile error of a mod reaches a level: each mod's script is compiled at the first level load of a run (and again at
// a level load after its files changed: read_again) with the
// map template's script (maps\template\template.lgc, a whole mission) and the scripts it builds on - check 1 -, and with
// the map's own script before every level that joins scripts - check 2 -, both with the engine's compiler on a thread of
// their own (script_check.cpp, whose hook of the compiler's exit ends only that thread). A script that fails is left
// out alone (its objects stay, as maps hold them) and said in logs\mods.txt with the compiler's line, mapped back to
// the mod's file and its own names; on a map where the joined scripts do not compile with the map's, the mods are
// tried one by one in their order and those that break it are left out for that map.
#include "patch.h"

#include "mod_scripts.h"
#include "mods.h"
#include "script_check.h"
#include "start_time.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

void mods_report_add(const std::string& line);                       // mods.cpp: a line at the end of logs\mods.txt
std::vector<std::string> mods_type_names(const std::string& id);     // mods.cpp: the object types a mod in use added
std::vector<std::string> mods_of_map_without_table(const std::string& map);   // mods.cpp
void mods_guard_level_loaded(bool on);                               // mods_scripts_guard.cpp
bool mp_on();                                                        // mp.cpp: a network match
bool editor_mode_on();                                               // editor.cpp
bool editor_level_running();                                         // editor.cpp: Run the level's run
void template_restore(const char* when);                             // template_restore.cpp: maps\template\ put back

namespace {

constexpr int EXTERN_MOD_SCRIPTS_STARTED = 229;   // ModScriptsStarted(): level.lgc's ModsTact(), after the MapInit()s
constexpr uintptr_t G_GAME_TIME = 0x4a9d64;       // the game's clock, ms
constexpr uintptr_t G_LOG = 0x4a9d5c;             // Log* g_log, the error log the scripts' Log() writes to
constexpr size_t LOG_PATH = 0x0c;                 // Log.path: char[0x400], the file of this run
constexpr char LEVEL_FILE[] = "mods\\.merged\\scripts\\level.lgc";
constexpr char CHECK_FILE[] = "mods\\.merged\\scripts\\check.lgc";
constexpr char TEMPLATE[] = "maps\\template\\template.lgc";

std::string g_folder;
bool g_prepared = false;
std::vector<mod_scripts::ModIn> g_in;           // the mods in use, in their order
std::vector<mod_scripts::Prepared> g_mods;      // their scripts, the same order
std::vector<int> g_bytes;                       // each one's code, from check 1 (-1 not known)
std::vector<std::string> g_read;                // each one's scripts as they were read (scripts_now)

std::string g_level_file;   // the joined scripts of the level being loaded (absolute), or "" (the shipped empty file)
std::string g_level_map;    // that level's map
bool g_opened = false;      // the level's compile opened maps\script\mods.lgc
bool g_started = false;     // ModScriptsStarted() came
bool g_held = false;        // the level is loaded to be held in the editor: its scripts do not run
bool g_loaded = false;      // a level went through mods_scripts_level_loaded since the last load began
std::string g_joined;       // the mods whose scripts the level joins ("a, b"), "" none
std::string g_unused;       // the mods in use with a script ready that the level does not join
std::string g_no_table;     // of those, the ones whose objects the map holds without a <map>.mods table
std::string g_before_joined;   // the level before: its joined mods, and whether they started; its unused ones
bool g_before_started = false;
std::string g_before_unused;
std::set<std::string> g_said;   // the lines of a map said already this run (each once)

void line(const std::string& text) {
    patch::log("mods: %s", text.c_str());
    mods_report_add(text);
}

void line_once(const std::string& text) {
    if (g_said.insert(text).second) line(text);
}

// The game's error log of this run, which the scripts' Log() writes to (each line flushed at once): the game renames it
// to logs\error.log only as it ends, so while it runs logs\error.log is the run before's.
std::string error_log_now() {
    const auto* log = *reinterpret_cast<const uint8_t* const*>(G_LOG);
    if (!log) return "logs\\error<date>.log";
    const char* path = reinterpret_cast<const char*>(log + LOG_PATH);
    const size_t n = strnlen(path, 0x400);
    return n && n < 0x400 ? std::string(path, n) : std::string("logs\\error<date>.log");
}

std::string lower(std::string s);

bool scene(const std::string& map) {   // the intro and the main menu (maps\logo.map, maps\menu.map): no level of play
    const std::string l = lower(map);
    const size_t slash = l.find_last_of('\\');
    const std::string name = slash == std::string::npos ? l : l.substr(slash + 1);
    return name == "menu.map" || name == "logo.map";
}

std::string lower(std::string s) {
    for (char& c : s) {
        if (c == '/') c = '\\';
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    }
    return s;
}

bool write_if_differs(const std::string& rel, const std::string& text) {
    const std::string path = g_folder + rel;
    std::string old;
    if (mods_merge::read_file(path, old) && old == text) return true;
    for (size_t slash = path.find('\\', g_folder.size()); slash != std::string::npos; slash = path.find('\\', slash + 1))
        CreateDirectoryA(path.substr(0, slash).c_str(), nullptr);
    FILE* f = std::fopen(path.c_str(), "wb");
    const bool ok = f && std::fwrite(text.data(), 1, text.size(), f) == text.size();
    if (f) std::fclose(f);
    return ok;
}

int index_of(const std::string& id) {
    for (size_t i = 0; i < g_mods.size(); ++i)
        if (lower(g_mods[i].id) == lower(id)) return static_cast<int>(i);
    return -1;
}

// The compiler's line in a mod's words: its renamed file as the mod's own (scripts\<file>), its names without the
// prefix, another mod's as <id>::<name>.
std::string in_mods_words(std::string text) {
    const std::string merged = "mods\\.merged\\scripts\\";
    for (size_t at = lower(text).find(merged); at != std::string::npos; at = lower(text).find(merged)) {
        const size_t slash = text.find('\\', at + merged.size());
        if (slash == std::string::npos) break;
        text.replace(at, slash + 1 - at, text.substr(at + merged.size(), slash - at - merged.size()) + "'s scripts\\");
    }
    for (const mod_scripts::Prepared& p : g_mods)
        for (size_t at = text.find(p.prefix); at != std::string::npos; at = text.find(p.prefix, at))
            text.replace(at, p.prefix.size(), mod_scripts::script_id(p.id) + "::");
    return text;
}

// The mods whose scripts `i` builds on (its needs), closed over, and `i` - in the mods' order.
std::vector<int> with_needs(int i) {
    std::vector<bool> take(g_mods.size(), false);
    take[i] = true;
    for (bool more = true; more;) {
        more = false;
        for (size_t k = 0; k < g_mods.size(); ++k)
            if (take[k])
                for (const std::string& n : g_mods[k].needs) {
                    const int d = index_of(n);
                    if (d >= 0 && !take[d]) take[d] = more = true;
                }
    }
    std::vector<int> out;
    for (size_t k = 0; k < g_mods.size(); ++k)
        if (take[k]) out.push_back(static_cast<int>(k));
    return out;
}

std::string level_text(const std::string& map, const std::vector<std::string>& in_use, const std::vector<int>& joined) {
    std::vector<const mod_scripts::Prepared*> with;
    for (int k : joined) with.push_back(&g_mods[k]);
    return mod_scripts::level_text(map, in_use, with, EXTERN_MOD_SCRIPTS_STARTED);
}

// One compile of `lgc` with `text` in place of maps\script\mods.lgc ("" - the shipped empty file).
ScriptCheck compile_with(const std::string& lgc, const std::string& rel, const std::string& text) {
    const std::string kept = g_level_file;
    if (text.empty()) {
        g_level_file.clear();
    } else {
        if (!write_if_differs(rel, text)) {
            ScriptCheck failed;
            failed.ok = false;
            failed.line = rel + " could not be written";
            return failed;
        }
        g_level_file = g_folder + rel;
    }
    const ScriptCheck check = script_check(lgc);
    g_level_file = kept;
    return check;
}

// A mod's scripts as they are on the disk now: the list of its manifest and every scripts\*.lgc, its name and its bytes.
// Only the files' contents count - no time, no size of the disk's - so the same files read the same on every computer.
std::string scripts_now(const mod_scripts::ModIn& m) {
    const mod_scripts::ModIn now = mod_scripts::mod_in(m.id, m.folder, m.types);
    std::string key = now.has_list ? "list" : "folder";
    for (const std::string& s : now.scripts) key += '\n' + s;
    const std::string dir = m.folder + "\\scripts";
    for (const std::string& f : mod_scripts::lgc_names(dir)) {
        std::string text;
        if (!mods_merge::read_file(dir + "\\" + f, text)) text = "(not read)";
        key += '\n' + f + '\n' + std::to_string(text.size()) + '\n' + text;
    }
    return key;
}

// At the first level load of a run: the scripts read and renamed (mod_scripts.h), written to mods\.merged\scripts\<id>\,
// and each compiled with the template's script (check 1). Again at a level load when a mod's scripts changed since
// (read_again).
void prepare() {
    if (g_prepared) return;
    g_prepared = true;
    if (g_in.empty())
        for (const ModFolder& m : mods_in_use()) g_in.push_back(mod_scripts::mod_in(m.id, g_folder + m.rel, mods_type_names(m.id)));
    g_read.clear();
    for (const mod_scripts::ModIn& m : g_in) g_read.push_back(scripts_now(m));
    g_mods = mod_scripts::prepare_all(g_in);
    g_bytes.assign(g_mods.size(), -1);
    bool any = false;
    for (mod_scripts::Prepared& p : g_mods) {
        for (const std::string& n : p.notes) line(p.id + ": " + n);
        if (p.ok)
            for (const mod_scripts::File& f : p.files)
                if (p.ok && !write_if_differs("mods\\.merged\\scripts\\" + p.id + "\\" + f.name, f.text)) {
                    p.ok = false;
                    p.error = "mods\\.merged\\scripts\\" + p.id + "\\" + f.name + " could not be written";
                }
        any = any || p.ok;
    }
    if (any) template_restore("the mods' script check");   // the engine's compiler reads it from the disk
    const bool template_there = GetFileAttributesA((g_folder + TEMPLATE).c_str()) != INVALID_FILE_ATTRIBUTES;
    int base = -1;
    if (any && template_there) {
        const ScriptCheck alone = compile_with(TEMPLATE, CHECK_FILE, "");
        base = alone.ok ? alone.code_size : -1;
    }
    for (size_t i = 0; i < g_mods.size(); ++i) {
        mod_scripts::Prepared& p = g_mods[i];
        if (!p.ok) continue;
        std::string down;
        for (const std::string& n : p.needs) {
            const int d = index_of(n);
            if (down.empty() && (d < 0 || !g_mods[d].ok)) down = n;
        }
        if (!down.empty()) {
            p.ok = false;
            p.error = "the script of " + down + " is left out, so this one, which builds on it, is left out too";
            continue;
        }
        if (!template_there || base < 0) continue;   // checked with each map only
        const std::vector<int> joined = with_needs(static_cast<int>(i));
        std::vector<std::string> ids;
        for (int k : joined) ids.push_back(g_mods[k].id);
        const ScriptCheck check = compile_with(TEMPLATE, CHECK_FILE, level_text(TEMPLATE, ids, joined));
        if (!check.ok) {
            p.ok = false;
            p.error = in_mods_words(check.line);
        } else if (check.code_size >= base) {
            int own = check.code_size - base;
            for (int k : joined)
                if (k != static_cast<int>(i) && g_bytes[k] > 0) own -= g_bytes[k];
            g_bytes[i] = own;
        }
    }
    if (any && !template_there) line(std::string(TEMPLATE) + " is not there - the mods' scripts are checked with each map only");
    for (size_t i = 0; i < g_mods.size(); ++i) {
        const mod_scripts::Prepared& p = g_mods[i];
        if (p.files.empty() && p.error.empty()) continue;
        if (!p.ok) {
            line(p.id + ": its script is left out - " + p.error + " (the rest of the mod loads)");
            continue;
        }
        std::string files, entries;
        for (const mod_scripts::File& f : p.files) files += (files.empty() ? "scripts\\" : ", scripts\\") + f.name;
        if (p.map_init) entries = "MapInit";
        if (p.map_loop) entries += entries.empty() ? "MapLoop" : ", MapLoop";
        line(p.id + ": " + files + " - " + (entries.empty() ? std::string("no MapInit or MapLoop") : entries) + "; compiles" +
             (g_bytes[i] >= 0 ? " (" + std::to_string(g_bytes[i]) + " bytes of code)" : std::string()));
    }
}

// A mod's scripts written or changed while the game runs (a modder at work: the game open, the script saved, the map
// run again) were not seen before the next start - the level ran the scripts as the run's first level load had read
// them, or none, and said nothing (Discord, 2026-12-17: "I tested script with Log and there is nothing in the output",
// then "it probably just didn't load first time"). So at each level load the mods' scripts are compared with what was
// read, and read, renamed and checked again when any differ; the next level runs them as they are on the disk. Not in
// a network match: both games run what they compared before it. The mods in use and their objects stay those of the
// start (objects.res is read once), so is each mod's requires= / optional; only its scripts and their list are new.
void read_again() {
    if (!g_prepared || mp_on()) return;
    std::string changed;
    for (size_t i = 0; i < g_in.size() && i < g_read.size(); ++i)
        if (scripts_now(g_in[i]) != g_read[i]) changed += (changed.empty() ? "" : ", ") + g_in[i].id;
    if (changed.empty()) return;
    line("the scripts of " + changed + " changed since they were read - read and checked again");
    for (mod_scripts::ModIn& m : g_in) {
        const mod_scripts::ModIn now = mod_scripts::mod_in(m.id, m.folder, m.types);
        m.scripts = now.scripts;
        m.has_list = now.has_list;
    }
    g_prepared = false;
    g_mods.clear();
    g_bytes.clear();
    prepare();
}

}  // namespace

// frame_limit.cpp's Level_Load wrapper, before the custom maps' guard compiles the map's script: which mods' scripts
// the level joins, checked with the map's script (check 2).
void mods_scripts_level_loading(const char* map) {
    if (g_loaded) {   // the level before, as it went: for the editor's line after a run, and a line when they never started
        g_loaded = false;
        g_before_joined = g_level_file.empty() ? std::string() : g_joined;
        g_before_started = g_started;
        g_before_unused = g_unused;
        if (!g_before_joined.empty() && !g_held && !g_started)
            line(g_level_map + ": the mods' scripts (" + g_joined + ") did not start - the level ended before its first step of play");
    }
    g_level_file.clear();
    g_level_map = map ? map : "";
    g_opened = g_started = false;
    g_joined.clear();
    g_unused.clear();
    g_no_table.clear();
    g_held = editor_mode_on() && !editor_level_running();   // the editor holds every level it loads but Run the level's
    if (g_folder.empty()) g_folder = patch::game_folder();
    const std::string m = map ? map : "";
    const size_t slash = m.find_last_of("\\/"), dot = m.find_last_of('.');
    if (m.empty() || slash == std::string::npos || dot == std::string::npos || dot < slash) return;
    if (!mods_in_use().empty()) {   // none in use: still a line for a mod the map uses that is not
        start_time::Scope timed(start_time::SCRIPTS);
        prepare();
        read_again();
    }
    const std::string dir = m.substr(0, slash), name = m.substr(slash + 1, dot - slash - 1);
    const bool absolute = m.size() > 1 && (m[1] == ':' || m[0] == '\\');
    std::vector<std::string> notes;
    const std::vector<mods_merge::ModSource> sources = mods_merge::mod_sources(g_folder + "mods", g_folder + "maps", notes);
    if (sources.empty()) return;
    const mods_merge::MapMods used = mods_merge::map_mods(absolute ? dir : g_folder + dir, name, sources);
    // the mods of the level: those the map uses that are in use, and what they depend on, can work with or build on
    std::vector<std::string> ids;
    for (const mods_merge::MapMod& u : used.used) {
        ids.push_back(u.id);
        if (index_of(u.id) < 0 && u.found && GetFileAttributesA((u.source.path + "\\scripts").c_str()) != INVALID_FILE_ATTRIBUTES)
            line(m + " uses " + u.id + ", which is not in use - its script does not run");
    }
    std::vector<std::string> in_use;
    // with the mods whose script runs on every map ("everyMap"), on every level of play - the game's missions too
    std::vector<int> joined = mod_scripts::level_mods(g_in, g_mods, ids, in_use, !scene(m));
    // A mod in use whose script is ready and that this map does not use: its script is rightly left out, and was in
    // silence - a modder testing a script on a map without the mod's objects, or with them placed and not saved, saw
    // nothing at all. Said once a run for each map (not for the intro and the main menu).
    std::vector<std::string> unused;
    for (const mod_scripts::Prepared& p : g_mods) {
        if (!p.ok || p.files.empty()) continue;
        bool in = false;
        for (const std::string& id : in_use) in = in || lower(id) == lower(p.id);
        if (!in) unused.push_back(p.id);
    }
    if (!unused.empty() && !scene(m)) {
        const std::vector<std::string> held = mods_of_map_without_table(m);   // its objects' numbers: only for the words
        for (const std::string& id : unused) {
            bool without = false;
            for (const std::string& h : held) without = without || lower(h) == lower(id);
            std::string& list = without ? g_no_table : g_unused;
            list += (list.empty() ? "" : ", ") + id;
        }
        if (!g_no_table.empty())
            line_once(m + ": it holds objects of " + g_no_table + " but has no " + name + ".mods (saved by a version before 0.2.14, or " +
                      "copied without it), so it is not known to use them - their scripts do not run here; open the map in the editor " +
                      "and save it once");
        if (!g_unused.empty())
            line_once(m + ": the scripts of " + g_unused + " do not run here - the map uses none of their objects (an object of the mod " +
                      "placed on it and the map saved, or named in its script, makes the mod one it uses)");
    }
    if (joined.empty()) return;
    const std::string lgc = m.substr(0, dot) + ".lgc";
    const bool script_there = GetFileAttributesA((absolute ? lgc : g_folder + lgc).c_str()) != INVALID_FILE_ATTRIBUTES;
    std::string text = level_text(m, in_use, joined);
    if (script_there && !compile_with(lgc, LEVEL_FILE, text).ok) {
        // the map's own script without them: when that fails too, the error is the map's, said as always
        if (!compile_with(lgc, LEVEL_FILE, "").ok) {
            line(m + ": its own script does not compile - the mods' scripts are not joined");
            return;
        }
        std::vector<int> kept;
        for (int k : joined) {
            std::string down;
            for (const std::string& n : g_mods[k].needs)
                if (down.empty() && std::find(kept.begin(), kept.end(), index_of(n)) == kept.end()) down = n;
            if (!down.empty()) {
                line(m + ": " + g_mods[k].id + "'s script is left out on this map - the script of " + down + ", which it builds on, is");
                continue;
            }
            std::vector<int> trial = kept;
            trial.push_back(k);
            const ScriptCheck check = compile_with(lgc, LEVEL_FILE, level_text(m, in_use, trial));
            if (check.ok) {
                kept = trial;
            } else {
                line(m + ": " + g_mods[k].id + "'s script is left out on this map - with it the map's script does not compile: " +
                     in_mods_words(check.line));
            }
        }
        joined = kept;
        if (joined.empty()) return;
        text = level_text(m, in_use, joined);
    }
    if (!write_if_differs(LEVEL_FILE, text)) {
        line(m + ": " + LEVEL_FILE + " could not be written - the mods' scripts do not run");
        return;
    }
    g_level_file = g_folder + LEVEL_FILE;
    std::string every;
    for (int k : joined) {
        g_joined += (g_joined.empty() ? "" : ", ") + g_mods[k].id;
        if (k < static_cast<int>(g_in.size()) && g_in[k].every_map) every += (every.empty() ? "" : ", ") + g_mods[k].id;
    }
    line(m + ": mods' scripts: " + g_joined + (every.empty() ? "" : " (on every map: " + every + ")") +
         (g_held ? " (the level is held in the editor, where they do not run: they run when it runs - the quick test, Ctrl+R, or the map played)" : ""));
}

// After the level loaded: the guard of the mods' code armed (mods_scripts_guard.cpp).
void mods_scripts_level_loaded() {
    g_loaded = true;
    if (!g_level_file.empty() && !g_opened)
        line(g_level_map + ": its script does not include maps\\script\\header.lgc - the mods' scripts do not run");
    mods_guard_level_loaded(!g_level_file.empty() && g_opened);
}

// The editor's status line (editor.cpp): the level just loaded - the mods whose scripts it joins, those with a script that
// it does not use, those whose objects it holds without a <map>.mods; the level before - its joined mods, whether they
// started, and its mods with a script it did not use. "a, b" each, "" none.
void mods_scripts_state(ModScriptsState& s) {
    s.joined = g_level_file.empty() ? std::string() : g_joined;
    s.unused = g_unused;
    s.no_table = g_no_table;
    s.before = g_before_joined;
    s.before_started = g_before_started;
    s.before_unused = g_before_unused;
}

// options.cpp's CreateFileA: the file the game opens in place of maps\script\mods.lgc, else "".
std::string mods_scripts_file(const char* path) {
    if (!path || g_level_file.empty()) return {};
    static const std::string file = "maps\\script\\mods.lgc";
    const std::string p = lower(path);
    if (p.size() < file.size() || p.compare(p.size() - file.size(), file.size(), file) != 0) return {};
    if (p.size() > file.size() && p[p.size() - file.size() - 1] != '\\') return {};
    g_opened = true;
    return g_level_file;
}

// restart.cpp's Script_CallExtern: ModScriptsStarted() (229), which pushes nothing.
bool mods_scripts_extern(uint8_t* world, int function) {
    (void)world;
    if (function != EXTERN_MOD_SCRIPTS_STARTED) return false;
    if (!g_started) {
        g_started = true;
        char when[64];
        std::snprintf(when, sizeof when, "%.1f s of play", *reinterpret_cast<const uint32_t*>(G_GAME_TIME) / 1000.0);
        // where their Log() lines are: the game's error log of this run, which becomes logs\error.log only as the game
        // ends - looked for in logs\error.log while it runs, they are not there (the run before's file)
        line(g_level_map + ": mods' scripts started (" + when + ") - their Log() lines are in " + error_log_now() +
             " (logs\\error.log once the game is closed)");
    }
    return true;
}

// A mod's script left out, for the editor's and the menu's mod lines: "" when it runs (or it has none), else why.
std::string mods_script_left_out(const std::string& id) {
    const int k = index_of(id);
    return k >= 0 && !g_mods[k].ok && !g_mods[k].error.empty() ? g_mods[k].error : std::string();
}

// Whether a mod has a script that is ready to run.
bool mods_script_ready(const std::string& id) {
    const int k = index_of(id);
    return k >= 0 && g_mods[k].ok && !g_mods[k].files.empty();
}

// mods_scripts_guard.cpp: a line of the level being played (LocoFix.log and logs\mods.txt).
void mods_scripts_line(const std::string& text) { line(g_level_map + ": " + text); }

// mods_scripts_guard.cpp: a function of the World's script in a mod's words, "<id>'s Name()".
std::string mods_scripts_owner(const std::string& function) {
    for (const mod_scripts::Prepared& p : g_mods)
        if (function.compare(0, p.prefix.size(), p.prefix) == 0) return p.id + "'s " + function.substr(p.prefix.size()) + "()";
    return function.empty() || function == "-" ? std::string("a mod's script") : function + "()";
}
