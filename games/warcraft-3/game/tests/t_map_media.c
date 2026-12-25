/* All that a map can bring is named for the clients while it loads (core/map_media.c, #2207). A name that came with its
 * first use told every client what an unseen enemy had just trained, cast or run into. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../core/g_strings.h"
#include "../core/map_media.h"
#include "../world/g_destructable.h"

#define MNM_CUSTOM MAKEFOURCC('h','0','0','0')
#define MNM_LIST_SIZE 65536 // bytes of names one naming of the fixture's data and a short script asks for; it needs a tenth
#define MNM_DARK "ReplaceableTextures\\CommandButtonsDisabled\\DISsolid_white.blp"
#define MNM_BARE "Abilities\\Spells\\Test\\Bare" // a script's model without its ending
#define MNM_TREE "ReplaceableTextures\\LordaeronTree\\LordaeronSummerTree" // a tree's texFile; its dead picture is there
#define MNM_SHADOW "ReplaceableTextures\\Shadows\\ShadowCage.blp" // a destructable's shadow; the row names the .tga

/* A cage: the fixture's data has no destructable of its own. */
static char const mnm_cage[] =
    "ID;PWXL;N;EBB;Y2;X5\n"
    "C;Y1;X1;K\"DestructableID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"shadow\"\nC;Y1;X4;K\"Name\"\nC;Y1;X5;K\"HP\"\n"
    "C;Y2;X1;K\"LOcg\"\nC;Y2;X2;K\"Cage\"\nC;Y2;X3;K\"ShadowCage.tga\"\nC;Y2;X4;K\"Cage\"\nC;Y2;X5;K50\n"
    "E\n";

/* Every request of one naming, "kind name" a line, and how many files but fonts a client would load at the start. */
static char mnm_list[2][MNM_LIST_SIZE];
static uint32_t mnm_turn, mnm_now;
static cstring_t mnm_full; /* a name whose answer is the last number naming ahead may take, NULL for none */
static __typeof__(gi.RegisterMedia) mnm_register;
static __typeof__(gi.AccessAsset) mnm_access;

/* No name gets a number, so the game keeps none of this in its tables of models and sounds. */
static int mnm_ask(gameMediaRequest_t const *request) {
    static cstring_t const kinds[] = { [GAME_MEDIA_MODEL] = "model", [GAME_MEDIA_SOUND] = "sound", [GAME_MEDIA_IMAGE] = "picture" };
    string_t const list = mnm_list[mnm_turn];
    size_t const len = strlen(list);
    if (request->kind == GAME_MEDIA_FONT) snprintf(list + len, MNM_LIST_SIZE - len, "font %u\n", (unsigned)request->font_size);
    else {
        snprintf(list + len, MNM_LIST_SIZE - len, "%s %s\n", kinds[request->kind], request->name);
        mnm_now += !request->later;
    }
    return mnm_full && !strcmp(request->name, mnm_full) ? MAX_MODELS / 8 * 7 : 0;
}

static bool mnm_file(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    static cstring_t const files[] = { MNM_DARK, MNM_BARE ".mdx", MNM_TREE "Blight.blp", MNM_SHADOW };
    FOR_LOOP(i, mode == GAME_ASSET_PROBE ? sizeof(files) / sizeof(*files) : 0)
        if (!strcmp(path, files[i])) return true;
    return mnm_access(path, mode, io);
}

/* Writes down what is asked for until mnm_heard, which gives the list back. */
static void mnm_listen(void) {
    mnm_turn ^= 1, mnm_now = 0, *mnm_list[mnm_turn] = '\0';
    mnm_register = gi.RegisterMedia, gi.RegisterMedia = mnm_ask;
    mnm_access = gi.AccessAsset, gi.AccessAsset = mnm_file;
}

static cstring_t mnm_heard(void) {
    gi.RegisterMedia = mnm_register, gi.AccessAsset = mnm_access;
    return mnm_list[mnm_turn];
}

/* Names all of a map with this script and gives the list back. */
static cstring_t mnm_names(string_t script) {
    unitModification_t edits[] = {
        { .modID = MAKEFOURCC('a','a','r','t'), .type = mod_string, .data = "war3mapImported\\Edited.blp" },
        { .modID = MAKEFOURCC('a','m','a','t'), .type = mod_string, .data = "war3mapImported\\One.mdl,war3mapImported\\Two.mdl" },
        { .modID = MAKEFOURCC('a','t','a','0'), .type = mod_string, .data = "hand,right" },
        { .modID = MAKEFOURCC('a','c','d','n'), .type = mod_real },
    };
    unitData_t ability = { .originalUnitID = MAKEFOURCC('A','H','h','b'), .numbeOfModifications = 4, .modifications = edits };
    unitData_t unit = { .originalUnitID = MAKEFOURCC('h','p','e','a'), .newUnitID = MNM_CUSTOM };
    mapInfo_t info = { .mapscript = script, .originalAbilities = &ability, .num_originalAbilities = 1,
        .userCreatedUnits = &unit, .num_userCreatedUnits = 1 };
    mapInfo_t const *const old = level.mapinfo;
    level.mapinfo = &info;
    mnm_listen();
    G_NameMapMedia();
    level.mapinfo = old;
    return mnm_heard();
}

static void mnm_clear_pool(void) {
    FOR_LOOP(i, CS_MAX_NAMES / ENT_NAMES_PER_CS) gi.configstring(CS_GENERAL + i, "");
    G_ResetStringCaches();
}

/* Whether the clients have a text of the name pool. */
static bool mnm_text(cstring_t text) {
    FOR_LOOP(i, CS_MAX_NAMES) {
        cstring_t const cs = gi.GetConfigstring(CS_GENERAL + i / ENT_NAMES_PER_CS);
        size_t const at = i % ENT_NAMES_PER_CS * ENT_NAME_SLOT_SIZE;
        if (cs && strlen(cs) > at && entity_name_slot_equals(cs + at, text)) return true;
    }
    return false;
}

/* The data's own art with a button's dark twin, a changed ability's and what the script writes out. A client loads none
 * of it but the fonts before it shows it: which of them are in use at the start is what a random race would be told by. */
TEST(wc3_map_media, all_a_map_can_bring_is_named_for_later) {
    static cstring_t const wanted[] = {
        "picture TestUI\\Textures\\solid_white.blp\n", /* [hpea] Art */
        "picture " MNM_DARK "\n",
        "model TestUI\\Models\\anim_pulse.mdx\n", /* a Missileart */
        "picture war3mapImported\\Edited.blp\n",
        "model war3mapImported\\One.mdl\n",
        "model war3mapImported\\Two.mdl\n",
        "model Abilities\\Spells\\Test\\Script.mdl\n",
        "model " MNM_BARE ".mdx\n",
        "sound Sound\\Script.wav\n",
        "picture ToolTipGoldIcon\n",
        "model Doodads\\Northrend\\Props\\NorthrendTombstone\\NorthrendTombStone0.mdx\n",
        "picture " MNM_SHADOW "\n",
        "font 14\n", /* "+10": 0.024 of the viewport's height */
        "font 22\n", /* the notice of the upkeep */
    };
    slkTestData_t *const rows = G_SetSLKRows("DestructableData", parse_slk_string(mnm_cage));
    stbIniCache_t const misc = game.config.misc;
    game.config.misc = (stbIniCache_t){ 0 };
    Stb_IniCacheLoadBuffer(&game.config.misc, "[Misc]\nGoldTextHeight=0.024\nGoldTextLifetime=2.00\n");
    reset_entities();
    setup_test_world();
    mnm_clear_pool();
    cstring_t const list = mnm_names(
        "// call F(\"Abilities\\\\Spells\\\\Test\\\\Comment.mdl\")\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = '\"abc' // a rawcode with a quote\n"
        "  call AddSpecialEffectTarget(\"Abilities\\\\Spells\\\\Test\\\\Script.mdl\", u, \"weapon left\")\n"
        "  call AddSpecialEffect(\"Abilities\\\\Spells\\\\Test\\\\Bare\", 0, 0)\n"
        "  call F(\"say \\\"hand\\\" to the Peasant\", \"Sound\\\\Script.wav\", \"\")\n"
        "endfunction\n");
    FOR_LOOP(i, sizeof(wanted) / sizeof(*wanted)) T_ASSERT(strstr(list, wanted[i]));
    T_ASSERT(!strstr(list, "Comment.mdl"));
    T_EQ(mnm_now, 0);
    /* The points that art hangs on, as effects ask for them: the data's, the edit's and the script's. */
    T_ASSERT(mnm_text("Sprite First") && mnm_text("=Sprite First") && mnm_text("Hand Right") && mnm_text("*"));
    T_ASSERT(mnm_text("Weapon Left"));
    T_ASSERT(!mnm_text("say \"hand\" to the Peasant"));
    T_ASSERT(mnm_text(G_UnitName(MAKEFOURCC('h','f','o','o'))) && mnm_text("Cage"));
    mnm_clear_pool();
    Stb_IniCacheFree(&game.config.misc), game.config.misc = misc;
    free_slk_rows(G_SetSLKRows("DestructableData", rows));
}

/* The list says nothing of who plays: a random race draws its Heroes and its console from the same names. */
TEST(wc3_map_media, the_names_do_not_depend_on_the_players) {
    uint32_t const race = game.clients[1].ps.race;
    reset_entities();
    setup_test_world();
    mnm_clear_pool();
    game.clients[1].ps.race = kPlayerRaceOrc;
    cstring_t const orc = mnm_names("");
    mnm_clear_pool();
    game.clients[1].ps.race = kPlayerRaceNightElf;
    cstring_t const elf = mnm_names("");
    T_ASSERT(strlen(orc) > 1000 && strlen(orc) < MNM_LIST_SIZE - 1);
    T_STREQ(orc, elf);
    game.clients[1].ps.race = race;
    mnm_clear_pool();
}

/* Nor does what happens before the first frame: an Undead player's town blights the trees round it as it is placed. */
TEST(wc3_map_media, a_blighted_trees_picture_waits_for_its_viewer) {
    static DestructableData_t const row = { .file = "Tree", .textureFile = MNM_TREE };
    reset_entities();
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), 0, 0);
    tree->data.DestructableData = &row;
    mnm_listen();
    G_SetDestructableBlightImage(tree);
    T_STREQ(mnm_heard(), "picture " MNM_TREE "Blight.blp\n");
    T_EQ(mnm_now, 0);
}

/* A map with more models than the pool has numbers keeps an eighth of them for those that play brings. */
TEST(wc3_map_media, a_nearly_full_pool_takes_no_more_names) {
    reset_entities();
    setup_test_world();
    mnm_clear_pool();
    mnm_full = "Script\\Last.mdl";
    cstring_t const list = mnm_names("call F(\"Script\\\\First.mdl\", \"Script\\\\Last.mdl\", \"Script\\\\Over.mdl\", \"Script\\\\Over.blp\")");
    mnm_full = NULL;
    T_ASSERT(strstr(list, "model Script\\First.mdl\n") && strstr(list, "model Script\\Last.mdl\n"));
    T_ASSERT(!strstr(list, "model Script\\Over.mdl\n"));
    T_ASSERT(strstr(list, "picture Script\\Over.blp\n"));
    mnm_clear_pool();
}
#endif
