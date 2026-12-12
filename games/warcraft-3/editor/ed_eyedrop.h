/*
 * ed_eyedrop.h - Alt+Click viewport eyedropper (ed_eyedrop.c, docs/editor/ergonomics.md). Picks the ground tile
 * (or cliff type with Shift) on the Terrain palette, or the clicked placed doodad, unit (+ owner), or ground tile
 * from any other palette, updating the active brush/palette and status bar.
 */
#ifndef ed_eyedrop_h
#define ed_eyedrop_h

#include "ed_local.h"

bool Ed_EyedropClick(float x, float y, uint16_t mod);

#endif
