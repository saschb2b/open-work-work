#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_envenomed_spears_buff, stock_spears_report_the_damage_buff_alone) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y3;X8\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Dur1\"\n"
        "C;Y1;X5;K\"HeroDur1\"\nC;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataD1\"\nC;Y1;X8;K\"BuffID1\"\n"
        "C;Y2;X1;K\"Aven\"\nC;Y2;X2;K\"Aven\"\nC;Y2;X3;K1\nC;Y2;X4;K10\n"
        "C;Y2;X5;K10\nC;Y2;X6;K4\nC;Y2;X7;K1\nC;Y2;X8;K\"Bpoi,Bpsd\"\n"
        "C;Y3;X1;K\"Apoi\"\nC;Y3;X2;K\"Apoi\"\nC;Y3;X3;K1\nC;Y3;X4;K10\n"
        "C;Y3;X5;K10\nC;Y3;X6;K4\nC;Y3;X7;K1\nC;Y3;X8;K\"Bpoi,Bpsd\"\nE\n";
    static UnitAbilities_t const spears = { .abilList = "Aven" };
    static UnitAbilities_t const sting = { .abilList = "Apoi" };
    uint32_t const poison = FS_SLKKey("Bpoi"), secondary = FS_SLKKey("Bpsd");
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *rider = alloc_test_unit(FS_SLKKey("owyv"), 0, 0);
    edict_t *second_rider = alloc_test_unit(FS_SLKKey("owyv"), 0, 50);
    edict_t *creep = alloc_test_unit(FS_SLKKey("hfoo"), 0, 100);
    edict_t *victim = alloc_test_unit(FS_SLKKey("hfoo"), 100, 0);
    edict_t *control = alloc_test_unit(FS_SLKKey("hfoo"), 100, 100);
    rider->data.UnitAbilities = second_rider->data.UnitAbilities = &spears;
    creep->data.UnitAbilities = &sting;
    rider->s.player = second_rider->s.player = creep->s.player = 0;
    victim->s.player = control->s.player = 1;

    S_PoisonOnHit(rider, victim);
    heroabilitystatus_t const *buff = unit_findstatus(victim, poison);
    T_NOT_NULL(buff);
    T_EQ(G_UnitStatusLevel(victim, secondary), 0);
    if (buff) {
        T_EQ(buff->timestamp, 11000u);
        T_EQ(buff->next_tick, 2000u);
    }
    level.time = 1500;
    S_PoisonOnHit(rider, victim);
    buff = unit_findstatus(victim, poison);
    T_NOT_NULL(buff);
    T_EQ(G_UnitStatusLevel(victim, secondary), 0);
    if (buff) {
        T_EQ(buff->timestamp, 11500u);
        T_EQ(buff->next_tick, 2000u);
    }
    S_PoisonOnHit(second_rider, victim);
    T_EQ(G_UnitStatusLevel(victim, poison), 1);
    T_EQ(G_UnitStatusLevel(victim, secondary), 0);
    S_PoisonOnHit(creep, control);
    T_EQ(G_UnitStatusLevel(control, poison), 1);
    T_EQ(G_UnitStatusLevel(control, secondary), 1);

    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
