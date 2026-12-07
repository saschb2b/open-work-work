# Moving a dialog

Part of the [map editor](../editor.md): behaviour of the [shell](shell.md)'s dialogs that World Editor 1.29.2 gets
from Windows, as [Escape](escape.md) is.

Every dialog opens in the middle of the window and moves by its title bar, so a properties dialog can be taken off
the object it edits. It stays where it is let go until it closes, and opens in the middle again the next time.

- **The drag** is `Ed_DialogPlace` (`games/warcraft-3/editor/ed_dialog.c`), which `Ed_DialogBegin` (`ed_ui.c`)
  asks for the dialog's rectangle before it begins the window; every dialog goes through `Ed_DialogBegin`, so a new
  one moves without a line of its own. While the left button, pressed on the title bar in an earlier frame, is held,
  the dialog follows the pointer's movement.
- **Within reach.** The title bar stays below the window's top and above its bottom, and `ED_DLG_KEEP` (48) pixels
  of its width stay inside the left and right edges, so a dialog can always be grabbed and brought back. The press
  point moves with the dialog, so a drag past an edge goes on as soon as the pointer comes back.
- **Not Nuklear's `NK_WINDOW_MOVABLE`.** Nuklear moves such a window inside `nk_begin`, after the last point where
  its place can be limited: dragged past the window's edge, the dialog was drawn outside for a frame. It also keeps
  the window's own size and ignores the one `nk_begin` is given, and Map Properties' pages differ in size. Without
  the flag Nuklear takes the rectangle it is given every frame, and the last frame's place is the window's own
  (`nk_window_find`): a dialog that closed has no window the frame after, which is what puts the next one in the
  middle.
- **Scripts.** `ed_move`, `ed_press`, `ed_move`, `ed_release` on a title bar move a dialog as a hand does
  ([scripted control](scripted-control.md)); a script that reads pixels off a screenshot reads them after the move.
- **Checks.** `editor.dialogs_move_by_their_title_bar_and_stay_in_the_window`
  (`games/warcraft-3/tests/test_editor_dialogmove.c`, both editions): the Open dialog and a placed unit's properties
  start in the middle, follow a drag with their OK button, stay when let go, keep the title within reach after a drag
  far past the lower right and one far past the upper left, and Open is in the middle again when opened anew.
- **TODO.** The palettes do not move (World Editor's are windows of their own); a dialog's place is not remembered
  between two openings, as Windows does not remember it either.
