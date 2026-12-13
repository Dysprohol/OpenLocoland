// Tests of src/LocoFix/sha256.h and sha512.h, natively:
//   g++ -std=c++17 -O2 -fsanitize=address,undefined tools/test_sha256.cpp -o build/test_sha256 && build/test_sha256
// The standards' vectors (FIPS 180-4 examples for both hashes, RFC 4231 for HMAC); HKDF's are in tools/test_wormhole_crypto.cpp.
#include "../src/LocoFix/sha256.h"
#include "../src/LocoFix/sha512.h"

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

static std::string sha5(const std::string& s) {
    uint8_t d[sha512::SIZE];
    sha512::digest(s.data(), s.size(), d);
    return sha256::hex(d, sizeof d);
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
    expect(sha5(""),
           "cf83e1357eefb8bdf1542850d66d8007d620e4050b5715dc83f4a921d36ce9ce47d0d13c5d85f2b0ff8318d2877eec2f"
           "63b931bd47417a81a538327af927da3e", "sha512 empty");
    expect(sha5("abc"),
           "ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd"
           "454d4423643ce80e2a9ac94fa54ca49f", "sha512 abc");
    expect(sha5("abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmnoijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu"),
           "8e959b75dae313da8cf4f72814fc143f8f7779c6eb9f7fa17299aeadb6889018501d289e4900f7e4331b99dec4b5433a"
           "c7d329eeb6dd26545e96e55b874be909", "sha512 896 bits");
    expect(sha5(std::string(1000000, 'a')),
           "e718483d0ce769644e2e42c7bc15b4638e1f98b13b2044285632a803afa973ebde0ff244877ea60a4cb0432ce577c31b"
           "eb009c5c2c49aa2e4eadb217ad8cc09b", "sha512 a million a");
    for (size_t n : {size_t(111), size_t(112), size_t(113), size_t(127), size_t(128), size_t(129)}) {   // round the padding's edges
        static const char* const want[] = {
            "48b29a4cbcbc228753d4c3199d890fc1635480aa8b3bdf2ac9b46a7e72474e4ae1e2221984b6912e5e6ca57852bfaf83bf4ab044a94fcfa392dcfe02eb4ec501",
            "eb9510e87348870a55ce5ecce6cb6a8d6365508775215fdecb885510058deea911cf610ed10ac9f2842b0dc7004527fae838e720ce7c776600a56788930c7f11",
            "9a1cfd8be2b78ce939defb9d692f2ee1a226a9a47a5606b5c0bc36c5182719dfbd5a68473a12018a93f99f4c958098fc08a1284bff6ee5019a4511163816fee2",
            "d23de1e79a8224b24d7bceb23514ae7da27b4c6cd64571c0e6af8c77be54c1a3fc73b9f6252bc421e4e620ad461e31d8d944aedc96fcd8700b67f3035167dc1f",
            "177f95da7b08315ac10ca82f63c6c61fa4f240685528b5d0123bce97229668d647418db1423c9660d20e2493f3e33c3c4416e35a8fb8283490875578135e36bd",
            "900a2b25acf1e1367bbfe32a257bf283219dd0c0f6189af7a6086279d96fffd411ce6a33026698cfb8da83dec781a016772f401731f1ded92f342fcd59da74ad"};
        static int i = 0;
        expect(sha5(std::string(n, 'e')), want[i++], "sha512 at a block's edge");
    }
    for (size_t piece = 1; piece <= 260; ++piece) {   // fed in pieces of every size up to 260
        const std::string s(1000, 'x');
        sha512::Hash h;
        for (size_t i = 0; i < s.size(); i += piece) h.add(s.data() + i, piece < s.size() - i ? piece : s.size() - i);
        uint8_t d[sha512::SIZE];
        h.finish(d);
        if (sha256::hex(d, sizeof d) != sha5(s)) { ++failures; std::printf("FAIL sha512 pieces of %zu\n", piece); }
    }
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
