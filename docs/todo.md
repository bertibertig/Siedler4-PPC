# Todo

Current phase: **1 — Platform layer + host build** (docs/plan.md).

## Phase 0

Done (2026-10-30):
- [x] Repo, AGENTS/CLAUDE, plan, skills, pre-commit hook, local.env.
- [x] Ghidra project `re/ghidra/` with all 14 Blue Byte modules
      (`tools/ghidra_headless.sh import`).
- [x] Proton reference `tools/s4ref.sh`: intro videos and German main
      menu; English menu with `S4_LANGUAGE=0`.

- [x] PowerBook machine `powerbook-g3-s4` (FTP user MacSiedler) reachable.
- [x] s4ref: sound reaches `s4ref_null` (−18 dB mean in the tutorial),
      Tutorial 1 runs; renderer forced to software (`S4REF_HW=0` default).
- [x] No 3D acceleration needed (findings: software renderer in GfxEngine).
- [x] `tools/pe_inventory.py`: `re/symbols/imports.txt`, `classes.csv`
      (420 RTTI classes in S4_Main).
- [x] Ghidra exports for all modules; `tools/module_map.py` seeds
      `re/symbols/functions.csv` (first pass: S4_Main 425 KB of 1.21 MB
      attributed, Lua/zlib/libpng/JPEG flagged).
- [x] x86 oracle for all modules at once (`tools/x86oracle/`), first
      differential test `test_modules.py` (GfxEngine ConvertRgbToHicol,
      2768/2768).
- [x] Formats: data file header + pixel formats (`re/formats/container.md`),
      map/save container + header cipher (`re/formats/map.md`,
      `tools/s4_chunks.py`).
- [x] x87 use scan (`tools/float_scan.py`): 137 functions.

- [x] Renderer decision: software and D3D7 hardware renderer both
      supported (plan "Renderers"); D3D7 call surface traced.
- [x] Reference audio private (null sink, own application name); the
      WirePlumber rule that had muted "The Settlers IV" removed.
- [x] `tools/s4ref.sh run SCRIPT` + `tests/autotest/ref-tutorial1.txt`;
      reference shots (German menus, tutorial in software and hardware
      mode, English menu) in `.s4ref-out/`.
- [x] Module map second pass (callers rule): S4_Main 641 KB attributed,
      81 KB library, rest in named gaps; 15 functions named by hand.
- [x] `.lib` archives decoded (`re/formats/lib.md`, `tools/s4_lib.py`);
      original decompressor in the oracle (`tools/x86oracle/unpack.py`);
      map scripts are Lua source.
- [x] Oracle check for every DLL (`test_modules.py`, versions + RGB565,
      crc32, BGRToRGB, unpack); oracle has TEB/GDT for C++ frames.
- [x] REA vs. Ghidra function boundaries: 9 MapAccess functions and the
      S4_Main lib loader agree.
- [x] GOG tree: 4 names over 31 characters, all PDFs in `Manual/` (not
      bundled); no HFS collisions.

**Phase 0 done 2026-10-30.** Carried over:

## Phase 1 (next)

Milestones (docs/plan.md "Visible results"): **m1.1** test screen from the
game's palettes on the PowerBook + trace file; **m1.2** MP3 music through
the Miles layer. Each: screenshots/recording handed over, build attached to
a private GitHub release.

- [ ] Platform layer from Mana PPC (`../ManaPower/retro68/Platform/`):
      files/INI/registry/timers/messages, software DirectDraw, GDI text
      subset, `MapViewOfFile` emulation, autotest runner, profiler.
- [ ] Miles `AIL_*` subset on the Sound Manager + minimp3.
- [ ] 32-bit Linux host build of the same sources.
- [ ] Reconstruct `BB_Support` (trace files) and `Main/Framework` start.
- [ ] Lua 3.2.1: fetch the original sources (lua.org) into
      `retro68/third_party/`, build for host, compare against S4_Main's
      Lua functions in the oracle (unmodified?).
- [ ] Verify the adapted test tools (`machw.py`, `os9-emu.sh` with forced
      software renderer, `upload_bundle.py`, `s4prof_report.py`) with the
      first build; bundle upload into the MacSiedler root.

## Later phases (from Phase 0 findings)

- [ ] Phase 2: `.gfx` image encoding and index letters, palette `p2x` vs
      `p4x`, `0.snd`/`0.sil`, the lib entry fields 0x0E/0x14, the
      decompressor reconstructed and oracle-tested, `s4_texts.datN`
      format, cfg parser.
- [ ] Phase 2: s4ref at 800x600/1280x1024 and `S4REF_DDRAW=wine` vs. GOG
      wrapper pixel check.
- [ ] Phase 4: map chunk contents; random-type chunks in S4_Main; exact
      software vs. hardware frame compare from a paused, identical state;
      choose OpenGL or RAVE on the PowerBook (D3D7 subset: DrawPrimitive,
      textures with colour keys, few render states).
- [ ] Phase 5: oracle tests for the 137 x87 functions in game logic.
- [ ] Module map: refine gaps and engine DLL source files as functions
      get reconstructed.
