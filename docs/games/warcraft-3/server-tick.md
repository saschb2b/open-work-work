# Server tick

The server tick is one game frame (`G_RunFrame`: scripts, computer players, unit thinks and movement, pathing, fog,
HUD) plus the snapshots built and sent after it (`SV_SendClientMessages`). A slow tick shows as hitches and late
orders, not as low FPS: with the server thread ([threads](../../architecture/threads.md)) the host keeps drawing.
The renderer's numbers are on [performance](performance.md).

## Budget

| Limit | Value | Why |
|---|---|---|
| Hard limit | the tick interval: 100 ms at Fast, 125 ms at Normal, 167 ms at Slow (`g_game_speed.c`) | a longer tick slows game time for every player |
| Budget | **p99 tick at or under 20 ms** on the reference machine (Intel Core Ultra X7 358H, release build, idle) | a fifth of a Fast tick: room for the renderer, for handhelds three to four times slower, and for a LAN host building one snapshot per player |

`tools/oww.py tick MAP` exits 1 when a run's p99 is over `--budget-ms` (default 20). It is a **local check**: CI has
no game data, and a timing assertion on shared runners fails by noise (two identical runs below differ by up to
4.7× in p99 under load). CI tests the parts that do not depend on timing: the tool's parsing, percentiles and verdict
(`make test-oww-tick`) and the VM's clock bracketing (`wc3_jass_profile.*` in `make test-wc3-engine`).

## Measuring a map

```bash
tools/oww.py build release                     # numbers come from build/release/bin
tools/oww.py tick 'Maps/(12)DivideAndConquer.w3m' --runs 2
tools/oww.py tick 'Maps/dota683c.w3x' --ticks 1800 --warmup 600 --home build/tickhome
```

- The run is hidden and fast-forwarded (`-com_fast_forward`): each main-loop pass is one tick with no waiting, so
  3,000 ticks are five minutes of game time. The tick's own work does not depend on game speed; only the interval
  it must fit in does.
- `--home DIR` uses `DIR/warcraft-3` as the user folder. Copy downloaded maps into `DIR/warcraft-3/Maps/` (never into
  the repository) and name them `Maps/<file>`.
- Nobody gives orders. The map's triggers and computer players play; a map that waits for a player (a mode vote, a
  builder) measures the waiting. A melee map started with `+map` gets one computer player (player 1, with its
  race's `Scripts\<race>.ai`; the log says `WC3 AI: player 1 started ...`); the other slots stay empty. A direct
  launch plays 1.29.2's fixed seed (`g_game_options.c`), so that computer is Undead on Divide and Conquer and Lost
  Temple in every run and two builds play the same game; `-- +set wc3_test_fixedseed 0` after the map draws the race
  and starts from the run's random seed instead.
- It prints mean, p50, p95, p99 and max per part after `--warmup` ticks, the load average, and keeps the whole log
  and a CSV of every tick (`build/logs/tick-<map>-<run>.csv`) for finding *when* a part spikes.
- Other programs on the machine change the numbers more than anything else. The p50 is steadier than the p99; repeat
  with `--runs` and report the spread and the load with every number.
- `--profile` also names the functions: self and inclusive shares of CPU samples under the tick, which a loaded
  machine does not skew ([function-level profile](../../diagnostic-tools.md#function-level-profile-of-the-server-tick)).

### Same game every run

A direct launch plays the same game in every run of one binary: the map's JASS draws come from 1.29.2's fixed seed
and the simulation's own draws (`G_Rand`: damage dice, misses, reaction delays, Bash) are seeded from the same seed
in `G_GameOptionsInitMap`. Before #2168 `G_Rand` kept `G_InitGame`'s clock seed, and three runs of DotA went apart at
its first creep fight (tick ~1322). So two runs' CSVs can prove a performance change kept behaviour, and a
difference between them is a bug.

```bash
tools/oww.py tick 'Maps/dota683c.w3x' --ticks 1500 --warmup 0 --home build/tickhome --hash
```

`--hash` plays at least two runs with `wc3_state_hash 2` (`core/g_state_hash.c`) and compares each with the first.
The game prints `WC3 state hash: frame= hash= rand= direct= units= edicts=` after every frame, the hash covering
every edict in use (number, type, owner, position, facing, model, health, mana, flags) and both random streams, and
at level 2 a `WC3 state edict:` line for each edict whose hash changed that frame. The tool names the first frame
whose hashes differ and the edicts that changed differently in it, or says that only a random stream did (a draw
nothing shows yet); it exits 1 on a difference. `wc3_state_hash 1` prints the frame lines only. A lobby game draws
its seed per game and repeats only when `wc3_seed N` names it
([computer against computer](match-runner.md#one-game-again)).

### What each part covers

The engine prints two lines a tick: `wc3_frame_profile` set below one tick (`0.000001`) prints the frame's sections
(`g_perf.c`), and `com_profile 2` prints `[SV_TICK] frame= game_ms= send_ms= build_ms=` (`server/sv_main.c`).

| Part | What runs in it |
|---|---|
| `tick` | the frame's sections plus `snapshots` |
| `scripts` | map timers, events, JASS coroutines (`jass_runevents`), boards and dialogs |
| `ai` | `G_BotRunFrame`: every computer player's AI script and the C that serves it |
| `clients` | `G_RunClients` |
| `entities` | `G_RunEntities`: unit thinks, abilities, movement, attacks, and triggers they fire |
| `path` | `CM_ProcessPathJobs`: resumable flow-field work (`wc3_path_work_budget`) |
| `ui` | command cards, info panels, resource bars, multiboards, leaderboards |
| `collide`, `frees` | `G_SolveCollisions`; deferred frees and minimap markers |
| `fow`, `select` | fog of war; selections and fog deltas to clients |
| `jass` | the JASS VM wherever it ran (overlaps `scripts`, `ai`, `entities`): outermost `jass_call` and `jass_resume` only, natives included (`jass_profile`) |
| `snapshots` | `SV_SendClientMessages` includes frame building, delta encoding, game datagrams and sending. The replay recorder (`SV_ReplayFrame`) builds two more frames per human player (fogged and full view), compresses them and queues [disk writes](../../architecture/threads.md#replay-output) |
| `snap_build` | the part of `snapshots` in `SV_BuildClientFrame` (the scan of every edict per client) |

## Measurements (December 2026)

Release build, reference machine, one local client, `--warmup 600`, two runs each and a third for DotA and Divide
and Conquer with `snap_build`, with other work loading the machine (load average 12–53 on 16 CPUs). Ranges are over
the runs; the lowest numbers come from the least loaded run.

| Map | Kind | Units | Tick p50 | Tick p99 | Largest parts (p99) |
|---|---|---:|---:|---:|---|
| `(4)FrenzyStress2000.w3m` ([stress map](long-spawn-games.md#measuring-it)) | spawn, 2,000 units | 2,029 | 178–245 ms | 474–650 ms | entities 431–538, snapshots 28–50, fow 18–41 |
| DotA Allstars 6.83c | hero arena, creep waves | 222 | 16–28 ms | 37–246 ms | entities 14–119, snapshots 11–99, ui 7–43, fow 2–31 |
| `(12)DivideAndConquer.w3m` | large melee, creeps, one computer (`orc.ai`) | 295 | 11–17 ms | 93–158 ms | ai 81–124, entities 10–35, snapshots 8–28 |
| Legion TD Mega 3.44 | tower defence, no builders | 38 | 4–5 ms | 20–49 ms | entities 10–24, snapshots 10–24, scripts 9–16 |
| `(4)LostTemple.w3m` (300 ticks, before the `ai` part) | melee, creeps, one computer (`human.ai`) | 126 | 18 ms | 119 ms | scripts/jass 87, entities 22, snapshots 21 |

Read the table as where time goes, not as final numbers: every map is over the budget, by spikes more than by its
median. What the CSVs show:

- **One computer player's AI script costs up to a tenth of a second, once a game second.** On Divide and Conquer
  273 of the 275 ticks with over 20 ms of `ai` fall on frames ending in 2: the script wakes once a game second and
  takes 81–124 ms at p99 (`jass` is the same number: the time is in the script and the natives it calls), and almost
  nothing in between. Lost Temple's `human.ai` shows the same rhythm, up to 280 ms. A game with several computers
  adds one such load per computer. Fixed by #1267 (see [Hotspots](#hotspots)).
- **DotA's own triggers hitch once each**: 330–590 ms of `scripts` at tick 750 and 180–280 ms at tick 1060 in each
  run, the map's one-time set-up, which a player feels as a freeze 75 and 106 seconds in.
- **Snapshots cost 4–12 ms a tick for one client** (p50) on maps with 6,500–8,500 edicts, and a host pays that per
  player. Only a third of it is `snap_build` (1.3 ms on Divide and Conquer, 2.2 ms on DotA, in the least loaded
  runs); the rest is `SV_WriteFrameToClient`: delta encoding, the game's datagrams (`G_WriteClientDatagram`) and
  sending.
- **2,000 units spend 156–209 ms (p50) in `entities`**, where [threads](../../architecture/threads.md#measurements)
  recorded 46–57 ms for the whole tick on the same CPU on 2 December; the load explains part of it, not obviously
  four times.

## Hotspots

Each is an issue labelled `performance`; fix one per pull request with a Before | After table from this tool.

- [#1267](https://github.com/saschb2b/open-work-work/issues/1267), fixed: a computer player's AI script took up to
  280 ms once a game second. A sampled profile put nine tenths of `ai` in the town natives (`TownHasMine`,
  `GetMinesOwned`, `GetGoldOwned`, `HarvestGold`): they brought the towns up to date and scanned every edict for
  drop-offs and mine overlays once per mine ([what a question costs](player-ai-gathering.md#towns-and-mines)). Side
  by side on one loaded machine (load 20–32, 1800 ticks after 600, the direct launch's fixed seed: Undead on both
  maps), `ai` p99 went from 57–66 ms to 2.1–2.5 ms on Divide and Conquer and from 19–31 ms to 2.6–3.2 ms on Lost
  Temple; tick p99 on Divide and Conquer from 68–77 ms to 13–15 ms. Seeded `WC3_TRACE_AI=1` builds before and
  after printed the same AI trace and unit counts on every tick for Undead, Human and Orc starts.
- [#1268](https://github.com/saschb2b/open-work-work/issues/1268): DotA set-up triggers hitch for 0.3–0.6 s. In the
  first second its terrain scan (`VP2`, a trigger condition) appends to eight global arrays by a counter;
  each `a[i]` walked a linked list, 40–230 ms of `scripts` a tick in ticks 3–7. Arrays now find an index in one step
  (`jarray.c`): 7–40 ms in the same runs. At 1:15 it creates and removes 34 structures in one tick, each a static
  obstacle bake; the bake's pathing tables are now rebuilt when next read ([pathfinding](pathfinding.md)).
  Up to a fifth of `G_RunFrame`'s CPU (19% over 3,800 ticks) was `parse_segment` (`stb_fdf.h`; `jlex.c` has a copy),
  mostly clearing its token buffer before every token of an ability list (`actor_has_skill`, Shadow Meld's and the auras' ownership
  checks, per unit per frame); it now clears only the bytes the last token wrote, which leaves the buffer the same
  (its share over ticks 300–1800: 7.8–9.5% before, 3.2–3.9% after). At night the Shadow Meld check every aura makes
  of its sources and targets was 8.2% of the tick; it now skips the lists and lookups that cannot match
  ([cost](shadowmeld.md#when-it-hides)): 2.9%.
  In a release run of DotA 6.83c (`--ticks 850 --warmup 300 --profile --under jass_native_call --profile-us 500`),
  38.7% of native samples were in `G_InvalidateCommands`, mostly from `SetPlayerState`. Each resource update walked
  every edict for each other connected viewer. A viewer with a pending card refresh needs no second one, and
  `G_PlayerCanControl(viewer, owner)` excludes viewers without the [owner's grant](selection-and-control.md)
  before the selection walk. Eligible viewers still use the same selected-unit and subgroup checks. Script time
  at frames 750 and 1060 fell from 23.38 and 20.96 ms to 9.39 and 14.40 ms in paired runs. Both whole ticks
  still exceeded 20 ms.
  A later release capture on DotA 6.83c (`--ticks 850 --warmup 300 --profile --under '' --profile-us 500`
  with `-- +set wc3_state_hash 2`) put 13.5% of all CPU samples in `Stb_IniCacheFind`, mostly section comparisons
  for attacks and command cards. With the [section index](../../wc3-data-model.md#slk-and-ini-loading) and the
  configstring change below, that share was 0.4%. Whole ticks 750 and 1060 went from 39.09 and 41.79 ms to
  28.66 and 34.00 ms. UI work fell from 6.58 and 6.37 ms to 0.73 and 1.02 ms. All 3,150 frame hashes matched.
  Load fell from 27.9 to 24.9 on 16 CPUs. These tick times exclude client model loads (`CL_UpdateConfigString`).
- [#1269](https://github.com/saschb2b/open-work-work/issues/1269): snapshots, 4–12 ms a tick per client, two thirds
  of it after the frame is built. `SV_BuildClientFrame` runs three times a tick per human player (its own snapshot
  and the replay recorder's fogged and full views), so `send_ms` and `snapshots` hold the recorder too: on Divide and
  Conquer 2.7 ms of `send_ms` was the player's build 0.9, the recorder 1.6 (its two builds 1.4, then deflate at
  level 6), the datagram 0.2 and the send 0.2. Inside the build, the visibility test was a third and the Faerie Fire
  scan a fifth; Faerie Fire is now asked only of fogged units and the candidates are sorted only after an overflow,
  which took thread CPU in `SV_BuildClientFrame` down about 10% on Divide and Conquer and halved the Faerie Fire
  scans on DotA. The recorder's two views now reuse the player's own snapshot
  ([how](../../architecture/replays.md#what-is-recorded)): on Divide and Conquer (seeded, 1 kHz CPU samples over
  the same 2,468-tick game, byte-identical replays) snapshot CPU went from 11.5 to 8.8 ms a tick and the recorder
  from 4.9 to 2.0. `G_StageTints`, the game datagram's tints, asked every edict for Banish and Phase Shift for each
  recipient; 6,000 of Divide and Conquer's 8,500 edicts are destructables with an empty `unit_state`, and reading
  each one's status index is a cache miss, so only units are asked now: 1.6–2.4 ms a tick of tint pass became
  0.4–0.5 (interleaved seeded runs, byte-identical replays). Divide and Conquer's snapshots overflow
  `MAX_PACKET_ENTITIES` (the player's explored trees, the recorder's full view), and glibc's `qsort` (a merge sort
  with a scratch allocation and a call per comparison) putting the survivors back in edict order was a fifth of each
  live build; marking their numbers in a bitmap and reading it in order took `snap_build` down 19–20% (odd and even
  frames of one seeded run). On a later release run of the same map (`--ticks 1800 --warmup 600 --profile
  --under SV_SendClientMessages --profile-us 500`), scanning unchanged configstrings took 4.9% of send samples.
  [Skipping completed scans](../../architecture/network.md) took that share below 0.1%. Snapshot median fell
  from 1.87 to 1.67 ms, with load 32.5 then 24.8 on 16 CPUs. Only the replay timestamp differed. The recorder
  still walks the full view and compresses its output.
- [#2714](https://github.com/saschb2b/open-work-work/issues/2714) exposed a delay that p99 missed. At DotA
  frame 1989 a single replay `fwrite` took 378.754 ms of wall time and 0.164 ms of thread CPU. Inspect the
  largest `snapshots` rows as well as `snap_build` in the CSV. A repeatable comparison used the two release
  commands above with `--ticks 1800 --warmup 600` and recording on. A local Linux `fwrite` wrapper delayed the
  first write crossing 1,310,720 bytes of `LastReplay.owr.part` by 379 ms. Before and after moving that write
  to the worker, send took 381.43 and 12.42 ms at DotA frame 1329 (load 39.6 and 51.6 on 16 CPUs), 381.37 and
  3.30 ms at Divide and Conquer frame 1873 (load 37.5 and 46.1). Both replay files matched their originals
  outside the eight date bytes at offset 28. This isolates the disk wait. Shared-machine load still affects
  the rest of the tick, including the setup scripts tracked in #1268.
- [#1270](https://github.com/saschb2b/open-work-work/issues/1270), fixed: the entity pass at 2,000 units was four
  fifths the crowd detour search ([its cost](pathfinding.md#local-stationary-body-detours-patch-5)). Side by side
  on one loaded machine (250 ticks after 500), `entities` p50 went from 90–129 ms to 32–51 ms; the 2 December
  build (`f5fa0c0c0`) measured 59–98 ms in the same runs.
- [#2775](https://github.com/saschabecker/open-work-work/issues/2775), fixed: in sustained Footman Frenzy AI
  (`Footman Frenzy v5.0 AI.w3x`, 12 slots: 1 human + 11 Normal computers, release build, Intel Core Ultra X7 358H,
  3,000 ticks after 100 warm-up), free-moving crowds stayed smooth while active melee combat spiked every 500 ms
  (`MOVE_DETOUR_RETRY_MS`) past the 100 ms Fast tick (`entities` p99 60.32 ms, max 128.98 ms; total tick p99 67.03 ms,
  max 136.92 ms at load 2.0 on 16 CPUs). A 500 us CPU profile put 47.7% of server samples in
  `move_idle_detour_steer` (`CM_FindBoundedPathWithBlockers` 45.4%, `path_dynamic_segment_clear` 33.4%,
  `move_idle_blocked` 26.4% with `Box2_containsPoint` PLT calls), 12.3% in `G_CustomizeEntity` (`G_MapString` linear
  WTS list walk 4.9%, `G_NameConfigstring` linear scan 1.3%, `S_CargoCapacity` four-pass `abilList` scan 2.8%), and
  8.0% in `S_ShadowMeldActive` for non-melded units at night. Rejecting closed/non-improving neighbours before edge
  checks, hoisting cell geometry and caching static+dynamic cell passability in `server/sv_routing.c`, indexing
  stationary blockers in a 16×16 `uint64_t` bitmask grid (`skills/s_move_idle.c`), indexing `G_MapString` and
  self-validating `G_NameConfigstring` (`core/g_strings.c`), single-pass cargo matching (`skills/s_cargo_query.c`),
  and an O(1) non-melder gate (`skills/s_shadowmeld.c`) cut `entities` p99 from 60.32 to 11.58 ms (−80.8%),
  `entities` max from 128.98 to 15.08 ms (−88.3%), total tick p99 from 67.03 to 21.46 ms (−68.0%), total tick max
  from 136.92 to 34.14 ms (−75.1%), and `snapshots` mean from 3.90 to 2.11 ms (−45.9%) at load 1.9 on 16 CPUs, with
  all 5,100 per-frame `wc3_state_hash` values identical.
- [#2139](https://github.com/saschb2b/open-work-work/issues/2139), fixed: a computer player that finds no building
  site stopped the game for seconds. Twelve Insane computers played `(12)EmeraldGardens.w3x` (release build, hidden
  and fast-forwarded, `wc3_seed 3000`, 7,980 ticks). From minute 9 on a Night Elf in a clearing with 13 buildings
  asked for an Ancient of Wind every two seconds, and 1,172 of the 1,592 free sites in its search lie in the woods
  around it. A Wisp at work stands inside its tree's footprint, and finding where its way out begins
  (`CM_ClosestPathablePointForRadius`) copies the whole path map with every unit stamped into it. The search did so
  for each Wisp at each site, 10,000 times: 16% of the game's CPU samples. The crew's start regions are now looked up
  once a search, from one copy (`bsite_crew` in `ai/g_bot_site.c`): 0.4%. Side by side on one loaded machine (load 63
  on 16 CPUs) `ai` max went from 3,996 to 467 ms and p99 from 217 to 139 ms, tick max from 4,114 to 858 ms and p99
  from 376 to 285 ms, with all 7,980 `wc3_state_hash` values identical.
- [#3394](https://github.com/saschb2b/open-work-work/issues/3394), fixed: in the same game the computer players took
  21.4% of the CPU samples, nearly half of them in three places. An attack captain on its way asked each frame for the
  place nearest to its goal that is free of units too, which copies the path map (`captain_before_end`, 12% of the
  computers' time). It asks the flow field where that ends now. Each count of units (`BotUnitCount`, 16%) and each
  harvest pass (`G_BotHarvestTarget`, 18%) walked all 7,700 edicts, of which 600 are units and 4,400 trees. They walk
  [a list of the units](player-ai-gathering.md#towns-and-mines) now. The computers' share is 13.2%. Side by side on one
  machine (load 6 on 16 CPUs) `ai` went from 6.31 to 3.43 ms on average, p95 from 28.5 to 13.6 ms and p99 from 50.7 to
  25.3 ms, tick p99 from 89.3 to 66.4 ms, with all 7,980 `wc3_state_hash` values identical. The largest parts left are
  the group orders of `AttackMoveKill` (16% of the computers' time), `SetProduce` (12%) and the harvest pass (10%).
- [#3397](https://github.com/saschb2b/open-work-work/issues/3397), fixed: the script of Hard and Master
  ([master-computer.md](master-computer.md)) asks more than the stock ones, and twelve Masters took 36% of the CPU
  samples in the same game (4,200 ticks). A quarter of that went into finding operators: for each `+` and `==`
  `jass_pushcallee` searched the functions of the script and the 168 natives that take rawcodes. `GetUnitState` compared
  its handle with every edict (8%). Now a name that begins with an underscore is an operator and nothing else, and a
  handle is an edict if its address is one of theirs, which every map's script gains from. The computers' CPU time went
  from 86.6 to 48.5 s, with all 4,200 `wc3_state_hash` values identical. All twelve scripts thought in the same frame, too,
  and the longest tick took over half a second. They begin a tenth of a second apart now (`ow_stagger`). In a whole game
  of 12 minutes (7,200 ticks, load 1.6 on 16 CPUs) `ai` takes 11.3 ms on average, 77 ms at p99 and 115 ms at most, the
  tick 32 and 107 ms and 165 ms at most. With twelve Insanes `ai` takes 2.4 and 16 ms, the tick 18 and 40 ms.
- Which function a part's time is in: `tools/oww.py tick MAP --profile` adds CPU samples by function, without
  `perf` (which needs `kernel.perf_event_paranoid` at 2 or lower; it is 4 on the reference machine) or Valgrind
  ([function-level profile](../../diagnostic-tools.md#function-level-profile-of-the-server-tick)). Its sampler found
  #1270 before it was a tool option. Release libraries call `libshared`'s vector math through the PLT, which the
  profile shows as `?? (libgame.so)`.

## See also

- [Long spawn games](long-spawn-games.md): the stress map, unit limits and `wc3_frame_profile` per interval.
- [Threads](../../architecture/threads.md): what runs on the server thread and `com_profile 1`.
- [Performance](performance.md): the renderer.
