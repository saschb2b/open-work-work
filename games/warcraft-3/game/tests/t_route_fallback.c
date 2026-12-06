#ifdef BZ_TESTS
/*
 * A Move whose click lies in another static component walks to the closest point it can reach (Tranquil Paths:
 * a Peasant clicked onto a ramp that its terrain encloses stood still for good), and the synchronous flood that finds
 * that point must not corrupt the route field the frame-budgeted job is half-way through building (its movers then
 * followed a field rooted at the flooding unit, the wrong way).
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

#define RF_CELLS 128 // pathing cells per side; the pocket must lie beyond the bounded accelerator's 48-cell window
#define RF_CELL 32.0f // world units per pathing cell, as in Warcraft III
#define RF_NOWALK 2 // pathMapCell_t nowalk bit

static uint8_t rf_cells[RF_CELLS * RF_CELLS];

static vec2_t rf_at(float cx, float cy) { return MAKE(vec2_t, (cx + 0.5f) * RF_CELL, (cy + 0.5f) * RF_CELL); }

static void rf_world(void) {
    CM_SetupTestPathmap(RF_CELLS, RF_CELLS, rf_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {0, 0}, .max = {RF_CELLS * RF_CELL, RF_CELLS * RF_CELL}));
}

/* A walled pocket at cells 100..120 x 54..74 that nothing enters, and a wall at x 50 that hides it from a unit at
 * x 10, so the route to the closest reachable point is long and not a straight line. */
TEST(wc3_route_fallback, unreachable_far_click_walks_to_the_closest_reachable_point) {
    memset(rf_cells, 0, sizeof(rf_cells));
    for (int i = 0; i <= 20; i++) {
        rf_cells[(54 + i) * RF_CELLS + 100] = rf_cells[(54 + i) * RF_CELLS + 120] = RF_NOWALK;
        rf_cells[54 * RF_CELLS + 100 + i] = rf_cells[74 * RF_CELLS + 100 + i] = RF_NOWALK;
    }
    for (int y = 30; y <= 98; y++)
        rf_cells[y * RF_CELLS + 50] = RF_NOWALK;
    reset_entities();
    setup_test_world();
    rf_world();
    vec2_t const start = rf_at(10, 64), click = rf_at(110, 64);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'p', 'e', 'a'), start.x, start.y);
    vec2_t closest;
    T_ASSERT(CM_ClosestReachablePointForRadiusFlags(&start, &click, 16.0f, CM_PATHING_UNWALKABLE, &closest));
    T_ASSERT(Vector2_distance(&start, &closest) > 60 * RF_CELL); /* beyond the bounded accelerator's reach */
    unit->movetype = MOVETYPE_STEP, unit->stand = unit_stand, unit->collision = 16.0f;
    unit->unitinfo.MoveSpeed = 320.0f;
    gi.LinkEntity(unit);
    unit_stand(unit);
    order_move(unit, Waypoint_add(&click));
    edict_t *const waypoint = unit->goalentity;
    for (int frame = 0; frame < 600 && unit->currentmove->think; frame++) {
        unit->currentmove->think(unit);
        CM_ProcessPathJobs(4096);    }
    /* The order ends at the reachable point beside the pocket and leaves the clicked waypoint where it was. */
    T_FEQ(waypoint->s.origin2.x, click.x, 0.01f);
    T_ASSERT(Vector2_distance(&unit->s.origin2, &closest) < 2 * RF_CELL);
    T_STREQ(unit->currentmove->animation, "stand");
}

/* The closest-reachable flood runs synchronously; the field it interrupts must still lead to its own goal. */
TEST(wc3_route_fallback, closest_reachable_flood_keeps_a_half_built_field_for_its_goal) {
    memset(rf_cells, 0, sizeof(rf_cells));
    reset_entities();
    setup_test_world();
    rf_world();
    vec2_t const goal_at = rf_at(100, 100), other = rf_at(5, 5), probe = rf_at(40, 40);
    edict_t *goal = Waypoint_add(&goal_at);
    vec2_t closest;
    T_EQ(CM_RequestHeatmapForMoverFlags(NULL, goal, 0.0f, CM_PATHING_UNWALKABLE), 0);
    CM_ProcessPathJobs(64);
    T_ASSERT(CM_ClosestReachablePointForRadiusFlags(&other, &other, 0.0f, CM_PATHING_UNWALKABLE, &closest));
    uint32_t gen = 0;
    for (int i = 0; i < 64 && !gen; i++) {
        CM_ProcessPathJobs(4096);
        gen = CM_RequestHeatmapForMoverFlags(NULL, goal, 0.0f, CM_PATHING_UNWALKABLE);
    }
    T_ASSERT(gen != 0);
    vec2_t const dir = get_flow_direction(gen, probe.x, probe.y);
    T_ASSERT(dir.x > 0.1f && dir.y > 0.1f);
    T_ASSERT(CM_FlowCanReach(gen, other.x, other.y));
}
#endif
