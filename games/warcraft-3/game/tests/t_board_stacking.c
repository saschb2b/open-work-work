#ifdef BZ_TESTS
/*
 * t_board_stacking.c — which of a multiboard and the timer dialogs draws on top where they overlap.
 *
 * 1.29.2 stacks them in the order the map created them, the later one on top
 * (docs/games/warcraft-3/multiboard-and-texttag.md#boards-and-timer-dialogs): Tree Tag 6.94 creates its "Status"
 * board at start and its "Time left" dialog two seconds later, and retail draws the dialog over the board's right
 * columns; a probe map that created the dialog first and the board later drew the board over the dialog. We always drew
 * the multiboard's layer over the timer dialogs' one. The client draws the game layers in index order, so the layer a
 * frame's message names is its stacking.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include <string.h>

void setup_test_world(void);

#define BST_MAX_TEXTS 64 // text frames one write pass captures

/* svc_layout capture: the layer byte after each svc_layout, then the texts written into that message. */
static char bst_texts[BST_MAX_TEXTS][32];
static int32_t bst_text_layers[BST_MAX_TEXTS];
static uint32_t bst_text_count, bst_layouts;
static int32_t bst_layer;
static bool bst_layer_pending;
static gtimer_t bst_timer;

static void bst_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type == PF_BYTE && data) {
        int32_t const value = *(int32_t const *)data;
        if (bst_layer_pending) bst_layer = value, bst_layouts++;
        bst_layer_pending = !bst_layer_pending && value == svc_layout;
        return;
    }
    if (type != PF_UIFRAME || !frame || bst_text_count >= BST_MAX_TEXTS || !frame->text) return;
    if (frame->flags.type != FT_STRING && frame->flags.type != FT_TEXT) return;
    bst_text_layers[bst_text_count] = bst_layer;
    snprintf(bst_texts[bst_text_count++], sizeof(bst_texts[0]), "%s", frame->text);
}

static void bst_unicast(edict_t *ent) { (void)ent; }

static void bst_reset(void) {
    bst_text_count = bst_layouts = 0;
    bst_layer = -1;
    bst_layer_pending = false;
}

/* The layer the last message carrying `text` named, -1 when none did. */
static int32_t bst_layer_of(cstring_t text) {
    int32_t layer = -1;
    FOR_LOOP(i, bst_text_count) if (!strcmp(bst_texts[i], text)) layer = bst_text_layers[i];
    return layer;
}

typedef struct {
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    TimerDialog_t binding;
} bstSaved_t;

/* Client 0 in a world with the fixture TimerDialog.fdf and MultiBoard.fdf bound as UI_LoadHud does per map. */
static bstSaved_t bst_install(void) {
    bstSaved_t saved = { gi.Write, gi.unicast, hud.timer_dialog };
    setup_test_world();
    G_SetClientConnected(&g_edicts[0], true);
    UI_LoadHudCorner();
    UI_LoadHudTimerDialogs();
    UI_LoadHudMultiboard();
    bst_reset();
    gi.Write = bst_write;
    gi.unicast = bst_unicast;
    return saved;
}

static void bst_restore(bstSaved_t saved) {
    gi.Write = saved.write;
    gi.unicast = saved.unicast;
    hud.timer_dialog = saved.binding;
    FOR_LOOP(i, MAX_TIMERDIALOGS) G_FreeTimerDialog(&level.timer_dialogs[i]);
    FOR_LOOP(i, MAX_MULTIBOARDS) G_FreeMultiboard(&level.multiboards[i]);
    level.timer_dialog_dirty_clients = level.multiboard_dirty_clients = 0;
}

/* The "Time left" dialog for every player, not displayed yet. */
static timerdialog_t *bst_dialog(void) {
    timerdialog_t *dialog;
    bst_timer = (gtimer_t){ .remaining = 1800u * 1000u * TIMER_TICKS_PER_MS, .running = true };
    if (!(dialog = G_AllocTimerDialog(&bst_timer))) return NULL;
    dialog->title_set = true;
    strlcpy(dialog->title, "Time left", sizeof(dialog->title));
    return dialog;
}

/* A one-row "Status" board displayed for every player and laid out as G_RunFrame's pass does with no dialog up. */
static multiboard_t *bst_board(void) {
    multiboard_t *board = G_AllocMultiboard();
    if (!board || !G_ResizeMultiboard(board, 1, 2)) return NULL;
    strlcpy(board->title, "Status", sizeof(board->title));
    G_SetMultiboardDisplayed(board, NULL, true);
    G_LayOutDisplayedBoards();
    return board;
}

/* G_RunFrame's HUD passes for the dirty boards and dialogs. */
static void bst_update(void) {
    G_UpdateTimerDialogs();
    G_UpdateMultiboards();
}

TEST(wc3_board_stacking, a_timer_dialog_created_after_the_board_draws_over_it) {
    bstSaved_t saved = bst_install();
    timerdialog_t *dialog;

    T_NOT_NULL(bst_board()); /* Tree Tag: the Status board at start */
    bst_update();
    T_NOT_NULL(dialog = bst_dialog()); /* then CreateTimerDialogBJ, which displays it */
    G_SetTimerDialogVisible(dialog, NULL, true);
    bst_update();

    T_NE(bst_layer_of("Time left"), -1);
    T_NE(bst_layer_of("Status"), -1);
    T_ASSERT(bst_layer_of("Time left") > bst_layer_of("Status"));
    bst_restore(saved);
}

TEST(wc3_board_stacking, a_board_created_after_the_timer_dialog_draws_over_it) {
    bstSaved_t saved = bst_install();
    timerdialog_t *dialog;

    T_NOT_NULL(dialog = bst_dialog()); /* created first, displayed only after the board */
    T_NOT_NULL(bst_board());
    bst_update();
    G_SetTimerDialogVisible(dialog, NULL, true);
    bst_update();

    T_NE(bst_layer_of("Time left"), -1);
    T_NE(bst_layer_of("Status"), -1);
    T_ASSERT(bst_layer_of("Status") > bst_layer_of("Time left"));
    bst_restore(saved);
}

/* The two trade layers when a newer dialog shows over a board already drawn, and back when it goes: each trade sends
 * both, so no layer keeps a stale copy of the other's frames. */
TEST(wc3_board_stacking, trading_layers_rewrites_both_and_trades_back_when_the_dialog_goes) {
    bstSaved_t saved = bst_install();
    timerdialog_t *dialog;
    int32_t board_alone;

    T_NOT_NULL(bst_board());
    bst_update();
    board_alone = bst_layer_of("Status");
    T_NOT_NULL(dialog = bst_dialog());
    G_SetTimerDialogVisible(dialog, NULL, true);
    bst_reset();
    G_UpdateTimerDialogs(); /* only the dialog is dirty */
    T_EQ(bst_layouts, 2u);
    T_EQ(bst_layer_of("Time left"), board_alone);
    T_NE(bst_layer_of("Status"), -1);
    T_ASSERT(bst_layer_of("Status") < board_alone);

    G_SetTimerDialogVisible(dialog, NULL, false);
    bst_reset();
    G_UpdateTimerDialogs();
    T_EQ(bst_layer_of("Status"), board_alone);
    T_EQ(bst_layouts, 2u); /* the board back in its layer and the dialogs' layer cleared */
    bst_restore(saved);
}
#endif
