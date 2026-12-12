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
- stable sort by value, player, or label in either direction;
- player-item membership/index lookup;
- board label get/set;
- per-player assignment get/set;
- board title/value colors and board style flags;
- item value/label/style and item label/value colors.

Strings pass through `G_LevelString()` on mutation, so map `TRIGSTR_` strings follow the existing WTS path. Native item indexes are zero-based.

## HUD

`UI_LoadHudLeaderboards()` loads the authored `LeaderBoard.fdf` root, backdrop, title, and list container. `LAYER_LEADERBOARD` is a dedicated server-authored layout layer appended after the timer-dialog layer, so leaderboard refreshes do not resend unrelated HUD panels.

The stock title/backdrop/container provide the board chrome. Runtime rows are emitted as text frames parented to `LeaderboardListContainer`: a natural-width left name/label and a natural-width right integer value. The server does not pick a "widest" row by `strlen`. It sends every visible title and `label    value` line as one newline-separated measurement string; `R_GetTextSize()` returns the widest rendered line in the proportional font, and the client sizes the board root to that width plus the stock edge inset. Row height still follows the authored title font with a conservative fallback.

The common campaign-counter case therefore renders as a stock leaderboard title plus a changing value without rebuilding the leaderboard handle.
When a board has a title but no items, the title remains visible and the empty list container is hidden; no placeholder row is reserved.

`LeaderboardSetSizeByItemCount` controls the number of presented row slots; it does not mutate `LeaderboardGetItemCount`.

## Save/Load And Reconnect

Save format version 162 persists the leaderboard registry as a count and that many boards (`F_LEADERBOARD_REGISTRY`), all item/style/color state, player assignments, and JASS `leaderboard` handle identity through stable registry indexes. Layout payloads are transient; load marks connected clients dirty so the board is republished on the next server frame. `ClientBegin` also publishes the assigned board for a joining/reconnecting client.

## Known Limits

- `showIcons` and per-item `showIcon` are stored but icons are not rendered yet because classic icon source/packing semantics are not established confidently.
- A row the script gives no colour draws its label and value in its player's colour (`WC3_PlayerColorRGB` of the
  player's `color`), and the rows of the four neutral players (24-27) draw black, as 1.29.2 does: a probe map (a copy of
  `(2)BootyBay.w3m` adding `LeaderboardAddItemBJ` rows, run in retail on a hidden display) drew Player 1 at
  (255,3,3), Player 2 at (0,66,255), Player 5 at (255,252,0) and Neutral Hostile's row invisible. That is why Sheep Tag
  sets its "Sheep:" and "Spirit:" rows to white. Rows of no player keep the FDF's item colour
  (`wc3_leaderboard_player_colours.*`). Retail's title is left-aligned with an indent where ours is centred, and its
  board sits at the 4:3 area's right edge (see #466); neither is matched yet. Row text and backdrop width are content-sized rather than hard-coded to a campaign-specific fixed width.
- Only the player's assigned leaderboard is presented, matching the `PlayerSetLeaderboard` ownership model. Multiboard is a separate widget; see [multiboard-and-texttag.md](multiboard-and-texttag.md).

These limits do not block the counted-objective path where a campaign script creates a board, assigns it to the player, adds one numeric row, and updates that row from 0 through a target value.

## Regression Coverage

Tests cover creation, labels, item insertion/update, stable sorting/player lookup, assignment/display state, and save/load restoration of handle alias identity and item/color state. `wc3_custom_maps.leaderboards_have_no_count_limit` makes 40 boards the Sheep Tag way and reuses a destroyed slot; `wc3_save.leaderboard_registry_round_trips_any_number_of_boards` saves 40 with a destroyed one among them, and `wc3_save.leaderboard_assignment_to_a_missing_board_is_rejected` rejects a player set to a board the save does not hold.

## Compact HUD Placement

The board hangs from `hud.boards`, the board column it shares with the multiboard (`UI_LoadHudCorner` and `UI_WriteBoardColumn` in `hud.c`): under the resource bar at the 4:3 HUD's right edge in the Classic HUD, at the screen's edge in the Modern HUD, as 1.29.2 draws it on a 16:9 screen. Alone it takes the TimerDialog's top offset (0.035). A visible multiboard sits above it, whichever was displayed first, and the board drops below it ([multiboard HUD](multiboard-and-texttag.md#hud)). When the client has a visible TimerDialog and no multiboard, the board moves below that dialog with a small authored gap. Its root/backdrop width is measured from the visible title and rows, while its height and list container are compacted to the actual visible row count.
