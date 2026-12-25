// The lines of the limits all mods share (src/LocoFix/mods_limits.h, change 599) and the icon places running out
// (mod_icons.h plan_icons: the types that found them taken), without the game: tools/test_mods_limits.py builds and runs it.
#include "../src/LocoFix/mod_icons.h"
#include "../src/LocoFix/mods_limits.h"

#include <cstdio>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

namespace {

int g_failed = 0;

void same(const std::string& what, const std::string& got, const std::string& want) {
    if (got == want) {
        std::printf("ok: %s\n", what.c_str());
        return;
    }
    std::printf("FAILED: %s\n  got:  %s\n  want: %s\n", what.c_str(), got.c_str(), want.c_str());
    ++g_failed;
}

void numbers() {
    std::vector<std::pair<std::string, int>> n;
    for (int k = 0; k < 700; ++k) n.emplace_back((k < 120 ? "gone:t" : "here:t") + std::to_string(k), 1300 + k);
    const mods_limits::NumbersUse u = mods_limits::numbers_use(n, {"here"}, 748);
    same("numbers: taken, unused", std::to_string(u.taken) + " " + std::to_string(u.unused), "700 120");
    same("numbers: nearly full (over nine tenths)", mods_limits::nearly_full(u) ? "yes" : "no", "yes");
    same("numbers: the line, nearly full",
         mods_limits::numbers_line(u),
         "object numbers: 700 of 748 taken, 120 of them held by mods not in use (numbers.tsv keeps a number for every name once "
         "given one, so a map saved with that mod finds its objects again) - 48 left");
    n.resize(300);
    const mods_limits::NumbersUse low = mods_limits::numbers_use(n, {"gone", "here"}, 748);
    same("numbers: the line, room left", mods_limits::numbers_line(low), "object numbers: 300 of 748 taken");
    same("numbers: not nearly full", mods_limits::nearly_full(low) ? "yes" : "no", "no");
    n.clear();
    for (int k = 0; k < 748; ++k) n.emplace_back("here:t" + std::to_string(k), 1300 + k);
    same("numbers: the line, none left", mods_limits::numbers_line(mods_limits::numbers_use(n, {"here"}, 748)),
         "object numbers: 748 of 748 taken - none left: a mod with a new type is not loaded");
}

void lines() {
    std::vector<std::string> names;
    for (int k = 1; k <= 23; ++k) names.push_back("m:c" + std::to_string(k));
    const std::string first20 = "m:c1, m:c2, m:c3, m:c4, m:c5, m:c6, m:c7, m:c8, m:c9, m:c10, m:c11, m:c12, m:c13, m:c14, m:c15, m:c16, "
                                "m:c17, m:c18, m:c19, m:c20";
    same("coloured pictures: none", mods_limits::coloured_pictures_line(0, size_t{32} << 20, 16),
         "coloured pictures: 0.0 MB of 32 (the pictures loaded apart for the mods' colours, all mods; 16 colours of one picture at most)");
    same("coloured pictures: 3 KB rounds up", mods_limits::coloured_pictures_line(3 * 1024, size_t{32} << 20, 16),
         "coloured pictures: 0.1 MB of 32 (the pictures loaded apart for the mods' colours, all mods; 16 colours of one picture at most)");
    same("coloured pictures: 23.3 MB", mods_limits::coloured_pictures_line(24396184, size_t{32} << 20, 16),
         "coloured pictures: 23.3 MB of 32 (the pictures loaded apart for the mods' colours, all mods; 16 colours of one picture at most)");
    same("coloured pictures: the cap as given (636)", mods_limits::coloured_pictures_line(0, size_t{32} << 20, 8),
         "coloured pictures: 0.0 MB of 32 (the pictures loaded apart for the mods' colours, all mods; 8 colours of one picture at most)");
    same("icon places: taken, none left out", mods_limits::icon_places_line(12, 74, {}), "icon places: 12 of 74 taken");
    same("icon places: one left out", mods_limits::icon_places_line(74, 74, {"m:c1"}),
         "icon places: 74 of 74 taken - m:c1 keeps its weapon's icon (the places go to the types the editor's palette offers, in the "
         "order the mods are applied)");
    same("icon places: 23 left out, 20 named", mods_limits::icon_places_line(74, 74, names),
         "icon places: 74 of 74 taken - " + first20 + " and 3 more keep their weapon's icon (the places go to the types the editor's "
         "palette offers, in the order the mods are applied)");
    same("a mod's icons, all", mods_limits::mod_icons_line("a", 7, 7), "a: icons: 7 of its 7 offered types");
    same("a mod's icons, some", mods_limits::mod_icons_line("k", 4, 7),
         "k: icons: 4 of its 7 offered types - the others keep their weapon's icon (icon places, below)");
    same("a mod's icons, none", mods_limits::mod_icons_line("l", 0, 7),
         "l: icons: 0 of its 7 offered types - all keep their weapon's icon (icon places, below)");
    same("palette icon: no place", mods_limits::palette_reason("", true), "no icon place left");
    same("palette icon: linked", mods_limits::palette_reason("m:car", false), "linked on m:car, whose icon it shows on the state bar");
}

// Five offered types of two mods, three places: the first three get frames, the last two come back in `over` and their
// weapons are left as they were.
void places() {
    mods_merge::Res res;
    res.weapons.assign(2, std::string(0x44, '\0'));   // the game's two
    std::vector<std::tuple<std::string, std::string, int>> added;
    for (int k = 0; k < 5; ++k) {
        mods_merge::Object ob;
        ob.nvid = 1300 + k;
        ob.fixed.assign(mods_merge::OBJ_FIXED, '\0');
        res.weapons.push_back(std::string(0x44, '\0'));   // each its own weapon (a mod's)
        mod_icons::set_fixed_int(ob, 0x34, static_cast<int>(res.weapons.size()) - 1);
        res.objects.push_back(ob);
        added.emplace_back(k < 3 ? "a" : "b", "t" + std::to_string(k), ob.nvid);
    }
    std::vector<mod_icons::IconPlan> shared, over;
    const auto plans = mod_icons::plan_icons(res, 2, added, 54, 3, [](const std::string&) { return false; }, [](int) { return true; },
                                             [](int) { return true; }, &shared, &over);
    std::string got;
    for (const auto& p : plans) got += p.folder + ":" + p.id + "=" + std::to_string(p.frame) + " ";
    got += "| ";
    for (const auto& p : over) got += p.folder + ":" + p.id + "=" + std::to_string(p.frame) + " ";
    same("plan_icons: three places, five offered", got, "a:t0=54 a:t1=55 a:t2=56 | b:t3=-1 b:t4=-1 ");
    same("plan_icons: the last two weapons keep their frame 0",
         std::to_string(mods_merge::u32(res.weapons[5], 0x38)) + " " + std::to_string(mods_merge::u32(res.weapons[6], 0x38)), "0 0");
    std::vector<mod_icons::IconPlan> none;
    mods_merge::Res again = res;
    const auto plain = mod_icons::plan_icons(again, 2, added, 54, 3, [](const std::string&) { return false; }, [](int) { return true; },
                                             [](int) { return true; });
    same("plan_icons: without `over` the same plan", std::to_string(plain.size()), "3");
}

std::string hex(uint32_t v) {
    char b[16];
    std::snprintf(b, sizeof b, "%08X", v);
    return b;
}

// A palette sprite file of one frame, 2 x 1: palette 1 (128, 128, 128), palette 2 (64, 96, 32); `flags` its HEAD's.
std::string two_pixels(uint16_t flags = 8) {
    std::vector<mod_icons::Chunk> c(3);
    c[0].id = "HEAD";
    c[0].records = {std::string("\0\0\0\0\0\0\x02\0\x01\0", 10)};
    c[0].records[0][0] = static_cast<char>(flags & 255);
    c[1].id = "PAL ";
    std::string pal(768, '\0');
    pal[3] = pal[4] = pal[5] = static_cast<char>(128);
    pal[6] = 64, pal[7] = 96, pal[8] = 32;
    c[1].records = {pal};
    c[2].id = "DATA";
    c[2].records = {std::string("\0\0\0\0" "\0\0" "\0\0\x01\0" "\0\x02\x01\x02" "\0\0", 16)};
    return mod_icons::write_chunks(c, "VID ");
}

std::string painted(const std::string& raw, uint16_t flags = 8) {
    mods_merge::Object ob;
    if (!raw.empty()) ob.own["colour"] = raw;
    mod_icons::Picture p;
    std::string why;
    if (!mod_icons::sprite_frame(two_pixels(), 0, p, why)) return "unread: " + why;
    const bool done = mod_icons::colour_own(ob, two_pixels(static_cast<uint16_t>(flags)), p);
    return std::string(done ? "painted " : "plain ") + hex(p.at(0, 0)) + " " + hex(p.at(1, 0));
}

// A type's colour of its own on its palette cell (641): the engine's shift in integers, from the file's bytes only.
void colours() {
    uint32_t d = 0, b = 0;
    // the enemy's red (army_colours.cpp: red brightened by 0x2f, not 0x2e; the fourth byte, never read, as the engine's)
    mod_icons::colour_gamma(0xe83917, d, b);
    same("colour: Gamma_FromScriptInt of 0xe83917", hex(d) + " " + hex(b), "0100722E 002F0000");
    mod_icons::colour_gamma(0x282828, d, b);   // levels -40 -40 -40
    same("colour: levels -40 -40 -40", hex(d) + " " + hex(b), "00505050 00000000");
    same("colour: a pixel through Color_ApplyGamma", hex(mod_icons::colour_pixel(0xff808080, 0x505050, 0x00ff00)), "FF58FF58");
    same("colour: level_to's rounding", std::to_string(mod_icons::colour_level_to(128, 90)) + " " +
         std::to_string(mod_icons::colour_level_to(100, 200)) + " " + std::to_string(mod_icons::colour_level_to(0, 0)), "-38 50 -128");
    uint32_t avg = 0;
    same("colour: the picture's average", mod_icons::picture_average(two_pixels(), avg) ? hex(avg) : "none", "00607050");
    same("colour: levels -40 -40 -40 painted", painted(std::string("\xd8\xd8\xd8\0", 4)), "painted FF585858 FF2C4216");
    same("colour: levels 40 0 -127 painted", painted(std::string("\x28\0\x81\0", 4)), "painted FFD18001 FF916000");
    same("colour: dark stone painted (by the average)", painted(std::string("\0\0\0\x01", 4)), "painted FF786894 FF3C4E34");
    same("colour: none - plain", painted(""), "plain FF808080 FF406020");
    {   // 642: inside a scope one picture's name and colour is read once - a later file of that name is not read again
        mod_icons::ColourCache::Scope scope;
        mods_merge::Object ob;
        ob.image = "vid\\x.vid";
        ob.own["colour"] = std::string("\0\0\0\x01", 4);
        std::string got;
        for (const int flags : {8, 0}) {
            mod_icons::Picture p;
            std::string why;
            mod_icons::sprite_frame(two_pixels(), 0, p, why);
            const bool done = mod_icons::colour_own(ob, two_pixels(static_cast<uint16_t>(flags)), p);
            got += std::string(done ? "painted " : "plain ") + hex(p.at(0, 0)) + " " + hex(p.at(1, 0)) + "; ";
        }
        same("colour: kept in a scope, the same pixels", got, "painted FF786894 FF3C4E34; painted FF786894 FF3C4E34; ");
    }
    same("colour: outside a scope nothing kept", painted(std::string("\0\0\0\x01", 4), 0), "plain FF808080 FF406020");
    same("colour: a picture without a palette - plain", painted(std::string("\xd8\xd8\xd8\0", 4), 0), "plain FF808080 FF406020");
}

}  // namespace

int main() {
    numbers();
    lines();
    places();
    colours();
    return g_failed ? 1 : 0;
}
