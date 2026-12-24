# Warcraft III Race Mechanics

## Scope

The shared WC3 simulation should own common state such as construction progress, food accounting, resources, unit lifetime, and pathing, while race-specific abilities/behaviors own the different state machines used by Human, Orc, Undead, Night Elf, and Naga units.

This document records the source comparison used for Open Work Work's race-specific construction and economy work and the remaining race-mechanic gaps. It is deliberately narrower than a general unit-data reference: a mechanic is listed here when two races perform the same RTS concept through materially different simulation state.

Reference behavior was compared against the bundled Warsmash sources:

- `CBehaviorHumanBuild.java`
- `CBehaviorOrcBuild.java`
- `CBehaviorUndeadBuild.java`
- `CBehaviorNightElfBuild.java`
- `CAbilityNagaBuild.java`
- `CUnit.java`
- `CAbilityOverlayedMine.java`
- `CAbilityBlightedGoldMine.java`
- `CAbilityBlight.java` / `CAbilityTypeDefinitionBlight.java`
- `CAbilityAcolyteHarvest.java` / `CBehaviorAcolyteHarvest.java`
- `CAbilityEntangleGoldMine.java` / `CAbilityEntangledMine.java`
- `CAbilityCargoHoldEntangledMine.java`

under `core/src/com/etheller/warsmash/viewer5/handlers/w3x/simulation/` in WarsmashModEngine.

## Construction strategy contract

Open Work Work stores an explicit `constructionType_t` on the unfinished building. The structure owns the relationship to any temporarily committed worker so cancellation, death, `RemoveUnit`, save/load, and normal completion all use the same teardown path.

| Strategy | Worker state | Progress owner | Completion |
| --- | --- | --- | --- |
| Human | Peasant remains external | Human `Arep` Repair / Power Build | builder remains alive |
| Orc | Peon is hidden, paused, invulnerable inside construction | building-owned autonomous clock | Peon is released beside the building and goes to the nearest Gold Mine |
| Undead | Acolyte remains visible for the summon work window | building-owned autonomous clock | Acolyte is released after the summon window; building continues |
| Night Elf, non-Ancient | Wisp is hidden, paused, invulnerable inside construction | building-owned autonomous clock | Wisp is released beside the building |
| Night Elf, Ancient | Wisp is hidden inside construction and its Food Used is removed | building-owned autonomous clock | Wisp is consumed |
| Naga | Mur'gul builder is hidden, paused, invulnerable inside construction | building-owned autonomous clock | builder is released beside the building |

All strategies begin at 10% maximum life and hold the Birth animation to authoritative construction progress. Human remains paused unless a valid Human Repair participant advances it. Orc, Undead, Night Elf, and Naga construction advance once per simulation frame through `G_RunConstructionFrame()` and add the corresponding fraction of `(max_life - start_life)` rather than deriving HP from absolute progress; damage to an unfinished building therefore remains damage.

`skills/s_build.c` honours Warcraft's authored Naga build ability before race fallback: a worker that owns `AGbu`, including a custom alias whose base resolves to `AGbu`, enters `CONSTRUCTION_NAGA` even when `UnitData.race` is not Naga. Otherwise `UnitData.race` picks the strategy: a Human-race builder always starts `CONSTRUCTION_HUMAN` and becomes its primary builder only if it has Repair (without it the foundation waits at start life, as in retail; see [Human construction and power building](building-construction/human-power-building.md)), while unknown/custom workers without a recognized construction style retain the legacy construction fallback.

## Worker ownership and lifetime

`edict.construction.primary_builder` remains the Human Repair owner. Race strategies that temporarily own a worker use the separate `edict.construction.worker` reference plus its `spawn_time`; these are distinct because Human can have multiple Repair participants while Orc/Night Elf/Naga construction has one internal worker and Undead only retains the summoner for the opening work animation.

An internal worker is `RF_HIDDEN`, paused, and temporarily invulnerable. `RF_HIDDEN` makes it hollow to Open Work Work collision/pathing and keeps it out of ordinary selection/idle-worker presentation. Its pre-construction invulnerability state is restored when released.

`G_StopConstruction()` is the common non-completion teardown. It:

1. cancels Human Repair participants;
2. releases an Orc/Night Elf/Naga worker or an unfinished Ancient Wisp;
3. releases an Undead summoner if its short summon window is still active;
4. restores an Ancient Wisp's authored Food Used when construction does not finish;
5. clears construction state and the held Birth animation.

Both unit death and direct `G_FreeEdict()`/`RemoveUnit` call this path. Direct removal must not strand a hidden/paused worker.

On successful Ancient completion, the Wisp has already relinquished its Food Used and is removed instead of released. For cancellation/destruction the Wisp survives and its authored `UnitBalance.foodUsed` is restored.

A Peon leaving a finished building goes back to gold (#1705). In 1.29.2 a Peon that had no order before building a
Burrow 1341 from its mine came out with the current order `harvest` (852018) and walked the 1162 to the mine. Peasants
whose Farms finished 450 from the mine stood idle (`tools/parity/probes/econ-build-return.j`). `G_ReleaseConstructionWorker`
therefore starts `harvest_auto_start_gold` for a completed `CONSTRUCTION_ORC` worker and publishes a `harvest` target
order on the mine it picked, so `GetUnitCurrentOrder` reads it. Before that `harvest` event comes an immediate order
event with the nameless order 851974 (`ORDER_ID_NAMELESS`), as 1.29.2 fired both at the Burrow's construct-finish
(`tools/parity/probes/econ-build-order.j`, #2123). A worker without Harvest, or with no mine to go to,
stands as before. Human builders keep their own rule in `repair_stop_reason`: only a finished Town Hall sends its
Repair workers to `autoharvestgold`. A Wisp and a Mur'gul Slave, which also build from inside, stand idle with order 0
when their building is done: in 1.29.2 a Wisp left its Moon Well 52.55 s in, with its Tree of Life's mine entangled
1591 away, and a Mur'gul Slave its Coral Bed 48.15 s in, 1237 from a mine beside its Temple of Tides
(`tools/parity/probes/econ-build-return-inside.j`, #1960). Open Work Work does the same; each comes out within about
50 of where 1.29.2 put it.

The probe also showed a Peon whose build order 1.29.2 refused (`IssueBuildOrderById` false) taking `harvest` at once,
while a refused Peasant stayed idle. Open Work Work already does the same.

## Naga construction and terrain predicates

Warsmash gives Naga a distinct `AGbu` / `CAbilityNagaBuild`, but that ability deliberately reuses `CBehaviorOrcBuild`. Open Work Work mirrors the worker-inside lifecycle while retaining `CONSTRUCTION_NAGA` as a distinct simulation identity: the Mur'gul builder is hidden, paused, and temporarily invulnerable while the unfinished structure advances autonomously, then the shared completion/cancellation/destruction path restores the worker.

Building terrain legality remains data-driven. The common `preventPlace` / `requirePlace` parser understands Warcraft/Warsmash `unwalkable`, `unbuildable`, `unflyable`, `blockvision`, `blighted`, `unfloat`, and compound `unamph`. `unamph` is true only when a cell is both unwalkable and unswimmable; the same predicate rule is used by authoritative placement and the client preview grid. Naga construction does not bypass these pathing rules. Open Work Work's existing default building masks still apply, so stock shallow-water parity should be verified from the authored Naga object data before relaxing a global placement policy.

## Naga Submerge

`Asb1`, `Asb2`, `Asb3`, and `ANsu` use Warcraft's paired `submerge` / `unsubmerge` orders. The ability row supplies the normal unit type in Data A and the submerged unit type in UnitID, so the runtime transforms the same edict between authored forms rather than hard-coding Myrmidon, Royal Guard, or Snap Dragon rawcodes. Both orders are legal only on terrain that is swimmable and not walkable; submerging elsewhere reports the Warcraft command-error key `Cantsubmergethere`. Surfacing is the inverse transform.

The submerged state is stored as an ability status so the alternate command state and save snapshot remain attached to the same unit identity. The submerged form uses `RF_HIDDEN` through the existing gameplay-invisibility visibility path: owners/shared vision can still receive the unit while hostile viewers require ordinary detection. The alternate unit row remains authoritative for movement speed, attacks, model, and other submerged-form stats. The status is the hidden state alone: it begins with the submerged type and ends as the Naga is told to surface, while the type says which way an order goes.

1.29.2's timing (#3213; `tools/parity/probes/input-created-water.j` on the map of `water-depths.py --deep`): the order is current for the row's `Dur` (Myrmidon 0.67 s, Royal Guard 0.7 s, Snap Dragon 0.6 s), both ways, with no cast point. At its end the type changes, and a submerging Naga becomes invisible then. One told to surface is visible at once. `S_SpellMorphMs` and `A_MORPH_END` carry this, as for [other unit morphs](spell-cast-phases.md#when-a-unit-morph-changes-type). Ours waited the cast point of 0.5 s and turned the Naga at the effect. A Naga a script creates submerged is hidden and in its `Alternate` clips from birth; on dry ground 1.29.2 refuses its `unsubmerge`. See [units created in a second form](unit-animation-properties.md#units-created-in-a-second-form).

The normal Warcraft UI skin/error-string selector remains four-race indexed. Campaign Naga interface responses should therefore come from the same map/game-interface override mechanisms used by Warcraft campaign content; Open Work Work must not invent a fifth built-in `war3skins` race category merely because `RACE_NAGA` exists in gameplay data.

## Undead summon window

1.29.2 keeps the Acolyte at its work for exactly 1.0 s after the structure is created; then its order reads 0 (`joins2.j`, `site-cancel.j`, [#3273](https://github.com/saschb2b/open-work-work/issues/3273)). Ours held it for Warsmash's 2.267 s. Open Work Work stores the moment as `construction.worker_release_time` using the authoritative simulation clock (`level.time` / `G_Time()`). The building starts autonomous progress immediately; releasing the Acolyte does not alter the construction clock.

The value (`WC3_UNDEAD_BUILD_WORK_MS`) is a constant of the engine; no data row holds it.

## Ancient classification

Night Elf Wisp consumption is selected from the spawned building's object data. Open Work Work checks the comma-separated `UnitBalance.type` classification first and falls back to `UnitData.unitClassification`; the `ancient` token enables `construction.consumes_worker`.

Do not infer Ancient status from rawcodes or model names.

## Repair boundary

Only `CONSTRUCTION_HUMAN` may use Human Repair as a construction clock. Standard Repair and Human `Arep` must reject active Orc, Undead, Night Elf, and Naga construction so Repair cannot accidentally become a second progress source.

Completed buildings continue through the ordinary Repair behavior documented in [Repair orders](building-construction/repair-orders.md).

## Save/load

The construction strategy, release time, worker-state flags, Food-consumption flag, and worker `spawn_time` live in the raw `edict_t` snapshot. `construction.worker`, like `construction.primary_builder`, is an edict pointer and therefore has an explicit `F_EDICT` fixup in `g_save.c`.

Save format version 20 introduced the construction-worker reference. Version 21 adds racial gold-mine overlay/Acolyte references and their timing/slot state. Older layouts are rejected rather than interpreting a shifted `edict_t` or an un-fixed raw pointer.

## Race-specific gold mining

The ordinary `Agld` mine remains the finite resource owner for every race. Human/Orc workers use the established hidden-inside,
carry, return, and deposit state machine. A mine with one or more conventional workers inside also carries the `work` animation
property, removed when occupancy returns to zero.

Haunted and Entangled mines instead use the `mineOverlay_t` component's `parent` (`G_GetMineOverlay`) plus the parent's spawn generation. The overlay hides/pauses the
ordinary mine while it exists, but never copies its `resources`; death or `RemoveUnit` restores the parent. Normal `isBuildOn`
construction binds an Undead overlay to the exact mine found by authoritative placement. `Aent` creates the authored Night Elf
resulting UnitID at the target mine and starts the autonomous Night Elf construction clock without attaching a Wisp.
There is a stock RoC data omission here: `War3.mpq` has the `egol` unit in
`Units\\UnitData.slk`, but its `Aent` row leaves `UnitID1` empty. With the default
`COMPAT_WORKAROUNDS=1` build, an empty RoC `Aent.UnitID1` resolves to `egol` so
RoC-only installations can Entangle mines without loading TFT data. An authored
UnitID always takes precedence. TFT does not receive this fallback: if its
`Aent.UnitID1` is missing, Entangle remains unavailable and reports the existing
missing-unit-data error. Set `COMPAT_WORKAROUNDS=0` to disable this fallback;
the empty RoC field then follows the same unavailable path. See
[Build Profiles](../../build-and-renderer-platforms.md#build-profiles) for the
flag contract.

When a map script removes a neutral mine before creating a Haunted Mine, `RemoveUnit` defers freeing that edict until the current
tick ends. Preplaced overlay binding skips deferred mines and creates a live parent at the same location, preserving the replacement's
gold and allowing Haunted Mine death to restore a working ordinary mine.

Undead Acolytes use `Aaha` rather than conventional Harvest. `Abgm` DataC and DataD define the number and radius of fixed ring slots.
An Acolyte walks into ability range, selects the nearest free slot, snaps to its deterministic ring point, remains visible in
`stand work`, and owns `{mine, mine_spawn_time, slot}` until retasked, killed, removed, or the mine disappears. `Abgm` DataA/DataB
drive direct gold income from the parent. The current Warsmash source uses integer `maxMiners / activeMiners` when stretching the
interval; Open Work Work intentionally preserves that integer behavior rather than substituting fractional scaling.
The stock `autoharvestgold` immediate order also starts this `Aaha` behavior by selecting the nearest valid Haunted Mine owned by
the Acolyte. Undead campaign setup uses that targetless order after `BlightGoldMineForPlayer` creates the Haunted Mine; the same
order remains supported for `Ahar` workers and Entangled Mine Wisps. The worker looks 2000 around it and then reads
`harvest` at the mine ([measured](bare-orders.md)).

Night Elf Entangled Mines reuse the existing `Aenc` cargo contract. Mining Wisps are hidden/paused cargo occupants, and the mine uses
first-through-fifth secondary animation tags for occupancy. `Aegm` DataA/DataB advance a persistent round-robin slot index before
each occupancy test; occupied turns pay from the parent's finite gold pool and empty turns do not. Parent depletion kills the
Entangled overlay, whose normal death path ejects cargo and restores the original mine. Loading is rejected until Entangled
construction completes, but a Wisp rallied or Smart-ordered to the incomplete overlay retains a stand-pose boarding behavior and
retries the same cargo load as soon as construction completes. `CAbilityEntangledGoldMine` advances income through the ordinary
`A_UPDATE` scheduler. The Tree's `CAbilityEntangle` handles death and removal, retiring the overlay immediately rather than waiting
for corpse decay. The movement regressions cover the real income scheduler, incomplete-mine Wisp wait/retry, and Tree-death
restoration.

1.29.2's Wisps wait the same way: the order at the unfinished mine is taken, each stops as soon as it is in reach, and all
of them are in it 0.1 to 0.2 s after it is done (`tools/parity/probes/wisp-mine-wait.j`). Ours can lose its place in a
crowd: the finished mine's footprint puts a Wisp within 16 of the core at a corner 360 off (`G_TeleportBuildingOccupants`).
It walks in again from there. Until #2139 it kept the waiting move, which has no movement record, and the game crashed.
Left open: a Wisp without an order at (0, -140) from the mine's centre stays there in 1.29.2, and ours is put at (16, -176).

`IssuePointOrder` refuses Move while a hidden Wisp is harvesting inside its Entangled Mine (#2488).
The script still reads Harvest and receives no point-order event. Release restores normal Move handling.

`Aent` has two distinct initiation paths. Normal `entangle`/`autoentangle` create the authored overlay and enter autonomous Night Elf
construction. `entangleinstant`/`autoentangleinstant` bind the same overlay immediately without starting the construction clock
and spawn it without Birth (`SP_SpawnAtLocationNoBirth`): `egol`'s Birth is 60 s of the plain Gold Mine growing its roots, so the
start's mine looked unentangled for its first minute when the instant path played it; this
is the path used by Blizzard's standard Night Elf melee-start script after it creates the Tree of Life near the starting Gold Mine.
That script places the tree 650 units from the mine toward the start, clamped to 3.5 cells around the mine, and relies
on `CreateUnitAtLoc` leaving it there: a rooted Ancient is a structure, which the free-spot search of CreateUnit does
not move ([unit spawn](unit-spawn-lifecycle.md)), although its UnitData row authors `foot` for the uprooted walk.
`wc3_melee_entangle_start.*` (`t_melee_entangle_start.c`) runs those steps on blocked ground and checks the
Entangled Gold Mine and a Wisp boarding it.
The script-owned mine search and starting-unit placement remain outside the C game module. Explicit target orders are routed through
the unit's authored target-order dispatcher rather than being special-cased in JASS or melee setup.

Entangle range is measured against the Gold Mine's authored pathing footprint where available. The caster's collision radius plus the
authored `Aent` range must reach that footprint; non-footprint targets fall back to the ordinary sum-of-collision-radii unit-range
calculation. This is required for stock-style `Aent` ranges that are much smaller than the centre-to-centre distance between the two
large buildings. After an uprooted Ancient finishes Root, the Root lifecycle performs one deterministic nearby-mine acquisition and
starts ordinary non-instant Entangle through the same target validation/execution owner. Initial melee creation does not use this
auto-root path because Blizzard's melee script explicitly issues `entangleinstant`.

The mine overlay `parent` and Acolyte `mine` component fields are persistent edict references with `F_EDICT` fixups. Save format 21 adds those fields
and the associated scalar timing/index/slot state.

Haunted Mine ring `EffectArt` follows the same deterministic slot positions/facing as Warsmash and is removed with the overlay; Acolyte wrong-target, wrong-owner, and full-ring failures use Warcraft `CommandStrings` error keys. Entangle uses `Targetgoldmine`, retains the casting Tree's persistent caster art, and hides/marks Aent permanent only for the live overlay lifetime. Wisp lumber remains separate from Entangled gold cargo and now uses persistent direct DataA income, one-Wisp-per-tree reservation, TargetArt at DataC height, and authored looped harvest audio.

The RoC fallback regression checks edition-dependent overlay type resolution. The
synthetic test archive does not include the `egol` unit metadata needed to exercise
a full RoC overlay spawn; the existing live Entangle spawn regression covers the
authored-unit path used by TFT.

## Moon Well replenish

The manual `Ambt` replenish cast follows Warsmash's `CAbilityMoonWell` ordering and data meanings:

- `DataB` is well-mana spent per target hit point restored;
- `DataA` is well-mana spent per target mana point restored;
- one cast restores missing life first, then spends the remaining Moon Well mana on missing target mana.

The fields are ratios, not per-cast caps. A full-health friendly target with missing mana is therefore still a valid replenish target. **The autocast serves the farthest unit in reach that needs it** (#1794): 1.29.2's well of 100 mana spent itself on the farther of a wounded Footman and a manaless Banshee in every layout of `tools/parity/probes/moon-well-target.j` (Footman 316 / Banshee 208, 325 / 188, 409 / 144: the Footman; 232 / 270: the Banshee); Warsmash's nearest-valid rule served the nearer one. A unit's collision counts toward the reach ([area spell reach](area-spell-reach.md)): the Footman at 409 from Area 400 was served. A Banshee at 200 mana was served by neither engine (layout w4). The autocast honors `DataC` and the authored `Area` acquisition radius; stock ROC and TFT `Ambt` have `Area=400` and `Rng=99999`, so cast range must not substitute when Area is zero. `DataE` gates the well's natural mana regeneration to night, and construction suppresses that natural regeneration until the construction completion tick. External mana regeneration bonuses and auras retain their ordinary behavior. Persistent water `EffectArt` height follows `DataD * current_mana_fraction`. The autocast is on from the moment the well exists, although `UnitAbilities.slk` leaves its `auto` cell blank ([On without an `auto` cell](autocast.md#on-without-an-auto-cell)); the player can switch it off to save the well's mana.

## The root order

`root` (852165) is a point order of an uprooted Ancient, for a script as for the player's click (#3210). Open Work Work
refused it to scripts, and a click raised no issued order event and was no current order. Measured in 1.29.2 with
`tools/parity/probes/input-root-order.j` (19 cases on the map `shadow-strength.py --plain` writes):

- `IssuePointOrder(ancient, "root", x, y)` raises the issued point order event with the point as given, not the place
  on the grid. A player's click raises it with the place on the grid.
- The native returns false although the order is taken. So does `IssuePointOrderById`.
- The order stays current on the way and while the Ancient roots (`Dur1`, 2.5 s), then reads 0. A second `root` on the way
  sends it elsewhere.
- A place it cannot root on (a Farm stands there) raises the event too. The Ancient stops, the order reads 0 and the owner
  is told "Unable to root there." The same happens where the place got blocked on the way.
- An own unit on the place is no obstacle and [leaves at once](building-construction/site-clearing.md). An enemy's is one.
- A rooted Ancient refuses `root` without an event. So does any Ancient given `root` at a unit or without a target, and
  an uprooted one given `unroot`.

`ancient_root_order` (`s_utility_abilities.c`) answers Root's `A_POINT_ORDER`; the click gives the same order. One
difference is left: a rooted Ancient ends at 256 to 260 degrees in 1.29.2 and at 250 here, and a created one turns from
270 to 250 by itself there.

## Undead defensive tower upgrades

Ziggurat -> Spirit Tower/Nerubian Tower does not require a dedicated race-specific morph path. The shared `UnitProfile.Upgrade` / `uupt` building-upgrade lifecycle preserves the existing edict, source Food Made contribution during progress, owner/position/health ratio, and then binds the completed target's authored unit/weapon data. See [In-place structure upgrades](building-construction/structure-upgrades.md).

The ordinary Attack ability now enforces Attack 1's authored target mask for unit targets as well as destructables, allows enemy structures to participate in acquisition when the weapon permits them, and prevents `AI_IMMOBILE` defensive buildings from automatically locking onto targets outside actual weapon range that they cannot chase. See [Attack Damage](attack-damage.md).

This does **not** complete the Undead tower contract by itself: Ziggurat/Spirit Tower terrain Blight now rides on the shared dynamic-Blight field, but retail verification remains separate.

## Remaining race-specific gaps

Dynamic Blight simulation is now implemented through a WC3-owned mutable field seeded from the shared WPM pathing flags: map-authored WPM Blight initializes it, `Abli` expands/removes it from authored data, the five JASS Blight natives share it, `requirePlace=blighted` reports `Offblight`, `uhrt=blight` reads it, and save format 32 persists it. Client terrain rendering/preview synchronization and one-way Blighted-tree presentation are also implemented through the generic terrain-mask, image, and vertex-colour channels. See [Blight](blight.md); retail visual verification remains separate.

Undead corpse mechanics now share authored raisability and lifetime state: `deathType` controls raise/decay eligibility, ordinary corpses use map `DecayTime` then `BoneDecayTime`, decaying structures use `StructureDecayTime`, and active consumers can reserve a corpse without its timer expiring underneath them. `Acan` Cannibalize keeps its corpse until channel end, heals continuously from DataA and stops at full life; `Arai`/`ACrd`/`AIrd` Raise Dead consume a valid corpse into the two authored DataA×DataC / DataB×DataD summon groups with timed life and authored buff/effect identity, and `Raiu`/UnitID drives the stock 25-unit-type oldest-first summon cap. Both use `Cantfindcorpse`. Corpse presentation now stretches `Decay Flesh`, `Decay Bone`, and Hero `Dissipate` over the matching gameplay timers with same-family animation fallback. `Agyd` Graveyards keep DataA corpses of their authored `UnitID` on a circle of DataC/Gyd3, one more every `Cool`, and none of them decays while the building stands. Meat Wagon `Sch2`/`Amtc` cargo stores real corpse edicts; corpse consumers treat stored remains at the Wagon's current position, and unloading a bone-phase corpse restarts map `BoneDecayTime`. `Amel` Get Corpse supports the shared autocast scheduler over authored acquisition range and target data. Generic `WPN_ARTILLERY` attacks use ranged projectile launch, the unit's authored minimum range, authored three-band splash damage, Warsmash-style point locking at the damage point, and explicit Attack Ground; Disease Cloud remains separate work. See [Corpse Lifecycle, Cannibalize, and Raise Dead](corpse-mechanics.md) and [Attack Damage](attack-damage.md).

Undead worker conversion/destruction mechanics are also implemented at the broad-race level: `Auns` now channels authored `DataB` demolition damage, grants temporary `Buns` spell immunity, and returns the `DataA` resource pool progressively only for HP removed by Unsummon; `Asac`/`Alam` send an Acolyte into a Sacrificial Pit, which trains the fixed Shade in the Shade's authored build time while the Acolyte is hidden and keeps its food slot. See [Unsummon](unsummon.md) and [Undead Sacrifice](sacrifice.md). Remaining work in these two mechanics is presentation/command-error polish plus upgraded-building accumulated-cost parity for Unsummon.

Stable rooted and uprooted attack slots follow each root ability's authored `AbilityData` `DataA`/`DataB` masks: `Aro2` (Ancient Protector) permits a rooted attack, while `Aro1` and `Aroo` do not. The server resolves that mask from the authored root ability even before the per-unit root state is initialized, using the current structure/mobile state to select rooted versus uprooted data. Attack slots remain disabled during the actual root/unroot morph.

## Verification

After building, focused automated coverage should include:

```sh
make test-wc3-engine WC3_PATTERN='wc3_ancient_root.*'
make test-wc3-engine WC3_PATTERN='wc3_root_order.*'
make test-wc3-engine WC3_PATTERN='wc3_site_clear.*'
make test-wc3-engine WC3_PATTERN='wc3_building.*'
make test-wc3-engine WC3_PATTERN='wc3_combat.*acquisition*'
make test-wc3-engine WC3_PATTERN='wc3_save.*construction*'
make test-wc3-engine WC3_PATTERN='wc3_movement.*mine*'
make test-wc3-engine WC3_PATTERN='wc3_save.racial_gold_mine*'
make test-wc3-engine WC3_PATTERN='wc3_spell.moon_well_*'
make test-wc3-engine WC3_PATTERN='wc3_pathfinding.blight_*'
make test
```

Runtime checks should cover at least:

1. Orc Peon disappears into a newly placed structure, cannot be selected/ordered/collided with while inside, and reappears when construction completes.
2. Cancelling, destroying, or removing unfinished Orc construction immediately releases the Peon.
3. Undead Acolyte begins a visible summon/work animation, becomes available after the summon window, and the building continues without it.
4. A Night Elf Wisp is committed inside ordinary construction and returns on completion.
5. A Wisp constructing an Ancient stops contributing Food Used while inside and is consumed on completion.
6. Cancelling/destroying an unfinished Ancient returns the Wisp and restores its Food Used.
7. Human construction still pauses when its primary builder stops and still supports Power Build; Repair does not accelerate autonomous race construction.
8. Save/load during each worker-owned construction state preserves the correct worker relationship and release/consumption behavior.
9. Moon Well replenish heals before restoring mana; autocast honors DataC and serves the farthest unit in reach (#1794), natural well regeneration is night-gated by DataE, and water height tracks remaining mana.
10. Wisp lumber remains attached to one reserved tree, credits periodic direct lumber, retargets when its tree is unavailable, and retires TargetArt plus looped harvest sound when harvesting stops.
11. Haunted construction hides the original mine; Acolytes occupy distinct visible ring slots, scale direct income, and free slots when retasked.
12. Entangled Mine Wisps board through cargo, including waiting at an incomplete mine and automatically boarding after completion; income follows occupied round-robin slots and [the mine's own gold](haunted-and-entangled-mine-income.md#its-own-gold), whose end sends the Wisps out and takes the covered mine along, and the casting Tree's Entangle command remains hidden/permanent only for that overlay lifetime.
13. `entangleinstant` creates a completed overlay for melee initialization, ordinary Entangle remains under construction, footprint-aware range accepts an adjacent large Gold Mine, and Root completion auto-entangles an eligible nearby mine once.
14. Save/load during Haunted/Entangled mining preserves parent references, Entangle caster identity, income timing/index state, and Acolyte slot ownership.
