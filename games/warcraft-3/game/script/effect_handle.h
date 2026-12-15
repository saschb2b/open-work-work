#ifndef script_effect_handle_h
#define script_effect_handle_h

#include "g_local.h"

bool G_EffectHandleIndex(handle_t value, uint32_t *id);
scriptEffect_t *G_NewEffectHandle(edict_t *art);
void G_DestroyScriptEffect(scriptEffect_t *handle);
edict_t *G_EffectArt(scriptEffect_t const *handle);
vec3_t G_EffectPosition(scriptEffect_t const *handle);

#endif
