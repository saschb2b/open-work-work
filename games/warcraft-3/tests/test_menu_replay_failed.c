/* test_menu_replay_failed.c — a replay that does not open says why (screens/replay_failed.c, issue #3428). The client
 * names the reason (menu_replay_failed, client/cl_replay_open.c). On View Replay the box opens over the list and closes
 * by its OK, Return or Escape; from anywhere else it opens on the main menu. Nothing said it before. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static cstring_t (*mrf_cvar)(cstring_t name, cstring_t fallback);
static char mrf_reason[640];

static cstring_t mrf_cvar_string(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, "cl_replay_map")) return "Maps/Download/My 100% map.w3x"; /* a name is no format */
    return strcmp(name, "cl_reject_reason") ? mrf_cvar(name, fallback) : mrf_reason;
}
static void mrf_cvar_set(cstring_t name, cstring_t value) {
    if (!strcmp(name, "cl_reject_reason")) snprintf(mrf_reason, sizeof(mrf_reason), "%s", value);
}

static uint32_t mrf_list(cstring_t dir, string_t out, uint32_t size) {
    static char const names[] = "First night\0Second night\0";
    (void)dir;
    T_ASSERT(size >= sizeof(names));
    memcpy(out, names, sizeof(names));
    return 2;
}
static bool mrf_read(cstring_t name, replayHeader_t *hdr) {
    (void)name;
    *hdr = (replayHeader_t){ .version = BZ_REPLAY_VERSION, .duration = 60000, .map = "Maps\\Gone.w3m" };
    return true;
}

static void mrf_begin(cstring_t menu) {
    test_glue_setup();
    mrf_cvar = mi.Cvar_String, mi.Cvar_String = mrf_cvar_string, mi.Cvar_Set = mrf_cvar_set;
    mi.ListReplays = mrf_list, mi.ReadReplay = mrf_read;
    mrf_reason[0] = '\0';
    Cmd_ExecuteString(menu);
    test_glue_tick(667);
    test_glue_tick(1000);
}

/* What the box says after the client's command, "" while none is up. */
static cstring_t mrf_box(cstring_t command) {
    Cmd_ExecuteString(command);
    test_glue_tick(667);
    test_glue_tick(1000);
    frameDef_t *dialog = UI_FindFrame("DialogWar3");
    return dialog && !dialog->hidden ? UI_FindChildFrame(dialog, "DialogText")->Text : "";
}

TEST(menu_replay_failed, the_main_menu_says_why_a_replays_file_did_not_open) {
    menuImport_t saved = mi;
    mrf_begin("menu_main");
    T_STREQ(mrf_box("menu_replay_failed map"), "Fixture no map 'Maps/Download/My 100% map.w3x'");
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    T_STREQ(mrf_reason, ""); /* said once: the next lost connection has its own words */
    T_STREQ(mrf_box("menu_replay_failed file"), "Fixture no replay");
    T_STREQ(mrf_box("menu_replay_failed older"),
            "This replay was recorded with an older version of Open Work Work. Only that version can play it.");
    T_STREQ(mrf_box("menu_replay_failed newer"),
            "This replay was recorded with a newer version of Open Work Work. Update the game to watch it.");
    T_STREQ(mrf_box("menu_replay_failed"), "This replay was recorded with a newer version of Open Work Work. Update the "
                                           "game to watch it."); /* closes the list's box alone */

    /* from another screen the main menu comes up for it */
    mrf_begin("menu_multiplayer");
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    T_STREQ(mrf_box("menu_replay_failed file"), "Fixture no replay");
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_replay_failed, the_list_keeps_its_place_under_the_box) {
    menuImport_t saved = mi;
    char result[256];
    mrf_begin("menu_view_replay");
    T_ASSERT(UI_GetCurrentScreen() == &viewReplayScreen);
    Cmd_ExecuteString("menu_replay_select 1");
    T_STREQ(mrf_box("menu_replay_failed map"), "Fixture no map 'Maps/Download/My 100% map.w3x'");
    T_ASSERT(UI_GetCurrentScreen() == &viewReplayScreen);

    /* the box has the keys: Return is its OK and watches nothing */
    captured_command[0] = '\0';
    viewReplayScreen.key_event(140, true); /* Up */
    viewReplayScreen.key_event(13, true);
    T_STREQ(captured_command, "");
    T_ASSERT(UI_FindFrame("DialogWar3")->hidden);
    viewReplayScreen.key_event(13, true); /* and then the list has them again, where it stood */
    T_STREQ(captured_command, "replay \"Second night\"\n");

    T_STREQ(mrf_box("menu_replay_failed file"), "Fixture no replay");
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame("DialogButtonOK", 1, result, sizeof(result)));
    T_STREQ(captured_command, "menu_replay_failed");
    T_STREQ(mrf_box("menu_replay_failed"), "");
    T_ASSERT(UI_GetCurrentScreen() == &viewReplayScreen);

    /* a box left open is gone on the next visit */
    T_STREQ(mrf_box("menu_replay_failed file"), "Fixture no replay");
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_view_replay");
    test_glue_tick(667);
    test_glue_tick(1000);
    captured_command[0] = '\0';
    viewReplayScreen.key_event(13, true);
    T_ASSERT(!strncmp(captured_command, "replay ", 7));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
