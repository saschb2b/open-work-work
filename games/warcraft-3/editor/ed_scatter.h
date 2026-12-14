/*
 * ed_scatter.h - where the ground takes a strewn doodad (ed_ai_scatter.c, docs/editor/ai-scatter.md): the rules
 * ed_scatter strews by, which the Doodad palette's Paint mode (ed_paint.c) strews by too.
 */
#ifndef ed_scatter_h
#define ed_scatter_h

#include "ed_local.h"

#define ED_SCATTER_SPACING 96.0f // world units; kept to every other doodad when no spacing is given: a tree's
                                 // pathing texture is 128 wide, so trees this far apart still read as a forest

/* Why a point drawn was passed over, counted for ed_scatter's reply; SC_COUNT: the point takes it. */
typedef enum { SC_WATER, SC_DRY, SC_CLIFF, SC_EDGE, SC_CROWD, SC_COUNT } edScatterSkip_t;

/* Why the ground at pos does not take an object that floats or stands, or SC_COUNT when it does: the four corners of
 * its cell inside the map and its boundary, on one cliff layer, all under water for a floating one and all dry for
 * another. */
edScatterSkip_t Ed_ScatterGround(float const pos[2], bool floats);
/* Whether a doodad of the map stands within spacing world units of pos. */
bool Ed_ScatterCrowded(float const pos[2], float spacing);

#endif
