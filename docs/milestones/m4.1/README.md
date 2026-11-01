# m4.1 — Tutorial 1 in game, software mode (2026-11-01)

| Original (s4ref, 800x600) | PowerBook G3 |
|---|---|
| ![s4ref](s4ref-tutorial1.png) | ![PowerBook](powerbook-tutorial1.png) |

Comparison (Windows | PowerBook | differences):
![Tutorial 1](compare-tutorial1-side.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Build: `retro68/build-german-debug` (commit of this milestone).
- Script: `tests/autotest/m4-tutorial1.txt` (result=pass): main menu ->
  Einzelspieler -> Tutorial -> Tutorial 1. s4ref ran the same clicks.
- What is in the picture: the software landscape (Landscape.cpp), the
  game GUI with minimap, build page and the tutorial's text window from
  the map's Lua script, and now the map's objects: trees, stones and
  decoration (chunk 6), the guard tower with its front wall, door,
  soldiers and flag (chunk 8, CBuilding / CMilitaryBuildingRole), the
  settlers (chunk 7) and the piles of goods (chunk 9), drawn by the
  reconstructed object pass of GfxEngine (0x18C11BB0 with the object,
  settler and building drawers).
- PowerBook = host build in 96.8 % of the pixels (the rest: animation
  frames). Against s4ref 34.5 %: every object stands at the same place
  with the same picture, the differences are the landscape rasterizer
  (not pixel-exact yet), the settlers' directions and the trees' frames
  (the game logic's random seed is not identified yet), the missing
  animals, and the tower's banner (white instead of the player's emblem).
- Timing on the PowerBook (debug build): map objects load in 3.2 s (Gfx
  files 5 and 20 read the first time); in game about 350 ms per frame
  because the whole screen is composed every frame now. To be measured
  and optimised with s4-profile.
- Not yet: hardware renderer (m4.2), walking/working settlers, animals,
  building sites, input in game.
