#!/usr/bin/env python3
"""Lists the chunks of a Siedler IV map (.map/.edm) or save game.

    python3 -I tools/s4_chunks.py FILE...

Container (MapAccess.dll MA_OpenMapFile 0x19C01130, re/formats/map.md):
u32 checksum of the bytes from offset 8, u32 version (0x1F; 0x28 sets a
flag), then chunks until type 0 or 5. Each chunk starts with a 24-byte
header that is encrypted with the stream cipher below (fresh state per
header, so the keystream is the same for every header); the payload follows
(packed size bytes, unpacked by the engine's decompressor, Phase 2).

Cipher (0x19C03130 constructor, 0x19C031E0 key setup, 0x19C034A0 per byte):
three LFSR registers with feedback masks, alternating-step style; keyed with
the constant text "01234567890123456789".
"""

import struct
import sys

KEY = b"01234567890123456789"
MASK_A, MASK_B, MASK_C = 0x7FFFFFFF, 0x3FFFFFFF, 0x0FFFFFFF
TAP_A, TAP_B, TAP_C = 0x80000062, 0x40000020, 0x10000002
SET_A, SET_B, SET_C = 0x80000000, 0xC0000000, 0xF0000000


class Lfsr3:
    def __init__(self, key=KEY):
        a, b, c = 0x13579BDF, 0x2468ACE0, 0xFDB97531
        for i in range(8, 12):                 # 4 key bytes per register
            a = ((a << 8) | key[i - 8]) & 0xFFFFFFFF
            b = ((b << 8) | key[i - 4]) & 0xFFFFFFFF
            c = ((c << 8) | key[i]) & 0xFFFFFFFF
        self.a = a or 0x13579BDF
        self.b = b or 0x2468ACE0
        self.c = c or 0xFDB97531

    def next_byte(self):
        out_b = self.b & 1
        out_c = self.c & 1
        k = 0
        for _ in range(8):
            if self.a & 1 == 0:
                self.a = (self.a >> 1) & MASK_A
                if self.c & 1 == 0:
                    out_c = 0
                    self.c = (self.c >> 1) & MASK_C
                else:
                    self.c = ((TAP_C ^ self.c) >> 1) | SET_C
                    out_c = 1
            else:
                self.a = ((TAP_A ^ self.a) >> 1) | SET_A
                if self.b & 1 == 0:
                    out_b = 0
                    self.b = (self.b >> 1) & MASK_B
                else:
                    out_b = 1
                    self.b = ((TAP_B ^ self.b) >> 1) | SET_B
            k = ((out_c ^ out_b) | (k << 1)) & 0xFF
        return k

    def crypt(self, data):
        return bytes(x ^ self.next_byte() for x in data)


def chunks(data):
    checksum, version = struct.unpack_from("<II", data, 0)
    pos, out = 8, []
    while pos + 24 <= len(data):
        head = Lfsr3().crypt(data[pos:pos + 24])
        fields = struct.unpack("<6I", head)
        kind, packed, unpacked = fields[0] & 0xFFFF, fields[1], fields[2]
        out.append((pos, kind, fields))
        pos += 24
        if kind in (0, 5):
            break
        pos += packed
    return checksum, version, out, pos


def main():
    for path in sys.argv[1:]:
        data = open(path, "rb").read()
        checksum, version, found, end = chunks(data)
        print(f"{path}: {len(data)} bytes, checksum {checksum:#010x}, version {version:#x}, "
              f"{len(found)} chunks, end at {end}")
        for pos, kind, f in found:
            print(f"  @{pos:#08x} type {kind:#06x} (hi {f[0] >> 16:#x}) packed {f[1]} unpacked {f[2]}"
                  f" f3 {f[3]:#x} f4 {f[4]:#x} f5 {f[5]:#x}")


if __name__ == "__main__":
    main()
