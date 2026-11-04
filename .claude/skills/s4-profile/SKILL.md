---
name: s4-profile
description: Measure S4 PPC performance on the real Mac OS 9 PowerBook with the built-in s4prof frame profiler (S4_PROFILE build, S4PROF.csv, tools/s4prof_report.py), compare runs, and judge results against the 604/120 target budget. Use for any performance question, before and after optimizations, and when adding new screens or SGP subsystems.
---

# Profiling S4 PPC on Mac OS 9

## Rules

- Numbers only count when measured on the real PowerBook G3 (Mac OS 9.2.2).
  Emulators (QEMU, SheepShaver, DingusPPC) do not model PPC cache, bus or
  QuickDraw timing; use them only to check that the profile build runs.
- Always compare like with like: same build type, same `options.cfg`, same
  scene, same display depth (log line `window surface format`), AC power,
  no other apps open on the Mac.
- Keep a baseline CSV per scene in `retro68/perf-baselines/` (git-ignored)
  named `<scene>-<commit>.csv`.

## Profiler pieces

- `retro68/Platform/s4_prof.c/.h` (from JA2's ja2_prof.c): compiled in
  with `-DS4_PROFILE=ON` (`retro68/build-profile`); otherwise every call
  compiles away. A frame is the time between two pictures shown (the
  shell's Present), not a main-loop iteration. Time base = PPC `mftb`, calibrated against
  `Microseconds()` at startup (601 falls back to `Microseconds()`).
- Zones (planned, inclusive; nested zones count inside their caller):
  `events`, `logic` (simulation ticks), `ai`, `path`, `render`
  (GfxEngine landscape + objects), `gui`, `blit` (DirectDraw Blt/BltFast),
  `present` (scaling/conversion + SDL update/CopyBits), `audio` (Miles
  layer), `mp3` (minimp3), `video` (Bink decode), `file` (gfx cache
  misses), `idle`, plus `frame`.
- Markers: `S4_PROF_MARK("name")` at screen transitions (main_menu, map_load,
  game, intro). Add one for each new screen.
- New subsystem? Wrap its per-frame entry in `S4_PROF_BEGIN/END` with an
  existing zone, or add a zone to the enum and to `gZoneNames`.
- Memory: `FreeMem()` sampled every 30 frames; `min_free_kb` in the CSV.
- `yield`: each WaitNextEvent that hands the CPU to other processes (SDL
  patch 0003, every `yield_ticks`, default 600). Long `events` frames are
  usually this zone. Profile builds log every process with its
  `processActiveTime` at start and end (`process:` lines in
  S4PPC-Debug.log): the difference shows who took the time (RumpusFTP in
  2026-11; findings "Game loop and yields").

## Options (`options.cfg` beside the app)

```
profile_frames=600     # quit cleanly after N frames (0 = until user quits).
                       # Uncapped idle frames now take ~0.1 ms, so prefer
                       # profile_frames=0 with an autotest script that sets
                       # the scene and quits (tests/autotest/menu-idle.txt)
profile_label=menu     # tag stored in the CSV
# not yet implemented: profile_uncapped, skip_intros, show_fps
```

## Renderers

Measure the software and the hardware renderer on the same scenes and
builds (`profile_label=<scene>-sw` / `<scene>-hw`); hardware numbers exist
only from the PowerBook (emulators have no 3D). Phase 8 picks the default
renderer from these pairs.

## Workflow

1. Build: `cmake -S retro68 -B retro68/build-profile -G Ninja
   -DCMAKE_TOOLCHAIN_FILE=$TC -DS4_INSTALL_DIR=... -DS4_LANGUAGE=german
   -DS4_DEBUG_BUILD=ON -DS4_PROFILE=ON && cmake --build retro68/build-profile`
2. Run it through machw.py (`mac-hw-test`), which uploads the options, deletes the
   old outputs, runs the app connected until it quits and fetches the CSV:
   `python3 tools/machw.py autotest tests/autotest/m4-game-perf.txt --build
   retro68/build-profile --out .hw-out/<scene> --set profile_label=<scene>`
   (scripts in tests/autotest/, e.g. m5-soldiers-perf.txt). Not the MCP's
   `execute_binary`: it drops the connection after 45 s and the Mac's port
   closes for minutes. With `profile_frames` set the app exits by itself.
3. The CSV is `<out>/S4PROF.csv`.
4. `python3 tools/s4prof_report.py <csv> --budget-ms 33` or
   `python3 tools/s4prof_report.py <baseline.csv> <new.csv>`.
5. Report mean/p95 per zone and the delta against the baseline.

## Budgets

The minimum target is a G3 at ~300 MHz with 128 MB (AGENTS.md, to be
confirmed in Phase 8); the test machine is a G3 333 MHz, so its numbers are
close to the target. For a slower approximation, disable the L2 cache
(see below).

- Judge busy time (`frame` minus `idle`) with the uncapped run.
- Settlers IV simulates at a fixed tick rate and renders as fast as it
  can; judge both the tick time (`logic`+`ai`+`path`) and the frame time.
  Budgets per scene (menu, early game, late game with many settlers) are
  set in Phase 8 from the first PowerBook measurements.
- For a closer approximation, disable the L2 cache in the PowerBook's
  control panel for a run and label it (`profile_label=menu-noL2`).

## Deeper analysis

When a zone is too slow and the cause is not obvious, add finer
`S4_PROF_BEGIN/END` pairs around the suspect calls in that zone (temporarily
reuse a zone id) rather than guessing; remove them afterwards.

## Status (2026-10-30)

Taken over from Mana PPC; the profiler (`retro68/Platform/s4_prof.c`) is
ported in Phase 1 together with the platform layer.
