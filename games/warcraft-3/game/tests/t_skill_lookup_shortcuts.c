/*
 * t_skill_lookup_shortcuts.c - the shortcuts that keep a night's Shadow Meld check cheap (#1268) answer as the full
 * lookups did. At night S_AuraUnitActive asks S_ShadowMeldActive about every unit an aura looks at, and that asked
 * G_UnitAbilityLevel for Ashm and Ahid and walked the unit's inventory abilities: 8% of DotA 6.83c's server tick. Now
 * actor_has_skill skips the token walk when the list lacks the rawcode's bytes, G_HeroSkillLevel looks up a base code
 * only for a learned rank, and the carried check stops at a unit without an inventory. These pin the answers: a token
 * equal to the rawcode, quoted or among longer tokens that merely contain it; a custom hero rank found by its base
 * code; a Shadow Meld from the authored list hiding a unit at night before its first update.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define SLS_ASHM MAKEFOURCC('A', 's', 'h', 'm') // Shadow Meld
#define SLS_AHAD MAKEFOURCC('A', 'H', 'a', 'd') // Devotion Aura, the custom rank's base code
#define SLS_A00D MAKEFOURCC('A', '0', '0', 'D') // a custom Devotion Aura rank

/* A00D is a Devotion Aura; Ashm fades in 1.2 s. */
static char const sls_slk[] =
    "ID;PWXL;N;E14;Y3;X4\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y2;X1;K\"Ashm\"\nC;Y2;X2;K\"Ashm\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"1.2\"\n"
    "C;Y3;X1;K\"A00D\"\nC;Y3;X2;K\"AHad\"\nC;Y3;X3;K\"3\"\nE\n";

static edict_t *sls_unit(UnitAbilities_t const *list) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 0, 0);
    unit->data.UnitAbilities = list;
    return unit;
}

TEST(wc3_skill_lookup_shortcuts, a_token_equal_to_the_rawcode_is_found_and_one_containing_it_is_not) {
    static UnitAbilities_t const plain = { .abilList = "Aatk,AInv,Ashm" };
    static UnitAbilities_t const quoted = { .abilList = "Aloc, \"Ashm\"" };
    static UnitAbilities_t const longer = { .abilList = "AAshm,Ashmx,Aloc" };
    static UnitAbilities_t const none = { .abilList = "Aatk,AInv" };
    reset_entities(); setup_test_world();
    T_ASSERT(G_ActorHasSkill(sls_unit(&plain), "Ashm"));
    T_ASSERT(G_ActorHasSkill(sls_unit(&quoted), "Ashm"));
    T_ASSERT(!G_ActorHasSkill(sls_unit(&longer), "Ashm"));
    T_ASSERT(G_ActorHasSkill(sls_unit(&longer), "Aloc"));
    T_ASSERT(!G_ActorHasSkill(sls_unit(&none), "Ashm"));
    T_ASSERT(!G_ActorHasSkill(sls_unit(&none), "Ash"));
    T_EQ(G_UnitAbilityLevel(sls_unit(&plain), SLS_ASHM), 1);
    T_EQ(G_UnitAbilityLevel(sls_unit(&none), SLS_ASHM), 0);
}

TEST(wc3_skill_lookup_shortcuts, a_custom_hero_rank_is_found_by_its_base_code) {
    slkTestData_t *rows = parse_slk_string(sls_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *hero, *plain;
    reset_entities(); setup_test_world();
    hero = alloc_test_unit(MAKEFOURCC('H', 'p', 'a', 'l'), 0, 0);
    plain = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 40, 0);
    hero->data.UnitAbilities = plain->data.UnitAbilities = NULL;
    hero->unit_state->ranks[1] = MAKE(heroability_t, .code = SLS_A00D, .level = 2);
    T_EQ(G_UnitAbilityLevel(hero, SLS_A00D), 2);
    T_EQ(G_UnitAbilityLevel(hero, SLS_AHAD), 2);
    T_EQ(G_UnitAbilityLevel(plain, SLS_AHAD), 0);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_skill_lookup_shortcuts, an_authored_shadow_meld_hides_at_night_and_a_unit_without_one_does_not) {
    static UnitAbilities_t const archer = { .abilList = "Aatk,Ashm" };
    static UnitAbilities_t const footman = { .abilList = "Aatk,Adef" };
    slkTestData_t *rows = parse_slk_string(sls_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *melder, *other;
    reset_entities(); setup_test_world(); level.time = 1000;
    G_SetTimeOfDay(0.0f);
    G_UpdateTimeOfDay();
    melder = sls_unit(&archer), other = sls_unit(&footman);
    T_NULL(melder->inventory);
    melder->stand = other->stand = unit_stand;
    unit_stand(melder); unit_stand(other);
    /* Before either's first update, as a script reads it right after CreateUnit (#1688). */
    T_ASSERT(S_ShadowMeldActive(melder));
    T_ASSERT(!S_AuraUnitActive(melder));
    T_ASSERT(!S_ShadowMeldActive(other));
    T_ASSERT(S_AuraUnitActive(other));
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
