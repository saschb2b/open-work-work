# Return and Tab in the dialogs

Part of the [map editor](../editor.md). World Editor 1.29.2's dialogs are Windows dialogs, and Windows gives each of
them two keys the editor's Nuklear dialogs did not have: Return presses the default button, Tab takes the keyboard
to the next control. Before, every dialog but three needed the mouse for OK, and each field needed a click and a
Ctrl+A before a new value could be typed. [Escape](escape.md) is the third key of that kind.

World Editor's data files say nothing about either key (`WorldEditLayout.txt` has rectangles, no tab order and no
default button), so the behaviour below is Windows' own dialog convention, not a measurement of World Editor 1.29.2.

## What the keys do

| Key | Where | What it does |
|---|---|---|
| Return | A dialog whose first button is OK, or whose last is Cancel, with the keyboard anywhere | The first button: the same code as a click on it |
| Return | A field of several lines (Map Description's description, the loading screen's text) | A line break; the dialog stays |
| Return | A question with Yes and No alone (the revert question of Modify Tileset, the overwrite question) | Nothing: no button is the default, as with Escape |
| Tab | A dialog with fields | The keyboard goes to the next field that can be edited, its text selected, so typing replaces it; from the last field to the first; with the keyboard nowhere, to the first |
| Shift+Tab | The same | The field before; with the keyboard nowhere, the last |

A read-only field (an empty player slot's name, a Map Properties text its `war3map.wts` lacks, a number a placed
object cannot have) is stepped over. A dialog's first frame takes neither key: the Return that opens the Object
Editor's value dialog does not also press its OK.

What Tab does not do: Windows' Tab also stops at buttons, checkboxes and drop-downs. Nuklear gives the keyboard to
text fields only, so Tab walks the fields. A field inside a list of its own (the force name in Force Properties) is
not in the walk either: a Nuklear group is a window of its own.

## How it is built

`ed_dialogkeys.c`. Every dialog draws its buttons with `Ed_Buttons` (`ed_ui.c`) after its fields, and `Ed_Buttons`
asks `Ed_DialogKeys` once a frame, so a new dialog gets both keys without a line of its own.

- **Tab.** Nuklear numbers a window's fields in the order the frame makes them (`win->edit.seq`) and keeps the
  number of the one with the keyboard (`win->edit.name`, `win->edit.active`). Tab is that number moved on, past the
  fields marked read-only. The order is the order the dialog's code draws them, which follows the layout's rows.
- **Selecting the text.** Nuklear's selection is counted in the field's own text, which the dialog code does not
  see. So the frame after Tab, `Ed_DialogKeysFrame` (the first line of `Ed_UIFrame`) presses Nuklear's select-all
  key for one frame; the field that now has the keyboard selects itself.
- **Marks.** A dialog calls `Ed_FieldMark(FIELD_READONLY)` or `Ed_FieldMark(FIELD_LINES)` right after the
  `nk_edit_*` call of a field that Tab steps over or in which Return breaks the line. A field of several lines is
  made with `NK_EDIT_BOX & ~NK_EDIT_ALLOW_TAB`: with it, Tab typed four spaces.
- **Return.** `nk_input_is_key_pressed(NK_KEY_ENTER)`, unless the keyboard is in a field marked `FIELD_LINES`.

Shift is read from Nuklear's key state at the frame, so a test holds Shift over a frame, as a hand does.

## Checks

`tools/oww.py test commands 'editor.tab_*'` and `'editor.return_in*'` (`test_editor_dialogkeys.c`), each in Reign
of Chaos and The Frozen Throne: Map Description's four fields walked with Tab and Shift+Tab, each typed letter
replacing the field's text, Return breaking the line in the description and pressing OK in the author's field, one
undoable edit; Player Properties' read-only names stepped over; Return closing a placed unit's properties with the
keyboard nowhere.
