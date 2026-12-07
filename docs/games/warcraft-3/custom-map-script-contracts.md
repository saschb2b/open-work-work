# Custom-Map Script and Object-Data Contracts

Custom maps lean on retail behaviour that stock melee data rarely exercises:
abilities added and removed by script, buffs tested by rawcode, `Channel`-based
spells whose effect lives entirely in triggers, and map-wide `Misc` constants.
This page lists those contracts, where Open Work Work implements them, and the
regression test that pins each one.

The evidence map was Hero Line Wars RoC 5.3b (`Maps\Download\HLWRoCv5.3b.w3m`,
protected, 1.27 `common.j`, ~6,000 registered events). Every behaviour below is
generic; no engine code tests a map rawcode. The bulk sweep over 37 popular maps and its findings are in
[custom-map-compatibility.md](custom-map-compatibility.md).

## Object data

| Contract | Owner | Test |
| --- | --- | --- |
| Hero max HP, mana and armor derive from `HP`/`manaN`/`def` plus `StrHitPointBonus`, `IntManaBonus`, `AgiDefenseBonus` and `AgiDefenseBase` (stock 25 / 15 / 0.3 / -2). `realHP`/`realM`/`realdef` are World Editor previews made with stock constants and are only a fallback for rows without `HP`. | `G_RecomputeHeroStats` (`m_unit.c`), constants in `InitConstants` (`g_main.c`) | `wc3_spell.hero_vitals_follow_map_misc_attribute_constants` |
| `war3map.w3h` custom buffs (simple object-modification layout, like `w3u`). Unset fields (`fart`, `ftip`, ...) inherit from the base buff, as the World Editor does. | `CM_ReadBuffs` (`common/world.c`), `MapBuffText` in `FindConfigValue` (`g_metadata.c`) | `wc3_api.map_buff_text_inherits_unset_fields_from_base_buff` |
| A map may encode an integral-valued real field such as `uhpm` as a W3U integer modification. Convert it to the metadata field's real type before binding the runtime row. | `ApplyMapObjectTypedField` (`g_metadata.c`) | `wc3_slk.map_unit_balance_overrides_stock_fields_and_custom_inheritance` |
| A missing `Researchbuttonpos` means `0,0` in the learn menu. | `ui_selectskill` (`s_selectskill.c`) | - |
| Hero command `Tip`/`Ubertip` are per-level lists. Live buttons show the learned rank, or level 1 before it is learned. | `G_BuildCommandButtonState` (`hud_unit.c`) | `wc3_spell.hero_command_tooltip_shows_only_the_learned_level` |

## Abilities

| Contract | Owner | Test |
| --- | --- | --- |
| `Channel` (`ANcl`) is a real spell. `DataB` is the target type (0 none, 1 unit, 2 point, 3 unit or point), `DataA` the follow-through time, and `DataC` bit 1 makes the button visible. The effect comes from map `SPELL_*` triggers. | `CAbilityChannel` (`s_area_spell.c`), `S_SpellTargetTypeForCode` (`s_spell.c`) | `wc3_spell.channel_target_type_follows_alias_datab` |
| Unit-or-point spells open a target mode where a unit click targets the unit and a ground click targets the point. Previously they were cast with no target, so `GetSpellTargetLoc` returned `(0,0)`. | `spell_cmd` (`s_spell.c`) | in-game: Channel with `DataB 3` |
| Item bonus abilities (`AIat`, `AIde`, `AIml`, attribute bonuses, `Arel`) also apply when a script adds them to a unit: `UnitAddAbility` sends `A_ENABLE` and `UnitRemoveAbility` sends `A_DISABLE`. Maps build damage bonuses from bit-flag sets of such abilities. | `BZ_ITEM_BONUS_PROC` (`s_item_stats.c`) | `wc3_spell.item_attack_bonus_added_to_unit_applies_and_reverts`, `wc3_spell.item_life_regeneration_bonus_applies_and_reverts` |
| Phoenix Fire (`Apxf`) is an item weapon: naval maps arm ships with cannon items whose `abilList` holds custom `Apxf` aliases (range `Area1`, `Cool1`, damage `DataA1`, missile `Missileart`/`Missilespeed`). Every entry fires on its own clock, kept on the item by its place in the list (at most 4, the `iabi` maxVal), so two cannons fire twice and `A002,A002` in one item fires twice. The unit's own `Apxf` keeps `edict_t.phoenix_fire_next_ms`; a second innate alias shares it (TODO in the code). | `CAbilityPhoenixFire` (`s_phoenix.c`) | `wc3_custom_maps.every_carried_phoenix_fire_item_fires_on_its_own_cooldown` |
| Poison and orb attacks use the owned alias, so a custom alias applies its own `BuffID` and duration. | `S_PoisonOnHit`, `S_OrbOnHit` | covered by poison/orb suites |
| Aura target token `player` limits recipients to the source's owner. Auras on runtime-added aliases (a dummy unit given `AOae` by script) reach recipients. | `aura_allows_target` (`s_hero_passives.c`) | `wc3_spell.runtime_added_aura_alias_buffs_owned_hero_only` |
| Frost Armor adds `DataB` armor through a status modifier and slows melee attackers with `Bfro` for the ability's `Dur`. | `CAbilityFrostArmor` and status-event dispatch (`s_ability_stubs.c`, `s_attack.c`) | `wc3_spell.frost_armor_alias_adds_armor_and_slows_melee_attackers` |
| Only the stock Demon Hunter forms (`Edmm`, `Eevm`) gain `AEmb`/`AEim`/`AEev` on Metamorphosis. A custom `AEme` alias morphs into its own form with that form's hero list. | `AbilityMetamorphosis_Execute` | `wc3_spell.custom_metamorphosis_form_does_not_gain_demon_hunter_skills` |

## JASS

| Contract | Owner | Test |
| --- | --- | --- |
| `GetUnitAbilityLevel(u, buff)` returns the buff level when the unit has that status; `UnitRemoveAbility(u, buff)` removes it. | `api_unit.h` | `wc3_api.ability_natives_read_and_remove_buff_rawcodes` |
| A group filter run inside a trigger action keeps `GetTriggerUnit()`; `GetFilterUnit()` is separate (`jassContext_t.filter_unit`). | `jass_evaluateboolexpr` (`jdo.c`) | `wc3_api.group_filter_keeps_trigger_unit_separate_from_filter_unit` |
| `And`/`Or`/`Not` composites, null triggers as no-ops, locals shadowing globals, `\"` escapes. | `jdo.c`, `jlex.c` | `wc3_api.boolexpr_composites_and_event_id`, `wc3_api.custom_map_jass_semantics` |
| `and`/`or` short-circuit, and an unparenthesized `a and b` keeps the arguments after it: `f(a and b, c)` passes `c` to `f`. Previously `c` became a third operand and the call failed with `invalid native argument`. | `parse_logic_chain` (`jparser.c`), `VM_EvalLogic` (`jdo.c`) | `wc3_jass_map.logic_operator_argument_keeps_the_following_arguments`, `wc3_jass_map.logic_operator_skips_the_right_operand_once_the_left_decides` |
| Comment removal tracks escaped quotes inside JASS strings and preserves line breaks in line/block comments; otherwise a `//` comment after `\"` text can be parsed as code. | `jass_remove_comments` (`jdo.c`) | `wc3_jass_map.escaped_quotes_do_not_expose_trailing_line_comment` |
| `GetTriggerEventId` exposes the current event type, including player chat. | `api_trigger.h`, `g_commands.c` | `wc3_api.player_chat_fires_matching_triggers` |
| `GetLocalPlayer()` can be stored (`local player p = GetLocalPlayer()`, `set id = GetPlayerId(GetLocalPlayer())`) and used later: the value keeps one lane per player, natives given it run per player, and an `if` on it runs its whole `elseif`/`else` chain per player. Limits (a shared object given a per-player value keeps the last player's, logged once per native) are in [jass-local-player.md](jass-local-player.md#accepted-limits). | `jass_pushlocalplayer`, `jass_callperplayer`, `jass_runperplayerif` (`jdo.c`) | `wc3_custom_maps.stored_local_player_values_differ_per_player`, `wc3_custom_maps.local_player_if_takes_its_elseif_and_else` |
| Legacy player-unit event numbering is selected from the parsed `EVENT_PLAYER_UNIT_SELL` initializer; unrecognized forms warn and use the modern layout. | `g_spawn.c`, `jdo.c` | `wc3_api.legacy_event_detection_reads_parsed_constant` |
| **Return bug (pre-1.24), both directions.** A function declared `returns integer` that returns a handle gives the handle's id, the same number `GetHandleId` gives (H2I). A function declared to return a handle type that returns an integer gives the handle with that id, or `null` with a `JASS return bug: no handle has id` line (I2H). DotA Allstars 6.61c (no `GetHandleId`, no hashtables) keys its group pool and timers this way, JDay 1.99b too. Patch 1.24 closed the bug, so 1.29.2 refuses such scripts; supporting it is a deliberate superset so that pre-1.24 maps play (owner decision, 2026-12-06). Every handle that crossed H2I is kept in the VM's `handle_ids` table (256 buckets keyed by id) so I2H finds it; the table is saved in the JASS snapshot (since version 13). A string returned as an integer (`MX1` debug helpers) is not converted. | `jass_doreturn` (`jdo.c`), `G_JassHandleId` | `wc3_custom_maps.return_bug_turns_a_handle_into_its_id`, `wc3_save.return_bug_handle_ids_round_trip` |
| **The version natives answer for the edition being played.** `VersionGet()` returns `VERSION_FROZEN_THRONE` (payload 1) when `fs_expansion` is on (`-tft`, the launcher's edition) and `VERSION_REIGN_OF_CHAOS` (0) otherwise; `VersionCompatible(v)` is true for a version at or below it. `version` is a value handle: `v == VERSION_REIGN_OF_CHAOS` compares payloads, not the two `ConvertVersion` allocations. `Blizzard.j` picks the melee starting resources (750/200 in Reign of Chaos, 500/150 in The Frozen Throne), the random hero roll (1..3 or 1..4) and the twinked-hero limit from that comparison, and `common.ai`'s `PickMeleeHero` picks among three or four heroes from `VersionCompatible(VERSION_FROZEN_THRONE)`. No retail script calls `VersionSupported`; it answers like `VersionCompatible`, since Reign of Chaos hides `War3x`'s archives and the versions a run can play are the same set. Previously all three answered Reign of Chaos and the comparison was always false. | `api_misc.h`, `jass_valuehandle` (`jdo.c`) | `wc3_version.frozen_throne_answers_the_expansion`, `wc3_version.reign_of_chaos_answers_the_base_game`, `wc3_version.follows_the_edition_of_the_run` |
| **Unit movement properties: setter changes the behavior, getter returns the live value, Default returns the type's.** `SetUnitTurnSpeed` writes `unitinfo.TurnSpeed`, the speed `unit_turn_toward` turns at (UnitData `turnRate`'s radians per 0.03 s, set from the row at spawn and again when the unit's type changes; Polymorph and upgrades leave it), modulo 2 pi with a floor of 0.001 as retail's setter; `GetUnitDefaultTurnSpeed` is the row's `turnRate`. `SetUnitPropWindow` is radians, `GetUnitPropWindow` radians, `GetUnitDefaultPropWindow` the row's `propWin` in **degrees**, which `Blizzard.j`'s `GetUnitDefaultPropWindowBJ` returns unconverted. `SetUnitFlyHeight` sets the height at once (the rate argument is ignored, see below), `GetUnitDefaultFlyHeight` is `moveHeight`. `SetUnitMoveSpeed` writes the base speed `unit_effective_speed` starts from, `GetUnitMoveSpeed` returns that base, `GetUnitDefaultMoveSpeed` the type's UnitBalance `spd`. `SetUnitAcquireRange` writes `runtime.acquisition_range` (see [neutral creep guard](neutral-creep-guard.md)). Previously `SetUnitTurnSpeed` wrote a field nothing read and both turn getters returned 0, and `GetUnitDefaultMoveSpeed` returned the set speed: Skibi's Castle TD's `GetUnitDefaultTurnSpeed(u) == 0.75` building checks never matched. Open: `SetUnitFlyHeight`'s rate (BomberCommand, Azeroth Grand Prix glide with it) and whether `GetUnitMoveSpeed` includes bonuses in retail. | `api_unit.h`, `SP_SpawnUnit` (`g_monster.c`), `unit_turn_toward` (`s_move.c`) | `wc3_unit_turn_speed.*` |
| A handle stored in a `handle` variable keeps the type it was created with (`jassref_t.type`), so a snapshot can write it back as a group, location or timer. | `jdo.c`, `jstate.h` | `wc3_save.return_bug_handle_ids_round_trip` |
| **Loop limit counts iterations per loop**, not operations per thread: `INF_LOOP_PROTECTION` (300,000) passes on more than retail's op limit (300,000 operations per thread run) ever allows. The error names the function, `loop iteration limit reached in Spin; thread ended like retail's op limit`. DotA 6.61c's ended threads were its group pool running dry while the return bug was unsupported (`ReleaseGroup` never found its group), not a counting difference. | `jass_looplimit` (`jdo.c`) | `wc3_jass_map.endless_loop_ends_the_thread_with_a_runtime_error` |

## Presentation

- World hover names a Hero by its proper name with a `LEVEL` line and shows the health bar only. `hover_value` carries the level with `ENT_HOVER_LABELED_VALUE`; the label is the nametag frame's tooltip.
- Options > Gameplay > Health Bars (or `cl_healthbars 1`) shows own and allied bars. Holding `[` shows friendly bars, `]` shows enemy bars, and either Alt key shows all visible unit bars including mana without names. Destructibles are excluded. The client reuses the game-authored hover layout.
- Enter opens a centered message prompt using the multiboard backdrop. Chat input and the prompt are client-local; the game supplies its layout and key binding.
- In-game menu labels come from `GlobalStrings.fdf` (`KEY_RESTART_MISSION`, `KEY_RETURN_TO_GAME`, `KEY_RESUME_GAME`).

## Diagnosis notes

- When a map effect "does nothing", check the trigger condition first. Several bugs above were a false condition, not a missing effect: a buff rawcode read as an ability level, `GetTriggerUnit()` replaced by the filter unit, or a spell event without a point.
- Map scripts often move a paused hero with `SetUnitX/Y` and `SetUnitFlyHeight` after adding and removing `Arav`. A hero flying toward the map centre means the spell event had no target point.

See also [DotA Custom-Map Playability](dota-map-playability.md) and [ability implementation](ability-implementation.md).
