#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"

refImport_t ri;

size2_t R_GetWindowSize(void) { return (size2_t){ 1024, 768 }; }
bool R_TraceModel(renderEntity_t const *ent, line3_t const *line, float *distance) {
    (void)ent; (void)line; (void)distance; return false;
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
