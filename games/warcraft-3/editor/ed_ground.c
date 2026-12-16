/* ed_ground.c - projection of ground rectangles for the editor overlays (docs/editor/regions-and-cameras.md).
 * Nuklear stores polygon coordinates as signed shorts. Even a wholly offscreen region can wrap back across
 * the map near the eye. Clip in world space before the perspective divide, keeping the visible part when
 * some corners are behind the camera. Picking still needs the four original corners in their original order. */
#include "ed_region.h"

#define ED_GROUND_PAD 8.0f // pixels beyond each edge so a clipped outline never draws along the window frame

static frustum3_t ed_ground_view;

void Ed_GroundFrame(void) {
    mat4_t m = ed.view.viewProjectionMatrix;
    float const x = ed.window.width / (ed.window.width + 2 * ED_GROUND_PAD);
    float const y = ed.window.height / (ed.window.height + 2 * ED_GROUND_PAD);
    FOR_LOOP(i, 4) {
        m.v[4 * i] *= x;
        m.v[4 * i + 1] *= y;
    }
    Frustum_Calculate(&m, &ed_ground_view);
}

/* A w3r rectangle runs counter-clockwise from the south-west corner. */
static vec3_t Ed_GroundCorner(float const rect[4], uint32_t i) {
    static int const corner[4][2] = { { 0, 1 }, { 2, 1 }, { 2, 3 }, { 0, 3 } };
    float const x = rect[corner[i][0]], y = rect[corner[i][1]];
    return (vec3_t){ x, y, ed.re->GetHeightAtPoint(x, y) };
}

bool Ed_GroundRect(float const rect[4], float pts[8]) {
    FOR_LOOP(i, 4) {
        vec3_t const v = Ed_GroundCorner(rect, i);
        struct nk_vec2 p;
        if (!Ed_Project(v.x, v.y, v.z, &p)) return false;
        pts[i * 2] = p.x, pts[i * 2 + 1] = p.y;
    }
    return true;
}

/* Sutherland-Hodgman. Keep vertices on the plane once, intersect only edges strictly crossing it. */
static uint32_t Ed_ClipGround(plane3_t const *plane, vec3_t const *src, uint32_t n, vec3_t *dst) {
    vec3_t const *a = &src[n - 1];
    float da = Plane3_MultiplyVector3(plane, a);
    uint32_t count = 0;
    FOR_LOOP(i, n) {
        vec3_t const *b = &src[i];
        float const db = Plane3_MultiplyVector3(plane, b);
        if ((da < 0 && db > 0) || (da > 0 && db < 0)) dst[count++] = Vector3_lerp(a, b, da / (da - db));
        if (db >= 0) dst[count++] = *b;
        a = b, da = db;
    }
    return count;
}

uint32_t Ed_GroundPolygon(float const rect[4], float *pts) {
    vec3_t corners[2][ED_GROUND_POINTS];
    uint32_t n = 4;
    FOR_LOOP(i, 4) corners[0][i] = Ed_GroundCorner(rect, i);
    FOR_LOOP(i, FRUSTUM_NUM_PLANES) {
        n = Ed_ClipGround(&ed_ground_view.planes[i], corners[i & 1], n, corners[(i + 1) & 1]);
        if (n < 3) return 0;
    }
    FOR_LOOP(i, n) {
        vec3_t const v = corners[FRUSTUM_NUM_PLANES & 1][i];
        struct nk_vec2 p;
        if (!Ed_Project(v.x, v.y, v.z, &p)) return 0;
        pts[2 * i] = p.x, pts[2 * i + 1] = p.y;
    }
    return n;
}

bool Ed_GroundQuad(struct nk_command_buffer *out, float const rect[4], struct nk_color color) {
    float pts[2 * ED_GROUND_POINTS];
    uint32_t const n = Ed_GroundPolygon(rect, pts);
    if (!n) return false;
    nk_fill_polygon(out, pts, (int)n, color);
    return true;
}

bool Ed_GroundOutline(struct nk_command_buffer *out, float const rect[4], float width, struct nk_color color) {
    float pts[2 * ED_GROUND_POINTS];
    uint32_t const n = Ed_GroundPolygon(rect, pts);
    if (!n) return false;
    nk_stroke_polygon(out, pts, (int)n, width, color);
    return true;
}
