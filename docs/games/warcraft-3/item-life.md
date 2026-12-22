# Item Life, Death And Attacks On Items

An item has hit points like a unit, dies with an event a map can hear, and can be attacked. Measured in 1.29.2 for
[#2988](https://github.com/saschb2b/open-work-work/issues/2988) and
[#3025](https://github.com/saschb2b/open-work-work/issues/3025) with `tools/parity/probes/item-life.j`,
`item-death.j`, `item-use-death.j`, `item-attack.j` and the picture scene `input-item-death.j` with
`input-item-death.txt`. The engine answered 0 for every item's life, raised no event and refused the attack order.

`units/g_item_life.c` owns the rules. The life lives in the item's `health`; nothing is added to the save or the network.

## Life

| What | 1.29.2 and ours |
|---|---|
| Life of a new item | `ItemData` `HP`, 75 in every stock row. Lifted, carried and dropped it keeps what it has and regains nothing |
| `SetWidgetLife` | at most the maximum (an item 75, a Footman 420, a tree 50) |
| Death | with less than 0.401 left, which reads 0 then, as [for a tree](widget-death-events.md#its-life) |
| `UnitDamageTarget` | takes the whole amount for every attack and damage type, from invulnerable, hidden and carried items too, and answers true even for a dead one |
| `UnitDamagePoint`, splash, area spells | never touch an item |

A row with `HP` 0 and an item in a save from before this rule have no life to lose and never count as dead.

## Death

The death is a [widget's](widget-death-events.md): `TriggerRegisterDeathEvent` hears it and `GetTriggerWidget` is the
item. No native names a unit, a destructable or a killer. The natives run its triggers before they return.

| How it dies | Events, in order | The item then |
|---|---|---|
| Life or damage, on the ground | death | stays where it lies, dead |
| Life or damage, carried | death, drop | gone |
| Life or damage, hidden | death | gone |
| `RemoveItem` on a living one | death, and the drop if carried | gone |
| `RemoveItem` on a dead one | none | gone |
| Last charge used | pick (earlier), use, death, drop | gone |
| Tome, rune or gold taken | pick, death, drop, **no use** | dead on the ground |
| `RemoveUnit` of its carrier | drop, when the unit is taken at the frame's end, after the unit's own events | gone, no death event |

A script's `UnitAddItem`, `UnitRemoveItem` and `UnitUseItem` run those triggers inside the call as well.
`UnitRemoveItem` and `UnitRemoveItemFromSlot` report the drop; ours reported none.

A dead item on the ground keeps its type and stays visible to `IsItemVisible` and `EnumItemsInRect`. It plays its
model's Death once and shows nothing after it: a tome, a rune and a coin leave a puff, a treasure chest vanishes at once,
its shadow with it. Nobody can hover, click or be ordered to it, so a right-click there walks to the ground.
`UnitAddItem` still hands it out, a dead tome without its effect, and `SetWidgetLife` brings it back.

`G_RunConsumedItemFrees` plays the Death (`G_RunItemDeath`), as an item has neither a move nor a unit state. The client is
sent a hidden item once it is over, and at once for a model without a Death (not measured).

Ours differs in two places on purpose. 1.29.2 leaves every used-up tome dead on the map for good, where
`EnumItemsInRect` still finds it; ours frees it after its Death once no script holds it, and the enumeration skips it.
And the handle of a dead item that `RemoveItem` took still answers `GetItemTypeId` in 1.29.2; ours answers 0.

## Attack orders

A weapon attacks an item when its targets list `item`, as most do. The order is `attack` (851983) at the item, and the unit
walks to it, follows it when it is moved, and hits until it is dead.

| Case | 1.29.2 and ours |
|---|---|
| Damage | the whole roll: no attack type, no armor, no on-hit effect. A Footman 12 to 13, a Rifleman 22, a Mortar Team 57, a Glaive Thrower 42 |
| Beside it | a neighbour in the splash takes nothing |
| The item dies | the order ends after the backswing |
| Picked up, hidden, removed or made invulnerable on the way | the order ends at once |
| Invulnerable, hidden, carried or dead when ordered, inside the minimum range, or no weapon for items | an attack-move to its place (a point order), as at [a tree](attack-damage.md) |
| Right-click | never an attack: a unit without an inventory is refused |
| A computer's unit | the nameless 851974 after the kill, then its walk home, as after a unit |
| A Guard Tower, item or unit out of reach | refused. Ours took the order for both and never fired |

Pointing at an item with the Attack button shows the yellow cursor of a neutral target and the item's name.

Not measured: bounces, Feedback and other on-hit effects on an item, a tome bought in a shop (ours shows no puff), and
why a Guard Tower dropped the order on one item 400 away that ours shoots (`item-attack.j` kind 13). A script's
`attackonce` hits it once ([orders at a target](script-orders-at-targets.md#attackonce-one-blow-and-the-order-is-over)).

Tests: `wc3_item_life.*`, `wc3_tome_charges.*`.
