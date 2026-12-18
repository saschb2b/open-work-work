/*
 * cl_configstrings.c — Client-side configstring resource lifecycle.
 *
 * Parsing stores the server table; this module performs the initial precache
 * pass and the late replacement pass so those lifecycles cannot be confused.
 */
#include <stdlib.h>

#include "client.h"
#include "common/map_load_debug.h"
#include "sound/s_local.h"

#ifdef DEBUG_MAP_LOAD
static struct {
    uint32_t visits, cached, model_loads, portrait_probes, portrait_loads;
    double model_ms, portrait_probe_ms, portrait_load_ms;
} cl_model_load_debug;

/* Start a fresh set of counters for one client preload/refresh phase. */
void CL_ResetModelLoadDebug(void) {
    memset(&cl_model_load_debug, 0, sizeof(cl_model_load_debug));
}

/* Emit aggregate model and portrait work for the named map-loading phase. */
void CL_ReportModelLoadDebug(cstring_t phase, cstring_t map) {
    MAP_LOAD_LOG("map=%s phase=%s visits=%u cached=%u model-loads=%u model-ms=%.3f portrait-probes=%u portrait-loads=%u portrait-probe-ms=%.3f portrait-load-ms=%.3f\n",
                     map, phase, cl_model_load_debug.visits, cl_model_load_debug.cached,
                     cl_model_load_debug.model_loads, cl_model_load_debug.model_ms,
                     cl_model_load_debug.portrait_probes, cl_model_load_debug.portrait_loads,
                     cl_model_load_debug.portrait_probe_ms, cl_model_load_debug.portrait_load_ms);
}
#endif

/* Avoid reloading a resource when the server resends the same configstring. */
static bool CL_SameResource(void const *handle, cstring_t olds, cstring_t name) {
    return handle && name && name[0] && olds && !strcmp(olds, name);
}

/* Derive the companion _Portrait path from a model filename's basename extension.
 * Using strstr(".m") previously broke on uppercase .MDX and directories containing ".m". */
static void CL_BuildPortraitModelPath(cstring_t name, string_t out, size_t out_size) {
    cstring_t back, fwd, base, dot;
    size_t base_len;

    if (!out || !out_size) return;
    out[0] = '\0';
    if (!name || !*name) return;
    back = strrchr(name, '\\');
    fwd = strrchr(name, '/');
    base = back && (!fwd || back > fwd) ? back + 1 : fwd ? fwd + 1 : name;
    dot = strrchr(base, '.');
    if (dot && (!strcasecmp(dot, ".mdx") || !strcasecmp(dot, ".mdl"))) {
        base_len = MIN((size_t)(dot - name), out_size - 1);
        memcpy(out, name, base_len);
        out[base_len] = '\0';
        snprintf(out + base_len, out_size - base_len, "_Portrait.mdx");
    } else if (!dot) {
        snprintf(out, out_size, "%s_Portrait.mdx", name);
    }
}

/* Probe both the active map asset scope (for map-imported models before/without priority_archive)
 * and the global archive search order. */
static bool CL_ScopedFileExists(cstring_t path) {
    cstring_t const scopes[2] = { cl.configstrings[CS_ASSET_SCOPE], cl.configstrings[CS_WORLD] };
    if (!path || !*path) return false;
    if (path[0] != '/' && path[0] != '\\' && !(path[0] && path[1] == ':')) {
        FOR_LOOP(i, 2) {
            PATHSTR scoped;
            cstring_t const scope = scopes[i];
            if (!scope || !*scope || (i == 1 && !strcmp(scope, scopes[0]))) continue;
            int const n = snprintf(scoped, sizeof(scoped), "%s\\%s", scope, path);
            if (n > 0 && (size_t)n < sizeof(scoped) && FS_FileExists(scoped)) return true;
        }
    }
    return FS_FileExists(path);
}

/* Register the model and its companion portrait for one model configstring. */
static void CL_RegisterModelConfigString(uint32_t index, bool replace, cstring_t olds) {
    uint32_t model = index - CS_MODELS;
    cstring_t name = cl.configstrings[index];
#ifdef DEBUG_MAP_LOAD
    cl_model_load_debug.visits++;
#endif
    if (!replace && cl.models[model]) {
#ifdef DEBUG_MAP_LOAD
        cl_model_load_debug.cached++;
#endif
        return;
    }
    if (replace && CL_SameResource(cl.models[model], olds, name)) {
#ifdef DEBUG_MAP_LOAD
        cl_model_load_debug.cached++;
#endif
        return;
    }
    if (cl.models[model]) SAFE_DELETE(cl.models[model], re.ReleaseModel);
    if (cl.portraits[model]) SAFE_DELETE(cl.portraits[model], re.ReleaseModel);
    if (!*name) return;
    PATHSTR portrait = { 0 };
    CL_BuildPortraitModelPath(name, portrait, sizeof(portrait));
#ifdef DEBUG_MAP_LOAD
    double phase_start = MAP_LOAD_NOW();
#endif
    cl.models[model] = re.LoadModel(name);
#ifdef DEBUG_MAP_LOAD
    cl_model_load_debug.model_ms += MAP_LOAD_NOW() - phase_start;
    if (cl.models[model]) cl_model_load_debug.model_loads++;
#endif
    if (!cl.models[model]) fprintf(stderr, "CL_RegisterModelConfigString: failed to load %s\n", name);
    if (portrait[0]) {
#ifdef DEBUG_MAP_LOAD
        cl_model_load_debug.portrait_probes++;
        phase_start = MAP_LOAD_NOW();
#endif
        bool const portrait_exists = CL_ScopedFileExists(portrait);
#ifdef DEBUG_MAP_LOAD
        cl_model_load_debug.portrait_probe_ms += MAP_LOAD_NOW() - phase_start;
#endif
        if (portrait_exists) {
#ifdef DEBUG_MAP_LOAD
            phase_start = MAP_LOAD_NOW();
#endif
            cl.portraits[model] = re.LoadModel(portrait);
            /* Drop an empty/corrupt placeholder so an embedded camera on cl.models[model] stays usable. */
            if (cl.portraits[model] && re.GetModelInfo) {
                modelInfo_t info;
                if (!re.GetModelInfo(cl.portraits[model], &info))
                    SAFE_DELETE(cl.portraits[model], re.ReleaseModel);
            }
#ifdef DEBUG_MAP_LOAD
            cl_model_load_debug.portrait_load_ms += MAP_LOAD_NOW() - phase_start;
            if (cl.portraits[model]) cl_model_load_debug.portrait_loads++;
#endif
        }
    }
}

/* Register one image configstring during refresh preparation or a late update. */
static void CL_RegisterImageConfigString(uint32_t index, bool replace, cstring_t olds) {
    uint32_t image = index - CS_IMAGES;
    cstring_t name = cl.configstrings[index];
    if (!replace && cl.pics[image]) return;
    if (replace && CL_SameResource(cl.pics[image], olds, name)) return;
    if (cl.pics[image]) {
        re.ReleaseTexture((texture_t *)cl.pics[image]);
        cl.pics[image] = NULL;
    }
    if (*name) cl.pics[image] = re.LoadTexture(name);
}

/* Register one font configstring after parsing its optional path,size encoding. */
static void CL_RegisterFontConfigString(uint32_t index, bool replace, cstring_t olds) {
    uint32_t font = index - CS_FONTS;
    cstring_t spec = cl.configstrings[index];
    if (cl.fonts[font]) return;
    if (replace && CL_SameResource(cl.fonts[font], olds, spec)) return;
    if (*spec) {
        cstring_t split = strstr(spec, ",");
        if (split) {
            PATHSTR name = { 0 };
            memcpy(name, spec, split - spec);
            cl.fonts[font] = re.LoadFont(name, atoi(split + 1));
        } else cl.fonts[font] = re.LoadFont(spec, 16);
    }
}

/* The server chooses point-order art; an empty slot explicitly disables that presentation. */
static void CL_RegisterOrderMarker(void) {
    cstring_t name = cl.configstrings[CS_ORDER_MARKER];
    SAFE_DELETE(cl.moveConfirmation, re.ReleaseModel);
    if (!*name) return;
    cl.moveConfirmation = re.LoadModel(name);
    if (!cl.moveConfirmation) fprintf(stderr, "CL_RegisterOrderMarker: failed to load %s\n", name);
}

static void CL_RegisterMinimapIndicator(void) {
    cstring_t name = cl.configstrings[CS_MINIMAP];
    SAFE_DELETE(cl.minimap_model, re.ReleaseModel);
    if (!name[0]) return;
    cl.minimap_model = re.LoadModel(name);
    if (!cl.minimap_model) fprintf(stderr, "CL_RegisterMinimapIndicator: failed to load %s\n", name);
}

void CL_RegisterConfigString(uint32_t index) {
    if (index == CS_ORDER_MARKER && !cl.moveConfirmation) CL_RegisterOrderMarker();
    if (index == CS_MINIMAP) CL_RegisterMinimapIndicator();
    if (index > CS_MODELS && index < CS_MODELS + MAX_MODELS) CL_RegisterModelConfigString(index, false, NULL);
    else if (index > CS_IMAGES && index < CS_IMAGES + MAX_IMAGES) CL_RegisterImageConfigString(index, false, NULL);
    else if (index > CS_FONTS && index < CS_FONTS + MAX_FONTSTYLES) CL_RegisterFontConfigString(index, false, NULL);
    if (cl.entities_generation && ++cl.entities_generation == 0) cl.entities_generation = 1;
}

void CL_UpdateConfigString(uint32_t index, cstring_t olds) {
    if (index == CS_ORDER_MARKER && strcmp(olds, cl.configstrings[index])) CL_RegisterOrderMarker();
    if (index == CS_MINIMAP && strcmp(olds, cl.configstrings[index])) CL_RegisterMinimapIndicator();
    if (index > CS_MODELS && index < CS_MODELS + MAX_MODELS) CL_RegisterModelConfigString(index, true, olds);
    else if (index > CS_IMAGES && index < CS_IMAGES + MAX_IMAGES) CL_RegisterImageConfigString(index, true, olds);
    else if (index > CS_SOUNDS && index < CS_SOUNDS + MAX_SOUNDS && *cl.configstrings[index]) S_RegisterSound(cl.configstrings[index]);
    else if (index > CS_FONTS && index < CS_FONTS + MAX_FONTSTYLES) CL_RegisterFontConfigString(index, true, olds);
    if (cl.entities_generation && ++cl.entities_generation == 0) cl.entities_generation = 1;
}

/* svc_loading_screen commits the screen after its dependencies; present before the bulk table/world arrives. */
void CL_PrepLoading(void) {
    if (cl.refresh_prepped) return;
    if (!cl.layout[LAYER_LOADING] || !*cl.configstrings[CS_WORLD]) {
        Com_Error(ERR_DROP, "Incomplete loading presentation");
    }
    double const load_start = MAP_LOAD_NOW();
    double stage_start = load_start;
#ifdef DEBUG_MAP_LOAD
    CL_ResetModelLoadDebug();
#endif
    uint32_t registered_models = 0, registered_images = 0, registered_fonts = 0;
    if (cl.playerstate.client_ui_state != CLIENT_UI_LOADING)
        CL_BeginLoadingMap(cl.configstrings[CS_WORLD]);
    re.SetAssetScope(cl.configstrings[CS_ASSET_SCOPE]);
    for (uint32_t i = 1; i < MAX_MODELS; i++) {
        if (!*cl.configstrings[CS_MODELS + i]) continue;
        registered_models++;
        CL_RegisterConfigString(CS_MODELS + i);
    }
    MAP_LOAD_LOG("map=%s phase=client-preload-models count=%u ms=%.3f\n",
                     cl.configstrings[CS_WORLD], registered_models, MAP_LOAD_NOW() - stage_start);
#ifdef DEBUG_MAP_LOAD
    CL_ReportModelLoadDebug("client-preload-model-detail", cl.configstrings[CS_WORLD]);
#endif
    stage_start = MAP_LOAD_NOW();
    for (uint32_t i = 1; i < MAX_IMAGES; i++) {
        if (!*cl.configstrings[CS_IMAGES + i]) continue;
        registered_images++;
        CL_RegisterConfigString(CS_IMAGES + i);
    }
    MAP_LOAD_LOG("map=%s phase=client-preload-images count=%u ms=%.3f\n",
                     cl.configstrings[CS_WORLD], registered_images, MAP_LOAD_NOW() - stage_start);
    stage_start = MAP_LOAD_NOW();
    for (uint32_t i = 1; i < MAX_FONTSTYLES; i++) {
        if (!*cl.configstrings[CS_FONTS + i]) continue;
        registered_fonts++;
        CL_RegisterConfigString(CS_FONTS + i);
    }
    MAP_LOAD_LOG("map=%s phase=client-preload-fonts count=%u ms=%.3f\n",
                     cl.configstrings[CS_WORLD], registered_fonts, MAP_LOAD_NOW() - stage_start);
    SCR_UpdateLoadingPlaque();
    MAP_LOAD_LOG("map=%s phase=client-preload-total ms=%.3f\n",
                     cl.configstrings[CS_WORLD], MAP_LOAD_NOW() - load_start);
#ifndef DEBUG_MAP_LOAD
    (void)stage_start;
#endif
}
