# m5.13 — Tutorials 1-5 played to their end; playtests (2026-11-27)

![PowerBook: Tutorial 5 won, the eye catchers and the friendly settlement](powerbook-tutorial5-won.png)

![PowerBook: Tutorial 2's end text](powerbook-tutorial2-end.png)
![PowerBook: Tutorial 4, the weaponsmith's production window at the end](powerbook-tutorial4-end.png)

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Build: `retro68/build-german-debug`.
- Verified on the PowerBook, each from the tutorial menu to "Beenden!" (`TUT_END` in the
  log, `result=pass`), with F12 between the steps:
  - Tutorial 1 `tests/autotest/m5-play-t1.txt` (153 s): wood and stone economy
  - Tutorial 2 `m5-play-t2.txt` (157 s): the priest walks to the holy place
  - Tutorial 3 `m5-play-t3.txt` (298 s): hunter, farm, mill, bakery, slaughterhouse,
    waterworks, animal ranch
  - Tutorial 4 `m5-play-t4.txt` (410 s): geologists from the settler menu, mines,
    smelters, tool and weapon smiths with their production orders
  - Tutorial 5 `m5-trace-t5-eyecatchers.txt` (2026-11-09, debug build of `36aff39`): all
    30403 ticks equal to the original's trace (`.s4ref-out/t5-eye-trace.txt`), the towers,
    the demolish, the pioneers, the lookout tower, the eye catchers, the win
- Host: the same four play scripts reach `TUT_END`; Tutorial 1's 967 reference ticks and
  Tutorial 5's pioneers (13990 ticks) stay equal to the original (`tools/regress.sh quick`).
- New since m5.12: the tower's soldier, the stonecutter in the new land, the demolish
  through the building window, the pioneers and the settler menu, the lookout tower, the
  eye catcher bar, `Tutorial.Won`/`Exit`, the hunter, the priests' walking, the geologist,
  the production window, F12 and Numpad 1-6, the tutorial list after "Beenden!".
- Playtests (docs/playtest.md): `tools/playtest.sh` builds the newest version and boots it
  in its own QEMU image; the player's input is recorded as a replayable script
  (`record_input=1`, `S4INPUT.txt`); bugs go to GitHub issues (label `playtest`);
  `tools/regress.sh` is the automatic suite. Tested in QEMU: boot to the main menu, a click
  recorded in game coordinates, the session collected.
- Not yet / not verified:
  - The tutorials' red arrow and markers (`Tutorial.SetWorldCursor`, `SetMarker`) are not
    drawn, nor the zoom ([the bakery step without its arrow](powerbook-tutorial3-bakery.png));
    a human player has to find the places without them. Next.
  - Five marker spots are refused by the port's placement (T1 stonecutter, T3 bakery,
    T4 gold mine, stone mine, iron smelter); the scripts build one tile off.
  - Tutorials 1-4 have no s4ref reference of these runs (only "plays to the end"), T6-T12
    lack Lua functions (docs/todo.md).
  - The hardware renderer and Mac OS 8.6.
