# Panning by dragging

Part of the [map editor](../editor.md): the [shell](shell.md)'s viewport.

A drag on the map with the right or middle button moves the view (the left button on bare ground draws the
[selection](selection.md) rectangle). The point of the ground the button went down on stays under the pointer until the button is
let go, as a hand moves a sheet of paper.

![The view after a right drag from the shop to the yellow mark: before the change the shop went past the pointer, now it is under it](../images/editor-pan.jpg)

- **Before.** The camera's target moved `0.0025` times the camera's distance for each pixel, along the map's x and y:
  the speed did follow the zoom, but at 1280 by 720 the ground ran about 1.6 times as fast as the pointer, by another
  factor in a window of another height, and in a view turned by a camera (View Selected Camera, the preview of
  Camera Properties) it ran along the map's axes instead of the drag's.
- **Now.** `Ed_PanPress` keeps the ground point under every press on the map (`re.TraceLocation`, so a hill is grabbed
  at its own height); `Ed_PanTo` puts the camera's target where the view's ray through the pointer meets the level
  plane at that height in the grabbed point again. That holds at any zoom, window size, field of view, rotation and
  angle of attack, and needs no speed constant. A press beside the terrain grabs the level plane at the height of the
  ground under the camera's target, so a drag that begins off the map still pans; a pointer above the horizon moves
  nothing.
- **Several moves a frame.** The view (`ed.view`) is built once a frame, the camera moves with every pointer event.
  The pointer's ground is therefore taken relative to the target the view was built on (`ed.view.target`), not to the
  camera as it is now: two moves in one frame end where one would.
- **Over hills.** The camera's target follows the ground under it ([shell](shell.md)), so while a drag crosses a slope
  the whole view rises or sinks with it and the grabbed point slips by that much for a frame; the next pointer move
  takes it back.
- **World Editor 1.29.2** moves its camera by a step for each pixel of a right drag (`WESTRING_WECOMMAND_CAMERA_TRANSLATE`);
  the step is its code's, not in its data, and is not compared. Holding the grabbed ground is this editor's own, an
  improvement on it.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_pan.c`, `ed_pan.h` | `Ed_PanPress`, `Ed_PanTo`, the ray through a pixel onto a level plane |
| `ed_view.c` | Hands every press on the map and every pointer move of a pan (`DRAG_PAN`) to them |

- **Checks.** `editor.a_drag_keeps_the_grabbed_ground_under_the_pointer` (`test_editor_pan.c`, `make test-commands`),
  on the pathing map of each edition: a right drag at the opening view, a middle drag over two pointer moves in one
  frame in a view turned 30 degrees, tilted and 3000 units away; after each the
  ground under the pointer is the ground that was grabbed, within half a unit. A left drag on bare ground leaves the
  camera where it is. The Frozen Throne's run has its
  stand-in ground 240 units up. On Twisted Meadows (1280 by 720, `ed_camera 0 0 2400`, `ed_press right` on the shop,
  `ed_move` 300 pixels left and 240 up) `ed_state`'s `ground=` reads `-52.2,-495.9` before and after the drag; the
  old pan left `735.7,-1042.9` under the pointer.
