# What A Carried Item Aims At

A click on an inventory slot either uses the item at once or asks for a target. 1.29.2 decides that by the item's
ability, whatever else uses the same ability ([#2995](https://github.com/saschb2b/open-work-work/issues/2995)).

## The rule

**An ability that takes a unit or a point asks for it when the item is carried.** A rune with the same ability never
asks: it goes off around the unit that takes it.

| Ability | As a rune | On a carried item |
| --- | --- | --- |
| Area dispel (`AIdi`, `AIds`, `APdi`) | Rune of Dispel Magic, around the unit | Wand and Staff of Negation: a point within 500 |
| Spirit Link (`Aspp`) | Rune of Spirit Link, from the unit | a unit |
| Watcher's ward (`APwt`) | Rune of the Watcher, at the unit | a point |
| Shielding (`ANse`) | Rune of Shielding, around the unit | a point |
| Regeneration (`AIrg`, DataD 0 with a range) | none | Healing Salve and a map's copies of it: a unit |
| Anti-magic Potion (`AIxs`) | none | nothing: the Hero drinks it |

Every other rune ability tried (healing, mana, restoration, speed, omniscience, tomes, gold) goes off at once on a
carried item too. No stock item carries `Aspp`, `APwt` or `ANse`. A map's own item can.

## What was wrong here

The registry row of a rune's ability has `AB_ITEM`, "goes off with the use". The click path and the scripts' aim check
(`G_ItemUseFits`) read that flag alone, so the two wands dispelled around the Hero at the click and spent a charge. A
map's copy of the Healing Salve resolves to the `AIrg` row and healed the Hero. `G_ItemUseIsInstant`
(`units/g_item_order.c`) now also asks for the ability's target type. The pickup keeps its own path
(`G_PickupItemEx`), which never asks.

The Anti-magic Potion was wrong the other way round: its row took a unit, so the click asked for one.

Computer players are not affected. They never use a Wand of Negation
([what they use](player-ai.md)), as in 1.29.2.

## How it was measured

```sh
python3 tools/oww.py parity item-aims --ensure --timeout 120
python3 tools/parity/probes/item-aims.py build/parity/item-aims   # the custom items; it prints nothing
python3 tools/oww.py parity build/parity/item-aims/item-aims-custom.j --ensure --timeout 120 \
    --import war3map.w3t=build/parity/item-aims/war3map.w3t --import war3map.w3a=build/parity/item-aims/war3map.w3a
```

`tools/parity/probes/item-aims.j` gives each of the 103 usable stock items that are not power-ups to five hurt Paladins
and uses it by script without a target, at a point, on an own Footman, on an enemy Footman and on the Paladin. The row
holds each call's answer and the events it gave. Ours gives the same row for 85 items. Of the other 18, eight are Tiny
buildings the ground refuses here, seven lack the nameless order (851974) of a unit the item moves, copies or takes over,
and three are used a turn earlier or later.

Two things the table shows about 1.29.2 beside the aims:

- `UnitUseItem` on an item that needs a target answers true, spends nothing and gives an issued-order event without a
  target. The Hero [stops for it](script-item-use.md#what-1292-returns).
- The use event comes inside the call when the cast needs no walk and no turn.

It also showed the items whose use did nothing here, or was taken where 1.29.2 refuses it:
[stock items with a spell of their own](stock-item-spells.md).

A player's click is stage s2 of `tools/parity/probes/input-number-pad.j`: the area cursor and "Select Target", order
852008 at the clicked point, then the use. Escape spends nothing.

## Unit abilities

A unit's own ability shows the same split. `tools/parity/probes/ability-aims.j` gives each of the 351 abilities with an
order to five Paladins and orders it without a target, at a point, on an own Footman, on an enemy Footman and on the
Paladin. `Amrf` (Crow Form) ended the game and is left out.

1.29.2 answers true to an order without a target also when the ability needs one. It then casts nothing, as
[Slow does](raise-dead.md#a-target-spell-ordered-without-a-target). So the answer alone does not show what an ability asks for. What tells is an
ability that takes a point or a target in 1.29.2 and none of them here. One was left:

- **The creeps' Force of Nature (`ACfr`)** went off at once here and refused the point. It summoned its Treants beside
  the caster without a tree. 1.29.2 takes the point and turns the trees there, as the Keeper's does. A map's copy of
  `AEfn` asked for the point, but summoned without a tree too. `CAbilityForceOfNature` (`skills/s_summon.c`) compared
  the code with `AEfn` and now runs for every ability of the class.

`tools/parity/probes/item-ability-units.j` gives the item abilities to a unit, with a tree in reach, and reads the order,
the spell effects and the buff 1.5 s later:

| Ability on a unit | 1.29.2 without a target | 1.29.2 at a point | 1.29.2 on a unit |
| --- | --- | --- | --- |
| `ANse` | true, casts nothing | goes there (852572), as it has no range | goes to it |
| `AIdi`, `APdi` | true, casts nothing | casts there (852271) | casts at its place |
| `APwt` | true, casts nothing | casts there (852105) | casts at its place |
| `AIrl` | true, casts nothing | false | casts on it (852609) |
| `AIxs` | casts on itself (852186) | false | false |
| `AEfn`, `ACfr` | true, casts nothing | casts there (852176) | casts at its place |

The range query of `CAbilityForceOfNature` crashed this probe here: the number sits in the call's target field and was
read as a target. Only a validation or an execution carries one.

A script's order of a point ability on a unit goes to that unit's place here too
([what a script may aim a spell at](script-spell-aims.md)).

## Tests

`wc3_carried_item_aims.*` (`games/warcraft-3/game/tests/t_carried_item_aims.c`): the wand's click, Escape, the clicked
point and the three script calls, the rune at its pickup, the carried rune abilities, a map's copy of the salve and the
Anti-magic Potion.

`wc3_force_of_nature_trees.*` (`t_force_of_nature_trees.c`) casts the Hero's, the creeps' and a map's Force of Nature at a
lone tree. `wc3_item_ability_commands.*` covers a unit's Shielding with and without a point.
