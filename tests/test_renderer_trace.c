#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_game.h"
#include "renderer/r_camera_height.h"

refImport_t ri;
static float camera_step(void const *data, uint32_t x, uint32_t y) { (void)data; (void)y; return x < 24 ? 0 : 10; }
static handle_t camera_alloc(long size) { return calloc(1, (size_t)size); }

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

/* A dense box filter spreads a cliff over the entire footprint, including between grid vertices. */
TEST(renderer_view, camera_height_dense_blur) {
    cameraHeightMap_t map = {0};
    refImport_t saved = ri;
    ri.MemAlloc = camera_alloc; ri.MemFree = free;
    R_BuildCameraHeightMap(&(cameraHeightBuild_t){ .map = &map, .width = 49, .height_count = 3,
        .radius = 8, .samples = 17, .origin = {10, 20}, .cell_size = 2, .get_height = camera_step });
    float prev = R_SampleCameraHeightMap(&map, 40, 22);
    T_FEQ(prev, 0, 0.0001f);
    for (float x = 40.5f; x <= 74; x += 0.5f) {
        float cur = R_SampleCameraHeightMap(&map, x, 22);
        T_FEQ(cur - prev, 10.0f / (17 * 4), 0.0001f);
        prev = cur;
    }
    T_FEQ(prev, 10, 0.0001f);
    T_FEQ(R_SampleCameraHeightMap(&map, -100, -100), 0, 0.0001f);
    T_FEQ(R_SampleCameraHeightMap(&map, 200, 200), 10, 0.0001f);
    R_FreeCameraHeightMap(&map);
    T_NULL(map.samples);
    ri = saved;
}

/* A source of heights the test changes: w columns of floats. */
typedef struct { uint32_t w; float *h; } cameraGrid_t;
static float camera_grid(void const *data, uint32_t x, uint32_t y) {
    cameraGrid_t const *g = data;
    return g->h[x + y * g->w];
}

/* A map editor's brush changes a few source heights: R_UpdateCameraHeightMap filters only the samples whose kernel
 * reaches them, and they come out as a whole build makes them, at a corner of the grid too; a sample farther away is
 * not touched. A map never built, or built for another size, is built whole. */
TEST(renderer_view, camera_height_update_filters_only_around_the_change) {
    enum { W = 40, H = 30, R = 4 };
    static float heights[W * H];
    cameraGrid_t grid = { W, heights };
    cameraHeightMap_t map = {0}, whole = {0};
    refImport_t saved = ri;
    ri.MemAlloc = camera_alloc; ri.MemFree = free;
    FOR_LOOP(i, W * H) heights[i] = (float)(i % 7);
    cameraHeightBuild_t build = { .map = &map, .data = &grid, .width = W, .height_count = H, .radius = R,
        .samples = 4, .origin = {0, 0}, .cell_size = 128, .get_height = camera_grid };
    R_UpdateCameraHeightMap(&build, (uint32_t const[4]){ 5, 5, 5, 5 }); /* never built: whole */
    T_ASSERT(map.samples && map.width == W && map.height == H);
    build.map = &whole;
    R_BuildCameraHeightMap(&build);
    T_ASSERT(whole.samples && !memcmp(map.samples, whole.samples, W * H * sizeof(float)));

    heights[20 + 15 * W] += 400, heights[21 + 16 * W] -= 90, heights[0] += 50, heights[W * H - 1] += 70;
    map.samples[21 + R + 1 + 15 * W] = -1; /* just past the kernel's reach of (20..21, 15..16): must stay */
    build.map = &map;
    R_UpdateCameraHeightMap(&build, (uint32_t const[4]){ 20, 15, 21, 16 });
    T_FEQ(map.samples[21 + R + 1 + 15 * W], -1, 0.0f);
    map.samples[21 + R + 1 + 15 * W] = whole.samples[21 + R + 1 + 15 * W];
    R_UpdateCameraHeightMap(&build, (uint32_t const[4]){ 0, 0, 0, 0 });
    R_UpdateCameraHeightMap(&build, (uint32_t const[4]){ W - 1, H - 1, W - 1, H - 1 });
    build.map = &whole;
    R_BuildCameraHeightMap(&build);
    T_ASSERT(map.samples[20 + 15 * W] != (float)((20 + 15 * W) % 7));
    T_ASSERT(!memcmp(map.samples, whole.samples, W * H * sizeof(float)));

    build.map = &map, build.width = W - 1; /* another size: built whole for it */
    R_UpdateCameraHeightMap(&build, (uint32_t const[4]){ 1, 1, 1, 1 });
    T_EQ(map.width, (uint32_t)W - 1);
    R_FreeCameraHeightMap(&map), R_FreeCameraHeightMap(&whole);
    ri = saved;
}
