# Units A Script Takes From Its Computer

A script takes a unit out of its computer's hands with `RemoveGuardPosition` (released below), `ShowUnit(unit, false)`
(hidden) or an order of its own. 1.29.2's AI natives leave such a unit alone, each by its own rule. Open Work Work's
took them all back until [#2139](https://github.com/saschb2b/open-work-work/issues/2139), which kept community AIs such
as AMAI from working ([below](#what-amai-does-with-them)). The natives themselves are in [player AI](player-ai.md).

## Measured in 1.29.2

Plunder Isle, Player 2 a computer with one Town Hall and an AI script of the probe's own. Each probe is a `.j` with its
`.ai` in `tools/parity/probes/`, and its header has the command.

### Harvest passes

`ai-harvest-released.j`: units made a second before a pass of `ClearHarvestAI` and `HarvestWood(0, 20)` or
`HarvestGold(0, 20)`. A Peasant and a Wisp are workers by their classification (`UNIT_TYPE_PEON`), a Ghoul is not.

| The unit is | Peasant (wood, gold), Wisp (wood) | Ghoul (wood) |
|---|---|---|
| released, with or without an order | left alone | left alone |
| hidden and idle | left alone | taken |
| hidden on an order | left alone | left alone |
| on a script's `move` or `patrol` | left alone | taken |
| on a script's `attack` at a point | left alone | left alone |
| on the `AImove` of its [attack captain](player-ai-captain-walk.md#what-its-natives-change) (`ai-captain-pass.j`) | not measured | taken |
| stopped, holding position, done with its order, shown or recycled | taken | taken |

### Build orders and counts

`ai-worker-released.j`: `SetProduce(1, 'hhou', -1)` with one Peasant.

- It answers false and orders nothing while the Peasant is hidden, released, moving, patrolling or attacking a point.
- It answers true and sends a Peasant that is idle or holds position.
- `GetUnitCount` and `GetUnitCountDone` count hidden and released units like any other.

### Captains

`ai-captain-released.j`, an attack captain with eight Footmen on its way, and `ai-assault-released.j`:

- A released member leaves the group at once: `CaptainGroupSize` went from 8 to 4 with four of them released.
- A hidden member stays in the group, and so does one a script ordered home.
- `RecycleGuardPosition` does not bring a member back. The next `AddAssault` does.
- `AddAssault` and `AddDefenders` take hidden and walking Footmen, never released ones. Each gets 851974 and `move` on
  the captain ([its walk](player-ai-captain-walk.md#what-its-natives-change)), a hidden one only the 851974, and stays.

### Orders of the two natives

| Unit | `RemoveGuardPosition` | `RecycleGuardPosition` of a released one |
|---|---|---|
| Peasant | `stop` | 851974, `harvest`, `stop`, 851974, `harvest` |
| Wisp | `stop` | 851974, `smart`, `stop`, 851974, `smart` on a tree |
| Footman, Ghoul, a captain's member | `stop` | the guard orders and the [walk home](player-ai-unit-homing.md#guard-positions) |

A second `RemoveGuardPosition` orders nothing.

### Gathering at the home

`ai-gather-held.j`: what the [gathering with `AImove`](player-ai-unit-homing.md#gathering-at-the-home) does with one
Footman stopped 739 from the home while a second unit is about.

| The second unit | The first Footman |
|---|---|
| a Footman stopped 1210 away | not gathered |
| the same, put 600 away at 2.7 s | gathered with it on the next whole second |
| the same, released or killed at 2.7 s | not gathered in the 3.3 s that were left |
| a Footman hidden near the home until 2.7 s | gathered with it on the next whole second |
| a Footman paused near the home | gathered at once, the paused one when its pause ended |
| a released Footman, a Peasant or a hidden Peasant, all 1200 away | gathered at once |
| a Ghoul 1210 away that a harvest pass took | gathered at once, the Ghoul never |

So one unit that is hidden or out of range holds back all the others. The older rule that a paused unit does came from
scenes whose paused unit stood out of range.

## In the engine

`ai/g_bot_release.c` holds the rules, `ai/bot_release.h` declares them:

- `G_BotGuardRemoved` (`ai/g_bot_home.c`) reads `bot->removed_guards`, the released units. `G_BotRemoveHome` adds any
  living unit of a computer that is no building, `G_BotRecycleHome` removes it. The list is saved with a running AI.
- `G_BotWorkerBusy`: the harvest passes and the builder search (`G_BotBuilder`) leave the unit to the script.
- `G_BotUnitFree`: neither released nor a captain's. `AddAssault`, `AddDefenders` and the guard posts take only these.
- `G_BotLeaveCaptains` drops a released unit from its group.
- `G_BotGatherHome` waits while a unit not yet gathered is hidden or out of range. `G_BotGatherer` ends the gathering
  of a unit that a harvest pass takes.

`GetExpansionPeon` leaves released workers out as the builder search does. That one is not measured: 1.29.2 ended when
the probe's script called it.

Tests: `t_ai_released_units.c`, `t_ai_setproduce.c` (the build order) and `t_computer_unit_gather.c`.

## What AMAI does with them

[AMAI](player-ai-amai.md) is a stronger computer that players put into their maps. Its scripts call these two natives
about 110 times, on units of every kind. `CreatePathingUnitFull` in its `common.ai` makes a worker, hides and releases
it and sends it to a Gold Mine, a shop or a camp to learn whether and how fast the place can be reached. Ours sent these
workers to the trees at the next harvest pass, so AMAI had no place to expand to: on Echo Isles its two computers logged
"Expansions not evaluated yet" 407 times in 20 minutes, against 18 times since. It takes units over the same way to heal
at a Fountain, buy items, harass, send wounded units home and call Militia.

## Left open

- After the unit that held the gathering back is released or killed, ours gathers the others on the next whole second.
- `AddDefenders` orders nothing in ours.
- When members leave the group, 1.29.2 orders `AImove` for the ones that stay
  ([#1734](https://github.com/saschb2b/open-work-work/issues/1734)).
- A Peasant that a script stops or that holds position goes back to its mine by itself (851974, `harvest`) before the
  pass takes it.
- A computer whose script never calls `StopGathering` (`common.ai`'s `InitAI` does) sends no new unit walking home in
  1.29.2: its Footmen issue only `stop` and 851974 (`ai-assault-released.j`). Ours walk.
