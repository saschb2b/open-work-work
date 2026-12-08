/*
 * test_editor_window.c - the editor's window (client/cl_editor.c, docs/editor/shell.md): a program of its own (the
 * launcher's Editor starts it), it comes up in a plain window whatever the game's display says (borderless by
 * default), and maximises it before its first frame, once; the game's display settings stay as they were.
 */
#include "test_editor.h"

extern uint32_t test_init_flags; /* test_launcher.c's CL_InitRenderer: the display the renderer was asked for */

void TE_SetWindowState(windowState_t state) { te.maximized += state == WINDOW_MAXIMIZED; }

/* The first frame already has the maximised window; Ctrl+Q then closes the editor. */
static void TW_StepFirstFrame(void) {
    if (te.stage) return;
    T_EQ(te.maximized, 1u);
    TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
}

TEST(editor, window_is_maximised) {
    TE_Begin(TW_StepFirstFrame);
    Cvar_Set("vid_native", "1");
    Cvar_Set("vid_fullscreen", "1"); /* the game's borderless default */
    test_init_flags = ~0u;
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 1u);
    T_EQ(te.maximized, 1u);
    T_EQ(test_init_flags, (uint32_t)VID_WINDOWED); /* a plain window, not the game's borderless one */
    T_STREQ(Cvar_String("vid_fullscreen", ""), "1");
    Cvar_Set("vid_native", "0");
    Cvar_Set("vid_fullscreen", "0");
}
