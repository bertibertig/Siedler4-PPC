# m5.4 — Tutorial 1: the economy's first job, 111 ticks equal to the original (2026-11-04)

| PowerBook: tick 60, the carriers on their way | PowerBook: tick 300, both are diggers |
|---|---|
| ![tick 60](powerbook-tutorial1-carriers-tick60.png) | ![tick 300](powerbook-tutorial1-diggers-tick300.png) |

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555,
  software renderer. Build: `retro68/build-german-debug`. Scripts:
  `tests/autotest/m5-trace-t1.txt`, `tests/autotest/m5-workers-t1.txt`,
  `tests/autotest/m5-soldiers-perf.txt` (all result=pass). Compared with
  `tools/compare_trace.py` and `tools/compare_entities.py`, reference
  `.s4ref-out/t1-trace.txt` and `t1-entities.txt` (s4ref, Proton).
- Verified on the PowerBook: ticks 1-111 of Tutorial 1 start with the original's
  seed and counter (m5.3: 16). All 299 ticks and 8218 trace lines are equal to the
  host's; the entity table at tick 300 (466 entities) too, in all fields.
- What runs now: `CEcoSector` as far as the tools go. At the map's start a sector asks
  for up to 5 builders and diggers as far as tools lie on its piles (here 2 shovels);
  every 16 ticks a free carrier gets event 21 and the nearest pile with a free shovel
  (ticks 15 and 31 like the reference). It walks next to the pile, takes the shovel and
  becomes a digger with the new role, in the sector's list. Piles count as the sector's
  stock, are listed per good, keep reservations and block their tile like the
  original's. Settlers without a class are in the block lists now.
- Compared with the reference, at different ticks (the reference's table is tick 967,
  the port's 300, positions therefore differ): settler types 13 carriers, 5 diggers, 6
  builders, 2 + 1 + 1 others in both; 407 and 408 type 2, both `flags 22001140`.
- Not yet equal: the walks. The port's A* takes other tiles than the original's path
  planner, so carrier 407 waits one tick for 408 at tick 52 where the original's do
  not meet, and people then stand differently; tick 105 builder 396 steps aside in
  the port only, and from tick 112 the numbers differ. The real planner is next.
- Stand-in: one sector per player, the tile's owner decides. The tiling's regions
  that split a player's land into sectors are not reconstructed.
- Not verified: the walk and the shovel's pictures against s4ref (no reference shot of
  the same moment). Not measured: performance (debug build, no profile run).
- Not in yet: transports (0x0049CD00), specialists' requests (0x0049BF80), offering
  piles to transports (0x0041AA00), strike (0x004A1190). Pile 416 is still missing
  (the animals' ids are one lower than the reference's).
