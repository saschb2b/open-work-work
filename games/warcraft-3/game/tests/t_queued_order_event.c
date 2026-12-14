#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

/* #1988: 1.29.2 fires a Shift-queued order's issued-order event when the queued entry starts, not at the click
 * (tools/parity/probes/issue-queue.j with issue-queue-driver.py). A Peasant's second Farm, Shift-clicked at 4.2 s
 * while it walked to the first, fired its point-order event at 47.01, when the first Farm was done and it set off; a
 * Footman's two Shift-queued moves fired at 32.64 and 35.85, as each leg began. Its current order meanwhile read the
 * running order. The engine fired every queued order's event at the click. */

static edict_t *qoe_unit(uint32_t class_id) {
    gameClient_t *client = &game.clients[0];
    static UnitProfile_t profile = { .builds = "hbar" };
    edict_t *unit = alloc_test_unit(class_id, -128.0f, -128.0f);

    unit->data.UnitProfile = &profile;
    unit->s.player = client->ps.number;
    unit->svflags |= SVF_MONSTER;
    unit->movetype = MOVETYPE_STEP;
    unit->stand = unit_stand;
    unit->think = monster_think;
    unit->unitinfo.MoveSpeed = 300;
    unit->collision = 16.0f;
    gi.LinkEntity(unit);
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 100;
    return unit;
}

/* The issued point-order events queued since the last call, the last one's order id in *id; empties the queue. */
static uint32_t qoe_events(uint32_t *id) {
    uint32_t count = 0;
    for (uint32_t i = level.events.read; i < level.events.write; i++) {
        gameEvent_t const *evt = G_QueuedEvent(i);
        if (evt->type != EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER) continue;
        count++;
        if (id) *id = (uint32_t)evt->value;
    }
    level.events.read = level.events.write;
    return count;
}

TEST(wc3_queued_order_event, a_shift_queued_move_fires_its_event_when_it_starts) {
    vec2_t first = { 900.0f, -128.0f }, second = { 900.0f, 700.0f };
    uint32_t id = 0;
    edict_t *unit;

    setup_test_world();
    unit = qoe_unit(MAKEFOURCC('h', 'f', 'o', 'o'));
    unit_stand(unit);
    qoe_events(NULL);
    T_ASSERT(G_IssueUnitPointOrder(unit, "move", &first, false, 0, 0.0f));
    T_EQ(qoe_events(&id), 1u);
    T_ASSERT(G_IssueUnitPointOrder(unit, "smart", &second, true, 0, 0.0f));
    T_EQ(qoe_events(NULL), 0u);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    T_ASSERT(G_UnitStartNextQueuedOrder(unit));
    T_EQ(qoe_events(&id), 1u);
    T_EQ(id, G_OrderId("smart"));
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("smart"));
}

TEST(wc3_queued_order_event, a_shift_queued_build_fires_its_event_when_it_starts) {
    uint32_t const barracks = MAKEFOURCC('h', 'b', 'a', 'r');
    vec2_t first = { 512.0f, 64.0f }, second = { 512.0f, 640.0f };
    uint32_t id = 0;
    edict_t *worker;

    setup_test_world();
    worker = qoe_unit(MAKEFOURCC('h', 'p', 'e', 'a'));
    qoe_events(NULL);
    T_ASSERT(G_IssueUnitBuildOrder(worker, barracks, &first, false, 0));
    T_EQ(qoe_events(NULL), 1u);
    T_ASSERT(G_IssueUnitBuildOrder(worker, barracks, &second, true, 0));
    T_EQ(qoe_events(NULL), 0u);
    T_EQ(G_UnitQueuedOrderCount(worker), 1u);
    G_ClearBuildPreview(worker);
    T_ASSERT(G_UnitStartNextQueuedOrder(worker));
    T_EQ(qoe_events(&id), 1u);
    T_EQ(id, barracks);
    T_EQ(worker->orders->build_project, barracks);
}
#endif
