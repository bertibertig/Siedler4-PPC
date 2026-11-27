# Handoff notes (2026-11-27, evening)

For the next session working on S4 PPC. The detailed state lives in `docs/todo.md`
("Start here" and the Phase 5 work list, item 0. "Tutorials 1-12 through"), `docs/findings.md`
and `docs/playtest.md`; this page is only the short version.

## State

- Milestone m5.14 is published (tag and release): the tutorials' arrows, the minimap click
  and the border stones, verified on the PowerBook (software renderer).
- Tutorial 6 is in progress: the storage area works on the host (steps 1-7 of the tutorial's
  Lua): CStorageBuildingRole, the trade piles (kind 4), the sector's storage lists, network
  message 5044, the storage window (dialog 0x17) and its side bar (dialog 0x32). Findings
  "The storage area". Verified on the PowerBook (software renderer).
- The owner asked to finish Phase 5 (exit: the tutorials and the first Roman campaign
  mission play like s4ref). Estimate given 2026-11-27: 4-8 weeks of sessions; the plan is
  "playable to the end" first for T6-T12 and the mission, the tick-exact trace later.

## Next

1. Tutorial 6 on: the vehicle hall and the vehicles (CVehicle/CCart, the cart, the
   foundation cart, VILLAGE), the free carriers' menu, the second marketplace and the
   donkeys' trade (docs/todo.md item 0. has the list in the script's order).
2. Then T7-T12 (missing Lua functions listed in docs/todo.md), then the AI players and
   the fighting for the first Roman mission.

## Testing

- **The PowerBook is connected again** (2026-11-27). The classic-mac-hardware MCP's GitHub
  repository is gone; `tools/machw.py` and `.mcp.json` run the copy in
  `~/.local/share/classic-mac-hardware-mcp` (override with `MACHW_MCP_FROM`). If that
  folder is lost, the uv cache (`~/.cache/uv/git-v2/checkouts/*/4a5c9a2`) may still hold it.
- Host first: `tools/host_run.sh --build-only`, then from an output folder
  `S4_HOST_SCRIPT=$PWD/../../tests/autotest/<script> ../../tools/host_run.sh`.
- Reading a tutorial's Lua (stays outside the repository):
  `uv run --no-project --with unicorn --with pefile python` with `tools/s4_chunks.py`'s
  `chunks()` and `tools/x86oracle/unpack.py`'s `Unpacker` on map chunk 0x10. Lua
  constants (building, good, control ids): `tools/lua_tables.py`'s `constants(pefile.PE(exe))`.

## Pitfalls

- Don't edit `retro68/` while `tools/regress.sh` runs (it rebuilds before each case).
- `re/symbols/functions.csv` is not sorted across modules: edit rows in place, append new
  ones, never re-sort.
- Input handlers: the state machine's table is at handler * 4 (0x004AA8xx `movl $fn,
  N*4(%reg)`), registered with (state, event, handler) by 0x0059BA60.
- Dialog callbacks are registered by `push fn; push dialog; push gui; call *0x5C12AC`.
