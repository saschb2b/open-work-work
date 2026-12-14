/*
 * test_mdx_layer_cull.inc - included by test_mdx_geoset.c, whose R_Call records GL_CULL_FACE. A layer's back faces
 * are culled unless it is authored TwoSided (0x10), on a model with cameras or without (#1876). The HUD's
 * day/night dial (UI\Console\Human\HumanUI-TimeIndicator.mdx) has no cameras; its sky sphere, a one-sided NoDepthTest
 * layer, was drawn two-sided, so its far hemisphere showed through and the dial read half sun, half night at noon
 * and at midnight, where 1.29.2 shows the sun and the moon.
 */

TEST(mdx_geoset, one_sided_layer_culls_back_faces_on_a_model_without_cameras) {
    modelProg_t shader = { 0 };
    mdxCamera_t camera = { 0 };
    mdxModel_t dial = { 0 }, portrait = { .cameras = &camera };
    mdxMaterialLayer_t sky = { .blendMode = BLEND_MODE_NONE, .flags = MODEL_GEO_UNSHADED | MODEL_GEO_NO_DEPTH_TEST };
    mdxMaterialLayer_t leaf = { .blendMode = BLEND_MODE_NONE, .flags = MODEL_GEO_TWOSIDED };

    T_ASSERT(MDLX_ApplyLayerState(&(mdxLayerState_t){ .shader = &shader, .model = &dial, .layer = &sky }));
    T_ASSERT(test_culling);
    T_ASSERT(MDLX_ApplyLayerState(&(mdxLayerState_t){ .shader = &shader, .model = &portrait, .layer = &sky }));
    T_ASSERT(test_culling);
    T_ASSERT(MDLX_ApplyLayerState(&(mdxLayerState_t){ .shader = &shader, .model = &dial, .layer = &leaf }));
    T_ASSERT(!test_culling);
    T_ASSERT(MDLX_ApplyLayerState(&(mdxLayerState_t){ .shader = &shader, .model = &portrait, .layer = &leaf }));
    T_ASSERT(!test_culling);
}
