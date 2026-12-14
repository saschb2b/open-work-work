# The minimap window

Part of the [map editor](../editor.md): the [shell](shell.md)'s windows. The picture itself, and the one a map is
saved with, are on the [minimap](minimap.md) page.

The editor had no overview of the map and no way to jump to a spot. A window in the lower left corner, titled with
World Editor's `WESTRING_MENU_MINIMAP`, now shows the open map's minimap with the view's outline on it
(`ed_miniwin.c`).

- **The picture** is the one a changed map is saved with: `W3_BuildMinimap` (`w3_minimap.c`) from the terrain, the
  margins and the placements, with the colours and filters `W3_MinimapFor` takes from the game's tables. It is built
  when a map opens and again when the history moved: after an edit, an undo or a redo (`Ed_MiniStale` compares the
  map's path, its terrain, the number of edits applied and the last of them). Never per frame, and not during a
  stroke or a drag: the picture follows when that ends. A map whose `war3map.w3i` is kept as read, or game data
  that lacks a table, gives an empty window and one log line.
- **How it reaches the screen.** The renderer loads textures by file name only, so the editor hands the RGBA picture
  to Nuklear's own device: `EdGL_Picture` (`ed_gl.c`) fills one GL texture, the same one for every build, and the
  window draws it with `nk_image_id`. The tests' stand-in for the device keeps what it was handed.
- **The view's outline** is the ground the viewport's four corners look at (`Ed_MiniView`): each corner's ray
  through the inverse of the view's matrix, down to the ground's height at the camera's target; a corner that looks
  over the horizon ends at the far plane. `W3_MinimapPoint` gives each point its pixel in the picture; the outline
  is cut to the picture.
- **Moving the camera.** A press on the picture puts the camera's target on the spot (`W3_MinimapWorld`, kept inside
  the map), and holding the button drags it along, also when the pointer leaves the picture. A press that began
  elsewhere does nothing here, and a press here does not reach the map under the window.
- **Folding it away.** The title bar's button folds the window to its title.
- **Sharing the left dock.** The Outliner above keeps room for `ED_OUT_MIN_ROWS` whole rows (`Ed_MiniSide`): in a
  short window the picture shrinks below 192 pixels, down to `ED_MINI_MIN` (96), and below that the window folds
  to its title by itself, opening again when the window grows ([small windows](fit.md#small-windows)).

**TODO, not compared with World Editor 1.29.2:** its minimap window floats, is sized by hand and is switched in the
Window menu, which this editor does not have yet; here the window has a fixed place and a picture 192 pixels a
side. View Entire Map (`WESTRING_MENU_VIEWENTIREMAP`) is in the View menu ([Mapmaker ergonomics](ergonomics.md)).

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_miniwin.c`, `ed_miniwin.h` | The window, when the picture is built, the view's outline, the camera by pointer |
| `games/warcraft-3/editor/ed_gl.c`, `ed_nuklear.h` | `EdGL_Picture`: an RGBA picture as a texture Nuklear draws |
| `games/warcraft-3/common/w3_minimap.c`, `w3_minimap.h` | `W3_MinimapPoint` and `W3_MinimapWorld`: a world position's pixel in the picture and back, by the frame the picture is drawn in |
| `ed_ui.c`, `ed_we.c` | `Ed_UIFrame` draws the window after the palette; `Ed_LoadMiniWin` reads its title |

**Checks.** `editor.minimap_window_shows_the_view_and_moves_the_camera`
(`games/warcraft-3/tests/test_editor_miniwin.c`, both editions' fixtures): the title, the picture's place and size,
one build for many frames, the outline around the camera's target and wider at its far side, a press and a drag
moving the camera (to the map's edge once off the picture), no move after the release, one more build after an edit
and after its undo, into the same texture. `editor.minimap_points_and_world_positions_map_both_ways`: both mappings
on a 5 by 4 tile playable area, and neither for an empty one.
