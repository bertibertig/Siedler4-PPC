# m5.11 — The animal ranch, ageing fields and the resource map (2026-11-05)

![PowerBook: Tutorial 5 at tick 8360](powerbook-tutorial5-tick8360.png)

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Build: `retro68/build-german-debug`.
  Script: `tests/autotest/m5-trace-t5-8k.txt` (new, 8360 ticks, result=pass).
  Reference `.s4ref-out/t5-8k-trace.txt` (new, s4ref with `tests/autotest/ref-trace-t5-8k.txt`,
  8361 ticks without input; its first 4135 ticks equal the m5.10 reference), `t1-trace.txt`.
- Verified on the PowerBook, Tutorial 5: the original's lines, seed and counter for all
  8360 ticks (m5.10: lines for ticks 1-3936). The PowerBook trace is the host's. New work in
  those ticks:
  - The smiths put down what they made (before, the weaponsmith put his iron bar back).
  - The animal ranch is a building kind of its own: the pig ranch fills its pen and puts
    pigs on its pile itself; the donkey ranch sends donkeys out (reconstructed, not reached
    in Tutorial 5).
  - Ripe fields left alone age: the ground pass gives a field a copy of its own that
    withers, and clears the tile at the last stage; objects 0xC1-0xD0 leave their tiles.
  - The AI's resource map is counted again every 48 ticks; the animals choose their ways
    by its tree counts.
- Tutorial 1 unchanged on the host: 967 ticks with the original's seed and counter,
  the one different line at tick 712 (only with `--strict`).
- Stand-ins and not yet:
  - The ranch's +0x9C/+0x9E (picture only)
  - The resource map's 3x3 sums (0x0050E430) and its update when a tile's objects change
    (PostAIEvent type 2; Tutorial 5 posts none)
  - The rest of the AI's update (0x0050AFC0)
  - From m5.10: the tree's fall sound, a free worker whose target is gone, the small
    temple's statistic, the plants' faster growth, the woodcutter's and farmer's small steps
    not drawn
- Not verified:
  - Pictures against s4ref (no reference shot of the same moment)
  - Ticks beyond 8360 and games with player input
  - Tutorial 1 and the timing on the PowerBook (not run for this milestone)
  - The hardware renderer and Mac OS 8.6
