// Software pixels put on the picture without a lock of it (soft_overlay.h). Made from layer10_lock.cpp's way of
// putting the messages on the picture (fix 59), shared with the editor's overlay (fix 61); the pixels go up from a
// surface of their box's size (fix 60).
#include "soft_overlay.h"
#include "patch.h"
#include "perf.h"
#include "profile.h"
#include <ddraw.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <emmintrin.h>

namespace soft_overlay {

struct Stage {   // the profiler's time of an overlay stage (prof::add_put_stage)
    int64_t t = prof::on() ? prof::now() : 0;
    void to(prof::PutStage stage) {
        if (!t) return;
        const int64_t n = prof::now();
        prof::add_put_stage(stage, n - t);
        t = n;
    }
};

namespace {


constexpr uint16_t FILL[2] = {0x0000, 0xFFFF};
// Fix 106's mask: its pixels of the blocks are its own key, the two rounds' keys outside them.
constexpr uint16_t THROUGH = 0x0001;
constexpr uint16_t KEYS[2] = {0xF81F, 0x07E0};

// A locked surface big enough for w x h 16-bit pixels from its top left. Fix 106's mask once came out lower than its
// two rounds (cut to the screen's height): a box taller than half the screen - the cheats' Shift+B list in a
// 1600 x 900 window - wrote past the surface's end and the game crashed. Whatever the cause, a surface too small
// now makes the put fail (the pixels go the engine's way, into a lock) and LocoFix.log says so once.
bool holds(const DDSURFACEDESC2& d, int w, int h) {
    if (static_cast<int>(d.dwWidth) >= w && static_cast<int>(d.dwHeight) >= h && d.lPitch >= w * 2) return true;
    static bool told = false;
    if (!told) {
        told = true;
        patch::log("soft overlay: a surface of %ux%u for %dx%d pixels - put the engine's way", static_cast<unsigned>(d.dwWidth),
                   static_cast<unsigned>(d.dwHeight), w, h);
    }
    return false;
}

// 8 pixels: `inside` where the 8 flags at f are set, `outside` elsewhere (fix 108)
inline __m128i pick8(const uint8_t* f, __m128i inside, __m128i outside) {
    const __m128i flags = _mm_loadl_epi64(reinterpret_cast<const __m128i*>(f));
    const __m128i off = _mm_cmpeq_epi16(_mm_unpacklo_epi8(flags, flags), _mm_setzero_si128());
    return _mm_or_si128(_mm_andnot_si128(off, inside), _mm_and_si128(off, outside));
}

template <typename T> T& at(void* base, size_t offset) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(base) + offset); }

IDirectDraw7* ddraw_of(IDirectDrawSurface7* s) {
    static const GUID IID_DD7 = {0x15e65ec0, 0x3b9c, 0x11d2, {0xb9, 0x2f, 0x00, 0x60, 0x97, 0x97, 0xea, 0x5b}};
    IUnknown* unknown = nullptr;
    if (FAILED(s->GetDDInterface(reinterpret_cast<void**>(&unknown))) || !unknown) return nullptr;
    IDirectDraw7* dd = nullptr;
    unknown->QueryInterface(IID_DD7, reinterpret_cast<void**>(&dd));
    unknown->Release();
    return dd;
}

void device_scene(uint8_t* g, int slot) {   // IDirect3DDevice7::BeginScene (5) / EndScene (6)
    void* device = at<void*>(g, 0xbf4);
    reinterpret_cast<HRESULT(__stdcall*)(void*)>((*reinterpret_cast<void***>(device))[slot])(device);
}

}  // namespace

bool Overlay::Watched::make(size_t bytes, uint16_t value) {
    if (bits && size == bytes) return true;
    if (bits) VirtualFree(bits, 0, MEM_RELEASE);
    bits = static_cast<uint16_t*>(VirtualAlloc(nullptr, bytes, MEM_RESERVE | MEM_COMMIT | MEM_WRITE_WATCH, PAGE_READWRITE));
    size = bits ? bytes : 0;
    if (!bits) return false;
    std::fill(bits, bits + bytes / 2, value);
    ResetWriteWatch(bits, size);
    return true;
}

void Overlay::Watched::written(std::vector<size_t>& pages, DWORD& page_size) {
    static std::vector<void*> addresses;
    addresses.resize(size / 4096 + 1);
    ULONG_PTR n = addresses.size();
    page_size = 4096;
    pages.clear();
    if (GetWriteWatch(WRITE_WATCH_FLAG_RESET, bits, size, addresses.data(), &n, &page_size) != 0) return;
    for (ULONG_PTR i = 0; i < n; ++i) pages.push_back((static_cast<uint8_t*>(addresses[i]) - reinterpret_cast<uint8_t*>(bits)) / 2);
}

bool Overlay::make(int w, int h) {
    const size_t bytes = static_cast<size_t>(w) * h * 2;
    if (!pass_[0].make(bytes, FILL[0]) || !pass_[1].make(bytes, FILL[1])) return false;
    if (w_ != w || h_ != h) {
        if (w_) cache_.release("the overlay's size changed");   // its boxes and depths are of the old picture
        w_ = w;
        h_ = h;
        set_.assign(static_cast<size_t>(w) * h, 0);
    }
    return true;
}

// Fix 104: the drawn pixels found 8 at a time (SSE2: a group where neither pass changed a value is passed over
// at once), and set_ written only where a pixel was drawn - it is all 0 outside the last box, which clear() empties.
// Every pixel a pass changed is a drawn one (the other pass, filled with another value, tells it apart), so all
// the passes' changes lie in the box: clear() refills only the box, not the whole rows the passes wrote to. The
// same pixels, values and box as before; perf::off(104) (test command 40061): the rows whole, a pixel at a time.
bool Overlay::collect() {
    Stage stage;
    struct End { Stage& s; ~End() { s.to(prof::PS_COLLECT); } } end{stage};
    const int w = w_, h = h_;
    left_ = w;
    top_ = h;
    right_ = bottom_ = -1;
    static std::vector<size_t> pages[2];
    rows_.assign(h, 0);
    for (int k = 0; k < 2; ++k) {
        DWORD page = 4096;
        pass_[k].written(pages[k], page);
        for (size_t first : pages[k]) {
            const size_t last = (std::min)(first + static_cast<size_t>(page / 2), static_cast<size_t>(w) * h) - 1;
            for (size_t y = first / w; y <= last / w; ++y) rows_[y] = 1;
        }
    }
    // a picture drawn twice writes the same offsets in both passes: a page of pass 0 alone is someone else's write
    foreign_ = pages[0] != pages[1];
    uint16_t* a = pass_[0].bits;
    uint16_t* b = pass_[1].bits;
    const bool groups = !perf::off(104);
    whole_rows_ = !groups;
    fast_ = groups && !perf::off(108);
    if (fast_) std::memset(used_, 0, sizeof used_);
    const __m128i fill0 = _mm_set1_epi16(static_cast<short>(FILL[0])), fill1 = _mm_set1_epi16(static_cast<short>(FILL[1]));
    for (int y = 0; y < h; ++y) {
        if (!rows_[y]) continue;
        const size_t r = static_cast<size_t>(y) * w;
        int x = 0;
        if (groups) {
            for (; x + 8 <= w; x += 8) {
                const __m128i va = _mm_loadu_si128(reinterpret_cast<const __m128i*>(a + r + x));
                const __m128i vb = _mm_loadu_si128(reinterpret_cast<const __m128i*>(b + r + x));
                const __m128i same = _mm_and_si128(_mm_cmpeq_epi16(va, fill0), _mm_cmpeq_epi16(vb, fill1));
                if (_mm_movemask_epi8(same) == 0xFFFF) continue;   // none of the 8 drawn (set_ is 0 there already)
                for (int i = x; i < x + 8; ++i) {
                    const bool drawn = a[r + i] != FILL[0] || b[r + i] != FILL[1];
                    if (!drawn) continue;
                    foreign_ = foreign_ || a[r + i] != b[r + i];   // drawn twice: the same value in both
                    set_[r + i] = 1;
                    if (a[r + i] == FILL[0]) a[r + i] = b[r + i];   // the first pass wrote FILL[0] itself
                    used_[a[r + i] >> 3] |= static_cast<uint8_t>(1 << (a[r + i] & 7));
                    left_ = (std::min)(left_, i);
                    right_ = (std::max)(right_, i);
                    top_ = (std::min)(top_, y);
                    bottom_ = (std::max)(bottom_, y);
                }
            }
        }
        for (; x < w; ++x) {
            const bool drawn = a[r + x] != FILL[0] || b[r + x] != FILL[1];
            set_[r + x] = drawn;
            if (!drawn) continue;
            foreign_ = foreign_ || a[r + x] != b[r + x];
            if (a[r + x] == FILL[0]) a[r + x] = b[r + x];   // the first pass wrote FILL[0] itself
            used_[a[r + x] >> 3] |= static_cast<uint8_t>(1 << (a[r + x] & 7));
            left_ = (std::min)(left_, x);
            right_ = (std::max)(right_, x);
            top_ = (std::min)(top_, y);
            bottom_ = (std::max)(bottom_, y);
        }
    }
    return right_ >= left_;
}

bool Overlay::passes_written() {
    static void* address[1];
    for (Watched& p : pass_) {
        ULONG_PTR n = 1;
        DWORD page = 0;
        if (GetWriteWatch(0, p.bits, p.size, address, &n, &page) != 0 || n) return true;   // no reset: collect still reads them
    }
    return false;
}

bool Overlay::make_surface(void* ddraw, IDirectDrawSurface7* back, IDirectDrawSurface7*& s, int w, int h, DWORD caps) {
    auto* dd = static_cast<IDirectDraw7*>(ddraw);
    if (s) s->Release();
    s = nullptr;
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    desc.dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PIXELFORMAT;
    desc.dwWidth = w;
    desc.dwHeight = h;
    desc.ddpfPixelFormat.dwSize = sizeof desc.ddpfPixelFormat;
    back->GetPixelFormat(&desc.ddpfPixelFormat);
    desc.ddsCaps.dwCaps = caps;
    const HRESULT hr = desc.ddpfPixelFormat.dwRGBBitCount == 16 ? dd->CreateSurface(&desc, &s, nullptr) : E_FAIL;
    if (FAILED(hr)) {
        s = nullptr;
        if (!failure_logged_) {
            failure_logged_ = true;
            patch::log("%s: no %dx%d surface (%08X) - it locks the picture as before", name_, w, h, static_cast<unsigned>(hr));
        }
    }
    return s != nullptr;
}

bool Overlay::ensure_surfaces(IDirectDrawSurface7* back) {
    if (cut_ && blocks_ && surface_w_ == w_ && surface_h_ == h_) {
        if (cut_->IsLost() == DDERR_SURFACELOST && FAILED(cut_->Restore())) return false;
        return true;
    }
    IDirectDraw7* dd = ddraw_of(back);
    if (!dd) return false;
    bool ok = make_surface(dd, back, cut_, w_, h_, DDSCAPS_TEXTURE | DDSCAPS_VIDEOMEMORY);
    if (ok && !blocks_) ok = SUCCEEDED(dd->CreateClipper(0, &blocks_, nullptr));
    dd->Release();
    surface_w_ = ok ? w_ : 0;
    surface_h_ = ok ? h_ : 0;
    return ok;
}

// A system-memory surface for the drawn pixels' box (w x h rounded up to 64 x 32; fix 60): a Blt from system memory
// has dgVoodoo upload the whole surface - a screen-sized one, as fix 59 had, cost 1.2 ms a Blt at 1920 x 1080 in the
// test rig, one of the box's size 0.02 ms. Up to 8 kept, the one used longest ago made anew. perf::off(60) (test
// commands 40053, 40056, 40057): one of the screen's size, as before.
// A mask of fix 106 (`mask`) holds two rounds one above the other - up to twice the screen's height: its size is
// never cut to the screen's, nor made the screen's by perf::off(60) (a box always fits the screen).
IDirectDrawSurface7* Overlay::box_surface(IDirectDrawSurface7* back, int w, int h, std::vector<Box>& boxes, bool mask) {
    const bool whole = perf::off(60) && !mask;
    w = whole ? w_ : mask ? (w + 63) / 64 * 64 : (std::min)((w + 63) / 64 * 64, w_);
    h = whole ? h_ : mask ? (h + 31) / 32 * 32 : (std::min)((h + 31) / 32 * 32, h_);
    ++uses_;
    for (Box& b : boxes)
        if (b.w == w && b.h == h) {
            if (b.s->IsLost() == DDERR_SURFACELOST && FAILED(b.s->Restore())) return nullptr;
            b.used = uses_;
            return b.s;
        }
    IDirectDraw7* dd = ddraw_of(back);
    if (!dd) return nullptr;
    IDirectDrawSurface7* s = nullptr;
    make_surface(dd, back, s, w, h, DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY);
    dd->Release();
    if (!s) return nullptr;
    if (boxes.size() >= 8) {
        auto oldest = std::min_element(boxes.begin(), boxes.end(), [](const Box& a, const Box& b) { return a.used < b.used; });
        oldest->s->Release();
        boxes.erase(oldest);
    }
    boxes.push_back({w, h, s, uses_});
    return s;
}

bool Overlay::put(uint8_t* g, IDirectDrawSurface7* back) {
    last_whole_ = false;
    if (!ensure_surfaces(back)) return false;
    Stage stage;
    prof::count(prof::PUTS, 1);
    const int w = w_;
    const int bl = (std::max)(left_ - 1, 0), bt = (std::max)(top_ - 1, 0);
    const int br = right_ + 1, bb = bottom_ + 1;   // exclusive
    // the overlay: the pixels drawn, a key no one of them has elsewhere
    // (fix 108: collect noted the colours as it found the pixels)
    static uint8_t scanned[0x10000 / 8];
    const uint8_t* used = used_;
    const uint16_t* value = pass_[0].bits;
    if (!fast_) {
        std::memset(scanned, 0, sizeof scanned);
        for (int y = top_; y <= bottom_; ++y)
            for (int x = left_; x <= right_; ++x)
                if (set_[static_cast<size_t>(y) * w + x]) {
                    const uint16_t v = value[static_cast<size_t>(y) * w + x];
                    scanned[v >> 3] |= static_cast<uint8_t>(1 << (v & 7));
                }
        used = scanned;
    }
    uint16_t key = 0xF81F;
    while (used[key >> 3] & (1 << (key & 7))) ++key;
    // the pixels drawn into a surface of their box's size, from its top left
    stage.to(prof::PS_SCAN);
    IDirectDrawSurface7* box = box_surface(back, right_ + 1 - left_, bottom_ + 1 - top_, boxes_);
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    if (!box || FAILED(box->Lock(nullptr, &d, DDLOCK_WAIT | DDLOCK_WRITEONLY, nullptr))) return false;
    if (!holds(d, right_ + 1 - left_, bottom_ + 1 - top_)) {   // never written past its end (see holds)
        box->Unlock(nullptr);
        return false;
    }
    const __m128i keys = _mm_set1_epi16(static_cast<short>(key));
    for (int y = top_; y <= bottom_; ++y) {
        auto* row = reinterpret_cast<uint16_t*>(static_cast<uint8_t*>(d.lpSurface) + (y - top_) * d.lPitch);
        const size_t r = static_cast<size_t>(y) * w;
        int x = left_;
        if (fast_)   // fix 108: 8 at a time
            for (; x + 8 <= right_ + 1; x += 8)
                _mm_storeu_si128(reinterpret_cast<__m128i*>(row + x - left_),
                                 pick8(&set_[r + x], _mm_loadu_si128(reinterpret_cast<const __m128i*>(value + r + x)), keys));
        for (; x <= right_; ++x) row[x - left_] = set_[r + x] ? value[r + x] : key;
    }
    box->Unlock(nullptr);
    stage.to(prof::PS_BOX);
    RECT drawn = {left_, top_, right_ + 1, bottom_ + 1};
    RECT from = {0, 0, right_ + 1 - left_, bottom_ + 1 - top_};
    DDCOLORKEY ck = {key, key};
    if (FAILED(box->SetColorKey(DDCKEY_SRCBLT, &ck))) return false;
    if (!perf::off(106)) {
        if (!blocks_by_keys(g, back, bl, bt, br, bb, stage)) return false;
        const bool ok = SUCCEEDED(back->Blt(&drawn, box, &from, DDBLT_KEYSRC | DDBLT_WAIT, nullptr));
        device_scene(g, 5);
        stage.to(prof::PS_KEY);
        last_.drawn = drawn;
        last_.area = {bl, bt, br, bb};
        last_.key = key;
        last_.box = box;
        last_whole_ = ok && !perf::off(60);   // a box of the screen's size (fix 60 off) is not kept
        return ok;
    }
    // the blocks: a drawn pixel (x, y) marks (x - 1 .. x, y - 1 .. y); rows of runs, a run that goes on from
    // the row above with the same columns makes that rectangle taller
    static std::vector<RECT> rects;
    rects.clear();
    static std::vector<int> open;   // rects index of the runs of the row above
    static std::vector<int> next;
    open.clear();
    for (int y = bt; y < bb; ++y) {
        next.clear();
        size_t o = 0;
        for (int x = bl; x < br;) {
            auto marked = [&](int px) {
                for (int dy = 0; dy < 2; ++dy)
                    for (int dx = 0; dx < 2; ++dx) {
                        const int sx = px + dx, sy = y + dy;
                        if (sx >= left_ && sx <= right_ && sy >= top_ && sy <= bottom_ && set_[static_cast<size_t>(sy) * w + sx])
                            return true;
                    }
                return false;
            };
            if (!marked(x)) {
                ++x;
                continue;
            }
            int e = x;
            while (e < br && marked(e)) ++e;
            while (o < open.size() && rects[open[o]].right < e) ++o;   // runs of the row above, in order
            if (o < open.size() && rects[open[o]].left == x && rects[open[o]].right == e && rects[open[o]].bottom == y) {
                rects[open[o]].bottom = y + 1;
                next.push_back(open[o]);
            } else {
                rects.push_back({x, y, e, y + 1});
                next.push_back(static_cast<int>(rects.size()) - 1);
            }
            x = e;
        }
        open.swap(next);
    }
    static std::vector<uint8_t> region;
    region.assign(sizeof(RGNDATAHEADER) + rects.size() * sizeof(RECT), 0);
    auto* rgn = reinterpret_cast<RGNDATA*>(region.data());
    rgn->rdh.dwSize = sizeof(RGNDATAHEADER);
    rgn->rdh.iType = RDH_RECTANGLES;
    rgn->rdh.nCount = static_cast<DWORD>(rects.size());
    rgn->rdh.nRgnSize = static_cast<DWORD>(rects.size() * sizeof(RECT));
    rgn->rdh.rcBound = {bl, bt, br, bb};
    std::memcpy(rgn->Buffer, rects.data(), rects.size() * sizeof(RECT));
    RECT area = {bl, bt, br, bb};
    if (FAILED(blocks_->SetClipList(rgn, 0))) return false;
    stage.to(prof::PS_RECTS);
    device_scene(g, 6);
    bool ok = SUCCEEDED(cut_->Blt(&area, back, &area, DDBLT_WAIT, nullptr));
    stage.to(prof::PS_CUT);
    if (ok && SUCCEEDED(back->SetClipper(blocks_))) {
        ok = SUCCEEDED(back->Blt(&area, cut_, &area, DDBLT_WAIT, nullptr));
        back->SetClipper(nullptr);
    } else {
        ok = false;
    }
    stage.to(prof::PS_BACK);
    if (ok) ok = SUCCEEDED(back->Blt(&drawn, box, &from, DDBLT_KEYSRC | DDBLT_WAIT, nullptr));
    device_scene(g, 5);
    stage.to(prof::PS_KEY);
    return ok;
}

// Fix 106: the 2 x 2 blocks cut to 16 bits without a clip list. A clipped Blt costs dgVoodoo a draw for each
// rectangle of the list, and the blocks of text are thousands of rectangles: in the test rig 1.5 ms a frame of the
// editor's Select tool and 5-6 ms with the palette window open went to that one Blt. Instead the area is copied
// through the 16-bit texture whole, a mask (system memory, the area's size) marks every pixel outside the blocks
// in it with a key colour by a colour-keyed Blt (the blocks' pixels in the mask are transparent), and the texture
// goes back onto the picture with that key: only the blocks change, to their 16-bit colour. A block whose 16-bit
// colour is the key itself would be left as it was, so it is done twice with two different keys: whatever the
// first left out has the first key's colour, which is not the second's - after both every block is cut, the rest
// untouched, the same pixels as the clip list's. Called inside the device's scene ended (left so).
bool Overlay::blocks_by_keys(uint8_t* g, IDirectDrawSurface7* back, int bl, int bt, int br, int bb, Stage& stage) {
    const int aw = br - bl, ah = bb - bt;
    IDirectDrawSurface7* mask = box_surface(back, aw, 2 * ah, masks_, true);
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    if (!mask || FAILED(mask->Lock(nullptr, &d, DDLOCK_WAIT | DDLOCK_WRITEONLY, nullptr))) return false;
    if (!holds(d, aw, 2 * ah)) {
        mask->Unlock(nullptr);
        return false;
    }
    // a pixel (x, y) of the area is in a block when one of (x .. x + 1, y .. y + 1) was drawn
    static std::vector<uint8_t> below;   // per column: drawn at y or y + 1 (16 more: fix 108 reads 8 past j + 1)
    below.assign(static_cast<size_t>(aw) + 17, 0);
    const int w = w_;
    for (int i = 0; i < ah; ++i) {
        const int y = bt + i;
        std::fill(below.begin(), below.end(), static_cast<uint8_t>(0));
        for (int dy = 0; dy < 2; ++dy) {
            const int sy = y + dy;
            if (sy < top_ || sy > bottom_) continue;
            const uint8_t* row = &set_[static_cast<size_t>(sy) * w];
            int x = left_;
            if (fast_)   // fix 108: 16 at a time
                for (; x + 16 <= right_ + 1; x += 16) {
                    auto* to = reinterpret_cast<__m128i*>(&below[x - bl]);
                    _mm_storeu_si128(to, _mm_or_si128(_mm_loadu_si128(to), _mm_loadu_si128(reinterpret_cast<const __m128i*>(row + x))));
                }
            for (; x <= right_; ++x) below[x - bl] |= row[x];
        }
        auto* r0 = reinterpret_cast<uint16_t*>(static_cast<uint8_t*>(d.lpSurface) + i * d.lPitch);
        auto* r1 = reinterpret_cast<uint16_t*>(static_cast<uint8_t*>(d.lpSurface) + (ah + i) * d.lPitch);
        int j = 0;
        if (fast_) {   // fix 108: 8 at a time - a block where the flag of j or of j + 1 is set
            const __m128i through = _mm_set1_epi16(static_cast<short>(THROUGH));
            const __m128i k0 = _mm_set1_epi16(static_cast<short>(KEYS[0])), k1 = _mm_set1_epi16(static_cast<short>(KEYS[1]));
            for (; j + 8 <= aw; j += 8) {
                uint8_t either[8];
                _mm_storel_epi64(reinterpret_cast<__m128i*>(either),
                                 _mm_or_si128(_mm_loadl_epi64(reinterpret_cast<const __m128i*>(&below[j])),
                                              _mm_loadl_epi64(reinterpret_cast<const __m128i*>(&below[j + 1]))));
                _mm_storeu_si128(reinterpret_cast<__m128i*>(r0 + j), pick8(either, through, k0));
                _mm_storeu_si128(reinterpret_cast<__m128i*>(r1 + j), pick8(either, through, k1));
            }
        }
        for (; j < aw; ++j) {
            const bool block = below[j] | below[j + 1];
            r0[j] = block ? THROUGH : KEYS[0];
            r1[j] = block ? THROUGH : KEYS[1];
        }
    }
    mask->Unlock(nullptr);
    last_.mask = mask;
    stage.to(prof::PS_RECTS);
    return cut_blocks(g, back, mask, {bl, bt, br, bb}, stage);
}

// Fix 106's two rounds with a mask made: the area through the 16-bit texture, the mask's key over it, back on the picture.
bool Overlay::cut_blocks(uint8_t* g, IDirectDrawSurface7* back, IDirectDrawSurface7* mask, const RECT& area_in, Stage& stage) {
    DDCOLORKEY through = {THROUGH, THROUGH};
    if (FAILED(mask->SetColorKey(DDCKEY_SRCBLT, &through))) return false;
    RECT area = area_in;
    const int aw = area.right - area.left, ah = area.bottom - area.top;
    device_scene(g, 6);
    for (int round = 0; round < 2; ++round) {
        RECT part = {0, round * ah, aw, round * ah + ah};
        DDCOLORKEY key = {KEYS[round], KEYS[round]};
        if (FAILED(cut_->Blt(&area, back, &area, DDBLT_WAIT, nullptr)) ||
            FAILED(cut_->Blt(&area, mask, &part, DDBLT_KEYSRC | DDBLT_WAIT, nullptr)) ||
            FAILED(cut_->SetColorKey(DDCKEY_SRCBLT, &key))) {
            device_scene(g, 5);
            return false;
        }
        stage.to(prof::PS_CUT);
        const bool ok = SUCCEEDED(back->Blt(&area, cut_, &area, DDBLT_KEYSRC | DDBLT_WAIT, nullptr));
        stage.to(prof::PS_BACK);
        if (!ok) {
            device_scene(g, 5);
            return false;
        }
    }
    return true;
}

bool Overlay::take_put(Put& out) {
    if (!last_whole_ || !last_.box || !last_.mask) return false;
    auto find = [](std::vector<Box>& boxes, IDirectDrawSurface7* s) {
        return std::find_if(boxes.begin(), boxes.end(), [s](const Box& b) { return b.s == s; });
    };
    const auto box = find(boxes_, last_.box);
    const auto mask = find(masks_, last_.mask);
    if (box == boxes_.end() || mask == masks_.end()) return false;
    boxes_.erase(box);   // not released: the cache holds them now
    masks_.erase(mask);
    out = last_;
    last_whole_ = false;
    last_ = {};
    return true;
}

bool Overlay::put_kept(uint8_t* g, IDirectDrawSurface7* back, const Put& kept) {
    if (!ensure_surfaces(back)) return false;
    Stage stage;
    prof::count(prof::PUTS, 1);
    DDCOLORKEY ck = {kept.key, kept.key};
    if (FAILED(kept.box->SetColorKey(DDCKEY_SRCBLT, &ck))) return false;
    if (!cut_blocks(g, back, kept.mask, kept.area, stage)) return false;
    RECT drawn = kept.drawn;
    RECT from = {0, 0, drawn.right - drawn.left, drawn.bottom - drawn.top};
    const bool ok = SUCCEEDED(back->Blt(&drawn, kept.box, &from, DDBLT_KEYSRC | DDBLT_WAIT, nullptr));
    device_scene(g, 5);
    stage.to(prof::PS_KEY);
    return ok;
}

bool Overlay::same_as(const Put& kept) {
    const RECT d = drawn();
    check_note_[0] = 0;
    if (right_ < left_ || std::memcmp(&d, &kept.drawn, sizeof d) != 0) {
        std::snprintf(check_note_, sizeof check_note_, "box %ld,%ld-%ld,%ld kept %ld,%ld-%ld,%ld", d.left, d.top, d.right, d.bottom,
                      kept.drawn.left, kept.drawn.top, kept.drawn.right, kept.drawn.bottom);
        return false;
    }
    DDSURFACEDESC2 desc = {};
    desc.dwSize = sizeof desc;
    if (FAILED(kept.box->Lock(nullptr, &desc, DDLOCK_WAIT | DDLOCK_READONLY, nullptr))) return false;
    bool same = true;
    for (int y = top_; same && y <= bottom_; ++y) {
        const auto* row = reinterpret_cast<const uint16_t*>(static_cast<const uint8_t*>(desc.lpSurface) + (y - top_) * desc.lPitch);
        const size_t r = static_cast<size_t>(y) * w_;
        for (int x = left_; x <= right_; ++x)
            if (row[x - left_] != (set_[r + x] ? pass_[0].bits[r + x] : kept.key)) {
                std::snprintf(check_note_, sizeof check_note_, "pixel %d,%d kept %04X drawn %04X (%s, key %04X)", x, y, row[x - left_],
                              pass_[0].bits[r + x], set_[r + x] ? "drawn" : "not drawn", kept.key);
                same = false;
                break;
            }
    }
    kept.box->Unlock(nullptr);
    return same;
}

void Overlay::write_into(uint16_t* bits, int pitch) const {
    const uint16_t* a = pass_[0].bits;
    for (int y = top_; y <= bottom_; ++y)
        for (int x = left_; x <= right_; ++x)
            if (set_[static_cast<size_t>(y) * w_ + x]) bits[static_cast<size_t>(y) * pitch + x] = a[static_cast<size_t>(y) * w_ + x];
}

void Overlay::clear() {
    Stage stage;
    uint16_t* a = pass_[0].bits;
    uint16_t* b = pass_[1].bits;
    if (!whole_rows_) {   // fix 104: the box alone (see collect)
        for (int y = top_; y <= bottom_ && right_ >= left_; ++y) {
            const size_t r = static_cast<size_t>(y) * w_;
            std::fill(a + r + left_, a + r + right_ + 1, FILL[0]);
            std::fill(b + r + left_, b + r + right_ + 1, FILL[1]);
            std::fill(set_.begin() + r + left_, set_.begin() + r + right_ + 1, static_cast<uint8_t>(0));
        }
    } else {
        for (int y = 0; y < h_ && y < static_cast<int>(rows_.size()); ++y)
            if (rows_[y]) {
                std::fill(a + static_cast<size_t>(y) * w_, a + static_cast<size_t>(y + 1) * w_, FILL[0]);
                std::fill(b + static_cast<size_t>(y) * w_, b + static_cast<size_t>(y + 1) * w_, FILL[1]);
                std::fill(set_.begin() + static_cast<size_t>(y) * w_, set_.begin() + static_cast<size_t>(y + 1) * w_, static_cast<uint8_t>(0));
            }
    }
    for (Watched& p : pass_)   // the refill's own writes are no drawing
        ResetWriteWatch(p.bits, p.size);
    stage.to(prof::PS_CLEAR);
}

}  // namespace soft_overlay
