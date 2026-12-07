/*
 * ed_object_tip.h - a text with the game's codes shown as the game draws it (ed_object_tip.c,
 * docs/editor/object-tooltip-preview.md): under the Object Editor's value dialog, while a text holding |cAARRGGBB,
 * |r or |n is edited, the text in its colours and lines. ed_object_ui.c calls it after the dialog.
 */
#ifndef ed_object_tip_h
#define ed_object_tip_h

#include "ed_object.h"

/* After the value dialog's frame: the preview of its text, when it is a text field's and holds a '|'. */
void Ed_ObjTipFrame(void);

#endif
