/* #1161. A live ribbon's stamp belongs to the last alpha pass while the next solid pass draws.
 * The first model of the new frame must not draw a second copy under the previous camera. */
TEST(renderer_model, live_ribbon_waits_for_world_alpha_before_detaching) {
    mdxRibbonEmitter_t ribbon = { .heightAbove = 10, .heightBelow = 10, .alpha = 1,
        .color = { 1, 1, 1 }, .lifespan = 0.6f, .emissionRate = 30, .rows = 1, .columns = 1 };
    mdxModel_t mdx = { .ribbons = &ribbon };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    renderEntity_t entity = { .number = 35, .model = &model, .scale = 1 };
    viewDef_t const saved = tr.viewDef;
    render_phase_t const phase = tr.render_phase;
    mat4_t matrix;
    vertex_t verts[64];

    Matrix4_identity(&matrix);
    Matrix4_identity(&node_matrices[0]);
    ri.MemAlloc = test_alloc;
    ri.MemFree = test_free;
    tr.viewDef = (viewDef_t){ .time = 7100, .deltaTime = 100 };
    tr.render_phase = RENDER_PHASE_ALPHA;
    MDLX_EmitRibbonVertices(&mdx, &entity, &matrix, &ribbon, verts, 64);
    tr.viewDef.time += 100;
    T_ASSERT(MDLX_EmitRibbonVertices(&mdx, &entity, &matrix, &ribbon, verts, 64) > 0);

    tr.viewDef.time += 100;
    tr.render_phase = RENDER_PHASE_SOLID;
    R_RenderModel(&entity);
    T_EQ(MDLX_DetachedRibbonCount(), 0u);
    tr.render_phase = RENDER_PHASE_ALPHA;
    MDLX_EmitRibbonVertices(&mdx, &entity, &matrix, &ribbon, verts, 64);
    R_DrawAlphaSurfaces();
    T_EQ(MDLX_DetachedRibbonCount(), 0u);

    tr.viewDef.time += 100;
    tr.viewDef.rdflags = RDF_NOWORLDMODEL | RDF_USE_ENTITY_CAMERA;
    R_DrawAlphaSurfaces();
    T_EQ(MDLX_DetachedRibbonCount(), 0u);
    tr.viewDef.rdflags = 0;
    R_DrawAlphaSurfaces();
    T_EQ(MDLX_DetachedRibbonCount(), 1u);
    FOR_LOOP(i, 8) {
        tr.viewDef.time += 100;
        R_DrawAlphaSurfaces();
        if (i >= 6) T_EQ(MDLX_DetachedRibbonCount(), 0u);
    }
    MDLX_ForgetRibbonModel(&mdx);
    test_free(mdx.ribbon_states->trails);
    test_free(mdx.ribbon_states);
    tr.render_phase = phase;
    tr.viewDef = saved;
}
