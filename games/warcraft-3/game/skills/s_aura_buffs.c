#include "s_skills.h"

#define AB_ID_SPIKED_CARAPACE MAKEFOURCC('A', 'U', 't', 's')

/* The Hero auras' buff on a recipient, as the shared aura cadence leaves it (s_hero_passives.c); the info panel
 * draws the same codes as virtual buff icons. */
static uint32_t (*const aura_buff_of[])(edict_t *) = {
    S_BrillianceAuraBuff,
    S_DevotionAuraBuff,
    S_UnholyAuraBuff,
    S_EnduranceAuraBuff,
    S_VampiricAuraBuff,
    S_ThornsAuraBuff,
    S_TrueshotAuraBuff,
};

/* Count each family once, even when both an item and a Hero grant Endurance (#2044). */
int32_t S_CountAuraBuffs(edict_t *unit) {
    int32_t count = 0;
    FOR_LOOP(i, sizeof(aura_buff_of) / sizeof(*aura_buff_of))
        if (aura_buff_of[i](unit)) count++;
    return count;
}

/* Whether `unit` carries `buff` from a passive aura. Auras act from a cache and put no status on the unit, so
 * GetUnitAbilityLevel(u, 'BHad') read 0 where 1.29.2 reads 1 for every unit inside the aura, the Hero included
 * (#1840). Spiked Carapace's BUts is on the Crypt Lord who has it. */
bool S_UnitHasAuraBuff(edict_t *unit, uint32_t buff) {
    abilityAliasRef_t spiked;
    cstring_t id;

    if (!unit || !unit->inuse || !buff) return false;
    if (buff == MAKEFOURCC('B','o','a','r') && S_RegenGridHasBuff(unit, buff)) return true;
    FOR_LOOP(i, sizeof(aura_buff_of) / sizeof(*aura_buff_of))
        if (aura_buff_of[i](unit) == buff) return true;
    spiked = S_ResolveAbilityAlias(unit, AB_ID_SPIKED_CARAPACE);
    id = spiked.level ? G_AbilityLevel(spiked.alias, spiked.level)->buffID : NULL;
    return id && strlen(id) >= 4 && MAKEFOURCC(id[0], id[1], id[2], id[3]) == buff;
}
