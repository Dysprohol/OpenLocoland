// Tests of src/LocoFix/x25519.h, natively:
//   g++ -std=c++17 -O2 -fsanitize=address,undefined tools/test_x25519.cpp -o build/test_x25519 && build/test_x25519
// RFC 7748's vectors: section 5.2 (two scalar multiplications, and the iteration after 1 and 1000 rounds) and
// section 6.1 (Alice's and Bob's keys and their shared secret).
#include "../src/LocoFix/x25519.h"

#include <cstdio>
#include <cstring>
#include <string>

static int failures = 0;

static void from_hex(const char* h, uint8_t out[32]) {
    for (int i = 0; i < 32; ++i) {
        unsigned v = 0;
        std::sscanf(h + 2 * i, "%2x", &v);
        out[i] = static_cast<uint8_t>(v);
    }
}
static std::string to_hex(const uint8_t* p) {
    std::string s;
    char t[3];
    for (int i = 0; i < 32; ++i) { std::snprintf(t, sizeof t, "%02x", p[i]); s += t; }
    return s;
}
static void expect(const uint8_t* got, const char* want, const char* what) {
    if (to_hex(got) != want) {
        ++failures;
        std::printf("FAIL %s:\n  got  %s\n  want %s\n", what, to_hex(got).c_str(), want);
    }
}

int main() {
    uint8_t k[32], u[32], out[32];
    from_hex("a546e36bf0527c9d3b16154b82465edd62144c0ac1fc5a18506a2244ba449ac4", k);
    from_hex("e6db6867583030db3594c1a424b15f7c726624ec26b3353b10a903a6d0ab1c4c", u);
    x25519::scalarmult(out, k, u);
    expect(out, "c3da55379de9c6908e94ea4df28d084f32eccf03491c71f754b4075577a28552", "5.2 vector 1");
    from_hex("4b66e9d4d1b4673c5ad22691957d6af5c11b6421e0ea01d42ca4169e7918ba0d", k);
    from_hex("e5210f12786811d3f4b7959d0538ae2c31dbe7106fc03c3efc4cd549c715a493", u);
    x25519::scalarmult(out, k, u);
    expect(out, "95cbde9476e8907d7aade45cb4b873f88b595a68799fa152e6f8f7647aac7957", "5.2 vector 2");

    uint8_t kk[32] = {9}, uu[32] = {9};
    for (int i = 1; i <= 1000; ++i) {
        x25519::scalarmult(out, kk, uu);
        std::memcpy(uu, kk, 32);
        std::memcpy(kk, out, 32);
        if (i == 1) expect(kk, "422c8e7a6227d7bca1350b3e2bb7279f7897b87bb6854b783c60e80311ae3079", "5.2 after 1 iteration");
    }
    expect(kk, "684cf59ba83309552800ef566f2f4d3c1c3887c49360e3875f2eb94d99532c51", "5.2 after 1000 iterations");

    uint8_t a[32], b[32], pa[32], pb[32], sa[32], sb[32];
    from_hex("77076d0a7318a57d3c16c17251b26645df4c2f87ebc0992ab177fba51db92c2a", a);
    from_hex("5dab087e624a8a4b79e17f8b83800ee66f3bb1292618b6fd1c2f8b27ff88e0eb", b);
    x25519::public_key(pa, a);
    x25519::public_key(pb, b);
    expect(pa, "8520f0098930a754748b7ddcb43ef75a0dbf3a0d26381af4eba4a98eaa9b4e6a", "6.1 Alice's public key");
    expect(pb, "de9edb7d7b7dc1b4d35b61c2ece435373f8343c85b78674dadfc7e146f882b4f", "6.1 Bob's public key");
    x25519::scalarmult(sa, a, pb);
    x25519::scalarmult(sb, b, pa);
    expect(sa, "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742", "6.1 Alice's shared secret");
    expect(sb, "4a5d9d5ba4ce2de1728e3bf480350f25e07e21c947d19e3376f09b3c1e161742", "6.1 Bob's shared secret");

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
