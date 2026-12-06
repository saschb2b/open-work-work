/*
 * ed_pan.c - panning the viewport by dragging (docs/editor/viewport-pan.md): the point of the ground the button went
 * down on stays under the pointer, as a hand moves a sheet of paper. So the map moves as fast as the pointer at any
 * zoom, window size and view angle, in the direction of the drag however the view is turned, and a hill that was
 * grabbed is followed at its own height. An improvement on World Editor 1.29.2, whose drag moves the camera by a
 * fixed step a pixel.
 */
#include "ed_pan.h"
#include <math.h>

/* The drag under way: the ground point the button went down on. */
static vec3_t ed_grab;

/* Where the view's ray through a window pixel meets the level plane at height z; false when the ray runs level or the
 * plane is behind the camera. */
static bool Ed_PlanePoint(int32_t x, int32_t y, float z, vec2_t *out) {
    float const nx = (float)x / ed.window.width * 2 - 1, ny = 1 - (float)y / ed.window.height * 2;
    mat4_t inv;
    Matrix4_inverse(&ed.view.viewProjectionMatrix, &inv);
    vec3_t const a = Matrix4_multiply_vector3(&inv, &(vec3_t){ nx, ny, -1 });
    vec3_t const b = Matrix4_multiply_vector3(&inv, &(vec3_t){ nx, ny, 1 });
    float const t = fabsf(b.z - a.z) > 1e-6f ? (z - a.z) / (b.z - a.z) : -1;
    if (t <= 0) return false;
    *out = (vec2_t){ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
    return true;
}

/* A press on the map: the ground under it is what a pan holds on to. Off the terrain it is the point of the level
 * plane at the height of the ground under the camera's target, so a drag that begins beside the map still pans. */
void Ed_PanPress(int32_t x, int32_t y) {
    vec2_t flat = ed.cam.pos;
    if (Ed_Trace((float)x, (float)y, &ed_grab)) return; /* editor pixels; Ed_Trace gives the renderer window pixels */
    float const z = ed.re->GetHeightAtPoint(ed.cam.pos.x, ed.cam.pos.y);
    Ed_PlanePoint(x, y, z, &flat);
    ed_grab = (vec3_t){ flat.x, flat.y, z };
}

/* The pointer of a pan moved: the camera's target goes where the grabbed point is under the pointer again. The frame's
 * view may be older than the camera (several moves a frame), so the pointer's ground is taken relative to the target
 * that view was built on. A pointer above the horizon moves nothing. */
void Ed_PanTo(int32_t x, int32_t y) {
    vec2_t now;
    if (!Ed_PlanePoint(x, y, ed_grab.z, &now)) return;
    ed.cam.pos = (vec2_t){ ed_grab.x - (now.x - ed.view.target.x), ed_grab.y - (now.y - ed.view.target.y) };
}
