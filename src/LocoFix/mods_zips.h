// Mods and custom maps that come as zips (docs/dev/mods.md "Mods as zips"): a zip lying in the game's mods\ or maps\
// is taken in as the game starts, before the mods are merged (mods.cpp install_mods), so a mod of a zip is in use in the
// same start. The players get mods and maps from the project's Discord as zips and drop them where they think they
// belong; nobody has to unpack anything by hand. tools/mods_zips.py does the same, rule for rule (tools/test_mods.py
// compares the two).
//
// What a zip may hold: a mod (mod.ini or mod.json) at its root - the folder is then the zip's name - or in a folder,
// whose name is the mod's id; a custom map (<name>.map) at its root or in a folder, with what the editor's export puts
// beside it (the mods it brings along in mods\<id>\); several of them (each taken by itself), also inside one wrapping
// folder. Anything else is left in the zip and named in the log.
//
// A mod is unpacked once, into mods\<id>\ - every other part of the code reads mods as folders and stays as it is; a
// map goes into maps\<name>\ by the editor's import code (the taker the caller gives, editor_exchange.cpp). A zip whose
// every mod and map was taken in, or was there already, is moved to .zips\ beside where it lay (mods\.zips\gear-car.zip):
// it does not lie beside its folder any more, is not taken twice, and the player still has it. Nothing of the player's
// is ever deleted.
//
// A zip of a mod that is there as a folder already (the rules, docs/dev/mods.md "Mods as zips"):
//   - the same files (every file the zip would give is in the folder with the same bytes): only the zip is put away;
//   - other files and a newer version= (mod.ini, or "version" of mod.json; version_of): the old folder is moved to
//     mods\.zips\<id> <its version>\ and the zip's mod takes its place;
//   - other files and not a newer version: the folder stays, the zip stays where it lies and waits (the log says so,
//     and the launcher's Mods line notes a zip not taken) - the player removes or renames the folder to take the zip;
//   - a folder of that name that is not a mod: never touched, the zip waits.
// Several zips of one mod: the newest version is the one that counts, an older zip is put away; two of the same
// version with other files: neither is taken.
//
// Safety: a zip is data from another player - nothing in it is run. A file's name with a part that is empty, only dots,
// holds a ':' or names a device of Windows (con, nul, com1 ...) makes the whole zip refused; a name Windows would change
// or cannot hold (a trailing dot or space, < > " | ? *, a control character, not ASCII, longer than 64) leaves that file
// in the zip. Only the kinds of file the game reads from a mod or a map are unpacked (.bat, .exe, .dll, scripts of the
// system, sources stay in the zip, named in the log). A zip over 100 MB, with more than 4000 files, unpacking to more
// than 200 MB, or with a file over 64 MB is not taken. A mod is written into mods\.zips\.unpacking\ first and moved into
// mods\ as a whole, so a failed write leaves no half mod; that folder is the game's own and is cleared each time.
#pragma once
#include "mods_merge.h"
#include "zip_read.h"

#include <functional>

namespace mods_zips {

using mods_merge::lower;
using mods_merge::device_name;

constexpr unsigned long long MAX_ZIP = 100ull << 20;     // the zip's own size
constexpr unsigned long long MAX_TOTAL = 200ull << 20;   // all its files unpacked
constexpr unsigned long long MAX_FILE = 64ull << 20;     // one file unpacked (a map's own ground is 12 MB)
constexpr size_t MAX_FILES = 4000;
constexpr size_t MAX_DEPTH = 8;   // the parts of a file's path inside its mod or map

enum class Name { Fine, Skipped, Refused };

// One part of a file's path in a zip: Refused when no honest zip has it (empty - an absolute path or "a//b" -, only
// dots and spaces, a ':' - a drive or a stream -, a device of Windows); Skipped when Windows would change it or cannot
// hold it, or it is not ASCII (the game's files are opened by their ANSI names): that file stays in the zip.
inline Name name_part(const std::string& p) {
    if (p.find_first_not_of(". ") == std::string::npos || p.find(':') != std::string::npos) return Name::Refused;
    if (device_name(p)) return Name::Refused;   // mods_merge.h: the same list as a mod's file cells (621)
    if (p.size() > 64 || p.back() == '.' || p.back() == ' ') return Name::Skipped;
    for (char c : p)
        if (static_cast<unsigned char>(c) < 32 || static_cast<unsigned char>(c) >= 127 || std::strchr("<>\"|?*", c)) return Name::Skipped;
    return Name::Fine;
}

inline bool ends_with(const std::string& name, const char* ext) {
    const std::string l = lower(name);
    const size_t n = std::strlen(ext);
    return l.size() > n && l.compare(l.size() - n, n, ext) == 0;
}

// What a system leaves in a folder it shows, packed along by mistake: a Mac's __MACOSX folder and "._" files, its
// .DS_Store, and Windows' desktop.ini (a folder's look: an icon it may fetch from another computer) and thumbnail
// caches. Never a mod's or a map's file: left out quietly, at any depth.
inline bool junk(const std::string& path) {
    size_t a = 0;
    while (a <= path.size()) {
        size_t b = path.find_first_of("/\\", a);
        if (b == std::string::npos) b = path.size();
        const std::string part = lower(path.substr(a, b - a));
        if (part == "__macosx" || part.compare(0, 2, "._") == 0 || part == "desktop.ini" || part == "thumbs.db" || part == "ehthumbs.db" ||
            part == ".ds_store")
            return true;
        a = b + 1;
    }
    return false;
}

// The kinds of file the game reads from a mod (docs/dev/mods.md "A mod's folder"): tables, texts, scripts, pictures,
// sounds - nothing that runs (nor a system's junk).
inline bool mod_file(const std::string& name) {
    if (junk(name)) return false;
    static const char* const kinds[] = {".ini", ".tsv", ".json", ".txt", ".lgc", ".vid", ".png", ".bmp", ".jpg", ".jpeg", ".wav"};
    for (const char* k : kinds)
        if (ends_with(name, k)) return true;
    return false;
}

// ... and from a map's folder: those and the map, its table of mods' numbers, its lists, its waters, and data a map's
// script reads (.dat, .csv) or plays (.ogg, its music: PlayMusicFile) - nothing that runs. A film (.avi, .wmv), a log
// (.log) or any other kind stays out.
inline bool map_file(const std::string& name) {
    return mod_file(name) || ends_with(name, ".map") || ends_with(name, ".mods") || ends_with(name, ".lst") || ends_with(name, ".lakes") ||
           ends_with(name, ".band") || ends_with(name, ".ogg") || ends_with(name, ".dat") || ends_with(name, ".csv");
}

enum class Outcome { None, Taken, Same, Replaced, Older, SameAs, Waits };

inline bool done(Outcome o) { return o == Outcome::Taken || o == Outcome::Same || o == Outcome::Replaced || o == Outcome::Older || o == Outcome::SameAs; }

struct File {
    std::string rel;        // its path inside the mod or map, with backslashes
    std::string zip_name;   // its name in the zip
};

struct Thing {
    bool map = false;
    std::string id;       // the mod's folder name, the map's name (its .map's)
    std::string prefix;   // its folder in the zip, as the zip writes it, with '/' ("" the root)
    std::vector<File> files;
    std::vector<std::string> skipped;    // its files left in the zip
    std::vector<zipfile::Entry> data;    // a map's files (rel names) for the map's taker
    std::string temp;                    // a mod: the folder it was unpacked into
    std::string version;                 // a mod: its version=
    Outcome outcome = Outcome::None;
    std::string line;                    // what became of it, for the log
};

struct Zip {
    std::string path;     // on the disk
    std::string label;    // as the log names it: mods\gear-car.zip
    std::string where;    // the folder it lies in, relative: "mods" or "maps"
    std::string name;     // gear-car.zip
    std::string error;    // why it is not taken at all ("" read)
    std::vector<Thing> things;
    std::vector<std::string> outside;   // files of no mod or map
};

// The taker of a map (editor_exchange.cpp in the game, a plain copy in tools/test_mods.cpp): Taken, Same or Waits, and
// the line saying what became of it.
using MapTaker = std::function<Outcome(const Thing& map, std::string& line)>;

// What became of one zip, for the launcher's window of the mods (mods_window.cpp); its lines are the ones of `lines`.
enum class Fate { Taken, Waits, Refused, Neither };
struct ZipSummary {
    std::string label;                // mods\gear-car.zip
    Fate fate = Fate::Neither;        // Taken: all of it in (or there already), the zip put away; Waits: some of it not
                                      // taken, the zip where it lies; Refused: not read (damaged, unsafe, too big);
                                      // Neither: no mod or map in it
    std::vector<std::string> lines;   // its lines, without the label
    std::vector<std::string> mods;    // the mods taken in from it at this start (Taken or Replaced), by id
};

struct Result {
    std::vector<std::string> lines;   // for logs\mods.txt and LocoFix.log
    size_t moves_retried = 0;         // moves that took more than one try (move_retrying; the caller logs it)
    size_t not_taken = 0;             // zips of mods or maps left where they lie (the launcher's note)
    std::vector<ZipSummary> zips;     // the same, one entry for each zip
};

// A zip's entry name with '\\' as '/': Windows PowerShell 5.1's Compress-Archive (and other tools of Windows) writes
// its folders with '\\', the zip format's own is '/'; both are a folder (split below takes either; the refusal of a
// part - "..", a drive, an empty one - is the same for both).
inline std::string slashed(std::string name) {
    for (char& c : name)
        if (c == '\\') c = '/';
    return name;
}

inline std::vector<std::string> split(const std::string& name) {
    std::vector<std::string> parts;
    size_t a = 0;
    while (a <= name.size()) {
        size_t b = name.find_first_of("/\\", a);
        if (b == std::string::npos) b = name.size();
        parts.push_back(name.substr(a, b - a));
        a = b + 1;
    }
    return parts;
}

inline bool is_dir(const std::string& path) {
    const DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

inline bool exists(const std::string& path) { return GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES; }

// Every folder of `path` up to its last backslash made.
inline bool make_dirs(const std::string& path) {
    for (size_t at = path.find('\\', 3); at != std::string::npos; at = path.find('\\', at + 1)) {
        const std::string dir = path.substr(0, at);
        if (!is_dir(dir) && !CreateDirectoryA(dir.c_str(), nullptr) && !is_dir(dir)) return false;
    }
    return true;
}

inline bool write_whole(const std::string& path, const std::string& data) {
    if (!make_dirs(path)) return false;
    HANDLE f = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = data.empty() || (WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) && written == data.size());
    return CloseHandle(f) && ok;
}

// A folder or file moved (renamed) in one step, tried again a few times when Windows says it is denied or in use: a file
// written a moment ago is often still held by a virus scanner or the indexer, and a folder cannot be moved while a file
// in it is open - under a busy processor that lasts longer, and the move failed now and then (629: 1-2 % of tries in
// tests during a build). MOVE_TRIES tries MOVE_PAUSE_MS apart, some 350 ms at most; tools/mods_zips.py the same.
// `retried` counts a move that needed more than one try.
constexpr int MOVE_TRIES = 8;
constexpr DWORD MOVE_PAUSE_MS = 50;
inline bool move_retrying(const std::string& from, const std::string& to, size_t* retried = nullptr) {
    for (int k = 1;; ++k) {
        if (MoveFileA(from.c_str(), to.c_str())) {
            if (k > 1 && retried) ++*retried;
            return true;
        }
        const DWORD e = GetLastError();
        if (k >= MOVE_TRIES || (e != ERROR_ACCESS_DENIED && e != ERROR_SHARING_VIOLATION)) return false;
        Sleep(MOVE_PAUSE_MS);
    }
}

// A folder of the game's own making (.zips\.unpacking) and all in it, gone.
inline void remove_tree(const std::string& dir, int depth = 0) {
    if (depth > 16) return;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const std::string n = fd.cFileName, path = dir + "\\" + n;
            if (n == "." || n == "..") continue;
            if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                remove_tree(path, depth + 1);
            } else {
                SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(path.c_str());
            }
        } while (FindNextFileA(h, &fd));
        FindClose(h);
    }
    RemoveDirectoryA(dir.c_str());
}

// `stem` + `ext` in `dir`, or "<stem> (2)<ext>" ... when that is taken.
inline std::string free_name(const std::string& dir, const std::string& stem, const std::string& ext) {
    std::string name = stem + ext;
    for (int k = 2; exists(dir + "\\" + name); ++k) name = stem + " (" + std::to_string(k) + ")" + ext;
    return name;
}

// The zips of a folder (not its subfolders), by name as the mods are ordered.
inline std::vector<std::string> zips_of(const std::string& dir) {
    std::vector<std::string> out;
    WIN32_FIND_DATAA fd;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &fd);
    if (h == INVALID_HANDLE_VALUE) return out;
    do
        if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && ends_with(fd.cFileName, ".zip")) out.push_back(fd.cFileName);
    while (FindNextFileA(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::string& a, const std::string& b) {
        const std::string la = lower(a), lb = lower(b);
        return la != lb ? la < lb : a < b;
    });
    return out;
}

inline std::string listed(const std::vector<std::string>& names) {
    std::string out;
    for (size_t i = 0; i < names.size() && i < 5; ++i) out += (i ? ", " : "") + names[i];
    return names.size() > 5 ? out + ", ..." : out;
}

// The zip's mods and maps and their files (nothing unpacked yet); z.error when it is not taken at all.
inline void scan(Zip& z, const std::string& bytes) {
    std::vector<zipfile::Info> infos;
    std::string error;
    if (!zipfile::list_zip(bytes, infos, error)) {
        z.error = error == "not a zip file" ? "it is not a zip file" : "the zip is damaged";
        return;
    }
    if (infos.size() > MAX_FILES) {
        z.error = "it has more than 4000 files";
        return;
    }
    struct Path {
        std::string name;
        std::vector<std::string> parts;
        bool skip = false;
    };
    std::vector<Path> paths;
    unsigned long long total = 0;
    for (const zipfile::Info& i : infos) {
        if (i.size > MAX_FILE) {
            z.error = "a file in it is bigger than 64 MB: " + i.name;
            return;
        }
        total += i.size;
        Path p;
        p.name = i.name;
        p.parts = split(i.name);
        for (const std::string& part : p.parts) {
            const Name n = name_part(part);
            if (n == Name::Refused) {
                z.error = "a file's name in it points outside its folder, to a drive or a device: " + i.name;
                return;
            }
            p.skip = p.skip || n == Name::Skipped;
        }
        if (junk(i.name)) continue;   // a system's leftover: neither a mod's, a map's nor outside them
        paths.push_back(p);
    }
    if (total > MAX_TOTAL) {
        z.error = "it unpacks to more than 200 MB";
        return;
    }
    // the folders (at most two deep) that hold a mod.ini or a mod.json, or a .map: the shortest .map of a folder, as
    // the editor's import takes it; a folder with both is a mod
    struct Candidate {
        size_t depth;
        std::string key, prefix, id;   // key: the prefix in lower case
        bool map;
        size_t map_name;   // the length of the map's name in the zip
    };
    std::vector<Candidate> candidates;
    const std::string zip_stem = z.name.substr(0, z.name.size() - 4);
    for (const Path& p : paths) {
        const size_t depth = p.parts.size() - 1;
        if (depth > 2) continue;
        const std::string file = lower(p.parts.back());
        const bool mod = file == "mod.ini" || file == "mod.json";
        const bool map = !mod && file.size() > 4 && ends_with(file, ".map");
        if (!mod && !map) continue;
        std::string prefix;
        for (size_t i = 0; i < depth; ++i) prefix += p.parts[i] + "/";
        const std::string key = lower(prefix);
        auto same = std::find_if(candidates.begin(), candidates.end(), [&](const Candidate& c) { return c.key == key; });
        if (same != candidates.end()) {
            if (mod && same->map) *same = {depth, key, prefix, depth ? p.parts[depth - 1] : zip_stem, false, 0};
            else if (map && same->map && p.name.size() < same->map_name)
                same->id = p.parts.back().substr(0, p.parts.back().size() - 4), same->map_name = p.name.size();
            continue;
        }
        if (mod) candidates.push_back({depth, key, prefix, depth ? p.parts[depth - 1] : zip_stem, false, 0});
        else candidates.push_back({depth, key, prefix, p.parts.back().substr(0, p.parts.back().size() - 4), true, p.name.size()});
    }
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate& a, const Candidate& b) { return a.depth != b.depth ? a.depth < b.depth : a.key < b.key; });
    for (const Candidate& c : candidates) {
        bool inside = false;   // a folder in a mod or map taken already is part of it (a map's mods\<id>\)
        for (const Thing& t : z.things) inside = inside || c.key.compare(0, t.prefix.size(), lower(t.prefix)) == 0;
        if (inside) continue;
        Thing t;
        t.map = c.map;
        t.id = c.id;
        t.prefix = c.prefix;
        z.things.push_back(t);
    }
    // each file to the mod or map whose folder holds it (the deepest), or to none
    for (const Path& p : paths) {
        const std::string name = lower(slashed(p.name));   // the prefixes are written with '/'
        Thing* owner = nullptr;
        for (Thing& t : z.things)
            if (name.compare(0, t.prefix.size(), lower(t.prefix)) == 0 && (!owner || t.prefix.size() > owner->prefix.size())) owner = &t;
        if (!owner) {
            z.outside.push_back(p.name);
            continue;
        }
        const std::vector<std::string> rel(p.parts.begin() + static_cast<long>(split(owner->prefix).size() - 1), p.parts.end());
        std::string path;
        for (const std::string& part : rel) path += (path.empty() ? "" : "\\") + part;
        bool fits = !p.skip && rel.size() <= MAX_DEPTH;
        if (owner->map) fits = fits && (rel.size() == 1 ? map_file(path) : rel.size() >= 3 && lower(rel[0]) == "mods" && mod_file(path));
        else fits = fits && mod_file(path);
        for (const File& f : owner->files) fits = fits && lower(f.rel) != lower(path);   // once, case ignored
        if (fits) owner->files.push_back({path, p.name});
        else owner->skipped.push_back(p.name);
    }
}

// Every file of `t` in `a` is in `b` with the same bytes.
inline bool same_files(const Thing& t, const std::string& a, const std::string& b) {
    for (const File& f : t.files) {
        std::string x, y;
        if (!mods_merge::read_file(a + "\\" + f.rel, x) || !mods_merge::read_file(b + "\\" + f.rel, y) || x != y) return false;
    }
    return true;
}

inline bool is_mod(const std::string& dir) { return mods_merge::is_file(dir + "\\mod.ini") || mods_merge::is_file(dir + "\\mod.json"); }

inline std::string version_in(const std::string& dir) {
    std::string why;
    const auto keys = mods_merge::read_manifest(dir, why).keys;
    const auto v = keys.find("version");
    return v == keys.end() ? std::string() : mods_merge::trim(v->second);
}

inline std::string shown(const std::string& version) { return version.empty() ? "no version" : version; }

// The zips of <game>\mods and <game>\maps taken in (`game` with a trailing backslash); maps through `take_map`.
inline Result take(const std::string& game, const MapTaker& take_map) {
    Result result;
    std::vector<Zip> zips;
    for (const char* where : {"mods", "maps"})
        for (const std::string& name : zips_of(game + where)) {
            Zip z;
            z.where = where;
            z.name = name;
            z.label = std::string(where) + "\\" + name;
            z.path = game + z.label;
            zips.push_back(z);
        }
    const std::string mods = game + "mods", unpacking = mods + "\\.zips\\.unpacking";
    if (is_dir(unpacking)) remove_tree(unpacking);   // what a start that stopped half way left
    if (zips.empty()) return result;
    int temp_count = 0;
    for (Zip& z : zips) {
        WIN32_FILE_ATTRIBUTE_DATA a = {};
        if (!GetFileAttributesExA(z.path.c_str(), GetFileExInfoStandard, &a)) {
            z.error = "it cannot be read";
            continue;
        }
        if ((static_cast<unsigned long long>(a.nFileSizeHigh) << 32 | a.nFileSizeLow) > MAX_ZIP) {
            z.error = "it is bigger than 100 MB";
            continue;
        }
        std::string bytes;
        if (!mods_merge::read_file(z.path, bytes)) {
            z.error = "it cannot be read";
            continue;
        }
        scan(z, bytes);
        if (!z.error.empty() || z.things.empty()) continue;
        std::vector<zipfile::Entry> entries;
        std::string error;
        std::set<std::string> wanted;
        for (const Thing& t : z.things)
            for (const File& f : t.files) wanted.insert(f.zip_name);
        if (!zipfile::read_zip(bytes, entries, error, [&](const std::string& n) { return wanted.count(n) > 0; })) {
            z.error = "the zip is damaged";
            continue;
        }
        bytes.clear();
        bytes.shrink_to_fit();
        for (Thing& t : z.things) {
            std::set<std::string> seen;
            for (const zipfile::Entry& e : entries) {
                const auto f = std::find_if(t.files.begin(), t.files.end(), [&](const File& x) { return x.zip_name == e.name; });
                if (f == t.files.end() || !seen.insert(e.name).second) continue;
                if (t.map) {
                    t.data.push_back({f->rel, e.data});
                } else if (t.outcome == Outcome::None) {
                    if (t.temp.empty()) t.temp = unpacking + "\\" + std::to_string(++temp_count) + "\\" + t.id;
                    if (!write_whole(t.temp + "\\" + f->rel, e.data)) {
                        t.outcome = Outcome::Waits;
                        t.line = "the mod " + t.id + " not taken: mods\\ cannot be written";
                    }
                }
            }
            if (!t.map && t.outcome == Outcome::None && (name_part(t.id) != Name::Fine || t.id[0] == '.' || t.id[0] == '_' || t.temp.empty())) {
                t.outcome = Outcome::Waits;
                t.line = "the mod " + t.id + " not taken: its name cannot be a mod's folder in mods\\";
            }
            if (t.map) {
                t.outcome = take_map(t, t.line);
                t.data.clear();
            }
        }
    }
    // the mods, by their ids: several zips of one mod, then the zip's against a folder of mods\ of that name
    std::vector<std::string> ids;
    for (const Zip& z : zips)
        for (const Thing& t : z.things)
            if (!t.map && t.outcome == Outcome::None && std::find(ids.begin(), ids.end(), lower(t.id)) == ids.end()) ids.push_back(lower(t.id));
    for (const std::string& id : ids) {
        std::vector<std::pair<const Zip*, Thing*>> group;
        for (Zip& z : zips)
            for (Thing& t : z.things)
                if (!t.map && t.outcome == Outcome::None && lower(t.id) == id) {
                    t.version = version_in(t.temp);
                    group.push_back({&z, &t});
                }
        size_t best = 0;
        for (size_t i = 1; i < group.size(); ++i)
            if (mods_merge::version_of(group[i].second->version) > mods_merge::version_of(group[best].second->version)) best = i;
        Thing& w = *group[best].second;
        bool ambiguous = false;
        for (size_t i = 0; i < group.size(); ++i) {
            Thing& t = *group[i].second;
            if (i == best) continue;
            if (mods_merge::version_of(t.version) < mods_merge::version_of(w.version)) {
                t.outcome = Outcome::Older;
                t.line = "the mod " + t.id + " (" + shown(t.version) + ") not needed: " + group[best].first->label + " has a newer one (" +
                         shown(w.version) + ")";
            } else if (same_files(t, t.temp, w.temp) && same_files(w, w.temp, t.temp)) {
                t.outcome = Outcome::SameAs;
                t.line = "the mod " + t.id + " is the same as in " + group[best].first->label;
            } else {
                t.outcome = Outcome::Waits;
                t.line = "the mod " + t.id + " not taken: " + group[best].first->label + " has it too, the same version (" + shown(t.version) +
                         ") with other files - keep one of the two zips";
                if (!ambiguous) {
                    ambiguous = true;
                    w.outcome = Outcome::Waits;
                    w.line = "the mod " + w.id + " not taken: " + group[i].first->label + " has it too, the same version (" + shown(w.version) +
                             ") with other files - keep one of the two zips";
                }
            }
        }
        if (ambiguous) continue;
        const std::string folder = mods + "\\" + w.id;
        if (!exists(folder)) {
            if (move_retrying(w.temp, folder, &result.moves_retried)) {
                w.outcome = Outcome::Taken;
                w.line = "the mod " + w.id + " taken in: mods\\" + w.id;
            } else {
                w.outcome = Outcome::Waits;
                w.line = "the mod " + w.id + " not taken: mods\\" + w.id + " cannot be written";
            }
        } else if (!is_dir(folder) || !is_mod(folder)) {
            w.outcome = Outcome::Waits;
            w.line = "the mod " + w.id + " not taken: mods\\" + w.id + " is there and is not a mod - rename or remove it, and the game takes "
                     "the zip in at its next start";
        } else if (same_files(w, w.temp, folder)) {
            w.outcome = Outcome::Same;
            w.line = "the mod " + w.id + " is in mods\\" + w.id + " already, the same files";
        } else {
            const std::string had = version_in(folder);
            if (mods_merge::version_of(w.version) > mods_merge::version_of(had)) {
                const std::string kept = free_name(mods + "\\.zips", w.id + " " + (had.empty() ? "old" : had), "");
                if (move_retrying(folder, mods + "\\.zips\\" + kept, &result.moves_retried)) {
                    if (move_retrying(w.temp, folder, &result.moves_retried)) {
                        w.outcome = Outcome::Replaced;
                        w.line = "the mod " + w.id + " taken in: its version " + w.version + " replaces " + shown(had) + " in mods\\" + w.id +
                                 ", the old folder is kept as mods\\.zips\\" + kept;
                    } else {
                        move_retrying(mods + "\\.zips\\" + kept, folder, &result.moves_retried);
                        w.outcome = Outcome::Waits;
                        w.line = "the mod " + w.id + " not taken: mods\\" + w.id + " cannot be written";
                    }
                } else {
                    w.outcome = Outcome::Waits;
                    w.line = "the mod " + w.id + " not taken: mods\\" + w.id + " cannot be moved (is a file of it open?)";
                }
            } else {
                w.outcome = Outcome::Waits;
                w.line = "the mod " + w.id + " not taken: mods\\" + w.id + " has other files and is not older (" + shown(had) +
                         ", the zip's " + shown(w.version) + ") - rename or remove that folder, and the game takes the zip in at its next start";
            }
        }
    }
    // each zip: what it gave, and where it is now
    for (Zip& z : zips) {
        ZipSummary summary;
        summary.label = z.label;
        const auto say = [&](const std::string& line) {
            result.lines.push_back(z.label + ": " + line);
            summary.lines.push_back(line);
        };
        const auto keep = [&](Fate fate) {
            summary.fate = fate;
            result.zips.push_back(summary);
        };
        if (!z.error.empty()) {
            say("not taken - " + z.error);
            ++result.not_taken;
            keep(Fate::Refused);
            continue;
        }
        if (z.things.empty()) {
            say("no mod or map in it (no mod.ini, mod.json or .map) - left as it is");
            keep(Fate::Neither);
            continue;
        }
        bool all = true;
        for (const Thing& t : z.things) {
            if (!t.skipped.empty())
                say(t.id + ": " + std::to_string(t.skipped.size()) + " file(s) left in the zip, not " + (t.map ? "a map's" : "a mod's") +
                    " data: " + listed(t.skipped));
            say(t.line);
            all = all && done(t.outcome);
            if (!t.map && (t.outcome == Outcome::Taken || t.outcome == Outcome::Replaced)) summary.mods.push_back(t.id);
        }
        if (!z.outside.empty()) say(std::to_string(z.outside.size()) + " file(s) of no mod or map left in the zip: " + listed(z.outside));
        if (!all) {
            say("stays where it is (not all of it taken in)");
            ++result.not_taken;
            keep(Fate::Waits);
            continue;
        }
        const std::string dir = game + z.where + "\\.zips";
        const std::string put = free_name(dir, z.name.substr(0, z.name.size() - 4), ".zip");
        if ((is_dir(dir) || CreateDirectoryA(dir.c_str(), nullptr)) && move_retrying(z.path, dir + "\\" + put, &result.moves_retried))
            say("moved to " + z.where + "\\.zips\\" + put);
        else
            say("cannot be moved to " + z.where + "\\.zips - it is looked at again at the next start");
        keep(Fate::Taken);
    }
    if (is_dir(unpacking)) remove_tree(unpacking);
    return result;
}

}  // namespace mods_zips
