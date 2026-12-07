# The Object Editor's value dialog for a typed value

Part of the [map editor](../editor.md) and its [Object Editor](object-editor.md): what the value dialog does with a
field that is typed, a number or a text, as opposed to one chosen from a drop-down or ticked.

| What | How it is |
|---|---|
| The message line | `WESTRING_UE_ENTERNUMBER` or the tab's `WESTRING_*_ENTERSTRING`, at `[StringDialog]`'s `Msg_Pos`. The edit box is `MsgIncrement` below `Edit_Pos` and the dialog that much higher than `Dlg_Size`, as the layout file's own comment says ("Amount to move edit box down if there is message text") |
| The old value | Selected when the dialog opens, so typing replaces it and the arrow keys or a click keep it, as the first field of a Windows dialog |
| A number's limits | The field's `minVal` and `maxVal` from its `*MetaData.slk` (an upgrade effect's from `UpgradeEffectMetaData.slk`), drawn as `0 - 522` at the right of the message line; a side without a limit stays empty, a field with neither shows nothing. A limit that is no number (`TTName`, World Editor's own length for a text) is not shown and not applied |
| A number past a limit | OK or Return does not take it: the limit goes into the field, selected, and the dialog stays. OK again takes it; another number can be typed over it |

Before, the edit box lay on the message line and hid it, the caret stood before the old value (typing 300 over 270
made 300270), and a number past a limit was cut after the dialog had closed, with nothing said (300270 became 522).

## What is World Editor's and what is not

- The message line and `MsgIncrement` are World Editor's data.
- The selected old value is the Windows dialog convention; it is not measured in World Editor 1.29.2.
- **The limits beside the message are an improvement on World Editor 1.29.2**, whose dialog does not show them. They
  are numbers from the metadata with a hyphen between, so no text of the editor's own.
- **TODO:** whether World Editor 1.29.2 corrects a number in the field, refuses it or clamps it without a sign is
  not compared. Holding Shift to enter a number past the limits, as World Editor allows, is not built here.

## How it is built

`Ed_ObjLimits` and `Ed_ObjWithin` (`ed_object.c`) give a field's limits and a typed text as the number the field
takes, with whether a limit cut it (`edObjFit_t`); `Ed_ObjSetField` uses the same function, so a value set any other
way is clamped as before. `Ed_ObjFieldDialog` (`ed_object_ui.c`) asks `Ed_ObjWithin` on OK. `Ed_ObjTextField` selects
the text in the frame it takes the keyboard: Nuklear keeps the selection of the active field in the window
(`win->edit.sel_start`, `sel_end`, `cursor`, counted in glyphs), set right after `nk_edit_focus`. New Object's name
and Find's text use the same field and open selected too.

## Checks

`tools/oww.py test commands 'editor.the_value_dialog*'` (`test_editor_objvalue.c`), in Reign of Chaos and The Frozen
Throne on the fixture's Footman, whose Hit Points the fixture limits to 1 to 90000 (80000), numbers no retail file
has: the limits are drawn, the field is below its message, a typed digit replaces the old value, a number past the
limit comes back as the limit with the dialog still up and no edit made, and the next number is one edit.
