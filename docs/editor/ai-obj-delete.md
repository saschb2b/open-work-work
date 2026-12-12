# Deleting custom objects for the AI bridge

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

An agent builds a map's custom units, items, abilities and upgrades with `ed_obj_new` and `ed_obj_set`. Until
`ed_obj_delete` it had no way to take one out again, so an object made by mistake (a wrong base, a typo in the id)
stayed in the saved map's object files. `ed_obj_delete` does what the Object Editor's Delete (the Edit menu, or the
Delete key) does to the selected custom object, as one undoable edit.

| Command | Arguments | What it does |
|---|---|---|
| `ed_obj_delete` | `<kind> <id4cc>` | Deletes the custom object; replies `deleted obj <id> kind=<kind>` |

The kind is one of `ed_obj_list`'s (`unit`, `item`, `dest`, `doodad`, `ability`, `buff`, `upgrade`, or their plural);
the id is the one `ed_obj_new` replied with or `ed_obj_list <kind> custom` lists.

```text
ed_obj_new item ratc "Claws" I0DL   // created obj I0DL kind=item base=ratc ...
ed_obj_delete item I0DL             // deleted obj I0DL kind=item
ed_undo 1                           // the item is back
```

- **Refused**, each with an `error:` line and no edit: a kind that is none of these (usage), an id the kind's tab
  does not hold (`object <id> not found in <kind>`, also a unit's id asked for as an item), and a standard object
  (`<id> is a standard object`). A standard object's changes are taken back field by field with `ed_obj_reset`.
- **It is the Object Editor's own Delete.** The command switches the Object Editor to the kind's tab, finds the object
  as `ed_obj_get` and `ed_obj_set` do, selects it (`Ed_ObjSelect`, which opens its tree nodes as a click would) and
  calls `Ed_ObjDelete`, the function behind the menu row. The history entry, the window's tree and the saved
  `war3map.w3u`/`w3t`/`w3a`/`w3q`/... are therefore the same as after a click.
- **What stays.** Units or items of the deleted type already placed on the map stay placed, and the object's name
  text stays in `war3map.wts`: the Object Editor's Delete changes only the kind's object file. Delete placed copies
  first with `ed_delete_obj` when the type goes.
- **One request, one undo step.** `tools/oww.py editor` and the MCP tool wrap every request in `ed_begin` and
  `ed_end` ([one undo step per AI request](ai-batch.md)), so a request deleting several objects is one Ctrl+Z.

## Code

`Ed_ObjDelete_f` in `games/warcraft-3/editor/ed_ai_obj.c`, beside the other `ed_obj_*` commands; the edit itself is
`Ed_ObjDelete` and `Ed_ObjOpDelete` in `ed_object.c`.

## Checks

`editor_ai_obj_delete.ed_obj_delete_takes_a_custom_object_out_undoably_and_refuses_a_standard_one`
(`games/warcraft-3/tests/test_editor_ai_obj_delete.c`, `tools/oww.py test commands 'editor_ai_obj_delete*'`), in
Reign of Chaos and The Frozen Throne, through the bridge's real mailbox: a custom item and unit made in one request,
the map saved with both and read back through the game's codecs, the item deleted (gone from `ed_obj_list` and
`war3map.w3t`, the unit kept, one edit), saved and read back without it, the refusals, undo and redo.
