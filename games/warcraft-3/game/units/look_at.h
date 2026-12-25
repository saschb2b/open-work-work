#ifndef UNITS_LOOK_AT_H
#define UNITS_LOOK_AT_H

#include "server/game.h"
#include "core/component.h"

#define LOOK_AT_PART 48 // characters; WC3_BONE_ASKED_MAX of the words in common/attach_words.h, 11 at most, spaced

/* What a script points a part of the unit's model at (SetUnitLookAt, #2935), until ResetUnitLookAt, the next call, or
 * an attack of a tower, which aims its head by itself. */
typedef struct {
    component_t component;
    char part[LOOK_AT_PART]; /* which part: words of a bone's name, the first the one it must have */
    uint32_t target;         /* edict number of the unit it looks at */
    uint32_t target_serial;  /* its edict_t.serial: a reused slot is not the target */
    vec3_t at;               /* where the target was last; the part goes on pointing there once it is gone */
    vec3_t offset;           /* world units from there */
} lookAt_t;

void G_SetUnitLookAt(edict_t *unit, cstring_t bone, edict_t const *target, vec3_t const *offset);
void G_RunLookAt(edict_t *unit); /* each think */
void G_CustomizeLookAt(uint32_t player, edict_t const *unit, entityState_t *state); /* state->look_* for one viewer */

#endif
