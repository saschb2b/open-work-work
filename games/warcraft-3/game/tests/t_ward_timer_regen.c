#ifdef BZ_TESTS
#include "t_utils.h"

/* #2172, ward-phase.j: placement at 1350 ms, first contact at 1850 ms. */
TEST(wc3_spell_hits, ward_first_heal) {
    static char const data[] =
        "ID;PWXL;N;E\nB;X8;Y2;D0\n"
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"Area1\"\nC;X4;K\"DataA1\"\n"
        "C;X5;K\"DataB1\"\nC;X6;K\"BuffID1\"\nC;X7;K\"levels\"\nC;X8;K\"targs1\"\n"
        "C;Y2;X1;K\"Aoar\"\nC;X2;K\"Aoar\"\nC;X3;K500\nC;X4;K0.02\nC;X5;K1\nC;X6;K\"Boar\"\nC;X7;K1\nE\n";
    UnitBalance_t balance = { .healthRegenType = "none" };
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *ward = alloc_test_unit(FS_SLKKey("ohwd"), 0, 0);
    edict_t *foot = alloc_test_unit(FS_SLKKey("hfoo"), 150, 0);
    ward->svflags |= SVF_MONSTER;
    foot->svflags |= SVF_MONSTER;
    foot->targtype = ward->targtype = TARG_GROUND;
    ward->health.value = ward->health.max_value = 100;
    foot->data.UnitBalance = &balance;
    foot->health.max_value = 420;
    foot->health.value = 100;
    ward->spawn_time = 1350;
    ward->summon_ability = FS_SLKKey("Ahwd");
    ward->unit_state->overrides.added[0] = FS_SLKKey("Aoar");
    ARRAY_COUNT(ward->unit_state->overrides.added) = 1;
    level.time = 1800;
    S_UpdateUnitPassiveEffects(foot);
    T_FEQ(S_RegenerationHealthAura(foot), 0, 0.001f);
    FOR_LOOP(i, 2) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
        T_FEQ(foot->health.value, 100.42f + i * 0.84f, 0.001f);
        T_ASSERT(S_UnitHasAuraBuff(foot, FS_SLKKey("Boar")));
        S_UpdateUnitPassiveEffects(foot);
        G_RunEntity(foot);
        T_FEQ(foot->health.value, 100.42f + i * 0.84f, 0.001f);
    }
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
