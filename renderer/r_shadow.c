/* r_shadow.c — the shadow setting and the real-time shadow map.
 *
 * r_unit_shadows picks one of three looks (shadowMode_t). Classic is Warcraft III 1.29.2's: per-entity shadow
 * textures (r_ents.c) and the map's baked terrain shadows (the game renderer). Real-time draws every model's
 * opaque and alpha-keyed layers, and the game's cliffs, into a depth map seen from the scene's first directional
 * light; the terrain and model shaders remove that light where the map says it is blocked. The depth map covers
 * the ground the camera sees, refitted every frame; see docs/architecture/model-shader.md#real-time-shadows. */

#include "r_local.h"
#include "r_game.h"
#include "r_shader.h"

#define SHADOW_MIN_ELEVATION 0.42f // sin of the lowest sun (25 degrees); DNC dawn and dusk lights sit near the
                                   // horizon, where a footman's shadow would cross the whole screen
#define SHADOW_GROUND_MARGIN 384.0f // world units around the visible ground at the camera target's height; hills
                                    // above or below that plane stay inside the map
#define SHADOW_CASTER_REACH 2048.0f // world units toward the light kept in the depth range; taller than any
                                    // caster (Lordaeron Summer's tallest trees and towers are under 900)
#define SHADOW_VIEW_REACH 6000.0f // world units; ground farther from the camera target than this gets no shadow,
                                  // for camera rays that never reach the ground (looking at the horizon)
#define SHADOW_EXTENT_STEP 256.0f // world units; the fitted extent grows in these steps so panning keeps the
                                  // texel size and the map does not shimmer

/* The archived cvar, clamped: an out-of-range value from a hand-edited config means the default look. */
shadowMode_t R_ShadowMode(void) {
    int mode = ri.CvarString ? atoi(ri.CvarString("r_unit_shadows", "1")) : SHADOWS_CLASSIC;
    return mode >= SHADOWS_OFF && mode < SHADOWS_COUNT ? (shadowMode_t)mode : SHADOWS_CLASSIC;
}

/* Where the four corners of the view meet the plane at height z: the ground the camera shows. A corner whose ray
 * never comes down to z (a tilted camera looking at the sky) is pulled to SHADOW_VIEW_REACH. The ray ends are
 * front/back because Windows headers define near and far as macros (the MinGW build failed on them). */
static void R_ViewGroundQuad(viewDef_t const *view, float z, vec3_t quad[4]) {
    static vec2_t const corners[4] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    mat4_t inverse;
    Matrix4_inverse(&view->viewProjectionMatrix, &inverse);
    FOR_LOOP(i, 4) {
        vec3_t const ndc_near = { corners[i].x, corners[i].y, -1 }, ndc_far = { corners[i].x, corners[i].y, 1 };
        vec3_t const front = Matrix4_multiply_vector3(&inverse, &ndc_near);
        vec3_t const back = Matrix4_multiply_vector3(&inverse, &ndc_far);
        vec3_t ray = Vector3_sub(&back, &front), flat;
        float t = front.z > z && back.z < front.z ? (front.z - z) / (front.z - back.z) : -1.0f;
        quad[i] = t >= 0.0f ? (vec3_t){ front.x + ray.x * t, front.y + ray.y * t, z } : back;
        flat = (vec3_t){ quad[i].x - view->target.x, quad[i].y - view->target.y, 0 };
        if (t < 0.0f || Vector3_len(&flat) > SHADOW_VIEW_REACH) {
            if (Vector3_lengthsq(&flat) < EPSILON) flat = (vec3_t){ ray.x, ray.y, 0 };
            Vector3_normalize(&flat);
            quad[i] = (vec3_t){ view->target.x + flat.x * SHADOW_VIEW_REACH,
                                view->target.y + flat.y * SHADOW_VIEW_REACH, z };
        }
    }
}

/* Unit vector toward the light the shadows come from: the scene's directional light that lights units, else the
 * one that lights terrain, else the client's fixed sun in lightMatrix (the rows MDLX_SetLighting also reads for
 * its fallback). The elevation is raised to SHADOW_MIN_ELEVATION; the direction around the compass is kept. */
static vec3_t R_ShadowLightDir(void) {
    environLight_t const *lights[] = { &tr.viewDef.entityLight, &tr.viewDef.terrainLight };
    vec3_t dir = { -tr.viewDef.lightMatrix.v[2], -tr.viewDef.lightMatrix.v[6], -tr.viewDef.lightMatrix.v[10] };
    float flat;
    FOR_LOOP(i, 2) {
        if (lights[i]->valid && lights[i]->type == R_MODEL_LIGHT_DIRECT) {
            dir = lights[i]->dir;
            break;
        }
    }
    if (Vector3_lengthsq(&dir) < EPSILON) dir = (vec3_t){ 0, 0, 1 };
    Vector3_normalize(&dir);
    if (dir.z >= SHADOW_MIN_ELEVATION) return dir;
    flat = sqrtf(dir.x * dir.x + dir.y * dir.y);
    if (flat < EPSILON) return (vec3_t){ 0, 0, 1 };
    flat = sqrtf(1.0f - SHADOW_MIN_ELEVATION * SHADOW_MIN_ELEVATION) / flat;
    return (vec3_t){ dir.x * flat, dir.y * flat, SHADOW_MIN_ELEVATION };
}

/* Orthographic light view over the visible ground. The extent grows in SHADOW_EXTENT_STEP steps and the
 * window snaps to whole texels, so a pan moves the map by exact texels instead of resampling it. */
static void R_FitShadowMatrix(viewDef_t const *view, vec3_t const *to_light, mat4_t *out) {
    vec3_t quad[4], lo = { 1e30f, 1e30f, 1e30f }, hi = { -1e30f, -1e30f, -1e30f };
    vec3_t const look = Vector3_unm(to_light), origin = { 0, 0, 0 };
    vec3_t const up = fabsf(to_light->z) > 0.99f ? (vec3_t){ 0, 1, 0 } : (vec3_t){ 0, 0, 1 };
    mat4_t light_view, proj;
    float width, height, texel_x, texel_y;
    Matrix4_lookAt(&light_view, &origin, &look, &up);
    R_ViewGroundQuad(view, view->target.z, quad);
    FOR_LOOP(i, 8) {
        vec3_t const corner = { quad[i & 3].x, quad[i & 3].y,
                                quad[i & 3].z + (i < 4 ? -SHADOW_GROUND_MARGIN : SHADOW_GROUND_MARGIN) };
        vec3_t const p = Matrix4_multiply_vector3(&light_view, &corner);
        lo = (vec3_t){ MIN(lo.x, p.x), MIN(lo.y, p.y), MIN(lo.z, p.z) };
        hi = (vec3_t){ MAX(hi.x, p.x), MAX(hi.y, p.y), MAX(hi.z, p.z) };
    }
    lo.x -= SHADOW_GROUND_MARGIN; lo.y -= SHADOW_GROUND_MARGIN;
    hi.x += SHADOW_GROUND_MARGIN; hi.y += SHADOW_GROUND_MARGIN;
    width = ceilf((hi.x - lo.x) / SHADOW_EXTENT_STEP) * SHADOW_EXTENT_STEP;
    height = ceilf((hi.y - lo.y) / SHADOW_EXTENT_STEP) * SHADOW_EXTENT_STEP;
    texel_x = width / SHADOW_TEXSIZE; texel_y = height / SHADOW_TEXSIZE;
    lo.x = floorf(lo.x / texel_x) * texel_x; lo.y = floorf(lo.y / texel_y) * texel_y;
    /* View space looks down -z: the receivers' far side is -lo.z, and casters reach toward the light from -hi.z. */
    Matrix4_ortho(&proj, lo.x, lo.x + width, lo.y, lo.y + height, -hi.z - SHADOW_CASTER_REACH, -lo.z + 1.0f);
    Matrix4_multiply(&proj, &light_view, out);
}

/* Depth-only target: sized 24-bit depth (valid on GL 3 and GLES 3), nearest filtering (GLES 3 cannot filter
 * depth textures) and no colour buffer. A driver that refuses it is reported once; the view then has no
 * real-time shadows rather than wrong ones. */
static bool R_EnsureShadowTarget(void) {
    static bool refused;
    GLenum const none = GL_NONE;
    rendertarget_t *rt;
    GLenum status;
    if (tr.rt[RT_DEPTHMAP]) return true;
    if (refused) return false;
    rt = ri.MemAlloc(sizeof(*rt));
    R_Call(glGenFramebuffers, 1, &rt->buffer);
    R_Call(glGenTextures, 1, &rt->texture);
    R_BindGLTexture(GL_TEXTURE_2D, rt->texture);
    R_Call(glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    R_Call(glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    R_Call(glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    R_Call(glTexParameteri, GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    R_Call(glTexImage2D, GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, SHADOW_TEXSIZE, SHADOW_TEXSIZE, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, NULL);
    R_Call(glBindFramebuffer, GL_FRAMEBUFFER, rt->buffer);
    R_Call(glFramebufferTexture2D, GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, rt->texture, 0);
    R_Call(glDrawBuffers, 1, &none);
    R_Call(glReadBuffer, GL_NONE);
    status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    R_BindDefaultFramebuffer();
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        fprintf(stderr, "Real-time shadows: depth target refused (status 0x%04x); drawing without them\n", status);
        R_ReleaseRenderTexture(rt);
        refused = true;
        return false;
    }
    tr.rt[RT_DEPTHMAP] = rt;
    return true;
}

void R_ShutdownShadows(void) {
    R_ReleaseRenderTexture(tr.rt[RT_DEPTHMAP]);
    tr.rt[RT_DEPTHMAP] = NULL;
    tr.shadow_ready = false;
}

/* Casters only (models, and whatever terrain the game renderer's R_DrawWorld casts); only the colour pass emits
 * particles and events. Casters are culled against what the light sees, so an off-screen tree still shades the
 * ground in view. The game renderer opens its per-view pose and instance caches here; the colour pass reuses them. */
void R_RenderShadowMap(void) {
    frustum3_t const camera = tr.viewDef.frustum;
    vec3_t to_light;
    if (!R_EnsureShadowTarget()) return;
    R_ProfileStage(RP_SHADOW);
    to_light = R_ShadowLightDir();
    R_FitShadowMatrix(&tr.viewDef, &to_light, &tr.viewDef.lightMatrix);
    Frustum_Calculate(&tr.viewDef.lightMatrix, &tr.viewDef.frustum);
    tr.render_phase = RENDER_PHASE_LIGHTS;
    R_SetupGL(true);
    /* Bias depth writes away from receivers; unbiased, every model shadowed itself in stripes. */
    R_Call(glEnable, GL_POLYGON_OFFSET_FILL);
    R_Call(glPolygonOffset, 2.0f, 4.0f);
    R_DrawWorld();
    R_DrawEntities();
    R_Call(glDisable, GL_POLYGON_OFFSET_FILL);
    R_Call(glPolygonOffset, 0.0f, 0.0f);
    tr.viewDef.frustum = camera;
    tr.render_phase = RENDER_PHASE_SOLID;
    tr.shadow_ready = true;
}
