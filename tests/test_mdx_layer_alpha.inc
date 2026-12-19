/*
 * test_mdx_layer_alpha.inc - included by test_mdx_geoset.c, whose translation unit holds the geoset and instance
 * draw paths' statics. A layer's alpha goes into the alpha of what it draws and nowhere else (#959, #3162,
 * tools/parity/probes/alpha-cuts.py): the blend of Blend, Additive and AddAlpha weighs the colour by it once, and None
 * and the modulating modes look the same at any layer alpha. Circle of Power's rune star is an Add Alpha layer whose KMTA
 * runs from 0.45 down to 0.13; 1.29.2 shows it plainly at 0.13, ours added 0.13 squared of its colour. A modulating
 * layer at 0.5 darkened the ground twice as much as in 1.29.2.
 */
static BLEND_MODE const test_layer_modes[] = { BLEND_MODE_NONE, BLEND_MODE_ALPHAKEY, BLEND_MODE_BLEND, BLEND_MODE_ADD,
                                               BLEND_MODE_ADDALPHA, BLEND_MODE_MODULATE, BLEND_MODE_MODULATE_2X };
static cstring_t const test_layer_blends[] = { "GL_ONE, GL_ZERO", NULL, "GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA",
                                               "GL_SRC_ALPHA, GL_ONE", "GL_SRC_ALPHA, GL_ONE", "GL_DST_COLOR, GL_ZERO",
                                               "GL_DST_COLOR, GL_SRC_COLOR" }; /* alpha key's is R_SetAlphaKeyState's */

TEST(mdx_geoset, layer_alpha_goes_into_the_alpha_alone) {
    mdxTexture_t texture = { 0 };
    modelProg_t shader = { 0 };
    uint32_t vao = 1;
    mdxMaterialLayer_t layer;
    mdxMaterial_t material;
    mdxGeoset_t geoset;
    mdxModel_t model = { .materials = &material, .geosets = &geoset, .textures = &texture, .num_textures = 1 };

    mdlx.shader = &shader; tr.render_phase = RENDER_PHASE_SOLID; /* the alpha pass draws the same layers, later */
    FOR_LOOP(i, sizeof(test_layer_modes) / sizeof(*test_layer_modes)) {
        layer = (mdxMaterialLayer_t){ .blendMode = test_layer_modes[i], .staticAlpha = 0.13f, .transformId = UINT32_MAX };
        material = (mdxMaterial_t){ .layers = &layer, .num_layers = 1 };
        geoset = (mdxGeoset_t){ .material = &material, .num_triangles = 3, .num_texcoordChannels = 1, .vaos = &vao,
                                .vaos_count = 1 };
        draw_count = 0;
        MDLX_RenderGeoset(&(mdxGeosetDraw_t){ .model = &model, .geoset = &geoset, .material = &material,
                                              .tint = { 1, 1, 1, 1 } });
        T_EQ(draw_count, 1u);
        T_FEQ(shader.state.geosetColor.x, 1.0f, 0.0001f);
        T_FEQ(shader.state.geosetColor.w, 0.13f, 0.0001f);
        if (test_layer_blends[i]) T_STREQ(test_blend, test_layer_blends[i]);
        T_FEQ(shader.state.alphaCutoff, R_AlphaCutoff(test_layer_modes[i]), 0);
    }
    mdlx.shader = NULL;
}

/* The instanced path folds it into each record's colour. */
TEST(mdx_instance, layer_alpha_goes_into_the_alpha_alone) {
    BLEND_MODE const modes[] = { BLEND_MODE_BLEND, BLEND_MODE_ADD, BLEND_MODE_ADDALPHA, BLEND_MODE_MODULATE };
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
        T_FEQ(inst.texels[inst.count - MDX_INSTANCE_RECORD_TEXELS].x, 1.0f, 0.0001f);
        T_FEQ(inst.texels[inst.count - MDX_INSTANCE_RECORD_TEXELS].w, 0.13f, 0.0001f);
        MDLX_InstanceEnd();
        MDLX_InstanceShutdown();
    }
    tr.render_phase = RENDER_PHASE_SOLID;
}

/* A ribbon's picture does not move with the texture animation of the layer drawn before it (#3162). */
TEST(mdx_geoset, a_ribbon_has_no_texture_matrix_of_another) {
    modelProg_t shader = { .state.uvMatrix = { .v = { 2, 0, 0, 0, 2, 0, 0.4f, 0.4f, 1 } } };
    mat3_t const still = { .v = { 1, 0, 0, 0, 1, 0, 0, 0, 1 } };
    mdxTexture_t texture = { 0 };
    mdxMaterialLayer_t layer = { .blendMode = BLEND_MODE_ADD };
    mdxMaterial_t material = { .layers = &layer, .num_layers = 1 };
    mdxModel_t model = { .textures = &texture, .num_textures = 1 };
    vertex_t verts[6] = { 0 };

    mdlx.shader = &shader; tr.render_phase = RENDER_PHASE_ALPHA;
    draw_count = 0;
    MDLX_DrawRibbonVerts(&model, verts, 6, &material, 0);
    T_EQ(draw_count, 1u);
    T_EQ(memcmp(&shader.state.uvMatrix, &still, sizeof(still)), 0);
    T_FEQ(shader.state.alphaCutoff, ALPHA_CUT_BLEND, 0);
    mdlx.shader = NULL; tr.render_phase = RENDER_PHASE_SOLID;
}
