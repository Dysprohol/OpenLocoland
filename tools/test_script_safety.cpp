// The rules of what a map's script may name (src/LocoFix/script_paths.h): every write, read, registry value and link
// the game's own scripts and the editor's maps use must pass, and every way out tried below must not. Built and run by
// tools/test_script_safety.py; prints the failures and exits with 1 on any.
#include <cstdio>
#include <cstdlib>
#include <string>

#include "../src/LocoFix/script_disk.h"
#include "../src/LocoFix/script_externs_table.h"
#include "../src/LocoFix/script_paths.h"
#include "../src/LocoFix/world_script.h"
#define NOMINMAX
#include "../src/LocoFix/mods_merge.h"

namespace {

int g_failed = 0, g_checked = 0;

void expect(bool got, bool want, const char* what, const std::string& text, const std::string& extra = "") {
    ++g_checked;
    if (got == want) return;
    ++g_failed;
    std::printf("FAIL %s(\"%s\"%s%s): %s, wanted %s\n", what, text.c_str(), extra.empty() ? "" : ", ", extra.c_str(), got ? "yes" : "no",
                want ? "yes" : "no");
}

void write(const std::string& path, const std::string& own, bool want) {
    const script_paths::Write w = script_paths::write_rule(path, own);
    expect(w.ok, want, "write_rule", path, "own \"" + own + "\"" + (w.ok ? "" : " - " + w.why));
}

void put(const std::string& file, const char* text) {
    FILE* f = std::fopen(file.c_str(), "wb");
    if (f) {
        std::fputs(text, f);
        std::fclose(f);
    }
}

std::string got(const std::string& file) {
    FILE* f = std::fopen(file.c_str(), "rb");
    if (!f) return "(not there)";
    char t[64] = {};
    const size_t n = std::fread(t, 1, sizeof t - 1, f);
    std::fclose(f);
    return std::string(t, n);
}

// script_disk.h on this computer's disk: a game folder in %TEMP% with a map's folder, a junction from it to the game's
// folder, a hard link from it to a file beside the "exe", and the game's folder reached through a junction itself.
void disk() {
    char temp[MAX_PATH];
    GetTempPathA(MAX_PATH, temp);
    const std::string base = std::string(temp) + "script_safety_test_" + std::to_string(GetCurrentProcessId()) + "\\";
    const std::string game = base + "game\\", map = game + "maps\\mymap\\";
    CreateDirectoryA(base.c_str(), nullptr);
    CreateDirectoryA(game.c_str(), nullptr);
    CreateDirectoryA((game + "maps").c_str(), nullptr);
    CreateDirectoryA(map.c_str(), nullptr);
    put(game + "outside.txt", "ORIGINAL");
    put(map + "plain.txt", "PLAIN");
    const bool hard = CreateHardLinkA((map + "hard.txt").c_str(), (game + "outside.txt").c_str(), nullptr) != 0;
    const std::string make_jn = "mklink /J \"" + map + "jn\" \"" + base + "game\" >nul 2>&1";
    const std::string make_gamej = "mklink /J \"" + base + "gamej\" \"" + base + "game\" >nul 2>&1";
    std::system(make_jn.c_str());
    std::system(make_gamej.c_str());
    const bool jn = GetFileAttributesA((map + "jn\\outside.txt").c_str()) != INVALID_FILE_ATTRIBUTES;
    const bool gamej = GetFileAttributesA((base + "gamej\\outside.txt").c_str()) != INVALID_FILE_ATTRIBUTES;
    expect(hard, true, "disk", "a hard link made");
    expect(jn && gamej, true, "disk", "the junctions made");
    // a write as FCreate makes it: prepared on held handles, then a fopen of the checked path while they are held
    const auto write_through = [&](const std::string& g, const std::string& path, bool want, bool count_links = true) {
        const script_paths::Write w = script_paths::write_rule(path, "maps\\mymap");
        std::string why;
        bool ok = false;
        {
            script_disk::Hold hold;
            ok = w.ok && script_disk::prepare_write(g, w, hold, why, count_links);
            if (ok) {
                FILE* f = std::fopen(hold.path.c_str(), "w+t");   // the engine's open, with the handles held
                ok = f != nullptr;
                if (f) {
                    std::fputs("PWNED", f);
                    std::fclose(f);
                } else {
                    why = "the open while held failed";
                }
            }
            expect(ok, want, "write", path, why + " [" + hold.said + "]");
        }
    };
    write_through(game, "maps\\mymap\\new.txt", true);                  // a new file of the map's folder
    write_through(game, "maps\\mymap\\plain.txt", true);                // a plain file there, made anew
    expect(got(map + "plain.txt") == "PWNED", true, "write", "plain.txt holds the new text", got(map + "plain.txt"));
    write_through(game, "maps\\mymap\\jn\\outside.txt", false);         // through a junction out of the map's folder
    write_through(game, "maps\\mymap\\jn\\maps\\mymap\\x.txt", false);  // and back in by it
    write_through(game, "maps\\mymap\\hard.txt", false);                // a second name of the file beside the exe
    expect(got(game + "outside.txt") == "ORIGINAL", true, "write", "outside.txt kept (refused)", got(game + "outside.txt"));
    write_through(game, "maps\\nofolder\\x.txt", false);                // a folder that is not there
    write_through(base + "gamej\\", "maps\\mymap\\new.txt", true);      // the game's folder itself reached by a junction
    // a file system that counts no links: the hard link is let through, made anew - the other name keeps its content
    write_through(game, "maps\\mymap\\hard.txt", true, false);
    expect(got(game + "outside.txt") == "ORIGINAL", true, "write", "outside.txt kept (made anew)", got(game + "outside.txt"));
    expect(got(map + "hard.txt") == "PWNED", true, "write", "hard.txt is a file of its own", got(map + "hard.txt"));
    // the folder held: it cannot be renamed or swapped for a junction between the check and the open
    {
        const script_paths::Write w = script_paths::write_rule("maps\\mymap\\held.txt", "maps\\mymap");
        script_disk::Hold hold;
        std::string why;
        expect(script_disk::prepare_write(game, w, hold, why), true, "write", "maps\\mymap\\held.txt", why);
        expect(MoveFileA(map.substr(0, map.size() - 1).c_str(), (game + "maps\\moved").c_str()) != 0, false, "held",
               "the map's folder renamed while held", std::to_string(GetLastError()));
        expect(DeleteFileA((map + "held.txt").c_str()) != 0, false, "held", "the new file removed while held", std::to_string(GetLastError()));
    }
    DeleteFileA((map + "held.txt").c_str());
    DeleteFileA((map + "new.txt").c_str());
    DeleteFileA((base + "game\\maps\\mymap\\new.txt").c_str());
    // away: the junctions as links only (RemoveDirectory takes the link, not what it leads to), then the files
    RemoveDirectoryA((map + "jn").c_str());
    RemoveDirectoryA((base + "gamej").c_str());
    for (const char* f : {"maps\\mymap\\hard.txt", "maps\\mymap\\plain.txt", "outside.txt"}) DeleteFileA((game + f).c_str());
    RemoveDirectoryA(map.c_str());
    RemoveDirectoryA((game + "maps").c_str());
    RemoveDirectoryA(game.c_str());
    RemoveDirectoryA(base.c_str());
}

}  // namespace

int main(int argc, char** argv) {
    using namespace script_paths;
    // --names: a value name a line on the input, "yes" or "no" a line out (test_script_safety.py's scan of the scripts)
    if (argc > 1 && std::string(argv[1]) == "--names") {
        char line[1024];
        while (std::fgets(line, sizeof line, stdin)) {
            std::string n = line;
            while (!n.empty() && (n.back() == '\n' || n.back() == '\r')) n.pop_back();
            std::printf("%s\n", reg_value(n) ? "yes" : "no");
        }
        return 0;
    }

    // -- writes the game and the editor's maps make: the high scores --
    write("maps\\hiscores", "maps\\l01", true);                                    // the campaign's (menuend.lgc)
    write("maps\\l05\\hiscores", "maps\\l05", true);
    write("maps\\l05\\hiscores.txt", "maps\\l05", true);
    write("maps\\Vulcanic Uprising 1.2.2\\hiscores", "maps\\Vulcanic Uprising 1.2.2", true);   // HISCORES_FILE
    write("maps\\Vulcanic Uprising 1.2.2\\hiscores.txt", "maps\\Vulcanic Uprising 1.2.2", true);
    write("maps\\custom_story\\alternative_story\\SHEN-KA-DOO\\hiscores", "maps\\custom_story\\alternative_story\\SHEN-KA-DOO", true);
    write("maps\\rigtest\\hiscores", "maps\\_run", true);                         // the quick test's copy: the map's own folder
    write("maps\\template\\hiscores", "maps\\Renamed", true);                     // a map renamed: HISCORES_FILE as it was
    write("maps/LocoSnake 2.0/hiscores", "maps\\LocoSnake 2.0", true);            // '/' as '\'
    write("MAPS\\L01\\HISCORES", "maps\\l01", true);                              // any case
    // -- data files of the map's own folder --
    write("maps\\mymap\\notes.txt", "maps\\mymap", true);
    write("maps\\mymap\\state", "maps\\mymap", true);
    write("maps\\mymap\\sub\\state.dat", "maps\\mymap", true);
    write("maps\\mymap\\log.csv", "maps/MyMap", true);

    // -- refused: not data --
    for (const char* ext : {".exe", ".dll", ".com", ".bat", ".cmd", ".lnk", ".scr", ".ps1", ".vbs", ".js", ".lgc", ".res", ".ini",
                            ".conf", ".cfg", ".map", ".mods", ".vid", ".inf", ".url", ".msi", ".hta", ".pif", ".reg", ".sys", ".cpl",
                            ".wsf", ".jse", ".lst", ".ogg", ".wav", ".tsv", ".json"})
        write(std::string("maps\\mymap\\x") + ext, "maps\\mymap", false);
    write("maps\\mymap\\x.EXE", "maps\\mymap", false);
    write("maps\\mymap\\x.exe.", "maps\\mymap", false);                           // Windows drops the dot: x.exe
    write("maps\\mymap\\x.exe ", "maps\\mymap", false);
    write("maps\\mymap\\x.exe . .", "maps\\mymap", false);
    write("maps\\mymap\\.hidden", "maps\\mymap", false);
    write("maps\\mymap\\hiscores.lgc", "maps\\mymap", false);
    // -- refused: not the map's folder --
    write("Locoland.exe", "maps\\mymap", false);
    write("LocoFix.dll", "maps\\mymap", false);
    write("ddraw.dll", "maps\\mymap", false);
    write("dgVoodoo.conf", "maps\\mymap", false);
    write("Locoland.cfg", "maps\\mymap", false);
    write("strings.ini", "maps\\mymap", false);
    write("readme.txt", "maps\\mymap", false);                                    // a data file beside the exe
    write("maps\\script\\header.lgc", "maps\\mymap", false);
    write("maps\\script\\notes.txt", "maps\\mymap", false);                       // the game's scripts' folder
    write("maps\\custom.lst", "maps\\mymap", false);
    write("maps\\othermap\\brief.txt", "maps\\mymap", false);                     // another map's texts
    write("maps\\mymapx\\notes.txt", "maps\\mymap", false);                       // a folder that only starts the same
    write("maps\\notes.txt", "maps\\menu.map", false);
    write("maps\\notes.txt", "maps", false);                                      // the menu's folder is no map's
    write("mods\\x\\notes.txt", "maps\\mymap", false);
    write("logs\\LocoFix.log", "maps\\mymap", false);
    write("lang\\en\\strings.override.txt", "maps\\mymap", false);
    write("hiscores", "maps\\mymap", false);                                      // the high scores outside maps\ .
    write("lang\\hiscores", "maps\\mymap", false);
    write("maps\\mymap\\notes.txt", "", false);                                   // no running map
    write("maps\\mymap\\notes.txt", "C:\\elsewhere\\mymap", false);
    // -- refused: the path's own tricks --
    write("C:\\Windows\\x.txt", "maps\\mymap", false);
    write("\\Windows\\x.txt", "maps\\mymap", false);
    write("\\\\server\\share\\x.txt", "maps\\mymap", false);
    write("//server/share/x.txt", "maps\\mymap", false);
    write("\\\\?\\C:\\x.txt", "maps\\mymap", false);
    write("\\\\.\\PhysicalDrive0", "maps\\mymap", false);
    write("maps\\mymap\\..\\..\\Locoland.exe", "maps\\mymap", false);
    write("maps\\mymap\\..\\other\\notes.txt", "maps\\mymap", false);
    write("maps\\mymap\\.\\notes.txt", "maps\\mymap", false);
    write("maps\\mymap\\\\notes.txt", "maps\\mymap", false);
    write("maps\\mymap\\", "maps\\mymap", false);
    write("maps\\mymap\\notes.txt:Zone.Identifier", "maps\\mymap", false);        // a stream
    write("maps\\mymap\\notes.txt::$DATA", "maps\\mymap", false);
    write("maps\\mymap\\CON", "maps\\mymap", false);
    write("maps\\mymap\\con.txt", "maps\\mymap", false);
    write("maps\\mymap\\NUL.txt", "maps\\mymap", false);
    write("maps\\mymap\\com1", "maps\\mymap", false);
    write("maps\\mymap\\LPT9.log", "maps\\mymap", false);
    write("maps\\mymap\\com\xB9.txt", "maps\\mymap", false);
    write("maps\\mymap\\conout$", "maps\\mymap", false);
    write("maps\\mymap\\aux .txt", "maps\\mymap", false);
    write("maps\\MYMAP~1\\notes.txt", "maps\\mymap", false);                       // a short name
    write("maps\\mymap\\LOCOLA~1.EXE", "maps\\mymap", false);
    write("maps\\mymap\\HISCOR~1", "maps\\mymap", false);
    write("maps\\mymap\\x*.txt", "maps\\mymap", false);
    write("maps\\mymap\\x?.txt", "maps\\mymap", false);
    write("maps\\mymap\\x\".txt", "maps\\mymap", false);
    write("maps\\mymap\\x|y.txt", "maps\\mymap", false);
    write("maps\\mymap\\x\n.txt", "maps\\mymap", false);
    write("", "maps\\mymap", false);
    write(std::string("maps\\mymap\\") + std::string(200, 'a') + ".txt", "maps\\mymap", false);
    write("maps\\mymap\\notes.txt", "maps\\..\\x", false);                        // a strange own folder gives none
    write("maps\\mymap\\notes.txt", "maps\\mymap~1", false);

    // -- the running map's own folder from the level's file --
    expect(own_folder("maps\\mymap\\mymap.map", "C:\\Game\\") == "maps\\mymap", true, "own_folder", "maps\\mymap\\mymap.map");
    expect(own_folder("C:\\Game\\maps\\mymap\\mymap.map", "C:\\Game\\") == "maps\\mymap", true, "own_folder", "C:\\Game\\maps\\...");
    expect(own_folder("c:/game/maps/mymap/mymap.map", "C:\\Game\\") == "maps\\mymap", true, "own_folder", "c:/game/...");
    expect(own_folder("D:\\Other\\maps\\mymap\\mymap.map", "C:\\Game\\").empty(), true, "own_folder", "D:\\Other\\...");
    expect(own_folder("\\\\server\\maps\\x\\x.map", "C:\\Game\\").empty(), true, "own_folder", "\\\\server\\...");
    expect(own_folder("maps\\menu.map", "C:\\Game\\") == "maps", true, "own_folder", "maps\\menu.map");

    // -- reading: FOpen inside the game's folder, any file --
    for (const char* p : {"maps\\hiscores", "maps\\custom.lst", "maps\\l01\\objectives.txt", "maps\\x\\flood.txt", "lang\\pl\\maps\\thanks.lst",
                          "Locoland.exe", "maps\\mymap\\..x\\y"})
        expect(inside(p), true, "inside", p);
    for (const char* p : {"", "C:\\Windows\\win.ini", "\\Windows\\win.ini", "\\\\server\\x", "..\\x", "maps\\..\\..\\x", "maps/../x",
                          "x:stream", "http://example.com/x"})
        expect(inside(p), false, "inside", p);

    // -- another computer or an address --
    for (const char* p : {"\\\\server\\share\\x.map", "//server/x.map", "\\/server\\x", " \\\\server\\x", "\\\\?\\UNC\\server\\x",
                          "\\\\.\\pipe\\x", "http://example.com/x.wmv", "https://example.com/x", "mms://example.com/x", "rtsp://x/y",
                          "file:///C:/x.wmv", "file:x", "ftp:x", "res:x", "maps\\x://y", "shell:startup"})
        expect(network(p), true, "network", p);
    for (const char* p : {"maps\\menu.map", "maps\\mymap\\mymap.map", "C:\\Games\\Locoland\\maps\\x.map", "c:x.map", "video\\intro.wmv",
                          "music\\mus08.ogg", "none.mnu", ""})
        expect(network(p), false, "network", p);

    // -- movies --
    for (const char* p : {"video\\intro.wmv", "video\\developer.avi", "video\\publisher1.avi", "video\\outro.avi", "maps\\mymap\\clip.mpg"})
        expect(movie_file(p), true, "movie_file", p);
    for (const char* p : {"http://example.com/x.wmv", "\\\\server\\x.avi", "C:\\x.avi", "video\\list.asx", "video\\list.wpl",
                          "video\\x.wvx", "video\\x.html", "video\\x", "..\\x.avi"})
        expect(movie_file(p), false, "movie_file", p);

    // -- the registry: the key and the values the game's scripts write --
    expect(reg_key("SOFTWARE\\Gromada\\steam\\Players"), true, "reg_key", "SOFTWARE\\Gromada\\steam\\Players");
    expect(reg_key("software\\gromada\\STEAM\\players"), true, "reg_key", "any case");
    for (const char* k : {"SOFTWARE\\Gromada\\Locoland", "SOFTWARE\\Gromada\\Locoland\\Players", "SOFTWARE\\Gromada\\steam",
                          "SOFTWARE\\Gromada\\steam\\Players\\x", "SOFTWARE\\Gromada\\steam\\Players\\", "HKEY_CURRENT_USER\\SOFTWARE\\Gromada\\steam\\Players",
                          "HKEY_LOCAL_MACHINE\\SOFTWARE\\Gromada\\steam\\Players", "SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Run",
                          "SOFTWARE\\Gromada\\steam\\Players\\..\\..\\Locoland", "SOFTWARE/Gromada/steam/Players", ""})
        expect(reg_key(k), false, "reg_key", k);
    for (const char* v : {"p0", "p7", "d0", "d12", "l3", "r0", "s0l0", "s3l19", "c0_mstest", "c2_alternative_story", "c1_my campaign",
                          "c0_custom_story\\x", "pstatebar0", "pstatebar4", "pd", "return", "campaign", "campaign_place", "sound", "music",
                          "mouse_swap", "MinimapSize", "InterfaceScale", "EditorInterfaceScale", "MergedShadows", "Cores", "Flashes"})
        expect(reg_value(v), true, "reg_value", v);
    for (const char* v : {"", "DrawLayer", "GraphicsApi", "Language", "Mods", "FrameLimit", "UpdateCheck", "Cheats", "RegPath", "ScreenX",
                          "Run", "p", "px", "p12345", "s1", "sl1", "s1l", "c_x", "c1_", "cx_y", "pstatebar", "pstatebarx", "return2",
                          "Debugger", "AutoRun"})
        expect(reg_value(v), false, "reg_value", v);
    expect(reg_data("PLAYER"), true, "reg_data", "PLAYER");
    expect(reg_data(std::string(256, 'a')), true, "reg_data", "256 characters");
    expect(reg_data(std::string(257, 'a')), false, "reg_data", "257 characters");
    expect(reg_data("a\nb"), false, "reg_data", "a line end");

    // -- web links --
    for (const char* l : {"https://example.com", "http://example.com/page?x=1&y=2#z", "HTTPS://Example.com/a_b-c.d~e%20f"})
        expect(web_link(l), true, "web_link", l);
    for (const char* l : {"", "https://", "https:///x", "https://x y", "https://x\"y", "https://x\\..\\calc.exe", "https://x|calc",
                          "https://x^y", "https://x`y", "https://x{y}", "file:///C:/Windows/System32/calc.exe", "calc.exe",
                          "cmd.exe /c x", "\\\\server\\x", "mailto:x@y", "ms-settings:", "javascript:alert(1)", "http:x"})
        expect(web_link(l), false, "web_link", l);
    expect(web_link("https://" + std::string(1000, 'a')), false, "web_link", "over 1000");

    // -- the review of 2026-12-17 --
    for (const char* p : {"\\??\\UNC\\server\\x", "\\??\\C:\\x", "\\\\?\\C:\\x", "\\x.map", "/x.map", "\\\\.\\pipe\\x"})
        expect(network(p), true, "network", p);
    write("maps\\my~map\\notes.txt", "maps\\my~map", true);       // a '~' the editor allows in a map's name
    write("maps\\mymap\\a~b.txt", "maps\\mymap", true);
    write("maps\\mymap\\NOTES~1.TXT", "maps\\mymap", false);      // a short name
    for (long long a : {80LL, 81LL, 120LL, 122LL, 123LL, 200LL}) expect(pointer_act(a), true, "pointer_act", std::to_string(a));
    for (long long a : {0LL, 1LL, 16LL, 32LL, 33LL, 35LL, 79LL, 82LL, 121LL, 150LL, 201LL, 202LL, 203LL, 204LL, 255LL, -1LL})
        expect(pointer_act(a), false, "pointer_act", std::to_string(a));
    expect(text_act(120) && text_act(123) && !text_act(80) && !text_act(121), true, "text_act", "120, 123 only");
    // a text variable's address: &values[k].text (12 bytes a value, the text at +8)
    expect(text_slot(0x10000 + 8, 0x10000, 4) == 0, true, "text_slot", "the first value's text");
    expect(text_slot(0x10000 + 3 * 12 + 8, 0x10000, 4) == 3, true, "text_slot", "the fourth");
    expect(text_slot(0x10000 + 4 * 12 + 8, 0x10000, 4) == -1, true, "text_slot", "past the capacity");
    expect(text_slot(0x10000 + 12, 0x10000, 4) == -1, true, "text_slot", "not a text field");
    expect(text_slot(0x10000 + 4, 0x10000, 4) == -1, true, "text_slot", "before the first text");
    expect(text_slot(0x41414141, 0x10000, 4) == -1, true, "text_slot", "a made-up number");
    expect(text_slot(0, 0x10000, 4) == -1, true, "text_slot", "0");
    // -- the second review of 2026-12-17, group A --
    // 2: an act is its low byte to the engine: 0..255 at a script's door, the low byte judged
    const auto act = [](long long a, long long v1 = 0, long long v2 = 0, long long v3 = 0) {
        ActCall c;
        c.act = a;
        c.var[0] = v1;
        c.var[1] = v2;
        c.var[2] = v3;
        c.commands = 4;
        return c;
    };
    for (long long a : {0LL, 1LL, 16LL, 33LL, 63LL, 96LL, 154LL, 201LL, 204LL, 255LL})
        expect(act_problem(act(a)).empty(), true, "act_problem", std::to_string(a));
    for (long long a : {-1LL, -176LL, 256LL, 80LL + 256LL, 200LL + 512LL, 0x100000050LL, 80LL, 81LL, 122LL, 200LL})
        expect(act_problem(act(a)).empty(), false, "act_problem", std::to_string(a));
    {
        ActCall t = act(120, 0x10008);
        expect(act_problem(t).empty(), false, "act_problem", "120, not the address of a text");
        t.text_ok = true;
        expect(act_problem(t).empty(), true, "act_problem", "120 with a script's own text (CreateText)");
        t.door = ActCall::queued;
        expect(act_problem(t).empty(), false, "act_problem", "120 queued, even with a text");
    }
    // 3: an object's argument - 0 or a live object
    for (long long a : {32LL, 34LL, 74LL, 150LL, 151LL, 152LL, 158LL}) {
        ActCall c = act(a, 0x41414141);
        c.object_ok[0] = false;
        expect(act_problem(c).empty(), false, "act_problem", std::to_string(a) + " with a made-up var1");
        c.object_ok[0] = true;
        expect(act_problem(c).empty(), true, "act_problem", std::to_string(a) + " with a live object");
    }
    {
        ActCall c = act(85, 300, 0x41414141);
        c.object_ok[1] = false;
        expect(act_problem(c).empty(), false, "act_problem", "85 (DAMAGE) with a made-up var2");
        c.object_ok[0] = false;   // var1 of 85 is the damage, no object
        c.object_ok[1] = true;
        expect(act_problem(c).empty(), true, "act_problem", "85 with var1 a number, var2 an object");
    }
    // the weapon slots of Class7's ammo[10]
    expect(act_problem(act(92, 0)).empty() && act_problem(act(92, 9)).empty(), true, "act_problem", "92 slots 0, 9");
    expect(act_problem(act(92, 10)).empty() || act_problem(act(92, -1)).empty(), false, "act_problem", "92 slots 10, -1");
    expect(act_problem(act(93, 5, 0)).empty() && act_problem(act(93, -5, 9)).empty(), true, "act_problem", "93 slots 0, 9");
    expect(act_problem(act(93, 1, -3)).empty() || act_problem(act(93, 1, 10)).empty(), false, "act_problem", "93 slots -3, 10");
    // 10: ACT_CYCLE_STACK within the object's commands
    {
        ActCall c = act(71, 4);
        c.door = ActCall::queued;   // the teeth of l06: four commands, then AddCommand(t, ACT_CYCLE_STACK, 4)
        expect(act_problem(c).empty(), true, "act_problem", "71 queued, 4 of 4");
        c.var[0] = 5;
        expect(act_problem(c).empty(), false, "act_problem", "71 queued, 5 of 4");
        c.var[0] = -1;
        expect(act_problem(c).empty(), false, "act_problem", "71 queued, -1");
        c.door = ActCall::now;
        c.var[0] = 3;
        expect(act_problem(c).empty(), true, "act_problem", "71 now, 3 of 4");
        c.var[0] = 4;
        expect(act_problem(c).empty(), false, "act_problem", "71 now, 4 of 4");
        c.commands = -1;   // MenuAction: not known
        c.var[0] = 0;
        expect(act_problem(c).empty(), false, "act_problem", "71 with the commands not known");
    }
    // SetCommands: "%c%i,%i,%i" a command, ';' between, the act the character less 0x3c (GetCommands writes it so)
    const auto none_live = [](long long) { return false; };
    const auto live_7 = [](long long v) { return v == 0x7000; };
    expect(commands_problem("12,13,\x02]1,2,3;^0,0,0;", none_live).empty(), true, "commands_problem", "acts 33, 34 with 0");
    expect(commands_problem("", none_live).empty(), true, "commands_problem", "empty");
    expect(commands_problem(std::string("\x93") + "0,0,0;", none_live).empty(), true, "commands_problem", "act 87");
    expect(commands_problem(";-1,0,0;", none_live).empty(), true, "commands_problem", "ACT_NONE as GetCommands writes it (-1)");
    expect(commands_problem(std::string("\x8c") + "1234,0,0;", none_live).empty(), false, "commands_problem", "act 80");
    expect(commands_problem(std::string("1\x02]1,2,3;\x8d") + "5,0,0", none_live).empty(), false, "commands_problem", "81 after another");
    expect(commands_problem(std::string("\x04") + "1,0,0;", none_live).empty(), false, "commands_problem", "4: -56, the engine's 200");
    expect(commands_problem(std::string("\x14") + "1,0,0;", none_live).empty(), true, "commands_problem", "-40 (216): no act of ours");
    expect(commands_problem("\\28672,0,0;", none_live).empty(), false, "commands_problem", "ATTACK of no live object");
    expect(commands_problem("\\28672,0,0;", live_7).empty(), true, "commands_problem", "ATTACK of a live one");
    expect(commands_problem("\\0,0,0;", none_live).empty(), true, "commands_problem", "ATTACK of 0");
    expect(commands_problem("\\0x7000,0,0;", live_7).empty(), false, "commands_problem", "a hex number (%i)");
    expect(commands_problem("\\070000,0,0;", live_7).empty(), false, "commands_problem", "an octal one (%i)");
    expect(commands_problem("]1,2;", none_live).empty(), false, "commands_problem", "two numbers: the third would be the last one's");
    expect(commands_problem("]1 2 3;", none_live).empty(), false, "commands_problem", "spaces, not commas");
    expect(commands_problem("]99999999999,0,0;", none_live).empty(), false, "commands_problem", "a number over 32 bits");
    expect(commands_problem("\x83" "3,0,0;]0,0,0;]0,0,0;]0,0,0;", none_live).empty(), true, "commands_problem", "71 with 3 of 4");
    expect(commands_problem("\x83" "4,0,0;]0,0,0;", none_live).empty(), false, "commands_problem", "71 with 4 of 2");
    // -- the fourth review of 2026-12-18 --
    // GetCommands -> SetCommands: what GetCommands writes (Object_GetCommandsString: "%c%i,%i,%i;", act + 0x3c as one
    // character) read back - every command, ACT_NONE 255 (whose character is ';') among them, keeps its act's low byte
    // and its numbers, in its place
    {
        struct C { int act, v1, v2, v3; };
        const C stack[] = {{33, 0, 0, 0}, {255, 0, 0, 0}, {74, 0, 1234, -5}, {255, 7, -1, 2147483647}, {216, -2147483647 - 1, 0, 1},
                           {0, 0, 0, 0}, {197, 1, 2, 3}, {255, 0, 0, 0}};   // (196 would be a NUL: the engine's text ends)
        std::string text = "\x02";
        for (const C& c : stack) {
            char numbers[64];
            std::snprintf(numbers, sizeof numbers, "%i,%i,%i;", c.v1, c.v2, c.v3);
            text += static_cast<char>((c.act + 0x3c) & 0xff);
            text += numbers;
        }
        std::vector<TextCommand> back;
        const std::string why = read_commands(text, back);
        bool same = why.empty() && back.size() == sizeof stack / sizeof stack[0];
        for (size_t i = 0; same && i < back.size(); ++i)
            same = (back[i].act & 0xff) == stack[i].act && back[i].var[0] == stack[i].v1 && back[i].var[1] == stack[i].v2 &&
                   back[i].var[2] == stack[i].v3;
        expect(same, true, "read_commands", "GetCommands' text with ACT_NONE entries: all 8 back, in their places");
        expect(!back.empty() && back[1].act == -1, true, "read_commands", "ACT_NONE pushed as the engine had it (-1)");
        expect(!back.empty() && back[4].act == 216 - 256, true, "read_commands", "act 216 as the engine had it (-40)");
        expect(commands_problem(text, none_live).empty(), true, "commands_problem", "GetCommands' text with ACT_NONE entries");
        // the engine's own reading: the next ';' from the command's first character - ACT_NONE's ';' is its own end
        int engine_count = 0;
        for (std::string rest = text.substr(1); !rest.empty(); ++engine_count) {
            const size_t semi = rest.find(';');
            rest = semi == std::string::npos ? std::string() : rest.substr(semi + 1);
        }
        expect(engine_count == 11, true, "read_commands", "the engine's reading made 11 of the 8 (each ACT_NONE two)");
    }
    expect(commands_problem("]1,2,3 ;^0,0,0;", none_live).empty(), true, "commands_problem", "anything up to ';' after the numbers, as the engine");
    {
        std::vector<TextCommand> back;
        read_commands("]1,2,3", back, false);
        expect(back.size() == 1 && back[0].act == 33 && back[0].var[2] == 3, true, "read_commands", "the last without ';', no mark");
    }
    // 2: act 62 to a VID of another kind; 60 to a rail with a car on its point; 40 with var2 -1; 8: 132, 133
    {
        ActCall c = act(62, 832);
        expect(act_problem(c).empty(), true, "act_problem", "62 to a VID of the object's kind");
        c.vid_kind_ok = false;
        expect(act_problem(c).empty(), false, "act_problem", "62 to a VID of another kind");
        c.door = ActCall::queued;
        expect(act_problem(c).empty(), false, "act_problem", "62 of another kind, queued");
        ActCall d = act(60, 3);
        expect(act_problem(d).empty(), true, "act_problem", "60 to a rail with no car on its points");
        d.rail_free_ok = false;
        expect(act_problem(d).empty(), false, "act_problem", "60 to a rail with a car on its point");
        expect(act_problem(act(40, 100, 0)).empty() && act_problem(act(40, 100, 50)).empty() && act_problem(act(40, 0, -2)).empty(), true,
               "act_problem", "40 with var2 0, 50, -2");
        expect(act_problem(act(40, 100, -1)).empty(), false, "act_problem", "40 with var2 -1 (rand() % 0)");
        expect(act_problem(act(40, 100, 0xffffffffLL)).empty(), false, "act_problem", "40 with var2 0xffffffff (-1 to the engine)");
        for (int a : {132, 133})
            for (ActCall::Door door : {ActCall::now, ActCall::queued, ActCall::text}) {
                ActCall u = act(a);
                u.door = door;
                expect(act_problem(u).empty(), false, "act_problem", std::to_string(a) + " (the editor's undo), door " + std::to_string(door));
            }
        expect(act_problem(act(134, 5)).empty(), true, "act_problem", "134 stays (its delete goes through delete_once)");
        const auto other_kind = [](int, long long) { return false; };
        expect(commands_problem("z832,0,0;", none_live, other_kind).empty(), false, "commands_problem", "62 of another kind");
        expect(commands_problem("z832,0,0;", none_live).empty(), true, "commands_problem", "62 of the kind");
        expect(commands_problem("x3,0,0;", none_live, other_kind).empty(), false, "commands_problem", "60 to a rail under a car");
        expect(commands_problem("d100,-1,0;", none_live).empty(), false, "commands_problem", "40 with var2 -1");
        expect(commands_problem(std::string("\xc0") + "0,0,0;", none_live).empty(), false, "commands_problem", "132");
        expect(commands_problem(std::string("\xc1") + "0,0,0;", none_live).empty(), false, "commands_problem", "133");
    }
    // 9: objects.res's sizes by subtraction (this test is 32-bit, as the game: a sum near 4 GB wraps)
    {
        using mods_merge::le32;
        const std::string head = std::string("RES ") + le32(0) + "DATA";
        mods_merge::Res res;
        std::string why;
        // a record's length 0xfffffffc: r + 4 + n wrapped to r - each of 0x7fffffff records was the rest of the file
        const std::string records = head + "OBJ " + le32(16) + le32(0x80000000u) + le32(0) + le32(0x7fffffff) + le32(0xfffffffcu);
        expect(!mods_merge::read_res(records, res, why) && why == "records do not fill a chunk", true, "read_res",
               "a record's length near 4 GB (refused at once)");
        why.clear();
        const std::string chunk = head + "OBJ " + le32(0xfffffff8u) + le32(0x80000000u) + le32(0) + le32(0);
        expect(!mods_merge::read_res(chunk, res, why) && why.find("unexpected chunks") == 0, true, "read_res", "a chunk's size near 4 GB");
    }
    // 8: AddUnitLimit's last number is the army
    for (long long s : {0LL, 1LL, 2LL, 3LL, 255LL}) expect(unit_limit_slot(s), true, "unit_limit_slot", std::to_string(s));
    for (long long s : {-1LL, 4LL, 10LL, 254LL, 256LL, 0x7fffffffLL}) expect(unit_limit_slot(s), false, "unit_limit_slot", std::to_string(s));
    for (long long t : {0LL, 2LL, 15LL, 18LL, 30LL, 35LL}) expect(cursor_type(t), true, "cursor_type", std::to_string(t));
    for (long long t : {-1LL, -100LL, 36LL, 37LL, 255LL, 0x7fffffffLL}) expect(cursor_type(t), false, "cursor_type", std::to_string(t));
    // 1: Printf - one conversion that fits the value
    for (const char* f : {"%d", "x=%i!", "%u", "%x", "%08X", "%c", "%-5d", "%+d", "% d", "%#x", "%.2d", "%99d", "100%%: %d", "no conversion"})
        expect(printf_problem(f, false).empty(), true, "printf_problem", f, "a number");
    for (const char* f : {"%s", "[%-20s]", "%.10s", "%%s %s"}) expect(printf_problem(f, true).empty(), true, "printf_problem", f, "a text");
    for (const char* f : {"%n", "%s", "%d %d", "%100d", "%.100d", "%*d", "%ld", "%hd", "%lld", "%I64d", "%p", "%f", "%e", "%", "abc%",
                          "%5$d", "%S", "%Z", "%a"})
        expect(printf_problem(f, false).empty(), false, "printf_problem", f, "a number");
    for (const char* f : {"%d", "%c", "%x", "%s%s", "%n"}) expect(printf_problem(f, true).empty(), false, "printf_problem", f, "a text");
    expect(printf_problem(std::string(513, 'a'), false).empty(), false, "printf_problem", "513 characters");
    // 13: the main menu's own functions
    for (int f : {78, 91, 92, 93, 94, 149, 151, 186, 187, 189, 190, 191, 192, 200, 216, 217, 219}) expect(menu_only(f), true, "menu_only", std::to_string(f));
    for (int f : {79, 95, 129, 150, 153, 172, 188, 204, 205, 206, 213, 214, 215, 220, 232, 249})
        expect(menu_only(f), false, "menu_only", std::to_string(f));
    // 4: a value is an object only when marked so, no text, and live
    {
        world::WorldLog log{};
        log.live = [](uint32_t v) { return v == 0x7000u; };
        sv::Value v{};
        v.flags = 0x12;
        v.value = 0x7000;
        expect(world::object_value(v, log), true, "object_value", "0x12, live");
        v.value = 0x7004;
        expect(world::object_value(v, log), false, "object_value", "0x12, not live");
        v.value = 0x7000;
        v.flags = 0x11;   // a text's slot given the object's mark by the indexed store
        expect(world::object_value(v, log), false, "object_value", "0x11: a text with the object's mark");
        v.flags = 0x02;
        expect(world::object_value(v, log), false, "object_value", "0x02: a number");
        v.flags = 0x12;
        v.value = 0;
        expect(world::object_value(v, log), false, "object_value", "0x12, 0: none");
    }
    for (const char* k : {"SOFTWARE\\Gromada\\steam\\Players", "SOFTWARE\\Gromada\\Locoland", "software\\gromada\\x"})
        expect(reg_read_key(k), true, "reg_read_key", k);
    for (const char* k : {"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion", "HKEY_CURRENT_USER\\SOFTWARE\\Gromada\\x",
                          "SOFTWARE\\Gromada\\", "SOFTWARE\\GromadaX\\y", ""})
        expect(reg_read_key(k), false, "reg_read_key", k);
    for (const char* t : {"", "maps\\x\\x.map", "maps\\Vulcanic Uprising 1.2.2\\Vulcanic Uprising 1.2.2.map"})
        expect(command_line_text(t), true, "command_line_text", t);
    for (const char* t : {"x\" --mp-host 1 \"", "maps\\x\n", "\\\\server\\x.map", "http://x/y"})
        expect(command_line_text(t), false, "command_line_text", t);
    expect(command_line_text(std::string(261, 'a')), false, "command_line_text", "261 characters");
    // the compiler's file: compiled bytecode, a long or unclosed #include name
    expect(lgc_problem("// a map\r\n#include \"maps\\script\\header.lgc\"\r\nmain(){}\r\n").empty(), true, "lgc_problem", "a plain script");
    expect(lgc_problem(std::string("\x10\x00\x00\x00rest", 8)).empty(), false, "lgc_problem", "compiled (dword 0x10)");
    expect(lgc_problem("ab").empty(), false, "lgc_problem", "2 bytes");
    // group B: #include's file, judged where the compiler opens it (script_bounds.cpp)
    for (const char* n : {"maps\\script\\header.lgc", "maps\\Script\\menus.lgc", "maps\\l04\\pirates.lgc", "maps/script/x.lgc",
                          "mods\\.merged\\scripts\\night-lamps\\lamps.lgc", "maps\\my map\\x.txt"})
        expect(include_name(n), true, "include_name", n);
    for (const char* n : {"", "C:\\Windows\\win.ini", "\\\\server\\share\\x.lgc", "..\\..\\x.lgc", "maps\\..\\..\\x.lgc", "\\x.lgc",
                          "maps\\CON\\x.lgc", "maps\\nul.lgc", "maps\\x.lgc:stream", "http://x/y.lgc", "maps\\x\n.lgc"})
        expect(include_name(n), false, "include_name", n);
    expect(include_name("maps\\" + std::string(250, 'a')), true, "include_name", "255 characters");
    expect(include_name("maps\\" + std::string(260, 'a')), false, "include_name", "265 characters");
    expect(lgc_problem("#include \"" + std::string(2000, 'a') + "\"").empty(), true, "lgc_problem", "a long #include is the compiler's to stop");
    // group C: a file of the game's folder (FOpen, #include, a text object's file), devices, the string literal's measure
    for (const char* f : {"maps\\l01\\intro.txt", "maps\\script\\header.lgc", "maps\\my map\\data.csv"}) expect(game_file(f), true, "game_file", f);
    for (const char* f : {"maps\\safetest\\CON.txt", "maps\\nul", "maps\\COM1.dat", "maps\\aux\\x.txt", "C:\\Windows\\win.ini", "..\\x.txt",
                          "\\\\server\\x.txt", "maps\\lpt9.log"})
        expect(game_file(f), false, "game_file", f);
    expect(open_allowed("maps\\x\\CON.txt", "C:\\Game\\"), false, "open_allowed", "a device's name");
    expect(open_allowed("C:\\x\\nul", "C:\\Game\\"), false, "open_allowed", "nul in a local path");
    expect(open_allowed("maps\\console\\x.map", "C:\\Game\\"), true, "open_allowed", "a name that only starts like one");
    {
        const auto size = [](const std::string& s) { return string_literal_size(s.data(), s.data() + s.size()); };
        expect(size("\"abc\"") == 3, true, "string_literal_size", "abc");
        expect(size("\"a\\nb\"") == 3, true, "string_literal_size", "an escape is one");
        expect(size("\"a\\\r\nb\"") == 2, true, "string_literal_size", "a line continued is none");
        expect(size("\"a\nb\"") == 3, true, "string_literal_size", "over a line end");
        expect(size("\"a\\\"b\"") == 3, true, "string_literal_size", "an escaped quote");
        expect(size("\"" + std::string(5000, 'x')) == 5000, true, "string_literal_size", "never closed: to the source's end");
        expect(size("x\"abc\"") == 0, true, "string_literal_size", "not at a quote");
    }    // group B: the functions a script may call, as the game declares them (script_externs_table.h)
    expect(script_externs::known(79, 5), true, "known", "Action(5) 79");
    expect(script_externs::known(79, 4), false, "known", "Action(4) 79: one less than the engine takes");
    expect(script_externs::known(154, 1), true, "known", "Log(1) 154");
    expect(script_externs::known(172, 2), true, "known", "Printf(2) 172");
    expect(script_externs::known(192, 0) && script_externs::known(192, 1), true, "known", "192: LanReport(0), GetNetInfo(1)");
    expect(script_externs::known(193, 1), true, "known", "Send(1) 193, declared by export.lgc (LocoFix answers 193 as ArmyRole)");
    for (long long n : {0LL, 1LL, 0x1ELL, 0x1FLL, 0x20LL, 0x26LL, 0x28LL, 64LL, 255LL, 256LL, 79LL + 256LL, -177LL})
        expect(script_externs::known(n, 0) || script_externs::known(n, 1) || script_externs::known(n, 5), false, "known", std::to_string(n));
    // the game's own opens
    expect(open_allowed("maps\\x\\x.map", "C:\\Game\\"), true, "open_allowed", "relative");
    expect(open_allowed("C:\\Windows\\win.ini", "C:\\Game\\"), true, "open_allowed", "a local absolute path");
    expect(open_allowed("\\\\server\\share\\x.vid", "C:\\Game\\"), false, "open_allowed", "a share");
    expect(open_allowed("\\??\\UNC\\server\\x", "C:\\Game\\"), false, "open_allowed", "an NT path");
    expect(open_allowed("\\\\.\\PhysicalDrive0", "C:\\Game\\"), false, "open_allowed", "a device");
    expect(open_allowed("\\\\nas\\games\\Locoland\\maps\\x.map", "\\\\nas\\games\\Locoland\\"), true, "open_allowed", "the game's own share");
    expect(open_allowed("\\\\NAS\\Games\\Locoland\\maps/x.map", "\\\\nas\\games\\Locoland\\"), true, "open_allowed", "its own share, any case");
    expect(open_allowed("\\\\nas\\games\\Other\\x.map", "\\\\nas\\games\\Locoland\\"), false, "open_allowed", "another folder of the share");
    expect(open_allowed("\\\\nas\\games\\Locoland\\..\\x.map", "\\\\nas\\games\\Locoland\\"), false, "open_allowed", "out of it by ..");

    // -- the third review of 2026-12-17 --
    // C: an array's size, 1 to 65536, the script's values 1048576 at most
    for (long long n : {1LL, 256LL, 2048LL, 12288LL, 65536LL}) expect(array_problem(n, 100).empty(), true, "array_problem", std::to_string(n));
    for (long long n : {0LL, -1LL, -2147483647LL - 1, 65537LL, 0x7fffffffLL})
        expect(array_problem(n, 100).empty(), false, "array_problem", std::to_string(n));
    expect(array_problem(65536, 1048576 - 65536).empty(), true, "array_problem", "to the values' limit exactly");
    expect(array_problem(65536, 1048576 - 65535).empty(), false, "array_problem", "one value past it");
    // A: the compiled code read through once - whole instructions, jumps to instruction starts, variables of the script
    {
        const auto code = [](std::initializer_list<int> bytes, int vars = 4) {
            std::vector<uint8_t> c;
            for (int b : bytes) c.push_back(static_cast<uint8_t>(b));
            return code_problem(c.data(), static_cast<int>(c.size()), vars);
        };
        expect(code({}).empty(), true, "code_problem", "no code");
        expect(code({0x01, 7, 0, 0, 0, 0x03}).empty(), true, "code_problem", "push 7; op");
        expect(code({0x02, 'a', 'b', 0, 0x03}).empty(), true, "code_problem", "a text, NUL-ended");
        expect(code({0x01, 7, 0, 0}).empty(), false, "code_problem", "a push cut short");
        expect(code({0x02, 'a', 'b'}).empty(), false, "code_problem", "a text with no NUL");
        expect(code({0x18, 4, 0, 0, 0, 0x03}).empty(), true, "code_problem", "a jump to the next instruction (pc+1+4)");
        expect(code({0x18, 5, 0, 0, 0, 0x03}).empty(), true, "code_problem", "a jump to the code's end (pc+1+5 = 6)");
        expect(code({0x18, 0, 0, 0, 0, 0x03}).empty(), false, "code_problem", "a jump into an instruction");
        expect(code({0x1c, 0xfe, 0xff, 0xff, 0xff, 0x03}).empty(), false, "code_problem", "a jump before the code");
        expect(code({0x1e, 0, 0, 0, 0, 0x03}).empty(), true, "code_problem", "a call to 0");
        expect(code({0x1e, 3, 0, 0, 0, 0x03}).empty(), false, "code_problem", "a call into an instruction");
        expect(code({0x1e, 0x00, 0x10, 0, 0}).empty(), false, "code_problem", "a call past the code");
        expect(code({0x20, 3, 0, 0, 0}).empty(), true, "code_problem", "the 4th of 4 variables");
        expect(code({0x20, 4, 0, 0, 0}).empty(), false, "code_problem", "the 5th of 4");
        expect(code({0x26, 0xff, 0xff, 0xff, 0xff}).empty(), false, "code_problem", "variable -1");
        expect(code({0x27, 1, 0, 0, 0, 9, 0x03}).empty(), true, "code_problem", "0x27: 6 bytes");
        expect(code({0x27, 1, 0, 0, 0}).empty(), false, "code_problem", "0x27 cut short");
        // a statement's end carries its line (4 bytes): x = 5; as the compiler makes it, its line 0x21 a byte that is no variable's
        expect(code({0x01, 5, 0, 0, 0, 0x26, 1, 0, 0, 0, 0x19, 0x21, 0x9e, 0, 0, 0x03}).empty(), true, "code_problem", "0x19 with its line");
        expect(code({0x19, 0, 0}).empty(), false, "code_problem", "0x19 cut short");
    }
    // A: the values each extern takes (the interpreter's check before a call): the engine's own count
    {
        const auto pops = [](int number) {
            for (const script_externs::Extern& e : script_externs::TABLE)
                if (e.number == number) return static_cast<int>(e.pops);
            return -1;
        };
        expect(pops(79) == 5, true, "pops", "Action 79: 5");
        expect(pops(82) == 5, true, "pops", "AddCommand 82: 5");
        expect(pops(97) == 2, true, "pops", "SetCommands 97: 2");
        expect(pops(96) == 1, true, "pops", "GetCommands 96: 1");
        expect(pops(81) == 1 && pops(210) == 1 && pops(211) == 1, true, "pops", "81, 210, 211: 1");
        expect(pops(192) == 0, true, "pops", "192: 0 (LanReport, GetNetInfo)");
        expect(pops(196) == 0 && pops(197) == 0 && pops(248) == 0, true, "pops", "answered by nobody: 0");
        bool sane = true;
        for (const script_externs::Extern& e : script_externs::TABLE) sane = sane && e.pops >= 0 && e.pops <= 12;
        expect(sane, true, "pops", "every extern 0 to 12");
        expect(script_externs::pops(79) == pops(79) && script_externs::pops(64) == -1, true, "pops", "the header's own: as the table, -1 for none");
    }
    // A: the armies' functions (army_roles.cpp answers 193-195, export.lgc's unanswered Send / Receive / SetNet there):
    // the values each takes and gives, as `if(ArmyRole(a,0)==1)`, `ArmyAddMoney(PlayerArmy(0),1)` and
    // `ArmyAddMoney(SaluteArmy(unit),1)` (armies.lgc, ai_default_event.lgc) use them
    {
        using namespace script_externs;
        expect(pops(193) == 2 && pops(194) == 1 && pops(195) == 1, true, "armies", "ArmyRole 2, PlayerArmy 1, SaluteArmy 1 taken");
        expect(known(193, 2) && known(194, 1) && known(195, 1), true, "armies", "the calls compile with their own counts");
        expect(known(193, 0) || known(193, 3) || known(194, 2) || known(195, 0) || known(195, 2), false, "armies",
               "a count neither the armies' nor export.lgc's: refused at compile");
        // the stack as the interpreter sees it: B values below the call's arguments
        const int B = 7;
        expect(missing(193, 2) == 0 && stack_change_ok(193, B + 2, B + 1), true, "armies",
               "ArmyRole(a,0) as a value: both arguments above the frame, two taken, one given");
        expect(missing(194, 1) == 0 && stack_change_ok(194, B + 1, B + 1), true, "armies", "PlayerArmy(0): one taken, one given");
        expect(missing(195, 1) == 0 && stack_change_ok(195, B + 1, B + 1), true, "armies", "SaluteArmy(unit): one taken, one given");
        // export.lgc's declarations of the same numbers with fewer values: the interpreter puts copies in their place
        expect(missing(193, 1) == 1, true, "armies", "Send(x) at 193: one value short - a copy, not the frame's slot");
        expect(missing(194, 0) == 1, true, "armies", "Receive() at 194: one value short - a copy");
        // the check after the call: what the unfixed table (0 taken) called wrong, and what is wrong now
        expect(stack_change_ok(193, B + 2, B + 2) || stack_change_ok(193, B + 2, B + 3), false, "armies",
               "ArmyRole leaving its arguments (the unfixed table's view: 0 taken), or giving two: said in LocoFix.log");
        expect(stack_change_ok(193, B + 2, B), true, "armies",
               "giving none passes the check after the call (0 or 1 for every function): a value used then is short at the next operation");
        expect(stack_change_ok(194, B + 1, B + 2), false, "armies", "PlayerArmy giving two: said");
    }
    // B: act 74 to an engine - var2 and var3 0 or points of the rail map
    {
        ActCall c = act(74, 0x7000, 0x41414141, 0);
        expect(act_problem(c).empty(), true, "act_problem", "74, rail points judged by the caller as fine");
        c.rail_ok[0] = false;
        expect(act_problem(c).empty(), false, "act_problem", "74, var2 no rail point");
        c.rail_ok[0] = true;
        c.rail_ok[1] = false;
        expect(act_problem(c).empty(), false, "act_problem", "74, var3 no rail point");
    }
    // 10/14: Load and MenuLoad - a file of the game's folder (the menu's, the missions', a campaign's map)
    for (const char* f : {"maps\\menu.map", "maps\\l01\\l01.map", "maps\\Vulcanic Uprising 1.2.2\\Vulcanic Uprising 1.2.2.map",
                          "maps\\custom_story\\alternative_story\\SHEN-KA-DOO\\SHEN-KA-DOO.map"})
        expect(game_file(f), true, "game_file", f);
    for (const char* f : {"\\\\server\\share\\x.map", "C:\\x.map", "maps\\..\\..\\x.map", "maps\\CON.map", "http://x/y.map", "\\??\\C:\\x.map"})
        expect(game_file(f), false, "game_file", f);

    disk();

    std::printf("%d of %d checks %s\n", g_checked - g_failed, g_checked, g_failed ? "agree - FAILED" : "agree");
    return g_failed ? 1 : 0;
}
