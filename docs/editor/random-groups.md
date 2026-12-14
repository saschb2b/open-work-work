# Random Groups and Item Tables

Part of the [map editor](../editor.md), milestone M4: map properties (begun), beside [Scenario](scenario.md).

The Advanced menu's Random Groups (`WESTRING_MENU_RANDOMGROUPS`) and Item Tables (`WESTRING_MENU_ITEMTABLES`) open
World Editor 1.29.2's two dialogs on the tables at the end of `war3map.w3i`. Like the Scenario dialog they work on
copies of the map's files (`edCopies_t`); Cancel drops them, OK rewrites `war3map.j`'s World Editor parts
([the map script](map-script.md)) and makes one undoable edit (`CMD_PROPS`) named `WESTRING_RANDOMGROUPS` or
`WESTRING_ITEMTABLES`; an unchanged OK makes none. The code is `games/warcraft-3/editor/ed_tables.c` (the data, the
Random Groups dialog, the frame), `ed_tables_set.c` (the dialogs over it) and `ed_tables_items.c` (Item Tables).

## What the tables are

| Table | In `war3map.w3i` | What the game does with it |
|---|---|---|
| Random group | `unitTables`: number, name, positions (columns, each of units 0, buildings 1 or items 2), sets (rows: a chance and one object id a position, 0 for none) | `InitRandomGroups` picks one set a group by the chances at map start and keeps its objects in `gg_rg_NNN`; a placed unit "from a random group" (`war3mapUnits.doo` random 1) becomes the object of its position |
| Item table | `itemTables` (format 25 on, The Frozen Throne's): number, name, sets, each a list of item id and chance | one function a table (`ItemTable000000_DropItems`), which a unit or destructible with "Use Item Table From Map" calls when it dies: for every set, one of its items or none by the chances |

A group is `gg_rg_` and its place among the map's groups, not its number; a placed unit names its group by number
(`w3_jassgen_units.c`). The tables are the last of the file and come in order (upgrades, techs, random groups, item
tables), so adding the first one writes the tables before it too (`hasUpg` ... `hasItems`). A Reign of Chaos map's
`war3map.w3i` (format 18) has no item tables: the menu item is grey there.

## The dialogs

| Part | Where it comes from |
|---|---|
| Random Groups | `[RandomGroupsDialog]`: `Dlg_Size`, the parts' `_Pos` and `_Size`, and the numbers that count from the dialog's edges: the lists end `ListBottom` above the lower edge and the sets `ListRight` before the right one, the buttons under them sit `BottomButtonsY` above the lower edge (the file's `CopySet_Pos` y of 255 is below the dialog), `PosLabelX` and `PosMenuX` count from the right edge; `NumColWidth` and `ChanceColWidth` are the set list's first two columns |
| A set, and the position types | `[RandomSetDialog]`: `Dlg_Size` and `TypesDlg_Size`, the chance field (`ChanceEdit_Pos`, `ChanceEditWidth`), a row a position from `RowBase_Pos`, `ChanceEditYOffset` lower under a chance field, `RowH` apart; in a row `Label`, `EditButton`, `Image`, `Name`, or `TypesLabel` and `TypesMenu` |
| Item Tables | `[ItemTablesDialog]` (the list of tables, the name, `ItemTable_Pos` and `_Size`) and `[ItemTable]` (the table's list and its five buttons, the list taking the width the buttons leave) |
| The object chooser | `[UnitItemDialog]`: `Dlg_Size`, the list from `Pal_Pos` to `PalRight` and `PalBottom` before the edges, the chance field (`ChanceLabel`, `ChanceEdit`, `ChancePctLabel`) that moves the list `ChanceYInc` down |
| Texts | `WESTRING_RG_*`, `WESTRING_RGTYPE_*`, `WESTRING_RS_*`, `WESTRING_ITEMTABLES_*`, `WESTRING_ITEMTABLE_CM_*`, `WESTRING_UE_CHOOSEUNIT`, `WESTRING_CHOOSEITEM`, `WESTRING_NONE` |
| Objects | the Unit palette's units, buildings, heroes and items of the map's edition, the map's own with them ([units and items](units-and-items.md)); an id no table lists shows as its four characters |

Ten positions fit the set dialog: `RowBase_Pos` 5, `ChanceEditYOffset` 25 and ten rows of `RowH` 22 end at 250, two
above the OK button of a 275 high dialog. The Positions menu offers that many.

**Random Groups.** The groups by name; Add Group makes one of a single position of units, named
`WESTRING_RG_UNTITLEDGROUP`, numbered after the map's highest; the name field renames the chosen one. Positions sets
how many positions it has (new ones are units, empty in every set). Edit Types opens the types dialog: a menu a
position, and a position whose type changes loses its objects, which were of the other type. The set list shows a
line a set: its number, chance and each position's object. Add Set opens the set dialog with the chance the group's
sets leave of 100; Edit Set opens it on the chosen set; each position's Edit opens the chooser on that position's
type, where nothing is a choice too. Delete Set and Copy Set work on the chosen set.

**Item Tables.** The tables by name, Add Table (`WESTRING_ITEMTABLES_UNTITLEDTABLE`) and Delete Table, the name
field, and the chosen table as the properties dialogs list a custom one: a line a set, its items under it with their
chances. New Set and Delete Set; New Item opens the chooser on the items with a chance field (what the set's items
leave of 100) and adds what it returns to the chosen set; Edit Item opens it on the chosen item; Delete Item. The list
and its buttons are the ones a placed object's own sets use ([creep drops](creep-drops.md)), the chances in a column
of their own. Opened from a properties dialog's Edit Map Item Tables, OK and Cancel go back to that dialog.

## What a placed object holds a table by

A group or table in use is kept: Delete Group, Edit Types and positions below the highest one taken are not offered
while a placed unit is "from" the group (`random` 1 with the group's number), nor Delete Table while a placed unit or
destructible drops from the table (`dropTable`).

## Not built

- World Editor asks before it deletes a group or table in use, or changes a position's type, and then resets the
  placed objects (`WESTRING_RG_CONFIRM_DELETEGROUP`, `_DELETEPOS`, `_CHANGETYPE1`,
  `WESTRING_ITEMTABLES_CONFIRM_DELETETABLE`); the editor does not offer those edits.
- World Editor's chooser is its Unit palette with the race, level and class menus. The editor's is a list by name,
  with Any (a random item by level and class, [creep drops](creep-drops.md#the-item-chooser)) over it for items; a
  unit position's "any level" random type (`YYU1` and such) is kept and shown by its id.
- Edit Types (`WESTRING_RG_EDITTYPES`) has no part in `[RandomGroupsDialog]`; it stands after the name field. Where
  1.29.2 puts it, how many positions its menu offers, a new set's starting chance and the item table's
  Redistribute Chances (`WESTRING_ITEMTABLE_CM_REDISTCHANCES`) are not compared with the original.
- The set list's columns share the list's width; World Editor's can be dragged wider.

## Tests

`games/warcraft-3/tests/test_editor_tables.c`, by mouse and keyboard in both editions on fixture data that sizes the
dialogs unlike retail: a group built from Add Group to its name, positions, types, sets and objects, then OK, undo
(the saved map is the map as read), redo and the saved map read back through the codec; a group in a placed unit's
use keeps Delete Group and Edit Types grey; Item Tables from Add Table to an item's chance, saved and read back; and
on a map whose `war3map.j` World Editor wrote, OK adds the group's array, `InitRandomGroups` and main's call of it,
which undo takes back.
