# m5.2 — Tutorial 1: the map's start draws the same random numbers as the original (2026-11-04)

| PowerBook: Tutorial 1 after 300 ticks, door and tower soldiers in the logic | PowerBook: Tutorial 5, soldiers sent, carriers standing and stepping aside |
|---|---|
| ![tutorial 1](powerbook-tutorial1-tick300.png) | ![tutorial 5](powerbook-tutorial5-arrived.png) |

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555,
  software renderer. Build: `retro68/build-german-debug`. Scripts:
  `tests/autotest/m5-trace-t1.txt`, `tests/autotest/m5-soldiers-perf.txt` (both
  result=pass). Compared with `tools/compare_trace.py`, reference
  `.s4ref-out/t1-trace.txt` (s4ref, Proton).
- What is verified on the PowerBook: tick 1 of Tutorial 1 starts with the
  original's seed 0x412B2B54 and counter 249 (before this milestone: 0x0CA23163,
  220), so all 249 random numbers of the map's start agree in order and use. The
  Mac's trace is line for line the host's for all 300 ticks the host ran.
- Correction (m5.3): the job lists did not run: the define table lacked the `JOB_*`
  names, so `GameData\JobInfo.xml` gave none; only the default lists per type were
  there.
- What runs now: the order role, slot,
  settler of 0x004551D0, the roles' constructors and first goals (carrier, digger,
  builder, free worker, soldier), a building's door as a hidden settler, tower
  soldiers with their look-out updates, the ground a building takes, the walkers'
  tile flags, piles' updates, the walkers' stepping aside (0x00524700), the ground
  update of 0x004B2DE0 in Logic::Update.
- Not yet equal: tick 2 starts at counter 281 instead of 283: `Animal::Update`
  (0x00415E80) draws two numbers per tick, and animals are not in the port. One pile
  of the reference (id 416, tile 108/82) has no source in the port yet (not in the
  map's chunk 9 and not in the script), so its update list's CRC differs from
  there on; it draws nothing. Ticks that agree: 1 of 299.
- Not measured: performance of this build (debug build, no profile run).
