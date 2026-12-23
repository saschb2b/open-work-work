# In-place structure upgrades (`uupt`)

Part of [Building construction](../building-construction.md).

Unit-type structure upgrades such as Human Town Hall -> Keep are distinct from `UpgradeData.slk` research. The source building's `UnitProfile.Upgrade` / `uupt` list supplies the allowed target unit rawcodes. `G_GetBuildingUpgradeCommandState()` re-checks that list on both command-card construction and command execution, so a client cannot submit an arbitrary building morph.

The list works on units too, and its targets need not be buildings: 1.29.2 shows Legion TD Mega 3.44's Race Picker
(`e000`, a unit with no `isbldg`) its `Upgrade=u001,u000,...` builder units as command buttons and turns it into the one
clicked after the 1 s build time. A target is any rawcode with a UnitUI model (`G_IsUpgradeTargetType`); an upgrade
(research) id has none, which is how `G_BuildingUpgradeActive()` tells the two uses of the edict's `research` block
apart. Only building targets on structures were accepted before, leaving that command card empty. A unit that
completes an upgrade displaces nobody; only a structure's new footprint moves the units it covers
(`wc3_unit_upgrade_to_unit.*`).

The accepted command follows the Warsmash `CAbilityUpgrade` / `CUnit.beginUpgrade` ownership model:

```text
UnitProfile.Upgrade / uupt
    -> G_GetBuildingUpgradeCommandState
       -> target is a building
       -> target technology maximum
       -> target Requires / Requiresamount
       -> relative target gold/lumber cost
       -> target Food Used - source Food Used
    -> G_StartBuildingUpgrade (units/building_upgrade.c)
       -> raise the order's event, run its triggers, ask the command state again
       -> deduct exact accepted cost
       -> reserve target Food Used on the existing edict
       -> mark target technology in progress
       -> clear ordinary orders
       -> hold the source building on its Birth progress sequence
       -> publish UPGRADE_START events
    -> G_RunBuildingUpgradeFrame
       -> advance target UnitBalance.buildTime
       -> instant build/warpten: complete on the next upgrade frame
       -> completion: G_TransformUnitType(existing edict, target)
    -> target unit data/model/stats/abilities/pathing
       -> preserve edict/JASS identity, owner, position, and health percentage
       -> refresh target Food Made/Food Used
       -> target rawcode now satisfies normal techtree counts
       -> publish UPGRADE_FINISH events
```

`Misc.RelativeUpgradeCost` follows Warsmash semantics: zero (and the compatibility default when the field is absent) charges the target unit's gold/lumber cost minus the source unit's cost. Non-zero charges the target's full unit cost. The displayed command tooltip uses the same calculated values as command acceptance/payment. Food is always the positive target-minus-source `foodUsed` delta for the availability check; once accepted, the existing building owns the target Food Used value immediately, matching Warsmash.

The upgrade state is owned by the **existing building edict**, not a hidden training child. Open Work Work reuses the edict's otherwise producer-local `research` scalar block for target rawcode, exact charged gold/lumber, duration, and progress; ordinary `UpgradeData.slk` research continues to live on hidden training queue edicts. This keeps save/load on the existing serialized edict layout while making the two lifecycles unambiguous through `G_BuildingUpgradeActive()`.

While upgrading, the command card exposes only `CmdCancelBuild`, ordinary target/point/immediate orders and idle auto-acquisition are rejected, and the normal build-queue panel shows the target icon with the `UPGRADING` progress label. The source structure remains attackable and retains its current health rather than receiving construction health gain. The source footprint remains authoritative until completion.

Player cancellation publishes `EVENT_PLAYER_UNIT_UPGRADE_CANCEL` / `EVENT_UNIT_UPGRADE_CANCEL`, restores the source Food Used value, removes the target in-progress reservation, and refunds `Misc.UpgradeRefundRate` of the gold and of the lumber charged (`G_UpgradeCancelRefund`, through `G_CancelRefund`; see [Cancel refund rates](cancel-refund-rates.md)). 1.29.2's `Units\MiscGame.txt` sets `UpgradeRefundRate=0.75 // for a cancelled structure upgrade`, so cancelling Town Hall -> Keep (320 gold, 210 lumber) returns 240 and 157; a map's `war3mapMisc.txt` overrides the key, and data without it gets 0.75. Each resource is rounded down, as the construction refund is; retail's rounding of a fractional refund (157.5 here) is not measured. `UpgradeDamageRefundPenalty=0` in the same file says damage to the building does not lower this refund, which is what the engine does; the key is not read. Ownership transfer first cancels the upgrade with the same refund while the original owner is still authoritative, preventing resource and techtree reservations from crossing players. Destruction or forced `RemoveUnit` tears down the same transient state without a refund. Tests: `wc3_upgrade_refund.*` (`t_upgrade_refund.c`). This is intentionally separate from spawned-building cancellation, whose construction refund/death policy remains unchanged.

Completion generalizes `G_TransformUnitType()` from mobile->mobile morphs to same-family building->building morphs. Cross-family unit<->building transforms remain rejected. For buildings the helper releases the old pathing texture, binds and spawns the target unit data on the same edict, preserves health/mana ratios and temporary combat modifiers, reapplies food, links the entity, and rebuilds static obstacles so the target footprint becomes authoritative. After the transform, mobile units overlapped by the new footprint are moved to distinct legal exits in entity order, using the same sequential placement policy as construction start/completion. Selection/JASS references keep the same edict identity; no destroy-and-respawn substitution is used.

This same data-driven path covers defensive structure upgrades such as Ziggurat -> Spirit Tower when the mounted Warcraft data exposes that `uupt` target and its prerequisites. The source building's Food Made contribution remains active during the upgrade; completion replaces it with the target unit's authored Food Made value. Ordinary attacks/idle acquisition are suppressed while `G_BuildingUpgradeActive()` is true, and the completed target receives its authored weapon/target-mask state through the normal unit transform/spawn path. Dynamic Ziggurat/Spirit Tower Blight growth is a separate unresolved terrain mechanic; see [Race Mechanics](../race-mechanics.md).

## Requests while a building is not ready

1.29.2 takes no training, research or revival at a producer that is under construction or upgrading in place,
whoever asks (#2886). Measured with `upgrading-hall.j`, where each refused order has an accepted control:

| Order | While building or upgrading | When finished |
|---|---|---|
| Backpack research, hall upgrading to a Keep | Refused | Accepted |
| Peasant, hall upgrading to a Keep | Refused | Accepted (idle hall) |
| Lumber Mill research, mill under construction | Refused | Accepted |
| `revive` on a dead Paladin, Altar under construction | Refused | Accepted |
| AI `SetUpgrade` and `SetProduce` for the same hall | Refused, both answer false | Research starts |

The engine accepted every refused row except training at a construction site, because the command checks read only
some of the three states. `G_ProducerOccupied` (`games/warcraft-3/game/units/building_upgrade.h`) now answers for
construction, Unsummon and an in-place upgrade in the training, research and revival checks, so the command card,
map scripts, the AI natives and the SC2 API agree. Tests: `wc3_bot_building_upgrade.upgrading_hall*`,
`wc3_building.scripted_*`. Retail comparison:

```sh
python3 tools/oww.py parity upgrading-hall --ensure \
    --import Scripts/upgrading-hall.ai=tools/parity/probes/upgrading-hall.ai
```

All 23 rows match. `SetUpgrade` answers false even for the research it starts
([every answer](../player-ai-setproduce.md#measured-every-answer)).

## Scripted progress and the completion cue

`UnitSetUpgradeProgress` sets the percentage of an active in-place upgrade (#2030). In 1.29.2, setting a Keep
upgrade to 99 leaves 1.4 seconds of its 140-second timer. Zero rewinds it. Values from 100 upward finish the
upgrade and fire its finish events before the native returns. Retail treats the percentage as unsigned, so
the tested negative value −5 also finished the upgrade. A paused Hall retains the new progress and finishes
on its next upgrade tick after unpausing. A canceled or completed upgrade has no progress left to set.

The same native left the measured Footman and Iron Forged Swords orders on their normal 20- and 60-second
timers. For those active training and research heads and for an in-place upgrade, the script reads
`GetUnitCurrentOrder() == 0`: the order is over once its triggers have run
([production orders](../issued-target-order-events.md#production-orders)).

Natural and scripted completion both queue the owner's skin-defined `UpgradeComplete` cue (#2026). The owner
hears it once, alongside the in-place type transform. A separate retail seat control verified silence for
another player's completion and confirmed that Blacksmith research still uses its own `ResearchComplete` cue.

## Upgrade animation and construction birth attachments

Measured in retail Warcraft III 1.29.2 (visual step probes across Town Hall -> Keep -> Castle, Scout Tower -> Guard/Arcane Tower, Great Hall -> Stronghold, Ziggurat -> Spirit Tower, Tree of Life -> Tree of Ages/Eternity, direct construction of Guard Tower `hgtw`, and cross-model Scout Tower -> Barracks upgrades with empty vs `upgrade,first` `uani`; issues `#2784` and `#2802`):

- **Source model stays active until completion, animated with target `animProps`.** During an in-place upgrade, 1.29.2 keeps the source building's MDX model and scrubs `Birth` resolved against the **target** unit's `UnitProfile.animProps` (`G_UpdateBuildingUpgradeAnimation` in `games/warcraft-3/game/units/g_upgrade_progress.c`). Town Hall -> Keep plays `Birth Upgrade First`, Keep -> Castle plays `Birth Upgrade Second`, Scout Tower -> Guard/Cannon/Arcane Tower plays `Birth Upgrade First Second third`, Ziggurat -> Spirit/Nerubian Tower plays `Birth Upgrade First`/`Second` (without triggering `UBirth.mdx`), Great Hall -> Stronghold plays `Birth Upgrade First`, and Tree of Life -> Tree of Ages/Eternity plays `stand birth alternate work upgrade first second` (keeping the live tree visible without `NEBirth.mdx`). Cross-model upgrades keep the source model until completion and still resolve `Birth` against the target's `animProps` (empty `uani` scrubs source `Birth`; `upgrade,first` scrubs source `Birth Upgrade First ...`), reverting to source `Stand` on cancel and switching to the target model on completion.
- **Direct construction uses the building's own `animProps`.** Directly constructing an upgraded-tier building (such as a Peasant building a Guard Tower with `Animprops=upgrade,first`) plays `Birth` with that building's own `animProps`.
- **MDX child attachment frame mapping.** `R_W3AttachmentFrame` (`games/warcraft-3/renderer/r_game.c`) resolves the parent's active sequence at the current frame and matches the child attachment's sequence by exact name, then primary animation family (`Birth Alternate` -> `NEBirth.mdx`'s `Birth`; `Stand Work` -> `EntangleWisp.mdx`'s `stand`), mapping non-looping/Birth clips proportionally and wrapping looping clips modulo child span while avoiding cross-sequence `oldframe` interpolation. Previously it looked up only literal `"Birth"`, leaving `TreeofLife.mdx` and `CorruptedTreeofLife.mdx` unmapped against `NEBirth.mdx` (stuck on the static bind-pose beam) and `EntangleWisp.mdx` out of range. Tests: `wc3_building_stage.*` (`t_building_stage_animations.c`) and `renderer_game.attachment_frame_maps_birth_alternate_and_stand_work_into_child_sequences` (`test_renderer_attachment_frame.inc`).

## Upgrade displacement review contracts

`G_TeleportBuildingOccupants` considers only units sharing the building's collision domain; an air unit above an upgraded ground footprint must retain its position. `building_upgrade_growth_displaces_multiple_occupants` checks both sequential ground exits and unchanged flyer coordinates.

Exit search is bounded to 300 candidates. If no exit exists, the helper logs the failure and leaves that occupant in place; upgrade completion is not rolled back or retried. This remains a known limitation, not a guarantee that every crowded/enclosed upgrade clears its occupants.

Point summons use a separate 300-candidate `G_FindUnitUnstuckPosition` search. `S_SummonAt` frees a rejected provisional entity before assigning its owner, activating food, applying timed life, or publishing summon events. `summons_near_building_find_distinct_legal_positions` also checks a fully blocked map returns NULL without increasing live entities or food used. Movement-disabled rows bypass the SetUnitPosition legality test; mobile-summon coverage does not establish ward/factory footprint placement.

## Multi-selected upgrades

Measured in 1.29.2 (input probes with Scout Towers `hwtw` -> Arcane Tower `hatw`, Town Halls `htow` -> Keep `hkee`, a custom `h000` copy of `hwtw` sharing `Upgrade=hatw`, and WAV audio capture; issue #2757):

- **Focused subgroup only.** Clicking an upgrade button or pressing its hotkey upgrades every eligible building matching the focused unit's `class_id` in selection order, up to available gold, lumber, food and `TechMaxAllowed`. Other selected types stay idle even when they share the same `uupt` target (`hwtw` + `h000` with `hwtw` focused upgrades only `hwtw`).
- **Busy peers skipped.** Already-upgrading, constructing, training/researching and unsummoning peers in the focused subgroup are skipped while idle peers upgrade.
- **Silent partial affordability, single error on total failure.** Upgrading 3 of 5 selected towers (210 gold for 70-gold upgrades) or hitting `TechMaxAllowed` starts the affordable prefix and plays neither an error message nor a voice cue for the remainder. With 0 gold (0 started), 1.29.2 displays `"Not enough gold."` and plays the voice cue once.
- **Mixed-state command card and batch Cancel.** When a focused subgroup mixes idle and upgrading or training buildings, the command card keeps upgrade buttons enabled while at least one spendable peer is idle and also exposes Cancel while any peer is upgrading or training. Once all peers in the subgroup are upgrading, only Cancel remains. Pressing Cancel / Escape cancels every upgrading peer in the focused subgroup together.

`G_ExecuteUpgradeCommand` and `G_CancelSelectedBuildingUpgrades` (`games/warcraft-3/game/player/g_upgrade_command.c`) walk `G_GetOrderedSelectedUnits` through quiet helpers (`units/building_upgrade.h`) and refresh the resource bar, command card and portrait once per affected player. `G_GetSelectedCommandButtons` (`games/warcraft-3/game/hud/hud_subgroup_commands.c`) aggregates mixed-state cards for focused upgrade subgroups. Tests: `wc3_multi_building_upgrade.*` (`games/warcraft-3/game/tests/t_multi_building_upgrade.c`).

Remaining visual parity note: in 1.29.2 an upgrading tower's multiselect icon and portrait switch to the target building while upgrading; Open Work Work keeps the source building's icon until completion.
