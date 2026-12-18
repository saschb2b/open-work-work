# Placement grid preview

Part of [Building construction](../building-construction.md).

The client draws one terrain rectangle per 32-unit cell under the placement model. Out-of-bounds cells,
cells failing the cursor's pathing masks and occupied cells are red. The rest are green. The cursor's
ignored entity number excludes the worker who opened the menu.

The client terrain lacks the server's baked building pathing. A Town Hall's 16×16 footprint includes
corners and a walkable no-build rim outside its movement circle. `S_BuildFootprint` supplies live
structures' dimensions in the existing snapshot fields `pathing_width` and `pathing_height`.
`CL_AddBuildingPlacementGrid` clips these rectangles to the cursor, excluding an edge that only
touches it. Dead buildings and site indicators leave no footprint. The preview has dimensions only,
so a custom texture with holes can mark more ground than the server's per-texel check.

Gold-return town halls add one whole-footprint check. If a cursor marked `EF_RESOURCE_RETURN` is
closer than `WC3_GOLD_MINE_MIN_DISTANCE` (768 world units, centre to centre) to a visible
`EF_RESOURCE_SOURCE` mine, the entire grid turns red. The server also checks mines outside the
client's snapshot.

The cursor packs its per-cell preview metadata into one aligned `DWORD`: bits 0..15 are the ignored entity number, bits 16..23 are prevented pathing predicates, and bits 24..31 are required pathing predicates. Most predicates map directly to WPM bits; `unamph` uses the authored `0x80` predicate value but is evaluated by the WC3 world adapter as `UNWALKABLE && UNSWIMMABLE` rather than sampled as a raw pathing bit. The same adapter handles the Naga shallow-water exception. The universal client submits the pathing sample and authored masks to the active game's `CL_GameBuildPathingBlocked()` hook and only draws its returned blocked/valid colour. The authoritative WC3 result still comes from `G_EvaluateBuildPlacement()`. `EntityPathingPreviewPack()` and the matching accessors are the only code that should depend on that wire layout. Resource-placement classification reuses spare `entityState_t.flags` bits rather than widening the cursor payload; the same flags survive ordinary entity deltas and have explicit round-trip coverage.

Entities without footprint dimensions use `entityState_t.collision` for circle overlap.
`entityState_t.radius` is the selection circle.

In 1.29.2 a Farm over a Town Hall shows a translucent red square over the Hall, underneath the Farm.
Drawing the grid with ground decals hid it completely. The client sets `viewDef_t.splat_before_entity`
to the placement model's index. `R_DrawSplatRects` batches the white-texture rectangles at alpha 76/255
over earlier solids with depth testing off. The depth buffer stays intact for the opaque preview model.

## The pointer and the ghost

Measured in 1.29.2 with `tools/parity/probes/input-place.j` and its two scripts ([#2769](https://github.com/saschb2b/open-work-work/issues/2769)):

| Pointer over | 1.29.2 while a building is placed |
|---|---|
| The world | The ghost and its squares, no pointer. No unit under it gets a ring, a name or a bar |
| The command card, minimap or top bar | The normal hand, no ghost |
| The HUD, right after a click on the build button or a Tiny Great Hall | The ghost waits where the pointer left the world, with no hand, until the pointer is back in the world |
| The edge of the screen | The view scrolls, no arrow |

The same holds for an Ancient's Root and a Tiny Great Hall (`S_TargetModePlacesBuilding`). The ghost is held still:
shots up to 1.1 s apart were alike, so it spawns no particles and no ribbons. `CL_PlacementPointer` (`client/cl_input.c`)
answers where the ghost stands in for the pointer.

Squares over units of the builder's own player stay green, even a paused one's, though the order is then refused
([#1512](https://github.com/saschb2b/open-work-work/issues/1512)). Squares over another player's units are red.
Allied units are not measured. The squares cover units and mines as well as the ground: `R_DrawEntities` draws the
waiting instanced batches before them.

## Structures built on another

A Haunted Gold Mine (`UnitData.isBuildOn`) goes on the Gold Mine under the pointer. Its ghost then stands on the mine
with every square green. Anywhere else it follows the ground and every square is red, also beside the mine. What
counts is the pointer's hit on the mine, not the distance: on a 20-pixel grid of 100 points, the ghost jumped to the
mine at exactly the points where a hover marked it ([hit test](../selection-and-control.md#mouse-hover-ray-picking)).

Such a cursor carries no pathing predicates, which tells the client to look for a parent (`CL_PlacementParentIn`). A
click sends the parent's own position. The snapshot marks gold mines (`EF_RESOURCE_SOURCE`) but not `canBuildOn`
itself. Only the Gold Mine has it in the stock data. Over another structure that a map gives `canBuildOn`, the squares
are red and the click still works near its centre.

## The middle column

With the camera on a multiple of 128, the middle column of the screen looks along a terrain tile's edge. Rounding put
the ground hit outside both tiles, so the ghost flickered away there and clicks were lost. `R_TraceHeightmapTile` now
takes a hit up to a thousandth of a tile past an edge (`tests/test_renderer_ground_trace.c`).
