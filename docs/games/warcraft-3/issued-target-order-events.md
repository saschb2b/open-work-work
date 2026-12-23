# Warcraft III Issued Target and Point Order Events

## Contract

Warcraft trigger events describe an order when it **starts**: at once for an ordinary order, and when it reaches the front of the unit's queue for a Shift-queued one ([#1988](order-queue.md#queued-orders-fire-their-event-when-they-start)). Open Work Work publishes the matching player-unit and unit event families from the authoritative order submission path:

| Order shape | Player-unit event | Unit event | Event context |
|---|---|---|---|
| immediate/no target | `EVENT_PLAYER_UNIT_ISSUED_ORDER` (38) | `EVENT_UNIT_ISSUED_ORDER` | `GetOrderedUnit()`, `GetIssuedOrderId()` |
| point | `EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER` (39) | `EVENT_UNIT_ISSUED_POINT_ORDER` | plus `GetOrderPointX/Y/Loc()` |
| widget/unit target | `EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER` (40) | `EVENT_UNIT_ISSUED_TARGET_ORDER` | plus `GetOrderTarget*()` |

Immediate, target, and point orders publish when they start. Named orders carry their retail numeric id from the complete order table (`g_orders.c`); production orders carry the produced type's rawcode instead: the building for a build placement, and the trained unit, the type upgraded into or the researched upgrade for an order issued through `IssueImmediateOrder(ById)`. See [Order Strings](https://github.com/saschb2b/open-work-work/blob/main/games/warcraft-3/jass-native-coverage.md#order-strings).

## Point orders

`G_IssueUnitPointOrder()` publishes event 39/its unit-scoped counterpart only after the order has been accepted and started. An order appended by Shift to the per-unit FIFO publishes nothing at the click; `unit_start_next_queued_order` publishes it once, as it starts.

The issued point retained for the callback is the authoritative point accepted by the order. `GetOrderPointX()` and `GetOrderPointY()` expose its coordinates and `GetOrderPointLoc()` returns an equivalent JASS location handle.

Rally-point changes are also point orders when a point rally target is accepted. They remain immediate producer metadata rather than movement FIFO work, but their issued-point event is still authored at acceptance time.

### A player's walk

A player's own walk is a point order like any other ([#3004](https://github.com/saschb2b/open-work-work/issues/3004)).
1.29.2, played by `tools/parity/probes/input-order-events.j` with `input-order-events.txt` (both the unit's and the
player's event fire each time):

| Input | Order | Point |
|---|---|---|
| Right click on the ground or the minimap, one unit or a group | `smart` | the click, the same for every unit of the group |
| Right click into trees, on foot or flying | `smart` | the click, not where the unit ends up standing |
| The same right click again | `smart` | a second event |
| Right click behind Shift, into trees too | `smart` | fires when the leg starts |
| Move button, then a click | `move` | the click |
| Attack or Patrol button, then a click | `attack`, `patrol` | the click; a Patrol waits behind Shift too |

`GetUnitCurrentOrder` reads the order inside the event and until the unit arrives. A patrol reads 851990 inside its
event and 851991 after it. `S_MoveSmartClick` (right click) and `move_selectlocation` (Move button) both go through
`S_MovePlayerGroupOrder`, which gives every unit its slot and issues it with `unit_issue_point_order`. Before, a walk
that did not wait behind Shift was started there directly: no event, a current order of 0, and a Demon Hunter clicked
away during Metamorphosis left at once instead of after it ([order queue](order-queue.md)).

### The Move and Patrol buttons on a unit

The same scene with `input-order-targets.txt`:

| Clicked | Move | Patrol |
|---|---|---|
| A friendly unit | target `move`, follows it | target `patrol`, follows it |
| An enemy unit | target `move`, follows it | point `patrol` at the click |
| A building, own or enemy | target `move`, over on arrival | point `patrol` at the click |
| A tree, an item | point `move` at the click | point `patrol` at the click |
| The unit itself, alone | point `move` at the click | point `patrol` at the click |
| One of the selected group | target `move` for all; that one stays where it is | not measured, as Move |

`S_FollowClick` (`skills/s_follow_click.c`) decides. What it does not follow sets `menu_t.ground_click`, and `select`
falls back to the point the client sends along with every clicked entity (`select N [queue] at X Y`). Attack clicked on
the only unit ordered does the same. Both buttons had no target at all before: the units walked to the ground behind
the one they were to follow. Tests: `wc3_player_move_orders.*`, `wc3_morph_order_wait.a_right_click_*`.

## Building placement

A successful construction placement is a point order even though it does not pass through ordinary Move/Attack point-order dispatch. Immediate shared callers use `G_IssueBuildOrder()`. Player Shift-placement uses `G_IssueUnitBuildOrder()`, which either starts the build immediately or appends it to the worker FIFO. An order that starts at once publishes the issued-point event when the snapped construction destination is accepted. A Shift-queued one publishes it when the entry starts (`CAbilityBuild` at `A_QUEUE_ORDER_START`), as 1.29.2 does.

For a build order:

```text
GetOrderedUnit()   -> worker/builder
GetIssuedOrderId() -> building unit rawcode
GetOrderPointX/Y() -> accepted snapped build point
```

Using the structure rawcode for `GetIssuedOrderId()` is important because Warcraft map triggers commonly distinguish the selected construction project by comparing the issued order ID directly with a unit rawcode.

Publication happens before the worker travels to the site; a site Shift left waiting in the FIFO publishes as the worker sets off for it. Arrival-time/queued-start placement revalidation, resource payment, structure spawning, and construct-start/finish events are separate lifecycle stages and do not re-emit the original point-order event.

## Prologue02 compatibility case

The Orc tutorial map registers `Trig_B4_PlaceBox_Done` as trigger ordinal 122 for player-unit event 39. Runtime tracing showed that the Burrow placement completed and later construction-complete narration ran, but trigger 122 never dispatched. The following lumber tutorial triggers (`Trig_L_HarvestingLumber` and `Trig_L1_HarvestLumber_Q`) therefore never started.

The missing contract was not a trigger-queue or coroutine failure: Open Work Work's construction placement path simply did not publish the issued point-order event. Publishing event 39 from accepted building placement restores the authored handoff without adding map-specific behavior.

## Target orders

`G_IssueUnitTargetOrder()` publishes accepted target orders at submission time. The event source preserves the selected target for `GetOrderTarget()`, `GetOrderTargetUnit()`, `GetOrderTargetItem()` and `GetOrderTargetDestructable()`. Shift-queued target orders publish once, when they start, as queued point orders do.

For a Smart order on a ground item, both issued-target events (40 and 77) carry the item even if another order
replaces the Hero's goal before the callbacks run. `GetOrderTargetItem()` checks the event type before using
the same source and item check as `GetManipulatedItem()`. A pickup also carries an item in the source but has
no order target. Run `tools/oww.py test wc3-engine 'wc3_order_target_item.*'` to exercise both scopes and pickup.

### The Gather button

A click with Gather armed issues `harvest` (852018) at the tree or the mine, for a Peasant, a Ghoul, an Acolyte and a
Wisp alike ([#3100](https://github.com/saschb2b/open-work-work/issues/3100); `input-behind-tree.j`, s17 to s19,
measured with a Peasant). Behind Shift it waits its turn like any other order. `gather_click`
(`skills/s_harvest_lumber.c`) gives it through `G_IssueUnitTargetOrder`. Before, each button started its own walk: a
map's triggers heard nothing and `GetUnitCurrentOrder` did not read it. A click on a unit answers "Must target
resources." and keeps Gather armed, where ours closed it. Tests: `wc3_gather_click.*`.

## Command-card spell clicks

A spell clicked on the command card issues the spell's order as the order natives do: once the click is valid (the
target picked, mana and cooldown checked) and before the cast, `spell_issue_order` (`s_spell.c`) publishes the
immediate, target or point event with the order `S_AbilityOrder` gives the spell (its stock profile `Order`, or a
Channel's Base Order ID). A trigger on "a unit is issued an order" therefore sees the cast before its own spell
events, as in retail. A click the spell refuses issues nothing. Before, the click cast by rawcode and published no
issued-order event, so `GetIssuedOrderId` stayed 0 (issue #463). Tests: `wc3_spell.button_click_*`.

A computer's or a creep's own cast issues its order the same way, from `spell_cast_begin` while its turn holds
`S_SpellIssues` ([the order it issues](ai-spell-casting.md#the-order-it-issues), issue #872). Tests:
`wc3_ai_cast_order_event.*`.

A toggle's click issues its on or off order (`defend`, `undefend`) once the flip took, and a right-click on an
autocast its on or off order (`flamingarrows`, `healoff`); see
[Toggle orders](ability-procedures.md#toggle-orders) (issue #480). Tests: `wc3_spell.toggle_*`.

An arrow's click at a unit issues the arrow's target order (`blackarrow`, `flamingarrowstarg`, `incineratearrow`,
`poisonarrowstarg`) with that unit as the order target, once the shot is armed, and the same orders from
`IssueTargetOrder` and `IssueTargetOrderById` fire one arrow; see
[Arrow target orders](ability-procedures.md#arrow-target-orders) (issue #494). Tests: `wc3_spell.arrow_*`.

## Smart on a ground item

Measured in 1.29.2 on Lost Temple (#997): `IssueTargetOrder(hero, "smart", item)` on a Potion of Healing 512 away
from a Paladin with an empty inventory returned true. The player's issued-target-order event (40) and the Hero's
unit event (77) each ran once, with `GetIssuedOrderId()` 851971 (`smart`, not a pickup order), `GetOrderTarget()`
and `GetOrderTargetItem()` the item and `GetOrderTargetUnit()` null. The Paladin walked to it and picked it up
1.16 s later with no order event between. The same order on an allied Footman gave the Footman for
`GetOrderTarget()` and `GetOrderTargetUnit()` and null for `GetOrderTargetItem()`. Open Work Work matches; run
`tools/oww.py test wc3-engine 'wc3_smart_item_walk.*'` for the walk and the pickup.

## An ability order fires before what it does

1.29.2 fires an order's issued event as the order is given, before its ability acts. Inside
`IssueImmediateOrder(burrow, "battlestations")` the Burrow's 852099 came first and each Peon's `stop` and `board` after
it (`tools/parity/probes/burrow-stations.j`, #2158). `standdown` behaves the same. The engine publishes the event only
once the ability's `A_ORDER` has accepted the order (`unit_issueimmediateorder`, `units/m_unit.c`). It then moves the
event, with `G_RaiseQueuedEvents` (`core/g_event_order.c`), to where the queue stood before `A_ORDER` ran. Events the
ability queued for other units follow it. Before, they came first. The Burrow's two orders are casts by now
([#3272](work-spell-events.md#battle-stations-and-stand-down)), which publish their order before they begin.

A script's no-target cast cannot be raised that way, because an instant cast runs its own CHANNEL, CAST and EFFECT
triggers before it returns (`spell_effect_due`). 1.29.2 fired the issued-order trigger first and then those, all inside
`IssueImmediateOrder`. It did so for Robo-Goblin and its way back, Avatar, Wind Walk and Divine Shield, and for War
Stomp, whose EFFECT waits for its cast point (`tools/parity/probes/instant-cast-order.j`, `hero-morphs.j`, #2184). The
order native hands its order to `S_CastOrderedNoTargetSpell`, and `spell_cast_begin` publishes it there: once the
cast is accepted, before CHANNEL, the place where a computer's own cast publishes its order (#872). A refused cast
publishes nothing. Test: `tools/oww.py test wc3-engine 'wc3_instant_cast_order_event.*'`.

A spell's target and point orders come first too, also when the caster walks into range (`spell-order-forms.j`,
#3065): `S_IssueSpellOrder` hands the order to the cast, and `spell_publish_issued` publishes it.

## Production orders

A building's order to train, research or upgrade itself raises the issued-order event with its rawcode in 1.29.2, for a
player's click as for a script's order. Its triggers run before the payment, and what they change counts
(`tools/parity/probes/input-production-orders.txt`, `order-event-purse.j`):

| Given by | Current order in this event and the next ones | Then |
| --- | --- | --- |
| A click on Train or Research | none | the payment, then `TRAIN_START` or `RESEARCH_START` |
| A click on Upgrade | the rawcode | the payment, `undefend`, then `UPGRADE_START` |
| A script, all three | the rawcode, and 0 once the native returns | the same |
| A click on a second Footman while the first trains | none | the payment alone |
| A click on Cancel | 851976 | `TRAIN_CANCEL` or `RESEARCH_CANCEL` ahead of the refund, `UPGRADE_CANCEL` after it |
| A click without the gold | no event | nothing |

Two selected Barracks take their turns: the order and the start of the first, then those of the second.

| The order's trigger | 1.29.2 |
| --- | --- |
| takes the gold | nothing begins, and the native answers true |
| orders the same again | both are paid, and one waits |
| removes the building | the gold stays |
| orders a Peasant while the hall is to become a Keep | the Peasant trains, and there is no Keep |
| orders `cancel` while the hall is to become a Keep | the Keep begins |

`G_ProductionOrderRuns` (`units/production_order.c`) raises the order and runs its triggers. `S_TrainOrder` and
`S_ResearchOrder` (`skills/s_train.c`), `G_TryStartBuildingUpgrade` (`units/building_upgrade.c`) and `G_IssueCancelOrder`
(`units/g_cancel_order.c`) then ask again whether there is something to begin or to cancel. `G_ProductionOrderEnds` runs
the triggers of that and ends the order. Ours raised the event for a script alone, after the payment and the start, so
a map that watches what its players train saw nothing. The orders of a computer player come the same way, which is not
measured. Test: `tools/oww.py test wc3-engine 'wc3_production_orders.*'`.

A structure to build is a point order, and its worker's trigger runs before the payment too. A worker whose trigger took
the gold has no order left. Still different in `order-event-purse.j`: 1.29.2 takes a script's build order without the
gold (true, the event, no effect) where ours refuses it, and a `stop` in the order's trigger leaves the Farm to be paid
and built where ours drops it.

## Off orders as a unit goes

1.29.2 issues Defend's `undefend` (852056) and Immolation's `unimmolation` (852178) as their unit goes out of play or
is switched off, whether the toggle is on or off (#3199). Unit indexing libraries rely on it: they give every unit a
hidden Defend and free a unit's number on the `undefend` that reads `GetUnitAbilityLevel(u, 'Adef')` 0. In every such
event the unit's type, owner and user data still answer. Mana Shield and a Priest's Heal issue nothing.

Measured with `tools/parity/probes/undefend-events.j` and `owner-pause-events.j` (Lost Temple, Player 0):

| Script | 1.29.2 | Level read |
| --- | --- | --- |
| `KillUnit`, a killing blow, timed life | once, between its [widget's death](widget-death-events.md) and its two death events; life 0 and dead | 1 |
| The corpse decays, 85 s later, or an exploded one goes | once | 0 |
| `RemoveUnit` on a corpse | once, after the script and its widget's death | 0 |
| `RemoveUnit` on a living unit | twice after the script, after its widget's death alone; life 0, dead and hidden | 1, then 0 |
| `SetUnitOwner` to another player | `stop` for the old owner, then the off order for the new one, in the call | 1 |
| `PauseUnit(u, true)` | a point order 851973 at (0, 0), then the off order, in the call | 1 |
| `PauseUnit(u, false)` | once, after the script; none when a `stop` waits ([held orders](held-orders.md)) | 1 |
| `UnitRemoveAbility` | twice, in the call | 0, 0 |
| `ReviveHero` | once, in the call, alive | 1 |
| A unit turns into its other form | twice, as the new type, between the turn and the cast's `FINISH` | 0, 0 |
| A building's upgrade begins | once, after the payment and before `UPGRADE_START` | 1 |
| A building's upgrade is done | once, as the new type, before `UPGRADE_FINISH` | 0 |
| `ShowUnit` off and on, `UnitAddAbility`, a second `PauseUnit(u, true)` | nothing | |

`SetUnitOwner` stops every unit, also a Priest, a Peasant and a Knight without either toggle, and a walking Knight
stands. `PauseUnit(u, true)` raises 851973 for every unit. `SetUnitOwner` to the owner the unit has raises nothing. A
script's `IssueImmediateOrder(u, "undefend")` answers false without an event while Defend is off.

Open Work Work issues them from `units/leave_orders.c`. `G_PublishUnitDeath` queues them between the death events, and
`G_RunDeferredFrees` issues them before it frees a `RemoveUnit` unit. That one's life ends first when it is alive
(`G_PublishRemovedUnitDeath`), and then its toggles are taken away, before its items leave (`remove-order.j`). The
decay's end (`unit_decay_gone`, `corpse_decay.c`) takes them away too. The natives `SetUnitOwner`,
`PauseUnit`, `UnitRemoveAbility` and `ReviveHero` issue theirs. A turn issues those of the toggles that the new type
does not have ([what a script gave](form-abilities.md#what-a-script-gave-or-took), #3267, `morph-abilities2.j`), none for
one made permanent. They are events alone: the unit's current order stays.
A `RemoveUnit` unit's other queued events are dropped, but these run (`G_LeaveOrderEvent`). `undefend` is refused
while Defend is off, as [every toggle's off order](ability-procedures.md#toggle-orders) is. Taking Defend while it is on
ends it (`A_DISABLE`), so the second `undefend` reads 0 as 1.29.2's did. Its status used to stay, reading 1, and the
unit kept the damage reduction. Only a unit a transport took in used to raise `undefend`. Test: `tools/oww.py test wc3-engine 'wc3_leave_orders.*'`.

Still different or not measured:

- 1.29.2 runs the off orders that come after the script within the same moment. Ours run in the frame's event pass or
  at its end, so the probe reads `+0.1` in some rows where 1.29.2 read `+0.0`. Timed life (`+0.6` against `+0.5`) and
  the decay (`+84.2` against `+84.1`) are each a frame late too.
- An exploded unit reads hidden in its off order and death event. 1.29.2's does not.
- After `PauseUnit(u, false)`, `owner-pause-events.j` saw 1.29.2 raise a target order 851973 at `+0.09` and the off
  order at `+0.35`. `undefend-events.j` saw the off order at `+0.0`. Ours raises the off order at once.
- Not measured: Magic Defense and the other toggles, Defend hidden with `SetPlayerAbilityAvailable` before the unit
  goes, `SetUnitOwner` or `PauseUnit` on a dead unit, and where the off order of `SetUnitOwner` and `ReviveHero` falls
  against their change-owner and revive events.

## Known limitations

- A right click on an item by a unit without an inventory raises `smart` with the item and leaves the unit standing
  without an order, a walk it was on included (`input-behind-tree.j`, s12 and s21,
  [#3101](https://github.com/saschb2b/open-work-work/issues/3101)). Ours raised nothing. A script's `smart` on the item is
  refused without an event in both. Not measured: the click with Shift, which does nothing here.
  Test: `wc3_smart_tree_walk.a_footman_right_clicking_an_item_stands_and_tells_of_it`.
- An item's use, a click on its slot or a script's `UnitUseItem*`, issues the slot's order (`useslot1`..6, 852008
  and on) as a point, target or immediate order, as in 1.29.2 ([the slot order](script-item-use.md#the-slot-order)).

- The order table holds all 348 orders of Warcraft III 1.29.2, so every order the engine dispatches by name has its retail id; a string outside it gives 0. Build orders use the structure rawcode directly.
- Point rally changes now publish point-order events, but entity-target rally changes still return through the older rally metadata path without target-order publication.
- Shift-queued spell casts are not accepted yet; a spell-aware queued-order representation is required before those can preserve Warcraft cast semantics.
- Order event callback data is only meaningful while handling an issued-order event; callers should not treat the getters as durable unit state.

## Regression coverage

`wc3_api.build_placement_publishes_point_order_event_context` submits a real accepted build order and verifies that a player-unit point-order callback sees the builder, building rawcode, and accepted X/Y coordinates exactly once.

## JASS spell orders

`IssueImmediateOrder`, `IssuePointOrder`, and `IssueTargetOrder` now resolve stock spell order names against abilities actually owned by the caster and dispatch through the existing spell pipeline. The corresponding `Issue*OrderById` natives convert canonical Warcraft order IDs through the same table. A cast out of range walks there first. What each form of a spell takes, and the point order a target order on a point spell becomes, is in [What A Script May Aim A Spell At](script-spell-aims.md). Toggle/autocast semantics are intentionally not synthesized through one-shot spell casting.
