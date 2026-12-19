/* Issue #3109: art at a hand or weapon stood upright whatever the bone did. 1.29.2 turns it with the bone
 * (input-effect-scale.j, stage s2), and draws it at the unit's scale, which the game puts in the art's snapshot. */
TEST(renderer_game, socket_art_turns_and_scales_with_the_parents_bone) {
    struct render_globals saved = tr;
    uint8_t turn_bytes[sizeof(mdxKeyTrack_t) + sizeof(int) + sizeof(quaternion_t)] = { 0 };
    uint8_t grow_bytes[sizeof(mdxKeyTrack_t) + sizeof(int) + sizeof(vec3_t)] = { 0 };
    mdxKeyTrack_t *turn = (mdxKeyTrack_t *)turn_bytes, *grow = (mdxKeyTrack_t *)grow_bytes;
    quaternion_t const quarter = { 0.0f, 0.70710678f, 0.0f, 0.70710678f }; /* 90 degrees about Y: +X points down */
    vec3_t const half = { 0.5f, 0.5f, 0.5f };
    mdxSequence_t seq = { .interval = { 0, 1000 } };
    mdxNode_t bone = { .node_id = 0, .parent_id = UINT32_MAX, .rotation = turn, .scale = grow };
    mdxAttachment_t hand = { .node = { .node_id = 1, .parent_id = 0, .name = "Hand Left Ref" } };
    vec3_t pivots[] = { { 0, 0, 50 }, { 0, 10, 50 } };
    mdxModel_t mdx = { .attachments = &hand, .pivots = pivots, .num_pivots = 2, .sequences = &seq, .num_sequences = 1 };
    model_t model = { .modeltype = ID_MDLX, .mdx = &mdx };
    renderEntity_t entities[2] = {
        { .origin = { 100, 200, 10 }, .model = &model, .number = 5, .scale = 2 },
        { .origin = { 100, 200, 10 }, .number = 6, .scale = 2, .attachment_entity = 5, .attachment_name = "Hand Left" },
    };
    mat4_t matrix;

    *turn = (mdxKeyTrack_t){ .keyframeCount = 1, .datatype = TDATA_FLOAT4, .globalSeqId = UINT32_MAX };
    memcpy(((mdxKeyFrame_t *)turn->values)->data, &quarter, sizeof(quarter));
    *grow = (mdxKeyTrack_t){ .keyframeCount = 1, .datatype = TDATA_FLOAT3, .globalSeqId = UINT32_MAX };
    memcpy(((mdxKeyFrame_t *)grow->values)->data, &half, sizeof(half));
    mdx.nodes[0] = mdx.node_list[0] = &bone;
    mdx.nodes[1] = mdx.node_list[1] = &hand.node;
    mdx.num_nodes = 2;
    tr.viewDef.entities = entities; tr.viewDef.num_entities = 2; tr.viewDef.time = 5678;
    T_ASSERT(R_W3ResolveAttachmentMatrix(&entities[1], &matrix));
    /* The bone halves the art and its quarter turn lays its nose down. This program's R_GetEntityMatrix leaves the
     * parent's scale out, so the socket's place does too. */
    float const expected[] = { 0, 0, -0.5f, 0, 0, 0.5f, 0, 0, 0.5f, 0, 0, 0, 100, 205, 60, 1 };
    FOR_LOOP(i, 16) T_FEQ(matrix.v[i], expected[i], 0.001f);

    /* The art's snapshot says twice its unit's scale: it is drawn twice as large as the socket alone makes it. */
    entities[1].scale = 4;
    T_ASSERT(R_W3ResolveAttachmentMatrix(&entities[1], &matrix));
    T_FEQ(matrix.v[2], -1.0f, 0.001f);
    T_FEQ(matrix.v[5], 1.0f, 0.001f);

    /* The art of a unit whose snapshot has no size yet must not divide by it. */
    entities[0].scale = 0;
    T_ASSERT(R_W3ResolveAttachmentMatrix(&entities[1], &matrix));
    FOR_LOOP(i, 16) T_ASSERT(isfinite(matrix.v[i]));
    tr = saved;
}
