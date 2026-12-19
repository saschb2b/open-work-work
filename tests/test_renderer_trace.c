#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"

refImport_t ri;

static struct {
    uint32_t number;
    traceHit_t hit;
} test_trace_mocks[8];
static uint32_t test_trace_mock_count;

size2_t R_GetWindowSize(void) { return (size2_t){ 1024, 768 }; }
bool R_TraceModel(renderEntity_t const *ent, line3_t const *line, traceHit_t *hit) {
    (void)line;
    FOR_LOOP(i, test_trace_mock_count) {
        if (test_trace_mocks[i].number == ent->number) {
            if (hit) *hit = test_trace_mocks[i].hit;
            return test_trace_mocks[i].hit.tier != R_TRACE_HIT_NONE;
        }
    }
    return false;
}

TEST(renderer_view, box_candidates_prioritize_player_and_allied_units) {
    model_t model = {0};
    renderEntity_t entities[100] = {0};
    uint32_t selected[24] = {0};
    viewDef_t view = { .entities = entities, .num_entities = 100, .viewport = {0, 0, 1, 1}, .player = 7 };
    rect_t rect = { .x = 0, .y = 0, .w = 1024, .h = 768 };

    Matrix4_identity(&view.viewProjectionMatrix);
    FOR_LOOP(i, 70) entities[i] = (renderEntity_t){ .number = i + 1, .model = &model, .origin = {0, 0, 0} };
    FOR_LOOP(i, 10) entities[70 + i] = (renderEntity_t){ .number = 101 + i, .model = &model,
        .owner = 4, .flags = RF_UNIT | RF_HOSTILE, .origin = {0, 0, 0} };
    FOR_LOOP(i, 10) entities[80 + i] = (renderEntity_t){ .number = 201 + i, .model = &model,
        .owner = 3, .flags = RF_UNIT | RF_ALLIED | RF_NEUTRAL, .origin = {0, 0, 0} };
    FOR_LOOP(i, 10) entities[90 + i] = (renderEntity_t){ .number = 301 + i, .model = &model,
        .owner = 7, .flags = RF_UNIT | RF_ALLIED, .origin = {0, 0, 0} };

    T_EQ(R_EntitiesInRect(&view, &rect, 24, selected), 24);
    FOR_LOOP(i, 10) T_EQ(selected[i], 301 + i);
    FOR_LOOP(i, 10) T_EQ(selected[10 + i], 201 + i);
    FOR_LOOP(i, 4) T_EQ(selected[20 + i], 101 + i);
}

/* A game may take one prop of a box alone; 1.29.2 takes the one nearest to the box's middle (#3068). Every unit still
 * comes before them, and the nearest props are the ones a short list keeps. */
TEST(renderer_view, box_props_come_nearest_to_the_middle_first) {
    static float const at[] = { -0.75f, 0.5f, 0.125f, -0.25f };
    model_t model = { 0 };
    renderEntity_t entities[5] = { 0 };
    uint32_t selected[5] = { 0 };
    viewDef_t view = { .entities = entities, .num_entities = 5, .viewport = { 0, 0, 1, 1 }, .player = 7 };
    rect_t rect = { .x = 0, .y = 0, .w = 1024, .h = 768 };

    Matrix4_identity(&view.viewProjectionMatrix);
    FOR_LOOP(i, 4) entities[i] = (renderEntity_t){ .number = i + 1, .model = &model, .origin = { at[i], 0, 0 } };
    entities[4] = (renderEntity_t){ .number = 9, .model = &model, .flags = RF_UNIT, .origin = { 0.9f, 0, 0 } };
    T_EQ(R_EntitiesInRect(&view, &rect, 5, selected), 5);
    T_ASSERT(selected[0] == 9 && selected[1] == 3 && selected[2] == 4 && selected[3] == 2 && selected[4] == 1);
    T_EQ(R_EntitiesInRect(&view, &rect, 2, selected), 2);
    T_ASSERT(selected[0] == 9 && selected[1] == 3);
    rect = (rect_t){ .x = 0, .y = 0, .w = 600, .h = 768 }; /* the middle moves left, and two fall outside */
    T_EQ(R_EntitiesInRect(&view, &rect, 5, selected), 3);
    T_ASSERT(selected[0] == 4 && selected[1] == 1 && selected[2] == 3);
}

/* Exact snapshot terrain can change while the rendered target stays above a narrow depression. */
TEST(renderer_view, pan_plane_uses_rendered_target) {
    viewDef_t view = { .viewport = { 0, 0.22f, 1, 0.76f }, .target = { 0, 0, 10 } };
    mat4_t proj, camera;
    vec3_t point, eye = { 0, -10, 20 }, dir = { 0, 10, -10 };
    Matrix4_lookAt(&camera, &eye, &dir, &(vec3_t){ 0, 0, 1 });
    Matrix4_perspective(&proj, 60, 4.0f / 3.0f, 1, 1000);
    Matrix4_multiply(&proj, &camera, &view.viewProjectionMatrix);
    FOR_LOOP(i, 3) {
        view.camerastate[0].origin.z = i * 10.0f;
        T_ASSERT(R_TraceCameraPlane(&view, 512, 307.2f, &point));
        T_FEQ(point.x, 0, 0.001f); T_FEQ(point.y, 0, 0.001f); T_FEQ(point.z, 10, 0.001f);
    }
    view.target.z = 15;
    T_ASSERT(R_TraceCameraPlane(&view, 512, 307.2f, &point));
    T_FEQ(point.z, 15, 0.001f);
    T_ASSERT(!R_TraceCameraPlane(NULL, 512, 307.2f, &point));
    T_ASSERT(!R_TraceCameraPlane(&view, 512, 307.2f, NULL));
}

/* Off-center clicks through the WC3 world viewport must unproject back to the
 * exact world point that projected to those window pixels. */
TEST(renderer_view, wc3_viewport_ray_unprojects_offcenter_clicks_exactly) {
    viewDef_t view = { .viewport = { 0, 0.22f, 1, 0.76f }, .target = { 0, 0, 10 } };
    size2_t const win = R_GetWindowSize();
    float const aspect = (view.viewport.w * win.width) / (view.viewport.h * win.height);
    mat4_t proj, camera;
    vec3_t const angles = { -56.0f, 0.0f, 0.0f };
    Matrix4_perspective(&proj, 45.0f, aspect, 100.0f, 5000.0f);
    Matrix4_fromViewAngles(&view.target, &angles, 1650.0f, &camera);
    Matrix4_multiply(&proj, &camera, &view.viewProjectionMatrix);

    vec3_t const world_points[4] = {
        { -300.0f, -200.0f, 10.0f },
        {  350.0f, -150.0f, 10.0f },
        { -250.0f,  250.0f, 10.0f },
        {  400.0f,  300.0f, 10.0f },
    };
    FOR_LOOP(i, 4) {
        vec3_t const ndc = Matrix4_multiply_vector3(&view.viewProjectionMatrix, &world_points[i]);
        float const sx = (view.viewport.x + (ndc.x * 0.5f + 0.5f) * view.viewport.w) * win.width;
        float const sy = (1.0f - (view.viewport.y + (ndc.y * 0.5f + 0.5f) * view.viewport.h)) * win.height;
        vec3_t hit;
        T_ASSERT(R_TraceCameraPlane(&view, sx, sy, &hit));
        T_FEQ(hit.x, world_points[i].x, 0.05f);
        T_FEQ(hit.y, world_points[i].y, 0.05f);
        T_FEQ(hit.z, world_points[i].z, 0.05f);
    }
}

/* Retail 1.29.2 ranks direct GEOS mesh hits above CLID-only volume hits regardless of
 * distance, breaks ties within the same tier by nearest distance, skips hidden/unselectable
 * entities, and leaves tr.viewDef unchanged after picking. */
TEST(renderer_view, trace_entity_ranks_mesh_above_volume_and_restores_view) {
    model_t model = { 0 };
    renderEntity_t entities[4] = {
        { .number = 10, .model = &model },
        { .number = 20, .model = &model },
        { .number = 30, .model = &model, .flags = RF_HIDDEN },
        { .number = 40, .model = &model, .flags = RF_NOT_SELECTABLE },
    };
    viewDef_t view = { .entities = entities, .num_entities = 4, .viewport = { 0, 0, 1, 1 }, .time = 4200 };
    viewDef_t prev_view = { .time = 999 };
    uint32_t picked = 0;

    Matrix4_identity(&view.viewProjectionMatrix);
    tr.viewDef = prev_view;

    /* Farther MESH hit (20) beats closer VOLUME hit (10); hidden (30) and unselectable (40) are ignored. */
    test_trace_mocks[0] = (typeof(test_trace_mocks[0])){ 10, { .distance = 50.0f, .tier = R_TRACE_HIT_VOLUME } };
    test_trace_mocks[1] = (typeof(test_trace_mocks[0])){ 20, { .distance = 400.0f, .tier = R_TRACE_HIT_MESH } };
    test_trace_mocks[2] = (typeof(test_trace_mocks[0])){ 30, { .distance = 10.0f, .tier = R_TRACE_HIT_MESH } };
    test_trace_mocks[3] = (typeof(test_trace_mocks[0])){ 40, { .distance = 5.0f, .tier = R_TRACE_HIT_MESH } };
    test_trace_mock_count = 4;
    T_ASSERT(R_TraceEntity(&view, 512, 384, &picked));
    T_EQ(picked, 20u);
    T_EQ(tr.viewDef.time, 999u);

    /* Same tier (MESH vs MESH) picks nearest distance. */
    test_trace_mocks[0].hit = (traceHit_t){ .distance = 120.0f, .tier = R_TRACE_HIT_MESH };
    T_ASSERT(R_TraceEntity(&view, 512, 384, &picked));
    T_EQ(picked, 10u);

    /* Same tier (VOLUME vs VOLUME) picks nearest distance. */
    test_trace_mocks[0].hit = (traceHit_t){ .distance = 300.0f, .tier = R_TRACE_HIT_VOLUME };
    test_trace_mocks[1].hit = (traceHit_t){ .distance = 150.0f, .tier = R_TRACE_HIT_VOLUME };
    T_ASSERT(R_TraceEntity(&view, 512, 384, &picked));
    T_EQ(picked, 20u);

    /* What the pointer marks (a unit, an item, a barrel) beats the scenery before it, whatever was hit of either:
     * 1.29.2 selects a Footman through a tree's crown (#3088). Scenery alone is still hit. */
    entities[1].pointed = true;
    test_trace_mocks[0].hit = (traceHit_t){ .distance = 50.0f, .tier = R_TRACE_HIT_MESH };
    T_ASSERT(R_TraceEntity(&view, 512, 384, &picked));
    T_EQ(picked, 20u);
    entities[0].pointed = true;
    T_ASSERT(R_TraceEntity(&view, 512, 384, &picked));
    T_EQ(picked, 10u);
    entities[0].pointed = false;
    view.trace_scenery = true; /* a command that takes trees */
    T_ASSERT(R_TraceEntity(&view, 512, 384, &picked));
    T_EQ(picked, 10u);
    view.trace_scenery = entities[1].pointed = false;
    T_ASSERT(R_TraceEntity(&view, 512, 384, &picked));
    T_EQ(picked, 10u);

    test_trace_mock_count = 0;
    T_ASSERT(!R_TraceEntity(&view, 512, 384, &picked));
    T_EQ(tr.viewDef.time, 999u);
}
