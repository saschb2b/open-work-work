# Object Editor: what a changed field costs

Part of the [map editor](../editor.md), milestone [M4: map properties and object data (begun)](map-properties.md);
the window itself is the [Object Editor](object-editor.md)'s page.

World Editor is known for the pause after each value changed in a map with many custom objects. This editor had one
too, for another reason, and it is measured here so the next change to the edit path has numbers to compare with.

## What was measured

A debug build, hidden window at 1280x720, the Footman's Movement - Speed Base set twice by keyboard, on a copy of
Twisted Meadows (no custom objects, 828 objects in the Units tab) and of a tower defence map with about 400 custom
units; timers around the parts of `Ed_ObjEdit` and around the frames after it (removed again).

| Part | Twisted Meadows | The map with custom units |
|---|---|---|
| The edit itself: both files decoded from their bytes, changed, encoded, compared | 0.04 to 0.5 ms | 6 to 14 ms |
| `Ed_UnitCustoms`: the Unit palette's names and icons | 1.4 ms | 9.6 ms |
| `Ed_ObjList`: the tree's rows built and named again | 17 to 22 ms | 36 ms |
| The next frame: every model of the viewport loaded again after `Ed_ModelsClose` | 110 to 127 ms | 69 ms |
| The edit's frame and the one after, together | 140 to 175 ms | 124 to 147 ms |

So each value changed cost two slow frames, most of it in loading models that had not changed. After the change
below the slowest frame around the same edits was 25 ms on Twisted Meadows and 34 ms on the other map.

## What an edit builds again

`Ed_ObjChanged` (`ed_object.c`) takes the field whose value was set or reset:

- **The viewport's models** only when the field is one `W3_MapModelRow` reads: `W3_ModelMod` (`w3_models.c`) says so
  for `dfil`, `bfil`, `umdl` and `ifil`, the model file of each table, and `uver`, a unit's
  [model versions](../games/warcraft-3/unit-model-versions.md).
- **The tree's rows** only when the field is the kind's name field or its `EditorSuffix`; they hold nothing else of
  an object's values.
- **The Unit palette's custom objects** always: a name or an icon can have changed and it is the cheap part.
- **Everything** after an undo or redo, a new, pasted or deleted object and Reset Object: they can change any field
  and the set of objects.

**TODO:** the edit still decodes and encodes the whole object file and `war3map.wts` for one value, which is what
gives undo its bytes; on a map with thousands of custom objects that part would be the one to look at next. A model
field read by more than its file (scale, tint, which `W3_MapModelRow` does not follow yet) has to be added to
`W3_ModelMod` with it.

## Test

`games/warcraft-3/tests/test_editor_object_cost.c` counts the stand-in renderer's `LoadModel` calls in both
editions: none after a hit points edit and after a name edit, the new model after the model field is set, the tree's
row renamed by a name edit and back by its undo: `tools/oww.py test commands 'editor.object_editor_edit_builds*'`.
