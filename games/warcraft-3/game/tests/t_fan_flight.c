#ifdef BZ_TESTS
#include "t_utils.h"
#include "../skills/s_skills.h"

/* The near knife lands first. The farther one must survive a save and the
 * third must recheck immunity acquired after the cast. */
TEST(wc3_spell, fan_of_knives_flight) {
    cstring_t path = Test_TempPath("fan-flight.bin");
    uint32_t const code = MAKEFOURCC('A','E','f','k');
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\n"
        "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"DataB1\"\nC;Y1;X7;K\"Area1\"\n"
        "C;Y2;X1;K\"AEfk\"\nC;Y2;X2;K\"AEfk\"\nC;Y2;X3;K1\nC;Y2;X4;K\"ground,enemy,organic\"\n"
        "C;Y2;X5;K75\nC;Y2;X6;K225\nC;Y2;X7;K400\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster, *units[3];
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    T_ASSERT(G_TestPushAbilityConfig("[AEfk]\nMissilespeed=700\n"));
    caster = alloc_test_unit(FS_SLKKey("Ewdn"), 0, 0);
    caster->s.player = 0;
    caster->svflags |= SVF_MONSTER;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = code, .level = 1);
    FOR_LOOP(i, 3) {
        edict_t *u = units[i] = alloc_test_unit(FS_SLKKey("hfoo"), 200 + 90 * i, 0);
        u->s.player = 1;
        u->svflags |= SVF_MONSTER;
        u->targtype = TARG_GROUND;
        u->unit_state->defense_type = 4;
        u->health.value = u->health.max_value = 500;
    }
    units[1]->s.origin.z = 350;
    T_ASSERT(S_CastNoTargetSpell(caster, code));
    FOR_LOOP(i, 3)
        T_FEQ(units[i]->health.value, 500, .001f);
    G_SetUnitFlag(units[2], UNIT_FLAG_INVULNERABLE, true);
    G_RunEntities(); /* The cast frame has no elapsed flight time. */
    for (int i = 1; i <= 6; i++) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        if (i == 2)
            T_FEQ(units[0]->health.value, 500, .001f);
        if (i == 3) {
            T_FEQ(units[0]->health.value, 425, .001f);
            T_FEQ(units[1]->health.value, 500, .001f);
            T_ASSERT(WriteGame(path));
            T_ASSERT(ReadGame(path));
            remove(path);
        }
        if (i == 5)
            T_FEQ(units[1]->health.value, 425, .001f);
    }
    T_FEQ(units[2]->health.value, 500, .001f);
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
