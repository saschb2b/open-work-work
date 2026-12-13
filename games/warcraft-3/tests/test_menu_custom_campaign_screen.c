/* test_menu_custom_campaign_screen.c — the Custom Campaign screen as 1.29.2 shows a campaign (#659, measured with
 * tools/oww.py retail at 800x600): the list names each .w3n by its HM3W header, sorted by that name, with the file icon,
 * and leaves out a .w3n without the header; the pane shows the w3f's name with the plain scroll beside it, the w3f's
 * picture (written without its .blp) or the "?" without one, and "Variable" for a campaign whose player picks the
 * difficulty, the only kind that shows the difficulty pop-up, the screen's own, whose pick that campaign's missions
 * play at (#859); the campaign screen opens on the scene World Editor's [CampaignScreens] row of the w3f names (fixture UI\WorldEditData.txt).
 * docs/games/warcraft-3/file-docs/w3n.md. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../common/difficulty.h"
#include "common/common.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
refExport_t *test_get_renderer(void);

static int (*mcs_read)(cstring_t, void **);
static cstring_t (*mcs_cvar)(cstring_t, cstring_t);
static char mcs_difficulty[8] = "1", mcs_custom[8] = "1"; /* the Campaign screen's; the one Play Campaign sets */

/* Zeta.w3n is "Header Alpha" by its header, Probe.w3n "Probe Campaign", and Bare.w3n has no header. */
static int mcs_list(cstring_t path, cstring_t ext, string_t out, int size) {
    static char const names[] = "Campaigns\\Zeta.w3n\0Campaigns\\Probe.w3n\0Campaigns\\Bare.w3n\0";
    if (strcmp(path, "Campaigns") || strcmp(ext, ".w3n") || size < (int)sizeof(names)) return 0;
    memcpy(out, names, sizeof(names));
    return 3;
}

static bool mcs_header(cstring_t file, string_t out, uint32_t size) {
    cstring_t const name = !strcmp(file, "Campaigns\\Zeta.w3n") ? "Header Alpha"
                         : !strcmp(file, "Campaigns\\Probe.w3n") ? "Probe Campaign" : NULL;
    snprintf(out, size, "%s", name ? name : "");
    return name != NULL;
}

/* The war3campaign.w3f of each campaign, as the retail probes had them: Zeta a fixed difficulty, the Human scene and
 * no picture; Probe and Bare a variable difficulty, the Orc scene and the Orc picture. The rest from tests.mpq. */
static int mcs_read_file(cstring_t name, void **buf) {
    w3nButton_t button = { 1, "Chapter One", "Probe Mission", "One.w3m" };
    bool const zeta = !strncmp(name, "Campaigns\\Zeta.w3n\\", 19);
    w3nInfo_t info = { .version = 1, .name = zeta ? "Info Alpha" : "Probe Campaign", .difficulty = "Fixed Text",
                       .author = "Probe Author", .description = "Probe description", .flags = zeta ? 0 : W3N_VARIABLE_DIFFICULTY,
                       .background = zeta ? 1 : 2, .bgpath = "", .sound = "", .buttons = &button,
                       .minimap = zeta ? "" : "UI\\Widgets\\Glues\\Minimap-CustomCampaign-Orc" };
    uint32_t size;
    char err[128];

    if (!strstr(name, ".w3n\\")) return mcs_read(name, buf);
    *buf = NULL;
    if (!strstr(name, "\\war3campaign.w3f")) return -1;
    ARRAY_COUNT(info.buttons) = 1;
    return W3N_EncodeInfo(&info, (uint8_t **)buf, &size, err, sizeof(err)) ? (int)size : -1;
}

static cstring_t mcs_cvar_string(cstring_t name, cstring_t fallback) {
    return !strcmp(name, WC3_CAMPAIGN_DIFFICULTY_CVAR) ? mcs_difficulty
         : !strcmp(name, WC3_CUSTOM_CAMPAIGN_DIFFICULTY_CVAR) ? mcs_custom : mcs_cvar(name, fallback);
}
static void mcs_cvar_set(cstring_t name, cstring_t value) {
    if (!strcmp(name, WC3_CAMPAIGN_DIFFICULTY_CVAR)) snprintf(mcs_difficulty, sizeof(mcs_difficulty), "%s", value);
    if (!strcmp(name, WC3_CUSTOM_CAMPAIGN_DIFFICULTY_CVAR)) snprintf(mcs_custom, sizeof(mcs_custom), "%s", value);
}
static handle_t mcs_alloc(long size) { return calloc(1, (size_t)size); }
static void mcs_free(handle_t ptr) { free(ptr); }

/* The screen, with the Campaign screen's difficulty at `campaign`. */
static void mcs_open(cstring_t campaign) {
    test_glue_setup();
    mcs_read = mi.FS_ReadFile, mcs_cvar = mi.Cvar_String;
    mi.FS_ReadFile = mcs_read_file, mi.FS_GetFileList = mcs_list, mi.MapHeaderName = mcs_header;
    mi.Cvar_String = mcs_cvar_string, mi.Cvar_Set = mcs_cvar_set, mi.GetRenderer = test_get_renderer;
    mi.MemAlloc = mcs_alloc, mi.MemFree = mcs_free;
    snprintf(mcs_difficulty, sizeof(mcs_difficulty), "%s", campaign), snprintf(mcs_custom, sizeof(mcs_custom), "1");
    Cmd_ExecuteString("menu_single_player_custom_campaign");
    test_glue_tick(1000);
}

static cstring_t mcs_text(cstring_t frame) {
    frameDef_t const *f = UI_FindChildFrame(UI_FindFrame("CustomCampaignMenu"), frame);
    return f ? f->Text : "(no frame)";
}

static frameDef_t *mcs_frame(cstring_t frame) { return UI_FindChildFrame(UI_FindFrame("CustomCampaignMenu"), frame); }

static cstring_t mcs_pick(void) { return mcs_text("CampaignPopupMenuTitleTextTemplate"); }

TEST(menu_custom_campaign_screen, lists_campaigns_by_their_header_name) {
    menuImport_t saved = mi;
    uiMapListState_t const *list;
    frameDef_t *frame;

    mcs_open("1");
    T_ASSERT(UI_GetCurrentScreen() == &customCampaignScreen);
    T_NOT_NULL(frame = UI_FindFrame("CustomCampaignList"));
    T_NOT_NULL(list = frame ? frame->MapListControl.State : NULL);
    if (list) {
        T_EQ(list->count, 2); /* Bare.w3n has no header */
        T_STREQ(list->items[0].name, "Header Alpha");
        T_STREQ(list->items[1].name, "Probe Campaign");
        T_EQ(list->items[0].kind, UI_MAP_ITEM_FILE);
        T_STREQ(list->items[0].path, "Campaigns\\Zeta.w3n");
    }
    T_STREQ(CustomCampaign_Selected(), "Campaigns\\Zeta.w3n");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_custom_campaign_screen, a_fixed_campaign_shows_its_text_and_no_difficulty_choice) {
    menuImport_t saved = mi;
    frameDef_t *frame;

    mcs_open("1");
    T_STREQ(mcs_text("CampaignNameValue"), "Info Alpha");
    T_STREQ(mcs_text("DifficultyValue"), "Fixed Text");
    T_ASSERT((frame = mcs_frame("DifficultyPanel")) && frame->hidden);
    T_ASSERT((frame = mcs_frame("AuthIcon")) && !frame->hidden);
    if (frame) T_STREQ(UI_TextureName(frame->Backdrop.Background), "UI\\Widgets\\Glues\\Icon-Map-Authenticated.blp");
    T_ASSERT((frame = mcs_frame("MinimapImage")) && !frame->hidden);
    if (frame) T_STREQ(UI_TextureName(frame->Texture.Image), "UI\\Widgets\\Glues\\Minimap-Unknown.blp");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_custom_campaign_screen, a_variable_campaign_offers_the_difficulty_its_missions_play_at) {
    menuImport_t saved = mi;
    frameDef_t *frame;
    char scene[MAX_PATHLEN];

    mcs_open("1");
    Cmd_ExecuteString("menu_custom_campaign_select 1");
    T_STREQ(mcs_text("CampaignNameValue"), "Probe Campaign");
    T_STREQ(mcs_text("DifficultyValue"), "Fixture Variable");
    T_ASSERT((frame = mcs_frame("DifficultyPanel")) && !frame->hidden);
    T_ASSERT((frame = mcs_frame("MinimapImage")) && !frame->hidden);
    if (frame) T_STREQ(UI_TextureName(frame->Texture.Image), "UI\\Widgets\\Glues\\Minimap-CustomCampaign-Orc.blp");
    T_ASSERT((frame = mcs_frame("CampaignPopupMenuMenu")) && frame->Menu.ItemCount == 3);
    if (frame) T_STREQ(frame->OnClick, "menu_custom_campaign_difficulty %u");
    Cmd_ExecuteString("menu_custom_campaign_difficulty 2"); /* Hard, as the pop-up's third row sends it */
    T_STREQ(mcs_pick(), UI_GetString("HARD"));

    /* Play Campaign: the campaign screen on the Orc scene the w3f's background 2 names. */
    Cmd_ExecuteString("menu_custom_campaign_play");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);
    T_ASSERT((frame = UI_FindChildFrame(UI_FindFrame("CampaignMenu"), "CampaignBackdrop")) != NULL);
    if (frame) T_EQ(frame->Portrait.model, UI_LoadModel("UI\\Glues\\SinglePlayer\\OrcCampaign3D\\OrcCampaign3D.mdl", true));
    T_ASSERT(CustomCampaign_Scene(&(w3nInfo_t){ .background = 1, .bgpath = "" }, scene, sizeof(scene)));
    T_STREQ(scene, "UI\\Glues\\SinglePlayer\\HumanCampaign3D\\HumanCampaign3D.mdl");
    T_ASSERT(CustomCampaign_Scene(&(w3nInfo_t){ .background = -1, .bgpath = "Own\\Scene.mdl" }, scene, sizeof(scene)));
    T_STREQ(scene, "Own\\Scene.mdl");
    T_ASSERT(!CustomCampaign_Scene(&(w3nInfo_t){ .background = 9, .bgpath = "" }, scene, sizeof(scene)));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The pop-up is the screen's own, as 1.29.2's is (measured, #859): it opens at Normal whatever the Campaign screen's
 * difficulty, its pick leaves that alone, and Play Campaign gives the missions the pick for a campaign of variable
 * difficulty and Normal for one of fixed difficulty, a pick made on another campaign notwithstanding. */
TEST(menu_custom_campaign_screen, its_difficulty_is_its_own_and_only_a_variable_campaign_plays_the_pick) {
    menuImport_t saved = mi;

    mcs_open("2"); /* the Campaign screen on Hard */
    Cmd_ExecuteString("menu_custom_campaign_select 1");
    T_STREQ(mcs_pick(), UI_GetString("NORMAL"));
    Cmd_ExecuteString("menu_custom_campaign_difficulty 0"); /* Easy */
    T_STREQ(mcs_pick(), UI_GetString("EASY"));
    T_STREQ(mcs_difficulty, "2");
    Cmd_ExecuteString("menu_custom_campaign_play");
    T_STREQ(mcs_custom, "0");
    T_STREQ(mcs_difficulty, "2");
    test_glue_tick(1000); /* on the campaign screen */

    Cmd_ExecuteString("menu_single_player_custom_campaign"); /* back to the list: Normal again */
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_custom_campaign_select 1");
    T_STREQ(mcs_pick(), UI_GetString("NORMAL"));
    Cmd_ExecuteString("menu_custom_campaign_difficulty 2");
    Cmd_ExecuteString("menu_custom_campaign_select 0"); /* Header Alpha, a fixed difficulty */
    Cmd_ExecuteString("menu_custom_campaign_play");
    T_STREQ(mcs_custom, "1");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* The engine's reader behind mi.MapHeaderName: the name in a file's HM3W header, through the data folders as
 * FS_ReadFile finds files; false for an archive without the header. */
TEST(menu_custom_campaign_screen, the_header_name_comes_from_the_file) {
    char root[MAX_PATHLEN], path[MAX_PATHLEN * 2], name[16];
    uint8_t head[512 + 32] = { 'H', 'M', '3', 'W', 0, 0, 0, 0 };
    FILE *file;

    snprintf(root, sizeof(root), "%s", Test_TempPath("map-header"));
    T_EQ(Test_FreshDir(root), 0);
    snprintf(path, sizeof(path), "%s/Campaigns", root);
    T_ASSERT(FS_CreateDirectoryPath(path));
    snprintf((char *)head + 8, 64, "%s", "A Header Name Longer Than The Row");
    memcpy(head + 512, "MPQ\x1a", 4);
    snprintf(path, sizeof(path), "%s/Campaigns/Named.w3n", root);
    T_NOT_NULL(file = fopen(path, "wb"));
    if (file) { T_EQ(fwrite(head, 1, sizeof(head), file), sizeof(head)); fclose(file); }
    snprintf(path, sizeof(path), "%s/Campaigns/Bare.w3n", root);
    T_NOT_NULL(file = fopen(path, "wb"));
    if (file) { T_EQ(fwrite(head + 512, 1, 32, file), 32); fclose(file); }
    T_ASSERT(FS_AddDataDirectory(root));

    T_ASSERT(FS_MapHeaderName("Campaigns\\Named.w3n", name, sizeof(name)));
    T_STREQ(name, "A Header Name L"); /* cut to the row */
    T_ASSERT(!FS_MapHeaderName("Campaigns\\Bare.w3n", name, sizeof(name)));
    T_STREQ(name, "");
    T_ASSERT(!FS_MapHeaderName("Campaigns\\Missing.w3n", name, sizeof(name)));
}
