#ifndef api_images_h
#define api_images_h

#include "g_local.h"
#include "jass/jass.h"

/* The images and ubersplats a script lays on the ground. A handle only names its picture: where it lies, who sees it and
 * when it is over are in level.script_images (world/g_ground_images.c). What 1.29.2 makes of each value is measured in
 * docs/games/warcraft-3/script-images.md.
 *
 * Fix (#3164): the values stayed in the handles, which nothing drew. */

extern player_t *currentplayer;

typedef struct {
    uint32_t pool_id; /* first: GetHandleId reads this non-agent graphical pool ID outside 0x100000+ */
    uint32_t id;      /* scriptImage_t.id */
} jassGroundImage_t;

/* The player in whose context the native runs, or everyone. A picture keeps what each player's machine makes of it. */
static uint32_t jass_image_players(jass_t *j) {
    jass_keepslanes(j);
    return currentplayer ? 1u << PLAYER_NUM(currentplayer) : ~0u;
}

/* The parts of the handle's picture that what is set now is for. */
#define FOR_IMAGE_PARTS(it, handle) \
for (scriptImage_t *it = NULL; (handle) && (it = G_NextScriptImage((handle)->id, jass_image_players(j), it));)

static uint32_t jass_destroy_image(jass_t *j, cstring_t type) {
    jassGroundImage_t const *handle = jass_checkhandle(j, 1, type);
    FOR_IMAGE_PARTS(it, handle) it->gone = true;
    return 0;
}

/* The two that scripts often set for one player alone: each player has a bit for them, so they split nothing. */
static uint32_t jass_image_mask(jass_t *j, cstring_t type, size_t mask) {
    jassGroundImage_t const *handle = jass_checkhandle(j, 1, type);
    bool const on = jass_checkboolean(j, 2);
    uint32_t const players = jass_image_players(j);
    for (scriptImage_t *it = NULL; handle && (it = G_NextScriptImage(handle->id, 0, it));) {
        uint32_t *bits = (uint32_t *)((uint8_t *)it + mask);
        *bits = on ? *bits | players : *bits & ~players;
    }
    return 0;
}

uint32_t CreateImage(jass_t *j) {
    jassGroundImage_t *handle = jass_newhandle(j, sizeof(*handle), "image");
    scriptImage_t *image = handle ? G_AddScriptImage(jass_image_players(j), jass_checkstring(j, 1)) : NULL;
    if (!image) return jass_pushnullhandle(j, "image");
    *handle = MAKE(jassGroundImage_t, .pool_id = ++level.next_image_id, .id = image->id);
    /* The depth and the heights of the place and the origin do nothing: it lies on the ground. */
    image->size = MAKE(vec2_t, jass_checknumber(j, 2), jass_checknumber(j, 3));
    image->pos = MAKE(vec2_t, jass_checknumber(j, 5), jass_checknumber(j, 6));
    image->origin = MAKE(vec2_t, jass_checknumber(j, 8), jass_checknumber(j, 9));
    image->type = jass_checkinteger(j, 11);
    return 1;
}
uint32_t DestroyImage(jass_t *j) { return jass_destroy_image(j, "image"); }
uint32_t ShowImage(jass_t *j) { return jass_image_mask(j, "image", offsetof(scriptImage_t, shown)); }
uint32_t SetImagePosition(jass_t *j) {
    jassGroundImage_t const *handle = jass_checkhandle(j, 1, "image");
    vec2_t const at = { jass_checknumber(j, 2), jass_checknumber(j, 3) };
    FOR_IMAGE_PARTS(it, handle) it->pos = at;
    return 0;
}
uint32_t SetImageColor(jass_t *j) {
    jassGroundImage_t const *handle = jass_checkhandle(j, 1, "image");
    int32_t const red = jass_checkinteger(j, 2), green = jass_checkinteger(j, 3);
    int32_t const blue = jass_checkinteger(j, 4), alpha = jass_checkinteger(j, 5);
    color32_t const color = { BZ_CLAMP_U8(red), BZ_CLAMP_U8(green), BZ_CLAMP_U8(blue), BZ_CLAMP_U8(alpha) };
    FOR_IMAGE_PARTS(it, handle) it->color = color;
    return 0;
}
/* 1.29.2 draws nothing more or less for either value. */
uint32_t SetImageRender(jass_t *j) { (void)j; return 0; }
uint32_t SetImageRenderAlways(jass_t *j) { return jass_image_mask(j, "image", offsetof(scriptImage_t, always)); }
uint32_t SetImageConstantHeight(jass_t *j) {
    jassGroundImage_t const *handle = jass_checkhandle(j, 1, "image");
    bool const flat = jass_checkboolean(j, 2);
    float const height = jass_checknumber(j, 3);
    FOR_IMAGE_PARTS(it, handle) {
        SET_FLAG(it->flags, GROUND_IMAGE_FLAT, flat);
        it->height = height;
    }
    return 0;
}
uint32_t SetImageAboveWater(jass_t *j) {
    jassGroundImage_t const *handle = jass_checkhandle(j, 1, "image");
    bool const above = jass_checkboolean(j, 2), alpha = jass_checkboolean(j, 3);
    FOR_IMAGE_PARTS(it, handle) {
        SET_FLAG(it->flags, GROUND_IMAGE_SURFACE, above);
        SET_FLAG(it->flags, GROUND_IMAGE_WATER_ALPHA, above && alpha);
    }
    return 0;
}
uint32_t SetImageType(jass_t *j) {
    jassGroundImage_t const *handle = jass_checkhandle(j, 1, "image");
    int32_t const type = jass_checkinteger(j, 2);
    FOR_IMAGE_PARTS(it, handle) it->type = type;
    return 0;
}

uint32_t CreateUbersplat(jass_t *j) {
    jassGroundImage_t *handle = jass_newhandle(j, sizeof(*handle), "ubersplat");
    cstring_t const row = jass_checkstring(j, 3);
    int32_t const red = jass_checkinteger(j, 4), green = jass_checkinteger(j, 5);
    int32_t const blue = jass_checkinteger(j, 6), alpha = jass_checkinteger(j, 7);
    scriptUbersplat_t const splat = {
        .at = { jass_checknumber(j, 1), jass_checknumber(j, 2) },
        .row = IS_FOURCC(row) ? MAKEFOURCC(row[0], row[1], row[2], row[3]) : 0,
        .color = { BZ_CLAMP_U8(red), BZ_CLAMP_U8(green), BZ_CLAMP_U8(blue), BZ_CLAMP_U8(alpha) },
        .paused = jass_checkboolean(j, 8),
        .grown = jass_checkboolean(j, 9),
    };
    scriptImage_t const *image = handle ? G_AddScriptUbersplat(jass_image_players(j), &splat) : NULL;
    if (!image) return jass_pushnullhandle(j, "ubersplat");
    *handle = MAKE(jassGroundImage_t, .pool_id = ++level.next_ubersplat_id, .id = image->id);
    return 1;
}
uint32_t DestroyUbersplat(jass_t *j) { return jass_destroy_image(j, "ubersplat"); }
uint32_t ResetUbersplat(jass_t *j) {
    jassGroundImage_t const *handle = jass_checkhandle(j, 1, "ubersplat");
    FOR_IMAGE_PARTS(it, handle) G_ResetScriptUbersplat(it);
    return 0;
}
uint32_t FinishUbersplat(jass_t *j) {
    jassGroundImage_t const *handle = jass_checkhandle(j, 1, "ubersplat");
    FOR_IMAGE_PARTS(it, handle) G_FinishScriptUbersplat(it);
    return 0;
}
uint32_t ShowUbersplat(jass_t *j) { return jass_image_mask(j, "ubersplat", offsetof(scriptImage_t, shown)); }
/* As SetImageRender. */
uint32_t SetUbersplatRender(jass_t *j) { (void)j; return 0; }
uint32_t SetUbersplatRenderAlways(jass_t *j) { return jass_image_mask(j, "ubersplat", offsetof(scriptImage_t, always)); }

#endif
