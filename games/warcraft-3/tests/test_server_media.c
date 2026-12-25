/* test_server_media.c - the pools of names in the configstrings (server/sv_media.c): one entry for one file however it
 * is spelled, and the mark on what a game only names while its map loads, whose file no client needs at the start
 * (#2207, docs/architecture/named-media.md). */
#include <stdio.h>
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "common/net.h"
#include "server/server.h"

static cstring_t smd_theme(cstring_t text) { return text; }

static struct game_export smd_game = { .GetThemeValue = smd_theme };
static struct game_export *smd_saved;

static void smd_begin(void) {
    memset(&sv, 0, sizeof(sv));
    memset(&svs, 0, sizeof(svs));
    smd_saved = ge, ge = &smd_game;
    sv.state = ss_loading;
}

static void smd_end(void) {
    memset(&sv, 0, sizeof(sv));
    ge = smd_saved;
}

static int smd_later(gameMediaKind_t kind, cstring_t name) {
    return SV_RegisterMedia(&(gameMediaRequest_t){ .kind = kind, .name = name, .later = true });
}

/* The number configstring i goes out under. */
static uint32_t smd_sent(uint32_t i) {
    uint8_t buf[512];
    sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf) };
    SV_AppendConfigString(&msg, i);
    msg.readcount = 1;
    return (uint16_t)MSG_ReadShort(&msg);
}

/* Scripts and tables name one file in several ways, and a model by the .mdl it was made from. */
TEST(server_media, one_file_has_one_number_however_it_is_spelled) {
    smd_begin();
    int const model = SV_ModelIndex("Units\\Human\\Footman\\Footman.mdl");
    T_EQ(model, 1);
    T_STREQ(sv.configstrings[CS_MODELS + 1], "Units\\Human\\Footman\\Footman.mdx");
    T_EQ(SV_ModelIndex("units\\human\\FOOTMAN\\footman.MDX"), model);
    T_EQ(SV_ModelIndex("Units\\Human\\Footman\\Footman"), model);
    T_EQ(SV_ModelIndex("Units\\Human\\Knight\\Knight"), 2);
    T_EQ(SV_ImageIndex("Units\\Human\\Footman\\Footman.mdl"), 1); /* each pool counts for itself */
    T_EQ(SV_FontIndex("Fonts\\A.ttf", 12), 1);
    T_EQ(SV_FontIndex("Fonts\\A.ttf", 13), 2);
    T_EQ(SV_FontIndex("fonts\\a.ttf", 12), 1);
    T_EQ(SV_SoundIndexAlias("A.wav", "One#1"), 1); /* a file that is a variant of two sounds has an entry for each */
    T_EQ(SV_SoundIndexAlias("a.wav", "Two#1"), 2);
    T_EQ(SV_SoundIndexAlias("A.WAV", "One#1"), 1);
    T_EQ(SV_SoundIndex("A.wav"), 3);
    T_EQ(SV_ModelIndex(""), 0);
    T_EQ(SV_ModelIndex(NULL), 0);
    smd_end();
}

/* A name that does not fit an entry was cut there, compared whole, never found again and took another entry each time. */
TEST(server_media, a_name_too_long_for_its_entry_takes_one) {
    char name[400];
    memset(name, 'a', sizeof(name) - 1);
    name[sizeof(name) - 1] = '\0';
    smd_begin();
    int const image = SV_ImageIndex(name);
    T_EQ(image, 1);
    T_EQ(SV_ImageIndex(name), image);
    T_EQ(strlen(sv.configstrings[CS_IMAGES + image]), MAX_PATHLEN - 1);
    smd_end();
}

/* What a map can bring is named while it loads and told to every client with CS_LATER, until something shows it from the
 * start. Once the game runs the mark stays: a client that joins must not see in it what has been used. */
TEST(server_media, a_name_that_is_not_needed_at_the_start_says_so) {
    smd_begin();
    uint32_t const footman = CS_MODELS + smd_later(GAME_MEDIA_MODEL, "Footman.mdx");
    uint32_t const tree = CS_MODELS + smd_later(GAME_MEDIA_MODEL, "Tree.mdx");
    uint32_t const icon = CS_IMAGES + smd_later(GAME_MEDIA_IMAGE, "Icon.blp");
    uint32_t const frame = CS_IMAGES + SV_ImageIndex("Frame.blp");
    T_EQ(smd_sent(footman), footman | CS_LATER);
    T_EQ(smd_sent(tree), tree | CS_LATER);
    T_EQ(smd_sent(icon), icon | CS_LATER);
    T_EQ(smd_sent(frame), frame);
    T_EQ(CS_MODELS + SV_ModelIndex("tree.mdl"), tree); /* one stands on the map */
    T_EQ(CS_IMAGES + smd_later(GAME_MEDIA_IMAGE, "Frame.blp"), frame);
    T_EQ(smd_sent(tree), tree);
    T_EQ(smd_sent(frame), frame);
    sv.state = ss_game;
    T_EQ(CS_MODELS + SV_ModelIndex("Footman.mdx"), footman);
    T_EQ(smd_sent(footman), footman | CS_LATER);
    T_EQ(smd_sent(CS_IMAGES + SV_ImageIndex("New.blp")), CS_IMAGES + 3); /* a new one that is shown at once */
    smd_end();
}

/* The last entry is used, and then the pool refuses: a wrong number would show another file. */
TEST(server_media, a_full_pool_refuses_a_new_name_and_keeps_the_others) {
    char name[32];
    smd_begin();
    FOR_LOOP(i, MAX_MODELS - 1) {
        snprintf(name, sizeof(name), "Model%u.mdx", (unsigned)i);
        if (smd_later(GAME_MEDIA_MODEL, name) != (int)i + 1) T_EQ(i, MAX_MODELS);
    }
    T_EQ(smd_later(GAME_MEDIA_MODEL, "OneMore.mdx"), 0);
    T_EQ(SV_ModelIndex("Model0.mdx"), 1);
    T_EQ(SV_ModelIndex("MODEL4094.mdl"), 4095);
    T_STREQ(sv.configstrings[CS_SOUNDS], ""); /* and writes nothing behind its end */
    smd_end();
}
