#ifdef BZ_TESTS
#include "t_utils.h"

void G_ResetTestSelectionChecks(void);
uint32_t G_GetTestSelectionChecks(void);

/* A map can set every player's resources in a trigger. Only an allied controller may need a card refresh. */
TEST(wc3_command_invalidation, only_scan_possible_controllers_once) {
    gameClient_t *owner = &game.clients[0], *viewer = &game.clients[1];
    edict_t *unit;
    reset_entities();
    setup_test_world();
    G_SetClientConnected(&g_edicts[1], true);
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    unit->s.player = owner->ps.number;
    G_SelectEntity(viewer, unit);
    G_SetPlayerAlliance(&viewer->ps, &owner->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&viewer->ps, &owner->ps, ALLIANCE_SHARED_CONTROL, true);
    viewer->commands_dirty = false;
    G_ResetTestSelectionChecks();
    G_InvalidateCommands(owner);
    T_ASSERT(!viewer->commands_dirty);
    T_EQ(G_GetTestSelectionChecks(), 0);

    G_SetPlayerAlliance(&owner->ps, &viewer->ps, ALLIANCE_SHARED_ADVANCED_CONTROL, true);
    viewer->commands_dirty = false;
    G_InvalidateCommands(owner);
    T_ASSERT(viewer->commands_dirty);
    G_ResetTestSelectionChecks();
    G_InvalidateCommands(owner);
    T_EQ(G_GetTestSelectionChecks(), 0);
}
#endif
