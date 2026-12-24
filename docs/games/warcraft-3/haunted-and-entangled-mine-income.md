# Haunted and Entangled Gold Mine income

When an Acolyte's or a Wisp's gold comes in, measured in 1.29.2 (December 2026, issue
[#1680](https://github.com/saschb2b/open-work-work/issues/1680)). Neither worker carries gold: the mine pays the
player directly. The rest of gathering is in [economy and unit presentation](economy-and-unit-presentation.md), and a
Peasant's trips are in [harvest timing](harvest-timing.md).

## Measured

`tools/parity/probes/econ-trip.j` and `econ-harvest.j` use Lost Temple, with the race's melee starting units and one
worker ordered to `harvest` the haunted or entangled mine at 1.0 s:

| Worker | First gold, 1.29.2 | Then |
|---|---|---|
| Acolyte | 6.35 to 6.40 s, about 5 s after taking its slot in the clustered start | every 5.0 s |
| Wisp | 6.40 s alone or 7.00 s in the group, 5 s after entry in each case | every 5.0 s |

Five workers bring one load a second. Rerun with `python3 tools/oww.py parity tools/parity/probes/econ-trip.j --record`.

## Haunted Gold Mine (`Abgm`)

`blight_mine_think` in `games/warcraft-3/game/skills/s_goldmine.c` pays `DataA` gold every `DataB` × max / active
seconds. With stock data that is 10 gold every 5 s for one Acolyte, down to every 1 s for five. `mineOverlay_t.income_time`
records the first successful slot claim on an empty mine, then the last payment. A later arrival changes the rate
without restarting the interval. Using the last idle mine update as the start paid one frame early when the
worker ran before the mine. `wc3_mine_entry_clock.*` checks both entity orders, the worker's position, the
player's balance and the mine's gold through two payments.

To check a repeated order, repeat `IssueTargetOrder(probe_w[5], "harvest", probe_mine[2])` at 6.00 s in
`econ-trip.j`. In 1.29.2 it returned false and the Acolyte stayed at (-890, 6766). Gold still arrived at
6.40, 11.40 and 16.40 s. Reject the order before releasing the slot or clearing the queue.

### Acolyte slot claim range

The claim checks center-to-center distance against the worker's `Aaha` range plus both collision radii. The
stock Haunted Mine's authored collision is 50. Its pathing footprint gives the edict collision of 128, which
still applies to movement. 1.29.2 claimed a slot from 264 and walked first from 268 on both axis and diagonal
approaches, matching the authored sum of 200 + 16 + 50. The visible ring position is a separate calculation.
[#1817](https://github.com/saschb2b/open-work-work/issues/1817)

The old walk spent a full step on the frame that issued Harvest. The Acolyte now uses the same approach
as a sale (`S_MoveToPawnRange`), which aims at the reach circle, avoids live blockers and accounts for the
turn into the movement window. A worker already in range claims directly. From outside, the first step
is visible even at 268. A worker already walking claims on the step that enters range. When driving the
walk directly in a test, advance `level.time` between calls or it stays on the order frame.

For the table, run `econ-trip.j` with `Probe_Watch` every 0.05 s and log every position through 2.5 s.
Keep worker 5 at (-840.5, 6681.75). For the isolated runs remove its other Acolytes, and for the aligned
run face it toward (-1024, 6912) before the order. The stock turn speed is 0.6 radians per movement update
and the window is 60 degrees. Each pair is first sample at (-890, 6766) / first gold, in seconds.

| Start | Before | Now | 1.29.2 |
|---|---|---|---|
| Clustered, south | 1.25 / 6.25 | 1.35 / 6.35 | 1.35 / 6.35 |
| Alone, south | 1.25 / 6.25 | 1.35 / 6.35 | 1.30 / 6.30 |
| Alone, aligned | 1.25 / 6.25 | 1.25 / 6.25 | 1.20 / 6.20 |

The original 0.1 s poll now sees 6.40 s in both engines. In every case the second payment follows 5 s later.
The native 0.05 s poll sees two samples per simulation frame, so matching the claim does not imply matching
every intermediate position. See `wc3_acolyte_claim_range.turn_before_the_first_mining_step`.

## Entangled Gold Mine (`Aegm`)

`entangled_mine_update` ticks every `DataB` (1 s) and moves `active_interval_index` round the hold's slots (`Aenc`
`DataA`, 5). A tick on an occupied slot pays `DataA` gold. When the first Wisp enters an empty hold,
`cargo_add_unit` calls `S_EntangledMineStartIncome`. Slot 1 comes due one interval later, so slot 0 waits
five intervals. Subsequent arrivals keep that schedule. An idle mine's previous tick used to shorten the wait.

`tools/parity/probes/wisp-first-gold.j` orders one Wisp at each Lost Temple start, with orders staggered
across the idle tick. At 50 ms resolution the four 1.29.2 entries were at 1.15, 1.50, 1.90 and 2.20 s.
First payments came at 6.20, 6.55, 6.90 and 7.25 s. Native payments moved from 5.15, 6.15, 6.15 and
7.15 s to 6.15, 6.55, 6.85 and 7.25 s. Both paid again exactly 5 s later. Native in-range orders
still board immediately. The engine tests in `t_wisp_first_gold.inc` check both entity orders and the
mine's gold, including a second arrival during the first interval.

## Its own gold

Either mine has a count of its own, `resources` of its edict
([#3338](https://github.com/saschb2b/open-work-work/issues/3338),
[#3214](https://github.com/saschb2b/open-work-work/issues/3214)). It is a copy of the covered Gold Mine's when the mine
is made (`S_MineOverlayBind`), for a Haunted one that an Acolyte builds from the first moment of construction. From then
on income, `GetResourceAmount`, `SetResourceAmount` and `AddResourceAmount` change the one unit they name. Killing or
removing the covered mine leaves the other working. Here the covered mine held the gold for both.

| | 1.29.2 |
|---|---|
| The mine dies, is removed or its construction is cancelled | the Gold Mine is back in that frame with the mine's own gold |
| The mine has 0 gold then | the Gold Mine dies with it, hidden, and keeps its number |
| The last load of an Entangled one | it dies at once |
| The last load of a Haunted one | its Acolytes stop, it loses 50 life and 50 more each second, so a whole one dies 18 s later |
| A script sets 0 while Acolytes or Wisps work | the same as after the last load, once the next one is due |
| 0 gold and no worker | either stands on |
| A Wisp sent into one with 0 gold | it goes in, the mine stands and pays nothing, also with gold again later |
| `CreateUnit` of a `ugol` on open ground | 0 gold and nothing under it. It works once a script gives it gold |

`CreateBlightedGoldmine` makes a Haunted Mine with 12500 and a hidden Gold Mine of its own, where `CreateUnit` puts a
structure: off the grid it snaps, and on a Gold Mine, an earlier Haunted one or a Farm it stands beside it, up to 420 away
([structure places](create-structure-snap.md)). The Gold Mine asked for is not touched. `BlightGoldMineForPlayer`
removes that one first, so a melee start's Haunted Mine has its exact place, and a mine removed in the same frame does not
block the next. Here the native covered the standing mine at the asked point and answered with the player's earlier
Haunted Mine there.

The Gold Mine that is back closes its ground. In 1.29.2 a Footman made on the middle of an Entangled Mine 0.1 s after a
script removed that mine stands at the edge of the Gold Mine (`hold-over-building.j`, #3299). Here the ground stayed
open until the next building was placed or went, because the bake leaves out a hidden mine and none followed its return
(`S_MineOverlayRelease`).

The numbers are in `tools/parity/probes/covered-mine-gold.j`, `mine-own-gold.j`, `mine-hand-back.j`, `mine-in-place.j`,
`mine-runs-out.j`, `mine-wisp-empty.j`, `mine-last-gold.j`, `mine-last-life.j` and `hold-over-building.j`. The tests are
`games/warcraft-3/game/tests/t_mine_own_gold.c`, `t_overlay_resource_amount.c` and `wc3_goldmine_retail.*`. Left as it is:
a dead mine lies some seconds longer here, and `IssueBuildOrderById(acolyte, 'ugol', x, y)` answers false in 1.29.2.

## Before #1680

Both clocks ran on with nobody mining. The first gold came on the clock's next mark: an Acolyte that started 2.3 s
into it was paid 2.7 s later, and a Wisp 1 to 5 s after it entered. The test is
`games/warcraft-3/game/tests/t_first_mine_income.c`.

| First gold in `econ-trip.j` | 1.29.2 | Before | After |
|---|---|---|---|
| Acolyte | 6.35 to 6.40 s | 5.05 to 5.10 s | 6.10 s |
| Wisp | 6.35 to 7.00 s | 4.15 to 4.20 s | 5.20 s |

At this stage the Acolyte took its ring slot about 0.3 s earlier here, and both engines paid about 5 s after
the slot claim. The gold Wisp boarded at 1.1 s here without moving and was paid 4.1 s later. The boarding reach
subsequently changed as described below.

## Where a Wisp boards

A Wisp ordered to harvest an Entangled Gold Mine boards once its pathing cell (its place floored to 32) lies within
160 of the mine's centre on both axes: -160 <= dx < 192, and the same for dy. That is a box, not a circle, and it
reaches further north and east than south and west. `tools/parity/probes/wisp-board-range.j` measured it in 1.29.2:
each Wisp is made facing the mine at an offset, ordered in, and sampled every 0.05 s.

| Wisp made at | 1.29.2 boards it at | Before #1680 |
|---|---|---|
| (0, 170) | (0, 170), at once | at once |
| (0, -170) | (8, -156), after 0.10 s | at once |
| (250, 0) | (187, 14), after 0.25 s | at once |
| (-260, -260) | (-151, -151), after 0.60 s | at once |

`cargo_target_in_range` in `games/warcraft-3/game/skills/s_cargo.c` takes the reach as Aenc's range plus the mine's
data collision (120 + 50 = 170). Cell corners are multiples of 32, so this is the measured ±160. Only stock data was
measured, so any reach from 160 to 191 fits as well. The Wisp walks toward the edge of the mine's 8x8 no-walk core
(`cargo_prepare_board_approach`), which lies inside the box, and boards where the box begins.

Before, the reach was 136 (range 120 and the Wisp's collision 16) from the core's footprint, 264 from the centre on
an axis, so a Wisp up to 264 away went in on the order. After the reach correction the gold Wisp in
`econ-trip.j` still entered at 1.50 s and was paid at 6.50 s. In 1.29.2 the clustered worker
first moves at 1.15 s, holds its position
from 1.25 through 1.80 s even after its facing settles, and enters at 2.00 s. With the other Wisps removed and its
starting position and facing preserved, it enters at 1.40 s and gets first gold at 6.40 s instead of 7.00 s.

The [tree worker's detour](worker-crowd-routing.md) now asks the miner to yield. Cargo checks
reach after the step as well as before it, so crossing into the boarding cell starts the rotation
in the same frame. The stock 0.1 s poll now sees entry at 2.00 s and gold at 7.00 and 12.00 s
in both engines. The miner here waits at its start, while retail advances before standing.
Removing the other starting Wisps after the orders and polling every 0.05 s gives native entry
and first gold at 1.35 and 6.35 s, one sample early. The interval stays 5 s.

A Wisp inside the mine under its own Harvest order reads `harvest` (852018) from `GetUnitCurrentOrder`. The Wisp's
remembered resource target and its issued Harvest target must still identify the same mine in whose cargo hold it
sits. A Wisp explicitly loaded by the mine reads zero, as does a Zeppelin passenger with no current order.
The existing cargo and order records preserve this distinction on reload.
[#2195](https://github.com/saschb2b/open-work-work/issues/2195)

With one Wisp mining on Lost Temple, a scripted Load on a second Wisp in reach issued Board (852043) targeting
the mine, then Stop (851972) on that Wisp in 1.29.2. Targeted Unload on the miner succeeded and issued Stop on
the released Wisp. Loading it again left its current order at zero. A targeted
Unload lets a Wisp out as it does [from every hold](transport-script-orders.md#unload)
([#2487](https://github.com/saschb2b/open-work-work/issues/2487)).

A Peon boarding an Orc Burrow is different: a circle of range + both collisions (about 208), centre to centre. Ours
boards from 225 ([#2158](https://github.com/saschb2b/open-work-work/issues/2158)).
