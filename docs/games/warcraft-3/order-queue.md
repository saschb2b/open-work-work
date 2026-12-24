# Warcraft III Shift Order Queue

## Contract

Player-issued movement/combat orders use a per-unit pending FIFO that is separate from the current behavior and from a producer's training/research queue. The client captures either Shift key when the order is submitted and appends the literal `queue` modifier to the existing text command (`smart`, `smartpoint`, `select`, `point`, or the immediate Stop/Hold `button` command). The game module remains authoritative: it decides whether that modifier is meaningful for the active command, owns the queue, resolves targets, and starts the next order when the current behavior completes.

The current implementation deliberately covers the high-confidence Warsmash-compatible core:

- Shift + right-click point (`Smart`) queues movement for mobile units;
- Shift + right-click on the minimap converts the minimap hit to world XY and submits the same queued `smartpoint` command without moving the camera;
- Shift + right-click entity queues Smart target resolution, including attack, harvest, repair, item pickup, persistent follow for a passive allied unit, and fallback point movement for other accepted targets;
- Shift + left-click on the minimap queues the waiting order's point ([minimap clicks](minimap-clicks.md));
- Shift + Move queues point movement;
- Shift + Attack queues either an entity attack or point attack-move;
- Shift + construction keeps the same placement ghost armed, appends later building sites to the worker FIFO, and shows an owner-only Construction Site Indicator for every accepted queued site;
- an idle/Stop/Hold unit starts the first Shift order immediately instead of leaving it pending;
- a busy unit appends Shift orders in FIFO order;
- a normal Move/Attack/Smart replacement clears pending Shift orders;
- Shift + Stop and Shift + Hold Position append no-target FIFO entries while a unit is busy; unmodified Stop/Hold still replace the current order and clear pending work;
- death clears pending Shift orders;
- stale/recycled entity targets are skipped when their queued turn arrives;
- invalid queued work is skipped and polling continues to the next pending order.

Patrol multi-waypoint semantics, explicit spell queuing, queued-order waypoint models, and Blizzard 1.29 `BlzQueue*OrderById` natives remain separate work; see [Known gaps](#known-gaps).

## Input protocol

The client does not mutate a unit queue directly. When Shift is down, it sends the same command with a trailing modifier:

```text
smart 57 queue
smart 57 1024 768 queue
smartpoint 1024 768 queue
select 57 queue
point 1024 768 queue
button CmdStop queue
button CmdHoldPos queue
```

Entity Smart clicks may also carry the traced world point as `smart <entity> <x> <y>`, for example
`smart 57 1024 768`. If an alive walkable destructable rejects Smart, the game uses that point for
formation-aware ground movement. This lets a unit walk onto the clicked part of a bridge without attacking it.

A live tree is the other fallback (#1973). A selected unit that cannot gather (a Footman, a Hero) has Smart on the
tree refused; a script's `IssueTargetOrder(u, "smart", tree)` returns false for it in 1.29.2 too
(`tools/parity/probes/smart-tree.j`). The right-click then gives that unit a Smart order at the ground under the
cursor. Only an entity-only command uses the trunk's position. `CMD_Smart` calls `G_SmartTreeWalk` per unit so workers in the same
selection still harvest. 1.29.2's Footman holds `smart` for 2.2 s and stops about 96 short of the tree; ours holds
it for 2.1 s and stops at 80
(`tools/parity/probes/input-smart.j` stage 11, `input-probe.py --side native`). No ring flashes on the tree for such
a unit. A ground order gets [green arrows](command-feedback.md#point-confirmation).


The shared bind layer must still dispatch the ordinary mouse-button command while Shift is held. Explicit modified mouse binds take priority (for example `ALT+MOUSE1 +pan`); when no modified mouse bind exists, `SHIFT+MOUSE1`/`SHIFT+MOUSE2` inherit the plain `MOUSE1`/`MOUSE2` bind. This lets `+select`/`+smart` run and inspect the live Shift state without weakening exact modifier semantics for keyboard hotkeys such as control groups. Minimap Smart routing follows the same rule and is documented in [shared input](../../architecture/shared-input.md#minimap-and-context-click-routing).

`select` and `point` are also used to finish command-card targeting. `menu_t.supports_order_queue` gates the modifier on the server, so only an explicitly queue-capable targeting mode treats Shift as order queuing. Move, Attack, Patrol, Repair, and construction placement set that flag. Other target modes ignore `queue`, preserving their existing lifecycle until their reservation/cost semantics are implemented deliberately.

For a successful queue-capable target click, `Get_Commands_f()` is not called while Shift remains part
of that click. This leaves the targeting callback armed so the player can add several targets/points
without reopening the command button. Construction additionally marks `menu_t.order_queue_chained`
after the first successful Shift placement. When the final Shift key is released or focus is lost,
shared client input asks `CL_GameOrderQueueReleaseCommand()` for the active game's release command.
Warcraft III returns `orderqueuerelease`; a hook that returns `NULL` makes the shared client send no
release command. The WC3 server removes the sticky construction ghost only when that
chained state is set. Merely tapping Shift before a successful placement is therefore a no-op. A
successful non-Shift target returns to the normal command card as before.

A small world click now sends either the entity target or the terrain point, not both. This prevents a unit-target completion from immediately being followed by a second point-target completion at the same cursor coordinate.

## Simulation ownership

`ent->orders->queue` owns the pending player orders for that unit. The active order is represented by the existing `currentmove`/behavior state and is not duplicated at the front of the FIFO.

Each pending entry stores:

- the normalized order name (`smart`, `move`, `attack`, `repair`, `build`, `stop`, or `holdposition` in the currently supported path);
- point, entity, or construction target kind;
- the resolved point for a point order;
- entity number plus `spawn_time` for an entity order; queued Build entries reuse this otherwise-unused stable pair to identify their owner-only Construction Site Indicator for teardown;
- the issuing player number for future error-routing work;
- an optional rawcode payload (`order_id`) used by delayed construction;
- the movement group-speed cap for a queued formation Move leg.

Entity pointers are intentionally not stored in the queue. An edict slot can be freed and reused before a delayed command reaches the head of the FIFO. Number + `spawn_time` re-resolution makes that stale command fail closed rather than retargeting the new occupant of the same slot.

The FIFO is currently a bounded inline ring (`MAX_UNIT_ORDER_QUEUE`, 16 pending commands). Warsmash itself uses an unbounded `LinkedList<COrder>`; the Open Work Work cap is an implementation safety bound, not a claimed retail/Warsmash limit. Hitting the cap currently rejects the newest queued command without a dedicated command-error message.

## Submission rules

`G_IssueUnitPointOrder()`, `G_IssueUnitTargetOrder()`, and `G_IssueUnitBuildOrder()` are the target-bearing queue-aware entry points. Stop/Hold command procedures append `UNIT_ORDER_TARGET_NONE` entries when Shift is held and the unit already has active order work. Existing `unit_issueorder()` and `unit_issuetargetorder()` remain compatibility wrappers that submit `queue=false`. `G_IssueBuildOrder()` remains the immediate shared construction API used by AI/JASS-facing callers.

For a supported order:

```text
queue=false
    -> clear pending FIFO
    -> start the replacement order now

queue=true + current active behavior
    -> append to pending FIFO
    -> leave current behavior untouched

queue=true + no active behavior
    -> start the order now
    -> leave pending FIFO unchanged
```

The implementation treats a `umove_t` whose `ability` pointer is non-null as active player-order work. Normal stand/hold states have no ability and therefore accept a first Shift command immediately. The terminal blocked-Move hold pose is explicitly recognized as completed order work; a later Shift command can start from that state instead of becoming stranded behind it. Queued Stop/Hold entries install their idle policy without clearing later FIFO entries; the Stop/Hold idle update then advances that later work, matching their use as ordinary queued no-target commands.

Rally changes remain producer metadata, not unit behavior. Smart/set-rally changes are therefore applied immediately; they are not inserted into the movement/combat FIFO.

The [way back after a fight](guard-position.md) sits below the explicit FIFO. When an idle unit's own fight ends, the next queued player order starts first; only an empty queue lets it walk back to where it stood. That walk is no order and is not inserted into the FIFO, so a Shift order given during it starts at once. Any order takes the place away.

### Queued orders fire their event when they start

An order that starts at once publishes its issued-order events when it is accepted. A Shift-queued point or target
order publishes them when it leaves the FIFO and starts, not at the click
([#1988](https://github.com/saschb2b/open-work-work/issues/1988), `tools/parity/probes/issue-queue.j` with
`issue-queue-driver.py`). In 1.29.2 a Peasant's second Farm, Shift-clicked at 4.2 s while it walked to the first,
fired `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` at 47.01, when the first Farm was done and it set off. A Footman's two
Shift-queued moves fired at 32.64 and 35.85, as each leg began. Until then `GetUnitCurrentOrder` read the running order.
`unit_start_next_queued_order` publishes a point entry's event (the group's point for a group move) and a target
entry's event; `CAbilityBuild` publishes a queued build's (the building rawcode, the snapped point) once
`G_ExecuteBuildOrder` takes it at `A_QUEUE_ORDER_START`. An entry that is dropped before it starts fires nothing.
Measured for point orders (Smart on the ground, build); target orders go through the same FIFO and are not measured
separately. Immediate orders queued with Shift (Stop, Hold Position) still publish at the click and are not measured.
A `stop` given during a [morph](spell-cast-phases.md#orders-given-during-a-morph) waits in the FIFO with its order id
and publishes when it starts (#3293).
See [Issued Target and Point Order Events](issued-target-order-events.md).

## Move and formation behavior

The existing `move_selectlocation()` formation allocator remains authoritative for a command-card or SmartPoint Move click. It resolves the per-unit slot and group speed at issue time.

For a non-queued Move it starts the existing Move behavior immediately. For a queued Move it stores each unit's resolved slot and group-speed cap in that unit's FIFO. When the leg begins later, Open Work Work creates the slot's waypoint and reuses the existing `order_move()` behavior. Either way the group goes by [one route field](formation-movement.md#setting-out).

This preserves two important properties:

1. each selected unit owns an independent queue and may advance to the next leg at a different time;
2. queue support does not duplicate or replace the existing pathing, avoidance, formation-slot, and Move-completion code.

## Attack and Smart behavior

A queued point `attack` starts the existing `order_attackmove()` behavior when dequeued. This also corrects the generic `unit_issueorder(..., "attack", point)` path, which previously routed point Attack through ordinary Move.

A queued entity `attack` re-resolves the target and calls the existing direct Attack behavior.

A queued entity `smart` re-runs the existing Smart decision when the command begins rather than baking a guessed behavior into the queue. Depending on the target and current unit state, that can select:

- inventory item pickup;
- gold or lumber harvesting;
- resource return;
- destructable attack;
- enemy attack;
- Smart repair;
- persistent follow when the target is a live passive allied unit;
- fallback movement to the target's then-current position for other accepted targets.

This revalidation is important because a delayed Smart target can change state before its turn arrives.

## Completion and polling

`unit_stand()` is the common completion edge for many existing unit behaviors. It now clears the transient finished-behavior presentation fields and calls `G_UnitStartNextQueuedOrder()` before installing the ordinary stand/hold default behavior.

The blocked/unreachable Move terminal path (`move_hold`) also polls the FIFO before entering its legacy stationary pose. This avoids losing a queued chain when one Move leg cannot make further progress.

`G_UnitStartNextQueuedOrder()` repeatedly pops FIFO entries until one starts successfully or the FIFO is empty. For an entity target it validates:

```text
target_number < globals.num_edicts
entity is still in use
entity spawn_time still matches
```

Only then does it run the existing order resolver. A stale or no-longer-accepted order is discarded and the next queued order is tried. This mirrors the important Warsmash property that delayed orders are validated when they actually begin rather than assumed valid forever.

**The current order ends there too** ([#683](https://github.com/saschb2b/open-work-work/issues/683)). When neither a
queued order, a Patrol leg nor an ability (Hold Position, Wander) takes the stand over, `unit_install_stand_move`
calls `G_EndCurrentOrder`, and `move_hold` does for a Move stopped short of an unreachable point.
`GetUnitCurrentOrder` then reads 0, as 1.29.2 does for every unit of the route traces once it
stopped and for a builder after Build or Repair. The issued record stays until the next published order, which
clears the mark. Trigger responses read their [own event](trigger-events.md#the-event-queue-grows).

Active in-place upgrades, training and research also report 0 to the script (#2030). The engine retains the
underlying order for simulation. See [scripted upgrade progress](building-construction/structure-upgrades.md#scripted-progress-and-the-completion-cue).

**Death ends the current order** ([#1989](https://github.com/saschb2b/open-work-work/issues/1989),
`tools/parity/probes/dead-order.j`). In 1.29.2, `GetUnitCurrentOrder` read 0 on a unit killed while it moved, built,
patrolled or attacked: right after `KillUnit`, inside the death event and 1.5 s later. `unit_die` calls
`G_EndCurrentOrder` once the health is 0, before the death events, and `G_EndCurrentOrder` sends a dead unit's cut-off
Move to no AI homing (`G_BotMoveEnded`). Before, a dead Peasant read its build order's rawcode. A Hero that will
reincarnate goes the same way; retail's answer for it is not measured.

**Stop and Hold Position end once their event has run** ([#1624](https://github.com/saschb2b/open-work-work/issues/1624),
`tools/parity/probes/hold-stop-order.j`). In 1.29.2, `GetUnitCurrentOrder` read 851972 or 851993 inside the order's
own issued-order trigger and 0 as soon as `IssueImmediateOrder` returned: for an idle Footman put on hold, and for
walking ones stopped or put on hold, which stood. The held units went on reading 0 while they held. The event drain
(`events_drain` in `g_events.c`) calls `G_IssuedOrderEventRan` after the unit-scoped `EVENT_UNIT_ISSUED_ORDER`, the
second of the order's two events, and that ends the order. A script's order drains its events inside the native
(`api_order_result`), and a player's order drains them in the same frame. The hold itself is
`orders->holding_position`, which stays set. Before, a unit read 851993 for as long as it held, and 851972 until its
next stand, about 1.75 s. Not measured: the order a holding unit reads while it attacks an enemy in range, and the
order of an idle unit that auto-acquires a target (Open Work Work: 0 for both). Test: `t_hold_stop_order.c`. The issued record and the mark ride the save
(version 233, [#1567](https://github.com/saschb2b/open-work-work/issues/1567)): 1.29.2's Footmen under a move and a
patrol read 851986 and 851991 before `SaveGame` and after `LoadGame`, and walked on; hold position and stop read 0
both times (`build/probe/savebuild.py`, run saveord2). Before, a loaded game read 0 for every unit. Test:
`t_current_order_save.c`.

**A paused unit reads 851973** ([#1454](https://github.com/saschb2b/open-work-work/issues/1454),
`tools/parity/probes/pause-current-order.j`). In 1.29.2, `GetUnitCurrentOrder` read 851973 for an idle Footman and
for a moving one from the `PauseUnit(u, true)` call on, and still in the call that unpaused them. At the next
0.05 s tick it read 0 and the move (851986) again: the move went on. The `GetUnitCurrentOrder` native returns
`ORDER_ID_PAUSED` while `UNIT_FLAG_SCRIPT_PAUSED` is set and in the frame `unitState_t.unpaused` names. The game's own
reads (`G_GetCurrentOrderId`) see the real order. A stunned unit reads 851973 too (`tools/parity/probes/held-orders.j`).
Not measured: what one paused by an ability rather than `PauseUnit` reads. Test: `wc3_pause_current_order.*`.

**A point patrol reads 851991** ([#1553](https://github.com/saschb2b/open-work-work/issues/1553),
`tools/parity/probes/patrol-order-id.j`, `patrol-unit-walk.j`). In 1.29.2, sampled every 10 ms for 6 s:

| Order | Returns | Issued event | `GetUnitCurrentOrder` |
| --- | --- | --- | --- |
| `IssuePointOrder(u, "patrol", ...)`, `GroupPointOrder` "patrol" | true | point, 851990 | 851991 from the call on |
| `IssueTargetOrder(u, "patrol", own Footman)` | true | target, 851990 | 851990 |
| `IssuePointOrderById(u, 851991, ...)` | false | point, 851991 | 0, no order (an idle Footman) |

851991 has no name in the order table. The native returns it through `G_ScriptCurrentOrderId` (`m_unit.c`), which
maps a current `patrol` with a point to `ORDER_ID_PATROLLING`. The game's own reads keep 851990, since they compare
with `G_OrderId("patrol")`. `G_IssuePointOrderById` publishes 851991's two point events and returns false. A patrol
at a unit is a follow of it, as `move` on a unit is (`unit_issuetargetorder_now`). At a paused Footman 400 away, both
walked 40 and stood 359 from it. At a walking one, both trailed it and stood about 400 from it once it stopped. A
patrol at an enemy or at a structure is a point patrol, from a script
([targets](script-orders-at-targets.md)) and by a player's click
([issued orders](issued-target-order-events.md#the-move-and-patrol-buttons-on-a-unit)). Test:
`wc3_patrol_order_id.*`.

### Where a follow stops

`tools/parity/probes/follow-stop.j`, `follow-stop-2.j` (#1571) and `follow-near.j` (#1595) gave a unit
`IssueTargetOrder(u, "move", mate)` at a paused own mate due south. `follow-near.j` ran three times, with MiscData
`FollowRange` 300 (both MPQs' `Units\MiscData.txt`) and with 200 and 450 imported as `war3mapMisc.txt`
(`tools/oww.py parity --import`). Distances are centre to centre, where 1.29.2 stood:

| Follower at a Footman, start | FollowRange 300 | 200 | 450 |
|---|---|---|---|
| Footman, 700 | 360 | 255 | 506 |
| Footman, 320 | 190 | 255 | 190 |
| Footman, 200 | 128 | 128 | 128 |
| Peasant, 320 / 200 | 183 / 121 | 246 / 121 | 183 / 121 |
| Knight, 320 / 200 | 184 / 127 | 257 / 127 | 184 / 127 |

A follow stops by the gap between the two collision edges, centre distance less both units' UnitBalance collision
(a Footman 31, a Knight 32, a Peasant 16). Begun with a gap wider than FollowRange, it stops once the gap is
FollowRange: 300 + 62 = 362 for two Footmen, 200 + 62 = 262, 450 + 62 = 512, a Peasant 347 (1.29.2 356 to 362, 255,
506, 343). Begun with a gap within FollowRange, it walks in to half that gap, whatever FollowRange, speed, `smart`
or a mate that is not paused: from 320 a Footman's gap is 258 and it stops at 129 + 62 = 191 (1.29.2 190); under
FollowRange 200 the gap 258 is wider and the far rule stops it at 262. `order_follow_resume` keeps the stop gap in
`unitOrders_t.follow_gap` (saved, version 241) from the gap as the follow begins or resumes after a fight, and
`G_FollowStopRange` (`skills/s_move.c`) adds both collisions to it. `ai_follow_walk` lands the step that would cross
the line on it, as 1.29.2's 0.03 s updates stop within one update. Before, a follow begun beyond FollowRange + 64
stopped at 364 (`FOLLOW_STOP_SLACK`) and one begun closer at FollowRange: 293 from 320, standing from 200.

`follow-stop.j` f450 cannot reach its mate at all ([#1620](https://github.com/saschb2b/open-work-work/issues/1620)):
the radius-31 placement grid (the same in 1.29.2 and the engine) shuts the
follower's pocket and its corridor (x 1888 to 1904, a dead end at y -1632) off from the mate's ground (from y -1680).
1.29.2's follower walked east to (1892, -1231) in 0.4 s, down the corridor, and stood 358 off at (1899, -1344) at
0.9 s, its order still `move`. The engine's walks the same way to 362 at (1894, -1337) at 0.95 s: the partial local
route and then the closest-reachable approach (`flow_fallback_approach`) lead it, and the follow line stops it.
Before, it stood at 481: `ai_follow_walk` called `move_reset_progress` on every tick its unit played stand, which
since 7b47f3303 (the walk no longer set its animation there) is every tick it waits for a route. Each reset dropped
the route and the approach of the tick before. A follow walk now restarts only without a movement record, as after
it stood on its line.

A follow of a building is over on arrival: in 1.29.2 (`tools/parity/probes/follow-building.j`, #3004) the order of a
Footman given `move` or `smart` at an own Farm, an own Barracks, an enemy Farm and a Goblin Merchant read 0 as soon as
it stood, while one given `move` at a Footman kept it. `ai_follow_walk` now ends it there (`wc3_rally`, `wc3_unit`,
`wc3_player_move_orders.a_move_at_a_building_*`).

It walks straight at the building and stops (`follow-building-stop.j`, #3009) where the two collision circles touch,
the building's being its authored UnitBalance collision, or beside its blocked footprint where that keeps the unit
farther off: in the pathing cell from which its square of cells lies against the footprint, as a melee attack and a
sale reach it. MiscData `StructureFollowRange` changes nothing: 100 and an imported 200 gave the same 25 rows. Ours
stopped that far from the footprint and walked round to another side of a large one.

| Unit, building (collisions) | From the west | 1.29.2 | Ours before | Ours |
|---|---|---|---|---|
| Footman, Farm (31 + 72 = 103) | circles | 98 to 102 | 158 to 172 | 95 to 103 |
| Footman, Barracks (31 + 144 = 175) | circles | 172 | 233 to 241 | 168 to 173 |
| Footman, Goblin Merchant (31 + 50 = 81) | footprint (128) | 156 | 241 | 152 |
| Footman, Town Hall (31 + 176 = 207) | footprint (192) | 220 | 333 | 219 |
| Knight, Barracks (32 + 144 = 176) | footprint, 3x3 cells | 192 | 274 | 187 |
| Peasant, Farm (16 + 72 = 88) | footprint (64) | 94 | 161 | 93 |
| Gryphon Rider, Farm (8 + 72 = 80) | footprint, though it flies | 93 | 152 | 88 |

Both stop on a movement update, up to 8 units past the line for a Footman. At a corner 1.29.2 goes on to the middle of
the last cell (211 from a Barracks on the diagonal), ours stops in that cell (219). 1.29.2 also aims 16 east and north
of the centre, the middle of a pathing cell, which ours does not. Of twelve Footmen given `move` at one Farm,
those without room beside it end their order standing behind the others, within 5 to 8 s in both
(`follow-building-crowd.j`). `GroupTargetOrder(g, "smart", building)` moves nobody
([what a script may order a unit at](script-orders-at-targets.md)). `follow_building` (`skills/s_move.c`) shares the
walk of a sale (`S_MoveToPawnRange`, #2259). Test: `wc3_follow_building.*`.

An enemy follows the same distance rule (#1626). In two 1.29.2 runs of `follow-enemy.j`, an armed Footman
given Move and one without Aatk given Smart both stopped 163 from a Footman initially 268 away, 358 on
the long approaches (673 and 700), and 357 after the near target walked away. The engine stops at 165,
362 and 362. The 129 in `disarm-orders.j` came after an earlier Attack Move, not a separate enemy range.
Smart still attacks when armed. Move accepts the enemy and skips it during automatic acquisition so the
order stays 851986. The first steps still differ in timing.

Tests: `wc3_follow_stop.*`, `wc3_follow_unreachable.*`, `wc3_follow_enemy.*`.

### How a follow trails a unit that moves

`tools/parity/probes/follow-trail.j` and `follow-restart.j` (#1571) let a Footman follow a Footman 450 south, then
walked the mate off, or put it a few units further with `SetUnitY` so the distance was exact (a walk ends short,
[#1601](https://github.com/saschb2b/open-work-work/issues/1601)). 1.29.2's follower does not watch its unit; it looks:

- Every 0.5 s from its own order: an order given 0.12 s later walked again 0.12 s later.
- A look takes the unit's place only if it stands in another 64 by 64 square of the world than at the last look.
  Mates put 4 to 64 off across a multiple of 64 brought the follower back to its line; mates put 16 to 56 off inside
  their square never did (9 of 9 cases, FollowRange 300 and 200).
- It walks to FollowRange short of that place, edge to edge, and stops there however far the unit has gone on: a
  mate walking off at 270 was trailed at 499 (362 + 0.5 s at 270); once it stopped, the follower stood 434 to 474
  off until its next look. If that last look caught the mate still walking inside its final square, it stood short
  for good: `patrol-unit-walk.j`'s follower stood 385 off a mate walked 1200 east.
- A settled follower restarts at FollowRange. Under FollowRange 450 a follow begun from 450 (stopped at 256)
  stayed when its mate left a gap of 210 to 294, inside FollowRange.

`order_follow_resume` keeps the place in `unitOrders_t.follow_goal` and the order's time in `follow_since` (saved,
version 243). `ai_follow_walk` looks every `FOLLOW_LOOK_MSEC` from `follow_since`. The direct heading, detour
around idle units and stopping distance use that same place. Terrain routing still uses the unit's shared
field when the direct path is blocked. Check the previous stopping distance before replacing the goal.
The movement record alone cannot tell whether the follower has settled.

Measured in 1.29.2 with `python3 tools/oww.py parity tools/parity/probes/follow-cross.j --record` (#1635).
In f0 the mate walked 124 east by 0.48 s while the follower went 124 south and zero east. It turned east
after the first look. In f2 the follower started 200 away and had already stopped by 0.32 s. To catch a
look during the walk, f1 and f3 start 320 apart with the follower slowed to 150. The mate leaves at 0.2 s.
The follower keeps its initial half gap through the walk. In f3 it walked 211 south after seeing its mate
398 south, then stayed there as the mate stopped at 409. In f1 it walked 899 after a much longer chase
(mate at 1105). Switching to FollowRange at the first look stopped both at 75. Tests cover the crossing
and short walk in `wc3_follow_cross.*`, and the settled case in `wc3_follow_trail.*`.

| | 1.29.2 | Before | Engine |
|---|---|---|---|
| `patrol-unit-walk.j`, a mate walking 1200 east: trail at most, stands | 636, 385 | 532, 362 | 640, 389 |
| `follow-restart.j`, mate put 16 inside its square (a40d16) | stands 377 | walks to 362 | stands 378 |
| `follow-trail.j` w270, the mate walking 800 south: trail | 499 | 362 | 497 |

The mate's [point arrival](move-end-point.md) matters to that final square. Before #1601 the mate walked
the whole 800 or 200, so w270, p270 and t124 ended 379, 364 and 373 apart (1.29.2 measured 361, 347, 361).
Test: `wc3_follow_trail.*`.

## Replacement, Stop, Hold, and death

A normal queue-aware Move/Attack/Smart order clears the pending FIFO before starting. This gives the expected replacement behavior:

```text
current A
pending B, C
normal X

=> X becomes current; B and C are discarded
```

Unmodified Stop still clears the FIFO before standing, and unmodified Hold Position clears the FIFO before installing the existing holding-position state. Their queued forms use the same state transitions without clearing later entries. `UNIT_ORDER_TARGET_NONE` replay handles those delayed Stop/Hold commands, and ordinary Stop/Hold idle updates can advance any command intentionally queued after them. `unit_die()` clears the FIFO before entering the death lifecycle.

Open Work Work does not yet have Warsmash's per-ability `onCancelFromQueue()` reservation callback. Queued construction does not reserve gold/lumber at insertion time: the placement is validated when clicked, and `G_ExecuteBuildOrder()` revalidates command state and placement when that queued build actually begins. Spell queueing remains disabled because mana/cooldown/cast reservations need an explicit policy first.

## Refused script orders

In 1.29.2, a refused JASS order gives the script its return value with no command error text or voice (#2029).
The game suppresses command errors during the native's order dispatch and leaves the scope before running the
issued-order events. A command given by a click or hotkey still uses the normal error layer and sound.

The `input-hud.j` s5-to-s1 transition exposed the difference. Stage 5 tries Footman, Rifleman, and Knight at the
Barracks. Knight's first missing requirement is Lumber Mill. The Town Hall in stage 1 only inherits the visible
error from stage 5.

An accepted item pickup can become impossible if the unit's inventory fills during the walk. Its move retains
whether it came from JASS so this later refusal behaves the same after a save and reload. A newly accepted pickup
records its own origin, including when a player replaces a script's pickup.

## Save/load

The queue is inline numeric data inside `edict_t`; it contains no process pointers, so it persists with the existing raw-edict save record without adding an `F_EDICT` field. Entity targets remain number + `spawn_time` and are re-resolved only at execution.

The FIFO is persisted in the unit-owned `orders` pool, outside the base edict. The current outer `W3SV` format is version 104; its evolution and compatibility policy are tracked in [Save/Load](save-load.md). The transient menu flags are still process-local: `WriteClient()` and `ReadClient()` explicitly clear `supports_order_queue`, `order_queued`, and `order_queue_chained` because targeting callbacks/menu modes are rebuilt rather than persisted.

The existing save/load limitation still applies: arbitrary active `umove_t` behavior identity is not semantically restored. Pending queue records are persisted, but exact mid-order resume requires the separate active-behavior save work described in [Save/Load](save-load.md).

## Known gaps

The following are intentionally not guessed in this patch:

- **Queued waypoint models.** Warsmash derives waypoint indicators from the current queued order plus pending orders. Open Work Work has no server-to-client order-queue presentation channel yet.
- **Patrol Shift extension.** A Patrol given behind Shift waits for the order running, as in 1.29.2
  (`input-order-targets.txt` stage 31, #3004), but a Patrol running owns two waypoints and cycles forever. Warsmash can append patrol points to an active patrol behavior; implementing that requires changing the patrol state representation rather than pretending it is a normal Move FIFO.
- **Explicit spell queuing.** Spell mana/cooldown/target validation and cast lifecycle must define when cost/reservations happen before queueing is enabled.
- **General queued construction reservations.** Shift placement is implemented, but queued sites are paid at the click, as in 1.29.2 ([paying for a building](building-construction/build-cost-at-order.md)), but do not reserve pathing footprints before their turn; they are revalidated when execution begins.
- **Generic cancellation callbacks.** Warsmash abilities have `onCancelFromQueue()`; Open Work Work's supported queued families currently need no reservation cleanup.
- **Uninterruptible replacement policy.** Warsmash can replace pending future work while letting an uninterruptible current behavior finish. Open Work Work does not yet expose a general `interruptable()` behavior contract.
- **`BlzQueue*OrderById` natives.** The 1.29 native declarations exist in Warcraft data, but Open Work Work's current order-ID mapping is not yet a safe basis for implementing them here.
- **Queue-full feedback and exact queue length parity.** The current 16-entry safety cap has no dedicated Warcraft command error and is not claimed as a retail limit.
- **Shift-click selection toggle.** This remains a selection-system gap and is separate from Shift order queuing.

## Verification

The unit suite contains coverage for:

- first Shift Move starting immediately while idle;
- FIFO progression across later Shift Move legs;
- a non-Shift replacement clearing pending work;
- stale entity-target rejection followed by the next valid order;
- queued Stop/Hold no-target replay, later FIFO preservation, and unmodified Stop/Hold replacement semantics;
- point `attack` selecting attack-move rather than ordinary Move;
- construction placement staying armed across successful Shift clicks;
- construction queue entries retaining the building rawcode and point;
- the real movement scheduler starting a queued build when its active Move completes, then discarding a
  queued build and indicator when the worker no longer has the required resources;
- queued Build payload and site-indicator identity surviving a save/load round trip;
- final Shift release removing only the placement overlay after a successful chain;
- Shift release before any successful placement leaving the overlay active;
- invalid placement, selection replacement, selected-worker death, right-click cancellation, explicit cancel, and command-card rebuild cursor lifecycles.

After building locally, useful targeted checks are:

```bash
make test-wc3-engine WC3_PATTERN='wc3_unit.*'
make test-wc3-engine WC3_PATTERN='wc3_building.scheduler_*'
make test-wc3-engine WC3_PATTERN='wc3_building.queued_build_payload_and_indicator_survive_save_load'
make test-wc3-engine WC3_PATTERN='client_input.*'
```

Runtime checks should additionally cover:

1. select one unit, Shift-right-click three terrain points, and confirm they are visited in order;
2. issue a normal Move halfway through and confirm the remaining chain is discarded;
3. Shift-right-click an enemy after two Move points and confirm attack begins only after both legs;
4. queue an enemy that dies before its turn, followed by another Move, and confirm the unit continues to the Move;
5. select several units and confirm each advances independently through the same issued chain;
6. click Move or Attack once, hold Shift, and click several valid targets/points without reopening the command button;
7. with queued work present, press unmodified Stop or Hold Position and confirm the old queue is discarded; separately Shift-queue Stop/Hold behind a Move and confirm each begins only after the preceding order;
8. hold Shift while placing several buildings, confirm the same movable ghost remains active and every accepted queued site receives a translucent placeholder, then release the final Shift key and confirm only the movable ghost is removed while accepted-site placeholders and construction orders remain queued;
9. replace or clear the worker queue and confirm all delayed construction placeholders disappear; let a queued Build begin normally and confirm its delayed placeholder is replaced by the ordinary active-build indicator rather than duplicated.

## See also

- [Building Construction](building-construction.md) — construction placement validation, cursor ownership, arrival-time revalidation, and race-specific construction lifecycles.
- [Issued Target and Point Order Events](issued-target-order-events.md) — submission-time trigger publication for immediate and queued orders.

## Harvest handoffs (PF-HARVEST-09B)

A queued player command outranks automatic gold/lumber return at a legal
resource phase boundary. Ordinary hidden Gold Mine extraction completes before
its deferred commands activate; full-load lumber cooldown, post-deposit, and
carried-gold mine arrival use the same FIFO check. A stale queued entity
incarnation is skipped rather than retargeting a replacement object. Internal
automatic return/resume never inserts a new player FIFO entry.
