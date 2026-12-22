# Death Events Of Units, Trees And Items

`TriggerRegisterDeathEvent` hears a widget die: a unit, a destructable or an item. 1.29.2 raises an event of its own for
that, `EVENT_WIDGET_DEATH` (id 89). Ours took the unit's death event for it. So a tree's trigger read a dying unit and a
killer and ran after the script that felled the tree had gone on, and none ran for a tree or a unit a script removed.

All of this is measured on (4)Lost Temple with the probes named in the text (`tools/parity/probes/`).

## What the event names

| In its trigger | Unit | Destructable | Item |
|---|---|---|---|
| `GetTriggerWidget` | it | it | it |
| `GetTriggerUnit` | it | null | null |
| `GetTriggerDestructable` | null | it | null |
| `GetDyingUnit`, `GetKillingUnit` | null | null | null |

The killer is null whoever killed it: a blow, a missile, a spell, a harvest, a mortar, Force of Nature
(`widget-death-event.j`, `death-ways.j`).

## A unit's death

The order is the same whatever a map registered first, and whether a script, a blow, a spell or the end of a timed life
killed the unit. A script's kill runs all of it before the native returns (`script-kill-order.j`):

1. a life limit (`TriggerRegisterUnitStateEvent`),
2. 851974 of each computer's unit that stands in reach of it [between two swings](attack-target-lost.md),
3. its widget's death,
4. the [off orders](issued-target-order-events.md#off-orders-as-a-unit-goes) of its Defend and Immolation,
5. `EVENT_PLAYER_UNIT_DEATH`, then `EVENT_UNIT_DEATH`, both with the killer.

| End | Events in 1.29.2 |
|---|---|
| Reincarnation or an Ankh brings it back | the widget's death alone (`widget-death-rebirth.j`) |
| A Phoenix turns into its egg | none of the three: a life limit and the order 852482 (`phoenix-egg.j`). Ours reports a [Phoenix's](phoenix.md) death |
| Its corpse, wreck or body goes, or it exploded | nothing more (`widget-death-end.j`) |
| `RemoveUnit` | after the script the widget's death with a life of 0, the off orders reading level 1, then 0, then the drop of each item |
| `RemoveUnit` of a dying unit or a corpse | after the script the widget's death once more, the off order reading 0, then the items |
| `KillUnit` after `RemoveUnit` | a kill's events inside the call, nothing when the unit goes, not even its items' drops |

`remove-unit-events.j` and `remove-order.j` have the last three rows. A removed unit reads hidden in all of them, and a
trigger on the unit itself hears its off orders and its drops as its player's does (`remove-own-events.j`).

## A destructable's death

`KillDestructable`, `SetDestructableLife` and `SetWidgetLife` run the triggers before they return. An invulnerable
tree falls to `KillDestructable` too. What the simulation fells reports it on the frame's event pass.

`RemoveDestructable` reports a death before the destructable goes, also of one that lies dead already. Its trigger reads
the life it has and can remove or restore it. When a trigger removes its own tree the event comes again, inside the
first one (`tree-removed-in-removal.j`). 1.29.2 never came back from one that always does. Ours stops at the depth
`G_RunEventsNow` has, and the script goes on.

### Its life

| Script | 1.29.2 and ours |
|---|---|
| `SetDestructableLife`, `SetWidgetLife`, damage | dies when less than 0.401 is left, as an item does. A unit dies with less than 0.405014 |
| Either setter on a dead one | it stands again with that life, 0.3 too |
| `DestructableRestoreLife` on a dead one | 0 gives all its life, -5, 0.3 and 0.41 give 0.5, 70 gives its maximum of 50 |
| `DestructableRestoreLife` on a standing one | nothing |
| `SetDestructableMaxLife` | whole points, half ones up. A standing one keeps its share, in whole points and at least 1: 25 of 50 gives 10 of 20, 1 of 50 gives 1 of 10 |
| `SetDestructableMaxLife` with 0 | no life left, without an event. No later maximum gives it back, and `KillDestructable` reports nothing |

Probes: `widget-death-limit.j`, `tree-death-more.j`, `tree-restore.j`, `tree-life-share.j`, `tree-max-life.j`.

A negative maximum counts as 0 here (logged). 1.29.2 answers it, and the next positive one fills the life.

## In the engine

`script/unit_state_death.c` owns a unit's events. `G_PublishUnitDeath` queues them in this order for `unit_die`,
`G_PublishRemovedUnitDeath` ends the life of a unit `RemoveUnit` took, from `G_RunDeferredFrees`, and
`G_RunJassUnitDeathEventsNow` runs a script's kill with the attackers' orders first. `world/g_destructable.c` queues a
destructable's, `units/g_item_life.c` an [item's](item-life.md#death). The natives run what they caused with
`G_RunEventsNow`.

The unit's attacked and decay events come for the player first as well (`native-events.j`): 18 before 62, 21 before 54.

Different or not measured:

- `TriggerRegisterUnitStateEvent` has id 3 here and none comes at the end of a removed unit.
- A computer's unit in reach gets its 851974 inside `RemoveUnit` in 1.29.2 (`script-kill-order.j`), a frame later here.
- An exploded unit reads hidden in its death events here, not in 1.29.2.

Tests: `python3 tools/oww.py test wc3-engine 'wc3_widget_death_events.*'`, `wc3_leave_orders.*`, `wc3_reincarnation.*`.
