#ifndef tr_ground_h
#define tr_ground_h

/*
 * What a view lays on the ground of its scene (viewDef_t): the client's decals and rectangles for this frame, and the
 * pictures the game keeps there (common/ground_image.h).
 */

#include "../common/common.h"
#include "../common/ground_image.h"

typedef struct {
    vec2_t origin;
    texture_t const *texture;
    color32_t color;
    float radius;
    bool recolor; /* the texture in `color`, whatever its own hue, and its white lighter; otherwise the two multiply */
    bool supported; /* set by R_ConformGroundSurfaces when an authored walkable surface overlaps this decal */
} renderDecal_t;

/* Terrain-conforming solid-colour rectangles. The renderer batches these with
 * its built-in white texture, so callers can submit many placement/pathing
 * cells without allocating textures or issuing one draw per cell. */
typedef struct {
    vec2_t mins;
    vec2_t maxs;
    color32_t color;
} renderSplatRect_t;

/* A picture of the game's, where it lies in this frame. They come the oldest first, which is the order they are drawn in
 * within a layer. */
typedef struct {
    texture_t const *texture; /* NULL while it loads: not drawn */
    vec3_t origin;   /* world units: its south-western corner; z only of a flat one */
    vec2_t size;     /* world units, to the east and to the north */
    color32_t color; /* multiplies the picture; its alpha blends */
    uint32_t flags;  /* GROUND_IMAGE_* */
} renderGroundImage_t;

#endif
