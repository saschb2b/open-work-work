# Where an item comes to lie

An item that is put on the ground of a building or tree lies beside it in 1.29.2, where a Hero can take it
([#3251](https://github.com/saschb2b/open-work-work/issues/3251)). Here it stayed at the asked point, under the object.

## The rule

`G_ItemGround` (`games/warcraft-3/game/units/item_ground.c`) answers the point itself unless an object's footprint
covers its pathing cell. Then it walks rings of cells round that cell, in the order of
[CreateUnit's search](unit-placement-cells.md), and answers the middle of the first one that nothing covers.

Used by `CreateItem`, `BlzCreateItemWithSkin`, `PlaceRandomItem`, `SetItemPosition`, a Hero's drop, `UnitRemoveItem` and
`UnitRemoveItemFromSlot`.

- What covers a cell: buildings, trees, closed gates and Gold Mines. A hidden building does too little to push an item
  away, and so do an open gate, a dead tree, a Circle of Power and a tower that was killed in the same call.
- Closed ground (`SetTerrainPathable`) does not push an item away and does not stop one that an object pushes.
- A building made on top of an item leaves it there.
- A dying unit's items lie where the unit itself would find room. A Paladin killed on closed ground or on a tower drops
  at the first spot three cells wide.

## Measured

`tools/parity/probes/item-ground.j` puts items on a grid of points round each object, `item-ground2.j` the drops and the
exceptions. Offsets are from the object's middle.

| Object | Asked for | 1.29.2 |
|---|---|---|
| Guard Tower, Farm or tree (4 by 4 cells) | (0, 0) | (80, -48) |
| | (-32, 0) | (48, 80) |
| | (32, 32) | (80, 16) |
| | (-32, -32) | (-48, -80) |
| Town Hall | (0, 0) | (208, -176) |
| Gate (`LTg1`) | (0, 0) | (80, 80) |
| Gold Mine | (0, 0) | (144, -112) |
| Paladin killed there | (0, 0) | (112, -80) |

Test: `games/warcraft-3/game/tests/t_item_ground.c`. Not measured: a destroyed crate's loot, a shop's purchase and
`UnitAddItemById` with a full inventory. They keep the exact point.
