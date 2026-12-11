# Panning with the arrow keys

Part of the [map editor](../editor.md): the [shell](shell.md)'s viewport.

| Key | What it does |
|---|---|
| Up, Down, Left, Right | While held, the view moves that way on the screen: Up is away from the viewer however the view is turned by a camera. Two arrows move diagonally |
| Shift with an arrow | Three times as fast |

- **Speed.** `ED_KEYPAN_SPEED` (0.6) times the camera's distance a second, so the picture moves about a third of the
  window's width a second at any zoom; `ED_KEYPAN_FAST` (3) times that with Shift. The step is the frame's
  milliseconds times the speed, so it does not depend on the frame rate or on the keyboard's repeat rate.
- **The map's edge.** The camera's target stays inside the map (`Ed_MapRect`).
- **Who has the keyboard.** The arrows are the map's only while no dialog is up and neither the Trigger Editor's nor
  the Object Editor's window is shown: fields and lists keep them there (the Object Editor's tree walks with Up and
  Down). An arrow with Ctrl or Alt is not taken (Ctrl+Left and Ctrl+Right move by words in a field). A key that
  was held when a dialog came up is let go.
- **World Editor 1.29.2** has these commands: its Configure Controls list names them
  `WESTRING_WECOMMAND_CAMERA_TRANSLATE_UP`, `_DOWN`, `_LEFT`, `_RIGHT` and `_FAST_UP` to `_FAST_LEFT`. **TODO:** its
  keys for them and its speeds are in `World Editor.exe`, not in its data files, and its menus cannot be read here
  (the install's World Editor stops at its licence dialog); the arrows, Shift and the speeds are this editor's, not
  compared.
- **In a script.** `ed_keydown Up`, `wait 60`, `ed_keyup Up` holds the key for 60 frames
  ([scripted control](scripted-control.md)); `ed_key Up` holds it for one.

| Code | What it holds |
|---|---|
| `games/warcraft-3/editor/ed_keypan.c`, `ed_keypan.h` | The key table, `Ed_KeyPanEvent` (which arrows are down), `Ed_KeyPanFrame` (the step) |
| `ed_main.c` | Hands every event to the first and runs the second before each frame's view is built |

- **Checks.** `editor.arrow_keys_pan_the_view` (`test_editor_keypan.c`, `make test-commands`), on the pathing map of
  each edition through the host's real loop: Up held moves the target north frame after frame without another key
  event and stops when it is let go; Right moves twice as far from twice the distance and in twice the time, south
  in a view that looks east, and no farther than the map's edge; Shift is faster; Ctrl+Left, a dialog coming up with
  Down held, and Down under a dialog move nothing.
