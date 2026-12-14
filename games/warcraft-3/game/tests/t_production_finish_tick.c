#ifdef BZ_TESTS
/* #1720: 1.29.2 finishes production on the tick its time is up (tools/parity/probes/econ-production.j and
 * econ-misc.j): started at 1.00, a Town Hall's 15 s Peasant finishes at 16.00, a 60 s research at 61.00 and a 140 s
 * Town Hall -> Keep at 141.00, as Barracks Footmen (20 s) do at 21.00. The engine finished all but the Footmen one
 * 0.1 s tick late: each adds 0.1 s float steps, and 600 x 0.1f sums to just under 60. */
#include "t_utils.h"

void unit_build(edict_t *self, uint32_t class_id); /* skills/s_train.c */

#define PFT_MAX_TICKS 3000 // server ticks; above the longest case here (140 s = 1400 ticks)

static const char pft_upgrade_slk[] =
    "ID;PWXL;N;E\n"
    "B;X8;Y2;D0\n"
    "C;X1;Y1;K\"upgradeid\"\n"
    "C;X2;K\"class\"\n"
    "C;X3;K\"maxlevel\"\n"
    "C;X4;K\"goldbase\"\n"
    "C;X5;K\"goldmod\"\n"
    "C;X6;K\"lumberbase\"\n"
    "C;X7;K\"lumbermod\"\n"
    "C;X8;K\"timebase\"\n"
    "C;X1;Y2;K\"Rhme\"\n"
    "C;X2;K\"melee\"\n"
    "C;X3;K3\n"
    "C;X4;K100\n"
    "C;X5;K75\n"
    "C;X6;K50\n"
    "C;X7;K125\n"
    "C;X8;K60\n"
    "E\n";

static void pft_stand(edict_t *ent) { (void)ent; }

static edict_t *pft_producer(uint32_t class_id) {
    gameClient_t *client = &game.clients[0];
    edict_t *producer;
    setup_test_world();
    producer = alloc_test_unit(class_id, 0, 0);
    producer->s.flags |= EF_BUILDING;
    producer->runtime.flags |= UNIT_BALANCE_BUILDING;
    producer->s.player = client->ps.number;
    producer->stand = pft_stand;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->connected = false;
    return producer;
}

/* Ticks of the producer's think until its first trainee (life `life`, `seconds` to train) stands finished. */
static uint32_t pft_train_ticks(uint32_t producer_id, uint32_t unit_id, float life, int32_t seconds) {
    edict_t *producer = pft_producer(producer_id), *first;
    static UnitBalance_t balance;
    unit_build(producer, unit_id);
    first = producer->build;
    T_NOT_NULL(first);
    if (!first) return 0;
    balance = *first->data.UnitBalance, balance.buildTime = seconds;
    first->data.UnitBalance = &balance;
    first->health.max_value = life;
    first->stand = unit_stand;
    for (uint32_t tick = 1; tick <= PFT_MAX_TICKS; tick++) {
        producer->currentmove->think(producer);
        if (producer->build != first) return tick;
    }
    return 0;
}

TEST(wc3_production_tick, a_town_halls_15_s_peasant_finishes_on_its_150th_tick) {
    T_EQ(pft_train_ticks(MAKEFOURCC('h','t','o','w'), MAKEFOURCC('h','p','e','a'), 220.0f, 15), 150u);
}

TEST(wc3_production_tick, a_barracks_20_s_footman_finishes_on_its_200th_tick) {
    T_EQ(pft_train_ticks(MAKEFOURCC('h','b','a','r'), MAKEFOURCC('h','f','o','o'), 420.0f, 20), 200u);
}

TEST(wc3_production_tick, a_60_s_research_finishes_on_its_600th_tick) {
    slkTestData_t *rows = parse_slk_string(pft_upgrade_slk), *old = G_SetSLKRows("UpgradeData", rows);
    edict_t *producer = pft_producer(MAKEFOURCC('h','b','l','a'));
    UnitProfile_t profile = { .researches = "Rhme" };
    uint32_t done = 0;

    producer->data.UnitProfile = &profile;
    T_ASSERT(G_QueueResearch(producer, MAKEFOURCC('R','h','m','e')));
    T_FEQ(G_GetResearch(producer->build)->duration, 60.0f, 0.001f);
    for (uint32_t tick = 1; tick <= PFT_MAX_TICKS && !done; tick++) {
        producer->currentmove->think(producer);
        if (!producer->build) done = tick;
    }
    T_EQ(done, 600u);
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
}

TEST(wc3_production_tick, a_140_s_structure_upgrade_finishes_on_its_1400th_tick) {
    edict_t *hall = pft_producer(MAKEFOURCC('h','t','o','w'));
    research_t *study = G_AddResearch(hall);
    uint32_t done = 0;

    study->upgrade = MAKEFOURCC('h','k','e','e');
    study->duration = 140.0f;
    T_ASSERT(G_BuildingUpgradeActive(hall));
    for (uint32_t tick = 1; tick <= PFT_MAX_TICKS && !done; tick++) {
        G_RunBuildingUpgradeFrame(hall);
        if (!G_BuildingUpgradeActive(hall)) done = tick;
    }
    T_EQ(done, 1400u);
}
#endif
