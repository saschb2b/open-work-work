#ifdef BZ_TESTS
#include "t_utils.h"

/* #1916, Lost Temple. The isolated preplaced Berserker takes the completed Barracks
 * when its scan reaches the building edge. No construction notice or attack order. */
TEST(wc3_camp_barracks, guard_acquires_a_finished_building_only_in_reach) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    edict_t *bar = make_combat_unit(MAKEFOURCC('h','b','a','r'), 1500, 592.8f, 0);
    bar->s.player = 0;
    bar->targtype = TARG_STRUCTURE;
    bar->runtime.flags |= UNIT_BALANCE_BUILDING;
    bar->collision = 128;
    gi.LinkEntity(bar);
    edict_t *guard = make_combat_unit(MAKEFOURCC('n','f','t','b'), 450, 0, 0);
    guard->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    guard->camp_tier = 1;
    guard->movetype = MOVETYPE_STEP;
    guard->collision = 32;
    guard->targtype = TARG_GROUND;
    guard->unit_state->attack1.type = ATK_NORMAL;
    guard->unit_state->attack1.range = 500;
    guard->unit_state->attack1.cooldown = 1;
    guard->unit_state->attack1.damageBase = 20;
    guard->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_STRUCTURE;
    guard->runtime.acquisition_range = 200;
    guard->think = monster_think;
    gi.LinkEntity(guard);
    G_CreepGuardInit(guard);
    ai_stand(guard);
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(!guard->goalentity);
    guard->runtime.acquisition_range = 500;
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(guard->goalentity == bar);
    T_EQ(guard->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    reset_entities();
    setup_test_world();
}
#endif
