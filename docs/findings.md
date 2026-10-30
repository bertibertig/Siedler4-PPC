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
