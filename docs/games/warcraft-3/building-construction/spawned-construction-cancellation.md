# Spawned construction cancellation

Part of [Building construction](../building-construction.md).

Once a race-specific structure has spawned, cancellation is owned by the unfinished structure rather than by the worker's placement mode. `G_GetCommandButtons()` exposes Warcraft's `CmdCancelBuild` while the unit carries a construction component (`G_GetConstruction(ent)`), and the active construction icon in the info panel submits the same command. `CmdCancelBuild` resolves through the shared Cancel handler to `G_CancelStructureConstruction()`.

The authoritative lifecycle is:

```text
validate live controlled construction
    -> refund Misc.ConstructionRefundRate (0.75) of the recorded base gold/lumber payment
    -> G_StopConstruction()
       -> release Human Repair/power-build workers or the race-owned construction worker
       -> clear construction/self-linked queue state
    -> unit_die()
       -> clear food and selection through normal death cleanup
       -> publish ordinary death events
       -> mark the structure dead
       -> rebake static pathing without the dead building footprint
    -> publish EVENT_PLAYER_UNIT_CONSTRUCT_CANCEL
    -> publish EVENT_UNIT_CONSTRUCT_CANCEL
```

The construction record stores the payer and exact base gold/lumber charge at spawn time. This avoids refunding later Human power-build Repair spending and keeps ownership changes from redirecting the refund to the structure's current owner. `wc3_build_all` constructions record no payment and therefore receive no cancellation refund. The refund calculation is isolated in `construction_refund()` (`units/construction_cancel.c`), which reads `ConstructionRefundRate` through `G_CancelRefund` ([Cancel refund rates](cancel-refund-rates.md)).

## What dies and what comes out

Measured in 1.29.2 with `tools/parity/probes/site-cancel.j`
([#3326](https://github.com/saschb2b/open-work-work/issues/3326)) on a Farm, an Orc Burrow, a Ziggurat, a Moon Well, a
Tidal Guardian and a Tree of Life under construction:

| What happens | Events | Refund | The builder |
|---|---|---|---|
| Cancel | the order, the building's death, then `CONSTRUCT_CANCEL` | 75% | comes out, an Ancient's Wisp too |
| The site is killed | its death alone | none | comes out. The Wisp an Ancient uses up dies, its death ahead of the site's |
| The builder inside is killed or removed (Peon, Slave, Wisp) | the building's death, `CONSTRUCT_CANCEL`, then the builder's own death | 75% | is gone |
| A Peasant or an Acolyte is killed | its own death | none | the site stays |
| The site is removed with `RemoveUnit` | none | none | stays hidden with its order for good. Ours lets it out |

Ours told of a cancel ahead of the death, let the site of a dead builder stand and spared the Wisp of an Ancient that was
razed. `G_CancelSiteOfBuilder` and `G_DeathAtSite` (`units/construction_cancel.c`) hold the rules. Tests:
`tools/oww.py test wc3-engine 'wc3_site_cancel.*'`. Still different: 1.29.2's cancelled or killed site is gone within 8 to
10 s, ours leaves its ruin, and a builder inside reads the building's place there.

## The cancel order

A script cancels the same way: `IssueImmediateOrderById(site, 851976)`, the Cancel button's order, returns true,
refunds and removes the site, as 1.29.2 does for every Barracks and Altar site of
`tools/parity/probes/construct-refund.j` (issue #700). 851976 has no name in 1.29.2's order table (`OrderId("cancel")`
is 0), so `G_IssueImmediateOrderById` answers the id itself (`ORDER_ID_CANCEL`) before the production orders, through
`G_IssueCancelOrder` (`units/g_cancel_order.c`); it fell through to them and was refused.

On a finished structure the same order cancels what the button would, as `tools/parity/probes/econ-production.j`
measured on 1.29.2 (issue #1677):

- An upgrade (Town Hall to Keep) gets `UPGRADE_CANCEL` and 75% of its cost back.
- A training or researching building drops the **last** item of its queue with a full refund (`TRAIN_CANCEL
  rifleman`, +205 gold +30 lumber).
- An idle building that trains, researches or upgrades (a Lumber Mill) answers true and changes nothing. A Farm, an Orc
  Burrow and a shop refuse it.

Each taken order, a construction site's too, raises the issued-order event with 851976 before its own events
(`tools/parity/probes/order-bare.j`, [orders without a target](../bare-orders.md)); ours raised none (#3096). Units other
than structures refuse the id. The command card shows the same Cancel (`CmdCancel`, its
`ButtonPos` 3,2) while a structure trains or researches, and `CMD_CancelCommand` sends it through `G_IssueCancelOrder`
(issue #1874). Tests: `wc3_construction_cancel_order.*`,
`wc3_cancel_order.*`.

## Other endings and the indicator

`G_StopConstruction()` is also called when any race-specific unfinished structure dies to combat or is directly removed. That path releases builders and the construction HUD self-link but does **not** publish construct-cancel events or refund resources. Cancellation therefore remains distinct from enemy destruction while still sharing the normal death, food, selection, and pathing lifecycle.

Construction Site Indicators reserve placement visually with a translucent copy of the normal building model in both RoC and TFT, but remain walk-through until the worker arrives. They are owner-only snapshot entities, so other players do not learn a pending build from the marker before the real construction begins. Friendly mobile units are displaced immediately when the indicator is placed; if one returns before arrival, the same displacement is repeated when the real construction entity is spawned. Retail clears the four pathing-cell approach lane around the reserved footprint, not only units already overlapping the footprint; this lets a worker whose existing route is cut by construction continue to its later destination. The indicator remains excluded from static routing, while the real unfinished building is baked as a route obstacle before Repair/build work begins. A worker that reaches the footprint during the indicator window may continue through it, but cannot walk through the construction entity afterward. The live-entity placement check still treats an existing construction as a hard building blocker, so a later worker can show a competing Construction Site Indicator but fails its arrival-time placement validation if the first structure has already spawned. Static building footprints are rebuilt after construction start, completion, and building death. `common/routing.c` excludes dead `SVF_MONSTER` entities from static footprint baking even when their authored `pathtex` remains attached for presentation/save state; dead destructables retain their separate death-path-texture behavior. This prevents cancelled or destroyed buildings from leaving invisible route blockers.

Build the WC3 game with `WC3_DEBUG_BUILD=1` to enable bounded `WC3_BUILD` diagnostics for accepted/rejected orders, region entry, preview lifecycle, arrival validation, displacement, construction start/stop/cancel, and Repair teardown. The trace is compile-time gated and is off in normal builds.
