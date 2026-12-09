// The census of the drawing calls: every DirectDraw and Direct3D 7 method the game and LocoFix call, and the
// shapes of their arguments. A developer's tool for the drawing layer of our own (draw_layer.cpp): it measures
// which part of the two APIs the layer must do, instead of reading it from the decompiled code.
//
// Test mode only, off for players: LOCOFIX_TEST=1 and the registry value DrawCalls = 1 of the game's key (the
// test key in test mode; test_game.ps1 -Reg "DrawCalls=1"). The exe's two DDRAW imports (DirectDrawCreateEx,
// DirectDrawEnumerateExA) are answered through ours, and every object that comes out of them - IDirectDraw7, its
// surfaces, clippers and palettes, IDirect3D7 and the device - has its table of functions taken over: every slot
// counts its calls and goes on to the function that was there (dgVoodoo's, the system's or our own layer's), and
// the slots that matter also note the shape of the call: which kind of surface, the flags, the render state and
// its value, the primitive, its vertex format and how many vertices, and with each draw the states it is drawn
// with. Who called is the immediate caller: the exe, LocoFix or something else (the DDraw itself) - a LocoFix
// guard put over a slot later (lost_surfaces.cpp, surface_log.cpp) calls through ours, so those calls show as
// LocoFix's.
//
// A frame ends at a present: a Flip of the primary surface or a Blt into it. Two files in logs\:
// - draw_calls.txt, written again every 2 s and when the game ends: every method called, how often in all and
//   at most in one frame; every distinct shape with its count and the first and last frame it was seen in; the
//   surfaces made (kind, format, size); the states the draws were drawn with;
// - draw_frames.txt: the calls of each of the first 20 frames, then of every 300 frames on average.
// LocoFix.log gets a line every 600 frames, so a frame can be put next to the level that was loaded then.
#include "patch.h"

#include <initguid.h>
#include <ddraw.h>
#include <d3d.h>
#include <intrin.h>

#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <tuple>
#include <unordered_map>
#include <vector>

extern "C" IMAGE_DOS_HEADER __ImageBase;

namespace {

constexpr uintptr_t IAT_DirectDrawCreateEx = 0x47501c;
constexpr uintptr_t IAT_DirectDrawEnumerateExA = 0x475020;
constexpr uintptr_t EXE_START = 0x400000, EXE_END = 0x608000;

enum Iface { DD7, SURF, CLIP, PAL, D3D, DEV, IFACES };
const char* const IFACE_NAME[IFACES] = {"DirectDraw7", "Surface7", "Clipper", "Palette", "Direct3D7", "Device7"};
const char* const DD7_SLOTS[] = {"QueryInterface", "AddRef", "Release", "Compact", "CreateClipper", "CreatePalette",
    "CreateSurface", "DuplicateSurface", "EnumDisplayModes", "EnumSurfaces", "FlipToGDISurface", "GetCaps",
    "GetDisplayMode", "GetFourCCCodes", "GetGDISurface", "GetMonitorFrequency", "GetScanLine", "GetVerticalBlankStatus",
    "Initialize", "RestoreDisplayMode", "SetCooperativeLevel", "SetDisplayMode", "WaitForVerticalBlank",
    "GetAvailableVidMem", "GetSurfaceFromDC", "RestoreAllSurfaces", "TestCooperativeLevel", "GetDeviceIdentifier",
    "StartModeTest", "EvaluateMode"};
const char* const SURF_SLOTS[] = {"QueryInterface", "AddRef", "Release", "AddAttachedSurface", "AddOverlayDirtyRect",
    "Blt", "BltBatch", "BltFast", "DeleteAttachedSurface", "EnumAttachedSurfaces", "EnumOverlayZOrders", "Flip",
    "GetAttachedSurface", "GetBltStatus", "GetCaps", "GetClipper", "GetColorKey", "GetDC", "GetFlipStatus",
    "GetOverlayPosition", "GetPalette", "GetPixelFormat", "GetSurfaceDesc", "Initialize", "IsLost", "Lock", "ReleaseDC",
    "Restore", "SetClipper", "SetColorKey", "SetOverlayPosition", "SetPalette", "Unlock", "UpdateOverlay",
    "UpdateOverlayDisplay", "UpdateOverlayZOrder", "GetDDInterface", "PageLock", "PageUnlock", "SetSurfaceDesc",
    "SetPrivateData", "GetPrivateData", "FreePrivateData", "GetUniquenessValue", "ChangeUniquenessValue", "SetPriority",
    "GetPriority", "SetLOD", "GetLOD"};
const char* const CLIP_SLOTS[] = {"QueryInterface", "AddRef", "Release", "GetClipList", "GetHWnd", "Initialize",
    "IsClipListChanged", "SetClipList", "SetHWnd"};
const char* const PAL_SLOTS[] = {"QueryInterface", "AddRef", "Release", "GetCaps", "GetEntries", "Initialize", "SetEntries"};
const char* const D3D_SLOTS[] = {"QueryInterface", "AddRef", "Release", "EnumDevices", "CreateDevice", "CreateVertexBuffer",
    "EnumZBufferFormats", "EvictManagedTextures"};
const char* const DEV_SLOTS[] = {"QueryInterface", "AddRef", "Release", "GetCaps", "EnumTextureFormats", "BeginScene",
    "EndScene", "GetDirect3D", "SetRenderTarget", "GetRenderTarget", "Clear", "SetTransform", "GetTransform",
    "SetViewport", "MultiplyTransform", "GetViewport", "SetMaterial", "GetMaterial", "SetLight", "GetLight",
    "SetRenderState", "GetRenderState", "BeginStateBlock", "EndStateBlock", "PreLoad", "DrawPrimitive",
    "DrawIndexedPrimitive", "SetClipStatus", "GetClipStatus", "DrawPrimitiveStrided", "DrawIndexedPrimitiveStrided",
    "DrawPrimitiveVB", "DrawIndexedPrimitiveVB", "ComputeSphereVisibility", "GetTexture", "SetTexture",
    "GetTextureStageState", "SetTextureStageState", "ValidateDevice", "ApplyStateBlock", "CaptureStateBlock",
    "DeleteStateBlock", "CreateStateBlock", "Load", "LightEnable", "GetLightEnable", "SetClipPlane", "GetClipPlane",
    "GetInfo"};
const char* const* const SLOT_NAMES[IFACES] = {DD7_SLOTS, SURF_SLOTS, CLIP_SLOTS, PAL_SLOTS, D3D_SLOTS, DEV_SLOTS};
constexpr int SLOT_COUNT[IFACES] = {30, 49, 9, 7, 8, 49};
constexpr int MAX_SLOTS = 49;

// ---- tables of functions taken over ----

struct Table {
    Iface iface;
    void** vtable;
    void* original[MAX_SLOTS];
    uint32_t calls[MAX_SLOTS];   // counted by the thunks of the slots without a handler of their own
    uint8_t* thunks;
};
std::vector<Table*> g_tables;

Table* table_of(void* object) {
    void** vtable = *static_cast<void***>(object);
    for (Table* t : g_tables)
        if (t->vtable == vtable) return t;
    return nullptr;
}

template <class F> F original(void* self, int slot) {
    Table* t = table_of(self);
    return t ? reinterpret_cast<F>(t->original[slot]) : nullptr;
}

// ---- who called ----

uintptr_t g_self_start = 0, g_self_end = 0;

int caller_of(void* return_address) {
    const auto a = reinterpret_cast<uintptr_t>(return_address);
    if (a >= EXE_START && a < EXE_END) return 0;
    if (a >= g_self_start && a < g_self_end) return 1;
    return 2;
}
const char* const CALLER_NAME[] = {"exe", "LocoFix", "other"};

// ---- surfaces and their kinds ----

std::vector<std::string> g_kinds;   // a surface's kind as text, interned
std::unordered_map<void*, int> g_surface_kind;

int intern_kind(const std::string& text) {
    for (size_t i = 0; i < g_kinds.size(); ++i)
        if (g_kinds[i] == text) return static_cast<int>(i) + 1;
    g_kinds.push_back(text);
    return static_cast<int>(g_kinds.size());
}

std::string format_text(const DDPIXELFORMAT& p) {
    char text[64];
    if (p.dwFlags & DDPF_FOURCC) {
        const DWORD f = p.dwFourCC;
        std::snprintf(text, sizeof text, "%c%c%c%c", static_cast<char>(f), static_cast<char>(f >> 8), static_cast<char>(f >> 16),
                      static_cast<char>(f >> 24));
    } else if (p.dwFlags & DDPF_PALETTEINDEXED8) {
        return "P8";
    } else if (p.dwFlags & DDPF_ZBUFFER) {
        std::snprintf(text, sizeof text, "D%lu", p.dwZBufferBitDepth);
    } else if (p.dwFlags & DDPF_RGB) {
        const DWORD a = (p.dwFlags & DDPF_ALPHAPIXELS) ? p.dwRGBAlphaBitMask : 0;
        if (p.dwRGBBitCount == 16 && p.dwRBitMask == 0xF800) return "R5G6B5";
        if (p.dwRGBBitCount == 16 && p.dwRBitMask == 0x7C00) return a ? "A1R5G5B5" : "X1R5G5B5";
        if (p.dwRGBBitCount == 16 && p.dwRBitMask == 0x0F00) return "A4R4G4B4";
        if (p.dwRGBBitCount == 32) return a ? "A8R8G8B8" : "X8R8G8B8";
        std::snprintf(text, sizeof text, "RGB%lu %lX", p.dwRGBBitCount, p.dwRBitMask);
    } else {
        std::snprintf(text, sizeof text, "pf%lX", p.dwFlags);
    }
    return text;
}

std::string caps_text(DWORD c, DWORD c2) {
    std::string s;
    auto add = [&](bool on, const char* name) {
        if (on) s += (s.empty() ? "" : "+") + std::string(name);
    };
    add((c & DDSCAPS_PRIMARYSURFACE) != 0, "primary");
    add((c & DDSCAPS_BACKBUFFER) != 0, "backbuffer");
    add((c & DDSCAPS_FRONTBUFFER) != 0, "frontbuffer");
    add((c & DDSCAPS_FLIP) != 0, "flip");
    add((c & DDSCAPS_COMPLEX) != 0, "complex");
    add((c & DDSCAPS_OFFSCREENPLAIN) != 0, "offscreen");
    add((c & DDSCAPS_TEXTURE) != 0, "texture");
    add((c & DDSCAPS_ZBUFFER) != 0, "zbuffer");
    add((c & DDSCAPS_3DDEVICE) != 0, "3d");
    add((c & DDSCAPS_VIDEOMEMORY) != 0, "video");
    add((c & DDSCAPS_LOCALVIDMEM) != 0, "local");
    add((c & DDSCAPS_SYSTEMMEMORY) != 0, "system");
    add((c & DDSCAPS_MIPMAP) != 0, "mipmap");
    add((c2 & DDSCAPS2_TEXTUREMANAGE) != 0, "managed");
    add((c2 & DDSCAPS2_D3DTEXTUREMANAGE) != 0, "d3dmanaged");
    return s.empty() ? "plain" : s;
}

// The kind of a surface from what it says of itself: caps and pixel format (not the size).
int kind_of(IDirectDrawSurface7* s) {
    if (!s) return 0;
    auto it = g_surface_kind.find(s);
    if (it != g_surface_kind.end()) return it->second;
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    int kind = intern_kind("?");
    using GetDesc_t = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, DDSURFACEDESC2*);
    auto get = original<GetDesc_t>(s, 22);
    if (!get) get = reinterpret_cast<GetDesc_t>((*reinterpret_cast<void***>(s))[22]);
    if (SUCCEEDED(get(s, &d)))
        kind = intern_kind(caps_text(d.ddsCaps.dwCaps, d.ddsCaps.dwCaps2) + " " + format_text(d.ddpfPixelFormat));
    g_surface_kind[s] = kind;
    return kind;
}

std::string kind_name(int kind) {
    if (kind == 0) return "none";
    return kind > 0 && kind <= static_cast<int>(g_kinds.size()) ? g_kinds[kind - 1] : "?";
}

// ---- shapes ----

struct Shape {
    uint8_t iface, slot, caller, pad;
    uint32_t v[6];
    bool operator==(const Shape& o) const {
        return iface == o.iface && slot == o.slot && caller == o.caller && std::equal(v, v + 6, o.v);
    }
};
struct ShapeHash {
    size_t operator()(const Shape& s) const {
        size_t h = s.iface * 131u + s.slot * 7u + s.caller;
        for (uint32_t x : s.v) h = h * 1000003u ^ x;
        return h;
    }
};
struct Seen {
    uint64_t count = 0;
    uint32_t first = 0, last = 0;
};
std::unordered_map<Shape, Seen, ShapeHash> g_shapes;
uint64_t g_handled[IFACES][MAX_SLOTS];   // calls of the slots with a handler of their own
uint32_t g_frame = 0;

// One call of a method with a handler of its own: its count, and its shape.
void note(Iface iface, int slot, void* return_address, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0,
          uint32_t e = 0, uint32_t f = 0) {
    ++g_handled[iface][slot];
    Shape s = {static_cast<uint8_t>(iface), static_cast<uint8_t>(slot), static_cast<uint8_t>(caller_of(return_address)), 0,
               {a, b, c, d, e, f}};
    Seen& seen = g_shapes[s];
    if (seen.count++ == 0) seen.first = g_frame;
    seen.last = g_frame;
}

// Counts of calls by method: what the thunks counted and what the handlers noted.
uint64_t g_prev[IFACES][MAX_SLOTS];       // at the last frame's end
uint64_t g_max_frame[IFACES][MAX_SLOTS];  // most calls in one frame
uint64_t g_window[IFACES][MAX_SLOTS];     // since the last frame line

uint64_t total_calls(int iface, int slot) {
    uint64_t n = g_handled[iface][slot];
    for (Table* t : g_tables)
        if (t->iface == iface) n += t->calls[slot];
    return n;
}

// ---- states at a draw ----

DWORD g_render_state[256];
bool g_render_state_set[256];
DWORD g_stage_state[2][32];
bool g_stage_state_set[2][32];
int g_texture_kind[2];

struct DrawState {
    uint32_t v[32];
    bool operator<(const DrawState& o) const { return std::lexicographical_compare(v, v + 32, o.v, o.v + 32); }
};
std::map<DrawState, Seen> g_draw_states;

const uint32_t UNSET = 0xFFFFFFFF;
uint32_t rs(int state) { return g_render_state_set[state] ? g_render_state[state] : UNSET; }
uint32_t ts(int stage, int type) { return g_stage_state_set[stage][type] ? g_stage_state[stage][type] : UNSET; }

// The render states listed in draw_calls.txt with each draw's states, by name.
struct Named {
    int state;
    const char* name;
};
const Named DRAW_RENDER_STATES[] = {
    {D3DRENDERSTATE_ZENABLE, "ZENABLE"}, {D3DRENDERSTATE_ZWRITEENABLE, "ZWRITE"}, {D3DRENDERSTATE_ZFUNC, "ZFUNC"},
    {D3DRENDERSTATE_ALPHABLENDENABLE, "BLEND"}, {D3DRENDERSTATE_SRCBLEND, "SRC"}, {D3DRENDERSTATE_DESTBLEND, "DEST"},
    {D3DRENDERSTATE_ALPHATESTENABLE, "ATEST"}, {D3DRENDERSTATE_ALPHAFUNC, "AFUNC"}, {D3DRENDERSTATE_ALPHAREF, "AREF"},
    {D3DRENDERSTATE_CULLMODE, "CULL"}, {D3DRENDERSTATE_FOGENABLE, "FOG"}, {D3DRENDERSTATE_SPECULARENABLE, "SPECULAR"},
    {D3DRENDERSTATE_DITHERENABLE, "DITHER"}, {D3DRENDERSTATE_SHADEMODE, "SHADE"}, {D3DRENDERSTATE_COLORKEYENABLE, "CKEY"},
    {D3DRENDERSTATE_STENCILENABLE, "STENCIL"}, {D3DRENDERSTATE_LIGHTING, "LIGHTING"}, {D3DRENDERSTATE_FILLMODE, "FILL"},
};
struct NamedStage {
    int stage, type;
    const char* name;
};
const NamedStage DRAW_STAGE_STATES[] = {
    {0, D3DTSS_COLOROP, "COP0"}, {0, D3DTSS_COLORARG1, "CA1"}, {0, D3DTSS_COLORARG2, "CA2"}, {0, D3DTSS_ALPHAOP, "AOP0"},
    {0, D3DTSS_ALPHAARG1, "AA1"}, {0, D3DTSS_ALPHAARG2, "AA2"}, {0, D3DTSS_MAGFILTER, "MAG"}, {0, D3DTSS_MINFILTER, "MIN"},
    {0, D3DTSS_ADDRESS, "ADDR"}, {1, D3DTSS_COLOROP, "COP1"}, {1, D3DTSS_ALPHAOP, "AOP1"},
};
constexpr int DRAW_RS = sizeof DRAW_RENDER_STATES / sizeof DRAW_RENDER_STATES[0];
constexpr int DRAW_TS = sizeof DRAW_STAGE_STATES / sizeof DRAW_STAGE_STATES[0];
static_assert(DRAW_RS + DRAW_TS + 1 <= 32, "a draw's states fit DrawState");

void note_draw_state(uint32_t primitive, uint32_t fvf) {
    DrawState d = {};
    int i = 0;
    d.v[i++] = primitive << 16 | (fvf & 0xFFFF);
    for (const Named& n : DRAW_RENDER_STATES) d.v[i++] = rs(n.state);
    for (const NamedStage& n : DRAW_STAGE_STATES) d.v[i++] = ts(n.stage, n.type);
    // the texture of stage 0 in the last slot
    d.v[31] = static_cast<uint32_t>(g_texture_kind[0]);
    Seen& seen = g_draw_states[d];
    if (seen.count++ == 0) seen.first = g_frame;
    seen.last = g_frame;
}

// ---- output ----

DWORD g_started = 0, g_last_write = 0, g_window_started = 0;
uint32_t g_window_frames = 0;
bool g_on = false;

std::string guid_text(const GUID& g) {
    struct Known {
        const GUID* guid;
        const char* name;
    };
    static const Known known[] = {
        {&IID_IDirectDraw, "IID_IDirectDraw"}, {&IID_IDirectDraw2, "IID_IDirectDraw2"}, {&IID_IDirectDraw4, "IID_IDirectDraw4"},
        {&IID_IDirectDraw7, "IID_IDirectDraw7"}, {&IID_IDirectDrawSurface, "IID_IDirectDrawSurface"},
        {&IID_IDirectDrawSurface4, "IID_IDirectDrawSurface4"}, {&IID_IDirectDrawSurface7, "IID_IDirectDrawSurface7"},
        {&IID_IDirectDrawGammaControl, "IID_IDirectDrawGammaControl"}, {&IID_IDirectDrawColorControl, "IID_IDirectDrawColorControl"},
        {&IID_IDirect3D7, "IID_IDirect3D7"}, {&IID_IDirect3D3, "IID_IDirect3D3"}, {&IID_IDirect3DHALDevice, "IID_IDirect3DHALDevice"},
        {&IID_IDirect3DTnLHalDevice, "IID_IDirect3DTnLHalDevice"}, {&IID_IDirect3DRGBDevice, "IID_IDirect3DRGBDevice"},
        {&IID_IDirect3DRefDevice, "IID_IDirect3DRefDevice"}, {&IID_IDirect3DTexture2, "IID_IDirect3DTexture2"},
        {&IID_IDirect3DDevice7, "IID_IDirect3DDevice7"},
    };
    for (const Known& k : known)
        if (IsEqualGUID(*k.guid, g)) return k.name;
    char text[48];
    std::snprintf(text, sizeof text, "{%08lX-%04X-%04X-...}", g.Data1, g.Data2, g.Data3);
    return text;
}
std::vector<std::pair<uint32_t, std::string>> g_guids;   // a GUID's Data1 -> its name (the shapes keep Data1)
uint32_t guid_id(const GUID* g) {
    if (!g) return 0;
    for (auto& k : g_guids)
        if (k.first == g->Data1) return k.first;
    g_guids.emplace_back(g->Data1, guid_text(*g));
    return g->Data1;
}
std::string guid_name(uint32_t id) {
    if (!id) return "null";
    for (auto& k : g_guids)
        if (k.first == id) return k.second;
    return "?";
}

std::string render_state_name(uint32_t state) {
    for (const Named& n : DRAW_RENDER_STATES)
        if (static_cast<uint32_t>(n.state) == state) return n.name;
    switch (state) {
    case D3DRENDERSTATE_TEXTUREFACTOR: return "TEXTUREFACTOR";
    case D3DRENDERSTATE_FOGCOLOR: return "FOGCOLOR";
    case D3DRENDERSTATE_TEXTUREPERSPECTIVE: return "TEXTUREPERSPECTIVE";
    case D3DRENDERSTATE_LASTPIXEL: return "LASTPIXEL";
    case D3DRENDERSTATE_ZBIAS: return "ZBIAS";
    case D3DRENDERSTATE_CLIPPING: return "CLIPPING";
    case D3DRENDERSTATE_ANTIALIAS: return "ANTIALIAS";
    }
    return "state" + std::to_string(state);
}

// The text of a shape's arguments, by method.
std::string shape_text(const Shape& s) {
    char t[400];
    const uint32_t* v = s.v;
    const std::string ka = s.iface == SURF || (s.iface == DEV && s.slot == 8) ? kind_name(static_cast<int>(v[0])) : std::string();
    switch (s.iface) {
    case DD7:
        switch (s.slot) {
        case 0: return "iid " + guid_name(v[0]);
        case 4: std::snprintf(t, sizeof t, "flags %X", v[0]); return t;
        case 5: std::snprintf(t, sizeof t, "flags %X", v[0]); return t;
        case 6: std::snprintf(t, sizeof t, "%s, %ux%u, back buffers %u, result %08X", kind_name(static_cast<int>(v[0])).c_str(), v[1],
                              v[2], v[3], v[4]); return t;
        case 8: std::snprintf(t, sizeof t, "flags %X, desc %s", v[0], v[1] ? "given" : "null"); return t;
        case 20: std::snprintf(t, sizeof t, "flags %X (%s%s%s%s%s), hwnd %s", v[0], v[0] & DDSCL_FULLSCREEN ? "FULLSCREEN " : "",
                               v[0] & DDSCL_EXCLUSIVE ? "EXCLUSIVE " : "", v[0] & DDSCL_NORMAL ? "NORMAL " : "",
                               v[0] & DDSCL_MULTITHREADED ? "MULTITHREADED " : "", v[0] & DDSCL_FPUPRESERVE ? "FPUPRESERVE" : "",
                               v[1] ? "given" : "null"); return t;
        case 21: std::snprintf(t, sizeof t, "%ux%u, %u bit, %u Hz, flags %X, result %08X", v[0], v[1], v[2], v[3], v[4], v[5]); return t;
        case 25: std::snprintf(t, sizeof t, "result %08X", v[0]); return t;
        case 10: std::snprintf(t, sizeof t, "result %08X", v[0]); return t;
        }
        break;
    case SURF:
        switch (s.slot) {
        case 0: return ka + ", iid " + guid_name(v[1]);
        case 3: return ka + " <- " + kind_name(static_cast<int>(v[1]));
        case 5:
            std::snprintf(t, sizeof t, "%s <- %s, flags %X%s%s%s%s, %s, fill %X", ka.c_str(), kind_name(static_cast<int>(v[1])).c_str(), v[2],
                          v[2] & DDBLT_COLORFILL ? " COLORFILL" : "", v[2] & DDBLT_DEPTHFILL ? " DEPTHFILL" : "",
                          v[2] & DDBLT_KEYSRC ? " KEYSRC" : "", v[2] & DDBLT_WAIT ? " WAIT" : "",
                          v[3] == 0 ? "same size" : v[3] == 1 ? "stretched" : v[3] == 2 ? "no source" : v[3] == 3 ? "whole to whole" : "?",
                          v[4]);
            return t;
        case 7: std::snprintf(t, sizeof t, "%s <- %s, flags %X", ka.c_str(), kind_name(static_cast<int>(v[1])).c_str(), v[2]); return t;
        case 11: std::snprintf(t, sizeof t, "%s, target %s, flags %X", ka.c_str(), v[1] ? "given" : "null", v[2]); return t;
        case 12: std::snprintf(t, sizeof t, "%s, caps %s, result %08X", ka.c_str(), caps_text(v[1], 0).c_str(), v[2]); return t;
        case 25:
            std::snprintf(t, sizeof t, "%s, rect %s, flags %X%s%s%s%s%s, result %08X", ka.c_str(), v[1] == 0 ? "none" : v[1] == 1 ? "whole" : "part",
                          v[2], v[2] & DDLOCK_WAIT ? " WAIT" : "", v[2] & DDLOCK_READONLY ? " READONLY" : "",
                          v[2] & DDLOCK_WRITEONLY ? " WRITEONLY" : "", v[2] & DDLOCK_NOSYSLOCK ? " NOSYSLOCK" : "",
                          v[2] & DDLOCK_DISCARDCONTENTS ? " DISCARD" : "", v[3]);
            return t;
        case 32: std::snprintf(t, sizeof t, "%s, rect %s", ka.c_str(), v[1] ? "given" : "null"); return t;
        case 28: std::snprintf(t, sizeof t, "%s, clipper %s", ka.c_str(), v[1] ? "given" : "null"); return t;
        case 29: std::snprintf(t, sizeof t, "%s, flags %X, key %X..%X", ka.c_str(), v[1], v[2], v[3]); return t;
        case 31: std::snprintf(t, sizeof t, "%s, palette %s", ka.c_str(), v[1] ? "given" : "null"); return t;
        case 24: std::snprintf(t, sizeof t, "%s, result %08X", ka.c_str(), v[1]); return t;
        case 27: std::snprintf(t, sizeof t, "%s, result %08X", ka.c_str(), v[1]); return t;
        default: return ka;
        }
    case CLIP:
        switch (s.slot) {
        case 7: std::snprintf(t, sizeof t, "list %s, %u rects", v[0] ? "given" : "null", v[1]); return t;
        case 8: std::snprintf(t, sizeof t, "flags %X, hwnd %s", v[0], v[1] ? "given" : "null"); return t;
        }
        break;
    case PAL:
        if (s.slot == 6) { std::snprintf(t, sizeof t, "flags %X, start %u, count %u", v[0], v[1], v[2]); return t; }
        break;
    case D3D:
        switch (s.slot) {
        case 0: return "iid " + guid_name(v[0]);
        case 4: std::snprintf(t, sizeof t, "%s, target %s, result %08X", guid_name(v[0]).c_str(), kind_name(static_cast<int>(v[1])).c_str(), v[2]);
            return t;
        case 6: return "device " + guid_name(v[0]);
        }
        break;
    case DEV:
        switch (s.slot) {
        case 8: std::snprintf(t, sizeof t, "%s, flags %X, result %08X", ka.c_str(), v[1], v[2]); return t;
        case 10: std::snprintf(t, sizeof t, "%u rects, flags %X%s%s%s, z %08X, colour %s", v[0], v[1], v[1] & D3DCLEAR_TARGET ? " TARGET" : "",
                               v[1] & D3DCLEAR_ZBUFFER ? " ZBUFFER" : "", v[1] & D3DCLEAR_STENCIL ? " STENCIL" : "", v[2], v[3] ? "nonzero" : "0");
            return t;
        case 13: std::snprintf(t, sizeof t, "%s, minz %08X maxz %08X", v[0] ? "at 0,0" : "offset", v[1], v[2]); return t;
        case 20:
            if (v[1] == UNSET) return render_state_name(v[0]) + " = (a colour or value)";
            std::snprintf(t, sizeof t, "%s = %u", render_state_name(v[0]).c_str(), v[1]); return t;
        case 21: return render_state_name(v[0]);
        case 25:
            std::snprintf(t, sizeof t, "%s, fvf %X, %s vertices, flags %X",
                          v[0] == D3DPT_POINTLIST ? "POINTLIST" : v[0] == D3DPT_LINELIST ? "LINELIST" : v[0] == D3DPT_LINESTRIP ? "LINESTRIP"
                          : v[0] == D3DPT_TRIANGLELIST ? "TRIANGLELIST" : v[0] == D3DPT_TRIANGLESTRIP ? "TRIANGLESTRIP"
                          : v[0] == D3DPT_TRIANGLEFAN ? "TRIANGLEFAN" : "?",
                          v[1], v[2] <= 8 ? std::to_string(v[2]).c_str() : v[2] <= 32 ? "9-32" : v[2] <= 128 ? "33-128" : "over 128", v[3]);
            return t;
        case 35: std::snprintf(t, sizeof t, "stage %u, %s", v[0], kind_name(static_cast<int>(v[1])).c_str()); return t;
        case 36: std::snprintf(t, sizeof t, "stage %u, type %u", v[0], v[1]); return t;
        case 37: std::snprintf(t, sizeof t, "stage %u, type %u = %u", v[0], v[1], v[2]); return t;
        case 5:
        case 6: std::snprintf(t, sizeof t, "result %08X", v[0]); return t;
        }
        break;
    }
    std::string any;
    for (int i = 0; i < 6; ++i)
        if (v[i]) any += (any.empty() ? "" : ", ") + std::to_string(v[i]);
    return any;
}

std::string value_text(uint32_t v) { return v == UNSET ? "-" : std::to_string(v); }

void write_report() {
    const std::string path = patch::log_folder() + "draw_calls.txt";
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return;
    const double seconds = (GetTickCount() - g_started) / 1000.0;
    std::fprintf(f, "Drawing calls of this run: %u frames in %.1f s (draw_census.cpp)\n\n", g_frame, seconds);
    std::fprintf(f, "== Methods called (all calls, most in one frame) ==\n");
    for (int i = 0; i < IFACES; ++i)
        for (int s = 0; s < SLOT_COUNT[i]; ++s) {
            const uint64_t n = total_calls(i, s);
            if (n) std::fprintf(f, "%-10s %-26s %10llu  max/frame %llu\n", IFACE_NAME[i], SLOT_NAMES[i][s], n, g_max_frame[i][s]);
        }
    std::fprintf(f, "\n== Shapes (count, frames first..last, caller: method: arguments) ==\n");
    std::vector<std::pair<std::string, Seen>> lines;
    for (auto& e : g_shapes) {
        const Shape& s = e.first;
        lines.emplace_back(std::string(IFACE_NAME[s.iface]) + "." + SLOT_NAMES[s.iface][s.slot] + " [" + CALLER_NAME[s.caller] + "] " +
                               shape_text(s), e.second);
    }
    std::sort(lines.begin(), lines.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
    for (auto& l : lines)
        std::fprintf(f, "%10llu  %6u..%-6u  %s\n", l.second.count, l.second.first, l.second.last, l.first.c_str());
    std::fprintf(f, "\n== Surface kinds seen ==\n");
    for (size_t i = 0; i < g_kinds.size(); ++i) std::fprintf(f, "%3zu  %s\n", i + 1, g_kinds[i].c_str());
    std::fprintf(f, "\n== States of the draws (count, frames, primitive/fvf, then the states; - = never set) ==\n");
    for (auto& e : g_draw_states) {
        const DrawState& d = e.first;
        std::string text;
        char head[64];
        std::snprintf(head, sizeof head, "prim %u fvf %X", d.v[0] >> 16, d.v[0] & 0xFFFF);
        text = head;
        int i = 1;
        for (const Named& n : DRAW_RENDER_STATES) text += std::string(" ") + n.name + "=" + value_text(d.v[i++]);
        for (const NamedStage& n : DRAW_STAGE_STATES) text += std::string(" ") + n.name + "=" + value_text(d.v[i++]);
        text += " tex0=" + kind_name(static_cast<int>(d.v[31]));
        std::fprintf(f, "%10llu  %6u..%-6u  %s\n", e.second.count, e.second.first, e.second.last, text.c_str());
    }
    std::fclose(f);
}

void write_frame_line(const char* what, uint32_t frames, double ms) {
    const std::string path = patch::log_folder() + "draw_frames.txt";
    FILE* f = std::fopen(path.c_str(), "a");
    if (!f) return;
    std::fprintf(f, "%s %u (%.1f s, %.2f ms a frame):", what, g_frame, (GetTickCount() - g_started) / 1000.0, ms);
    for (int i = 0; i < IFACES; ++i)
        for (int s = 0; s < SLOT_COUNT[i]; ++s)
            if (g_window[i][s])
                std::fprintf(f, " %s.%s %.1f", IFACE_NAME[i], SLOT_NAMES[i][s], static_cast<double>(g_window[i][s]) / frames);
    std::fputc('\n', f);
    std::fclose(f);
}

// A present: the frame's counts closed.
void end_frame() {
    ++g_frame;
    for (int i = 0; i < IFACES; ++i)
        for (int s = 0; s < SLOT_COUNT[i]; ++s) {
            const uint64_t n = total_calls(i, s), d = n - g_prev[i][s];
            g_prev[i][s] = n;
            g_max_frame[i][s] = (std::max)(g_max_frame[i][s], d);
            g_window[i][s] += d;
        }
    ++g_window_frames;
    const DWORD now = GetTickCount();
    const bool first = g_frame <= 20;
    if (first || g_window_frames >= 300) {
        write_frame_line(first ? "frame" : "frames to", g_window_frames, static_cast<double>(now - g_window_started) / g_window_frames);
        std::memset(g_window, 0, sizeof g_window);
        g_window_frames = 0;
        g_window_started = now;
    }
    if (g_frame % 600 == 0) patch::log("draw calls: frame %u", g_frame);
    if (now - g_last_write >= 2000) {
        g_last_write = now;
        write_report();
    }
}

// ---- taking a table over ----

void watch(Iface iface, void* object);
void set_handlers(Table* t);

Table* take_over(Iface iface, void** vtable) {
    for (Table* t : g_tables)
        if (t->vtable == vtable) return t;
    auto* t = new Table();
    t->iface = iface;
    t->vtable = vtable;
    const int n = SLOT_COUNT[iface];
    t->thunks = static_cast<uint8_t*>(VirtualAlloc(nullptr, n * 12, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE));
    if (!t->thunks) {
        delete t;
        return nullptr;
    }
    for (int s = 0; s < n; ++s) t->original[s] = vtable[s];
    g_tables.push_back(t);   // before the writes: a call right after them finds its table
    std::vector<void*> slots(vtable, vtable + n);
    for (int s = 0; s < n; ++s) {
        // inc dword ptr [calls + s] / jmp dword ptr [original + s]
        uint8_t* code = t->thunks + s * 12;
        code[0] = 0xFF;
        code[1] = 0x05;
        const uint32_t counter = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&t->calls[s]));
        std::memcpy(code + 2, &counter, 4);
        code[6] = 0xFF;
        code[7] = 0x25;
        const uint32_t target = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&t->original[s]));
        std::memcpy(code + 8, &target, 4);
        slots[s] = code;
    }
    FlushInstructionCache(GetCurrentProcess(), t->thunks, n * 12);
    t->vtable = vtable;
    // the handlers of their own replace the thunks of their slots
    Table probe = *t;
    for (int s = 0; s < n; ++s) probe.original[s] = slots[s];
    set_handlers(&probe);
    patch::write(reinterpret_cast<uintptr_t>(vtable), probe.original, n * sizeof(void*));
    patch::log("draw calls: %s table %p taken over (%d slots)", IFACE_NAME[iface], static_cast<void*>(vtable), n);
    return t;
}

void watch(Iface iface, void* object) {
    if (!object || !g_on) return;
    void** vtable = *static_cast<void***>(object);
    take_over(iface, vtable);
}

// ---- handlers: IDirectDraw7 ----

#define ORIGINAL(type, slot) auto o = original<type>(self, slot); if (!o) return E_FAIL

HRESULT STDMETHODCALLTYPE dd_query(IDirectDraw7* self, REFIID iid, void** out) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*, REFIID, void**);
    ORIGINAL(F, 0);
    const HRESULT hr = o(self, iid, out);
    note(DD7, 0, _ReturnAddress(), guid_id(&iid));
    if (SUCCEEDED(hr) && out && *out) {
        if (IsEqualIID(iid, IID_IDirect3D7)) watch(D3D, *out);
        else if (IsEqualIID(iid, IID_IDirectDraw7)) watch(DD7, *out);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE dd_create_clipper(IDirectDraw7* self, DWORD flags, LPDIRECTDRAWCLIPPER* out, IUnknown* outer) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*, DWORD, LPDIRECTDRAWCLIPPER*, IUnknown*);
    ORIGINAL(F, 4);
    const HRESULT hr = o(self, flags, out, outer);
    note(DD7, 4, _ReturnAddress(), flags);
    if (SUCCEEDED(hr) && out) watch(CLIP, *out);
    return hr;
}

HRESULT STDMETHODCALLTYPE dd_create_palette(IDirectDraw7* self, DWORD flags, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE* out, IUnknown* outer) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*, DWORD, LPPALETTEENTRY, LPDIRECTDRAWPALETTE*, IUnknown*);
    ORIGINAL(F, 5);
    const HRESULT hr = o(self, flags, entries, out, outer);
    note(DD7, 5, _ReturnAddress(), flags);
    if (SUCCEEDED(hr) && out) watch(PAL, *out);
    return hr;
}

HRESULT STDMETHODCALLTYPE dd_create_surface(IDirectDraw7* self, LPDDSURFACEDESC2 desc, LPDIRECTDRAWSURFACE7* out, IUnknown* outer) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*, LPDDSURFACEDESC2, LPDIRECTDRAWSURFACE7*, IUnknown*);
    ORIGINAL(F, 6);
    const HRESULT hr = o(self, desc, out, outer);
    int asked = 0;
    if (desc) {
        const std::string format = (desc->dwFlags & DDSD_PIXELFORMAT) ? format_text(desc->ddpfPixelFormat) : "screen-format";
        asked = intern_kind(caps_text(desc->ddsCaps.dwCaps, desc->ddsCaps.dwCaps2) + " " + format);
    }
    note(DD7, 6, _ReturnAddress(), static_cast<uint32_t>(asked), desc && (desc->dwFlags & DDSD_WIDTH) ? desc->dwWidth : 0,
         desc && (desc->dwFlags & DDSD_HEIGHT) ? desc->dwHeight : 0,
         desc && (desc->dwFlags & DDSD_BACKBUFFERCOUNT) ? desc->dwBackBufferCount : 0, static_cast<uint32_t>(hr));
    if (SUCCEEDED(hr) && out && *out) {
        watch(SURF, *out);
        g_surface_kind.erase(*out);   // an address used again by a new surface
        kind_of(*out);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE dd_enum_modes(IDirectDraw7* self, DWORD flags, LPDDSURFACEDESC2 desc, LPVOID context, LPDDENUMMODESCALLBACK2 callback) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*, DWORD, LPDDSURFACEDESC2, LPVOID, LPDDENUMMODESCALLBACK2);
    ORIGINAL(F, 8);
    note(DD7, 8, _ReturnAddress(), flags, desc != nullptr);
    return o(self, flags, desc, context, callback);
}

HRESULT STDMETHODCALLTYPE dd_flip_to_gdi(IDirectDraw7* self) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*);
    ORIGINAL(F, 10);
    const HRESULT hr = o(self);
    note(DD7, 10, _ReturnAddress(), static_cast<uint32_t>(hr));
    return hr;
}

HRESULT STDMETHODCALLTYPE dd_set_cooperative(IDirectDraw7* self, HWND window, DWORD flags) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*, HWND, DWORD);
    ORIGINAL(F, 20);
    note(DD7, 20, _ReturnAddress(), flags, window != nullptr);
    return o(self, window, flags);
}

HRESULT STDMETHODCALLTYPE dd_set_mode(IDirectDraw7* self, DWORD w, DWORD h, DWORD bpp, DWORD refresh, DWORD flags) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*, DWORD, DWORD, DWORD, DWORD, DWORD);
    ORIGINAL(F, 21);
    const HRESULT hr = o(self, w, h, bpp, refresh, flags);
    note(DD7, 21, _ReturnAddress(), w, h, bpp, refresh, flags, static_cast<uint32_t>(hr));
    return hr;
}

HRESULT STDMETHODCALLTYPE dd_restore_all(IDirectDraw7* self) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDraw7*);
    ORIGINAL(F, 25);
    const HRESULT hr = o(self);
    note(DD7, 25, _ReturnAddress(), static_cast<uint32_t>(hr));
    return hr;
}

// ---- handlers: IDirectDrawSurface7 ----

HRESULT STDMETHODCALLTYPE s_query(IDirectDrawSurface7* self, REFIID iid, void** out) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, REFIID, void**);
    ORIGINAL(F, 0);
    const HRESULT hr = o(self, iid, out);
    note(SURF, 0, _ReturnAddress(), kind_of(self), guid_id(&iid));
    if (SUCCEEDED(hr) && out && *out && IsEqualIID(iid, IID_IDirectDrawSurface7)) watch(SURF, *out);
    return hr;
}

ULONG STDMETHODCALLTYPE s_release(IDirectDrawSurface7* self) {
    using F = ULONG(STDMETHODCALLTYPE*)(IDirectDrawSurface7*);
    auto o = original<F>(self, 2);
    if (!o) return 0;
    ++g_handled[SURF][2];
    const ULONG n = o(self);
    if (n == 0) g_surface_kind.erase(self);
    return n;
}

HRESULT STDMETHODCALLTYPE s_add_attached(IDirectDrawSurface7* self, IDirectDrawSurface7* other) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, IDirectDrawSurface7*);
    ORIGINAL(F, 3);
    note(SURF, 3, _ReturnAddress(), kind_of(self), kind_of(other));
    return o(self, other);
}

bool is_primary(IDirectDrawSurface7* s) {
    const int k = kind_of(s);
    return k && kind_name(k).find("primary") != std::string::npos;
}

HRESULT STDMETHODCALLTYPE s_blt(IDirectDrawSurface7* self, LPRECT dst, IDirectDrawSurface7* src, LPRECT src_rect, DWORD flags, LPDDBLTFX fx) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, LPRECT, IDirectDrawSurface7*, LPRECT, DWORD, LPDDBLTFX);
    ORIGINAL(F, 5);
    uint32_t size = 2;
    if (src) {
        if (dst && src_rect)
            size = (dst->right - dst->left == src_rect->right - src_rect->left && dst->bottom - dst->top == src_rect->bottom - src_rect->top) ? 0 : 1;
        else
            size = 3;
    }
    uint32_t fill = 0;
    if (fx && (flags & DDBLT_DEPTHFILL)) fill = fx->dwFillDepth;
    note(SURF, 5, _ReturnAddress(), kind_of(self), kind_of(src), flags, size, fill);
    const HRESULT hr = o(self, dst, src, src_rect, flags, fx);
    if (is_primary(self)) end_frame();
    return hr;
}

HRESULT STDMETHODCALLTYPE s_blt_fast(IDirectDrawSurface7* self, DWORD x, DWORD y, IDirectDrawSurface7* src, LPRECT rect, DWORD flags) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, DWORD, DWORD, IDirectDrawSurface7*, LPRECT, DWORD);
    ORIGINAL(F, 7);
    note(SURF, 7, _ReturnAddress(), kind_of(self), kind_of(src), flags);
    return o(self, x, y, src, rect, flags);
}

HRESULT STDMETHODCALLTYPE s_flip(IDirectDrawSurface7* self, IDirectDrawSurface7* target, DWORD flags) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, IDirectDrawSurface7*, DWORD);
    ORIGINAL(F, 11);
    note(SURF, 11, _ReturnAddress(), kind_of(self), target != nullptr, flags);
    const HRESULT hr = o(self, target, flags);
    end_frame();
    return hr;
}

HRESULT STDMETHODCALLTYPE s_get_attached(IDirectDrawSurface7* self, LPDDSCAPS2 caps, IDirectDrawSurface7** out) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, LPDDSCAPS2, IDirectDrawSurface7**);
    ORIGINAL(F, 12);
    const HRESULT hr = o(self, caps, out);
    note(SURF, 12, _ReturnAddress(), kind_of(self), caps ? caps->dwCaps : 0, static_cast<uint32_t>(hr));
    if (SUCCEEDED(hr) && out && *out) {
        watch(SURF, *out);
        g_surface_kind.erase(*out);
        kind_of(*out);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE s_get_dc(IDirectDrawSurface7* self, HDC* dc) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, HDC*);
    ORIGINAL(F, 17);
    note(SURF, 17, _ReturnAddress(), kind_of(self));
    return o(self, dc);
}

HRESULT STDMETHODCALLTYPE s_get_pixel_format(IDirectDrawSurface7* self, LPDDPIXELFORMAT format) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, LPDDPIXELFORMAT);
    ORIGINAL(F, 21);
    note(SURF, 21, _ReturnAddress(), kind_of(self));
    return o(self, format);
}

HRESULT STDMETHODCALLTYPE s_get_desc(IDirectDrawSurface7* self, LPDDSURFACEDESC2 desc) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, LPDDSURFACEDESC2);
    ORIGINAL(F, 22);
    note(SURF, 22, _ReturnAddress(), kind_of(self));
    return o(self, desc);
}

HRESULT STDMETHODCALLTYPE s_is_lost(IDirectDrawSurface7* self) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*);
    ORIGINAL(F, 24);
    const HRESULT hr = o(self);
    note(SURF, 24, _ReturnAddress(), kind_of(self), static_cast<uint32_t>(hr));
    return hr;
}

HRESULT STDMETHODCALLTYPE s_lock(IDirectDrawSurface7* self, LPRECT rect, LPDDSURFACEDESC2 desc, DWORD flags, HANDLE event) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, LPRECT, LPDDSURFACEDESC2, DWORD, HANDLE);
    ORIGINAL(F, 25);
    const HRESULT hr = o(self, rect, desc, flags, event);
    uint32_t whole = 0;
    if (rect) {
        whole = 2;
        if (SUCCEEDED(hr) && desc && rect->left == 0 && rect->top == 0 && static_cast<DWORD>(rect->right) == desc->dwWidth &&
            static_cast<DWORD>(rect->bottom) == desc->dwHeight)
            whole = 1;
    }
    note(SURF, 25, _ReturnAddress(), kind_of(self), whole, flags, static_cast<uint32_t>(hr));
    return hr;
}

HRESULT STDMETHODCALLTYPE s_release_dc(IDirectDrawSurface7* self, HDC dc) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, HDC);
    ORIGINAL(F, 26);
    note(SURF, 26, _ReturnAddress(), kind_of(self));
    return o(self, dc);
}

HRESULT STDMETHODCALLTYPE s_restore(IDirectDrawSurface7* self) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*);
    ORIGINAL(F, 27);
    const HRESULT hr = o(self);
    note(SURF, 27, _ReturnAddress(), kind_of(self), static_cast<uint32_t>(hr));
    return hr;
}

HRESULT STDMETHODCALLTYPE s_set_clipper(IDirectDrawSurface7* self, IDirectDrawClipper* clipper) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, IDirectDrawClipper*);
    ORIGINAL(F, 28);
    note(SURF, 28, _ReturnAddress(), kind_of(self), clipper != nullptr);
    return o(self, clipper);
}

HRESULT STDMETHODCALLTYPE s_set_color_key(IDirectDrawSurface7* self, DWORD flags, LPDDCOLORKEY key) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, DWORD, LPDDCOLORKEY);
    ORIGINAL(F, 29);
    note(SURF, 29, _ReturnAddress(), kind_of(self), flags, key ? key->dwColorSpaceLowValue : 0, key ? key->dwColorSpaceHighValue : 0);
    return o(self, flags, key);
}

HRESULT STDMETHODCALLTYPE s_set_palette(IDirectDrawSurface7* self, IDirectDrawPalette* palette) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, IDirectDrawPalette*);
    ORIGINAL(F, 31);
    note(SURF, 31, _ReturnAddress(), kind_of(self), palette != nullptr);
    return o(self, palette);
}

HRESULT STDMETHODCALLTYPE s_unlock(IDirectDrawSurface7* self, LPRECT rect) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawSurface7*, LPRECT);
    ORIGINAL(F, 32);
    note(SURF, 32, _ReturnAddress(), kind_of(self), rect != nullptr);
    return o(self, rect);
}

// ---- handlers: clipper, palette ----

HRESULT STDMETHODCALLTYPE c_set_clip_list(IDirectDrawClipper* self, LPRGNDATA list, DWORD flags) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawClipper*, LPRGNDATA, DWORD);
    ORIGINAL(F, 7);
    note(CLIP, 7, _ReturnAddress(), list != nullptr, list ? list->rdh.nCount : 0);
    return o(self, list, flags);
}

HRESULT STDMETHODCALLTYPE c_set_hwnd(IDirectDrawClipper* self, DWORD flags, HWND window) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawClipper*, DWORD, HWND);
    ORIGINAL(F, 8);
    note(CLIP, 8, _ReturnAddress(), flags, window != nullptr);
    return o(self, flags, window);
}

HRESULT STDMETHODCALLTYPE p_set_entries(IDirectDrawPalette* self, DWORD flags, DWORD start, DWORD count, LPPALETTEENTRY entries) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirectDrawPalette*, DWORD, DWORD, DWORD, LPPALETTEENTRY);
    ORIGINAL(F, 6);
    note(PAL, 6, _ReturnAddress(), flags, start, count);
    return o(self, flags, start, count, entries);
}

// ---- handlers: IDirect3D7 ----

HRESULT STDMETHODCALLTYPE d3d_query(IDirect3D7* self, REFIID iid, void** out) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3D7*, REFIID, void**);
    ORIGINAL(F, 0);
    note(D3D, 0, _ReturnAddress(), guid_id(&iid));
    return o(self, iid, out);
}

HRESULT STDMETHODCALLTYPE d3d_create_device(IDirect3D7* self, REFCLSID guid, IDirectDrawSurface7* target, IDirect3DDevice7** out) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3D7*, REFCLSID, IDirectDrawSurface7*, IDirect3DDevice7**);
    ORIGINAL(F, 4);
    const HRESULT hr = o(self, guid, target, out);
    note(D3D, 4, _ReturnAddress(), guid_id(&guid), kind_of(target), static_cast<uint32_t>(hr));
    if (SUCCEEDED(hr) && out) watch(DEV, *out);
    return hr;
}

HRESULT STDMETHODCALLTYPE d3d_enum_z(IDirect3D7* self, REFCLSID guid, LPD3DENUMPIXELFORMATSCALLBACK callback, LPVOID context) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3D7*, REFCLSID, LPD3DENUMPIXELFORMATSCALLBACK, LPVOID);
    ORIGINAL(F, 6);
    note(D3D, 6, _ReturnAddress(), guid_id(&guid));
    return o(self, guid, callback, context);
}

// ---- handlers: IDirect3DDevice7 ----

HRESULT STDMETHODCALLTYPE dev_begin(IDirect3DDevice7* self) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*);
    ORIGINAL(F, 5);
    const HRESULT hr = o(self);
    note(DEV, 5, _ReturnAddress(), static_cast<uint32_t>(hr));
    return hr;
}

HRESULT STDMETHODCALLTYPE dev_end(IDirect3DDevice7* self) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*);
    ORIGINAL(F, 6);
    const HRESULT hr = o(self);
    note(DEV, 6, _ReturnAddress(), static_cast<uint32_t>(hr));
    return hr;
}

HRESULT STDMETHODCALLTYPE dev_set_target(IDirect3DDevice7* self, IDirectDrawSurface7* target, DWORD flags) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*, IDirectDrawSurface7*, DWORD);
    ORIGINAL(F, 8);
    const HRESULT hr = o(self, target, flags);
    note(DEV, 8, _ReturnAddress(), kind_of(target), flags, static_cast<uint32_t>(hr));
    return hr;
}

HRESULT STDMETHODCALLTYPE dev_clear(IDirect3DDevice7* self, DWORD count, LPD3DRECT rects, DWORD flags, D3DCOLOR colour, D3DVALUE z, DWORD stencil) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*, DWORD, LPD3DRECT, DWORD, D3DCOLOR, D3DVALUE, DWORD);
    ORIGINAL(F, 10);
    uint32_t zbits;
    std::memcpy(&zbits, &z, 4);
    note(DEV, 10, _ReturnAddress(), count, flags, zbits, colour != 0);
    return o(self, count, rects, flags, colour, z, stencil);
}

HRESULT STDMETHODCALLTYPE dev_set_viewport(IDirect3DDevice7* self, LPD3DVIEWPORT7 v) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*, LPD3DVIEWPORT7);
    ORIGINAL(F, 13);
    uint32_t minz = 0, maxz = 0;
    if (v) {
        std::memcpy(&minz, &v->dvMinZ, 4);
        std::memcpy(&maxz, &v->dvMaxZ, 4);
    }
    note(DEV, 13, _ReturnAddress(), v && v->dwX == 0 && v->dwY == 0, minz, maxz);
    return o(self, v);
}

bool colour_state(D3DRENDERSTATETYPE state) {
    return state == D3DRENDERSTATE_TEXTUREFACTOR || state == D3DRENDERSTATE_FOGCOLOR || state == D3DRENDERSTATE_ALPHAREF ||
           state == D3DRENDERSTATE_FOGSTART || state == D3DRENDERSTATE_FOGEND || state == D3DRENDERSTATE_FOGDENSITY;
}

HRESULT STDMETHODCALLTYPE dev_set_state(IDirect3DDevice7* self, D3DRENDERSTATETYPE state, DWORD value) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*, D3DRENDERSTATETYPE, DWORD);
    ORIGINAL(F, 20);
    note(DEV, 20, _ReturnAddress(), state, colour_state(state) ? UNSET : value);
    if (state >= 0 && state < 256) {
        g_render_state[state] = value;
        g_render_state_set[state] = true;
    }
    return o(self, state, value);
}

HRESULT STDMETHODCALLTYPE dev_get_state(IDirect3DDevice7* self, D3DRENDERSTATETYPE state, LPDWORD value) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*, D3DRENDERSTATETYPE, LPDWORD);
    ORIGINAL(F, 21);
    note(DEV, 21, _ReturnAddress(), state);
    return o(self, state, value);
}

uint32_t count_bucket(DWORD n) { return n <= 8 ? n : n <= 32 ? 9 : n <= 128 ? 33 : 129; }

HRESULT STDMETHODCALLTYPE dev_draw(IDirect3DDevice7* self, D3DPRIMITIVETYPE type, DWORD fvf, LPVOID vertices, DWORD count, DWORD flags) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*, D3DPRIMITIVETYPE, DWORD, LPVOID, DWORD, DWORD);
    ORIGINAL(F, 25);
    note(DEV, 25, _ReturnAddress(), type, fvf, count_bucket(count), flags);
    note_draw_state(type, fvf);
    return o(self, type, fvf, vertices, count, flags);
}

HRESULT STDMETHODCALLTYPE dev_set_texture(IDirect3DDevice7* self, DWORD stage, IDirectDrawSurface7* texture) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*, DWORD, IDirectDrawSurface7*);
    ORIGINAL(F, 35);
    const int k = kind_of(texture);
    note(DEV, 35, _ReturnAddress(), stage, k);
    if (stage < 2) g_texture_kind[stage] = k;
    return o(self, stage, texture);
}

HRESULT STDMETHODCALLTYPE dev_get_stage(IDirect3DDevice7* self, DWORD stage, D3DTEXTURESTAGESTATETYPE type, LPDWORD value) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*, DWORD, D3DTEXTURESTAGESTATETYPE, LPDWORD);
    ORIGINAL(F, 36);
    note(DEV, 36, _ReturnAddress(), stage, type);
    return o(self, stage, type, value);
}

HRESULT STDMETHODCALLTYPE dev_set_stage(IDirect3DDevice7* self, DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) {
    using F = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice7*, DWORD, D3DTEXTURESTAGESTATETYPE, DWORD);
    ORIGINAL(F, 37);
    note(DEV, 37, _ReturnAddress(), stage, type, value);
    if (stage < 2 && type >= 0 && type < 32) {
        g_stage_state[stage][type] = value;
        g_stage_state_set[stage][type] = true;
    }
    return o(self, stage, type, value);
}

void set_handlers(Table* t) {
    auto set = [&](int slot, auto fn) { t->original[slot] = reinterpret_cast<void*>(fn); };
    switch (t->iface) {
    case DD7:
        set(0, &dd_query);
        set(4, &dd_create_clipper);
        set(5, &dd_create_palette);
        set(6, &dd_create_surface);
        set(8, &dd_enum_modes);
        set(10, &dd_flip_to_gdi);
        set(20, &dd_set_cooperative);
        set(21, &dd_set_mode);
        set(25, &dd_restore_all);
        break;
    case SURF:
        set(0, &s_query);
        set(2, &s_release);
        set(3, &s_add_attached);
        set(5, &s_blt);
        set(7, &s_blt_fast);
        set(11, &s_flip);
        set(12, &s_get_attached);
        set(17, &s_get_dc);
        set(21, &s_get_pixel_format);
        set(22, &s_get_desc);
        set(24, &s_is_lost);
        set(25, &s_lock);
        set(26, &s_release_dc);
        set(27, &s_restore);
        set(28, &s_set_clipper);
        set(29, &s_set_color_key);
        set(31, &s_set_palette);
        set(32, &s_unlock);
        break;
    case CLIP:
        set(7, &c_set_clip_list);
        set(8, &c_set_hwnd);
        break;
    case PAL:
        set(6, &p_set_entries);
        break;
    case D3D:
        set(0, &d3d_query);
        set(4, &d3d_create_device);
        set(6, &d3d_enum_z);
        break;
    case DEV:
        set(5, &dev_begin);
        set(6, &dev_end);
        set(8, &dev_set_target);
        set(10, &dev_clear);
        set(13, &dev_set_viewport);
        set(20, &dev_set_state);
        set(21, &dev_get_state);
        set(25, &dev_draw);
        set(35, &dev_set_texture);
        set(36, &dev_get_stage);
        set(37, &dev_set_stage);
        break;
    default: break;
    }
}

// ---- the two imports ----

using DirectDrawCreateEx_t = HRESULT(WINAPI*)(GUID*, LPVOID*, REFIID, IUnknown*);
using DirectDrawEnumerateExA_t = HRESULT(WINAPI*)(LPDDENUMCALLBACKEXA, LPVOID, DWORD);
DirectDrawCreateEx_t g_create = nullptr;
DirectDrawEnumerateExA_t g_enumerate = nullptr;
uint32_t g_creates = 0, g_enumerations = 0;

HRESULT WINAPI census_create(GUID* guid, LPVOID* out, REFIID iid, IUnknown* outer) {
    const HRESULT hr = g_create(guid, out, iid, outer);
    ++g_creates;
    patch::log("draw calls: DirectDrawCreateEx(%s, %s) = %08lX", guid ? "a driver's GUID" : "null", guid_text(iid).c_str(),
               static_cast<unsigned long>(hr));
    if (SUCCEEDED(hr) && out && *out && IsEqualIID(iid, IID_IDirectDraw7)) watch(DD7, *out);
    return hr;
}

HRESULT WINAPI census_enumerate(LPDDENUMCALLBACKEXA callback, LPVOID context, DWORD flags) {
    ++g_enumerations;
    patch::log("draw calls: DirectDrawEnumerateExA(flags %lX)", static_cast<unsigned long>(flags));
    return g_enumerate(callback, context, flags);
}

bool read_switch() {
    char test[8] = {};
    if (!GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) || test[0] != '1') return false;
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "SOFTWARE\\Gromada\\Locoland", 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    DWORD value = 0, size = sizeof value, type = 0;
    const LONG r = RegQueryValueExA(key, "DrawCalls", nullptr, &type, reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    return r == ERROR_SUCCESS && type == REG_DWORD && value != 0;
}

}  // namespace

// Before surface_log.cpp, after draw_layer.cpp: the census answers the imports in front of the layer (ours or the
// DDraw beside the exe), and the surface log's guard goes in front of the census.
void install_draw_census() {
    if (!read_switch()) return;
    g_on = true;
    g_started = g_last_write = g_window_started = GetTickCount();
    g_self_start = reinterpret_cast<uintptr_t>(&__ImageBase);
    auto* nt = reinterpret_cast<IMAGE_NT_HEADERS*>(reinterpret_cast<uint8_t*>(&__ImageBase) + __ImageBase.e_lfanew);
    g_self_end = g_self_start + nt->OptionalHeader.SizeOfImage;
    DeleteFileA((patch::log_folder() + "draw_frames.txt").c_str());
    g_create = *reinterpret_cast<DirectDrawCreateEx_t*>(IAT_DirectDrawCreateEx);
    g_enumerate = *reinterpret_cast<DirectDrawEnumerateExA_t*>(IAT_DirectDrawEnumerateExA);
    void* create = reinterpret_cast<void*>(&census_create);
    void* enumerate = reinterpret_cast<void*>(&census_enumerate);
    patch::write(IAT_DirectDrawCreateEx, &create, sizeof create);
    patch::write(IAT_DirectDrawEnumerateExA, &enumerate, sizeof enumerate);
    patch::log("draw calls: on - every DirectDraw / Direct3D call counted, logs\\draw_calls.txt and draw_frames.txt");
}

// DLL_PROCESS_DETACH: the last state of the counts.
void draw_census_exit() {
    if (!g_on) return;
    write_report();
    patch::log("draw calls: %u frames, %u DirectDraw objects made, %u enumerations", g_frame, g_creates, g_enumerations);
}
