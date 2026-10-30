# .lib archives (game.lib, gfx.lib)

Status 2026-10-30: directory verified on both archives with
`tools/s4_lib.py` (every entry ends inside the data area, the last entry
ends exactly at the directory); all 182 game.lib entries unpack with the
original decompressor in the x86 oracle.

Source: S4_Main.exe 0x0059CF60 (`CLibManager::OpenLib`, opened for
`game.lib` and `gfx.lib` by 0x004EC100). Little-endian.

## Directory

The **last u32 of the file** is the file offset of a 24-byte directory
header:

| Offset | Size | Meaning |
|---|---|---|
| 0x00 | u32 | unknown (0x1C71 in game.lib, 0x20BC in gfx.lib; checksum?) |
| 0x04 | u32 | magic 0x1000 (else the open fails with code 7) |
| 0x08 | u32 | size of the folder name block |
| 0x0C | u32 | folder count |
| 0x10 | u32 | size of the file name block |
| 0x14 | u32 | file count |

Then, in sequence: the folder names, the file names (both as consecutive
zero-terminated strings; folders may contain `\`), and one 24-byte entry
per file:

| Offset | Size | Meaning |
|---|---|---|
| 0x00 | u32 | data offset in the archive |
| 0x04 | u32 | stored size |
| 0x08 | u32 | original size |
| 0x0C | u16 | folder index; 0xFFFF = root (files of the root are registered first) |
| 0x0E | u16 | unknown (0 in game.lib, varying in gfx.lib) |
| 0x10 | u32 | 1 = compressed (LZ + adaptive Huffman, re/formats/map.md "Payload"), 0 = stored |
| 0x14 | u32 | unknown (not needed to list or unpack; Phase 2) |

The game registers each file under `<folder>\<name>` in a lookup that the
file layer consults before the disk (presumably: archive entries overlay
or replace loose files; to be confirmed in Phase 2).

## Contents

- `game.lib` (182 files, all compressed): `Config\` (11 .cfg),
  `GameData\` (9), `Menu\` (9), `Script\` (campaign/mission Lua scripts as
  `.txt`, also `Script\Internal`, `Script\MissionCD\Singleplayer`, ...),
  `Txt\s4_texts.datN` — one text database per language index N (0 English,
  1 German, ... 14 files; indices 7 and 14–17 absent). This is how one data
  set serves every language (`Language` in `Config/MiscData1.cfg`).
- `gfx.lib` (272 files, stored): `Gfx\` index and palette files
  (`.gil .dil .jil .pil .sil .pa5 .pa6 ...`) for the graphics in `Gfx/`.

## Mac port

Read field by field (byte swap), names are Latin-1, folder separator `\`.
The archive files keep their names inside the bundle; HFS limits do not
apply to names inside an archive.
