# Creep drops

Part of the [map editor](../editor.md), milestone M3, beside [object properties](object-properties.md) and
[creep camps](creep-camps.md). A melee map's creeps drop items when they die, and the maker sets them per creep:
World Editor 1.29.2's Unit Properties > Items Dropped. The editor edits them the same way, from the same data.

## The page

Items Dropped (`WESTRING_UPTAB_DROPTABLE`) of a unit's, building's or hero's properties dialog, and of a destructable
of a version 8 `war3map.doo`:

| Choice | What the record keeps | Edited by |
|---|---|---|
| Items Dropped On Death off | no table (`dropTable` -1) and no sets | |
| Use Item Table From Map | the number of a `war3map.w3i` item table | the Item Table menu; **Edit Map Item Tables** opens Advanced > Item Tables ([random groups](random-groups.md)) over the dialog, whose OK or Cancel comes back to it |
| Use Custom Item Table | its own sets: each a list of item id and chance | the list and buttons below |

The custom sets are World Editor's `[ItemTable]` control at `DropTable_Pos` and `DropTable_Size` of
`[UnitPropertiesDialog]` (`[DoodadPropsDialog]`): the list at its left, New Set, Delete Set, New Item, Delete Item and
Edit Item down its right edge with the dialog's own texts (`WESTRING_UPROPS_DROPTABLE_NEWSET` ... `_EDITITEM`, not
the Item Tables dialog's `WESTRING_ITEMTABLE_CM_*`). The code is shared with Item Tables: `Ed_TbItemList` in
`games/warcraft-3/editor/ed_tables_items.c` draws a list over a `w3iItemTable_t` with its caller's texts and choice.
The dialog edits a copy of the record's sets as such a table (`Ed_ObjEditSets` in `ed_objprops.c`: `war3map.w3i`'s
item is chance then id, `war3mapUnits.doo`'s id then chance) and writes it back at OK (`Ed_ObjKeepSets`); the record
is then one edit (`CMD_MODIFY`) as every field of the dialog, and an OK that writes the same bytes is none.

A list line is a set (`WESTRING_UPROPS_DROPTABLE_ITEMSET` and its number), then its items, the name at the left and
the chance in a column at the right; a name the list cuts shows whole as a tooltip. Names are the Unit palette's
(`ed_drops.c`'s `Ed_DropName`), an id no table lists shows as its four characters.

## The item chooser

New Item and Edit Item open `[UnitItemDialog]` with a chance field (what the set's items leave of 100 for a new one).
For items the chooser has World Editor's two choices:

| Choice | Parts | What OK gives |
|---|---|---|
| Any (`WESTRING_ANY`) | `AnyRadio`, `LevelMenu` (Any Level, then Level 0 up to the data's highest `ItemData.slk` `Level`), `ClassMenu` (Any Class and the seven classes of the Unit palette) | the random item id `Ed_RandItem` makes: `Y`, the class letter (`Y` any, `i` Permanent to `o` Miscellaneous), `I`, the level digit (`/` any), which `war3map.j`'s `ChooseRandomItemEx` reads (`w3_jassgen_tables.c`) |
| Item (`WESTRING_ITEM`) | `ItemRadio`, `AnyYInc` under Any, over the list from `PalWithAny_Pos` | the item chosen in the list (a click in it chooses Item) |

The same chooser serves Item Tables and an item position of a random group's set. Opened on a random item it starts
on Any with its level and class. The editor's font is wider than World Editor's: the menus, the buttons of the item
list and Edit Map Item Tables are at least their texts wide, and a menu pushes the next one right by the file's gap.

## Not built

- Where 1.29.2 puts Item and the list under Any is its code's: the file's `ItemRadio_Pos` (10, 32) lies on
  `AnyRadio_Pos` (10, 31). The editor moves Item `AnyYInc` lower and the list `AnyYInc` under `PalWithAny_Pos`; not
  compared by shot. `DlgLarge_Size` is not used: the chooser grows only as wide as its Any row needs.
- The chooser's list has no race, level or class menus of its own (World Editor's is its Unit palette), and no "any
  level" random unit (`YYU1`) for a unit position.
- Redistribute Chances (`WESTRING_ITEMTABLE_CM_REDISTCHANCES`) and Total Chance (`WESTRING_UPROPS_DROPTABLE_TOTCHANCE`).

## Tests

`games/warcraft-3/tests/test_editor_drops.c`, by mouse and keyboard on The Frozen Throne's pathing map, whose footman
drops from two sets of its own: New Set, New Item with Any, Level 2 and Permanent, a second New Item of Rune at a
typed 25%, Delete Set; OK is one edit, undo puts the sets back, and the saved map reads back with the new ones. A
second test opens Edit Map Item Tables from Use Item Table From Map and comes back. `test_editor_tables.c` checks the
chance column in the Item Tables dialog.
