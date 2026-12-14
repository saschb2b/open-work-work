# Import Manager: Find Uses

Part of the [map editor](../editor.md), in the [Import Manager](import-manager.md), and of
[issue #543](https://github.com/saschb2b/open-work-work/issues/543).

World Editor 1.29.2's Import Manager counts how often the map uses a file: `[ImportDialog]`'s "Used" line and the
question before Delete (`WESTRING_WARNING_CONFIRMDELETEIMPORT_USED_*`). It does not say where. Here the count takes
everything the game reads a path from, and Find Uses lists each use as a Console row that opens its place.

## What a map maker does

| Input | What it does |
|---|---|
| Import Manager, Edit > Find Uses (the chosen file) | A row per use, then the head ("... is used N times.", or "Nothing in the map uses ..."), which the Console, newest first, shows above them; the Console comes to the front of the bottom dock |
| The Used count in the properties dialog, when above 0 | A link: the dialog closes and Find Uses runs |
| A click on an object's row | The Object Editor on the object's tab with the object chosen and the field's value dialog (or its [asset picker](asset-picker.md)) open, as a double click on the field's row |
| A click on a sound's row | The [Sound Editor](sound-editor.md) up with the sound chosen |

## What counts as a use

`W3_ImportUsers` (`games/warcraft-3/common/w3_imports.c`) walks the map's own files:

| Row | Where | When |
|---|---|---|
| `Sound <name>` | `war3map.w3s` | A sound's file path |
| `The loading screen's model` | `war3map.w3i` | The loading screen's model (The Frozen Throne's maps) |
| `<object>: <Category - Field>` | `war3map.w3u`, `w3t`, `w3b`, `w3d`, `w3a`, `w3h`, `w3q` | A text modification of a changed standard or a custom object; each element of a comma list counts on its own (an ability's icons, a model list). The field's name is World Editor's from the kind's `*MetaData.slk`, or the modification's id when the metadata lacks it |
| `The map script, line N` | `war3map.j` | A string literal, unescaped as JASS reads it (`"war3mapImported\\X.mdx"`); a `//` comment holds none |

A value names a path with the same letters in any case and either slash. For an imported `.mdx` model a value with
`.mdl` or without an end names it too: the tables and World Editor write models with `.mdl` (and ability art often
without an end), and the engine reads the `.mdx` (`w3_models.c`). An imported `.mdl` is named only by its own path.

## Design decisions

World Editor lists no uses, so these were decided with the game-design skill (`interface/guidance-and-feedback.md`:
feedback that carries information, error prevention before an irreversible act):

- **Rows in the Console, not a dialog.** A maker works through the uses (change each field, then delete the file), so
  they stay while the Object Editor is open, as [Map Check](map-check.md)'s rows do.
- **The count is a link.** The number that warns "used 3 times" is where the maker wants to see which three.
- **The script, not the triggers.** World Editor writes `war3map.j` from the triggers at every save, so the script
  holds what the triggers name as the game will run it, and what a hand-written script names besides.
  **TODO:** a trigger changed since the last save is counted as the script last written; its parameters in
  `war3map.wtg` are not read.

## Code

| File | What it holds |
|---|---|
| `games/warcraft-3/common/w3_imports.c`, `w3_imports.h` | `W3_ImportUsers` (each use to a callback) and `W3_ImportUses` (the count), shared with `maptool` |
| `games/warcraft-3/editor/ed_import_uses.c`, `ed_import_uses.h` | Find Uses: the rows, their links, the editor's own texts (`OWWSTRING_IMPORTUSES*` in `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt`) |
| `games/warcraft-3/editor/ed_import.c` | The Edit menu's item and the Used count as a link |

## Checks

- `editor_import_uses.objects_and_the_script_count_as_uses` (`games/warcraft-3/tests/test_editor_import_uses.c`), on
  the generated launch map: an imported `.mdx` is used by a standard unit's model with `.mdl` and forward slashes in
  other letters, a custom unit's model without an end, a custom ability's comma list and a script literal; a script
  comment, a longer name and an imported `.mdl` do not count, and the script's use carries its line.
- `editor_import_uses.find_uses_lists_rows_that_open_the_object`, in both editions on the pathing map: a dropped icon
  set as the Footman's icon and named by the script gives the head and two rows; a click on the object's row opens
  the Object Editor on the Footman with the icon field's picker holding the path.
