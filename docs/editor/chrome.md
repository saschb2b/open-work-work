# The workspace chrome

Part of the [map editor](../editor.md), on the [editor platform](platform.md): how the bars, docks and tabs look and
why. The arrangement is the editor's own, taken from what Unity's and Unreal's editors have taught users to expect,
not compared with World Editor 1.29.2 by shot; World Editor's data still names every text, icon and the chosen
button's colour.

![The editor with Echo Isles open: menus and the segmented workspace switcher on the top bar, document tab, toolbar with its groups and Test Map at the centre, the Outliner and Minimap docked left, the terrain palette docked right, the Console drawer below the viewport](../images/editor-chrome.jpg)

| Part | What it does | Code |
|---|---|---|
| Docked panels | Square and flush: no frame or rounding of their own (`window.rounding` is 0; modals, the Command Palette and toasts push `EDP_RADIUS_MD` back). Hairlines (`border_subtle`) are the only separation | `edp_theme.c`, the panel windows |
| Dock tabs | The active tab is the panel's own surface down to the strip's bottom, so it joins its body, with a 2-pixel accent line on top; the others are muted text, raised under the pointer. The strip's hairline stops at the active tab | `edp_dock.c` |
| Splitters | A 5-pixel grab area in the chrome colour with one centred hairline, the accent and 2 pixels while the pointer is on it or drags it | `edp_dock.c` |
| Document tabs | The title and its `×` are one tab; the active one is the toolbar's surface, joining the toolbar below, with the accent line on top. `×` shows on the active tab and the one under the pointer | `edp_doc.c` |
| Top bar | Menus left; the workspace presets as one segmented control (`Edp_Segmented`), a search field (`Edp_SearchTrigger`) that opens the Command Palette with its `Ctrl+K` chip, and the theme toggle | `edp_chrome.c`, `ed_ui.c` |
| Toolbar | World Editor's groups with a 1-pixel rule between them (`Edp_ToolbarSeparator`); Test Map, World Editor's last button, at the bar's centre on a green-tinted button with its label, where Unity and Unreal put Play; the Outliner, Inspector and Console toggles right-aligned | `ed_chrome.c`, `ed_tools.c` |
| Chosen button | World Editor's `SelectedButtonOverlay` over it, as before, now with rounded corners and an accent outline (`Ed_ChromeMark`) | `ed_chrome.c` |
| Terrain palette | The whole docked column and height; its buttons reflow to as many to a line as the column holds (at least the widest brush section's), a scrollbar's room kept | `ed_ui.c`, `ed_workspace.c` |
| Outliner | Zebra rows and a badge tinted by layer: units their owner's colour with the owner's badge ([the Scene Outliner](outliner.md#the-owner-badge)), doodads green, regions amber, cameras violet | `ed_outliner.c` |
| Minimap | The Left Dock's whole width, the picture centred, the Outliner ending where its title starts (`Ed_MiniHeight`) | `ed_miniwin.c`, `ed_workspace.c` |
| Inspector | Category headers with a filled disclosure triangle; number fields' step arrows are quiet glyphs, bright under the pointer | `edp_inspect.c`, `edp_theme.c` |
| Status bar | A hairline on top; a dot before the map's path, amber with unsaved edits and green once saved | `ed_ui.c`, `ed_chrome.c` |
| Command Palette | A scrim dims the workspace behind it | `edp_cmd.c` |
| World Editor's icons | Drawn dark on Windows' light grey bar, so on the dark theme the GL shader lifts their lightness (`icon_lift`, 0.55; 0 on Light): black strokes turn light grey, white stays white, hue is kept. Only textures loaded through `Ed_ArtIcon` are lifted: the toolbar, the tools, the terrain palette's brushes and cliffs, the trigger editor's icons. Tiles, models' icons and the minimap are the game's art and stay as they are | `ed_chrome.c`, `ed_gl.c`, `edp_theme.c` |

## What to know when changing it

- **A static row places its n-th widget n spacings in**, from the spacing of the moment (`nk_layout_widget_space`):
  pushing `window.spacing` in the middle of a row moves every later widget. `Edp_SegmentedWidth` counts the row's
  gaps instead, and `Ed_ChromeSkipTo` reaches a point with a spacer slot after peeking at the next widget's x.
- **A theme changes at the next frame's start.** `Ed_WorkspaceToggleTheme` flags it and
  `Ed_WorkspaceBeginFrame` runs `Edp_ThemeApply`: the toggle's click runs inside the top bar's pushed window styles,
  and their pops put the old theme's panel background back, which had left every docked panel dark in the light
  theme.
- **The overlay tests count draw commands.** Square filled rectangles and square outlines are what they search for
  markers and placing previews (`test_editor_gl.c`), and `test_editor_brushmark.c` expects no filled circle in a
  frame without a brush: the status bar's dot is a fully rounded rectangle, not `nk_fill_circle`.
- **The lift is per draw command.** Nuklear batches by texture, and `EdGL_Render` sets the `Lift` uniform from
  `Ed_IconLift(texture)` before each batch; the test build's device records the same value per image
  (`te.images[].lift`). A new World Editor UI icon goes through `Ed_ArtIcon`, or it stays near black on the dark
  theme. The marks are cleared at `Ed_UIInit`, since GL names of an earlier context may name other textures.

## Tests

`games/warcraft-3/tests/test_editor_chrome.c` (`editor_chrome.*`): a click on the top bar's Light restyles the
docked panels with the light surface on the next frames and Dark turns them back, and Test Map's icon stands at the
toolbar's middle, left of the dock toggles; on the dark theme Undo, Test Map and the terrain palette's brushes are
drawn lifted, on Light none is, and the game's art never is. `test_editor_fit.c` hovers the reflowed palette's rightmost button,
which reaches the window's right edge, for the tooltip that must stay inside it.
