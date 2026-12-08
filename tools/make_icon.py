#!/usr/bin/env python3
"""Turns the program icon of the user's own S4_Main.exe (RT_GROUP_ICON 114,
one 32x32 8-bit image, the icon Windows shows on the desktop) into the
Finder icon resources of the Mac application: retro68/Platform/s4_icon.r.

    python3 -I tools/make_icon.py S4_Main.exe retro68/Platform/s4_icon.r

The output is committed (the icon is the one piece of game data the owner
allowed into the repository, 2026-12-08), so this runs by hand only when
the icon has to be made again.

Writes, all with id 128 for creator 'SIED':
    ICN#, icl8, icl4      32x32: 1-bit + mask, Mac system palettes (clut 8/4)
    ics#, ics8, ics4      16x16, scaled down from the 32x32 image
    icns                  il32/l8mk + is32/s8mk: the exact colours, used by
                          Icon Services on Mac OS 8.5 and later
    BNDL, FREF, 'SIED'    the bundle that ties them to the application
The Finder only reads the bundle when the file's hasBundle flag is set:
tools/set_bundle_bit.py does that on S4PPC.bin after Rez.
"""

import struct
import sys

import pefile
from PIL import Image

RT_ICON, RT_GROUP_ICON = 3, 14
CREATOR = b"SIED"


def mac_clut8():
    levels = [0xFF, 0xCC, 0x99, 0x66, 0x33, 0x00]
    clut = [(r, g, b) for r in levels for g in levels for b in levels][:215]
    ramp = [0xEE, 0xDD, 0xBB, 0xAA, 0x88, 0x77, 0x55, 0x44, 0x22, 0x11]
    clut += [(v, 0, 0) for v in ramp] + [(0, v, 0) for v in ramp] + [(0, 0, v) for v in ramp]
    clut += [(v, v, v) for v in ramp] + [(0, 0, 0)]
    return clut


MAC_CLUT4 = [
    (0xFF, 0xFF, 0xFF), (0xFC, 0xF3, 0x05), (0xFF, 0x64, 0x02), (0xDD, 0x08, 0x06),
    (0xF2, 0x08, 0x84), (0x46, 0x00, 0xA5), (0x00, 0x00, 0xD4), (0x02, 0xAB, 0xEA),
    (0x1F, 0xB7, 0x14), (0x00, 0x64, 0x11), (0x56, 0x2C, 0x05), (0x90, 0x71, 0x3A),
    (0xC0, 0xC0, 0xC0), (0x80, 0x80, 0x80), (0x40, 0x40, 0x40), (0x00, 0x00, 0x00),
]


def windows_icon(path):
    """The first image of the first icon group as an RGBA PIL image."""
    pe = pefile.PE(path)
    found = {}
    for kind in pe.DIRECTORY_ENTRY_RESOURCE.entries:
        if kind.id not in (RT_ICON, RT_GROUP_ICON):
            continue
        for entry in kind.directory.entries:
            data = entry.directory.entries[0].data.struct
            found[(kind.id, entry.id)] = pe.get_data(data.OffsetToData, data.Size)
    group = found[min(k for k in found if k[0] == RT_GROUP_ICON)]
    icon_id = struct.unpack_from("<H", group, 6 + 12)[0]
    dib = found[(RT_ICON, icon_id)]
    header, width, height2, planes, bits = struct.unpack_from("<IiiHH", dib, 0)
    if (header, width, height2, bits) != (40, 32, 64, 8):
        raise ValueError(f"unexpected icon format {width}x{height2 // 2}x{bits}")
    palette = [(dib[40 + i * 4 + 2], dib[40 + i * 4 + 1], dib[40 + i * 4]) for i in range(256)]
    pixels = dib[40 + 1024:40 + 1024 + 32 * 32]
    mask = dib[40 + 1024 + 32 * 32:40 + 1024 + 32 * 32 + 32 * 4]
    image = Image.new("RGBA", (32, 32))
    for y in range(32):
        row = 31 - y  # bottom row first
        for x in range(32):
            transparent = mask[row * 4 + x // 8] >> (7 - x % 8) & 1
            image.putpixel((x, y), palette[pixels[row * 32 + x]] + ((0 if transparent else 255),))
    return image


def nearest(clut, rgb):
    return min(range(len(clut)), key=lambda i: sum((a - b) ** 2 for a, b in zip(clut[i], rgb)))


def opaque(image):
    return [image.getpixel((x, y))[3] >= 128 for y in range(image.height) for x in range(image.width)]


def bits(flags, width):
    out = bytearray()
    for y in range(len(flags) // width):
        row = 0
        for x in range(width):
            row = row << 1 | flags[y * width + x]
        out += row.to_bytes(width // 8, "big")
    return bytes(out)


def one_bit(image):
    rgb = [image.getpixel((x, y))[:3] for y in range(image.height) for x in range(image.width)]
    dark = [r * 30 + g * 59 + b * 11 < 50 * 255 for r, g, b in rgb]
    mask = opaque(image)
    return bits([d and m for d, m in zip(dark, mask)], image.width) + bits(mask, image.width)


def indexed(image, clut, depth):
    out = bytearray()
    values = [nearest(clut, image.getpixel((x, y))[:3]) if image.getpixel((x, y))[3] >= 128 else 0
              for y in range(image.height) for x in range(image.width)]
    if depth == 8:
        return bytes(values)
    for i in range(0, len(values), 2):
        out.append(values[i] << 4 | values[i + 1])
    return bytes(out)


def icns_rgb(image):
    """il32/is32 data: the R, G and B planes, each in the icns run-length
    form (here literal runs of up to 128 bytes only)."""
    out = bytearray()
    for channel in range(3):
        plane = bytes(image.getpixel((x, y))[channel] for y in range(image.height) for x in range(image.width))
        for start in range(0, len(plane), 128):
            chunk = plane[start:start + 128]
            out.append(len(chunk) - 1)
            out += chunk
    return bytes(out)


def icns(large, small):
    elements = [
        (b"is32", icns_rgb(small)), (b"s8mk", bytes(small.getpixel((x, y))[3] for y in range(16) for x in range(16))),
        (b"il32", icns_rgb(large)), (b"l8mk", bytes(large.getpixel((x, y))[3] for y in range(32) for x in range(32))),
    ]
    body = b"".join(kind + struct.pack(">I", len(data) + 8) + data for kind, data in elements)
    return b"icns" + struct.pack(">I", len(body) + 8) + body


def small_icon(large):
    small = large.resize((16, 16), Image.LANCZOS)
    alpha = large.getchannel("A").resize((16, 16), Image.BOX).point(lambda a: 255 if a >= 128 else 0)
    small.putalpha(alpha)
    return small


def rez(kind, rid, data, name=None):
    label = f', "{name}"' if name else ""
    lines = [f"data '{kind}' ({rid}{label}, purgeable) {{"]
    for i in range(0, len(data), 32):
        lines.append(f'    $"{data[i:i + 32].hex().upper()}"')
    return "\n".join(lines) + "\n};\n"


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    large = windows_icon(sys.argv[1])
    small = small_icon(large)
    clut8 = mac_clut8()
    bndl = CREATOR + struct.pack(">hh", 0, 1)
    bndl += b"ICN#" + struct.pack(">hhh", 0, 0, 128)
    bndl += b"FREF" + struct.pack(">hhh", 0, 0, 128)
    fref = b"APPL" + struct.pack(">h", 0) + b"\0"
    signature = b"\x0fSiedler IV PPC"
    text = [
        "/* S4 PPC: the Finder icon, the program icon of S4_Main.exe (Blue Byte;\n"
        "   the only game data in the repository, by the owner's decision of\n"
        "   2026-12-08). Generated by tools/make_icon.py; do not edit. */\n\n",
        rez("ICN#", 128, one_bit(large)),
        rez("icl8", 128, indexed(large, clut8, 8)),
        rez("icl4", 128, indexed(large, MAC_CLUT4, 4)),
        rez("ics#", 128, one_bit(small)),
        rez("ics8", 128, indexed(small, clut8, 8)),
        rez("ics4", 128, indexed(small, MAC_CLUT4, 4)),
        rez("icns", 128, icns(large, small)),
        rez("BNDL", 128, bndl),
        rez("FREF", 128, fref),
        rez("SIED", 0, signature, "Owner resource"),
    ]
    with open(sys.argv[2], "w") as handle:
        handle.write("\n".join(text))
    print(f"icon -> {sys.argv[2]}")


if __name__ == "__main__":
    main()
