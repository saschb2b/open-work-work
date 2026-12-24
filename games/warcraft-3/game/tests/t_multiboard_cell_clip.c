#ifdef BZ_TESTS
/* A multiboard cell's text ends at the cell's right edge (issue #974). Measured 2026-12-13 in 1.29.2 at 800x600, probe
 * mb1 (an 8x3 board of "label", "54", "Z" rows): "Free Time Before Waves:" in a 0.10 cell drew "Free Time Before",
 * "Gold Income" in 0.04 "Gold", "Aa Bb Cccccccccccc" in 0.05 "Aa Bb", "Deathsdeathsdeaths" in 0.03 "Death" and
 * "Last Column Wide Label" in the last column's 0.03 cell "Last": the first line the text wraps to at the cell's
 * width. Ours drew every label whole, over the next cells. The cell's text now carries the room left of the cell's
 * width and UILABEL_CUT_AT_WRAP. A word wider than the cell ends with the letter that begins in it, drawn whole:
 * UILABEL_KEEP_CROSSING. #1345 took it for cut at the edge, from "Inactive" whose "v" showed its left stroke alone, but
 * the "|" of the next cell and its shadow lay over the rest: beside an empty cell the "v" is whole (#2987). */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void setup_test_world(void);

#define MCC_MAX_TEXTS 8 // cell texts captured per write; the test's board writes four

static struct { char text[32]; float x, width; uint16_t flags; } mcc_texts[MCC_MAX_TEXTS];
static uint32_t mcc_count;
static float mcc_icon_x;

static void mcc_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame) return;
    if (frame->flags.type == FT_TEXTURE && (frame->flagsvalue & UIFLAG_TEXTURE_OVERLAY))
        mcc_icon_x = frame->points.x[FPP_MIN].offset / (float)UI_FRAMEPOINT_SCALE;
    if (frame->flags.type != FT_STRING || !frame->text || mcc_count == MCC_MAX_TEXTS) return;
    snprintf(mcc_texts[mcc_count].text, sizeof(mcc_texts[0].text), "%s", frame->text);
    mcc_texts[mcc_count].x = frame->points.x[FPP_MIN].offset / (float)UI_FRAMEPOINT_SCALE;
    mcc_texts[mcc_count].width = frame->size.width;
    mcc_texts[mcc_count++].flags = frame->buffer.size >= sizeof(uiLabel_t)
        ? ((uiLabel_t const *)frame->buffer.data)->flags : 0;
}

static void mcc_unicast(edict_t *ent) { (void)ent; }

static int32_t mcc_find(cstring_t text) {
    FOR_LOOP(i, mcc_count) if (!strcmp(mcc_texts[i].text, text)) return (int32_t)i;
    return -1;
}

/* Writes a 2x2 board: row 0 "Free Time Before Waves:" in a 0.10 cell and "54" in the last, unsized column; row 1 the
 * same label in a 0.10 cell showing its icon. */
static void mcc_layout(void) {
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
    G_MultiboardSetRowCount(board, 2);
    G_MultiboardSetColumnCount(board, 2);
    FOR_LOOP(r, 2u) {
        struct gmultiboardcell_s *label = G_MultiboardCell(board, (int32_t)r, 0), *value;
        value = G_MultiboardCell(board, (int32_t)r, 1);
        label->show_icon = r == 1, label->width = 0.10f, value->show_icon = false;
        strlcpy(label->value, r ? "Icon Time Before Waves:" : "Free Time Before Waves:", sizeof(label->value));
        strlcpy(value->value, r ? "55" : "54", sizeof(value->value));
    }
    G_SetMultiboardDisplayed(board, NULL, true);
    G_LayOutDisplayedBoards(); /* G_RunFrame's layout pass (#485) */
    mcc_count = 0, mcc_icon_x = -1.0f;
    gi.Write = mcc_write, gi.unicast = mcc_unicast;
    UI_WriteMultiboard(&g_edicts[0]);
    gi.Write = old_write, gi.unicast = old_unicast;
    G_ClearMultiboardRegistry();
}

TEST(wc3_multiboard_cell_clip, a_cells_text_ends_at_the_cells_right_edge) {
    int32_t label, value, icon;

    mcc_layout();
    label = mcc_find("Free Time Before Waves:"), value = mcc_find("54"), icon = mcc_find("Icon Time Before Waves:");
    T_ASSERT(label >= 0 && value >= 0 && icon >= 0);
    /* The label's room is its 0.10 cell, 0.001 before the next cell's text starts, and it is cut where it would wrap. */
    T_FEQ(mcc_texts[label].width, 0.10f, 0.0002f);
    T_FEQ(mcc_texts[label].x + mcc_texts[label].width + 0.001f, mcc_texts[value].x, 0.0002f);
    T_EQ(mcc_texts[label].flags, UILABEL_CUT_AT_WRAP | UILABEL_KEEP_CROSSING);
    /* The last column ends at its own width too (retail's "Last Column Wide Label" in 0.03 drew "Last"). */
    T_FEQ(mcc_texts[value].width, 0.03f, 0.0002f); /* an unsized cell's width (t_multiboard_row_widths.c) */
    T_EQ(mcc_texts[value].flags, UILABEL_CUT_AT_WRAP | UILABEL_KEEP_CROSSING);
    /* An icon, 0.0005 left of the cell, takes its part first; the text has what is left of the 0.10 and 0.0015 more. */
    T_ASSERT(mcc_icon_x >= 0.0f);
    T_FEQ(mcc_texts[icon].x + mcc_texts[icon].width, mcc_icon_x + 0.0005f + 0.10f + 0.0015f, 0.0002f);
    T_EQ(mcc_texts[icon].flags, UILABEL_CUT_AT_WRAP | UILABEL_KEEP_CROSSING);
}

#endif
