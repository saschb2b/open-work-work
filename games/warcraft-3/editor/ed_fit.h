#ifndef ED_FIT_H
#define ED_FIT_H

#include "ed_local.h"

/* Texts that fit where they are drawn (ed_fit.c, docs/editor/fit.md). */

/* The tooltip of the widget the pointer rests on: right of the pointer as Nuklear puts it, left of it where it would
 * reach past the window's right edge. For every tooltip of the editor, in place of nk_tooltip. */
void Ed_Tooltip(cstring_t text);

#endif
