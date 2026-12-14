# Ask before applying

Part of the [map editor](../editor.md), for the [Agent panel](agent-panel.md) and the [live AI bridge](ai-bridge.md).

The Agent panel's Revert takes a request back after the fact. Some users want to approve each AI request first. With
**Ask first** checked in the Agent panel's header, an AI request that edits the map waits after its last command
until the user presses **Accept** or **Reject** on its card.

## What the user sees

- **Ask first**, a checkbox in the Agent panel's header. Off by default. It is saved as the archived cvar
  `ed_agent_ask`, so it lasts into the next session.
- **A request that waits** keeps its edits on the map, each doodad and unit boxed and its regions' and terrain's
  rectangles outlined in the theme's warning color. Its card's badge says **Review**, so the state is in words as
  well as color. The header says `(1 waiting for review)`, the status bar's pill says **AI waiting for review**, and
  the Agent tab comes to the front.
- **Accept** keeps the edits. The card says `Kept` and the AI's answer is `ok:true` with
  `review accepted: the user kept its N edits`.
- **Reject** takes the edits back, as Revert does. The card says `Rejected` and the AI's answer is `ok:false` with
  `error: review rejected: the user took back its N edits`. The error is not counted on the card.
- **Show** still selects and frames what the request touched.
- **A hand edit while a request waits** belongs to the user (`req` 0), lands after the request's step in the history
  and greys Reject ("Your edit since is on top of it: undo that first"). Undoing it brings Reject back. Accept is
  always possible.
- A request that only reads, or ran with Ask first off, answers at once as before.

## Design calls

Retail World Editor has no AI, so these were decided with the game-design skill:

| Decision | Why | Reference |
|---|---|---|
| Ask first is off by default | Undo beats confirm: Revert already takes a request back. A gate on every request trains users to click through it | `interface/guidance-and-feedback.md` (error prevention and confirmation) |
| The waiting edits are applied, not previewed | The AI's own reads (`ed_list`, `ed_info`) and the user see the real result in place, and a preview would be a second rendering path beside the document's commands | `interface/guidance-and-feedback.md` (feedback carries information) |
| A hand edit while waiting is the user's and greys Reject | The undo history is linear. Rejecting under the user's edit would take theirs too, and accepting silently would be a hidden action. The tooltip says how to get Reject back | `interface/guidance-and-feedback.md` (user control and freedom) |
| Reject answers `ok:false` | The AI must learn that its edits are gone, or it builds on edits that are not there | `interface/guidance-and-feedback.md` (feedback) |
| A `Review` badge and a warning-colored outline | Never carry state on color alone | `interface/accessibility.md` |

The bridge can set any cvar, `ed_agent_ask` included. The editor reads it only at start, so a request cannot switch
the review off for itself, but Ask first is a review aid, not a security boundary.

## How it works

- **The host asks the module before it answers.** Once a request's commands, scripted input and screenshots are
  done, `CL_EditorBridgeFrame` (`client/cl_editor_bridge.c`) calls `editorExport_t.BridgeHold` (`EDITOR_API_VERSION`
  14). While it returns true, the host writes `response.json` once with `"pending":"review"` and the lines so far,
  and reads no next request. The final answer replaces it once the module lets go, and `BridgeEnd` follows as before.
- **The module holds a request that edited.** `Ed_AgentHold` (`ed_agent.c`): with Ask first on and at least one
  edit, the request's batch goes into the history (`Ed_BatchEndReq`), so Reject is a Revert and a hand edit lands
  after it. The card is `AGENT_PENDING`, and `Ed_AgentReq` is 0 while it waits, so every edit meanwhile is the user's
  and leaves the card's chips alone.
- **The client waits through a review.** `oww_editor.send` (`tools/oww_editor.py`) sees `"pending"` and gives the
  user `REVIEW_TIMEOUT` (1800 seconds) instead of the request's timeout. It prints one line to stderr meanwhile.

```json
{"id":"req-1","ok":true,"pending":"review","lines":["batch end edits=2 ...","review pending: 2 edits wait for the user's Accept or Reject"]}
```

## Code and checks

| File | Role |
|---|---|
| `games/warcraft-3/editor/ed_agent_review.c`, `ed_agent_review.h` | Ask first, `ed_agent_ask`, the outline on the map |
| `games/warcraft-3/editor/ed_agent.c` | `Ed_AgentHold`, Accept and Reject, the Review and Rejected badges, the pill's text |
| `games/warcraft-3/editor/ed_select.c` | `Ed_SelBox`, a selected record's box, which the outline draws too |
| `client/cl_editor_bridge.c`, `client/editor.h` | `BridgeHold`, the pending `response.json` |
| `tools/oww_editor.py` | `send(..., review_timeout=)` |

- `editor_agent_review.ask_first_holds_a_request_until_accept_or_reject`
  (`games/warcraft-3/tests/test_editor_agent_review.c`, `make test-commands`) clicks Ask first and sends requests
  through the bridge's real mailbox in both editions. A held request has its 2 doodads on the map and 2 outlines,
  the pending answer, Review, Accept and Reject, and the pill. A hand edit greys Reject, and undoing it brings Reject
  back. Reject takes the doodads back and answers `ok:false`. Accept keeps them and answers `ok:true`. With Ask first
  off again a request answers at once.
- `tests/test_oww_editor.py`: a pending answer is waited for past the request's timeout, up to the review's.
