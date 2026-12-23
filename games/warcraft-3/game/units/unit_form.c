#include "units/unit_form.h"
#include "skills/s_skills.h"
#include "units/hero_ability_delete.h"
#include "units/upgrade_effect.h"

/* Fix (#3267): what a script gave a unit goes with a change of its type unless UnitMakeAbilityPermanent named it, and
 * what a script took from it is forgotten. 1.29.2's Druid of the Claw given Defend had none as a bear nor after it, one
 * whose Roar was taken had it again as a druid, and every other morph did the same (tools/parity/probes/morph-abilities.j).
 * A building's upgrade takes what was given too, but gives nothing back: a Scout Tower without its Abds was a Guard Tower
 * without one (morph-abilities2.j). Ours kept both lists through all of them, SetUnitInvulnerable's Avul too. A Hero keeps
 * a Hero skill it was given as it keeps those it learned (morph-own-ability.j). A removed Attack or Move stays listed
 * until the new type has spawned, since giving it back has to switch it on (G_ActorRestoreSkill). */
static void form_forget_script(edict_t *unit) {
    edictAbilities_s *own = &unit->unit_state->overrides;
    uint32_t kept = 0;
    for (uint32_t i = ARRAY_COUNT(own->added); i-- > 0;) {
        uint32_t const code = own->added[i];
        if (G_ActorSkillPermanent(unit, code) || (G_UnitIsHero(unit) && G_AbilityData(code)->hero)) continue;
        G_DeleteHeroAbility(unit, code);
    }
    if (G_UnitIsStructure(unit)) return;
    FOR_LOOP(i, ARRAY_COUNT(own->removed))
        if (own->removed[i] == BZ_AATK || own->removed[i] == BZ_AMOV) own->removed[kept++] = own->removed[i];
    ARRAY_COUNT(own->removed) = kept;
}

void G_FormLeave(edict_t *unit, formChange_t *out) {
    unitOrders_t const *orders = unit->orders;
    *out = (formChange_t){
        .origin = orders->creep_guard_origin, .last_hit_ms = orders->creep_guard_last_hit_ms,
        .outside_ms = orders->creep_guard_outside_ms, .retries = orders->creep_guard_return_retries,
        .retry_at_ms = orders->creep_guard_retry_at_ms, .enabled = orders->creep_guard_enabled,
        .phase = orders->creep_guard_phase
    };
    out->toggle_count = G_LeaveToggles(unit, out->toggles);
    form_forget_script(unit);
}

/* The guard post comes back as it was: a morph does not capture the unit's present place, nor switch on a guard a script
 * switched off. Any type attacks again whose Attack a script had removed, a Hero's and a Gargoyle's (morph-abilities.j). */
void G_FormTake(edict_t *unit, formChange_t const *in) {
    unitOrders_t *orders = unit->orders;
    orders->creep_guard_origin = in->origin;
    orders->creep_guard_last_hit_ms = in->last_hit_ms;
    orders->creep_guard_outside_ms = in->outside_ms;
    orders->creep_guard_return_retries = in->retries;
    orders->creep_guard_retry_at_ms = in->retry_at_ms;
    orders->creep_guard_enabled = in->enabled;
    orders->creep_guard_phase = in->phase;
    G_ActorRestoreSkill(unit, BZ_AATK);
    G_PublishLostToggles(unit, in->toggles, in->toggle_count);
}

/* #1890. A trained caster's pool shrinks to its untrained size and grows again.
 * 1.29.2 rounds each change separately (at 3:2, 48.89 -> 33 -> 50). Ordinary
 * form changes and temporary overcharge keep their fractional share. */
float G_FormMana(edict_t const *unit, edictStat_t old, float training) {
    float const max = unit->mana.max_value;
    float const base = old.max_value - training;
    if (training > 0 && base > 0 && old.value <= old.max_value && max == old.max_value &&
        G_UnitUpgradeEffectBonus(unit, ID_UPGRADE_EFFECT_MAX_MANA) == training) {
        float const untrained = roundf(old.value * base / old.max_value);
        return MIN(max, MAX(0.0f, roundf(untrained * max / base)));
    }
    float const ratio = old.max_value > 0 ? old.value / old.max_value : 0.0f;
    return MIN(WC3_MANA_OVERCHARGE_LIMIT * max, MAX(0.0f, max * ratio));
}
