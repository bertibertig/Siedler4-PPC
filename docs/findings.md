# Findings

Facts about the original, with where they come from. Strings and code read
from the binaries are analysis data; nothing here is copied game content
beyond short identifiers.

## Release and binaries (2026-10-30)

GOG "The Settlers 4 Gold" (`goggame-1207659254`), data in German:
`Config/MiscData1.cfg` has `Language = 1`, German ReadMe and manuals. Main
menu shows "V2.50.1516"; the trace log names it "The Settlers IV
V2.50.1516 (Production build 10141202)".

| Module | Linked | Ghidra functions | Code bytes | Role |
|---|---|---|---|---|
| `Exe/S4_Main.exe` | 2003-10-14, MSVC 6 | 11,825 | 1,211,050 | the game; SHA-256 `4b1670e105a2e75da73f6248d8ac88264543c5480b3fa19066a3d61d95ce29b1` |
| `GfxEngine.dll` | 2001-11-20 | 257 | 157,021 | software renderer + optional D3D "hardware" paths, DirectDraw |
| `GuiEngine2.dll` | 2001-11-20 | 108 | 28,985 | dialogs/controls on GfxEngine GUI surfaces, GDI fonts |
| `EventEngine.dll` | 2001-11-20 | 85 | 3,679 | message pump, event/logic objects, save/load of events |
| `SoundEngine.dll` | 2001-12-11 | 218 | 13,911 | Miles (`mss32`) wrapper: samples, playlists, voice chat |
| `VideoEngine.dll` | 2001-11-20 | 32 | 945 | Bink wrapper (`RenderToSurface`, 555/565) |
| `EconomyAI.dll` | 2001-11-20 | 626 | 65,356 | AI economy per eco sector |
| `MapAccess.dll` | 2001-11-20 | 123 | 18,995 | map file header/preview/player data |
| `MapGenerator.dll` | 2001-11-20 | 74 | 23,042 | random maps |
| `SaveGameAccess.dll` | 2001-11-20 | 109 | 16,739 | save game header access |
| `Utility.dll` | 2001-01-23 | 224 | 42,069 | `LoadBmp/SaveBmp/LoadJpeg/SaveJpeg` (IJG JPEG) |
| `RTComp.dll` | 2001-02-15 | 268 | 69,901 | `GetLibInstance`; contains zlib 1.1.3 + libpng 1.0.6 |
| `BB_Support.dll` | 2002-01-22 | 131 | 11,187 | trace files, exceptions, crash reports |
| `S4_BBGCClient.dll` | 2001-05-30 | 343 | 22,493 | Blue Byte Game Channel client (Winsock); not needed offline |
| `S4.exe` | 2000-10-24 | — | — | autorun/launcher; the port starts the game directly |

Third-party, replaced at their API, not imported into Ghidra: `mss32.dll`
+ `mp3dec.asi`, `mssv12.asi`, `mssv29.asi` (Miles), `binkw32.dll`,
MSVCRT/MSVCP60/MSVCIRT, `DbgHelp.dll`, and GOG's `Exe/ddraw.dll` (a
DirectDraw wrapper built 2018 from "DirectX-Wrappers-Settlers-4"; the
editor uses dxwrapper).

Static libraries inside S4_Main: Lua 3.2.1 (version string), MSVC 6 STL.

## Source layout (assert/trace strings in S4_Main.exe)

`D:\Src\SourceSafe\Settlers4Project\S4_MAIN\...` with folders `AI\`,
`LoadSave\`, `Main\`, `Main\States\`, `MapObjects\Building\`,
`MapObjects\Pile\`, `MapObjects\Settler\`, `Net\`, `Pathing\`, `Script\`,
and `...\Settlers4Project\BaseLib\Source\ConfigManager\`, `...\Xml\`.
Trace messages name many more files (`CGameHost.cpp`, `GameSettings.cpp`,
`GameStateHandler.cpp`, `Framework.cpp`, `DebugInfo.cpp`,
`DarkGardenerRole.cpp`, ...). MSVC RTTI type descriptors (`.?AV...@@`)
name the classes (e.g. `CAIAgentEvaluation`). These drive the module map.

## Import surface (what Platform/ must provide)

- S4_Main: KERNEL32 (files, `CreateFileMapping/MapViewOfFile`,
  `QueryPerformanceCounter`, mutex, `GetDriveTypeA`, `GetLocaleInfoA`,
  `GlobalMemoryStatus`, `CreateProcessA`), USER32 (window, dialogs,
  clipboard, cursor, `GetAsyncKeyState`), GDI32 (`GetDIBits`, `BitBlt`),
  ADVAPI32 (registry read, `GetUserNameA`), SHELL32 `ShellExecuteA`
  (manual/tips), WINMM timers, OLEAUT32, VERSION, MSVCRT (114), MSVCP60
  (142, iostreams/strings).
- GfxEngine: `DirectDrawCreate` only (D3D through QueryInterface), GDI text
  for debug output, cursor clipping.
- GuiEngine2: GDI fonts (`CreateFontA`, `GetTextExtentPoint32A`,
  `DrawTextA`) on GfxEngine GUI surface DCs.
- SoundEngine: 47 `AIL_*`/`RIB_*` functions, `DirectSoundCreate` (#2),
  WinMM mixer.
- VideoEngine: 9 `Bink*` functions (`BinkOpenMiles`, `BinkCopyToBuffer`,
  ...).
- EventEngine: `PeekMessage/GetMessage/DispatchMessage`, key state.

Full lists: `python3 -I` on the exe with pefile (see todo: tracked
`re/symbols/imports.txt`).

## Data files

- `game.lib` (1.5 MB), `gfx.lib` (22.8 MB): Blue Byte archives, formats
  open (Phase 0).
- `Gfx/`: `N.gfx` + `.gil/.dil/.jil/.pil/.sil` index files; palettes
  `.p24/.p25/.p26`, `.p44/.p45/.p46`, `.pa5/.pa6`; landscape `2.gh5/2.gh6`,
  `2.gl5/2.gl6`, `41.*` (add-on). The 5/6 pairs are presumably RGB555/565
  (VideoEngine has `Set_555_GfxMode`/`Set_565_GfxMode`); to be confirmed.
- `Snd/0.snd` starts with a header followed by RIFF WAVs; `0.sil` index.
- Music: MP3 256 kbps 44.1 kHz stereo (`Snd/*.mp3`, `Snd/Campaign/`).
- Video: `Video/*.bik`, Bink video 640x480 25 fps + Bink audio (RDFT)
  22.05 kHz stereo.
- Maps (`Map/*/*.map`, 284 files): binary, not plain text at offset 0
  (chunked/encrypted).
- `Config/MiscData1.cfg` (read only: language, manual/tips paths),
  `Config/GameSettings.cfg` (written by the game: `Screenmode`,
  `WindowWidth/Height`, `LandscapeHardware`, `ObjectHardware`,
  `TextureQuality`, volumes, `PlayerName`, ...). Text format
  `[SECTION] { Key = Value }`.
- Logs: the game writes `Log/TraceNNN.txt` (module list with addresses,
  timestamps), a `Bugreport\` folder on crashes.

## Languages

One data set serves all languages. Verified in s4ref 2026-10-30:
`Language = 1` shows the German menu ("Einführung, Einzelspieler,
Mehrspieler, ..."), `Language = 0` the English one ("Tutorial, Single
Player, Multiplayer, ...") with the English logo and copyright line. The
exe logs "Init strings for language %i". Other indices (French, ...) not
checked.

## Proton reference (s4ref, 2026-10-30)

GE-Proton11-11 (wine-staging 11.0) with `PROTON_USE_WINED3D=1`, own prefix
in `S4REF_DIR`, Xvfb `:79` 1024x768x24, GOG's ddraw wrapper loaded
natively (`ddraw=n,b`; it then loads Wine's system ddraw). Start → Blue
Byte/Ubisoft logo videos and intro (Bink) → three Escapes → main menu after
~30 s at 1024x768 (the game picks the screen size; `GameSettings.cfg`
records 1024x768). `proton run` needs the absolute exe path (a relative one
fails with "Failed to create process ... 2").

## Rendering: no 3D acceleration needed (2026-10-30)

GfxEngine.dll has a complete software renderer next to its optional
Direct3D 7 paths ("Begin software init", "Check setup: Software-rendering
is possible", `CamLockLandscapeSurfaceForSoftwareRendering`,
`draw_texture_polygon`/`calc_texture_polygon`). `GameSettings.cfg`
`LandscapeHardware` and `ObjectHardware` choose D3D per layer; with both
0 the trace prints `Hardware(Lsc): 0` / `Hardware(Obj): 0` and the game
runs on DirectDraw surfaces only. Under Proton the defaults were
Lsc 1 / Obj 0 (wined3d offers D3D7), so `tools/s4ref.sh` now forces both
to 0 (`S4REF_HW=1` restores D3D) and the reference renders like the port
will. Consequence: no 3D card is required on the Mac, and QEMU/DingusPPC (no
3D) remain usable for smoke tests with the software renderer. Decision
(2026-10-30, docs/plan.md "Renderers"): the port nevertheless supports
both renderers; the hardware one runs on Apple OpenGL or RAVE and is
verified and measured on the PowerBook only. Still to confirm: identical in-game
picture with software landscape (tutorial map in s4ref).

## RTTI classes and module map (2026-10-30)

`tools/pe_inventory.py classes` finds 420 classes with vtables in S4_Main
(RTTI complete object locators; `re/symbols/classes.csv` with base
classes), plus a few in EventEngine, SoundEngine, BB_Support, MapAccess,
SaveGameAccess and the Game Channel client. GfxEngine, GuiEngine2,
VideoEngine, EconomyAI, MapGenerator, Utility and RTComp have no RTTI.
Class hierarchy examples: `CRomanWarShip : CWarShip : CShip : CVehicle :
IMovingEntity : IAnimatedEntity : IEntity : CPersistence`,
`CMineRole : IBuildingRole`, `CAIAgent…` for the AI. Only 42 source file
names appear as strings, so classes (vtable slots, constructors writing
the vtable) are the main evidence for `tools/module_map.py`; see the
coverage numbers in docs/todo.md.

## Floating point in S4_Main (tools/float_scan.py, 2026-10-30)

Only 137 of 11,825 functions contain x87 instructions (1,375 in total);
29 of them are Lua 3.2 (numbers are doubles). Outside the GUI/config code
the float users in game logic are few: worker roles (`FreeWorkerRole`,
`HouseWorkerRole`, `MineRole`, `ProductionBuildingRole`, ...), fogging and
tiling (`CFogging`, `Pathing/TilesAndLinks`), `GameScriptManager`,
`StateGameII`, `EcoManager`, `StdCargoCounter`. The simulation is
essentially integer; these functions get oracle tests with the x87 in
53-bit mode before they are trusted on PPC doubles.

## Archives, texts and map scripts (2026-10-30)

`game.lib`/`gfx.lib` format decoded (`re/formats/lib.md`,
`tools/s4_lib.py`). game.lib holds the configs, menus, campaign scripts and
`Txt/s4_texts.datN`, one text database per language index — the German
(1) and English (0) texts sit side by side, which is why `Language` alone
switches the game. Map payloads and game.lib entries use one compressor
(LZ + adaptive Huffman, outline in `re/formats/map.md`); the original runs
in the oracle (`tools/x86oracle/unpack.py`) and unpacks all 182 game.lib
files. Map scripts (chunk 0x10) and campaign scripts are Lua **source**
text, so the Mac's Lua 3.2.1 reads them as they are.

## Oracle coverage at the end of Phase 0

`tools/x86oracle/test_modules.py` runs every Blue Byte DLL: the
interface/DLL version export of each (the values S4_Main checks: Gfx 0xE5,
Gui 0x78, Evn 5, Sound 0x97, Video 0x97, EconomyAI 2, MapAccess 0x69,
MapGenerator 5, SaveGameAccess 0x66, Utility 0x100, RTComp 1, BB_Support
0x146, BBGC 1), plus GfxEngine RGB→565 rounding (2768 cases), RTComp's zlib
crc32 against Python's zlib (unmodified), Utility BGRToRGB, and MapAccess's
decompressor. The oracle now has a TEB/GDT so MSVC C++ frames (fs:[0])
run, and reports bad accesses with address and EIP. Ghidra's
RecoverClassesFromRTTIScript did not finish on S4_Main (stopped after
2.5 h); the module map uses its own RTTI evidence instead: S4_Main 641 KB
attributed to a file/class, 81 KB library, 489 KB in named gaps; the engine
DLLs without RTTI are one module each until finer evidence appears.

## Map / save container and the PowerBook (2026-10-30)

Map and save files: `re/formats/map.md` (checksum, version 0x1F/0x28,
chunks with LFSR-encrypted 24-byte headers, compressed payloads);
`tools/s4_chunks.py` walks every chunk of Tutorial01 and Athos to the exact
end of file. Data file header and pixel formats: `re/formats/container.md`.
`gfx.lib`: one byte, then a 0x8003-style index of 53 groups whose entries
are again offset tables (nested index, open). `game.lib`: byte histogram
not uniform, looks compressed rather than encrypted (open).

PowerBook: machine id `powerbook-g3-s4` (FTP user MacSiedler, own root with
its own LaunchAPPLServer copy) answers FTP and LaunchAPPL (test_connection
2026-10-30).

## D3D7 surface of the hardware renderer (Wine trace, 2026-10-30)

s4ref with `S4REF_HW=1` and `WINEDEBUG=trace+ddraw`, menu + Tutorial 1:
`IDirect3DDevice7::DrawPrimitive` (~300k calls) with `SetTexture`,
`SetTextureStageState`, `Load`, `BeginScene/EndScene`, `SetRenderState`
(11 calls), `SetViewport`, `EnumTextureFormats`; textures filled by
surface `Lock/Unlock` and colour keys (`Get/SetColorKey`). No vertex or
index buffers, no lighting, no transforms. Fits Apple OpenGL 1.1+/RAVE.
Hardware and software frames of Tutorial 1 look alike; a pixel compare of
two captures differs in the play area, but the captures were taken at
different moments (animated settlers) — an exact comparison needs a
paused, identical game state (Phase 4).

## Present cost on the PowerBook (s4-profile, 2026-10-30)

Profile build, Phase 1 test screen (DirectDraw 7 flip chain, full
1024x768 RGB555 picture presented 5 times a second), PowerBook G3 Lombard:
`render` (front buffer -> SDL window surface) 25.3 ms, `present` (window
surface -> screen, SDL update/CopyBits) 47.6 ms in total per full picture,
min free 118 MB. So a full-screen redraw costs ~48 ms before the game does
any work: at most ~20 fps for full redraws at 1024x768. Two copies of
1.5 MB per picture; the first one can go:

- Flip is a pointer swap (no pixel copy, DirectDraw semantics kept).
- Direct presentation (same scene, same build type), full picture:

  | Path | ms |
  |---|---|
  | through SDL's window buffer + CopyBits (Mana's path) | 47.6 |
  | `direct_present=fpu`: 64-bit FPU moves into screen memory | 37.8 |
  | `direct_present=copybits` (default): one CopyBits from a PixMap over the front buffer | 22.1 |

  The ATI Rage LT Pro driver's CopyBits beats CPU writes across the bus by
  far; one RAM->VRAM CopyBits per picture is now the whole present cost.
  Pictures identical (compare_screens 100 %). 800x600 (40 % fewer pixels)
  stays the fallback mode for slow Macs.

## Text rendering (2026-10-30)

GuiEngine2.dll draws all GUI text with GDI into DirectDraw surfaces
(IDirectDrawSurface7::GetDC, then DrawTextA: once in black shifted by a
shadow offset, then in the text colour). Its 38 font templates are all
"Arial": cell heights 12, 14, 15, 16, 18, 20, 23, 25, 29 at weights
100-800, all with ANTIALIASED_QUALITY (DLL table, read 2026-10-30;
GetDeviceCaps(LOGPIXELSY) only rescales for CJK charsets). The port
pre-rasterises Liberation Sans (OFL, metric-compatible with Arial;
`tools/make_fonts.py` -> `S4Fonts.dat`, 1.8 MB, heights 8-32 regular and
bold) and blends 32 coverage levels into 16-bit pixels
(`Platform/gdi_text.c`). Host and PowerBook pictures are identical; the
Proton reference also renders Arial through FreeType with a metric clone,
so shapes match it closely but not real Windows' rasteriser exactly.

## Front end: GUI-only mode, GUI sets, GUI graphics (2026-10-30, m2.1)

- The front end runs in GfxEngine's "GUI only mode" at **800x600**
  (trace: `GFX ENGINE: GUI only mode: 1`, `Size of render surface: 800 x
  600`), exclusive full screen; only the game itself uses the configured
  1024x768. The earlier 1024x768 s4ref menu shots are GOG's wrapper
  stretching 800x600; native references need `S4REF_RES=800x600`.
- Menus are GuiEngine2 dialogs from GUI sets in game.lib
  (`re/formats/guiset.md`). The main menu is dialog 0 of
  `Menu\GUISetStartscreens.dat` (CStateMainMenu 0x004D59C0/0x004D6050).
- GuiEngine2 gets images through `CGfxManager*` virtual calls (vtable
  0x00604B0C: +0 GUI image, +4 user logo), returning {image, palette}
  pointers into `Gfx/0.gfx` and `0.pa5`/`0.pa6` (`re/formats/
  container.md` "GUI graphics"). Index and palette files of the GUI file
  exist only in gfx.lib: the archives are needed before the first picture.
- Archives overlay the data tree; a loose file of the same name wins
  (CLibManager::AddFile marks the entry 0xFFFC).
- The decompressor is in S4_Main too (0x005A0CE0, same code as MapAccess).
- Memory/time: the GUI file is 12 MB, of which the main menu uses 480 KB;
  reading it whole through the mapping emulation takes 0.9 s on the
  PowerBook. Whether CGfxManager's files need demand loading is decided
  with the game screens (Phase 4, the 47 MB files).
- Platform fix: as on Windows, a file mapping now keeps its file open when
  the game closes the file handle before MapViewOfFile.

## Main menu set-up and GUI controls (2026-10-31, m2.2)

- The button texts are not in the GUI set: CStateMainMenu's dialog
  callback (0x00540420, event 0 -> 0x0053F1D0) sets them with SetText from
  the text database (`re/formats/texts.md`) and hides unused slots, from a
  table of 12 slots for 16 product combinations.
- Products (Mission CD, add-on, Mission CD 2, Mission CD 3; CExtraCD
  0x004E43D0) count when their Gfx files exist and the installer's key
  `HKLM\SOFTWARE\BlueByte\Settlers4\ExtraN` is there. GOG's installer
  writes Extra1 (CDVersion 901, en-US build) and Extra2 (1090)
  (goggame-1207659254.script), so a real GOG install has the Mission CD
  and the add-on. Until 2026-11-04 the s4ref prefix had no such keys and
  showed the base-game menu; now tools/s4ref.sh adds them in the 32-bit
  registry view (`reg add /reg:32`, Wow6432Node: the game is 32-bit, the
  plain 64-bit key has no effect; S4REF_PRODUCTS=none removes them) and
  the port's RegOpenKeyExA answers the installer's keys. With products the
  main menu has ten buttons (Einführung y 149, Add On 184, Mission CD 219,
  Einzelspieler 254, Mehrspieler 289, Handbuch 324, Tipps 359, Spiel laden
  394, Credits 429, Beenden 464), the map list gains the add-on's maps
  (AllGreen moves to the second row) and "?" opens the random map screen.
- Version line " V%d.%02d.%d" from the exe version; copyright "© " + text
  0x466; logo image 0x82 for German, 0x83 otherwise.
- GuiEngine2 draws a control by restoring the dialog background under it,
  then its RLE image (`re/formats/container.md`); texts afterwards through
  the surface's DC with the template font, black shadow at +2/+2, then the
  colour. 19 font templates (Arial 12-29 px, weights 100-800).
- Glyph rendering is the only difference to s4ref (Liberation Sans
  pre-rasterised vs. FreeType); 100 % elsewhere.

## Configuration, language, mouse (2026-10-31, m2.3)

- The language index is `Language` in `[MISCDATA1]` of the installer's
  `Config/MiscData1.cfg`, read through BaseLib's CConfigManager after
  LoadConfigs (0x004EBF70); InitStrings (0x004EC0D0) loads the texts for
  it. English (0) changes the texts, the logo (image 0x83) and the
  copyright line ("© 1993-2001 Blue Byte Software ..."). Port and s4ref
  match 100 % outside the glyph edges in both languages.
- GuiEngine2's mouse handling (0x18804B60): moving over a control sets
  flag 2 (drawn through 0x18801810/0x188019F0: every channel +40 %,
  tables from 0x18801000), pressing a button sets flag 1 (pressed image,
  text offset 1/1), releasing it over the button sends event 3 to the
  dialog's callback; leaving it while held lifts it again.
- The mouse pointer is the Windows cursor: GfxEngine.dll holds 36
  monochrome 32x32 RT_CURSOR resources and switches them with
  SetCursor/SetClassLong (SetCursorShape 0x18C0F9A0); only the move and
  zoom pointers of the game screen are drawn by GfxEngine itself
  (BlitMoveCursor). Mac OS 9's cursors are 16x16, so the port needs a
  software pointer (Phase 3).
- The autotest's `move`/`click` now take game picture coordinates; they
  were window coordinates, which differ when the 800x600 picture is scaled
  to the 1024x768 LCD.

## State loop, EventEngine, single player screen (2026-10-31, m3.1)

- EventEngine.dll (interface version 5, 4.7 KB code) is the window
  procedure (`GetEventFunction`, 0x1840100A) plus a dispatcher: Windows
  messages become events (2 move, 3 size, 4 destroy, 5 mouse move, 7/8
  left down/up, 9/10 right, 0xB key down, 0xC sys key, 0xD char, 0xE
  wheel, 0x14 key up, 0x16 activate, 0x6E kill focus, 0x75 close; key
  events carry 0x10 alt / 8 control / 4 shift in lParam). `OnEvent` gives
  every event to GuiEngine2_EventProc first, then to the registered
  handles in order until one returns true. CEvn_Event: +4 type, +8
  wParam, +0xC lParam, +0x10 tick, +0x14 flag.
- The game's only handle is CGameStateEventHandle (0x004E9F30): global
  hotkeys (F1/Ctrl+F1, '?', Print), window events, 0x6C quit; everything
  else goes to the current state's `OnEvent` (vtable slot 2).
- The state loop (0x004EAB90): every 100 ms event 0x15 with the cursor
  position (GuiEngine2's tooltip timer); a requested change (flag
  0x007B93DC) deletes the current state and calls the next factory from
  a std::list of {factory, argument} (0x007B93C8) with the event engine
  locked; an empty queue or a NULL state ends the game. Then
  DispatchSystemMessages, the quit flag, ISoundEngine::Perform and the
  state's `Update` (slot 1; false ends the game).
- Front-end states draw the GUI themselves every 30 ms in `Update`
  (RenderGui, RenderFrame, ShowFrame). A dialog callback turns a click
  into an event (`SendAMessage`), the state's `OnEvent` queues the next
  state. Main menu actions: 0x2B CStateLocalType, 0x2D CStateSlideshow(1)
  ("Beenden": the closing slideshow, then the game ends), 0x2E
  CStateLoadType(1), 0x2F CStateTutorial(1), 0x31 CStateCredits(1),
  0x2C multiplayer dialog 0x14 inside the main menu state.
- CStateLocalType = dialog 7: events 0x60 Dark Tribe (CStateCampaignDark),
  0x61 campaigns (CStateCampaign3X3), 0x62 free game
  (CStateLobbyMapSettings), 0x63 back (main menu; also Escape as char
  0x1B). The difficulty radio group (controls 0x96D/0x96E, group 5) is a
  copy (0x007B874C) of the setting 0x007B8DF8, saved (0x004BF870) when
  the screen is left.
- GuiEngine2: control type 1 check box (toggles on press), 2/3 radio
  buttons (group byte +0x1C; chosen on press, 0x18806500), 0/0xD/0x13
  buttons (click on release). CloseDialog hides the layer and frees the
  dialog's text slots.

## Mouse pointer (2026-10-31, m3.2)

- GfxEngine.dll loads its 36 cursor groups (RT_GROUP_CURSOR 101-102,
  109-114, 119-137, 139-147, one 32x32 monochrome RT_CURSOR each, palette
  black/white) with LoadCursorA in InitEngine (0x18C0C640) into a table
  indexed by shape 0-35. `SetCursorShape(visible, shape)` (0x18C0F9A0)
  calls ShowCursor once per visibility change, SetCursor and
  SetClassLong(GCL_HCURSOR); the first SetCursor keeps the window's
  previous cursor (0x18C665A8, restored by the next InitEngine). The
  main menu and the single player screen use shape 0 (the arrow, hot spot
  9,5).
- Port: the shell draws the pointer in software (Platform/cursor.c):
  into each presented picture with save-under, so neither the game's
  surfaces nor autotest shots (unless asked) contain it; moves between
  pictures present the old and new 32x32 squares: 0.43 ms per move on the
  PowerBook (CopyBits of two squares).

## Campaign selection (2026-10-31, m3.3)

- "Die drei Völker" is CStateCampaign3X3 (dialog 8), "Das Dunkle Volk"
  CStateCampaignDark (dialog 9). A mission button sends event 0x66
  (mission 0-2, tribe 0 Romans / 1 Vikings / 2 Mayans in wParam/lParam)
  or 0x64 (mission 0-11); the state queues CStateBriefing with
  mission << 16 | campaign (1 Romans, 2 Vikings, 3 Mayans, 4 Dark
  Tribe). Dark Tribe missions 1, 3, 5 and 10 queue CStateVideo 2-5 first
  when the setting 0x007B8E28 is 1. Back (0x65/0x67, also Escape as key
  down) returns to CStateLocalType.
- Campaign progress (0x004E9470): [MISCDATA2] in Config/MiscData2.cfg;
  Data01-Data04 hold the four main campaigns enciphered (16 bytes, cipher
  0x004E98C0 keyed by a string at 0x00655598, CRC check 0x004E99D0, a
  message box on mismatch), Data05-Data07 the add-on campaigns as 4-bit
  fields. No file or all zero = progress 0: only mission 1 of each
  campaign is enabled.
- (2026-11-03) The 16 bytes are Data01-Data04's little-endian bytes;
  campaign n's count is byte 4(n-1); the CRC sits in bytes 3, 6, 9, 14
  (zeroed before the CRC is taken). Cipher 0x004E98C0: BaseLib's
  three-LFSR stream cipher from Schneier's "Applied Cryptography"
  (0x00589290 registers 0x13579BDF/0x2468ACE0/0xFDB97531, masks
  0x80000062/0x40000020/0x10000002; 0x00589340 pads the key to 12
  characters and shifts four into each register; 0x00589600 XORs a byte
  with 8 clocked bits), keyed by the 20-character string at 0x00655598
  (S4ExeData "progresskey"). CRC 0x004E99D0: CRC-16/ARC (table 0x00A34120
  from 0x8005 reflected, built by 0x004E9A40), the two bytes swapped.
  Writing 0x004E9640 saves Config\MiscData2.cfg after each change; all
  five Mission CD campaigns complete (Data05 & 0x7FFFFFFF == 0x33555)
  sets bit 31 (campaign 10). Verified: tools/x86oracle/test_progress.py
  (cipher, table, CRC against the x86 code) and a MiscData2.cfg written
  by the model: s4ref and the host open the same missions (campaign
  screens 98.95 % / 98.85 %, the rest Wine's text).
- GuiEngine2 EnableControl (0x18802BC0) sets flag 4; a disabled control
  is drawn with the grey RLE blitters (0x18801BD0/0x18801DA0: (r+g+b)/3
  of the 5-bit channels, table 0x1880B648) and its text in the template
  colour at 60 % per channel (x87 times 0.6f, truncated); hit tests skip
  it.
- Dialog 8 has y = 1; the original shows it at y = 0 (screen rows 0-599
  match background rows 0-599). GfxEngine's layer clipping
  (0x18C08920) only shortens the source at the bottom, so the shift
  happens elsewhere in the GUI-only path; the stand-in moves layers that
  reach past the bottom up (open until GfxEngine is reconstructed).

## Menu music and GUI sounds (2026-10-31)

- CSoundManager (Main\SoundManager.cpp, global 0x00A32A20) plays music by
  group (0 ROMAN, 1 VIKING, 2 MAYA, 3 DARK, 4 TROJAN, 5 MENU) and kind
  (SETTLE, FIGHT, SEA, DARK, STARTMENU, CREDITS) from the sections
  "<GROUP>SOUNDTRACKS_<KIND>" of game.lib Config\SoundTracks.cfg. The
  main menu plays (5, 4) = [MENUSOUNDTRACKS_STARTMENU]
  snd/romans_fight_02.mp3 when Snd\Romans*.mp3 exists (the "Romans"
  search is only the check that the music is installed).
- GUI sounds (0x005723D0) 0-5 are sound ids 6, 7, 11, 10, 76, 78;
  PlaySoundFX picks a variant (MSVC rand() % count + first, table
  0x005F47A0) = an entry of the sound bank Snd\0.snd, indexed by 0.sil
  (u32 offsets from 0x14; entry = u32 type 1, u32 size, a RIFF WAVE,
  IMA ADPCM 22,050 Hz mono). Volume = master * sound * per-sound
  (SOUND_VOLUMES, default 100) * percent / 1e6, 0..127. Verified: the
  click in s4ref's audio correlates with bank entries 55/59 (0.67).
- ISoundEngine::Init("", 22050, stereo, 16 bit, 28 sounds, 4 streams);
  PlaySoundFromMemory takes the first sample handle that is free, done
  or stopped and plays the ".wav" image through Miles.
- PowerBook: music and button sounds audible and correct (user,
  2026-10-31).

## Free game map selection (2026-10-31, m3.4)

- CStateLobbyMapSettings (factory 0x004D18F0, argument: lobby) opens
  dialog 0x12 (3 in the lobby) with callback 0x0053DC40, deletes and
  recreates the settings object 0x007B65C0 (CGameSettings, 0x4C4 bytes,
  source file CGameType.cpp by its trace strings), names the game with
  text 0x315 ("%s Spiel"; "%s's Game" when the text is "dummy") and the
  player name 0x007B8D00 (at most 31 characters), then scans
  `Map\<Singleplayer|Multiplayer|User>\*.MAP` with the CRT's
  _findfirst/_findnext. Each file goes through LoadMap (0x004EE590,
  host address 127.0.0.1, no preview); kept are maps that are neither
  campaign nor editor maps, need no missing product (MA_GetMapProperty
  1/2, flag bits 6/8/9 against CExtraCD 0x007B8B50/54) and are playable
  alone (+0x309; in the lobby: two players or more, +0x308).
- MapAccess player slots: the setup's two bytes per player are (team,
  kind); MA_GetPlayerData's eighth argument is the kind (second byte,
  0x19C02D50), the tenth the team (first byte, 0x19C02D70), the ninth
  "team byte is 0xFF". A map is playable alone when it has one player,
  flag bit 1 with an editable map without bit 2, or no player after the
  first whose kind is neither 0 nor 2. Teams = highest team + 1.
- After the players (0x004EFC34): one team, or adjustable players in a
  single player game of a non-campaign map, enables mode 5 ("allein",
  +0x312); without conflict or cooperation the map's mode becomes 5
  (flag bit 7 or argument 8: conflict instead). Himalaya (1 player)
  shows the tick in the list's second mode column for this.
- List: 7 rows, scroll position 0x00A15884; the fill loop compares the
  row, not the index, with the map count. Rows: name, " %d " size,
  players ("1-n" when adjustable), three mode ticks; the selected row
  in font template 2 (red). Sorting (0x004D3720) is a bubble sort over
  the comparator 0x004D3780: column 0 _stricmp, 1 size, 2 players
  (small first), 3/4 flags (set first), ties go to the next column
  cyclically (6 tries), the direction flips the result's bits. The
  selection stays an index: after sorting, the red row is the map now
  at that index while the preview stays the old one (as in the
  original).
- Preview (0x004CF690) into owner image 0x9BF: 160 rows, source pixel
  (int(c * w * 0.00625f), int(r * h * 0.00625f)), each row shifted right
  by (0xA0 - r) / 2: a parallelogram. In 565 mode the original converts
  with ((c & 0x3DE0) << 1) | (c & 0xF). The start numbers are the first
  images of jobs 0x34+player of Gfx file 7 (CGfxManager 0x00586730;
  index files .jil/.dil/.gil in gfx.lib), scaled by 160.0f / size.
- GfxEngine GetGfxMode (0x18C05E00): 1 = RGB555, 2 = RGB565.
- GuiEngine2: LockOwnerImage restores the dialog background under a
  type 9 control and returns its top left pixel (one lock at a time,
  0x1880B040); EraseOwnerImage only restores. Type 0x11 buttons click
  on press and again on every timer event (0x15, every 100 ms) once
  300 ms are over. Edit fields (types 5, 0x14) keep a text slot from
  OpenDialog, draw from the scroll character +0x22 and as asterisks
  with flag 0x80; SetEditProperties: maximum length (at most 0x73) and
  flags. EnableEventInput(false) lets only the timer event through.

### Start numbers and the game's x87 set-up (m3.4.1)

- CGfxManager 0x00586730 reads the job index of the file in slot
  0x006662A8 (constant 7): job id (< 0x60) -> .jil entry -> .dil entry
  -> .gil entry -> image; the palette from the palette index (+0x2A4).
  Gfx file 7 (23 KB, the minimap's player numbers 1-8 as jobs
  0x34-0x3B, 5-7 x 9 pixels, colour 0xFE white) is enabled at start by
  0x00583D80 as type 6; its .gil/.dil/.jil/.p2x are only in gfx.lib and
  there is no .pi2: the port uses the first palette of 7.p25/.p26.
- Type 6 (and the other object types, 0x00583F6E) loads .gfx, .gil,
  .dil (0x00584C90), .jil (0x00584F80), .sil (0x00585270), palettes and
  .pi2.
- WinMain's `_controlfp(0xA031F, 0x30F031F)` sets the x87 to 24-bit
  precision **and rounding toward zero** (_RC_CHOP). Float results are
  cut, not rounded: 160.0f / 960 is 0.16666666f, and a start at y 768
  gives preview row 127, not 128. `S4Main/X87.h` X87Chop reproduces it;
  int times float products are exact in double, so only quotients need
  it. Earlier reconstructions with float quotients should be checked
  against this.

## GUI surfaces, credits, manual (2026-10-31, Phase 3)

- GfxEngine `IsGuiMode` (0x18C05DF0) returns 0x18C38FCA, the flag for
  dynamic GUI surfaces (set by InitEngine's GUI-only mode). Then
  CreateGuiSurface (0x18C080B0) makes a layer's surface only once (a
  second call returns -1): later dialogs on that layer keep its size and
  place. That is why dialogs 8 and 0xC (y = 1) appear at y = 0: layer 0
  belongs to the main menu's dialog at (0, 0). The game mode instead
  creates 14 static layers (sizes per resolution class, table
  0x18C33470; the editor mode two: the screen and 1024x1024).
- A layer: rectangle and a colour-key flag (description +0x10; GuiEngine2
  always sets 1), the key 0x001F (0x18C38FC0). SetGuiSurfacePosition
  (0x18C08470) keeps the size; 0x18C08920 clips the target to the screen
  and cuts the source alike. RenderFrame's GUI part (0x18C08560) blits
  layers 0-13 in order with DDBLT_KEYSRC. The port composes only changed
  areas (dirty rectangles) and copies them to the primary surface instead
  of flipping; the picture is the same.
- GuiEngine2 MoveDialog (0x188036B0) writes x/y into the GUI set's dialog
  header and moves the layer. Control type 0x15 keeps a pointer to the
  caller's text (+0x10) instead of a text slot.
- CStateCredits (0x004C3270): dialogs 0xE (background), 0x11 (paper,
  texts 0x81C body, 0x81D title, 0x81E second title), 0x10 (top rod),
  0xF (bottom roll), menu music group 5 kind 5 (CREDITS). The page table
  0x00660AA8 (0x9E x {title, second title, body, ticks}) is read from
  the user's exe at bundle time (tools/make_exedata.py -> S4ExeData.dat).
  Products choose the first page (Mission CD 2: 0, add-on 0x18, Mission
  CD 0x3F, the game 0x65). One tick per frame shown (at most every
  15 ms): speed 20 for 15 ticks, then -1.3 per tick down to 1, turn at
  the ends or after 100 ticks; unrolled it waits half the page's ticks,
  rolled up 20 ticks, then the next page. Left/right button up or Escape
  (key down) returns to the main menu.
- Manual and tips: MiscData1.cfg ManualURL ("Manual\Die Siedler IV Gold
  Handbuch.pdf") and TipsURL ("Manual\tipps.html"), opened with
  ShellExecuteA "open" (ShowHtml 0x004ED430); a failed manual shows the
  message dialog 0x14. On the Mac: an 'odoc' Apple Event to the Finder;
  the application must be high-level-event aware (SIZE), else AESend
  fails with -903.

## Mission briefing (2026-10-31, Phase 3)

- CStateBriefing (factory 0x004C0EB0, vtable 0x005D8A54: dtor 0x004C15D0,
  Update 0x004C1EE0, OnEvent 0x004C1640), argument mission << 16 |
  campaign (0 free game; 1 Romans, 2 Vikings, 3 Mayas, 4 Dark Tribe, 5
  Trojans). Dialog 0xA, callback 0x00534570, set-up 0x00534460: title
  text 0x370, map title 0x814, goal 0x815 (text pointer, centred word
  break), description 0x809 in a CTextBox (0x00572750: measured in the
  hidden 0x818 with IGuiEngine::GetWrapPosition, 7 lines, scrolled by
  0x816/0x817 and the wheel), tips 0x80A behind the "?" 0x819 (with the
  map preview 0x81B in a free game, the mission picture 0x81A in a
  campaign; image ids 0x005FD844[campaign * 12 + mission]).
- Campaign texts: table 0x00651C58 of text ids (goal, description, tips,
  title; 3 missions for campaigns 1-3 at (campaign-1)*0x30, 12 for the
  Dark Tribe at 0x90 + field*0x30); speech "Snd\Campaign\<tribe>%02i.mp3"
  (mission + 1) through ISoundEngine::PlaySoundFile(path, 100, 0x40),
  map "Map\Campaign\<tribe>%02i.map" loaded on start (must be a campaign
  and no editor map). Back: campaign 4 to CStateCampaignDark, others to
  CStateCampaign3X3; a free game back to CStateLobbyGameSettings with a
  new network host. Start: CStateGame (0x004C4850).
- Free game texts (CGameSettings +0x320 description, +0x330 tips, +0x340
  title, +0x350 goal) from LoadMap: map text 0 may be "$NAME$" (A-Z,
  0-9, _), then the game's texts NAME_DESC / NAME_TIPS (name table
  0x005EABD0 searched by 0x004F3230; a NAME ending in _DESC loses it);
  otherwise the map's texts 0/1 (German) or 2/3. The description splits
  at '@' into title, goal and text.
- GuiEngine2 GetWrapPosition (0x18803710): the characters of the
  control's text that fit into its width - 4, measured 1, 2, ... at a
  time (0x18807F80: GetTextExtentPoint32 on a compatible DC); -1 when all
  fit.
- s4ref (Wine) draws Arial cell height 18 with a line pitch of 17 (ascent
  14 + descent 3); the port's fonts use 18. Single-line texts never showed
  it; which one real Windows uses is open (todo: glyphs vs. real Arial).

## Game settings before the start: scope (2026-11-01, Phase 3)

CStateLobbyGameSettings (factory 0x004CD040, 0x805C bytes, ctor
0x004CD0A0) opens dialog 0x13 (4 in the network lobby, global 0x007B76BC)
with callback 0x0053A540. Reference: `.s4ref-out/m3/gs-2.png` (free game,
AllGreen, Start).

- Free game Start (map settings 0x004D2690 event 0x40): a new local
  network engine (0x18 bytes, ctor 0x0057C6B0, global 0x00A32A38; +0xC
  set for a real network, else the local player's address is 127.0.0.1),
  its init 0x0057C730 creates the game host (0x4F0 bytes, 0x00573B00,
  global 0x00A31BF8), then the full LoadMap 0x004EE590, the settings
  fields and the state.
- The settings object 0x007B65C0 holds per slot: +0x0A4 address, +0x1A0
  free, +0x1AC ready state (6 = not ready), +0x134 colour, +0x158 logo,
  +0x17C tribe (5 = random), +0x1D0 a number, +0x21C swap request,
  +0x258 ping; +0x254 player count, +0x290 1 single / 2 network, +0x4A5
  the local slot, +0x4A6 started from the free game.
- The state keeps 8 rows of 0x838 bytes at +4 (global pointer
  0x007B765C), the userflag file names (1000 strings at +0x41D0, count
  +0x41C8) and per-row dirty bytes at +0x8054. Rows are filled from the
  settings by 0x004CDB60.
- Per row 11 controls (table 0x005FDD30, stride 0x2C, row r = first +
  r): 0x86B number, 0x873 team image, 0x8D9 name, 0x87B tribe, 0x88E
  colour, 0x8D1 logo, 0x896 number text, 0x89E ping, 0x8A6 ready light,
  0x8AE slot kind (image pair and tooltip), 0x8B6 swap. Image tables:
  team 0x005FDE90, colour 0x005FDEB0, tribe 0x005FDED4, ping 0x005FDEEC,
  ready 0x005FDEFC, slot kind 0x005FDF18 (12 bytes: two images, tooltip).
  Below the list the selected row's team/tribe/colour (0x88C, 0x883,
  0x88D) with the arrow pairs 0x884-0x88B.
- Player logos: the constructor disables Gfx file 1 (0x00587EA0), copies
  Gfx\35.* (ten extensions .gfx .gil .p24-.p26 .p44-.p46 .pi2 .pi4) over
  Gfx\1.* (0x004D0670), lets RTComp (interface 0x007B93E8: +0 working
  path, +4 the 8 player colours, +8 compile, +0x10 PNG size and depth)
  compile Logo\Current\HerFig_*.png into Logo\Current\1.* and copies them
  to Gfx\1.* (0x004CF910). It then needs at least 8 20x20 24-bit PNGs
  in Logo\ (0x004CD740) and enables Gfx file 1 as type 8 (gfx, gil,
  palettes and palette index). GuiEngine2's SetUserLogoImage
  (0x18802D00) marks a control +0x1E = 0xF6 and draws image id+1 from
  GfxManager vtable +4.
- Every change on the screen is a message to the game host, also in
  the single player game (todo.md).
- Logo details (2026-11-02): RTComp's instance (0x50 bytes, vtable
  0x100190AC) has +0 SetWorkingPath (0 = ok; the folder must exist), +4
  the 8 player colours (3 bytes each), +8 Compile(8) (0 = ok), +0xC the
  file it failed on, +0x10 png_read_info's width, height and pixel depth.
  0x004CF910 sets "Logo\Current", compiles and moves Logo\Current\1.*
  to <cwd>\GFX\1.* (on an error it deletes them: -7; -6 without the
  folder). A userflag is Logo\*.PNG of 20x20 pixels at 24 bits, in the
  folder's order (findfirst; the port's host listing is sorted like NTFS
  and HFS); slot i's logo index points into that list. The constructor
  copies the defaults, compiles (result ignored), needs 8 userflags and
  Gfx file 1; if that fails it copies the first 8 userflags to the
  current ones and compiles again; any failure requests the message
  state 0x004DC020 with text 0x95E instead of the screen. CopyLogos
  (0x004CEF90) copies the players' userflags (all, or only the local
  slot's when an argument is negative), compiles and enables file 1.
  GuiEngine2 draws a 0xF6 control with GfxManager vtable +4 (image + 1,
  only 0-7) through the normal image path (size check, RLE).
- RTComp compile (2026-11-02, 0x10002830): writes 1.gfx, .gil, .pi2,
  .p25, .p26, .p24, .pi4, .p45, .p46, .p44 (0x14-byte headers: kind
  0x8000 gfx, 0x8003 index files, 0x8001 palettes; byte +0x10 = 1). Per
  HerFig_<n>.png: libpng read with png_set_bgr (24 bit or 256-entry
  palette, 20x20, a non-magenta box; errors 3-11), magenta-ish pixels
  (c0>200, c1<110, c2>200) to F8 00 F8, channels (int)(c*0.12156863f)<<3,
  octree (16 levels, branching only at 8-15) reduced to 253 colours,
  magenta to entry 0, black inserted at 1 and 2, indexes remapped, the
  box centred in 20x20 and bordered to 22x22. Each logo is written twice
  (gfx header {w, h, 1-w/2, 1-h/2, 0, tag from 0x170D}, RLE 0x100044A0).
  Before the palettes the alpha plane is set to 0xFF for all 256 entries
  (0x10002DEE), so every 4444 entry has alpha F. Palettes (0x10001BD0):
  555/565/4444 with shades 1, 0.85, 0.7, 0.45 (p4x, index in pi4) or 1,
  0.5 (p2x, index in pi2), floor via x87. SetPlayerColours (+4) is stored
  but the compile never reads it.
- The original rewrites Gfx\1.* and Logo\Current\* in the game folder:
  s4ref's game copy and the host bundle now hold real copies of them (a
  symlink let the 19:24 s4ref run change the install tree; restored from
  an unchanged install, Gfx\1.* = Gfx\35.* there).

## The game host: a state machine, also alone (2026-11-02, Phase 3)

The free game's Start (map settings event 0x40, 0x004D2690) and every
change on the game settings screen go through CGameHost
(Net/GameHost.cpp, 0x4F0 bytes, ctor 0x00573B00, global 0x00A31BF8),
also in a single player game.

- The local network engine (0x18 bytes, ctor 0x0057C6B0(lobby), global
  0x00A32A38) is set up with Init 0x0057C730(host = 1, 0, 0, 0): it makes
  the host (flag +0xA = network, only in the lobby) and sends 0x3EF
  (0x00574680(0); joining sends 0x3F0/0x3F8 through 0x005795E0). The
  local player's address is 127.0.0.1 (0x004D3170 -> 0x0100007F)
  without a network.
- The host owns a state machine (0x1C bytes, ctor 0x0059B810(owner,
  0x44 buckets, start state 0x22)): +0 size, +4 table (16 bytes per
  transition: state, next state, event, action), +8 state, +0x10/+0x14
  event queue (event, argument), +0x18 owner. The table is an open hash,
  bucket (event * 0x100 + state) % 0x44, linear probing (insert
  0x0059B990, find 0x0059B9F0, add 0x0059BA60). Post 0x0059BB90 queues
  an event; Send 0x0059BAB0 queues one and works the queue off: each
  event found for the current state calls the action (an index into the
  host's table of 500 handlers at +4, filled by 0x00574290) and moves to
  the next state; an event without a transition calls handler 0
  (0x0057B080, nothing). Actions post follow-up events into the same
  run. The constructor adds 68 transitions (0x00573B00).
- The single player path: 0x3EF in state 0x22 -> 1, action 1 (+8 "host"
  = 1). Start then queues CStateLobbyGameSettings(1) and sends 0x41B:
  action 0x3C (0x005747F0) puts the local player (name 0x004BDAE0, the
  GameSettings PlayerName) into slot 0 (0x0057CD20) and the AI players
  (slot kind 2/3, names 0x004F00C0) into theirs, then posts 0x3F1 ->
  state 3. In state 3: 0x41C row change (action 0x3E, 0x0057B870: colour
  +0x134 0-7 skipping taken ones (0x0057BC20), tribe +0x17C 0-5 without
  3 and 4 unless the Trojans are installed (0x00A15880 bit 0) and only
  where the map leaves it open (+0x36B), team +0x80 modulo the teams,
  logo +0x158 0-7, ready +0x1AC 6/0, swap +0x21C), 0x41D kick, 0x420
  swap slots (0x0057B4B0), 0x41A chat, 0x403 settings to the clients
  (0x00577ED0; nothing without clients), 0x405 start (0x00579260, posts
  0x406 -> state 0xF, action 9 posts 0x3F5 without a network, action
  0x10 posts 0x3F6 -> state 0x12, action 0x12 0x0057A5C0: the in-game
  synchronisation object (0x65C bytes, 0x0057DCF0), the AI slots
  (0x0057E410), and event 0x18 to the state, which starts the briefing).
  After every change 0x0057D300 tells the game settings state to
  redraw (vtable +0xC).
- The network-only paths (clients, CRC checks, the BBGC "addtogame"
  calls, +0xC4 the transport) stay Phase 10.
- LoadMap's arguments (0x004EE590): Ghidra's stack frame of the function
  is off, the call sites decide. The map settings' Start passes (path,
  !lobby, 0x004D3170, 1, 1, 0, 0x007B8DF8, -1, 0, 0); the difficulty
  0x007B8DF8 becomes the AI kind of the map's human slots in a game
  alone ("-1 -> 2, else 2 + (difficulty != 0)": 2 easy, 3 hard). An AI
  slot without a name from the map gets the AI name 0x004CEDA0(slot) =
  0x007B8BA8[slot], which 0x004E9220 fills with "(AI) " + AINAMES
  Player1-9 ("AI Player" when missing). After the slots every colour is
  the slot index (0x004EFC12). Reset (0x004EDAB0) gives every slot tribe
  5, logo = slot, free (+0x1A0) = 1, swap -1; the local slot +0x4A5 -1.
- The player's name (0x007B8D00) comes from 0x004E8490: GAMESETTINGS
  PlayerName, default "Player1"; while it is "Player1" GetUserNameA
  replaces it (s4ref: "steamuser", the Mac's stand-in "Siedler"), and
  COMMANDLINE playername wins over both. 0x004E90A0 stores it, 0x004E9220
  then loads the AI names.
- Port (Stage 1): Net/Fsm.cpp (the state machine, complete),
  Net/GameHost.cpp (the 68 transitions; actions 0, 1, 3, 6, 8, 9, 0x10,
  0x12, 0x24, 0x3C, 0x3E, 0x43; the others log their address),
  Net/NetworkEngine.cpp (INetworkEngine, join/leave 0x0057CD20/
  0x0057D020, colour test, 0x0057D300, 0x0057D390/D3B0/D3F0, the local
  slot 0x004F1530). Logged: the transport and every client send, the
  sync object 0x0057DCF0, the BBGC call. The map settings' Start follows
  0x004D2840. Host check (tests/autotest/m3-gamesettings.txt): state 3,
  slot 0 the player (127.0.0.1, ready 0, colour 0), slot 1 "(AI) BB
  Wolf-Ram" (kind 2, ready 6, colour 1), as in .s4ref-out/m3/gs-2.png.

## Slideshow, save list, message dialog (2026-11-02, Phase 3)

- "Beenden" requests CStateSlideshow(1) (0x004DC8E0): full-screen slides
  `downsell%d.bmp` (argument 1; `upsell%d.bmp` otherwise), 0-9, loaded
  with LoadImageA from the game folder and blitted onto a GUI surface of
  their own (CreateGuiSurface 0x18C07EE0 takes the first free layer).
  Space or a click shows the next; after the last the state sets the
  "change" flag with nothing queued, which ends the game. The GOG
  release has no slides: the constructor's search fails and Update
  returns false at once. The destructor then opens `<folder>\DEMO.HTM`
  through ShowHtml (not shipped either; the failure is only traced).
- CStateLoadGame (0x004CAB50): argument 0/1 lists campaign saves (kind
  3), 2 free games (kind 1), 3 network games (kind 2). Save\*.exe through
  _findfirst in the folder's order, at most 1000; chunk 0x82 decides
  (re/formats/map.md "Save games"): the kind, campaign 0 for free and
  network games, campaigns 5-10 only with the Mission CD (0x007B8B4C).
  Dialog 6: title 0x922 (text 0x4D0), back 0x923 (event 0x5E ->
  CStateLoadType), up/down 0x924/0x925 (enabled above 18 saves), load
  0x926 (event 0x5F with the selection; disabled without saves), 18 rows
  of name/date controls (table 0x005FE01C; the selected name in font 2,
  others 1, dates 0xC). The scroll (0x00A1586C) is never reset, the
  selection goes back to 0 on every opening. Escape is a character
  event (0xD) here. A save that does not load: CStateMessageBox(0x960)
  then the main menu.
- The message dialog 0x14 (callback 0x0053EF70): "OK" 0x9CE (text 0x90D),
  title 0x9CF (0x94E "Hinweis"), the text 0x9D7 from the global string
  0x00A15890. "OK" sends event 0x72. States open it over their own
  dialog (the main menu closes dialog 0 and reopens it on 0x72);
  CStateMessageBox (0x004DC020: a text id below 0xEFC, else a pointer)
  shows it alone and goes on to the next queued state on 0x72; Escape
  and space (key down) count as "OK".
- "Mehrspieler" checks 0x007B8B30, the result of the network set-up
  0x0057E5D0; without a network the message is a fixed German text in
  the exe (0x00652D60), in every language. The port has no network
  until Phase 10, so it shows that message.

## Tooltips (2026-11-02, Phase 3)

GuiEngine2 keeps two tooltip boxes, 0x150-byte objects made by static
initialisers: the normal one (0x18811D30, GUI layer 10) at the mouse and
the extended one (0x18811BD8, layer 7) drawn into the GUI set's tooltip
dialog (the dialog whose flags have bits 0-2 set; only the in-game sets
have one, dialog 73). Fields: +0 layer, +4 the extended box's dialog,
+8 text (299 characters, 0x18807B10), +0x134 the surface rectangle and
+0x144 keyed (a GFX_ENGINE_GUI_SURFACE_DESCRIPTION), +0x148 shown, +0x149
suppressed, +0x14A enabled, +0x14C tooltip dialog (-1 not looked up).

- Show (0x18807BD0): the text measured in font template 8; the surface
  is the text plus 4 x 4 pixels, 18 pixels below the mouse, pushed left
  onto the screen, and above the mouse (by text height + 22) when it
  would leave the bottom. Filled with the colour key, then (255,255,180)
  in 0..w-1/h-1 (RECT fill, 0x18C10800), a black outline (0x18801F70,
  corners included), the text through the normal text routine as a
  stand-in control of type 0xE at 2,2 (centred, single line, no 2-pixel
  inset).
- Timing (GuiEngine2_EventProc 0x18804B60): mouse move, a button down or
  up over the GUI set 0x188115C0. The timer event (every 100 ms, with
  the mouse position) asks the hovered control's dialog for the text
  (callback event 8 with the control's tooltip id at +0x14) and shows
  the box when 700 ms passed since the last input, or at once when the
  mouse left a control with a shown box less than 400 ms ago
  (0x1880B0D8, initially -1). The box goes when the mouse leaves the
  control (and the suppression ends), on a button down (suppressed until
  the mouse leaves), and after 8 s (0x1880B7C0; suppressed too).
  CloseDialog hides only the extended box.
- Event 9 with the id at +0x16 (on entering a control) fills the
  extended box; it is emptied when the mouse leaves and hidden 700 ms
  later (0x1880B0DC).
- s4ref (Wine) draws the 15-pixel texts without smoothing, the port
  smooths them: the box itself matches, its glyph edges differ like the
  other menu texts.

## Software landscape (2026-11-01, Phase 4)

- Game side: CStateTutorial starts `Map\Tutorial\TutorialNN.map`
  (CGameSettings, game kind 4) -> CStateGame (0x004C4950) -> CGameRun::Init
  (0x004E4710, ~217 KB call tree). 0x00402790 copies chunk 0xD (4 bytes
  per tile: height, terrain type, flags, light) unchanged into
  0x006829A0, which 0x004C64B0 gives GfxEngine (`SetGfxLayerAccess`).
  Camera 0x004CA8C0: clamp, `SetTriangleSize(cam+0x3C)`,
  `SetScrollOffsets(cam.x - W/3, cam.y - H/2)`; 0x004CAA30 centres a tile.
  Tutorial 1: start (111, 90), camera (1619, 1009) gives the scroll s4ref
  has (tiles 56/59, fraction 13/4).
- GfxEngine run-time state in s4ref (Tutorial 1, 800x600 software): triangle
  0x17DC28 (row 0xBEE14, camera mode 1), map 256, GUI width 212, 565.
- Textures: the reload callback 0x00587BE0 loads Gfx file 2 as type 10;
  after the 0x14-byte header blocks {u16 flags, u8, u8 pages, u32 size};
  flags 1: 44 hardware pages x 0x20000; flags bit 1 (size 0, rest of the
  file): 44 x {256x256 colour indices, 256 x RGB}. Identical to s4ref's
  memory at 0x18C983E4.
- Tables: the static constructor 0x18C27ED0 builds the 39x39 transition
  table {row, column, page, mask} (424 byte stores; `tools/gfx_ctor.py`
  replays them, identical to s4ref memory) and the light table
  [16 fog][16 light class][8][8] {diffuse, specular} at 0x18C783DC
  (computed with round-to-nearest from colours also rounded to nearest:
  all 32768 entries equal s4ref; the colours themselves are recomputed in
  chop mode at software init, only the table uses them). Class tables
  0x18C33A8C (type -> class), 0x18C3398C (class -> plain page),
  0x18C33868 (class -> table index), 256 bytes each.
- FUN_18C230F0 per row: tile A (x, r), B (x, r+1), C (x+1, r+1),
  D (x+1, r); upper triangle C,B,A, lower D,C,A. One class: page
  0x18C3398C[class] with u = column mod 8 / 8 (+1/16 on odd rows),
  v = row mod 8 / 8, split where u passes 1.0. Two classes: transition
  cell; three: 0x18C2BE80 (water/beach folding, grass/beach/water cells,
  page +5). Flag 0x40 on any corner: pages +22. Classes 28/29 with dark
  light become 16. Out of the map: black, class 7.
- Rasterizer 0x18C2E8CB: per pixel texel x diffuse (pmulhw of both <<7)
  + specular <<6, >>6, saturated, packed to 555/565.

## Minimap (2026-11-01, Phase 4)

- S4_Main 0x004EC21A: `EnableMiniMap(true, 15, 8, hwnd)`. GfxEngine keeps
  a 240 x 160 surface (+0x108) with 160 x 160 samples, row r starting at
  x = 80 - r / 2, and a frame surface (+0x10C). RenderFrame blits both
  through the colour key after the landscape and before the GUI layers
  (0x18C08560), so the GUI's border covers the minimap's first column.
- Sample (column c, row r): tile `trunc(trunc(r * s + 0.5) * size + c * s
  + 0.5)` with s = size / 160 (0x18C39F9C). Colour: the type's {r, g, b}
  (constructor 0x18C11320 of the object 0x18C665C8, table at +0x200; types
  it leaves out are black), plus `(flags & 0xF) * 8 - 0x40`; flag 0x40
  greys (`(r + g + 2b) / 4`); fog bits `(light & 0x38) >> 3`: 7 black (9),
  1-6 halve; clamp 9..255; 565/555 by `trunc(v * 31/255)` and
  `trunc(g * 63/255)`.
- The GfxEngine's `_controlfp(0x300, 0x300)` only raises the precision:
  the game's rounding toward zero (WinMain) stays, so every fistp in the
  minimap truncates (with rounding to nearest every colour is one step too
  bright). The rasterizer 0x18C2E8CB instead loads its own control word
  (0x18C2FE1C: 24-bit precision, round to nearest).
- Each frame 0x18C10920 redraws every 8th sample from a phase that 0x18C11B10
  moves by 11 (fog changes); 0x18C10C90 asks the game's colour callback
  (0x00402DD0: settlers/buildings by player, territory) for the same
  samples. SetScrollOffsets/SetTriangleSize redraw the frame (0x18C119D0,
  0x18C11720).

## Game GUI layout and the tutorial's text window (2026-11-01, Phase 4)

- The GUI sets are laid out for 1024x768 (dialog 0x39 at y 763); the GUI
  manager (0x00561430, called after each dialog change) moves dialogs
  for the resolution: the text window 0x42 to (0xD1, height - (bottom -
  top) - 1) from GetDialogRect (0x188035B0, right/bottom inclusive), so
  y 502 at 800x600. `IGuiEngine::Resize` (0x18807450) only makes the
  surfaces again.
- GuiEngine2 fills a dialog's layer with blue 255 (0x001F, the colour key)
  before drawing it (0x18803D17). Dialogs with flag 2 have no background
  picture: 0x188023D0 sets every second pixel black (by memory address,
  alternating per row), so the landscape shows through at half brightness;
  controls on them restore their area with the black/key checker
  0x18802510 (width - 1 pixels per row).
- Dialog 3 (the build menu's category buttons) has the callback
  0x0056DB80; control 0x218 fills the basic page (0x00793FAC = 0x1C,
  types 3, 2, 4, 1, 0x28, 0x29, 0x2A, 0xE) and sends event 0x1AC with
  the table to the logic, which fills each {count, extra}; 0x00554920
  shows them ("%u", "+%u" visible when extra > 0).
- The tutorial (Map chunk 0x10, Lua source) does its GUI through the
  script: step 1 calls `Tutorial.RWM(1)`, `Tutorial.DisableExcept()` (all
  buttons grey) and `Tutorial.ShowText(key, 0/1)` with text keys such as
  TUT_01_001_R and TUT_01_SPACE_NEXT.
- The landscape's reload callback gets the screen's 555 flag (0x18C39024
  == 1) as its third argument; CGfxManager keeps it (0x00587BE0) and from
  then on opens the 555 palettes (.p25, .pa5) and textures (2.gh5): on a
  thousands-of-colours Mac screen the game GUI (Gfx file 9, .pa5) is only
  right with it.

## Map scripts: CGameScriptManager and Lua 3.2.1 (2026-11-01, Phase 4)

- S4_Main.exe links Lua 3.2.1 ("Lua 3.2.1" in the exe): core, builtin,
  strlib, iolib; no mathlib, dblib, linit. 0x0047F060 opens it
  (`lua_open`, `lua_iolibopen`, `lua_strlibopen`, `lua_setdebug(1)`);
  `lua_state` is 0x00A340E4. Sources from lua.org in
  `retro68/third_party/lua-3.2.1` (unmodified). So far only the strings
  were compared; an oracle check of the exe's Lua functions is still open.
- CGameScriptManager (RTTI; vtable 0x005CC810, 0x63C bytes, pointer
  0x007792A4): +0x0C the Lua state, +0x10 the function registry (0x110
  bytes: 64 `lua_ref`s, flag +0x10C while `register_functions` runs),
  +0x14/+0x18 a copy of the script text, +0x1C 0x17 event slots of 0x44
  bytes ({count, 64 registry indices, 0xFF free}).
- Globals: `reg_func` (only inside `register_functions`), `request_event(s)`,
  `unrequest_event(s)` (event 1..0x16), `_ERRORMESSAGE` (0x0047E560:
  message plus call stack), the table `Vars`, then the constant tables
  (0x004875F0) and the function tables (0x00487750: Buildings, AI, Debug,
  Effects, Game, Goods, Magic, Map, Sounds, Statistic, Tutorial, Vehicles,
  Settlers, DarkTribe). Both are flat push/call lists over data tables in
  the exe; `tools/lua_tables.py` walks them and make_exedata.py writes
  them to S4ExeData.dat (`lua.consts`, `lua.funcs`). The port registers
  its reconstructed functions under these names and a logging closure for
  the rest.
- Start: the map chunk 0x10 (bytes <= 0x20 trimmed at both ends,
  0x0047EC40; the chunk ends with a NUL) runs once (0x0047DB10, state 1),
  at the game start again, then `register_functions` and, for a new game,
  `new_game` (0x0047DB40). Each tick (0x0047DD10, from 0x004E512F):
  events 1/2 once, TICK (4), FIVE_TICKS every 5th, the victory check
  every 8th after tick 0x8C. Events with an argument push one number
  (0x0047DE90); the logic's event handler 0x004BC040 maps game events to
  script events (e.g. 0x276 -> COMMAND 0x6AF).
- `Tutorial.ShowText(name, line)` (0x00486D80): name -> id through the
  table 0x005CC9D8 (0xEFC {id, name}, id = index; S4ExeData
  `scripttexts`), event 0x263 (id, line 0/1); the GUI manager's case
  (0x00560554) sets control 0x6AF/0x6B0 of the tutorial window, then
  `IGuiEngine::Resize(-1, -1, -1, -1)`.
- Greyed buttons: the game gives GuiEngine2 a status callback
  (`SetCtrlStatusCallback`, 0x004BBF10), asked for every control when a
  dialog opens (reasons 3, 1), on `EnableControl` (8) and on `Resize` (4);
  false sets control flag 4 (drawn with the grey palette).
  `Tutorial.DisableExcept(ids...)` (0x00486F80) locks all control ids
  (bitmask 0x007B4120) except the listed ones and a fixed set (dialogs
  0x24, 0x25, 0x39; control types 4, 6, 9, 0xE, 0xF; options, save, quit
  and the text window's controls). `SetDlgToIgnore(0x24)` keeps the
  callback out of the graphics settings dialog while it opens.
- Retro68's malloc is one NewPtr per block: the script start (some 15000
  small Lua blocks, mostly the constant tables) took 1.2 s on the
  PowerBook. `Platform/lua_alloc.c` (8-byte size classes in 64 KB
  chunks; lmem.c compiled with malloc/realloc/free renamed) brings it to
  52 ms.
- Text width: s4ref's text window lines are as wide as Arial *Regular*
  (Proton's arial.ttf, Liberation 2.1.5) although the font templates
  0xB/0xE ask for weight 700 and Proton has arialbd.ttf; Wine seems to
  embolden the regular face. The port draws Liberation Bold (real
  Arial Bold metrics) and so breaks the first line one word earlier than
  s4ref. Not copied: this is a Wine font substitution, not the game.

## Map objects, settlers and buildings (2026-11-01, Phase 4)

- Two id layers per tile: moving 0x00681E08 (settlers, animals and
  buildings), fixed 0x006829A4 (trees, stones, deco, piles); flags
  0x00681E0C. GfxEngine gets them with SetObjectLayerAccess and asks
  each entity for its picture through 0x00476D00 (entity vtable +0x14,
  shared buffer 0x00732C98, 0x2D0 bytes).
- Object pass FUN_18C11BB0: rows from scrollY - 7, the fixed object then
  the moving one per tile; light = light class 8 of the landscape table.
  Kinds: 1 settler (0x18C160A0, interpolated toward the neighbour by
  direction/progress), 8 building (0x18C17350), 0x10/0x20 objects
  (0x18C1D060), 0x80 animals (not yet).
- Creation order (ids in s4ref, Tutorial 1): chunk 6 objects (pooled per
  type: one entity per animation frame), chunk 8 buildings (the tower
  380, its own settler 381 type 0x45 hidden, soldiers 382-384), chunk 7
  settlers 385-408, chunk 9 piles 409-416, animals 417+.
- Buildings: CBuilding (0x0041EBB0) holds a role (0x00424AF0 by the
  building table's kind +0x1DD; 10 = CMilitaryBuildingRole, RTTI). The
  role fills the picture (0x00432CA0): CGfxManager 0x00586370 gives the
  building (file 10 + tribe, job = type, direction 1; direction 0 is the
  site, 2 the front) and the patches (buildingInfo.xml `<patch>` slot /
  job: direction entries of the same file, e.g. FRONTWALL, DOOR); the
  soldiers inside (0x004544B0) at the places of `<settler>` (bowmen,
  class 3 of the table 0x005C9120, on top; swordsmen, class 2, below);
  the flag object 0x21D-0x21F at `<miniflag>` with the player's banner
  (GUI file 1). The drawer's order: building, patches 0-3, (4 later),
  extra parts +0x218, settlers +0xC8, patches 5-9, flag, heads +0x68.
- The define table 0x005DC724 is {char *name, u32 value} (make_exedata
  read it the other way round until now: every define lookup, also the
  objects' pingPong flags, returned 0).
- Building data and soldier places come from GameData\buildingInfo.xml
  (game.lib); jobs are define - 1, building types define - 1.

## Game and menu performance (s4-profile, 2026-11-02)

PowerBook G3 Lombard, profile build, the same scripts on the build before
(7270f55) and after; medians per picture shown:

| Scene | before | after |
|---|---|---|
| Tutorial 1, idle (`m4-game-perf.txt`) | 247 ms | 60 ms |
| Tutorial 1, cursor-key scrolling | 234 ms | 62 ms (scroll steps ~110 ms) |
| Credits scroll (`m3-credits-perf.txt`) | 81 ms | 53 ms |
| Pointer move over the main menu (`m3-pointer-perf.txt`) | 1.5 ms | 0.9 ms |

- Front end and game ran at 800x600 on the 1024x768 display: every
  picture was scaled into SDL's buffer (25 ms) and then copied with
  CopyBits (22 ms). The shell now switches the display to the game's mode
  whenever DirectDraw sets one (`display_mode=switch`), as the original's
  SetDisplayMode does; direct CopyBits presentation 13.6 ms.
- WaitNextEvent every 2 ticks handed the CPU to background processes for
  up to ~125 ms per picture (LaunchAPPLServer/RumpusFTP during tests);
  every 10 ticks now (patch 0001, mouse and keys come from the low-level
  queue in between).
- Object pass 29.5 -> 15.5 ms: lit palettes cached per frame, tile heights
  from a per-frame table, only tiles with an object, run-length images
  with one clip comparison per pixel (identical output, differential test
  of 200 000 random images against the old code).
- Rasterizer inner loop with the attributes in registers, ceilf inlined:
  full landscape 152 -> 119 ms (identical output, differential test).
- Delta scroll (FUN_18C230F0): the old picture moves by
  `((scroll - base) * triangle >> 16) - baseFrac + frac` minus what moved
  already (base: the last full redraw; y with triangle / 2); a move of the
  GUI width or the height or more draws everything. Since the triangle is
  not a whole number of pixels (0x17DC28), the moved part can lie up to a
  pixel off a full redraw, as in the original. The port clips the
  triangles to the uncovered areas (plus the GUI's columns).
- The original's game loop (0x004C54A0): one logic tick every 71 ms at
  speed 1 (0x47 / (speed - 1) otherwise); between ticks it renders as long
  as it is ahead, sleeps the rest, and skips pictures when behind.
  Reconstructed since (section "Game loop and yields").

## Hardware landscape: D3D7 in the original, RAVE in the port (2026-11-02, Phase 4)

- GfxEngine's hardware init 0x18C0DEA0 ("Begin hardware init"):
  QueryInterface for D3D7, 44 texture surfaces (256x256, or 128x128 when
  LandscapeHardware and not HQTextQuality; HQTextQuality is GameSettings
  `TextureQuality`, s4ref trace), the landscape device on the landscape
  surface (+0x38) and its render states: SetTexture(0, page 0),
  CULLMODE NONE, TEXTUREPERSPECTIVE 0, ZENABLE 0, state 0x8E 0, stage 0
  ADDRESS WRAP, SHADEMODE GOURAUD, SPECULARENABLE 1; no filter state on
  this device (point sampling). The object device (hardware objects,
  0x18C3907A) sets its MAG/MINFILTER from `Filtering` (config bit 8).
- 0x18C0FB50/0x18C0F520: the reload callback's file has a hardware block
  (flags bit 1 clear): 2.gh5 44 x 0x20000 (256x256 16-bit, 555; .gh6
  565), 2.gl5 44 x 0x8000 (128x128); the software block of 2.gl5 is
  128x128 too. Pages are copied into the locked texture surfaces.
- The walker FUN_18C230F0 is shared: with 0x18C38FCC bit 0 it collects
  D3DTLVERTEX (32 bytes, FVF 0x1C4) in the buffer at 0x18C664F4 +0 and
  calls DrawPrimitive(TRIANGLELIST) whenever the page changes
  (SetTexture first), between BeginScene and EndScene; the delta scroll
  blits the landscape surface onto itself. Texture coordinates get half
  a texel (0x18C3A514: 1/512 for 256 pages, 1/256 for 128; the transition
  table 0x18C27780 always 1/512).
- Port on RAVE (Mac OS 9 QuickDraw 3D 1.6): on the PowerBook the engine is
  "ATI 3DRage QD3D Rave Engine" (vendor 1, id 4, optional 0x3F07F2BE: draw
  buffer access, no-dither; texture memory 6.3 MB), next to Apple's
  software engine. The library is "QuickDraw(TM) 3D Accelerator", imported
  weakly (member renamed `__weak` for MakePEF; PEF import flags 0x40).
- RAVE differences found on the PowerBook: the texture origin is the
  bottom left (v = 0 is the last row; `kQATexture_FlipOrigin` for top-down
  images), and the ATI engine snaps vertices to whole pixels (x + 0.5 and
  x render the same) and samples at the pixel centres, where D3D samples
  at the integer positions; moving u, v back by half a pixel's gradient
  per triangle gives the D3D picture. With both: 99.5 % of the landscape
  equal to a software model of these rules (host), 87 % equal to the
  original's D3D picture under Proton (rest: moved settlers; the port's
  camera is (-3, -1) pixels off in both modes). RAVE wants every vertex
  inside the draw context (D3D clips): edge triangles are clipped.
- Cost on the PowerBook (Tutorial 1, profile build): walker and RAVE calls
  ~15-19 ms per update (GPU sync included, the GPU itself is not the
  limit); reading the draw buffer back ~13 MB/s with 8-byte FPU loads
  (memcpy: 9 MB/s), 62 ms for the visible picture. The GUI panel hides
  the landscape left of x 210 (host check), so those columns are not read.
  Landscape per update 42.6 ms mean / 102.6 ms full vs. software 50.9 /
  124.2 ms. Composing in video memory (no read back) is the next step.

## Moving settlers: who takes orders, test map (2026-11-02, Phase 5 prep)

Question: how to get settlers walking for performance measurements.

- **Directly controllable are all roles derived from
  `ISelectableSettlerRole`** (RTTI): `CSoldierRole` (swordsmen, bowmen,
  axe/blowgun warriors, medics; `CSquadLeaderRole`, `CHJBRole`,
  `CSaboteurRole`, `CShamanRole` derive from it) and the specialists
  `CPioneerRole`, `CGeologistRole`, `CGardenerRole`, `CThiefRole`,
  `CPriestRole`. Vehicles and ships are selectable too (selection
  accessories `ACC_VEHICLESELECTION`, `ACC_SHIPSELECTION`). So not only
  soldiers: also pioneers, geologists, thieves, gardeners and priests. All
  other roles (`CCarrierRole`, `CFreeWorkerRole`, `CBuilderRole`,
  `CDiggerRole`, `CHouseWorkerRole`, `CHunterRole`, ...) are not
  selectable.
- Input path (0x004C75F0, posted with 0x004C65C0 through the state's
  event object +0xB0, only for an active local player 0x007D19DC + p *
  0x30): left button up without a drag posts **0x1DD** (select at the map
  point), a drag of more than 4 pixels **0x1DE** (box, bit 31 with Shift)
  and draws the frame (DrawRectangle, 0x1DF while dragging); the right
  button up posts **0x1E0** with the map point (0x18 becomes 0x10).
- A settler's queued events (24 bytes, vector at +0x38, processed by
  0x00470CD0 through the role's ConvertEventIntoGoal, vtable +0x6C):
  `CSoldierRole` (0x0045C600) takes **event 0x11 with data type 0xD** as
  the player's order (+0xC flags, +0x10 target position, +0x14 target
  tile): a friendly building at the target is entered (0x00454700,
  0x0045CCD0), otherwise it walks there (0x0045BF10) and marks the order
  (+0x14 bit 31). `CFreeWorkerRole` (0x0044B0E0) has no case 0x11: it only
  gets jobs from the economy (1: become the worker of a building, walk to
  its door +0x48; 5/6: carry a good; 9).
- Smallest **indirect** activity: a finished workplace without a worker
  (e.g. one made by `Buildings.AddBuilding`) asks for one; a free carrier
  gets event 1 and walks once to the door, then disappears inside. That
  is one walk per building and needs the building roles, the job market
  and the role change on top of walking. Sustained movement indirectly
  (carriers moving goods: events 5/6) needs the transport economy
  (piles, requests, construction). Both are far larger than the order
  path above, and the walk itself is the same code (`CWalking*`,
  `CAStar64*`, Pathing/TilesAndLinks).
- Tutorial scripts do not block orders: `Tutorial.DisableExcept` only
  greys GUI controls; `Tutorial.RWM` (0x00486AA0) sets a flag in the
  fog/visibility object 0x0081FE48 (vtable +0x20 is "tile visible"), not an
  input lock; `OnWarriorMove` (event WARRIOR_SENT) only advances the
  step. Checked in s4ref (2026-11-02): **Tutorial 5 at step 1**: one click
  selects a swordsman (panel "Militäreinheiten"), a right click sends him,
  and he walks the whole way.
- Free soldiers/specialists of the local player in chunk 7 (counted with
  the port's unpacker): Tutorial 2: 1 swordsman (4 more + a priest only at
  step 16, after three buildings); **Tutorial 5: 12 soldiers + squad
  leader**; Tutorial 6: 12 soldiers, squad leader, 8 pioneers (step 1
  calls RWM(1)); Tutorial 1, 3, 4, 7, 12: none. Campaign: roman01 14
  (enemy 28), roman03 24, viking02 28, maya02 24 (enemy 126). Free games
  need CStateLobbyGameSettings and the network host first (todo) and give
  the start settlers from the start resources, not from chunk 7.

## Soldiers walking: the reconstructed chain (2026-11-02, Phase 5)

- Role kinds: SettlerValues.xml (game.lib) names each tribe's settlers
  (`SETTLER_...`, the type is the index in the name table 0x005C8394,
  S4ExeData "settlernames") and their `<role>`; the role names' values come
  from the registration at 0x00493E00 (CARRIER_ROLE 1, HOUSE_WORKER_ROLE 4,
  FREE_WORKER_ROLE 5, PLANTER_ROLE 6, SOLDIER_ROLE 7, HUNTER_ROLE 8, ...,
  TOWER_SOLDIER_ROLE 0x16, SQUAD_LEADER_ROLE 0x17); 0x00455E70 makes the role
  of the kind (7: CSoldierRole, constructor 0x0045B200, 100 bytes).
- CSoldierRole's vtable is 0x005C967C (RTTI offset 0), its CWarriorBehavior
  at +0x30 has vtable 0x005C9664 (+0 SetTarget 0x0047B350, +4 Step 0x0045CD60,
  +0x10 Arrived 0x0045CF80); Update 0x0045B8C0 calls the behavior's
  0x0047B780 with the tick.
- An order: WalkTo 0x0045BF10 queues a walk goal (type 7; 8 with order flag
  4, 9 with 8) and a wait goal 0x11 (the order's flags in its x). StartGoal
  0x0045C1E0 takes the free place nearest the goal (0x00474440 for one
  settler) and sets the behavior's target with mode 0x100000/0x200000/
  0x500000. Each step: walking +0xC, the step 0x00454590, then 0x0045CC70
  schedules the next update after 9 ticks (7 when the settler's flags & 0xF
  is 2) with progress 0xFF, else after 1 tick. Arrival (walk result & 0x70)
  sets mode 8; the next update calls Arrived, NextGoal starts the wait goal,
  which updates every tick (the enemy search, not reconstructed).
- The picture: 0x00458CE0 (from GetGfxInfo) counts the ticks since +0x2C;
  for state 0x1B 0x0045BE40 advances the frame by them modulo the walk
  job's frames (direction 2's count, 0x00585FA0; frame 0 becomes 1) and
  lowers the progress by ticks * 256 / step ticks (0x00479FF0, 0xFF counts
  as 256).
- Selection: 0x1DD maps the click with GfxEngine's GetClosestMapPoint
  (0x18C05EC0: estimate with half a row, height correction loop, nearest of
  7), 0x004AED70 collects own entities with flags 0x6000 on the spiral's
  first 19 tiles and 0x004AEBE0 keeps those whose picture (job frame 1,
  direction 0, 0x00586860) covers the clicked tile's point, the lowest
  first. 0x1DE carries screen pixels, not tiles (0x004AC9C0 stores the
  rectangle).
- Checked: host and PowerBook (Tutorial 5, `m5-soldiers-perf.txt`): boxed
  soldiers walk to the target, form up every second tile and walk back.

## Game loop and yields (s4-profile, 2026-11-02, Phase 5)

Measured first: Tutorial 5, `m5-soldiers-perf.txt` (idle, 13 soldiers
sent across the map and back), PowerBook G3, profile build, 800x600,
software and RAVE landscape. Per phase: median / p95 per picture.

| Build | fps | frame | spread (stdev) |
|---|---|---|---|
| 5b1236c, software | 9.3-13.0 | 60-66 / 330-365 ms | 67-103 ms |
| 5b1236c, RAVE | 7.8-10.8 | 61-70 / 344-366 ms | 83-96 ms |
| new loop, yields every 10 ticks | 6.3-8.2 | 72-76 / 427-445 ms | 114-168 ms |
| new loop, yields every 120 ticks | 13.0-13.5 | 71 / 84 ms | 23-41 ms |
| new loop, every 600 ticks (default), software | 12.5-14.1 | 71 / 78-83 ms | 5.6-8.2 ms |
| new loop, every 600 ticks (default), RAVE | 12.4-14.1 | 71 / 77-82 ms | 5.0-7.8 ms |

(The 600-tick rows exclude the three screenshot frames of the script and
one yield at 46 s that met the test harness's FTP poll, 1.4 s.)

- **The stutter was the event pump's yields**, not the renderer and not
  the walking: every `WaitNextEvent` (SDL patch 0001, at most every 10
  ticks) handed the CPU to a background process for 140-270 ms, about 80
  times in 75 s, 27 % of the game's time. `processActiveTime` of the
  Process Manager over one run: RumpusFTP +1257 ticks (21 s of 76 s),
  Finder +131, LaunchAPPLServer +2, the rest 0-3. Without the debug log
  (S4_DEBUG_BUILD off) the yields were the same: the log's 28 lines per
  second (Tutorial 5's script error) are not the cause. Mana PPC saw the
  same RumpusFTP time in its events zone.
- Port: yields every `yield_ticks` (options.cfg, default 600 = 10 s; SDL
  patch 0003); in between the pump takes mouse and keys with GetOSEvent.
  With 10 s between yields Rumpus took 4-14 ms per yield. The profiler's
  `yield` zone times each yield; profile builds log the processes and
  their CPU time at start and end.
- 0x004C54A0 (CStateGame::Update): the speed (0x00652250, set to 1 by the
  constructor 0x004C4950) gives the period: 1: 71 ms, 2: 47 ms, n:
  71 / (n - 1), 0 pause, 99 one last picture then pause. Each call: edge
  scroll (0x004CA9B0, BorderScroll in full screen), messages, RenderGui,
  `+0x0C >>= 1`; ahead of `+0x04` (next tick time, 0 until the first
  call): RenderFrame timed by 0x004C6110 into `+0x08`, bit 31 of +0x0C,
  then while `now + render time < next`: ShowFrame, messages, RenderGui,
  RenderFrame; Sleep the rest. Behind: a picture only when `+0x0C <
  RenderSlice` (config GFXOPTIONS RenderSlice, default 0x40, object
  0x007B65A8 by 0x004C48C0: no picture in the last 25 calls), else none.
  Then (unless +0x1E) one logic tick (0x004E5030 when the network's gate
  0x00579640 lets it; every 256 ticks the sync messages 0xFA3/0xFA6),
  ShowFrame unless skipped, `next += period`. Ticks are never dropped;
  +0x1C is a catch-up mode with up to 0x347 ticks per call. +0x1D clear:
  only GUI + picture + ShowFrame, no tick.
- Effect on the PowerBook: one picture per tick (compose ~31 ms, objects
  ~10, present ~13, logic ~9-12 = ~60 ms), ~10 ms asleep. The animation
  advances by the same tick per picture instead of 0, 1 or 2 ticks per
  picture as with the port's old 30-ms render gate.

## The game settings screen (2026-11-02, Phase 3)

CStateLobbyGameSettings (0x004CD040, 0x805C bytes, vtable 0x005D9460:
dtor 0x004CD630, Update 0x004CE330, OnEvent 0x004CE550, Refresh
0x004CDB60 at +0xC, InitView 0x004D0EF0 at +0x10). Argument "host"
(+0x41C4). Dialog 0x13 alone, 4 in a network game (0x004CF330, also in
0x007B76BC); callback 0x0053A540.

- The state keeps eight rows of 0x838 bytes (+4): free, team, name,
  colour, tribe (only copied while some slot's ready is not 6), logo (a
  change flags +0x8054+i, which Update turns into a logo copy and a
  redraw), the number column (settings +0x1D0, "-" when 0), the ping
  class (kind 1 only, limits 0x00A31B00/0x00A31BF0 of a configuration
  table), ready, kind, +0x34 (the host's own row), +0x835 (the kind
  button may change it: a human slot or an AI outside the lobby).
- The view the GUI side reads lives at 0x007B7618 (game name, map name
  from _splitpath of settings +0x10, host address 0x005746C0 or
  "Unknown", rows pointer, humans, slots, row count, map size, flags
  +0x58-0x5C, logos 0x007B7678, local values 0x007B769C-A8, start
  allowed 0x004CF370 at 0x007B76AC, ready enabled 0x004CF410 at
  0x007B76C1, local ready 0x007B76C0/C2, lobby 0x007B76C3, back enabled
  0x004CE440 at 0x007B76C4).
- Ready is 6 (an AI always; the ready button sets it for a human); a
  ready local row locks the choices (0x007B76C0). Start needs every slot
  taken or closed (network: every taken one ready), the ready button
  unique colours (free teams: every team a player) and settings +0x4A4
  or the lobby; alone the ready button is hidden.
- Images (0x005FDE90, 46 dwords, S4ExeData.dat "gsimages"): team[8],
  colour[9], tribe[6], ping[4], ready[7], {image, pressed, tooltip} per
  slot kind. The row controls (0x005FDD30) are the first row's id + row:
  number 0x86B, team 0x873, name 0x8D9, tribe 0x87B, colour 0x88E, logo
  0x8D1, number column 0x896, ping 0x89E, ready 0x8A6, kind 0x8AE, kick
  0x8B6. The selected slot's choices below: team 0x88C (0x884 up, 0x885
  down), tribe 0x883 (0x886/0x887), colour 0x88D (0x888/0x889), logo
  0x8D0 (0x88A/0x88B, not for AIs).
- The callback's events to the state: 0x4D back, 0x4E start, 0x26 chat,
  0x51 swap {local, row} (a free or AI slot at once, a human after a
  wish 0x1F58 both ways), 0x52-0x55 team/tribe/colour/logo {up, row},
  0x56 ready, 0x57 kind {row}, 0x58 kick, 0x78 preview (double click).
  OnEvent turns them into host changes 0x41C {slot, what, 6 down / 7 up}
  (what: 0 colour, 1 tribe, 2 team, 4 logo, 5 ready, 9 swap wish), 0x420
  swap, 0x405 start (0x004CE490 first gives tribe 5 a random one: rand()
  % 3, with the Trojans rand() & 3 and 3 -> 4), 0x419 leave, 0x41D kick.
  The kind button changes the settings itself: a map AI slot 2 <-> 3; an
  open slot 1 -> 2 (an AI joins, 0x0057CD20) -> 3 -> (alone) 2 or
  (network) 0 (leaves, 0x0057D020). Event 0x18 from the host starts the
  briefing for a single player map with a description in the folders
  Singleplayer/User (not free teams), else the game (goal 0x007B43FC =
  settings +0x350, cursor 4, GUI input off).
- 0x0057D300 redraws through a dynamic_cast of the current state and
  Refresh(true).
- Port (Stage 2, Main/States/StateLobbyGameSettings.cpp): host check
  m3-gamesettings.txt 98.1 % against .s4ref-out/m3/gs-2.png (the player
  name and the logos differ); m3-gamesettings-clicks.txt (colour up,
  tribe and team locked, AI to hard, Start) gives the same screen as
  s4ref and the same briefing; its Start reaches CStateGame (the game
  itself is still "landscape only"). Not yet: the logos (RTComp, the
  0xF6 drawing), the chat, the ping limits, the network paths.
  PowerBook (2026-11-02, Mac OS 9.2.2, software renderer, debug build):
  m3-gamesettings-clicks.txt passes; the clicks screen matches gs-clicks
  98.1 % (same as the host: name and logos), the briefing after Start
  is s4ref's apart from the text box line height, and the second Start
  reaches CStateGame (landscape only, the known new_game script error).

## Windows Arial metrics (2026-11-02)

Measured with `tools/gdi_probe.c` on Windows 98 SE (a copy of the JA2
VM disk under qemu, safe mode; GDI and the TrueType rasteriser are the
same as in a normal boot). For a positive CreateFont height h (what
GuiEngine2's templates use), GDI picks the pixel size from Arial's VDMX
table: the ppem whose hinted yMax/yMin fit h, and tmAscent/tmDescent are
those values. tmHeight is their sum and can be below h (20 -> 19,
29 -> 28, bold 23 -> 22). DrawText steps lines by tmHeight. Advances are
the hinted widths (Arial's hdmx). For "Wir sind als Forscher":
regular 14 -> 103 px, 15 -> 117, 18 -> 147; bold 15 -> 121, 18 -> 149.
For h=16, VDMX allows ppem 13 and 14 and Windows takes 13.

Wine (s4ref, Proton's own Arial 2.82 through FreeType) sizes the same
requests differently: fractional ppem and floored ascent/descent. Lines
come out 1 px closer (15 -> 14, 18 -> 17) and text is wider (bold 15:
133 px). Since then, the port follows Windows (owner's decision,
2026-11-02). make_fonts.py has the measured (ppem, ascent, descent,
average, maximum) per template height. It rasterises Liberation Sans at
that ppem with FreeType's v35 interpreter, whose integer advances equal
Arial's hdmx for every template size. All 18 fonts match the Win98
heights and widths. Against s4ref, text areas now differ: main menu
98.31 %, map list 96.45 %, game settings 98.15 %, briefing 90.92 %.


## GameSettings.cfg (2026-11-03, Phase 3)

- Each setting is a static `CStaticConfigVarInt` (ctor 0x004498C0:
  section, key, default; value at +8) built in the static initializers
  around 0x004E7xxx; the config manager fills them when it loads the
  section. 26 ints in GAMESETTINGS: Fullscreen 1 (value 0x007B8D98, the
  port's `g_bWindowedLobby`), Screenmode 1, LandscapeHardware 1,
  ObjectHardware 0, TextureQuality 0, Filtering 0, WindowWidth 1024,
  WindowHeight 768, MsgLevelMask -1, MsgHistory 100, BorderScroll 0,
  ExtendedTooltip 1, ScrollStepValue 10, ChatMessageFilter -1,
  WebHelpMode 1, AILevel 0 (the difficulty 0x007B8DF8), PopupAllMsgs 0,
  MusicVolume/SoundFXVolume/VoiceChatVolume/VoiceChatMicro 100,
  MusicEnabled/SoundFXEnabled/VoiceChatEnabled 1, MP3UserFolder 0,
  Tutorial 0. Plus PlayerName (a string, 0x004E90A0 sets it through
  vtable +0x18 and saves). 0x007B8E28 is ADVGAMESETTINGS ShowVideos 1
  (Config\Video.cfg), not in this file.
- 0x004E8490: the COMMANDLINE values gfxfullscreen, gfxwidth, gfxheight,
  gfxmode, borderscroll, scrollstepvalue override the settings; then the
  names (PlayerName, "Player1" means the system's user name), the AI
  names, the web URLs, and SaveGameSettings.
- SaveGameSettings 0x004BF870 = config manager vtable +0x24 (0x00598D60
  -> 0x00595CF0) for GAMESETTINGS and Config\GameSettings.cfg. Format:
  header `//`, `// Automatically generated file. Do not edit!`, `// `,
  empty line, `[GAMESETTINGS]`, `{`, the variables sorted by name
  (std::map) as `    Key = %d`, `    Key = %f`, `    Key = "%s"`, CRLF
  line ends, and `}` with no line end (the "}\r\n" is written with
  length 1). Array lines print `%d,` without the value (an original
  bug; no written file has arrays).
- Callers save after every change (CGameStateEventHandle 0x004E9F30, the
  game's options 0x004C66F0/0x004C6CE0/0x004C75F0, the engine set-up
  0x004EC270 for Screenmode and the renderer flags). WebHelpMode becomes
  0 once the help was asked for (0x004EA6E8), which is why s4ref's copy
  has 0.
- The port's file after the first start is byte-identical to the
  original's except PlayerName and that WebHelpMode (host, 2026-11-03).
  Port deviation: LandscapeHardware defaults to 0 (software) because the
  hardware probe and fallback of 0x004EC270 are not reconstructed.

## Front-end walk and the reconstruction-rate gate (2026-11-03, Phase 3 exit)

- `tests/autotest/m3-frontend.txt`, 13 shots, host vs. s4ref
  (800x600, compare_screens): menu 98.88 %, tutorial list 98.02 %,
  single player 99.66 %, three tribes 98.99 %, briefing 91.72 % (Wine's
  larger text), Dark Tribe 98.94 %, map list 97.03 %, game settings
  98.36 %, back 97.03 %, menu 98.88 %, credits 99.75 %, menu 98.88 %,
  load list 99.60 %. The rest is text (Wine's font sizing, the player
  name), as in the single screen comparisons before.
- Not in the walk: Mehrspieler (s4ref under Proton finds a network and
  opens the multiplayer screen; the port shows the original's
  "Netzwerkfehler" message, multiplayer is Phase 10), Handbuch/Tipps
  (the browser). In s4ref, leaving the briefing by Escape once ended in
  "Fatal error: Exception 0xc0000005 at 0x21112257" (outside S4_Main,
  under Proton; not reproduced in the next run). Neither game leaves the
  load list by the back gem without a selection.
- Gate (docs/plan.md "Options"), measured from functions.csv and the
  Ghidra exports' function sizes, library code left out: 608 of 9184
  functions done (reconstructed, verified, partial or stand-in, partial
  counted half by size), 207 KB of 1.50 MB x86 code = 13.8 % (S4_Main
  10.3 %, GuiEngine2 69 %, RTComp 85 %, MapAccess 45 %, GfxEngine 32 %,
  EventEngine 33 %; EconomyAI, MapGenerator, SaveGameAccess, Sound,
  Video, BB_Support 0-3 %). The sources reference 1110 original
  addresses (functions.csv lags behind them: BB_Support's trace
  functions, for one, are in the port but not marked). Five days since
  the start (2026-10-30), Phase 0 included: ~41 KB of x86 code per day,
  so ~31 more days of the same pace for the rest. The front end was
  dense in small GUI functions; the simulation (Phase 5) has larger ones.

- PowerBook (2026-11-03): the same walk passes with the same numbers as
  the host; the PowerBook writes the same GameSettings.cfg. Profile
  build with yields every 600 ticks: credits 50.75 ms per picture
  (median; 53 ms with yields every 10 ticks), pointer move 0.9 ms.
- Music around the briefing (recorded from s4ref_null.monitor): the
  menu music stops when the briefing opens (its speech plays), the
  campaign and single player screens after it stay silent, the music
  starts again on the main menu. The port does the same.

## Music in the game (2026-11-03)

- CStateGame's constructor (0x004C4950) calls 0x004C66F0 (copies the
  GameSettings values: +0x118 MusicVolume, +0x124 MusicEnabled, +0x127
  MP3UserFolder, ...) and 0x004C7230 ("StateGame: Applying new sound
  settings"): music volume (0x004F37D0: master * volume / 100, 0..127,
  ISoundEngine::ChangeStreamVolume; 0 pauses the streams), then either
  the user folder (0x004F38B0 "Snd\User") or, if Snd\Romans*.mp3 exists,
  PlayMusic(tribe of the local player (0x007D19B4 + 0x30 * 0x007D2080),
  playlist 0 = SETTLE). The port never did this, so the menu music went
  on into the game.
- CSoundManager::PlayMusic 0x004F43D0 (group, playlist, folder):
  only when the group (+0x0C) changes: 0x004F3C10 stops the music,
  CreatePlaylists, loads the group's playlists and the menu's (group 5)
  (0x004F3C80), then StartPlaylist(playlist). 0x004F3C80: for each kind
  0-5 whose section "<GROUP>SOUNDTRACKS_<KIND>" has variables (config
  vtable +0x28 0x00598E50 = count), InitPlaylist(kind) and the titles
  "<GROUP>%d" for i < count whose file opens. SoundTracks.cfg has typos
  that leave playlists empty (MAYA keys in [VIKINGSOUNDTRACKS_SEA], ROMAN
  keys in [MAYASOUNDTRACKS_DARK]); the port keeps them.
- SoundEngine playlists: StartPlaylist (0x1900250E) plays title 0; at a
  title's end (stream callback 0x19001611 -> 0x19002709) 0x19002B60
  moves on: count < 2: +1, else + rand() % (count - 1) + 1, modulo count
  (never the same title twice in a row). rand() is MSVCRT.dll's, seeded
  with time() in the engine's constructor (0x1900165A); S4_Main links its
  own runtime, so the music does not touch the game's rand() state.
- Host (Tutorial 1): menu -> "music group ROMAN, playlist SETTLE",
  snd\romans_settle_01.mp3; Escape -> menu music again.

## CGameRun::Init (0x004E4710), the new game's path (2026-11-03)

- Order: managers (0x00473030 -> 0x00A32A24, 0x00475150 -> 0x00A32A2C,
  0x00456610, 0x00425D40, 0x0040EAC0, 0x0046C600), CGameScriptManager
  (0x0047D740 -> 0x007792A0; game mode 3 sets its victory callback
  +0x638 = 0x00485480), 0x004B2680 -> 0x00A32A28, 0x004AA550, the logic
  event queue (0x400 events of 0x20 bytes, at 0x00A32A04 +0xB0),
  0x004E5390, 0x004B8D40, 0x004B12F0, 0x004B6E20. Saved game (+0x294):
  0x004E55F0 (loads EsMgr, MapObjectMgr, PileMgr, AnimalMgr chunks).
  New game: 0x004E6360(map path, flag 0x00583A00 || 0x005839F0), then
  0x004B2800(settings), 0x0049FF10, 0x004A1F30, 0x004BA7A0; both: 
  0x004E6500, 0x004F1530 (local slot -> settings +0x4A5 if 0xFF),
  CGameScriptManager::StartGame (0x0047DB40), 0x00415340.
- 0x004E6360: the map file, 0x004E7240, 0x00402790 (chunk 0xD), 0x00525CE0,
  buildings 0x00426AD0 (chunk 8), settlers 0x00457220 (7), piles
  0x0041B940 (9), the script (chunk 0x10, under 4 characters = none)
  0x0047EC40; fog: 0x007D8940 = 0x10 unless settings +0x361 and +0x2B4 <= 10.
- 0x004B2800: when settings +0x24 == 1 (MA_GetMapData's last value: the
  map has neither settlers nor buildings (chunks 7/8), and the random map
  path sets it), for each slot i < +0x58 whose kind (+0x5C + 4i) is not 0,
  0x0047DB80(this, level +0x28 (1-3), x +0xEC + 4i, y +0x110 + 4i, player
  i + 1, AI 0 for kind 1 (a human), else kind - 1). 0x0047DB80 runs
  Script\Internal\StartResources.txt (game.lib) in the map's Lua state
  and calls CreateStartResourcesFew/Medium/Many(x, y, player, AI). The
  file uses Goods.AddPileEx (287x), Settlers.AddSettlers (113x),
  Buildings.AddBuildingEx (GUARDTOWERSMALL), Game.PlayerRace and the
  Goods/Settlers/Buildings constants. Every Singleplayer map has chunks
  7/8, so in the single player free game only random maps use it; the
  Multiplayer maps have none (not listed in single player).
- The free game's "landscape only" (AllGreen) had other causes: the
  script's `AI.SetPlayerVar` (the table AI is registered by CAIScripting,
  vtable 0x005F6F78, method 0x0050FEC0, outside 0x00487750) and the
  castle without a role.
- 0x0049FF10: per player (count 0x007D207C), table 0x0072CEE8 stride
  0x10C: ((n + 9) / 10 + 1) * 10 into +0x1001C. 0x004BA7A0: copies and
  sums 8 players' statistics blocks (0x112C, stride 0x1128).

## Start resources, Lua AI table, building kinds (2026-11-03)

- CAIScripting::0x0050FEC0 registers the global table AI: {name, int}
  constants at 0x005F6E60 (DIFFICULTY_LEVEL_*, ATTACK_MODE_*, CMD_*),
  functions {name, function} at 0x005F6EC0 (DbgTst ... ) and 0x005F6EE8
  (SetPlayerVar, AttackNow, ..., NewSquad). tools/lua_tables.py reads
  them from the code (push of "AI" at 0x0050FEE9, mov esi lists).
- Goods.AddPileEx 0x00485670 (x, y < size, good 1-0x2A, count 1-8) ->
  0x0041B6F0: spiral entry k tops up a pile of the good (kind 3) to 8,
  entry k - 50 takes a new pile (blocking & 0x39, fixed and moving layer
  free, a territory record), k <= 9999; the territory's tribe changes
  the good (0x0041B9D0, table 0x00627770). Settlers.AddSettlers
  0x0047FAE0 (player with 0x008076DC[player] > 0, type 1-0x42, count
  1-1000) -> 0x00455370: every spiral entry (20000) with moving layer 0
  and blocking & 0x39 clear gets one via 0x004551D0(..., 1).
  Buildings.AddBuildingEx 0x00482E60 (type 1-0x52) -> 0x00424940(x, y,
  player, type, 0, -1): radius 0x18, entries up to u16 0x0066E5BE + 4r,
  the placement check 0x00427610 counts as success for every result
  but 0 (its -1 "impossible" included); military ones get a soldier
  (0x00426C20, kind 0). Game.PlayerRace 0x00484170: the player table's
  tribe.
- Building kinds (the XML loader compares HOUSE_KIND_* names, 0x00492xxx):
  BUILDINGSITE 0, SIMPLE 1, PRODUCTION 4, WORKSHOP 5, GATHER 6, MINE 7,
  FARM 8, LOOKOUTTOWER 9, MILITARY 10, BARRACK 0xB, STORAGE 0xC, TRADE
  0xD, RESIDENCE 0xE, CASTLE 0xF, SMALLTEMPLE 0x10, BIGTEMPLE 0x11,
  DARKTEMPLE 0x12, EYECATCHER 0x13, MUSHROOMFARM 0x14, MANAKOPTERHALL
  0x15 (WORKUP/ANIMALRANCH set other fields). Map building type = the
  BUILDING_* define - 1 (castle 0x30, big temple 0x2C).
- CCastleRole (vtable 0x005C4A94) derives from CMilitaryBuildingRole:
  Enter is the same (0x00432790); its picture 0x0042DA30 takes patch
  0xAD (static list 0x0072C290) as the main image, the rest is the
  military picture. CEyeCatcherRole (0x005C498C): picture and patches
  (0x0042FAA0).
- Checks: host and PowerBook (m4-freegame.txt): AllGreen shows the
  Viking castle with its soldiers and the big temple as s4ref
  (.s4ref-out/m3/gs-game.png); no script error. Start resources forced
  on AllGreen on the host (temporary switch): tower, settlers and piles
  at the start. Tutorial 1 on the PowerBook unchanged (34.62 % against
  t1-start.png, as the host).

## Fog of war, tribe GUI files, text window (2026-11-03, Phase 4)

- The game's GUI images per tribe (0x004ECC90 with a game running,
  0x00A32A04): Gfx file 9 Romans, 19 Vikings, 29 Mayas, 39 Trojans
  (CGfxManager +0x88C + file * 0x10); the menu's file 0 is closed during
  the game (12 MB) and enabled again with the menu, the tribe files then
  closed. GUISet<Tribe>.DAT's image ids index that file (the Viking
  set's 772-852 are Roman pictures in file 9: the earlier Roman icons).
- The text window (dialog 0x42) opens with the first Tutorial.ShowText
  (GUI manager, event 0x263 when closed); a free game starts without it.
- CFogging (vtable 0x005F7DEC, object 0x0081FE48 via 0x0066063C; init
  from the tiling's 0x00522500, tick from 0x005226A0, reset at the end of
  0x004C64B0). Per tile a byte: bits 0-2 the kept level (7 never seen;
  the territories set 0, neighbours 1, rings below), 3-5 this round's
  (lowered by sight), 6-7 rounds unchanged. Sight (0x0051A7D0): the
  spiral up to ring r level 0, rings r+1..r+6 levels 1-6 (ring k: spiral
  words 2k-5..2k-3). Radii (0x0051A920; the player's entities with flag
  0x2000000): settlers with a class (flags & 0xF) 15, type 0x30 25;
  kind 2 25, kind 4 20; buildings 0x1F/0x20 20, 0x2D 45, towers 0x2E/0x2F
  35/40 and castle 0x30 45 when the role's flag (+0x1D) shows; types
  0x32/0x33 with flag 0x200000 of any player 25.
- A round is 40 ticks: 32 ticks state 1 (1/32 of the entities' sight
  each, the fading step 1..15), 8 ticks state 2 (1/8 of the rows each,
  0x0051AB30 MMX): per tile the kept level restarts this round's, the
  landscape light byte gets old = previous new, new = min(this round,
  limit) with limit 7 for a black tile, else max(new, 3): a tile seen
  once stays at most at level 3. Rows that changed go to
  SetFoggingRange; GfxEngine draws them again while the step fades.
- Flag 0x2000000 on buildings comes from the roles' common init
  0x0042A160 (all 19 role inits call it); settlers get their class
  (0x0072E0B4[type]) in flags bits 0-3 in the constructor 0x00453180.
- Tutorial.RWM(1) sets the no-fog flag (kept encoded with the map size
  and 0x008076C8 against cheats); from the next round two rounds clear
  all levels, then the fog stops updating.
- Checked: AllGreen's start on host and PowerBook (m4-freegame.txt):
  minimap black but the castle's surroundings, same shape and size as
  s4ref (gs-game.png; s4ref's minimap adds the territory border and the
  settlers, the colour callback). Tutorial 1 on the host: whole map
  after RWM as s4ref.
- Landscape texels: Tutorial 1 34.6 % identical pixels; no offset
  (best shift 15 % vs 12 % in a grass area), mean colours within
  0.5/255, sampling at pixel centres 34.4 %: the port's plane-equation
  rasterizer differs from 0x18C2E8CB's edge setup per texel (polish).

## Territories and the minimap's objects (2026-11-03, Phase 4)

- CTiling: vtable 0x005F9210 (RTTI; slots +0x00 Init 0x005225B0, +0x04
  Clear, +0x08 Tick, +0x0C/+0x10 block/unblock a tile, +0x1C SetOwner
  0x00522B40, +0x4C retile from owners 0x00523180), object 0x009040F0,
  pointer 0x005F916C (.rdata; every caller goes through it). Per tile a
  u16 region id (0x009A4124; ids < 10 are the owners themselves, tiles
  outside the regions), records 0x14 bytes at 0x009040F8: +0 owner in
  bits 0-3, size in bits 13-21; per 16x16 block the owners' bits at
  0x00832828 (2 bytes per block, 0x80 per row), the tiles per owner at
  0x009A4100. The tiling's flags array 0x009A4140 is 0x00681CF0.
- Start owners: 0x00402790 reads map chunk 6 (4 bytes per tile: object,
  owner, flags, 0x00681E0C) and keeps the owner where the terrain type
  is above 8, else 0; it hands them to the tiling's Init.
- SetOwner 0x00522B40: counts first, then on land (terrain > 8) the
  owner, the regions (0x00521910/0x005219B0/0x005222C0, eco sectors via
  0x004A09E0), the border bits 0x0051F5C0 (tile and its 6 neighbours:
  0x0051F520 sets light bit 7 on an owned tile with a land neighbour of
  another owner) and the fog's vtable +0x1C 0x0051B4C0.
- Claims: CMilitaryBuildingRole's first soldier (0x00432790 ->
  0x00432430, role +0x1D) runs 0x00401E30(x, y) unless the map's
  buildings are loading (CBuildingMgr +0x2ECC = 0x006E7E4C, set by
  0x00426AD0): then 0x00401D60 only marks the player's own tiles in reach
  (blocking bit 7). 0x00401CF0: types 0x2E/0x2F/0x30 reach 3499/3999/
  4999 spiral entries, radius 37/40/44. 0x00401E30 (0x1B67C bytes of
  stack): a 101x101 grid of 11-byte cells (best, influence of players
  1-8, state, winner); occupied buildings within 100 tiles whose radius
  + 50 >= hex distance (0x0051BCA0) add 50 - ring per entry (capped
  0xFE, the building's tile 0xFF), ties keep the first in scan order;
  then spiral entries up to word 77 (ring 40): the winner takes a tile
  unless its owner has influence left there; no winner clears blocking
  bit 7. Role vtable +0x2C (0x00432FD0) reruns it on a building's
  destruction (0x0041FA60, 0x0041FBA0).
- Fog (CFogging): ResetLevels 0x0051ADE0 sets the local player's (or the
  allies') tiles 0 per block with their bit, neighbours of seen land 1
  and spiral entries 7..word 9 at most their ring; 0x0051B4C0: gained
  land 0 with entries 1..word 9 ringed (0x0051A6E0), lost land 3 and
  entries 0..18 recomputed (1/2 next to seen land, else 3).
- Minimap objects (GfxEngine): SetMiniMapColorCallback 0x18C06B50
  (game 0x00402DD0), SetOwnerIDCallback 0x18C06E20 (game 0x00402F90:
  the player table's colour 0x007D19C4 + owner * 0x30, + 1). RenderFrame
  calls 0x18C10C90 (objects of the phase's tiles) before 0x18C10920
  (landscape part, skipping samples whose hold 0x18C6D150 is not 0);
  hold reloads from 0x18C66AC8 (tiles per sample, 0x18C11A40), 0xFF
  after the full pass 0x18C10EC0. A tile without object colour but
  with light bit 7 and fog < 3 gets the owner's player colour
  (0x18C739E0 + index * 12).
- 0x00402DD0: the moving layer's entity with a player; kind -> category
  0x007D1790 (settler 2, settler with a class 0x16 -> 1, kinds 2/4 1,
  buildings 8/10 0, 0x7F territory 3), shown per 0x007D1508 (0x004F0B70
  from GUI event 0x6A with the buttons' mask, bits per kind 0x007D1580);
  category 1 in the player's colour of 0x007D1404 (local/ally/enemy,
  0x004F0BC0, all white), others 0x007D1494; territory fill 0x007D1520.
  s4ref at the start: mask 7 (white soldiers, light-blue 98/186/254
  settlers and buildings), territory fill off.
- Player colours follow the lobby (CGameType +0x134): s4ref's free game
  (fg.txt) draws player 1 in colour 2 (green); the port used player - 1.

## Animals (2026-11-03, analysis only; moved to Phase 5)

- No map chunk holds animals (the save game's AnimalMgr chunk does). The
  animal manager's start 0x00415340 sizes the 16x16 block grid (edge
  >> 4), the limit from the land share (tiling vtable +0x34) and
  `ANIMAL_DATA`/`HUNT_PERCENT` (default 50), collects the blocks for the
  ambient effects (0x0050E010 kinds 0xC, 2, 7, 0xD) and counts the kind
  0x80 entities already there (loaded games).
- Its tick 0x00415E80: while fewer animals than the limit (+0x100) it
  picks a random block (two game RNG calls) and 0x00417070 chooses the
  animal list from the AI's resource map (0x007DB3A8, 0x2A bytes per block,
  AI_ResourceMap.cpp, 0x0050E280; see the m5.3 section): a building in
  the block (0x009A4698) list 9, trees/water shares (+0x20/+0x21 > 100)
  list 8, else by +0xE against three limits lists 1-4. The spawners
  0x004159E0 / 0x00415C70 / 0x00415D50 search a free tile (0x004177B0)
  and create CLandAnimal (0x00417240: 0xAC bytes, ctor 0x00417F30, the
  type table 0x0068C9A0 of 0x28 bytes per type from the Animals config).
  Every 3rd / 11th tick 0x00417590 / 0x004172D0 start ambient effects
  near the screen centre (their own RNG at +0x17C); 0x00417860.. play
  ambient sounds (sound manager +0x20, vtable +0xC, sound group 7).
- So animals need the EcoManager's statistics first and they consume
  the game RNG every tick: they come with the economy (Phase 5).

## MapGenerator.dll (2026-11-03, Phase 4)

- Reconstructed in full (`Engines/MapGenerator`, 58 functions) and equal
  byte for byte to the DLL at its boundary (landscape and objects handed
  to Finish, every PlaceObject call, the starts, the 160x160 preview) in
  34 cases: sizes 128-1024, 1-9 players, land 10-90, resources 5/10/15,
  mirror 0-3, with and without objects (`tools/x86oracle/mapgen_ref.py
  --raw` against `tools/x86oracle/mapgen_test.cpp`).
- The DLL sets the x87 to 24 bits and chop in all three exports
  (_controlfp(0xA031F, 0x30F031F)); every float result is cut toward zero
  (X87.h). Its RNG: seed = seed * 0x6C078965 + 1, value = seed >> 16,
  reset to the parameters' seed in CreatePreview and GenerateRandomMap.
  pow() only squares and cubes small integers.
- Plan: a land/sea grid of isqrt(size)/4 (players spread by distance
  sums, or drawn in one half/quarter for mirrored maps), doubled into a
  coarse map with mountains 0x66, forest 0x68, stone 0x69, desert 0x6A,
  starts 0x65; each coarse cell becomes overlapping diamond shapes
  (random-walk outline, flood fill) that raise land, mountains, desert
  and swamp; terrain borders, rivers (start to the sea, then from random
  land) with fish, resources near the starts and in the mountains,
  mirroring, slope clamp, grass around the starts; then trees, stones and
  decoration through the host.
- Quirks kept: the river's neighbour test adds dx[j] to both axes
  (0x1A807347); the coarse BFS treats an off-grid neighbour as the cell
  itself; Grid8 checks only the upper bounds.
- The DLL's only static constructor (_initterm table 0x1A809000) builds
  the hex spiral 0x1A809080 the river mouths search; the oracle has to
  run it (0x1A8075D0) or the rivers never reach the sea.
- S4_Main's side: the holder 0x007D2088 (vtable 0x005E8EF8, +0 Init with
  the parameters, +8 Generate, +0xC the in-memory map file, +0x14 the
  8-character code -> parameters (0x004F1F10), +0x18/+0x1C parameters ->
  code, +0x24 "<...>" test, +0x28 parameters -> "<CODE>", +0x38 the
  preview, +0x3C the starts chunk). LoadMap (0x004EE590) treats a path
  "<CODE>" as a random map. The map file gets chunks 1, 0xD, 6, 0xDC
  (0x004F1C60).

## Random map screen and holder (2026-11-04, Phase 4)

Run and compared on 2026-11-04, see "Random maps compared" below.

- Holder 0x007D2088 (vtable 0x005E8EF8): +0 Init(params) = Reset, new
  host 0x004F1640 (0x140), preview 0xC800 bytes, map file 0x00403810,
  InitRandomMap, CreatePreview(160); +4 Reset; +8 Generate =
  GenerateRandomMap then chunks via 0x004F1C60 (1: host+0x120 0x18 bytes,
  +4 players, +0xC size; 0xD landscape; 6 objects; 0xDC: host+0xC4 0x5C
  bytes [0]=0x5C [1]=1 [2]=9, +0xC size, +0x10 players, +0x14+4p x,
  +0x38+4p y of player p 1-8); +0xC map file; +0x10/+0x14 decode;
  +0x18/+0x1C encode; +0x20/+0x24 "<...>" test (else "random map");
  +0x28 "<CODE>"; +0x38 preview; +0x3C starts record.
- Code (0x004F2240 / 0x004F1F10): 64-bit value, 8 base-32 digits
  ('0'+d, 'A'-10+d), least significant first: bits 0-2 players-1, 3-4
  resources/5-1, 5-8 size/64-4, 9-10 mirror, 11-14 land/10-1, 15-34 seed.
  Decode uppercases, digits as signed chars; valid: players 1-8, size
  0x100-0x400 step 0x40, land 10-90 step 10, seed <= 999999, char 7 '0'.
  Decode zeroes the params first (also on failure), then [0]=0xB8 and
  +0x28+0x10i = 0x10.
- Host: ctor clamps size 0x40-0x400 (&~0x3F), players 1-9, loads the
  object info (0x0040EAC0). Alloc (0x004F1860) resets the starts record
  (0x004F1820) and allocates landscape (byte 1 = 7) and objects. Finish
  (0x004F1930): slope nibble of landscape byte 2 (0x004F1760: up - down
  height, (d>>1)+8, 8 flat, edges use the tile), objects byte 2 |= 1 on
  terrain with flag 0x10 of 0x004010D0 (types 0-8, 0x50, 0x51, 0x80,
  0x81). PlaceObject (0x004F1990): footprint records +0x962C + define*8
  from ObjectInfo.xml (0x004103A0: flag when blocking < 1 and id in
  0xD1/0xD2/0xD3/0xA2/0xFF: inner 1, outer building+1; else inner
  blocking, outer blocking+building; 0xD8 building 1); rings by the
  spiral's ring starts (u16 0x0066E5BC + 4r); inner entries must be on
  the map, empty, (&0x43)==0 (flat objects: none), outer entries on the
  map and (&0x43)==0; inner |= 0x41 (flat: own tile |= 0x42), outer |=
  0x40.
- LoadMap 0x004EE590 random branch: decode, Init, Generate, starts from
  chunk 0xDC; no campaign/editor, resources 1, map data 1 (start goods
  from StartResources.txt), mode 1 with conflict and cooperation, texts
  empty, setups 1, +0x315-0x318 set, per slot tribe 5 (random), start,
  team i, human, kind 1 for slot 0 or a network game, else the AI kind;
  single, multiplayer, teams = players. Then the common tail 0x004EFC12.
  The game start (0x004E6360) reads the holder's map file (port:
  MapFileLoadChunk on a "<...>" path).
- Screen CStateMDRandomMapParameters (factory 0x004DAB20, ctor 0x004DAB80,
  OnEvent 0x004DAF60, callback 0x00548070, init 0x005472F0, refresh
  0x005478F0, preview 0x004DBC90/0x004DBD20): gDialog 7 (6 in the
  lobby); g_pMissionCD vtable +0xC(6, cb) = 0x004E4480 loads
  Menu\GuiSetMDStartscreens.dat once and 0x00572550(0x12, data, 6, cb):
  delete IGuiEngine, disable the old set's Gfx file (the set number),
  enable Gfx file 0x12, new engine Init(data, dialog, cb, language),
  CloseDialog(dialog); vtable +0x10(0, 0x00540420) switches back to set 0.
  Event and control tables are in the source comments.
- Port: the preview drawer 0x004DBD20 equals the map list's 0x004CF690
  except its player count (+0x58, else +0x300), so the port reuses
  DrawMapPreview.

## Random maps compared (2026-11-04, Phase 4)

Script `tests/autotest/randommap.txt` (seed 123450, code 94CQHO30, 512, no
mirror, 70 %, medium, 2 players), the same steps in s4ref
(`.s4ref-out/rm/`), host and PowerBook.

- Screen: random map 97.85 %, preview 97.85 %, game settings 98.28 % (the
  rest: glyph edges and the player name "steamuser"); the preview pixels
  are the same. PowerBook = host 100 %. The settings screen shows
  `<94CQHO30>` as the map name, as the original, and the holder's preview
  (0x004CF540; not in a network game). Start goes straight to the game:
  no briefing for a random map.
- Seed field behaviour, same in both: emptying the field makes the screen
  write "0" with the cursor at 0, so typing 12345 gives 123450 and a sixth
  digit is refused.
- Generated map: `tools/x86oracle/mapgen_ref.py` (the DLL in the oracle with
  the Python host) and the port are byte-equal in the landscape, objects
  and starts. A footprint bug found on the way: the XML's define value - 1
  is the map's object type (0x0040EAE0 is read with the type byte), as for
  pingPong.
- **The real run under Proton differs from the oracle and the port**:
  dumped from the holder (`tools/s4ref-peek/peekm.c`, 0x007D2088 +8 host,
  host +0x138 landscape, +0x13C objects): heights, preview and starts are
  equal; landscape byte 1 differs in 858 tiles (rivers), objects 4609 vs.
  4883. Two runs of the reference agree, with different heap addresses, and
  Init/CreatePreview twice in the oracle changes nothing, so it is neither
  uninitialized memory nor the screen's call order. Most likely `_CIpow`,
  the DLL's only numeric CRT function next to `_ftol`: s4ref's process uses
  Wine's builtin msvcrt.dll, the oracle an exact multiplication. The
  shipped Microsoft MSVCRT.DLL (6.00.8797) is exact in neither: run in the
  oracle, 2188 of 2404 results differ slightly (87615.99999999993 for 296²)
  and `_ftol` would cut those down by one. Which results real Windows gets
  needs a real x87 running Microsoft's DLL; s4ref can not (it does not
  start with `WINEDLLOVERRIDES=msvcrt=n`). Not verified further; polish
  list. Effect: the same kind of map from the same code, not the same
  rocks and trees, until a Windows check is done. Matters for multiplayer
  (Phase 10).
- Start: placement by 0x00455370 is the same spiral in both, but the
  original's settlers have spread out 6 s after the start; the port's stay
  in a block around the tower (settler roles, Phase 5).
- Timing on the PowerBook: Start to the settings screen ~3.3 s for 512x512
  (generator and chunks, debug build), the game runs afterwards.

## Edit fields (2026-11-04, Phase 4)

GuiEngine2 0x18804B60 and helpers: a left button release on a field type
5/0x14 gives it the focus (0x18806F30: flag 0x40, cursor at the nearest
character from widths measured per character, 0x18806600). The timer
toggles flag 0x80 every fourth tick; the cursor is a white line at the sum
of the shown characters' widths + 2 (end of 0x188040E0). Event 0xB: End,
Home, left, right, Delete; all other keys are taken while focused. Event
0xD: Return (callback 3), Escape (4), Backspace, else characters allowed by
the field's flags (0x18807060: 1 digits, 2 letters, 4 digits, letters and
`+_- `, 8 punctuation, 0x10 space, 0x20 umlauts; length limit +0xC, at most
0x7D), each change callback 2. Flag 0x40 changing clears +0x22 and calls
callback 1; 0x80 and 4 call nothing. Field scrolling 0x18806910.

## The logic trace: the reference for Phase 5 (2026-11-04)

The original keeps a ring of trace entries (pointer 0x0065D588: index, one
dword, 0x800 entries of 0x18 bytes: format string, 5 arguments). The index is
-1 in the shipped game, every trace point then does nothing; set to 0 from
outside the ring runs and the game behaves the same. `tools/s4ref.sh trace`
(tools/s4ref-peek/s4trace.c) follows it: start it at the menu, before the game
starts. It must poll without sleeping and format afterwards: CGameRun::Init
writes 4254 lines for Tutorial 1 in a burst, and a slower reader loses whole
laps of 2048 lines without any sign (a 50 ms poll saw 158 lines of Init).

- What it holds: `==> GameRun::Run(): tick, seed, counter` and `--> X::Update():
  seed, counter` for every part of 0x004E5030, `CMapObjectMgr::LogicUpdate():
  size, CRCs` (zlib's adler32, 0x0058A740, 0x0062C980 from 1: the ids of the
  tick's update slot, then the sizes of all 32 slots), every RegisterForLogicUpdate,
  LogicUpdate, GetFreeSlot, CSettler and CBuilding constructor, SetEvent,
  ConvertEventIntoGoal, CMapObjectMgr::Kill, CAIMain::PostAIEvent.
- The original is deterministic: two runs of Tutorial 1 without input give the
  same lines over 769 ticks, Init included.
- The logic RNG (+0x4C/+0x50 of CStateGame, also +0x2C/+0x30 of 0x00A326C0)
  starts at the constant 0x46F6F, counter 0 (0x00583830). The tick (+0x20) is 1
  in the first Run. Tutorial 1 enters Run with counter 249, Tutorial 5 with 397.
- 0x004B2DE0 in Logic::Update takes one RNG call per size^2 / 2000 tiles (32 per
  tick at 256), plus 0x004B29E0 for a tile with a low nibble in the object flags:
  the most frequent caller by far (0x004B2F2A 1899 of the first 3000 calls).
- Other callers of the first 3000 calls (`tools/s4ref.sh rngwatch`, a debugger with a
  hardware watchpoint on the seed: every write with the code's address and tick):
  0x00458CC3 441, 0x00412BFE 192 (tree constructor, Init), 0x004B29FD 144, the
  animals' 0x00415EC0/0x00415EE9 59 each, 0x00418xxx, 0x00524B75 20, 0x004533D2
  27 (the settler's direction), 0x004450E0 15 and 0x004458F6 15 (a role's
  constructor: a random timer 300-599 and the first update in 1-4 ticks).
- Ids 1-6 are six entities of 0x00453490 (0x68 bytes, vtable 0x005C8238, type
  0x44, kind 0), made by the entity table's constructor 0x00475150, what they
  do is not identified. The port has them as CSpareEntity. With them the map's
  ids 1-406 have the same kind and type as the original (compare_entities).
- Reference run vs. port (Tutorial 1, 300 ticks): first differing line 842 of
  Init, after the same objects: the building registers an update at once (delta
  16) and makes settler 381 (type 69, without a CSettler line), the settlers'
  role constructors register and draw. Then piles registering (type 16, delta 31).

x86 and PowerPC run the same logic: the host's and the PowerBook's S4TRACE.txt
are equal in all 4491 lines of 299 ticks (QEMU too).

## LaunchAPPLServer "stops answering" (2026-11-04)

It does not crash. The classic-mac-hardware MCP kills its LaunchAPPL client after
45 s (LAUNCHAPPL_TIMEOUT) while the app keeps running on the Mac. After such a
run (`randommap`, 82 s) the port was open for one probe, then closed for 8-12
minutes (closed 12:03:09, still at 12:13:26, open 12:15:26) and came back by
itself. Runs under 45 s leave it open. With a client that stays connected until
the app quits, two `randommap` and one `m5-soldiers-perf` in a row started
at the first attempt and the port stayed open (probed for 30 s after each).
So `tools/machw.py` runs `LaunchAPPL` itself; the MCP does the files. Exit -13
was the client's SIGPIPE on a refused connection; machw.py retries that for 15
minutes, for a port left closed by an earlier MCP run.

## The map's start in the logic (m5.2, 2026-11-04)

What makes the 249 random numbers before tick 1 of Tutorial 1 (PowerBook = s4ref):

- `AddSettler` 0x004551D0 makes the role first (0x00455E70), then takes the slot, then
  the settler: a carrier's constructor draws `r % 300 + 300` (its idle timer) before
  the settler's direction (`r % 6`), and the role's `StartGoal` for goal 0x11 draws
  `(r & 3) + 1` as the first update for a carrier; digger, builder, free worker and
  soldier schedule 1.
- Job lists 0x00473030: `tribe * 0x10B + index`; index 1-0x42 a type's default (one
  goal 0x11 with the type's first job), 0x43-0x83 a second default (0x0A, 0x18), the
  JOB_ defines (the "defines" table holds them and the job parts) from
  `GameData\JobInfo.xml`, `duration` 0 meaning the job's frames. Other tribes share
  tribe 0's default lists if tribe 0 has the type; making them needs all 20.gfx-24.gfx
  (20 MB each) loaded, so the port makes a tribe's lists at its first use with its own
  file's values.
- A door is a settler: 0x00455420 in the military role's Init, right after the
  building's slot (type 0x45, no random number, hidden, in the moving layer at the door
  tile). The building then schedules 16, afterwards 15 for ever (0x00432C00; below full
  health it draws a number and may repair). Map piles schedule 31 for ever.
- Tower soldiers: `AddSoldier` 0x00426C20 makes a normal soldier on the first free tile
  around the flag (spiral up to word 0x0066E5FA), takes it off the map and the update
  list, `Enter` 0x00432790 replaces its role. Kind 0 (the tower's foot) never updates
  again, kinds 1 and 2 (on top) look out every `31 - (r & 3)` ticks.
- Stepping aside 0x00524700: a settler without work tries it every update. Without an
  occupied neighbour it stays (result 8, without a random number): a carrier then
  waits `(r & 3) + 1` ticks. With one it picks a neighbour by weights over the two rings
  around it (one number); that is why crowds spread out. Workers (walking kind 1) stay
  on their player's land.
- Logic::Update 0x004B2860 calls 0x004B2DE0 after the objects: `edge * edge / 2000`
  tiles per tick, every 13th, one number each (32 on a 256 map): the path's wear fades,
  fish spread, objects 0xC1-0xD0 may go and bushes grow.

## Animals and the define table (m5.3, 2026-11-04)

- The define table 0x005DC720..0x005E8798 is {u32 value, char *name} (6159 entries)
  and holds, in groups each starting at 0: EFFECT_, ACCESSORY_, ANIMAL_ (types, jobs,
  ANIMAL_LAND_), BUILDING_, OBJECT_, GOOD_, SETTLER_, the job parts (from DUMMY_NONE),
  VEHICLE_, SOUND_, then texts mixed with JOB_ (values 67-266). SOUND_ANIMAL_* of
  Animals.cfg are not in it: they stay 0, so the original's animals have no such sound.
- 0x009A4690: per 16x16 block five lists {u16 head, u16 count}, linked through an
  entity's +0x1C/+0x1E. List = (kind & 0x50 ? 4 : 0) | (kind & 0x88 ? 2 : 0) |
  (kind & 0x86 ? 1 : 0): settlers 0, vehicles 1, buildings 2, animals 3, piles 4. So
  0x009A4698 is the buildings' head, 0x009A469C/E the animals' head and count.
- AI\AI_ResourceMap.cpp 0x0050E280 fills 0x007DB3A8 (0x2A per block): +0 per high nibble
  of 0x00681E0C the sum of the low nibbles (nibble 7: trees, so +0xE), +0x10 the sums over
  the neighbour blocks, +0x20 tiles per land class (0: blocking bit 2, dark land; else
  0x00805E74[type >> 4]: 1 -> 1, 4 -> 2, 9 -> 3, 2 -> 4, others 7), +0x27 the ground's flags.
- The tiling's land count (vtable 0x005F9210 +0x34, 0x00522F10) is size * size minus the
  tiles whose 0x00681CF8[type] (0x004010D0) has bit 0 clear; it bounds the animals:
  LAND_POP * land% * blocks * blocks / 10000.
- `CMapObjectMgr::Kill` 0x00476070 takes the entity off at once and puts its id on the
  second list of the slot before the current one; it is deleted, and its id free, when
  that slot comes round after 31 ticks.
- GfxEngine 0x18C11BB0 draws kind 0x80 as kind 1 is placed (the step's interpolation),
  with the common image routine.

## The economy sector and the workers' tools (m5.4, 2026-11-04)

- `CEcoSector` (constructor 0x004975A0, 0x3C8 bytes; manager with the sectors at
  +0x14 + 4 * id). Per sector: free carriers to keep +0x20 (5), carriers on their way
  to a new job +0x22, settlers per type +0x24, lists per type +0xAA (entity +0x28, +0x2A,
  flag 0x40; newest first, so the last carrier of the map goes first), piles per good
  +0x130, specialists' requests +0x2A4 (5, signed), diggers' and builders' +0x2A9, stock
  per good +0x2AC.
- The tick (0x004B2860): when `tick & 0xF == 0xF`, 0x004A0920 (0x0049CD00, transports),
  0x004A0940 (0x0049BF80, specialists), 0x004A0960 (0x0049C3F0, workers). They run at the
  end of `Logic::Update`, after the objects' updates, not in `EcoSector::Update`
  (0x0049FEE0 every 32 ticks is the settlers' strike check 0x004A1190).
- At the game's start 0x004A1F30 runs 0x0049DAE0 per sector: requests
  min(5 - count, stock of the tool): builders min(5 - +0x2A, hammers +0x2D0), diggers
  min(5 - +0x28, shovels +0x2EA); only with more than +0x20 free carriers.
- 0x0049C3F0: one worker per type per run; table 0x0064FFE0 {type 3 -> 0, type 2 -> 1}.
  Carrier = head of list type 1; tool = byte at 0x0072E14D + (type + tribe * 0x46) * 0x2C
  (`<tool>`); pile = nearest with count != reserved (0x0041B630). The pile reserves
  (0x0041A910: entry {carrier, -1, slot 2}, carrier's role +0x14 = pile, +0x46 + 1, leaves
  the good's list when nothing is free). Event 0x15, `type 0, data type, pile, 0`.
- `CCarrierRole` 0x00445FE0 case 0x15: `JOB_CARRIER_GET_GOOD_CHANGE_JOB` (list 0x97):
  GO_TO_SOURCE_PILE 0x12 (walk flag 0x1000: the walk ends next to the target, 0x00523C90),
  GET_GOOD 0x16 (half the picture, then the good: count - 1, stock - 1, the other half),
  CHANGE_JOB 0x1A: 0x004466C0 -> `CSettler` 0x00453C50: new type, block list again, new
  role, default job, into the sector's list.
- A pile's constructor marks its tile (walk flags | 7, blocking | 2) and adds its count to
  the sector's stock; kind 3's role (0x004194D0) lists it per good. An empty kind 3 goes
  (0x00419550).

## The path planner and the script files (m5.5, 2026-11-04)

- Regions: every 16x16 block is split into connected tiles of one key (owner, terrain
  class 0x00681CF8, parity). Layer 0 is the ground; layer 1 the land with nothing blocked
  within two tiles, in water the words from 0xC000 (distance from the shore). Region
  records from id 10; below 10 a tile holds its owner. A record's +0x04 is ground sector
  (low 16) and eco sector (high 16). Blocking bit 0 is set only by the tiling (0x005226C0,
  0x005228D0); water and the map's edge get it in Init. Details per function in
  `retro68/S4Main/Pathing/TilesAndLinks.cpp`.
- `FindPath` 0x00518730 searches over the regions' links (masks by flags, cost 0x00518F20)
  and gives waypoints; `LocalPath` 0x005194B0 walks tile by tile between them. Both take
  the walking machine 0x00523EA0's states 0-9. The port's stand-in A* took other tiles.
- The script of a map: 0x0047EC40 takes the map's file name, changes `.map`/`.edm` to
  `.txt` and loads `Script\<folder><name>` if it exists (game.lib or loose; without a file the
  chunk is used, the port's reading of the function's exception frame, not tested in s4ref). `<folder>` is empty, or from a chunk `$folder\$`;
  then nothing else of the chunk counts. Tutorial 1's file differs from its chunk: its
  `new_game` adds a pickaxe at (108, 82), the entity 416 the port had missed. Who adds what
  at a map's start must therefore be read from the file, not from chunk 0x10.
- `tools/s4ref.sh bpwatch OUT ADDRESS [HITS [DUMP]]` logs every call of a function in the
  original with its return address (the callers further up are stack scans and can be
  stale); DUMP saves
  the memory given by its first two arguments (a buffer and its size). Output stays
  outside the repository.

## Buildings' piles, house workers and the AI's start draw (m5.6, 2026-11-04)

- The roles' +0x18 make the piles of `buildingInfo.xml` (`pileNumber`; `<pile>`: `xOffset`,
  `yOffset`, `good`, `type`, `appearance`), empty, the building's place + offset. All of them:
  workup and animal ranch (both kind 2, 0x00444070), workshop 0x00442DB0, mine 0x00434FC0,
  barracks 0x0041D960, storage 0x0043A150, trade 0x0043C6F0 (good 0), small temple 0x00439590.
  Only the first: gather 0x004306A0, farm 0x0042FE10. Production 0x00436370: type 0 on
  the spiral's tiles from the flag, type 1 offset, others none. An `appearance` of 1 clears
  flag 0x100 (not production, gather, barracks).
- Pile kinds (0x0041B2D0): 0 output: update every 31 ticks (0x0041C1A0, 0x0041C1D0); 1 input
  and 4 trade: none; 3 the map's as before.
- Update start (0x00470C70): 2 for most; storage and trade 0xE; barracks, residence, big
  temple 0x1F; small temple 0x1F through 0x0042955A when no priest is free (0x0049B9B0).
- Settler role kind 4, house worker (types 14, 15 here): in state 0x11 the next update is
  random, 1-4 ticks (0x0044F3D0), one draw each.
- The last draw before tick 1 is an AI settlement's (0x0050CCE0 -> 0x00512650 ->
  0x00503540 attack module -> 0x005037D0, `(r >> 16 & 0x7F) + 0x200` a time). Tutorial 5: player
  2 with buildings and settlers draws, player 3 with nothing does not. No AI draws in
  ticks 1-300 there.
- A missing script function makes a stub return nil; `Goods.Amount(...) < 1` was the script
  error per tick. Without it the logic zone fell from a 14 ms to a 2.5 ms median.

## The worker call (m5.7, 2026-11-04)

- The buildings' update has the same head in the roles workup 0x00444350, simple 0x00438BF0,
  production 0x00436690, gather 0x004307F0, farm 0x0042FFC0, mine 0x004352E0, workshop 0x00443110
  and small temple 0x00439810. State 1 calls +0x78 (0x00429520): the tile of the flag must be
  in an eco sector, then 0x0049B9B0 gives the worker. With a worker: state 3 and no new
  update; the arrival registers the building again. Without: 0x1F ticks, and once more at
  the update's end (two lines in the trace).
- 0x0049B9B0: a free settler of the type (nearest to the building, flag 0x1000) gets event
  1 {building}. Else, when the sector has more carriers than `m_nKeepCarriers` + on their way: a
  type without a tool takes the nearest carrier, event 0x16 {type, building}; one with a tool
  takes the pile nearest the building and the carrier nearest that pile, event 0x17 {type, pile,
  building}. Each links the settler to the building.
- A building's list (0x0047A0E0, vtable +0x74; 0x0047A240, vtable +0x7C sends an event to all of it)
  holds its piles from their making and then the worker; the entity's +0x44 slot 0 is the
  settler's home (role +0x20).
- Carrier 0x00445FE0: 0x16 changes the type at once (0x004466C0), the new role takes the home and
  the settler sets itself event 1. 0x17 starts job 0xF0, `JOB_CARRIER_GET_GOOD_CHANGE_JOB_COME_TO_WORK`:
  to the pile, the tool, goal 0x27 does the same as 0x16.
- Event 1 on house and free workers (0x0044F720, 0x0044B0E0): 0x00458FE0 sets role +0x18, the door
  (+0x48), and +0x1C, where it stands (its call pops three arguments, the decompiler shows two); job
  = the type's first `<animList>` in SettlerValues.xml (0x0072E164), the CHECKIN job. Goal 0xA:
  the house worker goes to the door + the goal's offset, the free worker to the door; goal 0x18
  calls the building's +0x4C. At a list's end the state is 0x11 without an update (0x0044F6F0).
- +0x4C: workup, production, workshop, mine: the first worker sends event 8 {building} to the
  building's list (only with its flag 0x1000), flag 0x80000 on the settler and his place at the door
  (x = (dx - dy / 2) * 24, y = dy * 12). All: state 2 and 14 ticks, `productiondelay` + 1 times, then state 3.
  Without a delay 31 ticks (simple and farm go on in state 2, gather and the others in 3). A mine
  always has state 2.
- A pile's events: 0x0041A840 (+0x6C). Event 8 on an input pile (kind 1, role 0x005C3958) clears
  +0x50 and starts its update of 31 ticks (0x00419980), both +0x44 and 0x004199B0 register, so two lines;
  0x004199B0 is the one that asks for goods (0x0049C6E0). A pile in the end goes out of its update
  slot (0x0041A130).
- A slot freed by the delete at a tick's end (0x004763F0) lowers the next free slot, so ids come back
  32 ticks after the kill.
- SettlerValues.xml's blocks of the Vikings, Mayas, Dark tribe and Trojans name 8-14 settlers, the
  Romans 41: the others take the Romans' values (role, tool, lists) for the rest, as the
  carrier of player 2 in Tutorial 5 shows.
- Residence 0x00437690: state 3 makes one settler (`inhabitant`) on the first free tile of the door's
  spiral in its sector (0x00457F10), up to +0x1F0, the XML's `dummyValue` (10, ...), then
  state 2. Big temple 0x0041E8C0: a priest (type 45) when the door's tile is free, up to 10. A
  priest (kind 9) waits 1-16 ticks (0x004521E0, `Random & 0xF`).
- The reference's trace at times has `LogicUpdate(): id` where the port has the merged line `LogicUpdate()
  + RegisterForLogicUpdate()`: always the update after three one-tick waits. The next update comes at
  the same tick and the seed is equal; cause not known.


## The transports (m5.8, 2026-11-04)

- The sector update every 16 ticks (tick & 0xF == 0xF) runs over all sectors, in this order:
  transports 0x004A0920 → 0x0049CD00, specialists 0x004A0940 (not in yet), workers 0x004A0960 →
  0x0049C3F0.
- Requests: an input pile (kind 1) whose building's worker has come updates every 31 ticks
  (0x004199B0). With incoming (+0x47) + count < 8 it puts its building's id on the good's deque
  (0x0049C6E0; sector +0x18C, 0x2B MSVC `deque<ushort>` of 0x30 bytes). Outside a sector the
  pile stops without registering again.
- 0x0049CD00: ranks 1..0x2A; for each rank, the first good whose `TransportPriority` is that
  rank (sector +0x244). Coal (10) gets two rounds: the first only pops one request, the second
  clears the deque. A non-building entry in the deque ends the whole function.
- `TransportPriority` (group of static config ints, 0x004498C0 registers them, e.g. ROMAN_COAL = 6,
  ROMAN_IRONORE = 5). No file overrides them. Per tribe 0x004A5AE0 (Roman), 0x004A5C20,
  0x004A5D70, 0x004A5ED0; the Dark tribe has none.
- Distribution: `BUILDINGSUPPLYPRIORITY` from game.lib `Config\Transport.cfg`, lines `NAME[6]=
  Default, Roman, Viking, Maya, Dark, Trojan` (0x0048B3C0 registers them with zeros). The common
  part 0x00488B30 (mines' food, GRAIN_MILL, IRONBAR_VEHICLEHALL) reads the Default column, the
  tribe parts 0x004892A0, 0x00489970, 0x0048A290, 0x0048AAF0 column 1 + tribe. 0x004887F0
  gives a good's (building type, percent) pairs in building order. The type chosen is the one
  with the lowest (transports[type] * 256 + 128) / percent that has a requester with flag
  0x1000. The `[n]` form needed the config reader's arrays (`GetArrayInt`).
- Candidates (up to 100): all requesters without a distribution; else the chosen type's plus
  types 0x20/0x21 with flag 0x1000. Weight = (PileRoom(target) << 16) / distance, PileRoom
  (0x0041A760) = ((8 - count) * 2 - incoming) * 4000, or 0x10000 with the building's flag
  0x1000000; distance and source are each candidate's nearest listed pile of the good. The
  maximum with DeliveryPile != source and incoming + count < 8 gets Transport, and on success
  ++transports[type] (+0x22C's counters).
- 0x0049B780 Transport: the nearest carrier (type 1) to the source leaves the list and gets event
  0xA {type 0, data 0, source, target}. The source reserves (slot 2, delta -1); the target
  0x0041A950 (slot 1, delta +1, incoming + 1). 0x0041BAC0 adds a reservation and sets the
  carrier's slot (0→+0x20, 1→+0x2E target, 2→+0x14 source, 3→+0x30, 4→+0x32, 0x004465E0).
- Carrier job 0x98 `JOB_CARRIER_TRANSPORT_GOOD`: goals 0x12 to the source, 0x16 take, 0x13 to the
  target (job += the good carried), 0x15 put. The put 0x0041A420 adds to the sector stock; on an
  input pile (role vtable 0x005C3958, +8 0x00419A20) the building's 0x00420300 calls the role's +0x44.
  Afterwards 0x00445DF0 walks back to where the carrier came from, if that is in the same sector.
- Building role +0x38 the input pile of a good: workup 0x004446A0 (inputs +0x184, then the
  output +0x17E), production 0x00436D10 (+0x194, then +0x184), mine 0x00435560 (+0x18C, then
  +0x17E), workshop 0x00443770 (inputs only). +0x40 where to deliver: most roles the same
  (0x0041CEF0), the workshop an input with room (0x00443820). +0x44 goods arrived: the mine
  (0x00435540) schedules 0x10 ticks if it has no update; the others nothing.
- Animals flee from soldiers too: every settler role's Init enters its settler into the block
  lists (0x00526010, ~60 callers, the soldier's 0x0045B7D0 among them), which 0x0051CAE0 searches
  (`SEARCH_RAD` 10 in Animals.cfg). The port's soldiers were missing there, so at T5 tick 96 an
  animal next to one did not flee.
- Next in T5 (tick 254): a building in state 3 sends its worker event 5 and does not register
  again: the work itself.

## The buildings' work (m5.9, 2026-11-04)

- A work building's role update in state 3 depends on the house kind; each kind has its own
  vtable entry. In Tutorial 5:
  - farm (kind 8, 0x0042FFC0)
  - production (kind 4, 0x00436690)
  - mine (kind 7, 0x004352E0)
  - the forester (simple kind 1, type 2, 0x00438BF0; the other simple houses use other paths)
- Search callbacks (table 0x00629228, {func, flag, dx, dy}; a settler type's two searches are in
  0x0072E154, the second one's dx/dy at +0xD/+0xE; the third argument is always 0):
  - 2 `SEARCH_GRAIN_SEED_POS`: grass, slope <= 7 (0x00437B10), and blocking & 0x7F clear on
    the 7 spiral tiles.
  - 3 `SEARCH_GRAIN`: a ripe field, flag 0x2000000 and pooled. Its harvest object 0x00411B20 is
    not in the port yet.
  - 6 `SEARCH_TREE_SEED_POS`: the moving layer is empty. The extra rings come from
    {0,0,1,1,1,1,1,2}[Random() & 7], then CanPlace (0x0040E730), and the 7 near tiles are grass
    and not 0x1D.
  - 8 `SEARCH_TREE`: blocking & 0x24 clear and object flags & 0xF0 == 0x70. A pooled tree is
    first copied into a real CTree (0x00412C70).
  - 17 `SEARCH_WATER`
- Farm and forester:
  - If a search finds a place, the plant comes from PlantObjectType(kind, tribe, terrain)
    (0x0040EE20). The kind is SettlerValues.xml `<other>` (0x0072E14E): VINE 0, AGAVE 1,
    TREE 2, GRAIN 3, MUSHROOM 4, SUNFLOWER 5 (inferred), HIVE 6.
  - The place is reserved with Reserve (0x0040EB20, the footprint from objectInfo.xml), and
    the worker gets event 6 {0, plant, place}.
  - A harvest gives event 5 instead.
  - The forester also puts the worker at its door and enters it in the moving layer there
    first, with flags &= 0xFFFF7EFF.
  - The free worker's goal 0x19 plays the job, then places the plant at the position minus
    the search's offset.
  - A new CPlant (0x004119F0) and a new CTree register every 31 ticks. They grow one stage per
    update once their counter is past 0x1D (plants) or 0x27 (trees).
- Production (smiths):
  - Work needs outputs summed < 8 and every input pile non-empty.
  - CEcoSector::ChooseProduct (0x00436860) picks the good from the player's order queues
    (100 = endless). The weaponsmith uses a percentage mode instead, by default {50, 50, 0, 0}
    against the weapons made so far.
  - The worker then gets event 3 {0, job, 0}.
- Role +0x48 marks the piles a worker stands at:
  - farm 0x00430480: the output
  - production 0x00437310: the outputs, then the inputs
  - the others: the inputs
- Mine:
  - Init 0x004355F0 holds the per-type food order and resource nibble.
  - The update keeps a 15-entry hit history (0x00435EA0, average 0x00435EE0) and an empty
    counter.
  - With no charges, MineEat (0x004359E0) takes one food: +10 tries for the first food in the
    order, +2 for the others.
  - Each try (0x00435B30) picks spiral entry Random() & 0x3F. It hits when the resource
    matches and Random() & 3 is below the amount, and the amount then drops by 1.
  - A hit sends event 3; a miss reschedules after 14 ticks.
  - Roman mines put their worker inside at 0,0 on Enter.
- Paths:
  - The walk flags (0x00681E04) are 3 ground bits plus 5 wear bits.
  - A carrier's step (type 1, direction & 0x10 clear) adds wear (0x004019E0). At 10 the tile
    becomes a path (0x1C), at 15 a trodden path (0x1D).
  - FadePath (0x00401AD0) takes it back through 6 to grass.
  - The ground change goes through GfxEngine's CanChangeGround (0x18C07A40; the six
    neighbours against table 0x18C3119C, 16 s16 per type) and UpdateWorldPosition
    (0x18C06C10, which shades the tile and its neighbours).
  - Without the wear, tick 678 had a step time of 8 instead of 9.
- In the port, UpdateWorldPosition redraws the whole landscape: 10 frames of ~120 ms in the
  soldiers run. A partial redraw is open (todo, performance).

## Felling, the plant pool and the small temple (m5.10, 2026-11-05)

- A longer reference: `tests/autotest/ref-trace-t5-long.txt` (Tutorial 5 without input,
  300 s of trace) gives 4135 ticks (`.s4ref-out/t5-long-trace.txt`); the port's counterpart
  is `tests/autotest/m5-trace-t5-long.txt`. The first differences after m5.9 were the
  woodcutter at tick 949 (only the slot sizes in the update checksum: an entry 9 ticks
  ahead missing) and the small temple at tick 969.
- The CRCs of `CMapObjectMgr::LogicUpdate` tell which slot differs: the fourth one sums
  the 32 slot sizes (adler32), a size one too small in slot k changes `a` by 1 and `b`
  by 128 - 4k.
- Woodcutter (free worker, WORK list): GO_TO_TARGET, WORK_ON_ENTITY 0x1C (35 ticks, 12
  frames), then GO_VIRTUAL 0 and WORK_ON_ENTITY_VIRTUAL 0x1D three times,
  RESOURCE_GATHERING_VIRTUAL 0x1E (the trunk), back, PUT_GOOD 0x15.
  - StartGoal 0x1C/0x1D (0x0044AB80) checks that the fixed layer at the settler's
    place minus search 0's offset (0x0044B460) is still the target, sets +0x2D and waits
    frames - 1. Update steps min(left, frames) and waits the ticks just used; at the end
    the target's vtable +0x20 (one stroke) and the place's blocking bit 0x20 is cleared.
  - 0xD/0x1E: the target's +0x3C is the good (a tree: 0x16), then +0x24 (a tree's is
    +0x20 again); the good goes to role +0x2C for PUT_GOOD.
  - GO_VIRTUAL on the map (0x0044AB80 case 0) works in 255 units per tile, half a row per
    y, from role +0x24/+0x28 (+127.5, +255): steps = round(|d| / 255) per axis, 9 ticks
    each; the free worker's UpdateJob 0x0044AA70 adds the step per tick (its role +0x30,
    +0x34). The house worker's (24 px per tile) is the same shape.
- CTree (vtable 0x005C2E44): +0x20 0x004131A0 is the stroke (stage 3 clears the object
  flags, stage 4 is the fall: an update after frames - 1 ticks, 9 the stump: every 31
  ticks). LogicUpdate stage 4 -> 5 (sound 0x60 if visible, no update), 9 -> 10 after two
  updates (one frame), 10 fades a frame every two updates and then 0x0040EA10 ends it.
- 0x0040EA10 frees the footprint (0x0040ECA0, Reserve's opposite) and deletes the entity
  at once (0x004763F0: the slot is free for the next GetFreeSlot, the highest id drops).
  The deco destructor 0x0040D800 clears the fixed layer of an object of its own.
- 0x0040FC10: a grown tree or ripe plant deletes itself and places a pooled object of its
  type (PlaceObject with pooled = 1); ripe plants have a pool per type, one entity per
  frame of stage 3, like the trees.
- Harvest: SEARCH_GRAIN (0x004380E0) copies a ripe pooled field into a CPlant of its own
  (0x00411B20: stage 3, the pool's frame and frames, flag 0x2000000) with a new id. The
  farmer's list: GO_TO_TARGET, WORK_ON_ENTITY (CPlant +0x20 does nothing), RESOURCE_GATHERING
  0xD (+0x3C the plant's good, +0x24 0x00411FF0: stage + 1, flag 0x2000000 off, an update
  every 31 ticks until the withered field ends), GO_TO_DESTINATION_PILE 0x13 to the role's
  +0x38 pile, which for the farm (0x00425650) and the gather huts is their one pile (+0x17C).
- The temples: building type 0x2B is the small temple (define 43, `BUILDING_SMALLTEMPLE`),
  0x2C the big one; settler type 56 is the temple servant (a house worker). The small
  temple (vtable 0x005C4A10) Enter 0x004396B0 is the common "inside" Enter (event 8 to the
  linked entities, the servant at the door's place, wait 14 ticks); its update 0x00439810
  sends event 3 {0, first job, 0} when the wine pile (+0x17C, the type 1 pile) has goods.
  The big temple's Enter (0x0041CF90) does nothing.
- The smith's product (after m5.10): house worker PUT_GOOD 4 (0x0044F070) takes, for
  settler type 0xF (the tool and weapon smiths' worker), the good from the building role's
  +0x17C (the production's chosen good) before the role's +0x38 pile; the other house
  workers put down the goal's good (+0x0B, kept from the last goal that named one). Without
  it the weaponsmith put the iron bar from his GET_GOOD back on his input pile, the pile
  stayed full and did not ask for one at tick 3922 (T5 tick 3937's transport went to the
  toolsmith). With it all 4135 ticks of the long reference match.

## The animal ranch, ageing plants and the resource map (after m5.10, 2026-11-05)

- Reference `tests/autotest/ref-trace-t5-8k.txt` (Tutorial 5 without input, 600 s): 8361
  ticks; its first 4135 equal the 300 s reference line by line (the original is
  deterministic for the same input).
- Watching the RNG (`s4ref.sh rngwatch`) and the port's draws side by side (the caller of
  each `Random()`) finds a draw the port lacks: compare the counts per caller in the tick.
  `s4ref.sh bpwatch` on 0x00413A50 (the animal's step, arg = direction, [ecx+8] = id) and
  the same log in the port find a walk that went elsewhere without a trace line.
- HOUSE_KIND_ANIMALRANCH is kind 3 (0x00424AF0 makes CAnimalRanchRole, vtable 0x005C41C0):
  the workup's piles, Enter, InputPile and MarkInputs, its own Init 0x0041D0C0 and update
  0x0041D140. Init: one animal (+0x190), patch 0 = the building's first direction entry
  (0x00586090) + 1 + animals, the flag's tile ground |= 7 and blocking |= 2. State 3 with
  goods on every input: the pig ranch (type 12) with room on its output pile sends event 3
  {0, job 0, 0} to the worker and with a draw above 0x3AE1 adds an animal (up to 6); with
  6 it puts a pig onto its output pile itself (one animal less) and waits 31 ticks. The
  donkey ranch (type 13): event 3, then a draw below 0x4000 adds an animal up to 3, with 3
  a donkey (settler 0x3C) leaves at the flag when the tile is walkable and free.
- The ground pass 0x004B2DE0 uses its per-tile draw: below 0x11EB an object 0xC1-0xD0
  (0x0040FC80) leaves the fixed layer; below 0x1EB8 0x0040FCC0(tile, 0) ages a pooled
  ripe plant: a copy of its own (0x00411B20) that withers by 1 (0xA2, 0xD3) or 2 (0xD1,
  0xD2, 0xFF) stages (+0x24), or, when the pooled one's job is already the last (first job
  + 3 + those stages: 0x182, 0x1B6, 0x1BC, 0x1C1, 0x204), 0x004105E0 clears the tile.
  Object first jobs: 0xA2 0x17E, 0xD1 0x1B1, 0xD2 0x1B7, 0xD3 0x1BD, 0xFF 0x1FF.
- The AI resource map (0x007DB3A8, 0x2A bytes per block) is counted again by a sweep in
  the AI's update (0x0050AFC0 -> 0x0050E890): (blocks^2 + 47) / 48 blocks per tick from
  where it stopped, each 0x0050E390 (the object flags' amounts) and 0x0050E430 (the 3x3
  sums at +0x10). The animals' BlockFits (0x004187D0) reads the block's own tree count
  (+0x0E): without the sweep a deer chose another way (T5 tick 5404). PostAIEvent type 2
  (0x0050B0F0 -> 0x0050E9A0) updates a block when a tile's object flags change; T5 posts
  none.

## Tutorial 5 to 16811 ticks, and the first player input (2026-11-06)

- Without input Tutorial 5 is equal over the whole new reference
  (`tests/autotest/ref-trace-t5-17k.txt`, 1200 s of trace, 16812 ticks;
  port `m5-trace-t5-17k.txt`, ~35 min on the host): every line and seed of
  the 16811 common ticks. Nothing more to find there without input.
- Reference with input (`ref-trace-t5-tower.txt`, 4980 ticks): "Weiter!"
  five times, the small tower, its place. The order is network message 5025
  (0x13A1), sent at tick 598 (wParam the building type 0x2E, lParam
  x | y << 16, here (121, 219)) and processed at tick 601
  (`CNetInputProcessor::Process` 0x004B7BB0 -> 0x00427610(x, y, player,
  type, 1)): building 651 of type 46, eight GetFreeSlot calls (797-799),
  update in 16 ticks, PostAIEvent type 5. Port with the same clicks
  (`m5-trace-t5-tower.txt`): equal to tick 597 on the host and the
  PowerBook.
- The GUI's input after the tutorials' list: CStateTutorial calls
  `EnableEventInput(false)`, and nothing turns it on before the game.
  CStateGame +0x1F (1 from the constructor 0x004C4A71) tracks it:
  0x004C75F0 events 7/9 (a button down on the map) turn the GUI's input off,
  8/10 (up) on. So the first click of a tutorial never reaches the GUI, it
  only turns the input on; the first reference run lost its first "Weiter!"
  and placed nothing.
- The text window (0x0056D630): a click on line 0x6AF sends event 0x276,
  on 0x6B0 event 0x275; opening it (0x0056D530) sends 0x276 too. The
  receiver is the object 0x007B3F98 (vtable 0x005D7FBC, OnEvent 0x004BC040,
  registered in 0x004BBE30): 0x276/0x275 become the script's COMMAND
  (event 0x10) with 0x6AF/0x6B0 when a function waits for it. Tutorial 5's
  script answers the opening's COMMAND with Map.SetScreenPos (event 0x13 to
  CStateGame, 0x004CAA30), Tutorial.SetZoom 17 (event 0x12), ClearMarker
  and PressButton(0, 0x25E), PressButton(3, 0x21C) (SelectControl: the
  military build page).
- Build pages (0x0056DB80, dialog 3): controls 0x218-0x21C fill the page
  struct 0x00793FA8 (+4 0x1C, +8 page 0-4, then ten building types; some
  by the tribe 0x007D19B4) and send 0x1CC, 0x260 (closes the dialog in
  CGuiEventHandler +0x20), 0x192 and 0x1AC (the logic fills the counts).
  The logic's answer 0x25A opens the panel (0x00560D90): kind 0x1C, page
  0-4 -> dialogs 9, 0xB, 0xA, 0xC, 0xD. Page 0x21C (4, dialog 0xD): 0x18,
  0x2E (small tower), 0x2F, 0x2D, 0x30, 0x1B, 0x17, 0, 0, 0x1C (Vikings).

## The first building site (2026-11-06)

- New tower reference (`ref-trace-t5-tower.txt`, 600 s, 14688 ticks): after
  the tower icon 8 x Right and 6 x Up bring the script's world cursor
  (Tutorial.SetWorldCursor 128 191, a map tile; SetMarker 150 309 is a
  screen position, the arrow on the button) into view, the click at
  573 358 places the tower on it. A tower elsewhere is killed by the
  script in Script::Update (the first run's (121, 219)). Message 5025 for
  (128, 191) goes out at tick 629 and runs at 631: building 674.
- The network's delay (0x00579DE0): the engine sends its queue only on
  ticks with tick & 0x0066480C (= 1) clear, before that tick's
  Logic::Update, and the players run a batch the tick after. A message sent
  at tick s runs at the first even tick after s, plus one (598 -> 601,
  629 -> 631). Port: `NetRunTick` in InputProcessor.cpp.
- Placement 0x00427610(x, y, player, type, mode) (CBuildingMgr): -1 when
  (x-16) or (y-16) >= size-32; types 0x1F/0x20 via 0x00427DD0; mode > 1:
  mode -= 2 and the land must have no owner. Tribe -> class and allowed
  ground classes (bit class >> 4): Roman 0/10, Viking 2/0x20A, Maya 1/0x1A,
  Trojan 4/0x21A, dark tribe 0x00427E30; mines (0x004262C0: tribe 0's
  kind 7) 3/4. The center tile: blocking & 0x5F clear and the owner;
  CTiling +0x40 (0x00523020): no blocking & 0x5F under buildingPosLines.
  Each building tile: the owner; mines ground 0x11 or class 0x20 with the
  six neighbours' bit 0 clear (not for 0x20); others not ground 0x15, class
  0x30 needs the neighbours' blocking & 0x5F clear, and the class allowed.
  The mean height of digPosLines ((n/2 + sum) / n) goes to the levelling;
  cost 0 -> 0. Mode 1: a free levelling record (30 per player of 0x401
  bytes at +0x2ECD + player * 0x781E; none -> 0), the site 0x00424750(..,
  1); with cost != 1 the role's 0x0042B2A0 and the record: byte 0 = 1, per
  tile of the 31x31 the target height (0 where it is already right),
  blocking |= 0x10, role +0x17C += |height - target|. Returns a size class
  1-8 of the cost (40, 90, 150, 220, 300, 390, 490).
- Levelling 0x00426D90: grids H (+0x467DB) and S (+0x46BDB), index
  xi * 0x20 + yi over (x-15..x+15, y-15..y+15), visited y outer, x inner.
  S = 100 on the edge and on tiles with blocking & 0x49, another owner or
  ground class 0x30; a tile already being levelled (blocking & 0x10) sets
  100 on itself and its six neighbours (later cells of the loop overwrite
  their own S again). The dig area gets H = mean, S = 1. Pass over 1..29:
  a cell with S 1 becomes 100 and bounds the neighbours (-1,-1), (0,-1) to
  [h-5, h+7] and (+1,+1), (0,+1) to [h-7, h+5]; a neighbour that must
  change becomes S 1 if it was 0, and S 1/2/100 there fails (0). Then S 1
  goes back to 0 and the pass repeats while something changed; the cost is
  sum |ground - H| over the inner 29x29, at least 1.
- Site 0x00424750 with the last argument 1: role CBuildingSiteRole
  (vtable 0x005C50E0) instead of the building's, no TakeGround; for every
  building the per (player, type) list 0x00426100 (entity +0x28/+0x2A, head
  at +0x1C) and the count 0x00426250 (kind 0 sites +0xBC8, 1 finished
  +0xBCC); 0x004261D0 reads them (kind 2 both).
- Site Init 0x0042B170: info +7 builders, +3 boards, +2 stone, +4 gold
  (each with a delivered counter after it), frames of job 0x35 of file
  tribe + 0x14, total = material * 200, scale 0x1FFFE / total; flags
  & ~0x2000000 | 0x1001000; 0x0042CEE0; update in 16; PostAIEvent 5.
  0x0042CEE0: per buildingPosLines tile ground 0x1C where GfxEngine
  allows (0x00401C90: TerrainFlags 0x10 blocks for the tiling, else
  unblock and walk flags (w & 0xFA) | 2), fixed layer 0, blocking |= 8;
  per direction (spiral entry's byte +3) the farthest tile (ring, later
  ones win ties) gets a pooled pole, object 0x7B (0x0040E8D0 = PlaceObject
  + Reserve); the pole pool has one entity, so GetFreeSlot shows 797 and
  798 five times, then the boards (flag + (1, 0), good 7) and stone
  (flag - (1, 0), good 0x20; gold at the flag, good 0xE) piles of kind 5
  take 798 and 799, each linked to the building (0x0041A400 = building
  vtable +0x74). State 2, or 4 for a mine; types 0x31/0x50 state 6.
- Site update 0x0042B3C0 every 15 ticks: in states 2/3 0x0042BD90 calls one
  digger per update from the flag's sector (0x0049B8F0: the nearest free
  digger, event 1 with the building) while called < role +0x184 (cost / 32
  + 1, at most 8) and cost / called > 9, unless the sector's +0x18 keeps
  them (0 from the constructor) and +0x1B9 is clear; state 3 once cost /
  called < 25, which adds 0x0042BFD0. Cost 0 -> 0x0042CA90 (state 4, the
  record free).
- The worker roles' vtables were swapped in the port's comments: by the
  RTTI ranges CDiggerRole is vtable 0x005C6BBC (constructor 0x004475C0),
  CBuilderRole 0x005C6720 (0x00444A60).
- Digger (0x00447980 event 1): to the site's place (0x00458FE0) with job
  list 0x44: walk there, then goal 0x18 (the site's +0x4C Enter, 0x0042C3A0
  returns 1; job list 0xA1: walk to the tile, dig). The update (0x004477A0)
  reads the list node's +0x10, i.e. the goal's frames (+0x08; the node is
  {next, prev, goal}). The site's own tile is walkable: CBuilding's
  constructor (0x0041EBB0) does not write the moving layer, the roles'
  common Init (0x0042A160) does, the site's does not. Goal 0x10 (0x004477F0): the target height of its tile from
  the site's record (role +0x2C), then 0x00447D70 one step: the height
  -1/+1 (UpdateWorldPosition, site cost +0x188 - 1, ground 0x1C where
  allowed via 0x00401C90) unless a neighbour (x-1, y-1)/(x, y-1) is h+7
  (lowering; h-5 raising) or (x, y+1)/(x+1, y+1) h+5 (h-7). Done or
  blocked: the record's entry 0 (done), blocking & ~0x30, then 0x00447AB0
  draws two randoms (xi, yi = rand * 31 >> 16) and walks the record 13
  tiles on per try (row + 1 past the end) for a tile not at its height,
  without blocking 0x20 and allowed; it marks it 0x20 and goes on to the
  next goal (walk there). After 0x3C1 tries: the last digger
  (+0x18D == 1) ends the levelling (0x0042CA90), and gives up (+0x40,
  0x00447A60: the site's 0x0042C3B0 counts the digger off).
- Site material 0x0042BFD0 (state 3 on): per material pile (vtable +0x28 =
  +0x45 count, + +0x47 incoming) below the still needed (+0x193 - +0x194
  ...) and 8: RequestGood(building, good) to the flag's sector; the site's
  +0x38 (0x0042C8A0) gives the transports the pile by good. The carriers
  come with event 10 at the sector's next transport round (tick 687).
- Port: Tutorial 5 with the tower equal to tick 1202 (lines and seeds; host,
  and the PowerBook over the test's 1200 ticks):
  the site, both diggers' whole levelling, the material transports. At
  1203 the levelling is done and the builders start (0x0042CA90's
  0x0042AC60/0x0042CEA0, state 4), not reconstructed yet.

## The build menu and placing a building (2026-11-06)

- Page buttons (dialog 3, callback 0x0056DB80): 0x218-0x21C are pages 0, 2,
  1, 3, 4. A click on a page that is not open sends 0x1CC, 0x260, the GUI
  sound 2, fills the page struct 0x00793FA8 (+4 kind 0x1C, +8 the page
  byte, +0xC ten buttons of 0x10 bytes: type, finished, sites, three costs)
  with the page's types, then 0x192 and 0x1AC (lParam the struct). Types:
  page 0 3 2 4 1 0x28 0x29 0x2A 0xE; page 1 0xB 0xC 9 10 8 6 7 5 and per
  tribe 0x23/- (Romans), 0x26/0x27 (Vikings), 0x24/0x25 (Mayas),
  0x52/0x51 (Trojans); page 2 0xF 0x14 0x11 0x10 0x12 0x13 0x15 0x16
  (+0x19 Vikings); page 3 0x22 0x21 0xD 0x20 0x1F 0x1E 0x2B 0x2C; page 4
  0x18 0x2E 0x2F 0x2D 0x30 0x1B 0x17 (+0x1C not for Vikings).
- The input state machine (0x004A99F0: transitions from, to, event,
  handler; handlers in the table 0x004AA680, slot = handler * 4) takes
  0x1AC in states 0 and 4 (handler 0x10, 0x004AB2F0): 0x00426710 fills the
  numbers (BuildingCount kind 1 finished, kind 0 sites; costs from the
  building info +3, +2, +4; types 0x1F/0x20 as 0x3A/0x34) and sends 0x25A
  (0x25C for a refresh). The GUI manager's 0x00560D90 closes the open
  build dialog (+0x1C) and opens the page's: 9, 0xB, 0xA, 0xC, 0xD.
- The build dialogs' callbacks (9 0x00554B10, 0xB 0x00555F30, 0xA
  0x00557E30, 0xC 0x0055A680, 0xD 0x00559330) share one pattern: event 3
  on a building's button sends 0x1B5 with the type when pressed (bit 16),
  else 0x191; event 7 0x1E6 (value 0x10001) or 0x1B6 with the type. The
  control -> type tables come from their jump tables, the count and "+n"
  labels from their label functions (tables in Gui/GameGui.cpp).
- Placing: 0x1B5 -> handler 4 (0x004AB330): selection cleared, markers
  cleared, state 4, type kept (+0x10), icon layer on, cursor 3. In state 4
  the map click 0x1DD -> handler 5 (0x004ABBA0): 0x00427610(x, y, local,
  type, 0) > 0 sends network message 5025 (wParam type, lParam y << 16 |
  x), then 0x004AF340 and the state machine's 0x191 (handler 1 again):
  state 0, cursor 0, events 0x260 and 0x259 (the GUI manager resets the
  build dialog's radio group: 9 0x177, 0xA 0x1EC, 0xB 0x1B3, 0xC 0x221,
  0xD 0x1F9). A right click (0x1E0) in state 4 is handler 1.
- The script's receiver 0x004BC040: 0x1AC sets the global gActiveMenu to
  0xD60 + page (0x0047DCD0); 0x192 and 0x25A send COMMAND 0; 0x1B5 sends
  DRAG_BUILDING with the type.
- Tutorial 5 opens page 4 itself (Tutorial.PressButton 3 0x21C at the
  start); the click 130 285 is the small tower (0x1F9).
- Markers: see "The placement markers and the building under the pointer".
- Port result: Tutorial 5 with the real clicks sends 5025 for (128, 191)
  at tick 629 and is equal to the reference over all 1200 ticks (host).
  On the PowerBook the order goes out at tick 655: the logic runs there in
  bursts of ~20 ticks per frame, and a click counts at the frame that
  handles it. The site is placed and levelled the same way.
- Open: s4ref's page 4 shows 0 for all counts at that point, the port the
  map's buildings (1 for 0x2E, 0x2F, 0x30): when the original counts the
  map's buildings is not known.

## The placement markers and the building under the pointer (2026-11-06)

- The markers (0x00681CEC): per map row a list of (x, icon) sorted by x; a
  new entry goes before the older ones of its x and the look-up
  (0x00402F30) finds the newest, so a byte per tile behaves the same (the
  port's way). Icon 10 + size class - 1 (the levelling's size class of
  0x00427610 mode 0), mines (0x004262C0) 0x4A; the tile under the pointer
  0x12 + size class - 1, mines 0x4B. The icons are Gfx file 7's images
  0-95 (0x005873B0, PutAccessoryIcon; the engine keeps one palette, the
  last one put).
- 0x004AF680, from CInputProcessor's update 0x004AAA80 once per logic tick,
  keeps its step in the state itself (+0x50: 4, 5, 6 are all placement;
  the port keeps 4 and a separate step): 4 starts 0x004AFB20 (the screen's
  tiles from GetClosestMapPoint (1, 1) and (w - 2, h - 2), clamped to 4 ..
  size - 5); 5 runs its passes, 0-3 the screen's rows 0, 2, 1, 3 of every
  4, then 4-19 the whole map every 16th row, a new marker only where none
  is (21 ticks in all); 6 runs 0x004AFE90 every 6 ticks: two of the
  screen's rows, markers set or cleared. 16x16 blocks the player owns no
  tile of (0x00832828) are skipped, and the first tile of the next block
  with them (x = (x + 16) & ~15, then x + 1).
- 0x004AF740 every tick: when the pointer's tile changes, the old tile gets
  its marker back (+0x1C), the new tile and its six neighbours (0x005F7F68:
  (1,0) (1,1) (0,1) (-1,0) (-1,-1) (0,-1)) are checked again (0 where not
  possible); a marker there becomes the highlighted one and the building
  (0x00586370 parts 1, the local player's tribe; types 0x1F/0x20 by
  0x00427DD0) goes to SetGfxObject (0x00794C20: enable, x, y, picture
  info, +0x2DC visible); no marker: visible 0.
- GfxEngine (FUN_18C11BB0): after the objects the SetGfxObject object
  through the building drawer at GetScreenOffsetsByMapIndices, light 0xFF
  (unless engine flags +0x740/+0x768 of 0x18C664F4); after the particles
  the icon layer when on (EnableIconLayer, callbacks of SetIconCallbacks):
  rows scrollY - 7 .. scrollY + 16 + rows on screen, the objects' columns,
  per row the row callback, per tile the icon (0xFF ends the row), drawn
  by 0x18C22550 at the tile's point minus fistp(height * triangle * 1.65 *
  0.03125).
- 0x004AB330 clears the markers and turns the layer on; 0x004AF420 turns it
  off, clears them and hides the object.
- Port result: Tutorial 5 with the tower chosen, pointer at (573, 358) and
  (470, 300): host and PowerBook show the same markers, the highlighted one
  and the tower as s4ref; the trace stays equal over 1200 ticks (host).
  Not in s4ref's picture yet: the border stones and the script's red arrow
  (Tutorial.SetMarker).

## The construction: builders, the site's states 4/5, the finished building (2026-11-06)

- Why the trace parted at 1203: both diggers stand idle on the site (state
  0x11) after the levelling; the site's state 4 (0x0042B3C0) marks every
  tile of the info's +0x2F4 lines (the port's blockLines) walk flags |= 7,
  blocking |= 2, so at 1203 the idle diggers step off (a 12-tick step, no
  random draw) instead of waiting 1-4 ticks.
- State 4: per marked tile 0x00402970 (free: no entity on the tile and none
  of the near spiral's entries 1-6 holds an entity id 1-6 (unsigned
  id - 1 <= 5)); a military building also its door tile. Anyone there: the
  next update again. Else: the door tile blocked in the tiling (vtable +0xC),
  state 5, the building into the moving layer at its tile, TakeGround
  (0x0041F570), the fixed layer there 0. The water lines (info +6, +0x334)
  and the tiling layer-1 bit 0x10 at info +0x2A/+0x2B for types 0x3A-0x3F,
  0x4C, 0x4D only with water: not in the port.
- State 5: 0x0042BE60 calls one builder (settler type 3, 0x0049B8F0) per
  update while a material pile has a good no carrier promised (0x0042C740:
  +0x45 > +0x46), the sector's free builders > its +0x1A (or +0x1BA) and
  +0x191 (called) < +0x190 (the info's +7); then the material requests;
  work +0x19C >= total +0x1A0 (material * 200): 0x0042BC70 (the building
  tiles' fixed layer cleared except piles, kind 0x10) and 0x0042C200.
- The role's constructor 0x0042A800: +0x180 (levelling slot) = -1 and
  +0x1C0 = 1: the goods used. 0x0042BB50 adds a builder's frames to +0x19C
  and, when +0x1C0 * 200 <= +0x19C, takes one good from the first pile
  (boards, stone, gold) with +0x46 < +0x45, +++0x1C0 and the pile's used
  counter (+0x194/+0x196/+0x198). So goods go at 200, 400, ...; with 0 the
  port ran out 200 work early (T5 tick 1572).
- Builder places: info +0x08 + i * 3 = XML <builderInfo> xOffset, yOffset,
  dir (0x00421300). 0x0042BF30 takes place +0x191 - 1 (the builder's
  number) and the building's tile.
- CBuilderRole (vtable 0x005C6720; +0x2C direction, +0x2D working): event
  1 (0x00444F70): the building with flag 0x1000 and a home: place, job
  list 0x95, else Abort. StartGoal 0x00444DB0: 7 walk; 0x10 the home's
  Enter, action 10, wait the goal's step ticks, the place's direction,
  working; 0x11 wait 1. Update 0x00444D10: 6 walk; 0x10 wait the goal's
  frames, then with material the site's 0x0042BB50(frames), else Abort.
  NextGoal wraps to the list's first goal. Abort 0x00444EB0: the site's
  0x0042C3B0 (--+0x191), the common 0x00459470; a working builder then
  walks (flag 0x2000) to the farthest free tile of ring 3 (+0x78,
  0x00459630: same sector, blocking & 0x77 clear), else stands (0x11).
- The common 0x00459470: slots 1-4 (0x00459790), the home's role +0x50
  (empty for a site) and the home's +0x40 (0x00420360: out of the links,
  the entity's +0x44(0, 0)), home 0, the walk target's blocking 0x20
  cleared; a settler without a class off its player's land flees
  (0x00449C20), else (flag 0x40 clear) it goes back into its sector's list
  (0x0049A730); the type's default list. Port: `LeaveWork` for digger and
  builder; the other roles keep the old stand-in.
- 0x0042C200 ("Building nr %u ready", game trace): the holds back
  (0x0042CDE0, 0x0042CE10, 0x0042CEA0, 0x0042CE40; nothing sets them yet),
  each material pile out of the links and 0x0041B5E0; event 9 to the links
  (the builders), 0x0047A160 (each +0x44(0, 0), list cleared), flags
  & ~0x1000000 | 0x2000000, 0x0041F3D0: counts site -1 / finished +1,
  statistics, AI event 6, the role of the type (0x00424AF0(type, tribe, 0);
  the old one deleted), its Init, flags |= 0x10000; type 0x22 message 0x1FD.
- A pile's +0x44 (0x0041A980) slot 0: Link sets +0x52 and flag 0x20; cleared,
  0x0041A790 (events 9 to its carriers, +0x46/+0x47 to 0) and the role's
  +0x3C: CBuildingSitePileRole (vtable 0x005C3830) 0x0041BFE0 makes it kind
  3 (0x004194D0), whose Init removes an empty pile (0x0041B5E0). So each
  site pile is killed twice; Kill (0x00476070) traces before its
  killed check, both lines show.
- Port: Tutorial 5 with the tower equal to tick 1652 (host): the diggers
  leave, builders 584, 586, 581 at 1235/1248/1265, the tower done at 1637.
  At 1653 the military role's update (0x00432C00: 0x004332C0, 0x004338D0)
  calls its soldier (572, event 1 at 1654): not in yet.

## The tower's soldier (2026-11-06)

- The military role's counters (+0x17C-+0x181, bytes): soldiers in (top, ground), called
  (top, ground), wanted (top, ground). Info +0xDD / +0xDE are the counts of ground and top
  places, +0xDF the first top place (-1 none), counted after the places are read
  (0x00421C4E). 0x00433180 (class, test): room when wanted < places and in + called <
  places; without test wanted and called go up. The map's soldiers (0x00426C20) go through it
  as well, then Link and Enter; Enter (0x00432790) counts the soldier in and no longer called
  (class from 0x0072E0B4 by type).
- Update 0x00432C00 every 15 ticks: a damaged building draws once for its damage state
  (0x00432AE0; hit points vtable +0x28 below info +0x1F4, not ported), then 0x004332C0 sends
  a soldier out when more are in than wanted (not with an enemy within 10 tiles,
  0x0051CDB0; port: a logged stand-in), then 0x004338D0 calls: a ground soldier when called +
  in < wanted, or when everything is 0 (then wanted ground = 1); a top one the same way
  (with nothing at all and no ground soldier called: wanted top = 1). Message 0x99D to the
  local player when none is in or called.
- The call: first the building's soldier of the class at its door (0x00455B50, reads the
  building's +0x10, not identified; port 0), then 0x004558E0 for types 0x1F, 0x1E, 0x1D
  (bowmen 0x22-0x20) within 20, then 40, then 80 tiles: the settler manager's list of the
  player and type (0x0072C450 +0x1C, (player * 0x43 + type) * 4; linked through the
  entities' +0x28/+0x2A, which the soldiers do not use for a sector; 0x00455740 lists every
  settler with a class at AddSettler and ChangeType, flag 0x40000000), free ones (flag
  0x2000) in the ground sector of the building's flag (0x00681DFC is the tiling's layer 0),
  the nearest by HexDistance from the building's place, strictly below the radius, the first
  in the list on equal distance (the list is newest first). It clears 0x2000, Links the soldier
  (building vtable +0x74 = 0x0047A0E0) and sends event 1 (data building).
- The soldier (0x0045C600 event 1, 0x0045CCD0): target the building's +0x48 (the door) in walk
  mode 0x200000 (behavior mode 4), then its type's second default list (index 0x42 + type:
  goal 10 stand, goal 0x18 in; SettlerValues' first animList), flags 0x2200 cleared. Arrived,
  NextGoal steps to goal 0x18; StartGoal 0x18 unregisters, leaves the block list and the
  moving layer, flag 0x8000, and the home's role vtable +0x4C (Enter). Tutorial 5: soldier 572
  called at 1653, in at 1750 (s4ref bpwatch on 0x00432790: from 0x0045C3EB).
- The door tile: the site blocks it (tiling +0x0C) when it takes the ground; the military
  role's Init unblocks it (tiling +0x14 at position + info +0x28/+0x29; the port had taken
  that call for the sight). Without it the walk to the door fails at once (GoalCheck: the
  target's sector 0).
- The first own soldier in (0x00432430): flag up, the door settler killed (0x00433DA0) and
  made anew after the territory (0x00433CF0), the AI's event 10 and the GUI's 0x2BD.
- Tutorial 5 with the tower: line-equal to 1851, seed-equal to 3132 (host); 1850 ticks
  line-equal on the PowerBook (script order). Tutorial 1's three flag differences at tick 967
  are gone (the list flag 0x40000000). Next at 1852:
  the stonecutter (building 434, type 4) finds stones in the new land (new entity 823,
  event 5 to its worker 619).

## The stonecutter and the stones (2026-11-06)

- The search SEARCH_STONE (15, table 0x00629228 entry {0x00437E10, 1, 2, 2}): a tile counts
  when its blocking has no bit 2, its object flags' high nibble is 0x60 and its fixed entity
  is a pooled stone (+0x44). The find is a stone of its own: a new slot and the copy
  constructor 0x00412760 (IDecoObject at the tile, not pooled, same type and size +0x21, job
  from the type), so the strokes do not touch the pool's shared entity.
- Gathering takes it through the vtable (0x00412A10): the size goes down by one; while it is
  above 0 the tile's flags keep their high nibble with the new size and 0x0040FC10 deletes
  the own entity and places the tile again in the pool of the smaller size; at 0 the stone
  is removed (0x0040EA10: the footprint unblocked, the entity deleted). The good is 0x20
  (0x00412AB0). The destructor (0x004127E0) clears an own stone's object flags.
- The pool: the stones of the map's types 0x7C-0x88 (CLandscapeObjectMgr +0x1358 + type *
  4, max 0xC, count +0x1546) are type 0x29's pool (+0x20 + 0x29 * 0x84: max, cycle, count,
  then ids[size - 1] from +0x1548): one table. The port had two, so a stone cut from size 2
  to 1 made a new pooled entity (slot 823 taken, the next search got 825 instead of 823,
  Tutorial 5 tick 2156). The map loader places every object with stage 0; for type 0x29
  itself that index is ids[-1], the pool's header (not reproduced: the maps place stones as
  0x7C-0x88).
- A stone gone (Tutorial 5 tick 2520): the tiling's unblock posts the AI events 12-15 between
  the worker's "LogicUpdate()" and "RegisterForLogicUpdate()" lines. The port has no AI
  events yet, so it writes the merged line; `tools/compare_ticks.py` counts such a pair as
  equal (not with `--strict`).
- Tutorial 5 with the tower through the GUI: line-equal and seed-equal for all 7400 ticks of
  the run (host; reference 7438).

## The long tower run and the next mission (2026-11-06)

- Reference `.s4ref-out/t5-tower-long-trace.txt` (1500 s of trace, 21037 ticks; s4ref's trace
  keeps the whole run, the 7438 of the first tower reference were its 600 s). The same
  clicks put the order one tick later than in the first reference (sent 630, run 633 instead
  of 629/631): clicks under Proton are wall-clock, so every new reference needs its order
  ticks read off (`SendNetMessage`/`CNetInputProcessor::Process` lines) before the port
  script's ticks are set.
- Port (`m5-trace-t5-tower-21k.txt`, host): all 21000 ticks line- and seed-equal. A torn
  read in the reference (tick 2517, an EcoSector line with `seed 0x000001f3, counter 16`
  between lines of the real seed) is the only line shown.
- The tutorial after the tower: "Jetzt hat Ihr Steinmetz Zugang zu den Felsen ..." and
  "Weiter!"; it waits there. After "Weiter!" the camera goes to the big tower, and
  the mission is to select it ("Markieren Sie den Turm!") and demolish it with the bomb
  in its window ("Reissen Sie den großen Turm im Bild ab!"); the bomb asks "Wollen Sie
  dieses Gebäude wirklich abreißen?" (thumb up / thumb down) before the order goes out.
- Demolish reference (`ref-trace-t5-demolish.txt`, `.s4ref-out/t5-demolish-trace.txt`, 13995
  ticks): the thumb up sends message 5002 with the building's id (0x1AB = 427, the big tower)
  and lparam 0; sent at 5049, run at 5051. Run: Kill of the door settler 428, AI event 21 for
  each soldier (429-433, data building 427), the tiling's events 12 for the building's tiles.
  The tower disappears at once; its soldiers stay on the ground beside a stone pile. Next
  text: "Sie können auch mit Pionieren neues Land einnehmen." (pioneers).

## The demolish (2026-11-07)

- Message 5002 (0x138A, 0x004B7BB0): wparam the building's id; 0x004B7A90 takes it only as
  a building (kind 8) of the sending player that is not removed (flag 0x4000000); then
  0x0041FA60.
- 0x0041FA60: the moving layer at the building's place cleared (when it holds a building),
  the role's vtable +0x64 (settlers out), 0x0041FE40 (ground free), the role's +0x60
  (material), a dust effect (the GUI's +0x24 vtable +0x10: 0x3E/3 for an area below 0x5A,
  else 0x3C/2; not ported), for tribes other than 3 the eco sector's needs of the building
  (0x0049C8A0, "CleanUpBuildingNeed"; nothing in Tutorial 5), Kill, the role's +0x2C.
- Military +0x64 (0x00433000): the inhabitant (+0x184, 0x00432710), the door settler killed
  (0x00433DA0), then every soldier place (+0x1AC) through 0x004335C0: the place cleared, top
  or ground count down, the events cleared (+0x68), its logic update off (0x00470CA0), flags
  low nibble = class | 0x30000, a new role of its type (0x00455E70) through ReplaceRole, onto
  the free tile nearest the door (0x00455660: the first 1000 spiral entries, no moving
  entity and a ground sector; SetJob with the type's job list), the block list again
  (0x00526010), flags &~0x8000 | 0x2100, AI event 0x15.
- 0x0041FE40: the buildingLines' tiles get walk flags (w & 2) | 0x52 (low bits 2), blocking &=
  0xC5; a pile with goods keeps walk 7 and blocking 2; the tiling's +0x14 (unblock). The
  repealing and block lines stay. The water lines (info +6) are a second part (not ported).
- +0x60 (0x00429800, most roles): boards (info +3) / 2 as good 7, stone (+2) / 2 as 0x20,
  gold (+4) / 2 as 0xE, up to 8 per pile (0x0041B6F0). Military +0x2C (0x00432FD0): the
  territory again (0x00401E30) at the building's place.
- The building's Kill hook (vtable +0x10, 0x0041F2B0): event 9 (data id, +0x25) to the
  entities that belong to it, all unlinked, its logic update off, out of the manager
  (0x00424A40: the GUI's cursor per type +0x2320, the player's list 0x00426150, the counts by
  the role's +0x70 kind, the statistic), AI event 4. A soldier entering a tower no longer
  belongs to it (Enter's 0x0042A660 = 0x0047A140), so the soldiers get no event 9.
- The settler's Kill hook (vtable +0x10, 0x004539D0): off the moving layer at once (vtable
  +0x38 = 0x004729B0 when flag 0x8000 is clear), the logic update off, the role's +0x40, a
  death sound for soldiers (and role kind 0x12) on screen that draws from the generator,
  then 0x00455570 (soldier list or the sector's lists and counts). The port had no settler
  hook: the killed door settler kept the door tile, so the first soldier went one tile
  further.
- Tutorial 5 (`ref-trace-t5-demolish.txt`, order at 5049/5051): host equal for all 13990
  ticks (`net 5002 0x1ab 0`), PowerBook 5600 ticks equal
  (`m5-trace-t5-demolish-net.txt`). The tutorial waits for the tower with
  `Buildings.Amount(player, type, which)` (0x00482F80, 0x004261D0: the counts +0xBC8, which 0
  sites, 1 finished, 2 both), which the port lacked: its text stayed at the tower's.

## The building window and the demolish through the GUI (2026-11-07)

- A click selects a building as well: 0x004AED70's second spiral loop takes an own entity of
  the moving layer with flags 0x6000 or kind 8 (a settler only on the first two tiles), or
  where the moving layer is empty an own building (kind 8) of the fixed layer. 0x004AC6D0
  sets flag 0x200, calls the role's +0x30 (0x0041CED0, empty, for the military) and the GUI
  update 0x004B0320: event 0x260, then for a building the role's +0x58(building, 0).
- Military +0x58 (0x00434300): the data 0x00794250 cleared (0x004A95A0), kind 4, type,
  tribe, the role's +0x1D, flag 0x1000, the player's sites and finished buildings of the
  type (0x004261D0), the top and ground soldier lists (per entry settler type and health %
  from the settler's +0x21 and the values table +2; 0xFE wanted, 0xFF called), then 0x25A
  (0x25C refresh) to the GUI manager.
- The GUI manager (0x0055F860): 0x25A closes the object dialog (+0x1C), then 0x00560D90 by
  kind: 4 runs 0x00560960 (0x1CC, 0x260, the main panel's radio 0x25E reset, +0x1C and the
  tab dialog +0x28 closed) and opens dialog 0x10 with 0x00529560; 10 opens 0x2B with
  0x0052F840. 0x25B (0x00560940) selects the main panel's 0x25E (the build tab), whose
  callback (0x00563590) opens dialog 3 again when +0x28 is not 3. 0x25C refills by kind
  (0x005618F0, 4: 0x00528AC0).
- Dialog 0x10 (0x00528AC0 fill, 0x00529560 callback): picture 0x3D0 (0x005706B0 per tribe and
  type), name 0x3CD (0x00571A90: 0x2E 0x442, 0x2F 0x43E, 0x30 0x3AE), finished 0x3CE "%u",
  sites 0x3CF "+%u" (shown when > 0), work button 0x3CC (shown with +0x0B, pressed when not
  working), per soldier a picture button (0x3E9-0x3F2 top, 0x3F3-0x3FC ground) and a bar
  (0x3D3-0x3DC, 0x3DD-0x3E6); soldier pictures and tooltips 0x005FA000 (per tribe 10 kinds of
  0x14 bytes). Clicks: 0x3CA next building of the type (0x198, handler 0xC 0x004AAF40), 0x3CB
  the bomb (0x194, handler 8 0x004ABCA0), 0x3CC work (0x196, handler 0xA: net 0x138B), 999,
  1000 and the soldiers (0x1BB, 0x1BC).
- The bomb: 0x0041F960 asks the role's +0x28 (military 0x00432F80: no enemies within 10
  tiles, 0x00433290/0x0051CDB0, else message 0x9F7), fills 0x007940E0 (kind 10, +8 = 1 for
  the player's last occupied military building, 0x00428250 with the types of 0x005C4890) and
  sends 0x25A. Dialog 0x2B: text 0x706 (string 0x7B3, or 0x9F6 for the last one), title 0x704
  (0x58D); thumb up 0x707 sends 0x195 wParam 1, thumb down 0x708 wParam 0. Handler 9
  (0x004ABCC0): yes is network message 0x138A with the first selected id, then 0x004AF560
  (0x004AF420 with the role's +0x58 again, the selection cleared, 0x25B) and 0x191; no runs
  0x004B0320.
- GuiEngine2: SetSliderPosition (0x188031E0, +0x1E 0-100); the bar (type 10) in
  0x188040E0: filled from the bottom, 16 shades per part (0x188072D0 at Init: empty from
  RGB 150/4/12, full from 10/150/3, 8 % lighter per step across the columns), a frame
  50/41/45 left and top, 199/178/111 right and bottom.
- Tutorial 5 after the tower: `Buildings.CheckBuildingInhabitants` (0x00483560: every
  building of the type has its role's +0x1D), `Buildings.IsSelected(type)` (0x00483440),
  `Buildings.ExistsBuildingInArea(player, type, x, y, r [, which])` (0x00483070: hex
  distance, which 1 on the map, 0 not, 2 all), `Tutorial.ClearMarker` (event 0x26E) and
  `Tutorial.DeleteWorldCursor` (0x004BC8C0).
- The GUI layers: GuiEngine2 never destroys a dialog's surface (OpenDialog 0x188039F0 only
  calls CreateGuiSurface, CloseDialog 0x18807860 only hides it). GfxEngine's
  CreateGuiSurface(layer) (0x18C080B0) with separate surfaces (render configuration +2,
  0x18C38FCA) refuses a used layer (-1); without them it only moves the layer
  (SetGuiSurfacePosition) and DestroyGuiSurface only hides. S4_Main sets +2 only without a
  running game (0x004EC2D4: 0x00A32A04 == 0). Not settled: where the game's layer surfaces
  come from then. On layer 2 the build menu (dialog 9, 210x350 at y 250) is followed by the
  military window (dialog 0x10, 210x390 at y 210), which s4ref shows whole at its own place.
  Port: a used layer of the same size is moved, of another size made new (the old surface
  was drawn past its end and overwrote the Lua state).

## The pioneers (2026-11-07)

- The specialists' request (network message 5039 = 0x13AF: wParam the sector << 16 | type,
  lParam the change) goes to 0x004B7B40 (the sector of the number for the player) and
  0x0049BF00 (sector +0x2A4, one signed byte per type in the order 0x30, 0x31, 0x2F, 0x2E,
  0x32). The sector's update 0x0049BF80 (between the transports and the workers) turns a
  free carrier (the head of the carrier list, while more than the kept carriers are free)
  into the type: the nearest tool pile is reserved, the local player's new specialist joins
  the selection when it is empty or holds only carriers on the way to the same type
  (0x004AF1B0, the carrier role's +0x70), event 0x15 {type, pile, 0} (0x14 {type} without a
  tool), the script's event 0x12, the request -1.
- CPioneerRole (role kind 11, vtable 0x005C7CB0): the order (event 0x11 type 0xD) clears the
  old mark, takes the place as the search's centre (role +0x30/+0x34; with order flag 4 the
  old centre stays and the list is 0xC1 instead of 0xC0), destination = the place, and the
  job list 0xC0: walk there, then goal 0xD searches. 0x00451990 looks at 0x20 entries of the
  spiral from +0x3C around the settler, the tiles of the same ground sector the pioneer may
  claim (0x00451BA0 strict: blocking & 0xB9 clear, no moving entity; the owner none, or
  another team's land with bit 7 of the ground's light byte), up to 0x10 hits, the best by
  (dy*0x57)^2 + ((dx*2 - dy)*0x32)^2 to the centre plus three times the same to the settler;
  it marks the tile (blocking bit 5), +0x18 = tile, +0x38 = 0, +0x3C %= 6. No tile: +0x3C +=
  0x20 and another try (goal 0xD again) up to 0x1C tries, then the type's default list.
  Goal 0x1F checks the tile under the settler again (not strict; else the mark goes and the
  goal is skipped), 0x10 digs (action 10), the state 0x10's update gives the tile to the
  player (the tiling's +0x1C, 0x00522B40) and clears the mark.
- Order 5014 (0x1396, wParam the target y << 16 | x, lParam the flags, the selected ids
  with it) goes through the network delay like the others (sent 6211, run 6213).
- Tutorial 5's steps 16-19: `Settlers.Amount(player, type)` (0x00480010, the player table
  0x0072CDD8), `Settlers.IsSelected(type, count)` (0x00480750), `Settlers.AmountInArea(player,
  type, x, y, radius)` (0x00480480, the spiral's ring radius, type 0x446 any) and
  `Game.IsAreaOwned(player, x, y, radius)` (0x00484380, 0x0051DF30: all land, terrain type >
  8, of the player). Step 19 (the land at (152, 149) owned) adds a swordsman at (120, 157),
  tick 12748 in the reference.
- The tutorial's steps need the GUI too: "Weiter!" at step 8, the tower selected at step 10
  (`Buildings.IsSelected`), the demolish at step 11, "Weiter!" at step 12; step 14 sets the
  wanted type and `OnSettlerProduction` (script event 0x12, SETTLER_CHANGE_TYPE) counts the
  15 new pioneers. A killed entity leaves the selection: KillEntity (0x00476070) calls
  0x004AF230 for flags 0x600 (the flags cleared, the id out of the list; an emptied selection
  runs 0x004AF340 and 0x004AF560), so the pioneers join an empty selection after the
  demolish by message as well.
- The player's settlers per type (0x0072CDD8, the settler manager's +0x988): +1 in AddSettler
  (0x004551D0, 0x00455860) and for the new type in ChangeType, -1 (not below 0, 0x004558A0) in
  RemoveSettler (0x00455570) and for the old type in ChangeType; `Settlers.Amount` and the
  specialists' clamp read it.
- The host script's `click X Y` is always the left button; a right click is `down X Y right`,
  `up X Y right` (the Mac's autotest takes `click X Y right` as well).
  The Mac's autotest reads lines of at most 95 characters (longer ones are split, the rest
  read as a command), and a `shot` takes so long there that the ticks after it run in one
  frame: a `tick N` / `net` right after a shot goes out late (the demolish at 5053 instead of
  5049); keep shots away from the orders in net scripts.
- Port: the pioneer's destructor leaves the block list to its callers (ChangeType,
  KillEntity; at the map's shutdown the list's neighbours are gone).

## The speed keys and the minute skip (2026-11-07)

Found for faster tests and reconstructed in the port (StateGame.cpp). All in CStateGame::OnEvent (0x004C75F0,
the key switch at 0x004C91A1: VK - 8 through the byte table 0x004CA614 into 0x004CA5C8)
and CStateGame::Update (0x004C54A0).

- Numpad 1-6 (VK 0x61-0x66, 0x004C940E): the speed 0x00652250 = VK - 0x60, so the period
  of findings "the game loop" (1: 71 ms, 2: 47, 3: 35, 4: 23, 5: 17, 6: 14). Not with the
  game type 2 (0x007B65C0 +0x290, multiplayer). Without cheats only up to Numpad 3; Numpad
  0 is not in the table (no pause by key).
- F12 (VK 0x7B, 0x004C91BF): `+0x1C = 1`. Update's next call runs logic ticks in a loop
  without pictures (each through the network gate 0x00579640, messages dispatched between
  them) until more than 0x347 (839) ran, about one minute of game time, or `+0x84` is set;
  then ShowFrame, RenderFrame, `+0x1C = 0` and the next tick time is now + period. `+0x84`
  is the network game (the cheat check refuses it, the sync messages 0xFA3/0xFA6 need it),
  so the skip works in single player only.
- Cheats (`+0xDA`, 0 from the constructor 0x004C4950): the chat line `!incubation2`
  toggles them (single player only, 0x004C8E38) and shows "Cheats activated!" /
  "Cheats deactivated!" (0x00652378 / 0x0065238C through 0x004F5B10). With them Numpad 4-6
  and Ctrl+Delete (event 0x17) work.
- Use for tests: the speed only changes the period and the skip only drops pictures, so
  the logic trace should stay the same by tick. s4ref references take real time today
  (1200 s for 16812 ticks); Numpad 3 halves it, F12 between the inputs runs a minute at
  CPU speed. The port's host and Mac runs also take real time (71 ms per tick); on the
  PowerBook a tick costs ~60 ms with the picture and ~10 ms without, so F12 in the port's
  autotest scripts would make the long Mac checks several times faster.
- Checked (2026-11-07): s4ref with ten F12 presses in Tutorial 5 without input (150 s,
  10398 ticks; the 17k reference needed 1200 s for 16812): every tick the trace recorded has
  the same seed and counter as the run without F12. But `tools/s4ref.sh trace` misses ticks
  during the skips (4092 of 10398 recorded, gaps from the first skip on), so references with
  input use F12 only where no input falls, and the trace there is incomplete.
- Port: F12 (`key F12` in the host and Mac scripts, the host maps "F12" and "Keypad N")
  sets `m_bSkipMinute`; Update runs 840 ticks with DispatchSystemMessages between them (the
  host's script and the Mac autotest step from that pump, so `tick N` and `net` still land
  on their ticks), then ShowFrame unless skipped, RenderFrame(true, false), the clock anew,
  ShowFrame, `next += period`. Numpad 1-6 as the original (not game kind 2, above 3 only
  with cheats; the cheat chat line is not ported). The host's pioneers script with twelve
  F12 between the inputs: all 13990 ticks equal to `t5-pioneers-trace.txt`, 4:46 min
  instead of ~16. PowerBook (2026-11-07, the same script): all 13990 ticks equal, the game
  356 s from start to quit (6:48 min with the deploy); each skip takes ~9 s there (840
  ticks at ~11 ms without pictures) instead of ~50 s.
- Still open: what 0x0057A2E0 writes to the logic object +0x24 each call.

## The towers in the pioneers' land (2026-11-07)

- Reference recorded with F12 (findings "The speed keys and the minute skip"): the pioneers
  mission of `ref-trace-t5-pioneers.txt` with five F12 instead of `wait 300` and eight after
  the pioneers' order, then by hand in s4ref the small tower (build page `130 285`, the camera
  to the world cursor's red arrow, the site on it) and after three F12 the lookout tower
  (`130 345`, its marker 150 366); 28498 ticks in about 15 minutes. The orders in the trace
  (`INetworkEngine::SendNetMessage`): 5025 at 630, 5002 at 5294, 5039 at 5482/5511/5541, 5014
  at 6445, 5025 `0x2e 0x00970098` (the small tower on (152, 151)) at 15001, 5025 `0x2d
  0x00a800b9` (the lookout tower on (185, 168)) at 18212. The port script sends each one tick
  before.
- Lua: step 20 waits for a small tower under construction (and checks its place within 5 of
  (152, 151)), step 21 for its inhabitant (`Buildings.CheckBuildingInhabitants`), step 22 for
  the lookout tower under construction, step 23 for it ready; the tutorial then shows
  TUT_05_018 (eye catchers and the landscape maker's hut).
- CLookoutTowerRole (RTTI, vtable 0x005C4C20, kind 9 of 0x00424AF0, 0x180 bytes): Init
  0x00430DD0 (the common start, state +0x04 = 1, Schedule(2), +0x17C = 0); LogicUpdate
  0x00430E30: the window when selected; state 1 asks the sector for the inhabitant (the
  common +0x78 0x00429520; given: state 3 and no schedule, the inhabitant's Enter schedules);
  state 3 when inhabited (+0x1D) looks for enemies within 0x20 tiles (0x0051CDB0 on the
  military grid 0x00820324; a first find sets the patch 0x10 with 0x0042A3C0 and sends the
  local player message 0x992, +0x17C = 1; none clears +0x17C); every path ends in
  Schedule(0x1F). Enter 0x00430E10: +0x1D = 1, state 3, Schedule(0x1F). GetGfxInfo
  0x00430F30: the eye catcher's picture and the flag of 0x00429930 when inhabited. Port: the
  enemy search and the flag are not in; both branches schedule 31 ticks, so the trace stays
  equal while no enemy is near.
- The inhabitant is a carrier: the sector's CallWorker sends it event 1, it walks to the door
  with its job list's goal 0xA (0x00445880: the goal's offset added to the destination, flag
  0x2000 for 0x25, the carried good added to the job) and goal 0x18 takes it in: action 10,
  flag 0x100 cleared, the home's role Enter (a building, kind 8) or a ship's +0x80 (kind 4),
  no schedule. The port's carrier had neither and stopped at the door.
- Check: host 28490 ticks, every tick of the reference seed-equal and every complete one
  line-equal (`compare_ticks.py --gaps` leaves out the ticks next to a gap of the reference:
  s4ref's reader cuts them); Tutorial 1 unchanged. PowerBook (2026-11-07): the same, all
  28490 ticks, 515 s of game (9:51 min with the deploy; without F12 about 28 minutes), the
  last picture at step 23 with TUT_05_018 and the eye catcher page.

## The eye catchers and the end of Tutorial 5 (2026-11-09)

- Lua (Tutorial 5, steps 23-29): step 23 (the lookout tower ready) shows TUT_05_018 and opens
  the town page; step 25 waits for `gActiveMenu == Menu.EYECATCHER_SIDBAR` (0xE50); step 26
  counts eye catcher types 0x40-0x4B under construction, one type per tick (an elseif
  chain), step 27 the same ready; at five: TUT_05_020, step 28 adds the ambassadors
  (player 3) and our priest and soldiers, `Map.SetScreenPos(142, 222)`,
  `Tutorial.SetZoom(40)`, `Tutorial.Won()`; "Beenden!" (step 29) is `Tutorial.Exit()`.
- The eye catcher bar: the town page's (dialog 0xC, 0x0055A680) button 0x224 (Lua
  `DLG_BUILDTOWN_CMD_LANDSCAPEMAKERHUT`, but it opens the bar) pressed fills 0x007943E0
  (+4 kind 0x1B, +8 + 0x10 * i: type 0x40 + i, finished, sites, costs) and sends 0x1CA; let
  go 0x1CC, 0x260, 0x191. The input state machine's handler 0x41 (0x004ACF00, states 0 and
  4) clears the placement markers (0x00681CEC, +0x20, +0x24), fills the counts and costs
  (0x00426990, the build page's 0x00426710 without the page byte) and sends 0x25F (0x25E
  a refresh); the panel 0x00A32A28 keeps 0x00426990 for its refresh. The GUI manager's
  0x25F (0x00560AA0) opens the bar of the data's kind beside the panel (+0x20; kinds 0xB-0x11,
  0x19, 0x1A, 0x1B: dialogs 0x2E, 0x2F, 0x36, 0x35, 0x32, 0x30, 0x33, 0x37, 0x38, 0x34),
  0x25E refreshes it (0x005618F0), 0x260 closes it, 0x259 with the bar 0x34 resets its
  radio group (0x2A0) and sends 0x1CC and 0x260 (so a placed eye catcher closes the bar).
  Dialog 0x34's callback 0x0054E250: the build dialogs' pattern (event 3 pressed 0x1B5 with
  the type, let go 0x191; 7 always 0x1B6), the labels 0x0054E140/0x0054DFF0, the goods
  counters 0x2BE-0x2C0 of the entry under the pointer (5, 0x0054E080). Controls: 0x2A4
  0x40, 0x2A0 0x41, 0x2A6 0x42, 0x2B7 0x43, 0x2A2 0x44, 0x2A7 0x45, 0x2A8 0x46, 0x2B2 0x47,
  0x2BA 0x48, 0x2C1 0x49, 0x2C2 0x4A, 0x2C3 0x4B. Eye catchers cost 2 boards, 2 stone, 2 gold.
- The script's receiver 0x004BC040: the events 0x1AD-0x1B2 and 0x1C1-0x1CB set
  gActiveMenu to the event * 8 (Menu.* : 0x1AF the settler production 0xD78, 0x1CA the eye
  catchers 0xE50) and send script event 0x13 with the event's data when wanted.
- `Tutorial.Won` (0x00486AE0) sends event 0x37 with wParam 1, `Tutorial.Exit` (0x00486B60)
  event 0x17. CStateGame::OnEvent: 0x37 once (+0x54) keeps the winning team (+0x58); a
  tutorial (0x005839F0: +0x3C == 4) does nothing else, other games the end dialog (0x261),
  the statistics. 0x17 sets +0xDB; Update's tick loop then calls 0x004C5B90 (the game's end:
  the network's 0xFA2, the campaigns' next missions) and requests the main menu
  (0x004D4A40) with mode 3 after a tutorial (the tutorial list; s4ref shows it). Port: the
  main menu in mode 0, logged.
- The animals' flight (0x00418A70): with none of the three tiles away free, AwayFromEnemy
  returns the way away all the same, not -1. The port's -1 made ChooseDirection pick a new
  flight direction at the next thought (one random number more): T5 tick 5696 in the eye
  catcher reference, where the first pioneers' order went out one tick earlier (5481)
  than in the towers reference. Found with `tools/s4ref.sh rngwatch OUT N now` (new: attaches
  to the running game, so the scripted inputs keep their ticks; the full run under the
  debugger slows the game so much that the clicks land elsewhere) against the port's own
  list of random calls: the same seeds call by call up to the extra one.
- Reference `.s4ref-out/t5-eye-trace.txt` (`ref-trace-t5-eyecatchers.txt`, 30414 ticks; the
  tower clicks by hand), port `m5-trace-t5-eyecatchers.txt`: host all 30400 ticks seed- and
  line-equal (`compare_ticks.py --gaps`), the bar through the GUI, the win scene as in s4ref
  (without the zoom 40).
- PowerBook (2026-11-09, debug build, the same script): all 30403 ticks seed- and
  line-equal with the reference, ~10 min; the win text and the open eye catcher bar as on
  the host.

## The effects and the tutorial's arrows (2026-11-27)

- `Tutorial.SetWorldCursor` (0x00487290) calls 0x004BC880: the old effect away (CEffects
  vtable +0x24, 0x004A39E0), then `AddObjectEffect(0x39, x, y)` (+0x28, 0x004A3A50) and
  the id kept at the tutorial's +8. `DeleteWorldCursor` (0x00487310 -> 0x004BC8C0) removes
  it. The effect object is the panel 0x00A32A28's +0x24 (CEffects, RTTI IEffects,
  IGfxEffects, IS4ChunkObject).
- CEffects: 0x1000 slots of 0x3C bytes at +0x41B0, slot 1 the free list's sentinel (its
  next at +0x4226 the free head), slot 0 "none"; 64x64 block lists of 16x16 tiles at
  +0x20B0; a per-type count at +0x441B8. Each kind has a handler in the table 0x00650070;
  kind 8 (object effect, 0x004A2A90) gives frame (firstFrame + age) % frames of the type's
  sequence, picture kind 0x80 and mode 0xC0. The pictures are Gfx file 6 (type < 100) or
  0x25 (type >= 100) through 0x00586770/0x00586810.
- GfxEngine keeps the IGfxEffects pointer (`SetEffectSystemInterfacePtr` 0x18C22F20, at
  0x18C7676C). The object pass 0x18C11BB0 calls +0 Begin (the area in tiles), and per row
  +4 FirstInRow / +8 Next; each effect comes back in the one 0x2D0-byte object info at
  0x00789968 (+0x2B8/+0x2BC world X/Y as floats, +0x2C0/+0x2C4 the tile, +0x2C8 the kind,
  +0x2C9 the mode: >= 0xC0 is drawn after all objects, +0x2CA visible).
- `Tutorial.SetMarker` (0x00486C10) sends event 0x26E with wParam x<<16|y and lParam 1,
  `ClearMarker` (0x00486D00) wParam 0x10001, lParam 0. The GUI manager's dispatcher
  0x0055F860 opens dialog 0x39 (callback 0x0056DA60, a yellow arrow) at that place or
  closes it; on the 100 ms timer event 0x15, 0x0056D9A0 moves it 10 px up-left and back
  every third event (counter 0x0066197C, flag 0x00A30E2E).
- The 13 frames of effect 0x39 are all 35x87 with offset (19, 68); the arrow bobs inside
  the picture, so a shot differs from s4ref by up to ~25 px vertically with the frame.

## The minimap click and the border stones (2026-11-27)

- 0x004C6690: a screen point is on the minimap when row = y - 8 is 0-160 and column =
  (x - 15) - (160 - row) / 2 is 0-160 (the rhombus leans right upwards).
- Left button down on it (0x004C75F0 event 7, 0x004C7D64): +0xAC set, the camera
  x = tri * column * width / 160 and y = tri * row * width / 160 (unsigned, tri the
  triangle size's integer part, width +0x28), then x -= y / 2, y /= 2, 0x004CA8C0; the map
  takes no click (+0xA8 cleared). Moving with the button held only tests the point again.
- Right button down on it (event 9, 0x004C84B6): the tile (column * width * tri / 160 /
  tri, the same for the row; both 0 unless both are above 0) as event 0x1E0 through
  0x004C65C0, as a right click on the map.
- Border stones: GfxManager 0x00587400 gives GfxEngine the landscape objects of file 5:
  the waves' first ids (SetIndexWave1-16, jobs 0x20D, 0x20C, 0x211, 0x210, 0x20F, 0x20E,
  0x212-0x214, 0x205-0x208, 0x208 again, 0x20A, 0x20B, from id 0x1000) and the eight
  border stones (job 0x215, "Number of boundary stones != 8" otherwise) after them;
  SetIndexBorderstone (0x18C07080) keeps the first id and the count, PutLandscapeObject
  (0x18C070A0) the images (0x18C66470, by owner 1-8; owner 0 the last one put) and the
  palette (0x18C66540). The original does it in the reload callback 0x00587BE0 when file 5
  is loaded; the port's game files come later (EnableGameFiles), so the port calls it
  after LoadMapObjects as well.
- The object pass (0x18C11FAC): a tile with light bit 7 and a light above 0x3B gets the
  stone of the owner callback's value (0x18C76768, the minimap's) through 0x18C7674C
  (software 0x18C1E790; a flag 0x40 of 0x18C38FCC would skip tiles of type 8 and less, S4_Main
  never sets it). The drawer subtracts round(offset * zoom) from the 16.16 place without
  shifting it, so the image's offset (6, 8) is lost: the stone sits on the tile's point,
  its first row at y - 1. Host and s4ref: the stones on the same tiles and pixels relative
  to the picture.
- `tools/machw.py` and `.mcp.json` start the classic-mac-hardware MCP from a local copy
  (`~/.local/share/classic-mac-hardware-mcp`, its last version 4a5c9a2, or `MACHW_MCP_FROM`):
  the upstream GitHub repository is gone (2026-11-27, "Repository not found").
- The port's landscape and objects are one pixel right of s4ref's in both the minimap shot
  and the key-scrolled T5 marker shot (polish).

## The zoom (2026-11-27)

- Tutorial.SetZoom sends event 0x12; CStateGame (0x004C7C0E): the new triangle size
  0xE0000 - ftol(level * -38010.88) (level 17 = 0x17DC28, the port's size; 15 = 22.7 px,
  40 = 43.7 px), the camera's +0x34/+0x38 scaled by new / old, then 0x004CA8C0.
- GfxEngine SetTriangleSize (0x18C05160) sets the zoom factor 0x18C39060 = size *
  6.3578e-7 and 0x18C3A028 = size / 24; the software object drawers (0x18C160BC,
  0x18C1D082, 0x18C17B41, 0x18C198FA-0x18C2256B, ...) scale each sprite by it (s4ref's T5
  win scene at 40 shows every sprite enlarged, pixel by pixel). The port draws sprites
  1:1 only, so zooming the landscape alone would look worse than not zooming: deferred
  to the polish phase. The tutorials call 17 (no change) except T3 (15) and T5's end (40).

## The storage area (Tutorial 6, 2026-11-27)

- CStorageBuildingRole (vtable 0x005C6244, constructor 0x00439D00; HOUSE_KIND_STORAGE, type
  0x22): its eight piles are of kind 4 (buildingInfo.xml `<type>4</type>`), i.e.
  CTradePileRole (vtable 0x005C4098, constructor 0x0041C480), the same role as the
  marketplace's piles. Pile kinds by 0x0041B2D0: 0 production (0x005C3C20), 1 delivery
  (0x005C3958), 2 CStoragePileRole (0x005C3BCC; no building uses it), 3 any-where
  (0x005C36B4), 4 trade (0x0041C480), 5 building site (0x005C3830).
- CTradePileRole +0x08 is its state: 0 without a good (the pile is no source, +0x50 = 0),
  2 a storage's pile that takes its good (a source of it), 1 and 3 the marketplace's, 4.
  +0x08 of the vtable (goods in, 0x0041C780): states 1/3 through the building's 0x00420300,
  state 2 the script's GOODARRIVE (0x11: building type, good, 1) directly. So Tutorial 6's
  step 6 (`OnStorageAreaGetGood`, building type 34) advances when the first good reaches a
  storage pile. +0x10 (empty, 0x0041C8D0): nothing reserved or on its way -> state 0, good 0,
  a storage's pile back into its sector's free list.
- The sector's storage lists: +0x1AC {building, pile} the piles without a good (0x0049AB10
  adds once, 0x0049AD10 out), +0x1BC {building, pile, good} (0x0049ADA0, 0x0049B010),
  +0x1CC {building, good} the goods a storage takes (0x0049B0D0, 0x0049B2D0); out of a list
  the last entry takes the leaving one's place.
- Offering (0x0049D980 -> 0x0049B360): a production pile with more than one good not
  promised (0x0041C1D0) and a map pile on owned land with one (0x0041AA00, from 0x00419530)
  go, every 31 ticks, to the nearest storage that takes their good: per entry of +0x1CC with
  the good the storage's pile with that good and room (+0x38, 0x0043A6F0: count < 8 and
  incoming < 8 - count) or else its first pile without a good (0x0043ADA0), HexDistance from
  the pile, strictly nearer wins. A pile without a good moves from +0x1AC to +0x1BC and
  gets the good (0x0043AD30: state 2, +0x44). Then the carrier transport 0x0049B780.
- The player's choice: the window (role +0x58, 0x0043A480: data 0x00794598 kind 6 with the
  type, tribe, work switch, sites, finished and per pile {good, count}; GUI manager 0x25A
  kind 6 -> dialog 0x17, callback 0x0052E300, fill 0x0052E060: 0x645 next building, 0x646
  bomb, 0x647 work switch, 0x657 the side bar (pressed 0x1C9, let go 0x1CC + 0x260); pile
  controls table 0x005FC368). Event 0x1C9 (input handler 0x40, 0x004ACEB0) -> 0x00426970 ->
  0x0043A630: data 0x00794074 kind 0xF, per good {good, stored}, event 0x25F -> dialog 0x32
  (callback 0x0054B4E0, button table 0x0054B260 by tribe, fill 0x0054B200). A button sends
  0x1D4 (good, on) -> handler 0x48 (0x004AB730) -> network message 5044 (0x13B4: building
  << 16 | good, on/off) -> 0x004B7BB0 -> 0x0043A7A0: off takes the good out of +0x1CC and
  frees the storage's empty piles of it (0x0043AC20, 0x0043B120); on adds it when the
  building works (flag 0x1000); the flag at +0x180 + good; the local player's selected
  storage gets its side bar again.
- Port (host, T6 `m5-play-t6.txt`): the storage built on (127, 256), "Kohle" (good 10,
  button 0xC4) by message 5044: the carriers bring the coal mine's coal, GOODARRIVE at type
  34, the tutorial at step 7. Not yet: the lists after a change of the land (0x0043A8D0),
  a pile leaving (0x0043B040), the work switch (0x0043A310), the marketplace's states.

## The vehicle hall, the cart and the foundation cart (Tutorial 6, 2026-11-27)

- The vehicle hall (type 0x17) is HOUSE_KIND_WORKSHOP (5): CWorkshopBuildingRole (vtable
  0x005C64F4). +0x17C the vehicle type in work, +0x17D the round-robin slot, +0x17E the
  vehicle's id, +0x194 the orders per slot (0-99, 100 without end; types 1-5 -> slots
  0-4). LogicUpdate 0x00443110 in state 3 (inhabited, work on): without a vehicle the next
  order (0x00443400) whose place is free (0x0046C1F0) becomes a vehicle under construction
  at the building + `<workingpos>` (+0x2A/+0x2B), direction by building type (hall 2), the
  order one less; with one, per input pile whose good it still needs and that has goods
  not promised, the worker gets event 4 {0, the pile's job, vehicle}; his state 3
  (PRODUCE_VIRTUAL) builds the good in (0x00469AC0). Selected (0x200) it sends its window
  every update.
- Vehicles: CVehicle (0x5C info per type and tribe at 0x007320C8 from the exe's records
  and VehicleInfo.xml), CWheeler on seven tiles of the moving layer (its id in the middle,
  the spare entities 1-6 around), CCart. The manager (0x00731EF8) counts per player, type
  and {under construction, ready} and keeps a list per player and type through IEntity
  +0x28/+0x2A (`Vehicles.Amount`, `AmountInArea`). A finished cart waits for a donkey
  (0x004629D0, settler type 60); the port finishes it at once.
- The hall's window: 0x00443BA0, data 0x00794698 kind 9 (type, tribe, inhabited, work,
  sites, finished, inhabitant, 5 piles, progress 0x0046A990, the vehicle in work) -> GUI
  manager dialog 0x18 (fill 0x0052C0B0, callback 0x0052C460; 0x565 the side bar: 0x1CB,
  input handler 0x42 0x004AD000). The side bar 0x00443A40: data 0x007945C0 kind 0x11, the
  hall's types {4, 5, 0} (shipyards {1, 2, 3}), per type order and costs for the local
  player's tribe -> dialog 0x33 (callback 0x0054D7A0): 0xFD/0xFE choose the type (the
  tutorial presses VEHICLE2 itself), 0xF4-0xF9 send 0x1D5 (type, 100/0/+5/-5/+1/-1) ->
  handler 0x49 -> network message 5040 (building << 16 | type, amount). The costs under the
  pointer come from the entry the button stands for (0x00A17B5C); in the hall both buttons
  point at entry 0 (the war machine), as in the original.
- The cart's window: 0x00460EE0, data 0x00794290 kind 0x15 (15 goods entries, loaded,
  foundation, can morph, passengers) -> dialog 0x29 (fill 0x0052E850, callback 0x0052ECC0):
  0x6D6 the foundation cart (images 0x110/0x111, without the goods 0x112/0x113) sends
  0x1A3: the script's CREATE_FOUNDATION_CART (20, on the click, 0x004BC1FB) and handler
  0x4C -> message 5012 -> CCart 0x00461350: on own land with the sector's piles holding 4
  boards, 8 stones and 2 hammers ("FoundationCart" config defaults; else texts 0x9A2,
  0x9A3, 0x9A0) it becomes a foundation cart (+0xD4), wants 8 pioneers, 2 carriers and the
  14 goods, deselected, state 0x1B (loading). 0x6D7 VILLAGE sends 0x1A5 -> message 5011.
- Port (host, T6 `m5-play-t6.txt`): the hall at (157, 299) through its window and side bar
  makes a cart, the cart's window, the morph: the tutorial at step 15 (TUT_06_011).

## The foundation cart's loading, driving and VILLAGE (Tutorial 6, 2026-11-27)

- Loading: a foundation cart idle (0x11) or loading (0x1B) calls every 16 ticks
  (0x00460DF0) its pioneers (0x00461BE0 through 0x00455CD0; the counts still to call
  shrink while the loop counts up, so 8 pioneers come as 4, 2, 1, 1) and carriers (the
  sector's nearest free ones, event 0x18 {cart}) and asks the sector for each good not yet
  promised (0x004623A0 -> 0x0049C5D0: a carrier brings it to the entity, event 0xB).
  Settlers walk with the CHECKIN list (anim index 0) to its UnloadTile (0x0045FBD0: the
  first tile of ring 2 behind it, spiral entry `(k%6+3)%6*2+8`), goal 0x18 ->
  PassengerArrived (off the map, flag 0x8000, a carrier out of its sector's count);
  carriers' goal 0x17 -> GoodArrived (0x004624E0 takes one more than wanted: "<=").
- Selection: SelectAt (0x004AC6D0) selects an entity with flag 0x4000 as 0x400 instead of
  0x200. A cart has 0x4000 from its ready flags; UpdateFlags (0x00462B60) clears 0x4000
  only through ClearSelectFlags when 0x400 is set (0x00462C00), and only then may a loaded
  foundation cart (0x2000) take an order: SendSelection (0x004AE010) deselects a
  selection whose first entity has 0x4000. So the player must select the loaded cart once.
- Driving: CVehicle +0x54 is a CWalkingNormal of the info's kind (3 for wheelers,
  0x00524F00, base flags 0x200: FindPath on tile layer 1). Kind 3 differs in Allowed
  (`layer1 - 1 < 0xBFFF`), Free (the tile and its six without a moving id on unblocked
  ground), Sector/RegionId (layer 1, 0 above 0x7FFF; Walk state 9 uses RegionId), Wander
  (0x00525170: only on or next to a building's ground, to the nearest tile of its sector
  with none within 2), LocalPath (0x00525090: its own markers 1-6 cleared around the start;
  CAStar64Catapult 0x00519E80: passable as Allowed, cost 0x10, or with n of the 7 tiles
  holding moving ids 1-7 `n < 3 ? n*8+0x18 : 0x30`, +0x10 under 5 steps). FormationPlaces
  (0x00474440) uses the real ground sectors (0x004743D0 layer 0; 0x00474400 layer 1 for
  flags & 2, the wheelers).
- Events and tasks: the vehicle's LogicUpdate (0x0046A1C0) runs its events (+0x38,
  0x00470CD0) through HandleEvent (cart 0x004611C0 -> wheeler 0x0046E230 -> vehicle
  0x0046A8F0: 0x11/0xD and 0xD set a target, 7 stops, 0x19 puts it down); SetTarget
  (0x0046A520, flags 0) clears the task vector (+0x8C, 0x18 bytes each) and pushes a go-to
  task (kind 7, the move job), +0x6C = 1 -> g_taken (0x00731EF4) -> NextTask. The cart's
  NextTask (0x00460A30): kind 7 only when Loaded (state info +0x24 = 6, walking target),
  else idle. Update (0x0046A950): Walk (state 6, end of task on 0x70) or Wander (0x11) ->
  0x0046A310: Step (CWheeler 0x0046E400: tiles off, Allowed and Free at the new centre,
  tiles on, Turn 0x0046A0E0 with the steps 0x005CA84C, progress 0xFF, block list), next
  update after ticks per step + turning, or 1 tick when it stood. Animate (0x0046A020)
  counts the progress down by `(ticks << 8) / ticks per step`. An idle cart that is no
  foundation cart asks Wander every tick.
- VILLAGE (net 5011 -> 0x00461180): a foundation cart where 0x004626F0 holds (more than
  27 of the 37 tiles within 3 of its own ground sector, the player's or nobody's, not
  blocked, no moving id; also the window's flag that shows the button 0x6D7) claims those
  tiles (0x00462830, SetOwner), lets the loaded passengers out (0x00462140: event 0x19 onto
  spiral entry 8 + (direction+3)%6, then 0x11/0xD there; the called ones event 9, a carrier
  back into its sector's list or killed off any sector), drops the goods (0x004625E0: the
  wanted count of every good that arrived, piles of at most 8 through 0x0041B6F0) and
  becomes 5 boards (0x00461280, AddPile kind 3, KillVehicle).
- Port (host, `m5-play-t6.txt`, regression `play-t6`): loaded 4/4, 8/8, 2/2, 10/10, the
  cart selected and sent by a right click to (153, 173), arrives (TUT_06_012), VILLAGE by
  the flag button (142, 570), the pioneers take the land: TUT_06_013 (step 20). Not yet:
  ferries (0x0046C610, 0x00466840), the queued and attack tasks, CCart OnKilled
  (0x00462970), trade, the donkey.

## Pioneers into carriers and the free carriers menu (Tutorial 6, 2026-11-28)

- Settler production menu, a negative request (UpdateSpecialists 0x0049BF80): the
  player's settlers of the type (the class list, 0x00455720, through +0x2A) whose tile's
  eco sector (`0x009040FC[layer0[tile]] >> 16`) is this sector and without flag 0x8000
  become carriers (ChangeType 0x00453C50 (1, true, false)) until the request is met; then
  it is 0. A pioneer at work stands on the tile it claims, which is nobody's until the
  claim ends, so only pioneers walking inside the own land turn: TUT_06_013 asks to send
  them all into the middle first. A pioneer's order (event 0x11/0xD, job 0xC0) walks to
  the target and then searches claimable tiles around its position (FindTile, up to 0x1C
  tries of 32 spiral entries), so they go back to the border within some 300 ticks.
- Free carriers menu: the figures tab's button 0x2EA sends GUI events 0x192 and 0x1AE;
  0x1AE (0x004AB4A0, state 0) fills the data of kind 0x1F (0x00457800, buffer
  0x00793F70: carriers, kept carriers, free ones, diggers/builders with their requests and
  the shovels/hammers on piles) to dialog 0x20 (fill 0x0055CE70, callback 0x0055D200).
  The type buttons 0x2F8 builder (3), 0x2F9 digger (2), 0x2FD reservation (1); the
  changes 0x2F4 +5, 0x2F5 -5, 0x2F6 +1, 0x2F7/0x2F3 -1 send GUI event 0x1BA (flags the
  type, position the change); 0x004AD470 makes it net 5027 (sector << 16 | type) ->
  ChangeWorkers 0x0049C370: type 1 the kept carriers clamped to 5..999 and to the
  carriers, types 2/3 the sector's worker request (0x0049C2C0 reads it).
- Port (host, `m5-play-t6.txt`): three box selections around the colony, a right click
  on (153, 173), 8DOWN twice 100 ticks later: all 8 pioneers turn (their 8 shovels on
  piles, 10 carriers); DIGGER 1UP twice, BUILDER 1UP twice: TUT_06_014 (the marketplace).
  Not yet: the specialist menu's refresh after the conversions (the panel 0x00A32A28).
  Script note: the host runner's mouse input is taken at the next frame, so a camera
  move right after a click needs a tick in between.
