// Tests of src/LocoFix/mp_files.h, the pure part of the files a network match compares by name: the lists' text and
// its parser (with the other side's text as an attacker would write it), the comparison, whose copy is changed, the
// words and their fit on the MULTIPLAYER page, the scripts' includes. Built and run by tools/test_mp_files.py.
#include "../src/LocoFix/mp_files.h"

#include <cstdio>
#include <string>
#include <vector>

namespace {

int g_failed = 0, g_checks = 0;
void check(bool ok, const char* what, const std::string& more = std::string()) {
    ++g_checks;
    if (ok) return;
    ++g_failed;
    std::printf("FAIL %s %s\n", what, more.c_str());
}

using namespace mp_files;

Entry e(const std::string& name, uint32_t size, uint32_t hash, char state) {
    Entry x;
    x.name = name, x.size = size, x.hash = hash, x.state = state;
    return x;
}
Group group(const std::string& id, std::vector<Entry> files) {
    Group g;
    g.id = id;
    g.files = std::move(files);
    g.total = g.files.size();
    return g;
}
const Text english = [](const char*, const char* text) { return std::string(text); };

void round_trip() {
    const std::vector<Group> groups = {
        group("scripts", {e("maps\\script\\constants.lgc", 4658, 0x4313d929, AS_INSTALLED), e("maps\\script\\my file:%.lgc", 12, 1, NOT_OURS)}),
        group("map", {e("maps\\pvp\\pvp.map", 123456, 0xdeadbeef, CHANGED)}),
        group("modlist", {e("mods\\\xe0\xe1\xe2", 7, 0xffffffff, UNKNOWN)}),   // a name in another code page
    };
    const std::string text = encode(groups);
    std::vector<Group> back;
    std::string why;
    check(parse(text, back, &why), "round trip parses", why);
    check(back.size() == 3 && back[0].files.size() == 2 && back[0].files[1].name == "maps\\script\\my file:%.lgc", "a name with a space, ':' and '%'");
    check(back.size() == 3 && back[2].files[0].name == "mods\\\xe0\xe1\xe2" && back[2].files[0].hash == 0xffffffff, "bytes over 0x7e");
    check(back.size() == 3 && back[1].files[0].state == CHANGED && back[1].files[0].size == 123456, "size and state");
    for (char c : text) check(c >= 0x20 && c <= 0x7e, "the text is printable ASCII");
    // the room: a part only, and the header says so
    std::vector<Entry> many;
    for (int i = 0; i < 300; ++i) many.push_back(e("maps\\script\\file" + std::to_string(i) + ".lgc", 1, 1, AS_INSTALLED));
    const std::string part = encode({group("scripts", many)}, 2000);
    check(part.size() <= 2000, "the room is kept", std::to_string(part.size()));
    check(parse(part, back, &why) && back.size() == 1 && back[0].files.size() < 300 && back[0].total == 300 && !back[0].whole(),
          "a part says it is one", why);
    // pieces give the text back; the longest entry (a name of MAX_NAME bytes, all escaped) fits a line of the menu
    std::string joined;
    for (const std::string& p : pieces(text, 80)) {
        check(p.size() <= 80, "a piece fits");
        joined += (joined.empty() ? "" : " ") + p;
    }
    check(joined == text, "the pieces joined are the text");
    const std::string longest = encode({group("map", {e(std::string(MAX_NAME + 50, '\xe0'), 4294967295u, 0xffffffff, UNKNOWN)})});
    check(longest.size() <= 512 - 16, "the longest entry fits a menu line", std::to_string(longest.size()));
    check(parse(longest, back, &why) && back.size() == 1 && back[0].files[0].name.size() <= MAX_NAME, "a long name goes cut", why);
}

void hostile() {
    std::vector<Group> out;
    const char* bad[] = {
        "G:scripts:1:1",                                    // fewer entries than said
        "G:secrets:0:0",                                    // a group not known
        "G:scripts:0:0 G:scripts:0:0",                      // a group twice
        "G:scripts:1:1 a:1:00000001:i extra",               // a token after the entries that is no header
        "G:scripts:2:2 a:1:00000001:i a:1:00000002:i",      // a name twice
        "G:scripts:1:1 A:1:00000001:i a",                   // trailing junk
        "G:scripts:1:1 a:1:0000001:i",                      // a hash of 7 digits
        "G:scripts:1:1 a:1:0000000g:i",                     // not hex
        "G:scripts:1:1 a:-1:00000001:i",                    // a negative size
        "G:scripts:1:1 a:99999999999:00000001:i",           // a size over 32 bits
        "G:scripts:1:1 a:4294967296:00000001:i",            // 2^32
        "G:scripts:1:1 a:1:00000001:z",                     // a state not known
        "G:scripts:1:1 a:1:00000001:ii",                    // a state of two letters
        "G:scripts:1:1 %0A:1:00000001:i",                   // a control byte in a name
        "G:scripts:1:1 %:1:00000001:i",                     // a lone '%'
        "G:scripts:1:1 %4:1:00000001:i",                    // '%' and one digit
        "G:scripts:1:1 :1:00000001:i",                      // an empty name
        "G:scripts:1:1 a:1:00000001",                       // three fields
        "G:scripts:1:1 a:1:00000001:i:x",                   // five
        "G:scripts:1025:1025",                              // over MAX_ENTRIES
        "G:scripts:2:1",                                    // more sent than it has
        "G:scripts:1:1  a:1:00000001:i",                    // two spaces
        "G:scripts::1",                                     // no count
        "G:scripts:01:1 a:1:00000001:i x",                  // the count read as 1, then junk
        "H:scripts:0:0",                                    // not a header
        " G:scripts:0:0",                                   // a leading space
    };
    for (const char* t : bad) {
        std::string why;
        const bool ok = parse(t, out, &why);
        check(!ok && out.empty(), "a hostile list is refused", t);
    }
    // a name over MAX_NAME
    std::string big = "G:map:1:1 " + std::string(MAX_NAME + 1, 'a') + ":1:00000001:i";
    check(!parse(big, out), "a name too long");
    std::string fit = "G:map:1:1 " + std::string(MAX_NAME, 'a') + ":1:00000001:i";
    check(parse(fit, out) && out.size() == 1, "a name of MAX_NAME");
    // more entries in all than MAX_TOTAL
    std::string all;
    for (int g = 0; g < 3; ++g) {
        const char* ids[] = {"scripts", "pictures", "map"};
        all += (all.empty() ? "" : " ") + std::string("G:") + ids[g] + ":1000:1000";
        for (int i = 0; i < 1000; ++i) all += " f" + std::to_string(i) + ":1:00000001:i";
    }
    check(!parse(all, out) && out.empty(), "more than MAX_TOTAL entries");
    // the length bound before anything is split
    check(!parse(std::string(MAX_TEXT + 1, 'a'), out), "a text over MAX_TEXT");
    // random bytes never crash the parser, and never pass with a control byte in a name
    uint32_t r = 12345;
    for (int n = 0; n < 20000; ++n) {
        std::string t = n % 2 ? "G:scripts:1:1 " : "";
        const int len = static_cast<int>(r % 40);
        for (int i = 0; i < len; ++i) {
            r = r * 1103515245u + 12345u;
            const char alphabet[] = "G:scripts:0123456789abcdef% i?xc\x01\xff";
            t += alphabet[(r >> 16) % (sizeof alphabet - 1)];
        }
        if (parse(t, out))
            for (const Group& g : out)
                for (const Entry& x : g.files)
                    for (unsigned char c : x.name) check(c >= 0x20 && c != 0x7f, "no control byte passes", t);
    }
    check(parse("", out) && out.empty(), "an empty list is none");
}

void comparison() {
    const Group mine = group("scripts", {e("a.lgc", 1, 1, AS_INSTALLED), e("b.lgc", 1, 2, CHANGED), e("c.lgc", 1, 3, AS_INSTALLED),
                                         e("x.lgc", 1, 9, NOT_OURS)});
    const Group theirs = group("scripts", {e("A.lgc", 1, 1, AS_INSTALLED), e("b.lgc", 1, 5, AS_INSTALLED), e("d.lgc", 1, 4, AS_INSTALLED)});
    const std::vector<Item> items = compare(mine, theirs);
    int only_mine = 0, only_theirs = 0, different = 0;
    for (const Item& i : items) (i.kind == ONLY_MINE ? only_mine : i.kind == ONLY_THEIRS ? only_theirs : different)++;
    check(items.size() == 4 && only_mine == 2 && only_theirs == 1 && different == 1, "only here, only there, different; names case-blind");
    check(whose(items) == BOTH, "b changed here, c (installed) missing there: both");
    // the Discord report's case: both as installed, the same names, other contents
    const std::vector<Item> clean = compare(group("scripts", {e("maps\\script\\constants.lgc", 4658, 1, AS_INSTALLED)}),
                                            group("scripts", {e("maps\\script\\constants.lgc", 4674, 2, AS_INSTALLED)}));
    check(whose(clean) == NEITHER, "two clean copies that differ: neither's doing");
    const std::vector<Item> theirs_changed = compare(group("scripts", {e("t.lgc", 1, 1, AS_INSTALLED)}),
                                                     group("scripts", {e("t.lgc", 1, 2, CHANGED)}));
    check(whose(theirs_changed) == THEIRS, "the other copy changed");
    const std::vector<Item> extra_here = compare(group("scripts", {e("mod.lgc", 1, 1, NOT_OURS)}), group("scripts", {}));
    check(whose(extra_here) == MINE, "a file not of the install here: this copy");
    const std::vector<Item> lost_here = compare(group("scripts", {}), group("scripts", {e("header.lgc", 1, 1, AS_INSTALLED)}));
    check(whose(lost_here) == MINE, "a file of the install missing here: this copy");
    const std::vector<Item> unknown = compare(group("scripts", {e("a.lgc", 1, 1, UNKNOWN)}), group("scripts", {e("a.lgc", 1, 2, UNKNOWN)}));
    check(whose(unknown) == NOT_KNOWN, "no lists: not known");
    // a part only: no "only" on the side whose list is cut
    Group cut = group("scripts", {e("a.lgc", 1, 1, AS_INSTALLED)});
    cut.total = 5;
    check(compare(group("scripts", {e("a.lgc", 1, 1, AS_INSTALLED), e("b.lgc", 1, 1, AS_INSTALLED)}), cut).empty(),
          "a file the cut list may not have sent is not 'only here'");
    check(whose_by_state(group("langscripts", {e("lang\\ru\\maps\\script\\constants.lgc", 1, 1, CHANGED)}),
                         group("langscripts", {e("lang\\en\\maps\\script\\constants.lgc", 1, 2, AS_INSTALLED)})) == MINE,
          "the language pack's scripts: whose by state");
}

void words() {
    std::vector<Item> items;
    for (const char* n : {"maps\\script\\train.lgc", "maps\\script\\a.lgc", "maps\\script\\b.lgc", "maps\\script\\c.lgc", "maps\\script\\d.lgc"}) {
        Item i;
        i.name = n;
        i.mine = e(n, 1, 1, AS_INSTALLED);
        i.theirs = e(n, 1, 2, CHANGED);
        items.push_back(i);
    }
    const Words w = words_for("scripts", items, whose(items), english);
    check(w.what == "The other player's game has changed scripts: maps\\script\\train.lgc, maps\\script\\a.lgc, maps\\script\\b.lgc and 2 more.",
          "the words: whose, the first three, and N more", w.what);
    check(w.todo.find("other player's computer") != std::string::npos, "the other's computer: Setup there", w.todo);
    check(w.cause.find("mod or a map") != std::string::npos, "the likely cause", w.cause);
    const Words clean = words_for("scripts", {items[0]}, NEITHER, english);
    check(clean.what.find("both are as Setup installed them") != std::string::npos && clean.cause.find("Not your doing") != std::string::npos &&
              clean.todo.empty(),
          "clean copies: no blame, no Setup", clean.what + " / " + clean.cause);
    const Words map = words_for("map", {items[0]}, MINE, english);
    check(map.todo.find("same copy of the map") != std::string::npos, "the map: the same copy");
    Item only_here, only_there, other;
    only_here.name = "mods\\a", only_here.kind = ONLY_MINE;
    only_there.name = "mods\\b", only_there.kind = ONLY_THEIRS;
    other.name = "mods\\c", other.kind = DIFFERENT;
    const Words mods = words_for_mods({only_here, only_there, other}, english);
    check(mods.what == "Mods only in your game: mods\\a. Mods only in the other player's game: mods\\b. Mods in another version: mods\\c.",
          "the mods named", mods.what);
    // a name from the other side is never a format, never a placeholder
    check(fill("Your %1: %2.", "%2 %s %n", "x") == "Your %2 %s %n: x.", "a name is put in as it is");
    // a translation's text for a key
    const Text polish = [](const char* key, const char* english_text) {
        return std::string(key) == "MpFilesTheirs" ? std::string("Gra drugiego gracza ma zmienione %1: %2.") : std::string(english_text);
    };
    check(words_for("scripts", {items[0]}, THEIRS, polish).what == "Gra drugiego gracza ma zmienione scripts: maps\\script\\train.lgc.",
          "the pack's sentence");
}

// 606: the same mods, numbered differently - the words by this game's own numbering, nothing from the other side but
// its list (its merged objects.res there or not)
void numbering() {
    Item objects, table;
    objects.name = "mods\\.merged\\objects.res", objects.kind = DIFFERENT;
    table.name = "mods\\.merged\\numbers.tsv", table.kind = DIFFERENT;
    check(numbering_case({objects, table}, false) == NOT_PLAIN, "not plain: told to delete");
    check(numbering_case({objects, table}, true) == PLAIN_THEIRS_DIFFERS, "plain, objects.res differs: the other is told");
    check(numbering_case({table}, true) == PLAIN, "plain, objects.res agrees: numbering is not the cause");
    const Words mine = words_for_mods({}, english, NOT_PLAIN);
    check(mine.todo.find("numbers.tsv in mods\\.merged") != std::string::npos && mine.todo.find("delete") != std::string::npos,
          "the one file to delete", mine.todo);
    check(mine.cause.find("Bare numbers") != std::string::npos, "what the deletion costs", mine.cause);
    const std::string page = fit(mine.all(), PAGE_WIDTH, PAGE_LINES);
    check(page == mine.what + " " + mine.todo + " " + mine.cause, "all three sentences on the page", page);
    // plain here, objects.res differs: likeliest the other's numbering, but an icon atlas one side could not read differs
    // too - so a hint at the other page ("if ... says"), never "delete" as a step here, and today's what-to-do beside it
    const Words theirs = words_for_mods({}, english, PLAIN_THEIRS_DIFFERS);
    check(theirs.what.find("If the other player's page") != std::string::npos && theirs.what.find("Its page says") == std::string::npos,
          "the other page only as a hint", theirs.what);
    check(theirs.todo == words_for_mods({}, english).todo, "today's what to do beside it", theirs.todo);
    check(theirs.cause.empty() && theirs.todo.find("delete") == std::string::npos, "nothing to delete here", theirs.todo);
    check(fit(theirs.all(), PAGE_WIDTH, PAGE_LINES) == theirs.what + " " + theirs.todo, "both sentences on the page");
    // both plain and objects.res differs, seen from each side: the same words on both, neither told to delete
    const Numbering a_side = numbering_case({objects, table}, true), b_side = numbering_case({objects}, true);
    check(a_side == PLAIN_THEIRS_DIFFERS && b_side == PLAIN_THEIRS_DIFFERS &&
              words_for_mods({}, english, a_side).all() == words_for_mods({}, english, b_side).all(),
          "both plain, objects.res differs: the same hint on both sides");
    const Words both = words_for_mods({}, english, PLAIN);
    check(both.what == "The two games merged their mods differently.", "both plain: today's words", both.what);
    check(words_for_mods({}, english).what == both.what, "not known (another cause): today's words");
    Item only_here;
    only_here.name = "mods\\a", only_here.kind = ONLY_MINE;
    check(words_for_mods({only_here}, english, NOT_PLAIN).what == "Mods only in your game: mods\\a.", "a mod list that differs comes first");
}
void page() {
    const std::vector<std::string> s = {
        "The other player's game has changed scripts: maps\\script\\train.lgc.",
        "Run Setup again on the other player's computer: it puts the game's own files back; maps, scores and progress stay.",
        "Probably a mod or a map copied over the game's files.",
    };
    const std::string t = fit(s, PAGE_WIDTH, PAGE_LINES);
    const std::vector<std::string> lines = wrap(t, PAGE_WIDTH);
    check(lines.size() <= PAGE_LINES, "the page's lines", std::to_string(lines.size()));
    for (const std::string& l : lines) check(l.size() <= PAGE_WIDTH, "a line's width", l);
    check(t.find("Run Setup") != std::string::npos, "what to do is on the page", t);
    const std::string long_one = fit({std::string(400, 'x')}, PAGE_WIDTH, PAGE_LINES);
    const std::vector<std::string> ll = wrap(long_one, PAGE_WIDTH);
    check(ll.size() <= PAGE_LINES && long_one.size() >= 3 && long_one.compare(long_one.size() - 3, 3, "...") == 0, "a sentence too long is cut",
          long_one);
}

void scripts() {
    const std::string text = "#include \"maps\\script\\export.lgc\"\r\n"
                             "// #include \"maps\\script\\TrainsTactDeclares.lgc\" //?\r\n"
                             "#include   \"maps/script/Header.lgc\"\n"
                             "#include <nothing>\n"
                             "#INCLUDE \"maps\\script\\x.lgc\"\n"
                             "#include \"no end\n";
    const std::vector<std::string> inc = includes(text);
    check(inc.size() == 4, "includes: commented out too, any case, no <>", std::to_string(inc.size()));
    std::string p = "maps/script/Header.lgc";
    check(game_path(p) && p == "maps\\script\\header.lgc", "a path made the game folder's", p);
    for (const char* bad : {"..\\x.lgc", "c:\\x.lgc", "\\x.lgc", "maps\\..\\..\\x.lgc", "maps\\\\x.lgc", ""}) {
        std::string q = bad;
        check(!game_path(q), "a path out of the game folder", bad);
    }
    std::string dot = ".\\maps\\a.lgc";
    check(game_path(dot) && dot == "maps\\a.lgc", "a leading .\\");
    const std::vector<std::string> v = variants("maps\\script\\wholes_citadel.lgc");
    check(v.size() == 2 && v[0] == "maps\\script\\wholes_citadel_on.lgc" && v[1] == "maps\\script\\wholes_citadel_beside.lgc" &&
              variants("x.txt").empty(),
          "the files LocoFix opens in a name's place");
}

// test_mp_files.exe --fit <file>: the sentences of the file (a line each, the pack's bytes) as the page shows them -
// "lines <n>" and the page's text.
int fit_main(const char* path) {
    FILE* f = nullptr;
    if (fopen_s(&f, path, "rb") != 0 || !f) return 2;
    std::string data;
    char buf[4096];
    for (size_t n; (n = std::fread(buf, 1, sizeof buf, f)) > 0;) data.append(buf, n);
    std::fclose(f);
    std::vector<std::string> sentences;
    for (size_t a = 0; a < data.size();) {
        size_t b = data.find('\n', a);
        if (b == std::string::npos) b = data.size();
        std::string s = data.substr(a, b - a);
        while (!s.empty() && s.back() == '\r') s.pop_back();
        if (!s.empty()) sentences.push_back(s);
        a = b + 1;
    }
    const std::string page = fit(sentences, PAGE_WIDTH, PAGE_LINES);
    std::printf("lines %u\n%s\n", static_cast<unsigned>(wrap(page, PAGE_WIDTH).size()), page.c_str());
    return 0;
}

// 622: mods\.merged's files as mp_mods_group lists them (merged_compared) - a file left being written (<file>.<process>.new)
// by a game that ended on one side only, and the build mode's pages, do not make the two lists differ.
void merged_files() {
    const auto listed = [](const std::vector<std::string>& names) {
        std::vector<Entry> files;
        for (const std::string& n : names)
            if (merged_compared(n)) files.push_back(e("mods\\.merged\\" + n, 100, 7, NOT_OURS));
        return group("mods", files);
    };
    const std::vector<std::string> theirs = {"objects.res", "numbers.tsv", "guns.tsv"};
    const std::vector<std::string> mine = {"objects.res", "OBJECTS.RES.1234.new", "numbers.tsv", "guns.tsv", "guns.tsv.88.NEW",
                                           "x.new", "shiftb_mods1.txt", "shiftb_place2.txt"};
    check(compare(listed(mine), listed(theirs)).empty(), "a file being written and the build mode's pages: the lists compare equal");
    check(!merged_compared("objects.res.1234.new") && !merged_compared("a.NEW") && !merged_compared("shiftb_place.txt"),
          "left out: *.new in any case, the pages");
    check(merged_compared("objects.res") && merged_compared("new") && merged_compared(".new.tsv") && merged_compared("shiftb_mods.tsv") &&
              merged_compared("renew"),
          "kept: the files the game reads, a name only like them");
    check(compare(listed({"objects.res"}), listed({"objects.res", "zz.tsv"})).size() == 1, "a real file only there still differs");
}

// 633: a renumbered copy of a map's script a build before 633 left in mods\.merged\scripts\'s top folder is removed at
// the start (old_script_copy), the joined scripts' level.lgc and check.lgc and anything not a script are not; the copies
// are written to a dot folder of mods\.merged that no list a match compares reads.
void script_copies() {
    const std::vector<std::string> left = {"level.lgc", "check.lgc", "LEVEL.LGC", "maps_zzren_zzren.lgc", "maps_my map_x.lgc",
                                           "c__games_x_maps_a_a.lgc", "notes.txt", "level.lgc.1234.new", "lgc"};
    std::vector<std::string> removed;
    for (const std::string& n : left)
        if (old_script_copy(n)) removed.push_back(n);
    check(removed == std::vector<std::string>{"maps_zzren_zzren.lgc", "maps_my map_x.lgc", "c__games_x_maps_a_a.lgc"},
          "a leftover copy in mods\\.merged\\scripts\\ is removed, the joined level.lgc / check.lgc and other files are not");
    const std::string copies = SCRIPT_COPIES;
    check(copies.compare(0, 14, "mods\\.merged\\.") == 0 && copies.back() == '\\' && copies.find("scripts") == std::string::npos,
          "the copies' folder: a dot folder of mods\\.merged, not under the joined scripts");
}
}  // namespace

int main(int argc, char** argv) {
    if (argc == 3 && std::string(argv[1]) == "--fit") return fit_main(argv[2]);
    round_trip();
    hostile();
    comparison();
    words();
    numbering();
    page();
    scripts();
    merged_files();
    script_copies();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed ? 1 : 0;
}
