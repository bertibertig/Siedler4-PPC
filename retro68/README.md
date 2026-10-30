# retro68/

The Mac OS 8.6-9.2.2 PowerPC port (Retro68), see ../docs/plan.md
("Variante D") and ../AGENTS.md.

- `S4Main/` - the game reconstructed from S4_Main.exe, in the original's
  source folders (`Main/`, `MapObjects/`, ...; names marked "inferred" in
  ../re/symbols/functions.csv where unknown). Each function carries its
  address (`// S4_Main.exe 0x...`). `Unported.cpp` holds logged stand-ins
  for what is not reconstructed yet, including the Phase 1 test screen.
- `Engines/` - the Blue Byte DLLs, reconstructed and linked statically
  (`BB_Support/` so far).
- `Platform/` - the Windows and third-party APIs the modules import, for
  Mac OS 9 and the 32-bit Linux host build (taken over from Mana PPC):
  Win32 subset (win32_*.c), INI files, DirectDraw (ddraw.cpp),
  DirectSound (dsound.cpp), Miles Sound System subset with MP3 (miles.c).
  `sdl.c` is the Mac shell (the only SDL user), `host.c` the host shell,
  `win32-include/` stands in for the SDK headers.
- `third_party/` - sdl2macos9 (submodule), minimp3 (CC0).

Build: `s4-build` skill; host: `../tools/host_run.sh`.
