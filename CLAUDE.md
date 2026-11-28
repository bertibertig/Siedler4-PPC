# S4 PPC — Claude Code

@AGENTS.md

Status, findings, plan and open work: `docs/` (plan.md, findings.md,
todo.md). Keep todo.md current when finishing or discovering work.

Sister projects and templates: Mana PPC (`../ManaPower`, the same
"reconstruct from the exe" approach, Phase 0/1 tooling, x86 oracle,
autotest, profiler) and JA2 PPC (`../JA2-PPC/ja2`, the original Win32/
DirectDraw shim layer). Check there before writing a Windows API shim or a
test tool from scratch.

## Tooling

- Skills in `.claude/skills/`: `s4-re` (Ghidra/REA reconstruction),
  `s4-build`, `s4ref` (original under Proton), `mac-hw-test`, `os9-emu`,
  `s4-profile`.
- MCPs: `macdbg` (`.mcp.json`, PowerBook G3 deploy through MacDbgAgent,
  project `s4`; setup in `MAC_HARDWARE.md`) and REA
  (`mcp__rea__*`, user-level) for reverse engineering.
- Machine-specific paths (toolchain, game data, Proton, emulator images)
  live only in the git-ignored `local.env` (template `local.env.example`).
- `game_files/` is copyrighted and must never be committed; the pre-commit
  hook (`git config core.hooksPath tools/hooks`) enforces it.
- Commit author email: sascha.bertleff@proton.me (set in the repo config).
