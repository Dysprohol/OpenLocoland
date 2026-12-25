// The zip writer (zip_write.h). Until 649 the exchange's deflate was a greedy LZ77 written with the fixed Huffman codes
// only: a 4096 x 3072 map's painted ground (about 50 MB) packed to about 19 MB, where zlib makes about 14.5. This one
// is the deflate every packer writes (the same stream format, and the same reader reads it): hash chains over the
// 32 KB window, a match taken only when the next byte does not start a longer one (lazy matching), and each block of at
// most 16384 symbols written with the codes that make it smallest - its own Huffman codes (dynamic), the fixed codes,
// or the bytes stored as they are.
#include "zip_write.h"

#include <algorithm>
#include <cstring>

namespace zipfile {
namespace {

constexpr int WINDOW = 32768;                 // the farthest a match reaches back (deflate's largest distance)
constexpr int MIN_MATCH = 3, MAX_MATCH = 258;
constexpr int HASH_BITS = 16;
constexpr int PREV_MASK = 0xffff;             // the chains' table holds the last 64 KB of positions: no slot of the window reused
// candidates tried at most for one position (a quarter after a good match), and a match this long: a shorter search after
// it / no search for a longer one / taken at once. zlib's level 6 tries 128 and takes 128 at once: on a 4096 x 3072
// painted ground (50 MB) that packed 1 % smaller than these and took up to twice the time of the old packer; these take
// about its time (2 s on a desktop computer of 2026).
constexpr int CHAIN = 64;
constexpr int GOOD = 8, LAZY = 16, NICE = 64;
constexpr size_t TOO_FAR = 4096;              // a match of 3 bytes farther back than this costs more than its 3 literals
constexpr size_t BLOCK_SYMBOLS = 16384;       // symbols of one block: its codes follow the data's changes
constexpr int LIT_CODES = 286, DIST_CODES = 30, LEN_CODES = 19;
const int ORDER[LEN_CODES] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};

// ---- bits, least significant first ----

struct Bits {
    std::string& out;
    uint64_t buf = 0;
    int n = 0;
    explicit Bits(std::string& o) : out(o) {}
    void put(uint32_t v, int len) {   // len <= 31
        buf |= static_cast<uint64_t>(v) << n;
        n += len;
        if (n >= 32) {
            const char b[4] = {static_cast<char>(buf), static_cast<char>(buf >> 8), static_cast<char>(buf >> 16), static_cast<char>(buf >> 24)};
            out.append(b, 4);
            buf >>= 32;
            n -= 32;
        }
    }
    void align() {   // the rest of the byte filled with zeros
        while (n > 0) {
            out.push_back(static_cast<char>(buf));
            buf >>= 8;
            n -= 8;
        }
        buf = 0;
        n = 0;
    }
};

// ---- Huffman codes ----

// The code lengths of `freq` (n symbols, at least two counted): a Huffman code, its longest code at most `limit` bits -
// when a code is longer, the counts are halved (none counted drops to nothing) and the code built again, until it fits.
// The code is always complete (every reader accepts it: zlib refuses an incomplete one).
void code_lengths(const uint32_t* freq, int n, int limit, uint8_t* len) {
    std::vector<uint32_t> f(freq, freq + n);
    std::vector<int> leaves, parent;
    std::vector<uint64_t> weight;
    for (;;) {
        leaves.clear();
        for (int s = 0; s < n; ++s)
            if (f[s]) leaves.push_back(s);
        std::stable_sort(leaves.begin(), leaves.end(), [&](int a, int b) { return f[a] < f[b]; });
        const int m = static_cast<int>(leaves.size());
        std::fill(len, len + n, static_cast<uint8_t>(0));
        if (m == 1) {
            len[leaves[0]] = 1;
            return;
        }
        // nodes 0 .. m-1 the leaves by weight, m .. 2m-2 the joined ones in the order made (their weights rise, so two
        // queues give the two lightest)
        weight.assign(2 * m - 1, 0);
        parent.assign(2 * m - 1, -1);
        for (int k = 0; k < m; ++k) weight[k] = f[leaves[k]];
        int a = 0, b = m;
        for (int made = m; made < 2 * m - 1; ++made) {
            int two[2];
            for (int& t : two) t = (a < m && (b >= made || weight[a] <= weight[b])) ? a++ : b++;
            weight[made] = weight[two[0]] + weight[two[1]];
            parent[two[0]] = parent[two[1]] = made;
        }
        std::vector<int> depth(2 * m - 1, 0);
        int longest = 0;
        for (int k = 2 * m - 3; k >= 0; --k) {
            depth[k] = depth[parent[k]] + 1;
            if (k < m) longest = std::max(longest, depth[k]);
        }
        if (longest <= limit) {
            for (int k = 0; k < m; ++k) len[leaves[k]] = static_cast<uint8_t>(depth[k]);
            return;
        }
        for (uint32_t& v : f)
            if (v) v = (v + 1) / 2;
    }
}

// The canonical codes of the lengths (RFC 1951 3.2.2), bit-reversed: written least significant bit first.
void make_codes(const uint8_t* len, int n, uint16_t* code) {
    int count[16] = {}, next[16] = {};
    for (int s = 0; s < n; ++s) ++count[len[s]];
    count[0] = 0;
    for (int bits = 1, c = 0; bits < 16; ++bits) next[bits] = c = (c + count[bits - 1]) << 1;
    for (int s = 0; s < n; ++s) {
        if (!len[s]) {
            code[s] = 0;
            continue;
        }
        const int c = next[len[s]]++;
        int r = 0;
        for (int k = 0; k < len[s]; ++k) r |= ((c >> k) & 1) << (len[s] - 1 - k);
        code[s] = static_cast<uint16_t>(r);
    }
}

// At least two symbols counted: a code of one symbol is incomplete, and some readers refuse it.
void two_symbols(uint32_t* freq, int n) {
    int used = 0;
    for (int s = 0; s < n; ++s) used += freq[s] != 0;
    for (int s = 0; s < n && used < 2; ++s)
        if (!freq[s]) {
            freq[s] = 1;
            ++used;
        }
}

// ---- the codes of lengths and distances ----

struct Tables {
    uint8_t length_code[MAX_MATCH + 1];   // a match's length -> its code 0..28 (symbol 257 + code)
    uint8_t dist_code[WINDOW + 1];        // a distance -> its code 0..29
    uint8_t fixed_lit[288], fixed_dist[DIST_CODES];
    uint16_t fixed_lit_code[288], fixed_dist_code[DIST_CODES];
    Tables() {
        for (int l = MIN_MATCH, k = 0; l <= MAX_MATCH; ++l) {
            while (k < 28 && LENGTH_BASE[k + 1] <= l) ++k;
            length_code[l] = static_cast<uint8_t>(k);
        }
        for (int d = 1, k = 0; d <= WINDOW; ++d) {
            while (k < 29 && DIST_BASE[k + 1] <= d) ++k;
            dist_code[d] = static_cast<uint8_t>(k);
        }
        for (int s = 0; s < 288; ++s) fixed_lit[s] = static_cast<uint8_t>(s < 144 ? 8 : s < 256 ? 9 : s < 280 ? 7 : 8);
        for (uint8_t& d : fixed_dist) d = 5;
        make_codes(fixed_lit, 288, fixed_lit_code);
        make_codes(fixed_dist, DIST_CODES, fixed_dist_code);
    }
};

const Tables& tables() {
    static const Tables t;
    return t;
}

// One symbol of LZ77: a literal byte (dist 0) or a match of `value` bytes `dist` back.
struct Token {
    uint16_t value, dist;
};

// ---- blocks ----

// The tokens' symbols written with the given codes, and the end of the block.
void write_tokens(Bits& w, const std::vector<Token>& tokens, const uint8_t* lit_len, const uint16_t* lit_code,
                  const uint8_t* dist_len, const uint16_t* dist_code) {
    const Tables& t = tables();
    for (const Token& k : tokens) {
        if (!k.dist) {
            w.put(lit_code[k.value], lit_len[k.value]);
            continue;
        }
        const int lc = t.length_code[k.value], dc = t.dist_code[k.dist];
        w.put(lit_code[257 + lc], lit_len[257 + lc]);
        if (LENGTH_EXTRA[lc]) w.put(k.value - LENGTH_BASE[lc], LENGTH_EXTRA[lc]);
        w.put(dist_code[dc], dist_len[dc]);
        if (DIST_EXTRA[dc]) w.put(k.dist - DIST_BASE[dc], DIST_EXTRA[dc]);
    }
    w.put(lit_code[256], lit_len[256]);
}

// One block of `tokens`, which stand for the `raw` bytes: dynamic codes, fixed codes or stored, the smallest.
void write_block(Bits& w, const std::vector<Token>& tokens, const unsigned char* raw, size_t raw_len, bool last) {
    const Tables& t = tables();
    uint32_t lit[LIT_CODES] = {}, dist[DIST_CODES] = {};
    uint64_t extra = 0;   // the extra bits of the lengths and distances, the same in either code
    for (const Token& k : tokens) {
        if (!k.dist) {
            ++lit[k.value];
            continue;
        }
        const int lc = t.length_code[k.value], dc = t.dist_code[k.dist];
        ++lit[257 + lc];
        ++dist[dc];
        extra += LENGTH_EXTRA[lc] + DIST_EXTRA[dc];
    }
    lit[256] = 1;

    // dynamic: the codes of this block
    uint32_t lit_b[LIT_CODES], dist_b[DIST_CODES];
    std::copy(lit, lit + LIT_CODES, lit_b);
    std::copy(dist, dist + DIST_CODES, dist_b);
    two_symbols(lit_b, LIT_CODES);
    two_symbols(dist_b, DIST_CODES);
    uint8_t lit_len[LIT_CODES], dist_len[DIST_CODES];
    code_lengths(lit_b, LIT_CODES, 15, lit_len);
    code_lengths(dist_b, DIST_CODES, 15, dist_len);
    int hlit = LIT_CODES, hdist = DIST_CODES;
    while (hlit > 257 && !lit_len[hlit - 1]) --hlit;
    while (hdist > 1 && !dist_len[hdist - 1]) --hdist;
    // the code lengths of both, run-length coded (16: the last length 3-6 times, 17: 3-10 zeros, 18: 11-138 zeros)
    uint8_t all[LIT_CODES + DIST_CODES];
    std::copy(lit_len, lit_len + hlit, all);
    std::copy(dist_len, dist_len + hdist, all + hlit);
    const int total = hlit + hdist;
    struct Run {
        uint8_t sym, extra;
    };
    std::vector<Run> runs;
    for (int i = 0; i < total;) {
        const uint8_t v = all[i];
        int run = 1;
        while (i + run < total && all[i + run] == v) ++run;
        i += run;
        if (!v) {
            while (run >= 11) {
                const int r = std::min(run, 138);
                runs.push_back({18, static_cast<uint8_t>(r - 11)});
                run -= r;
            }
            if (run >= 3) {
                runs.push_back({17, static_cast<uint8_t>(run - 3)});
                run = 0;
            }
            while (run--) runs.push_back({0, 0});
        } else {
            runs.push_back({v, 0});
            --run;
            while (run >= 3) {
                const int r = std::min(run, 6);
                runs.push_back({16, static_cast<uint8_t>(r - 3)});
                run -= r;
            }
            while (run--) runs.push_back({v, 0});
        }
    }
    uint32_t len_freq[LEN_CODES] = {};
    for (const Run& r : runs) ++len_freq[r.sym];
    uint32_t len_b[LEN_CODES];
    std::copy(len_freq, len_freq + LEN_CODES, len_b);
    two_symbols(len_b, LEN_CODES);
    uint8_t len_len[LEN_CODES];
    code_lengths(len_b, LEN_CODES, 7, len_len);
    int hclen = LEN_CODES;
    while (hclen > 4 && !len_len[ORDER[hclen - 1]]) --hclen;

    uint64_t dynamic_bits = 3 + 5 + 5 + 4 + 3 * hclen + extra, fixed_bits = 3 + extra;
    for (int s = 0; s < LEN_CODES; ++s) dynamic_bits += static_cast<uint64_t>(len_freq[s]) * len_len[s];
    for (const Run& r : runs) dynamic_bits += r.sym == 16 ? 2 : r.sym == 17 ? 3 : r.sym == 18 ? 7 : 0;
    for (int s = 0; s < LIT_CODES; ++s) {
        dynamic_bits += static_cast<uint64_t>(lit[s]) * lit_len[s];
        fixed_bits += static_cast<uint64_t>(lit[s]) * t.fixed_lit[s];
    }
    for (int s = 0; s < DIST_CODES; ++s) {
        dynamic_bits += static_cast<uint64_t>(dist[s]) * dist_len[s];
        fixed_bits += static_cast<uint64_t>(dist[s]) * 5;
    }
    const size_t pieces = raw_len ? (raw_len + 65534) / 65535 : 1;
    const uint64_t stored_bits = static_cast<uint64_t>(raw_len) * 8 + pieces * (3 + 7 + 32);

    if (stored_bits < dynamic_bits && stored_bits < fixed_bits) {
        // the bytes as they are, in pieces of at most 65535
        size_t at = 0;
        for (size_t k = 0; k < pieces; ++k) {
            const size_t len = std::min<size_t>(raw_len - at, 65535);
            w.put(last && k + 1 == pieces ? 1 : 0, 1);
            w.put(0, 2);
            w.align();
            const char head[4] = {static_cast<char>(len), static_cast<char>(len >> 8), static_cast<char>(~len), static_cast<char>(~len >> 8)};
            w.out.append(head, 4);
            w.out.append(reinterpret_cast<const char*>(raw + at), len);
            at += len;
        }
    } else if (fixed_bits <= dynamic_bits) {
        w.put(last ? 1 : 0, 1);
        w.put(1, 2);
        write_tokens(w, tokens, t.fixed_lit, t.fixed_lit_code, t.fixed_dist, t.fixed_dist_code);
    } else {
        w.put(last ? 1 : 0, 1);
        w.put(2, 2);
        w.put(hlit - 257, 5);
        w.put(hdist - 1, 5);
        w.put(hclen - 4, 4);
        for (int k = 0; k < hclen; ++k) w.put(len_len[ORDER[k]], 3);
        uint16_t len_code[LEN_CODES], lit_code[LIT_CODES], dist_code[DIST_CODES];
        make_codes(len_len, LEN_CODES, len_code);
        make_codes(lit_len, LIT_CODES, lit_code);
        make_codes(dist_len, DIST_CODES, dist_code);
        for (const Run& r : runs) {
            w.put(len_code[r.sym], len_len[r.sym]);
            if (r.sym == 16) w.put(r.extra, 2);
            else if (r.sym == 17) w.put(r.extra, 3);
            else if (r.sym == 18) w.put(r.extra, 7);
        }
        write_tokens(w, tokens, lit_len, lit_code, dist_len, dist_code);
    }
}

// ---- LZ77 ----

struct Matcher {
    const unsigned char* p;
    size_t n;
    std::vector<int32_t> head, prev;
    Matcher(const unsigned char* data, size_t size) : p(data), n(size), head(size_t(1) << HASH_BITS, -1), prev(PREV_MASK + 1, -1) {}

    uint32_t hash(size_t i) const {
        const uint32_t v = p[i] | static_cast<uint32_t>(p[i + 1]) << 8 | static_cast<uint32_t>(p[i + 2]) << 16;
        return (v * 0x9e3779b1u) >> (32 - HASH_BITS);
    }
    // Position i put at the head of its chain; the position that was there before (-1: none).
    int32_t insert(size_t i) {
        if (i + MIN_MATCH > n) return -1;
        const uint32_t h = hash(i);
        const int32_t before = head[h];
        prev[i & PREV_MASK] = before;
        head[h] = static_cast<int32_t>(i);
        return before;
    }
    // How many bytes from `a` and `b` (a < b) are equal, at most `limit`.
    int same(const unsigned char* a, const unsigned char* b, int limit) const {
        int l = 0;
        while (l + 4 <= limit) {
            uint32_t x, y;
            std::memcpy(&x, a + l, 4);
            std::memcpy(&y, b + l, 4);
            if (x != y) break;
            l += 4;
        }
        while (l < limit && a[l] == b[l]) ++l;
        return l;
    }
    // The longest match for position i longer than `shorter` along the chain from `cand` (0: none longer), its distance in `dist`.
    int longest(size_t i, int32_t cand, int chain, int shorter, size_t& dist) const {
        const int limit = static_cast<int>(std::min<size_t>(MAX_MATCH, n - i));
        int best = std::max(shorter, MIN_MATCH - 1), found = 0;
        if (best >= limit) return 0;
        const int nice = std::min(NICE, limit);
        const unsigned char* cur = p + i;
        while (cand >= 0 && i - static_cast<size_t>(cand) <= static_cast<size_t>(WINDOW) && chain-- > 0) {
            const unsigned char* m = p + cand;
            if (m[best] == cur[best] && m[0] == cur[0] && m[1] == cur[1]) {
                const int l = same(m, cur, limit);
                if (l > best) {
                    best = found = l;
                    dist = i - static_cast<size_t>(cand);
                    if (l >= nice) break;
                }
            }
            const int32_t next = prev[cand & PREV_MASK];
            if (next >= cand) break;
            cand = next;
        }
        return found;
    }
};

}  // namespace

std::string deflate(const std::string& d) {
    std::string out;
    Bits w(out);
    const size_t n = d.size();
    if (!n) {   // one fixed block with its end only
        w.put(1, 1);
        w.put(1, 2);
        w.put(0, 7);
        w.align();
        return out;
    }
    out.reserve(n / 4 + 1024);
    const unsigned char* p = reinterpret_cast<const unsigned char*>(d.data());
    Matcher mt(p, n);
    std::vector<Token> tokens;
    tokens.reserve(BLOCK_SYMBOLS);
    size_t block_start = 0, done = 0;   // the bytes the tokens of the block stand for: [block_start, done)
    auto add = [&](Token k, size_t covers) {
        if (tokens.size() == BLOCK_SYMBOLS) {   // a full block goes out before the next symbol: the last one is never empty
            write_block(w, tokens, p + block_start, done - block_start, false);
            tokens.clear();
            block_start = done;
        }
        tokens.push_back(k);
        done += covers;
    };
    // lazy matching: the match found at i-1 waits one byte; when i starts a longer one, i-1 goes as a literal instead
    int prev_len = 0;
    size_t prev_dist = 0;
    bool waiting = false;   // the byte i-1 is not written yet
    size_t i = 0;
    while (i < n) {
        const int32_t cand = mt.insert(i);
        int len = 0;
        size_t dist = 0;
        if (cand >= 0 && prev_len < LAZY && i - static_cast<size_t>(cand) <= static_cast<size_t>(WINDOW)) {
            len = mt.longest(i, cand, prev_len >= GOOD ? CHAIN / 4 : CHAIN, prev_len, dist);
            if (len == MIN_MATCH && dist > TOO_FAR) len = 0;
        }
        if (prev_len >= MIN_MATCH && len <= prev_len) {
            add({static_cast<uint16_t>(prev_len), static_cast<uint16_t>(prev_dist)}, prev_len);
            const size_t end = i - 1 + prev_len;
            for (size_t k = i + 1; k < end; ++k) mt.insert(k);
            i = end;
            prev_len = 0;
            waiting = false;
        } else {
            if (waiting) add({p[i - 1], 0}, 1);
            waiting = true;
            prev_len = len;
            prev_dist = dist;
            ++i;
        }
    }
    if (waiting) add({p[n - 1], 0}, 1);
    write_block(w, tokens, p + block_start, done - block_start, true);
    w.align();
    return out;
}

// ---- zip ----

namespace {
void put16(std::string& d, uint32_t v) {
    const char b[2] = {static_cast<char>(v), static_cast<char>(v >> 8)};
    d.append(b, 2);
}
void put32(std::string& d, uint32_t v) {
    put16(d, v & 0xffff);
    put16(d, v >> 16);
}
}  // namespace

std::string write_zip(const std::vector<Entry>& entries, uint32_t time, uint32_t date) {
    std::string out, directory;
    for (const Entry& e : entries) {
        const uint32_t crc = crc32(e.data);
        std::string packed = deflate(e.data);
        const bool stored = packed.size() >= e.data.size();
        if (stored) packed = e.data;
        const uint32_t offset = static_cast<uint32_t>(out.size());
        put32(out, 0x04034b50);
        put16(out, 20);
        put16(out, 0);
        put16(out, stored ? 0 : 8);
        put16(out, time);
        put16(out, date);
        put32(out, crc);
        put32(out, static_cast<uint32_t>(packed.size()));
        put32(out, static_cast<uint32_t>(e.data.size()));
        put16(out, static_cast<uint32_t>(e.name.size()));
        put16(out, 0);
        out += e.name;
        out += packed;
        put32(directory, 0x02014b50);
        put16(directory, 20);
        put16(directory, 20);
        put16(directory, 0);
        put16(directory, stored ? 0 : 8);
        put16(directory, time);
        put16(directory, date);
        put32(directory, crc);
        put32(directory, static_cast<uint32_t>(packed.size()));
        put32(directory, static_cast<uint32_t>(e.data.size()));
        put16(directory, static_cast<uint32_t>(e.name.size()));
        put16(directory, 0);
        put16(directory, 0);
        put16(directory, 0);
        put16(directory, 0);
        put32(directory, 0);
        put32(directory, offset);
        directory += e.name;
    }
    const uint32_t at = static_cast<uint32_t>(out.size());
    out += directory;
    put32(out, 0x06054b50);
    put16(out, 0);
    put16(out, 0);
    put16(out, static_cast<uint32_t>(entries.size()));
    put16(out, static_cast<uint32_t>(entries.size()));
    put32(out, static_cast<uint32_t>(directory.size()));
    put32(out, at);
    put16(out, 0);
    return out;
}

}  // namespace zipfile
