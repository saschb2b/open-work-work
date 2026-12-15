#ifdef BZ_TESTS
#include "t_utils.h"

/* In 1.29.2 a tower killing each target with one shot starts the next attack on the
 * same 0.2 s cadence. Waiting for the idle scan cut that to one shot per 0.5 s. */
TEST(wc3_tower_retarget, each_new_victim_keeps_the_weapon_cooldown) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    edict_t *tower = make_combat_unit(FS_SLKKey("hbar"), 500, 0, 0);
    T_ASSERT(G_UnitIsStructure(tower));
    tower->think = monster_think;
    tower->runtime.acquisition_range = 900;
    tower->unit_state->attack1 = (unitAttack_t){
        .type = ATK_NORMAL, .weapon = WPN_MISSILE, .damageBase = 100, .range = 800,
        .cooldown = 0.2f, .targetsAllowed = WC3_TARGET_FLAG_GROUND, .projectile = { .speed = 2500 },
    };
    gi.LinkEntity(tower);
    edict_t *wave[20];
    FOR_LOOP(i, 20) {
        edict_t *foe = make_combat_unit(BZ_WC3_UNIT_FOOTMAN, 10, 150, 0);
        foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
        foe->targtype = TARG_GROUND;
        G_SetUnitFlag(foe, UNIT_FLAG_PAUSED, true);
        gi.LinkEntity(foe);
        wave[i] = foe;
    }
    int last = 0, killed = 0;
    FOR_LOOP(frame, 5000 / FRAMETIME) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        G_RunEntities();
        int dead = 0;
        FOR_LOOP(i, 20) if (wave[i]->health.value <= 0) dead++;
        if (dead == killed) continue;
        T_EQ(dead, killed + 1);
        if (killed) T_EQ(level.time - last, 200);
        last = level.time;
        killed = dead;
    }
    T_EQ(killed, 20);
    reset_entities();
}
#endif
