# Placement cancellation and Shift chaining

Part of [Building construction](../building-construction.md).

Build placement is a server-owned UI mode. `G_ClearBuildPlacementMode()` owns cursor teardown: it clears the player's pending `build_project`, sends an empty `svc_cursor` so the client removes the ghost model, and clears the placement callback/Shift-targeting state. `G_CancelBuildPlacement()` wraps that teardown and restores the normal command card. The command-card `CmdCancel`, the gameplay `cancel` command, both `smart`/`smartpoint` right-click paths, ordinary selection replacement, and command-card rebuilds all use this lifecycle. A right-click while the build ghost is active is therefore consumed as cancellation and must not issue an order to the selected worker.

A successful ordinary click starts a Build order and consumes placement mode immediately. The focused
worker supplies the menu and paying player. `build_selected_worker` chooses among controllable workers
of that owner in the selected subgroup who can build the requested type. It compares current and queued
work, breaking ties by distance to the snapped site. An ordinary click prefers interrupting a walk to
replacing a build. A Shift click starts a free worker immediately and uses the per-worker queue once
everyone is busy. Script orders still name their builder directly.

Measured on Lost Temple in TFT 1.29.2 with three Peasants selected in order at x = 1480, 1280, 1080 and
y = −7198. Placing Farms at (832, −6784), (768, −6400) and (1024, −6336) sent workers 3, 2 and 1
respectively, both with Shift held and with three separate Build commands. The first worker sent was
also nearest the second site. `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` identifies the actual worker.

Each delayed `UNIT_ORDER_TARGET_BUILD` stores the building rawcode, snapped point and owner-only
Construction Site Indicator. The active and queued indicators use frozen Stand, alpha 128 and zero
collision. `G_CreateBuildPreview` sets both simulation facing and displayed angle to the cursor heading
at spawn. Setting facing alone let orientation smoothing turn a stationary indicator from zero.

The placement callback and movable ghost remain armed for the same building type after each successful Shift click. The client sends `orderqueuerelease` when the final Shift key is released; the server only consumes that notification after at least one successful Shift placement, so pressing and releasing Shift before placing anything does not dismiss the overlay. Shift release removes only the movable placement UI state: the active accepted-site indicator and every delayed queued-site indicator remain until their corresponding worker orders start, fail, or are cancelled.

Invalid placement leaves the overlay open without queuing an order or creating an indicator.
Building on an eligible mine follows the same Shift path. A delayed site is revalidated at the head
of the worker's queue. The queued indicator is replaced by the active one in the same step on success
or removed on failure. The [issued-point event](placement.md) fires once when that order starts.

Clearing/replacing the unit order queue removes every delayed Build indicator owned by those queue entries. Leaving the worker's active pre-spawn Build move (Stop, Move, or another replacement order) also clears the worker-owned active `build_project` indicator. Direct unit removal tears down both classes of placeholder. No structure exists yet. The active order took the building's cost when it was given and gets all of it back here, not a construction refund ([paying for a building](build-cost-at-order.md)). Delayed queue entries were paid at their click and give that back too.

## Measured in 1.29.2

Measured in Warcraft III 1.29.2 on `(4)LostTemple.w3m` at 1024×768 fullscreen with XTest Shift-clicks (`#2768`):
each worker started right beside site 1, reached site 1 and fired `EVENT_PLAYER_UNIT_CONSTRUCT_START` while `Shift_L`
remained held, and received a second Shift-click ~3.4 s later.

| Builder and structure | Worker selected after start | Shift placement after start | Second Shift-click outcome |
|---|---|---|---|
| 1 Human Peasant (`hpea`) → Farm (`hhou`) | Yes | Active | Queued Farm 2 immediately (`-80g/-20l`) |
| 1 Orc Peon (`opeo`) → Burrow (`otrb`) | Yes (`Invulnerable`, normal command card on Shift release) | Active | Queued Burrow 2 while inside (`-160g/-40l`); started Burrow 2 on Burrow 1 finish without auto-harvest |
| 2 Orc Peons (`opeo`) → Burrow (`otrb`) | Both selected | Active | Idle Peon 2 immediately started Burrow 2 |
| 1 Night Elf Wisp (`ewsp`) → Moon Well (`emow`, non-Ancient) | Yes (`Invulnerable`) | Active | Queued Moon Well 2 while inside (`-180g/-40l`) |
| 2 Night Elf Wisps (`ewsp`) → Moon Well (`emow`) | Both selected | Active | Idle Wisp 2 immediately started Moon Well 2 |
| 1 or 2 Night Elf Wisps (`ewsp`) → Ancient of War (`eaom`, consuming Ancient) | Entering Wisp deselected (`0` / `1` remaining) | Exited | Second click ignored; no gold deducted |
| 1 Undead Acolyte (`uaco`) → Ziggurat (`uzig`) | Yes | Active | Acolyte started Ziggurat 2 (`-150g/-50l`) |

### Implementation contract

- `G_UnitIsBuildingInside()` (`units/construction_finish.c`) identifies workers hidden inside non-consuming
  construction (Orc, non-Ancient Night Elf, Naga) without pre-existing script hiding.
- `G_UnitStaysSelected()` (`player/selectable.c`) and `G_IsEntitySelected()` (`player/g_commands.c`) keep those workers
  selected so `G_UpdateClientSelections()` does not deselect them and tear down placement mode, while consuming
  Ancients still deselect their Wisp and exit placement mode. What else stays selected inside:
  [Unit Selection And Control](../selection-and-control.md#inside-a-mine-or-a-transport).
- `G_UnitHasActiveOrder()` (`units/m_unit.c`), `build_selected_worker()` and `G_IssueUnitBuildOrder()`
  (`skills/s_build.c`) treat inside-construction workers as actively busy so Shift-queued orders enqueue onto their
  order FIFO and unqueued orders cannot yank them out.
- `G_ResumeConstructionWorker()` and `G_ReleaseConstructionWorker()` drain queued orders before Orc auto-harvest,
  and Undead summon-release only calls `worker->stand()` if the Acolyte is still working on that structure.
- `G_RefreshCommandCardPreservingMode()` (`hud/command_card_refresh.c`) defers unrelated upgrade, training,
  research and Hero-revival command-card refreshes via `commands_dirty` while build placement, target mode or a
  submenu owns `client->menu`.
- Covered by `games/warcraft-3/game/tests/t_shift_build_placement.c` (`wc3_shift_build.*`).
