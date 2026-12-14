/* UI images sample their mip chain when drawn below their size (renderer/r_texture.c R_SetTextureSampling,
 * docs/renderer-backend.md#ui-image-filtering): a BLP's own mips survive the UI draw, a PNG or TGA gets a chain built,
 * a gap in a chain keeps the levels before it, an atlas keeps level 0, and the texture parameter cache skips repeated
 * calls. Linked into test_renderer_model, whose GL stand-ins record the filter and level range glTexParameteri sets. */
#include "test.h"
#include "renderer/r_local.h"
#include <stdlib.h>

extern GLint test_min_filter, test_max_level;
extern uint32_t test_texparam_calls, test_genmip_calls;

static handle_t tuim_alloc(long size) { return calloc(1, (size_t)size); }
static void tuim_free(handle_t p) { free(p); }

/* A BLP-shaped chain: level 0 then each smaller level, as r_blp1.c uploads them, skipping level `skip`. */
static void tuim_upload(texture_t *tex, uint32_t levels, uint32_t skip) {
    static color32_t pixels[64];
    FOR_LOOP(level, levels)
        if (level != skip)
            R_LoadTextureMipLevel(tex, &(texMip_t){ pixels, 8u >> level, 8u >> level, level, PIXEL_RGBA });
}

TEST(renderer_ui_mipmaps, a_ui_draw_keeps_a_blp_mip_chain) {
    texture_t tex = { .texid = 4101 };
    tuim_upload(&tex, 4, 99);
    T_EQ(tex.levels, 4); T_EQ(test_min_filter, GL_LINEAR_MIPMAP_LINEAR); T_EQ(test_max_level, 3);
    R_SetTextureSampling(&tex, false, false, true);
    T_EQ(test_min_filter, GL_LINEAR_MIPMAP_LINEAR); /* was GL_LINEAR: the UI draw turned the mips off */
    test_texparam_calls = 0;
    R_SetTextureSampling(&tex, false, false, true);
    T_EQ(test_texparam_calls, 0); /* cached */
}

/* An atlas draw keeps level 0; the next model or terrain draw of the same texture samples the mips again. */
TEST(renderer_ui_mipmaps, an_atlas_keeps_level_zero_and_a_model_restores_the_mips) {
    texture_t tex = { .texid = 4102 };
    tuim_upload(&tex, 3, 99);
    R_SetTextureSampling(&tex, false, true, false);
    T_EQ(test_min_filter, GL_LINEAR);
    R_SetTextureWrap(&tex, true, true);
    T_EQ(test_min_filter, GL_LINEAR_MIPMAP_LINEAR);
}

/* A level that follows a missing one would leave GL an incomplete chain, which samples as black. */
TEST(renderer_ui_mipmaps, a_gap_in_the_chain_keeps_the_levels_before_it) {
    texture_t tex = { .texid = 4103 };
    tuim_upload(&tex, 4, 2);
    T_EQ(tex.levels, 2); T_EQ(test_max_level, 1);
    R_SetTextureSampling(&tex, false, false, true);
    T_EQ(test_min_filter, GL_LINEAR_MIPMAP_LINEAR);
    tuim_upload(&tex, 1, 99); /* level 0 alone again: nothing to sample below it */
    R_SetTextureSampling(&tex, false, false, true);
    T_EQ(tex.levels, 1); T_EQ(test_min_filter, GL_LINEAR);
}

/* A 5x2 TGA (uncompressed true colour, bottom-up) like the launcher's PNGs: GL builds its chain down to 1x1. */
TEST(renderer_ui_mipmaps, a_png_or_tga_gets_a_mip_chain) {
    uint8_t tga[18 + 5 * 2 * 4] = { [2] = 2, [12] = 5, [14] = 2, [16] = 32, [17] = 8 };
    ri.MemAlloc = tuim_alloc, ri.MemFree = tuim_free;
    test_genmip_calls = 0;
    texture_t *tex = R_LoadTextureSTB(tga, sizeof(tga));
    T_NOT_NULL(tex);
    T_EQ(tex->width, 5u); T_EQ(test_genmip_calls, 1u);
    T_EQ(tex->levels, 3); T_EQ(test_max_level, 2); /* 5x2, 2x1, 1x1 */
    R_SetTextureSampling(tex, false, false, true);
    T_EQ(test_min_filter, GL_LINEAR_MIPMAP_LINEAR);
    T_NULL(R_LoadTextureSTB(tga, 10)); /* truncated: no texture */
    R_ReleaseTexture(tex);
}
