#ifndef API_REFORGED_HELPERS_H
#define API_REFORGED_HELPERS_H

#include "g_local.h"
#include "jass/jass.h"

static int32_t jass_ability_pos_axis(uint32_t code, cstring_t key, uint32_t axis) {
    cstring_t raw = code ? FindConfigValue(GetClassName(code), key) : NULL;
    int32_t x = 0, y = 0;
    if (raw && sscanf(raw, "%d,%d", &x, &y) >= 1) return axis == 0 ? x : y;
    return 0;
}

uint32_t BlzConvertColor(jass_t *j) {
    uint32_t a = (uint32_t)jass_checkinteger(j, 1) & 0xffu;
    uint32_t r = (uint32_t)jass_checkinteger(j, 2) & 0xffu;
    uint32_t g = (uint32_t)jass_checkinteger(j, 3) & 0xffu;
    uint32_t b = (uint32_t)jass_checkinteger(j, 4) & 0xffu;
    return jass_pushinteger(j, (int32_t)((a << 24) | (r << 16) | (g << 8) | b));
}

uint32_t BlzBitOr(jass_t *j) {
    return jass_pushinteger(j, jass_checkinteger(j, 1) | jass_checkinteger(j, 2));
}

uint32_t BlzBitAnd(jass_t *j) {
    return jass_pushinteger(j, jass_checkinteger(j, 1) & jass_checkinteger(j, 2));
}

uint32_t BlzBitXor(jass_t *j) {
    return jass_pushinteger(j, jass_checkinteger(j, 1) ^ jass_checkinteger(j, 2));
}

uint32_t BlzGetAbilityManaCost(jass_t *j) {
    uint32_t const code = (uint32_t)jass_checkinteger(j, 1);
    abilityLevel_t const *row = G_AbilityLevel(code, (uint32_t)MAX(0, jass_checkinteger(j, 2)) + 1);
    return jass_pushinteger(j, row ? (int32_t)row->cost : 0);
}

uint32_t BlzGetAbilityResearchTooltip(jass_t *j) {
    uint32_t const code = (uint32_t)jass_checkinteger(j, 1);
    int32_t const level = jass_checkinteger(j, 2);
    cstring_t const tip = G_StringForLevel(FindConfigValue(GetClassName(code), "Researchtip"), (uint32_t)MAX(0, level) + 1);
    return jass_pushstring(j, tip ? tip : "");
}

uint32_t BlzGetAbilityResearchExtendedTooltip(jass_t *j) {
    uint32_t const code = (uint32_t)jass_checkinteger(j, 1);
    int32_t const level = jass_checkinteger(j, 2);
    cstring_t const tip = G_StringForLevel(FindConfigValue(GetClassName(code), "Researchubertip"), (uint32_t)MAX(0, level) + 1);
    return jass_pushstring(j, tip ? tip : "");
}

uint32_t BlzGetAbilityIntegerField(jass_t *j) {
    uint32_t const *ability = jass_checkhandle(j, 1, "ability");
    uint32_t const *field = jass_checkhandle(j, 2, "abilityintegerfield");
    AbilityData_t const *row;
    int32_t value = 0;
    if (!ability || !field) return jass_pushinteger(j, 0);
    row = G_AbilityData(*ability);
    switch (*field) {
        case MAKEFOURCC('a','b','p','x'): value = jass_ability_pos_axis(*ability, "Buttonpos", 0); break;
        case MAKEFOURCC('a','b','p','y'): value = jass_ability_pos_axis(*ability, "Buttonpos", 1); break;
        case MAKEFOURCC('a','u','b','x'): value = jass_ability_pos_axis(*ability, "Unbuttonpos", 0); break;
        case MAKEFOURCC('a','u','b','y'): value = jass_ability_pos_axis(*ability, "Unbuttonpos", 1); break;
        case MAKEFOURCC('a','r','p','x'): value = jass_ability_pos_axis(*ability, "Researchbuttonpos", 0); break;
        case MAKEFOURCC('a','r','p','y'): value = jass_ability_pos_axis(*ability, "Researchbuttonpos", 1); break;
        case MAKEFOURCC('a','l','e','v'): value = row ? row->levels : 0; break;
        case MAKEFOURCC('a','r','l','v'): value = row ? row->reqLevel : 0; break;
        case MAKEFOURCC('a','l','s','k'): value = row ? row->levelSkip : 0; break;
        case MAKEFOURCC('a','p','r','i'): value = row ? row->priority : 0; break;
        case MAKEFOURCC('a','m','s','p'): {
            cstring_t ms = FindConfigValue(GetClassName(*ability), "Missilespeed");
            value = ms ? atoi(ms) : 0;
            break;
        }
        default: break;
    }
    return jass_pushinteger(j, value);
}

uint32_t BlzGetAbilityBooleanField(jass_t *j) {
    uint32_t const *ability = jass_checkhandle(j, 1, "ability");
    uint32_t const *field = jass_checkhandle(j, 2, "abilitybooleanfield");
    AbilityData_t const *row;
    bool value = false;
    if (!ability || !field) return jass_pushboolean(j, false);
    row = G_AbilityData(*ability);
    switch (*field) {
        case MAKEFOURCC('a','h','e','r'): value = row && row->hero; break;
        case MAKEFOURCC('a','i','t','e'): value = row && row->item; break;
        case MAKEFOURCC('a','c','h','d'): value = row && row->checkDep; break;
        default: break;
    }
    return jass_pushboolean(j, value);
}

/* TODO: per-item runtime name override has no saved state yet; matches BlzSetAbilityTooltip. */
uint32_t BlzSetItemName(jass_t *j) {
    static bool warned;
    (void)j;
    if (!warned) { warned = true; fprintf(stderr, "WC3: BlzSetItemName is not implemented; ignoring\n"); }
    return 0;
}

/* TODO: runtime presentation skin swapping (Reforged BlzSetUnitSkin) is not implemented yet. */
uint32_t BlzSetUnitSkin(jass_t *j) {
    static bool warned;
    (void)j;
    if (!warned) { warned = true; fprintf(stderr, "WC3: BlzSetUnitSkin is not implemented; ignoring\n"); }
    return 0;
}

#endif
