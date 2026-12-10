// SHA-256 (FIPS 180-4), HMAC-SHA256 (RFC 2104), PBKDF2-HMAC-SHA256 (RFC 8018) and HKDF-SHA256 (RFC 5869) for the
// password of a LAN match (lan_auth.h, docs/dev/lockstep-design.md) and the wormhole's keys. Ours rather than bcrypt.dll's, so it is the same on every Windows and under
// Wine. Header-only and portable: tools/test_sha256.cpp checks it natively against the standards' vectors.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace sha256 {

class Hash {
public:
    Hash() { reset(); }
    void reset() {
        static const uint32_t init[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                         0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
        std::memcpy(h_, init, sizeof h_);
        used_ = 0;
        bytes_ = 0;
    }
    void add(const void* data, size_t n) {
        const uint8_t* p = static_cast<const uint8_t*>(data);
        bytes_ += n;
        while (n > 0) {
            const size_t k = n < 64 - used_ ? n : 64 - used_;
            std::memcpy(block_ + used_, p, k);
            used_ += k;
            p += k;
            n -= k;
            if (used_ == 64) { compress(block_); used_ = 0; }
        }
    }
    void finish(uint8_t out[32]) {
        const uint64_t bits = bytes_ * 8;
        const uint8_t one = 0x80, zero = 0;
        add(&one, 1);
        while (used_ != 56) add(&zero, 1);
        uint8_t len[8];
        for (int i = 0; i < 8; ++i) len[i] = static_cast<uint8_t>(bits >> (56 - 8 * i));
        add(len, 8);
        for (int i = 0; i < 8; ++i)
            for (int j = 0; j < 4; ++j) out[4 * i + j] = static_cast<uint8_t>(h_[i] >> (24 - 8 * j));
    }

private:
    static uint32_t rotr(uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }
    void compress(const uint8_t* b) {
        static const uint32_t k[64] = {
            0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
            0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
            0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
            0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
            0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
            0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
            0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
            0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = (uint32_t(b[4 * i]) << 24) | (uint32_t(b[4 * i + 1]) << 16) | (uint32_t(b[4 * i + 2]) << 8) | b[4 * i + 3];
        for (int i = 16; i < 64; ++i) {
            const uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        uint32_t a = h_[0], bb = h_[1], c = h_[2], d = h_[3], e = h_[4], f = h_[5], g = h_[6], h = h_[7];
        for (int i = 0; i < 64; ++i) {
            const uint32_t t1 = h + (rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25)) + ((e & f) ^ (~e & g)) + k[i] + w[i];
            const uint32_t t2 = (rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22)) + ((a & bb) ^ (a & c) ^ (bb & c));
            h = g; g = f; f = e; e = d + t1; d = c; c = bb; bb = a; a = t1 + t2;
        }
        h_[0] += a; h_[1] += bb; h_[2] += c; h_[3] += d; h_[4] += e; h_[5] += f; h_[6] += g; h_[7] += h;
    }
    uint32_t h_[8];
    uint8_t block_[64];
    size_t used_;
    uint64_t bytes_;
};

inline void digest(const void* data, size_t n, uint8_t out[32]) {
    Hash h;
    h.add(data, n);
    h.finish(out);
}

inline std::string hex(const uint8_t* p, size_t n) {
    static const char d[] = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; ++i) { s += d[p[i] >> 4]; s += d[p[i] & 15]; }
    return s;
}

// HMAC-SHA256 with the key's inner and outer states prepared once (PBKDF2 uses the same key 2 * rounds times).
class Hmac {
public:
    Hmac(const void* key, size_t n) {
        uint8_t k[64] = {};
        if (n > 64) digest(key, n, k);
        else std::memcpy(k, key, n);
        uint8_t pad[64];
        for (int i = 0; i < 64; ++i) pad[i] = k[i] ^ 0x36;
        inner_.add(pad, 64);
        for (int i = 0; i < 64; ++i) pad[i] = k[i] ^ 0x5c;
        outer_.add(pad, 64);
    }
    void mac(const void* data, size_t n, uint8_t out[32]) const {
        Hash in = inner_;
        in.add(data, n);
        uint8_t ih[32];
        in.finish(ih);
        Hash out_h = outer_;
        out_h.add(ih, 32);
        out_h.finish(out);
    }

private:
    Hash inner_, outer_;
};

// PBKDF2-HMAC-SHA256: n bytes of key from password and salt in rounds rounds.
inline void pbkdf2(const std::string& password, const uint8_t* salt, size_t salt_n, unsigned rounds, uint8_t* out, size_t n) {
    const Hmac hmac(password.data(), password.size());
    for (uint32_t block = 1; n > 0; ++block) {
        std::string s(reinterpret_cast<const char*>(salt), salt_n);
        s += static_cast<char>(block >> 24);
        s += static_cast<char>(block >> 16);
        s += static_cast<char>(block >> 8);
        s += static_cast<char>(block);
        uint8_t u[32], t[32];
        hmac.mac(s.data(), s.size(), u);
        std::memcpy(t, u, 32);
        for (unsigned r = 1; r < rounds; ++r) {
            hmac.mac(u, 32, u);
            for (int i = 0; i < 32; ++i) t[i] ^= u[i];
        }
        const size_t k = n < 32 ? n : 32;
        std::memcpy(out, t, k);
        out += k;
        n -= k;
    }
}

// HKDF-SHA256 (RFC 5869): n bytes (at most 255 * 32) from a key, a salt (none: as the RFC's 32 zero bytes) and an
// info - the wormhole's keys (wormhole.cpp, spake2.h).
inline void hkdf(const void* key, size_t key_n, const void* salt, size_t salt_n, const void* info, size_t info_n, uint8_t* out, size_t n) {
    uint8_t prk[32], t[32];
    Hmac(salt, salt_n).mac(key, key_n, prk);
    const Hmac expand(prk, 32);
    std::string block;
    for (uint8_t i = 1; n > 0; ++i) {
        block.append(static_cast<const char*>(info), info_n);
        block += static_cast<char>(i);
        expand.mac(block.data(), block.size(), t);
        const size_t k = n < 32 ? n : 32;
        std::memcpy(out, t, k);
        out += k;
        n -= k;
        block.assign(reinterpret_cast<const char*>(t), 32);
    }
}

}   // namespace sha256
