/* RDF_FILL_SCISSOR (renderer/r_view.c): a world view drawn across its whole scissor keeps the viewport's framing,
 * so every world point lands on the window position the client's own (viewport, projection) pair gives it. */
#include "test.h"
#include "renderer/r_local.h"

/* Window position (0..1, bottom-left origin) of a world point under one (viewport, view-projection) pair. */
static vec2_t window_point(rect_t const *viewport, mat4_t const *vp, vec3_t const *point) {
    float const *m = vp->v; // column-major: clip row r is m[r] * x + m[4 + r] * y + m[8 + r] * z + m[12 + r]
    float const cx = m[0] * point->x + m[4] * point->y + m[8] * point->z + m[12];
    float const cy = m[1] * point->x + m[5] * point->y + m[9] * point->z + m[13];
    float const cw = m[3] * point->x + m[7] * point->y + m[11] * point->z + m[15];
    return (vec2_t){ viewport->x + (cx / cw * 0.5f + 0.5f) * viewport->w,
                     viewport->y + (cy / cw * 0.5f + 0.5f) * viewport->h };
}

TEST(renderer_view, fill_scissor_keeps_the_viewport_framing) {
    vec3_t const points[] = { { 0, 0, 0 }, { 300, -200, 40 }, { -900, 700, 0 } };
    rect_t const image = { 0, 0.22f, 1, 0.76f };
    mat4_t proj, view;
    viewDef_t world = { .time = 1, .viewport = image, .scissor = { 0, 0, 1, 1 }, .rdflags = RDF_FILL_SCISSOR };
    Matrix4_perspective(&proj, 70.0f, 1920.0f / (1080.0f * 0.76f), 100.0f, 5000.0f);
    Matrix4_fromViewQuat(&(vec3_t){ 0, 0, 0 }, &(quaternion_t){ 0.3f, 0, 0, 0.954f }, 1650.0f, &view);
    Matrix4_multiply(&proj, &view, &world.viewProjectionMatrix);
    R_RenderFrame(&world);
    T_FEQ(tr.viewDef.viewport.y, 0.0f, 0.0001f);
    T_FEQ(tr.viewDef.viewport.h, 1.0f, 0.0001f);
    T_FEQ(tr.view_image.y, image.y, 0.0001f);
    T_FEQ(tr.view_image.h, image.h, 0.0001f);
    FOR_LOOP(i, sizeof(points) / sizeof(*points)) {
        vec2_t const client = window_point(&image, &world.viewProjectionMatrix, &points[i]);
        vec2_t const drawn = window_point(&tr.viewDef.viewport, &tr.viewDef.viewProjectionMatrix, &points[i]);
        T_FEQ(drawn.x, client.x, 0.0001f);
        T_FEQ(drawn.y, client.y, 0.0001f);
    }
}

/* Without the flag the renderer draws the view exactly as given. */
TEST(renderer_view, plain_view_keeps_its_viewport_and_projection) {
    viewDef_t world = { .time = 1, .viewport = { 0, 0.22f, 1, 0.76f }, .scissor = { 0, 0, 1, 1 } };
    Matrix4_identity(&world.viewProjectionMatrix);
    world.viewProjectionMatrix.v[0] = 2;
    R_RenderFrame(&world);
    T_FEQ(tr.viewDef.viewport.y, 0.22f, 0.0001f);
    T_EQ(memcmp(&tr.viewDef.viewProjectionMatrix, &world.viewProjectionMatrix, sizeof(mat4_t)), 0);
}
