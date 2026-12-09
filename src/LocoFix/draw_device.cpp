// LocoFixDraw's Direct3D 7: IDirect3D7 and the device (draw_layer.h).
//
// The engine and LocoFix draw only pre-transformed vertices (XYZRHW) with DrawPrimitive: fans and strips of
// triangles, lists of lines, the vertex formats 0x1c4 (with two colours and a texture), 0xc4, 0x44, 0x144 and 0x104
// (the census of draw_census.cpp). No transforms, lights or materials: the device keeps the render states and the
// texture stages' states as they are set and turns each draw into one draw of the backend, with the states it needs -
// the blend, the z test, the culling, the filters and the stages' operations (up to four stages: LocoFix's shadow
// mask uses them).
#include "draw_layer.h"
#include "patch.h"

void fpu_direct3d7_setup();   // fpu_word.cpp: what Direct3D 7 does to the x87 control word at a device's creation

#include <cstring>
#include <vector>

namespace drawl {

namespace {

class Direct3D;

class Device final : public IDirect3DDevice7 {
public:
    Device(Direct3D* d3d, Surface* target);
    ~Device();

    STDMETHOD(QueryInterface)(REFIID iid, void** out) override;
    STDMETHOD_(ULONG, AddRef)() override { return ++refs_; }
    STDMETHOD_(ULONG, Release)() override;
    STDMETHOD(GetCaps)(LPD3DDEVICEDESC7) override;
    STDMETHOD(EnumTextureFormats)(LPD3DENUMPIXELFORMATSCALLBACK, LPVOID) override;
    STDMETHOD(BeginScene)() override { return D3D_OK; }
    STDMETHOD(EndScene)() override { return D3D_OK; }
    STDMETHOD(GetDirect3D)(LPDIRECT3D7*) override;
    STDMETHOD(SetRenderTarget)(LPDIRECTDRAWSURFACE7, DWORD) override;
    STDMETHOD(GetRenderTarget)(LPDIRECTDRAWSURFACE7*) override;
    STDMETHOD(Clear)(DWORD, LPD3DRECT, DWORD, D3DCOLOR, D3DVALUE, DWORD) override;
    STDMETHOD(SetTransform)(D3DTRANSFORMSTATETYPE, LPD3DMATRIX) override { return D3D_OK; }
    STDMETHOD(GetTransform)(D3DTRANSFORMSTATETYPE, LPD3DMATRIX) override;
    STDMETHOD(SetViewport)(LPD3DVIEWPORT7) override;
    STDMETHOD(MultiplyTransform)(D3DTRANSFORMSTATETYPE, LPD3DMATRIX) override { return D3D_OK; }
    STDMETHOD(GetViewport)(LPD3DVIEWPORT7) override;
    STDMETHOD(SetMaterial)(LPD3DMATERIAL7) override { return D3D_OK; }
    STDMETHOD(GetMaterial)(LPD3DMATERIAL7) override;
    STDMETHOD(SetLight)(DWORD, LPD3DLIGHT7) override { return D3D_OK; }
    STDMETHOD(GetLight)(DWORD, LPD3DLIGHT7) override;
    STDMETHOD(SetRenderState)(D3DRENDERSTATETYPE, DWORD) override;
    STDMETHOD(GetRenderState)(D3DRENDERSTATETYPE, LPDWORD) override;
    STDMETHOD(BeginStateBlock)() override;
    STDMETHOD(EndStateBlock)(LPDWORD) override;
    STDMETHOD(PreLoad)(LPDIRECTDRAWSURFACE7) override { return D3D_OK; }
    STDMETHOD(DrawPrimitive)(D3DPRIMITIVETYPE, DWORD, LPVOID, DWORD, DWORD) override;
    STDMETHOD(DrawIndexedPrimitive)(D3DPRIMITIVETYPE, DWORD, LPVOID, DWORD, LPWORD, DWORD, DWORD) override;
    STDMETHOD(SetClipStatus)(LPD3DCLIPSTATUS) override { return D3D_OK; }
    STDMETHOD(GetClipStatus)(LPD3DCLIPSTATUS) override;
    STDMETHOD(DrawPrimitiveStrided)(D3DPRIMITIVETYPE, DWORD, LPD3DDRAWPRIMITIVESTRIDEDDATA, DWORD, DWORD) override;
    STDMETHOD(DrawIndexedPrimitiveStrided)(D3DPRIMITIVETYPE, DWORD, LPD3DDRAWPRIMITIVESTRIDEDDATA, DWORD, LPWORD, DWORD, DWORD) override;
    STDMETHOD(DrawPrimitiveVB)(D3DPRIMITIVETYPE, LPDIRECT3DVERTEXBUFFER7, DWORD, DWORD, DWORD) override;
    STDMETHOD(DrawIndexedPrimitiveVB)(D3DPRIMITIVETYPE, LPDIRECT3DVERTEXBUFFER7, DWORD, DWORD, LPWORD, DWORD, DWORD) override;
    STDMETHOD(ComputeSphereVisibility)(LPD3DVECTOR, LPD3DVALUE, DWORD, DWORD, LPDWORD) override;
    STDMETHOD(GetTexture)(DWORD, LPDIRECTDRAWSURFACE7*) override;
    STDMETHOD(SetTexture)(DWORD, LPDIRECTDRAWSURFACE7) override;
    STDMETHOD(GetTextureStageState)(DWORD, D3DTEXTURESTAGESTATETYPE, LPDWORD) override;
    STDMETHOD(SetTextureStageState)(DWORD, D3DTEXTURESTAGESTATETYPE, DWORD) override;
    STDMETHOD(ValidateDevice)(LPDWORD passes) override {
        if (passes) *passes = 1;
        return D3D_OK;
    }
    STDMETHOD(ApplyStateBlock)(DWORD) override;
    STDMETHOD(CaptureStateBlock)(DWORD) override;
    STDMETHOD(DeleteStateBlock)(DWORD) override;
    STDMETHOD(CreateStateBlock)(D3DSTATEBLOCKTYPE, LPDWORD) override;
    STDMETHOD(Load)(LPDIRECTDRAWSURFACE7, LPPOINT, LPDIRECTDRAWSURFACE7, LPRECT, DWORD) override;
    STDMETHOD(LightEnable)(DWORD, BOOL) override { return D3D_OK; }
    STDMETHOD(GetLightEnable)(DWORD, BOOL*) override;
    STDMETHOD(SetClipPlane)(DWORD, D3DVALUE*) override { return D3D_OK; }
    STDMETHOD(GetClipPlane)(DWORD, D3DVALUE*) override;
    STDMETHOD(GetInfo)(DWORD, LPVOID, DWORD) override { return S_FALSE; }

private:
    ULONG refs_ = 1;
    Direct3D* d3d_;
    Surface* target_ = nullptr;
    D3DVIEWPORT7 viewport_ = {};
    DWORD render_[256] = {};
    DWORD stage_[8][32] = {};
    Surface* texture_[8] = {};
    std::vector<Vertex> vertices_;
};

class Direct3D final : public IDirect3D7 {
public:
    explicit Direct3D(DirectDraw* dd) : dd_(dd) { dd_->AddRef(); }
    ~Direct3D() { dd_->Release(); }
    STDMETHOD(QueryInterface)(REFIID iid, void** out) override {
        if (!out) return E_POINTER;
        if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IDirect3D7)) {
            *out = static_cast<IDirect3D7*>(this);
            AddRef();
            return S_OK;
        }
        if (IsEqualIID(iid, IID_IDirectDraw7)) return dd_->QueryInterface(iid, out);
        *out = nullptr;
        return E_NOINTERFACE;
    }
    STDMETHOD_(ULONG, AddRef)() override { return ++refs_; }
    STDMETHOD_(ULONG, Release)() override {
        const ULONG n = --refs_;
        if (n == 0) delete this;
        return n;
    }
    STDMETHOD(EnumDevices)(LPD3DENUMDEVICESCALLBACK7 callback, LPVOID context) override {
        if (!callback) return DDERR_INVALIDPARAMS;
        D3DDEVICEDESC7 d;
        describe(d);
        char name[] = "OpenLocoland Direct3D 11";
        char description[] = "Direct3D HAL";
        callback(description, name, &d, context);
        return D3D_OK;
    }
    STDMETHOD(CreateDevice)(REFCLSID, LPDIRECTDRAWSURFACE7 target, LPDIRECT3DDEVICE7* out) override {
        if (!target || !out) return DDERR_INVALIDPARAMS;
        // Direct3D 7 with neither DDSCL_FPUSETUP nor DDSCL_FPUPRESERVE takes DDSCL_FPUSETUP ("assumed by default in
        // DirectX 7", ddraw.h): the creation of the device puts the calling thread's x87 control word to single
        // precision, round to nearest, every exception masked, and leaves it so; with DDSCL_FPUPRESERVE the
        // caller's word stays. The exe asks for DDSCL_NORMAL (8) or DDSCL_FULLSCREEN | DDSCL_ALLOWREBOOT |
        // DDSCL_EXCLUSIVE (0x13), so its whole game ran on 0x007f (fpu_word.cpp).
        if (!(dd_->cooperation() & DDSCL_FPUPRESERVE)) fpu_direct3d7_setup();
        *out = new Device(this, static_cast<Surface*>(target));
        return D3D_OK;
    }
    STDMETHOD(CreateVertexBuffer)(LPD3DVERTEXBUFFERDESC, LPDIRECT3DVERTEXBUFFER7*, DWORD) override {
        unsupported("IDirect3D7::CreateVertexBuffer");
        return DDERR_UNSUPPORTED;
    }
    STDMETHOD(EnumZBufferFormats)(REFCLSID, LPD3DENUMPIXELFORMATSCALLBACK callback, LPVOID context) override {
        if (!callback) return DDERR_INVALIDPARAMS;
        DDPIXELFORMAT p;
        pixel_format(Format::D16, p);
        callback(&p, context);
        return D3D_OK;
    }
    STDMETHOD(EvictManagedTextures)() override { return D3D_OK; }

    static void describe(D3DDEVICEDESC7& d);
    DirectDraw* dd() const { return dd_; }

private:
    ULONG refs_ = 1;
    DirectDraw* dd_;
};

void Direct3D::describe(D3DDEVICEDESC7& d) {
    std::memset(&d, 0, sizeof d);
    d.dwDevCaps = D3DDEVCAPS_FLOATTLVERTEX | D3DDEVCAPS_EXECUTESYSTEMMEMORY | D3DDEVCAPS_TLVERTEXSYSTEMMEMORY |
                  D3DDEVCAPS_TEXTUREVIDEOMEMORY | D3DDEVCAPS_DRAWPRIMTLVERTEX | D3DDEVCAPS_CANRENDERAFTERFLIP |
                  D3DDEVCAPS_TEXTURENONLOCALVIDMEM | D3DDEVCAPS_DRAWPRIMITIVES2 | D3DDEVCAPS_DRAWPRIMITIVES2EX |
                  D3DDEVCAPS_HWRASTERIZATION | D3DDEVCAPS_CANBLTSYSTONONLOCAL;
    for (D3DPRIMCAPS* p : {&d.dpcLineCaps, &d.dpcTriCaps}) {
        p->dwSize = sizeof *p;
        p->dwMiscCaps = D3DPMISCCAPS_MASKZ | D3DPMISCCAPS_CULLNONE | D3DPMISCCAPS_CULLCW | D3DPMISCCAPS_CULLCCW;
        p->dwRasterCaps = D3DPRASTERCAPS_DITHER | D3DPRASTERCAPS_ZTEST | D3DPRASTERCAPS_FOGVERTEX | D3DPRASTERCAPS_MIPMAPLODBIAS |
                          D3DPRASTERCAPS_ZBIAS | D3DPRASTERCAPS_WBUFFER;
        p->dwZCmpCaps = p->dwAlphaCmpCaps = D3DPCMPCAPS_NEVER | D3DPCMPCAPS_LESS | D3DPCMPCAPS_EQUAL | D3DPCMPCAPS_LESSEQUAL |
                                            D3DPCMPCAPS_GREATER | D3DPCMPCAPS_NOTEQUAL | D3DPCMPCAPS_GREATEREQUAL | D3DPCMPCAPS_ALWAYS;
        p->dwSrcBlendCaps = p->dwDestBlendCaps = D3DPBLENDCAPS_ZERO | D3DPBLENDCAPS_ONE | D3DPBLENDCAPS_SRCCOLOR |
                                                 D3DPBLENDCAPS_INVSRCCOLOR | D3DPBLENDCAPS_SRCALPHA | D3DPBLENDCAPS_INVSRCALPHA |
                                                 D3DPBLENDCAPS_DESTALPHA | D3DPBLENDCAPS_INVDESTALPHA | D3DPBLENDCAPS_DESTCOLOR |
                                                 D3DPBLENDCAPS_INVDESTCOLOR | D3DPBLENDCAPS_SRCALPHASAT;
        p->dwShadeCaps = D3DPSHADECAPS_COLORGOURAUDRGB | D3DPSHADECAPS_SPECULARGOURAUDRGB | D3DPSHADECAPS_ALPHAGOURAUDBLEND |
                         D3DPSHADECAPS_FOGGOURAUD;
        p->dwTextureCaps = D3DPTEXTURECAPS_PERSPECTIVE | D3DPTEXTURECAPS_ALPHA | D3DPTEXTURECAPS_ALPHAPALETTE |
                           D3DPTEXTURECAPS_TRANSPARENCY;   // no POW2: the engine asks it anyway (Graphics_ReadTextureCaps)
        p->dwTextureFilterCaps = D3DPTFILTERCAPS_NEAREST | D3DPTFILTERCAPS_LINEAR | D3DPTFILTERCAPS_MINFPOINT |
                                 D3DPTFILTERCAPS_MINFLINEAR | D3DPTFILTERCAPS_MAGFPOINT | D3DPTFILTERCAPS_MAGFLINEAR;
        p->dwTextureBlendCaps = D3DPTBLENDCAPS_MODULATE | D3DPTBLENDCAPS_MODULATEALPHA | D3DPTBLENDCAPS_ADD;
        p->dwTextureAddressCaps = D3DPTADDRESSCAPS_WRAP | D3DPTADDRESSCAPS_MIRROR | D3DPTADDRESSCAPS_CLAMP |
                                  D3DPTADDRESSCAPS_INDEPENDENTUV;
    }
    d.dwDeviceRenderBitDepth = DDBD_16 | DDBD_32;
    d.dwDeviceZBufferBitDepth = DDBD_16;
    d.dwMinTextureWidth = d.dwMinTextureHeight = 1;
    d.dwMaxTextureWidth = d.dwMaxTextureHeight = 2048;   // dgVoodoo's (error.log "TextureCaps")
    d.dwMaxTextureRepeat = d.dwMaxTextureAspectRatio = 2048;
    d.dvGuardBandLeft = d.dvGuardBandTop = -8192;
    d.dvGuardBandRight = d.dvGuardBandBottom = 8192;
    d.dvExtentsAdjust = 0;
    d.dwStencilCaps = 0;
    d.dwFVFCaps = 8;
    d.dwTextureOpCaps = D3DTEXOPCAPS_DISABLE | D3DTEXOPCAPS_SELECTARG1 | D3DTEXOPCAPS_SELECTARG2 | D3DTEXOPCAPS_MODULATE |
                        D3DTEXOPCAPS_MODULATE2X | D3DTEXOPCAPS_MODULATE4X | D3DTEXOPCAPS_ADD | D3DTEXOPCAPS_ADDSIGNED |
                        D3DTEXOPCAPS_SUBTRACT | D3DTEXOPCAPS_ADDSMOOTH | D3DTEXOPCAPS_BLENDDIFFUSEALPHA |
                        D3DTEXOPCAPS_BLENDTEXTUREALPHA | D3DTEXOPCAPS_BLENDFACTORALPHA | D3DTEXOPCAPS_BLENDCURRENTALPHA;
    d.wMaxTextureBlendStages = d.wMaxSimultaneousTextures = 4;
    d.dwMaxActiveLights = 0;
    d.dvMaxVertexW = 1e10f;
    d.deviceGUID = IID_IDirect3DHALDevice;
    d.wMaxUserClipPlanes = 0;
    d.wMaxVertexBlendMatrices = 0;
    d.dwVertexProcessingCaps = 0;
}

Device::Device(Direct3D* d3d, Surface* target) : d3d_(d3d), target_(target) {
    d3d_->AddRef();
    target_->AddRef();
    viewport_ = {0, 0, static_cast<DWORD>(target->width()), static_cast<DWORD>(target->height()), 0.0f, 1.0f};
    // Direct3D 7's defaults
    render_[D3DRENDERSTATE_ZENABLE] = target->attached_z() ? D3DZB_TRUE : D3DZB_FALSE;
    render_[D3DRENDERSTATE_ZWRITEENABLE] = TRUE;
    render_[D3DRENDERSTATE_ZFUNC] = D3DCMP_LESSEQUAL;
    render_[D3DRENDERSTATE_SRCBLEND] = D3DBLEND_ONE;
    render_[D3DRENDERSTATE_DESTBLEND] = D3DBLEND_ZERO;
    render_[D3DRENDERSTATE_CULLMODE] = D3DCULL_CCW;
    render_[D3DRENDERSTATE_ALPHAFUNC] = D3DCMP_ALWAYS;
    render_[D3DRENDERSTATE_TEXTUREFACTOR] = 0xFFFFFFFF;
    render_[D3DRENDERSTATE_SHADEMODE] = D3DSHADE_GOURAUD;
    render_[D3DRENDERSTATE_FILLMODE] = D3DFILL_SOLID;
    render_[D3DRENDERSTATE_LIGHTING] = TRUE;
    render_[D3DRENDERSTATE_CLIPPING] = TRUE;
    for (int s = 0; s < 8; ++s) {
        stage_[s][D3DTSS_COLOROP] = s == 0 ? D3DTOP_MODULATE : D3DTOP_DISABLE;
        stage_[s][D3DTSS_COLORARG1] = D3DTA_TEXTURE;
        stage_[s][D3DTSS_COLORARG2] = D3DTA_CURRENT;
        stage_[s][D3DTSS_ALPHAOP] = s == 0 ? D3DTOP_SELECTARG1 : D3DTOP_DISABLE;
        stage_[s][D3DTSS_ALPHAARG1] = D3DTA_TEXTURE;
        stage_[s][D3DTSS_ALPHAARG2] = D3DTA_CURRENT;
        stage_[s][D3DTSS_TEXCOORDINDEX] = s;
        stage_[s][D3DTSS_ADDRESS] = stage_[s][D3DTSS_ADDRESSU] = stage_[s][D3DTSS_ADDRESSV] = D3DTADDRESS_WRAP;
        stage_[s][D3DTSS_MAGFILTER] = D3DTFG_POINT;
        stage_[s][D3DTSS_MINFILTER] = D3DTFN_POINT;
        stage_[s][D3DTSS_MIPFILTER] = D3DTFP_NONE;
    }
}

Device::~Device() {
    for (Surface*& t : texture_)
        if (t) t->Release();
    target_->Release();
    d3d_->Release();
}

STDMETHODIMP Device::QueryInterface(REFIID iid, void** out) {
    if (!out) return E_POINTER;
    if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IDirect3DDevice7)) {
        *out = static_cast<IDirect3DDevice7*>(this);
        AddRef();
        return S_OK;
    }
    *out = nullptr;
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) Device::Release() {
    const ULONG n = --refs_;
    if (n == 0) delete this;
    return n;
}

STDMETHODIMP Device::GetCaps(LPD3DDEVICEDESC7 d) {
    if (!d) return DDERR_INVALIDPARAMS;
    Direct3D::describe(*d);
    return D3D_OK;
}

STDMETHODIMP Device::EnumTextureFormats(LPD3DENUMPIXELFORMATSCALLBACK callback, LPVOID context) {
    if (!callback) return DDERR_INVALIDPARAMS;
    // dgVoodoo's order of the formats the engine looks for (error.log "Enum texture format")
    for (Format f : {Format::P8, Format::X1R5G5B5, Format::A1R5G5B5, Format::A4R4G4B4, Format::R5G6B5, Format::X8R8G8B8,
                     Format::A8R8G8B8}) {
        DDPIXELFORMAT p;
        pixel_format(f, p);
        if (callback(&p, context) == D3DENUMRET_CANCEL) break;
    }
    return D3D_OK;
}

STDMETHODIMP Device::GetDirect3D(LPDIRECT3D7* out) {
    if (!out) return DDERR_INVALIDPARAMS;
    d3d_->AddRef();
    *out = d3d_;
    return D3D_OK;
}

STDMETHODIMP Device::SetRenderTarget(LPDIRECTDRAWSURFACE7 s, DWORD) {
    auto* target = static_cast<Surface*>(s);
    if (!target || !target->on_card()) return DDERR_INVALIDPARAMS;
    target->AddRef();
    target_->Release();
    target_ = target;
    return D3D_OK;
}

STDMETHODIMP Device::GetRenderTarget(LPDIRECTDRAWSURFACE7* out) {
    if (!out) return DDERR_INVALIDPARAMS;
    target_->AddRef();
    *out = target_;
    return D3D_OK;
}

STDMETHODIMP Device::Clear(DWORD count, LPD3DRECT rects, DWORD flags, D3DCOLOR colour, D3DVALUE z, DWORD) {
    const RECT view = {static_cast<LONG>(viewport_.dwX), static_cast<LONG>(viewport_.dwY),
                       static_cast<LONG>(viewport_.dwX + viewport_.dwWidth), static_cast<LONG>(viewport_.dwY + viewport_.dwHeight)};
    std::vector<RECT> list;
    if (!count || !rects) list.push_back(view);
    for (DWORD i = 0; rects && i < count; ++i) {
        RECT r = {rects[i].x1, rects[i].y1, rects[i].x2, rects[i].y2};
        if (IntersectRect(&r, &r, &view)) list.push_back(r);
    }
    const uint32_t rgba = (colour & 0xFF00FF00) | (colour >> 16 & 0xFF) | (colour & 0xFF) << 16;
    for (const RECT& r : list) {
        if ((flags & D3DCLEAR_TARGET) && target_->image()) {
            backend()->fill(target_->image(), r, rgba);
            target_->card_wrote();
        }
        Surface* zs = target_->attached_z();
        if ((flags & D3DCLEAR_ZBUFFER) && zs && zs->image()) {
            backend()->fill_depth(zs->image(), r, z);
            zs->card_wrote();
        }
    }
    return D3D_OK;
}

STDMETHODIMP Device::SetViewport(LPD3DVIEWPORT7 v) {
    if (!v) return DDERR_INVALIDPARAMS;
    viewport_ = *v;
    return D3D_OK;
}

STDMETHODIMP Device::GetViewport(LPD3DVIEWPORT7 v) {
    if (!v) return DDERR_INVALIDPARAMS;
    *v = viewport_;
    return D3D_OK;
}

STDMETHODIMP Device::SetRenderState(D3DRENDERSTATETYPE state, DWORD value) {
    if (state < 0 || state >= 256) return DDERR_INVALIDPARAMS;
    render_[state] = value;
    return D3D_OK;
}

STDMETHODIMP Device::GetRenderState(D3DRENDERSTATETYPE state, LPDWORD value) {
    if (state < 0 || state >= 256 || !value) return DDERR_INVALIDPARAMS;
    *value = render_[state];
    return D3D_OK;
}

STDMETHODIMP Device::GetTexture(DWORD stage, LPDIRECTDRAWSURFACE7* out) {
    if (stage >= 8 || !out) return DDERR_INVALIDPARAMS;
    *out = texture_[stage];
    if (texture_[stage]) texture_[stage]->AddRef();
    return D3D_OK;
}

STDMETHODIMP Device::SetTexture(DWORD stage, LPDIRECTDRAWSURFACE7 s) {
    if (stage >= 8) return DDERR_INVALIDPARAMS;
    auto* t = static_cast<Surface*>(s);
    if (t) t->AddRef();
    if (texture_[stage]) texture_[stage]->Release();
    texture_[stage] = t;
    return D3D_OK;
}

STDMETHODIMP Device::GetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, LPDWORD value) {
    if (stage >= 8 || type < 0 || type >= 32 || !value) return DDERR_INVALIDPARAMS;
    *value = stage_[stage][type];
    return D3D_OK;
}

STDMETHODIMP Device::SetTextureStageState(DWORD stage, D3DTEXTURESTAGESTATETYPE type, DWORD value) {
    if (stage >= 8 || type < 0 || type >= 32) return DDERR_INVALIDPARAMS;
    stage_[stage][type] = value;
    if (type == D3DTSS_ADDRESS) stage_[stage][D3DTSS_ADDRESSU] = stage_[stage][D3DTSS_ADDRESSV] = value;
    return D3D_OK;
}

STDMETHODIMP Device::DrawPrimitive(D3DPRIMITIVETYPE type, DWORD fvf, LPVOID data, DWORD count, DWORD) {
    if (!data || count == 0) return D3D_OK;
    if ((fvf & D3DFVF_POSITION_MASK) != D3DFVF_XYZRHW) {
        unsupported("IDirect3DDevice7::DrawPrimitive of vertices that are not pre-transformed");
        return DDERR_UNSUPPORTED;
    }
    // the vertex as the format lays it out: position, (diffuse), (specular), texture coordinates
    const bool has_diffuse = (fvf & D3DFVF_DIFFUSE) != 0, has_specular = (fvf & D3DFVF_SPECULAR) != 0;
    const int textures = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
    const size_t stride = 16 + (has_diffuse ? 4 : 0) + (has_specular ? 4 : 0) + 8 * textures;
    auto vertex = [&](DWORD i) {
        const uint8_t* p = static_cast<const uint8_t*>(data) + i * stride;
        Vertex v;
        std::memcpy(&v.x, p, 16);
        p += 16;
        v.diffuse = 0xFFFFFFFF;
        v.specular = 0xFF000000;   // no specular colour, and no fog
        if (has_diffuse) {
            std::memcpy(&v.diffuse, p, 4);
            p += 4;
        }
        if (has_specular) {
            std::memcpy(&v.specular, p, 4);
            p += 4;
        }
        v.u = v.v = 0;
        if (textures) std::memcpy(&v.u, p, 8);
        return v;
    };
    vertices_.clear();
    Topology topology;
    switch (type) {
    case D3DPT_POINTLIST: topology = Topology::Points; break;
    case D3DPT_LINELIST: topology = Topology::Lines; break;
    case D3DPT_LINESTRIP: topology = Topology::LineStrip; break;
    case D3DPT_TRIANGLELIST: topology = Topology::Triangles; break;
    case D3DPT_TRIANGLESTRIP: topology = Topology::TriangleStrip; break;
    case D3DPT_TRIANGLEFAN: topology = Topology::Triangles; break;
    default: return DDERR_INVALIDPARAMS;
    }
    if (type == D3DPT_TRIANGLEFAN) {   // Direct3D 10 and later have no fans: a list of the same triangles
        for (DWORD i = 1; i + 1 < count; ++i) {
            vertices_.push_back(vertex(0));
            vertices_.push_back(vertex(i));
            vertices_.push_back(vertex(i + 1));
        }
    } else {
        for (DWORD i = 0; i < count; ++i) vertices_.push_back(vertex(i));
    }
    if (vertices_.empty()) return D3D_OK;

    GpuImage* target = target_->image();
    if (!target) return D3D_OK;
    Surface* zs = target_->attached_z();
    GpuImage* depth = zs ? zs->image() : nullptr;
    Pipeline p;
    p.blend = render_[D3DRENDERSTATE_ALPHABLENDENABLE] != 0;
    p.src_blend = static_cast<uint8_t>(render_[D3DRENDERSTATE_SRCBLEND]);
    p.dest_blend = static_cast<uint8_t>(render_[D3DRENDERSTATE_DESTBLEND]);
    p.z_enable = depth && render_[D3DRENDERSTATE_ZENABLE] != D3DZB_FALSE;
    p.z_write = render_[D3DRENDERSTATE_ZWRITEENABLE] != 0;
    p.z_func = static_cast<uint8_t>(render_[D3DRENDERSTATE_ZFUNC]);
    p.cull = static_cast<uint8_t>(render_[D3DRENDERSTATE_CULLMODE]);
    p.alpha_test = render_[D3DRENDERSTATE_ALPHATESTENABLE] != 0;
    p.alpha_func = static_cast<uint8_t>(render_[D3DRENDERSTATE_ALPHAFUNC]);
    p.alpha_ref = static_cast<uint8_t>(render_[D3DRENDERSTATE_ALPHAREF]);
    p.specular = render_[D3DRENDERSTATE_SPECULARENABLE] != 0;
    p.fog = render_[D3DRENDERSTATE_FOGENABLE] != 0;
    p.fog_colour = render_[D3DRENDERSTATE_FOGCOLOR];
    p.factor = render_[D3DRENDERSTATE_TEXTUREFACTOR];
    for (int s = 0; s < 4; ++s) {
        p.colour_op[s][0] = static_cast<int>(stage_[s][D3DTSS_COLOROP]);
        p.colour_op[s][1] = static_cast<int>(stage_[s][D3DTSS_COLORARG1]);
        p.colour_op[s][2] = static_cast<int>(stage_[s][D3DTSS_COLORARG2]);
        p.alpha_op[s][0] = static_cast<int>(stage_[s][D3DTSS_ALPHAOP]);
        p.alpha_op[s][1] = static_cast<int>(stage_[s][D3DTSS_ALPHAARG1]);
        p.alpha_op[s][2] = static_cast<int>(stage_[s][D3DTSS_ALPHAARG2]);
    }
    p.mag_filter = static_cast<uint8_t>(stage_[0][D3DTSS_MAGFILTER]);
    p.min_filter = static_cast<uint8_t>(stage_[0][D3DTSS_MINFILTER]);
    p.address_u = static_cast<uint8_t>(stage_[0][D3DTSS_ADDRESSU]);
    p.address_v = static_cast<uint8_t>(stage_[0][D3DTSS_ADDRESSV]);
    GpuImage* texture = nullptr;
    if (texture_[0] && !texture_[0]->z_buffer()) texture = texture_[0]->image();
    p.texture = texture != nullptr;
    const RECT view = {static_cast<LONG>(viewport_.dwX), static_cast<LONG>(viewport_.dwY),
                       static_cast<LONG>(viewport_.dwX + viewport_.dwWidth), static_cast<LONG>(viewport_.dwY + viewport_.dwHeight)};
    backend()->draw(target, depth, view, p, texture, topology, vertices_.data(), static_cast<int>(vertices_.size()));
    target_->card_wrote();
    if (zs && p.z_enable && p.z_write) zs->card_wrote();
    return D3D_OK;
}

#define NOT_DONE(name)                                       \
    {                                                        \
        unsupported("IDirect3DDevice7::" name);              \
        return DDERR_UNSUPPORTED;                            \
    }
STDMETHODIMP Device::GetTransform(D3DTRANSFORMSTATETYPE, LPD3DMATRIX) NOT_DONE("GetTransform")
STDMETHODIMP Device::GetMaterial(LPD3DMATERIAL7) NOT_DONE("GetMaterial")
STDMETHODIMP Device::GetLight(DWORD, LPD3DLIGHT7) NOT_DONE("GetLight")
STDMETHODIMP Device::BeginStateBlock() NOT_DONE("BeginStateBlock")
STDMETHODIMP Device::EndStateBlock(LPDWORD) NOT_DONE("EndStateBlock")
STDMETHODIMP Device::DrawIndexedPrimitive(D3DPRIMITIVETYPE, DWORD, LPVOID, DWORD, LPWORD, DWORD, DWORD) NOT_DONE("DrawIndexedPrimitive")
STDMETHODIMP Device::GetClipStatus(LPD3DCLIPSTATUS) NOT_DONE("GetClipStatus")
STDMETHODIMP Device::DrawPrimitiveStrided(D3DPRIMITIVETYPE, DWORD, LPD3DDRAWPRIMITIVESTRIDEDDATA, DWORD, DWORD) NOT_DONE("DrawPrimitiveStrided")
STDMETHODIMP Device::DrawIndexedPrimitiveStrided(D3DPRIMITIVETYPE, DWORD, LPD3DDRAWPRIMITIVESTRIDEDDATA, DWORD, LPWORD, DWORD, DWORD)
    NOT_DONE("DrawIndexedPrimitiveStrided")
STDMETHODIMP Device::DrawPrimitiveVB(D3DPRIMITIVETYPE, LPDIRECT3DVERTEXBUFFER7, DWORD, DWORD, DWORD) NOT_DONE("DrawPrimitiveVB")
STDMETHODIMP Device::DrawIndexedPrimitiveVB(D3DPRIMITIVETYPE, LPDIRECT3DVERTEXBUFFER7, DWORD, DWORD, LPWORD, DWORD, DWORD)
    NOT_DONE("DrawIndexedPrimitiveVB")
STDMETHODIMP Device::ComputeSphereVisibility(LPD3DVECTOR, LPD3DVALUE, DWORD, DWORD, LPDWORD) NOT_DONE("ComputeSphereVisibility")
STDMETHODIMP Device::ApplyStateBlock(DWORD) NOT_DONE("ApplyStateBlock")
STDMETHODIMP Device::CaptureStateBlock(DWORD) NOT_DONE("CaptureStateBlock")
STDMETHODIMP Device::DeleteStateBlock(DWORD) NOT_DONE("DeleteStateBlock")
STDMETHODIMP Device::CreateStateBlock(D3DSTATEBLOCKTYPE, LPDWORD) NOT_DONE("CreateStateBlock")
STDMETHODIMP Device::Load(LPDIRECTDRAWSURFACE7, LPPOINT, LPDIRECTDRAWSURFACE7, LPRECT, DWORD) NOT_DONE("Load")
STDMETHODIMP Device::GetLightEnable(DWORD, BOOL*) NOT_DONE("GetLightEnable")
STDMETHODIMP Device::GetClipPlane(DWORD, D3DVALUE*) NOT_DONE("GetClipPlane")
#undef NOT_DONE

}  // namespace

IDirect3D7* make_direct3d(DirectDraw* dd) { return new Direct3D(dd); }

}  // namespace drawl
