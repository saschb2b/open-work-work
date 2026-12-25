/* r_mdx_aim.c: the model part named bone_turret points at what its entity attacks (#2900), the part a script names at
 * a unit (#2935). The rig is test_skeleton with its arm (node 2, moved by its own track, under the turning root) as that
 * part and its hand (node 3) on it. */

typedef struct {
    testSkeleton_t rig;
    model_t model;
    renderEntity_t entity;
    mat4_t world; /* the entity's placement: moved, and turned 33 degrees */
    viewDef_t saved;
} testAim_t;

static void test_aim_rig(testAim_t *t, cstring_t bone, uint32_t number) {
    test_skeleton(&t->rig, false);
    snprintf(t->rig.arm.name, sizeof(t->rig.arm.name), "%s", bone);
    MDLX_PrepareInstancing(&t->rig.model);
    t->model = (model_t){ .mdx = &t->rig.model, .modeltype = ID_MDLX };
    t->entity = (renderEntity_t){ .model = &t->model, .number = number, .generation = 1, .scale = 1.0f,
                                  .frame = 400, .oldframe = 300 };
    Matrix4_identity(&t->world);
    Matrix4_translate(&t->world, &(vec3_t){ 70, -40, 2 });
    Matrix4_rotate(&t->world, &(vec3_t){ 0, 0, 33 }, ROTATE_XYZ);
    t->saved = tr.viewDef;
    tr.viewDef.lerpfrac = 0.5f;
}

/* One drawn frame at `time` milliseconds: the part's matrix in the world. */
static mat4_t test_aim_frame(testAim_t *t, uint32_t time) {
    mdxAnimationTimeScope_t scope;
    mat4_t out;
    tr.viewDef.time = time;
    MDLX_PushEntityAnimationTime(&t->entity, &scope);
    MDLX_BindBoneMatrices(&t->rig.model, &t->world, t->entity.frame, t->entity.oldframe);
    MDLX_PopEntityAnimationTime(&scope);
    Matrix4_multiply_affine(&t->world, &node_matrices[2], &out);
    return out;
}

static vec3_t test_aim_axis(mat4_t const *m, int axis) {
    vec3_t v = *(vec3_t const *)m->m[axis];
    Vector3_normalize(&v);
    return v;
}

/* Degrees a node's forward axis is off the direction from its pivot to the point; the level one for a turret, whose
 * tilt counts as an error. */
static float test_aim_node_error(testAim_t const *t, uint32_t node, mat4_t const *part, vec3_t const *point) {
    vec3_t const at = Matrix4_multiply_vector3(part, &t->rig.pivots[node]), fwd = test_aim_axis(part, 0);
    vec3_t want = Vector3_sub(point, &at);
    if (!t->entity.look_part) want.z = 0;
    Vector3_normalize(&want);
    return RAD2DEG(acosf(MAX(-1.0f, MIN(1.0f, Vector3_dot(&fwd, &want)))));
}

static float test_aim_error(testAim_t const *t, mat4_t const *part, vec3_t const *point) {
    return test_aim_node_error(t, 2, part, point);
}

static float test_aim_turn(mat4_t const *a, mat4_t const *b) {
    vec3_t const x = test_aim_axis(a, 0), y = test_aim_axis(b, 0);
    return RAD2DEG(acosf(MAX(-1.0f, MIN(1.0f, Vector3_dot(&x, &y)))));
}

TEST(renderer_model, aim_points_the_turret_bone_level_at_the_target) {
    static testAim_t t;
    test_aim_rig(&t, "Bone_Turret", 41);
    mat4_t const rest = test_aim_frame(&t, 5000);
    vec3_t const pivot = Matrix4_multiply_vector3(&rest, &t.rig.pivots[2]);
    vec3_t const points[] = { { 500, 300, 0 }, { -600, 20, 700 }, { 90, -900, -300 } }; /* a flyer, a valley */
    t.entity.look_at_target = 12;
    FOR_LOOP(i, 3) {
        t.entity.look_at = points[i];
        (void)test_aim_frame(&t, 5010 + i);
        mat4_t const aimed = test_aim_frame(&t, 6000 + i * 10);
        vec3_t const up = test_aim_axis(&aimed, 2), at = Matrix4_multiply_vector3(&aimed, &t.rig.pivots[2]);
        T_FEQ(test_aim_error(&t, &aimed, &points[i]), 0.0f, 0.1f);
        T_FEQ(up.z, 1.0f, 0.0001f); /* 1.29.2 turns the bone about the vertical only */
        T_FEQ(Vector3_distance(&at, &pivot), 0.0f, 0.001f); /* it turns on its own pivot */
        t.entity.generation++; /* each point starts afresh */
    }
    tr.viewDef = t.saved;
}

/* What hangs on the turret turns with it, and the rest of the building keeps its pose. */
TEST(renderer_model, aim_carries_the_bones_below_and_leaves_the_others) {
    static testAim_t t;
    mat4_t rest[5], inverse, on_turret, carried;
    test_aim_rig(&t, "bone_turret", 42);
    (void)test_aim_frame(&t, 5000);
    memcpy(rest, node_matrices, sizeof(rest));
    Matrix4_inverse(&rest[2], &inverse);
    Matrix4_multiply_affine(&inverse, &rest[3], &on_turret);
    t.entity.look_at_target = 12, t.entity.look_at = (vec3_t){ -600, 20, 0 };
    (void)test_aim_frame(&t, 5010);
    (void)test_aim_frame(&t, 6000);
    Matrix4_multiply_affine(&node_matrices[2], &on_turret, &carried);
    FOR_LOOP(i, 16) T_FEQ(node_matrices[3].v[i], carried.v[i], 0.001f);
    FOR_LOOP(i, 16) T_FEQ(node_matrices[0].v[i], rest[0].v[i], 0.0f);
    FOR_LOOP(i, 16) T_FEQ(node_matrices[4].v[i], rest[4].v[i], 0.0f);
    tr.viewDef = t.saved;
}

TEST(renderer_model, aim_turns_to_a_target_and_back_in_150_ms) {
    static testAim_t t;
    vec3_t const first = { 900, 500, 0 }, second = { -700, -300, 0 };
    test_aim_rig(&t, "bone_turret", 43);
    mat4_t const rest = test_aim_frame(&t, 5000);
    t.entity.look_at_target = 12, t.entity.look_at = first;
    mat4_t const begin = test_aim_frame(&t, 5010), half = test_aim_frame(&t, 5085), again = test_aim_frame(&t, 5085);
    mat4_t const there = test_aim_frame(&t, 5160);
    T_FEQ(test_aim_turn(&begin, &rest), 0.0f, 0.1f);
    T_ASSERT(test_aim_error(&t, &half, &first) > 1.0f);
    T_ASSERT(test_aim_error(&t, &half, &first) < test_aim_error(&t, &rest, &first));
    FOR_LOOP(i, 16) T_FEQ(half.v[i], again.v[i], 0.0001f); /* drawn, picked and shadowed in one frame: one pose */
    T_FEQ(test_aim_error(&t, &there, &first), 0.0f, 0.1f);
    /* A target that moves is followed at once. */
    t.entity.look_at = (vec3_t){ 900, 900, 0 };
    mat4_t const followed = test_aim_frame(&t, 5170);
    T_FEQ(test_aim_error(&t, &followed, &t.entity.look_at), 0.0f, 0.1f);
    /* Another target turns it from where it points now. */
    t.entity.look_at_target = 13, t.entity.look_at = second;
    mat4_t const changed = test_aim_frame(&t, 5180);
    T_FEQ(test_aim_turn(&changed, &followed), 0.0f, 0.1f);
    mat4_t const other = test_aim_frame(&t, 5330);
    T_FEQ(test_aim_error(&t, &other, &second), 0.0f, 0.1f);
    /* The attack ended. */
    t.entity.look_at_target = 0, t.entity.look_at = (vec3_t){ 0, 0, 0 };
    mat4_t const released = test_aim_frame(&t, 5340), returning = test_aim_frame(&t, 5415);
    mat4_t const back = test_aim_frame(&t, 5490);
    T_FEQ(test_aim_turn(&released, &other), 0.0f, 0.1f);
    T_ASSERT(test_aim_turn(&returning, &rest) > 1.0f);
    FOR_LOOP(i, 16) T_FEQ(back.v[i], rest.v[i], 0.0f);
    tr.viewDef = t.saved;
}

/* A tower that comes into view while it attacks already points at its target, and one whose attack ended unseen
 * stands at rest: nobody saw the turn. */
TEST(renderer_model, aim_settles_while_nobody_draws_it) {
    static testAim_t t;
    vec3_t const point = { 900, 500, 0 };
    test_aim_rig(&t, "bone_turret", 44);
    t.entity.look_at_target = 12, t.entity.look_at = point;
    mat4_t const seen = test_aim_frame(&t, 5000);
    T_FEQ(test_aim_error(&t, &seen, &point), 0.0f, 0.1f);
    t.entity.look_at_target = 0;
    mat4_t const later = test_aim_frame(&t, 9000);
    t.entity.generation++;
    mat4_t const rest = test_aim_frame(&t, 9010);
    FOR_LOOP(i, 16) T_FEQ(later.v[i], rest.v[i], 0.0f);
    tr.viewDef = t.saved;
}

/* 1.29.2 finds the bone by its whole name; the Tinker's Bone_Turret_Tank does not aim. */
TEST(renderer_model, aim_needs_the_exact_bone_name) {
    static testAim_t t;
    test_aim_rig(&t, "Bone_Turret_Tank", 45);
    mat4_t const rest = test_aim_frame(&t, 5000);
    t.entity.look_at_target = 12, t.entity.look_at = (vec3_t){ 900, 500, 0 };
    (void)test_aim_frame(&t, 5010);
    mat4_t const later = test_aim_frame(&t, 6000);
    FOR_LOOP(i, 16) T_FEQ(later.v[i], rest.v[i], 0.0f);
    tr.viewDef = t.saved;
}

/* Two towers in one animation frame share a palette at rest; each needs its own while it aims. */
TEST(renderer_model, aim_keeps_each_towers_pose_apart_in_the_sample_table) {
    static testAim_t a;
    mdxAnimationTimeScope_t scope;
    uint32_t palette = 0;
    render_phase_t const phase = tr.render_phase;
    ri.MemAlloc = test_alloc; ri.MemFree = test_free; /* snapshot storage */
    test_aim_rig(&a, "bone_turret", 46);
    renderEntity_t b = a.entity, idle = a.entity;
    mdxPose_t const pose = { .model = &a.rig.model, .transform = &a.world, .frame = 400, .oldframe = 300 };
    mat4_t turret[2];
    b.number = 47, idle.number = 48;
    a.entity.look_at_target = b.look_at_target = 12;
    a.entity.look_at = (vec3_t){ 900, 500, 0 }, b.look_at = (vec3_t){ -700, 100, 0 };
    tr.viewDef.time = 5000;
    tr.render_phase = RENDER_PHASE_SOLID;
    MDLX_ViewPoseBegin();
    renderEntity_t const *order[] = { &idle, &a.entity, &b, &idle };
    mdxSampleBind_t const want[] = { MDLX_SAMPLE_BOUND, MDLX_SAMPLE_BOUND, MDLX_SAMPLE_BOUND, MDLX_SAMPLE_SHARED };
    FOR_LOOP(i, 4) {
        MDLX_PushEntityAnimationTime(order[i], &scope);
        T_EQ(MDLX_BindPoseSample(&pose, &palette), want[i]);
        if (want[i] == MDLX_SAMPLE_BOUND) MDLX_SetPoseSamplePalette(100 + i);
        if (i == 1 || i == 2) Matrix4_multiply_affine(&a.world, &node_matrices[2], &turret[i - 1]);
        MDLX_PopEntityAnimationTime(&scope);
    }
    T_EQ(palette, 100u); /* the idle tower's */
    T_FEQ(test_aim_error(&a, &turret[0], &a.entity.look_at), 0.0f, 0.1f);
    T_FEQ(test_aim_error(&a, &turret[1], &b.look_at), 0.0f, 0.1f);
    MDLX_ViewPoseEnd();
    MDLX_ReleasePoseSamples();
    tr.render_phase = phase;
    tr.viewDef = a.saved;
}

/* SetUnitLookAt: the named part points right at the place, up and down too and behind the unit, and leans to neither
 * side. Ours kept the part in its animation. */
TEST(renderer_model, look_part_points_up_and_down_at_its_target) {
    static testAim_t t;
    test_aim_rig(&t, "Bone_Head", 51);
    mat4_t const rest = test_aim_frame(&t, 5000);
    vec3_t const pivot = Matrix4_multiply_vector3(&rest, &t.rig.pivots[2]);
    vec3_t const points[] = { { 500, 300, 400 }, { -600, 20, -500 }, { 90, -60, 900 } };
    t.entity.look_at_target = 12, t.entity.look_part = "bone_head";
    FOR_LOOP(i, 3) {
        t.entity.look_at = points[i];
        (void)test_aim_frame(&t, 5010 + i);
        mat4_t const aimed = test_aim_frame(&t, 6000 + i * 10);
        vec3_t const at = Matrix4_multiply_vector3(&aimed, &t.rig.pivots[2]);
        T_FEQ(test_aim_error(&t, &aimed, &points[i]), 0.0f, 0.1f);
        T_FEQ(test_aim_axis(&aimed, 1).z, 0.0f, 0.0001f);
        T_ASSERT(test_aim_axis(&aimed, 2).z > 0.0f);
        T_FEQ(Vector3_distance(&at, &pivot), 0.0f, 0.001f);
        t.entity.generation++;
    }
    tr.viewDef = t.saved;
}

/* A second call names another part: that one turns out of its own animation and the first goes on with its. A part the
 * model has not leaves the whole model alone. */
TEST(renderer_model, look_part_gives_the_first_part_back) {
    static testAim_t t;
    mat4_t rest[5], chest;
    vec3_t const point = { 400, 700, 250 };
    test_aim_rig(&t, "Bone_Head", 52);
    test_skeleton_view(); /* node 1 faces the camera */
    snprintf(t.rig.other.name, sizeof(t.rig.other.name), "Bone_Chest");
    MDLX_PrepareInstancing(&t.rig.model);
    (void)test_aim_frame(&t, 5000);
    memcpy(rest, node_matrices, sizeof(rest));
    t.entity.look_at_target = 12, t.entity.look_at = point, t.entity.look_part = "bone_head";
    (void)test_aim_frame(&t, 5010);
    mat4_t const head = test_aim_frame(&t, 5160);
    T_FEQ(test_aim_error(&t, &head, &point), 0.0f, 0.1f);
    FOR_LOOP(i, 16) T_FEQ(node_matrices[4].v[i], rest[4].v[i], 0.0f);
    t.entity.look_part = "bone_chest";
    (void)test_aim_frame(&t, 5170);
    FOR_LOOP(i, 16) T_FEQ(node_matrices[2].v[i], rest[2].v[i], 0.0f);
    FOR_LOOP(i, 16) T_FEQ(node_matrices[4].v[i], rest[4].v[i], 0.01f);
    (void)test_aim_frame(&t, 5320);
    Matrix4_multiply_affine(&t.world, &node_matrices[4], &chest);
    T_FEQ(test_aim_node_error(&t, 4, &chest, &point), 0.0f, 0.1f);
    t.entity.look_part = "bone_foot";
    (void)test_aim_frame(&t, 5330);
    (void)test_aim_frame(&t, 5480);
    FOR_LOOP(id, 5) FOR_LOOP(i, 16) T_FEQ(node_matrices[id].v[i], rest[id].v[i], 0.0f);
    tr.viewDef = t.saved;
}

/* 1.29.2 finds a bone by the words of its name: the first asked one must be there, the others count after it, then the
 * fewest words nobody asked for. Bone_Head Alternate is the head of the Demon Hunter's demon form. */
TEST(renderer_model, look_part_finds_the_bone_by_its_words) {
    static testSkeleton_t t;
    static struct { cstring_t asked; int node; } const finds[] = {
        { "bone_head", 1 }, { "bone_head alternate", 2 }, { "bone_head left", 1 }, { "alternate", 2 },
        { "bone_chest", 3 }, { "bone_chest alternate", 3 }, { "bone_foot", -1 }, { "bone_turret", -1 }, { "", -1 },
    };
    cstring_t const names[] = { "Bone_Root", "BONE_HEAD", "Bone_Head Alternate", "Bone_Chest", "Bone_Turret_Tank" };
    test_skeleton(&t, false);
    FOR_LOOP(i, 5) snprintf(t.model.node_list[i]->name, sizeof(t.model.node_list[i]->name), "%s", names[i]);
    MDLX_PrepareInstancing(&t.model);
    FOR_LOOP(i, sizeof(finds) / sizeof(*finds)) {
        mdxNode_t const *want = finds[i].node < 0 ? NULL : t.model.node_list[finds[i].node];
        T_ASSERT(MDLX_FindBone(&t.model, finds[i].asked) == want);
    }
    T_ASSERT(!t.model.aim_node);
}
