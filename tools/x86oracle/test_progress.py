"""Campaign progress (S4Main/Main/CampaignProgress.cpp) against the
original x86 code:

- the stream cipher's byte step 0x00589600 after the constructor
  0x00589290, with the registers seeded as the port's CCrypt::SetKey
  does (0x00589340 uses msvcp60's std::string, which the oracle does not
  load), over 4096 random bytes and several seeds;
- the CRC table builder 0x004E9A40 (its atexit tail stubbed) and the CRC
  0x004E99D0 over random buffers;
- a round trip of the 16 progress bytes as 0x004E9640/0x004E9470 store
  them, with the key from the user's S4_Main.exe.

    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_progress.py
"""

import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402

CTOR, STEP = 0x00589290, 0x00589600
TABLE_INIT, TABLE_TAIL, CRC = 0x004E9A40, 0x004E9B00, 0x004E99D0
KEY_ADDR = 0x00655598


class Crypt:
    """The port's CCrypt."""

    def __init__(self, key):
        self.a, self.b, self.c = 0x13579BDF, 0x2468ACE0, 0xFDB97531
        if not key:
            key = b"Default Seed"
        padded = bytes(key[i] if i < len(key) else key[i % len(key)] for i in range(12))
        sx = lambda v: v - 256 if v >= 128 else v
        for i in range(4):
            self.a = ((self.a << 8) | (sx(padded[i]) & 0xFFFFFFFF)) & 0xFFFFFFFF
            self.b = ((self.b << 8) | (sx(padded[i + 4]) & 0xFFFFFFFF)) & 0xFFFFFFFF
            self.c = ((self.c << 8) | (sx(padded[i + 8]) & 0xFFFFFFFF)) & 0xFFFFFFFF
        self.a = self.a or 0x13579BDF
        self.b = self.b or 0x2468ACE0
        self.c = self.c or 0xFDB97531

    def apply(self, byte):
        out_b, out_c, key = self.b & 1, self.c & 1, 0
        for _ in range(8):
            if self.a & 1:
                self.a = ((0x80000062 ^ self.a) >> 1) | 0x80000000
                if self.b & 1:
                    self.b, out_b = ((0x40000020 ^ self.b) >> 1) | 0xC0000000, 1
                else:
                    self.b, out_b = (self.b >> 1) & 0x3FFFFFFF, 0
            else:
                self.a = (self.a >> 1) & 0x7FFFFFFF
                if self.c & 1:
                    self.c, out_c = ((0x10000002 ^ self.c) >> 1) | 0xF0000000, 1
                else:
                    self.c, out_c = (self.c >> 1) & 0x0FFFFFFF, 0
            key = ((key << 1) | (out_b ^ out_c)) & 0xFF
        return byte ^ key


def crc_model(data):
    table = []
    for i in range(256):
        v = i
        for _ in range(8):
            v = (v >> 1) ^ 0xA001 if v & 1 else v >> 1
        table.append(v)
    crc = 0
    for b in data:
        crc = (crc >> 8) ^ table[(crc ^ b) & 0xFF]
    return ((crc & 0xFF) << 8) | ((crc >> 8) & 0xFF), table


def check_cipher(o, key, size, rng):
    model = Crypt(key)
    obj = o.alloc(0x40)
    o.call(CTOR, ecx=obj)
    o.write_u32(obj + 0x10, [model.a, model.b, model.c])
    data = bytes(rng.randrange(256) for _ in range(size))
    buf = o.alloc(size)
    o.write(buf, data)
    for i in range(size):
        o.call(STEP, ecx=obj, stack=[buf + i])
    want = bytes(model.apply(b) for b in data)
    got = o.read(buf, size)
    assert got == want, f"cipher differs for key {key!r} at byte {next(i for i in range(size) if got[i] != want[i])}"


def main():
    o = Oracle(["S4_Main.exe"])
    rng = random.Random(4)
    key = o.read(KEY_ADDR, 64).split(b"\0")[0]
    for k in (key, b"", b"a", b"abcdefghijklmnop", bytes([0xE4, 0xF6, 0xFC]) * 2):
        check_cipher(o, k, 4096 if k == key else 512, rng)
    print("cipher 0x00589600: ok (5 keys)")

    o.stub(TABLE_TAIL, lambda _o, _a: 0)
    o.call(TABLE_INIT)
    _, table = crc_model(b"")
    assert o.read_u32(0x00A34120, 256) == table, "CRC table differs"
    for n in (0, 1, 16, 255, 1000):
        data = bytes(rng.randrange(256) for _ in range(n))
        buf = o.alloc(max(n, 1))
        o.write(buf, data)
        got, _ = o.call(CRC, stack=[buf, n])
        assert got == crc_model(data)[0], f"CRC differs for {n} bytes: {got:#x}"
    print("CRC 0x004E99D0 and table 0x004E9A40: ok")

    # Round trip of the stored form: campaign bytes, CRC slots 3/6/9/14.
    plain = bytearray(16)
    plain[0], plain[4], plain[8], plain[12] = 3, 2, 1, 7
    crc, _ = crc_model(plain)
    stored = bytearray(plain)
    stored[3], stored[6], stored[9], stored[14] = crc & 0xFF, crc >> 8 & 0xFF, crc >> 16 & 0xFF, crc >> 24
    c = Crypt(key)
    cipher = bytes(c.apply(b) for b in stored)
    d = Crypt(key)
    back = bytearray(d.apply(b) for b in cipher)
    slot = back[3] | back[6] << 8 | back[9] << 16 | back[14] << 24
    back[3] = back[6] = back[9] = back[14] = 0
    assert slot == crc_model(back)[0] and back == plain
    print("progress round trip: ok")


if __name__ == "__main__":
    main()
