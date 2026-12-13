// The wormhole client protocol's own arithmetic (magic-wormhole's
// client-protocol.md, read from its Python source): the code, the keys of the phases, the bodies of the messages -
// everything of it that needs no network, so tools/test_wormhole_crypto.cpp checks it natively against the Python
// library. wormhole.cpp is the Mailbox server's side of it.
//
//   code       <nameplate>/<4 signs>/<4 signs>/<4 signs>   the nameplate the server's; the 12 signs the host's own, each drawn
//                                                from the system's random numbers out of ALPHABET (31 signs: digits
//                                                and capitals without 0 O 1 I L, which read alike) - 31^12, 59.5 bits
//   sid        a random nonce of each side (phase "sid"), the larger first: the session's id
//   key        CPace on the code, the identity the AppID, the sid (cpace.h; phase "pake") - the two steps that are
//              not the `wormhole` tool's, which agrees its key with SPAKE2: the Mailbox server passes any phase,
//              messages it does not read
//   a body     secretbox(phase key, the message): nonce | tag | ciphertext, sent as hex
//   phase key  HKDF-SHA256(key, no salt, info "wormhole:phase:" | SHA256(side) | SHA256(phase), 32 bytes)
//   a subkey   HKDF-SHA256(key, no salt, info the purpose)
#pragma once

#include "secretbox.h"
#include "sha256.h"

#include <cstdint>
#include <string>

namespace wormhole_key {

constexpr const char* APPID = "github.com/Dysprohol/OpenLocoland/multiplayer";
constexpr size_t KEY = 32;
constexpr size_t MAX_NAMEPLATE = 40;   // the server's limit on a nameplate's digits
constexpr size_t MAX_CODE = 64;        // more than any code of ours: 40 digits would be a server's whim

// The signs of a code's secret part: none that reads as another (0 and O, 1 and I and L are left out).
constexpr char ALPHABET[] = "23456789ABCDEFGHJKMNPQRSTUVWXYZ";
constexpr size_t SIGNS = sizeof ALPHABET - 1;   // 31
constexpr size_t GROUP = 4, GROUPS = 3;         // a code's secret: three groups of four
constexpr char SEPARATOR = '/';

// A sign from a random byte, each as likely as any other: 0 when the byte is to be drawn again (248 = 8 * 31 of the
// 256 values are taken, so none of the signs comes up more often).
inline char sign_of(uint8_t random) { return random < 256 - 256 % SIGNS ? ALPHABET[random % SIGNS] : 0; }
inline bool sign(char c) {
    for (size_t i = 0; i < SIGNS; ++i)
        if (ALPHABET[i] == c) return true;
    return false;
}

// The code of a nameplate and GROUP * GROUPS signs: "7/K3XM/9TQ4/H7WB".
inline std::string code(const std::string& nameplate, const char* signs) {
    std::string c = nameplate;
    for (size_t g = 0; g < GROUPS; ++g) {
        c += SEPARATOR;
        c.append(signs + g * GROUP, GROUP);
    }
    return c;
}

inline bool digits(const std::string& s) {
    if (s.empty()) return false;
    for (const char c : s)
        if (c < '0' || c > '9') return false;
    return true;
}

// What was typed, as a code: a-z as A-Z; '/', '-' or spaces between the three parts (as it was read out or written
// down) and spaces round them. "" when it is not one - digits, then three times four signs of ALPHABET.
inline std::string code_of(const std::string& typed) {
    if (typed.size() > MAX_CODE) return "";
    std::string parts[1 + GROUPS];
    size_t part = 0;
    bool in_part = false;
    for (char ch : typed) {
        if (ch == ' ' || ch == SEPARATOR || ch == '-') {
            in_part = false;
            continue;
        }
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
        if (!in_part && !parts[0].empty() && ++part > GROUPS) return "";
        in_part = true;
        if (part == 0 ? !(ch >= '0' && ch <= '9') : !sign(ch)) return "";
        parts[part] += ch;
    }
    if (part != GROUPS || parts[0].size() > MAX_NAMEPLATE) return "";
    std::string c = parts[0];
    for (size_t g = 1; g <= GROUPS; ++g) {
        if (parts[g].size() != GROUP) return "";
        c += SEPARATOR;
        c += parts[g];
    }
    return c;
}
inline std::string nameplate_of(const std::string& code) { return code.substr(0, code.find(SEPARATOR)); }

inline void subkey(const uint8_t key[KEY], const std::string& purpose, uint8_t* out, size_t n) {
    sha256::hkdf(key, KEY, "", 0, purpose.data(), purpose.size(), out, n);
}
inline void phase_key(const uint8_t key[KEY], const std::string& side, const std::string& phase, uint8_t out[KEY]) {
    uint8_t h[32];
    std::string purpose = "wormhole:phase:";
    sha256::digest(side.data(), side.size(), h);
    purpose.append(reinterpret_cast<const char*>(h), 32);
    sha256::digest(phase.data(), phase.size(), h);
    purpose.append(reinterpret_cast<const char*>(h), 32);
    subkey(key, purpose, out, KEY);
}

inline std::string hex(const std::string& bytes) {
    return sha256::hex(reinterpret_cast<const uint8_t*>(bytes.data()), bytes.size());
}
// The bytes of lowercase or uppercase hex; false when it is not hex (out is then not to be used).
inline bool unhex(const std::string& h, std::string& out) {
    if (h.size() % 2) return false;
    out.clear();
    out.reserve(h.size() / 2);
    auto digit = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    for (size_t i = 0; i < h.size(); i += 2) {
        const int a = digit(h[i]), b = digit(h[i + 1]);
        if (a < 0 || b < 0) return false;
        out += static_cast<char>(a * 16 + b);
    }
    return true;
}

// A phase's body, as hex: `message` under the phase key of the sender's side. nonce: secretbox::NONCE random bytes.
inline std::string seal(const uint8_t key[KEY], const std::string& side, const std::string& phase, const std::string& message,
                        const uint8_t* nonce) {
    uint8_t k[KEY];
    phase_key(key, side, phase, k);
    const std::string box = secretbox::seal(message, nonce, k);
    for (size_t i = 0; i < KEY; ++i) k[i] = 0;
    return hex(box);
}
// The message of a body (hex) that `side` sent as `phase`; false when it is not one under this key.
inline bool open(const uint8_t key[KEY], const std::string& side, const std::string& phase, const std::string& body_hex, std::string& out) {
    std::string box;
    if (!unhex(body_hex, box)) return false;
    uint8_t k[KEY];
    phase_key(key, side, phase, k);
    const bool ok = secretbox::open(box, k, out);
    for (size_t i = 0; i < KEY; ++i) k[i] = 0;
    return ok;
}

}   // namespace wormhole_key
