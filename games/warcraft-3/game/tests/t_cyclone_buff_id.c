#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_cyclone_buff_id, retail_unit_and_hero_carry_bcy2_for_their_authored_durations) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y2;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Rng1\"\n"
        "C;Y1;X5;K\"Dur1\"\nC;Y1;X6;K\"HeroDur1\"\nC;Y1;X7;K\"BuffID1\"\n"
        "C;Y1;X8;K\"levels\"\nC;Y1;X9;K\"Cost1\"\nC;Y1;X10;K\"Cool1\"\n"
        "C;Y2;X1;K\"Acyc\"\nC;Y2;X2;K\"Acyc\"\nC;Y2;X3;K\"ground,enemy,organic\"\n"
        "C;Y2;X4;K600\nC;Y2;X5;K20\nC;Y2;X6;K6\nC;Y2;X7;K\"Bcyc,Bcy2\"\n"
        "C;Y2;X8;K1\nC;Y2;X9;K150\nC;Y2;X10;K0\nE\n";
    static UnitBalance_t const hero_balance = { .strength = 20 };
    uint32_t const cyclone = FS_SLKKey("Acyc"), primary = FS_SLKKey("Bcy2"), other = FS_SLKKey("Bcyc");
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = alloc_test_unit(FS_SLKKey("edot"), 0, 0);
    edict_t *footman = alloc_test_unit(FS_SLKKey("hfoo"), 100, 0);
    edict_t *paladin = alloc_test_unit(FS_SLKKey("Hpal"), 150, 0);
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = cyclone, .level = 1);
    caster->s.player = 0;
    footman->s.player = paladin->s.player = 1;
    caster->mana.value = caster->mana.max_value = 300.0f;
    caster->targtype = footman->targtype = paladin->targtype = TARG_GROUND;
    caster->svflags |= SVF_MONSTER;
    footman->svflags |= SVF_MONSTER;
    paladin->svflags |= SVF_MONSTER;
    paladin->data.UnitBalance = &hero_balance;

    T_ASSERT(S_CastUnitTargetSpell(caster, cyclone, footman));
    T_ASSERT(S_CastUnitTargetSpell(caster, cyclone, paladin));
    T_EQ(G_UnitStatusLevel(footman, other), 0);
    T_EQ(G_UnitStatusLevel(paladin, other), 0);
    heroabilitystatus_t const *unit_buff = unit_findstatus(footman, primary);
    heroabilitystatus_t const *hero_buff = unit_findstatus(paladin, primary);
    T_NOT_NULL(unit_buff);
    T_NOT_NULL(hero_buff);
    if (unit_buff) T_EQ(unit_buff->timestamp, 21000u);
    if (hero_buff) T_EQ(hero_buff->timestamp, 7000u);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
