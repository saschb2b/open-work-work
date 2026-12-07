/*
 * ed_dialog.h - a dialog's place in the window (ed_dialog.c, docs/editor/dialogs.md): every dialog opens in the middle
 * and moves by its title bar, as a Windows dialog does. ed_ui.c's Ed_DialogBegin asks before it begins the window.
 */
#ifndef ed_dialog_h
#define ed_dialog_h

#include "ed_local.h"

/* Where the dialog id of w by h pixels (frame and title included) goes this frame: the middle of the window when it
 * opens, then wherever its title bar is dragged, kept within reach. */
void Ed_DialogPlace(cstring_t id, float w, float h, struct nk_rect *r);

#endif
