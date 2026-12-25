// The editor's overlay's pixels kept from one frame to the next (overlay_cache.h).
#include "overlay_cache.h"
#include "draw_random.h"
#include "patch.h"
#include "profile.h"
#include <ddraw.h>
#include <algorithm>
#include <cstring>
#include <string>
#include <emmintrin.h>

namespace soft_overlay {

namespace {

// At most this much kept: a batch past it is drawn every frame, as before (the log says so once). A Help page at
// 2560 x 1440 with the interface twice its size keeps about 10 MB.
constexpr size_t MOST_BYTES = 64u << 20;
// A batch's pictures take a few of the drawing's random numbers each (Object_Construct: a start frame, a time); more
// than this a picture and the batch is not kept (its steps are counted by walking the generator).
constexpr int RANDOM_STEPS_A_CALL = 8;

size_t surface_bytes(IDirectDrawSurface7* s) {
    DDSURFACEDESC2 d = {};
    d.dwSize = sizeof d;
    return s && SUCCEEDED(s->GetSurfaceDesc(&d)) ? static_cast<size_t>(d.lPitch) * d.dwHeight : 0;
}

bool lost(IDirectDrawSurface7* s) { return !s || s->IsLost() == DDERR_SURFACELOST; }

// A row of n depths: whether the scene's (`real`) is above `most` anywhere the batch's (`ours`) is not 0. SSE2, 8 at a time
// (the depths are unsigned: a saturating subtraction is not 0 where real > most).
bool row_above(const uint16_t* ours, const uint16_t* real, int n, uint16_t most) {
    const __m128i zero = _mm_setzero_si128(), top = _mm_set1_epi16(static_cast<short>(most));
    int x = 0;
    for (; x + 8 <= n; x += 8) {
        const __m128i o = _mm_loadu_si128(reinterpret_cast<const __m128i*>(ours + x));
        const __m128i above = _mm_subs_epu16(_mm_loadu_si128(reinterpret_cast<const __m128i*>(real + x)), top);
        const __m128i drawn = _mm_andnot_si128(_mm_cmpeq_epi16(o, zero), _mm_set1_epi16(-1));
        if (_mm_movemask_epi8(_mm_and_si128(drawn, _mm_andnot_si128(_mm_cmpeq_epi16(above, zero), _mm_set1_epi16(-1)))))
            return true;
    }
    for (; x < n; ++x)
        if (ours[x] && real[x] > most) return true;
    return false;
}

// The batch's depths written over the scene's where it drew (not 0).
void row_write(const uint16_t* ours, uint16_t* real, int n) {
    const __m128i zero = _mm_setzero_si128();
    int x = 0;
    for (; x + 8 <= n; x += 8) {
        const __m128i o = _mm_loadu_si128(reinterpret_cast<const __m128i*>(ours + x));
        const __m128i empty = _mm_cmpeq_epi16(o, zero);
        if (_mm_movemask_epi8(empty) == 0xFFFF) continue;
        auto* to = reinterpret_cast<__m128i*>(real + x);
        _mm_storeu_si128(to, _mm_or_si128(_mm_and_si128(empty, _mm_loadu_si128(to)), o));
    }
    for (; x < n; ++x)
        if (ours[x]) real[x] = ours[x];
}

}  // namespace

Cache::Batch::~Batch() {
    if (put.box) put.box->Release();
    if (put.mask) put.mask->Release();
}

// The overlays are the DLL's globals: this runs as the process ends, after DirectDraw may be gone - the surfaces are
// left to the end of the process rather than released into a freed DirectDraw.
Cache::~Cache() {
    for (auto& b : kept_) b->put.box = b->put.mask = nullptr;
}

namespace {
// LOCOFIX_TEST_OVERLAY_CACHE in test mode: 0 off, 1 on (the default), check = on and every hit checked; full and
// full-check the same in full screen too (where it is off until Alt+Tab there is proven). Read once.
// Bits: 1 on, 2 checked, 4 in full screen as well.
int cache_mode() {
    static const int mode = [] {
        char value[16] = {};
        const bool test = GetEnvironmentVariableA("LOCOFIX_TEST", value, sizeof value) && value[0] == '1';
        int m = 1;
        if (test && GetEnvironmentVariableA("LOCOFIX_TEST_OVERLAY_CACHE", value, sizeof value)) {
            const std::string v = value;
            m = v == "0" ? 0 : v == "check" ? 3 : v == "full" ? 5 : v == "full-check" ? 7 : 1;
        }
        patch::log("the editor's overlay: pixels kept from frame to frame %s%s%s", m == 0 ? "OFF (test: LOCOFIX_TEST_OVERLAY_CACHE=0)" : "on",
                   m & 2 ? ", every hit checked" : "", m & 4 ? ", in full screen too" : m ? ", in a window only" : "");
        return m;
    }();
    return mode;
}
}  // namespace

bool Cache::enabled() { return cache_mode() != 0; }
bool Cache::checking() { return (cache_mode() & 2) != 0; }
bool Cache::full_screen_too() { return (cache_mode() & 4) != 0; }

void Cache::check_hit(bool pixels, const RECT& drawn, uint32_t random_before, const char* pixel_note) {
    const Batch& b = *kept_[hit_];
    bool depths = std::memcmp(&drawn, &b.put.drawn, sizeof drawn) == 0;
    const int bw = drawn.right - drawn.left;
    char depth_note[96] = "";
    for (int y = drawn.top; depths && y < drawn.bottom; ++y)
        for (int x = drawn.left; x < drawn.right; ++x) {
            const uint16_t now = own_[static_cast<size_t>(y) * w_ + x], was = b.depths[static_cast<size_t>(y - drawn.top) * bw + x - drawn.left];
            if (now != was) {
                std::snprintf(depth_note, sizeof depth_note, " (depth at %d,%d kept %d drawn %d, the batch's lowest %d)", x, y, was, now, b.depth);
                depths = false;
                break;
            }
        }
    const int steps = draw_random_steps(random_before, draw_random_state(), b.random_steps + 64);
    ++checked_;
    if (!pixels || !depths || steps != b.random_steps) {
        ++wrong_;
        if (wrong_ <= 20)
            patch::log("the editor's overlay: CHECK FAILED - a kept batch of %u pictures (first VID %d at %.0f,%.0f): pixels %s%s%s, depths %s%s, "
                       "random steps %d kept %d", static_cast<unsigned>(b.calls.size()), *reinterpret_cast<const int*>(b.calls[0].vid + 4),
                       b.calls[0].x, b.calls[0].y, pixels ? "same" : "DIFFER", pixel_note && *pixel_note ? " - " : "", pixel_note ? pixel_note : "",
                       depths ? "same" : "DIFFER", depth_note, steps, b.random_steps);
    }
    if (checked_ % 500 == 0) patch::log("the editor's overlay: check - %u hits drawn again and compared, %u differed", checked_, wrong_);
    for (int y = drawn.top; y < drawn.bottom; ++y)
        std::fill(own_.begin() + static_cast<size_t>(y) * w_ + drawn.left, own_.begin() + static_cast<size_t>(y) * w_ + drawn.right,
                  static_cast<uint16_t>(0));
}

uint16_t* Cache::own_depth(int w, int h) {
    if (w != w_ || h != h_) {
        own_.assign(static_cast<size_t>(w) * h, 0);   // once a size: the overlay's size changes rarely
        w_ = w;
        h_ = h;
    }
    return own_.empty() ? nullptr : own_.data();
}

bool Cache::offer(const Call& c, bool keepable, int depth, uint32_t random) {
    if (!open_) {   // the batch's first call
        open_ = true;
        used_ = true;
        calls_.clear();
        drawn_ = 0;
        keepable_ = true;
        matching_ = true;
        depth_ = 0x7fff;
        random_ = random;
        hash_ = 1469598103934665603ull;
        candidates_.clear();
        for (size_t i = 0; i < kept_.size(); ++i) candidates_.push_back(i);
    }
    calls_.push_back(c);
    for (const uint8_t *b = reinterpret_cast<const uint8_t*>(&c), *e = b + sizeof c; b < e; ++b) hash_ = (hash_ ^ *b) * 1099511628211ull;
    keepable_ = keepable_ && keepable;
    depth_ = (std::min)(depth_, depth);
    if (!matching_) return false;
    const size_t n = calls_.size() - 1;
    size_t to = 0;
    for (size_t i : candidates_) {
        const Batch& b = *kept_[i];
        if (b.calls.size() > n && std::memcmp(&b.calls[n], &c, sizeof c) == 0) candidates_[to++] = i;
    }
    candidates_.resize(to);
    matching_ = keepable && !candidates_.empty() && draw_random_own();
    return matching_;
}

const Put* Cache::hit(const Scene& scene, VidContent content, const uint16_t* depth, int pitch) {
    if (!open_ || !matching_ || !depth) return nullptr;
    for (size_t i : candidates_) {
        Batch& b = *kept_[i];
        if (b.calls.size() != calls_.size() || std::memcmp(&b.scene, &scene, sizeof scene) != 0) continue;
        bool same = true;
        for (const Batch::Made& m : b.made) same = same && content(m.vid, m.frame) == m.content;
        if (!same) continue;
        if (lost(b.put.box) || lost(b.put.mask)) {   // Alt+Tab in full screen: made again by drawing it
            free_batch(i);
            return nullptr;
        }
        // the scene's depth under every pixel of it not above its lowest picture's (see drawn_fits)
        const RECT& r = b.put.drawn;
        const int bw = r.right - r.left;
        for (int y = r.top; y < r.bottom; ++y)
            if (row_above(&b.depths[static_cast<size_t>(y - r.top) * bw], depth + static_cast<size_t>(y) * pitch + r.left, bw,
                          static_cast<uint16_t>(b.depth)))
                return nullptr;
        hit_ = i;
        return &b.put;
    }
    return nullptr;
}

void Cache::hit_put(uint16_t* depth, int pitch) {
    Batch& b = *kept_[hit_];
    const RECT& r = b.put.drawn;
    const int bw = r.right - r.left;
    for (int y = r.top; y < r.bottom; ++y)
        row_write(&b.depths[static_cast<size_t>(y - r.top) * bw], depth + static_cast<size_t>(y) * pitch + r.left, bw);
    draw_random_advance(b.random_steps);
    b.met = true;
    open_ = false;
    prof::count(prof::CACHE_HITS, 1);
}

// Drawn against own_depth (0 everywhere), every picture's pixels showed but where an earlier one of the batch with a
// higher depth covered them (SpriteVid_Draw: drawn where the depth there <= the picture's, which it then writes there).
// Against the scene's depth a picture's pixel shows the same when the scene's depth there is not above the first of the
// batch's pictures to cover it - so when it is not above the batch's lowest one. The pixels where a picture of the batch
// was are exactly those it drew (own_depth not 0 there): the first to cover a pixel always drew it.
bool Cache::drawn_fits(const RECT& drawn, const uint16_t* depth, int pitch) const {
    if (!depth || own_.empty()) return false;
    for (int y = drawn.top; y < drawn.bottom; ++y)
        if (row_above(&own_[static_cast<size_t>(y) * w_ + drawn.left], depth + static_cast<size_t>(y) * pitch + drawn.left,
                      drawn.right - drawn.left, static_cast<uint16_t>(depth_)))
            return false;
    return true;
}

int Cache::in_front(const RECT& drawn, const uint16_t* depth, int pitch, int& x, int& y, int& scene, int& batch) const {
    int n = 0;
    x = y = scene = -1;
    batch = depth_;
    if (!depth || own_.empty()) return 0;
    for (int r = drawn.top; r < drawn.bottom; ++r)
        for (int c = drawn.left; c < drawn.right; ++c) {
            const uint16_t real = depth[static_cast<size_t>(r) * pitch + c];
            if (own_[static_cast<size_t>(r) * w_ + c] && real > depth_) {
                if (!n++) {
                    x = c;
                    y = r;
                    scene = real;
                }
            }
        }
    return n;
}

void Cache::write_depths(const RECT& drawn, uint16_t* depth, int pitch) const {
    for (int y = drawn.top; y < drawn.bottom; ++y)
        row_write(&own_[static_cast<size_t>(y) * w_ + drawn.left], depth + static_cast<size_t>(y) * pitch + drawn.left,
                  drawn.right - drawn.left);
}

bool Cache::keepable() {
    if (!open_ || !keepable_ || calls_.empty() || !draw_random_own()) return false;
    if (std::find(std::begin(seen_), std::end(seen_), hash_) == std::end(seen_)) {   // the first time: noted only
        seen_[seen_next_] = hash_;
        seen_next_ = (seen_next_ + 1) % SEEN;
        return false;
    }
    if (bytes_ >= MOST_BYTES) {
        static bool told = false;
        if (!told) {
            told = true;
            patch::log("the editor's overlay: %u KB kept - more batches are drawn every frame", static_cast<unsigned>(bytes_ >> 10));
        }
        return false;
    }
    return true;
}

void Cache::keep(const Put& put, const Scene& scene, VidContent content, uint32_t random) {
    auto b = std::make_unique<Batch>();
    b->put = put;   // the surfaces are the batch's now (freed with it)
    const int steps = draw_random_steps(random_, random, RANDOM_STEPS_A_CALL * static_cast<int>(calls_.size()) + 16);
    if (steps < 0) {
        static bool told = false;
        if (!told) {
            told = true;
            patch::log("the editor's overlay: a batch of %u pictures not kept - its random numbers not found", static_cast<unsigned>(calls_.size()));
        }
        return;   // b frees the surfaces
    }
    b->calls = calls_;
    for (const Call& c : calls_)
        for (const int frame : {-1, c.frame})
            if (std::none_of(b->made.begin(), b->made.end(), [&](const Batch::Made& m) { return m.vid == c.vid && m.frame == frame; }))
                b->made.push_back({c.vid, frame, content(c.vid, frame)});
    b->scene = scene;
    b->depth = depth_;
    b->random_steps = steps;
    const RECT& r = put.drawn;
    const int bw = r.right - r.left;
    b->depths.resize(static_cast<size_t>(bw) * (r.bottom - r.top));
    for (int y = r.top; y < r.bottom; ++y)
        std::memcpy(&b->depths[static_cast<size_t>(y - r.top) * bw], &own_[static_cast<size_t>(y) * w_ + r.left], bw * sizeof(uint16_t));
    b->bytes = b->calls.size() * sizeof(Call) + b->depths.size() * sizeof(uint16_t) + surface_bytes(put.box) + surface_bytes(put.mask);
    b->met = true;
    bytes_ += b->bytes;
    most_ = (std::max)(most_, bytes_);
    kept_.push_back(std::move(b));
}

void Cache::close(const RECT& drawn) {
    if (!open_) return;
    open_ = false;
    prof::count(prof::CACHE_MISSES, 1);
    for (int y = drawn.top; y < drawn.bottom; ++y)
        std::fill(own_.begin() + static_cast<size_t>(y) * w_ + drawn.left, own_.begin() + static_cast<size_t>(y) * w_ + drawn.right,
                  static_cast<uint16_t>(0));
}

void Cache::free_batch(size_t i) {
    bytes_ -= kept_[i]->bytes;
    kept_.erase(kept_.begin() + static_cast<std::ptrdiff_t>(i));
}

void Cache::part_ends() {
    if (!used_ && kept_.empty()) return;
    for (size_t i = kept_.size(); i-- > 0;)
        if (used_ && !kept_[i]->met) free_batch(i);
    for (auto& b : kept_) b->met = false;
    used_ = false;
    prof::count(prof::CACHE_KB, static_cast<int>(bytes_ >> 10));
}

void Cache::release(const char* why) {
    if (why && checked_) patch::log("the editor's overlay: check - %u hits drawn again and compared, %u differed", checked_, wrong_);
    if (why && !kept_.empty())
        patch::log("the editor's overlay: %u kept batches let go (%s): %u KB, the most it held %u KB", static_cast<unsigned>(kept_.size()), why,
                   static_cast<unsigned>(bytes_ >> 10), static_cast<unsigned>(most_ >> 10));
    kept_.clear();
    bytes_ = 0;
    open_ = false;
    std::vector<uint16_t>().swap(own_);
    w_ = h_ = 0;
}

}  // namespace soft_overlay
