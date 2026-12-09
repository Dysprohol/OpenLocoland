// The game's password in a LAN match (docs/dev/lockstep-design.md, section 2): both sides prove they know it, neither sends it nor
// anything an onlooker could replay. Used by the menu's connection (lan.cpp: the password itself, through PBKDF2)
// and by the match's (mp.cpp: the match key the menu's handshake left on both sides).
//
//   K         = PBKDF2-HMAC-SHA256(password, salt, ROUNDS)                 32 bytes; salt: the host's, 16 random bytes
//   proof     = HMAC-SHA256(K, label | salt | nonce_host | nonce_join)    label "OL-LAN-1 join" / "OL-LAN-1 host"
//   match key = HMAC-SHA256(K, "OL-LAN-1 match" | salt | nonce_host | nonce_join)
//   (the match's connection, mp.cpp, has nonces and X25519 keys of its own: its proofs and the AES-GCM keys of its
//   records are HMACs of the match key over them, docs/dev/lockstep-design.md section 3)
//
// The joiner proves first; the host answers with its own proof only to a right one.
#pragma once

#include <windows.h>
#include <bcrypt.h>

#include "sha256.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace lan_auth {

constexpr int PORT = 7790;          // the host's port when none is given (HOST GAME's field, JOIN GAME's address)
constexpr unsigned ROUNDS = 600000;   // PBKDF2's: fixed by the protocol's version (OL-LAN-1)
constexpr size_t SALT = 16, NONCE = 16, KEY = 32;
constexpr const char* JOIN = "OL-LAN-1 join";
constexpr const char* HOST = "OL-LAN-1 host";
constexpr const char* MATCH = "OL-LAN-1 match";
constexpr const char* MATCH_JOIN = "OL-LAN-1 match join";   // the match's connection (mp.cpp), on the match key
constexpr const char* MATCH_HOST = "OL-LAN-1 match host";
constexpr const char* MATCH_KEY_HOST = "OL-LAN-1 match key host";   // the AES-GCM key of the host's records (mp.cpp)
constexpr const char* MATCH_KEY_JOIN = "OL-LAN-1 match key join";   // the joiner's

inline bool random(uint8_t* p, size_t n) {
    return BCryptGenRandom(nullptr, p, static_cast<ULONG>(n), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}

inline void derive(const std::string& password, const uint8_t salt[SALT], uint8_t key[KEY]) {
    sha256::pbkdf2(password, salt, SALT, ROUNDS, key, KEY);
}

// HMAC(key, label | salt | nonce_host | nonce_join); salt may be nullptr (the match's connection: none).
inline void proof(const uint8_t key[KEY], const char* label, const uint8_t* salt, const uint8_t nonce_host[NONCE],
                  const uint8_t nonce_join[NONCE], uint8_t out[32]) {
    std::string m = label;
    if (salt) m.append(reinterpret_cast<const char*>(salt), SALT);
    m.append(reinterpret_cast<const char*>(nonce_host), NONCE);
    m.append(reinterpret_cast<const char*>(nonce_join), NONCE);
    sha256::Hmac(key, KEY).mac(m.data(), m.size(), out);
}

// The same bytes, in a time that does not depend on where they differ.
inline bool same(const uint8_t* a, const uint8_t* b, size_t n) {
    uint8_t d = 0;
    for (size_t i = 0; i < n; ++i) d |= a[i] ^ b[i];
    return d == 0;
}

inline std::string hex(const uint8_t* p, size_t n) { return sha256::hex(p, n); }
inline bool unhex(const std::string& s, uint8_t* out, size_t n) {
    if (s.size() != 2 * n) return false;
    auto v = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; };
    for (size_t i = 0; i < n; ++i) {
        const int hi = v(s[2 * i]), lo = v(s[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        out[i] = static_cast<uint8_t>(hi << 4 | lo);
    }
    return true;
}

}   // namespace lan_auth
