#ifdef BZ_TESTS
#include "t_utils.h"

/* #1791: a late frame must not shift subsequent deadlines. The first strike
 * follows the ordered target even when another enemy is closer. */
TEST(wc3_spell, chain_lightning_anchors_strikes_to_effect) {
    static char const data[] =
        "ID;PWXL;N;EBB;Y2;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
        "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
        "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"Rng1\"\n"
        "C;Y2;X1;K\"AOcl\"\nC;Y2;X2;K\"AOcl\"\nC;Y2;X3;K\"ground,enemy\"\n"
        "C;Y2;X4;K85\nC;Y2;X5;K3\nC;Y2;X6;K0.15\nC;Y2;X7;K500\nC;Y2;X8;K700\nE\n";
    uint32_t const code = MAKEFOURCC('A','O','c','l');
    FOR_LOOP(reuse, 2) {
        reset_entities();
        setup_test_world();
        level.time = 300;
        FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        slkTestData_t *rows = parse_slk_string(data), *old = G_SetSLKRows("AbilityData", rows);
        edict_t *caster = alloc_test_unit(MAKEFOURCC('O','f','a','r'), 0, 0);
        edict_t *units[3];
        caster->s.player = 0;
        caster->health.value = caster->health.max_value = 500;
        caster->svflags |= SVF_MONSTER;
        caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
        FOR_LOOP(i, 3) {
            units[i] = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 300 - 100 * i, 0);
            units[i]->s.player = 1;
            units[i]->svflags |= SVF_MONSTER;
            units[i]->targtype = TARG_GROUND;
            units[i]->health.value = units[i]->health.max_value = 500;
        }
        T_ASSERT(S_CastUnitTargetSpell(caster, code, units[0]));
        T_FEQ(units[0]->health.value, 500, 0.001f);
        if (reuse) units[0]->spawn_time++;
        level.time = 549;
        G_RunEntities();
        T_FEQ(units[0]->health.value, 500, 0.001f);
        level.time = 600;
        G_RunEntities();
        T_FEQ(units[0]->health.value, reuse ? 500 : 415, 0.001f);
        T_FEQ(units[1]->health.value, 500, 0.001f);
        level.time = 800;
        G_RunEntities();
        T_FEQ(units[1]->health.value, reuse ? 500 : 427.75f, 0.001f); /* 85 less 15 %, not cut to 72 (#3182) */
        T_FEQ(units[2]->health.value, 500, 0.001f);
        level.time = 1050;
        G_RunEntities();
        T_FEQ(units[2]->health.value, reuse ? 500 : 438.5875f, 0.001f);
        G_SetSLKRows("AbilityData", old);
        free_slk_rows(rows);
    }
}
#endif
