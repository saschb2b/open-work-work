# Reforged-Era Maps on 1.29.2 Data

Maps saved by the 1.31+ and Reforged World Editors (w3i format 28 and later) load and play on the 1.29.2 Legacy
data the engine uses. The reference map is Footmen Frenzy Solo 1.7 (`Footmen_Frenzy_Solo_v1.7-4.w3x`, w3i format
33, game version 2.0.4). This page lists what such a map needs beyond a classic one, where each piece lives, and
what cannot work with 1.29.2 data.

Check a map with a shot and a LAN pair:

```
tools/oww.py shot 'Maps/Download/Footmen_Frenzy_Solo_v1.7-4.w3x' -- +set extra_data <dir with Maps/Download>
tools/lan_pair.py --guest native --map ~/Downloads/Footmen_Frenzy_Solo_v1.7-4.w3x
```

## File formats

| File | Reforged change | Reader | Test |
|---|---|---|---|
| `war3map.w3i` | Format 31 adds supported modes, game data version and enemy priorities; 32 the default/maximum zoom; 33 the minimum zoom; 39 (Reforged 3.0.1) adds loading-screen, secondary fog, settings, and per-player fields. The extra word per player came with World Editor build 7000, ahead of the name, and is after it by build 7003; build 6127 has none. All table counts are bounded against remaining bytes so newer or corrupt files never loop into OOM | `CM_ReadInfoInto` (`games/warcraft-3/common/world_info.inc`), `UI_ReadInfoInto` (menu) | `client_world.reads_w3i_format_33_with_24_player_slots`, `wc3_w3i_v39.*` |
| `war3map.doo`, `war3mapUnits.doo` | 1.32+ adds a skin rawcode after the scale (version 8 / subversion 11); 3.0+ bumps to version 13, and format-39 maps add a 4-byte tint and 12-byte tail to `war3mapUnits.doo` placements ([doo](file-docs/doo.md)) | `CM_ReadPlacementHeader` (`header.skins`), `CM_ReadDoodads`, `CM_ReadUnit` | `client_world.reads_v8_placements_with_skins_only_for_1_32_maps`, `wc3_w3i_v39.*` |
| `war3map.w3u/w3t/w3a/w3b/w3d/w3h/w3q` | Object data version 3: after the two ids, a set count, then per set a flag word and its own modification count | `CM_ReadObjectOverrides` | `wc3_slk.object_overrides_use_the_archive_version_for_w3u_and_w3a` (two sets) |
| `war3map.w3e` | Version 12: 16-bit ground/flags word, shifted variation and cliff bits | `W3E_DecodeVertex` (already supported) | `wc3_terrain.w3e_v12_decodes_expanded_texture_and_flag_bits` |
| `war3mapSkin.w3u/w3t/w3a/w3b/w3d/w3h/w3q` | Reforged 1.32+ splits names, models, icons, tooltips, and button positions into skin override files using the same binary layout | `CM_ReadObjectDataWithSkin` (`games/warcraft-3/common/world_objects.inc`) | `wc3_war3map_skin.merges_skin_modifications_into_matching_and_skin_only_objects` |

Every object seen so far has one set with flag 0. A set with another flag is applied with the rest and logged once
(`CM_ReadObjectData: ... has flag`), because what other flags select is unknown.

## Player slots

1.29 raised a map's playable slots from 12 (neutrals 12-15) to 24 (neutrals 24-27), and the engine uses 1.29's
layout: players 0-23, then `PLAYER_NEUTRAL_AGGRESSIVE` 24, `_VICTIM` 25, `_EXTRA` 26 and `_PASSIVE` 27
(`common/mapinfo.h`), `MAX_PLAYERS` 28, and a game client for every number (`MAX_CLIENTS`). A map uses the 24-slot
layout when its w3i is format 28+, was saved by 1.29's World Editor (editor version 6060+, `MAP_WIDE_EDITOR`, even in
format 25) or lists a player past slot 11 (`MapInfo_NeutralSlot`, `mapInfo_t.wideSlots`; the editor's
`W3_NeutralSlot` reads the same three). A classic map keeps its own 12-slot numbers, translated where map data and
JASS meet the engine:

| Map slot | 12-slot map | 24-slot map |
|---|---|---|
| 0-11 | player 0-11 | player 0-11 |
| 12-15 | neutrals 24-27 | player 12-15 |
| 16-23 | no player | player 16-23 |
| 24-27 | neutrals 24-27 | neutrals 24-27 |

**Teams at the start of a script.** A 1.29.2 probe in Monolith read each player's slot state and team,
called `SetPlayerTeam(p, 3)` and read the team again. Repeating with editor version 6060 moved the built-in
neutrals from 12–15 to 24–27. They always reported team 0, even after the call. Slots 12–15 on the newer map
were ordinary empty slots and changed from −1 to 3.

On direct launch, empty slots lose their `config()` team before `main()`. That includes unoccupied User and
Computer slots and a map slot with `MAP_CONTROL_NEUTRAL`. They accept subsequent team assignments just as
occupied players do. The four built-in neutrals are identified by their translated player number, independent
of a map slot's controller. See `wc3_player_teams.*`.

- `G_MapSlotPlayer` / `G_PlayerMapSlot` (`g_main.c`) and `W3_SlotPlayer` (map tools, editor) translate.
  `G_PlayerInMap` says whether an engine player is one of the map's, so `ForceEnumPlayers*` skip players 12-23 of a
  classic map. Tests: `wc3_reforged.map_slots_*`, `client_world.reads_w3i_format_33_with_24_player_slots`.
- **JASS answers in the map's numbering**, measured with `tools/parity/probes/player-numbers.j` (packed with
  `maptool -script` onto the map, `tools/oww.py retail MAP --result player-numbers.txt`):

  | 1.29.2 answered | w3i 18 (editor 6030), Tong Hop V49 (w3i 25, editor 6052) | w3i 25, editor 6060 (#899) |
  |---|---|---|
  | `PLAYER_NEUTRAL_AGGRESSIVE`, `_PASSIVE` | 12, 15 | 24, 27 |
  | `bj_MAX_PLAYERS`, `bj_MAX_PLAYER_SLOTS` | 12, 16 | 24, 28 |
  | `Player(12)`-`Player(15)` | the neutrals: ids 12-15, colours 24-27, creep controller | players 12-15, empty |
  | `Player(16)`-`Player(23)` | players 16-23, empty slots, own their `CreateUnit` units | players 16-23, empty |
  | `Player(24)`-`Player(27)` | the same four neutrals, ids 12-15 | the neutrals, ids 24-27 |

  So a classic map's `Player(16)`-`Player(23)` are the engine's 16-23 (`Player` in `api_player.h`), not null, and
  its neutrals are 12-15 (`GetPlayerId` through `G_PlayerMapSlot`). #899 measured only maps our editor had saved
  (editor 6060) and gave every map the 1.29 numbering, so Map Tong Hop's `Player(15)` waygate rings wore player 16's
  violet. A map's 1.29.2 `common.j` reads the neutral constants from `GetPlayerNeutralAggressive` and
  `GetPlayerNeutralPassive`, so those natives decide them (`wc3_classic_map_neutral_numbers.*`,
  `wc3_classic_map_player_numbers.*`, `wc3_reforged.jass_*`).
- **Built-in neutrals start playing under creep control.** The classic probes above read slot state 1 and
  controller 4 for both sets of neutral ids (#1089). The lobby never seats them. `G_InitMapPlayer` gives
  engine players 24-27 `MAP_CONTROL_CREEP` before `config()` so a script can still set their controller.
  `G_PlayerSlotState` checks for LEFT first, then recognizes these players by engine number. An ordinary
  W3I slot of type Neutral is separate. `ForceEnumPlayers` still stops before the neutrals.
  See `wc3_jass_neutral_slots.*`.
- Natives given a null player do nothing (`SetPlayerTeam`, `GetPlayerState`, `TriggerRegisterPlayer*Event`, fog
  modifiers); a fog modifier for a null player used to fall back to player 0 and reveal for Red.
- Placements owned by slots 16-23 of a classic map are skipped with one summary line.
- W3I tech availabilities name players by map-slot bit, so they are tested with `G_PlayerMapSlot`.
- Team colours are TeamColor00-27 as 1.29 ships them. Without a lobby each player keeps its number's colour, so
  Neutral Hostile takes TeamColor24, 1.29's neutral colour, where it used to take TeamColor12, which is maroon there
  (`process_map_launch.direct*`). The lobby offers the 24 player colours.
- The lobby builds 24 slot rows. TeamSetupContainer shows 15 lines (its 0.39 over PlayerSlot's 0.025); retail's
  `TeamSetupScrollBar` and the wheel scroll the rest, and a map with custom forces lists its slots under the force
  names ([the slot list](architecture/ui-flow.md#the-slot-list-force-names-and-the-scrollbar),
  `menu_fdf.lan_lobby_scrolls_24_slots_and_cycles_24_colours`).
- The loading screen's `UI_STAT_LOADING_PLAYER_PROGRESS` rows cover players 0-23 (`UI_LOADING_PLAYERS`).
- Versions: protocol 32, save 174 (browser 34), JASS snapshot 14 (28 lanes).
- Not yet: retail's `TeamSetupScrollBar` (TeamSetup.fdf) is not drawn, because the menu library has no SCROLLBAR
  control and adding one changes the chat and map-list screens too; the allies dialog fits 11 other players
  (`hud_allies.c` TODO); the score screen's bar models carry twelve colour sequences
  ([score-screen.md](score-screen.md)), so players 12-23 reuse them.

## JASS

- **Bare `return`.** A statement ends at its line break, so `return` with nothing after it on the line has no value.
  The FF addons build stubs functions with `return // stubbed ...` above their old body.
- **Integer compared with real** compares the numbers (`var_eq`). The Missiles library's
  `exitwhen i == Missiles_SWEET_SPOT` (a `constant real`) never ended and spawned dummies until no edicts were left.
- **Loop limit.** A loop exceeding `INF_LOOP_PROTECTION` (300,000 iterations) without yielding to a later dispatch
  ends its thread with a runtime error. Footmen Frenzy's name parser (`Trig_playernameandtag_Actions`) never leaves
  its loop on its own and relies on this. See the [JASS contracts](custom-map-script-contracts.md#jass).
- **Variable events.** `G_JassVariableChanged` runs on every numeric global write and visits only the
  `variable_event_mask` slots. Scanning every handler made that name-parser loop cost 20 s of Footmen Frenzy's
  27 s map load, longer than a LAN guest waits (`CL_TIMEOUT_MSEC`, 10 s); the load is now about 9 s.
- **`elseif` after a script-call condition.** When an `if` condition is a single script function call, a thread
  runs it as its own frame; on a false result the next `elseif` was evaluated while the VM still held that
  function's popped locals. Footmen Frenzy's `FF_gr_Poll` (`elseif FF_gr_SideParticipated(s) and not
  FF_gr_sideDead[s]`) failed every second in multiplayer. Test: `wc3_jass_map.elseif_condition_reads_local_after_function_call`.
- **Synchronous event isolation.** When `CreateUnit` evaluates `EVENT_GAME_ENTER_REGION` filters or damage dispatch
  runs trigger conditions synchronously (`G_UnitEnteredWorldNow`, `jass_calltriggerevent_now`), each engine filter and trigger
  condition runs in its own error boundary (`jass_evaluatecode_event`, `jass_evaluateeventfilter`). A runtime error in
  one trigger ends only that trigger evaluation instead of skipping later `EnterRegion` triggers (such as Footmen
  Frenzy's `FFPollers__OnEnter` Hero XP registry) or unwinding `CreateUnit`'s caller. [Every other new
  unit](trigger-events.md#region-enter-of-a-new-unit) goes the same way. Test: `wc3_event_isolation_xp.*`.
- **Argument errors** name the native and the innermost script function:
  `invalid native argument: expected jasstype_integer (Player in Bad)`; `?` for the native means the VM checked the
  value itself, for example an array index.
- **Reforged declarations.** After the data set's `Scripts\common.j`, `G_SpawnEntities` loads `Scripts\common.txt`
  (the repository's `games/warcraft-3/game/common.txt`, installed to `build/share/warcraft-3/Scripts/` by
  `make install-share`) in `JASS_MODE_JASS_MISSING`: only types, globals and natives the VM does not have yet are
  declared, so the data set's constants (some numbered differently) stay authoritative. After `Blizzard.j`,
  `Scripts\ReforgedBlizzard.j` (`games/warcraft-3/share/Scripts/`) adds the 1.31+ BJ wrappers Reforged maps call
  (`BlzSetUnit*FieldBJ`, `BlzSetUnitWeapon*FieldBJ`, `SetPlayerHandicapReviveTimeBJ`) the same way.
- A `return` inside a stubbed function used to make the whole script fail to parse (`error parsing function at line
  16024 near 'then'`), so neither `config` nor `main` ran.

## Natives

Registered in `api_module.c`; the Reforged block is at the end of `jass_funcs`.

| Group | Natives | State |
|---|---|---|
| 1.29 unit stats | `BlzSet/GetUnitMaxHP`, `MaxMana`, `Armor`, `BaseDamage`, `DiceNumber`, `DiceSides`, `AttackCooldown`; `BlzGetUnitCollisionSize`, `BlzGetUnitZ`, `BlzIsUnitInvulnerable`, `BlzSetUnitFacingEx`, `BlzPauseUnitEx` | implemented (`api_unitfield.h`, `api_unit.h`) |
| 1.29 names, research | `BlzSetUnitName`, `BlzSetHeroProperName`, `BlzDecPlayerTechResearched` | implemented: per-unit names ([coverage](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md#unit-and-hero-names)), [lowering research](research-and-upgrades.md#lowering-research) |
| Unit fields | `BlzGet/SetUnitIntegerField`, `RealField`, `WeaponIntegerField`, `WeaponRealField` | implemented for the fields below |
| Ability data | `BlzGetAbilityCooldown`, `BlzGetUnitAbilityCooldown`, `BlzGetUnitAbilityManaCost`, `BlzSetUnitAbilityManaCost`, `BlzGetUnitAbility`, `BlzGetItemAbility`, `GetSpellAbility`, `BlzGetAbilityIntegerLevelField`, `BlzGetAbilityRealLevelField`, `BlzGetAbilityStringLevelField`, `BlzGetAbilityPosX/Y`, `BlzGetAbility[Activated\|Research][Extended]Tooltip`, `BlzGetItemExtendedTooltip` | implemented (read the shared ability/item data; [levels](#ability-levels)) |
| Effects | `BlzSetSpecialEffectPosition/PositionLoc/X/Y/Z/Height/Scale/Yaw/Pitch/Roll/Orientation/TimeScale/Time/Color/Alpha/ColorByPlayer`, `BlzGetLocalSpecialEffectX/Y/Z`, `BlzPlaySpecialEffect` | implemented (`api_effect.h`). [Point transforms and limits](ability-and-item-effects.md#jass-effect-handles) |
| Groups, misc | `BlzGroupGetSize`, `BlzGroupUnitAt`, `GetTerrainCliffLevel`, `IsItemIdSellable`, `BlzGetAbilityTooltip`, `BlzGetAbilityIcon`, `BlzChangeMinimapTerrainTex`, `BlzCreate[Dead]Destructable[Z]WithSkin`, `GetAbilityEffect[ById]`, `SetTextTagAge`, `Set/GetPlayerHandicapReviveTime`, every `Convert*` of the Reforged handle types | implemented |
| Damage events | `EVENT_UNIT_DAMAGING`, `EVENT_PLAYER_UNIT_DAMAGING`, `EVENT_PLAYER_UNIT_DAMAGED`, `BlzSetEventDamage`, `BlzGetEventIsAttack`, `BlzGetEventDamageTarget`, `BlzGet/SetEventAttackType`, `DamageType`, `WeaponType` | implemented (`g_events.c`, `s_attack.c`, `api_misc.h`); dispatched synchronously with nested-damage stack (`wc3_blz_damage_event.*`, `wc3_blz_event_types.*`) |
| Frame UI | `BlzLoadTOCFile`, `BlzGetOriginFrame`, `BlzCreateFrame*`, `BlzGetFrameByName`, `BlzDestroyFrame`, `BlzFrameSet/Get*` | server-side registry (`g_jass_frame.c`, `api_frame.h`): parses TOC/FDF templates, tracks frame hierarchy, layout points, text/value/visibility/alpha/texture (`wc3_blz_frame_registry.*`); frame events and HUD rendering follow in dedicated PRs |
| Sync events | `BlzTriggerRegisterPlayerSyncEvent`, `BlzSendSyncData`, `BlzGetTriggerSyncData/Prefix` | implemented (`g_events.c`, `api_trigger.h`): per-player lanes sync into shared trigger state with nested-sync stack (`wc3_blz_sync_data.*`) |
| OS keys | `BlzTriggerRegisterPlayerKeyEvent` | placeholder: registrations never fire |
| Ability tooltip overrides | `BlzSetAbilityTooltip`, `BlzSetAbilityExtendedTooltip` | ordinary command-card text by ability rawcode and rank (`wc3_jass_ability_text.*`) |
| Ability presentation overrides | `BlzSetAbilityActivated*Tooltip`, `BlzSetAbilityResearch*Tooltip`, the ability icon and position getters and setters | activated and research text, normal and active art and grid positions (`wc3_jass_ability_presentation.*`) |
| Not yet | `BlzSetAbility*LevelField`, `BlzUnitDisableAbility`, `BlzUnitHideAbility`, `BlzSetItemExtendedTooltip`, `UnitSetUpgradeProgress` | logged once, no effect |

### Ability levels

1.29.2's Blz ability natives take a **1-based** level, where Reforged's take a 0-based one: `BlzGetAbilityCooldown`,
`BlzGetAbilityManaCost`, `BlzGetUnitAbilityCooldown`, `BlzGetUnitAbilityManaCost`, `BlzSetUnitAbilityCooldown`,
`BlzSetUnitAbilityManaCost` and the six `BlzGetAbility*Tooltip`. Measured with `tools/parity/probes/blz-ability-levels.j`
(`tools/oww.py parity ... --record`) on stock data whose levels differ: Lava Spawn cools 32, 32, 32 with a fourth
column of 35, Earth Shock costs 75, 75, 75 and 65.

- Cooldown and mana cost read **0 outside the ability's levels**: 0, -1, and 4 of a three-level ability, whatever its
  fourth data column holds (`JassAbilityLevel`, `api_abilitylevel.h`).
- A tooltip reads the **last entry** outside its list, fills in its `<code,field>` tags ("5 seconds") and keeps a
  Researchtip's `%d` (`G_ScriptTooltipString`, `hud_unit.c`; the command card formats `%d` on top).
- Ordinary tooltip setters keep a separate override for each ability rawcode and one-based rank. Empty text and
  writes outside the ability's ranks leave the current value alone. An out-of-range getter can read the last
  rank's override. A successful reload clears overrides before `EVENT_GAME_LOADED`, just as a new map clears them.
  See the [1.29.2 rank and reload probes](https://github.com/saschb2b/open-work-work/issues/1992#issuecomment-7721519479).
- Activated and research text setters replace existing entries in their own one-based profile lists. In 1.29.2,
  Immolation and Blizzard each have one research entry, so getters at ranks 2 and 3 read the rank-1 replacement.
  Blizzard has no activated text entry and rejects those writes. Empty and null writes leave prior text intact.
  A missing short text reads `Tool tip missing!`, and a missing activated or research description reads null.
- Ordinary and activated button positions have independent axes. Legal values are x = 0–3 and y = 0–2.
  An invalid write leaves the axis alone, and a missing authored axis reads 0. Both icon getters use `BTNTemp.blp`
  for missing art. An activated icon override can be read for an unknown rawcode. An ordinary icon write
  requires a known object, and neither icon setter accepts empty or null text. The retail normal card shows
  the written art and position on reselection. Activated and research text appear in their corresponding cards.
  Research art and placement keep their own authored values. These overrides disappear on reload.
  In the 1.29.2 Echo Isles probe for [#1997](https://github.com/saschb2b/open-work-work/issues/1997), set
  Immolation's ordinary icon to Footman at (2,1) and its activated icon to Rifleman at (1,1). Reselecting
  the Demon Hunter showed Footman, switching on showed Rifleman, and switching off and reselecting both
  showed Footman. The tooltip again read Activate Immolation over the Footman icon. The ordinary getters
  still returned Footman and (2,1). Button clicks and scripted orders agreed (`wc3_immolation_card`).
  Right-click autocast hints were outside this probe.
- A setter at level 0 writes nothing; one at level 1 sets what a rank 1 cast waits or pays.
- `BlzSetUnitAbilityManaCost` sets one rank of one unit's ability, as `BlzSetUnitAbilityCooldown` does, in the same
  `unitState_t.cooldown_sets` entry (`fields` says which of the two were set). Every cost read for that unit goes
  through `S_SpellUnitCost` (`s_spell.c`): whether the cast can pay, what it pays, the command card's cost, autocast,
  Mana Flare. Removing the ability forgets the cost.

The engine read every level as 0-based (level + 1), gave a tooltip's whole list past its last entry and left the tags
raw (#1462). Test: `wc3_blz_ability_levels.*`.

### Weapon index

1.29.2's weapon natives `BlzGet/SetUnitBaseDamage`, `DiceNumber`, `DiceSides` and `AttackCooldown` count weapons
from **1** (`tools/parity/probes/blz-weapon-index.j`, #1683): a Footman's index 0 reads 0 / 0 / 0 / 0.000 and its
index 1 11 / 1 / 2 / 1.350; setting index 0 changes nothing. Reforged counts from 0, and a map saved by a Reforged
World Editor was written for that (Footmen Frenzy passes 0), so the slot depends on the map: index - 1 below w3i
format 28 (`MAP_WIDE_INFO_FORMAT`), the index itself from 28 on (`JassWeaponSlot`, `api_unitfield.h`). The weapon
fields (`BlzGet/SetUnitWeapon*Field`) are Reforged natives and count from 0 on every map. The ability level natives
above stay 1-based on every map. Test: `wc3_blz_weapon_index.*`.

The base damage (`BlzGet/SetUnitBaseDamage`, the `ua1b` field) is the attack's whole stored `damageBase`: the
player's damage upgrades (`permanentDamageBonus`, research and damage tomes) and a Hero's primary attribute
included. 1.29.2 reads an Archer's 15 as 18 after Marksmanship (`tools/parity/probes/combat-upgrades.j`, #1804);
the read left the upgrade out and a write added it on top. Test: `wc3_base_damage_upgrades.*`.

### Invulnerability

1.29.2's `BlzIsUnitInvulnerable` answers the **inverse** of the unit's state (hero-effect probes, 40 units polled
every 0.2 s, #1658): true for every vulnerable unit, corpses and structures included, false after
`SetUnitInvulnerable(u, true)`. Scripts written for 1.29 test `not BlzIsUnitInvulnerable(u)` for invulnerable.
Blizzard fixed the native later, so the answer depends on the map as the weapon index does: the inverse below w3i
format 28, the state from 28 on (`JassReforgedMap`, `api_unitfield.h`). Test: `wc3_blz_invulnerable_inverse.*`.

Unit fields (field rawcodes; `JassUnit*Field` in `api_unitfield.h`):

- integer: `ubba`, `ubdi`, `ubsi` (gold bounty), `ulba`, `ulbd`, `ulbs` (lumber bounty), `ulev`, `udty`, `ustc`,
  `uagc`, `uinc`, `uclr`, `uclg`, `uclb`
- real: `uhpc` (current life), `umpc`, `uhpr`, `usca`, `usir`, `umvr`, `uacq`, `ustp`, `uagp`, `uinp`; `ussc` read only
- weapon: `ua1b`, `ua1d`, `ua1s`, `ua1t`, `utc1`, `ua1c`, `ua1r`, `udp1`, `ubs1`, `ua1z`

An unknown field returns false and logs once per rawcode. Bounty, level and Hero attribute gains are copied from
`UnitBalance` into `edict_t.runtime` on the first write (`G_RestatUnit`, `UNIT_BALANCE_RESTATED`); until then every
reader uses the table. `UNIT_WEAPON_RF_ATTACK_RANGE` is read one weapon slot up (index 1 is attack 1), as Footmen
Frenzy and community documentation use it (`BZ_COMPAT_GUESS`). Save version 156 carries the new `runtime` fields,
`unit_state->pause_count` and `jass.handicap_revive`.

Footmen Frenzy creates 256 dialogs at init (ten per-slot arrays over 25 slots); `MAX_JASS_DIALOGS` is 512 and
`MAX_JASS_DIALOG_BUTTONS` 2048.

## What 1.29.2 data cannot provide

These objects only exist in 1.31+ data. The map loads and plays without them; whatever uses them is missing or inert:

- Base abilities `Ahsb`, `Aotr`, `AIdg`, `Augf`, `Ahan`, `Augh` (`G_SetMapAbilityOverrides: no AbilityData base`), so the
  custom abilities `A0C1` and `A0IG` built on them do nothing.
- Unit bases `Nswt`, `ncco`, `nccu` and item base `scav`; the w3q also modifies `R004`, which no data set defines.
- Skin data (`war3mapSkin.w3u`, skin rawcodes in placements and `BlzCreateUnitWithSkin`): units use their base model.
- Frame UI (Footmen Frenzy's zoom slider is already stubbed by the map itself), sync data (its anti-maphack
  telemetry counts every player as silent; it never changes play) and OS key events.
- Observer slots 12-23 (see Player slots).
