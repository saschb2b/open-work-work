# The generalized editor platform

On 2026-12-11 the owner decided to evolve the map editor from a fixed-pixel World Editor 1.29.2 shell into a
**generalized, modern editor platform** (`editor/`) written in pure C, with Warcraft III domain features registered on
top (`games/warcraft-3/editor/`). World Editor's retail archives (`WorldEditStrings.txt`, `WorldEditData.txt`,
`*MetaData.slk`, `TriggerData.txt`, `WorldEditUI`) remain the authoritative source for localization, schemas, brushes
and icons, while layout, theming and workflow belong to the modern platform rather than `WorldEditLayout.txt`.

## Architecture: `editor/` vs `games/warcraft-3/editor/`

`editor/` contains zero Warcraft III types, MPQ paths or `WESTRING_*` keys. It depends only on `shared/`, `SDL2`, and
Nuklear (`editor/edp_nk.h`).

| Module | Role |
|---|---|
| `editor/edp_nk.h` | Shared Nuklear configuration with `NK_UINT_DRAW_INDEX` (32-bit indices) and `NK_INPUT_MAX 1024`. |
| `editor/edp_theme.h`, `edp_theme.c` | Semantic design-token palette with **Obsidian Dark** (default, matching the launcher's palette) and **Studio Light** themes, runtime toggle (`ed_theme = dark\|light`), optional custom accent, and unified Nuklear style binding. |
| `editor/edp_history.h`, `edp_history.c` | Polymorphic undo/redo stack (`edpHistory_t`, `edpUndoVtbl_t`) supporting `apply`, `free`, `label`, op coalescing (`merge`), nested transaction groups (`Edp_HistoryBeginGroup`/`EndGroup`), save-point dirty tracking and bounded ring eviction. |
| `editor/edp_cmd.h`, `edp_cmd.c`, `edp_palette.c` | Unified command & keybinding registry (`Edp_CmdRegister`, `Edp_CmdBind`, `Edp_CmdDispatch`), subsequence fuzzy matcher (`Edp_FuzzyScore`), floating **Command Palette** (`Ctrl+K` / `Ctrl+Shift+P`) and pluggable search providers (`Edp_PaletteRegisterProvider`, `Edp_PaletteAddHit`). See [search everywhere](search.md) for ranking, result rows and the map provider. |
| `editor/edp_dock.h`, `edp_dock.c` | Dockable workspace layout (`EDP_SLOT_LEFT`, `EDP_SLOT_RIGHT`, `EDP_SLOT_BOTTOM`, `EDP_SLOT_CENTER`), panel registry (`Edp_PanelRegister`), tab bars, draggable resize splitters, and **Workspace Presets** (`Terrain`, `Objects`, `Triggers`, `Assets`). Choosing Terrain closes the module windows that cover the map: the Object Editor, the Trigger Editor, the Import Manager and the Sound Editor (`Ed_WorkspaceApplyPreset`, `test_editor_ws_terrain.c`). |
| `editor/edp_doc.h`, `edp_doc.c` | Multi-tab document manager (`edpDocMgr_t`) with top tab strip, dirty indicators, close requests and `+` new-document button. |
| `editor/edp_inspect.h`, `edp_inspect.c` | Reusable Inspector widgets (collapsible sections, two-column property rows for float/int/bool/text/combo/color, search boxes, badges) and a virtualized list clipper (`Edp_ListClipCompute`). |
| `editor/edp_field.h`, `edp_field.c` | The Inspector's compound fields: an object header with icon, title and sub line (`Edp_InspectHeader`), a drop-down whose entries carry colour swatches (`Edp_PropSwatches`) and a number with a Default toggle (`Edp_PropIntDefault`); a value too wide for the value column goes under its label ([the Inspector](inspector.md)). `nk_layout_row` keeps the pointer to its ratio array for the row's widgets, so a helper that lays out a row and returns before the widgets are made passes a static array, never a compound literal (the owner drop-down once drew nothing from that). |
| `editor/edp_chrome.h`, `edp_chrome.c` | The bars' compound widgets: segmented mode switcher (`Edp_Segmented`), Command Palette search field (`Edp_SearchTrigger`), toolbar group rule ([the workspace chrome](chrome.md)). |
| `editor/edp_ui.h`, `edp_ui.c` | Fading non-blocking toast notifications (`Edp_Toast`), toasts with buttons and an id to dismiss them by (`Edp_ToastAction`, [the melee toast](melee-toast.md)), accented primary buttons, pill toggles and responsive auto-sized modal helpers (`Edp_ModalBegin`/`Edp_ModalButtons`). |

## OpenGL backend upgrade (`games/warcraft-3/editor/ed_gl.c`)

The GL3 Nuklear backend now owns its shader and vertex buffers directly instead of including Nuklear's 16-bit demo
header:

- Uses `GL_UNSIGNED_INT` (`NK_UINT_DRAW_INDEX`), removing the 65,536-vertex ceiling.
- Enables `NK_ANTI_ALIASING_ON` for crisp rounded corners, pills, splitters and icons.
- Uploads dynamically sized CPU staging buffers via `glBufferData(..., GL_STREAM_DRAW)`, avoiding `glMapBuffer` and
  preventing silent vertex truncation on dense maps.

## Warcraft III workspace integration

`games/warcraft-3/editor/ed_workspace.c` bridges Warcraft III onto `editor/`:

- **Top bar:** menus on the left; **Workspace Preset** pills (`Terrain`, `Objects`, `Triggers`, `Assets`),
  **Search (`Ctrl+K`)** and **Dark / Light** theme toggle on the right.
- **Document Tab Strip (`ed_tabs.c`):** open multiple maps simultaneously; switching tabs stashes and restores each
  map's decoded document, undo history, camera and selection without reloading from disk.
- **Left Dock (`ed_outliner.c`, `ed_miniwin.c`):** searchable, virtualized **Scene Outliner** (Units, Doodads, Regions,
  Cameras) with layer filter pills, click, Ctrl and Shift selection and double-click-to-focus
  ([its page](outliner.md)), with the live **Minimap** docked below.
- **Right Dock (`ed_inspector.c`, palettes):** tabbed **Palette** (Terrain, Doodads, Units, Regions, Cameras) and
  **Live Selection Inspector** that edits Unit, Doodad, Region and Camera transforms and properties directly through
  undoable `Ed_Modify` edits ([a placed object's](inspector.md)), or shows **Map Overview** with quick actions when
  nothing is selected.
- **Bottom Drawer (`ed_console.c`):** collapsible **Console & Diagnostics** capturing `Ed_Fail` errors, save notices
  and quick JASS validation.
- **Center Area:** 3D viewport when editing the map; Object Editor, Trigger Editor, Sound Editor and Import Manager
  open cleanly inside `Ed_WorkspaceCenterRect()` without hiding the surrounding workspace.

## Tests

- `games/warcraft-3/tests/test_editor_platform_unit.c` (`edplatform.*`): pure unit tests for themes, polymorphic
  history (undo/redo/merge/groups/eviction), command registry & fuzzy scoring, dock clamping & presets, multi-tab docs,
  list clipper and toasts.
- `games/warcraft-3/tests/test_editor_platform_gui.c` (`editor_platform.*`): end-to-end `CL_EditorRun` tests for the
  docked workspace, `Ctrl+K` Command Palette, theme switching, workspace presets and multi-tab map isolation.
