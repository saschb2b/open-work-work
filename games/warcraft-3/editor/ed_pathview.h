/*
 * ed_pathview.h - the View menu's Pathing over the whole map, with a legend (ed_pathview.c,
 * docs/editor/pathing-view.md). ed_we.c loads its texts with World Editor's strings, ed_view.c draws it under the
 * other overlays.
 */
#ifndef ed_pathview_h
#define ed_pathview_h

#include "ed_local.h"

void Ed_LoadPathView(stbIniCache_t const *ini);
void Ed_DrawPathing(struct nk_command_buffer *out);

#endif
