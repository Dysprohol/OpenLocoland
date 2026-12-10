// The wormhole client protocol's own arithmetic (magic-wormhole's
// client-protocol.md, read from its Python source): the code, the keys of the phases, the bodies of the messages -
// everything of it that needs no network, so tools/test_wormhole_crypto.cpp checks it natively against the Python
// library. wormhole.cpp is the Mailbox server's side of it.
//
//   code       <nameplate>-<word>-<word>      the nameplate the server's, the words the host's (wormhole_words.h)
//   key        SPAKE2 on the code, the identity the AppID (spake2.h)
//   a body     secretbox(phase key, the message): nonce | tag | ciphertext, sent as hex
//   phase key  HKDF-SHA256(key, no salt, info "wormhole:phase:" | SHA256(side) | SHA256(phase), 32 bytes)
//   a subkey   HKDF-SHA256(key, no salt, info the purpose)
#pragma once

#include "secretbox.h"
#include "sha256.h"
#include "wormhole_words.h"

#include <cstdint>
#include <string>

namespace wormhole_key {

constexpr const char* APPID = "github.com/Dysprohol/OpenLocoland/multiplayer";
constexpr size_t KEY = 32;
constexpr size_t MAX_NAMEPLATE = 40;   // the server's limit on a nameplate's digits
constexpr size_t MAX_CODE = 64;        // more than any code of ours: 40 digits would be a server's whim

// The words of a code from two random bytes: the first from the odd list, the second from the even one, as the
// `wormhole` tool's choose_words(2).
inline std::string words(uint8_t first, uint8_t second) {
    return std::string(wormhole_words::odd()[first]) + "-" + wormhole_words::even()[second];
}

inline bool digits(const std::string& s) {
    if (s.empty()) return false;
    for (const char c : s)
        if (c < '0' || c > '9') return false;
    return true;
}

// What was typed, as a code: spaces off the ends, A-Z as a-z. "" when it is not one - <digits>-<letters>-<letters>.
inline std::string code_of(const std::string& typed) {
    size_t a = 0, b = typed.size();
    while (a < b && typed[a] == ' ') ++a;
    while (b > a && typed[b - 1] == ' ') --b;
    std::string c = typed.substr(a, b - a);
    if (c.size() > MAX_CODE) return "";
    int part = 0;
    size_t in_part = 0;
    for (char& ch : c) {
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
        if (ch == '-') {
            if (in_part == 0 || ++part > 2) return "";
            in_part = 0;
        } else if (part == 0 ? (ch >= '0' && ch <= '9') : (ch >= 'a' && ch <= 'z')) {
            ++in_part;
        } else {
            return "";
        }
    }
    if (part != 2 || in_part == 0 || c.find('-') > MAX_NAMEPLATE) return "";
    return c;
}
inline std::string nameplate_of(const std::string& code) { return code.substr(0, code.find('-')); }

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
