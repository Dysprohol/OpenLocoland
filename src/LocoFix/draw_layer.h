// LocoFixDraw: our own DirectDraw 7 and Direct3D 7 objects (draw_layer.cpp, draw_ddraw.cpp, draw_device.cpp), handed to the
// engine in place of the system's (or dgVoodoo's) when the launcher's Graphics choice is "LocoFixDraw (test)".
// Written for the part of the two APIs the engine and LocoFix use (the census of draw_census.cpp); every other
// method answers DDERR_UNSUPPORTED and writes one line to LocoFix.log the first time.
#pragma once
#include "draw_backend.h"

#include <ddraw.h>
#include <d3d.h>

#include <cstdint>
#include <string>
#include <vector>

namespace drawl {

// The layer's entry points for the gateway of the exe's two DDRAW imports (draw_gateway.cpp): the device (false when
// none can be made, not even WARP; `why` says what failed), DirectDrawCreateEx and DirectDrawEnumerateExA.
bool start_backend(std::string* why);
HRESULT create(GUID* guid, LPVOID* out, REFIID iid, IUnknown* outer);
HRESULT enumerate(LPDDENUMCALLBACKEXA callback, LPVOID context, DWORD flags);

Backend* backend();                  // the device, made with the first DirectDraw object
void unsupported(const char* name);  // one line in LocoFix.log, the first time a method we do not do is called
void note_presented(GpuImage* image, const RECT& rect);
void note_depth(GpuImage* depth);
// Full screen (draw_window.cpp): the window over its monitor with the mouse mapped to the mode, and where the mode's
// picture goes in a client area of cw x ch.
void full_screen_window(HWND window, int mode_w, int mode_h);
RECT full_screen_picture(int cw, int ch);

class DirectDraw;
class Clipper;
class Palette;

// The pixel formats a surface can have.
enum class Format : uint8_t { R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4, P8, D16, X8R8G8B8, A8R8G8B8, Unknown };
Format format_of(const DDPIXELFORMAT& p);
void pixel_format(Format f, DDPIXELFORMAT& p);
int bytes_of(Format f);

// A 16-bit colour (or a 32-bit one) of `format` as 0xAABBGGRR, its channels widened by repeating the top bits.
uint32_t widen(Format format, uint32_t value);
// The other way: an 0xAABBGGRR colour cut to `format`'s bits.
uint32_t cut(Format format, uint32_t rgba);

class Surface final : public IDirectDrawSurface7 {
public:
    Surface(DirectDraw* dd, const DDSURFACEDESC2& desc, Format format);
    ~Surface();

    // IUnknown
    STDMETHOD(QueryInterface)(REFIID iid, void** out) override;
    STDMETHOD_(ULONG, AddRef)() override;
    STDMETHOD_(ULONG, Release)() override;
    // IDirectDrawSurface7
    STDMETHOD(AddAttachedSurface)(LPDIRECTDRAWSURFACE7) override;
    STDMETHOD(AddOverlayDirtyRect)(LPRECT) override;
    STDMETHOD(Blt)(LPRECT, LPDIRECTDRAWSURFACE7, LPRECT, DWORD, LPDDBLTFX) override;
    STDMETHOD(BltBatch)(LPDDBLTBATCH, DWORD, DWORD) override;
    STDMETHOD(BltFast)(DWORD, DWORD, LPDIRECTDRAWSURFACE7, LPRECT, DWORD) override;
    STDMETHOD(DeleteAttachedSurface)(DWORD, LPDIRECTDRAWSURFACE7) override;
    STDMETHOD(EnumAttachedSurfaces)(LPVOID, LPDDENUMSURFACESCALLBACK7) override;
    STDMETHOD(EnumOverlayZOrders)(DWORD, LPVOID, LPDDENUMSURFACESCALLBACK7) override;
    STDMETHOD(Flip)(LPDIRECTDRAWSURFACE7, DWORD) override;
    STDMETHOD(GetAttachedSurface)(LPDDSCAPS2, LPDIRECTDRAWSURFACE7*) override;
    STDMETHOD(GetBltStatus)(DWORD) override;
    STDMETHOD(GetCaps)(LPDDSCAPS2) override;
    STDMETHOD(GetClipper)(LPDIRECTDRAWCLIPPER*) override;
    STDMETHOD(GetColorKey)(DWORD, LPDDCOLORKEY) override;
    STDMETHOD(GetDC)(HDC*) override;
    STDMETHOD(GetFlipStatus)(DWORD) override;
    STDMETHOD(GetOverlayPosition)(LPLONG, LPLONG) override;
    STDMETHOD(GetPalette)(LPDIRECTDRAWPALETTE*) override;
    STDMETHOD(GetPixelFormat)(LPDDPIXELFORMAT) override;
    STDMETHOD(GetSurfaceDesc)(LPDDSURFACEDESC2) override;
    STDMETHOD(Initialize)(LPDIRECTDRAW, LPDDSURFACEDESC2) override;
    STDMETHOD(IsLost)() override;
    STDMETHOD(Lock)(LPRECT, LPDDSURFACEDESC2, DWORD, HANDLE) override;
    STDMETHOD(ReleaseDC)(HDC) override;
    STDMETHOD(Restore)() override;
    STDMETHOD(SetClipper)(LPDIRECTDRAWCLIPPER) override;
    STDMETHOD(SetColorKey)(DWORD, LPDDCOLORKEY) override;
    STDMETHOD(SetOverlayPosition)(LONG, LONG) override;
    STDMETHOD(SetPalette)(LPDIRECTDRAWPALETTE) override;
    STDMETHOD(Unlock)(LPRECT) override;
    STDMETHOD(UpdateOverlay)(LPRECT, LPDIRECTDRAWSURFACE7, LPRECT, DWORD, LPDDOVERLAYFX) override;
    STDMETHOD(UpdateOverlayDisplay)(DWORD) override;
    STDMETHOD(UpdateOverlayZOrder)(DWORD, LPDIRECTDRAWSURFACE7) override;
    STDMETHOD(GetDDInterface)(LPVOID*) override;
    STDMETHOD(PageLock)(DWORD) override;
    STDMETHOD(PageUnlock)(DWORD) override;
    STDMETHOD(SetSurfaceDesc)(LPDDSURFACEDESC2, DWORD) override;
    STDMETHOD(SetPrivateData)(REFGUID, LPVOID, DWORD, DWORD) override;
    STDMETHOD(GetPrivateData)(REFGUID, LPVOID, LPDWORD) override;
    STDMETHOD(FreePrivateData)(REFGUID) override;
    STDMETHOD(GetUniquenessValue)(LPDWORD) override;
    STDMETHOD(ChangeUniquenessValue)() override;
    STDMETHOD(SetPriority)(DWORD) override;
    STDMETHOD(GetPriority)(LPDWORD) override;
    STDMETHOD(SetLOD)(DWORD) override;
    STDMETHOD(GetLOD)(LPDWORD) override;

    // ---- ours ----
    bool primary() const { return (desc_.ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE) != 0; }
    bool z_buffer() const { return (desc_.ddsCaps.dwCaps & DDSCAPS_ZBUFFER) != 0; }
    bool texture() const { return (desc_.ddsCaps.dwCaps & DDSCAPS_TEXTURE) != 0; }
    // its picture lives on the graphics card (a render target, a video-memory z-buffer, the flip chain): the copy in
    // memory is only the picture cut to the surface's format, read when it is locked
    bool on_card() const { return on_card_; }
    int width() const { return static_cast<int>(desc_.dwWidth); }
    int height() const { return static_cast<int>(desc_.dwHeight); }
    Format format() const { return format_; }
    Surface* attached_z() const { return z_; }
    Surface* back_buffer() const { return back_; }

    // The picture on the card, up to date (made and uploaded when needed); nullptr when the card has none.
    GpuImage* image();
    // The copy in memory up to date (read back from the card when it drew since).
    void read_back(const RECT& rect);
    // The picture on the card for a copy of `part` of it into a surface on the card: only that part is made current
    // when the copy in memory is the newer one.
    GpuImage* image_part(const RECT& part);
    // The card drew into it (or copied, or filled): the copy in memory is no longer the picture.
    void card_wrote() {
        cpu_valid_ = false;
        gpu_valid_ = true;
    }
    // The CPU wrote into the copy in memory (a lock, a copy or fill in memory): the card's copy is made again before it
    // is used next - only ect of it, when the rest was up to date.
    void memory_wrote() {
        cpu_valid_ = true;
        gpu_valid_ = false;
    }
    void memory_wrote(const RECT& rect) {
        cpu_valid_ = true;
        if (gpu_valid_) UnionRect(&dirty_, &dirty_, &rect);
    }
    uint8_t* bits() { return bits_.data(); }
    int pitch() const { return pitch_; }
    void palette_changed() { gpu_valid_ = false; }   // a P8 surface's colours come from its palette

    // A flip chain: `back` follows this primary.
    void attach_back(Surface* back) { back_ = back; }
    void set_flip_owner(Surface* front) { front_ = front; }

private:
    bool rect_of(const RECT* in, RECT& out) const;
    HRESULT fill(const RECT& r, const DDBLTFX& fx, DWORD flags);
    HRESULT copy_from(const RECT& dst, Surface* src, const RECT& src_rect, DWORD flags, const DDBLTFX* fx);
    void copy_in_memory(const RECT& dst, Surface* src, const RECT& src_rect, bool keyed, uint32_t key);
    void upload(const RECT& rect);
    HRESULT present(const RECT* dst, Surface* src, const RECT* src_rect);
    // The device was made again since this surface last looked (draw_backend.h generation): its picture on the card is
    // black, so the copy in memory is the picture and goes to the card before its next use.
    void check_device();

    ULONG refs_ = 1;
    DirectDraw* dd_;
    DDSURFACEDESC2 desc_;
    Format format_;
    bool on_card_ = false;
    std::vector<uint8_t> bits_;
    int pitch_ = 0;
    GpuImage* gpu_ = nullptr;
    unsigned generation_ = 0;   // the device's generation gpu_'s picture belongs to
    bool cpu_valid_ = true, gpu_valid_ = false;
    RECT dirty_ = {};   // the part of the copy in memory the card's copy lacks (when gpu_valid_)
    Surface* z_ = nullptr;       // AddAttachedSurface
    Surface* back_ = nullptr;    // the back buffer of a flip chain (owned)
    Surface* front_ = nullptr;   // a back buffer's primary
    Clipper* clipper_ = nullptr;
    Palette* palette_ = nullptr;
    uint32_t palette_version_ = 0;   // the palette's version the card's copy was made with
    DDCOLORKEY src_key_ = {};
    bool has_src_key_ = false;
    DWORD uniqueness_ = 1;
    // a lock
    int locks_ = 0;
    RECT lock_rect_ = {};
    DWORD lock_flags_ = 0;
    // GetDC
    HDC dc_ = nullptr;
    HBITMAP dib_ = nullptr;
    HGDIOBJ old_bitmap_ = nullptr;
    void* dib_bits_ = nullptr;
};

class Clipper final : public IDirectDrawClipper {
public:
    STDMETHOD(QueryInterface)(REFIID iid, void** out) override;
    STDMETHOD_(ULONG, AddRef)() override { return ++refs_; }
    STDMETHOD_(ULONG, Release)() override;
    STDMETHOD(GetClipList)(LPRECT, LPRGNDATA, LPDWORD) override;
    STDMETHOD(GetHWnd)(HWND*) override;
    STDMETHOD(Initialize)(LPDIRECTDRAW, DWORD) override { return DDERR_ALREADYINITIALIZED; }
    STDMETHOD(IsClipListChanged)(BOOL* changed) override {
        if (changed) *changed = FALSE;
        return DD_OK;
    }
    STDMETHOD(SetClipList)(LPRGNDATA, DWORD) override;
    STDMETHOD(SetHWnd)(DWORD, HWND window) override {
        window_ = window;
        return DD_OK;
    }
    // The rectangles to draw into: the list given, or the window's client area (screen coordinates); none = all.
    std::vector<RECT> rects() const;
    HWND window() const { return window_; }

private:
    ULONG refs_ = 1;
    HWND window_ = nullptr;
    std::vector<RECT> list_;
    bool has_list_ = false;
};

class Palette final : public IDirectDrawPalette {
public:
    Palette(DWORD flags, const PALETTEENTRY* entries);
    STDMETHOD(QueryInterface)(REFIID iid, void** out) override;
    STDMETHOD_(ULONG, AddRef)() override { return ++refs_; }
    STDMETHOD_(ULONG, Release)() override;
    STDMETHOD(GetCaps)(LPDWORD caps) override {
        if (caps) *caps = flags_;
        return DD_OK;
    }
    STDMETHOD(GetEntries)(DWORD, DWORD, DWORD, LPPALETTEENTRY) override;
    STDMETHOD(Initialize)(LPDIRECTDRAW, DWORD, LPPALETTEENTRY) override { return DDERR_ALREADYINITIALIZED; }
    STDMETHOD(SetEntries)(DWORD, DWORD, DWORD, LPPALETTEENTRY) override;
    uint32_t colour(int index) const { return rgba_[index & 255]; }   // 0xAABBGGRR
    uint32_t version() const { return version_; }

private:
    ULONG refs_ = 1;
    DWORD flags_;
    PALETTEENTRY entries_[256] = {};
    uint32_t rgba_[256] = {};
    uint32_t version_ = 1;
};

class DirectDraw final : public IDirectDraw7 {
public:
    DirectDraw();
    ~DirectDraw();
    STDMETHOD(QueryInterface)(REFIID iid, void** out) override;
    STDMETHOD_(ULONG, AddRef)() override { return ++refs_; }
    STDMETHOD_(ULONG, Release)() override;
    STDMETHOD(Compact)() override { return DD_OK; }
    STDMETHOD(CreateClipper)(DWORD, LPDIRECTDRAWCLIPPER*, IUnknown*) override;
    STDMETHOD(CreatePalette)(DWORD, LPPALETTEENTRY, LPDIRECTDRAWPALETTE*, IUnknown*) override;
    STDMETHOD(CreateSurface)(LPDDSURFACEDESC2, LPDIRECTDRAWSURFACE7*, IUnknown*) override;
    STDMETHOD(DuplicateSurface)(LPDIRECTDRAWSURFACE7, LPDIRECTDRAWSURFACE7*) override;
    STDMETHOD(EnumDisplayModes)(DWORD, LPDDSURFACEDESC2, LPVOID, LPDDENUMMODESCALLBACK2) override;
    STDMETHOD(EnumSurfaces)(DWORD, LPDDSURFACEDESC2, LPVOID, LPDDENUMSURFACESCALLBACK7) override;
    STDMETHOD(FlipToGDISurface)() override { return DD_OK; }
    STDMETHOD(GetCaps)(LPDDCAPS, LPDDCAPS) override;
    STDMETHOD(GetDisplayMode)(LPDDSURFACEDESC2) override;
    STDMETHOD(GetFourCCCodes)(LPDWORD, LPDWORD) override;
    STDMETHOD(GetGDISurface)(LPDIRECTDRAWSURFACE7*) override;
    STDMETHOD(GetMonitorFrequency)(LPDWORD) override;
    STDMETHOD(GetScanLine)(LPDWORD) override;
    STDMETHOD(GetVerticalBlankStatus)(LPBOOL) override;
    STDMETHOD(Initialize)(GUID*) override { return DDERR_ALREADYINITIALIZED; }
    STDMETHOD(RestoreDisplayMode)() override;
    STDMETHOD(SetCooperativeLevel)(HWND, DWORD) override;
    STDMETHOD(SetDisplayMode)(DWORD, DWORD, DWORD, DWORD, DWORD) override;
    STDMETHOD(WaitForVerticalBlank)(DWORD, HANDLE) override { return DD_OK; }
    STDMETHOD(GetAvailableVidMem)(LPDDSCAPS2, LPDWORD, LPDWORD) override;
    STDMETHOD(GetSurfaceFromDC)(HDC, LPDIRECTDRAWSURFACE7*) override;
    STDMETHOD(RestoreAllSurfaces)() override { return DD_OK; }
    STDMETHOD(TestCooperativeLevel)() override { return DD_OK; }
    STDMETHOD(GetDeviceIdentifier)(LPDDDEVICEIDENTIFIER2, DWORD) override;
    STDMETHOD(StartModeTest)(LPSIZE, DWORD, DWORD) override;
    STDMETHOD(EvaluateMode)(DWORD, DWORD*) override;

    HWND window() const { return window_; }
    DWORD cooperation() const { return cooperation_; }
    bool full_screen() const { return (cooperation_ & DDSCL_FULLSCREEN) != 0; }    int mode_w() const { return mode_w_; }
    int mode_h() const { return mode_h_; }
    // The desktop as the game is told of it: the monitor's size, 16-bit.
    void desktop(int& w, int& h) const;

private:
    ULONG refs_ = 1;
    HWND window_ = nullptr;
    DWORD cooperation_ = 0;
    int mode_w_ = 0, mode_h_ = 0, mode_bpp_ = 16;
    IDirect3D7* d3d_ = nullptr;   // the Direct3D object of this DirectDraw (draw_device.cpp)
    class DirectDraw1* old_ = nullptr;   // the IDirectDraw of QueryInterface(IID_IDirectDraw), made at the first ask
};

// The first DirectDraw interface (IDirectDraw), which the exe asks the DirectDraw object for once at start
// (Graphics_InitDirectDraw 0x414749, kept at 0x4a9d7c) and whose only user is the VID converter's DXT compression
// (VidConverter_MakeSurface 0x42a3c0, reached only with the converter's flag 0x800, which no caller sets: the only call
// of VidConverter_SaveVid, World_LoadVid's, gives it 0) - so it is never used in the game. Given so that the engine has
// what it asks for; the calls that make sense on it go to the DirectDraw 7 object it came from, surfaces are refused
// (DDERR_UNSUPPORTED, one line in LocoFix.log).
class DirectDraw1 final : public IDirectDraw {
public:
    explicit DirectDraw1(DirectDraw* parent) : parent_(parent) {}
    void detach() { parent_ = nullptr; }
    STDMETHOD(QueryInterface)(REFIID iid, void** out) override;
    STDMETHOD_(ULONG, AddRef)() override { return ++refs_; }
    STDMETHOD_(ULONG, Release)() override;
    STDMETHOD(Compact)() override { return DD_OK; }
    STDMETHOD(CreateClipper)(DWORD, LPDIRECTDRAWCLIPPER*, IUnknown*) override;
    STDMETHOD(CreatePalette)(DWORD, LPPALETTEENTRY, LPDIRECTDRAWPALETTE*, IUnknown*) override;
    STDMETHOD(CreateSurface)(LPDDSURFACEDESC, LPDIRECTDRAWSURFACE*, IUnknown*) override;
    STDMETHOD(DuplicateSurface)(LPDIRECTDRAWSURFACE, LPDIRECTDRAWSURFACE*) override;
    STDMETHOD(EnumDisplayModes)(DWORD, LPDDSURFACEDESC, LPVOID, LPDDENUMMODESCALLBACK) override;
    STDMETHOD(EnumSurfaces)(DWORD, LPDDSURFACEDESC, LPVOID, LPDDENUMSURFACESCALLBACK) override;
    STDMETHOD(FlipToGDISurface)() override { return DD_OK; }
    STDMETHOD(GetCaps)(LPDDCAPS, LPDDCAPS) override;
    STDMETHOD(GetDisplayMode)(LPDDSURFACEDESC) override;
    STDMETHOD(GetFourCCCodes)(LPDWORD, LPDWORD) override;
    STDMETHOD(GetGDISurface)(LPDIRECTDRAWSURFACE*) override;
    STDMETHOD(GetMonitorFrequency)(LPDWORD) override;
    STDMETHOD(GetScanLine)(LPDWORD) override;
    STDMETHOD(GetVerticalBlankStatus)(LPBOOL) override;
    STDMETHOD(Initialize)(GUID*) override { return DDERR_ALREADYINITIALIZED; }
    STDMETHOD(RestoreDisplayMode)() override { return DD_OK; }
    STDMETHOD(SetCooperativeLevel)(HWND, DWORD) override;
    STDMETHOD(SetDisplayMode)(DWORD, DWORD, DWORD) override;
    STDMETHOD(WaitForVerticalBlank)(DWORD, HANDLE) override { return DD_OK; }

private:
    ULONG refs_ = 1;
    DirectDraw* parent_;   // null once the DirectDraw 7 object is gone (the exe never releases this one)
};

IDirect3D7* make_direct3d(DirectDraw* dd);   // draw_device.cpp

}  // namespace drawl
