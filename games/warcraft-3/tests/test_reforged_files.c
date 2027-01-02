/* test_reforged_files.c - the readers behind fs_reforged that need no Reforged install: the names of its
 * pictures, models that draw nothing and a file held in memory (docs/games/warcraft-3/reforged-art.md). */
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "test.h"
#include "common/mpq.h"
#include "common/reforged_files.h"
#include "common/reforged_tables.h"

/* The reader of an INI file takes a section's last word on a key, so the variant must come after the plain one. */
TEST(reforged_files, a_text_keeps_the_hd_variant_and_drops_the_others) {
    string_t const text = Reforged_PlainText("\xEF\xBB\xBF[hfoo]\r\nmodelScale:hd=1.1\r\nmodelScale=1\r\nfile:sd=old\r\n"
                                             "file=new\r\n// note=1\r\n[hpea]\r\nfile=peon\r\n");
    T_STREQ(text, "[hfoo]\nmodelScale=1\nfile=new\nmodelScale=1.1\n[hpea]\nfile=peon\n");
    free(text);
}

TEST(reforged_files, a_table_gets_its_looks_back_as_columns) {
    string_t const table = Reforged_JoinTable(
        "ID;PWXL;N;E\nC;X1;Y1;K\"unitID\"\nC;X2;K\"sort\"\nC;X1;Y2;K\"hfoo\"\nC;X2;K3\nC;X1;Y3;K\"hpea\"\nE\n",
        "[hpea]\nfile=units\\peasant\nsort:hd=9\n[zzzz]\nfile=nobody\n[hfoo]\nvertR=10,20\n[");
    T_NOT_NULL(strstr(table, "C;X3;Y1;K\"file\"\n"));
    T_NOT_NULL(strstr(table, "C;X3;Y3;K\"units\\peasant\"\n"));
    T_NOT_NULL(strstr(table, "C;X2;Y3;K\"9\"\n"));
    T_NOT_NULL(strstr(table, "K\"vertR01\"\n"));
    T_NOT_NULL(strstr(table, "C;X5;Y2;K\"20\"\n"));
    T_NULL(strstr(table, "nobody"));
    free(table);
}

/* Maiev had no reply: a reply's row names its files without their folders, which the tables of spoken lines have. */
TEST(reforged_files, a_units_replies_get_their_paths) {
    cstring_t const lists[] = {
        "ID;P\nC;X1;Y1;K\"DialogueLabel\"\nC;X2;K\"Filepath\"\nC;X1;Y2;K\"OtherYes1\"\nC;X2;K\"Units/Other/OtherYes1.flac\"\nE\n",
        "ID;P\r\nC;X1;Y1;K\"DialogueLabel\"\r\nC;X2;K\"Filepath\"\r\nC;X1;Y2;K\"_\"\r\nC;Y3;K\"MaievYes2\"\r\nC;X2;K\"Units/Maiev/MaievYes2.flac\"\r\n"
        "C;X1;Y4;K\"maievyes1\"\r\nC;X2;K\"Units/Maiev/MaievYes1.flac\"\r\nE\r\n",
    };
    string_t out = Reforged_JoinPaths("ID;P\nC;X1;Y1;K\"SoundName\"\nC;X3;K\"FileNames\"\nC;X1;Y2;K\"MaievYes1\"\n"
        "C;X3;K\"MaievYes1,MaievYes2,MaievYes\"\nC;X1;Y3;K\"Ship\"\nC;X3;K\"Units\\Ship\\What1.flac\"\nC;X4;K127\nE\n", lists, 2);
    T_STREQ(out, "ID;P\nC;X1;Y1;K\"SoundName\"\nC;X3;K\"FileNames\"\nC;X1;Y2;K\"MaievYes1\"\n"
        "C;X3;K\"Units\\Maiev\\MaievYes1.flac,Units\\Maiev\\MaievYes2.flac,MaievYes\"\nC;X1;Y3;K\"Ship\"\n"
        "C;X3;K\"Units\\Ship\\What1.flac\"\nC;X4;K127\nE\n");
    free(out);
}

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

/* Off names no Reforged file by itself. One asked for by its prefix has none to give without an install. */
TEST(reforged_files, off_leaves_every_file_classic) {
    PATHSTR dir;
    snprintf(dir, sizeof(dir), "%s", Cvar_String("fs_reforged_dir", ""));
    Cvar_Set("fs_reforged_dir", "build/tests/no-install");
    T_ASSERT(!Reforged_Active());
    T_NULL(Reforged_OpenFile("Units\\Human\\Footman\\Footman.mdx"));
    T_NULL(Reforged_OpenFile("_hd\\Units\\Human\\Footman\\Footman.mdx"));
    T_NULL(Reforged_OpenFile("_hd\\Textures\\Footman.tif"));
    Cvar_Set("fs_reforged_dir", dir);
}

cstring_t test_casc_install(void); /* test_casc.c */

/* Without an install the game goes on with classic art, and the server lays out the classic HUD. With one, each group
 * follows a setting of its own, and a mission of Reforged's leads to the next even with the setting off. One test, for
 * an install that opened stays open. */
TEST(reforged_files, the_settings_say_what_is_drawn) {
    PATHSTR dir;
    snprintf(dir, sizeof(dir), "%s", Cvar_String("fs_reforged_dir", ""));
    Cvar_Set("fs_reforged_dir", "build/tests/no-install"), Cvar_Set("fs_reforged", "1");
    Cvar_Set("cl_reforged_hud", "1"), Cvar_Set("r_reforged_groups", "127");
    Reforged_Apply("");
    T_ASSERT(!Reforged_Active());
    T_STREQ(Cvar_String("cl_reforged_hud", ""), "0");
    T_STREQ(Cvar_String("r_reforged_groups", ""), "0");
    Cvar_Set("fs_reforged", "0");
    Reforged_Apply("");
    Cvar_Set("fs_reforged_dir", test_casc_install()), Cvar_Set("fs_reforged", "1");
    Reforged_Apply("");
    T_ASSERT(Reforged_Active());
    T_EQ(Cvar_Integer("r_reforged_groups", 0), 127);
    T_STREQ(Cvar_String("cl_reforged_hud", ""), "1");
    Cvar_Set("r_reforged_icons", "0"), Cvar_Set("fs_reforged", "0");
    Reforged_Apply("Campaign\\Reforged\\ROC\\Human02.w3x");
    T_EQ(Cvar_Integer("r_reforged_groups", 0), 127 & ~(1 << REFORGED_ICONS));
    T_STREQ(Cvar_String("cl_reforged_hud", ""), "0");
    Reforged_Apply("Maps\\Campaign\\Human02.w3m");
    handle_t file = Reforged_OpenFile("_hd\\Units\\Short.txt"); /* the options page shows Reforged's with the setting off */
    T_ASSERT(!Reforged_Active() && file);
    if (file) SFileCloseFile(file);
    Cvar_Set("r_reforged_icons", "1"), Cvar_Set("fs_reforged_dir", dir);
    Reforged_Apply("Maps\\Campaign\\Human02.w3m");
    T_ASSERT(!Reforged_Active());
    T_STREQ(Cvar_String("r_reforged_groups", ""), "0");
}

/* Only a map of Reforged's campaign may get its tables, and not while the setting is off. */
TEST(reforged_files, a_classic_map_reads_classic_tables) {
    Reforged_SetMap("Maps\\Campaign\\Human02.w3m");
    T_NULL(Reforged_OpenData("Units\\UnitBalance.slk"));
    T_NULL(Reforged_OpenMissing("Units\\Human\\New.mdx"));
    T_NULL(Reforged_OpenMissing("war3mapImported/Camp.flac"));
    Reforged_SetMap("Campaign\\Reforged\\ROC\\Human02.w3x");
    T_NULL(Reforged_OpenData("Units\\UnitBalance.slk"));
    T_NULL(Reforged_OpenData("Campaign\\Reforged\\ROC\\Human02.w3x"));
    Reforged_SetMap("");
}

TEST(reforged_files, off_leaves_every_movie_classic) {
    T_ASSERT(!Reforged_ExtractMovie("Movies\\HumanOp.mpq", "build/tests/movie.tmp", "build/tests/sound.tmp"));
    T_NULL(fopen("build/tests/movie.tmp", "rb"));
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
