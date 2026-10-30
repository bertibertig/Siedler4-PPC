"""Checks the reconstructed decompressor (retro68/BaseLib/Unpacker.cpp)
against the original in MapAccess.dll (0x19C023D0, tools/x86oracle/
unpack.py), which S4_Main.exe carries as the same code.

    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_unpacker.py

Inputs: every packed game.lib entry and the chunks of a few maps
(Tutorial01 and the first single-player maps), plus truncated and
bit-flipped copies of some of them; the reconstruction must give the same
return value and, for the undamaged ones, the same bytes. The host build of
Unpacker.cpp runs as a small driver (32-bit, like the port's host build).
"""

import glob
import os
import random
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from unpack import Unpacker  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, os.path.join(ROOT, "tools"))
from s4_lib import read_lib  # noqa: E402
from s4_chunks import chunks  # noqa: E402

DRIVER = r"""
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "Unpacker.h"
// stdin: repeated (u32 packed, u32 unpacked, bytes); stdout: (u32 ok, bytes)
int main()
{
    unsigned int head[2];
    while (fread(head, 4, 2, stdin) == 2) {
        unsigned int size = (int)head[1] < (int)head[0] ? head[0] : head[1];
        unsigned char *buffer = (unsigned char *)calloc(size + 16, 1);
        if (fread(buffer, 1, head[0], stdin) != head[0]) return 2;
        unsigned int ok = (unsigned int)UnpackBuffer(buffer, head[0], head[1]);
        fwrite(&ok, 4, 1, stdout);
        fwrite(buffer, 1, head[1], stdout);
        free(buffer);
    }
    return 0;
}
"""


def local_env():
    env = {}
    for line in open(os.path.join(ROOT, "local.env")):
        if "=" in line and not line.lstrip().startswith("#"):
            k, v = line.strip().split("=", 1)
            env[k] = v.strip('"')
    return env


def build(tmp):
    src = os.path.join(tmp, "driver.cpp")
    with open(src, "w") as h:
        h.write(DRIVER)
    exe = os.path.join(tmp, "driver")
    base = os.path.join(ROOT, "retro68/BaseLib")
    subprocess.check_call(["g++", "-m32", "-O1", "-std=gnu++98", "-Wall", "-iquote", base,
                           src, os.path.join(base, "Unpacker.cpp"), "-o", exe])
    return exe


def cases(install):
    data, entries = read_lib(os.path.join(install, "game.lib"))
    for e in entries:
        if e["packed"]:
            yield e["name"], data[e["offset"]:e["offset"] + e["stored"]], e["size"]
    maps = [os.path.join(install, "Map/Tutorial/Tutorial01.map")]
    maps += sorted(glob.glob(os.path.join(install, "Map/Singleplayer/*.map")))[:3]
    for path in maps:
        if not os.path.exists(path):
            continue
        blob = open(path, "rb").read()
        for pos, kind, fields in chunks(blob)[2]:
            if fields[1] and fields[2]:
                yield f"{os.path.basename(path)}@{pos:#x}", blob[pos + 24:pos + 24 + fields[1]], fields[2]


def main():
    install = local_env()["S4_INSTALL_DIR"]
    real = list(cases(install))
    rng = random.Random(4)
    broken = []
    for name, packed, size in real[:40]:
        if len(packed) > 8:
            cut = rng.randrange(1, len(packed))
            broken.append((name + " cut", packed[:cut], size))
            flip = bytearray(packed)
            at = rng.randrange(len(flip))
            flip[at] ^= 1 << rng.randrange(8)
            broken.append((name + " flip", bytes(flip), size))
    with tempfile.TemporaryDirectory() as tmp:
        exe = build(tmp)
        stream = b"".join(struct.pack("<II", len(p), s) + p for _, p, s in real + broken)
        out = subprocess.run([exe], input=stream, stdout=subprocess.PIPE, check=True).stdout
    unpacker = Unpacker()
    pos = failures = 0
    for name, packed, size in real + broken:
        ok = struct.unpack_from("<I", out, pos)[0]
        mine = out[pos + 4:pos + 4 + size]
        pos += 4 + size
        try:
            theirs, their_ok = unpacker.unpack(packed, size), 1
        except ValueError:
            theirs, their_ok = None, 0
        # Damaged streams may copy from ring bytes nothing wrote yet (the
        # original leaves the ring uninitialised): compare the result only.
        damaged = name.endswith((" cut", " flip"))
        if ok != their_ok or (ok and not damaged and mine != theirs):
            failures += 1
            print(f"MISMATCH {name}: ok {ok} vs {their_ok}")
    print(f"{len(real)} real + {len(broken)} damaged streams, {failures} mismatches")
    sys.exit(1 if failures else 0)


if __name__ == "__main__":
    main()
