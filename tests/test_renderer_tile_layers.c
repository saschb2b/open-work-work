/* Which ground layers a terrain cell draws (issue #911). 1.29.2 draws a cell's lowest ground as a full tile and every
 * other ground of its four corners only at the corners that hold it; a ground on none of the corners draws nothing.
 * Legend Of The Dragon's Dalaran checkerboard showed the difference: Grass (Xgsb, layer 6) sits between Round Tiles
 * (5) and Grass Trim (7), so the old ">= layer" mask drew Grass under every Grass Trim corner and joined the trim
 * diamonds into X-shaped arms, and Round Tiles covered the Square Tiles (4) corners it shares a cell with. Layer 0 is
 * the opaque, depth-writing base of the ground pass and covers every cell. Runs in test-renderer-model, which
 * compiles r_war3map_utils.c. */
#include "test.h"
#include "renderer/r_local.h"
#include "games/warcraft-3/renderer/w3m/r_war3map.h"

/* GetTileVertices' order: NE, NW, SE, SW. */
static void tile_corners(war3mapVertex_t mv[4], uint8_t ne, uint8_t nw, uint8_t se, uint8_t sw) {
    mv[0] = MAKE(war3mapVertex_t, .ground = ne), mv[1] = MAKE(war3mapVertex_t, .ground = nw);
    mv[2] = MAKE(war3mapVertex_t, .ground = se), mv[3] = MAKE(war3mapVertex_t, .ground = sw);
}

TEST(renderer_tile_layers, a_cell_draws_only_the_grounds_on_its_corners) {
    war3mapVertex_t mv[4];
    /* LOTD's checker rim: Square Tiles SW, Grass Trim SE, Round Tiles on the north edge (Xsqd 4, Xrtl 5, Xhdg 7). */
    tile_corners(mv, 5, 5, 7, 4);
    T_EQ(GetTile(mv, 0), 15); /* the base under every cell */
    FOR_LOOP(layer, 3) T_EQ(GetTile(mv, layer + 1), 0);
    T_EQ(GetTile(mv, 4), 15); /* the lowest ground is the whole cell */
    T_EQ(GetTile(mv, 5), 4 + 8); /* the north edge only, not the Grass Trim corner */
    T_EQ(GetTile(mv, 6), 0); /* Grass is on no corner */
    T_EQ(GetTile(mv, 7), 1);
    T_EQ(GetTile(mv, 8), 0);
    /* A diagonal pair keeps the separate corner cells (6 and 9) of its atlas. */
    tile_corners(mv, 5, 7, 7, 5);
    T_EQ(GetTile(mv, 5), 15);
    T_EQ(GetTile(mv, 6), 0);
    T_EQ(GetTile(mv, 7), 8 + 1);
    /* A cell of one ground draws its full tile over the base, whatever its index. */
    tile_corners(mv, 3, 3, 3, 3);
    FOR_LOOP(layer, 16) T_EQ(GetTile(mv, layer), layer == 0 || layer == 3 ? 15 : 0);
    /* Ground 0 on a corner is still drawn whole: it is the lowest ground there. */
    tile_corners(mv, 0, 2, 2, 2);
    T_EQ(GetTile(mv, 0), 15);
    T_EQ(GetTile(mv, 1), 0);
    T_EQ(GetTile(mv, 2), 8 + 1 + 2);
}
