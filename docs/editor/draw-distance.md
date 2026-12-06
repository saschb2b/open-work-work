# Draw distance

Part of the [map editor](../editor.md): how far the [shell](shell.md)'s viewport draws, and what it shows in a wide
window.

The viewport draws the map as far as it reaches. Its far plane lies behind the map's farthest corner, whatever the
view's distance and angle, so zooming out or looking level across the map never cuts the ground off.

- **The far plane** (`Ed_FarPlane`, `ed_view.c`) is the camera's distance from its target, plus the distance from the
  target to the map's farthest corner on the ground, plus `ED_FAR_PAD` (2048, the 16 cliff levels of 128 a map may
  rise). The eye is the camera's distance from the target and no point of the map is farther from the target than
  that corner, so nothing of the map is behind the plane. It follows the view each frame.
- **Before**, the plane was a fixed 5000 from the eye (maptool's). The wheel's farthest zoom (4000) at the view's own
  angle looks 34 degrees down with a vertical field of view of 50 degrees: the window's top row looks 9 degrees down
  and meets the ground about 13000 from the eye, so a black band lay across the top of the view. A camera farther
  than 5000 from its target (View Camera) drew nothing.
- **Depth.** The near plane stays 100. On a map of 256 by 256 tiles the plane is at most about 52000 away, a ratio of
  520 in a 24-bit depth buffer; the ground and the models on it stay apart.
- **What stays 5000** (`ED_CAM_FAR`, the game's `bj_CAMERA_DEFAULT_FARZ`): the far clipping a camera made from the
  view gets ([regions and cameras](regions-and-cameras.md)), and how far around the target the
  [pathing view](pathing.md) tints cells. **TODO:** the pathing view does not reach the far plane; its cells are
  visited one by one each frame, and visiting a whole large map needs the view's frustum first.
- **World Editor 1.29.2** has its own far clipping, which the user moves (`WESTRING_WECOMMAND_CAMERA_CLIP_IN`,
  `_CLIP_OUT`, `WESTRING_WECOMMAND_CAMERA_ADJUSTCLIP`); its default and its keys are in `World Editor.exe`, not in
  its data files. **TODO:** not compared, and no command moves the plane here: the map is drawn whole.
- **The wheel's zoom** stays 400 to 4000.

## A wide window

Nothing was missing here. The view's vertical field of view is fixed (50 degrees, or a viewed camera's) and its
aspect is the window's (`Ed_BuildView`), so a wider window shows more of the map to the sides, never bars; the
pointer's ground point (`TraceLocation`) and the markers (`Ed_Project`) read the same matrix, so every pixel of the
window picks. The pictures of these pages are 16:9 (1280 by 720) and show the ground from edge to edge. The video
modes (`common/video_modes.h`) end at 16:9 and 16:10; a 21:9 window was not run.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_view.c` | `Ed_FarPlane`, `Ed_BuildView`, `ED_CAM_FAR`, `ED_FAR_PAD` |

- **Checks.** `editor.the_far_plane_lies_behind_the_whole_map` (`test_editor_far.c`, `make test-commands`), on the
  pathing map of each edition: at the wheel's farthest zoom, for a camera 9000 from its target and for one looking
  10 degrees down from 6000, all four corners of the map are in front of the eye and before the far plane; a camera
  made from the view keeps far clipping 5000. With the fixed plane the second and third view failed.
