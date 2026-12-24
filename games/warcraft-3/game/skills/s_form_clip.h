#ifndef S_FORM_CLIP_H
#define S_FORM_CLIP_H

#include "../g_local.h"

/* The clip between two forms that share one model (s_form_clip.c): `move` names it, `alternate` is whether the unit has
 * the other form's tag for whatever comes after it. */
void S_PlayFormClip(edict_t *unit, umove_t *move, bool alternate);

#endif
