# Blue Byte data file header (Gfx/, Snd/)

Status: from the files only (2026-10-30); field meanings to be confirmed
in GfxEngine/S4_Main (Ghidra). All values little-endian.

Every file in `Gfx/` and the `Snd/0.snd`/`0.sil` pair starts with a
20-byte header:

| Offset | Size | Meaning |
|---|---|---|
| 0x00 | u32 | file type (below) |
| 0x04 | 12 | zero in every file seen |
| 0x10 | u32 | entry count (number of groups / images / palettes) |
| 0x14 | … | type-specific; for index files the offset table starts here |

| Type | Files | Content |
|---|---|---|
| 0x8000 | most `N.gfx`, `.gh5/.gh6`, `.gl5/.gl6` | image data (sprites, landscape textures) |
| 0x8001 | `.p24–.p26`, `.p44–.p46` | palettes / colour tables |
| 0x8002 | `0.snd` | sound data (RIFF WAVE blocks) |
| 0x8003 | `.gil .dil .jil .pil .sil .pi2 .pi4`, `.pa5/.pa6`, a few `.gfx` | index / offset tables |

Index files (type 0x8003): `count` u32 offsets follow at 0x14; the first
one is often 0x14 itself (the header size), so offsets are absolute file
offsets into the matching data file. The letters name what is indexed
(g = graphics, d = direction, j = job/animation, p = palette, s = shadow;
to be confirmed).

## Pixel format suffixes

The last digit of palette and landscape extensions is the pixel format,
confirmed by the colour key in the first palette entry:

| Suffix | Format | Colour key |
|---|---|---|
| 4 (`.p24`, `.p44`) | ARGB4444 | 0x0F0F / 0xFF0F pattern |
| 5 (`.p25`, `.p45`, `.pa5`, `.gh5`, `.gl5`) | RGB555 | 0x7C1F (magenta) |
| 6 (`.p26`, `.p46`, `.pa6`, `.gh6`, `.gl6`) | RGB565 | 0xF81F (magenta) |

Mac OS "thousands of colors" is xRGB1555 big-endian, so the port reads the
`5` variants and swaps the bytes once at load. `IGfxEngine::ConvertRgbToHicol`
defaults to 565 (oracle, tools/x86oracle/test_modules.py); the engine's
555 mode must be selected the way the original does on a 555 card.

`p2x` palettes are half the size of `p4x` (16404 vs 32788 bytes for one
entry): presumably 2 vs 4 shade levels (to be confirmed).

## Landscape textures

`2.gh5/.gh6` (8.7 MB) and `2.gl5/.gl6` (2.2 MB): one entry each, u32 at
0x14 = 0x2C01000x (bytes 01 00 01 2C / 00 00 01 2C): presumably
high/low texture quality (`TextureQuality` setting) of 300 (0x12C) px
tiles. `41.*` are the add-on's set.
