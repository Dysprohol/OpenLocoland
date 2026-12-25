// LocoFixDraw's DirectDraw 7: the DirectDraw object, its surfaces, clippers and palettes (draw_layer.h).
//
// Every surface keeps its picture in memory in its own format (16-bit colour, P8, 16-bit depth), as the engine
// locks it. A surface whose picture is drawn by the graphics card - a render target (3DDEVICE), the flip chain, a
// z-buffer in video memory - has it there in 32-bit colour, as dgVoodoo keeps it, and its copy in memory is that
// picture cut to 16 bits, read back when the card drew since the last look. Any other surface gets a copy on the
// card only when the card needs it (a texture, the source of a copy into a render target), uploaded again after
// the CPU changed it.
//
// A lock of a picture on the card follows the rule our fixes are tuned to (engine.md "Locks under dgVoodoo"): the
// lock gives the 16-bit copy, and at the unlock only the 2 x 2 block with each changed pixel at its bottom right
// goes back to the card, in the copy's 16-bit colour widened again; every other pixel keeps the card's finer colour.
// A Blt of such a picture into a 16-bit surface cuts each colour to 16 bits the same way, on the card.
#include "draw_layer.h"
#include "patch.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

namespace drawl {

// ---- pixel formats ----

Format format_of(const DDPIXELFORMAT& p) {
    if (p.dwFlags & DDPF_FOURCC) return Format::Unknown;
    if (p.dwFlags & DDPF_PALETTEINDEXED8) return Format::P8;
    if (p.dwFlags & DDPF_ZBUFFER) return p.dwZBufferBitDepth == 16 ? Format::D16 : Format::Unknown;
    if (!(p.dwFlags & DDPF_RGB)) return Format::Unknown;
    const DWORD a = (p.dwFlags & DDPF_ALPHAPIXELS) ? p.dwRGBAlphaBitMask : 0;
    if (p.dwRGBBitCount == 16 && p.dwRBitMask == 0xF800 && p.dwGBitMask == 0x07E0) return Format::R5G6B5;
    if (p.dwRGBBitCount == 16 && p.dwRBitMask == 0x7C00) return a == 0x8000 ? Format::A1R5G5B5 : Format::X1R5G5B5;
    if (p.dwRGBBitCount == 16 && p.dwRBitMask == 0x0F00 && a == 0xF000) return Format::A4R4G4B4;
    if (p.dwRGBBitCount == 32 && p.dwRBitMask == 0xFF0000) return a ? Format::A8R8G8B8 : Format::X8R8G8B8;
    return Format::Unknown;
}

void pixel_format(Format f, DDPIXELFORMAT& p) {
    std::memset(&p, 0, sizeof p);
    p.dwSize = sizeof p;
    switch (f) {
    case Format::R5G6B5:
        p.dwFlags = DDPF_RGB;
        p.dwRGBBitCount = 16;
        p.dwRBitMask = 0xF800;
        p.dwGBitMask = 0x07E0;
        p.dwBBitMask = 0x001F;
        break;
    case Format::X1R5G5B5:
    case Format::A1R5G5B5:
        p.dwFlags = DDPF_RGB | (f == Format::A1R5G5B5 ? DDPF_ALPHAPIXELS : 0);
        p.dwRGBBitCount = 16;
        p.dwRBitMask = 0x7C00;
        p.dwGBitMask = 0x03E0;
        p.dwBBitMask = 0x001F;
        p.dwRGBAlphaBitMask = f == Format::A1R5G5B5 ? 0x8000 : 0;
        break;
    case Format::A4R4G4B4:
        p.dwFlags = DDPF_RGB | DDPF_ALPHAPIXELS;
        p.dwRGBBitCount = 16;
        p.dwRBitMask = 0x0F00;
        p.dwGBitMask = 0x00F0;
        p.dwBBitMask = 0x000F;
        p.dwRGBAlphaBitMask = 0xF000;
        break;
    case Format::P8:
        p.dwFlags = DDPF_RGB | DDPF_PALETTEINDEXED8;
        p.dwRGBBitCount = 8;
        break;
    case Format::D16:
        p.dwFlags = DDPF_ZBUFFER;
        p.dwZBufferBitDepth = 16;
        p.dwZBitMask = 0xFFFF;
        break;
    case Format::X8R8G8B8:
    case Format::A8R8G8B8:
        p.dwFlags = DDPF_RGB | (f == Format::A8R8G8B8 ? DDPF_ALPHAPIXELS : 0);
        p.dwRGBBitCount = 32;
        p.dwRBitMask = 0xFF0000;
        p.dwGBitMask = 0x00FF00;
        p.dwBBitMask = 0x0000FF;
        p.dwRGBAlphaBitMask = f == Format::A8R8G8B8 ? 0xFF000000 : 0;
        break;
    default: break;
    }
}

int bytes_of(Format f) {
    switch (f) {
    case Format::P8: return 1;
    case Format::X8R8G8B8:
    case Format::A8R8G8B8: return 4;
    default: return 2;
    }
}

namespace {
uint32_t rep5(uint32_t v) { return (v << 3) | (v >> 2); }
uint32_t rep6(uint32_t v) { return (v << 2) | (v >> 4); }
uint32_t rgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a) { return r | g << 8 | b << 16 | a << 24; }
}  // namespace

uint32_t widen(Format f, uint32_t v) {
    switch (f) {
    case Format::R5G6B5: return rgba(rep5((v >> 11) & 31), rep6((v >> 5) & 63), rep5(v & 31), 255);
    case Format::X1R5G5B5: return rgba(rep5((v >> 10) & 31), rep5((v >> 5) & 31), rep5(v & 31), 255);
    case Format::A1R5G5B5: return rgba(rep5((v >> 10) & 31), rep5((v >> 5) & 31), rep5(v & 31), (v & 0x8000) ? 255 : 0);
    case Format::A4R4G4B4: return rgba(((v >> 8) & 15) * 17, ((v >> 4) & 15) * 17, (v & 15) * 17, ((v >> 12) & 15) * 17);
    case Format::X8R8G8B8: return rgba((v >> 16) & 255, (v >> 8) & 255, v & 255, 255);
    case Format::A8R8G8B8: return rgba((v >> 16) & 255, (v >> 8) & 255, v & 255, v >> 24);
    default: return rgba(v & 255, v & 255, v & 255, 255);
    }
}

uint32_t cut(Format f, uint32_t c) {
    const uint32_t r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255, a = c >> 24;
    switch (f) {
    case Format::R5G6B5: return (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3);
    case Format::X1R5G5B5: return (r >> 3) << 10 | (g >> 3) << 5 | (b >> 3);
    case Format::A1R5G5B5: return (a >= 128 ? 0x8000u : 0u) | (r >> 3) << 10 | (g >> 3) << 5 | (b >> 3);
    case Format::A4R4G4B4: return (a >> 4) << 12 | (r >> 4) << 8 | (g >> 4) << 4 | (b >> 4);
    case Format::X8R8G8B8: return 0xFF000000u | r << 16 | g << 8 | b;
    case Format::A8R8G8B8: return a << 24 | r << 16 | g << 8 | b;
    default: return r;
    }
}

namespace {

uint32_t read_pixel(const uint8_t* row, int x, int bytes) {
    if (bytes == 1) return row[x];
    if (bytes == 2) return reinterpret_cast<const uint16_t*>(row)[x];
    return reinterpret_cast<const uint32_t*>(row)[x];
}

void write_pixel(uint8_t* row, int x, int bytes, uint32_t v) {
    if (bytes == 1) row[x] = static_cast<uint8_t>(v);
    else if (bytes == 2) reinterpret_cast<uint16_t*>(row)[x] = static_cast<uint16_t>(v);
    else reinterpret_cast<uint32_t*>(row)[x] = v;
}

bool intersect(RECT& r, const RECT& with) {
    r.left = (std::max)(r.left, with.left);
    r.top = (std::max)(r.top, with.top);
    r.right = (std::min)(r.right, with.right);
    r.bottom = (std::min)(r.bottom, with.bottom);
    return r.left < r.right && r.top < r.bottom;
}

}  // namespace

// ---- Surface ----

Surface::Surface(DirectDraw* dd, const DDSURFACEDESC2& desc, Format format) : dd_(dd), desc_(desc), format_(format) {
    dd_->AddRef();
    desc_.dwSize = sizeof desc_;
    const int bytes = bytes_of(format);
    pitch_ = (static_cast<int>(desc_.dwWidth) * bytes + 3) & ~3;
    bits_.assign(static_cast<size_t>(pitch_) * desc_.dwHeight, 0);
    desc_.dwFlags |= DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
    desc_.dwFlags &= ~(DDSD_LPSURFACE | DDSD_BACKBUFFERCOUNT);
    desc_.lPitch = pitch_;
    desc_.lpSurface = nullptr;
    // a source key given at creation, as DirectDraw takes it (the settings page's preview of the bar, menu_version.cpp,
    // keys its magenta that way; without it the key was black and the magenta showed)
    has_src_key_ = (desc_.dwFlags & DDSD_CKSRCBLT) != 0;
    if (has_src_key_) src_key_ = desc_.ddckCKSrcBlt;
    pixel_format(format, desc_.ddpfPixelFormat);
    DWORD& caps = desc_.ddsCaps.dwCaps;
    // where the surface says it lives, as dgVoodoo says it: a managed texture in system memory, the rest in video memory
    if (desc_.ddsCaps.dwCaps2 & DDSCAPS2_TEXTUREMANAGE) caps |= DDSCAPS_SYSTEMMEMORY;
    else if (!(caps & DDSCAPS_SYSTEMMEMORY)) caps |= DDSCAPS_VIDEOMEMORY | DDSCAPS_LOCALVIDMEM;
    on_card_ = (caps & (DDSCAPS_3DDEVICE | DDSCAPS_PRIMARYSURFACE | DDSCAPS_BACKBUFFER)) != 0 ||
               ((caps & DDSCAPS_ZBUFFER) && !(caps & DDSCAPS_SYSTEMMEMORY));
    generation_ = backend()->generation();
    if (on_card_ && !primary()) {
        gpu_ = z_buffer() ? backend()->make_depth(width(), height()) : backend()->make_colour(width(), height());
        gpu_valid_ = gpu_ != nullptr;   // black, as the memory copy
    }
}

void Surface::check_device() {
    const unsigned now = backend()->generation();
    if (generation_ == now) return;
    generation_ = now;
    if (!gpu_) return;
    cpu_valid_ = true;   // what the card held is gone: the copy in memory is the last picture there is
    gpu_valid_ = false;
    dirty_ = {};
}

Surface::~Surface() {
    if (dc_) ReleaseDC(dc_);
    if (gpu_) backend()->free(gpu_);
    if (z_) z_->Release();
    if (back_) back_->Release();
    if (clipper_) clipper_->Release();
    if (palette_) palette_->Release();
    dd_->Release();
}

STDMETHODIMP Surface::QueryInterface(REFIID iid, void** out) {
    if (!out) return E_POINTER;
    if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IDirectDrawSurface7)) {
        *out = static_cast<IDirectDrawSurface7*>(this);
        AddRef();
        return S_OK;
    }
    *out = nullptr;
    unsupported("IDirectDrawSurface7::QueryInterface (an interface other than IDirectDrawSurface7)");
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) Surface::AddRef() { return ++refs_; }

STDMETHODIMP_(ULONG) Surface::Release() {
    const ULONG n = --refs_;
    if (n == 0) delete this;
    return n;
}

STDMETHODIMP Surface::AddAttachedSurface(LPDIRECTDRAWSURFACE7 s) {
    auto* other = static_cast<Surface*>(s);
    if (!other || !other->z_buffer()) {
        unsupported("IDirectDrawSurface7::AddAttachedSurface (not a z-buffer)");
        return DDERR_CANNOTATTACHSURFACE;
    }
    other->AddRef();
    if (z_) z_->Release();
    z_ = other;
    return DD_OK;
}

STDMETHODIMP Surface::DeleteAttachedSurface(DWORD, LPDIRECTDRAWSURFACE7 s) {
    if (s && s == z_) {
        z_->Release();
        z_ = nullptr;
        return DD_OK;
    }
    if (!s && z_) {
        z_->Release();
        z_ = nullptr;
        return DD_OK;
    }
    return DDERR_SURFACENOTATTACHED;
}

STDMETHODIMP Surface::GetAttachedSurface(LPDDSCAPS2 caps, LPDIRECTDRAWSURFACE7* out) {
    if (!caps || !out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    Surface* found = nullptr;
    if ((caps->dwCaps & (DDSCAPS_BACKBUFFER | DDSCAPS_FLIP)) && back_) found = back_;
    else if ((caps->dwCaps & DDSCAPS_ZBUFFER) && z_) found = z_;
    if (!found) return DDERR_NOTFOUND;
    found->AddRef();
    *out = found;
    return DD_OK;
}

bool Surface::rect_of(const RECT* in, RECT& out) const {
    const RECT whole = {0, 0, width(), height()};
    out = in ? *in : whole;
    return intersect(out, whole);
}

GpuImage* Surface::image() {
    if (z_buffer() && !on_card_) return nullptr;
    check_device();
    if (!gpu_) {
        // in 32 bits, the 16-bit colours widened by repeating their top bits: as dgVoodoo samples them (kept in 16 bits on
        // the card, B5G6R5, the held frames of mission 13 differed from dgVoodoo's in 84 % of the pixels, against the 32 %
        // two runs of dgVoodoo differ by)
        gpu_ = z_buffer() ? backend()->make_depth(width(), height()) : backend()->make_colour(width(), height());
        if (!gpu_) return nullptr;
        gpu_valid_ = false;
    }
    if (format_ == Format::P8 && palette_ && palette_version_ != palette_->version()) gpu_valid_ = false;
    if (!gpu_valid_) {
        upload({0, 0, width(), height()});
        gpu_valid_ = true;
        dirty_ = {};
    } else if (!IsRectEmpty(&dirty_)) {
        upload(dirty_);
        dirty_ = {};
    }
    return gpu_;
}

namespace {
// Every 16-bit value of a format widened (widen() itself, once for all 65536): an upload of a 16-bit surface is then a
// look-up a pixel, not widen()'s switch and read_pixel()'s a pixel - the same colours.
const uint32_t* widen_table(Format f) {
    static std::vector<uint32_t> tables[static_cast<int>(Format::Unknown) + 1];
    std::vector<uint32_t>& t = tables[static_cast<int>(f)];
    if (t.empty()) {
        t.resize(65536);
        for (uint32_t v = 0; v < 65536; ++v) t[v] = widen(f, v);
    }
    return t.data();
}
std::vector<uint32_t> g_upload_rows;   // the widened rows of an upload, kept from one to the next
// test mode: LOCOFIX_UPLOAD_OLD=1 uploads as before (widen() a pixel, the whole picture for a copy), to time the two
bool old_upload() {
    static int old = -1;
    if (old < 0) {
        char v[8] = {};
        old = GetEnvironmentVariableA("LOCOFIX_UPLOAD_OLD", v, sizeof v) && v[0] == '1' &&
              GetEnvironmentVariableA("LOCOFIX_TEST", v, sizeof v) && v[0] == '1';
    }
    return old == 1;
}
}  // namespace

void Surface::upload(const RECT& r) {
    if (!gpu_) return;
    if (z_buffer()) {
        backend()->upload_depth(gpu_, r, reinterpret_cast<const uint16_t*>(bits_.data() + r.top * pitch_ + r.left * 2), pitch_);
        return;
    }
    const int w = r.right - r.left, bytes = bytes_of(format_);
    std::vector<uint32_t>& row = g_upload_rows;
    row.resize(static_cast<size_t>(w) * (r.bottom - r.top));
    if (palette_) palette_version_ = palette_->version();
    const uint32_t* table = bytes == 2 && !old_upload() ? widen_table(format_) : nullptr;
    for (int y = r.top; y < r.bottom; ++y) {
        const uint8_t* src = bits_.data() + y * pitch_;
        uint32_t* dst = row.data() + static_cast<size_t>(y - r.top) * w;
        if (format_ == Format::P8) {
            for (int x = 0; x < w; ++x) dst[x] = palette_ ? palette_->colour(src[r.left + x]) : widen(Format::Unknown, src[r.left + x]);
        } else if (table) {
            const uint16_t* s16 = reinterpret_cast<const uint16_t*>(src) + r.left;
            for (int x = 0; x < w; ++x) dst[x] = table[s16[x]];
        } else {
            for (int x = 0; x < w; ++x) dst[x] = widen(format_, read_pixel(src, r.left + x, bytes));
        }
    }
    backend()->upload(gpu_, r, row.data(), w * 4);
}

GpuImage* Surface::image_part(const RECT& part) {
    // a copy from a surface in memory needs only the copied part on the card: a part of a picture that is newer in
    // memory goes up alone (an overlay of the window's size of which a bar is put on: the bar's rows, not the window)
    if (on_card_ || z_buffer() || format_ == Format::P8 || !cpu_valid_ || old_upload()) return image();
    check_device();
    if (!gpu_) {
        gpu_ = backend()->make_colour(width(), height());
        if (!gpu_) return nullptr;
        gpu_valid_ = false;
    }
    if (gpu_valid_ && IsRectEmpty(&dirty_)) return gpu_;
    RECT up = part;
    if (gpu_valid_) {   // only the part of it that is not on the card yet
        if (!IntersectRect(&up, &up, &dirty_)) return gpu_;
    }
    upload(up);
    return gpu_;   // gpu_valid_ and dirty_ stay: the rest of the picture is not on the card
}

void Surface::read_back(const RECT&) {
    check_device();
    if (cpu_valid_ || !gpu_) return;
    const RECT whole = {0, 0, width(), height()};
    if (z_buffer()) {
        backend()->read_depth(gpu_, whole, reinterpret_cast<uint16_t*>(bits_.data()), pitch_);
    } else if (format_ == Format::R5G6B5 || format_ == Format::X1R5G5B5) {   // the back buffer: cut on the card
        backend()->read16(gpu_, whole, reinterpret_cast<uint16_t*>(bits_.data()), pitch_, format_ == Format::R5G6B5);
    } else {
        std::vector<uint32_t> row(static_cast<size_t>(width()) * height());
        backend()->read(gpu_, whole, row.data(), width() * 4);
        const int bytes = bytes_of(format_);
        for (int y = 0; y < height(); ++y) {
            uint8_t* dst = bits_.data() + y * pitch_;
            const uint32_t* src = row.data() + static_cast<size_t>(y) * width();
            if (format_ == Format::R5G6B5) {   // the back buffer's, every frame: a loop of its own
                auto* d16 = reinterpret_cast<uint16_t*>(dst);
                for (int x = 0; x < width(); ++x) {
                    const uint32_t c = src[x];
                    d16[x] = static_cast<uint16_t>(((c >> 3) & 0x1F) << 11 | ((c >> 10) & 0x3F) << 5 | ((c >> 19) & 0x1F));
                }
                continue;
            }
            for (int x = 0; x < width(); ++x) write_pixel(dst, x, bytes, cut(format_, src[x]));
        }
    }
    cpu_valid_ = true;
}

STDMETHODIMP Surface::Lock(LPRECT rect, LPDDSURFACEDESC2 desc, DWORD flags, HANDLE) {
    if (!desc) return DDERR_INVALIDPARAMS;
    RECT r;
    if (!rect_of(rect, r)) return DDERR_INVALIDRECT;
    if (locks_ == 0) {
        read_back(r);
        lock_flags_ = flags;
        lock_rect_ = r;
    }
    ++locks_;
    const DWORD size = desc->dwSize;
    std::memcpy(desc, &desc_, (std::min<DWORD>)(size, sizeof desc_));
    desc->dwSize = size;
    desc->dwFlags |= DDSD_LPSURFACE | DDSD_PITCH;
    desc->lPitch = pitch_;
    desc->lpSurface = bits_.data() + r.top * pitch_ + r.left * bytes_of(format_);
    return DD_OK;
}

STDMETHODIMP Surface::Unlock(LPRECT) {
    if (locks_ == 0) return DDERR_NOTLOCKED;
    if (--locks_ > 0) return DD_OK;
    ++uniqueness_;
    if (lock_flags_ & DDLOCK_READONLY) return DD_OK;
    if (primary()) return DD_OK;
    if (!on_card_) {
        memory_wrote(lock_rect_);
        return DD_OK;
    }
    if (z_buffer()) {
        upload({0, 0, width(), height()});
        return DD_OK;
    }
    if (!gpu_ || bytes_of(format_) != 2) return DD_OK;
    // the lock's rectangle and a pixel up and left of it (a changed pixel's block reaches there) to the card, which puts
    // back the blocks of the pixels that differ from its own picture cut to 16 bits
    RECT r = lock_rect_;
    r.left = (std::max)(0L, r.left - 1);
    r.top = (std::max)(0L, r.top - 1);
    const int w = r.right - r.left, h = r.bottom - r.top;
    const uint16_t* rows = reinterpret_cast<const uint16_t*>(bits_.data() + r.top * pitch_);
    std::vector<uint16_t> packed;
    if (r.left != 0 || w * 2 != pitch_) {
        packed.resize(static_cast<size_t>(w) * h);
        for (int y = 0; y < h; ++y)
            std::memcpy(&packed[static_cast<size_t>(y) * w], bits_.data() + (r.top + y) * pitch_ + r.left * 2, static_cast<size_t>(w) * 2);
        rows = packed.data();
    }
    backend()->write_back(gpu_, r, rows, format_ == Format::R5G6B5);
    return DD_OK;
}
HRESULT Surface::fill(const RECT& r, const DDBLTFX& fx, DWORD flags) {
    check_device();
    if (flags & DDBLT_DEPTHFILL) {
        const uint32_t v = fx.dwFillDepth & 0xFFFF;
        if (on_card_ && gpu_) {
            backend()->fill_depth(gpu_, r, v / 65535.0f);
            card_wrote();
            return DD_OK;
        }
        for (int y = r.top; y < r.bottom; ++y) {
            auto* row = reinterpret_cast<uint16_t*>(bits_.data() + y * pitch_);
            std::fill(row + r.left, row + r.right, static_cast<uint16_t>(v));
        }
        memory_wrote();
        return DD_OK;
    }
    const uint32_t v = fx.dwFillColor;
    if (on_card_ || !cpu_valid_) {
        if (GpuImage* g = image()) {
            backend()->fill(g, r, widen(format_, v));
            card_wrote();
            return DD_OK;
        }
    }
    const int bytes = bytes_of(format_);
    for (int y = r.top; y < r.bottom; ++y) {
        uint8_t* row = bits_.data() + y * pitch_;
        for (int x = r.left; x < r.right; ++x) write_pixel(row, x, bytes, v);
    }
    memory_wrote(r);
    return DD_OK;
}

void Surface::copy_in_memory(const RECT& d, Surface* src, const RECT& s, bool keyed, uint32_t key) {
    const int dw = d.right - d.left, dh = d.bottom - d.top, sw = s.right - s.left, sh = s.bottom - s.top;
    const int bytes = bytes_of(format_), sbytes = bytes_of(src->format_);
    const bool convert = src->format_ != format_ && format_ != Format::D16 && src->format_ != Format::D16;
    // an overlapping copy within one surface reads from a copy of the source rows
    std::vector<uint8_t> temp;
    const uint8_t* sbits = src->bits_.data();
    if (src == this) {
        temp = bits_;
        sbits = temp.data();
    }
    for (int y = 0; y < dh; ++y) {
        const int sy = s.top + (dh == sh ? y : static_cast<int>((y + 0.5) * sh / dh));
        const uint8_t* srow = sbits + sy * src->pitch_;
        uint8_t* drow = bits_.data() + (d.top + y) * pitch_;
        if (!keyed && !convert && dw == sw && bytes == sbytes) {
            std::memcpy(drow + d.left * bytes, srow + s.left * sbytes, static_cast<size_t>(dw) * bytes);
            continue;
        }
        for (int x = 0; x < dw; ++x) {
            const int sx = s.left + (dw == sw ? x : static_cast<int>((x + 0.5) * sw / dw));
            uint32_t v = read_pixel(srow, sx, sbytes);
            if (keyed && v == key) continue;
            if (convert) v = cut(format_, src->format_ == Format::P8 && src->palette_ ? src->palette_->colour(v) : widen(src->format_, v));
            write_pixel(drow, d.left + x, bytes, v);
        }
    }
}

HRESULT Surface::copy_from(const RECT& d, Surface* src, const RECT& s, DWORD flags, const DDBLTFX* fx) {
    const bool keyed = (flags & (DDBLT_KEYSRC | DDBLT_KEYSRCOVERRIDE)) != 0;
    const uint32_t key = (flags & DDBLT_KEYSRCOVERRIDE) && fx ? fx->ddckSrcColorkey.dwColorSpaceLowValue : src->src_key_.dwColorSpaceLowValue;
    check_device();
    src->check_device();
    if (z_buffer() || src->z_buffer()) {
        if (!z_buffer() || !src->z_buffer()) {
            unsupported("Blt between a z-buffer and a colour surface");
            return DDERR_UNSUPPORTED;
        }
        if (on_card_ && gpu_) {   // the engine's depth into the card's z-buffer
            src->read_back(s);
            const int sw = s.right - s.left, sh = s.bottom - s.top;
            if (sw != d.right - d.left || sh != d.bottom - d.top) {
                unsupported("a stretched Blt into the z-buffer");
                return DDERR_UNSUPPORTED;
            }
            backend()->upload_depth(gpu_, d, reinterpret_cast<const uint16_t*>(src->bits_.data() + s.top * src->pitch_ + s.left * 2),
                                    src->pitch_);
            card_wrote();
            note_depth(gpu_);
            return DD_OK;
        }
        src->read_back(s);
        read_back(d);
        copy_in_memory(d, src, s, false, 0);
        memory_wrote();
        return DD_OK;
    }
    const bool card = (on_card_ || src->on_card_ || !src->cpu_valid_ || !cpu_valid_);
    if (card) {
        GpuImage* si = on_card_ ? src->image_part(s) : src->image();
        GpuImage* di = image();
        if (si && di) {
            const bool cut16 = !on_card_ && bytes_of(format_) == 2;
            const CopyMode mode = keyed ? CopyMode::Key : cut16 ? CopyMode::Cut : CopyMode::Plain;
            const Format kf = keyed ? src->format_ : format_;
            backend()->copy(di, d, si, s, mode, key, kf == Format::R5G6B5);
            card_wrote();
            return DD_OK;
        }
    }
    src->read_back(s);
    read_back(d);
    copy_in_memory(d, src, s, keyed, key);
    memory_wrote(d);
    return DD_OK;
}

HRESULT Surface::present(const RECT* dst, Surface* src, const RECT* src_rect) {
    HWND window = clipper_ && clipper_->window() ? clipper_->window() : dd_->window();
    if (!window || !src) return DD_OK;
    RECT s;
    if (!src->rect_of(src_rect, s)) return DD_OK;
    RECT d;
    if (dst) {
        d = *dst;
        POINT a = {d.left, d.top}, b = {d.right, d.bottom};
        ScreenToClient(window, &a);
        ScreenToClient(window, &b);
        d = {a.x, a.y, b.x, b.y};
    } else {
        GetClientRect(window, &d);
    }
    GpuImage* image = src->image();
    if (image) {
        backend()->present(window, image, s, d, false);
        note_presented(image, s);
    }
    return DD_OK;
}

STDMETHODIMP Surface::Blt(LPRECT dst, LPDIRECTDRAWSURFACE7 source, LPRECT src_rect, DWORD flags, LPDDBLTFX fx) {
    auto* src = static_cast<Surface*>(source);
    if (primary()) {
        if (flags & (DDBLT_COLORFILL | DDBLT_DEPTHFILL)) return DD_OK;
        return present(dst, src, src_rect);
    }
    RECT d;
    if (!rect_of(dst, d)) return DD_OK;
    std::vector<RECT> clips;
    if (clipper_) clips = clipper_->rects();
    if (clips.empty()) clips.push_back(d);
    if (flags & (DDBLT_COLORFILL | DDBLT_DEPTHFILL)) {
        if (!fx) return DDERR_INVALIDPARAMS;
        for (RECT c : clips)
            if (intersect(c, d)) fill(c, *fx, flags);
        return DD_OK;
    }
    if (!src) return DDERR_INVALIDPARAMS;
    RECT s;
    if (!src->rect_of(src_rect, s)) return DD_OK;
    // the whole destination rectangle maps onto the whole source one; each clip rectangle takes its part
    const RECT full = dst ? *dst : RECT{0, 0, width(), height()};
    const int fw = full.right - full.left, fh = full.bottom - full.top, sw = s.right - s.left, sh = s.bottom - s.top;
    for (RECT c : clips) {
        if (!intersect(c, d)) continue;
        RECT part = s;
        if (c.left != full.left || c.top != full.top || c.right != full.right || c.bottom != full.bottom) {
            part.left = s.left + MulDiv(c.left - full.left, sw, fw);
            part.right = s.left + MulDiv(c.right - full.left, sw, fw);
            part.top = s.top + MulDiv(c.top - full.top, sh, fh);
            part.bottom = s.top + MulDiv(c.bottom - full.top, sh, fh);
            if (part.right <= part.left || part.bottom <= part.top) continue;
        }
        const HRESULT hr = copy_from(c, src, part, flags, fx);
        if (FAILED(hr)) return hr;
    }
    return DD_OK;
}

STDMETHODIMP Surface::BltFast(DWORD x, DWORD y, LPDIRECTDRAWSURFACE7 source, LPRECT src_rect, DWORD flags) {
    auto* src = static_cast<Surface*>(source);
    if (!src) return DDERR_INVALIDPARAMS;
    RECT s;
    if (!src->rect_of(src_rect, s)) return DD_OK;
    RECT d = {static_cast<LONG>(x), static_cast<LONG>(y), static_cast<LONG>(x) + s.right - s.left,
              static_cast<LONG>(y) + s.bottom - s.top};
    const RECT whole = {0, 0, width(), height()};
    if (!intersect(d, whole)) return DD_OK;
    s.right = s.left + (d.right - d.left);
    s.bottom = s.top + (d.bottom - d.top);
    DWORD blt = 0;
    if (flags & DDBLTFAST_SRCCOLORKEY) blt |= DDBLT_KEYSRC;
    return copy_from(d, src, s, blt, nullptr);
}

STDMETHODIMP Surface::Flip(LPDIRECTDRAWSURFACE7, DWORD) {
    if (!primary() || !back_) return DDERR_NOTFLIPPABLE;
    HWND window = dd_->window();
    if (!window) return DD_OK;
    RECT client;
    GetClientRect(window, &client);
    // the mode's picture over the window keeping its proportions (dgVoodoo's ScalingMode = stretched_ar)
    const int w = back_->width(), h = back_->height();
    const RECT d = full_screen_picture(client.right, client.bottom);
    if (GpuImage* image = back_->image()) {
        backend()->present(window, image, {0, 0, w, h}, d, false);
        note_presented(image, {0, 0, w, h});
    }
    return DD_OK;
}

STDMETHODIMP Surface::GetDC(HDC* out) {
    if (!out) return DDERR_INVALIDPARAMS;
    if (dc_) return DDERR_DCALREADYCREATED;
    if (bytes_of(format_) != 2 || z_buffer()) {
        unsupported("IDirectDrawSurface7::GetDC of a surface not of 16-bit colour");
        return DDERR_CANTCREATEDC;
    }
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    if (FAILED(Lock(nullptr, &d, DDLOCK_WAIT, nullptr))) return DDERR_CANTCREATEDC;
    struct {
        BITMAPINFOHEADER h;
        DWORD masks[3];
    } info = {};
    info.h.biSize = sizeof info.h;
    info.h.biWidth = width();
    info.h.biHeight = -height();
    info.h.biPlanes = 1;
    info.h.biBitCount = 16;
    info.h.biCompression = BI_BITFIELDS;
    info.masks[0] = desc_.ddpfPixelFormat.dwRBitMask;
    info.masks[1] = desc_.ddpfPixelFormat.dwGBitMask;
    info.masks[2] = desc_.ddpfPixelFormat.dwBBitMask;
    dib_ = CreateDIBSection(nullptr, reinterpret_cast<BITMAPINFO*>(&info), DIB_RGB_COLORS, &dib_bits_, nullptr, 0);
    dc_ = dib_ ? CreateCompatibleDC(nullptr) : nullptr;
    if (!dc_) {
        if (dib_) DeleteObject(dib_);
        dib_ = nullptr;
        Unlock(nullptr);
        return DDERR_CANTCREATEDC;
    }
    old_bitmap_ = SelectObject(dc_, dib_);
    const int row = ((width() * 2) + 3) & ~3;
    for (int y = 0; y < height(); ++y)
        std::memcpy(static_cast<uint8_t*>(dib_bits_) + y * row, bits_.data() + y * pitch_, width() * 2);
    *out = dc_;
    return DD_OK;
}

STDMETHODIMP Surface::ReleaseDC(HDC dc) {
    if (!dc_ || dc != dc_) return DDERR_NODC;
    GdiFlush();
    const int row = ((width() * 2) + 3) & ~3;
    for (int y = 0; y < height(); ++y)
        std::memcpy(bits_.data() + y * pitch_, static_cast<uint8_t*>(dib_bits_) + y * row, width() * 2);
    SelectObject(dc_, old_bitmap_);
    DeleteDC(dc_);
    DeleteObject(dib_);
    dc_ = nullptr;
    dib_ = nullptr;
    dib_bits_ = nullptr;
    return Unlock(nullptr);
}

STDMETHODIMP Surface::GetCaps(LPDDSCAPS2 caps) {
    if (!caps) return DDERR_INVALIDPARAMS;
    *caps = desc_.ddsCaps;
    return DD_OK;
}

STDMETHODIMP Surface::GetClipper(LPDIRECTDRAWCLIPPER* out) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = clipper_;
    if (!clipper_) return DDERR_NOCLIPPERATTACHED;
    clipper_->AddRef();
    return DD_OK;
}

STDMETHODIMP Surface::SetClipper(LPDIRECTDRAWCLIPPER c) {
    auto* clipper = static_cast<Clipper*>(c);
    if (clipper) clipper->AddRef();
    if (clipper_) clipper_->Release();
    clipper_ = clipper;
    return DD_OK;
}

STDMETHODIMP Surface::GetColorKey(DWORD flags, LPDDCOLORKEY key) {
    if (!key) return DDERR_INVALIDPARAMS;
    if (!(flags & DDCKEY_SRCBLT) || !has_src_key_) return DDERR_NOCOLORKEY;
    *key = src_key_;
    return DD_OK;
}

STDMETHODIMP Surface::SetColorKey(DWORD flags, LPDDCOLORKEY key) {
    if (!(flags & DDCKEY_SRCBLT)) {
        unsupported("IDirectDrawSurface7::SetColorKey (a key other than the source's for Blt)");
        return DDERR_UNSUPPORTED;
    }
    has_src_key_ = key != nullptr;
    if (key) src_key_ = *key;
    return DD_OK;
}

STDMETHODIMP Surface::GetPalette(LPDIRECTDRAWPALETTE* out) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = palette_;
    if (!palette_) return DDERR_NOPALETTEATTACHED;
    palette_->AddRef();
    return DD_OK;
}

STDMETHODIMP Surface::SetPalette(LPDIRECTDRAWPALETTE p) {
    auto* palette = static_cast<Palette*>(p);
    if (palette) palette->AddRef();
    if (palette_) palette_->Release();
    palette_ = palette;
    gpu_valid_ = false;
    return DD_OK;
}

STDMETHODIMP Surface::GetPixelFormat(LPDDPIXELFORMAT format) {
    if (!format) return DDERR_INVALIDPARAMS;
    *format = desc_.ddpfPixelFormat;
    return DD_OK;
}

STDMETHODIMP Surface::GetSurfaceDesc(LPDDSURFACEDESC2 desc) {
    if (!desc || desc->dwSize < sizeof(DDSURFACEDESC)) return DDERR_INVALIDPARAMS;
    const DWORD size = desc->dwSize;
    std::memcpy(desc, &desc_, (std::min<DWORD>)(size, sizeof desc_));
    desc->dwSize = size;
    return DD_OK;
}

STDMETHODIMP Surface::GetDDInterface(LPVOID* out) {
    if (!out) return DDERR_INVALIDPARAMS;
    dd_->AddRef();
    *out = static_cast<IDirectDraw7*>(dd_);
    return DD_OK;
}

STDMETHODIMP Surface::IsLost() { return DD_OK; }
STDMETHODIMP Surface::Restore() { return DD_OK; }
STDMETHODIMP Surface::GetBltStatus(DWORD) { return DD_OK; }
STDMETHODIMP Surface::GetFlipStatus(DWORD) { return DD_OK; }
STDMETHODIMP Surface::PageLock(DWORD) { return DD_OK; }
STDMETHODIMP Surface::PageUnlock(DWORD) { return DD_OK; }
STDMETHODIMP Surface::GetUniquenessValue(LPDWORD v) {
    if (v) *v = uniqueness_;
    return DD_OK;
}
STDMETHODIMP Surface::ChangeUniquenessValue() {
    ++uniqueness_;
    return DD_OK;
}
STDMETHODIMP Surface::SetPriority(DWORD) { return DD_OK; }
STDMETHODIMP Surface::GetPriority(LPDWORD p) {
    if (p) *p = 0;
    return DD_OK;
}
STDMETHODIMP Surface::SetLOD(DWORD) { return DD_OK; }
STDMETHODIMP Surface::GetLOD(LPDWORD p) {
    if (p) *p = 0;
    return DD_OK;
}

#define NOT_DONE(name)                                       \
    {                                                        \
        unsupported("IDirectDrawSurface7::" name);           \
        return DDERR_UNSUPPORTED;                            \
    }
STDMETHODIMP Surface::AddOverlayDirtyRect(LPRECT) NOT_DONE("AddOverlayDirtyRect")
STDMETHODIMP Surface::BltBatch(LPDDBLTBATCH, DWORD, DWORD) NOT_DONE("BltBatch")
STDMETHODIMP Surface::EnumAttachedSurfaces(LPVOID, LPDDENUMSURFACESCALLBACK7) NOT_DONE("EnumAttachedSurfaces")
STDMETHODIMP Surface::EnumOverlayZOrders(DWORD, LPVOID, LPDDENUMSURFACESCALLBACK7) NOT_DONE("EnumOverlayZOrders")
STDMETHODIMP Surface::GetOverlayPosition(LPLONG, LPLONG) NOT_DONE("GetOverlayPosition")
STDMETHODIMP Surface::Initialize(LPDIRECTDRAW, LPDDSURFACEDESC2) NOT_DONE("Initialize")
STDMETHODIMP Surface::SetOverlayPosition(LONG, LONG) NOT_DONE("SetOverlayPosition")
STDMETHODIMP Surface::UpdateOverlay(LPRECT, LPDIRECTDRAWSURFACE7, LPRECT, DWORD, LPDDOVERLAYFX) NOT_DONE("UpdateOverlay")
STDMETHODIMP Surface::UpdateOverlayDisplay(DWORD) NOT_DONE("UpdateOverlayDisplay")
STDMETHODIMP Surface::UpdateOverlayZOrder(DWORD, LPDIRECTDRAWSURFACE7) NOT_DONE("UpdateOverlayZOrder")
STDMETHODIMP Surface::SetSurfaceDesc(LPDDSURFACEDESC2, DWORD) NOT_DONE("SetSurfaceDesc")
STDMETHODIMP Surface::SetPrivateData(REFGUID, LPVOID, DWORD, DWORD) NOT_DONE("SetPrivateData")
STDMETHODIMP Surface::GetPrivateData(REFGUID, LPVOID, LPDWORD) NOT_DONE("GetPrivateData")
STDMETHODIMP Surface::FreePrivateData(REFGUID) NOT_DONE("FreePrivateData")
#undef NOT_DONE

// ---- Clipper ----

STDMETHODIMP Clipper::QueryInterface(REFIID iid, void** out) {
    if (!out) return E_POINTER;
    if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IDirectDrawClipper)) {
        *out = static_cast<IDirectDrawClipper*>(this);
        AddRef();
        return S_OK;
    }
    *out = nullptr;
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) Clipper::Release() {
    const ULONG n = --refs_;
    if (n == 0) delete this;
    return n;
}

std::vector<RECT> Clipper::rects() const {
    if (has_list_) return list_;
    std::vector<RECT> r;
    if (window_) {
        RECT c;
        GetClientRect(window_, &c);
        POINT a = {0, 0};
        ClientToScreen(window_, &a);
        OffsetRect(&c, a.x, a.y);
        r.push_back(c);
    }
    return r;
}

STDMETHODIMP Clipper::GetClipList(LPRECT, LPRGNDATA data, LPDWORD size) {
    if (!size) return DDERR_INVALIDPARAMS;
    const std::vector<RECT> r = rects();
    const DWORD need = static_cast<DWORD>(sizeof(RGNDATAHEADER) + r.size() * sizeof(RECT));
    if (!data) {
        *size = need;
        return DD_OK;
    }
    if (*size < need) {
        *size = need;
        return DDERR_REGIONTOOSMALL;
    }
    data->rdh.dwSize = sizeof(RGNDATAHEADER);
    data->rdh.iType = RDH_RECTANGLES;
    data->rdh.nCount = static_cast<DWORD>(r.size());
    data->rdh.nRgnSize = static_cast<DWORD>(r.size() * sizeof(RECT));
    RECT bound = {0, 0, 0, 0};
    for (size_t i = 0; i < r.size(); ++i) {
        if (i == 0) bound = r[i];
        else UnionRect(&bound, &bound, &r[i]);
    }
    data->rdh.rcBound = bound;
    if (!r.empty()) std::memcpy(data->Buffer, r.data(), r.size() * sizeof(RECT));
    return DD_OK;
}

STDMETHODIMP Clipper::GetHWnd(HWND* out) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = window_;
    return DD_OK;
}

STDMETHODIMP Clipper::SetClipList(LPRGNDATA data, DWORD) {
    if (window_ && data) return DDERR_CLIPPERISUSINGHWND;
    list_.clear();
    has_list_ = data != nullptr;
    if (data) {
        const RECT* r = reinterpret_cast<const RECT*>(data->Buffer);
        list_.assign(r, r + data->rdh.nCount);
    }
    return DD_OK;
}

// ---- Palette ----

Palette::Palette(DWORD flags, const PALETTEENTRY* entries) : flags_(flags) {
    if (entries) SetEntries(0, 0, 256, const_cast<LPPALETTEENTRY>(entries));
}

STDMETHODIMP Palette::QueryInterface(REFIID iid, void** out) {
    if (!out) return E_POINTER;
    if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IDirectDrawPalette)) {
        *out = static_cast<IDirectDrawPalette*>(this);
        AddRef();
        return S_OK;
    }
    *out = nullptr;
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) Palette::Release() {
    const ULONG n = --refs_;
    if (n == 0) delete this;
    return n;
}

STDMETHODIMP Palette::GetEntries(DWORD, DWORD start, DWORD count, LPPALETTEENTRY out) {
    if (!out || start + count > 256) return DDERR_INVALIDPARAMS;
    std::memcpy(out, entries_ + start, count * sizeof(PALETTEENTRY));
    return DD_OK;
}

STDMETHODIMP Palette::SetEntries(DWORD, DWORD start, DWORD count, LPPALETTEENTRY in) {
    if (!in || start + count > 256) return DDERR_INVALIDPARAMS;
    std::memcpy(entries_ + start, in, count * sizeof(PALETTEENTRY));
    const bool alpha = (flags_ & DDPCAPS_ALPHA) != 0;
    for (DWORD i = start; i < start + count; ++i) {
        const PALETTEENTRY& e = entries_[i];
        rgba_[i] = e.peRed | e.peGreen << 8 | e.peBlue << 16 | static_cast<uint32_t>(alpha ? e.peFlags : 255) << 24;
    }
    ++version_;
    return DD_OK;
}

// ---- DirectDraw ----

DirectDraw::DirectDraw() = default;

DirectDraw::~DirectDraw() {
    if (old_) {
        old_->detach();
        old_->Release();
    }
}

STDMETHODIMP DirectDraw::QueryInterface(REFIID iid, void** out) {
    if (!out) return E_POINTER;
    if (IsEqualIID(iid, IID_IUnknown) || IsEqualIID(iid, IID_IDirectDraw7)) {
        *out = static_cast<IDirectDraw7*>(this);
        AddRef();
        return S_OK;
    }
    if (IsEqualIID(iid, IID_IDirect3D7)) {
        if (!d3d_) d3d_ = make_direct3d(this);   // holds a reference of ours
        else d3d_->AddRef();
        *out = d3d_;
        return S_OK;
    }
    if (IsEqualIID(iid, IID_IDirectDraw)) {   // the exe, once at start (draw_layer.h DirectDraw1)
        if (!old_) old_ = new DirectDraw1(this);   // our own reference, given up with this object
        old_->AddRef();
        *out = static_cast<IDirectDraw*>(old_);
        return S_OK;
    }
    *out = nullptr;
    unsupported("IDirectDraw7::QueryInterface (an interface other than IDirectDraw, IDirectDraw7 and IDirect3D7)");
    return E_NOINTERFACE;
}

// ---- the first DirectDraw interface (draw_layer.h) ----

STDMETHODIMP DirectDraw1::QueryInterface(REFIID iid, void** out) {
    if (!out) return E_POINTER;
    if (IsEqualIID(iid, IID_IDirectDraw)) {
        *out = static_cast<IDirectDraw*>(this);
        AddRef();
        return S_OK;
    }
    if (parent_) return parent_->QueryInterface(iid, out);
    *out = nullptr;
    return E_NOINTERFACE;
}

STDMETHODIMP_(ULONG) DirectDraw1::Release() {
    const ULONG n = --refs_;
    if (n == 0) delete this;
    return n;
}

STDMETHODIMP DirectDraw1::CreateClipper(DWORD flags, LPDIRECTDRAWCLIPPER* out, IUnknown* outer) {
    return parent_ ? parent_->CreateClipper(flags, out, outer) : DDERR_GENERIC;
}

STDMETHODIMP DirectDraw1::CreatePalette(DWORD flags, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE* out, IUnknown* outer) {
    return parent_ ? parent_->CreatePalette(flags, entries, out, outer) : DDERR_GENERIC;
}

STDMETHODIMP DirectDraw1::GetCaps(LPDDCAPS hal, LPDDCAPS hel) { return parent_ ? parent_->GetCaps(hal, hel) : DDERR_GENERIC; }

STDMETHODIMP DirectDraw1::GetDisplayMode(LPDDSURFACEDESC desc) {
    if (!desc || !parent_) return DDERR_INVALIDPARAMS;
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    const HRESULT hr = parent_->GetDisplayMode(&d);
    if (FAILED(hr)) return hr;
    // DDSURFACEDESC is DDSURFACEDESC2 up to the first word of ddsCaps
    const DWORD size = desc->dwSize;
    std::memcpy(desc, &d, (std::min<DWORD>)(size, sizeof(DDSURFACEDESC)));
    desc->dwSize = size;
    return DD_OK;
}

STDMETHODIMP DirectDraw1::GetFourCCCodes(LPDWORD count, LPDWORD codes) {
    return parent_ ? parent_->GetFourCCCodes(count, codes) : DDERR_GENERIC;
}

STDMETHODIMP DirectDraw1::GetMonitorFrequency(LPDWORD f) { return parent_ ? parent_->GetMonitorFrequency(f) : DDERR_GENERIC; }

STDMETHODIMP DirectDraw1::SetCooperativeLevel(HWND window, DWORD flags) {
    (void)window;
    (void)flags;
    return DD_OK;   // the DirectDraw 7 object's level stands; nothing calls this
}

STDMETHODIMP DirectDraw1::SetDisplayMode(DWORD, DWORD, DWORD) {
    unsupported("IDirectDraw::SetDisplayMode");
    return DDERR_UNSUPPORTED;
}

#define NOT_DONE(name)                                       \
    {                                                        \
        unsupported("IDirectDraw::" name);                   \
        return DDERR_UNSUPPORTED;                            \
    }
STDMETHODIMP DirectDraw1::CreateSurface(LPDDSURFACEDESC, LPDIRECTDRAWSURFACE* out, IUnknown*) {
    if (out) *out = nullptr;
    NOT_DONE("CreateSurface")
}
STDMETHODIMP DirectDraw1::DuplicateSurface(LPDIRECTDRAWSURFACE, LPDIRECTDRAWSURFACE*) NOT_DONE("DuplicateSurface")
STDMETHODIMP DirectDraw1::EnumDisplayModes(DWORD, LPDDSURFACEDESC, LPVOID, LPDDENUMMODESCALLBACK) NOT_DONE("EnumDisplayModes")
STDMETHODIMP DirectDraw1::EnumSurfaces(DWORD, LPDDSURFACEDESC, LPVOID, LPDDENUMSURFACESCALLBACK) NOT_DONE("EnumSurfaces")
STDMETHODIMP DirectDraw1::GetGDISurface(LPDIRECTDRAWSURFACE*) NOT_DONE("GetGDISurface")
STDMETHODIMP DirectDraw1::GetScanLine(LPDWORD) NOT_DONE("GetScanLine")
STDMETHODIMP DirectDraw1::GetVerticalBlankStatus(LPBOOL) NOT_DONE("GetVerticalBlankStatus")
#undef NOT_DONE

STDMETHODIMP_(ULONG) DirectDraw::Release() {
    const ULONG n = --refs_;
    if (n == 0) delete this;
    return n;
}

void DirectDraw::desktop(int& w, int& h) const {
    // test mode only: LOCOFIX_TEST_SCREEN=<w>x<h> (test_game.ps1 -TestScreen) stands for a monitor of that size, as for
    // LocoFix's mode list (dpi_aware.cpp) - so a mode bigger than the test rig's screen can be played full screen there,
    // its picture scaled down to the real monitor
    static int fake[2] = {-1, -1};
    if (fake[0] < 0) {
        fake[0] = fake[1] = 0;
        char test[8] = {}, size[32] = {};
        if (GetEnvironmentVariableA("LOCOFIX_TEST", test, sizeof test) && test[0] == '1' &&
            GetEnvironmentVariableA("LOCOFIX_TEST_SCREEN", size, sizeof size) && std::sscanf(size, "%dx%d", &fake[0], &fake[1]) != 2)
            fake[0] = fake[1] = 0;
    }
    if (fake[0] > 0 && fake[1] > 0) {
        w = fake[0];
        h = fake[1];
        return;
    }
    MONITORINFO m = {};
    m.cbSize = sizeof m;
    HMONITOR monitor = window_ ? MonitorFromWindow(window_, MONITOR_DEFAULTTOPRIMARY) : MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY);
    if (GetMonitorInfoA(monitor, &m)) {
        w = m.rcMonitor.right - m.rcMonitor.left;
        h = m.rcMonitor.bottom - m.rcMonitor.top;
    } else {
        w = GetSystemMetrics(SM_CXSCREEN);
        h = GetSystemMetrics(SM_CYSCREEN);
    }
}

STDMETHODIMP DirectDraw::CreateClipper(DWORD, LPDIRECTDRAWCLIPPER* out, IUnknown*) {
    if (!out) return DDERR_INVALIDPARAMS;
    *out = new Clipper();
    return DD_OK;
}

STDMETHODIMP DirectDraw::CreatePalette(DWORD flags, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE* out, IUnknown*) {
    if (!out) return DDERR_INVALIDPARAMS;
    if (!(flags & DDPCAPS_8BIT)) {
        unsupported("IDirectDraw7::CreatePalette (not 8-bit)");
        return DDERR_UNSUPPORTED;
    }
    *out = new Palette(flags, entries);
    return DD_OK;
}

STDMETHODIMP DirectDraw::CreateSurface(LPDDSURFACEDESC2 in, LPDIRECTDRAWSURFACE7* out, IUnknown*) {
    if (!in || !out) return DDERR_INVALIDPARAMS;
    *out = nullptr;
    DDSURFACEDESC2 d = {};
    std::memcpy(&d, in, (std::min<DWORD>)(in->dwSize, sizeof d));
    const DWORD caps = (d.dwFlags & DDSD_CAPS) ? d.ddsCaps.dwCaps : 0;
    Format format = Format::R5G6B5;   // the screen's: a 16-bit desktop
    if (d.dwFlags & DDSD_PIXELFORMAT) {
        format = format_of(d.ddpfPixelFormat);
        if (format == Format::Unknown) return DDERR_INVALIDPIXELFORMAT;
    } else if (caps & DDSCAPS_ZBUFFER) {
        format = Format::D16;
    }
    if (caps & DDSCAPS_PRIMARYSURFACE) {
        int w, h;
        desktop(w, h);
        if (full_screen() && mode_w_) {
            w = mode_w_;
            h = mode_h_;
        }
        d.dwWidth = w;
        d.dwHeight = h;
        d.ddsCaps.dwCaps |= DDSCAPS_FRONTBUFFER * ((caps & DDSCAPS_FLIP) != 0) | DDSCAPS_VISIBLE;
        auto* front = new Surface(this, d, Format::R5G6B5);
        if ((caps & DDSCAPS_FLIP) && (d.dwFlags & DDSD_BACKBUFFERCOUNT) && d.dwBackBufferCount > 0) {
            DDSURFACEDESC2 b = d;
            b.ddsCaps.dwCaps = (caps & ~(DDSCAPS_PRIMARYSURFACE | DDSCAPS_FRONTBUFFER | DDSCAPS_VISIBLE)) | DDSCAPS_BACKBUFFER;
            auto* back = new Surface(this, b, Format::R5G6B5);
            back->set_flip_owner(front);
            front->attach_back(back);
        }
        *out = front;
        return DD_OK;
    }
    if (!(d.dwFlags & DDSD_WIDTH) || !(d.dwFlags & DDSD_HEIGHT) || d.dwWidth == 0 || d.dwHeight == 0) return DDERR_INVALIDPARAMS;
    auto* s = new Surface(this, d, format);
    if (s->on_card() && !s->image()) {
        s->Release();
        return DDERR_OUTOFVIDEOMEMORY;
    }
    *out = s;
    return DD_OK;
}

STDMETHODIMP DirectDraw::EnumDisplayModes(DWORD, LPDDSURFACEDESC2 filter, LPVOID context, LPDDENUMMODESCALLBACK2 callback) {
    if (!callback) return DDERR_INVALIDPARAMS;
    int screen_w, screen_h;
    desktop(screen_w, screen_h);
    // as dgVoodoo lists them - its few classic modes up to the monitor's size, the monitor's own and those Windows lists
    // for it, each as P8, 16 and 32 bits - and the usual wide ones that fit the monitor too: a window of 1600x900 on a
    // monitor that lists no such mode (the test rig's lists only its own) is played as on any other
    static const SIZE standard[] = {{320, 200}, {320, 240}, {512, 384}, {640, 400}, {640, 480}, {800, 600}, {1024, 768}, {1280, 1024},
                                    {1280, 720}, {1280, 800}, {1366, 768}, {1440, 900}, {1600, 900}, {1680, 1050}, {1920, 1080},
                                    {1920, 1200}, {2560, 1080}, {2560, 1440}, {3440, 1440}, {3840, 2160}};
    std::vector<SIZE> modes;
    auto add = [&](int w, int h) {
        if (w > screen_w || h > screen_h || w <= 0 || h <= 0) return;
        for (const SIZE& m : modes)
            if (m.cx == w && m.cy == h) return;
        modes.push_back({w, h});
    };
    for (const SIZE& s : standard) add(s.cx, s.cy);
    add(screen_w, screen_h);
    DEVMODEA dm = {};
    dm.dmSize = sizeof dm;
    for (DWORD i = 0; EnumDisplaySettingsA(nullptr, i, &dm); ++i) add(static_cast<int>(dm.dmPelsWidth), static_cast<int>(dm.dmPelsHeight));
    std::sort(modes.begin(), modes.end(), [](const SIZE& a, const SIZE& b) { return a.cx != b.cx ? a.cx < b.cx : a.cy < b.cy; });
    for (int bpp : {8, 16, 32}) {
        for (const SIZE& m : modes) {
            DDSURFACEDESC2 d = {};
            d.dwSize = sizeof d;
            d.dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
            d.dwWidth = m.cx;
            d.dwHeight = m.cy;
            d.lPitch = m.cx * bpp / 8;
            d.dwRefreshRate = 60;
            pixel_format(bpp == 8 ? Format::P8 : bpp == 16 ? Format::R5G6B5 : Format::X8R8G8B8, d.ddpfPixelFormat);
            if (filter && (filter->dwFlags & DDSD_WIDTH) && filter->dwWidth != d.dwWidth) continue;
            if (filter && (filter->dwFlags & DDSD_HEIGHT) && filter->dwHeight != d.dwHeight) continue;
            if (callback(&d, context) == DDENUMRET_CANCEL) return DD_OK;
        }
    }
    return DD_OK;
}

STDMETHODIMP DirectDraw::GetCaps(LPDDCAPS hal, LPDDCAPS hel) {
    for (LPDDCAPS c : {hal, hel}) {
        if (!c) continue;
        const DWORD size = c->dwSize;
        std::memset(c, 0, size);
        c->dwSize = size;
        // DDCAPS_GDI (the display is shared with GDI, as it is: the picture goes to a window) as dgVoodoo says it; without
        // it Graphics_EnumDevice (0x4143ea) marks the device "not GDI", which Graphics_Init only writes to error.log
        // ("zm_nongdi") and clears again
        c->dwCaps = DDCAPS_3D | DDCAPS_BLT | DDCAPS_BLTCOLORFILL | DDCAPS_BLTDEPTHFILL | DDCAPS_BLTSTRETCH | DDCAPS_COLORKEY |
                    DDCAPS_CANBLTSYSMEM | DDCAPS_CANCLIP | DDCAPS_CANCLIPSTRETCHED | DDCAPS_PALETTE | DDCAPS_GDI;
        c->dwCaps2 = DDCAPS2_CANRENDERWINDOWED | DDCAPS2_WIDESURFACES | DDCAPS2_NOPAGELOCKREQUIRED | DDCAPS2_FLIPNOVSYNC |
                     DDCAPS2_PRIMARYGAMMA;
        c->dwCKeyCaps = DDCKEYCAPS_SRCBLT;
        c->dwPalCaps = DDPCAPS_8BIT | DDPCAPS_ALLOW256;
        c->dwVidMemTotal = 512u << 20;
        c->dwVidMemFree = 500u << 20;
        c->ddsOldCaps.dwCaps = c->ddsCaps.dwCaps = DDSCAPS_3DDEVICE | DDSCAPS_BACKBUFFER | DDSCAPS_COMPLEX | DDSCAPS_FLIP |
                                                   DDSCAPS_FRONTBUFFER | DDSCAPS_OFFSCREENPLAIN | DDSCAPS_PALETTE |
                                                   DDSCAPS_PRIMARYSURFACE | DDSCAPS_SYSTEMMEMORY | DDSCAPS_TEXTURE |
                                                   DDSCAPS_VIDEOMEMORY | DDSCAPS_ZBUFFER | DDSCAPS_LOCALVIDMEM | DDSCAPS_MIPMAP;
        if (c == hel) c->dwCaps &= ~DDCAPS_3D;
    }
    return DD_OK;
}

STDMETHODIMP DirectDraw::GetDisplayMode(LPDDSURFACEDESC2 desc) {
    if (!desc) return DDERR_INVALIDPARAMS;
    int w, h;
    desktop(w, h);
    if (full_screen() && mode_w_) {
        w = mode_w_;
        h = mode_h_;
    }
    const DWORD size = desc->dwSize;
    std::memset(desc, 0, size);
    desc->dwSize = size;
    desc->dwFlags = DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_REFRESHRATE;
    desc->dwWidth = w;
    desc->dwHeight = h;
    desc->lPitch = w * 2;
    desc->dwRefreshRate = 60;
    pixel_format(Format::R5G6B5, desc->ddpfPixelFormat);   // dgVoodoo's DesktopBitDepth = 16
    return DD_OK;
}

STDMETHODIMP DirectDraw::GetFourCCCodes(LPDWORD count, LPDWORD) {
    if (count) *count = 0;
    return DD_OK;
}

STDMETHODIMP DirectDraw::GetMonitorFrequency(LPDWORD f) {
    if (f) *f = 60;
    return DD_OK;
}

STDMETHODIMP DirectDraw::GetAvailableVidMem(LPDDSCAPS2, LPDWORD total, LPDWORD free) {
    if (total) *total = 512u << 20;
    if (free) *free = 500u << 20;
    return DD_OK;
}

STDMETHODIMP DirectDraw::GetDeviceIdentifier(LPDDDEVICEIDENTIFIER2 id, DWORD) {
    if (!id) return DDERR_INVALIDPARAMS;
    std::memset(id, 0, sizeof *id);
    std::strcpy(id->szDriver, "LocoFix.dll");
    std::strcpy(id->szDescription, "OpenLocoland drawing layer");
    return DD_OK;
}

STDMETHODIMP DirectDraw::SetCooperativeLevel(HWND window, DWORD flags) {
    window_ = window;
    cooperation_ = flags;
    return DD_OK;
}

STDMETHODIMP DirectDraw::SetDisplayMode(DWORD w, DWORD h, DWORD bpp, DWORD, DWORD) {
    // the mode is only taken note of: the picture is scaled to the window, the screen's own mode stays
    mode_w_ = static_cast<int>(w);
    mode_h_ = static_cast<int>(h);
    mode_bpp_ = static_cast<int>(bpp);
    if (full_screen()) full_screen_window(window_, mode_w_, mode_h_);
    patch::log("LocoFixDraw: display mode %lux%lu, %lu bit (the screen keeps its own)", static_cast<unsigned long>(w),
               static_cast<unsigned long>(h), static_cast<unsigned long>(bpp));
    return DD_OK;
}

STDMETHODIMP DirectDraw::RestoreDisplayMode() { return DD_OK; }

#define NOT_DONE(name)                                       \
    {                                                        \
        unsupported("IDirectDraw7::" name);                  \
        return DDERR_UNSUPPORTED;                            \
    }
STDMETHODIMP DirectDraw::DuplicateSurface(LPDIRECTDRAWSURFACE7, LPDIRECTDRAWSURFACE7*) NOT_DONE("DuplicateSurface")
STDMETHODIMP DirectDraw::EnumSurfaces(DWORD, LPDDSURFACEDESC2, LPVOID, LPDDENUMSURFACESCALLBACK7) NOT_DONE("EnumSurfaces")
STDMETHODIMP DirectDraw::GetGDISurface(LPDIRECTDRAWSURFACE7*) NOT_DONE("GetGDISurface")
STDMETHODIMP DirectDraw::GetScanLine(LPDWORD) NOT_DONE("GetScanLine")
STDMETHODIMP DirectDraw::GetVerticalBlankStatus(LPBOOL) NOT_DONE("GetVerticalBlankStatus")
STDMETHODIMP DirectDraw::GetSurfaceFromDC(HDC, LPDIRECTDRAWSURFACE7*) NOT_DONE("GetSurfaceFromDC")
STDMETHODIMP DirectDraw::StartModeTest(LPSIZE, DWORD, DWORD) NOT_DONE("StartModeTest")
STDMETHODIMP DirectDraw::EvaluateMode(DWORD, DWORD*) NOT_DONE("EvaluateMode")
#undef NOT_DONE

}  // namespace drawl
