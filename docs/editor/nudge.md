# Nudge Selection

Part of the [map editor](../editor.md), milestone [M3: placement (begun)](placement.md).

World Editor's Edit > Nudge Selection: the selected doodad, destructable, unit, building, item or start location
moved, turned or scaled one step from the number pad or the Edit menu. A drag places by eye; a nudge moves a known
distance, so two objects line up without zooming in.

![The Edit menu over a copy of Twisted Meadows in a German install: under Undo, Redo, Delete and Edit Properties the heading and the sixteen nudges with the number pad's keys; the selected gold mine stands two grid steps west of where the map has it, turned 15 degrees](../images/editor-nudge.jpg)

The picture is a hidden-window run on a copy of `(4)TwistedMeadows.w3x`: a click on the gold mine, number pad 4
twice, `/` once, then the Edit menu.

- **The rows** are `UI\WorldEditStrings.txt`'s: the heading `WESTRING_MENU_NUDGE`, then `WESTRING_MENU_NUDGE_MOVE_L`,
  `_R`, `_U`, `_D`, `_LU`, `_LD`, `_RU`, `_RD`, `_ROTATE_L`, `_ROTATE_R`, `_SCALE_U`, `_SCALE_D`, `_SCALE_UXY`,
  `_SCALE_DXY`, `_SCALE_UZ` and `_SCALE_DZ`, in the file's order; the keys' names are its `WESTRING_HOTKEY_NUMPAD_*`
  ("Ziffernblock 4"). World Editor shows them as a submenu; Nuklear's menus do not nest, so they follow the Edit
  menu's items under their heading. They are grey while no doodad or unit is selected.
- **The keys.** Number pad 4, 6, 8 and 2 move west, east, north and south (the view does not turn, so that is left,
  right, up and down on screen), 7, 1, 9 and 3 the diagonals; `/` turns counter-clockwise, `*` clockwise; `+` and `-`
  scale every axis. The XY and Z scales have rows only. The keys act with a doodad or unit selected, without Ctrl,
  Shift or Alt, and not while the script window takes the typing.
- **The steps.** A move is 16 world units (half a pathing cell) for an object on no grid; an object with a pathing
  texture (a doodad or destructable with `pathTex`, a building, a start location) steps its own 64-unit grid
  ([placement](placement.md)), so it stays on it. A turn is 15 degrees; a turned object with a pathing texture goes
  back on its grid, since the texture turns with it by quarters. A scale is 0.1 (10 of the properties dialog's
  percent); a step that would take an axis below 0.1 does nothing, and neither does a move off the map.
- **Each step is one edit.** A move is the edit a drag makes (`WESTRING_UNDO_TRANSLATE_DOODAD`, `_UNIT`; a start
  location takes its player's `war3map.w3i` start along), a turn or a scale the one a properties dialog's OK makes
  (`WESTRING_UNDO_MODIFY_DOODAD`, `_UNIT`). The pathing and shadows under a doodad follow. The object stays selected,
  so the next key goes on, and Undo takes the steps back one by one.
- **TODO.** The steps and the keys are in `World Editor.exe` (its code and accelerator table), not in its data: the
  strings only name the number pad. To learn them: place a unit in World Editor 1.29.2, nudge it once, save, and
  compare the two `war3mapUnits.doo` (`maptool -units -v`). Whether World Editor keeps a nudged doodad on its grid is
  not compared either.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_nudge.c`, `ed_nudge.h` | The nudges as a table (text key, key name's key, key, kind, direction, axes), their texts, `Ed_Nudge`, the Edit menu's rows and the keys |
| `games/warcraft-3/editor/ed_ui.c` | A menu's `more` rows after its items (`Ed_MenuRow`), the Edit menu's being the nudges; `Ed_Shortcut` hands the keys on |

**Check.** `editor.the_number_pad_nudges_the_selection` in `make test-commands`
(`tools/oww.py test commands 'editor.the_number_pad*'`, `test_editor_nudge.c`), on `Pathing.w3m` and `Pathing.w3x`:
a doodad without a pathing texture moved west and north-east, turned and scaled by the keys, each an edit; the Edit
menu's heading, rows and key names from each edition's fixture strings (Reign of Chaos's lack the `*` key's name, so
its row shows the key), its Z row scaling z alone; the wall stepping its grid with its 24 cells rebuilt and staying on
it through a quarter turn; a unit moved; a walk to the map's west edge that stops there; no selection, no nudge and
grey rows; Undo and Redo; the saved map's `war3map.doo` and `war3mapUnits.doo`, read back by the game's codecs.
