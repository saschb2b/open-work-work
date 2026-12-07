/*
 * ed_height.h - a placed object's height (ed_height.c, docs/editor/doodad-height.md): the z a doodad or unit takes
 * when it moves, and Ctrl+Page Up and Ctrl+Page Down raising and lowering the selected doodad. ed_doc.c asks for a
 * move's z, ed_view.c for a drag's, ed_main.c hands it the keys.
 */
#ifndef ed_height_h
#define ed_height_h

#include "ed_local.h"

/* The z of record index of a layer moved from from (x, y, z) to to (x, y): where a new one would stand there (the
 * ground; the water surface under a floating doodad), and for a doodad with war3map.doo's z flag as far over it as
 * it was over that at from. */
float Ed_MovedZ(edLayer_t layer, uint32_t index, float const from[3], float const to[2]);
/* A key press: true when it was Ctrl+Page Up or Ctrl+Page Down (and the selected doodad, if any, took the step). */
bool Ed_HeightShortcut(SDL_Event const *event);

#endif
