#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

/* #1824, hero-effects-neutral1.j. The point selects a direction. The tower
 * lies beyond DataC and the widening front still reaches it. */
TEST(wc3_brewmaster, breath_wave_reaches_tower_after_near_units) {
    uint32_t const code = FS_SLKKey("ANbf");
    cstring_t path = Test_TempPath("breath-wave.bin");
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\n"
        "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"DataC1\"\nC;Y1;X8;K\"DataD1\"\n"
        "C;Y1;X9;K\"Area1\"\nC;Y1;X10;K\"Rng1\"\n"
        "C;Y2;X1;K\"ANbf\"\nC;Y2;X2;K\"ANbf\"\nC;Y2;X3;K1\nC;Y2;X4;K\"ground,air,structure\"\n"
        "C;Y2;X5;K65\nC;Y2;X6;K520\nC;Y2;X7;K375\nC;Y2;X8;K300\nC;Y2;X9;K125\nC;Y2;X10;K375\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    T_ASSERT(G_TestPushAbilityConfig("[ANbf]\nMissilespeed=1050\n"));
    edict_t *caster = alloc_test_unit(FS_SLKKey("Npbm"), 0, 0);
    edict_t *foot = alloc_test_unit(FS_SLKKey("hfoo"), 200, 0);
    edict_t *air = alloc_test_unit(FS_SLKKey("hgry"), 330, -70);
    edict_t *tower = alloc_test_unit(FS_SLKKey("hwtw"), 420, 260);
    edict_t *units[] = { caster, foot, air, tower };
    FOR_LOOP(i, 4) {
        units[i]->s.player = i ? 1 : 0;
        units[i]->svflags |= SVF_MONSTER;
        units[i]->targtype = TARG_GROUND;
        units[i]->health.value = units[i]->health.max_value = 500;
        units[i]->collision = 31;
        units[i]->unit_state->defense_type = 4;
    }
    air->targtype = TARG_AIR;
    tower->targtype = TARG_STRUCTURE;
    tower->s.flags |= EF_BUILDING;
    T_ASSERT(S_SpellAllowsAreaTarget(code, caster, tower));
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    T_ASSERT(S_CastPointTargetSpell(caster, code, &(vec2_t){250, 0}));
    T_FEQ(foot->health.value, 435, .001f);
    T_FEQ(air->health.value, 500, .001f);
    T_FEQ(tower->health.value, 500, .001f);
    for (int i = 1; i <= 4; i++) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        if (i == 1) {
            T_FEQ(air->health.value, 435, .001f);
            T_FEQ(tower->health.value, 500, .001f);
            T_ASSERT(WriteGame(path));
            T_ASSERT(ReadGame(path));
            remove(path);
        }
    }
    T_ASSERT(tower->health.value >= 435 && tower->health.value < 436);
    T_ASSERT(foot->health.value >= 435 && foot->health.value < 436);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
