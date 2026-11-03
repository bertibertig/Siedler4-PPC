"""Reference random maps: runs the original MapGenerator.dll in the x86
oracle (InitRandomMap, CreatePreview, GenerateRandomMap) with a Python
model of S4_Main's CMapGeneratorHost (vtable 0x005E8DF8) and writes what
the game would store: the preview (160x160 RGB555), chunk 0xD (landscape,
4 bytes per tile), chunk 6 (objects, 4 bytes per tile) and the players'
start positions. The port's reconstruction (Engines/MapGenerator) must
produce the same bytes from the same parameters.

    uv run -q --with unicorn==2.1.1 --with pefile python -I \
        tools/x86oracle/mapgen_ref.py OUTDIR [--seed N] [--size N] \
        [--players N] [--param OFFSET=VALUE ...]

OUTDIR must be outside the repository (the output is derived game data).
--raw records the DLL boundary instead (for tools/mapgen_test): the
landscape and objects as the DLL hands them to Finish, every PlaceObject
call (accepted without touching the objects) and the starts.
The host's object footprints come from GameData\\ObjectInfo.xml in
game.lib (tools/s4_lib.py), the terrain flags from S4_Main.exe's static
initializer 0x004010D0 (run in the oracle as well).
"""

import argparse
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
from oracle import Oracle, ROOT  # noqa: E402
from unicorn.x86_const import UC_X86_REG_ECX, UC_X86_REG_FPCW  # noqa: E402

# __ftol: ST0 truncated to EDX:EAX, popped (MSVCRT's own sequence).
FTOL = bytes.fromhex("55 8BEC 83EC0C D97DFE 668B45FE 80CC0C 668945FC D96DFC"
                     " DF7DF4 D96DFE 8B45F4 8B55F8 C9 C3".replace(" ", ""))
# _CIpow: ST1 ** ST0 -> ST0 by repeated multiplication (the generator only
# raises small integers, also negative ones, to the power 2 or 3).
CIPOW = bytes.fromhex("83EC04 DB1C24 D9E8 FF0C24 7C04 D8C9 EBF7 DDD9 83C404 C3"
                      .replace(" ", ""))

SPECIAL_TYPES = (0xD1, 0xD2, 0xA2, 0xFF, 0xD3)


def controlfp_to_hw(value, old_hw):
    """MSVC _controlfp's abstract word to the x87 control word."""
    hw = old_hw & ~0x0F3F
    for bit, hw_bit in ((0x10, 0x01), (0x80000, 0x02), (0x08, 0x04), (0x04, 0x08),
                        (0x02, 0x10), (0x01, 0x20)):
        if value & bit:
            hw |= hw_bit
    hw |= {0: 0x0000, 0x100: 0x0400, 0x200: 0x0800, 0x300: 0x0C00}[value & 0x300]
    hw |= {0: 0x0300, 0x10000: 0x0200, 0x20000: 0x0000, 0x30000: 0x0000}[value & 0x30000]
    return hw


def hw_to_controlfp(hw):
    value = 0
    for bit, hw_bit in ((0x10, 0x01), (0x80000, 0x02), (0x08, 0x04), (0x04, 0x08),
                        (0x02, 0x10), (0x01, 0x20)):
        if hw & hw_bit:
            value |= bit
    value |= {0x0000: 0, 0x0400: 0x100, 0x0800: 0x200, 0x0C00: 0x300}[hw & 0x0C00]
    value |= {0x0300: 0, 0x0200: 0x10000, 0x0000: 0x20000, 0x0100: 0x20000}[hw & 0x0300]
    return value


def defines():
    import pefile
    src = open(os.path.join(ROOT, "tools", "make_exedata.py")).read()
    m = re.search(r"DEFINE_NAMES = \((0x[0-9A-Fa-f]+), (0x[0-9A-Fa-f]+)\)", src)
    start, stop = int(m[1], 16), int(m[2], 16)
    from oracle import exe_dir
    pe = pefile.PE(os.path.join(exe_dir(), "S4_Main.exe"))
    base = pe.OPTIONAL_HEADER.ImageBase
    image = pe.get_memory_mapped_image()
    names = {}
    for at in range(start, stop, 8):
        pointer, value = struct.unpack_from("<II", image, at - base)
        end = image.index(b"\0", pointer - base)
        names[image[pointer - base:end].decode()] = value
    return names


def object_info(xml_path):
    """0x004100E0: per map object type (define - 1) the flag, inner and
    outer footprint rings (CLandscapeObjectMgr +0x962C + type * 8)."""
    text = open(xml_path, "rb").read().decode("latin-1")
    names = defines()
    info = {}
    for m in re.finditer(r'<object id="([^"]+)">(.*?)</object>', text, re.S):
        value = names.get(m[1], 0)
        kind = value - 1
        if not 0 <= kind < 0x122:
            continue
        def field(tag):
            f = re.search("<%s>([^<]*)</%s>" % (tag, tag), m[2])
            return int(f[1]) if f else 0
        blocking, building = field("blocking") & 0xFF, field("building") & 0xFF
        if kind == 0xD8:
            building = 1
        special = kind in SPECIAL_TYPES
        if blocking < 1 and special:
            info[kind] = (1, 1, (building + 1) & 0xFF)
        else:
            info[kind] = (0, blocking, (blocking + building) & 0xFF)
    return info


class Host:
    """CMapGeneratorHost (0x004F1640) in Python."""

    def __init__(self, o, params, info, terrain, spiral, rings):
        self.o, self.params, self.info, self.terrain = o, params, info, terrain
        self.spiral, self.rings = spiral, rings
        self.size = max(0x40, min(0x400, params["size"])) & ~0x3F
        self.players = max(1, min(9, params["players"]))
        self.starts = {}
        self.landscape = self.objects = 0
        self.raw, self.places = False, []

    def ring_first(self, ring):
        return self.rings[ring]

    def alloc(self, o, args):                    # +0x04 (0x004F1860)
        count = self.size * self.size
        self.landscape = o.alloc(count * 4)
        self.objects = o.alloc(count * 4)
        o.write(self.landscape, bytes([0, 7, 0, 0]) * count)
        return 0

    def finish(self, o, args):                   # +0x08 (0x004F1930)
        if self.raw:
            count = self.size * self.size
            self.raw_land = o.read(self.landscape, count * 4)
            self.raw_objs = o.read(self.objects, count * 4)
            return 0
        n, count = self.size, self.size * self.size
        land = bytearray(o.read(self.landscape, count * 4))
        objs = bytearray(o.read(self.objects, count * 4))
        for tile in range(count):
            height = land[tile * 4]
            up = land[(tile - n) * 4] if tile >= n else height
            down = land[(tile + n) * 4] if tile < count - n else height
            d = up - down
            nibble = ((d >> 1) + 8) & 0xFF if d != 0 else 8
            land[tile * 4 + 2] = (land[tile * 4 + 2] & 0xF0) | (nibble & 0x0F)
            if self.terrain[land[tile * 4 + 1]] & 0x10:
                objs[tile * 4 + 2] |= 1
        o.write(self.landscape, land)
        o.write(self.objects, objs)
        return 0

    def place(self, o, args):                    # +0x18 (0x004F1990)
        x, y, kind = args[0], args[1], args[2] & 0xFF
        if self.raw:
            self.places.append((x, y, args[2]))
            return 1
        n = self.size
        if x >= n or y >= n:
            return 0
        def tile_ok(tx, ty, need_empty):
            if not (0 <= tx < n and 0 <= ty < n):
                return False
            b = o.read(self.objects + (ty * n + tx) * 4, 4)
            return (not need_empty or b[0] == 0) and (b[2] & 0x43) == 0
        flag, inner, outer = self.info.get(kind, (0, 0, 0))
        if not tile_ok(x, y, True):
            return 0
        first_inner, first_outer = self.ring_first(inner), self.ring_first(outer)
        if not flag:
            for e in range(first_inner):
                dx, dy = self.spiral[e]
                if not tile_ok(x + dx, y + dy, True):
                    return 0
        for e in range(first_inner, first_outer):
            dx, dy = self.spiral[e]
            if not tile_ok(x + dx, y + dy, False):
                return 0
        base = self.objects + (y * n + x) * 4
        o.write(base, bytes([kind]))
        def orflag(tx, ty, bits):
            at = self.objects + (ty * n + tx) * 4 + 2
            o.write(at, bytes([o.read(at, 1)[0] | bits]))
        if not flag:
            for e in range(first_inner):
                dx, dy = self.spiral[e]
                orflag(x + dx, y + dy, 0x41)
        else:
            orflag(x, y, 0x42)
        for e in range(first_inner, first_outer):
            dx, dy = self.spiral[e]
            orflag(x + dx, y + dy, 0x40)
        return 1

    def set_start(self, o, args):                # +0x1C (0x004F1C30)
        if 0 < args[0] < 9:
            self.starts[args[0]] = (args[1], args[2])
        return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--seed", type=int, default=12345)
    ap.add_argument("--size", type=int, default=256)
    ap.add_argument("--players", type=int, default=2)
    ap.add_argument("--param", action="append", default=[],
                    help="OFFSET=VALUE: a dword of SRandomMapParams (0xB8 bytes)")
    ap.add_argument("--lib", default=None, help="extracted game.lib folder")
    ap.add_argument("--raw", action="store_true", help="record the DLL boundary")
    ap.add_argument("--trace", action="append", default=[],
                    help="DLL address (preferred base): print 4 stack args and the RNG seed")
    a = ap.parse_args()
    if os.path.abspath(a.out).startswith(ROOT + os.sep):
        sys.exit("OUTDIR must be outside the repository")
    os.makedirs(a.out, exist_ok=True)

    o = Oracle(["S4_Main.exe", "MapGenerator.dll"])
    o.stub_crt()
    code = o.alloc(0x100)
    o.write(code, FTOL)
    o.write(code + 0x40, CIPOW)
    for name, target in (("_ftol", code), ("_CIpow", code + 0x40)):
        base, pe = o.images["MapGenerator.dll"]
        for entry in pe.DIRECTORY_ENTRY_IMPORT:
            for imp in entry.imports:
                if imp.name and imp.name.decode() == name:
                    o.write_u32(imp.address - pe.OPTIONAL_HEADER.ImageBase + base, target)

    def controlfp(o2, args):
        old = o2.uc.reg_read(UC_X86_REG_FPCW)
        new_hw = controlfp_to_hw((hw_to_controlfp(old) & ~args[1]) | (args[0] & args[1]), old)
        o2.uc.reg_write(UC_X86_REG_FPCW, new_hw)
        return hw_to_controlfp(old)
    o.stub_import("MSVCRT.dll!_controlfp", controlfp)

    o.call(0x004010D0)                           # terrain flags 0x00681CF8
    terrain = o.read(0x00681CF8, 0x100)
    import pefile  # noqa: F401
    exe = o.images["S4_Main.exe"][0]
    spiral = [struct.unpack_from("<bb", o.read(0x0066E6EC + 4 * i, 2)) for i in range(20000)]
    rings = [struct.unpack("<H", o.read(0x0066E5BC + 4 * r, 2))[0] for r in range(40)]
    del exe

    lib = a.lib or os.environ.get("S4_LIB_DIR")
    if not lib:
        sys.exit("--lib (extracted game.lib) is needed for ObjectInfo.xml")
    info = object_info(os.path.join(lib, "GameData", "objectInfo.xml"))

    params = bytearray(0xB8)
    struct.pack_into("<I", params, 4, a.seed)
    struct.pack_into("<I", params, 8, a.size)
    struct.pack_into("<I", params, 0x20, a.players)
    for p in a.param:
        off, val = p.split("=")
        struct.pack_into("<I", params, int(off, 0), int(val, 0) & 0xFFFFFFFF)
    host = Host(o, {"size": a.size, "players": a.players}, info, terrain, spiral, rings)
    host.raw = a.raw

    # the host object: vtable of trampolines into Python
    tramp = o.alloc(0x100, fill=b"\xC3")
    vtable = o.alloc(0x40)
    obj = o.alloc(0x200)
    o.write(obj + 0xC, bytes(params))           # the copy the DLL may read
    struct.pack_into("<I", params, 8, host.size)
    handlers = [
        (lambda o2, a2: 2, 0),                  # +0x00 version
        (host.alloc, 4),                         # +0x04
        (host.finish, 0),                        # +0x08
        (lambda o2, a2: host.size, 0),           # +0x0C
        (lambda o2, a2: host.landscape, 0),      # +0x10
        (lambda o2, a2: host.objects, 0),        # +0x14
        (host.place, 12),                        # +0x18
        (host.set_start, 12),                    # +0x1C
        (lambda o2, a2: 0, 0),                   # +0x20
        (lambda o2, a2: 0, 4),                   # +0x24
    ]
    for i, (func, pop) in enumerate(handlers):
        o.stub(tramp + i * 8, func, pop)
        o.write_u32(vtable + i * 4, tramp + i * 8)
    o.write_u32(obj, vtable)
    pparams = o.alloc(0xB8)
    o.write(pparams, bytes(params))

    from unicorn import UC_HOOK_CODE
    from unicorn.x86_const import UC_X86_REG_ESP
    dll_base, dll_pe = o.images["MapGenerator.dll"]
    shift = dll_base - dll_pe.OPTIONAL_HEADER.ImageBase
    for t in a.trace:
        def trace(uc, address, size, _):
            esp = uc.reg_read(UC_X86_REG_ESP)
            args = [v - (1 << 32) if v >> 31 else v for v in o.read_u32(esp + 4, 4)]
            rng = o.read_u32(o.read_u32(0x1A80907C + shift))
            print("trace %08x" % (address - shift), *args, "seed %08x" % rng)
        o.uc.hook_add(UC_HOOK_CODE, trace, begin=int(t, 0) + shift, end=int(t, 0) + shift)

    o.uc.reg_write(UC_X86_REG_FPCW, 0x27F)
    # the DLL's only static constructor (its _initterm table 0x1A809000):
    # the hex spiral 0x1A809080 that river mouths search
    o.call(0x1A8075D0 + shift, max_insns=200_000_000)
    o.call(o.export("MapGenerator.dll", "?InitRandomMap@@YGXPAVIMapGeneratorHost@@PAUSRandomMapParams@@@Z"),
           stack=[obj, pparams], max_insns=2_000_000_000)
    preview = o.alloc(160 * 160 * 2)
    o.call(o.export("MapGenerator.dll", "?CreatePreview@@YGXPAVIMapGeneratorHost@@PAGH@Z"),
           stack=[obj, preview, 160], max_insns=2_000_000_000)
    open(os.path.join(a.out, "preview.rgb555"), "wb").write(o.read(preview, 160 * 160 * 2))
    ok, _ = o.call(o.export("MapGenerator.dll", "?GenerateRandomMap@@YG_NPAVIMapGeneratorHost@@@Z"),
                   stack=[obj], max_insns=4_000_000_000)
    count = host.size * host.size
    if a.raw:
        open(os.path.join(a.out, "landscape.bin"), "wb").write(host.raw_land)
        open(os.path.join(a.out, "objects.bin"), "wb").write(host.raw_objs)
        with open(os.path.join(a.out, "places.txt"), "w") as f:
            for x, y, kind in host.places:
                f.write("%d %d %d\n" % (x, y, kind))
    else:
        open(os.path.join(a.out, "landscape.bin"), "wb").write(o.read(host.landscape, count * 4))
        open(os.path.join(a.out, "objects.bin"), "wb").write(o.read(host.objects, count * 4))
    with open(os.path.join(a.out, "starts.txt"), "w") as f:
        for p in sorted(host.starts):
            f.write("%d %d %d\n" % (p, *host.starts[p]))
    print("generated:", ok & 0xFF, "size", host.size, "starts", host.starts)


if __name__ == "__main__":
    main()
