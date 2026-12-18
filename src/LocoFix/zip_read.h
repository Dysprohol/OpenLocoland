// The zip reader shared by the map exchange (editor_exchange.cpp: File > Import map) and the launcher's
// update check (update_check.cpp: a one-folder Setup packed as a zip), and the launcher's dgVoodoo2 dialog
// (draw_voodoo.cpp: the zip the player downloaded): CRC-32, inflate (RFC 1951:
// stored, fixed and dynamic blocks) and a whole zip read in memory (stored or deflated entries, each
// checked by its size and CRC). Moved here from editor_exchange.cpp.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace zipfile {

struct Entry {
    std::string name, data;
};

uint32_t crc32(const std::string& d);

// the length and distance codes of deflate (RFC 1951 3.2.5), which the exchange's deflate uses too
extern const int LENGTH_BASE[29];
extern const int LENGTH_EXTRA[29];
extern const int DIST_BASE[30];
extern const int DIST_EXTRA[30];

// Little-endian numbers of `d` at `at`, 0 past its end.
uint32_t u16(const std::string& d, size_t at);
uint32_t u32(const std::string& d, size_t at);

// The raw deflate stream `in` unpacked into `out` (`expected`: the size to reserve), at most `limit` bytes (more fails).
bool inflate(const std::string& in, std::string& out, size_t expected, size_t limit);
bool inflate(const char* in, size_t n, std::string& out, size_t expected, size_t limit);

// Every file of the zip `z` (folders left out), in the order of its central directory; false with
// `error` ("not a zip file", "a damaged zip file", "a file of the zip ... ") when it cannot be read -
// every record and every file's data checked to lie inside `z`, no exception thrown. With `want`, only the files
// whose name it answers true for are unpacked and returned (the launcher's dgVoodoo2 dialog needs two files of a zip
// of a hundred, draw_voodoo.cpp); the other files' records are still checked, their data is not.
using Want = std::function<bool(const std::string& name)>;
bool read_zip(const std::string& z, std::vector<Entry>& entries, std::string& error, const Want& want = {});

// Every file of the zip `z` by its name, its size unpacked and its CRC, nothing unpacked (the mods' zips, mods_zips.h:
// the limits and the names are checked before anything is unpacked); every record checked as read_zip checks it.
struct Info {
    std::string name;
    uint32_t size = 0, crc = 0;
};
bool list_zip(const std::string& z, std::vector<Info>& files, std::string& error);

}  // namespace zipfile
