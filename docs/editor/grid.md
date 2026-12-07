# Grid, camera bounds and the map's border

Part of the [map editor](../editor.md): the [shell](shell.md)'s View menu and viewport.

Nothing in the viewport showed the terrain's tiles, the cells buildings stand on, or where the playable area ends:
the map ended in black. Three things do now (`ed_grid.c`).

- **View > Grid** (`WESTRING_MENU_GRID`) with None, Large, Medium and Small (`WESTRING_MENU_GRID_NONE`, `_LARGE`,
  `_MEDIUM`, `_SMALL`) draws lines on the ground every 512, 128 or 32 world units. World Editor's own command list
  names the three "chunks", "cells" and "pathing" (`WESTRING_WECOMMAND_TOGGLE_SHOWGRID_CHUNKS`, `_CELLS`, `_PATHING`):
  a terrain tile is 128 units and a pathing cell 32, which is the grid buildings snap to; that a chunk is four tiles is
  from memory of World Editor, not from its data. Lines nearer each other than 24 pixels at the camera's target are
  too fine to read, so the next coarser grid is drawn instead (Small from far away shows the medium grid).
- **The border.** The tiles outside the playable area (`war3map.w3i`'s margins: left, right, bottom, top) are shaded
  in `[WorldEditColors] MapSizeDlg_BorderOverlay` of `UI\WorldEditData.txt`, the colour World Editor's Map Size
  dialog gives them, and the playable area is outlined in the same colour without its transparency. Always on.
- **View > Camera Bounds** (`WESTRING_MENU_CAMERABOUNDS`) outlines the camera's rectangle (`war3map.w3i`'s first two
  camera points: left, bottom, right, top) in `MapSizeDlg_CameraBounds`.

Everything is drawn on the ground in pieces one tile long: the ground between two tile lines is straight along a
line that runs with the grid, so the lines follow hills and cliffs. The shade is cut into pieces four tiles a side.
It reaches 5000 units from the camera's target, or three camera distances when that is less.

**TODO, not compared with World Editor 1.29.2:**

- The grid's colours are World Editor's preferences (`WESTRING_LARGEGRIDCOLOR`, `WESTRING_MEDIUMGRIDCOLOR`,
  `WESTRING_SMALLGRIDCOLOR`), whose defaults are not in its data files. Here the lines are white, fainter the finer
  the grid.
- World Editor's Grid is a submenu; Nuklear has none, so the four choices are rows under the title.
- Neither item has a key yet. The choice is the editor's for as long as it runs and is not saved.
- That World Editor shades the border in the viewport is from memory of it (the usability audit's item 20); the
  colour is the one its data gives the same border in the Map Size dialog.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_grid.c`, `ed_grid.h` | The texts (`Ed_LoadGrid`), the View menu's rows (`Ed_GridMenu`), the drawing (`Ed_DrawGrid`), `Ed_SetGrid` and what the last frame drew (`Ed_GridDrawn`) for the tests |
| `ed_view.c` | `Ed_DrawOverlays` draws it first, under the pathing view and the regions; `Ed_GroundQuad`, a tinted rectangle on the ground |
| `ed_ui.c` | `Ed_ViewMenu` calls `Ed_GridMenu`; the View menu's height counts `ED_GRID_ROWS` |
| `ed_props_data.c` | `edp.border`, `edp.camera`: the two colours, read for the Map Size dialog |

**Checks.** `editor.grid_and_bounds_follow_the_view_menu_and_the_border_is_shaded`
(`games/warcraft-3/tests/test_editor_grid.c`, both editions' fixtures) on the pathing map with margins and camera
bounds of the test's own: the border's eight shaded pieces and the playable area's outline without a grid; the View
menu's texts; Medium by a click draws nine lines each way, tile by tile; Camera Bounds by a click adds the camera's
rectangle; Small draws the medium grid from far and its own 66 lines near the ground; Large six lines; None none.
