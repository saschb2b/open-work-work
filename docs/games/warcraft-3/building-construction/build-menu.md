# Build Menu, Training And Technology Availability

Part of [Building construction](../building-construction.md).

## Contract

Construction is server-authoritative. `UnitProfile.Builds` remains the source of which structures a worker can offer; a client cannot select an arbitrary unit rawcode and bypass that list. Training follows the same authority rule through `UnitProfile.Trains`. In-place structure tier upgrades follow it through `UnitProfile.Upgrade` (`uupt`): the command card and the eventual `upgrade <rawcode>` request both re-evaluate the authored target list, per-player technology maximum, normal requirements, and owner resources before the upgrade can begin. `games/warcraft-3/game/units/g_building.c` owns the shared technology/requirement checks as well as building resource availability, structure-upgrade lifecycle, and placement validation.

The build menu (`G_BuildMenuButtons` in `skills/s_build.c`, written by `ui_builds`) places each button at its structure's `Buttonpos` from the unit profile (a map's `ubpx`/`ubpy` included). Buttons that share a cell are spread as on every card ([command card layout](../command-card-layout.md), `G_ResolveCommandButtonCollisions` in `hud/hud_unit.c`): the first in the Builds list keeps its cell, each later one takes the first free cell after its own, then the nearest one before it, and the Cancel button's cell is never given away. Custom maps rely on it: Wintermaul's Fire Minion builds four towers on the Orc Watch Tower's cell (`wc3_custom_maps.build_menu_moves_towers_that_share_a_button_place`).

Command-card activation is independent of JASS `EnableUserUI`. `button CmdBuild`, `button <unit rawcode>`, and other gameplay button commands must continue through `CMD_Button()` when `EnableUserUI(false)` is recorded; that native suppresses presentation affordances, not gameplay command authorization. A rebase briefly special-cased `client->no_ui` inside `CMD_Button()`, which made the button animate client-side while silently discarding both the Peasant Build submenu and Town Hall training requests.

Build-menu state and command-bar transport also have separate lifecycles. `AbilityBuild_Command()` installs its `cmdbutton`/`refresh` callbacks even for a reserved player slot that has not completed `ClientBegin`, but only serializes `LAYER_COMMANDBAR` when `client->connected` is true. This keeps in-engine command tests and pre-connect state changes from touching the server message buffer while preserving the menu state that a connected client will render.

The runtime developer override is:

```sh
+set wc3_build_all 1
```

It makes every structure, trained unit, or in-place structure upgrade already present in the selected producer's final `Builds` / `Trains` / `Upgrade` list available regardless of technology maximums or `Requires`. Structure construction also keeps the existing debug behavior of bypassing gold, lumber, and food charges. Training and structure upgrading bypass technology/requirement gates but still perform their normal resource/food availability checks and payment/reservation. It does **not** invent commands outside those authored lists, bypass building classification, or relax map bounds, terrain/static pathing, live-unit occupancy, or build-on-target rules. This keeps the cheat useful for tech-tree testing without allowing invalid production commands or world placement.

Food-only capacity checks have their own runtime override: `+set wc3_food_limits 0`. Unlike `wc3_build_all`, it leaves producer/tech/resource behavior intact and only removes the requirement for sufficient Food Cap/Farms; Food Used remains accounted for upkeep and HUD state.

## Build-menu data flow

```text
UnitProfile.Builds
    -> G_GetBuildCommandState
       -> SetPlayerTechMaxAllowed state
       -> Requires / Requiresamount
       -> current gold/lumber/food
    -> ui_builds
       -> hidden at tech maximum
       -> disabled with reason when requirements/resources fail
       -> available otherwise
```

`SetPlayerTechMaxAllowed`, `GetPlayerTechMaxAllowed`, `AddPlayerTechResearched`, `SetPlayerTechResearched`, `GetPlayerTechResearched`, and `GetPlayerTechCount` now have game-state backing rather than no-op JASS stubs. W3I technology-availability entries initialize a player's matching technology maximum to zero before map script execution; map JASS can subsequently change that state.

`G_GetPlayerTechCountValue()` counts researched levels plus live owned entities of the requested rawcode. In-progress structures therefore count against a maximum as soon as they exist.

`SetPlayerTechMaxAllowed` accepts `-1` to restore the unlimited default. `GetPlayerTechMaxAllowed` reads that
default as `INT32_MAX`. Non-negative limits read back exactly. Starting a queued unit spawns its hidden entity
immediately, so it also counts against the maximum before training completes. The queued entity carries
`edict.training` until `ShowTrainedUnit()` succeeds. Requirement counts exclude structures with non-null
`construction` and units with non-null `training` so in-progress production cannot satisfy a prerequisite early.
Training queues are linked through each queued entity's `edict.build` pointer. Completion preserves the next queue pointer before calling `ShowTrainedUnit()`, because the reveal path calls `unit_stand()` and standing clears the completed unit's `build` field. The producer then advances to the saved next entry, so completing the head cannot discard later paid queue entries.

Training command flow is:

```text
UnitProfile.Trains
    -> G_GetTrainCommandState
       -> SetPlayerTechMaxAllowed state
       -> Requires / Requiresamount
       -> current gold/lumber/food
    -> G_GetCommandButtons
       -> hidden at tech maximum
       -> disabled with requirement/resource text when unavailable
       -> available otherwise
    -> SP_TrainUnit
       -> reject a full production queue before charging or spawning
       -> re-check the same state before gold/lumber payment and spawn
       -> hidden queue edict
       -> active head reserves Food Used
       -> no supply: progress waits and retries
       -> completion keeps the reservation on the visible unit
```

The production queue holds seven entries per producer, including the active head and six waiting entries. `SP_TrainUnit()` checks the authoritative queue before payment. HUD and queue-count reads already stop at seven, so counting only displayed entries can miss an overflow.

In stage 3 of `tools/parity/probes/input-queue.j`, retail 1.29.2 accepts seven of eleven Footman orders and gold stops at 2,055 from an initial 3,000. The `wc3_train_queue_capacity.*` engine test checks the command path, all spawned Footmen, the gold and lumber balances, and the head's food reservation. Cancelling a waiting Footman frees a slot for the next order.

Only the queue head owns a food reservation; later linked queue entries remain unreserved until they advance. See [Warcraft III Food, Supply, And Upkeep](../food-and-upkeep.md) for the food ownership and upkeep lifecycle.
Queue insertion reserves food immediately when the new item is the head. A later head that cannot reserve food remains paid and queued, reports the shortage once, and retries without progress. Queue icons issue `canceltrain <slot>`; cancellation refunds `Misc.TrainRefundRate` of a unit's gold/lumber (`ResearchRefundRate` of a research's) and releases only a reservation actually owned by that hidden queue edict. See [Cancel refund rates](cancel-refund-rates.md).

### Multi-selected production buildings (Measured in 1.29.2)

Measured in Warcraft III 1.29.2 (`#2758`) with three selected `hbar` Barracks and fullscreen 1024×768 XTest command-card clicks:

- **Training queues one unit at every selected building in the focused subgroup, shortest queue first.** With queues `(2, 1, 0)`, a single Train Footman click dispatched to the buildings in order `hb[2]` (0), `hb[1]` (1), `hb[0]` (2), spending `3 × 135` gold. With partial gold (`200`) and queues `(1, 0, 0)`, `hb[1]` (shortest queue, earliest in selection order) trained while `hb[2]` and `hb[0]` could not afford it.
- **Research queues once at the single shortest-queue building.** Clicking Defend (`Rhde`) with three Barracks at unequal queues started research only at the shortest-queue Barracks.

`skills/train_group.c` (`G_TrainSelectedGroup`, `G_ResearchSelectedGroup`) implements this shortest-queue-first dispatch across the focused subgroup, suppressing partial-failure error spam once any building queues and reporting once when none succeeds. Covered by `games/warcraft-3/game/tests/t_multi_shop_commands.c`.
