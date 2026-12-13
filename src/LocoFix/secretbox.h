// NaCl's secretbox (XSalsa20-Poly1305): the encryption of a wormhole's messages on the Mailbox server (wormhole.cpp,
// as the `wormhole` tool's PyNaCl does it, so the two read each other.
// Salsa20, HSalsa20 and Poly1305 are TweetNaCl's (Bernstein, Janssen, Lange, Schwabe; public domain): no table
// look-ups and no branches on secret data. Header-only and portable: tools/test_wormhole_crypto.cpp checks it
// natively against PyNaCl's output.
//
//   a box = nonce (24 bytes) | tag (16) | the message encrypted          (PyNaCl's SecretBox.encrypt)
#pragma once

#include "sha256.h"

#include <cstddef>
#include <cstdint>
#include <string>

namespace secretbox {

constexpr size_t KEY = 32, NONCE = 24, TAG = 16;

namespace detail {
inline uint32_t rotl(uint32_t x, int c) { return (x << c) | (x >> (32 - c)); }
inline uint32_t ld32(const uint8_t* x) { return x[0] | uint32_t(x[1]) << 8 | uint32_t(x[2]) << 16 | uint32_t(x[3]) << 24; }
inline void st32(uint8_t* x, uint32_t u) {
    for (int i = 0; i < 4; ++i) { x[i] = static_cast<uint8_t>(u); u >>= 8; }
}

// Salsa20's core on in (16 bytes) and the key k: 64 bytes of stream, or (h) HSalsa20's 32 bytes of key.
inline void core(uint8_t* out, const uint8_t* in, const uint8_t* k, bool h) {
    static const uint8_t sigma[17] = "expand 32-byte k";
    uint32_t w[16], x[16], y[16], t[4];
    for (int i = 0; i < 4; ++i) {
        x[5 * i] = ld32(sigma + 4 * i);
        x[1 + i] = ld32(k + 4 * i);
        x[6 + i] = ld32(in + 4 * i);
        x[11 + i] = ld32(k + 16 + 4 * i);
    }
    for (int i = 0; i < 16; ++i) y[i] = x[i];
    for (int i = 0; i < 20; ++i) {
        for (int j = 0; j < 4; ++j) {
            for (int m = 0; m < 4; ++m) t[m] = x[(5 * j + 4 * m) % 16];
            t[1] ^= rotl(t[0] + t[3], 7);
            t[2] ^= rotl(t[1] + t[0], 9);
            t[3] ^= rotl(t[2] + t[1], 13);
            t[0] ^= rotl(t[3] + t[2], 18);
            for (int m = 0; m < 4; ++m) w[4 * j + (j + m) % 4] = t[m];
        }
        for (int m = 0; m < 16; ++m) x[m] = w[m];
    }
    if (h) {
        for (int i = 0; i < 16; ++i) x[i] += y[i];
        for (int i = 0; i < 4; ++i) {
            x[5 * i] -= ld32(sigma + 4 * i);
            x[6 + i] -= ld32(in + 4 * i);
        }
        for (int i = 0; i < 4; ++i) {
            st32(out + 4 * i, x[5 * i]);
            st32(out + 16 + 4 * i, x[6 + i]);
        }
    } else {
        for (int i = 0; i < 16; ++i) st32(out + 4 * i, x[i] + y[i]);
    }
}

// c = m xor XSalsa20's stream of (nonce, key); m null: the stream itself.
inline void xsalsa20_xor(uint8_t* c, const uint8_t* m, size_t b, const uint8_t nonce[NONCE], const uint8_t key[KEY]) {
    uint8_t s[32], z[16] = {}, x[64];
    core(s, nonce, key, true);
    for (int i = 0; i < 8; ++i) z[i] = nonce[16 + i];
    while (b > 0) {
        core(x, z, s, false);
        const size_t k = b < 64 ? b : 64;
        for (size_t i = 0; i < k; ++i) c[i] = static_cast<uint8_t>((m ? m[i] : 0) ^ x[i]);
        uint32_t u = 1;
        for (int i = 8; i < 16; ++i) {
            u += z[i];
            z[i] = static_cast<uint8_t>(u);
            u >>= 8;
        }
        b -= k;
        c += k;
        if (m) m += k;
    }
    for (int i = 0; i < 32; ++i) s[i] = 0;
    for (int i = 0; i < 64; ++i) x[i] = 0;
}

inline void add1305(uint32_t* h, const uint32_t* c) {
    uint32_t u = 0;
    for (int j = 0; j < 17; ++j) {
        u += h[j] + c[j];
        h[j] = u & 255;
        u >>= 8;
    }
}
inline void poly1305(uint8_t out[TAG], const uint8_t* m, size_t n, const uint8_t k[32]) {
    static const uint32_t minusp[17] = {5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 252};
    uint32_t x[17], r[17], h[17], c[17], g[17];
    for (int j = 0; j < 17; ++j) r[j] = h[j] = 0;
    for (int j = 0; j < 16; ++j) r[j] = k[j];
    r[3] &= 15; r[4] &= 252; r[7] &= 15; r[8] &= 252; r[11] &= 15; r[12] &= 252; r[15] &= 15;
    while (n > 0) {
        for (int j = 0; j < 17; ++j) c[j] = 0;
        size_t j = 0;
        for (; j < 16 && j < n; ++j) c[j] = m[j];
        c[j] = 1;
        m += j;
        n -= j;
        add1305(h, c);
        for (int i = 0; i < 17; ++i) {
            x[i] = 0;
            for (int q = 0; q < 17; ++q) x[i] += h[q] * (q <= i ? r[i - q] : 320 * r[i + 17 - q]);
        }
        for (int i = 0; i < 17; ++i) h[i] = x[i];
        uint32_t u = 0;
        for (int q = 0; q < 16; ++q) { u += h[q]; h[q] = u & 255; u >>= 8; }
        u += h[16];
        h[16] = u & 3;
        u = 5 * (u >> 2);
        for (int q = 0; q < 16; ++q) { u += h[q]; h[q] = u & 255; u >>= 8; }
        u += h[16];
        h[16] = u;
    }
    for (int j = 0; j < 17; ++j) g[j] = h[j];
    add1305(h, minusp);
    const uint32_t s = static_cast<uint32_t>(-static_cast<int32_t>(h[16] >> 7));
    for (int j = 0; j < 17; ++j) h[j] ^= s & (g[j] ^ h[j]);
    for (int j = 0; j < 16; ++j) c[j] = k[j + 16];
    c[16] = 0;
    add1305(h, c);
    for (int j = 0; j < 16; ++j) out[j] = static_cast<uint8_t>(h[j]);
}
}   // namespace detail

// The box of a message under key, with the caller's nonce (random: never the same twice under a key).
inline std::string seal(const std::string& message, const uint8_t nonce[NONCE], const uint8_t key[KEY]) {
    std::string padded(32, '\0');   // the stream's first 32 bytes are the tag's key
    padded += message;
    std::string c(padded.size(), '\0');
    detail::xsalsa20_xor(reinterpret_cast<uint8_t*>(&c[0]), reinterpret_cast<const uint8_t*>(padded.data()), padded.size(), nonce, key);
    uint8_t tag[TAG];
    detail::poly1305(tag, reinterpret_cast<const uint8_t*>(c.data()) + 32, message.size(), reinterpret_cast<const uint8_t*>(c.data()));
    std::string box(reinterpret_cast<const char*>(nonce), NONCE);
    box.append(reinterpret_cast<const char*>(tag), TAG);
    box.append(c, 32, std::string::npos);
    sha256::wipe(padded);                // the message
    sha256::wipe(&c[0], 32);             // the tag's key
    return box;
}

// The message of a box; false when it is not one made under this key (too short, a wrong tag): out is not touched.
inline bool open(const std::string& box, const uint8_t key[KEY], std::string& out) {
    if (box.size() < NONCE + TAG) return false;
    const uint8_t* b = reinterpret_cast<const uint8_t*>(box.data());
    const size_t n = box.size() - NONCE - TAG;
    uint8_t poly_key[32], tag[TAG];
    detail::xsalsa20_xor(poly_key, nullptr, 32, b, key);
    detail::poly1305(tag, b + NONCE + TAG, n, poly_key);
    uint8_t d = 0;
    for (size_t i = 0; i < TAG; ++i) d |= tag[i] ^ b[NONCE + i];
    for (int i = 0; i < 32; ++i) poly_key[i] = 0;
    if (d != 0) return false;
    std::string padded(32, '\0');
    padded.append(box, NONCE + TAG, std::string::npos);
    std::string m(padded.size(), '\0');
    detail::xsalsa20_xor(reinterpret_cast<uint8_t*>(&m[0]), reinterpret_cast<const uint8_t*>(padded.data()), padded.size(), b, key);
    out.assign(m, 32, std::string::npos);
    sha256::wipe(m);   // the message's other copy, and the tag's key before it
    return true;
}

}   // namespace secretbox
