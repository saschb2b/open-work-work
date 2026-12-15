#ifdef BZ_TESTS
#include "t_utils.h"

#include "t_swarm_contact.h"

TEST(wc3_carrion_swarm_contact, first_hit_is_at_cast_then_wave_reaches_lateral_and_farther_targets) {
    static char const profile[] = "[AUcs]\nMissilespeed=1100\n";
    slkTestData_t *rows, *old;
    vec2_t const aim = { 250.0f, 0.0f };

    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    T_ASSERT(G_TestPushAbilityConfig(profile));
    rows = parse_slk_string(swarm_contact_slk);
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = alloc_test_unit(MAKEFOURCC('U', 'd', 'r', 'e'), 0.0f, 0.0f);
    edict_t *foot = swarm_contact_target(MAKEFOURCC('h', 'f', 'o', 'o'), 200.0f, 0.0f, 31.0f, TARG_GROUND);
    edict_t *hero = swarm_contact_target(MAKEFOURCC('H', 'a', 'm', 'g'), 200.0f, 130.0f, 32.0f, TARG_GROUND);
    edict_t *siege = swarm_contact_target(MAKEFOURCC('h', 'm', 't', 't'), 200.0f, -150.0f, 48.0f, TARG_MECHANICAL);
    edict_t *gryphon = swarm_contact_target(MAKEFOURCC('h', 'g', 'r', 'y'), 330.0f, -70.0f, 8.0f, TARG_AIR);
    hero->unit_state->defense_type = 5; /* Hero */
    caster->svflags |= SVF_MONSTER;
    caster->health.value = caster->health.max_value = 500;
    caster->mana.value = caster->mana.max_value = 500;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = SWARM_CODE, .level = 1);

    T_ASSERT(S_CastPointTargetSpell(caster, SWARM_CODE, &aim));
    T_FEQ(foot->health.value, 1925.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(foot, SWARM_BUFF), 1u);
    T_EQ(G_UnitStatusLevel(caster, SWARM_BUFF), 0u);
    T_FEQ(hero->health.value, 2000.0f, 0.001f);
    T_FEQ(siege->health.value, 2000.0f, 0.001f);

    level.time += FRAMETIME;
    G_RunEntities();
    T_FEQ(hero->health.value, 1947.5f, 0.001f);
    T_FEQ(siege->health.value, 1925.0f, 0.001f);
    T_FEQ(gryphon->health.value, 2000.0f, 0.001f);

    level.time += FRAMETIME;
    G_RunEntities();
    T_FEQ(gryphon->health.value, 1925.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(gryphon, SWARM_BUFF), 1u);
    T_FEQ(foot->health.value, 1925.0f, 0.001f);

    level.time += FRAMETIME;
    G_RunEntities();
    T_EQ(G_UnitStatusLevel(foot, SWARM_BUFF), 1u);
    level.time = 1330;
    T_EQ(G_UnitStatusLevel(foot, SWARM_BUFF), 0u);
    T_EQ(G_UnitStatusLevel(gryphon, SWARM_BUFF), 1u);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
    G_TestPopAbilityConfig();
}
#endif
