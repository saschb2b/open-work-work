# Warcraft III Selection Limit

One selection holds 12 units in 1.29.2 and 24 in Reforged, since patch 3.0.0. Each player chooses for themselves, up to
what the host allows (owner's decision of 2026-12-19, #2966):

| The host's `wc3_selection_limit` | A player's `cl_selection_limit` | One selection of that player holds |
|---|---|---|
| 24, the default | 24, the default | 24 |
| 24 | 12 | 12 |
| 12 | either | 12, as everybody |

The player's choice is "Select up to 24 units at once" on the Options page Interface. It is `CVAR_USERINFO`: the client
tells the game before `begin` and again when it changes, in a game too (`G_SetSelectionLimit` in
`games/warcraft-3/game/player/selection_prefs.c`). Before, only the host's value counted. A guest's own did nothing,
and a player who wanted 12 had to set both cvars at the console.

`G_SelectionLimit(client)` answers for one player and is what every place in the game asks: the select command, the
script's `SelectUnit`, the panel. Only 12 and 24 have a layout in the panel. Any other value of the host's (18, say)
falls back to 24 with one line on stderr per distinct value; a player's of no more than 12 is 12, and more is 24. The
game's selection buffers hold 24, the generic client's 64, where `cl_selection_limit` takes any number from 1
([shared input](../../architecture/shared-input.md)) and also caps what the client shows until the game has answered.

`G_UpdateClientSelections` takes away the units above a lowered limit in the next frame, emits their deselected events
and sends the client the selection, portrait and commands that are left. It keeps the units that sort first under
`G_CompareSelectionOrder` (priority, level, rawcode), so a Hero among 23 escorts stays. A
[control group](control-groups.md) keeps all its members: its key selects the first 12 of 24, and all of them again
once the limit is back at 24.

Marquee selection gathers and sends up to 63 candidates to the server. Snapshot `EF_UNIT` marks gameplay units, while recipient-relative `EF_ALLIED` distinguishes allies from passive neutrals. `R_EntitiesInRect` returns player-owned units first, then allied units, then other units, followed by scene props and structures. Entity flags are 32-bit on protocol 18 so these markers survive the snapshot. This ordering keeps early map entities and unrelated units from crowding the player's force out of the bounded candidate list, while still allowing hostile-unit and structures-only selection. The server filters every candidate for visibility, eligibility, and control before applying the configured limit; the client prediction remains capped by `cl_selection_limit` until authoritative reconciliation. The 63-candidate cap leaves one of the command parser's 64 tokens for the `select` command name. If more than 63 player-owned or allied units overlap the marquee, the candidate cap still applies.

At 2–12 selected units, the multiselect panel uses the original 6×2 layout. At 1024×768 its first tile starts around
x 398, y 643, with a 40 px horizontal pitch. Each portrait has a separate framed life bar below it, and the focused
subgroup's glow surrounds both. The game sends the portrait and bar art in the layout's texture slots and the bar
height in its value. The stock skin's `GroupButtonBorder` path omits the asset's `CommandButton` directory.
The client uses the same portrait rect and offsets for hit tests and drawing, with current health from snapshots.

At 13–24 selections, the panel uses the existing Open Work Work 8×3 compact grid. Visual inspection at
640×480 is required.

Tests: `t_selection_prefs.c` (two players with different choices, the host at 12, a lowered choice, control groups) and
`wc3_api.selection_limit_*`. Manual checks for the panel: box-select 12/13/18/24/25 units; validate cap, 8×3 icons,
click targets, bars and subgroup highlight; use Tab, Shift-click, double-click collapse, group assign/recall and
movement/attack orders, at 640×480 too.

```bash
python3 tools/oww.py test wc3-engine 'wc3_selection_prefs.*'
```
