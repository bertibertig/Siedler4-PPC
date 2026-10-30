# Todo

Current phase: **0 — Foundations** (docs/plan.md).

## Phase 0

Done (2026-10-30):
- [x] Repo, AGENTS/CLAUDE, plan, skills, pre-commit hook, local.env.
- [x] Ghidra project `re/ghidra/` with all 14 Blue Byte modules
      (`tools/ghidra_headless.sh import`).
- [x] Proton reference `tools/s4ref.sh`: intro videos and German main
      menu; English menu with `S4_LANGUAGE=0`.

Open:
- [ ] s4ref: confirm music/effects reach the `s4ref_null` sink (record
      the monitor), start the tutorial map, reference screenshots of every
      menu state (German, then English).
- [ ] s4ref: resolution choice (800x600 / 1280x1024 via
      `GameSettings.cfg` or the options menu) and `S4REF_DDRAW=wine` vs.
      GOG wrapper: same pixels?
- [ ] s4ref: input timing script format shared with the Mac autotest
      (`tests/autotest/`), `tools/s4ref.sh run SCRIPT`.
- [ ] Ghidra: port `ExportFunctions.java` output into `tools/module_map.py`
      (from Mana) for multiple modules; seed `re/symbols/functions.csv`
      (columns `module,address,name,source_file,status,notes`).
- [ ] Identify library code: MSVC CRT/STL, Lua 3.2.1 (compare against a
      build of the original sources), zlib 1.1.3, libpng 1.0.6, IJG JPEG.
- [ ] RTTI scan (`.?AV...@@`) → class list in `re/symbols/classes.csv`.
- [ ] Imports/exports of every module into `re/symbols/imports.txt`
      (tracked, names only).
- [ ] REA: open S4_Main.exe and the DLLs, cross-check Ghidra's function
      boundaries on a sample.
- [ ] x86 oracle (`tools/x86oracle/` from Mana) loading DLLs at their
      image bases; one function per DLL.
- [ ] Formats: `game.lib`/`gfx.lib`, `.gfx` + index files, palettes,
      `0.snd`/`0.sil`, `.map` chunks (encryption, Lua scripts: source or
      Lua 3.2 bytecode?), save games, cfg files → `re/formats/`.
- [ ] Float use in simulation code (pathing, AI, combat) → list in
      findings.
- [ ] Verify the adapted test tools (`machw.py`, `os9-emu.sh`,
      `upload_bundle.py`, `s4prof_report.py`) once a build exists; set up
      the PowerBook FTP user/folder for S4 (`powerbook-g3-s4`).
- [ ] Measure: GOG tree file names over 31 characters (`tools/hfs_name.py`).
