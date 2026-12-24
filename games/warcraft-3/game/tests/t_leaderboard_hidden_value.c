#ifdef BZ_TESTS
/* Sheep Tag 8.0 hides every row's value (LeaderboardSetPlayerItemStyleBJ true, false, false) and its board hangs from
 * the timer dialog row at 16:9, about 0.0365 UI wide (#521). 1.29.2 still draws each label, cut at about 0.0057 from
 * the board's right edge ("She", "Wo", "Spi", "Wo"): LeaderBoard.fdf's 0.005 backdrop inset. We ended the label where
 * the hidden value would start, 0.0216 in, which left it no width, so the rows were blank. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include <string.h>

void setup_test_world(void);

#define LBH_MAX_FRAMES 32 // frames one leaderboard layer writes in these tests

static uiFrame_t lbh_frames[LBH_MAX_FRAMES];
static char lbh_texts[LBH_MAX_FRAMES][64];
static uint32_t lbh_count;

static void lbh_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || lbh_count >= LBH_MAX_FRAMES) return;
    lbh_frames[lbh_count] = *frame;
    snprintf(lbh_texts[lbh_count], sizeof(lbh_texts[0]), "%s", frame->text ? frame->text : "");
    lbh_frames[lbh_count++].text = NULL;
}

static void lbh_unicast(edict_t *ent) { (void)ent; }

static uint32_t lbh_find(cstring_t text) {
    FOR_LOOP(i, lbh_count) if (!strcmp(lbh_texts[i], text)) return i;
    return LBH_MAX_FRAMES;
}

/* Writes a board whose one row is "Sheep: 1" with value 7; hide_row hides the row's value, else the board's. */
static void lbh_write_board(bool hide_row) {
    LeaderBoard_t old_bind = hud.leaderboard;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    leaderboard_t *board;
    struct gleaderboarditem_s *item;

    setup_test_world();
    UI_LoadHudCorner();
    UI_LoadHudLeaderboards();
    T_NOT_NULL(board = G_AllocLeaderboard());
    if (!board) return;
    board->displayed_clients = board->laid_out_clients = 1u;
    board->show_label = board->show_names = true;
    board->show_values = hide_row;
    strlcpy(board->label, "Sheep Status", sizeof(board->label));
    item = &board->items[board->item_count++];
    *item = (struct gleaderboarditem_s){ .player = PLAYER_NEUTRAL_AGGRESSIVE, .value = 7, .show_label = true,
                                         .show_value = !hide_row };
    strlcpy(item->label, "Sheep: 1", sizeof(item->label));
    board->size_by_item_count = 1; /* room for the row, as LeaderboardResizeBJ makes it */
    G_SetPlayerLeaderboard(0, board);
    lbh_count = 0;
    gi.Write = lbh_write; gi.unicast = lbh_unicast;
    UI_WriteLeaderboard(&g_edicts[0]);
    gi.Write = old_write; gi.unicast = old_unicast;
    G_SetPlayerLeaderboard(0, NULL);
    G_FreeLeaderboard(board);
    hud.leaderboard = old_bind;
}

static void lbh_check_label_reaches_the_inset(void) {
    uint32_t const label = lbh_find("Sheep: 1");
    T_ASSERT(label < lbh_count);
    T_EQ(lbh_find("7"), LBH_MAX_FRAMES); /* the hidden value is not drawn */
    if (label >= lbh_count) return;
    T_ASSERT(lbh_frames[label].points.x[FPP_MAX].used);
    T_EQ(lbh_frames[label].points.x[FPP_MAX].relativeTo, UI_PARENT);
    T_EQ(lbh_frames[label].points.x[FPP_MAX].targetPos, FPP_MAX);
    T_EQ(lbh_frames[label].points.x[FPP_MAX].offset, (int16_t)(-0.005f * UI_FRAMEPOINT_SCALE));
}

TEST(wc3_leaderboard_hidden_value, a_row_with_its_value_hidden_cuts_its_label_at_the_backdrop_inset) {
    lbh_write_board(true);
    lbh_check_label_reaches_the_inset();
}

TEST(wc3_leaderboard_hidden_value, a_board_with_values_hidden_cuts_its_labels_at_the_backdrop_inset) {
    lbh_write_board(false);
    lbh_check_label_reaches_the_inset();
}
#endif
