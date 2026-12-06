/*
 * test_editor_window.c - the editor's window (client/cl_editor.c, docs/editor/shell.md): it inherits the launcher's
 * window, sized for the game's video mode (1280x720 by default), and maximises it before its first frame, once.
 */
#include "test_editor.h"

void TE_SetWindowState(windowState_t state) { te.maximized += state == WINDOW_MAXIMIZED; }

/* The first frame already has the maximised window; Ctrl+Q then closes the editor. */
static void TW_StepFirstFrame(void) {
    if (te.stage) return;
    T_EQ(te.maximized, 1u);
    TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
}

TEST(editor, window_is_maximised) {
    TE_Begin(TW_StepFirstFrame);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 1u);
    T_EQ(te.maximized, 1u);
}
