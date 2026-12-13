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
