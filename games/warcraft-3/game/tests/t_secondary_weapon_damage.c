#ifdef BZ_TESTS

#include "t_utils.h"
#include "skills/s_skills.h"

#define SWD_LIFE 1000.0f // enough for every hit in the fixture
#define SWD_MEDIUM 1u    // attack table defense column
#define SWD_LARGE 2u     // attack table defense column
#define SWD_FORTIFIED 3u // attack table defense column
#define SWD_HERO 5u      // attack table defense column

static char const swd_abilities[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"Area1\"\n"
    "C;Y2;X1;K\"AEah\"\nC;Y2;X2;K\"AEah\"\nC;Y2;X3;K1\nC;Y2;X4;K0.1\nC;Y2;X7;K900\n"
    "C;Y3;X1;K\"AUts\"\nC;Y3;X2;K\"AUts\"\nC;Y3;X3;K1\nC;Y3;X4;K0.15\n"
    "C;Y4;X1;K\"Assk\"\nC;Y4;X2;K\"Assk\"\nC;Y4;X3;K1\nC;Y4;X4;K100\nC;Y4;X5;K3\nC;Y4;X6;K12\n"
    "C;Y5;X1;K\"AOcr\"\nC;Y5;X2;K\"AOcr\"\nC;Y5;X3;K1\nC;Y5;X4;K100\nC;Y5;X5;K2\n"
    "C;Y6;X1;K\"ANca\"\nC;Y6;X2;K\"ANca\"\nC;Y6;X3;K1\nC;Y6;X4;K0.3\nC;Y6;X7;K200\n"
    "C;Y7;X1;K\"AOwk\"\nC;Y7;X2;K\"AOwk\"\nC;Y7;X3;K1\nC;Y7;X6;K40\n"
    "C;Y8;X1;K\"Aroa\"\nC;Y8;X2;K\"Aroa\"\nC;Y8;X3;K1\nC;Y8;X4;K0.25\nE\n";

static void swd_world(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
}

static void swd_init_unit(edict_t *unit, uint32_t player, uint32_t defense, float armor) {
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = SWD_LIFE;
    unit->unit_state->defense_type = defense;
    unit->unit_state->armor_value = armor;
}

static void swd_weapon(edict_t *unit, attackType_t type) {
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = type, .weapon = WPN_NORMAL, .range = 90.0f,
                                    .targetsAllowed = G_TargetFlagForType(TARG_GROUND));
    unit->unit_state->attack2 = MAKE(unitAttack_t, .type = ATK_NONE);
}

static void swd_backstab(edict_t *unit) {
    uint32_t const walk = MAKEFOURCC('A','O','w','k');
    T_NOT_NULL(unit_applystatus(unit, &MAKE(status_application_t, .buff = "BOwk", .source_ability = walk,
                                          .data = walk, .level = 1, .duration = 10.0f)));
}

TEST(wc3_secondary_weapon_damage, thorns_and_carapace_use_the_percent_adjusted_roll) {
    uint32_t const ability[] = { MAKEFOURCC('A','E','a','h'), MAKEFOURCC('A','U','t','s') };
    uint32_t const type[] = { MAKEFOURCC('E','k','e','e'), MAKEFOURCC('U','c','r','l') };
    float const fraction[] = { 0.1f, 0.15f };
    slkTestData_t *rows = parse_slk_string(swd_abilities), *old = G_SetSLKRows("AbilityData", rows);
    FOR_LOOP(i, 2) {
        swd_world();
        edict_t *attacker = alloc_test_unit(MAKEFOURCC('O','b','l','a'), 0, 0);
        edict_t *target = alloc_test_unit(type[i], 75, 0);
        swd_init_unit(attacker, 0, SWD_HERO, 10.0f);
        swd_init_unit(target, 1, SWD_MEDIUM, 10.0f);
        swd_weapon(attacker, ATK_NORMAL);
        target->unit_state->ranks[0] = MAKE(heroability_t, .code = ability[i], .level = 1);
        target->unit_state->ranks[1] = MAKE(heroability_t, .code = MAKEFOURCC('A','s','s','k'), .level = 1);
        attacker->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','O','c','r'), .level = 1);
        swd_backstab(attacker);
        S_ResolveAttackHit(attacker, target, 99.0f);
        T_ASSERT(target->health.value < SWD_LIFE);
        T_FEQ(SWD_LIFE - attacker->health.value, 99.0f * fraction[i] * 0.7f, 0.001f);

        attacker->health.value = target->health.value = SWD_LIFE;
        attacker->unit_state->defense_type = SWD_MEDIUM;
        attacker->unit_state->ranks[0] = (heroability_t){0};
        T_NOT_NULL(unit_applystatus(attacker, &MAKE(status_application_t, .buff = "Broa", .level = 1, .duration = 10.0f)));
        S_ResolveAttackHit(attacker, target, 100.0f);
        T_FEQ(SWD_LIFE - attacker->health.value, 125.0f * fraction[i], 0.001f);

        attacker->health.value = target->health.value = SWD_LIFE;
        T_NOT_NULL(unit_applystatus(attacker, &MAKE(status_application_t, .buff = "BImm", .level = 1,
                                                  .duration = 10.0f, .state_mask = WC3_STATUS_STATE_MAGIC_IMMUNE)));
        S_ResolveAttackHit(attacker, target, 100.0f);
        T_ASSERT(target->health.value < SWD_LIFE);
        T_FEQ(attacker->health.value, SWD_LIFE, 0.001f);
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_secondary_weapon_damage, cleave_keeps_the_critical_bonus_without_primary_hardened_skin) {
    uint32_t const foot = MAKEFOURCC('h','f','o','o');
    swd_world();
    slkTestData_t *rows = parse_slk_string(swd_abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *pit = alloc_test_unit(MAKEFOURCC('N','p','l','h'), 0, 0);
    edict_t *primary = alloc_test_unit(foot, 75, 0);
    edict_t *large = alloc_test_unit(foot, 160, -80);
    edict_t *fort = alloc_test_unit(MAKEFOURCC('h','m','t','t'), 160, 80);
    swd_init_unit(pit, 0, SWD_HERO, 0);
    swd_init_unit(primary, 1, SWD_MEDIUM, 10);
    swd_init_unit(large, 1, SWD_LARGE, 10);
    swd_init_unit(fort, 1, SWD_FORTIFIED, 10);
    swd_weapon(pit, ATK_HERO);
    pit->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','N','c','a'), .level = 1);
    swd_backstab(pit);
    S_ResolveAttackHit(pit, primary, 99.0f);
    T_ASSERT(primary->health.value < SWD_LIFE);
    T_FEQ(SWD_LIFE - large->health.value, 41.7f, 0.001f);
    T_FEQ(SWD_LIFE - fort->health.value, 20.85f, 0.001f);

    primary->health.value = large->health.value = fort->health.value = SWD_LIFE;
    pit->unit_state->ranks[1] = MAKE(heroability_t, .code = MAKEFOURCC('A','O','c','r'), .level = 1);
    primary->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','s','s','k'), .level = 1);
    S_ResolveAttackHit(pit, primary, 99.0f);
    T_ASSERT(primary->health.value < SWD_LIFE);
    T_FEQ(SWD_LIFE - large->health.value, 59.4f, 0.001f);
    T_FEQ(SWD_LIFE - fort->health.value, 29.7f, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_secondary_weapon_damage, reflected_spell_damage_names_the_defender_as_source) {
    edict_t *attacker = NULL, *defender = NULL;
    swd_world();
    slkTestData_t *rows = parse_slk_string(swd_abilities), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit swd_target = null\n boolean swd_return = false\n boolean swd_remove = false\n"
        "  integer swd_count = 0\n"
        "endglobals\n"
        "function swd_damage takes nothing returns nothing\n"
        "  set swd_return = GetEventDamageSource() == swd_target and GetEventDamage() > 10.39 and GetEventDamage() < 10.40\n"
        "  set swd_count = swd_count + 1\n"
        "  if swd_remove then\n"
        "    call RemoveUnit(swd_target)\n"
        "  endif\n"
        "endfunction\n"
        "function swd_verify takes nothing returns nothing\n"
        "  call BJassAssert(swd_return, \"Spiked Carapace returned 10.395 from the defender\")\n"
        "endfunction\n"
        "function swd_remove_on_next_return takes nothing returns nothing\n"
        "  set swd_remove = true\n"
        "  set swd_count = 0\n"
        "endfunction\n"
        "function swd_verify_removal takes nothing returns nothing\n"
        "  call BJassAssert(swd_count == 1, \"one return before removal\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 256.0, 256.0, 0.0)\n"
        "  set swd_target = CreateUnit(Player(1), 'hfoo', 320.0, 256.0, 0.0)\n"
        "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DAMAGED)\n"
        "  call TriggerAddAction(t, function swd_damage)\n"
        "endfunction\n"));
    FILTER_EDICTS(unit, unit->inuse && unit->class_id == MAKEFOURCC('h','f','o','o')) {
        if (unit->s.player == 0) attacker = unit;
        if (unit->s.player == 1) defender = unit;
    }
    T_NOT_NULL(attacker);
    T_NOT_NULL(defender);
    if (attacker && defender) {
        swd_init_unit(attacker, 0, SWD_HERO, 10);
        swd_init_unit(defender, 1, SWD_LARGE, 0);
        swd_weapon(attacker, ATK_HERO);
        defender->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','U','t','s'), .level = 1);
        S_ResolveAttackHit(attacker, defender, 99.0f);
        T_FEQ(SWD_LIFE - defender->health.value, 99.0f, 0.001f);
        jass_callbyname(level.vm, "swd_verify", true);
        jass_runevents(level.vm);
        T_ASSERT(!jass_rterror_pending(level.vm));

        T_ASSERT(G_ActorAddSkill(defender, MAKEFOURCC('A','E','a','h')));
        level.time += AURA_UPDATE_MS;
        T_FEQ(S_ThornsDamageReturn(defender, attacker, 99.0f), 9.9f, 0.001f);
        jass_callbyname(level.vm, "swd_remove_on_next_return", true);
        jass_runevents(level.vm);
        S_ResolveAttackHit(attacker, defender, 99.0f);
        T_ASSERT(G_IsDeferredFree(defender));
        jass_callbyname(level.vm, "swd_verify_removal", true);
        jass_runevents(level.vm);
        T_ASSERT(!jass_rterror_pending(level.vm));
        G_RunDeferredFrees();
        T_ASSERT(!defender->inuse);
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
