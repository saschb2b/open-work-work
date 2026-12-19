# JASS construction orders

Part of [Building construction](../building-construction.md).

`IssueBuildOrderById(whichPeon, unitId, x, y)` is a thin JASS adapter over
`G_IssueBuildOrder()`. The integer is the building rawcode, so scripted
construction uses the same server-authoritative worker build list, technology,
resource, placement, pathing, waypoint, and issued-point-order behavior as
command-card and AI construction. It does not spawn a completed structure
directly; `CreateUnit` remains the immediate-spawn path.

Building rawcodes passed to `IssuePointOrderById` or
`IssuePointOrderByIdLoc` are routed to the same build path before the generic
order-id translation. Canonical movement/spell numeric IDs continue through the
normal `G_OrderId2String()` router added by the JASS spell-order work; building
rawcodes are a distinct Warcraft point-order case and are not entries in that
order table. The two answer false, whether or not the worker goes
([measured](../neutral-orders.md#a-building-as-a-point-order)). The string-form `IssueBuildOrder(whichPeon, "barracks", x, y)`
resolves the building's UnitUI.slk name and takes the same path; a name no unit
has returns false (see [Unit Type Names](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md#unit-type-names)).

Construction completion credits the building's food and score, then runs
`EVENT_PLAYER_UNIT_CONSTRUCT_FINISH` followed by `EVENT_UNIT_CONSTRUCT_FINISH`.
`GetConstructedStructure()` and `GetTriggerUnit()` return the completed
structure in both callbacks. The worker's build state remains live during
these callbacks. Earlier queued events keep their place in the frame's queue.

## A builder's current order while it builds

While a Human builder raises its site, `GetUnitCurrentOrder` reads `repair` (852024). In 1.29.2
(`tools/parity/probes/econ-build-order.j`) the Peasant's order is the building rawcode on its walk, which
`OrderId2String` names `""`. When the site goes down it fires construct-start, then takes the target order `repair` on
the site with the issued-target-order events. Both finish callbacks still read `repair`. The Peasant then becomes
idle without issuing another order. A builder without Repair places the foundation and reads 0.

The Burrow and Moon Well finish callbacks still see the worker hidden with the building rawcode as its current order.
The Peon then emerges. If it can start gold mining, both immediate-order listeners read 851974 before both Harvest
listeners read 852018 with the mine as target. A point Move accepted for the hidden Peon during finish waits in the
existing order queue, keeps the construction order current in both finish callbacks and takes effect at release.
Its issued events replace the two default order pairs. The automatic handoff checks that the worker and mine are
still live after the immediate-order callbacks.

These observations use the two finish scopes and direct worker-order scopes added to the Lost Temple
`tools/parity/probes/econ-build-order.j` measurement for #2340. The construction start and finish timestamps can
differ between engines even when the callbacks at the finish follow the same sequence.

`build_build` in `games/warcraft-3/game/skills/s_build.c` publishes the `repair` order after construct-start when
`repair_build_primary` started the builder's Repair (#1706; `games/warcraft-3/game/tests/t_builder_repair_order.c`).
