/* test_menu_custom_campaign.c — the Custom Campaign screen (#575): Single Player's Custom Campaign button lists the .w3n
 * files of Campaigns, the pane shows the selected campaign's war3campaign.w3f with its TRIGSTR texts from
 * war3campaign.wts, and OK opens its missions: the buttons the w3f shows, then also those the player's button file
 * says a script showed, each launching its map inside the .w3n. The campaign is the generated build/tests/Campaigns/
 * Duo.w3n (tools/wc3fixturegen.py generate_campaign). docs/games/warcraft-3/file-docs/w3n.md. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../../../common/mpq.h"

#define MCC_ARCHIVE "build/tests/Campaigns/Duo.w3n"
#define MCC_INSIDE "Campaigns\\Duo.w3n\\"
#define MCC_BUTTONS "build/tests/menu-custom-campaign-buttons.txt"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static int (*mcc_read)(cstring_t, void **);
static void (*mcc_user)(cstring_t, string_t, uint32_t);
static cstring_t (*mcc_cvar)(cstring_t, cstring_t);
static cstring_t mcc_map = "";

static int mcc_list(cstring_t path, cstring_t ext, string_t out, int size) {
    if (strcmp(path, "Campaigns") || strcmp(ext, ".w3n")) return 0;
    snprintf(out, size, "%s", "Campaigns\\Duo.w3n");
    return 1;
}

/* Files inside the campaign come from the generated .w3n as the engine's map container serves them; the rest from
 * tests.mpq through the suite's reader. */
static int mcc_read_file(cstring_t name, void **buf) {
    handle_t archive, file;
    uint32_t size, got = 0;
    char *data;

    if (strncmp(name, MCC_INSIDE, strlen(MCC_INSIDE))) return mcc_read(name, buf);
    *buf = NULL;
    if (!SFileOpenArchive(MCC_ARCHIVE, 0, 0, &archive)) return -1;
    if (!SFileOpenFileEx(archive, name + strlen(MCC_INSIDE), SFILE_OPEN_FROM_MPQ, &file)) {
        SFileCloseArchive(archive);
        return -1;
    }
    size = SFileGetFileSize(file, NULL);
    data = malloc(size + 1);
    if (data && SFileReadFile(file, data, size, &got, NULL) && got == size) data[size] = '\0', *buf = data;
    else free(data);
    SFileCloseFile(file);
    SFileCloseArchive(archive);
    return *buf ? (int)size : -1;
}

static void mcc_user_path(cstring_t rel, string_t out, uint32_t size) {
    if (rel && !strncmp(rel, "campaign-", 9)) snprintf(out, size, "%s", MCC_BUTTONS);
    else mcc_user(rel, out, size);
}

/* Duo.w3n is packed without the HM3W header World Editor writes before a campaign, which the list names it by. */
static bool mcc_header(cstring_t file, string_t out, uint32_t size) {
    snprintf(out, size, "%s", "Duo Header");
    return !strcmp(file, "Campaigns\\Duo.w3n");
}

static cstring_t mcc_cvar_string(cstring_t name, cstring_t fallback) { return strcmp(name, "map") ? mcc_cvar(name, fallback) : mcc_map; }
static void mcc_cvar_set(cstring_t name, cstring_t value) { (void)name, (void)value; } /* Play Campaign sets one */
static handle_t mcc_alloc(long size) { return calloc(1, (size_t)size); }
static void mcc_free(handle_t ptr) { free(ptr); }

static void mcc_setup(void) {
    test_glue_setup();
    mcc_read = mi.FS_ReadFile, mcc_user = mi.UserPath, mcc_cvar = mi.Cvar_String, mcc_map = "";
    mi.FS_ReadFile = mcc_read_file, mi.UserPath = mcc_user_path, mi.Cvar_String = mcc_cvar_string;
    mi.FS_GetFileList = mcc_list, mi.MemAlloc = mcc_alloc, mi.MemFree = mcc_free, mi.MapHeaderName = mcc_header;
    mi.Cvar_Set = mcc_cvar_set;
    remove(MCC_BUTTONS);
}

/* The command a click on mission row `row` of the campaign screen queues, or "" when there is no such row. */
static cstring_t mcc_launch(uint32_t row) {
    char cmd[64];
    captured_command[0] = '\0';
    snprintf(cmd, sizeof(cmd), "menu_single_player_mission_select %u", row);
    Cmd_ExecuteString(cmd);
    return captured_command;
}

TEST(menu_custom_campaign, lists_w3n_files_and_opens_their_missions) {
    menuImport_t saved = mi;
    w3nButtons_t buttons;
    frameDef_t *frame;

    mcc_setup();
    Cmd_ExecuteString("menu_game");
    test_glue_tick(1000);
    T_NOT_NULL(frame = UI_FindFrame("CustomCampaignButton"));
    if (frame) T_STREQ(frame->OnClick, "menu_single_player_custom_campaign");

    Cmd_ExecuteString("menu_single_player_custom_campaign");
    test_glue_tick(667); /* SinglePlayer Death finishes before the two list panels enter. */
    T_ASSERT(M_IsTransitioning());
    test_glue_tick(1000);
    T_ASSERT(!M_IsTransitioning());
    T_ASSERT(UI_GetCurrentScreen() == &customCampaignScreen);
    T_STREQ(CustomCampaign_Selected(), "Campaigns\\Duo.w3n");
    if ((frame = UI_FindFrame("CampaignNameValue"))) T_STREQ(frame->Text, "Duo Campaign"); /* TRIGSTR_002 */
    if ((frame = UI_FindFrame("AuthorValue"))) T_STREQ(frame->Text, "Open Work Work");
    if ((frame = UI_FindFrame("NumMissionsValue"))) T_STREQ(frame->Text, "2");
    T_ASSERT((frame = UI_FindChildFrame(UI_FindFrame("CustomCampaignMenu"), "OKButton")) && !frame->disabled);

    /* The w3f shows the first button only. */
    Cmd_ExecuteString("menu_custom_campaign_play");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);
    if ((frame = UI_FindFrame("MissionName"))) T_STREQ(frame->Text, "Duo Campaign");
    T_STREQ(mcc_launch(1), "");
    T_STREQ(mcc_launch(0), "map \"Campaigns\\Duo.w3n\\One.w3m\"");

    /* A script showed the second (SetCustomCampaignButtonVisible); a mission's end reopens the campaign of the map. */
    memset(&buttons, 0, sizeof(buttons));
    buttons.state[1] = W3N_BUTTON_SHOWN;
    T_ASSERT(W3N_SaveButtons(MCC_BUTTONS, &buttons));
    mcc_map = "Campaigns\\Duo.w3n\\One.w3m";
    Cmd_ExecuteString("menu_single_player_custom_campaign_missions");
    test_glue_tick(1000);
    T_STREQ(mcc_launch(1), "map \"Campaigns\\Duo.w3n\\Two.w3m\"");

    /* Back leaves a custom campaign's missions for the list of campaigns. */
    Cmd_ExecuteString("menu_single_player_campaign_back");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &customCampaignScreen);
    Cmd_ExecuteString("menu_ingame");
    remove(MCC_BUTTONS);
    mi = saved;
}
