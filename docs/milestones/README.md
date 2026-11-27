# Milestones

One folder per milestone (docs/plan.md "Visible results"): what was shown,
on which machine, with which build, and the screenshots. The PowerBook
screenshots are the autotest `shot` pictures (the game's own surface,
before any scaling), PowerBook G3 Lombard, Mac OS 9.2.2.

Screenshots show game content and are kept here by the owner's decision
(private repository, 2026-10-30). They must be removed before the
repository is ever made public.

| Milestone | Date | Shown | Release |
|---|---|---|---|
| [m1.1](m1.1/) | 2026-10-30 | First start on Mac OS 9: test screen from `Gfx/1.p25`, trace file | [m1.1](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m1.1) |
| [m1.2](m1.2/) | 2026-10-30 | Game MP3 audible through the Miles layer | (same build as m1.1) |
| [m1.3](m1.3/) | 2026-10-30 | Phase 1 complete: DirectDraw 7 flip chain, direct present (22 ms), Arial text via GDI, file mapping | [m1.3](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m1.3) |
| [m2.1](m2.1/) | 2026-10-30 | First game picture: main menu background from `Gfx/0.gfx` via game.lib/gfx.lib, 100 % vs. s4ref | [m2.1](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m2.1) |
| [m2.2](m2.2/) | 2026-10-31 | German main menu complete (buttons, texts, logo, version); 100 % vs. s4ref outside the glyph edges | [m2.2](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m2.2) |
| [m2.3](m2.3/) | 2026-10-31 | Phase 2 complete: English main menu, language from MiscData1.cfg, mouse hover/click | [m2.3](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m2.3) |
| [m3.1](m3.1/) | 2026-10-31 | Single player screen (CStateLocalType) through the reconstructed state loop and EventEngine; 100 % vs. s4ref outside the titles | [m3.1](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m3.1) |
| [m3.2](m3.2/) | 2026-10-31 | Mouse pointer: the original's Windows cursors from GfxEngine.dll drawn in software (0.43 ms per move) | [m3.2](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m3.2) |
| [m3.3](m3.3/) | 2026-10-31 | Campaign selection (three tribes, Dark Tribe) with locked missions; 100 % vs. s4ref outside the texts | [m3.3](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m3.3) |
| [m3.4](m3.4/) | 2026-10-31 | Free game map selection: map list via MapAccess, sorting, preview; 100 % vs. s4ref outside texts and preview | [m3.4](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m3.4) |
| [m3.4.1](m3.4/) | 2026-10-31 | Free game preview with the players' start numbers (Gfx file 7 jobs, x87 chop rounding); 100 % vs. s4ref outside the texts | [m3.4.1](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m3.4.1) |
| [m3.5](m3.5/) | 2026-11-02 | Free game settings (game host in local mode), player logos compiled by RTComp byte-identical to the original, Start -> briefing -> game; 98.17 % vs. s4ref (player name) | [m3.5](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m3.5) |
| [m3.6](m3.6/) | 2026-11-03 | Phase 3 complete: scripted walk through every front-end screen on the PowerBook, 97-99.8 % vs. s4ref per screen (briefing 91.7 %: Wine's text); GameSettings.cfg and campaign progress as the original | [m3.6](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m3.6) |
| [m4.1](m4.1/) | 2026-11-01 | Tutorial 1 in game (software): landscape, game GUI, script texts, trees/stones, tower with soldiers and flag, settlers, piles at the same places as s4ref | [m4.1](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m4.1) |
| [m4.2](m4.2/) | 2026-11-02 | Tutorial 1 with the hardware landscape: D3D7 calls on RAVE (ATI Rage LT Pro), 87 % vs. s4ref's D3D picture, 99.5 % vs. the host; 16 % faster than software | [m4.2](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m4.2) |
| [m4.3](m4.3/) | 2026-11-03 | Free game start (castle, soldiers, buildings from the map script and start resources), tribe music, fog of war, the tribe's GUI pictures; PowerBook = host 96.6 %, fog area as s4ref | [m4.3](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m4.3) |
| [m4.4](m4.4/) | 2026-11-04 | Random maps (screen, code, preview, game), edit fields, the GOG products in the menu; screens 97-99.7 % vs. s4ref, PowerBook = host | [m4.4](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m4.4) |
| [m5.1](m5.1/) | 2026-11-02 | Tutorial 5: soldiers boxed, sent and walking back; the original's 71 ms game loop; stutter fixed (71 ms per picture, spread 5-8 ms, software and RAVE) | [m5.1](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.1) |
| [m5.2](m5.2/) | 2026-11-04 | Tutorial 1: tick 1 starts with the original's seed and counter on the PowerBook (all 249 random numbers of the map's start); job lists, roles' constructors, doors, tower soldiers, stepping aside | [m5.2](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.2) |
| [m5.3](m5.3/) | 2026-11-04 | Tutorial 1: wild animals; ticks 1-16 start with the original's seed and counter on the PowerBook; job lists really read now (m5.2's define table was wrong) | [m5.3](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.3) |
| [m5.4](m5.4/) | 2026-11-04 | Tutorial 1: the economy's first job: carriers fetch shovels from a pile and become diggers; ticks 1-111 start with the original's seed and counter on the PowerBook | [m5.4](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.4) |
| [m5.5](m5.5/) | 2026-11-04 | The real path planner: Tutorial 1 starts every one of the reference's 967 ticks with the original's seed and counter on the PowerBook | [m5.5](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.5) |
| [m5.6](m5.6/) | 2026-11-04 | Tutorial 5 starts like the original: buildings' piles, marketplace, ticks 1-2 equal on the PowerBook; 70.5 ms per picture | [m5.6](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.6) |
| [m5.7](m5.7/) | 2026-11-04 | The buildings call their workers: Tutorial 5 with the original's seed for 64 ticks on the PowerBook, workers walk in, residences make carriers; 71 ms per picture | [m5.7](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.7) |
| [m5.8](m5.8/) | 2026-11-04 | The transports: input piles ask for goods, carriers carry them by the original's priorities; animals flee from soldiers; Tutorial 5 with the original's seed for 300 ticks on the PowerBook; 70.75 ms per picture | [m5.8](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.8) |
| [m5.9](m5.9/) | 2026-11-04 | The buildings' work: farms sow, the forester plants, smiths and mines work, carriers wear paths; Tutorial 5 equal to the original for all 896 reference ticks on the PowerBook; 70.1 ms per picture | [m5.9](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.9) |
| [m5.10](m5.10/) | 2026-11-05 | Felling, harvest and the small temple: woodcutters fell trees, farmers harvest, the temple servant works; Tutorial 5 equal to the original for ticks 1-3936 of a new 4135-tick reference on the PowerBook; 70.5 ms per picture | [m5.10](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.10) |
| [m5.11](m5.11/) | 2026-11-05 | The animal ranch, ageing fields and the AI's resource map; the smiths' products; Tutorial 5 equal to the original for all 8360 ticks of a new 10-minute reference on the PowerBook | [m5.11](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.11) |
| [m5.12](m5.12/) | 2026-11-06 | The first building: the build menu and placement through the GUI, the building site levelled and supplied, the builders build the small tower; Tutorial 5 with the tower equal to the original to tick 1652 on the PowerBook | [m5.12](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.12) |
| [m5.13](m5.13/) | 2026-11-27 | Tutorials 1-5 played to "Beenden!" on the PowerBook (T5 trace-equal for 30403 ticks); playtest script with input recording, bug reports as issues, regression suite | [m5.13](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.13) |
| [m5.14](m5.14/) | 2026-11-27 | The tutorials' red and yellow arrows, the minimap click (camera), the border stones; PowerBook = host | [m5.14](https://github.com/bertibertig/Siedler4-PPC/releases/tag/m5.14) |
