#!/usr/bin/env python3
"""Sets the Finder's hasBundle flag in a MacBinary file (Retro68's Rez
writes Finder flags 0; without hasBundle the Finder ignores the BNDL and
shows the generic application icon). Build step after Rez, run by CMake.

    python3 -I tools/set_bundle_bit.py S4PPC.bin
"""

import sys

HAS_BUNDLE = 0x2000


def crc16_xmodem(data):
    crc = 0
    for byte in data:
        crc ^= byte << 8
        for _ in range(8):
            crc = (crc << 1 ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    with open(sys.argv[1], "r+b") as handle:
        header = bytearray(handle.read(128))
        if len(header) != 128 or header[0] != 0 or header[74] != 0:
            sys.exit(f"{sys.argv[1]}: not a MacBinary file")
        if header[73] & HAS_BUNDLE >> 8:
            return
        header[73] |= HAS_BUNDLE >> 8
        header[124:126] = crc16_xmodem(header[:124]).to_bytes(2, "big")
        handle.seek(0)
        handle.write(header)


if __name__ == "__main__":
    main()
