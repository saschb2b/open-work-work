#ifndef r_splat_h
#define r_splat_h

/*
 * r_splat.h - what the splats on the ground (r_war3map_ground.c) share with those on the water (r_war3map_surface.c):
 * the pieces of one rectangle, a cell of the map at a time, cut to the rectangle and written to the batch under way.
 */
#include "r_war3map.h"

/* One cell of the map and the rectangle that lies over it. */
typedef struct {
    war3map_t const *map;
    uint32_t x, y;
    vec2_t const *mins, *uv_mins, *uv_maxs;
    float width, height;
    color32_t color;
} splatTileParams_t;

bool R_TileAcceptsSplat(war3map_t const *map, uint32_t x, uint32_t y);
bool R_GenerateCliffSplats(rectSplatParams_t const *params, vertex_t *limit);
void R_ReserveSplatTile(void); /* before each cell: room for it in the batch */
void R_MakeSplatTile(splatTileParams_t const *params);
void R_EmitSplatCorners(splatTileParams_t const *clip, vec2_t const *maxs, vec3_t const p[4], color32_t const opaque[4]);
void R_GenerateSurfaceSplat(rectSplatParams_t const *params);

#endif
