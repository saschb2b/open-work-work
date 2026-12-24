/* test_menu_view_replay.c — the View Replay screen (screens/view_replay.c, docs/architecture/replays.md): the
 * single-player menu's View Replay button opens it, the engine's replays fill its list, the selected one's length,
 * date and players fill the rows below the map pane, OK and a double click watch it, and a replay of another version
 * cannot be watched. */
#include <string.h>
#include <time.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

#define MVR_DATE 1796938200 // seconds since the epoch; 2026-12-11, when the replay was "played"

static int64_t mvr_date = MVR_DATE; /* what the replay's header says */

/* Two replays, newest first; the second was recorded by another version. */
static uint32_t mvr_list(cstring_t dir, string_t out, uint32_t size) {
    (void)dir;
    static char const names[] = "2026-12-12 21.30.00 (2)Rivercross\0Old Game\0";
    T_ASSERT(size >= sizeof(names));
    memcpy(out, names, sizeof(names));
    return 2;
}

static bool mvr_read(cstring_t name, replayHeader_t *hdr) {
    if (strcmp(name, "2026-12-12 21.30.00 (2)Rivercross")) return false;
    *hdr = (replayHeader_t){ .version = BZ_REPLAY_VERSION, .duration = 754000, .date = mvr_date, .num_players = 2,
                             .map = "Maps\\(2)Rivercross.w3m", .map_name = "Rivercross",
                             .players = { { .type = LOBBY_SLOT_HUMAN, .race = kPlayerRaceHuman, .name = "Alice" },
                                          { .type = LOBBY_SLOT_COMPUTER, .race = kPlayerRaceOrc, .team = 1,
                                            .name = "Computer" } } };
    return true;
}

static frameDef_t *mvr_frame(cstring_t name) { return UI_FindChildFrame(UI_FindFrame("ViewReplayScreen"), name); }

TEST(menu_view_replay, lists_the_replays_and_watches_the_selected_one) {
    menuImport_t saved = mi;
    frameDef_t *button, *ok, *list, *note;
    time_t const date = MVR_DATE;
    char when[32];

    test_glue_setup();
    mi.ListReplays = mvr_list;
    mi.ReadReplay = mvr_read;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    button = UI_FindFrame("ViewReplayButton");
    T_NOT_NULL(button);
    if (button) T_STREQ(button->OnClick, "menu_view_replay");
    Cmd_ExecuteString("menu_view_replay");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &viewReplayScreen);
    list = mvr_frame("MapListBox");
    ok = mvr_frame("OKButton");
    note = UI_FindChildFrame(mvr_frame("MapInfoPane"), "ViewReplayNote");
    T_NOT_NULL(list);
    T_NOT_NULL(ok);
    T_NOT_NULL(note);
    if (!list || !ok || !note) {
        mi = saved;
        return;
    }
    uiMapListState_t const *rows = list->MapListControl.State;
    T_ASSERT(rows && rows->count == 2 && rows->selected == 0);
    T_STREQ(rows->items[0].name, "2026-12-12 21.30.00 (2)Rivercross\tRivercross\tAlice, Computer\t12:34");
    T_STREQ(rows->items[1].name, "Old Game"); /* nothing is known of it but its name */
    /* the newest is selected: its players, length and players' lines beside the map */
    T_STREQ(mvr_frame("NumPlayersValue")->Text, "2");
    T_STREQ(mvr_frame("ViewReplayRowLabel0")->Text, "Fixture Game Time:");
    T_STREQ(mvr_frame("ViewReplayRowValue0")->Text, "12:34");
    strftime(when, sizeof(when), "%Y-%m-%d %H:%M", localtime(&date)); /* the player's own time zone */
    T_STREQ(mvr_frame("ViewReplayRowValue1")->Text, when);
    T_STREQ(mvr_frame("ViewReplayPlayers")->Text,
            "Alice, Fixture Human, Fixture Team 1\nComputer, Fixture Orc, Fixture Team 2");
    /* Rivercross is not among the fixture's maps: the pane names the replay's map, and its empty preview says why. The
     * pane is too low for a description, where those words stood unseen. */
    T_STREQ(UI_FindChildFrame(mvr_frame("MapInfoPane"), "MapNameValue")->Text, "Rivercross");
    T_ASSERT(UI_FindChildFrame(mvr_frame("MapInfoPane"), "MapDescValue")->hidden && !note->hidden);
    T_STREQ(note->Text, "Fixture map not found");
    T_ASSERT(!ok->disabled);
    T_STREQ(ok->OnClick, "menu_replay_watch");
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_replay_watch");
    T_STREQ(captured_command, "replay \"2026-12-12 21.30.00 (2)Rivercross\"\n");
    T_STREQ(list->MapListControl.ActivateCommand, "menu_replay_open"); /* a double click watches a replay too */

    /* another version: no rows, and OK cannot watch it */
    Cmd_ExecuteString("menu_replay_select 1");
    T_ASSERT(rows->selected == 1);
    T_ASSERT(ok->disabled);
    T_STREQ(mvr_frame("ViewReplayRowValue0")->Text, " ");
    T_STREQ(note->Text, "Fixture Incompatible Replay!");
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_replay_watch");
    T_STREQ(captured_command, "");

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A damaged file, or one made to do harm, can hold any date. localtime answers NULL for a year it cannot count, and
 * strftime read through it: such a replay ended the game as soon as it was selected, which the newest is on a visit. */
TEST(menu_view_replay, a_date_no_calendar_holds_leaves_its_row_empty) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.ListReplays = mvr_list;
    mi.ReadReplay = mvr_read;
    mvr_date = INT64_MAX;
    Cmd_ExecuteString("menu_view_replay");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &viewReplayScreen);
    Cmd_ExecuteString("menu_replay_select 0"); /* the screen keeps the selection of an earlier visit */
    T_STREQ(mvr_frame("ViewReplayRowValue0")->Text, "12:34"); /* the rest of its header is shown */
    T_STREQ(mvr_frame("ViewReplayRowValue1")->Text, " ");
    T_ASSERT(!mvr_frame("OKButton")->disabled);

    mvr_date = MVR_DATE;
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
