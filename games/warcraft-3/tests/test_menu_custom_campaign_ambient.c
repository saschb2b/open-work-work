/* #857. Drive a custom campaign's mission screen with the same scene and varying w3f sound fields. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../common/w3_campaign.h"
#include "common/common.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static int (*cca_read)(cstring_t, void **);
static int cca_choice;
static PATHSTR cca_path;
static float cca_volume;

static void cca_play(cstring_t path, float volume) {
    snprintf(cca_path, sizeof(cca_path), "%s", path ? path : "");
    cca_volume = volume;
}

/* Leave the imported file in every row so only the -1 case may use it. */
static int cca_file(cstring_t name, void **buf) {
    w3nButton_t button = { 1, "Chapter", "Sound", "Sound.w3m" };
    w3nInfo_t info = { .version = 1, .name = "Sound", .difficulty = "", .author = "", .description = "",
                       .background = 1, .bgpath = "", .minimap = "", .ambient = cca_choice,
                       .sound = "Music\\Wind.wav", .buttons = &button };
    uint32_t size;
    char err[128];
    if (!strstr(name, ".w3n\\")) return cca_read(name, buf);
    *buf = NULL;
    if (!strstr(name, "\\war3campaign.w3f")) return -1;
    ARRAY_COUNT(info.buttons) = 1;
    return W3N_EncodeInfo(&info, (uint8_t **)buf, &size, err, sizeof(err)) ? (int)size : -1;
}

static void cca_set(cstring_t name, cstring_t value) { (void)name; (void)value; }
static handle_t cca_alloc(long size) { return calloc(1, (size_t)size); }

static void cca_open(int choice, cstring_t path, float volume) {
    cca_choice = choice;
    SinglePlayerMenu_SetCustomCampaign("Campaigns\\Sound.w3n");
    SinglePlayerMenu_ShowCustomCampaign();
    T_STREQ(cca_path, path);
    T_FEQ(cca_volume, volume, .001f);
}

TEST(menu_custom_campaign_ambient, picks_the_numbered_row_or_the_import_inside_the_campaign) {
    menuImport_t saved = mi;
    test_glue_setup();
    cca_read = mi.FS_ReadFile;
    mi.FS_ReadFile = cca_file;
    mi.PlayAmbient = cca_play;
    mi.Cvar_Set = cca_set;
    mi.MemAlloc = cca_alloc;
    mi.MemFree = free;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(1000);
    cca_open(1, "TestUI\\Sounds\\HumanLoopA.wav", 100 / 127.0f);
    cca_open(2, "TestUI\\Sounds\\UndeadLoop.wav", 1);
    cca_open(0, "TestUI\\Sounds\\UndeadLoop.wav", 1);
    cca_open(-1, "Campaigns\\Sound.w3n\\Music\\Wind.wav", 1);
    cca_open(9, "", 0);
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}
