#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"

/* #1247. A troll acquires the Peasant just after the golem's own scan. The golem can throw from
 * where it stands. A chase before casting would put even the far Peasant inside its next acquisition. */
static void camp_boulder_acquire(float distance, bool reacquire) {
    static UnitAbilities_t const skills = { .abilList = "ACtb" };
    static UnitBalance_t const worker = { .type = "peon" };
    float const hour = G_GetTimeOfDay();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    G_SetTimeOfDay(12);
    G_UpdateTimeOfDay();
    slkTestData_t *rows = parse_slk_string(boulder_data), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *troll = boulder_unit("nftb", PLAYER_NEUTRAL_AGGRESSIVE, 100);
    troll->s.origin2.y = -100;
    troll->unit_state->attack1.range = 500;
    gi.LinkEntity(troll);
    edict_t *golem = boulder_unit("ngst", PLAYER_NEUTRAL_AGGRESSIVE, 0);
    golem->collision = 32;
    golem->mana.value = golem->mana.max_value = 400;
    golem->data.UnitAbilities = &skills;
    UnitData_t data = *golem->data.UnitData;
    data.castPoint = 0.47f;
    data.castBackSwing = 0.56f;
    golem->data.UnitData = &data;
    edict_t *target = boulder_unit("hpea", 0, distance);
    target->collision = 16;
    target->data.UnitBalance = &worker;
    target->health.value = target->health.max_value = 220;
    T_ASSERT(unit_issueimmediateorder(target, "holdposition"));
    FOR_LOOP(i, 10) {
        level.time += FRAMETIME;
        if (G_ShouldAcquireThisFrame(golem)) break;
    }
    level.time += FRAMETIME;
    T_ASSERT(!G_ShouldAcquireThisFrame(golem));
    uint32_t const from = level.events.write;
    G_UnitAcquire(troll);
    T_EQ(S_UnitAttackTarget(troll), target);
    T_EQ(S_SpellPendingCode(golem), MAKEFOURCC('A','C','t','b'));
    FOR_LOOP(i, 20) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
    T_EQ(golem->mana.value, 325);
    uint32_t acquired = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->type == EVENT_UNIT_ACQUIRED_TARGET && event->edict == golem && event->source == target) acquired++;
    }
    T_EQ(acquired, reacquire ? 2u : 1u);
    T_EQ(S_UnitAttackTarget(golem), reacquire ? target : NULL);
    if (!reacquire) T_FEQ(golem->s.origin2.x, 0, 0.01f);
    G_SetTimeOfDay(hour);
    G_UpdateTimeOfDay();
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_camp_boulder_acquire, in_reach_after_cast) { camp_boulder_acquire(525, true); }
TEST(wc3_camp_boulder_acquire, beyond_reach_after_cast) { camp_boulder_acquire(550, false); }
TEST(wc3_camp_boulder_acquire, far_camp_alert) { camp_boulder_acquire(575, false); }

TEST(wc3_camp_boulder_acquire, a_held_attacker_that_can_reach_the_camp_still_counts) {
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    edict_t *golem = boulder_unit("ngst", PLAYER_NEUTRAL_AGGRESSIVE, 0);
    edict_t *troll = boulder_unit("nftb", PLAYER_NEUTRAL_AGGRESSIVE, 100);
    edict_t *foe = boulder_unit("hrif", 0, 575);
    foe->unit_state->attack1.range = 500;
    T_ASSERT(unit_issueimmediateorder(foe, "holdposition"));
    order_attack(foe, troll);
    T_ASSERT(foe->orders->holding_position);
    T_EQ(S_UnitAttackTarget(foe), troll);
    G_CreepGuardAutoCombat(golem);
    T_ASSERT(G_CreepGuardCombatEnd(golem));
    T_EQ(S_UnitAttackTarget(golem), foe);
}
#endif
