#include "r_weather.h"
#include "r_weather_local.h"
#include "w3m/r_war3map.h"
#include "common/stb_slk.h"
#include "games/warcraft-3/common/weather.h"

#define MAX_RENDER_WEATHER_EFFECTS 256
#define WEATHER_SCALE_QUANT 16.0f
#define WEATHER_MIN_EMIT_RADIUS 1024.0f
#define WEATHER_DEG2RAD 0.01745329251994329577f

static slkField_t const weather_schema[] = {
    { "", offsetof(w3WeatherArt_t, id), STB_SLK_FOURCC },
    { "name", offsetof(w3WeatherArt_t, name), STB_SLK_STR },
    { "texDir", offsetof(w3WeatherArt_t, texDir), STB_SLK_STR },
    { "texFile", offsetof(w3WeatherArt_t, texFile), STB_SLK_STR },
    { "alphaMode", offsetof(w3WeatherArt_t, alphaMode), STB_SLK_INT },
    { "useFog", offsetof(w3WeatherArt_t, useFog), STB_SLK_BOOL },
    { "height", offsetof(w3WeatherArt_t, height), STB_SLK_FLOAT },
    { "angx", offsetof(w3WeatherArt_t, angleX), STB_SLK_FLOAT },
    { "angy", offsetof(w3WeatherArt_t, angleY), STB_SLK_FLOAT },
    { "emrate", offsetof(w3WeatherArt_t, emissionRate), STB_SLK_FLOAT },
    { "lifespan", offsetof(w3WeatherArt_t, lifespan), STB_SLK_FLOAT },
    { "particles", offsetof(w3WeatherArt_t, particles), STB_SLK_INT },
    { "veloc", offsetof(w3WeatherArt_t, velocity), STB_SLK_FLOAT },
    { "accel", offsetof(w3WeatherArt_t, acceleration), STB_SLK_FLOAT },
    { "var", offsetof(w3WeatherArt_t, variation), STB_SLK_FLOAT },
    { "texr", offsetof(w3WeatherArt_t, rows), STB_SLK_INT },
    { "texc", offsetof(w3WeatherArt_t, columns), STB_SLK_INT },
    { "head", offsetof(w3WeatherArt_t, head), STB_SLK_BOOL },
    { "tail", offsetof(w3WeatherArt_t, tail), STB_SLK_BOOL },
    { "taillen", offsetof(w3WeatherArt_t, tailLength), STB_SLK_FLOAT },
    { "lati", offsetof(w3WeatherArt_t, latitude), STB_SLK_FLOAT },
    { "long", offsetof(w3WeatherArt_t, longitude), STB_SLK_FLOAT },
    { "midTime", offsetof(w3WeatherArt_t, midTime), STB_SLK_FLOAT },
    { "redStart", offsetof(w3WeatherArt_t, redStart), STB_SLK_INT },
    { "greenStart", offsetof(w3WeatherArt_t, greenStart), STB_SLK_INT },
    { "blueStart", offsetof(w3WeatherArt_t, blueStart), STB_SLK_INT },
    { "redMid", offsetof(w3WeatherArt_t, redMid), STB_SLK_INT },
    { "greenMid", offsetof(w3WeatherArt_t, greenMid), STB_SLK_INT },
    { "blueMid", offsetof(w3WeatherArt_t, blueMid), STB_SLK_INT },
    { "redEnd", offsetof(w3WeatherArt_t, redEnd), STB_SLK_INT },
    { "greenEnd", offsetof(w3WeatherArt_t, greenEnd), STB_SLK_INT },
    { "blueEnd", offsetof(w3WeatherArt_t, blueEnd), STB_SLK_INT },
    { "alphaStart", offsetof(w3WeatherArt_t, alphaStart), STB_SLK_INT },
    { "alphaMid", offsetof(w3WeatherArt_t, alphaMid), STB_SLK_INT },
    { "alphaEnd", offsetof(w3WeatherArt_t, alphaEnd), STB_SLK_INT },
    { "scaleStart", offsetof(w3WeatherArt_t, scaleStart), STB_SLK_FLOAT },
    { "scaleMid", offsetof(w3WeatherArt_t, scaleMid), STB_SLK_FLOAT },
    { "scaleEnd", offsetof(w3WeatherArt_t, scaleEnd), STB_SLK_FLOAT },
    { "hUVStart", offsetof(w3WeatherArt_t, headUVStart), STB_SLK_INT },
    { "hUVMid", offsetof(w3WeatherArt_t, headUVMid), STB_SLK_INT },
    { "hUVEnd", offsetof(w3WeatherArt_t, headUVEnd), STB_SLK_INT },
    { "tUVStart", offsetof(w3WeatherArt_t, tailUVStart), STB_SLK_INT },
    { "tUVMid", offsetof(w3WeatherArt_t, tailUVMid), STB_SLK_INT },
    { "tUVEnd", offsetof(w3WeatherArt_t, tailUVEnd), STB_SLK_INT },
    { "AmbientSound", offsetof(w3WeatherArt_t, ambientSound), STB_SLK_STR },
    { "version", offsetof(w3WeatherArt_t, version), STB_SLK_INT },
    { NULL, 0, 0 },
};

/* Weather.slk alphaMode -> the blend retail 1.29.2 draws the row with, traced in its OpenGL path
 * (docs/games/warcraft-3/weather.md, Retail Weather Alpha): 0 is GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA (RLhr); 1 is
 * GL_SRC_ALPHA, GL_ONE (RAlr, LRaa, FDwh), which the shared particle path names BLEND_MODE_ADD. Shipped rows use only
 * these two values. */
static BLEND_MODE const weather_blends[] = {
    BLEND_MODE_BLEND,
    BLEND_MODE_ADD,
};

static w3WeatherArt_t *weather_rows;
static uint32_t weather_count;
static slkIndex_t weather_index;
static renderWeatherEffect_t weather_effects[MAX_RENDER_WEATHER_EFFECTS];
static uint32_t weather_rng = 0x7f4a7c15u;
static uint32_t weather_sync;
static weatherGrid_t weather_grid;

static float R_WeatherRandom01(void) {
    weather_rng ^= weather_rng << 13;
    weather_rng ^= weather_rng >> 17;
    weather_rng ^= weather_rng << 5;
    return (float)(weather_rng & 0x00ffffffu) / 16777216.0f;
}

/* Weather latitude is the ParticleEmitter2-style cone around the authored base
 * direction. Keep this renderer-local so cosmetic randomness never consumes
 * gameplay RNG. */
static vec3_t R_WeatherSpreadDirection(vec3_t const *axis, float latitude_degrees) {
    float latitude = MAX(latitude_degrees, 0.0f) * WEATHER_DEG2RAD;
    float theta = R_WeatherRandom01() * 6.28318530717958647692f;
    float phi = R_WeatherRandom01() * latitude;
    vec3_t reference = fabsf(axis->z) < 0.999f ? (vec3_t){ 0, 0, 1 } : (vec3_t){ 1, 0, 0 };
    vec3_t tangent = Vector3_cross(&reference, axis);
    vec3_t bitangent;
    vec3_t spread;

    Vector3_normalize(&tangent);
    bitangent = Vector3_cross(axis, &tangent);
    spread = Vector3_scale(axis, cosf(phi));
    spread = Vector3_mad(&spread, sinf(phi) * cosf(theta), &tangent);
    spread = Vector3_mad(&spread, sinf(phi) * sinf(theta), &bitangent);
    return spread;
}

static renderWeatherEffect_t *R_WeatherFind(uint32_t handle) {
    FOR_LOOP(i, MAX_RENDER_WEATHER_EFFECTS)
        if (weather_effects[i].inuse && weather_effects[i].handle == handle) return weather_effects + i;
    return NULL;
}

static texture_t const *R_WeatherTexture(w3WeatherArt_t const *art) {
    PATHSTR path;

    if (!art || !art->texFile || !*art->texFile) return NULL;
    if (art->texDir && *art->texDir)
        snprintf(path, sizeof(path), "%s\\%s.blp", art->texDir, art->texFile);
    else
        snprintf(path, sizeof(path), "%s.blp", art->texFile);
    return R_LoadTexture(path);
}

static void R_WeatherResolve(renderWeatherEffect_t *effect) {
    if (!effect || !effect->inuse) return;
    effect->art = FS_SLKLookup(&weather_index, effect->effect_id);
    if (!effect->art) {
        /* MAKEFOURCC keeps the first character in the low byte; printing the high byte first logged RLhr as rhLR. */
        fprintf(stderr, "R_WeatherResolve: unresolved Weather.slk row '%.4s' (0x%08x)\n", (cstring_t)&effect->effect_id, effect->effect_id);
        effect->texture = NULL;
        return;
    }
    if (!effect->art->head && !effect->art->tail)
        fprintf(stderr, "R_WeatherResolve: Weather.slk row '%.4s' has neither head nor tail; effect will not render\n", (cstring_t)&effect->effect_id);
    if (effect->art->alphaMode >= sizeof(weather_blends) / sizeof(*weather_blends))
        fprintf(stderr, "R_WeatherResolve: Weather.slk row '%.4s' has untraced alphaMode %u; drawn with alphaMode 0's blend\n", (cstring_t)&effect->effect_id, effect->art->alphaMode);
    effect->texture = R_WeatherTexture(effect->art);
}

static uint32_t R_WeatherLoadSlk(cstring_t filename, void **dest) {
    PATHSTR scoped;
    uint32_t count = 0;

    if (R_MapAssetCandidate(filename, scoped, sizeof(scoped)))
        count = ri.LoadSlk(scoped, weather_schema, dest, sizeof(w3WeatherArt_t));
    if (!count) count = ri.LoadSlk(filename, weather_schema, dest, sizeof(w3WeatherArt_t));
    return count;
}

void R_WeatherInit(void) {
    memset(weather_effects, 0, sizeof(weather_effects));
    weather_sync = 0;
    R_WeatherGridFree(&weather_grid);
}

void R_WeatherShutdown(void) {
    memset(weather_effects, 0, sizeof(weather_effects));
    weather_sync = 0;
    R_WeatherGridFree(&weather_grid);
    FS_SLKFreeIndex(&weather_index);
    FS_SLKFreeRows(weather_schema, weather_rows, weather_count, sizeof(w3WeatherArt_t));
    weather_rows = NULL;
    weather_count = 0;
}

void R_WeatherRegisterMap(void) {
    FS_SLKFreeIndex(&weather_index);
    FS_SLKFreeRows(weather_schema, weather_rows, weather_count, sizeof(w3WeatherArt_t));
    weather_rows = NULL;
    weather_count = R_WeatherLoadSlk("TerrainArt\\Weather.slk", (void **)&weather_rows);
    FS_SLKBuildIndex(&weather_index, weather_rows, weather_count, sizeof(w3WeatherArt_t));
    memset(weather_effects, 0, sizeof(weather_effects));
    weather_rng = 0x7f4a7c15u;
    weather_sync = 0;
    R_WeatherGridFree(&weather_grid);
}

/* Keep the emitter grid laid over the current terrain. A new terrain (a map load, an editor resize) gets a fresh
 * grid, and every effect joins it again in creation order. */
static void R_WeatherSyncGrid(void) {
    box2_t extent;

    if (!R_W3TerrainExtent(&extent)) {
        R_WeatherGridFree(&weather_grid);
        FOR_LOOP(i, MAX_RENDER_WEATHER_EFFECTS) weather_effects[i].joined = false;
        return;
    }
    if (weather_grid.slots && !memcmp(&extent, &weather_grid.extent, sizeof(extent))) return;
    R_WeatherGridReset(&weather_grid, &extent);
    FOR_LOOP(i, MAX_RENDER_WEATHER_EFFECTS) weather_effects[i].joined = false;
}

/* The effect off the grid that the server created next after prev (NULL: first): handles count up, while snapshot
 * order follows reusable server slots. Retail gives a cell's slot to whichever effect of a category came first. */
static renderWeatherEffect_t *R_WeatherNextToJoin(renderWeatherEffect_t const *prev) {
    renderWeatherEffect_t *next = NULL;

    FOR_LOOP(i, MAX_RENDER_WEATHER_EFFECTS) {
        renderWeatherEffect_t *effect = weather_effects + i;
        if (effect->inuse && !effect->joined && (!prev || effect->handle > prev->handle) &&
            (!next || effect->handle < next->handle))
            next = effect;
    }
    return next;
}

/* Reconcile the renderer's effects with the latest client view, replaying what changed on the emitter grid as the
 * retail natives would: removals, rawcode changes and enable switches, then new effects joining in creation order. */
static void R_WeatherSync(void) {
    uint32_t sync = ++weather_sync;
    renderWeatherEffect_t *effect;

    R_WeatherSyncGrid();
    FOR_LOOP(i, tr.viewDef.num_weather_effects) {
        wc3WeatherEffect_t const *state = tr.viewDef.weather_effects + i;
        effect = R_WeatherFind(state->handle);
        if (!effect) FOR_LOOP(j, MAX_RENDER_WEATHER_EFFECTS) if (!weather_effects[j].inuse) {
            effect = weather_effects + j;
            memset(effect, 0, sizeof(*effect));
            effect->inuse = true;
            break;
        }
        if (!effect) continue;
        effect->seen = sync;
        if (effect->effect_id != state->effect_id || memcmp(&effect->bounds, &state->bounds, sizeof(state->bounds)))
            R_WeatherGridLeave(&weather_grid, effect);
        if (effect->effect_id != state->effect_id) {
            effect->effect_id = state->effect_id;
            R_WeatherResolve(effect);
        }
        if (effect->enabled != !!state->enabled) R_WeatherGridEnable(&weather_grid, effect, !!state->enabled);
        effect->enabled = !!state->enabled;
        effect->handle = state->handle;
        effect->bounds = state->bounds;
    }
    FOR_LOOP(i, MAX_RENDER_WEATHER_EFFECTS)
        if (weather_effects[i].inuse && weather_effects[i].seen != sync) {
            R_WeatherGridLeave(&weather_grid, weather_effects + i);
            memset(weather_effects + i, 0, sizeof(*weather_effects));
        }
    for (effect = NULL; weather_grid.slots && (effect = R_WeatherNextToJoin(effect));) {
        R_WeatherGridJoin(&weather_grid, effect);
        if (effect->enabled) R_WeatherGridEnable(&weather_grid, effect, true);
    }
}

static box2_t R_WeatherEmissionBounds(void) {
    float radius = MAX(WEATHER_MIN_EMIT_RADIUS, tr.viewDef.camerastate[0].distance * 1.25f);
    vec3_t center = tr.viewDef.camerastate[0].origin;
    return (box2_t){
        .min = { center.x - radius, center.y - radius },
        .max = { center.x + radius, center.y + radius },
    };
}

static uint8_t R_WeatherByte(uint32_t value) {
    return (uint8_t)MIN(value, 255u);
}

static uint8_t R_WeatherScale(float value) {
    int32_t encoded = (int32_t)lroundf(MAX(value, 0.0f) * WEATHER_SCALE_QUANT);
    return (uint8_t)MIN(MAX(encoded, 0), 255);
}

/* One particle of a cell's emitter, anywhere over the cell, at the row's height above the cell's mean ground: retail
 * places an emitter over its whole cell at that height (VA 0x007963a0, 0x0097f1c0). */
static bool R_WeatherSpawn(weatherEmitter_t const *slot, box2_t const *cell, float ground) {
    w3WeatherArt_t const *art = slot->art;
    cparticle_t *p, *tail_particle = NULL;
    float ax, ay, speed;
    vec3_t direction;
    bool draw_head, draw_tail;

    if (!art || art->lifespan <= 0.0f || (!art->head && !art->tail)) return false;
    p = R_SpawnParticle();
    if (!p) return false;
    p->emitter_id = slot->handle;
    memset(p->color, 0, sizeof(p->color));
    p->texture = slot->texture;
    p->org.x = cell->min.x + (cell->max.x - cell->min.x) * R_WeatherRandom01();
    p->org.y = cell->min.y + (cell->max.y - cell->min.y) * R_WeatherRandom01();
    p->org.z = ground + art->height;

    ax = art->angleX * WEATHER_DEG2RAD;
    ay = art->angleY * WEATHER_DEG2RAD;
    direction = (vec3_t){ sinf(ay) * cosf(ax), -sinf(ax), cosf(ay) * cosf(ax) };
    direction = R_WeatherSpreadDirection(&direction, art->latitude);
    speed = art->velocity + (R_WeatherRandom01() - 0.5f) * art->variation;
    p->vel = Vector3_scale(&direction, speed);
    p->accel = Vector3_scale(&direction, art->acceleration);

    p->color[0] = (color32_t){ R_WeatherByte(art->redStart), R_WeatherByte(art->greenStart), R_WeatherByte(art->blueStart), R_WeatherByte(art->alphaStart) };
    p->color[1] = (color32_t){ R_WeatherByte(art->redMid), R_WeatherByte(art->greenMid), R_WeatherByte(art->blueMid), R_WeatherByte(art->alphaMid) };
    p->color[2] = (color32_t){ R_WeatherByte(art->redEnd), R_WeatherByte(art->greenEnd), R_WeatherByte(art->blueEnd), R_WeatherByte(art->alphaEnd) };
    p->size[0] = R_WeatherScale(art->scaleStart);
    p->size[1] = R_WeatherScale(art->scaleMid);
    p->size[2] = R_WeatherScale(art->scaleEnd);
    p->size_value_scale = 1.0f / WEATHER_SCALE_QUANT;
    p->size_time_scale = 1.0f / art->lifespan;
    p->midtime = (uint8_t)MIN(MAX((int32_t)lroundf(art->midTime * 255.0f), 1), 254);
    p->rows = (uint8_t)MIN(MAX(art->rows, 1u), 255u);
    p->columns = (uint8_t)MIN(MAX(art->columns, 1u), 255u);
    p->use_uv_curve = true;
    /* alphaMode picks the traced retail blend. Every row used to draw with normal blending, so alphaMode 1's textures
     * on black (LRaa's rays of light, the FD dungeon fogs) showed their background as dark streaks (issue #420).
     * TODO: an alphaMode no shipped row has is untraced; it keeps mode 0's blend, which R_WeatherResolve reports. */
    p->blend_mode = art->alphaMode < sizeof(weather_blends) / sizeof(*weather_blends) ? weather_blends[art->alphaMode] : BLEND_MODE_BLEND;
    p->time = 0.0f;
    p->lifespan = art->lifespan;

    draw_tail = art->tail;
    draw_head = art->head;
    if (draw_head) {
        p->uv_start = (uint16_t)MIN(art->headUVStart, 0xffffu);
        p->uv_mid = (uint16_t)MIN(art->headUVMid, 0xffffu);
        p->uv_end = (uint16_t)MIN(art->headUVEnd, 0xffffu);
    } else {
        p->uv_start = (uint16_t)MIN(art->tailUVStart, 0xffffu);
        p->uv_mid = (uint16_t)MIN(art->tailUVMid, 0xffffu);
        p->uv_end = (uint16_t)MIN(art->tailUVEnd, 0xffffu);
        p->tail = Vector3_scale(&p->vel, art->tailLength);
    }

    if (draw_head && draw_tail) {
        tail_particle = R_SpawnParticle();
        if (!tail_particle) {
            R_DiscardParticle(p);
            return false;
        }
        {
            cparticle_t *next = tail_particle->next;
            *tail_particle = *p;
            tail_particle->next = next;
            tail_particle->uv_start = (uint16_t)MIN(art->tailUVStart, 0xffffu);
            tail_particle->uv_mid = (uint16_t)MIN(art->tailUVMid, 0xffffu);
            tail_particle->uv_end = (uint16_t)MIN(art->tailUVEnd, 0xffffu);
            tail_particle->tail = Vector3_scale(&tail_particle->vel, art->tailLength);
            tail_particle->emitter_id = 0; /* one authored particle may draw two primitives */
        }
    }
    return true;
}

/* Whether a cell's emitters update this frame. Retail updates only cells in view: Prologue01's rain covers 64 cells
 * and 23 emitted in the trace. Its exact test is not traced, so the cell's box from its ground to its highest
 * emitter goes against the camera frustum. */
static bool R_WeatherCellVisible(box2_t const *cell, float ground, float top) {
    box3_t box = { { cell->min.x, cell->min.y, MIN(ground, top) }, { cell->max.x, cell->max.y, MAX(ground, top) } };
    return (tr.viewDef.rdflags & RDF_NOFRUSTUMCULL) || Frustum_ContainsAABox(&tr.viewDef.frustum, &box);
}

/* Run the emitters of the visible cells around the camera. A cell shares its rate among its enabled emitters: each
 * gets 1/n of its row's per-second emrate (VA 0x00795b50, 0x00796370, 0x0097d170). Nothing caps by the row's
 * particles column, which retail never reads; the shared particle pool is the only bound. */
void R_WeatherEmit(void) {
    weatherCells_t range;
    box2_t window;
    float seconds;

    if (tr.viewDef.rdflags & RDF_NOWORLDMODEL) return;
    R_WeatherSync();
    seconds = (float)tr.viewDef.deltaTime / 1000.0f;
    window = R_WeatherEmissionBounds();
    if (!seconds || !R_WeatherGridRange(&weather_grid, &window, &range)) return;
    for (uint32_t y = range.y0; y <= range.y1; y++)
        for (uint32_t x = range.x0; x <= range.x1; x++) {
            weatherEmitter_t *slots = R_WeatherGridCell(&weather_grid, x, y);
            box2_t cell = R_WeatherGridCellBounds(&weather_grid, x, y);
            float ground, top = 0.0f;
            uint32_t on = 0;
            FOR_LOOP(c, WEATHER_CATEGORY_COUNT)
                if (slots[c].refs && slots[c].enabled) on++, top = MAX(top, slots[c].art ? slots[c].art->height : 0.0f);
            if (!on) continue;
            ground = R_W3TerrainMeanHeight(&cell);
            if (!R_WeatherCellVisible(&cell, ground, ground + top)) continue;
            FOR_LOOP(c, WEATHER_CATEGORY_COUNT) {
                weatherEmitter_t *slot = slots + c;
                uint32_t count;
                if (!slot->refs || !slot->enabled || !slot->art || !slot->texture || slot->art->emissionRate <= 0.0f)
                    continue;
                slot->accum += slot->art->emissionRate / (float)on * seconds;
                count = (uint32_t)slot->accum;
                slot->accum -= (float)count;
                while (count-- && R_WeatherSpawn(slot, &cell, ground));
            }
        }
}
