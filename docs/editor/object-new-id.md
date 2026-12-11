# Object Editor: the id of a new custom object

Part of the [map editor](../editor.md), milestone [M4: map properties and object data (begun)](map-properties.md);
the window itself is the [Object Editor](object-editor.md)'s page.

A map's script names objects by their ids (`'h001'`). World Editor 1.29.2 gives a new custom object the next free
id and shows it only in the raw data view, after the object exists; its versions from 1.31 let the id be typed. The
new object dialog here shows the id the object will get and takes another. **This goes beyond World Editor
1.29.2.**

| Part | Where it comes from |
|---|---|
| The label | `WESTRING_CE_BUTTON_ID`, World Editor's own "ID" |
| The field's place | No part of `[NewObjectDialog]` is for it: the name field's line, from `NameEdit`'s right end (plus `NameLabel_Pos`'s x as the gap) to `Pal`'s right end |
| What is wrong with an id | `OWWSTRING_OE_NEWID_FORM`, `_HERO`, `_TAKEN` in the editor's own `UI\OpenWorkWorkEditStrings.txt`, on `PalLabel`'s line to the right |

- **The id shown is World Editor's.** The field begins with the id 1.29.2's rule gives ([the Object Editor's
  page](object-editor.md) has the rule): `h002` in a map that holds `h000` and `h001`. It follows the chosen base (a
  unit's id begins with its base's letter) until another id is typed. Left alone, the object gets the id it got
  before.
- **A typed id** is four ASCII letters or digits that no object of the tab has, standard or custom. A unit's first
  character has its base's case: the game takes a unit whose id begins with a capital for a hero. While the id cannot
  be used the label and the reason are red and OK and Enter make nothing.
- **The edit checks again.** `Ed_ObjNew(base, name, id)` refuses an id that is not free in the file it changes; id 0
  is the next free one, which Paste still uses.
- **TODO:** only the tab's own objects are compared, as World Editor's rule does; an id of another kind (an item
  `hGRD` beside a unit `hGRD`) is not refused. The id of an existing object cannot be changed.

## Code and test

`ed_object_newid.c`: the field, the rule (`Ed_ObjNewIdFree`) and the texts; `ed_object_ui.c` draws it in the dialog,
`ed_object.c`'s `Ed_ObjOpNew` takes the id. `games/warcraft-3/tests/test_editor_object_newid.c` types refused ids
and a free one in both editions, saves and reads the map back:
`tools/oww.py test commands 'editor.object_editor_new_object*'`.
