# Leaderboards And Counted Objective HUDs

Open Work Work implements Warcraft III leaderboards as server-owned JASS state rendered through the stock `UI\\FrameDef\\UI\\LeaderBoard.fdf` frame. This covers campaign-style counted objectives such as a title plus a numeric row that changes as units are trained.

## Ownership

A leaderboard handle owns its label, display flag, style defaults, ordered items, colors, and requested row count. Each item owns a copied label, integer value, optional player number, item style flags, and optional label/value color overrides. The map/JASS script owns the actual counter; the leaderboard only stores and presents values supplied through natives such as `LeaderboardSetItemValue`.

The registry (`level.leaderboards`, `g_leaderboard.c`) has no count limit, as on retail: Sheep Tag AI Kilroy 2.0
makes a board with `CreateLeaderboardBJ` on every rescue and destroys none. Each board is its own heap block, so the
pointer a JASS light handle holds never moves; the list of pointers starts at `LEADERBOARD_CHUNK` and doubles
(`G_EnsureLeaderboards`). A board's `id` is its index in that list: the save id, the `PlayerSetLeaderboard` target
and what `G_LeaderboardIndex` checks a pointer against. `DestroyLeaderboard` keeps the block and marks it
free, and `CreateLeaderboard` reuses the first free block before growing. `G_ClearLeaderboardRegistry` frees every
block on map replacement, shutdown and load.

`PlayerSetLeaderboard` stores one leaderboard registry index per Warcraft player. A board is visible to a client only when that player is assigned the board and its per-client `LeaderboardDisplay(lb, true)` visibility bit is set. Global calls affect all client slots; calls in `GetLocalPlayer()` context affect only that player. Switching assignments does not destroy either board. Blizzard.j's `CreateLeaderboardBJ` is `CreateLeaderboard`,
`LeaderboardSetLabel`, `PlayerSetLeaderboard` for every player in the force, then `LeaderboardDisplay(lb, true)`, so
a map that calls it again shows each of those players the newest board and leaves the older ones hidden and alive.

## Implemented Native Surface

All 27 leaderboard natives registered by `api_module.c` are backed by state:

- create/destroy, display/query, item count, requested row sizing;
- add/remove/remove-player/clear;
- sort by value, player, or label in either direction, with tied rows in 1.29.2's order (see
  [Sort order of tied rows](#sort-order-of-tied-rows));
- player-item membership/index lookup;
- board label get/set;
- per-player assignment get/set;
- board title/value colors and board style flags;
- item value/label/style and item label/value colors.

Strings pass through `G_LevelString()` on mutation, so map `TRIGSTR_` strings follow the existing WTS path. Native item indexes are zero-based.

### Sort order of tied rows

1.29.2's `LeaderboardSortItemsBy*` is not stable. It is a selection sort that fills the board from its last row:
for p from the last row down to row 1, it takes the first row of 0..p that belongs last (the first largest when
ascending, the first smallest when descending) and swaps it with row p (`leaderboard_sort` in
`games/warcraft-3/game/api/api_leaderboard.h`). Five tied rows A-E come out B C D E A in either direction. Cube
Defense adds the player's row, then a "Round" row, both 0, and sorts descending: "Round" is on top.

Measured with probes `lb.w3m` and `lb2.w3m` (BootyBay, `LeaderboardAddItemBJ` for Players 1-6 labelled A-F, then
`LeaderboardSortItemsBJ` by value): all ten boards matched this model. A Lomuto quicksort fitted the first four and
failed three of the next six. Sorting by player has no ties, and ties under the label sort are not measured.
Test: `wc3_leaderboard_tie_order.*`.

## HUD

`UI_LoadHudLeaderboards()` loads the authored `LeaderBoard.fdf` root, backdrop, title, and list container. `LAYER_LEADERBOARD` is a dedicated server-authored layout layer appended after the timer-dialog layer, so leaderboard refreshes do not resend unrelated HUD panels.

The stock title/backdrop/container provide the board chrome, and the board keeps `LeaderBoard.fdf`'s width (0.17)
whatever its text, as 1.29.2 does ([#496](https://github.com/saschb2b/open-work-work/issues/496)). Runtime rows are
text frames parented to `LeaderboardListContainer`, written value first: the value right-aligned at its own
client-measured width, then the label, which runs from the board's left inset to just before that value and carries
`UILABEL_CUT_AT_WRAP`, so the client draws only the first line it would wrap to there. A value hidden by the row's or
the board's style is not written, and its label runs to 0.005 in from the board's right edge instead; a value hidden
by a transparent colour is still laid out, as a blank. The rows have the font of a multiboard's cells
(`UI_BoardRowFont`) and their [black shadow](../../ui-authoring.md#text-shadows) (`UI_BoardRowLabel`). The title is the script's label as written, never a `GlobalStrings.fdf` key
lookup: 1.29.2 draws `CreateLeaderboardBJ(..., "HARD")` as "HARD" though GlobalStrings has HARD "Hard" (probe map,
test `wc3_script_text_literal.*`), as it does script dialog texts ([JASS dialogs](jass-dialogs.md)).

The geometry, measured in retail on probe maps at 960 px per UI unit and, for the height and the rows, at 2000
([#2987](https://github.com/saschb2b/open-work-work/issues/2987), `tools/parity/probes/input-board-sizes.j`; constants in
`hud_leaderboard.c`):

| What | 1.29.2 |
|---|---|
| Board width | the FDF's 0.17 (a 156 px border) for "Player 1" and for a 50-character label; hiding values does not shrink it |
| Title | the FDF's TOPLEFT +0.02, -0.015; one line of its 0.011 font; a title that fits starts there |
| Place | right edge 0.005 in from the board column's; under a multiboard the two edges are in one line |
| Height | 0.036 + 0.013 for each row of `LeaderboardSetSizeByItemCount`, at most 48, whatever the board holds. One never sized is like size 0: its title alone, or one row without a title |
| Rows | from 0.003 below the title, 0.012 tall and 0.013 apart; labels and values 0.015 in from the edges. Those that fit are drawn: as many as the size, without a title one more, which is why Blizzard.j's `LeaderboardResizeBJ` takes one off |
| Long label | "This is a really long leaderboard label for width" with 12345 draws "This is a really", then 12345: cut 0.004-0.009 before the value's text |
| Word wider than the column | cut at its first letter that does not fit ("WWWW...") |
| Value hidden | the label runs to the backdrop's 0.005 inset from the right edge: Sheep Tag 8.0's rows, styled `true, false, false` on a board about 0.0365 wide, are cut about 0.0057 from its right edge to "She", "Wo", "Spi", "Wo" |
| `\|n` in a label | both lines draw, centred on the row, over the neighbouring rows |
| Below a timer dialog, no multiboard | left edge at the dialog row's left end, right edge on the board column's without its 0.005 inset: at 16:9 about 36 px wide at 720 px, the title's first letters, each row's value and no letter of its label ([Boards and timer dialogs](multiboard-and-texttag.md#boards-and-timer-dialogs)) |

The probes are copies of `Maps/(2)BootyBay.w3m` whose `main` starts a 0.5 s timer that builds the board with
`CreateLeaderboardBJ` and `LeaderboardAddItemBJ`; retail ran under GE-Proton's Wine on a hidden display, as in
[text line breaking](../../text-line-breaking.md#how-1292-was-measured).

`wc3_leaderboard_layout.*` holds the board to the FDF's width (a 0.165 fixture), the title to its inset and the
label to its value; `wc3_leaderboard_hidden_value.*` holds a label with its value hidden to the backdrop inset;
`wc3_board_places.*` holds the heights and rows by size; `renderer_font_cut_at_wrap.*` holds the cut.

The common campaign-counter case therefore renders as a stock leaderboard title plus a changing value without rebuilding the leaderboard handle.
When a board draws no item, the title remains visible and the empty list container is hidden.

`LeaderboardSetSizeByItemCount` sets the board's height and with it the rows that show; it does not mutate
`LeaderboardGetItemCount`. We fitted the board to its items and drew them all, whatever the size.

## Map Initialization

1.29.2 never shows a timer dialog, leaderboard or multiboard that the map displays while its `main()` runs. Probe maps
(Booty Bay with an injected `main()`) measured it: `CreateTimerDialogBJ`, `CreateLeaderboardBJ` or
`CreateMultiboardBJ` called in `main()` show nothing, while the same calls from a 0.5 s, 1 s or 2 s timer show the
board. Maps work around it with a 0 s timer, which shows.

`G_StartScripts` (`g_main.c`) sets a flag for as long as `main()` runs; `main()` is a coroutine, so the window covers the
`jass_runevents` call that runs it, not only `jass_callbyname`. `TimerDialogDisplay`, `LeaderboardDisplay` and
`MultiboardDisplay` return without effect while `G_RunningMapMain()` is true. A board made in `main()` can be displayed
later. A trigger that `main()` executes and that waits first (Legion TD's start trigger waits 1 s before its
"Game starts in" timer) displays after the wait, and shows, as in retail. Not measured: what `IsLeaderboardDisplayed`
and its siblings answer inside `main()` after such a call (ours: false). Test: `wc3_board_map_init.*`
(`t_board_map_init.c`).

## Save/Load And Reconnect

Save format version 162 persists the leaderboard registry as a count and that many boards (`F_LEADERBOARD_REGISTRY`), all item/style/color state, player assignments, and JASS `leaderboard` handle identity through stable registry indexes. Layout payloads are transient; load marks connected clients dirty so the board is republished on the next server frame. `ClientBegin` also publishes the assigned board for a joining/reconnecting client.

## Known Limits

- `showIcons` and per-item `showIcon` are stored but icons are not rendered: with them on, 1.29.2 draws a plain blue
  picture at each row's right end and moves the value left of it (`input-board-sizes.j`, stages 9 and 10).
- A row the script gives no colour draws its label and value in its player's colour (`WC3_PlayerColorRGB` of the
  player's `color`), and the rows of the four neutral players (24-27) draw black, as 1.29.2 does: a probe map (a copy of
  `(2)BootyBay.w3m` adding `LeaderboardAddItemBJ` rows, run in retail on a hidden display) drew Player 1 at
  (255,3,3), Player 2 at (0,66,255), Player 5 at (255,252,0) and Neutral Hostile's row invisible. That is why Sheep Tag
  sets its "Sheep:" and "Spirit:" rows to white. Rows of no player keep the FDF's item colour
  (`wc3_leaderboard_player_colours.*`).
- `LeaderboardSetLabelColor` and `LeaderboardSetValueColor` colour the rows the board has when they are called, over
  a row's own colour, and nothing else: rows added later keep their player's colour and the title keeps
  LeaderBoard.fdf's gold. The probe `tools/parity/probes/leaderboard-colours.j` (Lost Temple; four rows, the board
  colour set between the second and third) drew "before" and "red first" green, "after" in its player's purple,
  "red after" red and the title gold in 1.29.2 (2026-12-14). So the board keeps no colour of its own; Gem TD's
  `LeaderboardSetLabelColorBJ(board, 100, 100, 100, 0)` makes its gem rows white (`wc3_leaderboard_label_colour.*`).
- The title spans from its 0.02 inset to the board's right edge, left-justified, and is cut where it would wrap.
  1.29.2 centres an over-long title's first line in that span ("This is a very long" of a 47-character title); a title
  that fits starts at the inset in both. The client has no text frame that is as wide as its text up to a limit.
- Sheep Tag 8.0's board is about 36 px wide because it hangs from its timer dialog's row (the table's last row), not
  because its values are hidden: probe boards stayed 0.17 wide with every value hidden. Its title differs by one
  letter: 1.29.2 draws "Shee", whose last letter runs over the board's right border, and we cut it to "She" at the
  edge (measured 2026-12-14 at 1280x800, the game in a 1024x576 window).
- Only the player's assigned leaderboard is presented, matching the `PlayerSetLeaderboard` ownership model. Multiboard is a separate widget; see [multiboard-and-texttag.md](multiboard-and-texttag.md).

These limits do not block the counted-objective path where a campaign script creates a board, assigns it to the player, adds one numeric row, and updates that row from 0 through a target value.

## Regression Coverage

Tests cover creation, labels, item insertion/update, sorting with 1.29.2's tie order/player lookup, assignment/display state, and save/load restoration of handle alias identity and item/color state. `wc3_custom_maps.leaderboards_have_no_count_limit` makes 40 boards the Sheep Tag way and reuses a destroyed slot; `wc3_save.leaderboard_registry_round_trips_any_number_of_boards` saves 40 with a destroyed one among them, and `wc3_save.leaderboard_assignment_to_a_missing_board_is_rejected` rejects a player set to a board the save does not hold.

## Compact HUD Placement

The board hangs from `hud.boards`, the board column it shares with the multiboard (`UI_LoadHudCorner` and `UI_WriteBoardColumn` in `hud.c`): under the resource bar at the 4:3 HUD's right edge in the Classic HUD, at the screen's edge in the Modern HUD, as 1.29.2 draws it on a 16:9 screen. Alone it takes the TimerDialog's top offset (0.035). A visible multiboard sits above it, whichever was displayed first, and the board drops below it ([multiboard HUD](multiboard-and-texttag.md#hud)). A board first displayed while the client sees a TimerDialog waits, undrawn, until a dialog is hidden or destroyed, and then hangs below a dialog still showing; a dialog shown after the board overlaps it ([boards and timer dialogs](multiboard-and-texttag.md#boards-and-timer-dialogs), #485). Its root/backdrop width is the FDF's, its height follows the size the script set.
