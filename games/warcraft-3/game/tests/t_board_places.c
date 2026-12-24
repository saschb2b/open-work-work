#ifdef BZ_TESTS
/* Where 1.29.2 puts the parts of the leaderboard and the multiboard, measured on scenes of both games at 1600x1200,
 * 2000 px a UI unit (#2987, docs/games/warcraft-3/multiboard-and-texttag.md#hud and leaderboards.md):
 *  - a multiboard's gold borders stand its cells + 4 px a column + 20 px apart, and a cell of 0.03 steps 62 px;
 *  - a cell's text stands 0.005 right of its icon, and the rows of both boards have MiscUI.txt's LeaderBoard height;
 *  - a leaderboard is 0.036 + 0.013 tall for each row of LeaderboardSetSizeByItemCount, whatever it holds, and draws
 *    the rows that fit: with a title as many as the size, without one more. Never given a size it is one of size 0;
 *  - alone its right edge is 0.005 in from the board column's, under a multiboard the two are in one line.
 * Ours gave the multiboard one margin for any number of columns, stepped the cells without the gap, drew the rows in
 * the title's font and fitted the leaderboard to its items. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

#define BPL_MAX_FRAMES 64 // frames one board layer writes here; an 8 x 1 multiboard with icons is 22
#define BPL_EPS 0.00007f  // UI units; two int16 steps of UI_FRAMEPOINT_SCALE, which truncates frame offsets
#define BPL_ROW_FONT 10   // font size; the fixture's MiscUI.txt [FontHeights] LeaderBoard=0.010

/* One written frame, its offsets in UI units; the strip's text padding and least width where it is sized to text, a
 * text's shadow offset as an FDF gives it. */
typedef struct {
    char text[32];
    uint32_t type, font;
    float left, right, top, height, pad, least, shadow_x, shadow_y;
    color32_t shadow;
} bplFrame_t;

static bplFrame_t bpl_frames[BPL_MAX_FRAMES];
static uint32_t bpl_count;

static float bpl_units(int16_t offset) { return offset / (float)UI_FRAMEPOINT_SCALE; }

static void bpl_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || bpl_count == BPL_MAX_FRAMES) return;
    bplFrame_t *out = &bpl_frames[bpl_count++];
    *out = (bplFrame_t){ .type = frame->flags.type, .height = frame->size.height,
                         .left = bpl_units(frame->points.x[FPP_MIN].offset),
                         .right = bpl_units(frame->points.x[FPP_MAX].offset),
                         .top = fabsf(bpl_units(frame->points.y[FPP_MIN].offset)) };
    snprintf(out->text, sizeof(out->text), "%s", frame->text ? frame->text : "");
    if (frame->flagsvalue & UIFLAG_SIZE_TO_CONTENT && frame->flags.type == FT_FRAME)
        out->pad = ((uiNameTag_t const *)frame->buffer.data)->padding_x,
        out->least = ((uiNameTag_t const *)frame->buffer.data)->min_width;
    if (frame->flags.type != FT_STRING || frame->buffer.size != sizeof(uiLabel_t)) return;
    uiLabel_t const *label = frame->buffer.data;
    out->font = label->font, out->shadow = label->shadow;
    out->shadow_x = bpl_units(label->shadowx), out->shadow_y = bpl_units(label->shadowy);
}

static void bpl_unicast(edict_t *ent) { (void)ent; }

/* Each font size its own index, so that a frame's font tells its size. */
static int bpl_font(cstring_t name, uint32_t size) { (void)name; return (int)size; }

static bplFrame_t const *bpl_find(cstring_t text) {
    FOR_LOOP(i, bpl_count) if (!strcmp(bpl_frames[i].text, text)) return &bpl_frames[i];
    return NULL;
}

/* The strip frame that carries the multiboard's width. */
static bplFrame_t const *bpl_strip(void) {
    FOR_LOOP(i, bpl_count) if (bpl_frames[i].pad > 0.0f) return &bpl_frames[i];
    return NULL;
}

static void bpl_begin(void) {
    setup_test_world();
    G_ClearMultiboardRegistry();
    G_SetClientConnected(&g_edicts[0], true);
    UI_ResetHud();
    game_test_media.FontIndex = bpl_font;
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
    UI_LoadHudLeaderboards();
}

static void bpl_end(int (*font)(cstring_t, uint32_t)) {
    game_test_media.FontIndex = font;
    G_ClearMultiboardRegistry();
    UI_ResetHud();
}

/* Player 0's board layer as `writer` sends it, into bpl_frames. */
static void bpl_capture(void (*writer)(edict_t *)) {
    void (*write)(pfWriteType_t, void const *) = gi.Write;
    void (*unicast)(edict_t *) = gi.unicast;
    bpl_count = 0;
    gi.Write = bpl_write, gi.unicast = bpl_unicast;
    writer(&g_edicts[0]);
    gi.Write = write, gi.unicast = unicast;
}

/* A shown multiboard of one row with "c0", "c1"... in its cells, each beside an icon when asked. */
static multiboard_t *bpl_table(uint32_t columns, bool icons) {
    multiboard_t *board = G_AllocMultiboard();
    strlcpy(board->title, "T", sizeof(board->title));
    G_MultiboardSetRowCount(board, 1);
    G_MultiboardSetColumnCount(board, (int32_t)columns);
    FOR_LOOP(c, columns) {
        struct gmultiboardcell_s *cell = G_MultiboardCell(board, 0, (int32_t)c);
        cell->show_value = true, cell->show_icon = icons;
        snprintf(cell->value, sizeof(cell->value), "c%u", (unsigned)c);
    }
    G_SetMultiboardDisplayed(board, NULL, true);
    G_LayOutDisplayedBoards();
    return board;
}

TEST(wc3_board_places, a_multiboard_grows_by_its_cells_and_0_002_a_column) {
    uint32_t const columns[] = { 1, 3, 8 };
    int (*font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    FOR_LOOP(i, sizeof(columns) / sizeof(columns[0])) {
        bpl_begin();
        bpl_table(columns[i], false);
        bpl_capture(UI_WriteMultiboard);
        T_NOT_NULL(bpl_strip());
        if (bpl_strip()) T_FEQ(bpl_strip()->least, columns[i] * (0.03f + 0.002f), BPL_EPS);
        bpl_end(font);
    }
}

TEST(wc3_board_places, the_cells_of_a_row_stand_0_001_apart_in_the_rows_font) {
    int (*font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    bpl_begin();
    bpl_table(3, false)->cells[1].width = 0.05f;
    bpl_capture(UI_WriteMultiboard);
    T_ASSERT(bpl_find("c0") && bpl_find("c1") && bpl_find("c2") && bpl_strip());
    if (bpl_find("c0") && bpl_find("c1") && bpl_find("c2") && bpl_strip()) {
        T_FEQ(bpl_find("c1")->left - bpl_find("c0")->left, 0.031f, BPL_EPS);
        T_FEQ(bpl_find("c2")->left - bpl_find("c1")->left, 0.051f, BPL_EPS);
        T_EQ(bpl_find("c0")->font, BPL_ROW_FONT);
        T_FEQ(bpl_strip()->pad, 0.015f, BPL_EPS); /* 0.03 beside a title wider than the cells */
    }
    bpl_end(font);
}

TEST(wc3_board_places, a_cell_s_text_stands_0_005_right_of_its_icon) {
    int (*font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    bplFrame_t const *text, *icon = NULL;
    bpl_begin();
    bpl_table(1, true);
    bpl_capture(UI_WriteMultiboard);
    text = bpl_find("c0");
    FOR_LOOP(i, bpl_count) if (bpl_frames[i].type == FT_TEXTURE) icon = &bpl_frames[i];
    T_ASSERT(text && icon);
    if (text && icon) T_FEQ(text->left - icon->left, 0.011f + 0.005f, BPL_EPS);
    bpl_end(font);
}

/* Player 0's leaderboard of `items` rows "r0", "r1"... with LeaderboardSetSizeByItemCount(size), negative for none. */
static leaderboard_t *bpl_lead(cstring_t title, uint32_t items, int32_t size) {
    leaderboard_t *board = G_AllocLeaderboard();
    board->displayed_clients = board->laid_out_clients = 1u; /* displayed with no timer dialog: drawn (#485) */
    strlcpy(board->label, title, sizeof(board->label));
    if (size >= 0) board->size_by_item_count = size;
    FOR_LOOP(i, items) {
        struct gleaderboarditem_s *item = &board->items[board->item_count++];
        *item = (struct gleaderboarditem_s){ .player = -1, .value = 70 + i, .show_label = true, .show_value = true };
        snprintf(item->label, sizeof(item->label), "r%u", (unsigned)i);
    }
    G_SetPlayerLeaderboard(0, board);
    return board;
}

static void bpl_drop(leaderboard_t *board) {
    G_SetPlayerLeaderboard(0, NULL);
    G_FreeLeaderboard(board);
}

/* The boards of the scenes: their items, size and title, and the rows and the height 1.29.2 drew. */
TEST(wc3_board_places, a_leaderboard_is_as_tall_as_its_size_and_draws_the_rows_that_fit) {
    struct { cstring_t title; uint32_t items; int32_t size; uint32_t rows; } const boards[] = {
        { "Scores", 1, 1, 1 },
        { "Scores", 3, 1, 1 },  /* the size cuts what does not fit */
        { "Scores", 3, 5, 3 },  /* and leaves room for what is not there */
        { "", 3, 2, 3 },        /* no title: a row more, what LeaderboardResizeBJ counts on */
        { "", 3, 3, 3 },
        { "Scores", 3, -1, 0 }, /* never given a size */
        { "Scores", 3, 0, 0 },
        { "", 3, -1, 1 },
        { "Scores", 0, 0, 0 },
    };
    int (*font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    FOR_LOOP(i, sizeof(boards) / sizeof(boards[0])) {
        char row[16];
        uint32_t rows = 0;
        bpl_begin();
        leaderboard_t *board = bpl_lead(boards[i].title, boards[i].items, boards[i].size);
        bpl_capture(UI_WriteLeaderboard);
        FOR_LOOP(r, boards[i].items) {
            snprintf(row, sizeof(row), "r%u", (unsigned)r);
            if (bpl_find(row)) rows++;
        }
        T_EQ(rows, boards[i].rows);
        T_FEQ(hud.leaderboard.Leaderboard->Height, 0.036f + 0.013f * MAX(0, boards[i].size), 0.0001f);
        bpl_drop(board);
        bpl_end(font);
    }
}

TEST(wc3_board_places, the_rows_of_a_leaderboard_are_0_012_tall_on_a_0_013_pitch) {
    int (*font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    bpl_begin();
    leaderboard_t *board = bpl_lead("Scores", 2, 2);
    bpl_capture(UI_WriteLeaderboard);
    T_ASSERT(bpl_find("r0") && bpl_find("r1") && bpl_find("70"));
    if (bpl_find("r0") && bpl_find("r1") && bpl_find("70")) {
        T_FEQ(bpl_find("r0")->top, 0.001f, BPL_EPS);
        T_FEQ(bpl_find("r1")->top, 0.014f, BPL_EPS);
        T_FEQ(bpl_find("r0")->height, 0.012f, BPL_EPS);
        T_FEQ(bpl_find("r0")->left, 0.015f, BPL_EPS);
        T_FEQ(bpl_find("70")->right, -0.015f, BPL_EPS);
        T_EQ(bpl_find("r0")->font, BPL_ROW_FONT);
        T_EQ(bpl_find("70")->font, BPL_ROW_FONT);
    }
    bpl_drop(board);
    bpl_end(font);
}

/* 1.29.2's code gives the text of a cell (0x65d98e) and of a leaderboard's row (0x63962d) this shadow, as no FDF frame
 * stands behind them. Ours wrote them without one. */
TEST(wc3_board_places, the_rows_of_both_boards_have_a_black_shadow) {
    int (*font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    cstring_t const texts[] = { "c0", "r0", "70" };
    bpl_begin();
    leaderboard_t *board = bpl_lead("Scores", 1, 1);
    bpl_table(1, false);
    FOR_LOOP(i, sizeof(texts) / sizeof(texts[0])) {
        bpl_capture(i ? UI_WriteLeaderboard : UI_WriteMultiboard);
        bplFrame_t const *text = bpl_find(texts[i]);
        T_NOT_NULL(text);
        if (!text) continue;
        T_FEQ(text->shadow_x, 0.001f, BPL_EPS);
        T_FEQ(text->shadow_y, -0.001f, BPL_EPS);
        T_EQ(text->shadow.a, 255);
        T_EQ(text->shadow.r + text->shadow.g + text->shadow.b, 0);
    }
    bpl_drop(board);
    bpl_end(font);
}

TEST(wc3_board_places, a_leaderboard_is_in_line_with_the_multiboard_above_it) {
    int (*font)(cstring_t, uint32_t) = game_test_media.FontIndex;
    bpl_begin();
    leaderboard_t *board = bpl_lead("Scores", 1, 1);
    bpl_capture(UI_WriteLeaderboard);
    T_FEQ(hud.leaderboard.Leaderboard->Points.x[FPP_MAX].offset, -0.005f, BPL_EPS); /* alone */
    bpl_table(3, false);
    bpl_capture(UI_WriteLeaderboard);
    T_FEQ(hud.leaderboard.Leaderboard->Points.x[FPP_MAX].offset, 0.0f, BPL_EPS);
    T_FEQ(hud.multiboard.Multiboard->Points.x[FPP_MAX].offset, 0.0f, BPL_EPS);
    bpl_drop(board);
    bpl_end(font);
}
#endif
