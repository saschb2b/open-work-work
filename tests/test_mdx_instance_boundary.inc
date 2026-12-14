/* A model 64 or more outside the playable area draws black where visible (#1766). The weight is one per model
 * (R_W3BoundaryObject, tested in test-renderer-fow); an instanced unit carries it in its draw record's second texel,
 * z, which the model program hands to its object fog with the fog coordinate (v_texcoord2.z). */
TEST(mdx_instance, a_boundary_models_draw_record_carries_its_weight) {
    static testCrowdModel_t t;
    static renderEntity_t entities[2];
    ri.MemAlloc = test_mem_alloc; ri.MemFree = test_mem_free;
    test_crowd_model(&t);
    entities[0] = (renderEntity_t){ .model = &t.handle, .origin = { 0, 0, 0 }, .frame = 500, .oldframe = 500 };
    entities[1] = (renderEntity_t){ .model = &t.handle, .origin = { MDX_TEST_BOUNDARY_X, 0, 0 }, .frame = 500,
                                    .oldframe = 500 };
    tr.viewDef = (viewDef_t){ .entities = entities, .num_entities = 2, .time = 1000 };
    MDLX_InstanceBegin();
    inst.max_rows = 4; /* GL is mocked: no GL_MAX_TEXTURE_SIZE */
    MDLX_InstanceBegin();
    tr.render_phase = RENDER_PHASE_SOLID;
    FOR_LOOP(i, 2) T_ASSERT(test_crowd_submit(&entities[i], &t.model));
    uint32_t const records = MDLX_InstanceStats().records;
    MDLX_InstanceFlush();
    vec4_t const *record = inst.texels + inst.count - records * MDX_INSTANCE_RECORD_TEXELS;
    uint32_t outside = 0;
    FOR_LOOP(i, records) {
        float const weight = record[i * MDX_INSTANCE_RECORD_TEXELS + 1].z;
        T_ASSERT(weight == 0.0f || weight == 1.0f);
        outside += weight == 1.0f;
    }
    T_EQ(outside, records / 2); /* the one outside, in each of its layers' batches */
    MDLX_InstanceEnd();
    MDLX_InstanceShutdown();
}
