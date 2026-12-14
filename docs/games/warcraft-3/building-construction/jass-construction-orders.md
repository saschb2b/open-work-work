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
order table. The string-form `IssueBuildOrder(whichPeon, "barracks", x, y)`
resolves the building's UnitUI.slk name and takes the same path; a name no unit
has returns false (see [Unit Type Names](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md#unit-type-names)).

Construction completion publishes both
`EVENT_PLAYER_UNIT_CONSTRUCT_FINISH` and `EVENT_UNIT_CONSTRUCT_FINISH` for the
same structure, so `GetConstructedStructure()` is valid from either callback
family.

## A builder's current order while it builds

While a Human builder raises its site, `GetUnitCurrentOrder` reads `repair` (852024). In 1.29.2
(`tools/parity/probes/econ-build-order.j`) the Peasant's order is the building rawcode on its walk, which
`OrderId2String` names `""`. When the site goes down it fires construct-start, then takes the target order `repair` on
the site with the issued-target-order events. At construct-finish the order is 0 again, with no event. A builder
without Repair places the foundation and reads 0. The Peon inside its Burrow, the Acolyte and the Wisp read 0 while
their buildings rise.

`build_build` in `games/warcraft-3/game/skills/s_build.c` publishes the `repair` order after construct-start when
`repair_build_primary` started the builder's Repair (#1706; `games/warcraft-3/game/tests/t_builder_repair_order.c`).
