#ifdef BZ_TESTS
/*
 * t_lan_hooks.c - what a LAN test of the engine (tests/test_map_launch_lan_loss.c) asks the running game. Its file sees
 * the engine's edict_t, not the game's.
 */
#include "../g_local.h"

void CM_SetupTestWorldBounds(box2_t const *bounds);
void G_TestLanWorld(void);
uint32_t G_TestLanUnit(uint32_t player);
uint32_t G_TestLanOrders(uint32_t number, vec2_t *points, uint32_t max);

/* The next map plays in its own world: reset_test_state leaves the game's one 512 by 384, where a far goal is cut. */
void G_TestLanWorld(void) { CM_SetupTestWorldBounds(NULL); }

/* The entity number of a player's first living unit; 0 for none. */
uint32_t G_TestLanUnit(uint32_t player) {
    FILTER_EDICTS(ent, ent->svflags & SVF_MONSTER && ent->s.player == player && !M_IsDead(ent)) return ent->s.number;
    return 0;
}

/* Where a unit goes: the walk it is on, then the orders waiting behind it. Returns how many it wrote. */
uint32_t G_TestLanOrders(uint32_t number, vec2_t *points, uint32_t max) {
    unitOrders_t const *orders = g_edicts[number].orders;
    uint32_t count = 0;
    if (count < max && g_edicts[number].goalentity) points[count++] = g_edicts[number].goalentity->s.origin2;
    for (uint32_t i = 0; count < max && orders && i < orders->queue.count; i++)
        points[count++] = orders->queue.entries[(orders->queue.head + i) % MAX_UNIT_ORDER_QUEUE].point;
    return count;
}
#endif
