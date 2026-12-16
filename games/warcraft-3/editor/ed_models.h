/*
 * ed_models.h - the placements as their models in the viewport (ed_models.c, docs/editor/models.md):
 * each placed type's model, loaded through the game's renderer once when the open map first shows it and released
 * when the map closes; the entities the view hands the renderer each frame; picking by the models; World Editor's own
 * models ([WorldEditArt] of UI\WorldEditData.txt) where a placement has none of its own.
 */
#ifndef ed_models_h
#define ed_models_h

#include "ed_local.h"
#include "games/warcraft-3/common/w3_models.h"

#define ED_MODEL_SLOTS 2048 // placed types (layer, id and variation) a map keeps models for, open addressing at most
                            // half full; the 187 1.29.2 maps show at most 262 (maptool -models), a type past the half
                            // is drawn as a marker (logged)

/* What World Editor draws where a placement has no model of its own: [WorldEditArt]'s models, the random ones at
 * [WorldEditMisc]'s scales (ed_models.c's ed_art). */
typedef enum {
    ART_START,
    ART_INVALID_OBJECT,
    ART_INVALID_MODEL,
    ART_RANDOM_UNIT,
    ART_RANDOM_BUILDING,
    ART_COUNT
} edArt_t;

/* A placed type as the viewport draws it, resolved when the open map first shows it: its model (NULL: a marker
 * stands in, logged), a destructable's replaceable texture, and what its table says about every placement of it. */
typedef struct {
    uint32_t id, variation;  /* the key, with the layer */
    edLayer_t layer;
    bool used;
    model_t *model;
    texture_t *skin, *shadow; /* DestructableData.slk's texFile and shadow; NULL for none */
    float scale;             /* UnitUI.slk's modelScale, ItemData.slk's scale or an art's; 0: the placement's */
    float radius;            /* world units; the selection circle (W3_SelectionRadius) */
    int32_t team;            /* UnitUI.slk's teamColor; with custom, whether a placement's colour may win */
    bool custom, unit;       /* unit: war3mapUnits.doo's colour and owner apply, else neutral passive */
    bool helper;             /* its row's useClickHelper: World Editor's click helper stands on it (ed_clickhelp.c) */
    color32_t tint;          /* unit or destructable colour; tinted when not white */
    bool tinted;
} edModel_t;

void Ed_LoadModels(stbIniCache_t const *data);
void Ed_FreeModels(void);
void Ed_ModelsClose(void);
void Ed_DrawModels(void);
edModel_t const *Ed_RecordModel(edLayer_t layer, uint32_t index);
bool Ed_PickModel(float x, float y, edPick_t *pick);

#endif
