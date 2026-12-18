/* The ground point under the pointer (issue #2769). With the camera on a multiple of 128 the middle column of the
 * screen looks exactly along a terrain tile's edge. Rounding put the hit a hair outside both tiles that share the
 * edge, so no ground was found there: the building ghost vanished and a click on that column did nothing.
 * 1.29.2 draws the ghost there. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"
#include "games/warcraft-3/renderer/w3m/r_war3map.h"
#include "test_renderer_boundary_tiles.h"

extern bool _W3M_TraceLine(line3_t const *gline, vec3_t *output);

/* 64x64 tiles from (-4096, -4096), uneven as Lost Temple's start locations are. */
static void rgt_map(war3map_t *map) {
    int32_t const margins[4] = { 6, 6, 4, 8 };
    *map = (war3map_t){ .width = 65, .height = 65, .center = { -4096, -4096 } };
    rbt_tiles(map, margins);
    war3mapVertex_t *const vertices = map->vertices;
    FOR_LOOP(i, 65 * 65) vertices[i].accurate_height = (uint16_t)(0x2000 + (i * 37u) % 41u);
    tr.world = map;
}

TEST(renderer_ground_trace, lines_along_tile_edges_find_the_ground) {
    struct render_globals saved = tr;
    war3map_t map;
    uint32_t missed = 0;
    rgt_map(&map);
    float const ground = GetWar3MapVertexHeight(map.vertices);
    /* The game camera's sight line down the middle of the screen over x = 1280: its ends are off the edge by what the
     * inverse view matrix leaves (1280.00012 and 1280.00061 in the game), here on either side. */
    FOR_LOOP(column, 20) FOR_LOOP(row, 60) FOR_LOOP(near_off, 5) FOR_LOOP(far_off, 5) {
        float const x = (column - 10.0f) * 128.0f, y = (row - 30.0f) * 64.0f + 27.0f, step = 1.0f / 4096;
        line3_t const line = { { x + (near_off - 2.0f) * step, y - 854.0f, ground + 1227.0f },
                               { x + (far_off - 2.0f) * step, y + 1890.0f, ground - 2716.0f } };
        vec3_t hit;
        if (!_W3M_TraceLine(&line, &hit)) {
            missed++;
            continue;
        }
        T_FEQ(hit.x, x, 0.1f);
        T_FEQ(hit.y, y, 10.0f);
    }
    T_EQ(missed, 0u);
    tr = saved;
}

TEST(renderer_ground_trace, lines_past_the_map_find_nothing) {
    struct render_globals saved = tr;
    war3map_t map;
    vec3_t hit;
    rgt_map(&map);
    float const ground = GetWar3MapVertexHeight(map.vertices);
    line3_t const beside = { { 4200, -900, ground + 1300 }, { 4200, 1800, ground - 2600 } };
    line3_t const above = { { 0, -900, ground + 1300 }, { 0, 2000, ground + 600 } };
    T_ASSERT(!_W3M_TraceLine(&beside, &hit));
    T_ASSERT(!_W3M_TraceLine(&above, &hit));
    tr = saved;
}
