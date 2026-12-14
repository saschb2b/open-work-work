# One undo step per AI request

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

An AI request that plants a forest places hundreds of doodads. Each placement was its own entry of the undo
history: Ctrl+Z took back one tree, and since the history holds 256 edits (`ED_MAX_HISTORY`), a request of 300 trees
pushed every edit made before it out of reach. `ed_begin` and `ed_end` make the edits between them one entry.

| Command | What it does |
|---|---|
| `ed_begin ["label"]` | Opens a batch on the open map, or one level deeper in an open one. Without a map: `batch none`, no error. A label (the outermost level's, its words joined, 63 characters) names the batch: `batch begin depth=1 label="Shop area"` |
| `ed_end` | Closes one level; the last puts the batch's edits into the history as one edit (`batch end edits=N history=done/count`). With no batch open: `batch none` |

Each edit is applied when its command runs, with its pathing, shadows and live viewport update, exactly as alone;
only its place in the history waits. `ed_end` pushes the edits as one `CMD_GROUP` (one edit alone stays itself), which
undo runs back last edit first and redo forward. Any edit can be in a batch: placements, moves, deletes, terrain,
Object Editor fields, triggers, player and map properties.

`tools/oww.py editor` wraps every request in `ed_begin` and `ed_end`, so one request is one Ctrl+Z. `--no-batch`
sends the commands as they are. `--intent` becomes the label: the Edit menu then offers `Undo AI: Shop area (3 edits)` instead of the first edit's name,
and the [Agent panel](agent-panel.md) names the request's card after it.

## Rules

- **A batch belongs to its map.** It is known by the document's `war3map.w3e`; switching to another map's tab closes
  it first, so its edits join the right history.
- **Nothing waits behind an open batch.** Undo and redo close it first (undo then takes it back whole), so does every
  write (save, save as, test-play: the saved state is a point of the history) and closing the map. While it is open
  the map counts as changed, Undo is possible and Redo is not: the batch ends the redo branch when it joins.
- **`ed_undo` and `ed_redo` in a wrapped request.** Both close the batch before they count (`Ed_UndoRedo` in
  `ed_ai.c`), so `ed_redo` sent as the CLI sends it, between `ed_begin` and `ed_end`, redoes. A batch with no
  edit yet joins nothing and keeps the redo branch; one whose edits came before the `ed_redo` ends it, as any edit
  does, and the reply is `redone 0`. Before, `ed_redo` replied `redone 0` in every wrapped request: `Ed_CanRedo`
  refuses while a batch is open, and the batch `ed_begin` had opened still was, so `Ed_Redo`, which closes it, never
  ran.
- **A batch nobody closes** is closed by the next of those, so a request that stopped half way still leaves one
  undoable edit. A bridge request's batch closes when the request ends ([the Agent panel](agent-panel.md#who-made-an-edit)),
  so a batch never spans two requests.
- **A batch belongs to its maker.** It keeps the request that opened it (`edCmd_t.req`, 0 for the user), and its
  group carries it. An edit by anyone else ends the batch first and lands after it alone, so a hand edit after a
  request that left its batch open is no longer taken back with the AI's edits. While the batch's request still runs,
  the user's edit splits it instead: the edits so far are one step, the user's its own, and the batch stays open for
  the request's next edits ([who made an edit](agent-panel.md#who-made-an-edit)).
- **Its name.** A labelled batch is a group even with one edit, so the label stays (`Ed_BatchText`). An AI batch
  without a label is `AI: <first edit's name> (N edits)`. The user's groups keep World Editor's names.
- **The last edit is the batch's.** While a batch is open, `Ed_UndoCmd` (the Edit menu's "Undo ..." and what
  `ed_spawn` and `ed_place` report) is the batch's last edit (`Ed_BatchLast`), the one Undo takes back first. Before,
  it read the history's top: on a map with no edit yet that was `history[-1]`, and `ed_begin; ed_spawn ...`, what the
  CLI sends, crashed the editor; on a map with edits `ed_spawn` named an older edit's unit.
- **A request leaves the user's tool alone.** `ed_spawn` chooses its unit in the Unit palette to place it, then puts
  back the palette, the chosen doodad and unit, the Unit palette's owner, race and menus and the brush
  (`Ed_AIToolSave`, `ed_ai.c`), as Unity's and Unreal's scripting never change the active tool. Before, the user's
  next click placed the AI's unit.

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_batch.c`, `ed_batch.h` | The batch, `ed_begin`, `ed_end`; `Ed_BatchTake` called by `Ed_Push` |
| `games/warcraft-3/editor/ed_doc.c` | `Ed_Push` hands an edit to the batch; undo, redo, write and close end it |
| `games/warcraft-3/editor/ed_tabs.c` | A tab that leaves ends its map's batch |
| `games/warcraft-3/editor/ed_group.c` | Runs the batch's group; selects only records a group's moves, placements and deletes hold |
| `tools/oww_editor.py` | `batched()`: a request between `ed_begin` and `ed_end`, with the intent as its label |

- **Checks:** `editor_batch.edits_between_ed_begin_and_ed_end_undo_as_one`
  (`games/warcraft-3/tests/test_editor_batch.c`, `make test-commands`) runs batches from the command buffer in the
  host's real loop in both editions: placements and a terrain edit undo and redo as one, 300 placements nested one
  level are one entry with the batch before them still in the history, and an unclosed batch is ended and taken back
  by one undo. `editor_ai_redo_batch.ed_redo_between_ed_begin_and_ed_end_redoes`
  (`games/warcraft-3/tests/test_editor_ai_redo_batch.c`) sends wrapped requests through the bridge's real mailbox
  in both editions: a placement undone, then redone by a request of its own, and an edit before `ed_redo` in one
  request ending the redo branch. `editor_ai_batch_spawn.*` (`test_editor_ai_batch_spawn.c`) spawns inside a batch
  on a map with no edit: the last edit is the new unit and the user's terrain brush is still chosen.
  `tests/test_oww_editor.py` checks the client's wrapping and `batch: false`.
- **Groups select only records.** A group (a selection's move or delete) selects its edits' records after undo or
  redo by `layer:index`. Groups held only moves, placements and deletes before; a batch's terrain or file edit, read
  as a delete, would have selected whatever record its command's index named, so only moves, modifies, placements and
  deletes select now.
