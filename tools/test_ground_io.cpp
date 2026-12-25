// Tests of src/LocoFix/editor_ground_io.cpp, the ground's pictures (GROUND PICTURES, changes.md 506), without the game:
// the PNGs the export writes read back (the colour's R5G6B5 exact for every one of the 65536 values, the height's levels
// and its mark), the height rule (16-bit and 8-bit defaults, the mark, the scale typed, levels held to 0-400, the two
// accepted sizes, each cell the mean of its 8 x 8 px), and the pictures of another person refused with a reason before
// any pixel is read: not there, not a picture, cut short, a header claiming 60000 x 60000, floating-point grey, the wrong
// size, a new map's size. Built and run by tools\test_ground_io.py, which also hands it pictures of other tools (Pillow's
// and Windows' own) in the folder given.
#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>

// ---- what editor_ground_io.cpp takes from the rest of LocoFix: the English texts, a log on stdout ----
#include "../src/LocoFix/editor_text.h"
#include "../src/LocoFix/patch.h"
const char* ui_text(const char*, const char* english) { return english; }
const char* ui_format(const char*, const char* english) { return english; }
std::wstring ui_wide(const std::string& text) {
    std::wstring w(text.size(), L'\0');
    for (size_t i = 0; i < text.size(); ++i) w[i] = static_cast<unsigned char>(text[i]);
    return w;
}
std::wstring ui_wtext(const char* key, const char* english) { return ui_wide(ui_text(key, english)); }
int ui_message_box(HWND, const char* text, const char*, UINT) {
    std::printf("     box: %s\n", text);
    return IDNO;
}
bool ui_english(bool) { return true; }
std::string ui_printf(const char* format, ...) {
    char buffer[2048];
    va_list a;
    va_start(a, format);
    std::vsnprintf(buffer, sizeof buffer, format, a);
    va_end(a);
    return buffer;
}
namespace patch {
void log(const char* format, ...) {
    va_list a;
    va_start(a, format);
    std::printf("     log: ");
    std::vprintf(format, a);
    std::printf("\n");
    va_end(a);
}
}  // namespace patch
#include "../src/LocoFix/editor_ground.h"
bool edit_ground_facts(int&, int&, int&, int&, bool&, std::string& why) {
    why = "no map in this test";
    return false;
}
bool edit_import_ground(const std::vector<short>&, const GroundImportColour&, bool, std::string& why) {
    why = "no map in this test";
    return false;
}
bool edit_export_ground(bool, std::vector<uint16_t>&, int&, int&, std::vector<short>&, int&, int&, int&, std::string& why) {
    why = "no map in this test";
    return false;
}
void edit_message_line(const std::string&) {}
std::string maps_place_path(const std::string& path) { return path; }   // maps_place.cpp: no map in custom_maps here
std::string editor_file_dialog(HWND, bool, const std::string&, const std::string&, const char*, const char*, const wchar_t*, const wchar_t*, bool) {
    return "";
}
bool new_map_from_pictures(const std::string&, int, int, std::string&) { return false; }
void import_peak_mark(bool) {}
bool map_size_allowed(int w, int h, int, int) {   // editor_newmap.cpp's rule for a new map
    return w % 256 == 0 && h % 256 == 0 && w >= 512 && h >= 512 && w <= 4096 && h <= 4096 && static_cast<long long>(w) * h <= 4096LL * 3072;
}
std::string size_error() { return "512 to 4096 px a side in steps of 256, at most 4096 x 3072 as a whole"; }

#include "../src/LocoFix/editor_ground_io.cpp"

namespace {

int failures = 0;

void expect(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }

// A PNG file of the given bytes (a header claiming any size: nothing else in it).
void png_header_only(const std::string& path, unsigned w, unsigned h) {
    auto crc = [](const unsigned char* p, size_t n) {
        unsigned c = 0xFFFFFFFFu;
        for (size_t i = 0; i < n; ++i) {
            c ^= p[i];
            for (int k = 0; k < 8; ++k) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
        }
        return ~c;
    };
    unsigned char ihdr[17] = {'I', 'H', 'D', 'R', static_cast<unsigned char>(w >> 24), static_cast<unsigned char>(w >> 16),
                              static_cast<unsigned char>(w >> 8), static_cast<unsigned char>(w), static_cast<unsigned char>(h >> 24),
                              static_cast<unsigned char>(h >> 16), static_cast<unsigned char>(h >> 8), static_cast<unsigned char>(h), 8, 0, 0, 0, 0};
    FILE* f = std::fopen(path.c_str(), "wb");
    auto chunk = [&](const unsigned char* tagged, unsigned n) {   // n: the data's length (after the 4 bytes of the tag)
        const unsigned char len[4] = {static_cast<unsigned char>(n >> 24), static_cast<unsigned char>(n >> 16), static_cast<unsigned char>(n >> 8),
                                      static_cast<unsigned char>(n)};
        const unsigned c = crc(tagged, n + 4);
        const unsigned char cs[4] = {static_cast<unsigned char>(c >> 24), static_cast<unsigned char>(c >> 16), static_cast<unsigned char>(c >> 8),
                                     static_cast<unsigned char>(c)};
        std::fwrite(len, 1, 4, f);
        std::fwrite(tagged, 1, n + 4, f);
        std::fwrite(cs, 1, 4, f);
    };
    const unsigned char sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    std::fwrite(sig, 1, 8, f);
    chunk(ihdr, 13);
    const unsigned char idat[] = {'I', 'D', 'A', 'T', 0x78, 0x01, 0x01, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x01};   // no rows at all
    chunk(idat, sizeof idat - 4);
    const unsigned char iend[] = {'I', 'E', 'N', 'D'};
    chunk(iend, 0);
    std::fclose(f);
}

// The first third of a file, as `to`.
void cut_file(const std::string& from, const std::string& to) {
    FILE* f = std::fopen(from.c_str(), "rb");
    if (!f) return;
    std::vector<char> b(1 << 24);
    const size_t n = std::fread(b.data(), 1, b.size(), f);
    std::fclose(f);
    f = std::fopen(to.c_str(), "wb");
    std::fwrite(b.data(), 1, n / 3, f);
    std::fclose(f);
}

// A picture of WIC's own in `format` (the TIFF encoder: floating-point grey).
bool wic_write(const std::string& path, const GUID& container, const WICPixelFormatGUID& format, int w, int h, int bytes_px) {
    Wic wic;
    IWICStream* s = nullptr;
    IWICBitmapEncoder* e = nullptr;
    IWICBitmapFrameEncode* fr = nullptr;
    IPropertyBag2* props = nullptr;
    const std::wstring wp = wide_path(path);
    HRESULT hr = wic.f->CreateStream(&s);
    if (SUCCEEDED(hr)) hr = s->InitializeFromFilename(wp.c_str(), GENERIC_WRITE);
    if (SUCCEEDED(hr)) hr = wic.f->CreateEncoder(container, nullptr, &e);
    if (SUCCEEDED(hr)) hr = e->Initialize(s, WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr)) hr = e->CreateNewFrame(&fr, &props);
    if (SUCCEEDED(hr)) hr = fr->Initialize(props);
    release(props);
    WICPixelFormatGUID f = format;
    if (SUCCEEDED(hr)) hr = fr->SetSize(w, h);
    if (SUCCEEDED(hr)) hr = fr->SetPixelFormat(&f);
    if (SUCCEEDED(hr) && f != format) hr = E_FAIL;   // the encoder would write another kind
    std::vector<unsigned char> px(static_cast<size_t>(w) * h * bytes_px, 0x40);
    if (SUCCEEDED(hr)) hr = fr->WritePixels(h, w * bytes_px, static_cast<UINT>(px.size()), px.data());
    if (SUCCEEDED(hr)) hr = fr->Commit();
    if (SUCCEEDED(hr)) hr = e->Commit();
    release(fr);
    release(e);
    release(s);
    return SUCCEEDED(hr);
}

Plan open_map_plan(const std::string& colour, const std::string& height, int pw, int ph) {
    Plan p;
    p.colour = colour;
    p.height = height;
    p.pw = pw;
    p.ph = ph;
    p.gw = pw / 8;
    p.gh = ph / 8;
    return p;
}

}  // namespace

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : ".";
    auto at = [&](const char* name) { return dir + "\\" + name; };
    std::string why;

    // ---- the export's two PNGs read back ----
    {
        const int w = 256, h = 256;   // every R5G6B5 value once
        std::vector<uint16_t> all(static_cast<size_t>(w) * h);
        for (size_t i = 0; i < all.size(); ++i) all[i] = static_cast<uint16_t>(i);
        const bool written = write_png(at("all_ground.png"), w, h, GUID_WICPixelFormat24bppBGR, 3, "view=seen",
                                       [&](int y0, int n, uint8_t* out) {
                                           for (int k = 0; k < w * n; ++k) {
                                               const uint16_t c = all[static_cast<size_t>(y0) * w + k];
                                               const int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
                                               out[k * 3] = static_cast<uint8_t>((b << 3) | (b >> 2));
                                               out[k * 3 + 1] = static_cast<uint8_t>((g << 2) | (g >> 4));
                                               out[k * 3 + 2] = static_cast<uint8_t>((r << 3) | (r >> 2));
                                           }
                                       },
                                       why);
        expect(written, "the colour PNG written");
        std::vector<uint16_t> back;
        std::vector<uint8_t> alpha;
        expect(read_colour(at("all_ground.png"), w, h, back, alpha, why) && back == all && alpha.empty(),
               "the colour PNG read back: all 65536 R5G6B5 values exactly, opaque");
        Wic wic;
        Opened o;
        Info info;
        expect(open_picture(wic, at("all_ground.png"), o, info, why) && mark_value(info.mark, "view") == "seen", "its mark: view=seen");
    }
    std::vector<short> levels(static_cast<size_t>(64) * 64);   // a 512 x 512 map's GRID
    for (size_t i = 0; i < levels.size(); ++i) levels[i] = static_cast<short>((i * 37) % 401);
    {
        const int gw = 64, gh = 64, hw = gw * 8, hh = gh * 8;
        const bool written = write_png(at("m_height.png"), hw, hh, GUID_WICPixelFormat16bppGray, 2, "zero=0 step=64",
                                       [&](int y0, int n, uint8_t* out) {
                                           auto* o = reinterpret_cast<uint16_t*>(out);
                                           for (int y = 0; y < n; ++y)
                                               for (int x = 0; x < hw; ++x)
                                                   o[static_cast<size_t>(y) * hw + x] =
                                                       static_cast<uint16_t>(levels[static_cast<size_t>((y0 + y) / 8) * gw + x / 8] * 64);
                                       },
                                       why);
        expect(written, "the height PNG written (16-bit grey, 64 a level)");
        std::vector<uint8_t> flat(static_cast<size_t>(hw) * hh * 3, 0x80);
        write_png(at("m_ground.png"), hw, hh, GUID_WICPixelFormat24bppBGR, 3, "view=above",
                  [&](int, int n, uint8_t* out) { std::memset(out, 0x80, static_cast<size_t>(hw) * 3 * n); }, why);
        Plan p = open_map_plan(at("m_ground.png"), at("m_height.png"), hw, hh);
        analyse(p, true);
        const std::vector<short> got = levels_of(p);
        expect(p.refused.empty() && p.sixteen && p.per_cell && p.values_marked && p.zero == 0 && p.step == 64,
               "its import: 16-bit, a cell its 8 x 8 px, the export's mark (0, 64) taken");
        expect(got == levels, "its levels: every cell's exactly");
        expect(p.view_mark == "above", "the colour picture's mark: view=above");
        std::printf("     note: %s\n", note_of(p).c_str());
        // the scale typed over the mark: a level of 64 grey read with 32 a level is two
        p.step_text = "32";
        analyse(p, false);
        levels_of(p);
        expect(!p.values_marked && p.step == 32 && p.highest == 400 && p.held_high > 0,
               "a scale typed: used, levels over 400 held and counted");
        p.step_text = "0";
        analyse(p, false);
        expect(has(p.refused, "more than 0"), "a grey a level of 0: refused");
        p.step_text = "-5";
        analyse(p, false);
        expect(has(p.refused, "more than 0"), "a negative grey a level: refused");
        p.step_text = "abc";
        analyse(p, false);
        expect(p.refused.empty() && p.step == 64, "a scale that is no number: the mark's");
        p.step_text = "";
        // a height picture of the GRID's size, a pixel a cell (8-bit: the default 0 / 1)
        std::vector<uint8_t> grey(static_cast<size_t>(gw) * gh);
        for (size_t i = 0; i < grey.size(); ++i) grey[i] = static_cast<uint8_t>(i % 256);
        write_png(at("cells8.png"), gw, gh, GUID_WICPixelFormat8bppGray, 1, "",
                  [&](int y0, int n, uint8_t* out) { std::memcpy(out, &grey[static_cast<size_t>(y0) * gw], static_cast<size_t>(gw) * n); }, why);
        Plan c = open_map_plan(at("m_ground.png"), at("cells8.png"), hw, hh);
        analyse(c, true);
        const std::vector<short> l8 = levels_of(c);
        bool same = true;
        for (size_t i = 0; i < grey.size(); ++i) same &= l8[i] == grey[i];
        expect(c.refused.empty() && !c.sixteen && !c.per_cell && c.step == 1 && c.zero == 0 && same,
               "an 8-bit picture a pixel a cell: a grey a level from 0, every cell");
        // a 16-bit picture without a mark: 164 a level (the summary's default), its lowest and highest shown first
        write_png(at("h16.png"), gw, gh, GUID_WICPixelFormat16bppGray, 2, "",
                  [&](int y0, int n, uint8_t* out) {
                      auto* o = reinterpret_cast<uint16_t*>(out);
                      for (int k = 0; k < gw * n; ++k) o[k] = static_cast<uint16_t>(((y0 * gw + k) % 300) * 164);
                  },
                  why);
        Plan s = open_map_plan(at("m_ground.png"), at("h16.png"), hw, hh);
        analyse(s, true);
        expect(s.refused.empty() && s.sixteen && s.step == 164 && s.lowest == 0 && s.highest == 299,
               "a 16-bit picture without a mark: 164 a level; the note's lowest and highest 0 and 299");
        expect(has(note_of(s), "LEVELS: 0 to 299"), "the note line says them before the import");
        // the mean of a cell's 8 x 8 px: half its pixels 0, half 2 x 164 - level 1
        write_png(at("mean16.png"), hw, hh, GUID_WICPixelFormat16bppGray, 2, "",
                  [&](int, int n, uint8_t* out) {
                      auto* o = reinterpret_cast<uint16_t*>(out);
                      for (int y = 0; y < n; ++y)
                          for (int x = 0; x < hw; ++x) o[static_cast<size_t>(y) * hw + x] = static_cast<uint16_t>(x % 2 ? 328 : 0);
                  },
                  why);
        Plan mean = open_map_plan(at("m_ground.png"), at("mean16.png"), hw, hh);
        analyse(mean, true);
        expect(mean.refused.empty() && mean.lowest == 1 && mean.highest == 1, "each cell the mean of its 8 x 8 px");
    }

    // ---- refused, with a reason, before a pixel is read ----
    auto refused_height = [&](const std::string& file, const char* part, const char* what) {
        Plan p = open_map_plan(at("m_ground.png"), file, 512, 512);
        analyse(p, true);
        std::printf("     -> %s\n", p.refused.c_str());
        expect(!p.refused.empty() && has(p.refused, part) && !p.height_read, what);
    };
    auto refused_colour = [&](const std::string& file, const char* part, const char* what) {
        Plan p = open_map_plan(file, at("m_height.png"), 512, 512);
        analyse(p, true);
        std::printf("     -> %s\n", p.refused.c_str());
        expect(!p.refused.empty() && has(p.refused, part), what);
    };
    refused_height(at("nothere.png"), "not there", "a height picture that is not there");
    refused_colour(at("nothere.png"), "not there", "a colour picture that is not there");
    refused_height(dir, "not there", "a folder for a picture");
    {
        FILE* f = std::fopen(at("junk.png").c_str(), "wb");
        for (int i = 0; i < 5000; ++i) std::fputc((i * 7919 + 13) & 255, f);
        std::fclose(f);
    }
    refused_height(at("junk.png"), "not a picture", "a file of noise named .png");
    png_header_only(at("huge.png"), 60000, 60000);
    refused_height(at("huge.png"), "must be", "a PNG claiming 60000 x 60000: refused on its header (its size)");
    {
        Plan p;
        p.new_map = true;
        p.colour = at("huge.png");
        p.height = at("m_height.png");
        analyse(p, true);
        std::printf("     -> %s\n", p.refused.c_str());
        expect(has(p.refused, "a new map's size"), "a new map of a 60000 x 60000 colour picture: refused on its header");
    }
    cut_file(at("m_height.png"), at("cut.png"));
    refused_height(at("cut.png"), "broken", "a PNG cut short: broken (Windows' reader would give its missing rows as 0)");
    if (wic_write(at("float.tif"), GUID_ContainerFormatTiff, GUID_WICPixelFormat32bppGrayFloat, 512, 512, 4))
        refused_height(at("float.tif"), "floating-point", "a floating-point grey TIFF (WIC's): refused (save it as 16-bit grey)");
    else
        std::printf("skip WIC's TIFF encoder does not write floating-point grey here\n");
    if (wic_write(at("half.wdp"), GUID_ContainerFormatWmp, GUID_WICPixelFormat16bppGrayHalf, 512, 512, 2))
        refused_height(at("half.wdp"), "floating-point", "a half-float grey JPEG XR (WIC's): refused");
    else
        std::printf("skip WIC's JPEG XR encoder does not write half-float grey here\n");
    // the other kinds cut short (Windows' JPEG and GIF readers give them without an error: checked here first)
    for (const char* name : {"pil_c.bmp", "gdi_c.jpg", "pil_cmyk.jpg", "pil_c.gif", "pil_c.tif", "pil_hpal.gif", "pil_rgba.png"}) {
        const std::string cut = at((std::string("cut_") + name).c_str());
        if (GetFileAttributesA(at(name).c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        cut_file(at(name), cut);
        Plan p = open_map_plan(cut, at("m_height.png"), 512, 512);
        analyse(p, true);
        std::vector<uint16_t> px;
        std::vector<uint8_t> alpha;
        std::string w2;
        const bool read = p.refused.empty() && read_colour(cut, 512, 512, px, alpha, w2);
        const std::string said = p.refused + w2;
        std::printf("     -> %s\n", said.c_str());
        char what[96];
        std::snprintf(what, sizeof what, "%s cut to a third: refused", name);
        expect(!read && !said.empty(), what);
    }
    refused_height(at("all_ground.png"), "must be", "a height picture of another size: both sizes named");
    refused_colour(at("all_ground.png"), "the map's picture", "a colour picture of another size: refused, not stretched");
    {
        Plan p;
        p.new_map = true;
        p.colour = at("all_ground.png");   // 256 x 256
        p.height = at("m_height.png");
        analyse(p, true);
        expect(has(p.refused, "a new map's size"), "a new map of a 256 x 256 colour picture: refused");
        p.colour = at("m_ground.png");   // 512 x 512
        analyse(p, true);
        expect(p.refused.empty() && p.pw == 512 && p.gw == 64, "a new map of a 512 x 512 colour picture: 512 x 512, GRID 64 x 64");
    }
    {   // a colour picture for the height: read as grey, said so
        Plan p = open_map_plan(at("m_ground.png"), at("m_ground.png"), 512, 512);
        analyse(p, true);
        expect(p.refused.empty() && !p.hi.grey && has(note_of(p), "colour read as grey") && p.lowest == p.highest,
               "a colour picture as the height: read as grey, the note says so");
    }

    // ---- pictures of other tools (tools\test_ground_io.py: Pillow's, and Windows' GDI+ JPEG) ----
    struct Other {
        const char* file;
        bool colour;   // as the colour picture (else the height)
        const char* expect_refused;   // empty: accepted
        int lowest, highest;          // the height's levels (accepted ones)
    };
    const Other others[] = {
        // a gradient across 512 px: each cell the mean of its 8 columns (16-bit: 164 a level)
        {"pil_h16.png", false, "", 3, 397},        {"pil_h8.png", false, "", 1, 253},     {"pil_cells16.png", false, "", 10, 200},
        {"pil_hrgb.png", false, "", 100, 100},     {"pil_hpal.gif", false, "", 1, 253},   {"pil_f.tif", false, "floating-point", 0, 0},
        {"pil_h1.png", false, "", 0, 255},         {"pil_c.bmp", true, "", 0, 0},         {"pil_c.gif", true, "", 0, 0},
        {"pil_rgba.png", true, "", 0, 0},          {"gdi_c.jpg", true, "", 0, 0},         {"pil_c16.png", true, "", 0, 0},
        {"pil_cmyk.jpg", true, "", 0, 0},          {"pil_c.tif", true, "", 0, 0},
    };
    for (const Other& o : others) {
        if (GetFileAttributesA(at(o.file).c_str()) == INVALID_FILE_ATTRIBUTES) {
            std::printf("skip %s (not made)\n", o.file);
            continue;
        }
        Plan p = o.colour ? open_map_plan(at(o.file), at("m_height.png"), 512, 512) : open_map_plan(at("m_ground.png"), at(o.file), 512, 512);
        analyse(p, true);
        char what[160];
        std::snprintf(what, sizeof what, "%s as the %s: %s", o.file, o.colour ? "colour" : "height", *o.expect_refused ? "refused" : "accepted");
        if (*o.expect_refused) {
            std::printf("     -> %s\n", p.refused.c_str());
            expect(has(p.refused, o.expect_refused), what);
        } else {
            std::printf("     note: %s\n", note_of(p).c_str());
            bool ok = p.refused.empty();
            if (!o.colour) ok = ok && p.lowest == o.lowest && p.highest == o.highest;
            if (o.colour) {
                std::vector<uint16_t> px;
                std::vector<uint8_t> alpha;
                ok = ok && read_colour(at(o.file), 512, 512, px, alpha, why);
                if (std::string(o.file) == "pil_rgba.png") ok = ok && !alpha.empty() && alpha[0] == 0 && alpha[511] == 255;
                if (std::string(o.file) == "pil_c16.png")   // 16 bits a channel: 0x8000 grey rounds to the middle
                    ok = ok && px[0] == ((16 << 11) | (32 << 5) | 16);
            }
            expect(ok, what);
        }
    }

    {   // a PNG of 2,000,000 empty chunks after its header (24 MB): the check for a whole file reads it in large blocks
        std::FILE* in = nullptr;
        fopen_s(&in, at("m_height.png").c_str(), "rb");
        std::vector<unsigned char> png;
        if (in) {
            unsigned char b[65536];
            for (size_t n; (n = std::fread(b, 1, sizeof b, in)) > 0;) png.insert(png.end(), b, b + n);
            std::fclose(in);
        }
        uint32_t table[256];
        for (uint32_t i = 0; i < 256; ++i) {
            uint32_t c = i;
            for (int k = 0; k < 8; ++k) c = c & 1 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        uint32_t crc = 0xFFFFFFFFu;
        for (unsigned char ch : {'z', 'z', 'Z', 'z'}) crc = table[(crc ^ ch) & 0xFF] ^ (crc >> 8);
        crc ^= 0xFFFFFFFFu;
        const unsigned char empty[12] = {0, 0, 0, 0, 'z', 'z', 'Z', 'z', static_cast<unsigned char>(crc >> 24), static_cast<unsigned char>(crc >> 16),
                                         static_cast<unsigned char>(crc >> 8), static_cast<unsigned char>(crc)};
        const std::string tiny = at("tiny_chunks.png");
        std::FILE* out = nullptr;
        if (png.size() > 33) fopen_s(&out, tiny.c_str(), "wb");
        if (out) {
            std::fwrite(png.data(), 1, 33, out);   // the signature and IHDR
            std::vector<unsigned char> many(static_cast<size_t>(12) * 100000);
            for (size_t i = 0; i < many.size(); i += 12) std::memcpy(&many[i], empty, 12);
            for (int k = 0; k < 20; ++k) std::fwrite(many.data(), 1, many.size(), out);
            std::fwrite(png.data() + 33, 1, png.size() - 33, out);
            std::fclose(out);
            const ULONGLONG began = GetTickCount64();
            const bool whole = file_whole(wide_path(tiny), 33ull + 24000000ull + (png.size() - 33));
            const ULONGLONG took = GetTickCount64() - began;
            std::printf("     2,000,000 chunks walked in %llu ms\n", took);
            expect(whole && took < 3000, "a PNG of 2,000,000 tiny chunks (24 MB): walked whole in large blocks, within 3 s");
            DeleteFileA(tiny.c_str());
        } else {
            expect(false, "a PNG of tiny chunks: written");
        }
    }

    expect(height_file_of("C:\\a\\map_ground.png") == "C:\\a\\map_height.png", "the height file of <name>_ground.png: <name>_height.png");
    expect(height_file_of("C:\\a.b\\x.png") == "C:\\a.b\\x_height.png", "the height file of another name: <name>_height.png");

    std::printf(failures ? "FAILED: %d\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
