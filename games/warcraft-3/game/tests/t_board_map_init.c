#ifdef BZ_TESTS
/*
 * t_board_map_init.c — 1.29.2 never shows a timer dialog, leaderboard or multiboard that the map displays while its
 * main() runs (docs/games/warcraft-3/leaderboards.md#map-initialization): probe maps that call CreateTimerDialogBJ,
 * CreateLeaderboardBJ or CreateMultiboardBJ in main() show nothing; the same calls from a timer show the board.
 * We showed all three, so Legion TD's "Game starts in" timer and many maps' init boards appeared where retail has none.
 */
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

/* main() runs once from run_test_jass and again from the frame's G_StartScripts; the second run is the map's. It
 * makes one board of each kind and displays it; a 1 s timer displays the same three again. */
static char const bmi_script[] =
    "globals\n"
    "  integer calls = 0\n"
    "  timerdialog td = null\n"
    "  leaderboard lb = null\n"
    "  multiboard mb = null\n"
    "endglobals\n"
    "function Show takes nothing returns nothing\n"
    "  call TimerDialogDisplay(td, true)\n"
    "  call LeaderboardDisplay(lb, true)\n"
    "  call MultiboardDisplay(mb, true)\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set calls = calls + 1\n"
    "  if calls == 2 then\n"
    "    set td = CreateTimerDialog(CreateTimer())\n"
    "    set lb = CreateLeaderboard()\n"
    "    set mb = CreateMultiboard()\n"
    "    call MultiboardSetRowCount(mb, 1)\n"
    "    call MultiboardSetColumnCount(mb, 1)\n"
    "    call PlayerSetLeaderboard(Player(0), lb)\n"
    "    call LeaderboardAddItem(lb, \"P0\", 7, Player(0))\n"
    "    call Show()\n"
    "    call TimerStart(CreateTimer(), 1.0, false, function Show)\n"
    "  endif\n"
    "endfunction\n";

static void bmi_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void bmi_unicast(edict_t *ent) { (void)ent; }

/* The first timer dialog and multiboard in use: the only ones the script makes. */
static timerdialog_t *bmi_dialog(void) {
    FOR_LOOP(i, MAX_TIMERDIALOGS) if (level.timer_dialogs[i].inuse) return &level.timer_dialogs[i];
    return NULL;
}
static multiboard_t *bmi_multiboard(void) {
    FOR_LOOP(i, MAX_MULTIBOARDS) if (level.multiboards[i].inuse) return &level.multiboards[i];
    return NULL;
}

TEST(wc3_board_map_init, boards_displayed_in_main_stay_hidden_and_later_ones_show) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*unicast)(edict_t *) = gi.unicast;
    player_t *p0;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(bmi_script));
    G_SetClientConnected(&g_edicts[0], true);
    p0 = G_GetPlayerByNumber(0);
    gi.Write = bmi_write;
    gi.unicast = bmi_unicast;
    level.started = true;
    level.scriptsStarted = false;
    globals.RunFrame();

    T_ASSERT(level.scriptsStarted);
    T_NOT_NULL(bmi_dialog());
    T_NOT_NULL(bmi_multiboard());
    T_NOT_NULL(G_LeaderboardByIndex(0));
    /* Displayed from main(): hidden, as 1.29.2 leaves them. */
    T_ASSERT(!G_IsTimerDialogVisible(bmi_dialog(), p0));
    T_ASSERT(!G_IsLeaderboardDisplayed(G_LeaderboardByIndex(0), p0));
    T_ASSERT(!G_IsMultiboardDisplayed(bmi_multiboard(), p0));
    /* Displayed again by the 1 s timer, after main(): shown. */
    FOR_LOOP(frame, 1000 / FRAMETIME + 2) globals.RunFrame();
    T_ASSERT(G_IsTimerDialogVisible(bmi_dialog(), p0));
    T_ASSERT(G_IsLeaderboardDisplayed(G_LeaderboardByIndex(0), p0));
    T_ASSERT(G_IsMultiboardDisplayed(bmi_multiboard(), p0));

    gi.Write = write;
    gi.unicast = unicast;
    G_SetClientConnected(&g_edicts[0], false);
    level.started = level.scriptsStarted = false;
    reset_entities();
}

#endif
