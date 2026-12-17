// CPace (draft-irtf-cfrg-cpace-21), the cipher suite CPACE-X25519-SHA512 in its symmetric setting (neither side is
// "the first": the transcript is the ordered one) - what a match agrees its key with from the password of a local
// network (lan.cpp) and from the code of a meeting through the internet (wormhole.cpp). Two sides that know the same
// password get the same 32-byte key; one who does not know it gets one guess a try and nothing to test guesses
// against afterwards.
//
//   g    = Elligator2( SHA512( lv(DSI) | lv(password) | lv(zeros) | lv(id) | lv(sid) )[0..32) )
//                              DSI "CPace255"; the zeros fill the hash's first block; id: the draft's CI; sid: the
//                              session's id - a random nonce of each side, passed in the clear before the messages
//   Y    = X25519(y, g)        y: 32 random bytes; sent as it is, 32 bytes
//   K    = X25519(y, Y')       Y': the other side's; all zeros (Y' of low order) is refused
//   ISK  = SHA512( lv("CPace255_ISK") | lv(sid) | lv(K) | "oc" | the larger of lv(Y)|lv(AD), lv(Y')|lv(AD') | the other )
//   key  = ISK[0..32)          AD, AD': none. The key is never used as it is: its users derive theirs from it
//                              (lan_auth.h: HMAC with a label; wormhole_key.h: HKDF)
//
// lv(s) is s after its length (LEB128: one byte below 128).
//
// Why this and not SPAKE2, which it replaced: the password is in the group's generator, not added to the message
// as a multiple of a fixed point. One who could one day compute discrete logarithms (a quantum computer) and kept
// what went over the wire would, with SPAKE2, need two of them and could then try passwords at home at the cost of
// a hash each; here every password tried costs a discrete logarithm of its own - and, the generator being of this
// session's sid too, one that is of no use against another session of the same password.
//
// The field arithmetic and the ladder are x25519.h's (TweetNaCl): no table look-ups and no branches on secret data -
// the map from the password's hash to the curve included. Header-only and portable: tools/test_wormhole_crypto.cpp
// checks it natively against the draft's vectors, tools/test_wormhole_crypto.py against a second implementation.
#pragma once

#include "sha256.h"
#include "sha512.h"
#include "x25519.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace cpace {

constexpr size_t MESSAGE = 32, KEY = 32, RANDOM = 32, ISK = 64;
constexpr size_t NONCE = 16;   // a side's part of the session's id

namespace detail {
using x25519::detail::gf;
namespace f = x25519::detail;
using sha256::wipe;

constexpr const char* DSI = "CPace255";
constexpr const char* DSI_ISK = "CPace255_ISK";

// The bytes a length takes before its string (LEB128), and the string after its length.
inline size_t length_size(size_t n) {
    size_t s = 1;
    while (n >>= 7) ++s;
    return s;
}
inline void lv(std::string& o, const void* p, size_t n) {
    size_t left = n;
    do {
        const uint8_t b = static_cast<uint8_t>(left & 127);
        left >>= 7;
        o += static_cast<char>(left ? b | 128 : b);
    } while (left);
    o.append(static_cast<const char*>(p), n);
}
inline void lv(std::string& o, const std::string& s) { lv(o, s.data(), s.size()); }

// a > b as the draft orders octet strings: by the first byte that differs, the longer one when there is none.
inline bool larger(const std::string& a, const std::string& b) {
    const size_t n = a.size() < b.size() ? a.size() : b.size();
    const int c = n ? std::memcmp(a.data(), b.data(), n) : 0;
    return c ? c > 0 : a.size() > b.size();
}

// i ^ (2^252 - 3)
inline void pow2523(gf o, const gf i) {
    gf c;
    for (int a = 0; a < 16; ++a) c[a] = i[a];
    for (int a = 250; a >= 0; --a) {
        f::mul(c, c, c);
        if (a != 1) f::mul(c, c, i);
    }
    for (int a = 0; a < 16; ++a) o[a] = c[a];
    wipe(c, sizeof c);
}

// Elligator 2 on Curve25519 (RFC 9380's map_to_curve_elligator2 with Z = 2, the u coordinate alone): the point of
// the field element r, 32 bytes of which the top bit is not read. In the same time whatever r is.
//   v = -A / (1 + 2 r^2);   u = v when v^3 + A v^2 + v is a square, -v - A when it is not
inline void elligator2(uint8_t out[32], const uint8_t r_bytes[32]) {
    static const gf A = {0x6D06, 7}, one = {1}, zero = {};   // A = 486662
    gf r, t, v, w, e, other;
    f::unpack(r, r_bytes);
    f::mul(t, r, r);
    f::add(t, t, t);
    f::add(t, t, one);     // 1 + 2 r^2: never 0, 2 is not a square and -1 is
    f::inv(t, t);
    f::mul(v, A, t);
    f::sub(v, zero, v);    // v
    f::mul(t, v, v);
    f::mul(w, A, v);
    f::add(t, t, w);
    f::add(t, t, one);
    f::mul(w, t, v);       // w = v^3 + A v^2 + v
    pow2523(e, w);         // w ^ ((p - 1) / 2) = (w ^ (2^252 - 3)) ^ 4 * w^2: 1 when w is a square
    f::mul(e, e, e);
    f::mul(e, e, e);
    f::mul(t, w, w);
    f::mul(e, e, t);
    uint8_t eb[32];
    f::pack(eb, e);
    uint8_t d = eb[0] ^ 1;
    for (int i = 1; i < 32; ++i) d |= eb[i];
    const int square = 1 & ((static_cast<int>(d) - 1) >> 8);
    f::sub(other, zero, v);
    f::sub(other, other, A);   // -v - A
    f::sel(v, other, 1 - square);
    f::mul(v, v, one);         // carried, for pack
    f::pack(out, v);
    wipe(r, sizeof r); wipe(t, sizeof t); wipe(v, sizeof v); wipe(w, sizeof w); wipe(e, sizeof e);
    wipe(other, sizeof other); wipe(eb, sizeof eb);
}

// The draft's calculate_generator: the group's generator of this password, identity (CI) and session (sid).
inline void generator(const std::string& password, const std::string& id, const std::string& sid, uint8_t out[32]) {
    const size_t dsi_n = std::strlen(DSI);
    const size_t taken = 1 + length_size(password.size()) + password.size() + length_size(dsi_n) + dsi_n;
    const std::string zeros(taken < sha512::BLOCK ? sha512::BLOCK - taken : 0, '\0');
    std::string s;
    s.reserve(dsi_n + password.size() + zeros.size() + id.size() + sid.size() + 16);   // one buffer: one copy of the password to wipe
    lv(s, DSI, dsi_n);
    lv(s, password);
    lv(s, zeros);
    lv(s, id);
    lv(s, sid);
    uint8_t h[sha512::SIZE];
    sha512::digest(s.data(), s.size(), h);
    elligator2(out, h);
    wipe(s);
    wipe(h, sizeof h);
}

// The draft's ISK with the ordered transcript (transcript_oc): the same whichever side's message is called "a".
inline void isk(const std::string& sid, const uint8_t k[32], const uint8_t ya[32], const std::string& ad_a, const uint8_t yb[32],
                const std::string& ad_b, uint8_t out[ISK]) {
    std::string s, a, b;
    s.reserve(160 + sid.size() + ad_a.size() + ad_b.size());
    lv(s, DSI_ISK, std::strlen(DSI_ISK));
    lv(s, sid);
    lv(s, k, 32);
    lv(a, ya, 32);
    lv(a, ad_a);
    lv(b, yb, 32);
    lv(b, ad_b);
    s += "oc";
    const bool a_first = larger(a, b);
    s += a_first ? a : b;
    s += a_first ? b : a;
    sha512::digest(s.data(), s.size(), out);
    wipe(s);
}
}   // namespace detail

// The session's id of two sides' nonces where neither is "the first" (a meeting through the internet): the larger
// one first, so both sides make the same. Where one is (the joiner of a local network), its nonce goes first.
inline std::string ordered_sid(const std::string& a, const std::string& b) { return detail::larger(a, b) ? a + b : b + a; }

// One side of one agreement. start() once, then finish() once with the other side's message.
class Side {
public:
    Side() = default;
    Side(const Side&) = delete;
    Side& operator=(const Side&) = delete;
    ~Side() { detail::wipe(y_, sizeof y_); }

    // The message for the other side. sid: the session's id, the same on both sides and of this session alone (both
    // sides' nonces). random: RANDOM bytes nobody else knows (the caller's: BCryptGenRandom). Nothing of the password
    // is kept: it is in the message alone.
    void start(const std::string& password, const std::string& id, const std::string& sid, const uint8_t random[RANDOM], uint8_t out[MESSAGE]) {
        uint8_t g[32];
        sid_ = sid;
        detail::generator(password, id, sid_, g);
        std::memcpy(y_, random, RANDOM);
        x25519::scalarmult(mine_, y_, g);
        std::memcpy(out, mine_, MESSAGE);
        detail::wipe(g, sizeof g);   // the password's point: a guess could be tested against it
        started_ = true;
    }
    // The key from the other side's message; false when that is not one (its length, a point of low order, or our
    // own message sent back).
    bool finish(const uint8_t* in, size_t n, uint8_t key[KEY]) {
        if (!started_ || n != MESSAGE) return false;
        if (std::memcmp(in, mine_, MESSAGE) == 0) return false;
        uint8_t k[32], out[ISK];
        x25519::scalarmult(k, y_, in);
        uint8_t d = 0;
        for (int i = 0; i < 32; ++i) d |= k[i];
        const bool ok = d != 0;
        if (ok) {
            detail::isk(sid_, k, mine_, "", in, "", out);
            std::memcpy(key, out, KEY);
        }
        detail::wipe(k, sizeof k);
        detail::wipe(out, sizeof out);
        return ok;
    }

private:
    bool started_ = false;
    uint8_t y_[32] = {}, mine_[MESSAGE] = {};
    std::string sid_;
};

}   // namespace cpace
