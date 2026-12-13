// Tests of src/LocoFix/sha1.h and src/LocoFix/hashcash.h, natively:
//   g++ -std=c++17 -O2 -fsanitize=address,undefined tools/test_hashcash.cpp -o build/test_hashcash && build/test_hashcash
// SHA-1: FIPS 180-4's examples. Hashcash: the stamp of magic-wormhole's server-protocol.md, and stamps minted here
// (three are printed, for a check by another program, such as Python's hashlib.sha1).
// With an argument, <bits>, it only times one stamp of that many bits.
#include "../src/LocoFix/hashcash.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>

static int failures = 0;

static void expect(bool ok, const char* what) {
    if (!ok) { ++failures; std::printf("FAIL %s\n", what); }
}

static std::string hex(const uint8_t* p, size_t n) {
    static const char d[] = "0123456789abcdef";
    std::string s;
    for (size_t i = 0; i < n; ++i) { s += d[p[i] >> 4]; s += d[p[i] & 15]; }
    return s;
}
static std::string sha(const std::string& s) {
    uint8_t d[sha1::SIZE];
    sha1::digest(s.data(), s.size(), d);
    return hex(d, sha1::SIZE);
}

int main(int argc, char** argv) {
    const std::string random = "NmZNF4eIbk87mqYz";
    if (argc > 1) {
        const unsigned bits = static_cast<unsigned>(std::atoi(argv[1]));
        const auto t = std::chrono::steady_clock::now();
        const std::string s = hashcash::mint(bits, "resource-string", "261210", random);
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
        std::printf("%u bits: %.1f ms  %s\n", bits, ms, s.c_str());
        return s.empty();
    }

    expect(sha("") == "da39a3ee5e6b4b0d3255bfef95601890afd80709", "sha1 empty");
    expect(sha("abc") == "a9993e364706816aba3e25717850c26c9cd0d89d", "sha1 abc");
    expect(sha("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") == "84983e441c3bd26ebaae4aa1f95129e5e54670f1",
           "sha1 448 bits");
    expect(sha(std::string(1000000, 'a')) == "34aa973cd4c4daa4f61eeb2bdbad27316534016f", "sha1 a million a");
    for (size_t piece = 1; piece <= 130; ++piece) {   // fed in pieces of every size up to 130
        const std::string s(1000, 'x');
        sha1::Hash h;
        for (size_t i = 0; i < s.size(); i += piece) h.add(s.data() + i, s.size() - i < piece ? s.size() - i : piece);
        uint8_t d[sha1::SIZE];
        h.finish(d);
        if (hex(d, sha1::SIZE) != sha(s)) { ++failures; std::printf("FAIL pieces of %zu\n", piece); }
    }

    {   // zero bits
        uint8_t d[sha1::SIZE] = {};
        expect(hashcash::zero_bits(d) == 160, "zero bits: all");
        d[0] = 0x80; expect(hashcash::zero_bits(d) == 0, "zero bits: none");
        d[0] = 0x01; expect(hashcash::zero_bits(d) == 7, "zero bits: 7");
        d[0] = 0; d[1] = 0x10; expect(hashcash::zero_bits(d) == 11, "zero bits: 11");
    }

    // the protocol's example: made by `hashcash -b 6 -m "resource-string"`; its SHA-1 is 017efc5f...
    const std::string theirs = "1:6:210723:resource-string::NmZNF4eIbk87mqYz:000003n";
    expect(sha(theirs) == "017efc5f271108195b960ae540eb9cc548b02f9d", "the example's sha1");
    expect(hashcash::check(theirs, 6, "resource-string"), "the example is a stamp");
    expect(!hashcash::check(theirs, 7, "resource-string"), "the example claims 6 bits, not 7");
    expect(!hashcash::check(theirs, 6, "another"), "another resource");
    expect(!hashcash::check("1:6:210723:resource-string::NmZNF4eIbk87mqYz:000003o", 6, "resource-string"), "another counter");
    expect(!hashcash::check("0:6:210723:resource-string::NmZNF4eIbk87mqYz:000003n", 6, "resource-string"), "version 0");
    expect(!hashcash::check("1:6:210723:resource-string::NmZNF4eIbk87mqYz", 6, "resource-string"), "six fields");
    expect(!hashcash::check(theirs + ":x", 6, "resource-string"), "eight fields");
    expect(!hashcash::check("1:x:210723:resource-string::NmZNF4eIbk87mqYz:000003n", 6, "resource-string"), "bits not a number");

    for (const unsigned bits : {0u, 1u, 6u, 12u, 16u, 20u}) {
        const std::string s = hashcash::mint(bits, "resource-string", "261210", random);
        expect(!s.empty() && hashcash::check(s, bits, "resource-string"), "a minted stamp is one");
        expect(s.compare(0, 2 + std::to_string(bits).size(), "1:" + std::to_string(bits)) == 0, "a minted stamp says its bits");
        if (bits >= 12) std::printf("minted %s\n", s.c_str());
    }

    // what cannot be asked or minted
    expect(hashcash::mint(hashcash::MAX_BITS + 1, "r", "261210", random).empty(), "too many bits");
    expect(hashcash::mint(6, "", "261210", random).empty(), "no resource");
    expect(hashcash::mint(6, "a:b", "261210", random).empty(), "a colon in the resource");
    expect(hashcash::mint(6, "a b", "261210", random).empty(), "a space in the resource");
    expect(hashcash::mint(6, std::string(hashcash::MAX_RESOURCE + 1, 'r'), "261210", random).empty(), "a long resource");
    expect(hashcash::mint(6, "r", "2612100", random).empty(), "a date of 7");
    expect(hashcash::mint(6, "r", "26121x", random).empty(), "a date with a letter");
    expect(hashcash::mint(6, "r", "261210", "short").empty(), "a short random part");
    {
        std::atomic<bool> stop(true);
        expect(hashcash::mint(hashcash::MAX_BITS, "r", "261210", random, &stop).empty(), "stopped");
    }
    {
        uint8_t bytes[hashcash::RANDOM];
        for (size_t i = 0; i < hashcash::RANDOM; ++i) bytes[i] = static_cast<uint8_t>(i * 37 + 200);
        const std::string r = hashcash::random_part(bytes);
        expect(r.size() == hashcash::RANDOM && hashcash::plain(r), "the random part");
        expect(!hashcash::mint(6, "r", "261210", r).empty(), "a stamp with it");
    }

    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures != 0;
}
