# Beastmaster Stampede (`ANst` / `Arsp`)

## Data contract

The standard Beastmaster ultimate (`ANst`) and Rexxar campaign variant
(`Arsp`) share the `ANst` base code but must read **their own** AbilityData
rows and current rank. Both are point-targeted *channels*, not summons.

| Authored field | Consumer |
|---|---|
| `DataA` | Lizards emitted per second (stock: 2) |
| `DataB` | Collision radius (stock ANst rank 1: 55) |
| `DataC` | Damage per lizard (stock: 60; Arsp rank 1: 80, rank 2: 130) |
| `DataD` | Explosion damage radius (stock: 275) |
| `DataE` | Collision-to-explosion delay (stock: 0.2 s) |
| `Area` | A lizard starts `Area` behind the caster, within `Area` to either side of the cast line, and runs 2 x `Area` (stock: 1000) |
| `Range` | Maximum distance from caster to the selected point, which only gives the direction (stock: 300) |
| `Dur` | Length of emission, not lizard lifetime (stock: 30 s) |
| `MissileArt`, `Missilespeed` | `StampedeMissile.mdl`, 500 world units/sec |
| `SpecialArt` | `StampedeMissileDeath.mdl` on impact |
| `Effectsound`, `Effectsoundlooped` | `StampedeCast`, `StampedeLoop` |

`ANst` authoring has extra fallback rows beyond its exposed rank 1; `Arsp`
has two exposed ranks. Do not infer rank from a base-code-only lookup.

## Lifecycle

The shared casting pipeline charges mana, starts cooldown and owns the active
channel. `stampede_channel_think` emits lizards at the `DataA` cadence while
`S_SpellChannelActive()` remains true and the authored duration has not expired.
The spawn line is perpendicular to the direction from caster to selected point,
`Area` behind the caster and 2 x `Area` long; each lizard runs 2 x `Area`
forward, from `Area` behind the caster to `Area` ahead of it.
The per-channel deterministic PRNG seed is persisted in the channel thinker,
so save/load does not reshuffle emission or change the number of lizards.

Each lizard is a modelled, fixed-target server projectile with a captured
caster generation. The existing `g_phys.c` path owns its travel and looping
`Stand` animation. A per-frame segment sweep catches first contact with
eligible non-air enemy/neutral units and authored debris. On contact, the
projectile stops moving; after `DataE`, the blast damages all eligible units
whose collision reaches into `DataD` (`S_SpellInArea`) and debris inside it **once** and presents `SpecialArt`. A lizard that
reaches the end of its travel without contact disappears harmlessly.

Stopping, moving, stunning, silencing or killing the caster ends *future
emission* and the loop sound. Already-released lizards retain their snapshot
caster-generation identity and complete their flight if that entity still
exists; a recycled caster slot cannot receive damage attribution.

All state lives in existing saved edict/channel fields. The emitted lizard's
`prethink` sweep, delayed explosion `think`, and emitter `think` are listed
in `g_save.c`; no network payload or persistent component type is required.
Save version 123 reflects the new callback identities.

## Evidence and remaining retail comparisons

This implements the MPQ/SLK/function file contract reported in the November
2026 Stampede audit, and the independently described editor behaviour that
`Area` controls the spawn-line length **and** travel distance:
<https://github.com/Cokemonkey11/wc3-ability-doc/blob/main/sources/screwthetrees-wc3-editor-ability-insight-document/2023-11-14.md>.

**Not proven to be exact retail:** whether retail allows explosions on travel
expiry, how contact accounts for the unit's collision radius, and whether
released lizards survive every possible interruption.

## Measured in 1.29.2

`tools/parity/probes/stampede-rate.j` and `tools/parity/probes/stampede-reach.j`
(#1826), each run with
`python3 tools/parity/probes/hero-effects-run.py PROBE --retail --native --timeout 300`.
Four Beastmasters, Stampede level 1, each casting 250 ahead; enemy Footmen with
20000 life, disarmed, holding position.

- **Rate:** a lizard every 0.5 s (`DataA` 2) from the EFFECT at 0.50 s: blasts
  on a row of 27 Footmen across the line fell at fixed half-second phases.
- **Start:** `Area` behind the caster. The row at x 620 to 720 was first blasted
  at 3.78 s (0.5 + 1553 / 500 + `DataE` 0.2 = 3.81); a Footman 500 behind the
  caster was hit 5 times.
- **End:** `Area` ahead of the caster. A Footman at x 1000 was first blasted at
  4.55 s (0.5 + 1929 / 500 + 0.2 = 4.56); at x 1100, 1200, 1600 and 2000 never.
- **Width:** within `Area` of the cast line, uniform: 43 of the 60 lizards met
  the 1370-wide row (69 % for uniform over 2000); a Footman 850 to the side was
  hit 4 times, one 1100 to the side never.
- **One lizard, one blast:** every blast covered 11 to 13 Footmen of the row
  (`DataD` 275 plus their collision each side, as [area spells](area-spell-reach.md))
  and no unit took two hits at one moment.

Custom `war3map.w3a` Stampede and line-wave probes (#2778, 2026-12-17, packed with
`maptool` onto a new map and run on retail 1.29.2 with `oww retail`):

- **World Editor target tokens (`atar`):** World Editor writes `UI\UnitEditorData.txt`
  `[targetList]` primary names (`enemies`, `allies`) and supports 4-letter alternates
  (`enem`, `alli`, `grou`, `frie`, `play`, `neut`, `debr`, etc.). Retail hit enemy
  units and structures with `ground,structure,debris,enemies,neutral`, restricted
  `ground,enemies` to enemies (sparing allies, own units and Neutral Passive), hit
  allies (not own or enemy) with `ground,allies`, hit own + allies with `ground,friend`,
  hit enemies with `grou,enem`, and rejected every target for `none` (on both Stampede
  and Shockwave). Empty `atar` hit ground targets regardless of side while still sparing
  air; `air,ground,enemies,neutral` still spared air on Stampede (while Shockwave hit
  air when `air` was authored). Spell immunity was pierced even when `reqLevel = 1` or
  `hero = 0`.
- **Cast-rank snapshot:** multi-level Stampede (`levels = 2`, level 1 `structure,enemies`
  50 damage, level 2 `ground,enemies` 123 damage) retained level 2's target mask and
  damage for already-launched beasts after `UnitRemoveAbility` ran mid-flight.
- **Empty `Missileart` (`amat = ""`):** retail still spawned invisible colliding beasts
  that dealt full `DataC` damage.
- **`DataB` vs `DataD`:** `DataB = 0` still collided via the target's collision radius;
  `DataB = 250, DataD = 30` produced 0 hits at long approach (`Area = 400`) because the
  beast detonated 250 + target collision away, outside `DataD = 30`, while `DataB = 250,
  DataD = 275` hit 0.49 s earlier than `DataB = 55, DataD = 275`.
- **Shared wave/rocket spells:** custom Shockwave (`AOsh`), Carrion Swarm (`AUcs`),
  Breath of Fire (`ANbf`) and Cluster Rockets (`ANcs`) with World Editor's plural
  `enemies,neutral` (and Cluster Rockets with `allies`) all matched targets in retail
  1.29.2 and were previously rejected by literal `"enemy"`/`"ally"` substring matching
  in `S_SpellAllowsAreaTarget`.

Before #1826 the engine started lizards on the cast point's line within
`Area`/2 and ran them `Area`: all 60 met the row, the first at 1.3 s, and the
Footman 500 behind the caster was never hit. Compare those with stock Warcraft III before claiming
full visual/timing parity.

## Focused tests

- `wc3_spell.stampede_channel_emits_by_data_a_and_cleans_up_after_cancel`
  checks emission cadence, no generic periodic radial damage, and interruption.
- `wc3_spell.stampede_each_beast_explodes_once_at_its_saved_impact` checks
  Rexxar-specific damage and excludes air, allied and out-of-range units.
- `wc3_stampede_beast_path.beasts_run_from_area_behind_the_caster` checks each
  lizard's run against the measured start, end and width.
- `wc3_stampede_spell_immune.beast_blast_hits_a_spell_immune_enemy` checks that
  a blast hits a spell-immune enemy.
- `wc3_stampede_custom_targs.*` checks custom `w3a` Stampede, Shockwave, Carrion
  Swarm and Cluster Rockets with World Editor `enemies`/`allies`/4-letter alt/`none`
  target lists, empty `Missileart`, and mid-flight ability removal preserving cast rank.
- `wc3_save.stampede_collision_delay_and_explosion_resume_from_save` saves a
  pending `DataE` blast, restores callback identity and verifies exactly one hit.
- Manual: verify `ANst` / `Arsp` projectile visuals, blast, death, debris,
  looping sound interruption, and in-flight save/load on a retail map.
