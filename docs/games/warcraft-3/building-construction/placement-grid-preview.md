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

Build-on-target structures (`UnitData.isBuildOn`) are intentionally excluded from the coloured grid for now. Their authoritative validity depends on finding an eligible `canBuildOn` parent, and that parent-eligibility state is not yet part of the client cursor contract. The ghost still uses authored dimensions for snapping; suppressing the grid is preferable to showing a misleading all-green plan.
