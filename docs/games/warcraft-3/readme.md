# Warcraft III

This is the main game target for OpenWarcraft3. It is the most complete path in the tree, and the place where the engine is being shaped into a playable RTS rather than only a viewer.

The code here owns Warcraft III-specific game logic, JASS, SLK/profile parsing, MDX and W3M rendering hooks, the client-side FDF UI, and the Warcraft III test suites.

## Status

Playable prototype. Not parity yet.

For players, [What plays and what differs](progress-report.md) says what plays and links every known difference from
1.29.2: the issues labelled [parity](https://github.com/saschb2b/open-work-work/issues?q=is%3Aissue+is%3Aopen+label%3Aparity).

The current build can start from the menu, launch campaign or map content, render Warcraft III terrain/models/UI, run a server-authoritative simulation, and execute a growing slice of unit, command, combat, JASS, UI, and networking behavior. It is still an indie engine project in motion: solid foundations, visible gameplay, lots of systems present, and plenty of rough edges.


## Working

- Warcraft III MPQ-backed data loading through the shared archive layer.
- W3M/W3X map archive loading for maps present in the configured data folder or test archive.
- Warcraft III terrain rendering through the game renderer hooks.
- MDX model loading and rendering, including animation evaluation paths used by units and UI models.
- Client-side FDF UI runtime for menus, dialogs, map selection, options, single player flow, and Warcraft-style frame layout.
- Main menu and Single Player campaign selection flow.
- Quake-style console, cvars, command completion, and map command routing.
- Listen-server loopback play path and UDP client/server plumbing.
- Server-authoritative unit simulation with selection commands, movement, collision, basic pathing, animation states, health, damage, death, and inventory slots.
- Basic RTS command and ability coverage, including move, stop, attack, train, summon, item flow, Thunderbolt-style target spell behavior, timed life, stun status, and selected aura/status hooks.
- JASS VM and native API coverage for many gameplay-facing functions.
- SLK/profile parsing for Warcraft III data tables.
- Deterministic test assets and game-specific tests under `games/warcraft-3/tests/`.

## Partial

- Combat and abilities are functional but intentionally selective. Many Warcraft III ability codes are registered as stubs or partial local behavior.
- Fog of war has authoritative server-side state and network sync coverage, but the full gameplay/rendering polish is still evolving.
- UI is client-side and FDF-driven, but not every in-game panel or Battle.net-era screen is implemented.
- Asset compatibility is strongest around original Warcraft III data, with ongoing work for later 1.29-era data and edge cases.
- Multiplayer transport and lobby flows exist, but this is not yet a finished multiplayer product.
- Warcraft map/background music has JASS playlist/state handling and optional `FFMPEG=1` decoding; menu glue music, map skin overrides, and exact remaining retail timing semantics are still incomplete.

## Not There Yet

- Full campaign scripting and trigger parity.
- Complete Warcraft III object-data overrides, the remaining upgrade-effect families, build rules, and race-specific gameplay.
- Full ability, buff, autocast, item, and hero-system parity.
- Complete save/load, replay, AI, and editor-level map behavior.
- Production-grade user experience around errors, missing assets, and unsupported maps.

## Build And Run

Build the default target:

```bash
make build
```

Run the Warcraft III client:

```bash
make run
```

Run a map directly:

```bash
make run-map
```

Useful validation:

```bash
make test
make test-ui
make test-jass
```

## Notes

This target expects a legitimate Warcraft III data folder. Original assets, names, and game data belong to Blizzard Entertainment. The repository contains code, fixtures, and generated test assets, not the retail game data.

## Documentation

File formats, renderer notes, UI/FDF behavior, and gameplay coverage work used by this target. Engine-wide client, server, networking, and runtime-module docs live under `docs/architecture/`.

### File Formats

- [Warcraft III Map Format](file-formats/map.md)
- [Warcraft III MDX Model Format](file-formats/mdx.md)
- [SLK Spreadsheet Format](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/file-formats/slk.md)
- [UI Frame Definition File](file-formats/fdf.md)

### Detailed File Notes

- [Warcraft III File Format Specifications](file-docs/readme.md)
- [MPQ Archive Format](file-docs/mpq.md)
- [W3M / W3X Map Container](file-docs/w3x-w3m.md)
- [W3N Custom Campaign](file-docs/w3n.md)
- [war3map.w3e Terrain](file-docs/w3e.md)
- [war3map.doo Doodads](file-docs/doo.md)
- [war3map.shd / war3map.wpm](file-docs/shd-wpm.md)
- [Warcraft III FDF Reference](file-docs/fdf.md)

### Implementation Notes

- [Game module layout](game-module-layout.md): the domain folders of `games/warcraft-3/game/` and where a source goes.
- [Warcraft III Data Version History](data-version-history.md): selected units and ability changes added after the 1.07 TFT baseline.
- [Terrain Deformation](terrain-deformation.md): craters, ripples and an Earthquake's ground, who sees them and what ends them
- [Economy And Unit Presentation](economy-and-unit-presentation.md)
- [The Label Over A Unit Under The Cursor](hover-label.md): who reads an owner, a name, a level or nothing.
- [Harvest timing](harvest-timing.md)
- [Haunted and Entangled Gold Mine income](haunted-and-entangled-mine-income.md): when an Acolyte's or a Wisp's gold
  comes in.
- [Unit Portraits](unit-portraits.md): 3D portrait model lookup, missing-camera handling, `animProps`/`Stand` sequence selection and vertex tinting.
- [Portrait Hit Points](portrait-hit-points.md): when the portrait's hit points and mana show.
- [Call to Arms And Militia](call-to-arms-and-militia.md)
- [Timed Status Presentation](timed-status-presentation.md)
- [Unit Model Versions](unit-model-versions.md): the `_V1` models of 19 unit types, `fileVerFlags` and `uver`.
- [Reforged Models](reforged-models.md): MDX version 1800 and how its surface maps are lit.
- [What Reign Of Chaos Does Without](edition-rows.md): the tables' rows with `version` 1 are not there in that edition.
- [Unit Vertex Color](unit-vertex-color.md)
- [Ghost draw](ghost-draw.md): dissipating Heroes and ethereal units drawn as added light, as 1.29.2 does.
- [Undead07 Shield Zones](undead07-shield-zones.md)
- [Unit Selection And Control](selection-and-control.md)
- [Saving and loading a multiplayer game](multiplayer-save-load.md): what 1.29.2 does on LAN, measured; still to come
- [Lobby Advanced Options](lobby-options.md): the map flags each control sets in 1.29.2 and what the game applies
- [Observers and referees](observers.md): the lobby's observer rows, an observer's vision, orders and end in 1.29.2
- [Co-op campaign](coop-campaign.md): two machines share the one campaign player on LAN (owner decision), the Share Units row, what is left
- [Chat targets](chat.md): Enter to allies, Shift+Enter to everyone, observers and private lines, who receives each, `/squelch`, whose chat is shown and `/mute`
- [Chat cheat codes](chat-cheats.md): the codes a single-player game takes in chat, measured in 1.29.2
- [Arrow key events](arrow-key-events.md): `EVENT_PLAYER_ARROW_*` for each press and release, measured in 1.29.2
- [Click And Box Selection Rules](selection-rules.md)
- [Selecting Items And Destructables](widget-selection.md)
- [Team Colors](team-colors.md)
- [Health Bar Colors](health-bar-colors.md): the bars over units by life or by side, and the set for red-green color blindness
- [Shift Order Queue](order-queue.md)
- [Event filters and units in range](event-filters.md): which events ask the filter of their registration and with which unit, and when `TriggerRegisterUnitInRange` finds a unit
- [Rescuable units](rescue.md): `SetUnitRescuable`, the rescue events, how near a rescuer has to come and what a rescuable player slot does
- [Order of region events](region-event-order.md): which enter and leave filters and actions come first where regions overlap and when several units cross
- [Keys of the main menu](menu-keys.md): letters, Tab, Enter and Escape on each page, and long texts in edit boxes
- [An ally's building and another player's Hero in the panel](ally-panel.md): the ally's resources, no experience bar, what an enemy's unit shows
- [The panel of a hold](hold-panel.md): passengers' seats, icons and life bars, measured in 1.29.2
- [The level and class under a unit's name](unit-class-line.md): who shows `Level 3` or `Mechanical` in the info panel
- [Transport script orders](transport-script-orders.md): a script's `load` and `unload` on a Zeppelin, and how one comes for a unit that is sent aboard, measured in 1.29.2
- [Load events and alliance changes](load-events.md): who hears that a unit is taken by a transport, Burrow, mine or Kodo, and the alliance change event
- [Attack reaction delay](attack-reaction-delay.md): the random `ReactionDelay` wait before an Attack order walks,
  turns or swings, which orders take it, and the retail probes.
- [Fleeing a hit](flee-when-hit.md): a unit that cannot answer a hit runs 300 from the hitter under an Attack order, a creep out of the hitter's reach.
- [Group Attack And Chase Gaps](group-attack-chase-gaps.md): remaining combat-movement parity work and acceptance coverage.
- [Persistent Hero And Idle-Worker Shortcuts](unit-shortcuts.md)
- [The army key](army-key.md): one key for the whole army, unbound from the start, and who belongs to it
- [Custom Keyboard Shortcuts (CustomKeys.txt)](custom-keys.md)
- [Deny Indicator](deny-indicator.md): "Denied" over a unit its own side killed, an Interface option after Reforged 2.0
- [Command card layout: buttons that share a cell](command-card-layout.md)
- [Spell Book (`Aspb`)](spell-book.md): submenu layout, shared cooldowns (`DataB`), `DataE` merging, disabled passive containers, item Spell Books, measured in 1.29.2
- [Hotkey editor (Options, Hotkeys page)](hotkey-editor.md)
- [Quick Cast](quick-cast.md): the option that casts a targeted spell at the cursor on its hotkey
- [Ally Plans](ally-plans.md): the options that show your allies' cursors, next orders, structures to be placed and
  selections, and hide your own from them
- [Refused spell targets](spell-target-refusals.md): the message and sound 1.29.2 gives each refused click, measured
- [Pathfinding And Harvest Reachability](pathfinding.md)
- [Waiting for a route field](route-fields.md): what leads a unit until its route is built, whose is built next, and what
  a fallen tree or a new building changes.
- [A unit on ground it cannot stand on](blocked-ground.md): what `SetUnitX/Y` leaves there, and the order that moves it out
- [Pathing Footprint Size Classes](pathing-footprint.md)
- [Routes traced against 1.29.2](route-traces.md)
- [Arriving at a crowd](move-crowd-arrival.md): how a point Move ends at the units already standing on its point.
- [Reinforcement streams](crowd-stream.md): units sent one after another to a point pack round it, not in a single file.
- [Where a move ends](move-end-point.md): a Move and an Attack order to a point end on one spot, and where.
- [Walkers standing aside](move-yield.md): a walker stands 0.6 s while a faster one of its owner steps round it.
- [Target choice](target-choice.md): whom a unit attacks by itself, and when it turns to a better enemy.
- [Crowd melee](crowd-melee.md): how a blob of melee units behind its own fighting front waits, goes round, or turns
  to an enemy it can reach, instead of pacing.
- [Moving to an unreachable point](move-unreachable-goal.md): where 1.29.2 stops a unit that cannot reach its point,
  and the rule Open Work Work follows.
- [Attacking a gate that closes a room](attack-enclosed-gate.md): why Archers stood still before NightElfX01's prison
  gate, and how a chase onto a destructable reaches its outer face.
- [A lost attack target](attack-target-lost.md): the attacker walks on to the body, a computer's unit then goes home;
  before a closed room the attacker walks to the nearest place and his order ends.
- [Attack reach](attack-reach.md): a building is reached at its collision circle, or with the attacker's pathing square
  pressed against its footprint; where 1.29.2's swings start and land.
- [How often a unit swings](attack-swing-rate.md): the next swing starts when the cooldown and backswing run out, not
  at the attack animation's end, and a change of the attack speed moves it at once.
- [How long an attack's missile flies](missile-flight.md): from `launchY` ahead of the unit at `Missilespeed`; a near
  target is hit at the damage point.
- [How a group order spreads the group](group-order-spread.md): the grid 1.29.2 stands a `GroupPointOrder` group and a
  player's right-clicked selection in.
- [How flying units push each other apart](flyer-repulse.md): idle flyers drift to 150 or 205 apart (`repulse`).
- [Formation movement](formation-movement.md): the group's shared speed, the minimap button and Alt-F that turn it off,
  and Alt flipping it for one order.
- [Formation ranks](formation-ranks.md): melee in front, ranged behind; the rows each `formation` rank stands in.
- [Groups crossing](group-crossing.md): how two walkers meeting head-on pass each other.
- [Unit facing](unit-facing.md): the gameplay facing that turns at `turnRate` and the drawn facing `GetUnitFacing`
  reports, which follows it by the `orientInterp` curve decoded from 1.29.2.
- [Turret heads](turret-heads.md): towers, wards and rooted Ancients turn their head to what they attack, and
  `SetUnitLookAt` turns a part of any unit.
- [Unit types with an empty or zero field](empty-unit-fields.md): what 1.29.2 makes of them, and Move as an ability.
- [Moving buildings](moving-buildings.md): unit types marked as a building that have a speed, and what they leave behind.
- [Buildings as last seen](last-seen-buildings.md): what a player sees of a building in the fog, until its place is in
  sight again.
- [Building ground textures](building-ground-textures.md): how the picture under a building comes, goes and lies under craters.
- [Naval Movement And Water Pathing](naval-movement.md): `float`/`amph` routing, water pathing, collision domains, and bridge semantics.
- [Way Gates](way-gates.md)
- [Inventory And World Items](inventory-and-items.md)
- [Item Life, Death And Attacks On Items](item-life.md)
- [Where An Item Comes To Lie](item-ground.md): beside a building or tree, not under it.
- [Death Events Of Units, Trees And Items](widget-death-events.md): `TriggerRegisterDeathEvent`, the order of a unit's death events, removed units and trees, and a tree's life from a script.
- [Item keys](item-keys.md): the number pad uses the Hero's items, also while a spell waits for its target, and no key plays while the script holds control, measured in 1.29.2
- [Inventories Past Six Slots](inventory-size.md): custom maps' opt-in `OwwSetUnitInventorySize`, never in melee
- [Using An Item From A Script](script-item-use.md): `UnitUseItem`, `UnitUseItemPoint`, `UnitUseItemTarget` on a click's path.
- [What A Carried Item Aims At](item-aims.md): which items ask for a point or a unit, and the runes that share their ability.
- [Stock Items With A Spell Of Their Own](stock-item-spells.md): Wand of Mana Stealing, Amulet of Recall, Ancestral Staff and Wand of Neutralization, measured in 1.29.2, and uses it refuses.
- [What A Script May Order A Unit At](script-orders-at-targets.md): smart, move, attack, patrol, attackonce and attackground at a target, from a unit and from a group, and units of slots nobody plays.
- [Orders Without A Target, And Orders Without A Name](bare-orders.md): who takes `move`, `attack`, `harvest` or `repair` without a target and stops, and the ids `OrderId2String` does not know.
- [Orders To A Stunned Or Paused Unit](held-orders.md): a stunned unit's order waits for the stun's end, a paused unit refuses all but `stop`, and both read 851973.
- [Units Held Where They Are](bound-units.md): what a net, Entangling Roots and Purge's pause leave of an order, what the unit takes, refuses and fights then, and its dark buttons.
- [Orders To A Unit That Is Not The Player's](neutral-orders.md): `IssueNeutral*Order` on any unit, what a stranger's unit refuses, and the answer to a building as a point order.
- [What A Script May Aim A Spell At](script-spell-aims.md): the order natives with a spell on a unit, at a point and without a target, and the events each raises.
- [Two Abilities On One Order](shared-orders.md): which spell of a unit takes an order two of them answer, and the cooldown each keeps for itself.
- [Random Item Natives](random-item-natives.md): `ChooseRandomItem` by `oldLevel`, `ChooseRandomItemEx` by `Level` and class, and the evidence.
- [Map Trigger Strings in Authored Names](trigger-strings.md)
- [Trigger Event Dispatch And Response Context](trigger-events.md): queued event actions, immediate `TriggerExecute`, and nested coroutine context.
- [JASS Local Player And Per-Player Values](jass-local-player.md): `GetLocalPlayer()` stored in variables, per-player lanes, local-player `if` chains, a `return` in one player's branch, accepted desync limits.
- [Runtime Unit Spawn Lifecycle](unit-spawn-lifecycle.md)
- [Human07 Mission Troubleshooting](human07-troubleshooting.md): mission-end, AI assault, removal, spawn, collision, and Birth regressions.
- [Neutral Shops And Mercenary Camps](neutral-shops.md)
- [How an open shop looks](shop-looks.md): a ware's icon, count, sweep and tooltip in each state, the customer's items beside it.
- [Ability And Item Effects](ability-and-item-effects.md)
- [The Point An Effect Hangs On](effect-attachment-points.md): the names of attachment points in the data and in scripts, a model without the point, dying effects.
- [Ability Effect Sounds](ability-effect-sounds.md): `Effectsound` at the cast's effect, a buff's `Effectsoundlooped` from its art.
- [Eight Item Retail Behavior](eight-item-retail-behavior.md): invulnerability potion, item Immolation, Lion Horn aura, chain dispel, runes, and quest item caveats.
- [Cyclone](cyclone.md): organic-enemy action lock, ROC BuffID fallback, TFT `organic` targs.
- [Illusions](illusions.md): Mirror Image and Wand of Illusion; damage dealt/taken factors on the illusion's buff, timed life, dispel death.
- [Entangling Roots](entangling-roots.md): BEer root/disarm, channel interruption, authored Eer1 DPS, dispel/save lifecycle.
- [Volcano](volcano.md): channeled molten-rock waves; Dur is stun length, DataB×DataC is channel length.
- [Taunt](taunt.md): Mountain Giant Atau/ANta; closest ten enemies in Area get a real Attack order on the caster.
- [Pocket Factory](pocket-factory.md): timed factory producer; DataB is Clockwerk unitCode via `S_SpellDataId`.
- [Stasis Trap](stasis-trap.md): Asta ward arm/detect/detonate; DataD/HeroDur stun, BuffID `Bsta`.
- [Sentry Ward](sentry-ward.md): Aeye/AIsw summon; detect radius from Adt1 Rng via `S_UnitIsDetected`.
- [Self Destruct](self-destruct.md): Clockwerk/Sapper Kaboom; `DataF` death blast via `S_UnitDeathAbilities`.
- [Rain of Chaos](rain-of-chaos.md): point-target Inferno landings, DataA abilCode, not channeled.
- [Inferno](inferno.md): point-target delayed blast + summon; DataB life, Dur stun, DataC delay.
- [Dark Portal](dark-portal.md): Archimonde point-target demon exits; DataA unitList, DataB/C min/max, not Mass Teleport.
- [Mass Teleport and Teleport Items](mass-teleport-channel-cleanup.md): `AItp`, `AHmt`, `AImt`, `ANpr`, `ANsa`, and `AUds` targeting, 1000-unit point/minimap snap, `UNIT_TYPE_TOWNHALL` checks, and charge/channel cleanup (measured in 1.29.2).
- [Healing Spray](healing-spray.md): channeled point heal waves; DataA/DataF heal/waves, DataD max budget.
- [Transmute](transmute.md): kill unit for `goldCost * DataA`; DataC max creep level.
- [Fan of Knives](fan-of-knives.md): target-cap selection, enhanced-physical damage, authored cast/knife effects, and remaining retail questions.
- [Adding Warcraft III Abilities](ability-implementation.md): data, procedure macros, registration, and tests.
- [Creep Ability Aliases](creep-ability-aliases.md): `code=` mapping, parent-owned registry rows, not `s_creep.c`.
- [Disease Cloud](disease-cloud.md): which carrier wears the cloud, infects and leaves a Plague Ward.
- [Creep Combat Effects](creep-combat-effects.md): Disease Cloud, Pulverize, Web, Monsoon and Incinerate data contracts, lifecycle and save/load tests.
<- [Item Orbs](item-orbs.md): `AIDB` orb DataA damage via `CAbilityAttackBonus`, `S_OrbOnHit` BuffID state.
- [Unit Stat Modifiers](unit-stat-modifiers.md): modifier ledgers, physical/spell/direct damage paths, and implementation checklist.
- [Attack Damage](attack-damage.md) and [the damage bonus of auras and statuses](attack-damage-bonus.md), the green or red number in the panel.
- [Poison Attacks](poison-attacks.md): `Aven`/`Apoi`/`Apo2` on-hit buff state and data-driven periodic DPS.
- [Implemented Ability Verification Review](ability-verification-review.md): reproduced failures, lifecycle fixes, and permanent regression coverage.
- [Wave Spell Timing](wave-spell-timing.md): Blizzard and Rain of Fire waves one `Cast` apart, channel length, the other wave spells' intervals.
- [Campaign Map Audit](map-audit.md): bounded bulk runtime sweeps with per-map errors and retained logs.
- [Campaign screen ambient sound](campaign-ambient.md): each campaign's AmbientSound loop on its screen.
- [Campaign completion check](campaign-completion.md): every mission played to its end headless, per-mission result.
- [Save/Load](save-load.md): versioned game serializer, Hero walk/save/load campaign diagnostic.
- [Automatic saves](automatic-saves.md): when a solo game saves itself, the three it keeps, and what a save costs.
- [Preload files](preload-files.md): what `Preload`/`PreloadGenEnd` write to CustomMapData, 1.29.2's text measured.
- [JASS location-handle lifecycle](jass-location-lifecycle.md): safe removal, alias invalidation and snapshot treatment.
- [Score Screen](score-screen.md): authoritative player-score accounting, `GetPlayerScore`, save contract, and remaining retail-FDF/result-transition work.
- [The End of a LAN Game](lan-game-end.md): who leaves on whose OK, and the black screens it had.
- [Score Debug Build](score-debug-build.md): `WC3_DEBUG_SCORE=1` plus runtime cvar, compiled-out logging and regression coverage.
- [Retail Score Experiments](retail-score-experiments.md): repeatable retail map extraction, passive score tracing, safe repacking, Wine capture, and UnitBalance comparison.
- [Custom-Map Compatibility Sweep](custom-map-compatibility.md): running popular custom maps in bulk, the fixes it led to, and the open gaps.
- [Tower defense](tower-defense.md) covers repeated shots, training during combat, sale triggers and wave orders.
- [Hero Siege Maps](hero-siege.md): X Hero Siege from hero pick to the last boss, the castle's damage, 3.12's chain to victory, per-version status and a scripted run.
- [DotA Custom-Map Playability](dota-map-playability.md): protected-MPQ load, hashtable demand, and map-imported object data for DotA 6.83d.
- [Reforged-Era Maps](reforged-maps.md): w3i 33, 1.32 placement skins, object data v3, 24-slot player numbering, Reforged declarations and natives, and what 1.29.2 data cannot provide.
- [Reforged Art and Campaign](reforged-art.md): `fs_reforged`, which files stand in for classic ones, Reforged's own missions and the natives they call, and how the game's animation times become Reforged's.
- [Custom-Map Script and Object-Data Contracts](custom-map-script-contracts.md): Channel spells, script-added item bonuses, buff rawcodes in JASS, `war3map.w3h`, Misc hero constants
- [Handle numbers](handle-numbers.md): where `GetHandleId`'s count starts, when players and placed trees get theirs, what each native takes and when a number is used again, measured in 1.29.2
- [Hashtables](hashtables.md): what an entry holds, when it loads as null, what each player's machine keeps, the order of a flush, limits and saves, measured in 1.29.2
- [Group member order](group-member-order.md): which unit `FirstOfGroup` gives, the ids a group sorts by and the order queries meet units in, measured in 1.29.2
- [Leak Cleanup Idioms](leak-cleanup-idioms.md): DestroyGroup, RemoveLocation, DestroyTrigger in a run-once trigger, DestroyEffect, dummy casters, fading text tags and maps that never clean up, measured against 1.29.2
- [Ability Coverage](architecture/ability-coverage.md)
- [Flat C Ability System: Flags and Message Procedures](ability-system.md)
- [Ability Inheritance: Binary Evidence](ability-inheritance-binary.md)
- [Breakable Destructables](breakable-destructables.md)
- [Scripted Doodad Animation](doodad-animation.md)
- [Warcraft III UI System](architecture/ui.md)
- [UI Flow](architecture/ui-flow.md)
- [UI Quick Reference](architecture/ui-quick-reference.md)
- [Map Renderer](architecture/map-renderer.md)
- [Hero Ability Progression](hero-abilities.md)
- [Arthas Hero Abilities](arthas-abilities.md)
- [Ability Identity and Cooldown Ownership](ability-system.md#rawcode-and-procedure-identity)
- [Regeneration Auras And Fountains](regeneration-auras.md)
- [Cinematics](cinematics.md)
- [Cine filter](cine-filter.md)
- [Camera height](camera-height.md)
- [Time Of Day](time-of-day.md)
- [Timer Dialogs And Mission Countdowns](timer-dialogs.md)
- [JASS Timers](jass-timers.md): expiry order and periods shorter than a frame, script sleeps and a sleep in the middle of an expression
- [The steps of the game clock](tick-clock.md): on which side of a script's look a production ends
- [Leaderboards And Counted Objective HUDs](leaderboards.md)
- [Hero Death Message](hero-death-message.md)
- [Select Target Hint](select-target-hint.md)
- [Hero Revival](hero-revival.md)
- [Hero Tokens](hero-tokens.md)
- [Sounds](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/sounds.md)
- [Music Playback](music.md)
- [HUD Media Lifetime](hud-media.md)
- [Campaign Loading And Asset Resolution](loading-and-assets.md)
- [Loading Screen Texts](loading-screen.md)
- [Quest And Message Log UI](quest-and-message-log-ui.md)
- [Allies Menu](allies-menu.md)
- [Building Damage Rendering](building-damage-rendering.md)
- [Human Barracks Unit Abilities](human-barracks-unit-abilities.md)
- [Research And Upgrades](research-and-upgrades.md)
- [Research Effects: Attack Speed, Armor Type, Auras, Ultravision, Lumber, Coverage](research-effect-coverage.md)

- [Building construction](building-construction.md) — the index of the construction pages: shared build/train tech availability, structure upgrades, cancel refunds, placement validation, Human construction and power building, Repair.
- [Where CreateUnit puts a structure](create-structure-snap.md) — the 64-grid snap and the ring search off blocked ground, measured in 1.29.2.
- [Where CreateUnit puts a unit next to units](unit-placement-cells.md) — squares of pathing cells, collision 0, Ghost and Locust, measured in 1.29.2.
- [Where a trained or sold unit leaves its building](unit-exit-spot.md) — the 32-unit ring walk past each pathing texture, measured in 1.29.2.
- [Where a summoned unit stands](summon-spots.md) — ahead of its caster, the illusion beside its target, the split Brewmaster, measured in 1.29.2.

- [Ability message procedures](ability-procedures.md): registry, payload/result contracts, default delegation, and lifecycle.

- [Player AI](player-ai.md): Blizzard's `.ai` scripts on the engine's natives, towns, expansion, hero items and revival, and its pages on [gathering](player-ai-gathering.md), [expansion](player-ai-expansion.md), [`SetProduce`](player-ai-setproduce.md), [Footman Frenzy's research order](footman-frenzy-ai-research.md), [hero cost](player-ai-hero-cost.md), [campaign natives](player-ai-campaign-natives.md), [a computer's units walking to its town](player-ai-unit-homing.md), [the units a script takes from it](player-ai-released-units.md), [where a computer builds](ai-build-site.md), [where its expansion hall goes](ai-expansion-site.md), [when its units step back from a fight](ai-unit-flee.md), [when its town is threatened](ai-town-threatened.md), [when its units use and buy items](ai-item-rules.md), [their item uses, measured](ai-item-measurements.md), [when its Hero drinks a healing potion](ai-hero-potion-hit.md), [whom it is told to attack](player-ai-enemy-targets.md), [which creep camp it goes for](player-ai-creep-camps.md), [the walk of its attack captain](player-ai-captain-walk.md), [how that keeps its group together](player-ai-captain-group.md), [its fight](player-ai-captain-fight.md), [its retreat and allied defence, measured](player-ai-captain-measured.md), [the units it keeps at home](player-ai-home-army.md) and [AMAI, a computer the community wrote](player-ai-amai.md).
- [Computer against computer](match-runner.md): `tools/oww.py match`, series of games between two computers without a window, and who wins how often.
- [Hard and Master, our own computers](master-computer.md): the two levels that 1.29.2 does not have, how their script plays, and how often it beats Normal and Insane.
- [Spell Events Of Repairing, Loading And Unloading](work-spell-events.md): when Repair, Load, Drop and a Burrow's Battle Stations and Stand Down raise the spell events, what they name, and which work raises none.
- [Spell cast phases](spell-cast-phases.md): the turn, cast point and backswing of every cast as 1.29.2 has them, and which spells are instant.
- [The hold after an instant cast](instant-cast-acquire-hold.md): an instant cast or a toggle stops the unit acquiring until its next ordinary order.
- [Shockwave](shockwave.md): the travelling wave as measured in 1.29.2, its reach on each tick and how the cap splits.
- [The autocast of a form and of a late research](form-autocast.md): each form of a unit keeps its own switch, and a research switches the default it unlocks on, measured in 1.29.2.
- [The abilities a unit keeps as its type changes](form-abilities.md): what a script gave goes with a morph or an upgrade unless it was made permanent, and what it took comes back, measured in 1.29.2.
- [Raise Dead's corpse search](raise-dead.md): how far Raise Dead looks for its corpse, measured in 1.29.2.
- [Corpses a script makes](script-corpses.md): `CreateCorpse`, `UnitSuspendDecay`, permanent corpses and the decay event.
- [Images and ubersplats a script makes](script-images.md): `CreateImage` and `CreateUbersplat` as 1.29.2 draws them, and how ours does.
- [When a computer's units and creeps cast in a fight](ai-spell-rules.md): the moment and the rule of 1.29.2 for each spell at an enemy, at a crowd and for the caster itself.
- [Spells cast by computer players and creeps](ai-spell-casting.md): the heals, wards, dispels and other spells a unit without a player casts in turns, on whom, and what is left out.
- [The spells creeps open a fight with](creep-opening-spells.md): when a creep throws Sleep, Purge, its bolts and the like, and at whom, measured in 1.29.2.
- [Neutral Creep Ability Tests](neutral-creep-ability-tests.md) — source matrix and executable gameplay contracts.
- [Creep Ability Sandbox Map](creep-ability-sandbox.md) — generate and launch the local retail creep inspection map.
- [Item Pickup Sandbox Map](item-pickup-sandbox.md) — generate and launch a map with every retail item, including runes.
- [Retail Shop Item Tests](retail-shop-item-tests.md) — verified item/shop rawcodes and transactional stock tests.
- [Hero Item Reference Tests](hero-item-reference-tests.md) — all five Blizzard item category references, rawcode status, and behavior acceptance matrix.
