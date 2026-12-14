# The Scene Outliner

The left dock's list of everything placed on the map's shown layers: units, regions, cameras and doodads, in that
order (doodads, the most numerous, last). It is the platform's Scene Outliner ([platform](platform.md)) filled by
`games/warcraft-3/editor/ed_outliner.c`; names, badges and colours come from `ed_names.c`, the same answer the
[Inspector](inspector.md) and the properties dialog ([object properties](object-properties.md)) give.

## Every record has a row

The list has no cap. It once stopped at 2048 rows without a word, and (2)EchoIsles' 2588 records lost their scattered
doodads from it. A row is the record's layer and index (`edPick_t`, 8 bytes), grown with `realloc` as the map grows
(a failed allocation is logged and the list stays empty until it has room). A row's text is written only for the
rows on screen (`Edp_ListClipCompute`), or for every record while the search field filters, so a map of tens of
thousands of doodads costs a few hundred `snprintf` per frame.

The line over the list reads `N items`, or `M of N` while a search filters (`M` matched of the `N` records the shown
layers hold); `N` counts records only, so a [creep camp](creep-camps.md)'s row is not in it, while `M` counts every
row the search shows, a camp's row matched by its label too. `Ed_OutlinerCount()` and `Ed_OutlinerRow(i, &pick)` give the rows to code and tests.

## What a row says

| Layer | Badge | Text |
|---|---|---|
| Unit, item, start location | The owner's (below), on the player's colour with a solid 3-pixel edge; hovering it shows the owner's name | The Unit palette's name (a custom unit's name from the map's object data) and the id: `Footman (hfoo)` |
| Doodad, destructable | `D`, green | The Doodad palette's name and the id |
| Region | `R`, amber | The region's name |
| Camera | `C`, violet | The camera's name |
| [Creep camp](creep-camps.md) | The number of its creeps, on the minimap's difficulty colour | `Level 7 · Items Dropped: Level 2`; its creeps follow it indented, and a click selects them all |

The search matches the text with the Command Palette's fuzzy scorer (`Edp_FuzzyScore`), so a name or an id finds a
row. `Ed_OutFormat` writes badge and text for both; the Command Palette's search reads the same function, so its
signature stays.

### The owner badge

A unit's badge is cut from World Editor's own name of its owner (`Ed_OwnerName`, the properties dialog's name, see
[the Inspector](inspector.md#owner)), so it follows the install's language instead of a number of the editor's own:

- the first letter of the name's first word, then the digits of its second word, or that word's first letter when it
  has none: `Player 1 (Red)` gives `P1`, `Neutral Passive` `NP`, `Neutral Hostile` `NH`;
- a name of one word gives its first two letters, a name that is a number the number;
- letters are taken whole in UTF-8, so a German, Russian or Korean name gives a badge in its own script.

The colour is the player's team colour (`re->TeamColor`) for the players before the neutral slot
(`W3_NeutralSlot`: 12 in a classic map, 24 in a wide one) and the theme's muted text for the neutrals. The badge was
`U1`, `U13` and `U16` before, which read as unit numbers.

Pointing at the badge shows the owner's whole name as a tooltip. The badge asks Nuklear whether its own widget is
hovered (`nk_widget_is_hovered`, which is false while another window is the active one at the pointer), not whether
the pointer is inside its rectangle: a module window (Import Manager, Sound Editor) takes the workspace's whole centre
band (`Ed_WorkspaceCenterRect` is the window's width), so it lies over the Outliner, and the bare rectangle test once
opened "Neutral Passive" over the module's list (#1497). A panel's tooltip uses the widget test for that reason.

## Last AI request

The pills over the list filter it by layer: All, Unit, Dood, Reg, Cam. The sixth, **AI**, lists only the records the
newest AI request touched (the [Agent panel](agent-panel.md)'s newest card on the open map whose edits stand, so a
card taken back by Revert or Reject gives the list to the request before it). Each record is listed once, in the order
the request touched it, while it is still on the map: a request that placed a doodad and then moved it has one row,
and a record it deleted has none. A read-only request leaves no card, so the list stays as it was.

- The line over the list names the request: `Last AI request: Two trees (2 items)`, or `M of N` in the brackets while
  the search filters. With no such request it says `No AI request has touched this map's records`.
- The rows come from the card's records (`ED_AGENT_REFS`, the first 512 it touched; `Ed_AgentLast` and
  `Ed_AgentFind` in `ed_agent.c`), found by creation number each frame, so a record another edit moved or renumbered
  is still found.
- Clicks select as on any row: the AI pill, a click on the first row and Shift+click on the last select all the
  request touched.
- A pill's tooltip says what it filters. Each pill is its label's width and an equal share of the rest: six equal
  cells elided `Dood` to `Doo` in the left dock's 420 pixels at 1600x900. The pill says `AI`, as `Last AI` did not fit.

## Selecting from the list

| Action | Does |
|---|---|
| Click | Selects the row's record alone and brings the Inspector forward |
| Ctrl+click | A doodad or unit joins the selection, or leaves it when already in it |
| Shift+click | The rows from the last one clicked to this one become the selection |
| Ctrl+Shift+click | Those rows join the selection |
| Double-click | Selects the row and moves the view to it (View Selection) |

The set is `ed_select.c`'s, the one the viewport draws and Delete, Cut and the properties dialog work on; regions and
cameras are never in it and are selected alone. The clicked row is the main object, the one the Inspector shows.

Shift in the list is a range, as in Unity's Hierarchy, Unreal's Outliner and every file manager, while Shift in the
viewport toggles one object ([selection](selection.md)): a list has an order to take a range of, the map does not.

## Code and tests

- `games/warcraft-3/editor/ed_outliner.c`: the rows, the badge and the clicks.
- `games/warcraft-3/editor/ed_names.c`: `Ed_OwnerName`, `Ed_OwnerTag`, `Ed_OwnerColor`, `Ed_UnitObjOf`,
  `Ed_DoodadObjOf`.
- `games/warcraft-3/tests/test_editor_outliner_rows.c`: 2100 doodads added to the pathing map list whole, with the
  last one last, `M of N` and nothing past the end; the badges and their tooltips from the fixture's player names
  (`Spieler 1-R` gives `S1`; The Frozen Throne's fixture strings lack `WESTRING_PLAYER_15`, whose key gives `WE`);
  click, Ctrl, Shift and Ctrl on a selected row, in Reign of Chaos and The Frozen Throne.
- `games/warcraft-3/tests/test_editor_agent_outliner.c`: the AI pill lists no rows before any request and says so,
  then a named request's two placed doodads (one also moved) and not the user's hand placement after it, a later
  request's one moved doodad, and the first request's again once the later one is reverted from its card; a search
  still filters it. Both editions, requests through the bridge's real mailbox.
- `games/warcraft-3/tests/test_editor_tip_under_window.c`: with the Import Manager over the badge the pointer there
  opens no tooltip; with the window closed the same point opens it.

```bash
tools/oww.py test commands 'editor.the_outliner*'
```
