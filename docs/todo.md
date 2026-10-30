# Todo

Current phase: **0 — Foundations** (docs/plan.md).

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

Open:
- [ ] s4ref: reference screenshots of every menu state (German, then
      English), kept in `.s4ref-out/`.
- [ ] s4ref: resolution choice (800x600 / 1280x1024 via
      `GameSettings.cfg` or the options menu) and `S4REF_DDRAW=wine` vs.
      GOG wrapper: same pixels?
- [ ] s4ref: input timing script format shared with the Mac autotest
      (`tests/autotest/`), `tools/s4ref.sh run SCRIPT`.
- [ ] Module map second pass with Ghidra's RecoverClassesFromRTTI
      namespaces (running); target: most of S4_Main's game code attributed.
- [ ] Identify library code: MSVC CRT/STL, Lua 3.2.1 (compare against a
      build of the original sources), zlib 1.1.3, libpng 1.0.6, IJG JPEG.
- [ ] REA: open S4_Main.exe and the DLLs, cross-check Ghidra's function
      boundaries on a sample.
- [ ] Oracle: one checked function per remaining DLL (needs MSVCP60
      std::string stubs for MapAccess' cipher, or pick pure functions).
- [ ] Formats still open: `game.lib`, `gfx.lib` (nested index), `.gfx`
      image encoding, index letters, map payload decompressor and chunk
      contents (Lua scripts: source or bytecode?), `0.snd`/`0.sil`, cfg.
- [ ] Verify the adapted test tools (`machw.py`, `os9-emu.sh`,
      `upload_bundle.py`, `s4prof_report.py`) once a build exists; set up
      the bundle upload into the MacSiedler root.
- [x] GOG tree: 4 names over 31 characters, all PDFs in `Manual/` (not bundled); no HFS collisions.
