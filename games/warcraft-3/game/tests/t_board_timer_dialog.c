#ifdef BZ_TESTS
/*
 * t_board_timer_dialog.c — boards and timer dialogs as 1.29.2 draws them together (#485,
 * docs/games/warcraft-3/multiboard-and-texttag.md#boards-and-timer-dialogs): a board first displayed while the viewer
 * sees a timer dialog is not drawn until a dialog the viewer saw is hidden or destroyed; a board drawn before a dialog
 * keeps its place under it; boards laid out again while another dialog still shows hang below the dialog row.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);

#define BTD_EPS 0.00001f       // FDF units; float tolerance for offsets summed from a few frames
#define BTD_TIMER_HEIGHT 0.03f // FDF units; the stub TimerDialog's height, not retail's, so no constant can pass
#define BTD_UNSET 1.0f         // FDF units; a top no layout gives, left in the leaderboard's point to see a write

/* What btd_bind swaps out, and the stub frames it binds: the fixture data has no LeaderBoard.fdf or TimerDialog.fdf. */
typedef struct {
    FRAMEDEF root, backdrop, title, container, timer;
    LeaderBoard_t leaderboard;
    TimerDialog_t timer_dialog;
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    multiboard_t *mb;
    leaderboard_t *lb;
    timerdialog_t *dialogs[2];
} btdWorld_t;

/* The dialogs' timers: file-scope, so a dialog never points into a test frame an assertion left. */
static gtimer_t btd_timers[2];

static void btd_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void btd_unicast(edict_t *ent) { (void)ent; }

/* Client 0 in a started map (an empty script) with a 4 x 2 multiboard, a one-row leaderboard for Player(0) and two timer dialogs, none
 * displayed; the board chrome is bound as UI_LoadHud does per map and layouts go nowhere. */
static void btd_bind(btdWorld_t *w) {
    setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* G_RunFrame runs its VM */
    G_SetClientConnected(&g_edicts[0], true);
    level.started = level.scriptsStarted = true;
    *w = (btdWorld_t){ .root.Type = FT_SIMPLEFRAME, .backdrop.Type = FT_BACKDROP, .title.Type = FT_STRING,
                      .container.Type = FT_SIMPLEFRAME, .timer = { .Type = FT_FRAME, .Height = BTD_TIMER_HEIGHT },
                      .leaderboard = hud.leaderboard, .timer_dialog = hud.timer_dialog,
                      .write = gi.Write, .unicast = gi.unicast };
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
    hud.leaderboard = (LeaderBoard_t){ .Leaderboard = &w->root, .LeaderboardBackdrop = &w->backdrop,
                                       .LeaderboardTitle = &w->title, .LeaderboardListContainer = &w->container };
    hud.timer_dialog.TimerDialog = &w->timer;
    gi.Write = btd_write;
    gi.unicast = btd_unicast;

    T_NOT_NULL(w->mb = G_AllocMultiboard());
    T_ASSERT(G_ResizeMultiboard(w->mb, 4, 2));
    T_NOT_NULL(w->lb = G_AllocLeaderboard());
    G_SetPlayerLeaderboard(game.clients[0].ps.number, w->lb);
    FOR_LOOP(i, 2) {
        btd_timers[i] = (gtimer_t){ .remaining = 600u * 1000u, .running = true };
        T_NOT_NULL(w->dialogs[i] = G_AllocTimerDialog(&btd_timers[i]));
    }
}

static void btd_unbind(btdWorld_t const *w) {
    FOR_LOOP(i, 2) G_FreeTimerDialog(w->dialogs[i]);
    hud.leaderboard = w->leaderboard;
    hud.timer_dialog = w->timer_dialog;
    gi.Write = w->write;
    gi.unicast = w->unicast;
}

static void btd_show_boards(btdWorld_t *w, bool show) {
    G_SetMultiboardDisplayed(w->mb, NULL, show);
    G_SetLeaderboardDisplayed(w->lb, NULL, show);
}

/* Writes client 0's boards; the leaderboard's top below the screen's, BTD_UNSET when it was not drawn. */
static float btd_leaderboard_top(btdWorld_t *w) {
    w->root.SetPoint.y = -BTD_UNSET;
    level.multiboard_dirty_clients = level.leaderboard_dirty_clients = 1u;
    globals.RunFrame();
    return -w->root.SetPoint.y;
}

/* The open board's height: its button square, then the cells' backdrop tucked up into it. */
static float btd_board_height(void) {
    MultiBoard_t const *mb = &hud.multiboard;
    return mb->Multiboard->Height - mb->MultiboardBackdrop->Points.y[FPP_MIN].offset + mb->MultiboardBackdrop->Height;
}

/* The probes' "boards and timer in one call" and "boards after the timer": neither board draws while the dialog
 * shows, and hiding the dialog brings both back at their own place. */
TEST(wc3_board_timer_dialog, boards_displayed_under_a_dialog_wait_for_it_to_hide) {
    btdWorld_t w;
    btd_bind(&w);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, true);
    btd_show_boards(&w, true);
    T_FEQ(UI_MultiboardBottom(&game.clients[0]), 0.0f, BTD_EPS);
    T_FEQ(btd_leaderboard_top(&w), BTD_UNSET, BTD_EPS);

    G_SetTimerDialogVisible(w.dialogs[0], NULL, false);
    T_FEQ(btd_leaderboard_top(&w), HUD_MULTIBOARD_TOP_Y + btd_board_height() + HUD_BOARD_STACK_GAP, BTD_EPS);
    T_FEQ(UI_MultiboardBottom(&game.clients[0]), HUD_MULTIBOARD_TOP_Y + btd_board_height(), BTD_EPS);
    btd_unbind(&w);
}

/* The probe's "boards, then the timer, in one call": retail lays a board out on the frame after its display, by
 * when the dialog shows, so neither board draws until the dialog hides. */
TEST(wc3_board_timer_dialog, a_dialog_shown_in_the_boards_frame_still_hides_them) {
    btdWorld_t w;
    btd_bind(&w);
    btd_show_boards(&w, true);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, true);
    T_FEQ(btd_leaderboard_top(&w), BTD_UNSET, BTD_EPS);
    T_FEQ(UI_MultiboardBottom(&game.clients[0]), 0.0f, BTD_EPS);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, false);
    T_FEQ(btd_leaderboard_top(&w), HUD_MULTIBOARD_TOP_Y + btd_board_height() + HUD_BOARD_STACK_GAP, BTD_EPS);
    btd_unbind(&w);
}

/* Destroying the dialog lays the boards out as hiding it does. */
TEST(wc3_board_timer_dialog, destroying_the_dialog_draws_the_waiting_boards) {
    btdWorld_t w;
    btd_bind(&w);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, true);
    btd_show_boards(&w, true);
    G_FreeTimerDialog(w.dialogs[0]);
    T_FEQ(btd_leaderboard_top(&w), HUD_MULTIBOARD_TOP_Y + btd_board_height() + HUD_BOARD_STACK_GAP, BTD_EPS);
    btd_unbind(&w);
}

/* A dialog shown over boards already drawn leaves them where they are (it overlaps the board in 1.29.2), and so does
 * displaying those boards again, or hiding and redisplaying them, while it shows. */
TEST(wc3_board_timer_dialog, a_later_dialog_overlaps_boards_already_drawn) {
    btdWorld_t w;
    float top, stacked;
    btd_bind(&w);
    btd_show_boards(&w, true);
    top = btd_leaderboard_top(&w); /* the frame that lays them out */
    /* Read after that layout sized the board's frames for this board: read before it, the height was the FDF's or
     * whatever board the test before laid out, so the test passed or failed by the order it ran in. */
    stacked = HUD_MULTIBOARD_TOP_Y + btd_board_height() + HUD_BOARD_STACK_GAP;
    T_FEQ(top, stacked, BTD_EPS);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, true);
    T_FEQ(btd_leaderboard_top(&w), stacked, BTD_EPS);
    btd_show_boards(&w, true);
    T_FEQ(btd_leaderboard_top(&w), stacked, BTD_EPS);
    btd_show_boards(&w, false);
    btd_show_boards(&w, true);
    T_FEQ(btd_leaderboard_top(&w), stacked, BTD_EPS);
    btd_unbind(&w);
}

/* A new board object is laid out on its own first display: replacing a drawn multiboard while a dialog shows leaves
 * the new one undrawn too. */
TEST(wc3_board_timer_dialog, a_new_board_under_a_dialog_waits_although_the_old_one_drew) {
    multiboard_t *next;
    btdWorld_t w;
    btd_bind(&w);
    G_SetMultiboardDisplayed(w.mb, NULL, true);
    globals.RunFrame();
    T_ASSERT(UI_MultiboardBottom(&game.clients[0]) > HUD_MULTIBOARD_TOP_Y);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, true);
    T_NOT_NULL(next = G_AllocMultiboard());
    T_ASSERT(G_ResizeMultiboard(next, 1, 1));
    G_SetMultiboardDisplayed(next, NULL, true);
    globals.RunFrame();
    T_FEQ(UI_MultiboardBottom(&game.clients[0]), 0.0f, BTD_EPS);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, false);
    T_ASSERT(UI_MultiboardBottom(&game.clients[0]) > HUD_MULTIBOARD_TOP_Y);
    G_FreeMultiboard(next);
    btd_unbind(&w);
}

/* Two dialogs, boards displayed under them, then one hidden: the boards draw below the dialog row still showing, and
 * move up to their own place once the last dialog goes. */
TEST(wc3_board_timer_dialog, boards_laid_out_while_a_dialog_still_shows_hang_below_it) {
    btdWorld_t w;
    float row;
    btd_bind(&w);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, true);
    G_SetTimerDialogVisible(w.dialogs[1], NULL, true);
    btd_show_boards(&w, true);
    T_FEQ(btd_leaderboard_top(&w), BTD_UNSET, BTD_EPS);

    G_SetTimerDialogVisible(w.dialogs[0], NULL, false);
    row = UI_TimerDialogLeaderboardOffset(game.clients[0].ps.number);
    T_ASSERT(row >= BTD_TIMER_HEIGHT);
    btd_leaderboard_top(&w);
    T_FEQ(UI_MultiboardBottom(&game.clients[0]), HUD_HERO_SHORTCUT_TOP_Y + row + btd_board_height(), BTD_EPS);

    G_FreeTimerDialog(w.dialogs[1]);
    btd_leaderboard_top(&w);
    T_FEQ(UI_MultiboardBottom(&game.clients[0]), HUD_MULTIBOARD_TOP_Y + btd_board_height(), BTD_EPS);
    btd_unbind(&w);
}

/* A leaderboard alone keeps the stock top beside a dialog shown after it. */
TEST(wc3_board_timer_dialog, a_leaderboard_alone_keeps_the_stock_top_under_a_later_dialog) {
    btdWorld_t w;
    btd_bind(&w);
    G_SetLeaderboardDisplayed(w.lb, NULL, true);
    globals.RunFrame();
    G_SetTimerDialogVisible(w.dialogs[0], NULL, true);
    T_FEQ(btd_leaderboard_top(&w), HUD_HERO_SHORTCUT_TOP_Y, BTD_EPS);
    btd_unbind(&w);
}

/* A waiting multiboard, a leaderboard laid out for client 1 and client 0's boards below the dialog row survive a
 * save: each mask comes back as written, not as "displayed means drawn". */
TEST(wc3_save, board_layout_round_trips) {
    PATHSTR filename;
    multiboard_t *mb;
    leaderboard_t *lb;
    strlcpy(filename, Test_TempPath("wc3-board-layout-save.bin"), sizeof(filename));
    setup_test_world();
    T_NOT_NULL(mb = G_AllocMultiboard());
    T_NOT_NULL(lb = G_AllocLeaderboard());
    if (!mb || !lb) return;
    mb->displayed_clients = 3u, mb->laid_out_clients = 2u;
    lb->displayed_clients = 2u, lb->laid_out_clients = 2u;
    level.boards_below_timer_clients = 1u;
    T_ASSERT(WriteGame(filename));
    mb->laid_out_clients = lb->laid_out_clients = level.boards_below_timer_clients = 0;
    T_ASSERT(ReadGame(filename));
    T_EQ(level.multiboards[0].displayed_clients, 3u);
    T_EQ(level.multiboards[0].laid_out_clients, 2u);
    T_NOT_NULL(lb = G_LeaderboardByIndex(0));
    if (lb) T_EQ(lb->laid_out_clients, 2u);
    T_EQ(level.boards_below_timer_clients, 1u);
}
#endif
