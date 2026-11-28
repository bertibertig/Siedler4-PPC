---
name: s4-build
description: Configure and build the S4 PPC Retro68 targets (German/English, debug/release, profile) and the 32-bit Linux host build, and locate the deployable S4PPC.bin, .dsk and bundle. Use before any hardware or emulator test, after every code change, and when switching toolchains.
---

# Building S4 PPC

All paths relative to the repo root. Machine-specific paths live in the
git-ignored `local.env` (template `local.env.example`).

## Toolchain

Same as JA2 PPC and Mana PPC: Retro68 `powerpc-apple-macos` (GCC 16.1,
universal interfaces) from `RETRO68_TOOLCHAIN`; toolchain file
`$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake`.
The game is MSVC 6 C++ with STL and iostreams, and BB_Support uses C++
exceptions (`CBBException`, `_CxxThrowException`): build with
`-std=gnu++98`, exceptions on, `-fshort-wchar` (the map/save APIs use
16-bit wide strings), Latin-1 input. A build dir is bound to its
toolchain.

SDL2 (`retro68/third_party/sdl2macos9`, submodule) and its port patches
come from Mana PPC (`retro68/cmake/SDL2Classic.cmake`,
`retro68/patches/sdl2macos9/`).

## Configurations (planned, Phase 1)

| Dir | Flags |
|---|---|
| `retro68/build-german-debug` (default for validation) | `-DS4_LANGUAGE=german -DS4_DEBUG_BUILD=ON` |
| `retro68/build-german-release` | `-DS4_LANGUAGE=german -DS4_DEBUG_BUILD=OFF` |
| `retro68/build-english-debug` | `-DS4_LANGUAGE=english -DS4_DEBUG_BUILD=ON` (Phase 9) |
| `retro68/build-profile` | German + `-DS4_PROFILE=ON` (see `s4-profile`) |

```sh
. tools/local-env.sh
TC=$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake -S retro68 -B retro68/build-german-debug -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$TC -DS4_INSTALL_DIR="$S4_INSTALL_DIR" \
  -DS4_LANGUAGE=german -DS4_DEBUG_BUILD=ON
cmake --build retro68/build-german-debug
```

`S4_LANGUAGE` only selects the `Language` value the bundle's
`Config/MiscData1.cfg` gets; the code is the same for all languages.

Host build (logic debugging, 32-bit like the original; headless, log on
stderr): `tools/host_run.sh [--gdb] [--build-only]` (Phase 1, from Mana).

## Outputs

- `S4PPC.bin` — MacBinary for macdbg (`machw.py autotest`, `project_run`).
- `S4PPC.dsk` — HFS image for emulators.
- `S4PPC Bundle/` — app + the game data tree + `options.cfg`. Built from
  local data; never committed.

## Checks after a build

- No new warnings in touched files; `S4PPC.bin` newer than the sources.
- Never commit build dirs, game data, logs or emulator images (the
  pre-commit hook in `tools/hooks/` refuses game data).
