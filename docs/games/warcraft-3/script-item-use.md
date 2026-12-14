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
| `UnitUseItem`, Healing Salve, Wand of Lightning Shield, Flare Gun, Crystal Ball | no, and no order | **true** |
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

## When the order is refused

Nothing is spent when:

- the unit does not carry the item in a slot, or the item is not `usable` or names no usable ability
  (`G_ItemUseCode` is 0);
- the aim does not fit the ability: an item ability (`AB_ITEM`, a potion) takes no target, a cast takes its row's
  target type (`S_SpellTargetTypeForCode`), and a unit-or-point cast takes either. `UnitUseItem` on a Healing Salve
  and `UnitUseItemTarget` on a potion are refused (the first still answers true, as in 1.29.2);
- the ability refuses the use: its cooldown group is running, the target fails the row's `targs` or the cast's own
  `A_VALIDATE` (a Healing Salve on a unit at full life), or the unit cannot act.

A use without a prompt counts as taken when it spent the item or a charge or started the item's cooldown group; one
with a prompt is taken when the prompt's answer is, and for a target out of range that is the accepted walk (the
charge goes on arrival).

## Not covered

- A unit no player can select (Locust dummies, hidden units) cannot be the caster of the click path, so its use is
  refused (`/* TODO: */` in `G_OrderUseItem`). Custom maps that make a dummy caster use an item hit this.
- An item with unlimited uses and no cooldown that takes no target cannot be told from a refusal and returns false.
- A use given while the owner is in the middle of a target prompt of their own keeps that prompt but clears its cursor
  preview.
- `UnitDropItemTarget` onto a shop only tries the handoff and does not sell as a player's drag does
  ([handoff](inventory-and-items.md#unit-to-unit-item-handoff)): no retail map, campaign map or `Blizzard.j` function
  gives an item to a shop by script, so there is no call pattern to follow.

## Tests

`wc3_script_item_use.*` (`games/warcraft-3/game/tests/t_script_item_use.c`): a potion drunk with `UnitUseItem` (charge
gone, life up), a Healing Salve on a legal and an illegal target and on a target it walks to, a Flare Gun at a point,
and each native refusing an item the unit does not carry or an aim the item does not take, with 1.29.2's answers
(true from `UnitUseItem` for the unused salve and flare gun, false from `UnitUseItemPoint` for the fired flare gun).
`wc3_bot_items.*` covers
the computer hero's uses. The fixture's `hfoo` has no `targType` and collision 0; the test sets the footmen to ground
units and keeps the near ally inside the salve's 50 range.
