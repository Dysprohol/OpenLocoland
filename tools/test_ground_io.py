r"""Tests of the ground's pictures - GROUND PICTURES' import and export (src/LocoFix/editor_ground_io.cpp, changes.md 506) -
without the game: tools/test_ground_io.cpp built with the file's own code, run on pictures it writes itself (the export's
PNGs read back, the height rule, files refused on their header) and on pictures of other tools made here - Pillow's
(16-bit, 8-bit, 1-bit and paletted grey, a colour picture as the height, floating-point grey, BMP, GIF, RGBA PNG, 16 bits a
channel, CMYK JPEG, TIFF) and a JPEG of Windows' own GDI+.

    python tools\test_ground_io.py
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from build_locofix import vcvars32  # noqa: E402

OUT_DIR = os.path.join(REPO, "build", "test_ground_io")
TEST_EXE = os.path.join(OUT_DIR, "test_ground_io.exe")
SOURCES = [os.path.join(HERE, "test_ground_io.cpp")] + [
    os.path.join(REPO, "src", "LocoFix", name) for name in ("editor_ground_io.cpp", "editor_ground_io.h", "editor_ground.h", "dialog_template.h")]


def build():
    os.makedirs(OUT_DIR, exist_ok=True)
    if os.path.isfile(TEST_EXE) and os.path.getmtime(TEST_EXE) >= max(os.path.getmtime(s) for s in SOURCES):
        return
    bat = vcvars32()
    if not bat:
        sys.exit("No MSVC compiler with the C++ tools.")
    script = os.path.join(OUT_DIR, "test_ground_io.bat")
    with open(script, "w", encoding="ascii") as f:
        f.write("@echo off\r\n")
        f.write(f'call "{bat}" >nul || exit /b 1\r\n')
        f.write(f'cd /d "{OUT_DIR}"\r\n')
        f.write(f'cl /nologo /O2 /MT /EHsc /utf-8 /W4 /std:c++17 /D_CRT_SECURE_NO_WARNINGS "{SOURCES[0]}" /Fe:test_ground_io.exe '
                "ole32.lib windowscodecs.lib user32.lib\r\n")
    result = subprocess.run(["cmd", "/c", script], capture_output=True, text=True, errors="replace")
    if result.returncode != 0:
        sys.exit("test host build failed:\n" + result.stdout + result.stderr)


def other_tools(folder):
    """Pictures of a 512 x 512 map (GRID 64 x 64) as other programs write them."""
    try:
        from PIL import Image
    except ImportError:
        print("skip: no Pillow - the pictures of other tools are not made")
        return
    w = h = 512
    g16 = Image.new("I;16", (w, h))
    g16.putdata([int(x * 65535 / (w - 1)) for _ in range(h) for x in range(w)])
    g16.save(os.path.join(folder, "pil_h16.png"))
    g8 = Image.new("L", (w, h))
    g8.putdata([int(x * 255 / (w - 1)) for _ in range(h) for x in range(w)])
    g8.save(os.path.join(folder, "pil_h8.png"))
    g8.convert("P").save(os.path.join(folder, "pil_hpal.gif"))
    g8.point(lambda v: 255 if v > 127 else 0).convert("1").save(os.path.join(folder, "pil_h1.png"))
    c16 = Image.new("I;16", (64, 64))
    c16.putdata([(10 + (i * 190) // 4095) * 164 for i in range(64 * 64)])
    c16.save(os.path.join(folder, "pil_cells16.png"))
    Image.new("RGB", (w, h), (100, 100, 100)).save(os.path.join(folder, "pil_hrgb.png"))
    Image.new("F", (w, h), 1234.5).save(os.path.join(folder, "pil_f.tif"))
    colour = Image.new("RGB", (w, h))
    colour.putdata([((x * 255) // (w - 1), (y * 255) // (h - 1), 90) for y in range(h) for x in range(w)])
    colour.save(os.path.join(folder, "pil_c.bmp"))
    colour.save(os.path.join(folder, "pil_c.tif"))
    colour.convert("P", palette=Image.ADAPTIVE, colors=200).save(os.path.join(folder, "pil_c.gif"))
    colour.convert("CMYK").save(os.path.join(folder, "pil_cmyk.jpg"), quality=90)
    rgba = colour.convert("RGBA")
    rgba.putalpha(Image.new("L", (w, h), 255))
    rgba.putpixel((0, 0), (0, 0, 0, 0))
    rgba.save(os.path.join(folder, "pil_rgba.png"))
    # 16 bits a channel: PNG of 48 bits (Pillow writes it from raw bytes)
    import struct
    import zlib
    raw = b"".join(b"\x00" + struct.pack(">HHH", 0x8000, 0x8000, 0x8000) * w for _ in range(h))

    def chunk(t, d):
        return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)

    with open(os.path.join(folder, "pil_c16.png"), "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 16, 2, 0, 0, 0)) +
                chunk(b"IDAT", zlib.compress(raw)) + chunk(b"IEND", b""))
    # Windows' own GDI+ (System.Drawing) writes a JPEG
    jpg = os.path.join(folder, "gdi_c.jpg")
    ps = ("Add-Type -AssemblyName System.Drawing; $b = New-Object System.Drawing.Bitmap 512, 512; "
          "$g = [System.Drawing.Graphics]::FromImage($b); $g.Clear([System.Drawing.Color]::FromArgb(120, 160, 60)); $g.Dispose(); "
          f"$b.Save('{jpg}', [System.Drawing.Imaging.ImageFormat]::Jpeg); $b.Dispose()")
    subprocess.run(["powershell", "-NoProfile", "-Command", ps], capture_output=True)


def main():
    build()
    pictures = os.path.join(OUT_DIR, "pictures")
    os.makedirs(pictures, exist_ok=True)
    other_tools(pictures)
    run = subprocess.run([TEST_EXE, pictures], capture_output=True, text=True, errors="replace")
    print(run.stdout, end="")
    return run.returncode


if __name__ == "__main__":
    sys.exit(main())
