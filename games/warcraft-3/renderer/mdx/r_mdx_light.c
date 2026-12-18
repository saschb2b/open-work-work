#include "r_mdx.h"
#include "renderer/r_local.h"

bool MDLX_EvaluateLight(mdxModel_t const *model,
                        mdxLight_t const *light,
                        mat4_t const *modelMatrix,
                        uint32_t frame,
                        bool useVisibility,
                        rModelLight_t *output)
{
    float visibility = 1.0f;
    vec3_t color, ambc;
    float intensity, ambIntensity, astart;
    vec3_t pivot = { 0, 0, 0 };
    vec3_t localPos, localDirTarget, worldPos, worldDirTarget, worldDir;

    if (!model || !light || !modelMatrix || !output) return false;

    color = light->Color;
    ambc = light->AmbColor;
    intensity = light->Intensity;
    ambIntensity = light->AmbIntensity;
    astart = light->AttenuationStart;

    if (useVisibility && light->keytracks.Visibility)
        MDLX_GetModelKeytrackValue(model, light->keytracks.Visibility, frame, &visibility);
    if (useVisibility && visibility < EPSILON)
        return false;
    if (light->keytracks.Color)
        MDLX_GetAnimatedColorTrackValue(model, light->keytracks.Color, frame, &color);
    if (light->keytracks.Intensity)
        MDLX_GetModelKeytrackValue(model, light->keytracks.Intensity, frame, &intensity);
    if (light->keytracks.AmbColor)
        MDLX_GetAnimatedColorTrackValue(model, light->keytracks.AmbColor, frame, &ambc);
    if (light->keytracks.AmbIntensity)
        MDLX_GetModelKeytrackValue(model, light->keytracks.AmbIntensity, frame, &ambIntensity);
    if (light->keytracks.AttenuationStart)
        MDLX_GetModelKeytrackValue(model, light->keytracks.AttenuationStart, frame, &astart);

    if (light->node.node_id < (uint32_t)model->num_pivots)
        pivot = model->pivots[light->node.node_id];
    localPos = pivot;
    localDirTarget = (vec3_t){ pivot.x, pivot.y, pivot.z - 1.0f };
    if (light->node.node_id < MDX_MAX_NODES && model->nodes[light->node.node_id]) {
        localPos = Matrix4_multiply_vector3(&node_matrices[light->node.node_id], &pivot);
        localDirTarget = Matrix4_multiply_vector3(&node_matrices[light->node.node_id], &localDirTarget);
    }

    worldPos = Matrix4_multiply_vector3(modelMatrix, &localPos);
    worldDirTarget = Matrix4_multiply_vector3(modelMatrix, &localDirTarget);
    worldDir = Vector3_sub(&worldDirTarget, &worldPos);
    if (Vector3_lengthsq(&worldDir) < EPSILON)
        worldDir = (vec3_t){ 0, 0, -1 };
    else
        Vector3_normalize(&worldDir);

    *output = (rModelLight_t){
        .pos = worldPos,
        .dir = Vector3_unm(&worldDir),
        .color = color,
        .ambient = ambc,
        .atten_start = astart,
        .intensity = intensity * visibility,
        .ambient_intensity = ambIntensity * visibility,
        .type = (RMODELLIGHTTYPE)light->type,
    };
    return true;
}

/* Warcraft DNC instances are held on sequence 0 and scrubbed by a normalized
 * game-time ratio. Warsmash consumes the first light from each DNC instance
 * directly; its DNC world-light manager does not filter that light through the
 * normal scene-light visibility list. */
bool MDLX_SampleFirstLight(model_t const *model, float ratio, rModelLight_t *output) {
    mdxModel_t const *mdx;
    mdxSequence_t const *seq;
    mat4_t identity;
    uint32_t length, offset, frame;

    if (!model || model->modeltype != ID_MDLX || !model->mdx || !output)
        return false;
    mdx = model->mdx;
    if (!mdx->lights || !mdx->sequences || mdx->num_sequences < 1)
        return false;

    if (!isfinite(ratio)) ratio = 0.0f;
    ratio = MAX(0.0f, MIN(ratio, 1.0f));
    seq = &mdx->sequences[0];
    length = seq->interval[1] - seq->interval[0];
    if (length == 0) length = 1;
    offset = (uint32_t)floorf(ratio * (float)length);
    if (offset >= length) offset = length - 1;
    frame = seq->interval[0] + offset;

    /* A unit DNC is shared by every unit in the view. Avoid rebinding the same
     * tiny MDX hierarchy once per entity while keeping the cache render-frame
     * local so resource reloads cannot leave a stale cross-frame result. */
    {
        typedef struct {
            model_t const *model;
            uint32_t frame;
            uint32_t viewTime;
            rModelLight_t light;
        } dncSampleCache_t;
        static dncSampleCache_t cache[2];
        static uint32_t nextCache;

        FOR_LOOP(i, 2) {
            if (cache[i].model == model && cache[i].frame == frame &&
                cache[i].viewTime == tr.viewDef.time) {
                *output = cache[i].light;
                return true;
            }
        }

        Matrix4_identity(&identity);
        MDLX_BindBoneMatrices(mdx, &identity, frame, frame);
        if (!MDLX_EvaluateLight(mdx, mdx->lights, &identity, frame, false, output))
            return false;

        cache[nextCache] = (dncSampleCache_t){
            .model = model,
            .frame = frame,
            .viewTime = tr.viewDef.time,
            .light = *output,
        };
        nextCache = (nextCache + 1) % 2;
        return true;
    }
}

/* Omni lights collected for the current world view (via R_W3CollectSceneLights before terrain draws, eliminating
 * 1-frame lag and off-edge frustum cutoffs, #2799), or from the previous view when driven through MDLX_SceneLightsBegin
 * alone (unit tests). Per-chunk terrain selection ranks lights by peak share on each chunk's AABB. */
#define MDLX_LIGHT_DEDUP_DIST_SQ 0.0625f // world units^2 (0.25^2); merges pre-pass and entity-pass copies of one light

static struct {
    rModelLight_t lights[MDLX_SCENE_LIGHTS_MAX];
    int count;
} scene_lights[2];
static int scene_cur;
static bool scene_view_collected;

static int MDLX_SceneLightsReadSlot(void) { return scene_view_collected ? scene_cur : (scene_cur ^ 1); }

void MDLX_SceneLightsBegin(void) {
    scene_cur ^= 1;
    scene_lights[scene_cur].count = 0;
    scene_view_collected = false;
}

void MDLX_SceneLightsBeginView(void) {
    scene_cur ^= 1;
    scene_lights[scene_cur].count = 0;
    scene_view_collected = true;
}

int MDLX_SceneLightsCount(void) { return scene_lights[MDLX_SceneLightsReadSlot()].count; }

/* Add omni lights into the active view buffer, deduplicating by position and evicting the light farthest
 * from the camera target when the 256-slot buffer is full so nearby towers are never silently dropped (#2799). */
void MDLX_SceneLightsAdd(rModelLight_t const *lights, int count) {
    vec3_t const cam = tr.viewDef.camerastate[0].origin;
    FOR_LOOP(i, count) {
        int *kept = &scene_lights[scene_cur].count;
        rModelLight_t *dst = scene_lights[scene_cur].lights;
        bool duplicate = false;
        if (lights[i].type != R_MODEL_LIGHT_OMNI || lights[i].intensity <= 0.0f) continue;
        FOR_LOOP(k, *kept) {
            vec3_t const d = Vector3_sub(&dst[k].pos, &lights[i].pos);
            if (Vector3_lengthsq(&d) <= MDLX_LIGHT_DEDUP_DIST_SQ) { duplicate = true; break; }
        }
        if (duplicate) continue;
        if (*kept < MDLX_SCENE_LIGHTS_MAX) {
            dst[(*kept)++] = lights[i];
            continue;
        }
        /* Buffer full: replace the entry farthest from the camera target if this light is closer. */
        int far_idx = -1;
        float far_d2 = Vector3_lengthsq(&(vec3_t){
            lights[i].pos.x - cam.x, lights[i].pos.y - cam.y, lights[i].pos.z - cam.z });
        FOR_LOOP(k, *kept) {
            vec3_t const d = Vector3_sub(&dst[k].pos, &cam);
            float const d2 = Vector3_lengthsq(&d);
            if (d2 > far_d2) { far_d2 = d2; far_idx = k; }
        }
        if (far_idx >= 0) dst[far_idx] = lights[i];
    }
}

/* Keep a world model's omni lights for the terrain; the shadow pass and no-world views (portraits) add none. A model
 * sets its lights once per geoset and pass, so a light already kept at the same place is skipped: each copy lit the
 * ground again, 2.4 times as bright as 1.29.2 on Sheep Tag. */
static void MDLX_KeepSceneLights(rModelLight_t const *lights, int count) {
    if (tr.render_phase == RENDER_PHASE_LIGHTS || (tr.viewDef.rdflags & RDF_NOWORLDMODEL)) return;
    MDLX_SceneLightsAdd(lights, count);
}

/* Up to max of the view's omni lights, nearest to centre first, into out; returns how many. A light lighting
 * centre by less than `share` (0 takes every one) is left out. */
int MDLX_SceneLightsNear(vec3_t const *centre, float share, rModelLight_t *out, int max) {
    int const slot = MDLX_SceneLightsReadSlot(), n = scene_lights[slot].count;
    float dist[MDLX_SCENE_LIGHTS_MAX];
    bool used[MDLX_SCENE_LIGHTS_MAX] = { 0 };
    int count = 0;
    FOR_LOOP(i, n) {
        used[i] = R_OmniLightShare(&scene_lights[slot].lights[i], centre) < share;
        dist[i] = Vector3_distance(&scene_lights[slot].lights[i].pos, centre);
    }
    while (count < max) {
        int best = -1;
        FOR_LOOP(i, n) if (!used[i] && (best < 0 || dist[i] < dist[best])) best = i;
        if (best < 0) break;
        used[best] = true;
        out[count++] = scene_lights[slot].lights[best];
    }
    return count;
}

/* Up to max omni lights that illuminate `box` by at least `min_share`, strongest contribution to the box first
 * (tie-breaking by distance to box center). Chunk-space selection prevents lights from snapping off when panning
 * the camera or dropping center/outer towers in dense grids (#2799). */
int MDLX_SceneLightsForBox(box3_t const *box, float min_share, rModelLight_t *out, int max) {
    int const slot = MDLX_SceneLightsReadSlot(), n = scene_lights[slot].count;
    vec3_t const centre = Box3_Center(box);
    float shares[MDLX_SCENE_LIGHTS_MAX], dist[MDLX_SCENE_LIGHTS_MAX];
    bool used[MDLX_SCENE_LIGHTS_MAX] = { 0 };
    int count = 0;

    if (!box || !out || max <= 0 || n <= 0) return 0;
    FOR_LOOP(i, n) {
        shares[i] = R_OmniLightBoxShare(&scene_lights[slot].lights[i], box);
        used[i] = shares[i] < min_share;
        dist[i] = Vector3_distance(&scene_lights[slot].lights[i].pos, &centre);
    }
    while (count < max) {
        int best = -1;
        FOR_LOOP(i, n) {
            if (used[i]) continue;
            if (best < 0 || shares[i] > shares[best] + EPSILON ||
                (fabsf(shares[i] - shares[best]) <= EPSILON && dist[i] < dist[best]))
                best = i;
        }
        if (best < 0) break;
        used[best] = true;
        out[count++] = scene_lights[slot].lights[best];
    }
    return count;
}

/* A world model the last view's lights reach: drawn one by one, as an instanced batch carries no lights of its own. */
bool MDLX_SceneLightsReach(mat4_t const *transform) {
    rModelLight_t near;
    vec3_t const origin = { transform->v[12], transform->v[13], transform->v[14] };
    return MDLX_SceneLightsNear(&origin, MDLX_MODEL_LIGHT_SHARE, &near, 1) > 0;
}

/* Add the last view's lights that reach a model after its own (#1421): 1.29.2 lit Sheep Tag's crates with the lightning
 * bolts and torches beside them. A light at the place of one of the model's own is that light again. */
static int MDLX_AddSceneLights(mat4_t const *transform, rModelLight_t *own, int count, int max) {
    rModelLight_t near[BZ_MODEL_LIGHT_MAX];
    vec3_t const origin = { transform->v[12], transform->v[13], transform->v[14] };
    int const found = MDLX_SceneLightsNear(&origin, MDLX_MODEL_LIGHT_SHARE, near, BZ_MODEL_LIGHT_MAX);
    int total = count;
    FOR_LOOP(i, found) {
        int k = 0;
        while (k < count && memcmp(&own[k].pos, &near[i].pos, sizeof(vec3_t))) k++;
        if (k == count && total < max) own[total++] = near[i];
    }
    return total;
}

static int MDLX_CollectModelLights(mdxModel_t const *model,
                                   mat4_t const *modelMatrix,
                                   uint32_t frame,
                                   rModelLight_t *lights,
                                   int maxLights)
{
    int count = 0;

    FOR_EACH_LIST(mdxLight_t, light, model->lights) {
        rModelLight_t evaluated;
        if (!MDLX_EvaluateLight(model, light, modelMatrix, frame, true, &evaluated))
            continue;
        if (count < maxLights)
            lights[count] = evaluated;
        count++;
    }

    return MIN(count, maxLights);
}

/* This pass's use of the real-time shadow map: write it, read it, or (portraits, UI, classic) ignore it. */
int MDLX_ShadowMode(void) {
    if (tr.render_phase == RENDER_PHASE_LIGHTS) return BZ_SHADOW_CAST;
    return tr.shadow_ready ? BZ_SHADOW_RECEIVE : BZ_SHADOW_NONE;
}

/* View uniforms shared by every model draw of one pass: camera (or light) projection, fog-of-war texture
 * matrix and scene fog. */
void MDLX_SetViewState(modelProg_t *shader) {
    GLfloat const *viewProjection =
        tr.render_phase == RENDER_PHASE_LIGHTS ? tr.viewDef.lightMatrix.v : tr.viewDef.viewProjectionMatrix.v;
    memcpy(&shader->state.viewProjection, viewProjection, sizeof(mat4_t));
    shader->state.shadowMode = MDLX_ShadowMode();
    shader->state.textureMatrix = tr.viewDef.textureMatrix;
    shader->state.lightMatrix = tr.viewDef.lightMatrix;
    shader->state.scene = tr.scene;
    shader->state.fogEnable = tr.viewDef.fogEnable ? 1 : 0;
    if (tr.viewDef.fogEnable) {
        shader->state.fogColor = (vec3_t){ tr.viewDef.fogColor.x, tr.viewDef.fogColor.y, tr.viewDef.fogColor.z };
        shader->state.fogParams = R_SceneFogParams(&tr.viewDef);
    }
}

/* A HUD portrait's light in 1.29.2, fitted to a white sphere's pixels within 0.004 (#2890). It is fixed in the model's
 * space whatever camera the model has, is the same at noon and midnight, and a model's own lights add to it. */
static rModelLight_t const portrait_light = {
    .dir = { 0.616f, -0.484f, 0.622f }, // unit vector toward the light
    .color = { 1.0f, 1.0f, 1.0f }, .intensity = 1.0f,
    .ambient = { 0.33f, 0.33f, 0.33f }, .ambient_intensity = 1.0f, // the side facing away draws at 84 of 255
    .type = R_MODEL_LIGHT_DIRECT,
};

/* The fixed lighting of a world without a day/night model, or a model-only view without authored lights. */
static void MDLX_DefaultSun(modelLighting_t *lighting, bool portrait) {
    float const ambient = portrait ? 0.58f : 0.35f, direct = portrait ? 0.62f : 0.75f;
    float const *m = tr.viewDef.lightMatrix.v;
    lighting->ambient = (vec3_t){ ambient, ambient, ambient };
    lighting->lights[0] = (rModelLight_t){
        .dir = { -m[2], -m[6], -m[10] }, .color = { direct, direct, direct },
        .intensity = 1.0f, .type = R_MODEL_LIGHT_DIRECT,
    };
    lighting->count = 1;
}

/* A NULL draw is an instanced batch: world lighting, no portrait, no light nodes (such models are never
 * instanced). The pose must be bound first, light nodes read it. */
void MDLX_SetLighting(modelProg_t *shader, mdxEntityDraw_t const *draw) {
    modelLighting_t lighting;
    bool const portrait = draw && (draw->entity->flags & RF_PORTRAIT_LIGHTING);
    bool const hud = portrait && (tr.viewDef.rdflags & RDF_PORTRAIT);
    environLight_t const *env = tr.viewDef.entityLight.valid ? &tr.viewDef.entityLight : &tr.viewDef.terrainLight;

    /* A local light adds to daylight. Choosing the sun after collecting lights let a single nearby torch
     * replace both sun and ambient in a world without DNC, turning the sides facing away from it black. */
    if (!R_LightingFromEnviron(portrait ? NULL : env, &lighting) && !portrait && !(tr.viewDef.rdflags & RDF_NOWORLDMODEL))
        MDLX_DefaultSun(&lighting, false);
    /* A portrait took its model's own lights instead of this one, so Lego Wars' Magic Tower drew black around its flame. */
    if (hud) lighting.lights[lighting.count++] = portrait_light;
    if (draw) {
        rModelLight_t *more = &lighting.lights[lighting.count];
        int const room = BZ_MODEL_LIGHT_MAX - (int)lighting.count;
        int const own = MDLX_CollectModelLights(draw->model, draw->transform, draw->entity->frame, more, room);
        if (!portrait) MDLX_KeepSceneLights(more, own);
        lighting.count += portrait ? own : MDLX_AddSceneLights(draw->transform, more, own, room);
    }
    if (!lighting.count) MDLX_DefaultSun(&lighting, portrait);
    else if (portrait && !hud) lighting.ambient = (vec3_t){ 0.22f, 0.22f, 0.22f };
    R_SetModelLighting(shader, &lighting);
    /* Enhanced reads relief off the texture at the battlefield's scale. A head filling the view came out in grey blotches
     * (#2889). The view's other uniforms are cached between draws, so the mode is set for every draw. */
    shader->state.scene.mode = hud ? LIGHTING_CLASSIC : tr.scene.mode;
}
