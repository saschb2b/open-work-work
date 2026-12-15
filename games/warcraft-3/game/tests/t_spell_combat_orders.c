#ifdef BZ_TESTS
#include "t_ai_cast_boulder.h"
#include "t_utils.h"

static void sco_setup(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[2].playerType = kPlayerTypeNone;
}

static void sco_frame(void) {
    level.time += FRAMETIME;
    level.framenum++;
    G_RunEntities();
    CM_ProcessPathJobs(65536);
}

/* #2285: possession-order.j separates the bolt's damage from a later acquired swing. */
TEST(wc3_spell_combat_orders, storm_bolt_is_followed_by_an_unordered_attack) {
    static char const data[] =
        "ID;PWXL;N;E\nB;X8;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Rng1\"\nC;X5;K\"targs1\"\n"
        "C;X6;K\"DataA1\"\nC;X7;K\"Dur1\"\nC;X8;K\"BuffID1\"\n"
        "C;X1;Y2;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K600\nC;X5;K\"air,ground,enemy,neutral,organic\"\n"
        "C;X6;K100\nC;X7;K5\nC;X8;K\"BPSE\"\nE\n";
    sco_setup();
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[AHtb]\nOrder=thunderbolt\n"));
    edict_t *king = boulder_unit("Hmkg", 0, 0), *foe = boulder_unit("hfoo", 2, 200);
    UnitData_t casts = *king->data.UnitData;
    casts.castPoint = 0.4f;
    casts.castBackSwing = 0.5f;
    king->data.UnitData = &casts;
    king->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey("AHtb"), .level = 1);
    king->mana.value = king->mana.max_value = 400;
    foe->s.angle = M_PI;
    T_ASSERT(unit_issuetargetorder(king, "thunderbolt", foe));
    T_EQ(G_GetCurrentOrderId(king), G_OrderId("thunderbolt"));
    bool bolt = false, swung = false;
    uint32_t from = level.events.write;
    FOR_LOOP(i, 5000 / FRAMETIME) {
        sco_frame();
        if (foe->health.value == 320) bolt = true;
        if (S_UnitAttackTarget(king) != foe) continue;
        T_EQ(G_ScriptCurrentOrderId(king), 0u);
        if (foe->health.value < 320) swung = true;
    }
    T_ASSERT(bolt);
    T_ASSERT(swung);
    for (uint32_t i = from; i < level.events.write; i++) {
        if (G_QueuedEvent(i)->edict != king) continue;
        T_ASSERT(G_QueuedEvent(i)->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER);
        T_ASSERT(G_QueuedEvent(i)->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER);
    }
    reset_entities();
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* #2198: the hit wakes both Footmen. Only one has to return to its starting point. */
static void sco_wake(float distance, bool removed, bool returns) {
    sco_setup();
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    game.clients[1].ps.number = 1;
    game.clients[1].jass.controller = 1;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    edict_t *src = boulder_unit("Udre", 0, 0), *u = boulder_unit("hfoo", 1, 300);
    G_CreepGuardInit(u);
    G_BotUnitReady(u);
    if (removed) G_BotRemoveGuardPosition(u);
    G_RunEventsNow();
    u->s.origin2.x -= distance;
    u->s.angle = M_PI;
    gi.LinkEntity(u);
    T_NOT_NULL(S_SpellApplyTimedTargetStatus(u, FS_SLKKey("AUsl"), 1, "BUsl", 15));
    uint32_t from = level.events.write;
    T_Damage(u, src, 10);
    T_ASSERT(unit_hasstatusstate(u, WC3_STATUS_STATE_SLEEPING));
    sco_frame();
    T_ASSERT(!unit_hasstatusstate(u, WC3_STATUS_STATE_SLEEPING));
    T_EQ(G_ScriptCurrentOrderId(u), returns ? G_OrderId("attack") : 0u);
    unsigned points = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        if (G_QueuedEvent(i)->edict != u || G_QueuedEvent(i)->value != (int32_t)G_OrderId("attack")) continue;
        T_ASSERT(G_QueuedEvent(i)->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER);
        if (G_QueuedEvent(i)->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER) continue;
        T_FEQ(G_QueuedEvent(i)->point.x, 300, .01f);
        T_FEQ(G_QueuedEvent(i)->point.y, 0, .01f);
        points++;
    }
    T_EQ(points, returns ? 1u : 0u);
    FOR_LOOP(i, 5000 / FRAMETIME) sco_frame();
    T_ASSERT(src->health.value < 420);
    G_BotStop(1);
    game.clients[1].jass.controller = 0;
    reset_entities();
}

TEST(wc3_spell_combat_orders, waking_footman_returns_to_its_start_and_fights) { sco_wake(113, false, true); }
TEST(wc3_spell_combat_orders, waking_near_the_start_fights_without_an_order) { sco_wake(81, false, false); }
TEST(wc3_spell_combat_orders, waking_just_over_the_boundary_issues_attack) { sco_wake(82, false, true); }
TEST(wc3_spell_combat_orders, removed_guard_fights_in_place) { sco_wake(85, true, false); }
#endif
