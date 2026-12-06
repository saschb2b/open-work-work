/*
 * ed_escape.h - Escape and the open pop-ups (ed_escape.c, docs/editor/escape.md): Escape closes an open menu,
 * drop-down or context menu, else it is the Cancel of the dialog that is up; and a press outside an open drop-down
 * only closes it. ed_main.c asks for each event, the menus and drop-downs and ed_ui.c's Ed_Buttons answer in the frame.
 */
#ifndef ed_escape_h
#define ed_escape_h

#include "ed_local.h"

/* Escape went down: true when a pop-up or a dialog takes it, false when it is the viewport's (the brush goes down). */
bool Ed_EscapeKey(void);
/* Inside an open menu, drop-down or context menu, each frame: closes it when Escape is its. */
void Ed_EscapePopup(void);
/* In a dialog's frame: whether Escape waits for the dialog's answer (Ed_Buttons gives it Cancel). */
bool Ed_Escaped(void);
/* The frame's end: an Escape nothing answered is dropped. */
void Ed_EscapeFrame(void);
/* Whether a mouse event is a press that an open drop-down takes to close, so it does not reach the map. */
bool Ed_DropDownTakes(SDL_Event const *e);

#endif
