#include "units/hero_ability_delete.h"

bool G_DeleteHeroAbility(edict_t *unit, uint32_t code) {
    if (!unit || !code) return false;
    bool const installed = G_ActorHasSkill(unit, GetClassName(code));
    if (installed && !G_ActorRemoveSkill(unit, code)) return false;

    FOR_LOOP(i, unit->unit_state ? MAX_HERO_ABILITIES : 0) {
        heroability_t *rank = unit->unit_state->ranks + i;
        if (!rank->level || rank->code != code) continue;
        if (!installed) {
            S_DisableAbility(unit, code);
            S_SpellForgetUnitCooldowns(unit, code);
        }
        /* Remove the learned rank while leaving the authored learn list and points intact. */
        *rank = (heroability_t){0};
        S_AuraProviderOwnershipChanged(unit);
        G_InvalidateUnitInfoPanel(unit);
        G_InvalidateUnitCommands(unit);
        return true;
    }
    return installed;
}
