# m5.3 — Tutorial 1: wild animals, 16 ticks equal to the original (2026-11-04)

| PowerBook: a boar, tick 2000 | PowerBook: a rabbit at the coast, tick 2000 |
|---|---|
| ![boar](powerbook-tutorial1-boar.png) | ![rabbit](powerbook-tutorial1-rabbit.png) |

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555,
  software renderer. Build: `retro68/build-german-debug`. Scripts:
  `tests/autotest/m5-trace-t1.txt`, `tests/autotest/m5-animals-t1.txt`,
  `tests/autotest/m5-soldiers-perf.txt` (all result=pass). Compared with
  `tools/compare_trace.py`, reference `.s4ref-out/t1-trace.txt` (s4ref, Proton).
- Verified on the PowerBook: ticks 1-16 of Tutorial 1 start with the original's
  seed and counter (m5.2: 1 tick); the first animals have the original's type, tick
  and delays. The entity table at tick 2000 (57 animals) is byte for byte the host's.
- What runs now: `CAnimalMgr` (Animals.cfg, a spawn try per tick on a random block,
  the land's limit), `CLandAnimal` (standing, nibbling, walking, staying on its land,
  fleeing, drawn with the steps' interpolation), the AI's resource map per 16x16
  block as far as the animals read it, the entities' lists per block, `Kill`
  with the deferred delete, `<NAME>` values in config files.
- Fixed from m5.2: the define table. `make_exedata.py` paired each name with the
  next entry's value and stopped before the jobs, the job parts and the goods, so no
  `JOB_*` of `JobInfo.xml` resolved and the job lists were empty. m5.2's README said
  they ran; they did not. They are read now, which brought part of this progress.
- Not yet equal: tick 15 of the reference sends `SetEvent(): id 408, event 21` (a
  carrier's order for pile 411), the economy's transport, which is not in the port;
  tick 17 then differs by one number. Pile 416 is still missing, so the animals' ids
  are one lower than the reference's (416 instead of 417).
- Not verified: the animals' pictures against s4ref (no reference screenshot of the
  same animal; past tick 16 the two games differ anyway). Fleeing and dying were not
  seen happening. Not measured: performance (debug build, no profile run).
- Not in yet: the ambient effects (butterflies, birds, fish), animal sounds,
  hunting (events), updates of the resource map during the game.
