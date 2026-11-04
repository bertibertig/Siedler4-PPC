# m5.7 — The buildings call their workers (2026-11-04)

![PowerBook: Tutorial 5 at tick 300](powerbook-tutorial5-tick300.png)

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Builds: `retro68/build-german-debug` (traces), `retro68/build-profile-nolog`
  (timing). Scripts: `tests/autotest/m5-trace-t5.txt`, `tests/autotest/m5-long-t1.txt`,
  `tests/autotest/m5-soldiers-perf.txt` (all result=pass). Reference
  `.s4ref-out/t5-trace.txt`, `t1-trace.txt` (s4ref, Proton).
- Verified on the PowerBook, Tutorial 5: seed and counter of the original for ticks 1-64
  (was 1-4); the lines of ticks 1-62 are equal except where the reference's update
  of a settler has no registration line (next paragraph). In them 21 buildings call their
  workers at tick 3, free workers and carriers get events 1, 22 and 23, carriers change
  their type at once or after fetching their tool from a pile, everyone walks to the door,
  the first worker enters at tick 58 and the building's piles get event 8. The residences
  make their carriers and the enemy's big temple its priest, both from tick 32.
- The reference's lines without registration: after three one-tick waits on the way, the
  original's update shows `LogicUpdate(): id` and no registration, though the next update
  comes as the port's does and the seed stays equal. Tutorial 1's one line at tick 712 is the
  same thing. The comparison of the milestone treats the two forms as equal; the cause in
  the original is not known.
- Tick 63 is the first real difference: the piles' goods requests send carriers off (event
  10). Those transports are the next piece.
- Tutorial 1 unchanged on the PowerBook: 967 ticks with the original's seed and counter,
  the one line of tick 712. Entity table at tick 967 on the host as at m5.5 (three flags).
- Timing (profile build, Tutorial 5 soldiers): the whole picture **71.0 ms** median, p95
  90.5 ms, 11.0 pictures per second (m5.6: 70.5 ms); logic 2.0 ms median, 10.3 ms p95. The
  run is the same script as m5.6's and now has walking workers in it. Compose 39.3 ms and
  objects 17.8 ms as before.
- Stand-ins: a building at work (state 3) only updates every 31 ticks; workers have only the
  way into the house, no work; a priest only waits. The input piles do not ask for
  goods yet. Not yet: the messages "no carrier" and "no tool", the settlers' limit of
  a residence, the piles' flag 0x10 at the worker's arrival, and the residence's and
  temple's statistics.
- Not verified: pictures against s4ref (no reference shot of the same moment), the
  entity table of Tutorial 5 against the original, gather huts, farms and mines beyond
  what Tutorial 5's trace shows up to tick 62, hardware renderer, Mac OS 8.6.
