# m5.6 — Tutorial 5 starts like the original (2026-11-04)

![PowerBook: Tutorial 5 at tick 300](powerbook-tutorial5-tick300.png)

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Builds: `retro68/build-german-debug` (traces), `retro68/build-profile-nolog`
  (timing). Scripts: `tests/autotest/m5-trace-t5.txt`, `tests/autotest/m5-long-t1.txt`,
  `tests/autotest/m5-soldiers-perf.txt` (all result=pass). Reference
  `.s4ref-out/t5-trace.txt`, `t1-trace.txt` (s4ref, Proton).
- Verified on the PowerBook, Tutorial 5: the start's lines the reference kept (the last 361
  of Init, without AI events; its ring loses the earlier ones) are equal, the game enters tick
  1 with the original's seed and counter (397, was 391), and ticks 1 and 2 are equal
  line by line with all the update lists' CRCs. Seed and counter hold for ticks 1-4.
  Those CRCs cover the update lists of the whole start, also the part the ring lost.
- From tick 3 the original's buildings call their workers (events 22, 23), from tick 4
  carriers change their job. That economy is not in yet, so ticks from 3 differ.
- Tutorial 1 unchanged on the PowerBook: 967 ticks with the original's seed and counter,
  the one line of tick 712. Entity table at tick 967 on the host as at m5.5 (three flags).
- What runs now: the working buildings make their piles (`buildingInfo.xml`, 0x00444070
  and the others), the marketplace of Tutorial 5's script stands, `Goods.Amount` and
  `Game.LocalPlayer` exist, house workers (role kind 4) stand and draw like the
  original's. One draw per AI settlement stands in for the AI's start.
- Timing (profile build, Tutorial 5 soldiers, median / p95 per picture): logic idle 2.5 /
  12.3 ms, walking 2.5 / 8.4 ms, back 2.5 / 8.6 ms; the whole picture **70.5 ms** median
  (m5.5: 78 ms, m5.1: 71 ms), 11.0 pictures per second. The script error of every tick
  was most of m5.5's logic time (14.3 ms median then): it came from the missing
  `Goods.Amount`. Compose 39.9 ms and objects 19.1 ms stay above m5.1's (~31, ~10), cause
  not measured.
- Stand-ins: the working buildings have no work, their update only keeps the first
  rhythm (the original's differs once they work); `Goods.Amount` sums the sectors' stock,
  the original reads a statistics table (0x004B8F00); drawn as eye catchers.
- Not verified: pictures against s4ref (no reference shot of the same moment), Tutorial 5
  with the reference's orders, hardware renderer, Mac OS 8.6, `StartAIDraws`' rule beyond
  this map (AI slots owning something; Tutorial 5 has two slots and one draw).
