# Research effects: attack speed, armor type, auras, Ultravision, lumber and what is still unread

The effect codes of `Units\UpgradeData.slk` (`effect1-4`, with `base`, `mod` and `code` per slot) and which of them
the game applies. The queue, the player's tech state and the other effects are in
[Research and upgrades](research-and-upgrades.md); this page holds `rats`, `rart`, `raud`, `rauv`, `rlum` and the
coverage table.

## `rats` attack speed

`rats` is "Attack Speed" in `Units\UpgradeEffectMetaData.slk` (Base `atsb` and Mod `atsm`, both `unreal`; the World
Editor calls it "Attack Speed Bonus (%)"). The value is a fraction: 0.25 is 25%. 1.29.2 has one user, the same row in
Reign of Chaos and The Frozen Throne:

| Upgrade | Row | Unit | Result |
|---|---|---|---|
| Ghoul Frenzy `Rugf` | `effect1=rats base1=0.25`, `effect2=rmvx base2=80` | Ghoul `ugho` (`cool1=1.3`) | a swing every 1.3 / 1.25 = 1.04 s, and 80 more movement speed |

Its tooltip is "Increases the attack rate of Ghouls by `<Rugf,base1,%>`%, and increases their movement speed." The
effect was not read at all before: the research gave the movement speed and no attack rate.

It is one more term of the sum in `attack_speed_divisor()` (`skills/s_attack.c`), where every attack-speed source
meets: Agility (`AgiAttackSpeedBonus` per point), the status modifiers `WC3_STATUS_MOD_ATTACK_SPEED_PERCENT` that
buffs, debuffs and items such as Gloves of Haste write, Endurance Aura, and the reductions of Defend, the creep slow
and Slow Aura. The sum is held to -90% .. +400% and the weapon's cooldown and damage point are divided by 1 + sum,
so the research adds to a buff's bonus and does not multiply it: 0.25 with a buff of 0.40 is a divisor of 1.65.

Like [`rasd`](research-and-upgrades.md#rasd-attack-spill-distance) it has no branch in `G_ApplyUpgradeLevelDelta` and
no state on the unit: the divisor asks `G_UnitUpgradeEffectBonus(unit, rats)` at each swing, which reads the owner's
researched level of every upgrade the unit lists under Upgrades Used (Base, plus Mod per further level, from any of
the four slots). So it holds for units that exist when the research completes, units trained later, a unit changing
hands, a morph, a loaded game and `SetPlayerTechResearched` lowering the level, with nothing to save or rebase. A
swing in progress keeps the cooldown it started with.

Not changed: the info panel's attack-speed word ("Fast", "Average") is worked out from the weapon's own cooldown and
does not follow any attack-speed bonus, this one included. No 1.29.2 capture or data says whether retail's word
follows such bonuses, so it is left until one does
([the selected-unit panel](economy-and-unit-presentation.md#selected-unit-damage-blocks)).

## `rart` armor type

`rart` is "Armor Type" in `Units\UpgradeEffectMetaData.slk`: one Base row `uart`, type `defenseTypeInt`, no Mod
row; the World Editor calls the value "New Defense Type". 1.29.2 has one user, the same row in both games:

| Upgrade | Row | Units (`defType`) | Result |
|---|---|---|---|
| Reinforced Defenses `Rorb` | `effect1=rart base1=1` | Burrow `otrb`, Watch Tower `owtw`, `ocbw` (all `large`) | Fortified: Piercing deals 0.35 instead of 1.00, Siege 1.50 instead of 1.00 |

Its tooltip is "Upgrades Burrows and Watch Towers so that they have Fortified armor." The effect was not read at all
before: the buildings stayed Heavy.

### What the number means

The data does not agree with itself, so this is the reading that was chosen and why:

| Source | Says |
|---|---|
| `UI\UnitEditorData.txt` `[defenseTypeInt]` | 0 Small, 1 Medium, 2 Large, 3 Fortified, 4 Normal, 5 Hero, 6 Divine, 7 Unarmored: the order of the `DamageBonus*` columns in `Units\MiscGame.txt` and of `unitState_t.defense_type` |
| `Rorb`'s row | 1, which that list reads as "Medium" |
| `Rorb`'s tooltip | Fortified, which is 3 |
| `Rorb`'s users in `Units\UnitBalance.slk` | all three are `large`, which is 2 |

The game **adds the number to the unit's defense index**: large 2 + 1 = fort 3. That is the one reading under which
the stored 1, the three users and the tooltip agree; "the new type is entry 1 of the list" gives Medium and
contradicts the tooltip. A Hive Workshop thread ("'Defense Type Change' Upgrade + Damage", thread 292063) reports the
same from in-game tests: the effect adds an integer to the old armor type instead of setting the type the editor
shows. The thread was read only through a search engine's summary, not in full.

Only large + 1 is confirmed by retail data. For any other pair the addition is what is applied; a sum below Small or
past Unarmored is held to the order and logged (`rart: <unit> defense type <n> held to the order`), because what
1.29.2 does there has not been measured.

### Where it is applied

`G_StepDefenseType` (`g_building.c`), from the `rart` branch of `G_ApplyUpgradeLevelDelta`, adds
`base * ((new_level > 0) - (old_level > 0))` to `unitState_t.defense_type`: the Base once while the upgrade is
researched at any level, taken away again at level 0. `defense_type` was already a saved field
(`TF(unitState_t, defense_type, F_INT)` in `g_save.c`), so the save format does not change. The paths of every other
delta carry it:

- units that exist when the research completes (`G_ApplyTechLevelToOwnedUnits`) and units built later
  (`SP_SpawnUnit` sets the type's own `defType`, then `G_ApplyPlayerUpgradesToUnit`);
- a unit changing hands (`G_RebasePlayerUpgradesOnUnit`) and `SetPlayerTechResearched` lowering the level;
- a morph: `G_TransformUnitType` respawns the unit as its new type, which has that type's `defType` and research.

Everything that reads a unit's armor type reads that field: the attack and script damage multipliers
(`G_AttackTypeDamageMultiplier` in `skills/s_attack.c`), the per-armor damage of `S_HumanAttackDamage` and Fan of
Knives, `BlzGetUnitIntegerField` (`udty`), and the info panel. The panel's
armor icon read the unit type's `defType` before and kept the Heavy icon while its tooltip said Fortified;
`InfoPanelArmorType` (`hud/hud_infopanel.c`) now names the icon from the unit's own type, which also gives an
uprooted Ancient the icon of the armor it has.

Not covered: an Ancient's Root sets `defense_type` outright when it roots and uproots
(`skills/s_utility_abilities.c`) and would drop a researched step. No stock Ancient lists a `rart` upgrade.

## `raud`, `rauv` and `rlum`: War Drums, Ultravision and lumber

The three are read where their value is used, like `rasd` and `rats`: no branch in `G_ApplyUpgradeLevelDelta`, no
state on the unit, nothing saved, and they hold for units that exist when the research completes, units trained
later, a change of owner, a morph, a loaded game and `SetPlayerTechResearched` lowering the level. Each reads the
owner's researched level of every upgrade the unit lists under Upgrades Used, from any of the four slots, through
one walk in `g_building.c` (`G_UnitUpgradeEffectSum`) with three entries: `G_UnitUpgradeEffectBonus` (the sum of
Base + Mod per further level), `G_UnitUpgradeAbilityBonus` (the same, only slots whose `code` names a given
ability) and `G_UnitHasUpgradeEffect` (whether a researched slot holds the effect at all). Before this, all three
researches completed and changed nothing.

1.29.2 rows (the same in Reign of Chaos and The Frozen Throne):

| Effect | Metadata (`UpgradeEffectMetaData.slk`, `WorldEditStrings.txt`) | Upgrade | Row | Tooltip |
|---|---|---|---|---|
| `raud` | `audb`/`audm`, `unreal`, "Aura Data Bonus" (comment "Aura Radius") | Upgraded War Drums `Rwdm` | `effect1=raud base1=0.1 mod1=0.1 code1=Aakb`, one level | "Increases the damage bonus that the War Drums aura on the Kodo Beast gives." |
| `rauv` | no metadata row; the effect's editor name is "Add Ultravision" | Glyph of Ultravision `Rguv` | `effect1=rauv`, no Base or Mod, one level | none (a Name only, `NeutralUpgradeStrings.txt`) |
| `rlum` | `lumb`/`lumm`, `int`, "Lumber Harvest Bonus" | Improved and Advanced Lumber Harvesting `Rhlh` | `effect1=rlum base1=10 mod1=10`, two levels | "Increases the amount of lumber that Peasants can carry by 10", then "Further increases ... by 10" |

### `raud` War Drums

`Aakb` has one level, `DataA1=0.1` (the damage bonus), `Area1=900`; the Kodo Beast `okod` lists `Rwdm`. The
research's number is **added to the aura's DataA** for auras whose source's owner researched it, so War Drums gives
0.1 + 0.1 = 0.2: the tooltip says the bonus goes up, the ability has no second level to raise, and the row's 0.1
is the same unit as DataA. `aura_upgrade_bonus` (`skills/s_hero_passives.c`) adds `G_UnitUpgradeAbilityBonus(source,
raud, alias)` to DataA in both of `hero_aura_bonus`'s paths (friendly auras and Slow Aura), so the bonus belongs to
the Kodo, not to the unit standing in its aura. The upgrade's `code` must be the aura's own rawcode (an alias of
`Aakb` with another id needs its own upgrade). Recipients see the change at the aura's next 2 s refresh
(`AURA_UPDATE_MS`), as with any aura change. DataB and later fields are not raised; no stock row says what `raud`
does to them. The aura's buff art is unchanged.

### `rauv` Ultravision

Units have day and night sight from `Units\UnitBalance.slk` `sight`/`nsight` (an Archer `earc` 1400 and 800).
`G_FowEntitySightRadius` (`g_fow.c`) returns the day radius at night for a unit with `G_UnitHasUpgradeEffect(unit,
rauv)`. `Rguv` is in the Upgrades Used of most stock units of all four races, the Scout, Guard and Cannon Towers (`hwat`,
`hwt2`, `hwt3`) among them; the effect follows that list, so a listed tower gets it too (the Night Elf research
`Reuv`, whose row holds no effect and which `g_fow.c` reads by its id, skips buildings). Neither is true sight.

### `rlum` lumber per trip

A worker's lumber per trip is DataB of its harvest ability (`Ahar` 10 for the Peasant `hpea`, which lists `Rhlh`;
`Ahrl` 20 for the Ghoul). `harvest_lumber_tuning` (`skills/s_harvest_lumber.c`) adds `G_UnitUpgradeEffectBonus(unit,
rlum)` to that capacity: 10 + 10 = 20 after Improved and 10 + 20 = 30 after Advanced Lumber Harvesting, which is
level 2 of the same `Rhlh` row (no other stock row uses `rlum`). It is asked at each chop and at the end of each
swing, so a worker already on a trip fills up to the new capacity. Wisps (`Awha`) have their own tuning, which does not
read `rlum`; no stock Wisp lists an upgrade with it.

## Checks

`wc3_upgrade_aura_sight_lumber.*` in `games/warcraft-3/game/tests/t_upgrade_aura_sight_lumber.c`
(`python3 tools/oww.py test wc3-engine 'wc3_upgrade_aura_sight_lumber.*'`): from stock-shaped rows, a Kodo's War
Drums bonus to a Grunt before and after `Rwdm` (0.1, 0.2), for the Kodo that stands and one trained later, another
player's Kodo and the level taken away; an Archer's fog reveal at night 1100 away before and after `Rguv`, the
Archer trained later and a unit that does not list it; a Peasant's lumber per trip through Harvest's swing and
cooldown moves at level 0, 1 and 2 of `Rhlh` (10, 20, 30); and a non-stock upgrade with the three effects in slots
2-4 at two levels, a `raud` naming another ability and another player's research.

`wc3_upgrade_speed_armor.*` in `games/warcraft-3/game/tests/t_upgrade_speed_armor.c` (`python3 tools/oww.py test
wc3-engine 'wc3_upgrade_speed_armor.*'`): a Ghoul's cooldown and the time between two swings through the real
scheduler before and after `Rugf`, for a Ghoul that exists and one trained later, another player's Ghoul, and the
level lowered again; a non-stock two-level `rats` in the second slot together with Agility; a Burrow's defense type
and what Piercing and Siege take from it before and after `Rorb`, built before and after, another player's Burrow
and a building that does not list the upgrade; a non-stock `rart` of 2 on a `small` building from the third slot and
a sum past the order; and both through a saved game, a capture and a morph.

## Every effect code of 1.29.2

`Units\UpgradeData.slk` has 89 rows and 22 distinct effect codes (the same in both games), and
`Units\UpgradeEffectMetaData.slk` describes 9 more that no stock row uses. To list them again:

```sh
tools/oww.py data cat 'Units\UpgradeData.slk'
tools/oww.py data cat 'Units\UpgradeEffectMetaData.slk'
```

`mpqtool cat` prints the Reign of Chaos and the Frozen Throne table back to back; split on `^ID;`.

"Dispatcher" is `G_ApplyUpgradeLevelDelta` (`g_building.c`), which changes a unit's state when a level changes;
"live" is `G_UnitUpgradeEffectBonus`, asked where the value is used.

| Effect | Editor name | Stock users | Applied |
|---|---|---|---|
| `rarm` | defense upgrade bonus (no metadata row) | 11: `Rhar`, `Rhac`, `Rhla`, `Roar`, `Ruar`, `Rucr`, `Rema`, `Rerh`, `Renb`, `Rgfo`, `Rnam` | dispatcher: `defUp` per level |
| `rart` | Armor Type | `Rorb` | dispatcher, [above](#rart-armor-type) |
| `rasd` | Attack Spill Distance | `Rhhb`, `Repb` | live, at a projectile's launch |
| `raud` | Aura Data Bonus (with an ability code) | `Rwdm` (0.1, `Aakb`) | live, added to the named aura's DataA, [above](#raud-war-drums) |
| `rauv` | Add Ultravision (no metadata row) | `Rguv` | live, in the fog's sight radius, [above](#rauv-ultravision) |
| `ratd` | Attack Dice | 19 (the weapon and caster upgrades) | dispatcher |
| `ratr` | Attack Range | `Rhri`, `Reib` | dispatcher |
| `rats` | Attack Speed | `Rugf` | live, [above](#rats-attack-speed) |
| `ratx` | Attack Damage | `Robs`, `Remk` | dispatcher |
| `renw` | Enable Weapons | `Rhgb`, `Recb`, `Repb` | dispatcher |
| `rhpo` | Hit Points % | `Rhac`, `Rgfo` | dispatcher |
| `rhpr` | Hit Point Regeneration | `Rotr` | dispatcher |
| `rhpx` | Hit Points | 12 | dispatcher |
| `rlum` | Lumber Harvest Bonus | `Rhlh` (10, +10) | live, added to the harvest ability's lumber per trip, [above](#rlum-lumber-per-trip) |
| `rlev` | Spell Level | `Rusm` (`Arai`) | dispatcher; the other ability researches are gated by the ability profile's `Requires` ([ability research gates](research-and-upgrades.md#ability-research-gates)) |
| `rmnr` | Mana Regen | 11 (the caster trainings, `Rews`) | dispatcher |
| `rmnx` | Mana Points | 11 | dispatcher for units, live for heroes |
| `rmvx` | Movement Speed | `Rugf`, `Renb` | dispatcher |
| `rrai` | Raise Dead Duration | `Rusl` | live, when a skeleton is raised (`skills/s_undead_abilities.c`) |
| `rtma` | Tech Max Allowed (a unit type and +1 or -1) | `Rhrt`, `Robk` | as a pair: the type with +1 is replaced in place by the type with -1 when the level first rises above 0 (`G_ApplyTechLevelToOwnedUnits`) |
| `ratc` | Attack Target Count | `Remg` (1) | **not as an effect.** Upgraded Moon Glaive works through its upgrade id (`G_MoonGlaiveResearchLevel`, [Moon Glaive](moon-glaive.md)); the row's number is not read, and another upgrade with `ratc` does nothing |
| `rspi` | Spiked Barricade Damage | `Rosp` (4, +6) | **not as an effect.** Spiked Barricades works through its upgrade id and reads the row's Base and Mod from whichever slot holds positive ones (the Spiked Barricades section of [Research and upgrades](research-and-upgrades.md)) |

Making `ratc` and `rspi` effect-driven is left for a change of its own. `ratc` would be one line in
`S_MoonGlaiveAttack` (`total += G_UnitUpgradeEffectBonus(attacker, ratc)`), but the Moon Glaive tests in
`t_spell.c` and `t_building.c` research `Remg` against the generated fixture, which has no `UpgradeData.slk`, so they
pass today only because the id is read; they need a `Remg` row first. `rspi` is tied to `Rosp` in three places: the
holder check (`G_SpikedBarricadesResearchLevel`), the `rlev` rank of `Aspi` in `G_ApplyUpgradeLevelDelta` and the
post-1.31 `wc3_spiked_barricades_modern` switch.

Described by the metadata and used by no stock row, so only a map's own upgrade can hold them:

| Effect | Editor name | Applied |
|---|---|---|
| `rmov` | Movement Speed % | dispatcher |
| `rman` | Mana Points % | no |
| `rsig` | Sight Range | no |
| `radl` | Attack Damage Loss | no |
| `rmin` | Gold Harvest | no |
| `rent` | Entangle Gold Amount | no |
| `rasr` | Attack Spill Radius | no |
| `rroo`, `ruro` | Rooted Weapons, and the uprooted ones | no |

An effect the game does not apply is not logged when its research completes.
