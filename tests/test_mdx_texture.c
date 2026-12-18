#include "test.h"
#include "games/warcraft-3/renderer/mdx/r_mdx.h"
#include "renderer/r_async.h"
#include <stdlib.h>
#include <string.h>

static handle_t mdx_async_alloc(long size) { return calloc(1, (size_t)size); }
static void mdx_async_free(handle_t p) { free(p); }

static int mdx_async_fs_read(cstring_t name, void **buf) {
    if (!name || strstr(name, "Missing")) return -1;
    /* Minimal valid MDLX v800 binary: "MDLX" + "VERS" (size 4, version 800). */
    static uint8_t const min_mdx[] = {
        'M','D','L','X',
        'V','E','R','S', 4,0,0,0, 0x20,0x03,0x00,0x00,
    };
    void *copy = malloc(sizeof(min_mdx));
    memcpy(copy, min_mdx, sizeof(min_mdx));
    *buf = copy;
    return (int)sizeof(min_mdx);
}
static void mdx_async_fs_free(void *buf) { free(buf); }

TEST(mdx_texture, held_icon_replaces_only_slot_21) {
    mdxTexture_t texture = {0};
    mdxModel_t model = { .textures = &texture, .num_textures = 1 };
    texture_t icon = {0}, team = {0}, glow = {0};
    tr.texture[TEX_TEAM_COLOR] = &team;
    tr.texture[TEX_TEAM_GLOW] = &glow;
    T_ASSERT(MDLX_GetTexture(&model, 0, 0, 21, &icon, 21) == &icon);
    T_NULL(MDLX_GetTexture(&model, 0, 0, 31, &icon, 21));
    T_NULL(MDLX_GetTexture(&model, 0, 0, 0, &icon, 21));
    T_ASSERT(MDLX_GetTexture(&model, 0, 0, 1, &icon, 21) == &team);
    T_ASSERT(MDLX_GetTexture(&model, 0, 0, 2, &icon, 21) == &glow);
    T_ASSERT(MDLX_GetTexture(&model, 0, 0, 31, &icon, 0) == &icon);
    tr.texture[TEX_TEAM_COLOR] = tr.texture[TEX_TEAM_GLOW] = NULL;
}

TEST(mdx_texture, decode_model_parses_mdlx_cpu_only_and_handles_missing) {
    refImport_t saved = ri;
    assetScopeSnapshot_t scope = { 0 };
    ri.MemAlloc = mdx_async_alloc;
    ri.MemFree = mdx_async_free;
    ri.FS_ReadFile = mdx_async_fs_read;
    ri.FS_FreeFile = mdx_async_fs_free;

    decodedModel_t *ok = R_DecodeModel("Units\\Test\\Minimal.mdx", &scope, false);
    T_NOT_NULL(ok);
    R_FreeDecodedModel(ok);

    decodedModel_t *miss = R_DecodeModel("Units\\Test\\Missing.mdx", &scope, true);
    T_NULL(miss);
    ri = saved;
}
