# Selection

Part of the [map editor](../editor.md).

What is selected, how the pointer and the Edit menu change it, what a move and a delete do to a selection of
several objects, and how the viewport shows it. A region or a camera is selected alone, in its palette or on the map
([regions and cameras](regions-and-cameras.md)); doodads, destructables, units and items can be selected together.

![Eighteen trees and a sheep on Echo Isles selected by one rectangle: a white box stands over each](../images/editor-selection-box.jpg)

## Selecting

With no brush and no palette object chosen, the left button on the map selects (`Ed_SelPress`):

| Input | What it does |
|---|---|
| A click on an object | Selects it alone |
| Shift and a click on an object | Adds it to the selection; on one that is selected, takes it out |
| A drag from bare ground | Draws a rectangle; let go, every doodad and unit of the shown layers whose position is inside is selected. With Shift they join the selection, without it they replace it. Under the Terrain palette it also selects the vertices inside, outlined on the ground, for Copy ([clipboard](clipboard.md)) |
| A click on bare ground | Selects nothing |
| A drag on a selected object | Moves the whole selection ([below](#moving-and-deleting-several)) |
| A double-click on an object | Its properties dialog ([object properties](object-properties.md)) |
| Edit > Select All (`WESTRING_MENU_SELECTALL`), Ctrl+A | Every doodad under the Doodad palette, every unit under the Unit palette, both under any other palette; hidden layers (View menu) are left out |
| Escape | Selects nothing |

- **The camera.** The right and the middle button pan. A left drag from bare ground panned before; it draws the
  rectangle now, as World Editor's selection brush does.
- **A rectangle or a click.** A press that lets go within 3 pixels (`ED_SEL_SLOP`) of where it went down is a click
  on bare ground. The rectangle takes an object by the point it stands on, not by its model: a tree is in when its
  foot is.
- **The set in code.** `ed.sel` still names one object, the selection's main one (the last clicked: Edit Properties
  and the Region and Camera palettes read it). Around it `ed_select.c` keeps a flag per doodad and per unit
  (`Ed_Selected`, `Ed_SelCount`). The flags stand only while `ed.sel` is one of them and the lists are as long as they
  were; code that sets `ed.sel` to another object, or to nothing, makes the selection that one object without
  knowing of the set, and every edit drops the flags (`Ed_SelStale` in `Ed_Apply`) because they name records by
  index.
- **World Editor.** The Edit menu's order (Undo, Redo, Cut, Copy, Paste, Clear, Select All, Select All Special, Edit
  Properties) is the order of `WESTRING_MENU_*` in `UI\WorldEditStrings.txt`; `WESTRING_WECOMMAND_*` names every
  command its Configure Controls dialog can bind (`Edit - Select All`, `Other - Select None`, `Selection - Move
  Left` ...), but the keys themselves are in its code. **TODO**, from memory of World Editor 1.29.2 and not measured
  on the retail editor: Ctrl+A for Select All (A is the letter the English string underlines), Shift adding to the
  selection, what Ctrl and Shift on a selected object do there (here Shift takes it out), and what Select All takes
  under each layer (under World Editor's Region and Camera palettes it would take those). Select All Special
  (`WESTRING_MENU_SELECTALL_SPECIAL`) is not built.

## Moving and deleting several

- **A drag** on a selected object moves every selected object by the same amount: the one under the pointer follows
  it on the ground and the others keep their place around it. Let go, the move is **one edit**: one Undo puts them
  all back. A selection of one is the single move it was (`Ed_Move`).
- **Delete** (Edit > Clear, the Delete key) removes every selected object as one edit; Undo brings them all back,
  selected again.
- **One edit of several** is `CMD_GROUP` (`ed_group.c`): a list of ordinary edits (`CMD_MOVE`, `CMD_DELETE`, later
  `CMD_PLACE`), each applied as it would be alone, with the pathing and shadows it rebuilds
  ([pathing](pathing.md), [shadows](shadows.md)) and a start location's player start. Redo runs them first to last,
  Undo last to first, so each finds the lists as it left them; a group of deletes is made from each layer's highest
  index down, so no delete moves a record a later one names. After either, the group's records that are in the map
  are the selection. The Edit menu names a group after its first edit (`WESTRING_UNDO_DELETE_DOODAD`, "Delete
  Doodads": World Editor's strings are plural already); a selection of doodads and units together takes the
  doodads' name.
- **Cost.** Deleting all 2,491 doodads of `(2)EchoIsles.w3x` takes 2.7 s in a debug build (each delete rebuilds its
  own pathing cells and shadows) and its Undo 0.4 s.

## How it shows

| What is selected | How it shows |
|---|---|
| A doodad, destructable, unit or item drawn as its model | The game's selection circle on the ground (`RF_SELECTED`, [models](models.md)) and a white box over the map |
| One without a model | Its marker white and half again as large (`ed_view.c`) |
| A region | Its outline white and twice as thick |
| A camera | Its line and marker white |
| A rectangle being dragged | A white outline, one pixel |

- **The box.** The selection circle lies on the ground, where a tree's crown, a building or a neighbour hides it:
  a selected tree showed nothing at all. The box is an overlay, drawn after the map with the other overlays
  (`Ed_DrawSelection`, called by `ed_view.c`'s `Ed_DrawOverlays`), so nothing hides it. It is a square as wide as the
  object's selection circle is on the screen (the longest of the radius's three axes as projected, so it holds under
  any view angle), at least 16 pixels (`ED_SEL_MIN` each way), standing on the point the object stands on; its line
  is 2 pixels (`ED_SEL_LINE`) and white, as the selected marker and region are. A frame draws at most 512 boxes
  (`ED_SEL_BOXES`, inside the overlay's vertex budget) of those in view; past that the circles and markers still
  show, logged once.
- **Why the circle's size and not the model's.** The renderer hands the editor no model bounds
  (`modelInfo_t` has sequences, cameras and textures), so the box takes the radius the selection circle is drawn
  with (`edModel_t.radius`, `W3_SelectionRadius`). A tall tree stands taller than its box.
- **TODO:** how World Editor 1.29.2 marks a selected doodad is in its code, not in its data
  (`UI\WorldEditData.txt`'s `[WorldEditColors]` has no selection colour), and has not been measured on the retail
  editor; the box is this editor's own until it has.

## Scripts

`ed_state` has `selected=layer:index` for the main object and `selection=N`, the number of selected doodads and
units ([scripted control](scripted-control.md)). A rectangle by script: `ed_move x y`, `ed_press`, `ed_move x y`,
`ed_release`; Shift: `ed_keydown shift` ... `ed_keyup shift`.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_select.c`, `ed_select.h` | The set (`Ed_Selected`, `Ed_SelCount`, `Ed_SelAdd`, `Ed_SelNone`, `Ed_SelStale`), the left button (`Ed_SelPress`, `Ed_SelDragTo`, `Ed_SelRelease`), Select All and Delete (`Ed_CmdSelectAll`, `Ed_SelDelete`), the boxes and the rectangle (`Ed_DrawSelection`) |
| `ed_group.c`, `ed_group.h` | `CMD_GROUP`: `Ed_GroupRun` applies and pushes several edits as one, `Ed_GroupApply` is its Undo and Redo |
| `ed_doc.c` | `Ed_Apply` and `Ed_Drop` hand a group to `ed_group.c`; `Ed_Apply` drops the set's flags |
| `ed_view.c` | The left button without a tool goes to `Ed_SelPress`, a drag's moves to `Ed_SelDragTo`, its end to `Ed_SelRelease`; the overlays' order: pathing, regions, markers, the palettes' marks, the selection, the brush, the placing previews |
| `ed_models.c` | `RF_SELECTED` on every selected placement's entity: the circle on the ground |
| `ed_ui.c` | Edit > Select All; Clear runs `Ed_SelDelete`; a group's name in Undo and Redo (`Ed_GroupNamed`) |

- **Checks** (`make test-commands`; alone: `tools/oww.py test commands 'editor_select.*'`, `'editor_multiselect.*'`),
  by mouse and keys on the pathing map of each edition.
  `editor_select.a_selected_object_shows_a_box_over_the_map` (`test_editor_select.c`): no box with nothing selected,
  a click on a destructable's model draws a square outline of at least 16 pixels that stands on its position while
  its circle stays, a click on a unit moves the box there, Escape takes it away, and none of it is an edit.
  `editor_multiselect.shift_a_rectangle_and_select_all_make_a_set_that_moves_and_deletes_as_one`
  (`test_editor_multiselect.c`): Shift and a click adds a second doodad and takes it out again; a left drag from
  bare ground over five of the six units selects exactly what stands in the rectangle and leaves the camera where
  it was; a drag on one of them moves all by the same amount as one edit, and one Undo puts them back with the
  pathing as it was; Delete removes them as one edit, Undo brings every record back selected, Redo removes them
  again; Select All from the Edit menu (the edition's `WESTRING_MENU_SELECTALL`) takes all eleven objects under the
  terrain palette, Ctrl+A the five doodads under the Doodad palette and the six units under the Unit palette.
