# Placement

Part of [Building construction](../building-construction.md).

`G_SnapBuildingPoint()` implements the WC3 pathing-grid alignment used by both authoritative placement and the client ghost:

```text
base lattice = 64 world units, truncated toward zero
odd half-pathing-map dimension -> 32 further from zero on that axis (0 counts as positive)
no authored pathing texture -> 32-unit fallback grid (floored; unmeasured)
```

This is `CreateUnit`'s snap ([measured for build orders](../create-structure-snap.md#build-orders), #1645): an order
at (-2696,-5672) builds a Farm at (-2688,-5632).

The placement cursor carries its authored pathing-texture width/height in dedicated `entityState_t.pathing_width` / `pathing_height` fields. `client/cl_view.c:CL_AddBuilding()` uses those dimensions for the same visual snap. Cursor metadata also carries the authoritative prevented/required pathing-bit masks and the builder entity number to exclude from live-occupancy preview checks. These fields are delta-serialized and have an explicit network round-trip test; world-position fields remain world position only.

`G_EvaluateBuildPlacement()` checks:

- building classification;
- snapped pathing footprint inside the map path grid;
- `UNBUILDABLE` and `UNWALKABLE` static pathing;
- normalized `preventPlace` predicates (`unwalkable`, `unbuildable`, `unflyable`, `blockvision`, `blighted`, `unfloat`, `unamph`);
- normalized `requirePlace` for the same predicates; `unamph` is the compound `UNWALKABLE && UNSWIMMABLE` condition rather than a raw terrain bit;
- the WC3 Gold Mine exclusion rule: a building whose unit abilities accept returned gold (`Argd`, `Argl`, or `Artn` data with gold enabled) must be at least 768 world units centre-to-centre from every live `Agld`-class Gold Mine (`WC3_GOLD_MINE_MIN_DISTANCE`, shared with the build cursor; 1.29.2 took a Town Hall 768 and 770.7 away and refused one 749.1 away, [measured](../ai-expansion-site.md#measurements));
- static building/destructable footprints already baked into `pathmap.original`;
- live unit-circle occupancy, excluding the builder and non-blocking Construction Site Indicators;
- exact build-on-target presence when `isBuildOn` requires a `canBuildOn` structure.

The server's `CM_GetPathingFlagsAt()` includes baked structures. The client world adapter reads terrain
alone, even in a local match. The [placement grid](placement-grid-preview.md) therefore combines terrain
with the footprints of buildings in the viewer's snapshot. The server checks the actual pathing texels
again on placement and arrival.

The footprint is every texel of the pathing texture that stamps anything: red (no-walk), green (no-fly) or blue
(no-build). Placement samples the ground under each such texel, and the whole footprint must be buildable (#1646). The
Town Hall's `PathTextures\16x16Simple.tga` is a 12×12 red-and-blue centre inside a 2-texel blue-only ring, and
1.29.2 refuses a hall wherever that ring would cover unbuildable ground. `W3_ReadPathTex` copies the TGA's bytes as
they are, so `color32_t.r/g/b` hold the file's blue, green and red. `G_PathCellUsed` used to read `.b` alone, which
is the file's red, so it checked only the 12×12 centre. Trigger build orders over every 64-unit point round both of
Plunder Isle's mines (expgrid2, 1378 points) then accepted one more step from every edge of the buildable ground than
1.29.2 did. With every stamped texel checked, that grid and the stepped-mine grid (expgrid, 1962 points) match 1.29.2
at every point. Test: `t_placement_path_ring.c`.

A declared pathing texture that fails to load is a placement failure. Do not silently degrade such a structure to a one-cell footprint; `M_LoadPathTex()` already reports the missing asset.

Placement is checked once when the player confirms the ghost and again when the worker reaches the site. An accepted worker order creates a server-side Construction Site Indicator at the snapped point in both RoC and TFT modes. The indicator uses the normal building `Stand` presentation, freezes its first frame, and applies white vertex colour with alpha 128; it does not use the building's `Birth` animation. It is private order presentation: `s.player` identifies the issuing player and `SVF_OWNER_ONLY` keeps it out of every ally/opponent snapshot, while the real construction entity uses normal world visibility once the worker arrives. The indicator has zero gameplay collision and does not bake static pathing, so units can walk through it and multiple workers can reserve the same visual point. `G_CreateBuildPreview` (`units/build_preview.c`) binds visual data directly without calling `SP_CallSpawn`, so the indicator has no `SVF_MONSTER` flag, thinker, combat state, aura participation, FOW blocker bit, or unit-group/tech membership; real structures under construction (`G_GetConstruction`) likewise cannot acquire targets, attack, retaliate, or emit auras until completion (`t_build_preview_inert.c`, [#2767](https://github.com/saschb2b/open-work-work/issues/2767)). The order takes the building's cost when it is accepted; arrival gives it back, revalidates and takes it again, so a refused arrival ends refunded ([paying for a building](build-cost-at-order.md)). Construction removes the winning worker's indicator and spawns the real building at the stored snapped waypoint, not at the worker's current position. The real building then owns the normal `Birth`/construction presentation. If another construction has won the point first, a later worker fails the arrival check and receives `Unable to build there.`; its indicator is removed and no structure is spawned. Generic placement rejection uses the plain UI message `Unable to build there.`; the Gold Mine exclusion result uses `Unable to build so close to the gold mine.` and resolves its UI sound through the Warcraft `Tooclosetomine` skin key. Requirement/resource failures remain separate command-state messages. `G_LevelString()` resolves only exact `TRIGSTR_<id>` tokens. Previously it parsed arbitrary UI text as trigger-string ID 0, so Human02's WTS entry 0 (the map name) replaced ordinary errors with `Human02`.

**Unexplored ground** ([#1972](https://github.com/saschb2b/open-work-work/issues/1972)). 1.29.2 refuses a player's own
placement whose site the player never explored with `Must explore there first.` (the `Cantsee` error key), and
nothing is ordered or paid. `build_menu_send_builder` (`skills/s_build.c`) checks the snapped centre's
`G_FowPointState` before `G_EvaluateBuildPlacement`. Measured on Lost Temple with real clicks
(`tools/parity/probes/explore-place.j` and `explore-place-driver.py`):

| Site | 1.29.2 |
|---|---|
| Never explored | refused |
| Explored, fogged | accepted, 80 gold taken |
| Centre unexplored, part of the footprint explored | refused |
| Centre explored | accepted |

Retail's fog cells are 128 units on the same lattice as a Farm's 128-unit footprint, so for a Farm "centre" and "whole
footprint" are the same cell. Larger footprints are not measured. A FOGGED `CreateFogModifierRadius` under about 160
explored nothing in retail; probes use `CreateFogModifierRect`. Trigger build orders (`IssueBuildOrderById`) ignore
exploration: 15 Farm sites answered alike masked, fogged and visible, and native matches all of them and the
`hbar`/`halt` grids where 1.29.2 refuses Barracks (`build-explore.j`, 0 differences).

When construction materializes over a friendly mobile unit, the unit is moved to a legal exit without replacing its current order. A Peasant already walking to build a Barracks therefore resumes that Barracks order after being moved clear of the Town Hall footprint.

Once a placement is accepted and starts, the immediate `G_IssueBuildOrder()` path and the player-facing `G_IssueUnitBuildOrder()` path both publish `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` and `EVENT_UNIT_ISSUED_POINT_ORDER`. The builder is `GetOrderedUnit()`, `GetIssuedOrderId()` is the building rawcode, and `GetOrderPointX/Y/Loc()` expose the accepted snapped build point. A Shift-queued site publishes nothing at the click and publishes once when its entry starts, as 1.29.2 does ([order queue](../order-queue.md), [#1988](https://github.com/saschb2b/open-work-work/issues/1988)). Arrival-time revalidation and construct-start/finish are later, separate events. Prologue02 relies on this exact point-order handoff to advance from Burrow placement into the lumber tutorial. See [Issued Target and Point Order Events](../issued-target-order-events.md).
