// The key of the mods' made pictures (changes.md 593): the icon and palette atlases and the shadows' copies in
// mods\.merged\ are made again only when something they are made of differs from the start that made them.
//
// What they are made of is not a list kept by hand: while they are made (mods.cpp make_outputs), every file this
// thread opens, every file whose attributes it asks and every folder it lists through LocoFix.dll's own imports is
// noted (install hooks them; the C runtime is linked in, so fopen comes here too), with each file's size, time and a
// hash of its bytes. A setting read there (the registry, an .ini) cannot be checked again later, nor a folder listed
// (the listing of mods\ holds .merged's own time): then no key is kept, and the log says which. Neither happens now -
// the merge lists the folders before the making, and the key holds the merge's result. An input changed while they
// were made (a file's size or time at the key's writing not those at its open - newer or older -, or a file asked
// about there then and not now, or the other way) keeps no key either: the pictures may hold its old state. A change
// that keeps both size and time between the read and the key's writing is not seen. The hooks that note after the
// real call keep its last error for the caller.
// Beside those, values the caller gives: LocoFix.dll's own hash, the language, the Mods box, a hash of what the merge
// gave the making (its types, the icons' plan). The files opened under mods\.merged\ are its outputs: their size and
// time. The key is mods\.merged\cache\key.txt - a folder of its own, which a match's comparison of mods\.merged's files
// (mp_files.cpp mp_mods_group, every build since the comparison: the top folder's files only) never reads.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace mods_key {

using Pairs = std::vector<std::pair<std::string, std::string>>;

// A 64-bit hash of `n` bytes, going on from `h` (FNV-1a's, in four lanes for speed).
uint64_t hash(const void* data, size_t n, uint64_t h = 1469598103934665603ull);
inline uint64_t hash(const std::string& s, uint64_t h = 1469598103934665603ull) { return hash(s.data(), s.size(), h); }
std::string hex(uint64_t v);
// LocoFix.dll's own bytes, hashed: always, a dev build too - two builds of one version differ by it.
std::string dll_hash();
// The temporary a made file is written to before its rename: <path>.<this process's id>.new - two games started
// from one folder at once never write into the same one.
std::string temporary(const std::string& path);

// DLL_PROCESS_ATTACH (install_mods): LocoFix.dll's imports of the file and setting calls hooked.
void install();

// This thread's file reads, probes and listings noted from start() to stop().
void start();
void stop();

// Against the key on disk: empty when every value, input and output is as it says, else what differs first.
// `kept`: the key's kept lines (the caller's notes) when it matches. `inputs`: how many it checked.
std::string check(const Pairs& values, Pairs& kept, size_t& inputs);
// The key from what was noted between start() and stop(), with the values and the lines to keep: through a temporary
// file and a rename, after every output is closed. False with `why` (a setting was read; it could not be written).
bool write(const Pairs& values, const Pairs& kept, std::string& why, size_t& inputs, size_t& outputs);
// The key removed: a start that makes the pictures removes it first, so one stopped half way leaves none.
void remove();

}  // namespace mods_key
