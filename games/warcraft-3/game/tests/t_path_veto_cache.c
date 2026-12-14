#ifdef BZ_TESTS
/*
 * t_path_veto_cache.c — the bounded search asks a caller's veto (CM_FindBoundedPathWithBlockers' `blocked`, the idle
 * bodies a walker steers round) once per cell centre (#1270).
 *
 * At 2,000 units the entity pass spent four fifths of its time in this search: every expanded cell asked the veto for
 * each of its eight neighbours, the two side cells of each diagonal and the neighbour's centre again as the last
 * sample of the edge, so one centre was asked up to a dozen times against up to 64 bodies. The answer cannot change
 * within one search, so the search keeps it per cell.
 */

#include "test.h"
#include "../g_local.h"

void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);

#define PVC_CELLS 32 // pathing cells per side; a power of two keeps the test map's cell centres exact (x + 0.5)

/* How often the veto saw each cell centre, and one body off the walker's line so the search runs with a veto. */
typedef struct {
    uint32_t asked[PVC_CELLS * PVC_CELLS];
    uint32_t calls;
    vec2_t body;
    float radius;
} pvcVeto_t;

static bool pvc_blocked(vec2_t const *point, void *opaque) {
    pvcVeto_t *veto = opaque;
    float const fx = point->x - 0.5f, fy = point->y - 0.5f;
    veto->calls++;
    if (fx == floorf(fx) && fy == floorf(fy) && fx >= 0 && fy >= 0 && fx < PVC_CELLS && fy < PVC_CELLS)
        veto->asked[(int)fy * PVC_CELLS + (int)fx]++;
    return Vector2_distance(point, &veto->body) < veto->radius;
}

TEST(wc3_path_veto_cache, bounded_search_asks_each_cell_centre_once) {
    static uint8_t cells[PVC_CELLS * PVC_CELLS];
    static pvcVeto_t veto;
    /* Neither end is a cell centre, so the route's own segment samples never land on one: what is counted is the
     * search's asking. */
    vec2_t from = {2.25f, 8.5f}, target = {29.25f, 8.5f}, points[16];
    pathAccelParams_t params = { &from, &target, 0.0f, CM_PATHING_UNWALKABLE };
    cmRoutePath_t result;
    uint32_t most = 0;
    memset(cells, 0, sizeof(cells));
    memset(&veto, 0, sizeof(veto));
    veto.body = (vec2_t){ 16.5f, 20.5f }, veto.radius = 1.5f;
    setup_test_pathmap(PVC_CELLS, PVC_CELLS, cells);
    T_ASSERT(CM_FindBoundedPathWithBlockers(&params, points, 16, &result, pvc_blocked, &veto));
    T_EQ(result.status, CM_ROUTE_COMPLETE);
    T_EQ(result.count, 1);
    T_FEQ(Vector2_distance(&points[0], &target), 0.0f, 0.001f);
    FOR_LOOP(i, PVC_CELLS * PVC_CELLS) most = MAX(most, veto.asked[i]);
    T_ASSERT(veto.calls > 0);
    T_EQ(most, 1);
}

/* The kept answer is the veto's: a body on the line still turns the route, and a second search asks again. */
TEST(wc3_path_veto_cache, kept_answers_do_not_outlive_their_search) {
    static uint8_t cells[PVC_CELLS * PVC_CELLS];
    static pvcVeto_t veto;
    vec2_t from = {2.25f, 8.5f}, target = {29.25f, 8.5f}, points[16];
    pathAccelParams_t params = { &from, &target, 0.0f, CM_PATHING_UNWALKABLE };
    cmRoutePath_t result;
    memset(cells, 0, sizeof(cells));
    memset(&veto, 0, sizeof(veto));
    veto.body = (vec2_t){ 16.5f, 20.5f }, veto.radius = 1.5f;
    setup_test_pathmap(PVC_CELLS, PVC_CELLS, cells);
    T_ASSERT(CM_FindBoundedPathWithBlockers(&params, points, 16, &result, pvc_blocked, &veto));
    T_EQ(result.count, 1);
    veto.body = (vec2_t){ 16.5f, 8.5f };
    T_ASSERT(CM_FindBoundedPathWithBlockers(&params, points, 16, &result, pvc_blocked, &veto));
    T_EQ(result.status, CM_ROUTE_COMPLETE);
    T_ASSERT(result.count >= 2);
    FOR_LOOP(i, result.count) T_ASSERT(!pvc_blocked(&points[i], &veto));
}

#endif
