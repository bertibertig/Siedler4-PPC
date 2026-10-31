#!/usr/bin/env python3
"""Extracts data tables from the user's own S4_Main.exe into S4ExeData.dat
for S4Main/ExeData.cpp (build step, run by CMake and host_run.sh; the
file is game data and never enters the repository). The port reads
tables the original keeps in its executable from there instead of
copying them into the source.

    python3 -I tools/make_exedata.py S4_Main.exe OUT.dat

Only the GOG release V2.50.1516 is known; another exe is refused.

File format (little-endian):
    "S4EX", u32 version 1, u16 table count
    per table: char name[16] (NUL padded), u32 size, the bytes as in the exe
"""

import struct
import sys

import pefile

# name, virtual address, size
TABLES = [
    # CStateCredits' pages (0x00534AF0): 0x9E x {title text, second title
    # text, body text, ticks shown}.
    ("credits", 0x00660AA8, 0x9E * 16),
]


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    pe = pefile.PE(sys.argv[1])
    info = pe.VS_FIXEDFILEINFO[0]
    if (info.FileVersionMS, info.FileVersionLS >> 16) != (0x00020032, 1516):
        sys.exit(f"{sys.argv[1]}: not S4_Main.exe V2.50.1516")
    base = pe.OPTIONAL_HEADER.ImageBase
    image = pe.get_memory_mapped_image()
    out = bytearray(b"S4EX" + struct.pack("<IH", 1, len(TABLES)))
    for name, address, size in TABLES:
        data = image[address - base:address - base + size]
        if len(data) != size:
            sys.exit(f"table {name} outside the image")
        out += name.encode().ljust(16, b"\0") + struct.pack("<I", size) + data
    with open(sys.argv[2], "wb") as handle:
        handle.write(out)
    print(f"{len(TABLES)} tables -> {sys.argv[2]}")


if __name__ == "__main__":
    main()
