# GUI sets (game.lib `Menu\GUISet*.DAT`)

Status 2026-10-30: header and dialog layout verified by drawing the main
menu (GuiEngine2 0x188039F0 OpenDialog, 0x18803C70 draw); control fields
partly open (m2.2). Little-endian; packed in game.lib.

| Offset | Size | Meaning |
|---|---|---|
| 0x00 | u32 | 1 |
| 0x04 | u32 | dialog count (`GUISetStartscreens.dat`: 23) |
| 0x08 | u32 | 0 |
| 0x0C | u32 | file size |
| 0x10 | u32[count] | offset of each dialog |

Dialog (ids 0-based; IGuiEngine::Init/OpenDialog take the id):

| Offset | Size | Meaning |
|---|---|---|
| 0x00 | u16 | GUI layer (GfxEngine GUI surface 0..13) |
| 0x02 | u16 | x |
| 0x04 | u16 | y |
| 0x06 | u16 | width (800 for full screens) |
| 0x08 | u16 | height (600) |
| 0x0A | u16 | background image in the GUI gfx file (`Gfx/0.gfx`) |
| 0x0C | u16 | control count |
| 0x0E | u16 | flags: 1 = colours 0 and 1 become 0x001F, 2 = no background image |

Then 0x24 bytes per control: u16 x, y, width, height at +0; image ids
(+0x08, +0x0E pressed), text id (+0x0A), type (u8 +0x18), flags (u8
+0x1B), redraw flag (u8 +0x23, written by the engine). The main menu
(`CStateMainMenu`, S4_Main 0x004D6050) is dialog 0 of
`GUISetStartscreens.dat`: background 44, 21 controls.
