// Tests of src/LocoFix/cpace.h, secretbox.h, wormhole_key.h and sha256.h's HKDF, natively:
//   g++ -std=c++17 -O2 -fsanitize=address,undefined tools/test_wormhole_crypto.cpp -o build/test_wormhole_crypto && build/test_wormhole_crypto
// CPace's vectors are the draft's own (draft-irtf-cfrg-cpace-21, appendix B.1: CPACE-X25519-SHA512); the others were
// made by the Python libraries the `wormhole` tool runs on (PyNaCl 1.6.2, magic-wormhole 0.25.0's _key.py,
// cryptography's HKDF; RFC 5869's own cases 1 and 3). tools/test_wormhole_crypto.py runs this program with random
// values against those libraries and against a CPace of its own; for it the program takes a command:
//   cpace <password> <id> <sid hex> <random, 32 bytes hex> [<the other's message, hex>]   -> our message, then the key or REFUSED
//   seal <key hex> <nonce hex> <message hex>                                    -> the box
//   open <key hex> <box hex>                                                    -> the message or BAD
//   hkdf <key hex> <salt hex> <info hex> <n>                                    -> n bytes
#include "../src/LocoFix/cpace.h"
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
    if (c == "cpace" && argc >= 6) {
        cpace::Side s;
        uint8_t out[cpace::MESSAGE], key[cpace::KEY];
        const std::string random = unhex(argv[5]);
        if (random.size() != cpace::RANDOM) return 2;
        s.start(argv[2], argv[3], unhex(argv[4]), u8(random), out);
        std::printf("%s\n", hex(out, sizeof out).c_str());
        if (argc > 6) {
            const std::string theirs = unhex(argv[6]);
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

// 32 bytes for a side's scalar in the runs below: SHA256(seed).
static std::string entropy(char seed) {
    std::string out(32, '\0');
    sha256::digest(&seed, 1, reinterpret_cast<uint8_t*>(&out[0]));
    return out;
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

    {   // the draft's vectors (B.1): the generator, both messages, the shared point, the key of the ordered transcript
        const std::string ci = unhex("0b415f696e69746961746f720b425f726573706f6e646572"), sid = unhex("7e4b4791d6a8ef019b936c79fb7f2c57");
        const std::string ya = unhex("21b4f4bd9e64ed355c3eb676a28ebedaf6d8f17bdc365995b319097153044080");
        const std::string yb = unhex("848b0779ff415f0af4ea14df9dd1d3c29ac41d836c7808896c4eba19c51ac40a");
        const char* const isk_oc = "eef745e2f6e7ae2b1a1e53da340e777167a07fe150436648c51fb199c11f3cbabfc683a2b48e1af5881940dc398d375c"
                                   "95e6b4ae9948a45b8770de0656382be4";
        uint8_t g[32], a[32], b[32], ka[32], kb[32], isk[cpace::ISK];
        cpace::detail::generator("Password", ci, sid, g);
        expect(hex(g, 32), "d04bf6d41f6a289632a2e929fa29bebd51092512a7829fdde7d314b62f05a73f", "cpace: the draft's generator");
        x25519::scalarmult(a, u8(ya), g);
        x25519::scalarmult(b, u8(yb), g);
        expect(hex(a, 32), "1d13c89278cdadd826f6d8d7f887701430f8380ddc17611cdd6dc989ce0c9f32", "cpace: the draft's Ya");
        expect(hex(b, 32), "248cccf6d5cdc3646f0ad593f9e6cef4e69d4945f8372e623512ecea32185623", "cpace: the draft's Yb");
        x25519::scalarmult(ka, u8(ya), b);
        x25519::scalarmult(kb, u8(yb), a);
        expect(hex(ka, 32), "5b067effbdc0b2a0e1d907b21ebb25cfedb96a852179a847c37e43ee71322c6b", "cpace: the draft's K, side a");
        expect(hex(kb, 32), "5b067effbdc0b2a0e1d907b21ebb25cfedb96a852179a847c37e43ee71322c6b", "cpace: the draft's K, side b");
        cpace::detail::isk(sid, ka, a, "ADa", b, "ADb", isk);
        expect(hex(isk, sizeof isk), isk_oc, "cpace: the draft's ISK, side a");
        cpace::detail::isk(sid, kb, b, "ADb", a, "ADa", isk);
        expect(hex(isk, sizeof isk), isk_oc, "cpace: the draft's ISK, side b");
    }
    {   // the draft's strings (A.3): the order of two, lengths of one and two bytes
        using cpace::detail::larger;
        using S = std::string;
        expect(!larger(S(1, '\0'), S(2, '\0')) && larger(S(1, '\1'), S(2, '\0')) && larger(S(2, '\0'), S(1, '\0')) && !larger(S(2, '\0'), S(1, '\1')) &&
                   !larger(S("\0\1", 2), S(1, '\1')) && !larger("ABCD", "BCD") && !larger("ABCD", "ABCD"),
               "cpace: the order of strings");
        std::string s;
        cpace::detail::lv(s, "", 0);
        cpace::detail::lv(s, "1234", 4);
        cpace::detail::lv(s, std::string(127, 'a'));
        cpace::detail::lv(s, std::string(128, 'b'));
        cpace::detail::lv(s, std::string(300, 'c'));
        expect(s == S(1, '\0') + "\x04" "1234" + "\x7f" + S(127, 'a') + "\x80\x01" + S(128, 'b') + "\xac\x02" + S(300, 'c'), "cpace: lengths");
        expect(cpace::detail::length_size(0) == 1 && cpace::detail::length_size(127) == 1 && cpace::detail::length_size(128) == 2 &&
                   cpace::detail::length_size(16383) == 2 && cpace::detail::length_size(16384) == 3,
               "cpace: the size of a length");
    }
    const char* const code = "7/K3XM/9TQ4/H7WB";
    const std::string sid = unhex("000102030405060708090a0b0c0d0e0f") + unhex("f0f1f2f3f4f5f6f7f8f9fafbfcfdfeff");   // two nonces
    {   // both sides get the key of the parts put together by hand; a password of any length
        for (const std::string& password : {std::string(code), std::string(), std::string("p"), std::string(117, 'x'), std::string(118, 'x'),
                                            std::string(119, 'x'), std::string(400, 'y')}) {
            cpace::Side a, b;
            uint8_t ma[cpace::MESSAGE], mb[cpace::MESSAGE], ka[cpace::KEY], kb[cpace::KEY], g[32], want_a[32], k[32], isk[cpace::ISK];
            a.start(password, wormhole_key::APPID, sid, u8(entropy('a')), ma);
            b.start(password, wormhole_key::APPID, sid, u8(entropy('b')), mb);
            cpace::detail::generator(password, wormhole_key::APPID, sid, g);
            x25519::scalarmult(want_a, u8(entropy('a')), g);
            expect(hex(ma, sizeof ma) == hex(want_a, 32), "cpace: side a's message");
            expect(a.finish(mb, sizeof mb, ka) && b.finish(ma, sizeof ma, kb), "cpace: both finish");
            x25519::scalarmult(k, u8(entropy('a')), mb);
            cpace::detail::isk(sid, k, ma, "", mb, "", isk);
            expect(hex(ka, sizeof ka) == hex(isk, 32), "cpace: side a's key");
            expect(hex(kb, sizeof kb) == hex(isk, 32), "cpace: side b's key");
        }
    }
    {   // another password, another identity: another key
        cpace::Side a, b, c, right;
        uint8_t ma[cpace::MESSAGE], mb[cpace::MESSAGE], mc[cpace::MESSAGE], mr[cpace::MESSAGE], ka[cpace::KEY], kb[cpace::KEY], kc[cpace::KEY], kr[cpace::KEY];
        a.start(code, wormhole_key::APPID, sid, u8(entropy('a')), ma);
        b.start("7/K3XM/9TQ4/H7WC", wormhole_key::APPID, sid, u8(entropy('b')), mb);
        right.start(code, wormhole_key::APPID, sid, u8(entropy('b')), mr);
        expect(a.finish(mb, sizeof mb, ka) && b.finish(ma, sizeof ma, kb), "cpace: a wrong password still finishes");
        expect(hex(ka, 32) != hex(kb, 32), "cpace: a wrong password, other keys");
        cpace::Side a1;
        a1.start(code, wormhole_key::APPID, sid, u8(entropy('a')), ma);
        expect(a1.finish(mr, sizeof mr, kr) && hex(kr, 32) != hex(ka, 32) && hex(kr, 32) != hex(kb, 32), "cpace: not the right password's key");
        {   // another session's id: another key, and another message from the same random bytes
            cpace::Side a3, b3;
            uint8_t m3[cpace::MESSAGE], n3[cpace::MESSAGE], k3[cpace::KEY], l3[cpace::KEY];
            const std::string other = sid.substr(0, 31) + '\xfe';
            a3.start(code, wormhole_key::APPID, sid, u8(entropy('a')), m3);
            b3.start(code, wormhole_key::APPID, other, u8(entropy('b')), n3);
            expect(hex(n3, 32) != hex(mr, 32), "cpace: another session's id, another message");
            expect(a3.finish(n3, sizeof n3, k3) && b3.finish(m3, sizeof m3, l3) && hex(k3, 32) != hex(l3, 32) && hex(k3, 32) != hex(kr, 32),
                   "cpace: another session's id, other keys");
            const std::string x = unhex("0102"), y = unhex("0103");
            expect(cpace::ordered_sid(x, y) == y + x && cpace::ordered_sid(y, x) == y + x, "cpace: the session's id of two nonces, the larger first");
        }
        c.start(code, "another/app", sid, u8(entropy('b')), mc);
        cpace::Side a2;
        a2.start(code, wormhole_key::APPID, sid, u8(entropy('a')), ma);
        expect(a2.finish(mc, sizeof mc, ka) && c.finish(ma, sizeof ma, kc) && hex(ka, 32) != hex(kc, 32), "cpace: another identity, other keys");
    }
    {   // what is not the other side's message
        cpace::Side a, b;
        uint8_t ma[cpace::MESSAGE], mb[cpace::MESSAGE], k[cpace::KEY];
        a.start(code, wormhole_key::APPID, sid, u8(entropy('a')), ma);
        b.start(code, wormhole_key::APPID, sid, u8(entropy('b')), mb);
        expect(!a.finish(ma, sizeof ma, k), "cpace: our own message back");
        expect(!a.finish(mb, sizeof mb - 1, k), "cpace: a short message");
        const std::string longer = std::string("S") + std::string(reinterpret_cast<const char*>(mb), sizeof mb);
        expect(!a.finish(u8(longer), longer.size(), k), "cpace: a long message");
        // the draft's points of low order (B.1.10), on the curve and on its twist: these must be refused ...
        for (const char* low : {"0000000000000000000000000000000000000000000000000000000000000000",
                                "0100000000000000000000000000000000000000000000000000000000000000",
                                "ecffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
                                "e0eb7a7c3b41b8ae1656e3faf19fc46ada098deb9c32b1fd866205165f49b800",
                                "5f9c95bca3508c24b1d0b1559c83ef5b04445cc4581c8e86d8224eddd09f1157",
                                "edffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f",
                                "eeffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff7f"}) {
            const std::string m = unhex(low);
            expect(!a.finish(u8(m), m.size(), k), low);
        }
        // ... and these, with the top bit set or above the prime, give what the draft says
        const std::string s = unhex("af46e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449aff");
        const char* const others[][2] = {
            {"daffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff", "d8e2c776bbacd510d09fd9278b7edcd25fc5ae9adfba3b6e040e8d3b71b21806"},
            {"dbffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff", "c85c655ebe8be44ba9c0ffde69f2fe10194458d137f09bbff725ce58803cdb38"},
            {"d9ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff", "db64dafa9b8fdd136914e61461935fe92aa372cb056314e1231bc4ec12417456"},
            {"cdeb7a7c3b41b8ae1656e3faf19fc46ada098deb9c32b1fd866205165f49b880", "e062dcd5376d58297be2618c7498f55baa07d7e03184e8aada20bca28888bf7a"},
            {"4c9c95bca3508c24b1d0b1559c83ef5b04445cc4581c8e86d8224eddd09f11d7", "993c6ad11c4c29da9a56f7691fd0ff8d732e49de6250b6c2e80003ff4629a175"}};
        for (const auto& o : others) {
            uint8_t q[32];
            x25519::scalarmult(q, u8(s), u8(unhex(o[0])));
            expect(hex(q, 32), o[1], o[0]);
        }
        expect(a.finish(mb, sizeof mb, k), "cpace: the other side's message after all of those");
        cpace::Side fresh;
        expect(!fresh.finish(mb, sizeof mb, k), "cpace: finish before start");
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
    {   // codes: <nameplate>/<4 signs>/<4 signs>/<4 signs>
        expect(std::string(wormhole_key::ALPHABET).size() == 31 && wormhole_key::SIGNS == 31, "31 signs");
        expect(wormhole_key::GROUP * wormhole_key::GROUPS == 12, "12 signs a code");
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
        expect(wormhole_key::code("7", "K3XM9TQ4H7WB"), "7/K3XM/9TQ4/H7WB", "a code");
        expect(wormhole_key::code_of("7/K3XM/9TQ4/H7WB"), "7/K3XM/9TQ4/H7WB", "a code as shown");
        expect(wormhole_key::code_of("  7/k3xm/9tq4/h7wb "), "7/K3XM/9TQ4/H7WB", "a typed code");
        expect(wormhole_key::code_of("7-K3XM-9TQ4-H7WB"), "7/K3XM/9TQ4/H7WB", "typed with dashes");
        expect(wormhole_key::code_of("7 k3xm 9tq4 h7wb"), "7/K3XM/9TQ4/H7WB", "typed with spaces");
        expect(wormhole_key::code_of("123 / K3XM / 9TQ4 / H7WB"), "123/K3XM/9TQ4/H7WB", "typed with spaces round the strokes");
        expect(wormhole_key::nameplate_of("123/K3XM/9TQ4/H7WB"), "123", "a code's nameplate");
        for (const char* bad : {"", "7", "7/K3XM", "7/K3XM/9TQ4", "7/K3XM/9TQ4/H7WB/2222", "X/K3XM/9TQ4/H7WB", "7//9TQ4/H7WB", "7/K3XM/9TQ4/",
                                "/K3XM/9TQ4/H7WB", "7/K3X/M9TQ4/H7WB", "7/K3XMM/9TQ/H7WB", "7/K3XM9TQ4H7WB", "7/K3XM/9TQ4H7WB", "192.168.1.5:7790",
                                "7/K0XM/9TQ4/H7WB", "7/K1XM/9TQ4/H7WB", "7/KIXM/9TQ4/H7WB", "7/KLXM/9TQ4/H7WB", "7/KOXM/9TQ4/H7WB", "7/K3XM/9TQ4/H7W!",
                                "7/K3XM/9TQ4/H7W", "7/K3XM/9TQ4/H7WBB", "7-crossover-clockwork", "7a/K3XM/9TQ4/H7WB"})
            expect(wormhole_key::code_of(bad).empty(), bad);
        expect(wormhole_key::code_of(std::string(40, '1') + "/2222/2222/2222").size() == 55, "a nameplate of 40 digits");
        expect(wormhole_key::code_of(std::string(41, '1') + "/2222/2222/2222").empty(), "a nameplate of 41 digits");
    }

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}
