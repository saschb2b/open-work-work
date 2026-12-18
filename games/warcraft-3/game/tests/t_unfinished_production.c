#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

TEST(wc3_building, scripted_training_waits_for_construction) {
    gameClient_t *client = &game.clients[0];
    edict_t *base = alloc_test_unit(MAKEFOURCC('h','C','0','3'), 0, 0);
    uint32_t const trooper = MAKEFOURCC('z','C','0','2');
    UnitProfile_t profile = { .trains = "zC02" };

    base->data.UnitProfile = &profile;
    base->s.player = client->ps.number;
    G_AddConstruction(base);
    T_EQ(G_GetTrainCommandState(client, base, trooper, NULL, 0), BUILD_COMMAND_DISABLED);
    T_ASSERT(!G_IssueImmediateOrderById(base, trooper));
    T_EQ(G_ProductionQueueCount(base), 0);

    G_FreeConstruction(base);
    T_EQ(G_GetTrainCommandState(client, base, trooper, NULL, 0), BUILD_COMMAND_AVAILABLE);
    T_ASSERT(G_IssueImmediateOrderById(base, trooper));
    T_EQ(G_ProductionQueueCount(base), 1);
}
#endif
