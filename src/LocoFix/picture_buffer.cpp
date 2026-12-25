// A picture's pixel buffer gets 3 bytes more than its pixels, so a 24-bit picture's last pixel can be read and written
// whole (BUGS.md F71).
//
// The engine reads and writes a pixel of a 3-byte picture as a 4-byte word: PictureImpl_GetPixel (0x427bf0),
// PictureImpl_SetPixel (0x427ca0), PictureImpl_SetColor (0x427d80) and PictureImpl_GetColor (0x427e80) take the word at
// (width * y + x) * 3 and keep or mask off its fourth byte. For the last pixel that byte lies just past the buffer
// PictureImpl_SetSize (0x4278f0) allocates, width * height * 3 bytes with crt_new. Mostly the byte is there (the heap's
// own) and the word is written back with it unchanged; but a buffer that large is a block of its own pages from the
// Windows heap (its data 32 bytes after the start of the pages), and when width * height * 3 + 32 is a whole number of
// pages the byte is on the next page, which is not there - an access violation. The screenshot (Shift+F9, menu
// command 40023; Graphics_SaveScreenshot 0x40f8c0 builds a 24-bit picture of the screen's size and writes every pixel
// with SetColor, then PictureImpl_SaveTga reads them with GetColor) ended the game so at 1680 x 1050 (5292000 + 32 =
// 1292 pages), and would at any window size where it comes out so. A 24-bit TGA or BMP read with such a size alike.
//
// Patched: the call of crt_new in PictureImpl_SetSize - the size it asks for plus 3, the 3 bytes cleared. The picture's
// size and everything that reads it are as before.
#include "patch.h"

#include <cstdint>
#include <cstring>

namespace {

constexpr uintptr_t SET_SIZE_NEW_CALL = 0x427928;   // PictureImpl_SetSize: push eax (w * h * bpp) / call crt_new
constexpr uintptr_t CRT_NEW = 0x456b11;
constexpr size_t PAD = 3;   // the fourth byte of the last 3-byte pixel's word (and room for a 2-byte one's too)

using New_t = void*(__cdecl*)(size_t);

void* __cdecl picture_new(size_t size) {
    auto* p = static_cast<uint8_t*>(reinterpret_cast<New_t>(CRT_NEW)(size + PAD));
    if (p) std::memset(p + size, 0, PAD);   // SetSize clears the pixels itself
    return p;
}

}  // namespace

void install_picture_buffer() {
    const uint8_t expected[] = {0xE8, 0xE4, 0xF1, 0x02, 0x00};   // call crt_new (0x456b11)
    if (!patch::check(SET_SIZE_NEW_CALL, expected, sizeof expected)) {
        patch::log("skipped picture buffer @ %08X: unexpected bytes", static_cast<unsigned>(SET_SIZE_NEW_CALL));
        return;
    }
    patch::write_call(SET_SIZE_NEW_CALL, nullptr, 0, reinterpret_cast<void*>(&picture_new), 5);
}
