// The cryptography of a match of the menu (docs/dev/lockstep-design.md, sections 2 and 3), for both of its
// connections: the menu's on a local network (lan.cpp: the password) and the match's (mp.cpp: the match key the
// menu's connection - or the meeting through the internet, wormhole.cpp - left on both sides).
//
// The menu's connection (OL-LAN-4) agrees its key as the meeting through the internet does, with SPAKE2 (spake2.h):
//
//   K         = SPAKE2(password, the identity "OL-LAN-4")              32 bytes, from one message each way
//   proof     = HMAC-SHA256(K, label)                                  "OL-LAN-4 join" first, then "OL-LAN-4 host"
//   keys      = HMAC-SHA256(K, label), one each way                    AES-256-GCM keys of the records (Channel)
//   match key = HMAC-SHA256(K, "OL-LAN-4 match")
//
// Neither side sends the password, nor anything a guess of it could be tested against: one who listens learns
// nothing of it, one who takes a side's place gets one guess a connection (the proof it gets or gives is right or
// not) and nothing to try further guesses on at home. K is of this connection alone - both sides' random numbers
// are in it - so what is encrypted under it cannot be read later even by one who learns the password.
//
// The match's connection proves the match key, which is random and of one match:
//
//   T         = nonce_H | nonce_J | pub_H | pub_J                      pub_*: X25519 public keys of this connection
//   proof     = HMAC-SHA256(match key, label | T)                      "... match join" first, then "... match host"
//   secret    = X25519(own private key, the other's pub)               (x25519.h)
//   keys      = HMAC-SHA256(match key, label | secret | T), one each way
#pragma once

#include <winsock2.h>   // before windows.h (which would bring the old winsock.h)
#include <windows.h>
#include <bcrypt.h>

#include "sha256.h"
#include "x25519.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <mutex>
#include <cstring>
#include <string>

namespace lan_auth {

constexpr int PORT = 7790;          // the host's port when none is given (HOST GAME's field, JOIN GAME's address)

// The host's limits on one who connects, until it has proved the password (the menu's connection) or the match key
// (the match's): its first message within FIRST_MS of the accept, the whole handshake within HANDSHAKE_MS. The host
// takes several connections at once (a few from one address), so one who connects again and again, sends slowly or
// nothing keeps no other player out.
constexpr DWORD FIRST_MS = 5000, HANDSHAKE_MS = 15000;

// A point in time a connection's reads must finish by (each read waits only for what is left).
class Deadline {
public:
    explicit Deadline(DWORD ms) : end_(GetTickCount() + ms) {}
    // Waits until s has something to read (or is closed); false when the time is up first. With the time already up
    // it still looks once without waiting: what came while this machine stood (a window dragged, the computer asleep)
    // is read, not taken for silence.
    bool readable(SOCKET s) const {
        LONG left = static_cast<LONG>(end_ - GetTickCount());
        if (left < 0) left = 0;
        fd_set set;
        FD_ZERO(&set);
        FD_SET(s, &set);
        timeval tv = {left / 1000, (left % 1000) * 1000};
        return select(0, &set, nullptr, nullptr, &tv) > 0;
    }
    bool over() const { return static_cast<LONG>(end_ - GetTickCount()) <= 0; }

private:
    DWORD end_;
};
constexpr size_t NONCE = 16, KEY = 32;
constexpr const char* PAKE_ID = "OL-LAN-4";                 // the menu's connection (lan.cpp): SPAKE2's identity
constexpr const char* JOIN = "OL-LAN-4 join";               // its proofs, on K
constexpr const char* HOST = "OL-LAN-4 host";
constexpr const char* KEY_HOST = "OL-LAN-4 key host";       // its records' keys: the host's
constexpr const char* KEY_JOIN = "OL-LAN-4 key join";       // the joiner's
constexpr const char* MATCH = "OL-LAN-4 match";
constexpr const char* MATCH_JOIN = "OL-LAN-2 match join";   // the match's connection (mp.cpp), on the match key; unchanged since OL-LAN-2
constexpr const char* MATCH_HOST = "OL-LAN-2 match host";
constexpr const char* MATCH_KEY_HOST = "OL-LAN-2 match key host";
constexpr const char* MATCH_KEY_JOIN = "OL-LAN-2 match key join";

inline bool random(uint8_t* p, size_t n) {
    return BCryptGenRandom(nullptr, p, static_cast<ULONG>(n), BCRYPT_USE_SYSTEM_PREFERRED_RNG) == 0;
}

// HMAC(key, label | a | b); a and b may be empty.
inline void mac(const uint8_t key[KEY], const char* label, const std::string& a, const std::string& b, uint8_t out[32]) {
    std::string m = label;
    m += a;
    m += b;
    sha256::Hmac(key, KEY).mac(m.data(), m.size(), out);
    SecureZeroMemory(&m[0], m.size());
}
inline std::string bytes(const uint8_t* p, size_t n) { return std::string(reinterpret_cast<const char*>(p), n); }

// The same bytes, in a time that does not depend on where they differ.
inline bool same(const uint8_t* a, const uint8_t* b, size_t n) {
    uint8_t d = 0;
    for (size_t i = 0; i < n; ++i) d |= a[i] ^ b[i];
    return d == 0;
}

// An X25519 key pair of one connection. False: no random numbers.
inline bool key_pair(uint8_t private_key[x25519::SIZE], uint8_t public_key[x25519::SIZE]) {
    if (!random(private_key, x25519::SIZE)) return false;
    x25519::public_key(public_key, private_key);
    return true;
}
// The X25519 secret; false when it is all zeros (the other's key a point of small order: not a key).
inline bool secret(const uint8_t private_key[x25519::SIZE], const uint8_t theirs[x25519::SIZE], uint8_t out[x25519::SIZE]) {
    x25519::scalarmult(out, private_key, theirs);
    uint8_t any = 0;
    for (int i = 0; i < x25519::SIZE; ++i) any |= out[i];
    return any != 0;
}

// The records of a connection once its keys are agreed: a message is its length (2 bytes, little-endian) and the
// message encrypted with AES-256-GCM, then the 16-byte tag; the nonce is the record's number in its direction (from
// 0), the length the tag's additional data. A record changed, made up, sent again, left out or put in another order
// fails its tag. Without keys (the tests' unkeyed match) a record is the length and the message as it is.
class Channel {
public:
    static constexpr int TAG = 16;
    Channel() = default;
    Channel(const Channel&) = delete;
    Channel& operator=(const Channel&) = delete;
    ~Channel() { drop(); }

    bool on() const { return out_ != nullptr; }
    // the keys: HMAC(key, host_label / join_label | context), one each way; false: no AES-GCM. context: what makes
    // them this connection's alone when the key is not (the match's connection: its X25519 secret and transcript).
    bool start(const uint8_t key[KEY], const char* host_label, const char* join_label, const std::string& context, bool hosting) {
        uint8_t h[32], j[32];
        mac(key, host_label, context, "", h);
        mac(key, join_label, context, "", j);
        drop();
        out_ = make(hosting ? h : j);
        in_ = make(hosting ? j : h);
        SecureZeroMemory(h, sizeof h);
        SecureZeroMemory(j, sizeof j);
        sent_ = received_ = 0;
        if (!out_ || !in_) drop();
        return on();
    }
    // A message as a record, ready to send; "" when it cannot be one (empty, longer than `most`, AES-GCM failed).
    std::string seal(const void* p, size_t n, size_t most) {
        if (n == 0 || n > most || n > 0xffff) return "";
        std::string r(2, '\0');
        r[0] = static_cast<char>(n & 0xff);
        r[1] = static_cast<char>(n >> 8);
        r.append(static_cast<const char*>(p), n);
        if (on()) {
            uint8_t tag[TAG];
            if (!gcm(true, sent_++, reinterpret_cast<uint8_t*>(&r[2]), static_cast<ULONG>(n), reinterpret_cast<const uint8_t*>(r.data()), tag))
                return "";
            r.append(reinterpret_cast<const char*>(tag), TAG);
            if (spoil_next) { r[2] ^= 1; spoil_next = false; }
        }
        return r;
    }
    // How many bytes follow a record's length n.
    size_t body(unsigned n) const { return n + (on() ? TAG : 0); }
    // The message of a record from its length and body (as body() says); false when its tag is wrong.
    bool open(const uint8_t len[2], std::string& b) {
        if (!on()) return true;
        if (b.size() < TAG) return false;
        const size_t n = b.size() - TAG;
        uint8_t tag[TAG];
        std::memcpy(tag, b.data() + n, TAG);
        b.resize(n);
        return gcm(false, received_++, reinterpret_cast<uint8_t*>(&b[0]), static_cast<ULONG>(n), len, tag);
    }
    bool spoil_next = false;   // tests (LOCOFIX_MP_EVILTEST=5): the next record leaves with a changed byte

private:
    static BCRYPT_ALG_HANDLE aes() {
        static BCRYPT_ALG_HANDLE h = [] {
            BCRYPT_ALG_HANDLE a = nullptr;
            if (BCryptOpenAlgorithmProvider(&a, BCRYPT_AES_ALGORITHM, nullptr, 0) != 0) return BCRYPT_ALG_HANDLE(nullptr);
            if (BCryptSetProperty(a, BCRYPT_CHAINING_MODE, reinterpret_cast<PUCHAR>(const_cast<wchar_t*>(BCRYPT_CHAIN_MODE_GCM)),
                                  sizeof(BCRYPT_CHAIN_MODE_GCM), 0) != 0) {
                BCryptCloseAlgorithmProvider(a, 0);
                return BCRYPT_ALG_HANDLE(nullptr);
            }
            return a;
        }();
        return h;
    }
    static BCRYPT_KEY_HANDLE make(const uint8_t k[KEY]) {
        BCRYPT_KEY_HANDLE h = nullptr;
        if (!aes() || BCryptGenerateSymmetricKey(aes(), &h, nullptr, 0, const_cast<PUCHAR>(k), KEY, 0) != 0) return nullptr;
        return h;
    }
    void drop() {
        if (out_) BCryptDestroyKey(out_);
        if (in_) BCryptDestroyKey(in_);
        out_ = in_ = nullptr;
    }
    bool gcm(bool encrypt, uint64_t number, uint8_t* data, ULONG n, const uint8_t len[2], uint8_t tag[TAG]) {
        uint8_t nonce[12] = {};
        for (int i = 0; i < 8; ++i) nonce[4 + i] = static_cast<uint8_t>(number >> (8 * i));   // little-endian
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
        BCRYPT_INIT_AUTH_MODE_INFO(info);
        info.pbNonce = nonce;
        info.cbNonce = sizeof nonce;
        info.pbAuthData = const_cast<uint8_t*>(len);
        info.cbAuthData = 2;
        info.pbTag = tag;
        info.cbTag = TAG;
        ULONG done = 0;
        const NTSTATUS st = encrypt ? BCryptEncrypt(out_, data, n, &info, nullptr, 0, data, n, &done, 0)
                                    : BCryptDecrypt(in_, data, n, &info, nullptr, 0, data, n, &done, 0);
        return st == 0 && done == n;
    }
    BCRYPT_KEY_HANDLE out_ = nullptr, in_ = nullptr;
    uint64_t sent_ = 0, received_ = 0;
};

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

// A listening socket on every address at that port, ours alone (SO_EXCLUSIVEADDRUSE: Windows' SO_REUSEADDR would let
// another program bind the port beside it). The menu's game and the match's game take the same port one after the
// other, and so does HOST GAME after a match: the process before may still be ending, its connections closing. So
// while the port is "in use" (WSAEADDRINUSE) it is tried again every 250 ms for up to wait_ms - never with a weaker
// bind, which would let another program share the port again. INVALID_SOCKET when it is not ours by then; *tries
// counts the binds.
inline SOCKET listen_exclusive(unsigned short port, int backlog, DWORD wait_ms, int* tries = nullptr) {
    const DWORD start = GetTickCount();
    for (int n = 1;; ++n) {
        if (tries) *tries = n;
        SOCKET ls = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
        if (ls == INVALID_SOCKET) return ls;
        BOOL yes = TRUE;
        setsockopt(ls, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&yes), sizeof yes);
        sockaddr_in a = {};
        a.sin_family = AF_INET;
        a.sin_port = htons(port);
        a.sin_addr.s_addr = htonl(INADDR_ANY);
        if (bind(ls, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0 && listen(ls, backlog) == 0) return ls;
        const int error = WSAGetLastError();
        closesocket(ls);
        if (error != WSAEADDRINUSE || GetTickCount() - start >= wait_ms) return INVALID_SOCKET;
        Sleep(250);
    }
}

// The log's lines about strangers (no HELLO, a wrong password, too slow, dropped): one who connects again and again
// would otherwise write thousands a second to LocoFix.log, each with its file opened and closed. At most PER_SECOND
// such lines a second; the ones left out are counted, and the next line written says how many there were.
class LogGate {
public:
    static constexpr unsigned PER_SECOND = 3;
    void say(void (*log)(const char*, ...), const char* format, ...) {
        char text[512];
        va_list a;
        va_start(a, format);
        std::vsnprintf(text, sizeof text, format, a);
        va_end(a);
        unsigned skipped = 0;
        {
            std::lock_guard<std::mutex> l(mu_);
            const DWORD now = GetTickCount();
            if (now - start_ >= 1000) start_ = now, written_ = 0;
            if (written_ >= PER_SECOND) { ++held_; return; }
            ++written_;
            skipped = held_;
            held_ = 0;
        }
        if (skipped) log("%s (and %u more lines like it before it, not written)", text, skipped);
        else log("%s", text);
    }
private:
    std::mutex mu_;
    DWORD start_ = 0;
    unsigned written_ = 0, held_ = 0;
};

}   // namespace lan_auth
