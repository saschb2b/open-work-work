# AI Upgrade Costs And Town Spot

## Contract

Warcraft III exposes `GetUpgradeGoldCost(integer id)`, `GetUpgradeWoodCost(integer id)`,
`SetUpgrade(integer id)`, and `ShiftTownSpot(real x, real y)` through `common.ai`. Open Work Work
implements them in the AI JASS context, so the current AI player comes from
`jass_getcontext(j)->playerState`; there is no explicit player parameter.

`GetUpgradeGoldCost` and `GetUpgradeWoodCost` are next-level queries. They take the level that
`GetUpgradeLevel` counts, add one, and pass that target level through the same `UpgradeData.slk`
base/mod cost helpers used by research. An unknown upgrade or missing AI player returns zero.
`GetUpgradeLumberCost` remains registered only as an Open Work Work compatibility alias for older
local scripts; retail `common.ai` names the native `GetUpgradeWoodCost`.

`SetUpgrade` is a one-shot request. `common.ai` owns desired-level planning, next-level cost
checks, retry timing, and build-loop ordering. Open Work Work selects a live, completed, owned producer
whose ordinary research command is currently available and calls the shared `G_QueueResearch`
path. That path remains authoritative for requirements, resource payment, per-player in-progress
locking, queue limits, research time, events, cancellation/refund, and completion. A duplicate
request therefore returns false while the same upgrade is already in progress instead of creating
a second AI-only research state. A hall that is still
[upgrading in place](building-construction/structure-upgrades.md#requests-while-a-building-is-not-ready) takes no
research either, although `GetUnitCount` already counts it as the next tier.

`ShiftTownSpot` stores a persistent per-AI construction-search override. It does not move a Town
Hall, worker, captain, camera, pathing state, or any other world entity. While the override is
valid, `G_BotBuildNearTown` searches legal building sites around that coordinate instead of the
point between the town's hall and its mine ([where a computer builds](ai-build-site.md)). A later `ShiftTownSpot` replaces the stored coordinate; stopping or
restarting the AI clears it with the rest of `bot_t`.

## Measured levels and prices

`tools/parity/probes/upgrade-level.j` with its AI script `upgrade-level.ai` asks 1.29.2 for Iron Forged Swords (`Rhme`)
from inside the script while a Blacksmith researches ([#3016](https://github.com/saschb2b/open-work-work/issues/3016)).
`GetUpgradeLevel` counts what is done and what is under way or queued. A cancelled one counts no more, and neither does
one whose Blacksmith was killed or removed. The prices are always those of the level after that.

| State | `GetPlayerTechCount` | `GetUpgradeLevel` | Gold, lumber |
|---|---|---|---|
| none | 0 | 0 | 100, 50 |
| the first under way | 0 | 1 | 175, 175 |
| the second under way | 1 | 2 | 250, 300 |
| the third under way | 2 | 3 | 325, 425 |
| all three done | 3 | 3 | 325, 425 |

`common.ai`'s `StartUpgrade` stops at a level that `GetUpgradeLevel` already counts. Only done levels counted here, so
a computer asked for the prices and tried `SetUpgrade` on every pass while it researched.

`python3 tools/oww.py parity upgrade-level --import Scripts/upgrade-level.ai=tools/parity/probes/upgrade-level.ai`
replays it, and `games/warcraft-3/game/tests/t_ai_upgrade_level.c` holds the table.

## Data Flow

```text
GetUpgradeWoodCost(id)
  -> current AI player
  -> G_GetPlayerTechResearchedLevel(player, id) + G_GetPlayerTechInProgress(player, id) + 1
  -> G_UpgradeLumberCost(id, next_level)
  -> integer lumber cost

SetUpgrade(id)
  -> current AI player
  -> find owned completed producer with BUILD_COMMAND_AVAILABLE
  -> G_QueueResearch(producer, id)
  -> ordinary research validation/payment/queue/events/completion
  -> boolean accepted

ShiftTownSpot(x, y)
  -> current AI player's bot_t.town_spot
  -> later SetProduce(... building ...)
  -> G_BotBuildNearTown
  -> legal placement search around town_spot
```

Upgrade costs are authored by `Units\UpgradeData.slk`: `goldbase`, `goldmod`, `lumberbase`,
`lumbermod`, and `maxlevel`. Do not duplicate their arithmetic in the AI layer.

## Compatibility Evidence

Retail `common.ai` declares `GetUpgradeGoldCost`, `GetUpgradeWoodCost`, and `ShiftTownSpot`. Its
`StartUpgrade` helper checks the current upgrade level, queries the gold and wood costs, then calls
`SetUpgrade`. Warcraft AI documentation labels the cost query as the cost of the next upgrade.
Community AI testing documents `ShiftTownSpot` as moving the town's build spot; a common example
is shifting it into shallow water to start a Shipyard and shifting it back afterward so later
buildings are not placed by the water.

These sources establish the construction-placement effect. What retail returns for an invalid rawcode
is not measured, so Open Work Work uses the existing safe zero convention there.

## Verification

`wc3_bot.query_natives_read_authoritative_player_state` uses fixture `UpgradeData.slk` values where
level 3 differs from level 1 and 2, proving that the AI query follows the player's researched
level rather than a fixed base cost. The same script exercises both retail `GetUpgradeWoodCost`
and the legacy `GetUpgradeLumberCost` alias.

`wc3_bot.set_upgrade_uses_normal_research_queue_and_rejects_duplicate_request` executes
`SetUpgrade('Rhme')` from a player-private AI VM, verifies that the normal producer queue owns the
research, that standard level-one costs are deducted, and that an immediate duplicate request is
rejected by the shared in-progress lock.

`wc3_bot.shift_town_spot_redirects_subsequent_build_search` executes `ShiftTownSpot` from an AI
script, then asks `G_BotProduce` for a building and verifies the accepted build waypoint is near
the shifted construction center while the Town Hall itself remains unmoved.

Per `CONTRIBUTING.md`, code and executable fixture changes require building the affected targets
and running `make test` before committing. For documentation-only changes, validate text, relative
links, and `git diff --check`; no game launch or full suite is needed.
