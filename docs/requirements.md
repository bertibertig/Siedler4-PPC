# System requirements

What the Mac needs to run S4 PPC. The plan (docs/plan.md, AGENTS.md) set
**PowerPC G3 ~300 MHz, 128 MB RAM, 800x600 at thousands of colors**, to be
confirmed in Phase 8. This file has the first measurement on three Macs
(2026-12-07) and the preliminary values derived from it.

## Mac OS (PowerPC), preliminary (measured 2026-12-07)

| | Minimum | Recommended |
|---|---|---|
| OS | Mac OS 8.6 (software renderer) | Mac OS 9.2.2 |
| CPU | PowerPC G3 333 MHz (at the limit) | PowerPC G4 400 MHz or faster |
| RAM (physical) | 128 MB | 256 MB |
| Display | 800x600 at **thousands of colors** (`display_mode=switch`) | the same |
| Graphics driver | must offer 800x600 in thousands of colors (16 bit) | |
| 3D (RAVE) | not needed: the software renderer is as fast | ATI RAVE engine for the hardware landscape (optional) |
| Disk | ~700 MB of game data on Mac OS Extended (HFS+) | |

The port's game picture is 800x600 only (docs/todo.md "Game picture
size"); 1024x768 and 1280x1024 are not offered yet. `display_mode=native`
(the picture scaled onto the desktop) is not usable on any of the three
Macs for now (below).

## Measurements 2026-12-07

Profile build (`S4_PROFILE`, main 16d18ff), autotests through macdbg on
three Macs at once, each with its own copy of the game data (PowerBook:
project folder; iBook and G4: `project_playtest` folders). Scenes:
`m5-soldiers-perf.txt` (Tutorial 5, 12 soldiers walking, segment
`soldiers_walk`) and `m4-game-perf.txt` (Tutorial 1, `game_idle`,
`game_scroll`). Renderer through `Config/GameSettings.cfg`
`LandscapeHardware` 0/1; display `switch` (800x600 thousands) or `native`
+ `fill` (scaled to the desktop). Values: mean fps / mean frame time
(p95).

| Mac | CPU | RAM | Graphics | Screen | RAVE engine |
|---|---|---|---|---|---|
| PowerBook G3 "Lombard" | 750 333 MHz | 384 MB, VM on | ATI Rage LT Pro 8 MB | 1024x768 LCD, 16 bit | ATI 3DRage (id 4) |
| iBook G3 (PowerBook4,3) | 750FX 700 MHz | 640 MB, VM on | ATI Mobility Radeon M6 (`ATY,Fall`), ATI Driver Update 2.0.7; Mac OS ROM 9.2.1, sound driver fixed | 1024x768 LCD, 8/16/32 bit (32-bit desktop) | ATI 3DRage (id 6) |
| Power Mac G4 "Sawtooth" | 7400 400 MHz | 1.5 GB, VM off | ATI Rage 128 | 1280x960, 32 bit desktop | ATI 3DRage (id 5, Rage 128) |

| Scene | PowerBook G3 333 | iBook G3 700* | Power Mac G4 400 |
|---|---|---|---|
| T5 soldiers walking, software, 800x600 | 14.0 fps / 71 ms (p95 82) | 20.7 fps / 48 ms (p95 69) | 27.7 fps / 36 ms (p95 50) |
| T5 soldiers walking, RAVE, 800x600 | 14.1 fps / 71 ms (p95 81) | 20.4 fps / 49 ms (p95 70) | 28.1 fps / 36 ms (p95 49) |
| T1 idle, software, 800x600 | 14.1 fps / 71 ms (p95 77) | 23.8 fps / 42 ms (p95 104) | 25.6 fps / 39 ms (p95 49) |
| T1 scrolling, software, 800x600 | 13.9 fps / 72 ms (p95 101) | 24.5 fps / 41 ms (p95 63) | 26.7 fps / 37 ms (p95 59) |
| T1 scrolling, RAVE, 800x600 | 13.9 fps / 72 ms (p95 98) | 24.2 fps / 41 ms (p95 65) | 26.9 fps / 37 ms (p95 50) |
| T5 walking, software, scaled to the desktop | 8.8 fps / 114 ms (p95 126) | 9.1 fps / 109 ms (p95 132) | 4.5 fps / 223 ms (p95 308) |
| T5 walking, RAVE, scaled to the desktop | 8.8 fps / 114 ms (p95 130) | 9.0 fps / 112 ms (p95 139) | 4.5 fps / 221 ms (p95 227) |

\* iBook final run the same day after its driver update (ATI display
driver, sound driver, Mac OS ROM 9.2.1; below;
`docs/benchmarks/2026-12-07-ibook-final.json`). Without the ATI driver it
could not switch to 800x600 thousands, so even its "800x600" runs were
scaled into its 32-bit 1024x768 screen: 7.0-7.4 fps, busy 155 ms with
present 78 ms (`2026-12-07.json`). With the ATI driver but the broken
sound driver it ran 800x600 at 14 fps, busy 57-59 ms
(`2026-12-07-ibook-ati.json`). Its "scaled to the desktop" runs still go
to its 32-bit desktop, like the G4's.

The frame rates snap to the 71 ms logic tick (one picture per tick on the
PowerBook, two on the G4, one per two ticks on the iBook before its driver fix, one to two
per tick since); the busy time
per picture says more:

| Busy ms per picture (T5 walking, software) | PowerBook | iBook | G4 |
|---|---|---|---|
| 800x600 switch | 71 (compose 40, blit 21, objects 19, present 14) | 41 (compose 26, blit 14, objects 11, present 10, render 10) | 35 (compose 22, objects 13, blit 9, present 5) |
| scaled to the desktop | 109 (present 47) | 108 (present 72, render 42) | 219 (present 167, render 70) |

Reading:
- **G3 333 MHz is the minimum, at the limit**: 65-71 ms busy per
  picture against the 71 ms tick, so 14 fps with moving settlers. Busier
  late-game scenes will drop below one picture per tick.
- **G4 400 MHz is comfortable**: 32-36 ms busy, two pictures per tick
  (28 fps).
- **RAVE gives nothing measurable** on the Rage LT Pro or the Rage 128:
  the time is in composing, blitting and presenting the picture, not in
  the landscape. The software renderer stays the default; RAVE stays
  optional.

### Stoppers and limits found

- **Thousands of colors are required.** The game draws 16 bit. Where the
  screen is 32 bit (a desktop in millions with `display_mode=native`, or a
  driver without 16-bit modes), every picture goes through the per-pixel
  scaler and 16 → 32 bit conversion: present 47 ms (PowerBook, 1024x768),
  78 ms (iBook), 167 ms (G4, 1280x960). On the G4 that is 4.5 instead of
  28 fps with the same game work. Use `display_mode=switch` (default)
  until the present path is fixed (docs/todo.md).
- **iBook driver (fixed 2026-12-07).** The iBook G3 (PowerBook4,3, ATI
  Mobility Radeon M6, Open Firmware nodes `ATY,Fall_A/B`) offered exactly
  one mode, 1024x768 in 32 bit (Display Manager probe), and RAVE only had
  Apple's software engine: the "ATI Driver Update" 2.0.4 (2001-11-14) of
  retail Mac OS 9.2.2 has no driver for `ATY,Fall`, so the Mac ran on
  Open Firmware's framebuffer driver (`.Display_Video_Apple_COFB`). Fix:
  "ATI Driver Update" **2.0.7** (2001-12-20, Mac OS CPU Software 4.5;
  e.g. from a later Mac OS 9.2.2 install CD such as the iMac CD) brings
  `.Display_DualHead` for `ATY,Fall`: 640x480 to 1024x768 at 8/16/32 bit
  and the RAVE engine "ATI 3DRage QD3D Rave Engine" (id 6). Not a
  setting: the Monitors control panel only offers what the driver lists.
  The newer 2.1.3 (April 2002, `.Display_Cascade`) loses the ATI RAVE
  engine on this iBook (only "Apple Software"), so stay with 2.0.7. With
  ROM 8.7 of retail 9.2.2 the backlight stayed dark with 2.0.7/2.1.3
  (brightness keys showed the bar, the picture stayed dark): **Mac OS
  ROM 9.2.1** fixes it, and Apple CPU Plugins 3.7 needs it too (on ROM
  8.7 3.7 switched the iBook off at the end of the start-up bar).
- **iBook sound (fixed 2026-12-07).** `miles: SndNewChannel failed` in
  every run: SndNewChannel returned -201 (`notEnoughHardwareErr`), no
  Sound Manager output component (`sdev`). The iBook's sound chip
  (KeyLargo i2s-a "snapper", TAS3001) needs the SnapperPlugin, which the
  "Apple Audio Extension" 1.5.1 of retail Mac OS 9.2.2 does not have.
  Fix: Apple Audio Extension 2.0.2 (Dec 2001) or 2.1.2 (April 2002).
  Afterwards the iBook runs 800x600 at 20-24 fps (busy 41 ms, was
  57-59); RAVE again gives nothing measurable. Its game work (compose
  26 ms vs. 40 on the PowerBook) is about 1.5x as fast as the
  PowerBook's; it is on AC power.
- **Game picture 800x600 only.** No 1024x768 game picture in the port
  yet, so no maximum-resolution numbers for S4.

## Status

2026-10-30: planned values (docs/plan.md). 2026-12-07: first measurement
on PowerBook G3, iBook G3 and Power Mac G4 (above). Same day: iBook rerun after its ATI driver fix (16-bit modes, ATI RAVE), then final run after the sound driver and Mac OS ROM 9.2.1 fix.
