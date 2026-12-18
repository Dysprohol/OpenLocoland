// Map exchange (DEVELOPERS.md "Editor mode"): File > Export map packs a map of the custom maps page into one
// .zip file, File > Import map unpacks such a file into maps\<name>\ of another install
// (editor.cpp asks the questions; this file does the packing).
//
// The package is an ordinary zip (deflate, or stored; zips made again by Windows or any tool are read
// too): <name>/<file> for every file of the map's folder - the .map, its ground image when the map has
// one of its own (a painted or generated ground: <name>.vid), the script, the texts, the briefing
// pages - but not the high scores (hiscores, hiscores.txt), which belong to the install. A map on a
// campaign terrain carries no picture of the game: its ground record points at maps\lNN\lNN.vid,
// which every install has. A ground image kept elsewhere (a map saved from another custom map) is
// packed as <name>.vid and the packed map points at it.
//
// Importing under another name (the folder is taken, or the name is a folder of the game) renames
// the files that carry the old name (<old>.map, .lgc, .vid) and the paths in the script, the lists
// and the map's ground record (maps\<old>\ -> maps\<new>\). Only the files of the map's own folder
// are read from the package, by their names alone, so nothing is written outside maps\<new>\.
//
// The mods a map brings along (maps\<name>\mods\<id>\, docs/dev/mods.md) travel with it as <name>/mods/<id>/...: the
// export packs the mods the map uses (its <map>.mods table, its scripts' tags, their requires=: mods.cpp's mods_map_use),
// from its folder or from elsewhere, and leaves out a mod of its folder that nothing uses. Only the kinds of file the game
// reads from a mod go in and come out (mod_data_file, the list of mods_zips.h: tables, texts, scripts, pictures, sounds -
// a zip of a mod and a map's package carry the same), and every part of such a path is checked (safe_part): nothing of
// it is written outside maps\<new>\mods\. A package of a version before the mods' scripts has none and imports as before;
// this package in such a version leaves the scripts out (its log counts them) and the rest comes in.
#include "patch.h"
#include "editor_exchange.h"
#include "zip_read.h"
#include "custom_maps.h"
#include "mods.h"
#include "mods_zips.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include <vector>

// editor_newmap.cpp
std::string map_ground_image(const std::string& map);
std::string map_ground_image_of(const std::string& map_bytes);
std::string map_with_ground_image(const std::string& map_bytes, const std::string& image);

namespace {

// the zip reader and what deflate shares with it (zip_read.cpp)
using zipfile::crc32;
using zipfile::DIST_BASE;
using zipfile::DIST_EXTRA;
using zipfile::Entry;
using zipfile::LENGTH_BASE;
using zipfile::LENGTH_EXTRA;
using zipfile::read_zip;

// ---- files ----

std::string read_file(const std::string& path) {
    HANDLE f = CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return "";
    std::string data(GetFileSize(f, nullptr), '\0');
    DWORD got = 0;
    if (!data.empty() && (!ReadFile(f, &data[0], static_cast<DWORD>(data.size()), &got, nullptr) || got != data.size()))
        data.clear();
    CloseHandle(f);
    return data;
}

bool write_file(const std::string& path, const std::string& data) {
    HANDLE f = CreateFileA(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = data.empty() || (WriteFile(f, data.data(), static_cast<DWORD>(data.size()), &written, nullptr) &&
                                     written == data.size());
    CloseHandle(f);
    return ok;
}

std::string lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

bool starts_with_ci(const std::string& s, const std::string& prefix) {
    return s.size() >= prefix.size() && lower(s.substr(0, prefix.size())) == lower(prefix);
}

// Every occurrence of `from` (any case) replaced by `to`.
std::string replace_ci(const std::string& s, const std::string& from, const std::string& to) {
    if (from.empty()) return s;
    const std::string ls = lower(s), lf = lower(from);
    std::string out;
    size_t at = 0;
    for (size_t hit = ls.find(lf); hit != std::string::npos; hit = ls.find(lf, at)) {
        out += s.substr(at, hit - at) + to;
        at = hit + from.size();
    }
    return out + s.substr(at);
}

// ---- deflate (RFC 1951): a greedy LZ77 over a 32 KB window, fixed Huffman codes ----

struct BitWriter {
    std::string out;
    uint32_t bits = 0;
    int count = 0;
    void put(uint32_t value, int n) {   // LSB first
        bits |= value << count;
        count += n;
        while (count >= 8) {
            out += static_cast<char>(bits & 0xff);
            bits >>= 8;
            count -= 8;
        }
    }
    void code(uint32_t code, int n) {   // a Huffman code, MSB first
        uint32_t r = 0;
        for (int i = 0; i < n; ++i) r |= ((code >> i) & 1) << (n - 1 - i);
        put(r, n);
    }
    void flush() {
        if (count) out += static_cast<char>(bits & 0xff);
        bits = 0;
        count = 0;
    }
};

void literal(BitWriter& w, int v) {   // the fixed code of a literal/length symbol
    if (v < 144) w.code(0x30 + v, 8);
    else if (v < 256) w.code(0x190 + v - 144, 9);
    else if (v < 280) w.code(v - 256, 7);
    else w.code(0xc0 + v - 280, 8);
}

std::string deflate(const std::string& d) {
    BitWriter w;
    w.put(1, 1);   // the last block
    w.put(1, 2);   // fixed Huffman codes
    const size_t n = d.size();
    const unsigned char* p = reinterpret_cast<const unsigned char*>(d.data());
    constexpr int HASH = 1 << 15, WINDOW = 32768, CHAIN = 48;
    std::vector<int> head(HASH, -1), prev(WINDOW, -1);
    auto hash = [&](size_t i) { return ((p[i] << 10) ^ (p[i + 1] << 5) ^ p[i + 2]) & (HASH - 1); };
    auto insert = [&](size_t i) {
        if (i + 2 >= n) return;
        const int h = hash(i);
        prev[i & (WINDOW - 1)] = head[h];
        head[h] = static_cast<int>(i);
    };
    for (size_t i = 0; i < n;) {
        int best = 0, dist = 0;
        if (i + 2 < n) {
            int candidate = head[hash(i)];
            for (int chain = 0; candidate >= 0 && chain < CHAIN; ++chain) {
                const size_t c = static_cast<size_t>(candidate);
                if (i - c > WINDOW - 1) break;
                int len = 0;
                const int limit = static_cast<int>((std::min)(static_cast<size_t>(258), n - i));
                while (len < limit && p[c + len] == p[i + len]) ++len;
                if (len > best) {
                    best = len;
                    dist = static_cast<int>(i - c);
                    if (len == 258) break;
                }
                const int next = prev[c & (WINDOW - 1)];
                if (next >= candidate) break;
                candidate = next;
            }
        }
        if (best >= 3) {
            int k = 28;
            while (LENGTH_BASE[k] > best) --k;
            literal(w, 257 + k);
            w.put(best - LENGTH_BASE[k], LENGTH_EXTRA[k]);
            int j = 29;
            while (DIST_BASE[j] > dist) --j;
            w.code(j, 5);
            w.put(dist - DIST_BASE[j], DIST_EXTRA[j]);
            for (int k2 = 0; k2 < best; ++k2) insert(i + k2);
            i += best;
        } else {
            literal(w, p[i]);
            insert(i);
            ++i;
        }
    }
    literal(w, 256);
    w.flush();
    return w.out;
}

// ---- zip ----

void put16(std::string& d, uint32_t v) { d.append(reinterpret_cast<const char*>(&v), 2); }
void put32(std::string& d, uint32_t v) { d.append(reinterpret_cast<const char*>(&v), 4); }

std::string write_zip(const std::vector<Entry>& entries) {
    SYSTEMTIME t;
    GetLocalTime(&t);
    const uint32_t time = (t.wHour << 11) | (t.wMinute << 5) | (t.wSecond / 2);
    const uint32_t date = ((t.wYear - 1980) << 9) | (t.wMonth << 5) | t.wDay;
    std::string out, directory;
    for (const Entry& e : entries) {
        const uint32_t crc = crc32(e.data);
        std::string packed = deflate(e.data);
        const bool stored = packed.size() >= e.data.size();
        if (stored) packed = e.data;
        const uint32_t offset = static_cast<uint32_t>(out.size());
        put32(out, 0x04034b50);
        put16(out, 20);
        put16(out, 0);
        put16(out, stored ? 0 : 8);
        put16(out, time);
        put16(out, date);
        put32(out, crc);
        put32(out, static_cast<uint32_t>(packed.size()));
        put32(out, static_cast<uint32_t>(e.data.size()));
        put16(out, static_cast<uint32_t>(e.name.size()));
        put16(out, 0);
        out += e.name + packed;
        put32(directory, 0x02014b50);
        put16(directory, 20);
        put16(directory, 20);
        put16(directory, 0);
        put16(directory, stored ? 0 : 8);
        put16(directory, time);
        put16(directory, date);
        put32(directory, crc);
        put32(directory, static_cast<uint32_t>(packed.size()));
        put32(directory, static_cast<uint32_t>(e.data.size()));
        put16(directory, static_cast<uint32_t>(e.name.size()));
        put16(directory, 0);
        put16(directory, 0);
        put16(directory, 0);
        put16(directory, 0);
        put32(directory, 0);
        put32(directory, offset);
        directory += e.name;
    }
    const uint32_t at = static_cast<uint32_t>(out.size());
    out += directory;
    put32(out, 0x06054b50);
    put16(out, 0);
    put16(out, 0);
    put16(out, static_cast<uint32_t>(entries.size()));
    put16(out, static_cast<uint32_t>(entries.size()));
    put32(out, static_cast<uint32_t>(directory.size()));
    put32(out, at);
    put16(out, 0);
    return out;
}

std::string base_name(const std::string& path) {
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

std::string folder_part(const std::string& path) {
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? "" : path.substr(0, slash + 1);
}

// ---- the mods a map brings along ----

// A file a mod may hold: its tables and texts, its scripts (scripts\*.lgc, run in the level's script machine under the
// mods' rules, docs/dev/mods.md "A mod's script"), pictures and sounds - nothing Windows runs. One list with the zips
// (mods_zips::mod_file): until 2026-12-10 this one had no .lgc, and a mod's script was lost on the way with its map.
bool mod_data_file(const std::string& name) { return mods_zips::mod_file(name); }

// One part of a mod file's path as a package names it: a plain name of a file or folder, never "..", a drive, a
// device of Windows (con, nul ...) or a name Windows would change (a trailing dot or space).
bool safe_part(const std::string& part) {
    if (part.empty() || part.size() > 64 || part == "." || part == ".." || part.back() == '.' || part.back() == ' ') return false;
    for (char c : part)
        if (static_cast<unsigned char>(c) < 32 || std::strchr("<>:\"|?*\\/", c)) return false;
    static const char* const devices[] = {"con", "prn", "aux", "nul", "com1", "com2", "com3", "com4", "com5", "com6", "com7", "com8",
                                          "com9", "lpt1", "lpt2", "lpt3", "lpt4", "lpt5", "lpt6", "lpt7", "lpt8", "lpt9"};
    const std::string stem = lower(part.substr(0, part.find('.')));
    for (const char* d : devices)
        if (stem == d) return false;
    return true;
}

// A package's path of a mod's file below the map's folder ("mods/gear-car/vid/835.vid", either slash) as the map's
// folder holds it ("mods\gear-car\vid\835.vid"), or "" when it is not one: mods\<id>\<at most 5 folders>\<a data file>
// (as deep as the export packs - pack_mod_tree - and a zip takes: mods_zips::MAX_DEPTH parts).
std::string mod_file_path(const std::string& path) {
    std::vector<std::string> parts;
    size_t a = 0;
    while (a <= path.size()) {
        size_t b = path.find_first_of("/\\", a);
        if (b == std::string::npos) b = path.size();
        parts.push_back(path.substr(a, b - a));
        a = b + 1;
    }
    if (parts.size() < 3 || parts.size() > mods_zips::MAX_DEPTH || lower(parts[0]) != "mods" || !mod_data_file(parts.back())) return "";
    std::string out;
    for (const std::string& p : parts) {
        if (!safe_part(p)) return "";
        out += (out.empty() ? "" : "\\") + p;
    }
    return out;
}

// Every data file under the folder `disk` (a game path) as package entries named `in_zip`/..., at most 5 folders deep.
void pack_mod_tree(const std::string& disk, const std::string& in_zip, std::vector<Entry>& entries, int depth = 0) {
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((disk + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::string file = f.cFileName;
        if (file == "." || file == ".." || !safe_part(file)) continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth < 5 && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) pack_mod_tree(disk + "\\" + file, in_zip + "/" + file, entries, depth + 1);
        } else if (mod_data_file(file)) {
            entries.push_back({in_zip + "/" + file, read_file(disk + "\\" + file)});
        }
    } while (FindNextFileA(h, &f));
    FindClose(h);
}

// Every file under maps\<map>\mods (`disk`) as the package's files ("mods\<id>\..."), for a renamed or copied map.
void read_mod_tree(const std::string& disk, const std::string& rel, std::vector<PackageFile>& files, int depth = 0) {
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((disk + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) return;
    do {
        const std::string file = f.cFileName;
        if (file == "." || file == "..") continue;
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
            if (depth < 6 && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) read_mod_tree(disk + "\\" + file, rel + "\\" + file, files, depth + 1);
        } else {
            files.push_back({rel + "\\" + file, read_file(disk + "\\" + file)});
        }
    } while (FindNextFileA(h, &f));
    FindClose(h);
}

// The folder maps\<map>\mods and all it holds, gone (an imported map over an old one).
void remove_mod_tree(const std::string& disk, int depth = 0) {
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((disk + "\\*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const std::string file = f.cFileName;
            if (file == "." || file == "..") continue;
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                if (depth < 8 && !(f.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT)) remove_mod_tree(disk + "\\" + file, depth + 1);
            } else {
                DeleteFileA((disk + "\\" + file).c_str());
            }
        } while (FindNextFileA(h, &f));
        FindClose(h);
    }
    RemoveDirectoryA(disk.c_str());
}

bool campaign_image(const std::string& image) {   // maps\lNN\lNN.vid of the game
    const std::string l = lower(image);
    return l.size() == 16 && l.compare(0, 6, "maps\\l") == 0 && std::isdigit(static_cast<unsigned char>(l[6])) &&
           std::isdigit(static_cast<unsigned char>(l[7])) && l.compare(8, 2, "\\l") == 0 && l.compare(10, 2, l.substr(6, 2)) == 0 &&
           l.compare(12, 4, ".vid") == 0;
}

}  // namespace

// ---- export ----

// Packs the map file `map` (maps\<name>\<name>.map - a game path, as the map's ground record has
// them - saved) and its folder into the zip `zip`; `mods` (when given) gets the mods it uses and those left out.
bool exchange_export(const std::string& map, const std::string& zip, std::string& error, int& files, MapModsUse* mods) {
    const std::string folder = folder_part(map), name = base_name(map).substr(0, base_name(map).find_last_of('.'));
    std::vector<Entry> entries;
    std::string map_bytes = read_file(map);
    if (map_bytes.empty()) {
        error = map + " cannot be read";
        return false;
    }
    const std::string image = map_ground_image_of(map_bytes);
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((folder + "*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) {
        error = folder + " cannot be read";
        return false;
    }
    do {
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const std::string file = f.cFileName, l = lower(file);
        if (l == "hiscores" || l == "hiscores.txt" || l == lower(base_name(map))) continue;   // the scores stay; the map below
        // a picture that is not the map's ground (left by an earlier save): not packed
        if (l.size() > 4 && l.compare(l.size() - 4, 4, ".vid") == 0 && lower(folder + file) != lower(image)) continue;
        entries.push_back({name + "/" + file, read_file(folder + file)});
    } while (FindNextFileA(h, &f));
    FindClose(h);
    // a ground image of its own kept outside the folder: packed as <name>.vid
    if (!image.empty() && !campaign_image(image) && !starts_with_ci(image, folder)) {
        const std::string picture = read_file(image);
        if (picture.empty()) {
            error = "the ground's image " + image + " cannot be read";
            return false;
        }
        entries.push_back({name + "/" + name + ".vid", picture});
        map_bytes = map_with_ground_image(map_bytes, folder + name + ".vid");
    }
    // exactly the mods it uses (mods_map_use: its objects', its scripts', what they require, a values-only mod put into
    // its folder by hand), each once from the copy the game takes (the newest version=, mods\ on a tie), as mods/<id>/...;
    // a mod of its folder nothing uses stays out of the package (and in the folder)
    const MapModsUse use = mods_map_use(map);
    for (const MapModUse& m : use.used) {
        if (m.rel.empty()) {
            patch::log("exchange: %s uses the mod %s (%s) - not found as files, not packed", map.c_str(), m.id.c_str(), m.why.c_str());
            continue;
        }
        pack_mod_tree(m.rel, name + "/mods/" + m.id, entries);
        patch::log("exchange: %s uses the mod %s (%s) - packed from %s", map.c_str(), m.id.c_str(), m.why.c_str(), m.rel.c_str());
    }
    for (const std::string& id : use.left)
        patch::log("exchange: %s - the mod %s of its folder is not used on the map - left out of the package", map.c_str(), id.c_str());
    if (mods) *mods = use;
    entries.insert(entries.begin(), {name + "/" + base_name(map), map_bytes});
    if (!write_file(zip, write_zip(entries))) {
        error = zip + " cannot be written";
        return false;
    }
    files = static_cast<int>(entries.size());
    patch::log("exchange: %s packed into %s (%d files)", map.c_str(), zip.c_str(), files);
    return true;
}

// ---- import ----

// A map's package is another player's data: the limits of the mods' zips (mods_zips.h - the zip's size, the count of
// its files, each one's and all of them unpacked) are checked on its directory before anything is unpacked.
bool exchange_read(const std::string& zip, Package& p, std::string& error) {
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (!GetFileAttributesExA(zip.c_str(), GetFileExInfoStandard, &a)) {
        error = "it cannot be read";
        return false;
    }
    if ((static_cast<unsigned long long>(a.nFileSizeHigh) << 32 | a.nFileSizeLow) > mods_zips::MAX_ZIP) {
        error = "it is larger than " + std::to_string(mods_zips::MAX_ZIP >> 20) + " MB";
        return false;
    }
    const std::string bytes = read_file(zip);
    std::vector<zipfile::Info> listed;
    if (!zipfile::list_zip(bytes, listed, error)) return false;
    unsigned long long total = 0;
    for (const zipfile::Info& i : listed) {
        if (i.size > mods_zips::MAX_FILE) {
            error = i.name + " unpacks to more than " + std::to_string(mods_zips::MAX_FILE >> 20) + " MB";
            return false;
        }
        total += i.size;
    }
    if (listed.size() > mods_zips::MAX_FILES || total > mods_zips::MAX_TOTAL) {
        error = "it holds " + std::to_string(listed.size()) + " files of " + std::to_string(total >> 20) + " MB unpacked - at most " +
                std::to_string(mods_zips::MAX_FILES) + " files and " + std::to_string(mods_zips::MAX_TOTAL >> 20) + " MB";
        return false;
    }
    std::vector<Entry> read;
    if (!read_zip(bytes, read, error)) return false;
    std::vector<PackageFile> entries;
    for (Entry& e : read) entries.push_back({std::move(e.name), std::move(e.data)});
    return exchange_read_entries(entries, zip, p, error);
}

bool exchange_read_entries(const std::vector<PackageFile>& entries, const std::string& label, Package& p, std::string& error) {
    std::string map_entry;
    for (const PackageFile& e : entries)
        if (lower(e.name).size() > 4 && lower(e.name).compare(lower(e.name).size() - 4, 4, ".map") == 0 && !mods_zips::junk(e.name) &&
            (map_entry.empty() || e.name.size() < map_entry.size()))
            map_entry = e.name;
    if (map_entry.empty()) {
        error = "there is no .map in it";
        return false;
    }
    const std::string dir = folder_part(map_entry);
    p.name = base_name(map_entry).substr(0, base_name(map_entry).size() - 4);
    int left = 0;
    for (const PackageFile& e : entries) {
        if (folder_part(e.name) == dir) {
            // the map's own files: only the kinds the game reads from a map's folder (mods_zips::map_file - the map,
            // its script, texts, lists, pictures, sounds - and its high scores), each a plain name (no device, no
            // trailing dot or space): a program, a library, a link a package carries stays out
            const std::string base = base_name(e.name);
            const bool data = mods_zips::map_file(base) || lower(base) == "hiscores";
            if (data && mods_zips::name_part(base) == mods_zips::Name::Fine && safe_part(base)) p.files.push_back({base, e.data});
            else ++left;
        } else if (starts_with_ci(e.name, dir + "mods/") && e.name.back() != '/' && e.name.back() != '\\') {
            const std::string path = mod_file_path(e.name.substr(dir.size()));   // a mod it brings along: data only
            if (!path.empty()) p.files.push_back({path, e.data});
            else ++left;
        }
    }
    if (left) patch::log("exchange: %s - %d files left out (not a map's or a mod's data file, or a name that is not safe)", label.c_str(), left);
    for (const PackageFile& e : p.files) {
        if (lower(e.name) == lower(p.name + ".map")) p.ground = map_ground_image_of(e.data);
        if (lower(e.name) == lower(p.name + ".lgc")) {
            const size_t at = e.data.find("// title:");
            if (at != std::string::npos) {
                const size_t eol = e.data.find_first_of("\r\n", at);
                p.title = e.data.substr(at + 9, eol == std::string::npos ? std::string::npos : eol - at - 9);
                p.title.erase(0, p.title.find_first_not_of(' '));
                while (!p.title.empty() && p.title.back() == ' ') p.title.pop_back();
            }
        }
    }
    if (p.title.empty())
        for (char c : p.name) p.title += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const bool own = !p.ground.empty() && !campaign_image(p.ground);
    if (own && !starts_with_ci(p.ground, "maps\\" + p.name + "\\")) {
        error = "its ground image " + p.ground + " is not in it";
        return false;
    }
    if (own) {
        bool found = false;
        for (const PackageFile& e : p.files) found |= lower(e.name) == lower(base_name(p.ground));
        if (!found) {
            error = "its ground image " + base_name(p.ground) + " is not in it";
            return false;
        }
    }
    return true;
}

// The package's files as maps\<name>\ holds them: the files that carry the package's name (<old>.map,
// .lgc, .vid) renamed, the folder in the paths of the script, the lists and the texts (maps\<old>\ ->
// maps\<name>\, either spelling of the backslash) and the map's ground record pointing into the
// new folder when its picture is one of the package's files (a ground kept elsewhere - a campaign
// terrain, another map's picture - stays where it is).
std::vector<PackageFile> exchange_renamed(const Package& p, const std::string& name) {
    const std::string folder = "maps\\" + name + "\\";
    const std::string old_single = "maps\\" + p.name + "\\", old_double = "maps\\\\" + p.name + "\\\\";
    const std::string new_single = folder, new_double = "maps\\\\" + name + "\\\\";
    bool own_ground = false;
    for (const PackageFile& e : p.files) own_ground |= !p.ground.empty() && lower(e.name) == lower(base_name(p.ground));
    std::vector<PackageFile> out;
    for (const PackageFile& e : p.files) {
        if (starts_with_ci(e.name, "mods\\")) {   // a mod it brings along: its own, as it is
            out.push_back(e);
            continue;
        }
        std::string file = e.name;
        if (starts_with_ci(file, p.name + ".")) file = name + file.substr(p.name.size());
        std::string data = e.data;
        const std::string ext = lower(file.substr(file.find_last_of('.') == std::string::npos ? file.size() : file.find_last_of('.')));
        if (lower(name) != lower(p.name) && (ext == ".lgc" || ext == ".lst" || ext == ".txt")) {
            // the folder in the paths, then the files that carry the name (<old>.map ...)
            data = replace_ci(replace_ci(data, old_double, new_double), old_single, new_single);
            data = replace_ci(data, new_double + p.name + ".", new_double + name + ".");
            data = replace_ci(data, new_single + p.name + ".", new_single + name + ".");
        }
        if (lower(file) == lower(name + ".lgc") && custom_map_named(name))
            data = custom_map_retitled(data, name);   // one name: the title and the briefing's header are the map's name
        if (ext == ".map" && own_ground && !campaign_image(p.ground))
            data = map_with_ground_image(data, folder + (starts_with_ci(base_name(p.ground), p.name + ".")
                                                             ? name + base_name(p.ground).substr(p.name.size())
                                                             : base_name(p.ground)));
        out.push_back({file, data});
    }
    return out;
}

// Writes a package into maps\<name>\ (`overwrite`: the files of an old map there go first), the
// names and paths renamed from the package's name. Returns the map's path, empty with `error`.
std::string exchange_install(const Package& p, const std::string& name, bool overwrite, std::string& error) {
    const std::string folder = "maps\\" + name + "\\";
    if (overwrite) {   // the old map's files and the mods it brought along (no other subfolder of it)
        WIN32_FIND_DATAA f;
        HANDLE h = FindFirstFileA((folder + "*").c_str(), &f);
        if (h != INVALID_HANDLE_VALUE) {
            do
                if (!(f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) DeleteFileA((folder + f.cFileName).c_str());
            while (FindNextFileA(h, &f));
            FindClose(h);
        }
        remove_mod_tree(folder + "mods");
    }
    CreateDirectoryA(folder.c_str(), nullptr);
    std::string map;
    for (const PackageFile& e : exchange_renamed(p, name)) {
        if (lower(e.name) == lower(name + ".map")) map = folder + e.name;
        if (!exchange_write(folder, e)) {
            error = folder + e.name + " cannot be written";
            return "";
        }
    }
    patch::log("exchange: %s (%s) unpacked into %s, %u files", p.name.c_str(), p.title.c_str(), folder.c_str(),
               static_cast<unsigned>(p.files.size()));
    return map;
}

// Every file of the folder `folder` (a game path, maps\<folder>) as a package whose files and paths
// carry the name `name` - a map folder copied or renamed by hand (custom_maps.cpp), or one renamed in
// the editor. The high scores come along: they are the map's on this install.
bool exchange_read_folder(const std::string& folder, const std::string& name, Package& p, std::string& error) {
    p = Package();
    p.name = name;
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((folder + "\\*").c_str(), &f);
    if (h == INVALID_HANDLE_VALUE) {
        error = folder + " cannot be read";
        return false;
    }
    do {
        if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) continue;
        const std::string path = folder + "\\" + f.cFileName;
        std::string data = read_file(path);
        if (data.empty() && (f.nFileSizeLow || f.nFileSizeHigh)) {
            FindClose(h);
            error = path + " cannot be read";
            return false;
        }
        if (lower(f.cFileName) == lower(name + ".map")) p.ground = map_ground_image_of(data);
        p.files.push_back({f.cFileName, data});
    } while (FindNextFileA(h, &f));
    FindClose(h);
    read_mod_tree(folder + "\\mods", "mods", p.files);   // the mods it brings along go with it
    return true;
}

bool exchange_write(const std::string& folder, const PackageFile& f) {
    std::string dir = folder;
    if (!dir.empty() && dir.back() != '\\') dir += '\\';
    if (starts_with_ci(f.name, "mods\\")) {   // a mod's file: its folders first, every part a plain name
        size_t at = 0;
        for (size_t slash = f.name.find('\\'); slash != std::string::npos; slash = f.name.find('\\', at)) {
            const std::string part = f.name.substr(at, slash - at);
            if (!safe_part(part)) return false;
            CreateDirectoryA((dir + f.name.substr(0, slash)).c_str(), nullptr);
            at = slash + 1;
        }
        if (!safe_part(f.name.substr(at))) return false;
    } else if (f.name.find_first_of("/\\:") != std::string::npos || !safe_part(f.name)) {
        return false;   // a plain name only: no folder, drive, device or name Windows would change
    }
    return write_file(dir + f.name, f.data);
}

bool exchange_campaign_ground(const Package& p) { return p.ground.empty() || campaign_image(p.ground); }

std::string exchange_import_name(const std::string& package_name) {
    std::string name = package_name;
    if (!map_name_problem(name).empty()) {
        name.clear();
        for (char c : package_name)
            if (c >= 32 && c < 127 && !std::strchr("\\/:*?\"<>|", c)) name += c;
        while (!name.empty() && (name.back() == ' ' || name.back() == '.')) name.pop_back();
        while (!name.empty() && name.front() == ' ') name.erase(0, 1);
        name = name.substr(0, 60);
        if (!map_name_problem(name).empty() && map_name_problem(name + "_2").empty()) name += "_2";   // a game folder's name
        if (!map_name_problem(name).empty()) name = "imported";
    }
    return name;
}

// ---- a map of a zip lying in mods\ or maps\ as the game starts (mods_zips.h) ----

namespace {

bool is_folder(const std::string& path) {
    const DWORD a = GetFileAttributesA(path.c_str());
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

// A folder of the game's own making (maps\.zips\.unpacking) and all in it, gone.
void remove_own_tree(const std::string& dir, int depth = 0) {
    if (depth > 16) return;
    WIN32_FIND_DATAA f;
    HANDLE h = FindFirstFileA((dir + "\\*").c_str(), &f);
    if (h != INVALID_HANDLE_VALUE) {
        do {
            const std::string n = f.cFileName, path = dir + "\\" + n;
            if (n == "." || n == "..") continue;
            if (f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
                remove_own_tree(path, depth + 1);
            } else {
                SetFileAttributesA(path.c_str(), FILE_ATTRIBUTE_NORMAL);
                DeleteFileA(path.c_str());
            }
        } while (FindNextFileA(h, &f));
        FindClose(h);
    }
    RemoveDirectoryA(dir.c_str());
}

}  // namespace

// The folder's name as the editor's import makes it (exchange_import_name); a folder there of the game's, or one that is
// not on the custom maps page, is never written - the next free <name>_2, _3 ... as the import does, or one that holds
// this very map already. A custom map of that name with other files is not overwritten: the zip waits (the player may
// have edited the map). Written into maps\.zips\.unpacking\<name> first, then moved into maps whole.
ZipMap exchange_take_map(const std::vector<PackageFile>& files, std::string& line) {
    std::vector<PackageFile> entries;   // as a zip names them, so exchange_read_entries takes a map's mods along
    for (const PackageFile& f : files) {
        std::string n = f.name;
        std::replace(n.begin(), n.end(), '\\', '/');
        entries.push_back({n, f.data});
    }
    Package p;
    std::string error;
    if (!exchange_read_entries(entries, "a zip's map", p, error)) {
        line = "a map not taken: " + error;
        return ZipMap::Waits;
    }
    const std::string base = exchange_import_name(p.name);
    for (int k = 1; k < 100; ++k) {
        const std::string name = k == 1 ? base : base + "_" + std::to_string(k), dir = "maps\\" + name;
        const std::vector<PackageFile> renamed = exchange_renamed(p, name);
        if (GetFileAttributesA(dir.c_str()) == INVALID_FILE_ATTRIBUTES) {
            const std::string temp = "maps\\.zips\\.unpacking\\" + name;
            if (is_folder(temp)) remove_own_tree(temp);
            CreateDirectoryA("maps\\.zips", nullptr);
            CreateDirectoryA("maps\\.zips\\.unpacking", nullptr);
            bool ok = CreateDirectoryA(temp.c_str(), nullptr) != 0;
            for (const PackageFile& f : renamed) ok = ok && exchange_write(temp, f);
            ok = ok && MoveFileA(temp.c_str(), dir.c_str());
            remove_own_tree("maps\\.zips\\.unpacking");
            if (!ok) {
                line = "the map " + p.name + " not taken: " + dir + " cannot be written";
                return ZipMap::Waits;
            }
            patch::log("exchange: a zip's map %s (%s) unpacked into %s, %u files", p.name.c_str(), p.title.c_str(), dir.c_str(),
                       static_cast<unsigned>(renamed.size()));
            line = "the map " + p.name + " taken in: " + dir + (exchange_campaign_ground(p) ? ", on a campaign terrain" : ", with its own ground");
            return ZipMap::Taken;
        }
        // the same files: each as the import would write it, or - under its own name - as the zip holds it (a folder
        // unpacked by hand)
        bool same = is_folder(dir);
        for (size_t i = 0; same && i < renamed.size(); ++i) {
            const std::string there = read_file(dir + "\\" + renamed[i].name);
            same = there == renamed[i].data || (name == p.name && i < p.files.size() && there == p.files[i].data);
        }
        if (same) {
            line = "the map " + p.name + " is in " + dir + " already, the same files";
            return ZipMap::Same;
        }
        if (custom_map_exists(name) && !game_map_folder(name)) {
            line = "the map " + p.name + " not taken: " + dir + " has other files - rename or remove that folder, and the game takes the "
                   "zip in at its next start";
            return ZipMap::Waits;
        }
    }
    line = "the map " + p.name + " not taken: no free folder's name for it in maps";
    return ZipMap::Waits;
}
