# Object Editor: the asset picker

Part of the [map editor](../editor.md), in the [Object Editor](object-editor.md).

World Editor 1.29.2 chooses a field of type `icon` in `[IconDialog]` (`UI\WorldEditLayout.txt`): 400 by 85 pixels, a
category drop-down over an icon drop-down, and "Display File Path" (`WESTRING_ICONDLG_SHOWRAWVAL`). Every other path is
typed. Here, as in UE5's asset picker and Unity's object picker, Modify Field (Enter, a double click) on a field of type
`icon` or `model` opens one dialog:

- **Title:** `WESTRING_CHOOSEICON` or `WESTRING_CHOOSEMODEL`.
- **Two tabs:** the map's imported files (`WESTRING_SNE_IMPORTED`, the Sound Editor's "Imported") and the game data's
  (`WESTRING_SNE_INTERNAL`, its "Internal"). It opens on the tab of the field's value: Imported when the map holds that
  path, else the game data.
- **A filter** (`WESTRING_FILTER`) that takes the keyboard as the dialog opens and ranks by the Command Palette's fuzzy
  score (`Edp_FuzzyScore`, [search everywhere](search.md)) on a file's name (its path's last part without its end) and on
  an extra's name. A whole path is not scored: every icon's path holds the letters of most short queries.
- **The list:** icons as a grid of pictures with their names, models as a list of paths. Only the rows in view are
  drawn (`nk_list_view`), so only their textures load. A click puts the path into the field, a double click takes it
  as OK does. The selected entry is highlighted and its path is in the field, so the state never rests on colour alone.
- **The path field** under the list, with the picture of the value as it stands beside it for an icon: it takes any
  path, as the value dialog did.
- **OK** sets the field as the value dialog does, one undoable edit (`Ed_ObjSet`); Cancel and Escape leave it.

Design (game-design skill): `interface.md` (recognition over recall: the value and its picture stay in view; minimum
workload: the filter is focused) and `guidance-and-feedback.md` (undo beats confirm: OK acts, Undo takes it back).

## What it lists

| Kind | Game data | World Editor's own, first | A value of the game data |
|---|---|---|---|
| `icon` | every `.blp` and `.tga` below `ReplaceableTextures\CommandButtons\` and `ReplaceableTextures\PassiveButtons\` (`FS_FindFiles`) | `[ExtraIcons]` of `UI\WorldEditData.txt`, named by its strings | the file's path |
| `model` | every `.mdx` of the data but the portraits (`*_Portrait.mdx`: the game finds a model's portrait by its name, so no field names one) | `[ExtraModels]`, named by its strings | the path with `.mdl`, as the tables and World Editor write it (the engine reads the `.mdx`) |

The Imported tab lists the map's files of `war3map.imp` with those ends, by their archive paths. The game data is
listed the first time a kind's dialog opens and kept until World Editor's data is read again (an edition's switch).

`[ExtraIcons]` and `[ExtraModels]` rows are `NN=flag,path,WESTRING_KEY`, numbered from `00`; a model's path has no end.
**TODO:** what World Editor does with the flag (0 for its own markers such as the start location, 1 for the
destructables' and the minimap's icons) is in its code; every row is listed.

## What differs from World Editor

- One modern dialog instead of `[IconDialog]`'s two drop-downs, and a picker for models, which World Editor types.
- **Not built** (issue #544): `modelList` (a list of models, a comma list) and `soundLabel` (a label of
  `UI\SoundInfo\*.slk`) still open the value dialog; World Editor's icon categories (units, items, abilities ...) are a
  filter here, not a drop-down.
- **A model preview** beside the list: the value as it stands turning in its Stand animation, a `.mdl` as the `.mdx`
  the engine reads, or a line that it does not load ([model views](import-preview.md#model-views)).

## Code

| File | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_object_pick.c`, `ed_object_pick.h` | The kinds, the lists and the filter, the dialog |
| `games/warcraft-3/editor/ed_object_ui.c` | Two hook lines: Modify Field opens the picker on an icon or a model; the dialog frame draws it |
| `games/warcraft-3/editor/ed_we.c` | `Ed_PickLoad` with `UI\WorldEditData.txt` and the strings; `Ed_PickFree` |

## Checks

- `editor_objpick.the_icon_picker_lists_filters_and_sets_the_field` (`games/warcraft-3/tests/test_editor_objpick.c`), in
  both editions on the pathing map, with fixture strings and `[ExtraIcons]` rows no retail file has and two command
  buttons the fixture generates (`tools/wc3fixturegen.py pathtex`): a dropped icon becomes the map's import; Modify Field
  on the Footman's icon opens the picker on the game data's tab, the extras' row by its string and both buttons as
  pictures; "arch" keeps the archer alone; a click fills the field; the Imported tab lists the dropped icon; OK sets it
  as one edit and Undo takes it back.
- `editor_objpick.the_model_list_holds_world_editors_extras_and_the_game_models`: `[ExtraModels]`' row with `.mdl`, the
  game data's models as `.mdl`, "footman" ranks the Footman first, no import on the plain map.
