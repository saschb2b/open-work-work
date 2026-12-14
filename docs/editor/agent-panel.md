# The Agent panel

Part of the [map editor](../editor.md), for the [live AI bridge](ai-bridge.md).

The bridge let an AI build a whole map in the user's editor, but the user could not see it work. The Console stayed
"Ready", replies went to stderr and the mailbox only, a request's undo step was named after its first edit, and the
user had no way to point at things for the AI. The Agent panel is the feed of what the AI does, after Unreal Engine's
Multi-User activity feed and Unity's AI Assistant: one card per request, reviewed and taken back request by request.

## What the user sees

- **A bottom-dock tab, "Agent"**, beside the Console. The session's first request brings it to the front (and opens
  the drawer) once. After that the user's choice of tab stands.
- **The status bar's "AI working..." pill** while a request runs. Clicking it brings the Agent tab to the front.
- **One card per request that changes something, newest first** (the last 32). A request with a label, or one that
  edited, undid, redid or failed, has a card. One that only read (`ed_info`, `ed_list`, `ed_changes`, `screenshot`)
  is counted in the header (`2 requests, 14 read-only`) and leaves no card, while the pill still shows it
  working. An AI reads far more often than it edits: a card for each buried the edits, and a card that came and went
  within a frame flickered. Each card shows, in rows, as the bottom dock is about a third of the window wide (one
  row of everything overflowed into a scrollbar at 1600x900):
  - its **badge**: `Working...`, `Done`, `N errors`, `Reverted`, `Kept`, or with Ask first `Review` and `Rejected`;
  - its **name**: the label of `ed_begin "<label>"` (the CLI's `--intent`), else the
    request's first command that is not `ed_begin`, `ed_end`, `wait` or a comment;
  - its **chips** on the next rows, as many to a row as fit, what it touched: `+2 doodads`, `-1 unit`,
    `3 units changed`, `terrain`, `tileset`, `triggers`, `objects`, `map properties`;
  - its **buttons** on a row of their own;
  - its first **error** on a line under it.
- **Buttons on a card:**

| Button | What it does | Greyed when |
|---|---|---|
| Show | Selects the doodads and units the request touched that are still there (else a region or camera it touched) and frames them and its terrain (at least 512 world units across) | Its map is not the one in front |
| Revert | Undoes the request's history entries while they are what Ctrl+Z takes back next | A later change sits on top, a request is running, or a batch is open |
| Restore | After Revert: redoes them | An edit since ended the redo history |
| Keep | Accepts the request: the card offers no Revert any more | |
| Accept, Reject | With Ask first on, a request waiting for review: keeps its edits, or takes them back ([Ask before applying](agent-review.md)) | Reject: a later change is on top |

  Revert, Restore and Keep show only on a card whose request made edits. Undoing an edit of the user's in between
  makes the request's entries top again, so Revert comes back.
- **Ask first** in the panel's header ([Ask before applying](agent-review.md)), **Pin selection / Unpin**, and **Clear**,
  which drops every finished card. The header is one row: the drawer opens 180 pixels tall, and each header row is a
  row of cards less. Its counts no longer say `(1 running)`: the pill and the card's badge say it, and Ask first
  needed the room.
- **The Outliner's AI pill** lists the records of the newest request whose edits stand
  ([Last AI request](outliner.md#last-ai-request)).

## Named undo steps

`ed_begin "<label>"` names its batch (see [one undo step per AI request](ai-batch.md)). The Edit menu shows an AI
request's step as `Undo AI: Shop area (3 edits)`, an unnamed AI batch as `Undo AI: Place Doodad (3 edits)`, one AI
edit as `Undo AI: Place Doodad`. A named batch of the user's own (a command file's) is `Shop area (3 edits)`. The
user's edits keep World Editor's names. A named batch is a group even with one edit, so it keeps its name
(`Ed_BatchText` in `ed_batch.c`).

## Who made an edit

- **`edCmd_t.req`** is the serial of the bridge request that made an edit (`Ed_AgentReq`), 0 for the user's.
  `Ed_Push` stamps it, and a batch's group takes its batch's. Revert reads it at the top of the history.
- **`ed_undo` from the bridge stops at the user's edit**, an entry with `req` 0 (`by=user` in
  [`ed_changes`](ai-changes.md)). Without the guard, an AI that miscounted its own edits took the user's work back
  without a word. The guard replies an error, `ed_undo: the next edit to undo is the user's ...; 0 of 1 undone`, and
  the request is `ok:false`. `ed_undo [count] force` takes the user's edits back too. A command file
  (`com_cmdfile`) is the user's own script and is not held.
- **A request's batch ends with the request.** A request that opened a batch and never sent `ed_end` (it failed half
  way, or its script lacked the line) has its batch put into the history when the host ends it (`Ed_AgentEnd` calls
  `Ed_BatchEndReq`). Its card shows its errors, its partial edits are one undo step named after its label, and Revert
  works at once. Before, the batch stayed open until the user's next edit, and Revert was greyed meanwhile.
- **A hand edit ends an AI batch left open** (by a command file, or a request of an older host). An edit by someone other than the batch's maker (`req` differs) closes
  the batch first and lands after it alone (`Ed_BatchTake`). Before, a request that left its batch open swallowed
  the user's next edit, and Ctrl+Z or Revert took it back with the AI's.
- **A hand edit while a request runs is the user's, and splits its batch.** During a request's `wait`, `ed_stroke`
  or `ed_click` frames the user can still click and type. The host marks the input it queued itself
  (`editorImport_t.EventScripted`, `EDITOR_API_VERSION` 15, `cl_editor_input.c`), and `ed_agent_input.c` keeps whose
  gesture an edit belongs to: the event that started it (a press, a key, typed text, the wheel), also for the frames
  after it, in which Nuklear acts on a click or a brush paints while its button is held. A pointer's move belongs to
  the gesture it moves in, so the user's mouse over a request's `ed_stroke` leaves the stroke the request's. Edits
  made while commands run are the request's, as before. An edit by hand is stamped `req` 0 (`by=user` in
  `ed_changes`) and leaves the card's chips alone. The request's open batch splits around it (`Ed_BatchPut`,
  `ed_batch.c`): what the request did before is one undo step, the user's edit one of its own, and what the request
  does after it a second step under the same label (`AI: Shop area (2 edits)`, `Delete`, `AI: Shop area (1 edit)`).
  Revert takes back the request's last step and stops at the user's edit, as for any edit of the user's on top.
  Before, the host's scripted events came in as SDL events exactly as a hand's, so the user's edit joined the AI's
  batch and Ctrl+Z or Revert took it back with the AI's. A Ctrl+Z by hand during the request still closes its batch,
  as undo always does.

## Pointing the AI at things

`ed_context` replies one line: the user's selection and the view's middle, or what the user pinned for the open map.

```text
context pinned=0 point=192,-64 doodads=#12,#13 units=#4
```

- **`point`** is the view's middle, the point the user looks at.
- **Records:** `doodads=`, `units=` and `regions=` name the selected records by creation number (`#N`, as
  `ed_move_obj` takes them), `cameras=` by index. Doodads and units come from the selection set; a region or camera
  comes from the one the selection names. A layer holds at most 64, then `+N`.
- **Pin selection** keeps the selection and the view's middle, so the user can click on while the AI works from the
  pin (`pinned=1`). A line under the header then says what is pinned (`pinned for ed_context: 2 doodads around 192,-64`). Unpin
  drops it.

## The host's part

`editorExport_t` gained `BridgeBegin(id, cmds)` and `BridgeEnd(ok)` (`EDITOR_API_VERSION` 9, `client/editor.h`).
`CL_EditorBridgePoll` calls the first before the request's first command runs, and `CL_EditorBridgeFrame` the
second once `response.json` is written. Watching `BridgeBusy` cannot do this: the host can read the next request in
the frame right after it wrote the last answer, and the editor would merge the two. The editor counts a request's
errors from its own `Ed_ReplyError`, and an `ok:false` with none of them, such as an unreadable request, as one.

## Code and checks

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_agent.c`, `ed_agent.h` | The cards, the panel, the pill, Show, Revert, Restore, Keep |
| `games/warcraft-3/editor/ed_context.c`, `ed_context.h` | `ed_context`, Pin selection |
| `games/warcraft-3/editor/ed_batch.c` | `ed_begin "<label>"`, a group's label and `req`, `Ed_BatchText`, a hand edit ending an AI batch |
| `games/warcraft-3/editor/ed_doc.c` | `Ed_Push` stamps `edCmd_t.req` |
| `games/warcraft-3/editor/ed_changes.c` | `Ed_ChangeRef`, `Ed_ChangeArea` (shared with the cards), `Ed_Changed` feeds the running card |
| `games/warcraft-3/editor/ed_ai.c` | `ed_undo ... force`; `Ed_ReplyError` counts on the card |
| `games/warcraft-3/editor/ed_viewsel.c` | `Ed_ViewRect`: Show frames a rectangle as a region's View Selection does |
| `client/cl_editor_bridge.c`, `client/editor.h` | `BridgeBegin`, `BridgeEnd` |
| `tools/oww_editor.py`, `tools/oww.py` | `--intent`: `ed_begin "<intent>"`, its quotes and line breaks made harmless, 63 characters at most |

- `editor_agent.the_agent_panel_shows_names_reverts_and_keeps_ai_requests`
  (`games/warcraft-3/tests/test_editor_agent.c`, `make test-commands`) sends requests through the real mailbox in
  both editions. A named request shows working with the pill, then done with `+2 doodads` and `terrain`, and the
  Edit menu says `AI: Shop area (3 edits)`. Show selects and frames its doodads. Revert greys under a later request
  and under the user's edit, and comes back when the user undoes it. Revert, then Restore, then Revert. `ed_undo`
  refuses the user's edit until `force`. Keep.
- `editor_agent_context.ed_context_tells_the_selection_and_pin_keeps_it`
  (`games/warcraft-3/tests/test_editor_agent_context.c`): two selected doodads by creation number and the view's
  middle; pinned, they stay after the user selects nothing; unpinned, they go.
- `editor_agent_split.a_hand_edit_while_a_request_runs_splits_its_batch`
  (`games/warcraft-3/tests/test_editor_agent_split.c`): a request's scripted `ed_key delete` joins its batch, the
  user's Delete pressed during its `wait` (through SDL's own queue) is the user's, and the request's batch is two steps
  around it; `ed_changes` says `by=user` and `by=ai`.
- `editor_agent_history.a_failed_request_is_one_step_and_the_history_panel_jumps`
  (`games/warcraft-3/tests/test_editor_agent_history.c`): a named request of 3 edits is one step with its label; a
  hand edit after it keeps World Editor's name; a request that fails after 2 edits without `ed_end` is `1 error`, its
  2 edits one step, and Revert takes back exactly those. The [History panel](history-panel.md) then lists them.
- `tests/test_oww_editor.py`: `intent` reaches `ed_begin` from the CLI function, made harmless and cut, and is
  dropped with `batch=False`.

## Not built yet

