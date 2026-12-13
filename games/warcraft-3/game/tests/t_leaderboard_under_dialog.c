#ifdef BZ_TESTS
/*
 * t_leaderboard_under_dialog.c — a leaderboard with no multiboard beside it while its viewer sees a timer dialog
 * (#521, docs/games/warcraft-3/multiboard-and-texttag.md#boards-and-timer-dialogs).
 *
 * 1.29.2 hangs such a leaderboard from the dialog row: its left edge at the row's left end, its top below the row, its
 * right edge on the board column's edge, without the 0.006 inset it has at its own place (Burbenog TD and Map Tong Hop
 * at 16:9: 7 px further right at 1280 than the board alone). At 16:9 the row stands right of the board column, so the
 * board is squeezed to its title's first letters and its values. Map Tong Hop 49 shows its "zMidouz" leaderboard at 2 s and a "Duel in:" dialog at
 * 10 s; retail then draws the board squeezed below the dialog, and a probe that hid the dialog got the whole board back
 * at the top. A probe that showed the dialog first drew the board squeezed too. We left the board at the top under
 * the dialog, and did not draw one first displayed under a dialog.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);

#define LUD_EPS 0.00001f      // FDF units; float tolerance for offsets summed from a few frames
#define LUD_TD_WIDTH 0.16f    // FDF units; the stub TimerDialog's width
#define LUD_TD_HEIGHT 0.03f   // FDF units; the stub TimerDialog's height
#define LUD_LB_WIDTH 0.17f    // FDF units; the stub leaderboard's width, LeaderBoard.fdf's

/* What lud_bind swaps out, and the stub frames it binds: the fixture data has no LeaderBoard.fdf or TimerDialog.fdf. */
typedef struct {
    FRAMEDEF root, backdrop, title, container, timer;
    LeaderBoard_t leaderboard;
    TimerDialog_t timer_dialog;
    float width;
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    leaderboard_t *lb;
    timerdialog_t *dialogs[2];
} ludWorld_t;

static gtimer_t lud_timers[2];

static void lud_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void lud_unicast(edict_t *ent) { (void)ent; }

/* Client 0 in a started map with a one-row leaderboard for Player(0) and two timer dialogs, none displayed. */
static void lud_bind(ludWorld_t *w) {
    setup_test_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    G_SetClientConnected(&g_edicts[0], true);
    level.started = level.scriptsStarted = true;
    *w = (ludWorld_t){ .root = { .Type = FT_SIMPLEFRAME, .Width = LUD_LB_WIDTH }, .backdrop.Type = FT_BACKDROP,
                      .title.Type = FT_STRING, .container.Type = FT_SIMPLEFRAME,
                      .timer = { .Type = FT_FRAME, .Width = LUD_TD_WIDTH, .Height = LUD_TD_HEIGHT },
                      .leaderboard = hud.leaderboard, .timer_dialog = hud.timer_dialog,
                      .width = hud.leaderboard_width, .write = gi.Write, .unicast = gi.unicast };
    UI_LoadHudCorner();
    hud.leaderboard = (LeaderBoard_t){ .Leaderboard = &w->root, .LeaderboardBackdrop = &w->backdrop,
                                       .LeaderboardTitle = &w->title, .LeaderboardListContainer = &w->container };
    hud.leaderboard_width = LUD_LB_WIDTH;
    hud.timer_dialog.TimerDialog = &w->timer;
    gi.Write = lud_write;
    gi.unicast = lud_unicast;
    T_NOT_NULL(w->lb = G_AllocLeaderboard());
    G_SetPlayerLeaderboard(game.clients[0].ps.number, w->lb);
    FOR_LOOP(i, 2) {
        lud_timers[i] = (gtimer_t){ .remaining = 600u * 1000u * TIMER_TICKS_PER_MS, .running = true };
        T_NOT_NULL(w->dialogs[i] = G_AllocTimerDialog(&lud_timers[i]));
    }
}

static void lud_unbind(ludWorld_t const *w) {
    FOR_LOOP(i, 2) G_FreeTimerDialog(w->dialogs[i]);
    hud.leaderboard = w->leaderboard;
    hud.leaderboard_width = w->width;
    hud.timer_dialog = w->timer_dialog;
    gi.Write = w->write;
    gi.unicast = w->unicast;
}

/* The board at its own place: its right edge in the board column, its own width, no left anchor. */
static void lud_expect_top(ludWorld_t const *w) {
    T_ASSERT(w->root.Points.x[FPP_MAX].used);
    T_ASSERT(w->root.Points.x[FPP_MAX].relativeTo == &hud.boards);
    T_ASSERT(!w->root.Points.x[FPP_MIN].used);
    T_FEQ(w->root.Width, LUD_LB_WIDTH, LUD_EPS);
    T_FEQ(w->root.Points.y[FPP_MIN].offset, -HUD_HERO_SHORTCUT_TOP_Y, LUD_EPS);
}

/* The board hung from a row of `dialogs` dialogs: left at the row's left end, top below it, right edge flush with the
 * board column. */
static void lud_expect_under(ludWorld_t const *w, uint32_t dialogs) {
    float const top = -(HUD_HERO_SHORTCUT_TOP_Y + LUD_TD_HEIGHT + BZ_WC3_HUD_TIMER_DIALOG_STACK_GAP);
    T_ASSERT(w->root.Points.x[FPP_MIN].used);
    T_ASSERT(w->root.Points.x[FPP_MIN].relativeTo == &hud.corner);
    T_FEQ(w->root.Points.x[FPP_MIN].offset, -(HUD_HERO_SHORTCUT_EDGE_X + dialogs * LUD_TD_WIDTH), LUD_EPS);
    T_ASSERT(w->root.Points.x[FPP_MAX].used);
    T_ASSERT(w->root.Points.x[FPP_MAX].relativeTo == &hud.boards);
    T_FEQ(w->root.Points.x[FPP_MAX].offset, 0.0f, LUD_EPS);
    T_FEQ(w->root.Points.y[FPP_MIN].offset, top, LUD_EPS);
}

/* Map Tong Hop's order: the board, then a dialog; the board moves under the row and back when the dialog hides.
 * Nothing forces the board's layer dirty: showing or hiding a dialog has to re-send it. */
TEST(wc3_leaderboard_under_dialog, a_dialog_shown_later_hangs_the_board_below_it) {
    ludWorld_t w;
    lud_bind(&w);
    G_SetLeaderboardDisplayed(w.lb, NULL, true);
    globals.RunFrame();
    globals.RunFrame();
    lud_expect_top(&w);

    G_SetTimerDialogVisible(w.dialogs[0], NULL, true);
    globals.RunFrame();
    lud_expect_under(&w, 1);
    G_SetTimerDialogVisible(w.dialogs[1], NULL, true);
    globals.RunFrame();
    lud_expect_under(&w, 2);

    G_SetTimerDialogVisible(w.dialogs[1], NULL, false);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, false);
    globals.RunFrame();
    lud_expect_top(&w);
    lud_unbind(&w);
}

/* #521's probe 11: the dialog first, then the board, which 1.29.2 draws squeezed below the dialog at once. */
TEST(wc3_leaderboard_under_dialog, a_board_first_displayed_under_a_dialog_draws_below_it) {
    ludWorld_t w;
    lud_bind(&w);
    G_SetTimerDialogVisible(w.dialogs[0], NULL, true);
    globals.RunFrame();
    G_SetLeaderboardDisplayed(w.lb, NULL, true);
    globals.RunFrame();
    globals.RunFrame();
    lud_expect_under(&w, 1);
    lud_unbind(&w);
}
#endif
