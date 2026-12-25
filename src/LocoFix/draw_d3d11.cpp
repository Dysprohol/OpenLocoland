// The Direct3D 11 backend of LocoFixDraw, our own drawing layer (draw_backend.h).
//
// The device: a graphics card at feature level 11.0, 10.1 or 10.0; when there is none (or its driver cannot make
// one) WARP, Windows' software device. d3d11.dll is loaded only when the layer is chosen, so a game drawn by
// dgVoodoo never loads it through us. Every picture on the card is R8G8B8A8 (a 16-bit surface's colours widened,
// as dgVoodoo keeps them in 32 bits) or, for a z-buffer, D16. The shaders (draw_shaders.hlsl) come compiled with
// the DLL. The picture is shown through a swap chain on the game's window, of the blit model (DXGI's DISCARD
// effect), which every Windows from 7 on and Wine have, and which a window's PrintWindow and the editor's GDI
// dialogs work with; presented at once (sync interval 0) - frame_limit.cpp paces the frames. A device the driver
// takes away (removed or reset) is made again at the next present, with every picture (recover).
#include "draw_backend.h"
#include "patch.h"

#include <d3d11.h>
#include <dxgi.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <vector>

#include "draw_shaders_ps_copy.h"
#include "draw_shaders_ps_copy_cut.h"
#include "draw_shaders_ps_copy_key.h"
#include "draw_shaders_ps_depth.h"
#include "draw_shaders_ps_draw.h"
#include "draw_shaders_ps_fill.h"
#include "draw_shaders_ps_fill_depth.h"
#include "draw_shaders_ps_read16.h"
#include "draw_shaders_ps_write_back.h"
#include "draw_shaders_vs_draw.h"
#include "draw_shaders_vs_quad.h"

namespace drawl {

struct GpuImage {
    ID3D11Texture2D* texture = nullptr;
    ID3D11ShaderResourceView* view = nullptr;
    ID3D11RenderTargetView* target = nullptr;
    ID3D11DepthStencilView* depth = nullptr;
    int w = 0, h = 0;
    bool is_depth = false;   // made by make_depth (made again the same way after a lost device)
};

namespace {

template <class T> void release(T*& p) {
    if (p) p->Release();
    p = nullptr;
}

struct DrawConstants {
    float scale[2];
    float texture;
    float specular;
    int colour_op[4][4];
    int alpha_op[4][4];
    float factor[4];
    float fog_colour[4];
    int alpha_test[4];
};
struct QuadConstants {
    float dst[4];
    float src[4];
    float key[4];
};

void colour_floats(uint32_t argb, float* out) {   // D3DCOLOR -> r, g, b, a
    out[0] = ((argb >> 16) & 255) / 255.0f;
    out[1] = ((argb >> 8) & 255) / 255.0f;
    out[2] = (argb & 255) / 255.0f;
    out[3] = (argb >> 24) / 255.0f;
}

D3D11_BLEND blend_of(uint8_t b) {
    switch (b) {
    case 1: return D3D11_BLEND_ZERO;
    case 2: return D3D11_BLEND_ONE;
    case 3: return D3D11_BLEND_SRC_COLOR;
    case 4: return D3D11_BLEND_INV_SRC_COLOR;
    case 5: return D3D11_BLEND_SRC_ALPHA;
    case 6: return D3D11_BLEND_INV_SRC_ALPHA;
    case 7: return D3D11_BLEND_DEST_ALPHA;
    case 8: return D3D11_BLEND_INV_DEST_ALPHA;
    case 9: return D3D11_BLEND_DEST_COLOR;
    case 10: return D3D11_BLEND_INV_DEST_COLOR;
    case 11: return D3D11_BLEND_SRC_ALPHA_SAT;
    default: return D3D11_BLEND_ONE;
    }
}

// The alpha part of a colour blend factor (D3D11 takes no colours for alpha).
D3D11_BLEND alpha_blend_of(uint8_t b) {
    switch (b) {
    case 3: return D3D11_BLEND_SRC_ALPHA;
    case 4: return D3D11_BLEND_INV_SRC_ALPHA;
    case 9: return D3D11_BLEND_DEST_ALPHA;
    case 10: return D3D11_BLEND_INV_DEST_ALPHA;
    default: return blend_of(b);
    }
}

D3D11_COMPARISON_FUNC compare_of(uint8_t f) {
    return f >= 1 && f <= 8 ? static_cast<D3D11_COMPARISON_FUNC>(f) : D3D11_COMPARISON_ALWAYS;   // the same numbers
}

class D3D11Backend final : public Backend {
public:
    ~D3D11Backend() override;
    bool start(bool force_warp, std::string& why);

    const std::string& device_name() const override { return name_; }
    bool software() const override { return warp_; }
    GpuImage* make_colour(int w, int h) override;
    GpuImage* make_depth(int w, int h) override;
    void free(GpuImage* image) override;
    void upload(GpuImage* image, const RECT& rect, const uint32_t* rgba, int pitch) override;
    void read(GpuImage* image, const RECT& rect, uint32_t* rgba, int pitch) override;
    void read16(GpuImage* image, const RECT& rect, uint16_t* pixels, int pitch, bool r565) override;
    void upload_depth(GpuImage* depth, const RECT& rect, const uint16_t* values, int pitch) override;
    bool read_depth(GpuImage* depth, const RECT& rect, uint16_t* values, int pitch) override;
    void fill(GpuImage* image, const RECT& rect, uint32_t rgba) override;
    void fill_depth(GpuImage* depth, const RECT& rect, float z) override;
    void copy(GpuImage* dst, const RECT& dst_rect, GpuImage* src, const RECT& src_rect, CopyMode mode, uint32_t key, bool r565,
              bool linear) override;
    void write_back(GpuImage* image, const RECT& rect, const uint16_t* pixels, bool r565) override;
    void draw(GpuImage* target, GpuImage* depth, const RECT& viewport, const Pipeline& state, GpuImage* texture, Topology topology,
              const Vertex* vertices, int count) override;
    bool present(HWND window, GpuImage* image, const RECT& src, const RECT& dst, bool linear) override;
    unsigned generation() const override { return generation_; }
    void simulate_device_lost() override { simulate_lost_ = true; }
    void capture_next_present() override { capture_ = true; }
    bool take_window_picture(std::vector<uint32_t>& rgba, int& w, int& h) override {
        if (captured_.empty()) return false;
        rgba.swap(captured_);
        captured_.clear();
        w = captured_w_;
        h = captured_h_;
        return true;
    }

private:
    bool make_device(bool force_warp, std::string& why);   // device_, context_, factory_, name_
    bool make_objects(std::string& why);                    // the shaders, the states, the buffers
    void release_objects();                                 // everything made on the device but the images
    bool make_image(GpuImage* image);                       // its texture and views, by its kind and size
    void release_image(GpuImage* image);
    void recover(HRESULT reason);                           // a lost device: a new one, every image made again
    struct Scratch {   // a texture kept for uploads or readbacks of one size and format
        ID3D11Texture2D* texture = nullptr;
        ID3D11ShaderResourceView* view = nullptr;
        int w = 0, h = 0;
    };
    bool make_scratch(Scratch& s, int w, int h, DXGI_FORMAT format, D3D11_USAGE usage, UINT bind, UINT cpu);
    void quad(ID3D11RenderTargetView* target, ID3D11DepthStencilView* depth, int target_w, int target_h, const RECT& dst,
              ID3D11ShaderResourceView* source, int source_w, int source_h, const RECT& src, ID3D11PixelShader* shader,
              const float key[4], ID3D11DepthStencilState* depth_state, bool linear);
    ID3D11BlendState* blend_state(const Pipeline& p);
    ID3D11DepthStencilState* depth_state(const Pipeline& p);
    ID3D11RasterizerState* raster_state(uint8_t cull);
    ID3D11SamplerState* sampler(uint8_t mag, uint8_t min, uint8_t u, uint8_t v);
    bool swap_chain_for(HWND window);

    std::string name_;
    bool warp_ = false;
    HMODULE d3d11_ = nullptr;
    ID3D11Device* device_ = nullptr;
    ID3D11DeviceContext* context_ = nullptr;
    IDXGIFactory* factory_ = nullptr;
    IDXGISwapChain* swap_ = nullptr;
    HWND swap_window_ = nullptr;
    int swap_w_ = 0, swap_h_ = 0;
    ID3D11RenderTargetView* swap_target_ = nullptr;

    ID3D11VertexShader* vs_draw_ = nullptr;
    ID3D11VertexShader* vs_quad_ = nullptr;
    ID3D11PixelShader* ps_draw_ = nullptr;
    ID3D11PixelShader* ps_copy_ = nullptr;
    ID3D11PixelShader* ps_copy_key_ = nullptr;
    ID3D11PixelShader* ps_copy_cut_ = nullptr;
    ID3D11PixelShader* ps_depth_ = nullptr;
    ID3D11PixelShader* ps_write_back_ = nullptr;
    ID3D11PixelShader* ps_fill_ = nullptr;
    ID3D11PixelShader* ps_fill_depth_ = nullptr;
    ID3D11PixelShader* ps_read16_ = nullptr;
    ID3D11Texture2D* cut_ = nullptr;           // read16's R16_UINT target, its view and its staging copy
    ID3D11RenderTargetView* cut_view_ = nullptr;
    ID3D11Texture2D* cut_staging_ = nullptr;
    int cut_w_ = 0, cut_h_ = 0;
    ID3D11InputLayout* layout_ = nullptr;
    ID3D11Buffer* vertices_ = nullptr;
    UINT vertex_capacity_ = 0, vertex_used_ = 0;
    ID3D11Buffer* draw_constants_ = nullptr;
    ID3D11Buffer* quad_constants_ = nullptr;
    DrawConstants last_draw_ = {};
    bool draw_constants_set_ = false;

    ID3D11BlendState* no_blend_ = nullptr;
    ID3D11DepthStencilState* no_depth_ = nullptr;
    ID3D11DepthStencilState* depth_always_ = nullptr;
    ID3D11RasterizerState* quad_raster_ = nullptr;
    ID3D11SamplerState* point_ = nullptr;
    ID3D11SamplerState* linear_ = nullptr;
    std::map<uint32_t, ID3D11BlendState*> blends_;
    std::map<uint32_t, ID3D11DepthStencilState*> depths_;
    std::map<uint32_t, ID3D11RasterizerState*> rasters_;
    std::map<uint32_t, ID3D11SamplerState*> samplers_;

    Scratch upload_depth_, pixels_;
    Scratch depth_dynamic_;        // upload_depth's own: written whole each time (645)
    int depth_fallbacks_ = 0;      // frames whose depth went the old way (the first one logged)
    GpuImage* before_ = nullptr;   // the write-back's copy of the picture before
    std::map<uint64_t, Scratch> staging_;   // readbacks by size and format

    std::set<GpuImage*> images_;   // every image alive, made again after a lost device
    bool force_warp_ = false;
    unsigned generation_ = 0;
    bool simulate_lost_ = false;
    DWORD next_try_ = 0;
    bool capture_ = false;                 // test mode: copy the next present's window picture
    std::vector<uint32_t> captured_;
    int captured_w_ = 0, captured_h_ = 0;   // a device that could not be made again: the next try (GetTickCount)
};

D3D11Backend::~D3D11Backend() {
    free(before_);
    release_objects();
    for (GpuImage* image : images_) {
        release_image(image);
        delete image;
    }
    images_.clear();
    release(factory_);
    release(context_);
    release(device_);
}

void D3D11Backend::release_objects() {
    for (auto& e : blends_) release(e.second);
    for (auto& e : depths_) release(e.second);
    for (auto& e : rasters_) release(e.second);
    for (auto& e : samplers_) release(e.second);
    blends_.clear();
    depths_.clear();
    rasters_.clear();
    samplers_.clear();
    for (auto& e : staging_) release(e.second.texture);
    staging_.clear();
    for (Scratch* s : {&upload_depth_, &pixels_, &depth_dynamic_}) {
        release(s->view);
        release(s->texture);
        s->w = s->h = 0;
    }
    release(cut_view_);
    release(cut_);
    release(cut_staging_);
    cut_w_ = cut_h_ = 0;
    release(no_blend_);
    release(no_depth_);
    release(depth_always_);
    release(quad_raster_);
    point_ = linear_ = nullptr;   // in samplers_
    release(vertices_);
    vertex_capacity_ = vertex_used_ = 0;
    release(draw_constants_);
    release(quad_constants_);
    draw_constants_set_ = false;
    release(layout_);
    for (ID3D11PixelShader** ps : {&ps_draw_, &ps_copy_, &ps_copy_key_, &ps_copy_cut_, &ps_depth_, &ps_write_back_, &ps_fill_, &ps_fill_depth_, &ps_read16_})
        release(*ps);
    release(vs_draw_);
    release(vs_quad_);
    release(swap_target_);
    release(swap_);
    swap_window_ = nullptr;
    swap_w_ = swap_h_ = 0;
}

bool D3D11Backend::start(bool force_warp, std::string& why) {
    d3d11_ = LoadLibraryA("d3d11.dll");
    if (!d3d11_) {
        why = "d3d11.dll not found";
        return false;
    }
    force_warp_ = force_warp;
    return make_device(force_warp, why) && make_objects(why);
}

bool D3D11Backend::make_device(bool force_warp, std::string& why) {
    const auto create = reinterpret_cast<PFN_D3D11_CREATE_DEVICE>(GetProcAddress(d3d11_, "D3D11CreateDevice"));
    if (!create) {
        why = "d3d11.dll has no D3D11CreateDevice";
        return false;
    }
    const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
    D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_10_0;
    HRESULT hr = E_FAIL;
    if (!force_warp) {
        hr = create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, levels, 3, D3D11_SDK_VERSION, &device_, &level, &context_);
        if (FAILED(hr)) patch::log("LocoFixDraw: no graphics card device at feature level 10.0 or better (%08lX) - WARP",
                                   static_cast<unsigned long>(hr));
    }
    if (FAILED(hr)) {
        hr = create(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, 0, levels, 3, D3D11_SDK_VERSION, &device_, &level, &context_);
        warp_ = SUCCEEDED(hr);
    }
    if (FAILED(hr)) {
        char text[64];
        std::snprintf(text, sizeof text, "no Direct3D 11 device, not even WARP (%08lX)", static_cast<unsigned long>(hr));
        why = text;
        return false;
    }
    IDXGIDevice* dxgi = nullptr;
    IDXGIAdapter* adapter = nullptr;
    DXGI_ADAPTER_DESC desc = {};
    if (SUCCEEDED(device_->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgi))) &&
        SUCCEEDED(dxgi->GetAdapter(&adapter))) {
        adapter->GetDesc(&desc);
        adapter->GetParent(__uuidof(IDXGIFactory), reinterpret_cast<void**>(&factory_));
    }
    release(adapter);
    release(dxgi);
    if (!factory_) {
        why = "no DXGI factory";
        return false;
    }
    char adapter_name[128] = {};
    WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, adapter_name, sizeof adapter_name - 1, nullptr, nullptr);
    char text[256];
    std::snprintf(text, sizeof text, "%s: %s, feature level %s", warp_ ? "WARP (software)" : "graphics card", adapter_name,
                  level == D3D_FEATURE_LEVEL_11_0 ? "11.0" : level == D3D_FEATURE_LEVEL_10_1 ? "10.1" : "10.0");
    name_ = text;
    return true;
}

bool D3D11Backend::make_objects(std::string& why) {
    bool ok = SUCCEEDED(device_->CreateVertexShader(g_vs_draw, sizeof g_vs_draw, nullptr, &vs_draw_)) &&
              SUCCEEDED(device_->CreateVertexShader(g_vs_quad, sizeof g_vs_quad, nullptr, &vs_quad_)) &&
              SUCCEEDED(device_->CreatePixelShader(g_ps_draw, sizeof g_ps_draw, nullptr, &ps_draw_)) &&
              SUCCEEDED(device_->CreatePixelShader(g_ps_copy, sizeof g_ps_copy, nullptr, &ps_copy_)) &&
              SUCCEEDED(device_->CreatePixelShader(g_ps_copy_key, sizeof g_ps_copy_key, nullptr, &ps_copy_key_)) &&
              SUCCEEDED(device_->CreatePixelShader(g_ps_copy_cut, sizeof g_ps_copy_cut, nullptr, &ps_copy_cut_)) &&
              SUCCEEDED(device_->CreatePixelShader(g_ps_depth, sizeof g_ps_depth, nullptr, &ps_depth_)) &&
              SUCCEEDED(device_->CreatePixelShader(g_ps_write_back, sizeof g_ps_write_back, nullptr, &ps_write_back_)) &&
              SUCCEEDED(device_->CreatePixelShader(g_ps_fill, sizeof g_ps_fill, nullptr, &ps_fill_)) &&
              SUCCEEDED(device_->CreatePixelShader(g_ps_fill_depth, sizeof g_ps_fill_depth, nullptr, &ps_fill_depth_)) &&
              SUCCEEDED(device_->CreatePixelShader(g_ps_read16, sizeof g_ps_read16, nullptr, &ps_read16_));
    const D3D11_INPUT_ELEMENT_DESC elements[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 1, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    ok = ok && SUCCEEDED(device_->CreateInputLayout(elements, 4, g_vs_draw, sizeof g_vs_draw, &layout_));
    D3D11_BUFFER_DESC b = {};
    b.Usage = D3D11_USAGE_DEFAULT;
    b.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    b.ByteWidth = (sizeof(DrawConstants) + 15) & ~15u;
    ok = ok && SUCCEEDED(device_->CreateBuffer(&b, nullptr, &draw_constants_));
    b.ByteWidth = (sizeof(QuadConstants) + 15) & ~15u;
    ok = ok && SUCCEEDED(device_->CreateBuffer(&b, nullptr, &quad_constants_));

    D3D11_BLEND_DESC bd = {};
    bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    ok = ok && SUCCEEDED(device_->CreateBlendState(&bd, &no_blend_));
    D3D11_DEPTH_STENCIL_DESC dd = {};
    dd.DepthFunc = D3D11_COMPARISON_ALWAYS;
    ok = ok && SUCCEEDED(device_->CreateDepthStencilState(&dd, &no_depth_));
    dd.DepthEnable = TRUE;
    dd.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    ok = ok && SUCCEEDED(device_->CreateDepthStencilState(&dd, &depth_always_));
    D3D11_RASTERIZER_DESC rd = {};
    rd.FillMode = D3D11_FILL_SOLID;
    rd.CullMode = D3D11_CULL_NONE;
    rd.DepthClipEnable = FALSE;
    rd.ScissorEnable = TRUE;
    ok = ok && SUCCEEDED(device_->CreateRasterizerState(&rd, &quad_raster_));
    point_ = sampler(1, 1, 3, 3);   // POINT, CLAMP
    linear_ = sampler(2, 2, 3, 3);  // LINEAR, CLAMP
    ok = ok && point_ && linear_;
    if (!ok) {
        why = "the shaders or states could not be made";
        return false;
    }
    return true;
}

bool D3D11Backend::make_image(GpuImage* image) {
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = image->w;
    d.Height = image->h;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.SampleDesc.Count = 1;
    d.Usage = D3D11_USAGE_DEFAULT;
    if (!image->is_depth) {
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &image->texture)) ||
            FAILED(device_->CreateShaderResourceView(image->texture, nullptr, &image->view)) ||
            FAILED(device_->CreateRenderTargetView(image->texture, nullptr, &image->target))) {
            release_image(image);
            patch::log("LocoFixDraw: a %dx%d picture could not be made on the graphics card", image->w, image->h);
            return false;
        }
        const float black[4] = {0, 0, 0, 1};
        context_->ClearRenderTargetView(image->target, black);
        return true;
    }
    d.Format = DXGI_FORMAT_R16_TYPELESS;
    d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    D3D11_DEPTH_STENCIL_VIEW_DESC dv = {};
    dv.Format = DXGI_FORMAT_D16_UNORM;
    dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    D3D11_SHADER_RESOURCE_VIEW_DESC sv = {};
    sv.Format = DXGI_FORMAT_R16_UNORM;
    sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sv.Texture2D.MipLevels = 1;
    if (FAILED(device_->CreateTexture2D(&d, nullptr, &image->texture)) ||
        FAILED(device_->CreateDepthStencilView(image->texture, &dv, &image->depth)) ||
        FAILED(device_->CreateShaderResourceView(image->texture, &sv, &image->view))) {
        release_image(image);
        patch::log("LocoFixDraw: a %dx%d z-buffer could not be made on the graphics card", image->w, image->h);
        return false;
    }
    context_->ClearDepthStencilView(image->depth, D3D11_CLEAR_DEPTH, 0.0f, 0);
    return true;
}

void D3D11Backend::release_image(GpuImage* image) {
    release(image->depth);
    release(image->target);
    release(image->view);
    release(image->texture);
}

GpuImage* D3D11Backend::make_colour(int w, int h) {
    auto* image = new GpuImage();
    image->w = w;
    image->h = h;
    if (!make_image(image)) {
        delete image;
        return nullptr;
    }
    images_.insert(image);
    return image;
}

GpuImage* D3D11Backend::make_depth(int w, int h) {
    auto* image = new GpuImage();
    image->w = w;
    image->h = h;
    image->is_depth = true;
    if (!make_image(image)) {
        delete image;
        return nullptr;
    }
    images_.insert(image);
    return image;
}

void D3D11Backend::free(GpuImage* image) {
    if (!image) return;
    images_.erase(image);
    release_image(image);
    delete image;
}

// A lost device (DXGI_ERROR_DEVICE_REMOVED / _RESET at a present, or the test's c40092): a new device - a card again,
// else WARP - and every image made again on it, black; the objects see the new generation and upload their copies in
// memory again before they next use one (draw_ddraw.cpp Surface::image). When no device can be made the old one is
// kept (its calls do nothing, nothing crashes) and the next present a second later tries again.
void D3D11Backend::recover(HRESULT reason) {
    if (next_try_ && static_cast<int>(GetTickCount() - next_try_) < 0) return;
    static int count = 0;
    if (++count <= 5)
        patch::log("LocoFixDraw: the graphics device was lost (%08lX) - making it again", static_cast<unsigned long>(reason));
    ID3D11Device* old_device = device_;
    ID3D11DeviceContext* old_context = context_;
    IDXGIFactory* old_factory = factory_;
    if (old_context) old_context->ClearState();
    release_objects();
    for (GpuImage* image : images_) release_image(image);
    device_ = nullptr;
    context_ = nullptr;
    factory_ = nullptr;
    std::string why;
    if (!make_device(force_warp_, why) || !make_objects(why)) {
        patch::log("LocoFixDraw: the device could not be made again (%s) - tried again in a second", why.c_str());
        release_objects();
        release(factory_);
        release(context_);
        release(device_);
        device_ = old_device;   // the lost one: its calls do nothing
        context_ = old_context;
        factory_ = old_factory;
        make_objects(why);
        for (GpuImage* image : images_) make_image(image);
        next_try_ = GetTickCount() + 1000;
        return;
    }
    if (old_context) old_context->Release();
    if (old_factory) old_factory->Release();
    if (old_device) old_device->Release();
    int lost = 0;
    for (GpuImage* image : images_)
        if (!make_image(image)) ++lost;
    next_try_ = 0;
    ++generation_;
    patch::log("LocoFixDraw: the device made again on %s (%d pictures made again%s)", name_.c_str(), static_cast<int>(images_.size()),
               lost ? ", some could not be" : "");
}

bool D3D11Backend::make_scratch(Scratch& s, int w, int h, DXGI_FORMAT format, D3D11_USAGE usage, UINT bind, UINT cpu) {
    if (s.texture && s.w >= w && s.h >= h) return true;
    release(s.view);
    release(s.texture);
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = (std::max)(w, s.w);
    d.Height = (std::max)(h, s.h);
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = format;
    d.SampleDesc.Count = 1;
    d.Usage = usage;
    d.BindFlags = bind;
    d.CPUAccessFlags = cpu;
    if (FAILED(device_->CreateTexture2D(&d, nullptr, &s.texture))) return false;
    if ((bind & D3D11_BIND_SHADER_RESOURCE) && FAILED(device_->CreateShaderResourceView(s.texture, nullptr, &s.view))) {
        release(s.texture);
        return false;
    }
    s.w = d.Width;
    s.h = d.Height;
    return true;
}

void D3D11Backend::upload(GpuImage* image, const RECT& r, const uint32_t* rgba, int pitch) {
    if (!image || !image->texture || r.right <= r.left || r.bottom <= r.top) return;
    const D3D11_BOX box = {static_cast<UINT>(r.left), static_cast<UINT>(r.top), 0, static_cast<UINT>(r.right),
                           static_cast<UINT>(r.bottom), 1};
    context_->UpdateSubresource(image->texture, 0, &box, rgba, pitch, 0);
}

void D3D11Backend::read(GpuImage* image, const RECT& r, uint32_t* rgba, int pitch) {
    if (!image || !image->texture || r.right <= r.left || r.bottom <= r.top) return;
    const uint64_t key = static_cast<uint64_t>(image->w) << 32 | static_cast<uint64_t>(image->h) << 1;
    Scratch& s = staging_[key];
    if (!make_scratch(s, image->w, image->h, DXGI_FORMAT_R8G8B8A8_UNORM, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ)) return;
    const D3D11_BOX box = {static_cast<UINT>(r.left), static_cast<UINT>(r.top), 0, static_cast<UINT>(r.right),
                           static_cast<UINT>(r.bottom), 1};
    context_->CopySubresourceRegion(s.texture, 0, r.left, r.top, 0, image->texture, 0, &box);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(context_->Map(s.texture, 0, D3D11_MAP_READ, 0, &m))) return;
    const int w = r.right - r.left;
    for (int y = r.top; y < r.bottom; ++y)
        std::memcpy(reinterpret_cast<uint8_t*>(rgba) + (y - r.top) * pitch,
                    static_cast<const uint8_t*>(m.pData) + y * m.RowPitch + r.left * 4, w * 4);
    context_->Unmap(s.texture, 0);
}

void D3D11Backend::read16(GpuImage* image, const RECT& r, uint16_t* pixels, int pitch, bool r565) {
    if (!image || r.right <= r.left || r.bottom <= r.top) return;
    const int w = r.right - r.left, h = r.bottom - r.top;
    if (!cut_ || cut_w_ < w || cut_h_ < h) {
        release(cut_view_);
        release(cut_);
        release(cut_staging_);
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = (std::max)(w, cut_w_);
        d.Height = (std::max)(h, cut_h_);
        d.MipLevels = 1;
        d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R16_UINT;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &cut_)) || FAILED(device_->CreateRenderTargetView(cut_, nullptr, &cut_view_)))
            return;
        d.Usage = D3D11_USAGE_STAGING;
        d.BindFlags = 0;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &cut_staging_))) return;
        cut_w_ = d.Width;
        cut_h_ = d.Height;
    }
    const float k[4] = {0, r565 ? 1.0f : 0.0f, 0, 0};
    const RECT dst = {0, 0, w, h};
    quad(cut_view_, nullptr, cut_w_, cut_h_, dst, image->view, 0, 0, r, ps_read16_, k, nullptr, false);
    context_->OMSetRenderTargets(0, nullptr, nullptr);
    const D3D11_BOX box = {0, 0, 0, static_cast<UINT>(w), static_cast<UINT>(h), 1};
    context_->CopySubresourceRegion(cut_staging_, 0, 0, 0, 0, cut_, 0, &box);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(context_->Map(cut_staging_, 0, D3D11_MAP_READ, 0, &m))) return;
    for (int y = 0; y < h; ++y)
        std::memcpy(reinterpret_cast<uint8_t*>(pixels) + y * pitch, static_cast<const uint8_t*>(m.pData) + y * m.RowPitch,
                    static_cast<size_t>(w) * 2);
    context_->Unmap(cut_staging_, 0);
}

void D3D11Backend::quad(ID3D11RenderTargetView* target, ID3D11DepthStencilView* depth, int target_w, int target_h,
                        const RECT& dst, ID3D11ShaderResourceView* source, int source_w, int source_h, const RECT& src,
                        ID3D11PixelShader* shader, const float key[4], ID3D11DepthStencilState* depth_state, bool linear) {
    QuadConstants c = {};
    c.dst[0] = dst.left * 2.0f / target_w - 1.0f;
    c.dst[1] = 1.0f - dst.top * 2.0f / target_h;
    c.dst[2] = dst.right * 2.0f / target_w - 1.0f;
    c.dst[3] = 1.0f - dst.bottom * 2.0f / target_h;
    if (source_w > 0 && source_h > 0) {
        c.src[0] = static_cast<float>(src.left) / source_w;
        c.src[1] = static_cast<float>(src.top) / source_h;
        c.src[2] = static_cast<float>(src.right) / source_w;
        c.src[3] = static_cast<float>(src.bottom) / source_h;
    } else {   // the write-back reads by pixel
        c.src[0] = static_cast<float>(src.left);
        c.src[1] = static_cast<float>(src.top);
        c.src[2] = static_cast<float>(src.right);
        c.src[3] = static_cast<float>(src.bottom);
    }
    if (key) std::memcpy(c.key, key, sizeof c.key);
    context_->UpdateSubresource(quad_constants_, 0, nullptr, &c, 0, 0);
    ID3D11ShaderResourceView* none[2] = {};
    context_->PSSetShaderResources(0, 2, none);
    context_->OMSetRenderTargets(target ? 1 : 0, target ? &target : nullptr, depth);
    D3D11_VIEWPORT v = {0, 0, static_cast<float>(target_w), static_cast<float>(target_h), 0, 1};
    context_->RSSetViewports(1, &v);
    const D3D11_RECT scissor = {dst.left, dst.top, dst.right, dst.bottom};
    context_->RSSetScissorRects(1, &scissor);
    context_->RSSetState(quad_raster_);
    context_->IASetInputLayout(nullptr);
    context_->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
    context_->VSSetShader(vs_quad_, nullptr, 0);
    context_->VSSetConstantBuffers(1, 1, &quad_constants_);
    context_->PSSetShader(shader, nullptr, 0);
    context_->PSSetConstantBuffers(1, 1, &quad_constants_);
    ID3D11SamplerState* s = linear ? linear_ : point_;
    context_->PSSetSamplers(1, 1, &s);
    if (source) context_->PSSetShaderResources(1, 1, &source);
    context_->OMSetBlendState(no_blend_, nullptr, 0xFFFFFFFF);
    context_->OMSetDepthStencilState(depth_state ? depth_state : no_depth_, 0);
    context_->Draw(4, 0);
    context_->PSSetShaderResources(1, 1, none);
    draw_constants_set_ = false;
}

void D3D11Backend::upload_depth(GpuImage* depth, const RECT& r, const uint16_t* values, int pitch) {
    if (!depth || !depth->depth || r.right <= r.left || r.bottom <= r.top) return;
    const int w = r.right - r.left, h = r.bottom - r.top;
    // The engine's depth goes up every frame (the ground's heights, "depth blits"). Written with UpdateSubresource into
    // a part of a texture the card was still reading, a graphics driver (Intel Iris Xe, 32.0.101.7088) kept a copy of
    // every such part in the game's memory and freed none of them while a zoom's view was drawn: 3 MB a frame, the 4 GB
    // full in 18 s, then no surface could be made (645). So the values go into a texture of their own, written whole
    // through Map(WRITE_DISCARD) - a fresh piece of memory each time, the driver's to recycle - at its top-left corner;
    // only when that cannot be made or mapped (little memory left) the frame goes the old way, said in the log.
    if (make_scratch(depth_dynamic_, w, h, DXGI_FORMAT_R16_UNORM, D3D11_USAGE_DYNAMIC, D3D11_BIND_SHADER_RESOURCE,
                     D3D11_CPU_ACCESS_WRITE)) {
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(context_->Map(depth_dynamic_.texture, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
            for (int y = 0; y < h; ++y)
                std::memcpy(static_cast<uint8_t*>(m.pData) + static_cast<size_t>(y) * m.RowPitch,
                            reinterpret_cast<const uint8_t*>(values) + static_cast<size_t>(y) * pitch, static_cast<size_t>(w) * 2);
            context_->Unmap(depth_dynamic_.texture, 0);
            const RECT from = {0, 0, w, h};
            quad(nullptr, depth->depth, depth->w, depth->h, r, depth_dynamic_.view, depth_dynamic_.w, depth_dynamic_.h, from,
                 ps_depth_, nullptr, depth_always_, false);
            return;
        }
    }
    if (depth_fallbacks_++ == 0)
        patch::log("LocoFixDraw: the depth's %dx%d texture could not be made or written - this frame's depth goes the old way", w, h);
    if (!make_scratch(upload_depth_, depth->w, depth->h, DXGI_FORMAT_R16_UNORM, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0))
        return;
    const D3D11_BOX box = {static_cast<UINT>(r.left), static_cast<UINT>(r.top), 0, static_cast<UINT>(r.right),
                           static_cast<UINT>(r.bottom), 1};
    context_->UpdateSubresource(upload_depth_.texture, 0, &box, values, pitch, 0);
    quad(nullptr, depth->depth, depth->w, depth->h, r, upload_depth_.view, upload_depth_.w, upload_depth_.h, r, ps_depth_, nullptr,
         depth_always_, false);
}

bool D3D11Backend::read_depth(GpuImage* depth, const RECT& r, uint16_t* values, int pitch) {
    if (!depth || !depth->texture) return false;
    const uint64_t key = static_cast<uint64_t>(depth->w) << 32 | static_cast<uint64_t>(depth->h) << 1 | 1;
    Scratch& s = staging_[key];
    if (s.texture && (s.w != depth->w || s.h != depth->h)) release(s.texture);
    if (!s.texture) {
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = depth->w;
        d.Height = depth->h;
        d.MipLevels = 1;
        d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R16_TYPELESS;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_STAGING;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        if (FAILED(device_->CreateTexture2D(&d, nullptr, &s.texture))) return false;
        s.w = depth->w;
        s.h = depth->h;
    }
    context_->CopyResource(s.texture, depth->texture);
    D3D11_MAPPED_SUBRESOURCE m;
    if (FAILED(context_->Map(s.texture, 0, D3D11_MAP_READ, 0, &m))) return false;
    for (int y = r.top; y < r.bottom; ++y)
        std::memcpy(reinterpret_cast<uint8_t*>(values) + (y - r.top) * pitch,
                    static_cast<const uint8_t*>(m.pData) + y * m.RowPitch + r.left * 2, (r.right - r.left) * 2);
    context_->Unmap(s.texture, 0);
    return true;
}

void D3D11Backend::fill(GpuImage* image, const RECT& r, uint32_t rgba) {
    if (!image || !image->target) return;
    const float c[4] = {(rgba & 255) / 255.0f, ((rgba >> 8) & 255) / 255.0f, ((rgba >> 16) & 255) / 255.0f, (rgba >> 24) / 255.0f};
    if (r.left <= 0 && r.top <= 0 && r.right >= image->w && r.bottom >= image->h) {
        context_->ClearRenderTargetView(image->target, c);
        return;
    }
    quad(image->target, nullptr, image->w, image->h, r, nullptr, 0, 0, r, ps_fill_, c, nullptr, false);
}

void D3D11Backend::fill_depth(GpuImage* depth, const RECT& r, float z) {
    if (!depth || !depth->depth) return;
    if (r.left <= 0 && r.top <= 0 && r.right >= depth->w && r.bottom >= depth->h) {
        context_->ClearDepthStencilView(depth->depth, D3D11_CLEAR_DEPTH, z, 0);
        return;
    }
    const float k[4] = {z, 0, 0, 0};
    quad(nullptr, depth->depth, depth->w, depth->h, r, nullptr, 0, 0, r, ps_fill_depth_, k, depth_always_, false);
}

void D3D11Backend::copy(GpuImage* dst, const RECT& d, GpuImage* src, const RECT& s, CopyMode mode, uint32_t key, bool r565,
                        bool linear) {
    if (!dst || !src || !dst->target || !src->texture) return;
    // a whole same-sized plain copy between two images is one copy of the card
    if (mode == CopyMode::Plain && d.right - d.left == s.right - s.left && d.bottom - d.top == s.bottom - s.top && dst != src) {
        const D3D11_BOX box = {static_cast<UINT>(s.left), static_cast<UINT>(s.top), 0, static_cast<UINT>(s.right),
                               static_cast<UINT>(s.bottom), 1};
        context_->CopySubresourceRegion(dst->texture, 0, d.left, d.top, 0, src->texture, 0, &box);
        return;
    }
    const float k[4] = {static_cast<float>(key), r565 ? 1.0f : 0.0f, 0, 0};
    ID3D11PixelShader* shader = mode == CopyMode::Key ? ps_copy_key_ : mode == CopyMode::Cut ? ps_copy_cut_ : ps_copy_;
    if (dst == src) {   // overlapping: through a copy of its own
        GpuImage* temp = make_colour(src->w, src->h);
        if (!temp) return;
        context_->CopyResource(temp->texture, src->texture);
        quad(dst->target, nullptr, dst->w, dst->h, d, temp->view, temp->w, temp->h, s, shader, k, nullptr, linear);
        free(temp);
        return;
    }
    quad(dst->target, nullptr, dst->w, dst->h, d, src->view, src->w, src->h, s, shader, k, nullptr, linear);
}

void D3D11Backend::write_back(GpuImage* image, const RECT& r, const uint16_t* pixels, bool r565) {
    if (!image || !image->target) return;
    const int w = r.right - r.left, h = r.bottom - r.top;
    if (w <= 0 || h <= 0) return;
    if (!make_scratch(pixels_, w, h, DXGI_FORMAT_R16_UINT, D3D11_USAGE_DEFAULT, D3D11_BIND_SHADER_RESOURCE, 0)) return;
    if (!before_ || before_->w < w || before_->h < h) {
        free(before_);
        before_ = make_colour((std::max)(w, before_ ? before_->w : 0), (std::max)(h, before_ ? before_->h : 0));
        if (!before_) return;
    }
    if (!before_->texture) return;
    const D3D11_BOX box = {0, 0, 0, static_cast<UINT>(w), static_cast<UINT>(h), 1};
    context_->UpdateSubresource(pixels_.texture, 0, &box, pixels, w * 2, 0);
    const D3D11_BOX from = {static_cast<UINT>(r.left), static_cast<UINT>(r.top), 0, static_cast<UINT>(r.right), static_cast<UINT>(r.bottom), 1};
    context_->CopySubresourceRegion(before_->texture, 0, 0, 0, 0, image->texture, 0, &from);
    const float k[4] = {0, r565 ? 1.0f : 0.0f, static_cast<float>(w), static_cast<float>(h)};
    const RECT src = {0, 0, w, h};
    ID3D11ShaderResourceView* views[2] = {pixels_.view, before_->view};
    context_->PSSetShaderResources(2, 2, views);
    quad(image->target, nullptr, image->w, image->h, r, nullptr, 0, 0, src, ps_write_back_, k, nullptr, false);
    ID3D11ShaderResourceView* none[2] = {};
    context_->PSSetShaderResources(2, 2, none);
}
ID3D11BlendState* D3D11Backend::blend_state(const Pipeline& p) {
    if (!p.blend) return no_blend_;
    const uint32_t key = p.src_blend | p.dest_blend << 8;
    auto it = blends_.find(key);
    if (it != blends_.end()) return it->second;
    D3D11_BLEND_DESC d = {};
    auto& t = d.RenderTarget[0];
    t.BlendEnable = TRUE;
    t.SrcBlend = blend_of(p.src_blend);
    t.DestBlend = blend_of(p.dest_blend);
    t.BlendOp = D3D11_BLEND_OP_ADD;
    t.SrcBlendAlpha = alpha_blend_of(p.src_blend);
    t.DestBlendAlpha = alpha_blend_of(p.dest_blend);
    t.BlendOpAlpha = D3D11_BLEND_OP_ADD;
    t.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
    ID3D11BlendState* s = nullptr;
    device_->CreateBlendState(&d, &s);
    blends_[key] = s;
    return s;
}

ID3D11DepthStencilState* D3D11Backend::depth_state(const Pipeline& p) {
    const uint32_t key = (p.z_enable ? 1u : 0u) | (p.z_write ? 2u : 0u) | p.z_func << 2;
    auto it = depths_.find(key);
    if (it != depths_.end()) return it->second;
    D3D11_DEPTH_STENCIL_DESC d = {};
    // Direct3D 7 writes no z with the test off (ZENABLE 0), whatever ZWRITEENABLE says
    d.DepthEnable = p.z_enable ? TRUE : FALSE;
    d.DepthWriteMask = p.z_enable && p.z_write ? D3D11_DEPTH_WRITE_MASK_ALL : D3D11_DEPTH_WRITE_MASK_ZERO;
    d.DepthFunc = compare_of(p.z_func);
    ID3D11DepthStencilState* s = nullptr;
    device_->CreateDepthStencilState(&d, &s);
    depths_[key] = s;
    return s;
}

ID3D11RasterizerState* D3D11Backend::raster_state(uint8_t cull) {
    auto it = rasters_.find(cull);
    if (it != rasters_.end()) return it->second;
    D3D11_RASTERIZER_DESC d = {};
    d.FillMode = D3D11_FILL_SOLID;
    // D3DCULL_CW (2) leaves out the faces drawn clockwise on the screen, D3DCULL_CCW (3) the others; Direct3D 11 takes a
    // face clockwise on the render target as the front
    d.CullMode = cull == 2 ? D3D11_CULL_FRONT : cull == 3 ? D3D11_CULL_BACK : D3D11_CULL_NONE;
    d.DepthClipEnable = FALSE;
    d.ScissorEnable = TRUE;
    ID3D11RasterizerState* s = nullptr;
    device_->CreateRasterizerState(&d, &s);
    rasters_[cull] = s;
    return s;
}

ID3D11SamplerState* D3D11Backend::sampler(uint8_t mag, uint8_t min, uint8_t u, uint8_t v) {
    const uint32_t key = mag | min << 8 | u << 16 | v << 24;
    auto it = samplers_.find(key);
    if (it != samplers_.end()) return it->second;
    D3D11_SAMPLER_DESC d = {};
    const bool lin_mag = mag == 2, lin_min = min == 2;   // D3DTFG_LINEAR / D3DTFN_LINEAR
    d.Filter = lin_mag && lin_min ? D3D11_FILTER_MIN_MAG_MIP_LINEAR
             : lin_mag ? D3D11_FILTER_MIN_POINT_MAG_LINEAR_MIP_POINT
             : lin_min ? D3D11_FILTER_MIN_LINEAR_MAG_MIP_POINT : D3D11_FILTER_MIN_MAG_MIP_POINT;
    auto address = [](uint8_t a) {
        return a == 2 ? D3D11_TEXTURE_ADDRESS_MIRROR : a == 3 ? D3D11_TEXTURE_ADDRESS_CLAMP : a == 4 ? D3D11_TEXTURE_ADDRESS_BORDER
                                                                                               : D3D11_TEXTURE_ADDRESS_WRAP;
    };
    d.AddressU = address(u);
    d.AddressV = address(v);
    d.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    d.ComparisonFunc = D3D11_COMPARISON_NEVER;
    d.MaxLOD = D3D11_FLOAT32_MAX;
    ID3D11SamplerState* s = nullptr;
    device_->CreateSamplerState(&d, &s);
    samplers_[key] = s;
    return s;
}

void D3D11Backend::draw(GpuImage* target, GpuImage* depth, const RECT& viewport, const Pipeline& p, GpuImage* texture,
                        Topology topology, const Vertex* vertices, int count) {
    if (!target || !target->target || count <= 0) return;
    // the vertices into a buffer of their own, appended until it is full
    const UINT bytes = static_cast<UINT>(count) * sizeof(Vertex);
    if (bytes > vertex_capacity_) {
        release(vertices_);
        D3D11_BUFFER_DESC b = {};
        b.ByteWidth = (std::max)(bytes, 256u * 1024u);
        b.Usage = D3D11_USAGE_DYNAMIC;
        b.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        b.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        if (FAILED(device_->CreateBuffer(&b, nullptr, &vertices_))) {
            vertex_capacity_ = 0;
            return;
        }
        vertex_capacity_ = b.ByteWidth;
        vertex_used_ = vertex_capacity_;   // the first map discards
    }
    D3D11_MAPPED_SUBRESOURCE m;
    const bool fits = vertex_used_ + bytes <= vertex_capacity_;
    if (FAILED(context_->Map(vertices_, 0, fits ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD, 0, &m))) return;
    if (!fits) vertex_used_ = 0;
    std::memcpy(static_cast<uint8_t*>(m.pData) + vertex_used_, vertices, bytes);
    context_->Unmap(vertices_, 0);
    const UINT offset = vertex_used_, stride = sizeof(Vertex);
    vertex_used_ += bytes;

    DrawConstants c = {};
    c.scale[0] = 2.0f / target->w;
    c.scale[1] = -2.0f / target->h;
    c.texture = p.texture && texture ? 1.0f : 0.0f;
    c.specular = p.specular ? 1.0f : 0.0f;
    for (int s = 0; s < 4; ++s)
        for (int i = 0; i < 3; ++i) {
            c.colour_op[s][i] = p.colour_op[s][i];
            c.alpha_op[s][i] = p.alpha_op[s][i];
        }
    colour_floats(p.factor, c.factor);
    colour_floats(p.fog_colour, c.fog_colour);
    c.fog_colour[3] = p.fog ? 1.0f : 0.0f;
    c.alpha_test[0] = p.alpha_test;
    c.alpha_test[1] = p.alpha_func;
    c.alpha_test[2] = p.alpha_ref;
    if (!draw_constants_set_ || std::memcmp(&c, &last_draw_, sizeof c) != 0) {
        context_->UpdateSubresource(draw_constants_, 0, nullptr, &c, 0, 0);
        last_draw_ = c;
        draw_constants_set_ = true;
    }

    ID3D11DepthStencilView* dsv = depth ? depth->depth : nullptr;
    context_->OMSetRenderTargets(1, &target->target, dsv);
    D3D11_VIEWPORT v = {0, 0, static_cast<float>(target->w), static_cast<float>(target->h), 0, 1};
    context_->RSSetViewports(1, &v);
    const D3D11_RECT scissor = {viewport.left, viewport.top, viewport.right, viewport.bottom};
    context_->RSSetScissorRects(1, &scissor);
    context_->RSSetState(raster_state(p.cull));
    context_->IASetInputLayout(layout_);
    static const D3D11_PRIMITIVE_TOPOLOGY TOPOLOGY[] = {D3D11_PRIMITIVE_TOPOLOGY_POINTLIST, D3D11_PRIMITIVE_TOPOLOGY_LINELIST,
                                                        D3D11_PRIMITIVE_TOPOLOGY_LINESTRIP, D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST,
                                                        D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP};
    context_->IASetPrimitiveTopology(TOPOLOGY[static_cast<int>(topology)]);
    context_->IASetVertexBuffers(0, 1, &vertices_, &stride, &offset);
    context_->VSSetShader(vs_draw_, nullptr, 0);
    context_->VSSetConstantBuffers(0, 1, &draw_constants_);
    context_->PSSetShader(ps_draw_, nullptr, 0);
    context_->PSSetConstantBuffers(0, 1, &draw_constants_);
    ID3D11ShaderResourceView* view = c.texture > 0.5f ? texture->view : nullptr;
    context_->PSSetShaderResources(0, 1, &view);
    ID3D11SamplerState* s = sampler(p.mag_filter, p.min_filter, p.address_u, p.address_v);
    context_->PSSetSamplers(0, 1, &s);
    context_->OMSetBlendState(blend_state(p), nullptr, 0xFFFFFFFF);
    context_->OMSetDepthStencilState(depth_state(p), 0);
    context_->Draw(static_cast<UINT>(count), 0);
}

bool D3D11Backend::swap_chain_for(HWND window) {
    RECT client;
    if (!GetClientRect(window, &client)) return false;
    const int w = (std::max)(1L, client.right - client.left), h = (std::max)(1L, client.bottom - client.top);
    if (swap_ && swap_window_ == window) {
        if (w == swap_w_ && h == swap_h_) return true;
        release(swap_target_);
        if (FAILED(swap_->ResizeBuffers(1, w, h, DXGI_FORMAT_R8G8B8A8_UNORM, 0))) {
            release(swap_);
        }
    }
    if (!swap_ || swap_window_ != window) {
        release(swap_target_);
        release(swap_);
        DXGI_SWAP_CHAIN_DESC d = {};
        d.BufferDesc.Width = w;
        d.BufferDesc.Height = h;
        d.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.SampleDesc.Count = 1;
        d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        d.BufferCount = 1;
        d.OutputWindow = window;
        d.Windowed = TRUE;
        d.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
        const HRESULT hr = factory_->CreateSwapChain(device_, &d, &swap_);
        if (FAILED(hr)) {
            patch::log("LocoFixDraw: no swap chain on the window (%08lX)", static_cast<unsigned long>(hr));
            return false;
        }
        factory_->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
        swap_window_ = window;
    }
    ID3D11Texture2D* back = nullptr;
    if (FAILED(swap_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)))) return false;
    const HRESULT hr = device_->CreateRenderTargetView(back, nullptr, &swap_target_);
    back->Release();
    if (FAILED(hr)) return false;
    swap_w_ = w;
    swap_h_ = h;
    return true;
}

bool D3D11Backend::present(HWND window, GpuImage* image, const RECT& src, const RECT& dst, bool linear) {
    if (next_try_) {   // a device that could not be made again: try again now and then
        recover(DXGI_ERROR_DEVICE_REMOVED);
        return false;
    }
    if (!image) return false;
    if (!swap_chain_for(window)) {
        const HRESULT reason = device_->GetDeviceRemovedReason();
        if (reason != S_OK) recover(reason);
        return false;
    }
    const float black[4] = {0, 0, 0, 1};
    if (dst.left > 0 || dst.top > 0 || dst.right < swap_w_ || dst.bottom < swap_h_) context_->ClearRenderTargetView(swap_target_, black);
    quad(swap_target_, nullptr, swap_w_, swap_h_, dst, image->view, image->w, image->h, src, ps_copy_, nullptr, nullptr, linear);
    context_->OMSetRenderTargets(0, nullptr, nullptr);
    if (capture_) {   // test mode: the window's picture as it goes to the screen (the buffer is undefined after Present)
        capture_ = false;
        ID3D11Texture2D* back = nullptr;
        if (SUCCEEDED(swap_->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(&back)))) {
            Scratch s;
            if (make_scratch(s, swap_w_, swap_h_, DXGI_FORMAT_R8G8B8A8_UNORM, D3D11_USAGE_STAGING, 0, D3D11_CPU_ACCESS_READ)) {
                const D3D11_BOX box = {0, 0, 0, static_cast<UINT>(swap_w_), static_cast<UINT>(swap_h_), 1};
                context_->CopySubresourceRegion(s.texture, 0, 0, 0, 0, back, 0, &box);
                D3D11_MAPPED_SUBRESOURCE m;
                if (SUCCEEDED(context_->Map(s.texture, 0, D3D11_MAP_READ, 0, &m))) {
                    captured_.resize(static_cast<size_t>(swap_w_) * swap_h_);
                    for (int y = 0; y < swap_h_; ++y)
                        std::memcpy(&captured_[static_cast<size_t>(y) * swap_w_], static_cast<const uint8_t*>(m.pData) + y * m.RowPitch,
                                    static_cast<size_t>(swap_w_) * 4);
                    captured_w_ = swap_w_;
                    captured_h_ = swap_h_;
                    context_->Unmap(s.texture, 0);
                }
                release(s.texture);
            }
            back->Release();
        }
    }
    HRESULT hr = swap_->Present(0, 0);
    if (simulate_lost_) {
        simulate_lost_ = false;
        hr = DXGI_ERROR_DEVICE_REMOVED;
        patch::log("LocoFixDraw: the device taken as lost (test)");
    }
    if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET) {
        const HRESULT reason = device_->GetDeviceRemovedReason();
        recover(reason != S_OK ? reason : hr);
        return false;
    }
    return SUCCEEDED(hr);
}

}  // namespace

Backend* make_d3d11_backend(bool force_warp, std::string& why) {
    auto* b = new D3D11Backend();
    if (!b->start(force_warp, why)) {
        delete b;
        return nullptr;
    }
    return b;
}

}  // namespace drawl
