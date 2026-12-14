# When an edit ends the melee map

Part of the [map editor](../editor.md) and its [melee maps](melee.md). An edit that ends a melee map (custom forces,
a unit for a player, a trigger of the map's own) changes how the game plays it, and the editor said so only on the
status bar, cut at its width and gone with the next message.

**World Editor 1.29.2** stops the work with a message box: `WESTRING_WARNING_NOLONGERMELEE` ("This map is no longer
considered a melee map because") and every reason (`WESTRING_NOTMELEE_*`). **Beyond it**, the editor tells it
without stopping the work and makes it one click to take back, as Gmail's and Figma's toasts do after an action with
consequences. Decided with the game-design skill's `interface/guidance-and-feedback.md`: "undo beats confirm" (act
at once, offer the way back; Nielsen's user control and freedom), and feedback that carries the information.

| Part | What it does |
|---|---|
| The toast | World Editor's warning and the first reason, with **What changes?** and **Undo** (`WESTRING_TOOLBAR_UNDO`). It stays 12 seconds (`EDP_TOAST_ACT_MS`), longer while the pointer is on it, and goes as soon as the map moves on from that edit (another edit, its Undo by Ctrl+Z, another map's tab): its Undo would then take back something else |
| What changes? | World Editor's message box as a dialog: the warning, every reason, then what the game does with a map that is no melee map: with the Default game data set it plays with the Custom data instead of the Melee data (`G_MapGameDataSet`), and with custom forces the lobby lists the players under the map's forces and keeps its teams (`GameSetup_GroupsByForce`). OK, and Undo while the edit is still the last one |
| The Inspector | Map Overview's verdict: "Melee Map: Yes", or "Melee Map: No, because" the first reason and how many more, with What changes? beside it, for as long as the map is no melee map |

A map opened as a custom map shows the same line and dialog without Undo; a map whose `war3map.w3i` the rule does
not predict and that nothing was done to shows its flag's word alone ([melee maps](melee.md#in-the-editor)).

**Toasts with buttons** are the platform's (`editor/edp_ui.c`): `Edp_ToastAction` takes a message, up to two buttons
and a callback, and returns an id its owner dismisses it by (`Edp_ToastDismiss`) once the buttons no longer apply.
A pressed toast goes before its callback runs. A passive toast still never takes the keyboard from the editor; one
with buttons takes input only while the pointer is on it.

**Toasts and Nuklear's window stack.** A toast is a Nuklear window on top of the stack, and Nuklear makes the
window that was on top read-only whenever another one is made on top (`nk_insert_window`); the editor's dialogs rely
on that to keep the typing from the window under them. With toasts on top, that flag landed on a toast: a dialog
opened over a toast left the Trigger Editor's script typing along, a click on the menu bar while a toast was up left
it read-only for good once the toast went (the top window is never activated by a click), and a dialog that closed
handed the focus to the toast (`nk_remove_window`). `Edp_ToastUnblock` puts the flag and the focus where they belong
each frame (from `Edp_ToastDraw`, from `Ed_WorkspaceDrawOverlays` while a dialog is up, and before each frame's input,
`Edp_ToastSettle` from `ed_main.c`). The editor tests that caught each case: `editor.the_number_pad_nudges_the_selection`
(menu bar), `editor.script_is_typed_undone_and_saved_as_maptool_saves_it` (dialog over a toast),
`editor.object_editor_names_a_fields_limits_and_edits_without_them` (focus after a dialog).

**A window over a toast ends its question.** A click on a pane under the toasts (a dock tab) puts that pane on top of
the stack (`nk_begin`'s "activate window if clicked"), over the toasts: the melee toast stayed half hidden under the
right dock with its Undo until it timed out. `Edp_ToastCovered` dismisses a toast with buttons once a window begun
this frame overlaps it from above: the user went on working there, and the warning stays in the status bar and the
Inspector, with Ctrl+Z for the edit. A toast without buttons stays under and runs out. Raising the toasts back on top
(`nk_window_set_focus`) was tried and is wrong: a window on top takes every click at its place whatever its flags
(`nk_begin` looks for any window under the pointer, `NK_WINDOW_NO_INPUT` included), and the pointer on a toast
pauses it. A "Saved map" toast ate the click on the Trigger Editor's script
(`editor.scripts_drive_the_editor_through_com_cmdfile`), and the melee toast over the Trigger Editor broke
`editor.script_of_a_map_with_gui_triggers_warns_once` and
`editor.triggers_variables_and_custom_script_code_go_into_the_saved_script`. Toasts draw only while no dialog is up
(`ed_workspace.c`), so a dialog never ends one. Scripted runs found it: [scripted control](scripted-control.md)
clicks take window pixels (`ed_state` gives `window=` and `scale=`), and a run that times out at once usually found a
stale `editor-bridge` folder in its home.

The texts the editor adds (What changes?, because, the two lines about the game) are English: World Editor's strings
have none for them. They are `ED_MELEE_*` in `games/warcraft-3/editor/ed_meleetoast.h`.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_meleetoast.c`, `ed_meleetoast.h` | `Ed_MeleeEnded` (the toast, from `Ed_MeleeSync`), `Ed_MeleeFrame` (dismissed once the revision moved), `Ed_MeleeWhyFrame` (`DLG_MELEE`), `Ed_MeleeInspect` (the Inspector's line) |
| `games/warcraft-3/editor/ed_melee.c` | `Ed_MeleeText` (World Editor's texts) and `Ed_MeleeWhy` (the rule's reasons, judged once per revision) |
| `editor/edp_ui.c`, `edp_ui.h` | `Edp_ToastAction`, `Edp_ToastDismiss`, `Edp_ToastShown`: toasts with buttons; `Edp_ToastSettle` and the static `Edp_ToastUnblock` and `Edp_ToastCovered`: the window stack around the toasts |

- **Checks.** In `make test-commands`: `editor_melee_toast.says_why_and_undoes_by_click`
  (`games/warcraft-3/tests/test_editor_melee_toast.c`, both editions) makes a new map, sets custom forces through
  Scenario > Force Properties, sees the toast and the Inspector's line, clicks the toast's Undo (a melee map again,
  toast and line gone), makes the edit again and clicks What changes? (the dialog with every reason and the game's
  lines; the toast gone), clicks the dialog's Undo, makes it a third time to see Ctrl+Z take the toast away, and a
  fourth time to click the Palette tab, whose pane comes over the toast and ends it while the edit stays.
  `editor_toast_actions.ids_dismiss_and_lifetime` (`test_editor_toast_actions.c`) checks the platform's ids,
  dismissal and lifetimes.
