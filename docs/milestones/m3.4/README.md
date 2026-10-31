# m3.4 — Free game: map selection (2026-10-31)

| Original (s4ref, 800x600) | PowerBook G3 |
|---|---|
| ![s4ref](s4ref-freegame-800.png) | ![PowerBook](powerbook-freegame.png) |

Sorted by size on the PowerBook (the selection stays at its index, as in
the original): ![sorted](powerbook-sorted.png)

Comparisons (Windows | PowerBook | differences):
![free game](compare-freegame-side.png)
![sorted](compare-sort-side.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555. Build:
  `retro68/build-german-debug`.
- Script: `tests/autotest/m3-freegame.txt` (result=pass): main menu ->
  Einzelspieler -> Freies Spiel -> BadSurprise -> sort by size ->
  Escape back to the single player screen. s4ref ran the same clicks.
- compare_screens against s4ref (game name field left out: "steamuser"
  vs. the port's stand-in name): 97.66 % (list), 97.80 % (sorted),
  99.74 % (back) of all pixels; **100 %** outside the text controls and
  the preview. The preview terrain matches pixel for pixel; the players'
  start numbers on it are still missing. Host build: identical pictures.
- New: CStateLobbyMapSettings (dialog 0x12) with its callback, the map
  scan of `Map\Singleplayer` (folders Multiplayer/User on the host only)
  through MapAccess and CGameSettings::LoadMap, filters, sorting (bubble
  sort with cyclic tie-break), selection with players/teams/resources/
  mode/setup, the preview as GuiEngine2 owner image; GuiEngine2
  LockOwnerImage/UnlockOwnerImage/EraseOwnerImage, SetFontTemplate,
  SetEditProperties, EnableEventInput, repeat buttons (type 0x11), edit
  field text; CRT `_findfirst`. MapAccess fix: a player's kind and team
  bytes were swapped.
- Not yet: the start numbers on the preview (job images of Gfx file 7),
  starting the game (CStateLobbyGameSettings), random maps, the lobby
  variant, typing the game name, the player name from GameSettings.cfg.
