# The toolbar's Selection Brush and module buttons

Part of the [map editor](../editor.md): the [shell](shell.md)'s toolbar. The first buttons (New, Open, Save, Undo,
Redo, Test Map) are on the shell's page.

The toolbar had six buttons. The Trigger Editor, the Sound Editor, the Object Editor and the Import Manager were
reached through the Module menu or a function key only, and nothing on the bars showed whether a brush was up.
`ed_tools.c` adds the buttons World Editor's data lists between Redo and Test Map, as far as the editor has what
they do.

| Button | Icon (`[WorldEditArt]` of `UI\WorldEditData.txt`) | Tooltip | A click |
|---|---|---|---|
| Selection Brush | `ToolBarIcon_Select` | `WESTRING_TOOLBAR_SELECT` | Puts down the brush, or the object or region a click would make; what is selected stays (Escape also clears the selection) |
| Terrain Editor | `ToolBarIcon_Module_Terrain` | `WESTRING_MODULE_TERRAIN` | Closes the script window: the map is the main window again |
| Trigger Editor | `ToolBarIcon_Module_Script` | `WESTRING_MODULE_SCRIPTS` | The Module menu's item (F4): the [script window](script.md), shown or hidden |
| Sound Editor | `ToolBarIcon_Module_Sound` | `WESTRING_MODULE_SOUND` | The Module menu's item (F5) |
| Object Editor | `ToolBarIcon_Module_ObjectEditor` | `WESTRING_MODULE_OBJEDIT` | The Module menu's item (F6) |
| Import Manager | `ToolBarIcon_Module_ImportManager` | `WESTRING_MODULE_IMPORT` | The Module menu's item (F12) |

- **The marked button.** `[WorldEditColors] SelectedButtonOverlay`, the colour over a chosen palette button, lies
  over the Selection Brush while no brush and no object to place is up, over the Terrain Editor while the map is
  the main window and over the Trigger Editor while the script is. A marked button is drawn whole even when a click
  on it would do nothing (the Terrain Editor with the map up).
- **A key the data lacks** is logged (`UI\WorldEditData.txt has no ... in [WorldEditArt]`) and its slot stays
  without an icon, as for the first six.
- **P switches the pathing view** (the View menu's Pathing toggle), and the View menu shows the key beside it. Plain
  P only: not with Ctrl or Alt, and not while the script window takes typing.

**TODO, not compared with World Editor 1.29.2:**

- Its toolbar's order is its code's; this is the order of the keys in `[WorldEditArt]`. Its buttons for the
  Campaign Editor, the AI Editor and the Object Manager (`ToolBarIcon_Module_Campaign`, `_AIEditor`,
  `_ObjectManager`) are left out with those modules. Cut, Copy and Paste come with the clipboard.
- That World Editor marks the current module's button and the Selection Brush is from memory of it.
- P for the pathing view is from memory of World Editor, whose keys are in its program, not in its data files. The
  other View toggles (Doodads, Units, Regions, Cameras) have no key here: theirs are not known.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_tools.c`, `ed_tools.h` | The buttons' table (`ed_more`), their tooltips (`Ed_LoadTools`) and icons (`Ed_ToolsInit`), `Ed_ToolsMore` (the slots in the toolbar's row), `Ed_ToolsKey` and `Ed_ToolsViewKey` (P) |
| `ed_ui.c` | `Ed_ToolButton`, one toolbar button; `Ed_Toolbar` draws the new slots before the last gap and Test Map; `Ed_ViewMenu` has a key column |

**Checks.** `editor.toolbar_has_the_selection_brush_and_the_modules`
(`games/warcraft-3/tests/test_editor_tools.c`, both editions' fixtures, whose `[WorldEditArt]` names icons of their
own; The Frozen Throne's has none for the Import Manager): the order between Redo and Test Map, the marks without a
brush and with one, the Selection Brush putting the brush down and keeping the selection, the Trigger Editor's and
the Terrain Editor's buttons and their tooltips, P, Ctrl+P and the View menu's key.
