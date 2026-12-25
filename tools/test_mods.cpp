// The host side of tools/test_mods.py: src/LocoFix/mods_merge.h alone, on files.
//
//     test_mods.exe <objects.res> <mods folder> <output objects.res> [<numbers.tsv in> <numbers.tsv out>] [--maps <maps folder>]
//                   [--version <OpenLocoland's version>]
//
// With --maps, the mods the maps of that folder bring along too (mods_merge.h mod_sources), and a "note: ..." line for
// each copy of a mod left out. After the "added" lines, the palette rows and the names of the mods' JSON things:
// "palette <folder>: <type> '<group>' <army>", "name <folder>: <type> <language> <name>".
// Prints the report, one "<folder>: <line>" per mod folder (each followed by its lines of the sizes taken from its types'
// pictures, "<folder>:<type>: sizes ..."), then "added <folder>: <name>=<number> ..." for each mod
// applied in the order applied; writes the output only when a mod was applied, and the number table when asked.
// Exit code 2 when objects.res cannot be read.
#include "../src/LocoFix/mod_scripts.h"
#include "../src/LocoFix/mods_merge.h"
#include "../src/LocoFix/mods_zips.h"

#include <cstdio>

// test_mods.exe --map-mods <mods folder> <maps folder> <map>: the mods the map uses (mods_merge.h map_mods), a line
// "use <id> <the copy's folder as a game path, - when none> <why>" each, then "left <id>" for each of its own left out.
int map_mods_main(char** argv) {
    std::vector<std::string> notes;
    const auto sources = mods_merge::mod_sources(argv[2], argv[3], notes);
    const mods_merge::MapMods m = mods_merge::map_mods(std::string(argv[3]) + "\\" + argv[4], argv[4], sources);
    for (const auto& u : m.used) std::printf("use %s %s %s\n", u.id.c_str(), u.found ? u.source.rel.c_str() : "-", u.why.c_str());
    for (const std::string& id : m.left) std::printf("left %s\n", id.c_str());
    return 0;
}

// test_mods.exe --scripts <objects.res> <mods folder>: the mods applied, then their scripts read and renamed
// (mod_scripts.h prepare_all), each as "script <id>: ..." lines and its files' renamed text, then the level file of
// every mod whose script is ready (tools/test_mods.py prints the same from res_tool.py).
int scripts_main(char** argv) {
    std::string data, why;
    mods_merge::Res res;
    if (!mods_merge::read_file(argv[2], data) || !mods_merge::read_res(data, res, why)) return 2;
    std::vector<std::pair<std::string, int>> numbers;
    std::vector<std::string> order, notes;
    const auto sources = mods_merge::mod_sources(argv[3], "", notes);
    const auto results = mods_merge::apply_mods(res, sources, numbers, &order);
    std::vector<mod_scripts::ModIn> in;
    for (const std::string& id : order)
        for (const auto& r : results)
            if (r.folder == id) {
                std::vector<std::string> types;
                for (const auto& [name, n] : r.objects) types.push_back(name);
                in.push_back(mod_scripts::mod_in(id, std::string(argv[3]) + "\\" + id, types));
            }
    const std::vector<mod_scripts::Prepared> prepared = mod_scripts::prepare_all(in);
    std::vector<const mod_scripts::Prepared*> joined;
    for (const auto& p : prepared) {
        const auto list = [](const std::vector<std::string>& v) {
            std::string t;
            for (const std::string& s : v) t += (t.empty() ? "" : ", ") + s;
            return t;
        };
        std::printf("script %s: %s\n", p.id.c_str(), p.ok ? "ready" : !p.error.empty() ? ("left out - " + p.error).c_str() : "none");
        if (!p.globals.empty()) std::printf("  globals: %s\n", list(p.globals).c_str());
        if (!p.needs.empty()) std::printf("  needs: %s\n", list(p.needs).c_str());
        if (p.map_init || p.map_loop) std::printf("  entries:%s%s\n", p.map_init ? " MapInit" : "", p.map_loop ? " MapLoop" : "");
        for (const std::string& n : p.notes) std::printf("  note: %s\n", n.c_str());
        if (!p.ok) continue;
        joined.push_back(&p);
        for (const auto& f : p.files) {
            std::printf("  file %s:\n", f.name.c_str());
            size_t a = 0;
            while (a < f.text.size()) {
                size_t b = f.text.find('\n', a);
                if (b == std::string::npos) b = f.text.size();
                std::string line = f.text.substr(a, b - a);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                std::printf("  | %s\n", line.c_str());
                a = b + 1;
            }
        }
    }
    std::string level = mod_scripts::level_text("maps\\test\\test.map", order, joined, 229);
    level.erase(std::remove(level.begin(), level.end(), '\r'), level.end());   // stdout makes its own line ends
    std::printf("level:\n%s", level.c_str());
    return 0;
}

// test_mods.exe --level <objects.res> <mods folder> <maps folder> <map>: the file the level of maps\<map>\<map>.map
// gets in place of maps\script\mods.lgc (mod_scripts.h level_mods, level_text), or "no mods' scripts".
int level_main(char** argv) {
    std::string data, why;
    mods_merge::Res res;
    if (!mods_merge::read_file(argv[2], data) || !mods_merge::read_res(data, res, why)) return 2;
    std::vector<std::pair<std::string, int>> numbers;
    std::vector<std::string> order, notes;
    const auto sources = mods_merge::mod_sources(argv[3], argv[4], notes);
    const auto results = mods_merge::apply_mods(res, sources, numbers, &order);
    std::vector<mod_scripts::ModIn> in;
    for (const std::string& id : order)
        for (const auto& r : results)
            if (r.folder == id) {
                std::vector<std::string> types;
                for (const auto& [name, n] : r.objects) types.push_back(name);
                for (const auto& s : sources)
                    if (s.id == id) in.push_back(mod_scripts::mod_in(id, s.path, types));
            }
    const std::vector<mod_scripts::Prepared> prepared = mod_scripts::prepare_all(in);
    const std::string map = argv[5];
    const mods_merge::MapMods used = mods_merge::map_mods(std::string(argv[4]) + "\\" + map, map, sources);
    std::vector<std::string> ids, in_use;
    for (const auto& u : used.used) ids.push_back(u.id);
    // a level of play (mods_scripts.cpp: not the intro or the main menu): the "everyMap" mods join it
    const bool play = map != "menu" && map != "logo";
    const std::vector<int> joined = mod_scripts::level_mods(in, prepared, ids, in_use, play);
    if (joined.empty()) {
        std::printf("no mods' scripts\n");
        return 0;
    }
    std::vector<const mod_scripts::Prepared*> with;
    for (int k : joined) with.push_back(&prepared[k]);
    std::string level = mod_scripts::level_text("maps\\" + map + "\\" + map + ".map", in_use, with, 229);
    level.erase(std::remove(level.begin(), level.end(), '\r'), level.end());
    std::printf("%s", level.c_str());
    return 0;
}

// test_mods.exe --plain-numbers <script>: the plain mods' numbers where a type's number goes (mods_merge.h
// plain_type_numbers), a line "<line> <number> | <source>" each.
int plain_numbers_main(char** argv) {
    std::string data;
    if (!mods_merge::read_file(argv[2], data)) return 2;
    for (const auto& p : mods_merge::plain_type_numbers(data)) std::printf("%d %d | %s\n", p.line, p.number, p.source.c_str());
    return 0;
}

// test_mods.exe --name-plain <script> <map's .mods> <numbers now>: the script's plain numbers that the .mods names written
// by name (mods_merge.h name_plain_numbers), the script written back in place as the editor's save does (mods.cpp
// mods_name_plain, mods_merge.h replace_file: "not written <error>" when it could not be) when one was; <numbers now> is written as a .mods ("number<tab>mod:name"), a line for each name in
// use (others: -1). Prints
// "named <line> <number> <id> <written>" and "left <line> <number>" a line each.
int name_plain_main(char** argv) {
    std::string data, table, now_text;
    if (!mods_merge::read_file(argv[2], data) || !mods_merge::read_file(argv[3], table) || !mods_merge::read_file(argv[4], now_text))
        return 2;
    std::map<std::string, int> now;
    for (const auto& [number, id] : mods_merge::map_table(now_text)) now[id] = number;
    const auto number_now = [&](const std::string& id) {
        const auto it = now.find(id);
        return it == now.end() ? -1 : it->second;
    };
    std::vector<mods_merge::NamedPlain> named;
    std::vector<mods_merge::PlainNumber> left;
    const std::string out = mods_merge::name_plain_numbers(data, mods_merge::map_table(table), number_now, &named, &left);
    unsigned long error = 0;
    if (!named.empty() && !mods_merge::replace_file(argv[2], out, error)) std::printf("not written %lu\n", error);
    for (const auto& n : named) std::printf("named %d %d %s %d\n", n.line, n.number, n.id.c_str(), n.now);
    for (const auto& p : left) std::printf("left %d %d\n", p.line, p.number);
    return 0;
}

// test_mods.exe --zips <game folder>: the zips of its mods\ and maps\ taken in (mods_zips.h take), a map by a plain copy into
// maps\<name>\ (the game's taker is the editor's import, editor_exchange.cpp, tried in the test rig): the log's lines,
// then "not taken <n>" (tools/test_mods.py does the same with tools/mods_zips.py).
int zips_main(char** argv) {
    std::string game = argv[2];
    if (game.back() != '\\') game += '\\';
    const auto copy_map = [&](const mods_zips::Thing& t, std::string& line) {
        const std::string dir = game + "maps\\" + t.id;
        if (!mods_zips::exists(dir)) {
            for (const zipfile::Entry& e : t.data)
                if (!mods_zips::write_whole(dir + "\\" + e.name, e.data)) {
                    line = "the map " + t.id + " not taken: maps\\" + t.id + " cannot be written";
                    return mods_zips::Outcome::Waits;
                }
            line = "the map " + t.id + " taken in: maps\\" + t.id;
            return mods_zips::Outcome::Taken;
        }
        bool same = true;
        for (const zipfile::Entry& e : t.data) {
            std::string there;
            same = same && mods_merge::read_file(dir + "\\" + e.name, there) && there == e.data;
        }
        line = same ? "the map " + t.id + " is in maps\\" + t.id + " already, the same files"
                    : "the map " + t.id + " not taken: maps\\" + t.id + " has other files";
        return same ? mods_zips::Outcome::Same : mods_zips::Outcome::Waits;
    };
    const mods_zips::Result r = mods_zips::take(game, copy_map);
    for (const std::string& line : r.lines) std::printf("%s\n", line.c_str());
    std::printf("not taken %u\n", static_cast<unsigned>(r.not_taken));
    if (r.moves_retried) std::fprintf(stderr, "moves retried %u\n", static_cast<unsigned>(r.moves_retried));   // 629, not in the compared lines
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--plain-numbers") return plain_numbers_main(argv);
    if (argc == 5 && std::string(argv[1]) == "--name-plain") return name_plain_main(argv);
    if (argc == 3 && std::string(argv[1]) == "--zips") return zips_main(argv);
    if (argc == 4 && std::string(argv[1]) == "--scripts") return scripts_main(argv);
    if (argc == 6 && std::string(argv[1]) == "--level") return level_main(argv);
    if (argc == 5 && std::string(argv[1]) == "--map-mods") return map_mods_main(argv);
    std::string maps, version;
    for (bool more = true; more;) {   // --maps <folder>, --version <OpenLocoland's version a mod.json may ask for>, at the end
        more = false;
        if (argc >= 6 && std::string(argv[argc - 2]) == "--maps") {
            maps = argv[argc - 1];
            argc -= 2;
            more = true;
        } else if (argc >= 6 && std::string(argv[argc - 2]) == "--version") {
            version = argv[argc - 1];
            argc -= 2;
            more = true;
        }
    }
    if (argc != 4 && argc != 6) {
        std::fprintf(stderr, "usage: test_mods <objects.res> <mods folder> <output> [<numbers in> <numbers out>]\n");
        return 2;
    }
    std::string data, why;
    mods_merge::Res res;
    if (!mods_merge::read_file(argv[1], data) || !mods_merge::read_res(data, res, why)) {
        std::fprintf(stderr, "objects.res: %s\n", why.c_str());
        return 2;
    }
    std::vector<std::pair<std::string, int>> numbers;
    if (argc == 6) numbers = mods_merge::read_numbers(argv[4]);
    std::vector<std::string> order;
    std::vector<std::string> notes;
    const std::vector<mods_merge::ModSource> sources = mods_merge::mod_sources(argv[2], maps, notes);
    const std::string res_path = argv[1];   // the game's own pictures are beside its objects.res
    const size_t slash = res_path.find_last_of("\\/");
    const std::string game = slash == std::string::npos ? "." : res_path.substr(0, slash);
    std::vector<int> game_objects;   // 606: the game's own types, before the mods' are added
    for (const mods_merge::Object& ob : res.objects) game_objects.push_back(ob.nvid);
    const std::vector<mods_merge::ModResult> results = mods_merge::apply_mods(res, sources, numbers, &order, game, version);
    for (const auto& r : results) {
        std::printf("%s: %s\n", r.folder.c_str(), r.line.c_str());
        for (const std::string& note : r.notes) std::printf("%s\n", note.c_str());
    }
    for (const std::string& n : notes) std::printf("note: %s\n", n.c_str());
    for (const std::string& folder : order)
        for (const auto& r : results)
            if (r.folder == folder) {
                std::printf("added %s:", r.folder.c_str());
                for (const auto& [name, n] : r.objects) std::printf(" %s=%d", name.c_str(), n);
                std::printf("\n");
            }
    {   // 606: the mods in use numbered as a fresh merge numbers them
        std::string off;
        const bool plain = mods_merge::plain_numbering(results, order, game_objects, &off);
        std::printf("numbering %s%s\n", plain ? "plain" : "not plain: ", off.c_str());
    }
    for (const std::string& folder : order)   // the JSON things' palette rows and names
        for (const auto& r : results)
            if (r.folder == folder) {
                for (const auto& p : r.palette) std::printf("palette %s: %s '%s' %d\n", folder.c_str(), p.id.c_str(), p.group.c_str(), p.army);
                for (const auto& n : r.names) std::printf("name %s: %s %s %s\n", folder.c_str(), n.id.c_str(), n.lang.c_str(), n.text.c_str());
            }
    for (const mods_merge::Object& ob : res.objects)   // each new type's countsAs (578), by its number
        if (ob.nvid >= mods_merge::POOL_FIRST)
            if (const int as = mods_merge::counts_as_of(ob)) std::printf("counts %d %d\n", ob.nvid, as);
    std::map<int, std::string> damage;   // each type's damageVs (587), by its number
    for (const mods_merge::Object& ob : res.objects) {
        const auto v = ob.own.find("damageVs");
        if (v != ob.own.end() && !v->second.empty()) damage[ob.nvid] = mods_merge::damage_vs_text(v->second);
    }
    for (const auto& [nvid, text] : damage) std::printf("damage %d %s\n", nvid, text.c_str());
    std::map<int, std::string> colour;   // each type's colour (591), by its number
    for (const mods_merge::Object& ob : res.objects) {
        const auto v = ob.own.find("colour");
        if (v != ob.own.end() && !v->second.empty()) colour[ob.nvid] = mods_merge::colour_text(v->second);
    }
    for (const auto& [nvid, text] : colour) std::printf("colour %d %s\n", nvid, text.c_str());
    if (!order.empty()) {
        const std::string out = mods_merge::write_res(res);
        FILE* f = std::fopen(argv[3], "wb");
        if (!f) return 2;
        std::fwrite(out.data(), 1, out.size(), f);
        std::fclose(f);
    }
    if (argc == 6) {
        const std::string text = mods_merge::numbers_text(numbers);
        FILE* f = std::fopen(argv[5], "wb");
        if (!f) return 2;
        std::fwrite(text.data(), 1, text.size(), f);
        std::fclose(f);
    }
    return 0;
}
