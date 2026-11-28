# Real PowerBook G3 Test Workflow

Real-hardware tests go through
[macdbg](https://github.com/bertibertig/macppc-debug-interface) (local
checkout `~/Coding/macppc-debug-interface`; its `README.en.md` lists every
tool):

- **MacDbgAgent** runs on the Mac as a Startup Item. It is the FTP server
  (port 2121, passive ports 2122-2129) and a LaunchAPPL-compatible listener
  (port 1984), and it launches, watches and quits apps, takes screenshots and
  sends clicks and keys.
- **macdbg** runs on the Linux build machine as an MCP server (`.mcp.json`)
  and as a CLI (`python3 -m macdbg <cmd>`, same commands as the MCP tools).

No RumpusFTP and no LaunchAPPLServer are needed on the Mac. Runs have no time
limit and no port lock. The skill `.claude/skills/mac-hw-test` has the
day-to-day workflow; this file is the setup.

macdbg is not a source-level debugger: no breakpoints or PPC registers. Use
`S4PPC-Debug.log`, the debug window and the autotest outputs; MacsBug or
another classic debugger is a separate optional tool.

## Build machine (Linux)

- Retro68 `powerpc-apple-macos` toolchain (`RETRO68_TOOLCHAIN` in `local.env`),
  CMake, Ninja, Python 3, FFmpeg.
- A legally owned Die Siedler IV Gold installation (`S4_INSTALL_DIR` in
  `local.env`).
- The macdbg checkout at `~/Coding/macppc-debug-interface` (elsewhere: set
  `MACDBG_HOME` for `tools/machw.py`/`tools/upload_bundle.py` and adjust
  `PYTHONPATH` in `.mcp.json`).
- The checked-in `.mcp.json` starts `python3 -m macdbg mcp` with
  `PYTHONPATH=${HOME}/Coding/macppc-debug-interface`. After a macdbg update,
  restart the MCP server (or use `framework_update`).

### Target and project

Targets live in `~/.config/macdbg/targets.json`, outside the repository
(example: `examples/targets.example.json` in the macdbg checkout). The
PowerBook is target `powerbook-g3-s4` (fixed LAN address, agent port 2121).
An agent password goes in as `${VAR}` from the environment; never commit it.

The port is registered as macdbg project `s4`:

```sh
cd ~/Coding/macppc-debug-interface
python3 -m macdbg project_add --name s4 --target powerbook-g3-s4 \
  --mac-dir "/Powerbook G3 OS922/Coding/MacSiedler" --app S4PPC \
  --repo ~/Coding/Siedler4-PPC --build retro68/build-german-debug/S4PPC.bin \
  --logs S4PPC-Debug.log S4AUTOTEST.log
python3 -m macdbg projects          # check
```

Inside this repository the project `s4` is chosen automatically.

## PowerBook G3

Mac OS 9.2.2 (German system), Open Transport TCP/IP with a stable address
(DHCP reservation or manual).

1. Get `MacDbgAgent` onto the Mac once (macdbg README: `agent_deploy`, or
   floppy/CD and StuffIt Expander), start it and put it into the Startup
   Items folder of the System Folder ("Startobjekte"). From then on macdbg
   keeps it up to date by itself.
2. Optional: set a password in `MacDbgAgent Prefs` (System Folder/Preferences)
   and in the target entry.
3. Quit LaunchAPPLServer and remove it from Startup Items if it is still
   there (both want port 1984).
4. Upload the game data into the project folder once (and after data
   changes): `python3 tools/upload_bundle.py` (resumes; uses the project's
   target unless `--target` is given).

## Build and Run

```sh
. tools/local-env.sh
TC=$RETRO68_TOOLCHAIN/powerpc-apple-macos/cmake/retroppc.toolchain.cmake
cmake -S retro68 -B retro68/build-german-debug -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE=$TC -DS4_INSTALL_DIR="$S4_INSTALL_DIR" \
  -DS4_LANGUAGE=german -DS4_DEBUG_BUILD=ON
cmake --build retro68/build-german-debug
```

The app is `retro68/build-german-debug/S4PPC.bin` (details: `s4-build` skill).

Then:

1. `python3 -m macdbg status` (or the MCP tool `status`): the agent answers.
2. Scripted test (preferred):
   `python3 tools/machw.py autotest tests/autotest/<script>.txt --build retro68/build-german-debug`
   uploads the script, options and build, runs until the app quits and puts
   `S4AUTOTEST.log`, `S4PPC-Debug.log`, screenshots (PNG) etc. into `.hw-out/`.
   Exit code 0 means `result=pass`. MCP equivalent: `project_autotest`
   + `job_wait`.
3. Unscripted run: `project_run` (upload, launch, wait, collect logs into a
   run record; `project_logs`).
4. Files: `ls`, `get`, `put`, `rm`, `tail --path` with absolute agent paths
   (`/Powerbook G3 OS922/Coding/MacSiedler/...`); `screenshot`, `click`,
   `key`, `type_text`, `app_quit`, `ps`; `run_mark` + `commit` record the
   result with a Tested-on trailer.

## Troubleshooting

- `status` does not answer: PowerBook off or asleep, agent not in Startup
  Items, wrong address in `targets.json`, or Open Transport not up. If the
  agent does not start at boot, the Finder may be waiting for a server-volume
  password: move the aliases out of `Systemordner/Server` (macdbg README).
- Port 1984 busy: an old LaunchAPPLServer is still running; quit it
  (`python3 -m macdbg site --command "PREF launchappl_takeover 1"` lets the
  agent do it).
- The app launches but data is missing: the game data must be in the project
  folder beside the app (`upload_bundle.py`), with names over 31 characters
  shortened (`tools/hfs_name.py`).
- The app hangs: `app_quit --who S4PPC`; only a frozen Mac needs the user
  (Cmd-Opt-Esc or restart). Then `get` `S4PPC-Debug.log`.
- MCP tools behave like old code after a macdbg update: restart the MCP
  server.

## Security

The agent gives full file system access and starts programs, without a
password to anyone on the network. Use it only on a trusted LAN, set a
password if the network is shared, and never expose ports 2121-2129 or 1984
to the Internet.

## References

- macdbg: `~/Coding/macppc-debug-interface/README.en.md`
- Real-hardware workflow: `.claude/skills/mac-hw-test/SKILL.md`
- Build: `.claude/skills/s4-build/SKILL.md`, `README.md`, `retro68/README.md`
