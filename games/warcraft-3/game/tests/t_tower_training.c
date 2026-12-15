#ifdef BZ_TESTS
#include "t_utils.h"
#include "t_training_io.h"

/* An armed building selling through a one-second training order. In 1.29.2 it keeps
 * shooting, and a fresh Attack order during that second leaves the sale on schedule. */
static void tower_train(bool retarget, bool stop) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    UnitProfile_t const profile = { .trains = "hfoo" };
    UnitWeapons_t const weapons = { .attacksEnabled = 1 };
    edict_t *tower = SP_SpawnAtLocationNoBirth(FS_SLKKey("hbar"), 0, &MAKE(vec2_t, 0, 0));
    T_ASSERT(G_UnitIsStructure(tower));
    tower->data.UnitProfile = &profile;
    tower->data.UnitWeapons = &weapons;
    tower->runtime.acquisition_range = 900;
    tower->unit_state->attack1 = (unitAttack_t){
        .type = ATK_NORMAL, .weapon = WPN_MISSILE, .damageBase = 10, .range = 800,
        .cooldown = 0.2f, .damagePoint = 0.1f, .targetsAllowed = WC3_TARGET_FLAG_GROUND,
        .projectile = { .speed = 2500 },
    };
    edict_t *foe = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, 16000, 300, 0);
    foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    foe->targtype = TARG_GROUND;
    G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
    gi.LinkEntity(foe);
    G_GetPlayerByNumber(0)->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 50;
    if (retarget) order_attack(tower, foe);
    struct game_import saved = training_mute_hud();
    T_ASSERT(SP_TrainUnit(tower, FS_SLKKey("hfoo")));
    edict_t *trainee = tower->build;
    T_NOT_NULL(trainee);
    if (!trainee) {
        gi = saved;
        reset_entities();
        return;
    }
    UnitBalance_t row = *trainee->data.UnitBalance;
    row.buildTime = 1;
    trainee->data.UnitBalance = &row;
    /* The production clock shares the tower's pause even when Attack owns the current move. */
    G_SetUnitFlag(tower, UNIT_FLAG_PAUSED, true);
    level.time += FRAMETIME;
    level.framenum++;
    G_RunTimers();
    G_RunEntities();
    T_FEQ(trainee->health.value, 0, 0.001f);
    G_SetUnitFlag(tower, UNIT_FLAG_PAUSED, false);
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        level.framenum++;
        if (retarget && i == 2) T_ASSERT(unit_issuetargetorder(tower, "attack", foe));
        if (stop && i == 5) order_stop(tower);
        T_ASSERT(tower->build == trainee);
        G_RunTimers();
        G_RunEntities();
    }
    T_NULL(tower->build);
    gi = saved;
    T_ASSERT(!G_UnitHasFlag(trainee, UNIT_FLAG_TRAINING));
    T_ASSERT(!(trainee->s.renderfx & RF_HIDDEN));
    if (!stop) {
        T_ASSERT(foe->health.value < 16000);
        T_ASSERT(tower->goalentity == foe);
    }
    reset_entities();
}

TEST(wc3_tower_training, training_does_not_prevent_target_acquisition) { tower_train(false, false); }
TEST(wc3_tower_training, attack_order_does_not_stall_training) { tower_train(true, false); }
TEST(wc3_tower_training, returning_to_stand_keeps_the_queue) { tower_train(true, true); }
#endif
