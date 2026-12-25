// Where a player's map lies (docs/dev/maps-folders.md, "The tree"): the pure rules, without the game, so that
// tools/test_maps_place.cpp can try them. A map's name is its address - every path the game keeps, shows, sends and
// compares is maps\<name>\...; the folder itself lies in maps\custom_maps\<name>\ when it is there, else (a map not
// moved yet) at maps\<name>\. maps_place.cpp keeps the folders of maps\custom_maps\ in memory and hands the
// disk's calls the folder's real path (place); a path coming from the disk goes back to its name (name).
#pragma once

#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace maps_place {

constexpr const char* CUSTOM = "custom_maps";   // maps\custom_maps\<name>\: the players' maps
constexpr const char* STORY = "custom_story";   // maps\custom_story\<campaign>\: the players' campaigns

inline char low(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }
inline bool sep(char c) { return c == '\\' || c == '/'; }

// A name in the form the set keeps, as Windows compares and opens it: ASCII letters in lower case, other bytes - a
// code page's letters - as they are, and no dot or space at its end (Windows drops them: maps\cmA.\x opens
// maps\cmA\x, so it is placed as maps\cmA\x is).
inline std::string key(const std::string& name) {
    std::string k(name);
    for (char& c : k) c = low(c);
    while (!k.empty() && (k.back() == '.' || k.back() == ' ')) k.pop_back();
    return k;
}

// `s` begins with `prefix`, ASCII case ignored, a `/` taken for a `\`.
inline bool begins(const std::string& s, size_t at, const std::string& prefix) {
    if (s.size() - at < prefix.size()) return false;
    for (size_t i = 0; i < prefix.size(); ++i) {
        const char a = s[at + i], b = prefix[i];
        if (sep(b) ? !sep(a) : low(a) != low(b)) return false;
    }
    return true;
}

// The parts of maps\<name>[\<rest>] in `path`: where the path after the game folder starts (`at`: 0, 2 after `.\`,
// or past `root\` when the path is absolute and lies in the game folder `root`), where the name starts and its
// length. False for any other path, an empty name, and a path with a `.` or `..` part after `maps\` (left alone:
// a name that walks out of its folder is not a map's address).
struct Parts {
    size_t at = 0, name_at = 0, name_len = 0;
};
inline bool parts(const std::string& path, const std::string& root, Parts& p) {
    size_t at = 0;
    if (!root.empty() && begins(path, 0, root) && path.size() > root.size() && sep(path[root.size()]))
        at = root.size() + 1;
    else if (path.size() >= 2 && path[0] == '.' && sep(path[1]))
        at = 2;
    if (!begins(path, at, "maps\\")) return false;
    const size_t name_at = at + 5;
    size_t e = name_at;
    while (e < path.size() && !sep(path[e])) ++e;
    if (e == name_at) return false;
    // no `.` / `..` part from the name on
    for (size_t i = name_at; i < path.size();) {
        size_t j = i;
        while (j < path.size() && !sep(path[j])) ++j;
        const size_t n = j - i;
        if ((n == 1 && path[i] == '.') || (n == 2 && path[i] == '.' && path[i + 1] == '.')) return false;
        i = j + 1;
    }
    p.at = at;
    p.name_at = name_at;
    p.name_len = e - name_at;
    return true;
}

// The folders of maps\custom_maps\ (their keys, sorted): the names a path is sent there for. maps_place.cpp fills
// it from the disk, leaving out the game's names (a player's folder of custom_maps\ named l01 or script does not
// take the game's paths) - `reserved` below and custom_maps.cpp's game_folder. `story`: the campaigns of
// maps\custom_story\ a path maps\<campaign>\... is sent to (a campaign moved there from the old place keeps its
// maps' paths, maps\<campaign>\<map>\...); a name of both is a map's.
struct Places {
    std::vector<std::string> custom, story;
    static void sorted(std::vector<std::string>& v, const std::vector<std::string>& names) {
        v.clear();
        for (const std::string& n : names) v.push_back(key(n));
        std::sort(v.begin(), v.end());
        v.erase(std::unique(v.begin(), v.end()), v.end());
    }
    void set_story(const std::vector<std::string>& names) { sorted(story, names); }
    bool has_story(const std::string& name) const { return std::binary_search(story.begin(), story.end(), key(name)); }
    void set(std::vector<std::string> names) {
        custom.clear();
        for (const std::string& n : names) custom.push_back(key(n));
        std::sort(custom.begin(), custom.end());
        custom.erase(std::unique(custom.begin(), custom.end()), custom.end());
    }
    void add(const std::string& name) {
        const std::string k = key(name);
        const auto it = std::lower_bound(custom.begin(), custom.end(), k);
        if (it == custom.end() || *it != k) custom.insert(it, k);
    }
    void drop(const std::string& name) {
        const std::string k = key(name);
        const auto it = std::lower_bound(custom.begin(), custom.end(), k);
        if (it != custom.end() && *it == k) custom.erase(it);
    }
    bool has(const std::string& name) const { return std::binary_search(custom.begin(), custom.end(), key(name)); }
};

// Names that are never a player's map, whatever lies in custom_maps\: the folder itself, the campaigns' folder and
// the other folders of maps\ the game keeps for itself (the rest of the game's folders - the missions,
// the match maps, the scratch - custom_maps.cpp's game_folder judges, with the disk).
inline bool reserved(const std::string& name) {
    const std::string k = key(name);
    return k == CUSTOM || k == "custom_story" || k == "editor_help" || k == ".zips";
}

// One of the game's 20 missions' folders: l01 ... l20, any case (custom_maps.cpp's mission_folder: the one rule).
inline bool mission(const std::string& name) {
    if (name.size() != 3 || low(name[0]) != 'l' || name[1] < '0' || name[1] > '9' || name[2] < '0' || name[2] > '9')
        return false;
    const int n = (name[1] - '0') * 10 + (name[2] - '0');
    return n >= 1 && n <= 20;
}

// The maps of the release that every update writes again: the template and the try-out map SANDBOX - the one list
// (custom_maps.cpp custom_map_release_folder, editor.cpp release_map): the editor saves them only under a new name,
// the custom maps page neither renames nor deletes them.
inline bool release_name(const std::string& name) {
    const std::string k = key(name);
    return k == "template" || k == "sandbox";
}

// The maps of the release that Setup installs into maps\custom_maps\<name>\ (changes.md 665; up to v0.2.15-beta.4 at
// maps\<name>\): the try-out map SANDBOX and the two match maps, their folders written in capitals (any case is the
// same name here). Their paths are maps\<name>\... as any map's, placed where the folder lies; build.py SHIPPED_CUSTOM
// is the same list.
inline bool shipped_custom(const std::string& name) {
    const std::string k = key(name);
    return k == "sandbox" || k == "permafrost" || k == "cliffwood";
}

// The game's own folders of maps\ by their names alone: the missions, the scripts, the ending, the editor's template,
// the editor's scratch (_new..., _run, _run2 ...). A folder of custom_maps\ of such a name never takes the game's
// paths (maps_place.cpp also keeps out a name whose old place holds a folder marked as the game's). The maps of the
// release in custom_maps\ (shipped_custom) are not among them: their folders lie there.
inline bool game_name(const std::string& name) {
    const std::string k = key(name);
    if (mission(k) || reserved(k) || k == "template" || k == "script" || k == "outro" || k.compare(0, 4, "_new") == 0)
        return true;
    if (k.compare(0, 4, "_run") != 0) return false;
    for (size_t i = 4; i < k.size(); ++i)
        if (k[i] < '0' || k[i] > '9') return false;
    return true;
}

// The path the disk is given for `path`: maps\<name>\<rest> becomes maps\custom_maps\<name>\<rest> when <name> is
// one of `places` (the path's own spelling kept, `.\` or `root\` in front kept); any other path as it is. A path
// naming maps\custom_maps\... already is left as it is.
inline std::string place(const std::string& path, const Places& places, const std::string& root = "") {
    Parts p;
    if (!parts(path, root, p)) return path;
    const std::string name = path.substr(p.name_at, p.name_len);
    if (game_name(name)) return path;
    if (places.has(name)) return path.substr(0, p.name_at) + CUSTOM + "\\" + path.substr(p.name_at);
    if (places.has_story(name)) return path.substr(0, p.name_at) + STORY + "\\" + path.substr(p.name_at);
    return path;
}

// What the move does with a folder directly in maps\ (docs/dev/maps-folders.md "The move at the update"), from a
// look at it: its name (its letters outside ASCII as any byte - no game's name has them), whether it holds
// <name>.map, how many .map files it holds, and the marks campaign.ini, editor_new.txt (the editor's scratch),
// pvp_only.txt (a match map without enemies). A link (a junction) is never moved.
enum class Move { Stays, Map, Campaign };
struct FolderLook {
    std::string name;
    bool own_map = false, campaign = false, scratch = false, pvp = false, link = false;
    int maps = 0;
};
inline Move what_moves(const FolderLook& f) {
    // a match map without enemies (pvp_only.txt) moves as any map since the game's own match maps lie in custom_maps\
    // too (changes.md 665): its bytes stay, so its hashes in a match are the same at either place
    if (f.name.empty() || game_name(f.name) || f.scratch || f.link) return Move::Stays;
    if (f.campaign) return Move::Campaign;
    if (f.own_map || f.maps == 1) return Move::Map;   // a map, or one renamed by hand (its one .map)
    return Move::Stays;                               // not a map: left where it is
}

// Why a folder of the player's stays where it is (said in logs\\maps-moved.txt, so "where is my map" has an answer
// there); "" for one that moves and for the game's own folders (nothing to say about those).
inline std::string stays_why(const FolderLook& f) {
    if (what_moves(f) != Move::Stays || f.name.empty() || game_name(f.name)) return "";
    if (f.link) return "a link (junction) - never moved; it plays from where it is";
    if (f.scratch) return "the editor's unsaved map (editor_new.txt) - saved under a name it goes to custom_maps";
    if (f.maps == 0) return "no .map in it - not a map";
    return std::to_string(f.maps) + " .map files, none named after the folder - not moved, since which one is the map "
           "is not known; rename that one to " + f.name + ".map and it moves";
}

// `path` names a folder directly in maps\ - maps\<name> or maps\<name>\, nothing after it - of a name a player's map
// may have (not a game's name): its name in `name`. A new such folder (made, or moved in, where neither place has
// it) is a new map's, and is made in custom_maps\ (maps_place.cpp).
inline bool folder_only(const std::string& path, std::string& name, const std::string& root = "") {
    Parts p;
    if (!parts(path, root, p)) return false;
    const size_t after = p.name_at + p.name_len;
    if (after < path.size() && !(after + 1 == path.size() && sep(path[after]))) return false;
    name = path.substr(p.name_at, p.name_len);
    return !game_name(name);
}

// The other way: a path from the disk (a file dialog, a scan) maps\custom_maps\<name>\<rest> is the name's path
// maps\<name>\<rest>; any other path as it is.
inline std::string name(const std::string& path, const std::string& root = "") {
    Parts p;
    if (!parts(path, root, p)) return path;
    if (key(path.substr(p.name_at, p.name_len)) != CUSTOM) return path;
    const size_t after = p.name_at + p.name_len;   // the separator after custom_maps, or the end
    if (after >= path.size() || after + 1 >= path.size()) return path;   // custom_maps\ itself: no map's name
    const std::string rest = path.substr(after + 1);
    size_t e = 0;
    while (e < rest.size() && !sep(rest[e])) ++e;
    if (e == 0 || game_name(rest.substr(0, e))) return path;   // custom_maps\l01\ is no name of a map
    return path.substr(0, p.name_at) + rest;
}

}  // namespace maps_place
