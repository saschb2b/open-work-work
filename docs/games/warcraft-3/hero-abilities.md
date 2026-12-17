# Hero Ability Progression

## Contract

Hero skill progression is split across three sources of truth:

- `UnitAbilities_t::abilList` — ordinary unit abilities already available to the unit.
- `UnitAbilities_t::heroAbilList` — the ordered candidate skills a Hero may learn.
- `AbilityData_t` — per-skill `levels`, `reqLevel`, and `levelSkip` progression data.

Runtime learned Hero skills remain in `edict_t::unit_state->ranks[]`; one entry stores one ability rawcode and its current rank. `doodadHero_t::skillpoints` stores unspent Hero skill points.

`heroAbilList` is not a list of already learned abilities. Learning rank 1 creates the runtime entry; later learning increments the same entry.

## Progression

A newly initialized Hero starts at level 1 with one skill point. Runtime-created Heroes use the same progression initializer after their object data is bound, so their level/point state does not depend on whether presentation-only UnitUI/model data is available. A map-placed Hero may already have a non-zero level from `war3mapUnits.doo`; because that file stores the level but not an unspent-point field, `G_HeroInitializeProgression()` seeds the level-derived point budget and subtracts any runtime Hero ranks that were already populated. This happens before authored map-script `SelectHeroSkill` calls consume the configured starting skills. `G_HeroSetXP()` grants one additional skill point for every later Hero level crossed and publishes both `EVENT_PLAYER_HERO_LEVEL` and `EVENT_UNIT_HERO_LEVEL` for each crossed level.

The required Hero level for the next rank is:

```text
reqLevel + current_rank * levelSkip
```

When an ability has `levelSkip == 0`, `Misc/HeroAbilityLevelSkip` is used. The Warcraft default is 2 when the gameplay constant is unavailable.

`G_HeroSkillState()` is the authoritative eligibility check. It verifies:

1. the rawcode is present in the unit's `heroAbilList`;
2. the ability exists in `AbilityData.slk` and has another rank;
3. the player has not disabled the ability with `SetPlayerAbilityAvailable`;
4. the Hero has an unspent skill point;
5. the Hero meets the next-rank level requirement.

`G_HeroLearnSkill()` performs that check, advances exactly one rank, and consumes exactly one point. Both the in-game `research` command and the JASS `SelectHeroSkill` native route through this function. Point mutation itself is centralized in `G_HeroModifySkillPoints()` so level-up grants, learned-skill consumption, and scripted point changes share the same non-negative storage and command-card invalidation.

## Direct Skill-Point Scripting

`common.j` exposes `GetHeroSkillPoints(unit)` and `UnitModifySkillPoints(unit, delta)`. The second argument is a signed **delta**, not an absolute value. Blizzard.j's `ModifyHeroSkillPoints` ADD/SUB/SET wrapper is implemented in terms of that delta native, including SET as `requested - GetHeroSkillPoints(hero)`.

Open Work Work returns zero for `GetHeroSkillPoints` on a non-Hero and rejects `UnitModifySkillPoints` on a non-Hero. Positive deltas add unspent points (clamped to `INT32_MAX` so the JASS integer getter stays non-negative); negative deltas remove points and clamp at zero. Attempting another negative change when the pool is already zero returns false. Direct point changes do not alter Hero XP or level and do not publish Hero-level events.

This means an initialization trigger may independently configure both progression axes, for example setting Hero XP/level and then adding extra unspent points before normal interaction starts. Open Work Work does not yet emulate retail's obscure positive `UnitModifySkillPoints` capacity limit based on the Hero's remaining learnable ranks: enforcing it before map/campaign object ability overrides are merged would incorrectly reject custom Hero skill trees.


## Experience And Map Startup

Hero XP is one progression state regardless of source. `AddHeroXP`, `SetHeroXP`, `SetHeroLevel`, kill XP, `AIem` experience items, and `AIlm` level items all converge on `G_HeroSetXP()` / `G_HeroXPForLevel()`. `SetHeroXP` is raise-only: asking for XP at or below the current value leaves both XP and level unchanged, matching the Warsmash contract and avoiding a high-level Hero with an XP total below its level threshold.

The info panel's XP tooltip shows accumulated XP over the next level's total threshold (#2061). Retail 1.29.2
shows `500 / 900` at the start of level 3 and `700 / 900` halfway through it. The bar fill is measured within the
current level. At the maximum level the bar is full and both numbers are the cap's threshold, `5400 / 5400` for
the stock level 10 cap, including after a scripted attempt to grant more XP.

`G_HeroXPForLevel()` reads the active `Misc/NeedHeroXP` per-level requirement table and extends it with `NeedHeroXPFormulaA/B/C` when the authored list is exhausted. The values are accumulated to produce the XP required to *reach* a Hero level. The stock TFT data authors `NeedHeroXP=200` plus formula values `A=1, B=100, C=0`; retail measurements give per-level requirements `200,300,400,...`, or cumulative thresholds `0,200,500,900,...` for levels 1, 2, 3, 4, .... Open Work Work recognizes that stock one-entry configuration and generates the measured linear sequence. The generic recurrence remains active for custom tables. If Misc data is unavailable entirely, Open Work Work also falls back directly to the stock per-level requirements. `war3mapMisc.txt` participates in the same loaded Misc cache, so map gameplay-constant overrides affect JASS, items, HUD progress, and level calculation through the same lookup.

Kill XP first searches `HeroExpRange` for alive, non-illusion, XP-enabled Heroes owned by the killer or covered by the killer player's directional `ALLIANCE_SHARED_XP`. If no local receiver exists and `Misc/GlobalExperience` is enabled, the same eligibility check is repeated without the distance limit. This is a fallback, not an additional second award. `MaxLevelHeroesDrainExp=0` removes max-level Heroes from that recipient/divisor set; the stock value keeps them draining a share.

The kill award stops at the XP threshold for `MaxHeroLevel`. A capped Hero can still take a share in the divisor,
and receives zero XP either way. In the 1.29.2 control for #1738, a level-4 cap was 900 XP. A nearby level-1
Hero gained 20 XP from a Footman with drain enabled and 40 XP with drain disabled. A solo Hero at 890 XP
reached 900 on the same kill in both configurations. Scripted `SetHeroXP` also limits the requested total
to the configured threshold. In #2504, setting 950 at level 4 left the Hero at 900 with either drain setting.

Victim XP is data-driven from `GrantNormalXP` / `GrantHeroXP` and their A/B/C recurrence constants. Neutral-aggressive victims additionally use `HeroFactorXP[receivingHeroLevel-1]`; enemy player-controlled units and Heroes do not use the creep reduction, so level-5+ Heroes continue progressing from player units. Summoned victims apply `SummonedKillFactor`. `BuildingKillsGiveExp` checks the killing source, while passive enemy structures do not grant victim XP unless the structure has an authored attack. The final per-Hero award also applies that receiving player's XP handicap. The native `Get/SetPlayerHandicapXP` value is a multiplier (`1.0` means 100%); Blizzard's `Get/SetPlayerHandicapXPBJ` wrappers convert between that multiplier and percentage values.

### The hall tier bonus

A player with few heroes gains more experience per kill, by the tier of their town hall (`G_HeroTierXPBonus()` in
`g_building.c`, applied in `G_GrantKillXP()`). The data is `XPFactor` in the `[TWN1]`..`[TWN9]` sections of
`Units\ItemFunc.txt`, the same sections whose `DependencyOr` lists name each race's hall of that tier. 1.29.2 has
`[TWN1] XPFactor=0`, `[TWN2] XPFactor=0.15,0` and `[TWN3] XPFactor=0.30,0`, in Reign of Chaos and The Frozen Throne
alike: a lone hero gains 15% more beside a tier 2 hall and 30% more beside a tier 3 hall, and a player with two or
more heroes gains nothing extra. A level 1 hero gets 48 experience from a level 3 creep (60 x 80%), 55 with a Keep
and 62 with a Castle.

What the data says by itself: `Units\MiscMetaData.slk` lists the rows `txp1`..`txp9` as `unrealList`s, World Editor
labels them "Hero XP Gained - Tier N Bonus Factors", and their hint is "This table defines experience gain bonus
based on the number of heroes the player has."

The rest was measured in `Warcraft III.exe` 1.29.2, in the function that adds experience to a hero (file offset
0x73d4c0, loaded at 0xb3e0c0; the list is read by the accessor at 0x5c7d80):

- **Which kills.** The kill path (the call at 0x68df8d) always asks for the bonus; the creep reduction is the
  separate flag it sets only for a victim of a neutral player. So the bonus applies to creeps, enemy units and enemy
  heroes alike. The script natives' calls (0x4894c5, 0x4a8955, 0x4a8bb3) and the level changes do not ask for it.
  One more caller does (0xbc3034): an ability effect that adds its integer data field as experience to its owner,
  which fits the Tome of Experience (`AIem`). **TODO:** the ability was not identified beyond that, and experience
  items get no bonus here.
- **Where it multiplies.** The award is multiplied by the player's XP handicap, then by `1 + XPFactor`, then by the
  creep reduction. Open Work Work multiplies the same three factors and rounds once, as it did before.
- **Which list entry.** Entry `min(heroes, entries) - 1`: the first entry is for one hero, and the last entry serves
  every larger count. The hero count is the one that picks a hero's requirement tier at the Altar (every count of
  the `HERO` pseudo-unit in the executable uses the same mode); here that is `G_PlayerHeroCount()`, which counts
  dead heroes and not illusions.
- **Which tier.** Not "the highest hall the player owns" directly: the executable walks the receiving hero type's
  own requirement tiers (`Requires`, `Requires1`, `Requires2`, ...) in order, stops at the first the player does not
  meet, and lets each met tier N that has a list replace the bonus with `TWN<N+1>`'s entry. A tier index past the
  last one the type uses repeats that last tier. The Paladin has `Requires1=hkee` and `Requires2=hcas`, the Tavern's
  heroes `TWN2,TALT` and `TWN3,TALT`, so for the stock heroes this is the hall tier (a Castle counts as a Keep
  through the Keep's `Upgrade`). Two consequences follow from the data: a Tavern hero loses the bonus with the
  player's last Altar, and a hero type with no requirement tiers, as the campaign's heroes are, meets every tier and
  gets the `TWN3` bonus whenever it is its player's only hero.

Not measured: whether a hero still in training counts toward the hero count (here it does not, as for requirement
tiers), and how the executable rounds the award. Two differences in the creep reduction were seen in the same
function and are not changed here: retail applies it to victims of every neutral player, not only Neutral Hostile,
and applies it level by level when one kill carries a hero across a level.

For a focused kill-XP runtime trace, start the game with `+set wc3_kill_xp_debug 1`. Each enemy death logs victim/killer identities and levels, the selected XP table result and range, rejected Hero candidates and reasons, the eligible receiver count/policy, and each recipient's modifiers and before/after XP. This is off by default; disable it with `wc3_kill_xp_debug 0` after capturing the relevant kills.

There is no separate “starting XP” subsystem. Preplaced units exist before the map's `war3map.j` `main()` runs, so an initialization action may call `AddHeroXP`, `SetHeroXP`, or `SetHeroLevel` on an existing Hero and use the ordinary progression path before normal interaction begins. Trigger registration order still matters: a Hero-level handler only observes transitions published after that handler is registered. Campaign `StoreUnit`/`RestoreUnit` is a separate persistence path and preserves the resulting Hero progression across maps.

## Skill Menu

In 1.29.2 a level 3 Paladin with two points stays on the learn card after learning Holy Light,
with rank 2 offered immediately. Both the button callback and the `research` command use
`S_SelectHeroSkill`. While points remain, learning marks the card dirty and its normal end-of-tick
refresh redraws the open menu. Calling `Get_Commands_f` after each purchase used to reset the menu.
Restore the ordinary card on the last point. Direct research outside the menu never opens it.

`skills/s_selectskill.c` enumerates `heroAbilList` in authored order. Each button is built with the next rank rather than hardcoded rank 1, so Research tooltip selection uses the rank being purchased and `%d` level placeholders are replaced with that next rank. Warcraft ability strings commonly store a quoted single ResearchTip; the shared list lexer must leave its cursor on the terminating NUL when that quoted item has no following comma. Advancing a missing comma produces the invalid `0x1` parser address and crashes when rank 2 asks for another list item.

- level-locked skills remain visible but disabled and append `Requires: Level N`;
- skills with no available points remain visible but disabled;
- skills disabled by `SetPlayerAbilityAvailable` are omitted, and the same
  availability check prevents `SelectHeroSkill` from learning them;
- maxed skills are omitted from the learn menu;
- Research UI fields (`Researchart`, `Researchbuttonpos`, `Researchtip`, `Researchubertip`, `Researchhotkey`), including `war3map.w3a` overrides, are used for learn buttons; `BlzSetAbilityIcon` and `BlzSetAbilityPosX/Y` affect only the ordinary card.

### Measured in 1.29.2: custom learn submenu layout and sibling skills

Measured 2026-12-17 with `tools/oww.py retail` on a custom `maptool -objects` map with six custom Paladins (`H000`–`H005`) and nineteen custom `w3a` abilities (`#2774`):

- **Colliding `Researchbuttonpos` cells.** `SelectSkillButtons` resolves collisions in `heroAbilList` order with `G_ResolveCommandButtonCollisions` (`CommandCard_Place`), reserving Cancel's cell (`3,2`) first:
  - Four skills all at `3,0` (Footman Frenzy's `H00F`: custom `AEsf`/`AEtq`/`AOvd` with `arlv=1` plus `ANst`) place at `3,0`, `0,1`, `1,1`, `2,1`.
  - A clash at `1,0` before authored `2,0` and `3,0` runs in one pass (`1,0`, `2,0`, `3,0`, `0,1`), not two passes.
  - Two skills authored on Cancel's cell `3,2` step back to `2,2` and `1,2`, while Cancel keeps `3,2`.
- **Omitted `Researchart` and `Researchbuttonpos`.** Custom hero skills whose base omits `Researchart` (`Ablo`, `AIhb`, `ACac`) do **not** fall back to `Art`, yet remain visible and learnable with a solid green missing-icon square (darkened green when disabled). Omitted `Researchbuttonpos` defaults to `0,0` before collision resolution, so an earlier skill without `Researchbuttonpos` claims `0,0` and pushes a later explicit `0,0` skill to `1,0`. Abilities in `uhab` with `aher=0` also show and learn, and `.tga` icon paths resolve to `.blp`.
- **Sibling custom skills sharing one base code.** Two custom `ANcl` (Channel) skills on one Hero (`A00G`, `A00H`) track their learned ranks independently: maxing `A00G` leaves `A00H` at level 0 and learnable in the submenu, and `SelectHeroSkill` rejects the base rawcode `'ANcl'` when only custom rawcodes are listed in `uhab`. `G_HeroSkillState`, `G_HeroSkillRequiredLevel`, `G_HeroLearnSkill`, and `G_HeroHasCandidateSkill` match the exact candidate rawcode rather than aliasing through `G_AbilityCode`.
- **Unregistered bases.** `G_BuildCommandButtonState` accepts any `AbilityData` rawcode (not only entries in `abilitylist[]`) for JASS research tooltip overrides.

The ordinary command card treats `abilList` and `heroAbilList` independently: a Hero may have ordinary abilities and a Select Skill button at the same time.

## JASS

Implemented Hero-progression natives:

- `GetHeroSkillPoints` reads the current unspent point pool.
- `UnitModifySkillPoints` applies a signed delta without changing XP or Hero level.
- `SetHeroXP` and `AddHeroXP` use the shared XP transition; `SetHeroXP` does not lower XP.
- `SetHeroLevel` raises a Hero through `G_HeroSetXP()`, preserving XP-driven skill points and both Hero-level event families.
- `UnitStripHeroLevel` removes up to the existing levels above 1 and returns whether any level was lost; `SetHeroLevelBJ` uses this path for reductions while retaining `SetHeroLevel` for increases.
- `SelectHeroSkill` uses normal candidate/point/level/max-rank validation.
- `GetUnitAbilityLevel` reports the current learned Hero rank and treats an ordinary ability listed in `abilList` as level 1.

An actual level gain with `showEyeCandy` enabled starts the `AHer` `Casterart` effect on the Hero. In the 1.29.2
archives, that model's `SNDXAHER` key resolves through `AnimLookups.slk` and `AnimSounds.slk` to the positional
`LevelUp` sound. The ordinary XP-award path also shows the effect. Each award plays the presentation once, even
when it crosses several levels. `showEyeCandy=false`, a level reduction, and an XP gain below the next threshold
produce no level-up presentation (#2025).

Temporary models publish their initial animation frame on the tick they spawn. The level-up model's sound key is
at 33 ms, before the next 100 ms snapshot in the default configuration. Advancing the animation in its creation
tick started the renderer at frame 100, past the key.

Runtime ordinary-ability membership from `UnitAddAbility` / `UnitRemoveAbility` is stored separately from the rank slots.
`G_UnitAbilityLevel()` reads level 1 for an owned ability without a stored rank. Rank setters share the existing
bounded rank table. In 1.29.2, `DecUnitAbilityLevel` returns the new level with a floor of 1 for an owned ability
and returns 0 for an absent ability. This holds for learned and script-added Blizzard, and rank-one Defend stays at
1. Decreasing a rank above 1 reuses the ordinary setter, including its aura refresh. [#2020](https://github.com/saschb2b/open-work-work/issues/2020)

`BlzDeleteHeroAbility` clears the specified learned rank and uses ordinary ability removal for a script-added ability.
In the 1.29.2 Echo Isles checkpoint, deleting rank-2 Blizzard leaves the Archmage with rank-1 Water Elemental
and two unspent points. Repeated, unlearned and absent deletes leave the points alone. A Footman's script-added
Blizzard also drops from rank 1 to 0. Both deletions survive a successful load. Before and after load, the
Archmage can learn Blizzard at rank 1 by spending one point because the authored learn list is still available.
The engine uses the existing rank and ordinary ability records for this path. [#1997](https://github.com/saschb2b/open-work-work/issues/1997)

`UnitRemoveAbility` also clears a learned rank and reports whether it removed an ability or buff. In 1.29.2,
removing learned Spiked Carapace or Impale returns true once, reads back as rank zero, and leaves skill points
alone. Relearning starts at rank one for one point. Spiked Carapace's armor, `BUts`, and melee damage return
end with that rank. An installed ability's runtime rank is cleared alongside its membership, so a second
removal returns false. [#2289](https://github.com/saschb2b/open-work-work/issues/2289)

## Known Boundaries

Map/campaign object modifications are only partially merged into typed runtime rows. `war3map.w3u` applies registered `UnitBalance`/`UnitProfile`/`UnitUI`/`UnitAbilities` fields such as `usst`, `uani`, `umdl`, `uabi`, `uhab`, and `udaa`, but Data/Weapons fields and `war3map.w3a`/campaign overrides for `levels`, `reqLevel`, `levelSkip`, or Research UI fields still require the broader object-data merge layer.

`SetPlayerAbilityAvailable` has player-wide rawcode state plus shared runtime activation, learned-command-card, and Hero skill-learning gates. Disabling a learned Hero spell hides its command and rejects direct activation; disabling an unlearned skill omits it from Select Skill and rejects `SelectHeroSkill`. Passive/on-tick lifecycle removal remains ability-specific work.

`SetHeroLevel` remains raise-only. `UnitStripHeroLevel` is a separate level-loss operation, including when requested via the engine's direct `SetHeroLevelBJ` wrapper. Non-Hero units, non-positive level counts, and level-1 Heroes return false; stripping more than the available levels clamps to level 1. XP is reduced to the cumulative threshold for the resulting level (or preserved if already smaller), using the same map-configurable Misc/NeedHeroXP source. Unlike `SetHeroXP` it deliberately permits XP reduction. No Hero level-up events or bot level-up callbacks are generated when stripping.

Level loss subtracts only the old-to-new *level-derived* Strength/Agility/Intelligence growth, preserving other existing attribute changes, and recomputes HP/mana/armor/damage through the shared Hero stat path. The raise-only `G_HeroApplyLevel` derives attributes afresh when leveling up: base plus level growth from UnitBalance, the item share `bonus_*`, and the tome share `perm_*` (`doodadHero_t`). Tomes therefore survive level-ups, save/load and the campaign game cache. Other direct attribute writes are still lost at the next level-up: `SetHeroStr/Agi/Int` (the `permanent` argument is ignored), `BlzSetUnitIntegerField` on `ustc`/`uagc`/`uinc`, and the Tinker Robo-Goblin Strength bonus.

For skill points, each removed level removes one unspent point if possible. If those points have been spent, it removes learned Hero ranks (not ordinary unit abilities) until the corresponding spent budget is reclaimed; ranks above the new level's data-driven `reqLevel + (rank - 1) * levelSkip` are unlearned first. Remaining ties use reverse runtime slot order, **not a proven retail skill-unlearning order**. The exact retail ordering, abnormal/scripted skill-point budgets, boolean outcomes for every boundary case, and XP fraction handling on level loss require a retail comparison. A Reforged PTR report from 15 October 2025 also identifies an ability-unlearning ordering defect; that reported bug is not treated as a compatibility contract. Passive ability cleanup after unlearning still depends on each ability's lifecycle support.

Hero-level events are queued with the unit pointer rather than an immutable level payload. A multi-level XP gain publishes both player-unit and unit-specific events per crossed level, but handlers that run later observe the unit's then-current level; preserving an intermediate-level snapshot would require an event-context change.

The JASS `showEyeCandy` arguments on `SetHeroXP`, `AddHeroXP`, and `SetHeroLevel` are still ignored. Level-up sound/light/portrait presentation needs a separate renderer/client presentation contract. Single-Hero tier XP bonus factors remain unimplemented; they need a reliable town-hall-tier and owned-Hero-count path rather than a kill-XP-only special case.

The Select Skill command button displays the Hero's non-zero unspent skill-point count, and learn buttons display the next rank. Multi-selection suppression remains UI work.

Campaign carry-over is now separate from Hero progression itself: `StoreUnit` and `RestoreUnit` preserve the Hero level, XP, unspent skill points, and learned ranks through the campaign game cache. See [campaign-game-cache.md](campaign-game-cache.md). Starting a later campaign map without a saved prior-map cache still uses that map's authored fallback Hero state.

## Verification

Focused in-engine tests live in `games/warcraft-3/game/tests/t_combat.c` and `games/warcraft-3/game/tests/t_api.c` and cover:

- level-derived initial point budgets for map-placed Heroes;
- stock `NeedHeroXP` cumulative thresholds and a fixture-authored table/formula extension;
- one skill point per Hero level crossed;
- player-unit and unit-specific Hero-level events for every crossed level;
- raise-only XP semantics and level-strip XP clamping, attribute/stat preservation, minimum level, skill ranks, and no gain events;
- `GlobalExperience` fallback when no eligible Hero is inside `HeroExpRange`;
- creep reduction indexed by receiving Hero level and restricted to Neutral Aggressive victims;
- summoned-victim XP factor, max-level drain toggle, building killer/victim rules, and receiving-player XP handicap;
- lethal damage through the ordinary unit-death path with Prologue01's 300% XP handicap;
- `GrantNormalXP` and `GrantHeroXP` formula extension beyond their authored tables;
- JASS `main()` granting startup XP through the ordinary Hero progression path;
- JASS `GetHeroSkillPoints` and signed `UnitModifySkillPoints` changes, including zero clamping and non-Hero rejection;
- JASS `UnitStripHeroLevel` and engine `SetHeroLevelBJ` reduction and increase paths;
- map-start direct skill-point awards that leave XP and level unchanged;
- first-rank learning and point consumption;
- no-point disabling;
- `reqLevel + current_rank * levelSkip` rank gates;
- maximum-rank rejection;
- ultimate-style first-rank level gates;
- rejection of skills not present in `heroAbilList`;
- quoted single-value and quoted multi-value list parsing used by Research tooltips;
- colliding `Researchbuttonpos` cells, Cancel reservation, omitted `Researchart`/`Researchbuttonpos`, and sibling custom hero skills sharing a base ability (`games/warcraft-3/game/tests/t_hero_skill_submenu.c`, `wc3_hero_skill_submenu.*`).

Run the relevant suite when validating locally:

```bash
make test-wc3-engine WC3_PATTERN="wc3_combat.hero_*"
make test-wc3-engine WC3_PATTERN="wc3_api.hero_strip_levels_*"
make test-wc3-engine WC3_PATTERN="wc3_combat.grant_kill_xp_*"
make test-wc3-engine WC3_PATTERN="wc3_api.hero_xp_*"
make test-wc3-engine WC3_PATTERN="wc3_api.hero_skill_points_*"
```

## See Also

- [Arthas Hero Abilities](arthas-abilities.md)
- [Ability Identity and Cooldown Ownership](ability-system.md#rawcode-and-procedure-identity)
- [JASS Native Coverage](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md)
