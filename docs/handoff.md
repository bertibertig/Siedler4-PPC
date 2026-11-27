# Handoff notes (2026-11-27)

For the next session working on S4 PPC. The detailed state lives in `docs/todo.md`
("Start here" and the Phase 5 work list), `docs/findings.md` and `docs/playtest.md`;
this page is only the short version of where things stand and what to watch out for.

## State

- `main` is at `7a013bd`, pushed to `origin`; the working tree has only untracked
  scratch output (`.emu-out-*`, `t5ey-*`), nothing to commit.
- Last published milestone: m5.13 (tag and release). Since then, not yet in a
  milestone:
  - `04ca51c` the tutorial's arrows: the red world cursor (`Tutorial.SetWorldCursor`,
    `retro68/S4Main/Effects.cpp`, CEffects object effect 0x39) and the yellow GUI marker
    (`Tutorial.SetMarker`, dialog 0x39 in `Gui/GameGui.cpp`). PowerBook-verified
    (`06ff1d4`, software renderer).
  - `7d2a7c4` the minimap click (left: camera, right: send the selection) in
    `Main/States/StateGame.cpp`, and the border stones (GfxManager
    `LoadLandscapeObjects` -> GfxEngine `SetIndexBorderstone`/`PutLandscapeObject`, drawn
    in `Engines/GfxEngine/Objects.cpp` `DrawBorderStone`). Host equal to s4ref, QEMU pass;
    **not yet on the PowerBook**.
- Quick regression (`tools/regress.sh quick`) 6/6 pass at `7a013bd` (~19 min).
- The tutorial zoom (`Tutorial.SetZoom`) is analysed and deferred to polish (findings
  "The zoom": the software renderer scales every sprite; the port draws 1:1).

## Next

1. A milestone m5.14 for the arrows, minimap click and border stones: PowerBook
   screenshots (when it is connected), `docs/milestones/m5.14/`, release (memory
   "Milestone docs").
2. Then `docs/todo.md` "Start here" -> **Next**: the rest of "Tutorials 1-12 through"
   (work list item 0.): T6-T12 need the missing Lua functions listed there
   (`Tutorial.SelectNextBuilding` event 0x198, `Vehicles.*`, `Magic.*`,
   `Buildings.GetTarget/IsWorkingArea/GetInhabitantAmount`, `Goods.GetAmountInArea`,
   `Game.IsAreaGreen`, ...). Way of working: read the tutorial's Lua, record an s4ref
   reference, mirror it as a port script, compare the trace, fix, then a `m5-play-tN.txt`
   case in `tests/regress.txt`.

## Testing right now

- **The PowerBook is not connected** (owner, 2026-11-27): test the Mac build in the QEMU
  VM instead, e.g.
  `EMU_AUTOTEST=tests/autotest/<script> EMU_TIMEOUT=600 EMU_OUT_DIR=.emu-out-x tools/os9-emu.sh all`
  (takes >10 min; run it in the background). Note PowerBook checks as still open.
- Host first: `tools/host_run.sh --build-only`, then
  `S4_HOST_SCRIPT=$PWD/tests/autotest/<script> tools/host_run.sh` from an output folder.
- s4ref (the original under Proton on the private display :79), as `tools/ref_trace.sh`
  does it: `tools/s4ref.sh stop; S4REF_RES=800x600 tools/s4ref.sh start`, wait 25 s,
  3 x `tools/s4ref.sh key Escape` (3 s apart), then `tools/s4ref.sh run <ref script>`;
  shots land in `.s4ref-out/`.

## Pitfalls seen this session

- `tools/host_run.sh` rebuilds before every run, so editing sources while
  `tools/regress.sh` runs breaks the later cases (link errors show up as FAIL after 1 s).
  Don't edit `retro68/` during a regression run.
- `re/symbols/functions.csv` is not sorted by address across modules (S4_Main, the DLLs,
  then S4_Main again): edit rows in place, never re-sort the file.
- The port's game Gfx files are registered late (`EnableGameFiles` in `LoadMapObjects`),
  later than the original's reload callback expects; anything that reads file 5 etc. at
  landscape start sees nothing (that is why `LoadLandscapeObjects` is also called after
  `LoadMapObjects`).
- In s4ref the first "Weiter!" click of T5 in `ref-shot-minimap.txt` advanced the text,
  in the port it only turns the GUI's input on; not looked into (the scripts that matter
  use five clicks).
- The port's picture is one pixel right of s4ref's (minimap shot and key-scrolled marker
  shot alike); noted for polish, not the cause of any test difference so far.
- Playtest checklist: every change gets an item in `docs/playtest.md` section 6 with its
  commit hash; bugs from the owner come as GitHub issues labelled `playtest`.
