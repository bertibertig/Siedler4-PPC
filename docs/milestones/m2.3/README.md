# m2.3 — Phase 2 complete: German and English main menu, mouse input (2026-10-31)

| Original, English (s4ref, 800x600) | PowerBook G3, English |
|---|---|
| ![s4ref](s4ref-main-menu-800-en.png) | ![PowerBook](powerbook-main-menu-en.png) |

Comparison (Windows | PowerBook | differences): ![side](compare-en-side.png)

Hover over "Einführung" (left: original, right: PowerBook): ![hover](hover-compare.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555. Build:
  `retro68/build-german-debug`; the language comes from the bundle's
  `Config/MiscData1.cfg` (`Language = 0` uploaded for the English run,
  then the German file restored).
- compare_screens against s4ref (800x600): English 99.11 % of all pixels,
  **100 %** outside the glyph edges; German unchanged from m2.2 (98.97 % /
  100 %). Hover highlight: identical outside the glyphs.
- Scripts: `tests/autotest/m2-main-menu.txt` (pass, German and English),
  `m2-input.txt` (pass: hover, click reported), `m2-quit.txt` ("Beenden"
  ends the game: `action 0x2d`, `WinMain returned 0`; result=interrupted
  as expected).
- New in this milestone: BaseLib CConfigManager/ConfigFile (the game's
  .cfg files, `Language` from `MiscData1.cfg`), the strings and logo per
  language, GuiEngine2's mouse handling (hover highlight, pressed image,
  click events), the autotest's mouse in game coordinates.
- Not yet (Phase 3): a visible mouse pointer (the original uses 32x32
  Windows cursors from GfxEngine.dll; Mac OS 9 cursors are 16x16, so the
  port needs a software pointer), the front-end screens behind the
  buttons, button sounds, tooltips, the real GfxEngine and EventEngine.
