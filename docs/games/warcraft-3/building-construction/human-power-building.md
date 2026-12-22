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

and costs `DataC` of the building's `goldRep` and `lumberRep` over the whole construction, however fast that goes. `+set wc3_build_all 1` suppresses those costs.

### What the helpers pay

Measured in 1.29.2 with `tools/parity/probes/repair-cost.j` (its `join`, `pair`, `trio` and `leave` cases, #3322). The first builder pays nothing, also one who resumes an unattended site. The helpers have one meter between them, with `n` helpers at work:

```text
seconds per gold = buildTime / (goldRep * n * DataC * (1 + n * DataD))
```

A Farm (80 gold, 20 lumber, 35 s) with the stock 0.15 and 0.6 takes a gold every 1.82 s from one helper, every 0.66 s from two and every 0.35 s from three. [Payment](repair-orders.md#payment) describes the order's demand for one gold and one lumber, the payment in advance and the end without money. All helpers stop then, and the first builder goes on. The number of helpers changes the payments so:

- A helper comes or leaves: a payment that is less than a second away stays where it is. A resource whose next payment is further off is paid at once, and its time starts over. So a third helper at a Farm costs a lumber at once and no gold.
- The first builder leaves: a helper takes over and pays no more. The ones left over begin anew with a gold and a lumber. In 1.29.2 they stop for 0.3 s and give themselves the repair order again; ours go on at once and without the event (#3355).

Ours charged each helper by the building's own time, whatever its speed, so five helpers paid a quarter of the price.

Ordinary repair aliases remain separate and do not acquire Human power-building behavior automatically. Human power building additionally requires a paused construction component (`G_GetConstruction(ent)->paused`) and a positive `DataD`; standard `Aren` / `Arst` Repair rejects an unfinished structure.

Construction HP is additive. Each builder contributes the same fraction of `(max_life - 10% start_life)` as its construction-time contribution, rather than snapping HP back to the value implied by total progress. Damage dealt while a structure is incomplete therefore remains damage until separately repaired or construction completes.

Completion clears paused/constructing state, releases the held birth animation, restores full life, assigns positive `foodMade` to the completed building's per-edict food bookkeeping, publishes `EVENT_PLAYER_UNIT_CONSTRUCT_FINISH`, and refreshes resource/HUD state. Death/removal can therefore subtract the same contribution symmetrically.
