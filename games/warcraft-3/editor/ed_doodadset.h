/*
 * ed_doodadset.h - what the Doodad palette opens on (ed_doodadset.c, docs/editor/doodad-palette.md): the category
 * [WorldEditMisc]'s DefaultDoodadCategory names, which ed_we.c reads with the categories, and the tileset drop-down
 * over the category's, which ed_doodad.c draws as the palette's first row.
 */
#ifndef ed_doodadset_h
#define ed_doodadset_h

#include "ed_local.h"

void Ed_DoodadDefault(stbIniCache_t const *data);
float Ed_DoodadSetHeight(void);
void Ed_DoodadSetRow(float width);

#endif
