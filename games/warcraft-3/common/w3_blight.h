#ifndef W3_BLIGHT_H
#define W3_BLIGHT_H

#include "common/common.h"
#include "games/warcraft-3/common/terrain.h"
#include "games/warcraft-3/common/war3map_vertices.h"

/* Which terrain corners 1.29.2 shows Blight on (Warcraft III.exe 0x732260), measured over all of Lost Temple in
 * tools/parity/probes/blight-refused.j (#3092): the corner's ground tile can be built on, which its caller asks, and it
 * stands neither under water nor at a cliff. IsPointBlighted asks nothing of the kind. */

/* 0x782cc0: whether corner (x, y) stands at a cliff. Of the cells round it, those with a ramp's middle corner decide
 * alone: one with a single R (S counts for two) is a ramp's side. Without them a cell whose layers differ does. */
static inline bool W3_CliffCorner(w3eGrid_t const *g, int x, int y) {
    bool ramp = false, cliff = false;
    FOR_LOOP(i, 4) {
        int const cx = x - (int)(i & 1), cy = y - (int)(i >> 1);
        uint32_t middles = 0;
        if (cx < 0 || cy < 0 || cx + 1 >= (int)g->width || cy + 1 >= (int)g->height) continue;
        w3eWindow_t const w = W3E_GridWindow(g, cx, cy);
        FOR_LOOP(k, 4) {
            int const c = 1 + (int)(k & 1), r = 1 + (int)(k >> 1);
            char const letter = w.v[r][c].ramp ? W3E_RampLetter(&w, c, r) : 'A';
            middles += letter == 'R' ? 1 : letter == 'S' ? 2 : 0;
            cliff |= w.v[r][c].level != w.v[1][1].level;
        }
        if (middles == 1) return true;
        ramp |= middles > 0;
    }
    return !ramp && cliff;
}

/* 0x74be30: whether water stands over corner (x, y), a ramp's low end lifted as it is drawn. water is the tileset's
 * Water.slk height in tiles. */
static inline bool W3_DrownedCorner(w3eGrid_t const *g, float water, int x, int y) {
    w3eWindow_t const w = W3E_GridWindow(g, x, y);
    war3mapVertex_t const *v = &w.v[1][1];
    war3mapVertex_t const *const side[4] = { W3E_At(&w, 0, 1), W3E_At(&w, 2, 1), W3E_At(&w, 1, 0), W3E_At(&w, 1, 2) };
    float const lift = W3E_RampMidpoint(v, side) ? TILE_SIZE / 2 : 0;
    float const ground = DECODE_HEIGHT((float)v->accurate_height) + v->level * TILE_SIZE - HEIGHT_COR + lift;
    return v->water && W3_WaterSurfaceHeight(v->waterlevel, water) > ground;
}

#endif
