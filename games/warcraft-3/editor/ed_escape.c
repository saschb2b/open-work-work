/*
 * ed_escape.c - Escape as Windows' menus and dialogs take it, which World Editor is made of (docs/editor/escape.md):
 * it closes the open menu, drop-down or context menu and nothing else; with none open it is the Cancel of the dialog
 * that is up, through the same code as a click on the button; with neither it is the viewport's own (ed_ui.c's
 * Ed_Shortcut puts the brush or the chosen object down). The key arrives between two frames (ed_main.c's Ed_Event);
 * what takes it answers in the next frame, where Nuklear's pop-ups and the dialogs' buttons are.
 */
#include "ed_escape.h"
#include "ed_testmap.h"

/* What the Escape of this frame's events is for, until the frame's end. */
typedef enum { ESC_NONE, ESC_POPUP, ESC_DIALOG } edEscape_t;

static edEscape_t ed_esc;

/* Whether the last frame had an open pop-up of one of the kinds: a menu, a drop-down, a context menu. A tooltip is a
 * pop-up of Nuklear's too and none of these. */
static bool Ed_PopupOpen(nk_flags kinds) {
    for (struct nk_window const *w = ed.nk->begin; w; w = w->next)
        if (!(w->flags & NK_WINDOW_HIDDEN) && w->popup.active && w->popup.win && (w->popup.type & kinds)) return true;
    return false;
}

bool Ed_EscapeKey(void) {
    if (Ed_TestMapShown()) return Ed_TestMapClose(), true; /* Test Map's options close as a drop-down does */
    ed_esc = Ed_PopupOpen(NK_PANEL_MENU | NK_PANEL_COMBO | NK_PANEL_CONTEXTUAL) ? ESC_POPUP
           : ed.dialog != DLG_NONE                                                ? ESC_DIALOG
                                                                                  : ESC_NONE;
    return ed_esc != ESC_NONE;
}

/* Nuklear's menus, drop-downs and context menus all close as its contextual pop-up does. */
void Ed_EscapePopup(void) {
    if (ed_esc == ESC_POPUP) nk_contextual_close(ed.nk), ed_esc = ESC_NONE;
}

bool Ed_Escaped(void) { return ed_esc == ESC_DIALOG; }
void Ed_EscapeFrame(void) { ed_esc = ESC_NONE; }

/* Windows' drop-down list holds the mouse while it is open: a press outside it closes it and goes nowhere else.
 * Nuklear closes its drop-down on that press too, but the editor would also hand the press to the map, where it
 * placed the chosen object: aiming at an entry of the Unit palette's player menu and missing below the palette window
 * put a unit there. TODO: World Editor 1.29.2 is not compared; an open menu still lets the press through, as Windows
 * replays a press that dismisses a menu. */
bool Ed_DropDownTakes(SDL_Event const *e) {
    return e->type == SDL_MOUSEBUTTONDOWN && (Ed_PopupOpen(NK_PANEL_COMBO) || Ed_TestMapShown()); /* ed_testmap.c's too */
}
