# Map and save game container

Status 2026-10-30: container, header cipher and chunk walk verified on
`Map/Tutorial/Tutorial01.map` (version 0x1F) and `Map/User/Athos.map`
(version 0x28) with `tools/s4_chunks.py`: the chunk chain ends exactly at
the end of the file. Payloads unpack with the original decompressor in the
oracle (`tools/x86oracle/unpack.py`). Chunk contents beyond the ones
below: Phase 2/4.

Source: MapAccess.dll `MA_OpenMapFile` (0x19C01130) and helpers; S4_Main
and SaveGameAccess.dll use the same container (save games start with the
same encrypted header bytes as maps).

## Layout (little-endian)

| Offset | Size | Meaning |
|---|---|---|
| 0 | u32 | checksum over bytes 8..end (0x19C025C0, checked when the caller asks for it) |
| 4 | u32 | version: 0x1F, or 0x28 (MapAccess sets an extra flag) — anything else is rejected |
| 8 | … | chunks |

Chunk = 24-byte header (encrypted) + `packed` payload bytes.

| Header offset | Size | Meaning |
|---|---|---|
| 0x00 | u32 | chunk type in the low 16 bits |
| 0x04 | u32 | packed size (bytes in the file after the header) |
| 0x08 | u32 | unpacked size |
| 0x0C | u32 | varies per chunk (checksum of the payload?) |
| 0x10 | u32 | 0 so far |
| 0x14 | u32 | for the map-area chunks: edge length of the map (0x100 = 256, 0x2C0 = 704) |

The chain ends at type 0 (or 5). Unknown types are skipped by the packed
size; every file contains several chunks with large, random-looking type
numbers (e.g. 0x05C3, 0x0581) that MapAccess skips — decoys or chunks only
S4_Main reads (to be checked in S4_Main).

Types MapAccess reads: 1 (24 bytes, general map info), 2 and 3 (player /
team setups, via helper functions), 4 (preview: edge² × u16, read when a
preview is wanted; edge must be 128..1024), 7/8/9 (flags only), 0x0B,
0x0C, 0x0E, 0x0F (text blocks up to 0x2000 bytes: description, hints,
names), 0x40/0x41 (flags), 0x42 (20 bytes). Types 6 and 0x0D hold
edge² × 4 bytes (landscape, objects?); 0x10 is the map's **Lua script as
source text** (unpacked it starts with Lua comment lines), so no Lua
bytecode and no byte order issue. Contents per type: Phase 2/4.

## Header cipher

Three 32-bit LFSRs in an alternating-step arrangement; each output bit is
the XOR of the current output bits of registers B and C, register A selects
which of B/C steps. 8 steps per byte, MSB first; the byte is XORed onto the
data.

- Constructor 0x19C03130: initial values 0x13579BDF / 0x2468ACE0 /
  0xFDB97531, feedback taps 0x80000062 / 0x40000020 / 0x10000002, shift
  masks 0x7FFFFFFF / 0x3FFFFFFF / 0x0FFFFFFF, set masks 0x80000000 /
  0xC0000000 / 0xF0000000.
- Key setup 0x19C031E0: the key text (at least 12 characters; "Default
  Seed" when empty) feeds 4 bytes into each register (A from key[0..3],
  B from key[4..7], C from key[8..11]); a zero register falls back to its
  initial value.
- Map chunk headers use the fixed key "01234567890123456789" and a new
  cipher object per header (0x19C02630), so all headers share one 24-byte
  keystream.

Model: `tools/s4_chunks.py` (`Lfsr3`).

## Payload

`0x19C023D0(buffer, packed, unpacked)` copies the packed bytes and runs a
stream decompressor (0x19C030D0 create, 0x19C030F0 step → 0x19C053A0,
0x19C03110 destroy) in place; the payload itself is not encrypted. The
same compressor packs the `.lib` archives (re/formats/lib.md).

Algorithm (outline from 0x19C053A0; full reconstruction in Phase 2): an MSB
first bit reader; a 4-bit group index selects a code length and base from
a 16-entry table, giving a symbol through a frequency-sorted symbol table
(0x112 symbols). Symbols 0–0xFF are literals (also written into a 64 KB
history ring), 0x100–0x10F match lengths (from 0x108 with extra bits from
a static table), 0x110 rebuilds the symbol order from the counted
frequencies and re-reads the 16 group lengths (unary coded), 0x111 ends the
stream. Each match is followed by a 3-bit distance class plus extra bits
(static table) into the history ring.

Reconstructed: `retro68/BaseLib/Unpacker.cpp` (S4_Main 0x005A0CE0, the
same code as MapAccess 0x19C053A0), byte-identical to the original on all
game.lib entries and map chunks (`tools/x86oracle/test_unpacker.py`).

## Save games (2026-11-02)

`Save\<name>.exe` is a small Windows program (the template
`gamedata\map.dat` from game.lib) followed by a map container. Its PE
section `sivmap` points (PointerToRawData) at a u32 that holds the file
offset of the container (0x1A00 in the reference's `Testspiel.exe`,
version 0x1F). The game's reader (S4_Main.exe 0x00406DE0 with the section
lookup 0x00582500) uses offset 0 for files without an `MZ` header (maps).
Saving writes the program's size there (0x00406DE0 mode 2).

Chunk 0x82, CGameChunkGeneral (reader 0x004077C0, vtable 0x005D91B0),
a raw little-endian stream:

| Stream offset | Size | Field |
|---|---|---|
| 0x000 | u32 | mark 0x2D642B9B |
| 0x004 | u32 | stream version (8; fields below from version 3 on) |
| 0x008 | u32 | +0x04: low 16 bits 8; bits 16-23 the products the save needs |
| 0x00C | u32 | +0x10: kind (1 single player, 2 network, 3 campaign) |
| 0x010 | 4 x u32 | +0x14 .. +0x20 (2, 0x32, 0x5EC, 0x240 in the test save) |
| 0x020 | 0x40 | +0x24: the player's name, UTF-16 |
| 0x060 | 0x100 | +0x64: the map path (`Map\Singleplayer\AllGreen.map`) |
| 0x160 | 0x1A | +0x164: the date shown in the list (`31. Okt, 2026, 20:21`) |
| 0x17A | 2 x u32 | +0x180, +0x184 |
| 0x182 | 8 x | players (0x00407750): u32 version; version 1 adds u32, 0x40 bytes UTF-16 name, 3 x u32, 1 byte |
| ... | 4 x u32 | +0x428, +0x838, +0x848, +0x84C |
| ... | u8 | +0x08: the campaign (0x19 and above read as 0) |
| ... | u32 | +0x0C |
| ... | u32 | mark 0x2D642B9C |

Stream versions 4 and 5 add blocks after that (0x400 bytes at +0x42C
between marks 0x7D642B9B/0x8D642B9C; bytes at +0x834, +0x82C..+0x833).
The list (0x004E65F0) needs version 8 and checks the product bits:
0x10000 Mission CD, 0xA0000 add-on, 0x40000 add-on or Mission CD 2/3,
0x500000 Mission CD 2, 0x200000 Mission CD 2 or 3, 0x800000 Mission CD 3.
