#ifdef BZ_TESTS
/* #1678: 1.29.2 fires EVENT_PLAYER_UNIT_TRAIN_START / RESEARCH_START for the queued item that starts, and for each
 * later item when the one before it finishes (tools/parity/probes/econ-production.j: three Footmen queued at 1 s give
 * train-start at 1.00, 21.00 and 41.00; Rhme then Rhar give research-start at 1.00 and 61.00). The engine published
 * the start of every item as it was queued. */
#include "t_utils.h"

void unit_build(edict_t *self, uint32_t class_id); /* skills/s_train.c */

static const char pse_upgrade_slk[] =
    "ID;PWXL;N;E\n"
    "B;X8;Y3;D0\n"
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
    "C;X1;Y3;K\"Rhar\"\n"
    "C;X2;K\"armor\"\n"
    "C;X3;K3\n"
    "C;X4;K125\n"
    "C;X5;K75\n"
    "C;X6;K50\n"
    "C;X7;K175\n"
    "C;X8;K60\n"
    "E\n";

static void pse_stand(edict_t *ent) { (void)ent; }

/* The start events (player and unit) queued since `from`: their count, and the last one's source and value. */
static uint32_t pse_starts(uint32_t from, EVENTTYPE type, edict_t **source, int32_t *value) {
    uint32_t n = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->type != type) continue;
        n++;
        if (source) *source = evt->source;
        if (value) *value = evt->value;
    }
    return n;
}

static edict_t *pse_producer(uint32_t class_id) {
    gameClient_t *client = &game.clients[0];
    edict_t *producer;
    setup_test_world();
    producer = alloc_test_unit(class_id, 0, 0);
    producer->s.flags |= EF_BUILDING;
    producer->runtime.flags |= UNIT_BALANCE_BUILDING;
    producer->s.player = client->ps.number;
    producer->stand = pse_stand;
    memset(client->tech, 0, sizeof(client->tech));
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    client->connected = false; /* no HUD or sound in this event contract test */
    level.events.read = level.events.write = 0;
    return producer;
}

TEST(wc3_production, train_start_fires_when_each_queued_unit_starts) {
    edict_t *producer = pse_producer(MAKEFOURCC('h','b','a','r'));
    edict_t *first, *second, *source = NULL;
    uint32_t mark;

    FOR_LOOP(i, 3) unit_build(producer, MAKEFOURCC('h','f','o','o'));
    first = producer->build;
    T_NOT_NULL(first);
    second = first->build;
    T_NOT_NULL(second);
    first->health.max_value = 420; /* the fixture's Footman row has no life; a trainee finishes at full life */
    first->stand = unit_stand;
    T_EQ(pse_starts(0, EVENT_PLAYER_UNIT_TRAIN_START, &source, NULL), 1);
    T_EQ(pse_starts(0, EVENT_UNIT_TRAIN_START, NULL, NULL), 1);
    T_ASSERT(source == first);

    mark = level.events.write;
    first->health.value = first->health.max_value;
    producer->currentmove->think(producer);
    T_ASSERT(producer->build == second);
    T_EQ(pse_starts(mark, EVENT_PLAYER_UNIT_TRAIN_FINISH, NULL, NULL), 1);
    T_EQ(pse_starts(mark, EVENT_PLAYER_UNIT_TRAIN_START, &source, NULL), 1);
    T_EQ(pse_starts(mark, EVENT_UNIT_TRAIN_START, NULL, NULL), 1);
    T_ASSERT(source == second);
}

TEST(wc3_production, research_start_fires_when_each_queued_research_starts) {
    slkTestData_t *rows = parse_slk_string(pse_upgrade_slk);
    slkTestData_t *old = G_SetSLKRows("UpgradeData", rows);
    edict_t *producer = pse_producer(MAKEFOURCC('h','b','l','a'));
    UnitProfile_t profile = { .researches = "Rhme,Rhar" };
    int32_t value = 0;
    uint32_t mark;

    producer->data.UnitProfile = &profile;
    T_ASSERT(G_QueueResearch(producer, MAKEFOURCC('R','h','m','e')));
    T_ASSERT(G_QueueResearch(producer, MAKEFOURCC('R','h','a','r')));
    T_EQ(pse_starts(0, EVENT_PLAYER_UNIT_RESEARCH_START, NULL, &value), 1);
    T_EQ(pse_starts(0, EVENT_UNIT_RESEARCH_START, NULL, NULL), 1);
    T_EQ((uint32_t)value, MAKEFOURCC('R','h','m','e'));

    mark = level.events.write;
    G_GetResearch(producer->build)->duration = 0.0f;
    producer->currentmove->think(producer);
    T_EQ(pse_starts(mark, EVENT_PLAYER_UNIT_RESEARCH_FINISH, NULL, NULL), 1);
    T_EQ(pse_starts(mark, EVENT_PLAYER_UNIT_RESEARCH_START, NULL, &value), 1);
    T_EQ(pse_starts(mark, EVENT_UNIT_RESEARCH_START, NULL, NULL), 1);
    T_EQ((uint32_t)value, MAKEFOURCC('R','h','a','r'));

    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
}
#endif
