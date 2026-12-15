#ifdef BZ_TESTS
#include "t_utils.h"

void G_RunEntities(void);

/* #1786, hero-effects-human.j and hero-effects-orc.j. Use a custom second
 * Blizzard token so neither the burn token nor a hardcoded BHbz passes. */
static char const her_data[] =
    "ID;PWXL;N;E\nB;X14;Y6;D0\n"
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"BuffID1\"\nC;X4;K\"Dur1\"\nC;X5;K\"Area1\"\n"
    "C;X6;K\"DataA1\"\nC;X7;K\"DataB1\"\nC;X8;K\"DataC1\"\nC;X9;K\"DataD1\"\nC;X10;K\"Cast1\"\n"
    "C;X11;K\"targs1\"\nC;X12;K\"Rng1\"\nC;X13;K\"HeroDur1\"\nC;X14;K\"levels\"\n"
    "C;Y2;X1;K\"AHbz\"\nC;X2;K\"AHbz\"\nC;X3;K\"BHbd,B001\"\nC;X5;K200\nC;X6;K1\nC;X7;K30\n"
    "C;X8;K6\nC;X9;K0.5\nC;X10;K1\nC;X11;K\"_\"\nC;X12;K800\nC;X14;K1\n"
    "C;Y3;X1;K\"AHfs\"\nC;X2;K\"AHfs\"\nC;X3;K\"BHfs\"\nC;X4;K8\nC;X5;K180\nC;X6;K37\n"
    "C;X7;K1\nC;X8;K11\nC;X9;K2\nC;X10;K1\nC;X11;K\"ground,enemy\"\nC;X12;K800\nC;X13;K2\nC;X14;K1\n"
    "C;Y4;X1;K\"AOsh\"\nC;X2;K\"AOsh\"\nC;X3;K\"BOsh\"\nC;X5;K125\nC;X6;K75\nC;X7;K900\n"
    "C;X8;K600\nC;X11;K\"ground,enemy\"\nC;X12;K800\nC;X14;K1\n"
    "C;Y5;X1;K\"AOvd\"\nC;X2;K\"AOvd\"\nC;X3;K\"BOvd,BOvc\"\nC;X4;K3\nC;X5;K800\nC;X14;K1\n"
    "C;Y6;X1;K\"AOww\"\nC;X2;K\"AOww\"\nC;X3;K\"BOww\"\nC;X4;K3\nC;X5;K200\nC;X6;K110\nC;X14;K1\nE\n";

static edict_t *her_unit(uint32_t player, float x) {
    static UnitAbilities_t const abilities = { .abilList = "AHbz,AHfs,AOsh,AOvd,AOww" };
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = 1000;
    unit->mana.value = unit->mana.max_value = 500;
    unit->data.UnitAbilities = &abilities;
    unit->stand = unit_stand;
    unit_stand(unit);
    return unit;
}

static void her_frames(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
}

static void her_hit(cstring_t spell, cstring_t buff) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(her_data), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = her_unit(0, 0), *target = her_unit(1, 200);
    T_ASSERT(S_CastPointTargetSpell(caster, FS_SLKKey(spell), &target->s.origin2));
    for (int i = 0; i < 15 && target->health.value == 1000; i++) her_frames(1);
    T_ASSERT(target->health.value < 1000);
    T_ASSERT(S_UnitHasStatus(target, FS_SLKKey(buff)));
    T_ASSERT(!S_UnitHasStatus(target, FS_SLKKey("BHbd")));
    T_ASSERT(!S_UnitHasStatus(caster, FS_SLKKey(buff)));
    target->s.origin2.x = 1500;
    her_frames(10);
    T_ASSERT(!S_UnitHasStatus(target, FS_SLKKey(buff)));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_rows, blizzard) { her_hit("AHbz", "B001"); }
TEST(wc3_hero_rows, flame_strike) { her_hit("AHfs", "BHfs"); }
TEST(wc3_hero_rows, shockwave) { her_hit("AOsh", "BOsh"); }

TEST(wc3_hero_rows, bladestorm) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(her_data), *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(run_test_jass(
        "globals\n unit bm = null\nendglobals\n"
        "function main takes nothing returns nothing\n"
        " set bm = CreateUnit(Player(0), 'hfoo', 0, 0, 0)\n"
        " call UnitAddAbility(bm, 'AOww')\nendfunction\n"
        "function checkSpin takes nothing returns nothing\n"
        " call BJassAssert(GetUnitAbilityLevel(bm, 'BOww') == 0, \"visible BOww\")\nendfunction\n"));
    edict_t *caster = NULL;
    FILTER_EDICTS(unit, unit->inuse && unit->class_id == FS_SLKKey("hfoo")) caster = unit;
    T_NOT_NULL(caster);
    if (caster) {
        T_ASSERT(S_CastNoTargetSpell(caster, FS_SLKKey("AOww")));
        T_ASSERT(S_UnitSpellImmune(caster));
        jass_callbyname(level.vm, "checkSpin", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        jass_rterror_clear(level.vm);
    }
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_hero_rows, voodoo) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(her_data), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *caster = her_unit(0, 0), *ally = her_unit(0, 200);
    T_ASSERT(S_CastNoTargetSpell(caster, FS_SLKKey("AOvd")));
    T_ASSERT(S_UnitHasStatus(caster, FS_SLKKey("BOvc")));
    T_ASSERT(!S_UnitHasStatus(ally, FS_SLKKey("BOvc")));
    her_frames(31);
    T_ASSERT(!S_UnitHasStatus(caster, FS_SLKKey("BOvc")));
    T_ASSERT(S_UnitHasStatus(ally, FS_SLKKey("BOvd")));
    her_frames(9);
    T_ASSERT(!S_UnitHasStatus(ally, FS_SLKKey("BOvd")));
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
