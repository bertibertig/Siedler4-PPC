# m5.9 — The buildings' work (2026-11-04)

![PowerBook: Tutorial 5 at tick 896](powerbook-tutorial5-tick896.png)

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Builds: `retro68/build-german-debug` (traces), `retro68/build-profile-nolog`
  (timing). Scripts: `tests/autotest/m5-trace-t5-896.txt` (new, 896 ticks),
  `tests/autotest/m5-long-t1.txt`, `tests/autotest/m5-soldiers-perf.txt` (all result=pass).
  Reference `.s4ref-out/t5-trace.txt`, `t1-trace.txt` (s4ref, Proton).
- Verified on the PowerBook, Tutorial 5: the original's seed, counter and lines for all
  896 ticks of the reference (m5.8: seed for 300, lines for 253). As at m5.7, the
  reference's updates without a registration line count as equal. Work running in those
  ticks:
  - The grain farm sows fields (SEARCH_GRAIN_SEED_POS; the plants grow).
  - The forester plants trees.
  - The tool and weapon smiths choose their product by the sector's orders and
    percentages.
  - The coal mine eats, tries its spiral and keeps its hit history.
  - Carriers wear paths into the grass and the paths fade again (GfxEngine's ground change).
- Tutorial 1 unchanged on the PowerBook: 967 ticks with the original's seed and counter,
  and the one different line at tick 712.
- Timing (profile build, Tutorial 5 soldiers):
  - Whole picture: **70.1 ms** median, p95 86.4 ms (m5.8: 70.75 ms, p95 82.6 ms).
  - Logic: 2.0 ms median, 9.25 ms p95.
  - The p95 rose because of 10 pictures of ~120 ms. In them a ground change redraws the
    whole landscape; a partial redraw is on the todo list.
- Stand-ins and not yet:
  - Harvesting ripe fields (0x00411B20, 0x0040FC10)
  - Felling grown trees (0x0040EA10)
  - The player's tool orders
  - The mines' AI bonus (assumed 0) and message 0x9DE
  - The free worker's event 9
  - The healer house (type 0x1B)
- Not verified:
  - Pictures against s4ref (no reference shot of the same moment)
  - Ticks beyond the 896 of the reference
  - The other tribes' mines and plants beyond reading them
  - The hardware renderer and Mac OS 8.6
