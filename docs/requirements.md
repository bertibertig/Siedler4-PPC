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
| iBook G3 | 750FX 700 MHz | 640 MB, VM on | ATI (not recognised) | 1024x768 LCD, 32 bit only | Apple Software only |
| Power Mac G4 "Sawtooth" | 7400 400 MHz | 1.5 GB, VM off | ATI Rage 128 | 1280x960, 32 bit desktop | ATI 3DRage (id 5, Rage 128) |

| Scene | PowerBook G3 333 | iBook G3 700* | Power Mac G4 400 |
|---|---|---|---|
| T5 soldiers walking, software, 800x600 | 14.0 fps / 71 ms (p95 82) | 7.0 fps / 143 ms (p95 149) | 27.7 fps / 36 ms (p95 50) |
| T5 soldiers walking, RAVE, 800x600 | 14.1 fps / 71 ms (p95 81) | 7.1 fps / 142 ms (p95 148) | 28.1 fps / 36 ms (p95 49) |
| T1 idle, software, 800x600 | 14.1 fps / 71 ms (p95 77) | 7.1 fps / 140 ms (p95 147) | 25.6 fps / 39 ms (p95 49) |
| T1 scrolling, software, 800x600 | 13.9 fps / 72 ms (p95 101) | 7.4 fps / 136 ms (p95 142) | 26.7 fps / 37 ms (p95 59) |
| T1 scrolling, RAVE, 800x600 | 13.9 fps / 72 ms (p95 98) | 7.3 fps / 136 ms (p95 143) | 26.9 fps / 37 ms (p95 50) |
| T5 walking, software, scaled to the desktop | 8.8 fps / 114 ms (p95 126) | 6.4 fps / 155 ms (p95 191) | 4.5 fps / 223 ms (p95 308) |
| T5 walking, RAVE, scaled to the desktop | 8.8 fps / 114 ms (p95 130) | 6.3 fps / 158 ms (p95 195) | 4.5 fps / 221 ms (p95 227) |

\* The iBook could not switch to 800x600 thousands (its driver has no 16-bit
modes, below), so even its "800x600" runs are scaled into its 32-bit
1024x768 screen.

The frame rates snap to the 71 ms logic tick (one picture per tick on the
PowerBook, two on the G4, one per two ticks on the iBook); the busy time
per picture says more:

| Busy ms per picture (T5 walking, software) | PowerBook | iBook | G4 |
|---|---|---|---|
| 800x600 switch | 71 (compose 40, blit 21, objects 19, present 14) | 155 (present 78, render 41, compose 25) | 35 (compose 22, objects 13, blit 9, present 5) |
| scaled to the desktop | 109 (present 47) | 153 (present 78) | 219 (present 167, render 70) |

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
- **iBook driver.** Its display driver offers exactly one mode, 1024x768 in
  32 bit (Display Manager probe; PowerBook and G4 list 8/16/32 bit for
  every mode), and RAVE only has Apple's software engine. Its ATI
  extensions are the 2001 ones of Mac OS 9.2.2 (the same files as on the
  PowerBook), which do not know the iBook's ATI chip: the Mac runs on the
  ROM's framebuffer driver. Not a setting (the Monitors control panel only
  offers what the driver lists); fix: the ATI drivers of that iBook's own
  Mac OS 9 restore CD or ATI's later Mac OS 9 driver update. The iBook's
  game work alone (compose 25 ms vs. 40 on the PowerBook) is 1.6x the
  PowerBook's; it is on AC power.
- **Game picture 800x600 only.** No 1024x768 game picture in the port
  yet, so no maximum-resolution numbers for S4.

## Status

2026-10-30: planned values (docs/plan.md). 2026-12-07: first measurement
on PowerBook G3, iBook G3 and Power Mac G4 (above).
