# m5.8 — The transports (2026-11-04)

![PowerBook: Tutorial 5 at tick 300](powerbook-tutorial5-tick300.png)

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Builds: `retro68/build-german-debug` (traces), `retro68/build-profile-nolog`
  (timing). Scripts: `tests/autotest/m5-trace-t5.txt`, `tests/autotest/m5-long-t1.txt`,
  `tests/autotest/m5-soldiers-perf.txt` (all result=pass). Reference
  `.s4ref-out/t5-trace.txt`, `t1-trace.txt` (s4ref, Proton).
- Verified on the PowerBook, Tutorial 5: the original's seed and counter for all 300 ticks
  of the script (was 1-64). The lines of ticks 1-253 are equal (was 1-62), with the
  reference's updates without a registration line counted as equal, as at m5.7. In them
  the input piles ask their sector for goods every 31 ticks. Every 16 ticks the sector
  sends carriers by the original's transport priorities and Transport.cfg's distribution
  (first pair at tick 63). The carriers take a good from a pile, carry it to the building's
  input pile and walk back.
- Also in: animals flee from soldiers. The soldiers were not in the block lists the animals
  search, so at tick 96 an animal next to one did not run (seed different from tick 97 before).
- Tick 254 is the next difference: a building at work (state 3) sends its worker event 5,
  the start of the production. That is the next piece.
- Tutorial 1 unchanged on the PowerBook: 967 ticks with the original's seed and counter,
  the one line of tick 712. Entity table at tick 967 on the host as at m5.5 (three flags).
- Timing (profile build, Tutorial 5 soldiers): the whole picture **70.75 ms** median, p95
  89.75 ms, 11.0 pictures per second (m5.7: 71.0 ms); logic 2.0 ms median, 8.0 ms p95.
  Compose 39.4 ms and objects 18.6 ms as before.
- Stand-ins and not yet: output piles offering goods (0x0049D980, 0x0041AA00, 0x0041C1D0),
  storages (0x0049B360), merging requests when a sector takes over another, the script's
  transport event 0x0047E050, carrier goal 0x14 and its other events; a building at work
  still only updates every 31 ticks.
- Not verified: pictures against s4ref (no reference shot of the same moment), the entity
  table of Tutorial 5 against the original, the Viking, Maya and Trojan priorities beyond
  reading them, hardware renderer, Mac OS 8.6.
