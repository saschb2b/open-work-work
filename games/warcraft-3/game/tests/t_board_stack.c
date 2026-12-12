#ifdef BZ_TESTS
/*
 * t_board_stack.c — the top-right board column as 1.29.2 draws it (#466,
 * docs/games/warcraft-3/multiboard-and-texttag.md#hud): the multiboard hangs right under the resource bar, a shown
 * leaderboard drops below it by the board's height whichever was displayed first, a timer dialog in the same column
 * pushes both down, and the column follows the resource bar to the screen's edge in the Modern HUD.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);

#define BS_EPS 0.00001f       // FDF units; float tolerance for offsets summed from a few frames
#define BS_TIMER_HEIGHT 0.03f // FDF units; the stub TimerDialog's height, not retail's, so no constant can pass

/* A 4 x 2 multiboard and a one-row leaderboard for Player(0), the leaderboard displayed first. */
#define BS_SCRIPT(display_mb, extra) \
    "function main takes nothing returns nothing\n" \
    "  local multiboard mb = CreateMultiboard()\n" \
    "  local leaderboard lb = CreateLeaderboard()\n" \
    "  call MultiboardSetRowCount(mb, 4)\n" \
    "  call MultiboardSetColumnCount(mb, 2)\n" \
    "  call MultiboardSetTitleText(mb, \"Stack\")\n" \
    "  call PlayerSetLeaderboard(Player(0), lb)\n" \
    "  call LeaderboardAddItem(lb, \"P0\", 7, Player(0))\n" \
    "  call LeaderboardDisplay(lb, true)\n" \
    "  call MultiboardDisplay(mb, " display_mb ")\n" \
    extra \
    "endfunction\n"

/* What bs_bind swaps out, and the stub frames it binds: the fixture data has no LeaderBoard.fdf or TimerDialog.fdf. */
typedef struct {
    FRAMEDEF root, backdrop, title, container, timer;
    LeaderBoard_t leaderboard;
    TimerDialog_t timer_dialog;
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
} bsSaved_t;

static void bs_write(pfWriteType_t type, void const *data) { (void)type; (void)data; }
static void bs_unicast(edict_t *ent) { (void)ent; }

/* Runs `script`, connects client 0 and binds the board chrome as UI_LoadHud does per map; layouts go nowhere. */
static void bs_bind(bsSaved_t *s, cstring_t script) {
    setup_test_world();
    T_ASSERT(run_test_jass(script));
    G_SetClientConnected(&g_edicts[0], true);
    level.started = level.scriptsStarted = true;
    *s = (bsSaved_t){ .root.Type = FT_SIMPLEFRAME, .backdrop.Type = FT_BACKDROP, .title.Type = FT_STRING,
                      .container.Type = FT_SIMPLEFRAME, .timer = { .Type = FT_FRAME, .Height = BS_TIMER_HEIGHT },
                      .leaderboard = hud.leaderboard, .timer_dialog = hud.timer_dialog,
                      .write = gi.Write, .unicast = gi.unicast };
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
    hud.leaderboard = (LeaderBoard_t){ .Leaderboard = &s->root, .LeaderboardBackdrop = &s->backdrop,
                                       .LeaderboardTitle = &s->title, .LeaderboardListContainer = &s->container };
    hud.timer_dialog.TimerDialog = &s->timer;
    gi.Write = bs_write;
    gi.unicast = bs_unicast;
}

static void bs_unbind(bsSaved_t const *s) {
    hud.leaderboard = s->leaderboard;
    hud.timer_dialog = s->timer_dialog;
    gi.Write = s->write;
    gi.unicast = s->unicast;
}

/* A frame's top below the screen's, from the TOPRIGHT point the HUD last gave it on the board column. */
static float bs_top(frameDef_t const *frame) {
    T_ASSERT(frame->SetPoint.relativeTo == &hud.boards);
    return -frame->SetPoint.y;
}

/* The open board's height: its button square, then the cells' backdrop tucked up into it. */
static float bs_board_height(void) {
    MultiBoard_t const *mb = &hud.multiboard;
    return mb->Multiboard->Height - mb->MultiboardBackdrop->Points.y[FPP_MIN].offset + mb->MultiboardBackdrop->Height;
}

TEST(wc3_board_stack, multiboard_hangs_under_the_resource_bar_and_the_leaderboard_below_it) {
    bsSaved_t s;
    bs_bind(&s, BS_SCRIPT("true", ""));
    T_NOT_NULL(hud.multiboard.Multiboard);
    globals.RunFrame();
    T_FEQ(bs_top(hud.multiboard.Multiboard), HUD_MULTIBOARD_TOP_Y, BS_EPS);
    T_FEQ(hud.multiboard.Multiboard->SetPoint.x, 0.0f, BS_EPS); /* flush with the resource bar's right edge */
    T_ASSERT(bs_board_height() > hud.multiboard.Multiboard->Height);
    /* Displayed first, the leaderboard still hangs below the board. */
    T_FEQ(bs_top(&s.root), HUD_MULTIBOARD_TOP_Y + bs_board_height() + HUD_BOARD_STACK_GAP, BS_EPS);
    T_FEQ(UI_MultiboardBottom(&game.clients[0]), HUD_MULTIBOARD_TOP_Y + bs_board_height(), BS_EPS);
    bs_unbind(&s);
}

TEST(wc3_board_stack, leaderboard_alone_keeps_the_stock_top) {
    bsSaved_t s;
    bs_bind(&s, BS_SCRIPT("false", ""));
    globals.RunFrame();
    T_FEQ(UI_MultiboardBottom(&game.clients[0]), 0.0f, BS_EPS);
    T_FEQ(bs_top(&s.root), HUD_HERO_SHORTCUT_TOP_Y, BS_EPS);
    bs_unbind(&s);
}

/* Folding the board moves the leaderboard up in the same frame through the scheduler; rewriting a board of the same
 * height leaves the leaderboard's layer alone. */
TEST(wc3_board_stack, leaderboard_follows_the_board_height_in_the_same_frame) {
    cstring_t click[] = { "multiboard_minimize" };
    bsSaved_t s;
    bs_bind(&s, BS_SCRIPT("true", ""));
    globals.RunFrame();

    level.multiboard_dirty_clients |= 1u;
    level.leaderboard_dirty_clients = 0;
    G_UpdateMultiboards();
    T_EQ(level.leaderboard_dirty_clients & 1u, 0u);

    globals.ClientCommand(&g_edicts[0], 1, click);
    globals.RunFrame();
    T_EQ(level.leaderboard_dirty_clients & 1u, 0u);
    T_FEQ(bs_top(&s.root), HUD_MULTIBOARD_TOP_Y + hud.multiboard.Multiboard->Height + HUD_BOARD_STACK_GAP, BS_EPS);
    bs_unbind(&s);
}

TEST(wc3_board_stack, timer_dialog_pushes_the_board_column_down) {
    bsSaved_t s;
    float timer, top;
    bs_bind(&s, BS_SCRIPT("true", "  call TimerDialogDisplay(CreateTimerDialog(CreateTimer()), true)\n"));
    globals.RunFrame();
    timer = UI_TimerDialogLeaderboardOffset(game.clients[0].ps.number);
    T_ASSERT(timer >= BS_TIMER_HEIGHT);
    top = bs_top(hud.multiboard.Multiboard);
    T_FEQ(top, HUD_HERO_SHORTCUT_TOP_Y + timer, BS_EPS);
    T_FEQ(bs_top(&s.root), top + bs_board_height() + HUD_BOARD_STACK_GAP, BS_EPS);
    bs_unbind(&s);
}

/* The Modern HUD pins the resource bar to the screen's edge, and the board column follows it there; Classic puts it
 * back on the 4:3 HUD. The client-side geometry is test_hud_multiboard.c's. */
TEST(wc3_board_stack, modern_hud_moves_the_board_column_to_the_screen_edge) {
    cstring_t modern[] = { "ui_hud", "1" }, classic[] = { "ui_hud", "0" };
    bsSaved_t s;
    bs_bind(&s, BS_SCRIPT("true", ""));
    globals.RunFrame();
    T_EQ(hud.boards.ui_flags & UIFLAG_EXTEND_WIDESCREEN_X, 0u);

    level.multiboard_dirty_clients = level.leaderboard_dirty_clients = 0;
    globals.ClientCommand(&g_edicts[0], 2, modern);
    T_ASSERT(level.multiboard_dirty_clients & 1u);
    T_ASSERT(level.leaderboard_dirty_clients & 1u);
    globals.RunFrame();
    T_ASSERT(hud.boards.ui_flags & UIFLAG_EXTEND_WIDESCREEN_X);

    globals.ClientCommand(&g_edicts[0], 2, classic);
    globals.RunFrame();
    T_EQ(hud.boards.ui_flags & UIFLAG_EXTEND_WIDESCREEN_X, 0u);
    bs_unbind(&s);
}
#endif
