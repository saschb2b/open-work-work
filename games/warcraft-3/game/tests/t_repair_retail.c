#ifdef BZ_TESTS
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

static char const repair_retail_slk[] =
    "ID;PWXL;N;E\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\n"
    "C;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\nC;X7;K\"DataC1\"\nC;X8;K\"DataD1\"\n"
    "C;X1;Y2;K\"Ahrp\"\nC;X2;K\"Arep\"\nC;X3;K\"mechanical,friend,nonancient,ground,air,structure\"\nC;X4;K50\n"
    "C;X5;K0.35\nC;X6;K1.5\nC;X7;K0.15\nC;X8;K0.6\n"
    "C;X1;Y3;K\"Arep\"\nC;X2;K\"Arep\"\nC;X3;K\"mechanical,friend,nonancient,ground,air,structure\"\nC;X4;K50\n"
    "C;X5;K0.5\nC;X6;K2.0\nC;X7;K0\nC;X8;K0\n"
    "E\n";

TEST(wc3_repair_retail, repair_time_ratio_scales_total_duration_not_speed) {
    gameClient_t *client = &game.clients[0];
    slkTestData_t *rows = parse_slk_string(repair_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    UnitAbilities_t abilities = { .abilList = "Ahrp" };
    UnitBalance_t balance;
    gameClient_t *saved_client;
    edict_t *worker, *building;

    setup_test_world();
    worker = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    building = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 64, 0);
    worker->data.UnitAbilities = &abilities;
    worker->collision = 16.0f; building->collision = 32.0f;
    worker->s.player = building->s.player = client->ps.number;
    balance = *building->data.UnitBalance;
    balance.reptm = 35; balance.buildTime = 35; balance.goldRep = 80; balance.lumberRep = 20;
    building->data.UnitBalance = &balance;
    building->health.max_value = 500.0f; building->health.value = 100.0f;
    building->svflags |= SVF_MONSTER;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 500;

    T_ASSERT(S_OrderRepair(worker, building, MAKEFOURCC('A','h','r','p')));
    saved_client = g_edicts[0].client; g_edicts[0].client = NULL;
    /* 10.5 seconds = 1/5 of total repair time (35 * 1.5 = 52.5s): +100 HP. Paid in advance (#3322): a gold and a lumber
     * as the work begins, then a gold every 1.875 s and a lumber every 7.5 s. */
    FOR_LOOP(i, 105) worker->currentmove->think(worker);
    g_edicts[0].client = saved_client;

    T_FEQ(building->health.value, 200.0f, 0.5f);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 494);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 498);

    /* Non-stock row: DataA=0.5, DataB=2.0, reptm=10 -> total duration 20s -> 2s heals 10% (100 HP). */
    abilities.abilList = "Arep";
    balance.reptm = 10; balance.goldRep = 40; balance.lumberRep = 0;
    building->health.max_value = 1000.0f; building->health.value = 500.0f;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 100;
    T_ASSERT(S_OrderRepair(worker, building, MAKEFOURCC('A','r','e','p')));
    saved_client = g_edicts[0].client; g_edicts[0].client = NULL;
    FOR_LOOP(i, 20) worker->currentmove->think(worker);
    g_edicts[0].client = saved_client;

    T_FEQ(building->health.value, 600.0f, 0.5f);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 97); /* at 0, 1 and 2 s */

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

TEST(wc3_repair_retail, stopping_primary_builder_promotes_remaining_helper) {
    gameClient_t *client = &game.clients[0];
    slkTestData_t *rows = parse_slk_string(repair_retail_slk);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    UnitAbilities_t abilities = { .abilList = "Ahrp" };
    UnitBalance_t balance;
    gameClient_t *saved_client;
    edict_t *primary, *helper, *building;
    construction_t *site;
    float progress_before;
    uint32_t gold_before;

    setup_test_world();
    primary = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    helper = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 32);
    building = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 64, 0);
    primary->data.UnitAbilities = helper->data.UnitAbilities = &abilities;
    primary->collision = helper->collision = 16.0f; building->collision = 32.0f;
    primary->s.player = helper->s.player = building->s.player = client->ps.number;
    balance = *building->data.UnitBalance;
    balance.buildTime = 100; balance.goldRep = 200; balance.lumberRep = 0;
    building->data.UnitBalance = &balance;
    building->health.max_value = 1000.0f; building->health.value = 100.0f;
    building->svflags |= SVF_MONSTER;
    site = G_AddConstruction(building);
    site->type = CONSTRUCTION_HUMAN;
    site->paused = true;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 500;

    T_ASSERT(S_OrderRepair(primary, building, MAKEFOURCC('A','h','r','p')));
    T_ASSERT(S_OrderRepair(helper, building, MAKEFOURCC('A','h','r','p')));
    T_EQ(site->primary_builder, primary);
    T_ASSERT(G_GetBuildwork(primary)->primary);
    T_ASSERT(!G_GetBuildwork(helper)->primary);

    /* The first builder stops: the helper takes his place (1.0x rate, free) a second after he began (#3355). */
    saved_client = g_edicts[0].client; g_edicts[0].client = NULL;
    S_CancelRepair(primary);
    FOR_LOOP(i, 1000 / FRAMETIME) level.time += FRAMETIME, helper->currentmove->think(helper);
    T_EQ(site->primary_builder, helper);
    T_ASSERT(G_GetBuildwork(helper)->primary);

    progress_before = site->progress;
    gold_before = client->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    FOR_LOOP(i, 100) level.time += FRAMETIME, helper->currentmove->think(helper);
    g_edicts[0].client = saved_client;

    /* 100 ticks * 100ms * 1.0x = 10000ms progress (not 6000ms), and 0 gold spent. */
    T_FEQ(site->progress - progress_before, 10000.0f, 1.0f);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], gold_before);

    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
