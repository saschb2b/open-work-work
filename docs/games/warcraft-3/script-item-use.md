# Using An Item From A Script

`common.j`'s `UnitUseItem(unit, item)`, `UnitUseItemPoint(unit, item, x, y)` and `UnitUseItemTarget(unit, item,
widget)` order a unit to use an item it carries, with no target, at a point or on a widget. What they return is
not always whether the order was taken ([what 1.29.2 returns](#what-1292-returns)). `Blizzard.j`'s `UnitUseItemPointLoc` and `UnitUseItemDestructable` call them.

## Retail call patterns

Grepping every 1.29.2 map, scenario and campaign `war3map.j` finds two users:

- `(4)Monolith.w3x`, trigger "Computer Ally Gets Shard": on `EVENT_PLAYER_UNIT_PICKUP_ITEM` by a computer ally,
  `TriggerSleepAction(0.10)` then `UnitUseItem(GetTriggerUnit(), GetManipulatedItem())` ("The melee AI won't use
  shard items").
- `UndeadX01.w3x`, "Halahk/Magroth/Dagren Defends": `UnitAddItemByIdSwapped('stwp', paladin)` then
  `UnitUseItemPointLoc(paladin, GetItemOfTypeFromUnitBJ(paladin, 'stwp'), point)`, a Scroll of Town Portal read at a
  point near the attacked units.

To repeat the search: `build/bin/mpqtool -mpq "<map>" grep UnitUseItem` over the `Maps` folder, and the campaign maps
extracted from `War3.mpq`/`War3x.mpq` with `build/bin/mpqtool -data "<Warcraft III folder>" cat
'Maps\FrozenThrone\Campaign\UndeadX01.w3x' > UndeadX01.w3x` (the archives' list files do not name them).

## How it runs

All three natives (`api/api_unit.h`) call `G_OrderUseItem(unit, item, aim)` in `g_item_order.c`, where `aim` is a
`spellTarget_t`: `SPELL_TARGET_NONE`, a unit or a point. It runs the click path of the slot that holds the item
(`G_UseItemWithController`), so the item's first usable ability decides target type, range, cooldown group, charges
and legality, and a target out of range is walked to as after a player's click.

That path takes the caster from the selection of the owner's command client (`G_GetMainSelectedUnit`) and arms the
ability's target prompt (`menu.on_entity_selected` / `on_location_selected`) on that client. `G_OrderUseItem`
therefore selects the unit alone on its owner's client, runs the click, answers the prompt with its own unit
(`S_SpellEntityTarget`) or point, cancels a prompt left armed, and puts back the selection, the focused unit and the
client's `menu` as they were. The computer player's heroes use their potions, scrolls, wands and Staff of Teleportation through the same
function (`G_BotUseItem` in `g_bot.c`, [player AI](player-ai.md)).

## What 1.29.2 returns

Measured with `tools/oww.py parity` and `tools/parity/probes/unit-use-item.j`, `unit-use-item-more.j` and
`unit-use-item-salve.j` (#1525): a Paladin of Player 0 per case, the native called 0.5 s in, the item's charges,
the hero's life and the target's visibility read 1.5 to 2 s later.

| Native and item | Used | Returns |
| --- | --- | --- |
| `UnitUseItem`, Potion of Healing on a hurt hero | yes | true |
| `UnitUseItem`, Potion of Healing at full life | no | false |
| `UnitUseItem`, Healing Salve, Wand of Lightning Shield, Flare Gun, Crystal Ball | no, but the hero stops | **true** |
| `UnitUseItemPoint`, Flare Gun (held, or added in the same call), Crystal Ball, Staff of Silence | yes | **false** |
| `UnitUseItemPoint`, Flare Gun at a point off the map, Scroll of Town Portal with no town hall | no | false |
| `UnitUseItemPoint`, Potion of Healing, Wand of Lightning Shield | no | false |
| `UnitUseItemTarget`, Wand of Lightning Shield on a Footman | yes | true |
| `UnitUseItemTarget`, Flare Gun on a unit, Potion of Healing on the hero | no | false |
| `IssuePointOrderById(u, 852008, x, y)` (`useslot1`), Flare Gun | no | false |

So `UnitUseItemPoint` answers false always, and `UnitUseItem` answers true for an item whose use needs a target and
leaves it unused. `UnitUseItemPoint` answers false after `G_OrderUseItem`, and `UnitUseItem` goes through
`G_ScriptUseItem` (`g_item_order.c`), which answers true for a carried item whose ability takes a unit or a point
before trying the use. The computer player's heroes keep `G_OrderUseItem`'s own answer. Not measured: an item the
unit does not carry and one with nothing to use (false here).

**`UnitUseItem` on an item that needs a target is an order that comes to nothing.** The slot's order raises its event
without a target, and the hero ends what he did and stands with order 0. The item is unused, the answer true. While the
item cools down, or when the hero cannot pay its mana, it answers false and he goes on (`stock-items-2.j`, `item_order_bare`).
Ours answered true and did nothing, also then ([#3064](https://github.com/saschb2b/open-work-work/issues/3064)).

## The slot order

**An item's use is its inventory slot's order, `useslot1`..6 (852008 to 852013), issued at the use's target and the
unit's current order until the use's effect.** `tools/parity/probes/item-use-order.j` (December 2026, a Paladin per
case, the use at 1 s) in 1.29.2:

| Use | Issued-order event | `GetUnitCurrentOrder` |
| --- | --- | --- |
| `UnitUseItemPoint`, Flare Gun in slot 1, a point 300 south | point, 852008 | 852008, 0 at the cast (0.11 s) |
| the same, Flare Gun in slot 3 | point, 852010 | 852010, 0 at 0.11 s |
| `UnitUseItemPoint`, Goblin Land Mines, 200 south | point, 852008 | 852008, 0 at 0.41 s |
| `UnitUseItemTarget`, Wand of Illusion on a Footman 300 away | target, 852008 | 0 (cast at once) |
| the same at a Footman 900 away, beyond its range | target, 852008 | 852008 through the walk, 0 at the cast (1.19 s) |
| `UnitUseItem`, Potion of Healing | immediate, 852008 | 0 (drunk at once) |

`useslot1`..6 are not in this engine's order table (what 1.29.2's `OrderId("useslot1")` answers is not measured);
`ORDER_ID_USESLOT1` (`g_local.h`) names the first. `G_PublishItemSlotOrder` (`g_item_order.c`) publishes the event by the use's target.
A cast item publishes it from `spell_issue_order` (`skills/s_spell.c`) in place of the spell's own order, so the cast
ends it as a spell's order ends. An item without a target issues it in `G_UseItemNow`
([below](#an-item-without-a-target)). A player's click on the slot takes the same path, so it issues the same
order. Before [#1552](https://github.com/saschb2b/open-work-work/issues/1552), neither issued any order. Not
measured: a player's click. The turn before the Flare and the mine is
[an item's turn](spell-cast-phases.md#an-items-turn) (#1563).

## An item without a target

**A potion, a scroll or a figurine is an instant spell cast under its slot's order, all inside the call.**
`tools/parity/probes/item-spell-events.j` ([#3291](https://github.com/saschb2b/open-work-work/issues/3291), a hurt
Paladin of Player 0) in 1.29.2:

| Step | `GetUnitCurrentOrder` | Charges | Effect |
| --- | --- | --- | --- |
| issued order, `SPELL_CHANNEL`, `SPELL_CAST`, `SPELL_EFFECT` | the slot's, 852008 | 1 | not yet |
| `SPELL_FINISH`, `SPELL_ENDCAST` | 852008 | 1 | applied |
| `EVENT_PLAYER_UNIT_USE_ITEM`, `EVENT_UNIT_USE_ITEM` | 852008 | 0, the item still in its slot | applied |
| after `UnitUseItem`, which returns true | 0 | the item is gone | applied |

The spell is the item's own ability (`AIh1`), and its target the user; Mechanical Critter (`Amec`) and Moonstone
(`AIct`) name nobody. Recorded for the potions of Healing, Mana, Clarity, Invulnerability and Invisibility, the scrolls of
Healing and Protection, a Skeletal figurine, Mechanical Critter and Moonstone, and for the Potion of Anti-magic in
`spell-end-moments.j` (#3293). A potion at full life or mana, a Scroll of
Resurrection without a corpse and a use during the cooldown return false and raise nothing, the order's event included.
A rune raises none of these when it is picked up.

What a trigger does in the middle decides what is left of the use:

| Trigger's action | At the order's event | At CHANNEL or EFFECT | At ENDCAST |
| --- | --- | --- | --- |
| order `stop` | not measured | `ENDCAST` first, then the order's event. No effect, no cooldown, charge kept | use events under order 0, charge spent |
| order `move` | no spell event, no effect, charge kept, he moves | `ENDCAST`, the move's event. **The effect comes** and the cooldown starts, but the charge is kept and he moves | use events under the move, charge spent |
| `KillUnit` | not measured | `ENDCAST`, the death. No effect, charge kept | not measured |
| `RemoveItem` | no spell event, no effect | `ENDCAST`, the item still in its slot. The effect comes | not measured |
| `RemoveUnit` | [below](#clarity-inside-issued-order-callbacks) | `ENDCAST`. No effect | not measured |

A cut use raises no `SPELL_FINISH` and no use event, and `UnitUseItem` still returns true. A cut at CHANNEL does not hold
back CAST and EFFECT: they follow under whatever order he has then. So the effect comes whenever he still has an order
after the EFFECT triggers, the slot's or a new one.

**The use ends what the unit did.** `tools/parity/probes/item-use-interrupt.j`: a move, an attack-move and a patrol stop
on the spot, an Archmage's Blizzard ends (its ENDCAST ahead of the slot's order), and a Wind Walk is over. After it he
takes on an enemy beside him by himself, also when he had an order, which an instant spell or a toggle keeps him from
([acquisition after an instant cast](instant-cast-acquire-hold.md)).

`G_UseItemNow` (`units/g_item_order.c`) does this, once `G_UseItemWithController` has asked the ability (`A_VALIDATE`)
and the cooldown. The spell events are those of a begun work cast (`S_WorkCastBegin`, `skills/s_work_cast.c`), so an
order, a death or `RemoveItem` (`G_CutItemUse`) ends it with ENDCAST from inside. `G_SpendItemUse` (`units/g_items.c`)
takes the charge before the use events and the item after them, so a trigger that sets the charges in the event keeps the
item (inferred, not measured). Ours applied the item first and raised the order and the use events afterwards, with no
current order and the item gone from its slot, and no spell event. The hero walked on or went on channeling with order 0.

Not measured: an item dropped rather than removed in the middle.

## An item used on a unit or at a point

**The whole cast runs under the slot's order, and the charge goes last.** `tools/parity/probes/stock-items-3.j`
([#3064](https://github.com/saschb2b/open-work-work/issues/3064), a Healing Salve, a Flare Gun and three wands) in 1.29.2:

| Step | `GetUnitCurrentOrder` | Charges |
| --- | --- | --- |
| issued order, `SPELL_CHANNEL`, `SPELL_CAST`, `SPELL_EFFECT`, `SPELL_FINISH`, `SPELL_ENDCAST` | the slot's, 852008 | 1 |
| `EVENT_PLAYER_UNIT_USE_ITEM`, `EVENT_UNIT_USE_ITEM` | 852008 | 0, the item still in its slot |
| afterwards | 0 | the item is gone |

Without a turn or a walk ahead all of it happens inside the call. A trigger that orders `stop` or `move` at the
EFFECT ends the use: ENDCAST, then the new order's event. The spell does nothing, no FINISH and no use event follow, and
the charge is kept. So a `move` keeps the effect of a potion and takes that of a wand.

A cast with an item never takes the short way of a unit's instant spell (`spell_cast_now`, `skills/s_spell.c`).
`spell_cast_end` spends the charge with `G_SpendCastItem` (`units/g_item_order.c`) after its last event. Ours spent it
ahead of the effect, ran the use event under order 0 with the item gone, and a `stop` at the effect did not keep it.

## Clarity inside issued-order callbacks

Run `python3 tools/oww.py parity tools/parity/probes/potion-callback.j --record --timeout 40` for #2535.
Each case gives a fresh Archmage a Clarity Potion in slot zero and sets mana to zero. The player listener
reads the order before changing anything. The unit listener then reads the same carrier, followed by the
caller as soon as `UnitUseItem` returns. In the trace, `ch=-1` means the original item is absent from slot
zero. Mana is truncated to whole points.

In 1.29.2 the player listener always reads order 852008, one charge and zero whole mana. All four calls
return true. The unit listener and caller also read zero whole mana.

| Player listener action | Unit listener order / slot | Caller order / slot |
| --- | --- | --- |
| Observe only | 852008 / one charge | 0 / empty |
| Order a move | 851986 / one charge | 851986 / one charge |
| Remove the potion | 852008 / empty | 0 / empty |
| Remove the carrier | 0 / one charge | 0 / one charge |

The move replaces the drink before it spends a charge. A snapshot of the original order and inventory
would hide that replacement and the item removal from the unit listener. The carrier removal row only
measures access during this call. It establishes no longer lifetime for a removed unit.

`drink_order` in `units/g_item_order.c` records the accepted order and runs each scope synchronously, for every item
without a target since #3291. The inventory and order remain live. A recursive use of the same item is refused, from the
spell and use events too, while another item can replace the order. The original carrier and item lifetimes, slot and
current order must survive both scopes for the drink to take effect. Removal leaves the carrier available to its unit listener until deferred cleanup.

In two 1.29.2 runs, two Archmages started at zero mana and only one drank Clarity. Their mana difference
sampled every 0.1 seconds was zero through sample 10, 4.444 at sample 11 and 8.889 at sample 21.
`AIpr` uses the one-second regeneration timer through expiry for all 45 pulses. The immediate pulse used
to put the drinker ahead by 4.444 as soon as the call returned.

## When the order is refused

Nothing is spent when:

- the unit does not carry the item in a slot, or the item is not `usable` or names no usable ability
  (`G_ItemUseCode` is 0);
- the aim does not fit the ability ([what each item aims at](item-aims.md)): a potion takes no target, a cast takes its row's
  target type (`S_SpellTargetTypeForCode`), and a unit-or-point cast takes either. `UnitUseItem` on a Healing Salve
  and `UnitUseItemTarget` on a potion are refused (the first still answers true, as in 1.29.2);
- the ability refuses the use: its cooldown group is running, the target fails the row's `targs` or the cast's own
  `A_VALIDATE` (a Healing Salve on a unit at full life), or the unit cannot act.

An accepted item without a target counts as taken, also when a trigger cut its use. For other casts without a prompt
the evidence is a spent item, a spent charge or a started cooldown group. A use
with a prompt is taken when the prompt's answer is, and for a target out of range that is the accepted walk (the
charge goes on arrival).

## Not covered

- A unit no player can select (Locust dummies, hidden units) cannot be the caster of the click path, so its use is
  refused (`/* TODO: */` in `G_OrderUseItem`). Custom maps that make a dummy caster use an item hit this.
- A use given while the owner is in the middle of a target prompt of their own keeps that prompt but clears its cursor
  preview.

## Tests

`wc3_script_item_use.*` (`games/warcraft-3/game/tests/t_script_item_use.c`): a potion drunk with `UnitUseItem` (charge
gone, life up), a Healing Salve on a legal and an illegal target and on a target it walks to, a Flare Gun at a point,
and each native refusing an item the unit does not carry or an aim the item does not take, with 1.29.2's answers
(true from `UnitUseItem` for the unused salve and flare gun, false from `UnitUseItemPoint` for the fired flare gun).
`wc3_item_slot_order.*` (`t_item_slot_order.c`) covers the slot orders: the event's kind and id, slot 3's 852010, the
order through the walk to a far ally and 0 after an instant use. `wc3_item_spell_events.*` (`t_item_spell_events.c`)
logs every event of a potion's use with the order, the charges and the life it reads, for each trigger's action above,
and the walk, the channel and the Wind Walk it ends. `wc3_clarity_order.*` covers the order's callbacks.
`wc3_bot_items.*` covers
the computer hero's uses. The fixture's `hfoo` has no `targType` and collision 0; the test sets the footmen to ground
units and keeps the near ally inside the salve's 50 range.
