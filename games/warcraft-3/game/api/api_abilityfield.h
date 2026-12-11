#ifndef api_abilityfield_h
#define api_abilityfield_h

#include "g_local.h"
#include "api_unitfield.h"
#include "jass/jass.h"

/* Reforged (1.31+) ability-handle and item-ability field natives split from
 * api_unitfield.h to keep each header within the file-size budget. */

uint32_t BlzGetItemAbility(jass_t *j) {
    edict_t *item = jass_checkhandle(j, 1, "item");
    uint32_t const code = (uint32_t)jass_checkinteger(j, 2);
    cstring_t abilities = item && G_IsItem(item) ? G_ItemAbilityList(item) : NULL;
    if (abilities && code) {
        PARSE_LIST(abilities, name, parse_segment) {
            if (strlen(name) == 4 && FS_SLKKey(name) == code) {
                uint32_t *handle = jass_newhandle(j, sizeof(*handle), "ability");
                *handle = code;
                return 1;
            }
        }
    }
    return jass_pushnullhandle(j, "ability");
}

uint32_t BlzGetAbilityIntegerLevelField(jass_t *j) {
    uint32_t const *ability = jass_checkhandle(j, 1, "ability");
    uint32_t const *field = jass_checkhandle(j, 2, "abilityintegerlevelfield");
    float value = 0.0f;
    if (ability && field && !G_AbilityLevelField(*ability, *field, (uint32_t)MAX(0, jass_checkinteger(j, 3)) + 1, &value))
        JassUnitFieldUnsupported("BlzGetAbilityIntegerLevelField", *field);
    return jass_pushinteger(j, (int32_t)value);
}

uint32_t BlzGetAbilityStringLevelField(jass_t *j) {
    uint32_t const *ability = jass_checkhandle(j, 1, "ability");
    uint32_t const *field = jass_checkhandle(j, 2, "abilitystringlevelfield");
    cstring_t value = NULL;
    if (ability && field && !G_AbilityStringLevelField(*ability, *field, (uint32_t)MAX(0, jass_checkinteger(j, 3)) + 1, &value))
        JassUnitFieldUnsupported("BlzGetAbilityStringLevelField", *field);
    return jass_pushstring(j, value ? value : "");
}

/* TODO: ability level data is shared per rawcode; a per-unit copy is needed before one unit's ability can change. */
uint32_t BlzSetAbilityIntegerLevelField(jass_t *j) {
    uint32_t const *field = jass_checkhandle(j, 2, "abilityintegerlevelfield");
    if (field) JassUnitFieldUnsupported("BlzSetAbilityIntegerLevelField", *field);
    return jass_pushboolean(j, false);
}

uint32_t BlzSetAbilityBooleanLevelField(jass_t *j) {
    uint32_t const *field = jass_checkhandle(j, 2, "abilitybooleanlevelfield");
    if (field) JassUnitFieldUnsupported("BlzSetAbilityBooleanLevelField", *field);
    return jass_pushboolean(j, false);
}

uint32_t BlzSetAbilityStringLevelField(jass_t *j) {
    uint32_t const *field = jass_checkhandle(j, 2, "abilitystringlevelfield");
    if (field) JassUnitFieldUnsupported("BlzSetAbilityStringLevelField", *field);
    return jass_pushboolean(j, false);
}

#endif
