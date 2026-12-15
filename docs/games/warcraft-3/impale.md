# Impale — travelling wave, stun, airborne lift and effect presentation, targeting and lifecycle (patches 1–4)

Impale (`AUim`) and the independently authored creep ability (`ACmp`) run through
`CAbilityImpale` in `skills/s_impale.c`. Patch 1 replaced the old instantaneous
line-wide hit scan. Patch 2 adds the stun and airborne lift lifecycles. Patch 3 adds caster,
travelling miss, and BUim hit-model presentation. Patch 4 adds DataE/DataF
interruptibility and airborne vulnerability plus the unit-spell target lock.
Retail-accurate spike spacing and lift motion remain future work.

## Game-data contract

- `DataA` gives wave travel distance; `DataB` gives the total travel time;
  `DataC` gives the damage of each successful hit, which lands when the victim
  falls back down, `DataD` after the spikes reach it (#1811). It waits in the
  victim's `impaleLift_t` (`damage`, `source`, `source_spawn_time`) and
  `S_ImpaleLiftUpdate` deals it as the lift ends; a second wave in mid-air adds
  its damage to the one still falling. Without air time (a custom `DataD` 0, or
  no lift record) the damage lands on contact. 1.29.2 (`hero-effects-undead.j`,
  round "Impale", level 1): contact at EFFECT (0.41 s), `BUim` first polled at 0.60 s,
  damage at 1.41 s, and `BUim` first polled off at 3.6 s on a Footman (Dur 2) and 2.6 s
  on an Archmage (HeroDur 1).
- Stock `AUim` retains the Crypt Lord on the stun (#1788). Natural expiry sends
  a zero after removing the status. The removal hook schedules a second zero
  20 ms later on the [hit clock](ability-procedures.md). A hidden `ImpE` marker uses
  the saved Impale thinker with owner and victim serials. Removing either participant
  invalidates the follow-up. Neither callback removes a newly applied stun.
  Run `python3 tools/oww.py parity tools/parity/probes/impale-expiry.j --record`.
  Each line groups one victim's caster events in order, with time, damage and
  `BUim` level per event. At all three ranks both zeros read level 0. No zero
  accompanies contact or landing.
- `Area` supplies the full width. Stock `AUim` uses circular impact samples with
  half that width plus the target collision radius. Other travel rows still use
  the half-width on either side of the swept line, extended by target collision radius.
- `targs` is evaluated by the shared `S_SpellAllowsAreaTarget` filter,
  in addition to the enemy/alive checks. A cast does not require visibility
  of every unit subsequently struck by its travelling area effect.
- `BuffID` (`BUim` if missing) establishes a timed stun when each target is
  struck, lasting `DataD` plus `Dur` (or `HeroDur`) from the hit, as in 1.29.2. `BUim` contributes `WC3_STATUS_STATE_STUNNED`;
  the state is evaluated by the shared movement eligibility check, AI and spell execution independently
  of the unit's currently playing animation.
- `DataD` determines the separate air-time duration for ground and hero units.
  Landing does not end stun, and a shorter custom stun does not prematurely
  end the airborne presentation.
- `DataE` (Uninterruptible, introduced in 1.32.6) determines whether the end
  of the caster's channel (a stop, a move, a stun) cancels the pending wave;
  legacy data without this column is interruptible. It does **not** change the
  ordinary cast-point or unit animation scheduler.
- `DataF` (Airborne Units Vulnerable, introduced in 1.32.6) controls physical
  attack admission and damage while a victim is airborne. Legacy rows without
  the column prevent both. New unit-targeted spells remain blocked in either
  mode until the victim lands; area effects may still damage a vulnerable
  airborne unit. The editor's source fields are read by the same `AB_Data`
  ROC/TFT resolver used for other authored data, including custom aliases.

## Simulation ownership and timing

The non-rendered wave thinker has one `impaleWave_t` optional component
(`COMPONENT_IMPALE_WAVE`). It snapshots cast origin, direction, damage, width,
travel parameters, ability/rank and the caster's spawn identity. Its previous
travel distance is saved so skipped simulation frames cannot cause missed hits.
Distance travelled is `DataA * clamp(elapsed / DataB, 0, 1)`. For stock `AUim`
(`DataA` 600, `DataB` 0.3, `Area` 250), the first circle is 125 units ahead at
EFFECT. The sample advances 120 units every 0.06 s, including the last sample at
0.30 s. Those centers fit the isolated retail controls: x275 contacts at EFFECT
and x282 at the next sample. For x250, a Footman at y65 contacts at EFFECT and
one at y100 at the next sample. The server visits every sample crossed since
the previous simulation frame, so later impacts resolve on 0.1 s frame boundaries.
Other travel rows resolve the finite swept interval between the previous and
current distances. Both paths process targets by projected distance and stable
edict index for exact ties. `t_impale_contact.c` checks lift, landing and expiry
alongside the first footprint and subsequent samples.

An invisible `ImpH` identity edict tracks each hit with the wave pointer,
wave incarnation timestamp, victim pointer and victim incarnation timestamp.
Markers are retired when their wave finishes, its caster dies or its original
caster slot is recycled. Multiple waves can hit the same target independently; one wave cannot hit it again on later
simulation frames.

**Impale is a channel** (`AB_SPELL | AB_CHANNEL`, `AUim` and `ACmp`). The wave is the caster's channel thinker
(`S_SpellChannelThinker`). It holds the caster until `DataB` (Wave Time) + 0.09 s after EFFECT (`IMPALE_TAIL_MS`),
when FINISH and ENDCAST fire. That is 0.39 s for stock `AUim`, whatever the caster's `castbsw`. A stop, a move or a
stun ends the channel at once (ENDCAST, no FINISH), and a legacy (`DataE` 0) wave ends with it. A `DataE` 1 wave keeps
travelling.

Measured in 1.29.2 (issue #1387, `build/retail/cl_*.j`): a Crypt Lord at level 10 impaled toward a target.

| Case | EFFECT | ENDCAST |
|---|---|---|
| Stock (Wave Time 0.3) | 0.41 | 0.80 |
| `-obj AUim.Uim2:1=1` | 0.41 | 1.50 |
| `-obj AUim.Uim2:1=2` | 0.41 | 2.50 |
| `Ucrl.ucbs` 0.1 or 2, or `Uim1` 1200 | 0.41 | 0.80 |
| `Ucrl.ucpt=0.8` | 0.80 | 1.20 |
| `stop` 0.19 s after EFFECT (Wave Time 1) | 0.41 | 0.60, no FINISH; a sheep 183 away took no damage |

Unstopped, the sheep took Impale's damage at 1.81 s, after its air time. Before the fix, the engine held the caster
for its `castbsw` (1.1 s for the Crypt Lord) and let the wave run on after a stop. Pitfalls:

- A paused target took no Impale damage in retail. Use an unpaused neutral (a sheep) to see the wave land.
- Logging `GetUnitCurrentOrder` from a 0.01 s timer kept the retail probe from writing its result. Log the order in
  the event handlers instead.
- The issue's "Carrion Scarabs EFFECT 0.3, ENDCAST 0.7" was the heroprobe's slot-3 Impale in round 11. The
  `carrionscarabs` order was refused in every slot, in retail and natively.

Tests: `wc3_impale_channel.*` and `wc3_spell.impale*`.

The wave remains authoritative if its visual assets are missing. It does not
use a projectile model and is independent of camera, frame rate and animation
completion. The victim's `BUim` status owns stun while `COMPONENT_IMPALE_LIFT` (ID 32)
owns airborne presentation. Unlike ordinary Cyclone, Impale does **not**
reclassify the victim as `TARG_AIR`. During its `DataD` interval, the
`impaleLift_t.vulnerable` snapshot from `DataF` determines whether the common
weapon acquisition and `T_DamageInternal` paths can affect it. Regardless of
that flag, the shared unit-targeted spell gate blocks **new** targeted casts
until the airborne phase ends. It never changes actual unit spell immunity,
attack category, ownership, or permanently applied invulnerability flags.
Reapplying a lift while airborne preserves its height offset and selects the
new hit's DataF policy for the remainder of the new lift.

The lifted position is `terrain/support + FlyHeight + S_ImpaleLiftOffset`.
This is important: flight, Raven Form, Ensnare and other lift owners continue
using their existing `FlyHeight` value; Impale never snapshots and restores
that mutable value. The temporary offset is computed from saved simulation
deadlines (`start_ms`, `end_ms`), peak and previous offset. A second Impale
restarts the curve from the current offset without a snap to ground.
`G_RunEntity` updates the lift even when `monster_think` skips movement while
stunned. A unit's death immediately retires the lift. Landing never wipes
any remaining BUim or independent stun status.

**Lift visual caveat:** The sinusoidal curve and 120-unit peak are isolated,
non-authoritative presentation approximations. `DataD` is authoritative for
its duration; the available asset report does not establish retail peak,
trajectory or any precise spike animation keys.

## Authored models and the wave's presentation

The local asset audit identifies `ImpaleCaster.mdx` as a non-looping 1.4s
Birth model, `ImpaleMissTarget.mdx` as the ability's SpecialArt (1.4s Birth),
and `ImpaleHitTarget.mdx` as `BUim`'s TargetArt (about 1.367s Birth).
`ImpaleTarget.mdx` was not present in the inspected archives. No asset was
fabricated to replace it. `ImpaleTargetDust.mdx` has an SPNxCLID event and
resolves its child via the existing MDX spawn-event system.

- A successful `AUim`/`ACmp` cast spawns `CasterArt` from the **concrete**
  ability row as a temporary model linked to the caster. The cast and its
  damage wave do not depend on animation completion or successful loading.
- After every simulated sweep, a sample grid along the authored direction
  spawns the concrete ability's temporary `SpecialArt` at otherwise-empty
  ground positions. Existing authoritative hit markers (which snapshot the impact position)
  replace a nearby miss sample with a hit effect. The 64 world-unit visual sampling spacing
  is a *provisional presentation choice*; it is not proven by asset tracks or
  retail motion. Samples are recovered from serialized previous wave distance,
  avoiding a second persistent visual clock and duplicate spikes after load.
  A 32-sample-per-tick cap limits presentation entity pressure on malformed or
  extremely large custom ability waves.
- On each recorded hit, `BUim` or the authored `BuffID` supplies the
  one-shot `TargetArt`. The model is anchored to the ground at the impact
  coordinate rather than attached to the victim, which rises independently.
  A lethal hit may still play its model, and a failed visual allocation never
  suppresses the hit, status or lift.
- MDX event identifiers `AUIH` (ImpaleLand), `AUIT` (ImpaleHit) and `AUIM`
  (Impale) are resolved by the existing renderer/model sound-event path.
  Do not call the same sounds explicitly from the spell simulation. The
  event timestamps and exact model/texture track transforms were not
  established by the available asset audit.
- The temporary `Birth` model system owns visual end-of-life. The gameplay
  thinker does not retain effect pointers or force-end models when the wave
  finishes. In particular the 1.4-second effect lifetime is independent of
  the roughly 0.3-second stock wave travel time.

The low-confidence visual questions remain the real spike spacing, sequence
selection on the Crypt Lord himself, exact ground spike placement and the
missing `ImpaleTarget.mdx` asset. The hit/miss art choices, authored identities
and sound event identifiers are supported by the inspected data. Test
fixtures use generated `TestUI/Models` assets rather than a developer's
Warcraft MPQ files.

Status-slot exhaustion prevents creating BUim, but the physical hit and
independent lift still occur. A custom zero-duration stun similarly does not
prevent an authored nonzero `DataD` lift. Neither situation corrupts another
status owner.

## Persistence and regression coverage

`G_COMPONENTS`, the save component schema and the C callback roster include
the wave (save version 129) and the independent victim lift component
(save version **130**). Old saves are rejected, as the repository requires. `tests/t_impale.c` uses synthetic data for both `AUim` and `ACmp`,
with a deliberately nonstock 73/37 damage split, several sweep deadlines,
wrong-relationship/wrong-type units, and stale caster ownership.
The save round-trip regressions in `tests/t_game.c` verify wave callback and
hit-marker identity, plus victim lift deadlines, height continuity and
remaining stun after loading. The additional production-path cases in
`tests/t_impale.c` exercise launch, stun, landing, existing FlyHeight, overlapping
independent stun, repeated wave impact and victim death. Patch 3 checks the
cast/hit/miss model identities, sweep progression, ground attachment,
and `ACmp` art selection. No new save contract or callback was introduced
by patch 3 because the wave's previous distance already persists.

Build and execution of tests are intentionally delegated to the user.

## Patch 4 targetability and compatibility coverage

Blizzard's [Warcraft III 1.32.6 notes](https://news.blizzard.com/en-gb/article/23445051/warcraft-iii-reforged-patch-notes-version-1-32-6)
explicitly introduce *Uninterruptible* and *Airborne Units Vulnerable*. Unlike
Cyclone, Impale's airborne phase must not permanently reclassify units. The
common attack-order target check and damage recipient gate enforce DataF;
unit-targeted spell casts reject victims still in the air, even if DataF=1.
The regular area target filter may include airborne victims only when DataF=1.

Tests exercise a legacy row without DataE/F, a modern row with both fields,
a moving caster, a saved airborne victim and the same target immediately after
landing. **Known limitations:** exact retail overlap semantics for two distinct
Impales and whether other spell effects can bypass the airborne target lock
still require retail traces. Whether a 1.32.6+ `DataE` 1 Impale still holds its
caster as a channel is unmeasured (1.29.2 has no such column).
