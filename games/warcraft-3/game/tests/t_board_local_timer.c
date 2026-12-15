#ifdef BZ_TESTS
#include "t_utils.h"

/* The two local branches of #521, together in one native game. */
static char const blt_script[] =
    "globals\n"
    "  timerdialog td\n"
    "  multiboard mb\n"
    "  leaderboard lb\n"
    "endglobals\n"
    "function ShowTimer takes nothing returns nothing\n"
    "  if GetLocalPlayer() == Player(0) then\n"
    "    call TimerDialogDisplay(td, true)\n"
    "  endif\n"
    "endfunction\n"
    "function ShowMulti takes nothing returns nothing\n"
    "  call MultiboardDisplay(mb, true)\n"
    "endfunction\n"
    "function ShowLeader takes nothing returns nothing\n"
    "  call LeaderboardDisplay(lb, true)\n"
    "endfunction\n"
    "function HideTimer takes nothing returns nothing\n"
    "  if GetLocalPlayer() == Player(0) then\n"
    "    call TimerDialogDisplay(td, false)\n"
    "  endif\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  set td = CreateTimerDialog(CreateTimer())\n"
    "  set mb = CreateMultiboard()\n"
    "  call MultiboardSetRowCount(mb, 1)\n"
    "  call MultiboardSetColumnCount(mb, 1)\n"
    "  set lb = CreateLeaderboard()\n"
    "  call PlayerSetLeaderboard(Player(0), lb)\n"
    "  call PlayerSetLeaderboard(Player(1), lb)\n"
    "  call TimerStart(CreateTimer(), 0.5, false, function ShowTimer)\n"
    "  call TimerStart(CreateTimer(), 1, false, function ShowMulti)\n"
    "  call TimerStart(CreateTimer(), 2, false, function ShowLeader)\n"
    "  call TimerStart(CreateTimer(), 5, false, function HideTimer)\n"
    "endfunction\n";

static void blt_write(pfWriteType_t type, void const *value) { (void)type; (void)value; }
static void blt_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_board_local_timer, only_the_viewer_with_a_dialog_waits_for_both_boards) {
    setup_test_world();
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    gi.Write = blt_write;
    gi.unicast = blt_unicast;
    G_SetClientConnected(&g_edicts[0], true);
    G_SetClientConnected(&g_edicts[1], true);
    T_ASSERT(run_test_jass(blt_script));
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, 3000 / FRAMETIME) globals.RunFrame();
    multiboard_t *mb = &level.multiboards[0];
    leaderboard_t *lb = G_LeaderboardByIndex(0);
    T_NOT_NULL(lb);
    T_ASSERT(G_IsTimerDialogVisible(&level.timer_dialogs[0], G_GetPlayerByNumber(0)));
    T_ASSERT(!G_IsTimerDialogVisible(&level.timer_dialogs[0], G_GetPlayerByNumber(1)));
    T_EQ(mb->displayed_clients & 3u, 3u);
    T_EQ(mb->laid_out_clients & 3u, 2u);
    if (lb) {
        T_EQ(lb->displayed_clients & 3u, 3u);
        T_EQ(lb->laid_out_clients & 3u, 2u);
    }
    FOR_LOOP(i, 3000 / FRAMETIME) globals.RunFrame();
    T_ASSERT(!G_IsTimerDialogVisible(&level.timer_dialogs[0], G_GetPlayerByNumber(0)));
    T_EQ(mb->laid_out_clients & 3u, 3u);
    if (lb) T_EQ(lb->laid_out_clients & 3u, 3u);
    T_EQ(level.boards_below_timer_clients & 3u, 0u);
    G_SetClientConnected(&g_edicts[0], false);
    G_SetClientConnected(&g_edicts[1], false);
    level.started = level.scriptsStarted = false;
    gi.Write = old_write;
    gi.unicast = old_unicast;
    reset_entities();
}
#endif
