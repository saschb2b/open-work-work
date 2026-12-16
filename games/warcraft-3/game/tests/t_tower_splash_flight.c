#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

static edict_t *tsf_unit(int player, float x) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    u->s.origin.z = CM_GetHeightAtPoint(x, 0); /* level lane, including the missile launch point */
    u->s.player = player;
    u->health.value = u->health.max_value = 500;
    u->svflags |= SVF_MONSTER;
    u->targtype = TARG_GROUND;
    u->unit_state->defense_type = 7;
    u->unit_state->armor_value = 0;
    u->stand = unit_stand;
    u->die = unit_die;
    unit_stand(u);
    return u;
}

/* The scout's order after the tower has fired. */
typedef enum { TSF_MOVE, TSF_REMOVE, TSF_STOP, TSF_WALK } tsfAction_t;

/* Wintermaul DV's Flare Tower. Move, remove or stop the scout between release and impact. */
static void tsf_shot(bool home, tsfAction_t action, bool save) {
    bool const moving = action == TSF_STOP || action == TSF_WALK;
    UnitProfile_t profile = { .id = MAKEFOURCC('h','0','0','T'), .attack[0] = { .speed = 1800, .homing = home } };
    reset_entities(); setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    edict_t *tower = tsf_unit(0, 0), *scout = tsf_unit(1, moving ? 536 : 540), *shot = NULL;
    edict_t *nearby = tsf_unit(1, moving ? 486 : 552), *distant = tsf_unit(1, 820);
    edict_t *half = tsf_unit(1, 542), *edge = tsf_unit(1, 555), *outer = tsf_unit(1, 532);
    tower->data.UnitProfile = &profile;
    tower->goalentity = scout;
    tower->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_CHAOS, .weapon = WPN_MSPLASH,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND, .damageBase = 100, .range = 640, .cooldown = 1,
        .damagePoint = 0.1f, .projectile.speed = 1800, .areaFull = 5, .areaMedium = 10, .areaSmall = 25,
        .factorMedium = 0.5f, .factorSmall = 0.25f);
    if (moving) {
        G_BeginMovement(scout);
        scout->unitinfo.MoveSpeed = 200;
        scout->movement->nav_state = MOVE_NAV_MOVING;
        scout->movement->heading = DEG2RAD(180);
    }
    attack_ranged(tower);
    tower->wait = 0.01f;
    tower->currentmove->think(tower);
    FILTER_EDICTS(ent, ent->inuse && ent->owner == tower && ent->movetype == MOVETYPE_FLYMISSILE) shot = ent;
    T_NOT_NULL(shot);
    if (!shot) return;
    T_FEQ(nearby->health.value, 500, 0.01f);
    if (save) {
        cstring_t file = Test_TempPath("tower-splash.bin");
        T_ASSERT(WriteGame(file));
        T_ASSERT(ReadGame(file));
        remove(file);
    }
    if (action == TSF_REMOVE) G_FreeEdict(scout);
    if (action == TSF_STOP) G_PauseUnit(scout, true);
    if (action == TSF_MOVE) scout->s.origin.x = scout->s.origin2.x = 820;
    /* Each 100 ms travel step covers 20. The missile reaches 486 between the walker's 496 and 476. */
    FOR_LOOP(i, 10) {
        if (!shot->inuse || shot->movetype != MOVETYPE_FLYMISSILE) break;
        if (action == TSF_WALK) {
            scout->old_origin = scout->s.origin2;
            scout->s.origin.x = scout->s.origin2.x = 536 - 20 * (i + 1);
        }
        if (i) SV_Physics_Toss(shot); /* first step already ran at launch */
        level.time += FRAMETIME;
    }
    if (action != TSF_REMOVE) T_FEQ(scout->health.value, home || action == TSF_WALK ? 400 : 475, 0.01f);
    T_FEQ(nearby->health.value, home ? 500 : 400, 0.01f);
    T_FEQ(distant->health.value, home ? 400 : 500, 0.01f);
    /* 1.29.2 hit at 549 when aimed at 540. The scout at 542 took half, the one at 555 full damage. */
    T_FEQ(half->health.value, home || moving ? 500 : 450, 0.01f);
    T_FEQ(edge->health.value, home || moving ? 500 : 400, 0.01f);
    T_FEQ(outer->health.value, home || moving ? 500 : 475, 0.01f);
}

TEST(wc3_tower_splash, keeps_the_aim_point_across_a_save) { tsf_shot(false, TSF_MOVE, true); }
TEST(wc3_tower_splash, fires_past_a_removed_target) { tsf_shot(false, TSF_REMOVE, false); }
TEST(wc3_tower_splash, leads_a_walker_that_stops_after_launch) { tsf_shot(false, TSF_STOP, false); }
TEST(wc3_tower_splash, hits_a_walker_between_steps) { tsf_shot(false, TSF_WALK, false); }
TEST(wc3_tower_splash, homing_follows_the_target) { tsf_shot(true, TSF_MOVE, false); }
#endif
