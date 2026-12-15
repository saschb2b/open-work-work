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
