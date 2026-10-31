# m2.2 — German main menu complete (2026-10-31)

| Original (s4ref, 800x600) | PowerBook G3 (RGB555) |
|---|---|
| ![s4ref](s4ref-main-menu-800.png) | ![PowerBook](powerbook-main-menu.png) |

Comparison (Windows | PowerBook | differences in magenta): ![side](compare-side.png)

Text close-up (left/top: original, right/bottom: PowerBook): ![text](text-zoom.png)

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 800x600 RGB555 (GUI-only
  mode, scaled to the 1024x768 LCD). Host build: identical picture (100 %).
- Build: `retro68/build-german-debug`. Script: `tests/autotest/m2-main-menu.txt`, result=pass.
- compare_screens against s4ref (`S4REF_RES=800x600`): **98.97 %** of all
  pixels; **100 %** outside the text areas (88.7 % of the picture). The
  remaining differences are the glyph edges only: the port draws Arial from
  pre-rasterised Liberation Sans (`S4Fonts.dat`), the reference from
  FreeType under Proton. Texts, positions, colours and shadows match.
- Shown, reconstructed from the original: CStateMainMenu's set-up (button
  table for the 16 product combinations, CExtraCD product checks: none
  present, as under GOG), CStringEngineEx (`Txt\S4_Texts.dat1`), GuiEngine2
  control drawing (background restore, RLE images, the 19 font templates,
  shadowed GDI text, SetText/SetControlVisibility/SetImages), version line
  from the exe version, copyright text 0x466, German logo (image 0x82).
- Not yet: input (hover/click, the buttons lead nowhere), button sounds,
  tooltips, English (needs the config reader for `MiscData1.cfg`), the real
  GfxEngine (stand-in).
- Time on the PowerBook: menu shown 2.2 s after start (archives 0.1 s,
  texts 0.1 s, Gfx\0.gfx + fonts 1.3 s).
