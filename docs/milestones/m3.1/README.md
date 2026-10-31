# m3.1 — First front-end screen: single player, state loop, EventEngine (2026-10-31)

| Original (s4ref, 800x600) | PowerBook G3 |
|---|---|
| ![s4ref](s4ref-single-player-800.png) | ![PowerBook](powerbook-single-player.png) |

Comparison (Windows | PowerBook | differences): ![side](compare-side.png)

Difficulty "hard" chosen on the PowerBook: ![hard](powerbook-single-player-hard.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555. Build:
  `retro68/build-german-debug`.
- Script: `tests/autotest/m3-single-player.txt` (result=pass): main menu ->
  "Einzelspieler" -> difficulty hard -> easy -> back button -> main menu ->
  "Einzelspieler" -> Escape -> main menu. Same steps in s4ref.
- compare_screens against s4ref: single player screen 99.75 % of all
  pixels, **100 %** outside the two titles ("Einzelspieler",
  "Schwierigkeit": glyph edges, Liberation Sans vs. FreeType); the same
  with "hard" chosen; the main menu after "back" and after Escape as in
  m2.2 (98.97 %, 100 % outside the glyphs). Host build: identical pictures.
- New in this milestone: EventEngine.dll reconstructed (window procedure
  to events, GUI first, then the handles); the game's state loop with
  its state queue (CGameStateHandler), CGameStateEventHandle, CStateMainMenu
  as a real state (buttons send their action as events) and
  CStateLocalType (dialog 7); GuiEngine2 CloseDialog, radio groups,
  SelectControl, check boxes. "Beenden" goes through the state queue
  (CStateSlideshow, a stand-in that ends the game).
- Not yet: the mouse pointer (m3.2), the screens behind the single player
  buttons (campaigns, free game: logged stand-ins that return to the
  main menu), button sounds, tooltips, saving the difficulty.
