/* test_menu_campaign_ambient.c — the campaign screen plays its campaign's AmbientSound (UI\CampaignStrings.txt), an
 * UI\SoundInfo\AmbienceSounds.slk row the client loops: DirectoryBase and the row's first file at Volume over 127
 * (#857). Fixture: Human names a two-file row in "TestUI\Sounds\" at 100, Undead a row whose DirectoryBase has no
 * trailing backslash at 127, Orc a name the table lacks, Night Elf none. docs/games/warcraft-3/campaign-ambient.md. */
#include <stdio.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "common/common.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static PATHSTR mca_path;
static float mca_volume;
static uint32_t mca_calls;

static void mca_play_ambient(cstring_t path, float volume) {
    snprintf(mca_path, sizeof(mca_path), "%s", path ? path : "(none)");
    mca_volume = volume, mca_calls++;
}

static void mca_cvar_set(cstring_t name, cstring_t value) { (void)name, (void)value; }

static void mca_run(cstring_t command) {
    Cmd_ExecuteString(command);
    test_glue_tick(667);
    test_glue_tick(1000);
}

TEST(menu_campaign_ambient, each_campaign_screen_loops_its_ambient_sound_and_leaving_stops_it) {
    menuImport_t saved = mi;
    test_glue_setup();
    mi.Cvar_Set = mca_cvar_set;
    mi.PlayAmbient = mca_play_ambient;
    mca_run("menu_game");
    T_STREQ(mca_path, "(none)"); /* Single Player's own panel plays none */
    mca_run("menu_single_player_campaign");
    T_STREQ(mca_path, "TestUI\\Sounds\\HumanLoopA.wav"); /* the selector shows the open campaign's scene */
    T_ASSERT(mca_volume > 100 / 127.0f - 0.001f && mca_volume < 100 / 127.0f + 0.001f);
    Cmd_ExecuteString("menu_single_player_campaign_undead");
    T_STREQ(mca_path, "TestUI\\Sounds\\UndeadLoop.wav");
    T_ASSERT(mca_volume == 1.0f);
    Cmd_ExecuteString("menu_single_player_campaign_back");
    T_STREQ(mca_path, "TestUI\\Sounds\\HumanLoopA.wav");
    Cmd_ExecuteString("menu_single_player_campaign_orc");
    T_STREQ(mca_path, "(none)"); /* a name AmbienceSounds.slk lacks stops the last loop */
    Cmd_ExecuteString("menu_single_player_campaign_back");
    Cmd_ExecuteString("menu_single_player_campaign_night_elf");
    T_STREQ(mca_path, "(none)");
    Cmd_ExecuteString("menu_single_player_campaign_human");
    T_STREQ(mca_path, "TestUI\\Sounds\\HumanLoopA.wav");
    mca_calls = 0;
    mca_run("menu_main");
    T_ASSERT(mca_calls > 0);
    T_STREQ(mca_path, "(none)"); /* leaving the screen stops it */
    Cmd_ExecuteString("menu_ingame");
    UI_ResetGlueSceneModels();
    mi = saved;
}
