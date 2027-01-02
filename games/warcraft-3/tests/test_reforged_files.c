/* test_reforged_files.c - the readers behind fs_reforged that need no Reforged install: the names of its
 * pictures, models that draw nothing and a file held in memory (docs/games/warcraft-3/reforged-art.md). */
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "test.h"
#include "common/mpq.h"
#include "common/reforged_files.h"

TEST(reforged_files, a_prefixed_name_gives_the_classic_one) {
    PATHSTR name;
    T_ASSERT(Reforged_ClassicName("_hd\\Textures\\Footman.tif", name, sizeof(name)));
    T_STREQ(name, "Textures\\Footman.blp");
    T_ASSERT(!Reforged_ClassicName("Textures\\Footman.blp", name, sizeof(name)));
}

static uint32_t add_chunk(uint8_t *out, uint32_t at, cstring_t tag, void const *data, uint32_t bytes) {
    memcpy(out + at, tag, 4);
    memcpy(out + at + 4, &bytes, sizeof(bytes));
    memcpy(out + at + 8, data, bytes);
    return at + 8 + bytes;
}

/* A Wisp is particles and a ball to click. The ball was drawn, with nothing on it, and the Wisp could not be seen. */
TEST(reforged_files, a_model_with_effects_names_its_one_colour_picture) {
    static uint8_t model[2048] = "MDLX";
    static char pictures[3][268];
    PATHSTR name = "";
    uint32_t const mesh = add_chunk(model, 4, "GEOS", "mesh", 4);
    snprintf(pictures[0] + 4, 260, "Units\\Wisp_Ingame_Diffuse.tif");
    snprintf(pictures[1] + 4, 260, "Textures\\normal.blp");
    uint32_t size = add_chunk(model, mesh, "TEXS", pictures, 2 * 268);
    T_ASSERT(!Reforged_EffectPicture(model, size, name, sizeof(name))); /* no effects: an ordinary model */
    size = add_chunk(model, size, "CORN", "fx", 2);
    T_ASSERT(Reforged_EffectPicture(model, size, name, sizeof(name)));
    T_STREQ(name, "Units\\Wisp_Ingame_Diffuse.tif");
    T_ASSERT(!Reforged_EffectPicture(model, size - 1, name, sizeof(name))); /* cut short */
    snprintf(pictures[2] + 4, 260, "Units\\Hero_Diffuse.tif");
    size = add_chunk(model, add_chunk(model, mesh, "TEXS", pictures, 3 * 268), "CORN", "fx", 2);
    T_ASSERT(!Reforged_EffectPicture(model, size, name, sizeof(name))); /* two: something is drawn */
}

/* A campfire's logs were drawn without the fire. */
TEST(reforged_files, scenery_with_an_effect_stays_classic) {
    uint8_t model[64] = "MDLX";
    uint32_t size = add_chunk(model, 4, "GEOS", "mesh", 4);
    T_ASSERT(!Reforged_LosesEffect("Doodads\\Terrain\\Tree.mdx", model, size));
    size = add_chunk(model, size, "CORN", "fx", 2);
    T_ASSERT(Reforged_LosesEffect("Doodads\\Cityscape\\Brazier.mdx", model, size));
    T_ASSERT(!Reforged_LosesEffect("Units\\Human\\Arthas\\Arthas.mdx", model, size));
    T_ASSERT(!Reforged_LosesEffect("buildings/other/Fountain.mdx", model, size));
}

TEST(reforged_files, a_picture_is_clear_when_no_block_has_alpha) {
    uint8_t dds[128 + 2 * 16] = { 0 };
    memcpy(dds + 84, "DXT5", 4);
    dds[128 + 8] = dds[144 + 8] = 0x33; /* colour alone draws nothing */
    T_ASSERT(Reforged_IsClearPicture(dds, sizeof(dds)));
    dds[144 + 7] = 0x80;
    T_ASSERT(!Reforged_IsClearPicture(dds, sizeof(dds)));
    dds[144 + 7] = 0;
    memcpy(dds + 84, "DXT1", 4);
    T_ASSERT(!Reforged_IsClearPicture(dds, sizeof(dds)));
    T_ASSERT(!Reforged_IsClearPicture(dds, 100));
}

/* Nothing of Reforged is looked up while the setting is off. */
TEST(reforged_files, off_leaves_every_file_classic) {
    T_ASSERT(!Reforged_Active());
    T_NULL(Reforged_OpenFile("_hd\\Units\\Human\\Footman\\Footman.mdx"));
    T_NULL(Reforged_OpenFile("_hd\\Textures\\Footman.tif"));
}

TEST(reforged_files, bytes_in_memory_read_as_a_file) {
    char *bytes = malloc(5), out[8] = { 0 };
    handle_t file = NULL;
    uint32_t got = 0;
    memcpy(bytes, "abcde", 5);
    T_ASSERT(SFileOpenMemory(bytes, 5, &file));
    T_EQ(SFileGetFileSize(file, NULL), 5u);
    T_ASSERT(SFileReadFile(file, out, 5, &got, NULL));
    T_EQ(got, 5u);
    T_STREQ(out, "abcde");
    T_ASSERT(SFileCloseFile(file));
}
