# Mapmaker ergonomics: palette search, eyedropper, and View Entire Map

Three everyday map-building conveniences built on top of the editor's palettes, viewport picking, and camera framing:

- **Instant palette search/filter (`ed_filter.c`, `ed_filter.h`):** Both the Doodad Palette and Unit Palette include a
  search box (`Edp_SearchBox`, placeholder `OWWSTRING_PALETTE_FILTER` from `UI\OpenWorkWorkEditStrings.txt`). Typing
  filters case-insensitively across all categories (Doodad Palette) or all races and items (Unit Palette) by display
  name or 4-character raw ID (`hfoo`, `LTlt`, `h000`). While the search box holds focus, `Ed_FilterTyping()` suppresses
  single-letter viewport shortcuts so typing never flips palettes or layers. Clicking `x` clears the filter and
  restores category/race filtering; opening another map clears both queries.
- **Viewport eyedropper (`ed_eyedrop.c`, `ed_eyedrop.h`):** `Alt+Click` in the viewport picks what is under the cursor
  without editing the map:
  - On the **Terrain Palette**, `Alt+Click` samples the ground tile under the cursor into Apply Texture (`BRUSH_TILE`),
    and `Alt+Shift+Click` samples the vertex's cliff type (`ed.brush.cliff`).
  - On any other palette, `Alt+Click` samples the clicked placed doodad (`Ed_DoodadChoose`) or unit/item together with
    its owning player (`Ed_UnitChoose`), switching to its palette and activating it for placement; clicking bare
    terrain falls back to sampling the ground tile.
  - Each pick writes a confirmation to the status bar (`OWWSTRING_EYEDROP_*` in `UI\OpenWorkWorkEditStrings.txt`).
- **View > View Entire Map (`ed_viewsel.c`, `ed_viewsel.h`):** Implements World Editor's `WESTRING_MENU_VIEWENTIREMAP`
  item in the View menu (and `View Entire Map` in the `Ctrl+K` Command Palette). Resets pitch/yaw/FOV via
  `Ed_ResetCamera()`, centers on the map, and computes a camera distance from the viewport's aspect ratio, vertical FOV,
  and slant angle so all four map corners project inside the viewport.

| Code | What it holds |
| --- | --- |
| `games/warcraft-3/editor/ed_filter.c`, `ed_filter.h` | Palette filter state, case-insensitive name/ID matching, `Ed_FilterBox`, `Ed_FilterTyping` |
| `games/warcraft-3/editor/ed_eyedrop.c`, `ed_eyedrop.h` | `Alt+Click` / `Alt+Shift+Click` viewport eyedropper for tiles, cliffs, doodads, units |
| `games/warcraft-3/editor/ed_viewsel.c`, `ed_viewsel.h` | `Ed_LoadViewEntireMap`, `Ed_CmdViewEntireMap`, `Ed_ViewEntireMapMenu` |
| `games/warcraft-3/share/UI/OpenWorkWorkEditStrings.txt` | `OWWSTRING_PALETTE_FILTER`, `OWWSTRING_EYEDROP_TILE/CLIFF/DOODAD/UNIT` |

**Checks.** `editor_ergonomics.palette_search_eyedropper_and_view_entire_map`
(`games/warcraft-3/tests/test_editor_ergonomics.c`, both RoC and TFT fixtures): Doodad and Unit palette raw-ID search
with plain-letter shortcut suppression and clear button, `Alt+Click` tile / `Alt+Shift+Click` cliff / `Alt+Click`
doodad / `Alt+Click` unit (+ owner) eyedropper, and `View > View Entire Map` fitting all four map corners inside the
viewport.
