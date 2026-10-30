# m2.1 — First game picture: the main menu background (2026-10-30)

| Original (s4ref, 800x600) | PowerBook G3 (RGB555) |
|---|---|
| ![s4ref](s4ref-main-menu-800.png) | ![PowerBook](powerbook-main-menu-bg.png) |

Comparison (Windows | PowerBook | differences): ![side](compare-side.png)
— magenta: differing pixels that count; blue: the dialog's control
rectangles, which this milestone does not draw yet.

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, game at 800x600 RGB555
  (GfxEngine's GUI-only mode, as the original; the shell scales it to the
  1024x768 LCD). Host build (`tools/host_run.sh`) gives the identical
  picture.
- Build: `retro68/build-german-debug`, release m2.1.
- Script: `tests/autotest/m2-main-menu.txt`, result=pass.
- Reference: `S4REF_RES=800x600 tools/s4ref.sh` (the game's own size; the
  earlier 1024x768 reference shots are the wrapper's stretched picture).
- compare_screens: **100 %** of the background outside the 21 control
  rectangles (75.5 % of the picture), host vs. PowerBook 100 %.
- Shown, all reconstructed from the original and read from the user's own
  files: `game.lib`/`gfx.lib` (CLibManager), the Blue Byte decompressor
  (oracle: 276 streams byte-identical), `Menu\GUISetStartscreens.dat`
  dialog 0 (as CStateMainMenu opens it), CGfxManager's GUI file
  `Gfx\0.gfx` with `0.gil`, `0.pil`, `0.pa5`, GuiEngine2's dialog
  background and 8-bit palette blit. GfxEngine is still a stand-in (GUI
  surfaces on DirectDraw 7).
- Not yet (m2.2): the controls — buttons with their German texts, the
  logo, leaves, mushroom, copyright and version lines. Their colour-keyed
  areas show magenta in the background image.
- Measured (debug log, PowerBook): opening game.lib + gfx.lib 141 ms;
  reading Gfx\0.gfx (12 MB, whole file through the mapping emulation)
  0.9 s at start-up.
