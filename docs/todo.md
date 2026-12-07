# Todo

Sorted by category since 2026-11-03 (owner): **1. Needed for a running/
playable port** and **2. Performance** are the main focus; **3. Polish**
(small deviations from the original, about the last 5 %) comes at the end;
**4. New features** not in the original come after that.
The phases and milestones of docs/plan.md stay the roadmap; each open item
names its phase in brackets. Finished work is kept by phase under "Done"
at the end.

## Start here: Phase 5 (updated 2026-11-09, for the next session)

Phase 4 is closed; the work is the simulation, the block "Playing [5]" below with its
"Phase 5 work list by the trace". Way of working: read the first differing line of the
logic trace, reconstruct what the original does there (`s4-re`), run, compare; a piece
counts as done when it matches on the PowerBook. Each milestone is documented and
published (below). Background: findings "The logic trace", newest "The first building site".

Faster tests (findings "The speed keys and the minute skip"): F12 (840 ticks without
pictures) and Numpad 1-6 are in the port; the pioneers script with F12
(`m5-trace-t5-pioneers-f12.txt`) is equal for 13990 ticks on the host (4:46 min) and on the
PowerBook (356 s of game). F12 in references: `ref-trace-t5-towers.txt` (s4ref's trace misses
the skipped ticks, so only where no input falls; compare with `compare_ticks.py --gaps`).

Where it stands (last published: m5.12, tag and release m5.12):

- Tutorial 1: 967 reference ticks with the original's seed and counter. Expected output: one
  different line (tick 712, only with `--strict`); the entities at tick 967 all equal (the
  three flag differences were the soldiers' list flag 0x40000000, 0x00455740).
- Tutorial 5 without input: reference `.s4ref-out/t5-17k-trace.txt` (16812 ticks,
  `tests/autotest/ref-trace-t5-17k.txt`, 1200 s of trace; port `m5-trace-t5-17k.txt`, ~35 min
  on the host): all 16811 ticks line-equal and seed-equal (host, 2026-11-06; the 8k one
  `m5-trace-t5-8k.txt` stays the PowerBook check). Nothing left to find without input.
- Tutorial 5 with input: reference `.s4ref-out/t5-tower-trace.txt` (`ref-trace-t5-tower.txt`,
  600 s, 14688 ticks: "Weiter!" x5, the small tower, the camera to the world cursor, the
  tower on (128, 191)), port `m5-trace-t5-tower.txt` (the same clicks through the build
  menu and the placement mode): equal to tick 2600, and with the same clicks run on to tick
  7400 (all of the reference's ring, 7438 ticks; host). The PowerBook: 2600 ticks equal
  (script order). On the PowerBook a click counts
  at its frame's tick (the order went out at 655), so `m5-trace-t5-tower-net.txt` (the
  order by the script command `net 5025 0x2e 0x00bf0080` at tick 628) is the tick-exact
  check there (1850 ticks). In: the network's even-tick delay, placement 0x00427610,
  levelling 0x00426D90, the site 0x00424750 with the lists and counts, CBuildingSiteRole
  (states 2-5: diggers, material, the ground taken, builders, the work, Ready), the digger
  (CDiggerRole), the builder (CBuilderRole), the finished tower's role (0x0041F3D0), the
  tower's soldier (called at 1653, in at 1750), the stonecutter in the new land (the stone
  search, own stones, their sizes, 1852-2520); findings "The construction", "The tower's
  soldier", "The stonecutter and the stones".
- The long run: reference `.s4ref-out/t5-tower-long-trace.txt` (21037 ticks, the tower script
  without its last wait plus 7 x "wait 200", 1500 s of trace), port
  `m5-trace-t5-tower-21k.txt` (placement click at tick 629: this reference sent the order at
  630, run at 633), ~45 min on the host: all 21000 ticks line- and seed-equal (2026-11-06).
  The one line `compare_ticks.py` shows (tick 2517, EcoSector `seed 0x000001f3, counter 16`)
  is a torn read in the reference, not the port. The tutorial waits at "Weiter!" (text
  "Jetzt hat Ihr Steinmetz Zugang zu den Felsen") from at least 200 s after the placement to
  the end; nothing left to find with this input.
- The demolish mission (2026-11-07): reference `.s4ref-out/t5-demolish-trace.txt`
  (`tests/autotest/ref-trace-t5-demolish.txt`, 13995 ticks, the tower order at 629/631, the
  demolish order **message 5002 (0x138A), wparam 0x1AB = entity 427, sent 5049, run 5051**),
  port `m5-trace-t5-demolish.txt`: the tower clicks, "Weiter!", the tower selected with a map
  click, the building window (dialog 0x10), the bomb, the question (dialog 0x2B), thumb up;
  host: all 5600 ticks line- and seed-equal, and the shots match `dm-1.png` to `dm-3.png`
  (the window, the question, the tower gone, the soldiers and the stones, the build menu
  back, "Sie können auch mit Pionieren neues Land einnehmen."). `m5-trace-t5-demolish-net.txt`
  sends the order by `net` (the PowerBook's tick-exact check). Findings "The demolish", "The
  building window and the demolish through the GUI".
- The pioneers (2026-11-07): reference `.s4ref-out/t5-pioneers-trace.txt`
  (`tests/autotest/ref-trace-t5-pioneers.txt`, 13994 ticks: the demolish mission, "Weiter!",
  the figures tab, the settler production page, 3 x 5 pioneers, the pioneers sent to the world
  cursor (137, 167)), port `m5-trace-t5-pioneers-net.txt` (the orders by `net`: 5039 three
  times, 5014 at 6210; the GUI only where the Lua script needs it): host, all 13990 ticks
  line- and seed-equal; PowerBook the same with F12 (`m5-trace-t5-pioneers-f12.txt`) (the pioneers claim the land, step 19 adds the swordsman at 12748, the
  tutorial at step 20 "Bauen Sie einen kleinen Turm"). In: the specialists' requests
  (0x0049BF00/0x0049BF80), CPioneerRole, the order 5014 through the network delay, a killed
  entity out of the selection, the player's settler table 0x0072CDD8, `Settlers.Amount`,
  `Settlers.IsSelected`, `Settlers.AmountInArea`, `Game.IsAreaOwned`; findings "The pioneers".
- The towers in the pioneers' land (2026-11-07): reference `.s4ref-out/t5-towers-trace.txt`
  (`ref-trace-t5-towers.txt`, 28498 ticks, recorded with F12 in ~15 min; 16478 ticks in the
  trace, the rest skipped): the pioneers mission, the small tower on (152, 151) at 15001,
  the lookout tower on (185, 168) at 18212, the tutorial at step 23 ("Sie können nun eine
  andere Siedlung ..."). Port `m5-trace-t5-towers.txt` (orders by `net`, F12 between them):
  host, every recorded tick seed- and line-equal (`compare_ticks.py --gaps`, 291 cut ticks
  left out), 6 min; PowerBook the same (515 s of game). In:
  CLookoutTowerRole, the carrier's goals 0xA/0x25 and 0x18 (the lookout's inhabitant walks in).
- Tutorial 5 to its end (2026-11-09): reference `.s4ref-out/t5-eye-trace.txt`
  (`ref-trace-t5-eyecatchers.txt`, 30414 ticks; the towers by hand, the eye catcher bar,
  five eye catchers 0x40-0x44 at 26318-27201, the win at step 28, "Beenden!"), port
  `m5-trace-t5-eyecatchers.txt` (orders by `net`, the bar through the GUI): host all 30400
  ticks seed- and line-equal, ~8 min; PowerBook (debug build) the same, all 30403 ticks equal, ~10 min, the win scene shown. In: the eye catcher bar (button
  0x224, event 0x1CA, handler 0x41, 0x00426990, dialog 0x34, the GUI manager's
  0x25E/0x25F/0x260), gActiveMenu for 0x1AD-0x1CB, `Tutorial.Won`/`Exit`, the game's end by
  event 0x17, and the animals' AwayFromEnemy fix; findings "The eye catchers and the end of
  Tutorial 5". Not yet: the zoom (Tutorial.SetZoom 40), the main menu's mode 3 after a
  tutorial (the port goes to the main menu), the end dialog of other games (0x261).
- Tutorials 1-4 on the PowerBook (2026-11-27, m5.13): `m5-play-t1..t4.txt` all to `TUT_END`,
  result=pass (153/157/298/410 s with F12). Playtests and the regression suite:
  docs/playtest.md, `tools/playtest.sh`, `tools/regress.sh`.
- The tutorial's arrows (2026-11-27, owner's playtest): the red world cursor
  `Tutorial.SetWorldCursor` (CEffects object effect 0x39, `Effects.cpp`, drawn through
  `IGfxEffects` in the object pass) and the yellow GUI marker `Tutorial.SetMarker`
  (dialog 0x39, event 0x26E, bobbing on timer 0x15) with ClearMarker/DeleteWorldCursor;
  host and QEMU equal to s4ref's `t5-mark1.png` (`m5-shot-t5-markers.txt`); findings
  "The effects and the tutorial's arrows". PowerBook (software renderer): the same
  script result=pass, both arrows drawn.
- The minimap click and the border stones (2026-11-27): left click on the minimap moves the
  camera (0x004C7D64), right click sends the selection there (0x004C84B6, event 0x1E0);
  the border stones (light bit 7, the owner's stone of file 5 job 0x215 through
  SetIndexBorderstone/PutLandscapeObject, drawn in the object pass 0x18C11FAC). Host equal
  to s4ref (`m5-shot-minimap.txt` / `ref-shot-minimap.txt`: the same camera, the stones on
  the same tiles); findings "The minimap click and the border stones". PowerBook (software,
  2026-11-27): the same script result=pass, 99.98 %/97.7 % equal to the host; milestone m5.14.
- The zoom (Tutorial.SetZoom) is deferred to the polish phase (findings "The zoom"): the
  tutorials use 17 (the port's view) except T3 (15) and T5's win scene (40).
- **Next**: the rest of "Tutorials 1-12 through" (below, 0.).

```bash
# Host build and the two scenarios (T5 to 896 ticks: m5-trace-t5-896.txt, timeout 600) (S4TRACE.txt lands in the working directory, git-ignored;
# stderr goes to the log). Expect "Init tail: equal" and the numbers above.
tools/host_run.sh --build-only
S4_HOST_SCRIPT=tests/autotest/m5-trace-t5-8k.txt timeout 2400 tools/host_run.sh   # ~15 min
tools/compare_ticks.py .s4ref-out/t5-8k-trace.txt S4TRACE.txt --ticks 8360
S4_HOST_SCRIPT=tests/autotest/m5-trace-t5-tower.txt timeout 900 tools/host_run.sh   # input, 2600 ticks
tools/compare_ticks.py .s4ref-out/t5-tower-trace.txt S4TRACE.txt --ticks 700
S4_HOST_SCRIPT=tests/autotest/m5-long-t1.txt timeout 400 tools/host_run.sh
tools/compare_trace.py .s4ref-out/t1-trace.txt S4TRACE.txt --ticks 967 --ignore PostAIEvent
tools/compare_entities.py .s4ref-out/t1-entities.txt m5-long.txt
# Mac builds (run cmake on the folder first after adding a source file):
cmake --build retro68/build-german-debug -j8
cmake --build retro68/build-profile-nolog -j8
# PowerBook (macdbg project s4, target powerbook-g3-s4; the same trace comparisons on OUT/S4TRACE.txt):
python3 tools/machw.py autotest tests/autotest/m5-trace-t5-8k.txt --build retro68/build-german-debug --out OUT  # ~11 min, keep hands off the PowerBook
python3 tools/machw.py autotest tests/autotest/m5-long-t1.txt --build retro68/build-german-debug --out OUT
python3 tools/machw.py autotest tests/autotest/m5-soldiers-perf.txt --build retro68/build-profile-nolog --out OUT
tools/s4prof_report.py OUT/S4PROF.csv
# Reading the original (never save the output in the repository):
tools/decompile.sh 0x0049C6E0 | grep -v "^ *$" | cut -c1-100
tools/pe_vtable.py 0x5C7890
objdump -d game_files/Exe/S4_Main.exe > SCRATCHPAD/s4.asm
tools/trace_events.py .s4ref-out/t5-trace.txt      # events per tick
# A new reference, only if needed (75 s for 300+ ticks); a function's calls in the original:
tools/ref_trace.sh tests/autotest/ref-trace-t5.txt .s4ref-out/t5-trace.txt 75
tools/s4ref.sh bpwatch OUT HEXADDR                 # also rngwatch: who draws, per call
```

`.s4ref-out/` (references) and `re/ghidra/` (database) are git-ignored and stay on this machine;
`.s4ref-out/t5-trace.txt` has 896 ticks, with the reference's orders from later ticks on.

Next, in this order:

0. **Tutorials 1-12 through** (owner 2026-11-09): play all the tutorials (Einführung) one
   after the other in the port, from the tutorial menu to "Beenden!", to test that the
   functions they use work and that each can be played to its end. For each: read its Lua
   script (map's script chunk), record an s4ref reference with F12 between the inputs,
   mirror it as a port script (orders by `net`, the GUI where the Lua waits for it), compare
   the trace, fix what differs; then on the PowerBook. Done so far: Tutorial 5 (to its end,
   trace-equal, 2026-11-09). Played to "Beenden!" in the port on the host (2026-11-09, no
   s4ref reference of these runs yet, owner: "similar and working first"): Tutorial 1
   (`m5-play-t1.txt`), Tutorial 2 (`m5-play-t2.txt`); after "Beenden!" the tutorial list
   comes back (main menu mode 3). The Lua functions the later tutorials call and the port
   lacks (logging stand-ins): T4-T10 `Tutorial.SelectNextBuilding` (event 0x198 with the
   type, not handled by the input machine), T5 `AI.DeactivateAllPlayerAIs`, T6
   `Buildings.GetTarget`, `Vehicles.Amount/AmountInArea/IsSelected`, T7/T9
   `Buildings.IsWorkingArea`, `Magic.CurrentManaAmount/IncreaseMana`,
   `Statistic.SpellsCast`, T8 `Buildings.GetInhabitantAmount`, `Settlers.SetHealthInArea`,
   T10 `Goods.GetAmountInArea`, T11 `AI.SetPlayerVar`, T12 `Game.IsAreaGreen`. Deviations
   found while playing (for later, block "Tutorial play-through" under 3. Polish).
   **Tutorial 6** (2026-11-27, `m5-play-t6.txt`, host, regression case `play-t6`): steps
   1-22 play: the storage area (findings "The storage area"), the vehicle hall making a
   cart, the cart's window and the foundation cart (findings "The vehicle hall, the cart
   and the foundation cart"), its loading, the drive to (153, 173) and VILLAGE (findings
   "The foundation cart's loading, driving and VILLAGE"), the pioneers made carriers and two
   diggers and builders from the free carriers menu (findings "Pioneers into carriers and
   the free carriers menu"): the text TUT_06_014 (step 23). Next, in the script's order:
   the donkey for a finished cart (CDonkeyRole; the port finishes it at once),
   CCart's OnKilled (0x00462970), the ferries and the vehicles' queued/attack tasks, the map's catapult at (153, 139) (skipped,
   0x0046BD00), the second marketplace (HOUSE_KIND_TRADE: its target
   PORTCONTEXT_CMD_TARGET, `Buildings.GetTarget`, the goods out bar, the donkeys, the trade
   piles' states 1/3/4), five small towers. The extracted Lua scripts of T6-T12 lie in the
   scratchpad only (never in the repository); `tools/x86oracle/unpack.py` unpacks map chunk
   0x10 (`uv run --with unicorn --with pefile`).
1. **Tutorial 5 after the pioneers** (equal to 13990 with the orders by message): the
   pioneers' GUI: the figures tab 0x25F (dialog 4, callback 0x0056E9E0), 0x2E9 -> event 0x1AF
   -> FSM handler 0x2E (the page's data 0x00794108, fill 0x00457620) and 0x25A kind 0x1E ->
   dialog 0x1E (callback 0x00567D90, fill 0x00567CC0/0x00567A40), the 0x25C refresh, the
   arrows -> 5039, the right click -> 5014, then a GUI port script mirroring
   `ref-trace-t5-pioneers.txt`; Tutorial.SetWorldCursor (0x004BC880). Left from the
   pioneers: negative specialist requests (back to carriers), the pioneer events 0x18/0x19,
   ships (0x00452E80, 0x0046C610), the save game of the role, the statistics of the player's
   settler counts (0x004B9020/0x004B90B0), the ChangeType parts +0x21 and the role +0x48 ==
   0x13. Left from the demolish: the enemy check
   before it (0x00433290 / 0x0051CDB0, logged "unported"), the window's tooltips, the
   soldier buttons' events (0x3F8-0x3FC, 0x1BB/0x1BC), the health bars' real values (100 for
   all now), the windows of the other roles (+0x58, "the window of building ... unported"),
   the building pictures and names of non-military types (0x005706B0, 0x00571A90), the
   window's scroll arrows, the flag on the building picture (player flag), the original's
   GUI layer surfaces in game mode (findings "The building window ...": the port makes a new
   surface for a dialog of another size). Left from the stones: type 0x29 placed with stage 0 (the pool's header, not reproduced), the
   AI events of the tiling (12-15). Left from the tower's soldier: sending a soldier out (0x004332C0's
   0x00434680, 0x004335C0, 0x004337C0, 0x004336F0, and the enemy check 0x0051CDB0 with its
   count grid 0x00820324), the soldier at the door (0x00455B50, building +0x10), the damage
   state (0x00432AE0), the messages 0x99D/0x2BD and the AI events 10/0x12, a tower taken by
   an enemy (0x00432430's other branch), the soldier events 7/9/0x18/0x19/0x1C. Left from
   the construction: types 0x31/0x50
   (states 6-8), the water lines of a site, the urgent sites' holds (sector +0x14-+0x1D,
   role +0x1B8-+0x1BC: who sets them), the selected site's window (+0x58), the statistics
   (0x004B92C0, 0x004B9420), message 0x1FD; the common abort 0x00459470 is in for diggers and
   builders only (`LeaveWork`), the other roles still use the AssignJob stand-in.
   Not in yet from
   the placement: types 0x1F/0x20 (0x00427DD0), the dark tribe (0x00427E30), the Manakopter
   hall, the removal from the per-type lists, the
   sector's +0x18 and the role's +0x1B9 (who sets them). The site's picture (0x0042B2F0) is
   not compared with s4ref yet. AddBuildingAround could use PlaceBuilding mode 0 now.
   GUI: the build menu (pages, the five dialogs' buttons and labels) and the placement
   (state 4, map click -> 5025, right click ends it) are in (findings "The build menu and
   placing a building"). The markers of the possible places and the building under the
   pointer are in (findings "The placement markers"; s4ref and PowerBook equal). Not yet:
   the preview for types 0x1F/0x20 (0x00427DD0), the site's
   picture in GfxEngine (0x18C17350, "unported: GfxEngine building site"), the labels'
   refresh after a change (the panel 0x00A32A28's refresh, event 0x25C), the hover
   counters of pages 1-4, the tooltips, the sector button, the player flag 0x007D19DC,
   s4ref's 0 counts on Tutorial 5's page 4 (the port counts the map's buildings),
   the marker dialog's tooltips (0x0056DA60).
   Stand-ins left from the after-m5.10 work: the ranch's +0x9C/+0x9E (picture only), the
   resource map's 3x3 sums (0x0050E430) and incremental update (PostAIEvent type 2,
   0x0050E9A0), the AI's update besides the sweep (0x0050AFC0).
2. **The transports, rest** (m5.8 has requests, dispatcher, carrier job 0x98; the building
   site's material comes this way, equal to the original): a pile's carriers when it leaves
   its building (0x0041A790), output piles'
   offers (0x0049D980, 0x0041AA00; kind 0's update 0x0041C1D0), storages (0x0049B360, +0x1CC),
   merging requests in TakeOver, script event 0x0047E050, carrier goal 0x14 and its other
   events, pile event 7. A requester whose role has no input pile scores 0 in the port (the
   original reads a stack value there).
3. **Performance** (m5.9): T5 with soldiers 70.1 ms median per picture, p95 86.4 ms (m5.8:
   82.6), logic 2.0 ms. GfxEngine's UpdateWorldPosition (path wear) redraws the whole landscape,
   10 frames of ~120 ms: redraw only the changed tiles. Before that (m5.8): Compose
   39.4 ms and objects 18.6 ms stay above m5.1's ~31 and ~10; the budget is used up.
   Measure again as the settlers start working.
4. **Stand-ins and gaps from m5.7**, take them when the trace asks: the messages "no
   carrier" 0x99B (0x004F5E80) and "no tool" (0x0049BD40); a residence's settlers limit (0x0072CDDC,
   needs the player's settler counts); the Enter's special cases
   (simple type 0x1B, workshop +0x17E); statistics
   0x004B91A0; pile event 7; a priest's goals and events (only 0x11 is in); other roles with
   a home (hunter, gardener, ...) have no port yet. Small temple's Enter uses the common one, unread.
5. **Small differences**: flags bit 0x40000000 on 382-384 (in the tower at 115, 90) at T1's
   tick 967. The reference's updates without a registration line after three one-tick
   waits (T1 tick 712, T5 ticks 34, 54, 60...) keep seed and next update equal; cause not known,
   the port does not copy it. `tools/compare_ticks.py --strict` shows them.
6. **Planner, not in yet**: cases 3-6 (alliances), danger cost 0x00518F80 (flag 0x20), path
   0x00519160 (flag 0x80), block lists 0x0083DC2C / 0x00522F50, water blocking 0x00522750,
   0x005229C0, EcoSectorSplit, followers and walk kinds 3/4. Assumptions to check when
   they get exercised: 0x00520EC0's second argument, 0x00521F30's return, the start of
   0x00520980's spiral, the owner in 0x00522A40's key. Logic peaks of 139 ms in a walk.

Where the m5.10 code is: `MapObjects/Settler/WorkerRoles.cpp` (`CFreeWorkerRole`: goals 0, 2, 0xD,
0x1C-0x1E, `UpdateJob`); `MapObjects/Tree.cpp` (`WorkDone`, stages 4/9/10); `MapObjects/DecoObject.cpp`
(`Release`, `Remove`, `List`, pooled plants, `CPlant` copy and `TakeResource`, `~IDecoObject`);
`MapObjects/MapObjectMgr.cpp` (`DeleteEntity`); `MapObjects/Building/Building.cpp` (SEARCH_GRAIN,
`UpdateSmallTemple`, the small temple's Enter, the farm's pile). Stand-ins left from m5.10: the tree's fall
sound 0x60, a free worker whose target is gone (0x0044AB80) or who got no good, the small temple's
statistic 0x004B7430, CPlant's faster growth (flag 0x100000), the free worker's GO_VIRTUAL offset is
not drawn (the settler stands on its tile).
Where the m5.9 code is: `MapObjects/Building/Building.cpp` (`UpdateFarm`, `UpdateForester`,
`UpdateProduction`, `UpdateMine`/`MineWork`/`MineEat`/`MineTry`, `MarkInputs`, `SearchTile`);
`Economy/EcoSector.cpp` (`ChooseProduct`); `MapObjects/DecoObject.cpp` (`Reserve`, `CanPlace`,
`PlantObjectType`, `CPlant`); `MapObjects/Tree.cpp` (growth, copy); `MapObjects/MapObjectMgr.cpp`
(`WearPath`, `FadePath`); `MapObjects/Settler/WorkerRoles.cpp` (free worker events 5/6, goal 0x19);
GfxEngine `Landscape.cpp` (`CanChangeGround`, `UpdateWorldPosition`). Where the m5.8 code is: `Economy/EcoSector.cpp` (`RequestGood`, `UpdateTransports`, `Transport`,
`Distribution`, the priority tables); `MapObjects/Pile/Pile.cpp` (`ReserveDelivery`, `PutGoods`,
the input pile's request); `MapObjects/Building/Building.cpp` (role `InputPile`, `DeliveryPile`,
`GoodsArrived`); `MapObjects/Settler/CarrierRole.cpp` (event 0xA, goals 0x13/0x15, `GoBack`);
`BaseLib/ConfigManager` (`GetArrayInt`, `NAME[n]=` arrays). The m5.7 code: `Economy/EcoSector.cpp` (`RequestWorker`, `NearestSettler`);
`MapObjects/Building/Building.cpp` (`CWorkBuildingRole`: `LogicUpdate`, `RequestInhabitant`, `Enter`,
`UpdateResidence`, `UpdateBigTemple`; `CBuilding::Link`, `Broadcast`); `MapObjects/Settler/CarrierRole.cpp`
(events 1, 0x16, 0x17, goal 0x27, `ChangeToWorker`); `MapObjects/Settler/WorkerRoles.cpp` (`CHomeWorkerRole`,
`CHouseWorkerRole`, `CFreeWorkerRole`, `CPriestRole`); `MapObjects/Settler/SettlerRole.cpp` (`SettlerAnimList`, the
tribes' fallback to the Romans, `CheckHome`, `SetDestination`); `MapObjects/Pile/Pile.cpp` (`SetEvent`, event 8).

Things that cost time:

- The source files under `retro68/S4Main/` are latin-1: edit them with that encoding.
- Offsets: settler role +0x10 UpdateWalk, +0x14 MakeWalking, +0x18 LogicUpdate, +0x1C Update, +0x24
  NextGoal, +0x28 StartGoal, +0x2C Init, +0x38 event to goal, +0x40 Abort, +0x50 slot, +0x7C CheckHome.
  Building role +0x0C update, +0x18 Init, +0x4C Enter, +0x78 request. Entity +0x44 slot, +0x50 SetEvent,
  +0x64 LogicUpdate, +0x6C its events, +0x74 link, +0x7C broadcast.
- `g_gameLogic.Random()` already returns `>> 16 & 0x7FFF`: the original's `(r >> 16 & 3) + 1` is
  `Random() & 3`. 0x00A326C0's +0x2C and 0x00A32A04's +0x4C are the same generator.
- The decompiler can drop a stack argument (0x00458FE0 pops three, it shows two): check `ret $n`.
  Function bounds in `re/ghidra/export/S4_Main.exe.jsonl` can be wrong too.
- XML names can mislead: the residence's count is `<dummyValue>`, `<settlerNumber>` is 0 there.
  The tag of an offset: look for the `push $string` before the store in the loader.
- A dump of game XML for reading: a temporary `fopen`/`fwrite` in the loader, to the scratchpad, and
  restore the source (`tools/s4_lib.py --extract` needs unicorn, not installed).

A milestone (owner's rule): when a piece works on the PowerBook, `docs/milestones/<m>/` with
screenshot and README (machine, builds, scripts, what was verified, timing, stand-ins, not
verified), a row in `docs/milestones/README.md`, plan.md's line, findings, this list and
`re/symbols/functions.csv`. Ask before commit and push. Release: `.host-out/release-<m>/` with
`S4PPC.bin`, `S4PPC.dsk` (build-german-debug), `S4Fonts.dat`, `S4Fonts-LICENSE-OFL.txt` (from the last
release folder) and `notes.md` (form: `gh release view m5.7`), then tag and `gh release create --latest`.

Other notes:

- Animals, still to do: ambient effects (own generator +0x17C, draw nothing from the
  logic's), sounds, events/hunting; compare their pictures with s4ref. The resource
  map's updates during the game (AI messages 0x0050B0A0: 0x0050E9A0, 0x0050EAC0;
  needs `PostAIEvent`), its neighbour sums and steepness split for the AI.
- Fleeing (`CLandAnimal::Think`) needs the settlers in the block lists; door settlers
  and vehicles' lists follow 0x00526010's callers only roughly (ctors; a tower's
  soldier leaves on Enter). Check them when a fleeing animal differs.
- Stand-ins to replace when the trace asks: the sectors in `CWalkingNormal` (the
  tile's owner / ground instead of the regions), the blocked branch of 0x00524700's
  random draw (only read from a confused decompile, check with objdump), the default
  job lists per tribe (the original shares tribe 0's; JobInfo.h), AddSoldier's free
  tile test (0x00426C20), carrier wear (0x004019E0), goal triggers.
- `tools/s4ref.sh rngwatch` shows which code draws from the RNG, per call.
- Input: `tick <n>` in a port script, ticks of the original's orders from
  `tools/trace_events.py` (Tutorial 5: ref-trace-t5.txt). The tick a click takes
  to arrive has not been compared yet.
- Rules that apply here: a host check is a step, not the result: a piece is done
  when it matches on the PowerBook. No rabbit holes (~95 %): what does not feed the
  logic waits for the polish list. Measure performance on the PowerBook as the
  settlers grow (`s4-profile`).
- Leftovers of Phase 4 ("Game start, map and landscape") block nothing; take them
  when something needs them: fog alliances with the AI, fog in saves and add-on
  textures in Phase 7, the map reader if the trace points at it.

## Status

Status 2026-11-04: Phases 0-3 done (m1.1-m1.3, m2.1-m2.3, m3.1-m3.6:
every front-end screen, scripted and compared on the PowerBook); Phase 4
closed (m4.1 map, landscape, objects, GUI in game; m4.2 hardware landscape
on RAVE; m4.3 free game; m4.4 random maps; hardware objects moved to Phase
8; the items still marked [4] below are its smaller leftovers); first
Phase 5 pieces (logic tick, soldiers walking by order). PowerBook: 60 ms
per picture in Tutorial 1, 71 ms in Tutorial 5 with moving soldiers.

## 1. Needed for a running/playable port (main focus)

In order of work within each block; the blocks follow the path a player
takes (menus -> game start -> playing -> saving).

### Front end [3]

- [ ] GameSettings.cfg leftovers (read/write done 2026-11-03, findings
      "GameSettings.cfg"): the hardware probe and fallback of 0x004EC270
      (the port defaults LandscapeHardware to 0); check whether ConfigFile's
      symbolic `<NAME>` values (0x00597DC0) are still missing.
- [x] Random map (2026-11-04, findings "Random maps compared"): screen,
      preview, code, Start -> settings -> game, PowerBook
      (`tests/autotest/randommap.txt`). Open: clipboard buttons stay inside
      the program; save games of random maps (holder +0x34) [7]; lobby
      paths only logged [10].
- [ ] Mission CD and Add On in the main menu (0x1B59, 0x1F41: logged, no
      screen): s4ref opens their campaign screens with the tribes and the
      settle/conflict missions [7]. The other product checks are done:
      main menu, map list and the front-end walk compared with products
      (m3-frontend.txt 2026-11-04, host: as before).

### Game start, map and landscape [4, leftovers; none blocks Phase 5]

- [ ] Fog: alliances (0x00807700), saved games (chunk 0x87), the
      explored-map check (0x0051A470). The territories' part done
      (2026-11-03, PowerBook: m4-freegame.txt, m4-tutorial1.txt).
- [ ] The game's map reader 0x004015E0/0x004043E0 (MapFile.cpp is a
      stand-in, but the map's entities 1-406 equal the original's, so it
      blocks nothing in Phase 5); the rest of 0x00402790 (object layer, flags arrays);
      map chunk contents, the random-type chunks in S4_Main.
- [ ] Where the triangle size 0x17DC28 and the GUI width 212 come from
      (CGameRun::Init / zoom setting); the camera's +0x30 margin.
- [ ] Landscape texels (polish): 34.6 % identical in Tutorial 1, the
      means match; needs 0x18C2E8CB's exact edge/attribute setup
      (findings "Fog of war").
- [ ] Add-on textures (file 0x29),
      gfx.class at run time (does the game change 0x18C33A8C?).
- [ ] CGfxManager shadow index (.sil 0x00585270) and the other files of
      0x00583D80; the game screen's move/zoom pointers (BlitMoveCursor).
- [x] Minimap colour/owner callbacks (0x18C10C90, 0x00402DD0, owner
      0x00402F90) and the players' lobby colours (2026-11-03, PowerBook).
      Open: the display mask comes from the game loop's first GUI
      message 0x6A (port: 7, what s4ref shows), the light blue of
      0x007D1494 (MINIMAP_COLORS defaults read 0xBF), the territory fill
      colours 0x007D1520, entity kinds 2/4.

### Playing: game loop, script, GUI, simulation [5]

- [ ] The free game's game: AllGreen now shows the castle with its
      soldiers and the big temple, and the script runs (2026-11-03,
      findings "Start resources"); start resources by
      StartResources.txt work but no single player map uses them
      (random maps, Phase 4 MapGenerator). Fog of war (CFogging), the
      tribe's build menu icons (Gfx 9/19/29/39) and the text window
      opening with the first text done (2026-11-03, PowerBook:
      m4-freegame.txt). Open: Lua AI.* functions (stand-ins).
- [ ] Territories (Pathing/Tiling.cpp, 2026-11-03): owners from map
      chunk 6, claims of occupied towers/castles (0x00401E30), border
      bits, fog and minimap done. Open: the tiling's regions, links and
      eco sectors (0x00520270-0x00520B30, AStarTiling), a building that
      loses its ground (0x00425D50), a building taken by an enemy
      (0x00432430's other branch), the building's own tiles
      (0x0041F570). The border stones are drawn (2026-11-27). s4ref's free game shows no border on the
      right edge of player 1's land (x 75), the port does [polish].
- [ ] Building roles other than military, castle and eye catcher
      (0x00424AF0 kinds 1-9, 0xB-0xE, 0x10-0x12, 0x14, 0x15) draw as eye
      catchers (picture + PERMANENT patches) [5].
- [ ] The placement check 0x00427610 (territory, ground, levelling;
      AddBuildingEx and the build menu) and PlayerExists (0x008076DC);
      AddPileEx/AddSettlers can now read the owners (g_pTiling) [5].
- [ ] Game loop 0x004C54A0, the rest: the first call's GUI messages
      (+0xD9: 0x27, 0x26F, 0x6A, 0x004F6530), where +0x1D is set, the
      network's tick gate 0x00579640 and 0x0057CB40, the catch-up mode
      (+0x1C), the sync checks every 256 ticks (0xFA3/0xFA6), 0x007B93E4.
- [ ] The game's tick loop (0x004E512F): the script ticks once per frame
      for now.
- [x] RNG seed of the game logic: 0x46F6F (0x00583830, 2026-11-04); the
      directions and frames follow once the calls before them agree.
- [ ] The rest of the map script API as the tutorials need it: RWM
      (object 0x0066063C +0x28), PressButton, SetMarker/ClearMarker,
      SetZoom, SetWorldCursor, Map.*, Buildings.*, Effects.*,
      Game.LocalPlayer; events SPACE/COMMAND/DRAG_BUILDING from input
      (0x004BC040).
- [x] Tutorial 5's script error every tick: `Goods.Amount` and `Game.LocalPlayer` (m5.6).
- [ ] Text window: event 0x276 on open, the buttons (event 3), opening
      it on 0x263 when closed (0x269), the sound 0x005723D0.
- [ ] Build page answer from the game logic (event 0x1AC: the local
      player's numbers; a stand-in sets 0); the other pages and tribes of
      0x0056DB80 (dialog 3's callback, opened with 0x00563831).
- [ ] Selection markers (flag 0x200: brackets and health bar), the
      "Militäreinheiten" panel (0x004B0320), the drag frame (0x1DF),
      Shift to add, groups (0x004A9790); where the original collects the
      box selection (0x004AC9C0 keeps the rectangle).
- [ ] Walking speed vs s4ref: the port steps every 9 ticks (0x0045CC70;
      7 with settler flags & 0xF == 2); a soldier in s4ref covered about
      2 tiles/s at 1024x768 (roughly 7 ticks per step). Check the tick
      length and the flags nibble against the original before trusting
      absolute timings.
- [ ] The real path planner (Pathing/TilesAndLinks.cpp, AStarTiling
      0x00518730, CAStar64Normal 0x005194B0) and sectors (0x004743D0)
      instead of the port's A* stand-in (Pathing/Walking.cpp).
- [ ] Settler roles (walking, working, carried goods), waves, border
      stones, settler icons, the object pass's later list. The start
      settlers spread out within seconds in s4ref; the port's stand in a
      block (free game, random map).
- [ ] Animals (kind 0x80, CLandAnimal) and the ambient effects with the
      EcoManager (findings "Animals"): no map has them, the animal
      manager's tick 0x00415E80 spawns them from the EcoManager's block
      statistics (0x007DB3A8) and draws on the game RNG [5].
- [ ] Buildings: other roles (0x00424AF0), sites/construction, ground
      marks (0x0041F570), door (+0x150), soldier heads (0x00586770),
      free-tile search for new soldiers (0x0066E6EC), 0x004329F0; the
      banner over the tower shows white instead of the player's emblem.
- [ ] Soldier fighting (enemy search in CWarriorBehavior, states 0x10 /
      0x22), entering towers at the target (0x00454700, 0x0045CCD0),
      patrols, CSquadLeaderRole's own parts, the soldier role's
      constructor state (0x0045B200).
- [ ] Economy (EconomyAI), AI players, victory conditions (plan Phase 5).
- [ ] Oracle tests for the 137 x87 functions in game logic; compare
      S4_Main's Lua functions with the lua.org build in the oracle
      (unmodified?; so far only the strings match).
- [ ] Phase 5 exit: Tutorial and the first Roman campaign mission play
      identically to s4ref (same map, seed, input -> same per-tick hash).
      The measure is the logic trace (findings "The logic trace"), done
      2026-11-04: `tools/s4ref.sh trace REF.txt 120` at the menu, autotest
      `trace` + `tick <n>`, `tools/compare_trace.py REF.txt S4TRACE.txt
      --ignore PostAIEvent`, `tools/compare_entities.py`,
      `tools/trace_events.py`, `tools/s4ref.sh rngwatch`.
- [ ] Phase 5 work list by the trace, in its order (Tutorial 1: first
      differing line 842 of Init; ticks agree: 0):
      1. The building's update at creation (delta 16) and its settler
         (type 69, no CSettler line).
      2. Settler role constructors: timer 0x004450E0, first update
         0x004458F6, the second registration of types 29/32.
      3. Piles' update (delta 31), 0x00456610 and the rest of Init until
         tick 1 starts at counter 249 (Tutorial 5: 397).
      4. Logic::Update's 0x004B2DE0 (object flags, 0x0040FCC0, 0x0040FC80).
      5. The port's trace lines not there yet: ConvertEventIntoGoal, Kill,
         PostAIEvent (with CAIMain).
      Then the settlers' LogicUpdate tick by tick.

### Video and audio [6]

- [ ] CStateVideo (0x004DDE70) on a ported Bink decoder (VideoEngine):
      the logo videos before the main menu, intro, cut scenes, extro.
- [ ] Sound variant table 0x005F47A0, per-sound volumes, EOS events,
      sound settings (effects volume 0x004F3840, voice chat), campaign
      speech in the game, own-music folder `Snd/User` (0x004F38B0/
      0x004F38D0). Music playlists per tribe done 2026-11-03 (game start
      plays the local tribe's SETTLE playlist); open: switching to
      FIGHT/SEA/DARK in the game (who calls ChangePlaylist), Fade and the
      FADETIME sections. PowerBook 2026-11-03 (m4-game-music.txt): the
      log shows the switch MENU -> ROMAN SETTLE -> MENU; audible check open.

### Save games and full content [7]

- [ ] Loading a save ("Laden" 0x004D5C50; message 0x960 until then) and
      saving, compatible with Windows saves (field-by-field, byte-swapped).
- [ ] All campaigns (Romans, Vikings, Mayans, Dark Tribe, Mission CDs,
      Trojans add-on), free maps against the AI, `Map/User` maps; each
      campaign completed once.

### English [9]

- [ ] English build (`Language = 0`, same data) passes the same autotests
      as the German one, after the German build is complete.

### Verification and tooling

- [ ] Waiting for the PowerBook: upload the full bundle to the MacSiedler
      root (`upload_bundle.py`).
- [ ] Map\Multiplayer and Map\User folders: tested on the host only.
- [ ] DingusPPC 8.6 smoke test of the current build (`os9-emu`). QEMU 9.2.2
      with Tutorial 1 passes (2026-11-04, m4-tutorial1.txt). Verify the
      adapted test tools (`machw.py`,
      `os9-emu.sh`, `upload_bundle.py`, `s4prof_report.py`).
- [x] LaunchAPPLServer "stopped answering" (2026-11-04, findings
      "LaunchAPPLServer"): the MCP's client abort after 45 s closed the port
      for 8-12 minutes. `machw.py` now runs `LaunchAPPL` itself.
- [ ] Module map: refine gaps and engine DLL source files as functions
      get reconstructed.
- [x] Playtests and bug reports (2026-11-27, docs/playtest.md): `tools/playtest.sh`
      (newest build into its own QEMU image, window, `shot`, session in `.playtest/`),
      the input recorder (`record_input=1` -> `S4INPUT.txt`), `report` -> GitHub issue
      (label `playtest`), the issue template; the regression suite `tools/regress.sh` with
      `tests/regress.txt` (quick/full, host). Tested: a headless session in QEMU (boot to
      the main menu, click recorded in game coordinates, log collected).
- [ ] Playtest issues: check `gh issue list --label playtest` at the start of a session;
      each one becomes `tests/autotest/bugs/issue-N.txt` + a case in `tests/regress.txt`.
- [ ] The recorder writes `wait <ms>` outside a game (menus): replays on a faster or
      slower machine can click before a screen is there. A "wait for screen/state"
      autotest command (JA2's `waitfor`) would make menu replays robust; mouse motion
      while a button is held (box selection) is only replayed as down/up positions.
- [ ] The host shell's script subset (host.c) knows fewer key names than the Mac
      autotest (letters, F-keys besides F12): replays of recorded keys may log
      "unknown"; widen it when a report needs it.

## 2. Performance (main focus)

Target (docs/plan.md, `s4-profile`): busy time per frame within budget on
the PowerBook at 800x600, software and hardware renderer measured on the
same scenes; numbers only from the PowerBook. Now (2026-11-02): Tutorial 1
median 60 ms per picture (landscape copy 13, objects 15.5, GUI layers ~8,
present 13.6); Tutorial 5 with moving soldiers 71 ms, p95 ~80 ms (compose
~31, objects ~10, present ~13, logic ~9-12). Every new screen or subsystem
gets measured when it lands (memory "performance first").

### Software path

- [ ] The whole screen is composed every frame since the objects: leave
      the GUI panel out of the copy/objects/present when it did not
      change (more pictures between ticks: scrolling and the pointer).
- [ ] Delta scroll: the original's own row/column skipping instead of the
      port's clipping (same picture, less set-up per tile); compare a
      scrolled picture with s4ref.
- [ ] Game picture size: the port's game runs at 800x600; the original
      uses the configured 1024x768 (GameSettings). The display switch
      handles both; 1024x768 costs ~1.6x per picture. Decide the default
      by measurement.
- [ ] Credits (front end, low priority): blit 32 ms of the 53 (keyed GUI
      layers composed per picture), present 11; compose only the scroll's
      changed rows.
- [ ] Landscape renderer hot paths, gfx cache (317 MB of .gfx vs. 128 MB
      RAM), MP3 decode cost (plan Phase 8).

### Hardware renderer (RAVE)

- [ ] Compose objects/GUI in the RAVE draw buffer and swap instead of
      reading the picture back (62 ms per full redraw on the PowerBook);
      measure VRAM write speed for the object pass first.
- [ ] Hardware objects [8; moved from Phase 4 by the owner 2026-11-04;
      size checked: a second
      object pass with its 7 draw functions, 4444 palettes and texture
      pages; off by default in the original] (`ObjectHardware`, 0x18C3907A: two 512x512 object
      texture pages, the object device, filtering from `Filtering`).
- [ ] 128x128 texture pages (TextureQuality 0) not tested on the
      PowerBook yet.
- [ ] Hardware landscape on Mac OS 8.6 (DingusPPC has no 3D; needs a real
      8.6 Mac with RAVE 1.6 or the fallback to software checked).

### Measurements and decisions

- [ ] `s4prof_report.py` budgets for S4 scenes.
- [ ] Yields: check whether RumpusFTP's background share can be lowered
      in its own settings; with it, a shorter `yield_ticks` would be
      kinder to other programs. Check the front end (menus) with 600
      ticks too.
- [ ] Decide the minimum Mac and the default renderer; DingusPPC 8.6 check
      (software) (plan Phase 8 exit). Preliminary (2026-12-07,
      docs/requirements.md, PowerBook G3 333 / iBook G3 700 / G4 400):
      minimum G3 333 at the limit (busy 65-71 ms vs. the 71 ms tick),
      G4 400 recommended (busy 32-36 ms); software renderer default,
      RAVE no faster on the Rage LT Pro or the Rage 128.
- [ ] 32-bit screens: `display_mode=native` on a desktop in millions
      (or a driver without 16-bit modes, as on the iBook before its driver
      fix) costs present
      47 ms (PowerBook 1024x768), 78 ms (iBook), 167 ms (G4 1280x960)
      per picture, G4 4.5 instead of 28 fps. Scale and convert 16 -> 32
      bit in one pass with lookup tables and 8-byte stores, only the
      changed rows. Twice the bytes to VRAM stay (+~13 ms per full
      800x600 picture on the PowerBook, ~+5 ms on the G4), the rest goes.
      Shared with RA2 PPC (same sdl.c shell): ~1-2 days for the first
      port, a few hours for the second.
- [x] iBook G3 ATI driver: "ATI Driver Update" 2.0.7 (from a Mac OS 9.2.2
      CD of Dec 2001) knows its Mobility Radeon M6 (`ATY,Fall`); 16-bit
      modes and the RAVE engine "ATI 3DRage" (id 6) are there. Rerun
      2026-12-07: 800x600 14 fps (was 7), busy 57-59 ms
      (`docs/benchmarks/2026-12-07-ibook-ati.json`, requirements.md).
- [x] iBook sound: `SndNewChannel failed` (-201, no `sdev` component):
      the Apple Audio Extension 1.5.1 of retail Mac OS 9.2.2 lacks the
      SnapperPlugin for the iBook's sound chip; Apple Audio Extension
      2.0.2/2.1.2 fixes it. Final run with Mac OS ROM 9.2.1 (backlight)
      2026-12-07: 800x600 20-24 fps, busy 41 ms
      (`docs/benchmarks/2026-12-07-ibook-final.json`, requirements.md).
- [ ] Screen left-overs after quitting: when the shell switches the
      screen back to the desktop mode (sdl.c, restoring the display mode
      after DMSetDisplayMode), the desktop is not fully redrawn: parts of
      the last game picture or a white window stay until something
      covers them (seen on the iBook G3 after every benchmark run, RA2
      PPC too). Force a full redraw after the restore (e.g. invalidate
      all windows and the desktop, or PaintOne/DrawMenuBar after the mode
      switch). Same shell in RA2 PPC.

## 3. Polish (last phase; owner 2026-11-03: small deviations go here)

The port first has to run and match the Windows version about 95 %;
these details come at the end.

Front end:
- [ ] Briefing speech check: with Snd\Campaign\roman01.MP3 etc. hidden
      before the start, s4ref still shows the briefing (its file finder
      0x0065380C, flags 0x300004, finds it some other way); the port shows
      message 0x95A. Find what the finder searches.
- [ ] Front-end resolution: the original's menus came up at 1024x768 in
      s4ref with Screenmode 0 and WindowWidth 800 when the Xvfb was
      1024x768, and at 800x600 with an 800x600 Xvfb: find where the
      front end takes its size (0x004ECC90 / InitEngine) before replacing
      the port's fixed 800x600.
- [ ] GuiEngine2 rest the menus use: shade tables (0x188072D0), sliders,
      list boxes, double click and wheel (callback events 0xA/0xB). Edit
      fields done 2026-11-04 (findings "Edit fields").
- [ ] Random map objects against real Windows: `_CIpow` of Microsoft's
      MSVCRT on a real x87 (findings "Random maps compared"); s4ref's Wine
      msvcrt gives other rivers and objects than the exact powers the port
      uses. Check on a Windows machine or VM, then apply the results to
      Engines/MapGenerator. Needed for multiplayer [10].
- [ ] CGameStateEventHandle hotkeys (F1 key help 0x004D56C0, about box,
      Print screenshot) and window events; main menu modes 1-17.
- [ ] GfxEngine: InitEngine's GUI-only mode (0x18C05220) and ShowFrame
      (0x18C0F850) replacing the stand-in set-up; ConvertRgbToHicol 555
      and GuiBlitPalettized (0x18802150) in the oracle.
- [ ] Gfx file 7 has no palette index (.pi2): the port takes its first
      palette; check how 0x00585980 handles the missing file.
- [ ] Pointer: the real screen with the Cam Link (no trails), FixCursor/
      ClipCursor; Cam Link capture of the menu.
- [ ] Game settings leftovers: free teams' random 0x004D0E10, the ping
      class limits 0x00A31B00/0x00A31BF0, the map loader's own 160x160
      preview (0x004CF540).

Game:
- [ ] Rasterizer pixel-exact against 0x18C2E8CB (polygon clip, x87/MMX
      fixed point, span rules): oracle test on single triangles; the
      landscape left edge (port draws from ~x 165, s4ref from the GUI).
- [ ] Compare scrolling with s4ref (same script, ref shots
      m4/scroll-key.png, scroll-drag.png); edge scroll with BorderScroll=1.
- [ ] Text width differs from s4ref (Wine draws the bold templates with
      regular advances, findings); check against real Windows if
      possible.
- [ ] The walker's camera offset (-3, -1 px vs. s4ref) in both renderer
      modes; exact software vs. hardware frame compare from a paused,
      identical state.
- [ ] s4ref at 800x600/1280x1024 and `S4REF_DDRAW=wine` vs. GOG wrapper
      pixel check.
- [ ] Phase 0 format leftovers, if anything still needs them: `.gfx`
      index letters, palette `p2x` vs `p4x`, `0.snd`/`0.sil`, the lib
      entry fields 0x0E/0x14, `s4_texts.datN`.

Tutorial play-through (2026-11-09, found while playing T1-T3 in the port; verify each
against s4ref before changing):
- [ ] T1 step 19: the stonecutter on the world cursor (102, 81) is refused by the port's
      placement (`LinesFree`: the 0x40 ring around the stones at (99-100, 76) under the
      hut's top row y 77); the script plays it on (103, 82). Check whether the original
      builds there (blocking bit 0x40 around stones).
- [ ] The first click after the tutorial list only turns the GUI's input back on
      (CStateTutorial disables it, 0x004C75F0 event 8 enables it): by the code the
      original does the same; confirm in s4ref.
- [ ] Esc in a game: the original asks (TUT_01_004 "Bestätigen Sie die
      Sicherheitsabfrage"); the port leaves to the main menu at once.
- [ ] `Effects.AddEffect` (0x004838D0: the panel's +0x24 effect object, vtable +0x10) is a
      logging stand-in: the "gift of the gods" sparkles of T1, T2, T5, T10 are missing.
      CEffects (`Effects.cpp`) has the slots, lists and the object effect (kind 8) only:
      not the other kinds (0x00650070's handlers, kind 0xB following another effect),
      their sounds (0x004F35F0), the save game chunk (0x004A33B0/0x004A34A0), the world
      position of moving effects (the port draws an effect at its tile).
- [ ] The build
      page's counters stay 0 (the labels' refresh), Tutorial.SetZoom does nothing.
- [ ] Priests (CPriestRole): walking and the order to go are in (2026-11-09, T2); not
      the spells (+0x3C, 0x004B6D30, 0x004B6E50), ships (0x00452E80, goal 0x18), the
      events 3/7/0x18/0x19.
- [ ] GOODARRIVE of the pile role kind 2 (0x0041C780 -> 0x0041C7F8) is not sent; the
      input piles' one (0x00420300) is.
- [ ] T3 step 12: the bakery on the world cursor (187, 249) is refused by the levelling
      (`Level` 0x00426D90 returns 0; a stream and a stone are near); the script builds
      it on (186, 248). With T1's stonecutter the second marker spot the port refuses:
      compare 0x00427610/0x00426D90 with the oracle on these two spots.
- [ ] The hunter (CHunterRole, 2026-11-09, T3): hunts, shoots, takes the animal and
      carries the meat home; not the arrow (0x00450000 case 0x1C, the panel's effect
      object), the dying animal's own goal list (the port takes goal 4 or 0, the
      original the list's fifth node, 0x00413CE0), the hunter hut's selected flag (+0x58).
      `FindGame` looks at all blocks of the radius rounded up to 16, the original at those
      0x0051C3E0 lists (at most 25); the nearest animal wins either way.
- [ ] T4 (2026-11-10, played to the end in the port, `m5-play-t4.txt`): the gold mine at
      (169, 217), the stone mine at (168, 227) and the iron smelter at (188, 236) are refused
      (stone mine: a neighbour with blocking bit 1 from the map, (166/167, 222/223) are
      terrain 0x81; the others `LinesFree`). Gold goes to (170, 217), stone to (168, 228),
      smelter to (189, 237); the Lua script accepts radius 5. With T1/T3 that is five marker
      spots: check in s4ref whether the original builds exactly there before suspecting
      0x00427610 (its mine branch reads the same: 0x11/0x2x ground, neighbours bit 1).
- [ ] Settler menu (figures tab dialog 4 0x0056E9E0, specialists page dialog 0x1E
      0x00567D90, data 0x00457620, 2026-11-10): ordering works (0x1E1 -> message 5039 for
      the sector near the camera, 0x00458000). Not yet: the figures tab's other buttons
      (statistics 0x2EB/data kind 0x1D, 0x2EA/0x1AE, 0x2EC/dialog 0x1D), the hover texts,
      the saboteur row hidden in game mode 3 (0x00583A00), the panel's periodic refresh
      (0x00A32A28 keeps 0x00457620; the port refreshes only after the local player's 5039),
      the tool count is the sector's stock (the original adds up the good's piles,
      0x0049A960).
- [ ] Toolsmith/weaponsmith (2026-11-10): the production window (dialog 0x13,
      0x0052B670) is filled only for role kind 4 (production; workshop kind 5 0x00443BA0,
      mine 0x00435CA0, workup 0x00444790 fall back to the old window); its lower output row
      shows bread pictures (controls not hidden/filled); the tool and weapon bars' order
      labels refresh only after the local player's order (not when a good is made, panel
      0x00A32A28); the weapon bar's mode switch (0x6F2) and percentage sliders (message
      5034, 0x0049DD10) are logged, not done; BuildingPicture covers types 0x0F-0x16,
      0x2E-0x30 only; 0x00A094F1 (the smiths' "last ordered" flag) not reconstructed.
- [ ] The script's PRODUCTION event (0x15) is sent for the GUI's order event 0x1CE as the
      original (0x004BC302: the good and the amount, 0x0047DF60), i.e. per order click,
      not per good made; T4 counts clicks that way.
- [ ] Tutorial.SelectNextBuilding (event 0x198, handler 0xC 0x004AAF40) selects and shows
      the building and moves the camera; not 0x004B0240's window refresh of the old
      selection, the settler windows of 0x004B0320.

### Optional: multiplayer [10]

- Network lobby (dialogs 3/4, CStateLobbyConnect 0x004CBEF0, the chat:
  0x00538EE0 history, 0x869 input, wheel), the game host's other
  handlers, Open Transport TCP. Only if asked (plan Phase 10).

## 4. New features (not in the original)

Ideas beyond the Windows version, after the port runs and matches it.
Each one behind an option (default off), so the game with default
settings stays identical to the original: same simulation hashes, saves
readable by Windows, multiplayer wire-compatible. Analyse first what the
original already has (s4-re), record it in findings.

- [ ] Dark Tribe playable: the Dark Tribe as a selectable player tribe in
      free games (its buildings, settlers and GUI set exist only for the
      computer opponent; what the game logic and the GUI lack for a human
      player).
- [ ] AI bots in multiplayer: computer players in multiplayer games
      (the free game's AI on free slots; how the AI's input fits the
      lockstep protocol) [10].

# Done (by phase)

## Phase 0

Done (2026-10-30):
- [x] Repo, AGENTS/CLAUDE, plan, skills, pre-commit hook, local.env.
- [x] Ghidra project `re/ghidra/` with all 14 Blue Byte modules
      (`tools/ghidra_headless.sh import`).
- [x] Proton reference `tools/s4ref.sh`: intro videos and German main
      menu; English menu with `S4_LANGUAGE=0`.

- [x] PowerBook machine `powerbook-g3-s4` (FTP user MacSiedler) reachable.
- [x] s4ref: sound reaches `s4ref_null` (−18 dB mean in the tutorial),
      Tutorial 1 runs; renderer forced to software (`S4REF_HW=0` default).
- [x] No 3D acceleration needed (findings: software renderer in GfxEngine).
- [x] `tools/pe_inventory.py`: `re/symbols/imports.txt`, `classes.csv`
      (420 RTTI classes in S4_Main).
- [x] Ghidra exports for all modules; `tools/module_map.py` seeds
      `re/symbols/functions.csv` (first pass: S4_Main 425 KB of 1.21 MB
      attributed, Lua/zlib/libpng/JPEG flagged).
- [x] x86 oracle for all modules at once (`tools/x86oracle/`), first
      differential test `test_modules.py` (GfxEngine ConvertRgbToHicol,
      2768/2768).
- [x] Formats: data file header + pixel formats (`re/formats/container.md`),
      map/save container + header cipher (`re/formats/map.md`,
      `tools/s4_chunks.py`).
- [x] x87 use scan (`tools/float_scan.py`): 137 functions.

- [x] Renderer decision: software and D3D7 hardware renderer both
      supported (plan "Renderers"); D3D7 call surface traced.
- [x] Reference audio private (null sink, own application name); the
      WirePlumber rule that had muted "The Settlers IV" removed.
- [x] `tools/s4ref.sh run SCRIPT` + `tests/autotest/ref-tutorial1.txt`;
      reference shots (German menus, tutorial in software and hardware
      mode, English menu) in `.s4ref-out/`.
- [x] Module map second pass (callers rule): S4_Main 641 KB attributed,
      81 KB library, rest in named gaps; 15 functions named by hand.
- [x] `.lib` archives decoded (`re/formats/lib.md`, `tools/s4_lib.py`);
      original decompressor in the oracle (`tools/x86oracle/unpack.py`);
      map scripts are Lua source.
- [x] Oracle check for every DLL (`test_modules.py`, versions + RGB565,
      crc32, BGRToRGB, unpack); oracle has TEB/GDT for C++ frames.
- [x] REA vs. Ghidra function boundaries: 9 MapAccess functions and the
      S4_Main lib loader agree.
- [x] GOG tree: 4 names over 31 characters, all PDFs in `Manual/` (not
      bundled); no HFS collisions.

**Phase 0 done 2026-10-30.**

## Phase 1

Milestones (docs/plan.md "Visible results"): **m1.1** test screen from the
game's palettes on the PowerBook + trace file; **m1.2** MP3 music through
the Miles layer. Each: screenshots/recording handed over, build attached to
a private GitHub release.

- [x] Platform layer from Mana PPC: files/INI/timers/messages, software
      DirectDraw, autotest runner, profiler (renamed, MCI/AMStream/Indeo
      dropped); added registry (empty), `_getcwd/_chdir`, `wsprintfA`,
      `_snprintf`, `RegisterClassExA`, `OpenMutexA` (`win32_misc.c`).
- [x] Miles `AIL_*` subset (`Platform/miles.c`): streams complete (MP3 via
      minimp3, PCM WAVE) on Sound Manager channels; samples stubbed.
- [x] 32-bit Linux host build (`tools/host_run.sh`): runs, writes the
      trace, plays the MP3 in real time into `S4_MILES_DUMP`.
- [x] `BB_Support` trace files reconstructed (`Log/TraceNNN.txt`, same
      header/line format/numbering); `WinMain` (0x00582800) reconstructed
      with stand-ins for the framework (`S4Main/Unported.cpp`).
- [x] m1.2: music audible on the PowerBook (user, 2026-10-30).
- [x] GDI text subset (`Platform/gdi_text.c`, `tools/make_fonts.py`):
      surface GetDC/ReleaseDC, CreateFontA (Arial only), DrawTextA,
      TextOutA/ExtTextOutA, text extents/metrics; identical on host and
      PowerBook (test screen caption).
- [x] File mappings (`Platform/win32_mapping.c`): read-only views read
      into memory at MapViewOfFile, live/peak bytes logged; the test screen
      loads its palette this way. Whether GfxManager needs demand loading
      for the 317 MB of .gfx: decide in Phase 2 from its access pattern.
- [x] m1.3: Phase 1 complete (docs/milestones/m1.3), release m1.3.
- [x] DirectDraw 7 faces (`IDirectDraw7`, `IDirectDrawSurface7`, flip
      chain with pointer-swap Flip, GetAttachedSurface, EnumDisplayModes);
      the test screen uses them; identical picture on host and PowerBook.
- [x] **Performance: present path.** Full 1024x768 picture 47.6 ms ->
      22.1 ms on the PowerBook: CopyBits straight from the front buffer to
      the screen (`direct_present`, findings "Present cost"); dirty
      rectangles only when the game reports them.
- [x] Lua 3.2.1 sources (lua.org) in `retro68/third_party/lua-3.2.1`,
      built into host and PPC (2026-11-01).

## Phase 2

Done (m2.1, 2026-10-30):
- [x] Decompressor reconstructed (`BaseLib/Unpacker.cpp`), oracle-verified
      (`tools/x86oracle/test_unpacker.py`: 276 streams + 80 damaged).
- [x] CLibManager (`BaseLib/LibManager.cpp`), CFileEx whole-file reads
      (`BaseLib/FileEx.cpp`), OpenGameLibs.
- [x] CGfxManager GUI file (type 9), GUI image accessors.
- [x] GuiEngine2 Init/OpenDialog/RenderGui, dialog background, 8-bit
      palette blit; GfxEngine GUI-only stand-in (`Engines/GfxEngine`).
- [x] `tools/compare_screens.py` for any size with `--ignore` rectangles;
      s4ref 800x600 reference.

Done (m2.2, 2026-10-31):
- [x] GuiEngine2 control drawing (background restore, RLE images), 19 font
      templates, shadowed texts; SetText/GetText/SetControlVisibility/
      SetImages.
- [x] CStringEngineEx (`re/formats/texts.md`), CExtraCD product checks,
      CStateMainMenu set-up (button table, version, copyright, logo).

Done (m2.3, 2026-10-31, Phase 2 complete):
- [x] BaseLib CConfigManager/ConfigFile (`re/formats/config.md`),
      LoadConfigs, language from `MiscData1.cfg` (bundles: S4_LANGUAGE).
- [x] English main menu on the PowerBook (100 % outside the glyphs).
- [x] GuiEngine2_EventProc for buttons: hover highlight (0x18801810/
      0x188019F0 brighten tables), pressed image, click event 3; EventEngine
      stand-in for the mouse messages; "Beenden" ends the game.
- [x] Autotest mouse in game coordinates (`S4ShellGameToWindow`).

**Phase 2 done 2026-10-31.**

## Phase 3

Done:
- [x] Campaign progress (2026-11-03): cipher, CRC and writing
      (SetCampaignProgress 0x004E9640) reconstructed; oracle test and
      s4ref agree. Called once missions can be won (Phase 5).
- [x] Reconstruction-rate gate (2026-11-03): 13.8 % of the x86 code in
      5 days, ~31 more days at that pace; owner's decision: stay on
      Variante D, no hybrid.
- [x] m3.6 (2026-11-03, Phase 3 complete): `tests/autotest/m3-frontend.txt`
      through 13 screens on the PowerBook, 97-99.8 % vs. s4ref (briefing
      91.7 %: Wine's text), the same as the host; m3-gamesettings-clicks
      and m4-tutorial1 pass on the PowerBook with the Windows-sized
      fonts; menus with yields every 600 ticks: credits 50.75 ms per
      picture, pointer 0.9 ms; music after the briefing silent until the
      main menu, as in the original.
- [x] m3.1 (2026-10-31): EventEngine.dll reconstructed (window procedure,
      dispatch to GUI and handles); the state loop with its queue
      (0x004EAB90), CGameStateEventHandle; CStateMainMenu as a state;
      CStateLocalType (single player, dialog 7, difficulty radio group,
      back/Escape); GuiEngine2 CloseDialog, SelectControl,
      ResetRadioGroup, radio and check boxes. Host `S4_HOST_SCRIPT`.
- [x] m3.2 (2026-10-31): the mouse pointer, the original's 36 cursors from
      the user's GfxEngine.dll (S4Cursors.dat, Platform/cursor.c),
      SetCursorShape; 0.43 ms per move on the PowerBook.
- [x] m3.3 (2026-10-31): CStateCampaign3X3, CStateCampaignDark (dialogs
      8, 9) with the progress from MiscData2.cfg; EnableControl, grey
      image form, dimmed text.
- [x] m3.4 / m3.4.1 (2026-10-31): CStateLobbyMapSettings (dialog 0x12)
      with MapAccess.dll, filters, sorting, players/teams/resources/
      setups, the preview with the start numbers (Gfx file 7, GetJobImage
      0x00586730, x87 chop rounding); owner images, SetFontTemplate,
      SetEditProperties, EnableEventInput, repeat buttons, edit text.
- [x] Menu music (SoundTracks.cfg MENU/STARTMENU) and the button sounds
      (0x005723D0 -> CSoundManager -> ISoundEngine -> Miles samples, IMA
      ADPCM); heard on the PowerBook.
- [x] GfxEngine GUI surfaces (CreateGuiSurface 0x18C080B0 made once per
      layer: why dialog 8 appears at y = 0), credits (CStateCredits, page
      table from S4ExeData.dat), manual and tips (ShowHtml, Finder 'odoc').
- [x] "Spiel laden" (CStateLoadType, dialog 5).
- [x] Mission briefing (CStateBriefing 0x004C0EB0, CTextBox,
      GetWrapPosition, campaign tables, speech).
- [x] Tutorial selection (CStateTutorial 0x004DD060): PowerBook vs s4ref
      97.7 % (glyph edges, line pitch, pointer); starts the tutorial map.
- [x] "Beenden": CStateSlideshow (0x004DC8E0, Slideshow.cpp 0x004E1DB0):
      upsell/downsell%d.bmp slides on a GUI surface of their own
      (CreateGuiSurface 0x18C07EE0, first free layer); GOG ships none, so
      the game ends at once and DEMO.HTM is tried, as in the original
      (2026-11-02, host and PowerBook, `m2-quit.txt`). LoadImageA from files is not supported (logged
      if a slide ever exists).
- [x] Save list CStateLoadGame (0x004CAB50, dialog 6, callback 0x0053C070),
      2026-11-02: Save\*.exe through the "sivmap" offset, chunk 0x82
      (CGameChunkGeneral, re/formats/map.md "Save games"), kind and
      product checks, 18 rows, scroll, selection; PowerBook = host 100 %,
      vs s4ref 99.69 % (glyph edges of title and rows). "Laden" (0x004D5C50) is Phase 7: until then the
      message 0x960, then the main menu. `tests/autotest/m3-loadgame.txt`.
- [x] Message dialog 0x14 (callback 0x0053EF70) and CStateMessageBox
      (0x004DC020); the main menu's "Mehrspieler" without a network
      (0x007B8B30 false: the original's network error text) and after a
      failed manual (host and PowerBook = host 100 %, 2026-11-02).
- [x] Tooltips (2026-11-02): GuiEngine2 SetTooltip/SetTooltipExt, the
      box at the mouse (0x18807BD0: font template 8 on light yellow in a
      black frame, 18 px below the mouse, kept on the screen; hide
      0x18807F20) and the timing in the event proc (700 ms after the last
      mouse input, at once within 400 ms of leaving a shown box, gone
      after 8 s or on a click until the mouse leaves); GfxEngine's RECT
      fill 0x18C10800. PowerBook = host 100 % in all six shots; host vs
      s4ref 99.64-99.69 % (glyph edges of the menu texts and the box's
      text). `tests/autotest/m3-tooltip.txt`. The extended box
      (0x18808020/0x18808350, EnableTooltipsExt 0x18802A80) needs the
      GUI set's tooltip dialog, which only the in-game sets have
      (dialog 73, layer 7): Phase 5 with the game GUI.

Performance of the front end (decisions from Phases 1, 4 and 5, all
global, so they apply to the menus too):
- [x] Present straight from the front buffer (`direct_present`): 47.6 ->
      22.1 ms per full 1024x768 picture (Phase 1).
- [x] Display switch to the game's mode (`display_mode=switch`, 800x600 on
      the PowerBook's panel): no scaling into SDL's buffer; credits 81 ->
      53 ms per moving picture, pointer move 1.5 -> 0.9 ms (2026-11-02).
- [x] Event pump yields every `yield_ticks` (default 600) instead of every
      2 ticks; mouse and keys from the low-level queue in between
      (2026-11-02, measured in the game).

- [x] Game settings before the start (CStateLobbyGameSettings 0x004CD040,
      dialog 0x13, callback 0x0053A540; reference .s4ref-out/m3/gs-2.png,
      findings "Game settings before the start"):
  - [x] Free game Start (map settings event 0x40, 0x004D2690): the local
        network engine (0x18 bytes, ctor 0x0057C6B0, init 0x0057C730,
        global 0x00A32A38), the full LoadMap, the settings fields (+0x290
        net mode, +0x2B4, +0x4A5 local slot 0x004F1530, +0x218, team
        modulo, modes 3/5, +0x4A6).
  - [x] The game host in local mode (Net/GameHost.cpp, global 0x00A31BF8,
        ctor 0x00573B00, transitions 0x0059BA60, dispatch 0x0059BAB0):
        only the handlers the local mode reaches (0x0057D3B0 0x41C,
        0x0057D3F0 0x420, 0x0057D390 0x405/0x419/0x41A/0x41D, 0x0057D300
        0x403, init 0x3EF/0x3F0/0x3F4/0x3F8); the rest is Phase 10.
  - [x] The state (0x004CD040-0x004D0F00): ctor 0x004CD0A0, rows
        0x004CDB60, OnEvent 0x004CE550, Update 0x004CE330, dtor
        0x004CD690 (StateLobbyGameSettings.cpp; host 98.1 % against
        gs-2.png, clicks and Start as s4ref). Left: free teams' random
        0x004D0E10, the ping class limits 0x00A31B00/0x00A31BF0, the
        map loader's own 160x160 preview (0x004CF540).
  - [x] The GUI side (0x00538E30-0x0053BD00): callback 0x0053A540, init
        0x0053A2C0, rows 0x005394C0, swap text 0x00539320. Left: the chat
        (0x00538EE0 history, 0x869 input, wheel; lobby only).
  - [x] Player logos (Stage 3a, 2026-11-02): Gfx file 1 as type 8 with
        palettes (0x00583F40), DisableGfxFile 0x00585C80, Gfx\35.* ->
        Gfx\1.* (0x004D0670), the userflag scan 0x004CD740 (RTComp +0x10
        from the IHDR), CopyLogos 0x004CEF90, the error paths (message
        0x95E), GuiEngine2's 0xF6 drawing. Host and PowerBook identical
        (100 %), 98.07 % against s4ref gs-clicks.png.
  - [x] RTComp compile (2026-11-02, RTComp.dll 0x10002830, PNG reader
        0x10003710, helpers 0x10001000-0x100044A0) on libpng 1.0.6 and
        zlib 1.1.3 (third_party, unmodified; version strings in the DLL).
        All ten Gfx\1.* files byte-identical to s4ref's compile of the
        same Logo\Current (host harness), the PowerBook's own compile
        byte-identical to the host's; settings screen host = PowerBook
        100 %, 98.17 % against s4ref (only the player name differs:
        "steamuser" under Proton). Slot 1 now shows the hand.
  - [x] CompileLogos 0x004CF910 passes the player colours
        (IGfxEngine::GetPlayerColor 0x18C06A60, the defaults; the game
        never sets them) to RTComp +4, which the compile does not read.
  - [x] Start -> briefing (free game) -> CStateGame with the chosen map
        (host, m3-gamesettings-clicks.txt; same briefing as s4ref).
  - [x] Check the settings screen and its Start on the PowerBook
        (2026-11-02, software renderer, m3-gamesettings-clicks.txt: pass;
        clicks screen 98.1 % vs. s4ref as on the host, same briefing,
        Start reaches the landscape-only game).
  - [x] Briefing description box line spacing (2026-11-02): s4ref's
        closer lines are Wine's font sizing. Real Windows (Win98 probe)
        steps 15 px for the template, as the port does. Fonts now follow
        Windows GDI (findings "Windows Arial metrics").
  - [x] Briefing Back in the free game (0x004C1717: new network engine,
        settings(1), 0x41B): host vs. s4ref 98.36 % (m3-gs-briefing-back.txt,
        2026-11-02; player name and the Windows text sizes differ).
- [x] The message dialog's other callers (2026-11-03): briefing
      (speech missing 0x004C14F0, campaign map missing 0x004C19C0: text
      0x95A; not a campaign/release map 0x004C1D40: "Error reading
      Campaign Map File!"), tutorial list (map missing or not a release
      map, 0x004DD323/0x004DD587: text 0x966). Each closes its dialog and
      opens 0x14; "OK" (0x72) closes 0x14 and reopens the screen. Game
      settings errors use the message state (0x004DC020, 0x95E). Host vs.
      s4ref with the map hidden: message 98.68 %, list after OK 94.33 %
      (text sizes). The tutorial start also copies the default logos and
      makes the local network engine now (0x004DD3B7).
- [x] GameSettings.cfg (2026-11-03, findings "GameSettings.cfg"): the
      26 GAMESETTINGS ints and PlayerName read after the configs, the
      command line overrides of 0x004E8490, written by SaveGameSettings
      0x004BF870 through CConfigManager::Save (0x00598D60/0x00595CF0);
      the host's first file byte-identical to the original's except the
      player name.

Checks (small, any time):
- [x] Line pitch and glyph widths vs. real Windows Arial (2026-11-02,
      Win98 GDI probe, tools/gdi_probe.c): make_fonts.py sizes and hints
      as Windows; s4ref's text differs by Wine's font sizing.

## Phase 4 and first Phase 5 pieces

Done: Tutorial 1 starts from the tutorial list into CStateGame, which
loads the map's landscape (chunk 0xD), centres the camera on the start
position and draws the software landscape (GfxEngine Landscape.cpp:
classes, transition cells, light table, textures from Gfx\2.gh6).
PowerBook = host (99.98 %); camera, terrain patches and shading match
s4ref `.s4ref-out/m4/t1-start.png` (means per area within 1 %), but only
6 % of the pixels are identical (no GUI/objects yet, texel phase).
`tests/autotest/m4-tutorial1.txt`.

- [x] Camera input (0x004C75F0): cursor keys (6 x ScrollStepValue),
      right-button drag with the pointer held in the middle (FixCursor),
      edge scroll 0x004CA9B0 when BorderScroll && Fullscreen. PowerBook:
      tests/autotest/m4-scroll.txt passes, view moves (2026-11-01).
- [x] Delta scroll of FUN_18C230F0 (move the picture by the pixels
      scrolled since the last full redraw, draw the uncovered areas):
      PowerBook landscape 119 -> ~37 ms for a 60-pixel step (2026-11-02).
Game GUI (2026-11-01): the tribe's GUI set and Gfx file 9, dialogs 0,
0x42, 9 and 3 open; the minimap (GfxEngine MiniMap.cpp: terrain colours
from the constructor 0x18C11320, view frame) matches s4ref in 99.4 % of
its samples on the host (the rest: the game's colour callback).

Text window (dialog 0x42) at (0xD1, height - its height) with the
see-through stipple, the build menu's basic page with its counters (0)
match s4ref on the host; PowerBook (555) = host in 99.99 % of the pixels
(`tests/autotest/m4-tutorial1.txt`, 2026-11-01; the Mac needs Gfx\2.gh5
and Gfx\9.gfx).

Map script (2026-11-01): CGameScriptManager runs the map's Lua (chunk
0x10) with the game's constant/function tables from the exe;
Tutorial.ShowText and DisableExcept work (texts in the text window,
locked buttons grey through GuiEngine2's status callback). Host: left
panel 98.2 % equal to s4ref (was 89 %); PowerBook = host 99.98 %
(`tests/autotest/m4-tutorial1.txt`; the Mac needs the new
S4ExeData.dat). Script start 52 ms on the PowerBook (lua_alloc.c).

Map objects (2026-11-01): chunk 6 objects (trees, stones, deco, pooled
per type), chunk 8 buildings (CBuilding with CMilitaryBuildingRole:
the tower with its front wall, door, three soldiers and the flag),
chunk 7 settlers and chunk 9 piles, drawn by GfxEngine's object pass
(Objects.cpp: 0x18C11BB0, 0x18C1D060, 0x18C160A0, 0x18C17350). Same
places and pictures as s4ref on the host and the PowerBook (PowerBook =
host 96.8 %, the rest animation frames; milestone m4.1). About 350 ms
per frame on the PowerBook (debug build, full composition).

- [x] **Moving settlers for performance measurements** (decision
      2026-11-02, findings "Moving settlers"; done 2026-11-02, verified on
      the PowerBook with `m5-soldiers-perf.txt`): soldiers by direct order
      in Tutorial 5. The 71 ms logic tick, the settlers' events and steps,
      `CSoldierRole`/`CWarriorBehavior` walking, pick/box selection and the
      right-click order (message 0x1396 queued locally) are in.
  - [x] Performance (PowerBook, profile build, `m5-soldiers-perf.txt`,
        2026-11-02, findings "Game loop and yields"): the stutter was the
        event pump's yields to RumpusFTP (27 % of the time in 140-270 ms
        pieces); yields every 600 ticks now (`yield_ticks`) and the game
        loop 0x004C54A0: 71 ms per picture, p95 ~80 ms, spread 5-8 ms, in
        software and RAVE. Per picture: compose ~31, objects ~10, present
        ~13, logic ~9-12 ms.
- [x] Hardware renderer (D3D7 landscape) on the PowerBook: RAVE (m4.2,
      2026-11-02; findings "Hardware landscape").
- [x] tools/s4ref-peek (mingw ReadProcessMemory dumpers peek.c and
      peekm.c for the runtime tables): in the repo, our own code.
