"""Runs the original Blue Byte decompressor (MapAccess.dll 0x19C023D0:
LZ + adaptive Huffman, re/formats/map.md) in the oracle. Analysis aid for
Phase 0-2 until the reconstruction exists; output stays outside the repo.

    from unpack import Unpacker
    u = Unpacker(); data = u.unpack(packed_bytes, unpacked_size)
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402

UNPACK = 0x19C023D0   # cdecl (buffer, packed, unpacked) -> 1 on success


class Unpacker:
    def __init__(self):
        self.o = Oracle(["MapAccess.dll"])
        self.o.stub_crt()

    def unpack(self, packed, size):
        o = self.o
        o._heap_next = 0x40000000 + 0x100000   # reuse the heap per call
        buf = o.alloc(max(len(packed), size) + 16)
        o.write(buf, packed)
        ok = o.call(UNPACK, stack=[buf, len(packed), size], max_insns=2_000_000_000)[0]
        if ok != 1:
            raise ValueError(f"original decompressor returned {ok:#x}")
        return o.read(buf, size)
