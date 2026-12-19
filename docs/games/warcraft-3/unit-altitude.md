# WC3 Unit Altitude And Support Surfaces

## Contract

Warcraft unit altitude is data-driven. `UnitData.moveHeight` (`umvh`) is the unit type's authored default fly height;
`edict_t.unitinfo.FlyHeight` is the mutable per-unit current height used by `SetUnitFlyHeight`.

The server-side world position contract is:

```text
unit s.origin.z = support surface Z + unitinfo.FlyHeight
```

Do not derive vertical placement from MDX bounds, model scale, collision size, or the `movetp` name. Ground units and
`horse` units normally have a zero/near-zero `moveHeight`; the model's own origin/geometry places hooves and feet.
Flying units use the same model-origin rule with a positive authored `moveHeight`.

## Data Flow

```text
Units/UnitData.slk moveHeight / umvh
        -> UnitData_t.moveHeight
        -> SP_SpawnUnit
        -> edict_t.unitinfo.FlyHeight
        -> M_CheckGround
        -> entityState_t.s.origin.z
        -> client MDX transform
```

`GetUnitDefaultFlyHeight` reads the bound `UnitData_t.moveHeight`; it must not return the mutable current
`unitinfo.FlyHeight`.

`SetUnitFlyHeight(unit, height, rate)` updates `unitinfo.FlyHeight` and immediately recomputes Z through
`M_CheckGround`. Current Warsmash also leaves `rate` unimplemented, so Open Work Work intentionally applies `height`
immediately until rate interpolation is implemented as a separate feature.

## Supporting Surface

`M_CheckGround` owns WC3 unit support-surface selection:

| `movetp` | Base surface | Walkable destructable may replace base |
|---|---|---|
| `foot` | terrain | yes |
| `horse` | terrain | yes |
| `fly` | the [ground of flyers](#the-ground-of-flyers), water included | yes |
| `hover` | where a location stands: terrain, or water from half a tile off the shore | yes |
| `float` | `max(terrain, water)` | **no** |
| `amph` on walkable terrain | terrain | yes |
| `amph` swimming (`SWIMMABLE && !WALKABLE`) | `max(terrain, water)` | yes |

A lifted `foot` or `horse` unit (`SetUnitFlyHeight` after the Crow Form trick) keeps the terrain, as in 1.29.2.

Water height comes from the W3E `waterlevel` field using the same bilinear interpolation and
`W3_WaterSurfaceHeight` decode as the renderer: the W3E level plus the tileset's `Water.slk` `height`
(`G_ApplyTilesetWaterHeight` on map load; Outland -1.5 tiles). Amphibious swimming classification uses the immutable terrain WPM, not
baked/static building obstacles; `CM_TerrainPointIsWalkable` and `CM_TerrainPointIsSwimmable` expose that distinction.

Walkable destructables normally use their authored entity Z over the rectangular pathing-texture footprint. The DTrx/DTrf
elevators add their mutable `occluder_height` to that Z immediately, matching `ChangeElevatorHeight`; unit collision size
extends the elevator support footprint so units can stand near the deck edge. Other bridges retain their authored Z.
Renderer mesh conformance may raise a supported unit to the visible surface, but it cannot lower the server-authored
altitude. Each rendering pass indexes the current view's `RF_GROUND_SURFACE` entities
before tracing exact walkable MDX deck geometry for conforming units; this
preserves moving bridge/elevator heights without stale frame-to-frame caching. See [Warcraft III elevators](elevators.md) for the elevator state and animation contract.

## The Ground Of Flyers

1.29.2 does not measure a flyer's height from the ground under it but from a coarse copy of the map that stands over
every hill nearby, so flyers rise before they reach a slope and cross a valley high. Read off rows of vultures seen level
over single raised vertices, a plateau and pools (#3118):

- The copy has one point in the middle of every 2 by 2 cells, counted from the map's corner, so 256 units apart.
- A point holds the highest surface in the square of 3 by 3 cells around it, 192 units to each side.
- The surface is the ground, or the water over a vertex with the W3E water flag, bilinear between vertices. A dry vertex
  keeps a water level of its own in most maps; it does not count.
- Between its points the copy is bilinear.

A single raised vertex in shares of its height, by the cells from it along one axis (both axes multiply):

| Vertex | 0 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| even, between two points | 1 | 1 | 0.5 | 0 | 0 |
| odd, on a point | 1 | 0.75 | 0.5 | 0.25 | 0 |

`CM_W3FlyerHeight` reads it from the vertices (`games/warcraft-3/common/w3_flyer_height.h`). The rows of
`tools/parity/probes/input-flyer-ground.j` come out within 0.03 of a bump of 1.29.2's wherever the units stand in the same
place; ours move units that the script puts at the map's edge (#3126). Before, flyers stood on the ground right under
them, 24 units too low at Lost Temple's start (1280, -6848) and 41 at (680, -6848).

Units that hover (Banshee, Shade, Lich, Wisp) have none of this. They stand on the plain ground, and on the water
wherever the nearest vertex is wet (`CM_W3LocationHeight`, the rule of `GetLocationZ`).

## Rings Of Flyers

The selection, hover and indicator rings lie on the ground, also under a hovering or lifted unit, unless `unitUI.slk`
gives a `selZ`. Only flyers have one: 230 for 57 of them, 170 for the Sentry Ward `nws1`, 0 for Locusts and `zjug`. Their
ring hangs flat at `selZ` above the ground of flyers. A flyer lowered below its `moveHeight` takes its ring down by as
much; one lifted above it leaves the ring where it was (measured with `tools/parity/probes/input-flyer-ring.j` at 90 to
400). It shows on top of water.

The game marks such a unit with `EF_RING_ALOFT` and `R_EntityRingLift` (`games/warcraft-3/renderer/r_game.c`) places the
ring. TODO: the snapshot carries neither `selZ` nor `moveHeight`, so the renderer uses 230 and a `moveHeight` of 240.
That is exact for every stock flyer at its own height except `nws1` (60 too high) and puts the ring 40 too high under a
lowered Flying Machine (280) and 85 under a lowered dragon (325).

## Projectile Height

Basic and spell missile entities already launch from their server-side source Z. Once unit altitude is part of
`s.origin.z`, a flying attacker's launch point naturally inherits its fly height.

Missile steering uses:

```text
target Z = target s.origin.z + target impactZ
```

`G_UnitImpactZ` resolves the ROC/TFT storage split:

- TFT: `UnitWeapons.impactZ`
- ROC: `UnitData.impactZ`

The existing `G_UnitAttack1LaunchX/Y/Z` helpers provide the equivalent source-side ROC/TFT split.

## Horizontal Flying Pathing

Flight altitude and horizontal flight pathing remain separate systems. `AI_FLYING` now selects the static
`PATHING_FLAG_UNFLYABLE`/`0x04` rule for WC3 movement, while ordinary ground movers retain
`PATHING_FLAG_UNWALKABLE`/`0x02`. The distinction is applied to direct and swept static validation, destination
resolution, bounded A*, shared flow fields, closest-reachable fallback, trained-unit exit placement, and the
`SetUnitPosition`/unstuck search. Static pathing textures also preserve the authored green-channel UNFLYABLE cells.

Dynamic collision remains an independent layer rule: flying units collide with/avoid other flying units, ground units
collide with/avoid ground units, and the two layers ignore each other. `FlyHeight` is still only the vertical offset from
the selected support surface; Open Work Work does not compare model geometry or model Z extents when deciding whether a
flyer can cross a building, tree, bridge, or other object. An object blocks a flyer only when its authored/static pathing
contributes UNFLYABLE cells.

## Deliberately Not Implemented Here

These related Warsmash features need broader renderer/network/pathing work and should not be faked inside
`M_CheckGround`:

- `FLOAT` swimability and full `AMPH` horizontal routing;
- terrain slope pitch/roll from `elevRad`, `maxPitch`, and `maxRoll`;
- shadow bridge/water semantics;
- gradual `SetUnitFlyHeight` rate interpolation and transform takeoff/landing timers.

## Verification

Focused tests are in `games/warcraft-3/game/tests/t_movement.c`, `t_pathfinding.c`, and `t_api.c`:

- `wc3_flyer_ground.*` (hills, pools, dry water levels, who clears the hills and whose ring hangs)
- `renderer_game.ring_of_a_flyer_hangs_in_the_air_and_any_other_lies_on_the_ground`
- `wc3_movement.fly_height_is_added_to_support_surface`
- `wc3_movement.flyer_uses_water_surface_before_fly_height`
- `wc3_pathfinding.movement_class_pathing_distinguishes_walk_and_fly_bits`
- `wc3_pathfinding.static_path_texture_green_channel_marks_unflyable`
- `wc3_pathfinding.flyer_move_validation_uses_unflyable_static_pathing`
- `wc3_pathfinding.heatmap_cache_separates_ground_and_flying_pathing`
- `wc3_api.flyer_unstuck_search_uses_unflyable_instead_of_unwalkable`
- `wc3_movement.float_unit_uses_water_surface_and_ignores_bridge`
- `wc3_api.fly_height_native_keeps_authored_default_separate`

```sh
python3 tools/parity/probes/flyer-ground-map.py build/flyg
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-flyer-ground.j tools/parity/probes/input-flyer-ground.txt --stock "$PWD/build/flyg/flyg.w3x" --size 1024x768
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-flyer-ring.j tools/parity/probes/input-flyer-ring.txt --stock "$PWD/build/flyg/flyg.w3x" --size 1024x768
```

A future runtime check should compare a known `movetp="fly"` unit and a `movetp="horse"` unit on flat terrain, water,
and a walkable bridge. The horse model origin should remain on the support surface; the flying model origin should remain
`moveHeight` above that support surface.

## See Also

- [WC3 Data Model](../../wc3-data-model.md)
- [WC3 Pathfinding](pathfinding.md)
- [WC3 Attack Damage](attack-damage.md)

## Ownership

`skills/s_move.c` owns `M_CheckGround`, movement-type support-surface rules, steering, collision-aware steps,
and waypoint/flow-field handling. Other abilities call these shared locomotion operations. `g_monster.c` retains
unit initialization and the generic animation/behavior scheduler; `g_ai.c` retains acquisition and behavior transitions.
Raven Form's ascent target, timing, and interpolation belong to `skills/s_raven.c`, which updates the ordinary
`unitinfo.FlyHeight` value and calls Move's ground/link operations. See [Raven Form](unit-animation-properties.md).
