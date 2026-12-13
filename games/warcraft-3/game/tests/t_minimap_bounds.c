#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void CM_SetupTestWorldBounds(box2_t const *bounds);
bool run_test_jass(cstring_t src);

static char area[MAX_PATHLEN];

static void capture_area(uint32_t index, cstring_t value) {
    if (index != CS_MINIMAP_WORLD) return;
    snprintf(area, sizeof(area), "%s", value);
}

/* Borderlands, minimap-bounds.j (#1106). The playable edges lie 512 beyond the camera in x and 256
 * in y. After each SetCameraBounds the new limits retain those insets, even outside the terrain. */
TEST(wc3_minimap_bounds, publish_scripted_area_and_clear_on_reset) {
    void (*saved)(uint32_t, cstring_t) = gi.configstring;
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -4480, -4480 }, .max = { 4480, 4480 }));
    map->cameraBounds = (mapCameraBounds_t){
        .bounds = { -3968,-4224, 3968,4224, -3968,4224, 3968,-4224 },
    };
    gi.configstring = capture_area;
    area[0] = 0;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetCameraBounds(-6000,-6000,6000,6000,-6000,6000,6000,-6000)\n"
        "endfunction\n"));
    T_STREQ(area, "-6512 -6256 13024 12512");
    G_SetCameraBounds((float[]){ -2400,-1600, 4000,2400, -2400,2400, 4000,-1600 });
    T_STREQ(area, "-2912 -1856 7424 4512");
    G_SetCameraBounds(map->cameraBounds.bounds);
    /* Empty strings are skipped by SV_QueuePendingConfigStrings, so a live reset must be explicit. */
    T_STREQ(area, "default");
    gi.configstring = saved;
}
#endif
