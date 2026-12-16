# Follow agent

Open the **Agent** tab in the bottom drawer and turn on **Follow agent**. A ring marks where the next
map edit will land. The camera pans there before the edit and keeps the current zoom and angle. For nearby
edits only the ring moves. The editor remembers the checkbox across sessions in `ed_agent_follow`, initially off.

- Drag the view, pan with the keyboard or zoom during a pan to keep control until the next request.
  Clear the checkbox to stop following across requests.
- The [live bridge](ai-bridge.md) follows terrain strokes, doodads, units, regions, cameras, object moves,
  removals and placed unit properties. A rectangle or scatter uses its centre. A scatter is a single operation.
  Queries, nonspatial changes and hand edits do not start a pan. Explicit `ed_camera` commands still set the view.
- A request with [one undo step](ai-batch.md) still has one step, even when its edits appear separately.
  [Ask first](agent-review.md) still offers one decision at the end. If you edit the map or switch tabs
  during a pan, the editor stops the pending command and the remaining script with a revision error.
  The agent can inspect `ed_changes` and plan from the new revision.

## Timing and ownership

`games/warcraft-3/editor/ed_agent_follow.c` handles timing for the current request. A spatial command calls
`Ed_FollowPoint` after reading its arguments and before mutating the document, allocating records or drawing
random variations. On a yield it returns immediately. The host's `editorImport_t.DeferCommand` (editor API 16)
puts the original buffered command back ahead of the next line, preserving quotes and order. The editor loop
processes input and draws a frame before trying it again. The ring is a viewport overlay and never selects a
record. `Ed_Changed` cancels a pending line on an intervening change because an index may now name another object.

Pan time is shared across the script with a seven-second budget so long batches can still finish within the
bridge client's usual 15-second timeout. Once that budget runs out, remaining edits proceed at normal speed.
For long jobs, send short, named requests grouped by location. This also makes individual areas easier to undo.

Run `python3 tools/oww.py test commands 'editor_agent_follow.*'` to exercise the checkbox, intermediate
frames, a terrain and doodad batch, undo, camera takeover and an interrupted deletion in both editions.
