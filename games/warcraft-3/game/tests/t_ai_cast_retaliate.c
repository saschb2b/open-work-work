#ifdef BZ_TESTS

#include "t_ai_cast_boulder.h"

/* #1125. Hold position outside weapon range so the hit happens at a known instant. The order
 * belongs to that hit, and must survive the automatic Attack that follows the damage. */
static void retaliation(float life, bool hit, bool cast) {
    static UnitAbilities_t const skills = { .abilList = "ACtb" };
    static UnitData_t const data = { .castPoint = 0.47f };
    slkTestData_t *rows = parse_slk_string(boulder_data), *old;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[ACtb]\nOrder=creepthunderbolt\n"));
    edict_t *golem = boulder_unit("ngst", PLAYER_NEUTRAL_AGGRESSIVE, 0);
    edict_t *enemy = boulder_unit("hfoo", 0, 360);
    golem->mana.value = golem->mana.max_value = 400;
    golem->data.UnitAbilities = &skills;
    golem->data.UnitData = &data;
    golem->unitinfo.MoveSpeed = 0;
    enemy->health.value = enemy->health.max_value = life;
    T_ASSERT(unit_issueimmediateorder(enemy, "holdposition"));
    FOR_LOOP(i, 6) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
    T_EQ(S_UnitAttackTarget(golem), enemy);
    T_NULL(G_GetIssuedOrderTarget(golem));
    T_EQ(golem->mana.value, 400);
    if (hit) T_Damage(golem, enemy, 10);
    T_EQ(G_GetIssuedOrderTarget(golem) == enemy, cast);
    FOR_LOOP(i, 5) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
    T_EQ(golem->mana.value, cast ? 325 : 400);
    G_TestPopAbilityConfig();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_ai_cast_retaliate, hold_without_a_hit) { retaliation(220, false, false); }

TEST(wc3_ai_cast_retaliate, hit_checks_the_attackers_life) {
    retaliation(149, true, false);
    retaliation(220, true, true);
    retaliation(420, true, false);
}

#endif
