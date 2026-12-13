/* refExport_t.ForgetFile's caches (renderer/r_model.c R_ForgetModel, renderer/r_texture.c R_ForgetTexture,
 * docs/editor/imported-assets.md): a name forgotten loads again, while the model or texture handed out before stays
 * valid for its holder; a forgotten texture alias leaves the cache, an owned texture stays under no name. Linked into
 * test_renderer_model, whose R_LoadModel stand-in allocates a fresh model per load. */
#include "test.h"
#include "renderer/r_local.h"
#include <stdlib.h>

#define TRF_MODEL "war3mapImported\\Murloc.mdx" /* an import's path, as the editor's overlay answers it */
#define TRF_TEXTURE "war3mapImported\\Murloc.blp"

static handle_t trf_alloc(long size) { return calloc(1, (size_t)size); }
static void trf_free(handle_t p) { free(p); }

TEST(renderer_forget, a_forgotten_model_loads_again_and_the_old_stays_valid) {
    R_ShutdownModels();
    ri.MemAlloc = trf_alloc, ri.MemFree = trf_free;
    model_t *old = R_LoadRegisteredModel(TRF_MODEL);
    T_ASSERT(R_LoadRegisteredModel(TRF_MODEL) == old); /* cached: the same model */
    R_ForgetModel(TRF_MODEL);
    model_t *now = R_LoadRegisteredModel(TRF_MODEL);
    T_ASSERT(now && now != old); /* read again */
    T_ASSERT(R_LoadRegisteredModel(TRF_MODEL) == now);
    old->modeltype = 7; /* still the holder's memory: nothing freed it (the sanitizer build would say so) */
    R_ReleaseRegisteredModel(old), R_ReleaseRegisteredModel(old);
    R_ReleaseRegisteredModel(now), R_ReleaseRegisteredModel(now);
    R_ShutdownModels();
}

TEST(renderer_forget, a_forgotten_texture_name_finds_nothing) {
    R_ShutdownTextureCache();
    ri.MemAlloc = trf_alloc, ri.MemFree = trf_free;
    texture_t *tex = trf_alloc(sizeof(*tex));
    R_CacheLoadedTexture(TRF_TEXTURE, tex);
    R_CacheLoadedTexture("Maps\\Test.w3x\\" TRF_TEXTURE, tex); /* the scoped name, an alias of the same texture */
    T_ASSERT(R_FindLoadedTexture(TRF_TEXTURE) == tex);
    R_ForgetTexture("Maps\\Test.w3x\\" TRF_TEXTURE);
    R_ForgetTexture(TRF_TEXTURE);
    T_NULL(R_FindLoadedTexture(TRF_TEXTURE));
    T_NULL(R_FindLoadedTexture("Maps\\Test.w3x\\" TRF_TEXTURE));
    texture_t *fresh = trf_alloc(sizeof(*fresh));
    R_CacheLoadedTexture(TRF_TEXTURE, fresh); /* the next load caches what it read */
    T_ASSERT(R_FindLoadedTexture(TRF_TEXTURE) == fresh);
    R_ShutdownTextureCache(); /* frees both: the unnamed owner too */
}
