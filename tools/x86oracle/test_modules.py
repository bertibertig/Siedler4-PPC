"""Phase 0 check: the oracle loads every Blue Byte module together and runs
an exported function of the engine DLLs against a Python model.

    uv run -q --with unicorn==2.1.1 --with pefile python -I tools/x86oracle/test_modules.py

GfxEngine IGfxEngine::ConvertRgbToHicol (static, stdcall, r,g,b -> 16 bit):
the default pixel format is RGB565 and each channel is scaled with rounding,
c * max / 255 rounded to nearest (not c >> shift).

Every DLL: its interface/DLL version export (S4_Main checks these when it
loads the engines, so the reconstructed engines must return the same
values; recorded in VERSIONS).
RTComp: zlib crc32 (0x10013F3A, relative to the image base) against
Python's zlib: proves the embedded zlib 1.1.3 CRC is unmodified.
MapAccess: the original decompressor (tools/x86oracle/unpack.py) unpacks
the first game.lib entry to the size its directory states.
Utility: BGRToRGB swaps R and B in place (cdecl buffer, width, height;
24-bit pixels, rows here already DWORD-aligned).
"""

import os
import random
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from oracle import Oracle  # noqa: E402

MODULES = ["S4_Main.exe", "GfxEngine.dll", "GuiEngine2.dll", "EventEngine.dll",
           "SoundEngine.dll", "VideoEngine.dll", "EconomyAI.dll", "MapAccess.dll",
           "MapGenerator.dll", "SaveGameAccess.dll", "Utility.dll", "RTComp.dll",
           "BB_Support.dll", "S4_BBGCClient.dll"]


def model_565(r, g, b):
    q = lambda c, m: (c * m + 127) // 255
    return (q(r, 31) << 11) | (q(g, 63) << 5) | q(b, 31)


VERSIONS = {
    ("GfxEngine.dll", "?GetGfxInterfaceVersion@@YGIXZ"): 0xe5,
    ("GuiEngine2.dll", "?GetGuiInterfaceVersion@@YGIXZ"): 0x78,
    ("EventEngine.dll", "?GetEvnInterfaceVersion@@YGHXZ"): 0x5,
    ("SoundEngine.dll", "?GetSoundInterfaceVersion@@YGIXZ"): 0x97,
    ("VideoEngine.dll", "?GetVideoInterfaceVersion@@YGIXZ"): 0x97,
    ("EconomyAI.dll", "?InterfaceVersion@IAIEcoSectorAI@@SGHXZ"): 0x2,
    ("MapAccess.dll", "?GetMapAccessInterfaceVersion@@YGHXZ"): 0x69,
    ("MapGenerator.dll", "?GetRandomMapGeneratorInterfaceVersion@@YGHXZ"): 0x5,
    ("SaveGameAccess.dll", "?GetSaveGameAccessInterfaceVersion@@YGHXZ"): 0x66,
    ("Utility.dll", "?Version@@YAHXZ"): 0x100,
    ("RTComp.dll", "GetLibVersion"): 0x1,
    ("BB_Support.dll", "?BBSupportDllVersion@@YGIXZ"): 0x146,
    ("S4_BBGCClient.dll", "?GetS4BBGCClientDLLVersion@@YGHXZ"): 0x1,
}
RTCOMP_CRC32 = 0x10013F3A - 0x10000000


def check_versions(o):
    bad = 0
    for (mod, name), want in VERSIONS.items():
        got = o.call(o.export(mod, name))[0]
        ok = want is None or got == want
        bad += not ok
        print(f"{mod:20s} {name.split('@')[0].lstrip('?'):40s} {got:#x}{'' if ok else f' (expected {want:#x})'}")
    return bad


def check_crc32(o):
    import zlib
    f = o.base("RTComp.dll") + RTCOMP_CRC32
    rnd = random.Random(7)
    bad = 0
    for n in (0, 1, 5, 64, 1000, 4099):
        data = bytes(rnd.randrange(256) for _ in range(n))
        buf = o.alloc(max(n, 1))
        o.write(buf, data)
        got = o.call(f, stack=[0, buf, n])[0]
        bad += got != zlib.crc32(data)
    print(f"RTComp crc32: {6 - bad}/6 match zlib")
    return bad


def check_bgr(o):
    f = o.export("Utility.dll", "BGRToRGB")
    px = bytes(range(24))                 # 4x2 pixels, 12-byte rows
    buf = o.alloc(len(px))
    o.write(buf, px)
    o.call(f, stack=[buf, 4, 2])
    got = o.read(buf, len(px))
    want = b"".join(px[i:i + 3][::-1] for i in range(0, 24, 3))
    print("Utility BGRToRGB:", "match" if got == want else f"differs: {got.hex()}")
    return got != want


def check_unpack():
    import struct
    from unpack import Unpacker
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    sys.path.insert(0, os.path.join(root, "tools"))
    from s4_lib import read_lib
    from oracle import exe_dir
    data, entries = read_lib(os.path.join(os.path.dirname(exe_dir()), "game.lib"))
    e = next(x for x in entries if x["packed"])
    out = Unpacker().unpack(data[e["offset"]:e["offset"] + e["stored"]], e["size"])
    ok = len(out) == e["size"] and out[:1] in (b"[", b";", b"/")
    print(f"MapAccess unpack {e['name']}: {e['stored']} -> {len(out)} bytes, {'ok' if ok else 'unexpected'}")
    return not ok


def main():
    o = Oracle(MODULES)
    o.stub_crt()
    f = o.export("GfxEngine.dll", "?ConvertRgbToHicol@IGfxEngine@@SGGHHH@Z")
    cases = [(c, 0, 0) for c in range(256)] + [(0, c, 0) for c in range(256)] + \
            [(0, 0, c) for c in range(256)]
    rnd = random.Random(4)
    cases += [(rnd.randrange(256), rnd.randrange(256), rnd.randrange(256)) for _ in range(2000)]
    bad = 0
    for rgb in cases:
        got = o.call(f, stack=list(rgb))[0] & 0xFFFF
        if got != model_565(*rgb):
            bad += 1
            if bad <= 5:
                print(f"ConvertRgbToHicol{rgb}: original {got:#06x}, model {model_565(*rgb):#06x}")
    print(f"ConvertRgbToHicol: {len(cases) - bad}/{len(cases)} match")
    bad += check_versions(o)
    bad += check_crc32(o)
    bad += check_bgr(o)
    bad += check_unpack()
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
