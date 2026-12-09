// X25519 (RFC 7748): the Diffie-Hellman of a network match's connection (mp.cpp, docs/dev/lockstep-design.md
// section 3). The field arithmetic and the ladder are TweetNaCl's crypto_scalarmult (Bernstein, Janssen, Lange,
// Schwabe; public domain): no table look-ups and no branches on secret data, so its time does not depend on the keys.
// tools/test_x25519.cpp checks it against the RFC's vectors.
#pragma once

#include <cstdint>

namespace x25519 {

constexpr int SIZE = 32;   // a key: the private one, the public one and the shared secret

namespace detail {
typedef int64_t gf[16];

inline void car(gf o) {
    for (int i = 0; i < 16; ++i) {
        o[i] += int64_t(1) << 16;
        const int64_t c = o[i] >> 16;
        o[(i + 1) * (i < 15)] += c - 1 + 37 * (c - 1) * (i == 15);
        o[i] -= c * 65536;
    }
}
inline void sel(gf p, gf q, int b) {   // swaps p and q when b is 1, in the same time either way
    const int64_t c = ~(int64_t(b) - 1);
    for (int i = 0; i < 16; ++i) {
        const int64_t t = c & (p[i] ^ q[i]);
        p[i] ^= t;
        q[i] ^= t;
    }
}
inline void pack(uint8_t* o, const gf n) {
    gf m, t;
    for (int i = 0; i < 16; ++i) t[i] = n[i];
    car(t); car(t); car(t);
    for (int j = 0; j < 2; ++j) {
        m[0] = t[0] - 0xffed;
        for (int i = 1; i < 15; ++i) {
            m[i] = t[i] - 0xffff - ((m[i - 1] >> 16) & 1);
            m[i - 1] &= 0xffff;
        }
        m[15] = t[15] - 0x7fff - ((m[14] >> 16) & 1);
        const int b = static_cast<int>((m[15] >> 16) & 1);
        m[14] &= 0xffff;
        sel(t, m, 1 - b);
    }
    for (int i = 0; i < 16; ++i) {
        o[2 * i] = static_cast<uint8_t>(t[i] & 0xff);
        o[2 * i + 1] = static_cast<uint8_t>(t[i] >> 8);
    }
}
inline void unpack(gf o, const uint8_t* n) {
    for (int i = 0; i < 16; ++i) o[i] = n[2 * i] + (int64_t(n[2 * i + 1]) << 8);
    o[15] &= 0x7fff;
}
inline void add(gf o, const gf a, const gf b) { for (int i = 0; i < 16; ++i) o[i] = a[i] + b[i]; }
inline void sub(gf o, const gf a, const gf b) { for (int i = 0; i < 16; ++i) o[i] = a[i] - b[i]; }
inline void mul(gf o, const gf a, const gf b) {
    int64_t t[31] = {};
    for (int i = 0; i < 16; ++i)
        for (int j = 0; j < 16; ++j) t[i + j] += a[i] * b[j];
    for (int i = 0; i < 15; ++i) t[i] += 38 * t[i + 16];
    for (int i = 0; i < 16; ++i) o[i] = t[i];
    car(o); car(o);
}
inline void inv(gf o, const gf in) {
    gf c;
    for (int a = 0; a < 16; ++a) c[a] = in[a];
    for (int a = 253; a >= 0; --a) {
        mul(c, c, c);
        if (a != 2 && a != 4) mul(c, c, in);
    }
    for (int a = 0; a < 16; ++a) o[a] = c[a];
}
}   // namespace detail

// out = scalar * point (the u coordinate); the scalar is clamped here as RFC 7748 says.
inline void scalarmult(uint8_t out[SIZE], const uint8_t scalar[SIZE], const uint8_t point[SIZE]) {
    using namespace detail;
    static const gf k121665 = {0xDB41, 1};
    uint8_t z[32];
    int64_t x[80];
    gf a, b, c, d, e, f;
    for (int i = 0; i < 31; ++i) z[i] = scalar[i];
    z[31] = static_cast<uint8_t>((scalar[31] & 127) | 64);
    z[0] &= 248;
    unpack(x, point);
    for (int i = 0; i < 16; ++i) {
        b[i] = x[i];
        d[i] = a[i] = c[i] = 0;
    }
    a[0] = d[0] = 1;
    for (int i = 254; i >= 0; --i) {
        const int r = (z[i >> 3] >> (i & 7)) & 1;
        sel(a, b, r);
        sel(c, d, r);
        add(e, a, c);
        sub(a, a, c);
        add(c, b, d);
        sub(b, b, d);
        mul(d, e, e);
        mul(f, a, a);
        mul(a, c, a);
        mul(c, b, e);
        add(e, a, c);
        sub(a, a, c);
        mul(b, a, a);
        sub(c, d, f);
        mul(a, c, k121665);
        add(a, a, d);
        mul(c, c, a);
        mul(a, d, f);
        mul(d, b, x);
        mul(b, e, e);
        sel(a, b, r);
        sel(c, d, r);
    }
    for (int i = 0; i < 16; ++i) {
        x[i + 16] = a[i];
        x[i + 32] = c[i];
    }
    inv(x + 32, x + 32);
    mul(x + 16, x + 16, x + 32);
    pack(out, x + 16);
    for (int i = 0; i < 32; ++i) z[i] = 0;
}

// The public key of a private one: the private key times the base point 9.
inline void public_key(uint8_t out[SIZE], const uint8_t private_key[SIZE]) {
    static const uint8_t base[SIZE] = {9};
    scalarmult(out, private_key, base);
}

}   // namespace x25519
