/* The Plunder Isle order probes start west of the fixture's usual bounds. Keep their open lane and
 * the tree line around (-998,426) so both reachable and blocked orders can run at either time. */
#ifndef BZ_TEST_GUARD_TERRAIN_H
#define BZ_TEST_GUARD_TERRAIN_H
#include "../g_local.h"

void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

static void guard_terrain(void) {
    enum { SIDE = 128 };
    static uint8_t cells[SIDE * SIDE];
    for (int y = 76; y < 84; ++y)
        for (int x = 32; x < 36; ++x)
            cells[y * SIDE + x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-2048, -2048}, .max = {2048, 2048}));
}
#endif
