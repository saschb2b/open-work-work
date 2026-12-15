#ifdef BZ_TESTS
#include "t_utils.h"

static void check_replenishment(uint32_t code, float life, float mana) {
    static UnitBalance_t const balance = { .healthRegenType = "none" };
    reset_entities();
    setup_test_world();
    level.time = 2000;
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"DataB1\"\n"
        "C;X6;K\"Dur1\"\nC;X7;K\"HeroDur1\"\nC;X8;K\"BuffID1\"\nC;X9;K\"targs1\"\n"
        "C;Y2;X1;K\"AIp1\"\nC;X2;K\"AIrg\"\nC;X3;K1\nC;X4;K100\nC;X5;K25\n"
        "C;X6;K30\nC;X7;K30\nC;X8;K\"BIrg,BIrl,BIrm\"\nC;X9;K\"_\"\n"
        "C;Y3;X1;K\"AIp3\"\nC;X2;K\"AIrg\"\nC;X3;K1\nC;X4;K210\nC;X5;K75\n"
        "C;X6;K30\nC;X7;K30\nC;X8;K\"BIrg,BIrl,BIrm\"\nC;X9;K\"_\"\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    hero->data.UnitBalance = &balance;
    hero->s.player = 0;
    hero->svflags |= SVF_MONSTER;
    hero->spawn_time = level.time;
    hero->targtype = TARG_GROUND;
    hero->health.value = 100;
    hero->health.max_value = 650;
    hero->mana.value = 0;
    hero->mana.max_value = 300;
    gi.LinkEntity(hero);
    abilityitem_t item = S_AbilityItem(code);
    abilityCall_t call = MAKE(abilityCall_t, .item = &item);
    T_ASSERT(S_AbilityMessage(hero, A_ITEM_USE, &call));
    T_NOT_NULL(unit_findstatus(hero, MAKEFOURCC('B','I','r','g')));
    T_FEQ(hero->health.value, 100, 0.001f);
    T_FEQ(hero->mana.value, 0, 0.001f);
    level.time += 1000;
    G_RunEntity(hero);
    T_FEQ(hero->health.value, 100 + life / 30, 0.001f);
    T_FEQ(hero->mana.value, mana / 30, 0.001f);
    level.time += 29000;
    G_RunEntity(hero);
    T_FEQ(hero->health.value, 100 + life, 0.002f);
    T_FEQ(hero->mana.value, mana, 0.002f);
    reset_entities();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_item_parity, replenishment_pulses) {
    check_replenishment(MAKEFOURCC('A','I','p','1'), 100, 25);
    check_replenishment(MAKEFOURCC('A','I','p','3'), 210, 75);
}
#endif
