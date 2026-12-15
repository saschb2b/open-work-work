#ifndef TEST_RENDERER_BOUNDARY_TILES_H
#define TEST_RENDERER_BOUNDARY_TILES_H

#include "common/common.h"

/* A flat World Editor border. The last row and column of vertices do not start tiles. */
static void rbt_tiles(war3map_t *map, int32_t const margins[4]) {
    static war3mapVertex_t vertices[193 * 97]; /* largest fixture, Booty Bay */
    int const cols = (int)map->width - 1, rows = (int)map->height - 1;
    memset(vertices, 0, sizeof(vertices));
    map->vertices = vertices;
    for (int y = 0; y < rows; y++)
        for (int x = 0; x < cols; x++)
            vertices[y * map->width + x].mapedge = x < margins[0] || x >= cols - margins[1] ||
                                                   y < margins[2] || y >= rows - margins[3];
}

#endif
