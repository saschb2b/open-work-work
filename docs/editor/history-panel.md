# The History panel

Part of the [map editor](../editor.md), beside the [Agent panel](agent-panel.md).

The Agent panel shows what an AI did request by request, and the Edit menu names only the next step to undo. Neither
showed the AI's and the user's edits in the one order Ctrl+Z takes them back. World Editor 1.29.2 has no such window;
the design follows Photoshop's and Blender's undo history.

## What the user sees

- **A bottom-dock tab, "History"**, after Console and Agent (`wc3.history`, order 2).
- **One row per step of the map's undo history, newest first**, as the Agent panel's cards, so the latest step is in
  view without scrolling. The last row, **Start of history**, is the map before the oldest step kept (the history
  keeps `ED_MAX_HISTORY` steps).
- **Each row:** a badge, **AI** (a bridge request's step, `edCmd_t.req` set) or **You**; the step's name as the Edit
  menu shows it (`Ed_CmdText`), without the `AI: ` prefix, which the badge says (`Shop area (3 edits)`); and
  **undone** on the right of a step Redo would put back.
- **The row of the map as it is now** is highlighted; undone rows are muted and say "undone" in words, so the state
  does not rest on color alone.
- **A click on a row undoes or redoes to it.** It asks nothing: the jump is itself undone with a click (undo beats
  confirm, game-design skill, `interface/guidance-and-feedback.md`). The tooltip says which it does.
- **No jump while an AI request runs or a batch is open:** every row is greyed, its tooltip says to wait. The history
  is still growing then, and Undo would close the request's batch under it.

## Implementation notes

- The rows are drawn with `nk_selectable_label`. An undone row gets a muted text color pushed on
  `style.selectable.text_normal`, not `Ed_Grey`: `Ed_Grey` also calls `nk_widget_disable_begin`, which made the rows
  the user most wants (Redo targets) unclickable.
- An empty cell is an empty `nk_label`, not `nk_spacing`: Nuklear's `nk_spacing` in a static row's last cell
  allocates the next row, which put a blank row under every step (two rows apart at 1920x1080).
- The hovered row's tooltip opens after every row, not as a popup in the middle of a row's layout.
- A jump calls `Ed_Undo` or `Ed_Redo` until `ed.doc.done` is the row's index, and stops if neither moves it.

## Code and checks

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_history.c`, `ed_history.h` | The panel, registered by `Ed_AgentInit` after the Agent tab |
| `games/warcraft-3/editor/ed_ui.c` | `Ed_CmdText`, the Edit menu's name of a step, shared with the panel |
| `games/warcraft-3/editor/ed_batch.h` | `ED_BATCH_AI`, the prefix of an AI step's name |
| `games/warcraft-3/editor/ed_agent.c` | `Ed_AgentChip`, the badge |

- `editor_agent_history.a_failed_request_is_one_step_and_the_history_panel_jumps`
  (`games/warcraft-3/tests/test_editor_agent_history.c`, `tools/oww.py test commands 'editor_agent_history*'`), both
  editions: rows newest first with 2 AI and 1 You badges, "undone" on the reverted request, a click on Start of
  history undoes to the map as opened, a click on the first request redoes up to it.
