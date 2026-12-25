"""The imports of a 32-bit Windows DLL or EXE, from its import table and its delay-load table - no outside package.

    python tools\\pe_imports.py <file>      prints "<dll>\\t<name>\\t<import|delay>" per import
"""
import struct
import sys


def imports(path):
    """[(dll lower, name or '#ordinal', 'import' | 'delay')] of the file."""
    data = open(path, "rb").read()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    if data[pe:pe + 4] != b"PE\0\0":
        raise ValueError(f"{path}: not a PE file")
    sections_count = struct.unpack_from("<H", data, pe + 6)[0]
    optional_size = struct.unpack_from("<H", data, pe + 20)[0]
    optional = pe + 24
    if struct.unpack_from("<H", data, optional)[0] != 0x10B:
        raise ValueError(f"{path}: not a 32-bit image")
    directories = optional + 96
    sections = []
    for k in range(sections_count):
        s = optional + optional_size + 40 * k
        virtual_size, virtual_address, raw_size, raw_pointer = struct.unpack_from("<IIII", data, s + 8)
        sections.append((virtual_address, max(virtual_size, raw_size), raw_pointer))

    def offset(rva):
        for va, size, raw in sections:
            if va <= rva < va + size:
                return rva - va + raw
        raise ValueError(f"rva {rva:#x} in no section")

    def text(rva):
        o = offset(rva)
        return data[o:data.index(b"\0", o)].decode("latin-1")

    def names(thunks_rva):
        out = []
        o = offset(thunks_rva)
        while True:
            v = struct.unpack_from("<I", data, o)[0]
            if not v:
                return out
            out.append(f"#{v & 0xFFFF}" if v & 0x80000000 else text(v + 2))
            o += 4

    found = []
    rva = struct.unpack_from("<I", data, directories + 8 * 1)[0]
    if rva:
        o = offset(rva)
        while True:
            original, _, _, name, first = struct.unpack_from("<IIIII", data, o)
            if not name:
                break
            found += [(text(name).lower(), n, "import") for n in names(original or first)]
            o += 20
    rva = struct.unpack_from("<I", data, directories + 8 * 13)[0]
    if rva:
        o = offset(rva)
        while True:
            attributes, name, _, _, names_rva = struct.unpack_from("<IIIII", data, o)
            if not name:
                break
            base = 0 if attributes & 1 else struct.unpack_from("<I", data, optional + 28)[0]   # old tables hold VAs
            found += [(text(name - base).lower(), n, "delay") for n in names(names_rva - base)]
            o += 32
    return found


if __name__ == "__main__":
    for dll, name, kind in imports(sys.argv[1]):
        print(f"{dll}\t{name}\t{kind}")
