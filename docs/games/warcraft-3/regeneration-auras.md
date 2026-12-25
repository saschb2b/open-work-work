# Regeneration Auras And Fountains

See [Aura Targets And Overlays](aura-targets-and-overlays.md) for RoC's shared
target-mask column and the static-scenery recipient boundary.

## Contract

Open Work Work implements the Warcraft III regeneration-aura base codes `Aoar`, `Aabr`, and
`Aarm` as passive, data-driven auras. Stock/custom aliases continue to resolve through
`AbilityData.code`, so aliases such as Fountain of Health `ACnr -> Aoar` and Fountain
of Mana `ANre -> Aarm` use their own authored level row while sharing the base runtime
handler.

A hero's aura and every `Aabr` follow the existing Open Work Work passive-aura model: the
recipient keeps no state, and a regeneration consumer queries live nearby sources on the
two-second refresh. A non-hero source's `Aoar` and `Aarm` (Fountain of Health and of Mana,
Healing Ward, a Farm given `Aoar`) instead apply on 1.29.2's [check grid](#check-grid) as
timed instances held by the recipient.

## Data Flow

```text
source unit ability alias
  -> AbilityData.code (`Aoar`, `Aabr`, or `Aarm`)
  -> alias level Area / targs / DataA / DataB
  -> live source scan in s_hero_passives.c
     hero sources and Aabr: strongest matching contribution for that base-code family
     other Aoar/Aarm: the check grid's instances (s_regen_grid.c), summed
  -> G_RunEntity regeneration in g_phys.c
```

`DataA` is the authored regeneration amount. `DataB != 0` selects maximum-resource
percentage mode, matching the Warsmash `MAXHPGEN` / `MAXMPGEN` template contract:

- `Aoar` / `Aabr`: `DataA * target.max_health` when `DataB` is true, otherwise flat HP/sec.
- `Aarm`: `DataA * target.max_mana` when `DataB` is true, otherwise flat mana/sec.

Two live sources of the same base-code family do not add; the strongest eligible value wins.
Grid instances add (below), and a family's value is the larger of its live strongest and its
instances' sum. `Aoar` and `Aabr` are distinct health-regeneration families and may both contribute.

## Check grid

Measured in 1.29.2 with `build/retail/foh1.j`-`foh7.j` (Footmen beside `nfoh`, `nmoo`, `ohwd`,
a Footman given `ACnr` and a Farm given `Aoar`, life logged every 0.05 s; #1579):

- A Witch Doctor's Healing Ward starts its 0.5 s grid at placement (#2172). With the caster already facing
  the target, `spell_cast_think` starts the cast point at the order's timer expiry. In `ward-phase.j`
  orders at 1.000, 1.025, 1.050 and 1.075 s produced EFFECT at 1.350, 1.375, 1.400 and 1.425 s in both
  engines. Previously the last three all landed at 1.450 s. In retail the first Footman read 100.462 life
  without Boar at 1.850 s, then 100.679 with Boar at 1.875 s. Each later cast shifted this by 25 ms.
  The ward's spawn time now records EFFECT before spawn hooks capture its identity. The frame hit
  clock checks the ward at placement + 500 ms, after any timer at the same instant. The grid's running
  `Boar` instance supplies the script buff. In `unit-misc-abilities.j` the two nearby Footmen read
  102 at 2 s, 110 at 3 s and 188 at 12 s in both engines. All eleven samples include a control out of range.
  In `ward-phase.j` all four first buff samples match. Natural regeneration before contact still runs
  in entity frames. After contact the 25 ms life samples differ by at most 0.001 HP.
  Match the concrete summon alias `Ahwd`. Resolving
  the base code also shifts the item `AIhw` and breaks its measured 33 s replacement interval.
- `skills/s_regen_clock.c` rebuilds a list of wounded units with `Boar` or [Inferno](inferno.md)'s stun
  from the saved grid and statuses each frame. It splits positive regeneration across the timer intervals,
  retaining fractional HP within the frame. A 5 ms retail control around Inferno read 370.001221 and
  360.002472 on successive samples. Rounding each addition to the nearest float raised the 50 ms
  reading to 360.013. The clock rounds down to the accrued value and carries the remainder.
  The entity pass skips a paid step only for the same serial and frame. Negative regeneration stays
  on the entity pass. Run `python3 tools/oww.py test wc3-engine 'wc3_spell_hits.*'`.
- Other sources check every 0.5 s on a grid one tick after spawn (in the engine one 100 ms
  frame). The first check is 0.5 s in: a Priest made beside a Fountain of Mana, short of mana
  from creation, got its first instance at 0.55 s, not 0.05 s (foh4).
- Every fourth grid point (2.05 s, 4.05 s, ... after the spawn) gives every hurt unit in reach a
  4 s instance of `DataA` (times the maximum with `DataB` set) per second.
- Any check gives an instance to a hurt unit the source's previous check did not find in reach:
  a unit created, moved in, or in reach at the first check. A unit already in reach at full
  life and hurt later waits for the next fourth point (foh1: up to 2 s).
- An instance runs out its 4 s at full life and out of reach.
- `PauseUnit` stops the time of the instances a unit holds, and the sources go on giving new ones. They pile up: a unit
  paused from 3 s to 7 s at a Fountain read 313, 330, 347, 368, 393, 423, 456, 490, 524, 557, 574 each second
  (`held-ticks.j`, #3236). Ours let them run out.
- A row without a `BuffID` (`ACnr`, `ANre`) stacks: a resting hurt unit holds two instances, so a
  Fountain of Health restores 2% of maximum life per second after its first 2 s, 3% while a
  contact instance overlaps. Two fountains' instances add (foh7: 4 at once).
- A row with a `BuffID` (`Aoar` itself, `Boar`) keeps one instance, renewed by whichever source
  checks: a Farm with `Aoar` (`DataA` 0.02) gave a steady 2%, and two such Farms still 2% (foh6, foh7).
- Each source keeps its own phase: a fountain made 0.25 s after another added its instances at
  2.30 s and 4.30 s (foh7). Ownership does not matter (foh5).

`s_regen_grid.c` owns it. `S_UpdateUnitPassiveEffects` runs `S_UpdateRegenGrid` for each unit each
frame (from `monster_think`); it walks `s_hero_passives.c`'s provider snapshot
(`S_RegenAuraSource`) and tests reach with the live predicate (`S_RegenAuraReaches`). The unit's
`regenGrid_t` component (id 36) holds up to 8 instances per family `{end_ms, alias, level}`, each
evaluated live from its row, and up to 8 source families whose last check found it in reach
(edict number + `spawn_time`). It is freed once nothing runs and no source holds the unit.
`S_RegenerationHealthAura`/`ManaAura` return `max(live strongest, instance sum)`. The recipient
art and its loop sound stay on the live two-second path, whatever the instances do.
`S_RegenGridNamedRunning` says whether a named life instance runs on a unit: a computer Hero
places no Healing Ward while it has the ward's Boar ([Healing Ward timing](ai-item-measurements.md#healing-wards), #580).

Not measured, and kept as they were: hero-carried `Aoar`/`Aarm` (Brilliance-style hero rows
stay live), every `Aabr`, how long a named row's single instance lingers (4 s here; a Healing
Ward's Boar stayed on a Paladin 2.8 to 4.1 s after it left reach, hwd1-4), 1.29.2's
cap on stacked instances (a ninth replaces the earliest-ending one, logged), and the buff art's
timing against the instances.

## Ability Ownership

Aura lookup covers the three ability ownership paths used by Open Work Work:

- static `UnitAbilities.abilList` entries;
- runtime `UnitAddAbility` entries in `edictAbilities_s.added`;
- learned Hero entries in `heroabilities`.

The alias, rather than the normalized base code, remains authoritative for `Area`,
`targs`, `DataA`, and `DataB`. This is required for custom-object-data aliases.

## Target Filtering

The local aura predicate consumes the authored `targs` list and supports the target
categories needed by the stock regeneration family and nearby custom variants:

- `air`, `ground`, `structure`;
- `friend`/`allies`, `enemy`/`enemies`, `neutral`, `self`, `notself`;
- `organic`, `mechanical`;
- `hero`, `nonhero`;
- `vulnerable`, `invulnerable`;
- living targets only.

Aura participation also requires both the source and recipient to be active rather than
hidden or gameplay-invisible. `RF_HIDDEN` covers explicit hidden state and temporary
invisibility such as Invisibility/Wind Walk; Permanent Invisibility, Ghost, and Shadow Meld use
their separate authoritative states. Fog-of-war visibility and true-sight detection do
not alter this rule: an invisible unit does not provide or receive an aura merely because
a viewer can detect it.
Eligibility changes in cached aura families are observed on the normal two-second aura
refresh cadence.
The same `S_AuraUnitActive` predicate is also used by Endurance Aura's direct movement-
and attack-speed scans, keeping its source/recipient visibility rule aligned with the cached
aura families.

Open Work Work currently represents these classifications with its existing unit target type,
Hero predicate, alliance state, and invulnerability flag. This is not a general replacement
for the broader WC3 target-mask system; keep future target-category work centralized rather
than adding fountain rawcode checks.

A row that names `friend` and not `self` leaves its carrier out: in 1.29.2 a hurt Footman given `Aoar` regains
nothing from it (`aura-recipient-rules.j`, #3108).

## Aura of Blight

`Aabr`, the Obsidian Statue's, gives what the blight gives, away from it. `tools/parity/probes/aura-recipient-rules.j`
in 1.29.2 (#3108): it heals 0.4% of maximum life a second and puts `Babr` on

- hurt units only, and not on the carrier (its row names no `self`);
- units of the **type** `undead` (`UnitBalance.type`), whoever made them: Ghoul, Crypt Fiend, Zombie, Skeleton
  Warrior, Dark Minion, Dreadlord, Dark Ranger. Not the Obsidian Statue (Mechanical), a Footman or an Archer;
- units that stand off the blight. On it a Ghoul regains what the blight alone gives and has no `Babr`;
- no burrowed Crypt Fiend.

It healed every organic unit here, also on the blight (`blight_aura_helps`, `t_aura_art.c`).

## Natural Regeneration

`UnitBalance.regenType` (`uhrt`) gates the unit's *natural* HP regeneration. It must not
gate an external healing aura. `G_RunEntity` therefore computes regeneration aura HP
separately. `G_UnitRegeneratesHP` gates base HP regeneration. Strength and Unholy Aura have their own rules.

This matters for units whose authored natural regeneration is `none`, `night`, or (off the
blight) `blight`: an eligible Fountain of Health can still restore them.

**A unit in a training queue gets no HP regeneration at all** (`UNIT_FLAG_TRAINING`, #1612).
Its life is its training progress: `skills/s_train.c` raises it to full over `bldtm` and the
unit appears at full life. Natural regeneration, Strength, auras, Rejuvenation and the check
grid's amount all ran on it before, so units finished early by their regeneration: on the
Plunder Isle kit the Paladin took 49.4 s against 1.29.2's 55.0, Peasants 14.8 s against 15.0,
Footmen 19.8 s against 20.0 (`t_trainee_regen.c`). Its mana still regenerates; 1.29.2's mana
for a trained unit is unmeasured.

Mana regeneration remains the existing per-second path plus the new `Aarm` contribution.
All values are multiplied by `FRAMETIME / 1000.0f`, so the authored rates remain per-second
rather than per-frame.

### Negative natural mana regeneration

The Destroyer's authored `umpr` is −3 mana per second. It drains from full mana, stops at zero, and keeps draining
under `PauseUnit(true)` in 1.29.2. In the #1755 control, 400 mana reached 391 and 4.5 mana reached zero after three
seconds. Natural regeneration clamps to the normal mana range. Siphon Mana still owns the decay of excess mana.

### Script-paused Heroes

Retail 1.29.2 suspends the Hero's Strength and natural mana regeneration on `PauseUnit(true)`, even after a Hero
has already regenerated or had its attributes edited. Base HP regeneration runs throughout. Paused and unpaused
Priests both keep their normal HP and mana rates.

While paused, `SetHeroStr` starts the Strength rate and `SetHeroInt` starts the Intelligence rate independently.
Either call starts its rate even when the attribute value stays the same. Agility has no effect. Raising the
Hero's level starts both rates. Repeating `PauseUnit(true)` keeps those refreshes, while releasing the pause and
starting a new one clears them. The engine saves the two refreshes with the unit's pause flags.

`tools/parity/probes/paused-hero-regeneration.j` measures these rates in 1.5 s windows. Its paused level-1
Archmage gains 0.375 HP and 0 mana. A paused Strength-30 Archmage gains 2.625 HP and 0 mana, and a paused
Intelligence-30 Archmage gains 0.375 HP and 2.250 mana.

## Authored hero mana pools

Retail 1.29.2 applies a Hero's base mana regeneration (`umpr`) when its unit type has a positive authored
base mana pool (`umpm`). A Hero with zero authored base mana regenerates from Intelligence even when
`BlzSetUnitMaxMana` gives it capacity. Changing Intelligence to zero removes that contribution, and restoring
Intelligence brings it back. Nonheroes can use their authored regeneration with zero authored base mana.

In the #1691 controls, a zero-pool Archmage ignored `umpr` from 0.001 through 2 mana per second. A custom Hero
with an authored pool of 300 used both 0.01 and 2 mana per second, including with zero Intelligence. After mana
was set to 1 at 5 s, the 25 s values with `umpr` 2 and zero Intelligence were 1.000 with no authored pool and
40.994 with the authored pool. Both Heroes had a live cap of 300.

### Immolation, zero-attribute Heroes, and `AIrm` (measured in 1.29.2)

Measured in retail 1.29.2 (`build/probe_hero_ticks.w3x` and `build/probe_hero_ticks2.w3x`, #2791,
`wc3_hero_ticks.*`):

- **Immolation does not pause mana regeneration.** Neither Permanent Immolation (`ANpi`/`Apig`) nor active
  toggled Immolation (`AEim`, buff `BEim`) blocks natural mana regeneration or auras. Over 10 s from 0 mana,
  a custom Archmage (`umpm=200`, `umpr=2.0`, `INT=19`) with `ANpi` reached 29.498 and a custom Infernal
  (`ANpi`, `umpm=200`, `umpr=2.0`) reached 19.998. A Demon Hunter (`INT=16`) with `AEim` active (7/s drain)
  and rank-3 Brilliance Aura (+2.25/s) fell from 150 to 138.150 in 3 s and 110.503 in 10 s (net −3.95/s =
  +0.80 + 2.25 − 7.0); solo under `war3mapMisc.txt` `IntRegenBonus=0.20` (+3.20/s), `AEim` drained from 100
  to 86.700 in 3.5 s and 62.003 in 10 s (net −3.80/s), and after draining 10 mana to 0 deactivated `BEim` and
  regenerated to 23.760.
- **Zero-attribute custom Heroes remain Heroes.** A custom `w3u` Hero with an uppercase rawcode (`H000`,
  `ustr=0`, `uagi=0`, `uint=0`) obeys the same authored-pool rule (`umpm=200`, `umpr=2.0` -> 19.998 in 10 s;
  `umpm=0`, `umpr=2.0` with `BlzSetUnitMaxMana(200)` -> 0.000), responds to `SetHeroInt` and
  `war3mapMisc.txt` `IntRegenBonus` (`IntRegenBonus=0.20`, `SetHeroInt(10)` -> 39.997 in 10 s), and
  regenerates regardless of `umvt=""` or `ubdg=1` (both 29.498).
- **`AIrm` (Sobi Mask) stacks additively and does not clamp negative fractions.** On a stock Archmage
  (`INT=19`, `umpm=0`, `umpr=0.01`, 9.499 in 10 s bare), one Sobi Mask (+50%) gave 14.299, two (+100%) gave
  19.098, and a custom `AIrm` with `Imrp=-1.5` drained 100.000 to 95.100.
- `BlzGetUnitRealField` and `BlzSetUnitRealField` expose `UNIT_RF_MANA_REGENERATION` (`umpr`) through the
  unit's authored rate plus `mana_regen_bonus`, matching `uhpr`.

## Presentation

Regeneration aura presentation follows the same independent-effect-edict path as other
Warcraft ability/buff art.  The strongest live source in each regeneration family also
retains its authored `buffID`.  If an alias leaves `BuffID` empty, its base regeneration
ability supplies the authored buff.  While a recipient remains eligible, Open Work Work
resolves that buff through `AbilityBuffData.TargetArt` and maintains one persistent target effect
for that family.  The effect follows the target, loops its `stand` sequence, and is
destroyed through the ordinary effect lifecycle when the recipient leaves range, the
source disappears, targeting changes, or another strongest source selects different art.
Aura values and presentation reconciliation refresh once every two seconds per recipient,
matching the retail aura refresh cadence and keeping aura scans off the per-frame hot path.

This intentionally mirrors Warsmash's display-buff behavior: aura `TargetArt` is present
while the aura affects the unit, not spawned again on every HP/mana regeneration tick.
`Aoar`, `Aabr`, and `Aarm` own independent presentation slots, while duplicate sources
of one family still collapse to the strongest source selected by gameplay.

The recipient effect carries the buff's `Effectsoundlooped` while that resource is below its maximum.
`ACnr` inherits `Boar` from `Aoar`. Stock `ANre` leaves BuffID blank and names `Aarm` as its base, but
AbilityData has no separate `Aarm` row. In that case the mana fountain uses the mana aura's `Barm` section
in NeutralAbilityFunc.txt. Both buffs name `FountainOfLifeLoop`
([recording](ability-effect-sounds.md#measured-in-1292)). Destroying the overlay stops its sound.

## Known Gaps

This change still does not add:

- recipient buff icons or general persistent buff handles;
- a generic engine-wide non-stacking stat-modifier system;
- full Warcraft target-classification parity beyond the categories above.

Those presentation/lifecycle features should be added only after their retail/data contract
is verified; they are not required for the regeneration calculation itself.

## Verification

Tests in `games/warcraft-3/game/tests/t_spell.c` cover alias-to-base resolution,
percentage-of-maximum HP/mana regeneration, flat health regeneration, strongest-source
selection, mechanical exclusion, range, passive registrations, and shared hidden/invisible
source and recipient rejection. `t_combat.c` verifies that an external health-regeneration
aura still heals a unit whose natural `uhrt` mode is `none`, and that Endurance Aura's
attack-speed consumer follows the same hidden/invisible eligibility rule, and that the grid's
first check gives its instance through `G_RunEntity` and `monster_think`. `t_regen_grid.c`
covers the check grid: the wait for the 2 s check, a newcomer's 0.5 s check, a named row's
single instance, two sources adding on their own phases, instances outlasting full life and
reach, a hero source staying live, the mana family, and a save mid-instance
(`tools/oww.py test wc3-engine 'wc3_regen_grid.*'`, `'wc3_save.regen_grid*'`).
