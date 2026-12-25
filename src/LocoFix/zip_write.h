// The zip writer of the map exchange (editor_exchange.cpp: File > Export map): deflate (RFC 1951) and a zip of
// files in memory. Moved here from editor_exchange.cpp so that a test program builds it without the game
// (tools/test_deflate.cpp). Standard library only.
//
// What it writes is an ordinary zip (method 8, deflate, or 0, stored, per file), which zip_read.cpp reads (its inflate
// is the one of v0.2.14 and v0.2.15-beta.4) - tools/test_deflate.py tries it and Python's zipfile. Its deflate is the
// usual one: an LZ77 with hash chains over the whole 32 KB window and lazy matching, blocks of at most 16384 symbols,
// each written as dynamic Huffman codes (built per block, at most 15 bits; the code lengths' code at most 7), fixed
// codes or stored bytes - whichever is the smallest.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "zip_read.h"

namespace zipfile {

// The raw deflate stream (no zlib or gzip header) of `d`; inflate(...) gives `d` back.
std::string deflate(const std::string& d);

// The zip of `entries`, in their order: each file deflated, or stored when deflate does not make it smaller; every
// file with `dos_time` / `dos_date` (the zip's MS-DOS time and date fields).
std::string write_zip(const std::vector<Entry>& entries, uint32_t dos_time, uint32_t dos_date);

}  // namespace zipfile
