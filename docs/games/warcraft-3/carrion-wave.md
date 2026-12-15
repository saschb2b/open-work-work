# Travelling Carrion Swarm and Crushing Wave

`games/warcraft-3/game/skills/s_area_spell.c` owns the travelling wave
shared by Carrion Swarm (`AUcs`/`ACca`) and Crushing Wave (`ACcv`/`ACc2`/`ACc3`).
Shockwave (`AOsh`) rides the same record with a sweep of its own ([Shockwave](shockwave.md)).

## Authoritative gameplay

- The clicked point determines direction only. Ability `DataC` determines the
  travelled distance, `Area` the initial half-width, `DataD` the final
  half-width, `DataA` damage per eligible target, and `DataB` the total damage
  cap (zero means uncapped).
- The wave keeps `carrionWave_t` state on an ordinary fixed-target projectile
  edict with a registered `carrion_wave_think` save callback. Each game tick,
  projectile physics moves it; `carrion_wave_think` then resolves the finite
  swept interval from `previous_position` to its current position. The initial
  and final widths are interpolated by distance travelled, not frame count.
- Who is eligible is the row's target list and the enemy side, nothing more: AUcs `ground,air` takes mechanical
  units, as 1.29.2's level 1 to 3 waves hit a Siege Engine for 75 / 125 / 200 like a Footman
  (`hero-effects-undead.j`, round "Carrion Swarm", #1809). Every mechanical unit used to be dropped on top of
  the list. Test: `t_carrion_swarm_mechanical.c`.
- Stock Dreadlord Carrion Swarm (`AUcs`) sweeps a circle whose centre leads the projectile by `Area`. Its radius
  grows from `Area` to `DataD`, and each target contributes its collision radius. The first circle resolves at
  SPELL_EFFECT. A 31-collision Footman at x=230 is hit at cast time, while the Archmage and Siege Engine at x=200
  and y=130/−150 are hit on the next tick. The circle can reach a target beyond the projectile's `DataC` endpoint,
  as the x=1200 control showed. The creep and Crushing Wave rows keep their finite swept corridors.
- The Dreadlord's `BUcs` is on victims before their damage callbacks, despite its editor label “Carrion Swarm
  (Caster)”. It remains while they overlap the wave and lingers for about 0.13 s after the last contact. The caster
  and targets behind the cast origin do not get the marker.
- The wave resolves contacts in increasing projected travel distance. The launch circle is one contact.
  At equal distances the Dreadlord's wave follows the cell order below. Other waves retain edict-index
  order for ties. Targets already
  hit are remembered by saveable `CWht` identity markers and cannot be hit
  again by later segments of the same wave.
- For performance, the collision pass snapshots the edict count, reconstructs
  the wave's prior hit ledger in one pass, gathers candidates with stable entity
  identity and projected travel distance, then sorts once before resolving
  impacts. Candidates are revalidated before damage because earlier impacts can
  move, remove, or otherwise invalidate later candidates. Allocation failure
  falls back to the deterministic nearest-first scan so a spell still delivers
  damage. This keeps the normal path linearithmic in the number of candidates
  instead of repeatedly rescanning every edict for each impact.
- The server never requires missile art to deal damage. `MissileArt` may be
  missing, empty, or fail model registration; the wave then travels
  invisibly. A missing, zero, negative or nonfinite `Missilespeed` uses a
  1100-units/second fallback to keep the simulation moving. The art and
  presentation state do not determine hit eligibility. Do not substitute
  a synchronous blast when data is missing.
- The caster's spawn identity and wave identity protect recycled entity
  slots; the parent wave and its hit markers retain the existing save/load
  components and `F_CFUNCTION` callback registration. No network or save
  schema change is required for this correction.

## Regression coverage

`games/warcraft-3/game/tests/t_spell.c` drives point-cast and `G_RunEntities`
from the production path:

- `carrion_swarm_travels_authored_distance_and_hits_once_with_expanding_width`:
  first-tick future targets, behind-caster targets, beyond-distance targets,
  widening area and once-only hits.
- `crushing_wave_without_missile_art_or_speed_still_damages`: empty art and
  zero speed still advance an invisible wave and deal the authored damage.
- `carrion_swarm_spends_authored_maximum_damage_in_travel_order`: three targets
  allocated in reverse spatial order are encountered in one tick, receiving
  the capped 50/50/20 damage amounts in spatial order.

`t_swarm_order.c` checks the damage trigger order and cap at equal contacts (#2478).
Run `python3 tools/oww.py parity tools/parity/probes/swarm-order.j --record --timeout 100` for the
three-rank callback comparison. Target numbers 1 through 4 are the Footman, Archmage, Siege Engine
and Gryphon. To reproduce on
Lost Temple, face east from (−3700, −2880) and place the four units from `t_carrion_swarm_contact.c`
relative to the caster. Pause the targets and set their coordinates after creation. Reversing creation
and trigger registration independently leaves the Siege Engine ahead of the Archmage. Mirroring their
Y coordinates reverses those callbacks. A northbound cast places both in one cell and the later creation
goes first.

The 1.29.2 probe moved eight Footmen in 32-unit steps across rows, then stepped by one unit around
four boundaries from −3072 to −2304. The first cell shared by the wave and unit bounds controls the
order. At a boundary plus 31 (Footman), 32 (Archmage) or 48 (Siege Engine), the unit moves to the
next row. The same check on X with two rows of Footmen gives Y first, then X, both increasing in
256-unit cells. Within a cell the newest creation goes first. These measurements cover stationary units.

Eight Footmen in the launch circle each take 50 from the 400 cap. With five Footmen consuming 375,
the next two share 25 equally before resistance. The Archmage takes 8.75 and the Siege Engine 12.5.
The Gryphon takes the remaining 3.75. `S_ApplySpellDamage` returns the mitigated amount passed to
`T_Damage` so this calculation keeps the fraction without applying resistance twice.
