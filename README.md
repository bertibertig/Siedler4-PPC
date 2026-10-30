# S4 PPC

A native Mac OS 8.6–9.2.2 (PowerPC) port of **Die Siedler IV Gold** (Blue
Byte, 2001–2003; English: *The Settlers IV Gold*), reconstructed from the
Windows executables. Goal: looks and plays 1:1 like the Windows original.
German first, English second.

> This repository contains **no game code and no game data**. You need your
> own copy of the game (e.g. the GOG release). Everything taken from it
> stays outside the repository.

## Status

Phase 0 (foundations) done 2026-10-30; next: Phase 1 (platform layer) — see [docs/plan.md](docs/plan.md) and
[docs/todo.md](docs/todo.md).

## Setup

```sh
cp local.env.example local.env          # fill in your paths
git config core.hooksPath tools/hooks   # refuses commits of game data
tools/ghidra_headless.sh import         # analysis database in re/ghidra/
tools/s4ref.sh start                    # original under Proton (private display, for tests)
tools/s4ref.sh shot .s4ref-out/menu.png
```

## Layout

| Path | Content |
|---|---|
| `retro68/` | PPC target: `S4Main/`, `BaseLib/`, `Engines/` reconstructed game, `Platform/` Windows/Miles/Bink API layer (from Phase 1) |
| `re/` | `symbols/` names and types, `formats/` data formats, `scripts/` Ghidra scripts |
| `tools/` | Proton reference, Ghidra wrapper, emulator and hardware test drivers |
| `tests/autotest/` | Scripted test runs (same scripts for Mac, emulator, host) |
| `docs/` | Plan, findings, todo |
