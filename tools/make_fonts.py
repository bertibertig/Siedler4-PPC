#!/usr/bin/env python3
"""Rasterises the "Arial" the game asks for into S4Fonts.dat for
retro68/Platform/gdi_text.c (build step, run by CMake and host_run.sh).

    python3 -I tools/make_fonts.py OUT.dat

Settlers IV creates only Arial fonts (GuiEngine2.dll's font templates):
cell heights 12-29 pixels, weights 100-800, all ANTIALIASED_QUALITY. The
port draws them from pre-rasterised glyphs of Liberation Sans (SIL OFL,
metric-compatible with Arial; retro68/third_party/liberation), so text
looks the same on the host and every Mac, needs no Mac fonts and costs
only an alpha blend per pixel. The template heights are generated,
regular (weight <= 550) and bold.

GDI sizing for a positive height h (cell height): ascent =
round(h * winAscent / (winAscent + winDescent)), descent = h - ascent,
em = h * unitsPerEm / (winAscent + winDescent).

File format (little-endian):
    "S4FN", u32 version 1, u16 font count
    per font: u16 height, u8 bold, u8 0, i16 ascent, i16 descent,
              i16 average width, i16 maximum width, u16 glyph count (224:
              cp1252 0x20..0xFF), then per glyph i16 left, i16 top
              (relative to the baseline, negative = above), u16 width,
              u16 height, i16 advance, u32 offset into the coverage block,
              then u32 block size and the 8-bit coverage block.
"""

import os
import struct
import sys

from fontTools.ttLib import TTFont
from PIL import ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FACES = [(0, "LiberationSans-Regular.ttf"), (1, "LiberationSans-Bold.ttf")]
# The cell heights of GuiEngine2's font templates; other requests use the
# nearest one (gdi_text.c). Fewer sizes = a smaller file to load on start.
HEIGHTS = (12, 14, 15, 16, 18, 20, 23, 25, 29)
FIRST, LAST = 0x20, 0xFF


def font_file(name):
    return os.path.join(ROOT, "retro68", "third_party", "liberation", name)


def make_font(path, bold, height):
    tt = TTFont(path)
    win_ascent, win_descent = tt["OS/2"].usWinAscent, tt["OS/2"].usWinDescent
    upem = tt["head"].unitsPerEm
    ascent = round(height * win_ascent / (win_ascent + win_descent))
    descent = height - ascent
    em = height * upem / (win_ascent + win_descent)
    face = ImageFont.truetype(path, size=max(1, round(em)))
    glyphs, block = [], bytearray()
    for code in range(FIRST, LAST + 1):
        try:
            char = bytes([code]).decode("cp1252")
        except UnicodeDecodeError:
            char = "?"
        mask, (left, top) = face.getmask2(char, mode="L", anchor="ls")
        width, rows = mask.size
        advance = round(face.getlength(char))
        offset = len(block)
        if width and rows:
            block += bytes(mask)
        glyphs.append((left, top, width, rows, advance, offset))
    widths = [g[4] for g in glyphs]
    average = round(face.getlength("x"))
    header = struct.pack("<HBBhhhhH", height, bold, 0, ascent, descent, average, max(widths), len(glyphs))
    table = b"".join(struct.pack("<hhHHhI", *g) for g in glyphs)
    return header + table + struct.pack("<I", len(block)) + bytes(block)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    fonts = [make_font(font_file(name), bold, height) for bold, name in FACES for height in HEIGHTS]
    with open(sys.argv[1], "wb") as out:
        out.write(b"S4FN" + struct.pack("<IH", 1, len(fonts)))
        for font in fonts:
            out.write(font)
    print(f"{sys.argv[1]}: {len(fonts)} fonts, {os.path.getsize(sys.argv[1])} bytes")


if __name__ == "__main__":
    main()
