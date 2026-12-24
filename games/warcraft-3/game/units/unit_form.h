#ifndef WC3_UNIT_FORM_H
#define WC3_UNIT_FORM_H

#include "g_local.h"
#include "units/leave_orders.h"

/* What the change of a unit's type has to know of the old one: G_TransformUnitType fills it with G_FormLeave before it
 * rebinds the type and hands it to G_FormTake once the new one has spawned. It lives on the stack for that call. */
typedef struct {
    leaveToggle_t toggles[LEAVE_TOGGLES]; // Defend and Immolation as the old type had them
    uint32_t toggle_count;
    /* The post a creep guards, orders->creep_guard_* : a spawn takes the unit's present place for a new one. */
    vec2_t origin;
    uint32_t last_hit_ms, outside_ms, retries, retry_at_ms;
    bool enabled;
    creepGuardPhase_t phase;
} formChange_t;

void G_FormLeave(edict_t *unit, formChange_t *out);
void G_FormTake(edict_t *unit, formChange_t const *in);

/* A zero previous type denotes a newly created unit. */
void G_SpawnUnitForm(edict_t *unit, uint32_t previous_type);
void G_ApplyFormAutocast(edict_t *unit, uint32_t previous_type);
float G_FormMana(edict_t const *unit, edictStat_t old, float training);

#endif
