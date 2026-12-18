/*
 * test_renderer_async.c — Headless unit tests for renderer/r_async.c worker pool (#2308).
 *
 * Linked into test_renderer_model alongside renderer/r_model.c and renderer/r_async.c.
 * Exercises real SDL worker threads, off-thread BLP1/model decode, main-thread GL upload,
 * cache reuse, optional vs required missing assets, flush, mid-flight cancellation, and
 * r_async_load=0 synchronous fallback.
 */
#include "test.h"
#include "renderer/r_local.h"
#include "renderer/r_async.h"
#include "renderer/r_blp.h"
#include <stdlib.h>
#include <string.h>

struct decodedModel_s {
    PATHSTR resolved;
    SDL_threadID decode_tid;
    bool valid;
};

static struct {
    SDL_mutex *mu;
    SDL_cond *cv;
    bool block_worker;
    bool worker_entered;
    bool fail_model_decode;
    bool return_blp;
    SDL_threadID last_read_tid;
    SDL_threadID last_decode_tid;
    uint32_t read_calls;
    cstring_t cvar_async_val;
} tra;

static handle_t tra_alloc(long size) { return calloc(1, (size_t)size); }
static void tra_free(handle_t p) { free(p); }

static cstring_t tra_cvar(cstring_t name, cstring_t fallback) {
    if (name && !strcmp(name, "r_async_load") && tra.cvar_async_val) return tra.cvar_async_val;
    return fallback;
}

/* Build a minimal valid paletted BLP1 (2x2, 1 mip, no alpha) without external retail files. */
static uint8_t *tra_make_blp1(uint32_t *out_size) {
    uint32_t const header_size = 156; /* tBLP1Header */
    uint32_t const pal_size = 256 * 4;
    uint32_t const mip_off = header_size + pal_size;
    uint32_t const mip_len = 4; /* 2x2 palette indices */
    uint32_t const total = mip_off + mip_len;
    uint8_t *buf = calloc(1, total);
    uint32_t *u = (uint32_t *)buf;
    u[0] = ID_BLP1;
    u[1] = 1; /* paletted */
    u[2] = 0; /* no alpha */
    u[3] = 2; /* width */
    u[4] = 2; /* height */
    u[5] = 5;
    u[6] = 0;
    u[7] = mip_off; /* offsets[0] */
    u[23] = mip_len; /* lengths[0] */
    buf[header_size + 0] = 0x10; /* B */
    buf[header_size + 1] = 0x80; /* G */
    buf[header_size + 2] = 0xF0; /* R */
    buf[header_size + 3] = 0xFF; /* A */
    *out_size = total;
    return buf;
}

static int tra_fs_read(cstring_t name, void **buf) {
    SDL_threadID const tid = SDL_ThreadID();
    if (tra.mu) {
        SDL_LockMutex(tra.mu);
        tra.last_read_tid = tid;
        tra.read_calls++;
        tra.worker_entered = true;
        SDL_CondBroadcast(tra.cv);
        while (tra.block_worker) SDL_CondWait(tra.cv, tra.mu);
        SDL_UnlockMutex(tra.mu);
    }
    if (!tra.return_blp || !name || strstr(name, "Missing")) return -1;
    uint32_t sz = 0;
    *buf = tra_make_blp1(&sz);
    return (int)sz;
}

static void tra_fs_free(void *buf) { free(buf); }

decodedModel_t *R_DecodeModel(cstring_t modelFilename, assetScopeSnapshot_t const *scope, bool optional) {
    (void)scope; (void)optional;
    SDL_threadID const tid = SDL_ThreadID();
    if (tra.mu) {
        SDL_LockMutex(tra.mu);
        tra.last_decode_tid = tid;
        tra.worker_entered = true;
        SDL_CondBroadcast(tra.cv);
        while (tra.block_worker) SDL_CondWait(tra.cv, tra.mu);
        SDL_UnlockMutex(tra.mu);
    }
    if (!modelFilename || strstr(modelFilename, "Missing") || tra.fail_model_decode) return NULL;
    decodedModel_t *d = calloc(1, sizeof(*d));
    snprintf(d->resolved, sizeof(d->resolved), "%s", modelFilename);
    d->decode_tid = tid;
    d->valid = true;
    return d;
}

model_t *R_FinalizeDecodedModel(decodedModel_t *decoded, string_t resolvedPath, uint32_t resolvedPathSize) {
    if (!decoded) return NULL;
    if (resolvedPath && resolvedPathSize) snprintf(resolvedPath, resolvedPathSize, "%s", decoded->resolved);
    model_t *m = decoded->valid ? ri.MemAlloc(sizeof(model_t)) : NULL;
    free(decoded);
    return m;
}

void R_FreeDecodedModel(decodedModel_t *decoded) { free(decoded); }

typedef struct {
    bool done;
    texture_t *tex;
    model_t *model;
    SDL_threadID cb_tid;
    uint32_t calls;
} traCallback_t;

static void tra_on_tex(texture_t *t, void *ud) {
    traCallback_t *c = ud;
    c->done = true, c->tex = t, c->cb_tid = SDL_ThreadID(), c->calls++;
}

static void tra_on_model(model_t *m, void *ud) {
    traCallback_t *c = ud;
    c->done = true, c->model = m, c->cb_tid = SDL_ThreadID(), c->calls++;
}

static void tra_setup(refImport_t *saved_ri, texture_t *placeholder) {
    *saved_ri = ri;
    memset(&tra, 0, sizeof(tra));
    tra.mu = SDL_CreateMutex();
    tra.cv = SDL_CreateCond();
    tra.cvar_async_val = "1";
    tra.return_blp = true;
    ri.MemAlloc = tra_alloc;
    ri.MemFree = tra_free;
    ri.FS_ReadFile = tra_fs_read;
    ri.FS_FreeFile = tra_fs_free;
    ri.CvarString = tra_cvar;
    if (!tr.texture[TEX_PLACEHOLDER]) tr.texture[TEX_PLACEHOLDER] = placeholder;
    R_ShutdownModels();
    R_ShutdownTextureCache();
}

static void tra_teardown(refImport_t const *saved_ri, texture_t *placeholder) {
    R_ShutdownModels();
    R_ShutdownTextureCache();
    if (tr.texture[TEX_PLACEHOLDER] == placeholder) tr.texture[TEX_PLACEHOLDER] = NULL;
    SDL_DestroyCond(tra.cv);
    SDL_DestroyMutex(tra.mu);
    memset(&tra, 0, sizeof(tra));
    ri = *saved_ri;
}

TEST(renderer_async, texture_decodes_off_main_thread_and_uploads_on_poll) {
    refImport_t saved_ri;
    texture_t placeholder = { .texid = 999 };
    traCallback_t cb = { 0 };
    SDL_threadID const main_tid = SDL_ThreadID();

    tra_setup(&saved_ri, &placeholder);
    T_ASSERT(R_QueueTextureLoad("Units\\Async\\Knight.blp", tra_on_tex, &cb));
    for (int i = 0; i < 2000 && !cb.done; i++) {
        if (!R_PollAsyncLoads(10.0)) SDL_Delay(1);
    }
    T_ASSERT(cb.done);
    T_ASSERT(cb.tex != NULL && cb.tex != &placeholder);
    T_EQ(cb.tex->width, 2u);
    T_EQ(cb.tex->height, 2u);
    T_ASSERT(tra.last_read_tid != main_tid);
    T_ASSERT(cb.cb_tid == main_tid);
    T_ASSERT(R_FindCachedTexture("Units\\Async\\Knight.blp") == cb.tex);
    T_ASSERT(R_TextureIsCached("Units\\Async\\Knight.blp"));
    tra_teardown(&saved_ri, &placeholder);
}

TEST(renderer_async, model_decodes_off_main_thread_and_populates_cache) {
    refImport_t saved_ri;
    texture_t placeholder = { .texid = 999 };
    traCallback_t cb = { 0 };
    SDL_threadID const main_tid = SDL_ThreadID();

    tra_setup(&saved_ri, &placeholder);
    T_NULL(R_FindCachedModel("Units\\Async\\Paladin.mdx"));
    T_ASSERT(R_QueueModelLoad("Units\\Async\\Paladin.mdx", false, tra_on_model, &cb));
    R_FlushAsyncLoads();
    T_ASSERT(cb.done);
    T_NOT_NULL(cb.model);
    T_ASSERT(tra.last_decode_tid != main_tid);
    T_ASSERT(cb.cb_tid == main_tid);
    model_t *cached = R_FindCachedModel("Units\\Async\\Paladin.mdx");
    T_ASSERT(cached == cb.model);
    R_ReleaseRegisteredModel(cached);
    R_ReleaseRegisteredModel(cb.model);
    tra_teardown(&saved_ri, &placeholder);
}

TEST(renderer_async, optional_missing_model_returns_null_while_required_caches_empty) {
    refImport_t saved_ri;
    texture_t placeholder = { .texid = 999 };
    traCallback_t opt_cb = { 0 }, req_cb = { 0 };

    tra_setup(&saved_ri, &placeholder);
    T_ASSERT(R_QueueModelLoad("Units\\Async\\Missing_Portrait.mdx", true, tra_on_model, &opt_cb));
    T_ASSERT(R_QueueModelLoad("Units\\Async\\MissingUnit.mdx", false, tra_on_model, &req_cb));
    R_FlushAsyncLoads();
    T_ASSERT(opt_cb.done);
    T_NULL(opt_cb.model);
    T_NULL(R_FindCachedModel("Units\\Async\\Missing_Portrait.mdx"));
    T_ASSERT(req_cb.done);
    T_NOT_NULL(req_cb.model);
    model_t *cached = R_FindCachedModel("Units\\Async\\MissingUnit.mdx");
    T_ASSERT(cached == req_cb.model);
    R_ReleaseRegisteredModel(cached);
    R_ReleaseRegisteredModel(req_cb.model);
    tra_teardown(&saved_ri, &placeholder);
}

TEST(renderer_async, cancel_drops_pending_and_inflight_without_stale_callbacks) {
    refImport_t saved_ri;
    texture_t placeholder = { .texid = 999 };
    traCallback_t cb1 = { 0 }, cb2 = { 0 };

    tra_setup(&saved_ri, &placeholder);
    SDL_LockMutex(tra.mu);
    tra.block_worker = true;
    SDL_UnlockMutex(tra.mu);

    T_ASSERT(R_QueueModelLoad("Units\\Async\\Blocked.mdx", false, tra_on_model, &cb1));
    T_ASSERT(R_QueueModelLoad("Units\\Async\\Queued.mdx", false, tra_on_model, &cb2));

    /* Wait until a worker has actually entered R_DecodeModel, then release and cancel. */
    SDL_LockMutex(tra.mu);
    while (!tra.worker_entered) SDL_CondWait(tra.cv, tra.mu);
    tra.block_worker = false;
    SDL_CondBroadcast(tra.cv);
    SDL_UnlockMutex(tra.mu);

    R_CancelAsyncLoads();
    R_PollAsyncLoads(0.0);
    T_EQ(cb1.calls, 0u);
    T_EQ(cb2.calls, 0u);
    tra_teardown(&saved_ri, &placeholder);
}

TEST(renderer_async, cvar_zero_disables_async_queue_for_sync_fallback) {
    refImport_t saved_ri;
    texture_t placeholder = { .texid = 999 };
    traCallback_t cb = { 0 };

    tra_setup(&saved_ri, &placeholder);
    tra.cvar_async_val = "0";
    T_ASSERT(!R_QueueModelLoad("Units\\Async\\Sync.mdx", false, tra_on_model, &cb));
    T_ASSERT(!R_QueueTextureLoad("Units\\Async\\Sync.blp", tra_on_tex, &cb));
    T_EQ(cb.calls, 0u);
    tra_teardown(&saved_ri, &placeholder);
}
