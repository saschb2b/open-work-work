#ifdef BZ_TESTS
#include "t_utils.h"

/* An idle computer Priest still heals after accepting healoff. A human Priest stays off (#2309). */
static void priest_off_run(bool computer) {
    uint32_t const heal = FS_SLKKey("Ahea");
    static UnitAbilities_t const skills = { .abilList = "Ahea", .defaultActiveAbility = MAKEFOURCC('A','h','e','a') };
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(
        "ID;PWXL;N;E\nB;X8;Y2;D0\n"
        "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"DataA1\"\nC;X6;K\"targs1\"\n"
        "C;X7;K\"Cool1\"\nC;X8;K\"Rng1\"\n"
        "C;X1;Y2;K\"Ahea\"\nC;X2;K\"Ahea\"\nC;X3;K1\nC;X4;K5\nC;X5;K31\nC;X6;K\"ground,friend,vuln,organic\"\n"
        "C;X7;K1\nC;X8;K250\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    T_ASSERT(G_TestPushAbilityConfig("[Ahea]\nOrder=heal\nOrderon=healon\nOrderoff=healoff\n"));
    int const saved = game.clients[0].jass.controller;
    game.clients[0].jass.controller = computer;
    edict_t *priest = make_combat_unit(FS_SLKKey("hmpr"), 290, 0, 0);
    edict_t *water = make_combat_unit(FS_SLKKey("hwat"), 525, 180, 0);
    priest->s.player = water->s.player = 0;
    priest->targtype = water->targtype = TARG_GROUND;
    priest->think = monster_think;
    priest->data.UnitAbilities = &skills;
    priest->mana.value = priest->mana.max_value = 200;
    priest->runtime.acquisition_range = 600;
    gi.LinkEntity(priest);
    gi.LinkEntity(water);
    G_ApplyDefaultAutocast(priest);
    T_ASSERT(G_UnitAutocastIsOn(priest, heal));
    T_ASSERT(G_IssueImmediateOrderById(priest, G_OrderId("healoff")));
    water->health.value = 250;
    FOR_LOOP(i, 60) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
    }
    T_ASSERT(!G_UnitAutocastIsOn(priest, heal));
    T_EQ(water->health.value >= 281, computer);
    game.clients[0].jass.controller = saved;
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_computer_priest, heals_after_healoff) {
    priest_off_run(false);
    priest_off_run(true);
}
#endif
