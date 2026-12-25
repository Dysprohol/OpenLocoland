// Tests of where a player's map lies (src/LocoFix/maps_place.h); built and run by tools/test_maps_place.py.
#include "../src/LocoFix/maps_place.h"
#include "../src/LocoFix/pages.h"

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

using namespace maps_place;

static int g_failed = 0, g_checks = 0;
#define CHECK(c)                                             \
    do {                                                     \
        ++g_checks;                                          \
        if (!(c)) {                                          \
            ++g_failed;                                      \
            std::printf("FAIL line %d: %s\n", __LINE__, #c); \
        }                                                    \
    } while (0)
#define SAME(a, b)                                                                                        \
    do {                                                                                                  \
        ++g_checks;                                                                                       \
        const std::string x_ = (a), y_ = (b);                                                             \
        if (x_ != y_) {                                                                                   \
            ++g_failed;                                                                                   \
            std::printf("FAIL line %d: %s\n  got  %s\n  want %s\n", __LINE__, #a, x_.c_str(), y_.c_str()); \
        }                                                                                                 \
    } while (0)

static void places() {
    Places p;
    p.set({"MyMap", "zulu", "l21", "Mapa\xe8"});   // a name of a code page's letter (cp1250 c with caron)
    CHECK(p.has("mymap") && p.has("MYMAP") && p.has("Zulu") && p.has("l21"));
    CHECK(p.has("Mapa\xe8") && !p.has("Mapa\xc8"));   // ASCII case only: the code page's letters as they are
    CHECK(!p.has("alpha"));
    p.add("Alpha");
    p.add("alpha");   // once
    CHECK(p.has("ALPHA") && p.custom.size() == 5);
    p.drop("ALPHA");
    CHECK(!p.has("alpha") && p.custom.size() == 4);
    p.drop("nothing");
    CHECK(p.custom.size() == 4);
    p.set({"a", "A", "b"});
    CHECK(p.custom.size() == 2);
}

static void placing() {
    Places p;
    p.set({"MyMap", "l21", "Mapa\xe8", "custom_story", "custom_maps"});
    // a map of custom_maps\: its paths go there, their spelling kept
    SAME(place("maps\\MyMap\\MyMap.map", p), "maps\\custom_maps\\MyMap\\MyMap.map");
    SAME(place("MAPS\\mymap\\mymap.lgc", p), "MAPS\\custom_maps\\mymap\\mymap.lgc");
    SAME(place("maps/mymap/x.vid", p), "maps/custom_maps\\mymap/x.vid");
    SAME(place("maps\\mymap\\sub\\deep.wav", p), "maps\\custom_maps\\mymap\\sub\\deep.wav");
    SAME(place("maps\\mymap", p), "maps\\custom_maps\\mymap");     // the folder itself
    SAME(place("maps\\mymap\\", p), "maps\\custom_maps\\mymap\\");
    SAME(place("maps\\mymap\\*", p), "maps\\custom_maps\\mymap\\*");   // its listing
    SAME(place(".\\maps\\mymap\\mymap.map", p), ".\\maps\\custom_maps\\mymap\\mymap.map");
    SAME(place("maps\\l21\\l21.map", p), "maps\\custom_maps\\l21\\l21.map");
    SAME(place("maps\\Mapa\xe8\\Mapa\xe8.map", p), "maps\\custom_maps\\Mapa\xe8\\Mapa\xe8.map");
    // an absolute path in the game folder; one elsewhere is left
    const std::string root = "C:\\Games\\OpenLocoland";
    SAME(place("c:\\games\\openlocoland\\maps\\mymap\\mymap.map", p, root),
         "c:\\games\\openlocoland\\maps\\custom_maps\\mymap\\mymap.map");
    SAME(place("D:\\other\\maps\\mymap\\mymap.map", p, root), "D:\\other\\maps\\mymap\\mymap.map");
    SAME(place("C:\\Games\\OpenLocolandX\\maps\\mymap\\a", p, root), "C:\\Games\\OpenLocolandX\\maps\\mymap\\a");
    // a map not in custom_maps\ (not moved yet), the game's and everything else: as they are
    SAME(place("maps\\other\\other.map", p), "maps\\other\\other.map");
    SAME(place("maps\\l01\\l01.map", p), "maps\\l01\\l01.map");
    SAME(place("maps\\mymapx\\a.map", p), "maps\\mymapx\\a.map");     // the whole name, not its start
    SAME(place("maps\\pvp.lst", p), "maps\\pvp.lst");                 // a file of maps\ is no folder of custom_maps
    SAME(place("maps\\custom.lst", p), "maps\\custom.lst");
    SAME(place("maps\\", p), "maps\\");
    SAME(place("maps", p), "maps");
    SAME(place("mapsx\\mymap\\a", p), "mapsx\\mymap\\a");
    SAME(place("lang\\pl\\maps\\mymap\\a", p), "lang\\pl\\maps\\mymap\\a");
    SAME(place("logs\\LocoFix.log", p), "logs\\LocoFix.log");
    SAME(place("", p), "");
    // reserved names never go anywhere, whatever custom_maps\ holds
    SAME(place("maps\\custom_maps\\mymap\\mymap.map", p), "maps\\custom_maps\\mymap\\mymap.map");   // already there
    SAME(place("maps\\custom_story\\c\\campaign.ini", p), "maps\\custom_story\\c\\campaign.ini");
    // `.` and `..`: left alone
    SAME(place("maps\\mymap\\..\\l01\\l01.map", p), "maps\\mymap\\..\\l01\\l01.map");
    SAME(place("maps\\mymap\\.\\a", p), "maps\\mymap\\.\\a");
    SAME(place("maps\\..\\x", p), "maps\\..\\x");
    // an empty name (two separators): left
    SAME(place("maps\\\\mymap\\a", p), "maps\\\\mymap\\a");
    // the same name twice in a path: only the first part is the map's
    SAME(place("maps\\mymap\\maps\\mymap\\a", p), "maps\\custom_maps\\mymap\\maps\\mymap\\a");
}

static void naming() {
    SAME(name("maps\\custom_maps\\MyMap\\MyMap.map"), "maps\\MyMap\\MyMap.map");
    SAME(name("MAPS\\CUSTOM_MAPS\\mymap"), "MAPS\\mymap");
    SAME(name("maps/custom_maps/mymap/a"), "maps/mymap/a");
    SAME(name(".\\maps\\custom_maps\\mymap\\a"), ".\\maps\\mymap\\a");
    SAME(name("C:\\G\\maps\\custom_maps\\mymap\\a", "c:\\g"), "C:\\G\\maps\\mymap\\a");
    SAME(name("maps\\custom_maps"), "maps\\custom_maps");          // the folder, no map in it
    SAME(name("maps\\custom_maps\\"), "maps\\custom_maps\\");
    SAME(name("maps\\custom_maps\\custom_story\\a"), "maps\\custom_maps\\custom_story\\a");
    SAME(name("maps\\custom_maps\\l01\\l01.map"), "maps\\custom_maps\\l01\\l01.map");   // not the mission's
    SAME(name("maps\\custom_maps\\new.map"), "maps\\new.map");   // a file typed into the dialog there
    SAME(name("maps\\mymap\\a"), "maps\\mymap\\a");                // the old place: its name already
    SAME(name("maps\\l01\\l01.map"), "maps\\l01\\l01.map");
    SAME(name("logs\\x"), "logs\\x");
    SAME(name("maps\\custom_maps\\..\\l01\\a"), "maps\\custom_maps\\..\\l01\\a");
    // there and back
    Places p;
    p.set({"zulu"});
    for (const char* s : {"maps\\zulu\\zulu.map", "maps\\zulu", "maps\\other\\o.map", "maps\\l05\\l05.lgc"})
        SAME(name(place(s, p)), s);
}

static void game_names() {
    for (const char* n : {"l01", "L01", "l10", "l20", "script", "SCRIPT", "outro", "template", "Template",
                          "_new", "_new3", "_NewMap", "_run", "_run2", "_RUN17", "custom_maps", "custom_story",
                          "editor_help", ".zips"})
        CHECK(game_name(n));
    // the maps of the release that lie in custom_maps\ (changes.md 665): names of custom_maps\, placed as any map's
    for (const char* n : {"l00", "l21", "l99", "l1", "l001", "lxx", "scripts", "sandbox2", "_runx", "_ru", "run", "new",
                          "mymap", "", "permafrost_v2", "SANDBOX_OLD", "sandbox", "SANDBOX", "ironford", "PERMAFROST", "Cliffwood"})
        CHECK(!game_name(n));
    // their folders are written in capitals; any case is the same name
    CHECK(shipped_custom("SANDBOX") && shipped_custom("sandbox") && shipped_custom("PERMAFROST") && shipped_custom("Cliffwood"));
    CHECK(!shipped_custom("template") && !shipped_custom("l17") && !shipped_custom("SANDBOX_OLD") && !shipped_custom(""));
    CHECK(!shipped_custom("ironford") && !shipped_custom("PERMAFROST_OLD") && !shipped_custom("rigtest"));
    // the maps of the release: one list (custom_maps.cpp custom_map_release_folder reads it)
    CHECK(release_name("Template") && release_name("SANDBOX") && release_name("sandbox") && !release_name("ironford"));
    CHECK(!release_name("PERMAFROST") && !release_name("l01") && !release_name("SANDBOX_OLD") && !release_name(""));
    CHECK(mission("l01") && mission("L20") && !mission("l00") && !mission("l21") && !mission("l0a") && !mission("m01"));
    // a folder of custom_maps\ of a game's name never takes the game's paths, even when listed
    Places p;
    p.set({"l01", "script", "template", "SANDBOX", "PERMAFROST", "_run", "mymap"});
    SAME(place("maps\\l01\\l01.map", p), "maps\\l01\\l01.map");
    SAME(place("maps\\script\\common.lgc", p), "maps\\script\\common.lgc");
    SAME(place("maps\\template\\template.map", p), "maps\\template\\template.map");
    // the maps of the release Setup installs into custom_maps\ (changes.md 665): their names' paths go there
    SAME(place("maps\\SANDBOX\\SANDBOX.map", p), "maps\\custom_maps\\SANDBOX\\SANDBOX.map");
    // a path in another case (a player's map whose ground is maps\sandbox\sandbox.vid, an old pvp.lst line): the same
    // folder, the path's own spelling kept (the disk does not tell case)
    SAME(place("maps\\sandbox\\sandbox.vid", p), "maps\\custom_maps\\sandbox\\sandbox.vid");
    SAME(place("maps\\permafrost\\permafrost.map", p), "maps\\custom_maps\\permafrost\\permafrost.map");
    SAME(place("maps\\PERMAFROST\\PERMAFROST.map", p), "maps\\custom_maps\\PERMAFROST\\PERMAFROST.map");
    SAME(name("maps\\custom_maps\\SANDBOX\\brief.txt"), "maps\\SANDBOX\\brief.txt");   // the pack's copy is keyed so
    SAME(name("maps\\custom_maps\\pvp.lst"), "maps\\pvp.lst");   // a list there: language.cpp keeps it as it is
    SAME(place("maps\\_run\\_run.map", p), "maps\\_run\\_run.map");
    SAME(place("maps\\mymap\\mymap.map", p), "maps\\custom_maps\\mymap\\mymap.map");
}

static void folders_only() {
    std::string n;
    CHECK(folder_only("maps\\MyMap", n) && n == "MyMap");
    CHECK(folder_only("maps\\MyMap\\", n) && n == "MyMap");
    CHECK(folder_only("MAPS/zulu", n) && n == "zulu");
    CHECK(folder_only("C:\\G\\maps\\zulu", n, "c:\\g") && n == "zulu");
    CHECK(folder_only("maps\\l21", n) && n == "l21");
    CHECK(!folder_only("maps\\MyMap\\mods", n));          // something inside it
    CHECK(!folder_only("maps\\MyMap\\MyMap.map", n));
    CHECK(!folder_only("maps\\l01", n));                  // the game's
    CHECK(!folder_only("maps\\_new3", n));
    CHECK(!folder_only("maps\\_run", n));
    CHECK(!folder_only("maps\\custom_maps", n));
    CHECK(!folder_only("maps\\.zips", n));
    CHECK(!folder_only("maps\\custom_story", n));
    CHECK(!folder_only("maps", n));
    CHECK(!folder_only("maps\\", n));
    CHECK(!folder_only("maps\\..", n));
    CHECK(!folder_only("mods\\x", n));
}

// The rule's edges (docs/dev/maps-folders.md "The rule"): each kind of path a file call may carry.
static void edges() {
    Places p;
    p.set({"mymap"});
    const std::string root = "C:\\G";
    // Windows drops a part's trailing dots and spaces: such a name is the map's
    SAME(place("maps\\mymap.\\a.map", p), "maps\\custom_maps\\mymap.\\a.map");
    SAME(place("maps\\mymap \\a.map", p), "maps\\custom_maps\\mymap \\a.map");
    SAME(place("maps\\mymap. .\\a.map", p), "maps\\custom_maps\\mymap. .\\a.map");
    SAME(place("maps\\l01.\\l01.map", p), "maps\\l01.\\l01.map");            // the mission, however written
    SAME(place("maps\\custom_maps.\\mymap\\a", p), "maps\\custom_maps.\\mymap\\a");
    SAME(place("maps\\ mymap\\a", p), "maps\\ mymap\\a");                    // a leading space is kept by Windows
    SAME(name("maps\\custom_maps\\mymap.\\a"), "maps\\mymap.\\a");
    // `..` before maps\ (not the game folder's own spelling): left; after it: left (above)
    SAME(place("C:\\G\\x\\..\\maps\\mymap\\a", p, root), "C:\\G\\x\\..\\maps\\mymap\\a");
    SAME(place("..\\G\\maps\\mymap\\a", p, root), "..\\G\\maps\\mymap\\a");
    // the long-path form, a drive-relative path, a device: left
    SAME(place("\\\\?\\C:\\G\\maps\\mymap\\a", p, root), "\\\\?\\C:\\G\\maps\\mymap\\a");
    SAME(place("C:maps\\mymap\\a", p, root), "C:maps\\mymap\\a");
    SAME(place("\\\\.\\maps\\mymap\\a", p, root), "\\\\.\\maps\\mymap\\a");
    // UNC: only when the game folder itself is on that share
    SAME(place("\\\\srv\\share\\maps\\mymap\\a", p, root), "\\\\srv\\share\\maps\\mymap\\a");
    SAME(place("\\\\SRV\\share\\OL\\maps\\mymap\\a", p, "\\\\srv\\share\\OL"), "\\\\SRV\\share\\OL\\maps\\custom_maps\\mymap\\a");
    // at most once: a placed path placed again (a call through two hooked layers) is the same
    for (const char* s : {"maps\\mymap\\a.map", "MAPS/MyMap/a", ".\\maps\\mymap\\x", "C:\\G\\maps\\mymap\\y", "maps\\mymap",
                          "maps\\mymap.\\z", "maps\\other\\a", "maps\\l01\\l01.map", "logs\\x"}) {
        const std::string once = place(s, p, root);
        SAME(place(once, p, root), once);
    }
    // only the first part after maps\ decides; a name equal to a file of maps\ (no folder) is a name like any other
    SAME(place("maps\\mymap", p), "maps\\custom_maps\\mymap");
    // the length: the rewrite adds exactly "custom_maps\" (12 characters)
    CHECK(place("maps\\mymap\\a", p).size() == std::string("maps\\mymap\\a").size() + 12);
}

// Stage 3: the campaigns moved from the old place into custom_story\, and what the move takes.
static void stories() {
    Places p;
    p.set({"mymap", "both"});
    p.set_story({"OldCamp", "both", "l02"});
    SAME(place("maps\\oldcamp\\m1\\m1.map", p), "maps\\custom_story\\oldcamp\\m1\\m1.map");
    SAME(place("maps\\OldCamp\\campaign.ini", p), "maps\\custom_story\\OldCamp\\campaign.ini");
    SAME(place("maps\\both\\both.map", p), "maps\\custom_maps\\both\\both.map");   // a map's name first
    SAME(place("maps\\l02\\l02.map", p), "maps\\l02\\l02.map");                   // the game's, whatever the set
    SAME(place("maps\\custom_story\\oldcamp\\x", p), "maps\\custom_story\\oldcamp\\x");   // already there
    for (const char* s : {"maps\\oldcamp\\m1\\m1.map", "maps\\both\\x", "maps\\oldcamp"}) {
        const std::string once = place(s, p);
        SAME(place(once, p), once);
    }
    CHECK(p.has_story("OLDCAMP") && !p.has_story("mymap"));

    auto look = [](const char* name, bool own, int maps, bool campaign = false, bool scratch = false, bool pvp = false,
                   bool link = false) {
        FolderLook f;
        f.name = name;
        f.own_map = own;
        f.maps = maps;
        f.campaign = campaign;
        f.scratch = scratch;
        f.pvp = pvp;
        f.link = link;
        return what_moves(f);
    };
    CHECK(look("mymap", true, 1) == Move::Map);
    CHECK(look("renamed", false, 1) == Move::Map);          // renamed by hand: its one .map
    CHECK(look("two", false, 2) == Move::Stays);            // two .map, none its own: not a map
    CHECK(look("two", true, 2) == Move::Map);
    CHECK(look("stuff", false, 0) == Move::Stays);          // no map
    CHECK(look("camp", false, 0, true) == Move::Campaign);
    CHECK(look("camp", true, 1, true) == Move::Campaign);   // campaign.ini decides
    CHECK(look("l05", true, 1) == Move::Stays);             // the game's
    CHECK(look("template", true, 1) == Move::Stays);
    // the maps of the release lie in custom_maps\ since changes.md 665: an old copy left at maps\ moves as any map
    // (Setup removes a copy that is all ours; one with a file of the player's in it meets the new place's and stays)
    CHECK(look("SANDBOX", true, 1) == Move::Map);
    CHECK(look("ironford", true, 1) == Move::Map);
    CHECK(look("permafrost", true, 1, false, false, true) == Move::Map);
    CHECK(look("script", false, 0) == Move::Stays);
    CHECK(look("custom_maps", false, 0) == Move::Stays);
    CHECK(look("custom_story", false, 0, true) == Move::Stays);
    CHECK(look(".zips", false, 0) == Move::Stays);
    CHECK(look("_new2", true, 1) == Move::Stays);
    CHECK(look("myrun", true, 1, false, true) == Move::Stays);   // marked as the editor's scratch
    CHECK(look("duel", true, 1, false, false, true) == Move::Map);   // a match map without enemies: moves too (665)
    CHECK(look("linked", true, 1, false, false, false, true) == Move::Stays);
    CHECK(look("l21", true, 1) == Move::Map && look("l00", true, 1) == Move::Map);
    CHECK(look("Mapa\xe8", true, 1) == Move::Map);   // letters of a code page: moved with its name
    CHECK(look("", true, 1) == Move::Stays);

    auto why = [](const char* name, bool own, int maps, bool campaign = false, bool scratch = false, bool pvp = false,
                  bool link = false) {
        FolderLook f;
        f.name = name;
        f.own_map = own;
        f.maps = maps;
        f.campaign = campaign;
        f.scratch = scratch;
        f.pvp = pvp;
        f.link = link;
        return stays_why(f);
    };
    CHECK(why("mymap", true, 1).empty());                    // moves: nothing to say
    CHECK(why("camp", false, 0, true).empty());
    CHECK(why("l05", true, 1).empty() && why("custom_maps", false, 0).empty() && why("_new3", true, 1).empty());
    CHECK(why("stuff", false, 0).find("no .map") != std::string::npos);
    CHECK(why("two", false, 2).find("2 .map files") != std::string::npos && why("two", false, 2).find("two.map") != std::string::npos);
    CHECK(why("myrun", true, 1, false, true).find("editor_new.txt") != std::string::npos);
    CHECK(why("duel", true, 1, false, false, true).empty());   // moves (665): nothing to say
    CHECK(why("linked", true, 1, false, false, false, true).find("link") != std::string::npos);
}

// The cost of the rule per file call (no check: the time is printed; docs/dev/maps-folders.md "The cost").
static void cost() {
    Places p;
    std::vector<std::string> names;
    for (int i = 0; i < 200; ++i) names.push_back("map" + std::to_string(i));
    p.set(names);
    const char* paths[] = {"maps\\map7\\map7.map", "maps\\l05\\l05.vid", "maps\\script\\common.lgc", "objects.res",
                           "C:\\Games\\OpenLocoland\\logs\\LocoFix.log", "lang\\pl\\game\\strings.ini",
                           "maps\\other\\other.lgc", "sfx\\gun.wav"};
    const std::string root = "C:\\Games\\OpenLocoland";
    const int rounds = 200000;
    size_t sum = 0;
    const auto t0 = std::chrono::steady_clock::now();
    for (int r = 0; r < rounds; ++r)
        for (const char* s : paths) sum += place(s, p, root).size();
    const double ns = std::chrono::duration<double, std::nano>(std::chrono::steady_clock::now() - t0).count() /
                      (static_cast<double>(rounds) * (sizeof paths / sizeof *paths));
    std::printf("place(): %.0f ns per path (200 maps in custom_maps, a mix of 8 paths; %zu)\n", ns, sum % 10);
}

static void reserving() {
    CHECK(reserved("custom_maps") && reserved("CUSTOM_MAPS") && reserved("custom_story") && reserved("editor_help") &&
          reserved(".zips"));
    CHECK(!reserved("mymap") && !reserved("custom") && !reserved("custom_maps2"));
}

// The numbered pages in one file a family (pages.h; tools/pages.py writes the files, tools/test_pages.py tests it)
static void merged_pages() {
    std::string merged, page;
    CHECK(pages::family("maps\\menu41.txt", merged, page) && merged == "maps\\menu.txt" && page == "menu41.txt");
    CHECK(pages::family(".\\MAPS\\Menu5.lst", merged, page) && merged == "maps\\menu.lst" && page == "Menu5.lst");
    CHECK(pages::family("maps/thanks.lst", merged, page) && merged == "maps\\thanks.txt" && page == "thanks.lst");
    CHECK(pages::family("maps\\thanks3.txt", merged, page) && merged == "maps\\thanks.txt");
    CHECK(pages::family("maps\\editor_help\\edithelp.lst", merged, page) && merged == "maps\\editor_help.txt" &&
          page == "edithelp.lst");
    CHECK(pages::family("maps\\editor_help\\edithelp12.txt", merged, page) && page == "edithelp12.txt");
    CHECK(!pages::family("maps\\menu.txt", merged, page) && !pages::family("maps\\menu.lgc", merged, page) &&
          !pages::family("maps\\shiftb.txt", merged, page) && !pages::family("maps\\l01\\menu1.txt", merged, page) &&
          !pages::family("maps\\editor_help\\other.txt", merged, page) && !pages::family("maps\\menux.txt", merged, page) &&
          !pages::family("maps\\custom.lst", merged, page) && !pages::family("lang\\pl\\maps\\menu1.txt", merged, page));
    const std::string data = "A note.\r\n[menu1.txt]\r\nline one\r\nline two\r\n\r\n[menu2.txt]\r\nno last line end\r\n"
                             "[menu3.txt]\r\n\r\n[menu41.txt]\nlf only\n\n[menu42.txt]\r\n[not a name]\r\n[a b.txt]\r\n\r\n"
                             "[MENU1.TXT]\r\nsecond\r\n[menu100.txt]\r\n";
    std::string out;
    CHECK(pages::find(data, "menu1.txt", out) && out == "line one\r\nline two\r\n");
    CHECK(pages::find(data, "Menu2.TXT", out) && out == "no last line end");
    CHECK(pages::find(data, "menu3.txt", out) && out.empty());
    CHECK(pages::find(data, "menu41.txt", out) && out == "lf only\n");
    CHECK(pages::find(data, "menu42.txt", out) && out == "[not a name]\r\n[a b.txt]\r\n");
    CHECK(pages::find(data, "menu100.txt", out) && out.empty());
    CHECK(!pages::find(data, "menu5.txt", out) && !pages::find("", "menu1.txt", out));
    CHECK(pages::find("[menu1.txt]", "menu1.txt", out) && out.empty());
    CHECK(pages::find("[menu1.txt]\r\nx", "menu1.txt", out) && out == "x");
    // the last page of a file as tools/pages.py writes it (test_pages.py checks these are its bytes): a pack with one
    // page of its own, the page without a final line end and with one
    CHECK(pages::find("A note.\r\n[menu1.txt]\r\nmy language\r\n", "menu1.txt", out) && out == "my language");
    CHECK(pages::find("A note.\r\n[menu1.txt]\r\nmy language\r\n\r\n", "menu1.txt", out) && out == "my language\r\n");
}

int main() {
    merged_pages();
    places();
    placing();
    naming();
    reserving();
    game_names();
    folders_only();
    edges();
    stories();
    cost();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
