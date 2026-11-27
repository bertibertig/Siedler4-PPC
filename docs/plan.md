# Plan

## Goal

"Die Siedler IV Gold" (Blue Byte, 2001–2003: base game, Mission CD 1 and 2,
Add-on "Die Trojaner und das Elixier der Macht"; GOG release V2.50.1516,
`S4_Main.exe` linked 2003-10-14) as a native PowerPC application for Mac
OS 8.6–9.2.2 that looks and plays exactly like the Windows game. **German
first, English second.** Reference: the GOG installation with German data
(`Config/MiscData1.cfg` `Language = 1`) running under Proton with the
`s4ref` skill.

Hardware: Settlers IV is a much heavier game than JA2 or Mana (software
landscape renderer at up to 1280x1024 in 16 bpp, hundreds of settlers,
256 kbps MP3 music, Bink video, pathfinding and AI for up to 8 players).
The minimum Mac is therefore set higher than for the sister ports and
confirmed by measurement in Phase 8: **PowerPC G3 ~300 MHz, 128 MB RAM,
800x600 at thousands of colors** (604e class only if measurements allow).
Acceptance machine: PowerBook G3 Lombard (333 MHz, 384 MB, Mac OS 9.2.2).
Emulators (QEMU 9.2.2, DingusPPC 8.6) only for smoke tests and the 8.6
check before releases.

## Can the JA2 / Mana approach be reused?

JA2 PPC compiles the original sources on a Mac reimplementation of the
platform they were written against. Mana PPC has no sources and
reconstructs the game from its exe ("Variante D") on the same kind of
platform layer. Settlers IV is in Mana's situation, only larger and split
into modules:

| Part | Reusable? |
|---|---|
| Platform layer (Win32 subset, DirectDraw, WinMM timers, INI/registry, files, messages) | **Yes**, from Mana PPC's `Platform/` (itself from JA2's SGP shims): software DirectDraw with flip chain, input with Windows VK codes, Sound Manager channels, MSVC `rand()`/`qsort()`, autotest runner, profiler, host build. |
| Miles Sound System (`mss32.dll`: `AIL_*` samples and streams, `mp3dec.asi`) | **New**: the ~47 `AIL_*` functions SoundEngine.dll imports, on the Sound Manager, with an MP3 decoder (minimp3, CC0) for the music and MP3 speech. |
| Bink (`binkw32.dll`, 9 functions used by VideoEngine.dll) | **New**: Bink video (640x480, 25 fps) + Bink audio (RDFT, 22 kHz) decoder, ported from FFmpeg (LGPL) the way Mana ports Indeo 4. |
| Open-source libraries linked into the binaries (Lua 3.2.1 in S4_Main, zlib 1.1.3 + libpng 1.0.6 in RTComp, IJG JPEG in Utility) | **Use the original library sources**, after the oracle confirms Blue Byte did not change them. |
| Game layer (`S4_Main.exe`, 1.83 MB `.text`, 11,825 functions in Ghidra) and the 12 Blue Byte engine DLLs | **No source.** Reconstructed from the binaries. |

### Options for the game layer

1. **Decompilation into reconstructed C++ (recommended, "Variante D",
   as Mana PPC).** Ghidra + REA turn each function into hand-written C++
   that follows the original control flow, in the original source files
   (paths `D:\Src\SourceSafe\Settlers4Project\S4_MAIN\...` and
   `...\BaseLib\...` are in the assert/trace strings, and MSVC RTTI names
   the classes). Native speed, byte order handled at load sites,
   maintainable. Cost: by far the largest part of the project — about
   twice Mana's code size.
2. **Static recompilation x86 → C (Amped2-Recomp/xboxrecomp style).**
   Fast to a running whole program; but lifted code is 2–5x slower than
   native, which this game cannot afford on a G3, has x87 semantics to
   carry, and is not maintainable. **Not the port path**; used in Phase 0
   only as a test oracle (Unicorn harness, as in Mana).

Decision: **Variante D**, with the x86 oracle for function-level
differential tests. Exit gate at the end of Phase 3: if the measured
reconstruction rate would put the full game beyond plan, re-evaluate a
hybrid (recompiled leaf modules such as MapGenerator/EconomyAI behind
their reconstructed interfaces).
Gate result (2026-11-03): 13.8 % of the x86 code (library code left
out) reconstructed in five days, about 31 more days at that pace
(docs/findings.md); owner's decision: stay on Variante D, no hybrid.

## Architecture

```
retro68/
  S4Main/            reconstructed S4_Main.exe, original folder layout:
    Main/              Framework, GameStateHandler, States/StateMainMenu,
                       States/StateGameII, SoundManager, GfxManager, ...
    MapObjects/        Building/BuildingMgr, Settler/SettlerMgr, Pile/,
                       VehicleMgr, roles (DarkGardenerRole, ...)
    AI/                AI_ResourceMap, player/agent evaluation
    Pathing/           TilesAndLinks
    Script/            Script, ScriptFile (Lua 3.2 bindings)
    LoadSave/          CSaveFile
    Net/               GameHost (lockstep), stubs until Phase 10
  BaseLib/           ConfigManager/ConfigFile, Xml/reader, ...
  Engines/           one folder per Blue Byte DLL, statically linked:
    GfxEngine/         both renderers of the original: software
                       (landscape, objects, GUI surfaces, minimap,
                       16-bit conversion) and the D3D7 "hardware" paths
                       for landscape and objects (see "Renderers")
    GuiEngine2/  EventEngine/  SoundEngine/  VideoEngine/  EconomyAI/
    MapAccess/  MapGenerator/  SaveGameAccess/  Utility/  RTComp/
    BB_Support/        trace/log files, assert reports
  Platform/          Windows API layer for Mac OS 9 (from Mana/JA2):
    win32_*.c          files, find, INI, registry (RegQueryValueEx), mutex,
                       messages, QueryPerformanceCounter/timeGetTime,
                       MapViewOfFile emulation for the .gfx files
    ddraw.c            software DirectDraw (RGB555/565 as the game asks)
    d3d7.c             the Direct3D 7 subset GfxEngine uses, on Apple
                       OpenGL (AGL) or RAVE, decided in Phase 0/4
    gdi_text.c         the GDI text output GuiEngine2 uses (CreateFont,
                       TextOut, GetTextExtentPoint32, DrawText)
    miles.c            AIL_* on Sound Manager channels + minimp3
    bink.c             BinkOpen/DoFrame/CopyToBuffer on the ported decoder
    sdl.c              the only file using SDL
  third_party/       sdl2macos9 (submodule), lua-3.2.1, zlib, libpng,
                     libjpeg, minimp3, bink decoder
re/
  symbols/           functions.csv (all modules), types.h
  formats/           data format notes
  scripts/           Ghidra scripts
  ghidra/            Ghidra project (git-ignored)
tools/               s4ref.sh, ghidra_headless.sh, os9-emu.sh, machw.py, ...
```

Rules (details in AGENTS.md):

- Game code calls the same Windows/Miles/Bink APIs it called on Windows;
  the platform layer provides them. No game logic in `Platform/`.
- DLL boundaries stay as interfaces (the exported `I*Engine` classes);
  `LoadLibrary`/`GetProcAddress` uses inside the game resolve against a
  static table.
- Every little-endian on-disk format is read field by field with explicit
  byte swapping; save games stay compatible with Windows saves.
- Exact reproduction of the lockstep simulation (RNG, integer math, float
  order where it feeds back).
- `game_files/` and everything extracted from it never enter the
  repository (`.gitignore` + `tools/hooks/pre-commit`).

## Data on the Mac

The GOG tree is used as is (no CD, no copy protection; GOG's build has no
disc check). Size ~790 MB; HFS name limit of 31 characters is checked by
`tools/hfs_name.py` (user map names can be long).

- `game.lib`, `gfx.lib`: Blue Byte archives (format in Phase 0/2).
- `Gfx/N.gfx` + index files (`.gil`, `.dil`, `.jil`, `.pil`, `.sil`), palettes
  (`.p24–.p26`, `.p44–.p46`, `.pa5/.pa6`) and landscape textures
  (`.gh5/.gh6`, `.gl5/.gl6`): the `5`/`6` suffixes are the RGB555/RGB565
  variants (to be confirmed). Mac OS "thousands" is 555, so the port loads
  the `5` variants and swaps bytes once at load.
- The original memory-maps the large `.gfx` files (`MapViewOfFile`); Mac OS
  9 has no mapped files. `win32_mmap.c` emulates the view with an LRU of
  loaded ranges, sized from available memory (decision after measuring in
  Phase 2; the full `.gfx` set is 317 MB, more than the target RAM).
- `Snd/0.snd` (+ `0.sil` index): RIFF WAV effects and speech.
- `Snd/*.mp3`, `Snd/Campaign/*.mp3`: music, 256 kbps 44.1 kHz stereo.
  Decoded on the fly with minimp3; if the G3 cannot afford that next to the
  game, `tools/` gets an offline transcode to AIFF (IMA4) and the Miles
  layer plays those instead (decision in Phase 6 by measurement).
- `Video/*.bik`: Bink, 640x480 25 fps, Bink audio 22 kHz stereo.
- `Map/`: campaign, single/multiplayer, tutorial, user maps (Blue Byte
  chunk format, encrypted/compressed; contain the Lua map scripts).

## Renderers (decision 2026-10-30)

The original has two renderers, chosen per layer in `GameSettings.cfg`
(`LandscapeHardware`, `ObjectHardware`) and checked at start by GfxEngine
("Check setup: Software-rendering / Hardware-rendering / Hardware object
rendering is possible"):

- **Software** (DirectDraw surfaces only, CPU rasterizer
  `draw_texture_polygon` etc.). Works on every Mac.
- **Hardware** (Direct3D 7 through `IDirectDraw7::QueryInterface`,
  4444/565 textures, alpha blending, colour keys) for the landscape and
  optionally the objects.

**The port supports both**, as reconstructed GfxEngine code; the platform
layer provides the D3D7 subset GfxEngine calls (`Platform/d3d7.c`) on the
Mac's 3D API. Candidates on Mac OS 8.6–9.2.2: Apple OpenGL 1.2.x (AGL;
packed-pixel 4444/565 textures) and QuickDraw 3D RAVE (ATI drivers back to
8.6). The choice follows from the D3D7 call surface (Phase 0 inventory) and
a measurement on the PowerBook's ATI Rage LT Pro (Phase 4). Where neither
API is available, GfxEngine's own capability check reports hardware
rendering as impossible and the game uses software, exactly as on a
Windows PC without a 3D card.

Decision (2026-11-02, m4.2): **RAVE**. Retro68 ships RAVE's interface and
import library (no OpenGL SDK), the PowerBook's ATI driver has a RAVE
engine, and the D3D7 calls GfxEngine makes map one to one onto RAVE's
engine methods (no wrapper layer): `Platform/s4_rave.h` only provides the
device; Landscape.cpp calls RAVE itself. RAVE is imported weakly, and an
engine without hardware texturing or RAVE 1.6 draw buffer access counts
as "hardware rendering not possible".

Testing rule:

| Where | Renderer | Purpose |
|---|---|---|
| QEMU 9.2.2, DingusPPC 8.6 (no 3D) | software, always | functional smoke tests |
| s4ref (Proton) | software by default; `S4REF_HW=1` for hardware | pixel reference for each mode |
| PowerBook G3 (and other real Macs) | software **and** hardware | acceptance of both; the hardware renderer is verified only here, and its performance is measured here (s4-profile, both modes on the same scenes) |

The hardware renderer counts as done when it matches s4ref with
`S4REF_HW=1` on the PowerBook and its frame times are measured against
the software renderer on the same scenes. The default for the bundle's
settings (software or hardware) is decided from those measurements in
Phase 8.

## Display modes

The original offers 800x600, 1024x768 and 1280x1024 in 16 bpp (the
observer window only at 1280x1024). Like Mana: the game keeps its modes
unchanged internally; only the present step of `Platform/ddraw.c` scales
the finished frame to the Mac screen where the sizes differ.

| Game mode | 800x600 display | 1024x768 display |
|---|---|---|
| 800x600 | 1:1 | 1:1 centered or scaled x1.28 (`display_scale`) |
| 1024x768 | not offered | 1:1 |
| 1280x1024 | not offered | not offered (observer window unavailable, as on Windows below 1280x1024) |

The Display Manager switches the Mac to the game's mode where the monitor
offers it (`display_mode=switch`); the PowerBook's 1024x768 LCD stays
native. Comparison with Windows uses the unscaled back buffer.

## Visible results (decision 2026-10-30)

Every phase is split into milestones that each end in something that can
be looked at and run, not only in tests:

- **Screenshots**: the milestone's scene on the PowerBook (autotest `shot`
  PNGs and Cam Link frames) and, where it applies, in QEMU (software
  renderer), each next to the s4ref picture of the same scene
  (`tools/compare_screens.py` side-by-side image). The milestone
  screenshots are documented in the repository, `docs/milestones/<m>/`
  with a README (machine, build, script, what is shown, measurements);
  all other test screenshots stay in the git-ignored `.hw-out/`,
  `.emu-out/`, `.s4ref-out/`. They show game content: the repository must
  stay private while they are in it.
- **Working build**: `S4PPC.bin` (MacBinary) and `S4PPC.dsk` of the
  milestone, built from the tagged commit, attached to a release of the
  private GitHub repository (tag `m<phase>.<n>`, e.g. `m1.1`) with a short
  changelog and the verified/unverified list. Builds contain no game data:
  the user copies the app next to their own Siedler IV folder (Gfx/, Snd/,
  game.lib, ...).
- A milestone counts only when the build ran on the PowerBook; emulator
  and host results are named as such.

Milestones per phase (the "Demo" of each phase in the table below):

| Milestone | What is shown |
|---|---|
| m1.1 | S4PPC starts on the PowerBook, opens its full-screen 1024x768 window with a test screen drawn from the game's own palette files (`Gfx/*.pa5`) through the DirectDraw layer; `Log/Trace001.txt` written like on Windows |
| m1.2 | Same build plays a game MP3 (`Snd/*.mp3`) through the Miles layer; Cam Link recording with sound |
| m1.3 | Phase 1 complete: the test screen set up like GfxEngine (DirectDraw 7 flip chain, file mapping) with Arial text like GuiEngine2; present cost measured |
| m2.1 | First real game graphics: a `.gfx` image (main menu background) decoded and shown, side by side with s4ref |
| m2.2 | Main menu complete (German); compare_screens result |
| m2.3 | Phase 2 complete: English main menu (language from `MiscData1.cfg`), mouse hover and clicks |
| m3.x | Each front-end screen as it is reconstructed (single player, tutorial list, options, load), navigable by mouse — m3.1-m3.4 done 2026-10-31; m3.5 (game settings, logos, start) done 2026-11-02 (PowerBook); the Phase 3 milestone is the scripted run through all screens |
| m4.1 - m4.4 | Tutorial 1 map in software mode (QEMU + PowerBook), then in hardware mode (PowerBook) — m4.1 done 2026-11-01 (PowerBook; QEMU run 2026-11-04); m4.2 done 2026-11-02 (PowerBook, RAVE); m4.3 done 2026-11-03 (PowerBook: free game start, fog of war, tribe GUI); m4.4 done 2026-11-04 (PowerBook: random maps, edit fields, products) |
| m5.x | Settlers walking and working; first playable tutorial — m5.3 done 2026-11-04 (PowerBook: wild animals, ticks 1-16 equal to the original); m5.2 done 2026-11-04 (PowerBook: the map's start draws the original's random numbers); m5.1 done 2026-11-02 (PowerBook, software and RAVE: soldiers walk on orders in Tutorial 5, the original's game loop) |
| m6.x | Intro video, full sound |
| m7.x | Save/load, campaigns |

## Phases

| Phase | Content | Exit criterion (demo: milestones above) |
|---|---|---|
| 0 | **Foundations** — **done 2026-10-30** (carried-over items in todo.md). Repo, skills, MCPs. Proton reference (`s4ref`): German and English menus, intro video, music into the null sink, reference screenshots, trace logs. Ghidra project for all 14 Blue Byte modules + REA; identify library code (MSVC CRT/STL, Lua 3.2.1, zlib, libpng, IJG JPEG, DirectX GUIDs) and drop it from the work list; module map from assert/trace strings, RTTI and link order; `re/symbols/functions.csv` seeded for every module. x86 oracle (Unicorn, from Mana) for pure functions. Data formats inventory (`re/formats/`: lib archives, gfx/index/palette files, snd, map chunks, save games, config files). | s4ref reaches the German main menu with sound (done 2026-10-30) and a running tutorial map; module map covers all non-library functions; oracle runs one function per DLL |
| 1 | **Platform layer + host build** — **done 2026-10-30** (m1.1-m1.3; carried-over items in todo.md). Mana's Platform/ adapted to the import surface of all modules (docs/findings.md): files/INI/registry/timers/messages, software DirectDraw, GDI text subset, `MapViewOfFile` emulation, autotest runner, profiler. Miles `AIL_*` on the Sound Manager with minimp3. 32-bit Linux host build of the same sources. Reconstruct `BB_Support` (trace files) and the start of `Main/Framework` (WinMain, window, init, state loop). | Empty state loop runs on the PowerBook and host; an MP3 music title plays through the Miles layer |
| 2 | **Data and rendering core** — **done 2026-10-31** (m2.1-m2.3; moved items below and in todo.md). `game.lib`/`gfx.lib` with the decompressor (oracle-verified), BaseLib config, CFileEx, CGfxManager's GUI file, text database, GuiEngine2 (dialogs, controls, texts, mouse), CStateMainMenu's set-up; GfxEngine's GUI-only mode and EventEngine as logged stand-ins. Moved to Phase 3, where the front end first needs them: the GfxEngine reconstruction (GUI surfaces, cursor), EventEngine, the software mouse pointer; Utility (JPEG/BMP) and RTComp (libpng/zlib) to the phase that first uses them (screenshots, map previews, `HerFig_%d.png`); XML (GameData) to Phase 4. | Main menu identical to s4ref (compare_screens), German and English text — met: 100 % outside the glyph edges, both languages, PowerBook |
| 3 | **Front end** — **done 2026-11-03** (m3.1-m3.6; tested on the PowerBook: `m3-frontend.txt` through every front-end screen, 97-99.8 % vs. s4ref per screen, the briefing 91.7 % because Wine draws text larger; gate measured: 13.8 % of the x86 code in five days, findings). Done: m3.1 state loop, EventEngine, single player screen; m3.2 mouse pointer; m3.3 campaign selection; m3.4 free game map selection; menu music and button sounds; GfxEngine GUI surfaces, credits, manual/tips, "Spiel laden", mission briefing, tutorial list, "Beenden" (slideshow), save list, message dialog (multiplayer without network), tooltips; m3.5 game settings with the game host in local mode, player logos (RTComp on libpng/zlib), Start -> briefing -> game (PowerBook, 2026-11-02). Performance (shared with the game): direct present, the display switch to the game's mode (no scaling), event-pump yields every `yield_ticks`; credits 53 ms per moving picture on the PowerBook (was 81). m3.6: GameSettings.cfg and campaign progress read and written as the original, message dialogs, the scripted walk. Moved to the polish section of todo.md: GuiEngine2's remaining controls, hotkeys, GfxEngine InitEngine GUI-only mode replacing the stand-in. Moved: CStateVideo and the logo videos to Phase 6, random map to MapGenerator (Phase 4), the network lobby to Phase 10. | Every front-end screen identical to s4ref; navigation scripted in `tests/autotest/`; gate measured |
| 4 | **Map and landscape** — pulled forward 2026-11-01 ahead of the rest of Phase 3 (owner's decision: the tutorials in game first); m4.1 2026-11-01 (tested on the PowerBook, software mode): done — map loading (chunks 6-9, 0xD, 0x10), Lua 3.2 map scripts (texts, locks), software landscape renderer, objects/trees/piles, buildings (military role), settlers standing, camera, minimap, GUI in game; open: pixel exactness, RNG seed, animals, settler roles, list in todo.md; m4.2 2026-11-02 (tested on the PowerBook against s4ref `S4REF_HW=lsc`): hardware landscape done on RAVE (decision: RAVE, not OpenGL — Retro68 ships RAVE's interface and import library, the PowerBook's ATI driver has a RAVE engine; the D3D7 calls map onto RAVE's engine methods directly), measured against software on the same scenes; open: hardware objects, composing in video memory. m4.3 2026-11-03 (tested on the PowerBook, software): free game start (map script, start resources, castle role), tribe music, fog of war (CFogging), the tribe's GUI Gfx file; open: territories, AI, other building roles, texel exactness. m4.4 2026-11-04 (tested on the PowerBook, software; QEMU software run of Tutorial 1): random maps, edit fields, the GOG products; **Closed 2026-11-04 (owner's decision)**: hardware objects (`ObjectHardware`, off by default in the original) moved to Phase 8. Exit criterion not literally met: objects stand at the same places, but the Tutorial 1 picture matches s4ref in 34.5 % (software, landscape texels and rasterizer on the polish list) and hardware mode was compared with the landscape only (`S4REF_HW=lsc`). Smaller leftovers stay in todo.md, block [4]. Map loading (chunks, Lua 3.2 scripts), software landscape renderer, objects/trees/piles, camera, minimap, GUI in game, MapGenerator (random maps). Then the hardware renderer: `Platform/d3d7.c` on the chosen Mac 3D API (OpenGL or RAVE, measured on the PowerBook), GfxEngine's D3D7 landscape path (the object path: Phase 8). | Tutorial 1 map identical to s4ref in software mode (emulator + PowerBook) and in hardware mode (PowerBook vs. s4ref `S4REF_HW=1`), scrolling works |
| 5 | **Simulation** — tools ready 2026-11-04 (logic trace, docs/todo.md "Start here"); m5.1 2026-11-02 soldiers walk; m5.2-m5.5 2026-11-04 (tested on the PowerBook): animals, carriers become diggers (first piece of the economy), the real path planner: Tutorial 1 agrees with the original's seed and counter for all 967 reference ticks; m5.6 Tutorial 5 starts like the original (ticks 1-2 equal); m5.7 the buildings call their workers (Tutorial 5's seed equal for 64 ticks); m5.8 the transports (seed equal for all 300 ticks of the script, lines for 253); m5.9 the buildings' work (Tutorial 5 equal for all 896 reference ticks: farms, forester, smiths, mines, path wear); m5.10 2026-11-05 felling, harvest, the small temple (Tutorial 5 equal for ticks 1-3936 of a 4135-tick reference); m5.11 2026-11-05 the animal ranch, ageing fields, the AI's resource map (Tutorial 5 equal for all 8360 ticks of a 10-minute reference); m5.12 2026-11-06 16811 ticks without input and the first player input: the tower placed through the build menu, levelled, its material carried and built by the builders (Tutorial 5 with the tower equal to tick 1652 on the PowerBook); after m5.12 the tower calls its soldier and he goes in (equal to tick 1851 on the PowerBook; the stonecutter next); m5.13 2026-11-27 Tutorials 1-5 played to their end on the PowerBook (Tutorial 5 equal to the original for all 30403 ticks), playtests and the regression suite (docs/playtest.md). m5.14 2026-11-27 the tutorials' arrows, the minimap click and the border stones (PowerBook). Settlers, roles, buildings, economy (EconomyAI), pathing (TilesAndLinks), military, AI players, scripting events, victory conditions. Determinism: same map + seed + input script → same per-tick hash as the original's sync checks. | Tutorial and first Roman campaign mission play identically to s4ref |
| 6 | **Video + audio complete.** Bink decoder (VideoEngine), intro/cut scenes/extro, music playlists per tribe (settle/fight/sea), campaign speech, own-music folder `Snd/User`. Measure on the PowerBook. | Intro plays in sync on the PowerBook; music + effects in a running game within budget |
| 7 | **Save games and full content.** Save/load compatible with Windows saves, all campaigns (Romans, Vikings, Mayans, Dark Tribe, Mission CDs, Trojans add-on), all free/multiplayer maps against the AI, map editor's user maps (`Map/User`). | A Windows save loads on the Mac and continues identically; each campaign completed once |
| 8 | **Performance** for the target (dirty rects, landscape renderer hot paths, gfx cache, MP3 decode), hardware objects (GfxEngine's D3D7 object path on RAVE, `ObjectHardware`; moved from Phase 4 on 2026-11-04, compared with s4ref `S4REF_HW=1`), software and hardware renderer measured on the same scenes. Decide the minimum Mac and the default renderer. DingusPPC 8.6 check (software). | Busy time per frame within budget on the PowerBook at 800x600 in both modes (s4-profile) |
| 9 | **English release** (`Language = 0`, same data). Language selection in `options.cfg`/bundle; English speech/text checks; any code differences (none expected: one exe serves all languages). | English build passes the same autotests |
| 10 | **Optional: multiplayer** (the original's own lockstep protocol over Winsock/DirectPlay: Mac↔Mac over Open Transport TCP; Windows interop if the protocol allows). Map editor (`S4Editor.exe`) out of scope unless asked. | — |

## Testing

Same three levels as Mana PPC, plus simulation determinism:

1. **Function level:** reconstructed function vs. original x86 bytes in
   the Unicorn oracle (identical outputs for recorded/random inputs).
2. **Screen/flow level:** `s4ref` (original under Proton, private Xvfb) vs.
   host build vs. Mac build, same scripted input
   (`tests/autotest/*.txt`), `tools/compare_screens.py` for pixels.
3. **Simulation level:** the same map, seed and input script give the same
   trace, line by line (the original's own trace ring is the reference:
   `tools/ref_trace.sh`, autotest `trace`, `tools/compare_trace.py`).
4. **Hardware acceptance:** PowerBook G3 via the `classic-mac-hardware`
   MCP (`mac-hw-test`, `machw.py autotest`, Cam Link capture), in software
   and hardware rendering mode. QEMU/DingusPPC (`os9-emu`) only when the
   Mac is off, and 8.6 before releases; emulators always run the software
   renderer.

## Risks

- **Size of the reconstruction** (~11.8k functions in S4_Main plus the
  DLLs, minus library code). Module map, RTTI and the oracle keep it
  measurable; `functions.csv` status counts are the progress metric; the
  Phase 3 gate decides about a hybrid.
- **Performance** on a G3: software landscape rendering at 800x600,
  hundreds of animated settlers, MP3 + Bink decoding. The minimum Mac may
  have to rise; measured from Phase 2 on, decided in Phase 8.
- **Hardware renderer on Mac OS 9:** Apple OpenGL/RAVE drivers for the
  Rage LT Pro are old and limited (texture formats, alpha blending, 8 MB
  VRAM); the D3D7 subset might need emulation in software for some
  states. Measured in Phase 4; software stays the fallback.
- **Memory:** 317 MB of `.gfx` data that the original maps into its
  address space; the Mac needs a cache with predictable eviction.
- **Determinism** (x87 vs. PPC doubles) in pathing, AI and combat: find
  float use in simulation code early (Phase 0) and reproduce it exactly.
- **Proton fidelity** of the reference (DirectDraw 16-bit, GOG's ddraw
  wrapper, Miles under Wine): where Proton and real Windows could differ,
  cross-check with a Windows 98/XP VM before treating a difference as a
  port bug.
- **Copyright:** no game code or data in the repo. Reconstructed source is
  original work derived by RE for interoperability; large tables are loaded
  from the user's own binaries/data at run or build time.
