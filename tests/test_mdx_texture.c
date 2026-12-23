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

/* The spear tips of an Obsidian Statue's pieces stay white in 1.29.2, whoever owned the statue. A colour index a script
 * made up still draws as the first player's. */
TEST(mdx_texture, a_model_without_an_owner_draws_its_team_colour_white) {
    mdxTexture_t texture = {0};
    mdxModel_t model = { .textures = &texture, .num_textures = 1 };
    texture_t white = {0}, first = {0}, glow = {0};
    texture_t *before = tr.texture[TEX_WHITE];
    tr.texture[TEX_WHITE] = &white;
    tr.texture[TEX_TEAM_COLOR] = &first;
    tr.texture[TEX_TEAM_GLOW] = &glow;
    T_ASSERT(MDLX_GetTexture(&model, TEAM_INDEX(TEAM_NONE), 0, TEXREPL_TEAMCOLOR, NULL, 0) == &white);
    T_ASSERT(MDLX_GetTexture(&model, TEAM_INDEX(TEAM_NONE), 0, TEXREPL_TEAMGLOW, NULL, 0) == &white);
    T_ASSERT(MDLX_GetTexture(&model, TEAM_INDEX(MAX_TEAMS + 2), 0, TEXREPL_TEAMCOLOR, NULL, 0) == &first);
    tr.texture[TEX_WHITE] = before;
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

/* The files of mdx_names_read, and the one the loader took last. */
static cstring_t const mdx_names_held[] = {
    "Dir.v2\\Crumble.mdx", "Dir.v2\\Crumble2.mdx", "Dir.v2\\Archer.mdx", "Dir.v2\\Text.mdl", "Dir.v2\\Text.mdx", "Dir.v2\\Bad.mdl",
};
static cstring_t mdx_names_taken;

static int mdx_names_read(cstring_t name, void **buf) {
    FOR_LOOP(i, sizeof(mdx_names_held) / sizeof(*mdx_names_held)) {
        if (strcasecmp(name, mdx_names_held[i])) continue;
        mdx_names_taken = mdx_names_held[i];
        if (!strstr(name, ".mdl")) return mdx_async_fs_read(name, buf);
        *buf = strdup("Version {"); /* the text of an .mdl */
        return 9;
    }
    return -1;
}

/* #3333: the .mdl of a table names the .mdx of that name. Its last digit was taken off first, so SpawnData's
 * ObsidianStatueCrumble2.mdl gave ObsidianStatueCrumble.mdx, whose pieces lie three times as long. */
TEST(mdx_texture, a_models_name_keeps_its_digit_where_that_file_is_there) {
    static struct { cstring_t name, file; } const rows[] = {
        { "Dir.v2\\Crumble2.mdl", "Dir.v2\\Crumble2.mdx" },
        { "Dir.v2\\Crumble2.MDX", "Dir.v2\\Crumble2.mdx" },
        { "Dir.v2\\Crumble2", "Dir.v2\\Crumble2.mdx" },
        { "Dir.v2\\Crumble.mdl", "Dir.v2\\Crumble.mdx" },
        { "Dir.v2\\Crumble3.mdl", "Dir.v2\\Crumble.mdx" }, /* a variation without a file */
        { "Dir.v2\\Archer1.mdx", "Dir.v2\\Archer.mdx" },
        { "Dir.v2\\Text.mdl", "Dir.v2\\Text.mdx" },
        { "Dir.v2\\Archer22.mdl", NULL },
        { "Dir.v2\\Bad.mdl", NULL },
    };
    refImport_t saved = ri;
    assetScopeSnapshot_t scope = { 0 };
    ri.MemAlloc = mdx_async_alloc; ri.MemFree = mdx_async_free;
    ri.FS_ReadFile = mdx_names_read; ri.FS_FreeFile = mdx_async_fs_free;
    FOR_LOOP(i, sizeof(rows) / sizeof(*rows)) {
        mdx_names_taken = "none";
        decodedModel_t *model = R_DecodeModel(rows[i].name, &scope, true);
        T_EQ(model != NULL, rows[i].file != NULL);
        if (model) T_STREQ(mdx_names_taken, rows[i].file);
        R_FreeDecodedModel(model);
    }
    ri = saved;
}
