#ifdef BZ_TESTS
#include "t_utils.h"
#include "t_swarm_contact.h"

static edict_t *swarm_order_caster(void) {
    edict_t *caster = alloc_test_unit(MAKEFOURCC('U','d','r','e'), 0, 0);
    caster->svflags |= SVF_MONSTER;
    caster->health.value = caster->mana.value = 500;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = SWARM_CODE, .level = 1);
    return caster;
}

/* #2478: preset the unit positions after creation so placement cannot change the tie. */
TEST(wc3_carrion_swarm_contact, callbacks_follow_position_across_rows) {
    static char const profile[] = "[AUcs]\nMissilespeed=1100\n";
    vec2_t const aim = { 250, 0 };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer sw_hits = 0\n"
        "endglobals\n"
        "function Sw_Hit takes nothing returns nothing\n"
        "  set sw_hits = sw_hits + 1\n"
        "  if sw_hits == 1 then\n"
        "    call BJassAssert(GetUnitY(GetTriggerUnit()) < 0, \"south first\")\n"
        "  else\n"
        "    call BJassAssert(GetUnitY(GetTriggerUnit()) > 0, \"north second\")\n"
        "  endif\n"
        "endfunction\n"
        "function Sw_Check takes nothing returns nothing\n"
        "  call BJassAssert(sw_hits == 2, \"both callbacks\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local unit a = CreateUnit(Player(1), 'hfoo', 200, 130, 0)\n"
        "  local unit b = CreateUnit(Player(1), 'hfoo', 200, -150, 0)\n"
        "  call TriggerRegisterUnitEvent(t, a, EVENT_UNIT_DAMAGED)\n"
        "  call TriggerRegisterUnitEvent(t, b, EVENT_UNIT_DAMAGED)\n"
        "  call TriggerAddAction(t, function Sw_Hit)\n"
        "endfunction\n"));
    T_ASSERT(G_TestPushAbilityConfig(profile));
    slkTestData_t *rows = parse_slk_string(swarm_contact_slk), *old = G_SetSLKRows("AbilityData", rows);
    uint32_t count = 0;
    FILTER_EDICTS(unit, unit->class_id == MAKEFOURCC('h','f','o','o')) {
        unit->s.origin2.x = 200;
        unit->s.origin2.y = count++ ? -150 : 130;
        unit->collision = unit->s.origin2.y > 0 ? 32 : 48;
        unit->health.value = unit->health.max_value = 2000;
        unit->targtype = TARG_GROUND;
    }
    T_EQ(count, 2u);
    edict_t *caster = swarm_order_caster();
    T_ASSERT(S_CastPointTargetSpell(caster, SWARM_CODE, &aim));
    level.time += FRAMETIME;
    G_RunEntities();
    jass_callbyname(level.vm, "Sw_Check", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    G_TestPopAbilityConfig();
}

/* Eight Footmen at launch each took 50 from the level-one 400 budget. */
TEST(wc3_carrion_swarm_contact, simultaneous_hits_share_the_damage_cap) {
    static char const profile[] = "[AUcs]\nMissilespeed=1100\n";
    vec2_t const aim = { 250, 0 };
    edict_t *targets[8];
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    T_ASSERT(G_TestPushAbilityConfig(profile));
    slkTestData_t *rows = parse_slk_string(swarm_contact_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = swarm_order_caster();
    FOR_LOOP(i, 8)
        targets[i] = swarm_contact_target(MAKEFOURCC('h','f','o','o'), 100, i * 32.0f - 112.0f, 31, TARG_GROUND);
    T_ASSERT(S_CastPointTargetSpell(caster, SWARM_CODE, &aim));
    FOR_LOOP(i, 8) T_FEQ(targets[i]->health.value, 1950, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    G_TestPopAbilityConfig();
}

/* The Archmage takes 70% of its half of the 25 left after five Footmen. */
TEST(wc3_carrion_swarm_contact, hero_resistance_leaves_fraction_for_the_gryphon) {
    static char const profile[] = "[AUcs]\nMissilespeed=1100\n";
    vec2_t const aim = { 250, 0 };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    T_ASSERT(G_TestPushAbilityConfig(profile));
    slkTestData_t *rows = parse_slk_string(swarm_contact_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = swarm_order_caster();
    FOR_LOOP(i, 5) swarm_contact_target(MAKEFOURCC('h','f','o','o'), 100, i * 32.0f - 64, 31, TARG_GROUND);
    edict_t *hero = swarm_contact_target(MAKEFOURCC('H','a','m','g'), 200, 130, 32, TARG_GROUND);
    edict_t *siege = swarm_contact_target(MAKEFOURCC('h','m','t','t'), 200, -150, 48, TARG_MECHANICAL);
    edict_t *air = swarm_contact_target(MAKEFOURCC('h','g','r','y'), 330, -70, 8, TARG_AIR);
    hero->unit_state->defense_type = 5;
    T_ASSERT(S_CastPointTargetSpell(caster, SWARM_CODE, &aim));
    FOR_LOOP(i, 2) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_FEQ(hero->health.value, 1991.25f, 0.001f);
    T_FEQ(siege->health.value, 1987.5f, 0.001f);
    T_FEQ(air->health.value, 1996.25f, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
    G_TestPopAbilityConfig();
}
#endif
