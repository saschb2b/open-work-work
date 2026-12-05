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

## Presentation Gaps

- **Multiboard HUD:** `hud_multiboard.c` now emits `svc_layout` for a displayed custom board (title, cell text/colors/icons, minimized title) or the automatic Team Resources display. Single-board ownership is per client; showing a custom board replaces the previous custom board. Suppression hides the presentation without changing requested visibility.
- **Retail parity gaps:** stock multiboard FDF skin/geometry, cell width, UI minimize interaction and leaderboard coexistence still need asset-driven verification. Custom boards take precedence over Team Resources, and suppression hides both; see [Team Resources and Advanced Shared Control](team-resources.md). The current panel uses a conservative provisional layout.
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
make test-wc3-engine WC3_PATTERN='wc3_multiboard.*'
make test-wc3-engine WC3_PATTERN='wc3_save.large_multiboard*'
make test-wc3-engine WC3_PATTERN='wc3_custom_maps.multiboard*'
```

Tests live in `games/warcraft-3/game/tests/t_multiboard.c`.

Team Resources is a distinct engine-managed display on `LAYER_GAME_3` (`WC3_LAYER_MULTIBOARD`), separate from the `LAYER_GAME_2` command-error overlay; see [Team Resources and Advanced Shared Control](team-resources.md).
