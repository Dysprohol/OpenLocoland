"""The large-address-aware flag of patch_exe.py (docs/dev/large-address.md), without a copy of the game: on a made-up PE
header set_large_address changes the one bit of the file header's Characteristics and nothing else, both ways."""
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import patch_exe  # noqa: E402


def header(characteristics):
    d = bytearray(0x200)
    d[0:2] = b"MZ"
    struct.pack_into("<I", d, 0x3C, 0x80)
    d[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<H", d, 0x80 + 4 + 18, characteristics)
    for i in range(0x100, 0x200):
        d[i] = i & 0xFF
    return d


def main():
    failed = []
    original = header(0x010F)   # the Steam exe's
    exe = patch_exe.Exe(bytes(original))
    patch_exe.set_large_address(exe, True)
    flags = struct.unpack_from("<H", exe.d, patch_exe.characteristics_offset(exe.d))[0]
    if flags != 0x012F:
        failed.append(f"on: 0x{flags:04X}, expected 0x012F")
    changed = [i for i in range(len(original)) if original[i] != exe.d[i]]
    if changed != [0x80 + 4 + 18]:
        failed.append(f"on: bytes changed at {changed}")
    patch_exe.set_large_address(exe, False)
    if bytes(exe.d) != bytes(original):
        failed.append("off after on: not the original bytes")
    patch_exe.set_large_address(exe, False)
    if bytes(exe.d) != bytes(original):
        failed.append("off on the original: changed it")
    for f in failed:
        print("FAIL", f)
    if failed:
        sys.exit(1)
    print("all passed")


if __name__ == "__main__":
    main()
