// SPAKE2 on Ed25519 in its symmetric mode, byte for byte as python-spake2's SPAKE2_Symmetric - what the `wormhole`
// tool agrees its key with (wormhole.cpp). Two sides that know the same
// password get the same 32-byte key; one who does not know it gets one guess a try and nothing to test guesses
// against afterwards.
//
//   pw   = HKDF-SHA256(password, salt "", info "SPAKE2 pw", 48 bytes) as a big-endian number, mod L
//   X    = x*B + pw*S          x: a random scalar; S: the library's "arbitrary element" of the seed "symmetric"
//   sent = "S" | X             33 bytes
//   K    = x*(Y - pw*S)        Y: the other side's element
//   key  = SHA256( SHA256(password) | SHA256(id) | the smaller of X, Y as bytes | the other | K )
//
// The group arithmetic is TweetNaCl's crypto_sign (Bernstein, Janssen, Lange, Schwabe; public domain), on
// x25519.h's field: no table look-ups and no branches on secret data. Header-only and portable:
// tools/test_wormhole_crypto.cpp checks it natively against python-spake2.
#pragma once

#include "sha256.h"
#include "x25519.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace spake2 {

constexpr size_t ELEMENT = 32, MESSAGE = 33, KEY = 32, RANDOM = 64;

namespace detail {
using x25519::detail::gf;
namespace f = x25519::detail;

typedef gf point[4];   // extended coordinates X, Y, Z, T

inline const int64_t* D2() {
    static const gf v = {0xf159, 0x26b2, 0x9b94, 0xebd6, 0xb156, 0x8283, 0x149a, 0x00e0, 0xd130, 0xeef3, 0x80f2, 0x198e, 0xfce7, 0x56df, 0xd9dc, 0x2406};
    return v;
}
inline const int64_t* D() {
    static const gf v = {0x78a3, 0x1359, 0x4dca, 0x75eb, 0xd8ab, 0x4141, 0x0a4d, 0x0070, 0xe898, 0x7779, 0x4079, 0x8cc7, 0xfe73, 0x2b6f, 0x6cee, 0x5203};
    return v;
}
inline const int64_t* I() {   // the square root of -1
    static const gf v = {0xa0b0, 0x4a0e, 0x1b27, 0xc4ee, 0xe478, 0xad2f, 0x1806, 0x2f43, 0xd7a7, 0x3dfb, 0x0099, 0x2b4d, 0xdf0b, 0x4fc1, 0x2480, 0x2b83};
    return v;
}
inline const int64_t* BX() {
    static const gf v = {0xd51a, 0x8f25, 0x2d60, 0xc956, 0xa7b2, 0x9525, 0xc760, 0x692c, 0xdc5c, 0xfdd6, 0xe231, 0xc0a4, 0x53fe, 0xcd6e, 0x36d3, 0x2169};
    return v;
}
inline const int64_t* BY() {
    static const gf v = {0x6658, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666, 0x6666};
    return v;
}
// the group's order, 2^252 + 27742317777372353535851937790883648493, little-endian
inline const uint8_t* L() {
    static const uint8_t v[32] = {0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7, 0xa2, 0xde, 0xf9, 0xde, 0x14,
                                  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x10};
    return v;
}
// python-spake2's ParamsEd25519.S (the "arbitrary element" of the seed b"symmetric"), as it encodes it
inline const uint8_t* S() {
    static const uint8_t v[32] = {0x6f, 0x00, 0xda, 0xe8, 0x7c, 0x1b, 0xe1, 0xa7, 0x3b, 0x59, 0x22, 0xef, 0x43, 0x1c, 0xd8, 0xf5,
                                  0x78, 0x79, 0x56, 0x9c, 0x22, 0x2d, 0x22, 0xb1, 0xcd, 0x71, 0xe8, 0x54, 0x6a, 0xb8, 0xe6, 0xf1};
    return v;
}

inline void set(gf o, const int64_t* a) { for (int i = 0; i < 16; ++i) o[i] = a[i]; }
inline void zero(gf o) { for (int i = 0; i < 16; ++i) o[i] = 0; }
inline void one(gf o) { zero(o); o[0] = 1; }
inline void sq(gf o, const gf a) { f::mul(o, a, a); }
inline bool differ(const gf a, const gf b) {
    uint8_t c[32], d[32], x = 0;
    f::pack(c, a);
    f::pack(d, b);
    for (int i = 0; i < 32; ++i) x |= c[i] ^ d[i];
    return x != 0;
}
inline uint8_t parity(const gf a) {
    uint8_t d[32];
    f::pack(d, a);
    return d[0] & 1;
}
inline void pow2523(gf o, const gf i) {
    gf c;
    set(c, i);
    for (int a = 250; a >= 0; --a) {
        sq(c, c);
        if (a != 1) f::mul(c, c, i);
    }
    set(o, c);
}

inline void add(point p, const point q) {   // p += q
    gf a, b, c, d, t, e, ff, g, h;
    f::sub(a, p[1], p[0]);
    f::sub(t, q[1], q[0]);
    f::mul(a, a, t);
    f::add(b, p[0], p[1]);
    f::add(t, q[0], q[1]);
    f::mul(b, b, t);
    f::mul(c, p[3], q[3]);
    f::mul(c, c, D2());
    f::mul(d, p[2], q[2]);
    f::add(d, d, d);
    f::sub(e, b, a);
    f::sub(ff, d, c);
    f::add(g, d, c);
    f::add(h, b, a);
    f::mul(p[0], e, ff);
    f::mul(p[1], h, g);
    f::mul(p[2], g, ff);
    f::mul(p[3], e, h);
}
inline void cswap(point p, point q, int b) {
    for (int i = 0; i < 4; ++i) f::sel(p[i], q[i], b);
}
inline void copy(point o, const point p) {
    for (int i = 0; i < 4; ++i) set(o[i], p[i]);
}
inline void negate(point p) {
    gf z;
    zero(z);
    f::sub(p[0], z, p[0]);
    f::sub(p[3], z, p[3]);
}
inline void encode(uint8_t r[32], const point p) {
    gf tx, ty, zi;
    f::inv(zi, p[2]);
    f::mul(tx, p[0], zi);
    f::mul(ty, p[1], zi);
    f::pack(r, ty);
    r[31] ^= static_cast<uint8_t>(parity(tx) << 7);
}
// p = s * q; s: 32 bytes, little-endian, any value below 2^256
inline void scalarmult(point p, const point q_in, const uint8_t s[32]) {
    point q;
    copy(q, q_in);
    zero(p[0]);
    one(p[1]);
    one(p[2]);
    zero(p[3]);
    for (int i = 255; i >= 0; --i) {
        const int b = (s[i / 8] >> (i & 7)) & 1;
        cswap(p, q, b);
        add(q, p);
        add(p, p);
        cswap(p, q, b);
    }
}
inline void base(point p) {
    set(p[0], BX());
    set(p[1], BY());
    one(p[2]);
    f::mul(p[3], BX(), BY());
}
// The point of 32 bytes; false when they are not a point's encoding.
inline bool decode(point r, const uint8_t p[32]) {
    gf t, chk, num, den, den2, den4, den6;
    one(r[2]);
    f::unpack(r[1], p);
    sq(num, r[1]);
    f::mul(den, num, D());
    f::sub(num, num, r[2]);
    f::add(den, r[2], den);
    sq(den2, den);
    sq(den4, den2);
    f::mul(den6, den4, den2);
    f::mul(t, den6, num);
    f::mul(t, t, den);
    pow2523(t, t);
    f::mul(t, t, num);
    f::mul(t, t, den);
    f::mul(t, t, den);
    f::mul(r[0], t, den);
    sq(chk, r[0]);
    f::mul(chk, chk, den);
    if (differ(chk, num)) f::mul(r[0], r[0], I());
    sq(chk, r[0]);
    f::mul(chk, chk, den);
    if (differ(chk, num)) return false;
    if (parity(r[0]) != (p[31] >> 7)) {
        gf z;
        zero(z);
        f::sub(r[0], z, r[0]);
    }
    f::mul(r[3], r[0], r[1]);
    uint8_t again[32];   // one encoding a point: y below the field's prime, no "minus zero"
    encode(again, r);
    uint8_t d = 0;
    for (int i = 0; i < 32; ++i) d |= again[i] ^ p[i];
    return d == 0;
}
inline bool is_identity(const point p) {
    uint8_t e[32];
    encode(e, p);
    uint8_t d = e[0] ^ 1;
    for (int i = 1; i < 32; ++i) d |= e[i];
    return d == 0;
}
// An element of the group as the library takes one: a point, not the identity, of the order L.
inline bool element(point r, const uint8_t p[32]) {
    if (!decode(r, p) || is_identity(r)) return false;
    point t;
    scalarmult(t, r, L());
    return is_identity(t);
}

// r = x mod L; x: 64 little-endian digits (changed)
inline void mod_l(uint8_t r[32], int64_t x[64]) {
    int64_t carry;
    for (int i = 63; i >= 32; --i) {
        carry = 0;
        int j = i - 32;
        for (; j < i - 12; ++j) {
            x[j] += carry - 16 * x[i] * L()[j - (i - 32)];
            carry = (x[j] + 128) >> 8;
            x[j] -= carry * 256;
        }
        x[j] += carry;
        x[i] = 0;
    }
    carry = 0;
    for (int j = 0; j < 32; ++j) {
        x[j] += carry - (x[31] >> 4) * L()[j];
        carry = x[j] >> 8;
        x[j] &= 255;
    }
    for (int j = 0; j < 32; ++j) x[j] -= carry * L()[j];
    for (int i = 0; i < 32; ++i) {
        x[i + 1] += x[i] >> 8;
        r[i] = static_cast<uint8_t>(x[i] & 255);
    }
}
// n bytes (at most 64) as a number, mod L: big-endian as the library reads the password's, or little-endian
inline void reduce(uint8_t r[32], const uint8_t* bytes, size_t n, bool big_endian) {
    int64_t x[64] = {};
    for (size_t i = 0; i < n; ++i) x[i] = bytes[big_endian ? n - 1 - i : i];
    mod_l(r, x);
    for (int i = 0; i < 64; ++i) x[i] = 0;
}
inline void wipe(void* p, size_t n) {
    volatile uint8_t* b = static_cast<volatile uint8_t*>(p);
    while (n--) *b++ = 0;
}
}   // namespace detail

// One side of one agreement. start() once, then finish() once with the other side's message.
class Side {
public:
    Side() = default;
    Side(const Side&) = delete;
    Side& operator=(const Side&) = delete;
    ~Side() {
        detail::wipe(x_, sizeof x_);
        detail::wipe(pw_, sizeof pw_);
        detail::wipe(&password_[0], password_.size());
    }

    // The message for the other side. random: RANDOM bytes nobody else knows (the caller's: BCryptGenRandom).
    void start(const std::string& password, const std::string& id, const uint8_t random[RANDOM], uint8_t out[MESSAGE]) {
        using namespace detail;
        password_ = password;
        id_ = id;
        uint8_t wide[48];
        sha256::hkdf(password.data(), password.size(), "", 0, "SPAKE2 pw", 9, wide, sizeof wide);
        reduce(pw_, wide, sizeof wide, true);
        reduce(x_, random, RANDOM, false);
        point b, xb, s, pws;
        base(b);
        scalarmult(xb, b, x_);
        decode(s, S());
        scalarmult(pws, s, pw_);
        add(xb, pws);
        encode(mine_, xb);
        out[0] = 'S';
        std::memcpy(out + 1, mine_, ELEMENT);
        wipe(wide, sizeof wide);
        wipe(&xb, sizeof xb);
        wipe(&pws, sizeof pws);   // the password's point: a guess could be tested against it
        started_ = true;
    }
    // The key from the other side's message; false when that is not one (its length, its side byte, not an element
    // of the group, or our own message sent back).
    bool finish(const uint8_t* in, size_t n, uint8_t key[KEY]) {
        using namespace detail;
        if (!started_ || n != MESSAGE || in[0] != 'S') return false;
        const uint8_t* theirs = in + 1;
        if (std::memcmp(theirs, mine_, ELEMENT) == 0) return false;
        point y, s, pws, k;
        struct Wipe {   // the password's point, the shared point and what led to it, on every way out
            point &y, &pws, &k;
            ~Wipe() { wipe(&y, sizeof y); wipe(&pws, sizeof pws); wipe(&k, sizeof k); }
        } wiped{y, pws, k};
        if (!element(y, theirs)) return false;
        decode(s, S());
        scalarmult(pws, s, pw_);
        negate(pws);
        add(y, pws);
        scalarmult(k, y, x_);
        uint8_t kb[ELEMENT], h[32];
        encode(kb, k);
        sha256::Hash t;
        sha256::digest(password_.data(), password_.size(), h);
        t.add(h, 32);
        sha256::digest(id_.data(), id_.size(), h);
        t.add(h, 32);
        const bool mine_first = std::memcmp(mine_, theirs, ELEMENT) < 0;
        t.add(mine_first ? mine_ : theirs, ELEMENT);
        t.add(mine_first ? theirs : mine_, ELEMENT);
        t.add(kb, ELEMENT);
        t.finish(key);
        wipe(kb, sizeof kb);
        wipe(h, sizeof h);
        return true;
    }

private:
    bool started_ = false;
    uint8_t x_[32] = {}, pw_[32] = {}, mine_[ELEMENT] = {};
    std::string password_, id_;
};

}   // namespace spake2
