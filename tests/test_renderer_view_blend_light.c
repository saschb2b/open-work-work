/* The cine filter under the day/night light (#1005). 1.29.2 draws a cine filter's colour lit as flat ground under the
 * terrain DNC light: a white filter on White_mask.blp read (125, 176, 234) at 21:00 on Lordaeron, (79, 135, 203) at
 * midnight, and an opaque red one 245 at noon (cinefilter-tint.j). Ours drew it at its authored colour. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"
#include "games/warcraft-3/renderer/mdx/r_mdx.h"

color32_t R_W3LitViewBlend(environLight_t const *light, color32_t color);

#define VBL_TOLERANCE 2 // 0-255; retail's rounding against ours

/* DNCLordaeronTerrain's light: sun toward (-0.676, -0.406, 0.616), intensity 1.3, ambient intensity 0.2. */
static environLight_t vbl_light(vec3_t color, vec3_t ambient) {
    return (environLight_t){ .dir = { -0.6755f, -0.4059f, 0.6157f }, .color = color, .ambient = ambient,
                             .intensity = 1.3f, .ambient_intensity = 0.2f, .type = 1, .valid = true };
}

TEST(renderer_view_blend, a_filter_is_lit_as_flat_ground_under_the_terrain_light) {
    environLight_t const night = vbl_light((vec3_t){ 0.542f, 0.734f, 0.925f }, (vec3_t){ 0.282f, 0.525f, 0.902f });
    environLight_t const noon = vbl_light((vec3_t){ 0.996f, 0.996f, 0.996f }, (vec3_t){ 0.84f, 0.84f, 0.98f });
    color32_t c = R_W3LitViewBlend(&night, MAKE(color32_t, 255, 255, 255, 200));
    T_ASSERT(abs(c.r - 125) <= VBL_TOLERANCE && abs(c.g - 176) <= VBL_TOLERANCE && abs(c.b - 234) <= VBL_TOLERANCE);
    T_EQ(c.a, 200);
    c = R_W3LitViewBlend(&noon, MAKE(color32_t, 255, 0, 0, 255));
    T_ASSERT(abs(c.r - 245) <= VBL_TOLERANCE && c.g == 0 && c.b == 0);
}

/* A light brighter than white clamps; no light leaves the filter as authored. */
TEST(renderer_view_blend, a_bright_light_clamps_and_no_light_keeps_the_colour) {
    environLight_t bright = vbl_light((vec3_t){ 1.0f, 1.0f, 1.0f }, (vec3_t){ 1.0f, 1.0f, 1.0f });
    environLight_t const none = { 0 };
    color32_t c;
    bright.dir = (vec3_t){ 0.0f, 0.0f, 1.0f };
    c = R_W3LitViewBlend(&bright, MAKE(color32_t, 200, 100, 50, 255));
    T_ASSERT(c.r == 255 && c.g == 150 && c.b == 75);
    c = R_W3LitViewBlend(&none, MAKE(color32_t, 200, 100, 50, 255));
    T_ASSERT(c.r == 200 && c.g == 100 && c.b == 50);
}

/* Each view lights its own copy of the filter: the terrain light model's light reaches the view's blend colour through
 * R_SetupEnvironmentLighting, and a view without one keeps it. A light with no rotation shines from straight up. */
TEST(renderer_view_blend, the_environment_hook_lights_the_views_filter) {
    mdxSequence_t seq = { .interval = { 0, 1000 } };
    mdxLight_t light = { .type = MODELLIGHTTYPE_DIRECT, .Color = { 0.5f, 0.5f, 0.5f }, .Intensity = 1.0f,
                         .AmbColor = { 0.1f, 0.2f, 0.3f }, .AmbIntensity = 1.0f };
    mdxModel_t mdx = { .sequences = &seq, .num_sequences = 1, .lights = &light };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    viewDef_t const saved = tr.viewDef;

    tr.viewDef = (viewDef_t){ .time = 1234, .terrainLightModel = &model };
    tr.viewDef.blend.color = MAKE(color32_t, 255, 255, 255, 128);
    R_SetupEnvironmentLighting();
    T_ASSERT(tr.viewDef.terrainLight.valid);
    T_ASSERT(tr.viewDef.blend.color.r == 153 && tr.viewDef.blend.color.g == 179 && tr.viewDef.blend.color.b == 204);
    T_EQ(tr.viewDef.blend.color.a, 128);
    tr.viewDef = (viewDef_t){ .time = 1234 };
    tr.viewDef.blend.color = MAKE(color32_t, 255, 255, 255, 128);
    R_SetupEnvironmentLighting();
    T_ASSERT(tr.viewDef.blend.color.r == 255 && tr.viewDef.blend.color.b == 255);
    tr.viewDef = saved;
}
