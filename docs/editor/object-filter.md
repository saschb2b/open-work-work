# Object Editor: the field filter, changed values and edit names

Part of the [map editor](../editor.md), milestone [M4: map properties and object data (begun)](map-properties.md);
the window itself is the [Object Editor](object-editor.md)'s page. Issue #546 asked for these after an audit of the
editor by map-maker personas: a unit has about 270 fields, a changed one was purple text and nothing else, Undo said
"Undo Object Editor", and a requirement read `hbar,hcas`.

**This goes beyond World Editor 1.29.2**, which has none of it. Its labels, categories, names and icon still come
from its data; the editor's own texts are in `UI\OpenWorkWorkEditStrings.txt` (`OWWSTRING_OE_*`). The design follows
the game-design skill's interface pages: a long flat list is cut down by what the user types (`interface.md`, Hick's
law), and a changed value is never marked by colour alone (`accessibility.md`): it gets a bar and a button too. The
row marks follow Unity's Inspector (the bar at the left) and Unreal Engine 5's Details panel (the reset arrow at the
right).

| Part | Where it comes from |
|---|---|
| The filter's hint, the two switches, "no match", the Edit menu's item | `OWWSTRING_OE_FILTER`, `_MODIFIEDONLY`, `_TREEMODIFIED`, `_NOMATCH`, `_FILTERMENU` |
| An edit's name | `OWWSTRING_OE_UNDO_FIELD` (`%s: %s %s -> %s`: object, field, was, now), `OWWSTRING_OE_UNDO_OBJECT` (`%s: %s`: the Edit menu's item, object) |
| The reset button's icon and tooltip | `[WorldEditArt]` `ToolBarIcon_Undo` of `UI\WorldEditData.txt` (World Editor's own Undo); `WESTRING_MENU_OE_RESETFIELD` |
| The names in an id list | each id's object as the tree names it (`Ed_ObjName`: the map's name, the tables', the editor suffix) |
| Common fields | `[Common]` in `UI\OpenWorkWorkCommonFields.txt`, keyed by each tab's map file name |

## The filter

At metadata load, `Ed_ObjPinFields` moves the listed ids to the front of the tab's sorted field indices.
For units this puts Name, Gold Cost and Abilities near the top. Each eligible row occurs once, the remaining
fields stay in localized order, and keyboard navigation follows that same list. A field absent from the
edition or inapplicable to the selected object takes no space. Levels still form their own groups.

- **The row above the field list**: the tree's switch "Modified objects" over the tree's width, then the filter's
  field, a button that empties it while it holds text, and the list's switch "Show only modified".
- **What it keeps.** Every word of the text, split at spaces, is in the row's label as the list shows it (the
  category, the level, an effect's name) or in its field id, whatever the case: `gold` keeps "Stats - Gold Cost",
  `stats gold` too, `ugol` its row. A text no row holds says so in the list. **TODO:** only ASCII letters lose
  their case, as Find's.
- **Ctrl+F** puts the keyboard into the filter whenever the Object Editor is open, also while another window is
  active, and selects the old text. Edit > Find, which searches the tree's object names, moved to **Ctrl+Shift+F**
  (Find Next stays Ctrl+G); both keys are this editor's choice, as the [Find page](object-find.md) says of all of
  them.
- **While the filter has the keyboard** its text takes letters, Delete, Backspace and Ctrl+A/C/V/X/Z/Y and the
  Ctrl+arrow and Home/End moves, so typing never edits or deletes an object. Up, Down and Enter still walk the rows it
  keeps and open the chosen field's value dialog; every other Ctrl key (Ctrl+Q, Ctrl+S) keeps its meaning.
- **Show only modified** keeps the rows whose value the map changes; **Modified objects** keeps, in the tree, the
  custom objects and the standard ones the map changes (a node without such an object is left out). Neither is
  saved; both start off when the editor starts.

### Nuklear and the keyboard

Two things in Nuklear decide where typed text goes, and both cost a failing test to find:

- Nuklear makes the window under a resting pointer the active one when no later window overlaps it, and only the
  topmost window takes input: every other window is drawn `NK_WINDOW_ROM`. With the pointer resting on the toolbar,
  the filter's field showed the caret and took no letter.
- So while the filter has the keyboard (or Ctrl+F is about to give it), `Ed_ObjFilterHold` calls
  `nk_window_set_focus(ed.nk, "objects")` before the window's `nk_begin`, every frame, as the dialogs do; the filter
  having the keyboard is `win->edit.active` with the field's own name, without asking whether the window is active.

## Changed values

- **A changed field's row** has a bar in the changed colour (the purple of its value) along its left edge and, in a
  last cell a row square, World Editor's Undo icon as a button that resets the field (one undoable edit, as Edit >
  Reset Field). An unchanged row keeps the cell empty, so the values of all rows line up.
- **An unchanged row leaves the reset cell undrawn.** `nk_spacing` in a row's last cell makes Nuklear begin a new
  row (it counts `(index + cols) / columns` rows), so every unchanged field took two rows and Up and Down scrolled the
  list to the wrong place (`Ed_ObjFieldReveal` counts a row high and a gap per row). The label keeps half the width,
  as Nuklear's two dynamic columns gave it; the reset cell comes out of the value's half.
- **A standard object the map changes** has the bar on its tree row too; custom objects are all under their own root.
- **The tree's marks** stand in a flat button a row square before the node's text; a click on the mark or the text
  opens or closes the node. The mark was Nuklear's selectable symbol with the text right-aligned in a cell measured
  by `Ed_TextWidth`, and Nuklear drew it over the first letter ("tandard Units"). A level's indent is the mark's cell
  and the gap after it, so a child's mark and an object's name stand under their node's name.

## Edit names

- **A field's edit** is named `Footman: Gold Cost 135 -> 100`: the object's name before the edit, the field's label
  without its category (`Level 2 - Damage` keeps its level), the value shown before and after (a choice's string, a
  bool's word, a list's names; cut to 40 bytes at a character's start). A field the tab's metadata does not list is
  named by its id.
- **A whole object's edit** is the Edit menu's item (1.29.2's strings) without its dots and the object:
  `New Custom Unit: Footman`, `Paste Unit: Footman`, `Delete Custom Unit: Guard`,
  `Reset Selected Unit To Defaults: Footman`.
- The name is made when the edit is done (`Ed_ObjUndoName`) and kept in the edit (`struct edObjCmd`'s `name`), so
  Undo and Redo show it as long as the history holds the edit. The Edit menu grows to its longest item
  (`Ed_MenuWidth`, at least `ED_POPUP_W`), as a Windows menu does; Nuklear cut a long item where the fixed width ended.
- `->`, not an arrow: the editor's font, Noto Sans with the glyph ranges `ed_main.c` loads, has no U+2192.

## Ids shown as names

Outside raw data a value holding object ids shows each by its object's name, joined by ", ", an unknown id as it
is; raw data shows the ids as stored. The metadata types that hold ids, read from 1.29.2's `UnitMetaData.slk`,
`AbilityMetaData.slk` and `UpgradeMetaData.slk`, and the tabs their ids are looked up in, in order (a custom object
of the map first, then the tables):

| Type | Tabs |
|---|---|
| `abilCode`, `abilityList`, `heroAbilityList` | Abilities |
| `buffList` | Buffs/Effects |
| `unitCode`, `unitList` | Units |
| `itemList` | Items |
| `upgradeCode`, `upgradeList` | Upgrades |
| `techList` | Units, Upgrades, Items |

Visible lists use the first image in each object's `Art` column, including map overrides. Icons take at most
half the value cell so the names still have room. Hover a clipped value for its text. Raw data and undo labels
skip texture lookups.

## Opening a field from elsewhere

`Ed_ObjEditField(id, level)` (`ed_object.h`) opens a value from another module, including a
[Ctrl+K search](search.md) for `footman gold`. After `Ed_ObjTab`, `Ed_ObjOpen` and `Ed_ObjSelect`, it scrolls
the list to the field of that id and opens its value dialog, as a double click on the row. It returns false, and opens
nothing, when no object is chosen, the tab has no such field, the field is not one the object shows (a unit field of
a building) or the level is not a row the list has: a plain field's row is 0, a field's columns and levels count from
1 up to `W3_ObjColumns` or `Ed_ObjLevels`.

| File | What it does |
|---|---|
| `games/warcraft-3/editor/ed_object_filter.c`, `.h` | The filter row, its keys, Ctrl+F, the two switches, the window held in front while typing, the texts |
| `games/warcraft-3/editor/ed_object_mark.c`, `.h` | The changed bar and the reset button with `ToolBarIcon_Undo` |
| `games/warcraft-3/editor/ed_object_undo.c`, `.h` | An edit's name, made around `Ed_ObjEdit` |
| `games/warcraft-3/editor/ed_object_names.c`, `.h` | The id types and an id list as names (`Ed_ObjValueText` calls it) |
| `games/warcraft-3/editor/ed_object_ui.c` | Hook lines: the row in `Ed_ObjFrame`, rows kept in `Ed_ObjRows`, the field cells, `Ed_ObjTreeRow`, `Ed_ObjEditField` |
| `games/warcraft-3/editor/ed_ui.c` | Hook lines: Ctrl+F after the menus, the edit's name in the Edit menu, `Ed_MenuWidth`, the icon at start |

- **Checks.** In `make test-commands`, each in both editions on the pathing maps:
  `editor.object_editor_filter_keeps_the_fields_whose_label_or_id_matches` (`test_editor_object_filter.c`: Ctrl+F
  from another window under the pointer, a label's word, a field id, Delete that deletes nothing, Down and Enter,
  no match, the field emptied), `editor.object_editor_marks_and_names_the_changed_values`
  (`test_editor_object_marks.c`: the reset button on the changed row alone, the edit's name with each edition's hit
  points, both switches, the reset as one edit Undo restores, `Ed_ObjEditField`'s dialog and its refusals, a
  deletion's name),
  `editor.object_editor_tree_marks_stand_before_their_text` (`test_editor_object_tree.c`: the triangle's centre
  more than half a row left of the text at every depth), `editor.object_editor_shows_object_ids_by_their_names`
  (`test_editor_object_names.c`: an upgrade's techList requirements as `Kaserne-R (Ost-R), Ritter-R`, raw data as
  `hXbl,hXca`). `editor.object_editor_edits_are_undoable_and_save_as_world_editor_does` clicks Undo by its name.
- `editor_field_search.common_fields_and_list_icons` checks that Hit Points precedes Defense Type exactly once,
  both requirements have distinct icons and raw view keeps the ids without icons in both editions.
- **Not yet.** Highlighting missing asset paths and retaining the filter and switches per tab or across starts.
