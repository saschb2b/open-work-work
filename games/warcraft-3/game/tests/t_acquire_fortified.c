#ifdef BZ_TESTS
#include "t_utils.h"

#define ACQ_FORTIFIED 3u // UnitBalance.defType index for fort

static edict_t *acq_fort_unit(uint32_t type, float x, bool armed) {
    edict_t *unit = make_combat_unit(type, 500, x, 0);
    unit->s.player = x ? PLAYER_NEUTRAL_AGGRESSIVE : 0;
    unit->targtype = TARG_GROUND;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .damageBase = 10,
        .cooldown = 1.5f, .targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE);
    if (!armed) unit->data.UnitWeapons = NULL;
    unit->runtime.acquisition_range = 500; /* an idle creep is left alone from farther than it would come itself */
    gi.LinkEntity(unit);
    return unit;
}

/* acquire-fortified.j, rows 0, 3 and 4. Changing just udty from fort to large also changes the first pick. */
TEST(wc3_acquire_fortified, idle_unit_prefers_footman_but_can_still_take_siege_engine) {
    reset_entities();
    setup_test_world();
    edict_t *scanner = acq_fort_unit(MAKEFOURCC('h','w','a','t'), 0, true);
    edict_t *tank = acq_fort_unit(MAKEFOURCC('h','m','t','t'), 200, false);
    edict_t *foot = acq_fort_unit(MAKEFOURCC('h','f','o','o'), 350, false);
    tank->unit_state->defense_type = ACQ_FORTIFIED;
    T_ASSERT(G_FindNearestEnemy(scanner, 500) == foot);
    T_ASSERT(G_FindNearestEnemy(scanner, 250) == tank);
    T_ASSERT(S_AttackCanTarget(scanner, tank));
    tank->unit_state->defense_type = 2; // large
    T_ASSERT(G_FindNearestEnemy(scanner, 500) == tank);
    tank->data.UnitWeapons = scanner->data.UnitWeapons;
    foot->data.UnitWeapons = scanner->data.UnitWeapons;
    tank->unit_state->defense_type = ACQ_FORTIFIED;
    T_ASSERT(G_FindNearestEnemy(scanner, 500) == foot);
    G_SetUnitFlag(foot, UNIT_FLAG_PAUSED, true);
    T_ASSERT(G_FindNearestEnemy(scanner, 500) == tank);
}
#endif
