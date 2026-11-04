#!/usr/bin/env python3
"""Prints the entries of vtables (or any dword table) of S4_Main.exe.

    tools/pe_vtable.py ADDRESS... [--count N]

Addresses in hex, e.g. 0x5C7890; prints +offset:target for each entry.
The output is for reading; it does not go into the repository.
"""
import argparse
import os
import struct

EXE = os.path.join(os.path.dirname(__file__), "..", "game_files", "Exe", "S4_Main.exe")
BASE = 0x400000


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("address", nargs="+")
    parser.add_argument("--count", type=int, default=34)
    args = parser.parse_args()
    data = open(EXE, "rb").read()
    pe = struct.unpack_from("<I", data, 0x3C)[0]
    sections = struct.unpack_from("<H", data, pe + 6)[0]
    optional = struct.unpack_from("<H", data, pe + 20)[0]
    table = pe + 24 + optional
    ranges = [struct.unpack_from("<IIII", data, table + 40 * i + 8) for i in range(sections)]

    def read(address):
        rva = address - BASE
        for _, start, size, raw in ranges:
            if start <= rva < start + size:
                return struct.unpack_from("<I", data, raw + rva - start)[0]
        return 0

    for text in args.address:
        address = int(text, 16)
        print(hex(address), " ".join("+%x:%x" % (4 * i, read(address + 4 * i)) for i in range(args.count)))


if __name__ == "__main__":
    main()
