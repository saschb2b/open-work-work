/* #2799: Regression tests for PRE2 per-entity emission accumulators, sequence-safe frame wrap,
 * UV flipbook phases, and scene omni-light capacity & per-chunk selection. */

/* Two towers sharing one MDX model must not pool fractional emission into a shared accumulator:
 * at 0.5 particles/frame per tower, a shared accumulator phase-locks tower 2 to 2x rate while tower 1 starves. */
TEST(renderer_model, mdx_shared_emitter_keeps_independent_accumulators_per_entity) {
    mdxParticleEmitter_t emitter = { .node.node_id = 0, .LifeSpan = 1.0f, .EmissionRate = 31.25f,
        .Speed = 60.0f, .Time = 0.5f, .Alpha = {255, 255, 0}, .ParticleScaling = {10, 10, 10},
        .SegmentColor = {1,1,1, 1,1,1, 1,1,1}, .Rows = 1, .Columns = 1 };
    mdxModel_t model = { .emitters = &emitter };
    renderEntity_t tower1 = { .number = 201, .generation = 1, .frame = 100, .oldframe = 100, .scale = 1.0f };
    renderEntity_t tower2 = { .number = 202, .generation = 1, .frame = 100, .oldframe = 100, .scale = 1.0f };
    mat4_t m1, m2;
    viewDef_t saved = tr.viewDef;
    uint32_t spawned1 = 0, spawned2 = 0;

    Matrix4_identity(&m1); m1.v[12] = 100.0f;
    Matrix4_identity(&m2); m2.v[12] = 400.0f;
    Matrix4_identity(&node_matrices[0]);
    tr.viewDef.deltaTime = 16; /* 31.25 * 0.016 = 0.5 per tower per frame */
    FOR_LOOP(f, 10) {
        tr.viewDef.time = 1000 + f * 16;
        emit_count = 0;
        MDLX_RenderParticleEmitters(&tower1, &model, &m1);
        spawned1 += emit_count;
        emit_count = 0;
        MDLX_RenderParticleEmitters(&tower2, &model, &m2);
        spawned2 += emit_count;
    }
    T_EQ(spawned1, 5u);
    T_EQ(spawned2, 5u);
    tr.viewDef = saved;
}

/* A looping Stand sequence wrapping from end to start must advance forward, not lerp backwards
 * through mid-sequence keys (where emission rate or visibility may differ). */
TEST(renderer_model, mdx_pre2_loop_wrap_does_not_lerp_backwards_across_sequence) {
    uint8_t storage[sizeof(mdxKeyTrack_t) + 3 * (sizeof(int) + sizeof(float))] = { 0 };
    mdxKeyTrack_t *track = (mdxKeyTrack_t *)storage;
    mdxSequence_t seq = { .name = "Stand", .interval = { 1000, 2000 }, .flags = 0 };
    mdxParticleEmitter_t emitter = { .node.node_id = 0, .LifeSpan = 1.0f, .EmissionRate = 0.0f,
        .Speed = 60.0f, .Time = 0.5f, .Alpha = {255, 255, 0}, .ParticleScaling = {10, 10, 10},
        .SegmentColor = {1,1,1, 1,1,1, 1,1,1}, .Rows = 1, .Columns = 1, .keytracks.EmissionRate = track };
    mdxModel_t model = { .emitters = &emitter, .sequences = &seq, .num_sequences = 1 };
    renderEntity_t entity = { .number = 205, .generation = 1, .oldframe = 1950, .frame = 1050, .scale = 1.0f };
    mat4_t m;
    viewDef_t saved = tr.viewDef;
    struct { int t; float v; } const keys[3] = { { 1000, 100.0f }, { 1500, 0.0f }, { 1950, 100.0f } };

    track->keyframeCount = 3; track->datatype = TDATA_FLOAT1; track->linetype = TRACK_LINEAR;
    track->globalSeqId = UINT32_MAX;
    FOR_LOOP(i, 3) memcpy((uint8_t *)track->values + i * (sizeof(int) + sizeof(float)), &keys[i], sizeof(keys[i]));
    Matrix4_identity(&m); Matrix4_identity(&node_matrices[0]);
    tr.viewDef.time = 2000; tr.viewDef.deltaTime = 20; tr.viewDef.lerpfrac = 0.5f;
    emit_count = 0;
    MDLX_RenderParticleEmitters(&entity, &model, &m);
    /* Forward wrap midpoint between 1950 and 1050 across [1000,2000) is 1000 (rate 100 -> 2 spawns).
     * Backward LerpNumber(1950, 1050, 0.5) evaluated 1500 (rate 0 -> 0 spawns). */
    T_EQ(emit_count, 2u);
    MDLX_ResetEmitterAccumulators();
    tr.viewDef = saved;
}

/* PRE2 emitters with authored LifeSpanUVAnim/DecayUVAnim and TailUVAnim/TailDecayUVAnim
 * must populate cparticle_t two-phase flipbook curves separately for head and tail quads,
 * and scale particle size and gravity with the emitter matrix scale. */
TEST(renderer_model, mdx_pre2_applies_head_and_tail_uv_anim_phases_and_scale) {
    mdxParticleEmitter_t emitter = {
        .node.node_id = 0, .LifeSpan = 1.2f, .EmissionRate = 50.0f, .Speed = 100.0f, .Gravity = 40.0f,
        .FrameFlags = BZ_MDX_PARTICLE_BOTH, .TailLength = 0.25f, .Time = 0.35f,
        .Alpha = {255, 255, 0}, .ParticleScaling = {20.0f, 30.0f, 10.0f},
        .SegmentColor = {1,1,1, 1,1,1, 1,1,1}, .Rows = 8, .Columns = 8,
        .LifeSpanUVAnim = { 0, 30, 1 }, .DecayUVAnim = { 31, 50, 1 },
        .TailUVAnim = { 0, 3, 2 }, .TailDecayUVAnim = { 4, 7, 1 },
    };
    mdxModel_t model = { .emitters = &emitter };
    renderEntity_t entity = { .number = 206, .generation = 1, .frame = 100, .oldframe = 100, .scale = 1.5f };
    mat4_t m;
    viewDef_t saved = tr.viewDef;

    MDLX_ResetEmitterAccumulators();
    Matrix4_identity(&m);
    m.v[0] = m.v[5] = m.v[10] = 1.5f;
    Matrix4_identity(&node_matrices[0]);
    tr.viewDef.time = 3000; tr.viewDef.deltaTime = 20;
    emit_count = 0;
    MDLX_RenderParticleEmitters(&entity, &model, &m);
    T_EQ(emit_count, 2u);
    /* Head quad uses LifeSpanUVAnim / DecayUVAnim; tail quad uses TailUVAnim / TailDecayUVAnim. */
    T_ASSERT(emitted[0].use_uv_phases);
    T_EQ(emitted[0].uv_life_start, 0u); T_EQ(emitted[0].uv_life_end, 30u); T_EQ(emitted[0].uv_life_repeat, 1u);
    T_EQ(emitted[0].uv_decay_start, 31u); T_EQ(emitted[0].uv_decay_end, 50u); T_EQ(emitted[0].uv_decay_repeat, 1u);
    T_ASSERT(emitted[1].use_uv_phases);
    T_EQ(emitted[1].uv_life_start, 0u); T_EQ(emitted[1].uv_life_end, 3u); T_EQ(emitted[1].uv_life_repeat, 2u);
    T_EQ(emitted[1].uv_decay_start, 4u); T_EQ(emitted[1].uv_decay_end, 7u); T_EQ(emitted[1].uv_decay_repeat, 1u);
    /* Gravity and size scale with the 1.5x emitter matrix scale. */
    T_FEQ(emitted[0].accel.z, -60.0f, 0.01f);
    T_FEQ(emitted[0].size[1] * emitted[0].size_value_scale, 45.0f, 0.25f);
    MDLX_ResetEmitterAccumulators();
    tr.viewDef = saved;
}

/* #2799: per-chunk omni light selection, >64 light capacity with camera-nearest retention,
 * and 24-light terrain packing (1 sun + 23 omni per 8x8 chunk). */
TEST(renderer_model, terrain_scene_lights_select_strongest_per_chunk_and_exceed_global_eight_limit) {
    struct render_globals saved = tr;
    rModelLight_t out[BZ_TERRAIN_LIGHT_MAX];
    terrainLighting_t terrain = { 0 };
    defaultProg_t shader = { 0 };

    tr.render_phase = RENDER_PHASE_SOLID;
    tr.viewDef.rdflags = 0;
    tr.viewDef.camerastate[0].origin = (vec3_t){ 0.0f, 0.0f, 0.0f };
    MDLX_SceneLightsBeginView();

    /* 5x5 grid of 25 torches spanning (-480..480, -480..480), plus a far cluster at x = 4000. */
    FOR_LOOP(iy, 5) FOR_LOOP(ix, 5) {
        rModelLight_t l = {
            .pos = { -480.0f + ix * 240.0f, -480.0f + iy * 240.0f, 90.0f },
            .color = { 1.0f, 1.0f, 1.0f }, .atten_start = 80.0f, .intensity = 10.0f,
            .type = R_MODEL_LIGHT_OMNI,
        };
        MDLX_SceneLightsAdd(&l, 1);
    }
    FOR_LOOP(k, 4) {
        rModelLight_t far_l = {
            .pos = { 4000.0f + k * 128.0f, 0.0f, 90.0f },
            .color = { 1.0f, 1.0f, 1.0f }, .atten_start = 80.0f, .intensity = 10.0f,
            .type = R_MODEL_LIGHT_OMNI,
        };
        MDLX_SceneLightsAdd(&far_l, 1);
    }
    T_EQ(MDLX_SceneLightsCount(), 29);

    /* Center chunk (-512..512)^2 gets up to BZ_TERRAIN_LIGHT_MAX - 1 = 23 omni lights (not old 7). */
    box3_t const center_chunk = { .min = { -512.0f, -512.0f, 0.0f }, .max = { 512.0f, 512.0f, 64.0f } };
    int const n_center = MDLX_SceneLightsForBox(&center_chunk, MDLX_TERRAIN_LIGHT_SHARE, out, BZ_TERRAIN_LIGHT_MAX - 1);
    T_EQ(n_center, BZ_TERRAIN_LIGHT_MAX - 1);

    /* Far chunk around x=4000 gets its own 4 lights even when camera origin is at (0,0,0),
     * while lights from the center grid (~3500 units away, share ~0.002 < 0.005) are excluded. */
    box3_t const far_chunk = { .min = { 3900.0f, -512.0f, 0.0f }, .max = { 4600.0f, 512.0f, 64.0f } };
    int const n_far = MDLX_SceneLightsForBox(&far_chunk, MDLX_TERRAIN_LIGHT_SHARE, out, BZ_TERRAIN_LIGHT_MAX - 1);
    T_EQ(n_far, 4);
    FOR_LOOP(i, n_far) T_ASSERT(out[i].pos.x >= 3999.0f);

    /* Packing 1 sun + 23 omni lights into sd_default succeeds cleanly. */
    terrain.count = 1 + (uint32_t)n_center;
    terrain.lights[0] = (rModelLight_t){ .dir = { 0, 0, 1 }, .color = { 1, 1, 1 }, .intensity = 1.0f,
                                         .type = R_MODEL_LIGHT_DIRECT };
    FOR_LOOP(i, n_center) terrain.lights[1 + i] = out[i % n_far];
    R_SetTerrainLighting(&shader, &terrain);
    T_EQ(shader.state.lightCount, BZ_TERRAIN_LIGHT_MAX);

    /* Overflow past MDLX_SCENE_LIGHTS_MAX (256): closer lights evict farther ones instead of being dropped. */
    MDLX_SceneLightsBeginView();
    FOR_LOOP(i, MDLX_SCENE_LIGHTS_MAX + 16) {
        /* Insert farthest first, closest last: the last 16 (nearest camera) must survive. */
        float const x = 50000.0f - (float)i * 100.0f;
        rModelLight_t l = { .pos = { x, 0.0f, 90.0f }, .color = { 1, 1, 1 },
                            .atten_start = 80.0f, .intensity = 10.0f, .type = R_MODEL_LIGHT_OMNI };
        MDLX_SceneLightsAdd(&l, 1);
    }
    T_EQ(MDLX_SceneLightsCount(), MDLX_SCENE_LIGHTS_MAX);
    T_EQ(MDLX_SceneLightsNear(&tr.viewDef.camerastate[0].origin, 0.0f, out, 1), 1);
    T_FEQ(out[0].pos.x, 50000.0f - (float)(MDLX_SCENE_LIGHTS_MAX + 15) * 100.0f, 0.1f);

    /* Leave double buffer clean in non-view mode for subsequent tests. */
    MDLX_SceneLightsBegin();
    MDLX_SceneLightsBegin();
    tr = saved;
}
