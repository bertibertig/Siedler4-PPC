# m5.12 — The first building: build menu, building site, builders (2026-11-06)

![PowerBook: Tutorial 5 at tick 1700, the small tower finished](powerbook-tutorial5-tower-tick1700.png)

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Build: `retro68/build-german-debug`.
  Script: `tests/autotest/m5-trace-t5-tower-net.txt` (1700 ticks, result=pass): "Weiter!"
  five times, the small tower on the build page, its build order for (128, 191) at the
  reference's tick. Reference `.s4ref-out/t5-tower-trace.txt` (s4ref with
  `tests/autotest/ref-trace-t5-tower.txt`, 14688 ticks).
- Verified on the PowerBook, Tutorial 5 with the tower: the original's lines for ticks
  1-1652, seed and counter for all 1700 ticks. New work since m5.11 in those ticks:
  - The first player input reaches the script; the build menu and the placement markers
    through the GUI; the building under the pointer.
  - The building site: the diggers level the ground; carriers bring boards and stones.
  - The site takes its ground (state 4) when the diggers are done, then the builders come
    (state 5): each to its place from the building's `builderInfo`, 200 work per good.
  - The finished building: "Building nr ... ready", the site's piles are taken away, the
    workers go back to the free list, the tower gets its own role.
- Host (Linux build): the same through the GUI (`m5-trace-t5-tower.txt`): lines equal to
  tick 1652, seed to 1712. Tutorial 5 without input: all 8360 ticks of the m5.11 reference
  equal. Tutorial 1 unchanged: 967 ticks with the original's seed and counter, the one
  different line at tick 712 (only with `--strict`).
- Stand-ins and not yet:
  - The tower's soldier (0x00432C00 and its callees; the next difference, tick 1653)
  - The site's urgent holds (boards, stone, builders; 0x0042CDA0-0x0042CEA0): a stand-in
    that logs "unported" when one is set; nothing sets them yet
  - From m5.11: the ranch's +0x9C/+0x9E, the resource map's 3x3 sums and its updates,
    the rest of the AI's update; from m5.10: the tree's fall sound, the small temple's
    statistic, the plants' faster growth, the workers' small steps not drawn
- Not verified:
  - Placing through the GUI on the PowerBook to the tick (the click lands at the frame's
    tick there, 655 instead of 628, so the trace check uses the script's order)
  - Pictures against s4ref (no reference shot of the same moment)
  - Tutorial 1 and the timing on the PowerBook (not run for this milestone)
  - The hardware renderer and Mac OS 8.6
