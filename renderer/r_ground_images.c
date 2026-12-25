/*
 * r_ground_images.c - the pictures the game keeps on the ground (viewDef_t.ground_images, common/ground_image.h).
 *
 * Each layer is a pass of its own at its place among what else lies there: the lowest one with the ground, which draws
 * it in the game's light and fog of war (the game's renderer), two over the shadows of units (R_DrawEntities) and one
 * over the water (R_DrawEntityOverlays). Within a layer the pictures come in the order they were made.
 */
#include "r_local.h"

bool R_GroundImageShows(renderGroundImage_t const *image, groundImageLayer_t layer) {
    vec3_t const at = image->origin;
    box3_t const box = { /* the ground's heights, and the picture's own where it does not follow them */
        .min = { at.x, at.y, MIN(-4096.0f, at.z) },
        .max = { at.x + image->size.x, at.y + image->size.y, MAX(4096.0f, at.z) },
    };
    if (!image->texture || (image->flags & GROUND_IMAGE_LAYER) != (uint32_t)layer) return false;
    return (tr.viewDef.rdflags & RDF_NOFRUSTUMCULL) || Frustum_ContainsAABox(&tr.viewDef.frustum, &box);
}

/* One picture, in the batch under way or at once. */
void R_DrawGroundImage(renderGroundImage_t const *image, splat_shader_t *shader) {
    vec2_t const mins = { image->origin.x, image->origin.y }, uv0 = { 0, 0 }, uv1 = { 1, 1 };
    vec2_t const maxs = { mins.x + image->size.x, mins.y + image->size.y };
    splatOver_t const surface = image->flags & GROUND_IMAGE_WATER_ALPHA ? SPLAT_OVER_CLEAR_SURFACE : SPLAT_OVER_SURFACE;
    R_AddRectSplatUV(&MAKE(rectSplatParams_t, .mins = &mins, .maxs = &maxs, .uv_mins = &uv0, .uv_maxs = &uv1,
        .texture = image->texture, .shader = shader, .color = image->color,
        .over = image->flags & GROUND_IMAGE_SURFACE ? surface : SPLAT_OVER_GROUND,
        .additive = image->flags & GROUND_IMAGE_ADDITIVE, .level = image->flags & GROUND_IMAGE_FLAT, .z = image->origin.z));
}

/* A layer that keeps its full colour, as the rings of selected units do. */
void R_DrawGroundImages(groundImageLayer_t layer) {
    if (!tr.viewDef.num_ground_images) return;
    R_BeginSplatBatch(R_SPLAT_SHADER(&tr.shader_splat));
    FOR_LOOP(i, tr.viewDef.num_ground_images) {
        renderGroundImage_t const *image = tr.viewDef.ground_images + i;
        if (R_GroundImageShows(image, layer)) R_DrawGroundImage(image, R_SPLAT_SHADER(&tr.shader_splat));
    }
    R_EndSplatBatch();
}
