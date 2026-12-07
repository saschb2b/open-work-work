/*
 * ed_variation.h - the Doodad palette's placing options (ed_variation.c, docs/editor/palette-variation.md): whether
 * a click draws the variation and the scale or places the chosen variation at the object's own scale. ed_we.c hands
 * it the strings, ed_doodad.c draws its rows under the object list and passes each new placement through it.
 */
#ifndef ed_variation_h
#define ed_variation_h

#include "ed_local.h"
#include "games/warcraft-3/common/w3_placing.h"

/* The options, the palette's for as long as the editor runs; both random as World Editor starts. */
typedef struct {
    nk_bool random_var; /* Place Random Variation; off: var is placed */
    nk_bool random_scl; /* Random Scale; off: the object's default scale */
    uint32_t var;       /* the chosen variation, kept below the chosen object's numVar when it is used */
} edVariation_t;

extern edVariation_t edv;

/* World Editor's strings for the rows; both options random. */
void Ed_LoadVariation(stbIniCache_t const *ini);
/* The rows' height in the palette window, their spacing included. */
float Ed_VariationHeight(void);
/* The rows, in the palette window under the object list; row is the chosen object's, NULL for none. */
void Ed_VariationRows(w3PlaceRow_t const *row);
/* A new placement as the options want it: the chosen variation instead of the drawn one, the default scale instead
 * of the drawn one. The draws were made all the same, so the options do not change what the next click draws. */
void Ed_VariationApply(w3PlaceRow_t const *row, dooDoodad_t *d);

#endif
