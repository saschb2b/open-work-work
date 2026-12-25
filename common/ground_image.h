#ifndef COMMON_GROUND_IMAGE_H
#define COMMON_GROUND_IMAGE_H

/*
 * ground_image.h - pictures a game keeps lying on the ground (svc_ground_image, docs/architecture/network.md).
 *
 * The server sends a picture when it comes, whenever something about it changes and when it goes, on the reliable stream.
 * The client keeps those it has been sent, the oldest first, and hands them to the renderer. The game decides which
 * player sees one and when it is over; what is sent is what is drawn.
 */
#include "shared.h"
#include <stddef.h>

/* What a picture lies over, from the bottom to the top. */
typedef enum {
    GROUND_IMAGE_TERRAIN, /* the ground and what buildings stand on, in the ground's light and fog of war */
    GROUND_IMAGE_LOW,     /* the shadows of units; this and the two above keep their full colour everywhere */
    GROUND_IMAGE_HIGH,    /* the low ones */
    GROUND_IMAGE_TOP,     /* the water; under the rings of selected units */
} groundImageLayer_t;

enum {
    GROUND_IMAGE_LAYER = 3,            /* groundImageLayer_t */
    GROUND_IMAGE_FLAT = 1 << 2,        /* level at origin.z, where the ground may hide it; otherwise it follows the ground */
    GROUND_IMAGE_SURFACE = 1 << 3,     /* on the water where there is some, instead of on its bed */
    GROUND_IMAGE_WATER_ALPHA = 1 << 4, /* with SURFACE: as see-through there as the water is */
    GROUND_IMAGE_ADDITIVE = 1 << 5,    /* a glow: adds to what it lies on instead of covering it */
    GROUND_IMAGE_GONE = 1 << 6,        /* the client forgets it */
};

/* A picture as it is sent. The bytes from origin on are left out for one that is gone. */
typedef struct {
    uint32_t id; /* rises with each one the game makes, so an older one lies under a newer one of its layer */
    uint16_t flags;
    uint16_t image; /* CS_IMAGES number */
    vec3_t origin;  /* world units: its south-western corner; z only of a flat one */
    vec2_t size;    /* world units, to the east and to the north */
    color32_t color; /* multiplies the picture; its alpha blends */
} groundImage_t;

#define GROUND_IMAGE_KEY_BYTES offsetof(groundImage_t, origin) // bytes of a picture that is gone: id, flags, image

_Static_assert(sizeof(groundImage_t) == 32, "a ground image is sent as it lies in memory");

static inline uint32_t ground_image_bytes(groundImage_t const *image) {
    return image->flags & GROUND_IMAGE_GONE ? (uint32_t)GROUND_IMAGE_KEY_BYTES : (uint32_t)sizeof(*image);
}

#endif
