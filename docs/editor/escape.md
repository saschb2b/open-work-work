# Escape, pop-ups and the overwrite question

Part of the [map editor](../editor.md): behaviour of the [shell](shell.md)'s menus and dialogs that World Editor
1.29.2 gets from Windows, whose menus and dialogs it is made of. The editor draws its own with Nuklear, so it has
to do each of them itself.

## Escape

| What is open | What Escape does |
|---|---|
| A menu (the menu bar's, the Object Editor's Edit menu), a drop-down, a context menu | Closes it, and nothing else: a dialog under it stays, the chosen brush or object stays |
| A dialog with Cancel | Cancel: the same code as a click on the button, so what the dialog changed is dropped the same way. Choose Color is back in Region Properties |
| A dialog with OK alone (ScriptErrorDialog, the GUI-trigger warning) | OK, as in a Windows message box with one button |
| The question before Save As replaces a file | No ([below](#save-as-onto-a-file-that-exists)) |
| A question with Yes and No alone (the revert question of Modify Tileset) | Nothing, as in a Windows message box without Cancel |
| The script window, with no menu and no dialog | Closes it ([Script](script.md)); the selection and the chosen brush stay |
| Nothing | The viewport's own: the selection, the chosen brush, the chosen object and the Region palette's Add go down |

The key arrives between two frames (`Ed_Event`); `Ed_EscapeKey` decides from the last frame's windows whom it is
for, and the next frame answers: every open menu, drop-down and context menu calls `Ed_EscapePopup`, and `Ed_Buttons`,
which draws every dialog's buttons, presses Cancel (or the only button). An Escape nothing answered is dropped at the
frame's end. A new pop-up needs the one line `Ed_EscapePopup();` after its `nk_*_begin`; a new dialog needs nothing
as long as its buttons are `Ed_Buttons`'.

## A press outside an open drop-down

With an object chosen in the Unit or Doodad palette, a left press on the map places it. A press on a window part
never reaches the map (`Ed_OverUI` looks at every window and open pop-up of the last frame). One press did: with a
palette's drop-down open, a press on the map closed the drop-down and also placed the object. Aiming at an entry of
the Unit palette's player menu and missing below the palette window put a unit there. Windows' drop-down list holds
the mouse while it is open, so the press that closes it goes nowhere else; `Ed_DropDownTakes` does the same.

Below the palette window is the map: with no drop-down open, a click there places the chosen object, as a click
anywhere else on the map does. The palette windows end where their lists end (the Unit palette at 9 lines of icons),
not at the window's bottom.

**TODO:** not compared with World Editor 1.29.2. An open menu still lets the press through to the map, as Windows
replays the press that dismisses a menu.

## Save As onto a file that exists

World Editor saves through Windows' file dialog, which asks before it hands back the name of a file that exists.
The editor's Save As is a `[StringDialog]`, so it asks itself, with World Editor's own text for the question:
`WESTRING_WARNING_OVERWRITEFILE` ("The file '%s' already exists.|n|nReplace this file?"), a line for each `|n`, the
`%s` the path as typed, under World Editor's name with Yes and No.

- **Yes** saves, and what waited for the save (Open, New Map, Exit after the save-changes question) goes on.
- **No**, or Escape, is back in Save As with the name as typed. Nothing is written.
- It asks for the document's own file too, as Windows' dialog does. **Save (Ctrl+S) never asks**: it writes the map's
  own file in place, as World Editor's (owner decision, 2026-12-06: [scripted control](scripted-control.md));
  test-play's copy in
  `Maps\Test` does not ask either.
- A script answers it as it answers the save-changes question: `ed_state` shows `dialog=` with the editor's name
  while it is up, and `ed_click` on Yes or No, or `ed_key Escape`, answers.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_escape.c`, `ed_escape.h` | `Ed_EscapeKey`, `Ed_EscapePopup`, `Ed_Escaped`, `Ed_EscapeFrame`; `Ed_DropDownTakes` |
| `games/warcraft-3/editor/ed_overwrite.c`, `ed_overwrite.h` | `Ed_OverwriteAsk` (the file exists: `DLG_OVERWRITE`), `Ed_OverwriteFrame` |
| `games/warcraft-3/editor/ed_main.c` | `Ed_Event`: Escape first, then the dialogs, the shortcuts and the map |
| `games/warcraft-3/editor/ed_ui.c` | `Ed_Buttons` (Escape as Cancel), `Ed_SaveAsNow`, the menu bar's hook |

- **Checks** (`games/warcraft-3/tests/test_editor_escape.c`, `test_editor_overwrite.c`, both editions, keys and
  clicks as a script sends them): `editor.escape_closes_the_open_menu_and_cancels_each_dialog` (the File menu with a
  doodad selected, then Open, Save As, New Map, Map Properties, Scenario, Modify Tileset, Replace Tiles, Replace
  Cliff Type, Region and Camera Properties, the properties of a placed unit, Choose Color, Rename with a name typed,
  the Region palette's context menu, the save-changes question);
  `editor.escape_cancels_the_object_editors_value_and_new_object_dialogs` (777 typed over Hit Points: the value and
  the document unchanged; the window's Edit menu; a name typed for a new unit: none made);
  `editor.escape_closes_the_script_dialogs_that_have_ok_alone`;
  `editor.clicks_in_the_unit_palette_and_on_its_open_menu_stay_off_the_map` (clicks on the palette's title, edge and
  the strip under its list, Escape with the player menu open, a press below the window with it open, then a click
  there with it closed, which places); `editor.save_as_asks_before_it_replaces_a_file` (No, Escape and Yes, the file
  compared byte for byte after each).
