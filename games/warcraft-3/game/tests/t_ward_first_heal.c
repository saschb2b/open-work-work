#ifdef BZ_TESTS
#include "t_utils.h"

static char const wfh_rows[] =
    "ID;PWXL;N;EBB;Y4;X7\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"Area1\"\nC;Y1;X4;K\"DataA1\"\n"
    "C;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"BuffID1\"\nC;Y1;X7;K\"levels\"\n"
    "C;Y2;X1;K\"Aoar\"\nC;Y2;X2;K\"Aoar\"\nC;Y2;X3;K500\nC;Y2;X4;K0.02\nC;Y2;X5;K1\n"
    "C;Y2;X6;K\"Boar\"\nC;Y2;X7;K1\n"
    "C;Y3;X1;K\"Ahwd\"\nC;Y3;X2;K\"Ahwd\"\nC;Y3;X7;K1\n"
    "C;Y4;X1;K\"Boar\"\nC;Y4;X2;K\"Boar\"\nE\n";

/* #2172. The summoned ward appeared at 1.40 s and first healed at 1.90 s in 1.29.2. */
TEST(wc3_ward_first_heal, summoned_ward_heals_half_a_second_after_placement) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(wfh_rows), *old = G_SetSLKRows("AbilityData", rows);
    level.time = 1400;
    edict_t *ward = alloc_test_unit(MAKEFOURCC('o','h','w','d'), 0, 0);
    edict_t *foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 150, 0);
    ward->spawn_time = level.time;
    ward->summon_ability = MAKEFOURCC('A','h','w','d');
    ward->unit_state->overrides.added[0] = MAKEFOURCC('A','o','a','r');
    ARRAY_COUNT(ward->unit_state->overrides.added) = 1;
    ward->svflags |= SVF_MONSTER;
    foot->svflags |= SVF_MONSTER;
    ward->targtype = foot->targtype = TARG_GROUND;
    ward->s.player = foot->s.player = 0;
    ward->health.value = ward->health.max_value = 5;
    foot->health.value = 100;
    foot->health.max_value = 420;
    while (level.time < 1900) {
        level.time += FRAMETIME;
        S_UpdateUnitPassiveEffects(ward);
        S_UpdateUnitPassiveEffects(foot);
        T_FEQ(S_RegenerationHealthAura(foot), level.time < 1900 ? 0.0f : 8.4f, 0.001f);
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
