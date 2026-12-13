# Human construction and power building

Part of [Building construction](../building-construction.md).

A successfully started Human structure uses explicit construction state on the building:

```text
construction = allocated construction record
construction.paused = true
construction.primary_builder = original Peasant, or none when it has no Repair
construction.progress = 0
life = 10% max life
```

The pending Construction Site Indicator holds the first frame of the building's normal `Stand` animation at 50% alpha; it is a marker, not construction progress. Once construction starts, the indicator is removed and the real building advances `Birth` from authoritative construction progress. The builder's `UnitData.race` selects the style, not its build ability: a Human-race builder starts Human construction whatever its build ability, an Orc-race unit with Human Build (`AHbu`) builds Orc-style. A Human-race builder **without Repair** (`Ahrp`/`Arep`, for example `uabi = AHbu` alone) places the foundation (construct-start event, 10% life) and stands idle; nothing raises it until a Repair worker takes it over. Earlier builds sent it to the legacy fallback, which built anyway, so maps built here and not in retail (KGS TD's heroes). Retail 1.29.2, checked on a test map with custom builders ordered by `IssueBuildOrderById`: Peasant and Archmage with `AHbu` alone left a Farm at 50/500 for 87 s with the builder's order 0; with `AHbu,Ahrp` it was built in 35 s; an Orc-race Peon with `AHbu` alone built it from inside (`t_human_build_repair.c`). Its authored pathing footprint is baked as the route obstacle and other occupants are relocated, but the **primary builder is not relocated**: it stays exactly where the accepted build order ended, which may be inside its own site. Repair range is measured against the authored footprint, so the worker is already in range and contributes `1.0` construction time from there. Earlier builds moved the worker to the first ring exit of `SP_FindUnitExitPosition()`, which produced a visible horizontal jump at construction start; ordinary Repair orders also approach their target through movement/pathfinding and never teleport to the structure. Selection radius is not a substitute for pathing geometry. This preserves the retail behavior where other workers can walk through a pending Construction Site Indicator but not through the real construction site. If the builder stops, dies, or receives another behavior, Repair teardown clears the primary-builder association and no autonomous timer advances the paused structure. A later Human Repair worker can become the new primary worker. A worker ordered back out of a baked footprint walks to the nearest legal point (see [Pathfinding](../pathfinding.md)), so keeping the builder on its site cannot strand it.

To check such a rule in retail, make a test map with the editor's tools and let its script print what happens:

```sh
maptool -newmap -data War3.mpq -data War3x.mpq -save base.w3x
maptool -jassgen base.w3x -data War3.mpq -data War3x.mpq -save gen.w3x   # then mpqtool cat war3map.j > gen.j
maptool -objects base.w3x -data War3.mpq -data War3x.mpq -new hpea -obj h000.uabi=AHbu -save obj.w3x
maptool -script obj.w3x -data War3.mpq -data War3x.mpq -j test.j -save test.w3x
```

`test.j` is `gen.j` whose `main` starts a 0.5 s timer that creates the builders, orders `IssueBuildOrderById`,
registers `EVENT_PLAYER_UNIT_CONSTRUCT_START`/`_FINISH` and prints `GetUnitState(site, UNIT_STATE_LIFE)` and
`OrderId2String(GetUnitCurrentOrder(builder))` every 3 s with `DisplayTimedTextToPlayer`. Run it as
`Warcraft III.exe -window -loadfile "Maps\Sub\x.w3x"` under Proton's `files/bin/wine` on a hidden `Xvfb` with a scratch
prefix holding Proton's `libvkd3d*.dll`, and grab frames with `ffmpeg -f x11grab`.

`GetUnitCurrentOrder` reads 0 once a builder is idle, also after a Repair finishes, as in retail
([completion and polling](../order-queue.md#completion-and-polling)).

Mobile units already inside the footprint are placed at legal exits when the real construction obstacle begins blocking routes and again when the building completes. The second pass is needed because units may enter during construction. Occupants are moved in entity order so each selected exit becomes a dynamic blocker for the next search; multiple units therefore receive distinct legal positions. The Human primary builder and a worker hidden inside an Orc or Night Elf construction are excluded from these moves: the builder works from its own site, and a hidden worker follows its race-specific release or consume lifecycle.

Additional `Arep` repairers use the ability's authored data:

- `DataC` -> incremental power-build cost ratio;
- `DataD` -> additional construction-time contribution.

Each additional worker independently contributes:

```text
progress += frame_time * DataD
```

and accumulates incremental gold/lumber cost from the building's `goldRep` / `lumberRep`, build time, and `DataC`. An additional repairer stops when that incremental payment cannot be made. `+set wc3_build_all 1` suppresses those debug-time costs.

Ordinary repair aliases remain separate and do not acquire Human power-building behavior automatically. Human power building additionally requires a paused construction component (`G_GetConstruction(ent)->paused`) and a positive `DataD`; standard `Aren` / `Arst` Repair rejects an unfinished structure.

Construction HP is additive. Each builder contributes the same fraction of `(max_life - 10% start_life)` as its construction-time contribution, rather than snapping HP back to the value implied by total progress. Damage dealt while a structure is incomplete therefore remains damage until separately repaired or construction completes.

Completion clears paused/constructing state, releases the held birth animation, restores full life, assigns positive `foodMade` to the completed building's per-edict food bookkeeping, publishes `EVENT_PLAYER_UNIT_CONSTRUCT_FINISH`, and refreshes resource/HUD state. Death/removal can therefore subtract the same contribution symmetrically.
