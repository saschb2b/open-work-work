#ifdef BZ_TESTS
#include "t_utils.h"

/* #1786. Exercise both placement paths and a map alias whose buff differs from the base row. */
static char const sbi_data[] =
    "ID;PWXL;N;EBB;Y8;X8\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"BuffID1\"\nC;X4;K\"Dur1\"\n"
    "C;X5;K\"UnitID1\"\nC;X6;K\"DataA1\"\nC;X7;K\"Area1\"\nC;X8;K\"targs1\"\n"
    "C;Y2;X1;K\"AOsf\"\nC;X2;K\"AOsf\"\nC;X3;K\"BOsf\"\n"
    "C;Y3;X1;K\"AOwd\"\nC;X2;K\"AOwd\"\nC;X3;K\"BOwd\"\n"
    "C;Y4;X1;K\"AEfn\"\nC;X2;K\"AEfn\"\nC;X3;K\"BEfn\"\n"
    "C;Y5;X1;K\"ANef\"\nC;X2;K\"ANef\"\nC;X3;K\"BNef\"\n"
    "C;Y6;X1;K\"A001\"\nC;X2;K\"AOsf\"\nC;X3;K\"B001\"\n"
    "C;Y7;X1;K\"AEst\"\nC;X2;K\"AEst\"\nC;X3;K\"BEst\"\nC;X4;K60\nC;X5;K\"hfoo\"\n"
    "C;Y8;X1;K\"AUan\"\nC;X2;K\"AUan\"\nC;X3;K\"BUan\"\nC;X4;K40\n"
    "C;X6;K1\nC;X7;K900\nC;X8;K\"ground,dead\"\nE\n";

static void sbi_check(edict_t *unit, cstring_t buff) {
    T_NOT_NULL(unit);
    if (!unit) return;
    T_ASSERT(S_UnitHasStatus(unit, FS_SLKKey("BTLF")));
    T_ASSERT(S_UnitHasStatus(unit, FS_SLKKey(buff)));
    S_ExpireTimedLife(unit);
    T_ASSERT(M_IsDead(unit));
    T_ASSERT(!S_UnitHasStatus(unit, FS_SLKKey(buff)));
}

TEST(wc3_summon_buff, point_and_ring_summons_expose_their_own_buff_until_death) {
    static cstring_t const codes[] = { "AOsf", "AOwd", "AEfn", "ANef", "A001" };
    static cstring_t const buffs[] = { "BOsf", "BOwd", "BEfn", "BNef", "B001" };
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(sbi_data);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = alloc_test_unit(FS_SLKKey("hpea"), 0, 0);
    FOR_LOOP(i, 5) {
        vec2_t point = { 128.0f * i, 256 };
        edict_t *unit = S_SummonAbilityAt(caster, FS_SLKKey(codes[i]), FS_SLKKey("hfoo"), &point, 60);
        sbi_check(unit, buffs[i]);
        T_ASSERT(!S_UnitHasStatus(caster, FS_SLKKey(buffs[i])));
    }
    S_SummonAbilityUnits(caster, FS_SLKKey("AEst"), NULL);
    edict_t *scout = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->summon_ability == FS_SLKKey("AEst")) scout = ent;
    sbi_check(scout, "BEst");
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_summon_buff, animate_dead_marks_the_reused_corpse) {
    UnitData_t data = { .deathType = 3 };
    UnitAbilities_t abilities = { .abilList = "AUan" };
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(sbi_data);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = alloc_test_unit(FS_SLKKey("Udea"), 0, 0);
    edict_t *corpse = alloc_test_unit(FS_SLKKey("hfoo"), 120, 0);
    caster->data.UnitAbilities = &abilities;
    caster->health.value = caster->health.max_value = 500;
    caster->svflags |= SVF_MONSTER;
    caster->stand = unit_stand;
    unit_stand(caster);
    caster->mana.value = caster->mana.max_value = 500;
    corpse->data.UnitData = &data;
    corpse->svflags |= SVF_MONSTER;
    corpse->stand = unit_stand;
    corpse->die = unit_die;
    corpse->health.value = corpse->health.max_value = 500;
    unit_die(corpse, caster);
    T_ASSERT(S_CastNoTargetSpell(caster, FS_SLKKey("AUan")));
    T_ASSERT(!M_IsDead(corpse));
    sbi_check(corpse, "BUan");
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
