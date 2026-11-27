# m5.14 — The tutorials' arrows, the minimap click, the border stones (2026-11-27)

![PowerBook: Tutorial 5, the red arrow over the marked place, the yellow arrow on the small tower's button, the placement markers](powerbook-tutorial5-arrows.png)

![PowerBook: Tutorial 5 after the second minimap click, the border stones along the territory](powerbook-minimap-borderstones.png)

![s4ref | PowerBook | differences: the camera after the first minimap click](s4ref-vs-powerbook-minimap.png)

- Machine: PowerBook G3 Lombard (333 MHz), Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Build: `retro68/build-german-debug`.
- Verified on the PowerBook:
  - The tutorial's arrows (`04ca51c`; PowerBook run `06ff1d4`): the red world cursor
    (`Tutorial.SetWorldCursor`, CEffects object effect 0x39) bobbing over the marked
    place and the yellow GUI marker (`Tutorial.SetMarker`, dialog 0x39) on the build
    page's button; `tests/autotest/m5-shot-t5-markers.txt`, result=pass.
  - The minimap click and the border stones (`7d2a7c4`; 2026-11-27):
    `tests/autotest/m5-shot-minimap.txt`, result=pass, 50 s. Two left clicks on the
    minimap move the camera; the border stones stand in the player's colour along the
    territory. PowerBook against the host build: 99.98 % and 97.7 % of the pixels (the
    rest: animations). Against s4ref: 98.6 % after the first click (the camera on the
    same place); after the second the known differences remain (the landscape texels,
    the port one pixel to the right, s4ref's first "Weiter!" click advancing the text).
- Not yet / not verified:
  - The minimap's right click (send the selection) only on the host.
  - The tutorial zoom (`Tutorial.SetZoom`, polish: the software renderer would have to
    scale every sprite).
  - Five marker spots are still refused by the port's placement (T1 stonecutter, T3
    bakery, T4 gold mine, stone mine, iron smelter).
  - Tutorials 6-12 (missing Lua functions, docs/todo.md), the hardware renderer, Mac OS 8.6.
