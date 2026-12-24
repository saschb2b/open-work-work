# Warcraft III Research And Upgrades

Open Work Work models Warcraft III research as player-owned techtree state started by
a producer building. A Blacksmith only supplies the research command and queue;
a completed upgrade belongs to the player and survives the researching building.

## Reference behavior

The implementation here was checked against a WarsmashModEngine `main` snapshot
dated 2026-08-31. The relevant Warsmash paths are
`CAbilityQueue` / `CUnit` / `CPlayer` for research ownership and queueing,
`CUpgradeData` / `CUpgradeType` / `CUpgradeEffectAttackDice` /
`CUpgradeEffectDefenseUpgradeBonus` / `CUpgradeEffectAttackRange` /
`CUpgradeEffectHitPoints` / `CUpgradeEffectSpellLevel` for `UpgradeData.slk` and
the implemented effects,
and `MeleeUI` for attack/armor status-icon family selection.

The effect and status-icon behavior documented below is Warsmash-specific where
stated; remaining retail-parity gaps stay listed under **Intentionally unresolved**
rather than being filled with guessed behavior.

## Data sources

The runtime reads upgrade metadata from `Units\UpgradeData.slk`:

- `maxlevel`
- `goldbase` / `goldmod`
- `lumberbase` / `lumbermod`
- `timebase` / `timemod`
- `class`
- `inherit`
- the four `effect`, `base`, `mod`, and `code` slots (`effect`/`code` are
  stored as FOURCCs)

Orc Pillage uses stock research `Ropg` to unlock the passive `Asal` ability
for units listing `Ropg` under Upgrades Used. This gate comes from the
ability profile (`[Asal] Requires=Ropg`, [below](#ability-research-gates)); direct
`Asal`-family custom aliases whose profile names no research remain independently usable.
See [Pillage](pillage.md) for damage and income behaviour.

Buildings expose upgrades through the `Researches` (`ures`) field already parsed
into `UnitProfile_t.researches`. Unit types opt into completed upgrade effects
through `UnitBalance.upgrades` (`upgrades` / Upgrades Used).

The race `*UpgradeFunc.txt` and `*UpgradeStrings.txt` tables remain authoritative
for research art, button positions, names, tooltips, hotkeys, and per-level
requirements.

## Research availability

For upgrade rawcode `U`, the next level is:

```text
player.researched[U] + 1
```

The research command is hidden when:

- the next level exceeds `UpgradeData.maxlevel`;
- `SetPlayerTechMaxAllowed` restricts the player below that level; or
- the same upgrade is already in progress for that player.

Per-level `Requires` and `Requiresamount` fields disable the command until the
requirements are satisfied. Level 1 uses the unsuffixed fields; level 2 uses
`Requires1` / `Requiresamount1`, level 3 uses `Requires2` /
`Requiresamount2`, matching Warcraft object-data convention.

Costs are:

```text
gold   = goldbase   + goldmod   * (level - 1)
lumber = lumberbase + lumbermod * (level - 1)
time   = timebase   + timemod   * (level - 1)
```

Gold and lumber are charged when the research is accepted. The command-card
tooltip uses the same next-level calculation and the ordinary Warcraft tooltip
resource row, so research buttons show gold/lumber icons and costs exactly like
training buttons. Because the next level is player-owned state, command-bar
serialization must set the current UI client before formatting those tooltips.

## Production queue

Research shares the existing seven-entry producer queue with training and Hero
revival. A queued research item is a lightweight hidden server entity carrying
only the upgrade rawcode, level, exact charged resources, duration, and elapsed
progress.

Only the queue head advances. Research does not reserve Food Used. The building
uses the same production think path as unit training, so a building that can
both train and research preserves the authored queue order instead of running a
second independent timer.

The selected-building info panel shows:

```text
RESEARCHING
```

for an active research head, uses the level-specific upgrade `Art`, and drives
the existing progress bar from simulation progress.

Cancelling a queued research item:

- removes it from the shared queue;
- refunds the exact gold/lumber charged for that item;
- clears the player's in-progress marker; and
- activates the next queue head.

Producer destruction uses the same queue cancellation path, so unfinished
research is cancelled/refunded while completed research remains on the player.

## Completion and player state

Research, training and a structure upgrade finish exactly their time after they start, as in 1.29.2 (#1720):
started at 1.00, a 60 s research ends at 61.00, a Town Hall's 15 s Peasant at 16.00, Town Hall -> Keep (140 s) at
141.00 and Barracks Footmen at 21.00, 41.00 and 61.00. Two things made them a tick off:

- **The start frame.** An order (a player's click, a JASS timer) runs before the producer's think in the same frame,
  so the first item of an empty queue gained a step in the frame it was queued and finished one tick early. It now
  gains its first step on the tick after: a trainee while its `spawn_time` is the current time, a research or an
  in-place upgrade while `research_t.started` is (set when queued or begun; save version 249). An item that follows
  another starts inside the producer's think, after that tick's step, so it needs no check.
- **Float rounding.** Each tick adds a float step, and 600 x 0.1f sums to just under 60. `G_ProductionDue`
  (`games/warcraft-3/game/units/production_tick.h`) allows half a step of slack.

Both live in `ai_train_build` (`skills/s_train.c`) and `G_RunBuildingUpgradeFrame` (`units/g_building.c`); tests in
`games/warcraft-3/game/tests/t_production_finish_tick.c` run each case on advancing time. A test that calls the think
directly advances `level.time` between calls, as the frame loop does. Hero revival (`revival->progress`) still
compares plainly; its finish time is not measured.

Completion clears the in-progress marker and sets the player's researched level
to the level carried by the queue item. The command card is invalidated so the
next level (or no button at maximum level) becomes visible immediately.

The local player also receives the upgrade-complete text and the active race
skin's `ResearchComplete` UI sound when those presentation resources are
available.

`SetPlayerTechResearched` and `AddPlayerTechResearched` use the same stat-effect
path as normal completion. Scripted tech changes therefore update live unit
stats rather than only changing the integer queried by JASS/AI.

`SetPlayerTechResearched` holds an upgrade at its `maxlevel` (`api_player.h`): 1.29.2 left a Sorceress at Sorceress
Adept Training 2's 405 life and 400 mana when a script set the two-level upgrade to 3, and Marksmanship at level 1
for 2 and 3 (`tools/parity/probes/combat-upgrades.j`, #1805). A tech without levels (a unit type) is set as given.
`AddPlayerTechResearched` past the maximum was not measured and is not held.

## Lowering research

`BlzDecPlayerTechResearched(p, techid, n)` (1.29.2) is `G_AddPlayerTechResearched(client, techid, -n)` in
`api_player.h`, not a path of its own. The researched level becomes `max(0, level - n)`; `n = 0` changes nothing,
and a negative `n` raises the level as `AddPlayerTechResearched` would (TODO: retail's handling of a negative count
is unverified). Tower-defense maps call it when a round resets.

What the lower level takes back is what `G_ApplyTechLevelToOwnedUnits(client, techid, old, new)` applies on the way
up, with `old > new`:

- every effect in [Runtime stat effects](#runtime-stat-effects) on each owned unit listing the upgrade under
  Upgrades Used: `ratx`/`ratd` damage and dice, `ratr` range, `rarm` armor, `rhpx`/`rhpo`/`rhpr` hit points and
  regeneration, `rmvx`/`rmov` speed, `rmnx`/`rmnr` mana, `rlev` ability rank (back to 1 at level 0), `renw`
  enabled attacks (back to the type's `weapsOn` at level 0), `rart` armor type (back to the type's `defType`);
  `rasd` spill distance and `rats` attack speed are read from the live level at each launch or swing and need no
  delta;
- the Backpack inventory refresh and the Magic Sentry presentation, which follow the player's tech;
- requirements: per-level `Requires`, ability research gates and unit/building requirements all read the live
  level, and `G_InvalidateCommands` rebuilds the command card, so a research or ability the level had unlocked is
  disabled again;
- the offer: the research button shows `researched + 1` again, at that level's gold, lumber and time.

Not taken back:

- `rtma` unit transforms run only when the level first rises above 0; lowering to 0 does not turn the transformed
  units back (TODO: retail unverified).
- A research already in the queue keeps the level it was queued for, and completing it sets that level even if a
  decrement lowered the researched level meanwhile (TODO: retail unverified).

`wc3_tech_decrement.*` in `games/warcraft-3/game/tests/t_tech_decrement.c` researches a non-stock `R000` twice
through the producer queue and `G_RunEntities`, lowers it by 1 and then past 0 from JASS, and checks
`GetPlayerTechCount`/`GetPlayerTechResearched`, a unit's damage, the offered level and its cost, the follow-up
research `R001` that requires it, and the price of researching it again.


## JASS research lifecycle events

A research publishes both the player-unit and unit-scoped start events when it starts:

```text
EVENT_PLAYER_UNIT_RESEARCH_START
EVENT_UNIT_RESEARCH_START
```

This happens at the order when the queue was empty, and otherwise when the item before it finishes or the head is
cancelled. Trained units do the same with `*_TRAIN_START` (`ProductionStarted` in `skills/s_train.c`). In 1.29.2,
`tools/parity/probes/econ-production.j` shows this timing: three Footmen queued at 1 s give train-start at 1, 21 and
41 s, and Rhme then Rhar give research-start at 1 and 61 s (#1678). Sacrifice results and Hero revivals keep their
own events.

Cancelling a queued research item publishes the matching `*_RESEARCH_CANCEL`
events, and completion publishes the matching `*_RESEARCH_FINISH` events.  The
triggering/researching unit is always the producer building, so
`GetTriggerUnit()` and `GetResearchingUnit()` resolve to that building.
`GetResearched()` returns the exact upgrade rawcode carried by the research
queue item.

Do not recover `GetResearched()` from the producer's current queue head.  Event
delivery is deferred, and cancel/finish removes and frees that queue item before
the JASS callback may run.  `GAMEEVENT.value` therefore carries the rawcode as a
scalar event payload into `JASSCONTEXT.eventValue`.  This also makes the payload
stable if another queue item becomes active before the callback executes.

The scalar payload is part of save/load state: unread game events serialize it,
and sleeping JASS callbacks snapshot it with the coroutine context.  Save format
14 pairs this with JASS snapshot format 3.

The Prologue02 tutorial depends on this contract at the War Mill lesson: its
`Trig_U2_ClickUpgrade_Done` trigger registers
`EVENT_PLAYER_UNIT_RESEARCH_START` and advances only when clicking an upgrade
produces the research-start callback.

**Night Elf Moon Glaive (`Remg`)** is a weapon-chain upgrade rather than a stat modifier.
The Huntress retains one pre-research bounce and gains a second when the owning
player completes `Remg`; see [Moon Glaive](moon-glaive.md) for the weapon data,
research ownership and remaining projectile-presentation limitations.

## Runtime stat effects

This implementation enables the upgrade effect codes whose behavior is
supported by the verified Warsmash effect implementations. Effects remain driven by
`UpgradeData.slk` plus each unit type's `Upgrades Used` list; Human Barracks
research such as Long Rifles and Animal War Training does not use unit-rawcode
special cases.

`rats` (attack speed, Ghoul Frenzy), `rart` (armor type, Reinforced Defenses), `raud` (Upgraded War Drums), `rauv`
(Glyph of Ultravision) and `rlum` (Improved and Advanced Lumber Harvesting) are on a page of their own with the
table of every effect code: [Research effects](research-effect-coverage.md).

### `ratx` — flat attack damage

For an affected runtime attack, each level's effect value is:

```text
base + mod * (level - 1)
```

Changing level applies only the old/new delta to `damageBase` and records the
same delta in `permanentDamageBonus`. The ledger keeps the research bonus intact
when Hero primary-attribute recomputation rebuilds base attack damage.

### `ratd` — attack dice

For an affected unit, each level's effect value is:

```text
base + mod * (level - 1)
```

Changing level applies only the difference between the old and new value to
runtime attack dice. This avoids stacking the full new level on top of the old
one and preserves unrelated Hero/item damage modifiers.

### `rarm` — defense upgrade bonus

Armor follows the Warcraft unit type's `defUp` / `armorPerUpgrade` value:

```text
upgrade armor = armorPerUpgrade * researched level
```

Changing level applies the delta between old and new levels to both
`edict_t.permanent_armor_bonus` and `edict_t.armor_value`. Hero Agility recomputation rebuilds base armor plus this persistent ledger, so researched armor is not lost when attributes change.

### `rmvx` / `rmov` — movement speed (Nature's Blessing, `Renb`)

These are UpgradeData effects, not ability status/buff multipliers. A unit only
receives the effect when its own `UnitBalance.upgrades` (Upgrades Used) includes
the researched rawcode. The stock Night Elf `Renb` upgrade can therefore affect
Ancients and Force of Nature Treants without special-casing their unit IDs.
The data controls the amount; `rmvx` is an integer flat speed delta and `rmov`
is a rounded percentage of the *authored unit type's base speed*:

```text
rmvx(level) = int(base + mod * (level - 1))
rmov(level) = round(UnitBalance.speed * (base + mod * (level - 1)))
```

Research-level zero contributes zero. Tech level changes apply only the
new-minus-old contribution to `unitinfo.MoveSpeed`. This is the mutable stat
consumed by `skills/s_move.c::unit_effective_speed()` and displayed in unit
information; it is **not** the same as a timed slow/haste status modifier.
Root/Uproot does not change the authored base speed or reinitialize this field:
rooted Ancients still cannot move (`AI_IMMOBILE` / `MOVETYPE_NONE`), while
uprooted Ancients retain the researched movement bonus. Each unit's authored
`armorPerUpgrade` continues to determine the `rarm` armor bonus (including the
Ancient Protector's smaller gain).

`G_ApplyPlayerUpgradesToUnit` applies completed research to freshly spawned or
transformed units. `G_RebasePlayerUpgradesOnUnit` exchanges old/new owner tech
contributions during `G_SetUnitPlayer`, so captured units do not keep the
previous owner's upgrade. The same delta path covers JASS tech changes and
research completion. Speed stays in the existing saved `unitinfo` structure;
no new save field or wire field is needed.

**Fixture verification**: `wc3_building.natures_blessing_applies_armor_and_flat_speed_to_existing_and_future_units`,
`wc3_building.movement_percent_upgrade_is_based_on_authored_speed_not_current_speed`,
and `wc3_building.captured_ancient_exchanges_player_research_modifiers` exercise
non-stock data, level transitions, eligible/non-eligible units, root immobility
and captures. The existing `G_TransformUnitType` path calls `SP_SpawnUnit`,
which applies the target type's researched upgrades. Both codes consume the
standard UpgradeData effect/base/mod columns, common to RoC and TFT; this patch
does not add data schema columns. The focused fixtures passed during review;
run `make test` for the required full-suite verification.

### `ratr` — attack range

For each authored runtime attack, the level value is:

```text
base + mod * (level - 1)
```

Changing level applies only the old/new delta to `unitAttack_t.range`. Both
Attack 1 and Attack 2 receive the effect when that runtime attack exists. This
matches Warsmash's `CUpgradeEffectAttackRange` contract and lets upgrades such
as Human Long Rifles (`Rhri`) flow through the ordinary player-tech path. The
combat behavior already queries the mutable runtime range, so existing and
newly trained affected units use the researched distance without replacing the
unit type.

### Night Elf Improved Bows (`Reib`) and Marksmanship (`Remk`)

Both upgrades are researched at the Ancient of War. The player-wide tech is
applied to eligible Archers and Hippogryph Riders because their unit types list
the upgrade in `UnitBalance.upgrades` (`Upgrades Used`); it is not a global bonus
for every Night Elf attack. The completed research applies to existing units and
new spawns, including Hippogryph Riders created by mounting an Archer. Standard
Huntresses do not receive either upgrade.

- `Reib` uses `ratr`: increases the runtime weapon range of eligible attack
  slots. The usual +200 Warcraft world-unit effect is supplied by the upgrade
  row, not hard-coded. Unit-target attack/chase checks use the updated runtime
  weapon range. `uacq` (automatic acquisition range) is a **separate** authored
  statistic and is not changed by this research; automatic scanning remains
  bounded by the existing acquisition setting.
- `Remk` uses `ratx`: increases the runtime damage base of eligible attack
  slots, and the permanent attack-damage ledger keeps it consistent with other
  buffs and modifiers. The currently common +4 and older +3 values are
  resolved from the loaded `UpgradeData.slk`, not assumed by the engine.
- Both are independent player-owned technologies: ordinary research completion
  and JASS `SetPlayerTechResearched`/`AddPlayerTechResearched` use the same delta
  path. Removing either bonus does not remove the other; unresearched units
  remain unchanged. Costs, prerequisites and duration are controlled by the
  loaded upgrade/command data rather than these gameplay effect handlers.

Regression coverage is in `games/warcraft-3/game/tests/t_building.c`, using
fixture `Reib`/`Remk` rows and the real research queue plus runtime stat path.

### `rhpx` — maximum hit points

The authored level value uses the same `base + mod * (level - 1)` rule and is
added to maximum life. When the maximum changes, current life keeps the same
percentage of maximum life, matching Warsmash's relative max-life adjustment.

`edict_t.permanent_health_bonus` records the research-owned contribution so a
later Hero primary-attribute recomputation cannot discard it. Existing owned
units and future units use the same generic upgrade application path. Human
Animal War Training (`Rhan`) therefore works for every affected unit type that
lists that upgrade in `Upgrades Used`, rather than through a Knight-only table.

### `rhpo` — maximum hit points as a share of the type's own

`rhpo` (1.29.2's `CUpgradeHitPoints`) goes through the same path as `rhpx`, with the level value taken as a fraction
of the unit type's authored hit points (`UnitBalance.maxHealth`, the map's `uhpm` when it sets one), never of the
current maximum:

```text
rhpo(level) = UnitBalance.maxHealth * (base + mod * (level - 1))
```

Stock users are buildings: Imbued Masonry (`Rhac`, 0.1 + 0.1 a level) and Glyph of Fortification (`Rgfo`, 0.2 +
0.2), each next to an `rarm` whose amount is the building's `defUp`. Both stack on the base, so X Hero Siege 3.12's
castle (`hcas` with 10000 hit points and 20 armor; its script researches both at level 3 for the castle's player)
has 10000 × (1 + 0.3 + 0.6) = 19000 hit points and 26 armor. Before `rhpo` was read it kept 10000 and fell about 8
game minutes in, although a trace of every hit on it matched 1.29.2's numbers (Kel'Thuzad's 275 + 1d4 Pierce × 0.35
Fortified × 0.391 for 26 armor = 38). TODO: whether retail rounds a fractional share (an Arcane Vault's 485 × 0.1)
has not been measured; the engine keeps the fraction.

`wc3_upgrade_hit_points.*` in `games/warcraft-3/game/tests/t_upgrade_hit_points.c` researches stock-shaped `Rhac`
and `Rgfo` on that castle, lowers them again and places a second castle later, and checks a non-stock `Rhp9` row
against a maximum another bonus had already raised.

### `renw` enabled attacks

`renw` is "Enable Weapons" in `Units\UpgradeEffectMetaData.slk`: type `attackBits`, 0 to 3, the type of
`UnitWeapons.weapsOn`, with a Base row and no Mod row (as `rart`, `rroo`, `ruro` and `rtma` have). The value is a `weapsOn` mask (1 = attack 1,
2 = attack 2, 3 = both) that **replaces** the unit type's own while the upgrade is researched; it is not added to it
and does not grow with the level. 1.29.2 has three users, the same rows in Reign of Chaos and The Frozen Throne:

| Upgrade | Row | Unit (`weapsOn`) | Result |
|---|---|---|---|
| Flying Machine Bombs `Rhgb` | `effect1=renw base1=3` | Flying Machine `hgyr` (1): attack 1 `air`, attack 2 `ground,structure,debris,item,ward` | bombs ground units and buildings as well |
| Corrosive Breath `Recb` | `effect1=renw base1=3` | Chimaera `echm` (2): attack 1 siege on `structure,debris` at 850, attack 2 the magic splash, which lists structures too | attack 1 is chosen against a building, attack 2 against the rest |
| Impaling Bolt `Repb` | `effect2=renw base2=2` | Glaive Thrower `ebal` (1): two identical `aline` attacks, attack 2 with `tree` | attack 2 instead of attack 1 |

`Repb` is why the value is read as the new mask: 2 on a unit with 1 would be 3 if the bits were added, and the two
3s would not need to be 3. No stock row tells the two readings apart by what a player sees (the Glaive Thrower's
attacks differ only in `tree`), so "replace" rests on the field's type and on how the rows are written.

`G_ApplyUpgradeLevelDelta` stores the mask in `unitState_t.weaps_on` as `WC3_WEAPS_ON_SET | mask`; the marker bit
keeps a researched mask of 0 (no attacks) apart from "not researched", which is 0. `S_UnitAttackSlotEnabled`, the one
function every attack check, target choice, the AI and the HUD ask for an attack slot, reads it in place of
`UnitWeapons.attacksEnabled`; War Club, Root and Cyclone still override it there as before. It goes through the
ordinary delta path, so it holds for units that exist when the research completes, for units built later
(`G_ApplyPlayerUpgradesToUnit` at spawn), for a unit changing hands (`G_RebasePlayerUpgradesOnUnit`) and for
`SetPlayerTechResearched` lowering the level, which gives the type's own mask back. `G_TransformUnitType` clears it
with the other research-owned state before the new type's upgrades apply. It is saved with the unit (save version
178). With two `renw` upgrades on one unit the last one applied wins and lowering either clears the mask; no stock
unit has two.

The mask itself is `S_UnitWeaponsOn` (`skills/s_attack.c`): the type's `weapsOn`, replaced by the research, by War
Club or by an Ancient's form. `S_UnitAttackSlotEnabled` is that mask less the passing gates (Cloud, an Ancient
rooting or uprooting), and the selected-unit info panel reads the same mask, so the panel shows one damage block per
attack combat can use: a Flying Machine shows one block before Bombs and two after (the second with attack 2's
damage, range and speed), and a Chimaera shows only its breath (attack 2) in the first block until Corrosive Breath
puts the siege attack before it. Details are in
[the selected-unit panel](economy-and-unit-presentation.md#selected-unit-damage-blocks).

`G_StructureGrantsKillXP` and the SC2API unit data still read the type's mask.

`wc3_upgrade_enable_weapons.*` in `games/warcraft-3/game/tests/t_upgrade_enable_weapons.c` spawns units from
stock-shaped `hgyr`, `echm` and `ebal` rows and researches the three upgrades, plus a non-stock mask of 1 in the
third effect slot on a unit with both attacks; it covers a unit built after the research, the other player's units,
lowering the level, a save round trip, a change of owner and a morph.

### `rasd` attack spill distance

`rasd` is "Attack Spill Distance" in `Units\UpgradeEffectMetaData.slk` (Base `asdb` and Mod `asdm`, both `int`; the
World Editor calls it "Attack Spill Distance Bonus"). The value is added to `UnitWeapons.spillDist1/2` of the unit's
line weapons (`weapTp` `aline` and `mline`): how far the damage goes on behind the unit that was hit
([Line weapons](attack-damage.md#line-weapons)). 1.29.2 has two users, the same rows in Reign of Chaos and The
Frozen Throne, and both units' own `spillDist` is 0, so the research is the whole distance:

| Upgrade | Row | Unit | Result |
|---|---|---|---|
| Storm Hammers `Rhhb` | `effect1=rasd base1=200` | Gryphon Rider `hgry`, attack 1 `mline` | the hammer goes through the enemies within 200 behind its target |
| Impaling Bolt `Repb` | `effect1=rasd base1=200`, `effect2=renw base2=2` | Glaive Thrower `ebal`, `aline` | the bolt goes on 200 behind its target; `renw` moves it to attack 2, which may target trees |

The effect was not read at all before: both researches completed and nothing pierced, and the Storm Hammers branch
in `S_HumanAttackSplash` splashed inside the Gryphon Rider's `Qarea`, which its row leaves empty.

It has no branch in `G_ApplyUpgradeLevelDelta` and no state on the unit: `attack_spill_distance()`
(`skills/s_attack.c`) asks `G_UnitUpgradeEffectBonus(unit, rasd)` when a projectile launches, the same live lookup
`rmnx` uses for a hero's mana. That reads the owner's researched level of every upgrade the unit lists under
Upgrades Used, so it holds for units that exist when the research completes, units built later, a unit changing
hands, a morph, a loaded game and `SetPlayerTechResearched` lowering the level, with nothing to save or rebase. A
projectile in flight keeps the distance it launched with. `Asth`, the Storm Hammers icon ability, stays a passive
with no behavior of its own.

Not read: `rasr`, "Attack Spill Radius" (`asrb`/`asrm`), the same table's bonus to `spillRadius`. No 1.29.2 upgrade
uses it; a map's own upgrade could.

`wc3_line_weapons.*` in `games/warcraft-3/game/tests/t_line_weapons.c` covers both stock rows and a non-stock
upgrade with two levels (120, 180) in the second effect slot.

### `rlev` — ability/spell level

`rlev` uses the effect `code` as the affected ability rawcode. Matching
Warsmash, researched level `N` sets that ability to level `N + 1`; removing the
research returns it to level 1. The `base` and `mod` numeric columns are not used
by this effect.

Some Warcraft units author a research-granted command in their normal ability
list before the research completes. For those units, Open Work Work correlates the
unit's `Upgrades Used` list with any `rlev` effect targeting that command. The
command is hidden when its required upgrade level exceeds the player's maximum
allowed level; if that level is allowed but unresearched, the command remains
visible but disabled. Direct execution is rejected until the owning player has
researched the matching upgrade. Custom unit/upgrade pairs using this data contract
inherit the gate. Stock Footman Defend uses the explicit profile path below.

#### Ability research gates

Most stock dependencies are authored as gate-only upgrade rows with no effect
or target code. `checkDep` in AbilityData says that an ability checks dependencies,
but not which upgrade governs it. The link is in the ability's profile
(`Units\*AbilityFunc.txt`): `Requires` lists the techs, `Requiresamount` the level
of each by position, a missing or empty level being 1. A map edits the same pair
through the ability's `areq` / `arqa` fields (`g_ability_map.c`).
`G_UnitAuthoredAbilityResearch` (`units/ability_requires.c`) resolves valid upgrade
IDs from the profile when the ability is `checkDep` (or `Asal`, `Aesn`, `Aave`,
which retail gates without the flag). The unit's `Upgrades Used` list still controls `rlev`
effects. An explicit dependency works without membership in that list.

`Requires` may also name a unit type, which the player must own finished. The stock data
has one: `[Alam] Requires=usap`, so an Acolyte's [Sacrifice](sacrifice.md) is dark until a
Sacrificial Pit stands and lists it on hover (`input-held-cards.j`, #3368). Ours skipped
what is no upgrade. Test: `wc3_research_passive_card_slots.a_building_opens_an_ability`.

The 1.29.2 command card dims the Batrider's Liquid Fire (`Aliq`) and the
Abomination's Cannibalize (`Acn2`) and lists the required research on hover.
Their profiles name `Rolf` and `Ruac`, respectively, and their units omit those
upgrades from `Upgrades Used`. The command card uses the same research state as
cast admission. The `wc3_research_ability_buttons.*` regression also covers the
Defend tooltip, Web, Disease Cloud, and target-mode admission for Flare.

1.29.2 links 76 `checkDep` abilities this way. Until #2224 a hardcoded table
in `g_building.c` held 29 of them and the other 47 were free from the start, among
them Fragmentation Shards (`Afsh` / `Rhfs`), Ensnare (`Aens` / `Roen`), Web
(`Aweb` / `Ruwb`), Stone Form (`Astn` / `Rusf`) and Corrosive Breath (`Acor` / `Recb`).
Undead Ghoul Cannibalize (`Ruac` / `Acan`) has the same command-card and
direct-execution gate as an `rlev` dependency, but the ability does not gain a
level from the research. Fragmentation Shards' attack bonus checks
`G_UnitAbilityResearchAvailable`, as 1.29.2's unresearched Mortar Team dealt its
plain 52-64 to a Footman (#2169). Liquid Fire (`Aliq` / `Rolf`) in `S_CreepAttackOnHit` checks it too, as it worked
from the start. Corrosive Breath (`Acor` / `Recb`) does nothing at the hit at all: `Recb` opens the Chimaera's siege
attack (`renw`), and 1.29.2 puts no `Bcor`, no green cloud and no damage over time on a unit or a building, researched
or not (#3186, `corrosive-done.j`, `input-lightning-ground.j`). Test: `wc3_corrosive_breath.*`. The test fixture profiles in
`games/warcraft-3/tests/resources-src/Units/*AbilityFunc.txt` carry the retail
`Requires` of the abilities the tests gate; `t_frag_shards_research.c` covers a
non-stock link and its level.

Retail Sorceress training (`Rhst`) is an explicit stock relation that the SLKs
do not encode as an effect/code pair: `hsor` lists `Rhst` in `UnitBalance` and
`Aivs` / `Aply` are marked `checkDep`, while the `Rhst` UpgradeData row only
contains stat effects. `Aivs`, `Aply`, `Adis`, and `Ainf` all have
`AbilityData.reqLevel=0`; `checkDep=1` marks dependency checking but doesn't
encode a training tier. Their `levels=1` is the ability rank count, not a
training tier. `Rhst` and `Rhpt` have `maxlevel=2`, but their effect codes
(`rmnx`, `rmnr`, `rhpx`, `ratd`) don't name the unlocked spell.

`reqLevel` cannot safely supply this tier. Retail normal abilities such as Heal
and Defend also have `reqLevel=0`; Hero skills such as Blizzard, Water
Elemental, Flame Strike, Holy Light, and Channel have `reqLevel=1` and
`levels=3`. For Hero skills, `reqLevel` works with `levelSkip` to specify the
Hero level at which each skill rank can be learned. It is unrelated to caster
training, and map ability edits can change it through `arlv` without changing
the meaning.

The tier is in the profile instead: `[Aivs] Requires=Rhst`, `[Aply] Requires=Rhst`
with `Requiresamount=2`, `[Adis] Requires=Rhpt`, `[Ainf] Requires=Rhpt` with
`Requiresamount=2`, `[Acan] Requires=Ruac`. Dependencies also come from the parsed
`UpgradeData.effect` / `effectCode` pair when it contains `rlev`, which is read first;
descriptive comments alone do not create a dependency, and no stock rawcode is
special-cased.

`UnitBalance.upgrades` links a unit to the upgrade; `Upgrades Used` alone
doesn't name which ability each caster-training level unlocks. Human05's
Sorceress still lists `Rhst` as its training upgrade and `UnitAbilities` still
contains `Aivs` and `Aply`. Its script sets Player 1's maximum allowed `Rhst`
level to 1, so Invisibility is permitted while Polymorph is hidden.

Open Work Work uses the resolved requirement for both command-card and direct
activation checks. If the required level exceeds `GetPlayerTechMaxAllowed`,
the command is hidden. If the level is allowed but not researched, the command
stays visible and disabled. The ability is usable only while its required level
is within the current maximum and has been researched; lowering the maximum
after research hides the command and blocks direct activation. `SetPlayerAbilityAvailable`
remains a separate per-player rawcode switch that can suppress an ability
regardless of training. Unmapped owners do not use the fallback client returned
by `G_GetPlayerClientByNumber`; their research state cannot be borrowed from a
real player's slot.

Map object overrides can edit a unit's `UnitBalance.upgrades` and map ability
data is parsed from `war3map.w3a`. The ability override path applies fields
such as `alev`, `arlv`, and DataA-I, but `arlv` retains its Hero-level meaning.
A map's `war3map.w3q` gives an upgrade its own effect and code
([map upgrades](#map-upgrades-war3mapw3q)), and its `war3map.w3a` gives an ability its
own `Requires` / `Requiresamount` (`areq` / `arqa`), so a custom map authors a new
spell-to-upgrade link and its tier the way World Editor does. Do not infer links
from text fields or repurpose `reqLevel`.

### `Rosp` / `Aspi` — Orc Spiked Barricades

Spiked Barricades is a research-owned *passive retaliation*, not an attack-stat
upgrade. The War Mill exposes `Rosp` through `UnitProfile.researches`; an
eligible real building lists `Rosp` in `UnitBalance.upgrades` (Upgrades Used).
The `Rosp` technology level is stored on the owning player, independent of the
War Mill. The first researched level activates retaliation. Research level 0
leaves an authored base `Aspi` dormant when the structure lists `Rosp`.
Existing and newly built structures query that owner technology rather than
storing another permanent per-building level. Player changes and save restores
therefore do not require special technology serialization.

**Default: classic RoC/TFT.** Damage returned to a successful enemy melee
attacker is a flat 4/10/16 for levels 1/2/3. The implementation first uses
`Rosp`'s authored positive flat `effectBase` and `effectMod` pair when supplied
(4 + 6 per additional level in stock classic), then falls back to these
classic values when the row does not expose them as flat damage values. The general passive `Aspi`
on a custom unit *without* `Rosp` in Upgrades Used retains its original
ability DataA/DataB formula; `AUts` Spiked Carapace remains separate.

**Optional modern behaviour:** set `wc3_spiked_barricades_modern 1` before
loading the map (default is `0`). Modern level 1 returns `5 + 20%` of the
resolved attack damage; level 2 returns `5 + 50%`. Normal research is capped
at two levels, and level 2 costs 100 rather than 175 lumber. Research time and
per-level tech prerequisites continue to use authored data. The two stock
modern tooltips are substituted when this opt-in is enabled while loading
classic game data. This is a game/server setting and should be the same for
all players in a match. Changing it midway through a match is unsupported.

Normal damage reflection triggers only for a successfully resolved enemy
*melee* attack, by the engine's one definition of melee,
`S_AttackProfileIsMelee`: a `WPN_NORMAL` weapon, or a `WPN_INSTANT` weapon with
a range of at most 128. Retail 1.29.2 gives the Rifleman (`hrif`, range 400)
and the Flying Machine (`hgyr`, range 500) an `instant` weapon in
`Units\UnitWeapons.slk`, so the weapon type alone does not say melee; the
`AEah`, `AUts` and `Rosp` tooltips all promise the return to melee attackers
only. The same gate serves Thorns Aura, Spiked Carapace and Spiked Barricades
(`t_thorns_melee.c`). The attack resolver uses the *selected*
weapon profile, including Attack 2, not merely the attacker's first weapon.
Retaliation uses independent Thorns, Carapace and Barricades events. The
Barricades event follows the existing `S_SpellDamage` mitigation path, which
checks spell immunity and anti-magic absorption; none of these secondary damage
events recursively re-enters the attack-hit resolver. Impact reflection uses
the final `S_ResolveAttackHit` damage argument after attack-type, armor,
ability and defensive hit modifiers.

The Warcraft `SpikeBarrier.mdx` visual is attached via the generic effect
system, preferring the authored `Aspi` TargetArt when available. It is
reconciled during periodic passive-effect updates for completed living
buildings, and is removed when research, construction/unsummoning state, or
ownership no longer qualifies. Construction previews are deliberately
excluded. No new serialized edict fields are required.

Research level configuration comes from the loaded SLK, a map's `war3map.w3q`
([map upgrades](#map-upgrades-war3mapw3q)) and per-level requirements. Full art placement and rare lethal-hit/immunity
ordering should be compared with retail visual/gameplay captures.

### `rmnx` / `rmnr` — mana capacity and regeneration

`rmnx` changes maximum mana by the authored old/new level delta and moves
current mana by that same absolute delta, clamped to the new maximum. `rmnr`
records the authored regeneration delta in `mana_regen_bonus`.

For Heroes, `G_RecomputeHeroStats` reads the current `rmnx` total from the
player's researched tech and the unit's `Upgrades Used` list. Research changes
recompute that derived maximum instead of adding the delta again. This keeps
the upgrade alongside Intelligence and item mana bonuses when Hero attributes
change or a form is rebound, without another per-unit save field.

Existing owned units whose `Upgrades Used` list contains the upgrade are updated
when player tech changes. Newly spawned/trained units run the same application
path after their base/Hero stats are initialized, so they inherit research that
was completed earlier. A new unit then keeps its starting share of the larger pool
(`G_ApplyPlayerUpgradesToUnit`, #1757): 1.29.2 gave a Witch Doctor made after Adept Training level 2 (`mana0` 75 of
`manaN` 200, 400 with the training) 75 × 400 / 200 = 150, so it could not order a 200-mana Healing Ward at once
(`unit-misc-abilities.j`, "ward"). Before #1757 it started with 75 + 200 (`wc3_mana_training_start.*`). A unit that
already exists when the research finishes still gains the absolute delta; 1.29.2 is not measured there.

A morph (`G_TransformUnitType`) zeroes `mana_regen_bonus` before `SP_SpawnUnit` adds the target type's `rmnr` again,
as it does with the permanent armor and health bonuses. Before #1716 the bonus was kept, so each morph added it once
more: a Bear Form Druid of the Claw with Redc 2 regenerated 0.333 + 2 × 0.65 a second, against retail's 0.333 + 0.65.
1.29.2's rates after the turn (`unit-mana-regen.j`): Bear 0.985/s, ethereal Spirit Walker 1.84/s, Storm Crow with
Redt 2 1.315/s. `wc3_morph_mana_regen.*` tests it. `health_regen_bonus` can't be zeroed the same way, because items
(`Arel`) and JASS (`uhpr`) write to it too: the morph subtracts the source type's `rhpr` research
(`G_UnitUpgradeEffectBonus`) before it rebinds the type, and `SP_SpawnUnit` adds the target type's. Before #1891 a
Headhunter turned Berserker, both listing `Rotr`, added Troll Regeneration twice: 0.25 + 2 × 0.8 = 1.85/s, against
1.29.2's 1.05/s (`berserker-regen.j`). `wc3_morph_health_regen.*` tests it, also there and back. Mana changes at the
turn itself are #1890.

At the turn (#1890), `G_FormMana` rounds the current share to whole mana in the untrained pool, then rounds
again when reapplying the same `rmnx` bonus to the same maximum. With two ranks the pool doubles, so the result
is even. With one rank a Spirit Walker at 48.89 of 450 goes to 33 of 300, then 50 of 450. An untrained Walker
keeps its fraction. Hero forms, different pools and overcharge retain the ordinary proportional rule.

The original `morph-mana-landing.j` used 0, 50 and 150, all even, hiding the rounding. Run
`python3 tools/oww.py parity tools/parity/probes/morph-mana-fractions.j --record` for the quarter-mana sweep.
The 1.45 s Bear Form hold can end between timers. `S_CollectMorphMana` defers the regeneration step spanning
the change to the timer pass, where each side accrues at its own rate. The saved hold supplies the deadline.
At 48.90 with 50 ms left in Druid form, only 0.066 mana accrues before rounding to 48. A full 100 ms step
would round to 50. See `wc3_morph_mana_landing.*`.

The existing info panel resolves the attack/armor upgrade holder from the unit's
`Upgrades Used` list and the upgrade's `class`; it therefore displays the same
player researched level that drives these effects. The class lookup is shared
with game-side upgrade data rather than re-parsed independently by the HUD.

Upgrade families remain distinct even when they share the same `armor` class.
For the stock Human data, for example:

- `Rhar` is the heavy-unit armor family used by units such as Footmen;
- `Rhla` is the light-unit armor family used by Riflemen; and
- `Rhac` is the building armor family used by Human structures.

Researching `Rhar` therefore must not make a Rifleman's `Rhla` holder or a
building's `Rhac` holder display level 1. Each holder displays the researched
level of the rawcode actually present in that selected unit type's `Upgrades
Used` list. Units whose listed upgrades have no attack/armor class, such as the
stock Peasant list, keep those level holders hidden.

## Map upgrades (`war3map.w3q`)

A map's own upgrades, as World Editor's Object Editor and the
[map editor's Upgrades tab](../../editor/upgrades.md) write them: custom upgrades made from a
standard one, and standard ones the map changes.

| Step | Where |
|---|---|
| Read | `CM_ReadUpgrades` (`games/warcraft-3/common/world_objects.inc`, the `upgrades` reader in `games/warcraft-3/common/world_w3.c`) reads the file in the extended layout (a level and a data-pointer word in every modification, in every version) into `mapInfo_t.originalUpgrades` and `userCreatedUpgrades`; CM owns the records while the map is loaded |
| Rows | `G_SetMapUpgradeOverrides` (`units/g_upgrade_map.c`, called beside the unit and ability overrides in `g_main.c`) gives each a row of its own: its base's `UpgradeData_t` with the map's numbers on it, through one field table (`glvl`, `gglb`, `gglm`, `glmb`, `glmm`, `gtib`, `gtim`, `ginh`, `glob`, `gcls`, `grac`, `gef1-4`, `gba1-4`, `gmo1-4`, `gco1-4`). Matching retail 1.29.2 (`#2825`), a custom upgrade starts from its stock base row rather than edits made to the original rawcode |
| Lookup | `G_UpgradeData(id)` returns the map's row before the table's, so cost, time, levels and effects of every caller follow; `G_StandardUpgradeData` is the table alone |
| Texts | `FindConfigValue` asks `G_MapUpgradeText` first. `Name`, `Tip`, `Ubertip`, `Hotkey`, `Art` and `EditorSuffix` hold one value per level as a comma list: each level's is the map's modification at that level (a `TRIGSTR_` reference resolved), else the base's element of that level, the base's last past its levels; an element with a comma is quoted. `Requires`, `Requires1` ... and `Requiresamount` ... are a key per level (the number is the level less one). `Buttonpos` is `gbpx`,`gbpy`, the one the map leaves alone from the base. A key the map does not touch is the base's |

- An effect or class is a string in the file (resolved through `G_MapString` when stored as a `TRIGSTR_` reference); an empty effect (World Editor's None) is effect 0.
- A modification that is neither of these fields nor texts, one stored in another type than its field's, and a
  custom upgrade whose base no table has are each logged by name (`G_SetMapUpgradeOverrides: ...`).
- Nothing is saved: the rows are rebuilt from the map when it loads, as the unit and ability overrides are.
- **Checks.** `wc3_upgrade_map.*` (`make test-wc3-engine`, `t_upgrade_map.c`): a custom upgrade of ten levels
  through `G_GetResearchCommandState` and `G_QueueResearch` (100 gold for level 1, 400 for level 7, level 10 the
  last), its per-level names, icons and requirements, a changed standard upgrade and a custom copy of it, and the
  rows gone with the map. `process_map_launch.objects_map_plays_its_custom_units` loads `Launch-objects.w3m`, whose
  `war3map.w3q` `maptool -objects` wrote as the editor does.

## Intentionally unresolved

[Research effects](research-effect-coverage.md#every-effect-code-of-1292) lists every effect code of 1.29.2's
`UpgradeData.slk` and whether it is applied. Every stock research now changes what its row says; `ratc` (Upgraded
Moon Glaive) and `rspi` (Spiked Barricades) still work through their upgrade ids, not their effect codes, so a map's
own upgrade with either effect does nothing. An effect is added only from its retail row and tooltip, never guessed.

The following compatibility work also remains:

- whether every effect family reads a map's effect values is covered only as far as the effects above are;
- W3I upgrade-availability records are parsed but are not yet applied to the
  research state;
- Attack 2 runtime stats are initialized and receive `ratx`/`ratd`, and combat
  picks the enabled attack whose targets fit (attack 1 first, `attack_profile`
  in `skills/s_attack.c`); the unit info panel shows the attacks of the same
  mask ([enabled attacks](#renw-enabled-attacks));
- transfer of researched technology itself through UpgradeData `inherit`
  remains unresolved; captured units already rebase their own modifiers to
  the new owner's existing tech level;
- UpgradeData `global` semantics and any timing/game-speed adjustment beyond the
  authoritative SLK base/increment values are not introduced speculatively here.

These gaps should be completed from authoritative Warcraft/Warsmash behavior
rather than by adding Blacksmith-specific rawcode tables.

See also [Attack Damage](attack-damage.md) for the runtime damage/armor formula and modifier ownership.
