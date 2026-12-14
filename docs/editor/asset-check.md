# Broken asset paths and Check Map Assets

Part of the [map editor](../editor.md) and of [issue #543](https://github.com/saschb2b/open-work-work/issues/543).

World Editor 1.29.2 takes any path a field is given and shows nothing amiss: the map then plays with InvalidModel's
cube or a checkered icon. Here a model or icon path that neither the open map nor the game data holds is flagged
where it is written, and the whole map can be checked at once.

## What a map maker sees

| Where | What |
|---|---|
| The Object Editor's field list | A value of a path type (`icon`, `model`, `modelList`) that names no file is drawn in the theme's danger colour with "(not found)" after it; under the pointer a tip says neither the map nor the game data has the file. A `modelList` is broken when one of its elements is |
| Advanced menu, after Map Check; the Command Palette (`Ctrl+K`, "Check Map Assets"); `ed_assetcheck` | A warning row per broken path the map itself writes, a note per import nothing names, then the count as a row and a toast; the Console comes to the front |
| The Console, when a map opens or its models are resolved again | A warning row for each placed type whose model does not load and shows World Editor's InvalidModel (the log line of [models](models.md)); a click opens the type in the Object Editor |

A click on a broken path's row opens its place as [Find Uses](import-uses.md)' rows do: an object's field (its value
dialog or [asset picker](asset-picker.md) up), or the Sound Editor on the sound.

## What is looked for

- **A file is found** when `FS_ReadFile` reads it: the open map's files first (its imports, saved or not, through the
  overlay of [imported assets](imported-assets.md)), then the game data. A model value with `.mdl` or without an end
  is looked for as the `.mdx` the engine reads. An empty value and World Editor's `_` name nothing.
- **What Check Map Assets reads:** the map's own object data (text modifications of a path type), its sounds' files
  (`war3map.w3s`) and the loading screen's model (`war3map.w3i`). A standard object's value from the tables is shown
  red in the field list but not listed: the map does not write it. Script strings are not checked: a string is not
  known to be a path.
- **Unused imports** (`war3mapImported\` and custom paths alike) are notes, not problems: nothing in the object data,
  sounds, loading screen or script names them (`W3_ImportUses`), but a texture an imported model uses is named only
  inside that model.
- **Caching.** A lookup is kept (`ED_AC_CACHE` paths) so the field list reads no file while it is drawn; every
  change of a raw map file, and a map's open and close, let the lookups go (`ed_assets.c`). An import mends a path at
  once.
- **InvalidModel rows** are written where `ed_models.c` logs the stand-in. Models are resolved again after every
  import, so a row equal to one of the last `ED_AC_ROWS` is not written again.

## Design decisions

Retail has none of this, so these were decided with the game-design skill (`interface/guidance-and-feedback.md`:
error prevention, feedback at the point of action that carries information; the accessibility floor: never colour
alone):

- **Red with a word.** The danger colour draws the eye in a long list; "(not found)" carries the state for a reader who
  does not see the colour.
- **Rows, not a dialog,** as [Map Check](map-check.md)'s: the maker fixes them one by one with the Object Editor open.
- **Unused imports are notes.** Deleting one is safe only when nothing references it, which a model's textures can
  hide; a note informs without counting as a problem.

## Code

| File | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_assetcheck.c`, `ed_assetcheck.h` | The lookup and its cache, the tint, Check Map Assets, the InvalidModel row, the menu row and the command; texts `OWWSTRING_ASSETCHECK*` in `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt` |
| `games/warcraft-3/editor/ed_import_uses.c` | `Ed_ImportUseText`, `Ed_ImportUseRow`: a use's name and its row's link, shared with Find Uses |
| `games/warcraft-3/editor/ed_object_ui.c`, `ed_models.c`, `ed_assets.c`, `ed_mapcheck.c` | One hook line each: the tint, the stand-in's row, the cache let go, the menu row and command beside Map Check's |

## Checks

- `editor_assetcheck.broken_paths_are_red_listed_and_mended_by_an_import`
  (`games/warcraft-3/tests/test_editor_assetcheck.c`), in both editions on the pathing map: XNon's InvalidModel row
  opens it in the Object Editor; the Footman's icon set to a missing path is drawn with "(not found)" and adds one to
  Check Map Assets' count; a dropped icon under that path mends it at once, and a dropped file nothing names is noted.
- `editor_assetcheck.a_model_value_is_looked_for_as_its_mdx`: `.mdl`, no end and forward slashes find an imported
  `.mdx`; one missing element breaks a `modelList`.
