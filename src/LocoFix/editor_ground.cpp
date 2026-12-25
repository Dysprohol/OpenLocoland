// The ground's picture in the editor (DEVELOPERS.md "Editor mode", MAP_RULES.md 2): the held level's
// ground image read into memory (its colours and heights - editor_newmap.cpp reads a ground image),
// painted by the Paint and Water tools of editor_edit.cpp, shown at once by writing the changed
// texels into the image's own Direct3D surfaces, and written as the map's own image when the map is
// saved.
//
// A map ground (VID 1024, GroundVid) is a grid of 256 x 256 tiles; each tile shows a colour texture
// (R5G6B5 in the files; in memory whatever Texture_Construct made of it - 565, 555, 1555 or 4444)
// and is followed by its height texture (D16), which GroundVid_Draw blits into the depth buffer: the
// objects and the water are drawn against those heights. The picture is drawn centred on the ground
// object, in screen coordinates of the map (x, y - z), so a pixel of the picture is the point of the
// screen it covers. Its heights are 1026 + 8 a GRID level (picture_height).
//
// The textures come from the player's own campaign grounds (game folder: editor\textures.tsv names
// a 128 x 128 patch of a maps\lNN\lNN.vid for each, laid mirrored so it tiles without seams); nothing
// of the pictures is in the repository; then File > New's meadow, drawn at each pixel as a new map's
// ground is (ground_meadow); after them come the player's own pictures of the folder
// mods\textures and of each mod in use's textures\ (read_own_textures). A painted pixel is the texture's
// colour, so the map's own image carries it and needs neither the campaign grounds nor the pictures (nor
// the mod they came with) on another computer. A stroke
// keeps the rectangle it changed before and after (PaintPatch, one step of the history). A map made on a campaign terrain keeps pointing at the
// player's lNN.vid until it is painted; then it gets <name>.vid of its own when saved.
//
// The relief: when the ground's heights (GRID) change, the picture is drawn again there for them
// (ground_relief) - raised ground shows higher on the screen, shaded by its slope, and its height
// texture goes up with it, so the objects on it stand on what is seen and what stands behind a hill
// is hidden by it. The ground a stroke moves is drawn from the land (the ground's own colours, kept
// for the GRID the picture was read with), not from the picture as the stroke found it.
#include "patch.h"
#include "editor_ground.h"
#include "shadow_bake.h"
#include "editor_text.h"
#include "rail_rules.h"
#include "mods.h"
#include "thread_pool.h"
#include "ground_rows.h"
#include "custom_maps.h"

#include <ddraw.h>
#include <wincodec.h>
#include <xmmintrin.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cwchar>
#include <cwctype>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <mutex>
#include <new>
#include <tuple>
#include <unordered_map>

#pragma comment(lib, "windowscodecs.lib")   // the GUIDs of WIC (the player's own textures); the DLL is COM's to load

// editor_newmap.cpp
std::string map_ground_image(const std::string& map);
bool read_ground_picture(const std::string& image, int& w, int& h, std::vector<uint16_t>& pixels,
                         std::vector<uint16_t>& heights, uint16_t* frame_speed = nullptr);
bool write_ground_picture(const std::string& image, int w, int h, const std::vector<uint16_t>& pixels,
                          const std::vector<uint16_t>& heights, uint16_t frame_speed);
bool read_sprite_frame(const std::string& image, int frame, int& w, int& h, std::vector<uint32_t>& argb);
void edit_message_text(const char* key, const char* english);   // editor_edit.cpp: a line of the status strip
void editor_baked_objects(std::vector<uint8_t*>& out);           // editor_edit.cpp: the objects whose shadows are baked
namespace water {
bool held_wet(double sx, double sy);   // water_layers.h: a point of the screen under a liquid tile's square (the one rule for "wet")
}

bool g_border_follows = false;   // ground_relief_border: the border rows of the editor's own ground (below)
namespace {

// GroundVid (re/types.txt): its tiles, texture count and Texture objects; a Texture's surface
constexpr float DEPTH_AGREE = 2;   // levels the picture's depth may stand off the ground it shows (ground_depth_repair)
constexpr size_t GV_TILES = 0x41c, GV_TEXTURE_COUNT = 0x420, GV_TEXTURES = 0x424, V_IMAGE_FLAGS = 0x2a0;
constexpr size_t TEXTURE_SURFACE = 0x4;
constexpr int PATCH = 128;   // a texture's sample
constexpr int RELIEF_GRAIN = 16;   // the relief's columns a part of the pool takes at least (two cells)

// The brushes' and the relief's arithmetic, a pixel at a time (2026-12-03: "when you wave the painting around it lags a
// little"). The 32-bit build's std::floor, std::lround and std::sqrt are calls into the C library (floor of a double,
// lroundf, __libm_sse2_sqrt_precise), and a pixel of a 200 px dab took some 20 of them - 47 ms a dab in the test rig.
// These give the same numbers without the calls: floor_int is static_cast<int>(std::floor(f)), round_int
// static_cast<int>(std::lround(f)) (half away from zero) for any float the picture's coordinates and heights reach
// (|f| < 2^31; the difference f - (int)f is exact in a float), sqrt_float std::sqrt of a float (the square root is
// rounded once either way: SSE's sqrtss rounds it to float exactly as the library's double does after its conversion).
inline int floor_int(float f) {
    const int i = static_cast<int>(f);
    return f < static_cast<float>(i) ? i - 1 : i;
}
inline int ceil_int(float f) {
    const int i = static_cast<int>(f);
    return f > static_cast<float>(i) ? i + 1 : i;
}
inline int round_int(float f) {
    const int i = static_cast<int>(f);
    const float rest = f - static_cast<float>(i);
    return rest >= 0.5f ? i + 1 : rest <= -0.5f ? i - 1 : i;
}
inline float sqrt_float(float f) { return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ss(f))); }

struct MemoryTile {   // GroundTile, 0x24 bytes
    int unknown, texture, offset_x, offset_y, width, height, x, y, next;
};

struct Texture {
    GroundTexture info;
    std::string map;
    int x = 0, y = 0;
    int w = PATCH, h = PATCH;      // the sample's size: PATCH x PATCH of a campaign ground, a picture's own
    bool sampled = false;
    std::vector<uint16_t> patch;   // w x h
    std::vector<uint8_t> alpha;    // w x h, a PNG's own with transparency; empty: opaque (every game texture)
    TextureLay lay;                // how the Paint tool lays it (ground_texture_lay): 0 and mirrored, an own one side by side
};

std::vector<Texture> g_textures;
std::vector<GroundTexture> g_texture_infos;
bool g_textures_read = false;

// The player's own textures: the pictures of the game folder's mods\textures\ (PNG, BMP or JPEG, read
// with Windows' own WIC), then those of each mod in use's own textures\ folder (mods\<id>\textures\, or
// maps\<map>\mods\<id>\textures\ for a mod a map brings along; mods.h mods_in_use, in the order the mods
// were applied), after the game's in the row, by name in each folder - a mod's named <id>:<file name>, so
// two mods' files never clash; each laid side by side as it is at first (a
// plain repeat at its own size, every copy upright; the game's start mirrored - ground_texture_lay), a PNG's
// transparency kept (a transparent pixel paints nothing, a half transparent one blends by its alpha; BMP
// and JPEG are opaque). A picture that cannot be read, is too small or too big, or would go past the
// count or the memory its folder may take is left out, with a line in LocoFix.log (a mod's also in
// logs\mods.txt) and the count in the Paint tool's row and status line - never more than that.
//
// The limits: mods\textures keeps its own (32 pictures, 4 million pixels), whatever the mods bring; the
// mods have a pool of their own beside it (64 pictures, 4 million pixels for all of them), and one mod may
// take at most a quarter of it (16 pictures, a million pixels: one 1024 x 1024, or sixteen 256 x 256), so
// neither one mod nor all of them can push the player's own pictures out, and one big mod leaves room for
// three more. Together 16 MB at most (2 bytes a pixel) in the 32-bit game's memory, and 24 + 32 + 64 = 120
// textures, under BED_TEXTURE (a pixel's texture is a byte).
const wchar_t OWN_FOLDER[] = L"mods\\textures";
const wchar_t OWN_README[] = L"_README.txt";   // the folder's note, build.py's OWN_README: skipped without a word
constexpr int OWN_MIN = 8, OWN_MAX = 1024;           // px a side
constexpr int OWN_COUNT = 32;                        // pictures at most (mods\textures)
constexpr size_t OWN_PIXELS = size_t(4) << 20;       // all of them together (8 MB at 2 bytes a pixel)
constexpr int MODS_COUNT = 64, MOD_COUNT = 16;       // the mods' pictures: all mods together, one mod
constexpr size_t MODS_PIXELS = size_t(4) << 20, MOD_PIXELS = size_t(1) << 20;
constexpr unsigned long long OWN_FILE = 32ull << 20; // a file's bytes at most
int g_own_skipped = 0;

// the picture
bool g_ready = false, g_painted = false;
std::string g_image;   // the image file it was read from
int g_w = 0, g_h = 0;
float g_left = 0, g_top = 0;   // where its top left corner is (screen coordinates of the map)
uint8_t* g_vid = nullptr;
std::vector<uint16_t> g_pixels, g_heights, g_original_pixels, g_original_heights;
// the stroke: the picture before it and the rectangle it changed
std::vector<uint16_t> g_stroke_pixels, g_stroke_heights;
std::vector<uint8_t> g_textures_of, g_stroke_textures;   // the texture painted on each pixel (NO_TEXTURE: the original)
// a pixel whose colour has an object's baked shadow in it (1; shadow_bake.h, "baked shadows" below), and the stroke's copy
std::vector<uint8_t> g_shaded, g_stroke_shaded;
bool g_stroke = false;
// The land: the ground's own colours, as the picture showed them when it was read and as the Paint
// tool painted them since - not the Water tool's bed, which is the water's look, and not the relief's
// shading -, in the picture's layout for the GRID it was read with (g_land_grid): the ground point x, y
// at the pixel of its screen row y - z there. A stroke of the relief draws the ground it moves from
// here, so ground raised and brought down again gets its colours back - drawn from the picture before
// the stroke, the colours lost where a slope showed several points in a row or hid them came back
// smeared (issue #20, 7), and ground raised out of lava or water showed the bed painted under it
// (12). Empty when there was no memory for it: the relief draws from the picture as before.
std::vector<uint16_t> g_land;
// a pixel whose original the Water tool's eraser made anew (ground_lower: the land given back where the original was
// under a liquid, land_take_original): its land is at the row of the point it shows (land_index); every other pixel's
// original is the picture as read, and its land is the land's pixel i (land_at_original)
std::vector<uint8_t> g_original_made;
// A pixel's bits for the Water tool. WATER_LOWERED: it lowered the pixel in this session, or <map>.lakes gave back its
// ground under a lake - the eraser's stroke as a whole gives the original's depth back to these only
// (erase_depth_to_cells), not to ground that Ground height lowered. WATER_WET: a stroke of the Water tool went over it
// since it was last taken away there (or a lake's ground came from <map>.lakes). WATER_KEPT: the pixel as it was when
// the Water tool first went over it is in g_dry - kept only where that differs from the picture as read (the original):
// ground the session's own tools changed first. The eraser gives those back exactly (ground_lower); before 2026-12-16
// it gave the picture as read back there, and over ground Ground height had raised, lowered, flattened or roughened
// before the water the depth stayed at the lake's bed (the test rig, a lake laid and taken away across the map's old
// edge: 119 cells, 4695 px up to 51 levels under their ground, its water left in 8 px blocks).
constexpr uint8_t WATER_LOWERED = 1, WATER_KEPT = 2, WATER_WET = 4;
std::vector<uint8_t> g_water_lowered;
struct Dry {
    uint16_t height, colour;
    uint8_t texture, shaded;
};
std::unordered_map<uint32_t, Dry> g_dry;   // by pixel: its depth, colour, painted texture and baked shadow before the water
std::vector<short> g_land_grid;
// the GRID whose light the land's colours carry: g_land_grid's, but the level of the Water tool's land
// given back where it was laid (flat ground of a flat window, ground_shade_follow)
std::vector<short> g_land_light;
int g_land_gw = 0, g_land_gh = 0;
// The GRID whose light the picture shows (a level a cell): the land's GRID at first, then what the
// relief drew. The Water tool lowers the GRID without lighting the picture (as the authors' water), and
// so do the track and buildings on a campaign terrain left as it came: there it is the GRID before. A
// stroke of the relief lights the ground it moves for its change from here - ground raised in a lake
// shows its own slopes, not the lake's shore that was never drawn; ground brought back over that
// difference is lit as the GRID says. g_shade_start: as it was when the stroke began.
std::vector<short> g_shade, g_shade_start;
constexpr int LAND_TILE = 64;   // the stroke keeps the land's squares it changes, for its step of the history
std::vector<uint8_t> g_land_kept;   // a square of the land kept by this stroke
std::vector<int> g_land_tiles;      // which, in order
std::vector<uint16_t> g_land_before;   // their colours before the stroke, LAND_TILE x LAND_TILE each (cut at the edges)
bool g_prepare_failed = false;   // the last ground_prepare ran out of memory
bool g_stroke_shadows = false;   // the stroke is the baked shadows' own (ground_shadows*): its end makes them again for nothing
bool g_stroke_lost = false;      // the last ground_stroke_end had no memory for its patch
uint64_t g_read_hash = 0;        // the picture as it was read (ground_hash; the ground under the lakes, editor_edit.cpp)
// ground_too_big's answer for the level's map (read once)
std::string g_size_map;
bool g_size_over = false;
int g_size_w = 0, g_size_h = 0;
int g_x0 = 0, g_y0 = 0, g_x1 = -1, g_y1 = -1;
// the rectangle changed since the last frame, to be written into the textures (ground_flush)
int g_pending_x0 = 0, g_pending_y0 = 0, g_pending_x1 = -1, g_pending_y1 = -1;
GroundTimes g_times;
// kept over Run the level (ground_keep): what the picture of the map loaded again cannot tell - the
// original it is restored to, the textures painted on it, whether it was painted
struct KeptGround {
    bool valid = false, painted = false;
    std::string image;
    int w = 0, h = 0;
    std::vector<uint16_t> original_pixels, original_heights;
    std::vector<uint8_t> textures_of;
    std::vector<uint8_t> water;   // g_water_lowered and g_dry: the eraser gives back the same after the run
    std::unordered_map<uint32_t, Dry> dry;
} g_kept;

std::vector<std::string> fields(const std::string& line) {
    std::vector<std::string> out;
    size_t a = 0;
    while (true) {
        const size_t b = line.find('\t', a);
        out.push_back(line.substr(a, b == std::string::npos ? std::string::npos : b - a));
        if (b == std::string::npos) break;
        a = b + 1;
    }
    return out;
}

std::string read_text(const char* path) {
    HANDLE f = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return "";
    std::string d(GetFileSize(f, nullptr), '\0');
    DWORD got = 0;
    if (!d.empty() && !ReadFile(f, &d[0], static_cast<DWORD>(d.size()), &got, nullptr)) d.clear();
    CloseHandle(f);
    return d;
}

template <typename T> void release_com(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

// A picture file as R5G6B5 pixels, row by row (WIC: PNG, BMP, JPEG - whatever Windows decodes; its
// first frame), and a PNG's alpha in `alpha` when any pixel is not opaque (empty otherwise: a BMP or a
// JPEG is taken as opaque whatever its fourth byte holds). False with the reason in `why`; the size is
// checked before the pixels are decoded, so a huge picture costs nothing.
bool decode_picture(IWICImagingFactory* wic, const std::wstring& path, int& w, int& h, std::vector<uint16_t>& pixels,
                    std::vector<uint8_t>& alpha, std::string& why) {
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    IWICFormatConverter* converter = nullptr;
    bool ok = false;
    UINT fw = 0, fh = 0;
    if (FAILED(wic->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &decoder)))
        why = "not a picture Windows can read";
    else if (FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&fw, &fh)))
        why = "broken: no picture in it";
    else if (fw < static_cast<UINT>(OWN_MIN) || fh < static_cast<UINT>(OWN_MIN))
        why = "smaller than " + std::to_string(OWN_MIN) + " x " + std::to_string(OWN_MIN) + " px (" + std::to_string(fw) + " x " +
              std::to_string(fh) + ")";
    else if (fw > static_cast<UINT>(OWN_MAX) || fh > static_cast<UINT>(OWN_MAX))
        why = "bigger than " + std::to_string(OWN_MAX) + " x " + std::to_string(OWN_MAX) + " px (" + std::to_string(fw) + " x " +
              std::to_string(fh) + ")";
    else if (FAILED(wic->CreateFormatConverter(&converter)) ||
             FAILED(converter->Initialize(frame, GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, nullptr, 0,
                                          WICBitmapPaletteTypeCustom)))
        why = "its colours cannot be read";
    else {
        std::vector<uint8_t> bgra(static_cast<size_t>(fw) * fh * 4);
        if (FAILED(converter->CopyPixels(nullptr, fw * 4, static_cast<UINT>(bgra.size()), bgra.data()))) {
            why = "broken: its pixels cannot be decoded";
        } else {
            w = static_cast<int>(fw);
            h = static_cast<int>(fh);
            pixels.resize(static_cast<size_t>(fw) * fh);
            GUID container{};
            const bool png = SUCCEEDED(decoder->GetContainerFormat(&container)) && container == GUID_ContainerFormatPng;
            bool opaque = true;
            for (size_t i = 0; i < pixels.size(); ++i) {
                const uint8_t* p = &bgra[i * 4];
                pixels[i] = static_cast<uint16_t>(((p[2] * 31 + 127) / 255) << 11 | ((p[1] * 63 + 127) / 255) << 5 |
                                                  (p[0] * 31 + 127) / 255);
                if (p[3] != 255) opaque = false;
            }
            alpha.clear();
            if (png && !opaque) {
                alpha.resize(pixels.size());
                for (size_t i = 0; i < alpha.size(); ++i) alpha[i] = bgra[i * 4 + 3];
            }
            ok = true;
        }
    }
    release_com(converter);
    release_com(frame);
    release_com(decoder);
    return ok;
}

bool picture_name(const std::wstring& name) {
    const size_t dot = name.rfind(L'.');
    if (dot == std::wstring::npos) return false;
    std::wstring ext = name.substr(dot + 1);
    for (wchar_t& c : ext) c = static_cast<wchar_t>(towlower(c));
    return ext == L"png" || ext == L"bmp" || ext == L"jpg" || ext == L"jpeg";
}

// A folder of own pictures: mods\textures, or a mod's textures\ (`id` and `title` its own).
struct OwnFolder {
    std::wstring path;     // relative to the game folder
    std::string where;     // the same for the log
    std::string id, title;
    std::vector<std::wstring> names;   // its pictures, by name (case ignored)
    std::vector<unsigned long long> sizes;
};

// What a folder's pictures may take: a count and pixels, each with the reason a picture past it is left out for.
struct OwnPool {
    int count, max_count;
    size_t pixels, max_pixels;
    std::string too_many, too_big;
};

std::string utf8_of(const std::wstring& w) {
    if (w.empty()) return {};
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    std::string s(n > 0 ? n : 0, '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr, nullptr);
    return s;
}

// A line of a mod's textures for logs\mods.txt (UTF-8): "<id>: textures\<file> ...".
void mod_note(const OwnFolder& f, const std::wstring& name, const std::string& what) {
    if (!f.id.empty()) mods_report_add(f.id + ": textures\\" + utf8_of(name) + " " + what);
}

void list_own_folder(OwnFolder& folder) {
    WIN32_FIND_DATAW f;
    HANDLE find = FindFirstFileW((folder.path + L"\\*").c_str(), &f);
    if (find == INVALID_HANDLE_VALUE) return;   // no folder, or nothing in it
    std::vector<std::wstring> names;
    std::vector<unsigned long long> sizes;
    do {
        if ((f.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || _wcsicmp(f.cFileName, OWN_README) == 0) continue;
        if (!picture_name(f.cFileName)) {
            patch::log("ground: %s\\%s is not a PNG, BMP or JPEG picture - left alone", folder.where.c_str(),
                       ui_narrow(f.cFileName).c_str());
            mod_note(folder, f.cFileName, "is not a PNG, BMP or JPEG picture - left alone");
            continue;
        }
        names.push_back(f.cFileName);
        sizes.push_back((static_cast<unsigned long long>(f.nFileSizeHigh) << 32) | f.nFileSizeLow);
    } while (FindNextFileW(find, &f));
    FindClose(find);
    std::vector<size_t> order(names.size());
    for (size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return _wcsicmp(names[a].c_str(), names[b].c_str()) < 0; });
    for (size_t i : order) {
        folder.names.push_back(names[i]);
        folder.sizes.push_back(sizes[i]);
    }
}

void read_own_textures() {
    std::vector<OwnFolder> folders(1);
    folders[0].path = OWN_FOLDER;
    folders[0].where = "mods\\textures";
    for (const ModFolder& m : mods_in_use()) {   // the mods in use, in their order; none while they are off
        OwnFolder f;
        f.where = m.rel + "\\textures";
        // a map's mod (maps\\<name>\\mods\\...) placed by hand: WIC opens the pictures past LocoFix's import table
        const std::string disk = maps_place_path(f.where);
        const int n = MultiByteToWideChar(CP_ACP, 0, disk.c_str(), -1, nullptr, 0);
        if (n <= 1) continue;
        f.path.resize(n - 1);
        MultiByteToWideChar(CP_ACP, 0, disk.c_str(), -1, &f.path[0], n);
        f.id = m.id;
        f.title = m.title;
        folders.push_back(f);
    }
    size_t total = 0;
    for (OwnFolder& f : folders) {
        list_own_folder(f);
        total += f.names.size();
    }
    if (!total) return;

    const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
    IWICImagingFactory* wic = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic)))) {
        patch::log("ground: Windows' picture reader (WIC) is not available - the %u own pictures are left out",
                   static_cast<unsigned>(total));
        for (const OwnFolder& f : folders)
            for (const std::wstring& name : f.names) mod_note(f, name, "left out: Windows' picture reader (WIC) is not available");
        g_own_skipped = static_cast<int>(total);
    } else {
        OwnPool shared{0, OWN_COUNT, 0, OWN_PIXELS,
                       "more than " + std::to_string(OWN_COUNT) + " pictures (the first ones by name are used)",
                       "the pictures before it take all the room there is for them (" + std::to_string(OWN_PIXELS >> 20) +
                           " million pixels together)"};
        OwnPool mods{0, MODS_COUNT, 0, MODS_PIXELS,
                     "the mods before it took the " + std::to_string(MODS_COUNT) + " pictures all mods may have together",
                     "the mods' pictures before it take all the room there is for them (" + std::to_string(MODS_PIXELS >> 20) +
                         " million pixels for all mods together)"};
        for (const OwnFolder& folder : folders) {
            OwnPool mod{0, MOD_COUNT, 0, MOD_PIXELS,
                        "more than " + std::to_string(MOD_COUNT) + " pictures of one mod (the first ones by name are used)",
                        "the mod's pictures before it take all the room one mod has (" + std::to_string(MOD_PIXELS >> 20) +
                            " million pixels)"};
            std::vector<OwnPool*> pools;
            if (folder.id.empty()) pools = {&shared};
            else pools = {&mod, &mods};
            for (size_t i = 0; i < folder.names.size(); ++i) {
                const std::string shown = ui_narrow(folder.names[i]);
                auto skip = [&](const std::string& why) {
                    patch::log("ground: %s\\%s left out: %s", folder.where.c_str(), shown.c_str(), why.c_str());
                    mod_note(folder, folder.names[i], "left out: " + why);
                    ++g_own_skipped;
                };
                std::string full;
                for (const OwnPool* p : pools)
                    if (full.empty() && p->count >= p->max_count) full = p->too_many;
                if (full.empty() && g_textures.size() >= BED_TEXTURE) full = "the editor has no more room for textures";
                if (!full.empty()) {
                    skip(full);
                    continue;
                }
                if (folder.sizes[i] > OWN_FILE) {
                    skip("the file is bigger than " + std::to_string(OWN_FILE >> 20) + " MB");
                    continue;
                }
                Texture t;
                std::string why;
                try {
                    if (!decode_picture(wic, folder.path + L"\\" + folder.names[i], t.w, t.h, t.patch, t.alpha, why)) {
                        skip(why);
                        continue;
                    }
                } catch (const std::bad_alloc&) {
                    skip("not enough memory to read it");
                    continue;
                }
                for (const OwnPool* p : pools)
                    if (full.empty() && p->pixels + t.patch.size() > p->max_pixels) full = p->too_big;
                if (!full.empty()) {
                    skip(full);
                    continue;
                }
                for (OwnPool* p : pools) {
                    ++p->count;
                    p->pixels += t.patch.size();
                }
                // the swatch's colour: the average of what it paints (a pixel weighed by its alpha)
                uint64_t r = 0, g = 0, bl = 0, n = 0;
                for (size_t k = 0; k < t.patch.size(); ++k) {
                    const uint16_t c = t.patch[k];
                    const uint64_t a = t.alpha.empty() ? 1 : t.alpha[k];
                    r += (c >> 11) * a;
                    g += ((c >> 5) & 63) * a;
                    bl += (c & 31) * a;
                    n += a;
                }
                if (n) t.info.mean = static_cast<uint16_t>(((r / n) << 11) | ((g / n) << 5) | (bl / n));
                t.info.english = folder.id.empty() ? shown : folder.id + ":" + shown;   // its file's name, a mod's id before it
                t.info.mod = folder.title;
                t.info.own = t.info.available = t.sampled = true;
                t.lay.mirrored = false;   // side by side at first, every copy upright
                g_textures.push_back(std::move(t));
                const Texture& added = g_textures.back();
                patch::log("ground: %s\\%s: %d x %d px%s - %s", folder.where.c_str(), shown.c_str(), added.w, added.h,
                           added.alpha.empty() ? "" : ", with transparency", added.info.english.c_str());
                mod_note(folder, folder.names[i],
                         std::to_string(added.w) + " x " + std::to_string(added.h) + " px: the texture " + folder.id + ":" +
                             utf8_of(folder.names[i]) + " of the editor's Paint tool");
            }
        }
    }
    release_com(wic);
    if (com == S_OK || com == S_FALSE) CoUninitialize();
}

void read_textures() {
    if (g_textures_read) return;
    g_textures_read = true;
    const std::string text = read_text("editor\\textures.tsv");
    bool header = true;
    size_t a = 0;
    while (a < text.size()) {
        size_t b = text.find('\n', a);
        if (b == std::string::npos) b = text.size();
        std::string line = text.substr(a, b - a);
        a = b + 1;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty() || line[0] == '#') continue;
        if (header) {   // key english map x y
            header = false;
            continue;
        }
        const std::vector<std::string> f = fields(line);
        if (f.size() < 5) continue;
        Texture t;
        t.info.key = f[0];
        t.info.english = f[1];
        t.map = f[2];
        t.x = std::atoi(f[3].c_str());
        t.y = std::atoi(f[4].c_str());
        g_textures.push_back(t);
    }
    // sampled now: every campaign ground is read once, its patches cut out
    std::map<std::string, std::vector<size_t>> by_map;
    for (size_t i = 0; i < g_textures.size(); ++i) by_map[g_textures[i].map].push_back(i);
    for (const auto& m : by_map) {
        int w = 0, h = 0;
        std::vector<uint16_t> pixels, heights;
        const std::string image = "maps\\" + m.first + "\\" + m.first + ".vid";
        bool read = false;
        try {
            read = read_ground_picture(image, w, h, pixels, heights);
        } catch (const std::bad_alloc&) {   // a campaign ground read whole: 4 bytes a pixel for a moment
            patch::log("ground: not enough memory to read %s", image.c_str());
        }
        if (!read) {
            patch::log("ground: %s cannot be read - its textures are left out", image.c_str());
            continue;
        }
        for (size_t i : m.second) {
            Texture& t = g_textures[i];
            if (t.x < 0 || t.y < 0 || t.x + PATCH > w || t.y + PATCH > h) continue;
            t.patch.resize(PATCH * PATCH);
            uint32_t r = 0, g = 0, bl = 0;
            for (int y = 0; y < PATCH; ++y)
                for (int x = 0; x < PATCH; ++x) {
                    const uint16_t c = pixels[static_cast<size_t>(t.y + y) * w + t.x + x];
                    t.patch[y * PATCH + x] = c;
                    r += c >> 11;
                    g += (c >> 5) & 63;
                    bl += c & 31;
                }
            const uint32_t n = PATCH * PATCH;
            t.info.mean = static_cast<uint16_t>(((r / n) << 11) | ((g / n) << 5) | (bl / n));
            t.info.available = t.sampled = true;
        }
    }
    // File > New's meadow after them (ground_meadow: drawn at each pixel, no sample, no repeat), so
    // painting it beside a new map's ground leaves no seam; the swatch its mean over a 2048 x 1536 map
    {
        Texture t;
        t.info.key = "TexMeadow";
        t.info.english = "Meadow";
        t.info.meadow = true;
        uint32_t r = 0, g = 0, bl = 0, n = 0;
        for (int y = 0; y < 1536; y += 4)
            for (int x = 0; x < 2048; x += 4, ++n) {
                const uint16_t c = ground_meadow(x, y);
                r += c >> 11;
                g += (c >> 5) & 63;
                bl += c & 31;
            }
        t.info.mean = static_cast<uint16_t>(((r / n) << 11) | ((g / n) << 5) | (bl / n));
        t.info.available = t.sampled = true;
        g_textures.push_back(t);
    }
    const size_t game = g_textures.size();
    read_own_textures();
    for (const Texture& t : g_textures) g_texture_infos.push_back(t.info);
    patch::log("ground: %u textures (%u of the game's, %u own of mods\\textures and the mods' textures, %d own pictures left out)",
               static_cast<unsigned>(g_textures.size()), static_cast<unsigned>(game),
               static_cast<unsigned>(g_textures.size() - game), g_own_skipped);
}

// The texel a picture's pixel (x, y) takes when the texture is laid `lay` way: the picture's own coordinates
// anchor the laying, so strokes side by side continue one grid, whatever the turn. The turned picture
// (w x h, the sides swapped by a quarter turn) is repeated side by side, or mirrored every w (h) px - no
// seams: for the game's 128 x 128 samples x & 255 folded at 128, at 0 the laying they always had.
size_t texel(const Texture& t, int x, int y, TextureLay lay) {
    const int turn = lay.turn & 3;
    const int w = turn & 1 ? t.h : t.w, h = turn & 1 ? t.w : t.h;
    int u, v;
    if (lay.mirrored) {
        const int pw = 2 * w, ph = 2 * h;
        u = (x % pw + pw) % pw;
        v = (y % ph + ph) % ph;
        if (u >= w) u = pw - 1 - u;
        if (v >= h) v = ph - 1 - v;
    } else {
        u = (x % w + w) % w;
        v = (y % h + h) % h;
    }
    int sx = u, sy = v;   // the picture's pixel shown at (u, v) of its turned copy (clockwise turns)
    if (turn == 1) sx = v, sy = t.h - 1 - u;
    else if (turn == 2) sx = t.w - 1 - u, sy = t.h - 1 - v;
    else if (turn == 3) sx = t.w - 1 - v, sy = u;
    return static_cast<size_t>(sy) * t.w + sx;
}

// The texture's colour at a picture's pixel; the meadow's is drawn there, whatever the laying.
uint16_t sample(const Texture& t, int x, int y, TextureLay lay) {
    return t.info.meadow ? ground_meadow(x, y) : t.patch[texel(t, x, y, lay)];
}
uint16_t sample(const Texture& t, int x, int y) { return sample(t, x, y, t.lay); }

// The texture's alpha at a picture's pixel, 255 for an opaque one.
int sample_alpha(const Texture& t, int x, int y, TextureLay lay) { return t.alpha.empty() ? 255 : t.alpha[texel(t, x, y, lay)]; }
int sample_alpha(const Texture& t, int x, int y) { return sample_alpha(t, x, y, t.lay); }

// The way a texture is laid at first (TextureLay's comment): the Water tool's bed always lays it so.
TextureLay first_lay(const Texture& t) {
    TextureLay lay;
    lay.mirrored = !t.info.own;
    return lay;
}

uint16_t blend(uint16_t a, uint16_t b, float t) {
    if (t <= 0) return a;
    if (t >= 1) return b;
    const int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    const int r = static_cast<int>(ar + (br - ar) * t + 0.5f), g = static_cast<int>(ag + (bg - ag) * t + 0.5f),
              bl = static_cast<int>(ab + (bb - ab) * t + 0.5f);
    return static_cast<uint16_t>((r << 11) | (g << 5) | bl);
}

uint32_t hash(int x, int y) {
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

// The weight of a brush at a distance: full inside, falling off over the outer 45 %, the edge
// broken by a grain so it does not look drawn with a compass; a hard brush is full to its edge.
// (weight_at: d, the distance over the radius plus the grain)
float weight_at(float d, bool hard) {
    if (d >= 1) return 0;
    if (hard) return 1;
    const float t = d <= 0.55f ? 1.0f : (1.0f - d) / 0.45f;
    return t * t * (3 - 2 * t);
}
float grain_of(uint32_t h, bool hard) { return ((h & 255) / 255.0f - 0.5f) * (hard ? 0.03f : 0.12f); }
float weight(float distance, float radius, int x, int y, bool hard = false) {
    return weight_at(distance / radius + grain_of(hash(x, y), hard), hard);
}

// A brush's numbers worked out once for its size (2026-12-03, the brushes' speed): each offset's distance from the
// middle (std::hypot, a call into the C library) and that distance over the radius, and the grain of each of the 256
// values of a pixel's hash - weight() of a pixel is weight_at(over[offset] + grain[hash & 255]), the same divisions of
// the same numbers in the same order.
struct BrushTable {
    int r = -1;
    float radius = 0;
    bool hard = false;
    std::vector<float> distance, over;   // (r + 1) x (r + 1), by |dy| and |dx|
    float grain[256] = {};
};
const BrushTable& brush_table(int r, float radius, bool hard) {
    static BrushTable b;
    if (b.r != r || b.radius != radius || b.hard != hard) {
        b.r = -1;
        b.distance.resize(static_cast<size_t>(r + 1) * (r + 1));
        b.over.resize(b.distance.size());
        for (int dy = 0; dy <= r; ++dy)
            for (int dx = 0; dx <= r; ++dx) {
                const size_t k = static_cast<size_t>(dy) * (r + 1) + dx;
                b.distance[k] = std::hypot(static_cast<float>(dx), static_cast<float>(dy));
                b.over[k] = b.distance[k] / radius;
            }
        for (uint32_t h = 0; h < 256; ++h) b.grain[h] = grain_of(h, hard);
        b.r = r;
        b.radius = radius;
        b.hard = hard;
    }
    return b;
}

void touch(int x, int y) {
    if (g_x1 < g_x0) {
        g_x0 = g_x1 = x;
        g_y0 = g_y1 = y;
        return;
    }
    g_x0 = (std::min)(g_x0, x);
    g_y0 = (std::min)(g_y0, y);
    g_x1 = (std::max)(g_x1, x);
    g_y1 = (std::max)(g_y1, y);
}

// ---- the gravel bed's band ----
//
// Its colours are the top of the bed decal of the kind: frame 1 of the decal (a straight piece across
// the screen) from column BED_U0 and row BED_V0, BED_U x BED_V px, each row brought to the mean
// brightness (the decal is a rounded embankment, lit from above) and darkened to 13/16 - what the
// engine shows of the decal baked into the ground in play (l02: ~110, 100, 60 where the sprite is
// ~140, 115, 60). Along a rail the columns are laid mirrored, a whole number of BED_U to the rail
// (its ends meet the next rail's on the same column); across it the rows go from the line out to the
// band's edge on either side, so two rails joined either way round match. map_tool.py paint lays
// the band the same way.
constexpr int BED_U0 = 45, BED_U = 60, BED_V0 = 52, BED_V = 36, BED_SEGMENTS = 16, BED_RISE = 7;
BedKind g_bed_kinds[BED_KINDS] = {{612, "BedMeadow", "meadow"}, {615, "BedIce", "ice"}, {616, "BedVolcanic", "volcanic"},
                                  {617, "BedDesert", "desert"}};
std::vector<uint16_t> g_bed_patch[BED_KINDS];   // BED_V rows of BED_U
bool g_beds_read = false;

void read_beds() {
    if (g_beds_read) return;
    g_beds_read = true;
    for (int k = 0; k < BED_KINDS; ++k) {
        int w = 0, h = 0;
        std::vector<uint32_t> argb;
        const std::string image = "vid\\" + std::to_string(g_bed_kinds[k].nvid) + ".vid";
        if (!read_sprite_frame(image, 1, w, h, argb) || w < BED_U0 + BED_U || h < BED_V0 + BED_V) {
            patch::log("ground: %s cannot be read - no bed of that kind", image.c_str());
            continue;
        }
        bool whole = true;
        long long rows[BED_V] = {}, total = 0;
        for (int v = 0; v < BED_V; ++v)
            for (int u = 0; u < BED_U; ++u) {
                const uint32_t c = argb[static_cast<size_t>(BED_V0 + v) * w + BED_U0 + u];
                whole = whole && (c >> 24) != 0;
                rows[v] += ((c >> 16) & 255) + ((c >> 8) & 255) + (c & 255);
            }
        for (long long r : rows) total += r;
        if (!whole || total == 0) continue;
        std::vector<uint16_t>& p = g_bed_patch[k];
        uint32_t r5 = 0, g6 = 0, b5 = 0;
        for (int v = 0; v < BED_V; ++v)
            for (int u = 0; u < BED_U; ++u) {
                const uint32_t c = argb[static_cast<size_t>(BED_V0 + v) * w + BED_U0 + u];
                const long long div = static_cast<long long>(BED_V) * (rows[v] ? rows[v] : 1) * 16;
                auto level = [&](uint32_t x) { return static_cast<uint32_t>((std::min)(255LL, x * total * 13 / div)); };
                const uint32_t r = level((c >> 16) & 255), g = level((c >> 8) & 255), b = level(c & 255);
                p.push_back(static_cast<uint16_t>(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)));
                r5 += r >> 3;
                g6 += g >> 2;
                b5 += b >> 3;
            }
        const uint32_t n = BED_U * BED_V;
        g_bed_kinds[k].mean = static_cast<uint16_t>(((r5 / n) << 11) | ((g6 / n) << 5) | (b5 / n));
        g_bed_kinds[k].available = true;
    }
}

// A rail's line on the picture: BED_SEGMENTS straight pieces of the quadratic curve from its end 0
// through its middle to its end 1 (a straight rail's middle is on the line between its ends), each
// end at its point's height less the rail's altitude - the rail's own height, a ramp's raised end
// 11 higher -, the middle half way; all of it BED_RISE px up the screen, where the rail's sprite
// shows its sleepers (the middle of frame 1 is 7 px above the cell's), so the band is centred on
// the rail seen and not on its place.
struct BedLine {
    float x[BED_SEGMENTS + 1], y[BED_SEGMENTS + 1], s[BED_SEGMENTS + 1];
    float l, t, r, b;   // its box
};

BedLine bed_line(const BedRail& rail, float left, float top) {
    const rail::Rail q = rail::rail_of(rail.x, rail.y, rail.z, rail.direction);
    const rail::Point a = rail::end_of(q, 0), c = rail::end_of(q, 1);
    const float za = static_cast<float>(q.z0 - rail::ALTITUDE + BED_RISE), zc = static_cast<float>(q.z1 - rail::ALTITUDE + BED_RISE);
    const float ax = static_cast<float>(a.x) - left, ay = static_cast<float>(a.y) - za - top;
    const float bx = rail.x - left, by = rail.y - (za + zc) / 2 - top;
    const float cx = static_cast<float>(c.x) - left, cy = static_cast<float>(c.y) - zc - top;
    BedLine line;
    line.l = line.t = 1e9f;
    line.r = line.b = -1e9f;
    for (int i = 0; i <= BED_SEGMENTS; ++i) {
        const float t = static_cast<float>(i) / BED_SEGMENTS, m = 1 - t;
        line.x[i] = m * m * ax + 2 * t * m * bx + t * t * cx;
        line.y[i] = m * m * ay + 2 * t * m * by + t * t * cy;
        line.s[i] = i ? line.s[i - 1] + std::hypot(line.x[i] - line.x[i - 1], line.y[i] - line.y[i - 1]) : 0;
        line.l = (std::min)(line.l, line.x[i]);
        line.t = (std::min)(line.t, line.y[i]);
        line.r = (std::max)(line.r, line.x[i]);
        line.b = (std::max)(line.b, line.y[i]);
    }
    return line;
}

// ---- the live image ----

struct Format {
    bool z = false;
    int bits = 0;
    uint32_t r = 0, g = 0, b = 0, a = 0;
};

uint16_t convert(uint16_t c, const Format& f) {
    if (f.r == 0xf800) return c;   // R5G6B5
    const int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
    if (f.r == 0x7c00) return static_cast<uint16_t>((f.a ? 0x8000 : 0) | (r << 10) | ((g >> 1) << 5) | b);   // 555 / 1555
    if (f.r == 0x0f00) return static_cast<uint16_t>(0xf000 | ((r >> 1) << 8) | ((g >> 2) << 4) | (b >> 1));   // 4444
    return c;
}

// Writes a rectangle of one texture of the live image from the picture.
bool upload_texture(uint8_t* texture, const MemoryTile& t, int x0, int y0, int x1, int y1, bool heights) {
    if (!texture) return false;
    auto* surface = *reinterpret_cast<IDirectDrawSurface7**>(texture + TEXTURE_SURFACE);
    if (!surface) return false;
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    if (surface->Lock(nullptr, &d, DDLOCK_WAIT | DDLOCK_WRITEONLY | DDLOCK_NOSYSLOCK, nullptr) != DD_OK) return false;
    ++g_times.locks;
    Format f;
    f.z = (d.ddpfPixelFormat.dwFlags & DDPF_ZBUFFER) != 0;
    f.bits = f.z ? static_cast<int>(d.ddpfPixelFormat.dwZBufferBitDepth) : static_cast<int>(d.ddpfPixelFormat.dwRGBBitCount);
    f.r = d.ddpfPixelFormat.dwRBitMask;
    f.g = d.ddpfPixelFormat.dwGBitMask;
    f.b = d.ddpfPixelFormat.dwBBitMask;
    f.a = (d.ddpfPixelFormat.dwFlags & DDPF_ALPHAPIXELS) ? d.ddpfPixelFormat.dwRGBAlphaBitMask : 0;
    bool ok = f.bits == 16 && (heights == f.z);
    if (ok)
        for (int y = y0; y < y1; ++y) {
            auto* row = reinterpret_cast<uint16_t*>(static_cast<uint8_t*>(d.lpSurface) + (t.offset_y + y - t.y) * d.lPitch);
            for (int x = x0; x < x1; ++x) {
                const size_t i = static_cast<size_t>(y) * g_w + x;
                row[t.offset_x + x - t.x] = heights ? g_heights[i] : convert(g_pixels[i], f);
            }
        }
    surface->Unlock(nullptr);
    return ok;
}

// The rectangle (x0, y0) - (x1, y1) of the picture into the live image's textures.
void write_textures(int x0, int y0, int x1, int y1) {
    if (!g_vid) return;
    const double began = ground_clock();
    ++g_times.uploads;
    const auto* tiles = *reinterpret_cast<MemoryTile**>(g_vid + GV_TILES);
    auto** textures = *reinterpret_cast<uint8_t***>(g_vid + GV_TEXTURES);
    const int count = *reinterpret_cast<short*>(g_vid + GV_TEXTURE_COUNT);
    const bool with_heights = (*reinterpret_cast<uint16_t*>(g_vid + V_IMAGE_FLAGS) & 4) != 0;
    if (!tiles || !textures) return;
    static bool warned = false;
    for (int i = 0, guard = 0; guard < 4096; ++guard) {
        const MemoryTile& t = tiles[i];
        const int tx0 = (std::max)(x0, t.x), ty0 = (std::max)(y0, t.y);
        const int tx1 = (std::min)({x1, t.x + t.width, g_w}), ty1 = (std::min)({y1, t.y + t.height, g_h});
        if (tx0 < tx1 && ty0 < ty1 && t.texture >= 0 && t.texture < count) {
            const bool colour = upload_texture(textures[t.texture], t, tx0, ty0, tx1, ty1, false);
            const bool height = !with_heights || (t.texture + 1 < count && upload_texture(textures[t.texture + 1], t, tx0, ty0, tx1, ty1, true));
            if ((!colour || !height) && !warned) {
                warned = true;
                patch::log("ground: a texture of the live image could not be written (colour %d, heights %d)", colour, height);
            }
        }
        if (t.next <= 0) break;
        i = t.next;
    }
    g_times.upload += ground_clock() - began;
}

// A change of the rectangle (x0, y0) - (x1, y1) of the picture: written into the textures by the
// next frame (several dabs or steps a frame, one lock of each texture).
void upload(int x0, int y0, int x1, int y1) {
    if (g_pending_x1 < g_pending_x0) {
        g_pending_x0 = x0;
        g_pending_y0 = y0;
        g_pending_x1 = x1;
        g_pending_y1 = y1;
        return;
    }
    g_pending_x0 = (std::min)(g_pending_x0, x0);
    g_pending_y0 = (std::min)(g_pending_y0, y0);
    g_pending_x1 = (std::max)(g_pending_x1, x1);
    g_pending_y1 = (std::max)(g_pending_y1, y1);
}

bool to_picture(float x, float y, int& px, int& py) {
    px = static_cast<int>(std::floor(x - g_left));
    py = static_cast<int>(std::floor(y - g_top));
    return px >= 0 && py >= 0 && px < g_w && py < g_h;
}

template <typename F> void each_pixel(float x, float y, float radius, F f, bool hard = false) {
    int cx, cy;
    to_picture(x, y, cx, cy);
    const int r = static_cast<int>(std::ceil(radius));
    const int x0 = (std::max)(0, cx - r), y0 = (std::max)(0, cy - r), x1 = (std::min)(g_w, cx + r + 1),
              y1 = (std::min)(g_h, cy + r + 1);
    if (x0 >= x1 || y0 >= y1) return;
    const double began = ground_clock();
    // each pixel's weight from the brush's numbers (brush_table), as weight() works it out
    const BrushTable& b = brush_table(r, radius, hard);
    for (int py = y0; py < y1; ++py) {
        const float* over = &b.over[static_cast<size_t>(std::abs(py - cy)) * (r + 1)];
        for (int px = x0; px < x1; ++px) {
            const float w = weight_at(over[std::abs(px - cx)] + b.grain[hash(px, py) & 255], hard);
            if (w > 0) f(px, py, static_cast<size_t>(py) * g_w + px, w);
        }
    }
    g_times.paint += ground_clock() - began;
    ++g_times.paints;
    touch(x0, y0);
    touch(x1 - 1, y1 - 1);
    upload(x0, y0, x1, y1);
}

// ---- the relief ----
//
// A pixel of the picture is a point of the screen (x, y - z): ground raised by dz shows dz px higher
// and hides the ground behind it, ground lowered shows lower and may be hidden by the ground in front.
// So a column of the picture is drawn front to back - the ground's world y from the bottom of the
// screen up -, each pixel getting the first ground point that reaches it, and that point's texel is
// where the old heights showed it - or, for a point they did not show (hidden behind ground in front
// that is now lower), the hiding ground's texel with its light taken out and the point's own height.
// Between the cells' middles the heights are interpolated (the engine stands an object on its cell's
// height, which is the value at the middle).

// The relief's light. The engine's sun is where its shadows say: SpriteVid_DrawShadow throws a point of height h
// to x + 0.35 h, y - 0.7 h on the ground (right of the object and behind it), so the light comes from the left,
// from the viewer's side, high - toward (-0.35, 0.7, 1), 52 degrees over the ground. The campaign's pictures
// agree: their brightness against the slope of their GRID fits a light from that side best in 15 of the 20
// (azimuth 90-120 degrees, 60-70 high; strongest in l03, l04, l07, l08, l13), and as strong as the editor's
// (half ambient). Until 2026-12-02 the editor lit from the upper left and behind (-0.42, -0.50, 0.76): the
// face of a hill toward the viewer, the one seen best, came out dark - a raised hill looked like a pit. A
// picture the editor lit that way (a map's own picture saved before, frameSpeed 71 in its HEAD) keeps that
// light, so that flattening an old hill takes away the light it was drawn with; a picture lit from the sun has
// frameSpeed 72 (editor_newmap.cpp GROUND_SPEED_LIT), and so has every new map. A campaign ground and a
// picture whose GRID is flat have no light of the editor's in them and take the sun.
constexpr float SUN[3] = {-0.2756f, 0.5513f, 0.7875f};
constexpr uint16_t GROUND_SPEED = 71, GROUND_SPEED_LIT = 72;   // editor_newmap.cpp
constexpr float OLD_LIGHT[3] = {-0.42f, -0.50f, 0.76f};
bool g_light_lit = true;

// The rows past the map's last row (editor_edit.cpp "the rows past the GRID's last") are ground of their own: every
// function here takes a GRID with those rows in it, and past its last row the ground is that row's.
struct Grid {
    const short* z;
    int w, h;
    float at(float x, float y) const {
        const float fx = x / 8 - 0.5f, fy = y / 8 - 0.5f;
        const int x0 = floor_int(fx), y0 = floor_int(fy);
        const float tx = fx - x0, ty = fy - y0;
        auto cell = [&](int cx, int cy) {
            cx = (std::max)(0, (std::min)(w - 1, cx));
            cy = (std::max)(0, (std::min)(h - 1, cy));
            return static_cast<float>(z[cy * w + cx]);
        };
        const float top = cell(x0, y0) + (cell(x0 + 1, y0) - cell(x0, y0)) * tx;
        const float bottom = cell(x0, y0 + 1) + (cell(x0 + 1, y0 + 1) - cell(x0, y0 + 1)) * tx;
        return top + (bottom - top) * ty;
    }
    // the light on the ground at a point (see "the relief's light" below), half of it ambient (a face turned
    // from the sun stays readable), 1 on flat ground
    float light(float x, float y) const {
        const float dx = (at(x + 4, y) - at(x - 4, y)) / 8, dy = (at(x, y + 4) - at(x, y - 4)) / 8;
        return light_of(dx, dy);
    }
    static float light_of(float dx, float dy) {
        const float* l = g_light_lit ? SUN : OLD_LIGHT;
        const float n = sqrt_float(dx * dx + dy * dy + 1);
        return 0.5f + 0.5f * (std::max)(0.0f, (-dx * l[0] - dy * l[1] + l[2]) / n) / l[2];
    }
};

// A GRID down one column of the picture (the relief walks a column at a time): Grid::at's first step - each cell
// row's value between the two cells around x - done once for the rows lo..hi, so at() down the column is its second
// step alone; the same arithmetic in the same order, the same numbers (2026-12-03: a Ground height stroke of radius 12
// spent 40 ms a frame in the relief in the test rig, most of it in Grid::at). A row outside lo..hi asks the GRID.
struct GridColumn {
    const Grid* grid = nullptr;
    float x = 0;
    int lo = 0, hi = -1;
    std::vector<float> rows;
    void make(const Grid& g, float column_x, int first, int last) {
        grid = &g;
        x = column_x;
        lo = (std::max)(0, first);
        hi = (std::min)(g.h - 1, last);
        if (hi < lo) return;
        rows.resize(static_cast<size_t>(hi - lo + 1));
        const float fx = x / 8 - 0.5f;
        const int x0 = floor_int(fx);
        const float tx = fx - x0;
        const int ca = (std::max)(0, (std::min)(g.w - 1, x0)), cb = (std::max)(0, (std::min)(g.w - 1, x0 + 1));
        for (int r = lo; r <= hi; ++r) {
            const float a = static_cast<float>(g.z[r * g.w + ca]), b = static_cast<float>(g.z[r * g.w + cb]);
            rows[static_cast<size_t>(r - lo)] = a + (b - a) * tx;
        }
    }
    float at(float y) const {
        const float fy = y / 8 - 0.5f;
        const int y0 = floor_int(fy);
        const float ty = fy - y0;
        const int ra = (std::max)(0, (std::min)(grid->h - 1, y0)), rb = (std::max)(0, (std::min)(grid->h - 1, y0 + 1));
        if (ra < lo || rb > hi || ra > hi || rb < lo) return grid->at(x, y);
        const float top = rows[static_cast<size_t>(ra - lo)], bottom = rows[static_cast<size_t>(rb - lo)];
        return top + (bottom - top) * ty;
    }
};

// A GRID's light down a column (Grid::light at x): its columns at x - 4, x and x + 4.
struct LightColumns {
    GridColumn left, middle, right;
    void make(const Grid& g, float x, int first, int last) {
        left.make(g, x - 4, first, last);
        middle.make(g, x, first, last);
        right.make(g, x + 4, first, last);
    }
    float at(float y) const { return middle.at(y); }
    float light(float y) const {
        const float dx = (right.at(y) - left.at(y)) / 8, dy = (middle.at(y + 4) - middle.at(y - 4)) / 8;
        return Grid::light_of(dx, dy);
    }
};

uint16_t lit(uint16_t c, float f) {
    if (f > 0.995f && f < 1.005f) return c;
    const int r = (std::min)(31, static_cast<int>((c >> 11) * f + 0.5f)), g = (std::min)(63, static_cast<int>(((c >> 5) & 63) * f + 0.5f)),
              b = (std::min)(31, static_cast<int>((c & 31) * f + 0.5f));
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

// ---- baked shadows ----
//
// An object's shadow baked into the picture (the editor's Bake, editor_edit.cpp; shadow_bake.h) darkens the pixels it
// falls on as the engine's shadow darkens the ground: the front faces' colour 0xa4 multiplies it (164/255), once
// wherever shadows overlap. g_shaded says which pixels have it. The brushes keep it: what they paint there is darkened
// the same (a texture painted under a rock's baked shadow is in its shadow), the ground they lay anew (the relief, the
// Water tool's right button) comes without it, and at the end of every stroke the pixels it changed are shaded again
// from the baked objects and the depth as they are now (ground_stroke_end): ground raised or lowered under a shadow
// takes the shadow's new shape. The shade is taken out by dividing (exact for a pixel shaded here: rounded back, the
// darkened channel gives the same value again).
constexpr float BAKED_SHADE = 164 / 255.0f;

uint16_t unlit(uint16_t c, float f) {
    const int r = (std::min)(31, static_cast<int>((c >> 11) / f + 0.5f)), g = (std::min)(63, static_cast<int>(((c >> 5) & 63) / f + 0.5f)),
              b = (std::min)(31, static_cast<int>((c & 31) / f + 0.5f));
    return static_cast<uint16_t>((r << 11) | (g << 5) | b);
}

// The colour c a brush lays on pixel i, with the pixel's baked shadow.
uint16_t shade_kept(size_t i, uint16_t c) { return i < g_shaded.size() && g_shaded[i] ? lit(c, BAKED_SHADE) : c; }

// The baked objects' shadow strips on the picture with their boxes (shadow_bake::strip_of reads the objects: the game
// thread's), for the rows of a part of the pool to pick theirs.
struct BakedStrip {
    std::vector<shadow_bake::Point> points;
    int x0, y0, x1, y1;
};
constexpr int SHADOW_ROWS_GRAIN = 16384;   // a part of the pool takes rows of at least this many pixels together
std::vector<BakedStrip> baked_strips(const std::vector<uint8_t*>& baked) {
    std::vector<BakedStrip> out;
    out.reserve(baked.size());
    for (uint8_t* o : baked) {
        BakedStrip b;
        b.points = shadow_bake::strip_of(o, g_left, g_top);
        if (shadow_bake::strip_box(b.points, b.x0, b.y0, b.x1, b.y1)) out.push_back(std::move(b));
    }
    return out;
}

// The baked shadows of the picture's rectangle x0..x1, y0..y1 (px, both in) made anew: each pixel shaded where a baked
// object's shadow falls now, unshaded where none does. Within a stroke (its step has the change). How many changed.
int redo_shadows(int x0, int y0, int x1, int y1) {
    x0 = (std::max)(0, x0);
    y0 = (std::max)(0, y0);
    x1 = (std::min)(g_w - 1, x1);
    y1 = (std::min)(g_h - 1, y1);
    if (!g_ready || x1 < x0 || y1 < y0 || g_shaded.size() != g_pixels.size()) return 0;
    std::vector<uint8_t*> baked;
    editor_baked_objects(baked);
    const int w = x1 - x0 + 1, h = y1 - y0 + 1;
    if (baked.empty()) {   // nothing to shade: only a shade left of an object gone
        bool any = false;
        for (int y = y0; y <= y1 && !any; ++y)
            for (int x = x0; x <= x1 && !any; ++x) any = g_shaded[static_cast<size_t>(y) * g_w + x] != 0;
        if (!any) return 0;
    }
    std::vector<uint8_t> mask(static_cast<size_t>(w) * h, 0);
    // The baked objects' strips read here (the objects are the engine's), then the rows of the rectangle on the pool's
    // threads (thread_pool.h; since 2026-12-09): a part lays every strip onto its own rows of the mask and shades or
    // unshades its own rows of the picture - a pixel's shade depends on the strips and the depth alone, which nothing
    // changes meanwhile. One thread: all the rows in one go, the same numbers.
    const std::vector<BakedStrip> strips = baked_strips(baked);
    struct Changed {
        int n, x0, y0, x1, y1;
    } parts[pool::MAX_PARTS];
    for (Changed& c : parts) c = {0, x1, y1, x0, y0};
    auto rows = [&](int begin, int end, int part) {
        const int ry0 = y0 + begin, ry1 = y0 + end - 1;
        for (const BakedStrip& b : strips)
            if (b.y1 >= ry0 && b.y0 <= ry1) shadow_bake::lay(b.points, g_heights.data(), g_w, g_h, x0, y0, x1, y1, ry0, ry1, mask.data());
        Changed& c = parts[part];
        for (int y = ry0; y <= ry1; ++y)
            for (int x = x0; x <= x1; ++x) {
                const size_t i = static_cast<size_t>(y) * g_w + x;
                const uint8_t want = mask[static_cast<size_t>(y - y0) * w + (x - x0)];
                if (want == g_shaded[i]) continue;
                if (want) g_pixels[i] = lit(g_pixels[i], BAKED_SHADE);
                else   // the picture's own colour when it is the one under the shade (dividing back can be a step off it)
                    g_pixels[i] = i < g_original_pixels.size() && lit(g_original_pixels[i], BAKED_SHADE) == g_pixels[i] ? g_original_pixels[i]
                                                                                                           : unlit(g_pixels[i], BAKED_SHADE);
                g_shaded[i] = want;
                ++c.n;
                c.x0 = (std::min)(c.x0, x);
                c.y0 = (std::min)(c.y0, y);
                c.x1 = (std::max)(c.x1, x);
                c.y1 = (std::max)(c.y1, y);
            }
    };
    pool::for_each(h, (std::max)(1, SHADOW_ROWS_GRAIN / w), rows);
    int changed = 0, cx0 = x1, cy0 = y1, cx1 = x0, cy1 = y0;
    for (const Changed& c : parts) {
        changed += c.n;
        cx0 = (std::min)(cx0, c.x0);
        cy0 = (std::min)(cy0, c.y0);
        cx1 = (std::max)(cx1, c.x1);
        cy1 = (std::max)(cy1, c.y1);
    }
    if (changed) {
        touch(cx0, cy0);
        touch(cx1, cy1);
        upload(cx0, cy0, cx1 + 1, cy1 + 1);
    }
    return changed;
}

template <typename V> void release(V& v) { V().swap(v); }   // clear() keeps the memory

// ---- the land ----

bool land_on(int gw, int gh) {
    return !g_land.empty() && g_land.size() == g_pixels.size() && gw == g_land_gw && gh == g_land_gh &&
           g_shade.size() == g_land_grid.size() && g_land_light.size() == g_land_grid.size();
}
bool land_on() { return land_on(g_land_gw, g_land_gh); }
Grid land_grid() { return Grid{g_land_grid.data(), g_land_gw, g_land_gh}; }
Grid land_light() { return Grid{g_land_light.data(), g_land_gw, g_land_gh}; }

// The land's pixel of the ground point (x, y) - the column px -, or -1 off the picture.
long long land_index(int px, float x, float y) {
    const int row = floor_int(y - land_grid().at(x, y) - g_top + 0.5f);
    if (px < 0 || px >= g_w || row < 0 || row >= g_h) return -1;
    return static_cast<long long>(row) * g_w + px;
}

// A square of the land: its first pixel and size.
void land_tile_rect(int t, int& x0, int& y0, int& w, int& h) {
    const int across = (g_w + LAND_TILE - 1) / LAND_TILE;
    x0 = t % across * LAND_TILE;
    y0 = t / across * LAND_TILE;
    w = (std::min)(LAND_TILE, g_w - x0);
    h = (std::min)(LAND_TILE, g_h - y0);
}

void land_keep(size_t j);
// land_keep, and when there is no memory for it the land given up (the relief draws from the picture): false then.
bool land_keep_or_give_up(size_t j) {
    try {
        land_keep(j);
    } catch (const std::bad_alloc&) {
        release(g_land);
        release(g_land_tiles);
        release(g_land_before);
        patch::log("ground: not enough memory to keep the ground's own colours any more - the relief draws from the picture");
        return false;
    }
    return true;
}

// Before the stroke changes the land's pixel j: its square kept as it was (once a stroke).
void land_keep(size_t j) {
    const int across = (g_w + LAND_TILE - 1) / LAND_TILE;
    const int t = static_cast<int>(j % g_w) / LAND_TILE + static_cast<int>(j / g_w) / LAND_TILE * across;
    if (g_land_kept[t]) return;
    g_land_kept[t] = 1;
    g_land_tiles.push_back(t);
    int x0, y0, w, h;
    land_tile_rect(t, x0, y0, w, h);
    for (int y = 0; y < h; ++y) {
        const uint16_t* row = &g_land[static_cast<size_t>(y0 + y) * g_w + x0];
        g_land_before.insert(g_land_before.end(), row, row + w);
    }
}

void band_liquids(const Grid& ground, int grid_rows);   // Paint's band rule: the liquids of the stroke (below)
void band_liquids_forget();
bool band_liquid(int gx, int r);

// The picture's pixel (px, py) painted with colour c, as much as a: the land of the ground it shows
// gets it too - every point from its own (its height texel's level) to the next row's, so a slope seen
// at a grazing angle, several points of ground in a row, is painted whole (at most 64 points a pixel).
// The pixel's own point takes c; each further one its own colour, `own(j, y)` - the land's pixel j of the point y: the
// texture's texel there, or its original -, where the caller gives one. Until 2026-12-16 every point took c: the points
// one pixel shows at a grazing angle - a lake's steep shore - got that pixel's colour in a column of the land, up to 64
// rows of one colour, and ground raised there later (FLATTEN over the bed) showed it as vertical streaks (the test rig,
// tools/ground_fuzz.py seed 24, on the build before the rows past the map as on the one after; in a model of a shore
// painted with the right button and flattened, 46 px a column in runs of 16 and more, 0 after).
// Called before the pixel's height texel changes.
// The land's pixels pixel (px, py), i, paints (land_paint) and the ground point of each: the points from its own (its
// height texel's level) to the next row's, a level apart - and the land's rows between their first and the next row's
// point's that those steps passed over. A point's land row is its screen row by the land's GRID (land_index); where the
// ground falls toward the viewer a level of it is more than a row, and where the texels stand a little off that GRID (a
// liquid's bed and shore, which REPAIR MAP leaves, or a picture's fine relief) the rows of two pixels in a column are two
// apart: until 2026-12-18 the row between them kept its old colour, and a later stroke of Ground height that drew the ground
// there from the land showed it - green specks in a Desert stroke after SMOOTH and RAISE over it (the maintainer's
// ChokePoint, 2026-12-17: 132 land rows left in that stroke's columns). Returns the number (at most LAND_ROWS).
constexpr int LAND_ROWS = 128;
int land_rows_of(int px, int py, size_t i, long long* js, float* ys) {
    const float x = px + g_left + 0.5f;
    const float y0 = py + g_top + (g_heights[i] - 1026) / 8.0f;
    float y1 = y0 + 1;
    if (py + 1 < g_h) y1 = (std::max)(y1, py + 1 + g_top + (g_heights[i + g_w] - 1026) / 8.0f);
    const int n = (std::min)(64, (std::max)(1, ceil_int(y1 - y0 - 0.01f)));
    int m = 0;
    long long last = -1;
    for (int k = 0; k < n; ++k) {
        const long long j = land_index(px, x, y0 + k);
        if (j < 0 || j == last) continue;
        last = j;
        js[m] = j;
        ys[m++] = y0 + k;
    }
    const int steps = m;
    const Grid lg = land_grid();
    const int r0 = floor_int(y0 - lg.at(x, y0) - g_top + 0.5f), r1 = floor_int(y1 - lg.at(x, y1) - g_top + 0.5f);
    for (int r = r0 + 1; r < r1 && r - r0 <= 64 && m < LAND_ROWS; ++r) {
        if (r < 0 || r >= g_h) continue;
        const long long j = static_cast<long long>(r) * g_w + px;
        bool had = false;
        for (int k = 0; k < steps && !had; ++k) had = js[k] == j;
        if (had) continue;
        js[m] = j;
        ys[m++] = y0 + (y1 - y0) * (r - r0) / static_cast<float>(r1 - r0);
    }
    return m;
}

void land_paint(int px, int py, size_t i, uint16_t c, float a, const std::function<uint16_t(size_t, float)>& own = nullptr) {
    if (!g_stroke || !land_on() || a <= 0) return;
    long long js[LAND_ROWS];
    float ys[LAND_ROWS];
    const int m = land_rows_of(px, py, i, js, ys);
    for (int k = 0; k < m; ++k) {
        const size_t j = static_cast<size_t>(js[k]);
        if (!land_keep_or_give_up(j)) return;
        const uint16_t to = own && k != 0 ? own(j, ys[k]) : c;
        g_land[j] = blend(g_land[j], to, a);
    }
}

// The land's row of the one ground point pixel (px, py) shows, as land_paint finds it - LAND_SEVERAL when the pixel paints
// several (a slope seen at a grazing angle, rows passed over: land_rows_of), LAND_NONE when its point is off the picture.
// Called while the land is on.
int land_row_of(int px, int py, size_t i) {
    long long js[LAND_ROWS];
    float ys[LAND_ROWS];
    const int m = land_rows_of(px, py, i, js, ys);
    if (m > 1) return -2;
    return m == 0 ? -1 : static_cast<int>(js[0] / g_w);
}

// The ground's own colour where the pixel i (px, py) shows it at its original height: the land there
// (without the land, the original picture's pixel).
uint16_t land_at_original(int px, int py, size_t i) {
    if (!land_on()) return g_original_pixels[i];
    // the original as read: the land's pixel i is what the picture showed here. Read by the GRID's level the row was
    // another one wherever the picture's depth does not follow the GRID exactly - on a campaign terrain's relief the Water
    // tool's eraser drew bushes and paths shifted over the whole of its way (l05's terrain: 153,760 px, 2026-12-11)
    if (g_original_made.size() == g_land.size() && !g_original_made[i]) return g_land[i];
    const float x = px + g_left + 0.5f, y = py + g_top + (g_original_heights[i] - 1026) / 8.0f;
    const long long j = land_index(px, x, y);
    return j < 0 ? g_original_pixels[i] : g_land[static_cast<size_t>(j)];
}

// The original at pixel i (px, py) made anew (the Water tool's land given back where the original was
// under a liquid): the ground's own colour of the point it shows at that height becomes it, and so does
// the land's pixel i. On a map loaded with water the land's rows under the water are the picture's,
// which the Water tool never moved when it lowered the GRID: laid for the lowered GRID they are off by
// the lake's depth, and the rows the new land's points do not reach kept the bed - a Ground height
// stroke there drew it (a band of lava's colour up a hill raised on dried lava).
void land_take_original(int px, int py, size_t i) {
    if (!g_stroke || !land_on()) return;
    const long long at = land_index(px, px + g_left + 0.5f, py + g_top + (g_original_heights[i] - 1026) / 8.0f);
    try {
        land_keep(i);
        if (at >= 0) land_keep(static_cast<size_t>(at));
    } catch (const std::bad_alloc&) {
        release(g_land);
        release(g_land_tiles);
        release(g_land_before);
        patch::log("ground: not enough memory to keep the ground's own colours any more - the relief draws from the picture");
        return;
    }
    g_land[i] = g_original_pixels[i];
    if (at >= 0) g_land[static_cast<size_t>(at)] = g_original_pixels[i];
}

// ---- the Paint tool's colours of a stroke ----
//
// A Paint stroke lays the same colour on a pixel however many of its dabs go over it - the texture's texel there, lit
// as the ground the pixel shows (or as the picture's own relief there), with the pixel's baked shadow, and the same for
// the land, on the same point of the land; only how much of it a dab lays changes (the brush's weight there). Working it
// out took most of a dab's time (the light of the ground is two slopes of the GRID, eight of its points), and a drag
// lays some five dabs on a pixel, a brush waved back and forth many more. So a stroke keeps each pixel's colours and its
// land's row once worked out, in squares of 64 x 64 px made as the brush reaches them (8 bytes a pixel, at most
// PAINT_SQUARES of them - 16 MB - then the rest worked out a dab at a time as before), freed when the stroke ends. Kept
// for one texture, laid one way, and one GRID: another of these (a key during the stroke) starts the squares again. What
// they hold does not change during a Paint stroke - it changes neither the heights the light and the land's point are
// read at, nor the GRID, nor the baked shadows (they are made again when the stroke ends) - so the colours laid are
// those a dab worked out for itself before (2026-12-03).
constexpr int PAINT_SQUARE = 64, PAINT_SQUARES = 512;
constexpr int16_t LAND_NONE = -1, LAND_SEVERAL = -2;   // PaintSquare::land_row: no point of the land, several (worked out each time)
struct PaintSquare {
    uint16_t pixel[PAINT_SQUARE * PAINT_SQUARE];   // the colour the picture's pixel gets
    uint16_t land[PAINT_SQUARE * PAINT_SQUARE];    // the colour the land gets there
    int16_t land_row[PAINT_SQUARE * PAINT_SQUARE]; // the land's row of the one point it shows (land_paint), or LAND_*
    uint8_t alpha[PAINT_SQUARE * PAINT_SQUARE];    // the texel's alpha (an own PNG's; 255 opaque)
    uint8_t known[PAINT_SQUARE * PAINT_SQUARE];    // worked out already
};
struct PaintColours {
    std::vector<std::unique_ptr<PaintSquare>> squares;   // the picture's squares, row by row (empty: none kept)
    int across = 0, made = 0;
    int texture = -1, turn = 0;
    bool mirrored = false, land = false, full = false;
    const short* grid = nullptr;
    int gw = 0, gh = 0;
} g_paint_colours;

void paint_colours_forget() { g_paint_colours = PaintColours(); }

// A Paint dab's own table (ground_paint): per pixel of the brush's square the share laid (-1: nothing), and the colour
// and row the land gets there; and the squares of the colours each row of it crosses. Kept between dabs for the memory.
struct DabCell {
    float a;
    uint16_t land_colour;
    int16_t land_row;
};
std::vector<DabCell> g_dab;
std::vector<PaintSquare*> g_dab_squares;
constexpr int PAINT_ROWS_GRAIN = 4096;   // a part of the pool takes rows of at least this many pixels together

// The squares are for the texture, its laying, the GRID and the land (on or given up): another starts them again.
void paint_colours_for(int texture, const Grid& grid, bool land) {
    PaintColours& p = g_paint_colours;
    const TextureLay lay = g_textures[texture].lay;
    if (p.texture == texture && p.turn == lay.turn && p.mirrored == lay.mirrored && p.grid == grid.z && p.gw == grid.w &&
        p.gh == grid.h && p.land == land)
        return;
    paint_colours_forget();
    p.texture = texture;
    p.turn = lay.turn;
    p.mirrored = lay.mirrored;
    p.grid = grid.z;
    p.gw = grid.w;
    p.gh = grid.h;
    p.land = land;
}

// The square of pixel (px, py) - made when missing; null when no more may be made (or there is no memory for it): that
// pixel's colours are worked out by the dab.
PaintSquare* paint_square(int px, int py) {
    PaintColours& p = g_paint_colours;
    if (p.full) return nullptr;
    try {
        if (p.squares.empty()) {
            p.across = (g_w + PAINT_SQUARE - 1) / PAINT_SQUARE;
            p.squares.resize(static_cast<size_t>(p.across) * ((g_h + PAINT_SQUARE - 1) / PAINT_SQUARE));
        }
        std::unique_ptr<PaintSquare>& s = p.squares[static_cast<size_t>(py / PAINT_SQUARE) * p.across + px / PAINT_SQUARE];
        if (!s) {
            if (p.made >= PAINT_SQUARES) {
                p.full = true;
                return nullptr;
            }
            s.reset(new PaintSquare);
            std::memset(s->known, 0, sizeof s->known);
            ++p.made;
        }
        return s.get();
    } catch (const std::bad_alloc&) {
        p.full = true;
        return nullptr;
    }
}
}  // namespace

void ground_shade_follow(int cx, int cy, int level) {
    if (!g_stroke || !land_on() || cx < 0 || cy < 0 || cx >= g_land_gw || cy >= g_land_gh) return;
    g_shade[static_cast<size_t>(cy) * g_land_gw + cx] = static_cast<short>(level);
    g_land_light[static_cast<size_t>(cy) * g_land_gw + cx] = static_cast<short>(level);
}

// The picture and everything kept of it: 15 bytes a pixel (the picture, its heights, their originals,
// the texture of each pixel, its baked shadow, and the stroke's copy of them, reserved here so that a stroke never asks
// for that much memory again). Out of memory, all of it is given back and the tools stay off. Then
// the land, 2 bytes a pixel more, which the tools can do without.
bool ground_prepare(const std::string& map, float x, float y, void* vid, const short* grid, int gw, int gh, std::string& why,
                    bool& no_memory) {
    no_memory = false;
    if (g_ready) return true;
    const std::string image = map_ground_image(map);
    uint16_t frame_speed = 0;
    try {
        memory_test_point("prepare");
        if (image.empty() || !read_ground_picture(image, g_w, g_h, g_pixels, g_heights, &frame_speed)) {
            why = image.empty() ? map : image;
            return false;
        }
        const size_t n = g_pixels.size();
        g_textures_of.assign(n, NO_TEXTURE);
        g_shaded.assign(n, 0);
        g_original_pixels = g_pixels;
        g_original_heights = g_heights;
        g_read_hash = 0;
        g_read_hash = ground_hash();
        g_stroke_pixels.reserve(n);
        g_stroke_heights.reserve(n);
        g_stroke_textures.reserve(n);
        g_stroke_shaded.reserve(n);
    } catch (const std::bad_alloc&) {
        const int w = g_w, h = g_h;
        ground_reset();
        no_memory = g_prepare_failed = true;
        why = image;
        patch::log("ground: %s (%dx%d) - not enough memory to paint it, the ground tools stay off", image.c_str(), w, h);
        return false;
    }
    g_prepare_failed = false;
    g_image = image;
    g_left = x - g_w / 2.0f;
    g_top = y - g_h / 2.0f;
    g_vid = static_cast<uint8_t*>(vid);
    g_ready = true;
    // the relief's light: the sun, but for a picture the editor lit before from the upper left
    bool flat = true;
    for (int i = 1; grid && i < gw * gh && flat; ++i) flat = grid[i] == grid[0];
    g_light_lit = frame_speed == GROUND_SPEED_LIT || campaign_ground_image(image) || flat;
    if (!g_light_lit) patch::log("ground: %s was lit by an earlier editor (from the upper left) - its relief keeps that light", image.c_str());
    // the land (2 bytes a pixel more): without the memory for it the tools work, the relief drawing
    // from the picture as before
    if (grid && gw > 0 && gh > 0) {
        try {
            memory_test_point("land");
            g_land = g_pixels;
            g_original_made.assign(g_pixels.size(), 0);
            g_water_lowered.assign(g_pixels.size(), 0);
            g_land_grid.assign(grid, grid + static_cast<size_t>(gw) * gh);
            g_shade = g_land_grid;
            g_land_light = g_land_grid;
            g_shade_start.reserve(g_shade.size());
            g_land_kept.assign(static_cast<size_t>((g_w + LAND_TILE - 1) / LAND_TILE) * ((g_h + LAND_TILE - 1) / LAND_TILE), 0);
            g_land_gw = gw;
            g_land_gh = gh;
        } catch (const std::bad_alloc&) {
            release(g_land);
            release(g_original_made);
            release(g_water_lowered);
            release(g_land_grid);
            release(g_land_light);
            release(g_land_kept);
            release(g_shade);
            release(g_shade_start);
            g_land_gw = g_land_gh = 0;
            patch::log("ground: not enough memory to keep the ground's own colours - the relief draws from the picture");
        }
    }
    patch::log("ground: %s %dx%d ready to paint", image.c_str(), g_w, g_h);
    return true;
}

bool ground_ready() { return g_ready; }
bool ground_prepare_failed() { return g_prepare_failed; }

bool ground_too_big(const std::string& map, int& w, int& h) {
    if (map != g_size_map) {
        g_size_map = map;
        g_size_w = g_size_h = 0;
        g_size_over = ground_image_size(map_ground_image(map), g_size_w, g_size_h) && map_area_band(g_size_w, g_size_h) == 2;
    }
    w = g_size_w;
    h = g_size_h;
    return g_size_over;
}

void ground_flush() {
    if (g_pending_x1 < g_pending_x0) return;
    const int x0 = g_pending_x0, y0 = g_pending_y0, x1 = g_pending_x1, y1 = g_pending_y1;
    g_pending_x0 = 0;
    g_pending_x1 = -1;
    if (g_ready) write_textures(x0, y0, x1, y1);
}

void ground_reset() {
    g_ready = g_painted = g_stroke = false;
    paint_colours_forget();
    g_vid = nullptr;
    g_w = g_h = 0;
    g_x0 = g_y0 = 0;
    g_x1 = g_y1 = -1;
    g_pending_x0 = g_pending_y0 = 0;
    g_pending_x1 = g_pending_y1 = -1;
    g_image.clear();
    release(g_pixels);
    release(g_heights);
    release(g_original_pixels);
    release(g_original_heights);
    release(g_stroke_pixels);
    release(g_stroke_heights);
    release(g_textures_of);
    release(g_stroke_textures);
    release(g_shaded);
    release(g_stroke_shaded);
    release(g_land);
    release(g_original_made);
    release(g_water_lowered);
    std::unordered_map<uint32_t, Dry>().swap(g_dry);
    release(g_land_grid);
    release(g_land_light);
    release(g_land_kept);
    release(g_shade);
    release(g_shade_start);
    release(g_land_tiles);
    release(g_land_before);
    g_land_gw = g_land_gh = 0;
    g_prepare_failed = false;
    g_size_map.clear();
}

void ground_keep() {
    g_kept = KeptGround();
    if (!g_ready) return;
    g_kept.valid = true;
    g_kept.painted = g_painted;
    g_kept.image = g_image;
    g_kept.w = g_w;
    g_kept.h = g_h;
    // moved, not copied (5 bytes a pixel less at the run's start); the picture goes with the level
    // the run loads, so the rest is freed now and the run has that memory too
    g_kept.original_pixels = std::move(g_original_pixels);
    g_kept.original_heights = std::move(g_original_heights);
    g_kept.textures_of = std::move(g_textures_of);
    g_kept.water = std::move(g_water_lowered);
    g_kept.dry = std::move(g_dry);
    ground_reset();
}

bool ground_kept() { return g_kept.valid; }

void ground_take_kept() {
    if (!g_kept.valid) return;
    KeptGround k = std::move(g_kept);
    g_kept = KeptGround();
    if (!g_ready || k.w != g_w || k.h != g_h || k.original_pixels.size() != g_pixels.size() || k.textures_of.size() != g_pixels.size()) {
        patch::log("ground: the picture kept over the run does not fit the one loaded again (%dx%d, now %dx%d) - not taken", k.w, k.h, g_w, g_h);
        return;
    }
    g_original_pixels = std::move(k.original_pixels);
    g_original_heights = std::move(k.original_heights);
    g_textures_of = std::move(k.textures_of);
    if (k.water.size() == g_pixels.size() && g_water_lowered.size() == g_pixels.size()) {
        g_water_lowered = std::move(k.water);
        g_dry = std::move(k.dry);
    }
    g_image = k.image;
    g_painted = k.painted;
    patch::log("ground: back from the run - the original picture is %s's again%s", g_image.c_str(), g_painted ? " (painted)" : "");
}

const std::vector<GroundTexture>& ground_textures() {
    read_textures();
    return g_texture_infos;
}

int ground_own_skipped() {
    read_textures();
    return g_own_skipped;
}

TextureLay ground_texture_lay(int texture) {
    read_textures();
    return texture >= 0 && texture < static_cast<int>(g_textures.size()) ? g_textures[texture].lay : TextureLay{};
}

void ground_set_texture_lay(int texture, TextureLay lay) {
    read_textures();
    if (texture < 0 || texture >= static_cast<int>(g_textures.size()) || g_textures[texture].info.meadow) return;
    lay.turn &= 3;
    g_textures[texture].lay = lay;
}

bool ground_texture_sample(int texture, std::vector<uint16_t>& patch) {
    read_textures();
    if (texture < 0 || texture >= static_cast<int>(g_textures.size()) || !g_textures[texture].sampled ||
        g_textures[texture].info.own || g_textures[texture].info.meadow)
        return false;
    patch = g_textures[texture].patch;
    return true;
}

void ground_stroke_begin() {
    if (!g_ready) return;
    const double began = ground_clock();
    paint_colours_forget();
    band_liquids_forget();
    g_stroke = true;
    g_stroke_shadows = false;
    memory_test_point("begin");   // the copies below: tests make them fail (LOCOFIX_FAIL=begin), see ground_stroke_drop
    g_stroke_pixels = g_pixels;
    g_stroke_heights = g_heights;
    g_stroke_textures = g_textures_of;
    g_stroke_shaded = g_shaded;
    g_x0 = 0;
    g_x1 = -1;
    for (int t : g_land_tiles) g_land_kept[t] = 0;
    g_land_tiles.clear();
    g_land_before.clear();
    g_shade_start = g_shade;
    g_times.begin += ground_clock() - began;
}

// The light and shade drawn into the picture's own relief at pixel (px, py). A campaign picture has relief drawn into
// it that the GRID does not have - l13's lava spikes stand up to 140 levels over flat cells - and its height texture
// holds that relief only as a depth per row (a spike is about one level across its width, a sprite's depth), so no
// slope of it tells a lit side from a shaded one; the authors' light is in the colours alone. So the pixel's brightness
// in the picture as it was loaded, against the mean brightness of the same surface around it (the pixels within 6 px
// whose height is within 20 levels of its own: the spike, not the ground beside it), is the light kept: painted over,
// the spike keeps its lit side, its shaded side and its drawn detail in the new texture's colour. Held to 0.4-1.8.
float picture_shading(int px, int py) {
    auto lum = [](size_t j) {
        const uint16_t c = g_original_pixels[j];
        return 2.0f * (c >> 11) + ((c >> 5) & 63) + 2.0f * (c & 31);
    };
    const size_t i = static_cast<size_t>(py) * g_w + px;
    const int h = g_original_heights[i];
    float sum = 0;
    int n = 0;
    for (int y = (std::max)(0, py - 6); y <= (std::min)(g_h - 1, py + 6); ++y)
        for (int x = (std::max)(0, px - 6); x <= (std::min)(g_w - 1, px + 6); ++x) {
            const size_t j = static_cast<size_t>(y) * g_w + x;
            if (std::abs(static_cast<int>(g_original_heights[j]) - h) > 20 * 8) continue;
            sum += lum(j);
            ++n;
        }
    if (n < 8 || sum <= n * 4.0f) return 1.0f;
    return (std::max)(0.4f, (std::min)(1.8f, lum(i) / (sum / n)));
}

// Where the picture's height texture stands more than this many levels over (or under) the GRID's ground the pixel
// shows, the relief is the picture's own: painting keeps the picture's drawn light there (picture_shading), not the GRID's.
constexpr float PICTURE_RELIEF = 2;

// The ground point (its y on the map) the picture's pixel (px, py), i, shows: its row plus its height texel's level - but on
// the editor's own ground (ground_relief_border), where that texel stands more than PICTURE_RELIEF off the GRID and the
// GRID's own point for the pixel (the y where y = the row + the GRID's ground at y, which a few steps find unless the
// ground there is steeper than the screen's rows) lies in the rows between the GRID's last row and the first past it or
// further down, the GRID's (`band`): those rows have no relief of the picture's own, and such a texel is an older
// version's fault - the ridge along them up to 14 levels over its ground, smears under the last row. Until 2026-12-18 Paint
// took the texel's point there: past the 8 px the border rows' rule allows (below), so it lit the new texture with the old
// picture's light (picture_shading) - the seam of specks along a fresh stroke on the maintainer's ChokePoint, there since
// the map was loaded. A texel within the border rows' 8 px by its own point, or within PICTURE_RELIEF of the GRID, is as
// before; without `ground` every point is the texel's.
namespace {
float shown_y(int px, int py, size_t i, const Grid* ground, bool* band = nullptr) {
    const float pz = (g_heights[i] - 1026) / 8.0f;
    const float gy = py + g_top + pz;
    if (band) *band = false;
    if (!ground || !ground->z || !g_border_follows || ground->h <= past_rows::ROWS) return gy;
    const float gx = px + g_left + 0.5f, edge = (ground->h - past_rows::ROWS) * 8.0f;
    if (std::fabs(gy - edge) <= 8 || std::fabs(pz - ground->at(gx, gy)) <= PICTURE_RELIEF) return gy;
    float y = gy;
    for (int k = 0; k < 8; ++k) {
        const float n = py + g_top + ground->at(gx, y);
        if (std::fabs(n - y) < 0.05f) {
            // a liquid's own pixel - a lake's bed or its shore drawn by the Water tool at the map's bottom edge - stays as
            // before: the pixels REPAIR MAP leaves (LiquidOwner over the stroke's tiles; none known, every one)
            if (n < edge - 8 || band_liquid(floor_int(px + g_left), floor_int(py + g_top + 0.5f))) return gy;
            if (band) *band = true;
            return n;
        }
        y = n;
    }
    return gy;
}
}  // namespace

// A shore, not the picture's own relief: the pixel (or one Grid::light reads beside it, off_nearby) off the GRID's
// ground by more than PICTURE_RELIEF, but at the level
// of one of the four cells around it (within PICTURE_RELIEF) and not on a wall (the depth two rows above or below it
// within a level of its own). By a liquid the cells under it are down at its floor and the ground beside it is not: the
// GRID between the cells' middles falls from the land to the floor, the land's pixels and the floor's stay at their
// cell's level. Such a pixel is flat land (or floor) by a step of the GRID, and until 2026-12-11 Paint took it for relief
// drawn into the picture and lit the texture with the old picture's brightness pattern (picture_shading): a band of the
// old ground's pattern a few pixels wide along every shore, on flat ground too (the maintainer's "rozmazane" by the
// water, 2026-12-10 and 11). l13's spikes and walls are off every cell's level or climb a level a row: still relief.
bool shore_pixel(int px, int py, size_t i, float pz, const short* grid, int gw, int gh, float gx, float gy) {
    const float fx = gx / 8 - 0.5f, fy = gy / 8 - 0.5f;
    const int x0 = floor_int(fx), y0 = floor_int(fy);
    bool level = false;
    for (int k = 0; k < 4 && !level; ++k) {
        const int cx = (std::max)(0, (std::min)(gw - 1, x0 + (k & 1))), cy = (std::max)(0, (std::min)(gh - 1, y0 + (k >> 1)));
        level = std::fabs(pz - grid[cy * gw + cx]) <= PICTURE_RELIEF;
    }
    if (!level) return false;
    const int h = g_heights[i];
    const int up = std::abs(g_heights[static_cast<size_t>((std::max)(0, py - 2)) * g_w + px] - h);
    const int down = std::abs(g_heights[static_cast<size_t>((std::min)(g_h - 1, py + 2)) * g_w + px] - h);
    return (std::min)(up, down) <= 8;
}

// One of the pixels 4 px across or down from (px, py) - the points Grid::light reads its slope at - off the GRID's ground
// it shows by more than PICTURE_RELIEF: the GRID's light there is the slope of a step the picture does not have (the
// land's pixels next to a liquid's bed lit as the bank's slope, a bright line along the shore).
// A neighbour off only as the border rows' fault (shown_y's `band`: the ridge an older version left along the GRID's last
// row) makes no shore: the pixels beside that ridge were lit by its slope, a dotted line along a fresh stroke (2026-12-18).
bool off_nearby(int px, int py, const Grid& ground) {
    const int at[4][2] = {{px - 4, py}, {px + 4, py}, {px, py - 4}, {px, py + 4}};
    for (const auto& p : at) {
        if (p[0] < 0 || p[1] < 0 || p[0] >= g_w || p[1] >= g_h) continue;
        const size_t j = static_cast<size_t>(p[1]) * g_w + p[0];
        const float z = (g_heights[j] - 1026) / 8.0f;
        if (std::fabs(z - ground.at(p[0] + g_left + 0.5f, p[1] + g_top + z)) <= PICTURE_RELIEF) continue;
        bool band = false;
        shown_y(p[0], p[1], j, &ground, &band);
        if (!band) return true;
    }
    return false;
}

// The light of the surface pixel (px, py) shows, from the picture's height texture: its slope across (4 px each side)
// and down the ground (the rows 4 px above and below it, each at the ground point it shows), the gentler side of each,
// a neighbour more than 3 levels off on another surface (the liquid's bed beside the land) left out. For a shore
// pixel (shore_pixel): flat land lit as flat ground (1), a slope as the GRID would light it away from the shore.
float surface_light(int px, int py, size_t i) {
    const int h = g_heights[i];
    const float gy = py + (h - 1026) / 8.0f;
    // the slope toward one neighbour (dx across, or down the ground at the point it shows), none off another surface
    auto slope = [&](int x, int y, bool across, float& out) {
        if (x < 0 || y < 0 || x >= g_w || y >= g_h) return false;
        const int v = g_heights[static_cast<size_t>(y) * g_w + x];
        if (std::abs(v - h) > 24) return false;
        const float run = across ? static_cast<float>(x - px) : y + (v - 1026) / 8.0f - gy;
        if (std::fabs(run) < 0.5f) return false;
        out = (v - h) / 8.0f / run;
        return true;
    };
    // of the two sides, the gentler: by a shore the land's side is flat and the other one already the bank going down
    auto gentler = [&](bool ok1, float s1, bool ok2, float s2) {
        if (ok1 && ok2) return std::fabs(s1) <= std::fabs(s2) ? s1 : s2;
        return ok1 ? s1 : ok2 ? s2 : 0.0f;
    };
    float l = 0, r = 0, a = 0, b = 0;
    const bool ol = slope(px - 4, py, true, l), orr = slope(px + 4, py, true, r);
    const bool oa = slope(px, py - 4, false, a), ob = slope(px, py + 4, false, b);
    return Grid::light_of(gentler(ol, l, orr, r), gentler(oa, a, ob, b));
}

// The right button's original at pixel i (px, py): the original picture's colour of the ground point the pixel shows now, and
// that colour as the land keeps it. Where a Ground height or Water tool stroke moved the ground since the map was read, the
// pixel shows another point than it did in the original picture - its original pixel is another ground's - and its height
// texel is the stroke's: the colour comes from the original picture's pixel of the point it shows (the land's row of it,
// land_index), relit for the slope the point has now against the one it had, as the relief relights the ground it moves. The
// height texel stays: the right button takes the paint away, not the ground's shape. Until 2026-12-10 it put the original's
// colour and height back pixel by pixel: on a hill raised since, the flat ground's height under the hill - the liquid next
// to it drawn over the ground, ground of a hollow over the liquid in it - and the colours of the ground the hill hid (the
// maintainer's paint on hills by a sheet of water, 2026-12-10).
void original_shown(int px, int py, size_t i, const Grid& ground, bool land, uint16_t& colour, uint16_t& land_colour) {
    colour = land_colour = g_original_pixels[i];
    if (!land || g_heights[i] == g_original_heights[i]) return;
    const float gx = px + g_left + 0.5f, gy = py + g_top + (g_heights[i] - 1026) / 8.0f;
    const long long j = land_index(px, gx, gy);
    if (j < 0) return;
    land_colour = g_original_pixels[static_cast<size_t>(j)];
    const float light = ground.z ? ground.light(gx, gy) / land_light().light(gx, gy) : 1.0f;
    colour = lit(land_colour, (std::max)(0.55f, (std::min)(1.4f, light)));
}

void ground_paint(float x, float y, float radius, int texture, bool restore, float strength, bool hard, const short* grid, int gw,
                  int gh) {
    read_textures();
    if (!g_ready || (!restore && (texture < 0 || texture >= static_cast<int>(g_textures.size()) || !g_textures[texture].sampled)))
        return;
    const Grid ground{grid, gw, gh};
    bool land = land_on(gw, gh);
    if (grid && !restore && g_border_follows && gh > past_rows::ROWS) band_liquids(ground, gh - past_rows::ROWS);
    // the colours pixel i (px, py) gets: an own PNG's alpha there, the picture's colour and the land's
    auto work_out = [&](int px, int py, size_t i, int& alpha, uint16_t& colour, uint16_t& land_colour) {
        // an own PNG's transparency: a transparent texel paints nothing (the ground stays as it was), a half
        // transparent one blends by its alpha on top of the brush's edge and strength; such a pixel is not
        // that texture's (the pipette may name nothing there)
        alpha = restore ? 255 : sample_alpha(g_textures[texture], px, py);
        uint16_t c = 0;
        land_colour = 0;
        if (alpha != 0) {
            uint16_t original_land = 0;
            if (restore) original_shown(px, py, i, ground, land, c, original_land);
            else c = sample(g_textures[texture], px, py);
            // the texture lit as the relief lights the ground there (the point the pixel shows: its
            // screen row plus its height texel's level): painted flat, a hill or a slope lost its shading;
            // the land gets it lit for the GRID the land is kept for
            // (issue #20 point 10): where the picture has relief of its own - drawn into it, the GRID flat there, as l13's
            // lava spikes - the texture takes the light the picture drew there (picture_shading), so a spike painted over
            // keeps its light and shade; it came out flat, as a cut-out (lit from the GRID read 140 px below it, flat
            // ground there or not). Elsewhere, as before
            const float pz = (g_heights[i] - 1026) / 8.0f;
            const float gx = px + g_left + 0.5f;
            // (the rows between the GRID's last row and the first past it on the editor's own ground - ground_relief_border -
            // have no relief of the picture's own: a depth off there is a fault, and Paint lights them by the GRID; until
            // 2026-12-17 a ridge there lent its light to the grass painted over it, the maintainer's map. A texel off there
            // by more than those rows' 8 px is taken at the GRID's own point, `band`: shown_y)
            bool band = false;
            const float gy = grid && !restore ? shown_y(px, py, i, &ground, &band) : py + g_top + pz;
            const bool border = band || (g_border_follows && gh > past_rows::ROWS && std::fabs(gy - (gh - past_rows::ROWS) * 8.0f) <= 8);
            const bool off = grid && !restore && !border && std::fabs(pz - ground.at(gx, gy)) > PICTURE_RELIEF;
            const bool shore = grid && !restore && !band && (off || off_nearby(px, py, ground)) &&
                               shore_pixel(px, py, i, pz, grid, gw, gh, gx, gy);
            const bool relief = off || shore;
            const float relief_light = shore ? surface_light(px, py, i) : off ? picture_shading(px, py) : 1.0f;
            if (land) land_colour = restore ? original_land : !grid ? c : lit(c, relief ? relief_light : land_light().light(gx, gy));
            if (!restore && grid) c = lit(c, relief ? relief_light : ground.light(gx, gy));
            c = shade_kept(i, c);
        }
        colour = c;
    };
    // the land's own colour of a further point a pixel shows (land_paint): its original, or the texture's texel at the land's
    // pixel j itself (a transparent one: the land as it is), lit for the land's GRID there
    const auto own_of = [&](int px) {
        return std::function<uint16_t(size_t, float)>([&, px](size_t j, float gy) -> uint16_t {
            if (restore) return g_original_pixels[j];
            const int row = static_cast<int>(j / static_cast<size_t>(g_w));
            if (sample_alpha(g_textures[texture], px, row) == 0) return g_land[j];
            const uint16_t t = sample(g_textures[texture], px, row);
            return !grid ? t : lit(t, land_light().light(px + g_left + 0.5f, gy));
        });
    };
    if (restore || !g_stroke) {   // the right button's original: its dabs change the heights the colours are read at
        each_pixel(x, y, radius, [&](int px, int py, size_t i, float w) {
            float a = w * strength;
            int alpha;
            uint16_t colour, land_colour;
            work_out(px, py, i, alpha, colour, land_colour);
            if (alpha == 0) return;
            if (alpha < 255) a *= alpha / 255.0f;
            if (land) land_paint(px, py, i, land_colour, a, own_of(px));
            g_pixels[i] = blend(g_pixels[i], colour, a);
            if (a >= 0.5f) g_textures_of[i] = restore || alpha < 255 ? NO_TEXTURE : static_cast<uint8_t>(texture);
        }, hard);
        return;
    }
    // A dab of a stroke: each_pixel's walk over the brush's square with the colours kept for the stroke (paint_square),
    // a square of them looked up once for each of its rows the brush crosses, and the land's point from there
    // (land_row_of; land_paint's own walk where a pixel shows several) - the same pixels, weights and colours, laid in
    // the same order as each_pixel and land_paint lay them.
    paint_colours_for(texture, ground, land);
    int cx, cy;
    to_picture(x, y, cx, cy);
    const int r = static_cast<int>(std::ceil(radius));
    const int x0 = (std::max)(0, cx - r), y0 = (std::max)(0, cy - r), x1 = (std::min)(g_w, cx + r + 1), y1 = (std::min)(g_h, cy + r + 1);
    if (x0 >= x1 || y0 >= y1) return;
    const double began = ground_clock();
    const BrushTable& b = brush_table(r, radius, hard);
    const int land_across = (g_w + LAND_TILE - 1) / LAND_TILE;
    // In two passes since 2026-12-09, the first on the pool's threads (thread_pool.h), a part a run of rows:
    // 1. each pixel's weight and colours - from its square, or worked out (work_out reads the textures, the GRID, the
    //    heights, the baked shadows and the land's light, none of which a Paint dab changes) and kept in the square -,
    //    the picture's pixel and its texture laid; a row writes only its own pixels and its own cells of the squares (the
    //    squares are made here first, row by row as the walk reaches them, so the same ones exist as before), and what the
    //    second pass needs goes to the dab's own table, a cell a pixel (g_dab);
    // 2. the land, here and in the walk's order: a pixel's land is another row's of the picture (the ground point it
    //    shows), and the squares of the land a stroke keeps for its undo are kept in the order they are first reached.
    // The picture and the land get the same values as in the one loop of before, which is what one thread runs.
    const int dab_w = x1 - x0, dab_h = y1 - y0, across = (x1 - 1) / PAINT_SQUARE - x0 / PAINT_SQUARE + 1;
    g_dab_squares.assign(static_cast<size_t>(dab_h) * across, nullptr);
    for (int py = y0; py < y1; ++py)
        for (int sx = 0; sx < across; ++sx)
            g_dab_squares[static_cast<size_t>(py - y0) * across + sx] = paint_square((std::max)(x0, (x0 / PAINT_SQUARE + sx) * PAINT_SQUARE), py);
    g_dab.resize(static_cast<size_t>(dab_w) * dab_h);
    long long worked[pool::MAX_PARTS] = {};
    auto rows = [&](int begin, int end, int part) {
        for (int py = y0 + begin; py < y0 + end; ++py) {
            const float* over = &b.over[static_cast<size_t>(std::abs(py - cy)) * (r + 1)];
            const int row_k = (py % PAINT_SQUARE) * PAINT_SQUARE;
            DabCell* cell = &g_dab[static_cast<size_t>(py - y0) * dab_w];
            for (int px = x0; px < x1;) {
                const int end_x = (std::min)(x1, (px / PAINT_SQUARE + 1) * PAINT_SQUARE);
                PaintSquare* square = g_dab_squares[static_cast<size_t>(py - y0) * across + (px / PAINT_SQUARE - x0 / PAINT_SQUARE)];
                for (; px < end_x; ++px, ++cell) {
                    cell->a = -1;   // nothing laid
                    const float w = weight_at(over[std::abs(px - cx)] + b.grain[hash(px, py) & 255], hard);
                    if (w <= 0) continue;
                    const size_t i = static_cast<size_t>(py) * g_w + px;
                    const int k = row_k + px % PAINT_SQUARE;
                    int alpha, land_row;
                    uint16_t colour, land_colour;
                    if (square && square->known[k]) {
                        alpha = square->alpha[k];
                        colour = square->pixel[k];
                        land_colour = square->land[k];
                        land_row = square->land_row[k];
                    } else {
                        work_out(px, py, i, alpha, colour, land_colour);
                        land_row = land && alpha != 0 ? land_row_of(px, py, i) : LAND_NONE;
                        ++worked[part];
                        if (square) {
                            square->alpha[k] = static_cast<uint8_t>(alpha);
                            square->pixel[k] = colour;
                            square->land[k] = land_colour;
                            square->land_row[k] = static_cast<int16_t>(land_row);
                            square->known[k] = 1;
                        }
                    }
                    if (alpha == 0) continue;
                    float a = w * strength;
                    if (alpha < 255) a *= alpha / 255.0f;
                    cell->a = a;
                    cell->land_colour = land_colour;
                    cell->land_row = static_cast<int16_t>(land_row);
                    g_pixels[i] = blend(g_pixels[i], colour, a);
                    if (a >= 0.5f) g_textures_of[i] = alpha < 255 ? NO_TEXTURE : static_cast<uint8_t>(texture);
                }
            }
        }
    };
    pool::for_each(dab_h, (std::max)(2, PAINT_ROWS_GRAIN / dab_w), rows);
    for (long long n : worked) g_times.worked += n;
    if (land) {
        const DabCell* cell = g_dab.data();
        for (int py = y0; py < y1 && land; ++py)
            for (int px = x0; px < x1 && land; ++px, ++cell) {
                if (cell->a < 0) continue;
                const float a = cell->a;
                const size_t i = static_cast<size_t>(py) * g_w + px;
                if (cell->land_row == LAND_SEVERAL) {
                    land_paint(px, py, i, cell->land_colour, a, own_of(px));
                    land = land_on();
                } else if (cell->land_row >= 0 && a > 0) {
                    const size_t j = static_cast<size_t>(cell->land_row) * g_w + px;
                    if (g_land_kept[px / LAND_TILE + cell->land_row / LAND_TILE * land_across] || land_keep_or_give_up(j))
                        g_land[j] = blend(g_land[j], cell->land_colour, a);
                    else
                        land = false;
                }
            }
    }
    g_times.paint += ground_clock() - began;
    ++g_times.paints;
    g_times.laid += static_cast<long long>(x1 - x0) * (y1 - y0);
    touch(x0, y0);
    touch(x1 - 1, y1 - 1);
    upload(x0, y0, x1, y1);
}
int ground_texture_at(float x, float y) {
    int px, py;
    if (!g_ready || !to_picture(x, y, px, py)) return -1;
    const uint8_t t = g_textures_of[static_cast<size_t>(py) * g_w + px];
    if (t != NO_TEXTURE) return t;
    // not painted in this session: the texture whose sample most of the pixels around are (within
    // a step of each channel)
    read_textures();
    int best = -1, best_count = 12;   // of 25
    for (size_t k = 0; k < g_textures.size(); ++k) {
        if (!g_textures[k].sampled) continue;
        const int ways = g_textures[k].info.meadow ? 1 : 8;   // the meadow is laid one way: drawn where it lies
        for (int way = 0; way < ways; ++way) {   // laid in any of the eight ways (ground_texture_lay): four turns, two layings
            TextureLay lay;
            lay.turn = way & 3;
            lay.mirrored = way < 4;
            int count = 0;
            for (int yy = (std::max)(0, py - 2); yy <= (std::min)(g_h - 1, py + 2); ++yy)
                for (int xx = (std::max)(0, px - 2); xx <= (std::min)(g_w - 1, px + 2); ++xx) {
                    if (sample_alpha(g_textures[k], xx, yy, lay) < 255) continue;   // a pixel such a texel painted is not the texture's
                    const uint16_t a = g_pixels[static_cast<size_t>(yy) * g_w + xx], b = sample(g_textures[k], xx, yy, lay);
                    if (std::abs((a >> 11) - (b >> 11)) <= 1 && std::abs(((a >> 5) & 63) - ((b >> 5) & 63)) <= 1 &&
                        std::abs((a & 31) - (b & 31)) <= 1)
                        ++count;
                }
            if (count > best_count) {
                best_count = count;
                best = static_cast<int>(k);
            }
        }
    }
    return best;
}

const BedKind* ground_bed_kinds() {
    read_beds();
    return g_bed_kinds;
}

int ground_bed_path(const BedRail& rail, float* x, float* y, int max) {
    const BedLine l = bed_line(rail, 0, 0);
    const int n = (std::min)(max, BED_SEGMENTS + 1);
    for (int i = 0; i < n; ++i) x[i] = l.x[i], y[i] = l.y[i];
    return n;
}

float ground_bed_distance(const BedRail& rail, float x, float y) {
    const BedLine l = bed_line(rail, 0, 0);
    float best = 1e9f;
    for (int i = 0; i < BED_SEGMENTS; ++i) {
        const float ux = l.x[i + 1] - l.x[i], uy = l.y[i + 1] - l.y[i], len2 = ux * ux + uy * uy;
        float t = len2 > 0 ? ((x - l.x[i]) * ux + (y - l.y[i]) * uy) / len2 : 0;
        t = (std::max)(0.0f, (std::min)(1.0f, t));
        best = (std::min)(best, std::hypot(x - l.x[i] - ux * t, y - l.y[i] - uy * t));
    }
    return best;
}

void ground_bed(const std::vector<BedRail>& rails, size_t paint, int kind, float width, float strength, bool hard,
                bool restore, const short* grid, int gw, int gh) {
    read_beds();
    const Grid ground{grid, gw, gh};
    const bool land = grid && land_on(gw, gh);
    if (!g_ready || kind < 0 || kind >= BED_KINDS || (!restore && !g_bed_kinds[kind].available) || width < 2) return;
    const double began = ground_clock();
    const float hw = width / 2;
    const int x0 = 0, y0 = 0, x1 = g_w, y1 = g_h;
    std::vector<BedLine> lines;
    std::vector<bool> painted;   // a line of the rails to paint, else one that only shares the pixels
    for (size_t n = 0; n < rails.size(); ++n) {
        const BedLine l = bed_line(rails[n], g_left, g_top);
        if (l.r + hw >= x0 && l.l - hw <= x1 && l.b + hw >= y0 && l.t - hw <= y1) {
            lines.push_back(l);
            painted.push_back(n < paint);
        }
    }
    if (lines.empty()) return;
    const std::vector<uint16_t>& patch = g_bed_patch[kind];
    int px0 = g_w, py0 = g_h, px1 = -1, py1 = -1;
    // a square of the picture at a time: the nearest line of each pixel, its distance and the place
    // along its rail (in the decal's columns)
    constexpr int SQUARE = 128;
    std::vector<float> nearest(SQUARE * SQUARE), along(SQUARE * SQUARE);
    std::vector<uint8_t> mine(SQUARE * SQUARE);
    for (int sy = y0; sy < y1; sy += SQUARE)
        for (int sx = x0; sx < x1; sx += SQUARE) {
            const int ex = (std::min)(x1, sx + SQUARE), ey = (std::min)(y1, sy + SQUARE);
            // a square no line's band reaches is left at once (until 2026-12-03 each dab cleared every square of the
            // picture first: 16 K distances a square, the whole picture's worth a dab)
            bool reached = false;
            for (const BedLine& l : lines)
                reached = reached || !(l.r + hw < sx || l.l - hw > ex || l.b + hw < sy || l.t - hw > ey);
            if (!reached) continue;
            std::fill(nearest.begin(), nearest.end(), hw);
            bool any = false;
            for (size_t n = 0; n < lines.size(); ++n) {
                const BedLine& l = lines[n];
                if (l.r + hw < sx || l.l - hw > ex || l.b + hw < sy || l.t - hw > ey) continue;
                const float length = l.s[BED_SEGMENTS];
                const float scale = length > 0 ? (std::max)(1.0f, std::round(length / BED_U)) * BED_U / length : 0;
                for (int i = 0; i < BED_SEGMENTS; ++i) {
                    const float ax = l.x[i], ay = l.y[i], ux = l.x[i + 1] - ax, uy = l.y[i + 1] - ay;
                    const float len2 = ux * ux + uy * uy;
                    const int lx = (std::max)(sx, static_cast<int>(std::floor((std::min)(ax, ax + ux) - hw)));
                    const int rx = (std::min)(ex, static_cast<int>(std::ceil((std::max)(ax, ax + ux) + hw)) + 1);
                    const int ty = (std::max)(sy, static_cast<int>(std::floor((std::min)(ay, ay + uy) - hw)));
                    const int by = (std::min)(ey, static_cast<int>(std::ceil((std::max)(ay, ay + uy) + hw)) + 1);
                    for (int py = ty; py < by; ++py)
                        for (int px = lx; px < rx; ++px) {
                            const float qx = px + 0.5f - ax, qy = py + 0.5f - ay;
                            float t = len2 > 0 ? (qx * ux + qy * uy) / len2 : 0;
                            t = (std::max)(0.0f, (std::min)(1.0f, t));
                            const float d = std::hypot(qx - ux * t, qy - uy * t);
                            const size_t k = static_cast<size_t>(py - sy) * SQUARE + (px - sx);
                            if (d >= nearest[k]) continue;
                            nearest[k] = d;
                            along[k] = (l.s[i] + t * (l.s[i + 1] - l.s[i])) * scale;
                            mine[k] = painted[n];
                            any = any || painted[n];
                        }
                }
            }
            if (!any) continue;
            for (int py = sy; py < ey; ++py)
                for (int px = sx; px < ex; ++px) {
                    const size_t k = static_cast<size_t>(py - sy) * SQUARE + (px - sx);
                    const float d = nearest[k];
                    if (d >= hw || !mine[k]) continue;
                    const float a = weight(d, hw, px, py, hard) * strength;
                    if (a <= 0) continue;
                    const size_t i = static_cast<size_t>(py) * g_w + px;
                    if (restore) {
                        // the original of the ground point the pixel shows now (original_shown, as Paint's right button
                        // since 2026-12-10): until 2026-12-17 the picture's pixel as read, so on ground a stroke had moved
                        // since the load - a ramp's embankment, a hill raised by the track - the bed taken away showed
                        // another point's colour, smeared down the slope
                        uint16_t colour, land_colour;
                        original_shown(px, py, i, ground, land, colour, land_colour);
                        land_paint(px, py, i, land_colour, a, [](size_t j, float) { return g_original_pixels[j]; });
                        g_pixels[i] = blend(g_pixels[i], shade_kept(i, colour), a);
                        if (a >= 0.5f) g_textures_of[i] = NO_TEXTURE;
                    } else {
                        const int v = (std::min)(BED_V - 1, static_cast<int>(d / hw * BED_V));
                        int u = static_cast<int>(std::floor(along[k])) % (2 * BED_U);
                        if (u < 0) u += 2 * BED_U;
                        if (u >= BED_U) u = 2 * BED_U - 1 - u;
                        land_paint(px, py, i, patch[static_cast<size_t>(v) * BED_U + u], a);
                        g_pixels[i] = blend(g_pixels[i], shade_kept(i, patch[static_cast<size_t>(v) * BED_U + u]), a);
                        if (a >= 0.5f) g_textures_of[i] = static_cast<uint8_t>(BED_TEXTURE + kind);
                    }
                    px0 = (std::min)(px0, px);
                    py0 = (std::min)(py0, py);
                    px1 = (std::max)(px1, px);
                    py1 = (std::max)(py1, py);
                }
        }
    g_times.paint += ground_clock() - began;
    ++g_times.paints;
    if (px1 < px0) return;
    touch(px0, py0);
    touch(px1, py1);
    upload(px0, py0, px1 + 1, py1 + 1);
}

int ground_bed_at(float x, float y) {
    read_beds();
    int px, py;
    if (!g_ready || !to_picture(x, y, px, py)) return -1;
    int r = 0, g = 0, b = 0, n = 0;
    for (int yy = (std::max)(0, py - 3); yy <= (std::min)(g_h - 1, py + 3); ++yy)
        for (int xx = (std::max)(0, px - 3); xx <= (std::min)(g_w - 1, px + 3); ++xx) {
            const uint16_t c = g_pixels[static_cast<size_t>(yy) * g_w + xx];
            r += c >> 11;
            g += (c >> 5) & 63;
            b += c & 31;
            ++n;
        }
    int best = -1, best_d = 12;   // 565 steps, green counted in halves
    for (int k = 0; k < BED_KINDS; ++k) {
        if (!g_bed_kinds[k].available) continue;
        const uint16_t m = g_bed_kinds[k].mean;
        const int d = std::abs(r / n - (m >> 11)) + std::abs(g / n - ((m >> 5) & 63)) / 2 + std::abs(b / n - (m & 31));
        if (d < best_d) {
            best_d = d;
            best = k;
        }
    }
    return best;
}

namespace {
// LandBack's colour at a pixel: its window of the stroke's start picture, laid mirrored from the window's
// corner as a texture's sample is (no seam where the copies meet).
uint16_t land_texel(const LandBack& land, int px, int py) {
    int u = ((px - land.wx) % (2 * PATCH) + 2 * PATCH) % (2 * PATCH), v = ((py - land.wy) % (2 * PATCH) + 2 * PATCH) % (2 * PATCH);
    if (u >= PATCH) u = 2 * PATCH - 1 - u;
    if (v >= PATCH) v = 2 * PATCH - 1 - v;
    const std::vector<uint16_t>& from = g_stroke_pixels.size() == g_pixels.size() ? g_stroke_pixels : g_pixels;
    return from[static_cast<size_t>(land.wy + v) * g_w + land.wx + u];
}
}  // namespace

bool ground_land_window(float x, float y, float reach, int level, int tolerance, const std::function<int(float, float)>& water,
                        int& wx, int& wy) {
    if (!g_ready || g_w < PATCH || g_h < PATCH) return false;
    int cx, cy;
    to_picture(x, y, cx, cy);
    const int r = static_cast<int>(reach), step = 16;
    std::vector<std::pair<float, std::pair<int, int>>> places;   // the windows' corners by their middles' distance
    for (int ty = (std::max)(0, cy - r - PATCH / 2) / step * step; ty <= (std::min)(g_h - PATCH, cy + r); ty += step)
        for (int tx = (std::max)(0, cx - r - PATCH / 2) / step * step; tx <= (std::min)(g_w - PATCH, cx + r); tx += step) {
            const float d = std::hypot(static_cast<float>(tx + PATCH / 2 - cx), static_cast<float>(ty + PATCH / 2 - cy));
            if (d <= reach) places.push_back({d, {tx, ty}});
        }
    std::sort(places.begin(), places.end());
    const int want = picture_height(level), slack = tolerance * 8;
    // of the good windows up to 192 px farther than the nearest, the most even one (its brightness at
    // the same points varies least: plain ground rather than a bush, a road or a shadow repeated) whose
    // colour is near the nearest one's (the ground's colour there, not a lighter patch farther away)
    float nearest = -1, best = 0;
    double ref[3] = {0, 0, 0};
    for (const auto& p : places) {
        if (nearest >= 0 && p.first > nearest + 192) break;
        const int tx = p.second.first, ty = p.second.second;
        bool good = true;
        double sum[3] = {0, 0, 0}, sum2 = 0;
        for (int v = 0; good && v < PATCH; v += 8)
            for (int u = 0; good && u < PATCH; u += 8) {
                const size_t i = static_cast<size_t>(ty + v) * g_w + tx + u;
                const int h = g_heights[i];
                const int l = water(tx + u + g_left + 0.5f, ty + v + g_top + 0.5f);
                if ((l >= 0 && h < picture_height(l)) || (tolerance >= 0 && std::abs(h - want) > slack)) good = false;
                const uint16_t c = g_pixels[i];
                const double red = 2 * (c >> 11), green = (c >> 5) & 63, blue = 2 * (c & 31);
                sum[0] += red;
                sum[1] += green;
                sum[2] += blue;
                sum2 += (red + green + blue) * (red + green + blue);
            }
        if (!good) continue;
        const double n = (PATCH / 8) * (PATCH / 8), mean = (sum[0] + sum[1] + sum[2]) / n;
        if (nearest < 0)
            for (int k = 0; k < 3; ++k) ref[k] = sum[k] / n;
        double off = 0;
        for (int k = 0; k < 3; ++k) off += (sum[k] / n - ref[k]) * (sum[k] / n - ref[k]);
        const float score = static_cast<float>(sum2 / n - mean * mean + 3 * off);
        if (nearest < 0 || score < best) {
            if (nearest < 0) nearest = p.first;
            best = score;
            wx = tx;
            wy = ty;
        }
    }
    return nearest >= 0;
}

namespace {
float g_bed_bottom = 0;
}
void ground_bed_bottom(float bottom) { g_bed_bottom = bottom; }

void ground_lower(float x, float y, float radius, int bed, int texture, bool restore, const LandBack* land,
                  const std::function<bool(float, float)>& skip) {
    read_textures();
    if (!g_ready) return;
    const bool any_tex = texture >= 0 && texture < static_cast<int>(g_textures.size()) && g_textures[texture].sampled;
    const float bed_height = picture_height(bed);
    each_pixel(x, y, radius, [&](int px, int py, size_t i, float w) {
        if (skip && skip(px + g_left + 0.5f, py + g_top + 0.5f)) return;   // a square held for another water: not dug
        const bool tex = any_tex && !(g_bed_bottom > 0 && py + g_top + 0.5f >= g_bed_bottom);   // no bed past the frame
        // the original under a liquid (the bed of a map loaded again, a mission's lake): the land is the
        // original from now on - before 2026-11-29 the original was given back here too, so the bed stayed
        // below the liquid and its tiles with it (issue #20, 14); so is it for a pixel this session had not
        // changed when the stroke began that lies lower than the land in a liquid's square - the shore of a
        // lake saved before, its bed's colour on dry ground, left as a dark rim otherwise. Made the original
        // (as the GRID's cells are), the land stays what a later dab or stroke, Paint's Shift and Run the
        // level give back, and a pixel the session painted keeps its own original
        const bool flags = g_water_lowered.size() == g_heights.size();
        if (restore && flags && (g_water_lowered[i] & WATER_KEPT)) {   // as it was before the water, exactly
            const auto d = g_dry.find(static_cast<uint32_t>(i));
            if (d != g_dry.end()) {
                g_heights[i] = d->second.height;
                g_pixels[i] = d->second.colour;
                g_textures_of[i] = d->second.texture;
                if (g_shaded.size() > i) g_shaded[i] = d->second.shaded;
                g_water_lowered[i] = static_cast<uint8_t>(g_water_lowered[i] & ~WATER_WET);
                return;
            }
        }
        if (restore && flags) g_water_lowered[i] = static_cast<uint8_t>(g_water_lowered[i] & ~WATER_WET);
        const uint16_t original = g_original_heights[i];
        bool made = false;   // the original made anew here
        bool over_known = false;
        if (restore && land && land->top >= 0 && original < picture_height(land->level)) {
            const int over = land->water(px + g_left + 0.5f, py + g_top + 0.5f);
            // the ground as read in a liquid's square that the Water tool laid in this session or that the map's file next to
            // it (<map>.lakes) told about (`known`): the original there is dry ground, however low - on a campaign terrain's
            // relief a sand valley under a new lake's level was raised to the land around and given its window's colours
            // (l05, 2026-12-11)
            if (over >= 0 && land->known && land->known(px + g_left + 0.5f, py + g_top + 0.5f, over)) over_known = true;
            const bool started = g_stroke_heights.size() == g_heights.size();   // as the stroke found it
            const bool unchanged = (started ? g_stroke_heights[i] : g_heights[i]) == original &&
                                   (started ? g_stroke_pixels[i] : g_pixels[i]) == g_original_pixels[i];
            if (over >= 0 && !over_known && (original < picture_height(over) || unchanged)) {
                if (g_original_made.size() == g_pixels.size()) g_original_made[i] = 1;
                g_original_heights[i] = (std::max)(picture_height(land->level), g_heights[i]);
                if (land->wx >= 0) g_original_pixels[i] = land_texel(*land, px, py);
                else g_original_pixels[i] = started ? g_stroke_pixels[i] : g_pixels[i];   // no dry window: the colours stay
                land_take_original(px, py, i);   // and the ground's own colour there (the relief draws from it)
                made = true;
            }
        }
        if (restore) {
            // the bed is the water's look: the ground's own colour comes back whole wherever the brush
            // reaches (blended by its edge, the bed painted along the edge of a drag stayed as an orange
            // ring once lava was taken away - issue #20, 12), its height by the brush's edge as before
            // its height: whole, where its ground is back (ground_depth_follow_cells, after the dab's cells) - blended by
            // the brush's edge it stood under the ground in a ring, and over ground the Ground height tool had moved since
            // the level was read it went back toward the picture as read, apart from the GRID
            if (made) g_heights[i] = g_original_heights[i];
            g_pixels[i] = made ? g_original_pixels[i] : land_at_original(px, py, i);
            g_shaded[i] = 0;   // the ground's own colour: the stroke's end shades it again where a shadow falls
            if (w >= 0.5f) g_textures_of[i] = NO_TEXTURE;
            return;
        }
        if (g_water_lowered.size() == g_heights.size() && !(g_water_lowered[i] & WATER_WET)) {
            // the first water over it since it was dry: kept as it is when the session changed it (the eraser gives it back)
            const bool as_read = g_heights[i] == g_original_heights[i] && g_pixels[i] == g_original_pixels[i] && g_textures_of[i] == NO_TEXTURE;
            if (as_read) {
                g_water_lowered[i] = static_cast<uint8_t>(g_water_lowered[i] & ~WATER_KEPT);
            } else {
                g_dry[static_cast<uint32_t>(i)] = {g_heights[i], g_pixels[i], g_textures_of[i], g_shaded.size() > i ? g_shaded[i] : uint8_t(0)};
                g_water_lowered[i] |= WATER_KEPT;
            }
            g_water_lowered[i] |= WATER_WET;
        }
        const float lowered = g_heights[i] + (bed_height - g_heights[i]) * w;
        if (lowered < g_heights[i]) {
            g_heights[i] = static_cast<uint16_t>(lowered);
            if (g_water_lowered.size() == g_heights.size()) g_water_lowered[i] |= WATER_LOWERED;
        }
        if (tex) g_pixels[i] = blend(g_pixels[i], shade_kept(i, sample(g_textures[texture], px, py, first_lay(g_textures[texture]))), w * 0.85f);
        if (tex && w * 0.85f >= 0.5f) g_textures_of[i] = static_cast<uint8_t>(texture);
    });
}

// The Water tool lowers the picture a pixel at a time, by the brush's soft edge, and the GRID a cell at a time; its right
// button gave the GRID's cells back whole but the picture's depth again by the edge's weight only - several dabs along a
// drag left a ring round the brush's way whose depth stood up to 16 levels under the ground it shows (2026-12-10, a lake
// drawn and taken away along the same line: the colours and the GRID exactly as before, 16,066 px of the depth not; a
// Discord report, "the terrain editor can leave incorrect pixels"). A pixel's ground is the cell its original picture
// shows (the point x, y + its original level); when that cell is back at its original level, so is the pixel's depth.
// The eraser's weights of the stroke under way, a pixel's highest (0-255; ground_depth_follow_cells's EraseSoft).
std::vector<uint8_t> g_erase_weight;

void ground_erase_weights_reset() { g_erase_weight.assign(g_ready ? g_heights.size() : 0, 0); }

float ground_erase_weight_at(float x, float y) {
    int px, py;
    if (!g_ready || g_erase_weight.size() != g_heights.size() || !to_picture(x, y, px, py)) return 0;
    return g_erase_weight[static_cast<size_t>(py) * g_w + px] / 255.0f;
}

int ground_original_height_at(float x, float y) {
    int px, py;
    if (!g_ready || g_original_heights.size() != g_heights.size() || !to_picture(x, y, px, py)) return -1;
    return g_original_heights[static_cast<size_t>(py) * g_w + px];
}

int ground_depth_follow_cells(float x, float y, float radius, const std::function<int(int, int)>& level,
                              const std::function<bool(int, int)>& given, bool water_only, EraseSoft soft) {
    if (!g_ready || g_original_heights.size() != g_heights.size()) return 0;
    if (soft != EraseSoft::Off && g_erase_weight.size() != g_heights.size()) g_erase_weight.assign(g_heights.size(), 0);
    const bool started = g_stroke_heights.size() == g_heights.size();
    int cx, cy;
    to_picture(x, y, cx, cy);
    const int r = static_cast<int>(std::ceil(radius)) + 12;   // a cell's pixels reach 8 px past its middle, and its slope's
    const int x0 = (std::max)(0, cx - r), y0 = (std::max)(0, cy - r), x1 = (std::min)(g_w, cx + r + 1), y1 = (std::min)(g_h, cy + r + 1);
    if (x0 >= x1 || y0 >= y1) return 0;
    const bool land = land_on();
    int n = 0, px0 = g_w, py0 = g_h, px1 = -1, py1 = -1;
    for (int py = y0; py < y1; ++py)
        for (int px = x0; px < x1; ++px) {
            const size_t i = static_cast<size_t>(py) * g_w + px;
            const uint16_t o = g_original_heights[i];
            // the Water tool only lowers: a pixel standing over its original was raised by Ground height since the level was
            // read - a hill's point, which the original's cell (flat ground below the hill, back at its level) does not
            // tell about; put down to it, the hill's picture stood up to 15 levels under its GRID (the test rig's random
            // series, seed 1: a hill, then the Water tool's eraser over it, 2026-12-10)
            const bool in_circle = (px - cx) * (px - cx) + (py - cy) * (py - cy) <= radius * radius;
            if (soft == EraseSoft::Dab && in_circle) {   // the brush's weight here, kept for the stroke's end
                const float w = weight(std::hypot(static_cast<float>(px - cx), static_cast<float>(py - cy)), radius, px, py);
                g_erase_weight[i] = (std::max)(g_erase_weight[i], static_cast<uint8_t>(std::lround(w * 255)));
            }
            if (g_heights[i] >= o) continue;
            const bool flags = g_water_lowered.size() == g_heights.size();
            if (flags && (g_water_lowered[i] & WATER_KEPT)) continue;   // given back as it was before the water (ground_lower)
            // only what the Water tool lowered: a pixel Ground height had lowered by 2 levels or less beside the lake went
            // up to the picture as read with its cell given back (in a model of the eraser 5 px of 3 strokes, 69 px of colour)
            (void)water_only;
            if (flags && !(g_water_lowered[i] & WATER_LOWERED)) continue;
            const float shown = (o - 1026) / 8.0f;   // the level the original shows here, and its cell
            const float sx = px + g_left + 0.5f, sy = py + g_top + 0.5f + shown;
            const int gx = floor_int(sx / 8), gy = floor_int(sy / 8);
            const int now = level(gx, gy);
            // the ground at the point the original shows, between the cells' middles as the relief draws it (a cell past
            // the GRID's rows is the nearest one's): until 2026-12-16 the nearest cell's level, which on a slope stands
            // more than 2 levels off the point between - after a load the lake's bed stayed there under ground given back
            // (in a model of the eraser on shaped ground: 5,330 px up to 77 levels under it, three lakes)
            float ground = -1;
            {
                const float fx = sx / 8 - 0.5f, fy = sy / 8 - 0.5f;
                const int ax = floor_int(fx), ay = floor_int(fy);
                const float tx = fx - ax, ty = fy - ay;
                int a = level(ax, ay), b = level(ax + 1, ay), c = level(ax, ay + 1), e = level(ax + 1, ay + 1);
                if (a < 0) a = b;
                if (b < 0) b = a;
                if (c < 0) c = e;
                if (e < 0) e = c;
                if (a < 0) a = c, b = e;
                if (c < 0) c = a, e = b;
                if (a >= 0 && c >= 0) {
                    const float top = a + (b - a) * tx, bottom = c + (e - c) * tx;
                    ground = top + (bottom - top) * ty;
                }
            }
            // the ground there is the original's: the level the original shows, or - on a picture with a relief of its own,
            // a campaign map's terrain, whose depth does not follow the GRID - the cell back at its level as the map was read
            // (the land's GRID). Without the second, the eraser left a lake's bed in the picture of a mission's terrain:
            // 23,882 px of a lava lake on l05's terrain, its squares wet and 4 of its 8 tiles kept (2026-12-11; the eraser of
            // before 2026-12-10 put the original back there)
            const bool as_read = land && gx >= 0 && gy >= 0 && gx < g_land_gw && gy < g_land_gh &&
                                 now == g_land_grid[static_cast<size_t>(gy) * g_land_gw + gx];
            if (now < 0 || ground < 0 || (std::fabs(ground - shown) > DEPTH_AGREE && !as_read)) continue;
            const bool inside = in_circle;
            if (soft != EraseSoft::Off) {
                // the eraser's soft edge: the depth goes back by the brush's weight, from where the stroke found it, as the
                // brush lowered it - a whole cell given back past the circle, or a pixel put back whole inside it, drew the
                // shore after the eraser in 8 px steps (the test rig, round d9, brush_37)
                const float w = g_erase_weight[i] / 255.0f;
                if (w <= 0) continue;
                const float from = started ? g_stroke_heights[i] : g_heights[i];
                const uint16_t to = static_cast<uint16_t>((std::min)(static_cast<float>(o), std::ceil(from + (o - from) * w)));
                if (to <= g_heights[i]) continue;
                g_heights[i] = to;
                ++n;
                px0 = (std::min)(px0, px);
                py0 = (std::min)(py0, py);
                px1 = (std::max)(px1, px);
                py1 = (std::max)(py1, py);
                continue;
            }
            if (!inside && !given(gx, gy)) continue;   // not this dab's: the water beside the brush stays as it is
            g_heights[i] = o;
            if (!inside) {   // the brush gave its colour back where it reached; past it, the cell's own
                g_pixels[i] = land_at_original(px, py, i);
                if (g_shaded.size() == g_pixels.size()) g_shaded[i] = 0;
                if (g_textures_of.size() == g_pixels.size()) g_textures_of[i] = NO_TEXTURE;
            }
            ++n;
            px0 = (std::min)(px0, px);
            py0 = (std::min)(py0, py);
            px1 = (std::max)(px1, px);
            py1 = (std::max)(py1, py);
        }
    if (n) {
        touch(px0, py0);
        touch(px1, py1);
        upload(px0, py0, px1 + 1, py1 + 1);
    }
    return n;
}

// The rows between the GRID's last row and the first row past it (map y within 4 px of the GRID's edge, from the last
// row's middle to the first band row's): there a picture's offset from its ground is carried as its own relief only when
// the picture is a mission's (ground_relief_border, asked by the editor where a change reaches the GRID's last rows); on
// the editor's own ground those rows follow the cells. Until 2026-12-17 an offset there was carried by every stroke, so a
// ridge along the border - 4-8 levels on the maintainer's map, its origin not found - moved with each RAISE,
// FLATTEN and SMOOTH and was never taken away.
void ground_relief_border(bool follows) { g_border_follows = follows; }
namespace {
int border_colours(const Grid& t, const Grid& before, float edge, int cx0, int cx1);   // below
}

void ground_relief(const short* from, const short* to, int gw, int gh, int cx0, int cy0, int cx1, int cy1, int z_lo,
                   int z_hi, const int* rows_lo, const int* rows_hi) {
    const float border_y = (gh - past_rows::ROWS) * 8.0f;   // the GRID's edge on the map (gh: the GRID's rows and the band's)
    if (!g_ready || !g_stroke || g_stroke_pixels.size() != g_pixels.size() || !from || !to) return;
    const double began = ground_clock();
    const Grid f{from, gw, gh}, t{to, gw, gh};
    const bool land = land_on(gw, gh) && g_shade_start.size() == g_shade.size();
    const Grid b = land ? land_light() : f;   // the GRID whose light the land carries
    // the GRID the picture shows lit after this stroke (g_shade): a cell the stroke moved by d keeps
    // the part of the difference the picture was not lit for (o, the lake's lowering under ground
    // raised in it) that the move does not take up - brought back over all of it, the cell is lit as
    // its GRID; a cell the stroke left as it was keeps what it had
    // - worked out for the cells this call is for (cx0..cx1, cy0..cy1: those changed since the last call); every other
    // cell's has not changed since it was last worked out (or since the stroke began: g_shade_start), so it is as it was.
    // The whole GRID went round every frame of a stroke until 2026-12-03
    if (land)
        for (int cy = (std::max)(0, cy0); cy <= (std::min)(gh - 1, cy1); ++cy)
            for (int cx = (std::max)(0, cx0); cx <= (std::min)(gw - 1, cx1); ++cx) {
                const size_t c = static_cast<size_t>(cy) * gw + cx;
                const int d = to[c] - from[c], o = g_shade_start[c] - from[c];
                int left = 0;
                if (o > 0) left = (std::max)(0, (std::min)(o, o - d));
                else if (o < 0) left = (std::min)(0, (std::max)(o, o - d));
                g_shade[c] = static_cast<short>(d ? to[c] + left : g_shade_start[c]);
            }
    const Grid lit_for{land ? g_shade.data() : to, gw, gh};
    const int changed_x0 = cx0, changed_x1 = cx1;   // (rows_lo / rows_hi: of these columns)
    // The GRID's rows past the map's last (the ground the picture shows between the last row and the frame) are rows of
    // `from` and `to` as any other (editor_edit.cpp "the rows past the GRID's last"): a stroke there changes their cells
    // and the picture is drawn where those show, as anywhere.
    // the cells around the changed ones too: the heights between the middles and the light use them
    cx0 = (std::max)(0, cx0 - 2);
    cy0 = (std::max)(0, cy0 - 2);
    cx1 = (std::min)(gw - 1, cx1 + 2);
    cy1 = (std::min)(gh - 1, cy1 + 2);
    int z_min = z_lo, z_max = z_hi, column_min = 1 << 20, column_max = -(1 << 20);
    for (int cy = 0; cy < gh; ++cy)
        for (int cx = cx0; cx <= cx1; ++cx) {
            const int a = from[cy * gw + cx], b = to[cy * gw + cx];
            column_min = (std::min)({column_min, a, b});
            column_max = (std::max)({column_max, a, b});
            if (cy >= cy0 && cy <= cy1) {
                z_min = (std::min)({z_min, a, b});
                z_max = (std::max)({z_max, a, b});
            }
        }
    // the screen rows where the changed ground showed or shows now
    const int s_lo = cy0 * 8 - z_max - 1, s_hi = (cy1 + 1) * 8 - z_min + 1;
    const int y_start = s_hi + column_max + 1, y_end = s_lo + column_min - 1;
    // the first cell middle (8k + 4) above y_start: the walk steps from middle to middle by an integer
    // (in single precision, 8 * floor((ya - 4.0001f) / 8) + 4 gave ya itself from 2060 down the map -
    // ya - 4.0001f rounds to 8k there - and the walk stood still: the editor hung on a tall map, issue #12)
    const int m_start = static_cast<int>(std::floor((y_start - 5) / 8.0));
    // the old ground's own walk of a column: the ground point each screen row showed (its y) - every row a point the walk
    // draws can have shown in the stroke's start picture (a point y_end .. y_start, its old level column_min ..
    // column_max), from every old ground that can show in them (from y_old: ground further on shows under y_start -
    // column_min). The frames of a drag draw what changed since the frame before against the stroke's start: ground
    // an earlier frame moved has its old row outside this frame's rows, where the walk from y_start down to s_lo did
    // not go - the row had no ground point (or the crest in front of y_start that hid it was never walked), the point
    // was taken for one its old row did not show, and its depth was carried on from that one's, a whole wall's height
    // that every later stroke kept (a pit dug by clicks and filled by a drag: in the test rig 428 px up to 68 levels
    // over level ground before, 0 after; 2026-12-16)
    const int y_old = y_start + (column_max - column_min);
    const int m_old = static_cast<int>(std::floor((y_old - 5) / 8.0));
    const int o_lo = y_end - column_max - 1, o_hi = y_old - column_min + 1;
    const size_t shown_size = static_cast<size_t>((std::max)(1, o_hi - o_lo + 1));
    // the GRIDs down each column (GridColumn): the old and the new ground, the light the picture shows and the land's,
    // the land's GRID - for the cell rows the walk reaches (y_end to y_start, and 4 px more for the light; the old ground
    // to y_old)
    const Grid lg = land ? land_grid() : f;
    const int row_lo = floor_int((y_end - 8) / 8.0f - 0.5f) - 1, row_hi = floor_int((y_start + 8) / 8.0f - 0.5f) + 2;
    const int row_old = floor_int((y_old + 8) / 8.0f - 0.5f) + 2;
    // With the rows changed in each column (rows_lo / rows_hi, a Ground height stroke's since the last frame) a column
    // of the picture is drawn only in the screen rows where the changed ground of its own columns and the two on either
    // side showed or shows now - worked out as s_lo .. s_hi above, for those cells alone -, not in those of the whole
    // rectangle: a drag across the map changes a band of cells, and its rectangle was mostly ground that had not moved.
    // The walk itself is the same (from y_start, the same stretches), so each pixel drawn is the same number (2026-12-03).
    // The columns go to the pool (thread_pool.h), each part a run of whole columns. A column x writes the picture's column
    // px = floor(x - g_left) and no other (x + 1 - g_left rounds onto the same grid as x - g_left, a column further on), and
    // reads the stroke's start picture, the land, the GRIDs and the light worked out above - nothing changes them while it
    // runs; the GRIDs down the column, `shown` and the rows drawn are the part's own (the rows are worked out again at a
    // part's first column: they depend on the column's cell alone). With one thread it is the one loop over every column.
    const int x_first = cx0 * 8, x_count = (cx1 + 1) * 8 - x_first;
    struct Drawn {
        int px0, px1, py0, py1;
    } drawn[pool::MAX_PARTS];
    for (Drawn& d : drawn) d = {g_w, -1, g_h, -1};
    auto columns = [&](int begin, int end, int part) {
        LightColumns F, T, L, B;
        GridColumn LG;
        std::vector<float> shown(shown_size);
        int px0 = g_w, px1 = -1, py0 = g_h, py1 = -1;
        int band_column = -1, band_lo = s_lo, band_hi = s_hi;
        for (int x = x_first + begin; x < x_first + end; ++x) {
            const int px = floor_int(x - g_left);
            if (px < 0 || px >= g_w) continue;
            if (rows_lo && rows_hi && x / 8 != band_column) {
                band_column = x / 8;
                int lo = gh, hi = -1;
                for (int c = (std::max)(changed_x0, band_column - 2); c <= (std::min)(changed_x1, band_column + 2); ++c) {
                    lo = (std::min)(lo, rows_lo[c]);
                    hi = (std::max)(hi, rows_hi[c]);
                }
                band_lo = 1;
                band_hi = 0;   // nothing changed near this column
                if (hi >= lo) {
                    const int r0 = (std::max)(0, lo - 2), r1 = (std::min)(gh - 1, hi + 2);
                    int zn = z_lo, zx = z_hi;
                    for (int cy = r0; cy <= r1; ++cy)
                        for (int c = (std::max)(0, band_column - 2); c <= (std::min)(gw - 1, band_column + 2); ++c) {
                            const int a = from[cy * gw + c], b2 = to[cy * gw + c];
                            zn = (std::min)({zn, a, b2});
                            zx = (std::max)({zx, a, b2});
                        }
                    band_lo = (std::max)(s_lo, r0 * 8 - zx - 1);
                    band_hi = (std::min)(s_hi, (r1 + 1) * 8 - zn + 1);
                }
            }
            if (band_hi < band_lo) continue;
            const int walk_lo = band_lo;
            const float fx = x + 0.5f;
            F.make(f, fx, row_lo, row_old);
            T.make(t, fx, row_lo, row_hi);
            if (land) {
                L.make(lit_for, fx, row_lo, row_hi);
                B.make(b, fx, row_lo, row_hi);
                LG.make(lg, fx, row_lo, row_hi);
            }
            // front to back by the stretches between the cells' middles (8 px, the height linear along
            // each): a stretch coming up the screen gives each row it reaches the ground point that
            // reaches it - a sample a row; one going down the screen (rising steeper than 1:1) is hidden
            std::fill(shown.begin(), shown.end(), -1.0f);
            float old_front = 0;   // the old ground's highest screen row past y_start (its middles and y_old)
            {
                int top = o_hi + 1;
                float ya = static_cast<float>(y_old), sa = ya - F.at(ya);
                old_front = sa;
                // (once a row reaches o_lo no other is given one: the rest of the walk is for old_front alone)
                for (int m = m_old; ya > y_end && (top > o_lo || ya > y_start); --m) {
                    const float yb = static_cast<float>((std::max)(y_end, 8 * m + 4)), sb = yb - F.at(yb);
                    if (sb < sa) {
                        const int first = (std::min)(top - 1, ceil_int(sa) - 1);
                        const int last = (std::max)(o_lo, ceil_int(sb));
                        for (int r = first; r >= last; --r) {
                            shown[static_cast<size_t>(r - o_lo)] = ya - (sa - r) * (ya - yb) / (sa - sb);
                            top = r;
                        }
                    }
                    if (yb >= y_start) old_front = (std::min)(old_front, sb);
                    ya = yb;
                    sa = sb;
                }
            }
            int top = s_hi + 1;   // the rows from here down are drawn
            float ya = static_cast<float>(y_start), za = T.at(ya);
            // the old ground's highest screen row in front of the walk's point: a point whose old row is
            // below it was hidden in the stroke's start picture - that picture has no texel of it there
            float old_top = (std::min)(ya - F.at(ya), old_front);
            for (int m = m_start; ya > y_end && top > walk_lo; --m) {
                const float yb = static_cast<float>((std::max)(y_end, 8 * m + 4)), zb = T.at(yb);
                const float sa = ya - za, sb = yb - zb;
                if (sb < sa) {
                    const float k = (sa - sb) / (ya - yb);
                    const int first = (std::min)(top - 1, ceil_int(sa) - 1);
                    const int last = (std::max)(walk_lo, ceil_int(sb));
                    for (int r = first; r >= last; --r) {
                        if (r > band_hi) {   // above the band: drawn by an earlier frame, the same (the walk goes on under it)
                            top = r;
                            continue;
                        }
                        const float y = ya - (sa - r) / k;
                        const float zt = za + (zb - za) * (ya - y) / (ya - yb), zf = F.at(y), s_old = y - zf;
                        // its old row: of the two rows around it the one whose texel is of the ground
                        // nearest to it (a row is the point whose screen row is that row exactly, so at a
                        // crest the row above the crest's point shows the ground behind it)
                        const int r0 = floor_int(s_old);
                        const float y0 = r0 >= o_lo && r0 <= o_hi ? shown[static_cast<size_t>(r0 - o_lo)] : -1.0f;
                        const float y1 = r0 + 1 >= o_lo && r0 + 1 <= o_hi ? shown[static_cast<size_t>(r0 + 1 - o_lo)] : -1.0f;
                        int row = floor_int(s_old + 0.5f);
                        if (y0 >= 0 || y1 >= 0) row = y1 >= 0 && (y0 < 0 || std::fabs(y1 - y) <= std::fabs(y0 - y)) ? r0 + 1 : r0;
                        int src_row = floor_int(row - g_top);
                        // off the picture (ground near the map's top edge brought down - the picture
                        // begins at the screen row of its first rows -, or near the bottom edge raised):
                        // no texel of its own; the picture's rows mirrored at its edge lend it one, as a
                        // hidden point's (the first or last row repeated drew vertical streaks there)
                        const bool off = src_row < 0 || src_row >= g_h;
                        if (off) {
                            src_row = (std::max)(0, (std::min)(g_h - 1, src_row < 0 ? -1 - src_row : 2 * g_h - 1 - src_row));
                            row = round_int(src_row + g_top);
                        }
                        const size_t src = static_cast<size_t>(src_row) * g_w + px;
                        // the ground point that row showed (on a slope seen at a grazing angle a row is
                        // several px of ground, its height levels apart from this point's)
                        const float shown_y = row >= o_lo && row <= o_hi && shown[static_cast<size_t>(row - o_lo)] >= 0
                                                  ? shown[static_cast<size_t>(row - o_lo)]
                                                  : y;
                        const float zs = F.at(shown_y);
                        // a point before the map's first row of ground (the walk goes on past it, the GRID read at
                        // its edge row there): no ground of its own - drawn unlit. Lit as the edge row's slope across, every such row took the
                        // edge's light: ground lowered at the map's bottom edge drew a dark band with straight
                        // sides from the hollow down to the frame (issue #20, 1: "the smearing at the top and at
                        // the bottom")
                        const bool beyond = y < 0;
                        int height;
                        const bool seen = !off && s_old <= old_top + 0.5f;
                        if (seen) {
                            // seen in the start picture: its texel relit by the new slope, its height
                            // texel moved from the shown point's level to the new one (a picture's own fine
                            // relief kept)
                            // A texel within one unit of its point's level holds no relief of the picture's own,
                            // only an earlier stroke's rounding to the unit: carried on, it stayed when the ground
                            // went back - a hill raised and flattened at 70 again left 256 px of its depth an
                            // eighth of a level off, in a grain (the maintainer's "scribble, then clean it with the
                            // tools", 2026-12-11)
                            float fine = g_stroke_heights[src] - (1026 + 8 * zs);
                            // A bed of the Water tool's (a texel it lowered under its ground) is carried only onto a wet
                            // point - one rule for "wet": a liquid tile's square at its level covers it (water_layers.h
                            // wet_at, the ground audit's F1 of 2026-12-17). Carried as any fine relief, ground raised
                            // beside a lake took its bed's depth into the dry rows between two squares of two levels (the
                            // test rig, --relief seeds 42 and 43: 1-24 px up to ~26 levels under their ground, an object
                            // standing there cut). A mission's own relief under its ground has no water bit: kept as before.
                            // And any texel of a wet point (under a tile, the water's band kept as dug: over its cells
                            // at a lake's lower edge and ends, where the brush lowered the cells past its pixels) carried
                            // onto a dry point keeps no relief of its own, whichever side it stands: dry ground follows
                            // the cells (FLATTEN beside two squares of two levels lifted it into the dry rows between them,
                            // 15 px up to 8.5 levels over their ground - the test rig's --relief seed 43, 2026-12-17)
                            if (std::fabs(fine) > 1.0f && !water::held_wet(x, r) &&
                                ((fine < 0 && g_water_lowered.size() == g_heights.size() && (g_water_lowered[src] & WATER_LOWERED)) ||
                                 water::held_wet(x, static_cast<float>(row))))
                                fine = 0;
                            if (g_border_follows && gh > past_rows::ROWS && y >= border_y - 4 && y <= border_y + 4) fine = 0;
                            height = round_int(1026 + 8 * zt + (std::fabs(fine) <= 1.0f ? 0.0f : fine));
                        } else {
                            // hidden there (behind ground in front that the stroke brought down): the texel
                            // at its old row is that ground's, so the colour is that one's with its light
                            // taken out, and the height is this ground's own - the hiding ground's height
                            // texel kept here stood over the rails and objects laid on this ground and hid
                            // them, and showed as its shaded patches
                            height = round_int(1026 + 8 * zt);
                        }
                        const int py = floor_int(r - g_top);
                        top = r;
                        if (py < 0 || py >= g_h) continue;
                        const size_t i = static_cast<size_t>(py) * g_w + px;
                        // the colour: ground the stroke moved from the land, lit by its new slope against the
                        // slope it had there (so brought back to the land's GRID it is the land again);
                        // ground it left where it was keeps its pixel (the bed painted along a water's
                        // shore stays while the water is there)
                        // A point the stroke left whose texel stands more than 2 levels over it is not the point's own:
                        // the crest of a hill in front hid it by less than the half pixel `seen` allows (the hill's
                        // outline, the row just under its top) - it takes its land too. Kept, a hill lowered left an arc
                        // of its crest's pixels along its old outline (lit from the sun, the crest's far side is the
                        // darkest of the hill: dark dots that a flattening kept). The Water tool's bed, which only a
                        // kept pixel holds, is lower than its point, never higher.
                        // (and only a point whose light stays: one whose height stayed while the ground beside it moved - the
                        // middle of a cell row FLATTEN left at its aim between rows it moved - kept its old pixel, lit for the old
                        // slope and drawn stretched on it: a row of stale light across the stroke, one pixel high, until
                        // 2026-12-17 - the faint line at a map's bottom edge after RAISE and FLATTEN there, the maintainer's
                        // map; a moved point's light goes through the land as every other's)
                        const bool still = std::fabs(zt - zf) < 0.01f && std::fabs(T.light(y) - F.light(y)) < 0.004f;
                        const bool kept = seen && still && g_stroke_heights[src] <= 1026 + 8 * zt + 16;
                        long long j = -1;
                        if (land && !kept) {   // land_index, down the column
                            const int land_row = floor_int(y - LG.at(y) - g_top + 0.5f);
                            if (land_row >= 0 && land_row < g_h) j = static_cast<long long>(land_row) * g_w + px;
                        }
                        // (a baked shadow: the land has none, a pixel of the stroke's start has its own; the stroke's end
                        // shades them as the shadows fall on the new ground)
                        if (j >= 0)
                            g_pixels[i] = lit(g_land[static_cast<size_t>(j)],
                                              beyond ? 1.0f : (std::max)(0.55f, (std::min)(1.4f, L.light(y) / B.light(y))));
                        else {
                            // the texel relit by the new slope against the slope the shown point had (worked out only here,
                            // where it is used): seen and moved, or hidden; seen and left where it was, as it is
                            const float light = beyond || (seen && still) ? 1.0f : T.light(y) / F.light(shown_y);
                            g_pixels[i] = lit(g_stroke_pixels[src], (std::max)(0.55f, (std::min)(1.4f, light)));
                        }
                        if (g_shaded.size() == g_pixels.size())
                            g_shaded[i] = j < 0 && g_stroke_shaded.size() == g_shaded.size() ? g_stroke_shaded[src] : 0;
                        g_heights[i] = static_cast<uint16_t>((std::max)(0, (std::min)(65535, height)));
                        if (g_stroke_textures.size() == g_textures_of.size()) g_textures_of[i] = g_stroke_textures[src];
                        py0 = (std::min)(py0, py);
                        py1 = (std::max)(py1, py);
                    }
                }
                old_top = (std::min)(old_top, yb - F.at(yb));
                ya = yb;
                za = zb;
            }
            px0 = (std::min)(px0, px);
            px1 = (std::max)(px1, px);
        }
        drawn[part] = {px0, px1, py0, py1};
    };
    pool::for_each(x_count, RELIEF_GRAIN, columns);
    int px0 = g_w, px1 = -1, py0 = g_h, py1 = -1;
    for (const Drawn& d : drawn) {
        px0 = (std::min)(px0, d.px0);
        px1 = (std::max)(px1, d.px1);
        py0 = (std::min)(py0, d.py0);
        py1 = (std::max)(py1, d.py1);
    }
    g_times.relief += ground_clock() - began;
    ++g_times.reliefs;
    if (px1 < px0 || py1 < py0) return;
    touch(px0, py0);
    touch(px1, py1);
    upload(px0, py0, px1 + 1, py1 + 1);
    // the border rows' colours on the editor's own ground, where this redraw moved their depth (border_colours)
    if (g_border_follows && gh > past_rows::ROWS) border_colours(t, f, border_y, cx0, cx1);
}

void ground_band_unseen(const short* grid, int gw, int gh, short* out, int rows) {
    if (!grid || !out || gw <= 0 || gh <= 0) return;
    for (int k = 0; k < rows; ++k)
        std::copy(grid + static_cast<size_t>(gh - 1) * gw, grid + static_cast<size_t>(gh) * gw, out + static_cast<size_t>(k) * gw);
}

bool campaign_ground_image(const std::string& image) {
    // maps\lNN\lNN.vid
    std::string s = image;
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (s.size() != 16 || s.compare(0, 5, "maps\\") != 0 || s[8] != '\\' || s.compare(12, 4, ".vid") != 0) return false;
    return mission_path(s) && s.compare(5, 3, s, 9, 3) == 0;
}

bool ground_own() { return g_ready && (g_painted || !campaign_ground_image(g_image)); }

bool ground_in_stroke() { return g_stroke; }

// A stroke whose start ran out of memory (ground_stroke_begin threw while copying the picture): nothing of the picture has
// changed yet, so it is only no longer under way, and its copies' memory goes back.
void ground_stroke_drop() {
    g_stroke = false;
    std::vector<uint16_t>().swap(g_stroke_pixels);
    std::vector<uint16_t>().swap(g_stroke_heights);
    decltype(g_stroke_textures)().swap(g_stroke_textures);
    decltype(g_stroke_shaded)().swap(g_stroke_shaded);
}

bool ground_stroke_lost() {   // asked once: the answer is taken
    const bool lost = g_stroke_lost;
    g_stroke_lost = false;
    return lost;
}

std::shared_ptr<PaintPatch> ground_stroke_end() {
    g_stroke_lost = false;
    if (!g_stroke) return nullptr;
    g_stroke = false;
    paint_colours_forget();   // the Paint tool's colours of the stroke: their memory back
    std::shared_ptr<PaintPatch> p;
    // the baked shadows over what the stroke changed, as they fall now (a brush keeps them, the relief moves the ground
    // under them); within the stroke's rectangle, which this does not grow
    if (g_x1 >= g_x0 && !g_stroke_shadows) redo_shadows(g_x0, g_y0, g_x1, g_y1);
    if (g_x1 >= g_x0) {
        // the rectangle before and after: each vector allocated to its size at once (the history counts
        // the sizes - grown by push_back they held up to half as much again)
        try {
            memory_test_point("stroke");
            p = std::make_shared<PaintPatch>();
            p->x = g_x0;
            p->y = g_y0;
            p->w = g_x1 - g_x0 + 1;
            p->h = g_y1 - g_y0 + 1;
            const size_t n = static_cast<size_t>(p->w) * p->h;
            p->colour_before.resize(n);
            p->height_before.resize(n);
            p->colour_after.resize(n);
            p->height_after.resize(n);
            p->texture_before.resize(n);
            p->texture_after.resize(n);
            p->shaded_before.resize(n);
            p->shaded_after.resize(n);
            size_t k = 0;
            for (int y = 0; y < p->h; ++y)
                for (int x = 0; x < p->w; ++x, ++k) {
                    const size_t i = static_cast<size_t>(p->y + y) * g_w + p->x + x;
                    p->colour_before[k] = g_stroke_pixels[i];
                    p->height_before[k] = g_stroke_heights[i];
                    p->colour_after[k] = g_pixels[i];
                    p->height_after[k] = g_heights[i];
                    p->texture_before[k] = g_stroke_textures.empty() ? NO_TEXTURE : g_stroke_textures[i];
                    p->texture_after[k] = g_textures_of[i];
                    p->shaded_before[k] = g_stroke_shaded.size() == g_shaded.size() ? g_stroke_shaded[i] : 0;
                    p->shaded_after[k] = g_shaded.size() > i ? g_shaded[i] : 0;
                }
            // the land's squares the stroke changed, before and after
            p->land_tiles = g_land_tiles;
            p->land_before = g_land_before;
            p->land_after.reserve(g_land_before.size());
            for (int t : g_land_tiles) {
                int x0, y0, w, h;
                land_tile_rect(t, x0, y0, w, h);
                for (int y = 0; y < h; ++y) {
                    const uint16_t* row = &g_land[static_cast<size_t>(y0 + y) * g_w + x0];
                    p->land_after.insert(p->land_after.end(), row, row + w);
                }
            }
            // and the cells of the light it changed
            if (g_shade_start.size() == g_shade.size() && !g_shade.empty()) {
                int sx0 = g_land_gw, sy0 = g_land_gh, sx1 = -1, sy1 = -1;
                for (int cy = 0; cy < g_land_gh; ++cy)
                    for (int cx = 0; cx < g_land_gw; ++cx)
                        if (g_shade[static_cast<size_t>(cy) * g_land_gw + cx] != g_shade_start[static_cast<size_t>(cy) * g_land_gw + cx]) {
                            sx0 = (std::min)(sx0, cx);
                            sy0 = (std::min)(sy0, cy);
                            sx1 = (std::max)(sx1, cx);
                            sy1 = (std::max)(sy1, cy);
                        }
                if (sx1 >= sx0) {
                    p->shade_x = sx0;
                    p->shade_y = sy0;
                    p->shade_w = sx1 - sx0 + 1;
                    p->shade_h = sy1 - sy0 + 1;
                    p->shade_before.reserve(static_cast<size_t>(p->shade_w) * p->shade_h);
                    p->shade_after.reserve(static_cast<size_t>(p->shade_w) * p->shade_h);
                    for (int cy = sy0; cy <= sy1; ++cy)
                        for (int cx = sx0; cx <= sx1; ++cx) {
                            p->shade_before.push_back(g_shade_start[static_cast<size_t>(cy) * g_land_gw + cx]);
                            p->shade_after.push_back(g_shade[static_cast<size_t>(cy) * g_land_gw + cx]);
                        }
                }
            }
        } catch (const std::bad_alloc&) {
            p.reset();   // the stroke stays on the picture, without a step of the history
            g_stroke_lost = true;
            patch::log("ground: not enough memory for the stroke's step of the history (%dx%d) - it cannot be undone", g_x1 - g_x0 + 1,
                       g_y1 - g_y0 + 1);
            edit_message_text("MsgStrokeNoMemory", "not enough memory to keep this stroke in the history: it cannot be undone");
        }
        g_painted = true;
    }
    g_stroke_pixels.clear();
    g_stroke_heights.clear();
    g_stroke_textures.clear();
    g_stroke_shaded.clear();
    for (int t : g_land_tiles) g_land_kept[t] = 0;
    g_land_tiles.clear();
    g_land_before.clear();
    return p;
}

void ground_apply_whole(const PaintPatch& p, bool after);   // an import's, below

void ground_apply(const PaintPatch& p, bool after) {
    if (!g_ready) return;
    ground_apply_whole(p, after);
    for (int y = 0; y < p.h; ++y)
        for (int x = 0; x < p.w; ++x) {
            const size_t i = static_cast<size_t>(p.y + y) * g_w + p.x + x, k = static_cast<size_t>(y) * p.w + x;
            g_pixels[i] = after ? p.colour_after[k] : p.colour_before[k];
            g_heights[i] = after ? p.height_after[k] : p.height_before[k];
            if (k < p.texture_after.size()) g_textures_of[i] = after ? p.texture_after[k] : p.texture_before[k];
            if (k < p.shaded_after.size() && i < g_shaded.size()) g_shaded[i] = after ? p.shaded_after[k] : p.shaded_before[k];
        }
    // the land's squares
    if (land_on() && p.land_before.size() == p.land_after.size()) {
        const std::vector<uint16_t>& from = after ? p.land_after : p.land_before;
        size_t k = 0;
        for (int t : p.land_tiles) {
            int x0, y0, w, h;
            land_tile_rect(t, x0, y0, w, h);
            if (k + static_cast<size_t>(w) * h > from.size()) break;
            for (int y = 0; y < h; ++y, k += w)
                std::copy(from.begin() + k, from.begin() + k + w, g_land.begin() + static_cast<size_t>(y0 + y) * g_w + x0);
        }
        const std::vector<short>& shade = after ? p.shade_after : p.shade_before;
        if (shade.size() == static_cast<size_t>(p.shade_w) * p.shade_h && p.shade_x + p.shade_w <= g_land_gw &&
            p.shade_y + p.shade_h <= g_land_gh)
            for (int y = 0; y < p.shade_h; ++y)
                std::copy(shade.begin() + static_cast<size_t>(y) * p.shade_w, shade.begin() + static_cast<size_t>(y + 1) * p.shade_w,
                          g_shade.begin() + static_cast<size_t>(p.shade_y + y) * g_land_gw + p.shade_x);
    }
    upload(p.x, p.y, p.x + p.w, p.y + p.h);
    g_painted = true;
}

int ground_shadows(int x0, int y0, int x1, int y1) {
    if (!g_stroke) return 0;
    const int l = static_cast<int>(std::floor(g_left)), t = static_cast<int>(std::floor(g_top));
    g_stroke_shadows = true;
    const double began = ground_clock();
    const int changed = redo_shadows(x0 - l - 1, y0 - t - 1, x1 - l + 1, y1 - t + 1);
    // what a step over the baked shadows cost (a bake of the whole map is one): the pool's measure
    patch::log("ground: the baked shadows over %dx%d px made again in %.1f ms (%d px changed, %d thread%s)", x1 - x0 + 3, y1 - y0 + 3,
               ground_clock() - began, changed, pool::threads(), pool::threads() == 1 ? "" : "s");
    return changed;
}

int ground_shadows_add(const std::vector<uint8_t*>& objects) {
    if (!g_stroke || !g_ready || g_shaded.size() != g_pixels.size()) return 0;
    g_stroke_shadows = true;
    // Each object's shadow laid over what is shaded already: a pixel under any of them that was not shaded gets the
    // shade, once - the union of their shadows, whatever their order (until 2026-12-09 one object after another, each
    // with a mask of its own box). The strips are read here (the objects are the engine's); the rows of the box around
    // them go to the pool's threads (thread_pool.h), each part a band of rows at a time with a mask of the band's own, so
    // a bake of the whole map needs no mask of the whole picture. A pixel's shade depends on the strips and the depth.
    const double began = ground_clock();
    const std::vector<BakedStrip> strips = baked_strips(objects);
    int ux0 = g_w, uy0 = g_h, ux1 = -1, uy1 = -1;
    for (const BakedStrip& b : strips) {
        ux0 = (std::min)(ux0, b.x0);
        uy0 = (std::min)(uy0, b.y0);
        ux1 = (std::max)(ux1, b.x1);
        uy1 = (std::max)(uy1, b.y1);
    }
    ux0 = (std::max)(0, ux0);
    uy0 = (std::max)(0, uy0);
    ux1 = (std::min)(g_w - 1, ux1);
    uy1 = (std::min)(g_h - 1, uy1);
    if (ux1 < ux0 || uy1 < uy0) return 0;
    const int w = ux1 - ux0 + 1, h = uy1 - uy0 + 1;
    constexpr int BAND = 64;   // rows of a part's mask at a time
    struct Changed {
        int n, x0, y0, x1, y1;
    } parts[pool::MAX_PARTS];
    for (Changed& c : parts) c = {0, g_w, g_h, -1, -1};
    auto rows = [&](int begin, int end, int part) {
        std::vector<uint8_t> mask;
        Changed& c = parts[part];
        for (int r0 = uy0 + begin; r0 < uy0 + end; r0 += BAND) {
            const int r1 = (std::min)(uy0 + end - 1, r0 + BAND - 1);
            mask.assign(static_cast<size_t>(w) * (r1 - r0 + 1), 0);
            for (const BakedStrip& b : strips)
                if (b.y1 >= r0 && b.y0 <= r1) shadow_bake::lay(b.points, g_heights.data(), g_w, g_h, ux0, r0, ux1, r1, r0, r1, mask.data());
            for (int y = r0; y <= r1; ++y)
                for (int x = ux0; x <= ux1; ++x) {
                    const size_t i = static_cast<size_t>(y) * g_w + x;
                    if (!mask[static_cast<size_t>(y - r0) * w + (x - ux0)] || g_shaded[i]) continue;
                    g_pixels[i] = lit(g_pixels[i], BAKED_SHADE);
                    g_shaded[i] = 1;
                    ++c.n;
                    c.x0 = (std::min)(c.x0, x);
                    c.y0 = (std::min)(c.y0, y);
                    c.x1 = (std::max)(c.x1, x);
                    c.y1 = (std::max)(c.y1, y);
                }
        }
    };
    pool::for_each(h, (std::max)(BAND, SHADOW_ROWS_GRAIN / w), rows);
    int changed = 0, cx0 = g_w, cy0 = g_h, cx1 = -1, cy1 = -1;
    for (const Changed& c : parts) {
        changed += c.n;
        cx0 = (std::min)(cx0, c.x0);
        cy0 = (std::min)(cy0, c.y0);
        cx1 = (std::max)(cx1, c.x1);
        cy1 = (std::max)(cy1, c.y1);
    }
    if (changed) {
        touch(cx0, cy0);
        touch(cx1, cy1);
        upload(cx0, cy0, cx1 + 1, cy1 + 1);
    }
    patch::log("ground: %u objects' shadows laid into the picture in %.1f ms (%d px shaded, %d thread%s)",
               static_cast<unsigned>(strips.size()), ground_clock() - began, changed, pool::threads(), pool::threads() == 1 ? "" : "s");
    return changed;
}

void ground_shadows_known() {
    if (!g_ready || g_shaded.size() != g_pixels.size()) return;
    std::vector<uint8_t*> baked;
    editor_baked_objects(baked);
    std::fill(g_shaded.begin(), g_shaded.end(), uint8_t(0));
    if (baked.empty()) return;
    const double began = ground_clock();
    // the strips here, the rows on the pool's threads (redo_shadows says why that is the same)
    const std::vector<BakedStrip> strips = baked_strips(baked);
    // the picture read has them: its original and the ground's own colours are the ground without them
    const bool land = g_land.size() == g_pixels.size();
    size_t found[pool::MAX_PARTS] = {};
    auto rows = [&](int begin, int end, int part) {
        for (const BakedStrip& b : strips)
            if (b.y1 >= begin && b.y0 <= end - 1)
                shadow_bake::lay(b.points, g_heights.data(), g_w, g_h, 0, 0, g_w - 1, g_h - 1, begin, end - 1, g_shaded.data());
        for (size_t i = static_cast<size_t>(begin) * g_w; i < static_cast<size_t>(end) * g_w; ++i) {
            if (!g_shaded[i]) continue;
            ++found[part];
            if (g_original_pixels[i] == g_pixels[i]) g_original_pixels[i] = unlit(g_pixels[i], BAKED_SHADE);
            if (land && g_land[i] == g_pixels[i]) g_land[i] = unlit(g_pixels[i], BAKED_SHADE);
        }
    };
    pool::for_each(g_h, (std::max)(1, SHADOW_ROWS_GRAIN / (std::max)(1, g_w)), rows);
    size_t n = 0;
    for (size_t k : found) n += k;
    patch::log("ground: %u objects' shadows are baked into the picture (%u px, found in %.1f ms, %d thread%s)",
               static_cast<unsigned>(baked.size()), static_cast<unsigned>(n), ground_clock() - began, pool::threads(),
               pool::threads() == 1 ? "" : "s");
}

std::shared_ptr<PaintPatch> ground_merge_patches(const std::vector<std::shared_ptr<PaintPatch>>& patches) {
    if (!g_ready) return nullptr;
    int x0 = g_w, y0 = g_h, x1 = -1, y1 = -1;
    for (const auto& q : patches) {
        if (!q || q->w <= 0 || q->h <= 0) continue;
        x0 = (std::min)(x0, q->x);
        y0 = (std::min)(y0, q->y);
        x1 = (std::max)(x1, q->x + q->w - 1);
        y1 = (std::max)(y1, q->y + q->h - 1);
    }
    if (x1 < x0 || y1 < y0) return nullptr;
    auto p = std::make_shared<PaintPatch>();
    p->x = x0;
    p->y = y0;
    p->w = x1 - x0 + 1;
    p->h = y1 - y0 + 1;
    const size_t n = static_cast<size_t>(p->w) * p->h;
    p->colour_after.resize(n);
    p->height_after.resize(n);
    p->texture_after.resize(n);
    p->shaded_after.resize(n);
    for (int y = 0; y < p->h; ++y)
        for (int x = 0; x < p->w; ++x) {
            const size_t i = static_cast<size_t>(y0 + y) * g_w + x0 + x, k = static_cast<size_t>(y) * p->w + x;
            p->colour_after[k] = g_pixels[i];
            p->height_after[k] = g_heights[i];
            p->texture_after[k] = g_textures_of[i];
            p->shaded_after[k] = i < g_shaded.size() ? g_shaded[i] : 0;
        }
    p->colour_before = p->colour_after;
    p->height_before = p->height_after;
    p->texture_before = p->texture_after;
    p->shaded_before = p->shaded_after;
    // the land's squares and the light's cells of the one patch that has them (a stroke's; the shadows' own have none)
    for (const auto& q : patches)
        if (q && (!q->land_tiles.empty() || !q->shade_before.empty())) {
            if (!p->land_tiles.empty() || !p->shade_before.empty()) {
                patch::log("ground: two strokes' land merged into one step - the second's is not undone with it");
                break;
            }
            p->land_tiles = q->land_tiles;
            p->land_before = q->land_before;
            p->land_after = q->land_after;
            p->shade_x = q->shade_x;
            p->shade_y = q->shade_y;
            p->shade_w = q->shade_w;
            p->shade_h = q->shade_h;
            p->shade_before = q->shade_before;
            p->shade_after = q->shade_after;
        }
    for (const auto& q : patches)   // an import's state (one step has one)
        if (q && q->whole && !p->whole) {
            p->whole = q->whole;
            p->whole_bytes = q->whole_bytes;
        }
    // before: each pixel as the earliest step that changed it had it
    std::vector<uint8_t> done(n, 0);
    for (const auto& q : patches) {
        if (!q) continue;
        for (int y = 0; y < q->h; ++y)
            for (int x = 0; x < q->w; ++x) {
                const size_t k = static_cast<size_t>(q->y + y - y0) * p->w + (q->x + x - x0), j = static_cast<size_t>(y) * q->w + x;
                if (done[k]) continue;
                done[k] = 1;
                p->colour_before[k] = q->colour_before[j];
                p->height_before[k] = q->height_before[j];
                if (j < q->texture_before.size()) p->texture_before[k] = q->texture_before[j];
                if (j < q->shaded_before.size()) p->shaded_before[k] = q->shaded_before[j];
            }
    }
    return p;
}

int ground_level_at(float x, float y) {
    int px, py;
    if (!g_ready || !to_picture(x, y, px, py)) return 0;
    return (g_heights[static_cast<size_t>(py) * g_w + px] - 1026) / 8;
}

int ground_height_at(float x, float y) {
    int px, py;
    if (!g_ready || !to_picture(x, y, px, py)) return -1;
    return g_heights[static_cast<size_t>(py) * g_w + px];
}

namespace {

// The GRID's ground as the picture (w x h, its top left corner at left, top) shows it, the columns x0
// to x1 - 1 of the map, front to back: f(px, py, x, r, y, z) for every pixel some ground reaches - the
// ground's point x, y at level z, seen at the screen row r.
template <typename F> void each_seen(const Grid& t, int x0, int x1, int w, int h, float left, float top, F f) {
    for (int x = x0; x < x1; ++x) {
        const int px = static_cast<int>(std::floor(x - left));
        if (px < 0 || px >= w) continue;
        const float fx = x + 0.5f;
        int reached = 1 << 20;
        float ya = static_cast<float>(t.h * 8), za = t.at(fx, ya);
        for (int m = t.h - 1; ya > 0; --m) {
            const float yb = static_cast<float>((std::max)(0, 8 * m + 4)), zb = t.at(fx, yb);
            const float sa = ya - za, sb = yb - zb;
            if (sb < sa) {
                const int first = (std::min)(reached - 1, static_cast<int>(std::ceil(sa)) - 1);
                const int last = static_cast<int>(std::ceil(sb));
                for (int r = first; r >= last; --r) {
                    const float y = ya - (sa - r) * (ya - yb) / (sa - sb), z = za + (zb - za) * (ya - y) / (ya - yb);
                    reached = r;
                    const int py = static_cast<int>(std::floor(r - top));
                    if (py >= 0 && py < h) f(px, py, x, r, y, z);
                }
            }
            ya = yb;
            za = zb;
        }
    }
}

// A pixel in a liquid tile's drawn square is the water's - the water seen, its bed or its shore - unless the square is
// buried: every point of the ground it shows on the screen (the tile at level L drawn over the map's rows shifted up by L)
// stands more than BURIED_OVER levels over the highest level the water reaches (its level, a mission's rising water its
// top). The tile's own square (`LiquidTiles`): its place and the level it is drawn at - a rising water's is drawn at its
// level now, judged against its top; a water moved off the 128 grid has its squares where its tiles are. A point under
// several tiles is the liquid's when any of them is not buried. The rows past the GRID count with both grounds that can show there: their own and the GRID's last row
// carried on. A square showing a single point within that keeps all its pixels - a dug lake's bed and its banks at any
// height; the margin is the Water tool's: its shore stands up to some 10 levels over the water, and a tile of a lake's edge
// whose square shows only that shore (a light water at 50 showing ground from 59.9 up, the rig's --waters seed 1) is the
// lake's - judged at the level alone, 5 to 51 of a run's checkpoints counted that shore again. REPAIR MAP,
// Check the track, the count at a load and the strict count judge by this one rule (tools/ground_fuzz.py border_check by
// the same). Until 2026-12-17 the square alone decided: on the maintainer's map a ridge of 4-8 levels along the GRID's
// last row, over a dark-water sheet at 25 (rising to 55) buried under ground at 79, was left by REPAIR MAP and not counted
// by the track's check. For a day after that a pixel was the water's only within 16 levels of that level, which took the
// banks from a lake dug 20 levels into a new map's ground: Check the track counted them and REPAIR MAP lowered them (the
// test rig's random series on the combined build).
constexpr float BURIED_OVER = 12;
class LiquidOwner {
public:
    // `tiles`: every liquid tile over a point, each judged in its own drawn square; none given, `liquid` alone decides (a
    // point is the liquid's where it gives a level - the eraser's stroke passes its own reach so)
    LiquidOwner(const std::function<int(float, float)>& liquid, const LiquidTiles& tiles, const Grid& t, int grid_rows)
        : liquid_(liquid), tiles_(tiles), t_(t), rows_((std::max)(1, (std::min)(t.h, grid_rows))) {}
    // the screen point (the map's x, the screen row) a liquid's: under a liquid's tile whose square is not buried - any of
    // the tiles over it, not only the highest
    bool owns(int gx, int r) {
        if (!tiles_) return liquid_ && liquid_(static_cast<float>(gx), static_cast<float>(r)) >= 0;
        tiles_(gx + 0.5f, static_cast<float>(r), over_);
        for (const LiquidTile& q : over_) {
            const std::tuple<int, int, int, int> key{round_int(q.l), round_int(q.t), round_int(q.r), q.reach};
            auto it = buried_.find(key);
            if (it == buried_.end()) it = buried_.emplace(key, buried(q)).first;
            if (!it->second) return true;
        }
        return false;
    }

private:
    bool buried(const LiquidTile& q) {
        const int x0 = (std::max)(0, floor_int(q.l)), x1 = (std::min)(t_.w * 8, static_cast<int>(std::ceil(q.r)));
        const float top = q.reach + BURIED_OVER;
        bool low = false;
        const auto look = [&](const Grid& g) {
            each_seen(g, x0, x1, 1 << 30, 1 << 30, 0.0f, -1.0e6f, [&](int, int, int, int r, float, float z) {
                if (r >= q.t && r < q.b && z <= top) low = true;
            });
        };
        look(t_);
        if (!low && t_.h > rows_) {   // the rows past the GRID as its last row carried on
            if (carried_.empty()) {
                carried_.assign(t_.z, t_.z + static_cast<size_t>(t_.w) * t_.h);
                for (int cy = rows_; cy < t_.h; ++cy)
                    std::copy(t_.z + static_cast<size_t>(rows_ - 1) * t_.w, t_.z + static_cast<size_t>(rows_) * t_.w,
                              carried_.begin() + static_cast<size_t>(cy) * t_.w);
            }
            look(Grid{carried_.data(), t_.w, t_.h});
        }
        return !low;
    }
    std::function<int(float, float)> liquid_;
    LiquidTiles tiles_;
    Grid t_;
    int rows_;
    std::vector<short> carried_;
    std::vector<LiquidTile> over_;
    std::map<std::tuple<int, int, int, int>, bool> buried_;
};

// Paint's band rule (shown_y): the liquids' tiles editor_edit.cpp gives (ground_paint_liquids) judged as REPAIR MAP judges
// them, once a stroke (Paint changes neither the GRID nor the waters); a dab's rows on the pool's threads ask it in turn.
LiquidTiles g_band_tiles;
std::unique_ptr<LiquidOwner> g_band_owner;
std::mutex g_band_lock;
bool g_band_built = false;
void band_liquids_forget() {
    g_band_owner.reset();
    g_band_built = false;
}
void band_liquids(const Grid& ground, int grid_rows) {
    if (g_band_built && g_stroke) return;
    g_band_owner.reset(g_band_tiles ? new LiquidOwner(nullptr, g_band_tiles, ground, grid_rows) : nullptr);
    g_band_built = true;
}
bool band_liquid(int gx, int r) {
    if (!g_band_owner) return true;
    std::lock_guard<std::mutex> hold(g_band_lock);
    return g_band_owner->owns(gx, r);
}
}  // namespace
void ground_paint_liquids(const LiquidTiles& tiles) {
    g_band_tiles = tiles;
    band_liquids_forget();
}
namespace {

// The colours of the rows between the GRID's last row and the first row past it (the ground points within 4 px of the
// GRID's edge `edge`, map y) made again where their depth changed since the stroke began (REPAIR MAP, a stroke's redraw)
// and stood more than 2 levels off its ground before (`before`: the GRID then) - a ridge's rows; nowhere else, so a map
// whose border was right is drawn as any other row. A texture this session painted: its texel, lit by the ground. Any
// other pixel keeps its colour with the ridge's light taken out - its row's brightness against the rows 10-25 px above
// and below in the same columns (over 25 px along the row), held to 0.7-1.4 -, or where the ridge tore the texture (a
// texel repeated down 3 rows or more) a grain of the rows 10-25 px above, at an x that varies. A baked shadow kept; the
// land given the colour too (a later stroke draws from it). The maintainer's map (2026-12-17): a ridge 4-8 levels
// over its ground there had its light and a torn texture baked into those rows - the line of coarse pixels 70 px from
// the bottom - which REPAIR MAP's depth and a stroke's redraw left in the colours.
int border_colours(const Grid& t, const Grid& before, float edge, int cx0, int cx1) {
    if (!g_ready || g_stroke_heights.size() != g_heights.size()) return 0;
    const int x0 = (std::max)(0, cx0) * 8, x1 = (std::min)(t.w - 1, cx1) * 8 + 8;
    if (x1 <= x0) return 0;
    const int cols = x1 - x0;
    std::vector<float> ys(static_cast<size_t>(cols) * g_h, std::numeric_limits<float>::quiet_NaN());
    std::vector<int> pxs(static_cast<size_t>(cols), -1);
    each_seen(t, x0, x1, g_w, g_h, g_left, g_top, [&](int px, int py, int gx, int, float gy, float) {
        const int c = gx - x0;
        if (c < 0 || c >= cols) return;
        pxs[static_cast<size_t>(c)] = px;
        ys[static_cast<size_t>(c) * g_h + py] = gy;
    });
    auto lum = [](uint16_t c) { return 2.0f * (c >> 11) + ((c >> 5) & 63) + 2.0f * (c & 31); };
    auto plain = [&](size_t j) { return g_shaded.size() > j && g_shaded[j] ? unlit(g_pixels[j], BAKED_SHADE) : g_pixels[j]; };
    // which pixels to make again, and the runs' rows per picture column
    struct Run {
        int px, ra, rb, c;
    };
    std::vector<Run> runs;
    std::vector<uint8_t> remake(static_cast<size_t>(g_w) * g_h, 0);
    for (int c = 0; c < cols; ++c) {
        const int px = pxs[static_cast<size_t>(c)];
        if (px < 0) continue;
        const float* y = &ys[static_cast<size_t>(c) * g_h];
        int ra = -1, rb = -1;
        for (int r = 0; r < g_h; ++r)
            if (!std::isnan(y[r]) && std::fabs(y[r] - edge) <= 4) {
                if (ra < 0) ra = r;
                rb = r;
            }
        if (ra < 0) continue;
        bool any = false;
        const float gx = x0 + c + 0.5f;
        for (int r = ra; r <= rb; ++r) {
            const size_t i = static_cast<size_t>(r) * g_w + px;
            if (g_heights[i] == g_stroke_heights[i]) continue;   // its depth not changed by this step
            const float old_level = (g_stroke_heights[i] - 1026) / 8.0f, old_y = r + g_top + old_level;
            if (std::fabs(old_level - before.at(gx, old_y)) <= DEPTH_AGREE) continue;   // it was right
            remake[i] = 1;
            any = true;
        }
        if (any) runs.push_back({px, ra, rb, c});
    }
    if (runs.empty()) return 0;
    // the rows' brightness against the rows around, per column (before anything is written)
    std::vector<float> ratio(static_cast<size_t>(g_w) * 16, 1.0f);   // [k * g_w + px] for the run's row ra + k
    std::vector<float> calm(static_cast<size_t>(g_w) * 16, 1.0f);    // the grain of the rows around over the row's, 0.4-1
    std::vector<uint8_t> seen_line(static_cast<size_t>(g_w), 0);     // the column's rows show a line: their grain 1.3 times
    for (const Run& u : runs) {
        // the rows 10-25 px above and below (over 25 px along x): their brightness each side, their grain
        float above = 0, below = 0, around_grain = 0;
        int nu = 0, nd = 0, ng = 0;
        for (int d = 10; d <= 25; ++d)
            for (int side = 0; side < 2; ++side) {
                const int r = side ? u.rb + d : u.ra - d;
                if (r < 0 || r >= g_h) continue;
                for (int x = (std::max)(0, u.px - 12); x <= (std::min)(g_w - 1, u.px + 12); ++x) {
                    const size_t j = static_cast<size_t>(r) * g_w + x;
                    (side ? below : above) += lum(plain(j));
                    ++(side ? nd : nu);
                    if (x + 1 < g_w) {
                        around_grain += std::fabs(lum(plain(j + 1)) - lum(plain(j)));
                        ++ng;
                    }
                }
            }
        if (!nu && !nd) continue;
        above = nu ? above / nu : below / nd;
        below = nd ? below / nd : above;
        around_grain /= (std::max)(1, ng);
        float worst = 0;
        for (int r = u.ra; r <= u.rb && r - u.ra < 16; ++r) {
            float s = 0, gs = 0;
            int n = 0, m = 0;
            for (int x = (std::max)(0, u.px - 12); x <= (std::min)(g_w - 1, u.px + 12); ++x) {
                const size_t j = static_cast<size_t>(r) * g_w + x;
                s += lum(plain(j));
                ++n;
                if (x + 1 < g_w) {
                    gs += std::fabs(lum(plain(j + 1)) - lum(plain(j)));
                    ++m;
                }
            }
            const size_t k = static_cast<size_t>(r - u.ra) * g_w + u.px;
            // the light's target between the rows above and below by the row's place (on a lit slope they differ)
            const float f = (r - (u.ra - 17.5f)) / ((u.rb + 17.5f) - (u.ra - 17.5f));
            const float target = above + (below - above) * (std::max)(0.0f, (std::min)(1.0f, f));
            ratio[k] = n && target > 0 ? (std::max)(0.7f, (std::min)(1.4f, (s / n) / target)) : 1.0f;
            const float row_grain = m ? gs / m : 0;
            calm[k] = row_grain > 0 ? (std::max)(0.4f, (std::min)(1.0f, around_grain / row_grain)) : 1.0f;
            if (around_grain > 0) worst = (std::max)(worst, row_grain / around_grain);
        }
        seen_line[static_cast<size_t>(u.px)] = worst >= 1.3f;
    }
    const std::vector<uint16_t> snapshot(g_pixels);   // the colours read as they were (a written pixel lends nothing)
    auto snap_plain = [&](size_t j) { return g_shaded.size() > j && g_shaded[j] ? unlit(snapshot[j], BAKED_SHADE) : snapshot[j]; };
    const bool land = land_on();
    int n = 0;
    for (const Run& u : runs) {
        const float* y = &ys[static_cast<size_t>(u.c) * g_h];
        const float gx = x0 + u.c + 0.5f;
        for (int r = u.ra; r <= u.rb; ++r) {
            const size_t i = static_cast<size_t>(r) * g_w + u.px;
            if (!remake[i] || std::isnan(y[r]) || !seen_line[static_cast<size_t>(u.px)]) continue;   // no line seen: only the depth moves
            const float light = t.light(gx, y[r]);
            uint16_t base;
            const uint8_t painted = i < g_textures_of.size() ? g_textures_of[i] : NO_TEXTURE;
            if (painted < g_textures.size() && g_textures[painted].sampled) {
                base = lit(sample(g_textures[painted], u.px, r), (std::max)(0.55f, (std::min)(1.4f, light)));
            } else {
                // torn: the same texel down 3 rows or more around this one
                const uint16_t own = snap_plain(i);
                int same = 1;
                for (int k = 1; k <= 2 && r - k >= 0 && snap_plain(i - static_cast<size_t>(k) * g_w) == own; ++k) ++same;
                for (int k = 1; k <= 2 && r + k < g_h && snap_plain(i + static_cast<size_t>(k) * g_w) == own; ++k) ++same;
                if (same >= 3) {
                    const int rs = u.ra - 10 - static_cast<int>((static_cast<unsigned>(r) * 7u + static_cast<unsigned>(u.px) * 3u) % 16u);
                    const int xs = (std::max)(0, (std::min)(g_w - 1, u.px + static_cast<int>((static_cast<unsigned>(r) * 5u + static_cast<unsigned>(u.px)) % 9u) - 4));
                    base = rs >= 0 ? snap_plain(static_cast<size_t>(rs) * g_w + xs) : own;
                } else {
                    // the ridge's light out (the row's brightness against the rows around), and its grain brought to the
                    // rows around's: each channel's step from the mean of the 9 px around it along the row, scaled by `calm`
                    const size_t k = static_cast<size_t>((std::min)(15, r - u.ra)) * g_w + u.px;
                    const float f = 1.0f / ratio[k], q = calm[k];
                    float mr = 0, mg = 0, mb = 0;
                    int mn = 0;
                    for (int x = (std::max)(0, u.px - 4); x <= (std::min)(g_w - 1, u.px + 4); ++x) {
                        const uint16_t c = snap_plain(static_cast<size_t>(r) * g_w + x);
                        mr += c >> 11;
                        mg += (c >> 5) & 63;
                        mb += c & 31;
                        ++mn;
                    }
                    mr /= mn;
                    mg /= mn;
                    mb /= mn;
                    auto ch = [&](float v, float mean, int top) {
                        return static_cast<uint16_t>((std::max)(0L, (std::min)(static_cast<long>(top), std::lround((mean + (v - mean) * q) * f))));
                    };
                    base = static_cast<uint16_t>((ch(static_cast<float>(own >> 11), mr, 31) << 11) | (ch(static_cast<float>((own >> 5) & 63), mg, 63) << 5) |
                                                 ch(static_cast<float>(own & 31), mb, 31));
                }
            }
            if (land) land_paint(u.px, r, i, lit(base, (std::max)(0.55f, (std::min)(1.4f, land_light().light(gx, y[r]) / light))), 1.0f);
            g_pixels[i] = g_shaded.size() > i && g_shaded[i] ? lit(base, BAKED_SHADE) : base;
            touch(u.px, r);
            ++n;
        }
    }
    if (n) upload(0, 0, g_w, g_h);
    return n;
}

// The rows past a map's last row as a picture (pw x ph, its top left corner at left, top on the map's screen;
// `height(px, py)`: its height texel, < 0 none) shows them: each column's rows from the frame up give the ground points
// they show (the point x, y at level z is at the screen row y - z, so a row shows y = its screen row + z), a cell's
// middle between two of them that are at most 16 px apart takes their level there; a middle no row shows - hidden
// behind higher ground, or drawn under the picture's last row - the level of the nearest one shown above it in its
// column, the last GRID row's when none is.
void band_from_picture(const short* grid, int gw, int gh, int pw, int ph, float left, float top, const std::function<int(int, int)>& height,
                       short* out, int rows) {
    std::vector<uint8_t> shown(static_cast<size_t>(rows) * gw, 0);
    const float edge = gh * 8.0f;
    std::vector<std::pair<float, float>> seen;   // (y, z), from the frame up: y going down
    for (int cx = 0; cx < gw; ++cx) {
        const int px = floor_int(cx * 8 + 4.0f - left);
        if (px < 0 || px >= pw) continue;
        seen.clear();
        float last = 1e30f;
        for (int py = ph - 1; py >= 0; --py) {
            const int texel = height(px, py);
            if (texel < 0) continue;
            const float z = (texel - 1026) / 8.0f, y = py + top + z;
            if (y >= last) continue;   // not further back than the row under it: not ground in its own place
            last = y;
            seen.push_back({y, z});
            if (y < edge - 8) break;   // past the last row's middle
        }
        for (int k = 0; k < rows; ++k) {
            const float yk = (gh + k) * 8 + 4.0f;
            for (size_t i = 0; i + 1 < seen.size(); ++i) {
                const float ya = seen[i].first, yb = seen[i + 1].first;
                if (ya < yk || yb > yk) continue;
                if (ya - yb <= 16) {
                    const float z = seen[i].second + (seen[i + 1].second - seen[i].second) * (ya - yk) / (std::max)(1e-3f, ya - yb);
                    out[static_cast<size_t>(k) * gw + cx] = static_cast<short>((std::max)(0L, (std::min)(400L, std::lround(z))));
                    shown[static_cast<size_t>(k) * gw + cx] = 1;
                }
                break;
            }
        }
    }
    for (int cx = 0; cx < gw; ++cx) {
        short above = grid[static_cast<size_t>(gh - 1) * gw + cx];
        for (int k = 0; k < rows; ++k) {
            const size_t i = static_cast<size_t>(k) * gw + cx;
            if (shown[i]) above = out[i];
            else out[i] = above;
        }
    }
}

}  // namespace

void ground_band_given(const short* grid, int gw, int gh, int pw, int ph, float left, float top, const std::function<int(int, int)>& height,
                       short* out, int rows) {
    band_from_picture(grid, gw, gh, pw, ph, left, top, height, out, rows);
}

bool ground_band_given(const std::string& image, float x, float y, const short* grid, int gw, int gh, short* out, int rows) {
    if (!grid || gw <= 0 || gh <= 0) return false;
    if (g_ready && !image.empty() && image == g_image) {   // the picture in memory (what the next save writes)
        band_from_picture(grid, gw, gh, g_w, g_h, g_left, g_top,
                          [](int px, int py) { return static_cast<int>(g_heights[static_cast<size_t>(py) * g_w + px]); }, out, rows);
        return true;
    }
    int w = 0, h = 0;
    std::vector<uint16_t> pixels, heights;
    try {
        if (image.empty() || !read_ground_picture(image, w, h, pixels, heights)) {
            ground_band_unseen(grid, gw, gh, out, rows);
            return false;
        }
    } catch (const std::bad_alloc&) {
        ground_band_unseen(grid, gw, gh, out, rows);
        return false;
    }
    release(pixels);
    band_from_picture(grid, gw, gh, w, h, x - w / 2.0f, y - h / 2.0f,
                      [&](int px, int py) { return static_cast<int>(heights[static_cast<size_t>(py) * w + px]); }, out, rows);
    return true;
}

void ground_seen(const short* grid, int gw, int gh, int pw, int ph, float left, float top,
                 const std::function<void(int px, int py, float y, float z)>& f) {
    if (!grid || gw <= 0 || gh <= 0) return;
    each_seen(Grid{grid, gw, gh}, 0, gw * 8, pw, ph, left, top, [&](int px, int py, int, int, float y, float z) { f(px, py, y, z); });
}

float ground_light_at(const short* grid, int gw, int gh, float x, float y, bool sun) {
    const Grid g{grid, gw, gh};
    const float dx = (g.at(x + 4, y) - g.at(x - 4, y)) / 8, dy = (g.at(x, y + 4) - g.at(x, y - 4)) / 8;
    const float* l = sun ? SUN : OLD_LIGHT;
    const float n = sqrt_float(dx * dx + dy * dy + 1);
    return 0.5f + 0.5f * (std::max)(0.0f, (-dx * l[0] - dy * l[1] + l[2]) / n) / l[2];
}

uint16_t ground_lit(uint16_t colour, float light) { return lit(colour, (std::max)(0.55f, (std::min)(1.4f, light))); }

int ground_depth_check(const short* grid, int gw, int gh, int cx0, int cy0, int cx1, int cy1, int& pixels, float& worst,
                       int& wx, int& wy) {
    pixels = 0;
    worst = 0;
    wx = wy = 0;
    if (!g_ready || !grid) return -1;
    const Grid t{grid, gw, gh};
    int off = 0;
    each_seen(t, (std::max)(0, cx0) * 8, ((std::min)(gw - 1, cx1) + 1) * 8, g_w, g_h, g_left, g_top,
              [&](int px, int py, int x, int r, float y, float z) {
                  if (y < cy0 * 8 || y >= (cy1 + 1) * 8) return;
                  ++pixels;
                  const float d = (g_heights[static_cast<size_t>(py) * g_w + px] - (1026 + 8 * z)) / 8;
                  if (std::fabs(d) <= 1.5f) return;
                  ++off;
                  if (std::fabs(d) > std::fabs(worst)) worst = d, wx = x, wy = r;
              });
    return off;
}

// The depth an older version's relief left standing over the ground (editor_ground.h).
// REPAIR MAP's source (editor_ground.h). A map's picture is a mission's - its image maps\lNN\lNN.vid, or a copy the
// editor saved of it (a map begun on a campaign terrain and painted) whose pixels are the mission's wherever the editor did
// not change them - or one the editor made itself (a new map's meadow or plain ground), which has no relief of its own: the
// editor draws its depth from the GRID. So the evidence is the mission's own picture where the player has it: of the
// pixels compared (every 16th either way where the two pictures overlap on the map), the share whose colour and depth
// are both the mission's, or whose depth is, where the mission's depth texel is not a whole level (a flat ground's
// depth is; a mission's relief's mostly is not, 64 to 86 % of its texels). A copy keeps most of them (the editor relit
// or painted others); a picture of its own shares almost none (ChokePoint's and thecliff's best: 0.6 and 1.2 %).
namespace {
constexpr float SOURCE_SAME = 0.25f, SOURCE_DOUBT = 0.05f;
constexpr int SOURCE_MISSIONS = 40;   // maps\l01 ... (the campaign has 20)
}  // namespace

DepthSource ground_depth_source(const std::function<bool(int, std::vector<short>&, int&, int&, float&, float&)>& mission_map) {
    DepthSource s;
    if (!g_ready) return s;
    // one mission's picture and map read into `out`
    const auto load = [&](int n, std::vector<uint16_t>& pixels, DepthSource& out) -> bool {
        char path[32];
        std::snprintf(path, sizeof path, "maps\\l%02d\\l%02d.vid", n, n);
        if (GetFileAttributesA(path) == INVALID_FILE_ATTRIBUTES) return false;
        std::vector<short> grid;
        int gw = 0, gh = 0, w = 0, h = 0;
        float gx = 0, gy = 0;
        if (!mission_map(n, grid, gw, gh, gx, gy)) return false;
        std::vector<uint16_t> heights;
        try {
            if (!read_ground_picture(path, w, h, pixels, heights)) return false;
        } catch (const std::bad_alloc&) {
            return false;
        }
        out.mission = n;
        out.w = w;
        out.h = h;
        out.left = gx - w / 2.0f;
        out.top = gy - h / 2.0f;
        out.heights.swap(heights);
        out.grid.swap(grid);
        out.gw = gw;
        out.gh = gh;
        return true;
    };
    // the answer for this map and picture size, kept for the session (the pictures are big: read once)
    static std::string kept_image;
    static int kept_w = 0, kept_h = 0, kept_mission = -1;
    static bool kept_doubtful = false;
    static float kept_resemblance = 0;
    std::vector<uint16_t> pixels;
    if (campaign_ground_image(g_image)) {   // the mission's own picture
        const int n = std::atoi(g_image.c_str() + 6);
        if (!load(n, pixels, s)) s.doubtful = true;
        s.resemblance = 1;
        return s;
    }
    if (kept_image == g_image && kept_w == g_w && kept_h == g_h && kept_mission >= 0) {
        if (kept_mission > 0 && !load(kept_mission, pixels, s)) {
            s = DepthSource();
            s.doubtful = true;
            return s;
        }
        s.doubtful = kept_doubtful;
        s.resemblance = kept_resemblance;
        return s;
    }
    DepthSource best, one;
    bool read_any = false;
    for (int n = 1; n <= SOURCE_MISSIONS; ++n) {
        MSG m;
        PeekMessageA(&m, nullptr, 0, 0, PM_NOREMOVE);   // the window stays answering while the pictures are read
        one = DepthSource();
        if (!load(n, pixels, one)) continue;
        read_any = true;
        int seen = 0, same = 0, fine = 0, same_fine = 0;
        for (int py = 0; py < g_h; py += 16)
            for (int px = 0; px < g_w; px += 16) {
                const int mx = round_int(px + g_left - one.left), my = round_int(py + g_top - one.top);
                if (mx < 0 || my < 0 || mx >= one.w || my >= one.h) continue;
                const size_t i = static_cast<size_t>(py) * g_w + px, j = static_cast<size_t>(my) * one.w + mx;
                ++seen;
                if (g_pixels[i] == pixels[j] && g_heights[i] == one.heights[j]) ++same;
                if ((one.heights[j] - 1026) % 8 != 0) {
                    ++fine;
                    if (g_heights[i] == one.heights[j]) ++same_fine;
                }
            }
        one.resemblance = (std::max)(seen ? static_cast<float>(same) / seen : 0.0f, fine ? static_cast<float>(same_fine) / fine : 0.0f);
        if (seen >= 64 && one.resemblance > best.resemblance) std::swap(best, one);
    }
    release(pixels);
    patch::log("edit: repair map: the picture's source - %s (the best mission's picture l%02d: %.1f %% of the compared pixels its own)",
               !read_any ? "no mission's picture could be read" : best.resemblance >= SOURCE_SAME ? "a mission's"
               : best.resemblance >= SOURCE_DOUBT ? "doubtful" : "the editor's own", best.mission, 100.0 * best.resemblance);
    if (!read_any || best.resemblance < SOURCE_SAME) {
        s.resemblance = best.resemblance;
        s.mission = 0;
        s.doubtful = !read_any || best.resemblance >= SOURCE_DOUBT;
        kept_mission = 0;
        kept_doubtful = s.doubtful;
    } else {
        s = std::move(best);
        kept_mission = s.mission;
        kept_doubtful = false;
    }
    kept_image = g_image;
    kept_w = g_w;
    kept_h = g_h;
    kept_resemblance = s.resemblance;
    return s;
}

DepthRepair ground_depth_repair(const std::string& image, float x, float y, const short* grid, int gw, int gh, int map_rows,
                                const std::vector<DepthRail>& rails, const std::function<int(float, float)>& liquid, bool fix,
                                const DepthSource* whole, const LiquidTiles& tiles) {
    DepthRepair d;
    if (!grid) return d;
    if (whole) {   // REPAIR MAP: the whole map, the rows past the last one too, on the picture in memory
        if (!g_ready) return d;
        const DepthSource& s = *whole;
        const Grid t{grid, gw, gh};
        // the source picture's rows of the column walked: the ground point each shows and its offset from the mission's own
        // ground, by the point (the walk gives them front to back: the points' y falling with the row)
        struct Shown {
            float y, offset;
            int row;   // on the map's screen
        };
        std::vector<Shown> source;
        int source_x = -(1 << 30);
        const Grid sg{s.grid.data(), s.gw, s.gh};
        // the mission's offset at the ground point y shown by the map's screen row `row`: the same row's when it shows the
        // same point; else of the rows showing a point within 1 px of it one whose offset is this pixel's `off` (a steep
        // face of a mission's relief shows one point over many rows), else the nearest; NaN: none shows it
        const auto source_at = [&](int sx, float sy, float row, float off) -> float {
            if (sx != source_x) {
                source_x = sx;
                source.clear();
                each_seen(sg, sx, sx + 1, s.w, s.h, s.left, s.top, [&](int mpx, int mpy, int, int mr, float my, float mz) {
                    source.push_back({my, (s.heights[static_cast<size_t>(mpy) * s.w + mpx] - (1026 + 8 * mz)) / 8, mr});
                });
                std::reverse(source.begin(), source.end());
            }
            auto lo = std::lower_bound(source.begin(), source.end(), sy - 1.0f, [](const Shown& a, float v) { return a.y < v; });
            float nearest = std::numeric_limits<float>::quiet_NaN(), gap = 2.0f;
            for (auto it = lo; it != source.end() && it->y <= sy + 1.0f; ++it)
                if (it->row == round_int(row) && std::fabs(it->y - sy) <= 0.5f) return it->offset;
            for (auto it = lo; it != source.end() && it->y <= sy + 1.0f; ++it) {
                if (std::fabs(off - it->offset) <= DEPTH_AGREE) return it->offset;
                if (std::fabs(it->y - sy) < gap) {
                    gap = std::fabs(it->y - sy);
                    nearest = it->offset;
                }
            }
            return nearest;
        };
        int px0 = g_w, py0 = g_h, px1 = -1, py1 = -1;
        LiquidOwner owner(liquid, tiles, t, map_rows);
        each_seen(t, 0, gw * 8, g_w, g_h, g_left, g_top, [&](int px, int py, int gx, int r, float gy, float z) {
            const size_t i = static_cast<size_t>(py) * g_w + px;
            ++d.seen;
            const float level = 1026 + 8 * z, off = (g_heights[i] - level) / 8;
            if (std::fabs(off) <= DEPTH_AGREE) {
                ++d.agree;
                return;
            }
            if (off > 0) ++d.above;
            // a liquid's bed and shore: in the square of a liquid's tile over the point - the one rule Check the track counts
            // by, so the button leaves it 0. Until 2026-12-16 also the pixels a Water tool stroke had gone over (WATER_WET)
            // and those showing a cell lowered under a lake (lake_cell): the eraser takes a square's tile away when no water
            // is left in it, and its lake's shore and bed beside it then lay in a dry square - 128 px up to 10 levels over
            // their ground that REPAIR MAP left and the check counted (the test rig's random series, seed 21)
            if (owner.owns(gx, r)) {
                ++d.by_liquid;
                return;
            }
            if (s.doubtful) {
                ++d.doubtful;
                return;
            }
            // the mission's relief at this ground point: the same offset from its ground is its own; another is put back to
            // it (the level its ground has, with the mission's relief there)
            float to = level;
            if (s.mission) {
                // the mission's own pixel as it was (its depth texel the same): its own, whatever the ground's walk says
                // (past the last row's middle the walk with the rows past it shows other points than the mission's GRID alone)
                const int mx = round_int(px + g_left - s.left), my = round_int(py + g_top - s.top);
                if (mx >= 0 && my >= 0 && mx < s.w && my < s.h && s.heights[static_cast<size_t>(my) * s.w + mx] == g_heights[i]) {
                    ++d.by_source;
                    return;
                }
                const float own = source_at(gx, gy, py + g_top, off);
                if (std::isnan(own)) {
                    ++d.doubtful;
                    return;
                }
                if (std::fabs(off - own) <= DEPTH_AGREE) {
                    ++d.by_source;
                    return;
                }
                to = level + 8 * own;
            }
            if (g_heights[i] > to) ++d.in_squares;
            else ++d.put_under;
            if (!fix) return;
            g_heights[i] = static_cast<uint16_t>((std::max)(0L, (std::min)(65535L, std::lround(to))));
            px0 = (std::min)(px0, px);
            py0 = (std::min)(py0, py);
            px1 = (std::max)(px1, px);
            py1 = (std::max)(py1, py);
        });
        if (fix && px1 >= px0) {
            touch(px0, py0);
            touch(px1, py1);
            upload(px0, py0, px1 + 1, py1 + 1);
            // the rows between the GRID's last row and the first past it whose depth it put right: their colours too, on
            // the editor's own ground (a mission's picture keeps its own)
            if (!s.mission && !s.doubtful && map_rows > 0) border_colours(t, t, map_rows * 8.0f, 0, gw - 1);
        }
        return d;
    }
    // Weighed and put down against the GRID's own rows alone (`map_rows`), as before the rows past it were ground of their
    // own: the walk from the last row gives every pixel that shows a point of the GRID the same point as the walk from past
    // the rows (it covers no row the rows in front of it cover), and the squares are weighed as then. A pixel that shows
    // the rows past the GRID (`past`) is left: a picture an older version drew there shows them as it drew them, and with
    // them in the walk a load put down more than it did before (ChokePoint, only opened: 3,837 px against 0 before the
    // rows, 3,275 of them under rails beside its lake; 2026-12-16). So the load puts down no pixel it did not before.
    const int own = (std::max)(1, (std::min)(gh, map_rows));
    const Grid t{grid, gw, own};
    // not fixing: the picture of the file (or the one in memory) only read; fixing: the one in memory
    std::vector<uint16_t> pixels, heights;
    const std::vector<uint16_t>* hs = &g_heights;
    int w = g_w, h = g_h;
    float left = g_left, top = g_top;
    if (!g_ready) {
        if (fix || !read_ground_picture(image, w, h, pixels, heights)) return d;
        release(pixels);
        hs = &heights;
        left = x - w / 2.0f;
        top = y - h / 2.0f;
    }
    // the pixels that show a point past the GRID's last row's middle: past it the ground goes over to the rows past the
    // GRID, which the GRID alone (its last row going on) does not have - every other pixel shows the same point both ways
    // (ChokePoint, thecliff: 0 of 3,009,332 and 4,073,754 px otherwise, in a model of the walk in Python)
    std::vector<bool> past;
    if (gh > own) {
        past.assign(static_cast<size_t>(w) * h, false);
        each_seen(Grid{grid, gw, gh}, 0, gw * 8, w, h, left, top, [&](int px, int py, int, int, float gy, float) {
            if (gy > own * 8.0f - 4) past[static_cast<size_t>(py) * w + px] = true;
        });
    }
    // the rails' footprints: within 15 px of each rail's line as the screen shows it, 7 px up (its
    // sleepers) - one bit a pixel
    std::vector<bool> foot(static_cast<size_t>(w) * h, false);
    constexpr float R = 15;
    for (const DepthRail& r : rails)
        for (int k = 0; k <= 64; ++k) {
            const int seg = k < 32 ? 0 : 1;
            const float f = (k - 32 * seg) / 32.0f;
            const float sx = r.x[seg] + (r.x[seg + 1] - r.x[seg]) * f, sy = r.y[seg] + (r.y[seg + 1] - r.y[seg]) * f;
            const float lv = r.level[seg] + (r.level[seg + 1] - r.level[seg]) * f;
            const float cx = sx - left, cy = sy - lv - 7 - top;
            for (int py = static_cast<int>(std::floor(cy - R)); py <= static_cast<int>(std::ceil(cy + R)); ++py)
                for (int px = static_cast<int>(std::floor(cx - R)); px <= static_cast<int>(std::ceil(cx + R)); ++px)
                    if (px >= 0 && py >= 0 && px < w && py < h && (px + 0.5f - cx) * (px + 0.5f - cx) + (py + 0.5f - cy) * (py + 0.5f - cy) <= R * R)
                        foot[static_cast<size_t>(py) * w + px] = true;
        }
    // the 128 px squares of the picture: how well each agrees with its ground
    const int sw = (w + 127) / 128, sh = (h + 127) / 128;
    std::vector<int> seen(static_cast<size_t>(sw) * sh, 0), agree(seen.size(), 0), above(seen.size(), 0);
    each_seen(t, 0, gw * 8, w, h, left, top, [&](int px, int py, int, int, float, float z) {
        const size_t q = static_cast<size_t>(py / 128) * sw + px / 128;
        const float over = ((*hs)[static_cast<size_t>(py) * w + px] - (1026 + 8 * z)) / 8;
        ++seen[q];
        if (std::fabs(over) <= DEPTH_AGREE) ++agree[q];
        if (over > DEPTH_AGREE) ++above[q];
    });
    std::vector<uint8_t> good(seen.size(), 0);
    for (size_t q = 0; q < seen.size(); ++q) {
        d.seen += seen[q];
        d.agree += agree[q];
        d.above += above[q];
        good[q] = seen[q] && agree[q] >= seen[q] * 0.95;
        if (!above[q]) continue;
        if (good[q]) ++d.squares;
        else ++d.left_squares;
    }
    std::vector<bool> rail_hit(rails.size(), false);
    // the rails the picture hid, before: the engine draws a rail at one depth, and it goes behind ground whose
    // picture stands more than about 4 levels over its line (measured in the test rig, SHEN-KA-DOO)
    for (size_t n = 0; n < rails.size(); ++n) {
        const DepthRail& r = rails[n];
        for (int k = 0; k <= 8 && !rail_hit[n]; ++k) {
            const int seg = k < 4 ? 0 : 1;
            const float f = (k - 4 * seg) / 4.0f;
            const float sx = r.x[seg] + (r.x[seg + 1] - r.x[seg]) * f, sy = r.y[seg] + (r.y[seg + 1] - r.y[seg]) * f;
            const float lv = r.level[seg] + (r.level[seg + 1] - r.level[seg]) * f;
            for (int dy = -10; dy <= -4 && !rail_hit[n]; dy += 3) {
                const int px = static_cast<int>(std::floor(sx - left)), py = static_cast<int>(std::floor(sy - lv + dy - top));
                if (px >= 0 && py >= 0 && px < w && py < h && ((*hs)[static_cast<size_t>(py) * w + px] - 1026) / 8.0f - lv > 3.5f)
                    rail_hit[n] = true;
            }
        }
        if (rail_hit[n]) ++d.rails_over;
    }
    int px0 = w, py0 = h, px1 = -1, py1 = -1;
    // the bed and banks of a water changed in the editor (moved, its level, copied, a RECTANGLE: its tiles marked, `tiles`
    // gives those only): its own picture, drawn by the Water tool and carried with it, in a square of its that is not
    // buried. A water moved off the grid has its banks in squares that agree with the ground around, and the load put them
    // down - 579 px of a lake moved by 50, 30 px, saved and loaded, "an older version's levelling" and the map changed
    // (the test rig, 2026-12-17). A water no tool changed is left to the rules above, as before (no older map has one).
    LiquidOwner changed(nullptr, tiles, Grid{grid, gw, gh}, own);
    each_seen(t, 0, gw * 8, w, h, left, top, [&](int px, int py, int gx, int r, float, float z) {
        const size_t i = static_cast<size_t>(py) * w + px, q = static_cast<size_t>(py / 128) * sw + px / 128;
        if (!past.empty() && past[i]) return;   // it shows the rows past the GRID: left
        const float level = 1026 + 8 * z, over = ((*hs)[i] - level) / 8;
        const bool rail = foot[i] && over > 0.5f;
        if (over <= DEPTH_AGREE && !rail) return;
        if (!good[q] && !rail) {
            ++d.left;
            return;
        }
        if (!rail && tiles && changed.owns(gx, r)) {
            ++d.by_changed_water;
            return;
        }
        // a liquid over this point: the pixel stays over its surface (the liquid shows where the picture
        // is below it)
        float to = level;
        const int l = liquid ? liquid(static_cast<float>(gx), static_cast<float>(r)) : -1;
        if (l >= 0 && to < 1026 + 8 * (l + 1)) {
            to = static_cast<float>(1026 + 8 * (l + 1));
            ++d.by_liquid;
            if ((*hs)[i] <= to) return;
        }
        if (rail) ++d.under_rails;
        else ++d.in_squares;
        if (!fix) return;
        g_heights[i] = static_cast<uint16_t>(std::lround(std::floor(to)));
        px0 = (std::min)(px0, px);
        py0 = (std::min)(py0, py);
        px1 = (std::max)(px1, px);
        py1 = (std::max)(py1, py);
    });
    if (fix && px1 >= px0) {
        touch(px0, py0);
        touch(px1, py1);
        upload(px0, py0, px1 + 1, py1 + 1);
    }
    return d;
}

int ground_test_damage(const std::string& kind, const short* grid, int gw, int gh, int map_rows) {
    if (!g_ready || !grid) return -1;
    char what[16] = {};
    float a[5] = {};
    if (sscanf_s(kind.c_str(), "%15s %f %f %f %f %f", what, static_cast<unsigned>(sizeof what), &a[0], &a[1], &a[2], &a[3], &a[4]) < 2) return -1;
    const std::string k = what;
    int n = 0, px0 = g_w, py0 = g_h, px1 = -1, py1 = -1;
    const auto shift = [&](int px, int py, float dz) {
        if (px < 0 || py < 0 || px >= g_w || py >= g_h) return;
        const size_t i = static_cast<size_t>(py) * g_w + px;
        g_heights[i] = static_cast<uint16_t>((std::max)(0L, (std::min)(65535L, std::lround(g_heights[i] + 8 * dz))));
        ++n;
        px0 = (std::min)(px0, px);
        py0 = (std::min)(py0, py);
        px1 = (std::max)(px1, px);
        py1 = (std::max)(py1, py);
    };
    if (k == "blob") {
        const float cx = a[0] - g_left, cy = a[1] - g_top, r = a[2];
        for (int py = floor_int(cy - r); py <= ceil_int(cy + r); ++py)
            for (int px = floor_int(cx - r); px <= ceil_int(cx + r); ++px)
                if ((px + 0.5f - cx) * (px + 0.5f - cx) + (py + 0.5f - cy) * (py + 0.5f - cy) < r * r) shift(px, py, a[3]);
    } else if (k == "streaks") {
        const int count = (std::max)(1, static_cast<int>(a[2]));
        std::vector<int> columns;
        for (int c = 0; c < count; ++c) columns.push_back(round_int(a[0] + (a[1] - a[0]) * (count > 1 ? c / (count - 1.0f) : 0.0f)));
        for (int x : columns)
            each_seen(Grid{grid, gw, gh}, x, x + 1, g_w, g_h, g_left, g_top, [&](int px, int py, int, int, float y, float) {
                if (y >= map_rows * 8.0f) shift(px, py, a[3]);
            });
    } else if (k == "pixels") {
        uint32_t seed = static_cast<uint32_t>(a[1]) * 2654435761u + 1;
        for (int c = 0; c < static_cast<int>(a[0]); ++c) {
            seed = seed * 1664525u + 1013904223u;
            const int px = static_cast<int>((seed >> 8) % static_cast<uint32_t>(g_w));
            seed = seed * 1664525u + 1013904223u;
            const int py = static_cast<int>((seed >> 8) % static_cast<uint32_t>(g_h));
            shift(px, py, (seed & 1) ? a[2] : -a[2]);
        }
    } else if (k == "square") {
        const int sx = floor_int((a[0] - g_left) / 128) * 128, sy = floor_int((a[1] - g_top) / 128) * 128;
        for (int py = sy; py < sy + 128; ++py)
            for (int px = sx; px < sx + 128; ++px) shift(px, py, a[2]);
    } else {
        return -1;
    }
    if (px1 >= px0) {
        touch(px0, py0);
        touch(px1, py1);
        upload(px0, py0, px1 + 1, py1 + 1);
    }
    return n;
}

DepthRepair ground_rails_put_down(const short* grid, int gw, int gh, const std::vector<DepthRail>& rails,
                                  const std::function<int(float, float)>& liquid) {
    DepthRepair d;
    if (!grid || !g_ready || rails.empty()) return d;
    const Grid t{grid, gw, gh};
    // the rails' footprints as ground_depth_repair draws them (15 px round each line, 7 px up), in their box only
    constexpr float R = 15;
    float l = 1e9f, tp = 1e9f, r = -1e9f, b = -1e9f;
    for (const DepthRail& rl : rails)
        for (int k = 0; k < 3; ++k) {
            l = (std::min)(l, rl.x[k] - g_left - R - 1);
            r = (std::max)(r, rl.x[k] - g_left + R + 1);
            tp = (std::min)(tp, rl.y[k] - rl.level[k] - 7 - g_top - R - 1);
            b = (std::max)(b, rl.y[k] - rl.level[k] - 7 - g_top + R + 1);
        }
    const int bx0 = (std::max)(0, static_cast<int>(std::floor(l))), by0 = (std::max)(0, static_cast<int>(std::floor(tp)));
    const int bx1 = (std::min)(g_w - 1, static_cast<int>(std::ceil(r))), by1 = (std::min)(g_h - 1, static_cast<int>(std::ceil(b)));
    if (bx1 < bx0 || by1 < by0) return d;
    const int bw = bx1 - bx0 + 1, bh = by1 - by0 + 1;
    std::vector<bool> foot(static_cast<size_t>(bw) * bh, false);
    for (size_t n = 0; n < rails.size(); ++n) {
        const DepthRail& rl = rails[n];
        bool hidden = false;
        for (int k = 0; k <= 64; ++k) {
            const int seg = k < 32 ? 0 : 1;
            const float f = (k - 32 * seg) / 32.0f;
            const float sx = rl.x[seg] + (rl.x[seg + 1] - rl.x[seg]) * f, sy = rl.y[seg] + (rl.y[seg + 1] - rl.y[seg]) * f;
            const float lv = rl.level[seg] + (rl.level[seg + 1] - rl.level[seg]) * f;
            const float cx = sx - g_left, cy = sy - lv - 7 - g_top;
            for (int py = static_cast<int>(std::floor(cy - R)); py <= static_cast<int>(std::ceil(cy + R)); ++py)
                for (int px = static_cast<int>(std::floor(cx - R)); px <= static_cast<int>(std::ceil(cx + R)); ++px)
                    if (px >= bx0 && py >= by0 && px <= bx1 && py <= by1 &&
                        (px + 0.5f - cx) * (px + 0.5f - cx) + (py + 0.5f - cy) * (py + 0.5f - cy) <= R * R)
                        foot[static_cast<size_t>(py - by0) * bw + px - bx0] = true;
            // hidden before: the picture more than about 4 levels over the line just above it (as ground_depth_repair)
            if (k % 8 == 0)
                for (int dy = -10; dy <= -4 && !hidden; dy += 3) {
                    const int px = static_cast<int>(std::floor(sx - g_left)), py = static_cast<int>(std::floor(sy - lv + dy - g_top));
                    if (px >= 0 && py >= 0 && px < g_w && py < g_h && (g_heights[static_cast<size_t>(py) * g_w + px] - 1026) / 8.0f - lv > 3.5f)
                        hidden = true;
                }
        }
        if (hidden) ++d.rails_over;
    }
    int px0 = g_w, py0 = g_h, px1 = -1, py1 = -1;
    each_seen(t, static_cast<int>(std::floor(bx0 + g_left)), static_cast<int>(std::ceil(bx1 + g_left)) + 1, g_w, g_h, g_left, g_top,
              [&](int px, int py, int gx, int row, float, float z) {
                  if (px < bx0 || px > bx1 || py < by0 || py > by1 || !foot[static_cast<size_t>(py - by0) * bw + px - bx0]) return;
                  const size_t i = static_cast<size_t>(py) * g_w + px;
                  float to = 1026 + 8 * z;
                  if ((g_heights[i] - to) / 8 <= 0.5f) return;
                  const int lq = liquid ? liquid(static_cast<float>(gx), static_cast<float>(row)) : -1;
                  if (lq >= 0 && to < 1026 + 8 * (lq + 1)) {
                      to = static_cast<float>(1026 + 8 * (lq + 1));
                      ++d.by_liquid;
                      if (g_heights[i] <= to) return;
                  }
                  ++d.under_rails;
                  g_heights[i] = static_cast<uint16_t>(std::lround(std::floor(to)));
                  px0 = (std::min)(px0, px);
                  py0 = (std::min)(py0, py);
                  px1 = (std::max)(px1, px);
                  py1 = (std::max)(py1, py);
              });
    if (px1 >= px0) {
        touch(px0, py0);
        touch(px1, py1);
        upload(px0, py0, px1 + 1, py1 + 1);
    }
    return d;
}

DepthTruth ground_depth_true(const short* grid, int gw, int gh, int cx0, int cy0, int cx1, int cy1, float x, float y, float radius,
                             bool fix, const std::function<int(float, float)>& liquid, float square_agree,
                             const std::function<bool(int, int)>& cell, const LiquidTiles& tiles) {
    DepthTruth d;
    if (!g_ready || !grid) return d;
    cx0 = (std::max)(0, cx0);
    cy0 = (std::max)(0, cy0);
    cx1 = (std::min)(gw - 1, cx1);
    cy1 = (std::min)(gh - 1, cy1);
    if (cx1 < cx0 || cy1 < cy0) return d;
    const Grid t{grid, gw, gh};
    const auto inside = [&](int gx, int r, float gy) {
        return gy >= cy0 * 8 && gy < (cy1 + 1) * 8 &&
               (radius <= 0 || (gx + 0.5f - x) * (gx + 0.5f - x) + (r + 0.5f - y) * (r + 0.5f - y) <= radius * radius) &&
               (!cell || cell(gx / 8, floor_int(gy / 8)));
    };
    // the picture's 128 px squares that agree with their ground (square_agree), as the load's repair weighs them
    const int sw = (g_w + 127) / 128, sh = (g_h + 127) / 128;
    std::vector<uint8_t> good;
    if (square_agree > 0) {
        std::vector<int> seen(static_cast<size_t>(sw) * sh, 0), agree(seen.size(), 0);
        each_seen(t, cx0 * 8, (cx1 + 1) * 8, g_w, g_h, g_left, g_top, [&](int px, int py, int gx, int r, float gy, float z) {
            if (!inside(gx, r, gy)) return;
            const size_t q = static_cast<size_t>(py / 128) * sw + px / 128;
            ++seen[q];
            if (std::fabs((g_heights[static_cast<size_t>(py) * g_w + px] - (1026 + 8 * z)) / 8) <= DEPTH_AGREE) ++agree[q];
        });
        good.assign(seen.size(), 0);
        for (size_t q = 0; q < seen.size(); ++q) good[q] = seen[q] && agree[q] >= seen[q] * square_agree;
    }
    int px0 = g_w, py0 = g_h, px1 = -1, py1 = -1;
    LiquidOwner owner(liquid, tiles, t, gh > past_rows::ROWS ? gh - past_rows::ROWS : gh);   // (gh: the GRID's rows and the ones past it)
    each_seen(t, cx0 * 8, (cx1 + 1) * 8, g_w, g_h, g_left, g_top, [&](int px, int py, int gx, int r, float gy, float z) {
        if (!inside(gx, r, gy)) return;
        ++d.seen;
        const size_t i = static_cast<size_t>(py) * g_w + px;
        const float level = 1026 + 8 * z, off = (g_heights[i] - level) / 8;
        if (std::fabs(off) <= DEPTH_AGREE) return;
        if (!good.empty() && !good[static_cast<size_t>(py / 128) * sw + px / 128]) {   // relief of the picture's own
            ++d.by_square;
            return;
        }
        if (owner.owns(gx, r)) {   // a lake's shore as the Water tool draws it (by its level)
            ++d.by_liquid;
            return;
        }
        ++(off > 0 ? d.over : d.under);
        if (std::fabs(off) > std::fabs(d.worst)) {
            d.worst = off;
            d.x = gx;
            d.y = r;
        }
        if (!fix) return;
        g_heights[i] = static_cast<uint16_t>((std::max)(0L, (std::min)(65535L, std::lround(level))));
        px0 = (std::min)(px0, px);
        py0 = (std::min)(py0, py);
        px1 = (std::max)(px1, px);
        py1 = (std::max)(py1, py);
    });
    if (fix && px1 >= px0) {
        touch(px0, py0);
        touch(px1, py1);
        upload(px0, py0, px1 + 1, py1 + 1);
    }
    return d;
}

// The same rule as ground_depth_true's count (keep them alike): the whole map, a liquid's tile squares and the squares
// agreeing under `square_agree` left; on the file's picture when the picture is not in memory (a load: the tools have not
// read it), read and given back here - the load's repair reads it so too (ground_depth_repair).
DepthTruth ground_depth_count(const std::string& image, float x, float y, const short* grid, int gw, int gh,
                              const std::function<int(float, float)>& liquid, float square_agree, const LiquidTiles& tiles) {
    if (g_ready) return ground_depth_true(grid, gw, gh, 0, 0, gw - 1, gh - 1, 0, 0, 0, false, liquid, square_agree, nullptr, tiles);
    DepthTruth d;
    if (!grid || gw <= 0 || gh <= 0) return d;
    int w = 0, h = 0;
    std::vector<uint16_t> pixels, heights;
    try {
        if (!read_ground_picture(image, w, h, pixels, heights)) return d;
    } catch (const std::bad_alloc&) {
        return d;
    }
    release(pixels);
    const float left = x - w / 2.0f, top = y - h / 2.0f;
    const Grid t{grid, gw, gh};
    const auto inside = [&](float gy) { return gy >= 0 && gy < gh * 8; };
    const int sw = (w + 127) / 128, sh = (h + 127) / 128;
    std::vector<uint8_t> good;
    if (square_agree > 0) {
        std::vector<int> seen(static_cast<size_t>(sw) * sh, 0), agree(seen.size(), 0);
        each_seen(t, 0, gw * 8, w, h, left, top, [&](int px, int py, int, int, float gy, float z) {
            if (!inside(gy)) return;
            const size_t q = static_cast<size_t>(py / 128) * sw + px / 128;
            ++seen[q];
            if (std::fabs((heights[static_cast<size_t>(py) * w + px] - (1026 + 8 * z)) / 8) <= DEPTH_AGREE) ++agree[q];
        });
        good.assign(seen.size(), 0);
        for (size_t q = 0; q < seen.size(); ++q) good[q] = seen[q] && agree[q] >= seen[q] * square_agree;
    }
    LiquidOwner owner(liquid, tiles, t, gh > past_rows::ROWS ? gh - past_rows::ROWS : gh);
    each_seen(t, 0, gw * 8, w, h, left, top, [&](int px, int py, int gx, int r, float gy, float z) {
        if (!inside(gy)) return;
        ++d.seen;
        const float off = (heights[static_cast<size_t>(py) * w + px] - (1026 + 8 * z)) / 8;
        if (std::fabs(off) <= DEPTH_AGREE) return;
        if (!good.empty() && !good[static_cast<size_t>(py / 128) * sw + px / 128]) {
            ++d.by_square;
            return;
        }
        if (owner.owns(gx, r)) {
            ++d.by_liquid;
            return;
        }
        ++(off > 0 ? d.over : d.under);
        if (std::fabs(off) > std::fabs(d.worst)) {
            d.worst = off;
            d.x = gx;
            d.y = r;
        }
    });
    return d;
}

std::vector<bool> ground_stroke_touched() {
    std::vector<bool> out;
    if (!g_ready || g_stroke_heights.size() != g_heights.size()) return out;
    out.resize(g_heights.size());
    for (size_t i = 0; i < g_heights.size(); ++i) out[i] = g_stroke_heights[i] != g_heights[i];
    return out;
}

int ground_depth_follow_stroke(const short* grid, int gw, int gh, int cx0, int cx1, const std::function<bool(size_t)>& own_pixel,
                               const std::function<bool(int, int)>& changed, const std::function<int(float, float)>& liquid,
                               const std::function<bool(uint8_t)>& bed, bool terrain, int& up,
                               const std::function<bool(float, float)>& gone, const std::function<bool(float, float)>& gone_ground) {
    up = 0;
    if (!g_ready || !grid) return 0;
    cx0 = (std::max)(0, cx0);
    cx1 = (std::min)(gw - 1, cx1);
    if (cx1 < cx0) return 0;
    const Grid t{grid, gw, gh};
    // the picture's 128 px squares agreeing with their ground (a campaign terrain's own relief: under 90 %)
    const int sw = (g_w + 127) / 128, sh = (g_h + 127) / 128;
    std::vector<int> seen(static_cast<size_t>(sw) * sh, 0), agree(seen.size(), 0);
    each_seen(t, cx0 * 8, (cx1 + 1) * 8, g_w, g_h, g_left, g_top, [&](int px, int py, int, int, float, float z) {
        const size_t q = static_cast<size_t>(py / 128) * sw + px / 128;
        ++seen[q];
        if (std::fabs((g_heights[static_cast<size_t>(py) * g_w + px] - (1026 + 8 * z)) / 8) <= DEPTH_AGREE) ++agree[q];
    });
    int n = 0, px0 = g_w, py0 = g_h, px1 = -1, py1 = -1;
    each_seen(t, cx0 * 8, (cx1 + 1) * 8, g_w, g_h, g_left, g_top, [&](int px, int py, int gx, int r, float gy, float z) {
        const size_t i = static_cast<size_t>(py) * g_w + px;
        const float level = 1026 + 8 * z, off = (g_heights[i] - level) / 8;
        if (std::fabs(off) <= DEPTH_AGREE) return;
        // the stroke changed its depth, or took the liquid's tile over it (`gone`)
        const bool own = (own_pixel && own_pixel(i)) || (gone && gone(static_cast<float>(gx), static_cast<float>(r))) ||
                         (gone_ground && gone_ground(gx + 0.5f, gy));
        bool mine = own;
        const int ax = floor_int(gx / 8.0f - 0.5f), ay = floor_int(gy / 8 - 0.5f);
        for (int k = 0; k < 4 && !mine; ++k) mine = changed(ax + (k & 1), ay + (k >> 1));
        if (!mine) return;
        const size_t q = static_cast<size_t>(py / 128) * sw + px / 128;
        if (terrain && !own && agree[q] < seen[q] * 0.9) return;   // a terrain's own relief the stroke did not touch
        const uint16_t to = static_cast<uint16_t>((std::max)(0L, (std::min)(65535L, std::lround(level))));
        // under a liquid's tile the picture stays as it is: the hollow the brush dug in it is the water's shape at any level.
        // Until 2026-12-17 a pixel there followed the cells when both stood on one side of the level at the time - the
        // cells' hollow shows 20-25 px lower on the screen than the brush's (lowered ground shows lower), so the two shapes
        // were mixed pixel by pixel for that level alone: a shelf of the cells' beside a ridge of the picture, which a level
        // raised later showed as thin hooks at a lake's ends, lava at another level as a strip apart along its upper edge,
        // and a lake moved away as a hard line across its hollow (the test rig's round d8, and an offline model of the band).
        // Dry pixels follow the cells, as before.
        const int l = liquid ? liquid(static_cast<float>(gx), static_cast<float>(r)) : -1;
        if (l >= 0) return;
        if (to > g_heights[i]) {
            ++up;
            // outside every tile: a liquid's bed painted there goes with it (a rim of bed on dry ground otherwise)
            if (l < 0 && bed && i < g_textures_of.size() && bed(g_textures_of[i])) {
                g_pixels[i] = land_at_original(px, py, i);
                g_textures_of[i] = NO_TEXTURE;
                if (g_shaded.size() > i) g_shaded[i] = 0;
            }
        }
        g_heights[i] = to;
        // the original made this session (the land the eraser gave back) is this ground too, or a later stroke, Shift or Run
        // the level would part them again
        if (g_original_made.size() == g_heights.size() && g_original_made[i]) g_original_heights[i] = to;
        ++n;
        px0 = (std::min)(px0, px);
        py0 = (std::min)(py0, py);
        px1 = (std::max)(px1, px);
        py1 = (std::max)(py1, py);
    });
    if (n) {
        touch(px0, py0);
        touch(px1, py1);
        upload(px0, py0, px1 + 1, py1 + 1);
    }
    return n;
}

double ground_clock() {
    static LARGE_INTEGER frequency = {};
    if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart * 1000.0 / frequency.QuadPart;
}

GroundTimes ground_times(bool reset) {
    const GroundTimes t = g_times;
    if (reset) g_times = GroundTimes();
    return t;
}

bool ground_save_needed() { return g_ready && g_painted; }

std::string ground_save_image(const std::string& map) {
    // <folder>\<name>.vid next to the map - never over a campaign ground of the player's game
    std::string image = map.substr(0, map.find_last_of('.'));
    const size_t slash = image.find_last_of('\\');
    const std::string name = slash == std::string::npos ? image : image.substr(slash + 1);
    if (mission_folder(name)) image += "_painted";
    return image + ".vid";
}

bool ground_write(const std::string& file) {
    memory_test_point("save");
    return g_ready && write_ground_picture(file, g_w, g_h, g_pixels, g_heights, g_light_lit ? GROUND_SPEED_LIT : GROUND_SPEED);
}

// ---- the ground under the lakes (editor_edit.cpp "the ground under the lakes, kept next to the map") ----

uint64_t ground_hash() {
    if (!g_ready) return 0;
    if (g_read_hash && !g_painted) return g_read_hash;   // the picture on disk is the one read
    uint64_t h = 1469598103934665603ULL;   // FNV-1a, a 16-bit value at a time
    auto add = [&](uint32_t v) {
        h ^= v;
        h *= 1099511628211ULL;
    };
    add(static_cast<uint32_t>(g_w));
    add(static_cast<uint32_t>(g_h));
    for (uint16_t v : g_pixels) add(v);
    for (uint16_t v : g_heights) add(v);
    return h;
}

void ground_frame(int& w, int& h, float& left, float& top) {
    w = g_ready ? g_w : 0;
    h = g_ready ? g_h : 0;
    left = g_left;
    top = g_top;
}

LakeGround ground_lake_pixels(const std::function<bool(int, int)>& in_lake) {
    LakeGround g;
    if (!g_ready || g_original_heights.size() != g_heights.size()) return g;
    const bool flags = g_water_lowered.size() == g_heights.size();
    for (int py = 0; py < g_h; ++py)
        for (int px = 0; px < g_w; ++px) {
            const size_t i = static_cast<size_t>(py) * g_w + px;
            // only where water lies (WATER_WET: a stroke of the Water tool went over it, or <map>.lakes told about it):
            // until 2026-12-16 every pixel of a liquid's square whose original differed from the picture, so ground the
            // session had shaped with Ground height beside a lake was written with the picture as that session read it
            // - flat ground under a hill -, and after the load the eraser's stroke put such pixels to that depth (the
            // test rig, a lake on shaped ground saved, loaded and taken away: 4,031 px up to 15.7 levels over their
            // ground; in a model of the eraser 466 px over in the middle of the map, without Map size)
            if (flags && !(g_water_lowered[i] & WATER_WET)) continue;
            // the pixel before the water, kept where the session had changed it first (g_dry), else the original
            const bool kept = flags && (g_water_lowered[i] & WATER_KEPT) && g_dry.count(static_cast<uint32_t>(i));
            const Dry dry = kept ? g_dry.at(static_cast<uint32_t>(i)) : Dry{};
            const uint16_t height = kept ? dry.height : g_original_heights[i];
            if (height == g_heights[i] && (kept ? dry.colour : g_original_pixels[i]) == g_pixels[i]) continue;
            if (!in_lake(px, py)) continue;
            g.index.push_back(static_cast<uint32_t>(i));
            g.height.push_back(height);
            // the colour the eraser gives back there (the land of the point it shows at its original depth: Paint's
            // strokes of the session in it), not the picture as read
            g.colour.push_back(kept ? dry.colour : land_at_original(px, py, i));
        }
    return g;
}

int ground_lake_take(const LakeGround& g, const std::vector<LakeCell>& cells) {
    if (!g_ready || g.index.size() != g.height.size() || g.index.size() != g.colour.size()) return 0;
    const bool land = land_on();
    int n = 0;
    for (size_t k = 0; k < g.index.size(); ++k) {
        const size_t i = g.index[k];
        if (i >= g_heights.size()) continue;
        g_original_heights[i] = g.height[k];
        g_original_pixels[i] = g.colour[k];
        if (land) g_land[i] = g.colour[k];   // the land under the lake: the ground's own colours, as before it
        if (g_water_lowered.size() == g_heights.size()) g_water_lowered[i] = WATER_LOWERED | WATER_WET;   // its original is the ground
        ++n;
    }
    if (land)   // the GRID the land is kept for and the light it and the picture carry: the ground before the lake
        for (const LakeCell& c : cells) {
            if (c.cx < 0 || c.cy < 0 || c.cx >= g_land_gw || c.cy >= g_land_gh) continue;
            const size_t j = static_cast<size_t>(c.cy) * g_land_gw + c.cx;
            g_land_grid[j] = g_land_light[j] = g_shade[j] = c.level;
        }
    return n;
}

// ---- the ground from pictures (editor-ground.md "Import and export of the ground", changes.md 506) ----
//
// An import is one stroke over the whole picture: the patch keeps the picture, its depth, the textures painted and the
// baked shadows before and after (ground_stroke_end), every square of the land (kept here at the start) and the light's
// cells; what else the import changes for the whole picture - the GRID the land is laid out for and its light, the Water
// tool's bits and the pixels kept from under its waters - goes in `whole` (ImportState), given back by ground_apply.
namespace {
struct ImportState {
    std::vector<short> land_grid_before, land_grid_after, land_light_before, land_light_after;
    std::vector<uint8_t> water_before, made_before;   // empty: all 0
    std::unordered_map<uint32_t, Dry> dry_before;
    bool lit_before = true;
};
std::shared_ptr<ImportState> g_import;   // the stroke's (ground_import), taken by ground_stroke_end's caller below

bool any_set(const std::vector<uint8_t>& v) {
    for (uint8_t b : v)
        if (b) return true;
    return false;
}

uint16_t blend_alpha(uint16_t under, uint16_t over, uint8_t a) {
    if (a == 255) return over;
    if (a == 0) return under;
    return blend(under, over, a / 255.0f);
}
}  // namespace

bool ground_picture_size(int& w, int& h, float& left, float& top) {
    if (!g_ready) return false;
    w = g_w;
    h = g_h;
    left = g_left;
    top = g_top;
    return true;
}

bool ground_import(const short* grid, int gw, int gh, const GroundImportColour& colour, int& unreached, std::string& why) {
    unreached = 0;
    g_import.reset();
    if (!g_ready || !g_stroke) {
        why = "the picture is not read";
        return false;
    }
    if (!grid || gw <= 0 || gh <= 0 || !colour.pixels || colour.pixels->size() != g_pixels.size()) {
        why = "the colour picture is not the picture's size";
        return false;
    }
    const std::vector<uint16_t>& in = *colour.pixels;
    const bool alpha = colour.alpha && colour.alpha->size() == in.size();
    const size_t n = g_pixels.size();
    const bool land = land_on(gw, gh);
    auto state = std::make_shared<ImportState>();
    std::vector<uint16_t> new_land;
    std::vector<short> new_grid, new_light, new_shade;   // the land's GRID, its light and g_shade after: swapped in below
    std::vector<uint8_t> reached;
    // everything the import needs is allocated here: after the first pixel changed nothing allocates (each_seen, the
    // colours, touch, upload and import_peak_mark only compute), so no exception leaves the picture half imported
    try {
        memory_test_point("import");
        reached.assign(n, 0);
        if (land) {
            new_land.assign(n, 0);
            for (size_t t = 0; t < g_land_kept.size(); ++t) {   // every square of the land, before
                int x0, y0, w, h;
                land_tile_rect(static_cast<int>(t), x0, y0, w, h);
                land_keep(static_cast<size_t>(y0) * g_w + x0);
            }
            state->land_grid_before = g_land_grid;
            state->land_light_before = g_land_light;
            state->land_grid_after.assign(grid, grid + static_cast<size_t>(gw) * gh);
            state->land_light_after = state->land_grid_after;
            new_grid = state->land_grid_after;
            new_light = state->land_light_after;
            new_shade = state->land_grid_after;   // the light the picture carries now
        }
        if (any_set(g_water_lowered)) state->water_before = g_water_lowered;
        if (any_set(g_original_made)) state->made_before = g_original_made;
        state->dry_before = g_dry;
    } catch (const std::bad_alloc&) {
        why = ui_text("GroundImportOutOfMemory", "not enough memory to import the ground - nothing changed");
        return false;
    }
    state->lit_before = g_light_lit;
    const Grid ground{grid, gw, gh};
    // the colour before, where a PNG's pixel is transparent: AS SEEN the picture's pixel; FROM ABOVE the point's own -
    // the land's (which carries the light of the land's GRID: taken out) or, without the land, the pixel there unlit
    const Grid old_light = land ? land_light() : Grid{nullptr, 0, 0};
    auto under = [&](size_t i, int px, float x, float y) -> uint16_t {
        const uint16_t before = g_stroke_pixels.size() == n ? g_stroke_pixels[i] : g_pixels[i];
        if (colour.as_seen) return before;
        if (land) {
            const long long j = land_index(px, x, y);
            if (j >= 0) return unlit(g_land[static_cast<size_t>(j)], (std::max)(0.55f, (std::min)(1.4f, old_light.light(x, y))));
        }
        return before;
    };
    each_seen(ground, 0, gw * 8, g_w, g_h, g_left, g_top, [&](int px, int py, int x, int, float y, float z) {
        const size_t i = static_cast<size_t>(py) * g_w + px;
        const float fx = x + 0.5f;
        uint16_t shown;
        if (colour.as_seen) {
            shown = alpha ? blend_alpha(under(i, px, fx, y), in[i], (*colour.alpha)[i]) : in[i];
        } else {   // the point's own colour lit by its slope in the sun, as the relief lights
            const int ay = (std::max)(0, (std::min)(g_h - 1, floor_int(y - g_top)));   // past the picture's last row: its last
            const size_t a = static_cast<size_t>(ay) * g_w + px;
            const uint16_t own = alpha ? blend_alpha(under(i, px, fx, y), in[a], (*colour.alpha)[a]) : in[a];
            shown = ground_lit(own, ground_light_at(grid, gw, gh, fx, y, true));
        }
        g_pixels[i] = shown;
        g_heights[i] = static_cast<uint16_t>((std::max)(0L, (std::min)(65535L, std::lround(1026 + 8 * z))));
        // the land carries the light of its GRID (the new one, below): the pixel as shown, as a map just read has it
        if (land) new_land[i] = shown;
        reached[i] = 1;
    });
    // a pixel no ground reaches: the picture's colour (FROM ABOVE: of its own row), the depth of the nearest reached one
    for (int px = 0; px < g_w; ++px) {
        int last = -1;
        for (int py = 0; py < g_h; ++py) {
            const size_t i = static_cast<size_t>(py) * g_w + px;
            if (reached[i]) {
                last = py;
                continue;
            }
            ++unreached;
            const uint16_t c = alpha && (*colour.alpha)[i] < 255 ? blend_alpha(g_pixels[i], in[i], (*colour.alpha)[i]) : in[i];
            g_pixels[i] = c;
            if (land) new_land[i] = c;
            int from = last;
            if (from < 0)
                for (int k = py + 1; k < g_h; ++k)
                    if (reached[static_cast<size_t>(k) * g_w + px]) {
                        from = k;
                        break;
                    }
            g_heights[i] = from >= 0 ? g_heights[static_cast<size_t>(from) * g_w + px] : picture_height(0);
        }
    }
    import_peak_mark();   // the old land and the new one both held, the stroke's copies, the picture read
    std::fill(g_textures_of.begin(), g_textures_of.end(), NO_TEXTURE);
    std::fill(g_shaded.begin(), g_shaded.end(), static_cast<uint8_t>(0));   // shaded again at the stroke's end (redo_shadows)
    if (land) {
        g_land.swap(new_land);
        g_land_grid.swap(new_grid);
        g_land_light.swap(new_light);
        g_shade.swap(new_shade);
    }
    std::fill(g_water_lowered.begin(), g_water_lowered.end(), static_cast<uint8_t>(0));
    std::fill(g_original_made.begin(), g_original_made.end(), static_cast<uint8_t>(0));
    g_dry.clear();
    g_light_lit = true;
    g_import = state;
    touch(0, 0);
    touch(g_w - 1, g_h - 1);
    upload(0, 0, g_w, g_h);
    return true;
}

// The import's own state for the stroke's patch (editor_edit.cpp, after ground_stroke_end).
void ground_import_patch(PaintPatch& p) {
    if (!g_import) return;
    const ImportState& s = *g_import;
    p.whole_bytes = (s.land_grid_before.size() + s.land_grid_after.size() + s.land_light_before.size() + s.land_light_after.size()) *
                        sizeof(short) +
                    s.water_before.size() + s.made_before.size() + s.dry_before.size() * (sizeof(uint32_t) + sizeof(Dry) + 16);
    p.whole = g_import;
    g_import.reset();
}

void ground_apply_whole(const PaintPatch& p, bool after) {
    if (!p.whole || !g_ready) return;
    const ImportState& s = *static_cast<const ImportState*>(p.whole.get());
    const size_t n = g_pixels.size();
    if (!s.land_grid_after.empty() && g_land_grid.size() == s.land_grid_after.size()) {
        g_land_grid = after ? s.land_grid_after : s.land_grid_before;
        g_land_light = after ? s.land_light_after : s.land_light_before;
    }
    if (g_water_lowered.size() == n) {
        if (after || s.water_before.size() != n) std::fill(g_water_lowered.begin(), g_water_lowered.end(), static_cast<uint8_t>(0));
        else g_water_lowered = s.water_before;
    }
    if (g_original_made.size() == n) {
        if (after || s.made_before.size() != n) std::fill(g_original_made.begin(), g_original_made.end(), static_cast<uint8_t>(0));
        else g_original_made = s.made_before;
    }
    if (after) g_dry.clear();
    else g_dry = s.dry_before;
    g_light_lit = after ? true : s.lit_before;
}

bool ground_export_colour(bool as_seen, const short* grid, int gw, int gh, std::vector<uint16_t>& out, int& hidden) {
    hidden = 0;
    if (!g_ready) return false;
    // a baked shadow is not the ground's: taken out (an import bakes the shadows again where the objects are)
    auto unshaded = [&](size_t i) { return i < g_shaded.size() && g_shaded[i] ? unlit(g_pixels[i], BAKED_SHADE) : g_pixels[i]; };
    if (as_seen) {
        out.resize(g_pixels.size());
        for (size_t i = 0; i < g_pixels.size(); ++i) out[i] = unshaded(i);
        return true;
    }
    out.assign(g_pixels.size(), 0);
    const bool land = land_on();
    const Grid now{grid, gw, gh};
    // which points a pixel shows now (the rest are hidden behind ground in front)
    std::vector<uint8_t> seen(g_pixels.size(), 0);
    if (grid)
        each_seen(now, 0, gw * 8, g_w, g_h, g_left, g_top, [&](int px, int, int, int, float y, float) {
            const int ay = floor_int(y - g_top);
            if (ay >= 0 && ay < g_h) seen[static_cast<size_t>(ay) * g_w + px] = 1;
        });
    // the light the colours carry: the land's GRID's (the land), the light the picture was made with (g_shade), else the
    // GRID's own
    const Grid shade = g_shade.size() == static_cast<size_t>(gw) * gh ? Grid{g_shade.data(), gw, gh} : now;
    const Grid carried = land ? land_light() : shade;
    for (int py = 0; py < g_h; ++py)
        for (int px = 0; px < g_w; ++px) {
            const size_t a = static_cast<size_t>(py) * g_w + px;
            const float x = px + g_left + 0.5f, y = py + g_top + 0.5f;
            if (grid && !seen[a]) ++hidden;
            const float light = grid || land ? (std::max)(0.55f, (std::min)(1.4f, carried.light(x, y))) : 1.0f;
            if (land) {
                const long long j = land_index(px, x, y);
                if (j >= 0) {
                    out[a] = unlit(g_land[static_cast<size_t>(j)], light);
                    continue;
                }
            }
            // without the land: the picture's pixel where the GRID shows the point, its light taken out
            const float z = grid ? now.at(x, y) : 0;
            const int row = (std::max)(0, (std::min)(g_h - 1, floor_int(y - z - g_top + 0.5f)));
            out[a] = unlit(unshaded(static_cast<size_t>(row) * g_w + px), light);
        }
    return true;
}