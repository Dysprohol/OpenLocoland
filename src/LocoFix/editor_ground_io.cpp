// The ground from pictures and back (docs/dev/editor-ground.md "Import and export of the ground", changes.md 506; GitHub
// issue #16, paulevs: "User creates two maps of the terrain (albedo map and height map) - Map editor allows to import it
// and replace default terrain").
//
// IMPORT GROUND takes a colour picture and a height picture and makes them the open map's ground and GRID, one step of
// the history (editor_edit.cpp edit_import_ground, editor_ground.cpp ground_import); File > New's FROM PICTURES makes a
// new map of the colour picture's size and does the same on it. EXPORT GROUND writes the two pictures of the open map.
//
// A picture is another person's file: it is read with Windows' WIC (whatever Windows decodes - PNG, BMP, JPEG, GIF,
// TIFF, ICO, JPEG XR, and DDS, HEIF or WebP where Windows has their codecs), its header first - the file's size, the
// picture's size and its pixel format - and refused with the reason before any pixel is read when it cannot be one of
// the map's; its pixels are read a band of rows at a time (WIC's CopyPixels with a rectangle). Nothing here throws out:
// out of memory is a reason like the others.
#include "editor_ground_io.h"
#include "dialog_template.h"
#include "editor_ground.h"
#include "editor_text.h"
#include "custom_maps.h"
#include "patch.h"

#include <wincodec.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>

bool edit_ground_facts(int& gw, int& gh, int& pw, int& ph, bool& track_kept, std::string& why);   // editor_edit.cpp
bool edit_import_ground(const std::vector<short>& levels, const GroundImportColour& colour, bool history, std::string& why);
bool edit_export_ground(bool as_seen, std::vector<uint16_t>& colour, int& pw, int& ph, std::vector<short>& levels, int& gw, int& gh,
                        int& hidden, std::string& why);
void edit_message_line(const std::string& text);   // editor_edit.cpp: the status line
std::string editor_file_dialog(HWND owner, bool save, const std::string& folder, const std::string& file, const char* title,
                               const char* kind, const wchar_t* pattern, const wchar_t* ext, bool ask_replace = true);   // editor.cpp
bool new_map_from_pictures(const std::string& name, int w, int h, std::string& error);         // editor_newmap.cpp
bool map_size_allowed(int w, int h, int ow, int oh);                                             // editor_newmap.cpp
std::string size_error();                                                                        // editor_newmap.cpp

namespace {

constexpr unsigned long long MAX_FILE = 128ull << 20;   // a picture file's bytes at most (a 16-bit RGB TIFF of 4096 x 3072: 75 MB)
constexpr int LEVEL_MIN = 0, LEVEL_MAX = 400;           // the Ground height tool's range
constexpr int EXPORT_STEP = 64;                         // the export's grey a level (16-bit: 0-400 in 0-25600)
constexpr int BAND = 64;                                // rows read at a time
const wchar_t MARK_NAME[] = L"/tEXt/{str=OpenLocoland ground}";

// ---- Windows' picture reader ----

struct Wic {
    IWICImagingFactory* f = nullptr;
    bool com = false;
    Wic() {
        com = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE));
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&f)))) f = nullptr;
    }
    ~Wic() {
        if (f) f->Release();
        if (com) CoUninitialize();
    }
    Wic(const Wic&) = delete;
    Wic& operator=(const Wic&) = delete;
};

template <typename T> void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

struct Opened {
    IWICBitmapDecoder* decoder = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    ~Opened() {
        release(frame);
        release(decoder);
    }
};

// What the header says.
struct Info {
    int w = 0, h = 0;
    int bits = 0;           // a channel's
    int channels = 0;
    bool grey = false, floats = false, indexed = false, alpha = false;
    std::string kind;       // PNG, BMP ...
    std::string mark;       // the export's tEXt entry, empty without
};

std::wstring wide_path(const std::string& path) {   // the system's code page, as the file dialogs give it
    const int n = MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, nullptr, 0);
    std::wstring w(static_cast<size_t>((std::max)(n, 1)), L'\0');
    MultiByteToWideChar(CP_ACP, 0, path.c_str(), -1, &w[0], n);
    w.resize(wcslen(w.c_str()));
    return w;
}

std::string kind_of(IWICBitmapDecoder* d) {
    GUID c{};
    if (FAILED(d->GetContainerFormat(&c))) return "?";
    if (c == GUID_ContainerFormatPng) return "PNG";
    if (c == GUID_ContainerFormatBmp) return "BMP";
    if (c == GUID_ContainerFormatJpeg) return "JPEG";
    if (c == GUID_ContainerFormatGif) return "GIF";
    if (c == GUID_ContainerFormatTiff) return "TIFF";
    if (c == GUID_ContainerFormatIco) return "ICO";
    if (c == GUID_ContainerFormatWmp) return "JPEG XR";
    return "picture";
}

// Whether a file cut short is whole: Windows' readers of PNG, JPEG and GIF give the rows of a file that ends too early
// without an error (nothing where the data ends - measured, tools\test_ground_io.py), so those are checked first: a PNG's
// chunks walked to its IEND, a JPEG's end marker (EOI) in its last 4 KB (it cannot stand inside the coded data: a 0xFF
// there is followed by 0), a GIF's blocks walked to its trailer. BMP and TIFF readers say so themselves.
bool file_whole(const std::wstring& path, unsigned long long size) {
    HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
    if (f == INVALID_HANDLE_VALUE) return true;   // the reader says why
    auto read_at = [&](unsigned long long at, void* to, DWORD n) {
        LARGE_INTEGER p;
        p.QuadPart = static_cast<LONGLONG>(at);
        DWORD got = 0;
        return SetFilePointerEx(f, p, nullptr, FILE_BEGIN) && ReadFile(f, to, n, &got, nullptr) && got == n;
    };
    unsigned char head[8] = {};
    bool whole = true;
    static const unsigned char PNG[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    if (size >= 8 && read_at(0, head, 8)) {
        if (std::memcmp(head, PNG, 8) == 0) {
            whole = false;
            // the chunks' heads read from a window of 1 MB, read again only past it: a file of tiny chunks (up to MAX_FILE
            // of them, 12 bytes each) is read in large blocks, not with a call to Windows per chunk
            std::vector<unsigned char> window;
            try {
                window.reserve(1u << 20);   // resized within it below: nothing more is allocated
            } catch (const std::bad_alloc&) {
                CloseHandle(f);
                return true;   // the reader decides
            }
            unsigned long long window_at = 0;
            auto head_at = [&](unsigned long long at) {
                if (window.empty() || at < window_at || at + 8 > window_at + window.size()) {
                    const DWORD want = static_cast<DWORD>((std::min)(1ull << 20, size - at));
                    if (want < 8) return false;
                    window.resize(want);
                    if (!read_at(at, window.data(), want)) return false;
                    window_at = at;
                }
                std::memcpy(head, window.data() + (at - window_at), 8);
                return true;
            };
            for (unsigned long long at = 8; at + 12 <= size;) {
                if (!head_at(at)) break;
                const unsigned long long length = (static_cast<unsigned long long>(head[0]) << 24) | (head[1] << 16) | (head[2] << 8) | head[3];
                if (at + 12 + length > size) break;
                if (std::memcmp(head + 4, "IEND", 4) == 0) {
                    whole = true;
                    break;
                }
                at += 12 + length;
            }
        } else if (head[0] == 0xFF && head[1] == 0xD8) {   // JPEG
            const DWORD n = static_cast<DWORD>((std::min)(size, 4096ull));
            std::vector<unsigned char> tail(n);
            whole = false;
            if (read_at(size - n, tail.data(), n))
                for (DWORD i = 0; i + 1 < n && !whole; ++i) whole = tail[i] == 0xFF && tail[i + 1] == 0xD9;
        } else if (std::memcmp(head, "GIF8", 4) == 0 && size <= MAX_FILE) {
            std::vector<unsigned char> b;
            try {
                b.resize(static_cast<size_t>(size));
            } catch (const std::bad_alloc&) {
                CloseHandle(f);
                return true;   // the reader decides
            }
            whole = false;
            if (read_at(0, b.data(), static_cast<DWORD>(size)) && size >= 13) {
                size_t at = 13;
                if (b[10] & 0x80) at += 3u << ((b[10] & 7) + 1);   // the global colour table
                auto blocks = [&] {   // sub-blocks to their 0
                    while (at < b.size() && b[at]) at += 1 + b[at];
                    return at++ < b.size();
                };
                while (at < b.size()) {
                    const unsigned char kind = b[at++];
                    if (kind == 0x3B) {
                        whole = true;
                        break;
                    }
                    if (kind == 0x21) {   // an extension: its label, its sub-blocks
                        ++at;
                        if (!blocks()) break;
                    } else if (kind == 0x2C) {   // an image: its descriptor, its own colour table, the code size, the data
                        if (at + 9 > b.size()) break;
                        const unsigned char flags = b[at + 8];
                        at += 9;
                        if (flags & 0x80) at += 3u << ((flags & 7) + 1);
                        ++at;
                        if (!blocks()) break;
                    } else {
                        break;
                    }
                }
            }
        }
    }
    CloseHandle(f);
    return whole;
}

bool open_picture(Wic& wic, const std::string& path, Opened& o, Info& info, std::string& why) {
    // placed by hand (maps_place.cpp): WIC opens the file past LocoFix's import table, so a path typed as a map's name's
    // path (maps\\<name>\\...) of a map in custom_maps\\ would miss its folder
    const std::wstring w = wide_path(maps_place_path(path));
    WIN32_FILE_ATTRIBUTE_DATA a{};
    if (path.empty() || !GetFileAttributesExW(w.c_str(), GetFileExInfoStandard, &a) || (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        why = ui_text("GroundImportNoFile", "the file is not there or cannot be opened");
        return false;
    }
    const unsigned long long size = (static_cast<unsigned long long>(a.nFileSizeHigh) << 32) | a.nFileSizeLow;
    if (size > MAX_FILE) {
        why = ui_printf(ui_format("GroundImportFileBig", "the file is bigger than %d MB"), static_cast<int>(MAX_FILE >> 20));
        return false;
    }
    if (!wic.f) {
        why = ui_text("GroundImportNoWic", "Windows' picture reader (WIC) is not available");
        return false;
    }
    if (!file_whole(w, size)) {
        why = ui_text("GroundImportCut", "the file is broken: it ends before its picture does");
        return false;
    }
    UINT fw = 0, fh = 0;
    if (FAILED(wic.f->CreateDecoderFromFilename(w.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &o.decoder))) {
        why = ui_text("GroundImportNotPicture", "not a picture Windows can read");
        return false;
    }
    if (FAILED(o.decoder->GetFrame(0, &o.frame)) || FAILED(o.frame->GetSize(&fw, &fh)) || fw == 0 || fh == 0 || fw > 65535 || fh > 65535) {
        why = ui_text("GroundImportBroken", "the file is broken: no picture in it");
        return false;
    }
    info.w = static_cast<int>(fw);
    info.h = static_cast<int>(fh);
    info.kind = kind_of(o.decoder);
    WICPixelFormatGUID format{};
    IWICComponentInfo* ci = nullptr;
    IWICPixelFormatInfo2* pf = nullptr;
    UINT bpp = 0, channels = 0;
    WICPixelFormatNumericRepresentation rep = WICPixelFormatNumericRepresentationUnspecified;
    if (SUCCEEDED(o.frame->GetPixelFormat(&format)) && SUCCEEDED(wic.f->CreateComponentInfo(format, &ci)) &&
        SUCCEEDED(ci->QueryInterface(IID_PPV_ARGS(&pf)))) {
        pf->GetBitsPerPixel(&bpp);
        pf->GetChannelCount(&channels);
        pf->GetNumericRepresentation(&rep);
        BOOL transparency = FALSE;
        pf->SupportsTransparency(&transparency);
        info.alpha = transparency != FALSE;
    }
    release(pf);
    release(ci);
    if (!bpp || !channels) {
        why = ui_text("GroundImportFormat", "its kind of pixels is not one Windows can convert");
        return false;
    }
    info.channels = static_cast<int>(channels);
    info.indexed = rep == WICPixelFormatNumericRepresentationIndexed;
    info.floats = rep == WICPixelFormatNumericRepresentationFloat || rep == WICPixelFormatNumericRepresentationFixed;
    info.bits = info.indexed ? 8 : static_cast<int>(bpp / channels);
    info.grey = channels == 1 && !info.indexed;
    if (format == GUID_WICPixelFormatBlackWhite || format == GUID_WICPixelFormat2bppGray || format == GUID_WICPixelFormat4bppGray ||
        format == GUID_WICPixelFormat8bppGray || format == GUID_WICPixelFormat16bppGray)
        info.grey = true;
    IWICMetadataQueryReader* reader = nullptr;
    if (SUCCEEDED(o.frame->GetMetadataQueryReader(&reader))) {
        PROPVARIANT v;
        PropVariantInit(&v);
        if (SUCCEEDED(reader->GetMetadataByName(MARK_NAME, &v)) && v.vt == VT_LPSTR && v.pszVal) info.mark = std::string(v.pszVal).substr(0, 200);
        PropVariantClear(&v);
        reader->Release();
    }
    return true;
}

// The value of `name` in a mark ("view=seen zero=0 step=64"), empty when it has none.
std::string mark_value(const std::string& mark, const char* name) {
    const std::string key = std::string(name) + "=";
    size_t at = 0;
    while ((at = mark.find(key, at)) != std::string::npos) {
        if (at == 0 || mark[at - 1] == ' ') {
            const size_t end = mark.find(' ', at);
            return mark.substr(at + key.size(), end == std::string::npos ? std::string::npos : end - at - key.size());
        }
        at += key.size();
    }
    return "";
}

// A converter of the frame to `format`; false with why.
bool converter_to(Wic& wic, Opened& o, const WICPixelFormatGUID& format, IWICFormatConverter*& c, std::string& why) {
    c = nullptr;
    if (FAILED(wic.f->CreateFormatConverter(&c)) ||
        FAILED(c->Initialize(o.frame, format, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom))) {
        release(c);
        why = ui_text("GroundImportFormat", "its kind of pixels is not one Windows can convert");
        return false;
    }
    return true;
}

// The colour picture as R5G6B5 (rounded as the Paint tool's own textures: editor_ground.cpp decode_picture), with its
// alpha when any pixel is not opaque.
bool read_colour(const std::string& path, int w, int h, std::vector<uint16_t>& pixels, std::vector<uint8_t>& alpha, std::string& why) {
    Wic wic;
    Opened o;
    Info info;
    if (!open_picture(wic, path, o, info, why)) return false;
    if (info.w != w || info.h != h) {
        why = ui_printf(ui_format("GroundImportColourSize", "the colour picture is %d x %d px, the map's picture %d x %d"), info.w, info.h, w, h);
        return false;
    }
    IWICFormatConverter* c = nullptr;
    if (!converter_to(wic, o, GUID_WICPixelFormat32bppBGRA, c, why)) return false;
    bool ok = true;
    try {
        pixels.assign(static_cast<size_t>(w) * h, 0);
        alpha.clear();
        std::vector<uint8_t> band(static_cast<size_t>(w) * 4 * BAND);
        for (int y0 = 0; y0 < h && ok; y0 += BAND) {
            const int rows = (std::min)(BAND, h - y0);
            const WICRect r{0, y0, w, rows};
            if (FAILED(c->CopyPixels(&r, static_cast<UINT>(w) * 4, static_cast<UINT>(w) * 4 * rows, band.data()))) {
                why = ui_printf(ui_format("GroundImportBrokenRows", "the file is broken: its pixels from row %d cannot be decoded"), y0);
                ok = false;
                break;
            }
            for (int k = 0; k < w * rows; ++k) {
                const uint8_t* p = &band[static_cast<size_t>(k) * 4];
                const size_t i = static_cast<size_t>(y0) * w + k;
                pixels[i] = static_cast<uint16_t>(((p[2] * 31 + 127) / 255) << 11 | ((p[1] * 63 + 127) / 255) << 5 | (p[0] * 31 + 127) / 255);
                if (p[3] != 255 && alpha.empty()) alpha.assign(pixels.size(), 255);
                if (!alpha.empty()) alpha[i] = p[3];
            }
        }
    } catch (const std::bad_alloc&) {
        why = ui_text("GroundImportNoMemory", "not enough memory to read it");
        ok = false;
    }
    release(c);
    if (!ok) {
        std::vector<uint16_t>().swap(pixels);
        std::vector<uint8_t>().swap(alpha);
    }
    return ok;
}

// The height picture's grey as the cells take it: `per_cell` the mean of each cell's 8 x 8 px (the picture the map's size
// in px), else a pixel a cell (the GRID's size) - in the picture's own depth (8-bit 0-255, deeper 0-65535).
bool read_cells(const std::string& path, int gw, int gh, bool per_cell, bool sixteen, std::vector<double>& cells, std::string& why) {
    Wic wic;
    Opened o;
    Info info;
    if (!open_picture(wic, path, o, info, why)) return false;
    const int w = per_cell ? gw * 8 : gw, h = per_cell ? gh * 8 : gh;
    if (info.w != w || info.h != h) {
        why = ui_text("GroundImportChanged", "the file changed since it was looked at");
        return false;
    }
    IWICFormatConverter* c = nullptr;
    if (!converter_to(wic, o, sixteen ? GUID_WICPixelFormat16bppGray : GUID_WICPixelFormat8bppGray, c, why)) return false;
    bool ok = true;
    try {
        cells.assign(static_cast<size_t>(gw) * gh, 0);
        const int bytes = sixteen ? 2 : 1, rows_at = per_cell ? 8 : BAND;
        std::vector<uint8_t> band(static_cast<size_t>(w) * bytes * rows_at);
        for (int y0 = 0; y0 < h && ok; y0 += rows_at) {
            const int rows = (std::min)(rows_at, h - y0);
            const WICRect r{0, y0, w, rows};
            if (FAILED(c->CopyPixels(&r, static_cast<UINT>(w * bytes), static_cast<UINT>(w * bytes * rows), band.data()))) {
                why = ui_printf(ui_format("GroundImportBrokenRows", "the file is broken: its pixels from row %d cannot be decoded"), y0);
                ok = false;
                break;
            }
            for (int y = 0; y < rows; ++y)
                for (int x = 0; x < w; ++x) {
                    const size_t k = static_cast<size_t>(y) * w + x;
                    const double v = sixteen ? reinterpret_cast<const uint16_t*>(band.data())[k] : band[k];
                    if (per_cell) cells[static_cast<size_t>((y0 + y) / 8) * gw + x / 8] += v / 64;
                    else cells[static_cast<size_t>(y0 + y) * gw + x] = v;
                }
        }
    } catch (const std::bad_alloc&) {
        why = ui_text("GroundImportNoMemory", "not enough memory to read it");
        ok = false;
    }
    release(c);
    return ok;
}

// ---- writing ----

// A PNG of w x h in `format` (24bppBGR or 16bppGray), its rows given a band at a time by `rows(y0, n, buffer)`, with the
// mark; written to <path>.saving and put in place.
template <typename F>
bool write_png(const std::string& path, int w, int h, const WICPixelFormatGUID& format, int bytes, const std::string& mark, F rows,
               std::string& why) {
    Wic wic;
    if (!wic.f) {
        why = ui_text("GroundImportNoWic", "Windows' picture reader (WIC) is not available");
        return false;
    }
    // placed by hand, as open_picture: WIC writes the file past LocoFix's import table
    const std::string placed = maps_place_path(path), temp = placed + ".saving";
    const std::wstring wtemp = wide_path(temp), wpath = wide_path(placed);
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    HRESULT hr = wic.f->CreateStream(&stream);
    if (SUCCEEDED(hr)) hr = stream->InitializeFromFilename(wtemp.c_str(), GENERIC_WRITE);
    if (SUCCEEDED(hr)) hr = wic.f->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder);
    if (SUCCEEDED(hr)) hr = encoder->Initialize(stream, WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr)) hr = encoder->CreateNewFrame(&frame, &props);
    if (SUCCEEDED(hr)) hr = frame->Initialize(props);
    release(props);
    if (SUCCEEDED(hr)) hr = frame->SetSize(static_cast<UINT>(w), static_cast<UINT>(h));
    WICPixelFormatGUID f = format;
    if (SUCCEEDED(hr)) hr = frame->SetPixelFormat(&f);
    if (SUCCEEDED(hr) && f != format) hr = E_FAIL;
    if (SUCCEEDED(hr) && !mark.empty()) {   // the mark: not having it costs only the defaults at an import
        IWICMetadataQueryWriter* writer = nullptr;
        if (SUCCEEDED(frame->GetMetadataQueryWriter(&writer))) {
            PROPVARIANT v;
            PropVariantInit(&v);
            v.vt = VT_LPSTR;
            v.pszVal = const_cast<char*>(mark.c_str());
            if (FAILED(writer->SetMetadataByName(MARK_NAME, &v))) patch::log("ground export: the mark could not be written into %s", path.c_str());
            writer->Release();
        }
    }
    try {
        std::vector<uint8_t> band(static_cast<size_t>(w) * bytes * BAND);
        for (int y0 = 0; y0 < h && SUCCEEDED(hr); y0 += BAND) {
            const int n = (std::min)(BAND, h - y0);
            rows(y0, n, band.data());
            hr = frame->WritePixels(static_cast<UINT>(n), static_cast<UINT>(w * bytes), static_cast<UINT>(w * bytes * n), band.data());
        }
    } catch (const std::bad_alloc&) {
        hr = E_OUTOFMEMORY;
    }
    if (SUCCEEDED(hr)) hr = frame->Commit();
    if (SUCCEEDED(hr)) hr = encoder->Commit();
    release(frame);
    release(encoder);
    release(stream);
    if (SUCCEEDED(hr) && !MoveFileExW(wtemp.c_str(), wpath.c_str(), MOVEFILE_REPLACE_EXISTING)) hr = HRESULT_FROM_WIN32(GetLastError());
    if (FAILED(hr)) {
        DeleteFileW(wtemp.c_str());
        why = ui_printf(ui_format("GroundExportFailed", "%s could not be written (%08lX)"), path.c_str(), static_cast<unsigned long>(hr));
        return false;
    }
    return true;
}

// The height picture's file next to the colour picture's: <name>_ground.png -> <name>_height.png, else <name>_height.png.
std::string height_file_of(const std::string& colour) {
    std::string base = colour;
    const size_t slash = base.find_last_of("\\/"), dot = base.find_last_of('.');
    if (dot != std::string::npos && (slash == std::string::npos || dot > slash)) base = base.substr(0, dot);
    const std::string tail = "_ground";
    if (base.size() >= tail.size() && _stricmp(base.c_str() + base.size() - tail.size(), tail.c_str()) == 0) base.resize(base.size() - tail.size());
    return base + "_height.png";
}

// ---- the plan of an import ----

struct Plan {
    // what was asked
    std::string colour, height;
    bool as_seen = false;
    std::string zero_text, step_text;   // as typed; empty: the picture's own or the default
    bool new_map = false;
    // the map
    int pw = 0, ph = 0, gw = 0, gh = 0;
    bool track_kept = false;
    // what the pictures are
    Info ci, hi;
    bool colour_read = false, height_read = false, per_cell = false, sixteen = false;
    std::string view_mark;               // the colour picture's mark: "seen" / "above", empty none
    std::vector<double> cells;           // the height picture's grey, a cell each
    double zero = 0, step = 1;
    bool values_marked = false;
    int lowest = 0, highest = 0, held_low = 0, held_high = 0;
    std::string refused;                 // why not (the pack's words), empty: it can be done
    size_t undo_mb = 0;
    std::string read_path;               // the height picture `cells` were read from
    bool filling = false;                // the dialog fills the scale's rows itself
    bool no_undo = false;                // a new map's import, done once it is held: no step
};

// The levels of the cells (held to the tool's range).
std::vector<short> levels_of(Plan& p) {
    std::vector<short> out(p.cells.size(), 0);
    p.lowest = LEVEL_MAX;
    p.highest = LEVEL_MIN;
    p.held_low = p.held_high = 0;
    for (size_t i = 0; i < p.cells.size(); ++i) {
        const long v = std::lround((p.cells[i] - p.zero) / p.step);
        int l = static_cast<int>((std::max)(-100000L, (std::min)(100000L, v)));
        if (l < LEVEL_MIN) {
            l = LEVEL_MIN;
            ++p.held_low;
        }
        if (l > LEVEL_MAX) {
            l = LEVEL_MAX;
            ++p.held_high;
        }
        out[i] = static_cast<short>(l);
        p.lowest = (std::min)(p.lowest, l);
        p.highest = (std::max)(p.highest, l);
    }
    return out;
}

bool parse_number(const std::string& text, double& v) {
    if (text.empty()) return false;
    char* end = nullptr;
    v = std::strtod(text.c_str(), &end);
    return end && *end == '\0' && std::isfinite(v);
}

// Looks at both pictures (their headers; the height picture's grey read whole, a band at a time) and works out what the
// import would do, or why it cannot be done. `reread`: the height picture read again even when it is the one looked at.
void analyse(Plan& p, bool reread) {
    p.refused.clear();
    p.colour_read = false;
    // the colour picture
    {
        Wic wic;
        Opened o;
        Info info;
        std::string why;
        if (!open_picture(wic, p.colour, o, info, why)) {
            p.refused = ui_printf(ui_format("GroundImportColourBad", "the colour picture: %s"), why.c_str());
            return;
        }
        p.ci = info;
        p.colour_read = true;
        if (info.floats) {
            p.refused = ui_text("GroundImportColourFloat", "the colour picture holds floating-point values: save it with 8 bits a channel");
            return;
        }
        p.view_mark = mark_value(info.mark, "view");
        if (p.new_map) {
            if (!map_size_allowed(info.w, info.h, 0, 0)) {
                p.refused = ui_printf(ui_format("GroundImportNewSize", "the colour picture is %d x %d px - a new map's size: %s"), info.w, info.h,
                                      size_error().c_str());
                return;
            }
            p.pw = info.w;
            p.ph = info.h;
            p.gw = info.w / 8;
            p.gh = info.h / 8;
        } else if (info.w != p.pw || info.h != p.ph) {
            p.refused = ui_printf(ui_format("GroundImportColourSize", "the colour picture is %d x %d px, the map's picture %d x %d"), info.w, info.h,
                                  p.pw, p.ph);
            return;
        }
    }
    // the height picture
    {
        Wic wic;
        Opened o;
        Info info;
        std::string why;
        const bool same_file = p.height_read && !reread && p.read_path == p.height;
        if (!open_picture(wic, p.height, o, info, why)) {
            p.height_read = false;
            p.refused = ui_printf(ui_format("GroundImportHeightBad", "the height picture: %s"), why.c_str());
            return;
        }
        if (info.floats) {
            p.height_read = false;
            p.refused = ui_text("GroundImportHeightFloat", "the height picture holds floating-point values: save it as 16-bit (or 8-bit) grey");
            return;
        }
        const bool per_cell = info.w == p.gw * 8 && info.h == p.gh * 8, per_pixel = info.w == p.gw && info.h == p.gh;
        if (!per_cell && !per_pixel) {
            p.height_read = false;
            p.refused = ui_printf(ui_format("GroundImportHeightSize", "the height picture is %d x %d px: it must be %d x %d (the map, a cell its 8 x 8 px) "
                                                                "or %d x %d (a pixel a cell)"),
                                  info.w, info.h, p.gw * 8, p.gh * 8, p.gw, p.gh);
            return;
        }
        if (!same_file || p.hi.w != info.w || p.hi.h != info.h || p.per_cell != per_cell || p.cells.size() != static_cast<size_t>(p.gw) * p.gh) {
            p.hi = info;
            p.read_path = p.height;
            p.per_cell = per_cell;
            p.sixteen = info.bits > 8;
            p.height_read = false;
            release(o.frame);
            release(o.decoder);
            if (!read_cells(p.height, p.gw, p.gh, p.per_cell, p.sixteen, p.cells, why)) {
                p.refused = ui_printf(ui_format("GroundImportHeightBad", "the height picture: %s"), why.c_str());
                return;
            }
            p.height_read = true;
        }
    }
    // the scale: as typed, else the height picture's mark, else by its depth
    const std::string mz = mark_value(p.hi.mark, "zero"), ms = mark_value(p.hi.mark, "step");
    double z = 0, s = 0, mzv = 0, msv = 0;
    const bool marked = parse_number(mz, mzv) && parse_number(ms, msv) && msv > 0;
    if (!parse_number(p.zero_text, z)) z = marked ? mzv : 0;
    if (!parse_number(p.step_text, s)) s = marked ? msv : (p.sixteen ? 164 : 1);
    p.values_marked = marked && z == mzv && s == msv;
    if (!(s > 0)) {
        p.refused = ui_text("GroundImportStepBad", "the grey a level must be more than 0");
        return;
    }
    p.zero = z;
    p.step = s;
    levels_of(p);
    p.undo_mb = (static_cast<size_t>(p.pw) * p.ph * 17 + (1 << 20) - 1) >> 20;   // the patch: 17 bytes a pixel
}

std::string number_text(double v) {
    char t[32];
    std::snprintf(t, sizeof t, "%g", v);
    return t;
}

// The note line of the dialog (and of LocoFix.log): what the import will do, or why not.
std::string note_of(const Plan& p) {
    std::string n;
    if (p.colour_read)
        n += ui_printf(ui_format("GroundImportNoteColour", "COLOUR: %d x %d %s, %d bits a channel%s"), p.ci.w, p.ci.h, p.ci.kind.c_str(), p.ci.bits,
                       p.ci.alpha ? ui_text("GroundImportNoteAlpha", ", transparency kept as the Paint tool's") : "") +
             "\r\n";
    if (!p.refused.empty()) return n + ui_printf(ui_format("GroundImportNoteRefused", "CANNOT IMPORT: %s"), p.refused.c_str());
    if (p.new_map) n += ui_printf(ui_format("GroundImportNoteNew", "NEW MAP: %d x %d px, the colour picture's size"), p.pw, p.ph) + "\r\n";
    n += ui_printf(ui_format("GroundImportNoteHeight", "HEIGHT: %d x %d %s, %d-bit %s - %s"), p.hi.w, p.hi.h, p.hi.kind.c_str(), p.sixteen ? 16 : 8,
                   p.hi.grey ? ui_text("GroundImportGrey", "grey") : ui_text("GroundImportColourGrey", "colour read as grey"),
                   p.per_cell ? ui_text("GroundImportPerCell", "each cell the mean of its 8 x 8 px") : ui_text("GroundImportPerPixel", "a pixel a cell")) +
         "\r\n";
    n += ui_printf(ui_format("GroundImportNoteLevels", "LEVELS: %d to %d (grey %s at level 0, %s a level%s)"), p.lowest, p.highest,
                   number_text(p.zero).c_str(), number_text(p.step).c_str(), p.values_marked ? ui_text("GroundImportMarked", ", the export's") : "");
    if (p.held_low || p.held_high)
        n += ui_printf(ui_format("GroundImportNoteHeld", "; %d cells held at 0, %d at 400"), p.held_low, p.held_high);
    n += "\r\n";
    if (p.track_kept) n += std::string(ui_text("GroundImportNoteTrack", "TRACK: its cells keep their level (Ground height's TRACK: NOT COVERED)")) + "\r\n";
    if (!p.new_map && !p.no_undo) n += ui_printf(ui_format("GroundImportNoteUndo", "UNDO: one step of about %d MB (the history keeps 256 MB)"), static_cast<int>(p.undo_mb));
    else n += ui_text("GroundImportNoteNewUndo", "UNDO: none - it is the new map's ground");
    return n;
}

void log_note(const char* what, const Plan& p) {
    const bool was = ui_english(true);
    std::string n = note_of(p);
    ui_english(was);
    for (char& c : n)
        if (c == '\r') c = ' ';
    for (size_t at; (at = n.find('\n')) != std::string::npos;) n.replace(at, 1, "|");
    patch::log("ground import: %s %s, %s, %s - %s", what, p.colour.c_str(), p.height.c_str(), p.as_seen ? "as seen" : "from above", n.c_str());
}

// Whether the history can keep the step: its patch's vectors tried for size first (freed again).
bool history_fits(const Plan& p) {
    try {
        const size_t n = static_cast<size_t>(p.pw) * p.ph;
        std::vector<std::vector<uint16_t>> blocks(8);
        for (auto& b : blocks) b.resize(n);
        import_peak_mark();   // the step's size held for a moment
        return true;
    } catch (const std::bad_alloc&) {
        return false;
    }
}

// The import of a plan looked at: the colour picture read, the levels, the step. `owner`: asked there when the history
// has no room for it (none: tests, done without a step).
bool import_now(Plan& p, HWND owner, bool history) {
    std::vector<uint16_t> pixels;
    std::vector<uint8_t> alpha;
    std::string why;
    analyse(p, false);
    log_note(p.new_map ? "new map" : "open map", p);
    if (!p.refused.empty()) {
        if (owner) ui_message_box(owner, p.refused.c_str(), ui_text("GroundImportTitle", "Import ground"), MB_OK | MB_ICONWARNING);
        else edit_message_line(p.refused);
        return false;
    }
    if (!read_colour(p.colour, p.pw, p.ph, pixels, alpha, why)) {
        const std::string text = ui_printf(ui_format("GroundImportColourBad", "the colour picture: %s"), why.c_str());
        patch::log("ground import: %s", text.c_str());
        if (owner) ui_message_box(owner, text.c_str(), ui_text("GroundImportTitle", "Import ground"), MB_OK | MB_ICONWARNING);
        else edit_message_line(text);
        return false;
    }
    const std::vector<short> levels = levels_of(p);
    import_peak_mark(true);   // from here: the pictures read, the step tried, the import
    if (history && !history_fits(p)) {
        patch::log("ground import: no memory for its step of the history (%u MB)", static_cast<unsigned>(p.undo_mb));
        if (owner) {
            const std::string q = ui_printf(ui_format("GroundImportNoUndo", "There is not enough memory to keep this import in the history (about %d MB). "
                                                                       "Import it anyway? It cannot be undone, and the steps before it go."),
                                            static_cast<int>(p.undo_mb));
            if (ui_message_box(owner, q.c_str(), ui_text("GroundImportTitle", "Import ground"), MB_YESNO | MB_ICONQUESTION) != IDYES) return false;
        }
        history = false;
    }
    GroundImportColour colour;
    colour.as_seen = p.as_seen;
    colour.pixels = &pixels;
    colour.alpha = &alpha;
    if (!edit_import_ground(levels, colour, history, why)) {
        const std::string text = ui_printf(ui_format("GroundImportFailed", "the ground was not imported: %s"), why.c_str());
        if (owner) ui_message_box(owner, text.c_str(), ui_text("GroundImportTitle", "Import ground"), MB_OK | MB_ICONWARNING);
        else edit_message_line(text);
        return false;
    }
    return true;
}

// ---- remembered while the editor runs (not in the map) ----

struct Last {
    std::string colour, height, zero, step, export_file;
    bool as_seen = false, export_seen = true;
} g_last;

// A new map's import, waiting for the map to be held.
struct Pending {
    bool on = false;
    std::string map;
    Plan plan;
} g_pending;

// ---- the dialogs ----

enum : int {
    IDC_COLOUR = 300, IDC_COLOUR_BROWSE, IDC_HEIGHT, IDC_HEIGHT_BROWSE, IDC_VIEW, IDC_ZERO, IDC_STEP, IDC_NOTE,
    IDC_EXPORT_BROWSE = 321, IDC_EXPORT_VIEW, IDC_EXPORT_NOTE,
    IDC_EXPORT_FILE = 1001   // a file dialog's name box's id: test_game.ps1's Q<file> types into it
};
const wchar_t PICTURES[] = L"*.png;*.bmp;*.jpg;*.jpeg;*.tif;*.tiff;*.gif;*.jxr;*.wdp;*.dds;*.webp;*.heic";

std::string field(HWND d, int id) {
    wchar_t t[MAX_PATH * 2] = L"";
    GetDlgItemTextW(d, id, t, MAX_PATH * 2);
    char a[MAX_PATH * 2] = "";
    WideCharToMultiByte(CP_ACP, 0, t, -1, a, sizeof a, nullptr, nullptr);
    std::string s = a;
    while (!s.empty() && (s.back() == ' ' || s.back() == '"')) s.pop_back();
    while (!s.empty() && (s.front() == ' ' || s.front() == '"')) s.erase(0, 1);
    return s;
}

void set_field(HWND d, int id, const std::string& text) { SetDlgItemTextW(d, id, wide_path(text).c_str()); }

std::string folder_of(const std::string& path) {
    const size_t s = path.find_last_of("\\/");
    return s == std::string::npos ? "" : path.substr(0, s);
}

void fill_views(HWND d, int id, bool as_seen) {
    SendDlgItemMessageW(d, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(ui_wtext("GroundImportAbove", "FROM ABOVE (unlit, as a modder's albedo)").c_str()));
    SendDlgItemMessageW(d, id, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(ui_wtext("GroundImportSeen", "AS SEEN (the picture as the game shows it)").c_str()));
    SendDlgItemMessageW(d, id, CB_SETCURSEL, as_seen ? 1 : 0, 0);
}

void show_plan(HWND d, Plan& p, bool reread) {
    HCURSOR cursor = SetCursor(LoadCursor(nullptr, IDC_WAIT));
    p.colour = field(d, IDC_COLOUR);
    p.height = field(d, IDC_HEIGHT);
    p.as_seen = SendDlgItemMessageW(d, IDC_VIEW, CB_GETCURSEL, 0, 0) == 1;
    p.zero_text = field(d, IDC_ZERO);
    p.step_text = field(d, IDC_STEP);
    analyse(p, reread);
    SetDlgItemTextW(d, IDC_NOTE, ui_wide(note_of(p)).c_str());
    SetCursor(cursor);
}

// A file chosen: its mark (the export's) sets the view and the height's scale; without one the height's fields are
// emptied - the defaults by its depth.
void picture_chosen(HWND d, Plan& p, int id) {
    if (id == IDC_HEIGHT) {   // its own scale (the mark) or the default by its depth, shown in the rows
        p.filling = true;
        SetDlgItemTextW(d, IDC_ZERO, L"");
        SetDlgItemTextW(d, IDC_STEP, L"");
        p.filling = false;
    }
    show_plan(d, p, true);
    if (id == IDC_COLOUR && !p.view_mark.empty()) {
        SendDlgItemMessageW(d, IDC_VIEW, CB_SETCURSEL, p.view_mark == "seen" ? 1 : 0, 0);
        show_plan(d, p, false);
    }
    if (id == IDC_HEIGHT && p.height_read) {
        p.filling = true;
        set_field(d, IDC_ZERO, number_text(p.zero));
        set_field(d, IDC_STEP, number_text(p.step));
        p.filling = false;
        show_plan(d, p, false);
    }
}

INT_PTR CALLBACK import_proc(HWND d, UINT m, WPARAM w, LPARAM l) {
    Plan* p = reinterpret_cast<Plan*>(GetWindowLongPtrW(d, DWLP_USER));
    if (m == WM_INITDIALOG) {
        SetWindowLongPtrW(d, DWLP_USER, l);
        p = reinterpret_cast<Plan*>(l);
        set_field(d, IDC_COLOUR, g_last.colour);
        set_field(d, IDC_HEIGHT, g_last.height);
        set_field(d, IDC_ZERO, g_last.zero);
        set_field(d, IDC_STEP, g_last.step);
        fill_views(d, IDC_VIEW, g_last.as_seen);
        if (!g_last.colour.empty() || !g_last.height.empty()) {
            show_plan(d, *p, true);
            if (p->height_read && g_last.zero.empty() && g_last.step.empty()) {   // the values the note uses, in sight (as a file chosen)
                p->filling = true;
                set_field(d, IDC_ZERO, number_text(p->zero));
                set_field(d, IDC_STEP, number_text(p->step));
                p->filling = false;
                show_plan(d, *p, false);
            }
        } else {
            SetDlgItemTextW(d, IDC_NOTE, ui_wtext("GroundImportNoteChoose", "Choose the two pictures.").c_str());
        }
        return TRUE;
    }
    if (m != WM_COMMAND || !p) return FALSE;
    const int id = LOWORD(w), code = HIWORD(w);
    if (id == IDC_COLOUR_BROWSE || id == IDC_HEIGHT_BROWSE) {
        const int target = id == IDC_COLOUR_BROWSE ? IDC_COLOUR : IDC_HEIGHT;
        std::string start = folder_of(field(d, target));
        if (start.empty()) start = folder_of(field(d, target == IDC_COLOUR ? IDC_HEIGHT : IDC_COLOUR));
        const std::string chosen = editor_file_dialog(d, false, start, "",
                                                      target == IDC_COLOUR ? ui_text("GroundImportChooseColour", "The colour picture")
                                                                           : ui_text("GroundImportChooseHeight", "The height picture"),
                                                      ui_text("GroundImportPictures", "Pictures"), PICTURES, L"png");
        if (!chosen.empty()) {
            set_field(d, target, chosen);
            picture_chosen(d, *p, target);
        }
        return TRUE;
    }
    if ((id == IDC_COLOUR || id == IDC_HEIGHT) && code == EN_KILLFOCUS) {
        const std::string now = field(d, id);
        if (now != (id == IDC_COLOUR ? p->colour : p->height)) picture_chosen(d, *p, id);
        return TRUE;
    }
    if ((id == IDC_ZERO || id == IDC_STEP) && code == EN_CHANGE && p->height_read && !p->filling) {
        show_plan(d, *p, false);
        return TRUE;
    }
    if (id == IDC_VIEW && code == CBN_SELCHANGE) {
        show_plan(d, *p, false);
        return TRUE;
    }
    if (id == IDCANCEL) {
        EndDialog(d, 0);
        return TRUE;
    }
    if (id != IDOK) return FALSE;
    show_plan(d, *p, false);
    if (!p->refused.empty()) {
        ui_message_box(d, p->refused.c_str(), ui_text("GroundImportTitle", "Import ground"), MB_OK | MB_ICONWARNING);
        return TRUE;
    }
    g_last.colour = p->colour;
    g_last.height = p->height;
    g_last.zero = number_text(p->zero);
    g_last.step = number_text(p->step);
    g_last.as_seen = p->as_seen;
    p->zero_text = g_last.zero;
    p->step_text = g_last.step;
    EndDialog(d, 1);
    return TRUE;
}

bool run_import_dialog(HWND owner, Plan& p) {
    using namespace dialog;
    DialogTemplate t(ui_wtext(p.new_map ? "GroundImportTitleNew" : "GroundImportTitle", p.new_map ? "New map from pictures" : "Import ground").c_str(), 330,
                     206);
    t.item(STATIC, ui_wtext("GroundImportColour", "Colour picture:").c_str(), -1, SS_LEFT, 8, 10, 82, 8);
    t.item(EDIT, L"", IDC_COLOUR, LINE, 92, 8, 174, 12);
    t.item(BUTTON, ui_wtext("GroundImportBrowse", "Browse...").c_str(), IDC_COLOUR_BROWSE, BS_PUSHBUTTON | WS_TABSTOP, 270, 8, 52, 12);
    t.item(STATIC, ui_wtext("GroundImportHeight", "Height picture:").c_str(), -1, SS_LEFT, 8, 28, 82, 8);
    t.item(EDIT, L"", IDC_HEIGHT, LINE, 92, 26, 174, 12);
    t.item(BUTTON, ui_wtext("GroundImportBrowse", "Browse...").c_str(), IDC_HEIGHT_BROWSE, BS_PUSHBUTTON | WS_TABSTOP, 270, 26, 52, 12);
    t.item(STATIC, ui_wtext("GroundImportView", "The colour picture is:").c_str(), -1, SS_LEFT, 8, 46, 82, 8);
    t.item(COMBOBOX, L"", IDC_VIEW, CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 92, 44, 230, 60);
    t.item(STATIC, ui_wtext("GroundImportZero", "Level 0 at grey:").c_str(), -1, SS_LEFT, 8, 64, 112, 8);   // wide enough for the six packs' words
    t.item(EDIT, L"", IDC_ZERO, LINE, 122, 62, 40, 12);
    t.item(STATIC, ui_wtext("GroundImportStep", "Grey a level:").c_str(), -1, SS_LEFT, 172, 64, 88, 8);
    t.item(EDIT, L"", IDC_STEP, LINE, 262, 62, 60, 12);
    t.item(STATIC, ui_wtext("GroundImportScaleNote", "(empty: the picture's own or 8-bit 0 / 1, 16-bit 0 / 164)").c_str(), -1, SS_LEFT, 8, 78, 314, 8);
    t.item(STATIC, L"", IDC_NOTE, SS_LEFT | SS_NOPREFIX | WS_BORDER, 8, 92, 314, 86);
    t.item(BUTTON, ui_wtext("ButtonOk", "OK").c_str(), IDOK, BS_DEFPUSHBUTTON | WS_TABSTOP, 214, 186, 50, 14);
    t.item(BUTTON, ui_wtext("ButtonCancel", "Cancel").c_str(), IDCANCEL, BS_PUSHBUTTON | WS_TABSTOP, 272, 186, 50, 14);
    return DialogBoxIndirectParamW(GetModuleHandleW(nullptr), t.get(), owner, import_proc, reinterpret_cast<LPARAM>(&p)) == 1;
}

// ---- the export ----

struct ExportAsk {
    std::string file;
    bool as_seen = true;
    std::string map_name;
};

std::string export_note(bool as_seen, const std::string& file) {
    const std::string any = ui_text("GroundExportAnyName", "<name>");   // no file chosen yet: the names' pattern
    std::string n = ui_printf(ui_format("GroundExportNoteFiles", "Writes %s and %s next to it (16-bit grey, %d a level from 0, a cell its 8 x 8 px)."),
                              file.empty() ? (any + "_ground.png").c_str() : file.c_str(), file.empty() ? (any + "_height.png").c_str() : height_file_of(file).c_str(),
                              EXPORT_STEP);
    n += "\r\n";
    n += as_seen ? ui_text("GroundExportNoteSeen", "AS SEEN: the picture as it is - imported AS SEEN it comes back the same.")
                 : ui_text("GroundExportNoteAbove", "FROM ABOVE: each ground point's own colour, unlit - what a modder paints; a point hidden behind "
                                                    "ground in front takes the colour of that ground.");
    return n;
}

INT_PTR CALLBACK export_proc(HWND d, UINT m, WPARAM w, LPARAM l) {
    ExportAsk* a = reinterpret_cast<ExportAsk*>(GetWindowLongPtrW(d, DWLP_USER));
    if (m == WM_INITDIALOG) {
        SetWindowLongPtrW(d, DWLP_USER, l);
        a = reinterpret_cast<ExportAsk*>(l);
        // the view first: the file's text sends EN_CHANGE, whose refresh reads the view (an empty list read as FROM ABOVE)
        SendDlgItemMessageW(d, IDC_EXPORT_VIEW, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(ui_wtext("GroundImportAbove", "FROM ABOVE (unlit, as a modder's albedo)").c_str()));
        SendDlgItemMessageW(d, IDC_EXPORT_VIEW, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(ui_wtext("GroundImportSeen", "AS SEEN (the picture as the game shows it)").c_str()));
        SendDlgItemMessageW(d, IDC_EXPORT_VIEW, CB_SETCURSEL, a->as_seen ? 1 : 0, 0);
        set_field(d, IDC_EXPORT_FILE, a->file);
        SetDlgItemTextW(d, IDC_EXPORT_NOTE, ui_wide(export_note(a->as_seen, a->file)).c_str());
        return TRUE;
    }
    if (m != WM_COMMAND || !a) return FALSE;
    const int id = LOWORD(w), code = HIWORD(w);
    auto refresh = [&] {
        a->file = field(d, IDC_EXPORT_FILE);
        a->as_seen = SendDlgItemMessageW(d, IDC_EXPORT_VIEW, CB_GETCURSEL, 0, 0) == 1;
        SetDlgItemTextW(d, IDC_EXPORT_NOTE, ui_wide(export_note(a->as_seen, a->file)).c_str());
    };
    if (id == IDC_EXPORT_BROWSE) {
        const std::string now = field(d, IDC_EXPORT_FILE);
        const size_t s = now.find_last_of("\\/");
        const std::string chosen = editor_file_dialog(d, true, folder_of(now), s == std::string::npos ? now : now.substr(s + 1),
                                                      ui_text("GroundExportChoose", "The colour picture to write"), ui_text("GroundExportPng", "PNG picture"),
                                                      L"*.png", L"png", false);   // asked at OK, for both files
        if (!chosen.empty()) set_field(d, IDC_EXPORT_FILE, chosen);
        refresh();
        return TRUE;
    }
    if ((id == IDC_EXPORT_FILE && code == EN_CHANGE) || (id == IDC_EXPORT_VIEW && code == CBN_SELCHANGE)) {
        refresh();
        return TRUE;
    }
    if (id == IDCANCEL) {
        EndDialog(d, 0);
        return TRUE;
    }
    if (id != IDOK) return FALSE;
    refresh();
    if (a->file.empty() || folder_of(a->file).empty()) {
        ui_message_box(d, ui_text("GroundExportNoFile", "Choose where to write the colour picture (Browse...)."), ui_text("GroundExportTitle", "Export ground"),
                       MB_OK | MB_ICONWARNING);
        return TRUE;
    }
    // a file there already is asked about once, both named - typed or chosen by Browse, and the height picture too, which
    // no file dialog names (an export under the name of the pictures imported would replace them)
    std::string colour = a->file;
    if (colour.size() < 4 || _stricmp(colour.c_str() + colour.size() - 4, ".png") != 0) colour += ".png";
    const std::string height = height_file_of(colour);
    if (GetFileAttributesW(wide_path(colour).c_str()) != INVALID_FILE_ATTRIBUTES ||
        GetFileAttributesW(wide_path(height).c_str()) != INVALID_FILE_ATTRIBUTES) {
        const std::string q = ui_printf(ui_format("GroundExportReplace", "%s or %s is there already. Replace both?"), colour.c_str(), height.c_str());
        if (ui_message_box(d, q.c_str(), ui_text("GroundExportTitle", "Export ground"), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) return TRUE;
    }
    EndDialog(d, 1);
    return TRUE;
}

bool export_now(const std::string& file_in, bool as_seen, std::string& said) {
    std::string file = file_in;
    if (file.size() < 4 || _stricmp(file.c_str() + file.size() - 4, ".png") != 0) file += ".png";
    std::vector<uint16_t> colour;
    std::vector<short> levels;
    int pw = 0, ph = 0, gw = 0, gh = 0, hidden = 0;
    std::string why;
    if (!edit_export_ground(as_seen, colour, pw, ph, levels, gw, gh, hidden, why)) {
        said = ui_printf(ui_format("GroundExportFailedWhy", "the ground was not exported: %s"), why.c_str());
        return false;
    }
    const double began = static_cast<double>(GetTickCount());
    const std::string view = as_seen ? "view=seen" : "view=above";
    if (!write_png(file, pw, ph, GUID_WICPixelFormat24bppBGR, 3, view,
                   [&](int y0, int n, uint8_t* out) {
                       for (int k = 0; k < pw * n; ++k) {
                           const uint16_t c = colour[static_cast<size_t>(y0) * pw + k];
                           const int r = c >> 11, g = (c >> 5) & 63, b = c & 31;
                           out[k * 3 + 0] = static_cast<uint8_t>((b << 3) | (b >> 2));
                           out[k * 3 + 1] = static_cast<uint8_t>((g << 2) | (g >> 4));
                           out[k * 3 + 2] = static_cast<uint8_t>((r << 3) | (r >> 2));
                       }
                   },
                   why)) {
        said = why;
        return false;
    }
    const std::string height = height_file_of(file);
    const int hw = gw * 8, hh = gh * 8;
    char mark[64];
    std::snprintf(mark, sizeof mark, "zero=0 step=%d", EXPORT_STEP);
    if (!write_png(height, hw, hh, GUID_WICPixelFormat16bppGray, 2, mark,
                   [&](int y0, int n, uint8_t* out) {
                       auto* o = reinterpret_cast<uint16_t*>(out);
                       for (int y = 0; y < n; ++y)
                           for (int x = 0; x < hw; ++x)
                               o[static_cast<size_t>(y) * hw + x] =
                                   static_cast<uint16_t>(levels[static_cast<size_t>((y0 + y) / 8) * gw + x / 8] * EXPORT_STEP);
                   },
                   why)) {
        said = why;
        return false;
    }
    patch::log("ground export: %s (%d x %d, %s; %d points hidden) and %s (%d x %d, 16-bit grey, %d a level) in %.0f ms", file.c_str(), pw, ph,
               as_seen ? "as seen" : "from above", hidden, height.c_str(), hw, hh, EXPORT_STEP, GetTickCount() - began);
    said = ui_printf(ui_format("MsgGroundExported", "ground exported: %s and %s"), file.c_str(), height.c_str());
    return true;
}

enum : int { CHOICE_IMPORT = 330, CHOICE_EXPORT };   // GROUND PICTURES' two buttons

INT_PTR CALLBACK choice_proc(HWND d, UINT m, WPARAM w, LPARAM) {
    if (m == WM_INITDIALOG) return TRUE;
    if (m != WM_COMMAND) return FALSE;
    const int id = LOWORD(w);
    if (id == IDCANCEL || id == CHOICE_IMPORT || id == CHOICE_EXPORT) {   // the export's is not 2: that is IDCANCEL (Esc)
        EndDialog(d, id == CHOICE_IMPORT ? 1 : id == CHOICE_EXPORT ? 2 : 0);
        return TRUE;
    }
    return FALSE;
}

}  // namespace

int ground_pictures_choice(HWND owner) {
    using namespace dialog;
    DialogTemplate t(ui_wtext("GroundPicturesTitle", "Ground pictures").c_str(), 250, 86);
    t.item(STATIC,
           ui_wtext("GroundPicturesNote", "The ground of this map from a colour picture and a height picture, or this map's ground written as "
                                          "the two pictures (help page 64).")
               .c_str(),
           -1, SS_LEFT, 8, 8, 234, 26);
    t.item(BUTTON, ui_wtext("GroundImportButton", "Import ground...").c_str(), CHOICE_IMPORT, BS_DEFPUSHBUTTON | WS_TABSTOP, 8, 42, 112, 14);
    t.item(BUTTON, ui_wtext("GroundExportButton", "Export ground...").c_str(), CHOICE_EXPORT, BS_PUSHBUTTON | WS_TABSTOP, 130, 42, 112, 14);
    t.item(BUTTON, ui_wtext("ButtonCancel", "Cancel").c_str(), IDCANCEL, BS_PUSHBUTTON | WS_TABSTOP, 192, 66, 50, 14);
    return static_cast<int>(DialogBoxIndirectParamW(GetModuleHandleW(nullptr), t.get(), owner, choice_proc, 0));
}

void ground_import_dialog(HWND owner) {
    Plan p;
    std::string why;
    if (!edit_ground_facts(p.gw, p.gh, p.pw, p.ph, p.track_kept, why)) {
        ui_message_box(owner, ui_printf(ui_format("GroundImportFailed", "the ground was not imported: %s"), why.c_str()).c_str(),
                       ui_text("GroundImportTitle", "Import ground"), MB_OK | MB_ICONWARNING);
        return;
    }
    if (!run_import_dialog(owner, p)) return;
    import_now(p, owner, true);
}

bool ground_import_new_dialog(HWND owner, int& w, int& h) {
    Plan p;
    p.new_map = true;
    if (!run_import_dialog(owner, p)) return false;
    w = p.pw;
    h = p.ph;
    g_pending.on = true;
    g_pending.map.clear();
    g_pending.plan = p;
    return true;
}

// editor_newmap.cpp: the new map was made (its path), or not (empty: the import waiting is dropped).
void ground_import_pending_map(const std::string& map) {
    if (map.empty()) g_pending = Pending();
    else g_pending.map = map;
}

void ground_import_after_load(const std::string& map) {
    if (!g_pending.on) return;
    // the map made (maps\<name>\<name>.map) is the one held: its path ends so (held as the game's own path)
    const std::string& want = g_pending.map;
    if (want.empty() || map.size() < want.size() || _stricmp(map.c_str() + map.size() - want.size(), want.c_str()) != 0 ||
        (map.size() > want.size() && map[map.size() - want.size() - 1] != '\\' && map[map.size() - want.size() - 1] != '/')) {
        patch::log("ground import: the new map %s was waited for, %s held - dropped", g_pending.map.c_str(), map.c_str());
        g_pending = Pending();
        return;
    }
    Plan p = g_pending.plan;
    g_pending = Pending();
    p.new_map = false;   // the map is there now: its picture is the colour picture's size
    p.no_undo = true;
    std::string why;
    if (!edit_ground_facts(p.gw, p.gh, p.pw, p.ph, p.track_kept, why)) {
        edit_message_line(ui_printf(ui_format("GroundImportFailed", "the ground was not imported: %s"), why.c_str()));
        return;
    }
    import_now(p, nullptr, false);
}

void ground_export_dialog(HWND owner) {
    ExportAsk a;
    a.as_seen = g_last.export_seen;
    a.file = g_last.export_file;
    int gw, gh, pw, ph;
    bool kept;
    std::string why;
    if (!edit_ground_facts(gw, gh, pw, ph, kept, why)) {
        ui_message_box(owner, ui_printf(ui_format("GroundExportFailedWhy", "the ground was not exported: %s"), why.c_str()).c_str(),
                       ui_text("GroundExportTitle", "Export ground"), MB_OK | MB_ICONWARNING);
        return;
    }
    using namespace dialog;
    DialogTemplate t(ui_wtext("GroundExportTitle", "Export ground").c_str(), 330, 112);
    t.item(STATIC, ui_wtext("GroundExportFile", "Colour picture:").c_str(), -1, SS_LEFT, 8, 10, 82, 8);
    t.item(EDIT, L"", IDC_EXPORT_FILE, LINE, 92, 8, 174, 12);
    t.item(BUTTON, ui_wtext("GroundImportBrowse", "Browse...").c_str(), IDC_EXPORT_BROWSE, BS_PUSHBUTTON | WS_TABSTOP, 270, 8, 52, 12);
    t.item(STATIC, ui_wtext("GroundImportView", "The colour picture is:").c_str(), -1, SS_LEFT, 8, 28, 82, 8);
    t.item(COMBOBOX, L"", IDC_EXPORT_VIEW, CBS_DROPDOWNLIST | WS_TABSTOP | WS_VSCROLL, 92, 26, 230, 60);
    t.item(STATIC, L"", IDC_EXPORT_NOTE, SS_LEFT | SS_NOPREFIX | WS_BORDER, 8, 44, 314, 42);
    t.item(BUTTON, ui_wtext("ButtonOk", "OK").c_str(), IDOK, BS_DEFPUSHBUTTON | WS_TABSTOP, 214, 92, 50, 14);
    t.item(BUTTON, ui_wtext("ButtonCancel", "Cancel").c_str(), IDCANCEL, BS_PUSHBUTTON | WS_TABSTOP, 272, 92, 50, 14);
    if (DialogBoxIndirectParamW(GetModuleHandleW(nullptr), t.get(), owner, export_proc, reinterpret_cast<LPARAM>(&a)) != 1) return;
    g_last.export_file = a.file;
    g_last.export_seen = a.as_seen;
    std::string said;
    const bool ok = export_now(a.file, a.as_seen, said);
    edit_message_line(said);
    if (!ok) ui_message_box(owner, said.c_str(), ui_text("GroundExportTitle", "Export ground"), MB_OK | MB_ICONWARNING);
}

// ---- test mode ----

namespace {
std::vector<std::string> split_bar(const std::string& text) {
    std::vector<std::string> out;
    size_t start = 0;
    for (size_t at; (at = text.find('|', start)) != std::string::npos; start = at + 1) out.push_back(text.substr(start, at - start));
    out.push_back(text.substr(start));
    return out;
}
}  // namespace

bool ground_import_for_test(const std::string& text) {
    std::vector<std::string> f = split_bar(text);
    std::string name;
    if (!f.empty() && f[0].compare(0, 4, "new:") == 0) {
        name = f[0].substr(4);
        f.erase(f.begin());
    }
    if (f.size() < 3) return false;
    Plan p;
    p.colour = f[0];
    p.height = f[1];
    p.as_seen = f[2] == "seen";
    if (f.size() > 3 && f[3] != "-") p.zero_text = f[3];
    if (f.size() > 4 && f[4] != "-") p.step_text = f[4];
    // the step stands for the dialog's OK: the dialog opened next shows these files (a test sees its note so)
    g_last.colour = p.colour;
    g_last.height = p.height;
    g_last.zero = p.zero_text;
    g_last.step = p.step_text;
    g_last.as_seen = p.as_seen;
    const bool was = ui_english(true);   // LocoFix.log in English
    bool ok = false;
    if (!name.empty()) {
        p.new_map = true;
        analyse(p, true);
        log_note("new map (test)", p);
        if (p.refused.empty()) {
            g_pending.on = true;
            g_pending.map.clear();
            g_pending.plan = p;
            std::string error;
            ok = new_map_from_pictures(name, p.pw, p.ph, error);
            if (!ok) {
                g_pending = Pending();
                patch::log("ground import: the new map was not made - %s", error.c_str());
            }
        }
    } else {
        std::string why;
        if (edit_ground_facts(p.gw, p.gh, p.pw, p.ph, p.track_kept, why)) ok = import_now(p, nullptr, true);
        else patch::log("ground import: %s", why.c_str());
    }
    ui_english(was);
    return ok;
}

bool ground_export_for_test(const std::string& text) {
    const std::vector<std::string> f = split_bar(text);
    if (f.empty() || f[0].empty()) return false;
    const bool was = ui_english(true);
    std::string said;
    const bool ok = export_now(f[0], f.size() > 1 && f[1] == "seen", said);
    if (!ok) patch::log("ground export: %s", said.c_str());
    else edit_message_line(said);
    ui_english(was);
    return ok;
}
