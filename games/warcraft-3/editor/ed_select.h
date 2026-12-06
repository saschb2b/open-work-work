/*
 * ed_select.h - the selection as the viewport shows it (ed_select.c, docs/editor/selection.md): the box over a selected
 * doodad or unit. ed_view.c draws it with the other overlays; the tests measure it.
 */
#ifndef ed_select_h
#define ed_select_h

#include "ed_local.h"

#define ED_SEL_MIN 8.0f  // pixels; half the selection box's side at least: twice a marker's, so a small or far object's
                         // box stays findable
#define ED_SEL_LINE 2.0f // pixels; the selection box's line, a region outline's (ED_REGION_LINE)

void Ed_DrawSelection(struct nk_command_buffer *out);

#endif
