/*
 * test_mdx_layer_alpha.inc - included by test_mdx_geoset.c, whose translation unit holds the geoset and instance
 * draw paths' statics. How much of a layer's colour reaches the frame at layer alpha `a` (#959): Blend and Add Alpha
 * weigh the colour by the source alpha in the blend (GL_SRC_ALPHA), Additive (GL_ONE, GL_ONE) does not, and each must
 * come to `a` once. Circle of Power's rune star is an Add Alpha layer whose KMTA runs from 0.45 down to 0.13; 1.29.2
 * shows it plainly at 0.13, ours added 0.13 squared of its colour and showed a faint haze.
 */

/* What the blend adds of the texture's colour, the shader having multiplied colour and alpha by `color` and `fade`. */
static float test_layer_weight(BLEND_MODE mode, vec4_t color, float fade) {
    return mode == BLEND_MODE_ADD ? color.x * fade : color.x * fade * color.w * fade;
}

TEST(mdx_geoset, layer_alpha_weighs_the_colour_once) {
    BLEND_MODE const modes[] = { BLEND_MODE_ADDALPHA, BLEND_MODE_BLEND, BLEND_MODE_ADD };
    mdxTexture_t texture = { 0 };
    modelProg_t shader = { 0 };
    uint32_t vao = 1;
    mdxMaterialLayer_t layer;
    mdxMaterial_t material;
    mdxGeoset_t geoset;
    mdxModel_t model = { .materials = &material, .geosets = &geoset, .textures = &texture, .num_textures = 1 };

    mdlx.shader = &shader; tr.render_phase = RENDER_PHASE_SOLID; /* the alpha pass draws the same layers, later */
    FOR_LOOP(i, sizeof(modes) / sizeof(*modes)) {
        layer = (mdxMaterialLayer_t){ .blendMode = modes[i], .staticAlpha = 0.13f, .transformId = UINT32_MAX };
        material = (mdxMaterial_t){ .layers = &layer, .num_layers = 1 };
        geoset = (mdxGeoset_t){ .material = &material, .num_triangles = 3, .num_texcoordChannels = 1, .vaos = &vao,
                                .vaos_count = 1 };
        draw_count = 0;
        MDLX_RenderGeoset(&(mdxGeosetDraw_t){ .model = &model, .geoset = &geoset, .material = &material,
                                              .tint = { 1, 1, 1, 1 } });
        T_EQ(draw_count, 1u);
        T_FEQ(test_layer_weight(modes[i], shader.state.geosetColor, shader.state.layerAlpha), 0.13f, 0.0001f);
    }
    mdlx.shader = NULL;
}

/* The instanced path folds the layer alpha into each record's colour; the shader's u_layerAlpha stays 1 there. */
TEST(mdx_instance, layer_alpha_weighs_the_colour_once) {
    BLEND_MODE const modes[] = { BLEND_MODE_ADDALPHA, BLEND_MODE_BLEND, BLEND_MODE_ADD };
    static testCrowdModel_t t;
    static renderEntity_t entity;
    ri.MemAlloc = test_mem_alloc; ri.MemFree = test_mem_free;
    FOR_LOOP(i, sizeof(modes) / sizeof(*modes)) {
        test_crowd_model(&t);
        t.blended[0].blendMode = modes[i], t.blended[0].staticAlpha = 0.13f;
        entity = (renderEntity_t){ .model = &t.handle, .frame = 500, .oldframe = 500 };
        tr.viewDef = (viewDef_t){ .entities = &entity, .num_entities = 1, .time = 1000 };
        MDLX_InstanceBegin();
        inst.max_rows = 4; /* GL is mocked: no GL_MAX_TEXTURE_SIZE */
        MDLX_InstanceBegin();
        test_sample_count = 0;
        tr.render_phase = RENDER_PHASE_ALPHA;
        T_ASSERT(test_crowd_submit(&entity, &t.model));
        T_EQ(MDLX_InstanceStats().records, 1u);
        test_alpha_flush();
        T_FEQ(test_layer_weight(modes[i], inst.texels[inst.count - MDX_INSTANCE_RECORD_TEXELS], 1.0f), 0.13f, 0.0001f);
        MDLX_InstanceEnd();
        MDLX_InstanceShutdown();
    }
    tr.render_phase = RENDER_PHASE_SOLID;
}
