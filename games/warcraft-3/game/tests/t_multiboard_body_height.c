#ifdef BZ_TESTS
/* How tall 1.29.2 draws a multiboard's cells' backdrop (#515). Warcraft III.exe 1.29.2 lays the board out at
 * 0x65dff0: MultiboardBackdrop's height is rows * (0.013 row + 0.001 gap) + the list's 0.001 top and 0 bottom insets
 * + 0.011, the list set up at 0x65e8fc. Probe boards of 1, 4, 8, 16 and 24 rows in retail at 900 and 1800 px per FDF
 * unit put the body's bottom border at 0.0644 + (rows - 1) * 0.0140 below the screen's top, as that rule draws it.
 * We used 1.25 title fonts a row (0.01375) and 0.005 insets, 0.0031 short on a 4-row board.
 * (docs/games/warcraft-3/multiboard-and-texttag.md#hud) */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

#define MBH_MAX_FRAMES 64 // cell frames captured per write; an 8 x 2 board writes 32
#define MBH_EPS 0.00001f  // FDF units; float tolerance for a few summed constants
#define MBH_WIRE_EPS 0.00007f // FDF units; two int16 steps of UI_FRAMEPOINT_SCALE, which truncates frame offsets

/* One captured cell frame: text or icon, its top offset in the list container and its height, in FDF units. */
typedef struct { bool text; float y, h; } mbhCell_t;

static mbhCell_t mbh_cells[MBH_MAX_FRAMES];
static uint32_t mbh_count;

/* Keeps each cell frame's top offset and height inside the list container, in the order the writer sends them. */
static void mbh_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || mbh_count == MBH_MAX_FRAMES) return;
    if (frame->flags.type != FT_STRING && frame->flags.type != FT_TEXTURE) return;
    if (frame->flags.type == FT_STRING && !frame->text) return;
    mbh_cells[mbh_count++] = (mbhCell_t){ .text = frame->flags.type == FT_STRING, .h = frame->size.height,
                                          .y = frame->points.y[FPP_MIN].offset / (float)UI_FRAMEPOINT_SCALE };
}

static void mbh_unicast(edict_t *ent) { (void)ent; }

/* Writes a `rows` x 2 board, an icon and "rc" in each cell, for Player(0); returns MultiboardBackdrop's height. */
static float mbh_layout(uint32_t rows) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    multiboard_t *board;
    float height;

    setup_test_world();
    G_ClearMultiboardRegistry();
    G_SetClientConnected(&g_edicts[0], true);
    UI_ResetHud();
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
    board = G_AllocMultiboard();
    strlcpy(board->title, "Probe", sizeof(board->title));
    G_MultiboardSetRowCount(board, (int32_t)rows);
    G_MultiboardSetColumnCount(board, 2);
    FOR_LOOP(r, rows) FOR_LOOP(c, 2u) {
        struct gmultiboardcell_s *cell = G_MultiboardCell(board, (int32_t)r, (int32_t)c);
        cell->show_icon = cell->show_value = true;
        strlcpy(cell->value, "rc", sizeof(cell->value));
    }
    G_SetMultiboardDisplayed(board, NULL, true);
    G_LayOutDisplayedBoards(); /* G_RunFrame's layout pass (#485) */
    mbh_count = 0;
    gi.Write = mbh_write, gi.unicast = mbh_unicast;
    UI_WriteMultiboard(&g_edicts[0]);
    gi.Write = old_write, gi.unicast = old_unicast;
    height = hud.multiboard.MultiboardBackdrop->Height;
    T_FEQ(UI_MultiboardBottom(&game.clients[0]), HUD_MULTIBOARD_TOP_Y + hud.multiboard.Multiboard->Height -
          hud.multiboard.MultiboardBackdrop->Points.y[FPP_MIN].offset + height, MBH_EPS);
    G_ClearMultiboardRegistry();
    return height;
}

/* The slope of 1, 4 and 8 rows is the 0.014 pitch, the intercept the 0.012 the list adds; both come from the
 * executable, not MultiBoard.fdf, so the fixture's non-stock list offsets and title font leave them alone. */
TEST(wc3_multiboard_body_height, body_is_0_012_plus_0_014_a_row_for_1_4_and_8_rows) {
    uint32_t const rows[] = { 1, 4, 8 };
    FOR_LOOP(i, sizeof(rows) / sizeof(rows[0])) T_FEQ(mbh_layout(rows[i]), 0.012f + rows[i] * 0.014f, MBH_EPS);
}

/* A row is 0.013 tall with a 0.001 gap below; the first starts 0.001 inside the list container (the list's top inset);
 * the icon fills the row less 0.001 above and below, the 0.011 square retail draws. */
TEST(wc3_multiboard_body_height, rows_are_0_013_tall_on_a_0_014_pitch_below_a_0_001_inset) {
    float first, second;
    mbh_layout(4);
    T_EQ(mbh_count, 16u); /* icon and text per cell, 4 x 2 cells */
    T_ASSERT(!mbh_cells[0].text && mbh_cells[1].text);
    first = fabsf(mbh_cells[1].y), second = fabsf(mbh_cells[5].y);
    T_FEQ(first, 0.001f, MBH_WIRE_EPS);
    T_FEQ(second - first, 0.014f, MBH_WIRE_EPS);
    T_FEQ(mbh_cells[1].h, 0.013f, MBH_EPS);
    T_FEQ(mbh_cells[0].h, 0.011f, MBH_EPS);
    T_FEQ(fabsf(mbh_cells[0].y) - first, 0.001f, MBH_WIRE_EPS);
}
#endif
