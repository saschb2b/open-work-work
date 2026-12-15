#ifdef BZ_TESTS
#include "t_utils.h"

/* #1822: the death trigger and the following poll see the same Footman, with different visibility. */
TEST(wc3_spell, transmute_hides_after_death_trigger) {
    static char const data[] =
        "ID;PWXL;N;EBB;Y2;X4\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\n"
        "C;Y2;X1;K\"ANtm\"\nC;Y2;X2;K\"ANtm\"\nC;Y2;X3;K\"ground,enemy,nonhero\"\nC;Y2;X4;K650\nE\n";
    static UnitBalance_t const bal = { .level = 2, .maxHealth = 500 };
    uint32_t const code = MAKEFOURCC('A','N','t','m');
    reset_entities();
    setup_test_world();
    level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit tm_dead = null\n"
        "endglobals\n"
        "function TM_Death takes nothing returns nothing\n"
        "  set tm_dead = GetTriggerUnit()\n"
        "  call BJassAssert(not IsUnitHidden(tm_dead), \"visible during death\")\n"
        "  call BJassAssert(GetUnitTypeId(GetKillingUnit()) == 'Nalc', \"killer\")\n"
        "endfunction\n"
        "function TM_Check takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitTypeId(tm_dead) == 'hfoo', \"retained Footman\")\n"
        "  call BJassAssert(GetOwningPlayer(tm_dead) == Player(1), \"original owner\")\n"
        "  call BJassAssert(IsUnitHidden(tm_dead), \"hidden after death\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(1), EVENT_PLAYER_UNIT_DEATH, null)\n"
        "  call TriggerAddAction(t, function TM_Death)\n"
        "endfunction\n"));
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = alloc_test_unit(MAKEFOURCC('N','a','l','c'), 0, 0);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 250, 0);
    caster->s.player = 0;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    caster->svflags |= SVF_MONSTER;
    caster->health.value = caster->mana.value = 500;
    unit->s.player = 1;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->data.UnitBalance = (UnitBalance_t *)&bal;
    unit->health.value = unit->health.max_value = 500;
    unit->die = unit_die;
    T_ASSERT(S_CastUnitTargetSpell(caster, code, unit));
    G_RunEvents();
    T_ASSERT(M_IsDead(unit));
    jass_callbyname(level.vm, "TM_Check", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(unit->s.renderfx & RF_HIDDEN);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
