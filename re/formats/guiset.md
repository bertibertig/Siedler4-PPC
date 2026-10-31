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

Then 0x24 bytes per control (offsets in bytes):

| Offset | Size | Meaning |
|---|---|---|
| 0x00 | u16[4] | x, y, width, height (in the dialog) |
| 0x08 | u16 | image (GUI gfx id) |
| 0x0A | u16 | control id (the game addresses controls by it) |
| 0x0E | u16 | pressed image |
| 0x10 | u32 | text pointer (type 0x15, set at run time) |
| 0x18 | u8 | type: 4 static text, 5/0x14 edit field, 6 static image, 0xD image button, 0xA slider, ... |
| 0x19 | s8 | text slot (-1 = none; GuiEngine2 assigns one of 80 on SetText) |
| 0x1A | u8 | font template 0-18 (GuiEngine2 0x188092F0) |
| 0x1B | u8 | flags: 1 pressed, 2 shaded, 4 disabled, 8 hidden, 0x40/0x80 ... |
| 0x1E | s8 | text y offset |
| 0x1F | u8 | dialog index |
| 0x20 | u8 | text alignment: 3 left, 4 centred, 5 right (vertically centred, one line) |
| 0x23 | u8 | redraw mark (written by the engine) |

The main menu (`CStateMainMenu`, S4_Main 0x004D6050) is dialog 0 of
`GUISetStartscreens.dat`: background 44, 21 controls (12 button slots
0x9E3-0x9EA/0x9F4-0x9F7, version 0x9EB, copyright 0x9F3, logo 0x9EC,
leaves/mushroom images). Its set-up (0x0053F1D0) fills the buttons from a
12-slot table chosen by the installed products (CExtraCD: Mission CD,
add-on, Mission CD 2, Mission CD 3); without any, slots 1-8 show
Einführung ... Beenden.
