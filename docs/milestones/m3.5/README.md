# m3.5 — Free game: game settings, player logos, start (2026-11-02)

| Original (s4ref, 800x600) | PowerBook G3 |
|---|---|
| ![s4ref](s4ref-gamesettings.png) | ![PowerBook](powerbook-gamesettings.png) |

Comparison (Windows | PowerBook | differences):
![game settings](compare-gamesettings-side.png)

After Start, the briefing of the free game and the game itself on the
PowerBook:
![briefing](powerbook-briefing.png) ![game](powerbook-game.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Build: `retro68/build-german-debug`.
- Script: `tests/autotest/m3-gamesettings-clicks.txt` (result=pass):
  main menu -> Einzelspieler -> Freies Spiel -> AllGreen -> Start (game
  settings) -> the local slot's colour, tribe and team arrows, the
  second slot's AI kind -> Start (briefing) -> Start (game). s4ref ran
  the same clicks.
- compare_screens against s4ref: game settings 98.17 % of all pixels;
  the rest is the player's name ("steamuser" under Proton, the port's
  "Siedler"). Host and PowerBook pictures are identical (100 %). The
  briefing matches 91.70 %: the text's line spacing differs by a pixel
  per line. The game picture is not comparable yet: the free game's
  start buildings and the fog of war are missing (todo.md, Phase 5).
- New: CStateLobbyGameSettings (dialog 0x13) with the game host and
  network engine in local mode (players join, every change goes as a
  message through the host), the slots' colour/tribe/team/kind buttons,
  Start to the briefing and CStateGame with the chosen map.
- Player logos: Gfx\35.* copied to Gfx\1.*, the userflags (Logo\*.PNG)
  scanned, the players' logos copied to Logo\Current and compiled by
  RTComp (reconstructed, on libpng 1.0.6 and zlib 1.1.3 as source):
  octree reduction to 253 colours, run-length images and 555/565/4444
  palettes with shades. All ten Gfx\1.* files the port writes are
  byte-identical to the original RTComp's for the same PNGs; the
  PowerBook's own compile is byte-identical to the host's. Slot 1 shows
  the hand from Logo\HerFig_0.png as in s4ref.
- Not yet: the player colours to RTComp (unused by the compile), the
  player name from GameSettings.cfg, the briefing's line spacing, the
  free game's start set-up.
