# m1.3 — Phase 1 complete (2026-10-30)

| PowerBook G3 (RGB555) | Host build (RGB565) |
|---|---|
| ![PowerBook](powerbook-test-screen.png) | ![Host](host-test-screen.png) |

- Machine: PowerBook G3 Lombard, Mac OS 9.2.2, 1024x768 RGB555; host:
  32-bit Linux build (`tools/host_run.sh`). compare_screens: 100 %
  (5 bits per channel).
- Build: `retro68/build-german-debug`, release m1.3.
- Script: `tests/autotest/m1-test-screen.txt`, result=pass.
- Shown, set up the way GfxEngine.dll does it: IDirectDraw7, a primary
  with one back buffer, drawing into the back buffer, Flip (pointer swap);
  the palette read through CreateFileMapping/MapViewOfFile like
  CFile::MapFile; the caption drawn like GuiEngine2 (surface GetDC, Arial
  29 px bold and 18 px from S4Fonts.dat, antialiased, umlauts).
- Measured (s4-profile, PowerBook): a full 1024x768 present 22.1 ms
  (was 47.6 ms through SDL's buffer); fonts load in ~230 ms.
