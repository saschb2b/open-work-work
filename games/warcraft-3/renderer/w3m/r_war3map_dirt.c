/* r_war3map_dirt.c — the ground Blight has turned to dirt for good (#3092). The server decides which corners that are
 * and sends them with the Blight mask (WC3_IsDirtCorner). The drawn ground takes the map's dirt there and its segments
 * are baked anew, as after an edit of the map (R_W3EmitChangedTerrain). A corner keeps its variance, and a cliff paints
 * its own ground tile over the dirt as over any other. */
#include "r_war3map.h"
#include "renderer/r_game.h"

/* What the drawn ground shows now: one byte a map vertex, made with a map's first dirt and gone with the map. */
static struct {
    uint8_t *turned;
    uint32_t generation; /* the mask's when it was read last */
    uint8_t tile; /* the dirt's number among the map's ground tiles */
} w3_dirt = { .generation = ~0u };

static int32_t R_BlightPriority(uint32_t tile) {
    w3TerrainArt_t const *row = R_TerrainArt(tile);
    return row->id ? row->blightPri : INT32_MAX;
}

void R_W3ClearDirt(void) {
    SAFE_DELETE(w3_dirt.turned, ri.MemFree);
    w3_dirt.generation = ~0u;
}

/* The ground tile a vertex is drawn with: the map's own, or the dirt. */
uint8_t R_W3DirtGround(uint32_t vertex, uint8_t authored) {
    return w3_dirt.turned && w3_dirt.turned[vertex] ? w3_dirt.tile : authored;
}

/* Takes a new mask's dirt over, both ways, as a replay can go back before the Blight. Hands every vertex that changed
 * to changed and tells whether there was one. */
bool R_W3TurnDirt(war3map_t const *map, terrainMask_t const *mask, w3VertexChanged_t changed) {
    uint32_t const per = WC3_MaskCellsPerTile(mask);
    bool any = false;
    uint32_t dirt;
    int x0, y0;
    if (!map || !per || w3_dirt.generation == mask->generation) return false;
    w3_dirt.generation = mask->generation;
    dirt = WC3_BlightDirt(map->grounds, map->num_grounds, R_BlightPriority);
    if (dirt == map->num_grounds) return false;
    w3_dirt.tile = (uint8_t)dirt;
    x0 = (int)lroundf((mask->origin.x - map->center.x) / TILE_SIZE);
    y0 = (int)lroundf((mask->origin.y - map->center.y) / TILE_SIZE);
    FOR_LOOP(cy, mask->height / per) FOR_LOOP(cx, mask->width / per) {
        int const x = x0 + (int)cx, y = y0 + (int)cy;
        bool const is = WC3_IsDirtCorner(mask, cx, cy);
        if ((!is && !w3_dirt.turned) || x < 0 || y < 0 || x >= (int)map->width || y >= (int)map->height) continue;
        if (!w3_dirt.turned) {
            w3_dirt.turned = ri.MemAlloc((long)(map->width * map->height));
            if (!w3_dirt.turned) {
                fprintf(stderr, "WC3 renderer: no memory for the dirt of %ux%u corners\n",
                        (unsigned)map->width, (unsigned)map->height);
                return false;
            }
            memset(w3_dirt.turned, 0, map->width * map->height);
        }
        if (w3_dirt.turned[x + y * map->width] == is) continue;
        w3_dirt.turned[x + y * map->width] = is, any = true;
        changed(map, (uint32_t)x, (uint32_t)y);
    }
    return any;
}
