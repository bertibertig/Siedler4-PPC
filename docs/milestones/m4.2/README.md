# m4.2 — Tutorial 1 in game, hardware landscape (2026-11-02)

| Original, D3D7 landscape (s4ref `S4REF_HW=lsc`, 800x600) | PowerBook G3, RAVE landscape |
|---|---|
| ![s4ref](s4ref-tutorial1-hw.png) | ![PowerBook](powerbook-tutorial1-hw.png) |

| PowerBook, hardware, scrolled (delta scroll) | PowerBook, software (same build) |
|---|---|
| ![scrolled](powerbook-tutorial1-hw-scrolled.png) | ![software](powerbook-tutorial1-sw.png) |

Comparison (Windows | PowerBook | differences):
![Tutorial 1](compare-tutorial1-hw-side.png)

- Machine: PowerBook G3 Lombard (ATI Rage LT Pro, 8 MB), Mac OS 9.2.2,
  800x600 RGB555. `Config/GameSettings.cfg` `LandscapeHardware = 1`,
  `TextureQuality = 1`. Build: `retro68/build-german-debug` (commit of
  this milestone). Script: `tests/autotest/m4-tutorial1-hw.txt`
  (result=pass); s4ref ran the same clicks with `S4REF_HW=lsc
  S4REF_TEXQ=1 S4REF_RES=800x600` (trace: `Hardware(Lsc): 1`,
  `HQTextQuality: 1`).
- What runs: GfxEngine's hardware landscape (Landscape.cpp). The original
  batches the walker's D3DTLVERTEX triangles per texture page and draws
  them with `IDirect3DDevice7::DrawPrimitive`. The port makes the same
  calls straight on RAVE, through the engine's own method table: no
  Direct3D wrapper in between. The engine is "ATI 3DRage QD3D Rave
  Engine"; the 44 pages of 256x256 16-bit textures (5.6 MB) fit its
  6.3 MB of texture memory. The picture is read back into the landscape
  surface; objects, minimap and GUI are drawn over it in software, as
  with the software landscape.
- Pixels: the PowerBook equals the host build's RAVE engine in 99.5 % of
  the landscape (within one 5-bit step), and the original's D3D picture
  in 87 % after the camera offset of (-3, -1) pixels, which the port has
  in both modes. The rest are settlers that moved. The whole-screen
  compare above (34.9 %) counts that offset as differences. For
  comparison, the port's software landscape matches the original's
  software picture in only 18 % (that rasterizer is not pixel-exact yet).
- Two RAVE details found on the PowerBook: textures have their origin at
  the bottom left (`kQATexture_FlipOrigin`), and the ATI engine snaps
  vertices to whole pixels and samples at the pixel centres (texture
  coordinates are moved back by half a pixel's gradient).
- Timing (profile build, `tests/autotest/m4-game-perf.txt`, Tutorial 1
  idle and scrolling, same scenes in both modes):

  | per landscape update | software | hardware |
  |---|---|---|
  | mean | 50.9 ms | 42.6 ms |
  | p95 / full redraw | 124.2 ms | 102.6 ms |
  | walker + RAVE calls | — | 18.8 ms |
  | read back from VRAM | — | 15.7 ms (full picture 62 ms) |

  The other per-frame costs (objects 18 ms, compose 39 ms, present 14 ms)
  are the same in both modes. Loading the textures adds about 0.5 s.
- Not yet: hardware objects (`ObjectHardware`), composing in video memory
  (no read back), the default renderer (Phase 8), Mac OS 8.6 (RAVE 1.6
  draw buffer access is required; older RAVE falls back to software).
