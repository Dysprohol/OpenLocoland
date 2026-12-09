// Tests of src/LocoFix/sha256.h, natively:
//   g++ -std=c++17 -O2 -fsanitize=address,undefined tools/test_sha256.cpp -o build/test_sha256 && build/test_sha256
// The standards' vectors (FIPS 180-4 examples, RFC 4231 for HMAC, RFC 7914 section 11 for PBKDF2) and one at the LAN
// handshake's rounds (lan_auth.h): "password1" with the salt 00..0f, as Python's hashlib.pbkdf2_hmac computes it.
#include "../src/LocoFix/sha256.h"

#include <cstdio>
#include <cstring>
#include <string>

static int failures = 0;

static void expect(const std::string& got, const char* want, const char* what) {
    if (got != want) {
        ++failures;
        std::printf("FAIL %s:\n  got  %s\n  want %s\n", what, got.c_str(), want);
    }
}

static std::string sha(const std::string& s) {
    uint8_t d[32];
    sha256::digest(s.data(), s.size(), d);
    return sha256::hex(d, 32);
}

int main() {
    expect(sha(""), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855", "sha256 empty");
    expect(sha("abc"), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad", "sha256 abc");
    expect(sha("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
           "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1", "sha256 448 bits");
    expect(sha(std::string(1000000, 'a')), "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0", "sha256 a million a");
    // fed in pieces of every size up to 130
    for (size_t piece = 1; piece <= 130; ++piece) {
        const std::string s(1000, 'x');
        sha256::Hash h;
        for (size_t i = 0; i < s.size(); i += piece) h.add(s.data() + i, s.size() - i < piece ? s.size() - i : piece);
        uint8_t d[32];
        h.finish(d);
        if (sha256::hex(d, 32) != sha(s)) { ++failures; std::printf("FAIL pieces of %zu\n", piece); }
    }
    {   // RFC 4231 test cases 1 and 6 (a key longer than a block)
        uint8_t d[32];
        const std::string key1(20, '\x0b');
        sha256::Hmac(key1.data(), key1.size()).mac("Hi There", 8, d);
        expect(sha256::hex(d, 32), "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7", "hmac case 1");
        const std::string key6(131, '\xaa');
        const std::string m6 = "Test Using Larger Than Block-Size Key - Hash Key First";
        sha256::Hmac(key6.data(), key6.size()).mac(m6.data(), m6.size(), d);
        expect(sha256::hex(d, 32), "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54", "hmac case 6");
    }
    {   // RFC 7914 section 11: PBKDF2-HMAC-SHA256
        uint8_t k[64];
        sha256::pbkdf2("passwd", reinterpret_cast<const uint8_t*>("salt"), 4, 1, k, 64);
        expect(sha256::hex(k, 64),
               "55ac046e56e3089fec1691c22544b605f94185216dde0465e68b9d57c20dacbc49ca9cccf179b645991664b39d77ef317c71b845b1e30bd509112041d3a19783",
               "pbkdf2 rfc 7914, 1 round");
        sha256::pbkdf2("Password", reinterpret_cast<const uint8_t*>("NaCl"), 4, 80000, k, 64);
        expect(sha256::hex(k, 64),
               "4ddcd8f60b98be21830cee5ef22701f9641a4418d04c0414aeff08876b34ab56a1d425a1225833549adb841b51c9b3176a272bdebba1d078478f62b397f33c8d",
               "pbkdf2 rfc 7914, 80000 rounds");
    }
    {   // PBKDF2 at lan_auth::ROUNDS
        uint8_t salt[16], k[32];
        for (int i = 0; i < 16; ++i) salt[i] = static_cast<uint8_t>(i);
        sha256::pbkdf2("password1", salt, 16, 600000, k, 32);
        expect(sha256::hex(k, 32), "b2631bcb83aa611b57e47ea28d7eb33ded59c50e67d6f5c171bbedeb050c2265", "pbkdf2 600000 rounds");
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
