#ifdef BZ_TESTS

/* A unit's current order survives a save (#1567). 1.29.2, measured with SaveGame and LoadGame on a flat map
 * (build/probe/savebuild.py, run saveord2): Footmen walking under a move to (2500,-600) and a patrol read 851986 and
 * 851991 from GetUnitCurrentOrder before the save and after the load, and kept walking; hold position and stop read
 * 0 both times. The engine kept the issued-order state in m_unit.c's own arrays, which no save wrote: after a load
 * every unit read 0. */

#include "test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define COS_FOOTMAN MAKEFOURCC('h', 'f', 'o', 'o')

TEST(wc3_current_order_save, a_walking_units_order_round_trips_a_save) {
    cstring_t filename = Test_TempPath("wc3-current-order-save.bin");
    vec2_t const goal = { 2500, -600 }, beat = { 2500, -800 };
    vec2_t point = { 0, 0 };
    edict_t *walker, *patrol;
    uint32_t a, b;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    walker = alloc_test_unit(COS_FOOTMAN, -1500, -600);
    patrol = alloc_test_unit(COS_FOOTMAN, -1500, -800);
    a = (uint32_t)(walker - g_edicts), b = (uint32_t)(patrol - g_edicts);
    T_ASSERT(unit_issueorder(walker, "move", &goal));
    T_ASSERT(unit_issueorder(patrol, "patrol", &beat));
    T_EQ(G_ScriptCurrentOrderId(walker), G_OrderId("move"));
    T_EQ(G_ScriptCurrentOrderId(patrol), (uint32_t)ORDER_ID_PATROLLING);
    T_ASSERT(WriteGame(filename));
    /* Other orders after the save, so only the load can bring the saved ones back. */
    T_ASSERT(unit_issueorder(walker, "move", &MAKE(vec2_t, 0, 0)));
    T_ASSERT(unit_issueorder(patrol, "move", &MAKE(vec2_t, 0, 0)));
    T_ASSERT(ReadGame(filename));
    walker = g_edicts + a, patrol = g_edicts + b;
    T_EQ(G_ScriptCurrentOrderId(walker), G_OrderId("move"));
    T_EQ(G_ScriptCurrentOrderId(patrol), (uint32_t)ORDER_ID_PATROLLING);
    T_ASSERT(G_GetIssuedOrderPoint(walker, &point));
    T_ASSERT(Vector2_distance(&point, &goal) < 0.01f);
    remove(filename);
}

#endif
