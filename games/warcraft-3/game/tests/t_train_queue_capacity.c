#ifdef BZ_TESTS
#include "t_utils.h"

/* Give the Footman both costs so an overflow must leave gold and lumber alone. */
static char const train_cap_balance[] =
    "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\n"
    "C;X4;K\"realHP\"\nC;X5;K\"bldtm\"\nC;X6;K\"fused\"\n"
    "C;Y2;X1;K\"hfoo\"\nC;X2;K135\nC;X3;K5\nC;X4;K420\nC;X5;K20\nC;X6;K2\nE\n";

/* Training refreshes the HUD even though this test has no server send buffer. */
static void train_cap_write(pfWriteType_t type, void const *value) { (void)type; (void)value; }
static void train_cap_unicast(edict_t *ent) { (void)ent; }

/* Stage 3 of input-queue.j sends eleven Footman orders before any training can finish. */
TEST(wc3_train_queue_capacity, barracks_refuses_extra_orders_until_a_slot_is_free) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    enum { capacity = 7, clicks = 11, gold = 3000, lumber = 1000, gold_cost = 135, lumber_cost = 5, food_cost = 2 };
    uint32_t const footman = MAKEFOURCC('h','f','o','o');
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    slkTestData_t *rows = parse_slk_string(train_cap_balance);
    slkTestData_t *old = G_SetSLKRows("UnitBalance", rows);
    edict_t *bar = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0, 0);
    edict_t *head = NULL;
    cstring_t train[] = { "button", "hfoo" };
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;

    gi.Write = train_cap_write;
    gi.unicast = train_cap_unicast;
    bar->data.UnitProfile = &profile;
    bar->s.player = client->ps.number;
    bar->s.flags |= EF_BUILDING;
    bar->runtime.flags |= UNIT_BALANCE_BUILDING;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = gold;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = lumber;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 18;
    G_SelectEntity(client, bar);

    for (int click = 1; click <= clicks; click++) {
        int const accepted = MIN(click, capacity);
        G_ClientCommand(clent, 2, train);
        if (click == 1) head = bar->build;
        T_NOT_NULL(head);
        T_EQ(bar->build, head);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], gold - accepted * gold_cost);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], lumber - accepted * lumber_cost);
        T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], food_cost);
        /* Tech count sees every spawned Footman, including any hidden trainee past the HUD limit. */
        T_EQ(G_GetPlayerTechCountValue(client, footman), accepted);
    }

    T_EQ(G_ProductionQueueCount(bar), capacity);
    edict_t *item = bar->build;
    for (int slot = 0; slot < capacity && item; slot++, item = item->build) {
        food_t const *food = G_GetFood(item);
        T_EQ(item->class_id, footman);
        T_ASSERT(G_UnitHasFlag(item, UNIT_FLAG_TRAINING));
        T_EQ(food ? food->used : 0, slot == 0 ? food_cost : 0);
    }
    T_NULL(item);

    G_ClientCommand(clent, 2, (cstring_t[]){ "button", STR_CmdCancel });
    T_EQ(G_ProductionQueueCount(bar), capacity - 1);
    T_EQ(G_GetPlayerTechCountValue(client, footman), capacity - 1);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], gold - (capacity - 1) * gold_cost);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], lumber - (capacity - 1) * lumber_cost);

    G_ClientCommand(clent, 2, train);
    T_EQ(bar->build, head);
    T_EQ(G_ProductionQueueCount(bar), capacity);
    T_EQ(G_GetPlayerTechCountValue(client, footman), capacity);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], gold - capacity * gold_cost);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], lumber - capacity * lumber_cost);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], food_cost);

    gi.Write = old_write;
    gi.unicast = old_unicast;
    reset_entities();
    free_slk_rows(G_SetSLKRows("UnitBalance", old));
    free_slk_rows(old);
    free_slk_rows(rows);
}
#endif
