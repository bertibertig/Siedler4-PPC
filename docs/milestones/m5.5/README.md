# m5.5 — The real path planner: Tutorial 1 equal to the original for 967 ticks (2026-11-04)

| PowerBook: tick 300 | PowerBook: tick 967 |
|---|---|
| ![tick 300](powerbook-tutorial1-tick300.png) | ![tick 967](powerbook-tutorial1-tick967.png) |

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Builds: `retro68/build-german-debug` (trace), `retro68/build-profile-nolog`
  (timing). Scripts: `tests/autotest/m5-trace-t1.txt`, `tests/autotest/m5-long-t1.txt`,
  `tests/autotest/m5-soldiers-perf.txt` (all result=pass). Compared with
  `tools/compare_trace.py` and `tools/compare_entities.py`, reference
  `.s4ref-out/t1-trace.txt` and `t1-entities.txt` (s4ref, Proton).
- Verified on the PowerBook: all 967 ticks of the reference's Tutorial 1 start with the
  original's seed and counter (m5.4: 111). Without the AI events (`--ignore
  PostAIEvent`), all trace lines are equal except one: tick 712, the original logs settler
  402 without a new registration, the port with one. The host has the same line; PowerBook and
  host traces are equal over the 967 ticks.
- Entity table: on the host at tick 967 all 471 entities equal the reference in kind,
  type, position and slot; only the flags of 382, 383 and 384 differ (the original has
  bit 0x40000000). The PowerBook's table was taken one tick later (968), so it can't be
  compared field by field: it has the same 471 entities and the same three flag
  differences; 10 slots and one animal's position differ, as expected a tick apart.
- What runs now: the regions, links and sectors (`Pathing/TilesAndLinks.cpp`), the
  region planner and local A* (`Pathing/AStarTiling.cpp`), the walking state machine
  (`Pathing/Walking.cpp`) in place of the A* stand-in; blocking through the tiling.
- Pile 416 explained: the original prefers the file `Script\<map>.txt` from `game.lib`
  to the map's script chunk, and Tutorial 1's file adds a pickaxe in `new_game`. The port
  loads it the same way now, for every map.
- Timing (profile build, Tutorial 5 soldiers, median / p95 logic per picture): idle 14.5 /
  29.7 ms, soldiers walking 14.3 / 29.9 ms, walking back 13.8 / 28.4 ms; one walk reached
  139 ms. Median per picture 78 ms, mean compose 38.8 ms, objects 19.0 ms, present 13.8 ms,
  so the 71 ms tick is missed.
  **Slower than m5.1** (median 71 ms; compose ~31, objects ~10, logic ~9-12): walking and
  idle cost the same logic, but which milestone added what has not been measured
  (no profile runs at m5.2-m5.4). Tutorial 5's script error per tick is in these numbers too.
- QEMU (Mac OS 9.2.2): `m5-trace-t1.txt` result=pass, smoke test only.
- Not verified: pictures against s4ref (no reference shot of the same moment), the
  hardware renderer, Mac OS 8.6, players with alliances (planner's cases 3-6).
- Tutorial 5 does not agree yet: 46 entities are missing before the map's buildings
  (the original's counter at the start is 397, the port's 391); probably the
  buildings' piles, the next piece.
- Not in yet: danger cost (flag 0x20), the path of flag 0x80, followers and walk kinds 3/4,
  water blocking (0x00522750, 0x005229C0), block lists 0x0083DC2C, sector splits' effect on
  the economy (`EcoSectorSplit` is empty), transports.
