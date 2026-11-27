#!/usr/bin/env python3
"""Extracts data tables from the user's own S4_Main.exe into S4ExeData.dat
for S4Main/ExeData.cpp (build step, run by CMake and host_run.sh; the
file is game data and never enters the repository). The port reads
tables the original keeps in its executable from there instead of
copying them into the source.

    python3 -I tools/make_exedata.py S4_Main.exe GfxEngine.dll OUT.dat

Only the GOG release V2.50.1516 is known; another exe is refused.

File format (little-endian):
    "S4EX", u32 version 1, u16 table count
    per table: char name[16] (NUL padded), u32 size, the bytes as in the exe
"""

import struct
import sys

import os
import pefile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))  # -I leaves tools/ out
import gfx_ctor  # noqa: E402
import lua_tables  # noqa: E402

# name, virtual address, size
TABLES = [
    # CStateCredits' pages (0x00534AF0): 0x9E x {title text, second title
    # text, body text, ticks shown}.
    ("credits", 0x00660AA8, 0x9E * 16),
    # CStateBriefing's campaign texts (0x004C2420): per campaign (Romans,
    # Vikings, Mayas: 3 missions; Dark Tribe: 12) four arrays of text ids
    # (goal, description, tips, title).
    ("campaignbrief", 0x00651C58, 0x150),
    # The missions' pictures (0x005FD844): image ids, 12 per campaign.
    ("campaignimages", 0x005FD844, 5 * 12 * 4),
    # The game settings screen's images (0x005394C0): team[8], colour[9],
    # tribe[6], ping[4], ready[7], then {image, pressed, tooltip} per
    # slot kind [4].
    ("gsimages", 0x005FDE90, 46 * 4),
    # CGfxManager's directions per job of each Gfx file (0x00586160).
    ("gfxdirections", 0x00604A30, 42 * 4),
    # The settler types' classes (0x00454A30 copies them to 0x0072E0B4 and
    # 0x0072E0FC): {type, class, second class, 0} until type 0; class 2
    # soldiers take a tower's ground places, 3 its top ones (0x00432790).
    ("settlerclasses", 0x005C9120, 31 * 4),
    # The tiles around a tile, nearest first (0x0066E6EC): {s8 dx, s8 dy,
    # u8 ring, u8 direction}; entry 0 is the tile itself. The rings' first
    # and last entries as u16 pairs from ring 2 on (0x0066E5C4: ring 5 ends
    # at 90, ring 16 at 810). The whole table: 20000 entries (AddSettlers
    # 0x00455370 walks all of them, AddPileEx 0x0041B6F0 10000), the ring
    # pairs up to the table (ring 0x4A, AddBuildingEx 0x00424940).
    ("spiral", 0x0066E6EC, 20000 * 4),
    ("spiralrings", 0x0066E5C4, (0x0066E6EC - 0x0066E5C4)),
    # The near spiral (0x005F8130, bound 0x005F8C74): {s8 dx, s8 dy, ...}
    # around a tile, nearest first; the walking's way off blocked ground
    # (0x00524700) and its ring 2 (0x00681E58, entries 7-18).
    ("nearspiral", 0x005F8130, 721 * 4),
    # The campaign progress cipher's key (0x004E98C0), 20 characters.
    ("progresskey", 0x00655598, 20),
    # The goods' GUI entries (0x005FAE30), 20 bytes per good 0-0x2A: the
    # picture (0x00572190), two more images, the tooltip and its second
    # text (the building windows, 0x0052B670).
    ("goodsgui", 0x005FAE30, 0x2B * 20),
    # The vehicles' static records (0x005CAC38-0x005CB057, 0x60 bytes
    # apart, 0x58 used) and the list {type, tribe, record address} that
    # CVehicleInfoMgr's Init (0x0046C790) copies them by, until type 0.
    ("vehiclerecords", 0x005CAC38, 0x005CB058 - 0x005CAC38),
    ("vehiclelist", 0x005CB058, 21 * 12),
    # The vehicles' turning (0x0046A0E0, 0x00460D70): per direction 0-5 its
    # step of 16 (0x005CA84C), then per step {turn job, direction, frame,
    # ...} (0x005CA870, 0x14 bytes, 16 steps).
    ("vehicleturns", 0x005CA84C, 0x24 + 16 * 0x14),
    # The vehicles' GUI entries per tribe and vehicle type (tribe * 7 +
    # type, 0x14 bytes: image, two more, tooltip, second tooltip): the
    # workshop window's (0x0052C0B0), the vehicle windows' (0x0052E850)
    # and the vehicle bar's (0x0054D7A0, from type -1).
    ("vehiclegui", 0x005FB2D8, 5 * 7 * 0x14),
    ("vehiclewindow", 0x005FC4A0, 5 * 7 * 0x14),
    ("vehiclebar", 0x005FFF04, 5 * 7 * 0x14),
]

# Tables of GfxEngine.dll's software landscape renderer (0x18C230F0):
# name, virtual address, size.
GFX_TABLES = [
    # terrain type (tile byte 1) -> texture class
    ("gfx.class", 0x18C33A8C, 256),
    # texture class -> texture page of a single class triangle (-1: none)
    ("gfx.page", 0x18C3398C, 256),
    # texture class -> row/column of the transition table
    ("gfx.index", 0x18C33868, 256),
    # per light class the brightness of the light table (0x18C27ED0)
    ("gfx.bright", 0x18C33BF0, 16),
    # per terrain type the types it may border, 16 x s16, -1 ends
    # (CanChangeGround's 0x18C02240)
    ("gfx.ground", 0x18C3119C, 256 * 0x20),
    # the players' default colours, 9 x {r, g, b} as u32 (constructor
    # 0x18C11B90 copies them to 0x18C739EC)
    ("gfx.players", 0x18C337C0, 27 * 4),
]

# The text names (0x005EABD0, used by 0x004F3230): {u32 id, char *name}
# up to 0x005EE7C4, stored as u32 id + NUL-terminated name each.
TEXT_NAMES = (0x005EABD0, 0x005EE7C4)

# All text names (0x005CC9D8, searched by the scripts' Tutorial.ShowText
# 0x00484B90): the same format, 0xEFC entries, id = index.
SCRIPT_TEXT_NAMES = (0x005CC9D8, 0x005D41B8)

# The game's define names (the XML and config files name their entries by
# them; the lookup behind 0x005994E0): {u32 value, char *name}. The table also
# holds the texts' names; DEFINE_PREFIXES keeps the rest (the job parts are
# the group after SETTLER_ up to VEHICLE_, from 0x005DF8C0). Stored sorted by
# name: the port searches it by bisection.
DEFINE_NAMES = (0x005DC720, 0x005E8798)
DEFINE_TEXTS = (0x005E0978, 0x005E8798)

# The settler types' names (0x005C8394, SETTLER_NO_SETTLER ...: {char
# *name, u32}, the type is the index; SettlerValues.xml names the settlers
# by them): the same format with id = type.
SETTLER_NAMES = (0x005C8394, 0x43)


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    pe = pefile.PE(sys.argv[1])
    info = pe.VS_FIXEDFILEINFO[0]
    if (info.FileVersionMS, info.FileVersionLS >> 16) != (0x00020032, 1516):
        sys.exit(f"{sys.argv[1]}: not S4_Main.exe V2.50.1516")
    base = pe.OPTIONAL_HEADER.ImageBase
    image = pe.get_memory_mapped_image()
    out = bytearray(b"S4EX" + struct.pack("<IH", 1, len(TABLES)))
    tables = []
    for name, address, size in TABLES:
        data = image[address - base:address - base + size]
        if len(data) != size:
            sys.exit(f"table {name} outside the image")
        tables.append((name, data))
    for name, (start, stop) in (("textnames", TEXT_NAMES), ("scripttexts", SCRIPT_TEXT_NAMES)):
        names = bytearray()
        for at in range(start, stop, 8):
            text_id, pointer = struct.unpack_from("<II", image, at - base)
            end = image.index(b"\0", pointer - base)
            names += struct.pack("<I", text_id) + image[pointer - base:end] + b"\0"
        tables.append((name, bytes(names)))
    defines = []
    for at in range(*DEFINE_NAMES, 8):
        value, pointer = struct.unpack_from("<II", image, at - base)
        text = image[pointer - base:image.index(b"\0", pointer - base)]
        if not DEFINE_TEXTS[0] <= at < DEFINE_TEXTS[1] or text.startswith(b"JOB_"):
            defines.append((bytes(text), value))
    names = bytearray()
    for text, value in sorted(defines):
        names += struct.pack("<I", value) + text + b"\0"
    tables.append(("defines", bytes(names)))
    names = bytearray()
    for index in range(SETTLER_NAMES[1]):
        pointer = struct.unpack_from("<I", image, SETTLER_NAMES[0] + index * 8 - base)[0]
        end = image.index(b"\0", pointer - base)
        names += struct.pack("<I", index) + image[pointer - base:end] + b"\0"
    tables.append(("settlernames", bytes(names)))
    # the Lua tables of the map scripts (CGameScriptManager)
    tables.append(("lua.consts", lua_tables.constants(pe)))
    tables.append(("lua.funcs", lua_tables.functions(pe)))
    gfx = pefile.PE(sys.argv[2])
    gfx_base = gfx.OPTIONAL_HEADER.ImageBase
    gfx_image = gfx.get_memory_mapped_image()
    if gfx_base != 0x18C00000:
        sys.exit(f"{sys.argv[2]}: not the GfxEngine.dll of V2.50.1516")
    for name, address, size in GFX_TABLES:
        tables.append((name, gfx_image[address - gfx_base:address - gfx_base + size]))
    tables.append(("gfx.transition", gfx_ctor.transition_table(gfx)))
    # terrain type -> minimap {r, g, b} (constructor 0x18C11320)
    tables.append(("gfx.minimap", gfx_ctor.minimap_colours(gfx)))
    out[8:10] = struct.pack("<H", len(tables))
    for name, data in tables:
        out += name.encode().ljust(16, b"\0") + struct.pack("<I", len(data)) + data
    with open(sys.argv[3], "wb") as handle:
        handle.write(out)
    print(f"{len(tables)} tables -> {sys.argv[3]}")


if __name__ == "__main__":
    main()
