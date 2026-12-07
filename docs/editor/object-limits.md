# Object Editor: a field's limits and the edit without them

Part of the [map editor](../editor.md), milestone [M4: map properties and object data (begun)](map-properties.md);
the window itself is the [Object Editor](object-editor.md)'s page.

World Editor 1.29.2 keeps a number to the `minVal` and `maxVal` of its `*MetaData.slk` row and edits it without
them while Shift is held (Shift+Enter, Shift with a double click). Neither is said anywhere in its windows: a number
typed past a limit changes without a word, and the Shift edit is known from forum threads. This editor keeps World
Editor's keys and shows both. **This goes beyond World Editor 1.29.2**: the limits in the dialog and the menu item
are the editor's own, with texts of its own.

| Part | Where it comes from |
|---|---|
| The limits | `minVal`, `maxVal` of the field's metadata row; an upgrade effect's value has the effect's own (`UpgradeEffectMetaData.slk`). A limit that is no number (`TTName`, a text's length) is none |
| The message | `WESTRING_UE_ENTERNUMBER` at `[StringDialog]`'s `Msg_Pos`, as before; the limits are drawn at the right end of the same `Msg_Size` rectangle |
| The limits' texts | `OWWSTRING_OE_LIMITS` (`(%s to %s)`), `_LIMIT_MIN`, `_LIMIT_MAX` (one limit alone), `_LIMITS_NONE`, in the editor's own `UI\OpenWorkWorkEditStrings.txt` |
| The menu item | `OWWSTRING_OE_MODIFYUNBOUNDED` in the window's Edit menu after Modify Field, its key from `WESTRING_HOTKEY_MOD_SHIFT` |

- **The dialog names the limits.** Enter, a double click or Modify Field on a number field shows `(1 to 90000)`
  beside "Enter a number:"; a number past a limit is set to the limit, as before.
- **The message has a line of its own.** `[StringDialog]` puts `Msg_Pos` and `Edit_Pos` at the same place (5,5 in
  1.29.2) and says with `MsgIncrement` how far the field moves down when there is a message. The value dialog of a
  number or a text moves the field and grows by it; before, the field covered "Enter a number:" and "Enter a
  string:" with retail data.
- **The edit without limits.** Shift+Enter, a double click with Shift held, or Edit > Modify Field Without
  Limits... opens the same dialog with `(no limits)`; the number is stored as typed, above the maximum, below the
  minimum and below zero. The item is grey, and Shift+Enter does nothing, on a field without limits (a text, a
  choice, a number whose row has neither).
- **What the game does with such a value is the game's.** The map stores the number; nothing checks that the game
  can use it (a negative hit points value, a button position off the card).
- **TODO:** World Editor 1.29.2 takes a negative real only with its Preferences' "Allow negative real values in the
  Object Editor" set (`WESTRING_PREFS_NEGATIVEVALUES`, with the warning `WESTRING_WARNING_CONFIRMOENEGATIVEVALS`); the editor has no Preferences dialog and its
  unbounded edit takes one always. Whether World Editor sets a number past a limit to the limit or refuses it is not
  compared with it running; the editor sets the limit.

## The editor's own strings

What the editor says that World Editor's data has no text for is in `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt`
(installed beside the game, read through the data's search order, so an archive can replace it), section
`[OpenWorkWorkEditStrings]`, keys `OWWSTRING_*`. `Ed_OwnTexts` (`ed_own.c`) reads a feature's keys from it; a missing
key is logged and shows as the key.

## Code and test

`ed_object.c`: `Ed_ObjLimits` (a field's limits), `Ed_ObjSet` (the edit, with or without them). `ed_object_limits.c`:
the texts and the dialog's label. `ed_object_ui.c`: the menu item, the keys, the Shift double click.
`games/warcraft-3/tests/test_editor_object_limits.c` runs it in both editions on the fixture's limits (1 to 90000 in
Reign of Chaos, 1 to 80000 in The Frozen Throne): `tools/oww.py test commands 'editor.object_editor_names*'`.
