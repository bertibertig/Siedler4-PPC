# m3.6 — Phase 3 complete: every front-end screen (2026-11-03)

One scripted walk through the front end on the PowerBook, compared with
the original (s4ref, 800x600) picture by picture.

| | |
|---|---|
| ![menu](powerbook-01-menu.png) | ![tribes](powerbook-04-tribes.png) |
| ![briefing](powerbook-05-briefing.png) | ![game settings](powerbook-08-gamesettings.png) |
| ![credits](powerbook-11-credits.png) | ![load](powerbook-13-loadgame.png) |

Game settings, Windows | PowerBook | differences:
![game settings](compare-08-gamesettings-side.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555, software
  renderer. Build: `retro68/build-german-debug`, the commit of this
  milestone.
- Script: `tests/autotest/m3-frontend.txt` (result=pass, 13 shots): main
  menu, tutorial list, single player, three tribes, briefing Römer 1,
  Dark Tribe, free game map list, game settings, back, main menu,
  credits, main menu, load list.
- compare_screens against s4ref, per shot: 98.88, 98.02, 99.66, 98.99,
  91.73, 98.94, 97.03, 98.36, 97.03, 98.88, 99.75, 98.88, 99.60 %. The
  host gives the same numbers. What differs is text: Wine draws Arial
  larger than Windows does (the port follows real Windows GDI metrics,
  measured on Windows 98) and the player name. The briefing has the most
  text, hence its 91.7 %.
- New since m3.5: Config\GameSettings.cfg read and written as the
  original (the PowerBook's file is identical to the original's except
  the player name and WebHelpMode); campaign progress with the original's
  cipher and CRC (oracle test, and s4ref and the port unlock the same
  missions from one file); the message dialogs of briefing and tutorial
  list; the tutorial start with logos and the local network engine.
- Checked on the PowerBook as well: m3-gamesettings-clicks.txt (game
  settings 98.15 % vs. s4ref) and m4-tutorial1.txt (pass).
- Music after the briefing: silent on the campaign and single player
  screens and back on the main menu, as in the original (recorded from
  s4ref's sound output).
- Performance (profile build): credits 50.75 ms per picture (median,
  was 53), pointer move 0.9 ms.
- Not in the walk: Mehrspieler (Phase 10; without a network the
  original's message), Handbuch/Tipps (open the browser).
- Gate: 13.8 % of the original's x86 code reconstructed after five days
  (docs/findings.md "Front-end walk and the reconstruction-rate gate").
