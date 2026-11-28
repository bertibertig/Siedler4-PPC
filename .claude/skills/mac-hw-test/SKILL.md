---
name: mac-hw-test
description: Deploy and run a S4 PPC build on the real PowerBook G3 Lombard (Mac OS 9.2.2) through macdbg (MacDbgAgent on the Mac, macdbg MCP/CLI on Linux), fetch S4PPC-Debug.log / S4AUTOTEST.log / profiler CSVs and screenshots, and record the screen with the Cam Link. Use for every acceptance test and every performance measurement; emulators never replace this step.
---

# Real-hardware test on the PowerBook G3

macdbg project `s4`, target `powerbook-g3-s4` (config
`~/.config/macdbg/targets.json`, outside the repo; G3 333 MHz, 384 MB,
Mac OS 9.2.2, Open Transport). It is the same PowerBook as JA2 PPC, Mana
PPC and the other ports; the project keeps S4 in its own folder on the Mac,
`/Powerbook G3 OS922/Coding/MacSiedler` (app `S4PPC`, logs and screenshots
beside it). On the Mac, MacDbgAgent runs as a Startup Item (FTP port 2121
and a LaunchAPPL-compatible listener on 1984); nothing else is needed.
Setup and troubleshooting: `MAC_HARDWARE.md`.

The game data (~790 MB) is uploaded into the project folder with
`python3 tools/upload_bundle.py` (resumes; check names over 31 characters
with `tools/hfs_name.py`).

macdbg's MCP tools (`.mcp.json`) and its CLI are the same commands:
`PYTHONPATH=~/Coding/macppc-debug-interface python3 -m macdbg <cmd>`.
Inside this repo the project `s4` is picked automatically.

## 0. Is the Mac up?

`status` (MCP) or `python3 -m macdbg status`. It answers when the agent is
reachable; `project_status` also shows the folder, the app and autostart.

If the agent does not answer, stop and tell the user the PowerBook must be
switched on (MacDbgAgent starts from Startup Items). Do not fall back to an
emulator for acceptance.

## Fast path: scripted autotest (preferred)

Interactive steps (clicks, keys, screen checks) are scripted instead of
asking the user to operate the Mac. `tools/machw.py` calls macdbg directly
(works even when the MCP tools are not loaded in the session):

```sh
python3 tools/machw.py autotest tests/autotest/m2-main-menu.txt \
  --build retro68/build-german-debug [--capture 75] [--set skip_intros=1]
```

- The script format is documented at the top of `retro68/s4_autotest.c`
  (`wait`, `frames`, `move`, `click`, `key`, `shot`, `expect`, `mark`,
  `log`, `timeout`, `quit`). Coordinates are game screen coordinates (800x600 or 1024x768).
- machw.py uploads the script and an `options.cfg` naming it (`autotest=`),
  deletes old logs and screenshots in the Mac folder, uploads and launches
  the build through the agent, waits until the app quits and fetches the
  results. There is no time limit and no port lock: long traces (10+ min)
  are fine. `--max-wait` (default 900 s) is when a run counts as hung.
- Outputs land in `.hw-out/` (or `--out`): `S4AUTOTEST.log` (with
  `result=pass|...`), `S4PPC-Debug.log`, `S4PROF.csv` (profile builds),
  `S4TRACE.txt`, one PNG per `shot` (exact window surface, including the
  game cursor), `capture.mp4`. A run record goes to `.macdbg/runs/`.
- Exit code 0 only on `result=pass`. Afterwards the bundle's normal
  `options.cfg` is restored on the Mac, so a manual start is not scripted.
- Keep reusable scripts in `tests/autotest/`; write a new one per feature
  and commit it with the feature. Read the PNGs before reporting.
- The same as an MCP tool: `project_autotest --script tests/autotest/x.txt
  [--overrides k=v …] [--capture N]` starts a background job, `job_wait`
  returns the result (run folder `.macdbg/runs/<id>/` or `--out`). machw.py
  stays the preferred shell entry point.
- `python3 tools/machw.py call TOOL '{json}'` issues raw macdbg calls,
  project/target filled in (e.g. `ls '{"path":"/Powerbook G3 OS922/Coding/MacSiedler"}'`).

Comparing with the Windows original: take the same states in the
reference (`s4ref` skill, same coordinates and waits; the
`tests/autotest/ref-*.txt` scripts mirror Mac scripts, e.g.
`ref-shot-minimap.txt` for `m5-shot-minimap.txt`), then
`python3 tools/compare_screens.py WIN.png MAC.png OUT` reports the share of
matching pixels (5 bits per channel, one step tolerance), the differing
32x32 areas and writes OUT-side.png (Windows | Mac | differences in
magenta). Mouse cursors differ by position; everything else should match.

Only ask the user to operate the Mac for things outside the app (control
panels, Finder dialogs, hardware).

## 1. Connection

1. `status` (agent up, version; macdbg updates the agent by itself when it
   differs from the checkout).
2. `project_status` (project `s4`, folder, app, autostart).

## 2. Prepare a bounded run

Agent paths are absolute (`/Powerbook G3 OS922/Coding/MacSiedler/...`).

- `rm` the old `S4PPC-Debug.log` in the folder — always, so the log
  contains only this run. Same for `S4PROF.csv` on profile runs.
  (machw.py autotest and `project_run` do this themselves.)
- If `options.cfg` changed, `put` it into the folder.
- Game data on the Mac only changes when the bundle data changed (rare; ~1 GB).
  Use `ls` on `.../MacSiedler/Config` to check before uploading single files.

## 3. Run (with optional screen capture)

Unscripted run: `project_run` uploads the build into the folder, launches
it, waits until it quits and collects the logs into a run record
(`project_logs` shows them). While it runs: `tail --path
.../S4PPC-Debug.log`, `screenshot` (returns a PNG), `click`/`key`/
`type_text` to drive the app, `ps`. A hung app: `app_quit --who S4PPC`
first; only if the Mac itself is frozen, ask the user (Cmd-Opt-Esc or a
restart on the PowerBook).

Screen capture: `machw.py autotest --capture SECONDS` or macdbg
`video_start`/`video_stop` record the Cam Link. By hand, find the capture
node first: `v4l2-ctl --list-devices`; make sure it is free:
`fuser -v /dev/video0` (never kill another process holding it), then

```sh
OUT=/tmp/claude-1000/s4-capture; mkdir -p $OUT
ffmpeg -y -f v4l2 -framerate 30 -video_size 1024x768 -i /dev/video0 \
  -t 120 -an -c:v libx264 -preset ultrafast -crf 18 $OUT/run.mp4
```

## 4. Collect evidence

- `get` `S4PPC-Debug.log` (or `project_logs` after `project_run`) into the
  scratchpad and read it before diagnosing.
- Profile runs: also `S4PROF.csv` (see `s4-profile`).
- Crashes: `dbg_state` and the run record's crash info.
- Frames from the capture:
  `ffmpeg -y -i $OUT/run.mp4 -vf fps=1/3 $OUT/frame-%02d.png`, then read
  the PNGs and compare them with log timestamps and the Windows original.

Optional macdbg features the port does not use yet: the client library
`client/macdbg.c` (MDB_Log / MDB_Checkpoint / MDB_VAR, live log, crash
detection, profiler) and JSON scenarios (`project_test`). The port's own
in-app runner (`retro68/s4_autotest.c`, options.cfg `autotest=`) stays the
test path.

## Renderers

The port has two renderers (docs/plan.md "Renderers"): software and the
D3D7-based hardware renderer on Apple OpenGL/RAVE. The PowerBook is the
only place where the hardware renderer is tested, verified (against s4ref
with `S4REF_HW=1`) and measured. Run each acceptance scene in both modes
(`LandscapeHardware`/`ObjectHardware` in `Config/GameSettings.cfg`) and
name the mode in every report and every screenshot file name.

## 5. Report

State what was verified on hardware and what was not. A feature counts as
working only when the log and the captured frames both confirm it.
`run_mark` records the result; `commit` adds the Tested-on trailer.

## Status

- 2026-10-30: taken over from Mana PPC; the autotest flow works once the
  port has its in-app script runner (Phase 1 of docs/plan.md).
- 2026-11-28: switched to macdbg (MacDbgAgent, project `s4`); the
  classic-mac-hardware MCP, RumpusFTP and LaunchAPPLServer are no longer
  used.
