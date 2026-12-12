// SHA-1 (FIPS 180-4) for the Hashcash stamp a Mailbox server may ask for (hashcash.h).
// Only for that: SHA-1 is broken for signatures and must protect nothing here. Written as sha256.h is, with the
// round function folded as in Steve Reid's public-domain SHA-1 in C. Header-only and portable: tools/test_sha1.cpp
// checks it natively against the standard's vectors.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace sha1 {

constexpr int SIZE = 20;

class Hash {
public:
    Hash() { reset(); }
    void reset() {
        static const uint32_t init[5] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476, 0xc3d2e1f0};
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
    void finish(uint8_t out[SIZE]) {
        const uint64_t bits = bytes_ * 8;
        const uint8_t one = 0x80, zero = 0;
        add(&one, 1);
        while (used_ != 56) add(&zero, 1);
        uint8_t len[8];
        for (int i = 0; i < 8; ++i) len[i] = static_cast<uint8_t>(bits >> (56 - 8 * i));
        add(len, 8);
        for (int i = 0; i < 5; ++i)
            for (int j = 0; j < 4; ++j) out[4 * i + j] = static_cast<uint8_t>(h_[i] >> (24 - 8 * j));
    }

private:
    static uint32_t rotl(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }
    void compress(const uint8_t* b) {
        uint32_t w[80];
        for (int i = 0; i < 16; ++i)
            w[i] = (uint32_t(b[4 * i]) << 24) | (uint32_t(b[4 * i + 1]) << 16) | (uint32_t(b[4 * i + 2]) << 8) | b[4 * i + 3];
        for (int i = 16; i < 80; ++i) w[i] = rotl(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
        uint32_t a = h_[0], bb = h_[1], c = h_[2], d = h_[3], e = h_[4];
        for (int i = 0; i < 80; ++i) {
            uint32_t f, k;
            if (i < 20) { f = d ^ (bb & (c ^ d)); k = 0x5a827999; }             // Ch
            else if (i < 40) { f = bb ^ c ^ d; k = 0x6ed9eba1; }                 // Parity
            else if (i < 60) { f = (bb & c) | (d & (bb | c)); k = 0x8f1bbcdc; }  // Maj
            else { f = bb ^ c ^ d; k = 0xca62c1d6; }
            const uint32_t t = rotl(a, 5) + f + e + k + w[i];
            e = d; d = c; c = rotl(bb, 30); bb = a; a = t;
        }
        h_[0] += a; h_[1] += bb; h_[2] += c; h_[3] += d; h_[4] += e;
    }
    uint32_t h_[5];
    uint8_t block_[64];
    size_t used_;
    uint64_t bytes_;
};

inline void digest(const void* data, size_t n, uint8_t out[SIZE]) {
    Hash h;
    h.add(data, n);
    h.finish(out);
}

}   // namespace sha1
