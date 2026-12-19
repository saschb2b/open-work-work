#ifdef BZ_TESTS
/* #1677: IssueImmediateOrderById(building, 851976), the Cancel button's order, on a building that trains, researches
 * or upgrades. 1.29.2 (tools/parity/probes/econ-production.j) answers true and cancels the last item of the queue: a
 * Barracks with three Footmen and a Rifleman gives TRAIN_CANCEL rifleman and 205 gold, 30 lumber back; a Town Hall
 * upgrading to a Keep gives UPGRADE_CANCEL and 75% of its 320/210; an idle Lumber Mill answers true. The engine took
 * the order only on a construction site and refused it everywhere else. */
#include "t_utils.h"

#define COP_CANCEL 851976 // order id; the Cancel button's order (no name in 1.29.2's order table)

void unit_build(edict_t *self, uint32_t class_id); /* skills/s_train.c */

static const char cop_balance_slk[] =
    "ID;PWXL;N;E\nB;X6;Y5;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"realHP\"\n"
    "C;X5;K\"bldtm\"\nC;X6;K\"isbldg\"\n"
    "C;X1;Y2;K\"htow\"\nC;X2;K385\nC;X3;K205\nC;X4;K1500\nC;X5;K180\nC;X6;K1\n"
    "C;X1;Y3;K\"hkee\"\nC;X2;K705\nC;X3;K415\nC;X4;K2000\nC;X5;K140\nC;X6;K1\n"
    "C;X1;Y4;K\"hfoo\"\nC;X2;K135\nC;X3;K0\nC;X4;K420\nC;X5;K20\nC;X6;K0\n"
    "C;X1;Y5;K\"hrif\"\nC;X2;K205\nC;X3;K30\nC;X4;K535\nC;X5;K26\nC;X6;K0\nE\n";

static gameClient_t *cop_begin(slkTestData_t **rows, slkTestData_t **old) {
    gameClient_t *client = &game.clients[0];
    reset_entities(); setup_test_world();
    *rows = parse_slk_string(cop_balance_slk);
    *old = G_SetSLKRows("UnitBalance", *rows);
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->connected = false; /* no HUD or sound in this order contract test */
    level.events.read = level.events.write = 0;
    return client;
}

static void cop_end(slkTestData_t *rows, slkTestData_t *old) {
    G_SetSLKRows("UnitBalance", old);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}

static uint32_t cop_events(EVENTTYPE type, int32_t *value) {
    uint32_t n = 0;
    for (uint32_t i = 0; i < level.events.write; i++)
        if (G_QueuedEvent(i)->type == type) n++, *value = G_QueuedEvent(i)->value;
    return n;
}

TEST(wc3_cancel_order, cancel_on_a_training_barracks_cancels_the_last_unit) {
    slkTestData_t *rows, *old;
    gameClient_t *client = cop_begin(&rows, &old);
    edict_t *bar = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0, 0);
    int32_t value = 0;

    bar->s.player = client->ps.number;
    FOR_LOOP(i, 3) unit_build(bar, MAKEFOURCC('h','f','o','o'));
    unit_build(bar, MAKEFOURCC('h','r','i','f'));
    T_EQ(G_ProductionQueueCount(bar), 4);
    T_ASSERT(G_IssueImmediateOrderById(bar, COP_CANCEL));
    T_EQ(G_ProductionQueueCount(bar), 3);
    T_EQ(cop_events(EVENT_PLAYER_UNIT_TRAIN_CANCEL, &value), 1);
    T_EQ((uint32_t)value, MAKEFOURCC('h','r','i','f'));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1205);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 1030);
    cop_end(rows, old);
}

TEST(wc3_cancel_order, cancel_on_an_upgrading_town_hall_cancels_the_upgrade) {
    static UnitProfile_t const profile = { .upgrade = "hkee" };
    slkTestData_t *rows, *old;
    gameClient_t *client = cop_begin(&rows, &old);
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    int32_t value = 0;

    hall->data.UnitProfile = &profile;
    hall->s.player = client->ps.number;
    T_ASSERT(G_StartBuildingUpgrade(hall, MAKEFOURCC('h','k','e','e')));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 680);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 790);
    T_ASSERT(G_IssueImmediateOrderById(hall, COP_CANCEL));
    T_ASSERT(!G_BuildingUpgradeActive(hall));
    T_EQ(cop_events(EVENT_PLAYER_UNIT_UPGRADE_CANCEL, &value), 1);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 920); /* 75% of 320 back */
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 947); /* 75% of 210, rounded down */
    cop_end(rows, old);
}

/* 1.29.2's idle Lumber Mill raises the issued order 851976 too, and its Farm refuses it (order-bare.j, #3096). */
TEST(wc3_cancel_order, cancel_on_an_idle_building_is_taken_and_changes_nothing) {
    static UnitProfile_t const profile = { .researches = "Rhlh" }, farm = { 0 };
    slkTestData_t *rows, *old;
    gameClient_t *client = cop_begin(&rows, &old);
    edict_t *mill = alloc_test_unit(MAKEFOURCC('h','l','u','m'), 0, 0);

    int32_t value = 0;

    mill->data.UnitProfile = &profile;
    mill->s.player = client->ps.number;
    mill->s.flags |= EF_BUILDING;
    mill->runtime.flags |= UNIT_BALANCE_BUILDING;
    T_ASSERT(G_IssueImmediateOrderById(mill, COP_CANCEL));
    T_EQ(cop_events(EVENT_PLAYER_UNIT_ISSUED_ORDER, &value), 1);
    T_EQ(value, COP_CANCEL);
    T_EQ(G_GetCurrentOrderId(mill), 0);
    T_EQ(level.events.write, 2);
    mill->data.UnitProfile = &farm;
    T_ASSERT(!G_IssueImmediateOrderById(mill, COP_CANCEL));
    T_EQ(level.events.write, 2);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1000);
    cop_end(rows, old);
}
#endif
