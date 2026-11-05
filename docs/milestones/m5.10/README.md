# m5.10 — Felling, harvest and the small temple (2026-11-05)

![PowerBook: Tutorial 5 at tick 4135](powerbook-tutorial5-tick4135.png)

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Builds: `retro68/build-german-debug` (traces), `retro68/build-profile-nolog`
  (timing). Scripts: `tests/autotest/m5-trace-t5-long.txt` (new, 4135 ticks),
  `tests/autotest/m5-long-t1.txt`, `tests/autotest/m5-soldiers-perf.txt` (all result=pass).
  Reference `.s4ref-out/t5-long-trace.txt` (new, s4ref with
  `tests/autotest/ref-trace-t5-long.txt`, 4135 ticks without input), `t1-trace.txt`.
- Verified on the PowerBook, Tutorial 5: the original's lines for ticks 1-3936 and its seed
  and counter up to tick 4030 (m5.9: 896 ticks, the end of the old reference). The PowerBook
  trace is the host's. New work in those ticks:
  - Woodcutters fell trees: the strokes, the fall, the trunk cut up and carried home, the
    stump fading away (the tree's stages 4-10, the footprint freed).
  - Farmers harvest ripe fields, which then wither and disappear.
  - Grown trees and ripe fields go back to their type's shared pool.
  - The temple servant enters the small temple and starts its work.
- First difference: tick 3937, a carrier's transport goes to another pile (518 in the
  original, 523 in the port): the transports' choice of destination, next on the list.
- Tutorial 1 unchanged on the PowerBook: 967 ticks with the original's seed and counter,
  the one different line at tick 712.
- Timing (profile build, Tutorial 5 soldiers, in the game): **70.5 ms** median per picture,
  p95 88.6 ms (m5.9: 70.1 ms, p95 86.4 ms); logic 2.0 ms median, 10 ms p95.
- Stand-ins and not yet:
  - The tree's fall sound (0x60)
  - A free worker whose target is gone or who got no good
  - The small temple's statistic (0x004B7430)
  - Faster growth of plants (flag 0x100000)
  - The woodcutter's and farmer's small steps around the tree or field are computed but not
    drawn (the settler stays on its tile)
- Not verified:
  - Pictures against s4ref (no reference shot of the same moment)
  - Ticks beyond 3936
  - The hardware renderer and Mac OS 8.6
