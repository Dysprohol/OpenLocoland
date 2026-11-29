// The surfaces and textures the game cannot make or lock, each a line of LocoFix.log.
//
// White textures on a player's AMD card (Discord, 2026-11-27) left nothing in the logs: the engine's
// Graphics_CreateSurface writes a failure to error.log only for some kinds, without the error code, and a
// failed Lock (a texture's picture written into it) is not written anywhere. So the IDirectDraw7 that the
// game creates (DirectDrawCreateEx, through the exe's import) has CreateSurface, and every surface it
// makes has Lock, answered through ours: the call goes on to dgVoodoo as before, and a failure is written
// with the surface's size, kind (texture, video or system memory, managed, z-buffer...), pixel format and
// the error by its name and code. The slots are replaced in the objects' tables of functions, which
// dgVoodoo shares between its objects of a kind, so LocoFix's own surfaces are covered too. Ours goes in
// at the first surface made; lost_surfaces.cpp's guard of the same Lock slot comes later, over ours, so a
// failed Lock is written here as dgVoodoo answered it before the guard gives the game a stand-in. At most
// MAX_LINES lines a run, then one line that more were left out; DDERR_WASSTILLDRAWING (a Lock that would
// wait, asked not to) is no failure.
//
// Test mode only: LOCOFIX_TEST_SURFACE_FAIL=<n> makes the n-th texture the game asks for fail with
// DDERR_OUTOFVIDEOMEMORY without asking dgVoodoo (the engine then tries the next pixel format, as on a card
// that has no room) - to see the line.
#include "patch.h"
#include <ddraw.h>
#include <cstdio>
#include <cstdlib>

namespace {

// IID_IDirectDraw7 (ddraw.h declares it; its value is in dxguid.lib, which LocoFix does not link)
constexpr GUID DIRECTDRAW7 = {0x15e65ec0, 0x3b9c, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};

constexpr uintptr_t IAT_DirectDrawCreateEx = 0x47501c;
constexpr int SLOT_CREATE_SURFACE = 6;   // IDirectDraw7
constexpr int SLOT_LOCK = 25;            // IDirectDrawSurface7
constexpr int MAX_LINES = 64;
constexpr int MAX_TABLES = 16;

using DirectDrawCreateEx_t = HRESULT(WINAPI*)(GUID*, LPVOID*, REFIID, IUnknown*);
using CreateSurface_t = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*, LPDDSURFACEDESC2, LPDIRECTDRAWSURFACE7*, IUnknown*);
using Lock_t = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, LPRECT, LPDDSURFACEDESC2, DWORD, HANDLE);

DirectDrawCreateEx_t g_create_dd = nullptr;
CreateSurface_t g_create_surface = nullptr;
void** g_dd_table = nullptr;
struct LockTable {
    void** table;
    Lock_t lock;
};
LockTable g_locks[MAX_TABLES] = {};
int g_lock_tables = 0;
int g_lines = 0;
int g_fail_texture = 0;   // test mode: the texture to fail (1 = the first)
int g_textures = 0;

const char* error_name(HRESULT hr) {
    switch (hr) {
    case DDERR_OUTOFVIDEOMEMORY: return "DDERR_OUTOFVIDEOMEMORY";
    case DDERR_OUTOFMEMORY: return "DDERR_OUTOFMEMORY";
    case DDERR_INVALIDPARAMS: return "DDERR_INVALIDPARAMS";
    case DDERR_INVALIDPIXELFORMAT: return "DDERR_INVALIDPIXELFORMAT";
    case DDERR_INVALIDCAPS: return "DDERR_INVALIDCAPS";
    case DDERR_UNSUPPORTED: return "DDERR_UNSUPPORTED";
    case DDERR_UNSUPPORTEDFORMAT: return "DDERR_UNSUPPORTEDFORMAT";
    case DDERR_NOTEXTUREHW: return "DDERR_NOTEXTUREHW";
    case DDERR_NOZBUFFERHW: return "DDERR_NOZBUFFERHW";
    case DDERR_TOOBIGSIZE: return "DDERR_TOOBIGSIZE";
    case DDERR_TOOBIGWIDTH: return "DDERR_TOOBIGWIDTH";
    case DDERR_TOOBIGHEIGHT: return "DDERR_TOOBIGHEIGHT";
    case DDERR_SURFACELOST: return "DDERR_SURFACELOST";
    case DDERR_SURFACEBUSY: return "DDERR_SURFACEBUSY";
    case DDERR_GENERIC: return "DDERR_GENERIC";
    case DDERR_NODIRECTDRAWHW: return "DDERR_NODIRECTDRAWHW";
    case DDERR_PRIMARYSURFACEALREADYEXISTS: return "DDERR_PRIMARYSURFACEALREADYEXISTS";
    case DDERR_NOEXCLUSIVEMODE: return "DDERR_NOEXCLUSIVEMODE";
    case DDERR_WRONGMODE: return "DDERR_WRONGMODE";
    default: return "error";
    }
}

std::string caps_text(const DDSURFACEDESC2& d) {
    if (!(d.dwFlags & DDSD_CAPS)) return "no caps";
    const DWORD c = d.ddsCaps.dwCaps, c2 = d.ddsCaps.dwCaps2;
    std::string s;
    auto add = [&](bool on, const char* name) {
        if (on) s += (s.empty() ? "" : " ") + std::string(name);
    };
    add((c & DDSCAPS_PRIMARYSURFACE) != 0, "primary");
    add((c & DDSCAPS_BACKBUFFER) != 0, "back-buffer");
    add((c & DDSCAPS_FLIP) != 0, "flip");
    add((c & DDSCAPS_OFFSCREENPLAIN) != 0, "offscreen");
    add((c & DDSCAPS_TEXTURE) != 0, "texture");
    add((c & DDSCAPS_ZBUFFER) != 0, "z-buffer");
    add((c & DDSCAPS_3DDEVICE) != 0, "3d-device");
    add((c & DDSCAPS_VIDEOMEMORY) != 0, "video-memory");
    add((c & DDSCAPS_SYSTEMMEMORY) != 0, "system-memory");
    add((c2 & DDSCAPS2_TEXTUREMANAGE) != 0, "managed");
    add((c & DDSCAPS_MIPMAP) != 0, "mipmap");
    return s.empty() ? "plain" : s;
}

std::string format_text(const DDSURFACEDESC2& d) {
    if (!(d.dwFlags & DDSD_PIXELFORMAT)) return "the screen's format";
    const DDPIXELFORMAT& p = d.ddpfPixelFormat;
    char text[160];
    if (p.dwFlags & DDPF_FOURCC) {
        const DWORD f = p.dwFourCC;
        std::snprintf(text, sizeof text, "FOURCC %c%c%c%c", static_cast<char>(f), static_cast<char>(f >> 8), static_cast<char>(f >> 16),
                      static_cast<char>(f >> 24));
    } else if (p.dwFlags & DDPF_PALETTEINDEXED8) {
        std::snprintf(text, sizeof text, "P8");
    } else if (p.dwFlags & DDPF_ZBUFFER) {
        std::snprintf(text, sizeof text, "D%lu", p.dwZBufferBitDepth);
    } else if (p.dwFlags & DDPF_RGB) {
        const DWORD a = (p.dwFlags & DDPF_ALPHAPIXELS) ? p.dwRGBAlphaBitMask : 0;
        const char* name = p.dwRGBBitCount == 16 && p.dwRBitMask == 0xF800 ? "R5G6B5"
                           : p.dwRGBBitCount == 16 && p.dwRBitMask == 0x7C00 && a == 0x8000 ? "A1R5G5B5"
                           : p.dwRGBBitCount == 16 && p.dwRBitMask == 0x7C00 ? "X1R5G5B5"
                           : p.dwRGBBitCount == 16 && p.dwRBitMask == 0x0F00 ? "A4R4G4B4"
                           : p.dwRGBBitCount == 32 && a ? "A8R8G8B8"
                           : p.dwRGBBitCount == 32 ? "X8R8G8B8" : "RGB";
        std::snprintf(text, sizeof text, "%s %lu bit (masks %lX %lX %lX %lX)", name, p.dwRGBBitCount, p.dwRBitMask, p.dwGBitMask,
                      p.dwBBitMask, a);
    } else {
        std::snprintf(text, sizeof text, "pixel format flags %lX", p.dwFlags);
    }
    return text;
}

void log_failure(const char* what, const DDSURFACEDESC2& d, HRESULT hr) {
    if (g_lines > MAX_LINES) return;
    if (g_lines++ == MAX_LINES) {
        patch::log("surface: more failures - not written any more this run");
        return;
    }
    patch::log("surface: %s failed - %lux%lu, %s, %s: %s (%08lX)", what, (d.dwFlags & DDSD_WIDTH) ? d.dwWidth : 0,
               (d.dwFlags & DDSD_HEIGHT) ? d.dwHeight : 0, caps_text(d).c_str(), format_text(d).c_str(), error_name(hr),
               static_cast<unsigned long>(hr));
}

HRESULT STDMETHODCALLTYPE lock(IDirectDrawSurface7* self, LPRECT rect, LPDDSURFACEDESC2 desc, DWORD flags, HANDLE event) {
    void** table = *reinterpret_cast<void***>(self);
    Lock_t original = nullptr;
    for (int i = 0; i < g_lock_tables; ++i)
        if (g_locks[i].table == table) original = g_locks[i].lock;
    if (!original) return DDERR_GENERIC;   // cannot happen: only tables we replaced lead here
    const HRESULT hr = original(self, rect, desc, flags, event);
    if (FAILED(hr) && hr != DDERR_WASSTILLDRAWING) {
        DDSURFACEDESC2 d = {};
        d.dwSize = sizeof d;
        self->GetSurfaceDesc(&d);
        log_failure("Lock", d, hr);
    }
    return hr;
}

// The Lock slot of a surface's table, once per table.
void watch_lock(IDirectDrawSurface7* surface) {
    void** table = *reinterpret_cast<void***>(surface);
    for (int i = 0; i < g_lock_tables; ++i)
        if (g_locks[i].table == table) return;
    if (g_lock_tables == MAX_TABLES || table[SLOT_LOCK] == reinterpret_cast<void*>(&lock)) return;
    g_locks[g_lock_tables++] = {table, reinterpret_cast<Lock_t>(table[SLOT_LOCK])};
    void* ours = reinterpret_cast<void*>(&lock);
    patch::write(reinterpret_cast<uintptr_t>(&table[SLOT_LOCK]), &ours, sizeof ours);
}

HRESULT STDMETHODCALLTYPE create_surface(IDirectDraw7* self, LPDDSURFACEDESC2 desc, LPDIRECTDRAWSURFACE7* surface, IUnknown* outer) {
    const bool texture = desc && (desc->dwFlags & DDSD_CAPS) && (desc->ddsCaps.dwCaps & DDSCAPS_TEXTURE);
    HRESULT hr;
    if (texture && g_fail_texture && ++g_textures == g_fail_texture) {
        hr = DDERR_OUTOFVIDEOMEMORY;
        if (surface) *surface = nullptr;
        patch::log("test mode: texture %d made to fail (LOCOFIX_TEST_SURFACE_FAIL)", g_fail_texture);
    } else {
        hr = g_create_surface(self, desc, surface, outer);
    }
    if (FAILED(hr) && desc) log_failure("CreateSurface", *desc, hr);
    else if (SUCCEEDED(hr) && surface && *surface) watch_lock(*surface);
    return hr;
}

HRESULT WINAPI direct_draw_create(GUID* guid, LPVOID* dd, REFIID iid, IUnknown* outer) {
    const HRESULT hr = g_create_dd(guid, dd, iid, outer);
    if (SUCCEEDED(hr) && dd && *dd && IsEqualIID(iid, DIRECTDRAW7)) {
        void** table = *reinterpret_cast<void***>(*dd);
        if (table != g_dd_table && table[SLOT_CREATE_SURFACE] != reinterpret_cast<void*>(&create_surface)) {
            g_dd_table = table;
            g_create_surface = reinterpret_cast<CreateSurface_t>(table[SLOT_CREATE_SURFACE]);
            void* ours = reinterpret_cast<void*>(&create_surface);
            patch::write(reinterpret_cast<uintptr_t>(&table[SLOT_CREATE_SURFACE]), &ours, sizeof ours);
            patch::log("surface log: on (the failures of CreateSurface and Lock are written here)");
        }
    }
    return hr;
}

}  // namespace

void install_surface_log() {
    char test[8] = {}, value[16] = {};
    if (GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) && test[0] == '1' &&
        GetEnvironmentVariableA("LOCOFIX_TEST_SURFACE_FAIL", value, sizeof value))
        g_fail_texture = std::atoi(value);
    g_create_dd = *reinterpret_cast<DirectDrawCreateEx_t*>(IAT_DirectDrawCreateEx);
    if (!g_create_dd) return;
    void* ours = reinterpret_cast<void*>(&direct_draw_create);
    patch::write(IAT_DirectDrawCreateEx, &ours, sizeof ours);
}
