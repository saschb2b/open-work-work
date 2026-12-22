# Unit Stat Modifiers

This is the implementation contract for additive unit bonuses and damage
prevention. Keep the owning ability responsible for acquisition, expiry,
interruption, and removal. Shared helpers own the arithmetic and the persistent
ledger for a derived stat; they do not replace ability ownership.

## One authoritative value per stat

- Treat SLK unit rows as immutable base data. Do not write bonuses back into
  those tables or repeatedly add deltas to a value that will later be rebuilt.
- Store persistent additive modifiers in named ledgers. Unit-local bonuses
  belong on the edict; researched `rmnx` mana belongs to player tech and is
  queried through `G_UnitUpgradeEffectBonus`. Runtime values such as
  `armor_value` and `damageBase` are derived caches, not independent sources
  of truth.
- Use the same operation for ordinary add/remove paths. Removal passes the
  inverse delta through that operation, keeping the ledger and live value in
  sync. A bespoke ability transition may use different current-resource rules,
  but must still update the ledger (Avatar expiry clamps current HP instead of
  preserving its fraction).
- Item maximum-health and maximum-mana bonuses preserve the unit's current
  fraction. `rmnx` research moves current mana by the absolute maximum delta.
  Keep each bonus in its authoritative ledger so Hero attribute recomputation
  and save/load do not erase it.

Current examples:

| Stat/effect | Ledger and calculation | Consumer |
| --- | --- | --- |
| Attack damage | `unitAttack_t.permanentDamageBonus` / `temporaryDamageBonus`; primary Hero attribute is rebuilt from `UnitWeapons` | [Weapon roll and launch bonuses](attack-damage.md#damage-roll), then impact modifiers. Use `G_Apply*AttackDamageBonus` |
| Armor | `permanent_armor_bonus` / `temporary_armor_bonus`; `armor_value` is rebuilt from base armor and Agility | `G_UnitArmorValue`, shared by physical damage, HUD and `BlzGetUnitArmor` (1.29.2 counts buffs and auras there, #1665); use `G_Apply*ArmorBonus` |
| Maximum health | `permanent_health_bonus` / `temporary_health_bonus`; use `G_Apply*MaxHealthBonus` | Hero recomputation and health cap; `SetUnitState(u, UNIT_STATE_LIFE, v)` stores at most the maximum, as 1.29.2 does (#1795) |
| Maximum mana | Hero Intelligence, player-owned `rmnx` research via `G_UnitUpgradeEffectBonus`, plus `temporary_mana_bonus`; temporary changes use `G_ApplyTemporaryMaxManaBonus` | Hero recomputation and mana cap |

Add another ledger only when the stat needs a separately owned contribution
that must survive recomputation or persistence. Timed buffs whose value can be
looked up from the active status and authored ability row can remain derived
inputs, as `Bdef` is in `G_UnitArmorValue`. `G_TransformUnitType` snapshots and
reapplies temporary armor, attack, health, and mana modifiers around the new
unit-type bind; add coverage there when introducing another persistent ledger.

### A set armor is the whole armor

`BlzSetUnitArmor(u, v)` sets the armor the unit shows and fights with, every bonus included, as 1.29.2 measures
(`tools/parity/probes/set-armor.j`, #2187). After a set of 0, a Footman under Inner Fire, a Crypt Lord with Spiked
Carapace, a Footman in Devotion Aura, one with Iron Plating and an Archmage with a Ring of Protection all read 0 and
take a 100-point hit whole. A bonus that ends after the set lowers the total again: set 10, then Inner Fire's buff
removed gives 5, Spiked Carapace removed gives 3, the ring dropped gives 8. So the native moves `armor_value` by
`v - G_UnitArmorValue(u)` and leaves every ledger alone. A hero's level-up after a set still needs measurement.
Removing learned Spiked Carapace clears the ability rank, so its derived armor, `BUts`, and melee damage return
all end together (#2289). The Devotion Aura removal timing is tracked in #2328. `wc3_set_armor_total.*` and
`wc3_jass_remove_learned_ability.*` cover the set and removal.

### A Hero morph keeps the Hero's own stats

A Hero turning into another Hero type (Metamorphosis, Chemical Rage, Robo-Goblin, the campaign forms) keeps what is
its own and adds only the ability's bonus, as 1.29.2 measures (`tools/parity/probes/hero-morphs.j`, #1830): a level
10 Demon Hunter keeps 1100 life and 8.5 armor in Edmm, whose row would give 1275 and 7.9, and takes Metamorphosis'
DataE 500; a Tinker keeps 7.2 armor and takes Robo-Goblin's DataF 1. Armor a trigger set (`BlzSetUnitArmor(h, 0)`)
stays 0 in the form and after it, and an `Aatk` a trigger removed comes back in the form and stays after the turn
back, though `UnitAddAbility(u, 'Aatk')` is refused.

`units/hero_morph.c` does it around `G_TransformUnitType`'s bind: `G_HeroMorphSave` takes the Hero state, the old
row's level-derived attributes and the armor without temporary bonuses and Robo-Goblin's; `G_HeroMorphTake` puts the
two rows' attribute difference into `perm_*` (so the values stay and later level-ups keep them), rebuilds the stats
through `G_HeroApplyLevel` and puts the armor difference into `permanent_armor_bonus`. Both are saved fields, so a
form needs no saved state of its own. Not measured: a form whose base life, armor or mana columns differ from the
Hero's (the stock forms share them), and level-ups in a form. `wc3_hero_morph_stats.*` covers it.

### A Hero keeps its skills in its form

A Hero has the skills it learned, at their levels, and its unspent points, in its form and after it. Measured in 1.29.2
with `tools/parity/probes/metamorphosis-skills.j` ([#3321](https://github.com/saschb2b/open-work-work/issues/3321)):

| Hero | Level of Mana Burn, Immolation, Evasion before, in and after the form |
|---|---|
| Demon Hunter with Metamorphosis alone, Illidan with his | 0, 0, 0 |
| Demon Hunter with Mana Burn 3 and Evasion 2 | 3, 0, 2 |
| Demon Hunter that learns Immolation in the form | 0, 1, 0 from then on, and it burns |
| Demon form made by `CreateUnit` at level 6 | 0, 0, 0 with 6 points |

`immolation` is refused in the form until it is learned. An Alchemist and a Tinker keep theirs the same way.
`G_HeroMorphTake` carries the ranks over. `metamorphosis_take` also gave the stock demon forms Mana Burn, Immolation
and Evasion, and the Hero had them for good.

## Damage paths are intentionally distinct

Status-owned modifier resolution visits the fixed status slots and their
descriptors once, combining strongest-wins families in bounded stack storage.
This avoids nested status scans in movement, armor, and attack-rate queries.
Expired or removed owners are excluded immediately, allowing the next
strongest contributor to become effective without a separate inverse update.

Inner Fire (`Binf`) installs authored armor and attack-percentage descriptors;
`S_ResolveAttackHit` consumes the attack bonus exactly once. Do not also multiply
it in `S_HumanAttackDamage`. Slow (`Bslo`) installs its attack-speed descriptor
from DataB; `S_HumanMoveFactor` reads its movement reduction from DataA using
the same status's `source_ability` and `rank`. Both must retain the applying alias when reading
Data fields: a stock BuffID does not imply stock `Ainf`/`Aslo` balance.
`wc3_spell.human_support_spells_use_authored_status_and_heal_values` covers an
actual attack before/after dispel; `human_support_aliases_preserve_authored_modifiers`
covers custom values in RoC `Data11`/`Data12` and TFT `DataA1`/`DataB1` columns,
armor, hit damage, attack timing, movement distance, and restoration after dispel.
The movement query retains the stock `Aslo`/status-level behavior for statuses
without an applying ability. No save or wire layout changes.

The strongest-wins hash table is initialized lazily: units with no applicable
strongest-wins modifiers avoid zeroing the 64-entry table and skip its final
reduction pass. Additive modifiers still accumulate directly; strongest-family
selection, expiration filtering, and numeric semantics are unchanged. This is
a per-query fast path, not a cached value, so no invalidation is required.

`T_Damage(target, source, amount)` applies an already calculated amount. It
handles hard invulnerability, Mana Shield, Spirit Link, damage events, health,
and death. It does not apply weapon-type multipliers or armor.

- Ordinary physical attacks calculate base damage and dice, then call
  `G_AttackDamage` for attack-type/defense-type and armor math. The hit then
  passes through `S_ResolveAttackHit` for attack abilities such as critical
  strike, attack bonuses/reductions, and on-hit behavior before `T_Damage`.
- Spell paths that need magic immunity or Anti-Magic Shell use
  `S_SpellDamage`. Spell damage does not implicitly use the physical armor
  formula; each ability follows its authored contract.
- Direct `T_Damage` callers provide damage in the units and mitigation state
  required by their effect. Do not route a pre-mitigated attack back through
  `G_AttackDamage` or assume a direct hit received spell-immunity checks.
- `invulnerable` is a hard damage gate. Spell immunity is a target/impact rule;
  Mana Shield is a finite damage-to-mana conversion. Keep these as distinct
  mechanics, not generic numeric modifiers.

JASS `UnitDamageTarget` applies its attack and damage types through
`G_ScriptDamageAmount` before `T_Damage`; see
[script damage](attack-damage.md#script-damage-unitdamagetarget-unitdamagepoint). Its weapon type
is still unused.

## Movement speed and its limits

`unit_effective_speed` (`games/warcraft-3/game/skills/s_move.c`) is the one place a unit's speed is computed; every
step, arrival tolerance and group cap reads it through `unit_movedistance`. It starts from `unitinfo.MoveSpeed`
(spawn copies `UnitBalance.spd`; `SetUnitMoveSpeed` writes it), adds the flat bonuses (Boots of Speed), multiplies
by one factor of 1 plus the sum of the percentage modifiers, and then holds the result to retail's limits
(`unit_clamp_speed`).

**Speed modifiers add up.** 1.29.2 sums the percentages of buffs, slows, auras, items and Wind Walk
([#1713](https://github.com/saschb2b/open-work-work/issues/1713), `tools/parity/probes/unit-buff-stacking.j` on
(4)LostTemple.w3m, a Footman of 270): Bloodlust (`Ablo` DataB +25%) 337, Bloodlust and Slow (-60%) 175 (walking about
157 a second), Bloodlust and level 1 Endurance Aura (+10%) 364. The engine multiplied each source as its own factor,
135 (held at 150) and 371. Slow, Defend, Magic Defense and Slow Aura come from `S_HumanMoveFactor` (1 less their sum);
Purge's fading slow and Banish add their reductions too. MiscGame's `MoveSpeedBonusesStack=0` is about two bonuses of
one kind, not this sum. Earthquake still applies after the sum, with its floor of 140 (not measured against
another modifier). Whether the flat Boots of Speed add before or after the percentages is not measured; the engine
adds them first.

| Limit | Source | Retail 1.29.2 |
| --- | --- | --- |
| A unit's minimum and maximum | `Units\MiscGame.txt` `[Misc]` `MinUnitSpeed`, `MaxUnitSpeed` | 150, 400 |
| A building type's (an uprooted Ancient: `isbldg=1`, `spd=40`) | `MinBldgSpeed`, `MaxBldgSpeed` | 25, 400 |
| One unit type's own | `Units\UnitBalance.slk` `minSpd`, `maxSpd`; 0 means the Misc limit | critters `minSpd=100`, `ntor` 75, `nskk` 200; `Nal2`/`Nal3`/`Nalm` (Naga Sea Witch) `maxSpd=522` |
| A map saved in the Reign of Chaos format | the same Misc limits: no 25 | see below |
| Where a minimum is above a maximum | the maximum holds, whichever of the two is the type's own | `umas=120` walks at 120, `umis=450` at 400, `umis=300;umas=200` at 200, a building with `umas=10` at 10 (`tools/parity/probes/own-speed-limits.j`, #3245) |

So a Footman (270) under Slow (`Aslo` DataA 0.6) walks at 150, not 108, and a Blademaster (320) under level 3
Endurance Aura (`AOae` DataA 0.3) runs at 400, not 416, with or without Boots of Speed (`AIms` DataA 60). The four
Misc keys are read by `G_InitSpeedConstants` (`g_main.c`) into `game.constants`; a map's `war3mapMisc.txt` is read
before the stock file, so DotA's `MaxUnitSpeed=522` applies. A data set without a key gets the 1.29.2 value.

- **No Reign of Chaos minimum.** `MiscGame.txt` says above `MinUnitSpeed` (in `War3.mpq` and `War3x.mpq` alike,
  both with `MinUnitSpeed=150`): "Maps saved with a Reign of Chaos version of the editor will use 25 for the min unit
  speed value since it wasn't increased to 150 until Frozen Throne." 1.29.2 does not do that
  ([#1681](https://github.com/saschb2b/open-work-work/issues/1681)): on (4)LostTemple.w3m, a w3i format 18 map like
  all 45 retail `.w3m`, a Footman (270) under Slow, two Slows, Cripple, or Slow and Cripple reads 150 from
  `GetUnitMoveSpeed` and walks 130 to 150 a second (with The Frozen Throne's data). The engine used to apply a
  constant 25 there and walked them at 108, 107, 62 and 25. Whether retail with Reign of Chaos data alone keeps 150
  is not measured; that data's own `MinUnitSpeed` is 150 too.
- **`SetUnitMoveSpeed` holds the speed it sets** to the same limits (`S_UnitSetMoveSpeed`, [#900](https://github.com/saschb2b/open-work-work/issues/900)). 1.29.2 on (4)LostTemple.w3m,
  a format 18 map (`tools/parity/probes/set-unit-move-speed.j`): a Footman set to 0, 50, 100 or 149 reads 150 from
  `GetUnitMoveSpeed` and walks 150 a second; 450, 522 or 600 read and walk 400; 200, 270 and 400 stay. The setter
  stored the number as it came, so a Footman set to 0 read 0 and walked on at its type's 270. A type without a speed keeps the number it is given (not measured).
- **Writing the current speed sets a new base** (#1877). In `tools/parity/probes/speed-round-trip.j` on Lost
  Temple, both 1.29.2 and the engine read 297 for a Footman under Endurance Aura, 326.7 immediately after
  `SetUnitMoveSpeed(u, GetUnitMoveSpeed(u))`, and 297 after the aura expired. Under Slow the three reads
  were 150, 150 and 150. One-second eastward displacements with and without the modifiers were 327 and 288
  for Endurance, 146 and 150 for Slow in retail. Native recorded 327 and 297, 137 and 150 respectively.
- **A unit that cannot move keeps 0.** The minimum is not applied to a unit without a speed (a building), nor to one
  an effect holds through its speed: Aerial Shackles' `Bmlt` and Purge's pause make the speed 0 (any bonus aside) while
  `S_UnitCanTranslate` is false. A unit that is only slowed to nothing (modifiers of -100% or more) can still
  translate and gets the minimum. Stun, Ensnare, Entangling Roots and a rooted Ancient do not go through the speed
  at all: `S_UnitCanTranslate` and `AI_IMMOBILE` stop their orders, and their speed stays the nominal one.
- **Speed items and Wind Walk are percentages like the others.** See [the bonus fields](#which-field-holds-a-movement-speed-bonus).
- **Earthquake** keeps its own floor of 140 (`EARTHQUAKE_MIN_MOVE_SPEED`) inside the product; under the stock limits
  the unit minimum of 150 is what a player sees, and the 140 only shows for a map or a unit type with a lower
  minimum.
- **The readouts.** The info panel's Move Speed word (the armor tooltip, `hud_infopanel.c`) reads the speed the unit
  moves at, through `S_UnitMoveSpeed`, so it changes under Slow, an aura or Boots of Speed as retail's does. The word's
  bounds are `UI\MiscData.txt` `[InfoPanel]` `SpeedVerySlow=175`, `SpeedSlow=220`, `SpeedAverage=280`,
  `SpeedFast=350` (below the first is "Very Slow", from the last up "Very Fast") and its texts `GlobalStrings.fdf`
  `MOVESPEEDVERYSLOW` to `MOVESPEEDVERYFAST`. A Slowed Footman reads "Very Slow" (150), one under level 1 Endurance
  Aura "Fast" (297); the word used to come from `unitinfo.MoveSpeed`, the base, and read "Average" in both. JASS
  `GetUnitMoveSpeed` answers the same speed, as 1.29.2's does: a Footman slowed by Thunder Clap reads 150 and 270
  when the buff ends ([#1664](https://github.com/saschb2b/open-work-work/issues/1664)), a Paladin with Boots of Speed
  350 and a Footman beside a Paladin carrying the Ancient Janggo of Endurance 296
  ([#1693](https://github.com/saschb2b/open-work-work/issues/1693), `tools/parity/probes/item-aura.j`); it answered
  the base, 270 and 290 (`wc3_get_unit_move_speed.*`). The probe prints `R2I(GetUnitMoveSpeed(u))`: retail's 296
  and 318 under the Janggo are one below 270 × 1.1 and 290 × 1.1, so its value is a little under 297 and 319, where
  the engine's is 297 and 319 and prints them (not explained). See
  [the JASS contracts](custom-map-script-contracts.md#jass). A Locust Swarm member steers with the base
  (`locust_steer`), which is its effective speed too: the locust `uloc` has `spd=400`, the stock `MaxUnitSpeed`,
  and carries Locust (`Aloc`), so no aura, buff or item reaches it. Only a map that lowers `MaxUnitSpeed` below 400
  or a script's `SetUnitMoveSpeed` on a locust would tell the two apart, and the data does not say what retail does
  there. `wc3_move_speed_readout.*` (`t_move_speed_readout.c`) covers both readouts.

`wc3_unit_speed_clamp.*` (`t_unit_speed_clamp.c`) covers each row of the table, the zero cases and the Misc override.
No save or wire layout changes: the limits are constants and the speed is derived on every read.

### Which field holds a movement-speed bonus

The `Data` column a bonus lives in is named by its label in `Units\AbilityMetaData.slk` (`field=Data`, `data` 1 to 9
for A to I, `useSpecific` the rawcodes, `displayName` a `WESTRING_AEVAL_*` key that `UI\WorldEditStrings.txt` turns
into "Movement Speed Increase (%)", "Movement Speed Factor" and so on). List every movement label with:

```sh
build/bin/mpqtool -data "$WC3DATA" cat 'Units\AbilityMetaData.slk'   # rows whose displayName text names Move or Speed
```

Every alias of a class reads its own row: the status keeps the applying rawcode (`status->data` or
`source_ability`), and the stock rawcode is only the default when none was recorded.

| Ability (aliases with the same `code`) | Field | 1.29.2 value | Read by |
| --- | --- | --- | --- |
| Wind Walk `AOwk` (`ANwk`) | DataB "Movement Speed Increase (%)"; DataA is the transition time | 0.1 / 0.4 / 0.7 (`ANwk` 0.1) | `S_WindWalkMoveBonus` |
| Potion of Speed `AIsp` | DataA "Movement Speed Increase" | 0.6 | `S_ItemSpeedBonus` |
| Scroll of Speed `AIsa` (Rune of Speed `APsa`) | DataA "Movement Speed Increase" | 2 | `S_ItemSpeedBonus` |
| Endurance Aura `AOae` (`AIae`, `SCae`, `AOr2`) | DataA, attack DataB | 0.1 / 0.2 / 0.3 | `S_EnduranceMoveBonus` |
| Unholy Aura `AUau` (`AIau`, `ACua`) | DataA, regeneration DataB | 0.1 / 0.2 / 0.3 | `S_UnholyMoveBonus` |
| Bloodlust `Ablo` (`ACbl`) | DataB; DataA is attack rate | 0.25 | `Bblo` authored modifier |
| Frenzy `Afzy` | DataB; DataA is attack rate | 0.25 | `Bfzy` authored modifier |
| Slow `Aslo` (`ACsw`, `AIos`) | DataA "Movement Speed Factor", attack DataB | 0.6 | `S_HumanMoveFactor` |
| Cripple `Acri` (`Scri`, `ACcr`) | DataA, attack DataB, damage DataC | 0.75 | `Bcri` authored modifier |
| Boots of Speed `AIms` | DataA "Movement Speed Bonus", flat | 60 | `CAbilityMoveSpeedBonus` |
| Engineering Upgrade `ANeg` | DataA "Move Speed Bonus" | 0.1 / 0.2 / 0.3 | `S_TinkerEngineeringMoveBonus` |
| Thunder Clap `AHtc`, Cold Arrows `AHca`, Slow Poison `Aspo`, Drunken Haze `ANdh`, Shadow Strike `AEsh` | DataC, DataB, DataB, DataC, DataB | | authored modifiers, `shadow_strike` |
| Defend `Adef`, `Amdf` | DataC "Movement Speed Factor" | 0.3 / 0.33 | `S_HumanMoveFactor` |

Until 2026-12-07 three of these read the wrong data: Wind Walk took the stock row's DataA (0.6) times 0.01 (a 0.6%
bonus), a speed item set the speed to `MaxUnitSpeed` whatever the unit's other modifiers (a Slowed Footman under a
Scroll ran at 400, now 270 * 3 * 0.4 = 324), and Frenzy took DataB off the armor. The Scroll's 200% still takes any
unit of 134 or more to the maximum, which is what its tooltip promises ("to the maximum movement speed"); a Peasant
(190) with a Potion now runs at 304, a Footman at 400 (432). The metadata's `useSpecific` for Bloodlust's DataB reads
`ACbl.Afzy` (a dot for a comma), so the World Editor gives Frenzy's DataB no label; Frenzy's tooltip ("movement
speed by <Afzy,DataB1,%>%") names it.

All remaining stock movement-speed fields (`Absk` Berserk `DataA`, `Aasl` Slow Aura `DataA`, `ACtc`/`ACt2` Slam `DataC` via `BCtc`, `AHbn` Banish `DataA`, and `Bfro` via `MiscGame.txt` `FrostMoveSpeedDecrease`/`FrostAttackSpeedDecrease`) are now read from authored data.

`wc3_speed_bonus_fields.*` (`t_speed_bonus_fields.c`) covers Wind Walk's levels and an alias, the Potion, the
Scroll's area with a Slowed ally, the Rune's own row, and Frenzy.

## Change and test checklist

For a new modifier, identify its owning procedure, base value, ledger, read
sites, ordering relative to other modifiers, and inverse/expiry path. Add a
production-path regression that covers a non-default authored value, stacking
or competing sources where relevant, removal/expiry, Hero recomputation, and
save/load if new persistent state is added. For damage changes, test the
relevant entry path (weapon, spell, or direct damage) and the nearest bypass
path so mitigation is neither skipped nor applied twice.
