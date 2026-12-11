/* test_renderer_fps_opts.inc - regression coverage for default-settings FPS optimizations:
 * grid-aligned splat cache hash avalanche, empty blight generation caching, Classic vs Enhanced
 * shadow shader selection, and MDX cross-frame TRS caching/invalidation. */

TEST(renderer_terrain, splat_cache_hash_distributes_grid_aligned_coordinates) {
    uint8_t seen[SPLAT_CACHE_SETS] = { 0 };
    uint32_t distinct = 0;

    /* Grid-aligned trees and buildings have IEEE-754 floats whose low mantissa bits are zero.
     * Without finalizer avalanche, masking with (SPLAT_CACHE_SETS - 1) collapsed all of them
     * into one set and thrashed the 4-way splat geometry cache every frame. */
    FOR_LOOP(ty, 16) FOR_LOOP(tx, 8) {
        vec2_t const mins = { (float)(tx * 128), (float)(ty * 128) };
        vec2_t const maxs = { mins.x + 256.0f, mins.y + 256.0f };
        uint32_t const set = R_SplatCacheHash(&mins, &maxs);
        T_ASSERT(set < SPLAT_CACHE_SETS);
        if (!seen[set]) {
            seen[set] = 1;
            distinct++;
        }
    }
    T_ASSERT(distinct >= 100u);
}

TEST(renderer_terrain, empty_blight_layer_caches_generation_and_rebuilds_on_change) {
    war3mapVertex_t verts[16] = { 0 };
    war3map_t map = { .width = 4, .height = 4, .vertices = verts };
    war3map_t const *saved_world = tr.world;
    viewDef_t const saved_view = tr.viewDef;
    refImport_t const saved_ri = ri;
    texture_t *saved_tex = texture_load_result;
    texture_t blight_tex = { .width = 16, .height = 16, .texid = 91 };
    uint8_t mask_data[9] = { 0 };

    FOR_LOOP(i, 16) verts[i].accurate_height = 8192;
    ri.MemAlloc = test_alloc;
    ri.MemFree = test_free;
    tr.world = &map;
    texture_load_result = &blight_tex;
    R_ResetBlightCache();

    tr.viewDef.terrain_mask = (terrainMask_t){
        .width = 3, .height = 3, .generation = 1,
        .origin = { 0, 0 }, .cell_size = TILE_SIZE, .cells = mask_data,
    };
    R_UpdateBlightLayer();
    T_ASSERT(blight_layer_valid);
    T_EQ(blight_layer_generation, 1u);
    T_NULL(blight_layer.buffer);

    /* Second frame with the same empty generation stays cached without allocating a VAO. */
    R_UpdateBlightLayer();
    T_ASSERT(blight_layer_valid);
    T_EQ(blight_layer_generation, 1u);
    T_NULL(blight_layer.buffer);

    /* Painting blight and advancing the generation invalidates the cached empty state and bakes. */
    mask_data[4] = 1;
    tr.viewDef.terrain_mask.generation = 2;
    R_UpdateBlightLayer();
    T_ASSERT(blight_layer_valid);
    T_EQ(blight_layer_generation, 2u);
    T_ASSERT(blight_layer.buffer != NULL);
    T_ASSERT(blight_layer.num_vertices > 0u);

    R_ResetBlightCache();
    tr.world = saved_world;
    tr.viewDef = saved_view;
    texture_load_result = saved_tex;
    ri = saved_ri;
}

TEST(renderer_shader, wc3_shadow_shader_switches_between_classic_and_enhanced) {
    sceneLight_t const saved_scene = tr.scene;
    texture_t tex = { .width = 16, .height = 16 };
    reset_shader();

    tr.scene.mode = LIGHTING_CLASSIC;
    splat_shader_t *classic = R_W3ShadowShader(&tex);
    T_ASSERT(classic == R_SPLAT_SHADER(&w3_shadow_shader));
    T_ASSERT(w3_shadow_shader.prog.progid != 0);
    T_EQ(w3_shadow_shader_enhanced.prog.progid, 0u);

    tr.scene.mode = LIGHTING_ENHANCED;
    splat_shader_t *enhanced = R_W3ShadowShader(&tex);
    T_ASSERT(enhanced == R_SPLAT_SHADER(&w3_shadow_shader_enhanced));
    T_ASSERT(enhanced != classic);
    T_ASSERT(w3_shadow_shader_enhanced.prog.progid != 0);

    int const deleted = deleted_programs;
    R_W3ShutdownShadowShader();
    T_EQ(deleted_programs, deleted + 2);
    T_EQ(w3_shadow_shader.prog.progid, 0u);
    T_EQ(w3_shadow_shader_enhanced.prog.progid, 0u);
    tr.scene = saved_scene;
}

TEST(renderer_model, mdx_trs_cache_matches_uncached_and_forgets_on_release) {
    struct { mdxKeyTrack_t track; uint8_t bytes[2 * (sizeof(int) + sizeof(vec3_t))]; } tr_buf = { 0 };
    mdxKeyTrack_t *translation = &tr_buf.track;
    vec3_t positions[2] = { { 0.0f, 0.0f, 0.0f }, { 20.0f, 40.0f, 60.0f } };
    mdxSequence_t seq = { .interval = { 0, 200 } };
    mdxNode_t node = { .node_id = 0, .parent_id = UINT32_MAX, .flags = MDLXNODE_CachedTrs, .translation = translation };
    mdxModel_t model = { .num_nodes = 1, .num_trs_nodes = 1, .num_sequences = 1, .sequences = &seq, .flags_baked = true };
    refImport_t const saved_ri = ri;
    mat4_t identity;

    ri.MemAlloc = test_alloc;
    ri.MemFree = test_free;
    translation->keyframeCount = 2;
    translation->datatype = TDATA_FLOAT3;
    translation->linetype = TRACK_LINEAR;
    translation->globalSeqId = UINT32_MAX;
    FOR_LOOP(i, 2) {
        mdxKeyFrame_t *key = (mdxKeyFrame_t *)((uint8_t *)translation->values + i * (sizeof(int) + sizeof(vec3_t)));
        key->time = 200 * (int)i;
        memcpy(key->data, &positions[i], sizeof(positions[i]));
    }
    model.nodes[0] = model.node_list[0] = &node;
    model.trs_node_list[0] = 0;
    Matrix4_identity(&identity);
    MDLX_ForgetTrsModel(&model);

    /* View 1: cold miss populates the cross-frame TRS cache. */
    MDLX_ViewPoseBegin();
    MDLX_BindBoneMatrices(&model, &identity, 100, 100);
    MDLX_ViewPoseEnd();
    T_FEQ(node_matrices[0].v[12], 10.0f, 0.001f);
    T_FEQ(node_matrices[0].v[13], 20.0f, 0.001f);
    T_FEQ(node_matrices[0].v[14], 30.0f, 0.001f);

    /* Mutate the underlying keyframe without forgetting: View 2 must serve the cached TRS. */
    vec3_t const updated = { 80.0f, 100.0f, 120.0f };
    mdxKeyFrame_t *key1 = (mdxKeyFrame_t *)((uint8_t *)translation->values + (sizeof(int) + sizeof(vec3_t)));
    memcpy(key1->data, &updated, sizeof(updated));
    MDLX_ViewPoseBegin();
    MDLX_BindBoneMatrices(&model, &identity, 100, 100);
    MDLX_ViewPoseEnd();
    T_FEQ(node_matrices[0].v[12], 10.0f, 0.001f);
    T_FEQ(node_matrices[0].v[13], 20.0f, 0.001f);
    T_FEQ(node_matrices[0].v[14], 30.0f, 0.001f);

    /* Forgetting the model invalidates cached entries so View 3 recomputes from the updated track. */
    MDLX_ForgetTrsModel(&model);
    MDLX_ViewPoseBegin();
    MDLX_BindBoneMatrices(&model, &identity, 100, 100);
    MDLX_ViewPoseEnd();
    T_FEQ(node_matrices[0].v[12], 40.0f, 0.001f);
    T_FEQ(node_matrices[0].v[13], 50.0f, 0.001f);
    T_FEQ(node_matrices[0].v[14], 60.0f, 0.001f);

    MDLX_ForgetTrsModel(&model);
    MDLX_ReleasePoseSamples();
    ri = saved_ri;
}
