# Map and save game container

Status 2026-10-30: container, header cipher and chunk walk verified on
`Map/Tutorial/Tutorial01.map` (version 0x1F) and `Map/User/Athos.map`
(version 0x28) with `tools/s4_chunks.py`: the chunk chain ends exactly at
the end of the file. Payload compression and chunk contents: open.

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
edge² × 4 bytes (landscape, objects?); 0x10 is large in every map (Lua
script?). Contents per type: Phase 2/4.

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
stream decompressor (0x19C030D0 create, 0x19C030F0 step, 0x19C03110
destroy) in place. Algorithm: open (Phase 2; check whether the payload is
encrypted too).
