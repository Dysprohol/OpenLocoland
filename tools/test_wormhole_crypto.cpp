// Tests of src/LocoFix/spake2.h, secretbox.h, wormhole_key.h and sha256.h's HKDF, natively:
//   g++ -std=c++17 -O2 -fsanitize=address,undefined tools/test_wormhole_crypto.cpp -o build/test_wormhole_crypto && build/test_wormhole_crypto
// The vectors here were made by the Python libraries the `wormhole` tool runs on (python-spake2 0.9, PyNaCl 1.6.2,
// magic-wormhole 0.25.0's _key.py, cryptography's HKDF; RFC 5869's own cases 1 and 3). tools/test_wormhole_crypto.py
// runs this program against those libraries with random values (it needs them installed); for it the program takes
// a command:
//   spake <password> <id> <random, 64 bytes hex> [<the other's message, hex>]   -> our message, then the key or REFUSED
//   seal <key hex> <nonce hex> <message hex>                                    -> the box
//   open <key hex> <box hex>                                                    -> the message or BAD
//   hkdf <key hex> <salt hex> <info hex> <n>                                    -> n bytes
#include "../src/LocoFix/spake2.h"
#include "../src/LocoFix/wormhole_key.h"

#include <cstdio>
#include <cstdlib>
#include <string>

static int failures = 0;

static std::string unhex(const std::string& h) {
    std::string s;
    if (!wormhole_key::unhex(h, s)) { std::printf("not hex: %s\n", h.c_str()); std::exit(2); }
    return s;
}
static const uint8_t* u8(const std::string& s) { return reinterpret_cast<const uint8_t*>(s.data()); }
static std::string hex(const uint8_t* p, size_t n) { return sha256::hex(p, n); }

static void expect(const std::string& got, const char* want, const char* what) {
    if (got != want) {
        ++failures;
        std::printf("FAIL %s:\n  got  %s\n  want %s\n", what, got.c_str(), want);
    }
}
static void expect(bool ok, const char* what) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}

static int command(int argc, char** argv) {
    const std::string c = argv[1];
    if (c == "spake" && argc >= 5) {
        spake2::Side s;
        uint8_t out[spake2::MESSAGE], key[spake2::KEY];
        const std::string random = unhex(argv[4]);
        if (random.size() != spake2::RANDOM) return 2;
        s.start(argv[2], argv[3], u8(random), out);
        std::printf("%s\n", hex(out, sizeof out).c_str());
        if (argc > 5) {
            const std::string theirs = unhex(argv[5]);
            if (s.finish(u8(theirs), theirs.size(), key)) std::printf("%s\n", hex(key, sizeof key).c_str());
            else std::printf("REFUSED\n");
        }
        return 0;
    }
    if (c == "seal" && argc == 5) {
        const std::string key = unhex(argv[2]), nonce = unhex(argv[3]);
        if (key.size() != secretbox::KEY || nonce.size() != secretbox::NONCE) return 2;
        std::printf("%s\n", wormhole_key::hex(secretbox::seal(unhex(argv[4]), u8(nonce), u8(key))).c_str());
        return 0;
    }
    if (c == "open" && argc == 4) {
        const std::string key = unhex(argv[2]);
        std::string m;
        if (key.size() != secretbox::KEY) return 2;
        if (secretbox::open(unhex(argv[3]), u8(key), m)) std::printf("%s\n", wormhole_key::hex(m).c_str());
        else std::printf("BAD\n");
        return 0;
    }
    if (c == "hkdf" && argc == 6) {
        const std::string key = unhex(argv[2]), salt = unhex(argv[3]), info = unhex(argv[4]);
        std::string out(static_cast<size_t>(std::atoi(argv[5])), '\0');
        sha256::hkdf(key.data(), key.size(), salt.data(), salt.size(), info.data(), info.size(), reinterpret_cast<uint8_t*>(&out[0]), out.size());
        std::printf("%s\n", wormhole_key::hex(out).c_str());
        return 0;
    }
    return 2;
}

// The 64 bytes python-spake2 drew for a side in the vectors' run: SHA256(seed | 0) | SHA256(seed | 1). The library
// reads them as a big-endian number, spake2.h as a little-endian one: reversed, they are the same scalar.
static std::string entropy(char seed) {
    std::string out(64, '\0');
    for (int i = 0; i < 2; ++i) {
        const char in[2] = {seed, static_cast<char>(i)};
        sha256::digest(in, 2, reinterpret_cast<uint8_t*>(&out[32 * i]));
    }
    return std::string(out.rbegin(), out.rend());
}

int main(int argc, char** argv) {
    if (argc > 1) return command(argc, argv);

    {   // RFC 5869, test cases 1 and 3
        const std::string ikm(22, '\x0b'), salt = unhex("000102030405060708090a0b0c"), info = unhex("f0f1f2f3f4f5f6f7f8f9");
        uint8_t out[42];
        sha256::hkdf(ikm.data(), ikm.size(), salt.data(), salt.size(), info.data(), info.size(), out, sizeof out);
        expect(hex(out, 42), "3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865", "hkdf case 1");
        sha256::hkdf(ikm.data(), ikm.size(), "", 0, "", 0, out, sizeof out);
        expect(hex(out, 42), "8da4e775a563c18f715f802a063c5a31b8a11f5c5ee1879ec3454e5f3c738d2d9d201395faa4b61a96c8", "hkdf case 3");
    }

    const char* const code = "7-crossover-clockwork";   // SPAKE2's password in python-spake2's run below: any text
    const char* const py_a = "5348279b6fbd248aa9b300d7d73f3cf2655110885ef883338126dec8915ca72461";
    const char* const py_b = "5305118ee42f6e576f16e6225295027c065e3d263f04f7fb2bb6ebf85851d873db";
    const char* const py_key = "841d0abf088257226e42c1d1ea7833c681873ac5b428368587924bb78f90d96a";
    {   // both sides of python-spake2's run, from its random bytes
        spake2::Side a, b;
        uint8_t ma[spake2::MESSAGE], mb[spake2::MESSAGE], ka[spake2::KEY], kb[spake2::KEY];
        a.start(code, wormhole_key::APPID, u8(entropy('a')), ma);
        b.start(code, wormhole_key::APPID, u8(entropy('b')), mb);
        expect(hex(ma, sizeof ma), py_a, "spake2: side a's message");
        expect(hex(mb, sizeof mb), py_b, "spake2: side b's message");
        expect(a.finish(mb, sizeof mb, ka) && b.finish(ma, sizeof ma, kb), "spake2: both finish");
        expect(hex(ka, sizeof ka), py_key, "spake2: side a's key");
        expect(hex(kb, sizeof kb), py_key, "spake2: side b's key");
    }
    {   // another password, another identity: another key
        spake2::Side a, b, c;
        uint8_t ma[spake2::MESSAGE], mb[spake2::MESSAGE], mc[spake2::MESSAGE], ka[spake2::KEY], kb[spake2::KEY], kc[spake2::KEY];
        a.start(code, wormhole_key::APPID, u8(entropy('a')), ma);
        b.start("7-crossover-clockworl", wormhole_key::APPID, u8(entropy('b')), mb);
        c.start(code, "another/app", u8(entropy('b')), mc);
        expect(a.finish(mb, sizeof mb, ka) && b.finish(ma, sizeof ma, kb), "spake2: a wrong password still finishes");
        expect(hex(ka, 32) != hex(kb, 32) && hex(ka, 32) != py_key, "spake2: a wrong password, other keys");
        spake2::Side a2;
        a2.start(code, wormhole_key::APPID, u8(entropy('a')), ma);
        expect(a2.finish(mc, sizeof mc, ka) && c.finish(ma, sizeof ma, kc) && hex(ka, 32) != hex(kc, 32), "spake2: another identity, other keys");
    }
    {   // what is not the other side's message
        spake2::Side a;
        uint8_t ma[spake2::MESSAGE], k[spake2::KEY];
        a.start(code, wormhole_key::APPID, u8(entropy('a')), ma);
        const std::string good = unhex(py_b);
        expect(!a.finish(ma, sizeof ma, k), "spake2: our own message back");
        expect(!a.finish(u8(good), good.size() - 1, k), "spake2: a short message");
        std::string m = good;
        m[0] = 'A';
        expect(!a.finish(u8(m), m.size(), k), "spake2: the side byte of another mode");
        m = "S" + std::string(1, '\x01') + std::string(31, '\0');
        expect(!a.finish(u8(m), m.size(), k), "spake2: the identity");
        m = "S" + std::string(32, '\0');
        expect(!a.finish(u8(m), m.size(), k), "spake2: a point of order 4");
        m = "S" + std::string(1, '\xec') + std::string(30, '\xff') + "\x7f";
        expect(!a.finish(u8(m), m.size(), k), "spake2: the point of order 2");
        m = "S" + std::string(1, '\xee') + std::string(30, '\xff') + "\x7f";
        expect(!a.finish(u8(m), m.size(), k), "spake2: y above the prime");
        m = good;
        m[32] = static_cast<char>(m[32] ^ 0x80);   // the same y, the other x: a point, but is it the group's? either way not a crash
        a.finish(u8(m), m.size(), k);
        spake2::Side fresh;
        expect(!fresh.finish(u8(good), good.size(), k), "spake2: finish before start");
    }

    uint8_t key[32];
    for (int i = 0; i < 32; ++i) key[i] = static_cast<uint8_t>(i);
    {   // the phases' keys and a subkey, as magic-wormhole's _key.py derives them
        uint8_t k[32];
        wormhole_key::phase_key(key, "0123456789abcdef", "version", k);
        expect(hex(k, 32), "86eeb10906fe3c0acf6e399537e825557f3d4bdaba8ff955a28e47a3d3c0fd03", "the version phase's key");
        wormhole_key::phase_key(key, "fedcba9876543210", "0", k);
        expect(hex(k, 32), "ca3e0975060c66ad0828822b60e7c9e89de16e4e0493abd394291a60c63a866d", "phase 0's key");
        wormhole_key::subkey(key, "openlocoland/match-key", k, 32);
        expect(hex(k, 32), "3a2365075a20251892b9fad131319a160c372b128237b2226e32317a3f942079", "a subkey");
    }
    {   // a body as PyNaCl's SecretBox makes it
        uint8_t nonce[secretbox::NONCE];
        for (size_t i = 0; i < sizeof nonce; ++i) nonce[i] = static_cast<uint8_t>(100 + i);
        const std::string message = "{\"app_versions\": {\"ol\": 1}}";
        const char* const box = "6465666768696a6b6c6d6e6f707172737475767778797a7ba7719fbedcb8f609836af0e466c3f7d67dde955872c311d48fafe295"
                                "db3caecf97d7a3506e1e0b7ea76c2f";
        const std::string body = wormhole_key::seal(key, "0123456789abcdef", "version", message, nonce);
        expect(body, box, "a sealed body");
        std::string back;
        expect(wormhole_key::open(key, "0123456789abcdef", "version", box, back) && back == message, "the body opens");
        expect(!wormhole_key::open(key, "0123456789abcdee", "version", box, back), "not as another side's");
        expect(!wormhole_key::open(key, "0123456789abcdef", "0", box, back), "not as another phase's");
        std::string spoiled = box;
        spoiled[spoiled.size() - 1] = spoiled[spoiled.size() - 1] == '0' ? '1' : '0';
        expect(!wormhole_key::open(key, "0123456789abcdef", "version", spoiled, back), "not when changed");
        expect(!wormhole_key::open(key, "0123456789abcdef", "version", "zz", back), "not hex");
        expect(!wormhole_key::open(key, "0123456789abcdef", "version", "6465", back), "too short");
        expect(wormhole_key::hex(secretbox::seal("", nonce, key)),
               "6465666768696a6b6c6d6e6f707172737475767778797a7bf49572d6194281e3c87fbb4e2106932c", "an empty box");
        for (size_t n : {size_t(1), size_t(31), size_t(32), size_t(33), size_t(64), size_t(65), size_t(500)}) {   // round trips
            const std::string m(n, static_cast<char>('a' + n % 26));
            expect(secretbox::open(secretbox::seal(m, nonce, key), key, back) && back == m, "a round trip");
        }
    }
    {   // codes: <nameplate>/<4 signs>/<4 signs>
        expect(std::string(wormhole_key::ALPHABET).size() == 31 && wormhole_key::SIGNS == 31, "31 signs");
        for (const char c : std::string("0O1ILol"))
            expect(!wormhole_key::sign(c), "a sign that reads as another is not in the alphabet");
        {   // every sign as likely as any other: 8 bytes each, 8 bytes drawn again
            int count[256] = {}, again = 0;
            for (int b = 0; b < 256; ++b) {
                const char c = wormhole_key::sign_of(static_cast<uint8_t>(b));
                if (c) ++count[static_cast<uint8_t>(c)];
                else ++again;
            }
            bool even = again == 8;
            for (size_t i = 0; i < wormhole_key::SIGNS; ++i) even = even && count[static_cast<uint8_t>(wormhole_key::ALPHABET[i])] == 8;
            expect(even, "sign_of: 8 bytes a sign, 8 drawn again");
        }
        expect(wormhole_key::code("7", "K3XM9TQ4"), "7/K3XM/9TQ4", "a code");
        expect(wormhole_key::code_of("7/K3XM/9TQ4"), "7/K3XM/9TQ4", "a code as shown");
        expect(wormhole_key::code_of("  7/k3xm/9tq4 "), "7/K3XM/9TQ4", "a typed code");
        expect(wormhole_key::code_of("7-K3XM-9TQ4"), "7/K3XM/9TQ4", "typed with dashes");
        expect(wormhole_key::code_of("7 k3xm 9tq4"), "7/K3XM/9TQ4", "typed with spaces");
        expect(wormhole_key::code_of("123 / K3XM / 9TQ4"), "123/K3XM/9TQ4", "typed with spaces round the strokes");
        expect(wormhole_key::nameplate_of("123/K3XM/9TQ4"), "123", "a code's nameplate");
        for (const char* bad : {"", "7", "7/K3XM", "7/K3XM/9TQ4/2222", "X/K3XM/9TQ4", "7//9TQ4", "7/K3XM/", "/K3XM/9TQ4", "7/K3X/M9TQ4",
                                "7/K3XMM/9TQ", "7/K3XM9TQ4", "192.168.1.5:7790", "7/K0XM/9TQ4", "7/K1XM/9TQ4", "7/KIXM/9TQ4", "7/KLXM/9TQ4",
                                "7/KOXM/9TQ4", "7/K3XM/9TQ!", "7-crossover-clockwork", "7a/K3XM/9TQ4"})
            expect(wormhole_key::code_of(bad).empty(), bad);
        expect(wormhole_key::code_of(std::string(40, '1') + "/2222/2222").size() == 50, "a nameplate of 40 digits");
        expect(wormhole_key::code_of(std::string(41, '1') + "/2222/2222").empty(), "a nameplate of 41 digits");
    }

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}
