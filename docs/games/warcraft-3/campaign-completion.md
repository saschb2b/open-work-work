# Campaign completion check

`tools/wc3_campaign_complete.py` plays every retail campaign mission (Reign of Chaos, The Frozen Throne, the
prologue and The Founding of Durotar) to its end, headless, with cheats and fast-forward, and records per mission
whether it finished or what blocked it. The [map audit](map-audit.md) only shows that a map runs for a minute; this
shows that a mission can be won and hands over to the next one. The latest results are in the map audit's
[completion results](map-audit.md#completion-results).

## Run it

```sh
make audit-wc3-campaign-complete                                   # every mission, one game at a time
make audit-wc3-campaign-complete WC3_CAMPAIGN_ARGS='--map "Human0*.w3m" --jobs 2'
python3 tools/wc3_campaign_complete.py --map NightElfX01.w3x --output-dir build/cc/nex01
make test-wc3-campaign-complete                                    # the driver's own tests, no game data
```

Each run writes `report.md` (the table the map audit doc copies), `report.json` and one log per mission under
`build/wc3-campaign-complete/` (or `--output-dir`). It prints one line per mission as it ends and exits non-zero
unless every mission finished. `--jobs 2` plays two campaigns at once (never more); `--set CVAR=VALUE` passes a cvar
to every game, e.g. `--set wc3_game_result_debug=1` with a `make WC3_DEBUG_SCORE=1` build for the score flow trace.
A run of every mission takes several hours of wall time; run it in the background with its output in a file.

## How a mission is played

Each mission runs in a game process of its own: `+map` of the campaign map, `vid_hidden 1`, `com_fast_forward 1`
(about 5x real time), `sv_cheats 1`, `wc3_campaign_difficulty` from `--difficulty` (default 1, Normal). The missions
of one campaign run in order in one scratch home (`XDG_DATA_HOME`/`APPDATA`), so `Campaigns.w3v`, the campaign game
cache, carries Heroes and items from one mission into the next as in a campaign; the order follows each script's
`SetNextLevelBJ`/`ChangeLevel`. The driver writes commands through `com_cmdfile` (one file per command batch,
written atomically, taken and deleted by the game within a frame) and reads the game's output.

Every 0.25 s of wall time it sends `status` ([cheat commands](../../cheat-commands.md#scripted-campaign-play)) and
acts on the answer:

| The game shows | The driver |
|---|---|
| `ui=cinematic` for 2 simulated seconds | `cinematic stop` (Escape), again every 6 s while it lasts |
| A `DIALOG` line | Clicks Continue after a victory, otherwise the first button that is not a quit button, never the same button twice |
| `score=1` | `scorescreen_continue` |
| `result=0` | Notes the victory and the quest log (`quest list`), then waits for the next map |
| `result=1` | Blocker: defeat |
| A map of the same mission (`OrcX01_02` from `OrcX01`) | Zone travel through `SaveAndChangeLevel`: the run goes on |
| Another map after the victory | Finished |
| No answer for `--menu-wait` seconds after a victory, `CL_Disconnect: Game ended.` in the log | Finished: the campaign returned to the menu |
| `control=1` | The plan's next step; every 10 s `fog off`, `god all on`, `instant kill on` again |

The plan for a mission is in `tools/wc3_campaign_plans.json`; without one it is "destroy every enemy player's
structures, then its units". Steps:

| Step | Does |
|---|---|
| `{"destroy": "structures\|units\|all", "players": [..], "rawcodes": [..]}` | Each army unit attacks its own nearest target; a target still standing after `patience` (45 s) is killed directly with `unit kill <number>` and counted as a direct kill (never `select` + `unit kill`: with a command armed, `select` is a target click and the kill hits what stayed selected) |
| `{"destroy": "destructables", "rawcodes": [..]}` | The army attacks those destructables (gates); one out of reach is skipped |
| `{"goto": "name", "rect": "gg_rct_..."}` or `"x", "y", "radius"` | The army (Heroes first, at most 24 units) moves until one unit is inside, or all with `"all": true` |
| `{"give": "h003", "items": [..]}` | Selects the first shown unit of that rawcode and gives it the items (`give item`, the normal pickup path) |
| `{"expect": "h003", "items": [..], "timeout": 120}` | That unit must carry the items; otherwise the mission's blocker |
| `{"wait": seconds}`, `{"command": [..]}` | Waits; sends console commands |

A plan may set `patience` and `idle_limit` (simulated seconds to wait for the victory once the plan is done).

## What the results mean

- **finished**: the mission's own victory, then the next map loaded (or the menu at a campaign's end).
- **finished (scripted win)**: the plan fell short (a step's timeout, nothing left to do and no victory after
  `idle_limit`, or `--sim-limit`), so the driver sent `win`. The map's own "Victory Cheat" trigger
  (`TriggerRegisterPlayerEventVictory`) then runs its victory actions, as retail's cheat does, so the hand-over to the
  next mission is still checked, but not the mission's objectives. The reason is in the row. `--no-scripted-win`
  makes it a blocker instead.
- **blocker**: defeat, a crash, a hang, an `expect` that failed, or a scripted win that did not end the mission.
  Each blocker that is the game's fault gets an issue labelled `bug`, `parity`, `gameplay` and a priority.
- **zone**: a zone map of a mission (`OrcX01_02`), played inside its mission's run when the driver walked into it.

Direct kills, cinematic skips, dialogs, zones and the quest log at the victory are in each row's detail.

## Findings that cost time

- **NightElfX01 starts behind a gate.** `CreateAllDestructables` creates an Elven Gate (`LTe1`) at (1984, -6592)
  with 20% life; the player breaks it to leave the start. Its `war3map.doo` placement has flags 0 (hidden,
  non-solid), but the script's `CreateDestructable` replaces that placeholder with a solid gate. A plan that only
  walks stays in the start clearing.
- **The single-player score screen drops commands.** While `G_ScoreTransitionTerminal()` holds, `G_ClientCommand`
  takes only the `scorescreen_*` commands and `status`; before `status` was let through, a driver lost the game
  right after clicking Continue.
- **Hidden destructables and units are not targets.** `roster` marks them `hidden=1`; `inv=1` for an invulnerable
  unit or a destructable no attack can hit.
- **Escorts and time limits lose to the default plan.** "Destroy every structure" sends the army away: in
  NightElfX06 the Blood Elf caravan (Player(0)'s wagons and Kael) is then lost at about 110 s, the map's own defeat;
  in UndeadX07c the cave's 600 s `CaveCollapseTimer` runs out. Such a map gets a plan that keeps the army home or
  makes for the exit and ends in time for the scripted win. Before calling a defeat a game bug, read the map's
  `CustomDefeatBJ` triggers: take the map out of its archive (`mpqtool -data <Warcraft III> cat
  Maps\FrozenThrone\Campaign\<map>.w3x > map.w3x`), then `mpqtool -mpq map.w3x cat war3map.j`.
- **`roster friend` is shared control only.** An ally without shared control, such as NightElfX06's caravan, is
  `rel=neutral`, as the selection colour shows it.
- **`fog off` is the script's fog flag.** A cinematic's `FogEnable(true)` turns the fog back on, so the driver repeats
  it. Retail's `iseedeadpeople` and the other chat cheat codes are not implemented ([#623](https://github.com/saschb2b/open-work-work/issues/623)).

## Files

- `tools/wc3_campaign_complete.py`: the driver; `tools/wc3_campaign_plans.json`: the plans.
- `tests/test_wc3_campaign_complete.py`: parsing, ordering, plan steps and the report, without a game.
- `games/warcraft-3/game/g_cmd_status.c`: `status`, `roster`, `fog`; `god all` is in `g_commands.c`.
- `games/warcraft-3/game/tests/t_cmd_status.c`: the cheats' in-engine tests.
