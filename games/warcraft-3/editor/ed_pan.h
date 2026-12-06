/*
 * ed_pan.h - panning the viewport by dragging (ed_pan.c, docs/editor/viewport-pan.md). ed_view.c hands it every press
 * on the map and every pointer move of a pan.
 */
#ifndef ed_pan_h
#define ed_pan_h

#include "ed_local.h"

void Ed_PanPress(int32_t x, int32_t y);
void Ed_PanTo(int32_t x, int32_t y);

#endif
