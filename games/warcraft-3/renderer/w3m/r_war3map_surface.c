/*
 * r_war3map_surface.c - splats that lie on the water: the second copy of a shadow (#3130) and the pictures that a script
 * puts on the surface (#3164). The ground's own splats are in r_war3map_ground.c.
 */
#include "r_splat.h"

/* The shadows of this view that reach over water, laid on its surface once it is drawn. Values, not the caller's
 * pointers: the rectangles live on the stack of the pass that lays them on the ground. */
typedef struct {
    vec2_t mins, maxs, uv_mins, uv_maxs;
    texture_t const *texture;
    splat_shader_t *shader;
    color32_t color;
} waterSplat_t;
static waterSplat_t *water_splats;
static uint32_t num_water_splats, max_water_splats;

void R_ResetWaterSplats(void) {
    SAFE_DELETE(water_splats, ri.MemFree);
    num_water_splats = max_water_splats = 0;
}

/* The cells under a rectangle, clamped to the map: x0 to x1 and y0 to y1, both ends excluded at the top. */
typedef struct { int x0, y0, x1, y1; } splatCells_t;

static splatCells_t R_SplatCells(vec2_t const *mins, vec2_t const *maxs) {
    war3map_t const *map = tr.world;
    return (splatCells_t){
        .x0 = MAX(0, (int)floorf((mins->x - map->center.x) / TILE_SIZE)),
        .y0 = MAX(0, (int)floorf((mins->y - map->center.y) / TILE_SIZE)),
        .x1 = MIN((int)map->width - 1, (int)ceilf((maxs->x - map->center.x) / TILE_SIZE)),
        .y1 = MIN((int)map->height - 1, (int)ceilf((maxs->y - map->center.y) / TILE_SIZE)),
    };
}

/* Fix (#3130): shadows lay on the bed alone, so deep water hid them. 1.29.2 draws a shadow on the ground and a second
 * time on the surface, there as strong as the water is opaque: in shallow water the one on the bed still shows, over deep
 * water only the one on the surface does (input-water-depths.j). */
void R_LaySplatOnWater(rectSplatParams_t const *params) {
    if (!tr.world || (tr.viewDef.rdflags & RDF_NOWORLDMODEL)) return;
    splatCells_t const at = R_SplatCells(params->mins, params->maxs);
    bool wet = false;
    for (int y = at.y0; y < at.y1 && !wet; y++) for (int x = at.x0; x < at.x1 && !wet; x++) wet = R_CellHasWater(tr.world, x, y);
    if (!wet) return;
    if (num_water_splats == max_water_splats) {
        uint32_t const room = MAX(64, max_water_splats * 2);
        waterSplat_t *grown = ri.MemAlloc(room * sizeof(*grown));
        if (!grown) { fprintf(stderr, "WC3 renderer: no memory for %u shadows on water\n", room); return; }
        if (water_splats) memcpy(grown, water_splats, num_water_splats * sizeof(*grown)), ri.MemFree(water_splats);
        water_splats = grown, max_water_splats = room;
    }
    water_splats[num_water_splats++] = (waterSplat_t){ .mins = *params->mins, .maxs = *params->maxs,
        .uv_mins = *params->uv_mins, .uv_maxs = *params->uv_maxs, .texture = params->texture, .shader = params->shader,
        .color = params->color };
}

void R_DrawSplatsOnWater(void) {
    if (!num_water_splats) return;
    R_BeginSplatBatch(water_splats->shader);
    FOR_LOOP(i, num_water_splats) {
        waterSplat_t const *splat = water_splats + i;
        R_AddRectSplatUV(&MAKE(rectSplatParams_t, .mins = &splat->mins, .maxs = &splat->maxs, .uv_mins = &splat->uv_mins,
            .uv_maxs = &splat->uv_maxs, .texture = splat->texture, .shader = splat->shader, .color = splat->color,
            .over = SPLAT_OVER_WATER));
    }
    R_EndSplatBatch();
    num_water_splats = 0;
}

/* A cell with water: its corners on the surface. Where the ground comes out of the water a splat over both is on the
 * ground, in full. */
static void R_EmitSurfaceCell(rectSplatParams_t const *params, splatTileParams_t const *cell, bool ground) {
    vec3_t p[4];
    color32_t opaque[4];
    R_WaterTileCorners(cell->map, cell->x, cell->y, p, opaque);
    if (params->over != SPLAT_OVER_WATER) FOR_LOOP(i, 4) {
        float const land = R_GetVertexPosition(cell->map, cell->x + (i == 1 || i == 2), cell->y + (i > 1), true).z;
        bool const dry = land >= p[i].z;
        if (dry || params->over == SPLAT_OVER_SURFACE) opaque[i].a = 255;
        if (dry && ground) p[i].z = land;
    }
    R_EmitSplatCorners(cell, params->maxs, p, opaque);
}

/* The cells of a splat that lies on the water where there is some (splatOver_t). A cliff has a mesh of its own in place of
 * a cell's square: the splat is on that mesh and, where the cell has water, level with it, so that the cliff hides the
 * part inside it. */
void R_GenerateSurfaceSplat(rectSplatParams_t const *params) {
    splatCells_t const at = R_SplatCells(params->mins, params->maxs);
    bool const land = params->over != SPLAT_OVER_WATER;
    bool cliffs = false;
    for (int y = at.y0; y < at.y1; y++) for (int x = at.x0; x < at.x1; x++) {
        bool const wet = R_CellHasWater(tr.world, x, y), ground = R_TileAcceptsSplat(tr.world, x, y);
        splatTileParams_t const cell = { .map = tr.world, .x = (uint32_t)x, .y = (uint32_t)y, .mins = params->mins,
            .uv_mins = params->uv_mins, .uv_maxs = params->uv_maxs, .width = params->maxs->x - params->mins->x,
            .height = params->maxs->y - params->mins->y, .color = params->color };
        if (!ground) cliffs = true;
        if (!wet && !(land && ground)) continue;
        R_ReserveSplatTile();
        if (wet) R_EmitSurfaceCell(params, &cell, ground);
        else R_MakeSplatTile(&cell);
    }
    if (land && cliffs) R_GenerateCliffSplats(params, NULL);
}
