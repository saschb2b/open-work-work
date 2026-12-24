#ifdef BZ_TESTS
/* How 1.29.2 lays out multiboard cells, measured on 4x4 probe boards ("rc" in each cell) run in retail at 1024x576:
 *  - MultiboardSetItemWidth is in FDF units (0.8 is the 4:3 screen): 0.10, 0.06 and 0.02 cells measured 97, 58 and
 *    20 px at 962 px per unit. We multiplied by 0.8, so Castle Fight's 7% + 4 x 2% "Round Time" row was too short.
 *  - an unsized cell is 0.03 wide on its own, not a share of a 0.273 board, and the next one stands 0.001 after it:
 *    62 px steps at 2000 px a unit (#2987), which 30 px at 962 hid;
 *  - each row lays its cells out by its own widths, but only row 0 sizes the board: a 0.10 cell in row 0 widened it
 *    by 0.07, while 0.10 and 0.08 cells further down ran past its border. We took the widest row. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

#define MBW_MAX_TEXTS 32 // cells captured per write; a 4x4 board writes 16

static struct { char text[8]; float x; } mbw_texts[MBW_MAX_TEXTS];
static uint32_t mbw_count;
static float mbw_strip;

static void mbw_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame) return;
    if (frame->flags.type == FT_FRAME && (frame->flagsvalue & UIFLAG_SIZE_TO_CONTENT) &&
        frame->buffer.size >= sizeof(uiNameTag_t))
        mbw_strip = ((uiNameTag_t const *)frame->buffer.data)->min_width;
    if (frame->flags.type != FT_STRING || !frame->text || mbw_count == MBW_MAX_TEXTS) return;
    snprintf(mbw_texts[mbw_count].text, sizeof(mbw_texts[0].text), "%s", frame->text);
    mbw_texts[mbw_count++].x = frame->points.x[FPP_MIN].offset / (float)UI_FRAMEPOINT_SCALE;
}

static void mbw_unicast(edict_t *ent) { (void)ent; }

static float mbw_x(cstring_t text) {
    FOR_LOOP(i, mbw_count) if (!strcmp(mbw_texts[i].text, text)) return mbw_texts[i].x;
    return -1.0f;
}

/* Writes a 4x4 board of "rc" texts whose listed cells get MultiboardSetItemWidth values; returns the strip's least
 * width, which grows with the board's cells. */
static float mbw_layout(uint32_t sized, uint32_t const rows[], uint32_t const cols[], float const widths[]) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    multiboard_t *board;

    setup_test_world();
    G_ClearMultiboardRegistry();
    G_SetClientConnected(&g_edicts[0], true);
    UI_ResetHud();
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
    board = G_AllocMultiboard();
    strlcpy(board->title, "Probe", sizeof(board->title));
    G_MultiboardSetRowCount(board, 4);
    G_MultiboardSetColumnCount(board, 4);
    FOR_LOOP(r, 4u) FOR_LOOP(c, 4u) {
        struct gmultiboardcell_s *cell = G_MultiboardCell(board, (int32_t)r, (int32_t)c);
        cell->show_icon = false;
        snprintf(cell->value, sizeof(cell->value), "%u%u", (unsigned)r, (unsigned)c);
    }
    FOR_LOOP(i, sized) G_MultiboardCell(board, (int32_t)rows[i], (int32_t)cols[i])->width = widths[i];
    G_SetMultiboardDisplayed(board, NULL, true);
    G_LayOutDisplayedBoards(); /* G_RunFrame's layout pass (#485) */
    mbw_count = 0, mbw_strip = 0.0f;
    gi.Write = mbw_write, gi.unicast = mbw_unicast;
    UI_WriteMultiboard(&g_edicts[0]);
    gi.Write = old_write, gi.unicast = old_unicast;
    G_ClearMultiboardRegistry();
    return mbw_strip;
}

TEST(wc3_multiboard_row_widths, item_widths_are_fdf_units_unsized_cells_are_0_03_and_row_0_sizes_the_board) {
    uint32_t const b_rows[] = { 1, 2, 3 }, b_cols[] = { 0, 1, 2 }, c_rows[] = { 0, 3 }, c_cols[] = { 0, 3 };
    float const b_widths[] = { 0.10f, 0.02f, 0.06f }, c_widths[] = { 0.10f, 0.08f };
    float plain, lower, first;

    plain = mbw_layout(0, NULL, NULL, NULL);
    T_FEQ(mbw_x("01") - mbw_x("00"), 0.031f, 0.0002f);
    T_FEQ(mbw_x("33") - mbw_x("30"), 0.093f, 0.0002f);

    lower = mbw_layout(3, b_rows, b_cols, b_widths);
    T_FEQ(mbw_x("11") - mbw_x("10"), 0.101f, 0.0002f);
    T_FEQ(mbw_x("22") - mbw_x("21"), 0.021f, 0.0002f);
    T_FEQ(mbw_x("33") - mbw_x("32"), 0.061f, 0.0002f);
    T_FEQ(mbw_x("01") - mbw_x("00"), 0.031f, 0.0002f);
    T_FEQ(lower, plain, 0.0002f);

    first = mbw_layout(2, c_rows, c_cols, c_widths);
    T_FEQ(mbw_x("01") - mbw_x("00"), 0.101f, 0.0002f);
    T_FEQ(first - plain, 0.07f, 0.0002f);
}

#endif
