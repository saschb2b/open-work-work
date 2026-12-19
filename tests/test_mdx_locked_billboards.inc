/* Bones that turn to the camera about one axis only (#3145), as tools/parity/probes/billboard-axes.py shows them in 1.29.2. */
typedef struct {
    cstring_t name;
    uint32_t flag; // the bone's
    float pitch; // degrees; 304 looks from the south as the game does, 270 straight down
    vec3_t parent, entity; // degrees about x, y and z
    vec3_t x, y, z; // where the bone's axes point in the world
} testLockedBone_t;

static testLockedBone_t const test_locked_bones[] = {
    { "x", MDLXNODE_BillboardedLockX, 304, {0}, {0}, {1, 0, 0}, {0, -.5592f, .8290f}, {0, .8290f, .5592f} },
    { "y", MDLXNODE_BillboardedLockY, 304, {0}, {0}, {0, 0, 1}, {0, 1, 0}, {-1, 0, 0} },
    { "z", MDLXNODE_BillboardedLockZ, 304, {0}, {0}, {0, -1, 0}, {1, 0, 0}, {0, 0, 1} },
    { "x, parent turned", MDLXNODE_BillboardedLockX, 304, {0, 0, 90}, {0}, {0, 1, 0}, {0, 0, 1}, {-1, 0, 0} },
    { "x, model turned", MDLXNODE_BillboardedLockX, 304, {0}, {0, 0, 90}, {0, 1, 0}, {0, 0, 1}, {-1, 0, 0} },
    { "x, both turned", MDLXNODE_BillboardedLockX, 304, {0, 0, 90}, {0, 0, 90}, {-1, 0, 0}, {0, -.5592f, .8290f},
      {0, -.8290f, -.5592f} },
    { "y, parent turned", MDLXNODE_BillboardedLockY, 304, {0, 0, -90}, {0}, {0, -.5592f, .8290f}, {1, 0, 0},
      {0, .8290f, .5592f} },
    { "y, model turned", MDLXNODE_BillboardedLockY, 304, {0}, {0, 0, -90}, {0, -.5592f, .8290f}, {1, 0, 0},
      {0, .8290f, .5592f} },
    { "z, parent tipped", MDLXNODE_BillboardedLockZ, 304, {40, 0, 0}, {0}, {0, -1, 0}, {1, 0, 0}, {0, 0, 1} },
    { "z, model tipped", MDLXNODE_BillboardedLockZ, 304, {0}, {52, 0, 0}, {0, -1, 0}, {1, 0, 0}, {0, 0, 1} },
    { "z from above", MDLXNODE_BillboardedLockZ, 270, {0}, {0}, {0, -1, 0}, {1, 0, 0}, {0, 0, 1} },
    { "z low", MDLXNODE_BillboardedLockZ, 350, {0}, {0}, {0, -1, 0}, {1, 0, 0}, {0, 0, 1} },
};

TEST(renderer_model, mdx_bones_locked_to_an_axis_turn_to_the_camera_about_it) {
    uint8_t turns[sizeof(mdxKeyTrack_t) + sizeof(int) + sizeof(quaternion_t)];
    uint8_t scales[sizeof(mdxKeyTrack_t) + sizeof(int) + sizeof(vec3_t)];
    mdxKeyTrack_t *turn = (mdxKeyTrack_t *)turns, *scale = (mdxKeyTrack_t *)scales;
    mdxSequence_t seq = { .interval = {0, 1000} };
    mdxNode_t parent = { .node_id = 0, .parent_id = UINT32_MAX, .rotation = turn, .scale = scale };
    mdxNode_t bone = { .node_id = 1, .parent_id = 0 };
    vec3_t pivots[] = {{4, -7, 11}, {13, 29, 41}};
    vec3_t const twice = {2, 2, 2};
    mdxModel_t model = { .sequences = &seq, .num_sequences = 1, .pivots = pivots, .num_pivots = 2,
                         .nodes = {&parent, &bone}, .node_list = {&parent, &bone}, .num_nodes = 2 };
    mat4_t proj, view, entity, world;
    viewDef_t saved = tr.viewDef;

    memset(turns, 0, sizeof(turns)); memset(scales, 0, sizeof(scales));
    *turn = (mdxKeyTrack_t){ .keyframeCount = 1, .datatype = TDATA_FLOAT4, .linetype = TRACK_NO_INTERP, .globalSeqId = UINT32_MAX };
    *scale = (mdxKeyTrack_t){ .keyframeCount = 1, .datatype = TDATA_FLOAT3, .linetype = TRACK_NO_INTERP, .globalSeqId = UINT32_MAX };
    memcpy(((mdxKeyFrame_t *)scale->values)->data, &twice, sizeof(twice));
    Matrix4_perspective(&proj, 45, 1.4f, 1, 5000);
    FOR_LOOP(i, sizeof(test_locked_bones) / sizeof(*test_locked_bones)) {
        testLockedBone_t const *it = &test_locked_bones[i];
        float const pitch = DEG2RAD(it->pitch);
        vec3_t const dir = {0, cosf(pitch), sinf(pitch)}, up = {0, -sinf(pitch), cosf(pitch)}, axes[] = {it->x, it->y, it->z};
        quaternion_t const quat = Quaternion_fromEuler(&it->parent, ROTATE_XYZ);
        memcpy(((mdxKeyFrame_t *)turn->values)->data, &quat, sizeof(quat));
        /* The bone stands far to the side of the picture: it faces where the camera looks, not where the camera is. */
        Matrix4_lookAt(&view, &(vec3_t){900, -800, 600}, &dir, &up);
        Matrix4_multiply(&proj, &view, &tr.viewDef.viewProjectionMatrix);
        Matrix4_identity(&entity);
        Matrix4_translate(&entity, &(vec3_t){30, 40, 50});
        Matrix4_rotate(&entity, &it->entity, ROTATE_XYZ);
        Matrix4_scale(&entity, &(vec3_t){1.5f, 1.5f, 1.5f});
        bone.flags = 0;
        MDLX_BindBoneMatrices(&model, &entity, 0, 0);
        Matrix4_multiply(&entity, &node_matrices[1], &world);
        vec3_t const place = Matrix4_multiply_vector3(&world, &pivots[1]);
        bone.flags = it->flag;
        MDLX_BindBoneMatrices(&model, &entity, 0, 0);
        Matrix4_multiply(&entity, &node_matrices[1], &world);
        vec3_t const still = Matrix4_multiply_vector3(&world, &pivots[1]);
        T_FEQ(Vector3_distance(&place, &still), 0, .001f);
        FOR_LOOP(axis, 3) {
            vec3_t const is = *(vec3_t const *)world.m[axis], want = Vector3_scale(&axes[axis], 3);
            if (Vector3_distance(&is, &want) > .01f)
                fprintf(stderr, "%s: axis %d is %.2f %.2f %.2f, not %.2f %.2f %.2f\n", it->name, axis, is.x, is.y, is.z,
                        want.x, want.y, want.z);
            T_FEQ(Vector3_distance(&is, &want), 0, .01f);
        }
    }
    tr.viewDef = saved;
}

/* The world view puts the target above the middle of the screen: its projection is off-centre, the camera's direction is not. */
TEST(renderer_model, mdx_billboards_face_the_camera_squarely_under_an_off_centre_picture) {
    mdxNode_t node = { .node_id = 0, .parent_id = UINT32_MAX };
    vec3_t pivot = {0, 0, 0};
    mdxModel_t model = { .num_nodes = 1, .nodes = {&node}, .node_list = {&node}, .num_pivots = 1, .pivots = &pivot };
    float const pitch = DEG2RAD(304);
    vec3_t const dir = {0, cosf(pitch), sinf(pitch)}, up = {0, -sinf(pitch), cosf(pitch)}, east = {1, 0, 0};
    uint32_t const flags[] = {MDLXNODE_Billboarded, MDLXNODE_BillboardedLockX};
    mat4_t proj, view, entity;
    viewDef_t saved = tr.viewDef;

    Matrix4_identity(&entity);
    Matrix4_perspective(&proj, 45, 1.4f, 1, 5000);
    proj.v[8] = 0.1f; proj.v[9] = -0.18f; /* the picture's centre to the side and above the middle */
    Matrix4_lookAt(&view, &(vec3_t){0, -900, 1300}, &dir, &up);
    Matrix4_multiply(&proj, &view, &tr.viewDef.viewProjectionMatrix);
    FOR_LOOP(i, 2) {
        node.flags = flags[i];
        MDLX_BindBoneMatrices(&model, &entity, 0, 0);
        vec3_t const front = *(vec3_t const *)node_matrices[0].m[i], right = *(vec3_t const *)node_matrices[0].m[!i];
        vec3_t const top = *(vec3_t const *)node_matrices[0].m[2];
        T_FEQ(Vector3_dot(&front, &dir), -1, .0001f);
        T_FEQ(Vector3_dot(&right, &east), 1, .0001f);
        T_FEQ(Vector3_dot(&top, &up), 1, .0001f);
    }
    tr.viewDef = saved;
}
