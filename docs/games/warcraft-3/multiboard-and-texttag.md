# Multiboard And TextTag JASS Natives

Server-owned registries for DotA-style scoreboards and floating combat/gold text.
Parent tracking: [dota-map-playability.md](dota-map-playability.md) / GitHub #434.

## Contract

| Handle | Registry | Notes |
| --- | --- | --- |
| `multiboard` | `level.multiboards[]` | Title, rows/cols, cells, per-client display/minimize bits |
| `multiboarditem` | `level.multiboard_items[]` | Refcounted view into one cell; `ReleaseItem` frees the view |
| `texttag` | `level.texttags[]` | Text, color, unit/world anchor, velocity, lifespan, visibility |

`MultiboardDisplay` / `MultiboardMinimize` / `SetTextTagVisibility` follow the leaderboard local model: `currentplayer` (GetLocalPlayer context) updates one client slot; a global call updates every connected client mask.

Destroying a multiboard sets `item->board = -1` so outstanding item handles no longer mutate cells. Cell data lives on the board, not on the item view.

## Implemented DotA Surface

Multiboard (17): create/destroy, display, minimize/`IsMultiboardMinimized`, title, row/column count, get/release item, per-item style/value/color/width/icon, broadcast style/width.

TextTag (11): create/destroy, text+height, color, `SetTextTagPos` (terrain-relative world coordinates), `PosUnit`, velocity, visibility, permanent, lifespan, fadepoint.

`IsMultiboardDisplayed`, `MultiboardSuppressDisplay`, `MultiboardGetTitleText` and `MultiboardClear` (row and column counts to 0) are registered. `MultiboardSetTitleTextColor` is still ignored. Boards take any size; see [Size and storage](#size-and-storage).

## Size and storage

Retail documents no row or column limit. The only data is the World Editor's GUI range in 1.29.2's
`UI\TriggerData.txt` (`_MultiboardSetRowCount_Limits=_,_,1,32`, `_MultiboardSetColumnCount_Limits=_,_,1,28`,
`_CreateMultiboardBJ_Limits=1,28,1,32,...`), and JASS goes past it: Warlock 0.99c sets 31 columns. DotA 6.78c's
stats board is `21+max(K2O,K3O)+1` rows (+2 when both teams have players) by `1+(K2O+K3O)*2` columns, up to 29 x 21.
Read a map's sizes with `mpqtool -mpq <map> cat war3map.j` (or `scripts\war3map.j`), then grep
`MultiboardSetRowCount`/`MultiboardSetColumnCount`; DotA's script uses CR line ends (`tr '\r' '\n'`).

- `gmultiboard_s.cells` (`ARRAY`, count `rows * cols`) is one `gi.MemAlloc` block, row-major with stride `cols`,
  `NULL` when empty. `G_ResizeMultiboard` is its only owner: it keeps the cells both sizes share, starts new cells
  shown and empty, and refuses (logged) only more than `MAX_MULTIBOARD_CELLS`, the most cells one `MemAlloc(long)`
  block holds where `long` is 32 bits (Windows), about 5.6 million. `G_FreeMultiboard` and
  `G_ClearMultiboardRegistry` (map replacement, shutdown) release it.
- An item view stores its row and column; after a shrink it resolves to no cell (`G_MultiboardCell` bounds-checks).

### HUD budget

`UI_WriteMultiboard` writes one `WC3_LAYER_MULTIBOARD` layer: root, panel and title, then per cell an icon frame
(shown and set) and a text frame (shown and non-empty). Two limits apply to one layer:

| Limit | Value | Where |
| --- | --- | --- |
| Frames per layer | 1024 (`MAX_LAYOUT_OBJECTS`) | `client/cl_layout.c` drops higher numbers; `SCR_ReleaseLayoutCameraEvents` packs the number in 10 bits |
| Bytes per message | 256 KiB (`MAX_MSGLEN`) | `sv.multicast` |

Measured with the HUD writer: DotA 6.78c's 29 x 21 board with its hero-icon row is 633 frames and 11.7 KB of text
and label payload; Warlock's 13 x 31 board 437 frames and 7.7 KB; the GUI's largest board (32 x 28) with text only
899 frames. A frame's fixed fields are at most about 64 bytes, so each stays far below `MAX_MSGLEN`; frames are the
binding limit. A board that needs more than 1024 frames (32 x 28 with an icon in every cell needs 1795) draws its
first cells and logs `WC3 multiboard: R x C board needs more than the 1024 frames a layout layer holds` once per
board size. Drawing all of it needs a larger client table and camera-event key, a client contract change.

## HUD

`games/warcraft-3/game/hud/hud_multiboard.c` draws the one board a client sees (a map board, or Team Resources when
none shows) on `WC3_LAYER_MULTIBOARD` with the stock `UI\FrameDef\UI\MultiBoard.fdf` chrome. ROC and TFT ship the
same file; it includes `EscMenuTemplates.fdf` for the title's `EscMenuLabelTextTemplate`. The binding header is
generated (do not edit it by hand):

```bash
mpqtool -mpq War3x.mpq cat UI/FrameDef/UI/MultiBoard.fdf \
  | build/bin/fdfbindgen -prefix MultiBoard -root Multiboard -include ../g_local.h \
      -load 'UI\FrameDef\UI\EscMenuTemplates.fdf' -load 'UI\FrameDef\UI\MultiBoard.fdf' - \
  | tr -d '\r' > games/warcraft-3/game/generated/multi_board.h
```

| Frame | Retail anchors (FDF units, y up) | Drawn as |
| --- | --- | --- |
| `Multiboard` | `Width`/`Height` 0.024, no point | the minimize button's square; the game places it |
| `MultiboardMinimizeButton` | `SetAllPoints` | fills `Multiboard`; click runs `multiboard_minimize` |
| `MultiboardTitleBackdrop` | `TOPRIGHT`/`BOTTOMRIGHT` to the button's left edge +0.0057, then `SetAllPoints` | title strip, overlapping the button by 0.0057 |
| `MultiboardTitle` | `TOPLEFT`/`BOTTOMRIGHT` of the strip, `MasterFont` 0.011, centered | the map's title |
| `MultiboardBackdrop` | `TOPRIGHT` button `BOTTOMRIGHT` +0.0057 up, `TOPLEFT` strip `BOTTOMLEFT` +0.0057 up | the cells' backdrop, no height in the FDF |
| `MultiboardListContainer` | `TOPLEFT` (0.001, -0.0048), `BOTTOMRIGHT` (-0.001, 0.001) of the backdrop | parent of the cell frames |

- **Placement.** Retail places the board in code, not FDF. `Multiboard` hangs from `hud.corner`, a full-width
  (`UIFLAG_EXTEND_WIDESCREEN_X`) anchor shared with the timer dialog and leaderboard, at `TOPRIGHT`
  (-0.006, -(0.035 + timer offset + leaderboard offset)): the Hero shortcuts' inset mirrored to the screen's right edge,
  below the resource bar, under any timer dialog and leaderboard the viewer sees. On a 16:9 window that is the right
  edge of the whole screen, not of the centered 4:3 HUD root (confirmed against a 16:9 1.29.2 capture: top border at
  ~0.0385 FDF, right border ~0.010 from the screen edge, header/body seam at ~0.057 FDF).
- **SetAllPoints keeps the frame's own points.** `stb_fdf.h` fills only the edges a frame's own `SetPoint` lines left
  open. Replacing them laid the title strip over the minimize button; `MultiBoard.fdf` is the only retail frame doing
  both.
- **Compact backdrop corners.** `MultiBoard.fdf` gives the minimize button `0.024 x 0.024` and the title strip height
  `0.024` with `BackdropCornerSize 0.0125`, where `2 * 0.0125 > 0.024`. `renderer/r_backdrop.c` clamps `corner_size` to
  half of `min(w, h)` and skips zero-area edge/background quads so compact bordered frames never emit inverted middle
  edges.
- **Text anchored top and bottom** spans them: `hud.c` no longer gives such single-line text its font size as height,
  which the client kept bottom-anchored and which dropped the title to the strip's bottom edge.
- **Widths.** `MultiboardSetItemWidth` is a fraction of the screen width (TriggerStrings: "% of the total screen
  width"), so a cell is `width * 0.8` FDF units; BattleShips' 10/5.5/3.3/3.7 % columns are 0.08/0.044/0.0264/0.0296.
  Each row lays its cells out by its own widths, as stored. Non-blank rows with unsized cells share 0.273 across the
  row (TODO: the exact retail default for non-blank unsized cells is unverified); completely blank unsized separator
  rows contribute 0 width so they do not widen narrow boards. The title strip is as wide as the title (client-measured,
  padded by the strip's `BackdropCornerSize` each side) or as wide as the widest row plus the border/list insets:
  `hud.multiboard_width`, a native frame sized to the title text, carries the strip's left edge.
- **Height and border insets.** `MultiBoard.fdf` sets `MultiboardListContainer` 0.001 inside `MultiboardBackdrop` on
  the left, right and bottom while the border art uses 0.005 `BackdropBackgroundInsets`. `MultiboardMeasure` takes the
  larger of the list offset and the backdrop background inset on each edge, padding the body and shifting cell origins
  inside the list container so cell text stays clear of the gold border. A row is the title font times 1.25 (0.01375 at
  0.011, matching the ~0.0137 FDF row pitch in a 1.29.2 capture).
- **Cells.** Icons (`MultiboardDefaultIcon` when the style shows an icon the map never set) fill the row height less
  0.001 above and below; text is one line in the title's font, the cell's `MultiboardSetItemValueColor` or white. The
  client wraps any text it is given a width for, which split "Deaths" in BattleShips' 3.7 % column, so cells send no
  width; a 1.29.2 capture confirms retail also lets overflowing cell text run on without clipping.
- **Title color.** `MultiboardSetTitleTextColor` is still a stub, so the FDF's gold `FontColor` stands.
- **Minimize.** The button folds the board the clicker sees to its strip, for that player only, through the state
  `MultiboardMinimize` sets (`G_SetMultiboardMinimized`); with no map board it folds Team Resources
  (`level.team_resources_collapsed_clients`). A folded board writes no backdrop, list or cells, and the button's
  enabled/pushed/disabled-pushed backdrops show `MultiboardMaximizeButton*` (down arrow) instead of
  `MultiboardMinimizeButton*` (up arrow); the disabled backdrop keeps `EscMenuButtonBackground` as the FDF says.
  `MakeButtonBackdrop` keeps a part's own skin key rather than the EscMenu role art.
- **Team Resources** uses the same writer with synthesized cells: the owner's name in the player color, gold and lumber
  with their skin icons, food `used/cap` red at cap. Its title is a literal "Team Resources" (TODO: GlobalStrings'
  `TEAM_RESOURCES` exists only in TFT).
- **Message input.** `UI_WriteMessageInputLayout` still borrows the leaderboard backdrop at its old 4:3 position.

Visual check (BattleShips Allstars 2.90F, epicwar 944): a single-player lobby start with the map in
`%APPDATA%\warcraft-3\Maps\Download\battleships\944\`, `+exec` of a `lobby.cfg` of `lobby_start_local`,
`lobby_config 2 12`, twelve `lobby_slot` rows and `map`, `-tft +set vid_hidden 1 +set vid_native 0 +set vid_fullscreen 0
+set vid_mode 4` (1280x720; mode 2 is 1024x768), `click_at 640 410` once loaded, then `screenshot` about six seconds
later and `click_at` on the button centre (1258, 56 at 1280x720).

## Presentation Gaps

- **Multiboard HUD:** see [HUD](#hud). Single-board ownership is per client; showing a custom board replaces the previous custom board. Custom boards take precedence over Team Resources, and suppression hides both without changing requested visibility; see [Team Resources and Advanced Shared Control](team-resources.md).
- **Retail parity gaps:** default width for non-blank unsized cells and per-row versus per-column alignment remain unverified; 16:9 corner placement, row pitch (~0.0137 FDF), and unclipped cell text overflow are confirmed against a 1.29.2 capture.
- **TextTag coordinates:** `SetTextTagPos` stores world X/Y and a terrain-relative height offset and detaches any previous unit anchor. `SetTextTagPosUnit` retains its unit-following behavior; both reuse the existing keyed text-tag presentation and saved state.
- **TextTag draw:** JASS texttags publish keyed `TE_TEXT_TAG` create/update/remove events with resolved text, colour, font, anchor, visibility, motion and lifetime. The generic client updates one active label per texttag handle, follows a unit anchor, and draws it with the same world-text renderer as one-shot `TE_FLOATING_TEXT`. Resource-gain labels remain independent one-shot events ([resource-gain-text.md](resource-gain-text.md)).

Do not widen `entityState_t` / `playerState_t` for either widget.

## Save/Load

Save version 163 writes each multiboard's cells as a count and that many cells (`F_MULTIBOARD_CELLS` in `g_save.c`, after `rows` and `cols`); the reader checks the count against `rows * cols`, frees the baseline map's cells and sizes the board with `G_ResizeMultiboard` before reading its cells ([save/load](save-load.md)). Save format version 76 persists multiboards, item views, and texttags (including `texttag.unit` via `F_EDICT` and texttag presentation generations) and JASS handle identity through registry indexes, plus per-client suppression and Team Resources collapse flags.

## Verification

```bash
make test-wc3-engine WC3_PATTERN='wc3_api.multiboard*'
make test-wc3-engine WC3_PATTERN='wc3_api.texttag*'
make test-wc3-engine WC3_PATTERN='wc3_api.leaderboard*'
make test-wc3-engine WC3_PATTERN='wc3_multiboard*'   # includes wc3_multiboard_layout.*: real client layout at 4:3 and 16:9
make test-wc3-engine WC3_PATTERN='wc3_save.large_multiboard*'
make test-wc3-engine WC3_PATTERN='wc3_custom_maps.multiboard*'
```

Tests live in `games/warcraft-3/game/tests/t_multiboard.c` (writes, minimize, scheduler),
`games/warcraft-3/game/tests/t_texttag.c` (texttag natives, save and wire contract) and
`games/warcraft-3/tests/test_hud_multiboard.c` (the engine side: `G_TestAuthorMultiboard` writes the layer through
the server's write hook and the client lays it out). The fixture `TestUI/FrameDef/UI/MultiBoard.fdf` has retail's
frames and skin keys with non-stock sizes (0.026 button, 0.0061 overlap) so the tests read the FDF; the fixture skin
names every `Multiboard*` key its own path. `menu_fdf.setallpoints_keeps_the_frames_own_setpoints` covers the parser.

Team Resources is a distinct engine-managed display on `LAYER_GAME_3` (`WC3_LAYER_MULTIBOARD`), separate from the `LAYER_GAME_2` command-error overlay; see [Team Resources and Advanced Shared Control](team-resources.md).
