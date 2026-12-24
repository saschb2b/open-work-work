#ifdef BZ_TESTS
/* 1.29.2 keeps LeaderBoard.fdf's width whatever the labels say (issue #496): on probe maps the box stayed 0.17 wide
 * for "Player 1" and for a 50-character label alike. The title starts at the FDF's TOPLEFT +0.02 and stays there
 * instead of centring, and a label shows only the first line it would wrap to, its column ending just before the
 * row's value ("This is a really long leaderboard label for width" with 12345 drew "This is a really", then 12345).
 * We sized the board to its widest text and centred the title. The fixture LeaderBoard.fdf is 0.165 wide, so the
 * width is read from the file. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include <string.h>

void setup_test_world(void);

#define LBL_MAX_FRAMES 32 // frames one leaderboard layer writes in these tests
#define LBL_LONG "This is a really long leaderboard label for width" // the probe map's label

static uiFrame_t lbl_frames[LBL_MAX_FRAMES];
static uiLabel_t lbl_labels[LBL_MAX_FRAMES]; /* each text frame's payload, zero for other frames */
static char lbl_texts[LBL_MAX_FRAMES][64];
static uint32_t lbl_count;

static void lbl_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || lbl_count >= LBL_MAX_FRAMES) return;
    lbl_frames[lbl_count] = *frame;
    lbl_labels[lbl_count] = (uiLabel_t){ 0 };
    if ((frame->flags.type == FT_TEXT || frame->flags.type == FT_STRING) && frame->buffer.size == sizeof(uiLabel_t))
        lbl_labels[lbl_count] = *(uiLabel_t const *)frame->buffer.data;
    snprintf(lbl_texts[lbl_count], sizeof(lbl_texts[0]), "%s", frame->text ? frame->text : "");
    lbl_frames[lbl_count++].text = NULL;
}

static void lbl_unicast(edict_t *ent) { (void)ent; }

/* The written frame showing text, or numbered number when text is NULL; LBL_MAX_FRAMES when there is none. */
static uint32_t lbl_find(cstring_t text, uint32_t number) {
    FOR_LOOP(i, lbl_count) if (text ? !strcmp(lbl_texts[i], text) : lbl_frames[i].number == number) return i;
    return LBL_MAX_FRAMES;
}

static void lbl_item(leaderboard_t *board, int32_t player, cstring_t label, int32_t value) {
    struct gleaderboarditem_s *item = &board->items[board->item_count++];
    *item = (struct gleaderboarditem_s){ .player = player, .value = value, .show_label = true, .show_value = true };
    strlcpy(item->label, label, sizeof(item->label));
}

TEST(wc3_leaderboard_layout, keeps_the_fdf_width_left_aligns_the_title_and_cuts_long_labels) {
    LeaderBoard_t old_bind = hud.leaderboard;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    uint32_t root, title, label, value;
    leaderboard_t *board;

    setup_test_world();
    UI_LoadHudCorner();
    UI_LoadHudLeaderboards();
    T_NOT_NULL(hud.leaderboard.Leaderboard);
    T_NOT_NULL(board = G_AllocLeaderboard());
    if (!hud.leaderboard.Leaderboard || !board) return;
    board->displayed_clients = board->laid_out_clients = 1u; /* displayed with no timer dialog: drawn (#485) */
    board->show_label = board->show_names = board->show_values = true;
    strlcpy(board->label, "Sheep Status", sizeof(board->label));
    lbl_item(board, 0, LBL_LONG, 12345);
    lbl_item(board, 1, "x", 1);
    board->size_by_item_count = 2; /* as LeaderboardResizeBJ sets it: without a size no row has room (#2987) */
    G_SetPlayerLeaderboard(0, board);
    lbl_count = 0;
    gi.Write = lbl_write; gi.unicast = lbl_unicast;
    UI_WriteLeaderboard(&g_edicts[0]);
    root = lbl_find(NULL, UI_GetWrittenFrameNumber(hud.leaderboard.Leaderboard));
    gi.Write = old_write; gi.unicast = old_unicast;
    G_SetPlayerLeaderboard(0, NULL);
    G_FreeLeaderboard(board);
    hud.leaderboard = old_bind;

    title = lbl_find("Sheep Status", 0);
    label = lbl_find(LBL_LONG, 0);
    value = lbl_find("12345", 0);
    T_ASSERT(root < lbl_count && title < lbl_count && label < lbl_count && value < lbl_count);
    if (root >= lbl_count || title >= lbl_count || label >= lbl_count || value >= lbl_count) return;
    /* The board is as wide as the file says, not as its text: the client does not measure it. */
    T_FEQ(lbl_frames[root].size.width, 0.165f, 0.0001f);
    T_ASSERT(!(lbl_frames[root].flagsvalue & UIFLAG_SIZE_TO_CONTENT));
    /* The title starts 0.02 in from the board's left edge, left-justified, and keeps one line where it would wrap. */
    T_EQ(lbl_frames[title].points.x[FPP_MIN].relativeTo, lbl_frames[root].number);
    T_EQ(lbl_frames[title].points.x[FPP_MIN].offset, (int16_t)(0.02f * UI_FRAMEPOINT_SCALE));
    T_EQ(lbl_labels[title].textalignx, FONT_JUSTIFYLEFT);
    T_ASSERT(lbl_frames[title].points.x[FPP_MAX].used);
    T_ASSERT(lbl_labels[title].flags & UILABEL_CUT_AT_WRAP);
    /* The value is right-aligned at its own measured width; the label's column ends just left of it and is cut. */
    T_ASSERT(lbl_frames[value].points.x[FPP_MAX].used);
    T_ASSERT(!lbl_frames[value].points.x[FPP_MIN].used);
    T_FEQ(lbl_frames[value].size.width, 0.0f, 0.0001f);
    T_ASSERT(lbl_frames[label].points.x[FPP_MIN].used);
    T_ASSERT(lbl_frames[label].points.x[FPP_MAX].used);
    T_EQ(lbl_frames[label].points.x[FPP_MAX].relativeTo, lbl_frames[value].number);
    T_EQ(lbl_frames[label].points.x[FPP_MAX].targetPos, FPP_MIN);
    T_ASSERT(lbl_frames[label].points.x[FPP_MAX].offset < 0);
    T_ASSERT(lbl_labels[label].flags & UILABEL_CUT_AT_WRAP);
}

#endif
