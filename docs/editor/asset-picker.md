# Object Editor: the asset picker

Part of the [map editor](../editor.md), in the [Object Editor](object-editor.md).

World Editor 1.29.2 chooses a field of type `icon` in `[IconDialog]` (`UI\WorldEditLayout.txt`): 400 by 85 pixels, a
category drop-down over an icon drop-down, and "Display File Path" (`WESTRING_ICONDLG_SHOWRAWVAL`). Every other path is
typed. Here, as in UE5's asset picker and Unity's object picker, Modify Field (Enter, a double click) on a field of type
`icon`, `model`, `modelList` or `soundLabel` opens one dialog:

- **Title:** `WESTRING_CHOOSEICON`, `WESTRING_CHOOSEMODEL` (a model and a model list), or for a sound label the
  editor's own `OWWSTRING_CHOOSESOUND` (World Editor types a label, so its strings have none).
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
- **A model list** (`modelList`, a comma list such as a unit's Special Art `uspa`) picks in the models' list: a click
  adds a model to the list's end or takes it away, leaving no comma at either end; the highlighted rows are the
  list's models, the path field holds the whole list, and the preview turns the model clicked last (else the first).
  A double click takes the list as its first click left it.
- **A sound label** (`soundLabel`, such as a unit's Movement Sound `umsl`) picks among labels, not files: no tabs, and
  the Sound Editor's Play and Stop in their place. Play plays the label's first file in its folder
  (`DirectoryBase`, a backslash added when it has none).

Design (game-design skill): `interface.md` (recognition over recall: the value and its picture stay in view; minimum
workload: the filter is focused) and `guidance-and-feedback.md` (undo beats confirm: OK acts, Undo takes it back).

## What it lists

| Kind | Game data | World Editor's own, first | A value of the game data |
|---|---|---|---|
| `icon` | every `.blp` and `.tga` below `ReplaceableTextures\CommandButtons\` and `ReplaceableTextures\PassiveButtons\` (`FS_FindFiles`) | `[ExtraIcons]` of `UI\WorldEditData.txt`, named by its strings | the file's path |
| `model`, `modelList` | every `.mdx` of the data but the portraits (`*_Portrait.mdx`: the game finds a model's portrait by its name, so no field names one) | `[ExtraModels]`, named by its strings | the path with `.mdl`, as the tables and World Editor write it (the engine reads the `.mdx`) |
| `soundLabel` | the labels (first column) of the `UI\SoundInfo` tables the map script's sounds take theirs from (`w3_jassdata.c`: Ability, Ambience, Anim, Dialog, UI, UnitAck and UnitCombat sounds), each once | | the label |

The Imported tab lists the map's files of `war3map.imp` with those ends, by their archive paths. The game data is
listed the first time a kind's dialog opens and kept until World Editor's data is read again (an edition's switch).

`[ExtraIcons]` and `[ExtraModels]` rows are `NN=version,path,WESTRING_KEY`, numbered from `00`; a model's path has no
end. The version is the game's that brought the row; the file says so itself ("Value 0: Game version in which this
data was introduced"). Reign of Chaos lists the rows of 0 and The Frozen Throne those of 1 too: 1.29.2's War3.mpq
holds both, 20 icons and 4 models of version 1.

## What differs from World Editor

- One modern dialog instead of `[IconDialog]`'s two drop-downs, and a picker for models, which World Editor types.
- **Not built** (issue #1531): World Editor's icon categories (units, items, abilities ...) as a filter; its
  `[IconDialog]` names them in its code, not in its data.
- Model lists and sound labels are picked; World Editor types both.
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
- `editor_listpick.the_extras_list_the_rows_of_their_game_version` (`test_editor_listpick.c`): a fixture row of
  version 1 in each edition's `[ExtraIcons]` and `[ExtraModels]` is listed in The Frozen Throne alone; the labels of
  the fixture's tables; no Imported labels.
- `editor_listpick.sound_labels_and_model_lists_pick_in_the_object_editor`: Choose Sound on the Footman's `umsl` (a
  fixture field), "drain" keeps DrainLoop, Play plays `TestUI\Sounds\LifeDrain.wav`, OK sets it; Choose Model on its
  `uspa` adds, takes away and appends models, no comma left at either end, two edits, Undo.
- `editor_objpick.the_model_list_holds_world_editors_extras_and_the_game_models`: `[ExtraModels]`' row with `.mdl`, the
  game data's models as `.mdl`, "footman" ranks the Footman first, no import on the plain map.
