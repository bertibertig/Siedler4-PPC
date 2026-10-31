# m3.3 — Campaign selection: the three tribes and the Dark Tribe (2026-10-31)

| Original (s4ref, 800x600) | PowerBook G3 |
|---|---|
| ![s4ref](s4ref-three-tribes-800.png) | ![PowerBook](powerbook-three-tribes.png) |

"Das Dunkle Volk" on the PowerBook: ![dark](powerbook-dark-tribe.png)

Comparisons (Windows | PowerBook | differences):
![three tribes](compare-three-tribes-side.png)
![dark tribe](compare-dark-tribe-side.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555. Build:
  `retro68/build-german-debug`.
- Script: `tests/autotest/m3-campaigns.txt` (result=pass): main menu ->
  Einzelspieler -> "Die drei Völker" -> back -> "Das Dunkle Volk" ->
  Escape -> Einzelspieler -> "Die drei Völker" -> "Römer 1" (the
  briefing is a stand-in that returns to the main menu).
- compare_screens against s4ref: three tribes 99.22 %, Dark Tribe
  98.97 % of all pixels; **100 %** outside the title and the buttons'
  text bands (the glyph shapes, as since m2.2). The disabled missions
  (grey buttons, dimmed text) match: no progress in Config/MiscData2.cfg,
  so mission 1 of each campaign is open, as in the reference. Host:
  identical pictures.
- New: CStateCampaign3X3 and CStateCampaignDark (dialogs 8 and 9, events
  0x64-0x67, videos queued before Dark Tribe missions 1, 3, 5, 10),
  reading the campaign progress (MiscData2.cfg), GuiEngine2
  EnableControl with the grey image form and the 60 % text colour.
- Not yet: the briefing (CStateBriefing), the videos, the free game
  screen (CStateLobbyMapSettings), the progress cipher for won missions.
