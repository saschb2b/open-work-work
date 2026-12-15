#ifdef BZ_TESTS
#include "t_utils.h"

/* #2044, two independent positive auras and both columns of Endurance. */
static char const abf_rows[] =
    "ID;PWXL;N;EBB;Y3;X8\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Area1\"\n"
    "C;X5;K\"DataA1\"\nC;X6;K\"BuffID1\"\nC;X7;K\"targs1\"\nC;X8;K\"DataB1\"\n"
    "C;Y2;X1;K\"AHad\"\nC;X2;K\"AHad\"\nC;X3;K1\nC;X4;K900\nC;X5;K1.5\nC;X6;K\"BHad\"\n"
    "C;X7;K\"ground,friend,self\"\n"
    "C;Y3;X1;K\"AOae\"\nC;X2;K\"AOae\"\nC;X3;K1\nC;X4;K900\nC;X5;K0.17\nC;X6;K\"BOae\"\n"
    "C;X7;K\"ground,friend,self\"\nC;X8;K0.23\nE\n";

static void abf_call(cstring_t name) {
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_aura_buff_filters, script_removal_clears_the_buff_and_both_bonuses_until_refresh) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    slkTestData_t *rows = parse_slk_string(abf_rows), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit u\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set u = CreateUnit(Player(0), 'hfoo', 200.0, 0.0, 0.0)\n"
        "endfunction\n"
        "function count takes nothing returns nothing\n"
        "  call BJassAssert(UnitCountBuffsEx(u,true,false,false,false,false,true,false) == 2, \"both\")\n"
        "  call BJassAssert(not UnitHasBuffsEx(u,true,false,true,false,false,true,false), \"magic\")\n"
        "endfunction\n"
        "function clear takes nothing returns nothing\n"
        "  call UnitRemoveBuffsEx(u,true,false,false,false,false,true,false)\n"
        "  call BJassAssert(not UnitHasBuffsEx(u,true,false,false,false,false,true,false), \"empty\")\n"
        "endfunction\n"
        "function direct takes nothing returns nothing\n"
        "  call UnitRemoveBuffs(u,true,false)\n"
        "endfunction\n"));
    edict_t *src = alloc_test_unit(FS_SLKKey("Otch"), 0, 0), *u = NULL;
    FILTER_EDICTS(e, e->inuse && e->class_id == FS_SLKKey("hfoo")) u = e;
    T_NOT_NULL(u);
    if (u) {
        src->targtype = u->targtype = TARG_GROUND;
        src->svflags |= SVF_MONSTER;
        src->unit_state->ranks[0] = MAKE(heroability_t, .code = FS_SLKKey("AOae"), .level = 1);
        src->unit_state->ranks[1] = MAKE(heroability_t, .code = FS_SLKKey("AHad"), .level = 1);
        S_AuraProviderOwnershipChanged(src);
        level.time = 1600;
        level.framenum++;
        S_UpdateHeroAuraEffects(u);
        T_FEQ(S_EnduranceMoveBonus(u), .17f, .001f);
        T_EQ(S_DispelUnitMagic(u), 0);
        abf_call("count");
        abf_call("clear");
        S_UpdateHeroAuraEffects(u);
        T_EQ(S_EnduranceAuraBuff(u), 0u);
        T_FEQ(S_EnduranceMoveBonus(u), 0, .001f);
        T_FEQ(S_EnduranceAttackBonus(u), 0, .001f);
        level.time = 3100;
        level.framenum++;
        S_UpdateHeroAuraEffects(u);
        level.time = 3600;
        level.framenum++;
        S_UpdateHeroAuraEffects(u);
        abf_call("count");
        T_FEQ(S_EnduranceAttackBonus(u), .23f, .001f);
        abf_call("direct");
        T_EQ(S_EnduranceAuraBuff(u), 0u);
        T_FEQ(S_EnduranceMoveBonus(u), 0, .001f);
    }
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
