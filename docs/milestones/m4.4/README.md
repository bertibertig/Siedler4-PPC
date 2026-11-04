# m4.4 — Random maps, edit fields, the GOG products (2026-11-04)

| Original (s4ref, code 94CQHO30) | PowerBook G3, software |
|---|---|
| ![s4ref](s4ref-random.png) | ![PowerBook](powerbook-random.png) |
| ![s4ref](s4ref-settings.png) | ![PowerBook](powerbook-settings.png) |
| ![s4ref](s4ref-game.png) | ![PowerBook](powerbook-game.png) |

Main menu with Add On and Mission CD:

| Original | PowerBook |
|---|---|
| ![s4ref](s4ref-menu.png) | ![PowerBook](powerbook-menu.png) |

Comparison of the random map screen (Windows | PowerBook | differences):
![random map](compare-random-side.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Build: `retro68/build-german-debug`. Script:
  `tests/autotest/randommap.txt` (result=pass); s4ref ran the same steps.
- What is new since m4.3:
  - Territories: owners, tower claims, the border in the fog and on the
    minimap; player colours in the lobby.
  - Random maps: the "?" button of the map list, size, mirror, land,
    resources, seed and the 8 character code, the preview, Start -> game
    settings -> game on the generated map (MapGenerator, the holder and
    host of S4_Main).
  - Edit fields work: focus, cursor, typing, Backspace, Delete, the arrows
    (game name, seed, code).
  - The products of a GOG install (Mission CD, Add On) are recognized: the
    main menu's ten buttons, the add-on's maps in the list. Their campaign
    screens are not there yet (Phase 7).
- Pixels against s4ref (PowerBook = host 100 % in the menus): menu 98.71 %,
  single player 99.66 %, map list 97.08 %, random map 97.85 %, game settings
  98.29 %; the rest are glyph edges, the player name and the mouse pointer.
  Preview pixels equal. Front-end walk with products: 97-99.7 %, briefing
  91.72 % (Wine's text, as in m3.6).
- Game 34 %, as in m4.3 (texels), and more here: the landscape's heights and
  the starts are equal, but s4ref's rocks, trees and part of its rivers
  differ, and the start settlers stand in a block where the original's
  spread out (roles, Phase 5). The generator is byte-equal to the DLL in the
  oracle; s4ref runs Wine's msvcrt.dll, whose `pow` most likely causes the
  difference (not proven; needs real Windows, polish list, findings "Random
  maps compared").
- Other acceptance runs of this build: PowerBook `m3-frontend`,
  `m4-tutorial1`, `m4-tutorial1-hw` (RAVE landscape), `m4-scroll`,
  `m4-freegame` all pass; QEMU (software) `m4-tutorial1` passes, the first
  emulator run of the game. The released binary was relinked after these
  runs from the same sources and passed `randommap` in QEMU; the PowerBook's
  LaunchAPPLServer had stopped answering by then (docs/todo.md).
- Phase 4 closes with this milestone. Not done: hardware objects
  (`ObjectHardware`, off by default in the original too), moved to Phase 8;
  see docs/plan.md.
