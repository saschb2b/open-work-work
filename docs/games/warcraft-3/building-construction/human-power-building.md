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

Each additional worker costs `DataC` of the building's `goldRep` and `lumberRep` over the whole construction, however fast that goes. `+set wc3_build_all 1` suppresses those costs.

### Who raises the building

Measured in 1.29.2 with `tools/parity/probes/repair-leader.j`, `repair-takeover.j` and `repair-takeover-more.j` on an empty map: Farms, a Scout Tower and a Town Hall with one to four helpers (#3355). `skills/s_repair_site.c` holds the rules, `wc3_repair_cost.*` pins them.

- The **first builder** is whoever begins at a site that has none at work. He raises it for nothing. Everyone who comes after him helps.
- A stop, a move, a pause, a stun, his death or `RemoveUnit` takes him off it. **Without him the building stands still**: the helpers hammer on, but its life does not rise and nobody pays.
- **Each helper looks for him once in every full second of his own work.** The first one to find none ends his work, gives himself the `repair` order again ([its events](../work-spell-events.md#repair)) and begins anew as the first builder. So the building stands still for up to a second: a helper who began at 2.05 s took over at 6.06 s when the builder left at 6.0 s, and at 7.06 s when he left at 6.4 s.
- Two who look in the same moment both give themselves the order. The second one helps the first and pays a gold and a lumber.
- A paused or stunned first builder begins again afterwards, as a helper if another one has taken over by then.

The speed is a number the building keeps, not a sum over the workers there:

| When | Speed from then on |
| --- | --- |
| A first builder begins, however many help him | 1.0 |
| A helper begins or leaves | 1 + `DataD` (0.6) for each helper at work |
| The first builder leaves | 0 |

So a Farm with three helpers goes up at 2.8. After one of them has taken over it goes up at 1.0, although two still help him, and stays there until their number changes:

| What the two left over do | Speed |
| --- | --- |
| Nothing | 1.0 to the end |
| One stops; he helps again | 1.6; 2.2 |
| Both stop | 1.0 |
| Another Peasant joins them, or the old first builder does | 2.8 |

Ours made the next helper the first builder at once, added up the shares of all workers there and raised no event.

### What the helpers pay

Measured in 1.29.2 with `tools/parity/probes/repair-cost.j` (its `join`, `pair`, `trio` and `leave` cases, #3322). The first builder pays nothing, also one who resumes an unattended site. The helpers have one meter between them, with `n` helpers at work and the building's [speed](#who-raises-the-building):

```text
seconds per gold = buildTime / (goldRep * n * DataC * speed)
```

A Farm (80 gold, 20 lumber, 35 s) with the stock 0.15 and 0.6 takes a gold every 1.82 s from one helper, every 0.66 s from two and every 0.35 s from three. [Payment](repair-orders.md#payment) describes the order's demand for one gold and one lumber, the payment in advance and the end without money. All helpers stop then, and the first builder goes on. The number of helpers changes the payments so:

- A helper comes or leaves: a payment that is less than a second away stays where it is. A resource whose next payment is further off is paid at once, and its time starts over. So a third helper at a Farm costs a lumber at once and no gold.
- A helper takes over: he pays no more. The ones left over pay a gold and a lumber at that moment and go on by the speed of 1.0: a gold every 2.92 s from one, every 1.46 s from two.

Ours charged each helper by the building's own time, whatever its speed, so five helpers paid a quarter of the price.

Not matched: a look comes on our 0.1 s frame. Helpers who reach the building within the same frame look in the same frame, while 1.29.2's come up to 0.1 s apart and only the first of them takes over.

Ordinary repair aliases remain separate and do not acquire Human power-building behavior automatically. Human power building additionally requires a paused construction component (`G_GetConstruction(ent)->paused`) and a positive `DataD`; standard `Aren` / `Arst` Repair rejects an unfinished structure.

Construction HP is additive. Each frame adds the same fraction of `(max_life - 10% start_life)` as of the construction time, rather than snapping HP back to the value implied by total progress. Damage dealt while a structure is incomplete therefore remains damage until separately repaired or construction completes.

Completion clears paused/constructing state, releases the held birth animation, restores full life, assigns positive `foodMade` to the completed building's per-edict food bookkeeping, publishes `EVENT_PLAYER_UNIT_CONSTRUCT_FINISH`, and refreshes resource/HUD state. Death/removal can therefore subtract the same contribution symmetrically.
