/*
 * units/ability_requires.c - an ability's research requirement as its profile authors it (#2224). The ability's
 * section in Units\*AbilityFunc.txt (or a map's own ability texts) lists in Requires the techs it waits for and in
 * Requiresamount the level each needs, by position: [Afsh] Requires=Rhfs, [Aply] Requires=Rhst with
 * Requiresamount=2. A missing or empty level is 1. The research gate (G_UnitAbilityResearchState in g_building.c)
 * asks it for every upgrade in the unit's UnitBalance upgrades list, for abilities that check dependencies.
 */
#include "units/ability_requires.h"

/* Whether `ability_id`'s Requires names `upgrade_id`, and at which level. */
bool G_AbilityRequiresUpgrade(uint32_t ability_id, uint32_t upgrade_id, int32_t *level) {
    cstring_t const reqs = FindConfigValue(GetClassName(ability_id), "Requires");
    char token[64];
    if (!reqs || !*reqs) return false;
    for (uint32_t i = 0; G_CsvToken(reqs, i, token, sizeof(token)); i++) {
        if (strlen(token) != 4 || FS_SLKKey(token) != upgrade_id) continue;
        cstring_t const amounts = FindConfigValue(GetClassName(ability_id), "Requiresamount");
        if (level) *level = amounts && G_CsvToken(amounts, i, token, sizeof(token)) && atoi(token) > 0 ? atoi(token) : 1;
        return true;
    }
    return false;
}
