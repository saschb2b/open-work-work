# Trigger Editor: Variables

Part of the [map editor](../editor.md), milestone M6 (extending [the Trigger Editor](triggers.md)).

The Trigger Editor's Variables dialog (`[VariablesDialog]`) lets mapmakers create, edit and delete global `udg_*`
variables stored in `war3map.wtg`, with every change recorded as one undoable `CMD_TRIGGERS` edit and regenerated into
`war3map.j` on save.

## Dialogs and data

- **`[VariablesDialog]` toolbar:** Add Variable, Edit Variable and Delete Variable (`ToolBarIcon_SE_AddVariable`,
  `ToolBarIcon_SE_EditVariable`, `ToolBarIcon_SE_DeleteVariable` from `[WorldEditArt]` in `UI\WorldEditData.txt`, with
  `WESTRING_MENU_ADDVARIABLE`, `WESTRING_MENU_EDITVARIABLE`, `WESTRING_MENU_DELETEVARIABLE` tooltips). Clicking any
  column selects a variable row; Edit and Delete are greyed when nothing is selected.
- **`[VariableDialog]`:** placed pixel-for-pixel from `UI\WorldEditLayout.txt` (`Dlg_Size`, `NameEdit`, `TypeMenu`,
  `ArrayCheck`, `ArraySizeEdit`, `ValueButton`, `ClearButton`).
  - **Name:** validated as a JASS identifier (starts with an ASCII letter, letters/digits/underscores only, unique
    among the map's variables); invalid or duplicate names show `WESTRING_WARNING_VARIABLENAMEINVALID` on the status
    bar.
  - **Type:** populated from `[TriggerTypes]` of `UI\TriggerData.txt` in file order, filtered by edition version and
    the global-variable flag (field 1 == `1`), shown with each type's `WESTRING_TRIGTYPE_*` display name.
  - **Array & Size:** checkbox and size field (1 to 8192, enabled in The Frozen Throne `war3map.wtg` version 7).
  - **Initial Value & Clear Value:** text field for an initial value and `WESTRING_CLEARVALUE` to reset back to the
    type's default from `[TriggerTypeDefaults]`.
- **Uses:** a filter field, a Uses column, Find References, a rename that rewrites every use and World Editor's
  question before deleting a variable still in use ([Find References](trigger-references.md)).
- **Undo/Redo:** commits through `Ed_TrigCommit` with World Editor's `WESTRING_UNDO_VARIABLE_ADD`,
  `WESTRING_UNDO_VARIABLE_MODIFY` and `WESTRING_UNDO_VARIABLE_DELETE` names.
- **Context menu Escape:** pressing Escape while the Trigger Editor tree's right-click menu is open now dismisses the
  menu (`Ed_EscapePopup`) instead of closing the Trigger Editor window.

## Code and checks

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_trigvars.h`, `ed_trigvars.c` | `[VariablesDialog]` toolbar & selection, `[VariableDialog]` DDX layout, validation and commits |
| `games/warcraft-3/editor/ed_trigger.c`, `ed_trigger_ui.c` | Undo string keys, lifecycle hooks and `Ed_EscapePopup` in the tree context menu |

- **Checks:** `editor_variables.create_edit_delete_variables_and_escape_closes_context_menu`
  (`games/warcraft-3/tests/test_editor_variables.c`, run via `make test-commands`) exercises Escape on the tree context
  menu, invalid name rejection, creating, editing (array, size, clear value), deleting, undoing and saving to
  `war3map.j` in both Reign of Chaos and The Frozen Throne.
