#ifdef BZ_TESTS

#include "t_ai_cast_boulder.h"

/* #1125. A fresh acquisition and an explicit Attack on the very same passing Peasant
 * leave the troll fighting the same unit. Only the former provokes the golem's spell. */
static void boulder_help(bool ordered, bool paused, bool hero) {
    static UnitAbilities_t const skills = { .abilList = "ACtb" };
    static UnitBalance_t const paladin = { .strength = 20 };
    slkTestData_t *rows = parse_slk_string(boulder_data), *old;
    float const hour = G_GetTimeOfDay();
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    G_SetTimeOfDay(12);
    G_UpdateTimeOfDay();
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *golem = boulder_unit("ngst", PLAYER_NEUTRAL_AGGRESSIVE, 0);
    edict_t *troll = boulder_unit("nftb", PLAYER_NEUTRAL_AGGRESSIVE, 100);
    edict_t *target = boulder_unit(hero ? "Hpal" : "hpea", 0, 360);
    if (hero) target->data.UnitBalance = &paladin;
    golem->mana.value = golem->mana.max_value = 400;
    golem->data.UnitAbilities = &skills;
    target->health.value = target->health.max_value = hero ? 650 : 220;
    order_move(target, Waypoint_add(&MAKE(vec2_t, 360, 1200)));
    if (ordered) T_ASSERT(unit_issuetargetorder(troll, "attack", target));
    if (paused) G_SetUnitFlag(troll, UNIT_FLAG_PAUSED, true);
    FOR_LOOP(i, 6) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    T_EQ(S_UnitAttackTarget(golem), target);
    if (!paused) T_EQ(S_UnitAttackTarget(troll), target);
    T_EQ(golem->mana.value, (ordered && !hero) || paused ? 400 : 325);
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_ai_cast_help, troll_acquires_the_passing_unit) { boulder_help(false, false, false); }
TEST(wc3_ai_cast_help, script_orders_the_troll_to_attack) { boulder_help(true, false, false); }
TEST(wc3_ai_cast_help, ordered_troll_and_passing_hero) { boulder_help(true, false, true); }
TEST(wc3_ai_cast_help, paused_troll) { boulder_help(false, true, false); }

#endif
