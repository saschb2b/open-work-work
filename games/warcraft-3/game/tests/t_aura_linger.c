/*
 * t_aura_linger.c - how long a friendly aura's bonus stays after its source loses the aura (#1695). 1.29.2
 * (tools/parity/probes/item-aura-linger.j on (4)LostTemple.w3m): Footmen beside Paladins whose Ancient Janggo was
 * removed at 1.0, 1.3 and 1.6 s, and one beside a Paladin whose Devotion Aura was removed at 1.0 s, kept the bonus
 * to 4.6 s, all four, the bonus having come at 0.6 s: the aura is checked every 2 s and ends at the second check
 * that finds it gone. The engine ended it at the removal.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

void setup_test_world(void);
void reset_entities(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* Devotion Aura rank 3: 900 reach, 3 armor. */
static const char alg_slk[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Area3\"\nC;Y1;X5;K\"DataA3\"\n"
    "C;Y2;X1;K\"AHad\"\nC;Y2;X2;K\"AHad\"\nC;Y2;X3;K3\nC;Y2;X4;K900\nC;Y2;X5;K3\nE\n";

/* A Paladin of player 0 at x with Devotion Aura learned at rank 3, and a Footman 100 from it. */
static edict_t *alg_pair(float x, edict_t **foot) {
    edict_t *src = alloc_test_unit(MAKEFOURCC('H','p','a','l'), x, 0);
    src->health.value = src->health.max_value = 500;
    src->svflags |= SVF_MONSTER; src->movetype = MOVETYPE_NONE; src->s.player = 0;
    src->data.UnitAbilities = NULL;
    src->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','H','a','d'), .level = 3);
    *foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x + 100.0f, 0);
    (*foot)->s.player = 0; (*foot)->targtype = TARG_GROUND;
    return src;
}

static void alg_unlearn(edict_t *src) { src->unit_state->ranks[0].level = 0; S_AuraProviderOwnershipChanged(src); }

TEST(wc3_aura_linger, a_removed_aura_ends_at_the_second_check_without_it) {
    slkTestData_t *rows = parse_slk_string(alg_slk), *old;
    edict_t *src[3], *foot[3], *walker;

    reset_entities(); setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    level.time = 0;
    FOR_LOOP(i, 3) src[i] = alg_pair(3000.0f * (float)i, &foot[i]);
    alg_pair(-3000.0f, &walker);
    FOR_LOOP(i, 3) T_FEQ(S_DevotionArmorBonus(foot[i]), 3.0f, 0.001f);
    T_FEQ(S_DevotionArmorBonus(walker), 3.0f, 0.001f);
    /* Removed 0.4, 0.7 and 1.0 s after the check at 0: all keep it through the check at 2 s and lose it at 4 s. */
    FOR_LOOP(i, 3) {
        level.time = 400 + 300 * i;
        alg_unlearn(src[i]);
        T_FEQ(S_DevotionArmorBonus(foot[i]), 3.0f, 0.001f);
    }
    walker->s.origin2.x = -3000.0f + 1000.0f; /* out of reach: lost at the next check, as before (not measured) */
    level.time = AURA_UPDATE_MS;
    FOR_LOOP(i, 3) T_FEQ(S_DevotionArmorBonus(foot[i]), 3.0f, 0.001f);
    T_FEQ(S_DevotionArmorBonus(walker), 0.0f, 0.001f);
    level.time = 2 * AURA_UPDATE_MS - 100;
    FOR_LOOP(i, 3) T_FEQ(S_DevotionArmorBonus(foot[i]), 3.0f, 0.001f);
    level.time = 2 * AURA_UPDATE_MS;
    FOR_LOOP(i, 3) T_FEQ(S_DevotionArmorBonus(foot[i]), 0.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

#endif
