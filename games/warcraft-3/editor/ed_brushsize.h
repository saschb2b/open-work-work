/*
 * ed_brushsize.h - [ and ] for the terrain brush's size, and 1 to 8 for World Editor's "Set Brush Size" commands
 * (ed_brushsize.c, docs/editor/symmetry.md#brush-size): ed_we.c hands it World Editor's strings, ed_control.c
 * registers them with the Command Palette, whose dispatch takes the keys.
 */
#ifndef ed_brushsize_h
#define ed_brushsize_h

#include "ed_local.h"

#define ED_BRUSH_KEYS 8 // World Editor's "Tools - Set Brush Size - 1" to "- 8" (WESTRING_WECOMMAND_BRUSHSIZE1 to 8)

/* World Editor's names for the Set Brush Size commands. */
void Ed_LoadBrushSize(stbIniCache_t const *ini);
void Ed_BrushSizeInit(void);

#endif
