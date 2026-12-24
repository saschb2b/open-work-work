/* #2453. inferno-impact.j checks both order forms on 1.29.2. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

static char const ii_data[] =
    "ID;PWXL;N;E\nB;X8;Y3;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Area1\"\n"
    "C;X5;K\"DataA1\"\nC;X6;K\"DataC1\"\nC;X7;K\"UnitID1\"\nC;X8;K\"Dur1\"\n"
    "C;Y2;X1;K\"AUin\"\nC;X2;K\"AUin\"\nC;X3;K1\nC;X4;K250\nC;X5;K41\nC;X6;K1\nC;X7;K\"hfoo\"\nC;X8;K3\n"
    "C;Y3;X1;K\"ANpi\"\nC;X2;K\"ANpi\"\nC;X3;K1\nC;X4;K180\nC;X5;K7\nE\n";

TEST(wc3_inferno_impact, passive_pulses_on_landing_and_only_pause_is_public) {
    UnitAbilities_t abilities = { .abilList = "ANpi" };
    edict_t *target = NULL, *summon = NULL;
    uint32_t const code = MAKEFOURCC('A','U','i','n');
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n  unit t = null\nendglobals\n"
        "function main takes nothing returns nothing\n"
        "  set t = CreateUnit(Player(1), 'hfoo', 0, 0, 0)\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitAbilityLevel(t, 'Bstu') == 0, \"internal stun exposed\")\n"
        "  call BJassAssert(not UnitRemoveAbility(t, 'Bstu'), \"removed internal stun\")\n"
        "  call BJassAssert(GetUnitAbilityLevel(t, 'BPSE') == 1, \"missing pause\")\n"
        "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) target = ent;
    T_NOT_NULL(target);
    if (!target) return;
    edict_t *caster = alloc_test_unit(MAKEFOURCC('U','d','r','e'), 400, 0);
    caster->s.player = 0;
    target->health.value = target->health.max_value = 500;
    target->targtype = TARG_GROUND;
    slkTestData_t *rows = parse_slk_string(ii_data);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    S_InfernoLand(caster, code, 1, &target->s.origin2);
    FILTER_EDICTS(ent, ent->inuse && ent->summon_ability == code) summon = ent;
    T_NOT_NULL(summon);
    if (summon) {
        summon->data.UnitAbilities = &abilities;
        level.time += 1000;
        G_RunEntities();
        S_RunAbilityUpdates(summon);
        T_FEQ(target->health.value, 459, 0.001f);
        heroabilitystatus_t const *stun = unit_findstatus(target, MAKEFOURCC('B','s','t','u'));
        T_ASSERT(stun && stun->source_ability == code && S_StatusExpirySource(stun)); /* it closes with a zero (#3368) */
        level.time += 10;
        S_RunAbilityUpdates(summon);
        T_FEQ(target->health.value, 452, 0.001f);
        jass_callbyname(level.vm, "verify", false);
        if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
        T_ASSERT(!jass_rterror_pending(level.vm));
        jass_rterror_clear(level.vm);
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
