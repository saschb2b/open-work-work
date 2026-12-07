/*
 * ed_dialog.c - a dialog's place in the window (docs/editor/dialogs.md). World Editor's dialogs are Windows dialogs:
 * each opens in the middle of the window and moves by its title bar, so a properties dialog can be taken off the
 * object it edits. The drag is done here, not by Nuklear's NK_WINDOW_MOVABLE: that moves the window inside nk_begin,
 * after the last point where its place can be limited, so a dialog dragged past the window's edge was drawn outside
 * for a frame; and it keeps the window's own size, where Map Properties' pages differ in theirs.
 */
#include "ed_dialog.h"

#define ED_DLG_KEEP 48.0f // pixels; the width of a dialog's title bar that stays inside the window, so it can be
                          // grabbed and brought back: wider than the close box a Windows title bar keeps in view

/* A dialog is new when Nuklear has no window of its name: it frees a window the frame after it was last begun, so one
 * that was closed opens in the middle again. One that is up stays where the last frame had it, and follows the
 * pointer while the left button, pressed on its title bar in an earlier frame, is held (the test Nuklear makes for
 * its movable windows); the press point moves with the dialog, so the drag goes on however far it has gone. The title
 * bar stays below the window's top and above its bottom, ED_DLG_KEEP of its width inside the left and right edges. */
void Ed_DialogPlace(cstring_t id, float w, float h, struct nk_rect *r) {
    struct nk_window const *win = nk_window_find(ed.nk, id);
    struct nk_input *in = &ed.nk->input;
    struct nk_mouse_button *left = &in->mouse.buttons[NK_BUTTON_LEFT];
    float const ww = (float)ed.window.width, wh = (float)ed.window.height;
    *r = nk_rect((ww - w) * 0.5f, (wh - h) * 0.5f, w, h);
    if (!win) return;
    struct nk_rect const bar = nk_rect(win->bounds.x, win->bounds.y, win->bounds.w, Ed_TitleH());
    bool const held = left->down && !left->clicked && nk_input_has_mouse_click_down_in_rect(in, NK_BUTTON_LEFT, bar, nk_true);
    bool const drag = held && !(win->flags & NK_WINDOW_ROM);
    r->x = MAX(ED_DLG_KEEP - w, MIN(win->bounds.x + (drag ? in->mouse.delta.x : 0), ww - ED_DLG_KEEP));
    r->y = MAX(0.0f, MIN(win->bounds.y + (drag ? in->mouse.delta.y : 0), wh - Ed_TitleH()));
    left->clicked_pos.x += r->x - win->bounds.x, left->clicked_pos.y += r->y - win->bounds.y;
}
