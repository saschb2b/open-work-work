#ifndef UNITS_SCRIPT_CLIP_H
#define UNITS_SCRIPT_CLIP_H

#include "g_local.h"
#include "core/g_model.h"

/* The animation natives for units; a name or an index the unit does not take changes nothing. */
void G_ScriptSetClip(edict_t *unit, cstring_t name, clipDraw_t draw);
void G_ScriptSetClipIndex(edict_t *unit, int32_t index);
void G_ScriptQueueClip(edict_t *unit, cstring_t name);
void G_ScriptAddAnimationProperties(edict_t *unit, cstring_t properties, bool add);

bool G_StoppedUnitStands(edict_t *unit);
bool G_KeepsScriptClip(edict_t const *unit, umove_t const *next);
bool G_StandingClipEnds(edict_t *unit);
animation_t const *G_SavedUnitClip(edict_t *unit);

#endif
