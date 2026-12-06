# View Selection

Part of the [map editor](../editor.md): the [shell](shell.md)'s Edit menu.

**Edit > View Selection** (`WESTRING_MENU_VIEWSELECTION`, "Auswahl ansehen" in the German 1.29.2; Home) moves the
view to what is selected, wherever on the map the view was.

| Selected | The view |
|---|---|
| A doodad, destructable, unit, item or start location | Its position in the middle, at the zoom the view has |
| A camera | Its target in the middle, at the zoom the view has |
| A region | Its middle in the middle, at the distance from which all of it shows |
| Nothing | The item is greyed and the key does nothing |

- **A region's distance.** `Ed_FitDistance` takes the circle around the region's rectangle, so the answer holds
  however a camera turned the view: across the window the circle's diameter must fit the view's width at the target,
  up the window the view's height stretched by the camera's slant (the cosine of its pitch). `ED_VIEWSEL_MARGIN`
  (1.25) times that leaves room for the palette and the bars, which lie over the map's edges; the result stays
  inside the wheel's zoom (`Ed_ClampZoom`). The same region gives the same distance from far out and from close in.
- **The key** shows as World Editor names it, `WESTRING_HOTKEY_HOME` ("POS1"). It is a plain key, so the script
  window's text keeps it while it is typed into, and a dialog's field has it as the start of the line. **TODO:**
  World Editor 1.29.2's keys are in `World Editor.exe`, not in its data files, and its menus cannot be read here (the
  install's World Editor stops at its licence dialog); Home is this editor's choice for World Editor's command, not
  compared. A plain letter was not taken: World Editor gives most of them to its View and Layer menus.
- **In a script.** `ed_key Home` after a click or a palette list's click selected something
  ([scripted control](scripted-control.md)); `ed_state`'s `selected=` says what.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_viewsel.c`, `ed_viewsel.h` | `Ed_CmdViewSelection`, `Ed_FitDistance`, the key |
| `ed_ui.c` | The Edit menu's row (`ed_edit_items`), the key's name in `Ed_ItemText` |
| `ed_view.c` | `Ed_ClampZoom`, which the wheel uses too |

- **Checks.** `editor.view_selection_brings_the_selection_into_view` (`test_editor_viewsel.c`,
  `make test-commands`), on the pathing map of each edition: the Edit menu shows each edition's text and key; a
  click on the item brings a selected unit to the view's target, the distance kept; Home brings a region to the
  middle at one distance from 4000 units and from 400, its four corners inside the window, also in a view turned
  30 degrees; a camera comes by its target; with nothing selected the key moves nothing and the item is greyed.
