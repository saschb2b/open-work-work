/*
 * g_model.h - which of a clip's numbered variants ("Stand - 1", "Stand - 2") an entity plays.
 *
 * 1.29.2 collects the variants of the clip it wants and draws one with the weight 1 / 2^rarity, for every request and
 * again at the end of every loop (docs/games/warcraft-3/unit-animation-properties.md#numbered-variants).
 */
#ifndef CORE_G_MODEL_H
#define CORE_G_MODEL_H

#include "../g_local.h"

/* How a variant is drawn. Its mark leads the request the entity keeps (edict_t animation_request, saved), so that the end
 * of each loop draws by the same rule. The words of a request are read without it. */
typedef enum {
    CLIP_ANY,
    CLIP_FIRST = '=',    /* the model's first one stays: SetDoodadAnimation without animRandom */
    CLIP_FREQUENT = '+', /* the likeliest ones alone: RARITY_FREQUENT */
    CLIP_RARE = '-',     /* the rarest ones alone: RARITY_RARE */
    CLIP_INDEX = '#',    /* "#10", the clip at that place in the model: SetUnitAnimationByIndex */
} clipDraw_t;

static inline clipDraw_t G_ClipDraw(cstring_t request) {
    return request && *request && strchr("=+-#", *request) ? (clipDraw_t)*request : CLIP_ANY;
}

animation_t const *G_ModelAnimation(uint32_t modelindex, uint32_t index);
/* The first clip of a script's words and a type's authored animation names. */
animation_t const *G_ScriptAnimation(uint32_t modelindex, cstring_t animname, cstring_t authored);
animation_t const *G_DrawVariant(edict_t const *ent, animation_t const *clip, clipDraw_t draw);
animation_t const *G_VariantAtFrame(edict_t const *ent, animation_t const *clip);
void G_RestartClip(edict_t *ent);

#endif
