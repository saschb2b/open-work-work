#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void CM_SetupTestWorldBounds(box2_t const *bounds);
void G_InitCameraBounds(mapInfo_t const *mapinfo);

static char initial_area[MAX_PATHLEN];

static void capture_initial_area(uint32_t index, cstring_t value) {
    if (index == CS_MINIMAP_WORLD)
        snprintf(initial_area, sizeof(initial_area), "%s", value);
}

TEST(wc3_minimap_bounds, initial_script_reads_zero_bounds_and_keeps_margins) {
    void (*saved)(uint32_t, cstring_t) = gi.configstring;
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    char *script = map->mapscript;
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -3328, -3584 }, .max = { 3328, 3072 }));
    map->cameraBounds = (mapCameraBounds_t){
        .bounds = { -2816,-3328, 2816,2816, -2816,2816, 2816,-3328 },
    };
    gi.configstring = capture_initial_area;
    map->mapscript = NULL;
    G_InitCameraBounds(map);
    T_STREQ(initial_area, "default");
    map->mapscript = "function main takes nothing returns nothing\ncall InitBlizzard()\nendfunction\n";
    G_InitCameraBounds(map);
    T_FEQ(level.camera_bounds.min.x, 0, 0.001f);
    T_FEQ(level.camera_bounds.max.y, 0, 0.001f);
    T_STREQ(initial_area, "-512 -256 1024 512");
    G_SetCameraBounds(map->cameraBounds.bounds);
    T_STREQ(initial_area, "default");
    map->mapscript = script;
    gi.configstring = saved;
}
#endif
