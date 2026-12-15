#ifdef BZ_TESTS
/* Retail 1.29.2 left the paused enemy at full life beside an idle Peon, even at 80. A Footman with
 * mechanical,peon on its type row behaves as a worker too. Targeted Attack and attack-move still hit. */
#include "t_utils.h"

/* An armed custom worker beside a paused enemy. No build list or harvesting ability is needed. */
static edict_t *wa_pair(edict_t **foe, float gap) {
    static UnitBalance_t const worker = { .type = "mechanical,Peon", .speed = 250 };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    edict_t *unit = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, 420, 0, 0);
    unit->data.UnitBalance = &worker;
    unit->unitinfo.MoveSpeed = worker.speed;
    unit->movetype = MOVETYPE_STEP;
    unit->think = monster_think;
    unit->runtime.acquisition_range = 500;
    unit->unit_state->attack1 = (unitAttack_t){
        .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 10, .range = 90,
        .cooldown = 1, .damagePoint = 0.3f, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
    };
    *foe = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, 420, gap, 0);
    (*foe)->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    unit->targtype = (*foe)->targtype = TARG_GROUND;
    G_SetUnitFlag(*foe, UNIT_FLAG_PAUSED, true);
    gi.LinkEntity(unit);
    gi.LinkEntity(*foe);
    return unit;
}

/* Let multiple acquisition scans and a swing pass. */
static void wa_run(void) {
    FOR_LOOP(i, 2000 / FRAMETIME) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

TEST(wc3_worker_acquire, idle_worker_does_not_chase_but_attacks_on_order) {
    edict_t *foe, *unit = wa_pair(&foe, 250);
    wa_run();
    T_ASSERT(unit->currentmove->think == ai_stand);
    T_FEQ(unit->s.origin2.x, 0, 0.01f);
    T_FEQ(foe->health.value, 420, 0.01f);
    T_ASSERT(unit_issuetargetorder(unit, "attack", foe));
    wa_run();
    T_ASSERT(foe->health.value < 420);
}

TEST(wc3_worker_acquire, hold_and_patrol_stay_passive_but_attack_move_hits) {
    edict_t *foe, *unit = wa_pair(&foe, 80);
    vec2_t const dest = { 450, 0 };
    T_ASSERT(unit_issueimmediateorder(unit, "holdposition"));
    wa_run();
    T_FEQ(foe->health.value, 420, 0.01f);
    T_ASSERT(unit_issueorder(unit, "patrol", &dest));
    wa_run();
    T_ASSERT(unit->currentmove->proc == CAbilityPatrol);
    T_FEQ(foe->health.value, 420, 0.01f);
    T_ASSERT(unit_issueorder(unit, "attack", &MAKE(vec2_t, 0, 0)));
    wa_run();
    T_ASSERT(foe->health.value < 420);
}
#endif
