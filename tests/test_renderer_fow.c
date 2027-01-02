/* Fog-of-war presentation helpers (R_FogFadeStep, R_FogBlurTent) and retail three-state shader descriptors. */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_shader.h"

TEST(renderer_fow, fade_step_interpolates_and_converges) {
    uint8_t cur[4] = { 0, 128, 255, 64 };
    uint8_t const dst[4] = { 255, 128, 128, 80 };

    T_ASSERT(!R_FogFadeStep(cur, dst, 4, 0));
    T_ASSERT(R_FogFadeStep(cur, dst, 4, 32));
    T_EQ(cur[0], 32);
    T_EQ(cur[1], 128);
    T_EQ(cur[2], 223);
    T_EQ(cur[3], 80);

    for (int step = 0; step < 10; step++) R_FogFadeStep(cur, dst, 4, 32);
    T_EQ(memcmp(cur, dst, sizeof(dst)), 0);
    T_ASSERT(!R_FogFadeStep(cur, dst, 4, 32));
}

/* The first cell to change after a pause fades like any other: it used to take the pause as its time and appear at once. */
TEST(renderer_fow, a_fade_after_a_pause_starts_at_its_beginning) {
    T_EQ(R_FogFadeAmount(0, true), 12);
    T_EQ(R_FogFadeAmount(16, true), 12);
    T_EQ(R_FogFadeAmount(5000, true), 12);
    T_EQ(R_FogFadeAmount(0, false), 0);
    T_EQ(R_FogFadeAmount(15, false), 0);
    T_EQ(R_FogFadeAmount(16, false), 12);
    T_EQ(R_FogFadeAmount(100, false), 77);
    T_EQ(R_FogFadeAmount(5000, false), 255);
}

/* With Reforged's art a cell goes fast at first and slow at the end, and takes the same time at any frame rate. */
TEST(renderer_fow, ease_step_slows_down_and_arrives) {
    uint8_t cur[3] = { 0, 255, 128 }, slow[1] = { 0 };
    uint8_t const dst[3] = { 255, 128, 128 };
    uint32_t steps = 1;
    T_ASSERT(!R_FogEaseStep(cur, dst, 3, 0));
    T_ASSERT(R_FogEaseStep(cur, dst, 3, 16));
    T_ASSERT(cur[0] > 8 && cur[0] < 24);
    T_ASSERT(cur[1] < 255 && cur[1] > 240);
    T_EQ(cur[2], 128);
    for (; steps < 15; steps++) R_FogEaseStep(cur, dst, 3, 16);
    FOR_LOOP(i, 5) R_FogEaseStep(slow, dst, 1, 48);
    T_ASSERT(abs(cur[0] - slow[0]) < 12);
    while (R_FogEaseStep(cur, dst, 3, 16)) steps++;
    T_EQ(memcmp(cur, dst, sizeof(dst)), 0);
    T_ASSERT(steps > 30 && steps < 90); /* half a second to a second and a half */
}

TEST(renderer_fow, tent_blur_preserves_uniform_states_and_softens_edges) {
    uint8_t src[16], tmp[16], dst[16];
    uint8_t const levels[3] = { 0, 128, 255 };

    FOR_LOOP(i, 3) {
        memset(src, levels[i], sizeof(src));
        R_FogBlurTent(src, tmp, dst, 4, 4);
        FOR_LOOP(j, 16) T_EQ(dst[j], levels[i]);
    }

    /* Single-cell grid must remain intact. */
    src[0] = 128;
    R_FogBlurTent(src, tmp, dst, 1, 1);
    T_EQ(dst[0], 128);

    /* Sharp 0 -> 255 boundary across columns 1..2 becomes a monotonic smooth ramp. */
    memset(src, 0, sizeof(src));
    FOR_LOOP(y, 4) { src[y * 4 + 2] = 255; src[y * 4 + 3] = 255; }
    R_FogBlurTent(src, tmp, dst, 4, 4);
    T_EQ(dst[0], 0);
    T_ASSERT(dst[1] > 0 && dst[1] < 128);
    T_ASSERT(dst[2] > 128 && dst[2] < 255);
    T_EQ(dst[3], 255);
    T_EQ(dst[1] + dst[2], 255);
}

TEST(renderer_fow, shaders_include_three_state_fog_and_mask_toggle) {
    T_ASSERT(strstr(sd_default.FragmentBody, "apply_fow_terrain") != NULL);
    T_ASSERT(strstr(sd_default.FragmentBody, "u_fogMask") != NULL);
    T_ASSERT(strstr(sd_model.FragmentBody, "apply_fow_object") != NULL);
    T_ASSERT(strstr(sd_model.FragmentBody, "u_fogMask") != NULL);
    T_ASSERT(strstr(sd_minimap_fog.FragmentBody, "u_fogMask") != NULL);
    T_ASSERT(strstr(sd_minimap_fog.FragmentBody, "159.0 / 255.0") != NULL); /* the dark mask (issue #513) */
}

TEST(renderer_fow, minimap_fog_texture_honors_nofog_flag) {
    T_EQ(R_SelectMinimapFogTexture(0, 55, 7), 55u);
    T_EQ(R_SelectMinimapFogTexture(RDF_NOFOGMASK, 55, 7), 55u);
    /* FogEnable(false) alone still keeps never-explored ground masked on the minimap (1.29.2 measured, #2794). */
    T_EQ(R_SelectMinimapFogTexture(RDF_NOFOG, 55, 7), 55u);
    T_EQ(R_SelectMinimapFogTexture(RDF_NOFOG | RDF_NOFOGMASK, 55, 7), 7u);
    T_EQ(R_SelectMinimapFogTexture(RDF_NOMINIMAPFOG, 55, 7), 7u); /* iseedeadpeople after a script's fog (#761) */
    T_EQ(R_SelectMinimapFogTexture(0, 0, 7), 7u);
}

/* What stops the shore waves in the fog of war (#2945): the cell the server sent, not the faded texture. */
TEST(renderer_fow, a_point_is_seen_by_its_cell) {
    viewDef_t const saved = tr.viewDef;
    war3map_t map = { .width = 3, .height = 2, .center = { -128, 2000 } };
    war3map_t const *saved_world = tr.world;
    uint8_t const cells[8] = { 255, 128, 0, 255, 128, 255, 255, 0 };

    tr.world = &map;
    memset(&tr.viewDef, 0, sizeof(tr.viewDef));
    T_ASSERT(R_PointSeen(-100, 2010)); /* no fog data: a view without fog of war */
    tr.viewDef.fow_data = cells; tr.viewDef.fow_width = 4; tr.viewDef.fow_height = 2;
    T_ASSERT(R_PointSeen(-128, 2000));
    T_ASSERT(R_PointSeen(-64.5f, 2063.5f));
    T_ASSERT(!R_PointSeen(-64, 2000));
    T_ASSERT(!R_PointSeen(0, 2000));
    T_ASSERT(!R_PointSeen(-128, 2064));
    T_ASSERT(R_PointSeen(-64, 2064));
    T_ASSERT(!R_PointSeen(127.5f, 2127.5f));
    T_ASSERT(!R_PointSeen(-129, 2000)); /* off the map */
    T_ASSERT(!R_PointSeen(-128, 2128));
    tr.viewDef.rdflags = RDF_NOFOG;
    T_ASSERT(R_PointSeen(0, 2000));
    tr.viewDef = saved;
    tr.world = saved_world;
}

TEST(renderer_fow, classic_only_shader_guards_preserve_classic_uniforms) {
    T_ASSERT(strstr(sd_default.FragmentBody, "BZ_CLASSIC_ONLY") != NULL);
    T_ASSERT(strstr(sd_default.VertexBody, "BZ_CLASSIC_ONLY") != NULL);
    T_ASSERT(strstr(sd_model.FragmentBody, "BZ_CLASSIC_ONLY") != NULL);
    T_ASSERT(strstr(sd_model.VertexBody, "BZ_CLASSIC_ONLY") != NULL);
    T_ASSERT(strstr(sd_shadow_splat.FragmentBody, "BZ_CLASSIC_ONLY") != NULL);
    /* Single-bone skinning fast path stays present in the model vertex shader. */
    T_ASSERT(strstr(sd_model.VertexBody, "0.999") != NULL);
}
