---
name: s4ref
description: Run the original Windows S4_Main.exe (Die Siedler IV Gold, GOG, German data) under Proton on a private, invisible Xvfb display via tools/s4ref.sh, and drive it with clicks/keys/screenshots to see how the original behaves or looks. Use whenever a port feature must be compared with the original; never run the game on the user's desktop.
---

# Windows reference (Siedler IV Gold under Proton)

`tools/s4ref.sh start|shot|click|move|key|type|view|wine|log|status|stop|reset`

## Setup (once)

1. `local.env`: `S4_INSTALL_DIR` (GOG tree with `Exe/S4_Main.exe`),
   `PROTON_DIR` (a Proton build containing the `proton` script; tested:
   GE-Proton11-11), `S4REF_DIR` (prefix + game copy, outside the repo).
2. Nothing else: the GOG build has no disc check, the videos are Bink and
   the music MP3 (both decoded by the game's own DLLs).

## How it runs

- Private Xvfb (`S4REF_DISPLAY`, default `:79`; JA2 uses `:77`, Mana `:78`),
  size `S4REF_RES` (default 1024x768).
- Proton prefix in `$S4REF_DIR/compatdata/pfx`; `PROTON_USE_WINED3D=1`
  (Wine's OpenGL ddraw on Mesa), no esync/fsync. `proton run` gets the
  absolute exe path.
- The install tree is never written to. The game runs from
  `$S4REF_DIR/game`: real directories with symlinked files (`cp -rs`);
  `Config/`, `Save/` and `Map/User/` files are real copies. The game writes
  `Config/GameSettings.cfg`, `Log/TraceNNN.txt` and `Exe/ddraw.log` there.
- Language: `S4_LANGUAGE` (1 = German, default; 0 = English) is written
  into the copy's `Config/MiscData1.cfg` at every start.
- DirectDraw: `S4REF_DDRAW=gog` (default; GOG's wrapper in `Exe/`) or
  `wine` (Wine's builtin).
- Renderer: software by default (`LandscapeHardware`/`ObjectHardware` = 0
  in the copy's `GameSettings.cfg`), the reference for emulator and
  PowerBook software runs. `S4REF_HW=1` turns the D3D7 renderer on
  (wined3d): the reference for the port's hardware renderer on the
  PowerBook.
- Sound goes into the PulseAudio null sink `s4ref_null` unless
  `S4REF_AUDIO=1`; record `s4ref_null.monitor` to compare audio.
- Only the reference's own process is touched (its path is below
  `S4REF_DIR`). The user may run their own S4 (e.g. through Heroic) at the
  same time: never stop, signal or screenshot that one.

## Driving it

```bash
tools/s4ref.sh start
sleep 20; tools/s4ref.sh key Escape   # three Escapes skip logos + intro
tools/s4ref.sh shot .s4ref-out/menu.png   # then Read the PNG
tools/s4ref.sh click 805 280             # "Einzelspieler" at 1024x768
tools/s4ref.sh stop
```

- Always `shot` and Read before clicking somewhere new; wait 1-2 s after a
  click (fades).
- `click X Y 3` = right click (Settlers uses it to cancel/deselect).
- Comparison with the port: same coordinates and waits as the autotest
  script, then `python3 tools/compare_screens.py WIN.png MAC.png OUT`.
- Reference screenshots stay in `.s4ref-out/` (git-ignored, never commit).
- `stop` kills the prefix's wineserver and the Xvfb; `reset` drops the
  game copy (settings, saves, logs) but keeps the prefix.
- `tools/s4ref.sh wine regedit` etc. runs tools inside the same prefix,
  through `proton run`, which can hang on its steam.exe wrapper. For short
  tools (`tools/s4ref-peek`) use `$PROTON_DIR/files/bin/wine` directly, and
  always export `WINEPREFIX=$S4REF_DIR/compatdata/pfx` first: without it
  wine opens and updates the user's own `~/.wine`.

## The logic trace (simulation reference)

The game's own trace ring gives every tick's seed, counter and update CRCs.
A whole run from a fresh start: `tools/ref_trace.sh SCRIPT OUT.txt SECONDS
[ENTITIES.txt]` (scripts `tests/autotest/ref-trace-*.txt`). By hand: never pipe
`tools/s4ref.sh start` (the game keeps the pipe open and the command hangs). The
first two run at the menu, before the game starts, in the background (they end
by themselves):

- `tools/s4ref.sh trace OUT.txt SECONDS`: the ring as text; one busy core.
- `tools/s4ref.sh rngwatch OUT.txt WRITES`: every RNG call with its code address.
- `tools/s4ref.sh entities OUT.txt`: the entity table now (any time in game).

The port writes the same with the autotest commands `trace`, `tick <n>`,
`entities <file>`. Compare with `tools/compare_trace.py`,
`tools/compare_entities.py`, `tools/trace_events.py` (findings "The logic trace").

## Status (2026-10-30)

Working: logo/intro Bink videos, German main menu (V2.50.1516) at
1024x768, English menu with `S4_LANGUAGE=0`. Not checked yet: sound into
the null sink, in-game, other resolutions, `S4REF_DDRAW=wine`.
