/* #2335: with the nearer triangle first and vertex alpha 128, the rear one contributes only for
 * NoDepthSet and authored Blend. All three still use source-alpha blending. */
TEST(mdx_geoset, fading_a_solid_keeps_its_depth_write) {
    render_phase_t const saved = tr.render_phase;
    tr.render_phase = RENDER_PHASE_ALPHA;
    modelProg_t shader = { 0 };
    mdxMaterialLayer_t layer = { .blendMode = BLEND_MODE_NONE };
    mdxLayerState_t state = { .shader = &shader, .layer = &layer, .translucent = true };
    T_ASSERT(MDLX_ApplyLayerState(&state));
    T_STREQ(test_blend, "GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA");
    T_ASSERT(test_depth_write);
    layer.flags = MODEL_GEO_NO_DEPTH_SET;
    T_ASSERT(MDLX_ApplyLayerState(&state));
    T_ASSERT(!test_depth_write);
    layer.flags = 0;
    layer.blendMode = BLEND_MODE_ALPHAKEY;
    T_ASSERT(MDLX_ApplyLayerState(&state));
    T_ASSERT(test_depth_write);
    T_ASSERT(shader.state.alphaKey);
    T_FEQ(shader.state.alphaCutoff, 0, 0);
    tr.render_phase = RENDER_PHASE_LIGHTS;
    T_ASSERT(MDLX_ApplyLayerState(&state));
    T_ASSERT(!test_depth_write);
    T_ASSERT(!shader.state.alphaKey);
    tr.render_phase = RENDER_PHASE_ALPHA;
    state.translucent = false;
    T_ASSERT(MDLX_ApplyLayerState(&state));
    T_FEQ(shader.state.alphaCutoff, 0.5f, 0);
    state.translucent = true;
    layer.blendMode = BLEND_MODE_BLEND;
    T_ASSERT(MDLX_ApplyLayerState(&state));
    T_ASSERT(!test_depth_write);
    tr.render_phase = saved;
}

/* At zero vertex alpha even the solid must leave the depth buffer untouched. */
TEST(mdx_geoset, fully_faded_solid_emits_no_triangles) {
    render_phase_t const saved = tr.render_phase;
    tr.render_phase = RENDER_PHASE_ALPHA;
    modelProg_t shader = { 0 };
    mdxTexture_t texture = { 0 };
    uint32_t vao = 1;
    mdxMaterialLayer_t layer = { .blendMode = BLEND_MODE_NONE, .staticAlpha = 1, .transformId = UINT32_MAX };
    mdxMaterial_t material = { .layers = &layer, .num_layers = 1 };
    mdxGeoset_t geo = { .material = &material, .num_triangles = 3, .num_texcoordChannels = 1,
                        .vaos = &vao, .vaos_count = 1 };
    mdxModel_t model = { .materials = &material, .geosets = &geo, .textures = &texture, .num_textures = 1 };
    mdlx.shader = &shader;
    draw_count = 0;
    MDLX_RenderGeoset(&model, &geo, &material, 0, NULL, 0, false, 0, &(vec4_t){ 1, 1, 1, 0 }, false, false, -1);
    T_EQ(draw_count, 0u);
    mdlx.shader = NULL;
    tr.render_phase = saved;
}
