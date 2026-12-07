# Open Map by keyboard

Part of the [map editor](../editor.md) and its [shell](shell.md). World Editor 1.29.2 opens a map with Windows' file
dialog. The editor's Open (File > Open, Ctrl+O) is its own: a filter field over the map paths the game can start,
and the list of those that match. That list is not a copy of a World Editor window, so what follows is the
editor's own behaviour, after the file dialog's where the two can be compared.

| Key or click | What it does |
|---|---|
| Typing | Filters the list (a path contains the text, in either case). The chosen row is the first match again, or the row whose whole path was typed |
| Down, Up | Move the chosen row, stopping at the list's ends; the list scrolls so the row stays in view. The filter field does not get these keys |
| Return, OK | Open the chosen row's map. With an empty list, the typed text is opened as it is (a path the list does not hold) |
| A click on a row | Puts its path into the field, which leaves that row alone in the list |
| A double click on a row | Opens it |

One row is always drawn selected, so what Return opens is on screen before it is pressed.

Before, Return and OK opened the filter's text itself: with `UXAud` typed and one map left in the list, the answer
was "The file could not be opened. (UXAud)", and the arrow keys moved the caret in the field.

## How it is built

`ed_openlist.c`, called from `Ed_OpenDialog` (`ed_ui.c`) at four places: `Ed_OpenListKeys` before the field is drawn
(it reads Up and Down and takes them out of Nuklear's input, so the field's caret stays), `Ed_OpenListRow` for each
row drawn, `Ed_OpenListEnd` after the list's group ended, `Ed_OpenListPick` for what OK opens.

- The choice is a row number among the rows drawn, not an index into the map list: the rows change with every
  letter typed. A changed filter, and a dialog that has just opened, set it back to the first match.
- A key's step takes effect at the end of the frame, where the number of rows is known, so it stops at the last row.
- Scrolling: Nuklear lays a group's rows out from the group's padding down, a label's height (`[StandardLabel]`
  `Height`) and the row spacing apart, and shows the group's height less the horizontal scroll bar's at its foot
  (`nk_panel_begin`). `nk_group_get_scroll` and `nk_group_set_scroll` are called after `nk_group_end`: they look the
  group up in its parent window.

## Checks

`tools/oww.py test commands 'editor.the_open_list*'` (`test_editor_openlist.c`), in Reign of Chaos and The Frozen
Throne on the six fixture maps below `Maps\Codec`: Down and Return open the second, Return alone the first, Down
past the end and Up the one before the last; a letter typed after Down makes the first match the choice again, and
OK by mouse opens it.
