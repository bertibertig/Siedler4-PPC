# m1.1 — first start on Mac OS 9 (2026-10-30)

![PowerBook](powerbook-test-screen.png)

- Machine: PowerBook G3 Lombard 333 MHz, Mac OS 9.2.2, 1024x768
  thousands of colours (RGB555).
- Build: `retro68/build-german-debug` at commit 38cc828, release m1.1.
- Script: `tests/autotest/m1-test-screen.txt`, result=pass.
- Shown: the 8192 entries of `Gfx/1.p25` in file order (256 per row)
  through the DirectDraw layer; `Log/Trace001.txt` written with the
  Windows version line "The Settlers IV V2.50.1516 (Production build
  10141202)". The host build shows the same picture from `1.p26`.
