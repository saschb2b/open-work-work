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

TextTag (13) covers create/destroy, text and height, color, `SetTextTagPos` (terrain-relative world coordinates),
`PosUnit`, velocity (a share of the viewport's height a second, [measured](attack-damage.md#combat-text-velocity)),
visibility, suspension, permanence, age, lifespan and fadepoint.

`IsMultiboardDisplayed`, `MultiboardSuppressDisplay`, `MultiboardGetTitleText` and `MultiboardClear` (row and column counts to 0) are registered, and so is `MultiboardSetTitleTextColor`. Boards take any size; see [Size and storage](#size-and-storage).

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
  block holds where `long` is 32 bits (Windows). The limit is `INT32_MAX` divided by the cell size. `G_FreeMultiboard` and
  `G_ClearMultiboardRegistry` (map replacement, shutdown) release it.
- A cell's value holds 1023 bytes with its colour codes (`MAX_MULTIBOARD_VALUE`); a longer one keeps its first bytes
  and is logged. Probe `mbv3.w3m` (2026-12-13): 1.29.2 drew a 26-letter gradient (338 bytes) and values of 101 to
  1015 bytes in full; a probe whose script had 2047- and 4807-byte string literals did not load. Battleships X v2.7
  colours every letter of its Vote-Board labels (`|c00rrggbbX|r`, 13 bytes a letter), so "Accelerated" is 119 bytes;
  ours stored 95 and drew "Accelerat". Test: `wc3_multiboard_long_value.*`.
- An item view stores its row and column; after a shrink it resolves to no cell (`G_MultiboardCell` bounds-checks).
- A text tag's text holds 1023 bytes (`MAX_TEXTTAG_TEXT`), and the client's `FLOATING_TEXT_CAPACITY` as many; a
  longer one keeps its first bytes and is logged. Probe `tools/parity/probes/texttag-length.j` (2026-12-14): 1.29.2
  drew texts of 1100, 2000 and 4000 bytes in full, built by concatenation, since a script literal is never that
  long. Troll And Elves 9.0 VN shows the chosen map's description (about 150 bytes) as a text tag; ours kept 95
  bytes in the game and 127 in the client and stopped at "The bases are on the". Tests:
  `wc3_texttag_long_text.*`, `client_tent.a_texttag_keeps_a_long_text`. To measure again:

  ```bash
  build/bin/maptool -script "$WC3DATA/Maps/(4)LostTemple.w3m" -data "$WC3DATA/War3.mpq" -data "$WC3DATA/War3x.mpq" \
      -j tools/parity/probes/texttag-length.j -save build/ttlen.w3x
  python3 tools/oww.py retail build/ttlen.w3x --do "wait 26; shot a; wait 10; shot b" --timeout 120
  ```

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

- **Placement.** Retail places the board in code, not FDF. 1.29.2 hangs it right under the resource bar, flush with
  the bar's right edge, so on a 16:9 window it sits at the centered 4:3 HUD's edge while the timer dialog and the Hero
  shortcuts take the screen's edges. `Multiboard` hangs from `hud.boards` at `TOPRIGHT` (0, -0.0233)
  (`HUD_MULTIBOARD_TOP_Y`), or 0.035 plus the timer offset below a timer dialog the viewer sees. `UI_WriteBoardColumn`
  writes `hud.boards` per viewer: the 4:3 HUD in the Classic HUD, the whole screen (`UIFLAG_EXTEND_WIDESCREEN_X`) in
  the Modern HUD, which pins the resource bar to the screen's edge, so the board follows the bar in both. `ui_hud`
  dirties both board layers. The timer dialog keeps `hud.corner`, the full-width anchor.
- **Leaderboard below.** With both shown, 1.29.2 draws the multiboard on top and the leaderboard below it, whichever
  was displayed first, their right edges in one line. The leaderboard's top is `UI_MultiboardBottom` + 0.005
  (`HUD_BOARD_STACK_GAP`), or the stock 0.035 when no multiboard shows. `UI_WriteMultiboard` keeps each viewer's board bottom in `hud.multiboard_bottom` and
  dirties the leaderboard when it changes, and `G_RunFrame` runs `G_UpdateLeaderboards` again after
  `G_UpdateMultiboards`, so a folded or resized board moves the leaderboard in the same frame. Tests:
  `wc3_board_stack.*`, `wc3_multiboard_layout.*`.
- **Beside timer dialogs**: see [Boards and timer dialogs](#boards-and-timer-dialogs).
- **How the placement was measured** (#466). Probe maps on `(2)BootyBay.w3m` as for the widths below: a Paladin for
  Player(0), a 4x4 "rc" board, and variants adding a timer dialog, a one-row leaderboard,
  or showing the leaderboard before the board. 1.29.2 ran with `-window` on Xvfb, framebuffer read
  with `-fbdir`: a 1024x576 screen gives a 640x360 window (600 px per FDF unit), a 2560x1440 screen a 1920x1080 one
  (1800 px). Border extents in 4:3 FDF coordinates: the board's border 0.0261 down, right edge 0.7967 (0.0033 inside
  the 4:3 edge); a leaderboard alone 0.0378 down, right edge 0.7917; stacked, the leaderboard's border 0.0111 below the
  board's. The timer dialog's border is 0.0383 down and 0.010 from the screen's edge. `-graphicsapi OpenGL2` and
  `Direct3D9` (with `WINEDLLOVERRIDES=d3d9=b`: DXVK presents through Vulkan, which `-fbdir` does not see) and the
  registry's `fixedaspect` 0 or 1 all draw the same. Our own border art sits about 0.003 inside each frame edge, which
  the two constants account for. An earlier capture of unknown setup (PR #372's, no widescreen console fillers) showed
  the board at the screen's edge; no 1.29.2 run here reproduced it.
- **SetAllPoints keeps the frame's own points.** `stb_fdf.h` fills only the edges a frame's own `SetPoint` lines left
  open. Replacing them laid the title strip over the minimize button; `MultiBoard.fdf` is the only retail frame doing
  both.
- **Compact backdrop corners.** `MultiBoard.fdf` gives the minimize button `0.024 x 0.024` and the title strip height
  `0.024` with `BackdropCornerSize 0.0125`, where `2 * 0.0125 > 0.024`. As in 1.29.2 the corners keep their size and
  overlap, and `renderer/r_backdrop.c` skips the edges with no length left
  ([backdrop repeats](../../ui-authoring.md#backdrop-repeats)).
- **Text anchored top and bottom** spans them: `hud.c` no longer gives such single-line text its font size as height,
  which the client kept bottom-anchored and which dropped the title to the strip's bottom edge.
- **Widths.** `MultiboardSetItemWidth`'s value is FDF units as it stands (0.8 is the 4:3 screen), although
  TriggerStrings calls it "% of the total screen width": BattleShips' 10/5.5/3.3/3.7 % columns are
  0.10/0.055/0.033/0.037. A cell never sized is 0.03 wide on its own. Each row lays its cells out by its own widths,
  0.001 apart, but only row 0's widths size the board; wider rows below run past its border. The title strip is as wide
  as the title and 0.03, or as row 0's cells and 0.002 for each of them, whichever is more, and the body hangs from the
  strip. The native frame `hud.multiboard_width` carries the strip's left edge.
- **Side margins** (#531, [#2987](https://github.com/saschb2b/open-work-work/issues/2987)). At 2000 px a unit the gold
  borders of boards of 1, 2, 3, 4, 6 and 8 columns stand the cells + 4 px a column + 20 px apart, and the first cell
  starts 0.0125 from the body's left edge. One margin of 0.012 on both sides was right for three columns and left a
  board of eight 21 px too narrow. Subtract the list container's own left anchor when positioning a cell. Scenes:
  `tools/parity/probes/input-board-places.j` and `input-board-sizes.j` at 1600x1200. Tests: `wc3_board_places.*`,
  `wc3_multiboard_insets.*`, `wc3_multiboard_layout.*`.
- **How the widths were measured.** Three 4x4 probe boards ("rc" in each cell) on a copy of `(2)BootyBay.w3m`, run in
  1.29.2 on a hidden display ([retail camera tracing](retail-camera-tracing.md#a-scripted-probe-on-a-hidden-display),
  framebuffer read with Xvfb `-fbdir`) at 1024x576, 962 px per FDF unit. Unsized cells step 30 px; 0.10, 0.06 and
  0.02 cells in rows 1 to 3 measured 97, 58 and 20 px and left the board's border where it was (887 to 1020 px); a
  0.10 cell in row 0 moved its left border 67 px out. Castle Fight 1.14b's "Stats" board shows the result: its
  "Round Time" row (7 % + 4 x 2 % + 3 %) puts "0:00" under "Wins", whose rows above are 6 x 0.03. Test:
  `wc3_multiboard_row_widths.*`.
- **Height and rows** (#515). `MultiBoard.fdf` gives `MultiboardBackdrop` no height; 1.29.2 sets it in code.
  `Warcraft III.exe` builds the board's list at 0x65e8fc (a 0x24c-byte list object on `MultiboardListContainer`):
  insets 0.001 above, 0 below (and 0.01 / 0.003 on the other pair, unused here), rows 0.013 tall with a 0.001 gap.
  Its layout at 0x65dff0 sets the backdrop (and the list container) to
  `rows * (0.013 + 0.001) + 0.001 + 0 + 0.011` = **0.012 + 0.014 per row**. A cell's icon is 0.011 square (0x65d85b),
  the row less 0.001 above and below. `MultiboardMeasure` uses those constants (`BZ_WC3_MB_ROW_HEIGHT`,
  `BZ_WC3_MB_ROW_GAP`, `BZ_WC3_MB_LIST_TOP`, `BZ_WC3_MB_BODY_PAD`): row 0 starts 0.001 inside the list container, row
  `r` at `0.001 + r * 0.014`. We had 1.25 title fonts a row (0.01375) and the larger of list offset and the 0.005 border
  inset on top and bottom, 0.0031 short on a 4-row board. Test: `wc3_multiboard_body_height.*`.
- **How the height was measured.** Probe boards of 1, 4, 8, 16 and 24 rows (4 columns of "rc") on `(2)BootyBay.w3m`,
  one map stepping `MultiboardSetRowCount` every 8 s, read from Xvfb's `-fbdir` file in a private Wine prefix. Scanning
  one column inside the board for its gold border rows, the body's bottom border ends at 0.0644 + (rows - 1) * 0.0140
  below the screen's top at both 1800 and 900 px per FDF unit (2560x1440 and 1024x576 screens), so the pitch is not
  pixel-snapped; ours ended 0.0022 higher at 1 row and 0.0081 at 24. A `MultiBoard.fdf` imported into the map (title
  font 0.022, list offsets 0.01 deeper) changed nothing: 1.29.2 reads the HUD's FDF from its own archives only, so
  FDF variations cannot be probed through a map. The constants were then found in the executable: `objdump -d -M intel
  "Warcraft III.exe"`, the code pushing the `MultiboardListContainer` string's address (`0xe9b10c`) leads to 0x65e7c0,
  and the list's vtable (`0xe9ad98`) slots 0x13c, 0x140 and 0x144 store the insets (+0x210..+0x21c), row height
  (+0x240) and gap (+0x244).
- **Cells.** Icons (`MultiboardDefaultIcon` when the style shows an icon the map never set) fill the row height less
  0.001 above and below, and the text beside one starts 0.005 right of it. Text is one line in the cell's
  `MultiboardSetItemValueColor` or white, in the skin's `MasterFont` at `MiscUI.txt`'s `[FontHeights]` `LeaderBoard`:
  0.011 in `War3x.mpq`, 0.010 in the German game (`UI_BoardRowFont`; we took the title's font).
  The text ends at the cell's right edge
  ([#974](https://github.com/saschb2b/open-work-work/issues/974)): it is the first line the text wraps to in the
  rest of the cell's width, and a word wider than that ends with the letter that crosses the edge, drawn whole; a text
  in the next cell is drawn over it. The game sends the text frame that width with
  `UILABEL_CUT_AT_WRAP | UILABEL_KEEP_CROSSING` (`MultiboardCell`,
  [cut at the wrap](../../text-line-breaking.md#cut-at-the-wrap)). The leaderboard's labels drop that letter whole, as
  1.29.2's do (#521). Probe
  `mb1` (8x3 board of label, "54", "Z" rows on qm1, 1.29.2 at 800x600, 2026-12-13) drew:

  | Label | Cell | Retail drew |
  |---|---|---|
  | `Free Time Before Waves:` | 0.10 | `Free Time Before` |
  | `Gold Income` | 0.04 | `Gold` |
  | `Aa Bb Cccccccccccc` | 0.05 | `Aa Bb` |
  | `Deathsdeathsdeaths` | 0.03 | `Death`, up against the next cell's "54" |
  | `Last Column Wide Label`, last column | 0.03 | `Last`, although the board had room |
  | `Lots of tiny words in a row here` | 0.06 | `Lots of tiny` |
  | `Free Time Before Waves:` | 0.30 | all of it, 124 px (ours 115 px) |

  Ours drew every label whole over the next cells. The doc used to say retail lets cell text run on: that was
  BattleShips' "Deaths" in a 3.7 % column, which fits once widths are FDF units, not the 0.8 share it was cut to
  then. Team Resources' name column is an estimate (`BZ_WC3_MB_NAME_CHAR_WIDTH` per byte, at least
  `BZ_WC3_MB_NAME_MIN_WIDTH`), so a name of wide letters past it is cut at the column rather than running into the
  gold column.

  The letter across the edge: `Inactive` in cells of 0.024 + 0.001 a row (`input-board-cell-cut.j` at 1600x1200) ends
  in a whole `v` from 0.026 and a whole `e` from 0.032, beside a cell with a text, an icon or nothing and in the last
  column. An earlier probe with a `|` in the next cell looked like a letter cut at the edge
  ([#1345](https://github.com/saschb2b/open-work-work/issues/1345)): the `|` and its shadow lay over its rest. Ours
  dropped the letter, so Tree Tag's Status column read `Inactiv` and Map Tong Hop's `zMi` for `Inactive` and `zMid`,
  and then cut it at the edge. Tests: `wc3_multiboard_cell_clip.*`, `renderer_font_keep_crossing.*`,
  `client_layout.a_label_may_keep*`.
- **Title color.** `MultiboardSetTitleTextColor` stores the colour on the board (`title_color`, saved); a board
  whose colour was never set (alpha 0) keeps `EscMenuLabelTextTemplate`'s gold `FontColor`, and so does Team
  Resources. The title frame is one FDF frame for every board, so `MultiboardWrite` sets the colour for that write and
  puts the FDF's back. Probe `kern-pairs.j` sets it white, and 1.29.2 drew a white title (#1408). Test:
  `wc3_multiboard_title_color.*`.
- **Over the console.** The board draws over the HUD's console layers, the top bar's day clock included: probe
  `kern-pairs.j` at 1280x720 drew the title's first samples over the dial's lower half in 1.29.2, where ours hid
  them under the dial (#1409). The dial is the same size in both; see
  [the layer draw order](../../architecture/ui-system.md#layer-system).
- **Minimize.** The button folds the board the clicker sees to its strip, for that player only, through the state
  `MultiboardMinimize` sets (`G_SetMultiboardMinimized`); with no map board it folds Team Resources
  (`level.team_resources_collapsed_clients`). A folded board writes no backdrop, list or cells, and the button's
  enabled/pushed/disabled-pushed backdrops show `MultiboardMaximizeButton*` (down arrow) instead of
  `MultiboardMinimizeButton*` (up arrow); the disabled backdrop keeps `EscMenuButtonBackground` as the FDF says.
  A folded strip is as wide as its title, not the cells: probe `mb.w3m` (BootyBay, a 4x3 board of 0.06 cells
  folded at 21 s, titled "Duel Time : 331", then "AB", then a sentence wider than the cells, opened again at 81 s)
  drew each folded title in a strip of its own size beside the button, and the cells' width once opened. Poke War
  v1.2 folds its 6-column "Duel Time" board this way. `MultiboardWrite` sends no least width while folded; the Team
  Resources board follows the same rule (not probed on its own).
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

### Boards and timer dialogs

1.29.2 lays a board (multiboard or leaderboard) out on the frame after that board object is first displayed, and lays
every displayed board out again when a timer dialog its viewer saw is hidden (`TimerDialogDisplay` false) or destroyed.
Showing a dialog lays nothing out. So (#485):

- **A first display under a dialog waits.** A board whose first layout comes while the viewer sees a timer dialog is
  not drawn: retail collapses it to an empty bordered frame a few pixels wide at the left end of the
  dialog row. It appears once a dialog the viewer saw is hidden or destroyed. This holds in whichever order one call
  shows the boards and the dialog (the dialog is up by the board's first frame), for boards displayed seconds after the dialog, and for a new multiboard object
  replacing one already drawn. A dialog that expires stays shown and lays nothing out.
- **A later dialog overlaps.** A dialog shown over boards already drawn sits at its own place (the screen's edge,
  `hud.corner`) on top of the board's right end; the boards do not move. Displaying those boards again, or hiding
  and redisplaying them, while the dialog shows keeps them drawn where they were. This is what a map that shows its
  board at start and a timer later (a respawn or round timer) looks like, Footmen Frenzy FFA's "Leaderboard" multiboard
  under its "Next Payload Spawning:" dialog among them. Probe `tools/parity/probes/timer-dialog-title.j` (2026-12-14:
  board at 1 s, dialog at 5 s, board hidden and displayed again at 9 s) drew the dialog over the board's right end
  throughout.
- **A leaderboard alone hangs from the dialog row.** With no multiboard drawn, a leaderboard whose viewer sees a timer
  dialog draws below the dialog row, its left edge at the row's left end and its right edge on the board column's
  edge, without the 0.005 inset it has alone at the top (its border 7 px further right at 1280 x 720 than the
  board's at the top, in Burbenog TD and Map Tong Hop). At 16:9 the row stands right of the board column, so the board
  shrinks to its title's first letters and its values (Map Tong Hop's "zMidouz" under "Duel in:"; probe: board at
  2 s, dialog at 12 s, dialog hidden at 31 s). It moves there when
  the dialog shows, does not wait when first displayed under one (#521's probe 11), and goes back to the stock top at
  LeaderBoard.fdf's width when the last dialog hides.
- **A relayout while another dialog shows stacks.** With two dialogs and waiting boards, hiding one drew the boards
  below the remaining dialog; destroying the last moved them back up under the resource bar. Retail also moved the
  remaining dialog left into the board column there; we keep it in the corner (#476's row).
- **The later created draws on top.** Where a multiboard and a timer dialog overlap, the one the map created later
  covers the other, whichever was shown first. Tree Tag 6.94 creates its "Status" board at start and its "Time left"
  dialog two seconds later: the dialog covers the board's last column. A probe that created a dialog, then created and
  showed a board, then showed the dialog drew the board over the dialog's left end. A leaderboard shown with a board
  hangs below it and overlaps neither.

**These rules hold on wide screens only.** The dialog stands at the screen's right edge and the boards in the 4:3
column, so on a 4:3 screen the two meet and 1.29.2 stacks them instead
([#521](https://github.com/saschb2b/open-work-work/issues/521), probe `tools/parity/probes/input-board-created.j`):

| Screen | Dialog first, then the board | Board first, then the dialog |
|---|---|---|
| 1280x1024, 1024x768 | the board hangs below the dialog at its own size, right edges aligned | the board moves below the dialog |
| 1072x768 (1.396) | the same, the multiboard 17 px narrower: its minimize button is cut off | not measured |
| 1152x768 (1.5), 1280x800, 1280x720 | an empty frame at the dialog's left end, as above | the dialog overlaps the board, as above |

Hiding the dialog puts the boards back under the resource bar at every size. With both boards the order is dialog,
multiboard, leaderboard. If both stood before the dialog came, the leaderboard moves down less than the multiboard at
1024x768 and covers its last row. When the script created the board does not matter, only when it displayed it.

We draw the wide answer at every size. At 1024x768 a multiboard first displayed under a dialog stays hidden, with any
leaderboard after it, and a dialog shown later covers the multiboard. A leaderboard alone does hang below the dialog
there, as in 1.29.2. The server authors these layouts and does not know the viewer's screen (`client/cl_canvas.c`), so
the 4:3 answer needs the client to tell it. **Owner decision (2026-12-19): we keep the wide answer on every screen**,
because wide screens match 1.29.2 and few people play on 4:3. To measure again, at each size:

```bash
python3 tools/parity/probes/input-probe.py tools/parity/probes/input-board-created.j \
    tools/parity/probes/input-board-created.txt --side retail --size 1024x768
```

Stacking, game side: each multiboard and timer dialog takes `serial` from `level.board_serial` when created (saved,
version 194). `UI_TimerDialogsOnTop` (`hud_timer_dialog.c`) puts the newer of the viewer's drawn board and its newest
shown dialog into `WC3_LAYER_MULTIBOARD`, the later-drawn layer, and the other into `WC3_LAYER_TIMERDIALOG`; a write
that finds the order changed sends the other surface too (`hud.timers_on_top_clients`). Team Resources counts as
older than any map frame (not measured). Tests: `wc3_board_stacking.*`. Probes: `(2)BootyBay.w3m` copies whose script
runs one step a second (create the dialog / create and show the board / show the dialog, and the Tree Tag order).

Game side, `g_board_layout.c`: each board's `laid_out_clients` (client slots) is set once a frame, after the frame's
scripts, for viewers who see no dialog (`G_LayOutDisplayedBoards` in `G_RunFrame`), and for every displayed board when
a viewer loses a dialog
(`G_TimerDialogsHidden`, called from `G_SetTimerDialogVisible` and `G_FreeTimerDialog`), which also records in
`level.boards_below_timer_clients` whether a dialog still showed. Dialog masks hold player numbers, board masks client
slots. The HUD draws a displayed board only where it is laid out (Team Resources does not take its place) and drops
the multiboard by `UI_TimerDialogLeaderboardOffset` only for viewers in `boards_below_timer_clients`
(`UI_BoardsBelowTimerOffset`). A leaderboard is laid out at once where its viewer sees no map multiboard
(`G_LayOutDisplayedBoards`), and alone it hangs from `UI_TimerDialogRowWidth` whenever a dialog shows; showing one
re-sends it (`G_TimerDialogsShown`). Both masks are saved (version 187). Tests: `wc3_board_timer_dialog.*`.

`wc3_board_local_timer` runs both viewers of [#521](https://github.com/saschb2b/open-work-work/issues/521)
in one native game. A timer dialog shown to P0 at 0.5 s delays the multiboard (1 s) and leaderboard (2 s)
for P0 alone. At 3 s only P1 has both layouts. After P0 hides the dialog at 5 s both have them at 6 s.
This combines the two separately measured local branches: at 1024x768 the viewer without the dialog keeps both boards in
place and the one who hides it gets both back there. Simultaneous 1.29.2 LAN frames are still needed.

How it was measured: timeline probes on `(2)BootyBay.w3m` as in [How the placement was measured](#hud), a 5 s
periodic step function changing one thing per step and printing `PHASE n` with `DisplayTimedTextToPlayer`, and a
frame read from the Xvfb `-fbdir` file every 3 s. Running several retail probes in one Wine prefix: stop your own
`Warcraft III.exe` by its command line (`pkill -f "^Warcraft III.exe .*probe.w3m"`), never with `wineserver -k`,
which ends every other session's game in that prefix too.

## Presentation Gaps

- **Multiboard HUD:** see [HUD](#hud). Single-board ownership is per client; showing a custom board replaces the previous custom board. Custom boards take precedence over Team Resources, and suppression hides both without changing requested visibility; see [Team Resources and Advanced Shared Control](team-resources.md).
- **Retail parity gaps:** cell widths, the 0.03 default, row 0's board width and the 16:9 placement are measured (see [HUD](#hud)); the body's height and row pitch come from 1.29.2's executable and are measured (see [HUD](#hud)); cell text ending at the cell's right edge is measured (probe `mb1`, see [HUD](#hud)). Boards beside timer dialogs follow [Boards and timer dialogs](#boards-and-timer-dialogs). Open: the remaining dialog's move into the board column after another dialog hides.
- **TextTag coordinates:** `SetTextTagPos` stores world X/Y and a terrain-relative height offset and detaches any previous unit anchor. `SetTextTagPosUnit` retains its unit-following behavior; both reuse the existing keyed text-tag presentation and saved state.
- **TextTag draw:** JASS texttags publish keyed `TE_TEXT_TAG` create/update/remove events with resolved text, colour, font, anchor, visibility, motion and lifetime. The generic client updates one active label per texttag handle, follows a unit anchor, and draws it with the same world-text renderer as one-shot `TE_FLOATING_TEXT`. Resource-gain labels remain independent one-shot events ([resource-gain-text.md](resource-gain-text.md)).

Do not widen `entityState_t` / `playerState_t` for either widget.

## Text tag layout

1.29.2 draws a text tag in screen space, the same size at every camera distance, standing on its position. Measured
with `tools/parity/probes/texttag-layout.j` on Lost Temple at 1280x720 (issue #781); pixels are at 720 lines, so 1200 px make one canvas unit:

| What | 1.29.2 | Here |
|---|---|---|
| Font | `TextTagSize2Height(s)` = `s * 0.023 / 10` of the viewport's height: lines 17, 25-26 and 33 px apart at sizes 10, 15 and 20 | registered at `height * 0.6 * 1000` font coordinates (`G_TextTagPresentation`); it was `height * 500`, 5/6 as tall |
| Line pitch | one em | `lineAdvance` = the registered em (`CL_FontEm`) |
| Left edge | 32 px right of the position, at sizes 10 and 20 and camera distances 1650 and 2500. In a 1440x900 window 24 px, in a 1024x768 one on the position (`input-gain-place.j`, #2139) | a tenth of what the canvas is wider than 4:3's, `UI_TEXTTAG_INDENT` 0.1. Until #2139 it was 0.027 of the canvas in every window |
| Bottom | the last line's descenders on the position; more lines grow upwards | `FONT_JUSTIFYBOTTOM` on the position |
| Wrap | words wrap at about 236 px: a 222 px line of words stayed, 238 px wrapped; a word longer than a line breaks mid-word, and no glyph began past 235 px | `UI_TEXTTAG_WRAP` 0.197, `DRAW_WORD_WRAP` |

The wrap is the same 0.197 of the canvas in all three windows. `CL_FloatingTextLayout` in `client/cl_tent.c` lays out
`TE_TEXT_TAG` labels that way and, since #2139, the game's own `TE_FLOATING_TEXT`, which 1.29.2 draws
[like a tag](resource-gain-text.md#where-it-stands). Before #781 a text tag hung from its position unwrapped, and the
game's own texts did until #2139.

Two differences that put 11 letters of a size 20 word on a line where 1.29.2 puts 13 are gone. Until #905 our FRIZQT
glyphs stepped 1-2 px further each, by their advance rather than their ink box
([text glyph spacing](../../text-glyph-spacing.md)), so a line ran about 4.5 % longer ("Pick The Hero Of" at size 15:
183 px there, 192 here) and a size 20 "Of Your Choice!" wrapped once more. Until #906 `R_WrapBefore` also moved the
glyph of a long word that crosses the wrap width to the next line, where 1.29.2 keeps it
([text line breaking](../../text-line-breaking.md)). To measure again, pack the probe into a map and run it with a driver that grabs a frame a second:

```bash
build/bin/maptool -script "$WC3DATA/Maps/(4)LostTemple.w3m" -data "$WC3DATA/War3.mpq" -data "$WC3DATA/War3x.mpq" \
    -j tools/parity/probes/texttag-layout.j -save build/texttag-layout.w3x
python3 tools/oww.py retail build/texttag-layout.w3x --result texttag-layout.txt --timeout 120 --size 1280x720 \
    --fullscreen --driver "ffmpeg -f x11grab -video_size 1280x720 -framerate 1 -i \$DISPLAY -t 75 build/ttl/f%03d.png"
```

A multiboard displayed while the map's `main()` runs stays hidden, as in 1.29.2; see
[Map Initialization](leaderboards.md#map-initialization).

## Text tag lifetime

`SetTextTagSuspended` stops both motion and aging. In `tools/parity/probes/texttag-suspend.j` on 1.29.2,
two labels moved right for two seconds. HOLD stopped at about x=360 (800×600), remained visible, disappeared
on request at 4 s and reappeared at the same spot at 6 s. CONTROL expired at 5 s. HOLD resumed at 8 s,
faded at 10 s and disappeared at 11 s. Pack the probe as for text tag layout above, then run

```sh
STEP_SHOTS=build/steps STEP_COUNT=13 STEP_SECONDS=1 python3 tools/oww.py retail build/pause.w3x \
    --fullscreen --size 800x600 --timeout 65 --driver 'python3 tools/parity/probes/step-shots-driver.py'
```

`G_RunTextTags` skips suspended tags. The game sends zero speed and no expiry at the current opacity.
The client integrates the previous velocity until each update and times the remaining fade from that update.
Hide sends a removal, so a matching generation can reuse its inactive slot's offset. A fresh client or a
recycled slot starts at the anchor because the message has no screen displacement field.

The leak tutorial custom maps learnt from ("Triggers - Memory Leaks and Custom Scripts") treats
`SetTextTagPermanent(t, false)` with `SetTextTagLifespan` as just as clean as `DestroyTextTag`. Measured on 1.29.2 with
`tools/parity/probes/leak-cleanup.j` (`tools/oww.py parity tools/parity/probes/leak-cleanup.j --record`, on Lost
Temple):

| What | 1.29.2 | Here |
|---|---|---|
| Pool | 100 tags. `GetHandleId` counts down from 99 and the 100th tag has ID 0 and compares equal to `null` | `GetHandleId` returns 99 minus the slot in `level.texttags`, including ID 0 for the final slot |
| Full pool | `CreateTextTag` returns `null` (id 0), no error, the thread runs on | the same, logged once; it used to raise "texttag registry is full" and end the thread |
| Destroy, then create | after all 100 were destroyed (ids 99 down to 0, in creation order), the next tag gets id 0 again; whether that is the slot freed last or the lowest id is not measured | the lowest free slot |
| Expiry | 100 tags with lifespan 0.5 and not permanent: a create after they faded gets id 99 again, so expired tags free their slots | `G_RunTextTags` (`script/g_multiboard.c`, each game frame from `G_RunFrame`) ages each tag and frees one that is not permanent once `age >= lifespan`; before, only the client faded it and the slot stayed taken |
| Permanent tag with a lifespan | stays until `DestroyTextTag` | the same |

The quirk that the 100th tag equals `null` is not copied: a script that tests `t != null` gets 100 tags here and
99 there. Only the public native uses this numbering. Keep the return-bug table's keys separate because
zero represents null there and small IDs can name entities. Saves and presentation still use the original
slot indices. `wc3_jass_texttag_ids.*` covers reverse lookup, a single free slot, timer order and restored
hashtable aliases. `wc3_texttag_expiry.*` covers the lifetime and exhaustion rules.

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
