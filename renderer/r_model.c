#include "r_local.h"
#include "r_async.h"
#include "r_game.h"
#include <strings.h>

#define MAX_MOD_KNOWN (MAX_MODELS * 2) // models in memory; every one a map can name and its portrait

typedef struct {
    PATHSTR name;
    model_t *model;
    uint32_t references;
    uint32_t registration_sequence;
} knownModel_t;

static knownModel_t mod_known[MAX_MOD_KNOWN];
static uint32_t mod_num_known; /* the entries ever taken, which is as far as a search goes; a freed one is taken again */
static uint32_t mod_registration_sequence = 1;
static PATHSTR r_map_asset_scope;

/* Build map-scoped path candidate against an explicit scope string (safe on worker threads). */
static bool R_MapAssetCandidateForScope(cstring_t asset, cstring_t scope, string_t candidate, uint32_t candidate_size) {
    size_t scope_len;
    int written;

    if (!asset || !*asset || !candidate || candidate_size == 0 || !scope || !*scope) return false;
    scope_len = strlen(scope);
    if (strlen(asset) > scope_len && !strncasecmp(asset, scope, scope_len) &&
        (asset[scope_len] == '\\' || asset[scope_len] == '/')) return false;
    if (asset[0] == '/' || asset[0] == '\\' || (asset[0] && asset[1] == ':')) return false;
    written = snprintf(candidate, candidate_size, "%s\\%s", scope, asset);
    return written > 0 && (uint32_t)written < candidate_size;
}

/* A game renderer may install an archive/directory scope for map-local assets.
 * Shared model/texture caches use the resolved scoped path as their identity. */
bool R_MapAssetCandidate(cstring_t asset, string_t candidate, uint32_t candidate_size) {
    return R_MapAssetCandidateForScope(asset, r_map_asset_scope, candidate, candidate_size);
}

void R_SnapshotAssetScope(assetScopeSnapshot_t *out) {
    if (!out) return;
    snprintf(out->map_scope, sizeof(out->map_scope), "%s", r_map_asset_scope);
}

/* Shared asset lookup order using a snapshotted scope (safe on worker threads). */
void R_AssetCandidatesFromScope(cstring_t asset, assetScopeSnapshot_t const *scope, assetCandidates_t *out) {
    memset(out, 0, sizeof(*out));
    if (!asset || !*asset) return;
    out->scoped = scope && R_MapAssetCandidateForScope(asset, scope->map_scope, out->path[out->count], sizeof(out->path[0]));
    if (out->scoped) out->count++;
    if (R_GameAssetCandidate(asset, out->path[out->count], sizeof(out->path[0]))) out->count++;
    snprintf(out->path[out->count++], sizeof(out->path[0]), "%s", asset);
}

/* Shared asset lookup order: map import, then the game's archive layer, then base data. Retail WC3 has the
 * same precedence for the map archive, the tileset archive and War3(x).mpq. */
void R_AssetCandidates(cstring_t asset, assetCandidates_t *out) {
    assetScopeSnapshot_t snap;
    R_SnapshotAssetScope(&snap);
    R_AssetCandidatesFromScope(asset, &snap, out);
}

void R_SetMapAssetScope(cstring_t scope) {
    cstring_t next = scope ? scope : "";
    if (!strcmp(r_map_asset_scope, next)) return;
    R_CancelAsyncLoads();
    r_map_asset_scope[0] = '\0';
    if (*next) snprintf(r_map_asset_scope, sizeof(r_map_asset_scope), "%s", next);
}

/* Missing files remain valid cached handles, matching Quake II registration semantics. A NULL reason is a name the
 * game spells "no asset" with (R_GameNamesNoAsset): nothing is missing, so nothing is reported. */
static model_t *R_LoadEmptyModel(cstring_t modelFilename, cstring_t reason) {
    model_t *model;
    if (reason) fprintf(stderr, "R_LoadModel: %s: %s, using empty model\n", reason, modelFilename);
    model = ri.MemAlloc(sizeof(*model));
    memset(model, 0, sizeof(*model));
    return model;
}

static model_t *R_LoadRegisteredModelPath(cstring_t modelFilename, bool cache_missing) {
    knownModel_t *entry = NULL;
    model_t *model;

    FOR_LOOP(i, mod_num_known) {
        if (mod_known[i].model && !strcasecmp(mod_known[i].name, modelFilename)) {
            mod_known[i].references++;
            mod_known[i].registration_sequence = mod_registration_sequence;
            return mod_known[i].model;
        }
        if (!entry && !mod_known[i].model) entry = &mod_known[i];
    }
    if (!entry && mod_num_known < MAX_MOD_KNOWN) entry = &mod_known[mod_num_known++];
    if (!entry) {
        ri.error("R_LoadModel: MAX_MOD_KNOWN (%u) reached", MAX_MOD_KNOWN);
        return cache_missing ? R_LoadEmptyModel(modelFilename, "model registry exhausted") : NULL;
    }
    model = R_LoadModel(modelFilename);
    if (!model && !cache_missing) return NULL;
    if (!model) model = R_LoadEmptyModel(modelFilename, R_GameNamesNoAsset(modelFilename) ? NULL : "not found");
    snprintf(entry->name, sizeof(entry->name), "%s", modelFilename);
    entry->model = model;
    entry->references = 1;
    entry->registration_sequence = mod_registration_sequence;
    return model;
}

/* Quake II keeps one renderer model entry per resolved filename and marks it during registration. */
model_t *R_LoadRegisteredModel(cstring_t modelFilename) {
    assetCandidates_t candidates;
    model_t *model;

    if (!modelFilename || !*modelFilename) return R_LoadEmptyModel("<empty>", "empty filename");
    R_AssetCandidates(modelFilename, &candidates);
    FOR_LOOP(i, candidates.count - 1) {
        model = R_LoadRegisteredModelPath(candidates.path[i], false);
        if (model) return model;
    }
    return R_LoadRegisteredModelPath(modelFilename, true);
}

/* Release drops caller ownership; stale resident images are reclaimed at the next registration boundary. */
void R_ReleaseRegisteredModel(model_t *model) {
    if (!model) return;
    FOR_LOOP(i, mod_num_known)
        if (mod_known[i].model == model) {
            if (mod_known[i].references) mod_known[i].references--;
            return;
        }
    R_ReleaseModel(model);
}

/* A file of that name has new bytes (R_ForgetFile): the entry loses its name, so the next load reads the file again,
 * while whoever holds the model keeps a valid one. Unnamed, it leaves residency as any other once its references are
 * released, at the next registration boundary (R_FreeUnusedModels). */
void R_ForgetModel(cstring_t name) {
    FOR_LOOP(i, mod_num_known) if (mod_known[i].model && !strcasecmp(mod_known[i].name, name)) mod_known[i].name[0] = '\0';
}

/* Every model by its name, for they may come from other files now. */
void R_ForgetModels(void) { FOR_LOOP(i, mod_num_known) mod_known[i].name[0] = '\0'; }

/* End-of-registration cleanup mirrors Mod_FreeUnused: only unreferenced, unmarked models leave residency. */
static void R_FreeUnusedModels(bool shutdown) {
    FOR_LOOP(i, mod_num_known) {
        knownModel_t *entry = &mod_known[i];
        if (!entry->model || (!shutdown && (entry->references ||
            entry->registration_sequence == mod_registration_sequence))) continue;
        R_ReleaseModel(entry->model);
        memset(entry, 0, sizeof(*entry));
    }
}

/* Fast cache-only lookup across scope candidates (no archive I/O or decode); increments reference on hit. */
model_t *R_FindCachedModel(cstring_t modelFilename) {
    assetCandidates_t candidates;
    if (!modelFilename || !*modelFilename) return NULL;
    R_AssetCandidates(modelFilename, &candidates);
    FOR_LOOP(c, candidates.count) {
        FOR_LOOP(i, mod_num_known) {
            if (mod_known[i].model && !strcasecmp(mod_known[i].name, candidates.path[c])) {
                mod_known[i].references++;
                mod_known[i].registration_sequence = mod_registration_sequence;
                return mod_known[i].model;
            }
        }
    }
    return NULL;
}

/* Commit an asynchronously finalized model into mod_known (main thread). If another load registered the same
 * key while in flight, reuse the existing handle and release the duplicate. Optional misses return NULL without
 * caching an empty placeholder or logging a missing-asset error. */
model_t *R_RegisterLoadedModelEntry(cstring_t modelFilename, cstring_t resolvedPath, model_t *model, bool optional) {
    knownModel_t *entry = NULL;
    cstring_t key = resolvedPath && *resolvedPath ? resolvedPath : modelFilename;

    if (!key || !*key) {
        if (model) R_ReleaseModel(model);
        return optional ? NULL : R_LoadEmptyModel("<empty>", "empty filename");
    }
    FOR_LOOP(i, mod_num_known) {
        if (mod_known[i].model && !strcasecmp(mod_known[i].name, key)) {
            if (model) R_ReleaseModel(model);
            mod_known[i].references++;
            mod_known[i].registration_sequence = mod_registration_sequence;
            return mod_known[i].model;
        }
        if (!entry && !mod_known[i].model) entry = &mod_known[i];
    }
    if (!model) {
        if (optional) return NULL;
        model = R_LoadEmptyModel(key, R_GameNamesNoAsset(key) ? NULL : "not found");
    }
    if (!entry && mod_num_known < MAX_MOD_KNOWN) entry = &mod_known[mod_num_known++];
    if (!entry) {
        ri.error("R_LoadModel: MAX_MOD_KNOWN (%u) reached", MAX_MOD_KNOWN);
        return model;
    }
    snprintf(entry->name, sizeof(entry->name), "%s", key);
    entry->model = model;
    entry->references = 1;
    entry->registration_sequence = mod_registration_sequence;
    return model;
}

void R_RegisterMapAssets(cstring_t mapFileName) {
    R_CancelAsyncLoads();
    R_ClearEntityCameraParticleScenes();
    R_ReleaseSamples();
    if (!mapFileName || !*mapFileName) R_SetMapAssetScope(NULL);
    mod_registration_sequence++;
    if (!mod_registration_sequence) mod_registration_sequence = 1;
    if (R_TakeArtSetting()) R_ReloadGameArt(); /* without a map too: a session begins so, and then loads its HUD */
    if (mapFileName && *mapFileName) R_RegisterMap(mapFileName);
    R_FreeUnusedModels(false);
}

void R_ShutdownModels(void) {
    R_ShutdownAsync();
    R_SetMapAssetScope(NULL);
    R_ReleaseSamples();
    R_FreeUnusedModels(true);
}
