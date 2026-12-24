# Paying for a building

Part of [Building construction](../building-construction.md).

1.29.2 takes a building's gold and lumber when the build order is given, not when the worker reaches the site
(#1704). A pending order that never starts its site gives all of the cost back, in the frame it ends.

## Measured in 1.29.2

Probe `build-pay.j` (#1704): Lost Temple with its creeps removed, Player 0 Human at 5000/5000, one Peasant per case,
the purse logged on every change (checked every 0.05 s).

| Case | 1.29.2 |
|---|---|
| Farm ordered 1250 away | 80/20 taken by the next look (0.05 s); nothing more when construction starts ~6 s later |
| Stop 1 s after the order | all 80/20 back in that frame |
| Move order 1 s after the order | all 80/20 back in that frame |
| `KillUnit` on the worker 1 s after an Altar order | all 180/50 back in that frame |
| An enemy unit on the spot before the order | `IssueBuildOrderById` returns false; nothing is taken |
| An enemy unit put on the spot 1 s after the order | 80/20 taken at the order, all of it back when the worker reaches the blocked spot |
| An Altar build order 1 s after a Farm order | the Farm's 80/20 back and the Altar's 180/50 taken in that frame |
| A player's Peasant: B, F, two Shift-clicks (probe `pay-queue.j`, input through `--driver`) | each Farm's 80/20 at its click (7.35 s, 8.70 s), two indicators up while the Peasant walks to the first |

Not measured: `RemoveUnit` on the worker (treated like death here), and a queued entry refused when its turn comes
(refunded here, like a refused arrival). In the first runs the Barracks orders were refused because their sites
touched unexplored ground, "Must explore there first." (#1972); the probes now turn fog and black mask off.

## Ordered inside a Gold Mine

Measured in 1.29.2 with `tools/parity/probes/build-from-mine.j`
([#3328](https://github.com/saschb2b/open-work-work/issues/3328)): a script orders a Peasant with 1000 gold and lumber
0.3 s after it went into a Gold Mine. In every case it stays its full 1.0 s inside, keeps `harvest` as its order until
then and comes out with its gold.

| Order inside | Answer | Purse | As the Peasant comes out |
|---|---|---|---|
| a Farm | yes | 920/980 at once | the issued-order event, then it walks to the site and builds |
| a Farm, 0.2 s later another | yes, yes | 920/980 both times: the first is paid back | the second Farm's event alone, and that Farm is built |
| a Farm, 0.2 s later `stop` or `move` | yes, yes | 1000/1000 again at once | the later order's event alone; it stands, or walks |
| `move`, 0.2 s later a Farm | yes, yes | 920/980 at once | the Farm's event alone |
| a Farm with 10 gold in hand | **yes** | unchanged | the Farm's event; it stands there without an order |
| a Farm on the mine | no | unchanged | nothing, the harvest goes on |

A player's click on a site is taken the same way (`input-mine-select.j`, stage 24), and so are a right-click, Stop and
Hold Position: each raises its event as the worker comes out, not at the click
([orders inside](../selection-and-control.md#inside-a-mine-or-a-transport)).

Ours refused the player's click, pulled the worker out at once for a script's build order, without its gold, and
raised the events of the other orders at once.

Not measured: a site that somebody takes while the Peasant is still inside. The cost comes back there and the harvest
goes on.

## The event comes before the payment

Outside a mine 1.29.2 raises the event of a script's build order first and takes the cost after it: 1000/1000 inside the
trigger, 920/980 as the native returns (`build-from-mine.j`, case `out`,
[#3360](https://github.com/saschb2b/open-work-work/issues/3360)). Ours paid first. `build_order_issued`
(`skills/s_build.c`) now publishes the event, runs its triggers and then pays, for a click too. An order the trigger
replaced or stopped pays nothing, another site it ordered has paid for itself. A trigger that empties the purse leaves a
worker that stands with no order and has paid nothing (`order-event-purse.j`, case `farmpoor`).

## How it works

- `build_order_pay` (`skills/s_build.c`) charges through `G_ChargeBuilding` once the order is accepted and its event is
  out, and sets `unitOrders_t.build_paid`. The command state `G_ExecuteBuildOrder` checks first proves the cost
  affordable, so an unaffordable order is refused at the click.
- `G_ClearBuildPreview` (`g_building.c`) is the one way out of a pending order: Stop, Move, any order that leaves
  the Build move (`g_ai.c`), death, removal (`g_utils.c`) and a replacing build order all go through it. It calls
  `S_BuildOrderRefund` (`skills/s_build.c`), which gives the whole cost back through `G_RefundBuilding` while
  `build_paid` is set.
- At arrival `build_build` also clears the indicator, which refunds; it then revalidates placement and command state
  and takes the cost again with `G_ChargeBuilding`, all in one frame. A refused arrival therefore ends refunded with
  no extra code, and the purse never shows the round trip.
- A Shift-queued site is charged at the click by `build_queue_site`, and refused there if it cannot be paid.
  `CAbilityBuild` gives the cost back on `A_QUEUE_ORDER_CANCEL` (Stop, any unqueued order, death, removal) and on
  `A_QUEUE_ORDER_START`, where `build_order_pay` takes it again in the same frame, ahead of the entry's event.
- A worker inside a Gold Mine gets its site as a queued entry too (`build_order_in_mine`), after the entries it had
  unless Shift is held. The entry of a script's order without the money has no indicator, so nothing is paid back.
- `build_paid` is saved with the raw orders record (save version 248, browser 108).

Tests: `tools/oww.py test wc3-engine 'wc3_build_cost.*'` (`games/warcraft-3/game/tests/t_build_cost_at_order.c`) and
`'wc3_mine_orders.*'` (`games/warcraft-3/game/tests/t_mine_orders.c`).
