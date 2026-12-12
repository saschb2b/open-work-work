# Working beside the user: revisions, changes and creation numbers

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

The bridge runs in the editor the user has open, so the AI's edits show up on the next frame. The other direction
was missing. The AI had no way to learn what the user did between its requests except by reading the whole map
again. Worse, `ed_move_obj`, `ed_delete_obj` and `ed_unit_prop` named a record by its index in `ed_list`, and an
index the AI had read named a different record once the user deleted one before it. The AI then moved or deleted the
wrong object without any error. Three pieces close that gap:

| Command | Arguments | What it does |
|---|---|---|
| `ed_changes` | `[since]` | Lists every change after revision `since` (0: all it remembers), oldest first |
| `ed_expect` | `<rev>` | Lets the rest of the request run only while the map is at `rev`; otherwise drops it |
| `ed_move_obj`, `ed_delete_obj`, `ed_unit_prop` | `#N` where they took an index | Names the record by its creation number |

## The revision

The map has a revision that goes up by one at every change: an edit (also one inside an open batch), an undo, a redo,
another map opened, closed or brought to the front by its tab. It never goes back, across maps and tabs. `ed_info`
shows it (`rev=R`), and so does every `ed_end`, which `tools/oww.py editor` and the MCP tool append to each request
(`batch end edits=N history=done/count rev=R`). The AI keeps the last revision it saw.

## `ed_changes`

```text
changes rev=14 since=11 count=3
change rev=12 by=user act=edit kind=delete doodads=#7
change rev=13 by=user act=edit kind=terrain area=-512,-256,0,128
change rev=14 by=ai act=undo kind=place doodads=#9,#10
```

- `by=ai` for a change made while a bridge request ran, `by=user` for everything else. A change the user makes during
  a request that waits across frames (`wait`, `ed_stroke`, `ed_click`, `ed_camera`) counts as the AI's. Each edit of
  the history keeps who made it (`edCmd_t.req`), and `ed_undo` from the bridge stops at a `by=user` edit unless its
  last word is `force` ([the Agent panel](agent-panel.md#who-made-an-edit)).
- `act` is `edit`, `undo`, `redo` or `map`. After `map` the AI reads the map again (`ed_info`, `ed_list`).
- `kind` lists the edit kinds of the change: `move`, `delete`, `place`, `modify`, `props`, `objects`, `script`, `files`,
  `resize`, `misc`, `triggers`, `terrain`, `tileset`, `replace_tiles`, `replace_cliffs`. For a group (a selection
  moved or deleted together, or one AI request) it lists the kinds of the edits inside it.
- `doodads=`, `units=`, `regions=` name the placed records the change touched by creation number, up to 16 per layer,
  then `+N` for the rest. `cameras=` names cameras by index, as they have no creation number.
- `area=x0,y0,x1,y1` is the world rectangle of terrain vertices the change touched.
- The editor remembers the last 256 revisions. When `since` is older than that, the header says `lost=1` and the AI
  reads the map again. One answer holds at most 200 changes; `next=R` then gives the `since` of the next call.

## `ed_expect`

Put `ed_expect <rev>` at the start of a request that relies on what the AI read at revision `rev`. While the map is
still at `rev` it replies `expect rev=R` and the request runs. Otherwise it replies with an error naming the current
revision and the `ed_changes` call that lists what happened in between. The rest of the request is dropped from the
command buffer (`ClearText` in `editorImport_t`, `Cbuf_Clear`), so nothing the AI planned lands on a map that has
changed since. The batch that `ed_begin` opened is closed, so no batch stays open waiting for an `ed_end` that will
never run.

```text
ed_expect 11
ed_move_obj doodads #9 256 256   // runs only if nothing changed since revision 11
```

## Creation numbers

World Editor gives each placed unit and doodad a creation number (`editorId` in `war3mapUnits.doo` and `war3map.doo`,
the `0003` in `gg_unit_hfoo_0003`), and each region one (its index in `war3map.w3r`). The number stays with the
record when other records come and go, through undo and redo, and across saves. `ed_list` shows it as `ref=#N`, and
so do the replies of `ed_spawn`, `ed_doodad` and `ed_region`. `ed_move_obj`, `ed_delete_obj` and `ed_unit_prop`
take `#N` wherever they took an index, and a plain number is still an index.

- `#N` that no record has is refused (`no record is #N`), and so is one several records share (`K records are #N;
  name one by index`): maps written by other tools can carry duplicates.
- Cameras have no creation number, so `#N` is refused for them. Name a camera by its index together with
  `ed_expect`.

## Code and checks

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_changes.c`, `ed_changes.h` | The revision, the ring of the last 256 changes, `ed_changes`, `ed_expect`, `Ed_RecRef` |
| `games/warcraft-3/editor/ed_doc.c` | `Ed_Push` counts every edit before a batch can take it; `Ed_History` puts it in the history; `Ed_Undo`, `Ed_Redo`, open and close count too |
| `games/warcraft-3/editor/ed_tabs.c` | A tab brought to the front counts as `act=map` |
| `games/warcraft-3/editor/ed_ai.c` | `#N` (`Ed_AIRef`), `ref=#N` in `ed_list` and the placement replies, `rev=` in `ed_info` |
| `client/editor.h` | `EDITOR_API_VERSION` 7: `BridgeBusy` (`CL_EditorBridgeBusy`) and `ClearText` (`Cbuf_Clear`) |

Checked by `editor_ai_changes.the_ai_learns_the_users_edits_and_names_records_by_creation_number`
(`games/warcraft-3/tests/test_editor_ai_changes.c`), through the real mailbox in both editions. The AI places two
doodads. The user deletes the first, which moves the second down the list. `ed_changes` names the user's delete by
creation number, `ed_expect` at the old revision drops the AI's move, and at the new one `#N` moves the right doodad.
Undo is listed as `act=undo`, naming the records it took back; its `ed_undo 3 force` takes the user's delete back
with the AI's edits.
