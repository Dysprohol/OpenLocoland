// A Hashcash stamp (version 1, hashcash.org) for a Mailbox server that asks for one before `bind`
// (magic-wormhole's server-protocol.md, "Permission to Use the Server"):
//
//   welcome      {"permission-required": {"hashcash": {"bits": 6, "resource": "resource-string"}, ...}}
//   the answer   {"type": "submit-permissions", "method": "hashcash", "stamp": "<stamp>"}
//   a stamp      1:<bits>:<date>:<resource>:<extension, empty>:<random>:<counter>
//                e.g. 1:6:210723:resource-string::NmZNF4eIbk87mqYz:000003n     (the protocol's own example)
//
// A stamp is good when the SHA-1 of its text begins with at least <bits> zero bits: the sender tries counters until
// one does, about 2^bits tries; the server checks with one hash. The bits are counted one by one, as the hashcash
// tool does (a checker that counts whole hex digits asks for no more).
//
// Header-only and portable; the caller gives the date and the random part, so tools/test_hashcash.cpp checks it
// natively.
#pragma once

#include "sha1.h"

#include <atomic>
#include <cstdint>
#include <string>

namespace hashcash {

// The most a server may ask of this game: 2^24 tries are a few seconds of one core, and a server may ask again at
// every connection (wormhole.cpp connects again up to five times). More is refused, not tried.
constexpr unsigned MAX_BITS = 24;
constexpr size_t MAX_RESOURCE = 200, RANDOM = 16;

inline unsigned zero_bits(const uint8_t d[sha1::SIZE]) {   // at the digest's start
    unsigned n = 0;
    for (int i = 0; i < sha1::SIZE; ++i) {
        if (d[i] == 0) { n += 8; continue; }
        for (uint8_t m = 0x80; !(d[i] & m); m >>= 1) ++n;
        break;
    }
    return n;
}

inline bool plain(const std::string& s, bool colon_too = false) {   // printable ASCII without spaces (and colons)
    for (const char c : s)
        if (c <= ' ' || c > '~' || (c == ':' && !colon_too)) return false;
    return true;
}

// What the server may ask for: bits within reach, a resource that can stand in a stamp.
inline bool askable(unsigned bits, const std::string& resource) {
    return bits <= MAX_BITS && !resource.empty() && resource.size() <= MAX_RESOURCE && plain(resource);
}

inline const char* alphabet() { return "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; }

// The random part from RANDOM * 6 bits of random bytes (the caller's: BCryptGenRandom in the game).
inline std::string random_part(const uint8_t bytes[RANDOM]) {
    std::string s;
    for (size_t i = 0; i < RANDOM; ++i) s += alphabet()[bytes[i] & 63];
    return s;
}

// A stamp of `bits` for `resource`. date: "YYMMDD", UTC; random: RANDOM characters of the alphabet; stop (may be
// null): set from another thread, it ends the search. "" when it cannot be asked (askable), the date or the random
// part is not one, or it was stopped.
inline std::string mint(unsigned bits, const std::string& resource, const std::string& date, const std::string& random,
                        const std::atomic<bool>* stop = nullptr) {
    if (!askable(bits, resource) || date.size() != 6 || random.size() != RANDOM || !plain(random)) return "";
    for (const char c : date)
        if (c < '0' || c > '9') return "";
    const std::string head = "1:" + std::to_string(bits) + ":" + date + ":" + resource + "::" + random + ":";
    sha1::Hash base;
    base.add(head.data(), head.size());
    for (uint64_t n = 0;; ++n) {
        if (stop && (n & 0xfff) == 0 && stop->load(std::memory_order_relaxed)) return "";
        char counter[11];   // the number in the alphabet's digits, the lowest first; 64 bits are 11 of them
        int len = 0;
        uint64_t v = n;
        do { counter[len++] = alphabet()[v & 63]; v >>= 6; } while (v);
        sha1::Hash h = base;
        h.add(counter, static_cast<size_t>(len));
        uint8_t d[sha1::SIZE];
        h.finish(d);
        if (zero_bits(d) >= bits) return head + std::string(counter, static_cast<size_t>(len));
    }
}

// Whether a stamp is one of `bits` or more for `resource` (the date is not judged). For the tests, and for a server.
inline bool check(const std::string& stamp, unsigned bits, const std::string& resource) {
    if (stamp.size() > 400 || !plain(stamp, true)) return false;
    std::string field[7];
    size_t at = 0;
    for (int i = 0; i < 7; ++i) {
        const size_t colon = stamp.find(':', at);
        if ((colon == std::string::npos) != (i == 6)) return false;
        field[i] = stamp.substr(at, colon == std::string::npos ? std::string::npos : colon - at);
        at = colon + 1;
    }
    if (field[0] != "1" || field[3] != resource) return false;
    if (field[1].empty() || field[1].size() > 3) return false;
    unsigned claimed = 0;
    for (const char c : field[1]) {
        if (c < '0' || c > '9') return false;
        claimed = claimed * 10 + static_cast<unsigned>(c - '0');
    }
    if (claimed < bits) return false;
    uint8_t d[sha1::SIZE];
    sha1::digest(stamp.data(), stamp.size(), d);
    return zero_bits(d) >= claimed;
}

}   // namespace hashcash
