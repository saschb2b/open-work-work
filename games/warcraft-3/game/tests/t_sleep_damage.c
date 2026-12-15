#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

/* #2198: sleep-spell.j reads BUsl and SLEEPING in the same callback as the damaging hit. */
TEST(wc3_sleep_damage, a_hit_leaves_sleep_visible_until_the_next_update) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "endfunction\n"
        "function awake takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(1), null)\n"
        "  call BJassAssert(FirstOfGroup(g) != null, \"target\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(FirstOfGroup(g), 'BUsl') == 0, \"expired Sleep\")\n"
        "endfunction\n"));
    edict_t *src = alloc_test_unit(FS_SLKKey("Udre"), 0, 0);
    edict_t *u = alloc_test_unit(FS_SLKKey("hfoo"), 300, 0);
    u->s.player = 1;
    u->svflags |= SVF_MONSTER;
    u->health.value = u->health.max_value = 420;
    gi.LinkEntity(u);
    T_NOT_NULL(S_SpellApplyTimedStatus(u, "BUsl", 1, 15));
    T_ASSERT(unit_hasstatusstate(u, WC3_STATUS_STATE_SLEEPING));
    T_Damage(u, src, 10);
    T_FEQ(u->health.value, 410, .001f);
    T_EQ(G_UnitStatusLevel(u, FS_SLKKey("BUsl")), 1u);
    T_ASSERT(unit_hasstatusstate(u, WC3_STATUS_STATE_SLEEPING));
    level.time += FRAMETIME;
    level.framenum++;
    /* A timer can observe the expiry before G_RunEntities sweeps the slot. */
    jass_callbyname(level.vm, "awake", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_RunEntities();
    T_EQ(G_UnitStatusLevel(u, FS_SLKKey("BUsl")), 0u);
    T_ASSERT(!unit_hasstatusstate(u, WC3_STATUS_STATE_SLEEPING));
    reset_entities();
}
#endif
