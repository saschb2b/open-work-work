#ifdef BZ_TESTS
#include "t_utils.h"

/* acquire-fortified.j with a ground Attack order, pair 21. A paused Footman still beats a closer Farm. */
TEST(wc3_attackmove_priority, paused_footman_before_farm_on_the_first_scan) {
    reset_entities();
    setup_test_world();
    edict_t *unit = make_combat_unit(MAKEFOURCC('h','w','a','t'), 500, 0, 0);
    edict_t *farm = make_combat_unit(MAKEFOURCC('h','h','o','u'), 500, 200, -70);
    edict_t *foot = make_combat_unit(MAKEFOURCC('h','f','o','o'), 500, 350, 70);
    unit->s.player = 0;
    unit->targtype = foot->targtype = TARG_GROUND;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .damageBase = 10,
        .cooldown = 1.5f, .targetsAllowed = WC3_TARGET_FLAG_GROUND | WC3_TARGET_FLAG_STRUCTURE);
    farm->s.player = foot->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    farm->targtype = TARG_STRUCTURE;
    farm->s.flags |= EF_BUILDING;
    farm->runtime.flags |= UNIT_BALANCE_BUILDING;
    farm->data.UnitWeapons = NULL;
    G_SetUnitFlag(foot, UNIT_FLAG_PAUSED, true);
    gi.LinkEntity(unit);
    gi.LinkEntity(farm);
    gi.LinkEntity(foot);
    vec2_t const goal = {600, 0};
    T_ASSERT(unit_issueorder(unit, "attack", &goal));
    T_ASSERT(S_AttackMoveWalking(unit));
    T_ASSERT(G_FindNearestEnemy(unit, 250) == farm);
    T_ASSERT(G_FindNearestEnemy(unit, 500) == foot);
    T_ASSERT(unit_issuetargetorder(unit, "attack", farm));
    T_ASSERT(unit->goalentity == farm);
}
#endif
