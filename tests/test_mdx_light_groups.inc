/* 1.29.2 lights a mesh of one matrix group by the inverse of its bone's matrix and one of several groups by the matrix
 * itself (#3105; the rule's pixels: test_model_bone_light.inc). Both ways to draw a mesh tell the shader which it is. */
TEST(mdx_geoset, the_shader_learns_whether_a_mesh_has_several_matrix_groups) {
    static testCrowdModel_t t;
    static renderEntity_t entity;
    modelProg_t shader = { 0 };
    ri.MemAlloc = test_mem_alloc; ri.MemFree = test_mem_free;
    test_crowd_model(&t);
    t.materials[0].num_layers = 1;
    entity = (renderEntity_t){ .model = &t.handle, .frame = 500, .oldframe = 500 };
    tr.viewDef = (viewDef_t){ .entities = &entity, .num_entities = 1, .time = 1000 };
    for (int groups = 3; groups >= 0; groups--) {
        t.geosets[0].num_matrixGroupSizes = groups;
        mdxLayerDraw_t const draw = { .state = { .shader = &shader, .model = &t.model, .layer = t.opaque },
                                      .geoset = &t.geosets[0], .vao = t.vao };
        tr.render_phase = RENDER_PHASE_SOLID;
        draw_count = 0;
        MDLX_DrawLayer(&draw);
        T_EQ(shader.state.manyGroups, groups > 1);
        MDLX_InstanceBegin();
        inst.max_rows = 4; /* GL is mocked: no GL_MAX_TEXTURE_SIZE */
        MDLX_InstanceBegin();
        T_ASSERT(test_crowd_submit(&entity, &t.model));
        MDLX_InstanceFlush();
        T_EQ(test_instanced_shader.state.manyGroups, groups > 1);
        MDLX_InstanceEnd();
    }
    MDLX_InstanceShutdown();
}
