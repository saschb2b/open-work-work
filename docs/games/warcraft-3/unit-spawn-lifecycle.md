# Runtime Unit Spawn Lifecycle

## Contract

`SP_SpawnAtLocation()` is the presentation-aware runtime spawn path. It binds
unit data, initializes the edict, installs the normal unit callbacks, and calls
`birth`, which selects the birth animation and stores the authored build time in
`edict.wait`.

`SP_SpawnAtLocationNoBirth()` performs the same initialization without that
presentation lifecycle. It is appropriate when the caller owns the resulting
state, such as restoring a gold-mine overlay.

The runtime spawn path links the edict only after `SP_CallSpawn()` completes.
`SP_SpawnUnit()` derives a building's collision radius from its authored data;
linking first leaves the server broad-phase bounds at zero and lets movers walk
through the building even though its entity state reports collision.

JASS `CreateUnit` is an immediate creation operation. `unit_create()` therefore
uses the no-birth path, enters `stand` once, applies the requested facing, and
activates food. It must not call `SP_SpawnAtLocation()` followed by `stand()`:
`stand()` changes the animation but does not clear the birth wait, leaving a
ready unit with a stale build-time delay.

Mobile runtime units are moved to a nearby legal point when the requested
location overlaps static pathing. If the bounded search finds none,
`CreateUnit` preserves its handle contract by retaining the requested point and
logs a warning with the unit, player, and coordinates.

Movement-disabled units keep the requested point. A map that clears `umvt` writes an empty string to
`UnitData.moveTypeName`, equivalent to the stock `movetp` value `_` on buildings and wards. Only a missing
cell (`NULL` in a partial row) defaults to ground movement. `unit_movement_class` in `skills/s_move.c`
used to treat both cases as foot movement ([probe batches K and M](unit-placement-cells.md#measured-in-1292)).

A type that kept its speed walks straight through everything ([empty unit fields](empty-unit-fields.md)), where it
was locked in place until #2939. `G_CanRepositionUnitAt` uses `M_UnitMoveDisabled` for `CreateUnit`,
`SetUnitPosition` and `SetUnitPositionLoc`. A disabled unit has no collision domain unless it is a structure.
`unit_collision_domains` checks `EF_BUILDING` first so a building still blocks ground and sea units alongside its
static footprint.

Structures keep the requested point too. A rooted Ancient (Tree of Life, Ancient of War, ...) authors `foot` for its
uprooted walk, so it is no movement-disabled row, but while rooted it carries `EF_BUILDING`
(`G_UnitIsStructure()`) and `G_CanRepositionUnitAt()` accepts it where it is asked to stand. Uproot clears the flag,
so a walking Ancient is nudged like any unit. Before, the walking search moved a scripted Tree of Life: at Lost
Temple's north start it went from the point `MeleeStartingUnitsNightElf` chose beside the mine to 929 units away,
and the start-up `entangleinstant` failed ([race mechanics](race-mechanics.md)).

Do not classify scenery from speed or weapons: an earlier heuristic (no movement
type + zero speed + no enabled attack, `CreateUnit` only) left towers nudged,
farms not, and `SetUnitPosition` inconsistent with `CreateUnit`.

The creation search (1.29.2's ring search, see
JASS repositioning in [pathfinding](pathfinding.md)) also respects live-unit
occupancy. Its collision queries use the server's linked-entity spatial index so dense scripted spawns do not
scan every edict at each of the search's up to 3968 candidate cells.

Construction, training, and summons use `SP_SpawnAtLocation()` directly because
their owning systems may consume the birth presentation or replace it with a
construction/hidden lifecycle afterward.

## Verification

`wc3_api.createunit_static_scenery_keeps_requested_spawn` verifies that a
stock-shaped Frostmourne row keeps its requested point when pathing is blocked.
`wc3_api.createunit_custom_static_scenery_keeps_requested_spawn` verifies a
custom rawcode inherits the scenery rows and applies a non-stock max-health
override without moving.
`wc3_api.movement_disabled_armed_unit_keeps_requested_position` verifies an
armed `_` row with a non-zero speed cell through both `CreateUnit` and
`SetUnitPosition`. All live in `games/warcraft-3/game/tests/t_api.c`.

`wc3_melee_entangle_start.tree_of_life_stands_where_blizzard_j_puts_it_and_entangles` verifies a rooted Tree of
Life keeps its scripted point on unwalkable ground and entangles the mine, and
`wc3_melee_entangle_start.uprooted_ancient_is_still_moved_off_blocked_ground` that an uprooted one is still moved
(`games/warcraft-3/game/tests/t_melee_entangle_start.c`).

`wc3_api.createunit_starts_ready_without_birth_delay` separately verifies that
the created unit enters `stand` with `wait == 0`, and
`wc3_api.createunit_links_building_collision_bounds` covers the corresponding
server-link contract with a synthetic building row and verifies that its
collision-sized bounds are visible to `BoxEdicts()`.

Run both Warcraft III data modes with:

```sh
make test-wc3-engine WC3_PATTERN='wc3_api.createunit_*'
```

See [Human07 Mission Troubleshooting](human07-troubleshooting.md) for the complete
mission investigation, deferred `RemoveUnit` semantics, `SuicidePlayer`, and the
confirmed building-link regression.
