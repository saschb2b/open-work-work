# Selection

Part of the [map editor](../editor.md).

What is selected and how the viewport shows it. A left press on a placed doodad, destructable, unit or item selects
it ([placement](placement.md)); a region or a camera is selected in its palette or on the map
([regions and cameras](regions-and-cameras.md)). Escape selects nothing.

![A selected tree at the edge of a forest on Echo Isles: a white box stands on the tree's foot, over its crown](../images/editor-selection-box.jpg)

| What is selected | How it shows |
|---|---|
| A doodad, destructable, unit or item drawn as its model | The game's selection circle on the ground (`RF_SELECTED`, [models](models.md)) and a white box over the map |
| One without a model | Its marker white and half again as large (`ed_view.c`) |
| A region | Its outline white and twice as thick |
| A camera | Its line and marker white |

- **The box.** The selection circle lies on the ground, where a tree's crown, a building or a neighbour hides it:
  a selected tree showed nothing at all. The box is an overlay, drawn after the map with the other overlays
  (`Ed_DrawSelection`, called by `ed_view.c`'s `Ed_DrawOverlays`), so nothing hides it. It is a square as wide as the
  object's selection circle is on the screen (the longest of the radius's three axes as projected, so it holds under
  any view angle), at least 16 pixels (`ED_SEL_MIN` each way), standing on the point the object stands on; its line
  is 2 pixels (`ED_SEL_LINE`) and white, as the selected marker and region are.
- **Why the circle's size and not the model's.** The renderer hands the editor no model bounds
  (`modelInfo_t` has sequences, cameras and textures), so the box takes the radius the selection circle is drawn
  with (`edModel_t.radius`, `W3_SelectionRadius`). A tall tree stands taller than its box.
- **TODO:** how World Editor 1.29.2 marks a selected doodad is in its code, not in its data
  (`UI\WorldEditData.txt`'s `[WorldEditColors]` has no selection colour), and has not been measured on the retail
  editor; the box is this editor's own until it has.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_select.c`, `ed_select.h` | `Ed_DrawSelection`: the selected doodad's or unit's box; `ED_SEL_MIN`, `ED_SEL_LINE` |
| `ed_view.c` | The overlays' order: pathing, regions, markers, the palettes' marks, the selection box, the brush, the placing previews |
| `ed_models.c` | `RF_SELECTED` on the selected placement's entity: the circle on the ground |

- **Checks.** `editor_select.a_selected_object_shows_a_box_over_the_map` (`test_editor_select.c`, in
  `make test-commands`; alone: `tools/oww.py test commands 'editor_select.*'`), by mouse on the pathing map of each
  edition: no box with nothing selected, a click on a destructable's model draws a square outline of at least 16
  pixels that stands on its position while its circle stays, a click on a unit moves the box there, Escape takes it
  away, and none of it is an edit.
