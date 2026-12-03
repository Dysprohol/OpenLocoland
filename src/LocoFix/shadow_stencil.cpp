// Overlapping shadows as one shade (docs/dev/changes.md item 110), and no shadow lighting a sprite up (item 129).
//
// SpriteVid_DrawShadow (0x451df0) draws an object's shadow as a shadow volume: a strip from the frame's
// outline at its height down to the outline's projection on the ground, drawn twice with the z test
// GREATEREQUAL against the hardware z-buffer - the faces toward the viewer multiply the picture by 0xa4
// (x 0.643: SetBlend(ZERO, SRCCOLOR)), the faces away from it by 0x8f twice (x 1.56: SetBlend(DESTCOLOR,
// ONE)). A pixel inside one volume keeps the first and not the second, so it ends x 0.643; one where only
// faces away pass (the trunk of a tree inside its own volume, an outline that winds over itself) ends
// x 1.56. Two volumes over one pixel make it x 0.41: the shadows' overlap darker than either (a row of
// trees, a train by a building).
//
// With MergedShadows on, the engine draws the same strips the same way, only not into the picture: into a
// mask of ours, a render target of the screen's size cleared to mid grey (0x80) that takes the game's own
// z-buffer for the time (so the z test is the engine's, against the same depth). There the products count the
// volumes: 0x80 where none is (or a volume's both sides passed), x 0.643 once inside one volume, x 0.41
// inside two, x 1.56 where only faces away passed. After the last shadow (0x40f534, the end of the shadows'
// loop in Graphics_DrawScene) the z-buffer goes back to the game's render target and one quad over the screen
// reads the mask: where it is darker than 0x6b (between one volume's 0x52 and none's 0x80) the picture is
// multiplied by 0xa4 once - a pixel in one shadow as before, in two or more as in one. Where only faces away passed
// (the mask above none's 0x80) nothing is done: the engine's x 1.56 there is no light of the scene but its volumes'
// arithmetic breaking where a sprite stands in its own shadow - the trunks, grass and bushes under a tree's crown lit
// up yellow-green, too bright (a player's report of 2026-12-03; BUGS.md F41). The comparison is texture stages
// (SUBTRACT, MODULATE4X twice, then the factor), nothing is read back: the cost is two render-target switches, a
// clear and one quad a frame. When the mask cannot be made or put on, the shadows are the engine's.
//
// It is the player's choice, off by default (the original's double darkening): SHARED SHADOWS on the game's
// settings page (game/maps/script/optfields.lgc), MergedShadows "1" in the Players key; a change shows within a
// quarter of a second. Off, the engine draws its shadows into the picture as it always did, and the same mask
// takes back only its lightening (fix 129): each strip of the loop is kept as the engine draws it
// (Graphics_DrawPrimitive at 0x452074, the faces toward the viewer; the faces away are the same vertices), drawn
// again into the mask after the loop the engine's way, and where the mask ended above none's grey - faces away
// won - the picture is multiplied by 0xa4 once, twice where it saturated: x 1.56 x 0.643 = 1.004, the engine's
// own pair. Every other pixel stays as the engine left it (the mask is below the threshold there). The cost is
// the strips a second time, two render-target switches, a clear and two quads.
#include "patch.h"
#include <ddraw.h>
#include <d3d.h>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

constexpr uintptr_t SHADOW_FRONT_BLEND = 0x452044;  // SpriteVid_DrawShadow: call Graphics_SetBlend(1, 3)
constexpr uintptr_t SET_BLEND = 0x40f000;           // Graphics_SetBlend (thiscall: src, dst)
constexpr uintptr_t SHADOWS_LOOP = 0x40f455;       // Graphics_DrawScene: mov edx, 0x20 - the shadows' loop begins
constexpr uintptr_t AFTER_SHADOWS = 0x40f534;       // Graphics_DrawScene: cmp [esi+0x218], ebp after the shadows
constexpr uintptr_t SHADOW_FRONT_DRAW = 0x452074;   // SpriteVid_DrawShadow: call Graphics_DrawPrimitive, the faces toward the viewer
constexpr uintptr_t DRAW_PRIMITIVE = 0x415e40;      // Graphics_DrawPrimitive (thiscall: type, fvf, vertices, stride, count)
constexpr uintptr_t SET_RENDER_STATE = 0x40f050;    // Graphics_SetRenderState (thiscall: state, value)
constexpr size_t G_FLAGS = 0, G_DEVICE = 0xbf4;
constexpr char REG_KEY[] = "SOFTWARE\\Gromada\\Locoland\\Players";   // the scripts' settings (player_registry.cpp)

constexpr DWORD MASK_CLEAR = 0xff808080;
constexpr DWORD SHADE_BELOW = 0x6b;   // the mask's threshold: a volume's step below none's 0x80
constexpr DWORD SHADOW = 0xa4;        // the engine's colour of the darkening pass
constexpr DWORD LIGHT = 0x8f;         // and of the lightening pass
constexpr DWORD LIT_ABOVE = 0x9e;     // the mask above it: faces away passed once more than faces toward (none's 0x80 x 1.56)
constexpr DWORD LIT_TWICE = 0xe6;     // twice more (saturated: x 1.56 x 1.56)

template <typename T> T& at(void* base, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset); }

struct Vertex {
    float x, y, z, rhw;
    DWORD diffuse;
    float u, v;
};
constexpr DWORD FVF = D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1;

using SetBlend_t = void(__fastcall*)(void* g, void* edx, int src, int dst);
const auto g_set_blend = reinterpret_cast<SetBlend_t>(SET_BLEND);
using DrawPrimitive_t = void(__fastcall*)(void* g, void* edx, int type, DWORD fvf, void* vertices, int stride, int count);
const auto g_draw_primitive = reinterpret_cast<DrawPrimitive_t>(DRAW_PRIMITIVE);
using SetRenderState_t = void(__fastcall*)(void* g, void* edx, int state, unsigned value);
const auto g_set_render_state = reinterpret_cast<SetRenderState_t>(SET_RENDER_STATE);

// The engine's shadow vertex (FVF 0xc4: XYZRHW, DIFFUSE, SPECULAR; 24 bytes).
struct ShadowVertex {
    float x, y, z, rhw;
    DWORD diffuse, specular;
};
static_assert(sizeof(ShadowVertex) == 24, "the engine's stride");

IDirectDrawSurface7* g_mask = nullptr;     // our render target (a texture)
DWORD g_mask_w = 0, g_mask_h = 0;
IDirectDrawSurface7* g_target = nullptr;   // the game's render target while the mask is on (a reference)
IDirectDrawSurface7* g_game_z = nullptr;   // its z-buffer (a reference)
D3DVIEWPORT7 g_view = {};
bool g_failed = false;
bool g_in_loop = false;   // between the start of the shadows' loop and its end: only its shadows go to the mask
int g_said = 0;
// The original's look (MergedShadows off): the frame's strips as the engine drew them, drawn again into the mask
// after the loop to find the pixels it lit up (BUGS.md F41).
std::vector<ShadowVertex> g_strips;
std::vector<int> g_strip_counts;
bool g_clamp_failed = false;

void say(const char* what, HRESULT hr) {
    if (g_said++ < 6) patch::log("merged shadows: %s (%08X)", what, static_cast<unsigned>(hr));
}

// The player's choice: MergedShadows of the Players key, the text the settings page's SetReg writes ("1" =
// one shade; absent or "0" = the original's), a DWORD taken too; LOCOFIX_MERGED_SHADOWS overrides it.
bool read_choice() {
    if (const char* e = std::getenv("LOCOFIX_MERGED_SHADOWS")) return std::atoi(e) != 0;
    HKEY key;
    if (RegOpenKeyExA(HKEY_CURRENT_USER, REG_KEY, 0, KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) return false;
    char text[16] = {};
    DWORD size = sizeof text - 1, type = 0;
    const LONG r = RegQueryValueExA(key, "MergedShadows", nullptr, &type, reinterpret_cast<BYTE*>(text), &size);
    RegCloseKey(key);
    int value = 0;
    if (r == ERROR_SUCCESS && type == REG_SZ) value = std::atoi(text);
    if (r == ERROR_SUCCESS && type == REG_DWORD && size == 4) std::memcpy(&value, text, 4);
    return value == 1;
}

// Asked at a frame's first shadow; read at most 4 times a second, so a click on the settings page shows at
// once (the Esc menu's page draws the level behind it).
bool chosen() {
    static bool value = false;
    static DWORD at = 0;
    const DWORD now = GetTickCount();
    if (at == 0 || now - at >= 250) {
        const bool was = value;
        value = read_choice();
        if (at == 0 || value != was) patch::log("merged shadows: %s", value ? "on - overlapping shadows make one shade" : "off - the original's");
        at = now ? now : 1;
    }
    return value;
}

IDirect3DDevice7* device_of(void* g) { return at<IDirect3DDevice7*>(g, G_DEVICE); }

// The mask: a video-memory texture that can be drawn into, the render target's size and pixel format.
bool make_mask(IDirectDrawSurface7* target, const DDSURFACEDESC2& td) {
    if (g_mask && g_mask_w == td.dwWidth && g_mask_h == td.dwHeight) {
        if (g_mask->IsLost() == DDERR_SURFACELOST) g_mask->Restore();
        return true;
    }
    if (g_mask) g_mask->Release();
    g_mask = nullptr;
    IDirectDraw7* dd = nullptr;
    HRESULT hr = target->GetDDInterface(reinterpret_cast<void**>(&dd));
    if (FAILED(hr) || !dd) {
        say("no DirectDraw for the mask", hr);
        return false;
    }
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    d.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    d.dwWidth = td.dwWidth;
    d.dwHeight = td.dwHeight;
    d.ddpfPixelFormat = td.ddpfPixelFormat;
    d.ddsCaps.dwCaps = DDSCAPS_TEXTURE | DDSCAPS_3DDEVICE | DDSCAPS_VIDEOMEMORY;
    hr = dd->CreateSurface(&d, &g_mask, nullptr);
    dd->Release();
    if (FAILED(hr) || !g_mask) {
        g_mask = nullptr;
        say("the mask could not be made", hr);
        return false;
    }
    g_mask_w = td.dwWidth;
    g_mask_h = td.dwHeight;
    patch::log("merged shadows: a %ux%u mask made", td.dwWidth, td.dwHeight);
    return true;
}

// Before a frame's first shadow: the game's z-buffer onto the mask, the mask cleared to grey.
bool mask_on(void* g) {
    IDirect3DDevice7* d = device_of(g);
    IDirectDrawSurface7* target = nullptr;
    HRESULT hr = d ? d->GetRenderTarget(&target) : E_FAIL;
    if (FAILED(hr) || !target) return false;
    DDSURFACEDESC2 td = {};
    td.dwSize = sizeof td;
    DDSCAPS2 caps = {};
    caps.dwCaps = DDSCAPS_ZBUFFER;
    IDirectDrawSurface7* z = nullptr;
    if (FAILED(target->GetSurfaceDesc(&td)) || FAILED(target->GetAttachedSurface(&caps, &z)) || !z || !make_mask(target, td) ||
        FAILED(d->GetViewport(&g_view))) {
        if (z) z->Release();
        target->Release();
        return false;
    }
    hr = target->DeleteAttachedSurface(0, z);
    if (SUCCEEDED(hr)) {
        hr = g_mask->AddAttachedSurface(z);
        if (SUCCEEDED(hr)) hr = d->SetRenderTarget(g_mask, 0);
        if (SUCCEEDED(hr)) hr = d->SetViewport(&g_view);
        if (SUCCEEDED(hr)) hr = d->Clear(0, nullptr, D3DCLEAR_TARGET, MASK_CLEAR, 0, 0);
        if (FAILED(hr)) {   // back as it was
            say("the mask could not be put on", hr);
            g_mask->DeleteAttachedSurface(0, z);
            target->AddAttachedSurface(z);
            d->SetRenderTarget(target, 0);
            d->SetViewport(&g_view);
        }
    } else {
        say("the z-buffer could not be taken off the render target", hr);
    }
    if (FAILED(hr)) {
        z->Release();
        target->Release();
        return false;
    }
    g_target = target;
    g_game_z = z;
    return true;
}

struct StageState {
    DWORD stage, type, value;
};

void set_stage(IDirect3DDevice7* d, std::vector<StageState>& saved, DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) {
    DWORD old = 0;
    d->GetTextureStageState(stage, type, &old);
    saved.push_back({stage, static_cast<DWORD>(type), old});
    d->SetTextureStageState(stage, type, value);
}

// One pass over the screen: stage 0 the mask against the threshold (SUBTRACT: threshold - mask, or mask - threshold
// for `above`), stages 1 and 2 times 16 (saturated: 1 wherever the mask is a volume's step past the threshold), stage
// 3 the factor the blend multiplies the picture by (x 0.643 there, x 1 elsewhere).
void shade_pass(IDirect3DDevice7* d, const Vertex* quad, DWORD threshold, bool above) {
    std::vector<StageState> saved;
    const DWORD factor = 0xff - SHADOW;   // alpha of TFACTOR: 1 - 0.643
    DWORD old_factor = 0;
    d->GetRenderState(D3DRENDERSTATE_TEXTUREFACTOR, &old_factor);
    d->SetRenderState(D3DRENDERSTATE_TEXTUREFACTOR, (factor << 24) | (threshold << 16) | (threshold << 8) | threshold);
    set_stage(d, saved, 0, D3DTSS_COLOROP, D3DTOP_SUBTRACT);
    set_stage(d, saved, 0, D3DTSS_COLORARG1, above ? D3DTA_TEXTURE : D3DTA_TFACTOR);
    set_stage(d, saved, 0, D3DTSS_COLORARG2, above ? D3DTA_TFACTOR : D3DTA_TEXTURE);
    set_stage(d, saved, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    set_stage(d, saved, 0, D3DTSS_ALPHAARG1, D3DTA_DIFFUSE);
    set_stage(d, saved, 0, D3DTSS_MAGFILTER, D3DTFG_POINT);
    set_stage(d, saved, 0, D3DTSS_MINFILTER, D3DTFN_POINT);
    set_stage(d, saved, 0, D3DTSS_MIPFILTER, D3DTFP_NONE);
    set_stage(d, saved, 0, D3DTSS_ADDRESS, D3DTADDRESS_CLAMP);
    set_stage(d, saved, 0, D3DTSS_TEXCOORDINDEX, 0);
    for (DWORD s = 1; s <= 2; ++s) {
        set_stage(d, saved, s, D3DTSS_COLOROP, D3DTOP_MODULATE4X);
        set_stage(d, saved, s, D3DTSS_COLORARG1, D3DTA_CURRENT);
        set_stage(d, saved, s, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
        set_stage(d, saved, s, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
        set_stage(d, saved, s, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    }
    // 1 - a * c (a = 1 - 0.643), the blend ZERO, SRCCOLOR
    set_stage(d, saved, 3, D3DTSS_COLOROP, D3DTOP_BLENDFACTORALPHA);
    set_stage(d, saved, 3, D3DTSS_COLORARG1, D3DTA_CURRENT | D3DTA_COMPLEMENT);
    set_stage(d, saved, 3, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
    set_stage(d, saved, 3, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    set_stage(d, saved, 3, D3DTSS_ALPHAARG1, D3DTA_CURRENT);
    set_stage(d, saved, 4, D3DTSS_COLOROP, D3DTOP_DISABLE);
    set_stage(d, saved, 4, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
    d->DrawPrimitive(D3DPT_TRIANGLESTRIP, FVF, const_cast<Vertex*>(quad), 4, 0);
    for (auto it = saved.rbegin(); it != saved.rend(); ++it)
        d->SetTextureStageState(it->stage, static_cast<D3DTEXTURESTAGESTATETYPE>(it->type), it->value);
    d->SetRenderState(D3DRENDERSTATE_TEXTUREFACTOR, old_factor);
}

// After the shadows: the z-buffer back on the game's render target, the mask read into the picture - `merged`: the
// one shade where the mask holds a shadow; else (the original's look) the engine's lightening taken back where the
// mask says the faces away won.
void mask_off(void* g, bool merged) {
    IDirect3DDevice7* d = device_of(g);
    g_mask->DeleteAttachedSurface(0, g_game_z);
    HRESULT hr = g_target->AddAttachedSurface(g_game_z);
    if (SUCCEEDED(hr)) hr = d->SetRenderTarget(g_target, 0);
    d->SetViewport(&g_view);
    if (FAILED(hr)) {
        say("the z-buffer could not be put back", hr);
        g_failed = true;
    } else {
        const float w = static_cast<float>(g_mask_w), h = static_cast<float>(g_mask_h);
        const Vertex quad[4] = {{-0.5f, -0.5f, 0.5f, 1, 0xffffffff, 0, 0}, {w - 0.5f, -0.5f, 0.5f, 1, 0xffffffff, 1, 0},
                                {-0.5f, h - 0.5f, 0.5f, 1, 0xffffffff, 0, 1}, {w - 0.5f, h - 0.5f, 0.5f, 1, 0xffffffff, 1, 1}};
        DWORD zfunc = 0, cull = 0, fog = 0, alphatest = 0;
        d->GetRenderState(D3DRENDERSTATE_ZFUNC, &zfunc);
        d->GetRenderState(D3DRENDERSTATE_CULLMODE, &cull);
        d->GetRenderState(D3DRENDERSTATE_FOGENABLE, &fog);
        d->GetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, &alphatest);
        d->SetRenderState(D3DRENDERSTATE_FOGENABLE, FALSE);
        d->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, FALSE);
        d->SetRenderState(D3DRENDERSTATE_ZFUNC, D3DCMP_ALWAYS);
        d->SetRenderState(D3DRENDERSTATE_CULLMODE, D3DCULL_NONE);
        // the blend left behind is the one the engine's last shadow leaves (DESTCOLOR, ONE) and the texture none,
        // as SpriteVid_DrawShadow leaves it; every other state touched here is put back
        d->SetTexture(0, g_mask);
        g_set_blend(g, nullptr, D3DBLEND_ZERO, D3DBLEND_SRCCOLOR);
        if (merged) {
            shade_pass(d, quad, SHADE_BELOW, false);
        } else {   // x 0.643 undoes a x 1.56 (to 1.004, the engine's own pair); twice where it was twice
            shade_pass(d, quad, LIT_ABOVE, true);
            shade_pass(d, quad, LIT_TWICE, true);
        }
        // no lightening pass: only the blend the engine's lightening leaves
        g_set_blend(g, nullptr, D3DBLEND_DESTCOLOR, D3DBLEND_ONE);
        d->SetTexture(0, nullptr);
        d->SetRenderState(D3DRENDERSTATE_ZFUNC, zfunc);
        d->SetRenderState(D3DRENDERSTATE_CULLMODE, cull);
        d->SetRenderState(D3DRENDERSTATE_FOGENABLE, fog);
        d->SetRenderState(D3DRENDERSTATE_ALPHATESTENABLE, alphatest);
    }
    g_game_z->Release();
    g_target->Release();
    g_game_z = g_target = nullptr;
}

// SpriteVid_DrawShadow's first SetBlend (thiscall, two arguments: ret 8 as __fastcall's): the frame's first
// shadow puts the mask on.
void __fastcall front_blend(void* g, void* edx, int src, int dst) {
    if (g_in_loop && !g_target && !g_failed && !(at<uint32_t>(g, G_FLAGS) & 0x20) && chosen() && !mask_on(g)) {
        g_failed = true;
        patch::log("merged shadows: overlapping shadows the engine's way from now on");
    }
    g_set_blend(g, edx, src, dst);
}

// The original's look keeps the engine's lightening out where it is the volumes' arithmetic breaking (BUGS.md F41);
// LOCOFIX_SHADOW_CLAMP=0 leaves it in (for comparing).
bool clamp_wanted() {
    static const int value = [] {
        const char* e = std::getenv("LOCOFIX_SHADOW_CLAMP");
        return e ? std::atoi(e) : 1;
    }();
    return value != 0;
}

// SpriteVid_DrawShadow's first strip (thiscall, five arguments: ret 0x14 as __fastcall's): drawn as the engine
// draws it; in the shadows' loop with the original's look, also kept for the mask.
void __fastcall front_draw(void* g, void* edx, int type, DWORD fvf, void* vertices, int stride, int count) {
    g_draw_primitive(g, edx, type, fvf, vertices, stride, count);
    if (!g_in_loop || g_target || g_clamp_failed || type != D3DPT_TRIANGLESTRIP || fvf != 0xc4 || stride != 24 || count <= 0)
        return;
    const auto* v = static_cast<const ShadowVertex*>(vertices);
    g_strips.insert(g_strips.end(), v, v + count);
    g_strip_counts.push_back(count);
}

// After the loop with the original's look: its strips again, the same way (faces toward the viewer x 0.643, then
// faces away x 1.56, object by object, the engine's z test still set), into the mask; then the picture x 0.643 where
// the mask ended lighter than none's grey.
void clamp_lightening(void* g) {
    if (!mask_on(g)) {
        g_clamp_failed = true;
        patch::log("shadows: the lightening of stacked shadows stays as the engine draws it (no mask)");
        return;
    }
    IDirect3DDevice7* d = device_of(g);
    size_t first = 0;
    for (const int count : g_strip_counts) {
        ShadowVertex* v = &g_strips[first];
        first += static_cast<size_t>(count);
        for (int i = 0; i < count; ++i) v[i].diffuse = SHADOW * 0x010101;
        g_set_render_state(g, nullptr, D3DRENDERSTATE_CULLMODE, D3DCULL_CCW);
        g_set_blend(g, nullptr, D3DBLEND_ZERO, D3DBLEND_SRCCOLOR);
        d->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0xc4, v, static_cast<DWORD>(count), 0);
        for (int i = 0; i < count; ++i) v[i].diffuse = LIGHT * 0x010101;
        g_set_render_state(g, nullptr, D3DRENDERSTATE_CULLMODE, D3DCULL_CW);
        g_set_blend(g, nullptr, D3DBLEND_DESTCOLOR, D3DBLEND_ONE);
        d->DrawPrimitive(D3DPT_TRIANGLESTRIP, 0xc4, v, static_cast<DWORD>(count), 0);
    }
    g_set_render_state(g, nullptr, D3DRENDERSTATE_CULLMODE, D3DCULL_CCW);   // as the engine's last strip leaves it
    mask_off(g, false);
    static bool said = false;
    if (!said) patch::log("shadows: the first frame's lightening of stacked shadows taken back");
    said = true;
}

void __stdcall after_shadows_c(void* g) {
    g_in_loop = false;
    if (g_target) {
        static bool said = false;
        mask_off(g, true);
        if (!said) patch::log("merged shadows: the first frame's shadows read from the mask");
        said = true;
    } else if (!g_strip_counts.empty() && !g_clamp_failed && clamp_wanted() && !(at<uint32_t>(g, G_FLAGS) & 0x20)) {
        clamp_lightening(g);
    }
    g_strips.clear();
    g_strip_counts.clear();
}

// At 0x40f455: the loop begins (the call replaces `mov edx, 0x20`).
__declspec(naked) void shadows_loop() {
    __asm {
        mov byte ptr [g_in_loop], 1
        mov edx, 0x20
        ret
    }
}

// At 0x40f534 (esi = graphics, ebp = 0): the call replaces `cmp [esi+0x218], ebp`, which is done again here.
__declspec(naked) void after_shadows() {
    __asm {
        pushad
        push esi
        call after_shadows_c
        popad
        cmp dword ptr [esi + 0x218], ebp
        ret
    }
}

}  // namespace

void install_shadow_stencil() {
    const uint8_t front[] = {0xE8, 0xB7, 0xCF, 0xFB, 0xFF};         // call 0x40f000
    const uint8_t loop[] = {0xBA, 0x20, 0x00, 0x00, 0x00};          // mov edx, 0x20
    const uint8_t after[] = {0x39, 0xAE, 0x18, 0x02, 0x00, 0x00};   // cmp [esi+0x218],ebp
    const uint8_t draw[] = {0xE8, 0xC7, 0x3D, 0xFC, 0xFF};          // call 0x415e40
    if (!patch::check(SHADOW_FRONT_BLEND, front, sizeof front) || !patch::check(SHADOWS_LOOP, loop, sizeof loop) ||
        !patch::check(AFTER_SHADOWS, after, sizeof after) || !patch::check(SHADOW_FRONT_DRAW, draw, sizeof draw)) {
        patch::log("skipped merged shadows: unexpected bytes");
        return;
    }
    patch::write_call(SHADOW_FRONT_BLEND, nullptr, 0, reinterpret_cast<void*>(&front_blend), sizeof front);
    patch::write_call(SHADOWS_LOOP, nullptr, 0, reinterpret_cast<void*>(&shadows_loop), sizeof loop);
    patch::write_call(AFTER_SHADOWS, nullptr, 0, reinterpret_cast<void*>(&after_shadows), sizeof after);
    patch::write_call(SHADOW_FRONT_DRAW, nullptr, 0, reinterpret_cast<void*>(&front_draw), sizeof draw);
    patch::log("merged shadows: installed (the settings page's MergedShadows chooses)");
}
