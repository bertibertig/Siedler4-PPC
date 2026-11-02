# m5.1 — Tutorial 5: soldiers walk on orders, steady game loop (2026-11-02)

| PowerBook, software: soldiers boxed and sent | PowerBook, software: arrived, formed up |
|---|---|
| ![walk](powerbook-tutorial5-sw-walk.png) | ![arrived](powerbook-tutorial5-sw-arrived.png) |

| PowerBook, software: sent back | PowerBook, hardware (RAVE) landscape: walking |
|---|---|
| ![back](powerbook-tutorial5-sw-back.png) | ![hardware](powerbook-tutorial5-hw-walk.png) |

- Machine: PowerBook G3 Lombard (333 MHz, ATI Rage LT Pro 8 MB),
  Mac OS 9.2.2, 800x600 RGB555. Build: `retro68/build-german-debug`,
  commit e485b3d. Script: `tests/autotest/m5-soldiers-perf.txt`
  (result=pass in both modes; hardware with `Config/GameSettings.cfg`
  `LandscapeHardware = 1`, `TextureQuality = 1`).
- What runs: Tutorial 5's 12 soldiers and squad leader are boxed with the
  left button and sent with a right click (message 0x1396 through the
  logic tick). They walk to the target, form up and walk back
  (CSoldierRole, CWarriorBehavior, the walking animation; the path is
  still an A* stand-in, not the original's planner).
- Game loop as the original's (0x004C54A0): one logic tick per 71 ms,
  pictures drawn while ahead, the rest slept away, pictures skipped when
  behind, no ticks dropped.
- Stutter fixed: the event pump handed the CPU to RumpusFTP for 140-270
  ms about every quarter second (27 % of the game's time). It now yields
  every 10 s (`yield_ticks` in `options.cfg`).
- Timing (profile build, same script, median / p95 per picture):

  | | before (5b1236c) | m5.1 software | m5.1 hardware |
  |---|---|---|---|
  | pictures per second | 7.8-13 | 12.5-14 | 12.4-14 |
  | per picture | 60-70 / 330-366 ms | 71 / 78-83 ms | 71 / 77-82 ms |
  | spread (stdev) | 67-103 ms | 5.6-8.2 ms | 5.0-7.8 ms |

  Per picture: compose ~31 ms, objects ~10, present ~13, logic ~9-12;
  about 10 ms are slept per tick.
- Not compared pixel by pixel with s4ref (moving soldiers; s4ref showed
  the same order working in Tutorial 5, findings "Moving settlers").
- Not yet: the original's path planner and sectors, the walking speed
  checked against s4ref, selection markers, fights; more than one picture
  per tick (scrolling) needs cheaper pictures; Tutorial 5's script error
  every tick.
