# One undo step per AI request

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

An AI request that plants a forest places hundreds of doodads. Each placement was its own entry of the undo
history: Ctrl+Z took back one tree, and since the history holds 256 edits (`ED_MAX_HISTORY`), a request of 300 trees
pushed every edit made before it out of reach. `ed_begin` and `ed_end` make the edits between them one entry.

| Command | What it does |
|---|---|
| `ed_begin` | Opens a batch on the open map, or one level deeper in an open one. Without a map: `batch none`, no error |
| `ed_end` | Closes one level; the last puts the batch's edits into the history as one edit (`batch end edits=N history=done/count`). With no batch open: `batch none` |

Each edit is applied when its command runs, with its pathing, shadows and live viewport update, exactly as alone;
only its place in the history waits. `ed_end` pushes the edits as one `CMD_GROUP` (one edit alone stays itself), which
undo runs back last edit first and redo forward. Any edit can be in a batch: placements, moves, deletes, terrain,
Object Editor fields, triggers, player and map properties.

`tools/oww.py editor` and the MCP tool `editor_run` wrap every request in `ed_begin` and `ed_end`, so one request is
one Ctrl+Z. `--no-batch` (CLI) or `batch: false` (MCP) sends the commands as they are.

## Rules

- **A batch belongs to its map.** It is known by the document's `war3map.w3e`; switching to another map's tab closes
  it first, so its edits join the right history.
- **Nothing waits behind an open batch.** Undo and redo close it first (undo then takes it back whole), so does every
  write (save, save as, test-play: the saved state is a point of the history) and closing the map. While it is open
  the map counts as changed, Undo is possible and Redo is not: the batch ends the redo branch when it joins.
- **A batch nobody closes** is closed by the next of those, so a request that stopped half way still leaves one
  undoable edit.

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_batch.c`, `ed_batch.h` | The batch, `ed_begin`, `ed_end`; `Ed_BatchTake` called by `Ed_Push` |
| `games/warcraft-3/editor/ed_doc.c` | `Ed_Push` hands an edit to the batch; undo, redo, write and close end it |
| `games/warcraft-3/editor/ed_tabs.c` | A tab that leaves ends its map's batch |
| `games/warcraft-3/editor/ed_group.c` | Runs the batch's group; selects only records a group's moves, placements and deletes hold |
| `tools/oww_editor.py` | `batched()`: a request between `ed_begin` and `ed_end` |

- **Checks:** `editor_batch.edits_between_ed_begin_and_ed_end_undo_as_one`
  (`games/warcraft-3/tests/test_editor_batch.c`, `make test-commands`) runs batches from the command buffer in the
  host's real loop in both editions: placements and a terrain edit undo and redo as one, 300 placements nested one
  level are one entry with the batch before them still in the history, and an unclosed batch is ended and taken back
  by one undo. `tests/test_oww_editor.py` checks the client's wrapping and `batch: false`.
- **Groups select only records.** A group (a selection's move or delete) selects its edits' records after undo or
  redo by `layer:index`. Groups held only moves, placements and deletes before; a batch's terrain or file edit, read
  as a delete, would have selected whatever record its command's index named, so only moves, modifies, placements and
  deletes select now.
