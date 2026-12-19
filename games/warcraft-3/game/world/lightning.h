/* world/lightning.h - lightning bolts (world/g_lightning.c, docs/games/warcraft-3/lightning.md). */
#ifndef WORLD_LIGHTNING_H
#define WORLD_LIGHTNING_H

#include "common/weather.h"
#include "server/game.h"

/* Script lightning handle and endpoint/color state used by presentation serialization. */
typedef struct glightning_s {
    bool inuse;
    lightningEffect_t state;
    edict_t *source_entity;
    uint32_t source_spawn_time;
    edict_t *target_entity;
    uint32_t target_spawn_time;
    float script_color[4];
} gLightning_t;

/* Generic game lightning creation inputs passed by JASS and ability helpers. */
typedef struct lightningaddparams_s {
    uint32_t effect_id;
    vec3_t const *source, *target;
    color32_t color;
    uint32_t duration_ms;
} lightningAddParams_t;

/* Ability-specific lightning art/attachment request resolved through authored data. */
typedef struct abilityLightningParams_s {
    uint32_t ability_id, index;
    edict_t const *source, *target;
    uint32_t duration_ms;
} abilityLightningParams_t;

gLightning_t *G_LightningAdd(lightningAddParams_t const *params);
bool G_LightningValid(gLightning_t const *effect);
void G_LightningAttach(gLightning_t *effect, edict_t const *source, edict_t const *target);
void G_LightningUpdateAttached(gLightning_t *effect);
void G_LightningMove(gLightning_t *effect, vec3_t const *source, vec3_t const *target);
void G_LightningColor(gLightning_t *effect, color32_t color);
void G_LightningScriptColor(gLightning_t *effect, color32_t color, float const *precise);
void G_LightningRemove(gLightning_t *effect);
gLightning_t *G_SpawnAbilityLightning(abilityLightningParams_t const *params);

#endif
