/* The Lighting setting's per-view state (R_SetSceneLight, renderer/r_view.c): the mode from r_lighting, the eye taken
 * back out of the view-projection matrix and the sun from the terrain light, copied into the programs that light and
 * fog the world (docs/video-and-graphics-options.md#enhanced-lighting). Runs in test-renderer-view, whose stubs
 * (test_renderer_view.c) stand in for GL and the game renderer. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_shader.h"

static char scene_light_cvar[8], scene_water_cvar[8];
static cstring_t scene_light_cvar_string(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "r_lighting") ? scene_light_cvar : !strcmp(name, "r_water") ? scene_water_cvar : fallback;
}

/* A world view of a camera at `eye`, as the client builds one: perspective times look-at. */
static viewDef_t scene_light_view(vec3_t eye, environLight_t sun) {
    vec3_t const dir = { 0.0f, 0.6f, -0.8f }, up = { 0.0f, 0.0f, 1.0f };
    mat4_t proj, look;
    viewDef_t view = { .time = 1, .terrainLight = sun };
    Matrix4_perspective(&proj, 45.0f, 16.0f / 9.0f, 16.0f, 8000.0f);
    Matrix4_lookAt(&look, &eye, &dir, &up);
    Matrix4_multiply(&proj, &look, &view.viewProjectionMatrix);
    return view;
}

TEST(renderer_scene_light, enhanced_view_carries_eye_and_sun_to_every_lit_program) {
    cstring_t (*saved)(cstring_t, cstring_t) = ri.CvarString;
    vec3_t const eye = { 1000.0f, -2000.0f, 1650.0f };
    environLight_t const sun = { .dir = { 0.0f, 3.0f, 4.0f }, .color = { 1.0f, 0.5f, 0.25f }, .intensity = 2.0f,
        .ambient = { 0.2f, 0.4f, 0.8f }, .ambient_intensity = 0.5f, .type = R_MODEL_LIGHT_DIRECT, .valid = true };
    viewDef_t view = scene_light_view(eye, sun);
    ri.CvarString = scene_light_cvar_string;
    snprintf(scene_light_cvar, sizeof(scene_light_cvar), "1");
    R_RenderFrame(&view);
    T_EQ(tr.scene.mode, LIGHTING_ENHANCED);
    T_FEQ(tr.scene.eye.x, eye.x, 0.5f);
    T_FEQ(tr.scene.eye.y, eye.y, 0.5f);
    T_FEQ(tr.scene.eye.z, eye.z, 0.5f);
    /* toSun is the light's direction made unit length; sunColor its colour times intensity. */
    T_FEQ(tr.scene.toSun.y, 0.6f, 0.0001f);
    T_FEQ(tr.scene.toSun.z, 0.8f, 0.0001f);
    T_FEQ(tr.scene.sunColor.x, 2.0f, 0.0001f);
    T_FEQ(tr.scene.sunColor.z, 0.5f, 0.0001f);
    /* Lit particles' shade: the terrain light's ambient times its intensity. */
    T_FEQ(tr.scene.ambient.x, 0.1f, 0.0001f);
    T_FEQ(tr.scene.ambient.z, 0.4f, 0.0001f);
    T_EQ(memcmp(&tr.shader_default.state.scene, &tr.scene, sizeof(tr.scene)), 0);
    T_EQ(memcmp(&tr.shader_shadowSplat.state.scene, &tr.scene, sizeof(tr.scene)), 0);
    ri.CvarString = saved;
}

/* Classic is the default and what any other value means; an omni or missing terrain light gives no sun. */
TEST(renderer_scene_light, classic_unless_asked_and_no_sun_without_a_directional_light) {
    cstring_t (*saved)(cstring_t, cstring_t) = ri.CvarString;
    environLight_t const omni = { .dir = { 0.0f, 0.0f, 1.0f }, .color = { 1.0f, 1.0f, 1.0f }, .intensity = 1.0f,
        .type = R_MODEL_LIGHT_OMNI, .valid = true };
    viewDef_t view = scene_light_view((vec3_t){ 0.0f, 0.0f, 1000.0f }, omni);
    ri.CvarString = scene_light_cvar_string;
    snprintf(scene_light_cvar, sizeof(scene_light_cvar), "0");
    R_RenderFrame(&view);
    T_EQ(tr.scene.mode, LIGHTING_CLASSIC);
    T_FEQ(Vector3_len(&tr.scene.toSun), 0.0f, 0.0f);
    T_FEQ(Vector3_len(&tr.scene.sunColor), 0.0f, 0.0f);
    snprintf(scene_light_cvar, sizeof(scene_light_cvar), "7");
    R_RenderFrame(&view);
    T_EQ(tr.scene.mode, LIGHTING_CLASSIC);
    snprintf(scene_light_cvar, sizeof(scene_light_cvar), "1");
    view.terrainLight.valid = false;
    view.terrainLight.type = R_MODEL_LIGHT_DIRECT;
    R_RenderFrame(&view);
    T_EQ(tr.scene.mode, LIGHTING_ENHANCED);
    T_FEQ(Vector3_len(&tr.scene.toSun), 0.0f, 0.0f);
    ri.CvarString = saved;
}

/* Water is its own setting: Enhanced water under Classic lighting and the reverse, Classic for any other value. */
TEST(renderer_scene_light, water_is_set_apart_from_lighting) {
    cstring_t (*saved)(cstring_t, cstring_t) = ri.CvarString;
    viewDef_t view = scene_light_view((vec3_t){ 0.0f, 0.0f, 1000.0f }, (environLight_t){ 0 });
    ri.CvarString = scene_light_cvar_string;
    snprintf(scene_light_cvar, sizeof(scene_light_cvar), "0");
    snprintf(scene_water_cvar, sizeof(scene_water_cvar), "1");
    R_RenderFrame(&view);
    T_EQ(tr.scene.mode, LIGHTING_CLASSIC);
    T_EQ(tr.scene.water, WATER_ENHANCED);
    T_EQ(tr.shader_default.state.scene.water, WATER_ENHANCED);
    snprintf(scene_light_cvar, sizeof(scene_light_cvar), "1");
    snprintf(scene_water_cvar, sizeof(scene_water_cvar), "0");
    R_RenderFrame(&view);
    T_EQ(tr.scene.mode, LIGHTING_ENHANCED);
    T_EQ(tr.scene.water, WATER_CLASSIC);
    snprintf(scene_water_cvar, sizeof(scene_water_cvar), "5");
    R_RenderFrame(&view);
    T_EQ(tr.scene.water, WATER_CLASSIC);
    ri.CvarString = saved;
}

/* RDF_DARKMASK and RDF_NOFOGMASK set u_fogMask (fogMaskMode_t) across the world and minimap fog shaders. */
TEST(renderer_scene_light, fog_mask_flag_propagates_to_scene_and_minimap_fog) {
    viewDef_t view = scene_light_view((vec3_t){ 0.0f, 0.0f, 1000.0f }, (environLight_t){ 0 });
    R_RenderFrame(&view);
    T_EQ(tr.scene.fogMask, 1);
    T_EQ(tr.shader_default.state.scene.fogMask, 1);
    T_EQ(tr.shader_minimapFog.state.scene.fogMask, 1);

    view.rdflags |= RDF_DARKMASK;
    R_RenderFrame(&view);
    T_EQ(tr.scene.fogMask, 2);
    T_EQ(tr.shader_default.state.scene.fogMask, 2);
    T_EQ(tr.shader_minimapFog.state.scene.fogMask, 2);

    view.rdflags |= RDF_NOFOGMASK;
    R_RenderFrame(&view);
    T_EQ(tr.scene.fogMask, 0);
    T_EQ(tr.shader_default.state.scene.fogMask, 0);
    T_EQ(tr.shader_minimapFog.state.scene.fogMask, 0);
}
