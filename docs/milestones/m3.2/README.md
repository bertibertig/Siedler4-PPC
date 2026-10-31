# m3.2 — The mouse pointer (2026-10-31)

PowerBook G3, main menu with the pointer over "Einzelspieler":
![menu](powerbook-menu-pointer.png)

Single player screen, pointer over the "hard" difficulty:
![single](powerbook-single-player-pointer.png)

Enlarged (hover, top-left corner, bottom-right corner, single player):
![zoom](pointer-zoom.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555. Builds:
  `retro68/build-german-debug` (pictures), `retro68/build-profile`
  (measurement).
- The pointer is the original's: GfxEngine.dll's 36 monochrome 32x32
  Windows cursors, extracted from the user's own DLL at bundle time
  (`tools/make_cursors.py` -> `S4Cursors.dat`), selected by the
  reconstructed `IGfxEngine::SetCursorShape` (shape 0, the arrow, in the
  menus) and drawn as Windows does (screen AND mask XOR image) with its
  hot spot.
- Drawn in software by the shell (`Platform/cursor.c`, `sdl.c`): into
  each picture while it goes to the screen, then taken out again, so the
  game's surfaces never contain it; mouse moves between pictures copy
  only its old and new 32x32 squares.
- Scripts: `tests/autotest/m3-pointer.txt` (pass; shots with
  `pointer`), `m3-single-player.txt` unchanged: pictures without the
  pointer still match s4ref 100 % outside the titles (the s4ref
  screenshots contain no pointer either).
- Cost (`tests/autotest/m3-pointer-perf.txt`, profile build, 60 moves):
  0.43 ms per pointer move between pictures (zone `pointer`, 61 calls),
  drawing it into a picture is a 32x32 loop inside `present`.
- Not checked: the screen itself (no Cam Link capture this time); the
  pictures are the ones presented, pointer included.
