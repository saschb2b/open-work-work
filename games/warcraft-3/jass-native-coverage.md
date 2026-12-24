# JASS Native Coverage

This document tracks the Warcraft III JASS host callbacks registered by
`games/warcraft-3/game/api/api_module.c`. The bundled `game/common.txt` is the
signature authority. HiveWorkshop references are useful for observable editor
and map-script behavior, but do not replace the native declarations.

In ordinary melee, `GetTournamentFinishSoonTimeRemaining` returns 0.0,
`GetTournamentFinishNowRule` returns 0, and `GetTournamentFinishNowPlayer` returns
a null player. The engine has no JASS tournament finish event context. Retail
1.29.2 returned these defaults on Echo Isles with a human and a computer.
`GetTournamentScore` reads current unit and structure costs plus living hero XP.
See [the ownership and timing controls](../../docs/games/warcraft-3/retail-score-experiments.md#tournament-score),
`wc3_jass_tournament_score.*` and `wc3_jass_tournament_finish.*`.

`UnitHasBuffsEx` and `UnitCountBuffsEx` use the same tally. They include the timed stock Devotion effect for a
matching aura filter, and both removal natives use its existing provider refresh schedule. See
[aura targets and overlays](../../docs/games/warcraft-3/aura-targets-and-overlays.md).

Cooldown control registers `UnitResetCooldown`, `BlzStartUnitAbilityCooldown`,
`BlzEndUnitAbilityCooldown`, and `BlzGetUnitAbilityCooldownRemaining`. They use the
same normalized per-unit cooldown records as normal casts. `BlzGetAbilityCooldown` reads the type's data (level
1-based, as every 1.29.2 Blz ability native: [ability levels](../../docs/games/warcraft-3/reforged-maps.md#ability-levels)). `BlzSetUnitAbilityCooldown` sets one rank of one unit's ability: `unitState_t.cooldown_sets` holds up to
`MAX_UNIT_COOLDOWN_SETS` entries of rawcode, 1-based level and seconds (`S_SpellSetUnitCooldown` in `s_spell.c`).
The rank's next cooldown (`S_SpellStartCooldown` through `S_SpellUnitCooldown`) and `BlzGetUnitAbilityCooldown`
read the entry, and `UnitRemoveAbility` forgets the ability's entries, as retail drops the ability object with its
fields. A unit that does not have the ability is ignored. `BlzSetUnitAbilityManaCost` sets one rank's mana cost in the
same entry (`S_SpellSetUnitCost`), which every cost read of that unit's ability takes (`S_SpellUnitCost`) and
`BlzGetUnitAbilityManaCost` reads. The 1.31 `BlzSetAbility*Field` natives are not registered. See
[ability identity and cooldown ownership](../../docs/games/warcraft-3/ability-system.md#rawcode-and-procedure-identity).

`SetUnitUseFood(unit, false)` holds the unit's food used at zero (`food_t.nofood` in `units/g_food.c`) through revival,
owner changes and upgrades; `true` charges the authored `fused` again. World Editor names the action "Enable/Disable
Supply Usage" (`TriggerStrings.txt`), so food the unit provides (`fmade`) is left alone. Tests:
`wc3_food.unit_use_food_off_holds_supply_usage_at_zero_until_turned_on`,
`wc3_custom_maps.set_unit_use_food_takes_a_unit_out_of_its_owners_food`,
`wc3_custom_maps.unit_ability_cooldown_is_set_per_unit_and_level` and
`wc3_save.unit_cooldown_sets_and_food_switch_round_trip`.

`IsItemSellable` reads the item type's `ItemData.sellable` (World Editor: "Can Be Sold By Merchants"; no native
changes it). `IsItemPawnable` reads the same effective flag a shop's sale check does (`G_ItemIsPawnable` in
`g_items.c`): the per-item `SetItemPawnable` override, else `ItemData.pawnable` ("Can Be Sold To Merchants"). Both
were unregistered until Thien Kiem v6.5's full-inventory trigger unwound at `IsItemSellable`. Test:
`wc3_item_sellable_pawnable.natives_read_item_data_and_the_pawnable_override`.

Reforged-era maps get the 1.31+ declarations from the bundled `common.txt` (loaded for what the data set's
`common.j` lacks) plus the unit stat, unit field, effect and frame-placeholder natives listed in
[Reforged-era maps](../../docs/games/warcraft-3/reforged-maps.md#natives).

The item text natives read the authored name, description, short tooltip, extended tooltip and icon until a
script changes one. A setter takes an item handle but overrides that field for its rawcode in the current map.
Existing siblings and new items of that type read the same value. An explicit empty string stays empty.
Inventory reads the same name, extended text and icon overrides. Retail 1.29.2 restores the authored fields on
reload, before `EVENT_GAME_LOADED` runs, so the overrides are transient. See
[#1998](https://github.com/saschb2b/open-work-work/issues/1998#issuecomment-7721367106) and `wc3_jass_item_type_text.*`.

`TimerStart(timer, timeout, periodic, null)` is legal and starts or resets the
timer without an expiration callback. `TimerStart` must detect that null before
calling strict `jass_checkcode()`; non-null handlers still require the exact
`code` type. Blizzard's Human02 startup path uses this during cutscene
fast-forward or ESC skip. HiveWorkshop's timer reset examples confirm the same
native behavior, commonly followed by `PauseTimer` when resetting getter state.

`PreloadStart` and `PreloadEnd` clear the host's recorded lines for `PreloadGenEnd`.
`PreloadRefresh` and `PreloadEndEx` remain no-ops. Asset preloading and `Preloader`
execution remain unimplemented. Both `AutomationTestStart` and `AutomationTestEnd`
take a test name in 1.29.2 and return without stopping ordinary map triggers.
The supplemental declarations differ on the end marker. The data's own declaration
takes precedence. See `wc3_script_boundaries` and the preload file measurements.

`DestroyTrigger` retires every live event registration owned by the trigger,
clears queued `responseTo` references, and disables the trigger without freeing
its map-lifetime object underneath an executing callback. This is stronger
than `DisableTrigger`, which preserves registrations for later re-enabling.

The AI-only `UnitInvis(unit)` native reports intrinsic active invisibility through `S_UnitHasInvisibilityState()`; it
does not incorporate owner/shared vision or detector coverage. Stock `common.ai` calls it separately from
`IsUnitDetected(target, ai_player)`. The latter and `IsUnitInvisible(unit, player)` remain placeholders in
`api_unit.h`; their player-relative meanings must not be folded into `UnitInvis`. See
[Warcraft III Invisibility](../../docs/games/warcraft-3/invisibility.md#ai-and-jass-queries).

The expansion native family shares one per-AI-player candidate selected by `GetNextExpansion()`. It chooses a viable,
unclaimed harvestable gold mine and returns `0`, or `-1` when none is available. `GetExpansionX/Y`, `GetExpansionFoe`,
and `GetExpansionPeon` all query that selected mine. `SetExpansion(peon, hallId)` validates the supplied worker and
hall rawcode, then routes placement through `G_IssueBuildOrder`; ordinary placement, resources, race-specific builder
behavior, and town discovery remain owned by the construction and town systems. The candidate remains selected after
a failed request for retries. Candidate ranking, blocker radius/priority, worker preference, and hall placement offset
are `BZ_COMPAT_GUESS` policies documented in [Player AI](../../docs/games/warcraft-3/player-ai.md).

## Rawcode conversion checks

`make test-jass-rawcodes` checks native arguments and results against each
bundled script declaration and runs `Scripts/test_host_rawcodes.j` through
the standalone `+set jass_test` entry point. The script verifies both
directions using the JASS integer 1751543663 and `hfoo`'s UnitUI name `footman`.
This entry point runs before map and entity initialization, after loading the
unit tables (`InitUnitData`) that `UnitId` and `UnitId2String` read. The in-engine
`wc3_rawcode` suite exercises orders on spawned units.

## Baseline

The registry currently contains 1549 callbacks. The last conservative source
audit snapshot now classifies 502 as implemented and 334 as clear placeholders
across 836 callbacks (60.0% overall at that snapshot). Newer registrations,
including `GetUnitAbilityLevel`, are not folded into the implementation split
below yet. This count treats a callback as a placeholder only when it ignores its
arguments and unconditionally returns no value, zero, false, or a null handle.
A working `returns nothing` callback also returns zero at the C ABI boundary, so
raw `return 0` counts are not meaningful.

| Module | Registered | Implemented | Placeholder |
| --- | ---: | ---: | ---: |
| `api_misc.h` | 317 | 190 | 127 |
| `api_unit.h` | 144 | 83 | 61 |
| `api_player.h` | 86 | 43 | 43 |
| `api_trigger.h` | 48 | 26 | 22 |
| `api_camera.h` | 42 | 39 | 3 |
| `api_sound.h` | 35 | 10 | 25 |
| `api_leaderboard.h` | 27 | 27 | 0 |
| `api_math.h` | 26 | 18 | 8 |
| `api_group.h` | 25 | 18 | 7 |
| `api_quest.h` | 24 | 22 | 2 |
| `api_destructable.h` | 22 | 17 | 5 |
| `api_item.h` | 16 | 10 | 6 |
| `api_effect.h` | 13 | 13 | 0 |
| `api_cinefilter.h` | 10 | 10 | 0 |
| `api_test.h` | 1 | 1 | 0 |

The codebase already exceeds 50% of all registered callbacks. "Populate 50% of
the original placeholder baseline" is a different target: 180 of the original
360 placeholders, yielding 656 implemented callbacks (78.5% overall). Recount whenever callbacks are added
to the registry or a placeholder begins consuming authoritative state.

Issue #418 campaign-audit JASS native families now implemented: `SetCaptainHome`, `SetStagePoint`, `ShiftTownSpot`, `SuicideUnit`, `SuicideUnitEx`, `SuicidePlayer`, `MergeUnits`, `GetUpgradeGoldCost`, `GetUpgradeWoodCost` (plus the historical Open Work Work `GetUpgradeLumberCost` alias; all in `api_ai.h`), `EnumItemsInRect` / `GetEnumItem` (items in rect, mirrors `EnumDestructablesInRect`; boolexpr filter TODO), `GetChangingUnit` / `GetChangingUnitPrevOwner` (ownership-change event context, eventValue = prev_owner+1), `SetUnitUserData` / `GetUnitUserData` / `UnitSetUsesAltIcon` (unit state fields). Stubs added: `SetCampaignMenuRaceEx`, `SetAltMinimapIcon`, `DoNotSaveReplay`. Bot AI signatures for `SetCaptainHome` and `SuicideUnit*` take the player as explicit arg 1 (not from context); scripts call `GetAiPlayer()` to supply it. `EnumItemsInRect` evaluates arg 2 (boolexpr) with `GetFilterItem` bound to the candidate, then invokes arg 3 (actionFunc) with `GetEnumItem` bound. Nested enumerations restore the outer context. `currentenumitem` is defined alongside `G_IsItem` in `g_items.c`.

`GetFilterDestructable()` and `GetEnumDestructable()` resolve the currently
enumerated destructable while an `EnumDestructablesInRect` action runs. The
enumerator saves and restores that context so a nested enumeration does not
clobber the outer callback. Its non-null `boolexpr` filter argument is still
ignored; `EnumDestructablesInRectAll` passes null, which is sufficient for
UndeadX04's wall-destruction trigger. The nested-context regression is
`wc3_destructable.enum_filter_getter_tracks_and_restores_nested_destructables`.

`GetUpgradeGoldCost` and retail `GetUpgradeWoodCost` query the level after the one `GetUpgradeLevel` counts for the current AI player, research under way included, and reuse the authoritative `UpgradeData.slk` base/mod cost helpers; an unknown upgrade returns zero, one with all levels in goes on by the same rule (#3016). `ShiftTownSpot` owns a persistent `bot_t` construction-search override consumed only by AI building placement, leaving town halls, workers, harvesting, and captain state untouched. See [AI Upgrade Costs And Town Spot](../../docs/games/warcraft-3/ai-upgrade-costs-and-town-spot.md).

`GetAllyColorFilterState` / `SetAllyColorFilterState` now own per-local-player minimap presentation state instead of one process-global placeholder. State `0` keeps the local player white while preserving resolved player colours for other ordinary contacts; states `1` and `2` drive self/allied/hostile/neutral relationship colours in the automatic minimap contact renderer. State `2`'s retail world-model recolouring is still separate presentation work. `Get/SetCreepCampFilterState` remains the existing placeholder state until creep-camp marker generation has a real consumer; `EnableMinimapFilterButtons` UI controls are also incomplete. See [Minimap Markers](../../docs/games/warcraft-3/minimap-markers.md).

`AddIndicator` and `UnitAddIndicator` are implemented as local transient presentation rather than widget state.
The game sends the widget entity number plus clamped RGBA to each applicable client, which reuses the ordinary
terrain-conforming selection circle for two flashes without changing authoritative selection membership. This also
covers Blizzard.j's `UnitAddIndicatorBJ`, whose wrapper calls the generic `AddIndicator` native with a unit widget.

`SetUnitColor` publishes a per-unit replaceable team-color override without changing unit ownership. The presentation payload is packed into `effect_flags` as `playercolor + 1`, while persistent explicit-unit state carries a separate override flag so `PLAYER_COLOR_RED` remains distinct from the zero/default owner-color state across game-cache restore. `SetPlayerColor` also updates existing units still displaying the player's previous color, and `SetUnitOwner` honors its `changeColor` argument. Initial unit presentation resolves Warcraft's `utco`/`utcc` and `war3mapUnits.doo` custom-color precedence before falling back to the owner's configured player color. Ranged missiles, unit-attached model effects, selected portraits, placement previews, and rally indicators now consume the same resolved/configured color paths rather than falling back to the owner slot number; see [Team Colors](../../docs/games/warcraft-3/team-colors.md).

`SetUnitVertexColor` now retains a persistent clamped RGBA override in WC3 game state and publishes visible overrides through the existing per-frame game datagram rather than widening `entityState_t`. The client keeps an explicit-validity tint cache so alpha `0` is distinct from the renderer's historical "unset tint" sentinel, then the MDX renderer reuses its existing per-instance geoset-colour multiply and translucent-layer path. Authored `UnitUI.slk` RGB defaults and invisibility-alpha parity remain separate gaps; implemented JASS texttag presentation is described in [Multiboard And TextTag](../../docs/games/warcraft-3/multiboard-and-texttag.md). `SetWaterBaseColor` is implemented via a generic scene color contract; see [Water Base Color](../../docs/games/warcraft-3/water-base-color.md). See [Unit Vertex Color](../../docs/games/warcraft-3/unit-vertex-color.md).

`SetTerrainFogEx` and `ResetTerrainFog` now own persistent WC3 environmental distance-fog state and publish it through the generic `CS_SCENE_FOG` presentation contract. `SetTerrainFogEx` retains style/start/end/density/RGB, while `ResetTerrainFog` restores the merged `[TerrainZFog]` row every map starts in. Style 0 draws linear from start to end, styles 1 and 2 the exponential curves in the density, as 1.29.2 does (#991); legacy `SetTerrainFog` remains a separate gap. See [Environmental Terrain Fog](../../docs/games/warcraft-3/environmental-fog.md).

Coverage is not conformance. `SetUnitAnimation` now resolves the unit type's Required Animation Names and
`AddUnitAnimationProperties` mutates the same per-unit tag set before reselecting the logical animation; see
[Required Animation Names](../../docs/games/warcraft-3/unit-animation-properties.md). `SetUnitAnimationByIndex`, `QueueUnitAnimation`
and `SetUnitAnimationWithRarity` follow 1.29.2 too. `SetDoodadAnimation` and `SetDoodadAnimationRect` now select matching
map-scenery edicts by rawcode and area, play authored MDX sequences, honor `nearestOnly`, draw numbered variants by
their rarity, and implement the retail `show`/`hide` special names. Doodad `soundon`/`soundoff` remains a separate audio
presentation gap, so those natives are still partial rather than full conformance; see
[Scripted Doodad Animation](../../docs/games/warcraft-3/doodad-animation.md). Several callbacks consume state but still violate
their JASS contract and therefore need a `partial` status in any future generated
ledger. The effect module now has functional independent handles for
`AddSpecialEffect*`, `AddSpellEffect*`, and `DestroyEffect`. The three weather
effect callbacks now consume their arguments and own stable map-lifetime handles,
so they are no longer placeholders; weather presentation remains partial where
`Weather.slk` ambient sound/fog details are not yet implemented; weather variation, latitude,
head/tail composition, and authored head/tail UV curves are handled by the renderer. Target effects
currently implement only the `overhead` attachment specially, and `LIGHTNING` spell effects remain
unsupported, so those paths are partial rather than proof of full retail
conformance. See [Ability, Buff, And Item Presentation Effects](../../docs/games/warcraft-3/ability-and-item-effects.md) and [Weather](../../docs/games/warcraft-3/weather.md).

Natural creep sleep now consumes the authored `UnitData.canSleep` flag and implements `UnitAddSleep`, `UnitCanSleep`,
`UnitIsSleeping`, and `UnitWakeUp` against a natural-sleep state distinct from the Dreadlord `AUsl`/`BUsL` status.
`UnitCanSleepPerm` recognizes `Sleep Always` (`Asla`), while `UnitAddSleepPerm` remains a placeholder until Asla's
ability-owned `Sleep Once` / player-slot semantics are modeled. See [Neutral Creep Sleep](../../docs/games/warcraft-3/creep-sleep.md).

The five classic Way Gate natives are implemented in `api_unit.h`: `WaygateGetDestinationX`, `WaygateGetDestinationY`, `WaygateSetDestination`, `WaygateActivate`, and `WaygateIsActive`. They operate on the same `Awrp`-owned runtime state used by explicit Smart traversal; activation honors both `true` and `false`, and destination coordinates are arbitrary points rather than paired-gate handles. The synthetic JASS regression installs an `Awrp` AbilityData row before `UnitAddAbility`, so the native contract is exercised through a valid runtime gate. See [Way Gates](../../docs/games/warcraft-3/way-gates.md).

The Warcraft Blight native family is no longer a placeholder. `SetBlight`, `SetBlightRect`, `SetBlightPoint`, and `SetBlightLoc` mutate the same game-owned `level.blight` state used by building placement and Blight-only regeneration; `IsPointBlighted` queries that state directly. The setter `player` argument is validated but Blight remains global terrain state, matching the player-less query contract. See [Blight](../../docs/games/warcraft-3/blight.md). Client terrain presentation and preview synchronization are implemented separately from this native simulation coverage and are not validated by these native tests.

`KillUnit`, `SetUnitState(UNIT_STATE_LIFE, 0)`, and `SetWidgetLife(widget, 0)` must use the normal death transition
rather than only writing life to zero. For units, the transition selects the model's `Death` sequence, publishes
unit/player death events, clears orders and selection, updates pathing/FOW state, and starts the corpse/decay lifecycle.
For destructables, it runs the destructable death path. Bypassing the owning death callback leaves death events,
presentation, and gameplay cleanup inconsistent with the native contract.

For `SetUnitState`, the maximum life and mana selectors are read-only. Use `BlzSetUnitMaxHP` or
`BlzSetUnitMaxMana` to change those ceilings. Each Blz setter keeps the absolute current value, capped at the
new maximum with a floor of zero for the current value. The maximum itself can be zero or negative. A nonpositive
maximum life kills a live unit. A later maximum write on a corpse leaves it dead.

A `SetUnitState` life write at or below 0.405 kills a live unit. The Lost Temple probe measured fresh Footmen
at 0.4, 0.4049 and 0.405 as dead at zero, with 0.4051 and 0.5 still alive. Writing 0.4 or 100 to the existing
corpse stores the raw life and leaves the death flag set. See [death events](../../docs/games/warcraft-3/trigger-events.md#death-events-from-a-script-kill).

The Lost Temple controls for [#2001](https://github.com/saschb2b/open-work-work/issues/2001) established four 1.29.2
unit native contracts:

- `BlzIsUnitSelectable` reads true for the measured Footman, Farm, Sentry Ward, Locust unit, hidden unit, paused unit
  and retained corpse. It reads false for null. The native uses handle validity independently of command selection.
- `BlzGetLocalUnitZ` reads the current fly height. The Footman read 0 over raised ground and the Gryphon read 240,
  then 123 after a fly height change. The native shares `GetUnitFlyHeight`. `BlzGetUnitZ` reads terrain height.
- `BlzUnitInterruptAttack` ends a direct chase or a pending melee or ranged swing and allows normal reacquisition.
  The pending swing's cooldown is cleared with its damage point. A Footman's interruption after its hit retained
  the order and the full 1.35-second attack cadence. Move, point attack-move and patrol also kept their orders.
- `BlzUnitCancelTimedLife` expires a running or paused timed-life status immediately. The usual death transition
  clears orders and delivers player-unit then unit death inside the call. A unit with only the summoned type lives.
  An untouched timer still expires at its deadline.

The `wc3_jass_blz_unit_natives.*` tests exercise these calls through the JASS registrations.

Known examples include:

- `GroupAddUnit` and `GroupRemoveUnit` are declared to return `boolean`, but the
  current callbacks push no return value.
- `ForceEnumPlayers` and its variants do not yet evaluate filters.
- `ForcePlayerStartLocation` changes the index but does not reserve it against
  random placement.

Use four statuses when maintaining the ledger: `implemented`, `partial`,
`placeholder`, and `unregistered`. A callback becomes implemented only when it
consumes every argument, returns the declared JASS type, owns handle lifetime,
and has a behavior-level test.

## State Ownership

Use three distinct lifetimes. Do not widen the networked `PLAYER` struct merely
because a JASS type is named `playerstate`.

| Lifetime | Owner | Examples |
| --- | --- | --- |
| Map setup | `level` or a mutable map-setup snapshot | game type, map flags, placement, speed, difficulty, density, start-location priorities |
| Player setup/runtime | `game.clients[]` and server-only WC3 client fields | controller, race preferences, tax rates, handicap, tech state |
| Client-visible runtime | `PLAYER ps` | resources, food, team, race, color, camera target/bounds/Z/clip planes, UI state |

`war3map.w3i` remains authoritative initial data. The JASS `config()` function
reconstructs and may override map/player setup before `main()` starts. Setup
callbacks therefore need mutable per-level state initialized from `MAPINFO`;
casting away `level.mapinfo` constness is not the long-term ownership model.

Camera state is client-visible runtime state rather than mutable map metadata: `level.camera_bounds` is initialized from W3I and `SetCameraBounds` replaces that one map-global rectangle. Snapshot fields carry target Z offset and near/far clipping planes; `G_RunClients()` always writes `ps.znear`/`ps.zfar` from the current or lerped `CAMERASETUP`, and `CreateCameraSetup` defaults both clip planes so an Apply cannot send a zero far plane. The client copies those samples with no keep-previous fallback. The client clamps predicted targets with `CM_GetWorldBounds()`. `GetCameraMargin` is not a direct read of the W3I complement integers: it returns the geometric inset between the complement-derived playable rectangle and the W3I default camera rectangle. This distinction matters because World Editor generated `SetCameraBounds` calls use playable-edge constants plus/minus `GetCameraMargin`.

## Player Result / End-Game Lifecycle

`PLAYER_STATE_GAME_RESULT` initializes to `PLAYER_GAME_RESULT_NEUTRAL` (3). The actual match result replaces this
default when `RemovePlayer` runs. `PLAYER_STATE_PLACED` initializes to 1 for the human and computer players.
The loader uses the controller after `config()` and lobby resolution. Empty and built-in neutral slots start
unplaced. `ForcePlayerStartLocation` marks a slot placed, while `SetPlayerStartLocation` only assigns a location.

`RemovePlayer` now consumes all four `PLAYER_GAME_RESULT_*` values, stores the result in
`PLAYER_STATE_GAME_RESULT`, marks the runtime player slot `PLAYER_SLOT_STATE_LEFT`, stops that player's bot, and
publishes `EVENT_PLAYER_VICTORY` / `EVENT_PLAYER_DEFEAT` for the two corresponding results. Repeated removal is
idempotent. `TIE` and `NEUTRAL` record the result and slot transition without inventing victory/defeat events.

`DisplayTimedTextFromPlayer(toPlayer, x, y, duration, message)` announces a result to the others: `CustomDefeatBJ`
and `CustomVictoryBJ` pass `PLAYER_DEFEATED` / `PLAYER_VICTORIOUS` in multiplayer, `MeleeDefeatDialogBJ` and
`GameOverDialogBJ` pass `PLAYER_LEFT_GAME`. `toPlayer` names the sender ([jassdoc](https://lep.duckdns.org/jassbot/doc/DisplayTimedTextFromPlayer)
calls it `fromPlayer`): every player is shown the text, or only the machine of a `GetLocalPlayer` branch, with
`GetPlayerName(toPlayer)`, uncoloured, for the first `%s`. A later `%s` or another formatter prints garbage on retail
and stays as written here; a text without `%s` is shown unchanged. The message may be a map `TRIGSTR_` in any language.
Test: `wc3_custom_maps.text_from_player_shows_everyone_the_players_name`.

The native FDF `GameResultDialog` remains a temporary compatibility fallback while the generic ScriptDialog native
family is incomplete. Result presentation is queued by `RemovePlayer` and normally flushed after JASS result events;
if the player is in `CLIENT_UI_CINEMATIC`, the fallback normally waits until cinematic UI returns to gameplay. Stock
Blizzard.j single-player result dialogs are the exception: `CustomVictoryBJ` / `CustomDefeatBJ` call `RemovePlayer`
and then `PauseGame(true)`. A result event published from that late JASS action must be drained before the pause can
stop future simulation frames, and the fallback may then display over cinematic UI because the paused scheduler cannot
advance that UI state. Result presentation now uses the same client-managed `svc_window` path as the other in-game
menus, so it draws above the still-suppressed cinematic HUD without changing `playerState_t.uiflags`. The window is
modal/unique, does not acquire a second client-owned pause, and cannot be dismissed with Escape; its buttons close the
window while forwarding the existing result commands. `GameResultBackdrop` reuses the loaded Esc-menu backdrop art
for a consistent race-skinned menu panel and extends one action row below the nominal dialog bounds so the authored
Quit button remains inside that panel. The fallback still uses `GlobalStrings.fdf`
`GAMEOVER_*` labels where available, including a single-player defeat-only Reduce Difficulty action. The action validates the result on the server and restarts using the preserved current/default difficulty pair.

DotA 6.83d's compiled map script references 525 natives, 137 of them unregistered.
The patch-1.24 hashtable family (`InitHashtable`, `GetHandleId`, `StringHash`, typed
`Save*`/`Load*`/`HaveSaved*`/`RemoveSaved*`/`Flush*`) is registered in
`api_hashtable.h` with a host-owned `level.hashtables[]` registry and typed nested-handle
save/load (the hashtable payload was introduced in format version 31). Multiboard/texttag DotA surfaces are registered as
server-owned state ([multiboard-and-texttag.md](../../docs/games/warcraft-3/multiboard-and-texttag.md)); multiboards use the
server-authored HUD and texttags publish keyed generic world-text events. Remaining DotA holes are shop events and hero attributes. See
[DotA Custom-Map Playability](../../docs/games/warcraft-3/dota-map-playability.md) and [Save/Load](../../docs/games/warcraft-3/save-load.md).

`EndGame`, `ChangeLevel`, `RestartGame`, and `DisplayLoadDialog` cross the existing typed `gi.RequestSession` session boundary.
`EndGame` returns the local client to the frontend, `ChangeLevel` loads the requested map, `RestartGame` reloads the
current `map` cvar, and `DisplayLoadDialog` opens the in-game Load panel, entering the frontend load-game screen only
when that panel is unavailable. `ForceCampaignSelectScreen` is different:
stock `SetCampaignAvailableBJ` calls it while an ending cinematic can still be running, so the native only latches campaign
selection as the destination for the eventual `EndGame`. This is required by `Prologue02`, whose `NextLevelPrep` unlocks
the Human campaign before a long final cinematic and calls `CustomVictoryBJ` only after that cinematic finishes.
`SetTutorialCleared`, `SetCampaignAvailable`, and `SetMissionAvailable` now persist their profile availability state to
`campaign-progress.orcp`, so those Prologue02 unlocks are durable before the eventual frontend transition. See
[campaign-progress.md](../../docs/games/warcraft-3/campaign-progress.md). When `doScoreScreen` is true, the server freezes an outgoing score snapshot, presents the ScoreScreen.fdf-rooted modal, and resumes the previously resolved destination on Continue. Missing FDF fails open to the destination.

`PlayModelCinematic` now queues the authored MDL path to an isolated MDX
model scene in the client; this works even when no new map/menu action follows.
It advances non-looping model sequences with embedded cameras and defers
session transitions until playback completes or is skipped. Sequence start,
exact music, native JASS blocking and MRF morph effects are not retail-exact;
see [Campaign AI and model cinematics](../../docs/games/warcraft-3/campaign-ai-model-cinematic.md)
for `BZ_COMPAT_GUESS` details. `UnitIgnoreAlarm` flags buildings only and silences
no alert, as measured; `SetAmphibious`, `TeleportCaptain`, and
associated captain operations are registered with documented approximations.

`PlayCinematic` now queues `Movies\<name>.mpq` through `gi.QueueMovie`. When the script subsequently requests a map/menu
session action, the client pauses the outgoing simulation, plays the pre-rendered movie through the optional FFmpeg
backend, then resumes that deferred action after EOF or Escape. Builds without `FFMPEG=1` leave the native harmless and
continue the session transition. `SetOpCinematicAvailable` and `SetEdCinematicAvailable` are still incomplete; campaign
movie unlock persistence and camera-button rows remain follow-up work. See [pre-rendered-movies.md](../../docs/games/warcraft-3/pre-rendered-movies.md).

`GetDefaultDifficulty` / `SetDefaultDifficulty` now own a per-level default distinct from mutable
`GetGameDifficulty()` state. Fresh campaign map startup seeds both values from the archived, strictly parsed
`wc3_campaign_difficulty` preference; other fresh maps use Normal. Scripts can change current and default
independently. See [Game difficulty](../../docs/games/warcraft-3/game-difficulty.md) for initialization,
preference persistence and remaining restart/save-load gaps.

The generic `Dialog*` and dialog/button event natives now have bounded registries, server-authoritative click dispatch, keyboard hotkey routing (`GetLocalizedHotkey` from `UI\MiscUI.txt [Hotkeys]`), per-player multiplayer `DialogAddQuitButton` exits and score screens, and local modal-window presentation; see [JASS dialogs](../../docs/games/warcraft-3/jass-dialogs.md). Still incomplete: pixel-accurate retail score-screen field binding, Reduce Difficulty/observer-on-death result policy, and result-dialog ownership of single-player modal pausing. The score-screen modal uses the existing pause model.

Player-score accounting now supplies the engine-side foundation for that future screen. `GetPlayerScore` is
registered and reports completed training/construction, unit/Hero/building kill credit, food maxima, item pickups,
neutral-unit hiring, and resource income/upkeep counters. Resource income also updates the cumulative gathered
player states, and explicit JASS `SetPlayerState` writes synchronize the corresponding score sources.
`PLAYER_SCORE_TECH_PERCENT`, `PLAYER_SCORE_UNIT_TOTAL`, `PLAYER_SCORE_HERO_TOTAL`,
`PLAYER_SCORE_RESOURCE_TOTAL` and `PLAYER_SCORE_TOTAL` now return explicitly tagged, unverified best-guess formulas (NOT retail-validated). See [score-screen.md](../../docs/games/warcraft-3/score-screen.md).

## Campaign Game Cache

Campaign cache natives use a `gameCache_t` JASS handle plus committed storage.
`Store*` always mutates only the handle; persistence happens at the explicit
`SaveGameCache` call. `wc3_gamecache_mode` defaults to `disk`, which commits to
both process memory and the Open Work Work sidecar for cross-process campaign
carry-over. `memory` keeps committed state process-local, while `disabled` makes
new cache handles start empty and makes `SaveGameCache` a successful non-persisting
operation for cache-miss testing. Scalar typed values support
store/get/have/flush, while `StoreUnit` snapshots the unit rawcode, Hero
progression (including unspent skill points and learned ranks), health/mana,
unit colour, and inventory IDs/charges. `RestoreUnit` creates a fresh unit for
the requested player and reapplies that snapshot. See
[campaign-game-cache.md](../../docs/games/warcraft-3/campaign-game-cache.md) for the lifecycle and private
on-disk format.

The `SyncStored*` callbacks remain **partial**: they validate/consume their
arguments but do not implement multiplayer synchronization.
`ReloadGameCachesFromDisk` is registered and succeeds for the campaign import
path: Open Work Work loads each disk-backed cache when `InitGameCache` creates its
handle, which matches Rexxar scripts that call reload immediately before
creating those handles. Refreshing cache handles that already exist is not
implemented.

## Rally getters

`GetUnitRallyPoint`, `GetUnitRallyUnit`, and `GetUnitRallyDestructable` are registered against the producer-owned rally state documented in [rally-points.md](../../docs/games/warcraft-3/rally-points.md). The point getter resolves current widget coordinates; the typed widget getters return only matching unit/destructable targets. String-based `setrally` orders are implemented. Numeric order-ID parity remains partial because the engine still lacks the general Warcraft order-ID table.

## Runtime Error Reporting

`jass_rterror()` records the error on the root VM and aborts the current
coroutine. Reporting belongs to `JASSHOST.RuntimeError`; `jass_sethost()` uses
the standard `JASS runtime error:` stderr reporter when the host omits it.

In engine tests, `run_test_jass_error(source, expected)` installs a silent host
reporter and compares the recorded error with `expected`. Use it for deliberate
negative paths so expected failures do not resemble test-run failures. Ordinary
`run_test_jass()` calls print captured errors as `JASS test error:` before
returning false.

## Code Callback Representation

Every declared function used as a JASS `code` value retains its `LPCJASSFUNC` declaration, including native functions.
`jass_pushfunction()` must not replace a native declaration with the separately allocated `jasstype_cfunction` wrapper used for
raw host calls. A script argument typed as `code` copies its value by pointer; copying that wrapper and later treating it as a
`JASSFUNC` makes the wrapper's first word (the C function address) appear to be `func->args`. On AArch64 this produced the issue
#410 crash in `jass_call_impl()` while iterating the apparent argument list. Dispatch resolves `func->nativefunc` only when the
retained declaration is invoked.

The `jass_syntax.native_code_survives_script_argument` regression, which forwarded a declared native callback through a script
`code` parameter, stored it in a host callback, and invoked it later, lived in the removed Galaxy suite. No Warcraft III test
covers this contract yet.

## Map Configuration Contract

The following callbacks form one coherent setup subsystem:

- `SetMapName` and `SetMapDescription` replace map metadata for the current
  level. Their strings must outlive the JASS stack and be released at shutdown.
- `SetTeams` and `SetPlayers` set configured counts, clamped to map capacity.
  `GetTeams` and `GetPlayers` return those configured counts, not hardcoded
  engine maxima.
- `DefineStartLocation` and `DefineStartLocationLoc` set indexed map positions.
  The existing implementation writes `MAPINFO.players[].startingPosition`.
- `SetStartLocPrioCount` sizes the valid priority slots for one start location.
  `SetStartLocPrio` stores both the other start-location index and the
  `startlocprio` enum. The two getters return those exact values.
- `SetGameTypeSupported` toggles one bit independently. The selected game type
  is separate state returned by `GetGameTypeSelected`.
- `SetMapFlag` toggles one map flag independently; `IsMapFlagSet` tests it.
- Placement, speed, difficulty, and resource/creature density are enum-valued
  setup fields with direct setter/getter round trips.

`ForcePlayerStartLocation` is not merely an alias for
`SetPlayerStartLocation`: it also reserves that location so random placement
cannot assign it to another player.

`SetEnemyStartLocPrioCount` and `SetEnemyStartLocPrio` store ordered enemy
preferences separately from allied preferences. Both tables survive save/load.
Automatic melee start assignment using these priorities remains unimplemented.
`SetPlayerName` updates the player's name.

## Player Configuration Contract

`SetPlayerUnitsOwner` returns without changing existing owners or firing change events in the
[Lost Temple controls](../../docs/games/warcraft-3/trigger-events.md). Use `SetUnitOwner` for a direct transfer.

- `SetPlayerRacePreference` updates a bitmask. `RACE_PREF_*` values can be
  combined; `IsPlayerRacePrefSet` tests membership rather than equality.
- `SetPlayerRaceSelectable` and `GetPlayerSelectable` are a boolean round trip.
- `SetPlayerController` and `GetPlayerController` store the configured
  `mapcontrol` value. Lobby choices may override the initial W3I controller.
- `SetPlayerTaxRate` stores a directional source-player to other-player rate,
  keyed by resource `playerstate`; `GetPlayerTaxRate` reads the same cell.
- `SetPlayerOnScoreScreen` controls score-screen inclusion only. It is not a
  generic connected/playing flag.
- `SetPlayerState`, `GetPlayerState` and trigger limits use `G_PlayerStateSlot`.
  States 0 through 15 use `ps.stats[]`, 16 uses the lumber score and 25 uses
  `jass.no_creep_sleep`. The HUD owns stat slots 16 and up.
- `GetPlayerSlotState` distinguishes empty, playing, and left. Deriving only
  empty/playing from W3I cannot represent a player that left at runtime.
  A LAN player whose connection is lost stays `PLAYER_SLOT_STATE_PLAYING` while the host holds the slot for a
  rejoin; it becomes `PLAYER_SLOT_STATE_LEFT` (`playerScript_t.left`) and `EVENT_PLAYER_LEAVE` fires only when the
  slot is given up ([LAN rejoin](../../docs/architecture/network.md#lan-rejoin-protocol-29)).
- `SetPlayerHandicap` and `SetPlayerHandicapXP` take multipliers (1.0 = 100%), as Blizzard.j's `*BJ` wrappers show
  (`percent * 0.01` in, `* 100` out); the getters return the stored value. `SetPlayerHandicap` also rescales the
  player's units' hit points ([player handicap](../../docs/games/warcraft-3/game-difficulty.md#player-handicap)).
- Tech maximums and researched levels use the keyed `game.clients[].tech` table rather than `ps.stats[]`. `SetPlayerTechMaxAllowed`, `GetPlayerTechMaxAllowed`, `AddPlayerTechResearched`, `SetPlayerTechResearched`, `BlzDecPlayerTechResearched`, `GetPlayerTechResearched`, and `GetPlayerTechCount` round-trip through that state. `BlzDecPlayerTechResearched(p, techid, n)` is `G_AddPlayerTechResearched(client, techid, -n)`: the level falls by `n`, never below 0, and the same level change that completion and `AddPlayerTechResearched` apply takes the upgrade's unit effects back ([lowering research](../../docs/games/warcraft-3/research-and-upgrades.md#lowering-research)). The table uses `-1` internally for an unlimited maximum. The getter returns `INT32_MAX` for the default and after a script resets the limit to `-1`. Non-negative limits read back exactly. W3I technology-unavailability entries seed a maximum of zero before map scripts may override it. Build and train command availability consume the same state, and mutations invalidate the owning player's command card for deferred refresh after simulation. The table is bounded by `MAX_PLAYER_TECH_STATE` and reports exhaustion rather than silently overwriting state. The bundled `game/common.txt` declares `GetPlayerTechResearched` as `boolean`, so it reports whether the exact rawcode has a researched level above zero; `GetPlayerTechCount` returns the exact-rawcode count/level. Both currently ignore technology-equivalence expansion when `specificonly` is false because equivalence groups are not represented yet. Ability availability remains separate work.
- A player always has passive alliance with itself. `SetPlayerAlliance(p, p, ALLIANCE_PASSIVE, false)` leaves it enabled. Alliance and shared vision between different players remain directional.
- Research queue lifecycle now publishes `EVENT_PLAYER_UNIT_RESEARCH_START/CANCEL/FINISH` and the corresponding unit-scoped events. `GetResearchingUnit()` resolves to the producer building and `GetResearched()` resolves to the exact upgrade rawcode. The rawcode is carried as scalar event context rather than inferred from the producer's mutable queue, because cancel/finish may free the queue item before deferred JASS callbacks execute. Prologue02's War Mill upgrade tutorial (`Trig_U2_ClickUpgrade_Done`) relies on the player-unit research-start event.
- Unit-type structure upgrading (`UnitProfile.Upgrade` / `uupt`, for example Town Hall -> Keep) now publishes `EVENT_PLAYER_UNIT_UPGRADE_START/CANCEL/FINISH` and the corresponding unit-scoped events on the same building edict. Completion performs the in-place type rebind before the finish event is queued, so the lifecycle preserves the original unit handle/edict identity instead of substituting a newly spawned structure. This lifecycle is separate from `UpgradeData.slk` research events. See [in-place structure upgrades](../../docs/games/warcraft-3/building-construction/structure-upgrades.md).
- `GetPlayerStructureCount` scans live owned unit edicts classified by `G_UnitIsBuilding`. `includeIncomplete=false` excludes `construction.active` structures; dead/zero-life structures never count. Campaign defeat conditions may query this native from an ordinary unit-death trigger, so the result is derived from all surviving structures rather than from the triggering unit.
- `GetPlayerUnitCount` scans live owned non-structure units. Dead/zero-life entities never count, and `includeIncomplete=false` excludes entities still carrying the shared construction-active state.
- `GetPlayerTypedUnitCount` scans live owned units and structures of one unit type, named as `UnitId` names it (see [Melee Cripple Reveal](#melee-cripple-reveal)). `includeUpgrades` also counts every type the named one upgrades into through UnitFunc `Upgrade` (`uupt`), so `"townhall"` counts a Keep and a Castle. `includeIncomplete` uses the same construction-active state as the other counts. Campaign/tutorial goals use it to re-count a trained type (`"Peon"`), Blizzard.j's melee rules to count key structures.
- `EVENT_PLAYER_UNIT_TRAIN_START`/`FINISH`/`CANCEL` and their `EVENT_UNIT_TRAIN_*` twins fire on the producer (`GetTriggerUnit()` in `s_train.c`). Only finish exposes the new unit through `GetTrainedUnit`. Start and cancel return null in 1.29.2. All three expose the type through `GetTrainedUnitType` (`train_start_event_exposes_producer_and_trainee_type`, `train_finish_names_the_trainer`, `train_cancel_names_the_trainer_and_the_type`).
- `GetTrainedUnitType` returns the source's rawcode, else the event value: never the triggering unit's type.
- Accepted point orders publish `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` and `EVENT_UNIT_ISSUED_POINT_ORDER`. `GetOrderedUnit()` identifies the ordered unit, `GetIssuedOrderId()` exposes the accepted order ID, and `GetOrderPointX/Y/Loc()` expose the event point. Construction placement uses the building rawcode as its issued order ID and publishes at placement acceptance, which is required by Prologue02's Burrow-to-lumber tutorial handoff. See [issued-target-order-events.md](../../docs/games/warcraft-3/issued-target-order-events.md).
- `OrderId` / `OrderId2String` read retail's complete order table and nothing else; the string-order natives also take unit names, and the `...ById` natives issue train, upgrade, research and build orders by rawcode. See [Order Strings](#order-strings).
- Polymorph participates in that table as `polymorph = 852074`; owned `Aply` casts use the shared unit-target spell path. `IsUnitType(whichUnit, UNIT_TYPE_POLYMORPHED)` reflects the live reversible Polymorph state rather than a sheep rawcode. See [polymorph.md](../../docs/games/warcraft-3/polymorph.md).
- `IssueBuildOrderById` routes directly through `G_IssueBuildOrder()`, so JASS construction uses the same worker `Builds`, technology/resource, placement/pathing, waypoint, and issued-point-order validation as player/AI construction. Building rawcodes passed to `IssuePointOrderById` or `IssuePointOrderByIdLoc` are special-cased into that same build path before generic order-id translation; canonical movement/spell ids continue through the order table. `CreateUnit` remains an immediate spawn rather than construction. String-form `IssueBuildOrder` resolves the building's UnitUI name ([Unit Type Names](#unit-type-names)) and takes the same path.
- Construction completion publishes both `EVENT_PLAYER_UNIT_CONSTRUCT_FINISH` and `EVENT_UNIT_CONSTRUCT_FINISH`; `GetConstructedStructure()` resolves the completed structure in either callback family. `GetConstructingStructure()` and `GetCancelledStructure()` continue to expose the corresponding implemented start/cancel event structure. See [JASS construction orders](../../docs/games/warcraft-3/building-construction/jass-construction-orders.md).
- Stock spell orders owned by the caster route through the unified spell pipeline. Successful casts publish `EVENT_PLAYER_UNIT_SPELL_EFFECT` and `EVENT_UNIT_SPELL_EFFECT` after mana/cooldown commit and before the gameplay callback. `GetSpellAbilityUnit`, `GetSpellAbilityId`, `GetSpellTargetUnit`, `GetSpellTargetX/Y/Loc`, `GetSpellTargetItem`, and `GetSpellTargetDestructable` expose that response context. The CHANNEL, CAST, FINISH and ENDCAST events fire on the cast phases (`docs/games/warcraft-3/spell-cast-phases.md`); `GetSpellAbility` remains unsupported rather than being synthesized.

## Unit Type Names

Natives that name a unit type by a string read UnitUI.slk's `name` column through one lookup in `g_metadata.c`:
`G_UnitIdByName` (name to id) and `G_UnitIdName` (id to name). Retail keeps one table for all of them. What
follows was read from the 1.29.2 Legacy `Warcraft III.exe` (virtual addresses, for checking again) and its
`Scripts\Blizzard.j`; `wc3_unit_names.*` in `games/warcraft-3/game/tests/t_unit_names.c` covers it in both
engine shards.

| Native | Behavior |
|---|---|
| `UnitId(name)` | The id, or 0 when no unit has the name |
| `UnitId2String(id)` | The name, or null |
| `GetPlayerTypedUnitCount` | Counts the named type (see [Melee Cripple Reveal](#melee-cripple-reveal)) |
| `CreateUnitByName`, `CreateUnitAtLocByName` | `CreateUnit` / `CreateUnitAtLoc` with the named type; null for an unknown name |
| `GroupEnumUnitsOfType`, `...Counted` | Replaces the group with the named type's units, any owner, through the filter ([group enumerations](../../docs/games/warcraft-3/jass-groups.md#group-enumerations)) |
| `IssueBuildOrder` | `IssueBuildOrderById`'s `G_IssueBuildOrder`; false for an unknown name |
| `IssueImmediateOrder`, `IssuePointOrder`, `IssueTargetOrder`, `Group*Order` | The name after the order table, see [Order Strings](#order-strings) |
| `IssueNeutralImmediateOrder` | The string through `G_StringOrderId`, then `IssueNeutralImmediateOrderById`'s purchase or order |
| `IssueNeutralPointOrder`, `...TargetOrder` | The name after the order table, then the order of the unit, see below |

- **Names.** A stock unit's name is its row's (`hfoo` is `footman`). A map's object-editor unit is `custom_` and
  its rawcode (`custom_h000`): UnitMetaData.slk has no field for the UnitUI name, so a w3u cannot set one, and the
  object-data loader writes the `custom_%s` format (string at `0x00EACCC8`, used at `0x00724ED5` and `0x00726E06`
  after the id-to-text helper `0x00720D50`) into the copied row. A stock unit the map edits keeps its name.
- **Lookup.** `UnitId` (`0x004AF290`, table lookup `0x004770C0`) hashes the name upper-cased and compares it with
  `_strnicmp`, so case does not matter, and it has no rawcode path: `UnitId("hfoo")` is 0. All 836 UnitUI rows of
  1.29.2 have a name, no two alike and none equal to its rawcode; 13 are four letters long (`keep`, `farm`, `peon`,
  `wisp`, `lich`). Rawcodes do have case and maps often carry both `h000` and `H000`, which retail's table cannot
  tell apart; here a custom name whose rawcode matches exactly wins.
- **Null.** `UnitId2String` (`0x004AF250`, `0x00477100`) returns null for an id without a row or with an empty
  name; Blizzard.j's `UnitId2StringBJ` and `OrderId2StringBJ` test for that null. Here it is a string-typed null:
  it equals `null`, not `""`, concatenates as nothing, and `jass_checkstring` hands natives `""` for it. jassdoc
  reports that retail's also returns null during map initialization and after a load; that is not reproduced.
- **By-name natives.** `CreateUnitByName`, `CreateUnitAtLocByName`, `GroupEnumUnitsOfType(Counted)`,
  `GetPlayerTypedUnitCount` and `IssueBuildOrder` all call `0x004770C0`, return null, 0 or false or leave the group
  alone when it fails, and otherwise run their id form (`IssueBuildOrder` jumps into `IssueBuildOrderById`).
  Blizzard.j's stock updates call `GroupEnumUnitsOfType(g, "marketplace", null)`.
- **Neutral natives.** `IssueNeutral*Order(player, building, string, ...)` read the string as an order first (`0x00477030`, the table
  `OrderId` reads), then as a unit name, then jump into the `...ById` native. At a shop the immediate form buys:
  `G_ShopSell` (`g_stock.c`) runs the shop button's purchase for that player, with the shop's stock, a customer of theirs
  in its range, the cost and the food. Every other order goes to the unit, whoever owns it
  ([what it refuses](../../docs/games/warcraft-3/neutral-orders.md)). None of 56 downloaded maps calls an
  `IssueNeutral*` native, and neither do retail's `common.ai` and `Blizzard.j`.

## Unit and Hero Names

A unit's own name and a Hero's proper name are per-unit state on `unitState_t` (`name`, `proper_name`), interned
text that saves write as text (save version 170). `G_UnitDisplayName` and `G_HeroDisplayName` in `g_main.c` are the
one read path for the info panel title and "Level N <type>" line, the world hover name, the building and cargo
tooltips and the Hero bar tooltip, so a script rename reaches them all; `G_RenameUnit` dirties the selected info
panels and the owner's Hero bar (the hover reads the name every snapshot). `wc3_unit_rename.*` in
`games/warcraft-3/game/tests/t_unit_rename.c` covers it in both engine shards.

| Native | Behavior |
|---|---|
| `BlzSetUnitName(unit, name)` | Names this one unit; other units of its type keep the type's `Name`. A Hero's unit name is not its proper name |
| `GetUnitName(unit)` | The unit's own name, else the type's `Name` (map WTS strings resolved) |
| `BlzSetHeroProperName(hero, name)` | Sets the Hero's proper name (its title); does nothing on a unit that is no Hero |
| `GetHeroProperName(hero)` | The proper name: the `Propernames` pick made at spawn, or the script's; `""` for a non-Hero |

- **Text.** Names are bytes as the script holds them (UTF-8 in 1.29.2 maps, "Frau Räger die Herzliche"). The world
  hover pool keeps 31 bytes per name (`ENT_NAME_SLOT_SIZE`), so a longer name is cut there, possibly inside a
  multi-byte character; the info panel and the natives keep it whole.
- **Empty.** `""` (and a null string, which `jass_checkstring` reads as `""`) shows the type's name again: an unset
  name and `""` are the same after a load. TODO: whether retail then shows an empty title is unverified.

## Order Strings

Orders have a numeric id and most have a name. `games/warcraft-3/game/units/g_orders.c` holds the order table: the 348
orders Warcraft III 1.29.2 registers at start (`"smart"` at `0x0047ABBF`, the rest in `0x00B11550`, one call to
`0x0047C550` each; ids 851971 to 852672), with the stock ability of each spell order the engine casts. Names compare
without case, as retail's hash table does. What follows was read from the 1.29.2 Legacy `Warcraft III.exe`;
`wc3_order_names.*` in `games/warcraft-3/game/tests/t_order_names.c` covers it in both engine shards.

| Native | Behavior |
|---|---|
| `OrderId(name)` | The order's id; 0 for anything else, a unit name or a rawcode string included |
| `OrderId2String(id)` | The order's name; null for anything else, a unit's rawcode included |
| `IssueImmediateOrder`, `IssuePointOrder(Loc)`, `IssueTargetOrder`, `Group*Order` | The string as an order, else as a UnitUI name, through the `...ById` form; false when it is neither |
| `IssueImmediateOrderById`, `GroupImmediateOrderById` | An order; a unit or upgrade rawcode the producer trains, upgrades into or researches, or a shop sells to its owner |
| `IssuePointOrderById(Loc)`, `GroupPointOrderById(Loc)` | A building rawcode is a build order; other ids are orders |
| `IssueInstantPointOrder`, `IssueInstantPointOrderById` | `dropitem` (852001) uses the carried item widget and the destination point. See [inventory orders](../../docs/games/warcraft-3/inventory-size.md). |
| `IssueTargetOrderById`, `GroupTargetOrderById` | `'ugol'` on a gold mine is the Acolyte's build order; other ids are orders |
| `IssueTargetOrder`, `GroupTargetOrder` and their `ById` | `move`, `attack`, `attackonce` and `patrol` at a target the unit cannot take are point orders at its place, `attackground` always is; `attackonce` ends after one blow; a group's `smart` moves only the units with work at the target. See [script orders at a target](../../docs/games/warcraft-3/script-orders-at-targets.md). |

- **Two lookups.** `OrderId` (`0x004A3BE0`) calls only the order table (`0x00477030`) and turns a miss into 0;
  `OrderId2String` (`0x004A3BA0`) calls only its reverse (`0x00477070`) and returns null. The string-order natives
  (`IssueImmediateOrder` `0x0049A610`, `IssuePointOrder` `0x0049AC20`, `IssuePointOrderLoc` `0x0049AED0`,
  `IssueTargetOrder` `0x0049AF80`, `IssueInstantPointOrder` `0x0049A730`, `IssueInstantTargetOrder` `0x0049A820`,
  `GroupImmediateOrder` `0x00498490`, `GroupPointOrder` `0x00498530`, `GroupPointOrderLoc` `0x00498630`,
  `GroupTargetOrder` `0x00498700`) call the order table, then the UnitUI name table (`0x004770C0`, `UnitId`'s),
  return false when both miss and otherwise jump into their `...ById` native. Blizzard.j's `String2OrderIdBJ` and
  `OrderId2StringBJ` write the same layering out for scripts: `OrderId("footman")` is 0 and
  `String2OrderIdBJ("footman")` is `'hfoo'`. Here those three lookups are `G_OrderId`, `G_OrderId2String` and
  `G_StringOrderId`, and the per-unit `...ById` order is `G_Issue{Immediate,Point,Target}OrderById` in `m_unit.c`.
- **Production ids.** A train, upgrade or research order's id is the produced type's rawcode, as on retail's
  command-card buttons. `G_IssueImmediateOrderById` hands such an id to `SP_TrainUnit`, `G_StartBuildingUpgrade` or
  `G_QueueResearch`, whichever of the producer's `Trains`, `Upgrade` and `Researches` lists it, and publishes the
  issued-order event with that rawcode (`GetIssuedOrderId()` is `'hfoo'`). Blizzard.j's `IssueTrainOrderByIdBJ` and
  `IssueUpgradeOrderByIdBJ` are this native. An upgrade has no UnitUI name, so research is by id only. On a shop
  whose `Sellunits` or `Sellitems` lists the id, the order is a sale to the shop's owner (`G_ShopSell`, the
  button's purchase), as Line Tower Wars' player-owned send shops sell; a Neutral Passive shop sells through
  `IssueNeutralImmediateOrderById` instead. A test world must call `SetAllUnitTypeSlots` (`InitBlizzard` does,
  `bj_MAX_STOCK_UNIT_SLOTS`), or a shop has no unit slots and sells nothing
  (`script_buys_from_owned_and_neutral_shops`).
- **No four-byte ids.** The order table used to hold only the 84 orders the engine had routed, and any other string
  became an id from its first four bytes (`"harvest"` was `'harv'`, `"footman"` `'foot'`). With retail's full table
  that fallback is gone, and an unknown string gives 0. The SC2 API's available-ability query, which relied on it
  to turn command-card rawcodes into ids, takes the rawcode directly, and its rally button is retail's `setrally`.

Still open:

- `IssueInstantTargetOrder(ById)` are placeholders returning false. 1.29.2 also answers false to a spell's order or a
  move with a unit for the item ([what a script may aim a spell at](../../docs/games/warcraft-3/script-spell-aims.md)).
- The command card's own train, upgrade and research buttons (`g_commands.c`) and the AI's `SP_TrainUnit` calls
  publish no issued-order event; retail fires one with the produced rawcode. Only the JASS order natives do here.

## Melee Cripple Reveal

Blizzard.j's `MeleeInitVictoryDefeat` gives every playing slot a hidden reveal countdown
(`bj_MELEE_CRIPPLE_TIMEOUT`, 120 s). Two seconds after the start, and again whenever a structure dies or a
construction starts or is cancelled, `MeleeCheckForCrippledPlayers` starts the countdown for a team that still has
structures but no `"townhall"`, `"greathall"`, `"treeoflife"` or `"necropolis"` (`MeleeGetAllyKeyStructureCount`,
upgrades included). When it runs out, `MeleeExposePlayer` calls `CripplePlayer` for the enemies.

- **Unit names.** `GetPlayerTypedUnitCount` reads the UnitUI.slk `name` column (`htow` is `townhall`, `opeo` is
  `peon`) like every native in [Unit Type Names](#unit-type-names). The localized profile `Name` (`Town Hall`,
  `Rathaus`) is never a match; comparing against it is what crippled every melee player at the start in 0.1.0.
- **`GetLocalizedString`** looks the key up in the game's string table, the `StringList` of
  `UI\FrameDef\GlobalStrings.fdf` (`UI_EnsureFDF`, `UI_GetString`). The edition and locale archives decide which
  copy loads, so ROC, TFT and localized installs get their own text. A key the table lacks comes back unchanged.
  The FDF parser keeps the spaces inside the quotes: `CRIPPLE_REVEALING_PREFIX` + name + `CRIPPLE_REVEALING_POSTFIX`
  depends on them.
- **`CripplePlayer(player, force, flag)`** sets (`true`) or clears (`false`) the force's players in
  `level.exposed[player]`. `G_FowUpdate` adds those viewers to the player's unit sight sources, so the enemies see
  what the exposed player's units see. Shared vision is not granted: the exposed player's fog modifiers stay theirs,
  and an invisible unit still needs detection. Whether retail also lets the enemies see invisible units of an
  exposed player is unverified. `level.exposed` is saved (save version 159).

The fixture Blizzard.j carries the cripple part of these functions; `wc3_melee.*` in
`games/warcraft-3/game/tests/t_melee.c` drives it through `G_RunFrame`, in both engine-suite shards (ROC and TFT).

## Time Of Day Game State

`GAME_STATE_TIME_OF_DAY` is the sole `fgamestate` declared by the bundled `common.txt`. `SetFloatGameState` and
`GetFloatGameState` now round-trip through the server-owned Warcraft daily cycle, and `SuspendTimeOfDay` freezes only ordinary clock
progression. Explicit sets are deferred until the next time-of-day update and still apply while suspended.

`TriggerRegisterGameStateEvent` is **partial**: registrations for `GAME_STATE_TIME_OF_DAY` store the `limitop` and threshold and fire
once on a false-to-true transition; integer game-state limit events are not implemented yet. The server-authored
`TimeOfDayIndicator` now binds to the replicated normalized day phase and the WC3 MDX renderer scrubs its selected sequence with an
explicit `@ratio`. `SetDayNightModels` now registers the map-authored terrain/unit DNC models, republishes their model indices to
the client, and the WC3 renderer samples sequence 0 at the same normalized phase to use each model's first light as the corresponding
base world light. `AIct` (`itemchangetimeofday`) now follows Warsmash's false-time behavior: authored DataA/DataB/Dur install a
temporary effective clock, the canonical cycle freezes underneath it, and the HUD selects the clock model's alternate sequence while
the override is initialized. The Warsmash-extension host native `SetFalseTimeOfDay` is also registered, but is intentionally absent
from the bundled retail `common.j`; extension scripts must declare it themselves. `SetTimeOfDayScale` and `GetTimeOfDayScale`
set and read the map's clock multiplier, including retail's fractional and reverse rates. See [time-of-day.md](../../docs/games/warcraft-3/time-of-day.md) for
ownership, false-time lifecycle, `Misc` fields, gameplay consumers, HUD synchronization, DNC rendering, and the remaining
visual-lighting gaps.

## Trigger Context Contract

Event response natives such as `GetTriggerPlayer`, `GetTriggerUnit`,
`GetAttacker`, and `GetEventPlayerState` read the active JASS execution context.
They are not global "last event" values. Registration callbacks create an event
subscription containing the trigger, subject/filter, event kind, and any limit
condition. Dispatch must install context before evaluating conditions/actions
and restore the previous context afterward so nested trigger execution works.

`TriggerRegisterPlayerStateEvent` fires when the player's state *becomes* the
limit (retail `TriggerStrings.txt`: "Player's Property becomes Operator
Value"), not while it stays there. Each subscription keeps the state it last saw
(`event_t.limit_seen`, saved), starting from the value at registration;
`G_CheckPlayerStateEvents` compares it with `GetPlayerState`'s value at the start
of every `G_RunFrame`, before the frame's events run. A change undone within
one frame is not seen. `GetTriggerPlayer` and `GetEventPlayerState` name the
change. Tower defenses start each level on the creep player's food used
becoming 0 (`wc3_custom_maps.player_state_event_fires_when_the_state_becomes_the_limit`).

The event-response player and the `GetLocalPlayer()` selector are separate VM
state. `JASSCONTEXT.playerState` carries the event/filter/AI player consumed by
`GetTriggerPlayer()` and `GetFilterPlayer()`. `JASSCONTEXT.localPlayerState`
carries only the local presentation selector exposed through the VM-global
`currentplayer`. An event fired by a player-4 unit must therefore be able to
report `GetTriggerPlayer() == Player(4)` while a nested `TriggerExecute()` still
fans out `if GetLocalPlayer() == Player(1)` and applies UI/camera/audio work to
map player 1. Nested coroutines inherit both values independently. Never seed
`currentplayer` from the triggering unit owner; doing so turns local-player
branches into event-owner branches and silently suppresses campaign cinematics.

`EVENT_UNIT_ACQUIRED_TARGET` and `EVENT_UNIT_TARGET_IN_RANGE` carry the target as the
event source, read by `GetEventTargetUnit()`. Measured in 1.29.2 (#1216): ACQUIRED_TARGET
fires when the unit picks its target itself, standing, on attack-move, alerted by its camp
or answering a script hit from 900 away, before its attack order. An explicit Attack order
never fires it. TARGET_IN_RANGE fires at every swing, on the tick of
`EVENT_PLAYER_UNIT_ATTACKED`, for ordered and acquired attacks alike. The engine publishes
them from `order_attack_internal` and `attack_publish_attacked` in `skills/s_attack.c`
(`wc3_acquired_target_event.*`).

Trigger ownership is split deliberately:

- `TRIGGER` owns enabled/wait-on-sleep state plus condition and action lists.
- An event registration owns the trigger link, subject, event kind, filter, and
  limit condition. Destroying a trigger must detach or invalidate registrations.
- Evaluation and execution counts belong to `TRIGGER`; reset clears both counts
  and transient execution state without deleting registered actions.
- `TriggerSleepAction` yields the current JASS coroutine. `TriggerWaitOnSleeps`
  controls whether `TriggerExecuteWait` waits for yielded actions; it is not a
  global scheduler switch.
- Timer, game-state, player-state, and unit-state events need edge-aware limit
  checks. Polling a condition true every frame must not repeatedly fire unless
  Warcraft's event contract for that event says it should.

## Rectangles

`Rect`, `SetRect`, `RectFromLoc`, and `SetRectFromLoc` order the two supplied coordinates independently on each axis.
Equal coordinates are valid. The 1.29.2 `Probe_Geo` in `tools/parity/probes/jass-state.j` gave
`Rect(100, 100, 0, 0)` corners `(0, 0)` and `(100, 100)`. A follow-up probe supplied location pairs
`(64, 32), (0, 0)` and `(0, 32), (64, 0)`. Both location natives also returned corners `(0, 0)` and `(64, 32)`.
`GroupEnumUnitsInRect` uses the same bounds returned by the rect getters. See `wc3_jass_rect_corners.*` for
regression coverage.

## Collections And Regions

Groups contain unit handles; forces contain player handles. Enumeration uses a
temporary JASS context so `GetFilterUnit` or `GetFilterPlayer` resolves to the
candidate being tested. `ForGroup`/`ForForce` similarly bind the enum handle for
the callback and restore the prior context afterward for nested enumeration.
Every `GroupEnumUnits*` native replaces the group's members, and no `...Counted`
limit takes effect, as in 1.29.2; see
[group enumerations](../../docs/games/warcraft-3/jass-groups.md#group-enumerations).

Every `Group*OrderById` callback must resolve the numeric order through the same
order table used by the string variant, then call the existing unit order path.
The boolean result reports whether the group order was accepted according to
the native contract; it is not an unconditional success value.

A `REGION` holds 32-unit cells. `RegionAddRect` and `RegionClearRect` include the cells containing both endpoints
and every cell between them. The cell containing coordinate `x` starts at `floor(x / 32) * 32`, so a maximum on a
cell boundary includes the cell beginning there. The cell natives add or clear just the cell holding their point.
The latest add or clear wins for each cell. `IsPointInRegion`, `IsLocationInRegion`, `IsUnitInRegion`, and enter
and leave triggers all use this membership.

In the 1.29.2 `Probe_Geo` in `tools/parity/probes/jass-state.j`, `Rect(0, 0, 100, 100)` included `(124, 50)`,
and `Rect(-16, -16, 16, 16)` included `(-32, 0)` and `(31, 0)`. A follow-up probe confirmed that
`Rect(0, 0, 32, 32)` included `(32, 16)` and `(16, 32)`, and `Rect(-64, -64, -32, -32)` included
`(-32, -48)` and `(-48, -32)`. Clearing `Rect(8, 8, 32, 32)` removed both `(1, 1)` and `(32, 16)`.
Open Work Work stores the resulting span as a half-open box. See `wc3_jass_region_cells.*` for regression coverage.

## Terrain Pathing

`IsTerrainPathable(x, y, type)` answers **true where the type may not pass**, as retail does: DotA 6.78c's
walkability helper returns its negation. It reads the map's terrain pathing (`war3map.wpm` with its doodads, plus the
script's edits) through `CM_GetTerrainPathingFlagsAt`; units, buildings and destructables are not part of it, and a
point off the map answers true. `SetTerrainPathable(x, y, type, flag)` sets (`false`) or clears (`true`) the type's
bit in the one 32-unit pathing cell at the point (`CM_SetTerrainPathingFlags`) and rebakes static obstacles at once,
so the next order already routes around a new wall; Castle Fight v1.12 walls its lanes this way.

| Pathing type | `war3map.wpm` bit |
| --- | --- |
| `WALKABILITY` (1) | `WC3_PATH_UNWALKABLE` 0x02 |
| `FLYABILITY` (2) | `WC3_PATH_UNFLYABLE` 0x04 |
| `BUILDABILITY` (3) | `WC3_PATH_UNBUILDABLE` 0x08 |
| `PEONHARVESTPATHING` (4), reading only | `WC3_PATH_UNWALKABLE` 0x02 |
| `FLOATABILITY` (6) | `WC3_PATH_UNSWIMMABLE` 0x40 |
| `AMPHIBIOUSPATHING` (7), reading only | both `WC3_PATH_UNWALKABLE` and `WC3_PATH_UNSWIMMABLE` |

Types 4 and 7 are what 1.29.2 answers at 961 points of Lost Temple (`tools/parity/probes/blight-refused.j`);
`BLIGHTPATHING` (5) was open at all of them. What `ANY` and `BLIGHTPATHING` read elsewhere and what `SetTerrainPathable`
does with these four has not been measured: each is reported once on stderr (`pathing type N is not supported`), answers
false and changes nothing. `g_pathing.c` keeps the edits per cell in `level.terrain_paths`, last call winning per bit; a save stores them
and a load lays them over the `war3map.wpm` it reads again (save version 168,
[save/load](../../docs/games/warcraft-3/save-load.md)).

TODO: the client keeps its own copy of the map's pathing for the build cursor (`games/warcraft-3/common/world_w3.c`),
which script edits do not reach, so the placement preview can show a script wall as free; the server still refuses
the building. No tower defense map checked calls `SetTerrainPathable` (Castle Fight does), so this is cosmetic there.
The fix changes the wire format and waits for the owner's approval; its design:

- **What travels.** The edited cells, not the rule: `level.terrain_paths` already holds the result per 32-unit cell.
  Either a second mask in the game datagram beside the terrain mask (`terrainMask_t` in `common/`, one bit per
  pathing flag the cursor reads: build, walk, fly) or a typed `svc_*` message with a cell rectangle and its flag
  bytes. The datagram mask reuses the existing chunking, size budget and client mirror and is the first choice.
- **Self-healing.** The datagram is unreliable, so dirty rows go first and a per-client background sweep resends one
  band every `INTERVAL` frames within a `BYTES` budget, wrapping at the last row, with the cursor reset on a full
  mark (the rules in AGENTS.md, Game Datagram and Client Mirror Discipline). The client mirror accepts several chunks
  a frame and bumps its generation only when a cell changed; the build cursor ANDs the mirror over `world_w3.c`'s
  pathing when it tests a footprint.
- **Versions.** `BZ_PROTOCOL_VERSION` (`common/net.h`) goes up; saves do not change (the server's edits are saved
  since version 168).
- **Tests.** A dropped datagram still converges after the sweep; two chunks parsed before a render both land; the
  cursor refuses a cell a script closed and accepts one it opened, with server and client agreeing at cell edges. Tests: `wc3_custom_maps.terrain_pathable_edits_the_cell_and_answers_true_where_blocked`,
`wc3_save.terrain_pathing_edits_round_trip`.

## Terrain Surface Queries

`GetLocationZ` bilinearly interpolates the four loaded W3E corner heights. Each raw height step is a quarter of a
world unit, so converting integer vertex samples before division preserves the fractions on flats and slopes.
`GetTerrainType` resolves the nearest corner's ground index through the loaded ground palette and returns its
JASS rawcode. `GetTerrainVariance` reads that corner's ground variation field.
The closest corner changes at the midpoint of each 128-unit axis, as for `GetTerrainCliffLevel`.

The Lost Temple `Probe_Terrain` grid in `tools/parity/probes/jass-state.j` gave Z values 127.500 at (0, 0)
and 158.449 at (-4, -4). The nearest corner at (-4, -4) supplied `'Ysqd'` and variation 17.
The walk, fly, build, and float flags still come from the separate 32-unit pathing grid.

## Global Pause

`PauseGame(flag)` is wired through the WC3 game module to the generic server scheduler pause. The server freezes `sv.time` / simulation frames while continuing network reads and client traffic. Pause sources are combined in game code so closing a Quest modal cannot accidentally clear a script-owned `PauseGame(true)`. Quest-driven pausing is restricted to single-client sessions. See [Pause And Modal UI](../../docs/games/warcraft-3/pause-and-modal-ui.md).

This is distinct from `PauseUnit`, `PauseCompAI`, and timer pause state. `PauseTimer` / `ResumeTimer` operate on the existing deterministic countdown timer and do not alter the global scheduler pause source.

## Timers

A timer handle needs timeout, accumulated elapsed time, start time, periodic and
paused flags, and a handler. Timer time uses deterministic server game time, not
wall-clock time. Pausing freezes elapsed time; resuming preserves it; restarting
replaces the previous schedule. During expiry, `GetExpiredTimer` resolves from
the active JASS context and nested callbacks restore the previous value.

One scheduler should drive both timer handlers and timer-expire trigger events.
Periodic timers reschedule from their intended expiry to avoid frame-time drift.
Destroying a timer cancels pending work and invalidates event references without
leaving a scheduler pointer to freed JASS handle storage.

Timer dialogs are now implemented for the ordinary campaign-countdown path. `CreateTimerDialog` allocates a stable fixed-slot handle associated with an existing timer; `DestroyTimerDialog` removes only presentation state and leaves that timer running. `TimerDialogSetTitle`, title/time RGBA setters, `TimerDialogDisplay`, and `IsTimerDialogDisplayed` drive the stock `TimerDialog.fdf` HUD through a dedicated layout layer. Values render as zero-padded `MM:SS` and refresh only when the visible whole second or dialog presentation state changes. Local visibility follows the existing `currentplayer` convention. Timer-dialog handles and presentation state survive save/load through stable slot IDs. See [Timer Dialogs And Mission Countdowns](../../docs/games/warcraft-3/timer-dialogs.md).

`TimerDialogSetSpeed` is still intentionally a no-op pending verified retail display-rate semantics, and `TimerDialogSetRealTimeRemaining` is not registered yet. The renderer currently displays the lowest-slot visible dialog rather than guessing at retail multi-dialog stacking.

## Units, Items, And Destructables

Unit, item, destructable, and base `widget` handles resolve to edicts. Do not add
parallel object stores for JASS. Native families should dispatch through the
same spawn, order, movement, damage, inventory, and death paths used by gameplay
so trigger publication and snapshots remain consistent.

- Query callbacks read authoritative edict fields or SLK metadata. “Default”
  getters read immutable type data, while non-default getters read runtime state.
- Position setters must use the owning movement/linking function, not only write
  `s.origin`, so collision, pathing, visibility, and snapshots agree.
- Kill and remove are distinct: kill runs death behavior and events; remove
  releases the entity without fabricating a death.
- `SetDestructableAnimationSpeed` sets each destructable's existing saved
  `animation_speed` multiplier (default 1.0, zero freezes). The scripted
  animation scheduler advances the MDX frame and retains the factor across
  queued sequences; see [Breakable Destructables](../../docs/games/warcraft-3/breakable-destructables.md#destructable-animation-speed-jass).
- Item ownership is the inventory holder or explicit owning player defined by
  the item contract, not merely `edict.s.player` unless that field is kept in
  sync by every inventory transition.
- Item charges are mutable item-instance state. `GetItemCharges` and
  `SetItemCharges` read/write the carried or world item's edict state; setting
  charges on a carried item refreshes the selected-unit inventory layer.
- `SetItemDropID` stores the mutable unit rawcode metadata on the item instance;
  it has no immediate inventory or world-drop side effect.
- Retail Blizzard.j implements `UnitDropItem` and `WidgetDropItem` in script;
  they create new items at independent random ±32 X/Y offsets. Only the unit
  helper assigns `SetItemDropID` and calls Blizzard.j's
  `UpdateStockAvailability`. `GetItemType` is a value-style `itemtype` enum
  handle, so its equality with `ITEM_TYPE_*` constants must compare enum values,
  rather than newly allocated handle pointers. A test-fixture Blizzard.j subset
  exercises both helpers and their distinct stock/drop-ID behavior.
- `widget` life operations share the damage/life representation across units,
  items, and destructables and clamp against the runtime maximum.

Hero skill progression is documented separately in
[Hero Ability Progression](../../docs/games/warcraft-3/hero-abilities.md). `SelectHeroSkill` routes through
the same candidate/point/level/max-rank validation as the in-game skill menu.
`GetHeroSkillPoints` reads the unspent Hero point pool and
`UnitModifySkillPoints` applies a signed delta without changing XP/level; the
shared mutation clamps subtraction at zero and refreshes the owner's command
state. `SetHeroXP`, `AddHeroXP`, and `SetHeroLevel` share the raise-only Hero XP
transition; every crossed level publishes both `EVENT_PLAYER_HERO_LEVEL` and
`EVENT_UNIT_HERO_LEVEL`, and `GetLevelingUnit()` resolves to that Hero.
`UnitStripHeroLevel` uses a separate level-loss transition, clamps to level 1,
reconciles XP/attributes/points/learned ranks, and returns whether the level
changed. The engine's `SetHeroLevelBJ` entry routes decreases to this native.
Retail skill-rank tie-break order and unusual scripted point budgets remain
unverified; see the [Hero progression contract](../../docs/games/warcraft-3/hero-abilities.md).
`GetUnitAbilityLevel` reads the runtime learned rank. Generic runtime ability
addition/removal/level mutation remains separate work because Open Work Work does
not yet own a general per-unit dynamic ability collection.

## Sound And Music

`sound` handles are game-owned descriptions containing asset identity, playback
parameters, attachment/position, and lifecycle state. Label constructors resolve
the WC3 sound-data tables; they must not treat the label itself as a filename.
The server emits sound commands/state through the existing sound architecture;
JASS callbacks must not call a client mixer directly.

`GetAbilitySoundById` reads an ability or buff's authored effect or loop label without playing it. It distinguishes
an explicitly empty value from an absent field. `SetSoundPlayPosition` seeks an active one-shot or loop in source
milliseconds. Requests before a start leave it at the beginning. Seeking a fading voice or a handle with overlapping
voices is not measured in 1.29.2. `GetAbilitySound`, `GetAbilityEffect` and the `AddSpellEffect` forms that take a
string find no ability, as in 1.29.2.
See [ability effect sounds](../../docs/games/warcraft-3/ability-effect-sounds.md) and
[playback controls](../../docs/architecture/sound.md#playback-controls) for the measured behavior.

Triggered transmissions reuse this sound path but remain presentation state,
not cinematic-mode policy. `StartSound` preserves `GetLocalPlayer()` context so
force-gated Blizzard.j transmissions send speech only to the represented local
player; global calls still broadcast. See
[triggered-dialogue.md](../../docs/games/warcraft-3/triggered-dialogue.md) for the gameplay portrait/message
layer split, independent voice/scene lifetimes, and remaining ping/indicator gaps.

`CreateSound`, `CreateSoundFromLabel`, `CreateSoundFilenameWithLabel`, `SetSoundParamsFromLabel`, `SetSoundVolume`,
`SetSoundPosition`, `AttachSoundToUnit`, and `StartSound` cover the one-shot subset used by campaign cinematics.
Label-backed constructors search Ability/Ambience/UI first and then Anim/Dialog/UnitAck/UnitCombat sound catalogs.
`CreateSoundFromLabel` obtains its asset and base rate from the label. The other label calls retain their explicit
or current filename and apply authored volume and bus policy. Position and attachment are sampled at playback
start and transported through `svc_sound`. Moving emitters, authored variance, distance and cone controls,
loading readback and some volume groups remain incomplete.

Background music now uses a separate long-form path: `SetMapMusic`, `ClearMapMusic`, `PlayMusic`, `PlayMusicEx`, `StopMusic`, `ResumeMusic`, `PlayThematicMusic`, `PlayThematicMusicEx`, `EndThematicMusic`, the music/thematic volume setters, and both position setters serialize through `svc_music`; `client/cl_music.c` optionally decodes with `FFMPEG=1` into an independent music PCM stream. Stock `war3skins.txt`, map `war3mapSkin.txt` `[CustomSkin]` overrides, and optional `Music.slk` aliases are resolved in the Warcraft game module, including per-race and RoC/TFT version fallback. Startup map music is retained before `ClientBegin`; mid-track `SetMapMusic`/`ClearMapMusic` changes wait for the current map track to finish. Stable per-client session IDs make EOF acknowledgements independent of playlist delimiter normalization or client-selected random/fallback indexes. Open Work Work's current best-evidence compatibility policy randomizes only the initial map/explicit song, advances sequentially afterward, treats explicit `PlayMusic` as a one-pass override that returns to map music, and restores one-shot thematic music to the interrupted track at the client-observed audible position. Those ordering/restoration rules remain hypotheses pending direct retail instrumentation. `GetSoundFileDuration` now synchronously reads mounted WAV/MP3/Ogg/FLAC metadata in the game module, so it does not depend on client FFmpeg. The glue UI routes `GlueMusic`/`ChatMusic` through the same client music stream, and its Music checkbox/slider persist `s_music`/`s_musicvolume` as a user multiplier over JASS volume. Exact retail `StopMusic(true)` fade duration (Open Work Work currently uses a 2000 ms compatibility estimate), exact ordinary save-time playback position, the still-incomplete in-game F10 Options pages beyond the wired Sound master/music controls, and a non-FFmpeg compressed playback decoder remain gaps. See [music.md](../../docs/games/warcraft-3/music.md). The ordinary one-shot mixer remains WAV-only, so compressed campaign dialogue is still a separate decoder/transport gap.

Summon event context uses the summoner as the trigger unit and the created unit as the event source: `GetSummoningUnit()` reads the former and `GetSummonedUnit()` the latter. Mirror Image (`AOmi`) uses the common no-target spell path, creates the data-defined number of timed copies, marks them as illusions for `IsUnitIllusion`, and publishes both player-unit and unit summon events. Damage multipliers, dispel interaction, image shuffle, and full illusion visual semantics remain separate parity work.

## Leaderboards

Leaderboards are now fixed-slot, save-stable server-authored UI models with copied labels, integer values, optional player ownership, styles, colors, stable sorting, and per-player assignment. All 27 registered leaderboard natives mutate/query this state. `PlayerSetLeaderboard` selects one board for a player; `LeaderboardDisplay` controls that board's per-client presentation mask.

The HUD loads stock `LeaderBoard.fdf` chrome and emits runtime text rows through dedicated `LAYER_LEADERBOARD`. A value update therefore refreshes only the assigned clients' leaderboard layer. Labels resolve through the existing map-string path. Save format 24 persists board/item state, assignment indexes, and JASS handle identity. See [Leaderboards And Counted Objective HUDs](../../docs/games/warcraft-3/leaderboards.md).

Current presentation intentionally defers icon rendering and exact retail row/player-color packing; those flags are retained in model state rather than guessed visually.

## Implementation Order

1. Map and player configuration: establishes ownership and setter/getter tests.
2. Groups, forces, regions, and trigger context: reusable collection/event
   machinery required by generated map scripts.
3. Unit and item queries/mutation: use edicts and existing order/combat paths.
4. Timers and sounds: require scheduler and sound-handle lifecycles.
5. Presentation-only effects, leaderboards, and remaining camera callbacks.

For each family, add VM-level round-trip tests in `game/tests/t_jass_map.c` and
state-level invariants in `game/tests/t_api.c`. Test both the positive and
inverse path for flags, masks, filters, and cache/state transitions. Warcraft III
changes must be verified against ROC and TFT archives.

## HiveWorkshop References

These references were verified during the baseline audit. They supplement the
bundled declarations with observable map/editor behavior:

- [Start-location count and map setup](https://www.hiveworkshop.com/threads/function-wanted-gettotalstartlocations.187750/post-1822897)
- [Player capacity remains map/W3I-version dependent](https://www.hiveworkshop.com/threads/success-hybrid-12-24-player-map-backwards-compatible-1-24-1-28-5-1-31.339722/)
- [JASS-driven player/controller setup](https://www.hiveworkshop.com/threads/map-script-independent-jass-driven-ai-experiment.370776/post-3713000)
- [Fixed player settings and color behavior](https://www.hiveworkshop.com/threads/preparing-menu-color-bug.312129/)
- [Start-location priority behavior](https://www.hiveworkshop.com/threads/start-location.273991/post-2770678)

## Version handle crash in computer-player startup

`common.j` declares `VersionCompatible` and `VersionSupported` with a `version` parameter. `ConvertVersion`
allocates that typed handle; it is not an integer argument. Retail TFT `common.ai` calls
`VersionCompatible(VERSION_FROZEN_THRONE)` while selecting heroes. The old integer check asserted from
`G_BotRunFrame`; a bounded local lobby reproduced a valid version handle containing 1 immediately before the
assertion. Both natives now consume `jass_checkhandle(..., "version")`.

`wc3_api.version_queries_accept_typed_handles` exercises both converted versions through both native callbacks.
The natives answer for the edition being played (`fs_expansion`); `wc3_version.*` covers both editions and
[the JASS contracts](../../docs/games/warcraft-3/custom-map-script-contracts.md#jass) hold the rule.

After the handle correction, the bounded Twisted Meadows lobby reached gameplay. `MeleeDifficulty` is now registered
for the AI VM and returns the AI's own player's lobby slot level on `common.ai`'s scale (`MELEE_NORMAL` = `2` without a
lobby). `GetAIDifficulty` returns the same level as an `aidifficulty` handle, never derived from map difficulty. Its
`aidifficulty` enum-handle scale remains distinct from `MeleeDifficulty`'s integer scale. See
[Player AI documentation](../../docs/games/warcraft-3/player-ai.md).

### VM Error Boundaries

The VM also unwinds unknown (undeclared) calls through its protected boundary, validates native scalar/string arguments
with runtime errors instead of process assertions, and protects global-initializer evaluation. Unique missing function names remain
queryable until VM close via `jass_missingcount`/`jass_missingname`. This does not change WC3 quest state ownership or native IDs.

### Boolexpr filters

The engine runs a script's code functions one call at a time through four evaluators in `jdo.c`:

| Evaluator | Runs | Binds |
|---|---|---|
| `jass_evaluateboolexpr` | a `Condition()`/`Filter()` for one candidate unit: once per unit in every `GroupEnumUnits*` native (`group_enum`, `api_group.h`) and in `EnumItemsInRect` | the candidate as `context.filter_unit`, and as `context.unit` when there is none, so `GetTriggerUnit()` outside a trigger is the candidate |
| `jass_evaluateeventfilter` | the filter of an event registration ([event filters](../../docs/games/warcraft-3/event-filters.md)), for a moved unit's regions on the root state (`G_TouchRegions`), and the operands of `And`, `Or` and `Not` | the unit it is asked with as `context.filter_unit`; `context.unit` for a unit in range alone |
| `jass_evaluatetriggercontext` | a trigger's conditions in order until one fails: for each event the trigger receives (`G_RunEvents`, timers, chat, on the root state) and `TriggerEvaluate` | the event's trigger, unit, player, value and point |
| `jass_evaluateplayerexpr` | a force filter for each player `ForceEnumPlayers`, `ForceEnumPlayersCounted`, `ForceEnumAllies` and `ForceEnumEnemies` ask about | the candidate as `context.playerState` (`GetFilterPlayer()`) |
| `jass_evaluateplayerinteger` | a computer player's hero-level callback (`G_Bot*`, on the AI's root state) | the AI's player as `context.playerState` |

All four go through `jass_evaluatecode`, which runs the function on the caller's own state, as `ForGroup` runs its
callback: it pushes the function above the caller's frame, installs the caller's context with what the table binds
over it, sets `currentunit` (the candidate or the event's unit), and puts the context, the stack and `currentunit`
back when the function returns. A `jassfilterframe_t` on the C stack holds what it puts back; the root chains the live
frames (`jass_t.filters`, innermost first, never saved). A thread a condition starts (`ExecuteFunc`) copies the
installed context, so it keeps the event's trigger unit (`jass_startcoroutine`).

- **Runtime errors.** `jass_rterror` unwinds to the running thread's resume, else the outermost synchronous call, as
  before. Before its `longjmp` it restores, innermost first, every frame created under that same boundary
  (`jassfilterframe_t.boundary`), so a state the error does not end (the root, after a region filter fails inside a
  thread) keeps no filter unit, trigger unit, player, stack slot or `currentunit` of the failed evaluation. An
  evaluation whose own `jass_call` is the boundary (an event's condition run from `G_RunEvents`, a region filter run
  from `G_RunEntities`) catches the error there and restores itself.
- **Why not a copy.** Until December 2026 each evaluation allocated a scratch `jass_t` and copied the whole VM into it
  (two 4096-bucket hash tables and the 256-slot stack, about 80 KB) so the function could not disturb its caller.
  Computer players' scripts enumerate groups every tick and their maps' triggers receive many events, so Footmen
  Frenzy with eight of them spent much of a 50 to 220 ms game tick in `malloc` and `memcpy` there. An error that
  unwound past a copy also leaked it (`t_trigger_condition_state.c` alone left 1504 copies, about 120 MB, behind), and
  one that unwound a synchronous call left `currentunit` at the evaluation's unit. Measured with the release
  libraries on Windows, per evaluation: a unit filter costs 0.07 µs instead of 2.1 µs
  (`wc3_perf.boolexpr_evaluation_overhead`), a trigger condition 0.08 µs instead of 2.1 to 2.4 µs and a force filter
  0.07 µs instead of 2.1 µs (`wc3_perf.trigger_condition_evaluation_overhead`); 300 units through a one-line filter
  take 0.86 ms instead of 1.32 ms (`wc3_perf.boolexpr_filter_enumeration`). What remains is interpreting the function.
- **Stack.** Evaluations share the caller's 256-slot stack (`MAX_JASS_STACK`), as `ForGroup` callbacks always did: a
  condition that evaluates another trigger's conditions nests on the same stack instead of starting a fresh one.

Tests: `wc3_boolexpr.*` (`games/warcraft-3/game/tests/t_boolexpr_state.c`: nested enumerations, `GetEnumUnit()` across
nested `ForGroup`s, errors in a thread, in a synchronous call and in a region filter) and `wc3_trigger_condition.*`
(`t_trigger_condition_state.c`: `TriggerEvaluate`, enumerations and nested force filters inside a condition on the
root state and in a thread, errors in conditions, force filters and AI callbacks from a thread, a synchronous call and
`G_RunEvents`, a thread started from a condition); the per-candidate cost is `wc3_perf.boolexpr_filter_enumeration`.

### `and` / `or`

`parse_logic_chain` (`jparser.c`) parses an `and`/`or` chain as `TT_LOGIC` tokens, apart from the argument list
around it: `f(a and b, c)` passes `c` to `f`. Before, the right operand was parsed with the rest of the list, `c`
became a third operand and the call failed with `invalid native argument`. `VM_EvalLogic` (`jdo.c`) short-circuits:
the right operand runs only when the left one leaves the result open, so `u != null and GetUnitTypeId(u) == 'hfoo'`
never passes null on. Mixed chains group from the right (`a or b and c` is `a or (b and c)`), unchanged and not
checked against retail. Tests: `wc3_jass_map.logic_operator_*`.

### Game save/load event and filename natives

`TriggerRegisterGameEvent` supports `EVENT_GAME_SAVE` and `EVENT_GAME_LOADED`
with real event handles, normal trigger enabled-state semantics and save/load
registry identity. `GetSaveBasicFilename` exposes the logical slot basename
only while the menu/server save or successful load notification is dispatched.
The in-game named/quick save, server `save`, and server cross-map restore paths
invoke the handlers at their respective boundaries. JASS `SaveGame` and
`LoadGame` requests are deferred to VM-safe session boundaries; successful
scripted zone restores dispatch `EVENT_GAME_LOADED` with `MAP_RELOADED` set
during the return callback. See
[trigger events](../../docs/games/warcraft-3/trigger-events.md) and
[save/load](../../docs/games/warcraft-3/save-load.md).

### Scripted save filesystem natives (Rexxar zone paths)

`SaveGameExists`, `CopySaveGame`, `RenameSaveDirectory`, and `RemoveSaveDirectory` are registered and use engine-owned restricted filesystem callbacks. These only operate within the current script-save session namespace and accept `Blizzard\Zones` / `Blizzard\<slot>` directories, plus flat scripted slots. Copying is bounded and atomic on POSIX; the parent directory cannot be renamed or removed. Manual save slots are not accessible. `SaveGame` defers its write to the end-of-frame VM-safe boundary and `ChangeLevel` waits for successful persistence. `LoadGame` defers to the session loader, which validates the saved map before loading it and restores the snapshot afterward. See `docs/games/warcraft-3/save-load.md`.

- Rexxar multi-map `LoadGame` defers to the session loader, preserving the private scripted save scope and allowing different-map `.w3z` restores; paired `SaveGame`/`LoadGame` only dispatch after a successful VM-safe source snapshot. Internal zone restores dispatch `EVENT_GAME_LOADED` with `MAP_RELOADED` set so the map can import travelling Heroes without running the named-user-load handler.


### Buff-removal JASS natives

`UnitRemoveBuffs` and `UnitRemoveBuffsEx` now remove explicitly classified,
ordinary timed status records using the normal `STATUS_REMOVE_SCRIPT` lifecycle,
including owner cleanup and a single post-removal status/UI refresh. The basic
native selects either polarity with either magical or physical resistance; the
extended native applies its explicit polarity and resistance selections.
Unclassified and ambiguous records, undispellable statuses, and timed-life
ownership are preserved. Extended `timedLife`, `aura`, and `autoDispel` categories
are **not implemented**: the status representation does not yet distinguish
those categories. They must not be guessed from a status timer or a TargetArt
flag. This is partial, conservative compatibility, not full retail equivalence.

### Classified buff removal and legacy gameplay natives

`UnitRemoveBuffs` and `UnitRemoveBuffsEx` are registered in `api_unit.h` and
remove explicitly classified, ordinary dispellable timed statuses using
`unit_removestatus_deferred(..., STATUS_REMOVE_SCRIPT)`. Negative/positive and
magical/physical filtering use `buff_flags`; ambiguous or unknown status
classification does not trigger removal. Special `timedLife`, `aura` and
`autoDispel` categories are not yet independently modeled: the extra booleans
are accepted but do not yet select these classes. `UnitRemoveBuffsBJ` and
`UnitRemoveBuffsExBJ` in Blizzard.j define the filter combinations, including
`NONTLIFE` with aura selection enabled.

`SetUnitExploded` sets/clears a persistent unit flag used by `unit_die` to
spawn the unit's `UnitProfile.SpecialArt` as a temporary model effect and to
skip corpse/death sound/animation while keeping the normal death event and
resource lifecycle. This is distinct from summoned units' magical effect art.
`SetCampaignMenuRace` accepts campaign races 1..4 and chooses the corresponding
registered menu command on campaign EndGame/quit; unsupported values leave the
selection unchanged. `SetCampaignMenuRaceEx` is separate and remains a stub.
## Item handoff natives

`UnitDropItemTarget(unit, item, widget)` now accepts an allied inventory-capable
unit recipient and queues the regular give-item order. It is not a synchronous
inventory mutation: the source approaches within `Misc.GiveItemRange` and the
item changes carrier at order completion. Existing point drops and neutral shop
pawn UI remain separate. `UnitAddItem(unit, item)` now also moves an item already
carried by another unit directly between authoritative inventory slots, without
requiring a world drop or changing the item handle. Scripted Soul Gem slot
reattachment remains the first branch. See
[Inventory And World Items](../../docs/games/warcraft-3/inventory-and-items.md#unit-to-unit-item-handoff).

Item pools: `CreateItemPool`, `DestroyItemPool`, `ItemPoolAddItemType`, `ItemPoolRemoveItemType` and `PlaceRandomItem` implement bounded weighted item creation (see `docs/games/warcraft-3/inventory-and-items.md`).

Item owner/death-drop natives: `GetItemPlayer` and `SetItemPlayer` use item
entity player ownership independently of inventory carriers. `SetItemDropOnDeath`
overrides the carrier inventory's default death-drop policy per item. The
`SetItemPlayer` `changeColor` flag currently has no additional visual effect.
