/*
 * test_mdx_additive.inc - included by test_mdx_geoset.c, whose R_Call records glBlendFunc and glDepthMask. An
 * RF_ADDITIVE entity (a dissipating Hero, an ethereal unit; #2177, #2215) adds every layer onto the scene with
 * GL_SRC_ALPHA, GL_ONE and no depth write, weighted by its alpha once; Modulate layers, which only darken, are left
 * out; it is alpha work and never instanced.
 */

TEST(mdx_geoset, additive_entity_adds_every_layer_weighted_once) {
    BLEND_MODE const modes[] = { BLEND_MODE_NONE, BLEND_MODE_ALPHAKEY, BLEND_MODE_BLEND, BLEND_MODE_ADD };
    mdxTexture_t texture = { 0 };
    modelProg_t shader = { 0 };
    uint32_t vao = 1;
    mdxMaterialLayer_t layer;
    mdxMaterial_t material;
    mdxGeoset_t geoset;
    mdxModel_t model = { .materials = &material, .geosets = &geoset, .textures = &texture, .num_textures = 1 };

    mdlx.shader = &shader; tr.render_phase = RENDER_PHASE_SOLID; /* the alpha pass draws the same layers, later */
    FOR_LOOP(i, sizeof(modes) / sizeof(*modes)) {
        layer = (mdxMaterialLayer_t){ .blendMode = modes[i], .staticAlpha = 1.0f, .transformId = UINT32_MAX };
        material = (mdxMaterial_t){ .layers = &layer, .num_layers = 1 };
        geoset = (mdxGeoset_t){ .material = &material, .num_triangles = 3, .num_texcoordChannels = 1, .vaos = &vao,
                                .vaos_count = 1 };
        draw_count = 0, test_blend[0] = 0, test_depth_write = true;
        MDLX_RenderGeoset(&(mdxGeosetDraw_t){ .model = &model, .geoset = &geoset, .material = &material,
                                              .tint = { 1, 1, 1, 0.5f }, .additive = true });
        T_EQ(draw_count, 1u);
        T_STREQ(test_blend, "GL_SRC_ALPHA, GL_ONE");
        T_ASSERT(!test_depth_write);
        T_FEQ(shader.state.geosetColor.x, 1.0f, 0.0001f); /* the colour is weighed by the source alpha alone */
        T_ASSERT(!shader.state.alphaKey);
        T_FEQ(shader.state.alphaCutoff, ALPHA_CUT_BLEND, 0);
        T_FEQ(shader.state.geosetColor.w, 0.5f, 0.0001f);
    }
    layer = (mdxMaterialLayer_t){ .blendMode = BLEND_MODE_MODULATE, .staticAlpha = 1.0f, .transformId = UINT32_MAX };
    draw_count = 0;
    MDLX_RenderGeoset(&(mdxGeosetDraw_t){ .model = &model, .geoset = &geoset, .material = &material,
                                          .tint = { 1, 1, 1, 1 }, .additive = true });
    T_EQ(draw_count, 0u);
    mdlx.shader = NULL;
}

TEST(mdx_geoset, additive_entity_is_alpha_work_and_not_instanced) {
    static testCrowdModel_t t;
    static renderEntity_t entity;
    mdxMaterialLayer_t opaque = { .blendMode = BLEND_MODE_NONE };
    mdxMaterial_t material = { .num_layers = 1, .layers = &opaque };
    mdxGeoset_t geoset = { 0 };
    mdxModel_t model = { .materials = &material, .geosets = &geoset };

    entity = (renderEntity_t){ .flags = RF_ADDITIVE };
    T_ASSERT(MDLX_ModelHasAlphaWork(&entity, &model));
    entity.flags = 0;
    T_ASSERT(!MDLX_ModelHasAlphaWork(&entity, &model));

    ri.MemAlloc = test_mem_alloc, ri.MemFree = test_mem_free;
    test_crowd_model(&t);
    entity = (renderEntity_t){ .model = &t.handle, .frame = 500, .oldframe = 500 };
    tr.viewDef = (viewDef_t){ .entities = &entity, .num_entities = 1, .time = 1000 };
    tr.render_phase = RENDER_PHASE_SOLID;
    MDLX_InstanceBegin();
    inst.max_rows = 4;
    MDLX_InstanceBegin();
    entity.flags = RF_ADDITIVE;
    T_ASSERT(!test_crowd_submit(&entity, &t.model));
    entity.flags = 0;
    T_ASSERT(test_crowd_submit(&entity, &t.model));
    MDLX_InstanceEnd();
    MDLX_InstanceShutdown();
}
